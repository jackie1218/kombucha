/*
 * Implementation of mscoree.dll
 * Microsoft Component Object Runtime Execution Engine
 *
 * Copyright 2006 Paul Chitescu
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

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winnls.h"
#include "winreg.h"
#include "ole2.h"
#include "ocidl.h"
#include "shellapi.h"
#include "strongname.h"

#include "initguid.h"
#include "msxml2.h"
#include "corerror.h"
#include "cor.h"
#include "mscoree.h"
#include "corhdr.h"
#include "cordebug.h"
#include "metahost.h"
#include "fusion.h"
#include "wine/list.h"
#include "mscoree_private.h"
#include "rpcproxy.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL( mscoree );
WINE_DECLARE_DEBUG_CHANNEL(winediag);

struct print_handler_tls
{
    int length;
    char buffer[1018];
};

static DWORD print_tls_index = TLS_OUT_OF_INDEXES;
static DWORD strongname_error_tls_index = TLS_OUT_OF_INDEXES;
static HANDLE executable_heap;
static HMODULE native_mscoreei_mod;
static INIT_ONCE native_mscoreei_once = INIT_ONCE_STATIC_INIT;

static void set_strongname_error(DWORD err)
{
    if (strongname_error_tls_index != TLS_OUT_OF_INDEXES)
        TlsSetValue(strongname_error_tls_index, (void *)(ULONG_PTR)err);
}

typedef HRESULT (*fnCreateInstance)(REFIID riid, LPVOID *ppObj);

char *WtoA(LPCWSTR wstr)
{
    int length;
    char *result;

    length = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL);

    result = malloc(length);

    if (result)
        WideCharToMultiByte(CP_UTF8, 0, wstr, -1, result, length, NULL, NULL);

    return result;
}

static BOOL get_install_root(LPWSTR install_dir)
{
    static const WCHAR dotnet_key[] = {'S','O','F','T','W','A','R','E','\\','M','i','c','r','o','s','o','f','t','\\','.','N','E','T','F','r','a','m','e','w','o','r','k','\\',0};
    static const WCHAR install_root[] = {'I','n','s','t','a','l','l','R','o','o','t',0};

    DWORD len;
    HKEY key;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, dotnet_key, 0, KEY_READ, &key))
        return FALSE;

    len = MAX_PATH * sizeof(WCHAR);
    if (RegQueryValueExW(key, install_root, 0, NULL, (LPBYTE)install_dir, &len))
    {
        RegCloseKey(key);
        return FALSE;
    }
    RegCloseKey(key);

    return TRUE;
}

static BOOL get_mscoreei_path(WCHAR *path, DWORD cch_path)
{
    WCHAR root[MAX_PATH];
    DWORD len;

    if (!get_install_root(root) || !root[0])
    {
        if (!GetWindowsDirectoryW(root, ARRAY_SIZE(root)))
            return FALSE;
        len = lstrlenW(root);
        if (len && root[len - 1] != '\\')
            lstrcatW(root, L"\\");
#ifdef _WIN64
        lstrcatW(root, L"Microsoft.NET\\Framework64\\");
#else
        lstrcatW(root, L"Microsoft.NET\\Framework\\");
#endif
    }
    else
    {
        len = lstrlenW(root);
        if (len && root[len - 1] != '\\')
            lstrcatW(root, L"\\");
    }

    if ((DWORD)lstrlenW(root) + 24 >= cch_path)
        return FALSE;

    lstrcpyW(path, root);
    lstrcatW(path, L"v4.0.30319\\mscoreei.dll");
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static BOOL CALLBACK init_native_mscoreei(INIT_ONCE *once, void *param, void **context)
{
    WCHAR path[MAX_PATH + 64];

    if (get_mscoreei_path(path, ARRAY_SIZE(path)))
    {
        native_mscoreei_mod = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (native_mscoreei_mod)
            TRACE("loaded native mscoreei.dll from %s (%p)\n", debugstr_w(path), native_mscoreei_mod);
        else
            WARN("failed to load native %s (err=%lu)\n", debugstr_w(path), GetLastError());
    }
    return TRUE;
}

HMODULE get_native_mscoreei(void)
{
    InitOnceExecuteOnce(&native_mscoreei_once, init_native_mscoreei, NULL, NULL);
    return native_mscoreei_mod;
}

void *get_mscoreei_proc(const char *name)
{
    HMODULE mod = get_native_mscoreei();
    return mod ? GetProcAddress(mod, name) : NULL;
}

typedef struct mscorecf
{
    IClassFactory    IClassFactory_iface;
    LONG ref;

    fnCreateInstance pfnCreateInstance;

    CLSID clsid;
} mscorecf;

static inline mscorecf *impl_from_IClassFactory( IClassFactory *iface )
{
    return CONTAINING_RECORD(iface, mscorecf, IClassFactory_iface);
}

static HRESULT WINAPI mscorecf_QueryInterface(IClassFactory *iface, REFIID riid, LPVOID *ppobj )
{
    TRACE("%s %p\n", debugstr_guid(riid), ppobj);

    if (IsEqualGUID(riid, &IID_IUnknown) ||
        IsEqualGUID(riid, &IID_IClassFactory))
    {
        IClassFactory_AddRef( iface );
        *ppobj = iface;
        return S_OK;
    }

    ERR("interface %s not implemented\n", debugstr_guid(riid));
    return E_NOINTERFACE;
}

static ULONG WINAPI mscorecf_AddRef(IClassFactory *iface )
{
    mscorecf *This = impl_from_IClassFactory(iface);
    ULONG ref = InterlockedIncrement(&This->ref);

    TRACE("%p ref=%lu\n", This, ref);

    return ref;
}

static ULONG WINAPI mscorecf_Release(IClassFactory *iface )
{
    mscorecf *This = impl_from_IClassFactory(iface);
    ULONG ref = InterlockedDecrement(&This->ref);

    TRACE("%p ref=%lu\n", This, ref);

    if (ref == 0)
    {
        free(This);
    }

    return ref;
}

static HRESULT WINAPI mscorecf_CreateInstance(IClassFactory *iface,LPUNKNOWN pOuter,
                            REFIID riid, LPVOID *ppobj )
{
    mscorecf *This = impl_from_IClassFactory( iface );
    HRESULT hr;
    IUnknown *punk;

    TRACE("%p %s %p\n", pOuter, debugstr_guid(riid), ppobj );

    *ppobj = NULL;

    if (pOuter)
        return CLASS_E_NOAGGREGATION;

    hr = This->pfnCreateInstance( &This->clsid, (LPVOID*) &punk );
    if (SUCCEEDED(hr))
    {
        hr = IUnknown_QueryInterface( punk, riid, ppobj );

        IUnknown_Release( punk );
    }
    else
    {
        WARN("Cannot create an instance object. 0x%08lx\n", hr);
    }
    return hr;
}

static HRESULT WINAPI mscorecf_LockServer(IClassFactory *iface, BOOL dolock)
{
    FIXME("(%p)->(%d),stub!\n",iface,dolock);
    return S_OK;
}

static const struct IClassFactoryVtbl mscorecf_vtbl =
{
    mscorecf_QueryInterface,
    mscorecf_AddRef,
    mscorecf_Release,
    mscorecf_CreateInstance,
    mscorecf_LockServer
};

HRESULT WINAPI CorBindToRuntimeHost(LPCWSTR pwszVersion, LPCWSTR pwszBuildFlavor,
                                    LPCWSTR pwszHostConfigFile, VOID *pReserved,
                                    DWORD startupFlags, REFCLSID rclsid,
                                    REFIID riid, LPVOID *ppv)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCWSTR, LPCWSTR, VOID *, DWORD, REFCLSID, REFIID, LPVOID *);
    HRESULT ret;
    ICLRRuntimeInfo *info;

    TRACE("(%s, %s, %s, %p, %ld, %s, %s, %p)\n", debugstr_w(pwszVersion),
          debugstr_w(pwszBuildFlavor), debugstr_w(pwszHostConfigFile), pReserved,
          startupFlags, debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if ((pfn = get_mscoreei_proc("CorBindToRuntimeHost")))
        return pfn(pwszVersion, pwszBuildFlavor, pwszHostConfigFile, pReserved, startupFlags, rclsid, riid, ppv);

    *ppv = NULL;

    ret = get_runtime_info(NULL, pwszVersion, pwszHostConfigFile, NULL, startupFlags, 0, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        ret = ICLRRuntimeInfo_GetInterface(info, rclsid, riid, ppv);

        ICLRRuntimeInfo_Release(info);
    }

    return ret;
}

void CDECL mono_print_handler_fn(const char *string, INT is_stdout)
{
    struct print_handler_tls *tls = TlsGetValue(print_tls_index);

    if (!tls)
    {
        tls = malloc(sizeof(*tls));
        tls->length = 0;
        TlsSetValue(print_tls_index, tls);
    }

    while (*string)
    {
        int remaining_buffer = sizeof(tls->buffer) - tls->length;
        int length = strlen(string);
        const char *newline = memchr(string, '\n', min(length, remaining_buffer));

        if (newline)
        {
            length = newline - string + 1;
            wine_dbg_printf("%.*s%.*s", tls->length, tls->buffer, length, string);
            tls->length = 0;
            string += length;
        }
        else if (length > remaining_buffer)
        {
            /* this would overflow Wine's debug buffer */
            wine_dbg_printf("%.*s%.*s\n", tls->length, tls->buffer, remaining_buffer, string);
            tls->length = 0;
            string += remaining_buffer;
        }
        else
        {
            memcpy(tls->buffer + tls->length, string, length);
            tls->length += length;
            break;
        }
    }
}

void CDECL mono_log_handler_fn(const char *log_domain, const char *log_level, const char *message, INT fatal, void *user_data)
{
    SIZE_T len = (log_domain ? strlen(log_domain) + 2 : 0) + strlen(message) + strlen("\n") + 1;
    char *msg = calloc(len, sizeof(char));

    if (msg)
    {
        sprintf(msg, "%s%s%s\n", log_domain ? log_domain : "", log_domain ? ": " : "", message);
        mono_print_handler_fn(msg, 0);
    }

    free(msg);
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    TRACE("(%p, %ld, %p)\n", hinstDLL, fdwReason, lpvReserved);

    switch (fdwReason)
    {
    case DLL_PROCESS_ATTACH:
        runtimehost_init();

        print_tls_index = TlsAlloc();

        if (print_tls_index == TLS_OUT_OF_INDEXES)
            return FALSE;

        strongname_error_tls_index = TlsAlloc();
        break;
    case DLL_THREAD_DETACH:
        if (print_tls_index != TLS_OUT_OF_INDEXES)
            free(TlsGetValue(print_tls_index));
        break;
    case DLL_PROCESS_DETACH:
        expect_no_runtimes();
        if (lpvReserved) break; /* process is terminating */
        runtimehost_uninit();
        if (executable_heap)
        {
            HeapDestroy(executable_heap);
            executable_heap = NULL;
        }
        if (strongname_error_tls_index != TLS_OUT_OF_INDEXES)
        {
            TlsFree(strongname_error_tls_index);
            strongname_error_tls_index = TLS_OUT_OF_INDEXES;
        }
        if (print_tls_index != TLS_OUT_OF_INDEXES)
        {
            free(TlsGetValue(print_tls_index));
            TlsFree(print_tls_index);
        }
        break;
    }
    return TRUE;
}

__int32 WINAPI _CorExeMain2(PBYTE ptrMemory, DWORD cntMemory, LPWSTR imageName, LPWSTR loaderName, LPWSTR cmdLine)
{
    __int32 (WINAPI *pfn)(PBYTE, DWORD, LPWSTR, LPWSTR, LPWSTR);
    TRACE("(%p, %lu, %s, %s, %s)\n", ptrMemory, cntMemory, debugstr_w(imageName), debugstr_w(loaderName), debugstr_w(cmdLine));
    if ((pfn = get_mscoreei_proc("_CorExeMain2")))
        return pfn(ptrMemory, cntMemory, imageName, loaderName, cmdLine);
    FIXME("Directly running .NET applications not supported.\n");
    return -1;
}

void WINAPI CorExitProcess(int exitCode)
{
    void (WINAPI *pfn)(int);
    TRACE("(%x)\n", exitCode);
    if ((pfn = get_mscoreei_proc("CorExitProcess")))
    {
        pfn(exitCode);
        return;
    }
    CLRMetaHost_ExitProcess(0, exitCode);
}

VOID WINAPI _CorImageUnloading(PVOID imageBase)
{
    TRACE("(%p): stub\n", imageBase);
}

HRESULT WINAPI _CorValidateImage(PVOID* imageBase, LPCWSTR imageName)
{
    TRACE("(%p, %s): stub\n", imageBase, debugstr_w(imageName));
    return E_FAIL;
}

HRESULT WINAPI GetCORSystemDirectory(LPWSTR pbuffer, DWORD cchBuffer, DWORD *dwLength)
{
    HRESULT (WINAPI *pfn)(LPWSTR, DWORD, DWORD *);
    ICLRRuntimeInfo *info;
    HRESULT ret;

    TRACE("(%p, %ld, %p)!\n", pbuffer, cchBuffer, dwLength);

    if ((pfn = get_mscoreei_proc("GetCORSystemDirectory")))
        return pfn(pbuffer, cchBuffer, dwLength);

    if (!dwLength || !pbuffer)
        return E_POINTER;

    ret = get_runtime_info(NULL, NULL, NULL, NULL, 0, RUNTIME_INFO_UPGRADE_VERSION, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        *dwLength = cchBuffer;
        ret = ICLRRuntimeInfo_GetRuntimeDirectory(info, pbuffer, dwLength);

        ICLRRuntimeInfo_Release(info);
    }

    return ret;
}

HRESULT WINAPI GetCORVersion(LPWSTR pbuffer, DWORD cchBuffer, DWORD *dwLength)
{
    HRESULT (WINAPI *pfn)(LPWSTR, DWORD, DWORD *);
    ICLRRuntimeInfo *info;
    HRESULT ret;

    TRACE("(%p, %ld, %p)!\n", pbuffer, cchBuffer, dwLength);

    if ((pfn = get_mscoreei_proc("GetCORVersion")))
        return pfn(pbuffer, cchBuffer, dwLength);

    if (!dwLength || !pbuffer)
        return E_POINTER;

    ret = get_runtime_info(NULL, NULL, NULL, NULL, 0, RUNTIME_INFO_UPGRADE_VERSION, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        *dwLength = cchBuffer;
        ret = ICLRRuntimeInfo_GetVersionString(info, pbuffer, dwLength);

        ICLRRuntimeInfo_Release(info);
    }

    return ret;
}

HRESULT WINAPI CorIsLatestSvc(int *unk1, int *unk2)
{
    HRESULT (WINAPI *pfn)(int *, int *);
    if ((pfn = get_mscoreei_proc("CorIsLatestSvc")))
        return pfn(unk1, unk2);

    ERR_(winediag)("If this function is called, it is likely the result of a broken .NET installation\n");

    if (!unk1 || !unk2)
        return E_POINTER;

    return S_OK;
}

HRESULT WINAPI CorGetSvc(void *unk)
{
    HRESULT (WINAPI *pfn)(void *);
    if ((pfn = get_mscoreei_proc("CorGetSvc")))
        return pfn(unk);

    ERR_(winediag)("If this function is called, it is likely the result of a broken .NET installation\n");

    return E_NOTIMPL;
}

HRESULT WINAPI GetRequestedRuntimeInfo(LPCWSTR pExe, LPCWSTR pwszVersion, LPCWSTR pConfigurationFile,
    DWORD startupFlags, DWORD runtimeInfoFlags, LPWSTR pDirectory, DWORD dwDirectory, DWORD *dwDirectoryLength,
    LPWSTR pVersion, DWORD cchBuffer, DWORD *dwlength)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCWSTR, LPCWSTR, DWORD, DWORD, LPWSTR, DWORD, DWORD *, LPWSTR, DWORD, DWORD *);
    HRESULT ret;
    ICLRRuntimeInfo *info;
    DWORD length_dummy;

    TRACE("(%s, %s, %s, 0x%08lx, 0x%08lx, %p, 0x%08lx, %p, %p, 0x%08lx, %p)\n", debugstr_w(pExe),
          debugstr_w(pwszVersion), debugstr_w(pConfigurationFile), startupFlags, runtimeInfoFlags, pDirectory,
          dwDirectory, dwDirectoryLength, pVersion, cchBuffer, dwlength);

    if ((pfn = get_mscoreei_proc("GetRequestedRuntimeInfo")))
        return pfn(pExe, pwszVersion, pConfigurationFile, startupFlags, runtimeInfoFlags,
                   pDirectory, dwDirectory, dwDirectoryLength, pVersion, cchBuffer, dwlength);

    if (!dwDirectoryLength) dwDirectoryLength = &length_dummy;

    if (!dwlength) dwlength = &length_dummy;

    ret = get_runtime_info(pExe, pwszVersion, pConfigurationFile, NULL, startupFlags, runtimeInfoFlags, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        *dwlength = cchBuffer;
        ret = ICLRRuntimeInfo_GetVersionString(info, pVersion, dwlength);

        if (SUCCEEDED(ret))
        {
            if(pwszVersion)
                pVersion[0] = pwszVersion[0];

            *dwDirectoryLength = dwDirectory;
            ret = ICLRRuntimeInfo_GetRuntimeDirectory(info, pDirectory, dwDirectoryLength);
        }

        ICLRRuntimeInfo_Release(info);
    }

    return ret;
}

HRESULT WINAPI GetRequestedRuntimeVersion(LPWSTR pExe, LPWSTR pVersion, DWORD cchBuffer, DWORD *dwlength)
{
    HRESULT (WINAPI *pfn)(LPWSTR, LPWSTR, DWORD, DWORD *);
    TRACE("(%s, %p, %ld, %p)\n", debugstr_w(pExe), pVersion, cchBuffer, dwlength);

    if ((pfn = get_mscoreei_proc("GetRequestedRuntimeVersion")))
        return pfn(pExe, pVersion, cchBuffer, dwlength);

    if(!dwlength)
        return E_POINTER;

    return GetRequestedRuntimeInfo(pExe, NULL, NULL, 0, 0, NULL, 0, NULL, pVersion, cchBuffer, dwlength);
}

HRESULT WINAPI GetRealProcAddress(LPCSTR procname, void **ppv)
{
    HRESULT (WINAPI *pfn)(LPCSTR, void **);
    if ((pfn = get_mscoreei_proc("GetRealProcAddress")))
        return pfn(procname, ppv);
    FIXME("(%s, %p)\n", debugstr_a(procname), ppv);
    return CLR_E_SHIM_RUNTIMEEXPORT;
}

HRESULT WINAPI GetFileVersion(LPCWSTR szFilename, LPWSTR szBuffer, DWORD cchBuffer, DWORD *dwLength)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPWSTR, DWORD, DWORD *);
    TRACE("(%s, %p, %ld, %p)\n", debugstr_w(szFilename), szBuffer, cchBuffer, dwLength);

    if ((pfn = get_mscoreei_proc("GetFileVersion")))
        return pfn(szFilename, szBuffer, cchBuffer, dwLength);

    if (!szFilename || !dwLength)
        return E_POINTER;

    *dwLength = cchBuffer;
    return CLRMetaHost_GetVersionFromFile(0, szFilename, szBuffer, dwLength);
}

HRESULT WINAPI LoadLibraryShim( LPCWSTR szDllName, LPCWSTR szVersion, LPVOID pvReserved, HMODULE * phModDll)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCWSTR, LPVOID, HMODULE *);
    HRESULT ret=S_OK;
    WCHAR dll_filename[MAX_PATH];
    WCHAR version[MAX_PATH];
    static const WCHAR default_version[] = {'v','1','.','1','.','4','3','2','2',0};
    static const WCHAR slash[] = {'\\',0};
    DWORD dummy;

    TRACE("(%p %s, %p, %p, %p)\n", szDllName, debugstr_w(szDllName), szVersion, pvReserved, phModDll);

    if ((pfn = get_mscoreei_proc("LoadLibraryShim")))
        return pfn(szDllName, szVersion, pvReserved, phModDll);

    if (!szDllName || !phModDll)
        return E_POINTER;

    if (!get_install_root(dll_filename))
    {
        ERR("error reading registry key for installroot\n");
        dll_filename[0] = 0;
    }
    else
    {
        if (!szVersion)
        {
            ret = GetCORVersion(version, MAX_PATH, &dummy);
            if (SUCCEEDED(ret))
                szVersion = version;
            else
                szVersion = default_version;
        }
        lstrcatW(dll_filename, szVersion);
        lstrcatW(dll_filename, slash);
    }

    lstrcatW(dll_filename, szDllName);

    *phModDll = LoadLibraryW(dll_filename);

    return *phModDll ? S_OK : E_HANDLE;
}

HRESULT WINAPI LockClrVersion(FLockClrVersionCallback hostCallback, FLockClrVersionCallback *pBeginHostSetup, FLockClrVersionCallback *pEndHostSetup)
{
    HRESULT (WINAPI *pfn)(FLockClrVersionCallback, FLockClrVersionCallback *, FLockClrVersionCallback *);
    if ((pfn = get_mscoreei_proc("LockClrVersion")))
        return pfn(hostCallback, pBeginHostSetup, pEndHostSetup);
    FIXME("(%p %p %p): stub\n", hostCallback, pBeginHostSetup, pEndHostSetup);
    return S_OK;
}

HRESULT WINAPI CoInitializeCor(DWORD fFlags)
{
    HRESULT (WINAPI *pfn)(DWORD);
    if ((pfn = get_mscoreei_proc("CoInitializeCor")))
        return pfn(fFlags);
    FIXME("(0x%08lx): stub\n", fFlags);
    return S_OK;
}

HRESULT WINAPI GetAssemblyMDImport(LPCWSTR szFileName, REFIID riid, IUnknown **ppIUnk)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, REFIID, IUnknown **);
    if ((pfn = get_mscoreei_proc("GetAssemblyMDImport")))
        return pfn(szFileName, riid, ppIUnk);
    FIXME("(%p %s, %s, %p): stub\n", szFileName, debugstr_w(szFileName), debugstr_guid(riid), *ppIUnk);
    return ERROR_CALL_NOT_IMPLEMENTED;
}

HRESULT WINAPI GetVersionFromProcess(HANDLE hProcess, LPWSTR pVersion, DWORD cchBuffer, DWORD *dwLength)
{
    HRESULT (WINAPI *pfn)(HANDLE, LPWSTR, DWORD, DWORD *);
    if ((pfn = get_mscoreei_proc("GetVersionFromProcess")))
        return pfn(hProcess, pVersion, cchBuffer, dwLength);
    FIXME("(%p, %p, %ld, %p): stub\n", hProcess, pVersion, cchBuffer, dwLength);
    return E_NOTIMPL;
}

HRESULT WINAPI LoadStringRCEx(LCID culture, UINT resId, LPWSTR pBuffer, int iBufLen, int bQuiet, int* pBufLen)
{
    HRESULT (WINAPI *pfn)(LCID, UINT, LPWSTR, int, int, int *);
    HRESULT res = S_OK;
    if ((pfn = get_mscoreei_proc("LoadStringRCEx")))
        return pfn(culture, resId, pBuffer, iBufLen, bQuiet, pBufLen);
    if ((iBufLen <= 0) || !pBuffer)
        return E_INVALIDARG;
    pBuffer[0] = 0;
    if (resId) {
        FIXME("(%ld, %x, %p, %d, %d, %p): semi-stub\n", culture, resId, pBuffer, iBufLen, bQuiet, pBufLen);
        res = E_NOTIMPL;
    }
    else
        res = E_FAIL;
    if (pBufLen)
        *pBufLen = lstrlenW(pBuffer);
    return res;
}

HRESULT WINAPI LoadStringRC(UINT resId, LPWSTR pBuffer, int iBufLen, int bQuiet)
{
    HRESULT (WINAPI *pfn)(UINT, LPWSTR, int, int);
    if ((pfn = get_mscoreei_proc("LoadStringRC")))
        return pfn(resId, pBuffer, iBufLen, bQuiet);
    return LoadStringRCEx(-1, resId, pBuffer, iBufLen, bQuiet, NULL);
}

HRESULT WINAPI CorBindToRuntimeEx(LPWSTR szVersion, LPWSTR szBuildFlavor, DWORD nflags, REFCLSID rslsid,
                                  REFIID riid, LPVOID *ppv)
{
    HRESULT (WINAPI *pfn)(LPWSTR, LPWSTR, DWORD, REFCLSID, REFIID, LPVOID *);
    HRESULT ret;
    ICLRRuntimeInfo *info;

    TRACE("%s %s %ld %s %s %p\n", debugstr_w(szVersion), debugstr_w(szBuildFlavor), nflags, debugstr_guid( rslsid ),
          debugstr_guid( riid ), ppv);

    if ((pfn = get_mscoreei_proc("CorBindToRuntimeEx")))
        return pfn(szVersion, szBuildFlavor, nflags, rslsid, riid, ppv);

    *ppv = NULL;

    ret = get_runtime_info(NULL, szVersion, NULL, NULL, nflags, RUNTIME_INFO_UPGRADE_VERSION, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        ret = ICLRRuntimeInfo_GetInterface(info, rslsid, riid, ppv);

        ICLRRuntimeInfo_Release(info);
    }

    return ret;
}

HRESULT WINAPI CorBindToCurrentRuntime(LPCWSTR filename, REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, REFCLSID, REFIID, LPVOID *);
    HRESULT ret;
    ICLRRuntimeInfo *info;

    TRACE("(%s, %s, %s, %p)\n", debugstr_w(filename), debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if ((pfn = get_mscoreei_proc("CorBindToCurrentRuntime")))
        return pfn(filename, rclsid, riid, ppv);

    *ppv = NULL;

    ret = get_runtime_info(NULL, NULL, filename, NULL, 0, RUNTIME_INFO_UPGRADE_VERSION, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        ret = ICLRRuntimeInfo_GetInterface(info, rclsid, riid, ppv);

        ICLRRuntimeInfo_Release(info);
    }

    return ret;
}

STDAPI ClrCreateManagedInstance(LPCWSTR pTypeName, REFIID riid, void **ppObject)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, REFIID, void **);
    HRESULT ret;
    ICLRRuntimeInfo *info;
    RuntimeHost *host;
    IUnknown *unk;

    TRACE("(%s,%s,%p)\n", debugstr_w(pTypeName), debugstr_guid(riid), ppObject);

    if ((pfn = get_mscoreei_proc("ClrCreateManagedInstance")))
        return pfn(pTypeName, riid, ppObject);

    /* FIXME: How to determine which runtime version to use? */
    ret = get_runtime_info(NULL, NULL, NULL, NULL, 0, RUNTIME_INFO_UPGRADE_VERSION, TRUE, &info);

    if (SUCCEEDED(ret))
    {
        ret = ICLRRuntimeInfo_GetRuntimeHost(info, &host);

        ICLRRuntimeInfo_Release(info);
    }

    if (SUCCEEDED(ret))
        ret = RuntimeHost_CreateManagedInstance(host, pTypeName, &unk);

    if (SUCCEEDED(ret))
    {
        ret = IUnknown_QueryInterface(unk, riid, ppObject);
        IUnknown_Release(unk);
    }

    return ret;
}

BOOLEAN WINAPI StrongNameSignatureVerification(LPCWSTR filename, DWORD inFlags, DWORD *pOutFlags)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, DWORD, DWORD *);
    if ((pfn = get_mscoreei_proc("StrongNameSignatureVerification")))
        return pfn(filename, inFlags, pOutFlags);
    FIXME("(%s, 0x%lX, %p): stub\n", debugstr_w(filename), inFlags, pOutFlags);
    return FALSE;
}

BOOLEAN WINAPI StrongNameSignatureVerificationEx(LPCWSTR filename, BOOLEAN forceVerification, BOOLEAN *pVerified)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, BOOLEAN, BOOLEAN *);
    if ((pfn = get_mscoreei_proc("StrongNameSignatureVerificationEx")))
        return pfn(filename, forceVerification, pVerified);
    FIXME("(%s, %u, %p): stub\n", debugstr_w(filename), forceVerification, pVerified);
    *pVerified = TRUE;
    return TRUE;
}

BOOLEAN WINAPI StrongNameTokenFromAssembly(LPCWSTR path, BYTE **token, ULONG *size)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, BYTE **, ULONG *);
    if ((pfn = get_mscoreei_proc("StrongNameTokenFromAssembly")))
        return pfn(path, token, size);
    FIXME("(%s, %p, %p): stub\n", debugstr_w(path), token, size);
    return FALSE;
}

HRESULT WINAPI CreateDebuggingInterfaceFromVersion(int nDebugVersion, LPCWSTR version, IUnknown **ppv)
{
    HRESULT (WINAPI *pfn)(int, LPCWSTR, IUnknown **);
    static const WCHAR v2_0[] = {'v','2','.','0','.','5','0','7','2','7',0};
    HRESULT hr = E_FAIL;
    ICLRRuntimeInfo *runtimeinfo;

    if ((pfn = get_mscoreei_proc("CreateDebuggingInterfaceFromVersion")))
        return pfn(nDebugVersion, version, ppv);

    if(nDebugVersion < 1 || nDebugVersion > 4)
        return E_INVALIDARG;

    TRACE("(%d %s, %p): stub\n", nDebugVersion, debugstr_w(version), ppv);

    if(!ppv)
        return E_INVALIDARG;

    *ppv = NULL;

    if(wcscmp(version, v2_0) != 0)
    {
        FIXME("Currently .NET Version '%s' not support.\n", debugstr_w(version));
        return E_INVALIDARG;
    }

    if(nDebugVersion != 3)
        return E_INVALIDARG;

    hr = CLRMetaHost_GetRuntime(0, version, &IID_ICLRRuntimeInfo, (void**)&runtimeinfo);
    if(hr == S_OK)
    {
        hr = ICLRRuntimeInfo_GetInterface(runtimeinfo, &CLSID_CLRDebuggingLegacy, &IID_ICorDebug, (void**)ppv);

        ICLRRuntimeInfo_Release(runtimeinfo);
    }

    if(!*ppv)
        return E_FAIL;

    return hr;
}

HRESULT WINAPI CLRCreateInstance(REFCLSID clsid, REFIID riid, LPVOID *ppInterface)
{
    HRESULT (WINAPI *pfn)(REFCLSID, REFIID, LPVOID *);

    TRACE("(%s,%s,%p)\n", debugstr_guid(clsid), debugstr_guid(riid), ppInterface);

    if ((pfn = get_mscoreei_proc("CLRCreateInstance")))
        return pfn(clsid, riid, ppInterface);

    if (IsEqualGUID(clsid, &CLSID_CLRMetaHost))
        return CLRMetaHost_CreateInstance(riid, ppInterface);
    if (IsEqualGUID(clsid, &CLSID_CLRMetaHostPolicy))
        return CLRMetaHostPolicy_CreateInstance(riid, ppInterface);

    FIXME("not implemented for class %s\n", debugstr_guid(clsid));

    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI CreateInterface(REFCLSID clsid, REFIID riid, LPVOID *ppInterface)
{
    HRESULT (WINAPI *pfn)(REFCLSID, REFIID, LPVOID *);

    TRACE("(%s,%s,%p)\n", debugstr_guid(clsid), debugstr_guid(riid), ppInterface);

    if ((pfn = get_mscoreei_proc("CreateInterface")))
        return pfn(clsid, riid, ppInterface);

    return CLRCreateInstance(clsid, riid, ppInterface);
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv)
{
    HRESULT (WINAPI *pfn)(REFCLSID, REFIID, LPVOID *);
    mscorecf *This;
    HRESULT hr;

    TRACE("(%s, %s, %p): stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if ((pfn = get_mscoreei_proc("DllGetClassObject")))
        return pfn(rclsid, riid, ppv);

    if(!ppv)
        return E_INVALIDARG;

    This = malloc(sizeof(mscorecf));
    if (!This)
        return E_OUTOFMEMORY;

    This->IClassFactory_iface.lpVtbl = &mscorecf_vtbl;
    This->pfnCreateInstance = create_monodata;
    This->ref = 1;
    This->clsid = *rclsid;

    hr = IClassFactory_QueryInterface( &This->IClassFactory_iface, riid, ppv );
    IClassFactory_Release(&This->IClassFactory_iface);

    return hr;
}

static void parse_msi_version_string(const char *version, int *parts)
{
    const char *minor_start, *build_start;

    parts[0] = atoi(version);

    parts[1] = parts[2] = 0;

    minor_start = strchr(version, '.');
    if (minor_start)
    {
        minor_start++;
        parts[1] = atoi(minor_start);

        build_start = strchr(minor_start, '.');
        if (build_start)
            parts[2] = atoi(build_start+1);
    }
}

static int compare_versions(const char *a, const char *b)
{
    int a_parts[3], b_parts[3], i;

    parse_msi_version_string(a, a_parts);
    parse_msi_version_string(b, b_parts);

    for (i=0; i<3; i++)
        if (a_parts[i] != b_parts[i])
            return a_parts[i] - b_parts[i];

    return 0;
}

static BOOL invoke_appwiz(void)
{
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    WCHAR app[MAX_PATH];
    WCHAR *args;
    LONG len;
    BOOL ret;

    static const WCHAR controlW[] = {'\\','c','o','n','t','r','o','l','.','e','x','e',0};
    static const WCHAR argsW[] =
        {' ','a','p','p','w','i','z','.','c','p','l',' ','i','n','s','t','a','l','l','_','m','o','n','o',0};

    len = GetSystemDirectoryW(app, MAX_PATH - ARRAY_SIZE(controlW));
    memcpy(app+len, controlW, sizeof(controlW));

    args = malloc(len * sizeof(WCHAR) + sizeof(controlW) + sizeof(argsW));
    if(!args)
        return FALSE;

    memcpy(args, app, len*sizeof(WCHAR) + sizeof(controlW));
    memcpy(args + len + ARRAY_SIZE(controlW) - 1, argsW, sizeof(argsW));

    TRACE("starting %s\n", debugstr_w(args));

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    ret = CreateProcessW(app, args, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    free(args);
    if (ret) {
        CloseHandle(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        CloseHandle(pi.hProcess);
    }

    return ret;
}

static BOOL get_support_msi(LPCWSTR mono_path, LPWSTR msi_path)
{
    static const WCHAR support_msi_relative[] = {'\\','s','u','p','p','o','r','t','\\','w','i','n','e','m','o','n','o','-','s','u','p','p','o','r','t','.','m','s','i',0};
    UINT (WINAPI *pMsiOpenPackageW)(LPCWSTR,ULONG*);
    UINT (WINAPI *pMsiGetProductPropertyA)(ULONG,LPCSTR,LPSTR,LPDWORD);
    UINT (WINAPI *pMsiCloseHandle)(ULONG);
    HMODULE hmsi = NULL;
    char versionstringbuf[15];
    UINT res;
    DWORD buffer_size;
    ULONG msiproduct;
    BOOL ret=FALSE;

    hmsi = GetModuleHandleA("msi");

    lstrcpyW(msi_path, mono_path);
    lstrcatW(msi_path, support_msi_relative);

    pMsiOpenPackageW = (void*)GetProcAddress(hmsi, "MsiOpenPackageW");

    res = pMsiOpenPackageW(msi_path, &msiproduct);

    if (res == ERROR_SUCCESS)
    {
        buffer_size = sizeof(versionstringbuf);

        pMsiGetProductPropertyA = (void*)GetProcAddress(hmsi, "MsiGetProductPropertyA");

        res = pMsiGetProductPropertyA(msiproduct, "ProductVersion", versionstringbuf, &buffer_size);

        pMsiCloseHandle = (void*)GetProcAddress(hmsi, "MsiCloseHandle");

        pMsiCloseHandle(msiproduct);
    }

    if (res == ERROR_SUCCESS) {
        TRACE("found support msi version %s at %s\n", versionstringbuf, debugstr_w(msi_path));

        if (compare_versions(WINE_MONO_VERSION, versionstringbuf) <= 0)
        {
            ret = TRUE;
        }
    }

    return ret;
}

static BOOL install_wine_mono(void)
{
    BOOL is_wow64 = FALSE;
    HMODULE hmsi = NULL;
    HRESULT initresult = E_FAIL;
    UINT (WINAPI *pMsiEnumRelatedProductsA)(LPCSTR,DWORD,DWORD,LPSTR);
    UINT (WINAPI *pMsiGetProductInfoA)(LPCSTR,LPCSTR,LPSTR,DWORD*);
    UINT (WINAPI *pMsiInstallProductW)(LPCWSTR,LPCWSTR);
    char versionstringbuf[15];
    char productcodebuf[39];
    UINT res;
    DWORD buffer_size;
    BOOL ret;
    WCHAR mono_path[MAX_PATH];
    WCHAR support_msi_path[MAX_PATH];

    static const char* mono_upgrade_code = "{DE624609-C6B5-486A-9274-EF0B854F6BC5}";

    IsWow64Process(GetCurrentProcess(), &is_wow64);

    if (is_wow64)
    {
        TRACE("not installing mono in wow64 process\n");
        return TRUE;
    }

    TRACE("searching for mono runtime\n");

    if (!get_mono_path(mono_path, FALSE))
    {
        TRACE("mono runtime not found\n");
        return invoke_appwiz();
    }

    TRACE("mono runtime is at %s\n", debugstr_w(mono_path));

    hmsi = LoadLibraryA("msi");

    if (!hmsi)
    {
        ERR("couldn't load msi.dll\n");
        return FALSE;
    }

    pMsiEnumRelatedProductsA = (void*)GetProcAddress(hmsi, "MsiEnumRelatedProductsA");

    res = pMsiEnumRelatedProductsA(mono_upgrade_code, 0, 0, productcodebuf);

    if (res == ERROR_SUCCESS)
    {
        pMsiGetProductInfoA = (void*)GetProcAddress(hmsi, "MsiGetProductInfoA");

        buffer_size = sizeof(versionstringbuf);

        res = pMsiGetProductInfoA(productcodebuf, "VersionString", versionstringbuf, &buffer_size);
    }
    else if (res != ERROR_NO_MORE_ITEMS)
    {
        ERR("MsiEnumRelatedProducts failed, err=%u\n", res);
    }

    if (res == ERROR_SUCCESS)
    {
        TRACE("found installed support package %s\n", versionstringbuf);

        if (compare_versions(WINE_MONO_VERSION, versionstringbuf) <= 0)
        {
            TRACE("support package is at least %s, quitting\n", WINE_MONO_VERSION);
            ret = TRUE;
            goto end;
        }
    }

    initresult = CoInitialize(NULL);

    ret = get_support_msi(mono_path, support_msi_path);
    if (!ret)
    {
        /* Try looking outside c:\windows\mono */
        ret = (get_mono_path(mono_path, TRUE) &&
            get_support_msi(mono_path, support_msi_path));
    }

    if (ret)
    {
        TRACE("installing support msi\n");

        pMsiInstallProductW = (void*)GetProcAddress(hmsi, "MsiInstallProductW");

        res = pMsiInstallProductW(support_msi_path, NULL);

        if (res == ERROR_SUCCESS)
        {
            ret = TRUE;
            goto end;
        }
        else
            ERR("MsiInstallProduct failed, err=%i\n", res);
    }

    ret = invoke_appwiz();

end:
    if (hmsi)
        FreeLibrary(hmsi);
    if (SUCCEEDED(initresult))
        CoUninitialize();
    return ret;
}

HRESULT WINAPI DllRegisterServer(void)
{
    WCHAR path[MAX_PATH + 64];

    if (!get_mscoreei_path(path, ARRAY_SIZE(path)))
        install_wine_mono();

    return __wine_register_resources();
}

HRESULT WINAPI DllUnregisterServer(void)
{
    return __wine_unregister_resources();
}

void WINAPI CoEEShutDownCOM(void)
{
    void (WINAPI *pfn)(void);
    if ((pfn = get_mscoreei_proc("CoEEShutDownCOM")))
    {
        pfn();
        return;
    }
    FIXME("stub.\n");
}

INT WINAPI ND_RU1( const void *ptr, INT offset )
{
    return *((const BYTE *)ptr + offset);
}

INT WINAPI ND_RI2( const void *ptr, INT offset )
{
    return *(const SHORT *)((const BYTE *)ptr + offset);
}

INT WINAPI ND_RI4( const void *ptr, INT offset )
{
    return *(const INT *)((const BYTE *)ptr + offset);
}

INT64 WINAPI ND_RI8( const void *ptr, INT offset )
{
    return *(const INT64 *)((const BYTE *)ptr + offset);
}

void WINAPI ND_WU1( void *ptr, INT offset, BYTE val )
{
    *((BYTE *)ptr + offset) = val;
}

void WINAPI ND_WI2( void *ptr, INT offset, SHORT val )
{
    *(SHORT *)((BYTE *)ptr + offset) = val;
}

void WINAPI ND_WI4( void *ptr, INT offset, INT val )
{
    *(INT *)((BYTE *)ptr + offset) = val;
}

void WINAPI ND_WI8( void *ptr, INT offset, INT64 val )
{
    *(INT64 *)((BYTE *)ptr + offset) = val;
}

void WINAPI ND_CopyObjDst( const void *src, void *dst, INT offset, INT size )
{
    memcpy( (BYTE *)dst + offset, src, size );
}

void WINAPI ND_CopyObjSrc( const void *src, INT offset, void *dst, INT size )
{
    memcpy( dst, (const BYTE *)src + offset, size );
}

HRESULT WINAPI InitErrors(DWORD flags)
{
    HRESULT (WINAPI *pfn)(DWORD);
    TRACE("(%#lx)\n", flags);
    if ((pfn = get_mscoreei_proc("InitErrors")))
        return pfn(flags);
    return S_OK;
}

HRESULT CDECL PostError(HRESULT hr, ...)
{
    TRACE("(%#lx, ...)\n", hr);
    return hr;
}

void WINAPI InitSSAutoEnterThread(void)
{
    void (WINAPI *pfn)(void);
    TRACE("()\n");
    if ((pfn = get_mscoreei_proc("InitSSAutoEnterThread")))
        pfn();
}

void WINAPI UpdateError(void)
{
    void (WINAPI *pfn)(void);
    TRACE("()\n");
    if ((pfn = get_mscoreei_proc("UpdateError")))
        pfn();
}

HRESULT WINAPI ReOpenMetaDataWithMemory(void *unk, const void *data, ULONG size)
{
    HRESULT (WINAPI *pfn)(void *, const void *, ULONG);
    if ((pfn = get_mscoreei_proc("ReOpenMetaDataWithMemory")))
        return pfn(unk, data, size);
    FIXME("(%p, %p, %lu): stub\n", unk, data, size);
    return E_NOTIMPL;
}

HRESULT WINAPI ReOpenMetaDataWithMemoryEx(void *unk, const void *data, ULONG size, DWORD flags)
{
    HRESULT (WINAPI *pfn)(void *, const void *, ULONG, DWORD);
    if ((pfn = get_mscoreei_proc("ReOpenMetaDataWithMemoryEx")))
        return pfn(unk, data, size, flags);
    FIXME("(%p, %p, %lu, %#lx): stub\n", unk, data, size, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI mscoree_ord24(REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(REFIID, void **);
    HMODULE mod = get_native_mscoreei();

    TRACE("(%s, %p)\n", debugstr_guid(riid), ppv);

    if (mod && (pfn = (void *)GetProcAddress(mod, MAKEINTRESOURCEA(24))))
        return pfn(riid, ppv);

    FIXME("(%s, %p): stub\n", debugstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CallFunctionShim(LPCWSTR dll_name, LPCSTR func_name, void *arg1, void *arg2,
                                LPCWSTR version, void *reserved)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCSTR, void *, void *, LPCWSTR, void *);
    typedef HRESULT (WINAPI *shim_func_t)(void *, void *);
    shim_func_t fn;
    HMODULE mod;
    HRESULT hr;

    TRACE("(%s, %s, %p, %p, %s, %p)\n", debugstr_w(dll_name), debugstr_a(func_name),
          arg1, arg2, debugstr_w(version), reserved);

    if ((pfn = get_mscoreei_proc("CallFunctionShim")))
        return pfn(dll_name, func_name, arg1, arg2, version, reserved);

    if (!dll_name || !func_name)
        return E_POINTER;

    hr = LoadLibraryShim(dll_name, version, reserved, &mod);
    if (FAILED(hr))
        return hr;

    fn = (shim_func_t)GetProcAddress(mod, func_name);
    if (!fn)
        hr = HRESULT_FROM_WIN32(GetLastError());
    else
        hr = fn(arg1, arg2);

    FreeLibrary(mod);
    return hr;
}

DWORD WINAPI OpenCtrs(LPWSTR device_names)
{
    TRACE("(%s)\n", debugstr_w(device_names));
    return ERROR_SUCCESS;
}

DWORD WINAPI CollectCtrs(LPWSTR value_name, void **data, DWORD *total_bytes, DWORD *num_object_types)
{
    TRACE("(%s, %p, %p, %p)\n", debugstr_w(value_name), data, total_bytes, num_object_types);
    if (total_bytes)
        *total_bytes = 0;
    if (num_object_types)
        *num_object_types = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI CloseCtrs(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

HRESULT WINAPI CoInitializeEE(DWORD flags)
{
    HRESULT (WINAPI *pfn)(DWORD);
    TRACE("(%#lx)\n", flags);
    if ((pfn = get_mscoreei_proc("CoInitializeEE")))
        return pfn(flags);
    return S_OK;
}

void WINAPI CoUninitializeCor(void)
{
    void (WINAPI *pfn)(void);
    TRACE("()\n");
    if ((pfn = get_mscoreei_proc("CoUninitializeCor")))
        pfn();
}

void WINAPI CoUninitializeEE(BOOL flags)
{
    void (WINAPI *pfn)(BOOL);
    TRACE("(%d)\n", flags);
    if ((pfn = get_mscoreei_proc("CoUninitializeEE")))
        pfn(flags);
}

HRESULT WINAPI CorBindToRuntime(LPCWSTR version, LPCWSTR build_flavor, REFCLSID rclsid,
                                REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCWSTR, REFCLSID, REFIID, void **);
    TRACE("(%s, %s, %s, %s, %p)\n", debugstr_w(version), debugstr_w(build_flavor),
          debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if ((pfn = get_mscoreei_proc("CorBindToRuntime")))
        return pfn(version, build_flavor, rclsid, riid, ppv);
    return CorBindToRuntimeEx((LPWSTR)version, (LPWSTR)build_flavor, 0, rclsid, riid, ppv);
}

HRESULT WINAPI CorBindToRuntimeByCfg(IStream *cfg_stream, DWORD reserved, DWORD startup_flags,
                                     REFCLSID rclsid, REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(IStream *, DWORD, DWORD, REFCLSID, REFIID, void **);
    ICLRRuntimeInfo *info;
    HRESULT hr;

    TRACE("(%p, %#lx, %#lx, %s, %s, %p)\n", cfg_stream, reserved, startup_flags,
          debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if ((pfn = get_mscoreei_proc("CorBindToRuntimeByCfg")))
        return pfn(cfg_stream, reserved, startup_flags, rclsid, riid, ppv);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    hr = get_runtime_info(NULL, NULL, NULL, cfg_stream, startup_flags, RUNTIME_INFO_UPGRADE_VERSION, TRUE, &info);
    if (SUCCEEDED(hr))
    {
        hr = ICLRRuntimeInfo_GetInterface(info, rclsid, riid, ppv);
        ICLRRuntimeInfo_Release(info);
    }
    return hr;
}

HRESULT WINAPI CorBindToRuntimeByPath(LPCWSTR full_path, BOOL *bind_by_path)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, BOOL *);
    if ((pfn = get_mscoreei_proc("CorBindToRuntimeByPath")))
        return pfn(full_path, bind_by_path);
    FIXME("(%s, %p): stub\n", debugstr_w(full_path), bind_by_path);
    if (bind_by_path)
        *bind_by_path = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI CorBindToRuntimeByPathEx(LPCWSTR full_path, LPCWSTR version, DWORD flags)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCWSTR, DWORD);
    if ((pfn = get_mscoreei_proc("CorBindToRuntimeByPathEx")))
        return pfn(full_path, version, flags);
    FIXME("(%s, %s, %#lx): stub\n", debugstr_w(full_path), debugstr_w(version), flags);
    return E_NOTIMPL;
}

BOOL WINAPI CorDllMainWorker(HINSTANCE hinst, DWORD reason, void *reserved)
{
    BOOL (WINAPI *pfn)(HINSTANCE, DWORD, void *);
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if ((pfn = get_mscoreei_proc("CorDllMainWorker")))
        return pfn(hinst, reason, reserved);
    return _CorDllMain(hinst, reason, reserved);
}

void WINAPI CorMarkThreadInThreadPool(void)
{
    void (WINAPI *pfn)(void);
    TRACE("()\n");
    if ((pfn = get_mscoreei_proc("CorMarkThreadInThreadPool")))
        pfn();
}

HRESULT WINAPI CorTickleSvc(void)
{
    HRESULT (WINAPI *pfn)(void);
    TRACE("()\n");
    if ((pfn = get_mscoreei_proc("CorTickleSvc")))
        return pfn();
    return S_OK;
}

HRESULT WINAPI EEDllGetClassObjectFromClass(REFCLSID rclsid, REFIID riid, void **ppv, void *context)
{
    HRESULT (WINAPI *pfn)(REFCLSID, REFIID, void **, void *);
    TRACE("(%s, %s, %p, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv, context);
    if ((pfn = get_mscoreei_proc("EEDllGetClassObjectFromClass")))
        return pfn(rclsid, riid, ppv, context);
    return DllGetClassObject(rclsid, riid, ppv);
}

HRESULT WINAPI EEDllRegisterServer(LPCWSTR module)
{
    HRESULT (WINAPI *pfn)(LPCWSTR);
    if ((pfn = get_mscoreei_proc("EEDllRegisterServer")))
        return pfn(module);
    FIXME("(%s): stub\n", debugstr_w(module));
    return E_NOTIMPL;
}

HRESULT WINAPI EEDllUnregisterServer(LPCWSTR module)
{
    HRESULT (WINAPI *pfn)(LPCWSTR);
    if ((pfn = get_mscoreei_proc("EEDllUnregisterServer")))
        return pfn(module);
    FIXME("(%s): stub\n", debugstr_w(module));
    return E_NOTIMPL;
}

HRESULT WINAPI GetCLRMetaHost(REFIID riid, void **ppv)
{
    TRACE("(%s, %p)\n", debugstr_guid(riid), ppv);
    if (get_native_mscoreei())
        return CLRCreateInstance(&CLSID_CLRMetaHost, riid, ppv);
    return CLRMetaHost_CreateInstance(riid, ppv);
}

HRESULT WINAPI GetCORRequiredVersion(LPWSTR buffer, DWORD cch_buffer, DWORD *length)
{
    HRESULT (WINAPI *pfn)(LPWSTR, DWORD, DWORD *);
    TRACE("(%p, %lu, %p)\n", buffer, cch_buffer, length);
    if ((pfn = get_mscoreei_proc("GetCORRequiredVersion")))
        return pfn(buffer, cch_buffer, length);
    return GetCORVersion(buffer, cch_buffer, length);
}

HRESULT WINAPI GetCORRootDirectory(LPWSTR buffer, DWORD cch_buffer, DWORD *length)
{
    HRESULT (WINAPI *pfn)(LPWSTR, DWORD, DWORD *);
    WCHAR root[MAX_PATH];
    DWORD needed;

    TRACE("(%p, %lu, %p)\n", buffer, cch_buffer, length);

    if ((pfn = get_mscoreei_proc("GetCORRootDirectory")))
        return pfn(buffer, cch_buffer, length);

    if (!length)
        return E_POINTER;

    if (!get_install_root(root))
        return GetCORSystemDirectory(buffer, cch_buffer, length);

    needed = lstrlenW(root) + 1;
    *length = needed;
    if (!buffer || cch_buffer < needed)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    memcpy(buffer, root, needed * sizeof(WCHAR));
    return S_OK;
}

HRESULT WINAPI GetCompileInfo(void)
{
    FIXME("(): stub\n");
    return E_NOTIMPL;
}

static HRESULT compute_crypto_hash(const BYTE *data, DWORD data_len, unsigned int *hash_alg,
                                   BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HCRYPTPROV prov = 0;
    HCRYPTHASH hash = 0;
    ALG_ID alg = CALG_SHA1;
    DWORD needed = 0, param_len = sizeof(needed);
    HRESULT hr = S_OK;

    if (!hash_len)
        return E_POINTER;

    if (hash_alg && *hash_alg)
        alg = *hash_alg;
    else if (hash_alg)
        *hash_alg = alg;

    if (!CryptAcquireContextW(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
    {
        if (!CryptAcquireContextW(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT))
            return HRESULT_FROM_WIN32(GetLastError());
    }

    if (!CryptCreateHash(prov, alg, 0, 0, &hash))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    if (data_len && !CryptHashData(hash, data, data_len, 0))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    if (!CryptGetHashParam(hash, HP_HASHSIZE, (BYTE *)&needed, &param_len, 0))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    *hash_len = needed;
    if (!hash_out || hash_cap < needed)
    {
        hr = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        goto done;
    }

    if (!CryptGetHashParam(hash, HP_HASHVAL, hash_out, &needed, 0))
        hr = HRESULT_FROM_WIN32(GetLastError());

done:
    if (hash) CryptDestroyHash(hash);
    if (prov) CryptReleaseContext(prov, 0);
    return hr;
}

HRESULT WINAPI GetHashFromBlob(BYTE *blob, DWORD blob_len, unsigned int *hash_alg,
                               BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HRESULT (WINAPI *pfn)(BYTE *, DWORD, unsigned int *, BYTE *, DWORD, DWORD *);
    TRACE("(%p, %lu, %p, %p, %lu, %p)\n", blob, blob_len, hash_alg, hash_out, hash_cap, hash_len);
    if ((pfn = get_mscoreei_proc("GetHashFromBlob")))
        return pfn(blob, blob_len, hash_alg, hash_out, hash_cap, hash_len);
    if (!blob && blob_len)
        return E_POINTER;
    return compute_crypto_hash(blob, blob_len, hash_alg, hash_out, hash_cap, hash_len);
}

HRESULT WINAPI GetHashFromHandle(HANDLE file, unsigned int *hash_alg,
                                 BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HRESULT (WINAPI *pfn)(HANDLE, unsigned int *, BYTE *, DWORD, DWORD *);
    HCRYPTPROV prov = 0;
    HCRYPTHASH hash = 0;
    ALG_ID alg = CALG_SHA1;
    DWORD needed = 0, param_len = sizeof(needed), bytes_read;
    BYTE buf[4096];
    HRESULT hr = S_OK;

    TRACE("(%p, %p, %p, %lu, %p)\n", file, hash_alg, hash_out, hash_cap, hash_len);

    if ((pfn = get_mscoreei_proc("GetHashFromHandle")))
        return pfn(file, hash_alg, hash_out, hash_cap, hash_len);

    if (!hash_len)
        return E_POINTER;
    if (file == INVALID_HANDLE_VALUE || !file)
        return E_HANDLE;

    if (hash_alg && *hash_alg)
        alg = *hash_alg;
    else if (hash_alg)
        *hash_alg = alg;

    if (!CryptAcquireContextW(&prov, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
    {
        if (!CryptAcquireContextW(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT))
            return HRESULT_FROM_WIN32(GetLastError());
    }

    if (!CryptCreateHash(prov, alg, 0, 0, &hash))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    SetFilePointer(file, 0, NULL, FILE_BEGIN);
    while (ReadFile(file, buf, sizeof(buf), &bytes_read, NULL) && bytes_read)
    {
        if (!CryptHashData(hash, buf, bytes_read, 0))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            goto done;
        }
    }

    if (!CryptGetHashParam(hash, HP_HASHSIZE, (BYTE *)&needed, &param_len, 0))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    *hash_len = needed;
    if (!hash_out || hash_cap < needed)
    {
        hr = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        goto done;
    }

    if (!CryptGetHashParam(hash, HP_HASHVAL, hash_out, &needed, 0))
        hr = HRESULT_FROM_WIN32(GetLastError());

done:
    if (hash) CryptDestroyHash(hash);
    if (prov) CryptReleaseContext(prov, 0);
    return hr;
}

HRESULT WINAPI GetHashFromFileW(LPCWSTR path, unsigned int *hash_alg,
                                BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, unsigned int *, BYTE *, DWORD, DWORD *);
    HANDLE file;
    HRESULT hr;

    TRACE("(%s, %p, %p, %lu, %p)\n", debugstr_w(path), hash_alg, hash_out, hash_cap, hash_len);

    if ((pfn = get_mscoreei_proc("GetHashFromFileW")))
        return pfn(path, hash_alg, hash_out, hash_cap, hash_len);

    if (!path || !hash_len)
        return E_POINTER;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    hr = GetHashFromHandle(file, hash_alg, hash_out, hash_cap, hash_len);
    CloseHandle(file);
    return hr;
}

HRESULT WINAPI GetHashFromFile(LPCSTR path, unsigned int *hash_alg,
                               BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HRESULT (WINAPI *pfn)(LPCSTR, unsigned int *, BYTE *, DWORD, DWORD *);
    WCHAR *path_w;
    int len;
    HRESULT hr;

    TRACE("(%s, %p, %p, %lu, %p)\n", debugstr_a(path), hash_alg, hash_out, hash_cap, hash_len);

    if ((pfn = get_mscoreei_proc("GetHashFromFile")))
        return pfn(path, hash_alg, hash_out, hash_cap, hash_len);

    if (!path || !hash_len)
        return E_POINTER;

    len = MultiByteToWideChar(CP_ACP, 0, path, -1, NULL, 0);
    if (!len)
        return HRESULT_FROM_WIN32(GetLastError());

    path_w = malloc(len * sizeof(WCHAR));
    if (!path_w)
        return E_OUTOFMEMORY;

    MultiByteToWideChar(CP_ACP, 0, path, -1, path_w, len);
    hr = GetHashFromFileW(path_w, hash_alg, hash_out, hash_cap, hash_len);
    free(path_w);
    return hr;
}

HRESULT WINAPI GetHashFromAssemblyFileW(LPCWSTR path, unsigned int *hash_alg,
                                        BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, unsigned int *, BYTE *, DWORD, DWORD *);
    TRACE("(%s, %p, %p, %lu, %p)\n", debugstr_w(path), hash_alg, hash_out, hash_cap, hash_len);
    if ((pfn = get_mscoreei_proc("GetHashFromAssemblyFileW")))
        return pfn(path, hash_alg, hash_out, hash_cap, hash_len);
    return GetHashFromFileW(path, hash_alg, hash_out, hash_cap, hash_len);
}

HRESULT WINAPI GetHashFromAssemblyFile(LPCSTR path, unsigned int *hash_alg,
                                       BYTE *hash_out, DWORD hash_cap, DWORD *hash_len)
{
    HRESULT (WINAPI *pfn)(LPCSTR, unsigned int *, BYTE *, DWORD, DWORD *);
    TRACE("(%s, %p, %p, %lu, %p)\n", debugstr_a(path), hash_alg, hash_out, hash_cap, hash_len);
    if ((pfn = get_mscoreei_proc("GetHashFromAssemblyFile")))
        return pfn(path, hash_alg, hash_out, hash_cap, hash_len);
    return GetHashFromFile(path, hash_alg, hash_out, hash_cap, hash_len);
}

HRESULT WINAPI GetHostConfigurationFile(LPWSTR buffer, DWORD *length)
{
    HRESULT (WINAPI *pfn)(LPWSTR, DWORD *);
    TRACE("(%p, %p)\n", buffer, length);
    if ((pfn = get_mscoreei_proc("GetHostConfigurationFile")))
        return pfn(buffer, length);
    if (length)
        *length = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI GetMetaDataInternalInterface(void *data, ULONG size, DWORD flags, REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(void *, ULONG, DWORD, REFIID, void **);
    if ((pfn = get_mscoreei_proc("GetMetaDataInternalInterface")))
        return pfn(data, size, flags, riid, ppv);
    FIXME("(%p, %lu, %#lx, %s, %p): stub\n", data, size, flags, debugstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetMetaDataInternalInterfaceFromPublic(void *pub, REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(void *, REFIID, void **);
    if ((pfn = get_mscoreei_proc("GetMetaDataInternalInterfaceFromPublic")))
        return pfn(pub, riid, ppv);
    FIXME("(%p, %s, %p): stub\n", pub, debugstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetMetaDataPublicInterfaceFromInternal(void *internal, REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(void *, REFIID, void **);
    if ((pfn = get_mscoreei_proc("GetMetaDataPublicInterfaceFromInternal")))
        return pfn(internal, riid, ppv);
    FIXME("(%p, %s, %p): stub\n", internal, debugstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPermissionRequests(LPCWSTR filename, BYTE **minimal, DWORD *minimal_len,
                                     BYTE **optional, DWORD *optional_len,
                                     BYTE **refused, DWORD *refused_len)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, BYTE **, DWORD *, BYTE **, DWORD *, BYTE **, DWORD *);
    if ((pfn = get_mscoreei_proc("GetPermissionRequests")))
        return pfn(filename, minimal, minimal_len, optional, optional_len, refused, refused_len);
    FIXME("(%s, %p, %p, %p, %p, %p, %p): stub\n", debugstr_w(filename),
          minimal, minimal_len, optional, optional_len, refused, refused_len);
    if (minimal) *minimal = NULL;
    if (minimal_len) *minimal_len = 0;
    if (optional) *optional = NULL;
    if (optional_len) *optional_len = 0;
    if (refused) *refused = NULL;
    if (refused_len) *refused_len = 0;
    return E_NOTIMPL;
}

void *WINAPI GetPrivateContextsPerfCounters(void)
{
    TRACE("()\n");
    return NULL;
}

HANDLE WINAPI GetProcessExecutableHeap(void)
{
    HANDLE (WINAPI *pfn)(void);
    HANDLE heap;

    TRACE("()\n");

    if ((pfn = get_mscoreei_proc("GetProcessExecutableHeap")))
        return pfn();

    if (!executable_heap)
    {
        heap = HeapCreate(HEAP_CREATE_ENABLE_EXECUTE, 0, 0);
        if (heap && InterlockedCompareExchangePointer(&executable_heap, heap, NULL))
            HeapDestroy(heap);
    }
    return executable_heap ? executable_heap : GetProcessHeap();
}

HRESULT WINAPI GetRequestedRuntimeVersionForCLSID(REFCLSID rclsid, LPWSTR version, DWORD cch_buffer,
                                                  DWORD *length, DWORD resolution_flags)
{
    HRESULT (WINAPI *pfn)(REFCLSID, LPWSTR, DWORD, DWORD *, DWORD);
    TRACE("(%s, %p, %lu, %p, %#lx)\n", debugstr_guid(rclsid), version, cch_buffer, length, resolution_flags);
    if ((pfn = get_mscoreei_proc("GetRequestedRuntimeVersionForCLSID")))
        return pfn(rclsid, version, cch_buffer, length, resolution_flags);
    return GetCORVersion(version, cch_buffer, length);
}

DWORD WINAPI GetStartupFlags(void)
{
    DWORD (WINAPI *pfn)(void);
    TRACE("()\n");
    if ((pfn = get_mscoreei_proc("GetStartupFlags")))
        return pfn();
    return 0;
}

HRESULT WINAPI GetXMLElement(void *unk, void **out)
{
    HRESULT (WINAPI *pfn)(void *, void **);
    if ((pfn = get_mscoreei_proc("GetXMLElement")))
        return pfn(unk, out);
    FIXME("(%p, %p): stub\n", unk, out);
    if (out)
        *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetXMLElementAttribute(void *unk, LPCWSTR name, LPWSTR buf, DWORD len)
{
    HRESULT (WINAPI *pfn)(void *, LPCWSTR, LPWSTR, DWORD);
    if ((pfn = get_mscoreei_proc("GetXMLElementAttribute")))
        return pfn(unk, name, buf, len);
    FIXME("(%p, %s, %p, %lu): stub\n", unk, debugstr_w(name), buf, len);
    return E_NOTIMPL;
}

HRESULT WINAPI GetXMLObject(void **out)
{
    HRESULT (WINAPI *pfn)(void **);
    if ((pfn = get_mscoreei_proc("GetXMLObject")))
        return pfn(out);
    FIXME("(%p): stub\n", out);
    if (out)
        *out = NULL;
    return E_NOTIMPL;
}

void *WINAPI IEE(void)
{
    void *(WINAPI *pfn)(void);
    if ((pfn = get_mscoreei_proc("IEE")))
        return pfn();
    FIXME("(): stub\n");
    return NULL;
}

HRESULT WINAPI LoadLibraryWithPolicyShim(LPCWSTR dll_name, LPCWSTR version, BOOL safe_mode, HMODULE *mod)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, LPCWSTR, BOOL, HMODULE *);
    TRACE("(%s, %s, %d, %p)\n", debugstr_w(dll_name), debugstr_w(version), safe_mode, mod);
    if ((pfn = get_mscoreei_proc("LoadLibraryWithPolicyShim")))
        return pfn(dll_name, version, safe_mode, mod);
    return LoadLibraryShim(dll_name, version, NULL, mod);
}

void WINAPI LogHelp_LogAssert(LPCSTR file, int line, LPCSTR expr)
{
    WARN("CLR assert failed at %s:%d: %s\n", debugstr_a(file), line, debugstr_a(expr));
}

BOOL WINAPI LogHelp_NoGuiOnAssert(void)
{
    TRACE("()\n");
    return TRUE;
}

void WINAPI LogHelp_TerminateOnAssert(void)
{
    TRACE("()\n");
}

HRESULT WINAPI MetaDataGetDispenser(REFCLSID rclsid, REFIID riid, void **ppv)
{
    HRESULT (WINAPI *pfn)(REFCLSID, REFIID, void **);
    IUnknown *unk;
    HRESULT hr;

    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if ((pfn = get_mscoreei_proc("MetaDataGetDispenser")))
        return pfn(rclsid, riid, ppv);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    hr = MetaDataDispenser_CreateInstance(&unk);
    if (SUCCEEDED(hr))
    {
        hr = IUnknown_QueryInterface(unk, riid, ppv);
        IUnknown_Release(unk);
    }
    return hr;
}

HRESULT WINAPI RunDll32ShimW(HWND hwnd, HINSTANCE hinst, LPCWSTR cmdline, int cmdshow)
{
    HRESULT (WINAPI *pfn)(HWND, HINSTANCE, LPCWSTR, int);
    if ((pfn = get_mscoreei_proc("RunDll32ShimW")))
        return pfn(hwnd, hinst, cmdline, cmdshow);
    FIXME("(%p, %p, %s, %d): stub\n", hwnd, hinst, debugstr_w(cmdline), cmdshow);
    return E_NOTIMPL;
}

HRESULT WINAPI RuntimeOpenImage(LPCWSTR filename, HANDLE *image)
{
    HRESULT (WINAPI *pfn)(LPCWSTR, HANDLE *);
    if ((pfn = get_mscoreei_proc("RuntimeOpenImage")))
        return pfn(filename, image);
    FIXME("(%s, %p): stub\n", debugstr_w(filename), image);
    if (image)
        *image = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RuntimeOSHandle(HANDLE image, HMODULE *module)
{
    HRESULT (WINAPI *pfn)(HANDLE, HMODULE *);
    if ((pfn = get_mscoreei_proc("RuntimeOSHandle")))
        return pfn(image, module);
    FIXME("(%p, %p): stub\n", image, module);
    if (module)
        *module = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RuntimeReleaseHandle(HANDLE image)
{
    HRESULT (WINAPI *pfn)(HANDLE);
    if ((pfn = get_mscoreei_proc("RuntimeReleaseHandle")))
        return pfn(image);
    FIXME("(%p): stub\n", image);
    return S_OK;
}

BOOLEAN WINAPI StrongNameCompareAssemblies(LPCWSTR assembly1, LPCWSTR assembly2, DWORD *result)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, LPCWSTR, DWORD *);
    if ((pfn = get_mscoreei_proc("StrongNameCompareAssemblies")))
        return pfn(assembly1, assembly2, result);
    FIXME("(%s, %s, %p): stub\n", debugstr_w(assembly1), debugstr_w(assembly2), result);
    if (result)
        *result = 0;
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

DWORD WINAPI StrongNameErrorInfo(void)
{
    DWORD (WINAPI *pfn)(void);
    if ((pfn = get_mscoreei_proc("StrongNameErrorInfo")))
        return pfn();
    if (strongname_error_tls_index == TLS_OUT_OF_INDEXES)
        return S_OK;
    return (DWORD)(ULONG_PTR)TlsGetValue(strongname_error_tls_index);
}

void WINAPI StrongNameFreeBuffer(BYTE *memory)
{
    void (WINAPI *pfn)(BYTE *);
    TRACE("(%p)\n", memory);
    if ((pfn = get_mscoreei_proc("StrongNameFreeBuffer")))
    {
        pfn(memory);
        return;
    }
    free(memory);
}

BOOLEAN WINAPI StrongNameGetBlob(LPCWSTR filepath, BYTE *blob, DWORD *blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, BYTE *, DWORD *);
    if ((pfn = get_mscoreei_proc("StrongNameGetBlob")))
        return pfn(filepath, blob, blob_len);
    FIXME("(%s, %p, %p): stub\n", debugstr_w(filepath), blob, blob_len);
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameGetBlobFromImage(BYTE *base, DWORD length, BYTE *blob, DWORD *blob_len)
{
    BOOLEAN (WINAPI *pfn)(BYTE *, DWORD, BYTE *, DWORD *);
    if ((pfn = get_mscoreei_proc("StrongNameGetBlobFromImage")))
        return pfn(base, length, blob, blob_len);
    FIXME("(%p, %lu, %p, %p): stub\n", base, length, blob, blob_len);
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameGetPublicKey(LPCWSTR key_container, BYTE *key_blob, ULONG key_blob_len,
                                      BYTE **public_key_blob, ULONG *public_key_blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, BYTE *, ULONG, BYTE **, ULONG *);
    if ((pfn = get_mscoreei_proc("StrongNameGetPublicKey")))
        return pfn(key_container, key_blob, key_blob_len, public_key_blob, public_key_blob_len);
    FIXME("(%s, %p, %lu, %p, %p): stub\n", debugstr_w(key_container), key_blob, key_blob_len,
          public_key_blob, public_key_blob_len);
    if (public_key_blob) *public_key_blob = NULL;
    if (public_key_blob_len) *public_key_blob_len = 0;
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameHashSize(ULONG hash_alg, DWORD *size)
{
    BOOLEAN (WINAPI *pfn)(ULONG, DWORD *);
    TRACE("(%#lx, %p)\n", hash_alg, size);
    if ((pfn = get_mscoreei_proc("StrongNameHashSize")))
        return pfn(hash_alg, size);

    if (!size)
    {
        set_strongname_error(E_POINTER);
        return FALSE;
    }

    switch (hash_alg)
    {
    case 0:
    case CALG_SHA1:
        *size = 20;
        break;
    case CALG_MD5:
        *size = 16;
        break;
    case CALG_SHA_256:
        *size = 32;
        break;
    case CALG_SHA_384:
        *size = 48;
        break;
    case CALG_SHA_512:
        *size = 64;
        break;
    default:
        set_strongname_error(E_INVALIDARG);
        return FALSE;
    }

    set_strongname_error(S_OK);
    return TRUE;
}

BOOLEAN WINAPI StrongNameKeyDelete(LPCWSTR key_container)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR);
    if ((pfn = get_mscoreei_proc("StrongNameKeyDelete")))
        return pfn(key_container);
    FIXME("(%s): stub\n", debugstr_w(key_container));
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameKeyGenEx(LPCWSTR key_container, DWORD flags, DWORD key_size,
                                  BYTE **key_blob, ULONG *key_blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, DWORD, DWORD, BYTE **, ULONG *);
    if ((pfn = get_mscoreei_proc("StrongNameKeyGenEx")))
        return pfn(key_container, flags, key_size, key_blob, key_blob_len);
    FIXME("(%s, %#lx, %lu, %p, %p): stub\n", debugstr_w(key_container), flags, key_size,
          key_blob, key_blob_len);
    if (key_blob) *key_blob = NULL;
    if (key_blob_len) *key_blob_len = 0;
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameKeyGen(LPCWSTR key_container, DWORD flags, BYTE **key_blob, ULONG *key_blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, DWORD, BYTE **, ULONG *);
    if ((pfn = get_mscoreei_proc("StrongNameKeyGen")))
        return pfn(key_container, flags, key_blob, key_blob_len);
    return StrongNameKeyGenEx(key_container, flags, 1024, key_blob, key_blob_len);
}

BOOLEAN WINAPI StrongNameKeyInstall(LPCWSTR key_container, BYTE *key_blob, ULONG key_blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, BYTE *, ULONG);
    if ((pfn = get_mscoreei_proc("StrongNameKeyInstall")))
        return pfn(key_container, key_blob, key_blob_len);
    FIXME("(%s, %p, %lu): stub\n", debugstr_w(key_container), key_blob, key_blob_len);
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameSignatureGenerationEx(LPCWSTR filepath, LPCWSTR key_container,
                                               BYTE *key_blob, ULONG key_blob_len,
                                               BYTE **sig_blob, ULONG *sig_blob_len, DWORD flags)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, LPCWSTR, BYTE *, ULONG, BYTE **, ULONG *, DWORD);
    if ((pfn = get_mscoreei_proc("StrongNameSignatureGenerationEx")))
        return pfn(filepath, key_container, key_blob, key_blob_len, sig_blob, sig_blob_len, flags);
    FIXME("(%s, %s, %p, %lu, %p, %p, %#lx): stub\n", debugstr_w(filepath), debugstr_w(key_container),
          key_blob, key_blob_len, sig_blob, sig_blob_len, flags);
    if (sig_blob) *sig_blob = NULL;
    if (sig_blob_len) *sig_blob_len = 0;
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameSignatureGeneration(LPCWSTR filepath, LPCWSTR key_container,
                                             BYTE *key_blob, ULONG key_blob_len,
                                             BYTE **sig_blob, ULONG *sig_blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, LPCWSTR, BYTE *, ULONG, BYTE **, ULONG *);
    if ((pfn = get_mscoreei_proc("StrongNameSignatureGeneration")))
        return pfn(filepath, key_container, key_blob, key_blob_len, sig_blob, sig_blob_len);
    return StrongNameSignatureGenerationEx(filepath, key_container, key_blob, key_blob_len,
                                           sig_blob, sig_blob_len, 0);
}

BOOLEAN WINAPI StrongNameSignatureSize(BYTE *public_key_blob, ULONG public_key_blob_len, DWORD *size)
{
    BOOLEAN (WINAPI *pfn)(BYTE *, ULONG, DWORD *);
    TRACE("(%p, %lu, %p)\n", public_key_blob, public_key_blob_len, size);
    if ((pfn = get_mscoreei_proc("StrongNameSignatureSize")))
        return pfn(public_key_blob, public_key_blob_len, size);

    if (!public_key_blob || !size)
    {
        set_strongname_error(E_POINTER);
        return FALSE;
    }

    if (public_key_blob_len < 12 + sizeof(PUBLICKEYSTRUC) + sizeof(RSAPUBKEY))
    {
        set_strongname_error(E_INVALIDARG);
        return FALSE;
    }

    {
        const RSAPUBKEY *rsa = (const RSAPUBKEY *)(public_key_blob + 12 + sizeof(PUBLICKEYSTRUC));
        *size = rsa->bitlen / 8;
    }
    set_strongname_error(S_OK);
    return TRUE;
}

BOOLEAN WINAPI StrongNameSignatureVerificationFromImage(BYTE *base, DWORD length, DWORD in_flags, DWORD *out_flags)
{
    BOOLEAN (WINAPI *pfn)(BYTE *, DWORD, DWORD, DWORD *);
    if ((pfn = get_mscoreei_proc("StrongNameSignatureVerificationFromImage")))
        return pfn(base, length, in_flags, out_flags);
    FIXME("(%p, %lu, %#lx, %p): stub\n", base, length, in_flags, out_flags);
    if (out_flags)
        *out_flags = 0;
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameTokenFromAssemblyEx(LPCWSTR filepath, BYTE **token, ULONG *token_len,
                                             BYTE **public_key_blob, ULONG *public_key_blob_len)
{
    BOOLEAN (WINAPI *pfn)(LPCWSTR, BYTE **, ULONG *, BYTE **, ULONG *);
    if ((pfn = get_mscoreei_proc("StrongNameTokenFromAssemblyEx")))
        return pfn(filepath, token, token_len, public_key_blob, public_key_blob_len);
    FIXME("(%s, %p, %p, %p, %p): stub\n", debugstr_w(filepath), token, token_len,
          public_key_blob, public_key_blob_len);
    if (token) *token = NULL;
    if (token_len) *token_len = 0;
    if (public_key_blob) *public_key_blob = NULL;
    if (public_key_blob_len) *public_key_blob_len = 0;
    set_strongname_error(E_NOTIMPL);
    return FALSE;
}

BOOLEAN WINAPI StrongNameTokenFromPublicKey(BYTE *public_key_blob, ULONG public_key_blob_len,
                                            BYTE **token, ULONG *token_len)
{
    BOOLEAN (WINAPI *pfn)(BYTE *, ULONG, BYTE **, ULONG *);
    BYTE sha1[20];
    unsigned int alg = CALG_SHA1;
    DWORD hash_len = sizeof(sha1);
    BYTE *out;
    HRESULT hr;
    int i;

    TRACE("(%p, %lu, %p, %p)\n", public_key_blob, public_key_blob_len, token, token_len);

    if ((pfn = get_mscoreei_proc("StrongNameTokenFromPublicKey")))
        return pfn(public_key_blob, public_key_blob_len, token, token_len);

    if (!public_key_blob || !token || !token_len)
    {
        set_strongname_error(E_POINTER);
        return FALSE;
    }

    hr = compute_crypto_hash(public_key_blob, public_key_blob_len, &alg, sha1, sizeof(sha1), &hash_len);
    if (FAILED(hr) || hash_len < 8)
    {
        set_strongname_error(FAILED(hr) ? hr : E_FAIL);
        return FALSE;
    }

    out = malloc(8);
    if (!out)
    {
        set_strongname_error(E_OUTOFMEMORY);
        return FALSE;
    }

    for (i = 0; i < 8; i++)
        out[i] = sha1[hash_len - 1 - i];

    *token = out;
    *token_len = 8;
    set_strongname_error(S_OK);
    return TRUE;
}

HRESULT WINAPI TranslateSecurityAttributes(void *sec_attr, BYTE *orig_blob, DWORD orig_len,
                                           BYTE **translated, DWORD *translated_len, DWORD *flags)
{
    HRESULT (WINAPI *pfn)(void *, BYTE *, DWORD, BYTE **, DWORD *, DWORD *);
    if ((pfn = get_mscoreei_proc("TranslateSecurityAttributes")))
        return pfn(sec_attr, orig_blob, orig_len, translated, translated_len, flags);
    FIXME("(%p, %p, %lu, %p, %p, %p): stub\n", sec_attr, orig_blob, orig_len,
          translated, translated_len, flags);
    if (translated) *translated = NULL;
    if (translated_len) *translated_len = 0;
    if (flags) *flags = 0;
    return E_NOTIMPL;
}
