/* WinRT Windows.UI.Popups Implementation (windows.ui.immersive.dll)
 *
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

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winuser.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "asyncinfo.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_UI_Popups
#include "windows.foundation.h"
#include "windows.ui.popups.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(popups);

/* Desktop WinRT interop interface IInitializeWithWindow {3e68d4bd-7135-4d10-8018-9fb6d9f33fa1} */
DEFINE_GUID(IID_IInitializeWithWindow, 0x3e68d4bd, 0x7135, 0x4d10, 0x80,0x18, 0x9f,0xb6,0xd9,0xf3,0x3f,0xa1);

typedef struct IInitializeWithWindow IInitializeWithWindow;
typedef struct IInitializeWithWindowVtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IInitializeWithWindow *This, REFIID riid, void **ppvObject );
    ULONG (STDMETHODCALLTYPE *AddRef)( IInitializeWithWindow *This );
    ULONG (STDMETHODCALLTYPE *Release)( IInitializeWithWindow *This );
    HRESULT (STDMETHODCALLTYPE *Initialize)( IInitializeWithWindow *This, HWND hwnd );
    END_INTERFACE
} IInitializeWithWindowVtbl;

struct IInitializeWithWindow
{
    CONST_VTBL IInitializeWithWindowVtbl *lpVtbl;
};

static LONG popups_module_ref = 0;
static LONG popups_async_id = 1;

static BOOL is_reference_tracker( REFIID iid )
{
    static const IID iid_ref_tracker = {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
    return IsEqualGUID( iid, &iid_ref_tracker );
}

static HRESULT alloc_iids( const IID *src, ULONG count, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc( count * sizeof(IID) );
    if (!*iids) return E_OUTOFMEMORY;
    memcpy( *iids, src, count * sizeof(IID) );
    return S_OK;
}

static HRESULT replace_hstring( HSTRING *dst, HSTRING src )
{
    HSTRING dup = NULL;
    HRESULT hr;

    if (src)
    {
        hr = WindowsDuplicateString( src, &dup );
        if (FAILED(hr)) return hr;
    }
    if (*dst) WindowsDeleteString( *dst );
    *dst = dup;
    return S_OK;
}

static BOOL is_separator_command( IUICommand *cmd )
{
    HSTRING rcn = NULL;
    BOOL sep = FALSE;

    if (!cmd) return FALSE;
    if (SUCCEEDED( IUICommand_GetRuntimeClassName( cmd, &rcn ) ) && rcn)
    {
        const WCHAR *buf = WindowsGetStringRawBuffer( rcn, NULL );
        if (buf && !wcscmp( buf, RuntimeClass_Windows_UI_Popups_UICommandSeparator ))
            sep = TRUE;
        WindowsDeleteString( rcn );
    }
    return sep;
}

/* =====================================================================
 * IAsyncOperation<IUICommand*> (supports both sync and worker completion)
 * ===================================================================== */
struct async_op_cmd
{
    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IUICommand *result;
    BOOL closed;
    BOOL handler_set;
    __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand *handler;
};

static inline struct async_op_cmd *async_cmd_from_op( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *i )
{
    return CONTAINING_RECORD( i, struct async_op_cmd, IAsyncOperation_iface );
}

static inline struct async_op_cmd *async_cmd_from_info( IAsyncInfo *i )
{
    return CONTAINING_RECORD( i, struct async_op_cmd, IAsyncInfo_iface );
}

static void async_cmd_complete( struct async_op_cmd *impl, AsyncStatus final_status,
                                HRESULT hr_res, IUICommand *result )
{
    __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand *handler = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->status != Started)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return;
    }
    impl->status = final_status;
    impl->error_code = hr_res;
    if (final_status == Completed && SUCCEEDED(hr_res) && result)
    {
        impl->result = result;
        IUICommand_AddRef( result );
    }
    if (impl->handler && !impl->closed)
    {
        handler = impl->handler;
        __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_AddRef( handler );
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_Invoke(
            handler, &impl->IAsyncOperation_iface, final_status );
        __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_Release( handler );
    }
}

static HRESULT WINAPI async_cmd_QI( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface,
                                    REFIID iid, void **out )
{
    struct async_op_cmd *impl = async_cmd_from_op( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand ))
    {
        *out = &impl->IAsyncOperation_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_cmd_AddRef( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    return InterlockedIncrement( &async_cmd_from_op( iface )->ref );
}

static ULONG WINAPI async_cmd_Release( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    struct async_op_cmd *impl = async_cmd_from_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_Release( impl->handler );
        if (impl->result) IUICommand_Release( impl->result );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI async_cmd_GetIids( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface,
                                         ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand,
        IID_IAsyncInfo,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI async_cmd_GetRCN( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.IAsyncOperation`1<Windows.UI.Popups.IUICommand>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI async_cmd_GetTL( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_cmd_put_Completed( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface,
                                               __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand *handler )
{
    struct async_op_cmd *impl = async_cmd_from_op( iface );
    AsyncStatus cur_status;
    BOOL invoke_now = FALSE;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_AddRef( handler );
    cur_status = impl->status;
    if (cur_status != Started && handler)
        invoke_now = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );

    if (invoke_now)
        __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_Invoke( handler, iface, cur_status );

    return S_OK;
}

static HRESULT WINAPI async_cmd_get_Completed( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface,
                                               __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand **handler )
{
    struct async_op_cmd *impl = async_cmd_from_op( iface );

    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        *handler = NULL;
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_cmd_GetResults( __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand *iface,
                                            IUICommand **results )
{
    struct async_op_cmd *impl = async_cmd_from_op( iface );
    HRESULT hr;

    if (!results) return E_INVALIDARG;
    *results = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed || impl->status == Started)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->status == Canceled)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ABORT;
    }
    hr = impl->error_code;
    if (SUCCEEDED(hr) && impl->result)
    {
        *results = impl->result;
        IUICommand_AddRef( *results );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommandVtbl async_cmd_vtbl =
{
    async_cmd_QI,
    async_cmd_AddRef,
    async_cmd_Release,
    async_cmd_GetIids,
    async_cmd_GetRCN,
    async_cmd_GetTL,
    async_cmd_put_Completed,
    async_cmd_get_Completed,
    async_cmd_GetResults,
};

static HRESULT WINAPI async_cmd_info_QI( IAsyncInfo *i, REFIID iid, void **out ) { return async_cmd_QI( &async_cmd_from_info( i )->IAsyncOperation_iface, iid, out ); }
static ULONG WINAPI async_cmd_info_AddRef( IAsyncInfo *i ) { return async_cmd_AddRef( &async_cmd_from_info( i )->IAsyncOperation_iface ); }
static ULONG WINAPI async_cmd_info_Release( IAsyncInfo *i ) { return async_cmd_Release( &async_cmd_from_info( i )->IAsyncOperation_iface ); }
static HRESULT WINAPI async_cmd_info_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { return async_cmd_GetIids( &async_cmd_from_info( i )->IAsyncOperation_iface, c, id ); }
static HRESULT WINAPI async_cmd_info_GetRCN( IAsyncInfo *i, HSTRING *n ) { return async_cmd_GetRCN( &async_cmd_from_info( i )->IAsyncOperation_iface, n ); }
static HRESULT WINAPI async_cmd_info_GetTL( IAsyncInfo *i, TrustLevel *l ) { return async_cmd_GetTL( &async_cmd_from_info( i )->IAsyncOperation_iface, l ); }

static HRESULT WINAPI async_cmd_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    if (!id) return E_INVALIDARG;
    *id = async_cmd_from_info( iface )->id;
    return S_OK;
}

static HRESULT WINAPI async_cmd_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct async_op_cmd *impl = async_cmd_from_info( iface );
    if (!status) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *status = impl->status;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_cmd_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct async_op_cmd *impl = async_cmd_from_info( iface );
    if (!error_code) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *error_code = impl->error_code;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_cmd_info_Cancel( IAsyncInfo *iface )
{
    struct async_op_cmd *impl = async_cmd_from_info( iface );
    async_cmd_complete( impl, Canceled, S_OK, NULL );
    return S_OK;
}

static HRESULT WINAPI async_cmd_info_Close( IAsyncInfo *iface )
{
    struct async_op_cmd *impl = async_cmd_from_info( iface );
    __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand *old;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) __FIAsyncOperationCompletedHandler_1_Windows__CUI__CPopups__CIUICommand_Release( old );
    return S_OK;
}

static const IAsyncInfoVtbl async_cmd_info_vtbl =
{
    async_cmd_info_QI,
    async_cmd_info_AddRef,
    async_cmd_info_Release,
    async_cmd_info_GetIids,
    async_cmd_info_GetRCN,
    async_cmd_info_GetTL,
    async_cmd_info_get_Id,
    async_cmd_info_get_Status,
    async_cmd_info_get_ErrorCode,
    async_cmd_info_Cancel,
    async_cmd_info_Close,
};

static HRESULT create_async_op_cmd( AsyncStatus initial_status, HRESULT hr_res, IUICommand *result,
                                    struct async_op_cmd **out_impl )
{
    struct async_op_cmd *impl;

    if (!out_impl) return E_INVALIDARG;
    *out_impl = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IAsyncOperation_iface.lpVtbl = &async_cmd_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_cmd_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &popups_async_id );
    impl->status = initial_status;
    impl->error_code = hr_res;
    if (initial_status == Completed && SUCCEEDED(hr_res) && result)
    {
        impl->result = result;
        IUICommand_AddRef( result );
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm );
    InterlockedIncrement( &popups_module_ref );
    *out_impl = impl;
    return S_OK;
}

/* =====================================================================
 * Mutable IVector<IUICommand*> + IVectorView<IUICommand*> + IIterator<IUICommand*>
 * ===================================================================== */
struct cmd_iter
{
    __FIIterator_1_Windows__CUI__CPopups__CIUICommand IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    IUICommand **items;
    UINT32 count;
    UINT32 pos;
};

static inline struct cmd_iter *cmd_iter_from_iface( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *i )
{
    return CONTAINING_RECORD( i, struct cmd_iter, IIterator_iface );
}

static HRESULT WINAPI cmd_iter_QI( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, REFIID iid, void **out )
{
    struct cmd_iter *impl = cmd_iter_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIIterator_1_Windows__CUI__CPopups__CIUICommand ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cmd_iter_AddRef( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    return InterlockedIncrement( &cmd_iter_from_iface( iface )->ref );
}

static ULONG WINAPI cmd_iter_Release( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    struct cmd_iter *impl = cmd_iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUICommand_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI cmd_iter_GetIids( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID___FIIterator_1_Windows__CUI__CPopups__CIUICommand };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI cmd_iter_GetRCN( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IIterator`1<Windows.UI.Popups.IUICommand>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI cmd_iter_GetTL( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cmd_iter_get_Current( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, IUICommand **val )
{
    struct cmd_iter *impl = cmd_iter_from_iface( iface );
    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (impl->pos >= impl->count) return E_BOUNDS;
    *val = impl->items[impl->pos];
    if (*val) IUICommand_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI cmd_iter_get_HasCurrent( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, boolean *val )
{
    struct cmd_iter *impl = cmd_iter_from_iface( iface );
    if (!val) return E_INVALIDARG;
    *val = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI cmd_iter_MoveNext( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface, boolean *val )
{
    struct cmd_iter *impl = cmd_iter_from_iface( iface );
    if (!val) return E_INVALIDARG;
    if (impl->pos < impl->count) impl->pos++;
    *val = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI cmd_iter_GetMany( __FIIterator_1_Windows__CUI__CPopups__CIUICommand *iface,
                                        UINT32 capacity, IUICommand **items, UINT32 *actual )
{
    struct cmd_iter *impl = cmd_iter_from_iface( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (capacity && !items) return E_INVALIDARG;

    while (n < capacity && impl->pos < impl->count)
    {
        items[n] = impl->items[impl->pos++];
        if (items[n]) IUICommand_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIIterator_1_Windows__CUI__CPopups__CIUICommandVtbl cmd_iter_vtbl =
{
    cmd_iter_QI,
    cmd_iter_AddRef,
    cmd_iter_Release,
    cmd_iter_GetIids,
    cmd_iter_GetRCN,
    cmd_iter_GetTL,
    cmd_iter_get_Current,
    cmd_iter_get_HasCurrent,
    cmd_iter_MoveNext,
    cmd_iter_GetMany,
};

static HRESULT create_cmd_iter( IUICommand *const *src, UINT32 count,
                                __FIIterator_1_Windows__CUI__CPopups__CIUICommand **out )
{
    struct cmd_iter *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(IUICommand *) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = src[i];
            if (impl->items[i]) IUICommand_AddRef( impl->items[i] );
        }
        impl->count = count;
    }

    impl->IIterator_iface.lpVtbl = &cmd_iter_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IIterator_iface, &impl->ftm );
    InterlockedIncrement( &popups_module_ref );
    *out = &impl->IIterator_iface;
    return S_OK;
}

struct cmd_view
{
    __FIVectorView_1_Windows__CUI__CPopups__CIUICommand IVectorView_iface;
    __FIIterable_1_Windows__CUI__CPopups__CIUICommand IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    IUICommand **items;
    UINT32 count;
};

static inline struct cmd_view *cmd_view_from_view( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *i )
{
    return CONTAINING_RECORD( i, struct cmd_view, IVectorView_iface );
}

static inline struct cmd_view *cmd_view_from_iter( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i )
{
    return CONTAINING_RECORD( i, struct cmd_view, IIterable_iface );
}

static HRESULT WINAPI cmd_view_QI( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface, REFIID iid, void **out )
{
    struct cmd_view *impl = cmd_view_from_view( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIVectorView_1_Windows__CUI__CPopups__CIUICommand ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_Windows__CUI__CPopups__CIUICommand ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cmd_view_AddRef( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    return InterlockedIncrement( &cmd_view_from_view( iface )->ref );
}

static ULONG WINAPI cmd_view_Release( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    struct cmd_view *impl = cmd_view_from_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUICommand_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI cmd_view_GetIids( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIVectorView_1_Windows__CUI__CPopups__CIUICommand,
        IID___FIIterable_1_Windows__CUI__CPopups__CIUICommand,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI cmd_view_GetRCN( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.UI.Popups.IUICommand>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI cmd_view_GetTL( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cmd_view_GetAt( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface,
                                      UINT32 index, IUICommand **value )
{
    struct cmd_view *impl = cmd_view_from_view( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    if (*value) IUICommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI cmd_view_get_Size( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface, UINT32 *size )
{
    if (!size) return E_INVALIDARG;
    *size = cmd_view_from_view( iface )->count;
    return S_OK;
}

static HRESULT WINAPI cmd_view_IndexOf( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface,
                                        IUICommand *element, UINT32 *index, BOOLEAN *found )
{
    struct cmd_view *impl = cmd_view_from_view( iface );
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI cmd_view_GetMany( __FIVectorView_1_Windows__CUI__CPopups__CIUICommand *iface,
                                        UINT32 start_index, UINT32 capacity, IUICommand **items, UINT32 *actual )
{
    struct cmd_view *impl = cmd_view_from_view( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (capacity && !items) return E_INVALIDARG;

    while (n < capacity && start_index + n < impl->count)
    {
        items[n] = impl->items[start_index + n];
        if (items[n]) IUICommand_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIVectorView_1_Windows__CUI__CPopups__CIUICommandVtbl cmd_view_vtbl =
{
    cmd_view_QI,
    cmd_view_AddRef,
    cmd_view_Release,
    cmd_view_GetIids,
    cmd_view_GetRCN,
    cmd_view_GetTL,
    cmd_view_GetAt,
    cmd_view_get_Size,
    cmd_view_IndexOf,
    cmd_view_GetMany,
};

static HRESULT WINAPI cmd_view_iter_QI( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, REFIID iid, void **out ) { return cmd_view_QI( &cmd_view_from_iter( i )->IVectorView_iface, iid, out ); }
static ULONG WINAPI cmd_view_iter_AddRef( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i ) { return cmd_view_AddRef( &cmd_view_from_iter( i )->IVectorView_iface ); }
static ULONG WINAPI cmd_view_iter_Release( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i ) { return cmd_view_Release( &cmd_view_from_iter( i )->IVectorView_iface ); }
static HRESULT WINAPI cmd_view_iter_GetIids( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, ULONG *c, IID **id ) { return cmd_view_GetIids( &cmd_view_from_iter( i )->IVectorView_iface, c, id ); }
static HRESULT WINAPI cmd_view_iter_GetRCN( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, HSTRING *n ) { return cmd_view_GetRCN( &cmd_view_from_iter( i )->IVectorView_iface, n ); }
static HRESULT WINAPI cmd_view_iter_GetTL( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, TrustLevel *l ) { return cmd_view_GetTL( &cmd_view_from_iter( i )->IVectorView_iface, l ); }
static HRESULT WINAPI cmd_view_iter_First( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *iface,
                                           __FIIterator_1_Windows__CUI__CPopups__CIUICommand **value )
{
    struct cmd_view *impl = cmd_view_from_iter( iface );
    return create_cmd_iter( impl->items, impl->count, value );
}

static const __FIIterable_1_Windows__CUI__CPopups__CIUICommandVtbl cmd_view_iterable_vtbl =
{
    cmd_view_iter_QI,
    cmd_view_iter_AddRef,
    cmd_view_iter_Release,
    cmd_view_iter_GetIids,
    cmd_view_iter_GetRCN,
    cmd_view_iter_GetTL,
    cmd_view_iter_First,
};

static HRESULT create_cmd_view( IUICommand *const *src, UINT32 count,
                                __FIVectorView_1_Windows__CUI__CPopups__CIUICommand **out )
{
    struct cmd_view *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(IUICommand *) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = src[i];
            if (impl->items[i]) IUICommand_AddRef( impl->items[i] );
        }
        impl->count = count;
    }

    impl->IVectorView_iface.lpVtbl = &cmd_view_vtbl;
    impl->IIterable_iface.lpVtbl = &cmd_view_iterable_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IVectorView_iface, &impl->ftm );
    InterlockedIncrement( &popups_module_ref );
    *out = &impl->IVectorView_iface;
    return S_OK;
}

struct cmd_vec
{
    __FIVector_1_Windows__CUI__CPopups__CIUICommand IVector_iface;
    __FIIterable_1_Windows__CUI__CPopups__CIUICommand IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    IUICommand **items;
    UINT32 count;
    UINT32 max_count;
};

static inline struct cmd_vec *cmd_vec_from_vec( __FIVector_1_Windows__CUI__CPopups__CIUICommand *i )
{
    return CONTAINING_RECORD( i, struct cmd_vec, IVector_iface );
}

static inline struct cmd_vec *cmd_vec_from_iter( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i )
{
    return CONTAINING_RECORD( i, struct cmd_vec, IIterable_iface );
}

static HRESULT WINAPI cmd_vec_QI( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, REFIID iid, void **out )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIVector_1_Windows__CUI__CPopups__CIUICommand ))
    {
        *out = &impl->IVector_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_Windows__CUI__CPopups__CIUICommand ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cmd_vec_AddRef( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    return InterlockedIncrement( &cmd_vec_from_vec( iface )->ref );
}

static ULONG WINAPI cmd_vec_Release( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUICommand_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI cmd_vec_GetIids( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIVector_1_Windows__CUI__CPopups__CIUICommand,
        IID___FIIterable_1_Windows__CUI__CPopups__CIUICommand,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI cmd_vec_GetRCN( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IVector`1<Windows.UI.Popups.IUICommand>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI cmd_vec_GetTL( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cmd_vec_GetAt( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                     UINT32 index, IUICommand **value )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->count)
        hr = E_BOUNDS;
    else
    {
        *value = impl->items[index];
        if (*value) IUICommand_AddRef( *value );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI cmd_vec_get_Size( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, UINT32 *size )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *size = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_GetView( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                       __FIVectorView_1_Windows__CUI__CPopups__CIUICommand **value )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    HRESULT hr;

    AcquireSRWLockShared( &impl->lock );
    hr = create_cmd_view( impl->items, impl->count, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI cmd_vec_IndexOf( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                       IUICommand *element, UINT32 *index, BOOLEAN *found )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    UINT32 i;

    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    AcquireSRWLockShared( &impl->lock );
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == element)
        {
            *index = i;
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_SetAt( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                     UINT32 index, IUICommand *value )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    IUICommand *old;

    if (!value) return E_INVALIDARG;
    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[index];
    impl->items[index] = value;
    IUICommand_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IUICommand_Release( old );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_InsertAt( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                        UINT32 index, IUICommand *value )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );

    if (!value) return E_INVALIDARG;
    AcquireSRWLockExclusive( &impl->lock );
    if (index > impl->count || impl->count >= impl->max_count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    if (index < impl->count)
        memmove( &impl->items[index + 1], &impl->items[index],
                 (impl->count - index) * sizeof(IUICommand *) );
    impl->items[index] = value;
    IUICommand_AddRef( value );
    impl->count++;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_RemoveAt( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, UINT32 index )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    IUICommand *old;

    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[index];
    if (index + 1 < impl->count)
        memmove( &impl->items[index], &impl->items[index + 1],
                 (impl->count - index - 1) * sizeof(IUICommand *) );
    impl->count--;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IUICommand_Release( old );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_Append( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface, IUICommand *value )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );

    if (!value) return E_INVALIDARG;
    AcquireSRWLockExclusive( &impl->lock );
    if (impl->count >= impl->max_count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    impl->items[impl->count++] = value;
    IUICommand_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_RemoveAtEnd( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    IUICommand *old;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[--impl->count];
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IUICommand_Release( old );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_Clear( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    IUICommand *old[8];
    UINT32 old_count, i;

    AcquireSRWLockExclusive( &impl->lock );
    old_count = impl->count;
    for (i = 0; i < old_count; i++) old[i] = impl->items[i];
    impl->count = 0;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
        if (old[i]) IUICommand_Release( old[i] );
    return S_OK;
}

static HRESULT WINAPI cmd_vec_GetMany( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                       UINT32 start_index, UINT32 capacity, IUICommand **items, UINT32 *actual )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (capacity && !items) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    while (n < capacity && start_index + n < impl->count)
    {
        items[n] = impl->items[start_index + n];
        if (items[n]) IUICommand_AddRef( items[n] );
        n++;
    }
    ReleaseSRWLockShared( &impl->lock );
    *actual = n;
    return S_OK;
}

static HRESULT WINAPI cmd_vec_ReplaceAll( __FIVector_1_Windows__CUI__CPopups__CIUICommand *iface,
                                          UINT32 count, IUICommand **items )
{
    struct cmd_vec *impl = cmd_vec_from_vec( iface );
    IUICommand *old[8];
    UINT32 old_count, i;

    if (count && !items) return E_INVALIDARG;
    if (count > impl->max_count) return E_BOUNDS;
    for (i = 0; i < count; i++)
        if (!items[i]) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    old_count = impl->count;
    for (i = 0; i < old_count; i++) old[i] = impl->items[i];
    for (i = 0; i < count; i++)
    {
        impl->items[i] = items[i];
        IUICommand_AddRef( items[i] );
    }
    impl->count = count;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
        if (old[i]) IUICommand_Release( old[i] );
    return S_OK;
}

static const __FIVector_1_Windows__CUI__CPopups__CIUICommandVtbl cmd_vec_vtbl =
{
    cmd_vec_QI,
    cmd_vec_AddRef,
    cmd_vec_Release,
    cmd_vec_GetIids,
    cmd_vec_GetRCN,
    cmd_vec_GetTL,
    cmd_vec_GetAt,
    cmd_vec_get_Size,
    cmd_vec_GetView,
    cmd_vec_IndexOf,
    cmd_vec_SetAt,
    cmd_vec_InsertAt,
    cmd_vec_RemoveAt,
    cmd_vec_Append,
    cmd_vec_RemoveAtEnd,
    cmd_vec_Clear,
    cmd_vec_GetMany,
    cmd_vec_ReplaceAll,
};

static HRESULT WINAPI cmd_vec_iter_QI( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, REFIID iid, void **out ) { return cmd_vec_QI( &cmd_vec_from_iter( i )->IVector_iface, iid, out ); }
static ULONG WINAPI cmd_vec_iter_AddRef( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i ) { return cmd_vec_AddRef( &cmd_vec_from_iter( i )->IVector_iface ); }
static ULONG WINAPI cmd_vec_iter_Release( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i ) { return cmd_vec_Release( &cmd_vec_from_iter( i )->IVector_iface ); }
static HRESULT WINAPI cmd_vec_iter_GetIids( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, ULONG *c, IID **id ) { return cmd_vec_GetIids( &cmd_vec_from_iter( i )->IVector_iface, c, id ); }
static HRESULT WINAPI cmd_vec_iter_GetRCN( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, HSTRING *n ) { return cmd_vec_GetRCN( &cmd_vec_from_iter( i )->IVector_iface, n ); }
static HRESULT WINAPI cmd_vec_iter_GetTL( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *i, TrustLevel *l ) { return cmd_vec_GetTL( &cmd_vec_from_iter( i )->IVector_iface, l ); }
static HRESULT WINAPI cmd_vec_iter_First( __FIIterable_1_Windows__CUI__CPopups__CIUICommand *iface,
                                          __FIIterator_1_Windows__CUI__CPopups__CIUICommand **value )
{
    struct cmd_vec *impl = cmd_vec_from_iter( iface );
    HRESULT hr;

    AcquireSRWLockShared( &impl->lock );
    hr = create_cmd_iter( impl->items, impl->count, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const __FIIterable_1_Windows__CUI__CPopups__CIUICommandVtbl cmd_vec_iterable_vtbl =
{
    cmd_vec_iter_QI,
    cmd_vec_iter_AddRef,
    cmd_vec_iter_Release,
    cmd_vec_iter_GetIids,
    cmd_vec_iter_GetRCN,
    cmd_vec_iter_GetTL,
    cmd_vec_iter_First,
};

static HRESULT create_cmd_vector( UINT32 max_count, struct cmd_vec **out )
{
    struct cmd_vec *impl;

    if (!out || max_count == 0 || max_count > 8) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    if (!(impl->items = calloc( max_count, sizeof(IUICommand *) )))
    {
        free( impl );
        return E_OUTOFMEMORY;
    }

    impl->IVector_iface.lpVtbl = &cmd_vec_vtbl;
    impl->IIterable_iface.lpVtbl = &cmd_vec_iterable_vtbl;
    impl->ref = 1;
    impl->max_count = max_count;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IVector_iface, &impl->ftm );
    InterlockedIncrement( &popups_module_ref );
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Windows.UI.Popups.UICommand
 * ===================================================================== */
struct ui_command
{
    IUICommand IUICommand_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING label;
    IUICommandInvokedHandler *invoked;
    IInspectable *id;
};

static inline struct ui_command *uicmd_from_iface( IUICommand *i )
{
    return CONTAINING_RECORD( i, struct ui_command, IUICommand_iface );
}

static HRESULT WINAPI uicmd_QI( IUICommand *iface, REFIID iid, void **out )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUICommand ))
    {
        *out = &impl->IUICommand_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uicmd_AddRef( IUICommand *iface )
{
    return InterlockedIncrement( &uicmd_from_iface( iface )->ref );
}

static ULONG WINAPI uicmd_Release( IUICommand *iface )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->label) WindowsDeleteString( impl->label );
        if (impl->invoked) IUICommandInvokedHandler_Release( impl->invoked );
        if (impl->id) IInspectable_Release( impl->id );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI uicmd_GetIids( IUICommand *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IUICommand };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI uicmd_GetRCN( IUICommand *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommand,
                                (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommand ), name );
}

static HRESULT WINAPI uicmd_GetTL( IUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uicmd_get_Label( IUICommand *iface, HSTRING *value )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->label, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI uicmd_put_Label( IUICommand *iface, HSTRING value )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->label, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI uicmd_get_Invoked( IUICommand *iface, IUICommandInvokedHandler **value )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->invoked;
    if (*value) IUICommandInvokedHandler_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI uicmd_put_Invoked( IUICommand *iface, IUICommandInvokedHandler *value )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    IUICommandInvokedHandler *old;
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->invoked;
    impl->invoked = value;
    if (value) IUICommandInvokedHandler_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUICommandInvokedHandler_Release( old );
    return S_OK;
}

static HRESULT WINAPI uicmd_get_Id( IUICommand *iface, IInspectable **value )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->id;
    if (*value) IInspectable_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI uicmd_put_Id( IUICommand *iface, IInspectable *value )
{
    struct ui_command *impl = uicmd_from_iface( iface );
    IInspectable *old;
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->id;
    impl->id = value;
    if (value) IInspectable_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IInspectable_Release( old );
    return S_OK;
}

static const IUICommandVtbl uicmd_vtbl =
{
    uicmd_QI,
    uicmd_AddRef,
    uicmd_Release,
    uicmd_GetIids,
    uicmd_GetRCN,
    uicmd_GetTL,
    uicmd_get_Label,
    uicmd_put_Label,
    uicmd_get_Invoked,
    uicmd_put_Invoked,
    uicmd_get_Id,
    uicmd_put_Id,
};

static HRESULT create_ui_command( HSTRING label, IUICommandInvokedHandler *action,
                                  IInspectable *command_id, IUICommand **out )
{
    struct ui_command *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    if (label)
    {
        hr = WindowsDuplicateString( label, &impl->label );
        if (FAILED(hr))
        {
            free( impl );
            return hr;
        }
    }
    impl->invoked = action;
    if (action) IUICommandInvokedHandler_AddRef( action );
    impl->id = command_id;
    if (command_id) IInspectable_AddRef( command_id );

    impl->IUICommand_iface.lpVtbl = &uicmd_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IUICommand_iface, &impl->ftm );
    InterlockedIncrement( &popups_module_ref );
    *out = &impl->IUICommand_iface;
    return S_OK;
}

/* UICommand Factory */
struct ui_command_factory
{
    IActivationFactory IActivationFactory_iface;
    IUICommandFactory IUICommandFactory_iface;
    LONG ref;
};

static inline struct ui_command_factory *uicf_from_af( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct ui_command_factory, IActivationFactory_iface );
}

static inline struct ui_command_factory *uicf_from_cf( IUICommandFactory *i )
{
    return CONTAINING_RECORD( i, struct ui_command_factory, IUICommandFactory_iface );
}

static HRESULT WINAPI uicf_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct ui_command_factory *impl = uicf_from_af( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IUICommandFactory ))
    {
        *out = &impl->IUICommandFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uicf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &uicf_from_af( iface )->ref ); }
static ULONG WINAPI uicf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &uicf_from_af( iface )->ref ); }

static HRESULT WINAPI uicf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IUICommandFactory };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI uicf_GetRCN( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommand,
                                (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommand ), name );
}

static HRESULT WINAPI uicf_GetTL( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uicf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    IUICommand *cmd = NULL;
    HRESULT hr;

    if (!instance) return E_INVALIDARG;
    *instance = NULL;
    hr = create_ui_command( NULL, NULL, NULL, &cmd );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)cmd;
    return hr;
}

static const IActivationFactoryVtbl uicf_af_vtbl =
{
    uicf_QI,
    uicf_AddRef,
    uicf_Release,
    uicf_GetIids,
    uicf_GetRCN,
    uicf_GetTL,
    uicf_ActivateInstance,
};

static HRESULT WINAPI uicf2_QI( IUICommandFactory *i, REFIID iid, void **out ) { return uicf_QI( &uicf_from_cf( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI uicf2_AddRef( IUICommandFactory *i ) { return uicf_AddRef( &uicf_from_cf( i )->IActivationFactory_iface ); }
static ULONG WINAPI uicf2_Release( IUICommandFactory *i ) { return uicf_Release( &uicf_from_cf( i )->IActivationFactory_iface ); }
static HRESULT WINAPI uicf2_GetIids( IUICommandFactory *i, ULONG *c, IID **id ) { return uicf_GetIids( &uicf_from_cf( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI uicf2_GetRCN( IUICommandFactory *i, HSTRING *n ) { return uicf_GetRCN( &uicf_from_cf( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI uicf2_GetTL( IUICommandFactory *i, TrustLevel *l ) { return uicf_GetTL( &uicf_from_cf( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI uicf2_Create( IUICommandFactory *iface, HSTRING label, IUICommand **instance )
{
    return create_ui_command( label, NULL, NULL, instance );
}

static HRESULT WINAPI uicf2_CreateWithHandler( IUICommandFactory *iface, HSTRING label,
                                               IUICommandInvokedHandler *action, IUICommand **instance )
{
    return create_ui_command( label, action, NULL, instance );
}

static HRESULT WINAPI uicf2_CreateWithHandlerAndId( IUICommandFactory *iface, HSTRING label,
                                                    IUICommandInvokedHandler *action,
                                                    IInspectable *command_id, IUICommand **instance )
{
    return create_ui_command( label, action, command_id, instance );
}

static const IUICommandFactoryVtbl uicf_cf_vtbl =
{
    uicf2_QI,
    uicf2_AddRef,
    uicf2_Release,
    uicf2_GetIids,
    uicf2_GetRCN,
    uicf2_GetTL,
    uicf2_Create,
    uicf2_CreateWithHandler,
    uicf2_CreateWithHandlerAndId,
};

static struct ui_command_factory ui_command_factory_inst =
{
    { &uicf_af_vtbl },
    { &uicf_cf_vtbl },
    1,
};

/* =====================================================================
 * Windows.UI.Popups.UICommandSeparator
 * ===================================================================== */
struct ui_command_separator
{
    IUICommand IUICommand_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct ui_command_separator *uisep_from_iface( IUICommand *i )
{
    return CONTAINING_RECORD( i, struct ui_command_separator, IUICommand_iface );
}

static HRESULT WINAPI uisep_QI( IUICommand *iface, REFIID iid, void **out )
{
    struct ui_command_separator *impl = uisep_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IUICommand ))
    {
        *out = &impl->IUICommand_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI uisep_AddRef( IUICommand *iface )
{
    return InterlockedIncrement( &uisep_from_iface( iface )->ref );
}

static ULONG WINAPI uisep_Release( IUICommand *iface )
{
    struct ui_command_separator *impl = uisep_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI uisep_GetIids( IUICommand *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IUICommand };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI uisep_GetRCN( IUICommand *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Popups_UICommandSeparator,
                                (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_UICommandSeparator ), name );
}

static HRESULT WINAPI uisep_GetTL( IUICommand *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI uisep_get_Label( IUICommand *iface, HSTRING *value )
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI uisep_put_Label( IUICommand *iface, HSTRING value )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI uisep_get_Invoked( IUICommand *iface, IUICommandInvokedHandler **value )
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI uisep_put_Invoked( IUICommand *iface, IUICommandInvokedHandler *value )
{
    return E_NOTIMPL;
}

static HRESULT WINAPI uisep_get_Id( IUICommand *iface, IInspectable **value )
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return S_OK;
}

static HRESULT WINAPI uisep_put_Id( IUICommand *iface, IInspectable *value )
{
    return E_NOTIMPL;
}

static const IUICommandVtbl uisep_vtbl =
{
    uisep_QI,
    uisep_AddRef,
    uisep_Release,
    uisep_GetIids,
    uisep_GetRCN,
    uisep_GetTL,
    uisep_get_Label,
    uisep_put_Label,
    uisep_get_Invoked,
    uisep_put_Invoked,
    uisep_get_Id,
    uisep_put_Id,
};

static HRESULT create_ui_command_separator( IInspectable **out )
{
    struct ui_command_separator *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IUICommand_iface.lpVtbl = &uisep_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IUICommand_iface, &impl->ftm );
    InterlockedIncrement( &popups_module_ref );
    *out = (IInspectable *)&impl->IUICommand_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.UI.Popups.MessageDialog
 * ===================================================================== */
struct message_dialog
{
    IMessageDialog IMessageDialog_iface;
    IInitializeWithWindow IInitializeWithWindow_iface;
    LONG ref;
    SRWLOCK lock;
    HWND owner_hwnd;
    HSTRING title;
    HSTRING content;
    struct cmd_vec *commands;
    UINT32 default_cmd_index;
    UINT32 cancel_cmd_index;
    MessageDialogOptions options;
};

static inline struct message_dialog *md_from_md( IMessageDialog *i )
{
    return CONTAINING_RECORD( i, struct message_dialog, IMessageDialog_iface );
}

static inline struct message_dialog *md_from_iww( IInitializeWithWindow *i )
{
    return CONTAINING_RECORD( i, struct message_dialog, IInitializeWithWindow_iface );
}

struct msgbox_thread_ctx
{
    struct async_op_cmd *op;
    HWND owner_hwnd;
    WCHAR *title;
    WCHAR *content;
    IUICommand *cmds[3];
    UINT32 count;
    UINT32 default_idx;
    UINT32 cancel_idx;
};

static DWORD WINAPI msgbox_worker_proc( LPVOID param )
{
    struct msgbox_thread_ctx *ctx = param;
    UINT flags = MB_ICONINFORMATION;
    int mb_res;
    UINT32 chosen_idx = 0;
    IUICommand *chosen = NULL;
    IUICommandInvokedHandler *handler = NULL;
    UINT32 i;

    if (ctx->count <= 1)
    {
        flags |= MB_OK;
    }
    else if (ctx->count == 2)
    {
        flags |= MB_OKCANCEL;
        if (ctx->default_idx == 1) flags |= MB_DEFBUTTON2;
    }
    else
    {
        flags |= MB_YESNOCANCEL;
        if (ctx->default_idx == 1) flags |= MB_DEFBUTTON2;
        else if (ctx->default_idx == 2) flags |= MB_DEFBUTTON3;
    }

    mb_res = MessageBoxW( ctx->owner_hwnd, ctx->content ? ctx->content : L"",
                          ctx->title ? ctx->title : L"", flags );

    if (ctx->count == 1)
    {
        chosen_idx = 0;
    }
    else if (ctx->count == 2)
    {
        if (mb_res == IDOK)
            chosen_idx = 0;
        else
            chosen_idx = (ctx->cancel_idx < ctx->count) ? ctx->cancel_idx : 1;
    }
    else if (ctx->count >= 3)
    {
        if (mb_res == IDYES)
            chosen_idx = 0;
        else if (mb_res == IDNO)
            chosen_idx = 1;
        else
            chosen_idx = (ctx->cancel_idx < ctx->count) ? ctx->cancel_idx : 2;
    }

    if (chosen_idx < ctx->count)
        chosen = ctx->cmds[chosen_idx];

    if (chosen)
    {
        if (SUCCEEDED( IUICommand_get_Invoked( chosen, &handler ) ) && handler)
        {
            IUICommandInvokedHandler_Invoke( handler, chosen );
            IUICommandInvokedHandler_Release( handler );
        }
    }

    async_cmd_complete( ctx->op, Completed, S_OK, chosen );

    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand_Release( &ctx->op->IAsyncOperation_iface );
    for (i = 0; i < ctx->count; i++)
        if (ctx->cmds[i]) IUICommand_Release( ctx->cmds[i] );
    free( ctx->title );
    free( ctx->content );
    free( ctx );
    return 0;
}

static HRESULT WINAPI md_QI( IMessageDialog *iface, REFIID iid, void **out )
{
    struct message_dialog *impl = md_from_md( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IMessageDialog ))
    {
        *out = &impl->IMessageDialog_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IInitializeWithWindow ))
    {
        *out = &impl->IInitializeWithWindow_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI md_AddRef( IMessageDialog *iface )
{
    return InterlockedIncrement( &md_from_md( iface )->ref );
}

static ULONG WINAPI md_Release( IMessageDialog *iface )
{
    struct message_dialog *impl = md_from_md( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->title) WindowsDeleteString( impl->title );
        if (impl->content) WindowsDeleteString( impl->content );
        if (impl->commands) __FIVector_1_Windows__CUI__CPopups__CIUICommand_Release( &impl->commands->IVector_iface );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI md_GetIids( IMessageDialog *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IMessageDialog };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI md_GetRCN( IMessageDialog *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Popups_MessageDialog,
                                (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_MessageDialog ), name );
}

static HRESULT WINAPI md_GetTL( IMessageDialog *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI md_get_Title( IMessageDialog *iface, HSTRING *value )
{
    struct message_dialog *impl = md_from_md( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->title, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI md_put_Title( IMessageDialog *iface, HSTRING value )
{
    struct message_dialog *impl = md_from_md( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->title, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI md_get_Commands( IMessageDialog *iface,
                                       __FIVector_1_Windows__CUI__CPopups__CIUICommand **value )
{
    struct message_dialog *impl = md_from_md( iface );
    if (!value) return E_INVALIDARG;
    *value = &impl->commands->IVector_iface;
    __FIVector_1_Windows__CUI__CPopups__CIUICommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI md_get_DefaultCommandIndex( IMessageDialog *iface, UINT32 *value )
{
    struct message_dialog *impl = md_from_md( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->default_cmd_index;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI md_put_DefaultCommandIndex( IMessageDialog *iface, UINT32 value )
{
    struct message_dialog *impl = md_from_md( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->default_cmd_index = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI md_get_CancelCommandIndex( IMessageDialog *iface, UINT32 *value )
{
    struct message_dialog *impl = md_from_md( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->cancel_cmd_index;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI md_put_CancelCommandIndex( IMessageDialog *iface, UINT32 value )
{
    struct message_dialog *impl = md_from_md( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->cancel_cmd_index = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI md_get_Content( IMessageDialog *iface, HSTRING *value )
{
    struct message_dialog *impl = md_from_md( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->content, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI md_put_Content( IMessageDialog *iface, HSTRING value )
{
    struct message_dialog *impl = md_from_md( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->content, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI md_ShowAsync( IMessageDialog *iface,
                                    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand **operation )
{
    struct message_dialog *impl = md_from_md( iface );
    struct msgbox_thread_ctx *ctx;
    struct async_op_cmd *op = NULL;
    HANDLE thread;
    const WCHAR *tbuf, *cbuf;
    UINT32 i;
    HRESULT hr;

    TRACE( "iface %p, operation %p.\n", iface, operation );
    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;

    AcquireSRWLockShared( &impl->lock );
    ctx->owner_hwnd = impl->owner_hwnd;
    ctx->default_idx = impl->default_cmd_index;
    ctx->cancel_idx = impl->cancel_cmd_index;
    tbuf = impl->title ? WindowsGetStringRawBuffer( impl->title, NULL ) : L"";
    cbuf = impl->content ? WindowsGetStringRawBuffer( impl->content, NULL ) : L"";
    ctx->title = wcsdup( tbuf ? tbuf : L"" );
    ctx->content = wcsdup( cbuf ? cbuf : L"" );
    ReleaseSRWLockShared( &impl->lock );

    if (!ctx->title || !ctx->content)
    {
        free( ctx->title );
        free( ctx->content );
        free( ctx );
        return E_OUTOFMEMORY;
    }

    AcquireSRWLockShared( &impl->commands->lock );
    ctx->count = impl->commands->count;
    if (ctx->count > 3) ctx->count = 3;
    for (i = 0; i < ctx->count; i++)
    {
        ctx->cmds[i] = impl->commands->items[i];
        if (ctx->cmds[i]) IUICommand_AddRef( ctx->cmds[i] );
    }
    ReleaseSRWLockShared( &impl->commands->lock );

    if (ctx->count == 0)
    {
        HSTRING close_label = NULL;
        hr = WindowsCreateString( L"Close", 5, &close_label );
        if (SUCCEEDED(hr))
        {
            hr = create_ui_command( close_label, NULL, NULL, &ctx->cmds[0] );
            WindowsDeleteString( close_label );
        }
        if (FAILED(hr))
        {
            free( ctx->title );
            free( ctx->content );
            free( ctx );
            return hr;
        }
        ctx->count = 1;
    }

    hr = create_async_op_cmd( Started, S_OK, NULL, &op );
    if (FAILED(hr))
    {
        for (i = 0; i < ctx->count; i++)
            if (ctx->cmds[i]) IUICommand_Release( ctx->cmds[i] );
        free( ctx->title );
        free( ctx->content );
        free( ctx );
        return hr;
    }

    ctx->op = op;
    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand_AddRef( &op->IAsyncOperation_iface );

    thread = CreateThread( NULL, 0, msgbox_worker_proc, ctx, 0, NULL );
    if (!thread)
    {
        DWORD err = GetLastError();
        async_cmd_complete( op, Error, HRESULT_FROM_WIN32( err ), NULL );
        __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand_Release( &op->IAsyncOperation_iface );
        for (i = 0; i < ctx->count; i++)
            if (ctx->cmds[i]) IUICommand_Release( ctx->cmds[i] );
        free( ctx->title );
        free( ctx->content );
        free( ctx );
        *operation = &op->IAsyncOperation_iface;
        return S_OK;
    }
    CloseHandle( thread );

    *operation = &op->IAsyncOperation_iface;
    return S_OK;
}

static HRESULT WINAPI md_get_Options( IMessageDialog *iface, MessageDialogOptions *value )
{
    struct message_dialog *impl = md_from_md( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->options;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI md_put_Options( IMessageDialog *iface, MessageDialogOptions value )
{
    struct message_dialog *impl = md_from_md( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->options = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IMessageDialogVtbl md_vtbl =
{
    md_QI,
    md_AddRef,
    md_Release,
    md_GetIids,
    md_GetRCN,
    md_GetTL,
    md_get_Title,
    md_put_Title,
    md_get_Commands,
    md_get_DefaultCommandIndex,
    md_put_DefaultCommandIndex,
    md_get_CancelCommandIndex,
    md_put_CancelCommandIndex,
    md_get_Content,
    md_put_Content,
    md_ShowAsync,
    md_get_Options,
    md_put_Options,
};

static HRESULT WINAPI md_iww_QI( IInitializeWithWindow *i, REFIID iid, void **out ) { return md_QI( &md_from_iww( i )->IMessageDialog_iface, iid, out ); }
static ULONG WINAPI md_iww_AddRef( IInitializeWithWindow *i ) { return md_AddRef( &md_from_iww( i )->IMessageDialog_iface ); }
static ULONG WINAPI md_iww_Release( IInitializeWithWindow *i ) { return md_Release( &md_from_iww( i )->IMessageDialog_iface ); }

static HRESULT WINAPI md_iww_Initialize( IInitializeWithWindow *iface, HWND hwnd )
{
    struct message_dialog *impl = md_from_iww( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->owner_hwnd = hwnd;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IInitializeWithWindowVtbl md_iww_vtbl =
{
    md_iww_QI,
    md_iww_AddRef,
    md_iww_Release,
    md_iww_Initialize,
};

static HRESULT create_message_dialog( HSTRING content, HSTRING title, IMessageDialog **out )
{
    struct message_dialog *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    hr = create_cmd_vector( 3, &impl->commands );
    if (FAILED(hr))
    {
        free( impl );
        return hr;
    }

    if (content)
    {
        hr = WindowsDuplicateString( content, &impl->content );
        if (FAILED(hr))
        {
            __FIVector_1_Windows__CUI__CPopups__CIUICommand_Release( &impl->commands->IVector_iface );
            free( impl );
            return hr;
        }
    }
    if (title)
    {
        hr = WindowsDuplicateString( title, &impl->title );
        if (FAILED(hr))
        {
            if (impl->content) WindowsDeleteString( impl->content );
            __FIVector_1_Windows__CUI__CPopups__CIUICommand_Release( &impl->commands->IVector_iface );
            free( impl );
            return hr;
        }
    }

    impl->IMessageDialog_iface.lpVtbl = &md_vtbl;
    impl->IInitializeWithWindow_iface.lpVtbl = &md_iww_vtbl;
    impl->ref = 1;
    impl->default_cmd_index = 0;
    impl->cancel_cmd_index = 0xffffffff;
    impl->options = MessageDialogOptions_None;
    InitializeSRWLock( &impl->lock );
    InterlockedIncrement( &popups_module_ref );
    *out = &impl->IMessageDialog_iface;
    return S_OK;
}

/* MessageDialog Factory */
struct message_dialog_factory
{
    IActivationFactory IActivationFactory_iface;
    IMessageDialogFactory IMessageDialogFactory_iface;
    LONG ref;
};

static inline struct message_dialog_factory *mdf_from_af( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct message_dialog_factory, IActivationFactory_iface );
}

static inline struct message_dialog_factory *mdf_from_mf( IMessageDialogFactory *i )
{
    return CONTAINING_RECORD( i, struct message_dialog_factory, IMessageDialogFactory_iface );
}

static HRESULT WINAPI mdf_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct message_dialog_factory *impl = mdf_from_af( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMessageDialogFactory ))
    {
        *out = &impl->IMessageDialogFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mdf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &mdf_from_af( iface )->ref ); }
static ULONG WINAPI mdf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &mdf_from_af( iface )->ref ); }

static HRESULT WINAPI mdf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IMessageDialogFactory };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI mdf_GetRCN( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Popups_MessageDialog,
                                (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_MessageDialog ), name );
}

static HRESULT WINAPI mdf_GetTL( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mdf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl mdf_af_vtbl =
{
    mdf_QI,
    mdf_AddRef,
    mdf_Release,
    mdf_GetIids,
    mdf_GetRCN,
    mdf_GetTL,
    mdf_ActivateInstance,
};

static HRESULT WINAPI mdf2_QI( IMessageDialogFactory *i, REFIID iid, void **out ) { return mdf_QI( &mdf_from_mf( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI mdf2_AddRef( IMessageDialogFactory *i ) { return mdf_AddRef( &mdf_from_mf( i )->IActivationFactory_iface ); }
static ULONG WINAPI mdf2_Release( IMessageDialogFactory *i ) { return mdf_Release( &mdf_from_mf( i )->IActivationFactory_iface ); }
static HRESULT WINAPI mdf2_GetIids( IMessageDialogFactory *i, ULONG *c, IID **id ) { return mdf_GetIids( &mdf_from_mf( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI mdf2_GetRCN( IMessageDialogFactory *i, HSTRING *n ) { return mdf_GetRCN( &mdf_from_mf( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI mdf2_GetTL( IMessageDialogFactory *i, TrustLevel *l ) { return mdf_GetTL( &mdf_from_mf( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI mdf2_Create( IMessageDialogFactory *iface, HSTRING content, IMessageDialog **dialog )
{
    return create_message_dialog( content, NULL, dialog );
}

static HRESULT WINAPI mdf2_CreateWithTitle( IMessageDialogFactory *iface, HSTRING content,
                                            HSTRING title, IMessageDialog **dialog )
{
    return create_message_dialog( content, title, dialog );
}

static const IMessageDialogFactoryVtbl mdf_mf_vtbl =
{
    mdf2_QI,
    mdf2_AddRef,
    mdf2_Release,
    mdf2_GetIids,
    mdf2_GetRCN,
    mdf2_GetTL,
    mdf2_Create,
    mdf2_CreateWithTitle,
};

static struct message_dialog_factory message_dialog_factory_inst =
{
    { &mdf_af_vtbl },
    { &mdf_mf_vtbl },
    1,
};

/* =====================================================================
 * Windows.UI.Popups.PopupMenu
 * ===================================================================== */
struct popup_menu
{
    IPopupMenu IPopupMenu_iface;
    IInitializeWithWindow IInitializeWithWindow_iface;
    LONG ref;
    SRWLOCK lock;
    HWND owner_hwnd;
    struct cmd_vec *commands;
};

static inline struct popup_menu *pm_from_pm( IPopupMenu *i )
{
    return CONTAINING_RECORD( i, struct popup_menu, IPopupMenu_iface );
}

static inline struct popup_menu *pm_from_iww( IInitializeWithWindow *i )
{
    return CONTAINING_RECORD( i, struct popup_menu, IInitializeWithWindow_iface );
}

static HRESULT popup_menu_show_internal( struct popup_menu *impl, int x, int y, Placement placement,
                                         __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand **operation )
{
    struct async_op_cmd *op = NULL;
    IUICommand *cmds[6];
    IUICommand *chosen = NULL;
    HWND owner;
    UINT32 count = 0, i;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    AcquireSRWLockShared( &impl->lock );
    owner = impl->owner_hwnd;
    ReleaseSRWLockShared( &impl->lock );

    AcquireSRWLockShared( &impl->commands->lock );
    count = impl->commands->count;
    if (count > 6) count = 6;
    for (i = 0; i < count; i++)
    {
        cmds[i] = impl->commands->items[i];
        if (cmds[i]) IUICommand_AddRef( cmds[i] );
    }
    ReleaseSRWLockShared( &impl->commands->lock );

    if (owner && IsWindow( owner ) && count > 0)
    {
        HMENU hmenu = CreatePopupMenu();
        if (hmenu)
        {
            POINT pt = { x, y };
            UINT flags = TPM_RETURNCMD | TPM_NONOTIFY;
            BOOL sel;

            for (i = 0; i < count; i++)
            {
                if (is_separator_command( cmds[i] ))
                {
                    AppendMenuW( hmenu, MF_SEPARATOR, 0, NULL );
                }
                else
                {
                    HSTRING label = NULL;
                    const WCHAR *lbuf = L"";
                    if (SUCCEEDED( IUICommand_get_Label( cmds[i], &label ) ) && label)
                        lbuf = WindowsGetStringRawBuffer( label, NULL );
                    AppendMenuW( hmenu, MF_STRING, (UINT_PTR)(i + 1), lbuf ? lbuf : L"" );
                    if (label) WindowsDeleteString( label );
                }
            }

            ClientToScreen( owner, &pt );
            switch (placement)
            {
            case Placement_Above: flags |= TPM_BOTTOMALIGN | TPM_LEFTALIGN; break;
            case Placement_Left:  flags |= TPM_RIGHTALIGN | TPM_TOPALIGN; break;
            case Placement_Right: flags |= TPM_LEFTALIGN | TPM_TOPALIGN; break;
            case Placement_Below:
            case Placement_Default:
            default:              flags |= TPM_TOPALIGN | TPM_LEFTALIGN; break;
            }

            sel = TrackPopupMenuEx( hmenu, flags, pt.x, pt.y, owner, NULL );
            DestroyMenu( hmenu );

            if (sel > 0 && (UINT32)sel <= count)
            {
                IUICommandInvokedHandler *handler = NULL;
                chosen = cmds[sel - 1];
                if (SUCCEEDED( IUICommand_get_Invoked( chosen, &handler ) ) && handler)
                {
                    IUICommandInvokedHandler_Invoke( handler, chosen );
                    IUICommandInvokedHandler_Release( handler );
                }
            }
        }
    }

    hr = create_async_op_cmd( Completed, S_OK, chosen, &op );
    for (i = 0; i < count; i++)
        if (cmds[i]) IUICommand_Release( cmds[i] );

    if (FAILED(hr)) return hr;
    *operation = &op->IAsyncOperation_iface;
    return S_OK;
}

static HRESULT WINAPI pm_QI( IPopupMenu *iface, REFIID iid, void **out )
{
    struct popup_menu *impl = pm_from_pm( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IPopupMenu ))
    {
        *out = &impl->IPopupMenu_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IInitializeWithWindow ))
    {
        *out = &impl->IInitializeWithWindow_iface;
        IUnknown_AddRef( (IUnknown *)*out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pm_AddRef( IPopupMenu *iface )
{
    return InterlockedIncrement( &pm_from_pm( iface )->ref );
}

static ULONG WINAPI pm_Release( IPopupMenu *iface )
{
    struct popup_menu *impl = pm_from_pm( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->commands) __FIVector_1_Windows__CUI__CPopups__CIUICommand_Release( &impl->commands->IVector_iface );
        free( impl );
        InterlockedDecrement( &popups_module_ref );
    }
    return ref;
}

static HRESULT WINAPI pm_GetIids( IPopupMenu *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IPopupMenu };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI pm_GetRCN( IPopupMenu *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_UI_Popups_PopupMenu,
                                (UINT32)wcslen( RuntimeClass_Windows_UI_Popups_PopupMenu ), name );
}

static HRESULT WINAPI pm_GetTL( IPopupMenu *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pm_get_Commands( IPopupMenu *iface,
                                       __FIVector_1_Windows__CUI__CPopups__CIUICommand **value )
{
    struct popup_menu *impl = pm_from_pm( iface );
    if (!value) return E_INVALIDARG;
    *value = &impl->commands->IVector_iface;
    __FIVector_1_Windows__CUI__CPopups__CIUICommand_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI pm_ShowAsync( IPopupMenu *iface, Point invocation_point,
                                    __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand **operation )
{
    TRACE( "iface %p, point (%.1f, %.1f), operation %p.\n",
           iface, invocation_point.X, invocation_point.Y, operation );
    return popup_menu_show_internal( pm_from_pm( iface ),
                                     (int)invocation_point.X, (int)invocation_point.Y,
                                     Placement_Default, operation );
}

static HRESULT WINAPI pm_ShowAsyncWithRect( IPopupMenu *iface, Rect selection,
                                            __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand **operation )
{
    TRACE( "iface %p, rect (%.1f, %.1f, %.1f, %.1f), operation %p.\n",
           iface, selection.X, selection.Y, selection.Width, selection.Height, operation );
    return popup_menu_show_internal( pm_from_pm( iface ),
                                     (int)selection.X, (int)(selection.Y + selection.Height),
                                     Placement_Default, operation );
}

static HRESULT WINAPI pm_ShowAsyncWithRectAndPlacement( IPopupMenu *iface, Rect selection,
                                                        Placement preferred_placement,
                                                        __FIAsyncOperation_1_Windows__CUI__CPopups__CIUICommand **operation )
{
    int x = (int)selection.X;
    int y = (int)selection.Y;

    TRACE( "iface %p, rect (%.1f, %.1f, %.1f, %.1f), placement %d, operation %p.\n",
           iface, selection.X, selection.Y, selection.Width, selection.Height, preferred_placement, operation );

    if (preferred_placement == Placement_Below || preferred_placement == Placement_Default)
        y = (int)(selection.Y + selection.Height);
    else if (preferred_placement == Placement_Right)
        x = (int)(selection.X + selection.Width);

    return popup_menu_show_internal( pm_from_pm( iface ), x, y, preferred_placement, operation );
}

static const IPopupMenuVtbl pm_vtbl =
{
    pm_QI,
    pm_AddRef,
    pm_Release,
    pm_GetIids,
    pm_GetRCN,
    pm_GetTL,
    pm_get_Commands,
    pm_ShowAsync,
    pm_ShowAsyncWithRect,
    pm_ShowAsyncWithRectAndPlacement,
};

static HRESULT WINAPI pm_iww_QI( IInitializeWithWindow *i, REFIID iid, void **out ) { return pm_QI( &pm_from_iww( i )->IPopupMenu_iface, iid, out ); }
static ULONG WINAPI pm_iww_AddRef( IInitializeWithWindow *i ) { return pm_AddRef( &pm_from_iww( i )->IPopupMenu_iface ); }
static ULONG WINAPI pm_iww_Release( IInitializeWithWindow *i ) { return pm_Release( &pm_from_iww( i )->IPopupMenu_iface ); }

static HRESULT WINAPI pm_iww_Initialize( IInitializeWithWindow *iface, HWND hwnd )
{
    struct popup_menu *impl = pm_from_iww( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->owner_hwnd = hwnd;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IInitializeWithWindowVtbl pm_iww_vtbl =
{
    pm_iww_QI,
    pm_iww_AddRef,
    pm_iww_Release,
    pm_iww_Initialize,
};

static HRESULT create_popup_menu( IInspectable **out )
{
    struct popup_menu *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    hr = create_cmd_vector( 6, &impl->commands );
    if (FAILED(hr))
    {
        free( impl );
        return hr;
    }

    impl->IPopupMenu_iface.lpVtbl = &pm_vtbl;
    impl->IInitializeWithWindow_iface.lpVtbl = &pm_iww_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    InterlockedIncrement( &popups_module_ref );
    *out = (IInspectable *)&impl->IPopupMenu_iface;
    return S_OK;
}

/* =====================================================================
 * Default-activatable factories for UICommandSeparator & PopupMenu
 * ===================================================================== */
struct simple_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
    const WCHAR *class_name;
    HRESULT (*create_fn)( IInspectable **out );
};

static inline struct simple_factory *sf_from_af( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct simple_factory, IActivationFactory_iface );
}

static HRESULT WINAPI sf_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct simple_factory *impl = sf_from_af( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sf_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &sf_from_af( iface )->ref ); }
static ULONG WINAPI sf_Release( IActivationFactory *iface ) { return InterlockedDecrement( &sf_from_af( iface )->ref ); }

static HRESULT WINAPI sf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI sf_GetRCN( IActivationFactory *iface, HSTRING *name )
{
    struct simple_factory *impl = sf_from_af( iface );
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( impl->class_name, (UINT32)wcslen( impl->class_name ), name );
}

static HRESULT WINAPI sf_GetTL( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    return sf_from_af( iface )->create_fn( instance );
}

static const IActivationFactoryVtbl simple_af_vtbl =
{
    sf_QI,
    sf_AddRef,
    sf_Release,
    sf_GetIids,
    sf_GetRCN,
    sf_GetTL,
    sf_ActivateInstance,
};

static struct simple_factory ui_command_separator_factory =
{
    { &simple_af_vtbl },
    1,
    RuntimeClass_Windows_UI_Popups_UICommandSeparator,
    create_ui_command_separator,
};

static struct simple_factory popup_menu_factory =
{
    { &simple_af_vtbl },
    1,
    RuntimeClass_Windows_UI_Popups_PopupMenu,
    create_popup_menu,
};

/* =====================================================================
 * DLL Exports
 * ===================================================================== */
HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "module_ref=%ld.\n", popups_module_ref );
    return popups_module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty( classid )) return E_INVALIDARG;
    if (FAILED( WindowsStringHasEmbeddedNull( classid, &has_null ) ) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer( classid, NULL );

    if (!wcscmp( buffer, RuntimeClass_Windows_UI_Popups_MessageDialog ))
        return IActivationFactory_QueryInterface( &message_dialog_factory_inst.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_UI_Popups_UICommand ))
        return IActivationFactory_QueryInterface( &ui_command_factory_inst.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_UI_Popups_UICommandSeparator ))
        return IActivationFactory_QueryInterface( &ui_command_separator_factory.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_UI_Popups_PopupMenu ))
        return IActivationFactory_QueryInterface( &popup_menu_factory.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
