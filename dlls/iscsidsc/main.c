/*
 * iSCSI Discovery Library (iscsidsc.dll)
 *
 * Copyright 2026 Wine Contributors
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnls.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(iscsidsc);

typedef ULONG ISDSC_STATUS;
typedef ULONGLONG ISCSI_SECURITY_FLAGS;

#define MAX_ISCSI_NAME_LEN 223

#define ISDSC_TARGET_NOT_FOUND      0xefff0003u
#define ISDSC_SERVICE_UNAVAILABLE   0xefff0012u
#define ISDSC_SESSION_NOT_FOUND     0xefff001bu

struct iscsi_version_info
{
    ULONG MajorVersion;
    ULONG MinorVersion;
    ULONG BuildNumber;
};

static CRITICAL_SECTION iscsi_cs;
static CRITICAL_SECTION_DEBUG iscsi_cs_debug =
{
    0, 0, &iscsi_cs,
    { &iscsi_cs_debug.ProcessLocksList, &iscsi_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": iscsi_cs") }
};
static CRITICAL_SECTION iscsi_cs = { &iscsi_cs_debug, -1, 0, 0, 0, 0 };

static WCHAR initiator_node_name[MAX_ISCSI_NAME_LEN + 1] = L"iqn.1991-05.com.microsoft:wine";

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

static ISDSC_STATUS report_empty_multisz_a(PULONG buffer_size, PCHAR buffer)
{
    if (!buffer_size) return ERROR_INVALID_PARAMETER;
    if (!buffer || *buffer_size < 2)
    {
        *buffer_size = 2;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    buffer[0] = 0;
    buffer[1] = 0;
    *buffer_size = 2;
    return ERROR_SUCCESS;
}

static ISDSC_STATUS report_empty_multisz_w(PULONG buffer_size, PWCHAR buffer)
{
    if (!buffer_size) return ERROR_INVALID_PARAMETER;
    if (!buffer || *buffer_size < 2)
    {
        *buffer_size = 2;
        return ERROR_INSUFFICIENT_BUFFER;
    }
    buffer[0] = 0;
    buffer[1] = 0;
    *buffer_size = 2;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI GetIScsiVersionInformation(struct iscsi_version_info *version_info)
{
    TRACE("(%p)\n", version_info);

    if (!version_info) return ERROR_INVALID_PARAMETER;
    version_info->MajorVersion = 1;
    version_info->MinorVersion = 0;
    version_info->BuildNumber = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI GetIScsiInitiatorNodeNameW(PWCHAR initiator_name)
{
    TRACE("(%p)\n", initiator_name);

    if (!initiator_name) return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&iscsi_cs);
    lstrcpynW(initiator_name, initiator_node_name, MAX_ISCSI_NAME_LEN + 1);
    LeaveCriticalSection(&iscsi_cs);
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI GetIScsiInitiatorNodeNameA(PCHAR initiator_name)
{
    WCHAR wide_name[MAX_ISCSI_NAME_LEN + 1];
    ISDSC_STATUS status;

    TRACE("(%p)\n", initiator_name);

    if (!initiator_name) return ERROR_INVALID_PARAMETER;

    status = GetIScsiInitiatorNodeNameW(wide_name);
    if (status != ERROR_SUCCESS) return status;

    WideCharToMultiByte(CP_ACP, 0, wide_name, -1, initiator_name, MAX_ISCSI_NAME_LEN + 1, NULL, NULL);
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI SetIScsiInitiatorNodeNameW(PWCHAR initiator_name)
{
    TRACE("(%s)\n", debugstr_w(initiator_name));

    EnterCriticalSection(&iscsi_cs);
    if (initiator_name && initiator_name[0])
        lstrcpynW(initiator_node_name, initiator_name, MAX_ISCSI_NAME_LEN + 1);
    else
        lstrcpynW(initiator_node_name, L"iqn.1991-05.com.microsoft:wine", MAX_ISCSI_NAME_LEN + 1);
    LeaveCriticalSection(&iscsi_cs);
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI SetIScsiInitiatorNodeNameA(PCHAR initiator_name)
{
    WCHAR wide_name[MAX_ISCSI_NAME_LEN + 1];

    TRACE("(%s)\n", debugstr_a(initiator_name));

    if (!initiator_name || !initiator_name[0])
        return SetIScsiInitiatorNodeNameW(NULL);

    MultiByteToWideChar(CP_ACP, 0, initiator_name, -1, wide_name, ARRAY_SIZE(wide_name));
    wide_name[MAX_ISCSI_NAME_LEN] = 0;
    return SetIScsiInitiatorNodeNameW(wide_name);
}

ISDSC_STATUS WINAPI AddISNSServerA(PCHAR address)
{
    FIXME("(%s): stub\n", debugstr_a(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddISNSServerW(PWCHAR address)
{
    FIXME("(%s): stub\n", debugstr_w(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveISNSServerA(PCHAR address)
{
    FIXME("(%s): stub\n", debugstr_a(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveISNSServerW(PWCHAR address)
{
    FIXME("(%s): stub\n", debugstr_w(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RefreshISNSServerA(PCHAR address)
{
    FIXME("(%s): stub\n", debugstr_a(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RefreshISNSServerW(PWCHAR address)
{
    FIXME("(%s): stub\n", debugstr_w(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI ReportISNSServerListA(PULONG buffer_size, PCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_a(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportISNSServerListW(PULONG buffer_size, PWCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_w(buffer_size, buffer);
}

ISDSC_STATUS WINAPI AddIScsiConnectionA(PVOID session_id, PVOID reserved, ULONG port_num,
                                        PVOID target_portal, ISCSI_SECURITY_FLAGS security_flags,
                                        PVOID login_options, ULONG key_size, PCHAR key,
                                        PVOID connection_id)
{
    FIXME("(%p, %p, %lu, %p, %s, %p, %lu, %p, %p): stub\n", session_id, reserved, port_num,
          target_portal, wine_dbgstr_longlong(security_flags), login_options, key_size, key,
          connection_id);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddIScsiConnectionW(PVOID session_id, PVOID reserved, ULONG port_num,
                                        PVOID target_portal, ISCSI_SECURITY_FLAGS security_flags,
                                        PVOID login_options, ULONG key_size, PCHAR key,
                                        PVOID connection_id)
{
    FIXME("(%p, %p, %lu, %p, %s, %p, %lu, %p, %p): stub\n", session_id, reserved, port_num,
          target_portal, wine_dbgstr_longlong(security_flags), login_options, key_size, key,
          connection_id);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveIScsiConnection(PVOID session_id, PVOID connection_id)
{
    FIXME("(%p, %p): stub\n", session_id, connection_id);
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI AddIScsiSendTargetPortalA(PCHAR initiator_instance, ULONG port_num,
                                              PVOID login_options, ISCSI_SECURITY_FLAGS security_flags,
                                              PVOID portal)
{
    FIXME("(%s, %lu, %p, %s, %p): stub\n", debugstr_a(initiator_instance), port_num,
          login_options, wine_dbgstr_longlong(security_flags), portal);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddIScsiSendTargetPortalW(PWCHAR initiator_instance, ULONG port_num,
                                              PVOID login_options, ISCSI_SECURITY_FLAGS security_flags,
                                              PVOID portal)
{
    FIXME("(%s, %lu, %p, %s, %p): stub\n", debugstr_w(initiator_instance), port_num,
          login_options, wine_dbgstr_longlong(security_flags), portal);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RefreshIScsiSendTargetPortalA(PCHAR initiator_instance, ULONG port_num, PVOID portal)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_a(initiator_instance), port_num, portal);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RefreshIScsiSendTargetPortalW(PWCHAR initiator_instance, ULONG port_num, PVOID portal)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(initiator_instance), port_num, portal);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveIScsiSendTargetPortalA(PCHAR initiator_instance, ULONG port_num, PVOID portal)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_a(initiator_instance), port_num, portal);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveIScsiSendTargetPortalW(PWCHAR initiator_instance, ULONG port_num, PVOID portal)
{
    FIXME("(%s, %lu, %p): stub\n", debugstr_w(initiator_instance), port_num, portal);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddIScsiStaticTargetA(PCHAR target_name, PCHAR target_alias, ULONG target_flags,
                                          BOOLEAN persist, PVOID mappings, PVOID login_options,
                                          PVOID portal_group)
{
    FIXME("(%s, %s, %#lx, %u, %p, %p, %p): stub\n", debugstr_a(target_name),
          debugstr_a(target_alias), target_flags, persist, mappings, login_options, portal_group);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddIScsiStaticTargetW(PWCHAR target_name, PWCHAR target_alias, ULONG target_flags,
                                          BOOLEAN persist, PVOID mappings, PVOID login_options,
                                          PVOID portal_group)
{
    FIXME("(%s, %s, %#lx, %u, %p, %p, %p): stub\n", debugstr_w(target_name),
          debugstr_w(target_alias), target_flags, persist, mappings, login_options, portal_group);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveIScsiStaticTargetA(PCHAR target_name)
{
    FIXME("(%s): stub\n", debugstr_a(target_name));
    return ISDSC_TARGET_NOT_FOUND;
}

ISDSC_STATUS WINAPI RemoveIScsiStaticTargetW(PWCHAR target_name)
{
    FIXME("(%s): stub\n", debugstr_w(target_name));
    return ISDSC_TARGET_NOT_FOUND;
}

ISDSC_STATUS WINAPI AddPersistentIScsiDeviceA(PCHAR device_path)
{
    FIXME("(%s): stub\n", debugstr_a(device_path));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddPersistentIScsiDeviceW(PWCHAR device_path)
{
    FIXME("(%s): stub\n", debugstr_w(device_path));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemovePersistentIScsiDeviceA(PCHAR device_path)
{
    FIXME("(%s): stub\n", debugstr_a(device_path));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemovePersistentIScsiDeviceW(PWCHAR device_path)
{
    FIXME("(%s): stub\n", debugstr_w(device_path));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI ClearPersistentIScsiDevices(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI SetupPersistentIScsiDevices(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI SetupPersistentIScsiVolumes(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI AddRadiusServerA(PCHAR address)
{
    FIXME("(%s): stub\n", debugstr_a(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI AddRadiusServerW(PWCHAR address)
{
    FIXME("(%s): stub\n", debugstr_w(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveRadiusServerA(PCHAR address)
{
    FIXME("(%s): stub\n", debugstr_a(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI RemoveRadiusServerW(PWCHAR address)
{
    FIXME("(%s): stub\n", debugstr_w(address));
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI ReportRadiusServerListA(PULONG buffer_size, PCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_a(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportRadiusServerListW(PULONG buffer_size, PWCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_w(buffer_size, buffer);
}

ISDSC_STATUS WINAPI GetDevicesForIScsiSessionA(PVOID session_id, PULONG device_count, PVOID devices)
{
    FIXME("(%p, %p, %p): stub\n", session_id, device_count, devices);
    if (device_count) *device_count = 0;
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI GetDevicesForIScsiSessionW(PVOID session_id, PULONG device_count, PVOID devices)
{
    FIXME("(%p, %p, %p): stub\n", session_id, device_count, devices);
    if (device_count) *device_count = 0;
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI GetIScsiIKEInfoA(PCHAR initiator_name, ULONG port_num, PULONG reserved, PVOID auth_info)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_a(initiator_name), port_num, reserved, auth_info);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI GetIScsiIKEInfoW(PWCHAR initiator_name, ULONG port_num, PULONG reserved, PVOID auth_info)
{
    FIXME("(%s, %lu, %p, %p): stub\n", debugstr_w(initiator_name), port_num, reserved, auth_info);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI SetIScsiIKEInfoA(PCHAR initiator_name, ULONG port_num, PVOID auth_info, BOOLEAN persist)
{
    FIXME("(%s, %lu, %p, %u): stub\n", debugstr_a(initiator_name), port_num, auth_info, persist);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI SetIScsiIKEInfoW(PWCHAR initiator_name, ULONG port_num, PVOID auth_info, BOOLEAN persist)
{
    FIXME("(%s, %lu, %p, %u): stub\n", debugstr_w(initiator_name), port_num, auth_info, persist);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI GetIScsiSessionListA(PULONG buffer_size, PULONG session_count, PVOID session_info)
{
    TRACE("(%p, %p, %p)\n", buffer_size, session_count, session_info);
    if (!buffer_size || !session_count) return ERROR_INVALID_PARAMETER;
    *buffer_size = 0;
    *session_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI GetIScsiSessionListW(PULONG buffer_size, PULONG session_count, PVOID session_info)
{
    TRACE("(%p, %p, %p)\n", buffer_size, session_count, session_info);
    if (!buffer_size || !session_count) return ERROR_INVALID_PARAMETER;
    *buffer_size = 0;
    *session_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI GetIScsiSessionListEx(PULONG buffer_size, PULONG session_count, PVOID session_info)
{
    TRACE("(%p, %p, %p)\n", buffer_size, session_count, session_info);
    if (!buffer_size || !session_count) return ERROR_INVALID_PARAMETER;
    *buffer_size = 0;
    *session_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI GetIScsiTargetInformationA(PCHAR target_name, PCHAR discovery_mechanism,
                                               ULONG info_class, PULONG buffer_size, PVOID buffer)
{
    FIXME("(%s, %s, %lu, %p, %p): stub\n", debugstr_a(target_name),
          debugstr_a(discovery_mechanism), info_class, buffer_size, buffer);
    return ISDSC_TARGET_NOT_FOUND;
}

ISDSC_STATUS WINAPI GetIScsiTargetInformationW(PWCHAR target_name, PWCHAR discovery_mechanism,
                                               ULONG info_class, PULONG buffer_size, PVOID buffer)
{
    FIXME("(%s, %s, %lu, %p, %p): stub\n", debugstr_w(target_name),
          debugstr_w(discovery_mechanism), info_class, buffer_size, buffer);
    return ISDSC_TARGET_NOT_FOUND;
}

ISDSC_STATUS WINAPI LoginIScsiTargetA(PCHAR target_name, BOOLEAN is_informational,
                                      PCHAR initiator_instance, ULONG port_num,
                                      PVOID target_portal, ISCSI_SECURITY_FLAGS security_flags,
                                      PVOID mappings, PVOID login_options, ULONG key_size,
                                      PCHAR key, BOOLEAN is_persistent,
                                      PVOID unique_session_id, PVOID unique_connection_id)
{
    FIXME("(%s, %u, %s, %lu, %p, %s, %p, %p, %lu, %p, %u, %p, %p): stub\n",
          debugstr_a(target_name), is_informational, debugstr_a(initiator_instance),
          port_num, target_portal, wine_dbgstr_longlong(security_flags), mappings,
          login_options, key_size, key, is_persistent, unique_session_id, unique_connection_id);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI LoginIScsiTargetW(PWCHAR target_name, BOOLEAN is_informational,
                                      PWCHAR initiator_instance, ULONG port_num,
                                      PVOID target_portal, ISCSI_SECURITY_FLAGS security_flags,
                                      PVOID mappings, PVOID login_options, ULONG key_size,
                                      PCHAR key, BOOLEAN is_persistent,
                                      PVOID unique_session_id, PVOID unique_connection_id)
{
    FIXME("(%s, %u, %s, %lu, %p, %s, %p, %p, %lu, %p, %u, %p, %p): stub\n",
          debugstr_w(target_name), is_informational, debugstr_w(initiator_instance),
          port_num, target_portal, wine_dbgstr_longlong(security_flags), mappings,
          login_options, key_size, key, is_persistent, unique_session_id, unique_connection_id);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI LogoutIScsiTarget(PVOID session_id)
{
    FIXME("(%p): stub\n", session_id);
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI RemoveIScsiPersistentTargetA(PCHAR initiator_instance, ULONG port_num,
                                                 PCHAR target_name, PVOID portal)
{
    FIXME("(%s, %lu, %s, %p): stub\n", debugstr_a(initiator_instance), port_num,
          debugstr_a(target_name), portal);
    return ISDSC_TARGET_NOT_FOUND;
}

ISDSC_STATUS WINAPI RemoveIScsiPersistentTargetW(PWCHAR initiator_instance, ULONG port_num,
                                                 PWCHAR target_name, PVOID portal)
{
    FIXME("(%s, %lu, %s, %p): stub\n", debugstr_w(initiator_instance), port_num,
          debugstr_w(target_name), portal);
    return ISDSC_TARGET_NOT_FOUND;
}

ISDSC_STATUS WINAPI ReportActiveIScsiTargetMappingsA(PULONG buffer_size, PULONG mapping_count, PVOID mappings)
{
    TRACE("(%p, %p, %p)\n", buffer_size, mapping_count, mappings);
    if (!buffer_size || !mapping_count) return ERROR_INVALID_PARAMETER;
    *buffer_size = 0;
    *mapping_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportActiveIScsiTargetMappingsW(PULONG buffer_size, PULONG mapping_count, PVOID mappings)
{
    TRACE("(%p, %p, %p)\n", buffer_size, mapping_count, mappings);
    if (!buffer_size || !mapping_count) return ERROR_INVALID_PARAMETER;
    *buffer_size = 0;
    *mapping_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiInitiatorListA(PULONG buffer_size, PCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_a(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportIScsiInitiatorListW(PULONG buffer_size, PWCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_w(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportIScsiPersistentLoginsA(PULONG count, PVOID logins, PULONG buffer_size)
{
    TRACE("(%p, %p, %p)\n", count, logins, buffer_size);
    if (!count || !buffer_size) return ERROR_INVALID_PARAMETER;
    *count = 0;
    *buffer_size = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiPersistentLoginsW(PULONG count, PVOID logins, PULONG buffer_size)
{
    TRACE("(%p, %p, %p)\n", count, logins, buffer_size);
    if (!count || !buffer_size) return ERROR_INVALID_PARAMETER;
    *count = 0;
    *buffer_size = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiSendTargetPortalsA(PULONG portal_count, PVOID portal_info)
{
    TRACE("(%p, %p)\n", portal_count, portal_info);
    if (!portal_count) return ERROR_INVALID_PARAMETER;
    *portal_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiSendTargetPortalsW(PULONG portal_count, PVOID portal_info)
{
    TRACE("(%p, %p)\n", portal_count, portal_info);
    if (!portal_count) return ERROR_INVALID_PARAMETER;
    *portal_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiSendTargetPortalsExA(PULONG portal_count, PULONG portal_info_size, PVOID portal_info)
{
    TRACE("(%p, %p, %p)\n", portal_count, portal_info_size, portal_info);
    if (!portal_count || !portal_info_size) return ERROR_INVALID_PARAMETER;
    *portal_count = 0;
    *portal_info_size = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiSendTargetPortalsExW(PULONG portal_count, PULONG portal_info_size, PVOID portal_info)
{
    TRACE("(%p, %p, %p)\n", portal_count, portal_info_size, portal_info);
    if (!portal_count || !portal_info_size) return ERROR_INVALID_PARAMETER;
    *portal_count = 0;
    *portal_info_size = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiTargetPortalsA(PCHAR initiator_name, PCHAR target_name,
                                              USHORT portal_tag, PULONG element_count, PVOID portals)
{
    TRACE("(%s, %s, %u, %p, %p)\n", debugstr_a(initiator_name), debugstr_a(target_name),
          portal_tag, element_count, portals);
    if (!element_count) return ERROR_INVALID_PARAMETER;
    *element_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiTargetPortalsW(PWCHAR initiator_name, PWCHAR target_name,
                                              USHORT portal_tag, PULONG element_count, PVOID portals)
{
    TRACE("(%s, %s, %u, %p, %p)\n", debugstr_w(initiator_name), debugstr_w(target_name),
          portal_tag, element_count, portals);
    if (!element_count) return ERROR_INVALID_PARAMETER;
    *element_count = 0;
    return ERROR_SUCCESS;
}

ISDSC_STATUS WINAPI ReportIScsiTargetsA(BOOLEAN force_update, PULONG buffer_size, PCHAR buffer)
{
    TRACE("(%u, %p, %p)\n", force_update, buffer_size, buffer);
    return report_empty_multisz_a(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportIScsiTargetsW(BOOLEAN force_update, PULONG buffer_size, PWCHAR buffer)
{
    TRACE("(%u, %p, %p)\n", force_update, buffer_size, buffer);
    return report_empty_multisz_w(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportPersistentIScsiDevicesA(PULONG buffer_size, PCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_a(buffer_size, buffer);
}

ISDSC_STATUS WINAPI ReportPersistentIScsiDevicesW(PULONG buffer_size, PWCHAR buffer)
{
    TRACE("(%p, %p)\n", buffer_size, buffer);
    return report_empty_multisz_w(buffer_size, buffer);
}

ISDSC_STATUS WINAPI SendScsiInquiry(PVOID session_id, ULONGLONG lun, UCHAR evpd_cmddt,
                                    UCHAR page_code, PUCHAR scsi_status, PULONG response_size,
                                    PUCHAR response_buffer, PULONG sense_size, PUCHAR sense_buffer)
{
    FIXME("(%p, %s, %#x, %#x, %p, %p, %p, %p, %p): stub\n", session_id, wine_dbgstr_longlong(lun),
          evpd_cmddt, page_code, scsi_status, response_size, response_buffer, sense_size, sense_buffer);
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI SendScsiReadCapacity(PVOID session_id, ULONGLONG lun, PUCHAR scsi_status,
                                         PULONG response_size, PUCHAR response_buffer,
                                         PULONG sense_size, PUCHAR sense_buffer)
{
    FIXME("(%p, %s, %p, %p, %p, %p, %p): stub\n", session_id, wine_dbgstr_longlong(lun),
          scsi_status, response_size, response_buffer, sense_size, sense_buffer);
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI SendScsiReportLuns(PVOID session_id, PUCHAR scsi_status,
                                       PULONG response_size, PUCHAR response_buffer,
                                       PULONG sense_size, PUCHAR sense_buffer)
{
    FIXME("(%p, %p, %p, %p, %p, %p): stub\n", session_id, scsi_status, response_size,
          response_buffer, sense_size, sense_buffer);
    return ISDSC_SESSION_NOT_FOUND;
}

ISDSC_STATUS WINAPI SetIScsiGroupPresharedKey(ULONG key_length, PUCHAR key, BOOLEAN persist)
{
    FIXME("(%lu, %p, %u): stub\n", key_length, key, persist);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI SetIScsiInitiatorCHAPSharedSecret(ULONG secret_length, PUCHAR secret)
{
    FIXME("(%lu, %p): stub\n", secret_length, secret);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI SetIScsiInitiatorRADIUSSharedSecret(ULONG secret_length, PUCHAR secret)
{
    FIXME("(%lu, %p): stub\n", secret_length, secret);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI SetIScsiTunnelModeOuterAddressA(PCHAR initiator_name, ULONG port_num,
                                                    ULONG destination_port, PCHAR outer_address,
                                                    BOOLEAN persist)
{
    FIXME("(%s, %lu, %lu, %s, %u): stub\n", debugstr_a(initiator_name), port_num,
          destination_port, debugstr_a(outer_address), persist);
    return ISDSC_SERVICE_UNAVAILABLE;
}

ISDSC_STATUS WINAPI SetIScsiTunnelModeOuterAddressW(PWCHAR initiator_name, ULONG port_num,
                                                    ULONG destination_port, PWCHAR outer_address,
                                                    BOOLEAN persist)
{
    FIXME("(%s, %lu, %lu, %s, %u): stub\n", debugstr_w(initiator_name), port_num,
          destination_port, debugstr_w(outer_address), persist);
    return ISDSC_SERVICE_UNAVAILABLE;
}
