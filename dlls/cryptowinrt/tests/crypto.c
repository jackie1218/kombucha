/*
 * Copyright (C) 2022 Mohamad Al-Jaf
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

#include "roapi.h"
#include "objbase.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Security_Cryptography
#define WIDL_using_Windows_Security_Cryptography_Core
#define WIDL_using_Windows_Security_Credentials
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "windows.security.cryptography.h"
#include "windows.security.cryptography.core.h"
#include "windows.security.credentials.h"
#include "robuffer.h"

static const IID IID_IReferenceTracker_test =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

#include "wine/test.h"

static HRESULT (WINAPI *pWindowsDeleteString)( HSTRING str );
static const WCHAR* (WINAPI *pWindowsGetStringRawBuffer)( HSTRING, UINT32* );

static BOOL load_combase_functions(void)
{
    HMODULE combase = GetModuleHandleW( L"combase.dll" );

#define LOAD_FUNC(m, f) if (!(p ## f = (void *)GetProcAddress( m, #f ))) goto failed;
    LOAD_FUNC( combase, WindowsDeleteString );
    LOAD_FUNC( combase, WindowsGetStringRawBuffer );
#undef LOAD_FUNC

    return TRUE;

failed:
    win_skip("Failed to load combase.dll functions, skipping tests\n");
    return FALSE;
}

#define check_interface( obj, iid ) check_interface_( __LINE__, obj, iid )
static void check_interface_( unsigned int line, void *obj, const IID *iid )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK, "got hr %#lx.\n", hr );
    IUnknown_Release( unk );
}

#define check_runtimeclass( a, b ) check_runtimeclass_( __LINE__, (IInspectable *)a, b )
static void check_runtimeclass_( int line, IInspectable *inspectable, const WCHAR *class_name )
{
    const WCHAR *buffer;
    UINT32 length;
    HSTRING str;
    HRESULT hr;

    hr = IInspectable_GetRuntimeClassName( inspectable, &str );
    ok_(__FILE__, line)( hr == S_OK, "GetRuntimeClassName returned %#lx\n", hr );
    buffer = pWindowsGetStringRawBuffer( str, &length );
    ok_(__FILE__, line)( !wcscmp( buffer, class_name ), "got class name %s\n", debugstr_w(buffer) );
    pWindowsDeleteString( str );
}

#define check_bool_async( a, b, c, d, e ) check_bool_async_( __LINE__, a, b, c, d, e )
static void check_bool_async_( int line, IAsyncOperation_boolean *async, UINT32 expect_id, AsyncStatus expect_status,
                               HRESULT expect_hr, BOOLEAN expect_result )
{
    AsyncStatus async_status;
    IAsyncInfo *async_info;
    HRESULT hr, async_hr;
    UINT32 async_id;
    BOOLEAN result;

    hr = IAsyncOperation_boolean_QueryInterface( async, &IID_IAsyncInfo, (void **)&async_info );
    ok_(__FILE__, line)( hr == S_OK, "QueryInterface returned %#lx\n", hr );

    async_id = 0xdeadbeef;
    hr = IAsyncInfo_get_Id( async_info, &async_id );
    if (expect_status < 4) ok_(__FILE__, line)( hr == S_OK, "get_Id returned %#lx\n", hr );
    else ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "get_Id returned %#lx\n", hr );
    if (expect_id) ok_(__FILE__, line)( async_id == expect_id, "got id %u\n", async_id );
    else trace("Skipping async_id check, got id %u\n", async_id );

    async_status = 0xdeadbeef;
    hr = IAsyncInfo_get_Status( async_info, &async_status );
    if (expect_status < 4) ok_(__FILE__, line)( hr == S_OK, "get_Status returned %#lx\n", hr );
    else ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "get_Status returned %#lx\n", hr );
    ok_(__FILE__, line)( async_status == expect_status || broken( async_status == Error ), "got status %u\n", async_status );

    async_hr = 0xdeadbeef;
    hr = IAsyncInfo_get_ErrorCode( async_info, &async_hr );
    if (expect_status < 4) ok_(__FILE__, line)( hr == S_OK, "get_ErrorCode returned %#lx\n", hr );
    else ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "get_ErrorCode returned %#lx\n", hr );
    if (expect_status < 4)
        todo_wine_if(FAILED(expect_hr)) ok_(__FILE__, line)( async_hr == expect_hr || broken( async_hr == E_INVALIDARG), "got error %#lx\n", async_hr );
    else ok_(__FILE__, line)( async_hr == E_ILLEGAL_METHOD_CALL, "got error %#lx\n", async_hr );

    IAsyncInfo_Release( async_info );

    result = !expect_result;
    hr = IAsyncOperation_boolean_GetResults( async, &result );
    switch (expect_status)
    {
    case Completed:
    case Error:
        todo_wine_if(FAILED(expect_hr))
        ok_(__FILE__, line)( hr == expect_hr || broken( hr == E_INVALIDARG ), "GetResults returned %#lx\n", hr );
        ok_(__FILE__, line)( result == expect_result, "got result %u\n", result );
        break;
    case Canceled:
    case Started:
    default:
        ok_(__FILE__, line)( hr == E_ILLEGAL_METHOD_CALL, "GetResults returned %#lx\n", hr );
        break;
    }
}

struct bool_async_handler
{
    IAsyncOperationCompletedHandler_boolean IAsyncOperationCompletedHandler_boolean_iface;
    IAsyncOperation_boolean *async;
    AsyncStatus status;
    BOOL invoked;
    HANDLE event;
};

static inline struct bool_async_handler *impl_from_IAsyncOperationCompletedHandler_boolean( IAsyncOperationCompletedHandler_boolean *iface )
{
    return CONTAINING_RECORD( iface, struct bool_async_handler, IAsyncOperationCompletedHandler_boolean_iface );
}

static HRESULT WINAPI bool_async_handler_QueryInterface( IAsyncOperationCompletedHandler_boolean *iface, REFIID iid, void **out )
{
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperationCompletedHandler_boolean ))
    {
        IUnknown_AddRef( iface );
        *out = iface;
        return S_OK;
    }

    trace( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI bool_async_handler_AddRef( IAsyncOperationCompletedHandler_boolean *iface )
{
    return 2;
}

static ULONG WINAPI bool_async_handler_Release( IAsyncOperationCompletedHandler_boolean *iface )
{
    return 1;
}

static HRESULT WINAPI bool_async_handler_Invoke( IAsyncOperationCompletedHandler_boolean *iface,
                                                 IAsyncOperation_boolean *async, AsyncStatus status )
{
    struct bool_async_handler *impl = impl_from_IAsyncOperationCompletedHandler_boolean( iface );

    trace( "iface %p, async %p, status %u\n", iface, async, status );

    ok( !impl->invoked, "invoked twice\n" );
    impl->invoked = TRUE;
    impl->async = async;
    impl->status = status;
    if (impl->event) SetEvent( impl->event );

    return S_OK;
}

static IAsyncOperationCompletedHandler_booleanVtbl bool_async_handler_vtbl =
{
    /*** IUnknown methods ***/
    bool_async_handler_QueryInterface,
    bool_async_handler_AddRef,
    bool_async_handler_Release,
    /*** IAsyncOperationCompletedHandler<boolean> methods ***/
    bool_async_handler_Invoke,
};

static struct bool_async_handler default_bool_async_handler = {{&bool_async_handler_vtbl}};

static void test_CryptobufferStatics(void)
{
    static const WCHAR *cryptobuffer_statics_name = L"Windows.Security.Cryptography.CryptographicBuffer";
    static const WCHAR *buffer_name = L"Windows.Storage.Streams.Buffer";
    ICryptographicBufferStatics *cryptobuffer_statics;
    IActivationFactory *factory, *factory2;
    IBufferByteAccess *buffer_access;
    IBufferFactory *buffer_factory;
    const WCHAR *base64_str;
    IBuffer *buffer;
    HSTRING str;
    byte *data;
    UINT32 len;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( cryptobuffer_statics_name, wcslen( cryptobuffer_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( cryptobuffer_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_QueryInterface( factory, &IID_ICryptographicBufferStatics, (void **)&cryptobuffer_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    /* NULL buffer */
    hr = ICryptographicBufferStatics_EncodeToBase64String( cryptobuffer_statics, NULL, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    base64_str = WindowsGetStringRawBuffer( str, &len );
    ok( !wcscmp( L"", base64_str ) && !len, "got str %s, len %d.\n", wine_dbgstr_w( base64_str ), len );
    WindowsDeleteString( str );

    hr = WindowsCreateString( buffer_name, wcslen( buffer_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory2 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( factory2, &IID_IBufferFactory, (void **)&buffer_factory );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( str );

    /* Empty buffer */
    hr = IBufferFactory_Create( buffer_factory, 0, &buffer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = ICryptographicBufferStatics_EncodeToBase64String( cryptobuffer_statics, buffer, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    base64_str = WindowsGetStringRawBuffer( str, &len );
    ok( !wcscmp( L"", base64_str ) && !len, "got str %s, len %d.\n", wine_dbgstr_w( base64_str ), len );
    WindowsDeleteString( str );
    IBuffer_Release( buffer );

    /* Test with contents */
    hr = IBufferFactory_Create( buffer_factory, 16, &buffer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&buffer_access );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IBufferByteAccess_Buffer( buffer_access, &data );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    for (int i = 0; i < 16; ++i)
        data[i] = i;
    hr = IBuffer_put_Length( buffer, 16 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IBufferByteAccess_Release( buffer_access );

    hr = ICryptographicBufferStatics_EncodeToBase64String( cryptobuffer_statics, buffer, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    base64_str = WindowsGetStringRawBuffer( str, &len );
    ok( !wcscmp( L"AAECAwQFBgcICQoLDA0ODw==", base64_str ) && len == 24,
        "got str %s, len %u.\n", wine_dbgstr_w( base64_str ), len );
    WindowsDeleteString( str );

    /* Test DecodeFromBase64String + Compare + Hex + ByteArray + String conversions + Random */
    {
        static const BYTE sample[4] = { 0xde, 0xad, 0xbe, 0xef };
        IBuffer *b1 = NULL, *b2 = NULL, *b3 = NULL;
        HSTRING hex = NULL, b64 = NULL, txt = NULL, back = NULL;
        const WCHAR *raw;
        UINT32 raw_len = 0, arr_len = 0, rnd_num = 0;
        BYTE *arr = NULL;
        boolean eq = FALSE;
        IUnknown *unk = NULL;

        hr = IActivationFactory_QueryInterface( factory, &IID_IReferenceTracker_test, (void **)&unk );
        ok( hr == E_NOINTERFACE, "IReferenceTracker got %#lx\n", hr );

        hr = ICryptographicBufferStatics_CreateFromByteArray( cryptobuffer_statics, sizeof(sample), (BYTE *)sample, &b1 );
        ok( hr == S_OK && b1 != NULL, "CreateFromByteArray hr %#lx\n", hr );

        hr = ICryptographicBufferStatics_EncodeToHexString( cryptobuffer_statics, b1, &hex );
        ok( hr == S_OK, "EncodeToHexString hr %#lx\n", hr );
        raw = WindowsGetStringRawBuffer( hex, &raw_len );
        ok( raw_len == 8 && !wcscmp( raw, L"deadbeef" ), "got hex %s len %u\n", wine_dbgstr_w( raw ), raw_len );

        hr = ICryptographicBufferStatics_DecodeFromHexString( cryptobuffer_statics, hex, &b2 );
        ok( hr == S_OK && b2 != NULL, "DecodeFromHexString hr %#lx\n", hr );
        hr = ICryptographicBufferStatics_Compare( cryptobuffer_statics, b1, b2, &eq );
        ok( hr == S_OK && eq == TRUE, "Compare hr %#lx eq %u\n", hr, eq );
        WindowsDeleteString( hex );

        hr = ICryptographicBufferStatics_CopyToByteArray( cryptobuffer_statics, b2, &arr_len, &arr );
        ok( hr == S_OK && arr_len == 4 && arr && !memcmp( arr, sample, 4 ), "CopyToByteArray hr %#lx len %u\n", hr, arr_len );
        CoTaskMemFree( arr );

        hr = ICryptographicBufferStatics_EncodeToBase64String( cryptobuffer_statics, b1, &b64 );
        ok( hr == S_OK, "EncodeToBase64String hr %#lx\n", hr );
        hr = ICryptographicBufferStatics_DecodeFromBase64String( cryptobuffer_statics, b64, &b3 );
        ok( hr == S_OK && b3 != NULL, "DecodeFromBase64String hr %#lx\n", hr );
        hr = ICryptographicBufferStatics_Compare( cryptobuffer_statics, b1, b3, &eq );
        ok( hr == S_OK && eq == TRUE, "Compare b64 hr %#lx eq %u\n", hr, eq );
        WindowsDeleteString( b64 );
        IBuffer_Release( b3 );
        IBuffer_Release( b2 );
        IBuffer_Release( b1 );

        WindowsCreateString( L"Hello WinRT", 11, &txt );
        hr = ICryptographicBufferStatics_ConvertStringToBinary( cryptobuffer_statics, txt, BinaryStringEncoding_Utf8, &b1 );
        ok( hr == S_OK, "ConvertStringToBinary Utf8 hr %#lx\n", hr );
        hr = ICryptographicBufferStatics_ConvertBinaryToString( cryptobuffer_statics, BinaryStringEncoding_Utf8, b1, &back );
        ok( hr == S_OK, "ConvertBinaryToString Utf8 hr %#lx\n", hr );
        raw = WindowsGetStringRawBuffer( back, &raw_len );
        ok( raw_len == 11 && !wcscmp( raw, L"Hello WinRT" ), "got %s\n", wine_dbgstr_w( raw ) );
        WindowsDeleteString( back );
        IBuffer_Release( b1 );

        hr = ICryptographicBufferStatics_ConvertStringToBinary( cryptobuffer_statics, txt, BinaryStringEncoding_Utf16BE, &b1 );
        ok( hr == S_OK, "ConvertStringToBinary Utf16BE hr %#lx\n", hr );
        hr = ICryptographicBufferStatics_ConvertBinaryToString( cryptobuffer_statics, BinaryStringEncoding_Utf16BE, b1, &back );
        ok( hr == S_OK, "ConvertBinaryToString Utf16BE hr %#lx\n", hr );
        raw = WindowsGetStringRawBuffer( back, &raw_len );
        ok( raw_len == 11 && !wcscmp( raw, L"Hello WinRT" ), "got %s\n", wine_dbgstr_w( raw ) );
        WindowsDeleteString( back );
        WindowsDeleteString( txt );
        IBuffer_Release( b1 );

        hr = ICryptographicBufferStatics_GenerateRandom( cryptobuffer_statics, 32, &b1 );
        ok( hr == S_OK && b1 != NULL, "GenerateRandom hr %#lx\n", hr );
        IBuffer_get_Length( b1, &raw_len );
        ok( raw_len == 32, "got random len %u\n", raw_len );
        IBuffer_Release( b1 );

        hr = ICryptographicBufferStatics_GenerateRandomNumber( cryptobuffer_statics, &rnd_num );
        ok( hr == S_OK, "GenerateRandomNumber hr %#lx\n", hr );
    }

    IBuffer_Release( buffer );

    IBufferFactory_Release( buffer_factory );
    IActivationFactory_Release( factory2 );

    ref = ICryptographicBufferStatics_Release( cryptobuffer_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_Credentials_Statics(void)
{
    static const WCHAR *credentials_statics_name = L"Windows.Security.Credentials.KeyCredentialManager";
    IAsyncOperationCompletedHandler_boolean *tmp_handler;
    IKeyCredentialManagerStatics *credentials_statics;
    struct bool_async_handler bool_async_handler;
    IAsyncOperation_boolean *bool_async;
    IActivationFactory *factory;
    IAsyncInfo *async_info;
    HSTRING str;
    HRESULT hr;
    DWORD ret;

    hr = WindowsCreateString( credentials_statics_name, wcslen( credentials_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( credentials_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown );
    check_interface( factory, &IID_IInspectable );
    check_interface( factory, &IID_IAgileObject );

    hr = IActivationFactory_QueryInterface( factory, &IID_IKeyCredentialManagerStatics, (void **)&credentials_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    if (!load_combase_functions()) return;

    hr = IKeyCredentialManagerStatics_IsSupportedAsync( credentials_statics, &bool_async );
    ok( hr == S_OK, "IsSupportedAsync returned %#lx\n", hr );

    check_interface( bool_async, &IID_IUnknown );
    check_interface( bool_async, &IID_IInspectable );
    check_interface( bool_async, &IID_IAgileObject );
    check_interface( bool_async, &IID_IAsyncInfo );
    check_interface( bool_async, &IID_IAsyncOperation_boolean );
    check_runtimeclass( bool_async, L"Windows.Foundation.IAsyncOperation`1<Boolean>" );

    hr = IAsyncOperation_boolean_get_Completed( bool_async, &tmp_handler );
    ok( hr == S_OK, "get_Completed returned %#lx\n", hr );
    ok( tmp_handler == NULL, "got handler %p\n", tmp_handler );
    bool_async_handler = default_bool_async_handler;
    bool_async_handler.event = CreateEventW( NULL, FALSE, FALSE, NULL );
    hr = IAsyncOperation_boolean_put_Completed( bool_async, &bool_async_handler.IAsyncOperationCompletedHandler_boolean_iface );
    ok( hr == S_OK, "put_Completed returned %#lx\n", hr );
    ret = WaitForSingleObject( bool_async_handler.event, 1000 );
    ok( !ret, "WaitForSingleObject returned %#lx\n", ret );
    ret = CloseHandle( bool_async_handler.event );
    ok( ret, "CloseHandle failed, error %lu\n", GetLastError() );
    ok( bool_async_handler.invoked, "handler not invoked\n" );
    ok( bool_async_handler.async == bool_async, "got async %p\n", bool_async_handler.async );
    ok( bool_async_handler.status == Completed || broken( bool_async_handler.status == Error ), "got status %u\n", bool_async_handler.status );
    bool_async_handler = default_bool_async_handler;
    hr = IAsyncOperation_boolean_put_Completed( bool_async, &bool_async_handler.IAsyncOperationCompletedHandler_boolean_iface );
    ok( hr == E_ILLEGAL_DELEGATE_ASSIGNMENT, "put_Completed returned %#lx\n", hr );
    ok( !bool_async_handler.invoked, "handler invoked\n" );
    ok( bool_async_handler.async == NULL, "got async %p\n", bool_async_handler.async );
    ok( bool_async_handler.status == Started, "got status %u\n", bool_async_handler.status );

    hr = IAsyncOperation_boolean_QueryInterface( bool_async, &IID_IAsyncInfo, (void **)&async_info );
    ok( hr == S_OK, "QueryInterface returned %#lx\n", hr );
    hr = IAsyncInfo_Cancel( async_info );
    ok( hr == S_OK, "Cancel returned %#lx\n", hr );
    check_bool_async( bool_async, 0, Completed, S_OK, FALSE );
    hr = IAsyncInfo_Close( async_info );
    ok( hr == S_OK, "Close returned %#lx\n", hr );
    check_bool_async( bool_async, 0, 4, S_OK, FALSE );
    IAsyncInfo_Release( async_info );

    IAsyncOperation_boolean_Release( bool_async );

    IKeyCredentialManagerStatics_Release( credentials_statics );
    IActivationFactory_Release( factory );
}

static void test_Core_Crypto(void)
{
    ICryptographicBufferStatics *buf_statics = NULL;
    IHashAlgorithmNamesStatics *hash_names = NULL;
    IHashAlgorithmProviderStatics *hash_prov_statics = NULL;
    IHashAlgorithmProvider *hash_prov = NULL;
    IHashComputation *hash = NULL;
    IMacAlgorithmNamesStatics *mac_names = NULL;
    IMacAlgorithmProviderStatics *mac_prov_statics = NULL;
    IMacAlgorithmProvider *mac_prov = NULL;
    ISymmetricAlgorithmNamesStatics *sym_names = NULL;
    ISymmetricKeyAlgorithmProviderStatics *sym_prov_statics = NULL;
    ISymmetricKeyAlgorithmProvider *sym_prov = NULL;
    IAsymmetricAlgorithmNamesStatics *asym_names = NULL;
    IAsymmetricKeyAlgorithmProviderStatics *asym_prov_statics = NULL;
    IAsymmetricKeyAlgorithmProvider *asym_prov = NULL;
    ICryptographicEngineStatics *engine = NULL;
    ICryptographicEngineStatics2 *engine2 = NULL;
    IKeyDerivationAlgorithmNamesStatics *kdf_names = NULL;
    IKeyDerivationAlgorithmProviderStatics *kdf_prov_statics = NULL;
    IKeyDerivationAlgorithmProvider *kdf_prov = NULL;
    IKeyDerivationParametersStatics *kdf_param_statics = NULL;
    IKeyDerivationParameters *kdf_params = NULL;
    HSTRING cls, alg, txt, hex;
    IBuffer *data_buf = NULL, *digest = NULL, *digest2 = NULL;
    ICryptographicKey *key = NULL, *pub_key = NULL;
    IBuffer *sig = NULL, *pub_blob = NULL, *ct = NULL, *pt = NULL;
    const WCHAR *raw;
    UINT32 len = 0;
    boolean valid = FALSE;
    IUnknown *unk = NULL;
    HRESULT hr;

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_CryptographicBuffer,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_CryptographicBuffer ), &cls );
    hr = RoGetActivationFactory( cls, &IID_ICryptographicBufferStatics, (void **)&buf_statics );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "got %#lx\n", hr );

    /* HashAlgorithmNames + HashAlgorithmProvider + CryptographicHash */
    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmNames,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmNames ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IHashAlgorithmNamesStatics, (void **)&hash_names );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "HashAlgorithmNames got %#lx\n", hr );
    if (FAILED(hr)) { ICryptographicBufferStatics_Release( buf_statics ); return; }

    hr = IHashAlgorithmNamesStatics_get_Sha256( hash_names, &alg );
    ok( hr == S_OK, "get_Sha256 got %#lx\n", hr );
    IHashAlgorithmNamesStatics_Release( hash_names );

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmProvider,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_HashAlgorithmProvider ), &cls );
    hr = RoGetActivationFactory( cls, &IID_IHashAlgorithmProviderStatics, (void **)&hash_prov_statics );
    WindowsDeleteString( cls );
    ok( hr == S_OK, "HashAlgorithmProvider got %#lx\n", hr );

    hr = IHashAlgorithmProviderStatics_OpenAlgorithm( hash_prov_statics, alg, &hash_prov );
    ok( hr == S_OK, "OpenAlgorithm(SHA256) got %#lx\n", hr );
    WindowsDeleteString( alg );
    IHashAlgorithmProviderStatics_Release( hash_prov_statics );

    hr = IHashAlgorithmProvider_QueryInterface( hash_prov, &IID_IReferenceTracker_test, (void **)&unk );
    ok( hr == E_NOINTERFACE, "IReferenceTracker got %#lx\n", hr );

    hr = IHashAlgorithmProvider_get_HashLength( hash_prov, &len );
    ok( hr == S_OK && len == 32, "HashLength hr %#lx len %u\n", hr, len );

    WindowsCreateString( L"abc", 3, &txt );
    ICryptographicBufferStatics_ConvertStringToBinary( buf_statics, txt, BinaryStringEncoding_Utf8, &data_buf );
    WindowsDeleteString( txt );

    hr = IHashAlgorithmProvider_HashData( hash_prov, data_buf, &digest );
    ok( hr == S_OK && digest != NULL, "HashData hr %#lx\n", hr );
    ICryptographicBufferStatics_EncodeToHexString( buf_statics, digest, &hex );
    raw = WindowsGetStringRawBuffer( hex, NULL );
    ok( !wcscmp( raw, L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" ),
        "SHA256(\"abc\") got %s\n", wine_dbgstr_w( raw ) );
    WindowsDeleteString( hex );

    hr = IHashAlgorithmProvider_CreateHash( hash_prov, &hash );
    ok( hr == S_OK && hash != NULL, "CreateHash hr %#lx\n", hr );
    hr = IHashComputation_Append( hash, data_buf );
    ok( hr == S_OK, "Append hr %#lx\n", hr );
    hr = IHashComputation_GetValueAndReset( hash, &digest2 );
    ok( hr == S_OK, "GetValueAndReset hr %#lx\n", hr );
    ICryptographicBufferStatics_Compare( buf_statics, digest, digest2, &valid );
    ok( valid == TRUE, "streaming hash mismatch\n" );
    IBuffer_Release( digest2 );
    IBuffer_Release( digest );
    IHashComputation_Release( hash );
    IHashAlgorithmProvider_Release( hash_prov );

    /* CryptographicEngine */
    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_CryptographicEngine,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_CryptographicEngine ), &cls );
    hr = RoGetActivationFactory( cls, &IID_ICryptographicEngineStatics, (void **)&engine );
    ok( hr == S_OK, "CryptographicEngine got %#lx\n", hr );
    hr = ICryptographicEngineStatics_QueryInterface( engine, &IID_ICryptographicEngineStatics2, (void **)&engine2 );
    ok( hr == S_OK, "CryptographicEngineStatics2 got %#lx\n", hr );
    WindowsDeleteString( cls );

    /* HMAC_SHA256 */
    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmNames,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmNames ), &cls );
    RoGetActivationFactory( cls, &IID_IMacAlgorithmNamesStatics, (void **)&mac_names );
    WindowsDeleteString( cls );
    IMacAlgorithmNamesStatics_get_HmacSha256( mac_names, &alg );
    IMacAlgorithmNamesStatics_Release( mac_names );

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmProvider,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_MacAlgorithmProvider ), &cls );
    RoGetActivationFactory( cls, &IID_IMacAlgorithmProviderStatics, (void **)&mac_prov_statics );
    WindowsDeleteString( cls );
    hr = IMacAlgorithmProviderStatics_OpenAlgorithm( mac_prov_statics, alg, &mac_prov );
    ok( hr == S_OK, "Mac OpenAlgorithm hr %#lx\n", hr );
    WindowsDeleteString( alg );
    IMacAlgorithmProviderStatics_Release( mac_prov_statics );

    hr = IMacAlgorithmProvider_CreateKey( mac_prov, data_buf, &key );
    ok( hr == S_OK, "Mac CreateKey hr %#lx\n", hr );
    hr = ICryptographicEngineStatics_Sign( engine, key, data_buf, &sig );
    ok( hr == S_OK, "HMAC Sign hr %#lx\n", hr );
    hr = ICryptographicEngineStatics_VerifySignature( engine, key, data_buf, sig, &valid );
    ok( hr == S_OK && valid == TRUE, "HMAC VerifySignature hr %#lx valid %u\n", hr, valid );
    IBuffer_Release( sig );
    ICryptographicKey_Release( key );
    IMacAlgorithmProvider_Release( mac_prov );

    /* Symmetric AES_CBC_PKCS7 + AES_GCM */
    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_SymmetricAlgorithmNames,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_SymmetricAlgorithmNames ), &cls );
    RoGetActivationFactory( cls, &IID_ISymmetricAlgorithmNamesStatics, (void **)&sym_names );
    WindowsDeleteString( cls );
    ISymmetricAlgorithmNamesStatics_get_AesCbcPkcs7( sym_names, &alg );

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_SymmetricKeyAlgorithmProvider,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_SymmetricKeyAlgorithmProvider ), &cls );
    RoGetActivationFactory( cls, &IID_ISymmetricKeyAlgorithmProviderStatics, (void **)&sym_prov_statics );
    WindowsDeleteString( cls );

    hr = ISymmetricKeyAlgorithmProviderStatics_OpenAlgorithm( sym_prov_statics, alg, &sym_prov );
    ok( hr == S_OK, "AES_CBC_PKCS7 OpenAlgorithm hr %#lx\n", hr );
    WindowsDeleteString( alg );
    {
        BYTE raw_key[16] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 };
        BYTE raw_iv[16] = { 16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1 };
        IBuffer *kbuf = NULL, *ivbuf = NULL;
        ICryptographicBufferStatics_CreateFromByteArray( buf_statics, 16, raw_key, &kbuf );
        ICryptographicBufferStatics_CreateFromByteArray( buf_statics, 16, raw_iv, &ivbuf );
        hr = ISymmetricKeyAlgorithmProvider_CreateSymmetricKey( sym_prov, kbuf, &key );
        ok( hr == S_OK, "CreateSymmetricKey hr %#lx\n", hr );
        hr = ICryptographicEngineStatics_Encrypt( engine, key, data_buf, ivbuf, &ct );
        ok( hr == S_OK, "AES Encrypt hr %#lx\n", hr );
        hr = ICryptographicEngineStatics_Decrypt( engine, key, ct, ivbuf, &pt );
        ok( hr == S_OK, "AES Decrypt hr %#lx\n", hr );
        ICryptographicBufferStatics_Compare( buf_statics, data_buf, pt, &valid );
        ok( valid == TRUE, "AES roundtrip mismatch\n" );
        IBuffer_Release( pt );
        IBuffer_Release( ct );
        ICryptographicKey_Release( key );
        IBuffer_Release( ivbuf );
        IBuffer_Release( kbuf );
    }
    ISymmetricKeyAlgorithmProvider_Release( sym_prov );
    ISymmetricKeyAlgorithmProviderStatics_Release( sym_prov_statics );
    ISymmetricAlgorithmNamesStatics_Release( sym_names );

    /* Asymmetric ECDSA_P256_SHA256: KeyGen -> ExportPublicKey (X509) -> ImportPublicKey -> Sign -> Verify */
    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricAlgorithmNames,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricAlgorithmNames ), &cls );
    RoGetActivationFactory( cls, &IID_IAsymmetricAlgorithmNamesStatics, (void **)&asym_names );
    WindowsDeleteString( cls );
    IAsymmetricAlgorithmNamesStatics_get_EcdsaP256Sha256( asym_names, &alg );
    IAsymmetricAlgorithmNamesStatics_Release( asym_names );

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricKeyAlgorithmProvider,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_AsymmetricKeyAlgorithmProvider ), &cls );
    RoGetActivationFactory( cls, &IID_IAsymmetricKeyAlgorithmProviderStatics, (void **)&asym_prov_statics );
    WindowsDeleteString( cls );
    hr = IAsymmetricKeyAlgorithmProviderStatics_OpenAlgorithm( asym_prov_statics, alg, &asym_prov );
    ok( hr == S_OK, "ECDSA OpenAlgorithm hr %#lx\n", hr );
    WindowsDeleteString( alg );
    IAsymmetricKeyAlgorithmProviderStatics_Release( asym_prov_statics );

    hr = IAsymmetricKeyAlgorithmProvider_CreateKeyPair( asym_prov, 256, &key );
    ok( hr == S_OK, "ECDSA CreateKeyPair hr %#lx\n", hr );
    if (SUCCEEDED(hr))
    {
        hr = ICryptographicKey_ExportDefaultPublicKeyBlobType( key, &pub_blob );
        ok( hr == S_OK && pub_blob != NULL, "ExportPublicKey(X509) hr %#lx\n", hr );
        hr = IAsymmetricKeyAlgorithmProvider_ImportDefaultPublicKeyBlob( asym_prov, pub_blob, &pub_key );
        ok( hr == S_OK && pub_key != NULL, "ImportPublicKey(X509) hr %#lx\n", hr );
        hr = ICryptographicEngineStatics_Sign( engine, key, data_buf, &sig );
        ok( hr == S_OK && sig != NULL, "ECDSA Sign hr %#lx\n", hr );
        if (SUCCEEDED(hr) && pub_key)
        {
            hr = ICryptographicEngineStatics_VerifySignature( engine, pub_key, data_buf, sig, &valid );
            ok( hr == S_OK && valid == TRUE, "ECDSA VerifySignature hr %#lx valid %u\n", hr, valid );
        }
        if (sig) IBuffer_Release( sig );
        if (pub_key) ICryptographicKey_Release( pub_key );
        if (pub_blob) IBuffer_Release( pub_blob );
        ICryptographicKey_Release( key );
    }
    IAsymmetricKeyAlgorithmProvider_Release( asym_prov );

    /* PBKDF2_SHA256 */
    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmNames,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmNames ), &cls );
    RoGetActivationFactory( cls, &IID_IKeyDerivationAlgorithmNamesStatics, (void **)&kdf_names );
    WindowsDeleteString( cls );
    IKeyDerivationAlgorithmNamesStatics_get_Pbkdf2Sha256( kdf_names, &alg );
    IKeyDerivationAlgorithmNamesStatics_Release( kdf_names );

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmProvider,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationAlgorithmProvider ), &cls );
    RoGetActivationFactory( cls, &IID_IKeyDerivationAlgorithmProviderStatics, (void **)&kdf_prov_statics );
    WindowsDeleteString( cls );
    hr = IKeyDerivationAlgorithmProviderStatics_OpenAlgorithm( kdf_prov_statics, alg, &kdf_prov );
    ok( hr == S_OK, "PBKDF2 OpenAlgorithm hr %#lx\n", hr );
    WindowsDeleteString( alg );
    IKeyDerivationAlgorithmProviderStatics_Release( kdf_prov_statics );

    WindowsCreateString( RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationParameters,
                         wcslen( RuntimeClass_Windows_Security_Cryptography_Core_KeyDerivationParameters ), &cls );
    RoGetActivationFactory( cls, &IID_IKeyDerivationParametersStatics, (void **)&kdf_param_statics );
    WindowsDeleteString( cls );
    hr = IKeyDerivationParametersStatics_BuildForPbkdf2( kdf_param_statics, data_buf, 1000, &kdf_params );
    ok( hr == S_OK, "BuildForPbkdf2 hr %#lx\n", hr );
    IKeyDerivationParametersStatics_Release( kdf_param_statics );

    hr = IKeyDerivationAlgorithmProvider_CreateKey( kdf_prov, data_buf, &key );
    ok( hr == S_OK, "KDF CreateKey hr %#lx\n", hr );
    hr = ICryptographicEngineStatics_DeriveKeyMaterial( engine, key, kdf_params, 32, &ct );
    ok( hr == S_OK && ct != NULL, "DeriveKeyMaterial hr %#lx\n", hr );
    if (ct)
    {
        IBuffer_get_Length( ct, &len );
        ok( len == 32, "derived len %u\n", len );
        IBuffer_Release( ct );
    }
    ICryptographicKey_Release( key );
    IKeyDerivationParameters_Release( kdf_params );
    IKeyDerivationAlgorithmProvider_Release( kdf_prov );

    ICryptographicEngineStatics2_Release( engine2 );
    ICryptographicEngineStatics_Release( engine );
    IBuffer_Release( data_buf );
    ICryptographicBufferStatics_Release( buf_statics );
}

START_TEST(crypto)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_CryptobufferStatics();
    test_Credentials_Statics();
    test_Core_Crypto();

    RoUninitialize();
}
