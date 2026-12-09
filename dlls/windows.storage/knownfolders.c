/* WinRT Windows.Storage KnownFolders, AppDataPaths, UserDataPaths & SystemDataPaths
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

#include "private.h"

static HRESULT get_known_folder_path_alloc( REFKNOWNFOLDERID rfid, REFKNOWNFOLDERID fallback_parent,
        const WCHAR *fallback_subdir, BOOL create_dir, WCHAR **out_path )
{
    PWSTR p = NULL;
    HRESULT hr;
    DWORD flags = create_dir ? KF_FLAG_CREATE : 0;

    *out_path = NULL;
    hr = SHGetKnownFolderPath( rfid, flags, NULL, &p );
    if (SUCCEEDED(hr) && p && p[0])
    {
        *out_path = storage_strdup( p );
        CoTaskMemFree( p );
        return *out_path ? S_OK : E_OUTOFMEMORY;
    }
    if (p) CoTaskMemFree( p );

    if (fallback_parent)
    {
        hr = SHGetKnownFolderPath( fallback_parent, flags, NULL, &p );
        if (SUCCEEDED(hr) && p && p[0])
        {
            if (!fallback_subdir || !fallback_subdir[0])
            {
                *out_path = storage_strdup( p );
                CoTaskMemFree( p );
                return *out_path ? S_OK : E_OUTOFMEMORY;
            }
            {
                size_t needed = wcslen( p ) + 1 + wcslen( fallback_subdir ) + 1;
                WCHAR *joined = malloc( needed * sizeof(WCHAR) );
                if (joined)
                {
                    swprintf( joined, needed, L"%s\\%s", p, fallback_subdir );
                    if (create_dir)
                    {
                        storage_ensure_parent_dirs( joined );
                        CreateDirectoryW( joined, NULL );
                    }
                    *out_path = joined;
                    CoTaskMemFree( p );
                    return S_OK;
                }
                CoTaskMemFree( p );
                return E_OUTOFMEMORY;
            }
        }
        if (p) CoTaskMemFree( p );
    }

    return FAILED(hr) ? hr : HRESULT_FROM_WIN32( ERROR_PATH_NOT_FOUND );
}

static HRESULT get_known_folder_hstring( REFKNOWNFOLDERID rfid, REFKNOWNFOLDERID fallback_parent,
        const WCHAR *fallback_subdir, HSTRING *out )
{
    WCHAR *path = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    hr = get_known_folder_path_alloc( rfid, fallback_parent, fallback_subdir, FALSE, &path );
    if (FAILED(hr)) return storage_make_hstring( L"", out );

    hr = storage_make_hstring( path, out );
    free( path );
    return hr;
}

static HRESULT open_known_folder_by_id( KnownFolderId folder_id, IStorageFolder **out )
{
    WCHAR *path = NULL;
    HRESULT hr;

    *out = NULL;
    switch (folder_id)
    {
    case KnownFolderId_AppCaptures:
        hr = get_known_folder_path_alloc( &FOLDERID_AppCaptures, &FOLDERID_Videos, L"Captures", TRUE, &path );
        break;
    case KnownFolderId_CameraRoll:
        hr = get_known_folder_path_alloc( &FOLDERID_CameraRoll, &FOLDERID_Pictures, L"Camera Roll", TRUE, &path );
        break;
    case KnownFolderId_DocumentsLibrary:
        hr = get_known_folder_path_alloc( &FOLDERID_Documents, NULL, NULL, TRUE, &path );
        break;
    case KnownFolderId_HomeGroup:
        return storage_folder_create( L"", STORAGE_VIRTUAL_EMPTY, L"HomeGroup", out );
    case KnownFolderId_MediaServerDevices:
        return storage_folder_create( L"", STORAGE_VIRTUAL_EMPTY, L"MediaServerDevices", out );
    case KnownFolderId_MusicLibrary:
        hr = get_known_folder_path_alloc( &FOLDERID_Music, NULL, NULL, TRUE, &path );
        break;
    case KnownFolderId_Objects3D:
        hr = get_known_folder_path_alloc( &FOLDERID_Objects3D, &FOLDERID_Profile, L"3D Objects", TRUE, &path );
        break;
    case KnownFolderId_PicturesLibrary:
        hr = get_known_folder_path_alloc( &FOLDERID_Pictures, NULL, NULL, TRUE, &path );
        break;
    case KnownFolderId_Playlists:
        hr = get_known_folder_path_alloc( &FOLDERID_Playlists, &FOLDERID_Music, L"Playlists", TRUE, &path );
        break;
    case KnownFolderId_RecordedCalls:
        hr = get_known_folder_path_alloc( &FOLDERID_RecordedCalls, &FOLDERID_Documents, L"Recorded Calls", TRUE, &path );
        break;
    case KnownFolderId_RemovableDevices:
        return storage_folder_create( L"", STORAGE_VIRTUAL_REMOVABLE, L"RemovableDevices", out );
    case KnownFolderId_SavedPictures:
        hr = get_known_folder_path_alloc( &FOLDERID_SavedPictures, &FOLDERID_Pictures, L"Saved Pictures", TRUE, &path );
        break;
    case KnownFolderId_Screenshots:
        hr = get_known_folder_path_alloc( &FOLDERID_Screenshots, &FOLDERID_Pictures, L"Screenshots", TRUE, &path );
        break;
    case KnownFolderId_VideosLibrary:
        hr = get_known_folder_path_alloc( &FOLDERID_Videos, NULL, NULL, TRUE, &path );
        break;
    case KnownFolderId_AllAppMods:
        hr = get_known_folder_path_alloc( &FOLDERID_AllAppMods, &FOLDERID_LocalAppData, L"AllAppMods", TRUE, &path );
        break;
    case KnownFolderId_CurrentAppMods:
        hr = get_known_folder_path_alloc( &FOLDERID_CurrentAppMods, &FOLDERID_LocalAppData, L"CurrentAppMods", TRUE, &path );
        break;
    case KnownFolderId_DownloadsFolder:
        hr = get_known_folder_path_alloc( &FOLDERID_Downloads, NULL, NULL, TRUE, &path );
        break;
    default:
        return E_INVALIDARG;
    }

    if (FAILED(hr)) return hr;
    hr = storage_folder_create( path, STORAGE_VIRTUAL_NONE, NULL, out );
    free( path );
    return hr;
}

/* ---- KnownFolders Statics ---- */

struct known_folders_statics
{
    IActivationFactory IActivationFactory_iface;
    IKnownFoldersStatics IKnownFoldersStatics_iface;
    IKnownFoldersStatics2 IKnownFoldersStatics2_iface;
    IKnownFoldersStatics3 IKnownFoldersStatics3_iface;
    IKnownFoldersStatics4 IKnownFoldersStatics4_iface;
    IKnownFoldersCameraRollStatics IKnownFoldersCameraRollStatics_iface;
    IKnownFoldersPlaylistsStatics IKnownFoldersPlaylistsStatics_iface;
    IKnownFoldersSavedPicturesStatics IKnownFoldersSavedPicturesStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct known_folders_statics *kf_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct known_folders_statics, IActivationFactory_iface );
}

static HRESULT WINAPI kf_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct known_folders_statics *impl = kf_from_factory( iface );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersStatics ))
        *out = &impl->IKnownFoldersStatics_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersStatics2 ))
        *out = &impl->IKnownFoldersStatics2_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersStatics3 ))
        *out = &impl->IKnownFoldersStatics3_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersStatics4 ))
        *out = &impl->IKnownFoldersStatics4_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersCameraRollStatics ))
        *out = &impl->IKnownFoldersCameraRollStatics_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersPlaylistsStatics ))
        *out = &impl->IKnownFoldersPlaylistsStatics_iface;
    else if (IsEqualGUID( iid, &IID_IKnownFoldersSavedPicturesStatics ))
        *out = &impl->IKnownFoldersSavedPicturesStatics_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}

static ULONG WINAPI kf_factory_AddRef( IActivationFactory *iface )
{
    return InterlockedIncrement( &kf_from_factory( iface )->ref );
}

static ULONG WINAPI kf_factory_Release( IActivationFactory *iface )
{
    return InterlockedDecrement( &kf_from_factory( iface )->ref );
}

static HRESULT WINAPI kf_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IKnownFoldersStatics, IID_IKnownFoldersStatics2,
                         IID_IKnownFoldersStatics3, IID_IKnownFoldersStatics4,
                         IID_IKnownFoldersCameraRollStatics, IID_IKnownFoldersPlaylistsStatics,
                         IID_IKnownFoldersSavedPicturesStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI kf_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (name) *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI kf_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kf_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl kf_factory_vtbl =
{
    kf_factory_QueryInterface,
    kf_factory_AddRef,
    kf_factory_Release,
    kf_factory_GetIids,
    kf_factory_GetRuntimeClassName,
    kf_factory_GetTrustLevel,
    kf_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( kf1, IKnownFoldersStatics, struct known_folders_statics, IActivationFactory_iface )

static HRESULT WINAPI kf1_get_MusicLibrary( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_MusicLibrary, value );
}
static HRESULT WINAPI kf1_get_PicturesLibrary( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_PicturesLibrary, value );
}
static HRESULT WINAPI kf1_get_VideosLibrary( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_VideosLibrary, value );
}
static HRESULT WINAPI kf1_get_DocumentsLibrary( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_DocumentsLibrary, value );
}
static HRESULT WINAPI kf1_get_HomeGroup( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_HomeGroup, value );
}
static HRESULT WINAPI kf1_get_RemovableDevices( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_RemovableDevices, value );
}
static HRESULT WINAPI kf1_get_MediaServerDevices( IKnownFoldersStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_MediaServerDevices, value );
}

static const struct IKnownFoldersStaticsVtbl kf1_vtbl =
{
    kf1_QueryInterface, kf1_AddRef, kf1_Release, kf1_GetIids, kf1_GetRuntimeClassName, kf1_GetTrustLevel,
    kf1_get_MusicLibrary, kf1_get_PicturesLibrary, kf1_get_VideosLibrary, kf1_get_DocumentsLibrary,
    kf1_get_HomeGroup, kf1_get_RemovableDevices, kf1_get_MediaServerDevices,
};

DEFINE_IINSPECTABLE( kf2, IKnownFoldersStatics2, struct known_folders_statics, IActivationFactory_iface )

static HRESULT WINAPI kf2_get_Objects3D( IKnownFoldersStatics2 *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_Objects3D, value );
}
static HRESULT WINAPI kf2_get_AppCaptures( IKnownFoldersStatics2 *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_AppCaptures, value );
}
static HRESULT WINAPI kf2_get_RecordedCalls( IKnownFoldersStatics2 *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_RecordedCalls, value );
}

static const struct IKnownFoldersStatics2Vtbl kf2_vtbl =
{
    kf2_QueryInterface, kf2_AddRef, kf2_Release, kf2_GetIids, kf2_GetRuntimeClassName, kf2_GetTrustLevel,
    kf2_get_Objects3D, kf2_get_AppCaptures, kf2_get_RecordedCalls,
};

DEFINE_IINSPECTABLE( kf3, IKnownFoldersStatics3, struct known_folders_statics, IActivationFactory_iface )

static HRESULT WINAPI kf3_GetFolderForUserAsync( IKnownFoldersStatics3 *iface, IUser *user,
        KnownFolderId folder_id, IAsyncOperation_StorageFolder **operation )
{
    IStorageFolder *folder = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if ((UINT32)folder_id > KnownFolderId_DownloadsFolder)
        return E_INVALIDARG;

    hr = open_known_folder_by_id( folder_id, &folder );
    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageFolder,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFolder>",
            hr, (IUnknown *)folder, (void **)operation );
    if (folder) IStorageFolder_Release( folder );
    return hr;
}

static const struct IKnownFoldersStatics3Vtbl kf3_vtbl =
{
    kf3_QueryInterface, kf3_AddRef, kf3_Release, kf3_GetIids, kf3_GetRuntimeClassName, kf3_GetTrustLevel,
    kf3_GetFolderForUserAsync,
};

DEFINE_IINSPECTABLE( kf4, IKnownFoldersStatics4, struct known_folders_statics, IActivationFactory_iface )

static HRESULT WINAPI kf4_RequestAccessAsync( IKnownFoldersStatics4 *iface, KnownFolderId folder_id,
        IAsyncOperation_KnownFoldersAccessStatus **operation )
{
    if (!operation) return E_POINTER;
    *operation = NULL;
    if ((UINT32)folder_id > KnownFolderId_DownloadsFolder)
        return E_INVALIDARG;
    return storage_async_op_uint32_create( &IID_IAsyncOperation_KnownFoldersAccessStatus,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.KnownFoldersAccessStatus>",
            S_OK, KnownFoldersAccessStatus_Allowed, (void **)operation );
}

static HRESULT WINAPI kf4_RequestAccessForUserAsync( IKnownFoldersStatics4 *iface, IUser *user,
        KnownFolderId folder_id, IAsyncOperation_KnownFoldersAccessStatus **operation )
{
    return kf4_RequestAccessAsync( iface, folder_id, operation );
}

static HRESULT WINAPI kf4_GetFolderAsync( IKnownFoldersStatics4 *iface, KnownFolderId folder_id,
        IAsyncOperation_StorageFolder **operation )
{
    return kf3_GetFolderForUserAsync( &kf4_impl_from( iface )->IKnownFoldersStatics3_iface,
            NULL, folder_id, operation );
}

static const struct IKnownFoldersStatics4Vtbl kf4_vtbl =
{
    kf4_QueryInterface, kf4_AddRef, kf4_Release, kf4_GetIids, kf4_GetRuntimeClassName, kf4_GetTrustLevel,
    kf4_RequestAccessAsync, kf4_RequestAccessForUserAsync, kf4_GetFolderAsync,
};

DEFINE_IINSPECTABLE( kf_cr, IKnownFoldersCameraRollStatics, struct known_folders_statics, IActivationFactory_iface )
static HRESULT WINAPI kf_cr_get_CameraRoll( IKnownFoldersCameraRollStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_CameraRoll, value );
}
static const struct IKnownFoldersCameraRollStaticsVtbl kf_cr_vtbl =
{
    kf_cr_QueryInterface, kf_cr_AddRef, kf_cr_Release, kf_cr_GetIids, kf_cr_GetRuntimeClassName, kf_cr_GetTrustLevel,
    kf_cr_get_CameraRoll,
};

DEFINE_IINSPECTABLE( kf_pl, IKnownFoldersPlaylistsStatics, struct known_folders_statics, IActivationFactory_iface )
static HRESULT WINAPI kf_pl_get_Playlists( IKnownFoldersPlaylistsStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_Playlists, value );
}
static const struct IKnownFoldersPlaylistsStaticsVtbl kf_pl_vtbl =
{
    kf_pl_QueryInterface, kf_pl_AddRef, kf_pl_Release, kf_pl_GetIids, kf_pl_GetRuntimeClassName, kf_pl_GetTrustLevel,
    kf_pl_get_Playlists,
};

DEFINE_IINSPECTABLE( kf_sp, IKnownFoldersSavedPicturesStatics, struct known_folders_statics, IActivationFactory_iface )
static HRESULT WINAPI kf_sp_get_SavedPictures( IKnownFoldersSavedPicturesStatics *iface, IStorageFolder **value )
{
    if (!value) return E_INVALIDARG;
    return open_known_folder_by_id( KnownFolderId_SavedPictures, value );
}
static const struct IKnownFoldersSavedPicturesStaticsVtbl kf_sp_vtbl =
{
    kf_sp_QueryInterface, kf_sp_AddRef, kf_sp_Release, kf_sp_GetIids, kf_sp_GetRuntimeClassName, kf_sp_GetTrustLevel,
    kf_sp_get_SavedPictures,
};

static struct known_folders_statics known_folders_statics_inst =
{
    { &kf_factory_vtbl },
    { &kf1_vtbl },
    { &kf2_vtbl },
    { &kf3_vtbl },
    { &kf4_vtbl },
    { &kf_cr_vtbl },
    { &kf_pl_vtbl },
    { &kf_sp_vtbl },
    NULL,
    1,
};

IActivationFactory *known_folders_factory = &known_folders_statics_inst.IActivationFactory_iface;

/* ---- AppDataPaths ---- */

struct app_data_paths
{
    IAppDataPaths IAppDataPaths_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct app_data_paths *adp_from_iface( IAppDataPaths *iface )
{
    return CONTAINING_RECORD( iface, struct app_data_paths, IAppDataPaths_iface );
}

static HRESULT WINAPI adp_QueryInterface( IAppDataPaths *iface, REFIID iid, void **out )
{
    struct app_data_paths *impl = adp_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppDataPaths ))
    {
        *out = &impl->IAppDataPaths_iface;
        IAppDataPaths_AddRef( &impl->IAppDataPaths_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IAppDataPaths_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI adp_AddRef( IAppDataPaths *iface ) { return InterlockedIncrement( &adp_from_iface( iface )->ref ); }
static ULONG WINAPI adp_Release( IAppDataPaths *iface )
{
    struct app_data_paths *impl = adp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI adp_GetIids( IAppDataPaths *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IAppDataPaths };
    return storage_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI adp_GetRuntimeClassName( IAppDataPaths *iface, HSTRING *name )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_AppDataPaths, name );
}

static HRESULT WINAPI adp_GetTrustLevel( IAppDataPaths *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI adp_get_Cookies( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_Cookies, &FOLDERID_LocalAppData, L"Cookies", v );
}
static HRESULT WINAPI adp_get_Desktop( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_Desktop, NULL, NULL, v );
}
static HRESULT WINAPI adp_get_Documents( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_Documents, NULL, NULL, v );
}
static HRESULT WINAPI adp_get_Favorites( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_Favorites, &FOLDERID_Profile, L"Favorites", v );
}
static HRESULT WINAPI adp_get_History( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_History, &FOLDERID_LocalAppData, L"History", v );
}
static HRESULT WINAPI adp_get_InternetCache( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_InternetCache, &FOLDERID_LocalAppData, L"INetCache", v );
}
static HRESULT WINAPI adp_get_LocalAppData( IAppDataPaths *iface, HSTRING *v )
{
    WCHAR *pkg_path = NULL;
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    if (SUCCEEDED(storage_get_appdata_state_dir( L"LocalState", FALSE, &pkg_path )))
    {
        hr = storage_make_hstring( pkg_path, v );
        free( pkg_path );
        return hr;
    }
    return get_known_folder_hstring( &FOLDERID_LocalAppData, NULL, NULL, v );
}
static HRESULT WINAPI adp_get_ProgramData( IAppDataPaths *iface, HSTRING *v )
{
    return get_known_folder_hstring( &FOLDERID_ProgramData, NULL, NULL, v );
}
static HRESULT WINAPI adp_get_RoamingAppData( IAppDataPaths *iface, HSTRING *v )
{
    WCHAR *pkg_path = NULL;
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    if (SUCCEEDED(storage_get_appdata_state_dir( L"RoamingState", FALSE, &pkg_path )))
    {
        hr = storage_make_hstring( pkg_path, v );
        free( pkg_path );
        return hr;
    }
    return get_known_folder_hstring( &FOLDERID_RoamingAppData, NULL, NULL, v );
}

static const struct IAppDataPathsVtbl adp_vtbl =
{
    adp_QueryInterface, adp_AddRef, adp_Release, adp_GetIids, adp_GetRuntimeClassName, adp_GetTrustLevel,
    adp_get_Cookies, adp_get_Desktop, adp_get_Documents, adp_get_Favorites, adp_get_History,
    adp_get_InternetCache, adp_get_LocalAppData, adp_get_ProgramData, adp_get_RoamingAppData,
};

struct adp_statics
{
    IActivationFactory IActivationFactory_iface;
    IAppDataPathsStatics IAppDataPathsStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct adp_statics *adp_statics_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct adp_statics, IActivationFactory_iface );
}

static HRESULT WINAPI adp_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct adp_statics *impl = adp_statics_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IAppDataPathsStatics ))
        *out = &impl->IAppDataPathsStatics_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI adp_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &adp_statics_from_factory( iface )->ref ); }
static ULONG WINAPI adp_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &adp_statics_from_factory( iface )->ref ); }
static HRESULT WINAPI adp_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IAppDataPathsStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI adp_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI adp_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI adp_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl adp_factory_vtbl =
{
    adp_factory_QueryInterface, adp_factory_AddRef, adp_factory_Release,
    adp_factory_GetIids, adp_factory_GetRuntimeClassName, adp_factory_GetTrustLevel, adp_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( adp_st, IAppDataPathsStatics, struct adp_statics, IActivationFactory_iface )

static HRESULT adp_create( IAppDataPaths **out )
{
    struct app_data_paths *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAppDataPaths_iface.lpVtbl = &adp_vtbl;
    impl->ref = 1;
    *out = &impl->IAppDataPaths_iface;
    return S_OK;
}

static HRESULT WINAPI adp_st_GetForUser( IAppDataPathsStatics *iface, IUser *user, IAppDataPaths **result )
{
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!user) return E_INVALIDARG;
    return adp_create( result );
}

static HRESULT WINAPI adp_st_GetDefault( IAppDataPathsStatics *iface, IAppDataPaths **result )
{
    return adp_create( result );
}

static const struct IAppDataPathsStaticsVtbl adp_st_vtbl =
{
    adp_st_QueryInterface, adp_st_AddRef, adp_st_Release, adp_st_GetIids, adp_st_GetRuntimeClassName, adp_st_GetTrustLevel,
    adp_st_GetForUser, adp_st_GetDefault,
};

static struct adp_statics adp_statics_inst = { { &adp_factory_vtbl }, { &adp_st_vtbl }, NULL, 1 };
IActivationFactory *app_data_paths_factory = &adp_statics_inst.IActivationFactory_iface;

/* ---- UserDataPaths ---- */

struct user_data_paths
{
    IUserDataPaths IUserDataPaths_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct user_data_paths *udp_from_iface( IUserDataPaths *iface )
{
    return CONTAINING_RECORD( iface, struct user_data_paths, IUserDataPaths_iface );
}

static HRESULT WINAPI udp_QueryInterface( IUserDataPaths *iface, REFIID iid, void **out )
{
    struct user_data_paths *impl = udp_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IUserDataPaths ))
    {
        *out = &impl->IUserDataPaths_iface;
        IUserDataPaths_AddRef( &impl->IUserDataPaths_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IUserDataPaths_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI udp_AddRef( IUserDataPaths *iface ) { return InterlockedIncrement( &udp_from_iface( iface )->ref ); }
static ULONG WINAPI udp_Release( IUserDataPaths *iface )
{
    struct user_data_paths *impl = udp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI udp_GetIids( IUserDataPaths *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IUserDataPaths };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI udp_GetRuntimeClassName( IUserDataPaths *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_UserDataPaths, n );
}
static HRESULT WINAPI udp_GetTrustLevel( IUserDataPaths *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI udp_get_CameraRoll( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_CameraRoll, &FOLDERID_Pictures, L"Camera Roll", v ); }
static HRESULT WINAPI udp_get_Cookies( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Cookies, &FOLDERID_LocalAppData, L"Cookies", v ); }
static HRESULT WINAPI udp_get_Desktop( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Desktop, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_Documents( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Documents, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_Downloads( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Downloads, &FOLDERID_Profile, L"Downloads", v ); }
static HRESULT WINAPI udp_get_Favorites( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Favorites, &FOLDERID_Profile, L"Favorites", v ); }
static HRESULT WINAPI udp_get_History( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_History, &FOLDERID_LocalAppData, L"History", v ); }
static HRESULT WINAPI udp_get_InternetCache( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_InternetCache, &FOLDERID_LocalAppData, L"INetCache", v ); }
static HRESULT WINAPI udp_get_LocalAppData( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_LocalAppData, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_LocalAppDataLow( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_LocalAppDataLow, &FOLDERID_Profile, L"AppData\\LocalLow", v ); }
static HRESULT WINAPI udp_get_Music( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Music, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_Pictures( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Pictures, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_Profile( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Profile, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_Recent( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Recent, &FOLDERID_RoamingAppData, L"Microsoft\\Windows\\Recent", v ); }
static HRESULT WINAPI udp_get_RoamingAppData( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_RoamingAppData, NULL, NULL, v ); }
static HRESULT WINAPI udp_get_SavedPictures( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_SavedPictures, &FOLDERID_Pictures, L"Saved Pictures", v ); }
static HRESULT WINAPI udp_get_Screenshots( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Screenshots, &FOLDERID_Pictures, L"Screenshots", v ); }
static HRESULT WINAPI udp_get_Templates( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Templates, &FOLDERID_RoamingAppData, L"Microsoft\\Windows\\Templates", v ); }
static HRESULT WINAPI udp_get_Videos( IUserDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Videos, NULL, NULL, v ); }

static const struct IUserDataPathsVtbl udp_vtbl =
{
    udp_QueryInterface, udp_AddRef, udp_Release, udp_GetIids, udp_GetRuntimeClassName, udp_GetTrustLevel,
    udp_get_CameraRoll, udp_get_Cookies, udp_get_Desktop, udp_get_Documents, udp_get_Downloads,
    udp_get_Favorites, udp_get_History, udp_get_InternetCache, udp_get_LocalAppData, udp_get_LocalAppDataLow,
    udp_get_Music, udp_get_Pictures, udp_get_Profile, udp_get_Recent, udp_get_RoamingAppData,
    udp_get_SavedPictures, udp_get_Screenshots, udp_get_Templates, udp_get_Videos,
};

struct udp_statics
{
    IActivationFactory IActivationFactory_iface;
    IUserDataPathsStatics IUserDataPathsStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct udp_statics *udp_statics_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct udp_statics, IActivationFactory_iface );
}

static HRESULT WINAPI udp_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct udp_statics *impl = udp_statics_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IUserDataPathsStatics ))
        *out = &impl->IUserDataPathsStatics_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI udp_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &udp_statics_from_factory( iface )->ref ); }
static ULONG WINAPI udp_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &udp_statics_from_factory( iface )->ref ); }
static HRESULT WINAPI udp_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IUserDataPathsStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI udp_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI udp_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI udp_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl udp_factory_vtbl =
{
    udp_factory_QueryInterface, udp_factory_AddRef, udp_factory_Release,
    udp_factory_GetIids, udp_factory_GetRuntimeClassName, udp_factory_GetTrustLevel, udp_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( udp_st, IUserDataPathsStatics, struct udp_statics, IActivationFactory_iface )

static HRESULT udp_create( IUserDataPaths **out )
{
    struct user_data_paths *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IUserDataPaths_iface.lpVtbl = &udp_vtbl;
    impl->ref = 1;
    *out = &impl->IUserDataPaths_iface;
    return S_OK;
}

static HRESULT WINAPI udp_st_GetForUser( IUserDataPathsStatics *iface, IUser *user, IUserDataPaths **result )
{
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!user) return E_INVALIDARG;
    return udp_create( result );
}

static HRESULT WINAPI udp_st_GetDefault( IUserDataPathsStatics *iface, IUserDataPaths **result )
{
    return udp_create( result );
}

static const struct IUserDataPathsStaticsVtbl udp_st_vtbl =
{
    udp_st_QueryInterface, udp_st_AddRef, udp_st_Release, udp_st_GetIids, udp_st_GetRuntimeClassName, udp_st_GetTrustLevel,
    udp_st_GetForUser, udp_st_GetDefault,
};

static struct udp_statics udp_statics_inst = { { &udp_factory_vtbl }, { &udp_st_vtbl }, NULL, 1 };
IActivationFactory *user_data_paths_factory = &udp_statics_inst.IActivationFactory_iface;

/* ---- SystemDataPaths ---- */

struct system_data_paths
{
    ISystemDataPaths ISystemDataPaths_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct system_data_paths *sdp_from_iface( ISystemDataPaths *iface )
{
    return CONTAINING_RECORD( iface, struct system_data_paths, ISystemDataPaths_iface );
}

static HRESULT WINAPI sdp_QueryInterface( ISystemDataPaths *iface, REFIID iid, void **out )
{
    struct system_data_paths *impl = sdp_from_iface( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_ISystemDataPaths ))
    {
        *out = &impl->ISystemDataPaths_iface;
        ISystemDataPaths_AddRef( &impl->ISystemDataPaths_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->ISystemDataPaths_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sdp_AddRef( ISystemDataPaths *iface ) { return InterlockedIncrement( &sdp_from_iface( iface )->ref ); }
static ULONG WINAPI sdp_Release( ISystemDataPaths *iface )
{
    struct system_data_paths *impl = sdp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI sdp_GetIids( ISystemDataPaths *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_ISystemDataPaths };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sdp_GetRuntimeClassName( ISystemDataPaths *iface, HSTRING *n )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_SystemDataPaths, n );
}
static HRESULT WINAPI sdp_GetTrustLevel( ISystemDataPaths *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sdp_get_Fonts( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Fonts, &FOLDERID_Windows, L"Fonts", v ); }
static HRESULT WINAPI sdp_get_ProgramData( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_ProgramData, NULL, NULL, v ); }
static HRESULT WINAPI sdp_get_Public( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Public, NULL, NULL, v ); }
static HRESULT WINAPI sdp_get_PublicDesktop( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_PublicDesktop, &FOLDERID_Public, L"Desktop", v ); }
static HRESULT WINAPI sdp_get_PublicDocuments( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_PublicDocuments, &FOLDERID_Public, L"Documents", v ); }
static HRESULT WINAPI sdp_get_PublicDownloads( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_PublicDownloads, &FOLDERID_Public, L"Downloads", v ); }
static HRESULT WINAPI sdp_get_PublicMusic( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_PublicMusic, &FOLDERID_Public, L"Music", v ); }
static HRESULT WINAPI sdp_get_PublicPictures( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_PublicPictures, &FOLDERID_Public, L"Pictures", v ); }
static HRESULT WINAPI sdp_get_PublicVideos( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_PublicVideos, &FOLDERID_Public, L"Videos", v ); }
static HRESULT WINAPI sdp_get_System( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_System, NULL, NULL, v ); }
static HRESULT WINAPI sdp_get_SystemHost( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_System, NULL, NULL, v ); }
static HRESULT WINAPI sdp_get_SystemX86( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_SystemX86, &FOLDERID_System, NULL, v ); }
static HRESULT WINAPI sdp_get_SystemX64( ISystemDataPaths *i, HSTRING *v )
{
    BOOL is_wow64 = FALSE;
#ifdef _WIN64
    is_wow64 = TRUE;
#else
    IsWow64Process( GetCurrentProcess(), &is_wow64 );
#endif
    if (is_wow64)
        return get_known_folder_hstring( &FOLDERID_System, NULL, NULL, v );
    return storage_make_hstring( L"", v );
}
static HRESULT WINAPI sdp_get_SystemArm( ISystemDataPaths *i, HSTRING *v ) { return storage_make_hstring( L"", v ); }
static HRESULT WINAPI sdp_get_UserProfiles( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_UserProfiles, NULL, NULL, v ); }
static HRESULT WINAPI sdp_get_Windows( ISystemDataPaths *i, HSTRING *v ) { return get_known_folder_hstring( &FOLDERID_Windows, NULL, NULL, v ); }

static const struct ISystemDataPathsVtbl sdp_vtbl =
{
    sdp_QueryInterface, sdp_AddRef, sdp_Release, sdp_GetIids, sdp_GetRuntimeClassName, sdp_GetTrustLevel,
    sdp_get_Fonts, sdp_get_ProgramData, sdp_get_Public, sdp_get_PublicDesktop, sdp_get_PublicDocuments,
    sdp_get_PublicDownloads, sdp_get_PublicMusic, sdp_get_PublicPictures, sdp_get_PublicVideos,
    sdp_get_System, sdp_get_SystemHost, sdp_get_SystemX86, sdp_get_SystemX64, sdp_get_SystemArm,
    sdp_get_UserProfiles, sdp_get_Windows,
};

struct sdp_statics
{
    IActivationFactory IActivationFactory_iface;
    ISystemDataPathsStatics ISystemDataPathsStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct sdp_statics *sdp_statics_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct sdp_statics, IActivationFactory_iface );
}

static HRESULT WINAPI sdp_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct sdp_statics *impl = sdp_statics_from_factory( iface );
    if (!out) return E_INVALIDARG;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_ISystemDataPathsStatics ))
        *out = &impl->ISystemDataPathsStatics_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );
    else { *out = NULL; return E_NOINTERFACE; }
    IActivationFactory_AddRef( &impl->IActivationFactory_iface );
    return S_OK;
}
static ULONG WINAPI sdp_factory_AddRef( IActivationFactory *iface ) { return InterlockedIncrement( &sdp_statics_from_factory( iface )->ref ); }
static ULONG WINAPI sdp_factory_Release( IActivationFactory *iface ) { return InterlockedDecrement( &sdp_statics_from_factory( iface )->ref ); }
static HRESULT WINAPI sdp_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ISystemDataPathsStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), c, iids );
}
static HRESULT WINAPI sdp_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n ) { if (n) *n = NULL; return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI sdp_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *l ) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sdp_factory_ActivateInstance( IActivationFactory *iface, IInspectable **i ) { if (i) *i = NULL; return E_NOTIMPL; }

static const struct IActivationFactoryVtbl sdp_factory_vtbl =
{
    sdp_factory_QueryInterface, sdp_factory_AddRef, sdp_factory_Release,
    sdp_factory_GetIids, sdp_factory_GetRuntimeClassName, sdp_factory_GetTrustLevel, sdp_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( sdp_st, ISystemDataPathsStatics, struct sdp_statics, IActivationFactory_iface )

static HRESULT WINAPI sdp_st_GetDefault( ISystemDataPathsStatics *iface, ISystemDataPaths **result )
{
    struct system_data_paths *impl;
    if (!result) return E_INVALIDARG;
    *result = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->ISystemDataPaths_iface.lpVtbl = &sdp_vtbl;
    impl->ref = 1;
    *result = &impl->ISystemDataPaths_iface;
    return S_OK;
}

static const struct ISystemDataPathsStaticsVtbl sdp_st_vtbl =
{
    sdp_st_QueryInterface, sdp_st_AddRef, sdp_st_Release, sdp_st_GetIids, sdp_st_GetRuntimeClassName, sdp_st_GetTrustLevel,
    sdp_st_GetDefault,
};

static struct sdp_statics sdp_statics_inst = { { &sdp_factory_vtbl }, { &sdp_st_vtbl }, NULL, 1 };
IActivationFactory *system_data_paths_factory = &sdp_statics_inst.IActivationFactory_iface;
