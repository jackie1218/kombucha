/*
 * Netlogon, Managed Service Account, Binding Cache, Internal RPC & AuthzrExt APIs
 * for logoncli.dll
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "rpc.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmapibuf.h"
#include "ntsecapi.h"
#include "dsgetdc.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(logoncli);

/* =========================================================================
 * Binding Cache (NlBinding* & NlSetDsIsCloningPDC)
 * ========================================================================= */

struct binding_cache_entry
{
    struct list entry;
    WCHAR *server_name;
    DWORD flags;
    LONG refcount;
    WCHAR *domain_name;
    DWORD security_level;
    WCHAR *principal_name;
};

static CRITICAL_SECTION binding_cs;
static CRITICAL_SECTION_DEBUG binding_cs_debug =
{
    0, 0, &binding_cs,
    { &binding_cs_debug.ProcessLocksList, &binding_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": binding_cs") }
};
static CRITICAL_SECTION binding_cs = { &binding_cs_debug, -1, 0, 0, 0, 0 };

static struct list binding_cache = LIST_INIT(binding_cache);
static BOOLEAN g_is_cloning_pdc = FALSE;

static LPCWSTR strip_unc_prefix(LPCWSTR s)
{
    if (!s) return L"";
    if (s[0] == '\\' && s[1] == '\\') return s + 2;
    return s;
}

static WCHAR *dup_wstr(LPCWSTR s)
{
    SIZE_T bytes;
    WCHAR *out;
    if (!s) return NULL;
    bytes = (wcslen(s) + 1) * sizeof(WCHAR);
    out = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (out) memcpy(out, s, bytes);
    return out;
}

static struct binding_cache_entry *find_binding_locked(LPCWSTR server_name)
{
    LPCWSTR key = strip_unc_prefix(server_name);
    struct binding_cache_entry *e;
    LIST_FOR_EACH_ENTRY(e, &binding_cache, struct binding_cache_entry, entry)
    {
        if (!wcsicmp(e->server_name, key))
            return e;
    }
    return NULL;
}

static void free_binding_entry(struct binding_cache_entry *e)
{
    HeapFree(GetProcessHeap(), 0, e->server_name);
    HeapFree(GetProcessHeap(), 0, e->domain_name);
    HeapFree(GetProcessHeap(), 0, e->principal_name);
    HeapFree(GetProcessHeap(), 0, e);
}

NTSTATUS WINAPI NlBindingAddServerToCache(LPWSTR ServerName, DWORD Flags)
{
    struct binding_cache_entry *e;
    LPCWSTR key;

    TRACE("(%s, 0x%lx)\n", debugstr_w(ServerName), Flags);

    if (!ServerName || !ServerName[0])
        return STATUS_INVALID_PARAMETER;

    key = strip_unc_prefix(ServerName);
    if (!key[0])
        return STATUS_INVALID_PARAMETER;

    EnterCriticalSection(&binding_cs);
    e = find_binding_locked(key);
    if (e)
    {
        e->refcount++;
        e->flags |= Flags;
        LeaveCriticalSection(&binding_cs);
        return STATUS_SUCCESS;
    }

    e = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*e));
    if (!e)
    {
        LeaveCriticalSection(&binding_cs);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    e->server_name = dup_wstr(key);
    if (!e->server_name)
    {
        HeapFree(GetProcessHeap(), 0, e);
        LeaveCriticalSection(&binding_cs);
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    e->flags = Flags;
    e->refcount = 1;
    list_add_tail(&binding_cache, &e->entry);
    LeaveCriticalSection(&binding_cs);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NlBindingRemoveServerFromCache(LPWSTR ServerName, DWORD Flags)
{
    struct binding_cache_entry *e;

    TRACE("(%s, 0x%lx)\n", debugstr_w(ServerName), Flags);

    if (!ServerName || !ServerName[0])
        return STATUS_SUCCESS;

    EnterCriticalSection(&binding_cs);
    e = find_binding_locked(ServerName);
    if (e)
    {
        e->refcount--;
        if (e->refcount <= 0)
        {
            list_remove(&e->entry);
            free_binding_entry(e);
        }
    }
    LeaveCriticalSection(&binding_cs);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NlBindingSetAuthInfo(LPWSTR ServerName, LPWSTR DomainName, DWORD SecurityLevel,
                                     RPC_AUTH_IDENTITY_HANDLE AuthIdentity, LPWSTR PrincipalName)
{
    struct binding_cache_entry *e;

    TRACE("(%s, %s, %lu, %p, %s)\n", debugstr_w(ServerName), debugstr_w(DomainName),
          SecurityLevel, AuthIdentity, debugstr_w(PrincipalName));

    if (!ServerName || !ServerName[0])
        return RPC_NT_INVALID_BINDING;

    EnterCriticalSection(&binding_cs);
    e = find_binding_locked(ServerName);
    if (!e)
    {
        LeaveCriticalSection(&binding_cs);
        return RPC_NT_INVALID_BINDING;
    }

    {
        WCHAR *new_dom = NULL, *new_princ = NULL;
        if (DomainName && !(new_dom = dup_wstr(DomainName)))
        {
            LeaveCriticalSection(&binding_cs);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        if (PrincipalName && !(new_princ = dup_wstr(PrincipalName)))
        {
            HeapFree(GetProcessHeap(), 0, new_dom);
            LeaveCriticalSection(&binding_cs);
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        HeapFree(GetProcessHeap(), 0, e->domain_name);
        HeapFree(GetProcessHeap(), 0, e->principal_name);
        e->domain_name = new_dom;
        e->principal_name = new_princ;
        e->security_level = SecurityLevel;
    }
    LeaveCriticalSection(&binding_cs);
    return STATUS_SUCCESS;
}

void WINAPI NlSetDsIsCloningPDC(BOOLEAN IsCloning)
{
    TRACE("(%u, prev=%u)\n", IsCloning, g_is_cloning_pdc);
    g_is_cloning_pdc = IsCloning;
}

/* =========================================================================
 * Legacy Netlogon DC & Trust Queries
 * ========================================================================= */

static NET_API_STATUS validate_servername_local(LPCWSTR servername)
{
    WCHAR comp_nb[MAX_COMPUTERNAME_LENGTH + 1];
    WCHAR comp_dns[256];
    DWORD len;
    SIZE_T slen;
    LPCWSTR host;

    if (!servername || !servername[0]) return NERR_Success;

    slen = wcslen(servername);
    if (servername[0] == '\\')
    {
        if (servername[1] != '\\' || servername[2] == 0 || servername[2] == '\\' ||
            servername[slen - 1] == '\\')
            return ERROR_INVALID_NAME;
        host = servername + 2;
    }
    else
    {
        if (servername[slen - 1] == '\\')
            return ERROR_INVALID_NAME;
        host = servername;
    }

    if (!wcscmp(host, L".") || !wcsicmp(host, L"localhost"))
        return NERR_Success;

    len = ARRAY_SIZE(comp_nb);
    if (GetComputerNameExW(ComputerNameNetBIOS, comp_nb, &len) && !wcsicmp(host, comp_nb))
        return NERR_Success;

    len = ARRAY_SIZE(comp_dns);
    if (GetComputerNameExW(ComputerNameDnsFullyQualified, comp_dns, &len) && !wcsicmp(host, comp_dns))
        return NERR_Success;

    return ERROR_BAD_NETPATH;
}

NET_API_STATUS WINAPI NetGetDCName(LPCWSTR servername, LPCWSTR domainname, LPBYTE *bufptr)
{
    NET_API_STATUS status;
    PDOMAIN_CONTROLLER_INFOW dc_info = NULL;
    DWORD ret;

    TRACE("(%s, %s, %p)\n", debugstr_w(servername), debugstr_w(domainname), bufptr);

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    status = validate_servername_local(servername);
    if (status != NERR_Success)
        return status;

    ret = DsGetDcNameWithAccountW(NULL, NULL, 0, domainname, NULL, NULL,
                                  DS_PDC_REQUIRED | DS_IS_FLAT_NAME | DS_RETURN_FLAT_NAME |
                                  DS_FORCE_REDISCOVERY, &dc_info);
    if (ret == ERROR_SUCCESS && dc_info && dc_info->DomainControllerName)
    {
        SIZE_T bytes = (wcslen(dc_info->DomainControllerName) + 1) * sizeof(WCHAR);
        status = NetApiBufferAllocate(bytes, (LPVOID *)bufptr);
        if (status == NERR_Success)
            memcpy(*bufptr, dc_info->DomainControllerName, bytes);
        NetApiBufferFree(dc_info);
        return status;
    }

    if (dc_info) NetApiBufferFree(dc_info);

    switch (ret)
    {
    case ERROR_ACCESS_DENIED:
    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_NETWORK_UNREACHABLE:
    case NERR_NetNotStarted:
    case NERR_ServerNotStarted:
    case NERR_WkstaNotStarted:
    case NERR_ServiceNotInstalled:
        return ret;
    default:
        return NERR_DCNotFound;
    }
}

NET_API_STATUS WINAPI NetGetAnyDCName(LPCWSTR servername, LPCWSTR domainname, LPBYTE *bufptr)
{
    NET_API_STATUS status;

    TRACE("(%s, %s, %p)\n", debugstr_w(servername), debugstr_w(domainname), bufptr);

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    status = validate_servername_local(servername);
    if (status != NERR_Success)
        return status;

    return NERR_DCNotFound;
}

NTSTATUS WINAPI NetEnumerateTrustedDomains(LPWSTR ServerName, LPWSTR *DomainNames)
{
    TRACE("(%s, %p)\n", debugstr_w(ServerName), DomainNames);
    if (!DomainNames) return STATUS_INVALID_PARAMETER;
    *DomainNames = NULL;
    return STATUS_NO_SUCH_DOMAIN;
}

NET_API_STATUS WINAPI NetLogonGetTimeServiceParentDomain(LPWSTR ServerName, LPWSTR *DomainName,
                                                         PBOOLEAN PdcSameSite)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(ServerName), DomainName, PdcSameSite);
    if (DomainName) *DomainName = NULL;
    if (PdcSameSite) *PdcSameSite = FALSE;
    return ERROR_NO_SUCH_DOMAIN;
}

NTSTATUS WINAPI NetLogonSetServiceBits(LPWSTR ServerName, DWORD ServiceBitsOfInterest,
                                       DWORD ServiceBits)
{
    FIXME("(%s, 0x%lx, 0x%lx): stub\n", debugstr_w(ServerName), ServiceBitsOfInterest, ServiceBits);
    return STATUS_NOT_SUPPORTED;
}

/* =========================================================================
 * Managed Service Account APIs (all return NTSTATUS)
 * ========================================================================= */

NTSTATUS WINAPI NetAddServiceAccount(LPWSTR ServerName, LPWSTR AccountName,
                                     LPWSTR Reserved, DWORD Flags)
{
    TRACE("(%s, %s, %s, 0x%lx)\n", debugstr_w(ServerName), debugstr_w(AccountName),
          debugstr_w(Reserved), Flags);
    return STATUS_NO_SUCH_DOMAIN;
}

NTSTATUS WINAPI NetRemoveServiceAccount(LPWSTR ServerName, LPWSTR AccountName, DWORD Flags)
{
    TRACE("(%s, %s, 0x%lx)\n", debugstr_w(ServerName), debugstr_w(AccountName), Flags);
    return STATUS_NO_SUCH_DOMAIN;
}

NTSTATUS WINAPI NetEnumerateServiceAccounts(LPWSTR ServerName, DWORD Flags,
                                            DWORD *AccountsCount, LPWSTR **Accounts)
{
    TRACE("(%s, 0x%lx, %p, %p)\n", debugstr_w(ServerName), Flags, AccountsCount, Accounts);
    if (!AccountsCount || !Accounts)
        return STATUS_INVALID_PARAMETER;
    *AccountsCount = 0;
    *Accounts = NULL;
    return STATUS_NO_SUCH_DOMAIN;
}

NTSTATUS WINAPI NetQueryServiceAccount(LPWSTR ServerName, LPWSTR AccountName,
                                       DWORD InfoLevel, PBYTE *Buffer)
{
    TRACE("(%s, %s, %lu, %p)\n", debugstr_w(ServerName), debugstr_w(AccountName),
          InfoLevel, Buffer);
    if (!Buffer)
        return STATUS_INVALID_PARAMETER;
    *Buffer = NULL;
    return STATUS_NO_SUCH_DOMAIN;
}

NTSTATUS WINAPI NetIsServiceAccount(LPWSTR ServerName, LPWSTR AccountName, BOOL *IsService)
{
    PBYTE buf = NULL;
    NTSTATUS status;

    TRACE("(%s, %s, %p)\n", debugstr_w(ServerName), debugstr_w(AccountName), IsService);
    if (!IsService) return STATUS_INVALID_PARAMETER;
    *IsService = FALSE;

    status = NetQueryServiceAccount(ServerName, AccountName, 0, &buf);
    if (status == STATUS_SUCCESS && buf)
    {
        *IsService = (*(DWORD *)buf == 5);
        NetApiBufferFree(buf);
    }
    return status;
}

NTSTATUS WINAPI NetIsServiceAccount2(LPWSTR ServerName, LPWSTR AccountName,
                                     BOOL *IsService, DWORD *AccountType)
{
    PBYTE buf = NULL;
    NTSTATUS status;

    TRACE("(%s, %s, %p, %p)\n", debugstr_w(ServerName), debugstr_w(AccountName),
          IsService, AccountType);
    if (!IsService || !AccountType) return STATUS_INVALID_PARAMETER;
    *IsService = FALSE;
    *AccountType = 0;

    status = NetQueryServiceAccount(ServerName, AccountName, 1, &buf);
    if (status == STATUS_SUCCESS && buf)
    {
        DWORD *d = (DWORD *)buf;
        *IsService = (d[0] == 5);
        *AccountType = d[1];
        NetApiBufferFree(buf);
    }
    return status;
}

/* =========================================================================
 * Internal Netlogon & DS RPC Client Exports
 * ========================================================================= */

DWORD WINAPI I_DsUpdateReadOnlyServerDnsRecords(LPWSTR ServerName, LPWSTR ComputerName,
                                                LPWSTR Authenticator, ULONG SiteNameLen,
                                                PVOID ReturnAuthenticator, ULONG DnsTtl,
                                                PVOID DnsRegister)
{
    FIXME("(%s, %s, %p, %lu, %p, %lu, %p): stub\n", debugstr_w(ServerName),
          debugstr_w(ComputerName), Authenticator, SiteNameLen, ReturnAuthenticator,
          DnsTtl, DnsRegister);
    return ERROR_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetAccountDeltas(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                   PVOID ReturnAuthenticator, PVOID ClearSummary, ULONG Entries,
                                   ULONG PreferredMaxLen, ULONG DatabaseId, PVOID Buffer,
                                   PVOID NextReference, PVOID TotalEntries, PVOID SyncState)
{
    TRACE("(%s, %s): obsolete\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetAccountSync(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                 PVOID ReturnAuthenticator, PVOID Reference, ULONG PreferredMaxLen,
                                 ULONG DatabaseId, PVOID EntriesRead, PVOID Buffer,
                                 PVOID NextReference, PVOID RestartState, PVOID SyncState)
{
    TRACE("(%s, %s): obsolete\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetChainSetClientAttributes(LPWSTR ServerName, LPWSTR DomainName,
                                              LPWSTR ComputerName, PVOID Authenticator,
                                              PVOID ReturnAuthenticator, ULONG Level,
                                              PVOID InAttrs, PVOID OutAttrs, PVOID Flags)
{
    FIXME("(%s, %s, %s): stub\n", debugstr_w(ServerName), debugstr_w(DomainName),
          debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetChainSetClientAttributes2(LPWSTR ServerName, LPWSTR DomainName,
                                               LPWSTR ComputerName, PVOID Authenticator,
                                               PVOID ReturnAuthenticator, ULONG Level,
                                               PVOID InAttrs, PVOID OutAttrs, PVOID Flags)
{
    FIXME("(%s, %s, %s): stub\n", debugstr_w(ServerName), debugstr_w(DomainName),
          debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetDatabaseDeltas(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                    PVOID ReturnAuthenticator, ULONG DatabaseId,
                                    PVOID DomainModifiedCount, ULONG PreferredMaxLen,
                                    PVOID DeltaBuffer)
{
    TRACE("(%s, %s): obsolete\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetDatabaseRedo(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                  PVOID ReturnAuthenticator, PVOID ChangeLogEntry,
                                  ULONG ChangeLogEntrySize, PVOID DeltaBuffer)
{
    TRACE("(%s, %s): obsolete\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetDatabaseSync(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                  PVOID ReturnAuthenticator, ULONG DatabaseId, PVOID SyncContext,
                                  ULONG PreferredMaxLen, PVOID DeltaBuffer)
{
    TRACE("(%s, %s): obsolete\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetDatabaseSync2(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                   PVOID ReturnAuthenticator, ULONG DatabaseId, ULONG RestartState,
                                   PVOID SyncContext, ULONG PreferredMaxLen, PVOID DeltaBuffer)
{
    TRACE("(%s, %s): obsolete\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetExtendMachinePasswordExpirationTimeout(void)
{
    FIXME("(): stub\n");
    return STATUS_NOT_SUPPORTED;
}

DWORD WINAPI I_NetGetDCList(LPWSTR ServerName, LPWSTR TrustedDomainName, PULONG DCCount, PVOID *DCs)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(ServerName), debugstr_w(TrustedDomainName), DCCount, DCs);
    if (DCCount) *DCCount = 0;
    if (DCs) *DCs = NULL;
    return NERR_DCNotFound;
}

NTSTATUS WINAPI I_NetGetForestTrustInformation(LPWSTR ServerName, LPWSTR ComputerName,
                                               PVOID Authenticator, PVOID ReturnAuthenticator,
                                               ULONG Flags, PVOID *ForestTrustInfo)
{
    FIXME("(%s, %s, 0x%lx): stub\n", debugstr_w(ServerName), debugstr_w(ComputerName), Flags);
    if (ForestTrustInfo) *ForestTrustInfo = NULL;
    return STATUS_NOT_SUPPORTED;
}

DWORD WINAPI I_NetLogonControl2(LPWSTR ServerName, DWORD FunctionCode, DWORD QueryLevel,
                                LPBYTE Data, LPBYTE *Buffer)
{
    TRACE("(%s, %lu, %lu, %p, %p)\n", debugstr_w(ServerName), FunctionCode, QueryLevel, Data, Buffer);

    if (Buffer) *Buffer = NULL;

    if (!((FunctionCode >= 1 && FunctionCode <= 13) ||
          (FunctionCode >= 0xFFFB && FunctionCode <= 0xFFFF)))
        return ERROR_INVALID_PARAMETER;

    if (QueryLevel < 1 || QueryLevel > 4)
        return ERROR_INVALID_LEVEL;

    return ERROR_NO_SUCH_DOMAIN;
}

DWORD WINAPI I_NetLogonControl(LPWSTR ServerName, DWORD FunctionCode, DWORD QueryLevel, LPBYTE *Buffer)
{
    return I_NetLogonControl2(ServerName, FunctionCode, QueryLevel, NULL, Buffer);
}

NTSTATUS WINAPI I_NetLogonGetCapabilities(LPWSTR ServerName, LPWSTR ComputerName,
                                          PVOID Authenticator, PVOID ReturnAuthenticator,
                                          ULONG QueryLevel, PVOID Capabilities)
{
    FIXME("(%s, %s, %lu): stub\n", debugstr_w(ServerName), debugstr_w(ComputerName), QueryLevel);
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetLogonGetDomainInfo(LPWSTR ServerName, LPWSTR ComputerName,
                                        PVOID Authenticator, PVOID ReturnAuthenticator,
                                        ULONG Level, PVOID QueryInformation,
                                        PVOID *DomainInformation)
{
    FIXME("(%s, %s, %lu): stub\n", debugstr_w(ServerName), debugstr_w(ComputerName), Level);
    if (DomainInformation) *DomainInformation = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetLogonSamLogoff(LPWSTR LogonServer, LPWSTR ComputerName, PVOID Authenticator,
                                    PVOID ReturnAuthenticator, ULONG LogonLevel, PVOID LogonInfo)
{
    FIXME("(%s, %s): stub\n", debugstr_w(LogonServer), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetLogonSamLogon(LPWSTR LogonServer, LPWSTR ComputerName, PVOID Authenticator,
                                   PVOID ReturnAuthenticator, ULONG LogonLevel, PVOID LogonInfo,
                                   ULONG ValidationLevel, PVOID *ValidationInfo, PBOOLEAN Authoritative)
{
    FIXME("(%s, %s): stub\n", debugstr_w(LogonServer), debugstr_w(ComputerName));
    if (ValidationInfo) *ValidationInfo = NULL;
    if (Authoritative) *Authoritative = FALSE;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetLogonSamLogonEx(LPWSTR LogonServer, LPWSTR ComputerName, ULONG LogonLevel,
                                     PVOID LogonInfo, ULONG ValidationLevel, PVOID *ValidationInfo,
                                     PBOOLEAN Authoritative, PULONG ExtraFlags,
                                     PVOID Reserved1, PVOID Reserved2)
{
    FIXME("(%s, %s): stub\n", debugstr_w(LogonServer), debugstr_w(ComputerName));
    if (ValidationInfo) *ValidationInfo = NULL;
    if (Authoritative) *Authoritative = FALSE;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetLogonSamLogonWithFlags(LPWSTR LogonServer, LPWSTR ComputerName,
                                            PVOID Authenticator, PVOID ReturnAuthenticator,
                                            ULONG LogonLevel, PVOID LogonInfo,
                                            ULONG ValidationLevel, PVOID *ValidationInfo,
                                            PBOOLEAN Authoritative, PULONG ExtraFlags)
{
    FIXME("(%s, %s): stub\n", debugstr_w(LogonServer), debugstr_w(ComputerName));
    if (ValidationInfo) *ValidationInfo = NULL;
    if (Authoritative) *Authoritative = FALSE;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetLogonSendToSam(LPWSTR PrimaryName, LPWSTR ComputerName, PVOID Authenticator,
                                    PVOID ReturnAuthenticator, PVOID OpaqueBuffer, ULONG OpaqueSize)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

DWORD WINAPI I_NetLogonUasLogoff(LPWSTR ServerName, LPWSTR UserName, PVOID *LogoffInfo)
{
    FIXME("(%s, %s): stub\n", debugstr_w(ServerName), debugstr_w(UserName));
    if (LogoffInfo) *LogoffInfo = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_NetLogonUasLogon(LPWSTR ServerName, LPWSTR UserName, PVOID *LogonInfo)
{
    FIXME("(%s, %s): stub\n", debugstr_w(ServerName), debugstr_w(UserName));
    if (LogonInfo) *LogonInfo = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_NetQueryLocatorNameMappings(PVOID *Mappings)
{
    FIXME("(%p): stub\n", Mappings);
    if (Mappings) *Mappings = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_NetQuerySecureChannelDCInfo(PVOID Info)
{
    FIXME("(%p): stub\n", Info);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_NetRequestLocatorNameMappingsUpdate(PVOID Arg1, ULONG Arg2)
{
    FIXME("(%p, %lu): stub\n", Arg1, Arg2);
    return ERROR_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerAuthenticate(LPWSTR PrimaryName, LPWSTR AccountName, ULONG AccountType,
                                        LPWSTR ComputerName, PVOID ClientCred, PVOID ServerCred)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerAuthenticate2(LPWSTR PrimaryName, LPWSTR AccountName, ULONG AccountType,
                                         LPWSTR ComputerName, PVOID ClientCred, PVOID ServerCred,
                                         PULONG NegotiateFlags)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerAuthenticate3(LPWSTR PrimaryName, LPWSTR AccountName, ULONG AccountType,
                                         LPWSTR ComputerName, PVOID ClientCred, PVOID ServerCred,
                                         PULONG NegotiateFlags, PULONG AccountRid)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    if (AccountRid) *AccountRid = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerAuthenticateKerberos(LPWSTR PrimaryName, LPWSTR AccountName,
                                                ULONG AccountType, LPWSTR ComputerName,
                                                PULONG NegotiateFlags, PULONG AccountRid)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    if (AccountRid) *AccountRid = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerGetTrustInfo(LPWSTR TrustedDcName, LPWSTR AccountName, ULONG AccountType,
                                        LPWSTR ComputerName, PVOID Authenticator,
                                        PVOID ReturnAuthenticator, PVOID EncryptedNewOwf,
                                        PVOID EncryptedOldOwf, PVOID *TrustInfo)
{
    FIXME("(%s, %s): stub\n", debugstr_w(TrustedDcName), debugstr_w(AccountName));
    if (TrustInfo) *TrustInfo = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerPasswordGet(LPWSTR PrimaryName, LPWSTR AccountName, ULONG AccountType,
                                       LPWSTR ComputerName, PVOID Authenticator,
                                       PVOID ReturnAuthenticator, PVOID EncryptedNtOwf)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerPasswordSet(LPWSTR PrimaryName, LPWSTR AccountName, ULONG AccountType,
                                       LPWSTR ComputerName, PVOID Authenticator,
                                       PVOID ReturnAuthenticator, PVOID UasNewPassword)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerPasswordSet2(LPWSTR PrimaryName, LPWSTR AccountName, ULONG AccountType,
                                        LPWSTR ComputerName, PVOID Authenticator,
                                        PVOID ReturnAuthenticator, PVOID ClearNewPassword)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(AccountName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerReqChallenge(LPWSTR PrimaryName, LPWSTR ComputerName,
                                        PVOID ClientChallenge, PVOID ServerChallenge)
{
    FIXME("(%s, %s): stub\n", debugstr_w(PrimaryName), debugstr_w(ComputerName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetServerTrustPasswordsGet(LPWSTR TrustedDcName, LPWSTR AccountName,
                                             ULONG AccountType, LPWSTR ComputerName,
                                             PVOID Authenticator, PVOID ReturnAuthenticator,
                                             PVOID EncryptedNewOwf, PVOID EncryptedOldOwf)
{
    FIXME("(%s, %s): stub\n", debugstr_w(TrustedDcName), debugstr_w(AccountName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetlogonComputeClientDigest(LPWSTR ServerName, LPWSTR DomainName,
                                              PVOID Message, ULONG MessageSize,
                                              PVOID NewDigest, PVOID OldDigest)
{
    FIXME("(%s, %s): stub\n", debugstr_w(ServerName), debugstr_w(DomainName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetlogonComputeClientSignature(LPWSTR ServerName, LPWSTR DomainName,
                                                 PVOID Message, ULONG MessageSize,
                                                 PVOID Signature, ULONG SignatureSize,
                                                 PVOID Arg7, PVOID Arg8, PVOID Arg9)
{
    FIXME("(%s, %s): stub\n", debugstr_w(ServerName), debugstr_w(DomainName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetlogonComputeServerDigest(LPWSTR ServerName, LPWSTR DomainName,
                                              PVOID Message, ULONG MessageSize,
                                              PVOID NewDigest, PVOID OldDigest)
{
    FIXME("(%s, %s): stub\n", debugstr_w(ServerName), debugstr_w(DomainName));
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI I_NetlogonComputeServerSignature(LPWSTR ServerName, LPWSTR DomainName,
                                                 PVOID Message, ULONG MessageSize,
                                                 PVOID Signature, ULONG SignatureSize,
                                                 PVOID Arg7, PVOID Arg8, PVOID Arg9)
{
    FIXME("(%s, %s): stub\n", debugstr_w(ServerName), debugstr_w(DomainName));
    return STATUS_NOT_SUPPORTED;
}

DWORD WINAPI I_NetlogonGetTrustRid(LPWSTR ServerName, LPWSTR DomainName, PULONG Rid)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_w(ServerName), debugstr_w(DomainName), Rid);
    if (Rid) *Rid = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_RpcExtInitializeExtensionPoint(ULONG ExtensionPoint, PVOID OutInterface)
{
    FIXME("(%lu, %p): stub\n", ExtensionPoint, OutInterface);
    return ERROR_NOT_SUPPORTED;
}

/* =========================================================================
 * Remote Authz Extension Exports (ext-ms-win-authz-remote-l1-1-0 -> logoncli)
 * ========================================================================= */

DWORD WINAPI AuthzrExtAccessCheck(HANDLE hContext, DWORD Flags, PVOID pRequest,
                                  PVOID pSecurityDescriptor, PVOID pOptionalSdArray,
                                  PVOID pReply)
{
    FIXME("(%p, 0x%lx, %p, %p, %p, %p): stub\n", hContext, Flags, pRequest,
          pSecurityDescriptor, pOptionalSdArray, pReply);
    return RPC_S_SERVER_UNAVAILABLE;
}

DWORD WINAPI AuthzrExtFreeContext(HANDLE *phContext)
{
    TRACE("(%p)\n", phContext);
    if (!phContext || !*phContext)
        return ERROR_SUCCESS;
    *phContext = NULL;
    return ERROR_SUCCESS;
}

BOOL WINAPI AuthzrExtFreeResourceManager(RPC_BINDING_HANDLE *phBinding)
{
    TRACE("(%p)\n", phBinding);
    if (phBinding && *phBinding)
        RpcBindingFree(phBinding);
    return TRUE;
}

DWORD WINAPI AuthzrExtGetInformationFromContext(HANDLE hContext, DWORD InfoClass, PVOID pOut)
{
    FIXME("(%p, %lu, %p): stub\n", hContext, InfoClass, pOut);
    return RPC_S_SERVER_UNAVAILABLE;
}

DWORD WINAPI AuthzrExtInitializeCompoundContext(HANDLE hUser, HANDLE hDevice, HANDLE *phCompound)
{
    TRACE("(%p, %p, %p)\n", hUser, hDevice, phCompound);
    if (phCompound) *phCompound = NULL;
    if (hUser == hDevice)
        return ERROR_INVALID_PARAMETER;
    return RPC_S_SERVER_UNAVAILABLE;
}

DWORD WINAPI AuthzrExtInitializeContextFromSid(HANDLE hRm, DWORD Flags, PSID pSid,
                                               PLARGE_INTEGER pExpiration, PLUID pIdentifier,
                                               PVOID pDynamicGroupArgs, HANDLE *phContext)
{
    FIXME("(%p, 0x%lx, %p, %p, %p, %p, %p)\n", hRm, Flags, pSid, pExpiration,
          pIdentifier, pDynamicGroupArgs, phContext);
    if (phContext) *phContext = NULL;
    return RPC_S_SERVER_UNAVAILABLE;
}

RPC_STATUS WINAPI AuthzrExtInitializeRemoteResourceManager(PVOID pRemoteInfo, LPWSTR PrincipalName,
                                                           PVOID pOutHandle)
{
    FIXME("(%p, %s, %p): stub\n", pRemoteInfo, debugstr_w(PrincipalName), pOutHandle);
    if (pOutHandle) *(void **)pOutHandle = NULL;
    return RPC_S_SERVER_UNAVAILABLE;
}

DWORD WINAPI AuthzrExtModifyClaims(HANDLE hContext, PVOID pClaimOps, PVOID pClaims,
                                   PVOID pDeviceClaimOps, PVOID pDeviceClaims)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", hContext, pClaimOps, pClaims,
          pDeviceClaimOps, pDeviceClaims);
    return RPC_S_SERVER_UNAVAILABLE;
}

static void cleanup_binding_cache(void)
{
    struct binding_cache_entry *e, *next;
    EnterCriticalSection(&binding_cs);
    LIST_FOR_EACH_ENTRY_SAFE(e, next, &binding_cache, struct binding_cache_entry, entry)
    {
        list_remove(&e->entry);
        free_binding_entry(e);
    }
    LeaveCriticalSection(&binding_cs);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
            cleanup_binding_cache();
        break;
    }
    return TRUE;
}
