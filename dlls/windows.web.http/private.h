/* WinRT Windows.Web.Http Implementation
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

#ifndef __WINE_WINDOWS_WEB_HTTP_PRIVATE_H
#define __WINE_WINDOWS_WEB_HTTP_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winhttp.h"
#include "wincrypt.h"
#include "winstring.h"
#include "objbase.h"
#include "activation.h"
#include "roapi.h"
#include "roerrorapi.h"
#include "weakreference.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Globalization
#define WIDL_using_Windows_Networking
#define WIDL_using_Windows_Networking_Sockets
#define WIDL_using_Windows_Security_Credentials
#define WIDL_using_Windows_Security_Cryptography_Certificates
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Web_Http
#define WIDL_using_Windows_Web_Http_Headers
#define WIDL_using_Windows_Web_Http_Filters
#include "robuffer.h"
#include "windows.foundation.h"
#include "windows.globalization.h"
#include "windows.networking.h"
#include "windows.networking.sockets.h"
#include "windows.security.credentials.h"
#include "windows.security.cryptography.certificates.h"
#include "windows.storage.streams.h"
#include "windows.system.h"
#include "windows.web.http.h"
#include "windows.web.http.headers.h"
#include "windows.web.http.filters.h"

#include "wine/debug.h"
#include "wine/list.h"

#ifndef RO_E_CLOSED
#define RO_E_CLOSED ((HRESULT)0x80000013)
#endif
#ifndef E_BOUNDS
#define E_BOUNDS ((HRESULT)0x8000000B)
#endif
#ifndef E_ILLEGAL_METHOD_CALL
#define E_ILLEGAL_METHOD_CALL ((HRESULT)0x8000000E)
#endif
#ifndef E_ILLEGAL_DELEGATE_ASSIGNMENT
#define E_ILLEGAL_DELEGATE_ASSIGNMENT ((HRESULT)0x80000018)
#endif
#ifndef WINHTTP_OPTION_DECOMPRESSION
#define WINHTTP_OPTION_DECOMPRESSION 118
#endif
#ifndef WINHTTP_DECOMPRESSION_FLAG_GZIP
#define WINHTTP_DECOMPRESSION_FLAG_GZIP 0x00000001
#endif
#ifndef WINHTTP_DECOMPRESSION_FLAG_DEFLATE
#define WINHTTP_DECOMPRESSION_FLAG_DEFLATE 0x00000002
#endif
#ifndef WINHTTP_DECOMPRESSION_FLAG_ALL
#define WINHTTP_DECOMPRESSION_FLAG_ALL (WINHTTP_DECOMPRESSION_FLAG_GZIP | WINHTTP_DECOMPRESSION_FLAG_DEFLATE)
#endif
#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

/* IReferenceTracker {11d3b13a-180e-4789-a8be-7712882893e6} - must return E_NOINTERFACE */
extern const GUID IID_IReferenceTracker_http;

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }

#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

/* Common helpers (main.c) */
HRESULT http_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out );
HRESULT http_make_hstring( const WCHAR *str, HSTRING *out );
HRESULT http_copy_iids( const IID *list, ULONG count, ULONG *iid_count, IID **iids );
HRESULT http_iref_uint64_create( UINT64 val, IReference_UINT64 **out );
HRESULT http_iref_uint32_create( UINT32 val, IReference_UINT32 **out );
HRESULT http_iref_double_create( DOUBLE val, IReference_DOUBLE **out );
HRESULT http_iref_datetime_create( DateTime val, IReference_DateTime **out );
HRESULT http_iref_timespan_create( TimeSpan val, IReference_TimeSpan **out );
HRESULT http_map_winhttp_error( DWORD err );

/* Async operation helpers (async.c) */
enum http_async_result_kind
{
    HTTP_ASYNC_RES_IFACE,
    HTTP_ASYNC_RES_HSTRING,
    HTTP_ASYNC_RES_UINT64,
};

enum http_async_progress_kind
{
    HTTP_ASYNC_PROG_HTTP,
    HTTP_ASYNC_PROG_UINT64,
};

struct http_async;
typedef void (*http_async_work_fn)( struct http_async *op, void *ctx );
typedef void (*http_async_cancel_fn)( void *ctx );
typedef void (*http_async_free_ctx_fn)( void *ctx );

HRESULT http_async_create_completed_iface( REFIID op_iid, const WCHAR *class_name,
        enum http_async_progress_kind prog_kind, HRESULT hr, IUnknown *res, void **out );
HRESULT http_async_create_completed_hstring( REFIID op_iid, const WCHAR *class_name,
        enum http_async_progress_kind prog_kind, HRESULT hr, HSTRING res, void **out );
HRESULT http_async_create_completed_uint64( REFIID op_iid, const WCHAR *class_name,
        enum http_async_progress_kind prog_kind, HRESULT hr, UINT64 res, void **out );
HRESULT http_async_start( REFIID op_iid, const WCHAR *class_name,
        enum http_async_result_kind res_kind, enum http_async_progress_kind prog_kind,
        http_async_work_fn work_fn, http_async_cancel_fn cancel_fn,
        http_async_free_ctx_fn free_ctx_fn, void *ctx, void **out );
BOOL http_async_is_canceled( struct http_async *op );
void http_async_report_http_progress( struct http_async *op, const HttpProgress *progress );
void http_async_report_uint64_progress( struct http_async *op, UINT64 progress );
void http_async_complete_iface( struct http_async *op, HRESULT hr, IUnknown *res );
void http_async_complete_hstring( struct http_async *op, HRESULT hr, HSTRING res );
void http_async_complete_uint64( struct http_async *op, HRESULT hr, UINT64 res );

/* Buffer / Stream / Content (content.c) */
HRESULT http_buffer_create( const BYTE *data, UINT32 len, IBuffer **out );
HRESULT http_buffer_get_bytes( IBuffer *buf, const BYTE **data, UINT32 *len );
HRESULT http_input_stream_create( const BYTE *data, UINT32 len, IInputStream **out );
HRESULT http_bytes_content_create( const BYTE *data, UINT32 len, IHttpContent **out );
HRESULT http_content_read_all_bytes( IHttpContent *content, BYTE **data, UINT32 *len );
HRESULT http_bytes_to_hstring( const BYTE *data, UINT32 len, const WCHAR *charset, HSTRING *out );

/* Method / Cookie (method.c) */
HRESULT http_method_create( const WCHAR *method, IHttpMethod **out );
HRESULT http_cookie_create( const WCHAR *name, const WCHAR *domain, const WCHAR *path, IHttpCookie **out );
HRESULT http_cookie_manager_create( IHttpCookieManager **out );
void http_cookie_manager_ingest_set_cookie( IHttpCookieManager *mgr, const WCHAR *host,
        const WCHAR *path, const WCHAR *header_val );
WCHAR *http_cookie_manager_build_cookie_header( IHttpCookieManager *mgr, const WCHAR *host,
        const WCHAR *path, BOOL is_https );

/* Headers (headers.c) */
HRESULT http_request_headers_create( IHttpRequestHeaderCollection **out );
HRESULT http_response_headers_create( IHttpResponseHeaderCollection **out );
HRESULT http_content_headers_create( IHttpContentHeaderCollection **out );
HRESULT http_headers_serialize_raw( IInspectable *headers, WCHAR **out );
HRESULT http_headers_merge_defaults( IHttpRequestHeaderCollection *dst, IHttpRequestHeaderCollection *defaults );
BOOL http_is_content_header_name( const WCHAR *name );

/* Message / Result / Transport (message.c) */
HRESULT http_request_message_create( IHttpMethod *method, IUriRuntimeClass *uri, IHttpRequestMessage **out );
HRESULT http_response_message_create( HttpStatusCode status, IHttpResponseMessage **out );
HRESULT http_transport_info_create( IHttpTransportInformation **out );
HRESULT http_request_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, IHttpRequestResult **out );
HRESULT http_get_string_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, HSTRING val, IHttpGetStringResult **out );
HRESULT http_get_buffer_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, IBuffer *val, IHttpGetBufferResult **out );
HRESULT http_get_input_stream_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, IInputStream *val, IHttpGetInputStreamResult **out );
HRESULT http_inspectable_map_create( IMap_HSTRING_IInspectable **out );

/* Filter (filter.c) */
HRESULT http_base_protocol_filter_create( IHttpBaseProtocolFilter **out );
BOOL http_base_protocol_filter_is_ours( IHttpBaseProtocolFilter *filter );
HRESULT http_base_protocol_filter_send_with_option( IHttpBaseProtocolFilter *filter,
        IHttpRequestMessage *request, HttpCompletionOption option,
        IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress **out );

/* Thread-safe IWeakReferenceSource helper (main.c) */
struct http_weak_ref;
struct http_weak_source
{
    IWeakReferenceSource IWeakReferenceSource_iface;
    IUnknown *owner;
    LONG *owner_ref;
    struct http_weak_ref *weak_ref;
    SRWLOCK lock;
};
void http_weak_source_init( struct http_weak_source *src, IUnknown *owner, LONG *owner_ref );
void http_weak_source_invalidate( struct http_weak_source *src );
BOOL http_is_weak_ref_source_iid( REFIID iid );

/* Activation factories */
extern IActivationFactory *http_client_factory;
extern IActivationFactory *http_request_message_factory;
extern IActivationFactory *http_response_message_factory;
extern IActivationFactory *http_method_factory;
extern IActivationFactory *http_cookie_factory;
extern IActivationFactory *http_string_content_factory;
extern IActivationFactory *http_form_urlencoded_content_factory;
extern IActivationFactory *http_buffer_content_factory;
extern IActivationFactory *http_stream_content_factory;
extern IActivationFactory *http_multipart_content_factory;
extern IActivationFactory *http_multipart_form_data_content_factory;
extern IActivationFactory *http_base_protocol_filter_factory;
extern IActivationFactory *http_content_header_collection_factory;
extern IActivationFactory *http_name_value_header_factory;
extern IActivationFactory *http_credentials_header_factory;
extern IActivationFactory *http_media_type_header_factory;
extern IActivationFactory *http_media_type_with_quality_header_factory;
extern IActivationFactory *http_product_header_factory;
extern IActivationFactory *http_product_info_header_factory;
extern IActivationFactory *http_challenge_header_factory;
extern IActivationFactory *http_connection_option_header_factory;
extern IActivationFactory *http_content_coding_header_factory;
extern IActivationFactory *http_content_coding_with_quality_header_factory;
extern IActivationFactory *http_content_disposition_header_factory;
extern IActivationFactory *http_content_range_header_factory;
extern IActivationFactory *http_cookie_pair_header_factory;
extern IActivationFactory *http_date_or_delta_header_factory;
extern IActivationFactory *http_expectation_header_factory;
extern IActivationFactory *http_language_range_with_quality_header_factory;
extern IActivationFactory *http_transfer_coding_header_factory;

#endif /* __WINE_WINDOWS_WEB_HTTP_PRIVATE_H */
