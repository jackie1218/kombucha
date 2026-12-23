/* WinRT Windows.Networking.BackgroundTransfer Downloader & Group Implementation
 *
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

#include "private.h"

/* ======================== BackgroundTransferError ======================== */

struct bg_err_af
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundTransferErrorStaticMethods IBackgroundTransferErrorStaticMethods_iface;
};
static inline struct bg_err_af *impl_from_err_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct bg_err_af, IActivationFactory_iface ); }
static HRESULT WINAPI err_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct bg_err_af *impl = impl_from_err_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferErrorStaticMethods ))
    { *out = &impl->IBackgroundTransferErrorStaticMethods_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI err_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI err_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI err_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IBackgroundTransferErrorStaticMethods }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI err_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferError, n ); }
static HRESULT WINAPI err_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI err_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{ if (inst) *inst = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl err_af_vtbl =
{ err_af_QI, err_af_AddRef, err_af_Release, err_af_GetIids, err_af_GetRuntimeClassName, err_af_GetTrustLevel, err_af_ActivateInstance };

DEFINE_IINSPECTABLE( err_sta, IBackgroundTransferErrorStaticMethods, struct bg_err_af, IActivationFactory_iface )
static HRESULT WINAPI err_sta_GetStatus( IBackgroundTransferErrorStaticMethods *i, INT32 hr, WebErrorStatus *st )
{
    if (!st) return E_POINTER;
    *st = bg_map_hresult_to_web_error( hr );
    return S_OK;
}
static const IBackgroundTransferErrorStaticMethodsVtbl err_sta_vtbl =
{ err_sta_QueryInterface, err_sta_AddRef, err_sta_Release, err_sta_GetIids, err_sta_GetRuntimeClassName, err_sta_GetTrustLevel, err_sta_GetStatus };

static struct bg_err_af err_af_singleton = { { &err_af_vtbl }, { &err_sta_vtbl } };
IActivationFactory *bg_transfer_error_factory = &err_af_singleton.IActivationFactory_iface;

/* ======================== BackgroundTransferGroup ======================== */

struct transfer_group
{
    IBackgroundTransferGroup IBackgroundTransferGroup_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION serialize_cs;
    HSTRING name;
    BackgroundTransferBehavior behavior;
};

static inline struct transfer_group *impl_from_grp( IBackgroundTransferGroup *i )
{ return CONTAINING_RECORD( i, struct transfer_group, IBackgroundTransferGroup_iface ); }

static HRESULT WINAPI grp_QI( IBackgroundTransferGroup *iface, REFIID iid, void **out )
{
    struct transfer_group *impl = impl_from_grp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBackgroundTransferGroup ))
    { *out = &impl->IBackgroundTransferGroup_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->IBackgroundTransferGroup_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI grp_AddRef( IBackgroundTransferGroup *i ) { return InterlockedIncrement( &impl_from_grp( i )->ref ); }
static ULONG WINAPI grp_Release( IBackgroundTransferGroup *i )
{
    struct transfer_group *impl = impl_from_grp( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->serialize_cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI grp_GetIids( IBackgroundTransferGroup *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IBackgroundTransferGroup }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI grp_GetRuntimeClassName( IBackgroundTransferGroup *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferGroup, n ); }
static HRESULT WINAPI grp_GetTrustLevel( IBackgroundTransferGroup *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI grp_get_Name( IBackgroundTransferGroup *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_grp( i )->name, v ); }
static HRESULT WINAPI grp_get_TransferBehavior( IBackgroundTransferGroup *i, BackgroundTransferBehavior *v )
{ *v = impl_from_grp( i )->behavior; return S_OK; }
static HRESULT WINAPI grp_put_TransferBehavior( IBackgroundTransferGroup *i, BackgroundTransferBehavior v )
{ impl_from_grp( i )->behavior = v; return S_OK; }
static const IBackgroundTransferGroupVtbl grp_vtbl =
{ grp_QI, grp_AddRef, grp_Release, grp_GetIids, grp_GetRuntimeClassName, grp_GetTrustLevel, grp_get_Name, grp_get_TransferBehavior, grp_put_TransferBehavior };

struct grp_af
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundTransferGroupStatics IBackgroundTransferGroupStatics_iface;
};
static inline struct grp_af *impl_from_grp_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct grp_af, IActivationFactory_iface ); }
static HRESULT WINAPI grp_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct grp_af *impl = impl_from_grp_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferGroupStatics ))
    { *out = &impl->IBackgroundTransferGroupStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI grp_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI grp_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI grp_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IBackgroundTransferGroupStatics }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI grp_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferGroup, n ); }
static HRESULT WINAPI grp_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI grp_af_ActivateInstance( IActivationFactory *i, IInspectable **inst ) { if (inst) *inst = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl grp_af_vtbl =
{ grp_af_QI, grp_af_AddRef, grp_af_Release, grp_af_GetIids, grp_af_GetRuntimeClassName, grp_af_GetTrustLevel, grp_af_ActivateInstance };

DEFINE_IINSPECTABLE( grp_sta, IBackgroundTransferGroupStatics, struct grp_af, IActivationFactory_iface )
static HRESULT WINAPI grp_sta_CreateGroup( IBackgroundTransferGroupStatics *i, HSTRING name, IBackgroundTransferGroup **out )
{
    struct transfer_group *impl;
    if (!out) return E_POINTER;
    if (!name || !WindowsGetStringLen( name )) return E_INVALIDARG;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBackgroundTransferGroup_iface.lpVtbl = &grp_vtbl;
    impl->ref = 1;
    impl->behavior = BackgroundTransferBehavior_Parallel;
    InitializeCriticalSection( &impl->serialize_cs );
    WindowsDuplicateString( name, &impl->name );
    *out = &impl->IBackgroundTransferGroup_iface;
    return S_OK;
}
static const IBackgroundTransferGroupStaticsVtbl grp_sta_vtbl =
{ grp_sta_QueryInterface, grp_sta_AddRef, grp_sta_Release, grp_sta_GetIids, grp_sta_GetRuntimeClassName, grp_sta_GetTrustLevel, grp_sta_CreateGroup };

static struct grp_af grp_af_singleton = { { &grp_af_vtbl }, { &grp_sta_vtbl } };
IActivationFactory *bg_transfer_group_factory = &grp_af_singleton.IActivationFactory_iface;

/* ======================== ResponseInformation ======================== */

struct response_info
{
    IResponseInformation iface;
    IUnknown *ftm;
    LONG ref;
    boolean is_resumable;
    IUriRuntimeClass *actual_uri;
    UINT32 status_code;
    IMapView_HSTRING_HSTRING *headers;
};
static inline struct response_info *impl_from_rinfo( IResponseInformation *i )
{ return CONTAINING_RECORD( i, struct response_info, iface ); }
static HRESULT WINAPI rinfo_QI( IResponseInformation *iface, REFIID iid, void **out )
{
    struct response_info *impl = impl_from_rinfo( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IResponseInformation ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal )) return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rinfo_AddRef( IResponseInformation *i ) { return InterlockedIncrement( &impl_from_rinfo( i )->ref ); }
static ULONG WINAPI rinfo_Release( IResponseInformation *i )
{
    struct response_info *impl = impl_from_rinfo( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->actual_uri) IUriRuntimeClass_Release( impl->actual_uri );
        if (impl->headers) IMapView_HSTRING_HSTRING_Release( impl->headers );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI rinfo_GetIids( IResponseInformation *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IResponseInformation }; return bg_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI rinfo_GetRuntimeClassName( IResponseInformation *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_ResponseInformation, n ); }
static HRESULT WINAPI rinfo_GetTrustLevel( IResponseInformation *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI rinfo_get_IsResumable( IResponseInformation *i, boolean *v ) { *v = impl_from_rinfo( i )->is_resumable; return S_OK; }
static HRESULT WINAPI rinfo_get_ActualUri( IResponseInformation *i, IUriRuntimeClass **v )
{ *v = impl_from_rinfo( i )->actual_uri; if (*v) IUriRuntimeClass_AddRef( *v ); return S_OK; }
static HRESULT WINAPI rinfo_get_StatusCode( IResponseInformation *i, UINT32 *v ) { *v = impl_from_rinfo( i )->status_code; return S_OK; }
static HRESULT WINAPI rinfo_get_Headers( IResponseInformation *i, IMapView_HSTRING_HSTRING **v )
{ *v = impl_from_rinfo( i )->headers; if (*v) IMapView_HSTRING_HSTRING_AddRef( *v ); return S_OK; }
static const IResponseInformationVtbl rinfo_vtbl =
{ rinfo_QI, rinfo_AddRef, rinfo_Release, rinfo_GetIids, rinfo_GetRuntimeClassName, rinfo_GetTrustLevel, rinfo_get_IsResumable, rinfo_get_ActualUri, rinfo_get_StatusCode, rinfo_get_Headers };

/* ======================== Request Header List ======================== */

struct bg_req_hdr
{
    struct list entry;
    WCHAR *name;
    WCHAR *value;
};

static void bg_req_hdr_list_free( struct list *head )
{
    struct bg_req_hdr *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, head, struct bg_req_hdr, entry )
    {
        list_remove( &e->entry );
        free( e->name ); free( e->value ); free( e );
    }
}

static HRESULT bg_req_hdr_list_set( struct list *head, const WCHAR *name, const WCHAR *val )
{
    struct bg_req_hdr *e;
    if (!name || !*name) return E_INVALIDARG;
    LIST_FOR_EACH_ENTRY( e, head, struct bg_req_hdr, entry )
    {
        if (!_wcsicmp( e->name, name ))
        {
            WCHAR *nv = _wcsdup( val ? val : L"" );
            if (!nv) return E_OUTOFMEMORY;
            free( e->value );
            e->value = nv;
            return S_OK;
        }
    }
    e = calloc( 1, sizeof(*e) );
    if (!e) return E_OUTOFMEMORY;
    e->name = _wcsdup( name );
    e->value = _wcsdup( val ? val : L"" );
    list_add_tail( head, &e->entry );
    return S_OK;
}

static void bg_req_hdr_list_remove( struct list *head, const WCHAR *name )
{
    struct bg_req_hdr *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, head, struct bg_req_hdr, entry )
    {
        if (!_wcsicmp( e->name, name ))
        {
            list_remove( &e->entry );
            free( e->name ); free( e->value ); free( e );
        }
    }
}

/* ======================== Active Downloads Registry ======================== */

static CRITICAL_SECTION active_downloads_cs;
static CRITICAL_SECTION_DEBUG active_downloads_cs_debug =
{
    0, 0, &active_downloads_cs,
    { &active_downloads_cs_debug.ProcessLocksList, &active_downloads_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": active_downloads_cs") }
};
static CRITICAL_SECTION active_downloads_cs = { &active_downloads_cs_debug, -1, 0, 0, 0, 0 };
static struct list active_downloads = LIST_INIT( active_downloads );

struct download_op
{
    IDownloadOperation IDownloadOperation_iface;
    IBackgroundTransferOperation IBackgroundTransferOperation_iface;
    IBackgroundTransferOperationPriority IBackgroundTransferOperationPriority_iface;
    IDownloadOperation2 IDownloadOperation2_iface;
    IDownloadOperation3 IDownloadOperation3_iface;
    IDownloadOperation4 IDownloadOperation4_iface;
    IDownloadOperation5 IDownloadOperation5_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;

    struct list active_entry;
    BOOL in_active_list;

    GUID guid;
    IUriRuntimeClass *uri;
    IStorageFile *result_file;
    HSTRING method;
    HSTRING group_name;
    BackgroundTransferCostPolicy cost_policy;
    BackgroundTransferPriority priority;
    IBackgroundTransferGroup *transfer_group;
    IPasswordCredential *server_cred;
    IPasswordCredential *proxy_cred;
    struct list req_headers;

    BackgroundDownloadProgress progress;
    IResponseInformation *response_info;
    boolean is_random_access_required;

    HANDLE resume_event;
    HINTERNET active_request;
    IAsyncOperationWithProgress_DownloadOperation_DownloadOperation *active_async;
};

static void register_active_download( struct download_op *op )
{
    EnterCriticalSection( &active_downloads_cs );
    if (!op->in_active_list)
    {
        list_add_tail( &active_downloads, &op->active_entry );
        op->in_active_list = TRUE;
    }
    LeaveCriticalSection( &active_downloads_cs );
}

static void unregister_active_download( struct download_op *op )
{
    EnterCriticalSection( &active_downloads_cs );
    if (op->in_active_list)
    {
        list_remove( &op->active_entry );
        op->in_active_list = FALSE;
    }
    LeaveCriticalSection( &active_downloads_cs );
}

/* ======================== DownloadOperation WinHTTP Worker ======================== */

struct dl_work_ctx
{
    struct download_op *dl;
};

static void dl_work_cancel( void *raw )
{
    struct dl_work_ctx *ctx = raw;
    HINTERNET hreq;
    EnterCriticalSection( &ctx->dl->cs );
    hreq = ctx->dl->active_request;
    ctx->dl->active_request = NULL;
    ctx->dl->progress.Status = BackgroundTransferStatus_Canceled;
    if (ctx->dl->resume_event) SetEvent( ctx->dl->resume_event );
    LeaveCriticalSection( &ctx->dl->cs );
    if (hreq) WinHttpCloseHandle( hreq );
}

static void dl_work_free( void *raw )
{
    struct dl_work_ctx *ctx = raw;
    if (ctx->dl) IDownloadOperation_Release( &ctx->dl->IDownloadOperation_iface );
    free( ctx );
}

static IResponseInformation *build_response_info( HINTERNET hreq, IUriRuntimeClass *fallback_uri, DWORD status_code )
{
    struct response_info *ri;
    DWORD dw_size = 0;
    WCHAR *raw_hdrs = NULL;
    WCHAR **keys = NULL, **vals = NULL;
    UINT32 count = 0, cap = 0;
    boolean resumable = (status_code == 206);

    if (!(ri = calloc( 1, sizeof(*ri) ))) return NULL;
    ri->iface.lpVtbl = &rinfo_vtbl;
    ri->ref = 1;
    ri->status_code = status_code;
    if (fallback_uri) { ri->actual_uri = fallback_uri; IUriRuntimeClass_AddRef( fallback_uri ); }

    WinHttpQueryHeaders( hreq, WINHTTP_QUERY_RAW_HEADERS_CRLF,
            WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &dw_size, WINHTTP_NO_HEADER_INDEX );
    if (dw_size > 0 && (raw_hdrs = calloc( 1, dw_size + sizeof(WCHAR) )))
    {
        if (WinHttpQueryHeaders( hreq, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                WINHTTP_HEADER_NAME_BY_INDEX, raw_hdrs, &dw_size, WINHTTP_NO_HEADER_INDEX ))
        {
            const WCHAR *line = raw_hdrs;
            BOOL first = TRUE;
            while (*line)
            {
                const WCHAR *eol = wcsstr( line, L"\r\n" );
                size_t llen = eol ? (size_t)(eol - line) : wcslen( line );
                if (first) first = FALSE;
                else if (llen > 0)
                {
                    const WCHAR *colon = wmemchr( line, ':', llen );
                    if (colon && colon > line)
                    {
                        size_t klen = (size_t)(colon - line);
                        const WCHAR *vs = colon + 1;
                        size_t vlen = llen - klen - 1;
                        WCHAR *k, *v;
                        while (vlen > 0 && (*vs == ' ' || *vs == '\t')) { vs++; vlen--; }
                        k = calloc( klen + 1, sizeof(WCHAR) );
                        v = calloc( vlen + 1, sizeof(WCHAR) );
                        if (k && v)
                        {
                            memcpy( k, line, klen * sizeof(WCHAR) );
                            memcpy( v, vs, vlen * sizeof(WCHAR) );
                            if (!_wcsicmp( k, L"Accept-Ranges" ) && wcsstr( v, L"bytes" ))
                                resumable = TRUE;
                            if (count == cap)
                            {
                                UINT32 ncap = cap ? cap * 2 : 16;
                                WCHAR **nk = realloc( keys, ncap * sizeof(*nk) );
                                WCHAR **nv = realloc( vals, ncap * sizeof(*nv) );
                                if (nk && nv) { keys = nk; vals = nv; cap = ncap; }
                            }
                            if (count < cap) { keys[count] = k; vals[count] = v; count++; }
                            else { free( k ); free( v ); }
                        }
                        else { free( k ); free( v ); }
                    }
                }
                if (!eol) break;
                line = eol + 2;
            }
        }
        free( raw_hdrs );
    }

    ri->is_resumable = resumable;
    bg_header_map_view_create( keys, vals, count, &ri->headers );
    return &ri->iface;
}

static void dl_work_proc( struct bg_async_prog *op, void *raw )
{
    struct dl_work_ctx *ctx = raw;
    struct download_op *dl = ctx->dl;
    struct transfer_group *serial_grp = NULL;
    HSTRING h_scheme = NULL, h_host = NULL, h_path = NULL, h_query = NULL, h_file_path = NULL;
    IStorageItem *sitem = NULL;
    INT32 port = 0;
    const WCHAR *scheme, *host, *path, *query, *method_str, *file_path = NULL;
    WCHAR *target = NULL;
    BOOL is_https;
    HINTERNET h_session = NULL, h_connect = NULL, h_request = NULL;
    HANDLE h_file = INVALID_HANDLE_VALUE;
    DWORD status_code = 0, dw_size, flags;
    UINT64 total_len = 0, received = 0;
    IResponseInformation *rinfo = NULL;
    BYTE chunk[16384];
    HRESULT hr = S_OK;

    /* Acquire serialization lock if group has Serialized behavior */
    if (dl->transfer_group)
    {
        BackgroundTransferBehavior beh = BackgroundTransferBehavior_Parallel;
        IBackgroundTransferGroup_get_TransferBehavior( dl->transfer_group, &beh );
        if (beh == BackgroundTransferBehavior_Serialized)
        {
            serial_grp = impl_from_grp( dl->transfer_group );
            EnterCriticalSection( &serial_grp->serialize_cs );
        }
    }

    EnterCriticalSection( &dl->cs );
    dl->progress.Status = BackgroundTransferStatus_Running;
    LeaveCriticalSection( &dl->cs );
    bg_async_prog_report_iface( op, (IInspectable *)&dl->IDownloadOperation_iface );

    if (!dl->uri || !dl->result_file) { hr = E_INVALIDARG; goto cleanup; }

    /* Resolve target file path from IStorageFile -> IStorageItem::get_Path */
    if (SUCCEEDED(IStorageFile_QueryInterface( dl->result_file, &IID_IStorageItem, (void **)&sitem )) && sitem)
    {
        IStorageItem_get_Path( sitem, &h_file_path );
        IStorageItem_Release( sitem );
        if (h_file_path && WindowsGetStringLen( h_file_path ))
            file_path = WindowsGetStringRawBuffer( h_file_path, NULL );
    }

    if (file_path)
    {
        h_file = CreateFileW( file_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
        if (h_file == INVALID_HANDLE_VALUE)
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            goto cleanup;
        }
    }

    IUriRuntimeClass_get_SchemeName( dl->uri, &h_scheme );
    IUriRuntimeClass_get_Host( dl->uri, &h_host );
    IUriRuntimeClass_get_Port( dl->uri, &port );
    IUriRuntimeClass_get_Path( dl->uri, &h_path );
    IUriRuntimeClass_get_Query( dl->uri, &h_query );

    scheme = WindowsGetStringRawBuffer( h_scheme, NULL );
    host = WindowsGetStringRawBuffer( h_host, NULL );
    path = WindowsGetStringRawBuffer( h_path, NULL );
    query = WindowsGetStringRawBuffer( h_query, NULL );
    method_str = (dl->method && WindowsGetStringLen( dl->method )) ? WindowsGetStringRawBuffer( dl->method, NULL ) : L"GET";

    if (!host || !*host) { hr = E_INVALIDARG; goto cleanup; }
    is_https = !_wcsicmp( scheme, L"https" );
    if (port <= 0) port = is_https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;

    {
        size_t tlen = (path && *path ? wcslen( path ) : 1) + (query ? wcslen( query ) : 0) + 1;
        target = malloc( tlen * sizeof(WCHAR) );
        if (!target) { hr = E_OUTOFMEMORY; goto cleanup; }
        wcscpy( target, (path && *path) ? path : L"/" );
        if (query && *query) wcscat( target, query );
    }

    h_session = WinHttpOpen( L"Windows.Networking.BackgroundTransfer/1.0",
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!h_session)
        h_session = WinHttpOpen( L"Windows.Networking.BackgroundTransfer/1.0",
                WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!h_session) { hr = bg_map_winhttp_error( GetLastError() ); goto cleanup; }

    h_connect = WinHttpConnect( h_session, host, (INTERNET_PORT)port, 0 );
    if (!h_connect) { hr = bg_map_winhttp_error( GetLastError() ); goto cleanup; }

    flags = is_https ? WINHTTP_FLAG_SECURE : 0;
    h_request = WinHttpOpenRequest( h_connect, method_str, target, NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, flags );
    if (!h_request) { hr = bg_map_winhttp_error( GetLastError() ); goto cleanup; }

    EnterCriticalSection( &dl->cs );
    dl->active_request = h_request;
    {
        struct bg_req_hdr *e;
        LIST_FOR_EACH_ENTRY( e, &dl->req_headers, struct bg_req_hdr, entry )
        {
            size_t hlen = wcslen( e->name ) + 2 + wcslen( e->value ) + 3;
            WCHAR *hline = malloc( hlen * sizeof(WCHAR) );
            if (hline)
            {
                swprintf( hline, hlen, L"%s: %s\r\n", e->name, e->value );
                WinHttpAddRequestHeaders( h_request, hline, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE );
                free( hline );
            }
        }
    }
    LeaveCriticalSection( &dl->cs );

    if (!WinHttpSendRequest( h_request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0 ))
    {
        hr = bg_map_winhttp_error( GetLastError() );
        goto cleanup;
    }

    if (!WinHttpReceiveResponse( h_request, NULL ))
    {
        hr = bg_map_winhttp_error( GetLastError() );
        goto cleanup;
    }

    dw_size = sizeof(status_code);
    if (!WinHttpQueryHeaders( h_request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &dw_size, WINHTTP_NO_HEADER_INDEX ))
        status_code = 200;

    {
        WCHAR cl_buf[64];
        dw_size = sizeof(cl_buf);
        if (WinHttpQueryHeaders( h_request, WINHTTP_QUERY_CONTENT_LENGTH,
                WINHTTP_HEADER_NAME_BY_INDEX, cl_buf, &dw_size, WINHTTP_NO_HEADER_INDEX ))
            total_len = wcstoull( cl_buf, NULL, 10 );
    }

    rinfo = build_response_info( h_request, dl->uri, status_code );
    EnterCriticalSection( &dl->cs );
    if (dl->response_info) IResponseInformation_Release( dl->response_info );
    dl->response_info = rinfo;
    dl->progress.TotalBytesToReceive = total_len;
    dl->progress.HasResponseChanged = TRUE;
    LeaveCriticalSection( &dl->cs );
    bg_async_prog_report_iface( op, (IInspectable *)&dl->IDownloadOperation_iface );

    if (status_code >= 400)
    {
        hr = (HRESULT)(0x80190000 | (status_code & 0xFFFF));
        goto cleanup;
    }

    for (;;)
    {
        DWORD avail = 0, to_read, read = 0, written = 0;

        if (dl->resume_event) WaitForSingleObject( dl->resume_event, INFINITE );
        if (bg_async_prog_is_canceled( op )) { hr = E_ABORT; goto cleanup; }

        if (!WinHttpQueryDataAvailable( h_request, &avail ))
        {
            hr = bg_map_winhttp_error( GetLastError() );
            goto cleanup;
        }
        if (avail == 0) break;

        to_read = avail > sizeof(chunk) ? sizeof(chunk) : avail;
        if (!WinHttpReadData( h_request, chunk, to_read, &read ))
        {
            hr = bg_map_winhttp_error( GetLastError() );
            goto cleanup;
        }
        if (read == 0) break;

        if (h_file != INVALID_HANDLE_VALUE)
        {
            if (!WriteFile( h_file, chunk, read, &written, NULL ))
            {
                hr = HRESULT_FROM_WIN32( GetLastError() );
                goto cleanup;
            }
        }
        received += read;

        EnterCriticalSection( &dl->cs );
        dl->progress.BytesReceived = received;
        dl->progress.HasResponseChanged = FALSE;
        LeaveCriticalSection( &dl->cs );
        bg_async_prog_report_iface( op, (IInspectable *)&dl->IDownloadOperation_iface );
    }

cleanup:
    EnterCriticalSection( &dl->cs );
    if (dl->active_request == h_request) dl->active_request = NULL;
    else h_request = NULL; /* already closed by cancel */
    if (bg_async_prog_is_canceled( op ))
        dl->progress.Status = BackgroundTransferStatus_Canceled;
    else if (FAILED(hr))
        dl->progress.Status = BackgroundTransferStatus_Error;
    else
        dl->progress.Status = BackgroundTransferStatus_Completed;
    LeaveCriticalSection( &dl->cs );

    if (h_file != INVALID_HANDLE_VALUE) CloseHandle( h_file );
    if (h_request) WinHttpCloseHandle( h_request );
    if (h_connect) WinHttpCloseHandle( h_connect );
    if (h_session) WinHttpCloseHandle( h_session );
    free( target );
    WindowsDeleteString( h_scheme );
    WindowsDeleteString( h_host );
    WindowsDeleteString( h_path );
    WindowsDeleteString( h_query );
    WindowsDeleteString( h_file_path );

    if (serial_grp) LeaveCriticalSection( &serial_grp->serialize_cs );
    unregister_active_download( dl );

    if (SUCCEEDED(hr))
        bg_async_prog_complete_iface( op, S_OK, (IUnknown *)&dl->IDownloadOperation_iface );
    else
        bg_async_prog_complete_iface( op, hr, NULL );
}

/* ======================== DownloadOperation COM Interfaces ======================== */

static inline struct download_op *impl_from_dl( IDownloadOperation *i )
{ return CONTAINING_RECORD( i, struct download_op, IDownloadOperation_iface ); }

static HRESULT WINAPI dl_QI( IDownloadOperation *iface, REFIID iid, void **out )
{
    struct download_op *impl = impl_from_dl( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IDownloadOperation ))
    { *out = &impl->IDownloadOperation_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferOperation ))
    { *out = &impl->IBackgroundTransferOperation_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferOperationPriority ))
    { *out = &impl->IBackgroundTransferOperationPriority_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDownloadOperation2 ))
    { *out = &impl->IDownloadOperation2_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDownloadOperation3 ))
    { *out = &impl->IDownloadOperation3_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDownloadOperation4 ))
    { *out = &impl->IDownloadOperation4_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IDownloadOperation5 ))
    { *out = &impl->IDownloadOperation5_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->IDownloadOperation_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dl_AddRef( IDownloadOperation *i ) { return InterlockedIncrement( &impl_from_dl( i )->ref ); }
static ULONG WINAPI dl_Release( IDownloadOperation *i )
{
    struct download_op *impl = impl_from_dl( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        unregister_active_download( impl );
        if (impl->uri) IUriRuntimeClass_Release( impl->uri );
        if (impl->result_file) IStorageFile_Release( impl->result_file );
        WindowsDeleteString( impl->method );
        WindowsDeleteString( impl->group_name );
        if (impl->transfer_group) IBackgroundTransferGroup_Release( impl->transfer_group );
        if (impl->server_cred) IPasswordCredential_Release( impl->server_cred );
        if (impl->proxy_cred) IPasswordCredential_Release( impl->proxy_cred );
        if (impl->response_info) IResponseInformation_Release( impl->response_info );
        if (impl->active_async) IAsyncOperationWithProgress_DownloadOperation_DownloadOperation_Release( impl->active_async );
        if (impl->resume_event) CloseHandle( impl->resume_event );
        bg_req_hdr_list_free( &impl->req_headers );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI dl_GetIids( IDownloadOperation *i, ULONG *c, IID **id )
{
    const IID list[] =
    {
        IID_IDownloadOperation, IID_IBackgroundTransferOperation, IID_IBackgroundTransferOperationPriority,
        IID_IDownloadOperation2, IID_IDownloadOperation3, IID_IDownloadOperation4, IID_IDownloadOperation5,
    };
    return bg_copy_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI dl_GetRuntimeClassName( IDownloadOperation *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_DownloadOperation, n ); }
static HRESULT WINAPI dl_GetTrustLevel( IDownloadOperation *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI dl_get_ResultFile( IDownloadOperation *i, IStorageFile **v )
{
    struct download_op *impl = impl_from_dl( i );
    if (!v) return E_POINTER;
    *v = impl->result_file;
    if (*v) IStorageFile_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI dl_get_Progress( IDownloadOperation *i, BackgroundDownloadProgress *v )
{
    struct download_op *impl = impl_from_dl( i );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *v = impl->progress;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI dl_StartAsync( IDownloadOperation *i,
        IAsyncOperationWithProgress_DownloadOperation_DownloadOperation **out )
{
    struct download_op *impl = impl_from_dl( i );
    struct dl_work_ctx *ctx;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;
    ctx->dl = impl;
    IDownloadOperation_AddRef( &impl->IDownloadOperation_iface );
    register_active_download( impl );

    hr = bg_async_prog_start( &IID_IAsyncOperationWithProgress_DownloadOperation_DownloadOperation,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Networking.BackgroundTransfer.DownloadOperation, Windows.Networking.BackgroundTransfer.DownloadOperation>",
            dl_work_proc, dl_work_cancel, dl_work_free, ctx, (void **)out );
    if (SUCCEEDED(hr))
    {
        EnterCriticalSection( &impl->cs );
        if (impl->active_async) IAsyncOperationWithProgress_DownloadOperation_DownloadOperation_Release( impl->active_async );
        impl->active_async = *out;
        IAsyncOperationWithProgress_DownloadOperation_DownloadOperation_AddRef( impl->active_async );
        LeaveCriticalSection( &impl->cs );
    }
    return hr;
}
static HRESULT WINAPI dl_AttachAsync( IDownloadOperation *i,
        IAsyncOperationWithProgress_DownloadOperation_DownloadOperation **out )
{
    struct download_op *impl = impl_from_dl( i );
    if (!out) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->active_async)
    {
        *out = impl->active_async;
        IAsyncOperationWithProgress_DownloadOperation_DownloadOperation_AddRef( *out );
        LeaveCriticalSection( &impl->cs );
        return S_OK;
    }
    LeaveCriticalSection( &impl->cs );
    return bg_async_prog_completed_iface( &IID_IAsyncOperationWithProgress_DownloadOperation_DownloadOperation,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Networking.BackgroundTransfer.DownloadOperation, Windows.Networking.BackgroundTransfer.DownloadOperation>",
            S_OK, (IUnknown *)&impl->IDownloadOperation_iface, (void **)out );
}
static HRESULT WINAPI dl_Pause( IDownloadOperation *i )
{
    struct download_op *impl = impl_from_dl( i );
    EnterCriticalSection( &impl->cs );
    if (impl->progress.Status == BackgroundTransferStatus_Running)
    {
        impl->progress.Status = BackgroundTransferStatus_PausedByApplication;
        if (impl->resume_event) ResetEvent( impl->resume_event );
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI dl_Resume( IDownloadOperation *i )
{
    struct download_op *impl = impl_from_dl( i );
    EnterCriticalSection( &impl->cs );
    if (impl->progress.Status == BackgroundTransferStatus_PausedByApplication)
    {
        impl->progress.Status = BackgroundTransferStatus_Running;
        if (impl->resume_event) SetEvent( impl->resume_event );
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IDownloadOperationVtbl dl_vtbl =
{ dl_QI, dl_AddRef, dl_Release, dl_GetIids, dl_GetRuntimeClassName, dl_GetTrustLevel, dl_get_ResultFile, dl_get_Progress, dl_StartAsync, dl_AttachAsync, dl_Pause, dl_Resume };

DEFINE_IINSPECTABLE( dl_bto, IBackgroundTransferOperation, struct download_op, IDownloadOperation_iface )
static HRESULT WINAPI dl_bto_get_Guid( IBackgroundTransferOperation *i, GUID *v ) { *v = impl_from_IBackgroundTransferOperation( i )->guid; return S_OK; }
static HRESULT WINAPI dl_bto_get_RequestedUri( IBackgroundTransferOperation *i, IUriRuntimeClass **v )
{
    struct download_op *impl = impl_from_IBackgroundTransferOperation( i );
    EnterCriticalSection( &impl->cs ); *v = impl->uri; if (*v) IUriRuntimeClass_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI dl_bto_get_Method( IBackgroundTransferOperation *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IBackgroundTransferOperation( i )->method, v ); }
static HRESULT WINAPI dl_bto_get_Group( IBackgroundTransferOperation *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IBackgroundTransferOperation( i )->group_name, v ); }
static HRESULT WINAPI dl_bto_get_CostPolicy( IBackgroundTransferOperation *i, BackgroundTransferCostPolicy *v )
{ *v = impl_from_IBackgroundTransferOperation( i )->cost_policy; return S_OK; }
static HRESULT WINAPI dl_bto_put_CostPolicy( IBackgroundTransferOperation *i, BackgroundTransferCostPolicy v )
{ impl_from_IBackgroundTransferOperation( i )->cost_policy = v; return S_OK; }
static HRESULT WINAPI dl_bto_GetResultStreamAt( IBackgroundTransferOperation *i, UINT64 pos, IInputStream **v )
{ *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dl_bto_GetResponseInformation( IBackgroundTransferOperation *i, IResponseInformation **v )
{
    struct download_op *impl = impl_from_IBackgroundTransferOperation( i );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *v = impl->response_info;
    if (*v) IResponseInformation_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IBackgroundTransferOperationVtbl dl_bto_vtbl =
{
    dl_bto_QueryInterface, dl_bto_AddRef, dl_bto_Release, dl_bto_GetIids, dl_bto_GetRuntimeClassName, dl_bto_GetTrustLevel,
    dl_bto_get_Guid, dl_bto_get_RequestedUri, dl_bto_get_Method, dl_bto_get_Group,
    dl_bto_get_CostPolicy, dl_bto_put_CostPolicy, dl_bto_GetResultStreamAt, dl_bto_GetResponseInformation,
};

DEFINE_IINSPECTABLE( dl_prio, IBackgroundTransferOperationPriority, struct download_op, IDownloadOperation_iface )
static HRESULT WINAPI dl_prio_get_Priority( IBackgroundTransferOperationPriority *i, BackgroundTransferPriority *v )
{ *v = impl_from_IBackgroundTransferOperationPriority( i )->priority; return S_OK; }
static HRESULT WINAPI dl_prio_put_Priority( IBackgroundTransferOperationPriority *i, BackgroundTransferPriority v )
{ impl_from_IBackgroundTransferOperationPriority( i )->priority = v; return S_OK; }
static const IBackgroundTransferOperationPriorityVtbl dl_prio_vtbl =
{ dl_prio_QueryInterface, dl_prio_AddRef, dl_prio_Release, dl_prio_GetIids, dl_prio_GetRuntimeClassName, dl_prio_GetTrustLevel, dl_prio_get_Priority, dl_prio_put_Priority };

DEFINE_IINSPECTABLE( dl2, IDownloadOperation2, struct download_op, IDownloadOperation_iface )
static HRESULT WINAPI dl2_get_TransferGroup( IDownloadOperation2 *i, IBackgroundTransferGroup **v )
{
    struct download_op *impl = impl_from_IDownloadOperation2( i );
    *v = impl->transfer_group; if (*v) IBackgroundTransferGroup_AddRef( *v );
    return S_OK;
}
static const IDownloadOperation2Vtbl dl2_vtbl =
{ dl2_QueryInterface, dl2_AddRef, dl2_Release, dl2_GetIids, dl2_GetRuntimeClassName, dl2_GetTrustLevel, dl2_get_TransferGroup };

DEFINE_IINSPECTABLE( dl3, IDownloadOperation3, struct download_op, IDownloadOperation_iface )
static HRESULT WINAPI dl3_get_IsRandomAccessRequired( IDownloadOperation3 *i, boolean *v ) { *v = impl_from_IDownloadOperation3( i )->is_random_access_required; return S_OK; }
static HRESULT WINAPI dl3_put_IsRandomAccessRequired( IDownloadOperation3 *i, boolean v ) { impl_from_IDownloadOperation3( i )->is_random_access_required = v; return S_OK; }
static HRESULT WINAPI dl3_GetResultRandomAccessStreamReference( IDownloadOperation3 *i, IRandomAccessStreamReference **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dl3_GetDownloadedRanges( IDownloadOperation3 *i, IVector_BackgroundTransferFileRange **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dl3_add_RangesDownloaded( IDownloadOperation3 *i, ITypedEventHandler_DownloadOperation_BackgroundTransferRangesDownloadedEventArgs *h, EventRegistrationToken *t ) { if (t) t->value = 1; return S_OK; }
static HRESULT WINAPI dl3_remove_RangesDownloaded( IDownloadOperation3 *i, EventRegistrationToken t ) { return S_OK; }
static HRESULT WINAPI dl3_put_RequestedUri( IDownloadOperation3 *i, IUriRuntimeClass *v )
{
    struct download_op *impl = impl_from_IDownloadOperation3( i );
    IUriRuntimeClass *old;
    EnterCriticalSection( &impl->cs ); old = impl->uri; impl->uri = v; if (v) IUriRuntimeClass_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}
static HRESULT WINAPI dl3_get_RecoverableWebErrorStatuses( IDownloadOperation3 *i, IVector_WebErrorStatus **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dl3_get_CurrentWebErrorStatus( IDownloadOperation3 *i, IReference_WebErrorStatus **v ) { *v = NULL; return S_OK; }
static const IDownloadOperation3Vtbl dl3_vtbl =
{
    dl3_QueryInterface, dl3_AddRef, dl3_Release, dl3_GetIids, dl3_GetRuntimeClassName, dl3_GetTrustLevel,
    dl3_get_IsRandomAccessRequired, dl3_put_IsRandomAccessRequired, dl3_GetResultRandomAccessStreamReference,
    dl3_GetDownloadedRanges, dl3_add_RangesDownloaded, dl3_remove_RangesDownloaded, dl3_put_RequestedUri,
    dl3_get_RecoverableWebErrorStatuses, dl3_get_CurrentWebErrorStatus,
};

DEFINE_IINSPECTABLE( dl4, IDownloadOperation4, struct download_op, IDownloadOperation_iface )
static HRESULT WINAPI dl4_MakeCurrentInTransferGroup( IDownloadOperation4 *i ) { return S_OK; }
static const IDownloadOperation4Vtbl dl4_vtbl =
{ dl4_QueryInterface, dl4_AddRef, dl4_Release, dl4_GetIids, dl4_GetRuntimeClassName, dl4_GetTrustLevel, dl4_MakeCurrentInTransferGroup };

DEFINE_IINSPECTABLE( dl5, IDownloadOperation5, struct download_op, IDownloadOperation_iface )
static HRESULT WINAPI dl5_SetRequestHeader( IDownloadOperation5 *i, HSTRING n, HSTRING v )
{
    struct download_op *impl = impl_from_IDownloadOperation5( i );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = bg_req_hdr_list_set( &impl->req_headers, WindowsGetStringRawBuffer( n, NULL ), WindowsGetStringRawBuffer( v, NULL ) );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI dl5_RemoveRequestHeader( IDownloadOperation5 *i, HSTRING n )
{
    struct download_op *impl = impl_from_IDownloadOperation5( i );
    EnterCriticalSection( &impl->cs );
    bg_req_hdr_list_remove( &impl->req_headers, WindowsGetStringRawBuffer( n, NULL ) );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IDownloadOperation5Vtbl dl5_vtbl =
{ dl5_QueryInterface, dl5_AddRef, dl5_Release, dl5_GetIids, dl5_GetRuntimeClassName, dl5_GetTrustLevel, dl5_SetRequestHeader, dl5_RemoveRequestHeader };

/* ======================== BackgroundDownloader ======================== */

struct bg_downloader
{
    IBackgroundDownloader IBackgroundDownloader_iface;
    IBackgroundTransferBase IBackgroundTransferBase_iface;
    IBackgroundDownloader2 IBackgroundDownloader2_iface;
    IBackgroundDownloader3 IBackgroundDownloader3_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;

    HSTRING method;
    HSTRING group_name;
    BackgroundTransferCostPolicy cost_policy;
    IPasswordCredential *server_cred;
    IPasswordCredential *proxy_cred;
    IBackgroundTransferGroup *transfer_group;
    IBackgroundTransferCompletionGroup *completion_group;
    IToastNotification *succ_toast;
    IToastNotification *fail_toast;
    ITileNotification *succ_tile;
    ITileNotification *fail_tile;
    struct list req_headers;
};

static inline struct bg_downloader *impl_from_bd( IBackgroundDownloader *i )
{ return CONTAINING_RECORD( i, struct bg_downloader, IBackgroundDownloader_iface ); }

static HRESULT WINAPI bd_QI( IBackgroundDownloader *iface, REFIID iid, void **out )
{
    struct bg_downloader *impl = impl_from_bd( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBackgroundDownloader ))
    { *out = &impl->IBackgroundDownloader_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundTransferBase ))
    { *out = &impl->IBackgroundTransferBase_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundDownloader2 ))
    { *out = &impl->IBackgroundDownloader2_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundDownloader3 ))
    { *out = &impl->IBackgroundDownloader3_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return bg_query_ftm( &impl->ftm, (IUnknown *)&impl->IBackgroundDownloader_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bd_AddRef( IBackgroundDownloader *i ) { return InterlockedIncrement( &impl_from_bd( i )->ref ); }
static ULONG WINAPI bd_Release( IBackgroundDownloader *i )
{
    struct bg_downloader *impl = impl_from_bd( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->method );
        WindowsDeleteString( impl->group_name );
        if (impl->server_cred) IPasswordCredential_Release( impl->server_cred );
        if (impl->proxy_cred) IPasswordCredential_Release( impl->proxy_cred );
        if (impl->transfer_group) IBackgroundTransferGroup_Release( impl->transfer_group );
        if (impl->completion_group) IBackgroundTransferCompletionGroup_Release( impl->completion_group );
        if (impl->succ_toast) IToastNotification_Release( impl->succ_toast );
        if (impl->fail_toast) IToastNotification_Release( impl->fail_toast );
        if (impl->succ_tile) ITileNotification_Release( impl->succ_tile );
        if (impl->fail_tile) ITileNotification_Release( impl->fail_tile );
        bg_req_hdr_list_free( &impl->req_headers );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI bd_GetIids( IBackgroundDownloader *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IBackgroundDownloader, IID_IBackgroundTransferBase, IID_IBackgroundDownloader2, IID_IBackgroundDownloader3 };
    return bg_copy_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI bd_GetRuntimeClassName( IBackgroundDownloader *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundDownloader, n ); }
static HRESULT WINAPI bd_GetTrustLevel( IBackgroundDownloader *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI bd_CreateDownload( IBackgroundDownloader *iface, IUriRuntimeClass *uri,
        IStorageFile *result_file, IDownloadOperation **out )
{
    struct bg_downloader *bd = impl_from_bd( iface );
    struct download_op *dl;
    struct bg_req_hdr *e;

    if (!uri || !result_file || !out) return E_INVALIDARG;
    *out = NULL;

    if (!(dl = calloc( 1, sizeof(*dl) ))) return E_OUTOFMEMORY;
    dl->IDownloadOperation_iface.lpVtbl = &dl_vtbl;
    dl->IBackgroundTransferOperation_iface.lpVtbl = &dl_bto_vtbl;
    dl->IBackgroundTransferOperationPriority_iface.lpVtbl = &dl_prio_vtbl;
    dl->IDownloadOperation2_iface.lpVtbl = &dl2_vtbl;
    dl->IDownloadOperation3_iface.lpVtbl = &dl3_vtbl;
    dl->IDownloadOperation4_iface.lpVtbl = &dl4_vtbl;
    dl->IDownloadOperation5_iface.lpVtbl = &dl5_vtbl;
    dl->ref = 1;
    InitializeCriticalSection( &dl->cs );
    list_init( &dl->req_headers );
    dl->resume_event = CreateEventW( NULL, TRUE, TRUE, NULL );
    CoCreateGuid( &dl->guid );

    dl->uri = uri; IUriRuntimeClass_AddRef( uri );
    dl->result_file = result_file; IStorageFile_AddRef( result_file );
    dl->progress.Status = BackgroundTransferStatus_Idle;

    EnterCriticalSection( &bd->cs );
    WindowsDuplicateString( bd->method, &dl->method );
    WindowsDuplicateString( bd->group_name, &dl->group_name );
    dl->cost_policy = bd->cost_policy;
    if (bd->transfer_group) { dl->transfer_group = bd->transfer_group; IBackgroundTransferGroup_AddRef( bd->transfer_group ); }
    if (bd->server_cred) { dl->server_cred = bd->server_cred; IPasswordCredential_AddRef( bd->server_cred ); }
    if (bd->proxy_cred) { dl->proxy_cred = bd->proxy_cred; IPasswordCredential_AddRef( bd->proxy_cred ); }
    LIST_FOR_EACH_ENTRY( e, &bd->req_headers, struct bg_req_hdr, entry )
        bg_req_hdr_list_set( &dl->req_headers, e->name, e->value );
    LeaveCriticalSection( &bd->cs );

    *out = &dl->IDownloadOperation_iface;
    return S_OK;
}
static HRESULT WINAPI bd_CreateDownloadFromFile( IBackgroundDownloader *iface, IUriRuntimeClass *uri,
        IStorageFile *result_file, IStorageFile *req_body_file, IDownloadOperation **out )
{
    return bd_CreateDownload( iface, uri, result_file, out );
}
static HRESULT WINAPI bd_CreateDownloadAsync( IBackgroundDownloader *iface, IUriRuntimeClass *uri,
        IStorageFile *result_file, IInputStream *req_body_stream, IAsyncOperation_DownloadOperation **op )
{
    IDownloadOperation *dl = NULL;
    HRESULT hr = bd_CreateDownload( iface, uri, result_file, &dl );
    hr = bg_async_op_completed_iface( &IID_IAsyncOperation_DownloadOperation,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Networking.BackgroundTransfer.DownloadOperation>",
            hr, (IUnknown *)dl, (void **)op );
    if (dl) IDownloadOperation_Release( dl );
    return hr;
}
static const IBackgroundDownloaderVtbl bd_vtbl =
{ bd_QI, bd_AddRef, bd_Release, bd_GetIids, bd_GetRuntimeClassName, bd_GetTrustLevel, bd_CreateDownload, bd_CreateDownloadFromFile, bd_CreateDownloadAsync };

DEFINE_IINSPECTABLE( bd_base, IBackgroundTransferBase, struct bg_downloader, IBackgroundDownloader_iface )
static HRESULT WINAPI bd_base_SetRequestHeader( IBackgroundTransferBase *i, HSTRING n, HSTRING v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = bg_req_hdr_list_set( &impl->req_headers, WindowsGetStringRawBuffer( n, NULL ), WindowsGetStringRawBuffer( v, NULL ) );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI bd_base_get_ServerCredential( IBackgroundTransferBase *i, IPasswordCredential **v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    EnterCriticalSection( &impl->cs ); *v = impl->server_cred; if (*v) IPasswordCredential_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bd_base_put_ServerCredential( IBackgroundTransferBase *i, IPasswordCredential *v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    IPasswordCredential *old;
    EnterCriticalSection( &impl->cs ); old = impl->server_cred; impl->server_cred = v; if (v) IPasswordCredential_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IPasswordCredential_Release( old );
    return S_OK;
}
static HRESULT WINAPI bd_base_get_ProxyCredential( IBackgroundTransferBase *i, IPasswordCredential **v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    EnterCriticalSection( &impl->cs ); *v = impl->proxy_cred; if (*v) IPasswordCredential_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bd_base_put_ProxyCredential( IBackgroundTransferBase *i, IPasswordCredential *v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    IPasswordCredential *old;
    EnterCriticalSection( &impl->cs ); old = impl->proxy_cred; impl->proxy_cred = v; if (v) IPasswordCredential_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IPasswordCredential_Release( old );
    return S_OK;
}
static HRESULT WINAPI bd_base_get_Method( IBackgroundTransferBase *i, HSTRING *v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    HRESULT hr;
    EnterCriticalSection( &impl->cs ); hr = WindowsDuplicateString( impl->method, v ); LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI bd_base_put_Method( IBackgroundTransferBase *i, HSTRING v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    HSTRING dup = NULL, old;
    if (!v || !WindowsGetStringLen( v )) return E_INVALIDARG;
    WindowsDuplicateString( v, &dup );
    EnterCriticalSection( &impl->cs ); old = impl->method; impl->method = dup; LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI bd_base_get_Group( IBackgroundTransferBase *i, HSTRING *v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    HRESULT hr;
    EnterCriticalSection( &impl->cs ); hr = WindowsDuplicateString( impl->group_name, v ); LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI bd_base_put_Group( IBackgroundTransferBase *i, HSTRING v )
{
    struct bg_downloader *impl = impl_from_IBackgroundTransferBase( i );
    HSTRING dup = NULL, old;
    if (v) WindowsDuplicateString( v, &dup );
    EnterCriticalSection( &impl->cs ); old = impl->group_name; impl->group_name = dup; LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI bd_base_get_CostPolicy( IBackgroundTransferBase *i, BackgroundTransferCostPolicy *v )
{ *v = impl_from_IBackgroundTransferBase( i )->cost_policy; return S_OK; }
static HRESULT WINAPI bd_base_put_CostPolicy( IBackgroundTransferBase *i, BackgroundTransferCostPolicy v )
{ impl_from_IBackgroundTransferBase( i )->cost_policy = v; return S_OK; }
static const IBackgroundTransferBaseVtbl bd_base_vtbl =
{
    bd_base_QueryInterface, bd_base_AddRef, bd_base_Release, bd_base_GetIids, bd_base_GetRuntimeClassName, bd_base_GetTrustLevel,
    bd_base_SetRequestHeader, bd_base_get_ServerCredential, bd_base_put_ServerCredential,
    bd_base_get_ProxyCredential, bd_base_put_ProxyCredential, bd_base_get_Method, bd_base_put_Method,
    bd_base_get_Group, bd_base_put_Group, bd_base_get_CostPolicy, bd_base_put_CostPolicy,
};

DEFINE_IINSPECTABLE( bd2, IBackgroundDownloader2, struct bg_downloader, IBackgroundDownloader_iface )
static HRESULT WINAPI bd2_get_TransferGroup( IBackgroundDownloader2 *i, IBackgroundTransferGroup **v )
{
    struct bg_downloader *impl = impl_from_IBackgroundDownloader2( i );
    EnterCriticalSection( &impl->cs ); *v = impl->transfer_group; if (*v) IBackgroundTransferGroup_AddRef( *v ); LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI bd2_put_TransferGroup( IBackgroundDownloader2 *i, IBackgroundTransferGroup *v )
{
    struct bg_downloader *impl = impl_from_IBackgroundDownloader2( i );
    IBackgroundTransferGroup *old;
    EnterCriticalSection( &impl->cs ); old = impl->transfer_group; impl->transfer_group = v; if (v) IBackgroundTransferGroup_AddRef( v ); LeaveCriticalSection( &impl->cs );
    if (old) IBackgroundTransferGroup_Release( old );
    return S_OK;
}
static HRESULT WINAPI bd2_get_SuccToast( IBackgroundDownloader2 *i, IToastNotification **v )
{ *v = impl_from_IBackgroundDownloader2( i )->succ_toast; if (*v) IToastNotification_AddRef( *v ); return S_OK; }
static HRESULT WINAPI bd2_put_SuccToast( IBackgroundDownloader2 *i, IToastNotification *v )
{ struct bg_downloader *impl = impl_from_IBackgroundDownloader2( i ); IToastNotification *old = impl->succ_toast; impl->succ_toast = v; if (v) IToastNotification_AddRef( v ); if (old) IToastNotification_Release( old ); return S_OK; }
static HRESULT WINAPI bd2_get_FailToast( IBackgroundDownloader2 *i, IToastNotification **v )
{ *v = impl_from_IBackgroundDownloader2( i )->fail_toast; if (*v) IToastNotification_AddRef( *v ); return S_OK; }
static HRESULT WINAPI bd2_put_FailToast( IBackgroundDownloader2 *i, IToastNotification *v )
{ struct bg_downloader *impl = impl_from_IBackgroundDownloader2( i ); IToastNotification *old = impl->fail_toast; impl->fail_toast = v; if (v) IToastNotification_AddRef( v ); if (old) IToastNotification_Release( old ); return S_OK; }
static HRESULT WINAPI bd2_get_SuccTile( IBackgroundDownloader2 *i, ITileNotification **v )
{ *v = impl_from_IBackgroundDownloader2( i )->succ_tile; if (*v) ITileNotification_AddRef( *v ); return S_OK; }
static HRESULT WINAPI bd2_put_SuccTile( IBackgroundDownloader2 *i, ITileNotification *v )
{ struct bg_downloader *impl = impl_from_IBackgroundDownloader2( i ); ITileNotification *old = impl->succ_tile; impl->succ_tile = v; if (v) ITileNotification_AddRef( v ); if (old) ITileNotification_Release( old ); return S_OK; }
static HRESULT WINAPI bd2_get_FailTile( IBackgroundDownloader2 *i, ITileNotification **v )
{ *v = impl_from_IBackgroundDownloader2( i )->fail_tile; if (*v) ITileNotification_AddRef( *v ); return S_OK; }
static HRESULT WINAPI bd2_put_FailTile( IBackgroundDownloader2 *i, ITileNotification *v )
{ struct bg_downloader *impl = impl_from_IBackgroundDownloader2( i ); ITileNotification *old = impl->fail_tile; impl->fail_tile = v; if (v) ITileNotification_AddRef( v ); if (old) ITileNotification_Release( old ); return S_OK; }
static const IBackgroundDownloader2Vtbl bd2_vtbl =
{
    bd2_QueryInterface, bd2_AddRef, bd2_Release, bd2_GetIids, bd2_GetRuntimeClassName, bd2_GetTrustLevel,
    bd2_get_TransferGroup, bd2_put_TransferGroup, bd2_get_SuccToast, bd2_put_SuccToast,
    bd2_get_FailToast, bd2_put_FailToast, bd2_get_SuccTile, bd2_put_SuccTile, bd2_get_FailTile, bd2_put_FailTile,
};

DEFINE_IINSPECTABLE( bd3, IBackgroundDownloader3, struct bg_downloader, IBackgroundDownloader_iface )
static HRESULT WINAPI bd3_get_CompletionGroup( IBackgroundDownloader3 *i, IBackgroundTransferCompletionGroup **v )
{
    struct bg_downloader *impl = impl_from_IBackgroundDownloader3( i );
    *v = impl->completion_group; if (*v) IBackgroundTransferCompletionGroup_AddRef( *v );
    return S_OK;
}
static const IBackgroundDownloader3Vtbl bd3_vtbl =
{ bd3_QueryInterface, bd3_AddRef, bd3_Release, bd3_GetIids, bd3_GetRuntimeClassName, bd3_GetTrustLevel, bd3_get_CompletionGroup };

static HRESULT bg_downloader_create( IBackgroundTransferCompletionGroup *cg, IBackgroundDownloader **out )
{
    struct bg_downloader *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IBackgroundDownloader_iface.lpVtbl = &bd_vtbl;
    impl->IBackgroundTransferBase_iface.lpVtbl = &bd_base_vtbl;
    impl->IBackgroundDownloader2_iface.lpVtbl = &bd2_vtbl;
    impl->IBackgroundDownloader3_iface.lpVtbl = &bd3_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->req_headers );
    bg_make_hstring( L"GET", &impl->method );
    if (cg) { impl->completion_group = cg; IBackgroundTransferCompletionGroup_AddRef( cg ); }
    *out = &impl->IBackgroundDownloader_iface;
    return S_OK;
}

/* BackgroundDownloader ActivationFactory + Factory + Statics + Statics2 + UserConsent */
struct bd_af
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundDownloaderFactory IBackgroundDownloaderFactory_iface;
    IBackgroundDownloaderStaticMethods IBackgroundDownloaderStaticMethods_iface;
    IBackgroundDownloaderStaticMethods2 IBackgroundDownloaderStaticMethods2_iface;
    IBackgroundDownloaderUserConsent IBackgroundDownloaderUserConsent_iface;
};
static inline struct bd_af *impl_from_bd_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bd_af, IActivationFactory_iface ); }
static HRESULT WINAPI bd_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct bd_af *impl = impl_from_bd_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundDownloaderFactory ))
    { *out = &impl->IBackgroundDownloaderFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundDownloaderStaticMethods ))
    { *out = &impl->IBackgroundDownloaderStaticMethods_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundDownloaderStaticMethods2 ))
    { *out = &impl->IBackgroundDownloaderStaticMethods2_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IBackgroundDownloaderUserConsent ))
    { *out = &impl->IBackgroundDownloaderUserConsent_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bd_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI bd_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI bd_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{
    const IID list[] = { IID_IActivationFactory, IID_IBackgroundDownloaderFactory,
            IID_IBackgroundDownloaderStaticMethods, IID_IBackgroundDownloaderStaticMethods2,
            IID_IBackgroundDownloaderUserConsent };
    return bg_copy_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI bd_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return bg_make_hstring( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundDownloader, n ); }
static HRESULT WINAPI bd_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bd_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{
    IBackgroundDownloader *bd = NULL;
    HRESULT hr = bg_downloader_create( NULL, &bd );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)bd;
    return hr;
}
static const IActivationFactoryVtbl bd_af_vtbl =
{ bd_af_QI, bd_af_AddRef, bd_af_Release, bd_af_GetIids, bd_af_GetRuntimeClassName, bd_af_GetTrustLevel, bd_af_ActivateInstance };

DEFINE_IINSPECTABLE( bd_fac, IBackgroundDownloaderFactory, struct bd_af, IActivationFactory_iface )
static HRESULT WINAPI bd_fac_CreateWithCompletionGroup( IBackgroundDownloaderFactory *i,
        IBackgroundTransferCompletionGroup *cg, IBackgroundDownloader **out )
{ return bg_downloader_create( cg, out ); }
static const IBackgroundDownloaderFactoryVtbl bd_fac_vtbl =
{ bd_fac_QueryInterface, bd_fac_AddRef, bd_fac_Release, bd_fac_GetIids, bd_fac_GetRuntimeClassName, bd_fac_GetTrustLevel, bd_fac_CreateWithCompletionGroup };

static HRESULT query_current_downloads( const WCHAR *group_filter, const WCHAR *tgroup_name,
        IAsyncOperation_IVectorView_DownloadOperation **op )
{
    struct download_op *dl;
    IDownloadOperation **arr = NULL;
    UINT32 count = 0, cap = 0;
    IVectorView_DownloadOperation *view = NULL;
    HRESULT hr;

    EnterCriticalSection( &active_downloads_cs );
    LIST_FOR_EACH_ENTRY( dl, &active_downloads, struct download_op, active_entry )
    {
        BOOL match = TRUE;
        if (group_filter)
        {
            const WCHAR *g = WindowsGetStringRawBuffer( dl->group_name, NULL );
            if (wcscmp( g, group_filter )) match = FALSE;
        }
        if (tgroup_name)
        {
            HSTRING gn = NULL;
            match = FALSE;
            if (dl->transfer_group && SUCCEEDED(IBackgroundTransferGroup_get_Name( dl->transfer_group, &gn )) && gn)
            {
                if (!wcscmp( WindowsGetStringRawBuffer( gn, NULL ), tgroup_name )) match = TRUE;
                WindowsDeleteString( gn );
            }
        }
        if (match)
        {
            if (count == cap)
            {
                UINT32 ncap = cap ? cap * 2 : 8;
                IDownloadOperation **na = realloc( arr, ncap * sizeof(*na) );
                if (na) { arr = na; cap = ncap; }
            }
            if (count < cap)
            {
                arr[count++] = &dl->IDownloadOperation_iface;
                IDownloadOperation_AddRef( &dl->IDownloadOperation_iface );
            }
        }
    }
    LeaveCriticalSection( &active_downloads_cs );

    hr = bg_download_vec_view_create( arr, count, &view );
    {
        UINT32 k;
        for (k = 0; k < count; k++) IDownloadOperation_Release( arr[k] );
        free( arr );
    }
    hr = bg_async_op_completed_iface( &IID_IAsyncOperation_IVectorView_DownloadOperation,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.Networking.BackgroundTransfer.DownloadOperation>>",
            hr, (IUnknown *)view, (void **)op );
    if (view) IVectorView_DownloadOperation_Release( view );
    return hr;
}

DEFINE_IINSPECTABLE( bd_sta, IBackgroundDownloaderStaticMethods, struct bd_af, IActivationFactory_iface )
static HRESULT WINAPI bd_sta_GetCurrentDownloadsAsync( IBackgroundDownloaderStaticMethods *i,
        IAsyncOperation_IVectorView_DownloadOperation **op )
{ return query_current_downloads( NULL, NULL, op ); }
static HRESULT WINAPI bd_sta_GetCurrentDownloadsForGroupAsync( IBackgroundDownloaderStaticMethods *i,
        HSTRING group, IAsyncOperation_IVectorView_DownloadOperation **op )
{ return query_current_downloads( WindowsGetStringRawBuffer( group, NULL ), NULL, op ); }
static const IBackgroundDownloaderStaticMethodsVtbl bd_sta_vtbl =
{ bd_sta_QueryInterface, bd_sta_AddRef, bd_sta_Release, bd_sta_GetIids, bd_sta_GetRuntimeClassName, bd_sta_GetTrustLevel, bd_sta_GetCurrentDownloadsAsync, bd_sta_GetCurrentDownloadsForGroupAsync };

DEFINE_IINSPECTABLE( bd_sta2, IBackgroundDownloaderStaticMethods2, struct bd_af, IActivationFactory_iface )
static HRESULT WINAPI bd_sta2_GetCurrentDownloadsForTransferGroupAsync( IBackgroundDownloaderStaticMethods2 *i,
        IBackgroundTransferGroup *group, IAsyncOperation_IVectorView_DownloadOperation **op )
{
    HSTRING name = NULL;
    HRESULT hr;
    if (!group) return E_INVALIDARG;
    IBackgroundTransferGroup_get_Name( group, &name );
    hr = query_current_downloads( NULL, WindowsGetStringRawBuffer( name, NULL ), op );
    WindowsDeleteString( name );
    return hr;
}
static const IBackgroundDownloaderStaticMethods2Vtbl bd_sta2_vtbl =
{ bd_sta2_QueryInterface, bd_sta2_AddRef, bd_sta2_Release, bd_sta2_GetIids, bd_sta2_GetRuntimeClassName, bd_sta2_GetTrustLevel, bd_sta2_GetCurrentDownloadsForTransferGroupAsync };

DEFINE_IINSPECTABLE( bd_uc, IBackgroundDownloaderUserConsent, struct bd_af, IActivationFactory_iface )
static HRESULT WINAPI bd_uc_RequestUnconstrainedDownloadsAsync( IBackgroundDownloaderUserConsent *i,
        IIterable_DownloadOperation *ops, IAsyncOperation_UnconstrainedTransferRequestResult **op )
{
    IUnconstrainedTransferRequestResult *res = NULL;
    HRESULT hr = bg_unconstrained_result_create( TRUE, &res );
    hr = bg_async_op_completed_iface( &IID_IAsyncOperation_UnconstrainedTransferRequestResult,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Networking.BackgroundTransfer.UnconstrainedTransferRequestResult>",
            hr, (IUnknown *)res, (void **)op );
    if (res) IUnconstrainedTransferRequestResult_Release( res );
    return hr;
}
static const IBackgroundDownloaderUserConsentVtbl bd_uc_vtbl =
{ bd_uc_QueryInterface, bd_uc_AddRef, bd_uc_Release, bd_uc_GetIids, bd_uc_GetRuntimeClassName, bd_uc_GetTrustLevel, bd_uc_RequestUnconstrainedDownloadsAsync };

static struct bd_af bd_af_singleton =
{
    { &bd_af_vtbl },
    { &bd_fac_vtbl },
    { &bd_sta_vtbl },
    { &bd_sta2_vtbl },
    { &bd_uc_vtbl },
};
IActivationFactory *bg_downloader_factory = &bd_af_singleton.IActivationFactory_iface;
