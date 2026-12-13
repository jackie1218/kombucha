/*
 * Distributed File System (DFS) Client API (dfscli.dll)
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "lmerr.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dfscli);

DWORD WINAPI I_NetDfsIsThisADomainName(const WCHAR *name)
{
    FIXME("(%s) stub\n", debugstr_w(name));
    if (!name || !name[0]) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_SUCH_DOMAIN;
}

DWORD WINAPI NetDfsAdd(WCHAR *dfs_entry_path, WCHAR *server_name, WCHAR *share_name,
        WCHAR *comment, DWORD flags)
{
    FIXME("(%s, %s, %s, %s, %#lx) stub\n", debugstr_w(dfs_entry_path),
          debugstr_w(server_name), debugstr_w(share_name), debugstr_w(comment), flags);
    if (!dfs_entry_path || !server_name || !share_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsAddFtRoot(WCHAR *server_name, WCHAR *root_share, WCHAR *ft_dfs_name,
        WCHAR *comment, DWORD flags)
{
    FIXME("(%s, %s, %s, %s, %#lx) stub\n", debugstr_w(server_name), debugstr_w(root_share),
          debugstr_w(ft_dfs_name), debugstr_w(comment), flags);
    if (!server_name || !root_share || !ft_dfs_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsAddRootTarget(WCHAR *dfs_path, WCHAR *target_path, ULONG major_version,
        WCHAR *comment, ULONG flags)
{
    FIXME("(%s, %s, %lu, %s, %#lx) stub\n", debugstr_w(dfs_path), debugstr_w(target_path),
          major_version, debugstr_w(comment), flags);
    if (!dfs_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsAddStdRoot(WCHAR *server_name, WCHAR *root_share, WCHAR *comment, DWORD flags)
{
    FIXME("(%s, %s, %s, %#lx) stub\n", debugstr_w(server_name), debugstr_w(root_share),
          debugstr_w(comment), flags);
    if (!server_name || !root_share) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsAddStdRootForced(WCHAR *server_name, WCHAR *root_share, WCHAR *comment,
        WCHAR *store)
{
    FIXME("(%s, %s, %s, %s) stub\n", debugstr_w(server_name), debugstr_w(root_share),
          debugstr_w(comment), debugstr_w(store));
    if (!server_name || !root_share) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsEnum(WCHAR *dfs_name, DWORD level, DWORD pref_max_len, BYTE **buffer,
        DWORD *entries_read, DWORD *resume_handle)
{
    FIXME("(%s, %lu, %lu, %p, %p, %p) stub\n", debugstr_w(dfs_name), level, pref_max_len,
          buffer, entries_read, resume_handle);
    if (!dfs_name || !buffer || !entries_read) return ERROR_INVALID_PARAMETER;
    *buffer = NULL;
    *entries_read = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI NetDfsGetClientInfo(WCHAR *dfs_entry_path, WCHAR *server_name, WCHAR *share_name,
        DWORD level, BYTE **buffer)
{
    FIXME("(%s, %s, %s, %lu, %p) stub\n", debugstr_w(dfs_entry_path), debugstr_w(server_name),
          debugstr_w(share_name), level, buffer);
    if (!dfs_entry_path || !buffer) return ERROR_INVALID_PARAMETER;
    *buffer = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsGetDcAddress(WCHAR *server_name, WCHAR **dc_ip_address, BOOLEAN *is_root,
        ULONG *timeout)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(server_name), dc_ip_address, is_root, timeout);
    if (!server_name || !dc_ip_address) return ERROR_INVALID_PARAMETER;
    *dc_ip_address = NULL;
    if (is_root) *is_root = FALSE;
    if (timeout) *timeout = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsGetFtContainerSecurity(WCHAR *domain_name, SECURITY_INFORMATION sec_info,
        PSECURITY_DESCRIPTOR *sd, ULONG *sd_len)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(domain_name), sec_info, sd, sd_len);
    if (!domain_name || !sd || !sd_len) return ERROR_INVALID_PARAMETER;
    *sd = NULL;
    *sd_len = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsGetInfo(WCHAR *dfs_entry_path, WCHAR *server_name, WCHAR *share_name,
        DWORD level, BYTE **buffer)
{
    FIXME("(%s, %s, %s, %lu, %p) stub\n", debugstr_w(dfs_entry_path), debugstr_w(server_name),
          debugstr_w(share_name), level, buffer);
    if (!dfs_entry_path || !buffer) return ERROR_INVALID_PARAMETER;
    *buffer = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsGetSecurity(WCHAR *dfs_entry_path, SECURITY_INFORMATION sec_info,
        PSECURITY_DESCRIPTOR *sd, ULONG *sd_len)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(dfs_entry_path), sec_info, sd, sd_len);
    if (!dfs_entry_path || !sd || !sd_len) return ERROR_INVALID_PARAMETER;
    *sd = NULL;
    *sd_len = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsGetStdContainerSecurity(WCHAR *machine_name, SECURITY_INFORMATION sec_info,
        PSECURITY_DESCRIPTOR *sd, ULONG *sd_len)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(machine_name), sec_info, sd, sd_len);
    if (!machine_name || !sd || !sd_len) return ERROR_INVALID_PARAMETER;
    *sd = NULL;
    *sd_len = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsGetSupportedNamespaceVersion(DWORD origin, WCHAR *name, void **version_info)
{
    FIXME("(%lu, %s, %p) stub\n", origin, debugstr_w(name), version_info);
    if (!version_info) return ERROR_INVALID_PARAMETER;
    *version_info = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsManagerGetConfigInfo(DWORD unk1, DWORD unk2, WCHAR *server, WCHAR *root,
        WCHAR *share, void *info, DWORD size)
{
    FIXME("(%lu, %lu, %s, %s, %s, %p, %lu) stub\n", unk1, unk2, debugstr_w(server),
          debugstr_w(root), debugstr_w(share), info, size);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsManagerInitialize(WCHAR *server_name, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(server_name), flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsManagerSendSiteInfo(WCHAR *server_name, WCHAR *root_share, void *site_info)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(server_name), debugstr_w(root_share), site_info);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsMove(WCHAR *old_path, WCHAR *new_path, ULONG flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(old_path), debugstr_w(new_path), flags);
    if (!old_path || !new_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsRemove(WCHAR *dfs_entry_path, WCHAR *server_name, WCHAR *share_name)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(dfs_entry_path), debugstr_w(server_name),
          debugstr_w(share_name));
    if (!dfs_entry_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsRemoveFtRoot(WCHAR *server_name, WCHAR *root_share, WCHAR *ft_dfs_name,
        DWORD flags)
{
    FIXME("(%s, %s, %s, %#lx) stub\n", debugstr_w(server_name), debugstr_w(root_share),
          debugstr_w(ft_dfs_name), flags);
    if (!server_name || !root_share || !ft_dfs_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsRemoveFtRootForced(WCHAR *domain_name, WCHAR *server_name, WCHAR *root_share,
        WCHAR *ft_dfs_name, DWORD flags)
{
    FIXME("(%s, %s, %s, %s, %#lx) stub\n", debugstr_w(domain_name), debugstr_w(server_name),
          debugstr_w(root_share), debugstr_w(ft_dfs_name), flags);
    if (!domain_name || !server_name || !root_share || !ft_dfs_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsRemoveRootTarget(WCHAR *dfs_path, WCHAR *target_path, ULONG flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(dfs_path), debugstr_w(target_path), flags);
    if (!dfs_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsRemoveStdRoot(WCHAR *server_name, WCHAR *root_share, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(server_name), debugstr_w(root_share), flags);
    if (!server_name || !root_share) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsRename(WCHAR *path, WCHAR *new_path)
{
    FIXME("(%s, %s) stub\n", debugstr_w(path), debugstr_w(new_path));
    if (!path || !new_path) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsSetClientInfo(WCHAR *dfs_entry_path, WCHAR *server_name, WCHAR *share_name,
        DWORD level, BYTE *buffer)
{
    FIXME("(%s, %s, %s, %lu, %p) stub\n", debugstr_w(dfs_entry_path), debugstr_w(server_name),
          debugstr_w(share_name), level, buffer);
    if (!dfs_entry_path || !buffer) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsSetFtContainerSecurity(WCHAR *domain_name, SECURITY_INFORMATION sec_info,
        PSECURITY_DESCRIPTOR sd)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(domain_name), sec_info, sd);
    if (!domain_name || !sd) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetDfsSetInfo(WCHAR *dfs_entry_path, WCHAR *server_name, WCHAR *share_name,
        DWORD level, BYTE *buffer)
{
    FIXME("(%s, %s, %s, %lu, %p) stub\n", debugstr_w(dfs_entry_path), debugstr_w(server_name),
          debugstr_w(share_name), level, buffer);
    if (!dfs_entry_path || !buffer) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsSetSecurity(WCHAR *dfs_entry_path, SECURITY_INFORMATION sec_info,
        PSECURITY_DESCRIPTOR sd)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(dfs_entry_path), sec_info, sd);
    if (!dfs_entry_path || !sd) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NetDfsSetStdContainerSecurity(WCHAR *machine_name, SECURITY_INFORMATION sec_info,
        PSECURITY_DESCRIPTOR sd)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(machine_name), sec_info, sd);
    if (!machine_name || !sd) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}
