/*
 * Copyright 2026 Alistair Leslie-Hughes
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
#include "windef.h"
#include "winbase.h"

#include "lm.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wkscli);

/************************************************************
 *                NetGetJoinInformation (wkscli.@)
 */
NET_API_STATUS NET_API_FUNCTION NetGetJoinInformation(
    LPCWSTR Server,
    LPWSTR *Name,
    PNETSETUP_JOIN_STATUS type)
{
    static const WCHAR workgroupW[] = L"Workgroup";

    FIXME("Semi-stub %s %p %p\n", wine_dbgstr_w(Server), Name, type);

    if (!Name || !type)
        return ERROR_INVALID_PARAMETER;

    NetApiBufferAllocate(sizeof(workgroupW), (LPVOID *)Name);
    lstrcpyW(*Name, workgroupW);
    *type = NetSetupWorkgroupName;

    return NERR_Success;
}

/************************************************************
 *                NetUseAdd (wkscli.@)
 */
NET_API_STATUS WINAPI NetUseAdd(LMSTR servername, DWORD level, LPBYTE bufptr, LPDWORD parm_err)
{
    FIXME("%s %ld %p %p stub\n", debugstr_w(servername), level, bufptr, parm_err);
    return NERR_Success;
}

/************************************************************
 *                NetUseDel (wkscli.@)
 */
NET_API_STATUS WINAPI NetUseDel(LMSTR servername, LMSTR usename, DWORD forcecond)
{
    FIXME("%s %s %ld stub\n", debugstr_w(servername), debugstr_w(usename), forcecond);
    return NERR_Success;
}

/************************************************************
 *                NetUseEnum (wkscli.@)
 */
NET_API_STATUS WINAPI NetUseEnum(LMSTR server, DWORD level, LPBYTE* bufptr, DWORD prefmaxsize,
                                  LPDWORD entriesread, LPDWORD totalentries, LPDWORD resumehandle)
{
    FIXME("stub (%p, %ld, %p, %ld, %p, %p, %p)\n", server, level, bufptr, prefmaxsize,
           entriesread, totalentries, resumehandle);
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *                NetUseGetInfo (wkscli.@)
 */
NET_API_STATUS WINAPI NetUseGetInfo(LMSTR server, LMSTR name, DWORD level, LPBYTE *bufptr)
{
    FIXME("stub (%p, %p, %ld, %p)\n", server, name, level, bufptr);
    return ERROR_NOT_SUPPORTED;
}

/************************************************************
 *                NetWkstaTransportEnum (wkscli.@)
 */
NET_API_STATUS WINAPI NetWkstaTransportEnum(LMSTR ServerName, DWORD level, PBYTE* pbuf,
      DWORD prefmaxlen, LPDWORD read_entries,
      PDWORD total_entries, PDWORD hresume)
{
    FIXME(":%s, 0x%08lx, %p, 0x%08lx, %p, %p, %p\n", debugstr_w(ServerName),
            level, pbuf, prefmaxlen, read_entries, total_entries,hresume);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetAddAlternateComputerName(LPCWSTR server, LPCWSTR alt_name, LPCWSTR domain_acct,
                                                  LPCWSTR acct_pwd, ULONG reserved)
{
    FIXME("(%s, %s, %s, %p, %lu): stub\n", debugstr_w(server), debugstr_w(alt_name), debugstr_w(domain_acct), acct_pwd, reserved);
    if (!alt_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetEnumerateComputerNames(LPCWSTR server, NET_COMPUTER_NAME_TYPE name_type, ULONG reserved,
                                                DWORD *entry_count, LPWSTR **computer_names)
{
    WCHAR comp[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp);
    LPWSTR *arr;
    WCHAR *str;
    SIZE_T size;

    TRACE("(%s, %d, %lu, %p, %p)\n", debugstr_w(server), name_type, reserved, entry_count, computer_names);
    if (!entry_count || !computer_names) return ERROR_INVALID_PARAMETER;
    *entry_count = 0;
    *computer_names = NULL;
    if (reserved) return ERROR_INVALID_PARAMETER;
    if (name_type == NetAlternateComputerNames) return NERR_Success;
    if (!GetComputerNameW(comp, &len)) return GetLastError();
    size = sizeof(LPWSTR) + (len + 1) * sizeof(WCHAR);
    if (NetApiBufferAllocate(size, (void **)&arr) != NERR_Success) return ERROR_NOT_ENOUGH_MEMORY;
    str = (WCHAR *)(arr + 1);
    lstrcpyW(str, comp);
    arr[0] = str;
    *entry_count = 1;
    *computer_names = arr;
    return NERR_Success;
}

NET_API_STATUS WINAPI NetGetJoinableOUs(LPCWSTR server, LPCWSTR domain, LPCWSTR account, LPCWSTR password,
                                        DWORD *ou_count, LPWSTR **ous)
{
    FIXME("(%s, %s, %s, %p, %p, %p): stub\n", debugstr_w(server), debugstr_w(domain), debugstr_w(account), password, ou_count, ous);
    if (ou_count) *ou_count = 0;
    if (ous) *ous = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetJoinDomain(LPCWSTR server, LPCWSTR domain, LPCWSTR account_ou, LPCWSTR account,
                                    LPCWSTR password, DWORD join_options)
{
    FIXME("(%s, %s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(domain), debugstr_w(account_ou),
          debugstr_w(account), password, join_options);
    if (!domain) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetRemoveAlternateComputerName(LPCWSTR server, LPCWSTR alt_name, LPCWSTR domain_acct,
                                                     LPCWSTR acct_pwd, ULONG reserved)
{
    FIXME("(%s, %s, %s, %p, %lu): stub\n", debugstr_w(server), debugstr_w(alt_name), debugstr_w(domain_acct), acct_pwd, reserved);
    if (!alt_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetRenameMachineInDomain(LPCWSTR server, LPCWSTR new_name, LPCWSTR account,
                                               LPCWSTR password, DWORD rename_options)
{
    FIXME("(%s, %s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(new_name), debugstr_w(account), password, rename_options);
    if (!new_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetSetPrimaryComputerName(LPCWSTR server, LPCWSTR primary_name, LPCWSTR domain_acct,
                                                LPCWSTR acct_pwd, ULONG reserved)
{
    FIXME("(%s, %s, %s, %p, %lu): stub\n", debugstr_w(server), debugstr_w(primary_name), debugstr_w(domain_acct), acct_pwd, reserved);
    if (!primary_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetUnjoinDomain(LPCWSTR server, LPCWSTR account, LPCWSTR password, DWORD unjoin_options)
{
    FIXME("(%s, %s, %p, %#lx): stub\n", debugstr_w(server), debugstr_w(account), password, unjoin_options);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetValidateName(LPCWSTR server, LPCWSTR name, LPCWSTR account, LPCWSTR password,
                                      NETSETUP_NAME_TYPE name_type)
{
    FIXME("(%s, %s, %s, %p, %d): stub\n", debugstr_w(server), debugstr_w(name), debugstr_w(account), password, name_type);
    if (!name || !name[0]) return ERROR_INVALID_PARAMETER;
    return NERR_Success;
}

NET_API_STATUS WINAPI NetWkstaGetInfo(LPWSTR server, DWORD level, LPBYTE *bufptr)
{
    static const WCHAR workgroupW[] = L"WORKGROUP";
    WCHAR comp[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp);
    OSVERSIONINFOW osvi;

    TRACE("(%s, %lu, %p)\n", debugstr_w(server), level, bufptr);
    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;
    if (level != 100 && level != 101 && level != 102) return ERROR_INVALID_LEVEL;
    if (!GetComputerNameW(comp, &len)) return GetLastError();
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    GetVersionExW(&osvi);

    if (level == 100)
    {
        WKSTA_INFO_100 *info;
        SIZE_T sz = sizeof(*info) + (len + 1) * sizeof(WCHAR) + sizeof(workgroupW);
        if (NetApiBufferAllocate(sz, (void **)&info) != NERR_Success) return ERROR_NOT_ENOUGH_MEMORY;
        info->wki100_platform_id = PLATFORM_ID_NT;
        info->wki100_ver_major = osvi.dwMajorVersion;
        info->wki100_ver_minor = osvi.dwMinorVersion;
        info->wki100_computername = (WCHAR *)(info + 1);
        lstrcpyW(info->wki100_computername, comp);
        info->wki100_langroup = info->wki100_computername + len + 1;
        lstrcpyW(info->wki100_langroup, workgroupW);
        *bufptr = (LPBYTE)info;
        return NERR_Success;
    }
    if (level == 101)
    {
        WKSTA_INFO_101 *info;
        SIZE_T sz = sizeof(*info) + (len + 1) * sizeof(WCHAR) + sizeof(workgroupW) + sizeof(WCHAR);
        if (NetApiBufferAllocate(sz, (void **)&info) != NERR_Success) return ERROR_NOT_ENOUGH_MEMORY;
        info->wki101_platform_id = PLATFORM_ID_NT;
        info->wki101_ver_major = osvi.dwMajorVersion;
        info->wki101_ver_minor = osvi.dwMinorVersion;
        info->wki101_computername = (WCHAR *)(info + 1);
        lstrcpyW(info->wki101_computername, comp);
        info->wki101_langroup = info->wki101_computername + len + 1;
        lstrcpyW(info->wki101_langroup, workgroupW);
        info->wki101_lanroot = info->wki101_langroup + ARRAY_SIZE(workgroupW);
        info->wki101_lanroot[0] = 0;
        *bufptr = (LPBYTE)info;
        return NERR_Success;
    }
    {
        WKSTA_INFO_102 *info;
        SIZE_T sz = sizeof(*info) + (len + 1) * sizeof(WCHAR) + sizeof(workgroupW) + sizeof(WCHAR);
        if (NetApiBufferAllocate(sz, (void **)&info) != NERR_Success) return ERROR_NOT_ENOUGH_MEMORY;
        info->wki102_platform_id = PLATFORM_ID_NT;
        info->wki102_ver_major = osvi.dwMajorVersion;
        info->wki102_ver_minor = osvi.dwMinorVersion;
        info->wki102_computername = (WCHAR *)(info + 1);
        lstrcpyW(info->wki102_computername, comp);
        info->wki102_langroup = info->wki102_computername + len + 1;
        lstrcpyW(info->wki102_langroup, workgroupW);
        info->wki102_lanroot = info->wki102_langroup + ARRAY_SIZE(workgroupW);
        info->wki102_lanroot[0] = 0;
        info->wki102_logged_on_users = 1;
        *bufptr = (LPBYTE)info;
        return NERR_Success;
    }
}

NET_API_STATUS WINAPI NetWkstaSetInfo(LPWSTR server, DWORD level, LPBYTE buffer, DWORD *parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(server), level, buffer, parm_err);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetWkstaStatisticsGet(LPWSTR server, DWORD level, DWORD options, LPBYTE *bufptr)
{
    FIXME("(%s, %lu, %#lx, %p): stub\n", debugstr_w(server), level, options, bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetWkstaTransportAdd(LPWSTR server, DWORD level, LPBYTE buf, DWORD *parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(server), level, buf, parm_err);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetWkstaTransportDel(LPWSTR server, LPWSTR transport_name, DWORD ucond)
{
    FIXME("(%s, %s, %lu): stub\n", debugstr_w(server), debugstr_w(transport_name), ucond);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetWkstaUserEnum(LPWSTR server, DWORD level, LPBYTE *bufptr, DWORD prefmaxlen,
                                       DWORD *entriesread, DWORD *totalentries, DWORD *resumehandle)
{
    FIXME("(%s, %lu, %p, %lu, %p, %p, %p): stub\n",
          debugstr_w(server), level, bufptr, prefmaxlen, entriesread, totalentries, resumehandle);
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetWkstaUserGetInfo(LPWSTR reserved, DWORD level, LPBYTE *bufptr)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(reserved), level, bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetWkstaUserSetInfo(LPWSTR reserved, DWORD level, LPBYTE buf, DWORD *parm_err)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(reserved), level, buf, parm_err);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetpWkstaClientCertificateMappingAdd(LPCWSTR server, DWORD level, void *info)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, info);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetpWkstaClientCertificateMappingEnum(LPCWSTR server, DWORD level, void **bufptr,
                                                            DWORD prefmaxlen, DWORD *entriesread, DWORD *totalentries)
{
    FIXME("(%s, %lu, %p, %lu, %p, %p): stub\n", debugstr_w(server), level, bufptr, prefmaxlen, entriesread, totalentries);
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetpWkstaClientCertificateMappingGet(LPCWSTR server, LPCWSTR name, DWORD level,
                                                           void *arg4, void *arg5, void *arg6, void **bufptr)
{
    FIXME("(%s, %s, %lu, %p, %p, %p, %p): stub\n", debugstr_w(server), debugstr_w(name), level, arg4, arg5, arg6, bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetpWkstaClientCertificateMappingModify(LPCWSTR server, DWORD level, void *info)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(server), level, info);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetpWkstaClientCertificateMappingRemove(LPCWSTR server, LPCWSTR name, DWORD flags)
{
    FIXME("(%s, %s, %#lx): stub\n", debugstr_w(server), debugstr_w(name), flags);
    return ERROR_NOT_SUPPORTED;
}

NET_API_STATUS WINAPI NetpWkstaClientSmbDirectModuleControl(DWORD control_code, void *data)
{
    FIXME("(%lu, %p): stub\n", control_code, data);
    return ERROR_NOT_SUPPORTED;
}
