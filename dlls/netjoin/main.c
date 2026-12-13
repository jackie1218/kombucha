/*
 * Domain Join Helper Library (netjoin.dll)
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
#include <stdio.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmapibuf.h"
#include "lmjoin.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(netjoin);

DWORD WINAPI NetCreateProvisioningPackage(void *params, BYTE **package_bin_data,
        DWORD *package_bin_data_size, WCHAR **package_text_data)
{
    FIXME("(%p, %p, %p, %p) stub\n", params, package_bin_data, package_bin_data_size,
          package_text_data);
    if (!params) return ERROR_INVALID_PARAMETER;
    if (package_bin_data) *package_bin_data = NULL;
    if (package_bin_data_size) *package_bin_data_size = 0;
    if (package_text_data) *package_text_data = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetProvisionComputerAccount(const WCHAR *domain, const WCHAR *machine_name,
        const WCHAR *machine_account_ou, const WCHAR *dc_name, DWORD options,
        BYTE **provision_bin_data, DWORD *provision_bin_data_size, WCHAR **provision_text_data)
{
    FIXME("(%s, %s, %s, %s, %#lx, %p, %p, %p) stub\n", debugstr_w(domain),
          debugstr_w(machine_name), debugstr_w(machine_account_ou), debugstr_w(dc_name),
          options, provision_bin_data, provision_bin_data_size, provision_text_data);
    if (!domain || !machine_name) return ERROR_INVALID_PARAMETER;
    if (provision_bin_data) *provision_bin_data = NULL;
    if (provision_bin_data_size) *provision_bin_data_size = 0;
    if (provision_text_data) *provision_text_data = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetRequestOfflineDomainJoin(BYTE *provision_bin_data, DWORD provision_bin_data_size,
        DWORD options, const WCHAR *windows_path)
{
    FIXME("(%p, %lu, %#lx, %s) stub\n", provision_bin_data, provision_bin_data_size,
          options, debugstr_w(windows_path));
    if (!provision_bin_data || !provision_bin_data_size) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetRequestProvisioningPackageInstall(BYTE *package_bin_data,
        DWORD package_bin_data_size, DWORD options, const WCHAR *windows_path, void *reserved)
{
    FIXME("(%p, %lu, %#lx, %s, %p) stub\n", package_bin_data, package_bin_data_size,
          options, debugstr_w(windows_path), reserved);
    if (!package_bin_data || !package_bin_data_size) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI NetSetuppOpenLog(void)
{
    TRACE("()\n");
}

void WINAPI NetSetuppCloseLog(void)
{
    TRACE("()\n");
}

void CDECL NetpLogPrintHelper(const char *fmt, ...)
{
    va_list args;
    char buf[512];

    if (!fmt) return;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    TRACE("%s", buf);
}

DWORD WINAPI NetpAvoidNetlogonSpnSet(BOOL avoid)
{
    TRACE("(%d)\n", avoid);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpChangeMachineName(const WCHAR *new_name, const WCHAR *account,
        const WCHAR *password, DWORD options, BOOL local_only, void *reserved)
{
    FIXME("(%s, %s, %p, %#lx, %d, %p) stub\n", debugstr_w(new_name), debugstr_w(account),
          password, options, local_only, reserved);
    if (!new_name || !new_name[0]) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpControlServices(DWORD control, DWORD service_mask)
{
    FIXME("(%lu, %#lx) stub\n", control, service_mask);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpCrackNamesStatus2Win32Error(DWORD ds_name_error)
{
    TRACE("(%lu)\n", ds_name_error);
    switch (ds_name_error)
    {
    case 0: return ERROR_SUCCESS;
    case 1: return ERROR_NO_SUCH_USER;
    case 2: return ERROR_NONE_MAPPED;
    case 3: return ERROR_NO_SUCH_DOMAIN;
    case 4: return ERROR_DS_NAME_NOT_UNIQUE;
    case 5: return ERROR_INVALID_PARAMETER;
    case 6: return ERROR_NO_SUCH_DOMAIN;
    default: return ERROR_GEN_FAILURE;
    }
}

DWORD WINAPI NetpCreateComputerObjectInDs(void *join_ctx, const WCHAR *account,
        const WCHAR *password, const WCHAR *machine_ou, const WCHAR *dc_name,
        const WCHAR *domain, DWORD options, DWORD flags, void *p1, void *p2,
        void *p3, void *p4, void *p5)
{
    FIXME("(%p, %s, %p, %s, %s, %s, %#lx, %#lx, ...) stub\n", join_ctx, debugstr_w(account),
          password, debugstr_w(machine_ou), debugstr_w(dc_name), debugstr_w(domain),
          options, flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpDoDomainJoin(const WCHAR *machine, const WCHAR *domain, const WCHAR *machine_ou,
        const WCHAR *account, const WCHAR *password, DWORD options)
{
    FIXME("(%s, %s, %s, %s, %p, %#lx) stub\n", debugstr_w(machine), debugstr_w(domain),
          debugstr_w(machine_ou), debugstr_w(account), password, options);
    if (!domain) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpDomainJoinLicensingCheck(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpGetJoinInformation(const WCHAR *server, WCHAR **name_buffer,
        NETSETUP_JOIN_STATUS *buffer_type)
{
    static const WCHAR workgroupW[] = L"WORKGROUP";
    WCHAR *buf;

    TRACE("(%s, %p, %p)\n", debugstr_w(server), name_buffer, buffer_type);
    if (!name_buffer || !buffer_type) return ERROR_INVALID_PARAMETER;

    if (NetApiBufferAllocate(sizeof(workgroupW), (void **)&buf) != NERR_Success)
        return ERROR_NOT_ENOUGH_MEMORY;
    memcpy(buf, workgroupW, sizeof(workgroupW));
    *name_buffer = buf;
    *buffer_type = NetSetupWorkgroupName;
    return NERR_Success;
}

DWORD WINAPI NetpGetListOfJoinableOUs(const WCHAR *domain, const WCHAR *account,
        const WCHAR *password, DWORD *ou_count, WCHAR ***ous)
{
    FIXME("(%s, %s, %p, %p, %p) stub\n", debugstr_w(domain), debugstr_w(account),
          password, ou_count, ous);
    if (!domain || !ou_count || !ous) return ERROR_INVALID_PARAMETER;
    *ou_count = 0;
    *ous = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpGetLsaPrimaryDomain(const WCHAR *server, const WCHAR *reserved,
        void **domain_info, void **policy_handle)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(server), debugstr_w(reserved),
          domain_info, policy_handle);
    if (domain_info) *domain_info = NULL;
    if (policy_handle) *policy_handle = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpGetMachineAccountName(WCHAR **account_name, DWORD *flags)
{
    WCHAR comp[MAX_COMPUTERNAME_LENGTH + 2];
    DWORD len = MAX_COMPUTERNAME_LENGTH + 1;
    WCHAR *buf;

    TRACE("(%p, %p)\n", account_name, flags);
    if (!account_name) return ERROR_INVALID_PARAMETER;
    if (!GetComputerNameW(comp, &len)) return GetLastError();
    comp[len] = '$';
    comp[len + 1] = 0;
    if (NetApiBufferAllocate((len + 2) * sizeof(WCHAR), (void **)&buf) != NERR_Success)
        return ERROR_NOT_ENOUGH_MEMORY;
    memcpy(buf, comp, (len + 2) * sizeof(WCHAR));
    *account_name = buf;
    if (flags) *flags = 0;
    return ERROR_SUCCESS;
}

BOOL WINAPI NetpIsSetupInProgress(void)
{
    TRACE("()\n");
    return FALSE;
}

DWORD WINAPI NetpJoinProviderInitialize(void *provider, void *reserved)
{
    FIXME("(%p, %p) stub\n", provider, reserved);
    if (!provider) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpJoinProvider2Initialize(void *provider, void *reserved)
{
    FIXME("(%p, %p) stub\n", provider, reserved);
    if (!provider) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpJoinProvider3Initialize(void *provider, void *reserved)
{
    FIXME("(%p, %p) stub\n", provider, reserved);
    if (!provider) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpJoinProvider4Initialize(void *provider, void *reserved)
{
    FIXME("(%p, %p) stub\n", provider, reserved);
    if (!provider) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpMachineValidToJoin(const WCHAR *machine, void **lsa_handle, DWORD *flags)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(machine), lsa_handle, flags);
    if (lsa_handle) *lsa_handle = NULL;
    if (flags) *flags = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpManageIPCConnect(const WCHAR *remote_name, const WCHAR *account,
        const WCHAR *password, DWORD options)
{
    FIXME("(%s, %s, %p, %#lx) stub\n", debugstr_w(remote_name), debugstr_w(account),
          password, options);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpManageMachineAccountWithSid(const WCHAR *dc_name, const WCHAR *account,
        const WCHAR *password, const WCHAR *machine_pwd, PSID sid, DWORD options, DWORD flags)
{
    FIXME("(%s, %s, %p, %p, %p, %#lx, %#lx) stub\n", debugstr_w(dc_name), debugstr_w(account),
          password, machine_pwd, sid, options, flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpQueryService(const WCHAR *service_name, DWORD *state, DWORD *start_type)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(service_name), state, start_type);
    if (!service_name) return ERROR_INVALID_PARAMETER;
    if (state) *state = 1 /* SERVICE_STOPPED */;
    if (start_type) *start_type = 3 /* SERVICE_DEMAND_START */;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpSeparateUserAndDomain(const WCHAR *qualified_name, WCHAR **user, WCHAR **domain)
{
    const WCHAR *sep;
    size_t ulen, dlen;

    TRACE("(%s, %p, %p)\n", debugstr_w(qualified_name), user, domain);
    if (!qualified_name || !user || !domain) return ERROR_INVALID_PARAMETER;

    *user = NULL;
    *domain = NULL;
    sep = wcschr(qualified_name, '\\');
    if (sep)
    {
        dlen = (size_t)(sep - qualified_name);
        ulen = lstrlenW(sep + 1);
        if (NetApiBufferAllocate((dlen + 1) * sizeof(WCHAR), (void **)domain) != NERR_Success)
            return ERROR_NOT_ENOUGH_MEMORY;
        memcpy(*domain, qualified_name, dlen * sizeof(WCHAR));
        (*domain)[dlen] = 0;
        if (NetApiBufferAllocate((ulen + 1) * sizeof(WCHAR), (void **)user) != NERR_Success)
        {
            NetApiBufferFree(*domain);
            *domain = NULL;
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        memcpy(*user, sep + 1, (ulen + 1) * sizeof(WCHAR));
        return ERROR_SUCCESS;
    }

    ulen = lstrlenW(qualified_name);
    if (NetApiBufferAllocate((ulen + 1) * sizeof(WCHAR), (void **)user) != NERR_Success)
        return ERROR_NOT_ENOUGH_MEMORY;
    memcpy(*user, qualified_name, (ulen + 1) * sizeof(WCHAR));
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpSetComputerAccountPassword(const WCHAR *domain, const WCHAR *account,
        const WCHAR *password, const WCHAR *dc_name, DWORD flags)
{
    FIXME("(%s, %s, %p, %s, %#lx) stub\n", debugstr_w(domain), debugstr_w(account),
          password, debugstr_w(dc_name), flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpStopService(const WCHAR *service_name, DWORD timeout_ms)
{
    FIXME("(%s, %lu) stub\n", debugstr_w(service_name), timeout_ms);
    if (!service_name) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpUnJoinDomain(const WCHAR *account, const WCHAR *password, const WCHAR *reserved,
        DWORD options)
{
    FIXME("(%s, %p, %s, %#lx) stub\n", debugstr_w(account), password, debugstr_w(reserved), options);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpUpdateAutoenrolConfig(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetpValidateName(const WCHAR *server, const WCHAR *name, const WCHAR *account,
        const WCHAR *password, NETSETUP_NAME_TYPE name_type)
{
    TRACE("(%s, %s, %s, %p, %u)\n", debugstr_w(server), debugstr_w(name),
          debugstr_w(account), password, name_type);
    if (!name || !name[0]) return ERROR_INVALID_NAME;
    if (name_type == NetSetupUnknown || name_type > NetSetupNonExistentDomain)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}
