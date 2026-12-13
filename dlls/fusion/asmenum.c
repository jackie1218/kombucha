/*
 * IAssemblyEnum implementation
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
#include <stdlib.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "ole2.h"
#include "guiddef.h"
#include "fusion.h"
#include "corerror.h"
#include "fusionpriv.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fusion);

typedef struct _tagASMNAME
{
    IAssemblyName *name;
    WCHAR *sort_name;
    WORD version[4];
    BYTE token[BYTES_PER_TOKEN];
    size_t order;
} ASMNAME;

typedef struct
{
    IAssemblyEnum IAssemblyEnum_iface;

    ASMNAME *assemblies;
    size_t count;
    size_t capacity;
    size_t iter;
    LONG ref;
} IAssemblyEnumImpl;

static inline IAssemblyEnumImpl *impl_from_IAssemblyEnum(IAssemblyEnum *iface)
{
    return CONTAINING_RECORD(iface, IAssemblyEnumImpl, IAssemblyEnum_iface);
}

static void free_assemblies(IAssemblyEnumImpl *asmenum)
{
    size_t i;

    for (i = 0; i < asmenum->count; i++)
    {
        IAssemblyName_Release(asmenum->assemblies[i].name);
        free(asmenum->assemblies[i].sort_name);
    }
    free(asmenum->assemblies);
    asmenum->assemblies = NULL;
    asmenum->count = 0;
    asmenum->capacity = 0;
}

static HRESULT WINAPI IAssemblyEnumImpl_QueryInterface(IAssemblyEnum *iface,
                                                       REFIID riid, LPVOID *ppobj)
{
    IAssemblyEnumImpl *This = impl_from_IAssemblyEnum(iface);

    TRACE("(%p, %s, %p)\n", This, debugstr_guid(riid), ppobj);

    *ppobj = NULL;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IAssemblyEnum))
    {
        IAssemblyEnum_AddRef(iface);
        *ppobj = &This->IAssemblyEnum_iface;
        return S_OK;
    }

    WARN("(%p, %s, %p): not found\n", This, debugstr_guid(riid), ppobj);
    return E_NOINTERFACE;
}

static ULONG WINAPI IAssemblyEnumImpl_AddRef(IAssemblyEnum *iface)
{
    IAssemblyEnumImpl *This = impl_from_IAssemblyEnum(iface);
    ULONG refCount = InterlockedIncrement(&This->ref);

    TRACE("(%p)->(ref before = %lu)\n", This, refCount - 1);

    return refCount;
}

static ULONG WINAPI IAssemblyEnumImpl_Release(IAssemblyEnum *iface)
{
    IAssemblyEnumImpl *This = impl_from_IAssemblyEnum(iface);
    ULONG refCount = InterlockedDecrement(&This->ref);

    TRACE("(%p)->(ref before = %lu)\n", This, refCount + 1);

    if (!refCount)
    {
        free_assemblies(This);
        free(This);
    }

    return refCount;
}

static HRESULT WINAPI IAssemblyEnumImpl_GetNextAssembly(IAssemblyEnum *iface,
                                                        LPVOID pvReserved,
                                                        IAssemblyName **ppName,
                                                        DWORD dwFlags)
{
    IAssemblyEnumImpl *asmenum = impl_from_IAssemblyEnum(iface);

    TRACE("(%p, %p, %p, %ld)\n", iface, pvReserved, ppName, dwFlags);

    if (!ppName)
        return E_INVALIDARG;

    if (asmenum->iter >= asmenum->count)
        return S_FALSE;

    *ppName = asmenum->assemblies[asmenum->iter].name;
    IAssemblyName_AddRef(*ppName);

    asmenum->iter++;

    return S_OK;
}

static HRESULT WINAPI IAssemblyEnumImpl_Reset(IAssemblyEnum *iface)
{
    IAssemblyEnumImpl *asmenum = impl_from_IAssemblyEnum(iface);

    TRACE("(%p)\n", iface);

    asmenum->iter = 0;
    return S_OK;
}

static HRESULT WINAPI IAssemblyEnumImpl_Clone(IAssemblyEnum *iface,
                                               IAssemblyEnum **ppEnum)
{
    FIXME("(%p, %p) stub!\n", iface, ppEnum);
    return E_NOTIMPL;
}

static const IAssemblyEnumVtbl AssemblyEnumVtbl = {
    IAssemblyEnumImpl_QueryInterface,
    IAssemblyEnumImpl_AddRef,
    IAssemblyEnumImpl_Release,
    IAssemblyEnumImpl_GetNextAssembly,
    IAssemblyEnumImpl_Reset,
    IAssemblyEnumImpl_Clone
};

static void build_file_mask(IAssemblyName *name, int depth, const WCHAR *path,
                            const WCHAR *prefix, WCHAR *buf)
{
    WCHAR disp[MAX_PATH], version[24]; /* strlen("65535") * 4 + 3 + 1 */
    LPCWSTR verptr, pubkeyptr;
    HRESULT hr;
    DWORD size, major_size, minor_size, build_size, revision_size;
    WORD major, minor, build, revision;
    WCHAR token_str[TOKEN_LENGTH + 1];
    BYTE token[BYTES_PER_TOKEN];

    if (!name)
    {
        if (prefix && depth == 1)
            swprintf(buf, MAX_PATH, L"%s\\%s*", path, prefix);
        else
            swprintf(buf, MAX_PATH, L"%s\\*", path);
        return;
    }
    if (depth == 0)
    {
        size = MAX_PATH;
        *disp = '\0';
        hr = IAssemblyName_GetName(name, &size, disp);
        if (SUCCEEDED(hr))
            swprintf(buf, MAX_PATH, L"%s\\%s", path, disp);
        else
            swprintf(buf, MAX_PATH, L"%s\\*", path);
    }
    else if (depth == 1)
    {
        major_size = sizeof(major);
        IAssemblyName_GetProperty(name, ASM_NAME_MAJOR_VERSION, &major, &major_size);

        minor_size = sizeof(minor);
        IAssemblyName_GetProperty(name, ASM_NAME_MINOR_VERSION, &minor, &minor_size);

        build_size = sizeof(build);
        IAssemblyName_GetProperty(name, ASM_NAME_BUILD_NUMBER, &build, &build_size);

        revision_size = sizeof(revision);
        IAssemblyName_GetProperty(name, ASM_NAME_REVISION_NUMBER, &revision, &revision_size);

        if (!major_size || !minor_size || !build_size || !revision_size) verptr = L"*";
        else
        {
            swprintf(version, ARRAY_SIZE(version), L"%u.%u.%u.%u", major, minor, build, revision);
            verptr = version;
        }

        size = sizeof(token);
        IAssemblyName_GetProperty(name, ASM_NAME_PUBLIC_KEY_TOKEN, token, &size);

        if (!size) pubkeyptr = L"*";
        else
        {
            token_to_str(token, token_str);
            pubkeyptr = token_str;
        }

        if (prefix)
            swprintf(buf, MAX_PATH, L"%s\\%s%s__%s", path, prefix, verptr, pubkeyptr);
        else
            swprintf(buf, MAX_PATH, L"%s\\%s__%s", path, verptr, pubkeyptr);
    }
}

static int __cdecl compare_assembly_names(const void *a, const void *b)
{
    const ASMNAME *asmname1 = a;
    const ASMNAME *asmname2 = b;
    int ret;
    unsigned int i;

    if ((ret = wcsicmp(asmname1->sort_name, asmname2->sort_name)))
        return ret;

    for (i = 0; i < 4; i++)
    {
        if (asmname1->version[i] < asmname2->version[i]) return -1;
        if (asmname1->version[i] > asmname2->version[i]) return 1;
    }

    /* FIXME: compare cultures */

    if ((ret = memcmp(asmname1->token, asmname2->token, BYTES_PER_TOKEN)))
        return ret;

    if (asmname1->order < asmname2->order) return -1;
    if (asmname1->order > asmname2->order) return 1;
    return 0;
}

static HRESULT append_assembly(IAssemblyEnumImpl *asmenum, IAssemblyName *name, const WCHAR *parent)
{
    ASMNAME *entry;
    WCHAR *sort_name;
    DWORD size;
    unsigned int i;

    if (asmenum->count == asmenum->capacity)
    {
        size_t new_cap = asmenum->capacity ? asmenum->capacity * 2 : 32;
        ASMNAME *new_arr = realloc(asmenum->assemblies, new_cap * sizeof(*new_arr));
        if (!new_arr)
            return E_OUTOFMEMORY;
        asmenum->assemblies = new_arr;
        asmenum->capacity = new_cap;
    }

    if (!(sort_name = wcsdup(parent)))
        return E_OUTOFMEMORY;

    entry = &asmenum->assemblies[asmenum->count];
    entry->name = name;
    entry->sort_name = sort_name;
    entry->order = asmenum->count;
    memset(entry->version, 0, sizeof(entry->version));
    memset(entry->token, 0, sizeof(entry->token));

    for (i = 0; i < 4; i++)
    {
        size = sizeof(entry->version[i]);
        IAssemblyName_GetProperty(name, ASM_NAME_MAJOR_VERSION + i, &entry->version[i], &size);
    }
    size = sizeof(entry->token);
    IAssemblyName_GetProperty(name, ASM_NAME_PUBLIC_KEY_TOKEN, entry->token, &size);

    asmenum->count++;
    return S_OK;
}

static HRESULT enum_gac_assemblies(IAssemblyEnumImpl *asmenum, IAssemblyName *name,
                                   int depth, const WCHAR *prefix, const WCHAR *parent, LPWSTR path)
{
    WIN32_FIND_DATAW ffd;
    WCHAR buf[MAX_PATH], disp[MAX_PATH], asmpath[MAX_PATH], local_parent[MAX_PATH], *ptr;
    HANDLE hfind;
    HRESULT hr = S_OK;

    build_file_mask(name, depth, path, prefix, buf);
    hfind = FindFirstFileW(buf, &ffd);
    if (hfind == INVALID_HANDLE_VALUE)
        return S_OK;

    do
    {
        if (!lstrcmpW(ffd.cFileName, L".") || !lstrcmpW(ffd.cFileName, L".."))
            continue;

        if (depth == 0)
        {
            if (name)
                ptr = wcsrchr(buf, '\\') + 1;
            else
                ptr = ffd.cFileName;

            lstrcpynW(local_parent, ptr, ARRAY_SIZE(local_parent));
        }
        else if (depth == 1)
        {
            const WCHAR *token, *version = ffd.cFileName;
            IAssemblyName *asmname;

            swprintf(asmpath, ARRAY_SIZE(asmpath), L"%s\\%s\\%s.dll", path, ffd.cFileName, parent);
            if (!(ptr = wcsstr(ffd.cFileName, L"__")))
                continue;
            *ptr = '\0';
            token = ptr + 2;

            if (prefix)
            {
                unsigned int prefix_len = lstrlenW(prefix);
                if (lstrlenW(ffd.cFileName) >= prefix_len &&
                    !wcsnicmp(ffd.cFileName, prefix, prefix_len))
                    version += prefix_len;
            }
            swprintf(disp, ARRAY_SIZE(disp), L"%s, Version=%s, Culture=neutral, PublicKeyToken=%s", parent, version, token);

            hr = CreateAssemblyNameObject(&asmname, disp, CANOF_PARSE_DISPLAY_NAME, NULL);
            if (FAILED(hr))
                break;

            hr = IAssemblyName_SetPath(asmname, asmpath);
            if (FAILED(hr))
            {
                IAssemblyName_Release(asmname);
                break;
            }

            hr = append_assembly(asmenum, asmname, parent);
            if (FAILED(hr))
            {
                IAssemblyName_Release(asmname);
                break;
            }
            continue;
        }

        swprintf(buf, ARRAY_SIZE(buf), L"%s\\%s", path, ffd.cFileName);
        hr = enum_gac_assemblies(asmenum, name, depth + 1, prefix, depth == 0 ? local_parent : parent, buf);
        if (FAILED(hr))
            break;
    } while (FindNextFileW(hfind, &ffd) != 0);

    FindClose(hfind);
    return hr;
}

static HRESULT enumerate_gac(IAssemblyEnumImpl *asmenum, IAssemblyName *pName)
{
    WCHAR path[MAX_PATH], buf[MAX_PATH];
    SYSTEM_INFO info;
    HRESULT hr;
    DWORD size;

    size = MAX_PATH;
    hr = GetCachePath(ASM_CACHE_ROOT_EX, buf, &size);
    if (FAILED(hr))
        return hr;

    lstrcpyW(path, buf);
    GetNativeSystemInfo(&info);
    if (info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64)
    {
        lstrcpyW(path + size - 1, L"\\GAC_64");
        hr = enum_gac_assemblies(asmenum, pName, 0, L"v4.0_", NULL, path);
        if (FAILED(hr))
            return hr;
    }
    lstrcpyW(path + size - 1, L"\\GAC_32");
    hr = enum_gac_assemblies(asmenum, pName, 0, L"v4.0_", NULL, path);
    if (FAILED(hr))
        return hr;

    lstrcpyW(path + size - 1, L"\\GAC_MSIL");
    hr = enum_gac_assemblies(asmenum, pName, 0, L"v4.0_", NULL, path);
    if (FAILED(hr))
        return hr;

    size = MAX_PATH;
    hr = GetCachePath(ASM_CACHE_ROOT, buf, &size);
    if (FAILED(hr))
        return hr;

    lstrcpyW(path, buf);
    if (info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64)
    {
        lstrcpyW(path + size - 1, L"\\GAC_64");
        hr = enum_gac_assemblies(asmenum, pName, 0, NULL, NULL, path);
        if (FAILED(hr))
            return hr;
    }
    lstrcpyW(path + size - 1, L"\\GAC_32");
    hr = enum_gac_assemblies(asmenum, pName, 0, NULL, NULL, path);
    if (FAILED(hr))
        return hr;

    lstrcpyW(path + size - 1, L"\\GAC_MSIL");
    hr = enum_gac_assemblies(asmenum, pName, 0, NULL, NULL, path);
    if (FAILED(hr))
        return hr;

    lstrcpyW(path + size - 1, L"\\GAC");
    hr = enum_gac_assemblies(asmenum, pName, 0, NULL, NULL, path);
    if (FAILED(hr))
        return hr;

    if (asmenum->count > 1)
        qsort(asmenum->assemblies, asmenum->count, sizeof(ASMNAME), compare_assembly_names);

    return S_OK;
}

/******************************************************************
 *  CreateAssemblyEnum   (FUSION.@)
 */
HRESULT WINAPI CreateAssemblyEnum(IAssemblyEnum **pEnum, IUnknown *pUnkReserved,
                                  IAssemblyName *pName, DWORD dwFlags, LPVOID pvReserved)
{
    IAssemblyEnumImpl *asmenum;
    HRESULT hr;

    TRACE("(%p, %p, %p, %08lx, %p)\n", pEnum, pUnkReserved,
          pName, dwFlags, pvReserved);

    if (!pEnum)
        return E_INVALIDARG;

    if (dwFlags == 0 || dwFlags == ASM_CACHE_ROOT)
        return E_INVALIDARG;

    if (!(asmenum = calloc(1, sizeof(*asmenum)))) return E_OUTOFMEMORY;

    asmenum->IAssemblyEnum_iface.lpVtbl = &AssemblyEnumVtbl;
    asmenum->ref = 1;

    if (dwFlags & ASM_CACHE_GAC)
    {
        hr = enumerate_gac(asmenum, pName);
        if (FAILED(hr))
        {
            free_assemblies(asmenum);
            free(asmenum);
            return hr;
        }
    }

    asmenum->iter = 0;
    *pEnum = &asmenum->IAssemblyEnum_iface;

    return S_OK;
}
