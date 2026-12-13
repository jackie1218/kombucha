/*
 * IAssemblyCache implementation
 *
 * Copyright 2008 James Hawkins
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winver.h"
#include "wincrypt.h"
#include "winreg.h"
#include "shlwapi.h"
#include "dbghelp.h"
#include "ole2.h"
#include "fusion.h"
#include "corerror.h"

#include "fusionpriv.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fusion);

typedef struct {
    IAssemblyCache IAssemblyCache_iface;

    LONG ref;
    HANDLE lock;
} IAssemblyCacheImpl;

typedef struct {
    IAssemblyCacheItem IAssemblyCacheItem_iface;

    LONG ref;
} IAssemblyCacheItemImpl;

static BOOL create_full_path(LPCWSTR path)
{
    LPWSTR new_path;
    BOOL ret = TRUE;
    int len;

    if (!(new_path = malloc((lstrlenW(path) + 1) * sizeof(WCHAR)))) return FALSE;

    lstrcpyW(new_path, path);

    while ((len = lstrlenW(new_path)) && new_path[len - 1] == '\\')
        new_path[len - 1] = 0;

    while (!CreateDirectoryW(new_path, NULL))
    {
        LPWSTR slash;
        DWORD last_error = GetLastError();

        if(last_error == ERROR_ALREADY_EXISTS)
            break;

        if(last_error != ERROR_PATH_NOT_FOUND)
        {
            ret = FALSE;
            break;
        }

        if(!(slash = wcsrchr(new_path, '\\')))
        {
            ret = FALSE;
            break;
        }

        len = slash - new_path;
        new_path[len] = 0;
        if(!create_full_path(new_path))
        {
            ret = FALSE;
            break;
        }

        new_path[len] = '\\';
    }

    free(new_path);
    return ret;
}

static BOOL get_assembly_directory(LPWSTR dir, DWORD size, const char *version, PEKIND architecture)
{
    static const WCHAR dotnet[] = L"\\Microsoft.NET\\";
    static const WCHAR gac[] = L"\\assembly\\GAC";
    DWORD len = GetWindowsDirectoryW(dir, size);

    if (!strcmp(version, "v4.0.30319"))
    {
        lstrcpyW(dir + len, dotnet);
        len += ARRAY_SIZE(dotnet) - 1;
        lstrcpyW(dir + len, gac + 1);
        len += ARRAY_SIZE(gac) - 2;
    }
    else
    {
        lstrcpyW(dir + len, gac);
        len += ARRAY_SIZE(gac) - 1;
    }
    switch (architecture)
    {
        case peNone:
            break;

        case peMSIL:
            lstrcpyW(dir + len, L"_MSIL");
            break;

        case peI386:
            lstrcpyW(dir + len, L"_32");
            break;

        case peAMD64:
            lstrcpyW(dir + len, L"_64");
            break;

        default:
            WARN("unhandled architecture %u\n", architecture);
            return FALSE;
    }
    return TRUE;
}

/* IAssemblyCache */

static inline IAssemblyCacheImpl *impl_from_IAssemblyCache(IAssemblyCache *iface)
{
    return CONTAINING_RECORD(iface, IAssemblyCacheImpl, IAssemblyCache_iface);
}

static HRESULT WINAPI IAssemblyCacheImpl_QueryInterface(IAssemblyCache *iface,
                                                        REFIID riid, LPVOID *ppobj)
{
    IAssemblyCacheImpl *This = impl_from_IAssemblyCache(iface);

    TRACE("(%p, %s, %p)\n", This, debugstr_guid(riid), ppobj);

    *ppobj = NULL;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IAssemblyCache))
    {
        IAssemblyCache_AddRef(iface);
        *ppobj = &This->IAssemblyCache_iface;
        return S_OK;
    }

    WARN("(%p, %s, %p): not found\n", This, debugstr_guid(riid), ppobj);
    return E_NOINTERFACE;
}

static ULONG WINAPI IAssemblyCacheImpl_AddRef(IAssemblyCache *iface)
{
    IAssemblyCacheImpl *This = impl_from_IAssemblyCache(iface);
    ULONG refCount = InterlockedIncrement(&This->ref);

    TRACE("(%p)->(ref before = %lu)\n", This, refCount - 1);

    return refCount;
}

static ULONG WINAPI IAssemblyCacheImpl_Release(IAssemblyCache *iface)
{
    IAssemblyCacheImpl *cache = impl_from_IAssemblyCache(iface);
    ULONG refCount = InterlockedDecrement( &cache->ref );

    TRACE("(%p)->(ref before = %lu)\n", cache, refCount + 1);

    if (!refCount)
    {
        CloseHandle( cache->lock );
        free( cache );
    }
    return refCount;
}

static void cache_lock( IAssemblyCacheImpl *cache )
{
    WaitForSingleObject( cache->lock, INFINITE );
}

static void cache_unlock( IAssemblyCacheImpl *cache )
{
    ReleaseMutex( cache->lock );
}

static HRESULT WINAPI IAssemblyCacheImpl_UninstallAssembly(IAssemblyCache *iface,
                                                           DWORD dwFlags,
                                                           LPCWSTR pszAssemblyName,
                                                           LPCFUSION_INSTALL_REFERENCE pRefData,
                                                           ULONG *pulDisposition)
{
    HRESULT hr;
    IAssemblyCacheImpl *cache = impl_from_IAssemblyCache(iface);
    IAssemblyName *asmname, *next = NULL;
    IAssemblyEnum *asmenum = NULL;
    WCHAR *p, *path = NULL;
    ULONG disp;
    DWORD len;

    TRACE("(%p, 0%08lx, %s, %p, %p)\n", iface, dwFlags,
          debugstr_w(pszAssemblyName), pRefData, pulDisposition);

    if (pRefData)
    {
        FIXME("application reference not supported\n");
        return E_NOTIMPL;
    }
    hr = CreateAssemblyNameObject( &asmname, pszAssemblyName, CANOF_PARSE_DISPLAY_NAME, NULL );
    if (FAILED( hr ))
        return hr;

    cache_lock( cache );

    hr = CreateAssemblyEnum( &asmenum, NULL, asmname, ASM_CACHE_GAC, NULL );
    if (FAILED( hr ))
        goto done;

    hr = IAssemblyEnum_GetNextAssembly( asmenum, NULL, &next, 0 );
    if (hr == S_FALSE)
    {
        if (pulDisposition)
            *pulDisposition = IASSEMBLYCACHE_UNINSTALL_DISPOSITION_ALREADY_UNINSTALLED;
        goto done;
    }
    hr = IAssemblyName_GetPath( next, NULL, &len );
    if (hr != HRESULT_FROM_WIN32( ERROR_INSUFFICIENT_BUFFER ))
        goto done;

    if (!(path = malloc( len * sizeof(WCHAR) )))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    hr = IAssemblyName_GetPath( next, path, &len );
    if (FAILED( hr ))
        goto done;

    if (DeleteFileW( path ))
    {
        if ((p = wcsrchr( path, '\\' )))
        {
            *p = 0;
            RemoveDirectoryW( path );
            if ((p = wcsrchr( path, '\\' )))
            {
                *p = 0;
                RemoveDirectoryW( path );
            }
        }
        disp = IASSEMBLYCACHE_UNINSTALL_DISPOSITION_UNINSTALLED;
        hr = S_OK;
    }
    else
    {
        disp = IASSEMBLYCACHE_UNINSTALL_DISPOSITION_ALREADY_UNINSTALLED;
        hr = S_FALSE;
    }
    if (pulDisposition) *pulDisposition = disp;

done:
    IAssemblyName_Release( asmname );
    if (next) IAssemblyName_Release( next );
    if (asmenum) IAssemblyEnum_Release( asmenum );
    free( path );
    cache_unlock( cache );
    return hr;
}

static BOOL probe_gac_dir(const WCHAR *root, const WCHAR *subdir, const WCHAR *name,
                          const WCHAR *prefix, const WCHAR *ver, const WCHAR *token_str,
                          WCHAR *out_path, DWORD out_len)
{
    WCHAR dir_path[MAX_PATH];
    DWORD attrs;
    int len;

    len = swprintf(dir_path, ARRAY_SIZE(dir_path), L"%s\\%s\\%s\\%s%s__%s",
                   root, subdir, name, prefix, ver, token_str);
    if (len <= 0 || len >= ARRAY_SIZE(dir_path))
        return FALSE;

    attrs = GetFileAttributesW(dir_path);
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
        return FALSE;

    len = swprintf(out_path, out_len, L"%s\\%s.dll", dir_path, name);
    return (len > 0 && (DWORD)len < out_len);
}

static BOOL try_query_assembly_direct(IAssemblyName *asmname, WCHAR *out_path, DWORD out_len, BOOL *found)
{
    WCHAR name[MAX_PATH], ver[24], token_str[TOKEN_LENGTH + 1], culture[16];
    WCHAR root_ex[MAX_PATH], root[MAX_PATH];
    WORD major, minor, build, revision;
    BYTE token[BYTES_PER_TOKEN];
    PEKIND arch = peNone;
    DWORD size, major_size, minor_size, build_size, revision_size;
    HRESULT hr;
    SYSTEM_INFO info;
    BOOL is_amd64;
    const WCHAR *arch_subdir = NULL;

    *found = FALSE;

    size = ARRAY_SIZE(name);
    if (FAILED(IAssemblyName_GetName(asmname, &size, name)) || !name[0])
        return FALSE;

    major_size = sizeof(major);
    IAssemblyName_GetProperty(asmname, ASM_NAME_MAJOR_VERSION, &major, &major_size);
    minor_size = sizeof(minor);
    IAssemblyName_GetProperty(asmname, ASM_NAME_MINOR_VERSION, &minor, &minor_size);
    build_size = sizeof(build);
    IAssemblyName_GetProperty(asmname, ASM_NAME_BUILD_NUMBER, &build, &build_size);
    revision_size = sizeof(revision);
    IAssemblyName_GetProperty(asmname, ASM_NAME_REVISION_NUMBER, &revision, &revision_size);
    if (major_size != sizeof(major) || minor_size != sizeof(minor) ||
        build_size != sizeof(build) || revision_size != sizeof(revision))
        return FALSE;

    size = sizeof(token);
    IAssemblyName_GetProperty(asmname, ASM_NAME_PUBLIC_KEY_TOKEN, token, &size);
    if (size != sizeof(token))
        return FALSE;

    size = sizeof(culture);
    culture[0] = 0;
    hr = IAssemblyName_GetProperty(asmname, ASM_NAME_CULTURE, culture, &size);
    if (FAILED(hr) || (size > sizeof(WCHAR) && culture[0]))
        return FALSE;

    size = sizeof(arch);
    if (FAILED(IAssemblyName_GetProperty(asmname, ASM_NAME_ARCHITECTURE, &arch, &size)) ||
        size != sizeof(arch))
        arch = peNone;

    size = ARRAY_SIZE(root_ex);
    if (FAILED(GetCachePath(ASM_CACHE_ROOT_EX, root_ex, &size)))
        return FALSE;
    size = ARRAY_SIZE(root);
    if (FAILED(GetCachePath(ASM_CACHE_ROOT, root, &size)))
        return FALSE;

    swprintf(ver, ARRAY_SIZE(ver), L"%u.%u.%u.%u", major, minor, build, revision);
    token_to_str(token, token_str);

    GetNativeSystemInfo(&info);
    is_amd64 = (info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64);

    if (arch == peAMD64 && is_amd64) arch_subdir = L"GAC_64";
    else if (arch == peI386) arch_subdir = L"GAC_32";
    else if (arch == peMSIL) arch_subdir = L"GAC_MSIL";

    if (arch_subdir)
    {
        if (probe_gac_dir(root_ex, arch_subdir, name, L"v4.0_", ver, token_str, out_path, out_len) ||
            probe_gac_dir(root, arch_subdir, name, L"", ver, token_str, out_path, out_len))
        {
            *found = TRUE;
            return TRUE;
        }
    }

    if (is_amd64 && (!arch_subdir || wcscmp(arch_subdir, L"GAC_64")) &&
        probe_gac_dir(root_ex, L"GAC_64", name, L"v4.0_", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }
    if ((!arch_subdir || wcscmp(arch_subdir, L"GAC_32")) &&
        probe_gac_dir(root_ex, L"GAC_32", name, L"v4.0_", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }
    if ((!arch_subdir || wcscmp(arch_subdir, L"GAC_MSIL")) &&
        probe_gac_dir(root_ex, L"GAC_MSIL", name, L"v4.0_", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }
    if (is_amd64 && (!arch_subdir || wcscmp(arch_subdir, L"GAC_64")) &&
        probe_gac_dir(root, L"GAC_64", name, L"", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }
    if ((!arch_subdir || wcscmp(arch_subdir, L"GAC_32")) &&
        probe_gac_dir(root, L"GAC_32", name, L"", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }
    if ((!arch_subdir || wcscmp(arch_subdir, L"GAC_MSIL")) &&
        probe_gac_dir(root, L"GAC_MSIL", name, L"", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }
    if (probe_gac_dir(root, L"GAC", name, L"", ver, token_str, out_path, out_len))
    {
        *found = TRUE;
        return TRUE;
    }

    return TRUE;
}

static HRESULT WINAPI IAssemblyCacheImpl_QueryAssemblyInfo(IAssemblyCache *iface,
                                                           DWORD dwFlags,
                                                           LPCWSTR pszAssemblyName,
                                                           ASSEMBLY_INFO *pAsmInfo)
{
    IAssemblyCacheImpl *cache = impl_from_IAssemblyCache(iface);
    IAssemblyName *asmname, *next = NULL;
    IAssemblyEnum *asmenum = NULL;
    WCHAR direct_path[MAX_PATH];
    BOOL direct_found = FALSE;
    HRESULT hr;

    TRACE("(%p, %ld, %s, %p)\n", iface, dwFlags,
          debugstr_w(pszAssemblyName), pAsmInfo);

    if (pAsmInfo)
    {
        if (pAsmInfo->cbAssemblyInfo == 0)
            pAsmInfo->cbAssemblyInfo = sizeof(ASSEMBLY_INFO);
        else if (pAsmInfo->cbAssemblyInfo != sizeof(ASSEMBLY_INFO))
            return E_INVALIDARG;
    }

    hr = CreateAssemblyNameObject(&asmname, pszAssemblyName,
                                  CANOF_PARSE_DISPLAY_NAME, NULL);
    if (FAILED(hr))
        return hr;

    cache_lock( cache );

    if (try_query_assembly_direct(asmname, direct_path, ARRAY_SIZE(direct_path), &direct_found))
    {
        if (!direct_found)
        {
            hr = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
            goto done;
        }
        if (pAsmInfo)
        {
            ULONG buf_size = pAsmInfo->pszCurrentAssemblyPathBuf ? pAsmInfo->cchBuf : 0;
            ULONG needed = lstrlenW(direct_path) + 1;

            pAsmInfo->cchBuf = needed;
            if (needed <= buf_size)
            {
                lstrcpyW(pAsmInfo->pszCurrentAssemblyPathBuf, direct_path);
                hr = S_OK;
            }
            else
                hr = E_NOT_SUFFICIENT_BUFFER;
            pAsmInfo->dwAssemblyFlags = ASSEMBLYINFO_FLAG_INSTALLED;
        }
        else
            hr = S_OK;
        goto done;
    }

    hr = CreateAssemblyEnum(&asmenum, NULL, asmname, ASM_CACHE_GAC, NULL);
    if (FAILED(hr))
        goto done;

    for (;;)
    {
        hr = IAssemblyEnum_GetNextAssembly(asmenum, NULL, &next, 0);
        if (hr != S_OK)
        {
            hr = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
            goto done;
        }
        hr = IAssemblyName_IsEqual(asmname, next, ASM_CMPF_IL_ALL);
        if (hr == S_OK) break;
        IAssemblyName_Release(next);
        next = NULL;
    }

    if (!pAsmInfo)
        goto done;

    hr = IAssemblyName_GetPath(next, pAsmInfo->pszCurrentAssemblyPathBuf, &pAsmInfo->cchBuf);

    pAsmInfo->dwAssemblyFlags = ASSEMBLYINFO_FLAG_INSTALLED;

done:
    IAssemblyName_Release(asmname);
    if (next) IAssemblyName_Release(next);
    if (asmenum) IAssemblyEnum_Release(asmenum);
    cache_unlock( cache );
    return hr;
}

static const IAssemblyCacheItemVtbl AssemblyCacheItemVtbl;

static HRESULT WINAPI IAssemblyCacheImpl_CreateAssemblyCacheItem(IAssemblyCache *iface,
                                                                 DWORD dwFlags,
                                                                 PVOID pvReserved,
                                                                 IAssemblyCacheItem **ppAsmItem,
                                                                 LPCWSTR pszAssemblyName)
{
    IAssemblyCacheItemImpl *item;

    FIXME("(%p, %ld, %p, %p, %s) semi-stub!\n", iface, dwFlags, pvReserved,
          ppAsmItem, debugstr_w(pszAssemblyName));

    if (!ppAsmItem)
        return E_INVALIDARG;

    *ppAsmItem = NULL;

    if (!(item = malloc(sizeof(*item)))) return E_OUTOFMEMORY;

    item->IAssemblyCacheItem_iface.lpVtbl = &AssemblyCacheItemVtbl;
    item->ref = 1;

    *ppAsmItem = &item->IAssemblyCacheItem_iface;
    return S_OK;
}

static HRESULT WINAPI IAssemblyCacheImpl_CreateAssemblyScavenger(IAssemblyCache *iface,
                                                                 IUnknown **ppUnkReserved)
{
    FIXME("(%p, %p) stub!\n", iface, ppUnkReserved);
    return E_NOTIMPL;
}

static HRESULT copy_file( const WCHAR *src_dir, DWORD src_len, const WCHAR *dst_dir, DWORD dst_len,
                          const WCHAR *filename )
{
    WCHAR *src_file, *dst_file;
    DWORD len = lstrlenW( filename );
    HRESULT hr = S_OK;

    if (!(src_file = malloc( (src_len + len + 1) * sizeof(WCHAR) )))
        return E_OUTOFMEMORY;
    memcpy( src_file, src_dir, src_len * sizeof(WCHAR) );
    lstrcpyW( src_file + src_len, filename );

    if (!(dst_file = malloc( (dst_len + len + 1) * sizeof(WCHAR) )))
    {
        free( src_file );
        return E_OUTOFMEMORY;
    }
    memcpy( dst_file, dst_dir, dst_len * sizeof(WCHAR) );
    lstrcpyW( dst_file + dst_len, filename );

    if (!CopyFileW( src_file, dst_file, FALSE )) hr = HRESULT_FROM_WIN32( GetLastError() );
    free( src_file );
    free( dst_file );
    return hr;
}

static HRESULT WINAPI IAssemblyCacheImpl_InstallAssembly(IAssemblyCache *iface,
                                                         DWORD dwFlags,
                                                         LPCWSTR pszManifestFilePath,
                                                         LPCFUSION_INSTALL_REFERENCE pRefData)
{
    IAssemblyCacheImpl *cache = impl_from_IAssemblyCache(iface);
    ASSEMBLY *assembly = NULL;
    const WCHAR *extension, *filename, *src_dir;
    WCHAR *name = NULL, *token = NULL, *version = NULL, *asmpath = NULL;
    WCHAR asmdir[MAX_PATH], *p, **external_files = NULL, *dst_dir = NULL;
    PEKIND architecture;
    char *clr_version;
    DWORD i, count = 0, src_len, dst_len = sizeof("\\\\v4.0___\\");
    BOOL locked = FALSE;
    HRESULT hr;

    TRACE("(%p, %ld, %s, %p)\n", iface, dwFlags,
          debugstr_w(pszManifestFilePath), pRefData);

    if (!pszManifestFilePath || !*pszManifestFilePath)
        return E_INVALIDARG;

    if (!(extension = wcsrchr(pszManifestFilePath, '.')))
        return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);

    if (lstrcmpiW(extension, L".exe") && lstrcmpiW(extension, L".dll"))
        return HRESULT_FROM_WIN32(ERROR_INVALID_NAME);

    if (GetFileAttributesW(pszManifestFilePath) == INVALID_FILE_ATTRIBUTES)
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    hr = assembly_create(&assembly, pszManifestFilePath);
    if (FAILED(hr))
    {
        hr = COR_E_ASSEMBLYEXPECTED;
        goto done;
    }

    hr = assembly_get_name(assembly, &name);
    if (FAILED(hr))
        goto done;

    hr = assembly_get_pubkey_token(assembly, &token);
    if (FAILED(hr))
        goto done;

    hr = assembly_get_version(assembly, &version);
    if (FAILED(hr))
        goto done;

    hr = assembly_get_runtime_version(assembly, &clr_version);
    if (FAILED(hr))
        goto done;

    hr = assembly_get_external_files(assembly, &external_files, &count);
    if (FAILED(hr))
        goto done;

    architecture = assembly_get_architecture(assembly);
    get_assembly_directory(asmdir, MAX_PATH, clr_version, architecture);

    dst_len += lstrlenW(asmdir) + lstrlenW(name) + lstrlenW(version) + lstrlenW(token);
    if (!(dst_dir = malloc(dst_len * sizeof(WCHAR))))
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    if (!strcmp(clr_version, "v4.0.30319"))
        dst_len = swprintf(dst_dir, dst_len, L"%s\\%s\\v4.0_%s__%s\\", asmdir, name, version, token);
    else
        dst_len = swprintf(dst_dir, dst_len, L"%s\\%s\\%s__%s\\", asmdir, name, version, token);

    hr = assembly_get_path(assembly, &asmpath);
    if (FAILED(hr))
        goto done;

    if ((p = wcsrchr(asmpath, '\\')))
    {
        filename = p + 1;
        src_dir  = asmpath;
        src_len  = filename - asmpath;
    }
    else
    {
        filename = asmpath;
        src_dir  = NULL;
        src_len  = 0;
    }

    cache_lock( cache );
    locked = TRUE;

    create_full_path(dst_dir);

    hr = copy_file(src_dir, src_len, dst_dir, dst_len, filename);
    if (FAILED(hr))
        goto done;

    for (i = 0; i < count; i++)
    {
        hr = copy_file(src_dir, src_len, dst_dir, dst_len, external_files[i]);
        if (FAILED(hr))
            break;
    }

done:
    if (locked) cache_unlock( cache );
    free(name);
    free(token);
    free(version);
    free(asmpath);
    free(dst_dir);
    for (i = 0; i < count; i++) free(external_files[i]);
    free(external_files);
    assembly_release(assembly);
    return hr;
}

static const IAssemblyCacheVtbl AssemblyCacheVtbl = {
    IAssemblyCacheImpl_QueryInterface,
    IAssemblyCacheImpl_AddRef,
    IAssemblyCacheImpl_Release,
    IAssemblyCacheImpl_UninstallAssembly,
    IAssemblyCacheImpl_QueryAssemblyInfo,
    IAssemblyCacheImpl_CreateAssemblyCacheItem,
    IAssemblyCacheImpl_CreateAssemblyScavenger,
    IAssemblyCacheImpl_InstallAssembly
};

/******************************************************************
 *  CreateAssemblyCache   (FUSION.@)
 */
HRESULT WINAPI CreateAssemblyCache(IAssemblyCache **ppAsmCache, DWORD dwReserved)
{
    IAssemblyCacheImpl *cache;
    WCHAR path[MAX_PATH];

    TRACE("(%p, %ld)\n", ppAsmCache, dwReserved);

    if (!ppAsmCache)
        return E_INVALIDARG;

    *ppAsmCache = NULL;

    if (!(cache = malloc(sizeof(*cache)))) return E_OUTOFMEMORY;

    cache->IAssemblyCache_iface.lpVtbl = &AssemblyCacheVtbl;
    cache->ref = 1;
    cache->lock = CreateMutexW( NULL, FALSE, L"__WINE_FUSION_CACHE_MUTEX__" );
    if (!cache->lock)
    {
        free( cache );
        return HRESULT_FROM_WIN32( GetLastError() );
    }
    *ppAsmCache = &cache->IAssemblyCache_iface;

    GetWindowsDirectoryW(path, ARRAY_SIZE(path));
    wcscat(path, L"\\assembly");
    create_full_path(path);
    return S_OK;
}

/* IAssemblyCacheItem */

static inline IAssemblyCacheItemImpl *impl_from_IAssemblyCacheItem(IAssemblyCacheItem *iface)
{
    return CONTAINING_RECORD(iface, IAssemblyCacheItemImpl, IAssemblyCacheItem_iface);
}

static HRESULT WINAPI IAssemblyCacheItemImpl_QueryInterface(IAssemblyCacheItem *iface,
                                                            REFIID riid, LPVOID *ppobj)
{
    IAssemblyCacheItemImpl *This = impl_from_IAssemblyCacheItem(iface);

    TRACE("(%p, %s, %p)\n", This, debugstr_guid(riid), ppobj);

    *ppobj = NULL;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IAssemblyCacheItem))
    {
        IAssemblyCacheItem_AddRef(iface);
        *ppobj = &This->IAssemblyCacheItem_iface;
        return S_OK;
    }

    WARN("(%p, %s, %p): not found\n", This, debugstr_guid(riid), ppobj);
    return E_NOINTERFACE;
}

static ULONG WINAPI IAssemblyCacheItemImpl_AddRef(IAssemblyCacheItem *iface)
{
    IAssemblyCacheItemImpl *This = impl_from_IAssemblyCacheItem(iface);
    ULONG refCount = InterlockedIncrement(&This->ref);

    TRACE("(%p)->(ref before = %lu)\n", This, refCount - 1);

    return refCount;
}

static ULONG WINAPI IAssemblyCacheItemImpl_Release(IAssemblyCacheItem *iface)
{
    IAssemblyCacheItemImpl *This = impl_from_IAssemblyCacheItem(iface);
    ULONG refCount = InterlockedDecrement(&This->ref);

    TRACE("(%p)->(ref before = %lu)\n", This, refCount + 1);

    if (!refCount)
        free(This);

    return refCount;
}

static HRESULT WINAPI IAssemblyCacheItemImpl_CreateStream(IAssemblyCacheItem *iface,
                                                        DWORD dwFlags,
                                                        LPCWSTR pszStreamName,
                                                        DWORD dwFormat,
                                                        DWORD dwFormatFlags,
                                                        IStream **ppIStream,
                                                        ULARGE_INTEGER *puliMaxSize)
{
    FIXME("(%p, %ld, %s, %ld, %ld, %p, %p) stub!\n", iface, dwFlags,
          debugstr_w(pszStreamName), dwFormat, dwFormatFlags, ppIStream, puliMaxSize);

    return E_NOTIMPL;
}

static HRESULT WINAPI IAssemblyCacheItemImpl_Commit(IAssemblyCacheItem *iface,
                                                  DWORD dwFlags,
                                                  ULONG *pulDisposition)
{
    FIXME("(%p, %ld, %p) stub!\n", iface, dwFlags, pulDisposition);
    return E_NOTIMPL;
}

static HRESULT WINAPI IAssemblyCacheItemImpl_AbortItem(IAssemblyCacheItem *iface)
{
    FIXME("(%p) stub!\n", iface);
    return E_NOTIMPL;
}

static const IAssemblyCacheItemVtbl AssemblyCacheItemVtbl = {
    IAssemblyCacheItemImpl_QueryInterface,
    IAssemblyCacheItemImpl_AddRef,
    IAssemblyCacheItemImpl_Release,
    IAssemblyCacheItemImpl_CreateStream,
    IAssemblyCacheItemImpl_Commit,
    IAssemblyCacheItemImpl_AbortItem
};
