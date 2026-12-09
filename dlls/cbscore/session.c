/*
 * Component-Based Servicing Core Engine - ICbsSession..ICbsSession10 & ClassFactory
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

#include "cbscore_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(cbscore);

struct pending_pkg_entry
{
    struct list entry;
    struct cbs_package_data *data;
    ICbsUIHandler *handler;
};

struct cbs_session_impl
{
    ICbsSession10 ICbsSession10_iface;
    LONG ref;
    BOOL initialized;
    BOOL read_only;
    BOOL finalized;
    BOOL completed;
    BOOL is_offline;
    BOOL performed_op;
    BOOL store_analyzed;
    BOOL compression_enabled;
    BOOL reboot_required;
    UINT flags;
    UINT enhanced_options;
    UINT current_phase;
    CbsSessionState state;
    HRESULT status_hr;
    WCHAR *client_id;
    WCHAR *session_id;
    WCHAR *boot_drive;
    WCHAR *windows_folder;
    WCHAR *error_detail;
    WCHAR *report;
    WCHAR *completion_time;
    WCHAR **sources;
    UINT source_count;
    ICbsUIHandler *ui_handler;
    struct list pending_pkgs;
};

static LONG session_seq;

static inline struct cbs_session_impl *impl_from_ICbsSession10(ICbsSession10 *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_session_impl, ICbsSession10_iface);
}

BOOL cbs_session_is_initialized(struct cbs_session_impl *session) { return session && session->initialized; }
BOOL cbs_session_is_readonly(struct cbs_session_impl *session) { return session && session->read_only; }
BOOL cbs_session_is_finalized(struct cbs_session_impl *session) { return session && session->finalized; }
const WCHAR *cbs_session_get_client_id(struct cbs_session_impl *session) { return session ? session->client_id : NULL; }

void cbs_session_addref(struct cbs_session_impl *session)
{
    if (session) ICbsSession10_AddRef(&session->ICbsSession10_iface);
}

void cbs_session_release(struct cbs_session_impl *session)
{
    if (session) ICbsSession10_Release(&session->ICbsSession10_iface);
}

HRESULT cbs_session_register_package(struct cbs_session_impl *session, struct cbs_package_data *data,
                                     ICbsUIHandler *handler)
{
    struct pending_pkg_entry *e;

    if (!session || !data) return E_INVALIDARG;
    LIST_FOR_EACH_ENTRY(e, &session->pending_pkgs, struct pending_pkg_entry, entry)
    {
        if (e->data == data)
        {
            if (handler)
            {
                ICbsUIHandler_AddRef(handler);
                if (e->handler) ICbsUIHandler_Release(e->handler);
                e->handler = handler;
            }
            return S_OK;
        }
    }
    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->data = data;
    if (handler)
    {
        e->handler = handler;
        ICbsUIHandler_AddRef(handler);
    }
    list_add_tail(&session->pending_pkgs, &e->entry);
    return S_OK;
}

void cbs_session_unregister_package(struct cbs_session_impl *session, struct cbs_package_data *data)
{
    struct pending_pkg_entry *e, *e2;
    if (!session || !data) return;
    LIST_FOR_EACH_ENTRY_SAFE(e, e2, &session->pending_pkgs, struct pending_pkg_entry, entry)
    {
        if (e->data == data)
        {
            list_remove(&e->entry);
            if (e->handler) ICbsUIHandler_Release(e->handler);
            free(e);
        }
    }
}

static HRESULT WINAPI session_QueryInterface(ICbsSession10 *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICbsSession) ||
        IsEqualIID(riid, &IID_ICbsSession7) ||
        IsEqualIID(riid, &IID_ICbsSession8) ||
        IsEqualIID(riid, &IID_ICbsSession9) ||
        IsEqualIID(riid, &IID_ICbsSession10))
    {
        *ppv = iface;
        ICbsSession10_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI session_AddRef(ICbsSession10 *iface)
{
    return InterlockedIncrement(&impl_from_ICbsSession10(iface)->ref);
}

static ULONG WINAPI session_Release(ICbsSession10 *iface)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref)
    {
        struct pending_pkg_entry *e, *e2;
        UINT i;

        EnterCriticalSection(&cbs_global_cs);
        if (This->is_offline && cbs_active_offline_session == (ICbsSession *)iface)
            cbs_active_offline_session = NULL;
        LeaveCriticalSection(&cbs_global_cs);

        LIST_FOR_EACH_ENTRY_SAFE(e, e2, &This->pending_pkgs, struct pending_pkg_entry, entry)
        {
            list_remove(&e->entry);
            if (e->handler) ICbsUIHandler_Release(e->handler);
            free(e);
        }
        if (This->ui_handler) ICbsUIHandler_Release(This->ui_handler);
        for (i = 0; i < This->source_count; i++) free(This->sources[i]);
        free(This->sources);
        free(This->client_id);
        free(This->session_id);
        free(This->boot_drive);
        free(This->windows_folder);
        free(This->error_detail);
        free(This->report);
        free(This->completion_time);
        free(This);
        cbs_host_instance_destroyed();
    }
    return ref;
}

static HRESULT WINAPI session_InitializeEx(ICbsSession10 *iface, UINT dwFlags, LPCWSTR pszClientID,
                                           LPCWSTR pszBootDrive, LPCWSTR pszWindowsFolder,
                                           LPCWSTR pszExternalDirectory)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    BOOL has_boot = (pszBootDrive && pszBootDrive[0]);
    BOOL has_win = (pszWindowsFolder && pszWindowsFolder[0]);
    WCHAR sid_buf[64];

    TRACE("flags=%#x client=%s boot=%s win=%s\n", dwFlags, debugstr_w(pszClientID),
          debugstr_w(pszBootDrive), debugstr_w(pszWindowsFolder));

    if (This->initialized)
        return CBS_E_ALREADY_INITIALIZED;

    if (!pszClientID || !pszClientID[0])
        return E_INVALIDARG;

    /* Mutually exclusive compression bits */
    if ((dwFlags & CbsSessionOptionEnableCompression) && (dwFlags & CbsSessionOptionDisableCompression))
        return E_INVALIDARG;

    /* Mutually exclusive NoPend & DelayExecutionIfPendRequired */
    if ((dwFlags & CbsSessionOptionNoPend) && (dwFlags & CbsSessionOptionDelayExecutionIfPendRequired))
        return E_INVALIDARG;

    /* BootDrive and WindowsFolder must both be omitted (online) or both be provided (offline) */
    if (has_boot != has_win)
        return E_INVALIDARG;

    if (has_boot)
    {
        DWORD attrs = GetFileAttributesW(pszWindowsFolder);
        if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
            return CBS_E_IMAGE_NOT_ACCESSIBLE;

        EnterCriticalSection(&cbs_global_cs);
        if (cbs_active_offline_session)
        {
            LeaveCriticalSection(&cbs_global_cs);
            return CBS_E_BUSY;
        }
        cbs_active_offline_session = (ICbsSession *)iface;
        LeaveCriticalSection(&cbs_global_cs);
        This->is_offline = TRUE;
        This->boot_drive = wcsdup(pszBootDrive);
        This->windows_folder = wcsdup(pszWindowsFolder);
    }

    This->flags = dwFlags;
    This->read_only = (dwFlags & CbsSessionOptionLoadHistorical) != 0;
    This->compression_enabled = (dwFlags & CbsSessionOptionDisableCompression) == 0;
    This->client_id = wcsdup(pszClientID);
    swprintf(sid_buf, ARRAY_SIZE(sid_buf), L"%lu_%ld", GetCurrentProcessId(), InterlockedIncrement(&session_seq));
    This->session_id = wcsdup(sid_buf);
    if (!This->client_id || !This->session_id)
        return E_OUTOFMEMORY;

    This->initialized = TRUE;
    This->state = CbsSessionStateReady;
    This->current_phase = 0;
    This->completed = FALSE;
    This->status_hr = S_OK;
    return S_OK;
}

static HRESULT WINAPI session_Initialize(ICbsSession10 *iface, UINT dwFlags, LPCWSTR pszClientID,
                                         LPCWSTR pszBootDrive, LPCWSTR pszWindowsFolder)
{
    return session_InitializeEx(iface, dwFlags, pszClientID, pszBootDrive, pszWindowsFolder, NULL);
}

static void set_servicing_in_progress(DWORD val)
{
    HKEY hkey;
    if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_INTERFACE, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hkey, NULL))
    {
        RegSetValueExW(hkey, L"ServicingInProgress", 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
        RegCloseKey(hkey);
    }
}

static struct cbs_update_data *find_update_in_pkg(struct cbs_package_data *pkg, const WCHAR *name)
{
    struct cbs_update_data *u;
    LIST_FOR_EACH_ENTRY(u, &pkg->updates, struct cbs_update_data, entry)
    {
        if (!wcsicmp(u->name, name)) return u;
    }
    return NULL;
}

static BOOL update_will_be_enabled(struct cbs_update_data *u)
{
    if (u->has_pending_change)
    {
        if (u->requested_state == CbsInstallStateInstallRequested) return TRUE;
        if (u->requested_state == CbsInstallStateUninstallRequested) return FALSE;
    }
    return u->current_state == CbsInstallStateInstalled || u->current_state == CbsInstallStatePermanent;
}

static void sync_wcf_cdf_registry(const WCHAR *feature_name, BOOL enabled)
{
    HKEY hkey;
    DWORD val = enabled ? 1 : 0;
    if (wcsnicmp(feature_name, L"WCF-", 4)) return;
    if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\CDF\\v4.0",
                         0, NULL, 0, KEY_ALL_ACCESS, NULL, &hkey, NULL))
    {
        RegSetValueExW(hkey, feature_name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
        RegCloseKey(hkey);
    }
}

static HRESULT WINAPI session_FinalizeEx(ICbsSession10 *iface, UINT dwFlags, CbsRequiredAction *pRequiredAction)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    struct pending_pkg_entry *pe;
    ICbsUIHandler *handler = This->ui_handler;
    INT inst = 0;
    HRESULT hr = S_OK;
    BOOL initiated = FALSE;

    if (!pRequiredAction) return E_POINTER;
    *pRequiredAction = CbsRequiredActionNone;

    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    if (This->read_only) return CBS_E_SESSION_READONLY;
    if (This->finalized) return CBS_E_SESSION_FINALIZED;

    /* Pick first package-specific UI handler if none was registered on the session */
    if (!handler)
    {
        LIST_FOR_EACH_ENTRY(pe, &This->pending_pkgs, struct pending_pkg_entry, entry)
        {
            if (pe->handler) { handler = pe->handler; break; }
        }
    }

    InterlockedIncrement(&cbs_executing_count);
    set_servicing_in_progress(1);
    This->state = CbsSessionStateStarted;

    /* Validate parent dependencies for all staged feature enablements before mutating anything */
    LIST_FOR_EACH_ENTRY(pe, &This->pending_pkgs, struct pending_pkg_entry, entry)
    {
        struct cbs_update_data *u;
        LIST_FOR_EACH_ENTRY(u, &pe->data->updates, struct cbs_update_data, entry)
        {
            if (u->has_pending_change && u->requested_state == CbsInstallStateInstallRequested &&
                u->parent && u->parent[0])
            {
                struct cbs_update_data *parent = find_update_in_pkg(pe->data, u->parent);
                if (parent && !update_will_be_enabled(parent))
                {
                    hr = CBS_E_PARENT_NOT_INSTALLED;
                    goto done;
                }
            }
        }
    }

    if (handler)
    {
        IEnumCbsUpdate *empty_enum = NULL;
        cbs_enum_update_create(NULL, 0, &empty_enum);
        inst = 0;
        hr = ICbsUIHandler_Initiate(handler, empty_enum, &inst);
        if (empty_enum) IEnumCbsUpdate_Release(empty_enum);
        initiated = TRUE;
        if (FAILED(hr) || inst != 0)
        {
            hr = CBS_E_CANCEL;
            goto done;
        }
        inst = 0;
        hr = ICbsUIHandler_Progress(handler, CbsInstallStateStaging, 25, 100, &inst);
        if (FAILED(hr) || inst != 0)
        {
            hr = CBS_E_CANCEL;
            goto done;
        }
    }

    This->state = CbsSessionStateStaged;

    if (handler)
    {
        inst = 0;
        hr = ICbsUIHandler_Progress(handler, CbsInstallStateStaging, 50, 100, &inst);
        if (FAILED(hr) || inst != 0)
        {
            hr = CBS_E_CANCEL;
            goto done;
        }
    }

    /* Commit all pending package and update changes */
    LIST_FOR_EACH_ENTRY(pe, &This->pending_pkgs, struct pending_pkg_entry, entry)
    {
        struct cbs_package_data *pkg = pe->data;
        struct cbs_update_data *u;
        BOOL dirty = FALSE;

        if (pkg->has_pending_change)
        {
            if (pkg->target_state == CbsInstallStateAbsent ||
                pkg->target_state == CbsInstallStateUninstallRequested)
            {
                cbs_delete_package_from_registry(pkg->identity_str);
                pkg->current_state = CbsInstallStateAbsent;
                pkg->has_pending_change = FALSE;
                continue;
            }
            if (pkg->target_state == CbsInstallStateInstalled ||
                pkg->target_state == CbsInstallStatePermanent)
            {
                cbs_apply_package_payload(pkg);
                pkg->current_state = pkg->target_state;
                if (pkg->restart && !wcsicmp(pkg->restart, L"Required"))
                    This->reboot_required = TRUE;
                dirty = TRUE;
            }
            else if (pkg->target_state == CbsInstallStateStaged ||
                     pkg->target_state == CbsInstallStateResolved)
            {
                pkg->current_state = pkg->target_state;
                dirty = TRUE;
            }
            pkg->has_pending_change = FALSE;
        }

        LIST_FOR_EACH_ENTRY(u, &pkg->updates, struct cbs_update_data, entry)
        {
            if (!u->has_pending_change) continue;
            if (u->requested_state == CbsInstallStateInstallRequested)
            {
                u->current_state = CbsInstallStateInstalled;
                sync_wcf_cdf_registry(u->name, TRUE);
                dirty = TRUE;
            }
            else if (u->requested_state == CbsInstallStateUninstallRequested)
            {
                u->current_state = (u->requested_options & 1) ? CbsInstallStateAbsent : CbsInstallStateStaged;
                sync_wcf_cdf_registry(u->name, FALSE);
                dirty = TRUE;
            }
            else if (u->requested_state == CbsInstallStateDefault)
            {
                const struct cbs_feature_def *def = cbs_find_builtin_feature(u->name);
                u->current_state = def ? cbs_state_to_install_state(def->default_state) : CbsInstallStateStaged;
                dirty = TRUE;
            }
            u->has_pending_change = FALSE;
            u->requested_state = u->current_state;
            u->requested_options = 0;
        }

        if (dirty)
            cbs_save_package_to_registry(pkg, This->client_id);
    }

    if (handler)
    {
        inst = 0;
        ICbsUIHandler_Progress(handler, CbsInstallStateInstalled, 100, 100, &inst);
    }

done:
    if (handler && initiated)
        ICbsUIHandler_Terminate(handler);

    set_servicing_in_progress(0);
    InterlockedDecrement(&cbs_executing_count);

    This->finalized = TRUE;
    This->completed = TRUE;
    This->current_phase = 1;
    This->status_hr = hr;
    This->state = SUCCEEDED(hr) ? CbsSessionStateComplete : CbsSessionStateInterrupted;

    {
        SYSTEMTIME st;
        WCHAR tbuf[64];
        GetSystemTime(&st);
        swprintf(tbuf, ARRAY_SIZE(tbuf), L"%04u/%02u/%02u/%02u:%02u:%02u",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        free(This->completion_time);
        This->completion_time = wcsdup(tbuf);
    }

    if (SUCCEEDED(hr) && This->reboot_required)
        *pRequiredAction = CbsRequiredActionReboot;
    return hr;
}

static HRESULT WINAPI session_Finalize(ICbsSession10 *iface, CbsRequiredAction *pRequiredAction)
{
    return session_FinalizeEx(iface, 0, pRequiredAction);
}

static HRESULT WINAPI session_CreatePackage(ICbsSession10 *iface, UINT dwOptions, CbsPackageType ePackageType,
                                            LPCWSTR pszSourcePath, LPCWSTR pszSandboxPath, IUnknown **ppPackage)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    struct cbs_package_data *data = NULL;
    HRESULT hr;

    if (!ppPackage) return E_POINTER;
    *ppPackage = NULL;

    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    if (This->read_only) return CBS_E_SESSION_READONLY;
    if (ePackageType > CbsPackageTypeExpandedWithMum) return E_INVALIDARG;
    if (dwOptions & ~0xffu) return E_INVALIDARG;

    hr = cbs_load_package_from_source(ePackageType, pszSourcePath, pszSandboxPath, &data);
    if (FAILED(hr)) return hr;

    hr = cbs_package_create(This, data, ppPackage);
    if (FAILED(hr)) cbs_package_data_free(data);
    return hr;
}

static HRESULT WINAPI session_OpenPackage(ICbsSession10 *iface, UINT dwOptions, ICbsIdentity *pPackageIdentity,
                                          LPCWSTR pszSourcePath, IUnknown **ppPackage)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    struct cbs_package_data *data = NULL;
    LPWSTR id_str = NULL;
    WCHAR *resolved_id = NULL;
    HRESULT hr;

    if (!pPackageIdentity || !ppPackage) return E_POINTER;
    *ppPackage = NULL;

    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    if (dwOptions & ~0x5u) return E_INVALIDARG;

    hr = ICbsIdentity_SaveAsStringId(pPackageIdentity, &id_str);
    if (FAILED(hr)) return hr;
    if (!id_str || !id_str[0])
    {
        CoTaskMemFree(id_str);
        return E_INVALIDARG;
    }

    if (!wcsicmp(id_str, L"@Foundation"))
        resolved_id = cbs_get_foundation_identity();
    else
        resolved_id = wcsdup(id_str);
    CoTaskMemFree(id_str);

    if (!resolved_id) return CBS_E_OPEN_FAILED;

    hr = cbs_load_package_from_registry(resolved_id, &data);
    free(resolved_id);
    if (FAILED(hr)) return hr;

    hr = cbs_package_create(This, data, ppPackage);
    if (FAILED(hr)) cbs_package_data_free(data);
    return hr;
}

static HRESULT WINAPI session_EnumeratePackages(ICbsSession10 *iface, UINT dwOptions,
                                                IEnumCbsIdentity **ppPackageList)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    HKEY hroot;
    ICbsIdentity **arr = NULL;
    UINT count = 0, cap = 0, i;
    DWORD idx = 0;
    HRESULT hr = S_OK;
    BOOL include_hidden = (dwOptions == 0x10 || dwOptions == 0x1b0);
    BOOL installed_only = (dwOptions == 0x70);

    if (!ppPackageList) return E_POINTER;
    *ppPackageList = NULL;
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;

    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_READ, &hroot))
    {
        WCHAR subkey[260];
        for (;;)
        {
            DWORD len = ARRAY_SIZE(subkey);
            LONG r = RegEnumKeyExW(hroot, idx++, subkey, &len, NULL, NULL, NULL, NULL);
            HKEY hsub;
            DWORD vis = 1, st = CbsStateInstalled, type = 0, dsz;
            ICbsIdentity *id;

            if (r == ERROR_NO_MORE_ITEMS) break;
            if (r != ERROR_SUCCESS) continue;

            if (!RegOpenKeyExW(hroot, subkey, 0, KEY_READ, &hsub))
            {
                dsz = sizeof(vis);
                RegQueryValueExW(hsub, L"Visibility", NULL, &type, (BYTE *)&vis, &dsz);
                dsz = sizeof(st);
                RegQueryValueExW(hsub, L"CurrentState", NULL, &type, (BYTE *)&st, &dsz);
                RegCloseKey(hsub);
            }

            if (!include_hidden && vis == 2) continue;
            if (installed_only && st != CbsStateInstalled && st != CbsStatePermanent) continue;

            if (count == cap)
            {
                UINT new_cap = cap ? cap * 2 : 16;
                ICbsIdentity **tmp = realloc(arr, new_cap * sizeof(*arr));
                if (!tmp) { hr = E_OUTOFMEMORY; break; }
                arr = tmp;
                cap = new_cap;
            }
            if (SUCCEEDED(cbs_identity_create_from_string(subkey, &id)))
                arr[count++] = id;
        }
        RegCloseKey(hroot);
    }

    if (SUCCEEDED(hr))
        hr = cbs_enum_identity_create(arr, count, ppPackageList);
    for (i = 0; i < count; i++)
        ICbsIdentity_Release(arr[i]);
    free(arr);
    return hr;
}

static HRESULT WINAPI session_CreateCbsIdentity(ICbsSession10 *iface, ICbsIdentity **ppIdentity)
{
    return cbs_identity_create(ppIdentity);
}

static HRESULT WINAPI session_GetStatus(ICbsSession10 *iface, UINT *pCurrentPhase,
                                        CbsSessionState *pLastSuccessfulSessionState,
                                        BOOL *pbCompleted, HRESULT *phrStatus)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);

    if (!pCurrentPhase || !pLastSuccessfulSessionState || !pbCompleted || !phrStatus)
        return E_POINTER;
    if (!This->initialized)
        return CBS_E_NOT_INITIALIZED;

    *pCurrentPhase = This->current_phase;
    *pLastSuccessfulSessionState = This->state;
    *pbCompleted = This->completed;
    *phrStatus = This->status_hr;
    return S_OK;
}

static HRESULT WINAPI session_Resume(ICbsSession10 *iface, ICbsUIHandler *pUIHandler)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    return S_OK;
}

static HRESULT WINAPI session_GetSessionId(ICbsSession10 *iface, LPWSTR *ppszIdentity)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);

    if (!ppszIdentity) return E_POINTER;
    *ppszIdentity = NULL;
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    *ppszIdentity = cbs_alloc_str(This->session_id);
    return *ppszIdentity ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI session_GetProperty(ICbsSession10 *iface, CbsSessionProperty prop, LPWSTR *ppszValue)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    const WCHAR *val = L"";

    if (!ppszValue) return E_POINTER;
    *ppszValue = NULL;
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    if (prop < 1 || prop > 35) return E_INVALIDARG;

    switch (prop)
    {
    case CbsSessionPropertyRebootRequired:     val = This->reboot_required ? L"true" : L"false"; break;
    case CbsSessionPropertyErrorDetail:        val = This->error_detail ? This->error_detail : L""; break;
    case CbsSessionPropertyUnserviceable:      val = L"false"; break;
    case CbsSessionPropertyCompressionEnabled: val = This->compression_enabled ? L"true" : L"false"; break;
    case CbsSessionPropertyReport:             val = This->report ? This->report : L""; break;
    case CbsSessionPropertyStoreCorrupt:       val = L"false"; break;
    case CbsSessionPropertyInRepairOperation:  val = L"false"; break;
    case CbsSessionPropertyVolatileSize:
    case CbsSessionPropertyNonVolatileSize:
    case CbsSessionPropertySharedWithWindowsSize:
    case CbsSessionPropertyExplorerSize:
    case CbsSessionPropertyLastScavengeTime:
    case CbsSessionPropertySupersededCount:
    case CbsSessionPropertyCleanupRecommended:
        if (!This->store_analyzed) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        val = (prop == CbsSessionPropertyCleanupRecommended) ? L"false" : L"0";
        break;
    case CbsSessionPropertySessionCompletionTime:
        if (!This->completed || !This->completion_time) return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        val = This->completion_time;
        break;
    case CbsSessionPropertyRepairNeeded:       val = L"false"; break;
    default:                                   val = L""; break;
    }

    *ppszValue = cbs_alloc_str(val);
    return *ppszValue ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI session_AddPhaseBreak(ICbsSession10 *iface)
{
    return E_NOTIMPL;
}

static HRESULT WINAPI session_AddSource(ICbsSession10 *iface, UINT dwOptions, LPCWSTR pszSourcePath)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    WCHAR **tmp, *copy;

    if (!pszSourcePath) return E_POINTER;
    if (!pszSourcePath[0] || (dwOptions & ~0x3u)) return E_INVALIDARG;
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;

    if (!(copy = wcsdup(pszSourcePath))) return E_OUTOFMEMORY;
    if (!(tmp = realloc(This->sources, (This->source_count + 1) * sizeof(*tmp))))
    {
        free(copy);
        return E_OUTOFMEMORY;
    }
    This->sources = tmp;
    This->sources[This->source_count++] = copy;
    return S_OK;
}

static HRESULT WINAPI session_RegisterCbsUIHandler(ICbsSession10 *iface, ICbsUIHandler *pUIHandler)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);

    if (!pUIHandler) return E_POINTER;
    ICbsUIHandler_AddRef(pUIHandler);
    if (This->ui_handler) ICbsUIHandler_Release(This->ui_handler);
    This->ui_handler = pUIHandler;
    return S_OK;
}

static HRESULT WINAPI session_CreateWindowsUpdatePackage(ICbsSession10 *iface, UINT dwOptions,
                                                         LPCWSTR pszSource, GUID guid, UINT unk4,
                                                         CbsPackageType eType, LPCWSTR pszSourcePath,
                                                         LPCWSTR pszSandboxPath, UINT unk8,
                                                         IUnknown *pUnk9, USHORT unk10,
                                                         IUnknown **ppPackage)
{
    if (eType == CbsPackageTypeManifest) return E_NOTIMPL;
    return session_CreatePackage(iface, dwOptions, eType, pszSourcePath, pszSandboxPath, ppPackage);
}

static HRESULT WINAPI session_EnumerateCapabilities(ICbsSession10 *iface, UINT dwSourceFilter,
                                                    LPCWSTR szNamespace, LPCWSTR szLang, LPCWSTR szArch,
                                                    ULONG dwMajor, ULONG dwMinor,
                                                    IEnumCbsCapability **ppCapabilityList)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    ICbsCapability *caps[1] = { NULL };
    UINT count = 0;
    HRESULT hr;

    if (!ppCapabilityList) return E_POINTER;
    *ppCapabilityList = NULL;
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;

    if (!szNamespace || !szNamespace[0] || !wcsicmp(szNamespace, L"NetFX3"))
    {
        hr = cbs_capability_create(This, L"NetFX3~~~~",
                                   L"Microsoft .NET Framework 3.5.1",
                                   L"Includes .NET 2.0 and 3.0",
                                   L"NetFx3", 73400320, 218103808, &caps[0]);
        if (FAILED(hr)) return hr;
        count = 1;
    }

    hr = cbs_enum_capability_create(caps, count, ppCapabilityList);
    if (caps[0]) ICbsCapability_Release(caps[0]);
    return hr;
}

static HRESULT WINAPI session_CreateExternalStagingExecutor(ICbsSession10 *iface, IUnknown **ppExecutor)
{
    if (!ppExecutor) return E_POINTER;
    *ppExecutor = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI session_ObserveSessions(ICbsSession10 *iface, UINT dwOptions,
                                              ICbsSessionObserverListener *pListener,
                                              IEnumCbsSession **ppSessions)
{
    if (!ppSessions) return E_POINTER;
    *ppSessions = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI session_GetActivities(ICbsSession10 *iface, INT64 dwOptions,
                                            IEnumCbsActivity **ppEnumActivities)
{
    if (!ppEnumActivities) return E_POINTER;
    *ppEnumActivities = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI session_SetEnhancedOptions(ICbsSession10 *iface, UINT dwOptions)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    This->enhanced_options = dwOptions;
    return S_OK;
}

static HRESULT WINAPI session_SetProperty(ICbsSession10 *iface, CbsSessionProperty prop, LPCWSTR pszValue)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);

    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    if (prop < 1 || prop > 19) return E_INVALIDARG;
    if (!pszValue) return E_POINTER;

    if (prop == CbsSessionPropertyReport)
    {
        free(This->report);
        This->report = wcsdup(pszValue);
    }
    return S_OK;
}

static HRESULT WINAPI session_PerformOperation(ICbsSession10 *iface, UINT dwFlags,
                                               CbsOperationType eOperationType)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);

    if (!This->initialized) return CBS_E_NOT_INITIALIZED;
    if (This->read_only) return CBS_E_SESSION_READONLY;
    if (eOperationType < 1 || eOperationType > 13) return E_INVALIDARG;
    if (This->performed_op) return E_INVALIDARG;

    This->performed_op = TRUE;
    if (eOperationType == CbsOperationTypeAnalyzeStore)
        This->store_analyzed = TRUE;
    else if (eOperationType == CbsOperationTypeReserveReboot)
        This->reboot_required = TRUE;
    return S_OK;
}

static const ICbsSession10Vtbl cbs_session10_vtbl =
{
    session_QueryInterface,
    session_AddRef,
    session_Release,
    session_Initialize,
    session_Finalize,
    session_CreatePackage,
    session_OpenPackage,
    session_EnumeratePackages,
    session_CreateCbsIdentity,
    session_GetStatus,
    session_Resume,
    session_GetSessionId,
    session_GetProperty,
    session_AddPhaseBreak,
    session_FinalizeEx,
    session_AddSource,
    session_RegisterCbsUIHandler,
    session_CreateWindowsUpdatePackage,
    session_EnumerateCapabilities,
    session_InitializeEx,
    session_CreateExternalStagingExecutor,
    session_ObserveSessions,
    session_GetActivities,
    session_SetEnhancedOptions,
    session_SetProperty,
    session_PerformOperation,
};

HRESULT cbs_session_create(REFIID riid, void **ppv)
{
    struct cbs_session_impl *obj;
    HRESULT hr;

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!(obj = calloc(1, sizeof(*obj)))) return E_OUTOFMEMORY;
    obj->ICbsSession10_iface.lpVtbl = &cbs_session10_vtbl;
    obj->ref = 1;
    obj->state = CbsSessionStateUnknown;
    list_init(&obj->pending_pkgs);
    cbs_host_instance_created();

    hr = ICbsSession10_QueryInterface(&obj->ICbsSession10_iface, riid, ppv);
    ICbsSession10_Release(&obj->ICbsSession10_iface);
    return hr;
}

/* ======================== IClassFactory ======================== */

struct cbs_class_factory
{
    IClassFactory IClassFactory_iface;
    LONG ref;
};

static inline struct cbs_class_factory *impl_from_IClassFactory(IClassFactory *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_class_factory, IClassFactory_iface);
}

static HRESULT WINAPI cf_QueryInterface(IClassFactory *iface, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) || IsEqualIID(riid, &IID_IClassFactory))
    {
        *ppv = iface;
        IClassFactory_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cf_AddRef(IClassFactory *iface)
{
    return InterlockedIncrement(&impl_from_IClassFactory(iface)->ref);
}

static ULONG WINAPI cf_Release(IClassFactory *iface)
{
    struct cbs_class_factory *This = impl_from_IClassFactory(iface);
    ULONG ref = InterlockedDecrement(&This->ref);
    if (!ref) free(This);
    return ref;
}

static HRESULT WINAPI cf_CreateInstance(IClassFactory *iface, IUnknown *pUnkOuter, REFIID riid, void **ppv)
{
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (pUnkOuter) return CLASS_E_NOAGGREGATION;
    return cbs_session_create(riid, ppv);
}

static HRESULT WINAPI cf_LockServer(IClassFactory *iface, BOOL fLock)
{
    if (fLock) cbs_host_lock_process();
    else cbs_host_unlock_process();
    return S_OK;
}

static const IClassFactoryVtbl cbs_class_factory_vtbl =
{
    cf_QueryInterface,
    cf_AddRef,
    cf_Release,
    cf_CreateInstance,
    cf_LockServer,
};

HRESULT cbs_class_factory_create(IClassFactory **out)
{
    struct cbs_class_factory *cf;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!(cf = calloc(1, sizeof(*cf)))) return E_OUTOFMEMORY;
    cf->IClassFactory_iface.lpVtbl = &cbs_class_factory_vtbl;
    cf->ref = 1;
    *out = &cf->IClassFactory_iface;
    return S_OK;
}
