/*
 * Windows Firewall Policy IO Manager - policy store, GPO, Hyper-V & DKA
 *
 * Copyright 2026 Wine contributors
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

#include "fwpolicyiomgr_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwpolicyiomgr);

#define POLIO_STORE_MAGIC 0x46575053 /* FWPS */

typedef struct polio_store
{
    DWORD magic;
    DWORD store_type;
    DWORD access_right;
    DWORD flags;
    WCHAR *machine;
} POLIO_STORE;

static CRITICAL_SECTION gp_ext_cs;
static CRITICAL_SECTION_DEBUG gp_ext_cs_debug =
{
    0, 0, &gp_ext_cs,
    { &gp_ext_cs_debug.ProcessLocksList, &gp_ext_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": gp_ext_cs") }
};
static CRITICAL_SECTION gp_ext_cs = { &gp_ext_cs_debug, -1, 0, 0, 0, 0 };

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

/* =========================================================================
 * Policy store handle management
 * ========================================================================= */

HRESULT WINAPI FwOpenPolicyStore(DWORD store_type, DWORD access_right, const WCHAR *machine, void **out_store)
{
    POLIO_STORE *store;

    TRACE("(%lu, %lu, %s, %p)\n", store_type, access_right, debugstr_w(machine), out_store);
    if (!out_store)
        return E_INVALIDARG;
    *out_store = NULL;
    store = polio_alloc(sizeof(*store));
    if (!store)
        return E_OUTOFMEMORY;
    store->magic = POLIO_STORE_MAGIC;
    store->store_type = store_type;
    store->access_right = access_right;
    if (machine)
        store->machine = polio_strdup(machine);
    *out_store = store;
    return S_OK;
}

HRESULT WINAPI FwOpenOfflinePolicyStore(const WCHAR *path, DWORD store_type, DWORD access_right, void **out_store)
{
    return FwOpenPolicyStore(store_type, access_right, path, out_store);
}

HRESULT WINAPI FwOpenAppCDbPolicyStore(DWORD access_right, DWORD flags, void **out_store)
{
    return FwOpenPolicyStore(0, access_right, NULL, out_store);
}

HRESULT WINAPI FwClosePolicyStore(void *handle)
{
    POLIO_STORE *store = handle;

    TRACE("(%p)\n", handle);
    if (!store || store->magic != POLIO_STORE_MAGIC)
        return E_INVALIDARG;
    store->magic = 0;
    polio_free(store->machine);
    polio_free(store);
    return S_OK;
}

HRESULT WINAPI FwCreateLocalTempStore(DWORD flags, DWORD access_right, void **out_store)
{
    return FwOpenPolicyStore(flags, access_right, NULL, out_store);
}

HRESULT WINAPI FwDestroyLocalTempStore(void *handle)
{
    return FwClosePolicyStore(handle);
}

/* =========================================================================
 * Rules, Sets & Configuration
 * ========================================================================= */

HRESULT WINAPI FwAddRule(void *store, DWORD type, const void *rule)
{
    FIXME("(%p, %lu, %p) stub\n", store, type, rule);
    if (!store || !rule)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FwSetRule(void *store, DWORD type, const void *rule)
{
    FIXME("(%p, %lu, %p) stub\n", store, type, rule);
    if (!store || !rule)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FwGetRule(void *store, DWORD type, const WCHAR *rule_id, void **out_rule)
{
    FIXME("(%p, %lu, %s, %p) stub\n", store, type, debugstr_w(rule_id), out_rule);
    if (out_rule) *out_rule = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI FwDeleteRule(void *store, DWORD type, const WCHAR *rule_id)
{
    FIXME("(%p, %lu, %s) stub\n", store, type, debugstr_w(rule_id));
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwDeleteAllRules(void *store, DWORD type)
{
    FIXME("(%p, %lu) stub\n", store, type);
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwEnumRules(void *store, DWORD type, DWORD profiles, DWORD flags,
                           WORD version, DWORD *out_count, void **out_rules)
{
    FIXME("(%p, %lu, %#lx, %#lx, %#x, %p, %p) stub\n", store, type, profiles, flags,
          version, out_count, out_rules);
    if (out_count) *out_count = 0;
    if (out_rules) *out_rules = NULL;
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwAddSet(void *store, DWORD type, DWORD phase, const void *set)
{
    FIXME("(%p, %lu, %lu, %p) stub\n", store, type, phase, set);
    return (store && set) ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwSetSet(void *store, DWORD type, DWORD phase, const void *set)
{
    FIXME("(%p, %lu, %lu, %p) stub\n", store, type, phase, set);
    return (store && set) ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwDeleteSet(void *store, DWORD type, DWORD phase, const WCHAR *set_id)
{
    FIXME("(%p, %lu, %lu, %s) stub\n", store, type, phase, debugstr_w(set_id));
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwDeleteAllSets(void *store, DWORD type, DWORD phase)
{
    FIXME("(%p, %lu, %lu) stub\n", store, type, phase);
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwEnumSets(void *store, DWORD type, DWORD phase, DWORD flags,
                          WORD version, DWORD *out_count, void **out_sets)
{
    FIXME("(%p, %lu, %lu, %#lx, %#x, %p, %p) stub\n", store, type, phase, flags,
          version, out_count, out_sets);
    if (out_count) *out_count = 0;
    if (out_sets) *out_sets = NULL;
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwGetConfig(void *store, DWORD cfg_id, DWORD profile, BYTE *buf, DWORD *buf_size)
{
    FIXME("(%p, %lu, %#lx, %p, %p) stub\n", store, cfg_id, profile, buf, buf_size);
    if (!store || !buf_size)
        return E_INVALIDARG;
    if (buf && *buf_size >= sizeof(DWORD))
        *(DWORD *)buf = 0;
    *buf_size = sizeof(DWORD);
    return S_OK;
}

HRESULT WINAPI FwSetConfig(void *store, DWORD cfg_id, DWORD profile, const BYTE *buf, DWORD buf_size)
{
    FIXME("(%p, %lu, %#lx, %p, %lu) stub\n", store, cfg_id, profile, buf, buf_size);
    return store ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwGetGlobalConfig(void *store, DWORD cfg_id, DWORD flags, BYTE *buf,
                                 DWORD *buf_size, DWORD *origin)
{
    FIXME("(%p, %lu, %#lx, %p, %p, %p) stub\n", store, cfg_id, flags, buf, buf_size, origin);
    if (!buf_size)
        return E_INVALIDARG;
    if (buf && *buf_size >= sizeof(DWORD))
        *(DWORD *)buf = 0;
    *buf_size = sizeof(DWORD);
    if (origin) *origin = 0;
    return S_OK;
}

HRESULT WINAPI FwSetGlobalConfig(void *store, DWORD cfg_id, DWORD flags, const BYTE *buf,
                                 DWORD buf_size, void *reserved)
{
    FIXME("(%p, %lu, %#lx, %p, %lu, %p) stub\n", store, cfg_id, flags, buf, buf_size, reserved);
    return S_OK;
}

HRESULT WINAPI FwGetGlobalConfigFromLocalTempStore(void *store, DWORD cfg_id, BYTE *buf, DWORD *buf_size)
{
    return FwGetGlobalConfig(store, cfg_id, 0, buf, buf_size, NULL);
}

HRESULT WINAPI FwSetGlobalConfigInLocalTempStore(void *store, DWORD cfg_id, const BYTE *buf, DWORD buf_size)
{
    return FwSetGlobalConfig(store, cfg_id, 0, buf, buf_size, NULL);
}

HRESULT WINAPI FwRuleResolveFlags(void *store, DWORD type, DWORD flags, void *rule, DWORD *out_flags)
{
    FIXME("(%p, %lu, %#lx, %p, %p) stub\n", store, type, flags, rule, out_flags);
    if (out_flags) *out_flags = 0;
    return S_OK;
}

HRESULT WINAPI FwSetResolveFlags(void *store, DWORD type, DWORD phase, void *set, DWORD *out_flags)
{
    FIXME("(%p, %lu, %lu, %p, %p) stub\n", store, type, phase, set, out_flags);
    if (out_flags) *out_flags = 0;
    return S_OK;
}

HRESULT WINAPI FwCountAuthAppRules(void *store, DWORD profiles, DWORD *count)
{
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI FwCountGlobalOpenPortRules(void *store, DWORD profiles, DWORD *count)
{
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI FwFindMatchingOpenPortRule(void *store, WORD port, DWORD proto, void **out_rule)
{
    if (out_rule) *out_rule = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI GetRemoteAdminSettings(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI FwMigrateLegacySettings(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI FwMigrateLegacyAuthenticatedBypassSddl(const WCHAR *sddl, WCHAR **out_sddl)
{
    if (!out_sddl)
        return E_INVALIDARG;
    *out_sddl = polio_strdup(sddl);
    return (!sddl || *out_sddl) ? S_OK : E_OUTOFMEMORY;
}

/* =========================================================================
 * Group Policy Object (GPO) helpers
 * ========================================================================= */

HRESULT WINAPI FWInitExtensionDllCriticalSection(void)
{
    return S_OK;
}

void WINAPI FWDestroyExtensionDllCriticalSection(void)
{
}

HRESULT WINAPI FWGPLock(void)
{
    EnterCriticalSection(&gp_ext_cs);
    return S_OK;
}

HRESULT WINAPI FWGPUnlockEx(void *handle, BOOL force)
{
    LeaveCriticalSection(&gp_ext_cs);
    return S_OK;
}

HRESULT WINAPI FWGPOCleanup(void *gpo, BOOL commit, BOOL machine, void *reserved)
{
    FIXME("(%p, %d, %d, %p) stub\n", gpo, commit, machine, reserved);
    return S_OK;
}

HRESULT WINAPI FWGPOSave(void *gpo, BOOL machine, BOOL add, const GUID *ext, const GUID *snapin)
{
    FIXME("(%p, %d, %d, %s, %s) stub\n", gpo, machine, add, debugstr_guid(ext), debugstr_guid(snapin));
    return S_OK;
}

HRESULT WINAPI FWOpenGPOAndGetRegKey(const WCHAR *name, DWORD flags, BOOL machine,
                                     HKEY *out_key, void **out_gpo, DWORD a6, void *a7)
{
    FIXME("(%s, %#lx, %d, %p, %p, %#lx, %p) stub\n", debugstr_w(name), flags, machine,
          out_key, out_gpo, a6, a7);
    if (out_key) *out_key = NULL;
    if (out_gpo) *out_gpo = NULL;
    return E_NOTIMPL;
}

void WINAPI FWPrimitivesSetGPHelperFnPtrs(void *fn1, void *fn2, void *fn3)
{
    TRACE("(%p, %p, %p)\n", fn1, fn2, fn3);
}

HRESULT WINAPI FWResolveGPONames(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return S_OK;
}

void WINAPI FWSetGPHelperFnPtrs(void *fn1, void *fn2, void *fn3, void *fn4,
                                void *fn5, void *fn6, void *fn7)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n", fn1, fn2, fn3, fn4, fn5, fn6, fn7);
}

HRESULT WINAPI FwEraseGPOStoreBaseKey(HKEY key)
{
    FIXME("(%p) stub\n", key);
    return S_OK;
}

HRESULT WINAPI LoadGPExtensionDll(void)
{
    FIXME("() stub\n");
    return S_OK;
}

/* =========================================================================
 * Dynamic Keyword Addresses & Hyper-V Registry helpers (GUID by value!)
 * ========================================================================= */

HRESULT WINAPI FwAddDynamicKeywordAddressInRegistry(const void *data)
{
    FIXME("(%p) stub\n", data);
    return data ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwDeleteDynamicKeywordAddressInRegistry(GUID id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_guid(&id), flags);
    return S_OK;
}

HRESULT WINAPI FwUpdateDynamicKeywordAddressInRegistry(const void *data, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", data, flags);
    return data ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwEnumAllDynamicKeywordAddressesInRegistry(DWORD flags, void **out_data)
{
    FIXME("(%#lx, %p) stub\n", flags, out_data);
    if (out_data) *out_data = NULL;
    return S_OK;
}

HRESULT WINAPI FwDecodeDynamicKeywordAddress(const WCHAR *encoded, DWORD flags, void **out_data)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(encoded), flags, out_data);
    if (out_data) *out_data = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwEncodeDynamicKeywordAddress(const void *data, WCHAR **out_str)
{
    FIXME("(%p, %p) stub\n", data, out_str);
    if (out_str) *out_str = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI FwDynamicKeywordAddressIsStringValid(const WCHAR *str)
{
    return str && *str;
}

DWORD WINAPI FwGetDynamicKeywordOriginFromStoreType(DWORD store_type)
{
    TRACE("(%lu)\n", store_type);
    return store_type;
}

DWORD WINAPI FwGetStoreTypeFromDynamicKeywordOriginType(DWORD origin_type)
{
    TRACE("(%lu)\n", origin_type);
    return origin_type;
}

HRESULT WINAPI FwAddHyperVVMCreatorToRegistry(const void *creator)
{
    FIXME("(%p) stub\n", creator);
    return creator ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwDeleteHyperVVMCreatorFromRegistry(GUID vm_creator_id)
{
    FIXME("(%s) stub\n", debugstr_guid(&vm_creator_id));
    return S_OK;
}

HRESULT WINAPI FwEnumHyperVVMCreatorsFromRegistry(DWORD *count, void **creators)
{
    FIXME("(%p, %p) stub\n", count, creators);
    if (count) *count = 0;
    if (creators) *creators = NULL;
    return S_OK;
}

HRESULT WINAPI FwGetHyperVVMCreatorIdsFromRegistry(HKEY key, DWORD *count, GUID **ids)
{
    FIXME("(%p, %p, %p) stub\n", key, count, ids);
    if (count) *count = 0;
    if (ids) *ids = NULL;
    return S_OK;
}

HRESULT WINAPI FwGetHyperVProfileConfigFromRegistry(HKEY store, DWORD store_type, DWORD cfg_id,
                                                    GUID vm_creator_id, BYTE *buf, DWORD *buf_size)
{
    FIXME("(%p, %lu, %lu, %s, %p, %p) stub\n", store, store_type, cfg_id,
          debugstr_guid(&vm_creator_id), buf, buf_size);
    if (!buf_size)
        return E_INVALIDARG;
    if (buf && *buf_size >= sizeof(DWORD))
        *(DWORD *)buf = 0;
    *buf_size = sizeof(DWORD);
    return S_OK;
}

HRESULT WINAPI FwGetHyperVVMConfigFromRegistry(HKEY store, DWORD cfg_id, GUID vm_creator_id,
                                               BYTE *buf, DWORD *buf_size)
{
    FIXME("(%p, %lu, %s, %p, %p) stub\n", store, cfg_id, debugstr_guid(&vm_creator_id), buf, buf_size);
    if (!buf_size)
        return E_INVALIDARG;
    if (buf && *buf_size >= sizeof(DWORD))
        *(DWORD *)buf = 0;
    *buf_size = sizeof(DWORD);
    return S_OK;
}

HRESULT WINAPI FwSetHyperVProfileConfigInRegistry(HKEY store, DWORD store_type, DWORD cfg_id,
                                                  GUID vm_creator_id, const BYTE *buf, DWORD buf_size)
{
    FIXME("(%p, %lu, %lu, %s, %p, %lu) stub\n", store, store_type, cfg_id,
          debugstr_guid(&vm_creator_id), buf, buf_size);
    return S_OK;
}

HRESULT WINAPI FwSetHyperVVMConfigInRegistry(HKEY store, DWORD cfg_id, GUID vm_creator_id,
                                             const BYTE *buf, DWORD buf_size)
{
    FIXME("(%p, %lu, %s, %p, %lu) stub\n", store, cfg_id, debugstr_guid(&vm_creator_id), buf, buf_size);
    return S_OK;
}

HRESULT WINAPI FwUpgradeHyperVVMConfigToProfileConfig(HKEY store, DWORD store_type, GUID vm_creator_id)
{
    FIXME("(%p, %lu, %s) stub\n", store, store_type, debugstr_guid(&vm_creator_id));
    return S_OK;
}
