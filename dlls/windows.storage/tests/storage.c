/*
 * Copyright (C) 2025 Mohamad Al-Jaf
 * Copyright 2026 Conor McCarthy for CodeWeavers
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
#include "initguid.h"
#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winstring.h"
#include "shlobj.h"
#include "knownfolders.h"
#include "objbase.h"

#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_FileProperties
#define WIDL_using_Windows_Storage_Streams
#include "windows.foundation.h"
#include "windows.system.h"
#include "windows.storage.fileproperties.h"
#include "windows.storage.streams.h"
#include "windows.storage.h"
#include "robuffer.h"

#include "wine/test.h"

#define check_interface( obj, iid, is_broken ) check_interface_( __LINE__, obj, iid, is_broken )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL is_broken )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK || broken( is_broken && hr == E_NOINTERFACE ), "got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
        IUnknown_Release( unk );
}

#define DEFINE_ASYNC_COMPLETED_HANDLER( name, iface_type, async_type )                              \
    struct name                                                                                     \
    {                                                                                               \
        iface_type iface_type##_iface;                                                              \
        LONG ref;                                                                                   \
        BOOL invoked;                                                                               \
        HANDLE event;                                                                               \
    };                                                                                              \
                                                                                                    \
    static HRESULT WINAPI name##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                               \
        if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IAgileObject ) ||           \
            IsEqualGUID( iid, &IID_##iface_type ))                                                  \
        {                                                                                           \
            IUnknown_AddRef( iface );                                                               \
            *out = iface;                                                                           \
            return S_OK;                                                                            \
        }                                                                                           \
                                                                                                    \
        trace( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );            \
        *out = NULL;                                                                                \
        return E_NOINTERFACE;                                                                       \
    }                                                                                               \
                                                                                                    \
    static ULONG WINAPI name##_AddRef( iface_type *iface )                                          \
    {                                                                                               \
        struct name *impl = CONTAINING_RECORD( iface, struct name, iface_type##_iface );            \
        return InterlockedIncrement( &impl->ref );                                                  \
    }                                                                                               \
                                                                                                    \
    static ULONG WINAPI name##_Release( iface_type *iface )                                         \
    {                                                                                               \
        struct name *impl = CONTAINING_RECORD( iface, struct name, iface_type##_iface );            \
        ULONG ref = InterlockedDecrement( &impl->ref );                                             \
        if (!ref) free( impl );                                                                     \
        return ref;                                                                                 \
    }                                                                                               \
                                                                                                    \
    static HRESULT WINAPI name##_Invoke( iface_type *iface, async_type *async, AsyncStatus status ) \
    {                                                                                               \
        struct name *impl = CONTAINING_RECORD( iface, struct name, iface_type##_iface );            \
        ok( !impl->invoked, "invoked twice\n" );                                                    \
        impl->invoked = TRUE;                                                                       \
        if (impl->event) SetEvent( impl->event );                                                   \
        return S_OK;                                                                                \
    }                                                                                               \
                                                                                                    \
    static iface_type##Vtbl name##_vtbl =                                                           \
    {                                                                                               \
        name##_QueryInterface,                                                                      \
        name##_AddRef,                                                                              \
        name##_Release,                                                                             \
        name##_Invoke,                                                                              \
    };                                                                                              \
                                                                                                    \
    static iface_type *name##_create( HANDLE event )                                                \
    {                                                                                               \
        struct name *impl;                                                                          \
                                                                                                    \
        if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;                                      \
        impl->iface_type##_iface.lpVtbl = &name##_vtbl;                                             \
        impl->event = event;                                                                        \
        impl->ref = 1;                                                                              \
                                                                                                    \
        return &impl->iface_type##_iface;                                                           \
    }                                                                                               \
                                                                                                    \
    static DWORD await_##async_type( async_type *async, DWORD timeout )                             \
    {                                                                                               \
        iface_type *handler;                                                                        \
        HANDLE event;                                                                               \
        HRESULT hr;                                                                                 \
        DWORD ret;                                                                                  \
                                                                                                    \
        event = CreateEventW( NULL, FALSE, FALSE, NULL );                                           \
        ok( !!event, "CreateEventW failed, error %lu\n", GetLastError() );                          \
        handler = name##_create( event );                                                           \
        ok( !!handler, "Failed to create completion handler\n" );                                   \
        hr = async_type##_put_Completed( async, handler );                                          \
        ok( hr == S_OK, "put_Completed returned %#lx\n", hr );                                      \
        ret = WaitForSingleObject( event, timeout );                                                \
        ok( !ret, "WaitForSingleObject returned %#lx\n", ret );                                     \
        CloseHandle( event );                                                                       \
        iface_type##_Release( handler );                                                            \
                                                                                                    \
        return ret;                                                                                 \
    }

static HRESULT get_activation_factory( const WCHAR *name, IActivationFactory **factory )
{
    HSTRING str = NULL;
    HRESULT hr;

    hr = WindowsCreateString( name, wcslen( name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );

    if (hr == REGDB_E_CLASSNOTREG)
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( name ) );
    else if (hr == CLASS_E_CLASSNOTAVAILABLE)
        skip( "%s runtimeclass not available, skipping tests.\n", wine_dbgstr_w( name ) );

    return hr;
}

static void test_RandomAccessStreamReference(void)
{
    static const WCHAR *random_access_stream_reference_statics_name = L"Windows.Storage.Streams.RandomAccessStreamReference";
    IRandomAccessStreamReferenceStatics *random_access_stream_reference_statics = (void *)0xdeadbeef;
    IRandomAccessStreamReference *random_access_stream_reference = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    HSTRING str = NULL;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( random_access_stream_reference_statics_name, wcslen( random_access_stream_reference_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( random_access_stream_reference_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, FALSE );
    check_interface( factory, &IID_IInspectable, FALSE );
    check_interface( factory, &IID_IAgileObject, TRUE /* Supported after Windows 10 1607 */ );

    hr = IActivationFactory_QueryInterface( factory, &IID_IRandomAccessStreamReferenceStatics, (void **)&random_access_stream_reference_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IRandomAccessStreamReferenceStatics_CreateFromStream( random_access_stream_reference_statics, NULL, &random_access_stream_reference );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    ok( random_access_stream_reference == NULL, "IRandomAccessStreamReferenceStatics_CreateFromStream returned %p.\n", random_access_stream_reference );

    ref = IRandomAccessStreamReferenceStatics_Release( random_access_stream_reference_statics );
    ok( ref == 1, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 0, "got ref %ld.\n", ref );
}

DEFINE_ASYNC_COMPLETED_HANDLER( async_uint32_uint32_completed_handler, \
        IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32, IAsyncOperationWithProgress_UINT32_UINT32 )

DEFINE_ASYNC_COMPLETED_HANDLER( async_buffer_uint32_completed_handler, \
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32, IAsyncOperationWithProgress_IBuffer_UINT32 )

#define check_async_info( a, b, c ) check_async_info_( __LINE__, a, b, c )
static void check_async_info_( int line, void *async, AsyncStatus expect_status, HRESULT expect_hr )
{
    AsyncStatus async_status;
    IAsyncInfo *async_info;
    HRESULT hr, async_hr;
    UINT32 async_id;

    hr = IInspectable_QueryInterface( async, &IID_IAsyncInfo, (void **)&async_info );
    ok_(__FILE__, line)( hr == S_OK, "QueryInterface returned %#lx\n", hr );

    async_id = 0xdeadbeef;
    hr = IAsyncInfo_get_Id( async_info, &async_id );
    if (expect_status < 4) ok_(__FILE__, line)( hr == S_OK, "get_Id returned %#lx\n", hr );
    else ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "get_Id returned %#lx\n", hr );
    ok_(__FILE__, line)( !!async_id, "got id %u\n", async_id );

    async_status = 0xdeadbeef;
    hr = IAsyncInfo_get_Status( async_info, &async_status );
    if (expect_status < 4) ok_(__FILE__, line)( hr == S_OK, "get_Status returned %#lx\n", hr );
    else ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "get_Status returned %#lx\n", hr );
    ok_(__FILE__, line)( async_status == expect_status, "got status %u\n", async_status );

    async_hr = 0xdeadbeef;
    hr = IAsyncInfo_get_ErrorCode( async_info, &async_hr );
    if (expect_status < 4) ok_(__FILE__, line)( hr == S_OK, "get_ErrorCode returned %#lx\n", hr );
    else ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "get_ErrorCode returned %#lx\n", hr );
    if (expect_status < 4) ok_(__FILE__, line)( async_hr == expect_hr, "got error %#lx\n", async_hr );
    else ok_(__FILE__, line)( async_hr == E_ILLEGAL_METHOD_CALL, "got error %#lx\n", async_hr );

    IAsyncInfo_Release( async_info );
}

#define output_stream_write( a, b, c ) output_stream_write_(__LINE__, a, b, c )
static void output_stream_write_( unsigned int line, IOutputStream *output_stream, IBuffer *buffer, UINT32 count )
{
    IAsyncOperationWithProgress_UINT32_UINT32 *operation;
    UINT32 written;
    HRESULT hr;
    UINT res;

    hr = IBuffer_put_Length( buffer, count );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IOutputStream_WriteAsync( output_stream, buffer, &operation );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    res = await_IAsyncOperationWithProgress_UINT32_UINT32( operation, 1000 );
    ok( res == 0, "await_IAsyncOperationWithProgress_UINT32_UINT32 returned %#x\n", res );
    check_async_info( operation, Completed, S_OK );
    hr = IAsyncOperationWithProgress_UINT32_UINT32_GetResults( operation, &written );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    ok_(__FILE__, line)( written == count, "wrote %u bytes.\n", written );
    IAsyncOperationWithProgress_UINT32_UINT32_Release( operation );
}

#define input_stream_read( a, b, c, d, e, f ) input_stream_read_(__LINE__, a, b, c, d, e, f )
static void input_stream_read_( unsigned int line, IInputStream *input_stream, IBuffer *buffer, UINT32 count,
        AsyncStatus expect_status, HRESULT expect_hr, IBuffer **res_buffer )
{
    IAsyncOperationWithProgress_IBuffer_UINT32 *operation;
    HRESULT hr;
    UINT res;

    hr = IInputStream_ReadAsync( input_stream, buffer, count, 0, &operation );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    res = await_IAsyncOperationWithProgress_IBuffer_UINT32( operation, 1000 );
    ok_(__FILE__, line)( res == 0, "await_IAsyncOperationWithProgress_IBuffer_UINT32 returned %#x\n", res );
    check_async_info( operation, expect_status, expect_hr );
    hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults( operation, res_buffer );
    ok_(__FILE__, line)( hr == expect_hr, "got hr %#lx.\n", hr );
    IAsyncOperationWithProgress_IBuffer_UINT32_Release( operation );
}

static BYTE *buffer_get_data( IBuffer *buffer )
{
    IBufferByteAccess *access;
    BYTE *data = NULL;
    HRESULT hr;

    hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IBufferByteAccess_Buffer( access, &data );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IBufferByteAccess_Release( access );

    return data;
}

static void test_InMemoryRandomAccessStream(void)
{
    static const WCHAR *in_memory_stream_statics_name = L"Windows.Storage.Streams.InMemoryRandomAccessStream";
    static const WCHAR *buffer_statics_name = L"Windows.Storage.Streams.Buffer";
    IRandomAccessStream *in_memory_stream = (void *)0xdeadbeef;
    IInspectable *in_memory_inspectable = (void *)0xdeadbeef;
    IAsyncOperationWithProgress_IBuffer_UINT32 *operation;
    IAsyncOperationWithProgress_UINT32_UINT32 *write_op;
    IActivationFactory *factory = (void *)0xdeadbeef;
    const UINT64 uint64_value = 0xdeadbeefcafef00d;
    IBuffer *buffer, *res_buffer = NULL;
    IBufferFactory *buffer_factory;
    IOutputStream *output_stream;
    IInputStream *input_stream;
    BYTE byte_value = 0xab;
    BOOLEAN value_bool = 0;
    IClosable *closable;
    UINT64 value64 = 0;
    BYTE *data = NULL;
    UINT32 value = 0;
    HRESULT hr;
    LONG ref;

    if (FAILED(hr = get_activation_factory( in_memory_stream_statics_name, &factory )))
        return;

    check_interface( factory, &IID_IUnknown, FALSE );
    check_interface( factory, &IID_IInspectable, FALSE );
    check_interface( factory, &IID_IAgileObject, TRUE /* Supported after Windows 10 1607 */ );

    hr = IActivationFactory_ActivateInstance( factory, &in_memory_inspectable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ref = IActivationFactory_Release( factory );
    flaky ok( ref == 1, "got ref %ld.\n", ref );
    hr = IInspectable_QueryInterface( in_memory_inspectable, &IID_IRandomAccessStream, (void **)&in_memory_stream );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IInspectable_Release( in_memory_inspectable );

    check_interface( in_memory_stream, &IID_IClosable, FALSE );

    hr = IRandomAccessStream_QueryInterface( in_memory_stream, &IID_IInputStream, (void **)&input_stream );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    check_interface( input_stream, &IID_IUnknown, FALSE );
    check_interface( input_stream, &IID_IInspectable, FALSE );
    check_interface( input_stream, &IID_IRandomAccessStream, FALSE );
    check_interface( input_stream, &IID_IOutputStream, FALSE );
    check_interface( input_stream, &IID_IClosable, FALSE );

    hr = IRandomAccessStream_QueryInterface( in_memory_stream, &IID_IOutputStream, (void **)&output_stream );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    check_interface( output_stream, &IID_IUnknown, FALSE );
    check_interface( output_stream, &IID_IInspectable, FALSE );
    check_interface( output_stream, &IID_IRandomAccessStream, FALSE );
    check_interface( output_stream, &IID_IInputStream, FALSE );

    if (FAILED(hr = get_activation_factory( buffer_statics_name, &factory )))
        return;

    hr = IActivationFactory_QueryInterface( factory, &IID_IBufferFactory, (void **)&buffer_factory );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IBufferFactory_Create( buffer_factory, 17, &buffer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IBufferFactory_Release( buffer_factory );

    IActivationFactory_Release( factory );

    data = buffer_get_data( buffer );

    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 0, "got size %I64u.\n", value64 );
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 0, "got pos %I64u.\n", value64 );
    hr = IRandomAccessStream_Seek( in_memory_stream, 16 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 0, "got size %I64u.\n", value64 );
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 16, "got pos %I64u.\n", value64 );

    /* Write 0 bytes at position 16 */
    output_stream_write( output_stream, buffer, 0 );
    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 0, "got size %I64u.\n", value64 );
    /* Write 1 byte at position 16 */
    data[0] = byte_value;
    output_stream_write( output_stream, buffer, 1 );
    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 17, "got size %I64u.\n", value64 );

    hr = IRandomAccessStream_Seek( in_memory_stream, 0 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 0, "got pos %I64u.\n", value64 );
    memcpy( data, &uint64_value, 8 );
    output_stream_write( output_stream, buffer, 8 );
    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 17, "got size %I64u.\n", value64 );
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 8, "got pos %I64u.\n", value64 );

    hr = IOutputStream_WriteAsync( output_stream, NULL, &write_op );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    /* Crashes on Windows if the op pointer is null
     * hr = IOutputStream_WriteAsync( output_stream, NULL, NULL ); */

    memset( data, 0xcd, 17 );

    hr = IRandomAccessStream_Seek( in_memory_stream, 0 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    res_buffer = NULL;
    input_stream_read( input_stream, buffer, 0, Completed, S_OK, &res_buffer );
    ok( res_buffer == buffer, "got different buffer.\n" );
    hr = IBuffer_get_Length( res_buffer, &value );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value == 0, "got read %u.\n", value );
    IBuffer_Release( res_buffer );

    res_buffer = (void *)0xdeadbeef;
    input_stream_read( input_stream, buffer, 20, Error, E_INVALIDARG, &res_buffer );
    ok( !res_buffer, "got res_buffer %p.\n", res_buffer );

    res_buffer = NULL;
    input_stream_read( input_stream, buffer, 17, Completed, S_OK, &res_buffer );
    ok( res_buffer == buffer, "got different buffer.\n" );
    hr = IBuffer_get_Length( res_buffer, &value );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value == 17, "got read %u.\n", value );
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 17, "got pos %I64u.\n", value64 );
    data = buffer_get_data( res_buffer );
    memcpy( &value64, data, sizeof(value64 ) );
    ok( value64 == uint64_value, "got value64 %#I64x.\n", value64 );
    ok ( data[16] == byte_value, "got byte value %#x.\n", data[16]);
    IBuffer_Release( res_buffer );

    hr = IRandomAccessStream_Seek( in_memory_stream, 18 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    res_buffer = NULL;
    input_stream_read( input_stream, buffer, 1, Completed, S_OK, &res_buffer );
    ok( res_buffer == buffer, "got different buffer.\n" );
    hr = IBuffer_get_Length( res_buffer, &value );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value == 0, "got read %u.\n", value );
    IBuffer_Release( res_buffer );

    operation = (void *)0xdeadbeef;
    hr = IInputStream_ReadAsync( input_stream, NULL, 1, 0, &operation );
    ok( hr == E_POINTER, "got hr %#lx.\n", hr );
    ok( !operation, "got operation %p.\n", operation );
    /* Crashes on Windows if the op pointer is null
     * hr = IInputStream_ReadAsync( input_stream, NULL, 1, 0, NULL ); */

    value_bool = 0;
    hr = IRandomAccessStream_get_CanRead( in_memory_stream, &value_bool );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value_bool == TRUE, "got bool %#x.\n", value_bool );
    value_bool = 0;
    hr = IRandomAccessStream_get_CanWrite( in_memory_stream, &value_bool );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value_bool == TRUE, "got bool %#x.\n", value_bool );

    /* Test large put size and read. Native truncates put_Size() to 32-bit,
     * but only allows reading from positions less than 1 << 31
     * Both of these seem potentially subject to change, so are untested. */
    hr = IRandomAccessStream_put_Size( in_memory_stream, 0x100000 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 0x100000, "got size %I64u.\n", value64 );
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value64 == 18, "got pos %I64u.\n", value64 );

    hr = IRandomAccessStream_Seek( in_memory_stream, 0xffff8 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    res_buffer = NULL;
    input_stream_read( input_stream, buffer, 8, Completed, S_OK, &res_buffer );
    ok( res_buffer == buffer, "got different buffer.\n" );
    hr = IBuffer_get_Length( res_buffer, &value );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value == 8, "got read %u.\n", value );
    data = buffer_get_data( res_buffer );
    memcpy( &value64, data, sizeof(value64) );
    ok( value64 == 0, "got value64 %#I64x.\n", value64 );
    IBuffer_Release( res_buffer );

    hr = IOutputStream_QueryInterface( output_stream, &IID_IClosable, (void **)&closable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IClosable_Close( closable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IClosable_Release( closable );

    write_op = (void *)0xdeadbeef;
    hr = IOutputStream_WriteAsync( output_stream, buffer, &write_op );
    ok( hr == RO_E_CLOSED, "got hr %#lx.\n", hr );
    ok( !write_op, "got operation %p.\n", write_op );
    operation = (void *)0xdeadbeef;
    hr = IInputStream_ReadAsync( input_stream, buffer, 0, 0, &operation );
    ok( hr == RO_E_CLOSED, "got hr %#lx.\n", hr );
    ok( !operation, "got operation %p.\n", operation );

    hr = IRandomAccessStream_Seek( in_memory_stream, 0 );
    ok( hr == RO_E_CLOSED, "got hr %#lx.\n", hr );
    value64 = uint64_value;
    hr = IRandomAccessStream_get_Size( in_memory_stream, &value64 );
    ok( hr == RO_E_CLOSED, "got hr %#lx.\n", hr );
    ok( value64 == 0, "got size %I64u.\n", value64 );
    hr = IRandomAccessStream_put_Size( in_memory_stream, 1 );
    ok( hr == RO_E_CLOSED, "got hr %#lx.\n", hr );
    value64 = uint64_value;
    hr = IRandomAccessStream_get_Position( in_memory_stream, &value64 );
    ok( hr == RO_E_CLOSED, "got hr %#lx.\n", hr );
    ok( value64 == 0x100000, "got pos %I64u.\n", value64 );
    value_bool = 0;
    hr = IRandomAccessStream_get_CanRead( in_memory_stream, &value_bool );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value_bool == TRUE, "got bool %#x.\n", value_bool );
    value_bool = 0;
    hr = IRandomAccessStream_get_CanWrite( in_memory_stream, &value_bool );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( value_bool == TRUE, "got bool %#x.\n", value_bool );

    IBuffer_Release( buffer );
    IOutputStream_Release( output_stream );
    IInputStream_Release( input_stream );

    ref = IRandomAccessStream_Release( in_memory_stream );
    ok( ref == 0, "got ref %ld.\n", ref );
}

/* ---- Comprehensive UWP Storage Conformance Tests ---- */

static HSTRING make_hstr( const WCHAR *s )
{
    HSTRING h = NULL;
    HRESULT hr = WindowsCreateString( s, wcslen( s ), &h );
    ok( hr == S_OK, "WindowsCreateString failed %#lx\n", hr );
    return h;
}

static void check_hstr( HSTRING h, const WCHAR *expected )
{
    const WCHAR *raw = WindowsGetStringRawBuffer( h, NULL );
    ok( !wcscmp( raw ? raw : L"", expected ), "expected %s, got %s\n",
            wine_dbgstr_w( expected ), wine_dbgstr_w( raw ) );
}

static void delete_tree( const WCHAR *dir )
{
    WCHAR pat[MAX_PATH], child[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE h;

    swprintf( pat, ARRAY_SIZE(pat), L"%s\\*", dir );
    h = FindFirstFileW( pat, &fd );
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcscmp( fd.cFileName, L"." ) || !wcscmp( fd.cFileName, L".." )) continue;
            swprintf( child, ARRAY_SIZE(child), L"%s\\%s", dir, fd.cFileName );
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                delete_tree( child );
            else
            {
                SetFileAttributesW( child, FILE_ATTRIBUTE_NORMAL );
                DeleteFileW( child );
            }
        } while (FindNextFileW( h, &fd ));
        FindClose( h );
    }
    RemoveDirectoryW( dir );
}

static BOOL write_raw_bytes( const WCHAR *path, const void *data, DWORD len )
{
    HANDLE h = CreateFileW( path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    DWORD written = 0;
    BOOL ok_w;

    if (h == INVALID_HANDLE_VALUE) return FALSE;
    ok_w = len ? WriteFile( h, data, len, &written, NULL ) && written == len : TRUE;
    CloseHandle( h );
    return ok_w;
}

static DWORD read_raw_bytes( const WCHAR *path, BYTE *buf, DWORD cap )
{
    HANDLE h = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL );
    DWORD got = 0;

    if (h == INVALID_HANDLE_VALUE) return 0xFFFFFFFF;
    ReadFile( h, buf, cap, &got, NULL );
    CloseHandle( h );
    return got;
}

static HRESULT wait_async_info( void *async )
{
    IAsyncInfo *info = NULL;
    AsyncStatus st = Started;
    HRESULT hr;
    int tries = 0;

    if (FAILED(hr = IUnknown_QueryInterface( (IUnknown *)async, &IID_IAsyncInfo, (void **)&info )))
        return hr;
    while (tries++ < 500)
    {
        hr = IAsyncInfo_get_Status( info, &st );
        if (FAILED(hr) || st != Started) break;
        Sleep( 5 );
    }
    IAsyncInfo_Release( info );
    return (st == Started) ? E_FAIL : S_OK;
}

static IUriRuntimeClass *create_uri( const WCHAR *uri_str )
{
    IActivationFactory *af = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    IUriRuntimeClass *uri = NULL;
    HSTRING hs = make_hstr( uri_str );
    HRESULT hr;

    hr = get_activation_factory( L"Windows.Foundation.Uri", &af );
    ok( hr == S_OK, "Uri factory failed %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = IActivationFactory_QueryInterface( af, &IID_IUriRuntimeClassFactory, (void **)&uf );
        ok( hr == S_OK, "QI IUriRuntimeClassFactory failed %#lx\n", hr );
        IActivationFactory_Release( af );
        if (SUCCEEDED(hr))
        {
            hr = IUriRuntimeClassFactory_CreateUri( uf, hs, &uri );
            ok( hr == S_OK, "CreateUri(%s) failed %#lx\n", wine_dbgstr_w( uri_str ), hr );
            IUriRuntimeClassFactory_Release( uf );
        }
    }
    WindowsDeleteString( hs );
    return uri;
}

static IBuffer *create_buffer_with_bytes( const void *src, UINT32 len )
{
    IActivationFactory *af = NULL;
    IBufferFactory *bf = NULL;
    IBuffer *buf = NULL;
    HRESULT hr;

    if (FAILED(get_activation_factory( L"Windows.Storage.Streams.Buffer", &af ))) return NULL;
    hr = IActivationFactory_QueryInterface( af, &IID_IBufferFactory, (void **)&bf );
    IActivationFactory_Release( af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IBufferFactory_Create( bf, len ? len : 1, &buf );
    IBufferFactory_Release( bf );
    ok( hr == S_OK, "got %#lx\n", hr );
    if (len && buf)
    {
        BYTE *dst = buffer_get_data( buf );
        memcpy( dst, src, len );
        hr = IBuffer_put_Length( buf, len );
        ok( hr == S_OK, "got %#lx\n", hr );
    }
    return buf;
}

static void test_StorageFolder_StorageFile(void)
{
    IActivationFactory *af = NULL;
    IStorageFolderStatics *folder_st = NULL;
    IStorageFolderStatics2 *folder_st2 = NULL;
    IStorageFileStatics *file_st = NULL;
    IStorageFileStatics2 *file_st2 = NULL;
    IAsyncOperation_StorageFolder *op_folder = NULL;
    IAsyncOperation_StorageFile *op_file = NULL;
    IAsyncOperation_IStorageItem *op_item = NULL;
    IAsyncOperation_IVectorView_StorageFile *op_files = NULL;
    IAsyncOperation_IVectorView_StorageFolder *op_folders = NULL;
    IAsyncOperation_IVectorView_IStorageItem *op_items = NULL;
    IAsyncOperation_BasicProperties *op_bp = NULL;
    IAsyncOperation_IRandomAccessStream *op_ras = NULL;
    IAsyncOperation_IRandomAccessStreamWithContentType *op_ct = NULL;
    IAsyncOperation_IInputStream *op_in = NULL;
    IAsyncOperation_StorageStreamTransaction *op_tx = NULL;
    IAsyncAction *action = NULL;
    IStorageFolder *root = NULL, *sub = NULL, *sub2 = NULL, *parent = NULL;
    IStorageFolder2 *root2 = NULL;
    IStorageFile *f1 = NULL, *f2 = NULL, *f3 = NULL, *copied = NULL;
    IStorageFile2 *f1_2 = NULL;
    IStorageItem *item = NULL, *item2 = NULL;
    IStorageItem2 *si2 = NULL;
    IStorageItemProperties *props = NULL;
    IStorageItemContentProperties *cprops = NULL;
    IBasicProperties *bp = NULL;
    IRandomAccessStream *ras = NULL;
    IRandomAccessStreamWithContentType *ras_ct = NULL;
    IContentTypeProvider *ctp = NULL;
    IRandomAccessStreamReference *ras_ref = NULL;
    IInputStreamReference *in_ref = NULL;
    IInputStream *ins = NULL;
    IStorageStreamTransaction *tx = NULL;
    IClosable *cl = NULL;
    IVectorView_StorageFile *vfiles = NULL;
    IVectorView_StorageFolder *vfolders = NULL;
    IVectorView_IStorageItem *vitems = NULL;
    WCHAR tmp[MAX_PATH], root_dir[MAX_PATH], pbuf[MAX_PATH];
    HSTRING hs, hs2;
    HRESULT hr;
    boolean b;
    UINT32 count;
    UINT64 sz;
    FileAttributes attrs;
    DateTime dt;
    BYTE raw[64];
    DWORD got;

    GetTempPathW( ARRAY_SIZE(tmp), tmp );
    swprintf( root_dir, ARRAY_SIZE(root_dir), L"%swine_ws_test_%lu", tmp, GetCurrentProcessId() );
    delete_tree( root_dir );
    ok( CreateDirectoryW( root_dir, NULL ), "CreateDirectoryW failed\n" );

    hr = get_activation_factory( L"Windows.Storage.StorageFolder", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFolderStatics, (void **)&folder_st );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFolderStatics2, (void **)&folder_st2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.StorageFile", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFileStatics, (void **)&file_st );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFileStatics2, (void **)&file_st2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    /* Path validation */
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, NULL, &op_folder );
    ok( hr == E_INVALIDARG, "empty folder path got %#lx\n", hr );
    hs = make_hstr( L"relative\\dir" );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == E_INVALIDARG, "relative folder path got %#lx\n", hr );
    WindowsDeleteString( hs );
    hs = make_hstr( L"C:/forward/slash" );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == E_INVALIDARG, "forward slash path got %#lx\n", hr );
    WindowsDeleteString( hs );

    hs = make_hstr( L"foo.txt" );
    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == E_INVALIDARG, "relative file path got %#lx\n", hr );
    WindowsDeleteString( hs );

    /* Missing folder/file */
    swprintf( pbuf, ARRAY_SIZE(pbuf), L"%s\\does_not_exist", root_dir );
    hs = make_hstr( pbuf );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    wait_async_info( op_folder );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub );
    ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) || hr == HRESULT_FROM_WIN32( ERROR_PATH_NOT_FOUND ), "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );

    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    wait_async_info( op_file );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f1 );
    ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    WindowsDeleteString( hs );

    /* Open valid root folder (and ForUser) */
    hs = make_hstr( root_dir );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    wait_async_info( op_folder );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &root );
    ok( hr == S_OK && root != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );

    /* Passing directory to GetFileFromPathAsync must fail */
    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    wait_async_info( op_file );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f1 );
    ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), "dir as file got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );

    hr = IStorageFolderStatics2_GetFolderFromPathForUserAsync( folder_st2, NULL, hs, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    wait_async_info( op_folder );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub );
    ok( hr == S_OK && sub != NULL, "got %#lx\n", hr );
    IStorageFolder_Release( sub );
    IAsyncOperation_StorageFolder_Release( op_folder );
    WindowsDeleteString( hs );

    /* Empty folder enumeration */
    hr = IStorageFolder_GetItemsAsyncOverloadDefaultStartAndCount( root, &op_items );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVectorView_IStorageItem_GetResults( op_items, &vitems );
    ok( hr == S_OK && vitems != NULL, "got %#lx\n", hr );
    hr = IVectorView_IStorageItem_get_Size( vitems, &count );
    ok( hr == S_OK && count == 0, "empty size got %u\n", count );
    hr = IVectorView_IStorageItem_GetAt( vitems, 0, &item );
    ok( hr == E_BOUNDS, "empty GetAt(0) got %#lx\n", hr );
    IVectorView_IStorageItem_Release( vitems );
    IAsyncOperation_IVectorView_IStorageItem_Release( op_items );

    /* CreateFileAsync: all 4 CreationCollisionOptions */
    hs = make_hstr( L"test.txt" );
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_FailIfExists, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f1 );
    ok( hr == S_OK && f1 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );

    /* FailIfExists collision -> 0x800700B7 */
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_FailIfExists, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f2 );
    ok( hr == HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS ), "FailIfExists got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );

    /* Write content so we can test OpenIfExists vs ReplaceExisting */
    swprintf( pbuf, ARRAY_SIZE(pbuf), L"%s\\test.txt", root_dir );
    ok( write_raw_bytes( pbuf, "hello", 5 ), "write failed\n" );

    /* File passed to GetFolderFromPathAsync -> error */
    hs2 = make_hstr( pbuf );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs2, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub );
    ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), "file as folder got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );
    WindowsDeleteString( hs2 );

    /* OpenIfExists preserves content */
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_OpenIfExists, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f2 );
    ok( hr == S_OK && f2 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    got = read_raw_bytes( pbuf, raw, sizeof(raw) );
    ok( got == 5 && !memcmp( raw, "hello", 5 ), "OpenIfExists altered content: got %lu\n", got );
    IStorageFile_Release( f2 );

    /* ReplaceExisting truncates */
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_ReplaceExisting, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f2 );
    ok( hr == S_OK && f2 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    got = read_raw_bytes( pbuf, raw, sizeof(raw) );
    ok( got == 0, "ReplaceExisting didn't truncate: got %lu\n", got );
    IStorageFile_Release( f2 );

    /* GenerateUniqueName -> "test (2).txt", "test (3).txt" */
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_GenerateUniqueName, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f2 );
    ok( hr == S_OK && f2 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    hr = IStorageFile_QueryInterface( f2, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_get_Name( item, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"test (2).txt" );
    WindowsDeleteString( hs2 );
    IStorageItem_Release( item );

    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_GenerateUniqueName, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f3 );
    ok( hr == S_OK && f3 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    hr = IStorageFile_QueryInterface( f3, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_get_Name( item, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"test (3).txt" );
    WindowsDeleteString( hs2 );
    IStorageItem_Release( item );
    IStorageFile_Release( f3 );
    IStorageFile_Release( f2 );
    WindowsDeleteString( hs );

    /* CreateFolderAsync: all 4 collision options + nested + traversal rejection */
    hs = make_hstr( L"..\\escape" );
    hr = IStorageFolder_CreateFolderAsync( root, hs, CreationCollisionOption_FailIfExists, &op_folder );
    ok( hr == E_INVALIDARG, "..\\escape got %#lx\n", hr );
    WindowsDeleteString( hs );

    hs = make_hstr( L"a\\b\\c" );
    hr = IStorageFolder_CreateFolderAsync( root, hs, CreationCollisionOption_FailIfExists, &op_folder );
    ok( hr == S_OK, "nested CreateFolder got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub );
    ok( hr == S_OK && sub != NULL, "got %#lx\n", hr );
    IStorageFolder_Release( sub );
    IAsyncOperation_StorageFolder_Release( op_folder );
    WindowsDeleteString( hs );

    hs = make_hstr( L"dir.v1" );
    hr = IStorageFolder_CreateFolderAsync( root, hs, CreationCollisionOption_FailIfExists, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub );
    ok( hr == S_OK && sub != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );

    hr = IStorageFolder_CreateFolderAsync( root, hs, CreationCollisionOption_FailIfExists, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub2 );
    ok( hr == HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS ), "folder FailIfExists got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );

    hr = IStorageFolder_CreateFolderAsync( root, hs, CreationCollisionOption_GenerateUniqueName, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub2 );
    ok( hr == S_OK && sub2 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );
    hr = IStorageFolder_QueryInterface( sub2, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_get_Name( item, &hs2 );
    check_hstr( hs2, L"dir.v1 (2)" );
    WindowsDeleteString( hs2 );
    IStorageItem_Release( item );
    IStorageFolder_Release( sub2 );
    IStorageFolder_Release( sub );
    WindowsDeleteString( hs );

    /* GetItemAsync vs TryGetItemAsync */
    hr = IStorageFolder_QueryInterface( root, &IID_IStorageFolder2, (void **)&root2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    hs = make_hstr( L"missing_item.txt" );
    hr = IStorageFolder_GetItemAsync( root, hs, &op_item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IStorageItem_GetResults( op_item, &item );
    ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ) && !item, "GetItemAsync missing got %#lx\n", hr );
    IAsyncOperation_IStorageItem_Release( op_item );

    item = (void *)0xdeadbeef;
    hr = IStorageFolder2_TryGetItemAsync( root2, hs, &op_item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IStorageItem_GetResults( op_item, &item );
    ok( hr == S_OK && item == NULL, "TryGetItemAsync missing got hr %#lx item %p\n", hr, item );
    IAsyncOperation_IStorageItem_Release( op_item );
    WindowsDeleteString( hs );

    hs = make_hstr( L"test.txt" );
    hr = IStorageFolder2_TryGetItemAsync( root2, hs, &op_item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IStorageItem_GetResults( op_item, &item );
    ok( hr == S_OK && item != NULL, "TryGetItemAsync existing got %#lx\n", hr );
    hr = IStorageItem_IsOfType( item, StorageItemTypes_File, &b );
    ok( hr == S_OK && b == TRUE, "got %#lx b=%d\n", hr, b );
    IStorageItem_Release( item );
    IAsyncOperation_IStorageItem_Release( op_item );
    WindowsDeleteString( hs );
    IStorageFolder2_Release( root2 );

    /* Populated GetFilesAsync, GetFoldersAsync, GetItemsAsync */
    hr = IStorageFolder_GetFilesAsyncOverloadDefaultOptionsStartAndCount( root, &op_files );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVectorView_StorageFile_GetResults( op_files, &vfiles );
    ok( hr == S_OK && vfiles != NULL, "got %#lx\n", hr );
    hr = IVectorView_StorageFile_get_Size( vfiles, &count );
    ok( hr == S_OK && count == 3, "files count got %u\n", count );
    IVectorView_StorageFile_Release( vfiles );
    IAsyncOperation_IVectorView_StorageFile_Release( op_files );

    hr = IStorageFolder_GetFoldersAsyncOverloadDefaultOptionsStartAndCount( root, &op_folders );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVectorView_StorageFolder_GetResults( op_folders, &vfolders );
    ok( hr == S_OK && vfolders != NULL, "got %#lx\n", hr );
    hr = IVectorView_StorageFolder_get_Size( vfolders, &count );
    ok( hr == S_OK && count == 3, "folders count got %u\n", count );
    IVectorView_StorageFolder_Release( vfolders );
    IAsyncOperation_IVectorView_StorageFolder_Release( op_folders );

    hr = IStorageFolder_GetItemsAsyncOverloadDefaultStartAndCount( root, &op_items );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVectorView_IStorageItem_GetResults( op_items, &vitems );
    ok( hr == S_OK && vitems != NULL, "got %#lx\n", hr );
    hr = IVectorView_IStorageItem_get_Size( vitems, &count );
    ok( hr == S_OK && count == 6, "items count got %u\n", count );
    /* Folders come before files */
    hr = IVectorView_IStorageItem_GetAt( vitems, 0, &item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_IsOfType( item, StorageItemTypes_Folder, &b );
    ok( hr == S_OK && b == TRUE, "first item should be folder\n" );
    IStorageItem_Release( item );
    IVectorView_IStorageItem_Release( vitems );
    IAsyncOperation_IVectorView_IStorageItem_Release( op_items );

    /* Properties, FileType, ContentType, DisplayName, BasicProperties, GetParentAsync, IsEqual */
    hs = make_hstr( L"Photo.PNG" );
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_ReplaceExisting, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f2 );
    ok( hr == S_OK && f2 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    WindowsDeleteString( hs );

    swprintf( pbuf, ARRAY_SIZE(pbuf), L"%s\\Photo.PNG", root_dir );
    ok( write_raw_bytes( pbuf, "0123456789", 10 ), "write failed\n" );

    hr = IStorageFile_get_FileType( f2, &hs );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs, L".png" );
    WindowsDeleteString( hs );

    hr = IStorageFile_get_ContentType( f2, &hs );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs, L"image/png" );
    WindowsDeleteString( hs );

    hr = IStorageFile_QueryInterface( f2, &IID_IStorageItemProperties, (void **)&props );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItemProperties_get_DisplayName( props, &hs );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs, L"Photo" );
    WindowsDeleteString( hs );
    hr = IStorageItemProperties_get_DisplayType( props, &hs );
    ok( hr == S_OK && hs != NULL, "got %#lx\n", hr );
    WindowsDeleteString( hs );
    hr = IStorageItemProperties_get_FolderRelativeId( props, &hs );
    ok( hr == S_OK && hs != NULL, "got %#lx\n", hr );
    WindowsDeleteString( hs );
    hr = IStorageItemProperties_get_Properties( props, &cprops );
    ok( hr == S_OK && cprops != NULL, "got %#lx\n", hr );
    IStorageItemContentProperties_Release( cprops );
    IStorageItemProperties_Release( props );

    /* Dotfile DisplayName: ".gitignore" -> ".gitignore" */
    hs = make_hstr( L".gitignore" );
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_ReplaceExisting, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &f3 );
    ok( hr == S_OK && f3 != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    WindowsDeleteString( hs );
    hr = IStorageFile_QueryInterface( f3, &IID_IStorageItemProperties, (void **)&props );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItemProperties_get_DisplayName( props, &hs );
    check_hstr( hs, L".gitignore" );
    WindowsDeleteString( hs );
    IStorageItemProperties_Release( props );
    IStorageFile_Release( f3 );

    /* BasicProperties, Attributes, DateCreated, GetParentAsync, IsEqual */
    hr = IStorageFile_QueryInterface( f2, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_get_Attributes( item, &attrs );
    ok( hr == S_OK && !(attrs & FileAttributes_Directory), "attrs got %#x\n", attrs );
    hr = IStorageItem_get_DateCreated( item, &dt );
    ok( hr == S_OK && dt.UniversalTime != 0, "DateCreated got %I64d\n", dt.UniversalTime );
    hr = IStorageItem_GetBasicPropertiesAsync( item, &op_bp );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_BasicProperties_GetResults( op_bp, &bp );
    ok( hr == S_OK && bp != NULL, "got %#lx\n", hr );
    hr = IBasicProperties_get_Size( bp, &sz );
    ok( hr == S_OK && sz == 10, "BasicProperties.Size got %I64u\n", sz );
    hr = IBasicProperties_get_DateModified( bp, &dt );
    ok( hr == S_OK && dt.UniversalTime != 0, "DateModified got %I64d\n", dt.UniversalTime );
    IBasicProperties_Release( bp );
    IAsyncOperation_BasicProperties_Release( op_bp );

    hr = IStorageFile_QueryInterface( f2, &IID_IStorageItem2, (void **)&si2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem2_GetParentAsync( si2, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    IStorageItem2_Release( si2 );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &parent );
    ok( hr == S_OK && parent != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );
    hr = IStorageFolder_QueryInterface( parent, &IID_IStorageItem, (void **)&item2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    IStorageFolder_Release( parent );
    {
        IStorageItem2 *root_si2 = NULL;
        hr = IStorageFolder_QueryInterface( root, &IID_IStorageItem2, (void **)&root_si2 );
        ok( hr == S_OK, "got %#lx\n", hr );
        b = FALSE;
        hr = IStorageItem2_IsEqual( root_si2, item2, &b );
        ok( hr == S_OK && b == TRUE, "IsEqual parent got %#lx b=%d\n", hr, b );
        b = TRUE;
        hr = IStorageItem2_IsEqual( root_si2, NULL, &b );
        ok( hr == S_OK && b == FALSE, "IsEqual(NULL) got %#lx b=%d\n", hr, b );
        IStorageItem2_Release( root_si2 );
    }
    IStorageItem_Release( item2 );

    /* OpenReadAsync (with ContentType) & OpenSequentialReadAsync & OpenWithOptionsAsync */
    hr = IStorageFile_QueryInterface( f2, &IID_IRandomAccessStreamReference, (void **)&ras_ref );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IRandomAccessStreamReference_OpenReadAsync( ras_ref, &op_ct );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStreamWithContentType_GetResults( op_ct, &ras_ct );
    ok( hr == S_OK && ras_ct != NULL, "got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStreamWithContentType_Release( op_ct );
    hr = IRandomAccessStreamWithContentType_QueryInterface( ras_ct, &IID_IContentTypeProvider, (void **)&ctp );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IContentTypeProvider_get_ContentType( ctp, &hs );
    check_hstr( hs, L"image/png" );
    WindowsDeleteString( hs );
    IContentTypeProvider_Release( ctp );
    hr = IRandomAccessStreamWithContentType_QueryInterface( ras_ct, &IID_IClosable, (void **)&cl );
    ok( hr == S_OK, "got %#lx\n", hr );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStreamWithContentType_Release( ras_ct );
    IRandomAccessStreamReference_Release( ras_ref );

    hr = IStorageFile_QueryInterface( f2, &IID_IInputStreamReference, (void **)&in_ref );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IInputStreamReference_OpenSequentialReadAsync( in_ref, &op_in );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IInputStream_GetResults( op_in, &ins );
    ok( hr == S_OK && ins != NULL, "got %#lx\n", hr );
    hr = IInputStream_QueryInterface( ins, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IInputStream_Release( ins );
    IAsyncOperation_IInputStream_Release( op_in );
    IInputStreamReference_Release( in_ref );

    hr = IStorageFile_QueryInterface( f2, &IID_IStorageFile2, (void **)&f1_2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageFile2_OpenWithOptionsAsync( f1_2, FileAccessMode_Read, StorageOpenOptions_AllowReadersAndWriters, &op_ras );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStream_GetResults( op_ras, &ras );
    ok( hr == S_OK && ras != NULL, "got %#lx\n", hr );
    hr = IRandomAccessStream_QueryInterface( ras, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStream_Release( ras );
    IAsyncOperation_IRandomAccessStream_Release( op_ras );
    IStorageFile2_Release( f1_2 );

    /* OpenTransactedWriteAsync: uncommitted close vs commit */
    hr = IStorageFile_OpenTransactedWriteAsync( f2, &op_tx );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageStreamTransaction_GetResults( op_tx, &tx );
    ok( hr == S_OK && tx != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageStreamTransaction_Release( op_tx );
    hr = IStorageStreamTransaction_get_Stream( tx, &ras );
    ok( hr == S_OK && ras != NULL, "got %#lx\n", hr );
    hr = IRandomAccessStream_put_Size( ras, 2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    IRandomAccessStream_Release( ras );
    /* Close without CommitAsync -> original 10 bytes preserved */
    hr = IStorageStreamTransaction_QueryInterface( tx, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IStorageStreamTransaction_Release( tx );
    got = read_raw_bytes( pbuf, raw, sizeof(raw) );
    ok( got == 10, "uncommitted tx modified file: got %lu\n", got );

    /* Now commit a transacted write */
    hr = IStorageFile_OpenTransactedWriteAsync( f2, &op_tx );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageStreamTransaction_GetResults( op_tx, &tx );
    ok( hr == S_OK && tx != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageStreamTransaction_Release( op_tx );
    hr = IStorageStreamTransaction_get_Stream( tx, &ras );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IRandomAccessStream_put_Size( ras, 4 );
    ok( hr == S_OK, "got %#lx\n", hr );
    IRandomAccessStream_Release( ras );
    hr = IStorageStreamTransaction_CommitAsync( tx, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncAction_GetResults( action );
    ok( hr == S_OK, "CommitAsync got %#lx\n", hr );
    IAsyncAction_Release( action );
    IStorageStreamTransaction_Release( tx );
    got = read_raw_bytes( pbuf, raw, sizeof(raw) );
    ok( got == 4, "committed tx size got %lu\n", got );

    /* RenameAsync, CopyAsync, MoveAsync, DeleteAsync */
    hs = make_hstr( L"Renamed.PNG" );
    hr = IStorageItem_RenameAsyncOverloadDefaultOptions( item, hs, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncAction_GetResults( action );
    ok( hr == S_OK, "RenameAsync got %#lx\n", hr );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );
    hr = IStorageItem_get_Name( item, &hs );
    check_hstr( hs, L"Renamed.PNG" );
    WindowsDeleteString( hs );

    /* CopyAsync into subfolder */
    hs = make_hstr( L"dir.v1" );
    hr = IStorageFolder_GetFolderAsync( root, hs, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &sub );
    ok( hr == S_OK && sub != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );
    WindowsDeleteString( hs );

    hs = make_hstr( L"Copied.PNG" );
    hr = IStorageFile_CopyOverload( f2, sub, hs, NameCollisionOption_FailIfExists, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &copied );
    ok( hr == S_OK && copied != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    IStorageFile_Release( copied );

    /* MoveAsync into subfolder with ReplaceExisting */
    hr = IStorageFile_MoveOverload( f2, sub, hs, NameCollisionOption_ReplaceExisting, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncAction_GetResults( action );
    ok( hr == S_OK, "MoveAsync got %#lx\n", hr );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );
    hr = IStorageItem_get_Name( item, &hs );
    check_hstr( hs, L"Copied.PNG" );
    WindowsDeleteString( hs );

    /* DeleteAsync file + second DeleteAsync -> 0x80070002 */
    hr = IStorageItem_DeleteAsyncOverloadDefaultOptions( item, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncAction_GetResults( action );
    ok( hr == S_OK, "DeleteAsync got %#lx\n", hr );
    IAsyncAction_Release( action );

    hr = IStorageItem_DeleteAsyncOverloadDefaultOptions( item, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncAction_GetResults( action );
    ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), "double DeleteAsync got %#lx\n", hr );
    IAsyncAction_Release( action );

    IStorageFolder_Release( sub );
    IStorageItem_Release( item );
    IStorageFile_Release( f2 );
    IStorageFile_Release( f1 );

    /* Delete root folder recursively via IStorageItem::DeleteAsync */
    hr = IStorageFolder_QueryInterface( root, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_DeleteAsyncOverloadDefaultOptions( item, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncAction_GetResults( action );
    ok( hr == S_OK, "recursive folder DeleteAsync got %#lx\n", hr );
    IAsyncAction_Release( action );
    IStorageItem_Release( item );
    ok( GetFileAttributesW( root_dir ) == INVALID_FILE_ATTRIBUTES, "root_dir still exists\n" );

    IStorageFolder_Release( root );
    IStorageFileStatics2_Release( file_st2 );
    IStorageFileStatics_Release( file_st );
    IStorageFolderStatics2_Release( folder_st2 );
    IStorageFolderStatics_Release( folder_st );
}

static void test_FileIO_PathIO(void)
{
    IActivationFactory *af = NULL;
    IFileIOStatics *fio = NULL;
    IPathIOStatics *pio = NULL;
    IStorageFolderStatics *folder_st = NULL;
    IAsyncOperation_StorageFolder *op_folder = NULL;
    IAsyncOperation_StorageFile *op_file = NULL;
    IAsyncOperation_HSTRING *op_str = NULL;
    IAsyncOperation_IVector_HSTRING *op_lines = NULL;
    IAsyncOperation_IBuffer *op_buf = NULL;
    IAsyncAction *action = NULL;
    IStorageFolder *root = NULL;
    IStorageFile *file = NULL;
    IVector_HSTRING *lines = NULL;
    IIterable_HSTRING *iter_lines = NULL;
    IBuffer *buf = NULL, *rbuf = NULL;
    WCHAR tmp[MAX_PATH], root_dir[MAX_PATH], fpath[MAX_PATH];
    HSTRING hs, hs2;
    HRESULT hr;
    UINT32 sz, len;
    BYTE raw[128];
    DWORD got;

    GetTempPathW( ARRAY_SIZE(tmp), tmp );
    swprintf( root_dir, ARRAY_SIZE(root_dir), L"%swine_fio_test_%lu", tmp, GetCurrentProcessId() );
    delete_tree( root_dir );
    ok( CreateDirectoryW( root_dir, NULL ), "CreateDirectoryW failed\n" );

    hr = get_activation_factory( L"Windows.Storage.FileIO", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IFileIOStatics, (void **)&fio );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.PathIO", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IPathIOStatics, (void **)&pio );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.StorageFolder", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFolderStatics, (void **)&folder_st );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    /* FileIO NULL validation -> E_POINTER */
    hr = IFileIOStatics_ReadTextAsync( fio, NULL, &op_str );
    ok( hr == E_POINTER, "FileIO::ReadTextAsync(NULL) got %#lx\n", hr );
    hr = IFileIOStatics_WriteTextAsync( fio, NULL, NULL, &action );
    ok( hr == E_POINTER, "FileIO::WriteTextAsync(NULL) got %#lx\n", hr );
    hr = IFileIOStatics_ReadBufferAsync( fio, NULL, &op_buf );
    ok( hr == E_POINTER, "FileIO::ReadBufferAsync(NULL) got %#lx\n", hr );

    /* Create test file */
    hs = make_hstr( root_dir );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &root );
    ok( hr == S_OK, "got %#lx\n", hr );
    IAsyncOperation_StorageFolder_Release( op_folder );
    WindowsDeleteString( hs );

    hs = make_hstr( L"io.txt" );
    hr = IStorageFolder_CreateFileAsync( root, hs, CreationCollisionOption_ReplaceExisting, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
    ok( hr == S_OK, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    WindowsDeleteString( hs );

    swprintf( fpath, ARRAY_SIZE(fpath), L"%s\\io.txt", root_dir );

    hr = IFileIOStatics_WriteBufferAsync( fio, file, NULL, &action );
    ok( hr == E_POINTER, "FileIO::WriteBufferAsync(NULL) got %#lx\n", hr );
    hr = IFileIOStatics_WriteLinesAsync( fio, file, NULL, &action );
    ok( hr == E_POINTER, "FileIO::WriteLinesAsync(NULL) got %#lx\n", hr );

    /* WriteTextAsync / ReadTextAsync / AppendTextAsync */
    hs = make_hstr( L"Hello UWP" );
    hr = IFileIOStatics_WriteTextAsync( fio, file, hs, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    ok( IAsyncAction_GetResults( action ) == S_OK, "WriteText failed\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );

    hs = make_hstr( L" World!" );
    hr = IFileIOStatics_AppendTextAsync( fio, file, hs, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    ok( IAsyncAction_GetResults( action ) == S_OK, "AppendText failed\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );

    hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"Hello UWP World!" );
    WindowsDeleteString( hs2 );
    IAsyncOperation_HSTRING_Release( op_str );

    /* BOM detection: UTF-8 BOM */
    {
        static const BYTE utf8_bom[] = { 0xEF, 0xBB, 0xBF, 'B', 'O', 'M', '8' };
        ok( write_raw_bytes( fpath, utf8_bom, sizeof(utf8_bom) ), "write failed\n" );
        hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
        ok( hr == S_OK, "got %#lx\n", hr );
        hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
        ok( hr == S_OK, "got %#lx\n", hr );
        check_hstr( hs2, L"BOM8" );
        WindowsDeleteString( hs2 );
        IAsyncOperation_HSTRING_Release( op_str );
    }

    /* UTF-16LE BOM write + auto-detect read + auto-detect append */
    hs = make_hstr( L"LE\x00E9" );
    hr = IFileIOStatics_WriteTextWithEncodingAsync( fio, file, hs, UnicodeEncoding_Utf16LE, &action );
    ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "WriteUtf16LE failed\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );
    got = read_raw_bytes( fpath, raw, sizeof(raw) );
    ok( got == 8 && raw[0] == 0xFF && raw[1] == 0xFE, "UTF-16LE BOM missing: got %lu\n", got );

    hs = make_hstr( L"+" );
    hr = IFileIOStatics_AppendTextAsync( fio, file, hs, &action );
    ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "Append Utf16LE failed\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );

    hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"LE\x00E9+" );
    WindowsDeleteString( hs2 );
    IAsyncOperation_HSTRING_Release( op_str );

    /* UTF-16BE BOM write + auto-detect read */
    hs = make_hstr( L"BE\x00E9" );
    hr = IFileIOStatics_WriteTextWithEncodingAsync( fio, file, hs, UnicodeEncoding_Utf16BE, &action );
    ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "WriteUtf16BE failed\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );
    got = read_raw_bytes( fpath, raw, sizeof(raw) );
    ok( got == 8 && raw[0] == 0xFE && raw[1] == 0xFF, "UTF-16BE BOM missing: got %lu\n", got );

    hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"BE\x00E9" );
    WindowsDeleteString( hs2 );
    IAsyncOperation_HSTRING_Release( op_str );

    /* Invalid UTF-8 -> 0x80070459 */
    {
        static const BYTE bad_utf8[] = { 0x80, 0xC0, 0xFF };
        ok( write_raw_bytes( fpath, bad_utf8, sizeof(bad_utf8) ), "write failed\n" );
        hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
        ok( hr == S_OK, "got %#lx\n", hr );
        hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
        ok( hr == HRESULT_FROM_WIN32( ERROR_NO_UNICODE_TRANSLATION ), "invalid UTF-8 got %#lx\n", hr );
        IAsyncOperation_HSTRING_Release( op_str );
    }

    /* ReadLinesAsync: \r\n, \n, \r, no trailing phantom line */
    ok( write_raw_bytes( fpath, "a\r\nb\nc\rd\r\n", 10 ), "write failed\n" );
    hr = IFileIOStatics_ReadLinesAsync( fio, file, &op_lines );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVector_HSTRING_GetResults( op_lines, &lines );
    ok( hr == S_OK && lines != NULL, "got %#lx\n", hr );
    IAsyncOperation_IVector_HSTRING_Release( op_lines );
    hr = IVector_HSTRING_get_Size( lines, &sz );
    ok( hr == S_OK && sz == 4, "lines size got %u\n", sz );
    hr = IVector_HSTRING_GetAt( lines, 0, &hs2 ); check_hstr( hs2, L"a" ); WindowsDeleteString( hs2 );
    hr = IVector_HSTRING_GetAt( lines, 1, &hs2 ); check_hstr( hs2, L"b" ); WindowsDeleteString( hs2 );
    hr = IVector_HSTRING_GetAt( lines, 2, &hs2 ); check_hstr( hs2, L"c" ); WindowsDeleteString( hs2 );
    hr = IVector_HSTRING_GetAt( lines, 3, &hs2 ); check_hstr( hs2, L"d" ); WindowsDeleteString( hs2 );

    /* WriteLinesAsync & AppendLinesAsync */
    hr = IVector_HSTRING_QueryInterface( lines, &IID_IIterable_HSTRING, (void **)&iter_lines );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IFileIOStatics_WriteLinesAsync( fio, file, iter_lines, &action );
    ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "WriteLines failed\n" );
    IAsyncAction_Release( action );
    hr = IFileIOStatics_AppendLinesAsync( fio, file, iter_lines, &action );
    ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "AppendLines failed\n" );
    IAsyncAction_Release( action );
    IIterable_HSTRING_Release( iter_lines );
    IVector_HSTRING_Release( lines );

    hr = IFileIOStatics_ReadLinesAsync( fio, file, &op_lines );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVector_HSTRING_GetResults( op_lines, &lines );
    ok( hr == S_OK && lines != NULL, "got %#lx\n", hr );
    IAsyncOperation_IVector_HSTRING_Release( op_lines );
    hr = IVector_HSTRING_get_Size( lines, &sz );
    ok( hr == S_OK && sz == 8, "appended lines size got %u\n", sz );
    IVector_HSTRING_Release( lines );

    /* Single "\r\n" -> [""] */
    ok( write_raw_bytes( fpath, "\r\n", 2 ), "write failed\n" );
    hr = IFileIOStatics_ReadLinesAsync( fio, file, &op_lines );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IVector_HSTRING_GetResults( op_lines, &lines );
    ok( hr == S_OK, "got %#lx\n", hr );
    IAsyncOperation_IVector_HSTRING_Release( op_lines );
    hr = IVector_HSTRING_get_Size( lines, &sz );
    ok( hr == S_OK && sz == 1, "single CRLF size got %u\n", sz );
    hr = IVector_HSTRING_GetAt( lines, 0, &hs2 );
    check_hstr( hs2, L"" );
    WindowsDeleteString( hs2 );
    IVector_HSTRING_Release( lines );

    /* WriteBufferAsync / ReadBufferAsync / WriteBytesAsync */
    {
        BYTE sample[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        buf = create_buffer_with_bytes( sample, sizeof(sample) );
        hr = IFileIOStatics_WriteBufferAsync( fio, file, buf, &action );
        ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "WriteBuffer failed\n" );
        IAsyncAction_Release( action );
        IBuffer_Release( buf );

        hr = IFileIOStatics_ReadBufferAsync( fio, file, &op_buf );
        ok( hr == S_OK, "got %#lx\n", hr );
        hr = IAsyncOperation_IBuffer_GetResults( op_buf, &rbuf );
        ok( hr == S_OK && rbuf != NULL, "got %#lx\n", hr );
        IAsyncOperation_IBuffer_Release( op_buf );
        hr = IBuffer_get_Length( rbuf, &len );
        ok( hr == S_OK && len == 6 && !memcmp( buffer_get_data( rbuf ), sample, 6 ), "ReadBuffer mismatch\n" );
        IBuffer_Release( rbuf );

        sample[0] = 0xAA;
        hr = IFileIOStatics_WriteBytesAsync( fio, file, sizeof(sample), sample, &action );
        ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "WriteBytes failed\n" );
        IAsyncAction_Release( action );
        got = read_raw_bytes( fpath, raw, sizeof(raw) );
        ok( got == 6 && raw[0] == 0xAA, "WriteBytes mismatch\n" );
    }

    /* PathIO Win32 & invalid URI tests */
    hs = make_hstr( L"http://example.com/a.txt" );
    hr = IPathIOStatics_ReadTextAsync( pio, hs, &op_str );
    ok( hr == E_INVALIDARG, "PathIO(http) got %#lx\n", hr );
    WindowsDeleteString( hs );

    hs = make_hstr( L"file:///C:/a.txt" );
    hr = IPathIOStatics_ReadTextAsync( pio, hs, &op_str );
    ok( hr == E_INVALIDARG, "PathIO(file) got %#lx\n", hr );
    WindowsDeleteString( hs );

    hs = make_hstr( L"relative.txt" );
    hr = IPathIOStatics_ReadTextAsync( pio, hs, &op_str );
    ok( hr == E_INVALIDARG, "PathIO(relative) got %#lx\n", hr );
    WindowsDeleteString( hs );

    /* PathIO missing file -> 0x80070002 (even on WriteTextAsync!) */
    {
        WCHAR missing[MAX_PATH];
        swprintf( missing, ARRAY_SIZE(missing), L"%s\\missing.txt", root_dir );
        hs = make_hstr( missing );
        hs2 = make_hstr( L"abc" );
        hr = IPathIOStatics_WriteTextAsync( pio, hs, hs2, &action );
        ok( hr == S_OK, "got %#lx\n", hr );
        hr = IAsyncAction_GetResults( action );
        ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), "PathIO write missing got %#lx\n", hr );
        IAsyncAction_Release( action );
        WindowsDeleteString( hs2 );
        WindowsDeleteString( hs );
    }

    /* PathIO round-trip on existing Win32 file */
    hs = make_hstr( fpath );
    hs2 = make_hstr( L"PathIO Works" );
    hr = IPathIOStatics_WriteTextAsync( pio, hs, hs2, &action );
    ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "PathIO write failed\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs2 );

    hr = IPathIOStatics_ReadTextAsync( pio, hs, &op_str );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"PathIO Works" );
    WindowsDeleteString( hs2 );
    IAsyncOperation_HSTRING_Release( op_str );
    WindowsDeleteString( hs );

    IStorageFile_Release( file );
    IStorageFolder_Release( root );
    IStorageFolderStatics_Release( folder_st );
    IPathIOStatics_Release( pio );
    IFileIOStatics_Release( fio );
    delete_tree( root_dir );
}

static void test_KnownFolders_DataPaths(void)
{
    IActivationFactory *af = NULL;
    IKnownFoldersStatics *kf1 = NULL;
    IKnownFoldersStatics4 *kf4 = NULL;
    IAppDataPathsStatics *adp_st = NULL;
    IAppDataPaths *adp = NULL;
    IUserDataPathsStatics *udp_st = NULL;
    IUserDataPaths *udp = NULL;
    ISystemDataPathsStatics *sdp_st = NULL;
    ISystemDataPaths *sdp = NULL;
    IStorageFolder *folder = NULL;
    IStorageItem *item = NULL;
    IAsyncOperation_StorageFolder *op_folder = NULL;
    IAsyncOperation_KnownFoldersAccessStatus *op_acc = NULL;
    KnownFoldersAccessStatus acc = KnownFoldersAccessStatus_DeniedBySystem;
    PWSTR kf_docs = NULL;
    HSTRING hs = NULL;
    HRESULT hr;

    /* KnownFolders */
    hr = get_activation_factory( L"Windows.Storage.KnownFolders", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IKnownFoldersStatics, (void **)&kf1 );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IKnownFoldersStatics4, (void **)&kf4 );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = SHGetKnownFolderPath( &FOLDERID_Documents, KF_FLAG_CREATE, NULL, &kf_docs );
    ok( hr == S_OK && kf_docs != NULL, "SHGetKnownFolderPath failed %#lx\n", hr );

    hr = IKnownFoldersStatics_get_DocumentsLibrary( kf1, &folder );
    ok( hr == S_OK && folder != NULL, "DocumentsLibrary got %#lx\n", hr );
    hr = IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IStorageItem_get_Path( item, &hs );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs, kf_docs );
    WindowsDeleteString( hs );
    IStorageItem_Release( item );
    IStorageFolder_Release( folder );

    hr = IKnownFoldersStatics_get_PicturesLibrary( kf1, &folder );
    ok( hr == S_OK && folder != NULL, "PicturesLibrary got %#lx\n", hr );
    IStorageFolder_Release( folder );
    hr = IKnownFoldersStatics_get_MusicLibrary( kf1, &folder );
    ok( hr == S_OK && folder != NULL, "MusicLibrary got %#lx\n", hr );
    IStorageFolder_Release( folder );
    hr = IKnownFoldersStatics_get_VideosLibrary( kf1, &folder );
    ok( hr == S_OK && folder != NULL, "VideosLibrary got %#lx\n", hr );
    IStorageFolder_Release( folder );
    hr = IKnownFoldersStatics_get_HomeGroup( kf1, &folder );
    ok( hr == S_OK && folder != NULL, "HomeGroup got %#lx\n", hr );
    IStorageFolder_Release( folder );

    hr = IKnownFoldersStatics4_GetFolderAsync( kf4, KnownFolderId_DocumentsLibrary, &op_folder );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &folder );
    ok( hr == S_OK && folder != NULL, "got %#lx\n", hr );
    hr = IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item );
    hr = IStorageItem_get_Path( item, &hs );
    check_hstr( hs, kf_docs );
    WindowsDeleteString( hs );
    IStorageItem_Release( item );
    IStorageFolder_Release( folder );
    IAsyncOperation_StorageFolder_Release( op_folder );
    CoTaskMemFree( kf_docs );

    hr = IKnownFoldersStatics4_GetFolderAsync( kf4, (KnownFolderId)999, &op_folder );
    ok( hr == E_INVALIDARG, "invalid KnownFolderId got %#lx\n", hr );

    hr = IKnownFoldersStatics4_RequestAccessAsync( kf4, KnownFolderId_PicturesLibrary, &op_acc );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_KnownFoldersAccessStatus_GetResults( op_acc, &acc );
    ok( hr == S_OK && acc == KnownFoldersAccessStatus_Allowed, "RequestAccess got %#lx acc=%u\n", hr, acc );
    IAsyncOperation_KnownFoldersAccessStatus_Release( op_acc );

    IKnownFoldersStatics4_Release( kf4 );
    IKnownFoldersStatics_Release( kf1 );

    /* AppDataPaths */
    hr = get_activation_factory( L"Windows.Storage.AppDataPaths", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IAppDataPathsStatics, (void **)&adp_st );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = IAppDataPathsStatics_GetForUser( adp_st, NULL, &adp );
    ok( hr == E_INVALIDARG, "AppDataPaths::GetForUser(NULL) got %#lx\n", hr );
    hr = IAppDataPathsStatics_GetDefault( adp_st, &adp );
    ok( hr == S_OK && adp != NULL, "got %#lx\n", hr );
    hr = IAppDataPaths_get_LocalAppData( adp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "LocalAppData empty\n" );
    WindowsDeleteString( hs );
    hr = IAppDataPaths_get_RoamingAppData( adp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "RoamingAppData empty\n" );
    WindowsDeleteString( hs );
    hr = IAppDataPaths_get_Documents( adp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "Documents empty\n" );
    WindowsDeleteString( hs );
    IAppDataPaths_Release( adp );
    IAppDataPathsStatics_Release( adp_st );

    /* UserDataPaths */
    hr = get_activation_factory( L"Windows.Storage.UserDataPaths", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IUserDataPathsStatics, (void **)&udp_st );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = IUserDataPathsStatics_GetForUser( udp_st, NULL, &udp );
    ok( hr == E_INVALIDARG, "UserDataPaths::GetForUser(NULL) got %#lx\n", hr );
    hr = IUserDataPathsStatics_GetDefault( udp_st, &udp );
    ok( hr == S_OK && udp != NULL, "got %#lx\n", hr );
    hr = IUserDataPaths_get_Profile( udp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "Profile empty\n" );
    WindowsDeleteString( hs );
    hr = IUserDataPaths_get_Desktop( udp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "Desktop empty\n" );
    WindowsDeleteString( hs );
    hr = IUserDataPaths_get_Downloads( udp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "Downloads empty\n" );
    WindowsDeleteString( hs );
    IUserDataPaths_Release( udp );
    IUserDataPathsStatics_Release( udp_st );

    /* SystemDataPaths */
    hr = get_activation_factory( L"Windows.Storage.SystemDataPaths", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_ISystemDataPathsStatics, (void **)&sdp_st );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    hr = ISystemDataPathsStatics_GetDefault( sdp_st, &sdp );
    ok( hr == S_OK && sdp != NULL, "got %#lx\n", hr );
    hr = ISystemDataPaths_get_Windows( sdp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "Windows empty\n" );
    WindowsDeleteString( hs );
    hr = ISystemDataPaths_get_System( sdp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "System empty\n" );
    WindowsDeleteString( hs );
    hr = ISystemDataPaths_get_ProgramData( sdp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) > 0, "ProgramData empty\n" );
    WindowsDeleteString( hs );
    hr = ISystemDataPaths_get_SystemArm( sdp, &hs );
    ok( hr == S_OK && WindowsGetStringLen( hs ) == 0, "SystemArm not empty\n" );
    WindowsDeleteString( hs );
    ISystemDataPaths_Release( sdp );
    ISystemDataPathsStatics_Release( sdp_st );
}

static void test_FileRandomAccessStream(void)
{
    IActivationFactory *af = NULL;
    IFileRandomAccessStreamStatics *fras = NULL;
    IRandomAccessStreamReferenceStatics *ref_st = NULL;
    IRandomAccessStreamReference *ref_obj = NULL;
    IAsyncOperation_IRandomAccessStream *op = NULL;
    IAsyncOperation_IRandomAccessStreamWithContentType *op_ct = NULL;
    IAsyncOperationWithProgress_UINT32_UINT32 *wop = NULL;
    IAsyncOperationWithProgress_IBuffer_UINT32 *rop = NULL;
    IAsyncOperation_boolean *fop = NULL;
    IRandomAccessStream *s = NULL, *clone = NULL;
    IRandomAccessStreamWithContentType *s_ct = NULL;
    IContentTypeProvider *ctp = NULL;
    IInputStream *ins = NULL;
    IOutputStream *outs = NULL;
    IClosable *cl = NULL;
    IBuffer *wbuf = NULL, *rbuf = NULL, *res = NULL;
    WCHAR tmp[MAX_PATH], fpath[MAX_PATH];
    HSTRING hs;
    HRESULT hr;
    UINT64 sz, pos;
    UINT32 n;
    boolean b;

    GetTempPathW( ARRAY_SIZE(tmp), tmp );
    swprintf( fpath, ARRAY_SIZE(fpath), L"%swine_fras_%lu.bin", tmp, GetCurrentProcessId() );
    DeleteFileW( fpath );

    hr = get_activation_factory( L"Windows.Storage.Streams.FileRandomAccessStream", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IFileRandomAccessStreamStatics, (void **)&fras );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_Release( af );

    /* Invalid args */
    hs = make_hstr( L"rel.bin" );
    hr = IFileRandomAccessStreamStatics_OpenAsync( fras, hs, FileAccessMode_Read, &op );
    ok( hr == E_INVALIDARG, "relative OpenAsync got %#lx\n", hr );
    WindowsDeleteString( hs );

    hs = make_hstr( fpath );
    hr = IFileRandomAccessStreamStatics_OpenWithOptionsAsync( fras, hs, FileAccessMode_Read,
            StorageOpenOptions_None, FileOpenDisposition_TruncateExisting, &op );
    ok( hr == E_INVALIDARG, "TruncateExisting+Read got %#lx\n", hr );

    /* CreateNew succeeds on new file */
    hr = IFileRandomAccessStreamStatics_OpenWithOptionsAsync( fras, hs, FileAccessMode_ReadWrite,
            StorageOpenOptions_AllowReadersAndWriters, FileOpenDisposition_CreateNew, &op );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStream_GetResults( op, &s );
    ok( hr == S_OK && s != NULL, "CreateNew got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStream_Release( op );

    /* Write "ABCDEF" and flush */
    wbuf = create_buffer_with_bytes( "ABCDEF", 6 );
    hr = IRandomAccessStream_QueryInterface( s, &IID_IOutputStream, (void **)&outs );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IOutputStream_WriteAsync( outs, wbuf, &wop );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperationWithProgress_UINT32_UINT32_GetResults( wop, &n );
    ok( hr == S_OK && n == 6, "wrote %u hr %#lx\n", n, hr );
    IAsyncOperationWithProgress_UINT32_UINT32_Release( wop );

    hr = IOutputStream_FlushAsync( outs, &fop );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_boolean_GetResults( fop, &b );
    ok( hr == S_OK && b == TRUE, "FlushAsync got %#lx b=%d\n", hr, b );
    IAsyncOperation_boolean_Release( fop );
    IOutputStream_Release( outs );

    /* CloneStream has independent cursor at 0 and survives closing original! */
    hr = IRandomAccessStream_CloneStream( s, &clone );
    ok( hr == S_OK && clone != NULL, "CloneStream got %#lx\n", hr );
    hr = IRandomAccessStream_get_Position( clone, &pos );
    ok( hr == S_OK && pos == 0, "clone pos got %I64u\n", pos );

    /* RandomAccessStreamReference::CreateFromStream */
    hr = get_activation_factory( L"Windows.Storage.Streams.RandomAccessStreamReference", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IRandomAccessStreamReferenceStatics, (void **)&ref_st );
    IActivationFactory_Release( af );
    hr = IRandomAccessStreamReferenceStatics_CreateFromStream( ref_st, clone, &ref_obj );
    ok( hr == S_OK && ref_obj != NULL, "CreateFromStream got %#lx\n", hr );
    hr = IRandomAccessStreamReference_OpenReadAsync( ref_obj, &op_ct );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStreamWithContentType_GetResults( op_ct, &s_ct );
    ok( hr == S_OK && s_ct != NULL, "got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStreamWithContentType_Release( op_ct );
    hr = IRandomAccessStreamWithContentType_QueryInterface( s_ct, &IID_IContentTypeProvider, (void **)&ctp );
    ok( hr == S_OK, "got %#lx\n", hr );
    {
        HSTRING ct = NULL;
        hr = IContentTypeProvider_get_ContentType( ctp, &ct );
        ok( hr == S_OK && WindowsGetStringLen( ct ) == 0, "stream ContentType should be empty\n" );
        WindowsDeleteString( ct );
    }
    IContentTypeProvider_Release( ctp );
    hr = IRandomAccessStreamWithContentType_QueryInterface( s_ct, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStreamWithContentType_Release( s_ct );
    IRandomAccessStreamReference_Release( ref_obj );
    IRandomAccessStreamReferenceStatics_Release( ref_st );

    /* Close original stream -> RO_E_CLOSED, while clone still reads "ABCDEF"! */
    hr = IRandomAccessStream_QueryInterface( s, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    hr = IRandomAccessStream_get_Size( s, &sz );
    ok( hr == RO_E_CLOSED, "closed get_Size got %#lx\n", hr );
    IRandomAccessStream_Release( s );

    rbuf = create_buffer_with_bytes( NULL, 0 );
    IBuffer_Release( rbuf );
    rbuf = create_buffer_with_bytes( "000000", 6 );
    hr = IRandomAccessStream_QueryInterface( clone, &IID_IInputStream, (void **)&ins );
    hr = IInputStream_ReadAsync( ins, rbuf, 6, InputStreamOptions_None, &rop );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults( rop, &res );
    ok( hr == S_OK && res == rbuf && !memcmp( buffer_get_data( res ), "ABCDEF", 6 ), "clone read mismatch\n" );
    IBuffer_Release( res );
    IAsyncOperationWithProgress_IBuffer_UINT32_Release( rop );
    IInputStream_Release( ins );
    hr = IRandomAccessStream_QueryInterface( clone, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStream_Release( clone );

    /* OpenAsync(Read) -> read-only enforcement */
    hr = IFileRandomAccessStreamStatics_OpenAsync( fras, hs, FileAccessMode_Read, &op );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStream_GetResults( op, &s );
    ok( hr == S_OK && s != NULL, "OpenAsync(Read) got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStream_Release( op );

    hr = IRandomAccessStream_get_CanRead( s, &b ); ok( hr == S_OK && b == TRUE, "CanRead\n" );
    hr = IRandomAccessStream_get_CanWrite( s, &b ); ok( hr == S_OK && b == FALSE, "CanWrite\n" );
    hr = IRandomAccessStream_put_Size( s, 10 ); ok( hr == E_ACCESSDENIED, "RO put_Size got %#lx\n", hr );
    hr = IRandomAccessStream_GetOutputStreamAt( s, 0, &outs ); ok( hr == E_ACCESSDENIED, "RO GetOutputStreamAt got %#lx\n", hr );
    hr = IRandomAccessStream_QueryInterface( s, &IID_IOutputStream, (void **)&outs );
    hr = IOutputStream_WriteAsync( outs, wbuf, &wop );
    ok( hr == E_ACCESSDENIED, "RO WriteAsync got %#lx\n", hr );
    IOutputStream_Release( outs );
    hr = IRandomAccessStream_QueryInterface( s, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStream_Release( s );

    /* TruncateExisting truncates to 0 */
    hr = IFileRandomAccessStreamStatics_OpenWithOptionsAsync( fras, hs, FileAccessMode_ReadWrite,
            StorageOpenOptions_None, FileOpenDisposition_TruncateExisting, &op );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStream_GetResults( op, &s );
    ok( hr == S_OK && s != NULL, "TruncateExisting got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStream_Release( op );
    hr = IRandomAccessStream_get_Size( s, &sz );
    ok( hr == S_OK && sz == 0, "TruncateExisting size got %I64u\n", sz );
    hr = IRandomAccessStream_QueryInterface( s, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStream_Release( s );

    /* OS handle must be closed now -> DeleteFileW succeeds immediately */
    ok( DeleteFileW( fpath ), "DeleteFileW failed after stream Close, err %lu\n", GetLastError() );

    IBuffer_Release( rbuf );
    IBuffer_Release( wbuf );
    WindowsDeleteString( hs );
    IFileRandomAccessStreamStatics_Release( fras );
}

static void run_packaged_child_tests(void)
{
    IActivationFactory *af = NULL;
    IStorageFileStatics *file_st = NULL;
    IFileIOStatics *fio = NULL;
    IPathIOStatics *pio = NULL;
    IApplicationDataStatics *ad_st = NULL;
    IApplicationData *ad = NULL;
    IApplicationData2 *ad2 = NULL;
    IRandomAccessStreamReferenceStatics *ref_st = NULL;
    IRandomAccessStreamReference *ref_obj = NULL;
    IStorageFolder *f_local = NULL, *f_roaming = NULL, *f_temp = NULL, *f_cache = NULL;
    IStorageFile *file = NULL;
    IStorageItem *item = NULL;
    IAsyncOperation_StorageFile *op_file = NULL;
    IAsyncOperation_HSTRING *op_str = NULL;
    IAsyncOperation_IRandomAccessStream *op_ras = NULL;
    IAsyncOperation_IRandomAccessStreamWithContentType *op_ct = NULL;
    IAsyncAction *action = NULL;
    IRandomAccessStreamWithContentType *ras_ct = NULL;
    IContentTypeProvider *ctp = NULL;
    IUriRuntimeClass *uri = NULL;
    IClosable *cl = NULL;
    HSTRING hs, hs2;
    HRESULT hr;

    hr = get_activation_factory( L"Windows.Storage.StorageFile", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFileStatics, (void **)&file_st );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.FileIO", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IFileIOStatics, (void **)&fio );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.PathIO", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IPathIOStatics, (void **)&pio );
    IActivationFactory_Release( af );

    /* ms-appx:///Assets/hello.txt */
    uri = create_uri( L"ms-appx:///Assets/hello.txt" );
    ok( uri != NULL, "create_uri failed\n" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == S_OK, "ms-appx GetFileFromApplicationUriAsync got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
    ok( hr == S_OK && file != NULL, "ms-appx result got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );

    hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs, L"Hello from ms-appx!" );
    WindowsDeleteString( hs );
    IAsyncOperation_HSTRING_Release( op_str );

    /* ms-appx:// file is read-only: OpenAsync(ReadWrite), FileIO::WriteTextAsync, DeleteAsync -> E_ACCESSDENIED */
    hr = IStorageFile_OpenAsync( file, FileAccessMode_ReadWrite, &op_ras );
    ok( hr == S_OK, "got %#lx\n", hr );
    {
        IRandomAccessStream *ras = NULL;
        hr = IAsyncOperation_IRandomAccessStream_GetResults( op_ras, &ras );
        ok( hr == E_ACCESSDENIED, "ms-appx ReadWrite got %#lx\n", hr );
    }
    IAsyncOperation_IRandomAccessStream_Release( op_ras );

    hs = make_hstr( L"blocked" );
    hr = IFileIOStatics_WriteTextAsync( fio, file, hs, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    ok( IAsyncAction_GetResults( action ) == E_ACCESSDENIED, "ms-appx FileIO write should fail E_ACCESSDENIED\n" );
    IAsyncAction_Release( action );
    WindowsDeleteString( hs );

    hr = IStorageFile_QueryInterface( file, &IID_IStorageItem, (void **)&item );
    hr = IStorageItem_DeleteAsyncOverloadDefaultOptions( item, &action );
    ok( hr == S_OK, "got %#lx\n", hr );
    ok( IAsyncAction_GetResults( action ) == E_ACCESSDENIED, "ms-appx Delete should fail E_ACCESSDENIED\n" );
    IAsyncAction_Release( action );
    IStorageItem_Release( item );
    IStorageFile_Release( file );

    /* RandomAccessStreamReference::CreateFromFile & CreateFromUri with ms-appx:/// and ftp:// */
    hr = get_activation_factory( L"Windows.Storage.Streams.RandomAccessStreamReference", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IRandomAccessStreamReferenceStatics, (void **)&ref_st );
    IActivationFactory_Release( af );

    hr = IRandomAccessStreamReferenceStatics_CreateFromFile( ref_st, NULL, &ref_obj );
    ok( hr == E_POINTER && ref_obj == NULL, "CreateFromFile(NULL) got %#lx\n", hr );
    hr = IRandomAccessStreamReferenceStatics_CreateFromUri( ref_st, NULL, &ref_obj );
    ok( hr == E_POINTER && ref_obj == NULL, "CreateFromUri(NULL) got %#lx\n", hr );

    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
    ok( hr == S_OK && file != NULL, "got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    hr = IRandomAccessStreamReferenceStatics_CreateFromFile( ref_st, file, &ref_obj );
    ok( hr == S_OK && ref_obj != NULL, "CreateFromFile got %#lx\n", hr );
    IStorageFile_Release( file );
    hr = IRandomAccessStreamReference_OpenReadAsync( ref_obj, &op_ct );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStreamWithContentType_GetResults( op_ct, &ras_ct );
    ok( hr == S_OK && ras_ct != NULL, "CreateFromFile OpenReadAsync got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStreamWithContentType_Release( op_ct );
    hr = IRandomAccessStreamWithContentType_QueryInterface( ras_ct, &IID_IContentTypeProvider, (void **)&ctp );
    hr = IContentTypeProvider_get_ContentType( ctp, &hs );
    check_hstr( hs, L"text/plain" );
    WindowsDeleteString( hs );
    IContentTypeProvider_Release( ctp );
    hr = IRandomAccessStreamWithContentType_QueryInterface( ras_ct, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStreamWithContentType_Release( ras_ct );
    IRandomAccessStreamReference_Release( ref_obj );

    hr = IRandomAccessStreamReferenceStatics_CreateFromUri( ref_st, uri, &ref_obj );
    ok( hr == S_OK && ref_obj != NULL, "got %#lx\n", hr );
    hr = IRandomAccessStreamReference_OpenReadAsync( ref_obj, &op_ct );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStreamWithContentType_GetResults( op_ct, &ras_ct );
    ok( hr == S_OK && ras_ct != NULL, "CreateFromUri(ms-appx) OpenReadAsync got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStreamWithContentType_Release( op_ct );
    hr = IRandomAccessStreamWithContentType_QueryInterface( ras_ct, &IID_IContentTypeProvider, (void **)&ctp );
    hr = IContentTypeProvider_get_ContentType( ctp, &hs );
    check_hstr( hs, L"text/plain" );
    WindowsDeleteString( hs );
    IContentTypeProvider_Release( ctp );
    hr = IRandomAccessStreamWithContentType_QueryInterface( ras_ct, &IID_IClosable, (void **)&cl );
    IClosable_Close( cl );
    IClosable_Release( cl );
    IRandomAccessStreamWithContentType_Release( ras_ct );
    IRandomAccessStreamReference_Release( ref_obj );
    IUriRuntimeClass_Release( uri );

    uri = create_uri( L"ftp://example.com/file.bin" );
    hr = IRandomAccessStreamReferenceStatics_CreateFromUri( ref_st, uri, &ref_obj );
    ok( hr == S_OK && ref_obj != NULL, "got %#lx\n", hr );
    hr = IRandomAccessStreamReference_OpenReadAsync( ref_obj, &op_ct );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_IRandomAccessStreamWithContentType_GetResults( op_ct, &ras_ct );
    ok( hr == E_NOTIMPL, "CreateFromUri(ftp) got %#lx\n", hr );
    IAsyncOperation_IRandomAccessStreamWithContentType_Release( op_ct );
    IRandomAccessStreamReference_Release( ref_obj );
    IUriRuntimeClass_Release( uri );
    IRandomAccessStreamReferenceStatics_Release( ref_st );

    /* MRT scale qualifier fallback: ms-appx:///Assets/logo.png -> logo.scale-100.png */
    uri = create_uri( L"ms-appx:///Assets/logo.png" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
    ok( hr == S_OK && file != NULL, "MRT scale fallback got %#lx\n", hr );
    IAsyncOperation_StorageFile_Release( op_file );
    if (file) IStorageFile_Release( file );
    IUriRuntimeClass_Release( uri );

    /* Traversal rejection: ms-appx:///../escape.txt */
    uri = create_uri( L"ms-appx:///../escape.txt" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    if (SUCCEEDED(hr))
    {
        hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
        IAsyncOperation_StorageFile_Release( op_file );
    }
    ok( hr == E_INVALIDARG || hr == E_ACCESSDENIED, "traversal got %#lx\n", hr );
    IUriRuntimeClass_Release( uri );

    /* PathIO with ms-appx:/// */
    hs = make_hstr( L"ms-appx:///Assets/hello.txt" );
    hr = IPathIOStatics_ReadTextAsync( pio, hs, &op_str );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
    ok( hr == S_OK, "got %#lx\n", hr );
    check_hstr( hs2, L"Hello from ms-appx!" );
    WindowsDeleteString( hs2 );
    IAsyncOperation_HSTRING_Release( op_str );

    hs2 = make_hstr( L"nope" );
    hr = IPathIOStatics_WriteTextAsync( pio, hs, hs2, &action );
    if (SUCCEEDED(hr))
    {
        hr = IAsyncAction_GetResults( action );
        IAsyncAction_Release( action );
    }
    ok( hr == E_ACCESSDENIED, "PathIO write ms-appx got %#lx\n", hr );
    WindowsDeleteString( hs2 );
    WindowsDeleteString( hs );

    /* ms-appdata:///{local,roaming,temp,localcache}/ via ApplicationData */
    hr = get_activation_factory( L"Windows.Storage.ApplicationData", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IApplicationDataStatics, (void **)&ad_st );
    IActivationFactory_Release( af );
    hr = IApplicationDataStatics_get_Current( ad_st, &ad );
    ok( hr == S_OK && ad != NULL, "ApplicationData::Current got %#lx\n", hr );
    hr = IApplicationData_QueryInterface( ad, &IID_IApplicationData2, (void **)&ad2 );
    ok( hr == S_OK, "got %#lx\n", hr );

    hr = IApplicationData_get_LocalFolder( ad, &f_local ); ok( hr == S_OK && f_local, "LocalFolder\n" );
    hr = IApplicationData_get_RoamingFolder( ad, &f_roaming ); ok( hr == S_OK && f_roaming, "RoamingFolder\n" );
    hr = IApplicationData_get_TemporaryFolder( ad, &f_temp ); ok( hr == S_OK && f_temp, "TempFolder\n" );
    hr = IApplicationData2_get_LocalCacheFolder( ad2, &f_cache ); ok( hr == S_OK && f_cache, "LocalCacheFolder\n" );

    {
        IStorageFolder *folders[4] = { f_local, f_roaming, f_temp, f_cache };
        static const WCHAR *uris[4] =
        {
            L"ms-appdata:///local/state.txt",
            L"ms-appdata:///roaming/state.txt",
            L"ms-appdata:///temp/state.txt",
            L"ms-appdata:///localcache/state.txt",
        };
        static const WCHAR *vals[4] = { L"loc-val", L"roam-val", L"tmp-val", L"cache-val" };
        int i;

        for (i = 0; i < 4; i++)
        {
            hs = make_hstr( L"state.txt" );
            hr = IStorageFolder_CreateFileAsync( folders[i], hs, CreationCollisionOption_ReplaceExisting, &op_file );
            ok( hr == S_OK, "create state.txt[%d] got %#lx\n", i, hr );
            hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
            ok( hr == S_OK && file != NULL, "got %#lx\n", hr );
            IAsyncOperation_StorageFile_Release( op_file );
            WindowsDeleteString( hs );

            hs = make_hstr( vals[i] );
            hr = IFileIOStatics_WriteTextAsync( fio, file, hs, &action );
            ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "write[%d] failed\n", i );
            IAsyncAction_Release( action );
            WindowsDeleteString( hs );
            IStorageFile_Release( file );

            uri = create_uri( uris[i] );
            hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
            ok( hr == S_OK, "GetFileFromApplicationUriAsync(%s) got %#lx\n", wine_dbgstr_w( uris[i] ), hr );
            hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
            ok( hr == S_OK && file != NULL, "ms-appdata[%d] got %#lx\n", i, hr );
            IAsyncOperation_StorageFile_Release( op_file );
            IUriRuntimeClass_Release( uri );

            hr = IFileIOStatics_ReadTextAsync( fio, file, &op_str );
            ok( hr == S_OK, "got %#lx\n", hr );
            hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
            ok( hr == S_OK, "got %#lx\n", hr );
            check_hstr( hs2, vals[i] );
            WindowsDeleteString( hs2 );
            IAsyncOperation_HSTRING_Release( op_str );
            IStorageFile_Release( file );
        }

        /* PathIO read & write via ms-appdata:///local/state.txt */
        hs = make_hstr( L"ms-appdata:///local/state.txt" );
        hs2 = make_hstr( L"updated-via-pathio" );
        hr = IPathIOStatics_WriteTextAsync( pio, hs, hs2, &action );
        ok( hr == S_OK && IAsyncAction_GetResults( action ) == S_OK, "PathIO ms-appdata write failed\n" );
        IAsyncAction_Release( action );
        WindowsDeleteString( hs2 );

        hr = IPathIOStatics_ReadTextAsync( pio, hs, &op_str );
        ok( hr == S_OK, "got %#lx\n", hr );
        hr = IAsyncOperation_HSTRING_GetResults( op_str, &hs2 );
        ok( hr == S_OK, "got %#lx\n", hr );
        check_hstr( hs2, L"updated-via-pathio" );
        WindowsDeleteString( hs2 );
        IAsyncOperation_HSTRING_Release( op_str );
        WindowsDeleteString( hs );
    }

    /* Invalid ms-appdata root -> E_INVALIDARG */
    uri = create_uri( L"ms-appdata:///invalid/test.txt" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == E_INVALIDARG, "ms-appdata:///invalid got %#lx\n", hr );
    IUriRuntimeClass_Release( uri );

    uri = create_uri( L"ms-appdata://WrongPkg/local/state.txt" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == E_INVALIDARG, "ms-appdata wrong authority got %#lx\n", hr );
    IUriRuntimeClass_Release( uri );

    IStorageFolder_Release( f_local );
    IStorageFolder_Release( f_roaming );
    IStorageFolder_Release( f_temp );
    IStorageFolder_Release( f_cache );
    IApplicationData2_Release( ad2 );
    IApplicationData_Release( ad );
    IApplicationDataStatics_Release( ad_st );
    IPathIOStatics_Release( pio );
    IFileIOStatics_Release( fio );
    IStorageFileStatics_Release( file_st );
}

static void test_ApplicationUri(void)
{
    IActivationFactory *af = NULL;
    IStorageFileStatics *file_st = NULL;
    IAsyncOperation_StorageFile *op_file = NULL;
    IUriRuntimeClass *uri = NULL;
    WCHAR tmp[MAX_PATH], base[MAX_PATH], pkg_dir[MAX_PATH], assets_dir[MAX_PATH];
    WCHAR manifest_path[MAX_PATH], hello_path[MAX_PATH], logo_path[MAX_PATH], esc_path[MAX_PATH];
    WCHAR exe[MAX_PATH], cmd[MAX_PATH * 2];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD exit_code = 1;
    HRESULT hr;
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\r\n"
        "  <Identity Name=\"WineTest.StorageApp\" Publisher=\"CN=WineTest\" Version=\"1.0.0.0\" />\r\n"
        "</Package>\r\n";

    /* Unpackaged validation */
    hr = get_activation_factory( L"Windows.Storage.StorageFile", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    hr = IActivationFactory_QueryInterface( af, &IID_IStorageFileStatics, (void **)&file_st );
    IActivationFactory_Release( af );

    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, NULL, &op_file );
    ok( hr == E_POINTER, "NULL uri got %#lx\n", hr );

    uri = create_uri( L"http://example.com/a" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == E_INVALIDARG, "http uri got %#lx\n", hr );
    IUriRuntimeClass_Release( uri );

    uri = create_uri( L"file:///C:/a" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == E_INVALIDARG, "file uri got %#lx\n", hr );
    IUriRuntimeClass_Release( uri );

    uri = create_uri( L"ms-appx:///Assets/hello.txt" );
    hr = IStorageFileStatics_GetFileFromApplicationUriAsync( file_st, uri, &op_file );
    ok( hr == HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE ), "unpackaged ms-appx got %#lx\n", hr );
    IUriRuntimeClass_Release( uri );
    IStorageFileStatics_Release( file_st );

    /* Set up temp package dir & spawn packaged child */
    GetTempPathW( ARRAY_SIZE(tmp), tmp );
    swprintf( base, ARRAY_SIZE(base), L"%swine_pkg_ws_%lu", tmp, GetCurrentProcessId() );
    delete_tree( base );
    ok( CreateDirectoryW( base, NULL ), "mkdir base\n" );
    swprintf( pkg_dir, ARRAY_SIZE(pkg_dir), L"%s\\pkg", base );
    ok( CreateDirectoryW( pkg_dir, NULL ), "mkdir pkg\n" );
    swprintf( assets_dir, ARRAY_SIZE(assets_dir), L"%s\\Assets", pkg_dir );
    ok( CreateDirectoryW( assets_dir, NULL ), "mkdir Assets\n" );
    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", pkg_dir );
    swprintf( hello_path, ARRAY_SIZE(hello_path), L"%s\\hello.txt", assets_dir );
    swprintf( logo_path, ARRAY_SIZE(logo_path), L"%s\\logo.scale-100.png", assets_dir );
    swprintf( esc_path, ARRAY_SIZE(esc_path), L"%s\\escape.txt", base );

    ok( write_raw_bytes( manifest_path, manifest_xml, sizeof(manifest_xml) - 1 ), "write manifest\n" );
    ok( write_raw_bytes( hello_path, "Hello from ms-appx!", 19 ), "write hello\n" );
    ok( write_raw_bytes( logo_path, "PNG", 3 ), "write logo\n" );
    ok( write_raw_bytes( esc_path, "SECRET", 6 ), "write escape\n" );

    GetModuleFileNameW( NULL, exe, ARRAY_SIZE(exe) );
    swprintf( cmd, ARRAY_SIZE(cmd), L"\"%s\" storage packaged", exe );
    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", manifest_path );
    ok( CreateProcessW( NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi ), "CreateProcessW failed %lu\n", GetLastError() );
    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", NULL );

    ok( WaitForSingleObject( pi.hProcess, 30000 ) == WAIT_OBJECT_0, "child timeout\n" );
    ok( GetExitCodeProcess( pi.hProcess, &exit_code ) && exit_code == 0, "child failed with %lu\n", exit_code );
    CloseHandle( pi.hThread );
    CloseHandle( pi.hProcess );

    delete_tree( base );
}

static void test_review_hardening(void)
{
    IActivationFactory *af = NULL;
    IStorageFolderStatics *folder_st = NULL;
    IStorageFileStatics *file_st = NULL;
    IFileRandomAccessStreamStatics *fras_st = NULL;
    IAsyncOperation_StorageFolder *op_folder = NULL;
    IAsyncOperation_StorageFile *op_file = NULL;
    IAsyncOperation_IRandomAccessStream *op_ras = NULL;
    IAsyncOperation_StorageStreamTransaction *op_tx = NULL;
    IAsyncAction *act = NULL;
    IStorageFolder *folder = NULL;
    IStorageFile *file = NULL;
    IStorageItem *item = NULL;
    IRandomAccessStream *ras = NULL;
    IOutputStream *sub_out = NULL;
    IMarshal *marshal = NULL;
    IUnknown *unk_out = NULL, *unk_marshal = NULL;
    IAsyncInfo *ainfo = NULL;
    AsyncStatus astatus = Completed;
    WCHAR tmp[MAX_PATH], base[MAX_PATH], ext_dir[MAX_PATH + 8], ext_file[MAX_PATH + 8];
    WCHAR target_dir[MAX_PATH], keep_file[MAX_PATH], link_dir[MAX_PATH], plain_file[MAX_PATH];
    HSTRING hs;
    HRESULT hr;

    hr = get_activation_factory( L"Windows.Storage.StorageFolder", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_QueryInterface( af, &IID_IStorageFolderStatics, (void **)&folder_st );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.StorageFile", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_QueryInterface( af, &IID_IStorageFileStatics, (void **)&file_st );
    IActivationFactory_Release( af );

    hr = get_activation_factory( L"Windows.Storage.Streams.FileRandomAccessStream", &af );
    ok( hr == S_OK, "got %#lx\n", hr );
    IActivationFactory_QueryInterface( af, &IID_IFileRandomAccessStreamStatics, (void **)&fras_st );
    IActivationFactory_Release( af );

    /* 1. Device-namespace \\.\... rejection */
    hs = make_hstr( L"\\\\.\\NUL" );
    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == E_INVALIDARG && !op_file, "\\\\.\\NUL GetFile got %#lx %p\n", hr, op_file );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == E_INVALIDARG && !op_folder, "\\\\.\\NUL GetFolder got %#lx %p\n", hr, op_folder );
    WindowsDeleteString( hs );

    hs = make_hstr( L"\\\\.\\PhysicalDrive0" );
    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == E_INVALIDARG && !op_file, "\\\\.\\PhysicalDrive0 got %#lx\n", hr );
    WindowsDeleteString( hs );

    hs = make_hstr( L"\\\\.\\pipe\\testpipe" );
    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == E_INVALIDARG && !op_file, "\\\\.\\pipe\\testpipe got %#lx\n", hr );
    WindowsDeleteString( hs );

    /* 2. Extended-length \\?\C:\... acceptance */
    GetTempPathW( ARRAY_SIZE(tmp), tmp );
    swprintf( base, ARRAY_SIZE(base), L"%swine_ws_hard_%lu", tmp, GetCurrentProcessId() );
    delete_tree( base );
    ok( CreateDirectoryW( base, NULL ), "mkdir base\n" );
    swprintf( plain_file, ARRAY_SIZE(plain_file), L"%s\\ext.txt", base );
    ok( write_raw_bytes( plain_file, "EXT", 3 ), "write ext.txt\n" );
    swprintf( ext_dir, ARRAY_SIZE(ext_dir), L"\\\\?\\%s", base );
    swprintf( ext_file, ARRAY_SIZE(ext_file), L"\\\\?\\%s", plain_file );

    hs = make_hstr( ext_dir );
    hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
    ok( hr == S_OK && op_folder != NULL, "\\\\?\\ GetFolderFromPathAsync got %#lx\n", hr );
    if (op_folder)
    {
        ok( wait_async_info( op_folder ) == S_OK, "wait ext_dir failed\n" );
        hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &folder );
        ok( hr == S_OK && folder != NULL, "\\\\?\\ GetFolder result got %#lx\n", hr );
        if (folder) IStorageFolder_Release( folder );

        /* Verify closed IAsyncInfo does not expose sentinel status 4 */
        hr = IAsyncOperation_StorageFolder_QueryInterface( op_folder, &IID_IAsyncInfo, (void **)&ainfo );
        ok( hr == S_OK, "QI IAsyncInfo got %#lx\n", hr );
        hr = IAsyncInfo_Close( ainfo );
        ok( hr == S_OK, "IAsyncInfo Close got %#lx\n", hr );
        astatus = (AsyncStatus)0xdeadbeef;
        hr = IAsyncInfo_get_Status( ainfo, &astatus );
        ok( hr == E_ILLEGAL_METHOD_CALL && astatus != (AsyncStatus)4,
            "closed get_Status got hr %#lx status %u\n", hr, astatus );
        IAsyncInfo_Release( ainfo );
        IAsyncOperation_StorageFolder_Release( op_folder );
    }
    WindowsDeleteString( hs );

    hs = make_hstr( ext_file );
    hr = IStorageFileStatics_GetFileFromPathAsync( file_st, hs, &op_file );
    ok( hr == S_OK && op_file != NULL, "\\\\?\\ GetFileFromPathAsync got %#lx\n", hr );
    if (op_file)
    {
        ok( wait_async_info( op_file ) == S_OK, "wait ext_file failed\n" );
        hr = IAsyncOperation_StorageFile_GetResults( op_file, &file );
        ok( hr == S_OK && file != NULL, "\\\\?\\ GetFile result got %#lx\n", hr );
        if (file) IStorageFile_Release( file );
        IAsyncOperation_StorageFile_Release( op_file );
    }
    WindowsDeleteString( hs );

    /* 3. Root symlink StorageFolder::DeleteAsync MUST NOT wipe target directory */
    swprintf( target_dir, ARRAY_SIZE(target_dir), L"%s\\real_target", base );
    swprintf( keep_file, ARRAY_SIZE(keep_file), L"%s\\keep.txt", target_dir );
    swprintf( link_dir, ARRAY_SIZE(link_dir), L"%s\\sym_link", base );
    ok( CreateDirectoryW( target_dir, NULL ), "mkdir target_dir\n" );
    ok( write_raw_bytes( keep_file, "SAFE", 4 ), "write keep.txt\n" );
    if (CreateSymbolicLinkW( link_dir, target_dir, SYMBOLIC_LINK_FLAG_DIRECTORY ))
    {
        hs = make_hstr( link_dir );
        hr = IStorageFolderStatics_GetFolderFromPathAsync( folder_st, hs, &op_folder );
        ok( hr == S_OK && op_folder != NULL, "GetFolder(symlink) got %#lx\n", hr );
        WindowsDeleteString( hs );
        if (op_folder)
        {
            folder = NULL;
            ok( wait_async_info( op_folder ) == S_OK, "wait symlink folder failed\n" );
            hr = IAsyncOperation_StorageFolder_GetResults( op_folder, &folder );
            ok( hr == S_OK && folder != NULL, "await symlink folder got %#lx\n", hr );
            IAsyncOperation_StorageFolder_Release( op_folder );
            if (folder)
            {
                IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item );
                hr = IStorageItem_DeleteAsyncOverloadDefaultOptions( item, &act );
                ok( hr == S_OK && act != NULL, "symlink DeleteAsync got %#lx\n", hr );
                if (act)
                {
                    ok( wait_async_info( act ) == S_OK, "wait symlink delete failed\n" );
                    hr = IAsyncAction_GetResults( act );
                    ok( hr == S_OK, "symlink DeleteAsync res got %#lx\n", hr );
                    IAsyncAction_Release( act );
                }
                IStorageItem_Release( item );
                IStorageFolder_Release( folder );
            }
        }
        ok( GetFileAttributesW( link_dir ) == INVALID_FILE_ATTRIBUTES, "symlink dir was not deleted\n" );
        ok( GetFileAttributesW( target_dir ) != INVALID_FILE_ATTRIBUTES, "target dir was wrongly deleted!\n" );
        ok( GetFileAttributesW( keep_file ) != INVALID_FILE_ATTRIBUTES, "target keep.txt was wrongly wiped!\n" );
    }
    else
    {
        skip( "CreateSymbolicLinkW unavailable (err %lu)\n", GetLastError() );
    }

    /* 4. Negative FileOpenDisposition rejected synchronously with E_INVALIDARG */
    hs = make_hstr( plain_file );
    op_ras = (void *)0xdeadbeef;
    hr = IFileRandomAccessStreamStatics_OpenWithOptionsAsync( fras_st, hs, FileAccessMode_Read,
            StorageOpenOptions_None, (FileOpenDisposition)-1, &op_ras );
    ok( hr == E_INVALIDARG && !op_ras, "negative disp OpenWithOptionsAsync got %#lx %p\n", hr, op_ras );

    op_tx = (void *)0xdeadbeef;
    hr = IFileRandomAccessStreamStatics_OpenTransactedWriteWithOptionsAsync( fras_st, hs,
            StorageOpenOptions_None, (FileOpenDisposition)-1, &op_tx );
    ok( hr == E_INVALIDARG && !op_tx, "negative disp OpenTransactedWriteWithOptionsAsync got %#lx %p\n", hr, op_tx );

    /* StorageStreamTransaction CreateAlways on existing directory -> E_ACCESSDENIED */
    {
        HSTRING hdir = make_hstr( target_dir );
        IStorageStreamTransaction *tx = NULL;
        hr = IFileRandomAccessStreamStatics_OpenTransactedWriteWithOptionsAsync( fras_st, hdir,
                StorageOpenOptions_None, FileOpenDisposition_CreateAlways, &op_tx );
        ok( hr == S_OK && op_tx != NULL, "tx on dir op got %#lx\n", hr );
        if (op_tx)
        {
            ok( wait_async_info( op_tx ) == S_OK, "wait tx dir failed\n" );
            hr = IAsyncOperation_StorageStreamTransaction_GetResults( op_tx, &tx );
            ok( hr == E_ACCESSDENIED && !tx, "tx CreateAlways on dir got %#lx %p\n", hr, tx );
            IAsyncOperation_StorageStreamTransaction_Release( op_tx );
        }
        WindowsDeleteString( hdir );
    }

    /* 5. file_substream IOutputStream FTM QI(IID_IUnknown) identity check */
    hr = IFileRandomAccessStreamStatics_OpenAsync( fras_st, hs, FileAccessMode_ReadWrite, &op_ras );
    ok( hr == S_OK && op_ras != NULL, "OpenAsync RW got %#lx\n", hr );
    if (op_ras)
    {
        ok( wait_async_info( op_ras ) == S_OK, "wait OpenAsync RW failed\n" );
        hr = IAsyncOperation_IRandomAccessStream_GetResults( op_ras, &ras );
        ok( hr == S_OK && ras != NULL, "await ras got %#lx\n", hr );
        IAsyncOperation_IRandomAccessStream_Release( op_ras );
        if (ras)
        {
            hr = IRandomAccessStream_GetOutputStreamAt( ras, 0, &sub_out );
            ok( hr == S_OK && sub_out != NULL, "GetOutputStreamAt got %#lx\n", hr );
            if (sub_out)
            {
                hr = IOutputStream_QueryInterface( sub_out, &IID_IUnknown, (void **)&unk_out );
                ok( hr == S_OK && unk_out != NULL, "sub_out QI IUnknown got %#lx\n", hr );
                hr = IOutputStream_QueryInterface( sub_out, &IID_IMarshal, (void **)&marshal );
                ok( hr == S_OK && marshal != NULL, "sub_out QI IMarshal got %#lx\n", hr );
                if (marshal)
                {
                    hr = IMarshal_QueryInterface( marshal, &IID_IUnknown, (void **)&unk_marshal );
                    ok( hr == S_OK && unk_marshal == unk_out,
                        "FTM IUnknown identity mismatch: marshal=%p out=%p\n", unk_marshal, unk_out );
                    if (unk_marshal) IUnknown_Release( unk_marshal );
                    IMarshal_Release( marshal );
                }
                if (unk_out) IUnknown_Release( unk_out );
                IOutputStream_Release( sub_out );
            }
            IRandomAccessStream_Release( ras );
        }
    }
    WindowsDeleteString( hs );

    delete_tree( base );
    IFileRandomAccessStreamStatics_Release( fras_st );
    IStorageFileStatics_Release( file_st );
    IStorageFolderStatics_Release( folder_st );
}

START_TEST(storage)
{
    int argc;
    char **argv;
    HRESULT hr;

    argc = winetest_get_mainargs( &argv );
    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    if (argc >= 3 && !strcmp( argv[2], "packaged" ))
    {
        run_packaged_child_tests();
        RoUninitialize();
        return;
    }

    test_RandomAccessStreamReference();
    test_InMemoryRandomAccessStream();
    test_StorageFolder_StorageFile();
    test_FileIO_PathIO();
    test_KnownFolders_DataPaths();
    test_FileRandomAccessStream();
    test_ApplicationUri();
    test_review_hardening();

    RoUninitialize();
}
