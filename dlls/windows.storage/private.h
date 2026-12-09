/* WinRT Windows.Storage Implementation
 *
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

#ifndef __WINE_WINDOWS_STORAGE_PRIVATE_H
#define __WINE_WINDOWS_STORAGE_PRIVATE_H

#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winstring.h"
#include "objbase.h"
#include "shellapi.h"
#include "shlobj.h"
#include "shlwapi.h"
#include "knownfolders.h"
#include "appmodel.h"
#include "roapi.h"
#include "activation.h"
#include "roerrorapi.h"

#include "wine/debug.h"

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

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }
#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, pfx##_impl_from, iface_type##_iface, &impl->base_iface )

enum storage_virtual_folder_kind
{
    STORAGE_VIRTUAL_NONE = 0,
    STORAGE_VIRTUAL_EMPTY = 1,
    STORAGE_VIRTUAL_REMOVABLE = 2,
};

struct storage_package_info
{
    WCHAR *root_path;
    WCHAR *name;
    WCHAR *family_name;
};

/* Common helpers (main.c) */
HRESULT storage_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out );
HRESULT storage_copy_iids( const IID *list, ULONG count, ULONG *out_count, IID **out_iids );
HRESULT storage_make_hstring( const WCHAR *str, HSTRING *out );
WCHAR *storage_strdup( const WCHAR *str );
HRESULT storage_hstring_get_buf( HSTRING str, const WCHAR **buf, UINT32 *len );

void storage_package_info_free( struct storage_package_info *info );
HRESULT storage_get_package_info( struct storage_package_info *info );
HRESULT storage_get_appdata_state_dir( const WCHAR *state_subdir, BOOL create_dir, WCHAR **out_path );

HRESULT storage_validate_absolute_path( HSTRING path, WCHAR **out_canonical );
HRESULT storage_validate_child_path( const WCHAR *parent_path, HSTRING child, WCHAR **out_full );
HRESULT storage_validate_leaf_name( HSTRING name, WCHAR **out_leaf );
HRESULT storage_resolve_application_uri( IUriRuntimeClass *uri, WCHAR **out_path, BOOL *out_readonly );
HRESULT storage_resolve_path_or_uri( HSTRING input, WCHAR **out_path, BOOL *out_readonly );
HRESULT storage_ensure_parent_dirs( const WCHAR *full_path );
HRESULT storage_delete_dir_recursive( const WCHAR *dir_path, BOOL remove_root );
HRESULT storage_generate_unique_path( const WCHAR *dir_path, const WCHAR *leaf_name, BOOL is_folder, WCHAR **out_path );
HRESULT storage_verify_final_path_within_root( const WCHAR *root_path, const WCHAR *candidate_path );
WCHAR *storage_get_file_type_alloc( const WCHAR *name );
WCHAR *storage_get_display_name_alloc( const WCHAR *name, BOOL is_folder );
WCHAR *storage_get_content_type_alloc( const WCHAR *file_type );
const WCHAR *storage_path_leaf( const WCHAR *path );
HRESULT storage_map_collision_hr( DWORD err );

/* Async engine (async.c) */
HRESULT storage_async_action_create( HRESULT hr, IAsyncAction **out );
HRESULT storage_async_op_iface_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr, IUnknown *result, void **out );
HRESULT storage_async_op_hstring_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr, HSTRING result_take, void **out );
HRESULT storage_async_op_uint32_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr, UINT32 result, void **out );
HRESULT storage_async_op_bool_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr, boolean result, void **out );
HRESULT storage_async_progress_iface_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr, IUnknown *result, void **out );
HRESULT storage_async_progress_uint32_create( const IID *op_iid, const WCHAR *class_name, HRESULT hr, UINT32 result, void **out );

/* StorageFolder / StorageFile / Transaction (storageitem.c) */
HRESULT storage_folder_create( const WCHAR *path, enum storage_virtual_folder_kind virtual_kind,
        const WCHAR *virtual_name, IStorageFolder **out );
HRESULT storage_file_create( const WCHAR *path, BOOL is_readonly_appx, IStorageFile **out );
BOOL storage_file_is_readonly_appx( IStorageFile *file );
HRESULT storage_stream_transaction_create( const WCHAR *target_path, StorageOpenOptions share_options,
        FileOpenDisposition disposition, IStorageStreamTransaction **out );

/* FileRandomAccessStream / RandomAccessStreamReference (streams.c) */
HRESULT file_stream_open( const WCHAR *path, FileAccessMode access_mode, StorageOpenOptions sharing_options,
        FileOpenDisposition open_disposition, BOOL with_content_type, const WCHAR *content_type,
        IRandomAccessStream **out );
HRESULT stream_with_content_type_wrap( IRandomAccessStream *inner, const WCHAR *content_type,
        IRandomAccessStreamWithContentType **out );

/* Activation factories */
extern IActivationFactory *storage_file_factory;
extern IActivationFactory *storage_folder_factory;
extern IActivationFactory *fileio_factory;
extern IActivationFactory *pathio_factory;
extern IActivationFactory *known_folders_factory;
extern IActivationFactory *app_data_paths_factory;
extern IActivationFactory *user_data_paths_factory;
extern IActivationFactory *system_data_paths_factory;
extern IActivationFactory *file_random_access_stream_factory;
extern IActivationFactory *random_access_stream_reference_factory;

#endif
