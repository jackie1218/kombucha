/*
 * Deployment Image Servicing and Management (DISM) API (dismapi.dll)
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
#define WIN32_LEAN_AND_MEAN

#include <stdarg.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <objbase.h>
#include <initguid.h>
#include <fcntl.h>
#include <fdi.h>
#include <shlwapi.h>

#include "wine/debug.h"
#include "wine/list.h"
#include "cbsapi.h"
#include "dismapi.h"

WINE_DEFAULT_DEBUG_CHANNEL(dismapi);

/* Compile-time ABI packing verification for both x86_64 and i386 */
#ifdef _WIN64
C_ASSERT(sizeof(DismString) == 8);
C_ASSERT(sizeof(DismCustomProperty) == 24);
C_ASSERT(sizeof(DismFeature) == 12);
C_ASSERT(sizeof(DismFeatureInfo) == 44);
C_ASSERT(offsetof(DismFeatureInfo, DisplayName) == 12);
C_ASSERT(sizeof(DismPackage) == 32);
C_ASSERT(sizeof(DismPackageInfo) == 172);
C_ASSERT(offsetof(DismPackageInfo, Copyright) == 36);
C_ASSERT(sizeof(DismPackageInfoEx) == 180);
C_ASSERT(offsetof(DismPackageInfoEx, CapabilityId) == 172);
C_ASSERT(sizeof(DismCapability) == 12);
C_ASSERT(sizeof(DismCapabilityInfo) == 36);
C_ASSERT(offsetof(DismCapabilityInfo, DisplayName) == 12);
#else
C_ASSERT(sizeof(DismString) == 4);
C_ASSERT(sizeof(DismCustomProperty) == 12);
C_ASSERT(sizeof(DismFeature) == 8);
C_ASSERT(sizeof(DismFeatureInfo) == 28);
C_ASSERT(offsetof(DismFeatureInfo, DisplayName) == 8);
C_ASSERT(sizeof(DismPackage) == 28);
C_ASSERT(sizeof(DismPackageInfo) == 124);
C_ASSERT(offsetof(DismPackageInfo, Copyright) == 32);
C_ASSERT(sizeof(DismPackageInfoEx) == 128);
C_ASSERT(offsetof(DismPackageInfoEx, CapabilityId) == 124);
C_ASSERT(sizeof(DismCapability) == 8);
C_ASSERT(sizeof(DismCapabilityInfo) == 24);
C_ASSERT(offsetof(DismCapabilityInfo, DisplayName) == 8);
#endif

#define DISM_ALLOC_MAGIC 0x4d534944u

struct dism_alloc_header
{
    struct list entry;
    void (*free_fn)(void *ptr, UINT count);
    UINT count;
    UINT elem_size;
    UINT magic;
#ifdef _WIN64
    UINT64 pad;
#endif
};

struct dism_error_entry
{
    struct list entry;
    DWORD tid;
    WCHAR *message;
};

struct dism_session_entry
{
    struct list entry;
    DismSession handle;
    BOOL is_online;
    BOOL busy;
    WCHAR *image_path;
};

static CRITICAL_SECTION dism_cs;
static UINT dism_init_refcount;
static BOOL dism_shutting_down;
static DismSession dism_next_handle = 1;
static struct list dism_sessions = LIST_INIT(dism_sessions);
static struct list dism_errors = LIST_INIT(dism_errors);
static struct list dism_allocs = LIST_INIT(dism_allocs);

/* ======================== Allocator & DismDelete ======================== */

static void *dism_alloc(UINT count, UINT elem_size, void (*free_fn)(void *, UINT))
{
    SIZE_T payload;
    struct dism_alloc_header *hdr;

    if (elem_size && count > (SIZE_MAX - sizeof(*hdr)) / elem_size)
        return NULL;
    payload = (SIZE_T)count * elem_size;
    hdr = calloc(1, sizeof(*hdr) + payload);
    if (!hdr) return NULL;
    hdr->free_fn = free_fn;
    hdr->count = count;
    hdr->elem_size = elem_size;
    hdr->magic = DISM_ALLOC_MAGIC;
    EnterCriticalSection(&dism_cs);
    list_add_tail(&dism_allocs, &hdr->entry);
    LeaveCriticalSection(&dism_cs);
    return hdr + 1;
}

static WCHAR *dism_strdup(const WCHAR *s)
{
    return s ? wcsdup(s) : wcsdup(L"");
}

static void free_dism_string(void *ptr, UINT count)
{
    DismString *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
        free((void *)arr[i].Value);
}

static void free_dism_feature(void *ptr, UINT count)
{
    DismFeature *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
        free((void *)arr[i].FeatureName);
}

static void free_dism_custom_props(DismCustomProperty *props, UINT count)
{
    UINT i;
    if (!props) return;
    for (i = 0; i < count; i++)
    {
        free((void *)props[i].Name);
        free((void *)props[i].Value);
        free((void *)props[i].Path);
    }
    free(props);
}

static void free_dism_feature_info(void *ptr, UINT count)
{
    DismFeatureInfo *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
    {
        free((void *)arr[i].FeatureName);
        free((void *)arr[i].DisplayName);
        free((void *)arr[i].Description);
        free_dism_custom_props(arr[i].CustomProperty, arr[i].CustomPropertyCount);
    }
}

static void free_dism_package(void *ptr, UINT count)
{
    DismPackage *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
        free((void *)arr[i].PackageName);
}

static void free_dism_package_info_common(DismPackageInfo *info)
{
    UINT i;
    free((void *)info->PackageName);
    free((void *)info->Copyright);
    free((void *)info->Company);
    free((void *)info->DisplayName);
    free((void *)info->Description);
    free((void *)info->InstallClient);
    free((void *)info->InstallPackageName);
    free((void *)info->ProductName);
    free((void *)info->ProductVersion);
    free((void *)info->SupportInformation);
    free_dism_custom_props(info->CustomProperty, info->CustomPropertyCount);
    if (info->Feature)
    {
        for (i = 0; i < info->FeatureCount; i++)
            free((void *)info->Feature[i].FeatureName);
        free(info->Feature);
    }
}

static void free_dism_package_info(void *ptr, UINT count)
{
    DismPackageInfo *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
        free_dism_package_info_common(&arr[i]);
}

static void free_dism_package_info_ex(void *ptr, UINT count)
{
    DismPackageInfoEx *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
    {
        free_dism_package_info_common((DismPackageInfo *)&arr[i]);
        free((void *)arr[i].CapabilityId);
    }
}

static void free_dism_capability(void *ptr, UINT count)
{
    DismCapability *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
        free((void *)arr[i].Name);
}

static void free_dism_capability_info(void *ptr, UINT count)
{
    DismCapabilityInfo *arr = ptr;
    UINT i;
    for (i = 0; i < count; i++)
    {
        free((void *)arr[i].Name);
        free((void *)arr[i].DisplayName);
        free((void *)arr[i].Description);
    }
}

/* ======================== Thread-Local Error State ======================== */

static void dism_set_last_error(const WCHAR *msg)
{
    DWORD tid = GetCurrentThreadId();
    struct dism_error_entry *e, *e2;

    EnterCriticalSection(&dism_cs);
    LIST_FOR_EACH_ENTRY_SAFE(e, e2, &dism_errors, struct dism_error_entry, entry)
    {
        if (e->tid == tid)
        {
            free(e->message);
            if (!msg || !msg[0])
            {
                list_remove(&e->entry);
                free(e);
            }
            else if (!(e->message = wcsdup(msg)))
            {
                list_remove(&e->entry);
                free(e);
            }
            LeaveCriticalSection(&dism_cs);
            return;
        }
    }
    if (msg && msg[0])
    {
        if ((e = calloc(1, sizeof(*e))))
        {
            e->tid = tid;
            if ((e->message = wcsdup(msg)))
                list_add_tail(&dism_errors, &e->entry);
            else
                free(e);
        }
    }
    LeaveCriticalSection(&dism_cs);
}

static void dism_clear_last_error(void)
{
    dism_set_last_error(NULL);
}

static void dism_set_hr_error(HRESULT hr, const WCHAR *context)
{
    WCHAR buf[512];
    if (SUCCEEDED(hr)) return;
    if (hr == DISMAPI_E_UNKNOWN_FEATURE)
        swprintf(buf, ARRAY_SIZE(buf), L"Feature name %s is unknown.", context ? context : L"");
    else if (hr == CBS_E_PARENT_NOT_INSTALLED)
        swprintf(buf, ARRAY_SIZE(buf), L"One or several parent features are disabled so current feature can not be enabled.");
    else if (context && context[0])
        swprintf(buf, ARRAY_SIZE(buf), L"%s failed with error 0x%08lx.", context, (unsigned long)hr);
    else
        swprintf(buf, ARRAY_SIZE(buf), L"DISM operation failed with error 0x%08lx.", (unsigned long)hr);
    dism_set_last_error(buf);
}

static BOOL check_caller_elevated(void)
{
    SID_IDENTIFIER_AUTHORITY nt_auth = SECURITY_NT_AUTHORITY;
    PSID admin_sid = NULL;
    BOOL is_admin = FALSE;

    if (AllocateAndInitializeSid(&nt_auth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admin_sid))
    {
        if (!CheckTokenMembership(NULL, admin_sid, &is_admin))
            is_admin = FALSE;
        FreeSid(admin_sid);
    }
    return is_admin;
}

static HRESULT check_initialized_locked(void)
{
    if (dism_shutting_down)
        return DISMAPI_E_SHUTDOWN_IN_PROGRESS;
    if (dism_init_refcount == 0)
        return DISMAPI_E_DISMAPI_NOT_INITIALIZED;
    return S_OK;
}

static HRESULT check_initialized(void)
{
    HRESULT hr;
    if (!check_caller_elevated())
        return HRESULT_FROM_WIN32(ERROR_ELEVATION_REQUIRED);
    EnterCriticalSection(&dism_cs);
    hr = check_initialized_locked();
    LeaveCriticalSection(&dism_cs);
    return hr;
}

static HRESULT acquire_session(DismSession handle, struct dism_session_entry **out)
{
    struct dism_session_entry *s;
    HRESULT hr;

    if (!check_caller_elevated())
        return HRESULT_FROM_WIN32(ERROR_ELEVATION_REQUIRED);

    EnterCriticalSection(&dism_cs);
    hr = check_initialized_locked();
    if (FAILED(hr))
    {
        LeaveCriticalSection(&dism_cs);
        return hr;
    }
    if (!handle)
    {
        LeaveCriticalSection(&dism_cs);
        return DISMAPI_E_INVALID_DISM_SESSION;
    }

    LIST_FOR_EACH_ENTRY(s, &dism_sessions, struct dism_session_entry, entry)
    {
        if (s->handle == handle)
        {
            if (s->busy)
            {
                LeaveCriticalSection(&dism_cs);
                return DISMAPI_E_BUSY;
            }
            s->busy = TRUE;
            *out = s;
            LeaveCriticalSection(&dism_cs);
            return S_OK;
        }
    }
    LeaveCriticalSection(&dism_cs);
    return DISMAPI_E_INVALID_DISM_SESSION;
}

static void release_session(struct dism_session_entry *s)
{
    EnterCriticalSection(&dism_cs);
    s->busy = FALSE;
    LeaveCriticalSection(&dism_cs);
}

/* ======================== CBS Helpers ======================== */

struct dism_ui_handler
{
    ICbsUIHandler ICbsUIHandler_iface;
    LONG ref;
    DISM_PROGRESS_CALLBACK progress;
    PVOID user_data;
    HANDLE cancel_event;
};

static inline struct dism_ui_handler *impl_from_ICbsUIHandler(ICbsUIHandler *iface)
{
    return CONTAINING_RECORD(iface, struct dism_ui_handler, ICbsUIHandler_iface);
}

static HRESULT WINAPI ui_QueryInterface(ICbsUIHandler *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_ICbsUIHandler))
    {
        *ppv = iface;
        ICbsUIHandler_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ui_AddRef(ICbsUIHandler *iface)
{
    return InterlockedIncrement(&impl_from_ICbsUIHandler(iface)->ref);
}

static ULONG WINAPI ui_Release(ICbsUIHandler *iface)
{
    struct dism_ui_handler *This = impl_from_ICbsUIHandler(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref) free(This);
    return ref;
}

static HRESULT WINAPI ui_Initiate(ICbsUIHandler *iface, IEnumCbsUpdate *pUpdList, INT *pInst)
{
    struct dism_ui_handler *This = impl_from_ICbsUIHandler(iface);
    if (pInst) *pInst = 0;
    if (This->cancel_event && WaitForSingleObject(This->cancel_event, 0) == WAIT_OBJECT_0)
    {
        if (pInst) *pInst = 1;
        return S_OK;
    }
    if (This->progress) This->progress(0, 100, This->user_data);
    return S_OK;
}

static HRESULT WINAPI ui_Terminate(ICbsUIHandler *iface)
{
    return S_OK;
}

static HRESULT WINAPI ui_Error(ICbsUIHandler *iface, HRESULT hr, LPCWSTR szAction, INT *pInst)
{
    if (pInst) *pInst = 0;
    return S_OK;
}

static HRESULT WINAPI ui_ResolveSource(ICbsUIHandler *iface, LPCWSTR szPkg, ICbsIdentity *pIdent,
                                       LPCWSTR szSrc, LPWSTR *ppszNewSrc, INT *pInst)
{
    if (ppszNewSrc) *ppszNewSrc = NULL;
    if (pInst) *pInst = 0;
    return S_OK;
}

static HRESULT WINAPI ui_Progress(ICbsUIHandler *iface, CbsInstallState stProg, UINT cur, UINT tot, INT *pInst)
{
    struct dism_ui_handler *This = impl_from_ICbsUIHandler(iface);
    if (pInst) *pInst = 0;
    if (This->cancel_event && WaitForSingleObject(This->cancel_event, 0) == WAIT_OBJECT_0)
    {
        if (pInst) *pInst = 1;
        return S_OK;
    }
    if (This->progress) This->progress(cur, tot, This->user_data);
    return S_OK;
}

static const ICbsUIHandlerVtbl dism_ui_handler_vtbl =
{
    ui_QueryInterface,
    ui_AddRef,
    ui_Release,
    ui_Initiate,
    ui_Terminate,
    ui_Error,
    ui_ResolveSource,
    ui_Progress,
};

static ICbsUIHandler *create_ui_handler(DISM_PROGRESS_CALLBACK progress, PVOID user_data, HANDLE cancel_event)
{
    struct dism_ui_handler *obj;
    if (!progress && !cancel_event) return NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return NULL;
    obj->ICbsUIHandler_iface.lpVtbl = &dism_ui_handler_vtbl;
    obj->ref = 1;
    obj->progress = progress;
    obj->user_data = user_data;
    obj->cancel_event = cancel_event;
    return &obj->ICbsUIHandler_iface;
}

static HRESULT open_cbs_session(UINT flags, BOOL *need_uninit, ICbsSession **out)
{
    HRESULT com_hr, hr = E_FAIL;
    ICbsSession *cbs = NULL;
    int attempt;

    *out = NULL;
    *need_uninit = FALSE;

    com_hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (SUCCEEDED(com_hr))
        *need_uninit = TRUE;
    else if (com_hr != RPC_E_CHANGED_MODE)
        return com_hr;

    for (attempt = 0; attempt < 10; attempt++)
    {
        hr = CoCreateInstance(&CLSID_CbsSession, NULL, CLSCTX_LOCAL_SERVER,
                              &IID_ICbsSession, (void **)&cbs);
        if (SUCCEEDED(hr)) break;
        if (hr == REGDB_E_CLASSNOTREG || hr == HRESULT_FROM_WIN32(ERROR_SERVICE_DISABLED))
            break;
        Sleep(attempt < 3 ? 250 : 1000);
    }

    if (FAILED(hr))
    {
        if (*need_uninit) { CoUninitialize(); *need_uninit = FALSE; }
        return hr;
    }

    hr = ICbsSession_Initialize(cbs, flags, L"DISM Package Manager Provider", NULL, NULL);
    if (FAILED(hr))
    {
        ICbsSession_Release(cbs);
        if (*need_uninit) { CoUninitialize(); *need_uninit = FALSE; }
        return hr;
    }

    *out = cbs;
    return S_OK;
}

static void close_cbs_session(ICbsSession *cbs, BOOL need_uninit)
{
    if (cbs) ICbsSession_Release(cbs);
    if (need_uninit) CoUninitialize();
}

static DismPackageFeatureState map_cbs_state(CbsInstallState st, BOOL is_feature)
{
    switch (st)
    {
    case CbsInstallStateAbsent:             return is_feature ? DismStateRemoved : DismStateNotPresent;
    case CbsInstallStateUninstallRequested: return DismStateUninstallPending;
    case CbsInstallStateStaged:
    case CbsInstallStateStaging:
    case CbsInstallStateResolved:
    case CbsInstallStateResolving:          return DismStateStaged;
    case CbsInstallStateInstalled:
    case CbsInstallStatePermanent:          return DismStateInstalled;
    case CbsInstallStateInstallRequested:   return DismStateInstallPending;
    case CbsInstallStateSuperseded:         return DismStateSuperseded;
    case CbsInstallStatePartiallyInstalled: return DismStatePartiallyInstalled;
    default:                                return DismStateNotPresent;
    }
}

static DismRestartType map_restart_str(const WCHAR *s)
{
    if (!s || !s[0]) return DismRestartPossible;
    if (!wcsicmp(s, L"No") || !wcsicmp(s, L"Never")) return DismRestartNo;
    if (!wcsicmp(s, L"Required")) return DismRestartRequired;
    return DismRestartPossible;
}

static DismReleaseType map_release_type_str(const WCHAR *s)
{
    if (!s || !s[0]) return DismReleaseTypeOther;
    if (!wcsicmp(s, L"Critical Update")) return DismReleaseTypeCriticalUpdate;
    if (!wcsicmp(s, L"Driver"))          return DismReleaseTypeDriver;
    if (!wcsicmp(s, L"Feature Pack"))    return DismReleaseTypeFeaturePack;
    if (!wcsicmp(s, L"Hotfix"))          return DismReleaseTypeHotfix;
    if (!wcsicmp(s, L"Security Update")) return DismReleaseTypeSecurityUpdate;
    if (!wcsicmp(s, L"Software Update")) return DismReleaseTypeSoftwareUpdate;
    if (!wcsicmp(s, L"Update"))          return DismReleaseTypeUpdate;
    if (!wcsicmp(s, L"Update Rollup"))   return DismReleaseTypeUpdateRollup;
    if (!wcsicmp(s, L"Language Pack"))   return DismReleaseTypeLanguagePack;
    if (!wcsicmp(s, L"Foundation"))      return DismReleaseTypeFoundation;
    if (!wcsicmp(s, L"Service Pack"))    return DismReleaseTypeServicePack;
    if (!wcsicmp(s, L"Product"))         return DismReleaseTypeProduct;
    if (!wcsicmp(s, L"Local Pack"))      return DismReleaseTypeLocalPack;
    if (!wcsicmp(s, L"OnDemand Pack"))   return DismReleaseTypeOnDemandPack;
    return DismReleaseTypeOther;
}

static DismFullyOfflineInstallableType map_offline_str(const WCHAR *s)
{
    if (!s || !s[0]) return DismFullyOfflineInstallableUndetermined;
    if (!wcsicmp(s, L"Yes")) return DismFullyOfflineInstallable;
    if (!wcsicmp(s, L"No"))  return DismFullyOfflineNotInstallable;
    return DismFullyOfflineInstallableUndetermined;
}

static void parse_timestamp_str(const WCHAR *s, SYSTEMTIME *st)
{
    unsigned int y = 0, mo = 0, d = 0, h = 0, mi = 0, sec = 0;
    memset(st, 0, sizeof(*st));
    if (s && swscanf(s, L"%u/%u/%u/%u:%u:%u", &y, &mo, &d, &h, &mi, &sec) == 6)
    {
        st->wYear = (WORD)y;
        st->wMonth = (WORD)mo;
        st->wDay = (WORD)d;
        st->wHour = (WORD)h;
        st->wMinute = (WORD)mi;
        st->wSecond = (WORD)sec;
    }
}

static WCHAR *get_pkg_prop_dup(ICbsPackage *pkg, CbsPackageProperty prop)
{
    LPWSTR val = NULL;
    WCHAR *ret;
    if (SUCCEEDED(ICbsPackage_GetProperty(pkg, prop, &val)) && val)
    {
        ret = wcsdup(val);
        CoTaskMemFree(val);
        return ret;
    }
    return wcsdup(L"");
}

static HRESULT open_target_package(ICbsSession *cbs, PCWSTR identifier,
                                   DismPackageIdentifier id_type, ICbsPackage **out_pkg)
{
    IUnknown *unk = NULL;
    HRESULT hr;

    *out_pkg = NULL;
    if ((!identifier || !identifier[0]) && id_type == DismPackageNone)
    {
        ICbsIdentity *id = NULL;
        hr = ICbsSession_CreateCbsIdentity(cbs, &id);
        if (FAILED(hr)) return hr;
        hr = ICbsIdentity_LoadFromStringId(id, L"@Foundation");
        if (SUCCEEDED(hr))
            hr = ICbsSession_OpenPackage(cbs, 0, id, NULL, &unk);
        ICbsIdentity_Release(id);
    }
    else if (id_type == DismPackageName && identifier && identifier[0])
    {
        ICbsIdentity *id = NULL;
        hr = ICbsSession_CreateCbsIdentity(cbs, &id);
        if (FAILED(hr)) return hr;
        hr = ICbsIdentity_LoadFromStringId(id, identifier);
        if (SUCCEEDED(hr))
            hr = ICbsSession_OpenPackage(cbs, 0, id, NULL, &unk);
        ICbsIdentity_Release(id);
    }
    else if (id_type == DismPackagePath && identifier && identifier[0])
    {
        DWORD attrs = GetFileAttributesW(identifier);
        CbsPackageType ptype;
        if (attrs == INVALID_FILE_ATTRIBUTES)
            return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        ptype = (attrs & FILE_ATTRIBUTE_DIRECTORY) ? CbsPackageTypeExpanded : CbsPackageTypeCabinet;
        hr = ICbsSession_CreatePackage(cbs, 0, ptype, identifier, NULL, &unk);
    }
    else
    {
        return E_INVALIDARG;
    }

    if (FAILED(hr)) return hr;
    hr = IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)out_pkg);
    IUnknown_Release(unk);
    return hr;
}

/* ======================== MSU Extraction Helper ======================== */

static void * CDECL msu_alloc(ULONG cb) { return malloc(cb); }
static void CDECL msu_free(void *pv) { free(pv); }
static INT_PTR CDECL msu_open(char *file, int oflag, int pmode)
{
    DWORD access = (oflag & _O_ACCMODE) == _O_RDONLY ? GENERIC_READ : (GENERIC_READ | GENERIC_WRITE);
    DWORD disp = (oflag & _O_CREAT) ? CREATE_ALWAYS : OPEN_EXISTING;
    return (INT_PTR)CreateFileA(file, access, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, disp, 0, NULL);
}
static UINT CDECL msu_read(INT_PTR hf, void *pv, UINT cb)
{
    DWORD n = 0; return ReadFile((HANDLE)hf, pv, cb, &n, NULL) ? n : (UINT)-1;
}
static UINT CDECL msu_write(INT_PTR hf, void *pv, UINT cb)
{
    DWORD n = 0; return WriteFile((HANDLE)hf, pv, cb, &n, NULL) ? n : (UINT)-1;
}
static int CDECL msu_close(INT_PTR hf) { return CloseHandle((HANDLE)hf) ? 0 : -1; }
static LONG CDECL msu_seek(INT_PTR hf, LONG dist, int seektype)
{
    return SetFilePointer((HANDLE)hf, dist, NULL, seektype);
}

static BOOL is_safe_msu_cab_entry(WCHAR *rel)
{
    WCHAR *p;

    if (!rel || !rel[0]) return FALSE;
    if (rel[0] == '\\' || rel[0] == '/') return FALSE;
    for (p = rel; *p; p++)
    {
        if (*p < 0x20 || *p == ':') return FALSE;
        if (*p == '/') *p = '\\';
    }
    p = rel;
    while (*p)
    {
        WCHAR *seg = p, *end;
        while (*p && *p != '\\') p++;
        end = p;
        while (end > seg && (end[-1] == ' ' || end[-1] == '.')) end--;
        if (end == seg && (p - seg) >= 2 && seg[0] == '.' && seg[1] == '.')
            return FALSE;
        if ((end - seg) == 2 && seg[0] == '.' && seg[1] == '.')
            return FALSE;
        while (*p == '\\') p++;
    }
    return TRUE;
}

static INT_PTR CDECL msu_notify(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    if (fdint == fdintNEXT_CABINET || fdint == fdintPARTIAL_FILE)
        return -1;

    if (fdint == fdintCOPY_FILE)
    {
        WCHAR rel[MAX_PATH], full[MAX_PATH];
        const WCHAR *dir = (const WCHAR *)pfdin->pv;
        int len = MultiByteToWideChar(CP_ACP, 0, pfdin->psz1, -1, rel, ARRAY_SIZE(rel));
        if (len <= 0 || !is_safe_msu_cab_entry(rel)) return -1;
        if (wcslen(dir) + 1 + wcslen(rel) >= ARRAY_SIZE(full)) return -1;
        swprintf(full, ARRAY_SIZE(full), L"%s\\%s", dir, rel);
        return (INT_PTR)CreateFileW(full, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    }
    if (fdint == fdintCLOSE_FILE_INFO)
    {
        CloseHandle((HANDLE)pfdin->hf);
        return 1;
    }
    return 0;
}

static void delete_temp_dir(const WCHAR *dir)
{
    WIN32_FIND_DATAW fd;
    WCHAR pat[MAX_PATH], child[MAX_PATH];
    HANDLE h;

    if (wcslen(dir) + 2 >= ARRAY_SIZE(pat)) return;
    swprintf(pat, ARRAY_SIZE(pat), L"%s\\*", dir);
    h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            if (wcslen(dir) + 1 + wcslen(fd.cFileName) >= ARRAY_SIZE(child)) continue;
            swprintf(child, ARRAY_SIZE(child), L"%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                    RemoveDirectoryW(child);
                else
                    delete_temp_dir(child);
            }
            else DeleteFileW(child);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir);
}

static WCHAR *extract_msu_inner_cab(const WCHAR *msu_path, WCHAR **out_tempdir)
{
    static LONG seq;
    WCHAR tmp[MAX_PATH], dir[MAX_PATH], pat[MAX_PATH];
    char pathA[MAX_PATH];
    HFDI hfdi;
    ERF erf;
    WIN32_FIND_DATAW fd;
    HANDLE h;
    WCHAR *inner = NULL, *dir_copy = NULL;
    DWORD tlen;
    int written;

    *out_tempdir = NULL;
    tlen = GetTempPathW(ARRAY_SIZE(tmp), tmp);
    if (!tlen || tlen >= ARRAY_SIZE(tmp)) return NULL;
    written = swprintf(dir, ARRAY_SIZE(dir), L"%sdism_msu_%lu_%ld", tmp,
                       GetCurrentProcessId(), InterlockedIncrement(&seq));
    if (written < 0 || (SIZE_T)written + 6 >= ARRAY_SIZE(pat)) return NULL;
    if (!CreateDirectoryW(dir, NULL)) return NULL;

    if (!WideCharToMultiByte(CP_ACP, 0, msu_path, -1, pathA, ARRAY_SIZE(pathA), NULL, NULL))
    {
        delete_temp_dir(dir);
        return NULL;
    }
    hfdi = FDICreate(msu_alloc, msu_free, msu_open, msu_read, msu_write, msu_close, msu_seek, 0, &erf);
    if (!hfdi || !FDICopy(hfdi, pathA, (char *)"", 0, msu_notify, NULL, dir))
    {
        if (hfdi) FDIDestroy(hfdi);
        delete_temp_dir(dir);
        return NULL;
    }
    FDIDestroy(hfdi);

    swprintf(pat, ARRAY_SIZE(pat), L"%s\\*.cab", dir);
    h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcsicmp(fd.cFileName, L"WSUSSCAN.cab")) continue;
            inner = malloc((wcslen(dir) + wcslen(fd.cFileName) + 2) * sizeof(WCHAR));
            if (inner) swprintf(inner, wcslen(dir) + wcslen(fd.cFileName) + 2, L"%s\\%s", dir, fd.cFileName);
            break;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }

    if (!inner || !(dir_copy = wcsdup(dir)))
    {
        free(inner);
        delete_temp_dir(dir);
        return NULL;
    }
    *out_tempdir = dir_copy;
    return inner;
}

/* ======================== Public DISM APIs ======================== */

HRESULT WINAPI DismInitialize(DismLogLevel LogLevel, PCWSTR LogFilePath, PCWSTR ScratchDirectory)
{
    TRACE("(%d, %s, %s)\n", LogLevel, debugstr_w(LogFilePath), debugstr_w(ScratchDirectory));

    if (!check_caller_elevated())
        return HRESULT_FROM_WIN32(ERROR_ELEVATION_REQUIRED);

    EnterCriticalSection(&dism_cs);
    if (dism_shutting_down)
    {
        LeaveCriticalSection(&dism_cs);
        return DISMAPI_E_SHUTDOWN_IN_PROGRESS;
    }
    if (dism_init_refcount > 0)
    {
        dism_init_refcount++;
        LeaveCriticalSection(&dism_cs);
        return S_FALSE;
    }

    if (LogLevel < DismLogErrors || LogLevel > DismLogErrorsWarningsInfo)
    {
        LeaveCriticalSection(&dism_cs);
        return E_INVALIDARG;
    }
    if (LogFilePath && !LogFilePath[0])
    {
        LeaveCriticalSection(&dism_cs);
        return E_INVALIDARG;
    }
    if (ScratchDirectory)
    {
        DWORD attrs;
        if (!ScratchDirectory[0])
        {
            LeaveCriticalSection(&dism_cs);
            return E_INVALIDARG;
        }
        attrs = GetFileAttributesW(ScratchDirectory);
        if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) ||
            (attrs & FILE_ATTRIBUTE_READONLY))
        {
            LeaveCriticalSection(&dism_cs);
            return E_INVALIDARG;
        }
    }

    dism_init_refcount = 1;
    LeaveCriticalSection(&dism_cs);
    dism_clear_last_error();
    return S_OK;
}

HRESULT WINAPI DismShutdown(void)
{
    struct dism_error_entry *e, *e2;

    TRACE("()\n");

    if (!check_caller_elevated())
        return HRESULT_FROM_WIN32(ERROR_ELEVATION_REQUIRED);

    EnterCriticalSection(&dism_cs);
    if (dism_shutting_down)
    {
        LeaveCriticalSection(&dism_cs);
        return DISMAPI_E_SHUTDOWN_IN_PROGRESS;
    }
    if (dism_init_refcount == 0)
    {
        LeaveCriticalSection(&dism_cs);
        return DISMAPI_E_DISMAPI_NOT_INITIALIZED;
    }
    if (dism_init_refcount > 1)
    {
        dism_init_refcount--;
        LeaveCriticalSection(&dism_cs);
        return S_FALSE;
    }
    if (!list_empty(&dism_sessions))
    {
        LeaveCriticalSection(&dism_cs);
        return DISMAPI_E_OPEN_SESSION_HANDLES;
    }

    dism_shutting_down = TRUE;
    LIST_FOR_EACH_ENTRY_SAFE(e, e2, &dism_errors, struct dism_error_entry, entry)
    {
        list_remove(&e->entry);
        free(e->message);
        free(e);
    }
    dism_init_refcount = 0;
    dism_shutting_down = FALSE;
    LeaveCriticalSection(&dism_cs);
    return S_OK;
}

HRESULT WINAPI DismOpenSession(PCWSTR ImagePath, PCWSTR WindowsDirectory, PCWSTR SystemDrive,
                               DismSession *Session)
{
    struct dism_session_entry *entry;
    ICbsSession *probe_cbs = NULL;
    BOOL need_uninit = FALSE;
    HRESULT hr;
    BOOL is_online;

    TRACE("(%s, %s, %s, %p)\n", debugstr_w(ImagePath), debugstr_w(WindowsDirectory),
          debugstr_w(SystemDrive), Session);

    hr = check_initialized();
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (Session) *Session = DISM_SESSION_DEFAULT;
    if (!ImagePath || !ImagePath[0] || !Session)
        return E_INVALIDARG;

    is_online = !wcsicmp(ImagePath, DISM_ONLINE_IMAGE);
    if (is_online)
    {
        if (WindowsDirectory || SystemDrive)
            return E_INVALIDARG;
    }
    else
    {
        DWORD attrs = GetFileAttributesW(ImagePath);
        if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
            return HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
        return CBS_E_IMAGE_NOT_ACCESSIBLE;
    }

    if (!(entry = calloc(1, sizeof(*entry))))
        return E_OUTOFMEMORY;

    if (!(entry->image_path = wcsdup(ImagePath)))
    {
        free(entry);
        return E_OUTOFMEMORY;
    }

    /* Probe CBS connectivity and release balanced COM init on the same thread */
    hr = open_cbs_session(0, &need_uninit, &probe_cbs);
    if (FAILED(hr))
    {
        free(entry->image_path);
        free(entry);
        dism_set_hr_error(hr, L"DismOpenSession");
        return hr;
    }
    close_cbs_session(probe_cbs, need_uninit);

    entry->is_online = TRUE;

    EnterCriticalSection(&dism_cs);
    hr = check_initialized_locked();
    if (FAILED(hr))
    {
        LeaveCriticalSection(&dism_cs);
        free(entry->image_path);
        free(entry);
        return hr;
    }
    entry->handle = dism_next_handle++;
    if (!entry->handle) entry->handle = dism_next_handle++;
    list_add_tail(&dism_sessions, &entry->entry);
    *Session = entry->handle;
    LeaveCriticalSection(&dism_cs);
    return S_OK;
}

HRESULT WINAPI DismCloseSession(DismSession Session)
{
    struct dism_session_entry *s, *found = NULL;
    HRESULT hr;

    TRACE("(%u)\n", Session);

    if (!check_caller_elevated())
        return HRESULT_FROM_WIN32(ERROR_ELEVATION_REQUIRED);

    EnterCriticalSection(&dism_cs);
    hr = check_initialized_locked();
    if (FAILED(hr))
    {
        LeaveCriticalSection(&dism_cs);
        return hr;
    }
    if (!Session)
    {
        LeaveCriticalSection(&dism_cs);
        dism_clear_last_error();
        return DISMAPI_E_INVALID_DISM_SESSION;
    }
    LIST_FOR_EACH_ENTRY(s, &dism_sessions, struct dism_session_entry, entry)
    {
        if (s->handle == Session)
        {
            if (s->busy)
            {
                LeaveCriticalSection(&dism_cs);
                return DISMAPI_E_BUSY;
            }
            list_remove(&s->entry);
            found = s;
            break;
        }
    }
    LeaveCriticalSection(&dism_cs);

    dism_clear_last_error();
    if (!found) return DISMAPI_E_INVALID_DISM_SESSION;

    free(found->image_path);
    free(found);
    return S_OK;
}

HRESULT WINAPI DismDelete(VOID *DismStructure)
{
    struct dism_alloc_header *hdr, *found = NULL;
    HRESULT hr;

    TRACE("(%p)\n", DismStructure);

    if (!check_caller_elevated())
        return HRESULT_FROM_WIN32(ERROR_ELEVATION_REQUIRED);

    EnterCriticalSection(&dism_cs);
    hr = check_initialized_locked();
    if (FAILED(hr))
    {
        LeaveCriticalSection(&dism_cs);
        return hr;
    }
    if (!DismStructure)
    {
        LeaveCriticalSection(&dism_cs);
        return S_OK;
    }
    LIST_FOR_EACH_ENTRY(hdr, &dism_allocs, struct dism_alloc_header, entry)
    {
        if ((void *)(hdr + 1) == DismStructure && hdr->magic == DISM_ALLOC_MAGIC)
        {
            list_remove(&hdr->entry);
            hdr->magic = 0;
            found = hdr;
            break;
        }
    }
    LeaveCriticalSection(&dism_cs);

    if (!found)
        return E_INVALIDARG;

    if (found->free_fn)
        found->free_fn(DismStructure, found->count);
    free(found);
    return S_OK;
}

HRESULT WINAPI DismGetLastErrorMessage(DismString **ErrorMessage)
{
    DWORD tid = GetCurrentThreadId();
    struct dism_error_entry *e;
    WCHAR *copy = NULL;
    BOOL found = FALSE;
    DismString *str;
    HRESULT hr;

    TRACE("(%p)\n", ErrorMessage);

    hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (!ErrorMessage) return E_INVALIDARG;
    *ErrorMessage = NULL;

    EnterCriticalSection(&dism_cs);
    LIST_FOR_EACH_ENTRY(e, &dism_errors, struct dism_error_entry, entry)
    {
        if (e->tid == tid && e->message && e->message[0])
        {
            found = TRUE;
            copy = wcsdup(e->message);
            break;
        }
    }
    LeaveCriticalSection(&dism_cs);

    if (!found) return S_FALSE;
    if (!copy) return E_OUTOFMEMORY;

    str = dism_alloc(1, sizeof(*str), free_dism_string);
    if (!str)
    {
        free(copy);
        return E_OUTOFMEMORY;
    }
    str->Value = copy;
    *ErrorMessage = str;
    return S_OK;
}

HRESULT WINAPI DismGetPackages(DismSession Session, DismPackage **Package, UINT *Count)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    IEnumCbsIdentity *enum_ids = NULL;
    ICbsIdentity **ids = NULL;
    UINT id_count = 0, id_cap = 0, i;
    DismPackage *arr = NULL;
    BOOL need_uninit = FALSE;
    HRESULT hr;

    TRACE("(%u, %p, %p)\n", Session, Package, Count);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Package || !Count) { release_session(sess); return E_INVALIDARG; }
    *Package = NULL;
    *Count = 0;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = ICbsSession_EnumeratePackages(cbs, 0x50, &enum_ids);
    if (FAILED(hr)) goto done;

    for (;;)
    {
        ICbsIdentity *id = NULL;
        UINT fetched = 0;
        hr = IEnumCbsIdentity_Next(enum_ids, 1, &id, &fetched);
        if (FAILED(hr)) goto done;
        if (hr != S_OK || !fetched || !id) { hr = S_OK; break; }
        if (id_count == id_cap)
        {
            UINT nc = id_cap ? id_cap * 2 : 16;
            ICbsIdentity **tmp;
            if ((id_cap && nc <= id_cap) || (SIZE_T)nc > SIZE_MAX / sizeof(*ids))
            {
                ICbsIdentity_Release(id);
                hr = E_OUTOFMEMORY;
                goto done;
            }
            tmp = realloc(ids, (SIZE_T)nc * sizeof(*ids));
            if (!tmp) { ICbsIdentity_Release(id); hr = E_OUTOFMEMORY; goto done; }
            ids = tmp;
            id_cap = nc;
        }
        ids[id_count++] = id;
    }

    if (id_count)
    {
        arr = dism_alloc(id_count, sizeof(*arr), free_dism_package);
        if (!arr) { hr = E_OUTOFMEMORY; goto done; }

        for (i = 0; i < id_count; i++)
        {
            LPWSTR id_str = NULL;
            IUnknown *unk = NULL;
            ICbsPackage *pkg = NULL;
            CbsInstallState app_st = CbsInstallStateInstalled, cur_st = CbsInstallStateInstalled;

            ICbsIdentity_SaveAsStringId(ids[i], &id_str);
            arr[i].PackageName = dism_strdup(id_str);
            CoTaskMemFree(id_str);
            if (!arr[i].PackageName) { DismDelete(arr); arr = NULL; hr = E_OUTOFMEMORY; goto done; }

            if (SUCCEEDED(ICbsSession_OpenPackage(cbs, 0, ids[i], NULL, &unk)) && unk)
            {
                if (SUCCEEDED(IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)&pkg)))
                {
                    WCHAR *rel, *ts;
                    ICbsPackage_EvaluateApplicability(pkg, 0, &app_st, &cur_st);
                    arr[i].PackageState = map_cbs_state(cur_st, FALSE);
                    rel = get_pkg_prop_dup(pkg, CbsPackagePropertyReleaseType);
                    arr[i].ReleaseType = map_release_type_str(rel);
                    free(rel);
                    ts = get_pkg_prop_dup(pkg, CbsPackagePropertyInstallTimeStamp);
                    parse_timestamp_str(ts, &arr[i].InstallTime);
                    free(ts);
                    ICbsPackage_Release(pkg);
                }
                IUnknown_Release(unk);
            }
            else
            {
                arr[i].PackageState = DismStateInstalled;
                arr[i].ReleaseType = DismReleaseTypeOther;
            }
        }
    }

    *Package = arr;
    *Count = id_count;

done:
    for (i = 0; i < id_count; i++)
        ICbsIdentity_Release(ids[i]);
    free(ids);
    if (enum_ids) IEnumCbsIdentity_Release(enum_ids);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, L"DismGetPackages");
    release_session(sess);
    return hr;
}

static HRESULT populate_package_info(ICbsPackage *pkg, DismPackageInfo *info)
{
    CbsInstallState app_st = CbsInstallStateInstalled, cur_st = CbsInstallStateInstalled;
    WCHAR *tmp;
    IEnumCbsUpdate *enum_upd = NULL;

    ICbsPackage_EvaluateApplicability(pkg, 0, &app_st, &cur_st);
    info->PackageName = get_pkg_prop_dup(pkg, CbsPackagePropertyIdentityString);
    info->PackageState = map_cbs_state(cur_st, FALSE);
    tmp = get_pkg_prop_dup(pkg, CbsPackagePropertyReleaseType);
    info->ReleaseType = map_release_type_str(tmp);
    free(tmp);
    tmp = get_pkg_prop_dup(pkg, CbsPackagePropertyInstallTimeStamp);
    parse_timestamp_str(tmp, &info->InstallTime);
    free(tmp);
    info->Applicable = (app_st != CbsInstallStateAbsent);
    info->Copyright = get_pkg_prop_dup(pkg, CbsPackagePropertyCopyright);
    info->Company = get_pkg_prop_dup(pkg, CbsPackagePropertyCompany);
    tmp = get_pkg_prop_dup(pkg, CbsPackagePropertyCreationTimeStamp);
    parse_timestamp_str(tmp, &info->CreationTime);
    free(tmp);
    info->DisplayName = get_pkg_prop_dup(pkg, CbsPackagePropertyDisplayName);
    info->Description = get_pkg_prop_dup(pkg, CbsPackagePropertyDescription);
    info->InstallClient = get_pkg_prop_dup(pkg, CbsPackagePropertyInstallClient);
    info->InstallPackageName = get_pkg_prop_dup(pkg, CbsPackagePropertyInstallPackageName);
    tmp = get_pkg_prop_dup(pkg, CbsPackagePropertyLastUpdateTimeStamp);
    parse_timestamp_str(tmp, &info->LastUpdateTime);
    free(tmp);
    info->ProductName = get_pkg_prop_dup(pkg, CbsPackagePropertyProductName);
    info->ProductVersion = get_pkg_prop_dup(pkg, CbsPackagePropertyProductVersion);
    tmp = get_pkg_prop_dup(pkg, CbsPackagePropertyRestart);
    info->RestartRequired = map_restart_str(tmp);
    free(tmp);
    tmp = get_pkg_prop_dup(pkg, CbsPackagePropertyCompletelyOfflineCapable);
    info->FullyOffline = map_offline_str(tmp);
    free(tmp);
    info->SupportInformation = get_pkg_prop_dup(pkg, CbsPackagePropertySupportInformation);
    if (!info->PackageName || !info->Copyright || !info->Company || !info->DisplayName ||
        !info->Description || !info->InstallClient || !info->InstallPackageName ||
        !info->ProductName || !info->ProductVersion || !info->SupportInformation)
        return E_OUTOFMEMORY;

    if (SUCCEEDED(ICbsPackage_EnumerateUpdates(pkg, 0, 0, &enum_upd)) && enum_upd)
    {
        DismFeature *feats = NULL;
        UINT fcount = 0, fcap = 0;
        HRESULT enum_hr = S_OK;

        for (;;)
        {
            ICbsUpdate *u = NULL;
            UINT fetched = 0;
            LPWSTR fname = NULL;
            CbsInstallState cs = CbsInstallStateStaged, is = CbsInstallStateStaged, rs = CbsInstallStateStaged;

            enum_hr = IEnumCbsUpdate_Next(enum_upd, 1, &u, &fetched);
            if (FAILED(enum_hr)) break;
            if (enum_hr != S_OK || !fetched || !u) { enum_hr = S_OK; break; }
            if (fcount == fcap)
            {
                UINT nc = fcap ? fcap * 2 : 16;
                DismFeature *t;
                if ((fcap && nc <= fcap) || (SIZE_T)nc > SIZE_MAX / sizeof(*feats) ||
                    !(t = realloc(feats, (SIZE_T)nc * sizeof(*feats))))
                {
                    ICbsUpdate_Release(u);
                    enum_hr = E_OUTOFMEMORY;
                    break;
                }
                feats = t;
                fcap = nc;
            }
            ICbsUpdate_GetProperty(u, CbsUpdatePropertyName, &fname);
            ICbsUpdate_GetInstallState(u, &cs, &is, &rs);
            feats[fcount].FeatureName = dism_strdup(fname);
            feats[fcount].State = map_cbs_state(cs, TRUE);
            CoTaskMemFree(fname);
            ICbsUpdate_Release(u);
            if (!feats[fcount].FeatureName) { enum_hr = E_OUTOFMEMORY; break; }
            fcount++;
        }
        IEnumCbsUpdate_Release(enum_upd);
        info->Feature = feats;
        info->FeatureCount = fcount;
        if (FAILED(enum_hr)) return enum_hr;
    }
    return S_OK;
}

HRESULT WINAPI DismGetPackageInfo(DismSession Session, PCWSTR Identifier,
                                  DismPackageIdentifier PackageIdentifier, DismPackageInfo **PackageInfo)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsPackage *pkg = NULL;
    DismPackageInfo *info = NULL;
    BOOL need_uninit = FALSE;
    HRESULT hr;

    TRACE("(%u, %s, %d, %p)\n", Session, debugstr_w(Identifier), PackageIdentifier, PackageInfo);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Identifier || !Identifier[0] || !PackageInfo ||
        (PackageIdentifier != DismPackageName && PackageIdentifier != DismPackagePath))
    {
        release_session(sess);
        return E_INVALIDARG;
    }
    *PackageInfo = NULL;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    info = dism_alloc(1, sizeof(*info), free_dism_package_info);
    if (!info) { hr = E_OUTOFMEMORY; goto done; }

    hr = populate_package_info(pkg, info);
    if (SUCCEEDED(hr)) *PackageInfo = info;
    else DismDelete(info);

done:
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, Identifier);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismGetPackageInfoEx(DismSession Session, PCWSTR Identifier,
                                    DismPackageIdentifier PackageIdentifier, DismPackageInfoEx **PackageInfo)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsPackage *pkg = NULL;
    DismPackageInfoEx *info = NULL;
    BOOL need_uninit = FALSE;
    HRESULT hr;

    TRACE("(%u, %s, %d, %p)\n", Session, debugstr_w(Identifier), PackageIdentifier, PackageInfo);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Identifier || !Identifier[0] || !PackageInfo ||
        (PackageIdentifier != DismPackageName && PackageIdentifier != DismPackagePath))
    {
        release_session(sess);
        return E_INVALIDARG;
    }
    *PackageInfo = NULL;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    info = dism_alloc(1, sizeof(*info), free_dism_package_info_ex);
    if (!info) { hr = E_OUTOFMEMORY; goto done; }

    hr = populate_package_info(pkg, (DismPackageInfo *)info);
    if (SUCCEEDED(hr))
    {
        info->CapabilityId = get_pkg_prop_dup(pkg, CbsPackagePropertyCapabilityIdentity);
        if (!info->CapabilityId)
        {
            DismDelete(info);
            hr = E_OUTOFMEMORY;
        }
        else *PackageInfo = info;
    }
    else DismDelete(info);

done:
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, Identifier);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismAddPackage(DismSession Session, PCWSTR PackagePath, BOOL IgnoreCheck,
                              BOOL PreventPending, HANDLE CancelEvent,
                              DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession8 *cbs8 = NULL;
    IUnknown *unk = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUIHandler *ui = NULL;
    BOOL need_uninit = FALSE;
    DWORD attrs;
    WCHAR *temp_dir = NULL, *inner_cab = NULL;
    const WCHAR *target_path = PackagePath;
    CbsPackageType ptype;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    HRESULT hr;

    TRACE("(%u, %s, %d, %d)\n", Session, debugstr_w(PackagePath), IgnoreCheck, PreventPending);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!PackagePath || !PackagePath[0] || (UserData && !Progress))
    {
        release_session(sess);
        return E_INVALIDARG;
    }

    attrs = GetFileAttributesW(PackagePath);
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        hr = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        dism_set_hr_error(hr, PackagePath);
        release_session(sess);
        return hr;
    }

    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
    {
        ptype = CbsPackageTypeExpanded;
    }
    else
    {
        SIZE_T len = wcslen(PackagePath);
        ptype = CbsPackageTypeCabinet;
        if (len >= 4 && !wcsicmp(PackagePath + len - 4, L".msu"))
        {
            if (!(inner_cab = extract_msu_inner_cab(PackagePath, &temp_dir)))
            {
                hr = CBS_E_INVALID_PACKAGE;
                goto done;
            }
            target_path = inner_cab;
        }
    }

    hr = open_cbs_session(PreventPending ? CbsSessionOptionNoPend : 0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    if ((ui = create_ui_handler(Progress, UserData, CancelEvent)) &&
        SUCCEEDED(ICbsSession_QueryInterface(cbs, &IID_ICbsSession8, (void **)&cbs8)))
    {
        ICbsSession8_RegisterCbsUIHandler(cbs8, ui);
        ICbsSession8_Release(cbs8);
    }

    hr = ICbsSession_CreatePackage(cbs, 0, ptype, target_path, NULL, &unk);
    if (FAILED(hr)) goto done;

    hr = IUnknown_QueryInterface(unk, &IID_ICbsPackage, (void **)&pkg);
    IUnknown_Release(unk);
    if (FAILED(hr)) goto done;

    if (!IgnoreCheck)
    {
        CbsInstallState app_st = CbsInstallStateAbsent, cur_st = CbsInstallStateAbsent;
        hr = ICbsPackage_EvaluateApplicability(pkg, 0, &app_st, &cur_st);
        if (FAILED(hr)) goto done;
        if (app_st == CbsInstallStateAbsent)
        {
            hr = CBS_E_NOT_APPLICABLE;
            goto done;
        }
    }

    hr = ICbsPackage_InitiateChanges(pkg, 0, CbsInstallStateInstalled, NULL);
    if (FAILED(hr)) goto done;

    hr = ICbsSession_Finalize(cbs, &req_action);
    if (SUCCEEDED(hr) && req_action == CbsRequiredActionReboot)
        hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);

done:
    if (ui) ICbsUIHandler_Release(ui);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    free(inner_cab);
    if (temp_dir) { delete_temp_dir(temp_dir); free(temp_dir); }
    if (FAILED(hr)) dism_set_hr_error(hr, PackagePath);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismRemovePackage(DismSession Session, PCWSTR Identifier,
                                 DismPackageIdentifier PackageIdentifier, HANDLE CancelEvent,
                                 DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession8 *cbs8 = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUIHandler *ui = NULL;
    BOOL need_uninit = FALSE;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    HRESULT hr;

    TRACE("(%u, %s, %d)\n", Session, debugstr_w(Identifier), PackageIdentifier);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Identifier || !Identifier[0] || (UserData && !Progress) ||
        (PackageIdentifier != DismPackageName && PackageIdentifier != DismPackagePath))
    {
        release_session(sess);
        return E_INVALIDARG;
    }

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    if ((ui = create_ui_handler(Progress, UserData, CancelEvent)) &&
        SUCCEEDED(ICbsSession_QueryInterface(cbs, &IID_ICbsSession8, (void **)&cbs8)))
    {
        ICbsSession8_RegisterCbsUIHandler(cbs8, ui);
        ICbsSession8_Release(cbs8);
    }

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    hr = ICbsPackage_InitiateChanges(pkg, 0, CbsInstallStateAbsent, NULL);
    if (FAILED(hr)) goto done;

    hr = ICbsSession_Finalize(cbs, &req_action);
    if (SUCCEEDED(hr) && req_action == CbsRequiredActionReboot)
        hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);

done:
    if (ui) ICbsUIHandler_Release(ui);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, Identifier);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismGetFeatures(DismSession Session, PCWSTR Identifier,
                               DismPackageIdentifier PackageIdentifier,
                               DismFeature **Feature, UINT *Count)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsPackage *pkg = NULL;
    IEnumCbsUpdate *enum_upd = NULL;
    ICbsUpdate **upds = NULL;
    UINT ucount = 0, ucap = 0, i;
    DismFeature *arr = NULL;
    BOOL need_uninit = FALSE;
    HRESULT hr;

    TRACE("(%u, %s, %d, %p, %p)\n", Session, debugstr_w(Identifier), PackageIdentifier, Feature, Count);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Feature || !Count) { release_session(sess); return E_INVALIDARG; }
    *Feature = NULL;
    *Count = 0;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    hr = ICbsPackage_EnumerateUpdates(pkg, 0, 0, &enum_upd);
    if (FAILED(hr)) goto done;

    for (;;)
    {
        ICbsUpdate *u = NULL;
        UINT fetched = 0;
        hr = IEnumCbsUpdate_Next(enum_upd, 1, &u, &fetched);
        if (FAILED(hr)) goto done;
        if (hr != S_OK || !fetched || !u) { hr = S_OK; break; }
        if (ucount == ucap)
        {
            UINT nc = ucap ? ucap * 2 : 16;
            ICbsUpdate **tmp;
            if ((ucap && nc <= ucap) || (SIZE_T)nc > SIZE_MAX / sizeof(*upds) ||
                !(tmp = realloc(upds, (SIZE_T)nc * sizeof(*upds))))
            {
                ICbsUpdate_Release(u);
                hr = E_OUTOFMEMORY;
                goto done;
            }
            upds = tmp;
            ucap = nc;
        }
        upds[ucount++] = u;
    }

    if (ucount)
    {
        arr = dism_alloc(ucount, sizeof(*arr), free_dism_feature);
        if (!arr) { hr = E_OUTOFMEMORY; goto done; }

        for (i = 0; i < ucount; i++)
        {
            LPWSTR fname = NULL;
            CbsInstallState cs = CbsInstallStateStaged, is = CbsInstallStateStaged, rs = CbsInstallStateStaged;
            ICbsUpdate_GetProperty(upds[i], CbsUpdatePropertyName, &fname);
            ICbsUpdate_GetInstallState(upds[i], &cs, &is, &rs);
            arr[i].FeatureName = dism_strdup(fname);
            arr[i].State = map_cbs_state(cs, TRUE);
            CoTaskMemFree(fname);
            if (!arr[i].FeatureName) { DismDelete(arr); arr = NULL; hr = E_OUTOFMEMORY; goto done; }
        }
    }

    *Feature = arr;
    *Count = ucount;

done:
    for (i = 0; i < ucount; i++)
        ICbsUpdate_Release(upds[i]);
    free(upds);
    if (enum_upd) IEnumCbsUpdate_Release(enum_upd);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, L"DismGetFeatures");
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismGetFeatureInfo(DismSession Session, PCWSTR FeatureName, PCWSTR Identifier,
                                  DismPackageIdentifier PackageIdentifier, DismFeatureInfo **FeatureInfo)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUpdate *upd = NULL;
    DismFeatureInfo *info = NULL;
    BOOL need_uninit = FALSE;
    LPWSTR s = NULL;
    CbsInstallState cs = CbsInstallStateStaged, is = CbsInstallStateStaged, rs = CbsInstallStateStaged;
    HRESULT hr;

    TRACE("(%u, %s, %s, %d, %p)\n", Session, debugstr_w(FeatureName), debugstr_w(Identifier),
          PackageIdentifier, FeatureInfo);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!FeatureName || !FeatureName[0] || !FeatureInfo)
    {
        release_session(sess);
        return E_INVALIDARG;
    }
    *FeatureInfo = NULL;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    hr = ICbsPackage_GetUpdate(pkg, FeatureName, &upd);
    if (FAILED(hr)) goto done;

    info = dism_alloc(1, sizeof(*info), free_dism_feature_info);
    if (!info) { hr = E_OUTOFMEMORY; goto done; }

    ICbsUpdate_GetProperty(upd, CbsUpdatePropertyName, &s);
    info->FeatureName = dism_strdup(s);
    CoTaskMemFree(s); s = NULL;

    ICbsUpdate_GetInstallState(upd, &cs, &is, &rs);
    info->FeatureState = map_cbs_state(cs, TRUE);

    ICbsUpdate_GetProperty(upd, CbsUpdatePropertyDisplayName, &s);
    info->DisplayName = dism_strdup(s);
    CoTaskMemFree(s); s = NULL;

    ICbsUpdate_GetProperty(upd, CbsUpdatePropertyDescription, &s);
    info->Description = dism_strdup(s);
    CoTaskMemFree(s); s = NULL;

    ICbsUpdate_GetProperty(upd, CbsUpdatePropertyRestart, &s);
    info->RestartRequired = map_restart_str(s);
    CoTaskMemFree(s); s = NULL;

    if (!info->FeatureName || !info->DisplayName || !info->Description)
    {
        DismDelete(info);
        hr = E_OUTOFMEMORY;
        goto done;
    }

    *FeatureInfo = info;

done:
    if (upd) ICbsUpdate_Release(upd);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, FeatureName);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismGetFeatureParent(DismSession Session, PCWSTR FeatureName, PCWSTR Identifier,
                                    DismPackageIdentifier PackageIdentifier,
                                    DismFeature **Feature, UINT *Count)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUpdate *upd = NULL;
    LPWSTR parent_name = NULL, set_name = NULL;
    DismFeature *arr = NULL;
    UINT count = 0;
    BOOL need_uninit = FALSE;
    HRESULT hr;

    TRACE("(%u, %s, %s, %d)\n", Session, debugstr_w(FeatureName), debugstr_w(Identifier), PackageIdentifier);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!FeatureName || !FeatureName[0] || !Feature || !Count)
    {
        release_session(sess);
        return E_INVALIDARG;
    }
    *Feature = NULL;
    *Count = 0;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    hr = ICbsPackage_GetUpdate(pkg, FeatureName, &upd);
    if (FAILED(hr)) goto done;

    if (ICbsUpdate_GetParentUpdate(upd, 0, &parent_name, &set_name) == S_OK && parent_name && parent_name[0])
    {
        ICbsUpdate *parent_upd = NULL;
        CbsInstallState cs = CbsInstallStateStaged, is = CbsInstallStateStaged, rs = CbsInstallStateStaged;

        arr = dism_alloc(1, sizeof(*arr), free_dism_feature);
        if (!arr) { hr = E_OUTOFMEMORY; goto done; }

        arr[0].FeatureName = dism_strdup(parent_name);
        if (!arr[0].FeatureName) { DismDelete(arr); arr = NULL; hr = E_OUTOFMEMORY; goto done; }
        if (SUCCEEDED(ICbsPackage_GetUpdate(pkg, parent_name, &parent_upd)))
        {
            ICbsUpdate_GetInstallState(parent_upd, &cs, &is, &rs);
            ICbsUpdate_Release(parent_upd);
        }
        arr[0].State = map_cbs_state(cs, TRUE);
        count = 1;
    }

    *Feature = arr;
    *Count = count;
    hr = S_OK;

done:
    CoTaskMemFree(parent_name);
    CoTaskMemFree(set_name);
    if (upd) ICbsUpdate_Release(upd);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, FeatureName);
    release_session(sess);
    return hr;
}

static HRESULT stage_feature_enable_recursive(ICbsPackage *pkg, const WCHAR *feature_name,
                                              BOOL enable_all, int depth)
{
    ICbsUpdate *upd = NULL;
    LPWSTR parent = NULL, set = NULL;
    HRESULT hr;

    if (depth > 16) return E_FAIL;
    hr = ICbsPackage_GetUpdate(pkg, feature_name, &upd);
    if (FAILED(hr)) return hr;

    if (enable_all &&
        ICbsUpdate_GetParentUpdate(upd, 0, &parent, &set) == S_OK &&
        parent && parent[0])
    {
        hr = stage_feature_enable_recursive(pkg, parent, TRUE, depth + 1);
        CoTaskMemFree(parent);
        CoTaskMemFree(set);
        if (FAILED(hr))
        {
            ICbsUpdate_Release(upd);
            return hr;
        }
    }
    else
    {
        CoTaskMemFree(parent);
        CoTaskMemFree(set);
    }

    hr = ICbsUpdate_SetInstallState(upd, 0, CbsInstallStateInstallRequested);
    ICbsUpdate_Release(upd);
    return hr;
}

HRESULT WINAPI DismEnableFeature(DismSession Session, PCWSTR FeatureName, PCWSTR Identifier,
                                 DismPackageIdentifier PackageIdentifier, BOOL LimitAccess,
                                 PCWSTR *SourcePaths, UINT SourcePathCount, BOOL EnableAll,
                                 HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession8 *cbs8 = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUIHandler *ui = NULL;
    BOOL need_uninit = FALSE;
    UINT flags = LimitAccess ? CbsSessionOptionUseLocalSourcesOnlyOnMissingPayload : 0;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    WCHAR *list_copy = NULL, *tok, *ctx = NULL;
    UINT i;
    HRESULT hr;

    TRACE("(%u, %s, all=%d)\n", Session, debugstr_w(FeatureName), EnableAll);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!FeatureName || !FeatureName[0] || (SourcePathCount && !SourcePaths) || (UserData && !Progress))
    {
        release_session(sess);
        return E_INVALIDARG;
    }

    hr = open_cbs_session(flags, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    if (SUCCEEDED(ICbsSession_QueryInterface(cbs, &IID_ICbsSession8, (void **)&cbs8)))
    {
        for (i = 0; i < SourcePathCount; i++)
        {
            if (SourcePaths[i] && SourcePaths[i][0])
                ICbsSession8_AddSource(cbs8, 0, SourcePaths[i]);
        }
        if ((ui = create_ui_handler(Progress, UserData, CancelEvent)))
            ICbsSession8_RegisterCbsUIHandler(cbs8, ui);
        ICbsSession8_Release(cbs8);
    }

    hr = open_target_package(cbs, Identifier, PackageIdentifier, &pkg);
    if (FAILED(hr)) goto done;

    if (!(list_copy = wcsdup(FeatureName))) { hr = E_OUTOFMEMORY; goto done; }
    {
        UINT staged_count = 0;
        for (tok = wcstok(list_copy, L";", &ctx); tok; tok = wcstok(NULL, L";", &ctx))
        {
            if (!tok[0]) continue;
            hr = stage_feature_enable_recursive(pkg, tok, EnableAll, 0);
            if (FAILED(hr)) goto done;
            staged_count++;
        }
        if (!staged_count) { hr = E_INVALIDARG; goto done; }
    }

    hr = ICbsSession_Finalize(cbs, &req_action);
    if (SUCCEEDED(hr) && req_action == CbsRequiredActionReboot)
        hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);

done:
    free(list_copy);
    if (ui) ICbsUIHandler_Release(ui);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, FeatureName);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismDisableFeature(DismSession Session, PCWSTR FeatureName, PCWSTR PackageName,
                                  BOOL RemovePayload, HANDLE CancelEvent,
                                  DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession8 *cbs8 = NULL;
    ICbsPackage *pkg = NULL;
    ICbsUIHandler *ui = NULL;
    BOOL need_uninit = FALSE;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    WCHAR *list_copy = NULL, *tok, *ctx = NULL;
    HRESULT hr;

    TRACE("(%u, %s, remove=%d)\n", Session, debugstr_w(FeatureName), RemovePayload);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!FeatureName || !FeatureName[0] || (UserData && !Progress))
    {
        release_session(sess);
        return E_INVALIDARG;
    }

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    if ((ui = create_ui_handler(Progress, UserData, CancelEvent)) &&
        SUCCEEDED(ICbsSession_QueryInterface(cbs, &IID_ICbsSession8, (void **)&cbs8)))
    {
        ICbsSession8_RegisterCbsUIHandler(cbs8, ui);
        ICbsSession8_Release(cbs8);
    }

    hr = open_target_package(cbs, PackageName,
                             (PackageName && PackageName[0]) ? DismPackageName : DismPackageNone, &pkg);
    if (FAILED(hr)) goto done;

    if (!(list_copy = wcsdup(FeatureName))) { hr = E_OUTOFMEMORY; goto done; }
    {
        UINT staged_count = 0;
        for (tok = wcstok(list_copy, L";", &ctx); tok; tok = wcstok(NULL, L";", &ctx))
        {
            ICbsUpdate *upd = NULL;
            if (!tok[0]) continue;
            hr = ICbsPackage_GetUpdate(pkg, tok, &upd);
            if (FAILED(hr)) goto done;
            hr = ICbsUpdate_SetInstallState(upd, RemovePayload ? 1 : 0, CbsInstallStateUninstallRequested);
            ICbsUpdate_Release(upd);
            if (FAILED(hr)) goto done;
            staged_count++;
        }
        if (!staged_count) { hr = E_INVALIDARG; goto done; }
    }

    hr = ICbsSession_Finalize(cbs, &req_action);
    if (SUCCEEDED(hr) && req_action == CbsRequiredActionReboot)
        hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);

done:
    free(list_copy);
    if (ui) ICbsUIHandler_Release(ui);
    if (pkg) ICbsPackage_Release(pkg);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, FeatureName);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismGetCapabilities(DismSession Session, DismCapability **Capability, UINT *Count)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession9 *cbs9 = NULL;
    IEnumCbsCapability *enum_cap = NULL;
    ICbsCapability **caps = NULL;
    UINT count = 0, cap = 0, i;
    DismCapability *arr = NULL;
    BOOL need_uninit = FALSE;
    HRESULT hr;

    TRACE("(%u, %p, %p)\n", Session, Capability, Count);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Capability || !Count) { release_session(sess); return E_INVALIDARG; }
    *Capability = NULL;
    *Count = 0;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = ICbsSession_QueryInterface(cbs, &IID_ICbsSession9, (void **)&cbs9);
    if (FAILED(hr)) goto done;

    hr = ICbsSession9_EnumerateCapabilities(cbs9, 0, NULL, NULL, NULL, 0, 0, &enum_cap);
    if (FAILED(hr)) goto done;

    for (;;)
    {
        ICbsCapability *c = NULL;
        UINT fetched = 0;
        hr = IEnumCbsCapability_Next(enum_cap, 1, &c, &fetched);
        if (FAILED(hr)) goto done;
        if (hr != S_OK || !fetched || !c) { hr = S_OK; break; }
        if (count == cap)
        {
            UINT nc = cap ? cap * 2 : 8;
            ICbsCapability **tmp;
            if ((cap && nc <= cap) || (SIZE_T)nc > SIZE_MAX / sizeof(*caps) ||
                !(tmp = realloc(caps, (SIZE_T)nc * sizeof(*caps))))
            {
                ICbsCapability_Release(c);
                hr = E_OUTOFMEMORY;
                goto done;
            }
            caps = tmp;
            cap = nc;
        }
        caps[count++] = c;
    }

    if (count)
    {
        arr = dism_alloc(count, sizeof(*arr), free_dism_capability);
        if (!arr) { hr = E_OUTOFMEMORY; goto done; }

        for (i = 0; i < count; i++)
        {
            LPWSTR name = NULL;
            CbsInstallState st = CbsInstallStateStaged;
            ICbsCapability_GetProperty(caps[i], CbsPackagePropertyCapabilityIdentity, &name);
            ICbsCapability_GetState(caps[i], &st);
            arr[i].Name = dism_strdup(name);
            arr[i].State = map_cbs_state(st, FALSE);
            CoTaskMemFree(name);
            if (!arr[i].Name) { DismDelete(arr); arr = NULL; hr = E_OUTOFMEMORY; goto done; }
        }
    }

    *Capability = arr;
    *Count = count;

done:
    for (i = 0; i < count; i++)
        ICbsCapability_Release(caps[i]);
    free(caps);
    if (enum_cap) IEnumCbsCapability_Release(enum_cap);
    if (cbs9) ICbsSession9_Release(cbs9);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, L"DismGetCapabilities");
    release_session(sess);
    return hr;
}

static HRESULT find_capability(ICbsSession *cbs, PCWSTR name, ICbsCapability **out_cap)
{
    ICbsSession9 *cbs9 = NULL;
    IEnumCbsCapability *enum_cap = NULL;
    HRESULT hr;

    *out_cap = NULL;
    hr = ICbsSession_QueryInterface(cbs, &IID_ICbsSession9, (void **)&cbs9);
    if (FAILED(hr)) return hr;

    hr = ICbsSession9_EnumerateCapabilities(cbs9, 0, NULL, NULL, NULL, 0, 0, &enum_cap);
    ICbsSession9_Release(cbs9);
    if (FAILED(hr)) return hr;

    hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    for (;;)
    {
        ICbsCapability *c = NULL;
        UINT fetched = 0;
        LPWSTR cname = NULL;
        if (IEnumCbsCapability_Next(enum_cap, 1, &c, &fetched) != S_OK || !fetched || !c)
            break;
        ICbsCapability_GetProperty(c, CbsPackagePropertyCapabilityIdentity, &cname);
        if (cname && !wcsicmp(cname, name))
        {
            CoTaskMemFree(cname);
            *out_cap = c;
            hr = S_OK;
            break;
        }
        CoTaskMemFree(cname);
        ICbsCapability_Release(c);
    }
    IEnumCbsCapability_Release(enum_cap);
    return hr;
}

HRESULT WINAPI DismGetCapabilityInfo(DismSession Session, PCWSTR Name, DismCapabilityInfo **Info)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsCapability *cap_obj = NULL;
    DismCapabilityInfo *info = NULL;
    BOOL need_uninit = FALSE;
    LPWSTR s = NULL;
    CbsInstallState st = CbsInstallStateStaged;
    ULONG dl = 0, inst = 0;
    HRESULT hr;

    TRACE("(%u, %s, %p)\n", Session, debugstr_w(Name), Info);

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Name || !Name[0] || !Info) { release_session(sess); return E_INVALIDARG; }
    *Info = NULL;

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    hr = find_capability(cbs, Name, &cap_obj);
    if (FAILED(hr)) goto done;

    info = dism_alloc(1, sizeof(*info), free_dism_capability_info);
    if (!info) { hr = E_OUTOFMEMORY; goto done; }

    ICbsCapability_GetProperty(cap_obj, CbsPackagePropertyCapabilityIdentity, &s);
    info->Name = dism_strdup(s);
    CoTaskMemFree(s); s = NULL;

    ICbsCapability_GetState(cap_obj, &st);
    info->State = map_cbs_state(st, FALSE);

    ICbsCapability_GetProperty(cap_obj, CbsPackagePropertyDisplayName, &s);
    info->DisplayName = dism_strdup(s);
    CoTaskMemFree(s); s = NULL;

    ICbsCapability_GetProperty(cap_obj, CbsPackagePropertyDescription, &s);
    info->Description = dism_strdup(s);
    CoTaskMemFree(s); s = NULL;

    ICbsCapability_GetDownloadSize(cap_obj, &dl);
    ICbsCapability_GetInstallSize(cap_obj, &inst);
    info->DownloadSize = dl;
    info->InstallSize = inst;

    if (!info->Name || !info->DisplayName || !info->Description)
    {
        DismDelete(info);
        hr = E_OUTOFMEMORY;
        goto done;
    }

    *Info = info;

done:
    if (cap_obj) ICbsCapability_Release(cap_obj);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, Name);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismAddCapability(DismSession Session, PCWSTR Name, BOOL LimitAccess,
                                 PCWSTR *SourcePaths, UINT SourcePathCount, HANDLE CancelEvent,
                                 DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession8 *cbs8 = NULL;
    ICbsCapability *cap_obj = NULL;
    ICbsUIHandler *ui = NULL;
    BOOL need_uninit = FALSE;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    UINT i;
    HRESULT hr;

    TRACE("(%u, %s)\n", Session, debugstr_w(Name));

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Name || !Name[0] || (SourcePathCount && !SourcePaths) || (UserData && !Progress))
    {
        release_session(sess);
        return E_INVALIDARG;
    }

    hr = open_cbs_session(LimitAccess ? CbsSessionOptionUseLocalSourcesOnlyOnMissingPayload : 0,
                          &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    if (SUCCEEDED(ICbsSession_QueryInterface(cbs, &IID_ICbsSession8, (void **)&cbs8)))
    {
        for (i = 0; i < SourcePathCount; i++)
            if (SourcePaths[i] && SourcePaths[i][0]) ICbsSession8_AddSource(cbs8, 0, SourcePaths[i]);
        if ((ui = create_ui_handler(Progress, UserData, CancelEvent)))
            ICbsSession8_RegisterCbsUIHandler(cbs8, ui);
        ICbsSession8_Release(cbs8);
    }

    hr = find_capability(cbs, Name, &cap_obj);
    if (FAILED(hr)) goto done;

    hr = ICbsCapability_InitiateChanges(cap_obj, 0x0c, CbsInstallStateInstalled, NULL);
    if (FAILED(hr)) goto done;

    hr = ICbsSession_Finalize(cbs, &req_action);
    if (SUCCEEDED(hr) && req_action == CbsRequiredActionReboot)
        hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);

done:
    if (ui) ICbsUIHandler_Release(ui);
    if (cap_obj) ICbsCapability_Release(cap_obj);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, Name);
    release_session(sess);
    return hr;
}

HRESULT WINAPI DismRemoveCapability(DismSession Session, PCWSTR Name, HANDLE CancelEvent,
                                    DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    ICbsSession *cbs = NULL;
    ICbsSession8 *cbs8 = NULL;
    ICbsCapability *cap_obj = NULL;
    ICbsUIHandler *ui = NULL;
    BOOL need_uninit = FALSE;
    CbsRequiredAction req_action = CbsRequiredActionNone;
    HRESULT hr;

    TRACE("(%u, %s)\n", Session, debugstr_w(Name));

    hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    dism_clear_last_error();

    if (!Name || !Name[0] || (UserData && !Progress))
    {
        release_session(sess);
        return E_INVALIDARG;
    }

    hr = open_cbs_session(0, &need_uninit, &cbs);
    if (FAILED(hr)) goto done;

    if ((ui = create_ui_handler(Progress, UserData, CancelEvent)) &&
        SUCCEEDED(ICbsSession_QueryInterface(cbs, &IID_ICbsSession8, (void **)&cbs8)))
    {
        ICbsSession8_RegisterCbsUIHandler(cbs8, ui);
        ICbsSession8_Release(cbs8);
    }

    hr = find_capability(cbs, Name, &cap_obj);
    if (FAILED(hr)) goto done;

    hr = ICbsCapability_InitiateChanges(cap_obj, 0x0c, CbsInstallStateStaged, NULL);
    if (FAILED(hr)) goto done;

    hr = ICbsSession_Finalize(cbs, &req_action);
    if (SUCCEEDED(hr) && req_action == CbsRequiredActionReboot)
        hr = HRESULT_FROM_WIN32(ERROR_SUCCESS_REBOOT_REQUIRED);

done:
    if (ui) ICbsUIHandler_Release(ui);
    if (cap_obj) ICbsCapability_Release(cap_obj);
    close_cbs_session(cbs, need_uninit);
    if (FAILED(hr)) dism_set_hr_error(hr, Name);
    release_session(sess);
    return hr;
}

/* ======================== P2 Stub Exports ======================== */

HRESULT WINAPI DismAddDriver(DismSession Session, PCWSTR DriverPath, BOOL ForceUnsigned)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    FIXME("(%u, %s, %d) stub\n", Session, debugstr_w(DriverPath), ForceUnsigned);
    return E_NOTIMPL;
}

HRESULT WINAPI DismAddLanguage(DismSession Session, PCWSTR LanguageName, DWORD Flags,
                               BOOL LimitAccess, PCWSTR *SourcePaths, UINT SourcePathCount,
                               HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    FIXME("(%u, %s, %#lx, %d, %p, %u) stub\n", Session, debugstr_w(LanguageName),
          Flags, LimitAccess, SourcePaths, SourcePathCount);
    return E_NOTIMPL;
}

HRESULT WINAPI DismAddProvisionedAppxPackage(DismSession Session, PCWSTR AppPath,
                                             PCWSTR *DependencyPackages, UINT DependencyPackageCount,
                                             PCWSTR *OptionalPackagePaths, UINT OptionalPackageCount,
                                             PCWSTR *LicensePaths, UINT LicensePathCount,
                                             BOOL SkipLicense, PCWSTR CustomDataPath, PCWSTR Regions,
                                             UINT StubPackageOption)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    FIXME("(%u, %s) stub\n", Session, debugstr_w(AppPath));
    return E_NOTIMPL;
}

HRESULT WINAPI DismApplyUnattend(DismSession Session, PCWSTR UnattendFile, BOOL SingleSession)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    FIXME("(%u, %s, %d) stub\n", Session, debugstr_w(UnattendFile), SingleSession);
    return E_NOTIMPL;
}

HRESULT WINAPI DismCheckImageHealth(DismSession Session, BOOL ScanImage, HANDLE CancelEvent,
                                    DISM_PROGRESS_CALLBACK Progress, PVOID UserData,
                                    DismImageHealthState *ImageHealth)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    if (!ImageHealth || (UserData && !Progress)) { release_session(sess); return E_INVALIDARG; }
    *ImageHealth = DismImageHealthy;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI DismCleanupMountpoints(void)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return S_OK;
}

HRESULT WINAPI DismCommitImage(DismSession Session, DWORD Flags, HANDLE CancelEvent,
                               DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    FIXME("(%u, %#lx) stub\n", Session, Flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DismEnumerateRRMPs(DismSession Session, VOID **Info, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Info) *Info = NULL;
    if (Count) *Count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetDriverInfo(DismSession Session, PCWSTR DriverPath, DismDriver **Driver,
                                 UINT *Count, DismDriverPackage **DriverPackage)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetDrivers(DismSession Session, BOOL AllDrivers,
                              DismDriverPackage **DriverPackage, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (DriverPackage) *DriverPackage = NULL;
    if (Count) *Count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetImageInfo(PCWSTR ImageFilePath, DismImageInfo **ImageInfo, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (ImageInfo) *ImageInfo = NULL;
    if (Count) *Count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetMountedImageInfo(DismMountedImageInfo **MountedImageInfo, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (!MountedImageInfo || !Count) return E_INVALIDARG;
    *MountedImageInfo = NULL;
    *Count = 0;
    return S_OK;
}

HRESULT WINAPI DismGetProvisionedAppxPackages(DismSession Session, DismAppxPackage **Package, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Package) *Package = NULL;
    if (Count) *Count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetRRMPAltitude(DismSession Session, PCWSTR Name, DWORD *Altitude)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetRRMPInfo(DismSession Session, PCWSTR Name, VOID **Info)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetRemoteManagementStatus(DismSession Session, BOOL *Enabled)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismGetReservedStorageState(DismSession Session, DWORD *State)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    if (!State) { release_session(sess); return E_INVALIDARG; }
    *State = DISM_RESERVED_STORAGE_DISABLED;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI DismMountImage(PCWSTR ImageFilePath, PCWSTR MountPath, UINT ImageIndex,
                              PCWSTR ImageName, DismImageIdentifier ImageIdentifier, DWORD Flags,
                              HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismRegisterRRMP(DismSession Session, PCWSTR Name, PCWSTR Path, DWORD Flags,
                                HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    FIXME("(%u, %s, %s, %#lx) stub\n", Session, debugstr_w(Name), debugstr_w(Path), Flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DismRemountImage(PCWSTR MountPath)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismRemoveDriver(DismSession Session, PCWSTR DriverPath)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismRemoveLanguage(DismSession Session, PCWSTR Name, HANDLE CancelEvent,
                                  DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismRemoveProvisionedAppxPackage(DismSession Session, PCWSTR PackageName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismRemoveRRMPAltitude(DismSession Session, PCWSTR Name)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismRestoreImageHealth(DismSession Session, PCWSTR *SourcePaths, UINT SourcePathCount,
                                      BOOL LimitAccess, HANDLE CancelEvent,
                                      DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    if (UserData && !Progress) { release_session(sess); return E_INVALIDARG; }
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI DismSetRRMPAltitude(DismSession Session, PCWSTR Name, DWORD Altitude)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismSetRemoteManagementStatus(DismSession Session, BOOL Enabled)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismSetReservedStorageState(DismSession Session, DWORD State)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI DismUnmountImage(PCWSTR MountPath, DWORD Flags, HANDLE CancelEvent,
                                DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI DismUnregisterRRMP(DismSession Session, PCWSTR Name)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        InitializeCriticalSection(&dism_cs);
        break;
    case DLL_THREAD_DETACH:
        dism_clear_last_error();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            struct dism_error_entry *e, *e2;
            EnterCriticalSection(&dism_cs);
            LIST_FOR_EACH_ENTRY_SAFE(e, e2, &dism_errors, struct dism_error_entry, entry)
            {
                list_remove(&e->entry);
                free(e->message);
                free(e);
            }
            LeaveCriticalSection(&dism_cs);
            DeleteCriticalSection(&dism_cs);
        }
        break;
    }
    return TRUE;
}

/* ======================== Extended _Dism* Exports ======================== */

HRESULT WINAPI _DismOpenSessionEx(PCWSTR ImagePath, PCWSTR WindowsDirectory, PCWSTR SystemDrive,
                                  DWORD Flags, DismSession *Session)
{
    TRACE("(%s, %s, %s, %#lx, %p)\n", debugstr_w(ImagePath), debugstr_w(WindowsDirectory),
          debugstr_w(SystemDrive), Flags, Session);
    return DismOpenSession(ImagePath, WindowsDirectory, SystemDrive, Session);
}

HRESULT WINAPI _DismAddDriverEx(DismSession Session, PCWSTR DriverPath, BOOL ForceUnsigned,
                                HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    return DismAddDriver(Session, DriverPath, ForceUnsigned);
}

HRESULT WINAPI _DismAddPackageEx(DismSession Session, PCWSTR PackagePath, BOOL IgnoreCheck,
                                 BOOL PreventPending, DWORD Flags, PCWSTR *SourcePaths, UINT SourceCount,
                                 BOOL LimitAccess, HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    return DismAddPackage(Session, PackagePath, IgnoreCheck, PreventPending, CancelEvent, Progress, UserData);
}

HRESULT WINAPI _DismRemovePackageEx(DismSession Session, PCWSTR Identifier, DismPackageIdentifier PackageIdentifier,
                                    DWORD Flags, HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    return DismRemovePackage(Session, Identifier, PackageIdentifier, CancelEvent, Progress, UserData);
}

HRESULT WINAPI _DismGetPackageInfoEx(DismSession Session, PCWSTR Identifier,
                                     DismPackageIdentifier PackageIdentifier, DismPackageInfoEx **PackageInfo)
{
    return DismGetPackageInfoEx(Session, Identifier, PackageIdentifier, PackageInfo);
}

HRESULT WINAPI _DismGetPackagesEx(DismSession Session, DWORD Flags, DismPackage **Package, UINT *Count)
{
    return DismGetPackages(Session, Package, Count);
}

HRESULT WINAPI _DismGetCapabilitiesEx(DismSession Session, DWORD Flags, HANDLE CancelEvent,
                                      DISM_PROGRESS_CALLBACK Progress, PVOID UserData,
                                      DismCapability **Capability, UINT *Count)
{
    return DismGetCapabilities(Session, Capability, Count);
}

HRESULT WINAPI _DismGetCapabilityInfoEx(DismSession Session, PCWSTR Name, DWORD Flags,
                                        HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress,
                                        DismCapabilityInfo **Info)
{
    return DismGetCapabilityInfo(Session, Name, Info);
}

HRESULT WINAPI _DismRemoveCapabilityEx(DismSession Session, PCWSTR Name, DWORD Flags,
                                       HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    return DismRemoveCapability(Session, Name, CancelEvent, Progress, UserData);
}

HRESULT WINAPI _DismGetFeaturesEx(DismSession Session, PCWSTR Identifier, DismPackageIdentifier PackageIdentifier,
                                  DWORD Flags, DismFeature **Feature, UINT *Count)
{
    return DismGetFeatures(Session, Identifier, PackageIdentifier, Feature, Count);
}

HRESULT WINAPI _DismEnableDisableFeature(DismSession Session, PCWSTR FeatureName, PCWSTR Identifier,
                                         DismPackageIdentifier PackageIdentifier, BOOL Enable, BOOL LimitAccess,
                                         PCWSTR *SourcePaths, UINT SourcePathCount, BOOL EnableAll,
                                         HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    if (Enable)
        return DismEnableFeature(Session, FeatureName, Identifier, PackageIdentifier, LimitAccess,
                                 SourcePaths, SourcePathCount, EnableAll, CancelEvent, Progress, UserData);
    return DismDisableFeature(Session, FeatureName, Identifier, PackageIdentifier, CancelEvent, Progress, UserData);
}

HRESULT WINAPI _DismGetDriversEx(DismSession Session, BOOL AllDrivers, HANDLE CancelEvent,
                                 DISM_PROGRESS_CALLBACK Progress, DismDriverPackage **DriverPackage, UINT *Count)
{
    return DismGetDrivers(Session, AllDrivers, DriverPackage, Count);
}

HRESULT WINAPI _DismRemoveLanguageEx(DismSession Session, PCWSTR Name, DWORD Flags,
                                     HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    return DismRemoveLanguage(Session, Name, CancelEvent, Progress, UserData);
}

HRESULT WINAPI _DismAddProvisionedAppxPackage(DismSession Session, PCWSTR AppPath,
                                              PCWSTR *DependencyPackages, UINT DependencyPackageCount,
                                              PCWSTR *OptionalPackagePaths, UINT OptionalPackageCount,
                                              PCWSTR *LicensePaths, UINT LicensePathCount,
                                              BOOL SkipLicense, PCWSTR CustomDataPath, PCWSTR Regions,
                                              UINT StubPackageOption)
{
    return DismAddProvisionedAppxPackage(Session, AppPath, DependencyPackages, DependencyPackageCount,
                                         OptionalPackagePaths, OptionalPackageCount, LicensePaths, LicensePathCount,
                                         SkipLicense, CustomDataPath, Regions, StubPackageOption);
}

HRESULT WINAPI _DismAddProvisionedAppxPackageEx(DismSession Session, PCWSTR AppPath,
                                                PCWSTR *DependencyPackages, UINT DependencyPackageCount,
                                                PCWSTR *OptionalPackagePaths, UINT OptionalPackageCount,
                                                PCWSTR *LicensePaths, UINT LicensePathCount,
                                                BOOL SkipLicense, PCWSTR CustomDataPath, PCWSTR Regions,
                                                UINT StubPackageOption, DWORD Flags)
{
    return DismAddProvisionedAppxPackage(Session, AppPath, DependencyPackages, DependencyPackageCount,
                                         OptionalPackagePaths, OptionalPackageCount, LicensePaths, LicensePathCount,
                                         SkipLicense, CustomDataPath, Regions, StubPackageOption);
}

HRESULT WINAPI _DismAddProvisionedAppxPackageEx2(DismSession Session, PCWSTR AppPath,
                                                 PCWSTR *DependencyPackages, UINT DependencyPackageCount,
                                                 PCWSTR *OptionalPackagePaths, UINT OptionalPackageCount,
                                                 PCWSTR *LicensePaths, UINT LicensePathCount,
                                                 BOOL SkipLicense, PCWSTR CustomDataPath, PCWSTR Regions,
                                                 UINT StubPackageOption, DWORD Flags, PVOID Reserved)
{
    return DismAddProvisionedAppxPackage(Session, AppPath, DependencyPackages, DependencyPackageCount,
                                         OptionalPackagePaths, OptionalPackageCount, LicensePaths, LicensePathCount,
                                         SkipLicense, CustomDataPath, Regions, StubPackageOption);
}

HRESULT WINAPI _DismAddGenericAppPackage(DismSession Session, PVOID p2, PVOID p3, PVOID p4, PVOID p5,
                                         PVOID p6, PVOID p7, PVOID p8, PVOID p9, PVOID p10,
                                         PVOID p11, PVOID p12, PVOID p13, PVOID p14, PVOID p15,
                                         PVOID p16, PVOID p17, PVOID p18, PVOID p19)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismAddGenericAppPackage2(DismSession Session, PVOID p2, PVOID p3, PVOID p4, PVOID p5,
                                          PVOID p6, PVOID p7, PVOID p8, PVOID p9, PVOID p10,
                                          PVOID p11, PVOID p12, PVOID p13, PVOID p14, PVOID p15,
                                          PVOID p16, PVOID p17, PVOID p18, PVOID p19, PVOID p20)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetProvisionedAppxPackages(DismSession Session, DismAppxPackage **Package, UINT *Count)
{
    return DismGetProvisionedAppxPackages(Session, Package, Count);
}

HRESULT WINAPI _DismRemoveProvisionedAppxPackage(DismSession Session, PCWSTR PackageName)
{
    return DismRemoveProvisionedAppxPackage(Session, PackageName);
}

HRESULT WINAPI _DismRemoveProvisionedAppxPackageAllUsers(DismSession Session, PCWSTR PackageName, DWORD Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismOptimizeProvisionedAppxPackages(DismSession Session)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismAddAppxPackageFamilyToUninstallBlocklist(DismSession Session, PCWSTR FamilyName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismAddPackageFamilyToUninstallBlocklist(DismSession Session, PCWSTR FamilyName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismRemoveAppxPackageFamilyFromUninstallBlocklist(DismSession Session, PCWSTR FamilyName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismRemovePackageFamilyFromUninstallBlocklist(DismSession Session, PCWSTR FamilyName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismAddProvisionedAppSharedPackageContainer(DismSession Session, PCWSTR Path)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetProvisionedAppSharedPackageContainers(DismSession Session, PVOID *Containers, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Containers) *Containers = NULL;
    if (Count) *Count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismRemoveProvisionedAppSharedPackageContainer(DismSession Session, PCWSTR Name)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetAppXProvisionedDataFile(DismSession Session, PCWSTR CustomDataPath, PCWSTR PackageName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetAppxProvisionedDataFile(DismSession Session, PCWSTR CustomDataPath, PCWSTR PackageName)
{
    return _DismSetAppXProvisionedDataFile(Session, CustomDataPath, PackageName);
}

HRESULT WINAPI _DismGetNonRemovableAppsPolicy(DismSession Session, PVOID *Policy, UINT *Count)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Policy) *Policy = NULL;
    if (Count) *Count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetNonRemovableAppxAppsPolicy(DismSession Session, PVOID *Policy, UINT *Count)
{
    return _DismGetNonRemovableAppsPolicy(Session, Policy, Count);
}

HRESULT WINAPI _DismAddNetAdapter(DismSession Session, PCWSTR InfPath, DWORD Flags, PVOID Reserved)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismApplyCustomDataImage(DismSession Session, PCWSTR CustomDataImage, PCWSTR TargetPath,
                                         BOOL SingleInstance, HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismApplyFfuImage(PCWSTR ImagePath, PCWSTR ApplyPath, PCWSTR PartPath)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismApplyOsImage(PVOID Params, PVOID Reserved)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismApplyProvisioningPackage(DismSession Session, PCWSTR PackagePath, BOOL QuietInstall,
                                             HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetProvisioningPackageInfo(DismSession Session, PCWSTR PackagePath, PVOID *Info)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Info) *Info = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismCaptureOsImage(PVOID Params, PVOID Reserved)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismCaptureSoftwareInventory(DismSession Session, PCWSTR OutputFile, DWORD Flags,
                                             HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismCleanImage(DismSession Session, DWORD Flags, HANDLE CancelEvent,
                               DISM_PROGRESS_CALLBACK Progress, PVOID UserData, PVOID Reserved)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismOptimizeImage(DismSession Session, DWORD Flags, HANDLE CancelEvent,
                                  DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismRevertPendingActions(DismSession Session, HANDLE CancelEvent,
                                         DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismExportDriver(DismSession Session, PCWSTR DestPath, HANDLE CancelEvent,
                                 DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismExportOsImage(PVOID Params, PVOID Reserved)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismExportSource(DismSession Session, PCWSTR CapabilityName, PCWSTR DestPath, DWORD Flags,
                                 HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSplitFfuImage(PCWSTR ImagePath, PCWSTR SplitPath, DWORD PartSize, DWORD Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismStage(DismSession Session)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetCurrentEdition(DismSession Session, DismString **EditionId)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    if (!EditionId) { release_session(sess); return E_INVALIDARG; }
    *EditionId = NULL;
    release_session(sess);
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetTargetEditions(DismSession Session, DismString **Editions, UINT *Count)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    if (!Editions || !Count) { release_session(sess); return E_INVALIDARG; }
    *Editions = NULL;
    *Count = 0;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismGetTargetCompositionEditions(DismSession Session, DismString **Editions, UINT *Count)
{
    return _DismGetTargetEditions(Session, Editions, Count);
}

HRESULT WINAPI _DismGetTargetVirtualEditions(DismSession Session, DWORD Flags, DismString **Editions, UINT *Count)
{
    return _DismGetTargetEditions(Session, Editions, Count);
}

HRESULT WINAPI _DismSetEdition(DismSession Session, PCWSTR EditionId, PCWSTR ProductKey,
                               HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetEdition2(DismSession Session, PCWSTR EditionId, PCWSTR ProductKey,
                                DWORD Flags, HANDLE CancelEvent, DISM_PROGRESS_CALLBACK Progress)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetEffectiveSystemUILanguage(DismSession Session, DismString **Language)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Language) *Language = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetInstallLanguage(DismSession Session, DismString **Language)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Language) *Language = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetKCacheBinaryValue(DismSession Session, PCWSTR Name, BYTE **Data, DWORD *Size)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Data) *Data = NULL;
    if (Size) *Size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetKCacheDwordValue(DismSession Session, PCWSTR Name, DWORD *Value)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Value) *Value = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetKCacheStringValue(DismSession Session, PCWSTR Name, DismString **Value)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Value) *Value = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetLastCBSSessionID(DismSession Session, DismString **SessionId)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (SessionId) *SessionId = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetStateFromCBSSessionID(DismSession Session, PCWSTR SessionId, DWORD *State, DWORD *Extra)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (State) *State = 0;
    if (Extra) *Extra = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetOSUninstallWindow(DismSession Session, DWORD *Days)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    if (!Days) { release_session(sess); return E_INVALIDARG; }
    *Days = 10;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismSetOSUninstallWindow(DismSession Session, DWORD Days)
{
    struct dism_session_entry *sess;
    HRESULT hr = acquire_session(Session, &sess);
    if (FAILED(hr)) return hr;
    release_session(sess);
    return S_OK;
}

HRESULT WINAPI _DismInitiateOSUninstall(DismSession Session, DWORD Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismRemoveOSUninstall(DismSession Session)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetOsInfo(DismSession Session, PVOID *OsInfo)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (OsInfo) *OsInfo = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetProductKeyInfo(DismSession Session, PCWSTR ProductKey, PVOID *KeyInfo, DWORD *Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (KeyInfo) *KeyInfo = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetProductKey(DismSession Session, PCWSTR ProductKey)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismValidateProductKey(DismSession Session, PCWSTR ProductKey)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetRegistryMountPoint(DismSession Session, PCWSTR HiveName, DismString **MountPoint)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (MountPoint) *MountPoint = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismClearRemoteManagementStatus(DismSession Session, DWORD Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetRemoteManagementStatusEx(DismSession Session, DWORD Flags, BOOL *Enabled)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (Enabled) *Enabled = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetRemoteManagementStatusEx(DismSession Session, BOOL Enabled, DWORD Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetTargetPath(DismSession Session, DismString **TargetPath)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (TargetPath) *TargetPath = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetTargetPath(DismSession Session, PCWSTR TargetPath)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetTemplateAbsolutePath(DismSession Session, PCWSTR TemplatePath, DWORD p3, DWORD p4,
                                            DWORD p5, DWORD p6, DismString **AbsPath)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (AbsPath) *AbsPath = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetTemplateString(DismSession Session, DismString **TemplateStr)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (TemplateStr) *TemplateStr = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetTemplateString(DismSession Session, PCWSTR TemplateStr)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismGetUsedSpace(DismSession Session, PCWSTR Path, ULONGLONG *UsedSpace)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    if (UsedSpace) *UsedSpace = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetAllIntlSettings(DismSession Session, PCWSTR Locale)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetIntlSettings(DismSession Session, PCWSTR SysLocale, PCWSTR UserLocale,
                                    PCWSTR InputLocale, PCWSTR UILanguage, PCWSTR UIFallback)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetSkuIntlDefaults(DismSession Session, PCWSTR Locale)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetFirstBootCommandLine(DismSession Session, PCWSTR CommandLine, DWORD Flags)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetKeyboardLayeredDriver(DismSession Session, DWORD DriverType)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSetMachineName(DismSession Session, PCWSTR MachineName)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return E_NOTIMPL;
}

HRESULT WINAPI _DismSysprepCleanup(DismSession Session, DWORD Flags, HANDLE CancelEvent,
                                   DISM_PROGRESS_CALLBACK Progress, PVOID UserData, PVOID Reserved)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return S_OK;
}

HRESULT WINAPI _DismSysprepGeneralize(DismSession Session, DWORD Flags, DWORD Mode, HANDLE CancelEvent,
                                      DISM_PROGRESS_CALLBACK Progress, PVOID UserData, PVOID Reserved)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return S_OK;
}

HRESULT WINAPI _DismSysprepSpecialize(DismSession Session, DWORD Flags, HANDLE CancelEvent,
                                      DISM_PROGRESS_CALLBACK Progress, PVOID UserData)
{
    HRESULT hr = check_initialized();
    if (FAILED(hr)) return hr;
    return S_OK;
}
