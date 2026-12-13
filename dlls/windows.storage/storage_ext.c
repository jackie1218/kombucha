/*
 * Additional Windows.Storage Win11 APIs (Global accessors, Path/String/Stream/Shell helpers)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "objbase.h"
#include "shlobj.h"
#include "shlwapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(storage);

/* =========================================================================
 * Hand-crafted clean-room utility implementations
 * ========================================================================= */

LPWSTR WINAPIV ConvertStrings(UINT count, ...)
{
    va_list ap;
    UINT i;
    size_t total = 1;
    WCHAR *buf, *p;

    va_start(ap, count);
    for (i = 0; i < count; i++)
    {
        const WCHAR *s = va_arg(ap, const WCHAR *);
        if (s)
            total += lstrlenW(s) + 1;
    }
    va_end(ap);

    buf = LocalAlloc(LPTR, total * sizeof(WCHAR));
    if (!buf)
        return NULL;

    p = buf;
    va_start(ap, count);
    for (i = 0; i < count; i++)
    {
        const WCHAR *s = va_arg(ap, const WCHAR *);
        if (s)
        {
            size_t len = lstrlenW(s) + 1;
            memcpy(p, s, len * sizeof(WCHAR));
            p += len;
        }
    }
    va_end(ap);
    *p = 0;
    return buf;
}

int WINAPI Int64ToString(INT64 val, LPWSTR buf, UINT cch, BOOL use_fmt,
        const NUMBERFMTW *fmt, DWORD flags)
{
    WCHAR tmp[64];

    if (!buf || !cch)
        return 0;

    swprintf(tmp, ARRAY_SIZE(tmp), L"%I64d", val);
    if (use_fmt)
        return GetNumberFormatW(LOCALE_USER_DEFAULT, flags, tmp, fmt, buf, cch);

    lstrcpynW(buf, tmp, cch);
    return lstrlenW(buf) + 1;
}

int WINAPI LargeIntegerToString(const LARGE_INTEGER *val, LPWSTR buf, UINT cch, BOOL use_fmt,
        const NUMBERFMTW *fmt, DWORD flags)
{
    if (!val)
        return 0;
    return Int64ToString(val->QuadPart, buf, cch, use_fmt, fmt, flags);
}

LPWSTR WINAPI AddCommas(DWORD value, LPWSTR buf, UINT cch)
{
    NUMBERFMTW fmt;
    WCHAR tmp[32], dec[4] = L".", thou[4] = L",";

    if (!buf || !cch)
        return buf;

    swprintf(tmp, ARRAY_SIZE(tmp), L"%lu", value);
    memset(&fmt, 0, sizeof(fmt));
    fmt.NumDigits = 0;
    fmt.LeadingZero = 1;
    fmt.Grouping = 3;
    fmt.lpDecimalSep = dec;
    fmt.lpThousandSep = thou;
    fmt.NegativeOrder = 1;

    if (!GetNumberFormatW(LOCALE_USER_DEFAULT, 0, tmp, &fmt, buf, cch))
        lstrcpynW(buf, tmp, cch);
    return buf;
}

LPWSTR WINAPI AddCommasExportW(DWORD value, LPWSTR buf)
{
    return AddCommas(value, buf, 0x8fff);
}

LPWSTR WINAPI ShortSizeFormatExportW(DWORD value, LPWSTR buf)
{
    return StrFormatByteSizeW((LONGLONG)value, buf, 64);
}

BOOL WINAPI EnableAndShowWindow(HWND hwnd, BOOL show)
{
    TRACE("(%p, %d)\n", hwnd, show);
    return TRUE;
}

DWORD WINAPI GetCurrentSessionId(void)
{
    DWORD session_id = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session_id);
    return session_id;
}

BOOL WINAPI GetFileSizeOnDisk(LPCWSTR path, ULARGE_INTEGER *size)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;

    if (!size)
        return FALSE;
    size->QuadPart = 0;
    if (!path || !GetFileAttributesExW(path, GetFileExInfoStandard, &fad))
        return FALSE;

    size->LowPart = fad.nFileSizeLow;
    size->HighPart = fad.nFileSizeHigh;
    return TRUE;
}

HRESULT WINAPI GetFindDataForPath(LPCWSTR path, BOOL allow_wild, WIN32_FIND_DATAW *wfd)
{
    HANDLE h;

    if (!path || !wfd)
        return E_INVALIDARG;
    memset(wfd, 0, sizeof(*wfd));
    h = FindFirstFileW(path, wfd);
    if (h == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());
    FindClose(h);
    return S_OK;
}

HRESULT WINAPI GetFindDataFromFileInformationByHandle(HANDLE file, LPCWSTR name, WIN32_FIND_DATAW *wfd)
{
    BY_HANDLE_FILE_INFORMATION info;

    if (!wfd)
        return E_INVALIDARG;
    memset(wfd, 0, sizeof(*wfd));
    if (!GetFileInformationByHandle(file, &info))
        return HRESULT_FROM_WIN32(GetLastError());

    wfd->dwFileAttributes = info.dwFileAttributes;
    wfd->ftCreationTime = info.ftCreationTime;
    wfd->ftLastAccessTime = info.ftLastAccessTime;
    wfd->ftLastWriteTime = info.ftLastWriteTime;
    wfd->nFileSizeHigh = info.nFileSizeHigh;
    wfd->nFileSizeLow = info.nFileSizeLow;
    if (name)
        lstrcpynW(wfd->cFileName, PathFindFileNameW(name), MAX_PATH);
    return S_OK;
}

BOOL WINAPI IsNullTime(const FILETIME *ft)
{
    return !ft || (ft->dwLowDateTime == 0 && ft->dwHighDateTime == 0);
}

BOOL WINAPI IsValidIDList(LPCITEMIDLIST pidl)
{
    return pidl != NULL;
}

BOOL WINAPI IsValidIDListObject(IUnknown *unk)
{
    return unk != NULL;
}

UINT WINAPI ILStreamSize(LPCITEMIDLIST pidl)
{
    return pidl ? ILGetSize(pidl) : 0;
}

BOOL WINAPI PathIsLnk(LPCWSTR path)
{
    const WCHAR *ext;
    if (!path)
        return FALSE;
    ext = PathFindExtensionW(path);
    return ext && !lstrcmpiW(ext, L".lnk");
}

BOOL WINAPI PathIsWild(LPCWSTR path)
{
    if (!path)
        return FALSE;
    return StrPBrkW(path, L"*?") != NULL;
}

BOOL WINAPI PathIsBinaryExe(LPCWSTR path)
{
    DWORD type = 0;
    return path && GetBinaryTypeW(path, &type);
}

BOOL WINAPI PathIsSystemDrive(LPCWSTR path)
{
    WCHAR sysdir[MAX_PATH];
    if (!path || !GetSystemDirectoryW(sysdir, ARRAY_SIZE(sysdir)))
        return FALSE;
    return PathGetDriveNumberW(path) == PathGetDriveNumberW(sysdir);
}

BOOL WINAPI PathIsTemporaryA(LPCSTR path)
{
    char tmp[MAX_PATH];
    DWORD len;
    if (!path)
        return FALSE;
    len = GetTempPathA(ARRAY_SIZE(tmp), tmp);
    if (!len)
        return FALSE;
    return StrCmpNIA(path, tmp, len) == 0;
}

BOOL WINAPI PathIsEqualOrSubFolder(LPCWSTR parent, LPCWSTR child)
{
    int len;
    if (!parent || !child)
        return FALSE;
    len = lstrlenW(parent);
    while (len > 0 && parent[len - 1] == '\\')
        len--;
    if (CompareStringOrdinal(parent, len, child, len, TRUE) != CSTR_EQUAL)
        return FALSE;
    return child[len] == 0 || child[len] == '\\';
}

BOOL WINAPI PathFileExistsForUniqueName(LPCWSTR path)
{
    return path && PathFileExistsW(path);
}

HRESULT WINAPI PathComposeWithArgs(LPWSTR path, LPWSTR args)
{
    if (!path)
        return E_INVALIDARG;
    if (args && *args)
    {
        PathQuoteSpacesW(path);
        lstrcatW(path, L" ");
        lstrcatW(path, args);
    }
    return S_OK;
}

HRESULT WINAPI PathSeperateArgs(LPCWSTR input, LPWSTR args, UINT cch_args, BOOL *has_args)
{
    LPCWSTR p;
    if (has_args) *has_args = FALSE;
    if (args && cch_args) args[0] = 0;
    if (!input) return E_INVALIDARG;
    p = PathGetArgsW(input);
    if (p && *p)
    {
        if (args && cch_args) lstrcpynW(args, p, cch_args);
        if (has_args) *has_args = TRUE;
    }
    return S_OK;
}

HRESULT WINAPI SplitFileNameAndExtension(LPCWSTR filename, DWORD flags, LPWSTR base, UINT cch_base,
        LPCWSTR *ext_out)
{
    LPCWSTR ext;
    size_t base_len;

    if (ext_out) *ext_out = NULL;
    if (base && cch_base) base[0] = 0;
    if (!filename) return E_INVALIDARG;

    ext = PathFindExtensionW(filename);
    base_len = (size_t)(ext - filename);
    if (base && cch_base)
    {
        if (base_len >= cch_base) base_len = cch_base - 1;
        memcpy(base, filename, base_len * sizeof(WCHAR));
        base[base_len] = 0;
    }
    if (ext_out) *ext_out = ext;
    return S_OK;
}

DWORD WINAPI SHGetCompressedFileSizeW(LPCWSTR path, LPDWORD high)
{
    return GetCompressedFileSizeW(path, high);
}

HRESULT WINAPI SHGetPathFromIDListAlloc(PCIDLIST_ABSOLUTE pidl, LPWSTR *path, DWORD flags)
{
    WCHAR buf[MAX_PATH];
    size_t len;

    if (!path)
        return E_POINTER;
    *path = NULL;
    if (!pidl || !SHGetPathFromIDListW(pidl, buf))
        return E_FAIL;

    len = (lstrlenW(buf) + 1) * sizeof(WCHAR);
    *path = CoTaskMemAlloc(len);
    if (!*path)
        return E_OUTOFMEMORY;
    memcpy(*path, buf, len);
    return S_OK;
}

HRESULT WINAPI STORAGE_SHGetDesktopFolderWorker(IShellFolder **ppshf)
{
    return SHGetDesktopFolder(ppshf);
}

HRESULT WINAPI Stream_ReadStringW(IStream *stream, LPWSTR buf, UINT cch)
{
    ULONG len = 0, read = 0;
    HRESULT hr;

    if (!stream || !buf || !cch)
        return E_INVALIDARG;
    buf[0] = 0;
    hr = IStream_Read(stream, &len, sizeof(len), &read);
    if (FAILED(hr) || read != sizeof(len))
        return FAILED(hr) ? hr : E_FAIL;
    if (len >= cch)
        return E_OUTOFMEMORY;
    if (len)
    {
        hr = IStream_Read(stream, buf, len * sizeof(WCHAR), &read);
        if (FAILED(hr))
            return hr;
    }
    buf[len] = 0;
    return S_OK;
}

HRESULT WINAPI Stream_ReadStringCoAllocW(IStream *stream, UINT max_cch, LPWSTR *out)
{
    ULONG len = 0, read = 0;
    WCHAR *buf;
    HRESULT hr;

    if (!stream || !out)
        return E_INVALIDARG;
    *out = NULL;
    hr = IStream_Read(stream, &len, sizeof(len), &read);
    if (FAILED(hr) || read != sizeof(len))
        return FAILED(hr) ? hr : E_FAIL;
    if (max_cch && len > max_cch)
        return E_INVALIDARG;
    buf = CoTaskMemAlloc((len + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    if (len)
    {
        hr = IStream_Read(stream, buf, len * sizeof(WCHAR), &read);
        if (FAILED(hr))
        {
            CoTaskMemFree(buf);
            return hr;
        }
    }
    buf[len] = 0;
    *out = buf;
    return S_OK;
}

HRESULT WINAPI Stream_WriteStringW(IStream *stream, LPCWSTR str)
{
    ULONG len, written = 0;
    HRESULT hr;

    if (!stream)
        return E_INVALIDARG;
    len = str ? lstrlenW(str) : 0;
    hr = IStream_Write(stream, &len, sizeof(len), &written);
    if (FAILED(hr))
        return hr;
    if (len)
        hr = IStream_Write(stream, str, len * sizeof(WCHAR), &written);
    return hr;
}

HRESULT WINAPI RegGetValueString(HKEY key, LPCWSTR subkey, LPCWSTR value, LPWSTR out, DWORD cch)
{
    DWORD cb = cch * sizeof(WCHAR);
    LSTATUS st;

    if (!out || !cch)
        return E_INVALIDARG;
    out[0] = 0;
    st = RegGetValueW(key, subkey, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, NULL, out, &cb);
    return HRESULT_FROM_WIN32(st);
}

int WINAPI _ustrcmp(const WCHAR *a, const WCHAR *b, BOOL case_insensitive)
{
    if (!a && !b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    return case_insensitive ? lstrcmpiW(a, b) : lstrcmpW(a, b);
}

DWORD WINAPI _CalculateHashKey(LPCWSTR str, UINT cch)
{
    DWORD hash = 0;
    UINT i;
    if (!str)
        return 0;
    for (i = 0; i < cch && str[i]; i++)
        hash = hash * 31 + str[i];
    return hash;
}

HRESULT WINAPI SHKnownFolderFromCSIDL(int csidl, KNOWNFOLDERID *kf_id)
{
    if (!kf_id)
        return E_INVALIDARG;
    memset(kf_id, 0, sizeof(*kf_id));
    switch (csidl & ~CSIDL_FLAG_MASK)
    {
    case CSIDL_DESKTOP: *kf_id = FOLDERID_Desktop; return S_OK;
    case CSIDL_PROGRAMS: *kf_id = FOLDERID_Programs; return S_OK;
    case CSIDL_PERSONAL: *kf_id = FOLDERID_Documents; return S_OK;
    case CSIDL_FAVORITES: *kf_id = FOLDERID_Favorites; return S_OK;
    case CSIDL_STARTUP: *kf_id = FOLDERID_Startup; return S_OK;
    case CSIDL_RECENT: *kf_id = FOLDERID_Recent; return S_OK;
    case CSIDL_SENDTO: *kf_id = FOLDERID_SendTo; return S_OK;
    case CSIDL_STARTMENU: *kf_id = FOLDERID_StartMenu; return S_OK;
    case CSIDL_MYMUSIC: *kf_id = FOLDERID_Music; return S_OK;
    case CSIDL_MYVIDEO: *kf_id = FOLDERID_Videos; return S_OK;
    case CSIDL_DESKTOPDIRECTORY: *kf_id = FOLDERID_Desktop; return S_OK;
    case CSIDL_APPDATA: *kf_id = FOLDERID_RoamingAppData; return S_OK;
    case CSIDL_LOCAL_APPDATA: *kf_id = FOLDERID_LocalAppData; return S_OK;
    case CSIDL_WINDOWS: *kf_id = FOLDERID_Windows; return S_OK;
    case CSIDL_SYSTEM: *kf_id = FOLDERID_System; return S_OK;
    case CSIDL_PROGRAM_FILES: *kf_id = FOLDERID_ProgramFiles; return S_OK;
    case CSIDL_MYPICTURES: *kf_id = FOLDERID_Pictures; return S_OK;
    case CSIDL_PROFILE: *kf_id = FOLDERID_Profile; return S_OK;
    case CSIDL_PROGRAM_FILES_COMMON: *kf_id = FOLDERID_ProgramFilesCommon; return S_OK;
    case CSIDL_COMMON_APPDATA: *kf_id = FOLDERID_ProgramData; return S_OK;
    default: return E_INVALIDARG;
    }
}

HRESULT WINAPI SHKnownFolderToCSIDL(REFKNOWNFOLDERID kf_id, int *csidl)
{
    if (!kf_id || !csidl)
        return E_INVALIDARG;
    if (IsEqualGUID(kf_id, &FOLDERID_Desktop)) { *csidl = CSIDL_DESKTOPDIRECTORY; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_Documents)) { *csidl = CSIDL_PERSONAL; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_RoamingAppData)) { *csidl = CSIDL_APPDATA; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_LocalAppData)) { *csidl = CSIDL_LOCAL_APPDATA; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_Windows)) { *csidl = CSIDL_WINDOWS; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_System)) { *csidl = CSIDL_SYSTEM; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_ProgramFiles)) { *csidl = CSIDL_PROGRAM_FILES; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_ProgramData)) { *csidl = CSIDL_COMMON_APPDATA; return S_OK; }
    if (IsEqualGUID(kf_id, &FOLDERID_Profile)) { *csidl = CSIDL_PROFILE; return S_OK; }
    return E_INVALIDARG;
}

static DWORD g_thread_flags_tls = TLS_OUT_OF_INDEXES;

HRESULT WINAPI GetThreadFlags(DWORD mask, DWORD *flags)
{
    DWORD val;
    if (!flags) return E_INVALIDARG;
    val = (g_thread_flags_tls != TLS_OUT_OF_INDEXES) ? (DWORD)(ULONG_PTR)TlsGetValue(g_thread_flags_tls) : 0;
    *flags = val & mask;
    return S_OK;
}

HRESULT WINAPI SetThreadFlags(DWORD mask, DWORD flags)
{
    DWORD val;
    if (g_thread_flags_tls == TLS_OUT_OF_INDEXES)
    {
        DWORD idx = TlsAlloc();
        if (idx == TLS_OUT_OF_INDEXES) return E_OUTOFMEMORY;
        if (InterlockedCompareExchange((LONG *)&g_thread_flags_tls, (LONG)idx, (LONG)TLS_OUT_OF_INDEXES) != (LONG)TLS_OUT_OF_INDEXES)
            TlsFree(idx);
    }
    val = (DWORD)(ULONG_PTR)TlsGetValue(g_thread_flags_tls);
    val = (val & ~mask) | (flags & mask);
    TlsSetValue(g_thread_flags_tls, (void *)(ULONG_PTR)val);
    return S_OK;
}

void * WINAPI CreateHashItemTable(UINT buckets, UINT extra)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(void *) * 4);
}

void WINAPI DestroyHashItemTable(void *table)
{
    if (table) HeapFree(GetProcessHeap(), 0, table);
}

const WCHAR * WINAPI AddHashItem(void *table, LPCWSTR str)
{
    return str;
}

const WCHAR * WINAPI FindHashItem(void *table, LPCWSTR str)
{
    return NULL;
}

const WCHAR * WINAPI DeleteHashItem(void *table, LPCWSTR str)
{
    return NULL;
}

/* =========================================================================
 * Global_WindowsStorage_* shared state accessors
 * ========================================================================= */

static ULONG_PTR g_MaxIcons[4];
void * WINAPI Global_WindowsStorage_MaxIcons(void) { return &g_MaxIcons; }

static ULONG_PTR g_Untyped_FileClassSRWLock[16];
void * WINAPI Global_WindowsStorage_Untyped_FileClassSRWLock(void) { return &g_Untyped_FileClassSRWLock; }

static ULONG_PTR g_Untyped_MountPoint[4];
void * WINAPI Global_WindowsStorage_Untyped_MountPoint(void) { return &g_Untyped_MountPoint; }

static ULONG_PTR g_Untyped_pFileClassCacheTable[4];
void * WINAPI Global_WindowsStorage_Untyped_pFileClassCacheTable(void) { return &g_Untyped_pFileClassCacheTable; }

static ULONG_PTR g_Untyped_pFileHanderMap[4];
void * WINAPI Global_WindowsStorage_Untyped_pFileHanderMap(void) { return &g_Untyped_pFileHanderMap; }

static ULONG_PTR g_Untyped_rgshil[4];
void * WINAPI Global_WindowsStorage_Untyped_rgshil(void) { return &g_Untyped_rgshil; }

static ULONG_PTR g_afNotRedirected[4];
void * WINAPI Global_WindowsStorage_afNotRedirected(void) { return &g_afNotRedirected; }

static ULONG_PTR g_ccIcon[4];
void * WINAPI Global_WindowsStorage_ccIcon(void) { return &g_ccIcon; }

static ULONG_PTR g_csIconCache[16];
void * WINAPI Global_WindowsStorage_csIconCache(void) { return &g_csIconCache; }

static ULONG_PTR g_csSCN[16];
void * WINAPI Global_WindowsStorage_csSCN(void) { return &g_csSCN; }

static ULONG_PTR g_dwThreadBindCtx[4];
void * WINAPI Global_WindowsStorage_dwThreadBindCtx(void) { return &g_dwThreadBindCtx; }

static ULONG_PTR g_dwThreadInitializing[4];
void * WINAPI Global_WindowsStorage_dwThreadInitializing(void) { return &g_dwThreadInitializing; }

static ULONG_PTR g_esServerMode[4];
void * WINAPI Global_WindowsStorage_esServerMode(void) { return &g_esServerMode; }

static ULONG_PTR g_fEndInitialized[4];
void * WINAPI Global_WindowsStorage_fEndInitialized(void) { return &g_fEndInitialized; }

static ULONG_PTR g_fIconCacheHasBeenSuccessfullyCreated[4];
void * WINAPI Global_WindowsStorage_fIconCacheHasBeenSuccessfullyCreated(void) { return &g_fIconCacheHasBeenSuccessfullyCreated; }

static ULONG_PTR g_fIconCacheIsValid[4];
void * WINAPI Global_WindowsStorage_fIconCacheIsValid(void) { return &g_fIconCacheIsValid; }

static ULONG_PTR g_fNeedsInitBroadcast[4];
void * WINAPI Global_WindowsStorage_fNeedsInitBroadcast(void) { return &g_fNeedsInitBroadcast; }

static ULONG_PTR g_hwndSCN[4];
void * WINAPI Global_WindowsStorage_hwndSCN(void) { return &g_hwndSCN; }

static ULONG_PTR g_iLastSysIcon[4];
void * WINAPI Global_WindowsStorage_iLastSysIcon(void) { return &g_iLastSysIcon; }

static ULONG_PTR g_iLastSystemColorDepth[4];
void * WINAPI Global_WindowsStorage_iLastSystemColorDepth(void) { return &g_iLastSystemColorDepth; }

static ULONG_PTR g_iUseLinkPrefix[4];
void * WINAPI Global_WindowsStorage_iUseLinkPrefix(void) { return &g_iUseLinkPrefix; }

static ULONG_PTR g_lProcessClassCount[4];
void * WINAPI Global_WindowsStorage_lProcessClassCount(void) { return &g_lProcessClassCount; }

static ULONG_PTR g_lrFlags[4];
void * WINAPI Global_WindowsStorage_lrFlags(void) { return &g_lrFlags; }

static ULONG_PTR g_nImageManagerVersion[4];
void * WINAPI Global_WindowsStorage_nImageManagerVersion(void) { return &g_nImageManagerVersion; }

static ULONG_PTR g_tlsChangeClientProxy[4];
void * WINAPI Global_WindowsStorage_tlsChangeClientProxy(void) { return &g_tlsChangeClientProxy; }

static ULONG_PTR g_tlsIconCache[4];
void * WINAPI Global_WindowsStorage_tlsIconCache(void) { return &g_tlsIconCache; }

static ULONG_PTR g_tlsThreadFlags[4];
void * WINAPI Global_WindowsStorage_tlsThreadFlags(void) { return &g_tlsThreadFlags; }

static ULONG_PTR g_ulNextID[4];
void * WINAPI Global_WindowsStorage_ulNextID(void) { return &g_ulNextID; }


/* =========================================================================
 * Remaining Windows.Storage COM factory / shell / storage APIs
 * ========================================================================= */

HRESULT WINAPI ApplyProviderSettings(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI AssocShouldProcessUseAppToAppLaunching(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI BrokerAppSiloShellItemsForApplicationUserModelId(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BrokerAppSiloShellItemsForPackageFamilyName(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CCachedShellItem_CreateInstance(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CCollectionFactory_CreateInstance(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8, void *a9, void *a10)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CDesktopFolder_CreateInstanceWithBindContext(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFSFolder_AdjustForSlowColumn(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFSFolder_CreateFolder(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFSFolder_IsCommonItem(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFileOperationRecorder_CreateInstance(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFreeThreadedItemContainer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CMruLongList_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI CPrivateProfileCache_Save(void)
{
    TRACE("()\n");
    
}

HRESULT WINAPI CRegFolder_CreateAndInit(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CRegFolder_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CShellItemArrayAsCollection_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CShellItemArrayAsVirtualizedObjectArray_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CShellItemArrayWithCommonParent_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CShellItemArray_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CShellItem_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CTaskAddDoc_Create(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CViewSettings_CreateInstance(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI CheckSmartScreenWithAltFile(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI CopyDefaultLibrariesFromGroupPolicy(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateExtrinsicPropertyStore(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateItemArrayFromItemStore(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateItemArrayFromObjectArray(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateLocalizationDesktopIni(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateSortColumnArray(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageItemFromShellItem(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageProviderPropertyStore(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateVolatilePropertyStore(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CustomStatePropertyDescription_CreateWithItemPropertyStore(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CustomStatePropertyDescription_CreateWithStateIdentifier(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI DataAccessCaches_InvalidateForLibrary(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI DeserializeTextToLink(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI DetermineFolderDestinationParentAppID(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI EnumShellItemsFromEnumFullIdList(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GatherProviderSettings(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetCachedFileUpdateInformation(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetCommandProviderForFolderType(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetFileUndoText(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetInfoForFileInUse(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetRegDataDrivenCommand(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetRegDataDrivenCommandWithAssociation(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetSelectionStateFromItemArray(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetSystemPersistedStorageItemListForUser(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetUserChoiceForUrl(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GrantPathAccess_FullTrustCaller_ForPackage(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GrantWorkingDirectoryAccess_FullTrustCaller_ForPackage(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI HideExtension(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsLibraryCreatedByPolicy(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsLibraryPolicyEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsNameListedUnderKey(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI NeverProvidedByJunction(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI PathContainedByManifestedKnownFolder_FullTrustCaller_ForPackage(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI QueryStorageAccess_FullTrustCaller_ForPackage(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI QueryStorageAccess_FullTrustCaller_ForToken(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RebaseOnDriveLetter(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RebaseOnVolumeID(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RegisterChangeNotifications(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI RegistryVerbs_GetHandlerMultiSelectModel(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateAssocHandler(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateItemWithParentAndChildId(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateShellItemArrayWithFolderParent(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHFileOperationWithAdditionalFlags(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetKnownFolderIDList_Internal(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHPrepareKnownFoldersCommon(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHPrepareKnownFoldersUser(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHSysErrorMessageBox(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_AddItemToRecentDocs(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_AddNewFolderToFrequentPlaces(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_CEnumFiles_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_CStatusProvider_CreateInstance(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_CStorageItem_GetValidatedStorageItem(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_ClearDestinationsForAllApps(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_CreateSortColumnArrayFromListDesc(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_CreateStorageItemFromShellItem_FullTrustCaller_ForPackage_WithProcessHandleAndSecondaryStreamName(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_FillResultWithNullForKeys(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_GetShellItemFromStorageItem(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_MakeDestinationItem(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_PathIsEqualOrSubFolderOfKnownFolders(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_SHAddToRecentDocsEx(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_SHConfirmOperation(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_SHGetPathFromMsUri(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI STORAGE_SHValidateMSUri(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SendNotificationsForLibraryItem(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SerializeLinkToText(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI StateRepoVerbsCache_Destroy(void)
{
    TRACE("()\n");
    
}

HRESULT WINAPI StateRepoVerbsCache_GetContextMenuVerbs(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI StateRepoVerbsCache_RebuildCacheAsync(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI StorageItemHelpers_IsSupportedRemovablePath(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI Storage_Internal_GetAccessListForPackage(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI UnregisterChangeNotifications(void *a1)
{
    TRACE("()\n");
    
}

void WINAPI _CleanRecentDocs(void)
{
    TRACE("()\n");
    
}

HRESULT WINAPI _PredictReasonableImpact(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI AllowRecycleBinOnVolume(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI App_IsLFNAware(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI AssocCreateListForClasses(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AssocCreateStateRepoElement(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AssocGetPropListForExt(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI AssocKeyFromElement(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BuildName(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI BuildUniqueLinkName(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CAlphabeticalCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CApplyPropertiesUndoUnit_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CCategorizerFactory_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CCategoryProvider_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CCategoryProvider_CreateWithParams(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CDriveSizeCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CDriveTypeCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFSTransfer_CreateInstance(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFilterEventSink_CreateInstance(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFolderExtractImage_Create(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFolderInfoTip_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFolderShortcut_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CFreeSpaceCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CINIPropSetStg_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CItemHandlerCache_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CItemSetOperations_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CItemStoreFilter_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CItemStore_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CPercentCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CPinnedPeopleList_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CRatingsCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CSecurityEditor_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CSidResolver_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CSizeCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CTaskEnumHKCR_Create(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CTimeCategorizer_CreateInstance(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI CheckElevatedPermissionToShellItem(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI CheckWinIniForAssocs(void)
{
    TRACE("()\n");
    return FALSE;
}

INT_PTR WINAPI CountFiles(void *a1)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI CreateDisplayNameRemapTransferSource(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateFileMetadataCache(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateInfoTipFromItem(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateItemFromLink(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateLinkFromItem(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateLinkToPidl(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateShellItemArrayFromAliasNamespaces(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI CreateStorageHandlerViaMoniker(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI DeleteItemsInDataObject(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI DoesBoundedItemArrayMatchAQS(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI DragQueryInfo(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI DrawTransparentBackground(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI EnsureRecycleBinLocation(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI EnumShellItemsFromUnknown(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI FileIconInitIfNeeded(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI FilterOnAttributes(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI FreeIconList(void *a1, void *a2)
{
    TRACE("()\n");
    
}

void WINAPI FreeThreadIconCache(void)
{
    TRACE("()\n");
    
}

HRESULT WINAPI GetCachedIniForFolder(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetDefaultMaxCapacity(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI GetDragImageMsg(void)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI GetFileDescription(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetFolderString(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetFolderType(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetIconLocationFromExt(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetMonitorRects(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetMsgPos(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI GetPrimaryMonitor(void)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI GetRecreatableRecycleBinLocation(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetRecycleBinKey(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetRecycleBinLocation(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetRecycleBinPath(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetSelectionFromSite(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetShellClassInfo(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetShellClassInfoInfoTip(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetShellIconLocation(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetShellIconLocationCommaIndex(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetShellIconLocationParts(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetShellItemsAsTextHGLOBAL(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetStartIndexFromUniqueNameTemplate(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetStockIcon(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetStockIconIndexAndSystemIL(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetStringsFromFormat(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

int WINAPI GetSystemImageListBitDepth(void)
{
    TRACE("()\n");
    return 32;
}

HRESULT WINAPI GetTargetFromMergedFolderIDList(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetTargetItemFromMergedFolderIDList(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetTargetItemFromMergedFolderItem(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetThreadIconCache(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI GetThumbnailCutoffFromType(void *a1)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI GetVolumeGUIDFromVolumeName(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GetVolumeMountPath(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI GoModal(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI HIDA_ILClone(void *a1, void *a2)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI HrLoadString(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ICI2ICIX(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ICIX2SEI(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI IItemCategorizer_SetCategories(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ILCreateFromPathEx(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ILIsParentByPath(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI IUnknown_GetFolderTargetIDList(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI IUnknown_ResolveItem(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI ImageList_GetMirrored(void *a1, void *a2)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI ImageList_MirroredDraw(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI InitDeletedItem(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    
}

HRESULT WINAPI Install_AdvancedShellSettings(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI InvokeFolderPidl(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI IsBlockedFromOpenWithBrowse(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsDelegateRegId(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsDesktopBandWindow(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsElevationRequired(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsExplorerBrowser(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsExplorerModeBrowser(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsFolderPicker(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsIconResourcePath(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsImmersivePicker(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsImmersiveUICaller(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsLUAEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsNonEnumPolicySet(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsOtherProcessAnExplorer(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsPathOwnedByCurrentUser(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsProgramAccessEnabled(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsQueryCancelAutoplay(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsRecycleBinIconEmpty(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsRecycleBinKnownFolder(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsRemovableDevicePath(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsShell32IconStock(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsTSPerfFlagEnabled(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsUnderKnownFolder(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI IsWindowInProcess(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI ItemIsSystemDrive(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI LoadNameTemplate(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI LookupFileClassAdorner(void *a1)
{
    TRACE("()\n");
    return 0;
}

INT_PTR WINAPI LookupFileClassTypeOverlay(void *a1)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI MapIDListToIconILIndex(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI MenuCharMatch(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ParsePrinterName(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ParsePrinterNameEx(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI PathGetMountPointFromPath(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI PathGetPathDisplayName(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI PathIsEqualOrSubFolderOfKnownFolders(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI PathIsExeStub(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI PathIsOneOf(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI PathIsShortcut(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI PathIsShortcutToProgram(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI PathQualifyDef(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI QueryCancelAutoPlayMsg(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI QueryNewMaxIcons(void)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI RegGetFirstShotQISearch(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ReplaceSearchIDListScope(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI ResetFileClassIcon(void *a1)
{
    TRACE("()\n");
    
}

HRESULT WINAPI ResolveShortNameCollisions(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SFVCB_OnAddPropertyPages(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHAddDefaultProperties(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHAddIconsToCache(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHBindToObjectByName(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHBindToObjectWithMode(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHBindWithFolder2Shim(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCopyStreamWithProgress(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateDataObjectFromShellItemsOrFolder(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateDelegatingTransfer(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateFilterFromFullText(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateInfotipControl(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHCreateStdEnumFmtEtcEx(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHExtCoCreateInstanceString(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHExtCoCreateLocalServerLowIL(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHFileOperationEx(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHFindComputer(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetAssocKeys(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetAssocKeysForIDList(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetAttributesRequiringElevationFromDataObject(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetCategorizer(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetComputerDisplayName(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetCorrectOwnerSid(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetFileIcon(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetLocalizedNameAlloc(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetNetResource(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI SHGetNoAssocIconIndex(void)
{
    TRACE("()\n");
    return 0;
}

HRESULT WINAPI SHGetUIObjectOf(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetUIObjectOfItem(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHGetUserDisplayName(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHILAliasTranslate(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHInitializeInfotipControl(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHIsCurrentThreadOnUserDesktop(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHLaunchSearch(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHMapIDListToSystemImageListIndex(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHMapIDListToSystemImageListIndexAsync(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7, void *a8)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHMapIDListToSystemImageListIndexAsync2(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHNetConnectionDialog(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHPinDllOfCLSIDStr(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHQueryShellFolderValue(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHResolveUserNames(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHSettingsChanged(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHShouldShowWizards(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHSimulateDropOnClsid(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHTestTokenPrivilegeW(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHTrackPopupMenu(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SHUpdateRecycleBinIconEx(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI SVIDFromViewMode(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI SetExplorerServerMode(void *a1)
{
    TRACE("()\n");
    
}

void WINAPI SetFileClassAdorner(void *a1, void *a2)
{
    TRACE("()\n");
    
}

void WINAPI SetFileClassTypeOverlay(void *a1, void *a2)
{
    TRACE("()\n");
    
}

HRESULT WINAPI SetLinkFlags(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI Shell32IconToShell32ExtractIconParameter(void *a1)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ShellExecCmdLine(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ShellExecCmdLineWithSite(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI ShellExecPidl(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

INT_PTR WINAPI Shell_GetStockImageIndex(void *a1)
{
    TRACE("()\n");
    return 0;
}

void WINAPI Shell_SysColorChange(void)
{
    TRACE("()\n");
    
}

BOOL WINAPI ShouldUseStorageProviderViews(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI ShowElevationPromptSuppressedError(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI ShowSuperHidden(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI SimulateDropWithPasteSucceeded(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI TBCRegisterObjectParam(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI TopViewDescription_GetGroupByProperty(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI TransferDelete(void *a1, void *a2, void *a3)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI TryBrokerSHBrowseForFolder(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

void WINAPI UnInitDeletedItem(void *a1)
{
    TRACE("()\n");
    
}

void WINAPI UpdateRecycleBinIcon(void *a1)
{
    TRACE("()\n");
    
}

BOOL WINAPI VerifySaferTrust(void *a1, void *a2)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI ViewModeFromSVID(void *a1, void *a2)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

BOOL WINAPI Window_IsLFNAware(void *a1)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI WrapSinkAndAdviseCollection(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI WrapSinkAndAdviseItem(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

HRESULT WINAPI _IsSHILInited(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}
