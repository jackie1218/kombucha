/*
 * Copyright (C) 2025 Mohamad Al-Jaf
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
#include "objbase.h"

#include "roapi.h"

#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System_Profile
#include "windows.system.profile.h"

#include "robuffer.h"

#include "wine/test.h"

#define check_interface( obj, iid, supported ) check_interface_( __LINE__, obj, iid, supported )
static void check_interface_( unsigned int line, void *obj, const IID *iid, BOOL supported )
{
    IUnknown *iface = obj;
    IUnknown *unk;
    HRESULT hr;

    hr = IUnknown_QueryInterface( iface, iid, (void **)&unk );
    ok_(__FILE__, line)( hr == S_OK || (!supported && hr == E_NOINTERFACE), "got hr %#lx.\n", hr );
    if (SUCCEEDED(hr))
        IUnknown_Release( unk );
}

static void test_SystemIdentification_Statics(void)
{
    static const WCHAR *system_id_statics_name = L"Windows.System.Profile.SystemIdentification";
    ISystemIdentificationStatics *system_id_statics = (void *)0xdeadbeef;
    ISystemIdentificationInfo *system_id_info = (void *)0xdeadbeef;
    SystemIdentificationSource system_id_source = 0xdeadbeef;
    IBufferByteAccess *byte_access = (void *)0xdeadbeef;
    IActivationFactory *factory = (void *)0xdeadbeef;
    IBuffer *system_id_buffer2 = (void *)0xdeadbeef;
    IBuffer *system_id_buffer = (void *)0xdeadbeef;
    BYTE *system_id = (void *)0xdeadbeef;
    HSTRING str = NULL;
    UINT32 capacity;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( system_id_statics_name, wcslen( system_id_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( system_id_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE );
    check_interface( factory, &IID_IInspectable, TRUE );
    check_interface( factory, &IID_IAgileObject, FALSE );

    hr = IActivationFactory_QueryInterface( factory, &IID_ISystemIdentificationStatics, (void **)&system_id_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = ISystemIdentificationStatics_GetSystemIdForPublisher( system_id_statics, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = ISystemIdentificationStatics_GetSystemIdForPublisher( system_id_statics, &system_id_info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( system_id_info, &IID_IAgileObject, FALSE );

    hr = ISystemIdentificationInfo_get_Source( system_id_info, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = ISystemIdentificationInfo_get_Source( system_id_info, &system_id_source );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( system_id_source == SystemIdentificationSource_Tpm ||
        system_id_source == SystemIdentificationSource_Uefi ||
        system_id_source == SystemIdentificationSource_Registry,
        "ISystemIdentificationInfo_get_Source returned %u.\n", system_id_source );
    check_interface( system_id_info, &IID_IMarshal, TRUE );

    hr = ISystemIdentificationInfo_get_Id( system_id_info, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = ISystemIdentificationInfo_get_Id( system_id_info, &system_id_buffer );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = ISystemIdentificationInfo_get_Id( system_id_info, &system_id_buffer2 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ref = IBuffer_Release( system_id_buffer2 );
    todo_wine
    ok( ref == 3, "got ref %ld.\n", ref );

    hr = IBuffer_get_Capacity( system_id_buffer, &capacity );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( capacity == 32, "got capacity %u.\n", capacity );
    hr = IBuffer_QueryInterface( system_id_buffer, &IID_IBufferByteAccess, (void **)&byte_access );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IBufferByteAccess_Buffer( byte_access, &system_id );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    if (capacity)
    {
        BOOL empty_id = TRUE;

        for ( UINT32 i = 0; i < capacity; i++ )
        {
            if (system_id[i] != 0)
            {
                empty_id = FALSE;
                break;
            }
        }

        ok( !empty_id, "got empty system_id.\n" );
    }
    /* Verify determinism of Publisher ID and distinctness from User ID */
    {
        BYTE pub_bytes[32], pub2_bytes[32], user_bytes[32];
        ISystemIdentificationInfo *pub2 = NULL, *user_info = NULL;
        IBuffer *b2 = NULL, *bu = NULL;
        IBufferByteAccess *ba2 = NULL, *bau = NULL;
        BYTE *p2 = NULL, *pu = NULL;
        UINT32 len2 = 0, lenu = 0;
        SystemIdentificationSource usrc = 0;

        memcpy( pub_bytes, system_id, 32 );

        hr = ISystemIdentificationStatics_GetSystemIdForPublisher( system_id_statics, &pub2 );
        ok( hr == S_OK && pub2 != NULL, "2nd GetSystemIdForPublisher hr %#lx\n", hr );
        hr = ISystemIdentificationInfo_get_Id( pub2, &b2 );
        ok( hr == S_OK, "got hr %#lx\n", hr );
        hr = IBuffer_get_Length( b2, &len2 );
        ok( hr == S_OK && len2 == 32, "got hr %#lx len %u\n", hr, len2 );
        hr = IBuffer_QueryInterface( b2, &IID_IBufferByteAccess, (void **)&ba2 );
        ok( hr == S_OK, "got hr %#lx\n", hr );
        hr = IBufferByteAccess_Buffer( ba2, &p2 );
        ok( hr == S_OK, "got hr %#lx\n", hr );
        memcpy( pub2_bytes, p2, 32 );
        ok( !memcmp( pub_bytes, pub2_bytes, 32 ), "GetSystemIdForPublisher not deterministic!\n" );
        IBufferByteAccess_Release( ba2 );
        IBuffer_Release( b2 );
        ISystemIdentificationInfo_Release( pub2 );

        hr = ISystemIdentificationStatics_GetSystemIdForUser( system_id_statics, NULL, NULL );
        ok( hr == E_INVALIDARG, "GetSystemIdForUser(NULL, NULL) got hr %#lx\n", hr );

        hr = ISystemIdentificationStatics_GetSystemIdForUser( system_id_statics, NULL, &user_info );
        ok( hr == S_OK && user_info != NULL, "GetSystemIdForUser(NULL) hr %#lx\n", hr );
        hr = ISystemIdentificationInfo_get_Source( user_info, &usrc );
        ok( hr == S_OK && usrc != SystemIdentificationSource_None, "user source hr %#lx src %u\n", hr, usrc );
        hr = ISystemIdentificationInfo_get_Id( user_info, &bu );
        ok( hr == S_OK, "got hr %#lx\n", hr );
        hr = IBuffer_get_Length( bu, &lenu );
        ok( hr == S_OK && lenu == 32, "user id len hr %#lx len %u\n", hr, lenu );
        hr = IBuffer_QueryInterface( bu, &IID_IBufferByteAccess, (void **)&bau );
        ok( hr == S_OK, "got hr %#lx\n", hr );
        hr = IBufferByteAccess_Buffer( bau, &pu );
        ok( hr == S_OK, "got hr %#lx\n", hr );
        memcpy( user_bytes, pu, 32 );
        ok( memcmp( pub_bytes, user_bytes, 32 ) != 0, "User ID should differ from Publisher ID!\n" );
        IBufferByteAccess_Release( bau );
        IBuffer_Release( bu );
        ISystemIdentificationInfo_Release( user_info );
    }
    ref = IBufferByteAccess_Release( byte_access );
    todo_wine
    ok( ref == 3, "got ref %ld.\n", ref );
    ref = IBuffer_Release( system_id_buffer );
    todo_wine
    ok( ref == 2, "got ref %ld.\n", ref );

    ref = ISystemIdentificationInfo_Release( system_id_info );
    ok( ref == 0, "got ref %ld.\n", ref );
    ref = ISystemIdentificationStatics_Release( system_id_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_HardwareIdentification(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_System_Profile_HardwareIdentification;
    static const BYTE expected_types[16] = { 1,2,3,4,5,7,8,9, 1,2,3,4,5,7,8,9 };
    IHardwareIdentificationStatics *hw_statics = NULL;
    IActivationFactory *factory = NULL;
    IHardwareToken *token = NULL;
    IBuffer *id_buf = NULL, *sig_buf = NULL, *cert_buf = NULL;
    IBufferByteAccess *access = NULL;
    BYTE *bytes = NULL;
    UINT32 len = 0, i;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken(hr == REGDB_E_CLASSNOTREG), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s not registered.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    hr = IActivationFactory_QueryInterface( factory, &IID_IHardwareIdentificationStatics, (void **)&hw_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IHardwareIdentificationStatics_GetPackageSpecificToken( hw_statics, NULL, NULL );
    ok( hr == E_INVALIDARG, "GetPackageSpecificToken(NULL, NULL) got hr %#lx.\n", hr );

    hr = IHardwareIdentificationStatics_GetPackageSpecificToken( hw_statics, NULL, &token );
    ok( hr == S_OK && token != NULL, "GetPackageSpecificToken hr %#lx.\n", hr );
    check_interface( token, &IID_IMarshal, TRUE );

    hr = IHardwareToken_get_Id( token, &id_buf );
    ok( hr == S_OK && id_buf != NULL, "get_Id hr %#lx.\n", hr );
    hr = IBuffer_get_Length( id_buf, &len );
    ok( hr == S_OK && len == 64, "ASHWID length hr %#lx len %u.\n", hr, len );

    hr = IBuffer_QueryInterface( id_buf, &IID_IBufferByteAccess, (void **)&access );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IBufferByteAccess_Buffer( access, &bytes );
    ok( hr == S_OK && bytes != NULL, "got hr %#lx.\n", hr );

    for (i = 0; i < 16; i++)
    {
        ok( bytes[i * 4 + 0] == expected_types[i], "record %u: type_id %u != %u\n",
            i, bytes[i * 4 + 0], expected_types[i] );
        ok( bytes[i * 4 + 1] == 0x00, "record %u: reserved_hi %#x != 0\n",
            i, bytes[i * 4 + 1] );
    }

    hr = IHardwareToken_get_Signature( token, &sig_buf );
    ok( hr == S_OK, "get_Signature hr %#lx.\n", hr );
    if (sig_buf) IBuffer_Release( sig_buf );
    hr = IHardwareToken_get_Certificate( token, &cert_buf );
    ok( hr == S_OK, "get_Certificate hr %#lx.\n", hr );
    if (cert_buf) IBuffer_Release( cert_buf );

    IBufferByteAccess_Release( access );
    IBuffer_Release( id_buf );
    IHardwareToken_Release( token );
    IHardwareIdentificationStatics_Release( hw_statics );
    IActivationFactory_Release( factory );
}

START_TEST(systemid)
{
    HRESULT hr;

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    test_SystemIdentification_Statics();
    test_HardwareIdentification();

    RoUninitialize();
}
