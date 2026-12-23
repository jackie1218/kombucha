/* WinRT Windows.Security.Authentication.Onlineid Implementation
 *
 * Copyright (C) 2024 Mohamad Al-Jaf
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

#include <stdio.h>
#include <stdlib.h>
#include "private.h"
#include "winreg.h"
#include "winhttp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(onlineid);

static LONG onlineid_async_id = 0;

/* =====================================================================
 * OnlineIdServiceTicket & OnlineIdSystemIdentity
 * ===================================================================== */
struct service_ticket
{
    IOnlineIdServiceTicket IOnlineIdServiceTicket_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING value;
    IOnlineIdServiceTicketRequest *request;
    INT32 error_code;
};

static inline struct service_ticket *st_from_iface( IOnlineIdServiceTicket *i )
{
    return CONTAINING_RECORD( i, struct service_ticket, IOnlineIdServiceTicket_iface );
}

static HRESULT WINAPI st_QueryInterface( IOnlineIdServiceTicket *iface, REFIID iid, void **out )
{
    struct service_ticket *impl = st_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IOnlineIdServiceTicket ))
    {
        *out = &impl->IOnlineIdServiceTicket_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI st_AddRef( IOnlineIdServiceTicket *i ) { return InterlockedIncrement( &st_from_iface( i )->ref ); }
static ULONG WINAPI st_Release( IOnlineIdServiceTicket *i )
{
    struct service_ticket *impl = st_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->value );
        if (impl->request) IOnlineIdServiceTicketRequest_Release( impl->request );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI st_GetIids( IOnlineIdServiceTicket *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IOnlineIdServiceTicket };
    return onlineid_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI st_GetRCN( IOnlineIdServiceTicket *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_OnlineId_OnlineIdServiceTicket;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI st_GetTL( IOnlineIdServiceTicket *i, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI st_get_Value( IOnlineIdServiceTicket *iface, HSTRING *value )
{
    struct service_ticket *impl = st_from_iface( iface );
    if (!value) return E_POINTER;
    if (!impl->value) return WindowsCreateString( L"", 0, value );
    return WindowsDuplicateString( impl->value, value );
}

static HRESULT WINAPI st_get_Request( IOnlineIdServiceTicket *iface, IOnlineIdServiceTicketRequest **value )
{
    struct service_ticket *impl = st_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->request;
    if (*value) IOnlineIdServiceTicketRequest_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI st_get_ErrorCode( IOnlineIdServiceTicket *iface, INT32 *value )
{
    if (!value) return E_POINTER;
    *value = st_from_iface( iface )->error_code;
    return S_OK;
}

static const IOnlineIdServiceTicketVtbl st_vtbl =
{
    st_QueryInterface, st_AddRef, st_Release, st_GetIids, st_GetRCN, st_GetTL,
    st_get_Value, st_get_Request, st_get_ErrorCode,
};

struct system_identity
{
    IOnlineIdSystemIdentity IOnlineIdSystemIdentity_iface;
    IUnknown *ftm;
    LONG ref;
    IOnlineIdServiceTicket *ticket;
    HSTRING id;
};

static inline struct system_identity *si_from_iface( IOnlineIdSystemIdentity *i )
{
    return CONTAINING_RECORD( i, struct system_identity, IOnlineIdSystemIdentity_iface );
}

static HRESULT WINAPI si_QueryInterface( IOnlineIdSystemIdentity *iface, REFIID iid, void **out )
{
    struct system_identity *impl = si_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IOnlineIdSystemIdentity ))
    {
        *out = &impl->IOnlineIdSystemIdentity_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI si_AddRef( IOnlineIdSystemIdentity *i ) { return InterlockedIncrement( &si_from_iface( i )->ref ); }
static ULONG WINAPI si_Release( IOnlineIdSystemIdentity *i )
{
    struct system_identity *impl = si_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->ticket) IOnlineIdServiceTicket_Release( impl->ticket );
        WindowsDeleteString( impl->id );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI si_GetIids( IOnlineIdSystemIdentity *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IOnlineIdSystemIdentity };
    return onlineid_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI si_GetRCN( IOnlineIdSystemIdentity *i, HSTRING *n )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_OnlineId_OnlineIdSystemIdentity;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), n );
}

static HRESULT WINAPI si_GetTL( IOnlineIdSystemIdentity *i, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI si_get_Ticket( IOnlineIdSystemIdentity *iface, IOnlineIdServiceTicket **value )
{
    struct system_identity *impl = si_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->ticket;
    if (*value) IOnlineIdServiceTicket_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI si_get_Id( IOnlineIdSystemIdentity *iface, HSTRING *value )
{
    struct system_identity *impl = si_from_iface( iface );
    if (!value) return E_POINTER;
    if (!impl->id) return WindowsCreateString( L"", 0, value );
    return WindowsDuplicateString( impl->id, value );
}

static const IOnlineIdSystemIdentityVtbl si_vtbl =
{
    si_QueryInterface, si_AddRef, si_Release, si_GetIids, si_GetRCN, si_GetTL,
    si_get_Ticket, si_get_Id,
};

static HRESULT system_identity_create( const WCHAR *token_val, const WCHAR *account_id,
                                       IOnlineIdServiceTicketRequest *request,
                                       IOnlineIdSystemIdentity **out )
{
    struct service_ticket *tk;
    struct system_identity *si;
    HRESULT hr;

    *out = NULL;
    if (!(tk = calloc( 1, sizeof(*tk) ))) return E_OUTOFMEMORY;
    tk->IOnlineIdServiceTicket_iface.lpVtbl = &st_vtbl;
    tk->ref = 1;
    if (request) { tk->request = request; IOnlineIdServiceTicketRequest_AddRef( request ); }
    hr = WindowsCreateString( token_val ? token_val : L"", token_val ? wcslen( token_val ) : 0, &tk->value );
    if (FAILED(hr)) { IOnlineIdServiceTicket_Release( &tk->IOnlineIdServiceTicket_iface ); return hr; }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&tk->IOnlineIdServiceTicket_iface, &tk->ftm );

    if (!(si = calloc( 1, sizeof(*si) )))
    {
        IOnlineIdServiceTicket_Release( &tk->IOnlineIdServiceTicket_iface );
        return E_OUTOFMEMORY;
    }
    si->IOnlineIdSystemIdentity_iface.lpVtbl = &si_vtbl;
    si->ref = 1;
    si->ticket = &tk->IOnlineIdServiceTicket_iface;
    hr = WindowsCreateString( account_id ? account_id : L"", account_id ? wcslen( account_id ) : 0, &si->id );
    if (FAILED(hr)) { IOnlineIdSystemIdentity_Release( &si->IOnlineIdSystemIdentity_iface ); return hr; }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&si->IOnlineIdSystemIdentity_iface, &si->ftm );
    *out = &si->IOnlineIdSystemIdentity_iface;
    return S_OK;
}

/* =====================================================================
 * OnlineIdSystemTicketResult
 * ===================================================================== */
struct ticket_result
{
    IOnlineIdSystemTicketResult IOnlineIdSystemTicketResult_iface;
    IUnknown *ftm;
    LONG ref;
    IOnlineIdSystemIdentity *identity;
    OnlineIdSystemTicketStatus status;
    HRESULT extended_error;
};

static inline struct ticket_result *tr_from_iface( IOnlineIdSystemTicketResult *iface )
{
    return CONTAINING_RECORD( iface, struct ticket_result, IOnlineIdSystemTicketResult_iface );
}

static HRESULT WINAPI tr_QueryInterface( IOnlineIdSystemTicketResult *iface, REFIID iid, void **out )
{
    struct ticket_result *impl = tr_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IOnlineIdSystemTicketResult ))
    {
        *out = &impl->IOnlineIdSystemTicketResult_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tr_AddRef( IOnlineIdSystemTicketResult *iface )
{
    return InterlockedIncrement( &tr_from_iface( iface )->ref );
}

static ULONG WINAPI tr_Release( IOnlineIdSystemTicketResult *iface )
{
    struct ticket_result *impl = tr_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->identity) IOnlineIdSystemIdentity_Release( impl->identity );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI tr_GetIids( IOnlineIdSystemTicketResult *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IOnlineIdSystemTicketResult };
    return onlineid_alloc_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI tr_GetRuntimeClassName( IOnlineIdSystemTicketResult *iface, HSTRING *name )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_OnlineId_OnlineIdSystemTicketResult;
    if (!name) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), name );
}

static HRESULT WINAPI tr_GetTrustLevel( IOnlineIdSystemTicketResult *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI tr_get_Identity( IOnlineIdSystemTicketResult *iface, IOnlineIdSystemIdentity **value )
{
    struct ticket_result *impl = tr_from_iface( iface );
    if (!value) return E_POINTER;
    *value = impl->identity;
    if (*value) IOnlineIdSystemIdentity_AddRef( *value );
    return S_OK;
}

static HRESULT WINAPI tr_get_Status( IOnlineIdSystemTicketResult *iface, OnlineIdSystemTicketStatus *value )
{
    if (!value) return E_POINTER;
    *value = tr_from_iface( iface )->status;
    return S_OK;
}

static HRESULT WINAPI tr_get_ExtendedError( IOnlineIdSystemTicketResult *iface, HRESULT *value )
{
    if (!value) return E_POINTER;
    *value = tr_from_iface( iface )->extended_error;
    return S_OK;
}

static const IOnlineIdSystemTicketResultVtbl tr_vtbl =
{
    tr_QueryInterface,
    tr_AddRef,
    tr_Release,
    tr_GetIids,
    tr_GetRuntimeClassName,
    tr_GetTrustLevel,
    tr_get_Identity,
    tr_get_Status,
    tr_get_ExtendedError,
};

static HRESULT ticket_result_create( IOnlineIdSystemIdentity *identity, OnlineIdSystemTicketStatus status,
                                     HRESULT extended_error, IOnlineIdSystemTicketResult **out )
{
    struct ticket_result *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IOnlineIdSystemTicketResult_iface.lpVtbl = &tr_vtbl;
    impl->ref = 1;
    impl->identity = identity;
    if (identity) IOnlineIdSystemIdentity_AddRef( identity );
    impl->status = status;
    impl->extended_error = extended_error;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IOnlineIdSystemTicketResult_iface, &impl->ftm );
    *out = &impl->IOnlineIdSystemTicketResult_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<OnlineIdSystemTicketResult*>
 * ===================================================================== */
struct ticket_async_op
{
    IAsyncOperation_OnlineIdSystemTicketResult IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IOnlineIdSystemTicketResult *result;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult *handler;
};

static inline struct ticket_async_op *op_from_iface( IAsyncOperation_OnlineIdSystemTicketResult *i )
{
    return CONTAINING_RECORD( i, struct ticket_async_op, IAsyncOperation_iface );
}

static inline struct ticket_async_op *op_from_info( IAsyncInfo *i )
{
    return CONTAINING_RECORD( i, struct ticket_async_op, IAsyncInfo_iface );
}

static HRESULT WINAPI op_QueryInterface( IAsyncOperation_OnlineIdSystemTicketResult *iface, REFIID iid, void **out )
{
    struct ticket_async_op *impl = op_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_OnlineIdSystemTicketResult ))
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

static ULONG WINAPI op_AddRef( IAsyncOperation_OnlineIdSystemTicketResult *i )
{
    return InterlockedIncrement( &op_from_iface( i )->ref );
}

static ULONG WINAPI op_Release( IAsyncOperation_OnlineIdSystemTicketResult *i )
{
    struct ticket_async_op *impl = op_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->handler) IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_Release( impl->handler );
        if (impl->result) IOnlineIdSystemTicketResult_Release( impl->result );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI op_GetIids( IAsyncOperation_OnlineIdSystemTicketResult *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IAsyncOperation_OnlineIdSystemTicketResult, IID_IAsyncInfo };
    return onlineid_alloc_iids( list, ARRAY_SIZE(list), c, id );
}

static HRESULT WINAPI op_GetRCN( IAsyncOperation_OnlineIdSystemTicketResult *i, HSTRING *n )
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString( L"Windows.Foundation.IAsyncOperation`1", 36, n );
}

static HRESULT WINAPI op_GetTL( IAsyncOperation_OnlineIdSystemTicketResult *i, TrustLevel *l )
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI op_put_Completed( IAsyncOperation_OnlineIdSystemTicketResult *iface,
                                        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult *handler )
{
    struct ticket_async_op *impl = op_from_iface( iface );
    AsyncStatus st;
    BOOL invoke_now;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed) { ReleaseSRWLockExclusive( &impl->lock ); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive( &impl->lock ); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_AddRef( handler );
    st = impl->status;
    invoke_now = (handler != NULL && st != Started);
    ReleaseSRWLockExclusive( &impl->lock );

    if (invoke_now)
    {
        IAsyncOperation_OnlineIdSystemTicketResult_AddRef( iface );
        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_AddRef( handler );
        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_Invoke( handler, iface, st );
        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_Release( handler );
        IAsyncOperation_OnlineIdSystemTicketResult_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI op_get_Completed( IAsyncOperation_OnlineIdSystemTicketResult *iface,
                                        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult **handler )
{
    struct ticket_async_op *impl = op_from_iface( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_AddRef( *handler );
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI op_GetResults( IAsyncOperation_OnlineIdSystemTicketResult *iface,
                                     IOnlineIdSystemTicketResult **results )
{
    struct ticket_async_op *impl = op_from_iface( iface );
    HRESULT hr;
    if (!results) return E_POINTER;
    *results = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed) { ReleaseSRWLockShared( &impl->lock ); return RO_E_CLOSED; }
    hr = impl->error_code;
    if (SUCCEEDED(hr) && impl->result)
    {
        *results = impl->result;
        IOnlineIdSystemTicketResult_AddRef( *results );
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncOperation_OnlineIdSystemTicketResultVtbl op_vtbl =
{
    op_QueryInterface,
    op_AddRef,
    op_Release,
    op_GetIids,
    op_GetRCN,
    op_GetTL,
    op_put_Completed,
    op_get_Completed,
    op_GetResults,
};

static HRESULT WINAPI opi_QI( IAsyncInfo *i, REFIID iid, void **o ) { return op_QueryInterface( &op_from_info( i )->IAsyncOperation_iface, iid, o ); }
static ULONG WINAPI opi_AddRef( IAsyncInfo *i ) { return op_AddRef( &op_from_info( i )->IAsyncOperation_iface ); }
static ULONG WINAPI opi_Release( IAsyncInfo *i ) { return op_Release( &op_from_info( i )->IAsyncOperation_iface ); }
static HRESULT WINAPI opi_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { return op_GetIids( &op_from_info( i )->IAsyncOperation_iface, c, id ); }
static HRESULT WINAPI opi_GetRCN( IAsyncInfo *i, HSTRING *n ) { return op_GetRCN( &op_from_info( i )->IAsyncOperation_iface, n ); }
static HRESULT WINAPI opi_GetTL( IAsyncInfo *i, TrustLevel *l ) { return op_GetTL( &op_from_info( i )->IAsyncOperation_iface, l ); }
static HRESULT WINAPI opi_get_Id( IAsyncInfo *i, UINT32 *id ) { if (!id) return E_POINTER; *id = op_from_info( i )->id; return S_OK; }
static HRESULT WINAPI opi_get_Status( IAsyncInfo *i, AsyncStatus *s ) { if (!s) return E_POINTER; *s = op_from_info( i )->status; return S_OK; }
static HRESULT WINAPI opi_get_ErrorCode( IAsyncInfo *i, HRESULT *e ) { if (!e) return E_POINTER; *e = op_from_info( i )->error_code; return S_OK; }
static HRESULT WINAPI opi_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI opi_Close( IAsyncInfo *i )
{
    struct ticket_async_op *impl = op_from_info( i );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    if (impl->result) { IOnlineIdSystemTicketResult_Release( impl->result ); impl->result = NULL; }
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IAsyncInfoVtbl opi_vtbl =
{
    opi_QI, opi_AddRef, opi_Release, opi_GetIids, opi_GetRCN, opi_GetTL,
    opi_get_Id, opi_get_Status, opi_get_ErrorCode, opi_Cancel, opi_Close,
};

static HRESULT ticket_async_op_create_pending( struct ticket_async_op **out )
{
    struct ticket_async_op *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &opi_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &onlineid_async_id );
    impl->status = Started;
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm );
    *out = impl;
    return S_OK;
}

static void ticket_async_op_complete( struct ticket_async_op *impl, HRESULT hr_res, IOnlineIdSystemTicketResult *result )
{
    IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult *handler = NULL;
    AsyncStatus st;

    AcquireSRWLockExclusive( &impl->lock );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    st = impl->status;
    if (SUCCEEDED(hr_res) && !impl->closed)
        impl->result = result;
    else if (result)
        IOnlineIdSystemTicketResult_Release( result );
    handler = impl->handler;
    if (handler) IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_AddRef( handler );
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncOperation_OnlineIdSystemTicketResult_AddRef( &impl->IAsyncOperation_iface );
        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_Invoke( handler, &impl->IAsyncOperation_iface, st );
        IAsyncOperationCompletedHandler_OnlineIdSystemTicketResult_Release( handler );
        IAsyncOperation_OnlineIdSystemTicketResult_Release( &impl->IAsyncOperation_iface );
    }
}

static HRESULT ticket_async_op_create( HRESULT hr_res, IOnlineIdSystemTicketResult *result,
                                       IAsyncOperation_OnlineIdSystemTicketResult **out )
{
    struct ticket_async_op *impl;
    if (!out) { if (result) IOnlineIdSystemTicketResult_Release( result ); return E_POINTER; }
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) { if (result) IOnlineIdSystemTicketResult_Release( result ); return E_OUTOFMEMORY; }
    impl->IAsyncOperation_iface.lpVtbl = &op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &opi_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &onlineid_async_id );
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IOnlineIdSystemTicketResult_Release( result );
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm );
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * OnlineIdSystemAuthenticator Statics Factory
 * ===================================================================== */
struct authenticator_statics
{
    IActivationFactory IActivationFactory_iface;
    IOnlineIdSystemAuthenticatorStatics IOnlineIdSystemAuthenticatorStatics_iface;
    LONG ref;
};

static inline struct authenticator_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct authenticator_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct authenticator_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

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

    if (IsEqualGUID( iid, &IID_IOnlineIdSystemAuthenticatorStatics ))
    {
        *out = &impl->IOnlineIdSystemAuthenticatorStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct authenticator_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct authenticator_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IOnlineIdSystemAuthenticatorStatics };
    return onlineid_alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (class_name) *class_name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

/* =====================================================================
 * OnlineIdSystemAuthenticatorForUser
 * ===================================================================== */
struct authenticator
{
    IOnlineIdSystemAuthenticatorForUser IOnlineIdSystemAuthenticatorForUser_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    GUID app_id;
    IUser *user;
};

static inline struct authenticator *impl_from_IOnlineIdSystemAuthenticatorForUser( IOnlineIdSystemAuthenticatorForUser *iface )
{
    return CONTAINING_RECORD( iface, struct authenticator, IOnlineIdSystemAuthenticatorForUser_iface );
}

static HRESULT WINAPI authenticator_QueryInterface( IOnlineIdSystemAuthenticatorForUser *iface, REFIID iid, void **out )
{
    struct authenticator *impl = impl_from_IOnlineIdSystemAuthenticatorForUser( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IOnlineIdSystemAuthenticatorForUser ))
    {
        *out = &impl->IOnlineIdSystemAuthenticatorForUser_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ) && impl->ftm)
        return IUnknown_QueryInterface( impl->ftm, iid, out );

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI authenticator_AddRef( IOnlineIdSystemAuthenticatorForUser *iface )
{
    struct authenticator *impl = impl_from_IOnlineIdSystemAuthenticatorForUser( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI authenticator_Release( IOnlineIdSystemAuthenticatorForUser *iface )
{
    struct authenticator *impl = impl_from_IOnlineIdSystemAuthenticatorForUser( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        if (impl->user) IUser_Release( impl->user );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI authenticator_GetIids( IOnlineIdSystemAuthenticatorForUser *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IOnlineIdSystemAuthenticatorForUser };
    return onlineid_alloc_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI authenticator_GetRuntimeClassName( IOnlineIdSystemAuthenticatorForUser *iface, HSTRING *class_name )
{
    const WCHAR *rcn = RuntimeClass_Windows_Security_Authentication_OnlineId_OnlineIdSystemAuthenticatorForUser;
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( rcn, wcslen( rcn ), class_name );
}

static HRESULT WINAPI authenticator_GetTrustLevel( IOnlineIdSystemAuthenticatorForUser *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

struct onlineid_ticket_work
{
    struct ticket_async_op *op;
    IOnlineIdServiceTicketRequest *request;
    BOOL is_device_ticket;
    WCHAR account_id[128];
    WCHAR client_id[128];
    WCHAR scope[512];
    WCHAR target_host[256];
    WCHAR target_policy[128];
    WCHAR *refresh_token;
};

static char *onlineid_wide_to_utf8( const WCHAR *w )
{
    int len;
    char *out;
    if (!w) w = L"";
    len = WideCharToMultiByte( CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL );
    if (len <= 0 || !(out = malloc( len ))) return NULL;
    WideCharToMultiByte( CP_UTF8, 0, w, -1, out, len, NULL, NULL );
    return out;
}

static BOOL onlineid_form_append( char **buf, SIZE_T *len, SIZE_T *cap, const char *k, const char *v )
{
    static const char hex[] = "0123456789ABCDEF";
    const unsigned char *p = (const unsigned char *)(v ? v : "");
    SIZE_T klen = strlen( k );
    SIZE_T vlen = strlen( v ? v : "" );
    SIZE_T need = *len + klen + vlen * 3 + 4;
    if (need > *cap)
    {
        SIZE_T ncap = need * 2;
        char *nb = realloc( *buf, ncap );
        if (!nb) return FALSE;
        *buf = nb;
        *cap = ncap;
    }
    if (*len) (*buf)[(*len)++] = '&';
    memcpy( *buf + *len, k, klen );
    *len += klen;
    (*buf)[(*len)++] = '=';
    while (*p)
    {
        unsigned char c = *p++;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~')
            (*buf)[(*len)++] = (char)c;
        else
        {
            (*buf)[(*len)++] = '%';
            (*buf)[(*len)++] = hex[c >> 4];
            (*buf)[(*len)++] = hex[c & 0x0f];
        }
    }
    (*buf)[*len] = 0;
    return TRUE;
}

static WCHAR *onlineid_json_extract_token( const char *json )
{
    const char *p = strstr( json, "\"access_token\"" );
    const char *q;
    char *utf8;
    int wlen;
    WCHAR *out;
    SIZE_T n = 0;

    if (!p) return NULL;
    p = strchr( p + 14, ':' );
    if (!p) return NULL;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') return NULL;
    p++;
    q = p;
    while (*q && *q != '"')
    {
        if (*q == '\\' && q[1]) q += 2;
        else q++;
    }
    utf8 = malloc( (SIZE_T)(q - p) + 1 );
    if (!utf8) return NULL;
    while (p < q)
    {
        if (*p == '\\' && p + 1 < q) { p++; utf8[n++] = *p++; }
        else utf8[n++] = *p++;
    }
    utf8[n] = 0;
    wlen = MultiByteToWideChar( CP_UTF8, 0, utf8, -1, NULL, 0 );
    out = (wlen > 0) ? malloc( wlen * sizeof(WCHAR) ) : NULL;
    if (out) MultiByteToWideChar( CP_UTF8, 0, utf8, -1, out, wlen );
    free( utf8 );
    return out;
}

static WCHAR *onlineid_exchange_refresh_token( const WCHAR *client_id, const WCHAR *refresh_token, const WCHAR *scope )
{
    static const WCHAR headers[] = L"Content-Type: application/x-www-form-urlencoded\r\nAccept: application/json\r\n";
    char *cid = onlineid_wide_to_utf8( client_id );
    char *rt = onlineid_wide_to_utf8( refresh_token );
    char *sc = onlineid_wide_to_utf8( scope );
    char *form = NULL, *resp = NULL;
    SIZE_T flen = 0, fcap = 0, rlen = 0, rcap = 0;
    HINTERNET hs = NULL, hc = NULL, hrq = NULL;
    DWORD status = 0, ssz = sizeof(status);
    WCHAR *tok = NULL;

    if (!rt || !rt[0]) goto done;
    onlineid_form_append( &form, &flen, &fcap, "grant_type", "refresh_token" );
    onlineid_form_append( &form, &flen, &fcap, "client_id", (cid && cid[0]) ? cid : "0000000048093EE3" );
    onlineid_form_append( &form, &flen, &fcap, "refresh_token", rt );
    if (sc && sc[0]) onlineid_form_append( &form, &flen, &fcap, "scope", sc );

    hs = WinHttpOpen( L"MicrosoftAccountTokenBroker/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!hs) goto done;
    WinHttpSetTimeouts( hs, 15000, 15000, 15000, 30000 );
    hc = WinHttpConnect( hs, L"login.live.com", INTERNET_DEFAULT_HTTPS_PORT, 0 );
    if (!hc) goto done;
    hrq = WinHttpOpenRequest( hc, L"POST", L"/oauth20_token.srf", NULL, WINHTTP_NO_REFERER,
                              WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE );
    if (!hrq) goto done;
    if (!WinHttpSendRequest( hrq, headers, (DWORD)-1, form, (DWORD)flen, (DWORD)flen, 0 ) ||
        !WinHttpReceiveResponse( hrq, NULL ))
        goto done;
    WinHttpQueryHeaders( hrq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                         WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX );
    if (status != 200) goto done;

    for (;;)
    {
        char chunk[4096];
        DWORD avail = 0, read = 0;
        if (!WinHttpQueryDataAvailable( hrq, &avail ) || !avail) break;
        if (avail > sizeof(chunk)) avail = sizeof(chunk);
        if (!WinHttpReadData( hrq, chunk, avail, &read ) || !read) break;
        if (rlen + read + 1 > rcap)
        {
            SIZE_T ncap = (rcap ? rcap * 2 : 8192);
            char *nb;
            while (ncap < rlen + read + 1) ncap *= 2;
            if (ncap > 512 * 1024 || !(nb = realloc( resp, ncap ))) break;
            resp = nb;
            rcap = ncap;
        }
        memcpy( resp + rlen, chunk, read );
        rlen += read;
        resp[rlen] = 0;
    }

    if (resp) tok = onlineid_json_extract_token( resp );

done:
    if (hrq) WinHttpCloseHandle( hrq );
    if (hc) WinHttpCloseHandle( hc );
    if (hs) WinHttpCloseHandle( hs );
    free( resp );
    free( form );
    free( cid );
    free( rt );
    free( sc );
    return tok;
}

static char *onlineid_http_post( const WCHAR *host, const WCHAR *path, const WCHAR *headers,
                                 const char *body, DWORD *out_status )
{
    HINTERNET hs = NULL, hc = NULL, hrq = NULL;
    DWORD status = 0, ssz = sizeof(status);
    char *resp = NULL;
    SIZE_T rlen = 0, rcap = 0;

    if (out_status) *out_status = 0;
    hs = WinHttpOpen( L"MicrosoftAccountTokenBroker/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!hs) goto done;
    WinHttpSetTimeouts( hs, 15000, 15000, 15000, 30000 );
    hc = WinHttpConnect( hs, host, INTERNET_DEFAULT_HTTPS_PORT, 0 );
    if (!hc) goto done;
    hrq = WinHttpOpenRequest( hc, L"POST", path, NULL, WINHTTP_NO_REFERER,
                              WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE );
    if (!hrq) goto done;
    if (!WinHttpSendRequest( hrq, headers, (DWORD)-1, (void *)body, (DWORD)strlen( body ),
                             (DWORD)strlen( body ), 0 ) ||
        !WinHttpReceiveResponse( hrq, NULL ))
        goto done;
    WinHttpQueryHeaders( hrq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                         WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX );
    if (out_status) *out_status = status;

    for (;;)
    {
        char chunk[4096];
        DWORD avail = 0, read = 0;
        if (!WinHttpQueryDataAvailable( hrq, &avail ) || !avail) break;
        if (avail > sizeof(chunk)) avail = sizeof(chunk);
        if (!WinHttpReadData( hrq, chunk, avail, &read ) || !read) break;
        if (rlen + read + 1 > rcap)
        {
            SIZE_T ncap = (rcap ? rcap * 2 : 8192);
            char *nb;
            while (ncap < rlen + read + 1) ncap *= 2;
            if (ncap > 512 * 1024 || !(nb = realloc( resp, ncap ))) break;
            resp = nb;
            rcap = ncap;
        }
        memcpy( resp + rlen, chunk, read );
        rlen += read;
        resp[rlen] = 0;
    }

done:
    if (hrq) WinHttpCloseHandle( hrq );
    if (hc) WinHttpCloseHandle( hc );
    if (hs) WinHttpCloseHandle( hs );
    return resp;
}

static void onlineid_gen_random_chars( char *dst, SIZE_T count, const char *alphabet )
{
    SIZE_T alen = strlen( alphabet ), i;
    ULONGLONG seed = GetTickCount64() ^ ((ULONGLONG)GetCurrentProcessId() << 32) ^ (ULONGLONG)GetCurrentThreadId();
    LARGE_INTEGER qpc;
    if (QueryPerformanceCounter( &qpc )) seed ^= (ULONGLONG)qpc.QuadPart * 6364136223846793005ULL;
    for (i = 0; i < count; i++)
    {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        dst[i] = alphabet[(seed >> 33) % alen];
    }
    dst[count] = 0;
}

static WCHAR *onlineid_extract_xml_bst( const char *xml )
{
    const char *tag, *gt, *end, *p;
    char *unesc;
    SIZE_T n = 0;
    int wlen;
    WCHAR *out;

    if (!xml) return NULL;
    tag = strstr( xml, "<wsse:BinarySecurityToken" );
    if (!tag) return NULL;
    gt = strchr( tag, '>' );
    if (!gt) return NULL;
    gt++;
    end = strstr( gt, "</wsse:BinarySecurityToken>" );
    if (!end || end <= gt) return NULL;

    unesc = malloc( (SIZE_T)(end - gt) + 1 );
    if (!unesc) return NULL;
    for (p = gt; p < end; )
    {
        if (*p == '&')
        {
            if (p + 5 <= end && !memcmp( p, "&amp;", 5 )) { unesc[n++] = '&'; p += 5; continue; }
            if (p + 4 <= end && !memcmp( p, "&lt;", 4 ))  { unesc[n++] = '<'; p += 4; continue; }
            if (p + 4 <= end && !memcmp( p, "&gt;", 4 ))  { unesc[n++] = '>'; p += 4; continue; }
            if (p + 6 <= end && !memcmp( p, "&quot;", 6 )) { unesc[n++] = '"'; p += 6; continue; }
        }
        unesc[n++] = *p++;
    }
    unesc[n] = 0;
    wlen = MultiByteToWideChar( CP_UTF8, 0, unesc, -1, NULL, 0 );
    out = (wlen > 0) ? malloc( wlen * sizeof(WCHAR) ) : NULL;
    if (out) MultiByteToWideChar( CP_UTF8, 0, unesc, -1, out, wlen );
    free( unesc );
    return out;
}

static BOOL onlineid_ensure_device_creds( char *uname, SIZE_T ulen, char *pwd, SIZE_T plen )
{
    static const WCHAR reg_path[] = L"Software\\Wine\\OnlineId\\Device";
    HKEY hkey = NULL;
    WCHAR wuser[64], wpwd[64];
    DWORD type = 0, sz;
    char body[512], *resp;
    DWORD status = 0;

    if (RegOpenKeyExW( HKEY_CURRENT_USER, reg_path, 0, KEY_READ, &hkey ) == ERROR_SUCCESS)
    {
        sz = sizeof(wuser);
        wuser[0] = wpwd[0] = 0;
        if (RegQueryValueExW( hkey, L"Username", NULL, &type, (BYTE *)wuser, &sz ) == ERROR_SUCCESS &&
            type == REG_SZ && wuser[0])
        {
            sz = sizeof(wpwd);
            if (RegQueryValueExW( hkey, L"Password", NULL, &type, (BYTE *)wpwd, &sz ) == ERROR_SUCCESS &&
                type == REG_SZ && wpwd[0])
            {
                WideCharToMultiByte( CP_UTF8, 0, wuser, -1, uname, (int)ulen, NULL, NULL );
                WideCharToMultiByte( CP_UTF8, 0, wpwd, -1, pwd, (int)plen, NULL, NULL );
                RegCloseKey( hkey );
                return TRUE;
            }
        }
        RegCloseKey( hkey );
    }

    memcpy( uname, "11", 2 );
    onlineid_gen_random_chars( uname + 2, 16, "0123456789abcdef" );
    onlineid_gen_random_chars( pwd, 16, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789" );

    snprintf( body, sizeof(body),
              "<DeviceAddRequest><ClientInfo name=\"MSA\" version=\"1.0\"/>"
              "<Authentication><Membername>%s</Membername><Password>%s</Password></Authentication>"
              "</DeviceAddRequest>", uname, pwd );

    resp = onlineid_http_post( L"login.live.com", L"/ppsecure/deviceaddcredential.srf",
                               L"Content-Type: text/xml; charset=utf-8\r\n", body, &status );
    if (!resp || status != 200 || !strstr( resp, "Success=\"true\"" ))
    {
        WARN( "deviceaddcredential.srf failed: status %lu\n", status );
        free( resp );
        return FALSE;
    }
    free( resp );

    if (RegCreateKeyExW( HKEY_CURRENT_USER, reg_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL ) == ERROR_SUCCESS)
    {
        MultiByteToWideChar( CP_UTF8, 0, uname, -1, wuser, ARRAY_SIZE(wuser) );
        MultiByteToWideChar( CP_UTF8, 0, pwd, -1, wpwd, ARRAY_SIZE(wpwd) );
        RegSetValueExW( hkey, L"Username", 0, REG_SZ, (const BYTE *)wuser, (DWORD)((wcslen( wuser ) + 1) * sizeof(WCHAR)) );
        RegSetValueExW( hkey, L"Password", 0, REG_SZ, (const BYTE *)wpwd, (DWORD)((wcslen( wpwd ) + 1) * sizeof(WCHAR)) );
        RegCloseKey( hkey );
    }
    return TRUE;
}

static WCHAR *onlineid_acquire_device_ticket( const WCHAR *target_host, const WCHAR *target_policy,
                                              WCHAR *out_acct_id, SIZE_T acct_len )
{
    char uname[64], pwd[64];
    char *host_u8 = onlineid_wide_to_utf8( target_host && target_host[0] ? target_host : L"user.auth.xboxlive.com" );
    char *pol_u8 = onlineid_wide_to_utf8( target_policy && target_policy[0] ? target_policy : L"MBI_SSL" );
    char *soap = NULL, *resp = NULL;
    DWORD status = 0;
    WCHAR *tok = NULL;

    if (!host_u8 || !pol_u8) goto done;
    if (!onlineid_ensure_device_creds( uname, sizeof(uname), pwd, sizeof(pwd) )) goto done;

    if (out_acct_id && acct_len)
        MultiByteToWideChar( CP_UTF8, 0, uname, -1, out_acct_id, (int)acct_len );

    soap = malloc( 4096 );
    if (!soap) goto done;
    snprintf( soap, 4096,
              "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
              "<s:Envelope xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\""
              " xmlns:wsse=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\""
              " xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\""
              " xmlns:wsp=\"http://schemas.xmlsoap.org/ws/2004/09/policy\""
              " xmlns:wsa=\"http://www.w3.org/2005/08/addressing\""
              " xmlns:wst=\"http://schemas.xmlsoap.org/ws/2005/02/trust\""
              " xmlns:ps=\"http://schemas.microsoft.com/Passport/SoapServices/PPCRL\">"
              "<s:Header>"
              "<wsa:Action s:mustUnderstand=\"1\">http://schemas.xmlsoap.org/ws/2005/02/trust/RST/Issue</wsa:Action>"
              "<wsa:To s:mustUnderstand=\"1\">https://login.live.com/RST2.srf</wsa:To>"
              "<ps:AuthInfo Id=\"PPAuthInfo\">"
              "<ps:HostingApp>{7108E71A-9926-4FCB-BCC9-9A9D3F32E423}</ps:HostingApp>"
              "<ps:BinaryVersion>6</ps:BinaryVersion>"
              "<ps:UIVersion>1</ps:UIVersion>"
              "<ps:Cookies></ps:Cookies>"
              "<ps:RequestParams>AQAAAAIAAABsYwQAAAAxMDMz</ps:RequestParams>"
              "</ps:AuthInfo>"
              "<wsse:Security>"
              "<wsse:UsernameToken wsu:Id=\"devicesoftware\">"
              "<wsse:Username>%s</wsse:Username>"
              "<wsse:Password>%s</wsse:Password>"
              "</wsse:UsernameToken>"
              "</wsse:Security>"
              "</s:Header>"
              "<s:Body>"
              "<ps:RequestMultipleSecurityTokens Id=\"RSTS\">"
              "<wst:RequestSecurityToken Id=\"RST0\">"
              "<wst:RequestType>http://schemas.xmlsoap.org/ws/2005/02/trust/Issue</wst:RequestType>"
              "<wsp:AppliesTo><wsa:EndpointReference><wsa:Address>http://Passport.NET/tb</wsa:Address></wsa:EndpointReference></wsp:AppliesTo>"
              "</wst:RequestSecurityToken>"
              "<wst:RequestSecurityToken Id=\"RST1\">"
              "<wst:RequestType>http://schemas.xmlsoap.org/ws/2005/02/trust/Issue</wst:RequestType>"
              "<wsp:AppliesTo><wsa:EndpointReference><wsa:Address>%s</wsa:Address></wsa:EndpointReference></wsp:AppliesTo>"
              "<wsp:PolicyReference URI=\"%s\"></wsp:PolicyReference>"
              "</wst:RequestSecurityToken>"
              "</ps:RequestMultipleSecurityTokens>"
              "</s:Body>"
              "</s:Envelope>", uname, pwd, host_u8, pol_u8 );

    resp = onlineid_http_post( L"login.live.com", L"/RST2.srf",
                               L"Content-Type: application/soap+xml; charset=utf-8\r\n", soap, &status );
    if (resp && status == 200)
        tok = onlineid_extract_xml_bst( resp );
    else
        WARN( "RST2.srf device ticket failed: status %lu\n", status );

done:
    free( resp );
    free( soap );
    free( host_u8 );
    free( pol_u8 );
    return tok;
}

static DWORD WINAPI onlineid_ticket_thread( void *param )
{
    struct onlineid_ticket_work *w = param;
    WCHAR *tok;
    IOnlineIdSystemIdentity *ident = NULL;
    IOnlineIdSystemTicketResult *res = NULL;

    if (w->is_device_ticket)
        tok = onlineid_acquire_device_ticket( w->target_host, w->target_policy, w->account_id, ARRAY_SIZE(w->account_id) );
    else
        tok = onlineid_exchange_refresh_token( w->client_id, w->refresh_token, w->scope );

    if (tok && tok[0] && SUCCEEDED(system_identity_create( tok, w->account_id, w->request, &ident )))
    {
        ticket_result_create( ident, OnlineIdSystemTicketStatus_Success, S_OK, &res );
        IOnlineIdSystemIdentity_Release( ident );
    }
    else
    {
        ticket_result_create( NULL, OnlineIdSystemTicketStatus_Error, ONL_E_SIGN_IN_REQUIRED, &res );
    }

    ticket_async_op_complete( w->op, S_OK, res );
    IAsyncOperation_OnlineIdSystemTicketResult_Release( &w->op->IAsyncOperation_iface );
    IOnlineIdServiceTicketRequest_Release( w->request );
    free( tok );
    free( w->refresh_token );
    free( w );
    return 0;
}

static BOOL onlineid_load_msa_account( WCHAR *acct_id, SIZE_T acct_len, WCHAR *client_id, SIZE_T cid_len,
                                       const WCHAR *want_scope, WCHAR **out_cached_token, WCHAR **out_refresh_token )
{
    HKEY root = NULL;
    DWORD idx = 0;

    if (out_cached_token) *out_cached_token = NULL;
    if (out_refresh_token) *out_refresh_token = NULL;
    if (RegOpenKeyExW( HKEY_CURRENT_USER, L"Software\\Wine\\WebAccountManager\\Accounts", 0, KEY_READ, &root ) != ERROR_SUCCESS)
        return FALSE;

    for (;;)
    {
        WCHAR name[256], auth[128], cscope[512];
        DWORD nlen = ARRAY_SIZE( name ), type = 0, sz;
        HKEY sub = NULL;

        if (RegEnumKeyExW( root, idx++, name, &nlen, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS) break;
        if (RegOpenKeyExW( root, name, 0, KEY_READ, &sub ) != ERROR_SUCCESS) continue;

        auth[0] = 0;
        sz = sizeof(auth);
        RegQueryValueExW( sub, L"Authority", NULL, &type, (BYTE *)auth, &sz );
        if (!auth[0] || !wcsicmp( auth, L"consumers" ))
        {
            WCHAR *rt = NULL, *ct = NULL;
            DWORD rtsz = 0;
            FILETIME ft;
            ULARGE_INTEGER ui;
            ULONGLONG now_s = 0, exp_s = 0;
            DWORD qsz = sizeof(exp_s);

            if (RegQueryValueExW( sub, L"RefreshToken", NULL, &type, NULL, &rtsz ) == ERROR_SUCCESS &&
                type == REG_SZ && rtsz > sizeof(WCHAR))
            {
                rt = malloc( rtsz + sizeof(WCHAR) );
                if (rt && RegQueryValueExW( sub, L"RefreshToken", NULL, &type, (BYTE *)rt, &rtsz ) == ERROR_SUCCESS)
                    rt[rtsz / sizeof(WCHAR)] = 0;
                else { free( rt ); rt = NULL; }
            }

            GetSystemTimeAsFileTime( &ft );
            ui.LowPart = ft.dwLowDateTime;
            ui.HighPart = ft.dwHighDateTime;
            if (ui.QuadPart > 116444736000000000ULL)
                now_s = (ui.QuadPart - 116444736000000000ULL) / 10000000ULL;

            cscope[0] = 0;
            sz = sizeof(cscope);
            if (out_cached_token && want_scope &&
                RegQueryValueExW( sub, L"CachedScope", NULL, &type, (BYTE *)cscope, &sz ) == ERROR_SUCCESS &&
                !wcsicmp( cscope, want_scope ) &&
                RegQueryValueExW( sub, L"CachedExpiresAt", NULL, &type, (BYTE *)&exp_s, &qsz ) == ERROR_SUCCESS &&
                exp_s > now_s + 30)
            {
                DWORD tsz = 0;
                if (RegQueryValueExW( sub, L"CachedToken", NULL, &type, NULL, &tsz ) == ERROR_SUCCESS &&
                    type == REG_SZ && tsz > sizeof(WCHAR))
                {
                    ct = malloc( tsz + sizeof(WCHAR) );
                    if (ct && RegQueryValueExW( sub, L"CachedToken", NULL, &type, (BYTE *)ct, &tsz ) == ERROR_SUCCESS)
                        ct[tsz / sizeof(WCHAR)] = 0;
                    else { free( ct ); ct = NULL; }
                }
            }

            if (rt || ct)
            {
                lstrcpynW( acct_id, name, (int)acct_len );
                sz = (DWORD)(acct_len * sizeof(WCHAR));
                RegQueryValueExW( sub, L"AccountId", NULL, &type, (BYTE *)acct_id, &sz );
                client_id[0] = 0;
                sz = (DWORD)(cid_len * sizeof(WCHAR));
                RegQueryValueExW( sub, L"ClientId", NULL, &type, (BYTE *)client_id, &sz );

                if (out_cached_token) *out_cached_token = ct;
                else free( ct );
                if (out_refresh_token) *out_refresh_token = rt;
                else free( rt );
                RegCloseKey( sub );
                RegCloseKey( root );
                return TRUE;
            }
        }
        RegCloseKey( sub );
    }

    RegCloseKey( root );
    return FALSE;
}

static HRESULT WINAPI authenticator_GetTicketAsync( IOnlineIdSystemAuthenticatorForUser *iface, IOnlineIdServiceTicketRequest *request,
                                                    IAsyncOperation_OnlineIdSystemTicketResult **operation )
{
    IOnlineIdSystemTicketResult *result = NULL;
    HSTRING hsvc = NULL, hpol = NULL;
    const WCHAR *svc_s = L"", *pol_s = L"MBI_SSL";
    WCHAR scope[512], acct_id[128], client_id[128];
    WCHAR *cached_tok = NULL, *refresh_tok = NULL;
    HRESULT hr;

    TRACE( "iface %p, request %p, operation %p.\n", iface, request, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!request) return E_INVALIDARG;

    if (SUCCEEDED(IOnlineIdServiceTicketRequest_get_Service( request, &hsvc )) && hsvc)
        svc_s = WindowsGetStringRawBuffer( hsvc, NULL );
    if (SUCCEEDED(IOnlineIdServiceTicketRequest_get_Policy( request, &hpol )) && hpol)
    {
        const WCHAR *p = WindowsGetStringRawBuffer( hpol, NULL );
        if (p && p[0]) pol_s = p;
    }
    if (!wcsnicmp( svc_s, L"service::", 9 ))
    {
        const WCHAR *amp = wcschr( svc_s, '&' );
        SIZE_T len = amp ? (SIZE_T)(amp - svc_s) : wcslen( svc_s );
        if (len >= ARRAY_SIZE( scope )) len = ARRAY_SIZE( scope ) - 1;
        memcpy( scope, svc_s, len * sizeof(WCHAR) );
        scope[len] = 0;

        /* Advanced service ticket request with api-version=2.0 (e.g. Xbox XAL
         * GetDeviceTicket: "service::user.auth.xboxlive.com::MBI_SSL&api-version=2.0")
         * acquires a Windows MSA device ticket via login.live.com RST2.srf. */
        if (amp && wcsstr( amp, L"api-version=2.0" ))
        {
            struct ticket_async_op *op = NULL;
            struct onlineid_ticket_work *w = calloc( 1, sizeof(*w) );
            const WCHAR *host_start = scope + 9;
            const WCHAR *sep = wcsstr( host_start, L"::" );
            HANDLE thr;

            WindowsDeleteString( hsvc );
            WindowsDeleteString( hpol );

            if (w && SUCCEEDED(ticket_async_op_create_pending( &op )))
            {
                w->op = op;
                IAsyncOperation_OnlineIdSystemTicketResult_AddRef( &op->IAsyncOperation_iface );
                w->request = request;
                IOnlineIdServiceTicketRequest_AddRef( request );
                w->is_device_ticket = TRUE;
                if (sep)
                {
                    SIZE_T hlen = (SIZE_T)(sep - host_start);
                    if (hlen >= ARRAY_SIZE( w->target_host )) hlen = ARRAY_SIZE( w->target_host ) - 1;
                    memcpy( w->target_host, host_start, hlen * sizeof(WCHAR) );
                    w->target_host[hlen] = 0;
                    lstrcpynW( w->target_policy, sep + 2, ARRAY_SIZE( w->target_policy ) );
                }
                else
                {
                    lstrcpynW( w->target_host, host_start, ARRAY_SIZE( w->target_host ) );
                    lstrcpynW( w->target_policy, L"MBI_SSL", ARRAY_SIZE( w->target_policy ) );
                }
                thr = CreateThread( NULL, 0, onlineid_ticket_thread, w, 0, NULL );
                if (thr)
                {
                    CloseHandle( thr );
                    *operation = &op->IAsyncOperation_iface;
                    return S_OK;
                }
                IAsyncOperation_OnlineIdSystemTicketResult_Release( &op->IAsyncOperation_iface );
                IOnlineIdServiceTicketRequest_Release( request );
                IAsyncOperation_OnlineIdSystemTicketResult_Release( &op->IAsyncOperation_iface );
            }
            free( w );
            return E_OUTOFMEMORY;
        }
    }
    else
    {
        swprintf( scope, ARRAY_SIZE( scope ), L"service::%s::%s", svc_s, pol_s );
    }
    WindowsDeleteString( hsvc );
    WindowsDeleteString( hpol );

    if (onlineid_load_msa_account( acct_id, ARRAY_SIZE( acct_id ), client_id, ARRAY_SIZE( client_id ),
                                   scope, &cached_tok, &refresh_tok ))
    {
        if (cached_tok)
        {
            IOnlineIdSystemIdentity *ident = NULL;
            free( refresh_tok );
            hr = system_identity_create( cached_tok, acct_id, request, &ident );
            free( cached_tok );
            if (SUCCEEDED(hr))
            {
                hr = ticket_result_create( ident, OnlineIdSystemTicketStatus_Success, S_OK, &result );
                IOnlineIdSystemIdentity_Release( ident );
                if (SUCCEEDED(hr)) return ticket_async_op_create( S_OK, result, operation );
            }
        }
        else if (refresh_tok)
        {
            struct ticket_async_op *op = NULL;
            struct onlineid_ticket_work *w = calloc( 1, sizeof(*w) );
            HANDLE thr;
            if (w && SUCCEEDED(ticket_async_op_create_pending( &op )))
            {
                w->op = op;
                IAsyncOperation_OnlineIdSystemTicketResult_AddRef( &op->IAsyncOperation_iface );
                w->request = request;
                IOnlineIdServiceTicketRequest_AddRef( request );
                lstrcpynW( w->account_id, acct_id, ARRAY_SIZE( w->account_id ) );
                lstrcpynW( w->client_id, client_id, ARRAY_SIZE( w->client_id ) );
                lstrcpynW( w->scope, scope, ARRAY_SIZE( w->scope ) );
                w->refresh_token = refresh_tok;
                thr = CreateThread( NULL, 0, onlineid_ticket_thread, w, 0, NULL );
                if (thr)
                {
                    CloseHandle( thr );
                    *operation = &op->IAsyncOperation_iface;
                    return S_OK;
                }
                IAsyncOperation_OnlineIdSystemTicketResult_Release( &op->IAsyncOperation_iface );
                IOnlineIdServiceTicketRequest_Release( request );
                IAsyncOperation_OnlineIdSystemTicketResult_Release( &op->IAsyncOperation_iface );
            }
            free( w );
            free( refresh_tok );
        }
    }

    hr = ticket_result_create( NULL, OnlineIdSystemTicketStatus_Error, ONL_E_SIGN_IN_REQUIRED, &result );
    if (FAILED(hr)) return hr;
    return ticket_async_op_create( S_OK, result, operation );
}

static HRESULT WINAPI authenticator_put_ApplicationId( IOnlineIdSystemAuthenticatorForUser *iface, GUID value )
{
    struct authenticator *impl = impl_from_IOnlineIdSystemAuthenticatorForUser( iface );
    TRACE( "iface %p, value %s.\n", iface, debugstr_guid( &value ) );
    AcquireSRWLockExclusive( &impl->lock );
    impl->app_id = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI authenticator_get_ApplicationId( IOnlineIdSystemAuthenticatorForUser *iface, GUID *value )
{
    struct authenticator *impl = impl_from_IOnlineIdSystemAuthenticatorForUser( iface );
    TRACE( "iface %p, value %p.\n", iface, value );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->app_id;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI authenticator_get_User( IOnlineIdSystemAuthenticatorForUser *iface, IUser **user )
{
    struct authenticator *impl = impl_from_IOnlineIdSystemAuthenticatorForUser( iface );
    TRACE( "iface %p, user %p.\n", iface, user );
    if (!user) return E_POINTER;
    *user = impl->user;
    if (*user) IUser_AddRef( *user );
    return S_OK;
}

static const struct IOnlineIdSystemAuthenticatorForUserVtbl authenticator_vtbl =
{
    authenticator_QueryInterface,
    authenticator_AddRef,
    authenticator_Release,
    /* IInspectable methods */
    authenticator_GetIids,
    authenticator_GetRuntimeClassName,
    authenticator_GetTrustLevel,
    /* IOnlineIdSystemAuthenticatorForUser methods */
    authenticator_GetTicketAsync,
    authenticator_put_ApplicationId,
    authenticator_get_ApplicationId,
    authenticator_get_User,
};

static HRESULT authenticator_create( IUser *user, IOnlineIdSystemAuthenticatorForUser **value )
{
    struct authenticator *impl;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IOnlineIdSystemAuthenticatorForUser_iface.lpVtbl = &authenticator_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    if (user)
    {
        impl->user = user;
        IUser_AddRef( user );
    }
    CoCreateFreeThreadedMarshaler( (IUnknown *)&impl->IOnlineIdSystemAuthenticatorForUser_iface, &impl->ftm );

    *value = &impl->IOnlineIdSystemAuthenticatorForUser_iface;
    TRACE( "created IOnlineIdSystemAuthenticatorForUser %p.\n", *value );
    return S_OK;
}

DEFINE_IINSPECTABLE( authenticator_statics, IOnlineIdSystemAuthenticatorStatics, struct authenticator_statics, IActivationFactory_iface )

static HRESULT WINAPI authenticator_statics_get_Default( IOnlineIdSystemAuthenticatorStatics *iface,
                                                         IOnlineIdSystemAuthenticatorForUser **value )
{
    TRACE( "iface %p, value %p\n", iface, value );
    return authenticator_create( NULL, value );
}

static HRESULT WINAPI authenticator_statics_GetForUser( IOnlineIdSystemAuthenticatorStatics *iface, IUser *user,
                                                        IOnlineIdSystemAuthenticatorForUser **value )
{
    TRACE( "iface %p, user %p, value %p.\n", iface, user, value );
    if (!value) return E_POINTER;
    if (!user) return E_INVALIDARG;
    return authenticator_create( user, value );
}

static const struct IOnlineIdSystemAuthenticatorStaticsVtbl authenticator_statics_vtbl =
{
    authenticator_statics_QueryInterface,
    authenticator_statics_AddRef,
    authenticator_statics_Release,
    /* IInspectable methods */
    authenticator_statics_GetIids,
    authenticator_statics_GetRuntimeClassName,
    authenticator_statics_GetTrustLevel,
    /* IOnlineIdSystemAuthenticatorStatics methods */
    authenticator_statics_get_Default,
    authenticator_statics_GetForUser,
};

static struct authenticator_statics authenticator_statics =
{
    {&factory_vtbl},
    {&authenticator_statics_vtbl},
    1,
};

IActivationFactory *authenticator_factory = &authenticator_statics.IActivationFactory_iface;
