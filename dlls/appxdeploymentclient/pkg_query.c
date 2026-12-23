/* WinRT Windows.Management.Deployment Package Query & Windows.ApplicationModel.Package
 *
 * Copyright (C) 2026 Wine contributors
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
#include <string.h>
#include <wchar.h>

#include "private.h"
#include "roapi.h"
#include "sddl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appx);

static HRESULT create_hstr( const WCHAR *s, HSTRING *out )
{
    if (!out) return E_POINTER;
    if (!s || !*s)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString( s, (UINT32)wcslen( s ), out );
}

static const IID local_IID_IStorageFolderStatics =
    {0x08f327ff, 0x85d5, 0x48b9, {0xae, 0xe9, 0x28, 0x51, 0x1e, 0x33, 0x9f, 0x9f}};

typedef struct local_IStorageFolderStatics local_IStorageFolderStatics;
struct local_IStorageFolderStaticsVtbl
{
    HRESULT (WINAPI *QueryInterface)(local_IStorageFolderStatics *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(local_IStorageFolderStatics *);
    ULONG   (WINAPI *Release)(local_IStorageFolderStatics *);
    HRESULT (WINAPI *GetIids)(local_IStorageFolderStatics *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(local_IStorageFolderStatics *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(local_IStorageFolderStatics *, TrustLevel *);
    HRESULT (WINAPI *GetFolderFromPathAsync)(local_IStorageFolderStatics *, HSTRING,
                                             IAsyncOperation_StorageFolder **);
};
struct local_IStorageFolderStatics { const struct local_IStorageFolderStaticsVtbl *lpVtbl; };

static HRESULT create_storage_folder_for_path( const WCHAR *path, IStorageFolder **out )
{
    static const WCHAR class_name[] = L"Windows.Storage.StorageFolder";
    local_IStorageFolderStatics *statics = NULL;
    IAsyncOperation_StorageFolder *op = NULL;
    HSTRING hclass = NULL, hpath = NULL;
    HRESULT hr;

    *out = NULL;
    if (!path || !*path) return HRESULT_FROM_WIN32( ERROR_FILE_NOT_FOUND );

    if (FAILED( hr = WindowsCreateString( class_name, ARRAY_SIZE(class_name) - 1, &hclass ) ))
        return hr;
    hr = RoGetActivationFactory( hclass, &local_IID_IStorageFolderStatics, (void **)&statics );
    WindowsDeleteString( hclass );
    if (FAILED( hr )) return hr;

    if (SUCCEEDED( hr = WindowsCreateString( path, (UINT32)wcslen( path ), &hpath ) ))
    {
        hr = statics->lpVtbl->GetFolderFromPathAsync( statics, hpath, &op );
        WindowsDeleteString( hpath );
    }
    statics->lpVtbl->Release( statics );
    if (FAILED( hr ) || !op) return hr;

    hr = IAsyncOperation_StorageFolder_GetResults( op, out );
    IAsyncOperation_StorageFolder_Release( op );
    return hr;
}

struct pkg_metadata
{
    WCHAR name[128];
    WCHAR publisher[512];
    WCHAR publisher_id[32];
    WCHAR resource_id[64];
    WCHAR full_name[256];
    WCHAR family_name[160];
    WCHAR display_name[256];
    WCHAR publisher_display_name[256];
    WCHAR description[512];
    WCHAR app_id[128];
    WCHAR executable[MAX_PATH];
    WCHAR install_path[MAX_PATH * 2];
    PackageVersion version;
    ProcessorArchitecture arch;
    BOOL is_framework;
    BOOL is_resource;
    BOOL is_bundle;
    BOOL is_optional;
    BOOL is_dev_mode;
};

static BOOL parse_full_name_metadata( const WCHAR *full_name, struct pkg_metadata *meta )
{
    const WCHAR *p1, *p2, *p3, *p4;
    WCHAR ver_buf[64], arch_buf[32];
    unsigned int maj = 0, min = 0, bld = 0, rev = 0;
    size_t nlen, vlen, alen, rlen, plen;

    if (!full_name || !*full_name) return FALSE;
    p1 = wcschr( full_name, '_' );
    if (!p1 || p1 == full_name) return FALSE;
    p2 = wcschr( p1 + 1, '_' );
    if (!p2 || p2 == p1 + 1) return FALSE;
    p3 = wcschr( p2 + 1, '_' );
    if (!p3 || p3 == p2 + 1) return FALSE;
    p4 = wcschr( p3 + 1, '_' );
    if (!p4) return FALSE;

    nlen = (size_t)(p1 - full_name);
    vlen = (size_t)(p2 - (p1 + 1));
    alen = (size_t)(p3 - (p2 + 1));
    rlen = (size_t)(p4 - (p3 + 1));
    plen = wcslen( p4 + 1 );

    if (nlen >= ARRAY_SIZE(meta->name) || vlen >= ARRAY_SIZE(ver_buf) ||
        alen >= ARRAY_SIZE(arch_buf) || rlen >= ARRAY_SIZE(meta->resource_id) ||
        plen == 0 || plen >= ARRAY_SIZE(meta->publisher_id))
        return FALSE;

    memcpy( meta->name, full_name, nlen * sizeof(WCHAR) );
    meta->name[nlen] = 0;

    memcpy( ver_buf, p1 + 1, vlen * sizeof(WCHAR) );
    ver_buf[vlen] = 0;
    if (swscanf( ver_buf, L"%u.%u.%u.%u", &maj, &min, &bld, &rev ) != 4)
        return FALSE;
    meta->version.Major = (UINT16)maj;
    meta->version.Minor = (UINT16)min;
    meta->version.Build = (UINT16)bld;
    meta->version.Revision = (UINT16)rev;

    memcpy( arch_buf, p2 + 1, alen * sizeof(WCHAR) );
    arch_buf[alen] = 0;
    if (!wcsicmp( arch_buf, L"x86" )) meta->arch = ProcessorArchitecture_X86;
    else if (!wcsicmp( arch_buf, L"arm" )) meta->arch = ProcessorArchitecture_Arm;
    else if (!wcsicmp( arch_buf, L"x64" )) meta->arch = ProcessorArchitecture_X64;
    else if (!wcsicmp( arch_buf, L"neutral" )) meta->arch = ProcessorArchitecture_Neutral;
    else if (!wcsicmp( arch_buf, L"arm64" )) meta->arch = ProcessorArchitecture_Arm64;
    else meta->arch = ProcessorArchitecture_Unknown;

    memcpy( meta->resource_id, p3 + 1, rlen * sizeof(WCHAR) );
    meta->resource_id[rlen] = 0;

    memcpy( meta->publisher_id, p4 + 1, (plen + 1) * sizeof(WCHAR) );
    lstrcpynW( meta->full_name, full_name, ARRAY_SIZE(meta->full_name) );
    swprintf( meta->family_name, ARRAY_SIZE(meta->family_name), L"%s_%s", meta->name, meta->publisher_id );
    return TRUE;
}

static void read_reg_str( HKEY hk, const WCHAR *val_name, WCHAR *out, size_t cap )
{
    DWORD type = 0, cb = (DWORD)(cap * sizeof(WCHAR));
    if (!out || cap == 0) return;
    if (RegQueryValueExW( hk, val_name, NULL, &type, (BYTE *)out, &cb ) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && cb >= sizeof(WCHAR))
    {
        out[cap - 1] = 0;
    }
    else
    {
        out[0] = 0;
    }
}

static BOOL read_reg_dword_bool( HKEY hk, const WCHAR *val_name, BOOL def_val )
{
    DWORD type = 0, val = 0, cb = sizeof(val);
    if (RegQueryValueExW( hk, val_name, NULL, &type, (BYTE *)&val, &cb ) == ERROR_SUCCESS &&
        type == REG_DWORD)
        return val != 0;
    return def_val;
}

/* Lightweight UTF-8 AppxManifest.xml attribute/element extractor for Publisher/DisplayName/Framework */
static void enrich_metadata_from_manifest( struct pkg_metadata *meta )
{
    WCHAR mpath[MAX_PATH * 2 + 32];
    HANDLE hf;
    LARGE_INTEGER li;
    DWORD rd = 0;
    char *buf;
    const char *p;

    if (!meta->install_path[0]) return;
    swprintf( mpath, ARRAY_SIZE(mpath), L"%s\\AppxManifest.xml", meta->install_path );
    hf = CreateFileW( mpath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hf == INVALID_HANDLE_VALUE) return;
    if (!GetFileSizeEx( hf, &li ) || li.QuadPart <= 0 || li.QuadPart > 1024 * 1024)
    {
        CloseHandle( hf );
        return;
    }
    buf = malloc( (size_t)li.QuadPart + 1 );
    if (!buf)
    {
        CloseHandle( hf );
        return;
    }
    if (!ReadFile( hf, buf, (DWORD)li.QuadPart, &rd, NULL ))
    {
        free( buf );
        CloseHandle( hf );
        return;
    }
    CloseHandle( hf );
    buf[rd] = 0;

    if (!meta->publisher[0] && (p = strstr( buf, "<Identity" )))
    {
        const char *gt = strchr( p, '>' );
        const char *pub = gt ? strstr( p, "Publisher=\"" ) : NULL;
        if (pub && pub < gt)
        {
            const char *vs = pub + 11;
            const char *ve = strchr( vs, '"' );
            if (ve && ve < gt)
                MultiByteToWideChar( CP_UTF8, 0, vs, (int)(ve - vs), meta->publisher, ARRAY_SIZE(meta->publisher) - 1 );
        }
    }

    if (!meta->display_name[0] && (p = strstr( buf, "<DisplayName>" )))
    {
        const char *vs = p + 13;
        const char *ve = strstr( vs, "</DisplayName>" );
        if (ve)
            MultiByteToWideChar( CP_UTF8, 0, vs, (int)(ve - vs), meta->display_name, ARRAY_SIZE(meta->display_name) - 1 );
    }

    if (!meta->publisher_display_name[0] && (p = strstr( buf, "<PublisherDisplayName>" )))
    {
        const char *vs = p + 22;
        const char *ve = strstr( vs, "</PublisherDisplayName>" );
        if (ve)
            MultiByteToWideChar( CP_UTF8, 0, vs, (int)(ve - vs), meta->publisher_display_name,
                                 ARRAY_SIZE(meta->publisher_display_name) - 1 );
    }

    if (!meta->is_framework && strstr( buf, "<Framework>true</Framework>" ))
        meta->is_framework = TRUE;
    if (!meta->is_resource && strstr( buf, "<ResourcePackage>true</ResourcePackage>" ))
        meta->is_resource = TRUE;

    free( buf );
}

/* =========================================================================
 * Windows.ApplicationModel.PackageId
 * ========================================================================= */

struct pkg_id_obj
{
    IPackageId IPackageId_iface;
    IPackageIdWithMetadata IPackageIdWithMetadata_iface;
    LONG ref;
    struct pkg_metadata meta;
};

static inline struct pkg_id_obj *impl_from_IPackageId( IPackageId *iface )
{
    return CONTAINING_RECORD( iface, struct pkg_id_obj, IPackageId_iface );
}

static HRESULT WINAPI pkg_id_QueryInterface( IPackageId *iface, REFIID iid, void **out )
{
    struct pkg_id_obj *impl = impl_from_IPackageId( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IPackageId ))
    {
        *out = &impl->IPackageId_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPackageIdWithMetadata ))
    {
        *out = &impl->IPackageIdWithMetadata_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_id_AddRef( IPackageId *iface )
{
    return InterlockedIncrement( &impl_from_IPackageId( iface )->ref );
}

static ULONG WINAPI pkg_id_Release( IPackageId *iface )
{
    struct pkg_id_obj *impl = impl_from_IPackageId( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pkg_id_GetIids( IPackageId *iface, ULONG *count, IID **iids )
{
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI pkg_id_GetRuntimeClassName( IPackageId *iface, HSTRING *name )
{
    return create_hstr( RuntimeClass_Windows_ApplicationModel_PackageId, name );
}

static HRESULT WINAPI pkg_id_GetTrustLevel( IPackageId *iface, TrustLevel *level )
{
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pkg_id_get_Name( IPackageId *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageId( iface )->meta.name, v );
}

static HRESULT WINAPI pkg_id_get_Version( IPackageId *iface, PackageVersion *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackageId( iface )->meta.version;
    return S_OK;
}

static HRESULT WINAPI pkg_id_get_Architecture( IPackageId *iface, ProcessorArchitecture *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackageId( iface )->meta.arch;
    return S_OK;
}

static HRESULT WINAPI pkg_id_get_ResourceId( IPackageId *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageId( iface )->meta.resource_id, v );
}

static HRESULT WINAPI pkg_id_get_Publisher( IPackageId *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageId( iface )->meta.publisher, v );
}

static HRESULT WINAPI pkg_id_get_PublisherId( IPackageId *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageId( iface )->meta.publisher_id, v );
}

static HRESULT WINAPI pkg_id_get_FullName( IPackageId *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageId( iface )->meta.full_name, v );
}

static HRESULT WINAPI pkg_id_get_FamilyName( IPackageId *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageId( iface )->meta.family_name, v );
}

static const IPackageIdVtbl pkg_id_vtbl =
{
    pkg_id_QueryInterface,
    pkg_id_AddRef,
    pkg_id_Release,
    pkg_id_GetIids,
    pkg_id_GetRuntimeClassName,
    pkg_id_GetTrustLevel,
    pkg_id_get_Name,
    pkg_id_get_Version,
    pkg_id_get_Architecture,
    pkg_id_get_ResourceId,
    pkg_id_get_Publisher,
    pkg_id_get_PublisherId,
    pkg_id_get_FullName,
    pkg_id_get_FamilyName,
};

DEFINE_IINSPECTABLE( pkg_id_meta, IPackageIdWithMetadata, struct pkg_id_obj, IPackageId_iface );

static HRESULT WINAPI pkg_id_meta_get_ProductId( IPackageIdWithMetadata *iface, HSTRING *v )
{
    return create_hstr( L"", v );
}

static HRESULT WINAPI pkg_id_meta_get_Author( IPackageIdWithMetadata *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackageIdWithMetadata( iface )->meta.publisher_display_name, v );
}

static const IPackageIdWithMetadataVtbl pkg_id_meta_vtbl =
{
    pkg_id_meta_QueryInterface,
    pkg_id_meta_AddRef,
    pkg_id_meta_Release,
    pkg_id_meta_GetIids,
    pkg_id_meta_GetRuntimeClassName,
    pkg_id_meta_GetTrustLevel,
    pkg_id_meta_get_ProductId,
    pkg_id_meta_get_Author,
};

/* =========================================================================
 * Windows.ApplicationModel.PackageStatus
 * ========================================================================= */

struct pkg_status_obj
{
    IPackageStatus IPackageStatus_iface;
    IPackageStatus2 IPackageStatus2_iface;
    LONG ref;
};

static inline struct pkg_status_obj *impl_from_IPackageStatus( IPackageStatus *iface )
{
    return CONTAINING_RECORD( iface, struct pkg_status_obj, IPackageStatus_iface );
}

static HRESULT WINAPI pkg_status_QueryInterface( IPackageStatus *iface, REFIID iid, void **out )
{
    struct pkg_status_obj *impl = impl_from_IPackageStatus( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IPackageStatus ))
    {
        *out = &impl->IPackageStatus_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPackageStatus2 ))
    {
        *out = &impl->IPackageStatus2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_status_AddRef( IPackageStatus *iface )
{
    return InterlockedIncrement( &impl_from_IPackageStatus( iface )->ref );
}

static ULONG WINAPI pkg_status_Release( IPackageStatus *iface )
{
    struct pkg_status_obj *impl = impl_from_IPackageStatus( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pkg_status_GetIids( IPackageStatus *iface, ULONG *count, IID **iids )
{
    *count = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI pkg_status_GetRuntimeClassName( IPackageStatus *iface, HSTRING *name )
{
    return create_hstr( RuntimeClass_Windows_ApplicationModel_PackageStatus, name );
}

static HRESULT WINAPI pkg_status_GetTrustLevel( IPackageStatus *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI pkg_status_VerifyIsOK( IPackageStatus *iface, boolean *v )
{
    if (!v) return E_POINTER; *v = TRUE; return S_OK;
}

static HRESULT WINAPI pkg_status_get_False( IPackageStatus *iface, boolean *v )
{
    if (!v) return E_POINTER; *v = FALSE; return S_OK;
}

static const IPackageStatusVtbl pkg_status_vtbl =
{
    pkg_status_QueryInterface,
    pkg_status_AddRef,
    pkg_status_Release,
    pkg_status_GetIids,
    pkg_status_GetRuntimeClassName,
    pkg_status_GetTrustLevel,
    pkg_status_VerifyIsOK,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
    pkg_status_get_False,
};

DEFINE_IINSPECTABLE( pkg_status2, IPackageStatus2, struct pkg_status_obj, IPackageStatus_iface );

static HRESULT WINAPI pkg_status2_get_IsPartiallyStaged( IPackageStatus2 *iface, boolean *v )
{
    if (!v) return E_POINTER; *v = FALSE; return S_OK;
}

static const IPackageStatus2Vtbl pkg_status2_vtbl =
{
    pkg_status2_QueryInterface,
    pkg_status2_AddRef,
    pkg_status2_Release,
    pkg_status2_GetIids,
    pkg_status2_GetRuntimeClassName,
    pkg_status2_GetTrustLevel,
    pkg_status2_get_IsPartiallyStaged,
};

/* =========================================================================
 * IVector<Package*> / IVectorView<Package*> / IIterable<Package*> / IIterator<Package*>
 * ========================================================================= */

struct pkg_vec_obj
{
    IVector_Package IVector_Package_iface;
    IVectorView_Package IVectorView_Package_iface;
    IIterable_Package IIterable_Package_iface;
    LONG ref;
    IPackage **items;
    UINT32 count;
    UINT32 cap;
};

struct pkg_iter_obj
{
    IIterator_Package IIterator_Package_iface;
    LONG ref;
    struct pkg_vec_obj *vec;
    UINT32 pos;
};

static inline struct pkg_vec_obj *impl_from_IVector_Package( IVector_Package *iface )
{
    return CONTAINING_RECORD( iface, struct pkg_vec_obj, IVector_Package_iface );
}

static inline struct pkg_iter_obj *impl_from_IIterator_Package( IIterator_Package *iface )
{
    return CONTAINING_RECORD( iface, struct pkg_iter_obj, IIterator_Package_iface );
}

static HRESULT WINAPI pkg_iter_QueryInterface( IIterator_Package *iface, REFIID iid, void **out )
{
    struct pkg_iter_obj *impl = impl_from_IIterator_Package( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_Package ))
    {
        *out = &impl->IIterator_Package_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_iter_AddRef( IIterator_Package *iface )
{
    return InterlockedIncrement( &impl_from_IIterator_Package( iface )->ref );
}

static ULONG WINAPI pkg_iter_Release( IIterator_Package *iface )
{
    struct pkg_iter_obj *impl = impl_from_IIterator_Package( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IVector_Package_Release( &impl->vec->IVector_Package_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pkg_iter_GetIids( IIterator_Package *iface, ULONG *count, IID **iids )
{
    *count = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI pkg_iter_GetRuntimeClassName( IIterator_Package *iface, HSTRING *name )
{
    return create_hstr( L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.Package>", name );
}

static HRESULT WINAPI pkg_iter_GetTrustLevel( IIterator_Package *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI pkg_iter_get_Current( IIterator_Package *iface, IPackage **val )
{
    struct pkg_iter_obj *impl = impl_from_IIterator_Package( iface );
    if (!val) return E_POINTER;
    if (impl->pos >= impl->vec->count)
    {
        *val = NULL;
        return E_BOUNDS;
    }
    *val = impl->vec->items[impl->pos];
    IPackage_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI pkg_iter_get_HasCurrent( IIterator_Package *iface, boolean *val )
{
    struct pkg_iter_obj *impl = impl_from_IIterator_Package( iface );
    if (!val) return E_POINTER;
    *val = (impl->pos < impl->vec->count);
    return S_OK;
}

static HRESULT WINAPI pkg_iter_MoveNext( IIterator_Package *iface, boolean *val )
{
    struct pkg_iter_obj *impl = impl_from_IIterator_Package( iface );
    if (!val) return E_POINTER;
    if (impl->pos < impl->vec->count) impl->pos++;
    *val = (impl->pos < impl->vec->count);
    return S_OK;
}

static HRESULT WINAPI pkg_iter_GetMany( IIterator_Package *iface, UINT32 cap, IPackage **items, UINT32 *actual )
{
    struct pkg_iter_obj *impl = impl_from_IIterator_Package( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->pos < impl->vec->count)
    {
        items[n] = impl->vec->items[impl->pos++];
        IPackage_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_PackageVtbl pkg_iter_vtbl =
{
    pkg_iter_QueryInterface,
    pkg_iter_AddRef,
    pkg_iter_Release,
    pkg_iter_GetIids,
    pkg_iter_GetRuntimeClassName,
    pkg_iter_GetTrustLevel,
    pkg_iter_get_Current,
    pkg_iter_get_HasCurrent,
    pkg_iter_MoveNext,
    pkg_iter_GetMany,
};

static HRESULT WINAPI pkg_vec_QueryInterface( IVector_Package *iface, REFIID iid, void **out )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVector_Package ))
    {
        *out = &impl->IVector_Package_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IVectorView_Package ))
    {
        *out = &impl->IVectorView_Package_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_Package ))
    {
        *out = &impl->IIterable_Package_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_vec_AddRef( IVector_Package *iface )
{
    return InterlockedIncrement( &impl_from_IVector_Package( iface )->ref );
}

static ULONG WINAPI pkg_vec_Release( IVector_Package *iface )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IPackage_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pkg_vec_GetIids( IVector_Package *iface, ULONG *count, IID **iids )
{
    *count = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI pkg_vec_GetRuntimeClassName( IVector_Package *iface, HSTRING *name )
{
    return create_hstr( L"Windows.Foundation.Collections.IVector`1<Windows.ApplicationModel.Package>", name );
}

static HRESULT WINAPI pkg_vec_GetTrustLevel( IVector_Package *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI pkg_vec_GetAt( IVector_Package *iface, UINT32 idx, IPackage **val )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (!val) return E_POINTER;
    if (idx >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[idx];
    IPackage_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI pkg_vec_get_Size( IVector_Package *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = impl_from_IVector_Package( iface )->count;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_GetView( IVector_Package *iface, IVectorView_Package **view )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (!view) return E_POINTER;
    *view = &impl->IVectorView_Package_iface;
    IVectorView_Package_AddRef( *view );
    return S_OK;
}

static HRESULT WINAPI pkg_vec_IndexOf( IVector_Package *iface, IPackage *val, UINT32 *idx, boolean *found )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    UINT32 i;
    if (!idx || !found) return E_POINTER;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == val)
        {
            *idx = i;
            *found = TRUE;
            return S_OK;
        }
    }
    *idx = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_SetAt( IVector_Package *iface, UINT32 idx, IPackage *val )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (idx >= impl->count) return E_BOUNDS;
    if (val) IPackage_AddRef( val );
    IPackage_Release( impl->items[idx] );
    impl->items[idx] = val;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_InsertAt( IVector_Package *iface, UINT32 idx, IPackage *val )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count == impl->cap)
    {
        UINT32 ncap = impl->cap ? impl->cap * 2 : 16;
        IPackage **na = realloc( impl->items, ncap * sizeof(*na) );
        if (!na) return E_OUTOFMEMORY;
        impl->items = na;
        impl->cap = ncap;
    }
    if (idx < impl->count)
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val;
    if (val) IPackage_AddRef( val );
    impl->count++;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_RemoveAt( IVector_Package *iface, UINT32 idx )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (idx >= impl->count) return E_BOUNDS;
    IPackage_Release( impl->items[idx] );
    if (idx + 1 < impl->count)
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_Append( IVector_Package *iface, IPackage *val )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    return pkg_vec_InsertAt( iface, impl->count, val );
}

static HRESULT WINAPI pkg_vec_RemoveAtEnd( IVector_Package *iface )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    if (!impl->count) return E_BOUNDS;
    return pkg_vec_RemoveAt( iface, impl->count - 1 );
}

static HRESULT WINAPI pkg_vec_Clear( IVector_Package *iface )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    UINT32 i;
    for (i = 0; i < impl->count; i++) IPackage_Release( impl->items[i] );
    impl->count = 0;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_GetMany( IVector_Package *iface, UINT32 start, UINT32 cap, IPackage **items, UINT32 *actual )
{
    struct pkg_vec_obj *impl = impl_from_IVector_Package( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        IPackage_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static HRESULT WINAPI pkg_vec_ReplaceAll( IVector_Package *iface, UINT32 count, IPackage **items )
{
    UINT32 i;
    HRESULT hr;
    pkg_vec_Clear( iface );
    for (i = 0; i < count; i++)
    {
        if (FAILED( hr = pkg_vec_Append( iface, items[i] ) )) return hr;
    }
    return S_OK;
}

static const IVector_PackageVtbl pkg_vec_vtbl =
{
    pkg_vec_QueryInterface,
    pkg_vec_AddRef,
    pkg_vec_Release,
    pkg_vec_GetIids,
    pkg_vec_GetRuntimeClassName,
    pkg_vec_GetTrustLevel,
    pkg_vec_GetAt,
    pkg_vec_get_Size,
    pkg_vec_GetView,
    pkg_vec_IndexOf,
    pkg_vec_SetAt,
    pkg_vec_InsertAt,
    pkg_vec_RemoveAt,
    pkg_vec_Append,
    pkg_vec_RemoveAtEnd,
    pkg_vec_Clear,
    pkg_vec_GetMany,
    pkg_vec_ReplaceAll,
};

DEFINE_IINSPECTABLE( pkg_vec_view, IVectorView_Package, struct pkg_vec_obj, IVector_Package_iface );

static HRESULT WINAPI pkg_vec_view_GetAt( IVectorView_Package *iface, UINT32 idx, IPackage **val )
{
    return pkg_vec_GetAt( &impl_from_IVectorView_Package( iface )->IVector_Package_iface, idx, val );
}

static HRESULT WINAPI pkg_vec_view_get_Size( IVectorView_Package *iface, UINT32 *size )
{
    return pkg_vec_get_Size( &impl_from_IVectorView_Package( iface )->IVector_Package_iface, size );
}

static HRESULT WINAPI pkg_vec_view_IndexOf( IVectorView_Package *iface, IPackage *val, UINT32 *idx, boolean *found )
{
    return pkg_vec_IndexOf( &impl_from_IVectorView_Package( iface )->IVector_Package_iface, val, idx, found );
}

static HRESULT WINAPI pkg_vec_view_GetMany( IVectorView_Package *iface, UINT32 start, UINT32 cap, IPackage **items, UINT32 *actual )
{
    return pkg_vec_GetMany( &impl_from_IVectorView_Package( iface )->IVector_Package_iface, start, cap, items, actual );
}

static const IVectorView_PackageVtbl pkg_vec_view_vtbl =
{
    pkg_vec_view_QueryInterface,
    pkg_vec_view_AddRef,
    pkg_vec_view_Release,
    pkg_vec_view_GetIids,
    pkg_vec_view_GetRuntimeClassName,
    pkg_vec_view_GetTrustLevel,
    pkg_vec_view_GetAt,
    pkg_vec_view_get_Size,
    pkg_vec_view_IndexOf,
    pkg_vec_view_GetMany,
};

DEFINE_IINSPECTABLE( pkg_vec_iter, IIterable_Package, struct pkg_vec_obj, IVector_Package_iface );

static HRESULT WINAPI pkg_vec_iter_First( IIterable_Package *iface, IIterator_Package **out )
{
    struct pkg_vec_obj *vec = impl_from_IIterable_Package( iface );
    struct pkg_iter_obj *it;

    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_Package_iface.lpVtbl = &pkg_iter_vtbl;
    it->ref = 1;
    it->vec = vec;
    IVector_Package_AddRef( &vec->IVector_Package_iface );
    *out = &it->IIterator_Package_iface;
    return S_OK;
}

static const IIterable_PackageVtbl pkg_vec_iter_vtbl =
{
    pkg_vec_iter_QueryInterface,
    pkg_vec_iter_AddRef,
    pkg_vec_iter_Release,
    pkg_vec_iter_GetIids,
    pkg_vec_iter_GetRuntimeClassName,
    pkg_vec_iter_GetTrustLevel,
    pkg_vec_iter_First,
};

static struct pkg_vec_obj *create_pkg_vec( void )
{
    struct pkg_vec_obj *vec = calloc( 1, sizeof(*vec) );
    if (!vec) return NULL;
    vec->IVector_Package_iface.lpVtbl = &pkg_vec_vtbl;
    vec->IVectorView_Package_iface.lpVtbl = &pkg_vec_view_vtbl;
    vec->IIterable_Package_iface.lpVtbl = &pkg_vec_iter_vtbl;
    vec->ref = 1;
    return vec;
}

/* =========================================================================
 * Completed IAsyncOperation<boolean>
 * ========================================================================= */

static LONG pkg_query_async_id = 100;

struct bool_async_op
{
    IAsyncOperation_boolean IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    boolean value;
    IAsyncOperationCompletedHandler_boolean *handler;
};

static inline struct bool_async_op *impl_from_bool_op( IAsyncOperation_boolean *iface )
{
    return CONTAINING_RECORD( iface, struct bool_async_op, IAsyncOp_iface );
}

static inline struct bool_async_op *impl_from_bool_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct bool_async_op, IAsyncInfo_iface );
}

static HRESULT WINAPI bool_op_QueryInterface( IAsyncOperation_boolean *iface, REFIID iid, void **out )
{
    struct bool_async_op *impl = impl_from_bool_op( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_boolean ))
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

static ULONG WINAPI bool_op_AddRef( IAsyncOperation_boolean *iface )
{
    return InterlockedIncrement( &impl_from_bool_op( iface )->ref );
}

static ULONG WINAPI bool_op_Release( IAsyncOperation_boolean *iface )
{
    struct bool_async_op *impl = impl_from_bool_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI bool_op_GetIids( IAsyncOperation_boolean *iface, ULONG *c, IID **iids )
{
    *c = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI bool_op_GetRuntimeClassName( IAsyncOperation_boolean *iface, HSTRING *n )
{
    return create_hstr( L"Windows.Foundation.IAsyncOperation`1<Boolean>", n );
}

static HRESULT WINAPI bool_op_GetTrustLevel( IAsyncOperation_boolean *iface, TrustLevel *l )
{
    *l = BaseTrust; return S_OK;
}

static HRESULT WINAPI bool_op_put_Completed( IAsyncOperation_boolean *iface,
                                             IAsyncOperationCompletedHandler_boolean *handler )
{
    struct bool_async_op *impl = impl_from_bool_op( iface );
    if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release( impl->handler );
    impl->handler = handler;
    if (handler)
    {
        IAsyncOperationCompletedHandler_boolean_AddRef( handler );
        IAsyncOperationCompletedHandler_boolean_Invoke( handler, iface, Completed );
    }
    return S_OK;
}

static HRESULT WINAPI bool_op_get_Completed( IAsyncOperation_boolean *iface,
                                             IAsyncOperationCompletedHandler_boolean **handler )
{
    struct bool_async_op *impl = impl_from_bool_op( iface );
    if (!handler) return E_POINTER;
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_boolean_AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI bool_op_GetResults( IAsyncOperation_boolean *iface, boolean *res )
{
    if (!res) return E_POINTER;
    *res = impl_from_bool_op( iface )->value;
    return S_OK;
}

static const IAsyncOperation_booleanVtbl bool_op_vtbl =
{
    bool_op_QueryInterface, bool_op_AddRef, bool_op_Release,
    bool_op_GetIids, bool_op_GetRuntimeClassName, bool_op_GetTrustLevel,
    bool_op_put_Completed, bool_op_get_Completed, bool_op_GetResults,
};

static HRESULT WINAPI bool_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **out )
{
    return bool_op_QueryInterface( &impl_from_bool_info( i )->IAsyncOp_iface, iid, out );
}
static ULONG WINAPI bool_info_AddRef( IAsyncInfo *i )
{
    return bool_op_AddRef( &impl_from_bool_info( i )->IAsyncOp_iface );
}
static ULONG WINAPI bool_info_Release( IAsyncInfo *i )
{
    return bool_op_Release( &impl_from_bool_info( i )->IAsyncOp_iface );
}
static HRESULT WINAPI bool_info_GetIids( IAsyncInfo *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI bool_info_GetRCN( IAsyncInfo *i, HSTRING *n )
{
    return bool_op_GetRuntimeClassName( &impl_from_bool_info( i )->IAsyncOp_iface, n );
}
static HRESULT WINAPI bool_info_GetTL( IAsyncInfo *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI bool_info_get_Id( IAsyncInfo *i, UINT32 *id )
{
    if (!id) return E_POINTER;
    *id = impl_from_bool_info( i )->id;
    return S_OK;
}
static HRESULT WINAPI bool_info_get_Status( IAsyncInfo *i, AsyncStatus *s )
{
    if (!s) return E_POINTER;
    *s = Completed;
    return S_OK;
}
static HRESULT WINAPI bool_info_get_ErrorCode( IAsyncInfo *i, HRESULT *hr )
{
    if (!hr) return E_POINTER;
    *hr = S_OK;
    return S_OK;
}
static HRESULT WINAPI bool_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI bool_info_Close( IAsyncInfo *i ) { return S_OK; }

static const IAsyncInfoVtbl bool_info_vtbl =
{
    bool_info_QueryInterface, bool_info_AddRef, bool_info_Release,
    bool_info_GetIids, bool_info_GetRCN, bool_info_GetTL,
    bool_info_get_Id, bool_info_get_Status, bool_info_get_ErrorCode,
    bool_info_Cancel, bool_info_Close,
};

static HRESULT create_completed_bool_async( boolean value, IAsyncOperation_boolean **out )
{
    struct bool_async_op *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOp_iface.lpVtbl = &bool_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &bool_info_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement( &pkg_query_async_id );
    impl->value = value;
    *out = &impl->IAsyncOp_iface;
    return S_OK;
}

/* =========================================================================
 * Windows.ApplicationModel.AppDisplayInfo & Core.AppListEntry
 * ========================================================================= */

struct app_entry_info
{
    WCHAR app_id[128];
    WCHAR aumid[320];
    WCHAR display_name[256];
    WCHAR description[512];
    WCHAR executable[MAX_PATH];
    WCHAR install_path[MAX_PATH * 2];
    WCHAR logo_rel[MAX_PATH];
};

struct app_display_info_obj
{
    IAppDisplayInfo IAppDisplayInfo_iface;
    LONG ref;
    WCHAR display_name[256];
    WCHAR description[512];
    WCHAR install_path[MAX_PATH * 2];
    WCHAR logo_rel[MAX_PATH];
};

static inline struct app_display_info_obj *impl_from_IAppDisplayInfo( IAppDisplayInfo *iface )
{
    return CONTAINING_RECORD( iface, struct app_display_info_obj, IAppDisplayInfo_iface );
}

static HRESULT WINAPI app_disp_QueryInterface( IAppDisplayInfo *iface, REFIID iid, void **out )
{
    struct app_display_info_obj *impl = impl_from_IAppDisplayInfo( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppDisplayInfo ))
    {
        *out = &impl->IAppDisplayInfo_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI app_disp_AddRef( IAppDisplayInfo *iface )
{
    return InterlockedIncrement( &impl_from_IAppDisplayInfo( iface )->ref );
}

static ULONG WINAPI app_disp_Release( IAppDisplayInfo *iface )
{
    struct app_display_info_obj *impl = impl_from_IAppDisplayInfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI app_disp_GetIids( IAppDisplayInfo *iface, ULONG *c, IID **iids )
{
    *c = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI app_disp_GetRuntimeClassName( IAppDisplayInfo *iface, HSTRING *n )
{
    return create_hstr( RuntimeClass_Windows_ApplicationModel_AppDisplayInfo, n );
}

static HRESULT WINAPI app_disp_GetTrustLevel( IAppDisplayInfo *iface, TrustLevel *l )
{
    *l = BaseTrust; return S_OK;
}

static HRESULT WINAPI app_disp_get_DisplayName( IAppDisplayInfo *iface, HSTRING *v )
{
    return create_hstr( impl_from_IAppDisplayInfo( iface )->display_name, v );
}

static HRESULT WINAPI app_disp_get_Description( IAppDisplayInfo *iface, HSTRING *v )
{
    return create_hstr( impl_from_IAppDisplayInfo( iface )->description, v );
}

static HRESULT WINAPI app_disp_GetLogo( IAppDisplayInfo *iface, Size sz, IRandomAccessStreamReference **val )
{
    if (!val) return E_POINTER;
    *val = NULL;
    return S_OK;
}

static const IAppDisplayInfoVtbl app_disp_vtbl =
{
    app_disp_QueryInterface, app_disp_AddRef, app_disp_Release,
    app_disp_GetIids, app_disp_GetRuntimeClassName, app_disp_GetTrustLevel,
    app_disp_get_DisplayName, app_disp_get_Description, app_disp_GetLogo,
};

struct app_list_entry_obj
{
    IAppListEntry IAppListEntry_iface;
    IAppListEntry2 IAppListEntry2_iface;
    IAppListEntry3 IAppListEntry3_iface;
    LONG ref;
    struct app_entry_info info;
};

static inline struct app_list_entry_obj *impl_from_IAppListEntry( IAppListEntry *iface )
{
    return CONTAINING_RECORD( iface, struct app_list_entry_obj, IAppListEntry_iface );
}

static HRESULT WINAPI ale_QueryInterface( IAppListEntry *iface, REFIID iid, void **out )
{
    struct app_list_entry_obj *impl = impl_from_IAppListEntry( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAppListEntry ))
    {
        *out = &impl->IAppListEntry_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAppListEntry2 ))
    {
        *out = &impl->IAppListEntry2_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAppListEntry3 ))
    {
        *out = &impl->IAppListEntry3_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    TRACE( "ale %s unsupported iid %s\n", debugstr_w(impl->info.aumid), debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ale_AddRef( IAppListEntry *iface )
{
    return InterlockedIncrement( &impl_from_IAppListEntry( iface )->ref );
}

static ULONG WINAPI ale_Release( IAppListEntry *iface )
{
    struct app_list_entry_obj *impl = impl_from_IAppListEntry( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI ale_GetIids( IAppListEntry *iface, ULONG *c, IID **iids )
{
    *c = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI ale_GetRuntimeClassName( IAppListEntry *iface, HSTRING *n )
{
    return create_hstr( RuntimeClass_Windows_ApplicationModel_Core_AppListEntry, n );
}

static HRESULT WINAPI ale_GetTrustLevel( IAppListEntry *iface, TrustLevel *l )
{
    *l = BaseTrust; return S_OK;
}

static HRESULT WINAPI ale_get_DisplayInfo( IAppListEntry *iface, IAppDisplayInfo **val )
{
    struct app_list_entry_obj *impl = impl_from_IAppListEntry( iface );
    struct app_display_info_obj *disp;
    TRACE( "iface %p (%s)\n", iface, debugstr_w(impl->info.aumid) );
    if (!val) return E_POINTER;
    if (!(disp = calloc( 1, sizeof(*disp) ))) return E_OUTOFMEMORY;
    disp->IAppDisplayInfo_iface.lpVtbl = &app_disp_vtbl;
    disp->ref = 1;
    lstrcpynW( disp->display_name, impl->info.display_name, ARRAY_SIZE(disp->display_name) );
    lstrcpynW( disp->description, impl->info.description, ARRAY_SIZE(disp->description) );
    lstrcpynW( disp->install_path, impl->info.install_path, ARRAY_SIZE(disp->install_path) );
    lstrcpynW( disp->logo_rel, impl->info.logo_rel, ARRAY_SIZE(disp->logo_rel) );
    *val = &disp->IAppDisplayInfo_iface;
    return S_OK;
}

static HRESULT WINAPI ale_LaunchAsync( IAppListEntry *iface, IAsyncOperation_boolean **op )
{
    struct app_list_entry_obj *impl = impl_from_IAppListEntry( iface );
    WCHAR exe_path[MAX_PATH * 2 + MAX_PATH];
    WCHAR cmd_line[MAX_PATH * 2 + MAX_PATH + 8];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    boolean launched = FALSE;

    TRACE( "iface %p, aumid %s, exe %s\n", iface, debugstr_w(impl->info.aumid), debugstr_w(impl->info.executable) );
    if (!op) return E_POINTER;

    if (impl->info.install_path[0] && impl->info.executable[0])
    {
        swprintf( exe_path, ARRAY_SIZE(exe_path), L"%s\\%s", impl->info.install_path, impl->info.executable );
        swprintf( cmd_line, ARRAY_SIZE(cmd_line), L"\"%s\"", exe_path );
        if (CreateProcessW( exe_path, cmd_line, NULL, NULL, FALSE, 0, NULL, impl->info.install_path, &si, &pi ))
        {
            CloseHandle( pi.hThread );
            CloseHandle( pi.hProcess );
            launched = TRUE;
        }
        else
            WARN( "Failed to launch %s: err %lu\n", debugstr_w(exe_path), GetLastError() );
    }

    return create_completed_bool_async( launched, op );
}

static const IAppListEntryVtbl ale_vtbl =
{
    ale_QueryInterface, ale_AddRef, ale_Release,
    ale_GetIids, ale_GetRuntimeClassName, ale_GetTrustLevel,
    ale_get_DisplayInfo, ale_LaunchAsync,
};

DEFINE_IINSPECTABLE( ale2, IAppListEntry2, struct app_list_entry_obj, IAppListEntry_iface );

static HRESULT WINAPI ale2_get_AppUserModelId( IAppListEntry2 *iface, HSTRING *val )
{
    struct app_list_entry_obj *impl = impl_from_IAppListEntry2( iface );
    TRACE( "iface %p -> %s\n", iface, debugstr_w(impl->info.aumid) );
    return create_hstr( impl->info.aumid, val );
}

static const IAppListEntry2Vtbl ale2_vtbl =
{
    ale2_QueryInterface, ale2_AddRef, ale2_Release,
    ale2_GetIids, ale2_GetRuntimeClassName, ale2_GetTrustLevel,
    ale2_get_AppUserModelId,
};

DEFINE_IINSPECTABLE( ale3, IAppListEntry3, struct app_list_entry_obj, IAppListEntry_iface );

static HRESULT WINAPI ale3_LaunchForUserAsync( IAppListEntry3 *iface, IUser *user, IAsyncOperation_boolean **op )
{
    return ale_LaunchAsync( &impl_from_IAppListEntry3( iface )->IAppListEntry_iface, op );
}

static const IAppListEntry3Vtbl ale3_vtbl =
{
    ale3_QueryInterface, ale3_AddRef, ale3_Release,
    ale3_GetIids, ale3_GetRuntimeClassName, ale3_GetTrustLevel,
    ale3_LaunchForUserAsync,
};

static HRESULT create_app_list_entry( const struct app_entry_info *info, IAppListEntry **out )
{
    struct app_list_entry_obj *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAppListEntry_iface.lpVtbl = &ale_vtbl;
    impl->IAppListEntry2_iface.lpVtbl = &ale2_vtbl;
    impl->IAppListEntry3_iface.lpVtbl = &ale3_vtbl;
    impl->ref = 1;
    impl->info = *info;
    *out = &impl->IAppListEntry_iface;
    return S_OK;
}

/* =========================================================================
 * IVectorView<AppListEntry*> / IIterable<AppListEntry*> / IIterator<AppListEntry*>
 * ========================================================================= */

struct applist_vec_obj
{
    IVectorView_AppListEntry IVectorView_iface;
    IIterable_AppListEntry IIterable_iface;
    LONG ref;
    IAppListEntry **items;
    UINT32 count;
    UINT32 cap;
};

struct applist_iter_obj
{
    IIterator_AppListEntry IIterator_iface;
    LONG ref;
    struct applist_vec_obj *vec;
    UINT32 pos;
};

static inline struct applist_vec_obj *impl_from_IVectorView_ALE( IVectorView_AppListEntry *iface )
{
    return CONTAINING_RECORD( iface, struct applist_vec_obj, IVectorView_iface );
}

static inline struct applist_iter_obj *impl_from_IIterator_ALE( IIterator_AppListEntry *iface )
{
    return CONTAINING_RECORD( iface, struct applist_iter_obj, IIterator_iface );
}

static HRESULT WINAPI ale_iter_QueryInterface( IIterator_AppListEntry *iface, REFIID iid, void **out )
{
    struct applist_iter_obj *impl = impl_from_IIterator_ALE( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_AppListEntry ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ale_iter_AddRef( IIterator_AppListEntry *iface )
{
    return InterlockedIncrement( &impl_from_IIterator_ALE( iface )->ref );
}

static ULONG WINAPI ale_iter_Release( IIterator_AppListEntry *iface )
{
    struct applist_iter_obj *impl = impl_from_IIterator_ALE( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        IVectorView_AppListEntry_Release( &impl->vec->IVectorView_iface );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ale_iter_GetIids( IIterator_AppListEntry *iface, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI ale_iter_GetRCN( IIterator_AppListEntry *iface, HSTRING *n )
{
    return create_hstr( L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.Core.AppListEntry>", n );
}
static HRESULT WINAPI ale_iter_GetTL( IIterator_AppListEntry *iface, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI ale_iter_get_Current( IIterator_AppListEntry *iface, IAppListEntry **val )
{
    struct applist_iter_obj *impl = impl_from_IIterator_ALE( iface );
    if (!val) return E_POINTER;
    if (impl->pos >= impl->vec->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->vec->items[impl->pos];
    IAppListEntry_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ale_iter_get_HasCurrent( IIterator_AppListEntry *iface, boolean *val )
{
    struct applist_iter_obj *impl = impl_from_IIterator_ALE( iface );
    if (!val) return E_POINTER;
    *val = (impl->pos < impl->vec->count);
    return S_OK;
}

static HRESULT WINAPI ale_iter_MoveNext( IIterator_AppListEntry *iface, boolean *val )
{
    struct applist_iter_obj *impl = impl_from_IIterator_ALE( iface );
    if (!val) return E_POINTER;
    if (impl->pos < impl->vec->count) impl->pos++;
    *val = (impl->pos < impl->vec->count);
    return S_OK;
}

static HRESULT WINAPI ale_iter_GetMany( IIterator_AppListEntry *iface, UINT32 cap, IAppListEntry **items, UINT32 *actual )
{
    struct applist_iter_obj *impl = impl_from_IIterator_ALE( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->pos < impl->vec->count)
    {
        items[n] = impl->vec->items[impl->pos++];
        IAppListEntry_AddRef( items[n] );
        n++;
    }
    *actual = n;
    TRACE( "iface %p cap %u -> actual %u\n", iface, cap, n );
    return S_OK;
}

static const IIterator_AppListEntryVtbl ale_iter_vtbl =
{
    ale_iter_QueryInterface, ale_iter_AddRef, ale_iter_Release,
    ale_iter_GetIids, ale_iter_GetRCN, ale_iter_GetTL,
    ale_iter_get_Current, ale_iter_get_HasCurrent, ale_iter_MoveNext, ale_iter_GetMany,
};

static HRESULT WINAPI ale_vec_QueryInterface( IVectorView_AppListEntry *iface, REFIID iid, void **out )
{
    struct applist_vec_obj *impl = impl_from_IVectorView_ALE( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IVectorView_AppListEntry ))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IIterable_AppListEntry ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    TRACE( "ale_vec unsupported iid %s\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ale_vec_AddRef( IVectorView_AppListEntry *iface )
{
    return InterlockedIncrement( &impl_from_IVectorView_ALE( iface )->ref );
}

static ULONG WINAPI ale_vec_Release( IVectorView_AppListEntry *iface )
{
    struct applist_vec_obj *impl = impl_from_IVectorView_ALE( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IAppListEntry_Release( impl->items[i] );
        free( impl->items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ale_vec_GetIids( IVectorView_AppListEntry *iface, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI ale_vec_GetRCN( IVectorView_AppListEntry *iface, HSTRING *n )
{
    return create_hstr( L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.Core.AppListEntry>", n );
}
static HRESULT WINAPI ale_vec_GetTL( IVectorView_AppListEntry *iface, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI ale_vec_GetAt( IVectorView_AppListEntry *iface, UINT32 idx, IAppListEntry **val )
{
    struct applist_vec_obj *impl = impl_from_IVectorView_ALE( iface );
    TRACE( "iface %p, idx %u (count %u)\n", iface, idx, impl->count );
    if (!val) return E_POINTER;
    if (idx >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[idx];
    IAppListEntry_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ale_vec_get_Size( IVectorView_AppListEntry *iface, UINT32 *size )
{
    struct applist_vec_obj *impl = impl_from_IVectorView_ALE( iface );
    TRACE( "iface %p -> %u\n", iface, impl->count );
    if (!size) return E_POINTER;
    *size = impl->count;
    return S_OK;
}

static HRESULT WINAPI ale_vec_IndexOf( IVectorView_AppListEntry *iface, IAppListEntry *val, UINT32 *idx, boolean *found )
{
    struct applist_vec_obj *impl = impl_from_IVectorView_ALE( iface );
    UINT32 i;
    if (!idx || !found) return E_POINTER;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == val) { *idx = i; *found = TRUE; return S_OK; }
    }
    *idx = 0;
    *found = FALSE;
    return S_OK;
}

static HRESULT WINAPI ale_vec_GetMany( IVectorView_AppListEntry *iface, UINT32 start, UINT32 cap, IAppListEntry **items, UINT32 *actual )
{
    struct applist_vec_obj *impl = impl_from_IVectorView_ALE( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && start + n < impl->count)
    {
        items[n] = impl->items[start + n];
        IAppListEntry_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IVectorView_AppListEntryVtbl ale_vec_vtbl =
{
    ale_vec_QueryInterface, ale_vec_AddRef, ale_vec_Release,
    ale_vec_GetIids, ale_vec_GetRCN, ale_vec_GetTL,
    ale_vec_GetAt, ale_vec_get_Size, ale_vec_IndexOf, ale_vec_GetMany,
};

DEFINE_IINSPECTABLE_( ale_iterable, IIterable_AppListEntry, struct applist_vec_obj,
                      impl_from_IIterable_ALE, IIterable_iface, &impl->IVectorView_iface );

static HRESULT WINAPI ale_iterable_First( IIterable_AppListEntry *iface, IIterator_AppListEntry **out )
{
    struct applist_vec_obj *vec = impl_from_IIterable_ALE( iface );
    struct applist_iter_obj *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &ale_iter_vtbl;
    it->ref = 1;
    it->vec = vec;
    IVectorView_AppListEntry_AddRef( &vec->IVectorView_iface );
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_AppListEntryVtbl ale_iterable_vtbl =
{
    ale_iterable_QueryInterface, ale_iterable_AddRef, ale_iterable_Release,
    ale_iterable_GetIids, ale_iterable_GetRuntimeClassName, ale_iterable_GetTrustLevel,
    ale_iterable_First,
};

static HRESULT applist_vec_append( struct applist_vec_obj *vec, IAppListEntry *entry )
{
    if (vec->count == vec->cap)
    {
        UINT32 ncap = vec->cap ? vec->cap * 2 : 4;
        IAppListEntry **na = realloc( vec->items, ncap * sizeof(*na) );
        if (!na) return E_OUTOFMEMORY;
        vec->items = na;
        vec->cap = ncap;
    }
    vec->items[vec->count++] = entry;
    IAppListEntry_AddRef( entry );
    return S_OK;
}

/* =========================================================================
 * Completed IAsyncOperation<IVectorView<AppListEntry*>*>
 * ========================================================================= */

struct applist_async_op
{
    IAsyncOperation_IVectorView_AppListEntry IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    UINT32 id;
    IVectorView_AppListEntry *result;
    IAsyncOperationCompletedHandler_IVectorView_AppListEntry *handler;
};

static inline struct applist_async_op *impl_from_applist_op( IAsyncOperation_IVectorView_AppListEntry *iface )
{
    return CONTAINING_RECORD( iface, struct applist_async_op, IAsyncOp_iface );
}

static inline struct applist_async_op *impl_from_applist_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct applist_async_op, IAsyncInfo_iface );
}

static HRESULT WINAPI applist_op_QueryInterface( IAsyncOperation_IVectorView_AppListEntry *iface, REFIID iid, void **out )
{
    struct applist_async_op *impl = impl_from_applist_op( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IAsyncOperation_IVectorView_AppListEntry ))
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
    TRACE( "applist_op unsupported iid %s\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI applist_op_AddRef( IAsyncOperation_IVectorView_AppListEntry *iface )
{
    return InterlockedIncrement( &impl_from_applist_op( iface )->ref );
}

static ULONG WINAPI applist_op_Release( IAsyncOperation_IVectorView_AppListEntry *iface )
{
    struct applist_async_op *impl = impl_from_applist_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IVectorView_AppListEntry_Release( impl->result );
        if (impl->handler) IAsyncOperationCompletedHandler_IVectorView_AppListEntry_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI applist_op_GetIids( IAsyncOperation_IVectorView_AppListEntry *iface, ULONG *c, IID **iids )
{
    *c = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI applist_op_GetRCN( IAsyncOperation_IVectorView_AppListEntry *iface, HSTRING *n )
{
    return create_hstr( L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.Core.AppListEntry>>", n );
}

static HRESULT WINAPI applist_op_GetTL( IAsyncOperation_IVectorView_AppListEntry *iface, TrustLevel *l )
{
    *l = BaseTrust; return S_OK;
}

static HRESULT WINAPI applist_op_put_Completed( IAsyncOperation_IVectorView_AppListEntry *iface,
                                                IAsyncOperationCompletedHandler_IVectorView_AppListEntry *handler )
{
    struct applist_async_op *impl = impl_from_applist_op( iface );
    if (impl->handler) IAsyncOperationCompletedHandler_IVectorView_AppListEntry_Release( impl->handler );
    impl->handler = handler;
    if (handler)
    {
        IAsyncOperationCompletedHandler_IVectorView_AppListEntry_AddRef( handler );
        IAsyncOperationCompletedHandler_IVectorView_AppListEntry_Invoke( handler, iface, Completed );
    }
    return S_OK;
}

static HRESULT WINAPI applist_op_get_Completed( IAsyncOperation_IVectorView_AppListEntry *iface,
                                                IAsyncOperationCompletedHandler_IVectorView_AppListEntry **handler )
{
    struct applist_async_op *impl = impl_from_applist_op( iface );
    if (!handler) return E_POINTER;
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_IVectorView_AppListEntry_AddRef( *handler );
    return S_OK;
}

static HRESULT WINAPI applist_op_GetResults( IAsyncOperation_IVectorView_AppListEntry *iface,
                                             IVectorView_AppListEntry **res )
{
    struct applist_async_op *impl = impl_from_applist_op( iface );
    if (!res) return E_POINTER;
    *res = impl->result;
    if (*res) IVectorView_AppListEntry_AddRef( *res );
    return S_OK;
}

static const IAsyncOperation_IVectorView_AppListEntryVtbl applist_op_vtbl =
{
    applist_op_QueryInterface, applist_op_AddRef, applist_op_Release,
    applist_op_GetIids, applist_op_GetRCN, applist_op_GetTL,
    applist_op_put_Completed, applist_op_get_Completed, applist_op_GetResults,
};

static HRESULT WINAPI applist_info_QueryInterface( IAsyncInfo *i, REFIID iid, void **out )
{
    return applist_op_QueryInterface( &impl_from_applist_info( i )->IAsyncOp_iface, iid, out );
}
static ULONG WINAPI applist_info_AddRef( IAsyncInfo *i )
{
    return applist_op_AddRef( &impl_from_applist_info( i )->IAsyncOp_iface );
}
static ULONG WINAPI applist_info_Release( IAsyncInfo *i )
{
    return applist_op_Release( &impl_from_applist_info( i )->IAsyncOp_iface );
}
static HRESULT WINAPI applist_info_GetIids( IAsyncInfo *i, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI applist_info_GetRCN( IAsyncInfo *i, HSTRING *n )
{
    return applist_op_GetRCN( &impl_from_applist_info( i )->IAsyncOp_iface, n );
}
static HRESULT WINAPI applist_info_GetTL( IAsyncInfo *i, TrustLevel *l ) { *l = BaseTrust; return S_OK; }
static HRESULT WINAPI applist_info_get_Id( IAsyncInfo *i, UINT32 *id )
{
    if (!id) return E_POINTER;
    *id = impl_from_applist_info( i )->id;
    return S_OK;
}
static HRESULT WINAPI applist_info_get_Status( IAsyncInfo *i, AsyncStatus *s )
{
    if (!s) return E_POINTER;
    *s = Completed;
    return S_OK;
}
static HRESULT WINAPI applist_info_get_ErrorCode( IAsyncInfo *i, HRESULT *hr )
{
    if (!hr) return E_POINTER;
    *hr = S_OK;
    return S_OK;
}
static HRESULT WINAPI applist_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI applist_info_Close( IAsyncInfo *i ) { return S_OK; }

static const IAsyncInfoVtbl applist_info_vtbl =
{
    applist_info_QueryInterface, applist_info_AddRef, applist_info_Release,
    applist_info_GetIids, applist_info_GetRCN, applist_info_GetTL,
    applist_info_get_Id, applist_info_get_Status, applist_info_get_ErrorCode,
    applist_info_Cancel, applist_info_Close,
};

static BOOL extract_xml_attr( const char *tag_start, const char *tag_end, const char *attr_name,
                              WCHAR *out, size_t out_cap )
{
    size_t nlen = strlen( attr_name );
    const char *p = tag_start;

    if (!out || !out_cap) return FALSE;
    out[0] = 0;

    while (p && p < tag_end)
    {
        const char *hit = strstr( p, attr_name );
        if (!hit || hit >= tag_end) return FALSE;
        /* Verify preceding char is whitespace so e.g. "ShortDisplayName" doesn't match "DisplayName" */
        if (hit > tag_start && hit[-1] != ' ' && hit[-1] != '\t' && hit[-1] != '\r' && hit[-1] != '\n')
        {
            p = hit + 1;
            continue;
        }
        p = hit + nlen;
        while (p < tag_end && (*p == ' ' || *p == '\t')) p++;
        if (p >= tag_end || *p != '=') { p = hit + 1; continue; }
        p++;
        while (p < tag_end && (*p == ' ' || *p == '\t')) p++;
        if (p < tag_end && (*p == '"' || *p == '\''))
        {
            char quote = *p++;
            const char *ve = strchr( p, quote );
            if (ve && ve <= tag_end)
            {
                int wlen = MultiByteToWideChar( CP_UTF8, 0, p, (int)(ve - p), out, (int)out_cap - 1 );
                out[wlen > 0 ? wlen : 0] = 0;
                return TRUE;
            }
        }
        return FALSE;
    }
    return FALSE;
}

static HRESULT collect_app_list_entries( const struct pkg_metadata *meta, IVectorView_AppListEntry **out )
{
    struct applist_vec_obj *vec;
    WCHAR mpath[MAX_PATH * 2 + 32];
    HANDLE hf = INVALID_HANDLE_VALUE;
    BOOL parsed_manifest = FALSE;

    if (!out) return E_POINTER;
    *out = NULL;

    if (!(vec = calloc( 1, sizeof(*vec) ))) return E_OUTOFMEMORY;
    vec->IVectorView_iface.lpVtbl = &ale_vec_vtbl;
    vec->IIterable_iface.lpVtbl = &ale_iterable_vtbl;
    vec->ref = 1;

    if (meta->is_framework || meta->is_resource)
    {
        *out = &vec->IVectorView_iface;
        return S_OK;
    }

    if (meta->install_path[0])
    {
        swprintf( mpath, ARRAY_SIZE(mpath), L"%s\\AppxManifest.xml", meta->install_path );
        hf = CreateFileW( mpath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    }

    if (hf != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER li;
        DWORD rd = 0;
        char *buf = NULL;
        if (GetFileSizeEx( hf, &li ) && li.QuadPart > 0 && li.QuadPart <= 2 * 1024 * 1024 &&
            (buf = malloc( (size_t)li.QuadPart + 1 )) != NULL)
        {
            if (ReadFile( hf, buf, (DWORD)li.QuadPart, &rd, NULL ))
            {
                const char *apps_start, *apps_end, *p;
                buf[rd] = 0;
                parsed_manifest = TRUE;
                apps_start = strstr( buf, "<Applications" );
                apps_end = apps_start ? strstr( apps_start, "</Applications>" ) : NULL;
                p = apps_start;
                while (p && apps_end && p < apps_end)
                {
                    const char *app_tag = strstr( p, "<Application" );
                    const char *app_gt, *app_close;
                    struct app_entry_info entry;
                    WCHAR ale_attr[64];
                    const char *ve_tag;

                    if (!app_tag || app_tag >= apps_end) break;
                    /* Skip "<Applications" itself */
                    if (app_tag[12] != ' ' && app_tag[12] != '\t' && app_tag[12] != '\r' &&
                        app_tag[12] != '\n' && app_tag[12] != '>')
                    {
                        p = app_tag + 12;
                        continue;
                    }
                    app_gt = strchr( app_tag, '>' );
                    if (!app_gt || app_gt >= apps_end) break;
                    app_close = strstr( app_gt, "</Application>" );
                    if (!app_close || app_close > apps_end) app_close = apps_end;

                    memset( &entry, 0, sizeof(entry) );
                    lstrcpynW( entry.install_path, meta->install_path, ARRAY_SIZE(entry.install_path) );
                    extract_xml_attr( app_tag, app_gt, "Id", entry.app_id, ARRAY_SIZE(entry.app_id) );
                    extract_xml_attr( app_tag, app_gt, "Executable", entry.executable, ARRAY_SIZE(entry.executable) );
                    if (!entry.app_id[0]) lstrcpynW( entry.app_id, L"App", ARRAY_SIZE(entry.app_id) );

                    /* Find <VisualElements or <prefix:VisualElements inside <Application> */
                    ve_tag = strstr( app_gt, "VisualElements" );
                    while (ve_tag && ve_tag < app_close)
                    {
                        const char *lt = ve_tag;
                        while (lt > app_gt && *lt != '<' && *lt != '>' && *lt != ' ' && *lt != '\n') lt--;
                        if (*lt == '<' && lt[1] != '/')
                        {
                            const char *ve_gt = strchr( ve_tag, '>' );
                            if (ve_gt && ve_gt <= app_close)
                            {
                                ale_attr[0] = 0;
                                extract_xml_attr( lt, ve_gt, "AppListEntry", ale_attr, ARRAY_SIZE(ale_attr) );
                                if (!wcsicmp( ale_attr, L"none" ))
                                {
                                    entry.app_id[0] = 0; /* Mark hidden */
                                    break;
                                }
                                extract_xml_attr( lt, ve_gt, "DisplayName", entry.display_name, ARRAY_SIZE(entry.display_name) );
                                extract_xml_attr( lt, ve_gt, "Description", entry.description, ARRAY_SIZE(entry.description) );
                                if (!extract_xml_attr( lt, ve_gt, "Square44x44Logo", entry.logo_rel, ARRAY_SIZE(entry.logo_rel) ))
                                    extract_xml_attr( lt, ve_gt, "Square150x150Logo", entry.logo_rel, ARRAY_SIZE(entry.logo_rel) );
                            }
                            break;
                        }
                        ve_tag = strstr( ve_tag + 14, "VisualElements" );
                    }

                    if (entry.app_id[0])
                    {
                        IAppListEntry *ale_obj = NULL;
                        if (!entry.display_name[0] || !wcsnicmp( entry.display_name, L"ms-resource:", 12 ))
                            lstrcpynW( entry.display_name,
                                       meta->display_name[0] ? meta->display_name : meta->name,
                                       ARRAY_SIZE(entry.display_name) );
                        if (!entry.description[0] || !wcsnicmp( entry.description, L"ms-resource:", 12 ))
                            lstrcpynW( entry.description, meta->description, ARRAY_SIZE(entry.description) );
                        if (!entry.executable[0])
                            lstrcpynW( entry.executable, meta->executable, ARRAY_SIZE(entry.executable) );
                        swprintf( entry.aumid, ARRAY_SIZE(entry.aumid), L"%s!%s", meta->family_name, entry.app_id );
                        if (SUCCEEDED( create_app_list_entry( &entry, &ale_obj ) ))
                        {
                            applist_vec_append( vec, ale_obj );
                            IAppListEntry_Release( ale_obj );
                        }
                    }

                    p = app_close + 1;
                }
            }
            free( buf );
        }
        CloseHandle( hf );
    }

    /* Fallback for registry-only packages without an AppxManifest.xml on disk */
    if (!parsed_manifest && !meta->is_bundle)
    {
        struct app_entry_info entry;
        IAppListEntry *ale_obj = NULL;
        memset( &entry, 0, sizeof(entry) );
        lstrcpynW( entry.app_id, meta->app_id[0] ? meta->app_id : L"App", ARRAY_SIZE(entry.app_id) );
        lstrcpynW( entry.display_name, meta->display_name[0] ? meta->display_name : meta->name,
                   ARRAY_SIZE(entry.display_name) );
        lstrcpynW( entry.description, meta->description, ARRAY_SIZE(entry.description) );
        lstrcpynW( entry.executable, meta->executable, ARRAY_SIZE(entry.executable) );
        lstrcpynW( entry.install_path, meta->install_path, ARRAY_SIZE(entry.install_path) );
        swprintf( entry.aumid, ARRAY_SIZE(entry.aumid), L"%s!%s", meta->family_name, entry.app_id );
        if (SUCCEEDED( create_app_list_entry( &entry, &ale_obj ) ))
        {
            applist_vec_append( vec, ale_obj );
            IAppListEntry_Release( ale_obj );
        }
    }

    TRACE( "pkg %s -> %u app list entries\n", debugstr_w(meta->full_name), vec->count );
    *out = &vec->IVectorView_iface;
    return S_OK;
}

/* =========================================================================
 * Windows.ApplicationModel.Package
 * ========================================================================= */

struct pkg_obj
{
    IPackage IPackage_iface;
    IPackage2 IPackage2_iface;
    IPackage3 IPackage3_iface;
    IPackage4 IPackage4_iface;
    IPackage7 IPackage7_iface;
    IPackage8 IPackage8_iface;
    IPackage9 IPackage9_iface;
    LONG ref;
    struct pkg_metadata meta;
};

static inline struct pkg_obj *impl_from_IPackage( IPackage *iface )
{
    return CONTAINING_RECORD( iface, struct pkg_obj, IPackage_iface );
}

static HRESULT WINAPI pkg_QueryInterface( IPackage *iface, REFIID iid, void **out )
{
    struct pkg_obj *impl = impl_from_IPackage( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IPackage ))
    {
        *out = &impl->IPackage_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IPackage2 )) { *out = &impl->IPackage2_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IPackage3 )) { *out = &impl->IPackage3_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IPackage4 )) { *out = &impl->IPackage4_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IPackage7 )) { *out = &impl->IPackage7_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IPackage8 )) { *out = &impl->IPackage8_iface; IInspectable_AddRef( *out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IPackage9 )) { *out = &impl->IPackage9_iface; IInspectable_AddRef( *out ); return S_OK; }
    TRACE( "pkg %s unsupported iid %s\n", debugstr_w(impl->meta.full_name), debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_AddRef( IPackage *iface )
{
    return InterlockedIncrement( &impl_from_IPackage( iface )->ref );
}

static ULONG WINAPI pkg_Release( IPackage *iface )
{
    struct pkg_obj *impl = impl_from_IPackage( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI pkg_GetIids( IPackage *iface, ULONG *count, IID **iids )
{
    *count = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI pkg_GetRuntimeClassName( IPackage *iface, HSTRING *name )
{
    return create_hstr( RuntimeClass_Windows_ApplicationModel_Package, name );
}

static HRESULT WINAPI pkg_GetTrustLevel( IPackage *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI pkg_get_Id( IPackage *iface, IPackageId **val )
{
    struct pkg_obj *impl = impl_from_IPackage( iface );
    struct pkg_id_obj *id;

    if (!val) return E_POINTER;
    if (!(id = calloc( 1, sizeof(*id) ))) return E_OUTOFMEMORY;
    id->IPackageId_iface.lpVtbl = &pkg_id_vtbl;
    id->IPackageIdWithMetadata_iface.lpVtbl = &pkg_id_meta_vtbl;
    id->ref = 1;
    id->meta = impl->meta;
    *val = &id->IPackageId_iface;
    return S_OK;
}

static HRESULT WINAPI pkg_get_InstalledLocation( IPackage *iface, IStorageFolder **val )
{
    struct pkg_obj *impl = impl_from_IPackage( iface );
    if (!val) return E_POINTER;
    return create_storage_folder_for_path( impl->meta.install_path, val );
}

static HRESULT WINAPI pkg_get_IsFramework( IPackage *iface, boolean *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IPackage( iface )->meta.is_framework;
    return S_OK;
}

static HRESULT WINAPI pkg_get_Dependencies( IPackage *iface, IVectorView_Package **val )
{
    struct pkg_vec_obj *vec;
    if (!val) return E_POINTER;
    if (!(vec = create_pkg_vec())) return E_OUTOFMEMORY;
    *val = &vec->IVectorView_Package_iface;
    return S_OK;
}

static const IPackageVtbl pkg_vtbl =
{
    pkg_QueryInterface,
    pkg_AddRef,
    pkg_Release,
    pkg_GetIids,
    pkg_GetRuntimeClassName,
    pkg_GetTrustLevel,
    pkg_get_Id,
    pkg_get_InstalledLocation,
    pkg_get_IsFramework,
    pkg_get_Dependencies,
};

DEFINE_IINSPECTABLE( pkg2, IPackage2, struct pkg_obj, IPackage_iface );

static HRESULT WINAPI pkg2_get_DisplayName( IPackage2 *iface, HSTRING *v )
{
    struct pkg_obj *impl = impl_from_IPackage2( iface );
    return create_hstr( impl->meta.display_name[0] ? impl->meta.display_name : impl->meta.name, v );
}

static HRESULT WINAPI pkg2_get_PublisherDisplayName( IPackage2 *iface, HSTRING *v )
{
    struct pkg_obj *impl = impl_from_IPackage2( iface );
    return create_hstr( impl->meta.publisher_display_name[0] ? impl->meta.publisher_display_name : impl->meta.publisher, v );
}

static HRESULT WINAPI pkg2_get_Description( IPackage2 *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackage2( iface )->meta.description, v );
}

static HRESULT WINAPI pkg2_get_Logo( IPackage2 *iface, IUriRuntimeClass **v )
{
    if (!v) return E_POINTER;
    *v = NULL;
    return S_OK;
}

static HRESULT WINAPI pkg2_get_IsResourcePackage( IPackage2 *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackage2( iface )->meta.is_resource;
    return S_OK;
}

static HRESULT WINAPI pkg2_get_IsBundle( IPackage2 *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackage2( iface )->meta.is_bundle;
    return S_OK;
}

static HRESULT WINAPI pkg2_get_IsDevelopmentMode( IPackage2 *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackage2( iface )->meta.is_dev_mode;
    return S_OK;
}

static const IPackage2Vtbl pkg2_vtbl =
{
    pkg2_QueryInterface,
    pkg2_AddRef,
    pkg2_Release,
    pkg2_GetIids,
    pkg2_GetRuntimeClassName,
    pkg2_GetTrustLevel,
    pkg2_get_DisplayName,
    pkg2_get_PublisherDisplayName,
    pkg2_get_Description,
    pkg2_get_Logo,
    pkg2_get_IsResourcePackage,
    pkg2_get_IsBundle,
    pkg2_get_IsDevelopmentMode,
};

DEFINE_IINSPECTABLE( pkg3, IPackage3, struct pkg_obj, IPackage_iface );

static HRESULT WINAPI pkg3_get_Status( IPackage3 *iface, IPackageStatus **v )
{
    struct pkg_status_obj *st;
    if (!v) return E_POINTER;
    if (!(st = calloc( 1, sizeof(*st) ))) return E_OUTOFMEMORY;
    st->IPackageStatus_iface.lpVtbl = &pkg_status_vtbl;
    st->IPackageStatus2_iface.lpVtbl = &pkg_status2_vtbl;
    st->ref = 1;
    *v = &st->IPackageStatus_iface;
    return S_OK;
}

static HRESULT WINAPI pkg3_get_InstalledDate( IPackage3 *iface, DateTime *v )
{
    struct pkg_obj *impl = impl_from_IPackage3( iface );
    WIN32_FILE_ATTRIBUTE_DATA fad;
    FILETIME ft;
    if (!v) return E_POINTER;
    if (impl->meta.install_path[0] &&
        GetFileAttributesExW( impl->meta.install_path, GetFileExInfoStandard, &fad ))
    {
        v->UniversalTime = ((INT64)fad.ftCreationTime.dwHighDateTime << 32) | fad.ftCreationTime.dwLowDateTime;
        return S_OK;
    }
    GetSystemTimeAsFileTime( &ft );
    v->UniversalTime = ((INT64)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return S_OK;
}

static HRESULT WINAPI pkg3_GetAppListEntriesAsync( IPackage3 *iface, IAsyncOperation_IVectorView_AppListEntry **op )
{
    struct pkg_obj *impl = impl_from_IPackage3( iface );
    struct applist_async_op *aop;
    IVectorView_AppListEntry *view = NULL;
    HRESULT hr;

    TRACE( "iface %p, pkg %s, op %p\n", iface, debugstr_w(impl->meta.full_name), op );
    if (!op) return E_POINTER;
    *op = NULL;

    if (FAILED( hr = collect_app_list_entries( &impl->meta, &view ) ))
        return hr;

    if (!(aop = calloc( 1, sizeof(*aop) )))
    {
        IVectorView_AppListEntry_Release( view );
        return E_OUTOFMEMORY;
    }
    aop->IAsyncOp_iface.lpVtbl = &applist_op_vtbl;
    aop->IAsyncInfo_iface.lpVtbl = &applist_info_vtbl;
    aop->ref = 1;
    aop->id = (UINT32)InterlockedIncrement( &pkg_query_async_id );
    aop->result = view;
    *op = &aop->IAsyncOp_iface;
    return S_OK;
}

static const IPackage3Vtbl pkg3_vtbl =
{
    pkg3_QueryInterface,
    pkg3_AddRef,
    pkg3_Release,
    pkg3_GetIids,
    pkg3_GetRuntimeClassName,
    pkg3_GetTrustLevel,
    pkg3_get_Status,
    pkg3_get_InstalledDate,
    pkg3_GetAppListEntriesAsync,
};

DEFINE_IINSPECTABLE( pkg4, IPackage4, struct pkg_obj, IPackage_iface );

static HRESULT WINAPI pkg4_get_SignatureKind( IPackage4 *iface, PackageSignatureKind *v )
{
    if (!v) return E_POINTER;
    *v = PackageSignatureKind_Store;
    return S_OK;
}

static HRESULT WINAPI pkg4_get_IsOptional( IPackage4 *iface, boolean *v )
{
    if (!v) return E_POINTER;
    *v = impl_from_IPackage4( iface )->meta.is_optional;
    return S_OK;
}

static HRESULT WINAPI pkg4_VerifyContentIntegrityAsync( IPackage4 *iface, IAsyncOperation_boolean **op )
{
    TRACE( "iface %p, op %p\n", iface, op );
    return create_completed_bool_async( TRUE, op );
}

static const IPackage4Vtbl pkg4_vtbl =
{
    pkg4_QueryInterface,
    pkg4_AddRef,
    pkg4_Release,
    pkg4_GetIids,
    pkg4_GetRuntimeClassName,
    pkg4_GetTrustLevel,
    pkg4_get_SignatureKind,
    pkg4_get_IsOptional,
    pkg4_VerifyContentIntegrityAsync,
};

DEFINE_IINSPECTABLE( pkg7, IPackage7, struct pkg_obj, IPackage_iface );

static HRESULT WINAPI pkg7_get_Location( IPackage7 *iface, IStorageFolder **v )
{
    return pkg_get_InstalledLocation( &impl_from_IPackage7( iface )->IPackage_iface, v );
}

static const IPackage7Vtbl pkg7_vtbl =
{
    pkg7_QueryInterface,
    pkg7_AddRef,
    pkg7_Release,
    pkg7_GetIids,
    pkg7_GetRuntimeClassName,
    pkg7_GetTrustLevel,
    pkg7_get_Location,
    pkg7_get_Location,
};

DEFINE_IINSPECTABLE( pkg8, IPackage8, struct pkg_obj, IPackage_iface );

static HRESULT WINAPI pkg8_NullFolder( IPackage8 *iface, IStorageFolder **v )
{
    if (!v) return E_POINTER; *v = NULL; return S_OK;
}

static HRESULT WINAPI pkg8_get_InstalledPath( IPackage8 *iface, HSTRING *v )
{
    return create_hstr( impl_from_IPackage8( iface )->meta.install_path, v );
}

static HRESULT WINAPI pkg8_EmptyPath( IPackage8 *iface, HSTRING *v )
{
    return create_hstr( L"", v );
}

static HRESULT WINAPI pkg8_GetLogoAsRandomAccessStreamReference( IPackage8 *iface, Size sz,
                                                                 IRandomAccessStreamReference **res )
{
    if (!res) return E_POINTER; *res = NULL; return E_NOTIMPL;
}

static HRESULT WINAPI pkg8_GetAppListEntries( IPackage8 *iface, IVectorView_AppListEntry **res )
{
    struct pkg_obj *impl = impl_from_IPackage8( iface );
    TRACE( "iface %p, pkg %s, res %p\n", iface, debugstr_w(impl->meta.full_name), res );
    return collect_app_list_entries( &impl->meta, res );
}

static HRESULT WINAPI pkg8_get_IsStub( IPackage8 *iface, boolean *v )
{
    if (!v) return E_POINTER; *v = FALSE; return S_OK;
}

static const IPackage8Vtbl pkg8_vtbl =
{
    pkg8_QueryInterface,
    pkg8_AddRef,
    pkg8_Release,
    pkg8_GetIids,
    pkg8_GetRuntimeClassName,
    pkg8_GetTrustLevel,
    pkg8_NullFolder,
    pkg8_NullFolder,
    pkg8_NullFolder,
    pkg8_get_InstalledPath,
    pkg8_get_InstalledPath,
    pkg8_get_InstalledPath,
    pkg8_EmptyPath,
    pkg8_EmptyPath,
    pkg8_EmptyPath,
    pkg8_GetLogoAsRandomAccessStreamReference,
    pkg8_GetAppListEntries,
    pkg8_get_IsStub,
};

DEFINE_IINSPECTABLE( pkg9, IPackage9, struct pkg_obj, IPackage_iface );

static HRESULT WINAPI pkg9_FindRelatedPackages( IPackage9 *iface, IVector_Package **res )
{
    struct pkg_vec_obj *vec;
    if (!res) return E_POINTER;
    if (!(vec = create_pkg_vec())) return E_OUTOFMEMORY;
    *res = &vec->IVector_Package_iface;
    return S_OK;
}

static HRESULT WINAPI pkg9_get_SourceUriSchemeName( IPackage9 *iface, HSTRING *v )
{
    return create_hstr( L"", v );
}

static const IPackage9Vtbl pkg9_vtbl =
{
    pkg9_QueryInterface,
    pkg9_AddRef,
    pkg9_Release,
    pkg9_GetIids,
    pkg9_GetRuntimeClassName,
    pkg9_GetTrustLevel,
    pkg9_FindRelatedPackages,
    pkg9_get_SourceUriSchemeName,
};

static HRESULT create_package_obj( const struct pkg_metadata *meta, IPackage **out )
{
    struct pkg_obj *impl;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IPackage_iface.lpVtbl = &pkg_vtbl;
    impl->IPackage2_iface.lpVtbl = &pkg2_vtbl;
    impl->IPackage3_iface.lpVtbl = &pkg3_vtbl;
    impl->IPackage4_iface.lpVtbl = &pkg4_vtbl;
    impl->IPackage7_iface.lpVtbl = &pkg7_vtbl;
    impl->IPackage8_iface.lpVtbl = &pkg8_vtbl;
    impl->IPackage9_iface.lpVtbl = &pkg9_vtbl;
    impl->ref = 1;
    impl->meta = *meta;
    *out = &impl->IPackage_iface;
    return S_OK;
}

static BOOL pkg_matches_types( const struct pkg_metadata *meta, PackageTypes types )
{
    if (types == PackageTypes_None || types == PackageTypes_All)
        return TRUE;
    if (meta->is_framework) return (types & PackageTypes_Framework) != 0;
    if (meta->is_resource)  return (types & PackageTypes_Resource) != 0;
    if (meta->is_bundle)    return (types & PackageTypes_Bundle) != 0;
    if (meta->is_optional)  return (types & PackageTypes_Optional) != 0;
    return (types & PackageTypes_Main) != 0;
}

static BOOL vec_contains_fullname( struct pkg_vec_obj *vec, const WCHAR *full_name )
{
    UINT32 i;
    for (i = 0; i < vec->count; i++)
    {
        struct pkg_obj *p = impl_from_IPackage( vec->items[i] );
        if (!wcsicmp( p->meta.full_name, full_name )) return TRUE;
    }
    return FALSE;
}

HRESULT find_installed_packages( const WCHAR *sid, const WCHAR *name_filter,
                                 const WCHAR *publisher_filter, const WCHAR *family_filter,
                                 const WCHAR *full_name_filter, PackageTypes types,
                                 IVector_Package **vec_out, IIterable_Package **iter_out )
{
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    struct pkg_vec_obj *vec;
    int r;

    if (vec_out) *vec_out = NULL;
    if (iter_out) *iter_out = NULL;

    if (!(vec = create_pkg_vec())) return E_OUTOFMEMORY;

    for (r = 0; r < 2; r++)
    {
        HKEY hroot = NULL;
        DWORD idx;

        if (RegOpenKeyExW( roots[r], L"Software\\Wine\\AppX\\Packages", 0, KEY_READ, &hroot ) != ERROR_SUCCESS)
            continue;

        for (idx = 0; ; idx++)
        {
            WCHAR key_name[256];
            DWORD key_len = ARRAY_SIZE(key_name);
            struct pkg_metadata meta;
            HKEY hpkg = NULL;
            IPackage *pkg = NULL;

            if (RegEnumKeyExW( hroot, idx, key_name, &key_len, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS)
                break;

            if (vec_contains_fullname( vec, key_name )) continue;

            memset( &meta, 0, sizeof(meta) );
            if (!parse_full_name_metadata( key_name, &meta )) continue;

            if (full_name_filter && *full_name_filter && wcsicmp( meta.full_name, full_name_filter ))
                continue;
            if (family_filter && *family_filter && wcsicmp( meta.family_name, family_filter ))
                continue;
            if (name_filter && *name_filter && wcsicmp( meta.name, name_filter ))
                continue;

            if (RegOpenKeyExW( hroot, key_name, 0, KEY_READ, &hpkg ) == ERROR_SUCCESS)
            {
                read_reg_str( hpkg, L"InstallLocation", meta.install_path, ARRAY_SIZE(meta.install_path) );
                if (!meta.install_path[0])
                    read_reg_str( hpkg, L"Path", meta.install_path, ARRAY_SIZE(meta.install_path) );
                read_reg_str( hpkg, L"Publisher", meta.publisher, ARRAY_SIZE(meta.publisher) );
                read_reg_str( hpkg, L"DisplayName", meta.display_name, ARRAY_SIZE(meta.display_name) );
                read_reg_str( hpkg, L"PublisherDisplayName", meta.publisher_display_name, ARRAY_SIZE(meta.publisher_display_name) );
                read_reg_str( hpkg, L"Description", meta.description, ARRAY_SIZE(meta.description) );
                read_reg_str( hpkg, L"AppId", meta.app_id, ARRAY_SIZE(meta.app_id) );
                read_reg_str( hpkg, L"Executable", meta.executable, ARRAY_SIZE(meta.executable) );
                meta.is_framework = read_reg_dword_bool( hpkg, L"Framework", FALSE );
                meta.is_resource = read_reg_dword_bool( hpkg, L"ResourcePackage", FALSE ) ||
                                   read_reg_dword_bool( hpkg, L"Resource", FALSE );
                meta.is_bundle = read_reg_dword_bool( hpkg, L"Bundle", FALSE );
                meta.is_optional = read_reg_dword_bool( hpkg, L"Optional", FALSE );
                meta.is_dev_mode = read_reg_dword_bool( hpkg, L"DevelopmentMode", FALSE );
                RegCloseKey( hpkg );
            }

            enrich_metadata_from_manifest( &meta );

            if (publisher_filter && *publisher_filter &&
                wcsicmp( meta.publisher, publisher_filter ) &&
                wcsicmp( meta.publisher_id, publisher_filter ))
                continue;

            if (!pkg_matches_types( &meta, types ))
                continue;

            if (SUCCEEDED( create_package_obj( &meta, &pkg ) ))
            {
                pkg_vec_Append( &vec->IVector_Package_iface, pkg );
                IPackage_Release( pkg );
            }
        }
        RegCloseKey( hroot );
    }

    if (vec_out)
    {
        *vec_out = &vec->IVector_Package_iface;
        IVector_Package_AddRef( *vec_out );
    }
    if (iter_out)
    {
        *iter_out = &vec->IIterable_Package_iface;
        IIterable_Package_AddRef( *iter_out );
    }
    IVector_Package_Release( &vec->IVector_Package_iface );
    return S_OK;
}

HRESULT find_installed_package_by_full_name( const WCHAR *full_name, IPackage **pkg_out )
{
    IVector_Package *vec = NULL;
    UINT32 count = 0;
    HRESULT hr;

    if (!pkg_out) return E_POINTER;
    *pkg_out = NULL;
    if (!full_name || !*full_name) return E_INVALIDARG;

    hr = find_installed_packages( NULL, NULL, NULL, NULL, full_name, PackageTypes_All, &vec, NULL );
    if (FAILED( hr )) return hr;

    IVector_Package_get_Size( vec, &count );
    if (count > 0)
        hr = IVector_Package_GetAt( vec, 0, pkg_out );
    IVector_Package_Release( vec );
    return hr;
}

/* =========================================================================
 * PackageUserInformation & FindUsers
 * ========================================================================= */

struct pkg_user_info_obj
{
    IPackageUserInformation IPackageUserInformation_iface;
    LONG ref;
    HSTRING sid;
    PackageInstallState state;
};

static inline struct pkg_user_info_obj *impl_from_IPackageUserInformation( IPackageUserInformation *iface )
{
    return CONTAINING_RECORD( iface, struct pkg_user_info_obj, IPackageUserInformation_iface );
}

static HRESULT WINAPI pkg_user_info_QueryInterface( IPackageUserInformation *iface, REFIID iid, void **out )
{
    struct pkg_user_info_obj *impl = impl_from_IPackageUserInformation( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IPackageUserInformation ))
    {
        *out = &impl->IPackageUserInformation_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkg_user_info_AddRef( IPackageUserInformation *iface )
{
    return InterlockedIncrement( &impl_from_IPackageUserInformation( iface )->ref );
}

static ULONG WINAPI pkg_user_info_Release( IPackageUserInformation *iface )
{
    struct pkg_user_info_obj *impl = impl_from_IPackageUserInformation( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->sid) WindowsDeleteString( impl->sid );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI pkg_user_info_GetIids( IPackageUserInformation *iface, ULONG *count, IID **iids )
{
    *count = 0; *iids = NULL; return S_OK;
}

static HRESULT WINAPI pkg_user_info_GetRuntimeClassName( IPackageUserInformation *iface, HSTRING *name )
{
    return create_hstr( RuntimeClass_Windows_Management_Deployment_PackageUserInformation, name );
}

static HRESULT WINAPI pkg_user_info_GetTrustLevel( IPackageUserInformation *iface, TrustLevel *level )
{
    *level = BaseTrust; return S_OK;
}

static HRESULT WINAPI pkg_user_info_get_UserSecurityId( IPackageUserInformation *iface, HSTRING *val )
{
    if (!val) return E_POINTER;
    return WindowsDuplicateString( impl_from_IPackageUserInformation( iface )->sid, val );
}

static HRESULT WINAPI pkg_user_info_get_InstallState( IPackageUserInformation *iface, PackageInstallState *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IPackageUserInformation( iface )->state;
    return S_OK;
}

static const IPackageUserInformationVtbl pkg_user_info_vtbl =
{
    pkg_user_info_QueryInterface,
    pkg_user_info_AddRef,
    pkg_user_info_Release,
    pkg_user_info_GetIids,
    pkg_user_info_GetRuntimeClassName,
    pkg_user_info_GetTrustLevel,
    pkg_user_info_get_UserSecurityId,
    pkg_user_info_get_InstallState,
};

struct user_info_list_obj
{
    IIterable_PackageUserInformation IIterable_iface;
    LONG ref;
    IPackageUserInformation *item;
};

struct user_info_iter_obj
{
    IIterator_PackageUserInformation IIterator_iface;
    LONG ref;
    IPackageUserInformation *item;
    UINT32 pos;
};

static inline struct user_info_list_obj *impl_from_IIterable_UserInfo( IIterable_PackageUserInformation *iface )
{
    return CONTAINING_RECORD( iface, struct user_info_list_obj, IIterable_iface );
}

static inline struct user_info_iter_obj *impl_from_IIterator_UserInfo( IIterator_PackageUserInformation *iface )
{
    return CONTAINING_RECORD( iface, struct user_info_iter_obj, IIterator_iface );
}

static HRESULT WINAPI ui_iter_QueryInterface( IIterator_PackageUserInformation *iface, REFIID iid, void **out )
{
    struct user_info_iter_obj *impl = impl_from_IIterator_UserInfo( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_PackageUserInformation ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ui_iter_AddRef( IIterator_PackageUserInformation *iface )
{
    return InterlockedIncrement( &impl_from_IIterator_UserInfo( iface )->ref );
}

static ULONG WINAPI ui_iter_Release( IIterator_PackageUserInformation *iface )
{
    struct user_info_iter_obj *impl = impl_from_IIterator_UserInfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->item) IPackageUserInformation_Release( impl->item );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ui_iter_GetIids( IIterator_PackageUserInformation *iface, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI ui_iter_GetRuntimeClassName( IIterator_PackageUserInformation *iface, HSTRING *n ) { return create_hstr( L"Windows.Foundation.Collections.IIterator`1<Windows.Management.Deployment.PackageUserInformation>", n ); }
static HRESULT WINAPI ui_iter_GetTrustLevel( IIterator_PackageUserInformation *iface, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI ui_iter_get_Current( IIterator_PackageUserInformation *iface, IPackageUserInformation **val )
{
    struct user_info_iter_obj *impl = impl_from_IIterator_UserInfo( iface );
    if (!val) return E_POINTER;
    if (!impl->item || impl->pos > 0) { *val = NULL; return E_BOUNDS; }
    *val = impl->item;
    IPackageUserInformation_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ui_iter_get_HasCurrent( IIterator_PackageUserInformation *iface, boolean *val )
{
    struct user_info_iter_obj *impl = impl_from_IIterator_UserInfo( iface );
    if (!val) return E_POINTER;
    *val = (impl->item != NULL && impl->pos == 0);
    return S_OK;
}

static HRESULT WINAPI ui_iter_MoveNext( IIterator_PackageUserInformation *iface, boolean *val )
{
    struct user_info_iter_obj *impl = impl_from_IIterator_UserInfo( iface );
    if (!val) return E_POINTER;
    if (impl->item && impl->pos == 0) impl->pos = 1;
    *val = FALSE;
    return S_OK;
}

static HRESULT WINAPI ui_iter_GetMany( IIterator_PackageUserInformation *iface, UINT32 cap, IPackageUserInformation **items, UINT32 *actual )
{
    struct user_info_iter_obj *impl = impl_from_IIterator_UserInfo( iface );
    if (!actual) return E_POINTER;
    if (cap > 0 && impl->item && impl->pos == 0)
    {
        items[0] = impl->item;
        IPackageUserInformation_AddRef( items[0] );
        impl->pos = 1;
        *actual = 1;
        return S_OK;
    }
    *actual = 0;
    return S_OK;
}

static const IIterator_PackageUserInformationVtbl ui_iter_vtbl =
{
    ui_iter_QueryInterface, ui_iter_AddRef, ui_iter_Release,
    ui_iter_GetIids, ui_iter_GetRuntimeClassName, ui_iter_GetTrustLevel,
    ui_iter_get_Current, ui_iter_get_HasCurrent, ui_iter_MoveNext, ui_iter_GetMany,
};

static HRESULT WINAPI ui_list_QueryInterface( IIterable_PackageUserInformation *iface, REFIID iid, void **out )
{
    struct user_info_list_obj *impl = impl_from_IIterable_UserInfo( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterable_PackageUserInformation ))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ui_list_AddRef( IIterable_PackageUserInformation *iface )
{
    return InterlockedIncrement( &impl_from_IIterable_UserInfo( iface )->ref );
}

static ULONG WINAPI ui_list_Release( IIterable_PackageUserInformation *iface )
{
    struct user_info_list_obj *impl = impl_from_IIterable_UserInfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->item) IPackageUserInformation_Release( impl->item );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ui_list_GetIids( IIterable_PackageUserInformation *iface, ULONG *c, IID **iids ) { *c = 0; *iids = NULL; return S_OK; }
static HRESULT WINAPI ui_list_GetRuntimeClassName( IIterable_PackageUserInformation *iface, HSTRING *n ) { return create_hstr( L"Windows.Foundation.Collections.IIterable`1<Windows.Management.Deployment.PackageUserInformation>", n ); }
static HRESULT WINAPI ui_list_GetTrustLevel( IIterable_PackageUserInformation *iface, TrustLevel *l ) { *l = BaseTrust; return S_OK; }

static HRESULT WINAPI ui_list_First( IIterable_PackageUserInformation *iface, IIterator_PackageUserInformation **out )
{
    struct user_info_list_obj *list = impl_from_IIterable_UserInfo( iface );
    struct user_info_iter_obj *it;
    if (!out) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &ui_iter_vtbl;
    it->ref = 1;
    it->item = list->item;
    if (it->item) IPackageUserInformation_AddRef( it->item );
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_PackageUserInformationVtbl ui_list_vtbl =
{
    ui_list_QueryInterface, ui_list_AddRef, ui_list_Release,
    ui_list_GetIids, ui_list_GetRuntimeClassName, ui_list_GetTrustLevel,
    ui_list_First,
};

HRESULT find_package_users( const WCHAR *full_name, IIterable_PackageUserInformation **users_out )
{
    struct user_info_list_obj *list;
    IPackage *pkg = NULL;

    if (!users_out) return E_POINTER;
    *users_out = NULL;
    if (!full_name || !*full_name) return E_INVALIDARG;

    if (!(list = calloc( 1, sizeof(*list) ))) return E_OUTOFMEMORY;
    list->IIterable_iface.lpVtbl = &ui_list_vtbl;
    list->ref = 1;

    if (SUCCEEDED( find_installed_package_by_full_name( full_name, &pkg ) ) && pkg)
    {
        struct pkg_user_info_obj *ui;
        WCHAR sid_buf[128] = L"S-1-5-21-0-0-0-1000";
        HANDLE tok = NULL;

        IPackage_Release( pkg );
        if (OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &tok ))
        {
            BYTE buf[256];
            DWORD len = sizeof(buf);
            if (GetTokenInformation( tok, TokenUser, buf, len, &len ))
            {
                LPWSTR sid_str = NULL;
                if (ConvertSidToStringSidW( ((TOKEN_USER *)buf)->User.Sid, &sid_str ))
                {
                    lstrcpynW( sid_buf, sid_str, ARRAY_SIZE(sid_buf) );
                    sid_buf[ARRAY_SIZE(sid_buf) - 1] = 0;
                    LocalFree( sid_str );
                }
            }
            CloseHandle( tok );
        }

        if ((ui = calloc( 1, sizeof(*ui) )))
        {
            ui->IPackageUserInformation_iface.lpVtbl = &pkg_user_info_vtbl;
            ui->ref = 1;
            create_hstr( sid_buf, &ui->sid );
            ui->state = PackageInstallState_Installed;
            list->item = &ui->IPackageUserInformation_iface;
        }
    }

    *users_out = &list->IIterable_iface;
    return S_OK;
}
