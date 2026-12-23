/*
 * Copyright 2026 Wine contributors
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

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winstring.h"
#include "roapi.h"
#include "initguid.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_Core
#define WIDL_using_Windows_Storage
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_System
#define WIDL_using_Windows_Management_Deployment
#include "windows.management.deployment.h"

#include "wine/test.h"

static void create_test_reg_pkg( const WCHAR *full_name, const WCHAR *path, const WCHAR *publisher,
                                 const WCHAR *display_name, DWORD is_framework )
{
    WCHAR key[512];
    HKEY hk = NULL;

    swprintf( key, ARRAY_SIZE(key), L"Software\\Wine\\AppX\\Packages\\%s", full_name );
    if (RegCreateKeyExW( HKEY_CURRENT_USER, key, 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL ) == ERROR_SUCCESS)
    {
        RegSetValueExW( hk, L"InstallLocation", 0, REG_SZ, (const BYTE *)path,
                        (DWORD)((wcslen( path ) + 1) * sizeof(WCHAR)) );
        RegSetValueExW( hk, L"Publisher", 0, REG_SZ, (const BYTE *)publisher,
                        (DWORD)((wcslen( publisher ) + 1) * sizeof(WCHAR)) );
        RegSetValueExW( hk, L"DisplayName", 0, REG_SZ, (const BYTE *)display_name,
                        (DWORD)((wcslen( display_name ) + 1) * sizeof(WCHAR)) );
        RegSetValueExW( hk, L"Framework", 0, REG_DWORD, (const BYTE *)&is_framework, sizeof(is_framework) );
        RegCloseKey( hk );
    }
}

static void delete_test_reg_pkg( const WCHAR *full_name )
{
    WCHAR key[512];
    swprintf( key, ARRAY_SIZE(key), L"Software\\Wine\\AppX\\Packages\\%s", full_name );
    RegDeleteKeyW( HKEY_CURRENT_USER, key );
}

static void test_package_manager_queries( void )
{
    static const WCHAR main_full[] = L"WineTest.DeploymentPkg_1.2.3.4_x64__8wekyb3d8bbwe";
    static const WCHAR main_family[] = L"WineTest.DeploymentPkg_8wekyb3d8bbwe";
    static const WCHAR fw_full[] = L"WineTest.FrameworkPkg_2.0.0.0_x64__8wekyb3d8bbwe";
    static const WCHAR test_pub[] = L"CN=WineTest";
    HSTRING hclass = NULL, hstr = NULL, hpub = NULL, hsid = NULL;
    IInspectable *insp = NULL;
    IPackageManager *pm = NULL;
    IPackageManager2 *pm2 = NULL;
    IPackageManager3 *pm3 = NULL;
    IPackageManager4 *pm4 = NULL;
    IPackageManager9 *pm9 = NULL;
    IPackage *pkg = NULL;
    IPackageId *pkg_id = NULL;
    IPackage2 *pkg2 = NULL;
    IPackage3 *pkg3 = NULL;
    IPackage8 *pkg8 = NULL;
    IPackageStatus *status = NULL;
    IIterable_Package *iter = NULL;
    IIterator_Package *it = NULL;
    TrustLevel trust = BaseTrust;
    HRESULT hr;
    boolean bval = FALSE;
    PackageVersion ver;

    hr = WindowsCreateString( RuntimeClass_Windows_Management_Deployment_PackageManager,
                              wcslen( RuntimeClass_Windows_Management_Deployment_PackageManager ), &hclass );
    ok( hr == S_OK, "WindowsCreateString failed: %#lx\n", hr );

    hr = RoActivateInstance( hclass, &insp );
    WindowsDeleteString( hclass );
    ok( hr == S_OK && insp != NULL, "RoActivateInstance(PackageManager) failed: %#lx\n", hr );
    if (FAILED( hr ) || !insp) return;

    hr = IInspectable_GetTrustLevel( insp, &trust );
    ok( hr == S_OK, "GetTrustLevel failed: %#lx\n", hr );
    ok( trust == PartialTrust, "expected PartialTrust, got %d\n", trust );

    hr = IInspectable_QueryInterface( insp, &IID_IPackageManager, (void **)&pm );
    ok( hr == S_OK, "QI IPackageManager failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IPackageManager2, (void **)&pm2 );
    ok( hr == S_OK, "QI IPackageManager2 failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IPackageManager3, (void **)&pm3 );
    ok( hr == S_OK, "QI IPackageManager3 failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IPackageManager4, (void **)&pm4 );
    ok( hr == S_OK, "QI IPackageManager4 failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IPackageManager9, (void **)&pm9 );
    ok( hr == S_OK, "QI IPackageManager9 failed: %#lx\n", hr );
    IInspectable_Release( insp );

    create_test_reg_pkg( main_full, L"C:\\Windows\\Temp", test_pub, L"Wine Test App", 0 );
    create_test_reg_pkg( fw_full, L"C:\\Windows\\Temp", test_pub, L"Wine Test Framework", 1 );

    WindowsCreateString( main_full, wcslen( main_full ), &hstr );
    hr = IPackageManager_FindPackageByPackageFullName( pm, hstr, &pkg );
    WindowsDeleteString( hstr );
    ok( hr == S_OK && pkg != NULL, "FindPackageByPackageFullName failed: %#lx, pkg %p\n", hr, pkg );

    if (pkg)
    {
        hr = IPackage_get_IsFramework( pkg, &bval );
        ok( hr == S_OK && !bval, "expected IsFramework=FALSE, hr %#lx bval %d\n", hr, bval );

        hr = IPackage_get_Id( pkg, &pkg_id );
        ok( hr == S_OK && pkg_id != NULL, "get_Id failed: %#lx\n", hr );
        if (pkg_id)
        {
            hr = IPackageId_get_Version( pkg_id, &ver );
            ok( hr == S_OK && ver.Major == 1 && ver.Minor == 2 && ver.Build == 3 && ver.Revision == 4,
                "unexpected version %u.%u.%u.%u\n", ver.Major, ver.Minor, ver.Build, ver.Revision );

            hr = IPackageId_get_FamilyName( pkg_id, &hstr );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( hstr, NULL ), main_family ),
                "unexpected FamilyName %s\n", wine_dbgstr_w( WindowsGetStringRawBuffer( hstr, NULL ) ) );
            WindowsDeleteString( hstr );
            IPackageId_Release( pkg_id );
        }

        if (SUCCEEDED( IPackage_QueryInterface( pkg, &IID_IPackage2, (void **)&pkg2 ) ))
        {
            hr = IPackage2_get_DisplayName( pkg2, &hstr );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( hstr, NULL ), L"Wine Test App" ),
                "unexpected DisplayName\n" );
            WindowsDeleteString( hstr );
            IPackage2_Release( pkg2 );
        }

        if (SUCCEEDED( IPackage_QueryInterface( pkg, &IID_IPackage3, (void **)&pkg3 ) ))
        {
            hr = IPackage3_get_Status( pkg3, &status );
            ok( hr == S_OK && status != NULL, "get_Status failed: %#lx\n", hr );
            if (status)
            {
                hr = IPackageStatus_VerifyIsOK( status, &bval );
                ok( hr == S_OK && bval, "VerifyIsOK failed\n" );
                IPackageStatus_Release( status );
            }
            IPackage3_Release( pkg3 );
        }

        if (SUCCEEDED( IPackage_QueryInterface( pkg, &IID_IPackage8, (void **)&pkg8 ) ))
        {
            hr = IPackage8_get_InstalledPath( pkg8, &hstr );
            ok( hr == S_OK && !wcscmp( WindowsGetStringRawBuffer( hstr, NULL ), L"C:\\Windows\\Temp" ),
                "unexpected InstalledPath\n" );
            WindowsDeleteString( hstr );
            IPackage8_Release( pkg8 );
        }

        IPackage_Release( pkg );
        pkg = NULL;
    }

    WindowsCreateString( main_family, wcslen( main_family ), &hstr );
    hr = IPackageManager_FindPackagesByUserSecurityIdPackageFamilyName( pm, hsid, hstr, &iter );
    WindowsDeleteString( hstr );
    ok( hr == S_OK && iter != NULL, "FindPackagesByUserSecurityIdPackageFamilyName failed: %#lx\n", hr );
    if (iter)
    {
        hr = IIterable_Package_First( iter, &it );
        ok( hr == S_OK && it != NULL, "First failed: %#lx\n", hr );
        if (it)
        {
            hr = IIterator_Package_get_HasCurrent( it, &bval );
            ok( hr == S_OK && bval, "expected at least 1 package for family\n" );
            IIterator_Package_Release( it );
        }
        IIterable_Package_Release( iter );
        iter = NULL;
    }

    hr = IPackageManager2_FindPackagesWithPackageTypes( pm2, PackageTypes_Framework, &iter );
    ok( hr == S_OK && iter != NULL, "FindPackagesWithPackageTypes(Framework) failed: %#lx\n", hr );
    if (iter)
    {
        BOOL saw_fw = FALSE;
        if (SUCCEEDED( IIterable_Package_First( iter, &it ) ) && it)
        {
            while (SUCCEEDED( IIterator_Package_get_HasCurrent( it, &bval ) ) && bval)
            {
                IPackage *cur = NULL;
                if (SUCCEEDED( IIterator_Package_get_Current( it, &cur ) ) && cur)
                {
                    boolean is_fw = FALSE;
                    IPackage_get_IsFramework( cur, &is_fw );
                    ok( is_fw, "non-framework package returned for PackageTypes_Framework\n" );
                    if (SUCCEEDED( IPackage_get_Id( cur, &pkg_id ) ) && pkg_id)
                    {
                        IPackageId_get_FullName( pkg_id, &hpub );
                        if (hpub && !wcscmp( WindowsGetStringRawBuffer( hpub, NULL ), fw_full ))
                            saw_fw = TRUE;
                        WindowsDeleteString( hpub );
                        IPackageId_Release( pkg_id );
                    }
                    IPackage_Release( cur );
                }
                if (FAILED( IIterator_Package_MoveNext( it, &bval ) ) || !bval) break;
            }
            IIterator_Package_Release( it );
        }
        ok( saw_fw, "did not find test framework package\n" );
        IIterable_Package_Release( iter );
    }

    delete_test_reg_pkg( main_full );
    delete_test_reg_pkg( fw_full );

    /* Volumes (IPackageManager3 / IPackageManager4) */
    {
        IPackageVolume *vol = NULL;
        IPackageVolume2 *vol2 = NULL;
        IAsyncOperation_UINT64 *space_op = NULL;
        IAsyncOperation_IVectorView_PackageVolume *vols_op = NULL;
        IVectorView_PackageVolume *vols_view = NULL;
        UINT64 avail = 0;
        UINT32 vcount = 0;

        hr = IPackageManager3_GetDefaultPackageVolume( pm3, &vol );
        ok( hr == S_OK && vol != NULL, "GetDefaultPackageVolume failed: %#lx\n", hr );
        if (vol)
        {
            hr = IPackageVolume_get_IsSystemVolume( vol, &bval );
            ok( hr == S_OK && bval, "expected IsSystemVolume=TRUE\n" );
            hr = IPackageVolume_get_IsOffline( vol, &bval );
            ok( hr == S_OK && !bval, "expected IsOffline=FALSE\n" );

            hr = IPackageVolume_QueryInterface( vol, &IID_IPackageVolume2, (void **)&vol2 );
            ok( hr == S_OK && vol2 != NULL, "QI IPackageVolume2 failed: %#lx\n", hr );
            if (vol2)
            {
                hr = IPackageVolume2_GetAvailableSpaceAsync( vol2, &space_op );
                ok( hr == S_OK && space_op != NULL, "GetAvailableSpaceAsync failed: %#lx\n", hr );
                if (space_op)
                {
                    hr = IAsyncOperation_UINT64_GetResults( space_op, &avail );
                    ok( hr == S_OK && avail > 0, "GetAvailableSpaceAsync GetResults failed: %#lx avail=%I64u\n", hr, avail );
                    IAsyncOperation_UINT64_Release( space_op );
                }
                IPackageVolume2_Release( vol2 );
            }
            IPackageVolume_Release( vol );
        }

        hr = IPackageManager4_GetPackageVolumesAsync( pm4, &vols_op );
        ok( hr == S_OK && vols_op != NULL, "GetPackageVolumesAsync failed: %#lx\n", hr );
        if (vols_op)
        {
            hr = IAsyncOperation_IVectorView_PackageVolume_GetResults( vols_op, &vols_view );
            ok( hr == S_OK && vols_view != NULL, "GetPackageVolumesAsync GetResults failed: %#lx\n", hr );
            if (vols_view)
            {
                hr = IVectorView_PackageVolume_get_Size( vols_view, &vcount );
                ok( hr == S_OK && vcount >= 1, "expected >= 1 package volume, got %u\n", vcount );
                IVectorView_PackageVolume_Release( vols_view );
            }
            IAsyncOperation_IVectorView_PackageVolume_Release( vols_op );
        }
    }

    /* IDeploymentResult2 check via RegisterPackageByFullNameAsync on non-existent package */
    {
        IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *dep_op = NULL;
        IDeploymentResult *res = NULL;
        IDeploymentResult2 *res2 = NULL;
        HSTRING missing = NULL;
        WindowsCreateString( L"NonExistent.Pkg_1.0.0.0_x64__8wekyb3d8bbwe", 42, &missing );
        hr = IPackageManager2_RegisterPackageByFullNameAsync( pm2, missing, NULL, DeploymentOptions_None, &dep_op );
        WindowsDeleteString( missing );
        ok( hr == S_OK && dep_op != NULL, "RegisterPackageByFullNameAsync failed: %#lx\n", hr );
        if (dep_op)
        {
            hr = IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_GetResults( dep_op, &res );
            ok( hr == S_OK && res != NULL, "GetResults failed: %#lx\n", hr );
            if (res)
            {
                hr = IDeploymentResult_QueryInterface( res, &IID_IDeploymentResult2, (void **)&res2 );
                ok( hr == S_OK && res2 != NULL, "QI IDeploymentResult2 failed: %#lx\n", hr );
                if (res2)
                {
                    hr = IDeploymentResult2_get_IsRegistered( res2, &bval );
                    ok( hr == S_OK && !bval, "expected IsRegistered=FALSE for missing pkg\n" );
                    IDeploymentResult2_Release( res2 );
                }
                IDeploymentResult_Release( res );
            }
            IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress_Release( dep_op );
        }
    }

    IPackageManager9_Release( pm9 );
    IPackageManager4_Release( pm4 );
    IPackageManager3_Release( pm3 );
    IPackageManager2_Release( pm2 );
    IPackageManager_Release( pm );
}

static void test_add_package_options( void )
{
    HSTRING hclass = NULL;
    IInspectable *insp = NULL;
    IAddPackageOptions *opts = NULL;
    IAddPackageOptions2 *opts2 = NULL;
    IAddPackageOptions3 *opts3 = NULL;
    IVector_Uri *deps = NULL;
    IMap_Uri_HSTRING *digests = NULL;
    PackageOperationPriority prio = PackageOperationPriority_Low;
    boolean bval = FALSE;
    UINT32 size = 99;
    HRESULT hr;

    WindowsCreateString( RuntimeClass_Windows_Management_Deployment_AddPackageOptions,
                         wcslen( RuntimeClass_Windows_Management_Deployment_AddPackageOptions ), &hclass );
    hr = RoActivateInstance( hclass, &insp );
    WindowsDeleteString( hclass );
    ok( hr == S_OK && insp != NULL, "RoActivateInstance(AddPackageOptions) failed: %#lx\n", hr );
    if (FAILED( hr ) || !insp) return;

    hr = IInspectable_QueryInterface( insp, &IID_IAddPackageOptions, (void **)&opts );
    ok( hr == S_OK, "QI IAddPackageOptions failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IAddPackageOptions2, (void **)&opts2 );
    ok( hr == S_OK, "QI IAddPackageOptions2 failed: %#lx\n", hr );
    hr = IInspectable_QueryInterface( insp, &IID_IAddPackageOptions3, (void **)&opts3 );
    ok( hr == S_OK, "QI IAddPackageOptions3 failed: %#lx\n", hr );
    IInspectable_Release( insp );

    hr = IAddPackageOptions_get_DependencyPackageUris( opts, &deps );
    ok( hr == S_OK && deps != NULL, "get_DependencyPackageUris failed: %#lx\n", hr );
    if (deps)
    {
        IVector_Uri_get_Size( deps, &size );
        ok( size == 0, "expected empty DependencyPackageUris, got %u\n", size );
        IVector_Uri_Release( deps );
    }

    IAddPackageOptions_put_ForceAppShutdown( opts, TRUE );
    IAddPackageOptions_get_ForceAppShutdown( opts, &bval );
    ok( bval, "ForceAppShutdown roundtrip failed\n" );

    hr = IAddPackageOptions2_get_ExpectedDigests( opts2, &digests );
    ok( hr == S_OK && digests != NULL, "get_ExpectedDigests failed: %#lx\n", hr );
    if (digests) IMap_Uri_HSTRING_Release( digests );

    IAddPackageOptions3_put_PackageOperationPriority( opts3, PackageOperationPriority_High );
    IAddPackageOptions3_get_PackageOperationPriority( opts3, &prio );
    ok( prio == PackageOperationPriority_High, "expected High priority, got %d\n", prio );

    IAddPackageOptions3_Release( opts3 );
    IAddPackageOptions2_Release( opts2 );
    IAddPackageOptions_Release( opts );
}

static void write_test_file_utf8( const WCHAR *path, const char *content )
{
    HANDLE h = CreateFileW( path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    if (h != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile( h, content, (DWORD)strlen( content ), &written, NULL );
        CloseHandle( h );
    }
}

static void test_package_app_list_entries( void )
{
    static const WCHAR visible_full[] = L"WineTest.AppListPkg_1.0.0.0_x64__8wekyb3d8bbwe";
    static const WCHAR hidden_full[] = L"WineTest.HiddenPkg_1.0.0.0_x64__8wekyb3d8bbwe";
    static const WCHAR res_full[] = L"WineTest.ResPkg_1.0.0.0_x64__8wekyb3d8bbwe";
    static const char visible_manifest[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\" "
        "xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\">\n"
        "  <Applications>\n"
        "    <Application Id=\"App\" Executable=\"TestApp.exe\">\n"
        "      <uap:VisualElements DisplayName=\"Test Visible App\" Description=\"Visible app description\" />\n"
        "    </Application>\n"
        "    <Application Id=\"HiddenSvc\" Executable=\"HiddenSvc.exe\">\n"
        "      <uap:VisualElements DisplayName=\"Hidden Service\" AppListEntry=\"none\" />\n"
        "    </Application>\n"
        "  </Applications>\n"
        "</Package>\n";
    static const char hidden_manifest[] =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Package xmlns=\"http://schemas.microsoft.com/appx/manifest/foundation/windows10\" "
        "xmlns:uap=\"http://schemas.microsoft.com/appx/manifest/uap/windows10\">\n"
        "  <Applications>\n"
        "    <Application Id=\"OnlyHidden\" Executable=\"Svc.exe\">\n"
        "      <uap:VisualElements DisplayName=\"Only Hidden\" AppListEntry=\"none\" />\n"
        "    </Application>\n"
        "  </Applications>\n"
        "</Package>\n";
    WCHAR temp_root[MAX_PATH], visible_dir[MAX_PATH], hidden_dir[MAX_PATH], manifest_path[MAX_PATH];
    WCHAR key[512];
    HKEY hk = NULL;
    DWORD one = 1;
    HSTRING hclass = NULL, hstr = NULL, hsid = NULL;
    IInspectable *insp = NULL;
    IPackageManager *pm = NULL;
    IPackageManager2 *pm2 = NULL;
    IPackage *pkg = NULL;
    IPackage3 *pkg3 = NULL;
    IPackage4 *pkg4 = NULL;
    IPackage8 *pkg8 = NULL;
    IPackage9 *pkg9 = NULL;
    HRESULT hr;

    GetTempPathW( ARRAY_SIZE(temp_root), temp_root );
    swprintf( visible_dir, ARRAY_SIZE(visible_dir), L"%sWineTestAppList_%lu", temp_root, GetCurrentProcessId() );
    swprintf( hidden_dir, ARRAY_SIZE(hidden_dir), L"%sWineTestHidden_%lu", temp_root, GetCurrentProcessId() );
    CreateDirectoryW( visible_dir, NULL );
    CreateDirectoryW( hidden_dir, NULL );

    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", visible_dir );
    write_test_file_utf8( manifest_path, visible_manifest );
    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", hidden_dir );
    write_test_file_utf8( manifest_path, hidden_manifest );

    create_test_reg_pkg( visible_full, visible_dir, L"CN=WineTest", L"Fallback Visible", 0 );
    create_test_reg_pkg( hidden_full, hidden_dir, L"CN=WineTest", L"Fallback Hidden", 0 );
    create_test_reg_pkg( res_full, visible_dir, L"CN=WineTest", L"Test Resource Pkg", 0 );
    swprintf( key, ARRAY_SIZE(key), L"Software\\Wine\\AppX\\Packages\\%s", res_full );
    if (RegOpenKeyExW( HKEY_CURRENT_USER, key, 0, KEY_WRITE, &hk ) == ERROR_SUCCESS)
    {
        RegSetValueExW( hk, L"ResourcePackage", 0, REG_DWORD, (const BYTE *)&one, sizeof(one) );
        RegCloseKey( hk );
    }

    WindowsCreateString( RuntimeClass_Windows_Management_Deployment_PackageManager,
                         wcslen( RuntimeClass_Windows_Management_Deployment_PackageManager ), &hclass );
    hr = RoActivateInstance( hclass, &insp );
    WindowsDeleteString( hclass );
    ok( hr == S_OK && insp != NULL, "RoActivateInstance(PackageManager) failed: %#lx\n", hr );
    if (FAILED( hr ) || !insp) goto cleanup;

    IInspectable_QueryInterface( insp, &IID_IPackageManager, (void **)&pm );
    IInspectable_QueryInterface( insp, &IID_IPackageManager2, (void **)&pm2 );
    IInspectable_Release( insp );

    WindowsCreateString( L"", 0, &hsid );

    /* 1. Visible + hidden manifest entries: GetAppListEntriesAsync should return only the visible entry */
    WindowsCreateString( visible_full, wcslen( visible_full ), &hstr );
    hr = IPackageManager_FindPackageByUserSecurityIdPackageFullName( pm, hsid, hstr, &pkg );
    WindowsDeleteString( hstr );
    ok( hr == S_OK && pkg != NULL, "FindPackage(visible_full) failed: %#lx\n", hr );
    if (pkg)
    {
        DateTime inst_date = { 0 };
        IAsyncOperation_IVectorView_AppListEntry *op = NULL;
        IVectorView_AppListEntry *entries = NULL;
        IVectorView_AppListEntry *sync_entries = NULL;
        IAsyncOperation_boolean *verify_op = NULL;
        boolean verified = FALSE;
        UINT32 count = 99;

        hr = IPackage_QueryInterface( pkg, &IID_IPackage3, (void **)&pkg3 );
        ok( hr == S_OK && pkg3 != NULL, "QI IPackage3 failed: %#lx\n", hr );
        if (pkg3)
        {
            hr = IPackage3_get_InstalledDate( pkg3, &inst_date );
            ok( hr == S_OK && inst_date.UniversalTime > 0,
                "get_InstalledDate failed: hr=%#lx time=%I64d\n", hr, inst_date.UniversalTime );

            hr = IPackage3_GetAppListEntriesAsync( pkg3, &op );
            ok( hr == S_OK && op != NULL, "GetAppListEntriesAsync failed: %#lx\n", hr );
            if (op)
            {
                IAsyncInfo *ainfo = NULL;
                AsyncStatus st = Started;
                hr = IAsyncOperation_IVectorView_AppListEntry_QueryInterface( op, &IID_IAsyncInfo, (void **)&ainfo );
                ok( hr == S_OK && ainfo != NULL, "QI IAsyncInfo failed: %#lx\n", hr );
                if (ainfo)
                {
                    IAsyncInfo_get_Status( ainfo, &st );
                    ok( st == Completed, "expected Completed status, got %d\n", st );
                    IAsyncInfo_Release( ainfo );
                }
                hr = IAsyncOperation_IVectorView_AppListEntry_GetResults( op, &entries );
                ok( hr == S_OK && entries != NULL, "GetAppListEntriesAsync GetResults failed: %#lx\n", hr );
                if (entries)
                {
                    IAppListEntry *entry = NULL;
                    IAppListEntry2 *entry2 = NULL;
                    IAppListEntry3 *entry3 = NULL;
                    IAppDisplayInfo *dinfo = NULL;
                    IIterable_AppListEntry *itbl = NULL;
                    IIterator_AppListEntry *it = NULL;
                    HSTRING dname = NULL, ddesc = NULL, aumid = NULL;

                    hr = IVectorView_AppListEntry_get_Size( entries, &count );
                    ok( hr == S_OK && count == 1, "expected 1 visible AppListEntry, got %u (hr=%#lx)\n", count, hr );

                    hr = IVectorView_AppListEntry_GetAt( entries, 0, &entry );
                    ok( hr == S_OK && entry != NULL, "GetAt(0) failed: %#lx\n", hr );
                    if (entry)
                    {
                        hr = IAppListEntry_get_DisplayInfo( entry, &dinfo );
                        ok( hr == S_OK && dinfo != NULL, "get_DisplayInfo failed: %#lx\n", hr );
                        if (dinfo)
                        {
                            IAppDisplayInfo_get_DisplayName( dinfo, &dname );
                            ok( dname && !wcscmp( WindowsGetStringRawBuffer( dname, NULL ), L"Test Visible App" ),
                                "wrong DisplayName: %ls\n", dname ? WindowsGetStringRawBuffer( dname, NULL ) : L"(null)" );
                            if (dname) WindowsDeleteString( dname );

                            IAppDisplayInfo_get_Description( dinfo, &ddesc );
                            ok( ddesc && !wcscmp( WindowsGetStringRawBuffer( ddesc, NULL ), L"Visible app description" ),
                                "wrong Description: %ls\n", ddesc ? WindowsGetStringRawBuffer( ddesc, NULL ) : L"(null)" );
                            if (ddesc) WindowsDeleteString( ddesc );
                            IAppDisplayInfo_Release( dinfo );
                        }

                        hr = IAppListEntry_QueryInterface( entry, &IID_IAppListEntry2, (void **)&entry2 );
                        ok( hr == S_OK && entry2 != NULL, "QI IAppListEntry2 failed: %#lx\n", hr );
                        if (entry2)
                        {
                            hr = IAppListEntry2_get_AppUserModelId( entry2, &aumid );
                            ok( hr == S_OK && aumid && !wcscmp( WindowsGetStringRawBuffer( aumid, NULL ),
                                L"WineTest.AppListPkg_8wekyb3d8bbwe!App" ),
                                "wrong AUMID: %ls (hr=%#lx)\n", aumid ? WindowsGetStringRawBuffer( aumid, NULL ) : L"(null)", hr );
                            if (aumid) WindowsDeleteString( aumid );
                            IAppListEntry2_Release( entry2 );
                        }

                        hr = IAppListEntry_QueryInterface( entry, &IID_IAppListEntry3, (void **)&entry3 );
                        ok( hr == S_OK && entry3 != NULL, "QI IAppListEntry3 failed: %#lx\n", hr );
                        if (entry3) IAppListEntry3_Release( entry3 );

                        IAppListEntry_Release( entry );
                    }

                    hr = IVectorView_AppListEntry_QueryInterface( entries, &IID_IIterable_AppListEntry, (void **)&itbl );
                    ok( hr == S_OK && itbl != NULL, "QI IIterable_AppListEntry failed: %#lx\n", hr );
                    if (itbl)
                    {
                        hr = IIterable_AppListEntry_First( itbl, &it );
                        ok( hr == S_OK && it != NULL, "First() failed: %#lx\n", hr );
                        if (it)
                        {
                            boolean has = FALSE;
                            UINT32 iter_cnt = 0;
                            IIterator_AppListEntry_get_HasCurrent( it, &has );
                            while (has)
                            {
                                IAppListEntry *cur = NULL;
                                if (SUCCEEDED(IIterator_AppListEntry_get_Current( it, &cur )) && cur)
                                {
                                    iter_cnt++;
                                    IAppListEntry_Release( cur );
                                }
                                IIterator_AppListEntry_MoveNext( it, &has );
                            }
                            ok( iter_cnt == 1, "expected 1 iterated AppListEntry, got %u\n", iter_cnt );
                            IIterator_AppListEntry_Release( it );
                        }
                        IIterable_AppListEntry_Release( itbl );
                    }

                    IVectorView_AppListEntry_Release( entries );
                }
                IAsyncOperation_IVectorView_AppListEntry_Release( op );
            }
            IPackage3_Release( pkg3 );
        }

        hr = IPackage_QueryInterface( pkg, &IID_IPackage4, (void **)&pkg4 );
        ok( hr == S_OK && pkg4 != NULL, "QI IPackage4 failed: %#lx\n", hr );
        if (pkg4)
        {
            hr = IPackage4_VerifyContentIntegrityAsync( pkg4, &verify_op );
            ok( hr == S_OK && verify_op != NULL, "VerifyContentIntegrityAsync failed: %#lx\n", hr );
            if (verify_op)
            {
                hr = IAsyncOperation_boolean_GetResults( verify_op, &verified );
                ok( hr == S_OK && verified, "VerifyContentIntegrityAsync GetResults failed: hr=%#lx val=%d\n", hr, verified );
                IAsyncOperation_boolean_Release( verify_op );
            }
            IPackage4_Release( pkg4 );
        }

        hr = IPackage_QueryInterface( pkg, &IID_IPackage8, (void **)&pkg8 );
        ok( hr == S_OK && pkg8 != NULL, "QI IPackage8 failed: %#lx\n", hr );
        if (pkg8)
        {
            hr = IPackage8_GetAppListEntries( pkg8, &sync_entries );
            ok( hr == S_OK && sync_entries != NULL, "IPackage8::GetAppListEntries failed: %#lx\n", hr );
            if (sync_entries)
            {
                count = 99;
                IVectorView_AppListEntry_get_Size( sync_entries, &count );
                ok( count == 1, "expected 1 sync AppListEntry, got %u\n", count );
                IVectorView_AppListEntry_Release( sync_entries );
            }
            IPackage8_Release( pkg8 );
        }

        hr = IPackage_QueryInterface( pkg, &IID_IPackage9, (void **)&pkg9 );
        ok( hr == S_OK && pkg9 != NULL, "QI IPackage9 failed: %#lx\n", hr );
        if (pkg9) IPackage9_Release( pkg9 );

        IPackage_Release( pkg );
        pkg = NULL;
    }

    /* 2. Hidden-only package (AppListEntry="none") should return 0 entries */
    WindowsCreateString( hidden_full, wcslen( hidden_full ), &hstr );
    hr = IPackageManager_FindPackageByUserSecurityIdPackageFullName( pm, hsid, hstr, &pkg );
    WindowsDeleteString( hstr );
    ok( hr == S_OK && pkg != NULL, "FindPackage(hidden_full) failed: %#lx\n", hr );
    if (pkg)
    {
        if (SUCCEEDED(IPackage_QueryInterface( pkg, &IID_IPackage3, (void **)&pkg3 )) && pkg3)
        {
            IAsyncOperation_IVectorView_AppListEntry *op = NULL;
            IVectorView_AppListEntry *entries = NULL;
            UINT32 count = 99;
            hr = IPackage3_GetAppListEntriesAsync( pkg3, &op );
            ok( hr == S_OK && op != NULL, "GetAppListEntriesAsync(hidden) failed: %#lx\n", hr );
            if (op)
            {
                hr = IAsyncOperation_IVectorView_AppListEntry_GetResults( op, &entries );
                ok( hr == S_OK && entries != NULL, "GetResults(hidden) failed: %#lx\n", hr );
                if (entries)
                {
                    IVectorView_AppListEntry_get_Size( entries, &count );
                    ok( count == 0, "expected 0 AppListEntries for AppListEntry=none pkg, got %u\n", count );
                    IVectorView_AppListEntry_Release( entries );
                }
                IAsyncOperation_IVectorView_AppListEntry_Release( op );
            }
            IPackage3_Release( pkg3 );
        }
        IPackage_Release( pkg );
        pkg = NULL;
    }

    /* 3. ResourcePackage=1 should report IsResourcePackage=TRUE and filter under PackageTypes_Main vs Resource */
    WindowsCreateString( res_full, wcslen( res_full ), &hstr );
    hr = IPackageManager_FindPackageByUserSecurityIdPackageFullName( pm, hsid, hstr, &pkg );
    WindowsDeleteString( hstr );
    ok( hr == S_OK && pkg != NULL, "FindPackage(res_full) failed: %#lx\n", hr );
    if (pkg)
    {
        IPackage2 *pkg2 = NULL;
        boolean is_res = FALSE;
        hr = IPackage_QueryInterface( pkg, &IID_IPackage2, (void **)&pkg2 );
        ok( hr == S_OK && pkg2 != NULL, "QI IPackage2(res_full) failed: %#lx\n", hr );
        if (pkg2)
        {
            hr = IPackage2_get_IsResourcePackage( pkg2, &is_res );
            ok( hr == S_OK && is_res, "expected IsResourcePackage=TRUE, got %d (hr=%#lx)\n", is_res, hr );
            IPackage2_Release( pkg2 );
        }
        IPackage_Release( pkg );
        pkg = NULL;
    }
    if (pm2)
    {
        IIterable_Package *iter = NULL;
        IIterator_Package *it = NULL;
        boolean found_in_main = FALSE, found_in_res = FALSE, has = FALSE;

        hr = IPackageManager2_FindPackagesByUserSecurityIdWithPackageTypes( pm2, hsid, PackageTypes_Main, &iter );
        ok( hr == S_OK && iter != NULL, "FindPackages(Main) failed: %#lx\n", hr );
        if (iter)
        {
            if (SUCCEEDED(IIterable_Package_First( iter, &it )) && it)
            {
                IIterator_Package_get_HasCurrent( it, &has );
                while (has)
                {
                    IPackage *p = NULL;
                    if (SUCCEEDED(IIterator_Package_get_Current( it, &p )) && p)
                    {
                        IPackageId *pid = NULL;
                        HSTRING fn = NULL;
                        if (SUCCEEDED(IPackage_get_Id( p, &pid )) && pid)
                        {
                            if (SUCCEEDED(IPackageId_get_FullName( pid, &fn )) && fn)
                            {
                                if (!wcscmp( WindowsGetStringRawBuffer( fn, NULL ), res_full )) found_in_main = TRUE;
                                WindowsDeleteString( fn );
                            }
                            IPackageId_Release( pid );
                        }
                        IPackage_Release( p );
                    }
                    IIterator_Package_MoveNext( it, &has );
                }
                IIterator_Package_Release( it );
            }
            IIterable_Package_Release( iter );
        }
        ok( !found_in_main, "ResourcePackage should not appear in PackageTypes_Main\n" );

        iter = NULL;
        hr = IPackageManager2_FindPackagesByUserSecurityIdWithPackageTypes( pm2, hsid, PackageTypes_Resource, &iter );
        ok( hr == S_OK && iter != NULL, "FindPackages(Resource) failed: %#lx\n", hr );
        if (iter)
        {
            if (SUCCEEDED(IIterable_Package_First( iter, &it )) && it)
            {
                IIterator_Package_get_HasCurrent( it, &has );
                while (has)
                {
                    IPackage *p = NULL;
                    if (SUCCEEDED(IIterator_Package_get_Current( it, &p )) && p)
                    {
                        IPackageId *pid = NULL;
                        HSTRING fn = NULL;
                        if (SUCCEEDED(IPackage_get_Id( p, &pid )) && pid)
                        {
                            if (SUCCEEDED(IPackageId_get_FullName( pid, &fn )) && fn)
                            {
                                if (!wcscmp( WindowsGetStringRawBuffer( fn, NULL ), res_full )) found_in_res = TRUE;
                                WindowsDeleteString( fn );
                            }
                            IPackageId_Release( pid );
                        }
                        IPackage_Release( p );
                    }
                    IIterator_Package_MoveNext( it, &has );
                }
                IIterator_Package_Release( it );
            }
            IIterable_Package_Release( iter );
        }
        ok( found_in_res, "ResourcePackage should appear in PackageTypes_Resource\n" );
    }

    WindowsDeleteString( hsid );
    if (pm2) IPackageManager2_Release( pm2 );
    if (pm) IPackageManager_Release( pm );

cleanup:
    delete_test_reg_pkg( res_full );
    delete_test_reg_pkg( hidden_full );
    delete_test_reg_pkg( visible_full );
    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", visible_dir );
    DeleteFileW( manifest_path );
    swprintf( manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", hidden_dir );
    DeleteFileW( manifest_path );
    RemoveDirectoryW( visible_dir );
    RemoveDirectoryW( hidden_dir );
}

START_TEST(deployment)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed: %#lx\n", hr );

    test_package_manager_queries();
    test_add_package_options();
    test_package_app_list_entries();

    RoUninitialize();
}
