/*
 * AppX Deployment Service (AppXSvc / AppXDeploymentServer.dll)
 *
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

#include <stdarg.h>
#include <stdio.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winsvc.h"
#include "winerror.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appx);

static SERVICE_STATUS_HANDLE appxsvc_status_handle;
static HANDLE appxsvc_stop_event;
static volatile LONG appxsvc_last_deploy_hr = S_OK;

static void appxsvc_update_status( DWORD state, DWORD wait_hint )
{
    SERVICE_STATUS status;

    if (!appxsvc_status_handle) return;

    status.dwServiceType = SERVICE_WIN32_SHARE_PROCESS;
    status.dwCurrentState = state;
    status.dwControlsAccepted = (state == SERVICE_RUNNING)
        ? (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN)
        : 0;
    status.dwWin32ExitCode = NO_ERROR;
    status.dwServiceSpecificExitCode = 0;
    status.dwCheckPoint = 0;
    status.dwWaitHint = wait_hint;

    SetServiceStatus( appxsvc_status_handle, &status );
}

static DWORD WINAPI appxsvc_ctrl_handler( DWORD control, DWORD event_type, void *event_data, void *ctx )
{
    TRACE( "(%#lx, %#lx, %p, %p)\n", control, event_type, event_data, ctx );

    switch (control)
    {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        appxsvc_update_status( SERVICE_STOP_PENDING, 3000 );
        if (appxsvc_stop_event)
            SetEvent( appxsvc_stop_event );
        return NO_ERROR;

    case SERVICE_CONTROL_INTERROGATE:
        appxsvc_update_status( SERVICE_RUNNING, 0 );
        return NO_ERROR;

    default:
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

static void appxsvc_init_store_layout( void )
{
    HKEY hk = NULL;

    CreateDirectoryW( L"C:\\Program Files\\WindowsApps", NULL );
    if (RegCreateKeyExW( HKEY_LOCAL_MACHINE, L"Software\\Wine\\AppX\\Packages", 0, NULL, 0,
                         KEY_WRITE, NULL, &hk, NULL ) == ERROR_SUCCESS)
        RegCloseKey( hk );
}

void WINAPI ServiceMain( DWORD argc, LPWSTR *argv )
{
    TRACE( "starting AppXSvc (%lu, %p)\n", argc, argv );

    appxsvc_status_handle = RegisterServiceCtrlHandlerExW( L"AppXSvc", appxsvc_ctrl_handler, NULL );
    if (!appxsvc_status_handle)
    {
        ERR( "RegisterServiceCtrlHandlerExW failed: %lu\n", GetLastError() );
        return;
    }

    appxsvc_update_status( SERVICE_START_PENDING, 3000 );
    appxsvc_init_store_layout();

    appxsvc_stop_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    if (!appxsvc_stop_event)
    {
        appxsvc_update_status( SERVICE_STOPPED, 0 );
        return;
    }

    appxsvc_update_status( SERVICE_RUNNING, 0 );

    WaitForSingleObject( appxsvc_stop_event, INFINITE );

    CloseHandle( appxsvc_stop_event );
    appxsvc_stop_event = NULL;

    appxsvc_update_status( SERVICE_STOPPED, 0 );
    TRACE( "exiting AppXSvc\n" );
}

void WINAPI SvchostPushServiceGlobals( void *globals )
{
    TRACE( "(%p)\n", globals );
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    return appxsvc_stop_event ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    FIXME( "(%s, %p) stub!\n", debugstr_hstring(classid), factory );
    if (!factory) return E_POINTER;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI IsPackageInstalledInternal( const WCHAR *package_full_name, BOOL *installed )
{
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    WCHAR key_path[512];
    int r;

    TRACE( "(%s, %p)\n", debugstr_w(package_full_name), installed );
    if (!package_full_name || !installed) return E_INVALIDARG;
    *installed = FALSE;

    if (wcslen( package_full_name ) > 256) return S_OK;
    swprintf( key_path, ARRAY_SIZE(key_path), L"Software\\Wine\\AppX\\Packages\\%s", package_full_name );

    for (r = 0; r < 2; r++)
    {
        HKEY hk = NULL;
        if (RegOpenKeyExW( roots[r], key_path, 0, KEY_READ, &hk ) == ERROR_SUCCESS)
        {
            RegCloseKey( hk );
            *installed = TRUE;
            return S_OK;
        }
    }
    return S_OK;
}

void *WINAPI PackageRepositoryAllocate( SIZE_T size )
{
    return CoTaskMemAlloc( size );
}

void WINAPI PackageRepositoryFree( void *ptr )
{
    CoTaskMemFree( ptr );
}

HRESULT WINAPI GetDeploymentError( HRESULT *error_out )
{
    if (!error_out) return E_INVALIDARG;
    *error_out = (HRESULT)appxsvc_last_deploy_hr;
    return S_OK;
}

HRESULT WINAPI SetDeploymentError( HRESULT hr, const WCHAR *text )
{
    TRACE( "(%#lx, %s)\n", hr, debugstr_w(text) );
    InterlockedExchange( &appxsvc_last_deploy_hr, (LONG)hr );
    return S_OK;
}

HRESULT WINAPI AddToPurgeList( const WCHAR *path )
{
    TRACE( "(%s)\n", debugstr_w(path) );
    return S_OK;
}

HRESULT WINAPI AppXApplyTrustLabelToFolder( const WCHAR *folder, void *ctx )
{
    TRACE( "(%s, %p)\n", debugstr_w(folder), ctx );
    return S_OK;
}

HRESULT WINAPI AppXSetTrustLabelOnPackage( const WCHAR *pkg, void *ctx )
{
    TRACE( "(%s, %p)\n", debugstr_w(pkg), ctx );
    return S_OK;
}

HRESULT WINAPI IsPackagingExtensionBeingServiced( BOOL *servicing )
{
    TRACE( "(%p)\n", servicing );
    if (!servicing) return E_INVALIDARG;
    *servicing = FALSE;
    return S_OK;
}

HRESULT WINAPI CancelDeploymentImplementation( void *a1 ) { FIXME( "(%p) stub\n", a1 ); return E_NOTIMPL; }
HRESULT WINAPI CreateCanonicalPriFileImplementation( void *a1, void *a2, void *a3, void *a4 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI CreateWnfStateNameImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI EnumPackagesByUserSidInternal( void *a1, void *a2, void *a3, void *a4 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI EnumPackagesByUserSidNamePublisherInternal( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI EnumPackagesByUserSidPackageFamilyNameInternal( void *a1, void *a2, void *a3, void *a4, void *a5 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI EnumProvisionedPackagesInternal( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI EnumVisibilityByPackageFullNameInternal( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI FindPackageByUserSidPackageFullNameInternal( void *a1, void *a2, void *a3, void *a4 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GenerateBytecodeForPackageImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GenerateBytecodeForPackagesImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GetApplicability5Implementation( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GetApplicabilityImplementation( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GetPackageFilesDiskUsageImplementation( void *a1, void *a2, void *a3, void *a4 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GetPackageFilesDiskUsagePerVolumeImplementation( void *a1, void *a2, void *a3, void *a4, void *a5 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI GetSessionIdsOwnedByUser( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI MergeSystemResourceFilesImplementation( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI PackageStatusOperationImplementation( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI PackageVolumeStatusImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI RDSRecoverRequestsImplementation( void ) { TRACE( "()\n" ); return S_OK; }
HRESULT WINAPI RepairResourcesPriAclsImplementation( void *a1 ) { TRACE( "(%p)\n", a1 ); return S_OK; }
HRESULT WINAPI RequestPackageOperationImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI ServerSideRequestContentGroupsImplementation( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI SetPackageStatusBlockingForUserImplementation( void *a1, void *a2, void *a3 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI SetPackageStatusBlockingImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
HRESULT WINAPI StartDeploymentImplementation( void *a1, void *a2 ) { FIXME( "stub\n" ); return E_NOTIMPL; }
