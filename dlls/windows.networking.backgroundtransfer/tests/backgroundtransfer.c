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
#define CONST_VTABLE
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "winstring.h"
#include "initguid.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Web
#define WIDL_using_Windows_Networking_BackgroundTransfer
#include "windows.foundation.h"
#include "windows.storage.h"
#include "windows.web.h"
#include "windows.networking.backgroundtransfer.h"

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

/* ======================== Minimal mock IStorageFile / IStorageItem ======================== */

struct mock_storage_file
{
    IStorageFile IStorageFile_iface;
    IStorageItem IStorageItem_iface;
    LONG ref;
    WCHAR path[MAX_PATH];
};

static inline struct mock_storage_file *impl_from_file( IStorageFile *iface )
{
    return CONTAINING_RECORD( iface, struct mock_storage_file, IStorageFile_iface );
}

static inline struct mock_storage_file *impl_from_item( IStorageItem *iface )
{
    return CONTAINING_RECORD( iface, struct mock_storage_file, IStorageItem_iface );
}

static HRESULT WINAPI mock_file_QI( IStorageFile *iface, REFIID iid, void **out )
{
    struct mock_storage_file *impl = impl_from_file( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IStorageFile ))
        *out = &impl->IStorageFile_iface;
    else if (IsEqualGUID( iid, &IID_IStorageItem ))
        *out = &impl->IStorageItem_iface;
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    IUnknown_AddRef( (IUnknown *)*out );
    return S_OK;
}

static ULONG WINAPI mock_file_AddRef( IStorageFile *iface )
{
    return InterlockedIncrement( &impl_from_file( iface )->ref );
}

static ULONG WINAPI mock_file_Release( IStorageFile *iface )
{
    struct mock_storage_file *impl = impl_from_file( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI mock_file_GetIids( IStorageFile *iface, ULONG *c, IID **iids )
{ *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI mock_file_GetRuntimeClassName( IStorageFile *iface, HSTRING *n )
{ *n = NULL; return S_OK; }
static HRESULT WINAPI mock_file_GetTrustLevel( IStorageFile *iface, TrustLevel *tl )
{ *tl = BaseTrust; return S_OK; }
static HRESULT WINAPI mock_file_get_FileType( IStorageFile *iface, HSTRING *v )
{ *v = make_hstr( L".bin" ); return S_OK; }
static HRESULT WINAPI mock_file_get_ContentType( IStorageFile *iface, HSTRING *v )
{ *v = make_hstr( L"application/octet-stream" ); return S_OK; }
static HRESULT WINAPI mock_file_OpenAsync( IStorageFile *iface, FileAccessMode m,
        __FIAsyncOperation_1_Windows__CStorage__CStreams__CIRandomAccessStream **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_OpenTransactedWriteAsync( IStorageFile *iface,
        __FIAsyncOperation_1_Windows__CStorage__CStorageStreamTransaction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_Copy1( IStorageFile *iface, IStorageFolder *f,
        __FIAsyncOperation_1_Windows__CStorage__CStorageFile **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_Copy2( IStorageFile *iface, IStorageFolder *f, HSTRING n,
        __FIAsyncOperation_1_Windows__CStorage__CStorageFile **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_Copy3( IStorageFile *iface, IStorageFolder *f, HSTRING n,
        NameCollisionOption opt, __FIAsyncOperation_1_Windows__CStorage__CStorageFile **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_CopyReplace( IStorageFile *iface, IStorageFile *f, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_Move1( IStorageFile *iface, IStorageFolder *f, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_Move2( IStorageFile *iface, IStorageFolder *f, HSTRING n, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_Move3( IStorageFile *iface, IStorageFolder *f, HSTRING n,
        NameCollisionOption opt, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_file_MoveReplace( IStorageFile *iface, IStorageFile *f, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }

static const IStorageFileVtbl mock_file_vtbl =
{
    mock_file_QI, mock_file_AddRef, mock_file_Release,
    mock_file_GetIids, mock_file_GetRuntimeClassName, mock_file_GetTrustLevel,
    mock_file_get_FileType, mock_file_get_ContentType,
    mock_file_OpenAsync, mock_file_OpenTransactedWriteAsync,
    mock_file_Copy1, mock_file_Copy2, mock_file_Copy3, mock_file_CopyReplace,
    mock_file_Move1, mock_file_Move2, mock_file_Move3, mock_file_MoveReplace,
};

static HRESULT WINAPI mock_item_QI( IStorageItem *iface, REFIID iid, void **out )
{
    return mock_file_QI( &impl_from_item( iface )->IStorageFile_iface, iid, out );
}
static ULONG WINAPI mock_item_AddRef( IStorageItem *iface )
{
    return mock_file_AddRef( &impl_from_item( iface )->IStorageFile_iface );
}
static ULONG WINAPI mock_item_Release( IStorageItem *iface )
{
    return mock_file_Release( &impl_from_item( iface )->IStorageFile_iface );
}
static HRESULT WINAPI mock_item_GetIids( IStorageItem *iface, ULONG *c, IID **iids )
{ *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI mock_item_GetRuntimeClassName( IStorageItem *iface, HSTRING *n )
{ *n = NULL; return S_OK; }
static HRESULT WINAPI mock_item_GetTrustLevel( IStorageItem *iface, TrustLevel *tl )
{ *tl = BaseTrust; return S_OK; }
static HRESULT WINAPI mock_item_Rename1( IStorageItem *iface, HSTRING n, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_item_Rename2( IStorageItem *iface, HSTRING n, NameCollisionOption opt, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_item_Delete1( IStorageItem *iface, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_item_Delete2( IStorageItem *iface, StorageDeleteOption opt, IAsyncAction **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_item_GetBasicProps( IStorageItem *iface,
        __FIAsyncOperation_1_Windows__CStorage__CFileProperties__CBasicProperties **op )
{ *op = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mock_item_get_Name( IStorageItem *iface, HSTRING *v )
{
    *v = make_hstr( L"download.bin" );
    return S_OK;
}
static HRESULT WINAPI mock_item_get_Path( IStorageItem *iface, HSTRING *v )
{
    struct mock_storage_file *impl = impl_from_item( iface );
    return WindowsCreateString( impl->path, wcslen( impl->path ), v );
}
static HRESULT WINAPI mock_item_get_Attributes( IStorageItem *iface, FileAttributes *v )
{ *v = FileAttributes_Normal; return S_OK; }
static HRESULT WINAPI mock_item_get_DateCreated( IStorageItem *iface, DateTime *v )
{ v->UniversalTime = 0; return S_OK; }
static HRESULT WINAPI mock_item_IsOfType( IStorageItem *iface, StorageItemTypes t, boolean *v )
{ *v = (t == StorageItemTypes_File); return S_OK; }

static const IStorageItemVtbl mock_item_vtbl =
{
    mock_item_QI, mock_item_AddRef, mock_item_Release,
    mock_item_GetIids, mock_item_GetRuntimeClassName, mock_item_GetTrustLevel,
    mock_item_Rename1, mock_item_Rename2, mock_item_Delete1, mock_item_Delete2,
    mock_item_GetBasicProps, mock_item_get_Name, mock_item_get_Path,
    mock_item_get_Attributes, mock_item_get_DateCreated, mock_item_IsOfType,
};

static IStorageFile *create_mock_storage_file( const WCHAR *path )
{
    struct mock_storage_file *impl = calloc( 1, sizeof(*impl) );
    impl->IStorageFile_iface.lpVtbl = &mock_file_vtbl;
    impl->IStorageItem_iface.lpVtbl = &mock_item_vtbl;
    impl->ref = 1;
    wcscpy( impl->path, path );
    return &impl->IStorageFile_iface;
}

/* ======================== Unit tests ======================== */

static void test_groups_and_errors( void )
{
    HSTRING cls, name, got_name = NULL;
    IBackgroundTransferGroupStatics *gstat = NULL;
    IBackgroundTransferGroup *grp = NULL;
    IBackgroundTransferErrorStaticMethods *estat = NULL;
    BackgroundTransferBehavior beh = BackgroundTransferBehavior_Serialized;
    WebErrorStatus status = WebErrorStatus_Unknown;
    IAgileObject *agile = NULL;
    IUnknown *ref_tracker = NULL;
    HRESULT hr;

    cls = make_hstr( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferGroup );
    hr = RoGetActivationFactory( cls, &IID_IBackgroundTransferGroupStatics, (void **)&gstat );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "BackgroundTransferGroup statics failed: %#lx\n", hr );
    if (FAILED(hr)) return;

    name = make_hstr( L"test-group" );
    hr = IBackgroundTransferGroupStatics_CreateGroup( gstat, name, &grp );
    WindowsDeleteString( name );
    ok( hr == S_OK, "CreateGroup failed: %#lx\n", hr );

    hr = IBackgroundTransferGroup_QueryInterface( grp, &IID_IAgileObject, (void **)&agile );
    ok( hr == S_OK, "Group QI(IAgileObject) failed: %#lx\n", hr );
    if (agile) IAgileObject_Release( agile );

    hr = IBackgroundTransferGroup_QueryInterface( grp, &IID_IReferenceTracker_test, (void **)&ref_tracker );
    ok( hr == E_NOINTERFACE, "Group QI(IReferenceTracker) expected E_NOINTERFACE, got %#lx\n", hr );

    hr = IBackgroundTransferGroup_get_Name( grp, &got_name );
    ok( hr == S_OK, "get_Name failed: %#lx\n", hr );
    ok( !wcscmp( WindowsGetStringRawBuffer( got_name, NULL ), L"test-group" ), "Unexpected group name\n" );
    WindowsDeleteString( got_name );

    hr = IBackgroundTransferGroup_get_TransferBehavior( grp, &beh );
    ok( hr == S_OK && beh == BackgroundTransferBehavior_Parallel, "Default behavior=%d hr=%#lx\n", beh, hr );

    hr = IBackgroundTransferGroup_put_TransferBehavior( grp, BackgroundTransferBehavior_Serialized );
    ok( hr == S_OK, "put_TransferBehavior failed: %#lx\n", hr );
    hr = IBackgroundTransferGroup_get_TransferBehavior( grp, &beh );
    ok( hr == S_OK && beh == BackgroundTransferBehavior_Serialized, "Updated behavior=%d hr=%#lx\n", beh, hr );

    IBackgroundTransferGroup_Release( grp );
    IBackgroundTransferGroupStatics_Release( gstat );

    cls = make_hstr( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundTransferError );
    hr = RoGetActivationFactory( cls, &IID_IBackgroundTransferErrorStaticMethods, (void **)&estat );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "BackgroundTransferError statics failed: %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IBackgroundTransferErrorStaticMethods_GetStatus( estat, (INT32)0x80190194, &status );
        ok( hr == S_OK && status == WebErrorStatus_NotFound, "404 status=%d hr=%#lx\n", status, hr );

        hr = IBackgroundTransferErrorStaticMethods_GetStatus( estat, (INT32)E_ABORT, &status );
        ok( hr == S_OK && status == WebErrorStatus_OperationCanceled, "E_ABORT status=%d hr=%#lx\n", status, hr );

        IBackgroundTransferErrorStaticMethods_Release( estat );
    }
}

static void test_current_downloads_empty( void )
{
    HSTRING cls;
    IBackgroundDownloaderStaticMethods *stat = NULL;
    IAsyncOperation_IVectorView_DownloadOperation *op = NULL;
    IVectorView_DownloadOperation *view = NULL;
    UINT32 count = 99;
    HRESULT hr;

    cls = make_hstr( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundDownloader );
    hr = RoGetActivationFactory( cls, &IID_IBackgroundDownloaderStaticMethods, (void **)&stat );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "BackgroundDownloader statics failed: %#lx\n", hr );
    if (FAILED(hr)) return;

    hr = IBackgroundDownloaderStaticMethods_GetCurrentDownloadsAsync( stat, &op );
    ok( hr == S_OK && op != NULL, "GetCurrentDownloadsAsync failed: %#lx\n", hr );
    if (op)
    {
        wait_async_info( (IUnknown *)op );
        hr = IAsyncOperation_IVectorView_DownloadOperation_GetResults( op, &view );
        ok( hr == S_OK && view != NULL, "GetResults failed: %#lx\n", hr );
        if (view)
        {
            hr = IVectorView_DownloadOperation_get_Size( view, &count );
            ok( hr == S_OK && count == 0, "Expected 0 active downloads, got %u (hr=%#lx)\n", count, hr );
            IVectorView_DownloadOperation_Release( view );
        }
        IAsyncOperation_IVectorView_DownloadOperation_Release( op );
    }

    IBackgroundDownloaderStaticMethods_Release( stat );
}

/* ======================== Loopback HTTP Download Test ======================== */

static const char test_payload[] = "Kombucha BackgroundTransfer loopback payload 0123456789!";

struct dl_server_ctx
{
    SOCKET listen_sock;
};

static DWORD WINAPI dl_server_thread( void *arg )
{
    struct dl_server_ctx *ctx = arg;
    SOCKET client;
    char req_buf[2048];
    char resp_buf[1024];
    int n, rlen;

    client = accept( ctx->listen_sock, NULL, NULL );
    if (client == INVALID_SOCKET) return 0;

    n = recv( client, req_buf, sizeof(req_buf) - 1, 0 );
    if (n > 0)
    {
        rlen = sprintf( resp_buf,
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: application/octet-stream\r\n"
                "Content-Length: %u\r\n"
                "X-Bg-Test: ok\r\n"
                "Connection: close\r\n\r\n"
                "%s",
                (unsigned)strlen( test_payload ), test_payload );
        send( client, resp_buf, rlen, 0 );
    }

    closesocket( client );
    return 0;
}

static void test_loopback_download( void )
{
    WSADATA wsa;
    SOCKET listen_sock;
    struct sockaddr_in addr;
    int addrlen = sizeof(addr);
    struct dl_server_ctx sctx;
    HANDLE hthread;
    WCHAR url[128], tmp_dir[MAX_PATH], tmp_file[MAX_PATH];
    HSTRING cls, hdr_k, hdr_v;
    IInspectable *insp = NULL;
    IBackgroundDownloader *dl = NULL;
    IBackgroundTransferBase *base = NULL;
    IUriRuntimeClass *uri = NULL;
    IStorageFile *file = NULL;
    IDownloadOperation *dlop = NULL;
    IAsyncOperationWithProgress_DownloadOperation_DownloadOperation *start_op = NULL;
    IDownloadOperation *res_op = NULL;
    IResponseInformation *rinfo = NULL;
    BackgroundDownloadProgress prog;
    UINT32 status_code = 0;
    IAgileObject *agile = NULL;
    IUnknown *ref_tracker = NULL;
    HANDLE hf;
    char file_buf[256];
    DWORD read_bytes = 0;
    HRESULT hr;

    if (WSAStartup( MAKEWORD(2, 2), &wsa ) != 0)
    {
        skip( "WSAStartup failed\n" );
        return;
    }

    listen_sock = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
    ok( listen_sock != INVALID_SOCKET, "socket() failed\n" );
    memset( &addr, 0, sizeof(addr) );
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
    addr.sin_port = 0;

    ok( bind( listen_sock, (struct sockaddr *)&addr, sizeof(addr) ) == 0, "bind() failed\n" );
    ok( listen( listen_sock, 4 ) == 0, "listen() failed\n" );
    ok( getsockname( listen_sock, (struct sockaddr *)&addr, &addrlen ) == 0, "getsockname() failed\n" );

    sctx.listen_sock = listen_sock;
    hthread = CreateThread( NULL, 0, dl_server_thread, &sctx, 0, NULL );
    ok( hthread != NULL, "CreateThread failed\n" );

    GetTempPathW( ARRAY_SIZE(tmp_dir), tmp_dir );
    GetTempFileNameW( tmp_dir, L"bgt", 0, tmp_file );
    file = create_mock_storage_file( tmp_file );

    cls = make_hstr( RuntimeClass_Windows_Networking_BackgroundTransfer_BackgroundDownloader );
    hr = RoActivateInstance( cls, &insp );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "RoActivateInstance(BackgroundDownloader) failed: %#lx\n", hr );
    if (FAILED(hr)) goto cleanup;

    hr = IInspectable_QueryInterface( insp, &IID_IAgileObject, (void **)&agile );
    ok( hr == S_OK, "Downloader QI(IAgileObject) failed: %#lx\n", hr );
    if (agile) IAgileObject_Release( agile );

    hr = IInspectable_QueryInterface( insp, &IID_IReferenceTracker_test, (void **)&ref_tracker );
    ok( hr == E_NOINTERFACE, "Downloader QI(IReferenceTracker) expected E_NOINTERFACE, got %#lx\n", hr );

    hr = IInspectable_QueryInterface( insp, &IID_IBackgroundDownloader, (void **)&dl );
    ok( hr == S_OK, "QI(IBackgroundDownloader) failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IBackgroundTransferBase, (void **)&base );
    ok( hr == S_OK, "QI(IBackgroundTransferBase) failed: %#lx\n", hr );

    hdr_k = make_hstr( L"X-Client-Header" );
    hdr_v = make_hstr( L"kombucha" );
    hr = IBackgroundTransferBase_SetRequestHeader( base, hdr_k, hdr_v );
    ok( hr == S_OK, "SetRequestHeader failed: %#lx\n", hr );
    WindowsDeleteString( hdr_k );
    WindowsDeleteString( hdr_v );

    swprintf( url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/payload.bin", ntohs( addr.sin_port ) );
    uri = make_uri( url );

    hr = IBackgroundDownloader_CreateDownload( dl, uri, file, &dlop );
    ok( hr == S_OK && dlop != NULL, "CreateDownload failed: %#lx\n", hr );
    if (dlop)
    {
        hr = IDownloadOperation_StartAsync( dlop, &start_op );
        ok( hr == S_OK && start_op != NULL, "StartAsync failed: %#lx\n", hr );
        if (start_op)
        {
            wait_async_info( (IUnknown *)start_op );
            hr = IAsyncOperationWithProgress_DownloadOperation_DownloadOperation_GetResults( start_op, &res_op );
            ok( hr == S_OK && res_op != NULL, "GetResults failed: %#lx\n", hr );
            if (res_op)
            {
                IBackgroundTransferOperation *btop = NULL;
                hr = IDownloadOperation_get_Progress( res_op, &prog );
                ok( hr == S_OK, "get_Progress failed: %#lx\n", hr );
                ok( prog.Status == BackgroundTransferStatus_Completed, "Expected Completed, got %d\n", prog.Status );
                ok( prog.BytesReceived == strlen( test_payload ), "Expected %u bytes, got %I64u\n",
                        (unsigned)strlen( test_payload ), prog.BytesReceived );

                hr = IDownloadOperation_QueryInterface( res_op, &IID_IBackgroundTransferOperation, (void **)&btop );
                ok( hr == S_OK && btop != NULL, "QI(IBackgroundTransferOperation) failed: %#lx\n", hr );
                if (btop)
                {
                    hr = IBackgroundTransferOperation_GetResponseInformation( btop, &rinfo );
                    ok( hr == S_OK && rinfo != NULL, "GetResponseInformation failed: %#lx\n", hr );
                    if (rinfo)
                    {
                        hr = IResponseInformation_get_StatusCode( rinfo, &status_code );
                        ok( hr == S_OK && status_code == 200, "Expected status 200, got %u (hr=%#lx)\n", status_code, hr );
                        IResponseInformation_Release( rinfo );
                    }
                    IBackgroundTransferOperation_Release( btop );
                }
                IDownloadOperation_Release( res_op );
            }
            IAsyncOperationWithProgress_DownloadOperation_DownloadOperation_Release( start_op );
        }
        IDownloadOperation_Release( dlop );
    }

    hf = CreateFileW( tmp_file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    ok( hf != INVALID_HANDLE_VALUE, "Failed to open downloaded file\n" );
    if (hf != INVALID_HANDLE_VALUE)
    {
        memset( file_buf, 0, sizeof(file_buf) );
        ok( ReadFile( hf, file_buf, sizeof(file_buf) - 1, &read_bytes, NULL ), "ReadFile failed\n" );
        ok( read_bytes == strlen( test_payload ), "File size %lu != %u\n", read_bytes, (unsigned)strlen( test_payload ) );
        ok( !strcmp( file_buf, test_payload ), "File content mismatch: %s\n", file_buf );
        CloseHandle( hf );
    }

cleanup:
    if (uri) IUriRuntimeClass_Release( uri );
    if (base) IBackgroundTransferBase_Release( base );
    if (dl) IBackgroundDownloader_Release( dl );
    if (insp) IInspectable_Release( insp );
    if (file) IStorageFile_Release( file );
    WaitForSingleObject( hthread, 3000 );
    CloseHandle( hthread );
    closesocket( listen_sock );
    DeleteFileW( tmp_file );
    WSACleanup();
}

START_TEST(backgroundtransfer)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );

    test_groups_and_errors();
    test_current_downloads_empty();
    test_loopback_download();

    RoUninitialize();
}
