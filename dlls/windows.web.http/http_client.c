/* WinRT Windows.Web.Http.HttpClient Implementation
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(http);

struct http_client
{
    IHttpClient IHttpClient_iface;
    IHttpClient2 IHttpClient2_iface;
    IHttpClient3 IHttpClient3_iface;
    IClosable IClosable_iface;
    IStringable IStringable_iface;
    struct http_weak_source weak_src;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    BOOL closed;

    IHttpFilter *filter;
    IHttpRequestHeaderCollection *default_headers;
    HSTRING default_privacy_annotation;
};

static inline struct http_client *impl_from_client( IHttpClient *iface )
{ return CONTAINING_RECORD( iface, struct http_client, IHttpClient_iface ); }

/* Synchronous wait helper for an inner IAsyncOperationWithProgress<HttpResponseMessage*, HttpProgress> */
static HRESULT wait_response_op( IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress *inner,
        struct http_async *outer, IHttpResponseMessage **out_resp )
{
    IAsyncInfo *info = NULL;
    AsyncStatus st = Started;
    HRESULT hr;

    *out_resp = NULL;
    if (SUCCEEDED(IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_QueryInterface( inner, &IID_IAsyncInfo, (void **)&info )))
    {
        while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started)
        {
            if (outer && http_async_is_canceled( outer ))
            {
                IAsyncInfo_Cancel( info );
                IAsyncInfo_Release( info );
                return E_ABORT;
            }
            Sleep( 1 );
        }
        IAsyncInfo_Release( info );
    }
    hr = IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_GetResults( inner, out_resp );
    return hr;
}

static HRESULT client_dispatch_request( struct http_client *impl, IHttpRequestMessage *request,
        HttpCompletionOption option, IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **out )
{
    IHttpRequestHeaderCollection *req_hdrs = NULL;
    IHttpFilter *filter;

    if (!request || !out) return E_INVALIDARG;
    *out = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return RO_E_CLOSED; }
    filter = impl->filter;
    if (filter) IHttpFilter_AddRef( filter );
    LeaveCriticalSection( &impl->cs );

    if (!filter) return RO_E_CLOSED;

    if (SUCCEEDED(IHttpRequestMessage_get_Headers( request, &req_hdrs )) && req_hdrs)
    {
        http_headers_merge_defaults( req_hdrs, impl->default_headers );
        IHttpRequestHeaderCollection_Release( req_hdrs );
    }

    /* Use base protocol filter option-aware path if it's our filter, else standard IHttpFilter::SendRequestAsync */
    {
        IHttpBaseProtocolFilter *base = NULL;
        HRESULT hr;
        if (SUCCEEDED(IHttpFilter_QueryInterface( filter, &IID_IHttpBaseProtocolFilter, (void **)&base )))
        {
            if (http_base_protocol_filter_is_ours( base ))
                hr = http_base_protocol_filter_send_with_option( base, request, option, out );
            else
                hr = IHttpFilter_SendRequestAsync( filter, request, out );
            IHttpBaseProtocolFilter_Release( base );
        }
        else
        {
            hr = IHttpFilter_SendRequestAsync( filter, request, out );
        }
        IHttpFilter_Release( filter );
        return hr;
    }
}

/* Worker context for derived async ops (GetStringAsync, GetBufferAsync, GetInputStreamAsync, Try*Async) */
enum client_op_kind
{
    CLIENT_OP_GET_STRING,
    CLIENT_OP_GET_BUFFER,
    CLIENT_OP_GET_ISTREAM,
    CLIENT_OP_TRY_SEND,
    CLIENT_OP_TRY_GET_STRING,
    CLIENT_OP_TRY_GET_BUFFER,
    CLIENT_OP_TRY_GET_ISTREAM,
};

struct client_async_ctx
{
    struct http_client *client;
    IHttpRequestMessage *request;
    HttpCompletionOption option;
    enum client_op_kind kind;
};

static void client_async_free( void *raw )
{
    struct client_async_ctx *ctx = raw;
    if (ctx->request) IHttpRequestMessage_Release( ctx->request );
    if (ctx->client) IHttpClient_Release( &ctx->client->IHttpClient_iface );
    free( ctx );
}

static void client_async_work( struct http_async *op, void *raw )
{
    struct client_async_ctx *ctx = raw;
    IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress *inner = NULL;
    IHttpResponseMessage *resp = NULL;
    IHttpContent *content = NULL;
    HRESULT hr;

    hr = client_dispatch_request( ctx->client, ctx->request, ctx->option, &inner );
    if (SUCCEEDED(hr) && inner)
    {
        hr = wait_response_op( inner, op, &resp );
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_Release( inner );
    }

    if (ctx->kind == CLIENT_OP_TRY_SEND)
    {
        IHttpRequestResult *res = NULL;
        boolean succ = SUCCEEDED(hr) && resp != NULL;
        http_request_result_create( SUCCEEDED(hr) ? S_OK : hr, ctx->request, resp, succ, &res );
        http_async_complete_iface( op, S_OK, (IUnknown *)res );
        if (res) IHttpRequestResult_Release( res );
        if (resp) IHttpResponseMessage_Release( resp );
        return;
    }

    if (SUCCEEDED(hr) && resp)
    {
        IHttpResponseMessage *checked = NULL;
        hr = IHttpResponseMessage_EnsureSuccessStatusCode( resp, &checked );
        if (checked) IHttpResponseMessage_Release( checked );
        if (SUCCEEDED(hr))
            IHttpResponseMessage_get_Content( resp, &content );
    }

    if (ctx->kind == CLIENT_OP_GET_STRING || ctx->kind == CLIENT_OP_TRY_GET_STRING)
    {
        HSTRING val = NULL;
        if (SUCCEEDED(hr) && content)
        {
            IAsyncOperationWithProgress_HSTRING_UINT64 *sop = NULL;
            if (SUCCEEDED(hr = IHttpContent_ReadAsStringAsync( content, &sop )) && sop)
            {
                IAsyncInfo *info = NULL;
                if (SUCCEEDED(IAsyncOperationWithProgress_HSTRING_UINT64_QueryInterface( sop, &IID_IAsyncInfo, (void **)&info )))
                {
                    AsyncStatus st = Started;
                    while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started) Sleep( 1 );
                    IAsyncInfo_Release( info );
                }
                hr = IAsyncOperationWithProgress_HSTRING_UINT64_GetResults( sop, &val );
                IAsyncOperationWithProgress_HSTRING_UINT64_Release( sop );
            }
        }
        if (ctx->kind == CLIENT_OP_GET_STRING)
            http_async_complete_hstring( op, hr, val );
        else
        {
            IHttpGetStringResult *res = NULL;
            http_get_string_result_create( SUCCEEDED(hr) ? S_OK : hr, ctx->request, resp, SUCCEEDED(hr), val, &res );
            http_async_complete_iface( op, S_OK, (IUnknown *)res );
            if (res) IHttpGetStringResult_Release( res );
        }
        WindowsDeleteString( val );
    }
    else if (ctx->kind == CLIENT_OP_GET_BUFFER || ctx->kind == CLIENT_OP_TRY_GET_BUFFER)
    {
        IBuffer *val = NULL;
        if (SUCCEEDED(hr) && content)
        {
            IAsyncOperationWithProgress_IBuffer_UINT64 *bop = NULL;
            if (SUCCEEDED(hr = IHttpContent_ReadAsBufferAsync( content, &bop )) && bop)
            {
                IAsyncInfo *info = NULL;
                if (SUCCEEDED(IAsyncOperationWithProgress_IBuffer_UINT64_QueryInterface( bop, &IID_IAsyncInfo, (void **)&info )))
                {
                    AsyncStatus st = Started;
                    while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started) Sleep( 1 );
                    IAsyncInfo_Release( info );
                }
                hr = IAsyncOperationWithProgress_IBuffer_UINT64_GetResults( bop, &val );
                IAsyncOperationWithProgress_IBuffer_UINT64_Release( bop );
            }
        }
        if (ctx->kind == CLIENT_OP_GET_BUFFER)
            http_async_complete_iface( op, hr, (IUnknown *)val );
        else
        {
            IHttpGetBufferResult *res = NULL;
            http_get_buffer_result_create( SUCCEEDED(hr) ? S_OK : hr, ctx->request, resp, SUCCEEDED(hr), val, &res );
            http_async_complete_iface( op, S_OK, (IUnknown *)res );
            if (res) IHttpGetBufferResult_Release( res );
        }
        if (val) IBuffer_Release( val );
    }
    else
    {
        IInputStream *val = NULL;
        if (SUCCEEDED(hr) && content)
        {
            IAsyncOperationWithProgress_IInputStream_UINT64 *iop = NULL;
            if (SUCCEEDED(hr = IHttpContent_ReadAsInputStreamAsync( content, &iop )) && iop)
            {
                IAsyncInfo *info = NULL;
                if (SUCCEEDED(IAsyncOperationWithProgress_IInputStream_UINT64_QueryInterface( iop, &IID_IAsyncInfo, (void **)&info )))
                {
                    AsyncStatus st = Started;
                    while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started) Sleep( 1 );
                    IAsyncInfo_Release( info );
                }
                hr = IAsyncOperationWithProgress_IInputStream_UINT64_GetResults( iop, &val );
                IAsyncOperationWithProgress_IInputStream_UINT64_Release( iop );
            }
        }
        if (ctx->kind == CLIENT_OP_GET_ISTREAM)
            http_async_complete_iface( op, hr, (IUnknown *)val );
        else
        {
            IHttpGetInputStreamResult *res = NULL;
            http_get_input_stream_result_create( SUCCEEDED(hr) ? S_OK : hr, ctx->request, resp, SUCCEEDED(hr), val, &res );
            http_async_complete_iface( op, S_OK, (IUnknown *)res );
            if (res) IHttpGetInputStreamResult_Release( res );
        }
        if (val) IInputStream_Release( val );
    }

    if (content) IHttpContent_Release( content );
    if (resp) IHttpResponseMessage_Release( resp );
}

static HRESULT client_start_derived( struct http_client *impl, IHttpRequestMessage *request,
        HttpCompletionOption option, enum client_op_kind kind, REFIID op_iid,
        const WCHAR *cls, enum http_async_result_kind res_kind, void **out )
{
    struct client_async_ctx *ctx;
    if (!request || !out) return E_INVALIDARG;
    if (impl->closed) return RO_E_CLOSED;
    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;
    ctx->client = impl;
    IHttpClient_AddRef( &impl->IHttpClient_iface );
    ctx->request = request;
    IHttpRequestMessage_AddRef( request );
    ctx->option = option;
    ctx->kind = kind;
    return http_async_start( op_iid, cls, res_kind, HTTP_ASYNC_PROG_HTTP,
            client_async_work, NULL, client_async_free, ctx, out );
}

static HRESULT make_request_for_uri( const WCHAR *method_name, IUriRuntimeClass *uri,
        IHttpContent *content, IHttpRequestMessage **out )
{
    IHttpMethod *m = NULL;
    IHttpRequestMessage *req = NULL;
    HRESULT hr;

    if (!uri) return E_INVALIDARG;
    if (FAILED(hr = http_method_create( method_name, &m ))) return hr;
    hr = http_request_message_create( m, uri, &req );
    IHttpMethod_Release( m );
    if (FAILED(hr)) return hr;
    if (content) IHttpRequestMessage_put_Content( req, content );
    *out = req;
    return S_OK;
}

/* IHttpClient methods */
static HRESULT WINAPI client_QI( IHttpClient *iface, REFIID iid, void **out )
{
    struct http_client *impl = impl_from_client( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpClient ))
    { *out = &impl->IHttpClient_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpClient2 ))
    { *out = &impl->IHttpClient2_iface; IHttpClient2_AddRef( &impl->IHttpClient2_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpClient3 ))
    { *out = &impl->IHttpClient3_iface; IHttpClient3_AddRef( &impl->IHttpClient3_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClosable ))
    { *out = &impl->IClosable_iface; IClosable_AddRef( &impl->IClosable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (http_is_weak_ref_source_iid( iid ))
    { *out = &impl->weak_src.IWeakReferenceSource_iface; IHttpClient_AddRef( iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpClient_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI client_AddRef( IHttpClient *iface ) { return InterlockedIncrement( &impl_from_client( iface )->ref ); }
static ULONG WINAPI client_Release( IHttpClient *iface )
{
    struct http_client *impl = impl_from_client( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        http_weak_source_invalidate( &impl->weak_src );
        if (impl->filter) IHttpFilter_Release( impl->filter );
        if (impl->default_headers) IHttpRequestHeaderCollection_Release( impl->default_headers );
        WindowsDeleteString( impl->default_privacy_annotation );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI client_GetIids( IHttpClient *iface, ULONG *c, IID **id )
{
    const IID list[] = { IID_IHttpClient, IID_IHttpClient2, IID_IHttpClient3, IID_IClosable, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), c, id );
}
static HRESULT WINAPI client_GetRuntimeClassName( IHttpClient *iface, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpClient, n ); }
static HRESULT WINAPI client_GetTrustLevel( IHttpClient *iface, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI client_DeleteAsync( IHttpClient *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"DELETE", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_dispatch_request( impl_from_client( iface ), req, HttpCompletionOption_ResponseContentRead, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_GetWithOptionAsync( IHttpClient *iface, IUriRuntimeClass *uri,
        HttpCompletionOption option, IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_dispatch_request( impl_from_client( iface ), req, option, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_GetAsync( IHttpClient *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{ return client_GetWithOptionAsync( iface, uri, HttpCompletionOption_ResponseContentRead, op ); }

static HRESULT WINAPI client_GetBufferAsync( IHttpClient *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_IBuffer_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_start_derived( impl_from_client( iface ), req, HttpCompletionOption_ResponseContentRead,
            CLIENT_OP_GET_BUFFER, &IID_IAsyncOperationWithProgress_IBuffer_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, (void **)op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_GetInputStreamAsync( IHttpClient *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_IInputStream_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_start_derived( impl_from_client( iface ), req, HttpCompletionOption_ResponseHeadersRead,
            CLIENT_OP_GET_ISTREAM, &IID_IAsyncOperationWithProgress_IInputStream_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IInputStream, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, (void **)op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_GetStringAsync( IHttpClient *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HSTRING_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_start_derived( impl_from_client( iface ), req, HttpCompletionOption_ResponseContentRead,
            CLIENT_OP_GET_STRING, &IID_IAsyncOperationWithProgress_HSTRING_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<String, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_HSTRING, (void **)op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_PostAsync( IHttpClient *iface, IUriRuntimeClass *uri, IHttpContent *content,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"POST", uri, content, &req );
    if (FAILED(hr)) return hr;
    hr = client_dispatch_request( impl_from_client( iface ), req, HttpCompletionOption_ResponseContentRead, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_PutAsync( IHttpClient *iface, IUriRuntimeClass *uri, IHttpContent *content,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"PUT", uri, content, &req );
    if (FAILED(hr)) return hr;
    hr = client_dispatch_request( impl_from_client( iface ), req, HttpCompletionOption_ResponseContentRead, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client_SendRequestWithOptionAsync( IHttpClient *iface, IHttpRequestMessage *request,
        HttpCompletionOption option, IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{ return client_dispatch_request( impl_from_client( iface ), request, option, op ); }
static HRESULT WINAPI client_SendRequestAsync( IHttpClient *iface, IHttpRequestMessage *request,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **op )
{ return client_dispatch_request( impl_from_client( iface ), request, HttpCompletionOption_ResponseContentRead, op ); }
static HRESULT WINAPI client_get_DefaultRequestHeaders( IHttpClient *iface, IHttpRequestHeaderCollection **v )
{
    struct http_client *impl = impl_from_client( iface );
    if (!v) return E_POINTER;
    if (impl->closed) { *v = NULL; return RO_E_CLOSED; }
    *v = impl->default_headers;
    IHttpRequestHeaderCollection_AddRef( *v );
    return S_OK;
}
static const IHttpClientVtbl client_vtbl =
{
    client_QI, client_AddRef, client_Release, client_GetIids, client_GetRuntimeClassName, client_GetTrustLevel,
    client_DeleteAsync, client_GetAsync, client_GetWithOptionAsync, client_GetBufferAsync,
    client_GetInputStreamAsync, client_GetStringAsync, client_PostAsync, client_PutAsync,
    client_SendRequestAsync, client_SendRequestWithOptionAsync, client_get_DefaultRequestHeaders,
};

/* IHttpClient2 (Try* methods) */
DEFINE_IINSPECTABLE( client2, IHttpClient2, struct http_client, IHttpClient_iface )
static HRESULT WINAPI client2_TrySendRequestAsync2( IHttpClient2 *iface, IHttpRequestMessage *req,
        HttpCompletionOption opt, IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{
    return client_start_derived( impl_from_IHttpClient2( iface ), req, opt, CLIENT_OP_TRY_SEND,
            &IID_IAsyncOperationWithProgress_HttpRequestResult_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Web.Http.HttpRequestResult, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, (void **)op );
}
static HRESULT WINAPI client2_TrySendRequestAsync( IHttpClient2 *iface, IHttpRequestMessage *req,
        IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{ return client2_TrySendRequestAsync2( iface, req, HttpCompletionOption_ResponseContentRead, op ); }
static HRESULT WINAPI client2_TryDeleteAsync( IHttpClient2 *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"DELETE", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client2_TrySendRequestAsync( iface, req, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client2_TryGetAsync2( IHttpClient2 *iface, IUriRuntimeClass *uri,
        HttpCompletionOption opt, IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client2_TrySendRequestAsync2( iface, req, opt, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client2_TryGetAsync( IHttpClient2 *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{ return client2_TryGetAsync2( iface, uri, HttpCompletionOption_ResponseContentRead, op ); }
static HRESULT WINAPI client2_TryGetBufferAsync( IHttpClient2 *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpGetBufferResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_start_derived( impl_from_IHttpClient2( iface ), req, HttpCompletionOption_ResponseContentRead,
            CLIENT_OP_TRY_GET_BUFFER, &IID_IAsyncOperationWithProgress_HttpGetBufferResult_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Web.Http.HttpGetBufferResult, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, (void **)op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client2_TryGetInputStreamAsync( IHttpClient2 *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpGetInputStreamResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_start_derived( impl_from_IHttpClient2( iface ), req, HttpCompletionOption_ResponseHeadersRead,
            CLIENT_OP_TRY_GET_ISTREAM, &IID_IAsyncOperationWithProgress_HttpGetInputStreamResult_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Web.Http.HttpGetInputStreamResult, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, (void **)op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client2_TryGetStringAsync( IHttpClient2 *iface, IUriRuntimeClass *uri,
        IAsyncOperationWithProgress_HttpGetStringResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"GET", uri, NULL, &req );
    if (FAILED(hr)) return hr;
    hr = client_start_derived( impl_from_IHttpClient2( iface ), req, HttpCompletionOption_ResponseContentRead,
            CLIENT_OP_TRY_GET_STRING, &IID_IAsyncOperationWithProgress_HttpGetStringResult_HttpProgress,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Web.Http.HttpGetStringResult, Windows.Web.Http.HttpProgress>",
            HTTP_ASYNC_RES_IFACE, (void **)op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client2_TryPostAsync( IHttpClient2 *iface, IUriRuntimeClass *uri, IHttpContent *content,
        IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"POST", uri, content, &req );
    if (FAILED(hr)) return hr;
    hr = client2_TrySendRequestAsync( iface, req, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static HRESULT WINAPI client2_TryPutAsync( IHttpClient2 *iface, IUriRuntimeClass *uri, IHttpContent *content,
        IAsyncOperationWithProgress_HttpRequestResult_HttpProgress **op )
{
    IHttpRequestMessage *req = NULL;
    HRESULT hr = make_request_for_uri( L"PUT", uri, content, &req );
    if (FAILED(hr)) return hr;
    hr = client2_TrySendRequestAsync( iface, req, op );
    IHttpRequestMessage_Release( req );
    return hr;
}
static const IHttpClient2Vtbl client2_vtbl =
{
    client2_QueryInterface, client2_AddRef, client2_Release,
    client2_GetIids, client2_GetRuntimeClassName, client2_GetTrustLevel,
    client2_TryDeleteAsync, client2_TryGetAsync, client2_TryGetAsync2,
    client2_TryGetBufferAsync, client2_TryGetInputStreamAsync, client2_TryGetStringAsync,
    client2_TryPostAsync, client2_TryPutAsync, client2_TrySendRequestAsync, client2_TrySendRequestAsync2,
};

/* IHttpClient3 */
DEFINE_IINSPECTABLE( client3, IHttpClient3, struct http_client, IHttpClient_iface )
static HRESULT WINAPI client3_get_DefaultPrivacyAnnotation( IHttpClient3 *iface, HSTRING *v )
{
    struct http_client *impl = impl_from_IHttpClient3( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs ); hr = WindowsDuplicateString( impl->default_privacy_annotation, v ); LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI client3_put_DefaultPrivacyAnnotation( IHttpClient3 *iface, HSTRING v )
{
    struct http_client *impl = impl_from_IHttpClient3( iface );
    HSTRING dup = NULL, old;
    if (v) WindowsDuplicateString( v, &dup );
    EnterCriticalSection( &impl->cs ); old = impl->default_privacy_annotation; impl->default_privacy_annotation = dup; LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static const IHttpClient3Vtbl client3_vtbl =
{ client3_QueryInterface, client3_AddRef, client3_Release, client3_GetIids, client3_GetRuntimeClassName, client3_GetTrustLevel, client3_get_DefaultPrivacyAnnotation, client3_put_DefaultPrivacyAnnotation };

/* IClosable */
DEFINE_IINSPECTABLE( client_close, IClosable, struct http_client, IHttpClient_iface )
static HRESULT WINAPI client_close_Close( IClosable *iface )
{
    struct http_client *impl = impl_from_IClosable( iface );
    IHttpFilter *old_filter = NULL;
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    old_filter = impl->filter;
    impl->filter = NULL;
    LeaveCriticalSection( &impl->cs );
    if (old_filter)
    {
        IClosable *fc = NULL;
        if (SUCCEEDED(IHttpFilter_QueryInterface( old_filter, &IID_IClosable, (void **)&fc )))
        {
            IClosable_Close( fc );
            IClosable_Release( fc );
        }
        IHttpFilter_Release( old_filter );
    }
    return S_OK;
}
static const IClosableVtbl client_close_vtbl =
{ client_close_QueryInterface, client_close_AddRef, client_close_Release, client_close_GetIids, client_close_GetRuntimeClassName, client_close_GetTrustLevel, client_close_Close };

/* IStringable */
DEFINE_IINSPECTABLE( client_str, IStringable, struct http_client, IHttpClient_iface )
static HRESULT WINAPI client_str_ToString( IStringable *iface, HSTRING *out )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpClient, out ); }
static const IStringableVtbl client_str_vtbl =
{ client_str_QueryInterface, client_str_AddRef, client_str_Release, client_str_GetIids, client_str_GetRuntimeClassName, client_str_GetTrustLevel, client_str_ToString };

static HRESULT http_client_create( IHttpFilter *filter, IHttpClient **out )
{
    struct http_client *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpClient_iface.lpVtbl = &client_vtbl;
    impl->IHttpClient2_iface.lpVtbl = &client2_vtbl;
    impl->IHttpClient3_iface.lpVtbl = &client3_vtbl;
    impl->IClosable_iface.lpVtbl = &client_close_vtbl;
    impl->IStringable_iface.lpVtbl = &client_str_vtbl;
    impl->ref = 1;
    http_weak_source_init( &impl->weak_src, (IUnknown *)&impl->IHttpClient_iface, &impl->ref );
    InitializeCriticalSection( &impl->cs );

    if (FAILED(hr = http_request_headers_create( &impl->default_headers )))
    {
        IHttpClient_Release( &impl->IHttpClient_iface );
        return hr;
    }

    if (filter)
    {
        impl->filter = filter;
        IHttpFilter_AddRef( filter );
    }
    else
    {
        IHttpBaseProtocolFilter *base = NULL;
        if (FAILED(hr = http_base_protocol_filter_create( &base )))
        {
            IHttpClient_Release( &impl->IHttpClient_iface );
            return hr;
        }
        hr = IHttpBaseProtocolFilter_QueryInterface( base, &IID_IHttpFilter, (void **)&impl->filter );
        IHttpBaseProtocolFilter_Release( base );
        if (FAILED(hr))
        {
            IHttpClient_Release( &impl->IHttpClient_iface );
            return hr;
        }
    }

    *out = &impl->IHttpClient_iface;
    return S_OK;
}

/* HttpClient ActivationFactory + IHttpClientFactory */
struct client_af
{
    IActivationFactory IActivationFactory_iface;
    IHttpClientFactory IHttpClientFactory_iface;
};
static inline struct client_af *impl_from_client_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct client_af, IActivationFactory_iface ); }
static HRESULT WINAPI client_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct client_af *impl = impl_from_client_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpClientFactory ))
    { *out = &impl->IHttpClientFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI client_af_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI client_af_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI client_af_GetIids( IActivationFactory *i, ULONG *c, IID **id )
{ const IID list[] = { IID_IActivationFactory, IID_IHttpClientFactory }; return http_copy_iids( list, ARRAY_SIZE(list), c, id ); }
static HRESULT WINAPI client_af_GetRuntimeClassName( IActivationFactory *i, HSTRING *n )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpClient, n ); }
static HRESULT WINAPI client_af_GetTrustLevel( IActivationFactory *i, TrustLevel *l )
{ if (!l) return E_POINTER; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI client_af_ActivateInstance( IActivationFactory *i, IInspectable **inst )
{
    IHttpClient *c = NULL;
    HRESULT hr = http_client_create( NULL, &c );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)c;
    return hr;
}
static const IActivationFactoryVtbl client_af_vtbl =
{ client_af_QI, client_af_AddRef, client_af_Release, client_af_GetIids, client_af_GetRuntimeClassName, client_af_GetTrustLevel, client_af_ActivateInstance };

DEFINE_IINSPECTABLE( client_fac, IHttpClientFactory, struct client_af, IActivationFactory_iface )
static HRESULT WINAPI client_fac_Create( IHttpClientFactory *i, IHttpFilter *filter, IHttpClient **out )
{
    if (!filter) return E_INVALIDARG;
    return http_client_create( filter, out );
}
static const IHttpClientFactoryVtbl client_fac_vtbl =
{ client_fac_QueryInterface, client_fac_AddRef, client_fac_Release, client_fac_GetIids, client_fac_GetRuntimeClassName, client_fac_GetTrustLevel, client_fac_Create };

static struct client_af client_af_singleton = { { &client_af_vtbl }, { &client_fac_vtbl } };
IActivationFactory *http_client_factory = &client_af_singleton.IActivationFactory_iface;
