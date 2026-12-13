/*
 * Windows Firewall API - Network Isolation (AppContainer) helpers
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

DWORD WINAPI NetworkIsolationAddAllowEnterpriseIdRule(const WCHAR *enterprise_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(enterprise_id), flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteAllowEnterpriseIdRule(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationCreateAllInterfacesContainer(DWORD flags, const WCHAR *name, const WCHAR *desc,
                                                          DWORD count, const void *caps, void *reserved)
{
    FIXME("(%#lx, %s, %s, %lu, %p, %p) stub\n", flags, debugstr_w(name), debugstr_w(desc), count, caps, reserved);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteAllInterfacesContainer(void)
{
    FIXME("() stub\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationCreateAppContainer(PSID sid, const WCHAR *name, const WCHAR *desc,
                                                const WCHAR *working_dir, const WCHAR *user, DWORD flags)
{
    FIXME("(%p, %s, %s, %s, %s, %#lx) stub\n", sid, debugstr_w(name), debugstr_w(desc),
          debugstr_w(working_dir), debugstr_w(user), flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteAppContainer(PSID sid, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", sid, flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteUserAppContainers(PSID user_sid)
{
    FIXME("(%p) stub\n", user_sid);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationCreateAppContainerLoopbackRules(PSID sid, const WCHAR *name, const WCHAR *desc,
                                                             DWORD count, const void *sids, DWORD flags, void *reserved)
{
    FIXME("(%p, %s, %s, %lu, %p, %#lx, %p) stub\n", sid, debugstr_w(name), debugstr_w(desc),
          count, sids, flags, reserved);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteAppContainerLoopbackRules(PSID sid, const WCHAR *name, DWORD count,
                                                             const void *sids, DWORD flags)
{
    FIXME("(%p, %s, %lu, %p, %#lx) stub\n", sid, debugstr_w(name), count, sids, flags);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationCreateContainer(DWORD type, const WCHAR *name, const WCHAR *desc,
                                             DWORD count, const void *caps, void *reserved)
{
    FIXME("(%lu, %s, %s, %lu, %p, %p) stub\n", type, debugstr_w(name), debugstr_w(desc), count, caps, reserved);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteContainer(DWORD type, const WCHAR *name)
{
    FIXME("(%lu, %s) stub\n", type, debugstr_w(name));
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationCreateInterfaceContainer(const GUID *iface_luid, DWORD flags, const WCHAR *name,
                                                      const WCHAR *desc, DWORD count, const void *caps, void *reserved)
{
    FIXME("(%s, %#lx, %s, %s, %lu, %p, %p) stub\n", debugstr_guid(iface_luid), flags,
          debugstr_w(name), debugstr_w(desc), count, caps, reserved);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDeleteInterfaceContainer(const GUID *iface_luid)
{
    FIXME("(%s) stub\n", debugstr_guid(iface_luid));
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDiagnoseConnectFailure(const WCHAR *server_name)
{
    FIXME("(%s) stub\n", debugstr_w(server_name));
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDiagnoseConnectFailureAndGetInfo(const WCHAR *server_name, DWORD *info)
{
    FIXME("(%s, %p) stub\n", debugstr_w(server_name), info);
    if (info) *info = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDiagnoseListen(void)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationDiagnoseSocketCreation(void)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationEnumAppContainers(DWORD flags, DWORD *count, void **containers)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, count, containers);
    if (!count || !containers)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *containers = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationEnumerateAppContainerRules(void **rules)
{
    FIXME("(%p) stub\n", rules);
    if (rules) *rules = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationFreeAppContainers(void *containers)
{
    FwFree(containers);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationGetAppContainer(DWORD flags, PSID sid, DWORD *count, void **containers)
{
    FIXME("(%#lx, %p, %p, %p) stub\n", flags, sid, count, containers);
    if (count) *count = 0;
    if (containers) *containers = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI NetworkIsolationGetAppContainerConfig(DWORD *count, SID_AND_ATTRIBUTES **sids)
{
    FIXME("(%p, %p) stub\n", count, sids);
    if (!count || !sids)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    *sids = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationSetAppContainerConfig(DWORD count, const SID_AND_ATTRIBUTES *sids)
{
    FIXME("(%lu, %p) stub\n", count, sids);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationGetEnterpriseId(const WCHAR *server_name, DWORD flags, WCHAR **enterprise_id)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(server_name), flags, enterprise_id);
    if (enterprise_id) *enterprise_id = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationGetEnterpriseIdAsync(const WCHAR *server_name, DWORD flags, void *ctx,
                                                  void *callback, HANDLE *op_handle)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(server_name), flags, ctx, callback, op_handle);
    if (!op_handle)
        return ERROR_INVALID_PARAMETER;
    *op_handle = FwAlloc(sizeof(DWORD));
    return *op_handle ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI NetworkIsolationGetEnterpriseIdClose(HANDLE op_handle, BOOL wait_for_op)
{
    FwFree(op_handle);
    return ERROR_SUCCESS;
}

DWORD WINAPI NetworkIsolationRegisterForAppContainerChanges(DWORD flags, void *callback,
                                                            void *context, HANDLE *reg_handle)
{
    FIXME("(%#lx, %p, %p, %p) stub\n", flags, callback, context, reg_handle);
    if (!reg_handle)
        return ERROR_INVALID_PARAMETER;
    *reg_handle = FwAlloc(sizeof(DWORD));
    return *reg_handle ? ERROR_SUCCESS : ERROR_OUTOFMEMORY;
}

DWORD WINAPI NetworkIsolationUnregisterForAppContainerChanges(HANDLE reg_handle)
{
    FwFree(reg_handle);
    return ERROR_SUCCESS;
}

HRESULT WINAPI NetworkIsolationSetupAppContainerBinaries(PSID sid, const WCHAR *package_full_name,
                                                        const WCHAR *package_folder, const WCHAR *display_name,
                                                        BOOL binaries_fully_computed, const WCHAR *const *binaries,
                                                        DWORD binaries_count)
{
    FIXME("(%p, %s, %s, %s, %d, %p, %lu) stub\n", sid, debugstr_w(package_full_name),
          debugstr_w(package_folder), debugstr_w(display_name), binaries_fully_computed,
          binaries, binaries_count);
    return S_OK;
}
