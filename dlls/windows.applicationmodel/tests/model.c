/*
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_Management_Deployment
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_System
#include "windows.applicationmodel.h"
#include "windows.management.deployment.h"

#include "wine/test.h"
#include "winrt_test.h"

#define DEFINE_ASYNC_COMPLETED_HANDLER( name, iface_type, async_type )                              \
    struct name                                                                                     \
    {                                                                                               \
        iface_type iface_type##_iface;                                                              \
        LONG refcount;                                                                              \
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
        return InterlockedIncrement( &impl->refcount );                                             \
    }                                                                                               \
                                                                                                    \
    static ULONG WINAPI name##_Release( iface_type *iface )                                         \
    {                                                                                               \
        struct name *impl = CONTAINING_RECORD( iface, struct name, iface_type##_iface );            \
        ULONG ref = InterlockedDecrement( &impl->refcount );                                        \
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
        impl->refcount = 1;                                                                         \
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

#define check_interface( a, b, c, d ) check_interface_( __LINE__, a, b, c, d )
static HRESULT check_interface_( unsigned int line, void *iface, REFIID iid, BOOL supported, BOOL is_broken )
{
    HRESULT hr, expected_hr, broken_hr;
    IUnknown *unknown = iface, *out;

    if (supported)
    {
        expected_hr = S_OK;
        broken_hr = E_NOINTERFACE;
    }
    else
    {
        expected_hr = E_NOINTERFACE;
        broken_hr = S_OK;
    }

    hr = IUnknown_QueryInterface( unknown, iid, (void **)&out );
    ok_(__FILE__, line)( hr == expected_hr || broken( is_broken && hr == broken_hr ),
                         "Got unexpected hr %#lx, expected %#lx.\n", hr, expected_hr );
    if (SUCCEEDED( hr ))
        IUnknown_Release( out );
    return hr;
}

static void load_resource( const WCHAR *name, const WCHAR *type, const WCHAR *filename )
{
    DWORD written;
    HANDLE file;
    HRSRC res;
    void *ptr;

    file = CreateFileW( filename, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0 );
    ok( file != INVALID_HANDLE_VALUE, "failed to create %s, error %lu\n", debugstr_w(filename), GetLastError() );

    res = FindResourceW( NULL, name, type );
    ok( res != 0, "couldn't find resource\n" );
    ptr = LockResource( LoadResource( GetModuleHandleW( NULL ), res ) );
    WriteFile( file, ptr, SizeofResource( GetModuleHandleW( NULL ), res ), &written, NULL );
    ok( written == SizeofResource( GetModuleHandleW( NULL ), res ), "couldn't write resource\n" );
    CloseHandle( file );
}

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
    if (expect_status < 4) todo_wine_if(FAILED(expect_hr)) ok_(__FILE__, line)( async_hr == expect_hr, "got error %#lx\n", async_hr );
    else ok_(__FILE__, line)( async_hr == E_ILLEGAL_METHOD_CALL, "got error %#lx\n", async_hr );

    IAsyncInfo_Release( async_info );
}

DEFINE_ASYNC_COMPLETED_HANDLER( async_deployment_result_handler, IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress,
                                IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress )
DEFINE_ASYNC_COMPLETED_HANDLER( async_applist_handler, IAsyncOperationCompletedHandler_IVectorView_AppListEntry,
                                IAsyncOperation_IVectorView_AppListEntry )
DEFINE_ASYNC_COMPLETED_HANDLER( async_boolean_handler, IAsyncOperationCompletedHandler_boolean, IAsyncOperation_boolean )

static HRESULT uri_create( const WCHAR *uri, IUriRuntimeClass **out )
{
    static const WCHAR *statics_name = RuntimeClass_Windows_Foundation_Uri;
    IUriRuntimeClassFactory *uri_factory;
    IActivationFactory *activation;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( statics_name, wcslen( statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&activation );
    WindowsDeleteString( str );

    hr = IActivationFactory_QueryInterface( activation, &IID_IUriRuntimeClassFactory, (void **)&uri_factory );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IActivationFactory_Release( activation );

    hr = WindowsCreateString( uri, wcslen( uri ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IUriRuntimeClassFactory_CreateUri( uri_factory, str, out );
    WindowsDeleteString( str );

    IUriRuntimeClassFactory_Release( uri_factory );
    return hr;
}

static HRESULT test_register_package( IPackageManager *manager, IPackage **out )
{
    static const WCHAR app_model_unlock[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\AppModelUnlock";
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *operation;
    DWORD size, old_value = 0, new_value = 1;
    WCHAR temp[MAX_PATH], path[MAX_PATH + 7];
    IStorageFolder *storage_folder;
    HSTRING str, name, publisher;
    IIterable_Package *packages;
    IStorageItem *storage_item;
    IDeploymentResult *result;
    IIterator_Package *iter;
    IUriRuntimeClass *uri;
    HRESULT hr, async_hr;
    IPackage *package;
    const WCHAR *buf;
    UINT res, len;
    HKEY hkey;

    GetTempPathW( ARRAY_SIZE(temp), temp );
    GetTempFileNameW( temp, L"winetest-winrt", 0, temp );
    DeleteFileW( temp );
    CreateDirectoryW( temp, NULL );

    swprintf( path, MAX_PATH, L"%s\\%s", temp, L"application.exe" );
    load_resource( L"application.exe", L"TESTDLL", path );
    swprintf( path, MAX_PATH, L"%s\\%s", temp, L"appxmanifest.xml" );
    load_resource( L"appxmanifest.xml", (const WCHAR *)RT_RCDATA, path );

    swprintf( path, MAX_PATH, L"file://%s\\%s", temp, L"appxmanifest.xml" );
    hr = uri_create( path, &uri );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    res = RegGetValueW( HKEY_LOCAL_MACHINE, app_model_unlock, L"AllowDevelopmentWithoutDevLicense", RRF_RT_DWORD, NULL,
                        (BYTE *)&old_value, &size );
    if (res) old_value = 0xdeadbeef;

    res = RegCreateKeyExW( HKEY_LOCAL_MACHINE, app_model_unlock, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hkey, NULL );
    ok( !res, "RegCreateKeyExW failed, res %#x\n", res );
    res = RegSetValueExW( hkey, L"AllowDevelopmentWithoutDevLicense", 0, REG_DWORD, (const BYTE *)&new_value, sizeof(new_value) );
    ok( !res, "RegCreateKeyExW failed, res %#x\n", res );

    /* DeploymentOptions_DevelopmentMode is invalid for AddPackageAsync */
    hr = IPackageManager_AddPackageAsync( manager, uri, NULL, DeploymentOptions_DevelopmentMode, &operation );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );

    hr = IPackageManager_RegisterPackageAsync( manager, uri, NULL, DeploymentOptions_DevelopmentMode, &operation );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( operation != NULL, "got operation %p\n", operation );
    IUriRuntimeClass_Release( uri );

    res = await_IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress( operation, 5000 );
    ok( res == 0, "await_IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress returned %#x\n", res );

    hr = IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_GetResults( operation, &result );
    ok( hr == S_OK, "GetResults returned %#lx\n", hr );
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_Release( operation );

    if (old_value != 0xdeadbeef)
    {
        res = RegSetValueExW( hkey, L"AllowDevelopmentWithoutDevLicense", 0, REG_DWORD, (const BYTE *)&old_value, sizeof(old_value) );
        ok( !res, "RegCreateKeyExW failed, res %#x\n", res );
    }

    RegCloseKey( hkey );

    hr = IDeploymentResult_get_ExtendedErrorCode( result, &async_hr );
    ok( hr == S_OK, "get_ExtendedErrorCode returned %#lx\n", hr );
    ok( async_hr == S_OK || broken( async_hr == 0x80073cff ) /* 32-bit missing license */ ||
        broken( async_hr == 0x80080204 ) /* W8 */ || broken( async_hr == 0x8004264b ) /* w1064v1507 */,
        "got error %#lx\n", async_hr );

    if (FAILED(async_hr))
    {
        win_skip("Failed to register package, skipping tests\n");
        hr = IDeploymentResult_get_ErrorText( result, &str );
        ok( hr == S_OK, "get_ExtendedErrorCode returned %#lx\n", hr );
        trace( "got error %s\n", debugstr_hstring(str) );
        IDeploymentResult_Release( result );
        return async_hr;
    }

    IDeploymentResult_Release( result );

    hr = WindowsCreateString( L"WineTest", wcslen( L"WineTest" ), &name );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = WindowsCreateString( L"CN=Wine, O=The Wine Project, C=US", wcslen( L"CN=Wine, O=The Wine Project, C=US" ), &publisher );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IPackageManager_FindPackagesByNamePublisher( manager, name, publisher, &packages );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    WindowsDeleteString( name );
    WindowsDeleteString( publisher );

    hr = IIterable_Package_First( packages, &iter );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IIterable_Package_Release( packages );

    hr = IIterator_Package_get_Current( iter, &package );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IIterator_Package_Release( iter );

    hr = IPackage_get_InstalledLocation( package, &storage_folder );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IStorageFolder_QueryInterface( storage_folder, &IID_IStorageItem, (void **)&storage_item );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IStorageFolder_Release( storage_folder );

    hr = IStorageItem_get_Path( storage_item, &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IStorageItem_Release( storage_item );

    buf = WindowsGetStringRawBuffer( str, &len );
    ok( !wcscmp( temp, buf ), "got path %s.\n", debugstr_hstring( str ) );
    WindowsDeleteString( str );

    *out = package;
    return S_OK;
}

static void test_remove_package( IPackageManager *manager, IPackage *package )
{
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *operation;
    IDeploymentResult *result;
    HRESULT hr, async_hr;
    IPackageId *id;
    HSTRING name;
    UINT res;

    hr = IPackage_get_Id( package, &id );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IPackageId_get_FullName( id, &name );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IPackageId_Release( id );

    hr = IPackageManager_RemovePackageAsync( manager, name, &operation );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( operation != NULL, "got operation %p\n", operation );

    res = await_IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress( operation, 5000 );
    ok( res == 0, "await_IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress returned %#x\n", res );
    check_async_info( operation, Completed, S_OK );

    hr = IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_GetResults( operation, &result );
    ok( hr == S_OK, "GetResults returned %#lx\n", hr );
    hr = IDeploymentResult_get_ExtendedErrorCode( result, &async_hr );
    ok( hr == S_OK, "get_ExtendedErrorCode returned %#lx\n", hr );
    ok( async_hr == S_OK, "got error %#lx\n", async_hr );
    IDeploymentResult_Release( result );

    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_Release( operation );
}

static void test_execute_package( IPackage *package )
{
    IAsyncOperation_IVectorView_AppListEntry *async_list;
    IAsyncOperation_boolean *async_launch;
    IVectorView_AppListEntry *list;
    IAppListEntry *app_entry;
    IPackage3 *package3;
    boolean launched;
    HRESULT hr;
    UINT res;

    if (!winrt_test_init()) return;

    hr = IPackage_QueryInterface( package, &IID_IPackage3, (void **)&package3 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IPackage3_GetAppListEntriesAsync( package3, &async_list );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    res = await_IAsyncOperation_IVectorView_AppListEntry( async_list, 5000 );
    ok( res == 0, "await_IAsyncOperation_IVectorView_AppListEntry returned %#x.\n", res );
    check_async_info( async_list, Completed, S_OK );
    hr = IAsyncOperation_IVectorView_AppListEntry_GetResults( async_list, &list );
    ok( hr == S_OK, "GetResults returned %#lx\n", hr );
    IAsyncOperation_IVectorView_AppListEntry_Release( async_list );

    hr = IVectorView_AppListEntry_GetAt( list, 0, &app_entry );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    IVectorView_AppListEntry_Release( list );

    IPackage3_Release( package3 );


    hr = IAppListEntry_LaunchAsync( app_entry, &async_launch );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    res = await_IAsyncOperation_boolean( async_launch, 5000 );
    ok( res == 0, "await_IAsyncOperation_boolean returned %#x.\n", res );
    check_async_info( async_launch, Completed, S_OK );

    hr = IAsyncOperation_boolean_GetResults( async_launch, &launched );
    ok( hr == S_OK, "GetResults returned %#lx\n", hr );
    ok( launched == TRUE, "got launched %u.\n", launched );

    IAppListEntry_Release( app_entry );

    winrt_test_exit();
}

static void test_PackageManager(void)
{
    static const WCHAR *statics_name = RuntimeClass_Windows_Management_Deployment_PackageManager;
    IStorageFolder *storage_folder;
    IStorageItem *storage_item;
    IActivationFactory *factory;
    IIterable_Package *packages;
    IInspectable *inspectable;
    IPackageManager2 *manager2;
    IPackageManager *manager;
    IIterator_Package *iter;
    IPackage *package;
    HSTRING str, str2;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( statics_name, wcslen( statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE, FALSE );
    check_interface( factory, &IID_IInspectable, TRUE, FALSE );

    hr = IActivationFactory_ActivateInstance( factory, &inspectable );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    check_interface( inspectable, &IID_IUnknown, TRUE, FALSE );
    check_interface( inspectable, &IID_IInspectable, TRUE, FALSE );
    check_interface( inspectable, &IID_IAgileObject, TRUE, FALSE );

    hr = IInspectable_QueryInterface( inspectable, &IID_IPackageManager, (void **)&manager );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IPackageManager_FindPackagesByNamePublisher( manager, NULL, NULL, &packages );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = WindowsCreateString( L"Wine", wcslen( L"Wine" ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IPackageManager_FindPackagesByNamePublisher( manager, str, NULL, &packages );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = WindowsCreateString( L"The Wine Project", wcslen( L"The Wine Project" ), &str2 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IPackageManager_FindPackagesByNamePublisher( manager, NULL, str2, &packages );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    hr = IPackageManager_FindPackagesByNamePublisher( manager, str, str2, &packages );
    ok( hr == S_OK || broken(hr == E_ACCESSDENIED) /* Requires admin privileges */, "got hr %#lx.\n", hr );
    if (hr == S_OK) IIterable_Package_Release( packages );
    WindowsDeleteString( str );
    WindowsDeleteString( str2 );

    hr = IPackageManager_QueryInterface( manager, &IID_IPackageManager2, (void **)&manager2 );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IPackageManager2_FindPackagesWithPackageTypes( manager2, 1, &packages );
    ok( hr == S_OK || broken(hr == E_ACCESSDENIED) /* Requires admin privileges */, "got hr %#lx.\n", hr );
    if (hr == S_OK) IIterable_Package_Release( packages );

    ref = IPackageManager2_Release( manager2 );
    ok( ref == 2, "got ref %ld.\n", ref );

    hr = IPackageManager_FindPackages( manager, &packages );
    ok( hr == S_OK || broken(hr == E_ACCESSDENIED) /* w8adm */, "got hr %#lx.\n", hr );
    if (hr != S_OK)
    {
        win_skip("Unable to list packages, skipping package manager tests\n");
        goto skip_tests;
    }

    hr = IIterable_Package_First( packages, &iter );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    {
        boolean has_current = FALSE;
        hr = IIterator_Package_get_HasCurrent( iter, &has_current );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        if (has_current)
        {
            hr = IIterator_Package_get_Current( iter, &package );
            ok( hr == S_OK, "got hr %#lx.\n", hr );
            hr = IPackage_get_InstalledLocation( package, &storage_folder );
            ok( hr == S_OK, "got hr %#lx.\n", hr );
            hr = IStorageFolder_QueryInterface( storage_folder, &IID_IStorageItem, (void **)&storage_item );
            ok( hr == S_OK, "got hr %#lx.\n", hr );
            hr = IStorageItem_get_Path( storage_item, &str );
            ok( hr == S_OK, "got hr %#lx.\n", hr );
            WindowsDeleteString( str );
            ref = IStorageItem_Release( storage_item );
            ok( ref == 1, "got ref %ld.\n", ref );
            ref = IStorageFolder_Release( storage_folder );
            ok( !ref, "got ref %ld.\n", ref );
            IPackage_Release( package );
        }
    }
    ref = IIterator_Package_Release( iter );
    ok( !ref, "got ref %ld.\n", ref );
    ref = IIterable_Package_Release( packages );
    ok( !ref, "got ref %ld.\n", ref );

    if (SUCCEEDED(test_register_package( manager, &package )))
    {
        test_execute_package( package );
        test_remove_package( manager, package );
        IPackage_Release( package );
    }

skip_tests:
    ref = IPackageManager_Release( manager );
    ok( ref == 1, "got ref %ld.\n", ref );
    ref = IInspectable_Release( inspectable );
    ok( !ref, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_PackageStatics(void)
{
    static const WCHAR *package_statics_name = L"Windows.ApplicationModel.Package";
    IPackageStatics *package_statics;
    IActivationFactory *factory;
    IPackage *package;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( package_statics_name, wcslen( package_statics_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (hr == REGDB_E_CLASSNOTREG)
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( package_statics_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE, FALSE );
    check_interface( factory, &IID_IInspectable, TRUE, FALSE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IPackageStatics, (void **)&package_statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IPackageStatics_get_Current( package_statics, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    package = (IPackage *)0xdeadbeef;
    hr = IPackageStatics_get_Current( package_statics, &package );
    ok( hr == 0x80073d54, "got hr %#lx.\n", hr );
    ok( !package, "got package %p.\n", package );
    if (package) IPackage_Release( package );

    ref = IPackageStatics_Release( package_statics );
    ok( ref == 2, "got ref %ld.\n", ref );
    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_DesignMode(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_DesignMode;
    IDesignModeStatics *statics;
    IDesignModeStatics2 *statics2;
    IActivationFactory *factory;
    boolean enabled;
    HSTRING str;
    HRESULT hr;
    LONG ref;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE, FALSE );
    check_interface( factory, &IID_IInspectable, TRUE, FALSE );
    check_interface( factory, &IID_IAgileObject, TRUE, FALSE );
    check_interface( factory, &IID_IActivationFactory, TRUE, FALSE );
    check_interface( factory, &IID_IDesignModeStatics, TRUE, FALSE );
    check_interface( factory, &IID_IDesignModeStatics2, TRUE, TRUE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IDesignModeStatics, (void **)&statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    hr = IDesignModeStatics_get_DesignModeEnabled( statics, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
    enabled = TRUE;
    hr = IDesignModeStatics_get_DesignModeEnabled( statics, &enabled );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( enabled == FALSE, "got enabled %u.\n", enabled );
    IDesignModeStatics_Release( statics );

    hr = IActivationFactory_QueryInterface( factory, &IID_IDesignModeStatics2, (void **)&statics2 );
    ok( hr == S_OK || broken( hr == E_NOINTERFACE ), "got hr %#lx.\n", hr );
    if (SUCCEEDED( hr ))
    {
        hr = IDesignModeStatics2_get_DesignMode2Enabled( statics2, NULL );
        ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );
        enabled = TRUE;
        hr = IDesignModeStatics2_get_DesignMode2Enabled( statics2, &enabled );
        ok( hr == S_OK, "got hr %#lx.\n", hr );
        ok( enabled == FALSE, "got enabled %u.\n", enabled );
        IDesignModeStatics2_Release( statics2 );
    }

    ref = IActivationFactory_Release( factory );
    ok( ref == 1, "got ref %ld.\n", ref );
}

static void test_AppInfo_unpackaged(void)
{
    static const WCHAR *class_name = RuntimeClass_Windows_ApplicationModel_AppInfo;
    IAppInfoStatics *statics;
    IActivationFactory *factory;
    IAppInfo *info;
    HSTRING str, unknown_aumid;
    HRESULT hr;

    hr = WindowsCreateString( class_name, wcslen( class_name ), &str );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK || broken( hr == REGDB_E_CLASSNOTREG ), "got hr %#lx.\n", hr );
    if (FAILED( hr ))
    {
        win_skip( "%s runtimeclass not registered, skipping tests.\n", wine_dbgstr_w( class_name ) );
        return;
    }

    check_interface( factory, &IID_IUnknown, TRUE, FALSE );
    check_interface( factory, &IID_IInspectable, TRUE, FALSE );
    check_interface( factory, &IID_IAgileObject, TRUE, FALSE );
    check_interface( factory, &IID_IActivationFactory, TRUE, FALSE );
    check_interface( factory, &IID_IAppInfoStatics, TRUE, FALSE );

    hr = IActivationFactory_QueryInterface( factory, &IID_IAppInfoStatics, (void **)&statics );
    ok( hr == S_OK, "got hr %#lx.\n", hr );

    hr = IAppInfoStatics_get_Current( statics, NULL );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );

    info = (IAppInfo *)0xdeadbeef;
    hr = IAppInfoStatics_get_Current( statics, &info );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    ok( info == NULL, "expected NULL AppInfo when unpackaged, got %p.\n", info );
    if (info) IAppInfo_Release( info );

    hr = IAppInfoStatics_GetFromAppUserModelId( statics, NULL, &info );
    ok( hr == E_INVALIDARG, "got hr %#lx.\n", hr );

    hr = WindowsCreateString( L"NonExistent.Pkg_abcdefgh12345!App", 33, &unknown_aumid );
    ok( hr == S_OK, "got hr %#lx.\n", hr );
    info = (IAppInfo *)0xdeadbeef;
    hr = IAppInfoStatics_GetFromAppUserModelId( statics, unknown_aumid, &info );
    ok( hr == HRESULT_FROM_WIN32( ERROR_NOT_FOUND ), "got hr %#lx.\n", hr );
    ok( info == NULL, "got info %p.\n", info );
    WindowsDeleteString( unknown_aumid );

    IAppInfoStatics_Release( statics );
    IActivationFactory_Release( factory );
}

static void check_hstring_eq( HSTRING hs, const WCHAR *expected, const char *label )
{
    const WCHAR *buf = WindowsGetStringRawBuffer( hs, NULL );
    ok( buf && !wcscmp( buf, expected ), "%s: got %s, expected %s\n",
        label, wine_dbgstr_w( buf ), wine_dbgstr_w( expected ) );
}

static void test_packaged_child( const WCHAR *expected_dir )
{
    IPackageStatics *pkg_statics;
    IActivationFactory *factory;
    IPackage *pkg;
    IPackage2 *pkg2;
    IPackage3 *pkg3;
    IPackage4 *pkg4;
    IPackage5 *pkg5;
    IPackage6 *pkg6;
    IPackage7 *pkg7;
    IPackage8 *pkg8;
    IPackage9 *pkg9;
    IPackageId *pkg_id;
    IPackageIdWithMetadata *pkg_id_meta;
    IPackageStatus *status;
    IPackageStatus2 *status2;
    IStorageFolder *folder;
    IStorageItem *item;
    IVectorView_Package *deps;
    IUriRuntimeClass *logo;
    IAsyncOperation_boolean *verify_op;
    IAsyncOperation_StorageFile *file_op;
    IStorageFile *sfile;
    IAppInfoStatics *app_statics;
    IAppInfo *app_info, *app_info2;
    IAppDisplayInfo *disp_info;
    IAppInfo2 *ai2;
    IAppInfo3 *ai3;
    IAppInfo4 *ai4;
    PackageVersion ver;
    ProcessorArchitecture arch;
    PackageSignatureKind sig_kind;
    AppExecutionContext exec_ctx;
    DateTime installed_date;
    UINT32 count, ext_count;
    HSTRING *exts = NULL;
    boolean bval;
    HSTRING str, aumid;
    HRESULT hr;

    hr = WindowsCreateString( L"Windows.ApplicationModel.Package", 32, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IPackageStatics, (void **)&pkg_statics );
    WindowsDeleteString( str );
    ok( hr == S_OK, "got hr %#lx\n", hr );

    pkg = NULL;
    hr = IPackageStatics_get_Current( pkg_statics, &pkg );
    ok( hr == S_OK, "Package::Current failed hr %#lx\n", hr );
    ok( pkg != NULL, "Package::Current returned NULL\n" );
    if (!pkg)
    {
        IPackageStatics_Release( pkg_statics );
        return;
    }

    /* PackageId + PackageIdWithMetadata */
    hr = IPackage_get_Id( pkg, &pkg_id );
    ok( hr == S_OK && pkg_id != NULL, "get_Id hr %#lx\n", hr );

    hr = IPackageId_get_Name( pkg_id, &str );
    ok( hr == S_OK, "get_Name hr %#lx\n", hr );
    check_hstring_eq( str, L"Contoso.ModelTest", "Name" );
    WindowsDeleteString( str );

    hr = IPackageId_get_Publisher( pkg_id, &str );
    ok( hr == S_OK, "get_Publisher hr %#lx\n", hr );
    check_hstring_eq( str, L"CN=ContosoTest", "Publisher" );
    WindowsDeleteString( str );

    hr = IPackageId_get_PublisherId( pkg_id, &str );
    ok( hr == S_OK, "get_PublisherId hr %#lx\n", hr );
    ok( WindowsGetStringLen( str ) == 13, "expected 13-char PublisherId, got %s\n", debugstr_hstring( str ) );
    WindowsDeleteString( str );

    hr = IPackageId_get_Version( pkg_id, &ver );
    ok( hr == S_OK, "get_Version hr %#lx\n", hr );
    ok( ver.Major == 2 && ver.Minor == 3 && ver.Build == 4 && ver.Revision == 5,
        "got version %u.%u.%u.%u\n", ver.Major, ver.Minor, ver.Build, ver.Revision );

    hr = IPackageId_get_Architecture( pkg_id, &arch );
    ok( hr == S_OK, "get_Architecture hr %#lx\n", hr );
    ok( arch == ProcessorArchitecture_X64, "got arch %u\n", arch );

    hr = IPackageId_get_ResourceId( pkg_id, &str );
    ok( hr == S_OK, "get_ResourceId hr %#lx\n", hr );
    check_hstring_eq( str, L"", "ResourceId" );
    WindowsDeleteString( str );

    hr = IPackageId_get_FullName( pkg_id, &str );
    ok( hr == S_OK, "get_FullName hr %#lx\n", hr );
    ok( !wcsncmp( WindowsGetStringRawBuffer( str, NULL ), L"Contoso.ModelTest_2.3.4.5_x64__", 31 ),
        "unexpected FullName %s\n", debugstr_hstring( str ) );
    WindowsDeleteString( str );

    hr = IPackageId_get_FamilyName( pkg_id, &str );
    ok( hr == S_OK, "get_FamilyName hr %#lx\n", hr );
    ok( !wcsncmp( WindowsGetStringRawBuffer( str, NULL ), L"Contoso.ModelTest_", 18 ),
        "unexpected FamilyName %s\n", debugstr_hstring( str ) );
    WindowsDeleteString( str );

    hr = IPackageId_QueryInterface( pkg_id, &IID_IPackageIdWithMetadata, (void **)&pkg_id_meta );
    ok( hr == S_OK, "QI IPackageIdWithMetadata hr %#lx\n", hr );
    hr = IPackageIdWithMetadata_get_ProductId( pkg_id_meta, &str );
    ok( hr == S_OK, "get_ProductId hr %#lx\n", hr );
    check_hstring_eq( str, L"", "ProductId" );
    WindowsDeleteString( str );
    IPackageIdWithMetadata_Release( pkg_id_meta );
    IPackageId_Release( pkg_id );

    /* IPackage flags, Dependencies, InstalledLocation */
    hr = IPackage_get_IsFramework( pkg, &bval );
    ok( hr == S_OK && bval == FALSE, "IsFramework hr %#lx b %u\n", hr, bval );

    hr = IPackage_get_Dependencies( pkg, &deps );
    ok( hr == S_OK && deps != NULL, "get_Dependencies hr %#lx\n", hr );
    hr = IVectorView_Package_get_Size( deps, &count );
    ok( hr == S_OK && count == 0, "Dependencies size hr %#lx count %u\n", hr, count );
    IVectorView_Package_Release( deps );

    hr = IPackage_get_InstalledLocation( pkg, &folder );
    ok( hr == S_OK && folder != NULL, "get_InstalledLocation hr %#lx\n", hr );
    hr = IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item );
    ok( hr == S_OK, "QI IStorageItem hr %#lx\n", hr );
    hr = IStorageItem_get_Path( item, &str );
    ok( hr == S_OK, "InstalledLocation::Path hr %#lx\n", hr );
    ok( !wcsicmp( WindowsGetStringRawBuffer( str, NULL ), expected_dir ),
        "InstalledLocation path %s != %s\n", debugstr_hstring( str ), wine_dbgstr_w( expected_dir ) );
    WindowsDeleteString( str );
    IStorageItem_Release( item );

    /* StorageFolder::GetFileAsync on existing and missing files */
    hr = WindowsCreateString( L"Assets\\hello.txt", 16, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = IStorageFolder_GetFileAsync( folder, str, &file_op );
    WindowsDeleteString( str );
    ok( hr == S_OK && file_op != NULL, "GetFileAsync existing hr %#lx\n", hr );
    if (SUCCEEDED( hr ) && file_op)
    {
        hr = IAsyncOperation_StorageFile_GetResults( file_op, &sfile );
        ok( hr == S_OK && sfile != NULL, "GetFileAsync GetResults hr %#lx\n", hr );
        if (sfile) IStorageFile_Release( sfile );
        IAsyncOperation_StorageFile_Release( file_op );
    }

    hr = WindowsCreateString( L"Assets\\does_not_exist.txt", 25, &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = IStorageFolder_GetFileAsync( folder, str, &file_op );
    WindowsDeleteString( str );
    ok( hr == S_OK && file_op != NULL, "GetFileAsync missing hr %#lx\n", hr );
    if (SUCCEEDED( hr ) && file_op)
    {
        sfile = (IStorageFile *)0xdeadbeef;
        hr = IAsyncOperation_StorageFile_GetResults( file_op, &sfile );
        ok( hr == HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND ), "expected 0x80070002, got %#lx\n", hr );
        ok( sfile == NULL, "got sfile %p\n", sfile );
        IAsyncOperation_StorageFile_Release( file_op );
    }
    IStorageFolder_Release( folder );

    /* IPackage2 metadata */
    hr = IPackage_QueryInterface( pkg, &IID_IPackage2, (void **)&pkg2 );
    ok( hr == S_OK, "QI IPackage2 hr %#lx\n", hr );
    hr = IPackage2_get_DisplayName( pkg2, &str );
    ok( hr == S_OK, "DisplayName hr %#lx\n", hr );
    check_hstring_eq( str, L"Contoso Model Test App", "DisplayName" );
    WindowsDeleteString( str );

    hr = IPackage2_get_PublisherDisplayName( pkg2, &str );
    ok( hr == S_OK, "PublisherDisplayName hr %#lx\n", hr );
    check_hstring_eq( str, L"Contoso Publishing", "PublisherDisplayName" );
    WindowsDeleteString( str );

    hr = IPackage2_get_Description( pkg2, &str );
    ok( hr == S_OK, "Description hr %#lx\n", hr );
    check_hstring_eq( str, L"Test package description", "Description" );
    WindowsDeleteString( str );

    hr = IPackage2_get_Logo( pkg2, &logo );
    ok( hr == S_OK && logo != NULL, "Logo hr %#lx\n", hr );
    if (logo) IUriRuntimeClass_Release( logo );

    hr = IPackage2_get_IsBundle( pkg2, &bval );
    ok( hr == S_OK && bval == FALSE, "IsBundle hr %#lx b %u\n", hr, bval );
    hr = IPackage2_get_IsResourcePackage( pkg2, &bval );
    ok( hr == S_OK && bval == FALSE, "IsResourcePackage hr %#lx b %u\n", hr, bval );
    hr = IPackage2_get_IsDevelopmentMode( pkg2, &bval );
    ok( hr == S_OK && bval == TRUE, "IsDevelopmentMode hr %#lx b %u\n", hr, bval );
    IPackage2_Release( pkg2 );

    /* IPackage3 + PackageStatus + PackageStatus2 */
    hr = IPackage_QueryInterface( pkg, &IID_IPackage3, (void **)&pkg3 );
    ok( hr == S_OK, "QI IPackage3 hr %#lx\n", hr );
    hr = IPackage3_get_Status( pkg3, &status );
    ok( hr == S_OK && status != NULL, "get_Status hr %#lx\n", hr );
    hr = IPackageStatus_VerifyIsOK( status, &bval );
    ok( hr == S_OK && bval == TRUE, "VerifyIsOK hr %#lx b %u\n", hr, bval );
    hr = IPackageStatus_QueryInterface( status, &IID_IPackageStatus2, (void **)&status2 );
    ok( hr == S_OK, "QI IPackageStatus2 hr %#lx\n", hr );
    hr = IPackageStatus2_get_IsPartiallyStaged( status2, &bval );
    ok( hr == S_OK && bval == FALSE, "IsPartiallyStaged hr %#lx b %u\n", hr, bval );
    IPackageStatus2_Release( status2 );
    IPackageStatus_Release( status );

    hr = IPackage3_get_InstalledDate( pkg3, &installed_date );
    ok( hr == S_OK && installed_date.UniversalTime > 0, "InstalledDate hr %#lx t %I64d\n", hr, installed_date.UniversalTime );
    IPackage3_Release( pkg3 );

    /* IPackage4 .. IPackage9 */
    hr = IPackage_QueryInterface( pkg, &IID_IPackage4, (void **)&pkg4 );
    ok( hr == S_OK, "QI IPackage4 hr %#lx\n", hr );
    hr = IPackage4_get_SignatureKind( pkg4, &sig_kind );
    ok( hr == S_OK && sig_kind == PackageSignatureKind_Developer, "SignatureKind hr %#lx k %u\n", hr, sig_kind );
    hr = IPackage4_get_IsOptional( pkg4, &bval );
    ok( hr == S_OK && bval == FALSE, "IsOptional hr %#lx b %u\n", hr, bval );
    hr = IPackage4_VerifyContentIntegrityAsync( pkg4, &verify_op );
    ok( hr == S_OK && verify_op != NULL, "VerifyContentIntegrityAsync hr %#lx\n", hr );
    hr = IAsyncOperation_boolean_GetResults( verify_op, &bval );
    ok( hr == S_OK && bval == TRUE, "VerifyContentIntegrityAsync result hr %#lx b %u\n", hr, bval );
    IAsyncOperation_boolean_Release( verify_op );
    IPackage4_Release( pkg4 );

    hr = IPackage_QueryInterface( pkg, &IID_IPackage5, (void **)&pkg5 );
    ok( hr == S_OK, "QI IPackage5 hr %#lx\n", hr );
    IPackage5_Release( pkg5 );

    hr = IPackage_QueryInterface( pkg, &IID_IPackage6, (void **)&pkg6 );
    ok( hr == S_OK, "QI IPackage6 hr %#lx\n", hr );
    IPackage6_Release( pkg6 );

    hr = IPackage_QueryInterface( pkg, &IID_IPackage7, (void **)&pkg7 );
    ok( hr == S_OK, "QI IPackage7 hr %#lx\n", hr );
    IPackage7_Release( pkg7 );

    hr = IPackage_QueryInterface( pkg, &IID_IPackage8, (void **)&pkg8 );
    ok( hr == S_OK, "QI IPackage8 hr %#lx\n", hr );
    hr = IPackage8_get_InstalledPath( pkg8, &str );
    ok( hr == S_OK, "InstalledPath hr %#lx\n", hr );
    ok( !wcsicmp( WindowsGetStringRawBuffer( str, NULL ), expected_dir ),
        "InstalledPath %s != %s\n", debugstr_hstring( str ), wine_dbgstr_w( expected_dir ) );
    WindowsDeleteString( str );
    hr = IPackage8_get_EffectivePath( pkg8, &str );
    ok( hr == S_OK, "EffectivePath hr %#lx\n", hr );
    ok( !wcsicmp( WindowsGetStringRawBuffer( str, NULL ), expected_dir ),
        "EffectivePath %s != %s\n", debugstr_hstring( str ), wine_dbgstr_w( expected_dir ) );
    WindowsDeleteString( str );
    hr = IPackage8_get_IsStub( pkg8, &bval );
    ok( hr == S_OK && bval == FALSE, "IsStub hr %#lx b %u\n", hr, bval );
    IPackage8_Release( pkg8 );

    hr = IPackage_QueryInterface( pkg, &IID_IPackage9, (void **)&pkg9 );
    ok( hr == S_OK, "QI IPackage9 hr %#lx\n", hr );
    hr = IPackage9_get_SourceUriSchemeName( pkg9, &str );
    ok( hr == S_OK, "SourceUriSchemeName hr %#lx\n", hr );
    check_hstring_eq( str, L"", "SourceUriSchemeName" );
    WindowsDeleteString( str );
    {
        IVector_Package *related = NULL;
        UINT32 rel_size = 99;
        hr = IPackage9_FindRelatedPackages( pkg9, &related );
        ok( hr == S_OK && related != NULL, "FindRelatedPackages hr %#lx\n", hr );
        if (related)
        {
            hr = IVector_Package_get_Size( related, &rel_size );
            ok( hr == S_OK && rel_size == 0, "related Size hr %#lx size %u\n", hr, rel_size );
            IVector_Package_Release( related );
        }
    }
    IPackage9_Release( pkg9 );

    {
        IPackage6 *pkg6 = NULL;
        IAsyncOperation_PackageUpdateAvailabilityResult *avail_op = NULL;
        IPackageUpdateAvailabilityResult *avail_res = NULL;
        PackageUpdateAvailability avail = PackageUpdateAvailability_Error;
        HRESULT ext_err = E_FAIL;

        hr = IPackage_QueryInterface( pkg, &IID_IPackage6, (void **)&pkg6 );
        ok( hr == S_OK, "QI IPackage6 hr %#lx\n", hr );
        if (pkg6)
        {
            hr = IPackage6_CheckUpdateAvailabilityAsync( pkg6, &avail_op );
            ok( hr == S_OK && avail_op != NULL, "CheckUpdateAvailabilityAsync hr %#lx\n", hr );
            if (avail_op)
            {
                hr = IAsyncOperation_PackageUpdateAvailabilityResult_GetResults( avail_op, &avail_res );
                ok( hr == S_OK && avail_res != NULL, "GetResults hr %#lx\n", hr );
                if (avail_res)
                {
                    hr = IPackageUpdateAvailabilityResult_get_Availability( avail_res, &avail );
                    ok( hr == S_OK && avail == PackageUpdateAvailability_NoUpdates, "Availability hr %#lx val %d\n", hr, avail );
                    hr = IPackageUpdateAvailabilityResult_get_ExtendedError( avail_res, &ext_err );
                    ok( hr == S_OK && ext_err == S_OK, "ExtendedError hr %#lx err %#lx\n", hr, ext_err );
                    IPackageUpdateAvailabilityResult_Release( avail_res );
                }
                IAsyncOperation_PackageUpdateAvailabilityResult_Release( avail_op );
            }
            IPackage6_Release( pkg6 );
        }
    }

    IPackage_Release( pkg );
    IPackageStatics_Release( pkg_statics );

    /* AppInfo packaged */
    hr = WindowsCreateString( RuntimeClass_Windows_ApplicationModel_AppInfo,
                              wcslen( RuntimeClass_Windows_ApplicationModel_AppInfo ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK, "AppInfo factory hr %#lx\n", hr );

    hr = IActivationFactory_QueryInterface( factory, &IID_IAppInfoStatics, (void **)&app_statics );
    ok( hr == S_OK, "QI IAppInfoStatics hr %#lx\n", hr );

    hr = IAppInfoStatics_get_Current( app_statics, &app_info );
    ok( hr == S_OK && app_info != NULL, "AppInfo::Current packaged hr %#lx\n", hr );
    if (app_info)
    {
        hr = IAppInfo_get_Id( app_info, &str );
        ok( hr == S_OK, "AppInfo::Id hr %#lx\n", hr );
        check_hstring_eq( str, L"MainApp", "AppInfo::Id" );
        WindowsDeleteString( str );

        hr = IAppInfo_get_AppUserModelId( app_info, &aumid );
        ok( hr == S_OK, "AppInfo::AppUserModelId hr %#lx\n", hr );
        ok( wcsstr( WindowsGetStringRawBuffer( aumid, NULL ), L"!MainApp" ) != NULL,
            "unexpected AUMID %s\n", debugstr_hstring( aumid ) );

        hr = IAppInfo_get_PackageFamilyName( app_info, &str );
        ok( hr == S_OK, "AppInfo::PackageFamilyName hr %#lx\n", hr );
        ok( !wcsncmp( WindowsGetStringRawBuffer( str, NULL ), L"Contoso.ModelTest_", 18 ),
            "unexpected PFN %s\n", debugstr_hstring( str ) );
        WindowsDeleteString( str );

        hr = IAppInfo_get_DisplayInfo( app_info, &disp_info );
        ok( hr == S_OK && disp_info != NULL, "AppInfo::DisplayInfo hr %#lx\n", hr );
        hr = IAppDisplayInfo_get_DisplayName( disp_info, &str );
        ok( hr == S_OK, "DisplayInfo::DisplayName hr %#lx\n", hr );
        check_hstring_eq( str, L"Contoso Model Test App", "DisplayInfo::DisplayName" );
        WindowsDeleteString( str );
        hr = IAppDisplayInfo_get_Description( disp_info, &str );
        ok( hr == S_OK, "DisplayInfo::Description hr %#lx\n", hr );
        check_hstring_eq( str, L"Test package description", "DisplayInfo::Description" );
        WindowsDeleteString( str );
        IAppDisplayInfo_Release( disp_info );

        hr = IAppInfo_QueryInterface( app_info, &IID_IAppInfo2, (void **)&ai2 );
        ok( hr == S_OK, "QI IAppInfo2 hr %#lx\n", hr );
        hr = IAppInfo2_get_Package( ai2, &pkg );
        ok( hr == S_OK && pkg != NULL, "IAppInfo2::Package hr %#lx\n", hr );
        if (pkg) IPackage_Release( pkg );
        IAppInfo2_Release( ai2 );

        hr = IAppInfo_QueryInterface( app_info, &IID_IAppInfo3, (void **)&ai3 );
        ok( hr == S_OK, "QI IAppInfo3 hr %#lx\n", hr );
        hr = IAppInfo3_get_ExecutionContext( ai3, &exec_ctx );
        ok( hr == S_OK && exec_ctx == AppExecutionContext_Host, "ExecutionContext hr %#lx ctx %u\n", hr, exec_ctx );
        IAppInfo3_Release( ai3 );

        hr = IAppInfo_QueryInterface( app_info, &IID_IAppInfo4, (void **)&ai4 );
        ok( hr == S_OK, "QI IAppInfo4 hr %#lx\n", hr );
        hr = IAppInfo4_get_SupportedFileExtensions( ai4, &ext_count, &exts );
        ok( hr == S_OK && ext_count == 0, "SupportedFileExtensions hr %#lx count %u\n", hr, ext_count );
        if (exts) CoTaskMemFree( exts );
        IAppInfo4_Release( ai4 );

        /* GetFromAppUserModelId matching current AUMID */
        hr = IAppInfoStatics_GetFromAppUserModelId( app_statics, aumid, &app_info2 );
        ok( hr == S_OK && app_info2 != NULL, "GetFromAppUserModelId hr %#lx\n", hr );
        if (app_info2) IAppInfo_Release( app_info2 );

        WindowsDeleteString( aumid );
        IAppInfo_Release( app_info );
    }

    IAppInfoStatics_Release( app_statics );
    IActivationFactory_Release( factory );
}

static void test_Package_packaged( const char *exe_path )
{
    static const char manifest_xml[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\">\n"
        "  <Identity Name=\"Contoso.ModelTest\" Publisher=\"CN=ContosoTest\" Version=\"2.3.4.5\" ProcessorArchitecture=\"x64\" />\n"
        "  <Properties>\n"
        "    <DisplayName>Contoso Model Test App</DisplayName>\n"
        "    <PublisherDisplayName>Contoso Publishing</PublisherDisplayName>\n"
        "    <Description>Test package description</Description>\n"
        "    <Logo>Assets\\Logo.png</Logo>\n"
        "  </Properties>\n"
        "  <Applications>\n"
        "    <Application Id=\"MainApp\" Executable=\"model.exe\" EntryPoint=\"Contoso.App\" />\n"
        "    <Application Id=\"SecondApp\" Executable=\"second.exe\" EntryPoint=\"Contoso.Second\">\n"
        "      <VisualElements DisplayName=\"Wrong Second App\" Description=\"Wrong Desc\" />\n"
        "    </Application>\n"
        "  </Applications>\n"
        "</Package>\n";
    WCHAR temp_root[MAX_PATH], pkg_dir[MAX_PATH], assets_dir[MAX_PATH];
    WCHAR manifest_path[MAX_PATH], hello_path[MAX_PATH], exe_w[MAX_PATH], cmd[MAX_PATH * 3];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD written, exit_code = 1;
    HANDLE h;
    BOOL ret;

    GetTempPathW( ARRAY_SIZE(temp_root), temp_root );
    swprintf( pkg_dir, ARRAY_SIZE(pkg_dir), L"%swinetest_appmodel_%lu", temp_root, GetCurrentProcessId() );
    CreateDirectoryW( pkg_dir, NULL );
    swprintf( assets_dir, ARRAY_SIZE(assets_dir), L"%s\\Assets", pkg_dir );
    CreateDirectoryW( assets_dir, NULL );

    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", pkg_dir );
    h = CreateFileW( manifest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    ok( h != INVALID_HANDLE_VALUE, "CreateFileW manifest failed %lu\n", GetLastError() );
    WriteFile( h, manifest_xml, sizeof(manifest_xml) - 1, &written, NULL );
    CloseHandle( h );

    swprintf( hello_path, ARRAY_SIZE(hello_path), L"%s\\hello.txt", assets_dir );
    h = CreateFileW( hello_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    ok( h != INVALID_HANDLE_VALUE, "CreateFileW hello failed %lu\n", GetLastError() );
    WriteFile( h, "hello", 5, &written, NULL );
    CloseHandle( h );

    MultiByteToWideChar( CP_ACP, 0, exe_path, -1, exe_w, ARRAY_SIZE(exe_w) );
    swprintf( cmd, ARRAY_SIZE(cmd), L"\"%s\" model child_packaged \"%s\"", exe_w, pkg_dir );

    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", manifest_path );
    ret = CreateProcessW( NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi );
    SetEnvironmentVariableW( L"WINE_APPX_MANIFEST", NULL );
    ok( ret, "CreateProcessW failed %lu\n", GetLastError() );
    if (ret)
    {
        WaitForSingleObject( pi.hProcess, 30000 );
        GetExitCodeProcess( pi.hProcess, &exit_code );
        ok( exit_code == 0, "packaged child exited with %lu\n", exit_code );
        CloseHandle( pi.hThread );
        CloseHandle( pi.hProcess );
    }

    DeleteFileW( hello_path );
    RemoveDirectoryW( assets_dir );
    DeleteFileW( manifest_path );
    RemoveDirectoryW( pkg_dir );
}

static void test_PackageCatalog_and_FullTrust(void)
{
    static const IID iid_ref_tracker = {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
    IActivationFactory *factory = NULL;
    IPackageCatalogStatics *cat_statics = NULL;
    IPackageCatalog *catalog = NULL;
    IPackageCatalog2 *cat2 = NULL;
    IFullTrustProcessLauncherStatics *ft_s1 = NULL;
    IFullTrustProcessLauncherStatics2 *ft_s2 = NULL;
    IUnknown *unk = NULL;
    HSTRING str;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_ApplicationModel_PackageCatalog,
                              wcslen( RuntimeClass_Windows_ApplicationModel_PackageCatalog ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK && factory != NULL, "PackageCatalog factory hr %#lx\n", hr );
    if (factory)
    {
        hr = IActivationFactory_QueryInterface( factory, &iid_ref_tracker, (void **)&unk );
        ok( hr == E_NOINTERFACE && unk == NULL, "IReferenceTracker on factory got %#lx\n", hr );

        hr = IActivationFactory_QueryInterface( factory, &IID_IPackageCatalogStatics, (void **)&cat_statics );
        ok( hr == S_OK && cat_statics != NULL, "QI IPackageCatalogStatics hr %#lx\n", hr );
        if (cat_statics)
        {
            hr = IPackageCatalogStatics_OpenForCurrentUser( cat_statics, &catalog );
            ok( hr == S_OK && catalog != NULL, "OpenForCurrentUser hr %#lx\n", hr );
            if (catalog)
            {
                hr = IPackageCatalog_QueryInterface( catalog, &iid_ref_tracker, (void **)&unk );
                ok( hr == E_NOINTERFACE && unk == NULL, "IReferenceTracker on catalog got %#lx\n", hr );

                hr = IPackageCatalog_QueryInterface( catalog, &IID_IPackageCatalog2, (void **)&cat2 );
                ok( hr == S_OK && cat2 != NULL, "QI IPackageCatalog2 hr %#lx\n", hr );
                if (cat2)
                {
                    IAsyncOperation_PackageCatalogAddOptionalPackageResult *op = NULL;
                    IPackageCatalogAddOptionalPackageResult *res = NULL;
                    HSTRING opt_name;

                    WindowsCreateString( L"NonExistent.Optional_1234567890abc", 34, &opt_name );
                    hr = IPackageCatalog2_AddOptionalPackageAsync( cat2, opt_name, &op );
                    WindowsDeleteString( opt_name );
                    ok( hr == S_OK && op != NULL, "AddOptionalPackageAsync hr %#lx\n", hr );
                    if (op)
                    {
                        hr = IAsyncOperation_PackageCatalogAddOptionalPackageResult_GetResults( op, &res );
                        ok( hr == S_OK && res != NULL, "AddOptionalPackageAsync GetResults hr %#lx\n", hr );
                        if (res) IPackageCatalogAddOptionalPackageResult_Release( res );
                        IAsyncOperation_PackageCatalogAddOptionalPackageResult_Release( op );
                    }
                    IPackageCatalog2_Release( cat2 );
                }
                IPackageCatalog_Release( catalog );
            }
            IPackageCatalogStatics_Release( cat_statics );
        }
        IActivationFactory_Release( factory );
    }

    factory = NULL;
    hr = WindowsCreateString( RuntimeClass_Windows_ApplicationModel_FullTrustProcessLauncher,
                              wcslen( RuntimeClass_Windows_ApplicationModel_FullTrustProcessLauncher ), &str );
    ok( hr == S_OK, "got hr %#lx\n", hr );
    hr = RoGetActivationFactory( str, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( str );
    ok( hr == S_OK && factory != NULL, "FullTrustProcessLauncher factory hr %#lx\n", hr );
    if (factory)
    {
        hr = IActivationFactory_QueryInterface( factory, &IID_IFullTrustProcessLauncherStatics, (void **)&ft_s1 );
        ok( hr == S_OK && ft_s1 != NULL, "QI IFullTrustProcessLauncherStatics hr %#lx\n", hr );
        if (ft_s1) IFullTrustProcessLauncherStatics_Release( ft_s1 );

        hr = IActivationFactory_QueryInterface( factory, &IID_IFullTrustProcessLauncherStatics2, (void **)&ft_s2 );
        ok( hr == S_OK && ft_s2 != NULL, "QI IFullTrustProcessLauncherStatics2 hr %#lx\n", hr );
        if (ft_s2)
        {
            IAsyncOperation_FullTrustProcessLaunchResult *op = NULL;
            IFullTrustProcessLaunchResult *res = NULL;
            FullTrustLaunchResult lres = FullTrustLaunchResult_Success;

            hr = IFullTrustProcessLauncherStatics2_LaunchFullTrustProcessForCurrentAppWithArgumentsAsync( ft_s2, NULL, &op );
            ok( hr == S_OK && op != NULL, "LaunchWithArgs hr %#lx\n", hr );
            if (op)
            {
                hr = IAsyncOperation_FullTrustProcessLaunchResult_GetResults( op, &res );
                ok( hr == S_OK && res != NULL, "GetResults hr %#lx\n", hr );
                if (res)
                {
                    hr = IFullTrustProcessLaunchResult_get_LaunchResult( res, &lres );
                    ok( hr == S_OK && lres == FullTrustLaunchResult_FileNotFound, "LaunchResult hr %#lx res %d\n", hr, lres );
                    IFullTrustProcessLaunchResult_Release( res );
                }
                IAsyncOperation_FullTrustProcessLaunchResult_Release( op );
            }
            IFullTrustProcessLauncherStatics2_Release( ft_s2 );
        }
        IActivationFactory_Release( factory );
    }
}

START_TEST(model)
{
    char **argv;
    int argc;
    HRESULT hr;

    argc = winetest_get_mainargs( &argv );

    hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed, hr %#lx\n", hr );

    if (argc >= 4 && !strcmp( argv[2], "child_packaged" ))
    {
        WCHAR dir_w[MAX_PATH];
        MultiByteToWideChar( CP_ACP, 0, argv[3], -1, dir_w, ARRAY_SIZE(dir_w) );
        test_packaged_child( dir_w );
        RoUninitialize();
        return;
    }

    test_PackageManager();
    test_PackageStatics();
    test_DesignMode();
    test_AppInfo_unpackaged();
    test_PackageCatalog_and_FullTrust();
    test_Package_packaged( argv[0] );

    RoUninitialize();
}
