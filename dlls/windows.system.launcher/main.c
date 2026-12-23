/* WinRT Windows.System.Launcher Implementation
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
#include "winreg.h"
#include "winstring.h"
#include "shellapi.h"
#include "shlwapi.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"
#include "asyncinfo.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_UI_Popups
#define WIDL_using_Windows_System
#define WIDL_using_Windows_ApplicationModel
#include "windows.foundation.h"
#include "windows.storage.h"
#include "windows.ui.popups.h"
#include "windows.system.h"
#include "windows.applicationmodel.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(launcher);

static LONG launcher_module_ref = 0;
static LONG launcher_async_id = 1;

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

/* =====================================================================
 * Completed IAsyncOperation<boolean>
 * ===================================================================== */
struct async_op_bool
{
    __FIAsyncOperation_1_boolean IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    boolean result;
    BOOL closed;
    BOOL handler_set;
    __FIAsyncOperationCompletedHandler_1_boolean *handler;
};

static inline struct async_op_bool *async_bool_from_op( __FIAsyncOperation_1_boolean *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_bool, IAsyncOperation_iface );
}

static inline struct async_op_bool *async_bool_from_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_bool, IAsyncInfo_iface );
}

static HRESULT WINAPI async_bool_QueryInterface( __FIAsyncOperation_1_boolean *iface, REFIID iid, void **out )
{
    struct async_op_bool *impl = async_bool_from_op( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperation_1_boolean ))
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

static ULONG WINAPI async_bool_AddRef( __FIAsyncOperation_1_boolean *iface )
{
    return InterlockedIncrement( &async_bool_from_op( iface )->ref );
}

static ULONG WINAPI async_bool_Release( __FIAsyncOperation_1_boolean *iface )
{
    struct async_op_bool *impl = async_bool_from_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->handler) __FIAsyncOperationCompletedHandler_1_boolean_Release( impl->handler );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI async_bool_GetIids( __FIAsyncOperation_1_boolean *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID___FIAsyncOperation_1_boolean, IID_IAsyncInfo };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI async_bool_GetRuntimeClassName( __FIAsyncOperation_1_boolean *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.IAsyncOperation`1<Boolean>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI async_bool_GetTrustLevel( __FIAsyncOperation_1_boolean *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_bool_put_Completed( __FIAsyncOperation_1_boolean *iface,
                                               __FIAsyncOperationCompletedHandler_1_boolean *handler )
{
    struct async_op_bool *impl = async_bool_from_op( iface );
    AsyncStatus status;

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
    if (handler) __FIAsyncOperationCompletedHandler_1_boolean_AddRef( handler );
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
        __FIAsyncOperationCompletedHandler_1_boolean_Invoke( handler, iface, status );

    return S_OK;
}

static HRESULT WINAPI async_bool_get_Completed( __FIAsyncOperation_1_boolean *iface,
                                               __FIAsyncOperationCompletedHandler_1_boolean **handler )
{
    struct async_op_bool *impl = async_bool_from_op( iface );

    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        *handler = NULL;
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) __FIAsyncOperationCompletedHandler_1_boolean_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_bool_GetResults( __FIAsyncOperation_1_boolean *iface, boolean *results )
{
    struct async_op_bool *impl = async_bool_from_op( iface );
    HRESULT hr;

    if (!results) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    hr = impl->error_code;
    *results = SUCCEEDED(hr) ? impl->result : FALSE;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const __FIAsyncOperation_1_booleanVtbl async_bool_vtbl =
{
    async_bool_QueryInterface,
    async_bool_AddRef,
    async_bool_Release,
    async_bool_GetIids,
    async_bool_GetRuntimeClassName,
    async_bool_GetTrustLevel,
    async_bool_put_Completed,
    async_bool_get_Completed,
    async_bool_GetResults,
};

static HRESULT WINAPI async_bool_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return async_bool_QueryInterface( &async_bool_from_info( iface )->IAsyncOperation_iface, iid, out );
}

static ULONG WINAPI async_bool_info_AddRef( IAsyncInfo *iface )
{
    return async_bool_AddRef( &async_bool_from_info( iface )->IAsyncOperation_iface );
}

static ULONG WINAPI async_bool_info_Release( IAsyncInfo *iface )
{
    return async_bool_Release( &async_bool_from_info( iface )->IAsyncOperation_iface );
}

static HRESULT WINAPI async_bool_info_GetIids( IAsyncInfo *iface, ULONG *count, IID **iids )
{
    return async_bool_GetIids( &async_bool_from_info( iface )->IAsyncOperation_iface, count, iids );
}

static HRESULT WINAPI async_bool_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return async_bool_GetRuntimeClassName( &async_bool_from_info( iface )->IAsyncOperation_iface, name );
}

static HRESULT WINAPI async_bool_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *level )
{
    return async_bool_GetTrustLevel( &async_bool_from_info( iface )->IAsyncOperation_iface, level );
}

static HRESULT WINAPI async_bool_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct async_op_bool *impl = async_bool_from_info( iface );
    if (!id) return E_INVALIDARG;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI async_bool_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct async_op_bool *impl = async_bool_from_info( iface );
    if (!status) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *status = impl->status;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_bool_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct async_op_bool *impl = async_bool_from_info( iface );
    if (!error_code) return E_INVALIDARG;
    *error_code = impl->error_code;
    return S_OK;
}

static HRESULT WINAPI async_bool_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI async_bool_info_Close( IAsyncInfo *iface )
{
    struct async_op_bool *impl = async_bool_from_info( iface );
    __FIAsyncOperationCompletedHandler_1_boolean *old = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) __FIAsyncOperationCompletedHandler_1_boolean_Release( old );
    return S_OK;
}

static const IAsyncInfoVtbl async_bool_info_vtbl =
{
    async_bool_info_QueryInterface,
    async_bool_info_AddRef,
    async_bool_info_Release,
    async_bool_info_GetIids,
    async_bool_info_GetRuntimeClassName,
    async_bool_info_GetTrustLevel,
    async_bool_info_get_Id,
    async_bool_info_get_Status,
    async_bool_info_get_ErrorCode,
    async_bool_info_Cancel,
    async_bool_info_Close,
};

static HRESULT create_async_op_bool( HRESULT hr_res, boolean value, __FIAsyncOperation_1_boolean **out )
{
    struct async_op_bool *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IAsyncOperation_iface.lpVtbl = &async_bool_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_bool_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &launcher_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = value;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );

    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<UINT32/enum> (shared for LaunchUriStatus & LaunchQuerySupportStatus)
 * ===================================================================== */
typedef struct async_enum_handler_iface async_enum_handler_iface;
typedef struct async_enum_handler_vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( async_enum_handler_iface *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( async_enum_handler_iface *This );
    ULONG (STDMETHODCALLTYPE *Release)( async_enum_handler_iface *This );
    HRESULT (STDMETHODCALLTYPE *Invoke)( async_enum_handler_iface *This, void *info, AsyncStatus status );
    END_INTERFACE
} async_enum_handler_vtbl;
struct async_enum_handler_iface
{
    CONST_VTBL async_enum_handler_vtbl *lpVtbl;
};

typedef struct async_enum_op_iface async_enum_op_iface;
typedef struct async_enum_op_vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( async_enum_op_iface *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( async_enum_op_iface *This );
    ULONG (STDMETHODCALLTYPE *Release)( async_enum_op_iface *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( async_enum_op_iface *This, ULONG *iidCount, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( async_enum_op_iface *This, HSTRING *className );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( async_enum_op_iface *This, TrustLevel *trustLevel );
    HRESULT (STDMETHODCALLTYPE *put_Completed)( async_enum_op_iface *This, async_enum_handler_iface *handler );
    HRESULT (STDMETHODCALLTYPE *get_Completed)( async_enum_op_iface *This, async_enum_handler_iface **handler );
    HRESULT (STDMETHODCALLTYPE *GetResults)( async_enum_op_iface *This, INT32 *results );
    END_INTERFACE
} async_enum_op_vtbl;
struct async_enum_op_iface
{
    CONST_VTBL async_enum_op_vtbl *lpVtbl;
};

struct async_op_enum
{
    async_enum_op_iface op_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    IID iid_op;
    const WCHAR *rcn;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    INT32 result;
    BOOL closed;
    BOOL handler_set;
    async_enum_handler_iface *handler;
};

static inline struct async_op_enum *async_enum_from_op( async_enum_op_iface *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_enum, op_iface );
}

static inline struct async_op_enum *async_enum_from_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_enum, IAsyncInfo_iface );
}

static HRESULT WINAPI async_enum_QueryInterface( async_enum_op_iface *iface, REFIID iid, void **out )
{
    struct async_op_enum *impl = async_enum_from_op( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->iid_op ))
    {
        *out = &impl->op_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_enum_AddRef( async_enum_op_iface *iface )
{
    return InterlockedIncrement( &async_enum_from_op( iface )->ref );
}

static ULONG WINAPI async_enum_Release( async_enum_op_iface *iface )
{
    struct async_op_enum *impl = async_enum_from_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->handler) impl->handler->lpVtbl->Release( impl->handler );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI async_enum_GetIids( async_enum_op_iface *iface, ULONG *count, IID **iids )
{
    struct async_op_enum *impl = async_enum_from_op( iface );
    const IID list[] = { impl->iid_op, IID_IAsyncInfo };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI async_enum_GetRuntimeClassName( async_enum_op_iface *iface, HSTRING *name )
{
    struct async_op_enum *impl = async_enum_from_op( iface );
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( impl->rcn, (UINT32)wcslen( impl->rcn ), name );
}

static HRESULT WINAPI async_enum_GetTrustLevel( async_enum_op_iface *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_enum_put_Completed( async_enum_op_iface *iface, async_enum_handler_iface *handler )
{
    struct async_op_enum *impl = async_enum_from_op( iface );
    AsyncStatus status;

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
    if (handler) handler->lpVtbl->AddRef( handler );
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
        handler->lpVtbl->Invoke( handler, iface, status );

    return S_OK;
}

static HRESULT WINAPI async_enum_get_Completed( async_enum_op_iface *iface, async_enum_handler_iface **handler )
{
    struct async_op_enum *impl = async_enum_from_op( iface );

    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        *handler = NULL;
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_enum_GetResults( async_enum_op_iface *iface, INT32 *results )
{
    struct async_op_enum *impl = async_enum_from_op( iface );
    HRESULT hr;

    if (!results) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    hr = impl->error_code;
    *results = SUCCEEDED(hr) ? impl->result : 0;
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const async_enum_op_vtbl async_enum_vtbl =
{
    async_enum_QueryInterface,
    async_enum_AddRef,
    async_enum_Release,
    async_enum_GetIids,
    async_enum_GetRuntimeClassName,
    async_enum_GetTrustLevel,
    async_enum_put_Completed,
    async_enum_get_Completed,
    async_enum_GetResults,
};

static HRESULT WINAPI async_enum_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return async_enum_QueryInterface( &async_enum_from_info( iface )->op_iface, iid, out );
}

static ULONG WINAPI async_enum_info_AddRef( IAsyncInfo *iface )
{
    return async_enum_AddRef( &async_enum_from_info( iface )->op_iface );
}

static ULONG WINAPI async_enum_info_Release( IAsyncInfo *iface )
{
    return async_enum_Release( &async_enum_from_info( iface )->op_iface );
}

static HRESULT WINAPI async_enum_info_GetIids( IAsyncInfo *iface, ULONG *count, IID **iids )
{
    return async_enum_GetIids( &async_enum_from_info( iface )->op_iface, count, iids );
}

static HRESULT WINAPI async_enum_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return async_enum_GetRuntimeClassName( &async_enum_from_info( iface )->op_iface, name );
}

static HRESULT WINAPI async_enum_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *level )
{
    return async_enum_GetTrustLevel( &async_enum_from_info( iface )->op_iface, level );
}

static HRESULT WINAPI async_enum_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    if (!id) return E_INVALIDARG;
    *id = async_enum_from_info( iface )->id;
    return S_OK;
}

static HRESULT WINAPI async_enum_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct async_op_enum *impl = async_enum_from_info( iface );
    if (!status) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *status = impl->status;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_enum_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    if (!error_code) return E_INVALIDARG;
    *error_code = async_enum_from_info( iface )->error_code;
    return S_OK;
}

static HRESULT WINAPI async_enum_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI async_enum_info_Close( IAsyncInfo *iface )
{
    struct async_op_enum *impl = async_enum_from_info( iface );
    async_enum_handler_iface *old;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) old->lpVtbl->Release( old );
    return S_OK;
}

static const IAsyncInfoVtbl async_enum_info_vtbl =
{
    async_enum_info_QueryInterface,
    async_enum_info_AddRef,
    async_enum_info_Release,
    async_enum_info_GetIids,
    async_enum_info_GetRuntimeClassName,
    async_enum_info_GetTrustLevel,
    async_enum_info_get_Id,
    async_enum_info_get_Status,
    async_enum_info_get_ErrorCode,
    async_enum_info_Cancel,
    async_enum_info_Close,
};

static HRESULT create_async_op_enum( REFIID iid_op, const WCHAR *rcn, HRESULT hr_res, INT32 value, void **out )
{
    struct async_op_enum *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->op_iface.lpVtbl = &async_enum_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_enum_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->iid_op = *iid_op;
    impl->rcn = rcn;
    impl->id = (UINT32)InterlockedIncrement( &launcher_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = value;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->op_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );

    *out = &impl->op_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<Object*> (shared for LaunchUriResult* & IVectorView<AppInfo*>*)
 * ===================================================================== */
typedef struct async_obj_handler_iface async_obj_handler_iface;
typedef struct async_obj_handler_vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( async_obj_handler_iface *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( async_obj_handler_iface *This );
    ULONG (STDMETHODCALLTYPE *Release)( async_obj_handler_iface *This );
    HRESULT (STDMETHODCALLTYPE *Invoke)( async_obj_handler_iface *This, void *info, AsyncStatus status );
    END_INTERFACE
} async_obj_handler_vtbl;
struct async_obj_handler_iface
{
    CONST_VTBL async_obj_handler_vtbl *lpVtbl;
};

typedef struct async_obj_op_iface async_obj_op_iface;
typedef struct async_obj_op_vtbl
{
    BEGIN_INTERFACE
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( async_obj_op_iface *This, REFIID riid, void **ppv );
    ULONG (STDMETHODCALLTYPE *AddRef)( async_obj_op_iface *This );
    ULONG (STDMETHODCALLTYPE *Release)( async_obj_op_iface *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( async_obj_op_iface *This, ULONG *iidCount, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( async_obj_op_iface *This, HSTRING *className );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( async_obj_op_iface *This, TrustLevel *trustLevel );
    HRESULT (STDMETHODCALLTYPE *put_Completed)( async_obj_op_iface *This, async_obj_handler_iface *handler );
    HRESULT (STDMETHODCALLTYPE *get_Completed)( async_obj_op_iface *This, async_obj_handler_iface **handler );
    HRESULT (STDMETHODCALLTYPE *GetResults)( async_obj_op_iface *This, IUnknown **results );
    END_INTERFACE
} async_obj_op_vtbl;
struct async_obj_op_iface
{
    CONST_VTBL async_obj_op_vtbl *lpVtbl;
};

struct async_op_obj
{
    async_obj_op_iface op_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    IID iid_op;
    const WCHAR *rcn;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IUnknown *result;
    BOOL closed;
    BOOL handler_set;
    async_obj_handler_iface *handler;
};

static inline struct async_op_obj *async_obj_from_op( async_obj_op_iface *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_obj, op_iface );
}

static inline struct async_op_obj *async_obj_from_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct async_op_obj, IAsyncInfo_iface );
}

static HRESULT WINAPI async_obj_QueryInterface( async_obj_op_iface *iface, REFIID iid, void **out )
{
    struct async_op_obj *impl = async_obj_from_op( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &impl->iid_op ))
    {
        *out = &impl->op_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_obj_AddRef( async_obj_op_iface *iface )
{
    return InterlockedIncrement( &async_obj_from_op( iface )->ref );
}

static ULONG WINAPI async_obj_Release( async_obj_op_iface *iface )
{
    struct async_op_obj *impl = async_obj_from_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->handler) impl->handler->lpVtbl->Release( impl->handler );
        if (impl->result) IUnknown_Release( impl->result );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI async_obj_GetIids( async_obj_op_iface *iface, ULONG *count, IID **iids )
{
    struct async_op_obj *impl = async_obj_from_op( iface );
    const IID list[] = { impl->iid_op, IID_IAsyncInfo };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI async_obj_GetRuntimeClassName( async_obj_op_iface *iface, HSTRING *name )
{
    struct async_op_obj *impl = async_obj_from_op( iface );
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( impl->rcn, (UINT32)wcslen( impl->rcn ), name );
}

static HRESULT WINAPI async_obj_GetTrustLevel( async_obj_op_iface *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_obj_put_Completed( async_obj_op_iface *iface, async_obj_handler_iface *handler )
{
    struct async_op_obj *impl = async_obj_from_op( iface );
    AsyncStatus status;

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
    if (handler) handler->lpVtbl->AddRef( handler );
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
        handler->lpVtbl->Invoke( handler, iface, status );

    return S_OK;
}

static HRESULT WINAPI async_obj_get_Completed( async_obj_op_iface *iface, async_obj_handler_iface **handler )
{
    struct async_op_obj *impl = async_obj_from_op( iface );

    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        *handler = NULL;
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_obj_GetResults( async_obj_op_iface *iface, IUnknown **results )
{
    struct async_op_obj *impl = async_obj_from_op( iface );
    HRESULT hr;

    if (!results) return E_INVALIDARG;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    hr = impl->error_code;
    if (SUCCEEDED(hr) && impl->result)
    {
        *results = impl->result;
        IUnknown_AddRef( *results );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const async_obj_op_vtbl async_obj_vtbl =
{
    async_obj_QueryInterface,
    async_obj_AddRef,
    async_obj_Release,
    async_obj_GetIids,
    async_obj_GetRuntimeClassName,
    async_obj_GetTrustLevel,
    async_obj_put_Completed,
    async_obj_get_Completed,
    async_obj_GetResults,
};

static HRESULT WINAPI async_obj_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return async_obj_QueryInterface( &async_obj_from_info( iface )->op_iface, iid, out );
}

static ULONG WINAPI async_obj_info_AddRef( IAsyncInfo *iface )
{
    return async_obj_AddRef( &async_obj_from_info( iface )->op_iface );
}

static ULONG WINAPI async_obj_info_Release( IAsyncInfo *iface )
{
    return async_obj_Release( &async_obj_from_info( iface )->op_iface );
}

static HRESULT WINAPI async_obj_info_GetIids( IAsyncInfo *iface, ULONG *count, IID **iids )
{
    return async_obj_GetIids( &async_obj_from_info( iface )->op_iface, count, iids );
}

static HRESULT WINAPI async_obj_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *name )
{
    return async_obj_GetRuntimeClassName( &async_obj_from_info( iface )->op_iface, name );
}

static HRESULT WINAPI async_obj_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *level )
{
    return async_obj_GetTrustLevel( &async_obj_from_info( iface )->op_iface, level );
}

static HRESULT WINAPI async_obj_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    if (!id) return E_INVALIDARG;
    *id = async_obj_from_info( iface )->id;
    return S_OK;
}

static HRESULT WINAPI async_obj_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct async_op_obj *impl = async_obj_from_info( iface );
    if (!status) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *status = impl->status;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI async_obj_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    if (!error_code) return E_INVALIDARG;
    *error_code = async_obj_from_info( iface )->error_code;
    return S_OK;
}

static HRESULT WINAPI async_obj_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI async_obj_info_Close( IAsyncInfo *iface )
{
    struct async_op_obj *impl = async_obj_from_info( iface );
    async_obj_handler_iface *old;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) old->lpVtbl->Release( old );
    return S_OK;
}

static const IAsyncInfoVtbl async_obj_info_vtbl =
{
    async_obj_info_QueryInterface,
    async_obj_info_AddRef,
    async_obj_info_Release,
    async_obj_info_GetIids,
    async_obj_info_GetRuntimeClassName,
    async_obj_info_GetTrustLevel,
    async_obj_info_get_Id,
    async_obj_info_get_Status,
    async_obj_info_get_ErrorCode,
    async_obj_info_Cancel,
    async_obj_info_Close,
};

/* Takes ownership of caller's ref on `result` (or caller passes AddRef'd ptr) */
static HRESULT create_async_op_obj( REFIID iid_op, const WCHAR *rcn, HRESULT hr_res, IUnknown *result, void **out )
{
    struct async_op_obj *impl;

    if (!out)
    {
        if (result) IUnknown_Release( result );
        return E_INVALIDARG;
    }
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        if (result) IUnknown_Release( result );
        return E_OUTOFMEMORY;
    }

    impl->op_iface.lpVtbl = &async_obj_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_obj_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->iid_op = *iid_op;
    impl->rcn = rcn;
    impl->id = (UINT32)InterlockedIncrement( &launcher_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    if (SUCCEEDED(hr_res))
        impl->result = result;
    else if (result)
        IUnknown_Release( result );

    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->op_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );

    *out = &impl->op_iface;
    return S_OK;
}

/* =====================================================================
 * Empty IVectorView<AppInfo*> + IIterable<AppInfo*> + IIterator<AppInfo*>
 * ===================================================================== */
struct empty_appinfo_iter
{
    __FIIterator_1_Windows__CApplicationModel__CAppInfo IIterator_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_appinfo_iter *appinfo_iter_from_iface( __FIIterator_1_Windows__CApplicationModel__CAppInfo *i )
{
    return CONTAINING_RECORD( i, struct empty_appinfo_iter, IIterator_iface );
}

static HRESULT WINAPI appinfo_iter_QI( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface,
                                       REFIID iid, void **out )
{
    struct empty_appinfo_iter *impl = appinfo_iter_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIIterator_1_Windows__CApplicationModel__CAppInfo ))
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

static ULONG WINAPI appinfo_iter_AddRef( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface )
{
    return InterlockedIncrement( &appinfo_iter_from_iface( iface )->ref );
}

static ULONG WINAPI appinfo_iter_Release( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface )
{
    struct empty_appinfo_iter *impl = appinfo_iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI appinfo_iter_GetIids( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface,
                                            ULONG *count, IID **iids )
{
    const IID list[] = { IID___FIIterator_1_Windows__CApplicationModel__CAppInfo };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI appinfo_iter_GetRCN( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.AppInfo>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI appinfo_iter_GetTL( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI appinfo_iter_get_Current( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface, IAppInfo **val )
{
    if (!val) return E_INVALIDARG;
    *val = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI appinfo_iter_get_HasCurrent( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface, boolean *val )
{
    if (!val) return E_INVALIDARG;
    *val = FALSE;
    return S_OK;
}

static HRESULT WINAPI appinfo_iter_MoveNext( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface, boolean *val )
{
    if (!val) return E_INVALIDARG;
    *val = FALSE;
    return S_OK;
}

static HRESULT WINAPI appinfo_iter_GetMany( __FIIterator_1_Windows__CApplicationModel__CAppInfo *iface,
                                            UINT32 capacity, IAppInfo **items, UINT32 *actual )
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const __FIIterator_1_Windows__CApplicationModel__CAppInfoVtbl empty_appinfo_iter_vtbl =
{
    appinfo_iter_QI,
    appinfo_iter_AddRef,
    appinfo_iter_Release,
    appinfo_iter_GetIids,
    appinfo_iter_GetRCN,
    appinfo_iter_GetTL,
    appinfo_iter_get_Current,
    appinfo_iter_get_HasCurrent,
    appinfo_iter_MoveNext,
    appinfo_iter_GetMany,
};

struct empty_appinfo_view
{
    __FIVectorView_1_Windows__CApplicationModel__CAppInfo IVectorView_iface;
    __FIIterable_1_Windows__CApplicationModel__CAppInfo IIterable_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_appinfo_view *appinfo_view_from_view( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *i )
{
    return CONTAINING_RECORD( i, struct empty_appinfo_view, IVectorView_iface );
}

static inline struct empty_appinfo_view *appinfo_view_from_iter( __FIIterable_1_Windows__CApplicationModel__CAppInfo *i )
{
    return CONTAINING_RECORD( i, struct empty_appinfo_view, IIterable_iface );
}

static HRESULT WINAPI appinfo_view_QI( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface,
                                       REFIID iid, void **out )
{
    struct empty_appinfo_view *impl = appinfo_view_from_view( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIVectorView_1_Windows__CApplicationModel__CAppInfo ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_Windows__CApplicationModel__CAppInfo ))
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

static ULONG WINAPI appinfo_view_AddRef( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface )
{
    return InterlockedIncrement( &appinfo_view_from_view( iface )->ref );
}

static ULONG WINAPI appinfo_view_Release( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface )
{
    struct empty_appinfo_view *impl = appinfo_view_from_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI appinfo_view_GetIids( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface,
                                            ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIVectorView_1_Windows__CApplicationModel__CAppInfo,
        IID___FIIterable_1_Windows__CApplicationModel__CAppInfo,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI appinfo_view_GetRCN( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.AppInfo>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI appinfo_view_GetTL( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI appinfo_view_GetAt( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface,
                                          UINT32 index, IAppInfo **value )
{
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return E_BOUNDS;
}

static HRESULT WINAPI appinfo_view_get_Size( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface, UINT32 *size )
{
    if (!size) return E_INVALIDARG;
    *size = 0;
    return S_OK;
}

static HRESULT WINAPI appinfo_view_IndexOf( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface,
                                            IAppInfo *element, UINT32 *index, BOOLEAN *found )
{
    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI appinfo_view_GetMany( __FIVectorView_1_Windows__CApplicationModel__CAppInfo *iface,
                                            UINT32 start_index, UINT32 capacity, IAppInfo **items, UINT32 *actual )
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const __FIVectorView_1_Windows__CApplicationModel__CAppInfoVtbl empty_appinfo_view_vtbl =
{
    appinfo_view_QI,
    appinfo_view_AddRef,
    appinfo_view_Release,
    appinfo_view_GetIids,
    appinfo_view_GetRCN,
    appinfo_view_GetTL,
    appinfo_view_GetAt,
    appinfo_view_get_Size,
    appinfo_view_IndexOf,
    appinfo_view_GetMany,
};

static HRESULT WINAPI appinfo_iterable_QI( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface,
                                           REFIID iid, void **out )
{
    return appinfo_view_QI( &appinfo_view_from_iter( iface )->IVectorView_iface, iid, out );
}

static ULONG WINAPI appinfo_iterable_AddRef( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface )
{
    return appinfo_view_AddRef( &appinfo_view_from_iter( iface )->IVectorView_iface );
}

static ULONG WINAPI appinfo_iterable_Release( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface )
{
    return appinfo_view_Release( &appinfo_view_from_iter( iface )->IVectorView_iface );
}

static HRESULT WINAPI appinfo_iterable_GetIids( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface,
                                                ULONG *count, IID **iids )
{
    return appinfo_view_GetIids( &appinfo_view_from_iter( iface )->IVectorView_iface, count, iids );
}

static HRESULT WINAPI appinfo_iterable_GetRCN( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface, HSTRING *name )
{
    return appinfo_view_GetRCN( &appinfo_view_from_iter( iface )->IVectorView_iface, name );
}

static HRESULT WINAPI appinfo_iterable_GetTL( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface, TrustLevel *level )
{
    return appinfo_view_GetTL( &appinfo_view_from_iter( iface )->IVectorView_iface, level );
}

static HRESULT WINAPI appinfo_iterable_First( __FIIterable_1_Windows__CApplicationModel__CAppInfo *iface,
                                              __FIIterator_1_Windows__CApplicationModel__CAppInfo **value )
{
    struct empty_appinfo_iter *iter;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!(iter = calloc( 1, sizeof(*iter) ))) return E_OUTOFMEMORY;

    iter->IIterator_iface.lpVtbl = &empty_appinfo_iter_vtbl;
    iter->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&iter->IIterator_iface, &iter->ftm );
    InterlockedIncrement( &launcher_module_ref );
    *value = &iter->IIterator_iface;
    return S_OK;
}

static const __FIIterable_1_Windows__CApplicationModel__CAppInfoVtbl empty_appinfo_iterable_vtbl =
{
    appinfo_iterable_QI,
    appinfo_iterable_AddRef,
    appinfo_iterable_Release,
    appinfo_iterable_GetIids,
    appinfo_iterable_GetRCN,
    appinfo_iterable_GetTL,
    appinfo_iterable_First,
};

static HRESULT create_empty_appinfo_view_async( IInspectable **operation )
{
    struct empty_appinfo_view *view;
    void *op = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;

    if (!(view = calloc( 1, sizeof(*view) ))) return E_OUTOFMEMORY;
    view->IVectorView_iface.lpVtbl = &empty_appinfo_view_vtbl;
    view->IIterable_iface.lpVtbl = &empty_appinfo_iterable_vtbl;
    view->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&view->IVectorView_iface, &view->ftm );
    InterlockedIncrement( &launcher_module_ref );

    hr = create_async_op_obj(
        &IID___FIAsyncOperation_1___FIVectorView_1_Windows__CApplicationModel__CAppInfo,
        L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.AppInfo>>",
        S_OK, (IUnknown *)&view->IVectorView_iface, &op );
    if (FAILED(hr)) return hr;

    *operation = (IInspectable *)op;
    return S_OK;
}

/* =====================================================================
 * Mutable IVector<IStorageItem*> + IVectorView<IStorageItem*> + IIterator<IStorageItem*>
 * ===================================================================== */
struct storage_item_iter
{
    __FIIterator_1_Windows__CStorage__CIStorageItem IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    IStorageItem **items;
    UINT32 count;
    UINT32 pos;
};

static inline struct storage_item_iter *si_iter_from_iface( __FIIterator_1_Windows__CStorage__CIStorageItem *i )
{
    return CONTAINING_RECORD( i, struct storage_item_iter, IIterator_iface );
}

static HRESULT WINAPI si_iter_QI( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, REFIID iid, void **out )
{
    struct storage_item_iter *impl = si_iter_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIIterator_1_Windows__CStorage__CIStorageItem ))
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

static ULONG WINAPI si_iter_AddRef( __FIIterator_1_Windows__CStorage__CIStorageItem *iface )
{
    return InterlockedIncrement( &si_iter_from_iface( iface )->ref );
}

static ULONG WINAPI si_iter_Release( __FIIterator_1_Windows__CStorage__CIStorageItem *iface )
{
    struct storage_item_iter *impl = si_iter_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IStorageItem_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI si_iter_GetIids( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID___FIIterator_1_Windows__CStorage__CIStorageItem };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI si_iter_GetRCN( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IIterator`1<Windows.Storage.IStorageItem>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI si_iter_GetTL( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI si_iter_get_Current( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, IStorageItem **val )
{
    struct storage_item_iter *impl = si_iter_from_iface( iface );
    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (impl->pos >= impl->count) return E_BOUNDS;
    *val = impl->items[impl->pos];
    if (*val) IStorageItem_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI si_iter_get_HasCurrent( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, boolean *val )
{
    struct storage_item_iter *impl = si_iter_from_iface( iface );
    if (!val) return E_INVALIDARG;
    *val = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI si_iter_MoveNext( __FIIterator_1_Windows__CStorage__CIStorageItem *iface, boolean *val )
{
    struct storage_item_iter *impl = si_iter_from_iface( iface );
    if (!val) return E_INVALIDARG;
    if (impl->pos < impl->count) impl->pos++;
    *val = impl->pos < impl->count;
    return S_OK;
}

static HRESULT WINAPI si_iter_GetMany( __FIIterator_1_Windows__CStorage__CIStorageItem *iface,
                                       UINT32 capacity, IStorageItem **items, UINT32 *actual )
{
    struct storage_item_iter *impl = si_iter_from_iface( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (capacity && !items) return E_INVALIDARG;

    while (n < capacity && impl->pos < impl->count)
    {
        items[n] = impl->items[impl->pos++];
        if (items[n]) IStorageItem_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIIterator_1_Windows__CStorage__CIStorageItemVtbl si_iter_vtbl =
{
    si_iter_QI,
    si_iter_AddRef,
    si_iter_Release,
    si_iter_GetIids,
    si_iter_GetRCN,
    si_iter_GetTL,
    si_iter_get_Current,
    si_iter_get_HasCurrent,
    si_iter_MoveNext,
    si_iter_GetMany,
};

static HRESULT create_storage_item_iter( IStorageItem *const *src, UINT32 count,
                                         __FIIterator_1_Windows__CStorage__CIStorageItem **out )
{
    struct storage_item_iter *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(IStorageItem *) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = src[i];
            if (impl->items[i]) IStorageItem_AddRef( impl->items[i] );
        }
        impl->count = count;
    }

    impl->IIterator_iface.lpVtbl = &si_iter_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IIterator_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );
    *out = &impl->IIterator_iface;
    return S_OK;
}

struct storage_item_view
{
    __FIVectorView_1_Windows__CStorage__CIStorageItem IVectorView_iface;
    __FIIterable_1_Windows__CStorage__CIStorageItem IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    IStorageItem **items;
    UINT32 count;
};

static inline struct storage_item_view *si_view_from_view( __FIVectorView_1_Windows__CStorage__CIStorageItem *i )
{
    return CONTAINING_RECORD( i, struct storage_item_view, IVectorView_iface );
}

static inline struct storage_item_view *si_view_from_iter( __FIIterable_1_Windows__CStorage__CIStorageItem *i )
{
    return CONTAINING_RECORD( i, struct storage_item_view, IIterable_iface );
}

static HRESULT WINAPI si_view_QI( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface, REFIID iid, void **out )
{
    struct storage_item_view *impl = si_view_from_view( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIVectorView_1_Windows__CStorage__CIStorageItem ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_Windows__CStorage__CIStorageItem ))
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

static ULONG WINAPI si_view_AddRef( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface )
{
    return InterlockedIncrement( &si_view_from_view( iface )->ref );
}

static ULONG WINAPI si_view_Release( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface )
{
    struct storage_item_view *impl = si_view_from_view( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IStorageItem_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI si_view_GetIids( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIVectorView_1_Windows__CStorage__CIStorageItem,
        IID___FIIterable_1_Windows__CStorage__CIStorageItem,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI si_view_GetRCN( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.Storage.IStorageItem>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI si_view_GetTL( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI si_view_GetAt( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface,
                                     UINT32 index, IStorageItem **value )
{
    struct storage_item_view *impl = si_view_from_view( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (index >= impl->count) return E_BOUNDS;
    *value = impl->items[index];
    if (*value) IStorageItem_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI si_view_get_Size( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface, UINT32 *size )
{
    if (!size) return E_INVALIDARG;
    *size = si_view_from_view( iface )->count;
    return S_OK;
}

static HRESULT WINAPI si_view_IndexOf( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface,
                                       IStorageItem *element, UINT32 *index, BOOLEAN *found )
{
    struct storage_item_view *impl = si_view_from_view( iface );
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

static HRESULT WINAPI si_view_GetMany( __FIVectorView_1_Windows__CStorage__CIStorageItem *iface,
                                       UINT32 start_index, UINT32 capacity, IStorageItem **items, UINT32 *actual )
{
    struct storage_item_view *impl = si_view_from_view( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (capacity && !items) return E_INVALIDARG;

    while (n < capacity && start_index + n < impl->count)
    {
        items[n] = impl->items[start_index + n];
        if (items[n]) IStorageItem_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const __FIVectorView_1_Windows__CStorage__CIStorageItemVtbl si_view_vtbl =
{
    si_view_QI,
    si_view_AddRef,
    si_view_Release,
    si_view_GetIids,
    si_view_GetRCN,
    si_view_GetTL,
    si_view_GetAt,
    si_view_get_Size,
    si_view_IndexOf,
    si_view_GetMany,
};

static HRESULT WINAPI si_view_iter_QI( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, REFIID iid, void **out )
{
    return si_view_QI( &si_view_from_iter( iface )->IVectorView_iface, iid, out );
}

static ULONG WINAPI si_view_iter_AddRef( __FIIterable_1_Windows__CStorage__CIStorageItem *iface )
{
    return si_view_AddRef( &si_view_from_iter( iface )->IVectorView_iface );
}

static ULONG WINAPI si_view_iter_Release( __FIIterable_1_Windows__CStorage__CIStorageItem *iface )
{
    return si_view_Release( &si_view_from_iter( iface )->IVectorView_iface );
}

static HRESULT WINAPI si_view_iter_GetIids( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, ULONG *count, IID **iids )
{
    return si_view_GetIids( &si_view_from_iter( iface )->IVectorView_iface, count, iids );
}

static HRESULT WINAPI si_view_iter_GetRCN( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, HSTRING *name )
{
    return si_view_GetRCN( &si_view_from_iter( iface )->IVectorView_iface, name );
}

static HRESULT WINAPI si_view_iter_GetTL( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, TrustLevel *level )
{
    return si_view_GetTL( &si_view_from_iter( iface )->IVectorView_iface, level );
}

static HRESULT WINAPI si_view_iter_First( __FIIterable_1_Windows__CStorage__CIStorageItem *iface,
                                          __FIIterator_1_Windows__CStorage__CIStorageItem **value )
{
    struct storage_item_view *impl = si_view_from_iter( iface );
    return create_storage_item_iter( impl->items, impl->count, value );
}

static const __FIIterable_1_Windows__CStorage__CIStorageItemVtbl si_view_iterable_vtbl =
{
    si_view_iter_QI,
    si_view_iter_AddRef,
    si_view_iter_Release,
    si_view_iter_GetIids,
    si_view_iter_GetRCN,
    si_view_iter_GetTL,
    si_view_iter_First,
};

static HRESULT create_storage_item_view( IStorageItem *const *src, UINT32 count,
                                         __FIVectorView_1_Windows__CStorage__CIStorageItem **out )
{
    struct storage_item_view *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(IStorageItem *) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = src[i];
            if (impl->items[i]) IStorageItem_AddRef( impl->items[i] );
        }
        impl->count = count;
    }

    impl->IVectorView_iface.lpVtbl = &si_view_vtbl;
    impl->IIterable_iface.lpVtbl = &si_view_iterable_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IVectorView_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );
    *out = &impl->IVectorView_iface;
    return S_OK;
}

struct storage_item_vec
{
    __FIVector_1_Windows__CStorage__CIStorageItem IVector_iface;
    __FIIterable_1_Windows__CStorage__CIStorageItem IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    IStorageItem **items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct storage_item_vec *si_vec_from_vec( __FIVector_1_Windows__CStorage__CIStorageItem *i )
{
    return CONTAINING_RECORD( i, struct storage_item_vec, IVector_iface );
}

static inline struct storage_item_vec *si_vec_from_iter( __FIIterable_1_Windows__CStorage__CIStorageItem *i )
{
    return CONTAINING_RECORD( i, struct storage_item_vec, IIterable_iface );
}

static HRESULT si_vec_reserve( struct storage_item_vec *impl, UINT32 needed )
{
    UINT32 new_cap;
    IStorageItem **new_items;

    if (needed <= impl->capacity) return S_OK;
    new_cap = impl->capacity ? impl->capacity * 2 : 8;
    while (new_cap < needed) new_cap *= 2;
    new_items = realloc( impl->items, new_cap * sizeof(IStorageItem *) );
    if (!new_items) return E_OUTOFMEMORY;
    impl->items = new_items;
    impl->capacity = new_cap;
    return S_OK;
}

static HRESULT WINAPI si_vec_QI( __FIVector_1_Windows__CStorage__CIStorageItem *iface, REFIID iid, void **out )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID___FIVector_1_Windows__CStorage__CIStorageItem ))
    {
        *out = &impl->IVector_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID___FIIterable_1_Windows__CStorage__CIStorageItem ))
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

static ULONG WINAPI si_vec_AddRef( __FIVector_1_Windows__CStorage__CIStorageItem *iface )
{
    return InterlockedIncrement( &si_vec_from_vec( iface )->ref );
}

static ULONG WINAPI si_vec_Release( __FIVector_1_Windows__CStorage__CIStorageItem *iface )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IStorageItem_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI si_vec_GetIids( __FIVector_1_Windows__CStorage__CIStorageItem *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID___FIVector_1_Windows__CStorage__CIStorageItem,
        IID___FIIterable_1_Windows__CStorage__CIStorageItem,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI si_vec_GetRCN( __FIVector_1_Windows__CStorage__CIStorageItem *iface, HSTRING *name )
{
    static const WCHAR str[] = L"Windows.Foundation.Collections.IVector`1<Windows.Storage.IStorageItem>";
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( str, ARRAY_SIZE(str) - 1, name );
}

static HRESULT WINAPI si_vec_GetTL( __FIVector_1_Windows__CStorage__CIStorageItem *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI si_vec_GetAt( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                    UINT32 index, IStorageItem **value )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (index >= impl->count)
        hr = E_BOUNDS;
    else
    {
        *value = impl->items[index];
        if (*value) IStorageItem_AddRef( *value );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI si_vec_get_Size( __FIVector_1_Windows__CStorage__CIStorageItem *iface, UINT32 *size )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *size = impl->count;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI si_vec_GetView( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                      __FIVectorView_1_Windows__CStorage__CIStorageItem **value )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    HRESULT hr;

    AcquireSRWLockShared( &impl->lock );
    hr = create_storage_item_view( impl->items, impl->count, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI si_vec_IndexOf( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                      IStorageItem *element, UINT32 *index, BOOLEAN *found )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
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

static HRESULT WINAPI si_vec_SetAt( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                    UINT32 index, IStorageItem *value )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    IStorageItem *old = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[index];
    impl->items[index] = value;
    if (value) IStorageItem_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IStorageItem_Release( old );
    return S_OK;
}

static HRESULT WINAPI si_vec_InsertAt( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                       UINT32 index, IStorageItem *value )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    HRESULT hr;

    AcquireSRWLockExclusive( &impl->lock );
    if (index > impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    hr = si_vec_reserve( impl, impl->count + 1 );
    if (SUCCEEDED(hr))
    {
        if (index < impl->count)
            memmove( &impl->items[index + 1], &impl->items[index],
                     (impl->count - index) * sizeof(IStorageItem *) );
        impl->items[index] = value;
        if (value) IStorageItem_AddRef( value );
        impl->count++;
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI si_vec_RemoveAt( __FIVector_1_Windows__CStorage__CIStorageItem *iface, UINT32 index )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    IStorageItem *old;

    AcquireSRWLockExclusive( &impl->lock );
    if (index >= impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[index];
    if (index + 1 < impl->count)
        memmove( &impl->items[index], &impl->items[index + 1],
                 (impl->count - index - 1) * sizeof(IStorageItem *) );
    impl->count--;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IStorageItem_Release( old );
    return S_OK;
}

static HRESULT WINAPI si_vec_Append( __FIVector_1_Windows__CStorage__CIStorageItem *iface, IStorageItem *value )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    HRESULT hr;

    AcquireSRWLockExclusive( &impl->lock );
    hr = si_vec_reserve( impl, impl->count + 1 );
    if (SUCCEEDED(hr))
    {
        impl->items[impl->count++] = value;
        if (value) IStorageItem_AddRef( value );
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI si_vec_RemoveAtEnd( __FIVector_1_Windows__CStorage__CIStorageItem *iface )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    IStorageItem *old;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->count)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_BOUNDS;
    }
    old = impl->items[--impl->count];
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IStorageItem_Release( old );
    return S_OK;
}

static HRESULT WINAPI si_vec_Clear( __FIVector_1_Windows__CStorage__CIStorageItem *iface )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    IStorageItem **old_items;
    UINT32 old_count, i;

    AcquireSRWLockExclusive( &impl->lock );
    old_items = impl->items;
    old_count = impl->count;
    impl->items = NULL;
    impl->count = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
        if (old_items[i]) IStorageItem_Release( old_items[i] );
    free( old_items );
    return S_OK;
}

static HRESULT WINAPI si_vec_GetMany( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                      UINT32 start_index, UINT32 capacity, IStorageItem **items, UINT32 *actual )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    *actual = 0;
    if (capacity && !items) return E_INVALIDARG;

    AcquireSRWLockShared( &impl->lock );
    while (n < capacity && start_index + n < impl->count)
    {
        items[n] = impl->items[start_index + n];
        if (items[n]) IStorageItem_AddRef( items[n] );
        n++;
    }
    ReleaseSRWLockShared( &impl->lock );
    *actual = n;
    return S_OK;
}

static HRESULT WINAPI si_vec_ReplaceAll( __FIVector_1_Windows__CStorage__CIStorageItem *iface,
                                         UINT32 count, IStorageItem **items )
{
    struct storage_item_vec *impl = si_vec_from_vec( iface );
    IStorageItem **new_items = NULL, **old_items;
    UINT32 old_count, i;

    if (count && !items) return E_INVALIDARG;
    if (count)
    {
        if (!(new_items = calloc( count, sizeof(IStorageItem *) ))) return E_OUTOFMEMORY;
        for (i = 0; i < count; i++)
        {
            new_items[i] = items[i];
            if (new_items[i]) IStorageItem_AddRef( new_items[i] );
        }
    }

    AcquireSRWLockExclusive( &impl->lock );
    old_items = impl->items;
    old_count = impl->count;
    impl->items = new_items;
    impl->count = count;
    impl->capacity = count;
    ReleaseSRWLockExclusive( &impl->lock );

    for (i = 0; i < old_count; i++)
        if (old_items[i]) IStorageItem_Release( old_items[i] );
    free( old_items );
    return S_OK;
}

static const __FIVector_1_Windows__CStorage__CIStorageItemVtbl si_vec_vtbl =
{
    si_vec_QI,
    si_vec_AddRef,
    si_vec_Release,
    si_vec_GetIids,
    si_vec_GetRCN,
    si_vec_GetTL,
    si_vec_GetAt,
    si_vec_get_Size,
    si_vec_GetView,
    si_vec_IndexOf,
    si_vec_SetAt,
    si_vec_InsertAt,
    si_vec_RemoveAt,
    si_vec_Append,
    si_vec_RemoveAtEnd,
    si_vec_Clear,
    si_vec_GetMany,
    si_vec_ReplaceAll,
};

static HRESULT WINAPI si_vec_iter_QI( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, REFIID iid, void **out )
{
    return si_vec_QI( &si_vec_from_iter( iface )->IVector_iface, iid, out );
}

static ULONG WINAPI si_vec_iter_AddRef( __FIIterable_1_Windows__CStorage__CIStorageItem *iface )
{
    return si_vec_AddRef( &si_vec_from_iter( iface )->IVector_iface );
}

static ULONG WINAPI si_vec_iter_Release( __FIIterable_1_Windows__CStorage__CIStorageItem *iface )
{
    return si_vec_Release( &si_vec_from_iter( iface )->IVector_iface );
}

static HRESULT WINAPI si_vec_iter_GetIids( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, ULONG *count, IID **iids )
{
    return si_vec_GetIids( &si_vec_from_iter( iface )->IVector_iface, count, iids );
}

static HRESULT WINAPI si_vec_iter_GetRCN( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, HSTRING *name )
{
    return si_vec_GetRCN( &si_vec_from_iter( iface )->IVector_iface, name );
}

static HRESULT WINAPI si_vec_iter_GetTL( __FIIterable_1_Windows__CStorage__CIStorageItem *iface, TrustLevel *level )
{
    return si_vec_GetTL( &si_vec_from_iter( iface )->IVector_iface, level );
}

static HRESULT WINAPI si_vec_iter_First( __FIIterable_1_Windows__CStorage__CIStorageItem *iface,
                                         __FIIterator_1_Windows__CStorage__CIStorageItem **value )
{
    struct storage_item_vec *impl = si_vec_from_iter( iface );
    HRESULT hr;

    AcquireSRWLockShared( &impl->lock );
    hr = create_storage_item_iter( impl->items, impl->count, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const __FIIterable_1_Windows__CStorage__CIStorageItemVtbl si_vec_iterable_vtbl =
{
    si_vec_iter_QI,
    si_vec_iter_AddRef,
    si_vec_iter_Release,
    si_vec_iter_GetIids,
    si_vec_iter_GetRCN,
    si_vec_iter_GetTL,
    si_vec_iter_First,
};

static HRESULT create_storage_item_vector( __FIVector_1_Windows__CStorage__CIStorageItem **out )
{
    struct storage_item_vec *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IVector_iface.lpVtbl = &si_vec_vtbl;
    impl->IIterable_iface.lpVtbl = &si_vec_iterable_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IVector_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );
    *out = &impl->IVector_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.LaunchUriResult
 * ===================================================================== */
struct launch_uri_result
{
    ILaunchUriResult ILaunchUriResult_iface;
    IUnknown *ftm;
    LONG ref;
    LaunchUriStatus status;
    IPropertySet *result;
};

static inline struct launch_uri_result *lur_from_iface( ILaunchUriResult *iface )
{
    return CONTAINING_RECORD( iface, struct launch_uri_result, ILaunchUriResult_iface );
}

static HRESULT WINAPI lur_QI( ILaunchUriResult *iface, REFIID iid, void **out )
{
    struct launch_uri_result *impl = lur_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILaunchUriResult ))
    {
        *out = &impl->ILaunchUriResult_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lur_AddRef( ILaunchUriResult *iface )
{
    return InterlockedIncrement( &lur_from_iface( iface )->ref );
}

static ULONG WINAPI lur_Release( ILaunchUriResult *iface )
{
    struct launch_uri_result *impl = lur_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IPropertySet_Release( impl->result );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI lur_GetIids( ILaunchUriResult *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_ILaunchUriResult };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI lur_GetRCN( ILaunchUriResult *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_System_LaunchUriResult,
                                (UINT32)wcslen( RuntimeClass_Windows_System_LaunchUriResult ), name );
}

static HRESULT WINAPI lur_GetTL( ILaunchUriResult *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lur_get_Status( ILaunchUriResult *iface, LaunchUriStatus *value )
{
    if (!value) return E_INVALIDARG;
    *value = lur_from_iface( iface )->status;
    return S_OK;
}

static HRESULT WINAPI lur_get_Result( ILaunchUriResult *iface, IPropertySet **value )
{
    struct launch_uri_result *impl = lur_from_iface( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->result;
    if (*value) IPropertySet_AddRef( *value );
    return S_OK;
}

static const ILaunchUriResultVtbl lur_vtbl =
{
    lur_QI,
    lur_AddRef,
    lur_Release,
    lur_GetIids,
    lur_GetRCN,
    lur_GetTL,
    lur_get_Status,
    lur_get_Result,
};

static HRESULT create_launch_uri_result( LaunchUriStatus status, IPropertySet *result, ILaunchUriResult **out )
{
    struct launch_uri_result *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->ILaunchUriResult_iface.lpVtbl = &lur_vtbl;
    impl->ref = 1;
    impl->status = status;
    impl->result = result;
    if (result) IPropertySet_AddRef( result );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->ILaunchUriResult_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );

    *out = &impl->ILaunchUriResult_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.LauncherUIOptions
 * ===================================================================== */
struct launcher_ui_options
{
    ILauncherUIOptions ILauncherUIOptions_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    __FIReference_1_Point *invocation_point;
    __FIReference_1_Rect *selection_rect;
    Placement preferred_placement;
};

static inline struct launcher_ui_options *lui_from_iface( ILauncherUIOptions *iface )
{
    return CONTAINING_RECORD( iface, struct launcher_ui_options, ILauncherUIOptions_iface );
}

static HRESULT WINAPI lui_QI( ILauncherUIOptions *iface, REFIID iid, void **out )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILauncherUIOptions ))
    {
        *out = &impl->ILauncherUIOptions_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lui_AddRef( ILauncherUIOptions *iface )
{
    return InterlockedIncrement( &lui_from_iface( iface )->ref );
}

static ULONG WINAPI lui_Release( ILauncherUIOptions *iface )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->invocation_point) __FIReference_1_Point_Release( impl->invocation_point );
        if (impl->selection_rect) __FIReference_1_Rect_Release( impl->selection_rect );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI lui_GetIids( ILauncherUIOptions *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_ILauncherUIOptions };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI lui_GetRCN( ILauncherUIOptions *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_System_LauncherUIOptions,
                                (UINT32)wcslen( RuntimeClass_Windows_System_LauncherUIOptions ), name );
}

static HRESULT WINAPI lui_GetTL( ILauncherUIOptions *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lui_get_InvocationPoint( ILauncherUIOptions *iface, __FIReference_1_Point **value )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->invocation_point;
    if (*value) __FIReference_1_Point_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lui_put_InvocationPoint( ILauncherUIOptions *iface, __FIReference_1_Point *value )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    __FIReference_1_Point *old;

    AcquireSRWLockExclusive( &impl->lock );
    old = impl->invocation_point;
    impl->invocation_point = value;
    if (value) __FIReference_1_Point_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) __FIReference_1_Point_Release( old );
    return S_OK;
}

static HRESULT WINAPI lui_get_SelectionRect( ILauncherUIOptions *iface, __FIReference_1_Rect **value )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->selection_rect;
    if (*value) __FIReference_1_Rect_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lui_put_SelectionRect( ILauncherUIOptions *iface, __FIReference_1_Rect *value )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    __FIReference_1_Rect *old;

    AcquireSRWLockExclusive( &impl->lock );
    old = impl->selection_rect;
    impl->selection_rect = value;
    if (value) __FIReference_1_Rect_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) __FIReference_1_Rect_Release( old );
    return S_OK;
}

static HRESULT WINAPI lui_get_PreferredPlacement( ILauncherUIOptions *iface, Placement *value )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->preferred_placement;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lui_put_PreferredPlacement( ILauncherUIOptions *iface, Placement value )
{
    struct launcher_ui_options *impl = lui_from_iface( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->preferred_placement = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILauncherUIOptionsVtbl lui_vtbl =
{
    lui_QI,
    lui_AddRef,
    lui_Release,
    lui_GetIids,
    lui_GetRCN,
    lui_GetTL,
    lui_get_InvocationPoint,
    lui_put_InvocationPoint,
    lui_get_SelectionRect,
    lui_put_SelectionRect,
    lui_get_PreferredPlacement,
    lui_put_PreferredPlacement,
};

static HRESULT create_launcher_ui_options( ILauncherUIOptions **out )
{
    struct launcher_ui_options *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->ILauncherUIOptions_iface.lpVtbl = &lui_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->preferred_placement = Placement_Default;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->ILauncherUIOptions_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );
    *out = &impl->ILauncherUIOptions_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.LauncherOptions
 * ===================================================================== */
struct launcher_options
{
    ILauncherOptions ILauncherOptions_iface;
    ILauncherOptions2 ILauncherOptions2_iface;
    ILauncherOptions3 ILauncherOptions3_iface;
    ILauncherOptions4 ILauncherOptions4_iface;
    ILauncherViewOptions ILauncherViewOptions_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;

    boolean treat_as_untrusted;
    boolean display_app_picker;
    ILauncherUIOptions *ui;
    HSTRING preferred_pfn;
    HSTRING preferred_display_name;
    IUriRuntimeClass *fallback_uri;
    HSTRING content_type;
    HSTRING target_pfn;
    IUnknown *neighboring_files_query;
    boolean ignore_app_uri_handlers;
    boolean limit_picker;
    INT32 desired_remaining_view;
};

static inline struct launcher_options *lo_from_lo( ILauncherOptions *i )
{
    return CONTAINING_RECORD( i, struct launcher_options, ILauncherOptions_iface );
}

static inline struct launcher_options *lo_from_lo2( ILauncherOptions2 *i )
{
    return CONTAINING_RECORD( i, struct launcher_options, ILauncherOptions2_iface );
}

static inline struct launcher_options *lo_from_lo3( ILauncherOptions3 *i )
{
    return CONTAINING_RECORD( i, struct launcher_options, ILauncherOptions3_iface );
}

static inline struct launcher_options *lo_from_lo4( ILauncherOptions4 *i )
{
    return CONTAINING_RECORD( i, struct launcher_options, ILauncherOptions4_iface );
}

static inline struct launcher_options *lo_from_view( ILauncherViewOptions *i )
{
    return CONTAINING_RECORD( i, struct launcher_options, ILauncherViewOptions_iface );
}

static HRESULT WINAPI lo_QI( ILauncherOptions *iface, REFIID iid, void **out )
{
    struct launcher_options *impl = lo_from_lo( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILauncherOptions ))
    {
        *out = &impl->ILauncherOptions_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherOptions2 ))
    {
        *out = &impl->ILauncherOptions2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherOptions3 ))
    {
        *out = &impl->ILauncherOptions3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherOptions4 ))
    {
        *out = &impl->ILauncherOptions4_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherViewOptions ))
    {
        *out = &impl->ILauncherViewOptions_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lo_AddRef( ILauncherOptions *iface )
{
    return InterlockedIncrement( &lo_from_lo( iface )->ref );
}

static ULONG WINAPI lo_Release( ILauncherOptions *iface )
{
    struct launcher_options *impl = lo_from_lo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ui) ILauncherUIOptions_Release( impl->ui );
        if (impl->preferred_pfn) WindowsDeleteString( impl->preferred_pfn );
        if (impl->preferred_display_name) WindowsDeleteString( impl->preferred_display_name );
        if (impl->fallback_uri) IUriRuntimeClass_Release( impl->fallback_uri );
        if (impl->content_type) WindowsDeleteString( impl->content_type );
        if (impl->target_pfn) WindowsDeleteString( impl->target_pfn );
        if (impl->neighboring_files_query) IUnknown_Release( impl->neighboring_files_query );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI lo_GetIids( ILauncherOptions *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_ILauncherOptions,
        IID_ILauncherViewOptions,
        IID_ILauncherOptions2,
        IID_ILauncherOptions3,
        IID_ILauncherOptions4,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI lo_GetRCN( ILauncherOptions *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_System_LauncherOptions,
                                (UINT32)wcslen( RuntimeClass_Windows_System_LauncherOptions ), name );
}

static HRESULT WINAPI lo_GetTL( ILauncherOptions *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI lo_get_TreatAsUntrusted( ILauncherOptions *iface, boolean *value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->treat_as_untrusted;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_TreatAsUntrusted( ILauncherOptions *iface, boolean value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->treat_as_untrusted = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_DisplayApplicationPicker( ILauncherOptions *iface, boolean *value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->display_app_picker;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_DisplayApplicationPicker( ILauncherOptions *iface, boolean value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->display_app_picker = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_UI( ILauncherOptions *iface, ILauncherUIOptions **value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->ui)
        hr = create_launcher_ui_options( &impl->ui );
    if (SUCCEEDED(hr))
    {
        *value = impl->ui;
        ILauncherUIOptions_AddRef( *value );
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo_get_PreferredApplicationPackageFamilyName( ILauncherOptions *iface, HSTRING *value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->preferred_pfn, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo_put_PreferredApplicationPackageFamilyName( ILauncherOptions *iface, HSTRING value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->preferred_pfn, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo_get_PreferredApplicationDisplayName( ILauncherOptions *iface, HSTRING *value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->preferred_display_name, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo_put_PreferredApplicationDisplayName( ILauncherOptions *iface, HSTRING value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->preferred_display_name, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo_get_FallbackUri( ILauncherOptions *iface, IUriRuntimeClass **value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->fallback_uri;
    if (*value) IUriRuntimeClass_AddRef( *value );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_FallbackUri( ILauncherOptions *iface, IUriRuntimeClass *value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    IUriRuntimeClass *old;
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->fallback_uri;
    impl->fallback_uri = value;
    if (value) IUriRuntimeClass_AddRef( value );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}

static HRESULT WINAPI lo_get_ContentType( ILauncherOptions *iface, HSTRING *value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->content_type, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo_put_ContentType( ILauncherOptions *iface, HSTRING value )
{
    struct launcher_options *impl = lo_from_lo( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->content_type, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static const ILauncherOptionsVtbl lo_vtbl =
{
    lo_QI,
    lo_AddRef,
    lo_Release,
    lo_GetIids,
    lo_GetRCN,
    lo_GetTL,
    lo_get_TreatAsUntrusted,
    lo_put_TreatAsUntrusted,
    lo_get_DisplayApplicationPicker,
    lo_put_DisplayApplicationPicker,
    lo_get_UI,
    lo_get_PreferredApplicationPackageFamilyName,
    lo_put_PreferredApplicationPackageFamilyName,
    lo_get_PreferredApplicationDisplayName,
    lo_put_PreferredApplicationDisplayName,
    lo_get_FallbackUri,
    lo_put_FallbackUri,
    lo_get_ContentType,
    lo_put_ContentType,
};

/* ILauncherOptions2 */
static HRESULT WINAPI lo2_QI( ILauncherOptions2 *i, REFIID iid, void **out ) { return lo_QI( &lo_from_lo2( i )->ILauncherOptions_iface, iid, out ); }
static ULONG WINAPI lo2_AddRef( ILauncherOptions2 *i ) { return lo_AddRef( &lo_from_lo2( i )->ILauncherOptions_iface ); }
static ULONG WINAPI lo2_Release( ILauncherOptions2 *i ) { return lo_Release( &lo_from_lo2( i )->ILauncherOptions_iface ); }
static HRESULT WINAPI lo2_GetIids( ILauncherOptions2 *i, ULONG *c, IID **id ) { return lo_GetIids( &lo_from_lo2( i )->ILauncherOptions_iface, c, id ); }
static HRESULT WINAPI lo2_GetRCN( ILauncherOptions2 *i, HSTRING *n ) { return lo_GetRCN( &lo_from_lo2( i )->ILauncherOptions_iface, n ); }
static HRESULT WINAPI lo2_GetTL( ILauncherOptions2 *i, TrustLevel *l ) { return lo_GetTL( &lo_from_lo2( i )->ILauncherOptions_iface, l ); }

static HRESULT WINAPI lo2_get_TargetApplicationPackageFamilyName( ILauncherOptions2 *iface, HSTRING *value )
{
    struct launcher_options *impl = lo_from_lo2( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    hr = WindowsDuplicateString( impl->target_pfn, value );
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo2_put_TargetApplicationPackageFamilyName( ILauncherOptions2 *iface, HSTRING value )
{
    struct launcher_options *impl = lo_from_lo2( iface );
    HRESULT hr;
    AcquireSRWLockExclusive( &impl->lock );
    hr = replace_hstring( &impl->target_pfn, value );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI lo2_get_NeighboringFilesQuery( ILauncherOptions2 *iface,
                                                     __x_ABI_CWindows_CStorage_CSearch_CIStorageFileQueryResult **value )
{
    struct launcher_options *impl = lo_from_lo2( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = (__x_ABI_CWindows_CStorage_CSearch_CIStorageFileQueryResult *)impl->neighboring_files_query;
    if (impl->neighboring_files_query) IUnknown_AddRef( impl->neighboring_files_query );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo2_put_NeighboringFilesQuery( ILauncherOptions2 *iface,
                                                     __x_ABI_CWindows_CStorage_CSearch_CIStorageFileQueryResult *value )
{
    struct launcher_options *impl = lo_from_lo2( iface );
    IUnknown *old;
    AcquireSRWLockExclusive( &impl->lock );
    old = impl->neighboring_files_query;
    impl->neighboring_files_query = (IUnknown *)value;
    if (impl->neighboring_files_query) IUnknown_AddRef( impl->neighboring_files_query );
    ReleaseSRWLockExclusive( &impl->lock );
    if (old) IUnknown_Release( old );
    return S_OK;
}

static const ILauncherOptions2Vtbl lo2_vtbl =
{
    lo2_QI,
    lo2_AddRef,
    lo2_Release,
    lo2_GetIids,
    lo2_GetRCN,
    lo2_GetTL,
    lo2_get_TargetApplicationPackageFamilyName,
    lo2_put_TargetApplicationPackageFamilyName,
    lo2_get_NeighboringFilesQuery,
    lo2_put_NeighboringFilesQuery,
};

/* ILauncherOptions3 */
static HRESULT WINAPI lo3_QI( ILauncherOptions3 *i, REFIID iid, void **out ) { return lo_QI( &lo_from_lo3( i )->ILauncherOptions_iface, iid, out ); }
static ULONG WINAPI lo3_AddRef( ILauncherOptions3 *i ) { return lo_AddRef( &lo_from_lo3( i )->ILauncherOptions_iface ); }
static ULONG WINAPI lo3_Release( ILauncherOptions3 *i ) { return lo_Release( &lo_from_lo3( i )->ILauncherOptions_iface ); }
static HRESULT WINAPI lo3_GetIids( ILauncherOptions3 *i, ULONG *c, IID **id ) { return lo_GetIids( &lo_from_lo3( i )->ILauncherOptions_iface, c, id ); }
static HRESULT WINAPI lo3_GetRCN( ILauncherOptions3 *i, HSTRING *n ) { return lo_GetRCN( &lo_from_lo3( i )->ILauncherOptions_iface, n ); }
static HRESULT WINAPI lo3_GetTL( ILauncherOptions3 *i, TrustLevel *l ) { return lo_GetTL( &lo_from_lo3( i )->ILauncherOptions_iface, l ); }

static HRESULT WINAPI lo3_get_IgnoreAppUriHandlers( ILauncherOptions3 *iface, boolean *value )
{
    struct launcher_options *impl = lo_from_lo3( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->ignore_app_uri_handlers;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo3_put_IgnoreAppUriHandlers( ILauncherOptions3 *iface, boolean value )
{
    struct launcher_options *impl = lo_from_lo3( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->ignore_app_uri_handlers = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILauncherOptions3Vtbl lo3_vtbl =
{
    lo3_QI,
    lo3_AddRef,
    lo3_Release,
    lo3_GetIids,
    lo3_GetRCN,
    lo3_GetTL,
    lo3_get_IgnoreAppUriHandlers,
    lo3_put_IgnoreAppUriHandlers,
};

/* ILauncherOptions4 */
static HRESULT WINAPI lo4_QI( ILauncherOptions4 *i, REFIID iid, void **out ) { return lo_QI( &lo_from_lo4( i )->ILauncherOptions_iface, iid, out ); }
static ULONG WINAPI lo4_AddRef( ILauncherOptions4 *i ) { return lo_AddRef( &lo_from_lo4( i )->ILauncherOptions_iface ); }
static ULONG WINAPI lo4_Release( ILauncherOptions4 *i ) { return lo_Release( &lo_from_lo4( i )->ILauncherOptions_iface ); }
static HRESULT WINAPI lo4_GetIids( ILauncherOptions4 *i, ULONG *c, IID **id ) { return lo_GetIids( &lo_from_lo4( i )->ILauncherOptions_iface, c, id ); }
static HRESULT WINAPI lo4_GetRCN( ILauncherOptions4 *i, HSTRING *n ) { return lo_GetRCN( &lo_from_lo4( i )->ILauncherOptions_iface, n ); }
static HRESULT WINAPI lo4_GetTL( ILauncherOptions4 *i, TrustLevel *l ) { return lo_GetTL( &lo_from_lo4( i )->ILauncherOptions_iface, l ); }

static HRESULT WINAPI lo4_get_LimitPicker( ILauncherOptions4 *iface, boolean *value )
{
    struct launcher_options *impl = lo_from_lo4( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->limit_picker;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo4_put_LimitPicker( ILauncherOptions4 *iface, boolean value )
{
    struct launcher_options *impl = lo_from_lo4( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->limit_picker = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILauncherOptions4Vtbl lo4_vtbl =
{
    lo4_QI,
    lo4_AddRef,
    lo4_Release,
    lo4_GetIids,
    lo4_GetRCN,
    lo4_GetTL,
    lo4_get_LimitPicker,
    lo4_put_LimitPicker,
};

/* ILauncherViewOptions on LauncherOptions */
static HRESULT WINAPI lov_QI( ILauncherViewOptions *i, REFIID iid, void **out ) { return lo_QI( &lo_from_view( i )->ILauncherOptions_iface, iid, out ); }
static ULONG WINAPI lov_AddRef( ILauncherViewOptions *i ) { return lo_AddRef( &lo_from_view( i )->ILauncherOptions_iface ); }
static ULONG WINAPI lov_Release( ILauncherViewOptions *i ) { return lo_Release( &lo_from_view( i )->ILauncherOptions_iface ); }
static HRESULT WINAPI lov_GetIids( ILauncherViewOptions *i, ULONG *c, IID **id ) { return lo_GetIids( &lo_from_view( i )->ILauncherOptions_iface, c, id ); }
static HRESULT WINAPI lov_GetRCN( ILauncherViewOptions *i, HSTRING *n ) { return lo_GetRCN( &lo_from_view( i )->ILauncherOptions_iface, n ); }
static HRESULT WINAPI lov_GetTL( ILauncherViewOptions *i, TrustLevel *l ) { return lo_GetTL( &lo_from_view( i )->ILauncherOptions_iface, l ); }

static HRESULT WINAPI lov_get_DesiredRemainingView( ILauncherViewOptions *iface, INT32 *value )
{
    struct launcher_options *impl = lo_from_view( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->desired_remaining_view;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lov_put_DesiredRemainingView( ILauncherViewOptions *iface, INT32 value )
{
    struct launcher_options *impl = lo_from_view( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->desired_remaining_view = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILauncherViewOptionsVtbl lov_vtbl =
{
    lov_QI,
    lov_AddRef,
    lov_Release,
    lov_GetIids,
    lov_GetRCN,
    lov_GetTL,
    lov_get_DesiredRemainingView,
    lov_put_DesiredRemainingView,
};

static HRESULT create_launcher_options( IInspectable **out )
{
    struct launcher_options *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->ILauncherOptions_iface.lpVtbl = &lo_vtbl;
    impl->ILauncherOptions2_iface.lpVtbl = &lo2_vtbl;
    impl->ILauncherOptions3_iface.lpVtbl = &lo3_vtbl;
    impl->ILauncherOptions4_iface.lpVtbl = &lo4_vtbl;
    impl->ILauncherViewOptions_iface.lpVtbl = &lov_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->ILauncherOptions_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );

    *out = (IInspectable *)&impl->ILauncherOptions_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.FolderLauncherOptions
 * ===================================================================== */
struct folder_launcher_options
{
    IFolderLauncherOptions IFolderLauncherOptions_iface;
    ILauncherViewOptions ILauncherViewOptions_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    __FIVector_1_Windows__CStorage__CIStorageItem *items_to_select;
    INT32 desired_remaining_view;
};

static inline struct folder_launcher_options *flo_from_flo( IFolderLauncherOptions *i )
{
    return CONTAINING_RECORD( i, struct folder_launcher_options, IFolderLauncherOptions_iface );
}

static inline struct folder_launcher_options *flo_from_view( ILauncherViewOptions *i )
{
    return CONTAINING_RECORD( i, struct folder_launcher_options, ILauncherViewOptions_iface );
}

static HRESULT WINAPI flo_QI( IFolderLauncherOptions *iface, REFIID iid, void **out )
{
    struct folder_launcher_options *impl = flo_from_flo( iface );

    if (!out) return E_POINTER;
    if (is_reference_tracker( iid )) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IFolderLauncherOptions ))
    {
        *out = &impl->IFolderLauncherOptions_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherViewOptions ))
    {
        *out = &impl->ILauncherViewOptions_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI flo_AddRef( IFolderLauncherOptions *iface )
{
    return InterlockedIncrement( &flo_from_flo( iface )->ref );
}

static ULONG WINAPI flo_Release( IFolderLauncherOptions *iface )
{
    struct folder_launcher_options *impl = flo_from_flo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->items_to_select)
            __FIVector_1_Windows__CStorage__CIStorageItem_Release( impl->items_to_select );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        InterlockedDecrement( &launcher_module_ref );
    }
    return ref;
}

static HRESULT WINAPI flo_GetIids( IFolderLauncherOptions *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IFolderLauncherOptions, IID_ILauncherViewOptions };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI flo_GetRCN( IFolderLauncherOptions *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_System_FolderLauncherOptions,
                                (UINT32)wcslen( RuntimeClass_Windows_System_FolderLauncherOptions ), name );
}

static HRESULT WINAPI flo_GetTL( IFolderLauncherOptions *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI flo_get_ItemsToSelect( IFolderLauncherOptions *iface,
                                             __FIVector_1_Windows__CStorage__CIStorageItem **value )
{
    struct folder_launcher_options *impl = flo_from_flo( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->items_to_select;
    if (*value) __FIVector_1_Windows__CStorage__CIStorageItem_AddRef( *value );
    return S_OK;
}

static const IFolderLauncherOptionsVtbl flo_vtbl =
{
    flo_QI,
    flo_AddRef,
    flo_Release,
    flo_GetIids,
    flo_GetRCN,
    flo_GetTL,
    flo_get_ItemsToSelect,
};

static HRESULT WINAPI flov_QI( ILauncherViewOptions *i, REFIID iid, void **out ) { return flo_QI( &flo_from_view( i )->IFolderLauncherOptions_iface, iid, out ); }
static ULONG WINAPI flov_AddRef( ILauncherViewOptions *i ) { return flo_AddRef( &flo_from_view( i )->IFolderLauncherOptions_iface ); }
static ULONG WINAPI flov_Release( ILauncherViewOptions *i ) { return flo_Release( &flo_from_view( i )->IFolderLauncherOptions_iface ); }
static HRESULT WINAPI flov_GetIids( ILauncherViewOptions *i, ULONG *c, IID **id ) { return flo_GetIids( &flo_from_view( i )->IFolderLauncherOptions_iface, c, id ); }
static HRESULT WINAPI flov_GetRCN( ILauncherViewOptions *i, HSTRING *n ) { return flo_GetRCN( &flo_from_view( i )->IFolderLauncherOptions_iface, n ); }
static HRESULT WINAPI flov_GetTL( ILauncherViewOptions *i, TrustLevel *l ) { return flo_GetTL( &flo_from_view( i )->IFolderLauncherOptions_iface, l ); }

static HRESULT WINAPI flov_get_DesiredRemainingView( ILauncherViewOptions *iface, INT32 *value )
{
    struct folder_launcher_options *impl = flo_from_view( iface );
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->desired_remaining_view;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI flov_put_DesiredRemainingView( ILauncherViewOptions *iface, INT32 value )
{
    struct folder_launcher_options *impl = flo_from_view( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->desired_remaining_view = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILauncherViewOptionsVtbl flov_vtbl =
{
    flov_QI,
    flov_AddRef,
    flov_Release,
    flov_GetIids,
    flov_GetRCN,
    flov_GetTL,
    flov_get_DesiredRemainingView,
    flov_put_DesiredRemainingView,
};

static HRESULT create_folder_launcher_options( IInspectable **out )
{
    struct folder_launcher_options *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    hr = create_storage_item_vector( &impl->items_to_select );
    if (FAILED(hr))
    {
        free( impl );
        return hr;
    }

    impl->IFolderLauncherOptions_iface.lpVtbl = &flo_vtbl;
    impl->ILauncherViewOptions_iface.lpVtbl = &flov_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IFolderLauncherOptions_iface, &impl->ftm );
    InterlockedIncrement( &launcher_module_ref );

    *out = (IInspectable *)&impl->IFolderLauncherOptions_iface;
    return S_OK;
}

/* =====================================================================
 * Shell execution & scheme/file query helpers
 * ===================================================================== */
static BOOL launch_uri_from_hkcu( const WCHAR *target )
{
    WCHAR scheme[128], key_path[256], cmd_tmpl[1024], cmdline[2048];
    const WCHAR *colon, *p;
    size_t scheme_len, out_len = 0;
    DWORD type = 0, cb = sizeof(cmd_tmpl) - sizeof(WCHAR);
    HKEY hkey = NULL;
    BOOL replaced = FALSE;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    BOOL ok;

    if (!target) return FALSE;
    colon = wcschr( target, ':' );
    if (!colon) return FALSE;
    scheme_len = (size_t)(colon - target);
    /* Require >= 2 chars so Windows drive paths like C:\... are never treated as URI schemes */
    if (scheme_len < 2 || scheme_len >= ARRAY_SIZE(scheme)) return FALSE;
    for (p = target; p < colon; p++)
    {
        WCHAR c = *p;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (p > target && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'))))
            return FALSE;
    }

    memcpy( scheme, target, scheme_len * sizeof(WCHAR) );
    scheme[scheme_len] = 0;

    swprintf( key_path, ARRAY_SIZE(key_path), L"Software\\Classes\\%s\\shell\\open\\command", scheme );
    if (RegOpenKeyExW( HKEY_CURRENT_USER, key_path, 0, KEY_READ, &hkey ) != ERROR_SUCCESS)
        return FALSE;

    if (RegQueryValueExW( hkey, NULL, NULL, &type, (BYTE *)cmd_tmpl, &cb ) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || cb < sizeof(WCHAR))
    {
        RegCloseKey( hkey );
        return FALSE;
    }
    RegCloseKey( hkey );
    cmd_tmpl[cb / sizeof(WCHAR)] = 0;

    if (type == REG_EXPAND_SZ)
    {
        WCHAR expanded[1024];
        DWORD elen = ExpandEnvironmentStringsW( cmd_tmpl, expanded, ARRAY_SIZE(expanded) );
        if (elen > 0 && elen < ARRAY_SIZE(expanded))
            wcscpy( cmd_tmpl, expanded );
    }

    /* Substitute %1 / %L / %* with target URI */
    for (p = cmd_tmpl; *p && out_len + 1 < ARRAY_SIZE(cmdline); )
    {
        if (p[0] == '%' && (p[1] == '1' || p[1] == 'L' || p[1] == 'l' || p[1] == '*'))
        {
            size_t tlen = wcslen( target );
            if (out_len + tlen + 1 >= ARRAY_SIZE(cmdline)) return FALSE;
            memcpy( cmdline + out_len, target, tlen * sizeof(WCHAR) );
            out_len += tlen;
            p += 2;
            replaced = TRUE;
        }
        else
        {
            cmdline[out_len++] = *p++;
        }
    }
    if (!replaced)
    {
        size_t tlen = wcslen( target );
        if (out_len + tlen + 4 >= ARRAY_SIZE(cmdline)) return FALSE;
        cmdline[out_len++] = ' ';
        cmdline[out_len++] = '"';
        memcpy( cmdline + out_len, target, tlen * sizeof(WCHAR) );
        out_len += tlen;
        cmdline[out_len++] = '"';
    }
    cmdline[out_len] = 0;

    memset( &si, 0, sizeof(si) );
    si.cb = sizeof(si);
    memset( &pi, 0, sizeof(pi) );
    ok = CreateProcessW( NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi );
    TRACE( "HKCU fallback CreateProcessW(%s) -> %d (err %lu).\n",
           debugstr_w( cmdline ), ok, ok ? 0 : GetLastError() );
    if (ok)
    {
        CloseHandle( pi.hThread );
        CloseHandle( pi.hProcess );
    }
    return ok;
}

static BOOL shell_open_target( const WCHAR *target )
{
    HINSTANCE res;
    if (!target || !target[0]) return FALSE;
    res = ShellExecuteW( NULL, L"open", target, NULL, NULL, SW_SHOWNORMAL );
    TRACE( "ShellExecuteW(%s) -> %p.\n", debugstr_w( target ), res );
    if ((INT_PTR)res > 32) return TRUE;
    if ((INT_PTR)res == SE_ERR_NOASSOC)
        return launch_uri_from_hkcu( target );
    return FALSE;
}

static HRESULT launch_uri_internal( IUriRuntimeClass *uri, BOOL *launched )
{
    HSTRING raw_uri = NULL;
    const WCHAR *buf;
    HRESULT hr;

    *launched = FALSE;
    if (!uri) return E_INVALIDARG;

    hr = IUriRuntimeClass_get_RawUri( uri, &raw_uri );
    if (FAILED(hr)) return hr;

    buf = WindowsGetStringRawBuffer( raw_uri, NULL );
    if (buf && buf[0])
        *launched = shell_open_target( buf );
    WindowsDeleteString( raw_uri );
    return S_OK;
}

static HRESULT launch_storage_item_internal( IUnknown *item_unk, BOOL *launched )
{
    IStorageItem *item = NULL;
    HSTRING path = NULL;
    const WCHAR *buf;
    HRESULT hr;

    *launched = FALSE;
    if (!item_unk) return E_INVALIDARG;

    hr = IUnknown_QueryInterface( item_unk, &IID_IStorageItem, (void **)&item );
    if (FAILED(hr)) return hr;

    hr = IStorageItem_get_Path( item, &path );
    IStorageItem_Release( item );
    if (FAILED(hr)) return hr;

    buf = WindowsGetStringRawBuffer( path, NULL );
    if (buf && buf[0])
        *launched = shell_open_target( buf );
    WindowsDeleteString( path );
    return S_OK;
}

static HRESULT query_uri_scheme_support( IUriRuntimeClass *uri, LaunchQuerySupportStatus *status )
{
    HSTRING scheme = NULL;
    const WCHAR *buf;
    HKEY hkey = NULL;
    HRESULT hr;

    *status = LaunchQuerySupportStatus_NotSupported;
    if (!uri) return E_INVALIDARG;

    hr = IUriRuntimeClass_get_SchemeName( uri, &scheme );
    if (FAILED(hr)) return hr;

    buf = WindowsGetStringRawBuffer( scheme, NULL );
    if (buf && buf[0])
    {
        if (!_wcsicmp( buf, L"http" ) || !_wcsicmp( buf, L"https" ) || !_wcsicmp( buf, L"mailto" ))
        {
            *status = LaunchQuerySupportStatus_Available;
        }
        else if (RegOpenKeyExW( HKEY_CLASSES_ROOT, buf, 0, KEY_READ, &hkey ) == ERROR_SUCCESS)
        {
            RegCloseKey( hkey );
            *status = LaunchQuerySupportStatus_Available;
        }
        else
        {
            WCHAR hkcu_path[256];
            if (wcslen( buf ) < 200)
            {
                swprintf( hkcu_path, ARRAY_SIZE(hkcu_path), L"Software\\Classes\\%s", buf );
                if (RegOpenKeyExW( HKEY_CURRENT_USER, hkcu_path, 0, KEY_READ, &hkey ) == ERROR_SUCCESS)
                {
                    RegCloseKey( hkey );
                    *status = LaunchQuerySupportStatus_Available;
                }
            }
        }
    }
    WindowsDeleteString( scheme );
    return S_OK;
}

static HRESULT query_file_support_internal( IStorageFile *file, LaunchQuerySupportStatus *status )
{
    IStorageItem *item = NULL;
    HSTRING path = NULL;
    const WCHAR *buf, *ext;
    HKEY hkey = NULL;
    HRESULT hr;

    *status = LaunchQuerySupportStatus_NotSupported;
    if (!file) return E_INVALIDARG;

    hr = IStorageFile_QueryInterface( file, &IID_IStorageItem, (void **)&item );
    if (FAILED(hr)) return hr;

    hr = IStorageItem_get_Path( item, &path );
    IStorageItem_Release( item );
    if (FAILED(hr)) return hr;

    buf = WindowsGetStringRawBuffer( path, NULL );
    if (buf && buf[0])
    {
        ext = PathFindExtensionW( buf );
        if (ext && ext[0] == '.' && ext[1])
        {
            if (RegOpenKeyExW( HKEY_CLASSES_ROOT, ext, 0, KEY_READ, &hkey ) == ERROR_SUCCESS)
            {
                RegCloseKey( hkey );
                *status = LaunchQuerySupportStatus_Available;
            }
        }
    }
    WindowsDeleteString( path );
    return S_OK;
}

/* =====================================================================
 * Windows.System.Launcher Factory & Statics (1..5)
 * ===================================================================== */
struct launcher_factory
{
    IActivationFactory IActivationFactory_iface;
    ILauncherStatics ILauncherStatics_iface;
    ILauncherStatics2 ILauncherStatics2_iface;
    ILauncherStatics3 ILauncherStatics3_iface;
    ILauncherStatics4 ILauncherStatics4_iface;
    ILauncherStatics5 ILauncherStatics5_iface;
    LONG ref;
};

static inline struct launcher_factory *lf_from_af( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct launcher_factory, IActivationFactory_iface );
}

static inline struct launcher_factory *lf_from_s1( ILauncherStatics *i )
{
    return CONTAINING_RECORD( i, struct launcher_factory, ILauncherStatics_iface );
}

static inline struct launcher_factory *lf_from_s2( ILauncherStatics2 *i )
{
    return CONTAINING_RECORD( i, struct launcher_factory, ILauncherStatics2_iface );
}

static inline struct launcher_factory *lf_from_s3( ILauncherStatics3 *i )
{
    return CONTAINING_RECORD( i, struct launcher_factory, ILauncherStatics3_iface );
}

static inline struct launcher_factory *lf_from_s4( ILauncherStatics4 *i )
{
    return CONTAINING_RECORD( i, struct launcher_factory, ILauncherStatics4_iface );
}

static inline struct launcher_factory *lf_from_s5( ILauncherStatics5 *i )
{
    return CONTAINING_RECORD( i, struct launcher_factory, ILauncherStatics5_iface );
}

static HRESULT WINAPI lf_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct launcher_factory *impl = lf_from_af( iface );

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
    if (IsEqualGUID( iid, &IID_ILauncherStatics ))
    {
        *out = &impl->ILauncherStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherStatics2 ))
    {
        *out = &impl->ILauncherStatics2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherStatics3 ))
    {
        *out = &impl->ILauncherStatics3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherStatics4 ))
    {
        *out = &impl->ILauncherStatics4_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILauncherStatics5 ))
    {
        *out = &impl->ILauncherStatics5_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI lf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &lf_from_af( iface )->ref );
}

static ULONG WINAPI lf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &lf_from_af( iface )->ref );
}

static HRESULT WINAPI lf_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_ILauncherStatics,
        IID_ILauncherStatics2,
        IID_ILauncherStatics3,
        IID_ILauncherStatics4,
        IID_ILauncherStatics5,
    };
    return alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI lf_GetRCN( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_System_Launcher,
                                (UINT32)wcslen( RuntimeClass_Windows_System_Launcher ), name );
}

static HRESULT WINAPI lf_GetTL( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lf_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl launcher_af_vtbl =
{
    lf_QI,
    lf_AddRef,
    lf_Release,
    lf_GetIids,
    lf_GetRCN,
    lf_GetTL,
    lf_ActivateInstance,
};

/* ILauncherStatics */
static HRESULT WINAPI ls1_QI( ILauncherStatics *i, REFIID iid, void **out ) { return lf_QI( &lf_from_s1( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI ls1_AddRef( ILauncherStatics *i ) { return lf_AddRef( &lf_from_s1( i )->IActivationFactory_iface ); }
static ULONG WINAPI ls1_Release( ILauncherStatics *i ) { return lf_Release( &lf_from_s1( i )->IActivationFactory_iface ); }
static HRESULT WINAPI ls1_GetIids( ILauncherStatics *i, ULONG *c, IID **id ) { return lf_GetIids( &lf_from_s1( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI ls1_GetRCN( ILauncherStatics *i, HSTRING *n ) { return lf_GetRCN( &lf_from_s1( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI ls1_GetTL( ILauncherStatics *i, TrustLevel *l ) { return lf_GetTL( &lf_from_s1( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI ls1_LaunchFileAsync( ILauncherStatics *iface, IStorageFile *file,
                                           __FIAsyncOperation_1_boolean **operation )
{
    BOOL ok = FALSE;
    HRESULT hr;

    TRACE( "file %p, operation %p.\n", file, operation );
    if (!file || !operation) return E_INVALIDARG;
    hr = launch_storage_item_internal( (IUnknown *)file, &ok );
    if (FAILED(hr)) return hr;
    return create_async_op_bool( S_OK, ok ? TRUE : FALSE, operation );
}

static HRESULT WINAPI ls1_LaunchFileWithOptionsAsync( ILauncherStatics *iface, IStorageFile *file,
                                                      ILauncherOptions *options,
                                                      __FIAsyncOperation_1_boolean **operation )
{
    TRACE( "file %p, options %p, operation %p.\n", file, options, operation );
    return ls1_LaunchFileAsync( iface, file, operation );
}

static HRESULT WINAPI ls1_LaunchUriAsync( ILauncherStatics *iface, IUriRuntimeClass *uri,
                                          __FIAsyncOperation_1_boolean **operation )
{
    BOOL ok = FALSE;
    HRESULT hr;

    TRACE( "uri %p, operation %p.\n", uri, operation );
    if (!uri || !operation) return E_INVALIDARG;
    hr = launch_uri_internal( uri, &ok );
    if (FAILED(hr)) return hr;
    return create_async_op_bool( S_OK, ok ? TRUE : FALSE, operation );
}

static HRESULT WINAPI ls1_LaunchUriWithOptionsAsync( ILauncherStatics *iface, IUriRuntimeClass *uri,
                                                     ILauncherOptions *options,
                                                     __FIAsyncOperation_1_boolean **operation )
{
    TRACE( "uri %p, options %p, operation %p.\n", uri, options, operation );
    return ls1_LaunchUriAsync( iface, uri, operation );
}

static const ILauncherStaticsVtbl ls1_vtbl =
{
    ls1_QI,
    ls1_AddRef,
    ls1_Release,
    ls1_GetIids,
    ls1_GetRCN,
    ls1_GetTL,
    ls1_LaunchFileAsync,
    ls1_LaunchFileWithOptionsAsync,
    ls1_LaunchUriAsync,
    ls1_LaunchUriWithOptionsAsync,
};

/* ILauncherStatics2 */
static HRESULT WINAPI ls2_QI( ILauncherStatics2 *i, REFIID iid, void **out ) { return lf_QI( &lf_from_s2( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI ls2_AddRef( ILauncherStatics2 *i ) { return lf_AddRef( &lf_from_s2( i )->IActivationFactory_iface ); }
static ULONG WINAPI ls2_Release( ILauncherStatics2 *i ) { return lf_Release( &lf_from_s2( i )->IActivationFactory_iface ); }
static HRESULT WINAPI ls2_GetIids( ILauncherStatics2 *i, ULONG *c, IID **id ) { return lf_GetIids( &lf_from_s2( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI ls2_GetRCN( ILauncherStatics2 *i, HSTRING *n ) { return lf_GetRCN( &lf_from_s2( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI ls2_GetTL( ILauncherStatics2 *i, TrustLevel *l ) { return lf_GetTL( &lf_from_s2( i )->IActivationFactory_iface, l ); }

static HRESULT launch_uri_for_results_common( IUriRuntimeClass *uri,
                                              __FIAsyncOperation_1_Windows__CSystem__CLaunchUriResult **operation )
{
    BOOL ok = FALSE;
    ILaunchUriResult *res = NULL;
    HRESULT hr;

    if (!uri || !operation) return E_INVALIDARG;
    *operation = NULL;

    hr = launch_uri_internal( uri, &ok );
    if (FAILED(hr)) return hr;

    hr = create_launch_uri_result( ok ? LaunchUriStatus_Success : LaunchUriStatus_ProtocolUnavailable, NULL, &res );
    if (FAILED(hr)) return hr;

    return create_async_op_obj( &IID___FIAsyncOperation_1_Windows__CSystem__CLaunchUriResult,
                                L"Windows.Foundation.IAsyncOperation`1<Windows.System.LaunchUriResult>",
                                S_OK, (IUnknown *)res, (void **)operation );
}

static HRESULT WINAPI ls2_LaunchUriForResultsAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                    ILauncherOptions *options,
                                                    __FIAsyncOperation_1_Windows__CSystem__CLaunchUriResult **operation )
{
    TRACE( "uri %p, options %p, operation %p.\n", uri, options, operation );
    return launch_uri_for_results_common( uri, operation );
}

static HRESULT WINAPI ls2_LaunchUriForResultsWithDataAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                            ILauncherOptions *options, IPropertySet *input_data,
                                                            __FIAsyncOperation_1_Windows__CSystem__CLaunchUriResult **operation )
{
    TRACE( "uri %p, options %p, input_data %p, operation %p.\n", uri, options, input_data, operation );
    return launch_uri_for_results_common( uri, operation );
}

static HRESULT WINAPI ls2_LaunchUriWithDataAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                  ILauncherOptions *options, IPropertySet *input_data,
                                                  __FIAsyncOperation_1_boolean **operation )
{
    BOOL ok = FALSE;
    HRESULT hr;

    TRACE( "uri %p, options %p, input_data %p, operation %p.\n", uri, options, input_data, operation );
    if (!uri || !operation) return E_INVALIDARG;
    hr = launch_uri_internal( uri, &ok );
    if (FAILED(hr)) return hr;
    return create_async_op_bool( S_OK, ok ? TRUE : FALSE, operation );
}

static HRESULT WINAPI ls2_QueryUriSupportAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                LaunchQuerySupportType type,
                                                __FIAsyncOperation_1_LaunchQuerySupportStatus **operation )
{
    LaunchQuerySupportStatus status = LaunchQuerySupportStatus_NotSupported;
    HRESULT hr;

    TRACE( "uri %p, type %d, operation %p.\n", uri, type, operation );
    if (!uri || !operation) return E_INVALIDARG;
    hr = query_uri_scheme_support( uri, &status );
    if (FAILED(hr)) return hr;
    return create_async_op_enum( &IID___FIAsyncOperation_1_LaunchQuerySupportStatus,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.System.LaunchQuerySupportStatus>",
                                 S_OK, (INT32)status, (void **)operation );
}

static HRESULT WINAPI ls2_QueryUriSupportWithPackageFamilyNameAsync( ILauncherStatics2 *iface, IUriRuntimeClass *uri,
                                                                     LaunchQuerySupportType type,
                                                                     HSTRING package_family_name,
                                                                     __FIAsyncOperation_1_LaunchQuerySupportStatus **operation )
{
    TRACE( "uri %p, type %d, pfn %s, operation %p.\n",
           uri, type, debugstr_hstring( package_family_name ), operation );
    return ls2_QueryUriSupportAsync( iface, uri, type, operation );
}

static HRESULT WINAPI ls2_QueryFileSupportAsync( ILauncherStatics2 *iface, IStorageFile *file,
                                                 __FIAsyncOperation_1_LaunchQuerySupportStatus **operation )
{
    LaunchQuerySupportStatus status = LaunchQuerySupportStatus_NotSupported;
    HRESULT hr;

    TRACE( "file %p, operation %p.\n", file, operation );
    if (!file || !operation) return E_INVALIDARG;
    hr = query_file_support_internal( file, &status );
    if (FAILED(hr)) return hr;
    return create_async_op_enum( &IID___FIAsyncOperation_1_LaunchQuerySupportStatus,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.System.LaunchQuerySupportStatus>",
                                 S_OK, (INT32)status, (void **)operation );
}

static HRESULT WINAPI ls2_QueryFileSupportWithPackageFamilyNameAsync( ILauncherStatics2 *iface, IStorageFile *file,
                                                                      HSTRING package_family_name,
                                                                      __FIAsyncOperation_1_LaunchQuerySupportStatus **operation )
{
    TRACE( "file %p, pfn %s, operation %p.\n", file, debugstr_hstring( package_family_name ), operation );
    return ls2_QueryFileSupportAsync( iface, file, operation );
}

static HRESULT WINAPI ls2_FindUriSchemeHandlersAsync( ILauncherStatics2 *iface, HSTRING scheme,
                                                      IInspectable **operation )
{
    TRACE( "scheme %s, operation %p.\n", debugstr_hstring( scheme ), operation );
    if (!operation) return E_INVALIDARG;
    return create_empty_appinfo_view_async( operation );
}

static HRESULT WINAPI ls2_FindUriSchemeHandlersWithLaunchUriTypeAsync( ILauncherStatics2 *iface, HSTRING scheme,
                                                                       LaunchQuerySupportType type,
                                                                       IInspectable **operation )
{
    TRACE( "scheme %s, type %d, operation %p.\n", debugstr_hstring( scheme ), type, operation );
    if (!operation) return E_INVALIDARG;
    return create_empty_appinfo_view_async( operation );
}

static HRESULT WINAPI ls2_FindFileHandlersAsync( ILauncherStatics2 *iface, HSTRING extension,
                                                 IInspectable **operation )
{
    TRACE( "extension %s, operation %p.\n", debugstr_hstring( extension ), operation );
    if (!operation) return E_INVALIDARG;
    return create_empty_appinfo_view_async( operation );
}

static const ILauncherStatics2Vtbl ls2_vtbl =
{
    ls2_QI,
    ls2_AddRef,
    ls2_Release,
    ls2_GetIids,
    ls2_GetRCN,
    ls2_GetTL,
    ls2_LaunchUriForResultsAsync,
    ls2_LaunchUriForResultsWithDataAsync,
    ls2_LaunchUriWithDataAsync,
    ls2_QueryUriSupportAsync,
    ls2_QueryUriSupportWithPackageFamilyNameAsync,
    ls2_QueryFileSupportAsync,
    ls2_QueryFileSupportWithPackageFamilyNameAsync,
    ls2_FindUriSchemeHandlersAsync,
    ls2_FindUriSchemeHandlersWithLaunchUriTypeAsync,
    ls2_FindFileHandlersAsync,
};

/* ILauncherStatics3 */
static HRESULT WINAPI ls3_QI( ILauncherStatics3 *i, REFIID iid, void **out ) { return lf_QI( &lf_from_s3( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI ls3_AddRef( ILauncherStatics3 *i ) { return lf_AddRef( &lf_from_s3( i )->IActivationFactory_iface ); }
static ULONG WINAPI ls3_Release( ILauncherStatics3 *i ) { return lf_Release( &lf_from_s3( i )->IActivationFactory_iface ); }
static HRESULT WINAPI ls3_GetIids( ILauncherStatics3 *i, ULONG *c, IID **id ) { return lf_GetIids( &lf_from_s3( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI ls3_GetRCN( ILauncherStatics3 *i, HSTRING *n ) { return lf_GetRCN( &lf_from_s3( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI ls3_GetTL( ILauncherStatics3 *i, TrustLevel *l ) { return lf_GetTL( &lf_from_s3( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI ls3_LaunchFolderAsync( ILauncherStatics3 *iface, IStorageFolder *folder,
                                             __FIAsyncOperation_1_boolean **operation )
{
    BOOL ok = FALSE;
    HRESULT hr;

    TRACE( "folder %p, operation %p.\n", folder, operation );
    if (!folder || !operation) return E_INVALIDARG;
    hr = launch_storage_item_internal( (IUnknown *)folder, &ok );
    if (FAILED(hr)) return hr;
    return create_async_op_bool( S_OK, ok ? TRUE : FALSE, operation );
}

static HRESULT WINAPI ls3_LaunchFolderWithOptionsAsync( ILauncherStatics3 *iface, IStorageFolder *folder,
                                                        IFolderLauncherOptions *options,
                                                        __FIAsyncOperation_1_boolean **operation )
{
    TRACE( "folder %p, options %p, operation %p.\n", folder, options, operation );
    return ls3_LaunchFolderAsync( iface, folder, operation );
}

static const ILauncherStatics3Vtbl ls3_vtbl =
{
    ls3_QI,
    ls3_AddRef,
    ls3_Release,
    ls3_GetIids,
    ls3_GetRCN,
    ls3_GetTL,
    ls3_LaunchFolderAsync,
    ls3_LaunchFolderWithOptionsAsync,
};

/* ILauncherStatics4 */
static HRESULT WINAPI ls4_QI( ILauncherStatics4 *i, REFIID iid, void **out ) { return lf_QI( &lf_from_s4( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI ls4_AddRef( ILauncherStatics4 *i ) { return lf_AddRef( &lf_from_s4( i )->IActivationFactory_iface ); }
static ULONG WINAPI ls4_Release( ILauncherStatics4 *i ) { return lf_Release( &lf_from_s4( i )->IActivationFactory_iface ); }
static HRESULT WINAPI ls4_GetIids( ILauncherStatics4 *i, ULONG *c, IID **id ) { return lf_GetIids( &lf_from_s4( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI ls4_GetRCN( ILauncherStatics4 *i, HSTRING *n ) { return lf_GetRCN( &lf_from_s4( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI ls4_GetTL( ILauncherStatics4 *i, TrustLevel *l ) { return lf_GetTL( &lf_from_s4( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI ls4_QueryAppUriSupportAsync( ILauncherStatics4 *iface, IUriRuntimeClass *uri,
                                                   __FIAsyncOperation_1_LaunchQuerySupportStatus **operation )
{
    LaunchQuerySupportStatus status = LaunchQuerySupportStatus_NotSupported;
    HRESULT hr;

    TRACE( "uri %p, operation %p.\n", uri, operation );
    if (!uri || !operation) return E_INVALIDARG;
    hr = query_uri_scheme_support( uri, &status );
    if (FAILED(hr)) return hr;
    return create_async_op_enum( &IID___FIAsyncOperation_1_LaunchQuerySupportStatus,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.System.LaunchQuerySupportStatus>",
                                 S_OK, (INT32)status, (void **)operation );
}

static HRESULT WINAPI ls4_QueryAppUriSupportWithPackageFamilyNameAsync( ILauncherStatics4 *iface, IUriRuntimeClass *uri,
                                                                        HSTRING package_family_name,
                                                                        __FIAsyncOperation_1_LaunchQuerySupportStatus **operation )
{
    TRACE( "uri %p, pfn %s, operation %p.\n", uri, debugstr_hstring( package_family_name ), operation );
    return ls4_QueryAppUriSupportAsync( iface, uri, operation );
}

static HRESULT WINAPI ls4_FindAppUriHandlersAsync( ILauncherStatics4 *iface, IUriRuntimeClass *uri,
                                                   IInspectable **operation )
{
    TRACE( "uri %p, operation %p.\n", uri, operation );
    if (!uri || !operation) return E_INVALIDARG;
    return create_empty_appinfo_view_async( operation );
}

static HRESULT launch_uri_status_common( IUriRuntimeClass *uri, __FIAsyncOperation_1_LaunchUriStatus **operation )
{
    BOOL ok = FALSE;
    LaunchUriStatus status;
    HRESULT hr;

    if (!uri || !operation) return E_INVALIDARG;
    hr = launch_uri_internal( uri, &ok );
    if (FAILED(hr)) return hr;
    status = ok ? LaunchUriStatus_Success : LaunchUriStatus_ProtocolUnavailable;
    return create_async_op_enum( &IID___FIAsyncOperation_1_LaunchUriStatus,
                                 L"Windows.Foundation.IAsyncOperation`1<Windows.System.LaunchUriStatus>",
                                 S_OK, (INT32)status, (void **)operation );
}

static HRESULT WINAPI ls4_LaunchUriForUserAsync( ILauncherStatics4 *iface, IUser *user, IUriRuntimeClass *uri,
                                                 __FIAsyncOperation_1_LaunchUriStatus **operation )
{
    TRACE( "user %p, uri %p, operation %p.\n", user, uri, operation );
    return launch_uri_status_common( uri, operation );
}

static HRESULT WINAPI ls4_LaunchUriWithOptionsForUserAsync( ILauncherStatics4 *iface, IUser *user, IUriRuntimeClass *uri,
                                                            ILauncherOptions *options,
                                                            __FIAsyncOperation_1_LaunchUriStatus **operation )
{
    TRACE( "user %p, uri %p, options %p, operation %p.\n", user, uri, options, operation );
    return launch_uri_status_common( uri, operation );
}

static HRESULT WINAPI ls4_LaunchUriWithDataForUserAsync( ILauncherStatics4 *iface, IUser *user, IUriRuntimeClass *uri,
                                                         ILauncherOptions *options, IPropertySet *input_data,
                                                         __FIAsyncOperation_1_LaunchUriStatus **operation )
{
    TRACE( "user %p, uri %p, options %p, input_data %p, operation %p.\n", user, uri, options, input_data, operation );
    return launch_uri_status_common( uri, operation );
}

static HRESULT WINAPI ls4_LaunchUriForResultsForUserAsync( ILauncherStatics4 *iface, IUser *user, IUriRuntimeClass *uri,
                                                           ILauncherOptions *options,
                                                           __FIAsyncOperation_1_Windows__CSystem__CLaunchUriResult **operation )
{
    TRACE( "user %p, uri %p, options %p, operation %p.\n", user, uri, options, operation );
    return launch_uri_for_results_common( uri, operation );
}

static HRESULT WINAPI ls4_LaunchUriForResultsWithDataForUserAsync( ILauncherStatics4 *iface, IUser *user,
                                                                   IUriRuntimeClass *uri, ILauncherOptions *options,
                                                                   IPropertySet *input_data,
                                                                   __FIAsyncOperation_1_Windows__CSystem__CLaunchUriResult **operation )
{
    TRACE( "user %p, uri %p, options %p, input_data %p, operation %p.\n", user, uri, options, input_data, operation );
    return launch_uri_for_results_common( uri, operation );
}

static const ILauncherStatics4Vtbl ls4_vtbl =
{
    ls4_QI,
    ls4_AddRef,
    ls4_Release,
    ls4_GetIids,
    ls4_GetRCN,
    ls4_GetTL,
    ls4_QueryAppUriSupportAsync,
    ls4_QueryAppUriSupportWithPackageFamilyNameAsync,
    ls4_FindAppUriHandlersAsync,
    ls4_LaunchUriForUserAsync,
    ls4_LaunchUriWithOptionsForUserAsync,
    ls4_LaunchUriWithDataForUserAsync,
    ls4_LaunchUriForResultsForUserAsync,
    ls4_LaunchUriForResultsWithDataForUserAsync,
};

/* ILauncherStatics5 */
static HRESULT WINAPI ls5_QI( ILauncherStatics5 *i, REFIID iid, void **out ) { return lf_QI( &lf_from_s5( i )->IActivationFactory_iface, iid, out ); }
static ULONG WINAPI ls5_AddRef( ILauncherStatics5 *i ) { return lf_AddRef( &lf_from_s5( i )->IActivationFactory_iface ); }
static ULONG WINAPI ls5_Release( ILauncherStatics5 *i ) { return lf_Release( &lf_from_s5( i )->IActivationFactory_iface ); }
static HRESULT WINAPI ls5_GetIids( ILauncherStatics5 *i, ULONG *c, IID **id ) { return lf_GetIids( &lf_from_s5( i )->IActivationFactory_iface, c, id ); }
static HRESULT WINAPI ls5_GetRCN( ILauncherStatics5 *i, HSTRING *n ) { return lf_GetRCN( &lf_from_s5( i )->IActivationFactory_iface, n ); }
static HRESULT WINAPI ls5_GetTL( ILauncherStatics5 *i, TrustLevel *l ) { return lf_GetTL( &lf_from_s5( i )->IActivationFactory_iface, l ); }

static HRESULT WINAPI ls5_LaunchFolderPathAsync( ILauncherStatics5 *iface, HSTRING path,
                                                 __FIAsyncOperation_1_boolean **operation )
{
    const WCHAR *buf;
    BOOL ok;

    TRACE( "path %s, operation %p.\n", debugstr_hstring( path ), operation );
    if (!path || WindowsIsStringEmpty( path ) || !operation) return E_INVALIDARG;
    buf = WindowsGetStringRawBuffer( path, NULL );
    ok = shell_open_target( buf );
    return create_async_op_bool( S_OK, ok ? TRUE : FALSE, operation );
}

static HRESULT WINAPI ls5_LaunchFolderPathWithOptionsAsync( ILauncherStatics5 *iface, HSTRING path,
                                                            IFolderLauncherOptions *options,
                                                            __FIAsyncOperation_1_boolean **operation )
{
    TRACE( "path %s, options %p, operation %p.\n", debugstr_hstring( path ), options, operation );
    return ls5_LaunchFolderPathAsync( iface, path, operation );
}

static HRESULT WINAPI ls5_LaunchFolderPathForUserAsync( ILauncherStatics5 *iface, IUser *user, HSTRING path,
                                                        __FIAsyncOperation_1_boolean **operation )
{
    TRACE( "user %p, path %s, operation %p.\n", user, debugstr_hstring( path ), operation );
    return ls5_LaunchFolderPathAsync( iface, path, operation );
}

static HRESULT WINAPI ls5_LaunchFolderPathWithOptionsForUserAsync( ILauncherStatics5 *iface, IUser *user, HSTRING path,
                                                                   IFolderLauncherOptions *options,
                                                                   __FIAsyncOperation_1_boolean **operation )
{
    TRACE( "user %p, path %s, options %p, operation %p.\n", user, debugstr_hstring( path ), options, operation );
    return ls5_LaunchFolderPathAsync( iface, path, operation );
}

static const ILauncherStatics5Vtbl ls5_vtbl =
{
    ls5_QI,
    ls5_AddRef,
    ls5_Release,
    ls5_GetIids,
    ls5_GetRCN,
    ls5_GetTL,
    ls5_LaunchFolderPathAsync,
    ls5_LaunchFolderPathWithOptionsAsync,
    ls5_LaunchFolderPathForUserAsync,
    ls5_LaunchFolderPathWithOptionsForUserAsync,
};

static struct launcher_factory launcher_factory_inst =
{
    { &launcher_af_vtbl },
    { &ls1_vtbl },
    { &ls2_vtbl },
    { &ls3_vtbl },
    { &ls4_vtbl },
    { &ls5_vtbl },
    1,
};

/* =====================================================================
 * Default-activatable factories for LauncherOptions & FolderLauncherOptions
 * ===================================================================== */
struct simple_factory
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
    const WCHAR *class_name;
    TrustLevel trust_level;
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

static ULONG WINAPI sf_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &sf_from_af( iface )->ref );
}

static ULONG WINAPI sf_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &sf_from_af( iface )->ref );
}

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
    *level = sf_from_af( iface )->trust_level;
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

static struct simple_factory launcher_options_factory =
{
    { &simple_af_vtbl },
    1,
    RuntimeClass_Windows_System_LauncherOptions,
    PartialTrust,
    create_launcher_options,
};

static struct simple_factory folder_launcher_options_factory =
{
    { &simple_af_vtbl },
    1,
    RuntimeClass_Windows_System_FolderLauncherOptions,
    PartialTrust,
    create_folder_launcher_options,
};

/* =====================================================================
 * DLL Exports
 * ===================================================================== */
HRESULT WINAPI DllCanUnloadNow( void )
{
    TRACE( "module_ref=%ld.\n", launcher_module_ref );
    return launcher_module_ref ? S_FALSE : S_OK;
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

    if (!wcscmp( buffer, RuntimeClass_Windows_System_Launcher ))
        return IActivationFactory_QueryInterface( &launcher_factory_inst.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_System_LauncherOptions ))
        return IActivationFactory_QueryInterface( &launcher_options_factory.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );
    if (!wcscmp( buffer, RuntimeClass_Windows_System_FolderLauncherOptions ))
        return IActivationFactory_QueryInterface( &folder_launcher_options_factory.IActivationFactory_iface,
                                                  &IID_IActivationFactory, (void **)factory );

    return CLASS_E_CLASSNOTAVAILABLE;
}
