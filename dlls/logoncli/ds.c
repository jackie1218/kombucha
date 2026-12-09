/*
 * Directory Services / DC Locator APIs for logoncli.dll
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

#include <stdarg.h>
#include <stdlib.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winsock2.h"
#include "ws2tcpip.h"
#include "windns.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmapibuf.h"
#include "ntsecapi.h"
#include "dsgetdc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(logoncli);

#define ALIGN_UP(val, align) (((val) + ((align) - 1)) & ~((SIZE_T)(align) - 1))

static WCHAR *ansi_to_wide_dup(LPCSTR s)
{
    int len;
    WCHAR *w;

    if (!s) return NULL;
    len = MultiByteToWideChar(CP_ACP, 0, s, -1, NULL, 0);
    if (len <= 0) return NULL;
    w = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, s, -1, w, len);
    return w;
}

static WCHAR *wide_dup(LPCWSTR s)
{
    SIZE_T bytes;
    WCHAR *copy;

    if (!s) return NULL;
    bytes = (wcslen(s) + 1) * sizeof(WCHAR);
    copy = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (copy) memcpy(copy, s, bytes);
    return copy;
}

static BOOL is_local_computer(LPCWSTR name)
{
    WCHAR comp_nb[MAX_COMPUTERNAME_LENGTH + 1];
    WCHAR comp_dns[256];
    DWORD len;
    LPCWSTR host;

    if (!name || !name[0]) return TRUE;

    if (name[0] == '\\' && name[1] == '\\')
        host = name + 2;
    else if (name[0] == '/' && name[1] == '/')
        host = name + 2;
    else
        host = name;

    if (!host[0]) return FALSE;
    if (!wcscmp(host, L".") || !wcsicmp(host, L"localhost"))
        return TRUE;

    len = ARRAY_SIZE(comp_nb);
    if (GetComputerNameExW(ComputerNameNetBIOS, comp_nb, &len) && !wcsicmp(host, comp_nb))
        return TRUE;

    len = ARRAY_SIZE(comp_dns);
    if (GetComputerNameExW(ComputerNameDnsFullyQualified, comp_dns, &len) && !wcsicmp(host, comp_dns))
        return TRUE;

    return FALSE;
}

static BOOL is_workgroup_mode(void)
{
    LSA_OBJECT_ATTRIBUTES attrs;
    LSA_HANDLE policy = NULL;
    POLICY_DNS_DOMAIN_INFO *dns_info = NULL;
    BOOL workgroup = TRUE;

    memset(&attrs, 0, sizeof(attrs));
    attrs.Length = sizeof(attrs);
    if (LsaOpenPolicy(NULL, &attrs, POLICY_VIEW_LOCAL_INFORMATION, &policy) == STATUS_SUCCESS)
    {
        if (LsaQueryInformationPolicy(policy, PolicyDnsDomainInformation, (PVOID *)&dns_info) == STATUS_SUCCESS &&
            dns_info)
        {
            workgroup = (dns_info->Sid == NULL);
            LsaFreeMemory(dns_info);
        }
        LsaClose(policy);
    }
    return workgroup;
}

static BOOL is_valid_netbios_domain(LPCWSTR name)
{
    static const WCHAR illegal[] = L"\\/:*?\"<>|";
    SIZE_T len, i;

    if (!name || !name[0]) return FALSE;
    len = wcslen(name);
    if (len > 15) return FALSE;
    if (name[0] == '.' || name[len - 1] == '.') return FALSE;

    for (i = 0; i < len; i++)
    {
        if (name[i] <= 0x20 || wcschr(illegal, name[i]))
            return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 * DsGetDcNameWithAccountW (logoncli.@)
 */
DWORD WINAPI DsGetDcNameWithAccountW(LPCWSTR ComputerName, LPCWSTR AccountName,
                                     ULONG AllowableAccountControlBits, LPCWSTR DomainName,
                                     GUID *DomainGuid, LPCWSTR SiteName, ULONG Flags,
                                     PDOMAIN_CONTROLLER_INFOW *DomainControllerInfo)
{
    BOOL local, workgroup;
    ULONG ds_ver, role;

    TRACE("(%s, %s, 0x%lx, %s, %s, %s, 0x%lx, %p)\n", debugstr_w(ComputerName),
          debugstr_w(AccountName), AllowableAccountControlBits, debugstr_w(DomainName),
          debugstr_guid(DomainGuid), debugstr_w(SiteName), Flags, DomainControllerInfo);

    if (!DomainControllerInfo)
        return ERROR_INVALID_PARAMETER;
    *DomainControllerInfo = NULL;

    local = is_local_computer(ComputerName);
    workgroup = is_workgroup_mode();

    /* On standalone/workgroup local machine with no explicit DomainName -> ERROR_NO_SUCH_DOMAIN */
    if (local && workgroup && (!DomainName || !DomainName[0]))
        return ERROR_NO_SUCH_DOMAIN;

    /* Check 1: Name-format mutual exclusion */
    if ((Flags & (DS_RETURN_DNS_NAME | DS_RETURN_FLAT_NAME)) == (DS_RETURN_DNS_NAME | DS_RETURN_FLAT_NAME))
        return ERROR_INVALID_FLAGS;
    if ((Flags & (DS_IS_FLAT_NAME | DS_IS_DNS_NAME)) == (DS_IS_FLAT_NAME | DS_IS_DNS_NAME))
        return ERROR_INVALID_FLAGS;

    /* Check 2: Unknown bits */
    if ((Flags & ~0xC3FFFFF1u) != 0)
        return ERROR_INVALID_FLAGS;

    /* Check 3: GC with AccountName / AllowableAccountControlBits / DomainGuid */
    if ((Flags & DS_GC_SERVER_REQUIRED) &&
        ((AccountName && AccountName[0]) || AllowableAccountControlBits != 0 || DomainGuid != NULL))
        return ERROR_INVALID_PARAMETER;

    /* Check 4: Directory service version mutual exclusion */
    ds_ver = Flags & 0x02E80010u;
    if (ds_ver && (ds_ver & (ds_ver - 1)))
        return ERROR_INVALID_FLAGS;

    /* Check 5: Key-list support requires KDC */
    if ((Flags & DS_KEY_LIST_SUPPORT_REQUIRED) && !(Flags & DS_KDC_REQUIRED))
        return ERROR_INVALID_FLAGS;

    /* Check 6: Explicit SiteName conflicts with DS_TRY_NEXTCLOSEST_SITE */
    if ((SiteName && SiteName[0]) && (Flags & DS_TRY_NEXTCLOSEST_SITE))
        return ERROR_INVALID_FLAGS;

    /* Check 7: Role mutual exclusion */
    role = Flags & 0x000004C0u;
    if (role && (role & (role - 1)))
        return ERROR_INVALID_FLAGS;

    /* Check 8: Good time-server conflict */
    if ((Flags & DS_GOOD_TIMESERV_PREFERRED) && (Flags & 0x000004F0u))
        return ERROR_INVALID_FLAGS;

    if (DomainName && DomainName[0])
    {
        BOOL valid_nb = FALSE, valid_dns = FALSE;

        if (!(Flags & DS_IS_DNS_NAME))
            valid_nb = is_valid_netbios_domain(DomainName);

        if (!(Flags & DS_IS_FLAT_NAME))
        {
            DNS_STATUS dns_rc = DnsValidateName_W(DomainName, DnsNameDomain);
            valid_dns = (dns_rc == ERROR_SUCCESS || dns_rc == DNS_ERROR_NON_RFC_NAME);
        }

        if (!valid_nb && !valid_dns)
            return ERROR_INVALID_DOMAINNAME;
    }

    if (!local)
        return ERROR_NO_SUCH_DOMAIN;

    return ERROR_NO_SUCH_DOMAIN;
}

static DWORD convert_dc_info_w_to_a(const DOMAIN_CONTROLLER_INFOW *infoW,
                                    PDOMAIN_CONTROLLER_INFOA *outInfoA)
{
    LPCWSTR strs[6] =
    {
        infoW->DomainControllerName,
        infoW->DomainControllerAddress,
        infoW->DomainName,
        infoW->DnsForestName,
        infoW->DcSiteName,
        infoW->ClientSiteName
    };
    int lens[6];
    SIZE_T total = sizeof(DOMAIN_CONTROLLER_INFOA);
    DOMAIN_CONTROLLER_INFOA *infoA;
    char *cursor;
    int i;

    for (i = 0; i < 6; i++)
    {
        if (strs[i])
        {
            lens[i] = WideCharToMultiByte(CP_ACP, 0, strs[i], -1, NULL, 0, NULL, NULL);
            if (lens[i] <= 0) return ERROR_INVALID_PARAMETER;
            total += lens[i];
        }
        else
        {
            lens[i] = 0;
        }
    }

    if (NetApiBufferAllocate(total, (LPVOID *)&infoA) != NERR_Success)
        return ERROR_NOT_ENOUGH_MEMORY;

    memset(infoA, 0, total);
    infoA->DomainControllerAddressType = infoW->DomainControllerAddressType;
    infoA->DomainGuid = infoW->DomainGuid;
    infoA->Flags = infoW->Flags;

    cursor = (char *)(infoA + 1);
    for (i = 0; i < 6; i++)
    {
        LPSTR dst = NULL;
        if (strs[i])
        {
            dst = cursor;
            WideCharToMultiByte(CP_ACP, 0, strs[i], -1, dst, lens[i], NULL, NULL);
            cursor += lens[i];
        }
        switch (i)
        {
        case 0: infoA->DomainControllerName = dst; break;
        case 1: infoA->DomainControllerAddress = dst; break;
        case 2: infoA->DomainName = dst; break;
        case 3: infoA->DnsForestName = dst; break;
        case 4: infoA->DcSiteName = dst; break;
        case 5: infoA->ClientSiteName = dst; break;
        }
    }

    *outInfoA = infoA;
    return ERROR_SUCCESS;
}

/***********************************************************************
 * DsGetDcNameWithAccountA (logoncli.@)
 */
DWORD WINAPI DsGetDcNameWithAccountA(LPCSTR ComputerName, LPCSTR AccountName,
                                     ULONG AllowableAccountControlBits, LPCSTR DomainName,
                                     GUID *DomainGuid, LPCSTR SiteName, ULONG Flags,
                                     PDOMAIN_CONTROLLER_INFOA *DomainControllerInfo)
{
    WCHAR *compW = NULL, *acctW = NULL, *domW = NULL, *siteW = NULL;
    PDOMAIN_CONTROLLER_INFOW infoW = NULL;
    DWORD ret;

    TRACE("(%s, %s, 0x%lx, %s, %s, %s, 0x%lx, %p)\n", debugstr_a(ComputerName),
          debugstr_a(AccountName), AllowableAccountControlBits, debugstr_a(DomainName),
          debugstr_guid(DomainGuid), debugstr_a(SiteName), Flags, DomainControllerInfo);

    if (!DomainControllerInfo)
        return ERROR_INVALID_PARAMETER;
    *DomainControllerInfo = NULL;

    if (ComputerName && !(compW = ansi_to_wide_dup(ComputerName))) return ERROR_NOT_ENOUGH_MEMORY;
    if (AccountName && !(acctW = ansi_to_wide_dup(AccountName))) { ret = ERROR_NOT_ENOUGH_MEMORY; goto done; }
    if (DomainName && !(domW = ansi_to_wide_dup(DomainName))) { ret = ERROR_NOT_ENOUGH_MEMORY; goto done; }
    if (SiteName && !(siteW = ansi_to_wide_dup(SiteName))) { ret = ERROR_NOT_ENOUGH_MEMORY; goto done; }

    ret = DsGetDcNameWithAccountW(compW, acctW, AllowableAccountControlBits, domW,
                                  DomainGuid, siteW, Flags, &infoW);
    if (ret == ERROR_SUCCESS && infoW)
    {
        ret = convert_dc_info_w_to_a(infoW, DomainControllerInfo);
        NetApiBufferFree(infoW);
    }

done:
    HeapFree(GetProcessHeap(), 0, compW);
    HeapFree(GetProcessHeap(), 0, acctW);
    HeapFree(GetProcessHeap(), 0, domW);
    HeapFree(GetProcessHeap(), 0, siteW);
    return ret;
}

/***********************************************************************
 * DsGetDcNameW (logoncli.@)
 */
DWORD WINAPI DsGetDcNameW(LPCWSTR ComputerName, LPCWSTR DomainName, GUID *DomainGuid,
                          LPCWSTR SiteName, ULONG Flags,
                          PDOMAIN_CONTROLLER_INFOW *DomainControllerInfo)
{
    return DsGetDcNameWithAccountW(ComputerName, NULL, 0, DomainName, DomainGuid,
                                   SiteName, Flags, DomainControllerInfo);
}

/***********************************************************************
 * DsGetDcNameA (logoncli.@)
 */
DWORD WINAPI DsGetDcNameA(LPCSTR ComputerName, LPCSTR DomainName, GUID *DomainGuid,
                          LPCSTR SiteName, ULONG Flags,
                          PDOMAIN_CONTROLLER_INFOA *DomainControllerInfo)
{
    return DsGetDcNameWithAccountA(ComputerName, NULL, 0, DomainName, DomainGuid,
                                   SiteName, Flags, DomainControllerInfo);
}

/***********************************************************************
 * DsGetSiteNameW (logoncli.@)
 */
DWORD WINAPI DsGetSiteNameW(LPCWSTR ComputerName, LPWSTR *SiteName)
{
    TRACE("(%s, %p)\n", debugstr_w(ComputerName), SiteName);
    if (!SiteName) return ERROR_INVALID_PARAMETER;
    *SiteName = NULL;
    return ERROR_NO_SITENAME;
}

/***********************************************************************
 * DsGetSiteNameA (logoncli.@)
 */
DWORD WINAPI DsGetSiteNameA(LPCSTR ComputerName, LPSTR *SiteName)
{
    WCHAR *compW = NULL, *siteW = NULL;
    DWORD ret;

    TRACE("(%s, %p)\n", debugstr_a(ComputerName), SiteName);
    if (!SiteName) return ERROR_INVALID_PARAMETER;
    *SiteName = NULL;

    if (ComputerName && !(compW = ansi_to_wide_dup(ComputerName)))
        return ERROR_NOT_ENOUGH_MEMORY;

    ret = DsGetSiteNameW(compW, &siteW);
    if (ret == ERROR_SUCCESS && siteW)
    {
        int len = WideCharToMultiByte(CP_ACP, 0, siteW, -1, NULL, 0, NULL, NULL);
        if (len > 0 && NetApiBufferAllocate(len, (LPVOID *)SiteName) == NERR_Success)
            WideCharToMultiByte(CP_ACP, 0, siteW, -1, *SiteName, len, NULL, NULL);
        else
            ret = ERROR_NOT_ENOUGH_MEMORY;
        NetApiBufferFree(siteW);
    }

    HeapFree(GetProcessHeap(), 0, compW);
    return ret;
}

/***********************************************************************
 * DsValidateSubnetNameW (logoncli.@)
 */
DWORD WINAPI DsValidateSubnetNameW(LPCWSTR SubnetName)
{
    const WCHAR *slash, *bits_part;
    WCHAR addr_part[138], canon_bits[16], canon_addr[138];
    WCHAR *endptr = NULL;
    SIZE_T total_len, addr_len;
    INT af, storage_len;
    ULONG max_bits, bits;
    SOCKADDR_STORAGE storage;
    DWORD canon_len;
    BOOL wsa_started = FALSE;
    WSADATA wsa;
    DWORD ret = ERROR_INVALID_NAME;

    TRACE("(%s)\n", debugstr_w(SubnetName));

    if (!SubnetName)
        return ERROR_INVALID_NAME;

    /* Rule 1: Length <= 137 */
    total_len = wcslen(SubnetName);
    if (total_len == 0 || total_len > 137)
        return ERROR_INVALID_NAME;

    /* Rule 2: Slash separator */
    slash = wcschr(SubnetName, '/');
    if (!slash)
        return ERROR_INVALID_NAME;

    addr_len = slash - SubnetName;
    bits_part = slash + 1;
    if (addr_len == 0 || !bits_part[0])
        return ERROR_INVALID_NAME;

    memcpy(addr_part, SubnetName, addr_len * sizeof(WCHAR));
    addr_part[addr_len] = 0;

    /* Rule 3: Address family and bit count range */
    if (wcschr(SubnetName, ':'))
    {
        af = AF_INET6;
        max_bits = 128;
    }
    else
    {
        af = AF_INET;
        max_bits = 32;
    }

    if (bits_part[0] < '1' || bits_part[0] > '9')
        return ERROR_INVALID_NAME;

    bits = wcstoul(bits_part, &endptr, 10);
    if (bits == 0 || bits > max_bits || *endptr != 0)
        return ERROR_INVALID_NAME;

    swprintf(canon_bits, ARRAY_SIZE(canon_bits), L"%lu", bits);
    if (wcscmp(canon_bits, bits_part) != 0)
        return ERROR_INVALID_NAME;

    /* Rule 4: Canonical IP parsing & round-trip formatting */
    memset(&storage, 0, sizeof(storage));
    storage_len = sizeof(storage);
    if (WSAStringToAddressW(addr_part, af, NULL, (LPSOCKADDR)&storage, &storage_len) != 0)
    {
        int err = WSAGetLastError();
        if (err == WSANOTINITIALISED)
        {
            if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
                return ERROR_INVALID_NAME;
            wsa_started = TRUE;
            memset(&storage, 0, sizeof(storage));
            storage_len = sizeof(storage);
            if (WSAStringToAddressW(addr_part, af, NULL, (LPSOCKADDR)&storage, &storage_len) != 0)
                goto done;
        }
        else
        {
            goto done;
        }
    }

    if (storage.ss_family != af)
        goto done;

    /* Reject ports or IPv6 scope IDs */
    if (af == AF_INET)
    {
        const SOCKADDR_IN *sin = (const SOCKADDR_IN *)&storage;
        if (sin->sin_port != 0)
            goto done;
    }
    else
    {
        const SOCKADDR_IN6 *sin6 = (const SOCKADDR_IN6 *)&storage;
        if (sin6->sin6_port != 0 || sin6->sin6_scope_id != 0)
            goto done;
    }

    canon_len = ARRAY_SIZE(canon_addr);
    if (WSAAddressToStringW((LPSOCKADDR)&storage, storage_len, NULL, canon_addr, &canon_len) != 0)
        goto done;

    if (wcsicmp(addr_part, canon_addr) != 0)
        goto done;

    /* Rule 5: Host bits & IPv4 all-zero/all-one prefix checks */
    if (af == AF_INET)
    {
        const SOCKADDR_IN *sin = (const SOCKADDR_IN *)&storage;
        ULONG addr = sin->sin_addr.s_addr;
        ULONG mask = (bits == 32) ? 0xFFFFFFFFu : htonl(0xFFFFFFFFu << (32 - bits));

        if ((addr & ~mask) != 0)
            goto done;
        if (addr == 0 || addr == mask)
            goto done;
    }
    else
    {
        const SOCKADDR_IN6 *sin6 = (const SOCKADDR_IN6 *)&storage;
        ULONG byte_idx = bits / 8;
        ULONG rem = bits % 8;
        ULONG i;

        if (rem != 0)
        {
            if ((BYTE)(sin6->sin6_addr.u.Byte[byte_idx] << rem) != 0)
                goto done;
            byte_idx++;
        }
        for (i = byte_idx; i < 16; i++)
        {
            if (sin6->sin6_addr.u.Byte[i] != 0)
                goto done;
        }
    }

    ret = ERROR_SUCCESS;

done:
    if (wsa_started) WSACleanup();
    return ret;
}

/***********************************************************************
 * DsValidateSubnetNameA (logoncli.@)
 */
DWORD WINAPI DsValidateSubnetNameA(LPCSTR SubnetName)
{
    WCHAR *wide;
    DWORD ret;

    TRACE("(%s)\n", debugstr_a(SubnetName));

    if (!SubnetName)
        return ERROR_INVALID_NAME;

    wide = ansi_to_wide_dup(SubnetName);
    if (!wide)
        return ERROR_NOT_ENOUGH_MEMORY;

    ret = DsValidateSubnetNameW(wide);
    HeapFree(GetProcessHeap(), 0, wide);
    return ret;
}

/* DC Enumeration Context (DsGetDcOpen / DsGetDcNext / DsGetDcClose) */
enum dc_enum_phase
{
    DC_PHASE_SITE = 0,
    DC_PHASE_DOMAIN,
    DC_PHASE_DONE
};

struct dc_enum_ctx
{
    WCHAR *dns_name;
    WCHAR *site_name;
    WCHAR *dns_forest_name;
    BOOL has_domain_guid;
    GUID domain_guid;
    ULONG option_flags;
    ULONG dc_flags;
    enum dc_enum_phase phase;
    BOOL queried_phase;
    PDNS_RECORDA records;
    PDNS_RECORDA current;
    BOOL wsa_started;
};

static char *wide_to_utf8_dup(LPCWSTR s)
{
    int len;
    char *u;

    if (!s) return NULL;
    len = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    if (len <= 0) return NULL;
    u = HeapAlloc(GetProcessHeap(), 0, len);
    if (u) WideCharToMultiByte(CP_UTF8, 0, s, -1, u, len, NULL, NULL);
    return u;
}

static void build_srv_query_name(const struct dc_enum_ctx *ctx, BOOL site_query, char *out, SIZE_T out_sz)
{
    char *dom_utf8 = wide_to_utf8_dup(ctx->dns_name);
    char *site_utf8 = site_query ? wide_to_utf8_dup(ctx->site_name) : NULL;
    const char *prefix;

    if (ctx->dc_flags & DS_GC_SERVER_REQUIRED)
        prefix = site_utf8 ? "_ldap._tcp.%s._sites.gc._msdcs.%s" : "_ldap._tcp.gc._msdcs.%s";
    else if (ctx->dc_flags & DS_PDC_REQUIRED)
        prefix = "_ldap._tcp.pdc._msdcs.%s";
    else if (ctx->dc_flags & DS_KDC_REQUIRED)
        prefix = site_utf8 ? "_kerberos._tcp.%s._sites.dc._msdcs.%s" : "_kerberos._tcp.dc._msdcs.%s";
    else
        prefix = site_utf8 ? "_ldap._tcp.%s._sites.dc._msdcs.%s" : "_ldap._tcp.dc._msdcs.%s";

    if (site_utf8 && !(ctx->dc_flags & DS_PDC_REQUIRED))
        _snprintf(out, out_sz, prefix, site_utf8, dom_utf8 ? dom_utf8 : "");
    else
        _snprintf(out, out_sz, prefix, dom_utf8 ? dom_utf8 : "");
    out[out_sz - 1] = 0;

    HeapFree(GetProcessHeap(), 0, dom_utf8);
    HeapFree(GetProcessHeap(), 0, site_utf8);
}

/***********************************************************************
 * DsGetDcOpenW (logoncli.@)
 */
DWORD WINAPI DsGetDcOpenW(LPCWSTR DnsName, ULONG OptionFlags, LPCWSTR SiteName,
                          GUID *DomainGuid, LPCWSTR DnsForestName, ULONG DcFlags,
                          PHANDLE RetGetDcContext)
{
    struct dc_enum_ctx *ctx;
    LPCWSTR eff_dns = DnsName;
    ULONG eff_dc_flags = DcFlags;
    ULONG role;

    TRACE("(%s, 0x%lx, %s, %s, %s, 0x%lx, %p)\n", debugstr_w(DnsName), OptionFlags,
          debugstr_w(SiteName), debugstr_guid(DomainGuid), debugstr_w(DnsForestName),
          DcFlags, RetGetDcContext);

    if (RetGetDcContext) *RetGetDcContext = NULL;

    if (!DnsName || !DnsName[0] || !RetGetDcContext)
        return ERROR_INVALID_PARAMETER;

    if ((DcFlags & ~0x000094C1u) != 0)
        return ERROR_INVALID_FLAGS;

    if ((OptionFlags & ~0x00000003u) != 0)
        return ERROR_INVALID_FLAGS;

    role = DcFlags & 0x000004C0u;
    if (role && (role & (role - 1)))
        return ERROR_INVALID_FLAGS;

    if (eff_dc_flags == 0)
    {
        if (!wcsnicmp(eff_dns, L"gc._msdcs.", 10))
        {
            eff_dns += 10;
            eff_dc_flags |= DS_GC_SERVER_REQUIRED;
        }
        else if (!wcsnicmp(eff_dns, L"pdc._msdcs.", 11))
        {
            eff_dns += 11;
            eff_dc_flags |= DS_PDC_REQUIRED;
        }
    }

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx) return ERROR_NOT_ENOUGH_MEMORY;

    ctx->dns_name = wide_dup(eff_dns);
    if (SiteName && SiteName[0])
    {
        ctx->site_name = wide_dup(SiteName);
        if (!ctx->site_name)
        {
            DsGetDcCloseW(ctx);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
    }
    if (DnsForestName && DnsForestName[0])
    {
        ctx->dns_forest_name = wide_dup(DnsForestName);
        if (!ctx->dns_forest_name)
        {
            DsGetDcCloseW(ctx);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
    }
    if (DomainGuid)
    {
        ctx->has_domain_guid = TRUE;
        ctx->domain_guid = *DomainGuid;
    }
    ctx->option_flags = OptionFlags;
    ctx->dc_flags = eff_dc_flags;
    ctx->phase = (ctx->site_name && !(eff_dc_flags & DS_PDC_REQUIRED)) ? DC_PHASE_SITE : DC_PHASE_DOMAIN;

    if (!ctx->dns_name)
    {
        DsGetDcCloseW(ctx);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    *RetGetDcContext = ctx;
    return ERROR_SUCCESS;
}

/***********************************************************************
 * DsGetDcOpenA (logoncli.@)
 */
DWORD WINAPI DsGetDcOpenA(LPCSTR DnsName, ULONG OptionFlags, LPCSTR SiteName,
                          GUID *DomainGuid, LPCSTR DnsForestName, ULONG DcFlags,
                          PHANDLE RetGetDcContext)
{
    WCHAR *dnsW = NULL, *siteW = NULL, *forestW = NULL;
    DWORD ret;

    TRACE("(%s, 0x%lx, %s, %s, %s, 0x%lx, %p)\n", debugstr_a(DnsName), OptionFlags,
          debugstr_a(SiteName), debugstr_guid(DomainGuid), debugstr_a(DnsForestName),
          DcFlags, RetGetDcContext);

    if (RetGetDcContext) *RetGetDcContext = NULL;
    if (!DnsName || !DnsName[0] || !RetGetDcContext)
        return ERROR_INVALID_PARAMETER;

    if (!(dnsW = ansi_to_wide_dup(DnsName))) return ERROR_NOT_ENOUGH_MEMORY;
    if (SiteName && !(siteW = ansi_to_wide_dup(SiteName))) { ret = ERROR_NOT_ENOUGH_MEMORY; goto done; }
    if (DnsForestName && !(forestW = ansi_to_wide_dup(DnsForestName))) { ret = ERROR_NOT_ENOUGH_MEMORY; goto done; }

    ret = DsGetDcOpenW(dnsW, OptionFlags, siteW, DomainGuid, forestW, DcFlags, RetGetDcContext);

done:
    HeapFree(GetProcessHeap(), 0, dnsW);
    HeapFree(GetProcessHeap(), 0, siteW);
    HeapFree(GetProcessHeap(), 0, forestW);
    return ret;
}

static DWORD resolve_host_sockaddrs(const char *host_utf8, PULONG count_out, LPSOCKET_ADDRESS *addrs_out)
{
    PDNS_RECORDA rec4 = NULL, rec6 = NULL, r;
    ULONG count = 0, idx = 0;
    SIZE_T alloc_sz;
    BYTE *mem;
    SOCKET_ADDRESS *arr;
    SOCKADDR_STORAGE *sa;

    *count_out = 0;
    *addrs_out = NULL;

    if (DnsQuery_UTF8(host_utf8, DNS_TYPE_A, DNS_QUERY_STANDARD, NULL, &rec4, NULL) != ERROR_SUCCESS)
        rec4 = NULL;
    if (DnsQuery_UTF8(host_utf8, DNS_TYPE_AAAA, DNS_QUERY_STANDARD, NULL, &rec6, NULL) != ERROR_SUCCESS)
        rec6 = NULL;

    for (r = rec4; r; r = r->pNext)
        if (r->wType == DNS_TYPE_A) count++;
    for (r = rec6; r; r = r->pNext)
        if (r->wType == DNS_TYPE_AAAA) count++;

    if (count > 0)
    {
        if ((SIZE_T)count > ~(SIZE_T)0 / (sizeof(SOCKET_ADDRESS) + sizeof(SOCKADDR_STORAGE)))
        {
            if (rec4) DnsRecordListFree((PDNS_RECORD)rec4, DnsFreeRecordList);
            if (rec6) DnsRecordListFree((PDNS_RECORD)rec6, DnsFreeRecordList);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        alloc_sz = (SIZE_T)count * (sizeof(SOCKET_ADDRESS) + sizeof(SOCKADDR_STORAGE));
        mem = LocalAlloc(LMEM_FIXED | LMEM_ZEROINIT, alloc_sz);
        if (!mem)
        {
            if (rec4) DnsRecordListFree((PDNS_RECORD)rec4, DnsFreeRecordList);
            if (rec6) DnsRecordListFree((PDNS_RECORD)rec6, DnsFreeRecordList);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        arr = (SOCKET_ADDRESS *)mem;
        sa = (SOCKADDR_STORAGE *)(mem + count * sizeof(SOCKET_ADDRESS));

        for (r = rec4; r; r = r->pNext)
        {
            if (r->wType == DNS_TYPE_A)
            {
                SOCKADDR_IN *sin = (SOCKADDR_IN *)&sa[idx];
                sin->sin_family = AF_INET;
                sin->sin_addr.s_addr = r->Data.A.IpAddress;
                arr[idx].lpSockaddr = (LPSOCKADDR)sin;
                arr[idx].iSockaddrLength = sizeof(SOCKADDR_IN);
                idx++;
            }
        }
        for (r = rec6; r; r = r->pNext)
        {
            if (r->wType == DNS_TYPE_AAAA)
            {
                SOCKADDR_IN6 *sin6 = (SOCKADDR_IN6 *)&sa[idx];
                sin6->sin6_family = AF_INET6;
                memcpy(&sin6->sin6_addr, &r->Data.AAAA.Ip6Address, sizeof(sin6->sin6_addr));
                arr[idx].lpSockaddr = (LPSOCKADDR)sin6;
                arr[idx].iSockaddrLength = sizeof(SOCKADDR_IN6);
                idx++;
            }
        }
        *count_out = count;
        *addrs_out = arr;
    }

    if (rec4) DnsRecordListFree((PDNS_RECORD)rec4, DnsFreeRecordList);
    if (rec6) DnsRecordListFree((PDNS_RECORD)rec6, DnsFreeRecordList);
    return ERROR_SUCCESS;
}

static DWORD dc_enum_next_internal(HANDLE GetDcContextHandle, PULONG SockAddressCount,
                                   LPSOCKET_ADDRESS *SockAddresses, BOOL unicode, void **DnsHostName)
{
    struct dc_enum_ctx *ctx = GetDcContextHandle;
    char qname[512];

    if (SockAddressCount) *SockAddressCount = 0;
    if (SockAddresses) *SockAddresses = NULL;
    if (DnsHostName) *DnsHostName = NULL;

    if (!ctx)
        return ERROR_INVALID_PARAMETER;

    while (ctx->phase != DC_PHASE_DONE)
    {
        if (!ctx->queried_phase)
        {
            if (ctx->records)
            {
                DnsRecordListFree((PDNS_RECORD)ctx->records, DnsFreeRecordList);
                ctx->records = NULL;
                ctx->current = NULL;
            }
            build_srv_query_name(ctx, ctx->phase == DC_PHASE_SITE, qname, sizeof(qname));
            if (DnsQuery_UTF8(qname, DNS_TYPE_SRV, DNS_QUERY_STANDARD, NULL, &ctx->records, NULL) == ERROR_SUCCESS)
                ctx->current = ctx->records;
            else
                ctx->records = ctx->current = NULL;
            ctx->queried_phase = TRUE;
        }

        while (ctx->current && ctx->current->wType != DNS_TYPE_SRV)
            ctx->current = ctx->current->pNext;

        if (ctx->current)
        {
            const char *target = ctx->current->Data.Srv.pNameTarget;
            ctx->current = ctx->current->pNext;

            if (DnsHostName && target)
            {
                if (unicode)
                {
                    int len = MultiByteToWideChar(CP_UTF8, 0, target, -1, NULL, 0);
                    WCHAR *buf = NULL;
                    if (len <= 0 || NetApiBufferAllocate(len * sizeof(WCHAR), (LPVOID *)&buf) != NERR_Success)
                        return ERROR_NOT_ENOUGH_MEMORY;
                    MultiByteToWideChar(CP_UTF8, 0, target, -1, buf, len);
                    *DnsHostName = buf;
                }
                else
                {
                    SIZE_T len = strlen(target) + 1;
                    char *buf = NULL;
                    if (NetApiBufferAllocate(len, (LPVOID *)&buf) != NERR_Success)
                        return ERROR_NOT_ENOUGH_MEMORY;
                    memcpy(buf, target, len);
                    *DnsHostName = buf;
                }
            }

            if (SockAddressCount && SockAddresses && target)
            {
                DWORD rc = resolve_host_sockaddrs(target, SockAddressCount, SockAddresses);
                if (rc != ERROR_SUCCESS)
                {
                    if (DnsHostName && *DnsHostName)
                    {
                        NetApiBufferFree(*DnsHostName);
                        *DnsHostName = NULL;
                    }
                    return rc;
                }
            }

            return ERROR_SUCCESS;
        }

        /* Exhausted current phase */
        if (ctx->phase == DC_PHASE_SITE)
        {
            if (ctx->option_flags & DS_ONLY_DO_SITE_NAME)
            {
                ctx->phase = DC_PHASE_DONE;
                return ERROR_NO_MORE_ITEMS;
            }
            ctx->phase = DC_PHASE_DOMAIN;
            ctx->queried_phase = FALSE;
            if (ctx->option_flags & DS_NOTIFY_AFTER_SITE_RECORDS)
                return ERROR_FILEMARK_DETECTED;
        }
        else
        {
            ctx->phase = DC_PHASE_DONE;
        }
    }

    return ERROR_NO_MORE_ITEMS;
}

/***********************************************************************
 * DsGetDcNextW (logoncli.@)
 */
DWORD WINAPI DsGetDcNextW(HANDLE GetDcContextHandle, PULONG SockAddressCount,
                          LPSOCKET_ADDRESS *SockAddresses, LPWSTR *DnsHostName)
{
    TRACE("(%p, %p, %p, %p)\n", GetDcContextHandle, SockAddressCount, SockAddresses, DnsHostName);
    return dc_enum_next_internal(GetDcContextHandle, SockAddressCount, SockAddresses,
                                 TRUE, (void **)DnsHostName);
}

/***********************************************************************
 * DsGetDcNextA (logoncli.@)
 */
DWORD WINAPI DsGetDcNextA(HANDLE GetDcContextHandle, PULONG SockAddressCount,
                          LPSOCKET_ADDRESS *SockAddresses, LPSTR *DnsHostName)
{
    TRACE("(%p, %p, %p, %p)\n", GetDcContextHandle, SockAddressCount, SockAddresses, DnsHostName);
    return dc_enum_next_internal(GetDcContextHandle, SockAddressCount, SockAddresses,
                                 FALSE, (void **)DnsHostName);
}

/***********************************************************************
 * DsGetDcCloseW (logoncli.@)
 */
void WINAPI DsGetDcCloseW(HANDLE GetDcContextHandle)
{
    struct dc_enum_ctx *ctx = GetDcContextHandle;

    TRACE("(%p)\n", GetDcContextHandle);
    if (!ctx) return;

    if (ctx->records) DnsRecordListFree((PDNS_RECORD)ctx->records, DnsFreeRecordList);
    if (ctx->wsa_started) WSACleanup();
    HeapFree(GetProcessHeap(), 0, ctx->dns_name);
    HeapFree(GetProcessHeap(), 0, ctx->site_name);
    HeapFree(GetProcessHeap(), 0, ctx->dns_forest_name);
    HeapFree(GetProcessHeap(), 0, ctx);
}

/***********************************************************************
 * DsAddressToSiteNamesW (logoncli.@)
 */
DWORD WINAPI DsAddressToSiteNamesW(LPCWSTR ComputerName, DWORD EntryCount,
                                   LPSOCKET_ADDRESS SocketAddresses, LPWSTR **SiteNames)
{
    TRACE("(%s, %lu, %p, %p)\n", debugstr_w(ComputerName), EntryCount, SocketAddresses, SiteNames);
    if (SiteNames) *SiteNames = NULL;
    if (EntryCount == 0 || !SocketAddresses || !SiteNames)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsAddressToSiteNamesA (logoncli.@)
 */
DWORD WINAPI DsAddressToSiteNamesA(LPCSTR ComputerName, DWORD EntryCount,
                                   LPSOCKET_ADDRESS SocketAddresses, LPSTR **SiteNames)
{
    TRACE("(%s, %lu, %p, %p)\n", debugstr_a(ComputerName), EntryCount, SocketAddresses, SiteNames);
    if (SiteNames) *SiteNames = NULL;
    if (EntryCount == 0 || !SocketAddresses || !SiteNames)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsAddressToSiteNamesExW (logoncli.@)
 */
DWORD WINAPI DsAddressToSiteNamesExW(LPCWSTR ComputerName, DWORD EntryCount,
                                     LPSOCKET_ADDRESS SocketAddresses,
                                     LPWSTR **SiteNames, LPWSTR **SubnetNames)
{
    TRACE("(%s, %lu, %p, %p, %p)\n", debugstr_w(ComputerName), EntryCount,
          SocketAddresses, SiteNames, SubnetNames);
    if (SiteNames) *SiteNames = NULL;
    if (SubnetNames) *SubnetNames = NULL;
    if (EntryCount == 0 || !SocketAddresses || !SiteNames || !SubnetNames)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsAddressToSiteNamesExA (logoncli.@)
 */
DWORD WINAPI DsAddressToSiteNamesExA(LPCSTR ComputerName, DWORD EntryCount,
                                     LPSOCKET_ADDRESS SocketAddresses,
                                     LPSTR **SiteNames, LPSTR **SubnetNames)
{
    TRACE("(%s, %lu, %p, %p, %p)\n", debugstr_a(ComputerName), EntryCount,
          SocketAddresses, SiteNames, SubnetNames);
    if (SiteNames) *SiteNames = NULL;
    if (SubnetNames) *SubnetNames = NULL;
    if (EntryCount == 0 || !SocketAddresses || !SiteNames || !SubnetNames)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsGetDcSiteCoverageW (logoncli.@)
 */
DWORD WINAPI DsGetDcSiteCoverageW(LPCWSTR ServerName, PULONG EntryCount, LPWSTR **SiteNames)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(ServerName), EntryCount, SiteNames);
    if (EntryCount) *EntryCount = 0;
    if (SiteNames) *SiteNames = NULL;
    if (!EntryCount || !SiteNames) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsGetDcSiteCoverageA (logoncli.@)
 */
DWORD WINAPI DsGetDcSiteCoverageA(LPCSTR ServerName, PULONG EntryCount, LPSTR **SiteNames)
{
    TRACE("(%s, %p, %p)\n", debugstr_a(ServerName), EntryCount, SiteNames);
    if (EntryCount) *EntryCount = 0;
    if (SiteNames) *SiteNames = NULL;
    if (!EntryCount || !SiteNames) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsEnumerateDomainTrustsW (logoncli.@)
 */
DWORD WINAPI DsEnumerateDomainTrustsW(LPWSTR ServerName, ULONG Flags,
                                      PDS_DOMAIN_TRUSTSW *Domains, PULONG DomainCount)
{
    TRACE("(%s, 0x%lx, %p, %p)\n", debugstr_w(ServerName), Flags, Domains, DomainCount);

    if (Domains) *Domains = NULL;
    if (DomainCount) *DomainCount = 0;

    if ((Flags & ~DS_DOMAIN_VALID_FLAGS) != 0 || (Flags & DS_DOMAIN_VALID_FLAGS) == 0)
        return ERROR_INVALID_FLAGS;

    if (!Domains || !DomainCount)
        return ERROR_INVALID_PARAMETER;

    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsEnumerateDomainTrustsA (logoncli.@)
 */
DWORD WINAPI DsEnumerateDomainTrustsA(LPSTR ServerName, ULONG Flags,
                                      PDS_DOMAIN_TRUSTSA *Domains, PULONG DomainCount)
{
    WCHAR *srvW = NULL;
    PDS_DOMAIN_TRUSTSW domsW = NULL;
    ULONG count = 0, i;
    DWORD ret;

    TRACE("(%s, 0x%lx, %p, %p)\n", debugstr_a(ServerName), Flags, Domains, DomainCount);

    if (Domains) *Domains = NULL;
    if (DomainCount) *DomainCount = 0;

    if ((Flags & ~DS_DOMAIN_VALID_FLAGS) != 0 || (Flags & DS_DOMAIN_VALID_FLAGS) == 0)
        return ERROR_INVALID_FLAGS;

    if (!Domains || !DomainCount)
        return ERROR_INVALID_PARAMETER;

    if (ServerName && !(srvW = ansi_to_wide_dup(ServerName)))
        return ERROR_NOT_ENOUGH_MEMORY;

    ret = DsEnumerateDomainTrustsW(srvW, Flags, &domsW, &count);
    HeapFree(GetProcessHeap(), 0, srvW);

    if (ret == ERROR_SUCCESS && count > 0 && domsW)
    {
        ULONGLONG total_ull;
        SIZE_T total;
        BYTE *buf, *cursor;
        PDS_DOMAIN_TRUSTSA arr;

        if (count > MAXDWORD / sizeof(DS_DOMAIN_TRUSTSA))
        {
            NetApiBufferFree(domsW);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        total_ull = (ULONGLONG)count * sizeof(DS_DOMAIN_TRUSTSA);

        for (i = 0; i < count; i++)
        {
            if (domsW[i].NetbiosDomainName)
                total_ull += WideCharToMultiByte(CP_ACP, 0, domsW[i].NetbiosDomainName, -1, NULL, 0, NULL, NULL);
            if (domsW[i].DnsDomainName)
                total_ull += WideCharToMultiByte(CP_ACP, 0, domsW[i].DnsDomainName, -1, NULL, 0, NULL, NULL);
            if (domsW[i].DomainSid)
                total_ull += sizeof(DWORD) + GetLengthSid(domsW[i].DomainSid);
            if (total_ull > MAXDWORD)
            {
                NetApiBufferFree(domsW);
                return ERROR_NOT_ENOUGH_MEMORY;
            }
        }
        total = (SIZE_T)total_ull;

        if (NetApiBufferAllocate(total, (LPVOID *)&buf) != NERR_Success)
        {
            NetApiBufferFree(domsW);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        memset(buf, 0, total);
        arr = (PDS_DOMAIN_TRUSTSA)buf;
        cursor = buf + count * sizeof(DS_DOMAIN_TRUSTSA);

        for (i = 0; i < count; i++)
        {
            arr[i].Flags = domsW[i].Flags;
            arr[i].ParentIndex = domsW[i].ParentIndex;
            arr[i].TrustType = domsW[i].TrustType;
            arr[i].TrustAttributes = domsW[i].TrustAttributes;
            arr[i].DomainGuid = domsW[i].DomainGuid;

            if (domsW[i].DomainSid)
            {
                DWORD sid_len = GetLengthSid(domsW[i].DomainSid);
                SIZE_T off = ALIGN_UP((SIZE_T)(cursor - buf), sizeof(DWORD));
                arr[i].DomainSid = (PSID)(buf + off);
                CopySid(sid_len, arr[i].DomainSid, domsW[i].DomainSid);
                cursor = buf + off + sid_len;
            }
            if (domsW[i].NetbiosDomainName)
            {
                int l = WideCharToMultiByte(CP_ACP, 0, domsW[i].NetbiosDomainName, -1, NULL, 0, NULL, NULL);
                arr[i].NetbiosDomainName = (LPSTR)cursor;
                WideCharToMultiByte(CP_ACP, 0, domsW[i].NetbiosDomainName, -1, (LPSTR)cursor, l, NULL, NULL);
                cursor += l;
            }
            if (domsW[i].DnsDomainName)
            {
                int l = WideCharToMultiByte(CP_ACP, 0, domsW[i].DnsDomainName, -1, NULL, 0, NULL, NULL);
                arr[i].DnsDomainName = (LPSTR)cursor;
                WideCharToMultiByte(CP_ACP, 0, domsW[i].DnsDomainName, -1, (LPSTR)cursor, l, NULL, NULL);
                cursor += l;
            }
        }

        NetApiBufferFree(domsW);
        *Domains = arr;
        *DomainCount = count;
    }

    return ret;
}

/***********************************************************************
 * DsDeregisterDnsHostRecordsW (logoncli.@)
 */
DWORD WINAPI DsDeregisterDnsHostRecordsW(LPWSTR ServerName, LPWSTR DnsDomainName,
                                         GUID *DomainGuid, GUID *DsaGuid, LPWSTR DnsHostName)
{
    TRACE("(%s, %s, %s, %s, %s)\n", debugstr_w(ServerName), debugstr_w(DnsDomainName),
          debugstr_guid(DomainGuid), debugstr_guid(DsaGuid), debugstr_w(DnsHostName));
    if (!DnsHostName) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsDeregisterDnsHostRecordsA (logoncli.@)
 */
DWORD WINAPI DsDeregisterDnsHostRecordsA(LPSTR ServerName, LPSTR DnsDomainName,
                                         GUID *DomainGuid, GUID *DsaGuid, LPSTR DnsHostName)
{
    TRACE("(%s, %s, %s, %s, %s)\n", debugstr_a(ServerName), debugstr_a(DnsDomainName),
          debugstr_guid(DomainGuid), debugstr_guid(DsaGuid), debugstr_a(DnsHostName));
    if (!DnsHostName) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/***********************************************************************
 * DsGetForestTrustInformationW (logoncli.@)
 */
DWORD WINAPI DsGetForestTrustInformationW(LPCWSTR ServerName, LPCWSTR TrustedDomainName,
                                          DWORD Flags, PLSA_FOREST_TRUST_INFORMATION *ForestTrustInfo)
{
    TRACE("(%s, %s, 0x%lx, %p)\n", debugstr_w(ServerName), debugstr_w(TrustedDomainName),
          Flags, ForestTrustInfo);
    if (ForestTrustInfo) *ForestTrustInfo = NULL;
    if (!ForestTrustInfo || (Flags & ~DS_GFTI_VALID_FLAGS))
        return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

/* Forest trust merge helpers */
static SIZE_T lsa_ustr_chars(const LSA_UNICODE_STRING *u)
{
    SIZE_T chars;
    if (!u || !u->Buffer || u->Length == 0) return 0;
    chars = u->Length / sizeof(WCHAR);
    while (chars > 0 && u->Buffer[chars - 1] == '.') chars--;
    return chars;
}

static BOOL dns_equal_ustr(const LSA_UNICODE_STRING *a, const LSA_UNICODE_STRING *b)
{
    SIZE_T la = lsa_ustr_chars(a), lb = lsa_ustr_chars(b);
    return la > 0 && la == lb && !wcsnicmp(a->Buffer, b->Buffer, la);
}

static BOOL dns_covers(const WCHAR *parent, SIZE_T plen, const WCHAR *child, SIZE_T clen)
{
    while (plen > 0 && parent[plen - 1] == '.') plen--;
    while (clen > 0 && child[clen - 1] == '.') clen--;
    if (plen == 0 || clen < plen) return FALSE;
    if (clen == plen) return !wcsnicmp(parent, child, plen);
    return child[clen - plen - 1] == '.' && !wcsnicmp(parent, child + (clen - plen), plen);
}

static BOOL dns_covers_ustr(const LSA_UNICODE_STRING *parent, const LSA_UNICODE_STRING *child)
{
    if (!parent || !parent->Buffer || !child || !child->Buffer) return FALSE;
    return dns_covers(parent->Buffer, parent->Length / sizeof(WCHAR),
                      child->Buffer, child->Length / sizeof(WCHAR));
}

static BOOL is_valid_lsa_ustr(const LSA_UNICODE_STRING *u)
{
    if (!u) return FALSE;
    if ((u->Length & 1) != 0) return FALSE;
    if (u->Length > 0xFFFC) return FALSE;
    if (u->Length > 0 && !u->Buffer) return FALSE;
    return TRUE;
}

static BOOL is_valid_forest_trust_record(const LSA_FOREST_TRUST_RECORD *rec)
{
    if (!rec) return FALSE;
    switch (rec->ForestTrustType)
    {
    case ForestTrustTopLevelName:
    case ForestTrustTopLevelNameEx:
        return is_valid_lsa_ustr(&rec->ForestTrustData.TopLevelName);
    case ForestTrustDomainInfo:
        if (rec->ForestTrustData.DomainInfo.Sid && !IsValidSid(rec->ForestTrustData.DomainInfo.Sid))
            return FALSE;
        return is_valid_lsa_ustr(&rec->ForestTrustData.DomainInfo.DnsName) &&
               is_valid_lsa_ustr(&rec->ForestTrustData.DomainInfo.NetbiosName);
    default:
        if (rec->ForestTrustData.Data.Length > 0 && !rec->ForestTrustData.Data.Buffer)
            return FALSE;
        return TRUE;
    }
}

static ULONGLONG record_extra_size(const LSA_FOREST_TRUST_RECORD *rec)
{
    switch (rec->ForestTrustType)
    {
    case ForestTrustTopLevelName:
    case ForestTrustTopLevelNameEx:
        return sizeof(WCHAR) + (ULONGLONG)rec->ForestTrustData.TopLevelName.Length + sizeof(WCHAR);
    case ForestTrustDomainInfo:
    {
        ULONGLONG sz = 0;
        if (rec->ForestTrustData.DomainInfo.Sid && IsValidSid(rec->ForestTrustData.DomainInfo.Sid))
            sz += sizeof(DWORD) + GetLengthSid(rec->ForestTrustData.DomainInfo.Sid);
        sz += sizeof(WCHAR) + (ULONGLONG)rec->ForestTrustData.DomainInfo.DnsName.Length + sizeof(WCHAR);
        sz += sizeof(WCHAR) + (ULONGLONG)rec->ForestTrustData.DomainInfo.NetbiosName.Length + sizeof(WCHAR);
        return sz;
    }
    default:
        return sizeof(DWORD) + (ULONGLONG)rec->ForestTrustData.Data.Length;
    }
}

static void pack_lsa_ustr(BYTE *base, BYTE **cursor, LSA_UNICODE_STRING *dst, const LSA_UNICODE_STRING *src)
{
    SIZE_T off = ALIGN_UP((SIZE_T)(*cursor - base), sizeof(WCHAR));
    WCHAR *buf = (WCHAR *)(base + off);
    dst->Length = src->Length;
    dst->MaximumLength = src->Length + sizeof(WCHAR);
    dst->Buffer = buf;
    if (src->Length && src->Buffer)
        memcpy(buf, src->Buffer, src->Length);
    buf[src->Length / sizeof(WCHAR)] = 0;
    *cursor = base + off + dst->MaximumLength;
}

/***********************************************************************
 * DsMergeForestTrustInformationW (logoncli.@)
 */
DWORD WINAPI DsMergeForestTrustInformationW(LPCWSTR DomainName,
                                            PLSA_FOREST_TRUST_INFORMATION NewForestTrustInfo,
                                            PLSA_FOREST_TRUST_INFORMATION OldForestTrustInfo,
                                            PLSA_FOREST_TRUST_INFORMATION *MergedForestTrustInfo)
{
    SIZE_T dom_len;
    BOOL covers_domain = FALSE;
    ULONG i, j, max_out, out_count = 0;
    LSA_FOREST_TRUST_RECORD *tmp = NULL;
    BOOL *old_ex_redundant = NULL;
    SIZE_T total_sz;
    BYTE *buf, *cursor;
    PLSA_FOREST_TRUST_INFORMATION merged;
    PLSA_FOREST_TRUST_RECORD *entries_ptr;
    LSA_FOREST_TRUST_RECORD *recs_ptr;

    TRACE("(%s, %p, %p, %p)\n", debugstr_w(DomainName), NewForestTrustInfo,
          OldForestTrustInfo, MergedForestTrustInfo);

    if (!MergedForestTrustInfo)
        return ERROR_INVALID_PARAMETER;
    *MergedForestTrustInfo = NULL;

    if (!DomainName || !DomainName[0])
        return ERROR_INVALID_PARAMETER;
    if (!NewForestTrustInfo || NewForestTrustInfo->RecordCount == 0 || !NewForestTrustInfo->Entries)
        return ERROR_INVALID_PARAMETER;
    if (OldForestTrustInfo && (OldForestTrustInfo->RecordCount == 0 || !OldForestTrustInfo->Entries))
        return ERROR_INVALID_PARAMETER;

    dom_len = wcslen(DomainName);
    for (i = 0; i < NewForestTrustInfo->RecordCount; i++)
    {
        const LSA_FOREST_TRUST_RECORD *rec = NewForestTrustInfo->Entries[i];
        if (!is_valid_forest_trust_record(rec)) return ERROR_INVALID_PARAMETER;
        if (rec->ForestTrustType == ForestTrustTopLevelName &&
            rec->ForestTrustData.TopLevelName.Buffer &&
            dns_covers(rec->ForestTrustData.TopLevelName.Buffer,
                       rec->ForestTrustData.TopLevelName.Length / sizeof(WCHAR),
                       DomainName, dom_len))
        {
            covers_domain = TRUE;
        }
    }
    if (!covers_domain)
        return ERROR_INVALID_PARAMETER;

    if (OldForestTrustInfo)
    {
        for (i = 0; i < OldForestTrustInfo->RecordCount; i++)
        {
            if (OldForestTrustInfo->Entries[i] &&
                !is_valid_forest_trust_record(OldForestTrustInfo->Entries[i]))
                return ERROR_INVALID_PARAMETER;
        }
        if (OldForestTrustInfo->RecordCount > MAXDWORD - NewForestTrustInfo->RecordCount)
            return ERROR_NOT_ENOUGH_MEMORY;
    }

    max_out = NewForestTrustInfo->RecordCount + (OldForestTrustInfo ? OldForestTrustInfo->RecordCount : 0);
    if ((SIZE_T)max_out > ~(SIZE_T)0 / sizeof(*tmp))
        return ERROR_NOT_ENOUGH_MEMORY;
    tmp = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)max_out * sizeof(*tmp));
    if (!tmp) return ERROR_NOT_ENOUGH_MEMORY;

    if (OldForestTrustInfo)
    {
        if ((SIZE_T)OldForestTrustInfo->RecordCount > ~(SIZE_T)0 / sizeof(BOOL))
        {
            HeapFree(GetProcessHeap(), 0, tmp);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        old_ex_redundant = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                                     (SIZE_T)OldForestTrustInfo->RecordCount * sizeof(BOOL));
        if (!old_ex_redundant)
        {
            HeapFree(GetProcessHeap(), 0, tmp);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
    }

    /* 1. Copy/merge ForestTrustTopLevelName from New */
    for (i = 0; i < NewForestTrustInfo->RecordCount; i++)
    {
        const LSA_FOREST_TRUST_RECORD *rec = NewForestTrustInfo->Entries[i];
        LSA_FOREST_TRUST_RECORD out_rec;
        BOOL dup = FALSE;

        if (rec->ForestTrustType != ForestTrustTopLevelName)
            continue;

        for (j = 0; j < out_count; j++)
        {
            if (tmp[j].ForestTrustType == ForestTrustTopLevelName &&
                dns_equal_ustr(&tmp[j].ForestTrustData.TopLevelName, &rec->ForestTrustData.TopLevelName))
            {
                dup = TRUE;
                break;
            }
        }
        if (dup) continue;

        out_rec = *rec;
        if (OldForestTrustInfo)
        {
            for (j = 0; j < OldForestTrustInfo->RecordCount; j++)
            {
                const LSA_FOREST_TRUST_RECORD *old_rec = OldForestTrustInfo->Entries[j];
                if (!old_rec) continue;
                if (old_rec->ForestTrustType == ForestTrustTopLevelName)
                {
                    if (dns_equal_ustr(&old_rec->ForestTrustData.TopLevelName,
                                       &rec->ForestTrustData.TopLevelName))
                    {
                        out_rec.Flags = old_rec->Flags;
                        out_rec.Time = old_rec->Time;
                    }
                    else if ((old_rec->Flags & LSA_TLN_DISABLED_ADMIN) &&
                             dns_covers_ustr(&old_rec->ForestTrustData.TopLevelName,
                                             &rec->ForestTrustData.TopLevelName))
                    {
                        out_rec.Flags |= LSA_TLN_DISABLED_ADMIN;
                    }
                }
                else if (old_rec->ForestTrustType == ForestTrustTopLevelNameEx &&
                         dns_equal_ustr(&old_rec->ForestTrustData.TopLevelName,
                                        &rec->ForestTrustData.TopLevelName))
                {
                    out_rec.Flags |= LSA_TLN_DISABLED_NEW;
                    old_ex_redundant[j] = TRUE;
                }
            }
        }
        tmp[out_count++] = out_rec;
    }

    /* 2. Preserve non-redundant ForestTrustTopLevelNameEx from Old covered by retained TLNs */
    if (OldForestTrustInfo)
    {
        for (i = 0; i < OldForestTrustInfo->RecordCount; i++)
        {
            const LSA_FOREST_TRUST_RECORD *old_rec = OldForestTrustInfo->Entries[i];
            BOOL covered = FALSE;

            if (!old_rec || old_rec->ForestTrustType != ForestTrustTopLevelNameEx || old_ex_redundant[i])
                continue;

            for (j = 0; j < out_count; j++)
            {
                if (tmp[j].ForestTrustType == ForestTrustTopLevelName &&
                    dns_covers_ustr(&tmp[j].ForestTrustData.TopLevelName,
                                    &old_rec->ForestTrustData.TopLevelName))
                {
                    covered = TRUE;
                    break;
                }
            }
            if (covered)
                tmp[out_count++] = *old_rec;
        }
    }

    /* Also copy any explicit ForestTrustTopLevelNameEx from New not already present */
    for (i = 0; i < NewForestTrustInfo->RecordCount; i++)
    {
        const LSA_FOREST_TRUST_RECORD *rec = NewForestTrustInfo->Entries[i];
        BOOL exists = FALSE;
        if (rec->ForestTrustType != ForestTrustTopLevelNameEx)
            continue;
        for (j = 0; j < out_count; j++)
        {
            if (tmp[j].ForestTrustType == ForestTrustTopLevelNameEx &&
                dns_equal_ustr(&tmp[j].ForestTrustData.TopLevelName, &rec->ForestTrustData.TopLevelName))
            {
                exists = TRUE;
                break;
            }
        }
        if (!exists)
            tmp[out_count++] = *rec;
    }

    /* 3. Merge ForestTrustDomainInfo from New (deduplicated by SID, preserving Old admin flags) */
    for (i = 0; i < NewForestTrustInfo->RecordCount; i++)
    {
        const LSA_FOREST_TRUST_RECORD *rec = NewForestTrustInfo->Entries[i];
        LSA_FOREST_TRUST_RECORD out_rec;
        BOOL dup = FALSE;

        if (rec->ForestTrustType != ForestTrustDomainInfo)
            continue;

        for (j = 0; j < out_count; j++)
        {
            if (tmp[j].ForestTrustType == ForestTrustDomainInfo &&
                tmp[j].ForestTrustData.DomainInfo.Sid &&
                rec->ForestTrustData.DomainInfo.Sid &&
                EqualSid(tmp[j].ForestTrustData.DomainInfo.Sid, rec->ForestTrustData.DomainInfo.Sid))
            {
                dup = TRUE;
                break;
            }
        }
        if (dup) continue;

        out_rec = *rec;
        if (OldForestTrustInfo && rec->ForestTrustData.DomainInfo.Sid)
        {
            for (j = 0; j < OldForestTrustInfo->RecordCount; j++)
            {
                const LSA_FOREST_TRUST_RECORD *old_rec = OldForestTrustInfo->Entries[j];
                if (old_rec && old_rec->ForestTrustType == ForestTrustDomainInfo &&
                    old_rec->ForestTrustData.DomainInfo.Sid &&
                    EqualSid(old_rec->ForestTrustData.DomainInfo.Sid, rec->ForestTrustData.DomainInfo.Sid))
                {
                    out_rec.Flags |= old_rec->Flags & (LSA_SID_DISABLED_ADMIN | LSA_NB_DISABLED_ADMIN);
                    break;
                }
            }
        }
        tmp[out_count++] = out_rec;
    }

    /* 4. Preserve custom/unknown record types (>= 3) from Old */
    if (OldForestTrustInfo)
    {
        for (i = 0; i < OldForestTrustInfo->RecordCount; i++)
        {
            const LSA_FOREST_TRUST_RECORD *old_rec = OldForestTrustInfo->Entries[i];
            if (old_rec && (int)old_rec->ForestTrustType > ForestTrustRecordTypeLast)
                tmp[out_count++] = *old_rec;
        }
    }

    /* Compute single contiguous NetApiBufferAllocate layout */
    {
        ULONGLONG total_ull = sizeof(LSA_FOREST_TRUST_INFORMATION) +
                              (ULONGLONG)out_count * sizeof(PLSA_FOREST_TRUST_RECORD) +
                              (ULONGLONG)out_count * sizeof(LSA_FOREST_TRUST_RECORD);
        for (i = 0; i < out_count; i++)
        {
            ULONGLONG extra = record_extra_size(&tmp[i]);
            if (extra > MAXDWORD || total_ull > MAXDWORD - extra)
            {
                HeapFree(GetProcessHeap(), 0, old_ex_redundant);
                HeapFree(GetProcessHeap(), 0, tmp);
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            total_ull += extra;
        }
        if (total_ull > MAXDWORD)
        {
            HeapFree(GetProcessHeap(), 0, old_ex_redundant);
            HeapFree(GetProcessHeap(), 0, tmp);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        total_sz = (SIZE_T)total_ull;
    }

    if (NetApiBufferAllocate(total_sz, (LPVOID *)&buf) != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, old_ex_redundant);
        HeapFree(GetProcessHeap(), 0, tmp);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    memset(buf, 0, total_sz);

    merged = (PLSA_FOREST_TRUST_INFORMATION)buf;
    entries_ptr = (PLSA_FOREST_TRUST_RECORD *)(merged + 1);
    recs_ptr = (LSA_FOREST_TRUST_RECORD *)(entries_ptr + out_count);
    cursor = (BYTE *)(recs_ptr + out_count);

    merged->RecordCount = out_count;
    merged->Entries = entries_ptr;

    for (i = 0; i < out_count; i++)
    {
        LSA_FOREST_TRUST_RECORD *dst = &recs_ptr[i];
        entries_ptr[i] = dst;
        dst->Flags = tmp[i].Flags;
        dst->ForestTrustType = tmp[i].ForestTrustType;
        dst->Time = tmp[i].Time;

        switch (tmp[i].ForestTrustType)
        {
        case ForestTrustTopLevelName:
        case ForestTrustTopLevelNameEx:
            pack_lsa_ustr(buf, &cursor, &dst->ForestTrustData.TopLevelName,
                          &tmp[i].ForestTrustData.TopLevelName);
            break;
        case ForestTrustDomainInfo:
            if (tmp[i].ForestTrustData.DomainInfo.Sid &&
                IsValidSid(tmp[i].ForestTrustData.DomainInfo.Sid))
            {
                DWORD sid_len = GetLengthSid(tmp[i].ForestTrustData.DomainInfo.Sid);
                SIZE_T off = ALIGN_UP((SIZE_T)(cursor - buf), sizeof(DWORD));
                dst->ForestTrustData.DomainInfo.Sid = (PSID)(buf + off);
                CopySid(sid_len, dst->ForestTrustData.DomainInfo.Sid,
                        tmp[i].ForestTrustData.DomainInfo.Sid);
                cursor = buf + off + sid_len;
            }
            pack_lsa_ustr(buf, &cursor, &dst->ForestTrustData.DomainInfo.DnsName,
                          &tmp[i].ForestTrustData.DomainInfo.DnsName);
            pack_lsa_ustr(buf, &cursor, &dst->ForestTrustData.DomainInfo.NetbiosName,
                          &tmp[i].ForestTrustData.DomainInfo.NetbiosName);
            break;
        default:
            dst->ForestTrustData.Data.Length = tmp[i].ForestTrustData.Data.Length;
            if (tmp[i].ForestTrustData.Data.Length && tmp[i].ForestTrustData.Data.Buffer)
            {
                SIZE_T off = ALIGN_UP((SIZE_T)(cursor - buf), sizeof(DWORD));
                dst->ForestTrustData.Data.Buffer = buf + off;
                memcpy(dst->ForestTrustData.Data.Buffer, tmp[i].ForestTrustData.Data.Buffer,
                       tmp[i].ForestTrustData.Data.Length);
                cursor = buf + off + tmp[i].ForestTrustData.Data.Length;
            }
            break;
        }
    }

    HeapFree(GetProcessHeap(), 0, old_ex_redundant);
    HeapFree(GetProcessHeap(), 0, tmp);
    *MergedForestTrustInfo = merged;
    return ERROR_SUCCESS;
}
