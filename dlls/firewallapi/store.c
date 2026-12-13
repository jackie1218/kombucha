/*
 * Windows Firewall API - policy store, config, rules, sets & status messages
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

#include "firewallapi_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(firewallapi);

static DWORD global_profile_cfg[FW_MAX_PROFILES][FW_MAX_CFG_IDS];
static DWORD global_system_cfg[FW_MAX_GLOBAL_CFGS];

static CRITICAL_SECTION store_cs;
static CRITICAL_SECTION_DEBUG store_cs_debug =
{
    0, 0, &store_cs,
    { &store_cs_debug.ProcessLocksList, &store_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": store_cs") }
};
static CRITICAL_SECTION store_cs = { &store_cs_debug, -1, 0, 0, 0, 0 };

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

/* =========================================================================
 * COM entry points
 * ========================================================================= */

HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (ppv)
        *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    return S_OK;
}

/* =========================================================================
 * Memory wrappers
 * ========================================================================= */

void * WINAPI FwAlloc(SIZE_T size)
{
    if (!size)
        return NULL;
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

HRESULT WINAPI FwAllocCheckSize(SIZE_T count, SIZE_T elem_size, void **out)
{
    SIZE_T total;
    void *mem;

    if (!out)
        return E_INVALIDARG;
    *out = NULL;
    if (elem_size && count > ((SIZE_T)-1) / elem_size)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    total = count * elem_size;
    if (!total)
        return S_OK;
    mem = FwAlloc(total);
    if (!mem)
        return E_OUTOFMEMORY;
    *out = mem;
    return S_OK;
}

void WINAPI FwFree(void *ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

/* =========================================================================
 * Policy store handle management & configuration
 * ========================================================================= */

static DWORD profile_to_index(DWORD profile)
{
    if (profile & FW_PROFILE_DOMAIN) return 0;
    if (profile & FW_PROFILE_PRIVATE) return 1;
    return 2;
}

DWORD WINAPI FWOpenPolicyStore(WORD binary_version, const WCHAR *machine, DWORD store_type,
                               DWORD access_right, DWORD flags, HANDLE *out_store)
{
    FW_POLICY_STORE *store;

    TRACE("(%#x, %s, %lu, %lu, %#lx, %p)\n", binary_version, debugstr_w(machine),
          store_type, access_right, flags, out_store);
    if (!out_store)
        return ERROR_INVALID_PARAMETER;
    *out_store = NULL;

    store = FwAlloc(sizeof(*store));
    if (!store)
        return ERROR_OUTOFMEMORY;

    store->magic = FW_STORE_MAGIC;
    store->binary_version = binary_version;
    store->store_type = store_type;
    store->access_right = access_right;
    store->flags = flags;
    if (machine)
        store->machine = fwapi_strdup(machine);

    EnterCriticalSection(&store_cs);
    memcpy(store->profile_cfg, global_profile_cfg, sizeof(store->profile_cfg));
    memcpy(store->global_cfg, global_system_cfg, sizeof(store->global_cfg));
    LeaveCriticalSection(&store_cs);

    *out_store = (HANDLE)store;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWClosePolicyStore(HANDLE handle)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);

    TRACE("(%p)\n", handle);
    if (!store)
        return ERROR_INVALID_PARAMETER;

    store->magic = 0;
    FwFree(store->machine);
    FwFree(store);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWChangeTransactionalState(HANDLE handle, BOOL begin)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);

    TRACE("(%p, %d)\n", handle, begin);
    if (!store)
        return ERROR_INVALID_PARAMETER;
    store->in_transaction = begin;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWRevertTransaction(HANDLE handle)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);

    TRACE("(%p)\n", handle);
    if (!store)
        return ERROR_INVALID_PARAMETER;
    store->in_transaction = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWRestoreDefaults(const WCHAR *machine)
{
    TRACE("(%s)\n", debugstr_w(machine));
    EnterCriticalSection(&store_cs);
    memset(global_profile_cfg, 0, sizeof(global_profile_cfg));
    memset(global_system_cfg, 0, sizeof(global_system_cfg));
    LeaveCriticalSection(&store_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWRestoreGPODefaults(const WCHAR *gpo_name)
{
    FIXME("(%s) stub\n", debugstr_w(gpo_name));
    return ERROR_SUCCESS;
}

DWORD WINAPI FWExportPolicy(const WCHAR *machine, BOOL gpo, const WCHAR *file_path, BOOL *partial)
{
    FIXME("(%s, %d, %s, %p) stub\n", debugstr_w(machine), gpo, debugstr_w(file_path), partial);
    if (partial) *partial = FALSE;
    return file_path ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWImportPolicy(const WCHAR *machine, BOOL gpo, const WCHAR *file_path, BOOL *partial)
{
    FIXME("(%s, %d, %s, %p) stub\n", debugstr_w(machine), gpo, debugstr_w(file_path), partial);
    if (partial) *partial = FALSE;
    return file_path ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWGetConfig2(HANDLE handle, DWORD cfg_id, DWORD profile, DWORD flags,
                          BYTE *buf, DWORD *buf_size, DWORD *origin)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);
    DWORD idx, val = 0;

    TRACE("(%p, %lu, %#lx, %#lx, %p, %p, %p)\n", handle, cfg_id, profile, flags, buf, buf_size, origin);
    if (!store || !buf_size)
        return ERROR_INVALID_PARAMETER;

    if (origin)
        *origin = 1; /* FW_CONFIG_ORIGIN_LOCAL */

    idx = profile_to_index(profile);
    if (cfg_id < FW_MAX_CFG_IDS)
        val = store->profile_cfg[idx][cfg_id];

    if (!buf || *buf_size < sizeof(DWORD))
    {
        *buf_size = sizeof(DWORD);
        return ERROR_MORE_DATA;
    }
    *(DWORD *)buf = val;
    *buf_size = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWGetConfig(HANDLE handle, DWORD cfg_id, DWORD profile, BYTE *buf,
                         DWORD *buf_size, DWORD *origin)
{
    return FWGetConfig2(handle, cfg_id, profile, 0, buf, buf_size, origin);
}

DWORD WINAPI FWSetConfig(HANDLE handle, DWORD cfg_id, DWORD profile, const BYTE *buf, DWORD buf_size)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);
    DWORD idx;

    TRACE("(%p, %lu, %#lx, %p, %lu)\n", handle, cfg_id, profile, buf, buf_size);
    if (!store || !buf)
        return ERROR_INVALID_PARAMETER;

    idx = profile_to_index(profile);
    if (cfg_id < FW_MAX_CFG_IDS && buf_size >= sizeof(DWORD))
    {
        DWORD val = *(const DWORD *)buf;
        store->profile_cfg[idx][cfg_id] = val;
        EnterCriticalSection(&store_cs);
        global_profile_cfg[idx][cfg_id] = val;
        LeaveCriticalSection(&store_cs);
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI FWGetGlobalConfig2(WORD binary_version, const WCHAR *machine, DWORD cfg_id, DWORD flags,
                                DWORD reserved, BYTE *buf, DWORD *buf_size, DWORD *origin)
{
    DWORD val = 0;

    TRACE("(%#x, %s, %lu, %#lx, %#lx, %p, %p, %p)\n", binary_version, debugstr_w(machine),
          cfg_id, flags, reserved, buf, buf_size, origin);
    if (!buf_size)
        return ERROR_INVALID_PARAMETER;
    if (origin)
        *origin = 1;
    EnterCriticalSection(&store_cs);
    if (cfg_id < FW_MAX_GLOBAL_CFGS)
        val = global_system_cfg[cfg_id];
    LeaveCriticalSection(&store_cs);

    if (!buf || *buf_size < sizeof(DWORD))
    {
        *buf_size = sizeof(DWORD);
        return ERROR_MORE_DATA;
    }
    *(DWORD *)buf = val;
    *buf_size = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWGetGlobalConfig(WORD binary_version, const WCHAR *machine, DWORD cfg_id, DWORD flags,
                               BYTE *buf, DWORD *buf_size, DWORD *origin)
{
    return FWGetGlobalConfig2(binary_version, machine, cfg_id, flags, 0, buf, buf_size, origin);
}

DWORD WINAPI FWGetGlobalConfig3(HANDLE handle, DWORD cfg_id, DWORD flags, BYTE *buf,
                                DWORD *buf_size, DWORD *origin)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);
    if (!store)
        return ERROR_INVALID_PARAMETER;
    return FWGetGlobalConfig2(store->binary_version, store->machine, cfg_id, flags, 0, buf, buf_size, origin);
}

DWORD WINAPI FWSetGlobalConfig(WORD binary_version, const WCHAR *machine, DWORD cfg_id, DWORD flags,
                               const BYTE *buf, DWORD buf_size)
{
    TRACE("(%#x, %s, %lu, %#lx, %p, %lu)\n", binary_version, debugstr_w(machine),
          cfg_id, flags, buf, buf_size);
    if (!buf)
        return ERROR_INVALID_PARAMETER;
    if (cfg_id < FW_MAX_GLOBAL_CFGS && buf_size >= sizeof(DWORD))
    {
        EnterCriticalSection(&store_cs);
        global_system_cfg[cfg_id] = *(const DWORD *)buf;
        LeaveCriticalSection(&store_cs);
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI FWSetGlobalConfig2(HANDLE handle, DWORD cfg_id, const BYTE *buf, DWORD buf_size)
{
    FW_POLICY_STORE *store = fwapi_validate_store(handle);
    if (!store)
        return ERROR_INVALID_PARAMETER;
    return FWSetGlobalConfig(store->binary_version, store->machine, cfg_id, 0, buf, buf_size);
}

/* =========================================================================
 * Firewall rules, Connection Security rules, Main Mode rules, Auth/Crypto sets
 * ========================================================================= */

DWORD WINAPI FWAddFirewallRule(HANDLE handle, const void *rule)
{
    FIXME("(%p, %p) stub\n", handle, rule);
    return (fwapi_validate_store(handle) && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetFirewallRule(HANDLE handle, const void *rule)
{
    FIXME("(%p, %p) stub\n", handle, rule);
    return (fwapi_validate_store(handle) && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteFirewallRule(HANDLE handle, const WCHAR *rule_id)
{
    FIXME("(%p, %s) stub\n", handle, debugstr_w(rule_id));
    return (fwapi_validate_store(handle) && rule_id) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteAllFirewallRules(HANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumFirewallRules(HANDLE handle, DWORD status_mask, DWORD profiles, DWORD flags,
                                 DWORD *out_count, void **out_rules)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %p, %p) stub\n", handle, status_mask, profiles, flags, out_count, out_rules);
    if (!fwapi_validate_store(handle) || !out_count || !out_rules)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWQueryFirewallRules(HANDLE handle, const void *query, DWORD flags,
                                  DWORD *out_count, void **out_rules)
{
    FIXME("(%p, %p, %#lx, %p, %p) stub\n", handle, query, flags, out_count, out_rules);
    if (!fwapi_validate_store(handle) || !out_count || !out_rules)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWCopyFirewallRule(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst) *dst = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FWFreeFirewallRule(void *rule)
{
    FwFree(rule);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeFirewallRules(void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeFirewallRulesByHandle(HANDLE handle, void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeFirewallRulesOld(WORD version, void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWAddConnectionSecurityRule(HANDLE handle, const void *rule)
{
    FIXME("(%p, %p) stub\n", handle, rule);
    return (fwapi_validate_store(handle) && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetConnectionSecurityRule(HANDLE handle, const void *rule)
{
    FIXME("(%p, %p) stub\n", handle, rule);
    return (fwapi_validate_store(handle) && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteConnectionSecurityRule(HANDLE handle, const WCHAR *rule_id)
{
    FIXME("(%p, %s) stub\n", handle, debugstr_w(rule_id));
    return (fwapi_validate_store(handle) && rule_id) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteAllConnectionSecurityRules(HANDLE handle)
{
    FIXME("(%p) stub\n", handle);
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumConnectionSecurityRules(HANDLE handle, DWORD status_mask, DWORD profiles, DWORD flags,
                                           DWORD *out_count, void **out_rules)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_rules)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWQueryConnectionSecurityRules(HANDLE handle, const void *query, DWORD flags,
                                            DWORD *out_count, void **out_rules)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_rules)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWCopyConnectionSecurityRule(const void *src, void **dst)
{
    if (dst) *dst = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FWFreeConnectionSecurityRule(void *rule)
{
    FwFree(rule);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeConnectionSecurityRules(void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeConnectionSecurityRulesByHandle(HANDLE handle, void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWAddMainModeRule(HANDLE handle, const void *rule)
{
    return (fwapi_validate_store(handle) && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetMainModeRule(HANDLE handle, const void *rule)
{
    return (fwapi_validate_store(handle) && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteMainModeRule(HANDLE handle, const WCHAR *rule_id)
{
    return (fwapi_validate_store(handle) && rule_id) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteAllMainModeRules(HANDLE handle)
{
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumMainModeRules(HANDLE handle, DWORD status_mask, DWORD profiles, DWORD flags,
                                 DWORD *out_count, void **out_rules)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_rules)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWQueryMainModeRules(HANDLE handle, const void *query, DWORD flags,
                                  DWORD *out_count, void **out_rules)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_rules)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeMainModeRule(void *rule)
{
    FwFree(rule);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeMainModeRules(void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeMainModeRulesByHandle(HANDLE handle, void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWAddAuthenticationSet(HANDLE handle, const void *set)
{
    return (fwapi_validate_store(handle) && set) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetAuthenticationSet(HANDLE handle, const void *set)
{
    return (fwapi_validate_store(handle) && set) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteAuthenticationSet(HANDLE handle, DWORD phase, const WCHAR *set_id)
{
    return (fwapi_validate_store(handle) && set_id) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteAllAuthenticationSets(HANDLE handle, DWORD phase)
{
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumAuthenticationSets(HANDLE handle, DWORD phase, DWORD status_mask, DWORD flags,
                                      DWORD *out_count, void **out_sets)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_sets)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_sets = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWQueryAuthenticationSets(HANDLE handle, DWORD phase, const void *query, DWORD flags,
                                       DWORD *out_count, void **out_sets)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_sets)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_sets = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWCopyAuthenticationSet(const void *src, void **dst)
{
    if (dst) *dst = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FWFreeAuthenticationSet(void *set)
{
    FwFree(set);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeAuthenticationSets(void *sets)
{
    FwFree(sets);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeAuthenticationSetsByHandle(HANDLE handle, void *sets)
{
    FwFree(sets);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWAddCryptoSet(HANDLE handle, const void *set)
{
    return (fwapi_validate_store(handle) && set) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetCryptoSet(HANDLE handle, const void *set)
{
    return (fwapi_validate_store(handle) && set) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteCryptoSet(HANDLE handle, DWORD phase, const WCHAR *set_id)
{
    return (fwapi_validate_store(handle) && set_id) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteAllCryptoSets(HANDLE handle, DWORD phase)
{
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumCryptoSets(HANDLE handle, DWORD phase, DWORD status_mask, DWORD flags,
                              DWORD *out_count, void **out_sets)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_sets)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_sets = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWQueryCryptoSets(HANDLE handle, DWORD phase, const void *query, DWORD flags,
                               DWORD *out_count, void **out_sets)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_sets)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_sets = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWCopyCryptoSet(const void *src, void **dst)
{
    if (dst) *dst = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI FWFreeCryptoSet(void *set)
{
    FwFree(set);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeCryptoSets(void *sets)
{
    FwFree(sets);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeCryptoSetsByHandle(HANDLE handle, void *sets)
{
    FwFree(sets);
    return ERROR_SUCCESS;
}

/* =========================================================================
 * Verification, SAs, Security Realms, Products, Networks, Adapters, Status
 * ========================================================================= */

static DWORD fw_verify_ok(const void *obj, DWORD *status)
{
    if (status)
        *status = 0x10000;
    return obj ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWVerifyAuthenticationSet(const void *set, DWORD *status)
{
    return fw_verify_ok(set, status);
}

DWORD WINAPI FWVerifyAuthenticationSetQuery(const void *query, DWORD *status)
{
    return fw_verify_ok(query, status);
}

DWORD WINAPI FWVerifyConnectionSecurityRule(const void *rule, DWORD *status)
{
    return fw_verify_ok(rule, status);
}

DWORD WINAPI FWVerifyConnectionSecurityRuleQuery(const void *query, DWORD *status)
{
    return fw_verify_ok(query, status);
}

DWORD WINAPI FWVerifyCryptoSet(const void *set, DWORD *status)
{
    return fw_verify_ok(set, status);
}

DWORD WINAPI FWVerifyCryptoSetQuery(const void *query, DWORD *status)
{
    return fw_verify_ok(query, status);
}

DWORD WINAPI FWVerifyFirewallRule(const void *rule, DWORD *status)
{
    return fw_verify_ok(rule, status);
}

DWORD WINAPI FWVerifyFirewallRuleQuery(const void *query, DWORD *status)
{
    return fw_verify_ok(query, status);
}

DWORD WINAPI FWVerifyMainModeRule(const void *rule, DWORD *status)
{
    return fw_verify_ok(rule, status);
}

DWORD WINAPI FWVerifyMainModeRuleQuery(const void *query, DWORD *status)
{
    return fw_verify_ok(query, status);
}

DWORD WINAPI FWDeletePhase1SAs(HANDLE handle, const void *sa_filter)
{
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeletePhase2SAs(HANDLE handle, const void *sa_filter)
{
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumPhase1SAs(HANDLE handle, const void *filter, DWORD *out_count, void **out_sas)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_sas)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_sas = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumPhase2SAs(HANDLE handle, const void *filter, DWORD *out_count, void **out_sas)
{
    if (!fwapi_validate_store(handle) || !out_count || !out_sas)
        return ERROR_INVALID_PARAMETER;
    *out_count = 0;
    *out_sas = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreePhase1SAs(DWORD count, void *sas)
{
    FwFree(sas);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreePhase2SAs(DWORD count, void *sas)
{
    FwFree(sas);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWAddSecurityRealm(HANDLE handle, const WCHAR *realm_id, const WCHAR *name,
                                const WCHAR *desc, DWORD flags, const void *data)
{
    FIXME("(%p, %s, %s, %s, %#lx, %p) stub\n", handle, debugstr_w(realm_id),
          debugstr_w(name), debugstr_w(desc), flags, data);
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteSecurityRealm(HANDLE handle, const WCHAR *realm_id)
{
    FIXME("(%p, %s) stub\n", handle, debugstr_w(realm_id));
    return fwapi_validate_store(handle) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDiagGetAppList(const WCHAR *machine, DWORD *count, void **list)
{
    if (count) *count = 0;
    if (list) *list = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeDiagAppList(void *list)
{
    FwFree(list);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumAdapters(const WCHAR *machine, DWORD *count, void **adapters)
{
    if (count) *count = 0;
    if (adapters) *adapters = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeAdapters(void *adapters)
{
    FwFree(adapters);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumNetworks(const WCHAR *machine, DWORD *count, void **networks)
{
    if (count) *count = 0;
    if (networks) *networks = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeNetworks(void *networks)
{
    FwFree(networks);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumProducts(const WCHAR *machine, DWORD *count, void **products)
{
    if (count) *count = 0;
    if (products) *products = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeProducts(void *products)
{
    FwFree(products);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWRegisterProduct(const void *product, HANDLE *reg_handle)
{
    FIXME("(%p, %p) stub\n", product, reg_handle);
    if (!product || !reg_handle)
        return ERROR_INVALID_PARAMETER;
    *reg_handle = FwAlloc(sizeof(DWORD));
    return *reg_handle ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI FWUnregisterProduct(HANDLE reg_handle)
{
    FwFree(reg_handle);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWStatusMessageFromStatusCode(DWORD status_code, WCHAR *buf, DWORD *buf_len)
{
    const WCHAR *msg;
    DWORD needed;

    TRACE("(%#lx, %p, %p)\n", status_code, buf, buf_len);
    if (!buf_len)
        return ERROR_INVALID_PARAMETER;

    switch (status_code)
    {
    case 0x00010000: msg = L"The rule was parsed successfully from the store."; break;
    case 0x00020000: msg = L"The rule was partially ignored."; break;
    case 0x00040000: msg = L"The rule contains an unrecognized element."; break;
    case 0x00080000: msg = L"A parsing error occurred."; break;
    default:         msg = L"Firewall status."; break;
    }

    needed = (DWORD)(wcslen(msg) + 1);
    if (!buf || *buf_len < needed)
    {
        *buf_len = needed;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    memcpy(buf, msg, needed * sizeof(WCHAR));
    *buf_len = needed;
    return ERROR_SUCCESS;
}
