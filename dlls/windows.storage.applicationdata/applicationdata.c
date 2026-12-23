/* WinRT Windows.Storage.ApplicationData ApplicationData Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
 * Copyright 2026 Wine Project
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
#include "roapi.h"
#include "weakreference.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(data);

static LONG next_async_id = 0;

/* =========================================================================
 * Directory & Path Helpers
 * ========================================================================= */

static HRESULT ensure_directory_recursive( const WCHAR *path )
{
    WCHAR *copy, *p;
    DWORD attrs;

    attrs = GetFileAttributesW( path );
    if (attrs != INVALID_FILE_ATTRIBUTES)
        return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? S_OK : HRESULT_FROM_WIN32( ERROR_ALREADY_EXISTS );

    if (!(copy = wcsdup( path ))) return E_OUTOFMEMORY;

    p = copy;
    if (p[0] && p[1] == ':' && (p[2] == '\\' || p[2] == '/'))
        p += 3;
    else if (p[0] == '\\' && p[1] == '\\')
        p += 2;

    for (; *p; p++)
    {
        if (*p == '\\' || *p == '/')
        {
            WCHAR saved = *p;
            *p = 0;
            if (copy[0] && !CreateDirectoryW( copy, NULL ))
            {
                DWORD err = GetLastError();
                if (err != ERROR_ALREADY_EXISTS)
                {
                    free( copy );
                    return HRESULT_FROM_WIN32( err );
                }
            }
            *p = saved;
        }
    }

    if (!CreateDirectoryW( copy, NULL ))
    {
        DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS)
        {
            free( copy );
            return HRESULT_FROM_WIN32( err );
        }
    }
    free( copy );
    return S_OK;
}

static HRESULT delete_directory_children_depth( const WCHAR *dir_path, UINT32 depth )
{
    WIN32_FIND_DATAW fd;
    HANDLE hfind;
    DWORD attrs;
    size_t dir_len = wcslen( dir_path );
    WCHAR *pattern;
    HRESULT hr = S_OK;

    if (depth > 64) return HRESULT_FROM_WIN32( ERROR_BUFFER_OVERFLOW );

    attrs = GetFileAttributesW( dir_path );
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) return S_OK;
        return HRESULT_FROM_WIN32( err );
    }
    if (attrs & FILE_ATTRIBUTE_REPARSE_POINT) return S_OK;

    if (!(pattern = malloc( (dir_len + 4) * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
    memcpy( pattern, dir_path, dir_len * sizeof(WCHAR) );
    if (dir_len && pattern[dir_len - 1] != '\\') pattern[dir_len++] = '\\';
    pattern[dir_len] = '*';
    pattern[dir_len + 1] = 0;

    hfind = FindFirstFileW( pattern, &fd );
    free( pattern );
    if (hfind == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) return S_OK;
        return HRESULT_FROM_WIN32( err );
    }

    do
    {
        WCHAR *child;
        size_t name_len;

        if (!wcscmp( fd.cFileName, L"." ) || !wcscmp( fd.cFileName, L".." )) continue;
        name_len = wcslen( fd.cFileName );
        if (!(child = malloc( (dir_len + name_len + 2) * sizeof(WCHAR) )))
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        swprintf( child, dir_len + name_len + 2, L"%s\\%s", dir_path, fd.cFileName );
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) &&
            !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            SetFileAttributesW( child, fd.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY );
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                hr = delete_directory_children_depth( child, depth + 1 );
            if (SUCCEEDED(hr) && !RemoveDirectoryW( child ))
                hr = HRESULT_FROM_WIN32( GetLastError() );
        }
        else
        {
            if (!DeleteFileW( child ))
                hr = HRESULT_FROM_WIN32( GetLastError() );
        }
        free( child );
    } while (SUCCEEDED(hr) && FindNextFileW( hfind, &fd ));

    FindClose( hfind );
    return hr;
}

static HRESULT delete_directory_children( const WCHAR *dir_path )
{
    return delete_directory_children_depth( dir_path, 0 );
}

static WCHAR *join_path( const WCHAR *base, const WCHAR *sub )
{
    size_t blen = wcslen( base ), slen = wcslen( sub );
    BOOL has_sep = (blen > 0 && (base[blen - 1] == '\\' || base[blen - 1] == '/'));
    WCHAR *out = malloc( (blen + (has_sep ? 0 : 1) + slen + 1) * sizeof(WCHAR) );
    if (!out) return NULL;
    memcpy( out, base, blen * sizeof(WCHAR) );
    if (!has_sep) out[blen++] = '\\';
    memcpy( out + blen, sub, (slen + 1) * sizeof(WCHAR) );
    return out;
}

static HRESULT lock_package_mutex( const WCHAR *pfn, HANDLE *out_mutex )
{
    WCHAR name[256];
    HANDLE mutex;
    DWORD wait;

    *out_mutex = NULL;
    swprintf( name, ARRAY_SIZE(name), L"Local\\WineAppData_%s", pfn );
    mutex = CreateMutexW( NULL, FALSE, name );
    if (!mutex) return HRESULT_FROM_WIN32( GetLastError() );
    wait = WaitForSingleObject( mutex, INFINITE );
    if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED)
    {
        DWORD err = GetLastError();
        CloseHandle( mutex );
        return err ? HRESULT_FROM_WIN32( err ) : E_FAIL;
    }
    *out_mutex = mutex;
    return S_OK;
}

static void unlock_package_mutex( HANDLE mutex )
{
    if (mutex)
    {
        ReleaseMutex( mutex );
        CloseHandle( mutex );
    }
}

/* =========================================================================
 * Minimal XML Attribute Helper for AppxManifest.xml
 * ========================================================================= */

static WCHAR *read_file_as_wide( const WCHAR *path )
{
    HANDLE hfile;
    LARGE_INTEGER sz;
    BYTE *raw;
    DWORD bytes_read = 0;
    WCHAR *out = NULL;

    hfile = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hfile == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx( hfile, &sz ) || sz.QuadPart <= 0 || sz.QuadPart > 4 * 1024 * 1024)
    {
        CloseHandle( hfile );
        return NULL;
    }
    if (!(raw = malloc( (size_t)sz.QuadPart + 2 )))
    {
        CloseHandle( hfile );
        return NULL;
    }
    if (!ReadFile( hfile, raw, (DWORD)sz.QuadPart, &bytes_read, NULL ))
    {
        free( raw );
        CloseHandle( hfile );
        return NULL;
    }
    CloseHandle( hfile );
    raw[bytes_read] = 0;
    raw[bytes_read + 1] = 0;

    if (bytes_read >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
    {
        size_t wlen = (bytes_read - 2) / 2;
        out = malloc( (wlen + 1) * sizeof(WCHAR) );
        if (out)
        {
            memcpy( out, raw + 2, wlen * sizeof(WCHAR) );
            out[wlen] = 0;
        }
    }
    else if (bytes_read >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
    {
        size_t i, wlen = (bytes_read - 2) / 2;
        out = malloc( (wlen + 1) * sizeof(WCHAR) );
        if (out)
        {
            for (i = 0; i < wlen; i++)
                out[i] = (WCHAR)((raw[2 + i * 2] << 8) | raw[2 + i * 2 + 1]);
            out[wlen] = 0;
        }
    }
    else
    {
        const char *utf8 = (const char *)raw;
        DWORD len = bytes_read;
        int wlen;
        if (len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            utf8 += 3;
            len -= 3;
        }
        wlen = MultiByteToWideChar( CP_UTF8, 0, utf8, (int)len, NULL, 0 );
        if (wlen > 0 && (out = malloc( (wlen + 1) * sizeof(WCHAR) )))
        {
            MultiByteToWideChar( CP_UTF8, 0, utf8, (int)len, out, wlen );
            out[wlen] = 0;
        }
    }
    free( raw );
    return out;
}

static BOOL xml_extract_attr( const WCHAR *tag_start, const WCHAR *tag_end, const WCHAR *attr_name,
        WCHAR *out, size_t out_cap )
{
    size_t name_len = wcslen( attr_name );
    const WCHAR *p = tag_start;

    while (p < tag_end)
    {
        while (p < tag_end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
        if (p >= tag_end) break;
        if ((size_t)(tag_end - p) > name_len && !_wcsnicmp( p, attr_name, name_len ))
        {
            const WCHAR *q = p + name_len;
            while (q < tag_end && (*q == ' ' || *q == '\t')) q++;
            if (q < tag_end && *q == '=')
            {
                WCHAR quote;
                const WCHAR *val_start, *val_end;
                q++;
                while (q < tag_end && (*q == ' ' || *q == '\t')) q++;
                if (q < tag_end && (*q == '"' || *q == '\''))
                {
                    quote = *q++;
                    val_start = q;
                    val_end = wcschr( val_start, quote );
                    if (val_end && val_end < tag_end)
                    {
                        size_t vlen = val_end - val_start;
                        if (vlen >= out_cap) vlen = out_cap - 1;
                        memcpy( out, val_start, vlen * sizeof(WCHAR) );
                        out[vlen] = 0;
                        return TRUE;
                    }
                }
            }
        }
        /* advance to next whitespace or quote */
        while (p < tag_end && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '"' && *p != '\'') p++;
        if (p < tag_end && (*p == '"' || *p == '\''))
        {
            WCHAR quote = *p++;
            while (p < tag_end && *p != quote) p++;
            if (p < tag_end) p++;
        }
    }
    return FALSE;
}

static BOOL xml_local_tag_matches( const WCHAR *p, const WCHAR *target, const WCHAR **after_name )
{
    const WCHAR *colon = NULL, *q = p;
    size_t tlen = wcslen( target );

    while (*q && *q != ' ' && *q != '\t' && *q != '\r' && *q != '\n' && *q != '>' && *q != '/')
    {
        if (*q == ':') colon = q;
        q++;
    }
    if (colon) p = colon + 1;
    if ((size_t)(q - p) == tlen && !_wcsnicmp( p, target, tlen ))
    {
        if (after_name) *after_name = q;
        return TRUE;
    }
    return FALSE;
}

static BOOL manifest_parse_identity( const WCHAR *manifest_path, WCHAR *name, size_t name_cap,
        WCHAR *publisher, size_t pub_cap )
{
    WCHAR *xml = read_file_as_wide( manifest_path );
    const WCHAR *p;
    BOOL found = FALSE;

    if (!xml) return FALSE;
    p = xml;
    while ((p = wcschr( p, '<' )))
    {
        p++;
        if (p[0] == '!' && p[1] == '-' && p[2] == '-')
        {
            const WCHAR *end = wcsstr( p + 3, L"-->" );
            if (!end) break;
            p = end + 3;
            continue;
        }
        if (*p == '/' || *p == '?' || *p == '!') continue;
        {
            const WCHAR *after = NULL, *gt;
            if (xml_local_tag_matches( p, L"Identity", &after ))
            {
                gt = wcschr( after, '>' );
                if (gt &&
                    xml_extract_attr( after, gt, L"Name", name, name_cap ) &&
                    xml_extract_attr( after, gt, L"Publisher", publisher, pub_cap ))
                {
                    found = TRUE;
                    break;
                }
            }
        }
    }
    free( xml );
    return found;
}

static BOOL xml_tag_is_self_closing( const WCHAR *start, const WCHAR *gt )
{
    const WCHAR *q = gt;
    while (q > start && (q[-1] == ' ' || q[-1] == '\t' || q[-1] == '\r' || q[-1] == '\n')) q--;
    return q > start && q[-1] == '/';
}

static BOOL manifest_has_publisher_cache_folder( const WCHAR *pkg_root, const WCHAR *folder_name )
{
    WCHAR *manifest_path, *xml;
    const WCHAR *p;
    BOOL in_pub_ext = FALSE, in_pub_cache = FALSE, found = FALSE;

    if (!pkg_root || !pkg_root[0]) return FALSE;
    if (!(manifest_path = join_path( pkg_root, L"AppxManifest.xml" ))) return FALSE;
    xml = read_file_as_wide( manifest_path );
    free( manifest_path );
    if (!xml) return FALSE;

    p = xml;
    while ((p = wcschr( p, '<' )))
    {
        const WCHAR *after = NULL, *gt;
        p++;
        if (p[0] == '!' && p[1] == '-' && p[2] == '-')
        {
            const WCHAR *end = wcsstr( p + 3, L"-->" );
            if (!end) break;
            p = end + 3;
            continue;
        }
        if (*p == '/')
        {
            if (xml_local_tag_matches( p + 1, L"PublisherCacheFolders", NULL ))
                in_pub_cache = FALSE;
            else if (xml_local_tag_matches( p + 1, L"Extension", NULL ))
            {
                in_pub_cache = FALSE;
                in_pub_ext = FALSE;
            }
            continue;
        }
        if (*p == '?' || *p == '!') continue;

        if (xml_local_tag_matches( p, L"Extension", &after ))
        {
            WCHAR category[128];
            gt = wcschr( after, '>' );
            if (!gt) break;
            if (!xml_tag_is_self_closing( after, gt ) &&
                xml_extract_attr( after, gt, L"Category", category, ARRAY_SIZE(category) ) &&
                CompareStringOrdinal( category, -1, L"windows.publisherCacheFolders", -1, TRUE ) == CSTR_EQUAL)
            {
                in_pub_ext = TRUE;
            }
            p = gt + 1;
        }
        else if (in_pub_ext && xml_local_tag_matches( p, L"PublisherCacheFolders", &after ))
        {
            gt = wcschr( after, '>' );
            if (!gt) break;
            if (!xml_tag_is_self_closing( after, gt ))
                in_pub_cache = TRUE;
            p = gt + 1;
        }
        else if (in_pub_cache && xml_local_tag_matches( p, L"Folder", &after ))
        {
            WCHAR declared[260];
            gt = wcschr( after, '>' );
            if (!gt) break;
            if (xml_extract_attr( after, gt, L"Name", declared, ARRAY_SIZE(declared) ) &&
                CompareStringOrdinal( declared, -1, folder_name, -1, TRUE ) == CSTR_EQUAL)
            {
                found = TRUE;
                break;
            }
            p = gt + 1;
        }
    }
    free( xml );
    return found;
}

struct pkg_identity
{
    WCHAR pfn[PACKAGE_FAMILY_NAME_MAX_LENGTH + 2];
    WCHAR publisher_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 2];
    WCHAR pkg_root[MAX_PATH * 2];
};

static HRESULT get_current_package_identity( struct pkg_identity *out )
{
    UINT32 len = ARRAY_SIZE(out->pfn);
    UINT32 root_len = ARRAY_SIZE(out->pkg_root);
    UINT32 name_len, pub_len;
    WCHAR name_buf[PACKAGE_NAME_MAX_LENGTH + 2];
    LONG rc;

    memset( out, 0, sizeof(*out) );
    rc = GetCurrentPackageFamilyName( &len, out->pfn );
    if (rc == ERROR_SUCCESS)
    {
        GetCurrentPackagePath( &root_len, out->pkg_root );
    }
    else if (rc == APPMODEL_ERROR_NO_PACKAGE)
    {
        /* Clean-room fallback for WINE_APPX_MANIFEST when running before Track 11A merges */
        WCHAR manifest_path[MAX_PATH * 2];
        WCHAR id_name[PACKAGE_NAME_MAX_LENGTH + 2];
        WCHAR id_pub[1024];
        PACKAGE_ID pid;
        DWORD env_len;

        env_len = GetEnvironmentVariableW( L"WINE_APPX_MANIFEST", manifest_path, ARRAY_SIZE(manifest_path) );
        if (!env_len || env_len >= ARRAY_SIZE(manifest_path))
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        if (GetFileAttributesW( manifest_path ) == INVALID_FILE_ATTRIBUTES)
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );
        if (!manifest_parse_identity( manifest_path, id_name, ARRAY_SIZE(id_name), id_pub, ARRAY_SIZE(id_pub) ))
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );

        memset( &pid, 0, sizeof(pid) );
        pid.name = id_name;
        pid.publisher = id_pub;
        len = ARRAY_SIZE(out->pfn);
        if (PackageFamilyNameFromId( &pid, &len, out->pfn ) != ERROR_SUCCESS)
            return HRESULT_FROM_WIN32( APPMODEL_ERROR_NO_PACKAGE );

        wcscpy( out->pkg_root, manifest_path );
        {
            WCHAR *slash = wcsrchr( out->pkg_root, '\\' );
            WCHAR *fslash = wcsrchr( out->pkg_root, '/' );
            if (fslash && (!slash || fslash > slash)) slash = fslash;
            if (slash) *slash = 0;
        }
    }
    else
    {
        return HRESULT_FROM_WIN32( rc );
    }

    name_len = ARRAY_SIZE(name_buf);
    pub_len = ARRAY_SIZE(out->publisher_id);
    if (PackageNameAndPublisherIdFromFamilyName( out->pfn, &name_len, name_buf, &pub_len, out->publisher_id ) != ERROR_SUCCESS)
        out->publisher_id[0] = 0;

    return S_OK;
}

/* =========================================================================
 * Fallback StorageFolder (used only if Windows.Storage.StorageFolder is not
 * yet registered; once windows.storage registers StorageFolder, RoGetActivationFactory
 * is always used directly!)
 * ========================================================================= */

struct fallback_folder
{
    IStorageFolder IStorageFolder_iface;
    IStorageItem IStorageItem_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *path;
};

static inline struct fallback_folder *impl_from_fb_folder( IStorageFolder *iface )
{
    return CONTAINING_RECORD( iface, struct fallback_folder, IStorageFolder_iface );
}

static HRESULT WINAPI fb_folder_QueryInterface( IStorageFolder *iface, REFIID iid, void **out )
{
    struct fallback_folder *impl = impl_from_fb_folder( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IStorageFolder ))
    {
        *out = &impl->IStorageFolder_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IStorageItem ))
    {
        *out = &impl->IStorageItem_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI fb_folder_AddRef( IStorageFolder *iface )
{
    struct fallback_folder *impl = impl_from_fb_folder( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI fb_folder_Release( IStorageFolder *iface )
{
    struct fallback_folder *impl = impl_from_fb_folder( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl->path );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI fb_folder_GetIids( IStorageFolder *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IStorageFolder, IID_IStorageItem };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI fb_folder_GetRuntimeClassName( IStorageFolder *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Storage.StorageFolder", name );
}

static HRESULT WINAPI fb_folder_GetTrustLevel( IStorageFolder *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI fb_folder_CreateFileDefault( IStorageFolder *i, HSTRING n, IAsyncOperation_StorageFile **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_CreateFile( IStorageFolder *i, HSTRING n, CreationCollisionOption c, IAsyncOperation_StorageFile **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_CreateFolderDefault( IStorageFolder *i, HSTRING n, IAsyncOperation_StorageFolder **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_CreateFolder( IStorageFolder *i, HSTRING n, CreationCollisionOption c, IAsyncOperation_StorageFolder **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_GetFile( IStorageFolder *i, HSTRING n, IAsyncOperation_StorageFile **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_GetFolder( IStorageFolder *i, HSTRING n, IAsyncOperation_StorageFolder **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_GetItem( IStorageFolder *i, HSTRING n, IAsyncOperation_IStorageItem **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_GetFiles( IStorageFolder *i, IAsyncOperation_IVectorView_StorageFile **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_GetFolders( IStorageFolder *i, IAsyncOperation_IVectorView_StorageFolder **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_folder_GetItems( IStorageFolder *i, IAsyncOperation_IVectorView_IStorageItem **o ) { return E_NOTIMPL; }

static const IStorageFolderVtbl fb_folder_vtbl =
{
    fb_folder_QueryInterface, fb_folder_AddRef, fb_folder_Release,
    fb_folder_GetIids, fb_folder_GetRuntimeClassName, fb_folder_GetTrustLevel,
    fb_folder_CreateFileDefault, fb_folder_CreateFile,
    fb_folder_CreateFolderDefault, fb_folder_CreateFolder,
    fb_folder_GetFile, fb_folder_GetFolder, fb_folder_GetItem,
    fb_folder_GetFiles, fb_folder_GetFolders, fb_folder_GetItems,
};

DEFINE_IINSPECTABLE( fb_item, IStorageItem, struct fallback_folder, IStorageFolder_iface )

static HRESULT WINAPI fb_item_RenameDefault( IStorageItem *i, HSTRING n, IAsyncAction **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_item_Rename( IStorageItem *i, HSTRING n, NameCollisionOption opt, IAsyncAction **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_item_DeleteDefault( IStorageItem *i, IAsyncAction **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_item_Delete( IStorageItem *i, StorageDeleteOption opt, IAsyncAction **o ) { return E_NOTIMPL; }
static HRESULT WINAPI fb_item_GetBasicProperties( IStorageItem *i, IAsyncOperation_BasicProperties **o ) { return E_NOTIMPL; }

static HRESULT WINAPI fb_item_get_Name( IStorageItem *iface, HSTRING *value )
{
    struct fallback_folder *impl = impl_from_IStorageItem( iface );
    const WCHAR *leaf = wcsrchr( impl->path, '\\' );
    return appdata_make_hstring( (leaf && leaf[1]) ? leaf + 1 : impl->path, value );
}

static HRESULT WINAPI fb_item_get_Path( IStorageItem *iface, HSTRING *value )
{
    struct fallback_folder *impl = impl_from_IStorageItem( iface );
    return appdata_make_hstring( impl->path, value );
}

static HRESULT WINAPI fb_item_get_Attributes( IStorageItem *iface, FileAttributes *value )
{
    struct fallback_folder *impl = impl_from_IStorageItem( iface );
    DWORD attrs;
    if (!value) return E_INVALIDARG;
    attrs = GetFileAttributesW( impl->path );
    if (attrs == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32( GetLastError() );
    *value = (FileAttributes)(attrs & (FileAttributes_ReadOnly | FileAttributes_Directory |
                                       FileAttributes_Archive | FileAttributes_Temporary |
                                       FileAttributes_LocallyIncomplete));
    return S_OK;
}

static HRESULT WINAPI fb_item_get_DateCreated( IStorageItem *iface, DateTime *value )
{
    struct fallback_folder *impl = impl_from_IStorageItem( iface );
    WIN32_FILE_ATTRIBUTE_DATA data;
    ULARGE_INTEGER uli;
    if (!value) return E_INVALIDARG;
    if (!GetFileAttributesExW( impl->path, GetFileExInfoStandard, &data ))
        return HRESULT_FROM_WIN32( GetLastError() );
    uli.LowPart = data.ftCreationTime.dwLowDateTime;
    uli.HighPart = data.ftCreationTime.dwHighDateTime;
    value->UniversalTime = (INT64)uli.QuadPart;
    return S_OK;
}

static HRESULT WINAPI fb_item_IsOfType( IStorageItem *iface, StorageItemTypes type, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = (type & StorageItemTypes_Folder) != 0;
    return S_OK;
}

static const IStorageItemVtbl fb_item_vtbl =
{
    fb_item_QueryInterface, fb_item_AddRef, fb_item_Release,
    fb_item_GetIids, fb_item_GetRuntimeClassName, fb_item_GetTrustLevel,
    fb_item_RenameDefault, fb_item_Rename,
    fb_item_DeleteDefault, fb_item_Delete,
    fb_item_GetBasicProperties,
    fb_item_get_Name, fb_item_get_Path,
    fb_item_get_Attributes, fb_item_get_DateCreated, fb_item_IsOfType,
};

struct folder_wait_handler
{
    IAsyncOperationCompletedHandler_StorageFolder iface;
    LONG ref;
    HANDLE event;
};

static HRESULT WINAPI fwh_QueryInterface( IAsyncOperationCompletedHandler_StorageFolder *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IAsyncOperationCompletedHandler_StorageFolder ))
    {
        *out = iface;
        IAsyncOperationCompletedHandler_StorageFolder_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI fwh_AddRef( IAsyncOperationCompletedHandler_StorageFolder *iface )
{
    struct folder_wait_handler *impl = CONTAINING_RECORD( iface, struct folder_wait_handler, iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI fwh_Release( IAsyncOperationCompletedHandler_StorageFolder *iface )
{
    struct folder_wait_handler *impl = CONTAINING_RECORD( iface, struct folder_wait_handler, iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->event) CloseHandle( impl->event );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI fwh_Invoke( IAsyncOperationCompletedHandler_StorageFolder *iface,
        IAsyncOperation_StorageFolder *info, AsyncStatus status )
{
    struct folder_wait_handler *impl = CONTAINING_RECORD( iface, struct folder_wait_handler, iface );
    SetEvent( impl->event );
    return S_OK;
}

static const IAsyncOperationCompletedHandler_StorageFolderVtbl fwh_vtbl =
{
    fwh_QueryInterface, fwh_AddRef, fwh_Release, fwh_Invoke,
};

static HRESULT open_storage_folder( const WCHAR *path, IStorageFolder **out )
{
    IStorageFolderStatics *statics = NULL;
    HSTRING cls = NULL, hpath = NULL;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = ensure_directory_recursive( path ))) return hr;

    if (SUCCEEDED(WindowsCreateString( L"Windows.Storage.StorageFolder", 29, &cls )))
    {
        hr = RoGetActivationFactory( cls, &IID_IStorageFolderStatics, (void **)&statics );
        WindowsDeleteString( cls );
        if (SUCCEEDED(hr) && statics)
        {
            IAsyncOperation_StorageFolder *op = NULL;
            if (SUCCEEDED(hr = WindowsCreateString( path, wcslen( path ), &hpath )))
            {
                hr = IStorageFolderStatics_GetFolderFromPathAsync( statics, hpath, &op );
                WindowsDeleteString( hpath );
            }
            IStorageFolderStatics_Release( statics );
            if (SUCCEEDED(hr) && op)
            {
                struct folder_wait_handler *h = calloc( 1, sizeof(*h) );
                if (h)
                {
                    h->iface.lpVtbl = &fwh_vtbl;
                    h->ref = 1;
                    h->event = CreateEventW( NULL, TRUE, FALSE, NULL );
                    if (!h->event)
                        hr = HRESULT_FROM_WIN32( GetLastError() );
                    else if (SUCCEEDED(hr = IAsyncOperation_StorageFolder_put_Completed( op, &h->iface )))
                    {
                        WaitForSingleObject( h->event, INFINITE );
                        hr = IAsyncOperation_StorageFolder_GetResults( op, out );
                    }
                    IAsyncOperationCompletedHandler_StorageFolder_Release( &h->iface );
                }
                else hr = E_OUTOFMEMORY;
                IAsyncOperation_StorageFolder_Release( op );
                return hr;
            }
        }
    }

    /* Fallback if Windows.Storage.StorageFolder is not registered yet */
    {
        struct fallback_folder *fb = calloc( 1, sizeof(*fb) );
        if (!fb) return E_OUTOFMEMORY;
        fb->IStorageFolder_iface.lpVtbl = &fb_folder_vtbl;
        fb->IStorageItem_iface.lpVtbl = &fb_item_vtbl;
        fb->ref = 1;
        if (!(fb->path = wcsdup( path )))
        {
            free( fb );
            return E_OUTOFMEMORY;
        }
        appdata_module_lock();
        *out = &fb->IStorageFolder_iface;
        return S_OK;
    }
}

/* =========================================================================
 * Async Operations: IAsyncAction & IAsyncOperation<ApplicationData*>
 * ========================================================================= */

#define HANDLER_UNSET ((void *)~(ULONG_PTR)0)

struct ad_async_action;
typedef HRESULT (*ad_action_work_fn)( struct ad_async_action *act );

struct ad_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 id;

    CRITICAL_SECTION cs;
    AsyncStatus status;
    BOOL finished;
    BOOL cancel_requested;
    BOOL closed;
    HRESULT error_code;
    IAsyncActionCompletedHandler *handler;

    TP_WORK *tp_work;
    ad_action_work_fn work_fn;
    void *ctx;
    void (*ctx_free)( void * );
};

static inline struct ad_async_action *impl_from_ad_action( IAsyncAction *iface )
{
    return CONTAINING_RECORD( iface, struct ad_async_action, IAsyncAction_iface );
}

static inline struct ad_async_action *impl_from_ad_action_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct ad_async_action, IAsyncInfo_iface );
}

static HRESULT WINAPI ad_action_QueryInterface( IAsyncAction *iface, REFIID iid, void **out )
{
    struct ad_async_action *impl = impl_from_ad_action( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IAsyncAction ))
    {
        *out = &impl->IAsyncAction_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ad_action_AddRef( IAsyncAction *iface )
{
    struct ad_async_action *impl = impl_from_ad_action( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ad_action_Release( IAsyncAction *iface )
{
    struct ad_async_action *impl = impl_from_ad_action( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->tp_work) CloseThreadpoolWork( impl->tp_work );
        if (impl->handler && impl->handler != HANDLER_UNSET) IAsyncActionCompletedHandler_Release( impl->handler );
        if (impl->ctx && impl->ctx_free) impl->ctx_free( impl->ctx );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI ad_action_GetIids( IAsyncAction *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ad_action_GetRuntimeClassName( IAsyncAction *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.IAsyncAction", name );
}

static HRESULT WINAPI ad_action_GetTrustLevel( IAsyncAction *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ad_action_put_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler *handler )
{
    struct ad_async_action *impl = impl_from_ad_action( iface );
    HRESULT hr = S_OK;
    BOOL invoke_now = FALSE;
    AsyncStatus status = Started;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (impl->handler != HANDLER_UNSET) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        impl->handler = handler;
        if (handler)
        {
            IAsyncActionCompletedHandler_AddRef( handler );
            if (impl->finished)
            {
                invoke_now = TRUE;
                status = impl->status;
                impl->handler = NULL;
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        IAsyncActionCompletedHandler_Invoke( handler, iface, status );
        IAsyncActionCompletedHandler_Release( handler );
    }
    return hr;
}

static HRESULT WINAPI ad_action_get_Completed( IAsyncAction *iface, IAsyncActionCompletedHandler **handler )
{
    struct ad_async_action *impl = impl_from_ad_action( iface );
    HRESULT hr = S_OK;

    if (!handler) return E_POINTER;
    *handler = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (impl->handler && impl->handler != HANDLER_UNSET)
    {
        *handler = impl->handler;
        IAsyncActionCompletedHandler_AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_action_GetResults( IAsyncAction *iface )
{
    struct ad_async_action *impl = impl_from_ad_action( iface );
    HRESULT hr;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (!impl->finished) hr = E_ILLEGAL_METHOD_CALL;
    else hr = impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncActionVtbl ad_action_vtbl =
{
    ad_action_QueryInterface, ad_action_AddRef, ad_action_Release,
    ad_action_GetIids, ad_action_GetRuntimeClassName, ad_action_GetTrustLevel,
    ad_action_put_Completed, ad_action_get_Completed, ad_action_GetResults,
};

DEFINE_IINSPECTABLE_( ad_action_info, IAsyncInfo, struct ad_async_action, impl_from_ad_action_info_m, IAsyncInfo_iface, &impl->IAsyncAction_iface )

static HRESULT WINAPI ad_action_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct ad_async_action *impl = impl_from_ad_action_info( iface );
    HRESULT hr = S_OK;

    if (!id) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_action_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct ad_async_action *impl = impl_from_ad_action_info( iface );
    HRESULT hr = S_OK;

    if (!status) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        *status = Started;
        hr = E_ILLEGAL_METHOD_CALL;
    }
    else
        *status = impl->status;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_action_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct ad_async_action *impl = impl_from_ad_action_info( iface );
    HRESULT hr = S_OK;

    if (!error_code) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        *error_code = hr = E_ILLEGAL_METHOD_CALL;
    else
        *error_code = impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_action_info_Cancel( IAsyncInfo *iface )
{
    struct ad_async_action *impl = impl_from_ad_action_info( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (!impl->finished) impl->cancel_requested = TRUE;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_action_info_Close( IAsyncInfo *iface )
{
    struct ad_async_action *impl = impl_from_ad_action_info( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (!impl->finished) hr = E_ILLEGAL_STATE_CHANGE;
    else impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncInfoVtbl ad_action_info_vtbl =
{
    ad_action_info_QueryInterface, ad_action_info_AddRef, ad_action_info_Release,
    ad_action_info_GetIids, ad_action_info_GetRuntimeClassName, ad_action_info_GetTrustLevel,
    ad_action_info_get_Id, ad_action_info_get_Status, ad_action_info_get_ErrorCode,
    ad_action_info_Cancel, ad_action_info_Close,
};

static void CALLBACK ad_action_tp_cb( TP_CALLBACK_INSTANCE *inst, void *ctx, TP_WORK *work )
{
    struct ad_async_action *impl = ctx;
    IAsyncActionCompletedHandler *handler = NULL;
    AsyncStatus status;
    HRESULT hr;

    hr = impl->work_fn( impl );

    EnterCriticalSection( &impl->cs );
    if (!impl->finished)
    {
        if (impl->cancel_requested)
        {
            impl->status = Canceled;
            impl->error_code = E_ABORT;
        }
        else
        {
            impl->error_code = hr;
            impl->status = FAILED(hr) ? Error : Completed;
        }
        impl->finished = TRUE;
    }
    status = impl->status;
    if (impl->handler && impl->handler != HANDLER_UNSET)
    {
        handler = impl->handler;
        impl->handler = NULL;
    }
    LeaveCriticalSection( &impl->cs );

    if (handler)
    {
        IAsyncActionCompletedHandler_Invoke( handler, &impl->IAsyncAction_iface, status );
        IAsyncActionCompletedHandler_Release( handler );
    }
    IAsyncAction_Release( &impl->IAsyncAction_iface );
}

static HRESULT ad_action_start( ad_action_work_fn fn, void *ctx, void (*ctx_free)( void * ), IAsyncAction **out )
{
    struct ad_async_action *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        if (ctx && ctx_free) ctx_free( ctx );
        return E_OUTOFMEMORY;
    }
    impl->IAsyncAction_iface.lpVtbl = &ad_action_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &ad_action_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    if (!impl->id) impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->status = Started;
    impl->handler = HANDLER_UNSET;
    impl->work_fn = fn;
    impl->ctx = ctx;
    impl->ctx_free = ctx_free;
    InitializeCriticalSection( &impl->cs );
    appdata_module_lock();

    if (!(impl->tp_work = CreateThreadpoolWork( ad_action_tp_cb, impl, NULL )))
    {
        HRESULT hr = HRESULT_FROM_WIN32( GetLastError() );
        IAsyncAction_Release( &impl->IAsyncAction_iface );
        return hr;
    }
    IAsyncAction_AddRef( &impl->IAsyncAction_iface );
    SubmitThreadpoolWork( impl->tp_work );
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

/* AsyncOperation<ApplicationData*> for GetForUserAsync */
struct ad_async_get_for_user
{
    IAsyncOperation_ApplicationData iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 id;
    CRITICAL_SECTION cs;
    AsyncStatus status;
    BOOL closed;
    HRESULT error_code;
    IApplicationData *result;
    IAsyncOperationCompletedHandler_ApplicationData *handler;
};

static inline struct ad_async_get_for_user *impl_from_ad_op( IAsyncOperation_ApplicationData *iface )
{
    return CONTAINING_RECORD( iface, struct ad_async_get_for_user, iface );
}

static HRESULT WINAPI ad_op_QueryInterface( IAsyncOperation_ApplicationData *iface, REFIID iid, void **out )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IAsyncOperation_ApplicationData ))
    {
        *out = &impl->iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ad_op_AddRef( IAsyncOperation_ApplicationData *iface )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ad_op_Release( IAsyncOperation_ApplicationData *iface )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->handler && impl->handler != HANDLER_UNSET) IAsyncOperationCompletedHandler_ApplicationData_Release( impl->handler );
        if (impl->result) IApplicationData_Release( impl->result );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI ad_op_GetIids( IAsyncOperation_ApplicationData *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IAsyncOperation_ApplicationData, IID_IAsyncInfo };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ad_op_GetRuntimeClassName( IAsyncOperation_ApplicationData *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.ApplicationData>", name );
}

static HRESULT WINAPI ad_op_GetTrustLevel( IAsyncOperation_ApplicationData *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ad_op_put_Completed( IAsyncOperation_ApplicationData *iface, IAsyncOperationCompletedHandler_ApplicationData *handler )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op( iface );
    HRESULT hr = S_OK;
    BOOL invoke_now = FALSE;
    AsyncStatus status = Started;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (impl->handler != HANDLER_UNSET) hr = E_ILLEGAL_DELEGATE_ASSIGNMENT;
    else
    {
        impl->handler = handler;
        if (handler)
        {
            IAsyncOperationCompletedHandler_ApplicationData_AddRef( handler );
            if (impl->status != Started)
            {
                invoke_now = TRUE;
                status = impl->status;
                impl->handler = NULL;
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (invoke_now)
    {
        IAsyncOperationCompletedHandler_ApplicationData_Invoke( handler, iface, status );
        IAsyncOperationCompletedHandler_ApplicationData_Release( handler );
    }
    return hr;
}

static HRESULT WINAPI ad_op_get_Completed( IAsyncOperation_ApplicationData *iface, IAsyncOperationCompletedHandler_ApplicationData **handler )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op( iface );
    HRESULT hr = S_OK;

    if (!handler) return E_POINTER;
    *handler = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (impl->handler && impl->handler != HANDLER_UNSET)
    {
        *handler = impl->handler;
        IAsyncOperationCompletedHandler_ApplicationData_AddRef( *handler );
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_op_GetResults( IAsyncOperation_ApplicationData *iface, IApplicationData **results )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op( iface );
    HRESULT hr;

    if (!results) return E_POINTER;
    *results = NULL;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else if (impl->status == Started) hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        hr = impl->error_code;
        if (SUCCEEDED(hr) && impl->result)
        {
            *results = impl->result;
            IApplicationData_AddRef( *results );
        }
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IAsyncOperation_ApplicationDataVtbl ad_op_vtbl =
{
    ad_op_QueryInterface, ad_op_AddRef, ad_op_Release,
    ad_op_GetIids, ad_op_GetRuntimeClassName, ad_op_GetTrustLevel,
    ad_op_put_Completed, ad_op_get_Completed, ad_op_GetResults,
};

DEFINE_IINSPECTABLE_( ad_op_info, IAsyncInfo, struct ad_async_get_for_user, impl_from_ad_op_info, IAsyncInfo_iface, &impl->iface )

static HRESULT WINAPI ad_op_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op_info( iface );
    HRESULT hr = S_OK;

    if (!id) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    *id = impl->id;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_op_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op_info( iface );
    HRESULT hr = S_OK;

    if (!status) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        *status = Started;
        hr = E_ILLEGAL_METHOD_CALL;
    }
    else
        *status = impl->status;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_op_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op_info( iface );
    HRESULT hr = S_OK;

    if (!error_code) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed)
        *error_code = hr = E_ILLEGAL_METHOD_CALL;
    else
        *error_code = impl->error_code;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_op_info_Cancel( IAsyncInfo *iface )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op_info( iface );
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI ad_op_info_Close( IAsyncInfo *iface )
{
    struct ad_async_get_for_user *impl = impl_from_ad_op_info( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IAsyncInfoVtbl ad_op_info_vtbl =
{
    ad_op_info_QueryInterface, ad_op_info_AddRef, ad_op_info_Release,
    ad_op_info_GetIids, ad_op_info_GetRuntimeClassName, ad_op_info_GetTrustLevel,
    ad_op_info_get_Id, ad_op_info_get_Status, ad_op_info_get_ErrorCode,
    ad_op_info_Cancel, ad_op_info_Close,
};

/* =========================================================================
 * SetVersionRequest & SetVersionDeferral
 * ========================================================================= */

struct set_version_request
{
    ISetVersionRequest ISetVersionRequest_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 current_version;
    UINT32 desired_version;
    CRITICAL_SECTION cs;
    LONG pending_deferrals;
    BOOL handler_done;
    HANDLE all_done_event;
};

struct set_version_deferral
{
    ISetVersionDeferral ISetVersionDeferral_iface;
    IUnknown *ftm;
    LONG ref;
    struct set_version_request *req;
    LONG completed;
};

static inline struct set_version_deferral *impl_from_deferral( ISetVersionDeferral *iface )
{
    return CONTAINING_RECORD( iface, struct set_version_deferral, ISetVersionDeferral_iface );
}

static HRESULT WINAPI deferral_QueryInterface( ISetVersionDeferral *iface, REFIID iid, void **out )
{
    struct set_version_deferral *impl = impl_from_deferral( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_ISetVersionDeferral ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI deferral_AddRef( ISetVersionDeferral *iface )
{
    struct set_version_deferral *impl = impl_from_deferral( iface );
    return InterlockedIncrement( &impl->ref );
}

static HRESULT WINAPI deferral_Complete( ISetVersionDeferral *iface );

static ULONG WINAPI deferral_Release( ISetVersionDeferral *iface )
{
    struct set_version_deferral *impl = impl_from_deferral( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        deferral_Complete( iface );
        if (impl->req) ISetVersionRequest_Release( &impl->req->ISetVersionRequest_iface );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI deferral_GetIids( ISetVersionDeferral *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_ISetVersionDeferral };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI deferral_GetRuntimeClassName( ISetVersionDeferral *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Storage.SetVersionDeferral", name );
}

static HRESULT WINAPI deferral_GetTrustLevel( ISetVersionDeferral *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI deferral_Complete( ISetVersionDeferral *iface )
{
    struct set_version_deferral *impl = impl_from_deferral( iface );
    if (InterlockedCompareExchange( &impl->completed, 1, 0 ) == 0)
    {
        EnterCriticalSection( &impl->req->cs );
        if (--impl->req->pending_deferrals == 0)
            SetEvent( impl->req->all_done_event );
        LeaveCriticalSection( &impl->req->cs );
    }
    return S_OK;
}

static const ISetVersionDeferralVtbl deferral_vtbl =
{
    deferral_QueryInterface, deferral_AddRef, deferral_Release,
    deferral_GetIids, deferral_GetRuntimeClassName, deferral_GetTrustLevel,
    deferral_Complete,
};

static inline struct set_version_request *impl_from_svreq( ISetVersionRequest *iface )
{
    return CONTAINING_RECORD( iface, struct set_version_request, ISetVersionRequest_iface );
}

static HRESULT WINAPI svreq_QueryInterface( ISetVersionRequest *iface, REFIID iid, void **out )
{
    struct set_version_request *impl = impl_from_svreq( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_ISetVersionRequest ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI svreq_AddRef( ISetVersionRequest *iface )
{
    struct set_version_request *impl = impl_from_svreq( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI svreq_Release( ISetVersionRequest *iface )
{
    struct set_version_request *impl = impl_from_svreq( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->all_done_event) CloseHandle( impl->all_done_event );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI svreq_GetIids( ISetVersionRequest *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_ISetVersionRequest };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI svreq_GetRuntimeClassName( ISetVersionRequest *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Storage.SetVersionRequest", name );
}

static HRESULT WINAPI svreq_GetTrustLevel( ISetVersionRequest *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI svreq_get_CurrentVersion( ISetVersionRequest *iface, UINT32 *version )
{
    struct set_version_request *impl = impl_from_svreq( iface );
    if (!version) return E_INVALIDARG;
    *version = impl->current_version;
    return S_OK;
}

static HRESULT WINAPI svreq_get_DesiredVersion( ISetVersionRequest *iface, UINT32 *version )
{
    struct set_version_request *impl = impl_from_svreq( iface );
    if (!version) return E_INVALIDARG;
    *version = impl->desired_version;
    return S_OK;
}

static HRESULT WINAPI svreq_GetDeferral( ISetVersionRequest *iface, ISetVersionDeferral **deferral )
{
    struct set_version_request *impl = impl_from_svreq( iface );
    struct set_version_deferral *def;

    if (!deferral) return E_INVALIDARG;
    *deferral = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->handler_done)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (!(def = calloc( 1, sizeof(*def) )))
    {
        LeaveCriticalSection( &impl->cs );
        return E_OUTOFMEMORY;
    }
    def->ISetVersionDeferral_iface.lpVtbl = &deferral_vtbl;
    def->ref = 1;
    def->req = impl;
    ISetVersionRequest_AddRef( iface );
    impl->pending_deferrals++;
    ResetEvent( impl->all_done_event );
    LeaveCriticalSection( &impl->cs );

    appdata_module_lock();
    *deferral = &def->ISetVersionDeferral_iface;
    return S_OK;
}

static const ISetVersionRequestVtbl svreq_vtbl =
{
    svreq_QueryInterface, svreq_AddRef, svreq_Release,
    svreq_GetIids, svreq_GetRuntimeClassName, svreq_GetTrustLevel,
    svreq_get_CurrentVersion, svreq_get_DesiredVersion, svreq_GetDeferral,
};

/* =========================================================================
 * Version Persistence
 * ========================================================================= */

static LONG version_tmp_seq = 0;

static HRESULT read_persisted_version( const WCHAR *settings_dir, const WCHAR *pfn, UINT32 *out_ver )
{
    WCHAR *path;
    HANDLE mutex = NULL, hfile;
    UINT32 ver = 0;
    DWORD read = 0;
    HRESULT hr;

    *out_ver = 0;
    if (!(path = join_path( settings_dir, L"version.dat" ))) return E_OUTOFMEMORY;
    if (FAILED(hr = lock_package_mutex( pfn, &mutex )))
    {
        free( path );
        return hr;
    }
    hfile = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hfile != INVALID_HANDLE_VALUE)
    {
        if (!ReadFile( hfile, &ver, sizeof(ver), &read, NULL ) || read != sizeof(ver))
            ver = 0;
        CloseHandle( hfile );
    }
    else
    {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
            hr = HRESULT_FROM_WIN32( err );
    }
    unlock_package_mutex( mutex );
    free( path );
    if (SUCCEEDED(hr)) *out_ver = ver;
    return hr;
}

static HRESULT write_persisted_version( const WCHAR *settings_dir, const WCHAR *pfn, UINT32 version )
{
    WCHAR *path, *tmp;
    HANDLE mutex = NULL, hfile = INVALID_HANDLE_VALUE;
    HRESULT hr;
    int attempt;

    if (FAILED(hr = ensure_directory_recursive( settings_dir ))) return hr;
    if (!(path = join_path( settings_dir, L"version.dat" ))) return E_OUTOFMEMORY;
    if (!(tmp = malloc( (wcslen( path ) + 48) * sizeof(WCHAR) )))
    {
        free( path );
        return E_OUTOFMEMORY;
    }

    if (FAILED(hr = lock_package_mutex( pfn, &mutex )))
    {
        free( tmp );
        free( path );
        return hr;
    }
    for (attempt = 0; attempt < 16; attempt++)
    {
        LONG seq = InterlockedIncrement( &version_tmp_seq );
        swprintf( tmp, wcslen( path ) + 48, L"%s.tmp.%lu.%lu.%ld", path,
                  GetCurrentProcessId(), GetCurrentThreadId(), seq );
        hfile = CreateFileW( tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL );
        if (hfile != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_FILE_EXISTS)
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            break;
        }
    }
    if (hfile == INVALID_HANDLE_VALUE)
    {
        if (SUCCEEDED(hr)) hr = HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
    }
    else
    {
        const BYTE *src = (const BYTE *)&version;
        DWORD off = 0;
        hr = S_OK;
        while (off < sizeof(version))
        {
            DWORD written = 0;
            if (!WriteFile( hfile, src + off, (DWORD)sizeof(version) - off, &written, NULL ))
            {
                DWORD err = GetLastError();
                hr = err ? HRESULT_FROM_WIN32( err ) : E_FAIL;
                break;
            }
            if (!written)
            {
                hr = E_FAIL;
                break;
            }
            off += written;
        }
        if (SUCCEEDED(hr) && !FlushFileBuffers( hfile ))
        {
            DWORD err = GetLastError();
            hr = err ? HRESULT_FROM_WIN32( err ) : E_FAIL;
        }
        CloseHandle( hfile );
        if (SUCCEEDED(hr) && !MoveFileExW( tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
        if (FAILED(hr)) DeleteFileW( tmp );
    }
    unlock_package_mutex( mutex );
    free( tmp );
    free( path );
    return hr;
}

/* =========================================================================
 * Windows.Storage.ApplicationData Implementation
 * ========================================================================= */

struct data_changed_entry
{
    INT64 token;
    ITypedEventHandler_ApplicationData_IInspectable *handler;
};

struct appdata_weak_ref;

struct application_data
{
    IApplicationData IApplicationData_iface;
    IApplicationData2 IApplicationData2_iface;
    IApplicationData3 IApplicationData3_iface;
    IClosable IClosable_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct appdata_weak_ref *weak_ref;
    IUnknown *ftm;
    LONG ref;

    struct pkg_identity pkg;
    WCHAR *local_app_data;
    WCHAR *pkg_state_root;
    WCHAR *local_dir;
    WCHAR *roaming_dir;
    WCHAR *temp_dir;
    WCHAR *localcache_dir;
    WCHAR *settings_dir;

    CRITICAL_SECTION cs;
    BOOL closed;
    INT64 next_token;
    struct data_changed_entry *events;
    size_t event_count;
    size_t event_cap;
};

static inline struct application_data *impl_from_IApplicationData( IApplicationData *iface )
{
    return CONTAINING_RECORD( iface, struct application_data, IApplicationData_iface );
}

static BOOL appdata_is_closed( struct application_data *impl )
{
    BOOL closed;
    EnterCriticalSection( &impl->cs );
    closed = impl->closed;
    LeaveCriticalSection( &impl->cs );
    return closed;
}

static const IID appdata_IID_IWeakReference = { 0x00000037, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const IID appdata_IID_IWeakReferenceSource = { 0x00000038, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

struct appdata_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    struct application_data *target;
};

static inline struct appdata_weak_ref *weak_from_IWeakReference( IWeakReference *iface )
{
    return CONTAINING_RECORD( iface, struct appdata_weak_ref, IWeakReference_iface );
}

static HRESULT WINAPI appdata_weak_QueryInterface( IWeakReference *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &appdata_IID_IWeakReference ) ||
        IsEqualIID( iid, &IID_IAgileObject ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI appdata_weak_AddRef( IWeakReference *iface )
{
    return InterlockedIncrement( &weak_from_IWeakReference( iface )->ref );
}

static ULONG WINAPI appdata_weak_Release( IWeakReference *iface )
{
    struct appdata_weak_ref *wr = weak_from_IWeakReference( iface );
    ULONG ref = InterlockedDecrement( &wr->ref );
    if (!ref) free( wr );
    return ref;
}

static HRESULT WINAPI appdata_weak_Resolve( IWeakReference *iface, REFIID iid, IInspectable **out )
{
    struct appdata_weak_ref *wr = weak_from_IWeakReference( iface );
    struct application_data *target = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared( &wr->lock );
    if (wr->target)
    {
        LONG cur;
        while ((cur = wr->target->ref) > 0)
        {
            if (InterlockedCompareExchange( &wr->target->ref, cur + 1, cur ) == cur)
            {
                target = wr->target;
                break;
            }
        }
    }
    ReleaseSRWLockShared( &wr->lock );

    if (!target) return S_OK;

    hr = IApplicationData_QueryInterface( &target->IApplicationData_iface, iid, (void **)out );
    IApplicationData_Release( &target->IApplicationData_iface );
    return hr;
}

static const IWeakReferenceVtbl appdata_weak_ref_vtbl =
{
    appdata_weak_QueryInterface,
    appdata_weak_AddRef,
    appdata_weak_Release,
    appdata_weak_Resolve,
};

static inline struct application_data *impl_from_IWeakReferenceSource( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct application_data, IWeakReferenceSource_iface );
}

static HRESULT WINAPI appdata_weak_src_QueryInterface( IWeakReferenceSource *iface, REFIID iid, void **out )
{
    struct application_data *impl = impl_from_IWeakReferenceSource( iface );
    return IApplicationData_QueryInterface( &impl->IApplicationData_iface, iid, out );
}

static ULONG WINAPI appdata_weak_src_AddRef( IWeakReferenceSource *iface )
{
    struct application_data *impl = impl_from_IWeakReferenceSource( iface );
    return IApplicationData_AddRef( &impl->IApplicationData_iface );
}

static ULONG WINAPI appdata_weak_src_Release( IWeakReferenceSource *iface )
{
    struct application_data *impl = impl_from_IWeakReferenceSource( iface );
    return IApplicationData_Release( &impl->IApplicationData_iface );
}

static HRESULT WINAPI appdata_weak_src_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **out )
{
    struct application_data *impl = impl_from_IWeakReferenceSource( iface );
    struct appdata_weak_ref *wr;

    if (!out) return E_POINTER;
    *out = NULL;

    EnterCriticalSection( &impl->cs );
    wr = impl->weak_ref;
    if (!wr)
    {
        if (!(wr = calloc( 1, sizeof(*wr) )))
        {
            LeaveCriticalSection( &impl->cs );
            return E_OUTOFMEMORY;
        }
        wr->IWeakReference_iface.lpVtbl = &appdata_weak_ref_vtbl;
        wr->ref = 1;
        InitializeSRWLock( &wr->lock );
        wr->target = impl;
        impl->weak_ref = wr;
    }
    InterlockedIncrement( &wr->ref );
    LeaveCriticalSection( &impl->cs );

    *out = &wr->IWeakReference_iface;
    return S_OK;
}

static const IWeakReferenceSourceVtbl appdata_weak_src_vtbl =
{
    appdata_weak_src_QueryInterface,
    appdata_weak_src_AddRef,
    appdata_weak_src_Release,
    appdata_weak_src_GetWeakReference,
};

static HRESULT WINAPI application_data_QueryInterface( IApplicationData *iface, REFIID iid, void **out )
{
    struct application_data *impl = impl_from_IApplicationData( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IApplicationData ))
    {
        *out = &impl->IApplicationData_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IApplicationData2 ))
    {
        *out = &impl->IApplicationData2_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IApplicationData3 ))
    {
        *out = &impl->IApplicationData3_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &appdata_IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    WARN( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI application_data_AddRef( IApplicationData *iface )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI application_data_Release( IApplicationData *iface )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        size_t i;
        if (impl->weak_ref)
        {
            AcquireSRWLockExclusive( &impl->weak_ref->lock );
            impl->weak_ref->target = NULL;
            ReleaseSRWLockExclusive( &impl->weak_ref->lock );
            IWeakReference_Release( &impl->weak_ref->IWeakReference_iface );
            impl->weak_ref = NULL;
        }
        InterlockedIncrement( &impl->ref );
        for (i = 0; i < impl->event_count; i++)
            ITypedEventHandler_ApplicationData_IInspectable_Release( impl->events[i].handler );
        free( impl->events );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl->local_app_data );
        free( impl->pkg_state_root );
        free( impl->local_dir );
        free( impl->roaming_dir );
        free( impl->temp_dir );
        free( impl->localcache_dir );
        free( impl->settings_dir );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI application_data_GetIids( IApplicationData *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IApplicationData, IID_IApplicationData2, IID_IApplicationData3, IID_IClosable };
    return appdata_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI application_data_GetRuntimeClassName( IApplicationData *iface, HSTRING *class_name )
{
    return appdata_make_hstring( RuntimeClass_Windows_Storage_ApplicationData, class_name );
}

static HRESULT WINAPI application_data_GetTrustLevel( IApplicationData *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI application_data_get_Version( IApplicationData *iface, UINT32 *value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );

    if (!value) return E_INVALIDARG;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return read_persisted_version( impl->settings_dir, impl->pkg.pfn, value );
}

struct set_version_ctx
{
    struct application_data *ad;
    UINT32 desired_version;
    IApplicationDataSetVersionHandler *handler;
};

static void set_version_ctx_free( void *p )
{
    struct set_version_ctx *ctx = p;
    if (ctx->handler) IApplicationDataSetVersionHandler_Release( ctx->handler );
    if (ctx->ad) IApplicationData_Release( &ctx->ad->IApplicationData_iface );
    free( ctx );
}

static HRESULT set_version_work( struct ad_async_action *act )
{
    struct set_version_ctx *ctx = act->ctx;
    struct set_version_request *req;
    UINT32 cur_ver = 0;
    HRESULT hr;

    if (FAILED(hr = read_persisted_version( ctx->ad->settings_dir, ctx->ad->pkg.pfn, &cur_ver )))
        return hr;

    if (!(req = calloc( 1, sizeof(*req) ))) return E_OUTOFMEMORY;
    req->ISetVersionRequest_iface.lpVtbl = &svreq_vtbl;
    req->ref = 1;
    req->current_version = cur_ver;
    req->desired_version = ctx->desired_version;
    req->pending_deferrals = 1; /* represents handler invocation itself */
    InitializeCriticalSection( &req->cs );
    req->all_done_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    if (!req->all_done_event)
    {
        DWORD err = GetLastError();
        DeleteCriticalSection( &req->cs );
        free( req );
        return HRESULT_FROM_WIN32( err );
    }
    appdata_module_lock();

    hr = IApplicationDataSetVersionHandler_Invoke( ctx->handler, &req->ISetVersionRequest_iface );
    EnterCriticalSection( &req->cs );
    req->handler_done = TRUE;
    if (--req->pending_deferrals == 0)
        SetEvent( req->all_done_event );
    LeaveCriticalSection( &req->cs );

    if (SUCCEEDED(hr))
    {
        WaitForSingleObject( req->all_done_event, INFINITE );
        hr = write_persisted_version( ctx->ad->settings_dir, ctx->ad->pkg.pfn, ctx->desired_version );
    }

    ISetVersionRequest_Release( &req->ISetVersionRequest_iface );
    return hr;
}

static HRESULT WINAPI application_data_SetVersionAsync( IApplicationData *iface, UINT32 version,
        IApplicationDataSetVersionHandler *handler, IAsyncAction **operation )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    struct set_version_ctx *ctx;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!handler) return E_INVALIDARG;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;
    ctx->ad = impl;
    IApplicationData_AddRef( iface );
    ctx->desired_version = version;
    ctx->handler = handler;
    IApplicationDataSetVersionHandler_AddRef( handler );
    return ad_action_start( set_version_work, ctx, set_version_ctx_free, operation );
}

struct clear_ctx
{
    struct application_data *ad;
    BOOL clear_all;
    ApplicationDataLocality locality;
};

static void clear_ctx_free( void *p )
{
    struct clear_ctx *ctx = p;
    if (ctx->ad) IApplicationData_Release( &ctx->ad->IApplicationData_iface );
    free( ctx );
}

static HRESULT clear_one_locality( struct application_data *ad, ApplicationDataLocality loc )
{
    HRESULT hr = S_OK;

    switch (loc)
    {
    case ApplicationDataLocality_Local:
        hr = delete_directory_children( ad->local_dir );
        if (SUCCEEDED(hr)) hr = appdata_settings_clear_locality( ad->settings_dir, ad->pkg.pfn, loc );
        break;
    case ApplicationDataLocality_Roaming:
        hr = delete_directory_children( ad->roaming_dir );
        if (SUCCEEDED(hr)) hr = appdata_settings_clear_locality( ad->settings_dir, ad->pkg.pfn, loc );
        break;
    case ApplicationDataLocality_Temporary:
        hr = delete_directory_children( ad->temp_dir );
        break;
    case ApplicationDataLocality_LocalCache:
        hr = delete_directory_children( ad->localcache_dir );
        break;
    case ApplicationDataLocality_SharedLocal:
        /* No-op when shared local disabled */
        hr = S_OK;
        break;
    default:
        hr = E_INVALIDARG;
        break;
    }
    return hr;
}

static HRESULT clear_work( struct ad_async_action *act )
{
    struct clear_ctx *ctx = act->ctx;
    HRESULT hr;

    if (ctx->clear_all)
    {
        hr = clear_one_locality( ctx->ad, ApplicationDataLocality_Local );
        if (SUCCEEDED(hr)) hr = clear_one_locality( ctx->ad, ApplicationDataLocality_Roaming );
        if (SUCCEEDED(hr)) hr = clear_one_locality( ctx->ad, ApplicationDataLocality_Temporary );
        if (SUCCEEDED(hr)) hr = clear_one_locality( ctx->ad, ApplicationDataLocality_LocalCache );
        return hr;
    }
    return clear_one_locality( ctx->ad, ctx->locality );
}

static HRESULT WINAPI application_data_ClearAllAsync( IApplicationData *iface, IAsyncAction **operation )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    struct clear_ctx *ctx;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;
    ctx->ad = impl;
    IApplicationData_AddRef( iface );
    ctx->clear_all = TRUE;
    return ad_action_start( clear_work, ctx, clear_ctx_free, operation );
}

static HRESULT WINAPI application_data_ClearAsync( IApplicationData *iface, ApplicationDataLocality locality,
        IAsyncAction **operation )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    struct clear_ctx *ctx;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    if ((INT32)locality < 0 || (INT32)locality >= 5) return E_INVALIDARG;

    if (!(ctx = calloc( 1, sizeof(*ctx) ))) return E_OUTOFMEMORY;
    ctx->ad = impl;
    IApplicationData_AddRef( iface );
    ctx->clear_all = FALSE;
    ctx->locality = locality;
    return ad_action_start( clear_work, ctx, clear_ctx_free, operation );
}

static HRESULT WINAPI application_data_get_LocalSettings( IApplicationData *iface, IApplicationDataContainer **value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return appdata_container_create( impl->settings_dir, impl->pkg.pfn, ApplicationDataLocality_Local, L"", value );
}

static HRESULT WINAPI application_data_get_RoamingSettings( IApplicationData *iface, IApplicationDataContainer **value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return appdata_container_create( impl->settings_dir, impl->pkg.pfn, ApplicationDataLocality_Roaming, L"", value );
}

static HRESULT WINAPI application_data_get_LocalFolder( IApplicationData *iface, IStorageFolder **value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return open_storage_folder( impl->local_dir, value );
}

static HRESULT WINAPI application_data_get_RoamingFolder( IApplicationData *iface, IStorageFolder **value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return open_storage_folder( impl->roaming_dir, value );
}

static HRESULT WINAPI application_data_get_TemporaryFolder( IApplicationData *iface, IStorageFolder **value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return open_storage_folder( impl->temp_dir, value );
}

static HRESULT WINAPI application_data_add_DataChanged( IApplicationData *iface,
        ITypedEventHandler_ApplicationData_IInspectable *handler, EventRegistrationToken *token )
{
    struct application_data *impl = impl_from_IApplicationData( iface );

    if (!handler || !token) return E_INVALIDARG;
    token->value = 0;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (impl->event_count == impl->event_cap)
    {
        size_t new_cap = impl->event_cap ? impl->event_cap * 2 : 4;
        struct data_changed_entry *arr = realloc( impl->events, new_cap * sizeof(*arr) );
        if (!arr)
        {
            LeaveCriticalSection( &impl->cs );
            return E_OUTOFMEMORY;
        }
        impl->events = arr;
        impl->event_cap = new_cap;
    }
    impl->events[impl->event_count].token = ++impl->next_token;
    impl->events[impl->event_count].handler = handler;
    ITypedEventHandler_ApplicationData_IInspectable_AddRef( handler );
    token->value = impl->events[impl->event_count].token;
    impl->event_count++;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI application_data_remove_DataChanged( IApplicationData *iface, EventRegistrationToken token )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    ITypedEventHandler_ApplicationData_IInspectable *removed = NULL;
    size_t i;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    for (i = 0; i < impl->event_count; i++)
    {
        if (impl->events[i].token == token.value)
        {
            removed = impl->events[i].handler;
            memmove( &impl->events[i], &impl->events[i + 1], (impl->event_count - i - 1) * sizeof(*impl->events) );
            impl->event_count--;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    if (removed) ITypedEventHandler_ApplicationData_IInspectable_Release( removed );
    return S_OK;
}

static HRESULT WINAPI application_data_SignalDataChanged( IApplicationData *iface )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    ITypedEventHandler_ApplicationData_IInspectable **snap = NULL;
    size_t i, count = 0;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    count = impl->event_count;
    if (count)
    {
        snap = malloc( count * sizeof(*snap) );
        if (snap)
        {
            for (i = 0; i < count; i++)
            {
                snap[i] = impl->events[i].handler;
                ITypedEventHandler_ApplicationData_IInspectable_AddRef( snap[i] );
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (snap)
    {
        IApplicationData_AddRef( iface );
        for (i = 0; i < count; i++)
        {
            ITypedEventHandler_ApplicationData_IInspectable_Invoke( snap[i], iface, NULL );
            ITypedEventHandler_ApplicationData_IInspectable_Release( snap[i] );
        }
        IApplicationData_Release( iface );
        free( snap );
    }
    return S_OK;
}

static HRESULT WINAPI application_data_get_RoamingStorageQuota( IApplicationData *iface, UINT64 *value )
{
    struct application_data *impl = impl_from_IApplicationData( iface );
    if (!value) return E_INVALIDARG;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    *value = 0;
    return S_OK;
}

static const struct IApplicationDataVtbl application_data_vtbl =
{
    application_data_QueryInterface,
    application_data_AddRef,
    application_data_Release,
    application_data_GetIids,
    application_data_GetRuntimeClassName,
    application_data_GetTrustLevel,
    application_data_get_Version,
    application_data_SetVersionAsync,
    application_data_ClearAllAsync,
    application_data_ClearAsync,
    application_data_get_LocalSettings,
    application_data_get_RoamingSettings,
    application_data_get_LocalFolder,
    application_data_get_RoamingFolder,
    application_data_get_TemporaryFolder,
    application_data_add_DataChanged,
    application_data_remove_DataChanged,
    application_data_SignalDataChanged,
    application_data_get_RoamingStorageQuota,
};

/* IApplicationData2 */
DEFINE_IINSPECTABLE( appdata2, IApplicationData2, struct application_data, IApplicationData_iface )

static HRESULT WINAPI appdata2_get_LocalCacheFolder( IApplicationData2 *iface, IStorageFolder **value )
{
    struct application_data *impl = impl_from_IApplicationData2( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    return open_storage_folder( impl->localcache_dir, value );
}

static const IApplicationData2Vtbl appdata2_vtbl =
{
    appdata2_QueryInterface, appdata2_AddRef, appdata2_Release,
    appdata2_GetIids, appdata2_GetRuntimeClassName, appdata2_GetTrustLevel,
    appdata2_get_LocalCacheFolder,
};

/* IApplicationData3 */
DEFINE_IINSPECTABLE( appdata3, IApplicationData3, struct application_data, IApplicationData_iface )

static BOOL validate_publisher_folder_name( HSTRING folder_name, const WCHAR **out_buf )
{
    const WCHAR *s;
    UINT32 len = 0, i;
    BOOL has_null = FALSE;

    if (!folder_name) return FALSE;
    if (FAILED(WindowsStringHasEmbeddedNull( folder_name, &has_null )) || has_null) return FALSE;
    s = WindowsGetStringRawBuffer( folder_name, &len );
    if (!s || !len || len > 255) return FALSE;
    if (s[0] == ' ' || s[len - 1] == ' ' || s[len - 1] == '.') return FALSE;
    if (!wcscmp( s, L"." ) || !wcscmp( s, L".." )) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = s[i];
        if (c < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|')
            return FALSE;
        if (c == '.' && i + 1 < len && s[i + 1] == '.') return FALSE;
    }
    *out_buf = s;
    return TRUE;
}

static BOOL verify_strict_child_path( const WCHAR *parent_dir, const WCHAR *child_path )
{
    HANDLE hparent, hchild;
    WCHAR parent_final[MAX_PATH * 4], child_final[MAX_PATH * 4];
    DWORD plen, clen;

    hparent = CreateFileW( parent_dir, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL );
    if (hparent == INVALID_HANDLE_VALUE) return FALSE;
    plen = GetFinalPathNameByHandleW( hparent, parent_final, ARRAY_SIZE(parent_final), FILE_NAME_NORMALIZED );
    CloseHandle( hparent );
    if (!plen || plen >= ARRAY_SIZE(parent_final)) return FALSE;

    hchild = CreateFileW( child_path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                          NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL );
    if (hchild == INVALID_HANDLE_VALUE) return FALSE;
    clen = GetFinalPathNameByHandleW( hchild, child_final, ARRAY_SIZE(child_final), FILE_NAME_NORMALIZED );
    CloseHandle( hchild );
    if (!clen || clen >= ARRAY_SIZE(child_final)) return FALSE;

    while (plen > 0 && parent_final[plen - 1] == '\\') parent_final[--plen] = 0;
    if (clen <= plen || child_final[plen] != '\\') return FALSE;
    return CompareStringOrdinal( parent_final, (int)plen, child_final, (int)plen, TRUE ) == CSTR_EQUAL;
}

static HRESULT resolve_publisher_cache_path( struct application_data *impl, HSTRING folder_name, WCHAR **out_path )
{
    const WCHAR *name = NULL;
    WCHAR *pub_base, *pub_dir, *full_path;
    DWORD attrs;
    BOOL declared;

    *out_path = NULL;
    if (!validate_publisher_folder_name( folder_name, &name )) return E_INVALIDARG;
    if (!impl->pkg.publisher_id[0]) return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );

    if (!(pub_base = join_path( impl->local_app_data, L"Publishers" ))) return E_OUTOFMEMORY;
    pub_dir = join_path( pub_base, impl->pkg.publisher_id );
    free( pub_base );
    if (!pub_dir) return E_OUTOFMEMORY;
    full_path = join_path( pub_dir, name );
    if (!full_path)
    {
        free( pub_dir );
        return E_OUTOFMEMORY;
    }

    declared = manifest_has_publisher_cache_folder( impl->pkg.pkg_root, name );
    attrs = GetFileAttributesW( full_path );
    if (!declared && (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)))
    {
        free( pub_dir );
        free( full_path );
        return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );
    }
    if (attrs != INVALID_FILE_ATTRIBUTES && !verify_strict_child_path( pub_dir, full_path ))
    {
        free( pub_dir );
        free( full_path );
        return E_ACCESSDENIED;
    }
    free( pub_dir );

    *out_path = full_path;
    return S_OK;
}

static HRESULT WINAPI appdata3_GetPublisherCacheFolder( IApplicationData3 *iface, HSTRING folder_name, IStorageFolder **value )
{
    struct application_data *impl = impl_from_IApplicationData3( iface );
    WCHAR *path = NULL;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    if (FAILED(hr = resolve_publisher_cache_path( impl, folder_name, &path ))) return hr;
    hr = open_storage_folder( path, value );
    free( path );
    return hr;
}

static HRESULT clear_pub_cache_work( struct ad_async_action *act )
{
    WCHAR *path = act->ctx;
    HRESULT hr = ensure_directory_recursive( path );
    if (SUCCEEDED(hr)) hr = delete_directory_children( path );
    return hr;
}

static HRESULT WINAPI appdata3_ClearPublisherCacheFolderAsync( IApplicationData3 *iface, HSTRING folder_name, IAsyncAction **operation )
{
    struct application_data *impl = impl_from_IApplicationData3( iface );
    WCHAR *path = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;
    if (FAILED(hr = resolve_publisher_cache_path( impl, folder_name, &path ))) return hr;
    return ad_action_start( clear_pub_cache_work, path, free, operation );
}

static HRESULT WINAPI appdata3_get_SharedLocalFolder( IApplicationData3 *iface, IStorageFolder **value )
{
    struct application_data *impl = impl_from_IApplicationData3( iface );
    DWORD allowed = 0, size = sizeof(allowed);
    LSTATUS st;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (appdata_is_closed( impl )) return RO_E_CLOSED;

    st = RegGetValueW( HKEY_LOCAL_MACHINE,
                       L"Software\\Policies\\Microsoft\\Windows\\CurrentVersion\\AppModel\\StateManager",
                       L"AllowSharedLocalAppData", RRF_RT_REG_DWORD, NULL, &allowed, &size );
    if (st != ERROR_SUCCESS || !allowed)
        return S_OK;

    {
        WCHAR *progdata = NULL, *rel, *full;
        HRESULT hr = SHGetKnownFolderPath( &FOLDERID_ProgramData, KF_FLAG_CREATE, NULL, &progdata );
        if (FAILED(hr)) return hr;
        if (!(rel = malloc( (wcslen( impl->pkg.pfn ) + 64) * sizeof(WCHAR) )))
        {
            CoTaskMemFree( progdata );
            return E_OUTOFMEMORY;
        }
        swprintf( rel, wcslen( impl->pkg.pfn ) + 64, L"Microsoft\\Windows\\AppRepository\\Packages\\%s\\SharedLocal", impl->pkg.pfn );
        full = join_path( progdata, rel );
        CoTaskMemFree( progdata );
        free( rel );
        if (!full) return E_OUTOFMEMORY;
        hr = open_storage_folder( full, value );
        free( full );
        return hr;
    }
}

static const IApplicationData3Vtbl appdata3_vtbl =
{
    appdata3_QueryInterface, appdata3_AddRef, appdata3_Release,
    appdata3_GetIids, appdata3_GetRuntimeClassName, appdata3_GetTrustLevel,
    appdata3_GetPublisherCacheFolder,
    appdata3_ClearPublisherCacheFolderAsync,
    appdata3_get_SharedLocalFolder,
};

/* IClosable */
DEFINE_IINSPECTABLE( appdata_closable, IClosable, struct application_data, IApplicationData_iface )

static HRESULT WINAPI appdata_closable_Close( IClosable *iface )
{
    struct application_data *impl = impl_from_IClosable( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IClosableVtbl appdata_closable_vtbl =
{
    appdata_closable_QueryInterface, appdata_closable_AddRef, appdata_closable_Release,
    appdata_closable_GetIids, appdata_closable_GetRuntimeClassName, appdata_closable_GetTrustLevel,
    appdata_closable_Close,
};

static HRESULT application_data_create( IApplicationData **out )
{
    struct application_data *impl;
    struct pkg_identity pkg;
    WCHAR *local_app_data = NULL, *packages_dir = NULL;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = get_current_package_identity( &pkg )))
        return hr;

    if (FAILED(hr = SHGetKnownFolderPath( &FOLDERID_LocalAppData, KF_FLAG_CREATE, NULL, &local_app_data )))
        return hr;

    if (!(impl = calloc( 1, sizeof(*impl) )))
    {
        CoTaskMemFree( local_app_data );
        return E_OUTOFMEMORY;
    }

    impl->IApplicationData_iface.lpVtbl = &application_data_vtbl;
    impl->IApplicationData2_iface.lpVtbl = &appdata2_vtbl;
    impl->IApplicationData3_iface.lpVtbl = &appdata3_vtbl;
    impl->IClosable_iface.lpVtbl = &appdata_closable_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &appdata_weak_src_vtbl;
    impl->ref = 1;
    impl->pkg = pkg;
    InitializeCriticalSection( &impl->cs );

    impl->local_app_data = wcsdup( local_app_data );
    CoTaskMemFree( local_app_data );

    packages_dir = impl->local_app_data ? join_path( impl->local_app_data, L"Packages" ) : NULL;
    impl->pkg_state_root = packages_dir ? join_path( packages_dir, pkg.pfn ) : NULL;
    free( packages_dir );
    if (impl->pkg_state_root)
    {
        impl->local_dir = join_path( impl->pkg_state_root, L"LocalState" );
        impl->roaming_dir = join_path( impl->pkg_state_root, L"RoamingState" );
        impl->temp_dir = join_path( impl->pkg_state_root, L"TempState" );
        impl->localcache_dir = join_path( impl->pkg_state_root, L"LocalCache" );
        impl->settings_dir = join_path( impl->pkg_state_root, L"Settings" );
    }

    appdata_module_lock();
    if (!impl->local_dir || !impl->roaming_dir || !impl->temp_dir || !impl->localcache_dir || !impl->settings_dir)
    {
        IApplicationData_Release( &impl->IApplicationData_iface );
        return E_OUTOFMEMORY;
    }

    ensure_directory_recursive( impl->local_dir );
    ensure_directory_recursive( impl->roaming_dir );
    ensure_directory_recursive( impl->temp_dir );
    ensure_directory_recursive( impl->localcache_dir );
    ensure_directory_recursive( impl->settings_dir );

    *out = &impl->IApplicationData_iface;
    return S_OK;
}

/* =========================================================================
 * Activation Factory & Statics (IApplicationDataStatics, IApplicationDataStatics2)
 * ========================================================================= */

struct application_data_statics
{
    IActivationFactory IActivationFactory_iface;
    IApplicationDataStatics IApplicationDataStatics_iface;
    IApplicationDataStatics2 IApplicationDataStatics2_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct application_data_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct application_data_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct application_data_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) ||
        IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) ||
        IsEqualIID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IApplicationDataStatics ))
    {
        *out = &impl->IApplicationDataStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IApplicationDataStatics2 ))
    {
        *out = &impl->IApplicationDataStatics2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct application_data_statics *impl = impl_from_IActivationFactory( iface );
    appdata_module_lock();
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct application_data_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    appdata_module_unlock();
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IApplicationDataStatics, IID_IApplicationDataStatics2 };
    return appdata_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    *class_name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( application_data_statics, IApplicationDataStatics, struct application_data_statics, IActivationFactory_iface )

static HRESULT WINAPI application_data_statics_get_Current( IApplicationDataStatics *iface, IApplicationData **value )
{
    TRACE( "iface %p, value %p\n", iface, value );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return application_data_create( value );
}

static const struct IApplicationDataStaticsVtbl application_data_statics_vtbl =
{
    application_data_statics_QueryInterface,
    application_data_statics_AddRef,
    application_data_statics_Release,
    application_data_statics_GetIids,
    application_data_statics_GetRuntimeClassName,
    application_data_statics_GetTrustLevel,
    application_data_statics_get_Current,
};

DEFINE_IINSPECTABLE( application_data_statics2, IApplicationDataStatics2, struct application_data_statics, IActivationFactory_iface )

static HRESULT WINAPI application_data_statics2_GetForUserAsync( IApplicationDataStatics2 *iface, IUser *user,
        IAsyncOperation_ApplicationData **operation )
{
    struct ad_async_get_for_user *op;
    IApplicationData *ad = NULL;
    HRESULT hr;

    TRACE( "iface %p, user %p, operation %p.\n", iface, user, operation );

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!user) return E_INVALIDARG;

    if (!(op = calloc( 1, sizeof(*op) ))) return E_OUTOFMEMORY;
    op->iface.lpVtbl = &ad_op_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &ad_op_info_vtbl;
    op->ref = 1;
    op->id = (UINT32)InterlockedIncrement( &next_async_id );
    if (!op->id) op->id = (UINT32)InterlockedIncrement( &next_async_id );
    op->handler = HANDLER_UNSET;
    InitializeCriticalSection( &op->cs );
    appdata_module_lock();

    hr = application_data_create( &ad );
    op->result = ad;
    op->error_code = hr;
    op->status = FAILED(hr) ? Error : Completed;

    *operation = &op->iface;
    return S_OK;
}

static const struct IApplicationDataStatics2Vtbl application_data_statics2_vtbl =
{
    application_data_statics2_QueryInterface,
    application_data_statics2_AddRef,
    application_data_statics2_Release,
    application_data_statics2_GetIids,
    application_data_statics2_GetRuntimeClassName,
    application_data_statics2_GetTrustLevel,
    application_data_statics2_GetForUserAsync,
};

static struct application_data_statics application_data_statics =
{
    { &factory_vtbl },
    { &application_data_statics_vtbl },
    { &application_data_statics2_vtbl },
    NULL,
    1,
};

IActivationFactory *application_data_factory = &application_data_statics.IActivationFactory_iface;
