/*
 * Windows Firewall API - Dynamic Keyword Addresses, Hyper-V & Fw* helpers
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

/* =========================================================================
 * Dynamic Keyword Addresses (GUID by value where required)
 * ========================================================================= */

DWORD WINAPI FWAddDynamicKeywordAddress0(const void *data)
{
    FIXME("(%p) stub\n", data);
    return data ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWAddDynamicKeywordAddress_Int(HANDLE store, const void *data)
{
    FIXME("(%p, %p) stub\n", store, data);
    return (store && data) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteDynamicKeywordAddress0(GUID id)
{
    FIXME("(%s) stub\n", debugstr_guid(&id));
    return ERROR_SUCCESS;
}

DWORD WINAPI FWDeleteDynamicKeywordAddress_Int(HANDLE store, GUID id)
{
    FIXME("(%p, %s) stub\n", store, debugstr_guid(&id));
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumDynamicKeywordAddressById0(GUID id, void **out_data)
{
    FIXME("(%s, %p) stub\n", debugstr_guid(&id), out_data);
    if (!out_data)
        return ERROR_INVALID_PARAMETER;
    *out_data = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI FWEnumDynamicKeywordAddressesByType0(DWORD flags, void **out_data)
{
    FIXME("(%#lx, %p) stub\n", flags, out_data);
    if (!out_data)
        return ERROR_INVALID_PARAMETER;
    *out_data = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumDynamicKeywordAddresses_Int(HANDLE store, GUID id, DWORD flags, void **out_data)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", store, debugstr_guid(&id), flags, out_data);
    if (!store || !out_data)
        return ERROR_INVALID_PARAMETER;
    *out_data = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWUpdateDynamicKeywordAddress0(GUID id, const WCHAR *addresses, BOOL append)
{
    FIXME("(%s, %s, %d) stub\n", debugstr_guid(&id), debugstr_w(addresses), append);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWUpdateDynamicKeywordAddress_Int(HANDLE store, GUID id, const WCHAR *addresses, BOOL append)
{
    FIXME("(%p, %s, %s, %d) stub\n", store, debugstr_guid(&id), debugstr_w(addresses), append);
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWFreeDynamicKeywordAddressData0(void *data)
{
    FwFree(data);
    return ERROR_SUCCESS;
}

/* =========================================================================
 * Hyper-V Firewall APIs (GUID by value where required)
 * ========================================================================= */

DWORD WINAPI FWRegisterHyperVVMCreator0(const void *creator)
{
    FIXME("(%p) stub\n", creator);
    return creator ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWUnregisterHyperVVMCreator0(GUID vm_creator_id)
{
    FIXME("(%s) stub\n", debugstr_guid(&vm_creator_id));
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumHyperVVMCreators0(DWORD *count, void **creators)
{
    if (!count || !creators)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *creators = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeHyperVVMCreators0(void *creators)
{
    FwFree(creators);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWCreateHyperVPort0(HANDLE store, const void *port)
{
    return (store && port) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWCreateHyperVPort1(HANDLE store, const void *port)
{
    return (store && port) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetHyperVPort0(HANDLE store, const void *port)
{
    return (store && port) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetHyperVPort1(HANDLE store, const void *port)
{
    return (store && port) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteHyperVPort0(HANDLE store, const GUID *port_id, DWORD flags)
{
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumHyperVPorts0(DWORD *count, void **ports)
{
    if (!count || !ports)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *ports = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumHyperVPorts1(DWORD *count, void **ports)
{
    if (!count || !ports)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *ports = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeHyperVPorts0(void *ports)
{
    FwFree(ports);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeHyperVPorts1(void *ports)
{
    FwFree(ports);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWRefreshHyperVPorts0(void)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI FWAddHyperVRule0(HANDLE store, const void *rule)
{
    return (store && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWAddHyperVRule1(HANDLE store, const void *rule)
{
    return (store && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetHyperVRule0(HANDLE store, const void *rule)
{
    return (store && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSetHyperVRule1(HANDLE store, const void *rule)
{
    return (store && rule) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWDeleteHyperVRule0(HANDLE store, const WCHAR *rule_id)
{
    return (store && rule_id) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWEnumHyperVRules0(HANDLE store, DWORD *count, void **rules)
{
    if (!store || !count || !rules)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWEnumHyperVRules1(HANDLE store, DWORD *count, void **rules)
{
    if (!store || !count || !rules)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeHyperVRules0(void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWFreeHyperVRules1(void *rules)
{
    FwFree(rules);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWGetHyperVProfileConfig0(HANDLE store, DWORD store_type, DWORD cfg_id,
                                       GUID vm_creator_id, BYTE *buf, DWORD *buf_size)
{
    FIXME("(%p, %lu, %lu, %s, %p, %p) stub\n", store, store_type, cfg_id,
          debugstr_guid(&vm_creator_id), buf, buf_size);
    if (!store || !buf_size)
        return ERROR_INVALID_PARAMETER;
    if (!buf || *buf_size < sizeof(DWORD))
    {
        *buf_size = sizeof(DWORD);
        return ERROR_MORE_DATA;
    }
    *(DWORD *)buf = 0;
    *buf_size = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWSetHyperVProfileConfig0(HANDLE store, DWORD store_type, DWORD cfg_id,
                                       GUID vm_creator_id, const BYTE *buf, DWORD buf_size)
{
    FIXME("(%p, %lu, %lu, %s, %p, %lu) stub\n", store, store_type, cfg_id,
          debugstr_guid(&vm_creator_id), buf, buf_size);
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWGetHyperVVMConfig0(HANDLE store, DWORD cfg_id, GUID vm_creator_id,
                                  BYTE *buf, DWORD *buf_size)
{
    FIXME("(%p, %lu, %s, %p, %p) stub\n", store, cfg_id, debugstr_guid(&vm_creator_id), buf, buf_size);
    if (!store || !buf_size)
        return ERROR_INVALID_PARAMETER;
    if (!buf || *buf_size < sizeof(DWORD))
    {
        *buf_size = sizeof(DWORD);
        return ERROR_MORE_DATA;
    }
    *(DWORD *)buf = 0;
    *buf_size = sizeof(DWORD);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWSetHyperVVMConfig0(HANDLE store, DWORD cfg_id, GUID vm_creator_id,
                                  const BYTE *buf, DWORD buf_size)
{
    FIXME("(%p, %lu, %s, %p, %lu) stub\n", store, cfg_id, debugstr_guid(&vm_creator_id), buf, buf_size);
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/* =========================================================================
 * Notifications, port/tuple/proxy indications & misc FW* functions
 * ========================================================================= */

DWORD WINAPI FWAuditLogPolicyImported(const WCHAR *file, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(file), flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWChangeNotificationCreate(DWORD flags, HANDLE *out_handle)
{
    HANDLE evt;

    if (!out_handle)
        return ERROR_INVALID_PARAMETER;
    evt = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!evt)
        return GetLastError();
    *out_handle = evt;
    return ERROR_SUCCESS;
}

void WINAPI FWChangeNotificationDestroy(HANDLE handle)
{
    if (handle)
        CloseHandle(handle);
}

DWORD WINAPI FWIndicatePortInUse(const WCHAR *app, WORD port, DWORD proto)
{
    FIXME("(%s, %u, %lu) stub\n", debugstr_w(app), port, proto);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWGetIndicatedPortInUse(const WCHAR *app, WORD port, DWORD proto, BOOL *in_use)
{
    if (in_use) *in_use = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWResetIndicatedPortInUse(const WCHAR *app)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI FWIndicateTupleInUse(DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5,
                                  DWORD a6, DWORD a7, DWORD a8, DWORD a9, DWORD a10)
{
    FIXME("stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI FWIndicateTupleInUse2(DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5,
                                   DWORD a6, DWORD a7, DWORD a8, DWORD a9, DWORD a10)
{
    FIXME("stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI FWResetIndicatedTupleInUse(DWORD a1, DWORD a2, DWORD a3, DWORD a4)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI FWIndicateProxyForUrl(const WCHAR *url, const WCHAR *proxy, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(url), debugstr_w(proxy), flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI FWIndicateProxyResolverRefresh(void)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI FWIsTargetAProxy(const WCHAR *target, BOOL *is_proxy)
{
    if (!is_proxy)
        return ERROR_INVALID_PARAMETER;
    *is_proxy = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWQueryIsolationType(const WCHAR *app, DWORD flags, DWORD *iso_type, void *reserved)
{
    if (!iso_type)
        return ERROR_INVALID_PARAMETER;
    *iso_type = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI FWRuleDuplicateStatusByRuleID(HANDLE store, const WCHAR *rule_id, DWORD *status)
{
    if (status) *status = 0;
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

DWORD WINAPI FWSelectConSecRule(HANDLE store, DWORD a2, DWORD a3, DWORD a4, DWORD a5,
                                DWORD a6, DWORD a7, DWORD *count, void **rules)
{
    if (count) *count = 0;
    if (rules) *rules = NULL;
    return store ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER;
}

/* =========================================================================
 * Mixed-case Fw* legacy / helper exports
 * ========================================================================= */

HRESULT WINAPI FwActivate(void)
{
    return S_OK;
}

HRESULT WINAPI FwApiHelperInit(void)
{
    return S_OK;
}

void WINAPI FwApiHelperFree(void)
{
}

HRESULT WINAPI FwRestoreDefaults(void)
{
    return HRESULT_FROM_WIN32(FWRestoreDefaults(NULL));
}

HRESULT WINAPI FwAllowedProgramsAdd(const WCHAR *image, const WCHAR *name, DWORD profile,
                                    const WCHAR *scope, DWORD ip_ver, BOOL enabled)
{
    FIXME("(%s, %s, %lu, %s, %lu, %d) stub\n", debugstr_w(image), debugstr_w(name),
          profile, debugstr_w(scope), ip_ver, enabled);
    return S_OK;
}

HRESULT WINAPI FwAllowedProgramsDelete(const WCHAR *image, DWORD profile)
{
    FIXME("(%s, %lu) stub\n", debugstr_w(image), profile);
    return S_OK;
}

HRESULT WINAPI FwAnalyzeFirewallPolicy(void *out_result)
{
    FIXME("(%p) stub\n", out_result);
    return S_OK;
}

HRESULT WINAPI FwAnalyzeFirewallPolicyOnProfile(DWORD profile, void *out_result)
{
    FIXME("(%#lx, %p) stub\n", profile, out_result);
    return S_OK;
}

HRESULT WINAPI FwBstrToIcmp(BSTR bstr, void *icmp)
{
    FIXME("(%s, %p) stub\n", debugstr_w(bstr), icmp);
    return icmp ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwIcmpToBstr(const void *icmp, BSTR *out_bstr)
{
    if (!out_bstr)
        return E_INVALIDARG;
    *out_bstr = SysAllocString(L"*");
    return *out_bstr ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI FwBstrToInterfaceTypes(BSTR bstr, DWORD *types)
{
    if (!types)
        return E_INVALIDARG;
    *types = 0x7;
    return S_OK;
}

HRESULT WINAPI FwBstrToInterfaceTypesCsp(BSTR bstr, DWORD *types)
{
    return FwBstrToInterfaceTypes(bstr, types);
}

HRESULT WINAPI FwInterfaceTypesToBstr(DWORD types, BSTR *out_bstr)
{
    if (!out_bstr)
        return E_INVALIDARG;
    *out_bstr = SysAllocString(L"All");
    return *out_bstr ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI FwInterfaceTypesToBstrCsp(DWORD types, BSTR *out_bstr)
{
    return FwInterfaceTypesToBstr(types, out_bstr);
}

HRESULT WINAPI FwBstrToPorts(BSTR bstr, FW_PORTS *ports, WORD version)
{
    if (!ports)
        return E_INVALIDARG;
    memset(ports, 0, sizeof(*ports));
    return S_OK;
}

HRESULT WINAPI FwConvertIPv6SubNetToRange(const FW_IPV6_SUBNET *subnet, FW_IPV6_RANGE *range)
{
    DWORD full_bytes, rem_bits, i;

    if (!subnet || !range || subnet->prefix_len > 128)
        return E_INVALIDARG;
    full_bytes = subnet->prefix_len / 8;
    rem_bits = subnet->prefix_len % 8;
    for (i = 0; i < 16; i++)
    {
        if (i < full_bytes)
            range->begin[i] = range->end[i] = subnet->addr[i];
        else if (i == full_bytes && rem_bits)
        {
            BYTE mask = (BYTE)(0xff << (8 - rem_bits));
            range->begin[i] = subnet->addr[i] & mask;
            range->end[i] = subnet->addr[i] | (BYTE)(~mask);
        }
        else
        {
            range->begin[i] = 0x00;
            range->end[i] = 0xff;
        }
    }
    return S_OK;
}

HRESULT WINAPI FwCopyAuthSet(const void *src, void **dst)
{
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwCopyMainModeRule(const void *src, void **dst)
{
    if (dst) *dst = NULL;
    return E_NOTIMPL;
}

void WINAPI FwEmptyWFAddresses(FW_ADDRESSES *addrs)
{
    if (!addrs)
        return;
    FwFree(addrs->v4_ranges);
    FwFree(addrs->v6_ranges);
    memset(addrs, 0, sizeof(*addrs));
}

HRESULT WINAPI FwCopyWFAddressesContents(const FW_ADDRESSES *src, FW_ADDRESSES *dst)
{
    if (!src || !dst)
        return E_INVALIDARG;
    memset(dst, 0, sizeof(*dst));
    dst->v4_keywords = src->v4_keywords;
    dst->v6_keywords = src->v6_keywords;
    if (src->v4_count && src->v4_ranges)
    {
        dst->v4_ranges = FwAlloc(src->v4_count * sizeof(FW_IPV4_RANGE));
        if (!dst->v4_ranges) return E_OUTOFMEMORY;
        memcpy(dst->v4_ranges, src->v4_ranges, src->v4_count * sizeof(FW_IPV4_RANGE));
        dst->v4_count = src->v4_count;
    }
    if (src->v6_count && src->v6_ranges)
    {
        dst->v6_ranges = FwAlloc(src->v6_count * sizeof(FW_IPV6_RANGE));
        if (!dst->v6_ranges)
        {
            FwEmptyWFAddresses(dst);
            return E_OUTOFMEMORY;
        }
        memcpy(dst->v6_ranges, src->v6_ranges, src->v6_count * sizeof(FW_IPV6_RANGE));
        dst->v6_count = src->v6_count;
    }
    return S_OK;
}

void WINAPI FwFreeAddresses(FW_ADDRESSES *addrs)
{
    if (!addrs)
        return;
    FwEmptyWFAddresses(addrs);
    FwFree(addrs);
}

void WINAPI FwFreePorts(FW_PORTS *ports)
{
    if (!ports)
        return;
    FwFree(ports->ranges);
    FwFree(ports);
}

HRESULT WINAPI FwGetAddressesAsString(const FW_ADDRESSES *addrs, DWORD flags, WCHAR **out_str)
{
    if (!out_str)
        return E_INVALIDARG;
    *out_str = fwapi_strdup(L"*");
    return *out_str ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI FwGetCurrentProfile(DWORD *profile)
{
    if (!profile)
        return E_INVALIDARG;
    *profile = FW_PROFILE_PRIVATE;
    return S_OK;
}

HRESULT WINAPI FwProfileTypeCurrentGet(DWORD *profile)
{
    return FwGetCurrentProfile(profile);
}

HRESULT WINAPI FwProfileTypeGet(DWORD *profile)
{
    return FwGetCurrentProfile(profile);
}

HRESULT WINAPI FwGetVersionField(const WCHAR *str, DWORD *major, DWORD *minor, const WCHAR **endptr)
{
    if (major) *major = 2;
    if (minor) *minor = 33;
    if (endptr) *endptr = str;
    return S_OK;
}

HRESULT WINAPI FwIcmpSettingsEnum(DWORD profile, DWORD *count, void **settings)
{
    if (count) *count = 0;
    if (settings) *settings = NULL;
    return S_OK;
}

HRESULT WINAPI FwIcmpSettingsSet(DWORD profile, DWORD type, BOOL allow)
{
    return S_OK;
}

HRESULT WINAPI FwIsGroupPolicyEnforced(DWORD profile, DWORD setting, BOOL *enforced)
{
    if (!enforced)
        return E_INVALIDARG;
    *enforced = FALSE;
    return S_OK;
}

HRESULT WINAPI FwIsRemoteManagementEnabled(DWORD profile, DWORD flags, BOOL *enabled, void *reserved)
{
    if (!enabled)
        return E_INVALIDARG;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI FwLogSettingsSet(DWORD profile, const WCHAR *path, DWORD max_size, DWORD flags)
{
    return S_OK;
}

HRESULT WINAPI FwMergeAddresses(FW_ADDRESSES *addrs)
{
    return addrs ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI FwMulticastBroadcastResponsesEnum(DWORD profile, BOOL *allowed, void *reserved)
{
    if (allowed) *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI FwMulticastBroadcastResponsesSet(DWORD profile, BOOL allow)
{
    return S_OK;
}

HRESULT WINAPI FwNotificationsEnum(DWORD profile, BOOL *disabled, void *reserved)
{
    if (disabled) *disabled = FALSE;
    return S_OK;
}

HRESULT WINAPI FwNotificationsSet(DWORD profile, BOOL disable)
{
    return S_OK;
}

HRESULT WINAPI FwOpModesEnum(DWORD profile, DWORD *mode, void *reserved)
{
    if (mode) *mode = 0; /* disabled/open */
    return S_OK;
}

HRESULT WINAPI FwOpModesSet(DWORD profile, DWORD mode, DWORD flags)
{
    return S_OK;
}

HRESULT WINAPI FwPortOpeningsAdd(DWORD profile, WORD port, DWORD proto, const WCHAR *name,
                                 const WCHAR *scope, DWORD ip_ver, BOOL enabled)
{
    return S_OK;
}

HRESULT WINAPI FwPortOpeningsDelete(DWORD profile, WORD port, DWORD proto)
{
    return S_OK;
}

HRESULT WINAPI FwServicesEnum(DWORD profile, DWORD flags, DWORD *count, void **services)
{
    if (count) *count = 0;
    if (services) *services = NULL;
    return S_OK;
}

HRESULT WINAPI FwServicesSet(DWORD profile, DWORD svc_type, const WCHAR *scope, DWORD ip_ver, BOOL enabled)
{
    return S_OK;
}

HRESULT WINAPI FwStringToAddresses(const WCHAR *str, FW_ADDRESSES *addrs)
{
    if (!addrs)
        return E_INVALIDARG;
    memset(addrs, 0, sizeof(*addrs));
    return S_OK;
}

HRESULT WINAPI FwStringToPorts(const WCHAR *str, FW_PORTS *ports)
{
    if (!ports)
        return E_INVALIDARG;
    memset(ports, 0, sizeof(*ports));
    return S_OK;
}

HRESULT WINAPI GetDisabledInterfaces(DWORD profile, DWORD *count, GUID **ifaces)
{
    if (count) *count = 0;
    if (ifaces) *ifaces = NULL;
    return S_OK;
}

DWORD WINAPI IsFirewallInCoExistanceMode(DWORD profile, BOOL *coexistence)
{
    if (!coexistence)
        return ERROR_INVALID_PARAMETER;
    *coexistence = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI IsPortOrICMPAllowed(const WCHAR *image, DWORD ip_ver, WORD port, const WCHAR *local_addr,
                                 DWORD proto, BOOL *allowed, BOOL *restricted, void *reserved)
{
    if (allowed) *allowed = TRUE;
    if (restricted) *restricted = FALSE;
    return ERROR_SUCCESS;
}
