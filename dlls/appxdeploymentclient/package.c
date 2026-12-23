/* WinRT Windows.Management.Deployment.PackageManager Implementation
 *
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

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appx);

struct deployment_result
{
    IDeploymentResult IDeploymentResult_iface;
    IDeploymentResult2 IDeploymentResult2_iface;
    LONG ref;
    HRESULT extended_error;
    GUID activity_id;
    HSTRING error_text;
    boolean is_registered;
};

static inline struct deployment_result *impl_from_IDeploymentResult( IDeploymentResult *iface )
{
    return CONTAINING_RECORD( iface, struct deployment_result, IDeploymentResult_iface );
}

static HRESULT WINAPI deployment_result_QueryInterface( IDeploymentResult *iface, REFIID iid, void **out )
{
    struct deployment_result *impl = impl_from_IDeploymentResult( iface );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IDeploymentResult ))
    {
        *out = &impl->IDeploymentResult_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDeploymentResult2 ))
    {
        *out = &impl->IDeploymentResult2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI deployment_result_AddRef( IDeploymentResult *iface )
{
    struct deployment_result *impl = impl_from_IDeploymentResult( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI deployment_result_Release( IDeploymentResult *iface )
{
    struct deployment_result *impl = impl_from_IDeploymentResult( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->error_text) WindowsDeleteString( impl->error_text );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI deployment_result_GetIids( IDeploymentResult *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI deployment_result_GetRuntimeClassName( IDeploymentResult *iface, HSTRING *class_name )
{
    return WindowsCreateString( RuntimeClass_Windows_Management_Deployment_DeploymentResult,
                                wcslen( RuntimeClass_Windows_Management_Deployment_DeploymentResult ),
                                class_name );
}

static HRESULT WINAPI deployment_result_GetTrustLevel( IDeploymentResult *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI deployment_result_get_ErrorText( IDeploymentResult *iface, HSTRING *value )
{
    struct deployment_result *impl = impl_from_IDeploymentResult( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->error_text, value );
}

static HRESULT WINAPI deployment_result_get_ActivityId( IDeploymentResult *iface, GUID *value )
{
    struct deployment_result *impl = impl_from_IDeploymentResult( iface );
    if (!value) return E_POINTER;
    *value = impl->activity_id;
    return S_OK;
}

static HRESULT WINAPI deployment_result_get_ExtendedErrorCode( IDeploymentResult *iface, HRESULT *value )
{
    struct deployment_result *impl = impl_from_IDeploymentResult( iface );
    if (!value) return E_POINTER;
    *value = impl->extended_error;
    return S_OK;
}

static const struct IDeploymentResultVtbl deployment_result_vtbl =
{
    deployment_result_QueryInterface,
    deployment_result_AddRef,
    deployment_result_Release,
    deployment_result_GetIids,
    deployment_result_GetRuntimeClassName,
    deployment_result_GetTrustLevel,
    deployment_result_get_ErrorText,
    deployment_result_get_ActivityId,
    deployment_result_get_ExtendedErrorCode,
};

DEFINE_IINSPECTABLE( deployment_result2, IDeploymentResult2, struct deployment_result, IDeploymentResult_iface );

static HRESULT WINAPI deployment_result2_get_IsRegistered( IDeploymentResult2 *iface, boolean *value )
{
    struct deployment_result *impl = impl_from_IDeploymentResult2( iface );
    if (!value) return E_POINTER;
    *value = impl->is_registered;
    return S_OK;
}

static const struct IDeploymentResult2Vtbl deployment_result2_vtbl =
{
    deployment_result2_QueryInterface,
    deployment_result2_AddRef,
    deployment_result2_Release,
    deployment_result2_GetIids,
    deployment_result2_GetRuntimeClassName,
    deployment_result2_GetTrustLevel,
    deployment_result2_get_IsRegistered,
};

static HRESULT create_deployment_result( HRESULT ext_hr, const WCHAR *err_text, IDeploymentResult **out )
{
    struct deployment_result *impl;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IDeploymentResult_iface.lpVtbl = &deployment_result_vtbl;
    impl->IDeploymentResult2_iface.lpVtbl = &deployment_result2_vtbl;
    impl->ref = 1;
    impl->extended_error = ext_hr;
    impl->is_registered = SUCCEEDED( ext_hr );
    CoCreateGuid( &impl->activity_id );
    if (err_text && *err_text)
        WindowsCreateString( err_text, (UINT32)wcslen( err_text ), &impl->error_text );
    *out = &impl->IDeploymentResult_iface;
    return S_OK;
}

struct deployment_async_op
{
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IDeploymentResult *result;
    IAsyncOperationProgressHandler_DeploymentResult_DeploymentProgress *progress_handler;
    IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress *completed_handler;
};

static LONG next_async_op_id = 1;

static inline struct deployment_async_op *impl_from_IAsyncOp(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface )
{
    return CONTAINING_RECORD( iface, struct deployment_async_op, IAsyncOp_iface );
}

static inline struct deployment_async_op *impl_from_IAsyncInfo( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct deployment_async_op, IAsyncInfo_iface );
}

static HRESULT WINAPI async_op_QueryInterface(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface, REFIID iid, void **out )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress ))
    {
        *out = &impl->IAsyncOp_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_op_AddRef(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI async_op_Release(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IDeploymentResult_Release( impl->result );
        if (impl->progress_handler)
            impl->progress_handler->lpVtbl->Release( impl->progress_handler );
        if (impl->completed_handler)
            IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress_Release( impl->completed_handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI async_op_GetIids(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI async_op_GetRuntimeClassName(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Management.Deployment.DeploymentResult, Windows.Management.Deployment.DeploymentProgress>";
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI async_op_GetTrustLevel(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_op_put_Progress(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface,
    IAsyncOperationProgressHandler_DeploymentResult_DeploymentProgress *handler )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    if (impl->progress_handler) impl->progress_handler->lpVtbl->Release( impl->progress_handler );
    impl->progress_handler = handler;
    if (handler) handler->lpVtbl->AddRef( handler );
    return S_OK;
}

static HRESULT WINAPI async_op_get_Progress(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface,
    IAsyncOperationProgressHandler_DeploymentResult_DeploymentProgress **handler )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    if (!handler) return E_POINTER;
    *handler = impl->progress_handler;
    if (*handler) (*handler)->lpVtbl->AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI async_op_put_Completed(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface,
    IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress *handler )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    if (impl->completed_handler)
        IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress_Release( impl->completed_handler );
    impl->completed_handler = handler;
    if (handler)
    {
        IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress_AddRef( handler );
        IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress_Invoke( handler, iface, impl->status );
    }
    return S_OK;
}

static HRESULT WINAPI async_op_get_Completed(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface,
    IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress **handler )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    if (!handler) return E_POINTER;
    *handler = impl->completed_handler;
    if (*handler)
        IAsyncOperationWithProgressCompletedHandler_DeploymentResult_DeploymentProgress_AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI async_op_GetResults(
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress *iface, IDeploymentResult **results )
{
    struct deployment_async_op *impl = impl_from_IAsyncOp( iface );
    if (!results) return E_POINTER;
    *results = impl->result;
    if (*results) IDeploymentResult_AddRef( *results );
    return S_OK;
}

static const struct IAsyncOperationWithProgress_DeploymentResult_DeploymentProgressVtbl async_op_vtbl =
{
    async_op_QueryInterface,
    async_op_AddRef,
    async_op_Release,
    async_op_GetIids,
    async_op_GetRuntimeClassName,
    async_op_GetTrustLevel,
    async_op_put_Progress,
    async_op_get_Progress,
    async_op_put_Completed,
    async_op_get_Completed,
    async_op_GetResults,
};

static HRESULT WINAPI async_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    return async_op_QueryInterface( &impl->IAsyncOp_iface, iid, out );
}

static ULONG WINAPI async_info_AddRef( IAsyncInfo *iface )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    return async_op_AddRef( &impl->IAsyncOp_iface );
}

static ULONG WINAPI async_info_Release( IAsyncInfo *iface )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    return async_op_Release( &impl->IAsyncOp_iface );
}

static HRESULT WINAPI async_info_GetIids( IAsyncInfo *iface, ULONG *iid_count, IID **iids )
{
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI async_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *class_name )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    return async_op_GetRuntimeClassName( &impl->IAsyncOp_iface, class_name );
}

static HRESULT WINAPI async_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *trust_level )
{
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI async_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    if (!status) return E_POINTER;
    *status = impl->status;
    return S_OK;
}

static HRESULT WINAPI async_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct deployment_async_op *impl = impl_from_IAsyncInfo( iface );
    if (!error_code) return E_POINTER;
    *error_code = impl->error_code;
    return S_OK;
}

static HRESULT WINAPI async_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI async_info_Close( IAsyncInfo *iface )
{
    return S_OK;
}

static const struct IAsyncInfoVtbl async_info_vtbl =
{
    async_info_QueryInterface,
    async_info_AddRef,
    async_info_Release,
    async_info_GetIids,
    async_info_GetRuntimeClassName,
    async_info_GetTrustLevel,
    async_info_get_Id,
    async_info_get_Status,
    async_info_get_ErrorCode,
    async_info_Cancel,
    async_info_Close,
};

static HRESULT create_completed_deployment_op( HRESULT hr_res, const WCHAR *err_text,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **out )
{
    struct deployment_async_op *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOp_iface.lpVtbl = &async_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_async_op_id );
    impl->status = SUCCEEDED( hr_res ) ? Completed : Error;
    impl->error_code = hr_res;

    hr = create_deployment_result( hr_res, err_text, &impl->result );
    if (FAILED( hr ))
    {
        free( impl );
        return hr;
    }

    *out = &impl->IAsyncOp_iface;
    return S_OK;
}

static int uri_hex_digit( WCHAR c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static BOOL uri_to_local_path( IUriRuntimeClass *uri, WCHAR *out, size_t cap )
{
    HSTRING raw = NULL;
    const WCHAR *s;
    UINT32 len = 0;
    const WCHAR *p;
    size_t o = 0;

    if (!uri || !out || cap == 0) return FALSE;
    out[0] = 0;

    if (FAILED( IUriRuntimeClass_get_AbsoluteUri( uri, &raw ) ) || !raw)
        return FALSE;

    s = WindowsGetStringRawBuffer( raw, &len );
    if (!s || !len)
    {
        WindowsDeleteString( raw );
        return FALSE;
    }

    p = s;
    if (!wcsnicmp( p, L"file:///", 8 ))
        p += 8;
    else if (!wcsnicmp( p, L"file://localhost/", 17 ))
        p += 17;
    else if (!wcsnicmp( p, L"file://", 7 ))
        p += 7;

    /* Unescape %XX and convert '/' to '\\' */
    while (*p && o + 1 < cap)
    {
        if (*p == '%' && p[1] && p[2])
        {
            int hi = uri_hex_digit( p[1] );
            int lo = uri_hex_digit( p[2] );
            if (hi >= 0 && lo >= 0)
            {
                out[o++] = (WCHAR)((hi << 4) | lo);
                p += 3;
                continue;
            }
        }
        out[o++] = (*p == '/') ? '\\' : *p;
        p++;
    }
    out[o] = 0;

    WindowsDeleteString( raw );
    return out[0] != 0;
}

static HRESULT run_msixinstaller_cmd( const WCHAR *args )
{
    WCHAR sysdir[MAX_PATH], cmd[MAX_PATH + 1024];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD exit_code = 1;

    if (!GetSystemDirectoryW( sysdir, ARRAY_SIZE(sysdir) ))
        wcscpy( sysdir, L"C:\\windows\\system32" );

    swprintf( cmd, ARRAY_SIZE(cmd), L"\"%s\\msixinstaller.exe\" %s", sysdir, args );
    if (!CreateProcessW( NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi ))
        return HRESULT_FROM_WIN32( GetLastError() );

    WaitForSingleObject( pi.hProcess, 120000 );
    GetExitCodeProcess( pi.hProcess, &exit_code );
    CloseHandle( pi.hProcess );
    CloseHandle( pi.hThread );
    return exit_code == 0 ? S_OK : E_FAIL;
}

static HRESULT deploy_deps_and_uri_async( IUriRuntimeClass *uri, IIterable_Uri *dependencies,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    WCHAR path[MAX_PATH * 2];
    WCHAR args[MAX_PATH * 2 + 32];
    HRESULT hr;

    if (!uri || !operation) return E_INVALIDARG;

    if (dependencies)
    {
        IIterator_Uri *it = NULL;
        if (SUCCEEDED( IIterable_Uri_First( dependencies, &it ) ) && it)
        {
            boolean has_cur = FALSE;
            while (SUCCEEDED( IIterator_Uri_get_HasCurrent( it, &has_cur ) ) && has_cur)
            {
                IUriRuntimeClass *dep_uri = NULL;
                if (SUCCEEDED( IIterator_Uri_get_Current( it, &dep_uri ) ) && dep_uri)
                {
                    if (uri_to_local_path( dep_uri, path, ARRAY_SIZE(path) ))
                    {
                        swprintf( args, ARRAY_SIZE(args), L"/q /i \"%s\"", path );
                        hr = run_msixinstaller_cmd( args );
                        if (FAILED( hr ))
                            WARN( "Dependency package %s install returned %#lx\n", debugstr_w(path), hr );
                    }
                    IUriRuntimeClass_Release( dep_uri );
                }
                if (FAILED( IIterator_Uri_MoveNext( it, &has_cur ) ) || !has_cur)
                    break;
            }
            IIterator_Uri_Release( it );
        }
    }

    if (!uri_to_local_path( uri, path, ARRAY_SIZE(path) ))
        return create_completed_deployment_op( E_INVALIDARG, L"Invalid package URI", operation );

    swprintf( args, ARRAY_SIZE(args), L"/q /i \"%s\"", path );
    hr = run_msixinstaller_cmd( args );
    return create_completed_deployment_op( hr, SUCCEEDED( hr ) ? L"" : L"MSIX package installation failed", operation );
}

static HRESULT remove_pkg_async( HSTRING name, RemovalOptions options,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    const WCHAR *pkg_name;
    WCHAR args[512];
    HRESULT hr;

    if (!name || !operation) return E_INVALIDARG;
    pkg_name = WindowsGetStringRawBuffer( name, NULL );
    if (!pkg_name || !*pkg_name)
        return create_completed_deployment_op( E_INVALIDARG, L"Empty package name", operation );

    swprintf( args, ARRAY_SIZE(args), L"/q /u \"%s\"%s", pkg_name,
              (options & RemovalOptions_PreserveApplicationData) ? L" /preserve-data" : L"" );
    hr = run_msixinstaller_cmd( args );
    return create_completed_deployment_op( hr, SUCCEEDED( hr ) ? L"" : L"MSIX package removal failed", operation );
}

struct package_manager
{
    IPackageManager IPackageManager_iface;
    IPackageManager2 IPackageManager2_iface;
    IPackageManager3 IPackageManager3_iface;
    IPackageManager4 IPackageManager4_iface;
    IPackageManager9 IPackageManager9_iface;
    LONG ref;
};

static inline struct package_manager *impl_from_IPackageManager( IPackageManager *iface )
{
    return CONTAINING_RECORD( iface, struct package_manager, IPackageManager_iface );
}

static HRESULT WINAPI package_manager_QueryInterface( IPackageManager *iface, REFIID iid, void **out )
{
    struct package_manager *impl = impl_from_IPackageManager( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IPackageManager ))
    {
        *out = &impl->IPackageManager_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IPackageManager2 ))
    {
        *out = &impl->IPackageManager2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IPackageManager3 ))
    {
        *out = &impl->IPackageManager3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IPackageManager4 ))
    {
        *out = &impl->IPackageManager4_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IPackageManager9 ))
    {
        *out = &impl->IPackageManager9_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI package_manager_AddRef( IPackageManager *iface )
{
    struct package_manager *impl = impl_from_IPackageManager( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI package_manager_Release( IPackageManager *iface )
{
    struct package_manager *impl = impl_from_IPackageManager( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI package_manager_GetIids( IPackageManager *iface, ULONG *iid_count, IID **iids )
{
    IID *arr;

    if (!iid_count || !iids) return E_POINTER;
    if (!(arr = CoTaskMemAlloc( 5 * sizeof(*arr) ))) return E_OUTOFMEMORY;
    arr[0] = IID_IPackageManager;
    arr[1] = IID_IPackageManager2;
    arr[2] = IID_IPackageManager3;
    arr[3] = IID_IPackageManager4;
    arr[4] = IID_IPackageManager9;
    *iids = arr;
    *iid_count = 5;
    return S_OK;
}

static HRESULT WINAPI package_manager_GetRuntimeClassName( IPackageManager *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_Management_Deployment_PackageManager,
                                (UINT32)wcslen( RuntimeClass_Windows_Management_Deployment_PackageManager ),
                                class_name );
}

static HRESULT WINAPI package_manager_GetTrustLevel( IPackageManager *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI package_manager_AddPackageAsync( IPackageManager *iface, IUriRuntimeClass *uri,
    IIterable_Uri *dependencies, DeploymentOptions options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, dependencies %p, options %d, operation %p.\n", iface, uri, dependencies, options, operation );
    return deploy_deps_and_uri_async( uri, dependencies, operation );
}

static HRESULT WINAPI package_manager_UpdatePackageAsync( IPackageManager *iface, IUriRuntimeClass *uri, IIterable_Uri *dependencies,
    DeploymentOptions options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, dependencies %p, options %d, operation %p.\n", iface, uri, dependencies, options, operation );
    return deploy_deps_and_uri_async( uri, dependencies, operation );
}

static HRESULT WINAPI package_manager_RemovePackageAsync( IPackageManager *iface, HSTRING name,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, name %s, operation %p.\n", iface, debugstr_hstring(name), operation );
    return remove_pkg_async( name, RemovalOptions_None, operation );
}

static HRESULT WINAPI package_manager_StagePackageAsync( IPackageManager *iface, IUriRuntimeClass *uri, IIterable_Uri *dependencies,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, dependencies %p, operation %p.\n", iface, uri, dependencies, operation );
    return deploy_deps_and_uri_async( uri, dependencies, operation );
}

static HRESULT WINAPI package_manager_RegisterPackageAsync( IPackageManager *iface, IUriRuntimeClass *uri, IIterable_Uri *dependencies,
    DeploymentOptions options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, dependencies %p, options %d, operation %p.\n", iface, uri, dependencies, options, operation );
    return deploy_deps_and_uri_async( uri, dependencies, operation );
}

static HRESULT WINAPI package_manager_FindPackages( IPackageManager *iface, IIterable_Package **packages )
{
    TRACE( "iface %p, packages %p.\n", iface, packages );
    if (!packages) return E_POINTER;
    return find_installed_packages( NULL, NULL, NULL, NULL, NULL, PackageTypes_Main, NULL, packages );
}

static HRESULT WINAPI package_manager_FindPackagesByUserSecurityId( IPackageManager *iface, HSTRING sid, IIterable_Package **packages )
{
    TRACE( "iface %p, sid %s, packages %p.\n", iface, debugstr_hstring(sid), packages );
    if (!packages) return E_POINTER;
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL, NULL, NULL,
                                    PackageTypes_Main, NULL, packages );
}

static HRESULT WINAPI package_manager_FindPackagesByNamePublisher( IPackageManager *iface, HSTRING name, HSTRING publisher, IIterable_Package **packages )
{
    TRACE( "iface %p, name %s, publisher %s, packages %p.\n", iface, debugstr_hstring(name), debugstr_hstring(publisher), packages );
    if (!packages) return E_POINTER;
    if (!name || !publisher) return E_INVALIDARG;
    return find_installed_packages( NULL, WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( publisher, NULL ), NULL, NULL,
                                    PackageTypes_Main, NULL, packages );
}

static HRESULT WINAPI package_manager_FindPackagesByUserSecurityIdNamePublisher( IPackageManager *iface, HSTRING sid,
    HSTRING name, HSTRING publisher, IIterable_Package **packages )
{
    TRACE( "iface %p, sid %s, name %s, publisher %s, packages %p.\n", iface, debugstr_hstring(sid), debugstr_hstring(name), debugstr_hstring(publisher), packages );
    if (!packages) return E_POINTER;
    if (!name || !publisher) return E_INVALIDARG;
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ),
                                    WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( publisher, NULL ), NULL, NULL,
                                    PackageTypes_Main, NULL, packages );
}

static HRESULT WINAPI package_manager_FindUsers( IPackageManager *iface, HSTRING name, IIterable_PackageUserInformation **users )
{
    TRACE( "iface %p, name %s, users %p.\n", iface, debugstr_hstring(name), users );
    return find_package_users( WindowsGetStringRawBuffer( name, NULL ), users );
}

static HRESULT WINAPI package_manager_SetPackageState( IPackageManager *iface, HSTRING name, PackageState state )
{
    TRACE( "iface %p, name %s, state %d.\n", iface, debugstr_hstring(name), state );
    if (!name) return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI package_manager_FindPackageByPackageFullName( IPackageManager *iface, HSTRING name, IPackage **package )
{
    TRACE( "iface %p, name %s, package %p.\n", iface, debugstr_hstring(name), package );
    return find_installed_package_by_full_name( WindowsGetStringRawBuffer( name, NULL ), package );
}

static HRESULT WINAPI package_manager_CleanupPackageForUserAsync( IPackageManager *iface, HSTRING name, HSTRING sid,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, name %s, sid %s, operation %p.\n", iface, debugstr_hstring(name), debugstr_hstring(sid), operation );
    return remove_pkg_async( name, RemovalOptions_None, operation );
}

static HRESULT WINAPI package_manager_FindPackagesByPackageFamilyName( IPackageManager *iface, HSTRING family_name,
    IIterable_Package **packages )
{
    TRACE( "iface %p, family_name %s, packages %p.\n", iface, debugstr_hstring(family_name), packages );
    if (!packages) return E_POINTER;
    if (!family_name) return E_INVALIDARG;
    return find_installed_packages( NULL, NULL, NULL, WindowsGetStringRawBuffer( family_name, NULL ), NULL,
                                    PackageTypes_All, NULL, packages );
}

static HRESULT WINAPI package_manager_FindPackagesByUserSecurityIdPackageFamilyName( IPackageManager *iface, HSTRING sid,
    HSTRING family_name, IIterable_Package **packages )
{
    TRACE( "iface %p, sid %s, family_name %s, packages %p.\n", iface, debugstr_hstring(sid), debugstr_hstring(family_name), packages );
    if (!packages) return E_POINTER;
    if (!family_name) return E_INVALIDARG;
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL,
                                    WindowsGetStringRawBuffer( family_name, NULL ), NULL,
                                    PackageTypes_All, NULL, packages );
}

static HRESULT WINAPI package_manager_FindPackageByUserSecurityIdPackageFullName( IPackageManager *iface, HSTRING sid, HSTRING name, IPackage **package )
{
    TRACE( "iface %p, sid %s, name %s, package %p.\n", iface, debugstr_hstring(sid), debugstr_hstring(name), package );
    return find_installed_package_by_full_name( WindowsGetStringRawBuffer( name, NULL ), package );
}

static const struct IPackageManagerVtbl package_manager_vtbl =
{
    package_manager_QueryInterface,
    package_manager_AddRef,
    package_manager_Release,
    /* IInspectable methods */
    package_manager_GetIids,
    package_manager_GetRuntimeClassName,
    package_manager_GetTrustLevel,
    /* IPackageManager methods */
    package_manager_AddPackageAsync,
    package_manager_UpdatePackageAsync,
    package_manager_RemovePackageAsync,
    package_manager_StagePackageAsync,
    package_manager_RegisterPackageAsync,
    package_manager_FindPackages,
    package_manager_FindPackagesByUserSecurityId,
    package_manager_FindPackagesByNamePublisher,
    package_manager_FindPackagesByUserSecurityIdNamePublisher,
    package_manager_FindUsers,
    package_manager_SetPackageState,
    package_manager_FindPackageByPackageFullName,
    package_manager_CleanupPackageForUserAsync,
    package_manager_FindPackagesByPackageFamilyName,
    package_manager_FindPackagesByUserSecurityIdPackageFamilyName,
    package_manager_FindPackageByUserSecurityIdPackageFullName
};

DEFINE_IINSPECTABLE( package_manager2, IPackageManager2, struct package_manager, IPackageManager_iface );

static HRESULT WINAPI package_manager2_RemovePackageWithOptionsAsync( IPackageManager2 *iface, HSTRING name, RemovalOptions options,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, name %s, options %d, operation %p.\n", iface, debugstr_hstring(name), options, operation );
    return remove_pkg_async( name, options, operation );
}

static HRESULT WINAPI package_manager2_StagePackageWithOptionsAsync( IPackageManager2 *iface, IUriRuntimeClass *uri, IIterable_Uri *dependencies,
    DeploymentOptions options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, dependencies %p, options %d, operation %p.\n", iface, uri, dependencies, options, operation );
    return deploy_deps_and_uri_async( uri, dependencies, operation );
}

static HRESULT WINAPI package_manager2_RegisterPackageByFullNameAsync( IPackageManager2 *iface, HSTRING name, IIterable_HSTRING *dependencies,
    DeploymentOptions options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    IPackage *pkg = NULL;
    HRESULT hr;

    TRACE( "iface %p, name %s, dependencies %p, options %d, operation %p.\n", iface, debugstr_hstring(name), dependencies, options, operation );
    if (!name || !operation) return E_INVALIDARG;
    hr = find_installed_package_by_full_name( WindowsGetStringRawBuffer( name, NULL ), &pkg );
    if (SUCCEEDED( hr ) && pkg)
    {
        IPackage_Release( pkg );
        return create_completed_deployment_op( S_OK, L"", operation );
    }
    return create_completed_deployment_op( HRESULT_FROM_WIN32( ERROR_NOT_FOUND ), L"Package not found", operation );
}

static HRESULT WINAPI package_manager2_FindPackagesWithPackageTypes( IPackageManager2 *iface, PackageTypes types, IIterable_Package **packages )
{
    TRACE( "iface %p, types %d, packages %p.\n", iface, types, packages );
    if (!packages) return E_POINTER;
    return find_installed_packages( NULL, NULL, NULL, NULL, NULL, types, NULL, packages );
}

static HRESULT WINAPI package_manager2_FindPackagesByUserSecurityIdWithPackageTypes( IPackageManager2 *iface, HSTRING sid,
    PackageTypes types, IIterable_Package **packages )
{
    TRACE( "iface %p, sid %s, types %d, packages %p.\n", iface, debugstr_hstring(sid), types, packages );
    if (!packages) return E_POINTER;
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL, NULL, NULL, types, NULL, packages );
}

static HRESULT WINAPI package_manager2_FindPackagesByNamePublisherWithPackageTypes( IPackageManager2 *iface, HSTRING name, HSTRING publisher,
    PackageTypes types, IIterable_Package **packages )
{
    TRACE( "iface %p, name %s, publisher %s, types %d, packages %p.\n", iface, debugstr_hstring(name), debugstr_hstring(publisher), types, packages );
    if (!packages) return E_POINTER;
    if (!name || !publisher) return E_INVALIDARG;
    return find_installed_packages( NULL, WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( publisher, NULL ), NULL, NULL, types, NULL, packages );
}

static HRESULT WINAPI package_manager2_FindPackagesByUserSecurityIdNamePublisherWithPackageTypes( IPackageManager2 *iface, HSTRING sid, HSTRING name,
    HSTRING publisher, PackageTypes types, IIterable_Package **packages )
{
    TRACE( "iface %p, sid %s, name %s, publisher %s, types %d, packages %p.\n", iface, debugstr_hstring(sid), debugstr_hstring(name), debugstr_hstring(publisher), types, packages );
    if (!packages) return E_POINTER;
    if (!name || !publisher) return E_INVALIDARG;
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ),
                                    WindowsGetStringRawBuffer( name, NULL ),
                                    WindowsGetStringRawBuffer( publisher, NULL ), NULL, NULL, types, NULL, packages );
}

static HRESULT WINAPI package_manager2_FindPackagesByPackageFamilyNameWithPackageTypes( IPackageManager2 *iface, HSTRING family_name, PackageTypes types,
   IIterable_Package **packages )
{
    TRACE( "iface %p, family_name %s, types %d, packages %p.\n", iface, debugstr_hstring(family_name), types, packages );
    if (!packages) return E_POINTER;
    if (!family_name) return E_INVALIDARG;
    return find_installed_packages( NULL, NULL, NULL, WindowsGetStringRawBuffer( family_name, NULL ), NULL, types, NULL, packages );
}

static HRESULT WINAPI package_manager2_FindPackagesByUserSecurityIdPackageFamilyNameWithPackageTypes( IPackageManager2 *iface, HSTRING sid, HSTRING family_name,
    PackageTypes types, IIterable_Package **packages )
{
    TRACE( "iface %p, sid %s, family_name %s, types %d, packages %p.\n", iface, debugstr_hstring(sid), debugstr_hstring(family_name), types, packages );
    if (!packages) return E_POINTER;
    if (!family_name) return E_INVALIDARG;
    return find_installed_packages( WindowsGetStringRawBuffer( sid, NULL ), NULL, NULL,
                                    WindowsGetStringRawBuffer( family_name, NULL ), NULL, types, NULL, packages );
}

static HRESULT WINAPI package_manager2_StageUserDataAsync( IPackageManager2 *iface, HSTRING name,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, name %s, operation %p.\n", iface, debugstr_hstring(name), operation );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static const struct IPackageManager2Vtbl package_manager2_vtbl =
{
    package_manager2_QueryInterface,
    package_manager2_AddRef,
    package_manager2_Release,
    /* IInspectable methods */
    package_manager2_GetIids,
    package_manager2_GetRuntimeClassName,
    package_manager2_GetTrustLevel,
    /* IPackageManager2 methods */
    package_manager2_RemovePackageWithOptionsAsync,
    package_manager2_StagePackageWithOptionsAsync,
    package_manager2_RegisterPackageByFullNameAsync,
    package_manager2_FindPackagesWithPackageTypes,
    package_manager2_FindPackagesByUserSecurityIdWithPackageTypes,
    package_manager2_FindPackagesByNamePublisherWithPackageTypes,
    package_manager2_FindPackagesByUserSecurityIdNamePublisherWithPackageTypes,
    package_manager2_FindPackagesByPackageFamilyNameWithPackageTypes,
    package_manager2_FindPackagesByUserSecurityIdPackageFamilyNameWithPackageTypes,
    package_manager2_StageUserDataAsync,
};

/* =========================================================================
 * IPackageManager3
 * ========================================================================= */

DEFINE_IINSPECTABLE( package_manager3, IPackageManager3, struct package_manager, IPackageManager_iface );

static HRESULT WINAPI package_manager3_AddPackageVolumeAsync( IPackageManager3 *iface, HSTRING store_path,
    IAsyncOperation_PackageVolume **operation )
{
    IPackageVolume *vol = NULL;
    HRESULT hr;

    TRACE( "iface %p, store_path %s, operation %p.\n", iface, debugstr_hstring(store_path), operation );
    if (!operation) return E_POINTER;
    if (FAILED( hr = create_package_volume_for_path( WindowsGetStringRawBuffer( store_path, NULL ), &vol ) ))
        return hr;
    hr = create_completed_volume_async( vol, operation );
    IPackageVolume_Release( vol );
    return hr;
}

static HRESULT WINAPI package_manager3_AddPackageToVolumeAsync( IPackageManager3 *iface, IUriRuntimeClass *uri,
    IIterable_Uri *deps, DeploymentOptions options, IPackageVolume *volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, deps %p, options %d, volume %p.\n", iface, uri, deps, options, volume );
    return deploy_deps_and_uri_async( uri, deps, operation );
}

static HRESULT WINAPI package_manager3_ClearPackageStatus( IPackageManager3 *iface, HSTRING full_name, PackageStatus status )
{
    TRACE( "iface %p, full_name %s, status %d.\n", iface, debugstr_hstring(full_name), status );
    return S_OK;
}

static HRESULT WINAPI package_manager3_RegisterPackageWithAppDataVolumeAsync( IPackageManager3 *iface, IUriRuntimeClass *uri,
    IIterable_Uri *deps, DeploymentOptions options, IPackageVolume *volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, deps %p, options %d, volume %p.\n", iface, uri, deps, options, volume );
    return deploy_deps_and_uri_async( uri, deps, operation );
}

static HRESULT WINAPI package_manager3_FindPackageVolumeByName( IPackageManager3 *iface, HSTRING name, IPackageVolume **volume )
{
    TRACE( "iface %p, name %s, volume %p.\n", iface, debugstr_hstring(name), volume );
    return create_default_package_volume( volume );
}

static HRESULT WINAPI package_manager3_FindPackageVolumes( IPackageManager3 *iface, IIterable_PackageVolume **volumes )
{
    TRACE( "iface %p, volumes %p.\n", iface, volumes );
    return create_package_volumes_collection( volumes, NULL );
}

static HRESULT WINAPI package_manager3_GetDefaultPackageVolume( IPackageManager3 *iface, IPackageVolume **volume )
{
    TRACE( "iface %p, volume %p.\n", iface, volume );
    return create_default_package_volume( volume );
}

static HRESULT WINAPI package_manager3_MovePackageToVolumeAsync( IPackageManager3 *iface, HSTRING full_name,
    DeploymentOptions options, IPackageVolume *target_volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, full_name %s, options %d, target_volume %p.\n", iface, debugstr_hstring(full_name), options, target_volume );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static HRESULT WINAPI package_manager3_RemovePackageVolumeAsync( IPackageManager3 *iface, IPackageVolume *volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, volume %p.\n", iface, volume );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static HRESULT WINAPI package_manager3_SetDefaultPackageVolume( IPackageManager3 *iface, IPackageVolume *volume )
{
    TRACE( "iface %p, volume %p.\n", iface, volume );
    return S_OK;
}

static HRESULT WINAPI package_manager3_SetPackageStatus( IPackageManager3 *iface, HSTRING full_name, PackageStatus status )
{
    TRACE( "iface %p, full_name %s, status %d.\n", iface, debugstr_hstring(full_name), status );
    return S_OK;
}

static HRESULT WINAPI package_manager3_SetPackageVolumeOfflineAsync( IPackageManager3 *iface, IPackageVolume *volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, volume %p.\n", iface, volume );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static HRESULT WINAPI package_manager3_SetPackageVolumeOnlineAsync( IPackageManager3 *iface, IPackageVolume *volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, volume %p.\n", iface, volume );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static HRESULT WINAPI package_manager3_StagePackageToVolumeAsync( IPackageManager3 *iface, IUriRuntimeClass *uri,
    IIterable_Uri *deps, DeploymentOptions options, IPackageVolume *volume,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, uri %p, deps %p, options %d, volume %p.\n", iface, uri, deps, options, volume );
    return deploy_deps_and_uri_async( uri, deps, operation );
}

static HRESULT WINAPI package_manager3_StageUserDataWithOptionsAsync( IPackageManager3 *iface, HSTRING full_name,
    DeploymentOptions options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, full_name %s, options %d.\n", iface, debugstr_hstring(full_name), options );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static const struct IPackageManager3Vtbl package_manager3_vtbl =
{
    package_manager3_QueryInterface,
    package_manager3_AddRef,
    package_manager3_Release,
    package_manager3_GetIids,
    package_manager3_GetRuntimeClassName,
    package_manager3_GetTrustLevel,
    package_manager3_AddPackageVolumeAsync,
    package_manager3_AddPackageToVolumeAsync,
    package_manager3_ClearPackageStatus,
    package_manager3_RegisterPackageWithAppDataVolumeAsync,
    package_manager3_FindPackageVolumeByName,
    package_manager3_FindPackageVolumes,
    package_manager3_GetDefaultPackageVolume,
    package_manager3_MovePackageToVolumeAsync,
    package_manager3_RemovePackageVolumeAsync,
    package_manager3_SetDefaultPackageVolume,
    package_manager3_SetPackageStatus,
    package_manager3_SetPackageVolumeOfflineAsync,
    package_manager3_SetPackageVolumeOnlineAsync,
    package_manager3_StagePackageToVolumeAsync,
    package_manager3_StageUserDataWithOptionsAsync,
};

/* =========================================================================
 * IPackageManager4
 * ========================================================================= */

DEFINE_IINSPECTABLE( package_manager4, IPackageManager4, struct package_manager, IPackageManager_iface );

static HRESULT WINAPI package_manager4_GetPackageVolumesAsync( IPackageManager4 *iface,
    IAsyncOperation_IVectorView_PackageVolume **operation )
{
    IVectorView_PackageVolume *view = NULL;
    HRESULT hr;

    TRACE( "iface %p, operation %p.\n", iface, operation );
    if (!operation) return E_POINTER;
    if (FAILED( hr = create_package_volumes_collection( NULL, &view ) ))
        return hr;
    hr = create_completed_volumes_async( view, operation );
    IVectorView_PackageVolume_Release( view );
    return hr;
}

static const struct IPackageManager4Vtbl package_manager4_vtbl =
{
    package_manager4_QueryInterface,
    package_manager4_AddRef,
    package_manager4_Release,
    package_manager4_GetIids,
    package_manager4_GetRuntimeClassName,
    package_manager4_GetTrustLevel,
    package_manager4_GetPackageVolumesAsync,
};

/* =========================================================================
 * IPackageManager9
 * ========================================================================= */

DEFINE_IINSPECTABLE( package_manager9, IPackageManager9, struct package_manager, IPackageManager_iface );

static HRESULT WINAPI package_manager9_FindProvisionedPackages( IPackageManager9 *iface, IVector_Package **packages )
{
    TRACE( "iface %p, packages %p.\n", iface, packages );
    if (!packages) return E_POINTER;
    return find_installed_packages( NULL, NULL, NULL, NULL, NULL, PackageTypes_All, packages, NULL );
}

static HRESULT WINAPI package_manager9_AddPackageByUriAsync( IPackageManager9 *iface, IUriRuntimeClass *uri,
    IAddPackageOptions *options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    IVector_Uri *dep_vec = NULL;
    IIterable_Uri *dep_iter = NULL;
    HRESULT hr;

    TRACE( "iface %p, uri %p, options %p, operation %p.\n", iface, uri, options, operation );
    if (options && SUCCEEDED( IAddPackageOptions_get_DependencyPackageUris( options, &dep_vec ) ) && dep_vec)
    {
        IVector_Uri_QueryInterface( dep_vec, &IID_IIterable_Uri, (void **)&dep_iter );
        IVector_Uri_Release( dep_vec );
    }
    hr = deploy_deps_and_uri_async( uri, dep_iter, operation );
    if (dep_iter) IIterable_Uri_Release( dep_iter );
    return hr;
}

static HRESULT WINAPI package_manager9_StagePackageByUriAsync( IPackageManager9 *iface, IUriRuntimeClass *uri,
    IStagePackageOptions *options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    IVector_Uri *dep_vec = NULL;
    IIterable_Uri *dep_iter = NULL;
    HRESULT hr;

    TRACE( "iface %p, uri %p, options %p, operation %p.\n", iface, uri, options, operation );
    if (options && SUCCEEDED( IStagePackageOptions_get_DependencyPackageUris( options, &dep_vec ) ) && dep_vec)
    {
        IVector_Uri_QueryInterface( dep_vec, &IID_IIterable_Uri, (void **)&dep_iter );
        IVector_Uri_Release( dep_vec );
    }
    hr = deploy_deps_and_uri_async( uri, dep_iter, operation );
    if (dep_iter) IIterable_Uri_Release( dep_iter );
    return hr;
}

static HRESULT WINAPI package_manager9_RegisterPackageByUriAsync( IPackageManager9 *iface, IUriRuntimeClass *uri,
    IRegisterPackageOptions *options, IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    IVector_Uri *dep_vec = NULL;
    IIterable_Uri *dep_iter = NULL;
    HRESULT hr;

    TRACE( "iface %p, uri %p, options %p, operation %p.\n", iface, uri, options, operation );
    if (options && SUCCEEDED( IRegisterPackageOptions_get_DependencyPackageUris( options, &dep_vec ) ) && dep_vec)
    {
        IVector_Uri_QueryInterface( dep_vec, &IID_IIterable_Uri, (void **)&dep_iter );
        IVector_Uri_Release( dep_vec );
    }
    hr = deploy_deps_and_uri_async( uri, dep_iter, operation );
    if (dep_iter) IIterable_Uri_Release( dep_iter );
    return hr;
}

static HRESULT WINAPI package_manager9_RegisterPackagesByFullNameAsync( IPackageManager9 *iface,
    IIterable_HSTRING *full_names, IRegisterPackageOptions *options,
    IAsyncOperationWithProgress_DeploymentResult_DeploymentProgress **operation )
{
    TRACE( "iface %p, full_names %p, options %p, operation %p.\n", iface, full_names, options, operation );
    return create_completed_deployment_op( S_OK, L"", operation );
}

static HRESULT WINAPI package_manager9_SetPackageStubPreference( IPackageManager9 *iface, HSTRING family_name,
    PackageStubPreference use_stub )
{
    TRACE( "iface %p, family_name %s, use_stub %d.\n", iface, debugstr_hstring(family_name), use_stub );
    return S_OK;
}

static HRESULT WINAPI package_manager9_GetPackageStubPreference( IPackageManager9 *iface, HSTRING family_name,
    PackageStubPreference *value )
{
    TRACE( "iface %p, family_name %s, value %p.\n", iface, debugstr_hstring(family_name), value );
    if (!value) return E_POINTER;
    *value = PackageStubPreference_Full;
    return S_OK;
}

static const struct IPackageManager9Vtbl package_manager9_vtbl =
{
    package_manager9_QueryInterface,
    package_manager9_AddRef,
    package_manager9_Release,
    package_manager9_GetIids,
    package_manager9_GetRuntimeClassName,
    package_manager9_GetTrustLevel,
    package_manager9_FindProvisionedPackages,
    package_manager9_AddPackageByUriAsync,
    package_manager9_StagePackageByUriAsync,
    package_manager9_RegisterPackageByUriAsync,
    package_manager9_RegisterPackagesByFullNameAsync,
    package_manager9_SetPackageStubPreference,
    package_manager9_GetPackageStubPreference,
};

struct package_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    LONG ref;
};

static inline struct package_manager_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct package_manager_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct package_manager_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct package_manager_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct package_manager_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_Management_Deployment_PackageManager,
                                (UINT32)wcslen( RuntimeClass_Windows_Management_Deployment_PackageManager ),
                                class_name );
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct package_manager *impl;

    TRACE( "iface %p, instance %p.\n", iface, instance );

    if (!instance) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        *instance = NULL;
        return E_OUTOFMEMORY;
    }

    impl->IPackageManager_iface.lpVtbl = &package_manager_vtbl;
    impl->IPackageManager2_iface.lpVtbl = &package_manager2_vtbl;
    impl->IPackageManager3_iface.lpVtbl = &package_manager3_vtbl;
    impl->IPackageManager4_iface.lpVtbl = &package_manager4_vtbl;
    impl->IPackageManager9_iface.lpVtbl = &package_manager9_vtbl;
    impl->ref = 1;

    *instance = (IInspectable *)&impl->IPackageManager_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

static struct package_manager_statics package_manager_statics =
{
    {&factory_vtbl},
    1,
};

IActivationFactory *package_manager_factory = &package_manager_statics.IActivationFactory_iface;
