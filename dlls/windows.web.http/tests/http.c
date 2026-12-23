/*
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
#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "roapi.h"
#include "initguid.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Web_Http
#define WIDL_using_Windows_Web_Http_Headers
#define WIDL_using_Windows_Web_Http_Filters
#include "robuffer.h"
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "windows.web.http.h"
#include "windows.web.http.headers.h"
#include "windows.web.http.filters.h"

#include "wine/test.h"

static const GUID IID_IReferenceTracker_test =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

static HSTRING make_hstr( const WCHAR *s )
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString( s, wcslen( s ), &h );
    ok( hr == S_OK, "WindowsCreateString failed: %#lx\n", hr );
    return h;
}

static IUriRuntimeClass *make_uri( const WCHAR *url )
{
    HSTRING cls = make_hstr( RuntimeClass_Windows_Foundation_Uri );
    HSTRING raw = make_hstr( url );
    IUriRuntimeClassFactory *fac = NULL;
    IUriRuntimeClass *uri = NULL;
    HRESULT hr;

    hr = RoGetActivationFactory( cls, &IID_IUriRuntimeClassFactory, (void **)&fac );
    ok( hr == S_OK, "RoGetActivationFactory(Uri) failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IUriRuntimeClassFactory_CreateUri( fac, raw, &uri );
        ok( hr == S_OK, "CreateUri(%s) failed: %#lx\n", wine_dbgstr_w(url), hr );
        IUriRuntimeClassFactory_Release( fac );
    }
    WindowsDeleteString( raw );
    WindowsDeleteString( cls );
    return uri;
}

static void wait_async_info( IUnknown *op )
{
    IAsyncInfo *info = NULL;
    AsyncStatus st = Started;
    DWORD ticks = 0;
    HRESULT hr = IUnknown_QueryInterface( op, &IID_IAsyncInfo, (void **)&info );
    ok( hr == S_OK, "QI(IAsyncInfo) failed: %#lx\n", hr );
    if (FAILED(hr)) return;
    while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started && ticks < 5000)
    {
        Sleep( 5 );
        ticks += 5;
    }
    ok( st != Started, "Async operation timed out\n" );
    IAsyncInfo_Release( info );
}

static void test_methods_and_headers( void )
{
    HSTRING cls, s1, s2, out_str = NULL;
    IHttpMethodStatics *mstat = NULL;
    IHttpMethod *m_get = NULL, *m_post = NULL;
    IHttpRequestMessage *req = NULL;
    IHttpRequestHeaderCollection *hdrs = NULL;
    IHttpCredentialsHeaderValueFactory *cfac = NULL;
    IHttpCredentialsHeaderValue *cred = NULL;
    IHttpNameValueHeaderValueFactory *nvfac = NULL;
    IHttpNameValueHeaderValue *nv = NULL;
    IHttpProductInfoHeaderValueCollection *ua = NULL;
    IMap_HSTRING_HSTRING *map = NULL;
    IInspectable *insp = NULL;
    IAgileObject *agile = NULL;
    IUnknown *ref_tracker = NULL;
    boolean ok_flag = FALSE;
    HRESULT hr;

    cls = make_hstr( RuntimeClass_Windows_Web_Http_HttpMethod );
    hr = RoGetActivationFactory( cls, &IID_IHttpMethodStatics, (void **)&mstat );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "HttpMethod statics failed: %#lx\n", hr );

    hr = IHttpMethodStatics_get_Get( mstat, &m_get );
    ok( hr == S_OK, "get_Get failed: %#lx\n", hr );
    hr = IHttpMethod_get_Method( m_get, &out_str );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"GET" ), "unexpected method\n" );
    WindowsDeleteString( out_str );

    /* Check IAgileObject supported and IReferenceTracker rejected */
    hr = IHttpMethod_QueryInterface( m_get, &IID_IAgileObject, (void **)&agile );
    ok( hr == S_OK, "IAgileObject expected S_OK, got %#lx\n", hr );
    if (agile) IAgileObject_Release( agile );

    hr = IHttpMethod_QueryInterface( m_get, &IID_IReferenceTracker_test, (void **)&ref_tracker );
    ok( hr == E_NOINTERFACE, "IReferenceTracker expected E_NOINTERFACE, got %#lx\n", hr );

    hr = IHttpMethodStatics_get_Post( mstat, &m_post );
    ok( hr == S_OK, "get_Post failed: %#lx\n", hr );
    IHttpMethod_Release( m_post );
    IHttpMethod_Release( m_get );
    IHttpMethodStatics_Release( mstat );

    /* HttpCredentialsHeaderValue */
    cls = make_hstr( RuntimeClass_Windows_Web_Http_Headers_HttpCredentialsHeaderValue );
    hr = RoGetActivationFactory( cls, &IID_IHttpCredentialsHeaderValueFactory, (void **)&cfac );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "HttpCredentialsHeaderValueFactory failed: %#lx\n", hr );

    s1 = make_hstr( L"Bearer" );
    s2 = make_hstr( L"secret-token" );
    hr = IHttpCredentialsHeaderValueFactory_CreateFromSchemeWithToken( cfac, s1, s2, &cred );
    ok( hr == S_OK, "CreateFromSchemeWithToken failed: %#lx\n", hr );
    WindowsDeleteString( s1 );
    WindowsDeleteString( s2 );

    /* HttpNameValueHeaderValue */
    cls = make_hstr( RuntimeClass_Windows_Web_Http_Headers_HttpNameValueHeaderValue );
    hr = RoGetActivationFactory( cls, &IID_IHttpNameValueHeaderValueFactory, (void **)&nvfac );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "HttpNameValueHeaderValueFactory failed: %#lx\n", hr );
    s1 = make_hstr( L"no-cache" );
    hr = IHttpNameValueHeaderValueFactory_CreateFromName( nvfac, s1, &nv );
    ok( hr == S_OK, "CreateFromName failed: %#lx\n", hr );
    WindowsDeleteString( s1 );
    IHttpNameValueHeaderValue_Release( nv );
    IHttpNameValueHeaderValueFactory_Release( nvfac );

    /* HttpRequestMessage + Headers */
    cls = make_hstr( RuntimeClass_Windows_Web_Http_HttpRequestMessage );
    hr = RoActivateInstance( cls, &insp );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoActivateInstance(HttpRequestMessage) failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IHttpRequestMessage, (void **)&req );
    ok( hr == S_OK, "QI(IHttpRequestMessage) failed: %#lx\n", hr );
    IInspectable_Release( insp );

    hr = IHttpRequestMessage_get_Headers( req, &hdrs );
    ok( hr == S_OK, "get_Headers failed: %#lx\n", hr );

    hr = IHttpRequestHeaderCollection_put_Authorization( hdrs, cred );
    ok( hr == S_OK, "put_Authorization failed: %#lx\n", hr );

    hr = IHttpRequestHeaderCollection_get_UserAgent( hdrs, &ua );
    ok( hr == S_OK, "get_UserAgent failed: %#lx\n", hr );
    s1 = make_hstr( L"KombuchaTest/1.0" );
    hr = IHttpProductInfoHeaderValueCollection_TryParseAdd( ua, s1, &ok_flag );
    ok( hr == S_OK && ok_flag, "UserAgent.TryParseAdd failed: %#lx, %d\n", hr, ok_flag );
    WindowsDeleteString( s1 );
    IHttpProductInfoHeaderValueCollection_Release( ua );

    /* Case-insensitive map lookup */
    hr = IHttpRequestHeaderCollection_QueryInterface( hdrs, &IID_IMap_HSTRING_HSTRING, (void **)&map );
    ok( hr == S_OK, "QI(IMap<HSTRING,HSTRING>) failed: %#lx\n", hr );
    s1 = make_hstr( L"authorization" );
    hr = IMap_HSTRING_HSTRING_Lookup( map, s1, &out_str );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"Bearer secret-token" ),
            "Lookup(authorization) got hr=%#lx val=%s\n", hr, wine_dbgstr_w( WindowsGetStringRawBuffer( out_str, NULL ) ) );
    WindowsDeleteString( s1 );
    WindowsDeleteString( out_str );

    IMap_HSTRING_HSTRING_Release( map );
    IHttpRequestHeaderCollection_Release( hdrs );
    IHttpRequestMessage_Release( req );
    IHttpCredentialsHeaderValue_Release( cred );
    IHttpCredentialsHeaderValueFactory_Release( cfac );
}

static void test_content_and_filter_defaults( void )
{
    HSTRING cls, s1, out_str = NULL;
    IHttpStringContentFactory *sfac = NULL;
    IHttpContent *content = NULL;
    IAsyncOperationWithProgress_HSTRING_UINT64 *sop = NULL;
    IInspectable *insp = NULL;
    IHttpBaseProtocolFilter *filter = NULL;
    IHttpBaseProtocolFilter2 *filter2 = NULL;
    UINT64 len = 0;
    boolean ok_flag = FALSE, bval = FALSE;
    UINT32 max_conns = 0;
    HttpVersion ver = HttpVersion_None;
    HRESULT hr;

    cls = make_hstr( RuntimeClass_Windows_Web_Http_HttpStringContent );
    hr = RoGetActivationFactory( cls, &IID_IHttpStringContentFactory, (void **)&sfac );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "HttpStringContentFactory failed: %#lx\n", hr );

    s1 = make_hstr( L"Hello Kombucha HTTP" );
    hr = IHttpStringContentFactory_CreateFromString( sfac, s1, &content );
    WindowsDeleteString( s1 );
    ok( hr == S_OK, "CreateFromString failed: %#lx\n", hr );

    hr = IHttpContent_TryComputeLength( content, &len, &ok_flag );
    ok( hr == S_OK && ok_flag && len == 19, "TryComputeLength got hr=%#lx ok=%d len=%llu\n", hr, ok_flag, (unsigned long long)len );

    hr = IHttpContent_ReadAsStringAsync( content, &sop );
    ok( hr == S_OK, "ReadAsStringAsync failed: %#lx\n", hr );
    wait_async_info( (IUnknown *)sop );
    hr = IAsyncOperationWithProgress_HSTRING_UINT64_GetResults( sop, &out_str );
    ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"Hello Kombucha HTTP" ), "unexpected string\n" );
    WindowsDeleteString( out_str );
    IAsyncOperationWithProgress_HSTRING_UINT64_Release( sop );
    IHttpContent_Release( content );
    IHttpStringContentFactory_Release( sfac );

    /* HttpBaseProtocolFilter defaults */
    cls = make_hstr( RuntimeClass_Windows_Web_Http_Filters_HttpBaseProtocolFilter );
    hr = RoActivateInstance( cls, &insp );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoActivateInstance(HttpBaseProtocolFilter) failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IHttpBaseProtocolFilter, (void **)&filter );
    ok( hr == S_OK, "QI(IHttpBaseProtocolFilter) failed: %#lx\n", hr );
    IInspectable_Release( insp );

    hr = IHttpBaseProtocolFilter_get_AllowAutoRedirect( filter, &bval );
    ok( hr == S_OK && bval == TRUE, "AllowAutoRedirect expected TRUE\n" );
    hr = IHttpBaseProtocolFilter_get_AutomaticDecompression( filter, &bval );
    ok( hr == S_OK && bval == TRUE, "AutomaticDecompression expected TRUE\n" );
    hr = IHttpBaseProtocolFilter_get_MaxConnectionsPerServer( filter, &max_conns );
    ok( hr == S_OK && max_conns == 6, "MaxConnectionsPerServer expected 6, got %u\n", max_conns );

    hr = IHttpBaseProtocolFilter_QueryInterface( filter, &IID_IHttpBaseProtocolFilter2, (void **)&filter2 );
    ok( hr == S_OK, "QI(IHttpBaseProtocolFilter2) failed: %#lx\n", hr );
    hr = IHttpBaseProtocolFilter2_get_MaxVersion( filter2, &ver );
    ok( hr == S_OK && ver == HttpVersion_Http20, "MaxVersion expected Http20, got %d\n", ver );

    IHttpBaseProtocolFilter2_Release( filter2 );
    IHttpBaseProtocolFilter_Release( filter );
}

/* ======================== Loopback HTTP Server Test ======================== */

struct loopback_server
{
    SOCKET listen_sock;
    unsigned short port;
    HANDLE thread;
    volatile LONG stop;
};

static DWORD WINAPI loopback_server_proc( void *param )
{
    struct loopback_server *srv = param;

    while (!srv->stop)
    {
        SOCKET c = accept( srv->listen_sock, NULL, NULL );
        char buf[4096];
        int n;
        if (c == INVALID_SOCKET) break;

        n = recv( c, buf, sizeof(buf) - 1, 0 );
        if (n > 0)
        {
            const char *resp;
            char dyn_resp[1024];
            buf[n] = 0;

            if (!strncmp( buf, "GET /hello ", 11 ))
            {
                resp = "HTTP/1.1 200 OK\r\n"
                       "Content-Type: text/plain; charset=utf-8\r\n"
                       "X-Server-Tag: Kombucha\r\n"
                       "Content-Length: 11\r\n"
                       "Connection: close\r\n\r\n"
                       "Hello World";
                send( c, resp, (int)strlen( resp ), 0 );
            }
            else if (!strncmp( buf, "POST /echo ", 11 ))
            {
                const char *hdr_end = strstr( buf, "\r\n\r\n" );
                const char *cl = strstr( buf, "Content-Length:" );
                int content_len = cl ? atoi( cl + 15 ) : 0;
                const char *body = "";
                int body_len = 0;

                while (!hdr_end && n < (int)sizeof(buf) - 1)
                {
                    int r = recv( c, buf + n, sizeof(buf) - 1 - n, 0 );
                    if (r <= 0) break;
                    n += r;
                    buf[n] = 0;
                    hdr_end = strstr( buf, "\r\n\r\n" );
                }
                if (hdr_end)
                {
                    if (!cl)
                    {
                        cl = strstr( buf, "Content-Length:" );
                        content_len = cl ? atoi( cl + 15 ) : 0;
                    }
                    body = hdr_end + 4;
                    body_len = n - (int)(body - buf);
                    while (body_len < content_len && n < (int)sizeof(buf) - 1)
                    {
                        int r = recv( c, buf + n, sizeof(buf) - 1 - n, 0 );
                        if (r <= 0) break;
                        n += r;
                        buf[n] = 0;
                        body_len = n - (int)(body - buf);
                    }
                }
                snprintf( dyn_resp, sizeof(dyn_resp),
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Type: text/plain; charset=utf-8\r\n"
                        "Content-Length: %d\r\n"
                        "Connection: close\r\n\r\n",
                        body_len );
                send( c, dyn_resp, (int)strlen( dyn_resp ), 0 );
                if (body_len > 0) send( c, body, body_len, 0 );
            }
            else
            {
                resp = "HTTP/1.1 404 Not Found\r\n"
                       "Content-Length: 9\r\n"
                       "Connection: close\r\n\r\n"
                       "Not Found";
                send( c, resp, (int)strlen( resp ), 0 );
            }
        }
        closesocket( c );
    }
    return 0;
}

static void test_loopback_http( void )
{
    WSADATA wsa;
    struct loopback_server srv;
    struct sockaddr_in addr;
    int addrlen = sizeof(addr);
    HSTRING cls, out_str = NULL, s1, s2;
    IInspectable *insp = NULL;
    IHttpClient *client = NULL;
    IHttpClient2 *client2 = NULL;
    IHttpRequestHeaderCollection *def_hdrs = NULL;
    IUriRuntimeClass *uri = NULL;
    IAsyncOperationWithProgress_HSTRING_HttpProgress *str_op = NULL;
    IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress *resp_op = NULL;
    IAsyncOperationWithProgress_HttpGetStringResult_HttpProgress *try_op = NULL;
    IHttpResponseMessage *resp = NULL, *checked = NULL;
    IHttpContent *post_content = NULL, *resp_content = NULL;
    IHttpStringContentFactory *sfac = NULL;
    IAsyncOperationWithProgress_HSTRING_UINT64 *read_op = NULL;
    IHttpGetStringResult *try_res = NULL;
    IClosable *closable = NULL;
    HttpStatusCode sc = HttpStatusCode_None;
    boolean ok_flag = FALSE;
    WCHAR url[128];
    HRESULT hr;

    if (WSAStartup( MAKEWORD(2, 2), &wsa ) != 0)
    {
        skip( "WSAStartup failed\n" );
        return;
    }

    memset( &srv, 0, sizeof(srv) );
    srv.listen_sock = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
    ok( srv.listen_sock != INVALID_SOCKET, "socket failed\n" );

    memset( &addr, 0, sizeof(addr) );
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
    addr.sin_port = 0;
    ok( bind( srv.listen_sock, (struct sockaddr *)&addr, sizeof(addr) ) == 0, "bind failed\n" );
    ok( getsockname( srv.listen_sock, (struct sockaddr *)&addr, &addrlen ) == 0, "getsockname failed\n" );
    srv.port = ntohs( addr.sin_port );
    ok( listen( srv.listen_sock, 4 ) == 0, "listen failed\n" );
    srv.thread = CreateThread( NULL, 0, loopback_server_proc, &srv, 0, NULL );
    ok( srv.thread != NULL, "CreateThread failed\n" );

    cls = make_hstr( RuntimeClass_Windows_Web_Http_HttpClient );
    hr = RoActivateInstance( cls, &insp );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoActivateInstance(HttpClient) failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IHttpClient, (void **)&client );
    ok( hr == S_OK, "QI(IHttpClient) failed: %#lx\n", hr );
    IInspectable_Release( insp );

    hr = IHttpClient_get_DefaultRequestHeaders( client, &def_hdrs );
    ok( hr == S_OK, "get_DefaultRequestHeaders failed: %#lx\n", hr );
    s1 = make_hstr( L"X-Client-Test" );
    s2 = make_hstr( L"1" );
    IHttpRequestHeaderCollection_TryAppendWithoutValidation( def_hdrs, s1, s2, &ok_flag );
    WindowsDeleteString( s1 );
    WindowsDeleteString( s2 );
    IHttpRequestHeaderCollection_Release( def_hdrs );

    /* 1. GET /hello via GetStringAsync */
    swprintf( url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/hello", srv.port );
    uri = make_uri( url );
    hr = IHttpClient_GetStringAsync( client, uri, &str_op );
    ok( hr == S_OK, "GetStringAsync failed: %#lx\n", hr );
    wait_async_info( (IUnknown *)str_op );
    hr = IAsyncOperationWithProgress_HSTRING_HttpProgress_GetResults( str_op, &out_str );
    ok( hr == S_OK, "GetStringAsync GetResults failed: %#lx\n", hr );
    ok( out_str && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"Hello World" ),
            "unexpected GET body: %s\n", wine_dbgstr_w( WindowsGetStringRawBuffer( out_str, NULL ) ) );
    WindowsDeleteString( out_str );
    IAsyncOperationWithProgress_HSTRING_HttpProgress_Release( str_op );
    IUriRuntimeClass_Release( uri );

    /* 2. POST /echo via PostAsync */
    cls = make_hstr( RuntimeClass_Windows_Web_Http_HttpStringContent );
    RoGetActivationFactory( cls, &IID_IHttpStringContentFactory, (void **)&sfac );
    WindowsDeleteString( cls );
    s1 = make_hstr( L"ping-payload" );
    IHttpStringContentFactory_CreateFromString( sfac, s1, &post_content );
    WindowsDeleteString( s1 );
    IHttpStringContentFactory_Release( sfac );

    swprintf( url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/echo", srv.port );
    uri = make_uri( url );
    hr = IHttpClient_PostAsync( client, uri, post_content, &resp_op );
    ok( hr == S_OK, "PostAsync failed: %#lx\n", hr );
    wait_async_info( (IUnknown *)resp_op );
    hr = IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_GetResults( resp_op, &resp );
    ok( hr == S_OK && resp != NULL, "PostAsync GetResults failed: %#lx\n", hr );
    hr = IHttpResponseMessage_get_StatusCode( resp, &sc );
    ok( hr == S_OK && sc == HttpStatusCode_Ok, "POST status expected 200, got %d\n", sc );
    hr = IHttpResponseMessage_EnsureSuccessStatusCode( resp, &checked );
    ok( hr == S_OK && checked != NULL, "EnsureSuccessStatusCode failed: %#lx\n", hr );
    if (checked) IHttpResponseMessage_Release( checked );

    IHttpResponseMessage_get_Content( resp, &resp_content );
    IHttpContent_ReadAsStringAsync( resp_content, &read_op );
    wait_async_info( (IUnknown *)read_op );
    out_str = NULL;
    IAsyncOperationWithProgress_HSTRING_UINT64_GetResults( read_op, &out_str );
    ok( out_str && !wcscmp( WindowsGetStringRawBuffer( out_str, NULL ), L"ping-payload" ),
            "unexpected POST echo: %s\n", wine_dbgstr_w( WindowsGetStringRawBuffer( out_str, NULL ) ) );
    WindowsDeleteString( out_str );
    IAsyncOperationWithProgress_HSTRING_UINT64_Release( read_op );
    IHttpContent_Release( resp_content );
    IHttpResponseMessage_Release( resp );
    IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_Release( resp_op );
    IHttpContent_Release( post_content );
    IUriRuntimeClass_Release( uri );

    /* 3. GET /missing -> 404 (SendRequest succeeds, EnsureSuccessStatusCode fails) */
    swprintf( url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/missing", srv.port );
    uri = make_uri( url );
    hr = IHttpClient_GetAsync( client, uri, &resp_op );
    ok( hr == S_OK, "GetAsync(/missing) failed: %#lx\n", hr );
    wait_async_info( (IUnknown *)resp_op );
    resp = NULL;
    hr = IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_GetResults( resp_op, &resp );
    ok( hr == S_OK && resp != NULL, "404 GetAsync should complete with response: %#lx\n", hr );
    IHttpResponseMessage_get_StatusCode( resp, &sc );
    ok( sc == HttpStatusCode_NotFound, "expected 404, got %d\n", sc );
    IHttpResponseMessage_get_IsSuccessStatusCode( resp, &ok_flag );
    ok( ok_flag == FALSE, "expected IsSuccessStatusCode == FALSE\n" );
    checked = NULL;
    hr = IHttpResponseMessage_EnsureSuccessStatusCode( resp, &checked );
    ok( FAILED(hr), "EnsureSuccessStatusCode should fail on 404, got %#lx\n", hr );
    IHttpResponseMessage_Release( resp );
    IAsyncOperationWithProgress_HttpResponseMessage_HttpProgress_Release( resp_op );

    /* 4. IHttpClient2::TryGetStringAsync on /missing returns Succeeded == FALSE without throwing */
    hr = IHttpClient_QueryInterface( client, &IID_IHttpClient2, (void **)&client2 );
    ok( hr == S_OK, "QI(IHttpClient2) failed: %#lx\n", hr );
    hr = IHttpClient2_TryGetStringAsync( client2, uri, &try_op );
    ok( hr == S_OK, "TryGetStringAsync failed: %#lx\n", hr );
    wait_async_info( (IUnknown *)try_op );
    hr = IAsyncOperationWithProgress_HttpGetStringResult_HttpProgress_GetResults( try_op, &try_res );
    ok( hr == S_OK && try_res != NULL, "TryGetStringAsync GetResults failed: %#lx\n", hr );
    IHttpGetStringResult_get_Succeeded( try_res, &ok_flag );
    ok( ok_flag == FALSE, "expected Succeeded == FALSE on 404\n" );
    IHttpGetStringResult_Release( try_res );
    IAsyncOperationWithProgress_HttpGetStringResult_HttpProgress_Release( try_op );
    IHttpClient2_Release( client2 );
    IUriRuntimeClass_Release( uri );

    /* 5. Close -> RO_E_CLOSED */
    hr = IHttpClient_QueryInterface( client, &IID_IClosable, (void **)&closable );
    ok( hr == S_OK, "QI(IClosable) failed: %#lx\n", hr );
    IClosable_Close( closable );
    IClosable_Release( closable );
    hr = IHttpClient_get_DefaultRequestHeaders( client, &def_hdrs );
    ok( hr == (HRESULT)0x80000013, "expected RO_E_CLOSED, got %#lx\n", hr );

    IHttpClient_Release( client );

    srv.stop = 1;
    closesocket( srv.listen_sock );
    WaitForSingleObject( srv.thread, 3000 );
    CloseHandle( srv.thread );
    WSACleanup();
}

START_TEST(http)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );

    test_methods_and_headers();
    test_content_and_filter_defaults();
    test_loopback_http();

    RoUninitialize();
}
