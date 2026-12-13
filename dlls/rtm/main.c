/*
 * Routing Table Manager v2 & Multicast Group Manager (rtm.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winsock2.h"
#include "in6addr.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rtm);

#ifndef ERROR_NO_MORE_ROUTES
#define ERROR_NO_MORE_ROUTES ERROR_NO_MORE_ITEMS
#endif
#ifndef ERROR_NO_MESSAGES
#define ERROR_NO_MESSAGES ERROR_NO_MORE_ITEMS
#endif

typedef struct _RTM_NET_ADDRESS
{
    USHORT AddressFamily;
    USHORT NumBits;
    UCHAR  AddrBits[16];
} RTM_NET_ADDRESS, *PRTM_NET_ADDRESS;

struct rtm_handle_obj
{
    DWORD magic;
    DWORD kind;
};

#define RTM_HANDLE_MAGIC 0x52544d32u

static HANDLE rtm_alloc_handle(DWORD kind)
{
    struct rtm_handle_obj *obj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*obj));
    if (!obj) return NULL;
    obj->magic = RTM_HANDLE_MAGIC;
    obj->kind = kind;
    return (HANDLE)obj;
}

static BOOL rtm_free_handle(HANDLE h)
{
    struct rtm_handle_obj *obj = (struct rtm_handle_obj *)h;
    if (!obj || obj->magic != RTM_HANDLE_MAGIC) return FALSE;
    obj->magic = 0;
    HeapFree(GetProcessHeap(), 0, obj);
    return TRUE;
}

/* Prefix table helpers */

DWORD WINAPI CreateTable(UINT max_bytes, HANDLE *table)
{
    TRACE("(%u, %p)\n", max_bytes, table);
    if (!table) return ERROR_INVALID_PARAMETER;
    *table = rtm_alloc_handle(1);
    return *table ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI DestroyTable(HANDLE table)
{
    TRACE("(%p)\n", table);
    return rtm_free_handle(table) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI CheckTable(HANDLE table)
{
    TRACE("(%p)\n", table);
    return table ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI DumpTable(HANDLE table, DWORD flags)
{
    TRACE("(%p, %#lx)\n", table, flags);
    return table ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI BestMatchInTable(HANDLE table, UCHAR *key_bits, void **best_data)
{
    FIXME("(%p, %p, %p) stub\n", table, key_bits, best_data);
    if (best_data) *best_data = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI NextMatchInTable(HANDLE table, void *curr_data, void **next_data)
{
    FIXME("(%p, %p, %p) stub\n", table, curr_data, next_data);
    if (next_data) *next_data = NULL;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI SearchInTable(HANDLE table, UINT num_bits, UCHAR *key_bits, void **best_data, void **exact_data)
{
    FIXME("(%p, %u, %p, %p, %p) stub\n", table, num_bits, key_bits, best_data, exact_data);
    if (best_data) *best_data = NULL;
    if (exact_data) *exact_data = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InsertIntoTable(HANDLE table, UINT num_bits, UCHAR *key_bits, void *context, void *data)
{
    FIXME("(%p, %u, %p, %p, %p) stub\n", table, num_bits, key_bits, context, data);
    return table ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI DeleteFromTable(HANDLE table, UINT num_bits, UCHAR *key_bits, void *context, void **data)
{
    FIXME("(%p, %u, %p, %p, %p) stub\n", table, num_bits, key_bits, context, data);
    if (data) *data = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI EnumOverTable(HANDLE table, UINT *start_len, UCHAR *start_bits, UINT *stop_len,
        UCHAR *stop_bits, UINT *num_items, void **items, void *context)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n", table, start_len, start_bits,
          stop_len, stop_bits, num_items, items, context);
    if (num_items) *num_items = 0;
    return ERROR_NO_MORE_ITEMS;
}

/* Multicast Group Manager (MGM) */

DWORD WINAPI MgmInitialize(void *routing_config, void *mgm_callbacks)
{
    FIXME("(%p, %p) stub\n", routing_config, mgm_callbacks);
    return NO_ERROR;
}

DWORD WINAPI MgmDeInitialize(void)
{
    FIXME("() stub\n");
    return NO_ERROR;
}

DWORD WINAPI MgmRegisterMProtocol(void *info, DWORD protocol_id, DWORD component_id, HANDLE *handle)
{
    FIXME("(%p, %lu, %lu, %p) stub\n", info, protocol_id, component_id, handle);
    if (!handle) return ERROR_INVALID_PARAMETER;
    *handle = rtm_alloc_handle(2);
    return *handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI MgmDeRegisterMProtocol(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    return rtm_free_handle(handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI MgmTakeInterfaceOwnership(HANDLE protocol, DWORD if_index, DWORD next_hop_addr)
{
    FIXME("(%p, %lu, %#lx) stub\n", protocol, if_index, next_hop_addr);
    return protocol ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI MgmReleaseInterfaceOwnership(HANDLE protocol, DWORD if_index, DWORD next_hop_addr)
{
    FIXME("(%p, %lu, %#lx) stub\n", protocol, if_index, next_hop_addr);
    return protocol ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI MgmGetProtocolOnInterface(DWORD if_index, DWORD next_hop_addr, DWORD *protocol_id,
        DWORD *component_id)
{
    FIXME("(%lu, %#lx, %p, %p) stub\n", if_index, next_hop_addr, protocol_id, component_id);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI MgmAddGroupMembershipEntry(HANDLE protocol, DWORD src_addr, DWORD src_mask,
        DWORD grp_addr, DWORD grp_mask, DWORD if_index, DWORD next_hop_ip, DWORD flags)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %lu, %#lx, %#lx) stub\n", protocol, src_addr, src_mask,
          grp_addr, grp_mask, if_index, next_hop_ip, flags);
    return protocol ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI MgmDeleteGroupMembershipEntry(HANDLE protocol, DWORD src_addr, DWORD src_mask,
        DWORD grp_addr, DWORD grp_mask, DWORD if_index, DWORD next_hop_ip, DWORD flags)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %lu, %#lx, %#lx) stub\n", protocol, src_addr, src_mask,
          grp_addr, grp_mask, if_index, next_hop_ip, flags);
    return protocol ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI MgmGetMfe(void *mfe, DWORD *buf_size, BYTE *buf)
{
    FIXME("(%p, %p, %p) stub\n", mfe, buf_size, buf);
    if (buf_size) *buf_size = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI MgmGetMfeStats(void *mfe, DWORD *buf_size, BYTE *buf, DWORD flags)
{
    FIXME("(%p, %p, %p, %#lx) stub\n", mfe, buf_size, buf, flags);
    if (buf_size) *buf_size = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI MgmGetFirstMfe(DWORD *buf_size, BYTE *buf, DWORD *num_entries)
{
    FIXME("(%p, %p, %p) stub\n", buf_size, buf, num_entries);
    if (num_entries) *num_entries = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI MgmGetFirstMfeStats(DWORD *buf_size, BYTE *buf, DWORD *num_entries, DWORD flags)
{
    FIXME("(%p, %p, %p, %#lx) stub\n", buf_size, buf, num_entries, flags);
    if (num_entries) *num_entries = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI MgmGetNextMfe(void *start_mfe, DWORD *buf_size, BYTE *buf, DWORD *num_entries)
{
    FIXME("(%p, %p, %p, %p) stub\n", start_mfe, buf_size, buf, num_entries);
    if (num_entries) *num_entries = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI MgmGetNextMfeStats(void *start_mfe, DWORD *buf_size, BYTE *buf, DWORD *num_entries,
        DWORD flags)
{
    FIXME("(%p, %p, %p, %p, %#lx) stub\n", start_mfe, buf_size, buf, num_entries, flags);
    if (num_entries) *num_entries = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI MgmGroupEnumerationStart(HANDLE protocol, DWORD enum_type, HANDLE *enum_handle)
{
    FIXME("(%p, %lu, %p) stub\n", protocol, enum_type, enum_handle);
    if (!enum_handle) return ERROR_INVALID_PARAMETER;
    *enum_handle = rtm_alloc_handle(3);
    return *enum_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI MgmGroupEnumerationGetNext(HANDLE enum_handle, DWORD *buf_size, BYTE *buf,
        DWORD *num_entries)
{
    FIXME("(%p, %p, %p, %p) stub\n", enum_handle, buf_size, buf, num_entries);
    if (num_entries) *num_entries = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI MgmGroupEnumerationEnd(HANDLE enum_handle)
{
    TRACE("(%p)\n", enum_handle);
    return rtm_free_handle(enum_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

/* IPv6 address conversion helpers */

DWORD WINAPI RtmConvertIpv6AddressAndLengthToNetAddress(PRTM_NET_ADDRESS net_addr, IN6_ADDR addr,
        ULONG length, ULONG addr_size)
{
    ULONG full_bytes, rem_bits, i;

    TRACE("(%p, %lu, %lu)\n", net_addr, length, addr_size);
    if (!net_addr || addr_size > 16 || length > 128)
        return ERROR_INVALID_PARAMETER;

    net_addr->AddressFamily = AF_INET6;
    net_addr->NumBits = (USHORT)length;
    full_bytes = length / 8;
    rem_bits = length % 8;
    for (i = 0; i < addr_size; i++)
        net_addr->AddrBits[i] = (i < full_bytes) ? addr.u.Byte[i] : 0;
    if (rem_bits && full_bytes < addr_size)
    {
        UCHAR mask = (UCHAR)(0xffu << (8 - rem_bits));
        net_addr->AddrBits[full_bytes] = addr.u.Byte[full_bytes] & mask;
    }
    return NO_ERROR;
}

DWORD WINAPI RtmConvertNetAddressToIpv6AddressAndLength(const RTM_NET_ADDRESS *net_addr,
        IN6_ADDR *addr, ULONG *length, ULONG addr_size)
{
    ULONG full_bytes, rem_bits, i;

    TRACE("(%p, %p, %p, %lu)\n", net_addr, addr, length, addr_size);
    if (!net_addr || !addr || !length || addr_size > 16)
        return ERROR_INVALID_PARAMETER;

    full_bytes = net_addr->NumBits / 8;
    rem_bits = net_addr->NumBits % 8;
    for (i = 0; i < addr_size; i++)
        addr->u.Byte[i] = (i < full_bytes) ? net_addr->AddrBits[i] : 0;
    if (rem_bits && full_bytes < addr_size)
    {
        UCHAR mask = (UCHAR)(0xffu << (8 - rem_bits));
        addr->u.Byte[full_bytes] = net_addr->AddrBits[full_bytes] & mask;
    }
    *length = net_addr->NumBits;
    return NO_ERROR;
}

/* RTMv1 legacy APIs */

HANDLE WINAPI RtmRegisterClient(DWORD protocol_family, DWORD routing_protocol, HANDLE change_event,
        DWORD flags)
{
    FIXME("(%lu, %lu, %p, %#lx) stub\n", protocol_family, routing_protocol, change_event, flags);
    return rtm_alloc_handle(4);
}

DWORD WINAPI RtmDeregisterClient(HANDLE client_handle)
{
    TRACE("(%p)\n", client_handle);
    return rtm_free_handle(client_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmAddRoute(HANDLE client_handle, void *route, DWORD timeout, DWORD *flags,
        void *cur_best, void *prev_best)
{
    FIXME("(%p, %p, %lu, %p, %p, %p) stub\n", client_handle, route, timeout, flags,
          cur_best, prev_best);
    return client_handle ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmDeleteRoute(HANDLE client_handle, void *route, DWORD flags, void *cur_best)
{
    FIXME("(%p, %p, %#lx, %p) stub\n", client_handle, route, flags, cur_best);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmDeleteRouteTable(DWORD protocol_family)
{
    FIXME("(%lu) stub\n", protocol_family);
    return NO_ERROR;
}

DWORD WINAPI RtmBlockConvertRoutesToStatic(HANDLE client_handle, DWORD enum_flags, void *criteria)
{
    FIXME("(%p, %#lx, %p) stub\n", client_handle, enum_flags, criteria);
    return NO_ERROR;
}

DWORD WINAPI RtmBlockDeleteRoutes(HANDLE client_handle, DWORD enum_flags, void *criteria)
{
    FIXME("(%p, %#lx, %p) stub\n", client_handle, enum_flags, criteria);
    return NO_ERROR;
}

DWORD WINAPI RtmBlockSetRouteEnable(HANDLE client_handle, DWORD enum_flags, void *criteria, BOOL enable)
{
    FIXME("(%p, %#lx, %p, %d) stub\n", client_handle, enum_flags, criteria, enable);
    return NO_ERROR;
}

HANDLE WINAPI RtmCreateEnumerationHandle(DWORD protocol_family, DWORD enum_flags, void *criteria)
{
    FIXME("(%lu, %#lx, %p) stub\n", protocol_family, enum_flags, criteria);
    return rtm_alloc_handle(5);
}

DWORD WINAPI RtmCloseEnumerationHandle(HANDLE enum_handle)
{
    TRACE("(%p)\n", enum_handle);
    return rtm_free_handle(enum_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmEnumerateGetNextRoute(HANDLE enum_handle, void *route)
{
    FIXME("(%p, %p) stub\n", enum_handle, route);
    return ERROR_NO_MORE_ROUTES;
}

DWORD WINAPI RtmDequeueRouteChangeMessage(HANDLE client_handle, DWORD *flags, void *cur_best,
        void *prev_best)
{
    FIXME("(%p, %p, %p, %p) stub\n", client_handle, flags, cur_best, prev_best);
    return ERROR_NO_MESSAGES;
}

DWORD WINAPI RtmGetFirstRoute(DWORD protocol_family, DWORD enum_flags, void *criteria_route)
{
    FIXME("(%lu, %#lx, %p) stub\n", protocol_family, enum_flags, criteria_route);
    return ERROR_NO_MORE_ROUTES;
}

DWORD WINAPI RtmGetNextRoute(DWORD protocol_family, DWORD enum_flags, void *criteria_route)
{
    FIXME("(%lu, %#lx, %p) stub\n", protocol_family, enum_flags, criteria_route);
    return ERROR_NO_MORE_ROUTES;
}

ULONG WINAPI RtmGetNetworkCount(DWORD protocol_family)
{
    TRACE("(%lu)\n", protocol_family);
    return 0;
}

ULONG WINAPI RtmGetRouteAge(void *route)
{
    TRACE("(%p)\n", route);
    return 0;
}

BOOL WINAPI RtmIsRoute(DWORD protocol_family, void *network, void *best_route)
{
    TRACE("(%lu, %p, %p)\n", protocol_family, network, best_route);
    return FALSE;
}

DWORD WINAPI RtmLookupIPDestination(DWORD dest_ip, void *route)
{
    FIXME("(%#lx, %p) stub\n", dest_ip, route);
    return ERROR_NOT_FOUND;
}

/* RTMv2 APIs */

void WINAPI RtmCleanupInstances(void)
{
    TRACE("()\n");
}

DWORD WINAPI RtmGetInstances(UINT *num_instances, USHORT *instance_ids)
{
    TRACE("(%p, %p)\n", num_instances, instance_ids);
    if (!num_instances) return ERROR_INVALID_PARAMETER;
    *num_instances = 0;
    return NO_ERROR;
}

DWORD WINAPI RtmGetInstanceInfo(USHORT rtm_instance_id, void *instance_info, UINT *num_afs,
        USHORT *af_ids)
{
    FIXME("(%u, %p, %p, %p) stub\n", rtm_instance_id, instance_info, num_afs, af_ids);
    if (num_afs) *num_afs = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetAddressFamilyInfo(USHORT rtm_instance_id, USHORT address_family,
        void *af_info, UINT *num_entities, void *entity_infos)
{
    FIXME("(%u, %u, %p, %p, %p) stub\n", rtm_instance_id, address_family, af_info,
          num_entities, entity_infos);
    if (num_entities) *num_entities = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmReadInstanceConfig(USHORT instance_id, void *config)
{
    FIXME("(%u, %p) stub\n", instance_id, config);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmWriteInstanceConfig(USHORT instance_id, void *config)
{
    FIXME("(%u, %p) stub\n", instance_id, config);
    return NO_ERROR;
}

DWORD WINAPI RtmReadAddressFamilyConfig(USHORT instance_id, USHORT address_family, void *config)
{
    FIXME("(%u, %u, %p) stub\n", instance_id, address_family, config);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmWriteAddressFamilyConfig(USHORT instance_id, USHORT address_family, void *config)
{
    FIXME("(%u, %u, %p) stub\n", instance_id, address_family, config);
    return NO_ERROR;
}

DWORD WINAPI RtmRegisterEntity(void *entity_info, void *export_methods, void *event_cb,
        BOOL reserve_opaque, void *regn_profile, HANDLE *rtm_reg_handle)
{
    FIXME("(%p, %p, %p, %d, %p, %p) stub\n", entity_info, export_methods, event_cb,
          reserve_opaque, regn_profile, rtm_reg_handle);
    if (!rtm_reg_handle) return ERROR_INVALID_PARAMETER;
    *rtm_reg_handle = rtm_alloc_handle(6);
    return *rtm_reg_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmDeregisterEntity(HANDLE rtm_reg_handle)
{
    TRACE("(%p)\n", rtm_reg_handle);
    return rtm_free_handle(rtm_reg_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmGetRegisteredEntities(HANDLE rtm_reg_handle, UINT *num_entities,
        HANDLE *entity_handles, void *entity_infos)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, num_entities, entity_handles, entity_infos);
    if (num_entities) *num_entities = 0;
    return NO_ERROR;
}

DWORD WINAPI RtmReleaseEntities(HANDLE rtm_reg_handle, UINT num_entities, HANDLE *entity_handles)
{
    TRACE("(%p, %u, %p)\n", rtm_reg_handle, num_entities, entity_handles);
    return NO_ERROR;
}

DWORD WINAPI RtmGetEntityInfo(HANDLE rtm_reg_handle, HANDLE entity_handle, void *entity_info)
{
    FIXME("(%p, %p, %p) stub\n", rtm_reg_handle, entity_handle, entity_info);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmReleaseEntityInfo(HANDLE rtm_reg_handle, void *entity_info)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, entity_info);
    return NO_ERROR;
}

DWORD WINAPI RtmGetEntityMethods(HANDLE rtm_reg_handle, HANDLE entity_handle, UINT *num_methods,
        void *exported_methods)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, entity_handle, num_methods, exported_methods);
    if (num_methods) *num_methods = 0;
    return NO_ERROR;
}

DWORD WINAPI RtmInvokeMethod(HANDLE rtm_reg_handle, HANDLE entity_handle, void *input,
        UINT *output_size, void *output)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", rtm_reg_handle, entity_handle, input, output_size, output);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RtmBlockMethods(HANDLE rtm_reg_handle, HANDLE target_handle, UCHAR target_type,
        DWORD blocking_flag)
{
    FIXME("(%p, %p, %u, %#lx) stub\n", rtm_reg_handle, target_handle, target_type, blocking_flag);
    return NO_ERROR;
}

DWORD WINAPI RtmAddNextHop(HANDLE rtm_reg_handle, void *nexthop_info, HANDLE *nexthop_handle,
        DWORD *change_flags)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, nexthop_info, nexthop_handle, change_flags);
    if (nexthop_handle) *nexthop_handle = rtm_alloc_handle(7);
    return NO_ERROR;
}

DWORD WINAPI RtmFindNextHop(HANDLE rtm_reg_handle, void *nexthop_info, HANDLE *nexthop_handle,
        void **nexthop_ptr)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, nexthop_info, nexthop_handle, nexthop_ptr);
    if (nexthop_handle) *nexthop_handle = NULL;
    if (nexthop_ptr) *nexthop_ptr = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmDeleteNextHop(HANDLE rtm_reg_handle, HANDLE nexthop_handle, void *nexthop_info)
{
    TRACE("(%p, %p, %p)\n", rtm_reg_handle, nexthop_handle, nexthop_info);
    if (nexthop_handle) rtm_free_handle(nexthop_handle);
    return NO_ERROR;
}

DWORD WINAPI RtmLockNextHop(HANDLE rtm_reg_handle, HANDLE nexthop_handle, BOOL exclusive,
        BOOL lock_nexthop, void **nexthop_ptr)
{
    FIXME("(%p, %p, %d, %d, %p) stub\n", rtm_reg_handle, nexthop_handle, exclusive,
          lock_nexthop, nexthop_ptr);
    if (nexthop_ptr) *nexthop_ptr = NULL;
    return NO_ERROR;
}

DWORD WINAPI RtmGetNextHopInfo(HANDLE rtm_reg_handle, HANDLE nexthop_handle, void *nexthop_info)
{
    FIXME("(%p, %p, %p) stub\n", rtm_reg_handle, nexthop_handle, nexthop_info);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetNextHopPointer(HANDLE rtm_reg_handle, HANDLE nexthop_handle, void **nexthop_ptr)
{
    FIXME("(%p, %p, %p) stub\n", rtm_reg_handle, nexthop_handle, nexthop_ptr);
    if (nexthop_ptr) *nexthop_ptr = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmReleaseNextHopInfo(HANDLE rtm_reg_handle, void *nexthop_info)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, nexthop_info);
    return NO_ERROR;
}

DWORD WINAPI RtmReleaseNextHops(HANDLE rtm_reg_handle, UINT num_nexthops, HANDLE *nexthop_handles)
{
    TRACE("(%p, %u, %p)\n", rtm_reg_handle, num_nexthops, nexthop_handles);
    return NO_ERROR;
}

DWORD WINAPI RtmAddRouteToDest(HANDLE rtm_reg_handle, HANDLE *route_handle,
        PRTM_NET_ADDRESS dest_addr, void *route_info, ULONG time_to_live, HANDLE route_list_handle,
        DWORD notify_type, HANDLE notify_handle, DWORD *change_flags)
{
    FIXME("(%p, %p, %p, %p, %lu, %p, %lu, %p, %p) stub\n", rtm_reg_handle, route_handle,
          dest_addr, route_info, time_to_live, route_list_handle, notify_type,
          notify_handle, change_flags);
    if (route_handle && !*route_handle) *route_handle = rtm_alloc_handle(8);
    return NO_ERROR;
}

DWORD WINAPI RtmDeleteRouteToDest(HANDLE rtm_reg_handle, HANDLE route_handle, DWORD *change_flags)
{
    TRACE("(%p, %p, %p)\n", rtm_reg_handle, route_handle, change_flags);
    if (route_handle) rtm_free_handle(route_handle);
    return NO_ERROR;
}

DWORD WINAPI RtmHoldDestination(HANDLE rtm_reg_handle, HANDLE dest_handle, DWORD target_views,
        ULONG hold_time)
{
    FIXME("(%p, %p, %#lx, %lu) stub\n", rtm_reg_handle, dest_handle, target_views, hold_time);
    return NO_ERROR;
}

DWORD WINAPI RtmGetRouteInfo(HANDLE rtm_reg_handle, HANDLE route_handle, void *route_info,
        PRTM_NET_ADDRESS dest_addr)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, route_handle, route_info, dest_addr);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetRoutePointer(HANDLE rtm_reg_handle, HANDLE route_handle, void **route_ptr)
{
    FIXME("(%p, %p, %p) stub\n", rtm_reg_handle, route_handle, route_ptr);
    if (route_ptr) *route_ptr = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmLockRoute(HANDLE rtm_reg_handle, HANDLE route_handle, BOOL exclusive,
        BOOL lock_route, void **route_ptr)
{
    FIXME("(%p, %p, %d, %d, %p) stub\n", rtm_reg_handle, route_handle, exclusive,
          lock_route, route_ptr);
    if (route_ptr) *route_ptr = NULL;
    return NO_ERROR;
}

DWORD WINAPI RtmUpdateAndUnlockRoute(HANDLE rtm_reg_handle, HANDLE route_handle, ULONG time_to_live,
        HANDLE route_list_handle, DWORD notify_type, HANDLE notify_handle, DWORD *change_flags)
{
    FIXME("(%p, %p, %lu, %p, %lu, %p, %p) stub\n", rtm_reg_handle, route_handle, time_to_live,
          route_list_handle, notify_type, notify_handle, change_flags);
    return NO_ERROR;
}

DWORD WINAPI RtmReleaseRouteInfo(HANDLE rtm_reg_handle, void *route_info)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, route_info);
    return NO_ERROR;
}

DWORD WINAPI RtmReleaseRoutes(HANDLE rtm_reg_handle, UINT num_routes, HANDLE *route_handles)
{
    TRACE("(%p, %u, %p)\n", rtm_reg_handle, num_routes, route_handles);
    return NO_ERROR;
}

DWORD WINAPI RtmIsBestRoute(HANDLE rtm_reg_handle, HANDLE route_handle, DWORD *best_in_views)
{
    FIXME("(%p, %p, %p) stub\n", rtm_reg_handle, route_handle, best_in_views);
    if (best_in_views) *best_in_views = 0;
    return NO_ERROR;
}

DWORD WINAPI RtmGetDestInfo(HANDLE rtm_reg_handle, HANDLE dest_handle, ULONG protocol_id,
        DWORD target_views, void *dest_info)
{
    FIXME("(%p, %p, %lu, %#lx, %p) stub\n", rtm_reg_handle, dest_handle, protocol_id,
          target_views, dest_info);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmReleaseDestInfo(HANDLE rtm_reg_handle, void *dest_info)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, dest_info);
    return NO_ERROR;
}

DWORD WINAPI RtmReleaseDests(HANDLE rtm_reg_handle, UINT num_dests, void *dest_infos)
{
    TRACE("(%p, %u, %p)\n", rtm_reg_handle, num_dests, dest_infos);
    return NO_ERROR;
}

DWORD WINAPI RtmLockDestination(HANDLE rtm_reg_handle, HANDLE dest_handle, BOOL exclusive,
        BOOL lock_dest)
{
    TRACE("(%p, %p, %d, %d)\n", rtm_reg_handle, dest_handle, exclusive, lock_dest);
    return NO_ERROR;
}

DWORD WINAPI RtmGetOpaqueInformationPointer(HANDLE rtm_reg_handle, HANDLE dest_handle,
        void **opaque_ptr)
{
    FIXME("(%p, %p, %p) stub\n", rtm_reg_handle, dest_handle, opaque_ptr);
    if (opaque_ptr) *opaque_ptr = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetExactMatchDestination(HANDLE rtm_reg_handle, PRTM_NET_ADDRESS dest_addr,
        ULONG protocol_id, DWORD target_views, void *dest_info)
{
    FIXME("(%p, %p, %lu, %#lx, %p) stub\n", rtm_reg_handle, dest_addr, protocol_id,
          target_views, dest_info);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetMostSpecificDestination(HANDLE rtm_reg_handle, PRTM_NET_ADDRESS dest_addr,
        ULONG protocol_id, DWORD target_views, void *dest_info)
{
    FIXME("(%p, %p, %lu, %#lx, %p) stub\n", rtm_reg_handle, dest_addr, protocol_id,
          target_views, dest_info);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetLessSpecificDestination(HANDLE rtm_reg_handle, HANDLE dest_handle,
        ULONG protocol_id, DWORD target_views, void *dest_info)
{
    FIXME("(%p, %p, %lu, %#lx, %p) stub\n", rtm_reg_handle, dest_handle, protocol_id,
          target_views, dest_info);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmGetExactMatchRoute(HANDLE rtm_reg_handle, PRTM_NET_ADDRESS dest_addr,
        DWORD matching_flags, void *route_info, ULONG interface_index, DWORD target_views,
        HANDLE *route_handle)
{
    FIXME("(%p, %p, %#lx, %p, %lu, %#lx, %p) stub\n", rtm_reg_handle, dest_addr, matching_flags,
          route_info, interface_index, target_views, route_handle);
    if (route_handle) *route_handle = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI RtmCreateDestEnum(HANDLE rtm_reg_handle, DWORD target_views, DWORD enum_flags,
        PRTM_NET_ADDRESS net_address, ULONG protocol_id, HANDLE *enum_handle)
{
    FIXME("(%p, %#lx, %#lx, %p, %lu, %p) stub\n", rtm_reg_handle, target_views, enum_flags,
          net_address, protocol_id, enum_handle);
    if (!enum_handle) return ERROR_INVALID_PARAMETER;
    *enum_handle = rtm_alloc_handle(9);
    return *enum_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmGetEnumDests(HANDLE rtm_reg_handle, HANDLE enum_handle, UINT *num_dests,
        void *dest_infos)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, enum_handle, num_dests, dest_infos);
    if (num_dests) *num_dests = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI RtmCreateRouteEnum(HANDLE rtm_reg_handle, HANDLE dest_handle, DWORD target_views,
        DWORD enum_flags, PRTM_NET_ADDRESS start_dest, DWORD matching_flags, void *criteria_route,
        ULONG criteria_if, HANDLE *enum_handle)
{
    FIXME("(%p, %p, %#lx, %#lx, %p, %#lx, %p, %lu, %p) stub\n", rtm_reg_handle, dest_handle,
          target_views, enum_flags, start_dest, matching_flags, criteria_route, criteria_if,
          enum_handle);
    if (!enum_handle) return ERROR_INVALID_PARAMETER;
    *enum_handle = rtm_alloc_handle(10);
    return *enum_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmGetEnumRoutes(HANDLE rtm_reg_handle, HANDLE enum_handle, UINT *num_routes,
        HANDLE *route_handles)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, enum_handle, num_routes, route_handles);
    if (num_routes) *num_routes = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI RtmCreateBestRouteEnum(HANDLE rtm_reg_handle, HANDLE dest_handle, void *reserved,
        HANDLE *enum_handle)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, dest_handle, reserved, enum_handle);
    if (!enum_handle) return ERROR_INVALID_PARAMETER;
    *enum_handle = rtm_alloc_handle(11);
    return *enum_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmGetEnumBestRoutes(HANDLE rtm_reg_handle, HANDLE enum_handle, UINT *num_routes,
        HANDLE *route_handles)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, enum_handle, num_routes, route_handles);
    if (num_routes) *num_routes = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI RtmCreateNextHopEnum(HANDLE rtm_reg_handle, DWORD enum_flags,
        PRTM_NET_ADDRESS net_address, HANDLE *enum_handle)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", rtm_reg_handle, enum_flags, net_address, enum_handle);
    if (!enum_handle) return ERROR_INVALID_PARAMETER;
    *enum_handle = rtm_alloc_handle(12);
    return *enum_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmGetEnumNextHops(HANDLE rtm_reg_handle, HANDLE enum_handle, UINT *num_nexthops,
        HANDLE *nexthop_handles)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, enum_handle, num_nexthops, nexthop_handles);
    if (num_nexthops) *num_nexthops = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI RtmDeleteEnumHandle(HANDLE rtm_reg_handle, HANDLE enum_handle)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, enum_handle);
    return rtm_free_handle(enum_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmCreateRouteList(HANDLE rtm_reg_handle, HANDLE *route_list_handle)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, route_list_handle);
    if (!route_list_handle) return ERROR_INVALID_PARAMETER;
    *route_list_handle = rtm_alloc_handle(13);
    return *route_list_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmDeleteRouteList(HANDLE rtm_reg_handle, HANDLE route_list_handle)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, route_list_handle);
    return rtm_free_handle(route_list_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmInsertInRouteList(HANDLE rtm_reg_handle, HANDLE route_list_handle,
        UINT num_routes, HANDLE *route_handles)
{
    FIXME("(%p, %p, %u, %p) stub\n", rtm_reg_handle, route_list_handle, num_routes, route_handles);
    return NO_ERROR;
}

DWORD WINAPI RtmCreateRouteListEnum(HANDLE rtm_reg_handle, HANDLE route_list_handle,
        HANDLE *enum_handle)
{
    TRACE("(%p, %p, %p)\n", rtm_reg_handle, route_list_handle, enum_handle);
    if (!enum_handle) return ERROR_INVALID_PARAMETER;
    *enum_handle = rtm_alloc_handle(14);
    return *enum_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmGetListEnumRoutes(HANDLE rtm_reg_handle, HANDLE enum_handle, UINT *num_routes,
        HANDLE *route_handles)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, enum_handle, num_routes, route_handles);
    if (num_routes) *num_routes = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI RtmRegisterForChangeNotification(HANDLE rtm_reg_handle, DWORD target_views,
        DWORD notify_type, void *notify_ctx, HANDLE *notify_handle)
{
    FIXME("(%p, %#lx, %#lx, %p, %p) stub\n", rtm_reg_handle, target_views, notify_type,
          notify_ctx, notify_handle);
    if (!notify_handle) return ERROR_INVALID_PARAMETER;
    *notify_handle = rtm_alloc_handle(15);
    return *notify_handle ? NO_ERROR : ERROR_NOT_ENOUGH_MEMORY;
}

DWORD WINAPI RtmDeregisterFromChangeNotification(HANDLE rtm_reg_handle, HANDLE notify_handle)
{
    TRACE("(%p, %p)\n", rtm_reg_handle, notify_handle);
    return rtm_free_handle(notify_handle) ? NO_ERROR : ERROR_INVALID_HANDLE;
}

DWORD WINAPI RtmGetChangedDests(HANDLE rtm_reg_handle, HANDLE notify_handle, UINT *num_dests,
        void *dest_infos)
{
    FIXME("(%p, %p, %p, %p) stub\n", rtm_reg_handle, notify_handle, num_dests, dest_infos);
    if (num_dests) *num_dests = 0;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI RtmReleaseChangedDests(HANDLE rtm_reg_handle, HANDLE notify_handle, UINT num_dests,
        void *dest_infos)
{
    TRACE("(%p, %p, %u, %p)\n", rtm_reg_handle, notify_handle, num_dests, dest_infos);
    return NO_ERROR;
}

DWORD WINAPI RtmIgnoreChangedDests(HANDLE rtm_reg_handle, HANDLE notify_handle, UINT num_dests,
        HANDLE *dest_handles)
{
    TRACE("(%p, %p, %u, %p)\n", rtm_reg_handle, notify_handle, num_dests, dest_handles);
    return NO_ERROR;
}

DWORD WINAPI RtmGetChangeStatus(HANDLE rtm_reg_handle, HANDLE notify_handle, HANDLE dest_handle,
        BOOL *table_changed)
{
    TRACE("(%p, %p, %p, %p)\n", rtm_reg_handle, notify_handle, dest_handle, table_changed);
    if (table_changed) *table_changed = FALSE;
    return NO_ERROR;
}

DWORD WINAPI RtmMarkDestForChangeNotification(HANDLE rtm_reg_handle, HANDLE notify_handle,
        HANDLE dest_handle, BOOL mark_dest)
{
    TRACE("(%p, %p, %p, %d)\n", rtm_reg_handle, notify_handle, dest_handle, mark_dest);
    return NO_ERROR;
}

DWORD WINAPI RtmIsMarkedForChangeNotification(HANDLE rtm_reg_handle, HANDLE notify_handle,
        HANDLE dest_handle, BOOL *dest_marked)
{
    TRACE("(%p, %p, %p, %p)\n", rtm_reg_handle, notify_handle, dest_handle, dest_marked);
    if (dest_marked) *dest_marked = FALSE;
    return NO_ERROR;
}

DWORD WINAPI RtmReferenceHandles(HANDLE rtm_reg_handle, UINT num_handles, HANDLE *handles)
{
    TRACE("(%p, %u, %p)\n", rtm_reg_handle, num_handles, handles);
    return NO_ERROR;
}

DWORD WINAPI RtmDereferenceHandles(HANDLE rtm_reg_handle, UINT num_handles, HANDLE *handles)
{
    TRACE("(%p, %u, %p)\n", rtm_reg_handle, num_handles, handles);
    return NO_ERROR;
}
