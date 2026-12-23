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

#include <wctype.h>
#include "cbscore_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(cbscore);

struct pending_pkg_entry
{
    struct list entry;
    struct cbs_package_data *data;
    ICbsUIHandler *handler;
};

struct pending_cap_entry
{
    struct list entry;
    WCHAR *feature_name;
    CbsInstallState target_state;
    ICbsUIHandler *handler;
};

struct cbs_session_impl
{
    ICbsSession10 ICbsSession10_iface;
    LONG ref;
    CRITICAL_SECTION cs;
    BOOL initialized;
    BOOL read_only;
    BOOL finalizing;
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
    struct list pending_caps;
};

static LONG session_seq;

static inline struct cbs_session_impl *impl_from_ICbsSession10(ICbsSession10 *iface)
{
    return CONTAINING_RECORD(iface, struct cbs_session_impl, ICbsSession10_iface);
}

BOOL cbs_session_try_addref(ICbsSession *iface)
{
    struct cbs_session_impl *This;
    LONG cur;

    if (!iface) return FALSE;
    This = impl_from_ICbsSession10((ICbsSession10 *)iface);
    for (;;)
    {
        cur = InterlockedCompareExchange(&This->ref, 0, 0);
        if (cur <= 0) return FALSE;
        if (InterlockedCompareExchange(&This->ref, cur + 1, cur) == cur)
            return TRUE;
    }
}

BOOL cbs_session_is_initialized(struct cbs_session_impl *session) { return session && session->initialized; }
BOOL cbs_session_is_readonly(struct cbs_session_impl *session) { return session && session->read_only; }
BOOL cbs_session_is_finalized(struct cbs_session_impl *session) { return session && (session->finalized || session->finalizing); }
const WCHAR *cbs_session_get_client_id(struct cbs_session_impl *session) { return session ? session->client_id : NULL; }

void cbs_session_lock(struct cbs_session_impl *session)
{
    if (session) EnterCriticalSection(&session->cs);
}

void cbs_session_unlock(struct cbs_session_impl *session)
{
    if (session) LeaveCriticalSection(&session->cs);
}

void cbs_session_addref(struct cbs_session_impl *session)
{
    if (session) ICbsSession10_AddRef(&session->ICbsSession10_iface);
}

void cbs_session_release(struct cbs_session_impl *session)
{
    if (session) ICbsSession10_Release(&session->ICbsSession10_iface);
}

/* Caller must hold session->cs */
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
    cbs_package_data_addref(data);
    e->data = data;
    if (handler)
    {
        e->handler = handler;
        ICbsUIHandler_AddRef(handler);
    }
    list_add_tail(&session->pending_pkgs, &e->entry);
    return S_OK;
}

/* Caller must hold session->cs */
HRESULT cbs_session_register_capability_change(struct cbs_session_impl *session,
                                               const WCHAR *feature_name,
                                               CbsInstallState target_state,
                                               ICbsUIHandler *handler)
{
    struct pending_cap_entry *c;

    if (!session || !feature_name || !feature_name[0]) return E_INVALIDARG;
    LIST_FOR_EACH_ENTRY(c, &session->pending_caps, struct pending_cap_entry, entry)
    {
        if (!wcsicmp(c->feature_name, feature_name))
        {
            c->target_state = target_state;
            if (handler)
            {
                ICbsUIHandler_AddRef(handler);
                if (c->handler) ICbsUIHandler_Release(c->handler);
                c->handler = handler;
            }
            return S_OK;
        }
    }
    if (!(c = calloc(1, sizeof(*c)))) return E_OUTOFMEMORY;
    if (!(c->feature_name = wcsdup(feature_name)))
    {
        free(c);
        return E_OUTOFMEMORY;
    }
    c->target_state = target_state;
    if (handler)
    {
        c->handler = handler;
        ICbsUIHandler_AddRef(handler);
    }
    list_add_tail(&session->pending_caps, &c->entry);
    return S_OK;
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
        struct pending_cap_entry *c, *c2;
        UINT i;

        EnterCriticalSection(&cbs_global_cs);
        if (This->is_offline && cbs_active_offline_session == (ICbsSession *)iface)
            cbs_active_offline_session = NULL;
        LeaveCriticalSection(&cbs_global_cs);

        LIST_FOR_EACH_ENTRY_SAFE(e, e2, &This->pending_pkgs, struct pending_pkg_entry, entry)
        {
            list_remove(&e->entry);
            if (e->handler) ICbsUIHandler_Release(e->handler);
            cbs_package_data_free(e->data);
            free(e);
        }
        LIST_FOR_EACH_ENTRY_SAFE(c, c2, &This->pending_caps, struct pending_cap_entry, entry)
        {
            list_remove(&c->entry);
            if (c->handler) ICbsUIHandler_Release(c->handler);
            free(c->feature_name);
            free(c);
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
        DeleteCriticalSection(&This->cs);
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
    WCHAR sid_buf[64], *client_dup = NULL, *sid_dup = NULL, *boot_dup = NULL, *win_dup = NULL;

    TRACE("flags=%#x client=%s boot=%s win=%s\n", dwFlags, debugstr_w(pszClientID),
          debugstr_w(pszBootDrive), debugstr_w(pszWindowsFolder));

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
        boot_dup = wcsdup(pszBootDrive);
        win_dup = wcsdup(pszWindowsFolder);
        if (!boot_dup || !win_dup)
        {
            free(boot_dup);
            free(win_dup);
            return E_OUTOFMEMORY;
        }
    }

    client_dup = wcsdup(pszClientID);
    swprintf(sid_buf, ARRAY_SIZE(sid_buf), L"%lu_%ld", GetCurrentProcessId(), InterlockedIncrement(&session_seq));
    sid_dup = wcsdup(sid_buf);
    if (!client_dup || !sid_dup)
    {
        free(boot_dup);
        free(win_dup);
        free(client_dup);
        free(sid_dup);
        return E_OUTOFMEMORY;
    }

    EnterCriticalSection(&This->cs);
    if (This->initialized)
    {
        LeaveCriticalSection(&This->cs);
        free(boot_dup);
        free(win_dup);
        free(client_dup);
        free(sid_dup);
        return CBS_E_ALREADY_INITIALIZED;
    }

    if (has_boot)
    {
        EnterCriticalSection(&cbs_global_cs);
        if (cbs_active_offline_session)
        {
            LeaveCriticalSection(&cbs_global_cs);
            LeaveCriticalSection(&This->cs);
            free(boot_dup);
            free(win_dup);
            free(client_dup);
            free(sid_dup);
            return CBS_E_BUSY;
        }
        cbs_active_offline_session = (ICbsSession *)iface;
        LeaveCriticalSection(&cbs_global_cs);
        This->is_offline = TRUE;
        This->boot_drive = boot_dup;
        This->windows_folder = win_dup;
    }

    This->flags = dwFlags;
    This->read_only = (dwFlags & CbsSessionOptionLoadHistorical) != 0;
    This->compression_enabled = (dwFlags & CbsSessionOptionDisableCompression) == 0;
    This->client_id = client_dup;
    This->session_id = sid_dup;
    This->initialized = TRUE;
    This->state = CbsSessionStateReady;
    This->current_phase = 0;
    This->completed = FALSE;
    This->status_hr = S_OK;
    LeaveCriticalSection(&This->cs);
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

static UINT update_name_hash_ci(const WCHAR *s)
{
    UINT h = 2166136261u;
    for (; *s; s++)
    {
        WCHAR c = *s;
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        else if (c >= 0x80) c = towlower(c);
        h ^= (UINT)c;
        h *= 16777619u;
    }
    return h;
}

static struct cbs_update_data *find_update_in_ht(struct cbs_update_data **ht, UINT cap, const WCHAR *name)
{
    UINT mask = cap - 1;
    UINT slot = update_name_hash_ci(name) & mask;

    while (ht[slot])
    {
        if (!wcsicmp(ht[slot]->name, name))
            return ht[slot];
        slot = (slot + 1) & mask;
    }
    return NULL;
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

static HRESULT save_foundation_feature_state(const WCHAR *feature_name, CbsInstallState target)
{
    WCHAR *found_id = cbs_get_foundation_identity();
    HKEY hroot, hpkg, hupd;
    HRESULT hr = CBS_E_OPEN_FAILED;

    if (!found_id) return E_OUTOFMEMORY;
    if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hroot, NULL))
    {
        if (!RegCreateKeyExW(hroot, found_id, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hpkg, NULL))
        {
            if (!RegCreateKeyExW(hpkg, L"Updates", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hupd, NULL))
            {
                DWORD st = (DWORD)cbs_install_state_to_state(target);
                if (!RegSetValueExW(hupd, feature_name, 0, REG_DWORD, (const BYTE *)&st, sizeof(st)))
                    hr = S_OK;
                else
                    hr = E_ACCESSDENIED;
                RegCloseKey(hupd);
            }
            RegCloseKey(hpkg);
        }
        RegCloseKey(hroot);
    }
    free(found_id);
    return hr;
}

struct cap_snapshot
{
    WCHAR *feature_name;
    CbsInstallState target_state;
};

static HRESULT WINAPI session_FinalizeEx(ICbsSession10 *iface, UINT dwFlags, CbsRequiredAction *pRequiredAction)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    struct pending_pkg_entry *pe, *pe2;
    struct pending_cap_entry *ce, *ce2;
    struct cbs_package_data **pkg_snap = NULL;
    struct cap_snapshot *cap_snap = NULL;
    UINT pkg_count = 0, cap_count = 0, i;
    ICbsUIHandler *handler = NULL;
    WCHAR *client_id_copy = NULL;
    INT inst = 0;
    HRESULT hr = S_OK;
    BOOL initiated = FALSE, reboot_req = FALSE;

    if (!pRequiredAction) return E_POINTER;
    *pRequiredAction = CbsRequiredActionNone;

    ICbsSession10_AddRef(iface);

    EnterCriticalSection(&This->cs);
    if (!This->initialized) { LeaveCriticalSection(&This->cs); ICbsSession10_Release(iface); return CBS_E_NOT_INITIALIZED; }
    if (This->read_only)    { LeaveCriticalSection(&This->cs); ICbsSession10_Release(iface); return CBS_E_SESSION_READONLY; }
    if (This->finalized)    { LeaveCriticalSection(&This->cs); ICbsSession10_Release(iface); return CBS_E_SESSION_FINALIZED; }
    if (This->finalizing)   { LeaveCriticalSection(&This->cs); ICbsSession10_Release(iface); return CBS_E_BUSY; }

    This->finalizing = TRUE;
    This->state = CbsSessionStateStarted;

    handler = This->ui_handler;
    LIST_FOR_EACH_ENTRY(pe, &This->pending_pkgs, struct pending_pkg_entry, entry)
    {
        if (!handler && pe->handler) handler = pe->handler;
        pkg_count++;
    }
    LIST_FOR_EACH_ENTRY(ce, &This->pending_caps, struct pending_cap_entry, entry)
    {
        if (!handler && ce->handler) handler = ce->handler;
        cap_count++;
    }
    if (handler) ICbsUIHandler_AddRef(handler);

    if (This->client_id && !(client_id_copy = wcsdup(This->client_id)))
        hr = E_OUTOFMEMORY;

    if (SUCCEEDED(hr) && pkg_count)
    {
        if (!(pkg_snap = calloc(pkg_count, sizeof(*pkg_snap))))
            hr = E_OUTOFMEMORY;
        else
        {
            i = 0;
            LIST_FOR_EACH_ENTRY(pe, &This->pending_pkgs, struct pending_pkg_entry, entry)
            {
                cbs_package_data_addref(pe->data);
                pkg_snap[i++] = pe->data;
            }
        }
    }
    if (SUCCEEDED(hr) && cap_count)
    {
        if (!(cap_snap = calloc(cap_count, sizeof(*cap_snap))))
            hr = E_OUTOFMEMORY;
        else
        {
            i = 0;
            LIST_FOR_EACH_ENTRY(ce, &This->pending_caps, struct pending_cap_entry, entry)
            {
                cap_snap[i].feature_name = wcsdup(ce->feature_name);
                cap_snap[i].target_state = ce->target_state;
                if (!cap_snap[i].feature_name) { hr = E_OUTOFMEMORY; break; }
                i++;
            }
        }
    }
    LeaveCriticalSection(&This->cs);

    if (FAILED(hr))
    {
        EnterCriticalSection(&This->cs);
        This->finalizing = FALSE;
        LeaveCriticalSection(&This->cs);
        goto release_snap;
    }

    InterlockedIncrement(&cbs_executing_count);
    set_servicing_in_progress(1);

    /* Validate parent dependencies for all staged feature enablements before mutating anything */
    for (i = 0; i < pkg_count; i++)
    {
        struct cbs_update_data *u;
        struct cbs_update_data **upd_ht = NULL;
        UINT upd_count = 0, need_check = 0, ht_cap = 0;

        LIST_FOR_EACH_ENTRY(u, &pkg_snap[i]->updates, struct cbs_update_data, entry)
        {
            upd_count++;
            if (u->has_pending_change && u->requested_state == CbsInstallStateInstallRequested &&
                u->parent && u->parent[0])
                need_check++;
        }
        if (!need_check) continue;

        if (upd_count > 8 && upd_count <= (0x40000000u / 2))
        {
            ht_cap = 32;
            while ((UINT64)upd_count * 10 >= (UINT64)ht_cap * 7) ht_cap <<= 1;
            upd_ht = calloc(ht_cap, sizeof(*upd_ht));
            if (upd_ht)
            {
                UINT mask = ht_cap - 1;
                LIST_FOR_EACH_ENTRY(u, &pkg_snap[i]->updates, struct cbs_update_data, entry)
                {
                    UINT slot;
                    if (!u->name) continue;
                    slot = update_name_hash_ci(u->name) & mask;
                    while (upd_ht[slot]) slot = (slot + 1) & mask;
                    upd_ht[slot] = u;
                }
            }
        }

        LIST_FOR_EACH_ENTRY(u, &pkg_snap[i]->updates, struct cbs_update_data, entry)
        {
            if (u->has_pending_change && u->requested_state == CbsInstallStateInstallRequested &&
                u->parent && u->parent[0])
            {
                struct cbs_update_data *parent = upd_ht
                    ? find_update_in_ht(upd_ht, ht_cap, u->parent)
                    : find_update_in_pkg(pkg_snap[i], u->parent);
                if (parent && !update_will_be_enabled(parent))
                {
                    free(upd_ht);
                    hr = CBS_E_PARENT_NOT_INSTALLED;
                    goto done;
                }
            }
        }
        free(upd_ht);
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

    EnterCriticalSection(&This->cs);
    This->state = CbsSessionStateStaged;
    LeaveCriticalSection(&This->cs);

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
    for (i = 0; i < pkg_count; i++)
    {
        struct cbs_package_data *pkg = pkg_snap[i];
        struct cbs_update_data *u;
        BOOL dirty = FALSE;

        if (pkg->has_pending_change)
        {
            if (pkg->target_state == CbsInstallStateAbsent ||
                pkg->target_state == CbsInstallStateUninstallRequested)
            {
                hr = cbs_delete_package_from_registry(pkg->identity_str);
                if (FAILED(hr)) goto done;
                pkg->current_state = CbsInstallStateAbsent;
                pkg->has_pending_change = FALSE;
                continue;
            }
            if (pkg->target_state == CbsInstallStateInstalled ||
                pkg->target_state == CbsInstallStatePermanent)
            {
                hr = cbs_apply_package_payload(pkg);
                if (FAILED(hr)) goto done;
                pkg->current_state = pkg->target_state;
                if (pkg->restart && !wcsicmp(pkg->restart, L"Required"))
                    reboot_req = TRUE;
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
        {
            hr = cbs_save_package_to_registry(pkg, client_id_copy);
            if (FAILED(hr)) goto done;
        }
    }

    /* Commit pending capability changes */
    for (i = 0; i < cap_count; i++)
    {
        hr = save_foundation_feature_state(cap_snap[i].feature_name, cap_snap[i].target_state);
        if (FAILED(hr)) goto done;
    }

    if (handler)
    {
        inst = 0;
        ICbsUIHandler_Progress(handler, CbsInstallStateInstalled, 100, 100, &inst);
    }

done:
    if (handler && initiated)
        ICbsUIHandler_Terminate(handler);

    if (InterlockedDecrement(&cbs_executing_count) == 0)
        set_servicing_in_progress(0);

    {
        SYSTEMTIME st;
        WCHAR tbuf[64], *time_dup;
        GetSystemTime(&st);
        swprintf(tbuf, ARRAY_SIZE(tbuf), L"%04u/%02u/%02u/%02u:%02u:%02u",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        time_dup = wcsdup(tbuf);

        EnterCriticalSection(&This->cs);
        if (reboot_req) This->reboot_required = TRUE;
        This->finalizing = FALSE;
        This->finalized = TRUE;
        This->completed = TRUE;
        This->current_phase = 1;
        This->status_hr = hr;
        This->state = SUCCEEDED(hr) ? CbsSessionStateComplete : CbsSessionStateInterrupted;
        free(This->completion_time);
        This->completion_time = time_dup;
        if (SUCCEEDED(hr) && This->reboot_required)
            *pRequiredAction = CbsRequiredActionReboot;

        LIST_FOR_EACH_ENTRY_SAFE(pe, pe2, &This->pending_pkgs, struct pending_pkg_entry, entry)
        {
            list_remove(&pe->entry);
            if (pe->handler) ICbsUIHandler_Release(pe->handler);
            cbs_package_data_free(pe->data);
            free(pe);
        }
        LIST_FOR_EACH_ENTRY_SAFE(ce, ce2, &This->pending_caps, struct pending_cap_entry, entry)
        {
            list_remove(&ce->entry);
            if (ce->handler) ICbsUIHandler_Release(ce->handler);
            free(ce->feature_name);
            free(ce);
        }
        LeaveCriticalSection(&This->cs);
    }

release_snap:
    if (pkg_snap)
    {
        for (i = 0; i < pkg_count; i++)
            cbs_package_data_free(pkg_snap[i]);
        free(pkg_snap);
    }
    if (cap_snap)
    {
        for (i = 0; i < cap_count; i++)
            free(cap_snap[i].feature_name);
        free(cap_snap);
    }
    free(client_id_copy);
    if (handler) ICbsUIHandler_Release(handler);
    ICbsSession10_Release(iface);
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

    EnterCriticalSection(&This->cs);
    if (!This->initialized) { LeaveCriticalSection(&This->cs); return CBS_E_NOT_INITIALIZED; }
    if (This->read_only)    { LeaveCriticalSection(&This->cs); return CBS_E_SESSION_READONLY; }
    if (This->finalized || This->finalizing) { LeaveCriticalSection(&This->cs); return CBS_E_SESSION_FINALIZED; }
    LeaveCriticalSection(&This->cs);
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
        cbs_free_str(id_str);
        return E_INVALIDARG;
    }

    if (!wcsicmp(id_str, L"@Foundation"))
        resolved_id = cbs_get_foundation_identity();
    else
        resolved_id = wcsdup(id_str);
    cbs_free_str(id_str);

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
                DWORD val = 0;
                dsz = sizeof(val);
                type = 0;
                if (!RegQueryValueExW(hsub, L"Visibility", NULL, &type, (BYTE *)&val, &dsz) &&
                    type == REG_DWORD && dsz == sizeof(val))
                    vis = val;
                dsz = sizeof(val);
                type = 0;
                if (!RegQueryValueExW(hsub, L"CurrentState", NULL, &type, (BYTE *)&val, &dsz) &&
                    type == REG_DWORD && dsz == sizeof(val))
                    st = val;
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

    EnterCriticalSection(&This->cs);
    if (!This->initialized)
    {
        LeaveCriticalSection(&This->cs);
        return CBS_E_NOT_INITIALIZED;
    }
    *pCurrentPhase = This->current_phase;
    *pLastSuccessfulSessionState = This->state;
    *pbCompleted = This->completed;
    *phrStatus = This->status_hr;
    LeaveCriticalSection(&This->cs);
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
    LPWSTR out = NULL;
    HRESULT hr = S_OK;

    if (!ppszValue) return E_POINTER;
    *ppszValue = NULL;
    if (prop < 1 || prop > 35) return E_INVALIDARG;

    EnterCriticalSection(&This->cs);
    if (!This->initialized)
    {
        LeaveCriticalSection(&This->cs);
        return CBS_E_NOT_INITIALIZED;
    }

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
        if (!This->store_analyzed) hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        else val = (prop == CbsSessionPropertyCleanupRecommended) ? L"false" : L"0";
        break;
    case CbsSessionPropertySessionCompletionTime:
        if (!This->completed || !This->completion_time) hr = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        else val = This->completion_time;
        break;
    case CbsSessionPropertyRepairNeeded:       val = L"false"; break;
    default:                                   val = L""; break;
    }

    if (SUCCEEDED(hr))
    {
        out = cbs_alloc_str(val);
        if (!out) hr = E_OUTOFMEMORY;
    }
    LeaveCriticalSection(&This->cs);

    *ppszValue = out;
    return hr;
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
    if (!(copy = wcsdup(pszSourcePath))) return E_OUTOFMEMORY;

    EnterCriticalSection(&This->cs);
    if (!This->initialized)
    {
        LeaveCriticalSection(&This->cs);
        free(copy);
        return CBS_E_NOT_INITIALIZED;
    }
    if (!(tmp = realloc(This->sources, (This->source_count + 1) * sizeof(*tmp))))
    {
        LeaveCriticalSection(&This->cs);
        free(copy);
        return E_OUTOFMEMORY;
    }
    This->sources = tmp;
    This->sources[This->source_count++] = copy;
    LeaveCriticalSection(&This->cs);
    return S_OK;
}

static HRESULT WINAPI session_RegisterCbsUIHandler(ICbsSession10 *iface, ICbsUIHandler *pUIHandler)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);
    ICbsUIHandler *old;

    if (!pUIHandler) return E_POINTER;
    ICbsUIHandler_AddRef(pUIHandler);
    EnterCriticalSection(&This->cs);
    old = This->ui_handler;
    This->ui_handler = pUIHandler;
    LeaveCriticalSection(&This->cs);
    if (old) ICbsUIHandler_Release(old);
    return S_OK;
}

static HRESULT WINAPI session_CreateWindowsUpdatePackage(ICbsSession10 *iface, UINT dwOptions,
                                                         LPCWSTR pszSource, GUID guid, UINT unk4,
                                                         CbsPackageType eType, LPCWSTR pszSourcePath,
                                                         LPCWSTR pszSandboxPath, UINT unk8,
                                                         IUnknown *pUnk9, USHORT unk10,
                                                         IUnknown **ppPackage)
{
    if (!ppPackage) return E_POINTER;
    *ppPackage = NULL;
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
    WCHAR *copy = NULL;

    if (prop < 1 || prop > 19) return E_INVALIDARG;
    if (!pszValue) return E_POINTER;

    if (prop == CbsSessionPropertyReport && !(copy = wcsdup(pszValue)))
        return E_OUTOFMEMORY;

    EnterCriticalSection(&This->cs);
    if (!This->initialized)
    {
        LeaveCriticalSection(&This->cs);
        free(copy);
        return CBS_E_NOT_INITIALIZED;
    }
    if (This->read_only)
    {
        LeaveCriticalSection(&This->cs);
        free(copy);
        return CBS_E_SESSION_READONLY;
    }
    if (This->finalized || This->finalizing)
    {
        LeaveCriticalSection(&This->cs);
        free(copy);
        return CBS_E_SESSION_FINALIZED;
    }
    if (prop == CbsSessionPropertyReport)
    {
        free(This->report);
        This->report = copy;
        copy = NULL;
    }
    LeaveCriticalSection(&This->cs);
    free(copy);
    return S_OK;
}

static HRESULT WINAPI session_PerformOperation(ICbsSession10 *iface, UINT dwFlags,
                                               CbsOperationType eOperationType)
{
    struct cbs_session_impl *This = impl_from_ICbsSession10(iface);

    if (eOperationType < 1 || eOperationType > 13) return E_INVALIDARG;

    EnterCriticalSection(&This->cs);
    if (!This->initialized)                  { LeaveCriticalSection(&This->cs); return CBS_E_NOT_INITIALIZED; }
    if (This->read_only)                     { LeaveCriticalSection(&This->cs); return CBS_E_SESSION_READONLY; }
    if (This->finalized || This->finalizing) { LeaveCriticalSection(&This->cs); return CBS_E_SESSION_FINALIZED; }
    if (This->performed_op)                  { LeaveCriticalSection(&This->cs); return E_INVALIDARG; }

    This->performed_op = TRUE;
    if (eOperationType == CbsOperationTypeAnalyzeStore)
        This->store_analyzed = TRUE;
    else if (eOperationType == CbsOperationTypeReserveReboot)
        This->reboot_required = TRUE;
    LeaveCriticalSection(&This->cs);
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
    InitializeCriticalSection(&obj->cs);
    list_init(&obj->pending_pkgs);
    list_init(&obj->pending_caps);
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
