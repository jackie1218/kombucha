/*
 * Extended IP Helper APIs: Internal* wrappers, Packet Filter (Pf*), Compartments,
 * Persistent Port Reservations, Interface Timestamping, Remote Interface Conversion,
 * Virtual Interfaces, Per-TCP Stats, and legacy ICMP/Adapter helpers.
 *
 * Clean-room implementation for iphlpapi.dll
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winsock2.h"
#include "ws2tcpip.h"
#include "iphlpapi.h"
#include "icmpapi.h"
#include "netioapi.h"
#include "fltdefs.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(iphlpapi);

typedef struct _IP_ADAPTER_ORDER_MAP_RAW
{
    ULONG NumAdapters;
    ULONG AdapterOrder[1];
} IP_ADAPTER_ORDER_MAP_RAW, *PIP_ADAPTER_ORDER_MAP_RAW;

extern ULONG WINAPI GetTcpTable2( MIB_TCPTABLE2 *table, ULONG *size, BOOL sort );
extern ULONG WINAPI GetTcp6Table2( MIB_TCP6TABLE2 *table, ULONG *size, BOOL sort );

/* ==================== Persistent TCP/UDP Port Reservations ==================== */

struct port_reservation
{
    struct list entry;
    BOOL is_udp;
    USHORT start_port;
    USHORT num_ports;
    ULONG64 token;
};

static CRITICAL_SECTION port_res_cs;
static CRITICAL_SECTION_DEBUG port_res_cs_debug =
{
    0, 0, &port_res_cs,
    { &port_res_cs_debug.ProcessLocksList, &port_res_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": port_res_cs") }
};
static CRITICAL_SECTION port_res_cs = { &port_res_cs_debug, -1, 0, 0, 0, 0 };
static struct list port_res_list = LIST_INIT( port_res_list );
static ULONG64 next_port_token = 1;

static ULONG port_res_create( BOOL is_udp, USHORT start_port, USHORT num_ports, ULONG64 *token_out )
{
    struct port_reservation *r;

    if (!token_out || num_ports == 0)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection( &port_res_cs );
    LIST_FOR_EACH_ENTRY( r, &port_res_list, struct port_reservation, entry )
    {
        if (r->is_udp == is_udp && r->start_port == start_port && r->num_ports == num_ports)
        {
            LeaveCriticalSection( &port_res_cs );
            return ERROR_OBJECT_ALREADY_EXISTS;
        }
    }

    r = HeapAlloc( GetProcessHeap(), 0, sizeof(*r) );
    if (!r)
    {
        LeaveCriticalSection( &port_res_cs );
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    r->is_udp = is_udp;
    r->start_port = start_port;
    r->num_ports = num_ports;
    r->token = next_port_token++;
    list_add_tail( &port_res_list, &r->entry );
    *token_out = r->token;
    LeaveCriticalSection( &port_res_cs );
    return ERROR_SUCCESS;
}

static ULONG port_res_delete( BOOL is_udp, USHORT start_port, USHORT num_ports )
{
    struct port_reservation *r, *next;

    EnterCriticalSection( &port_res_cs );
    LIST_FOR_EACH_ENTRY_SAFE( r, next, &port_res_list, struct port_reservation, entry )
    {
        if (r->is_udp == is_udp && r->start_port == start_port && r->num_ports == num_ports)
        {
            list_remove( &r->entry );
            HeapFree( GetProcessHeap(), 0, r );
            LeaveCriticalSection( &port_res_cs );
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection( &port_res_cs );
    return ERROR_NOT_FOUND;
}

static ULONG port_res_lookup( BOOL is_udp, USHORT start_port, USHORT num_ports, ULONG64 *token_out )
{
    struct port_reservation *r;

    if (!token_out)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection( &port_res_cs );
    LIST_FOR_EACH_ENTRY( r, &port_res_list, struct port_reservation, entry )
    {
        if (r->is_udp == is_udp && r->start_port == start_port && r->num_ports == num_ports)
        {
            *token_out = r->token;
            LeaveCriticalSection( &port_res_cs );
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection( &port_res_cs );
    return ERROR_NOT_FOUND;
}

ULONG WINAPI CreatePersistentTcpPortReservation( USHORT start_port, USHORT num_ports, ULONG64 *token )
{
    TRACE( "(%u, %u, %p)\n", ntohs( start_port ), num_ports, token );
    return port_res_create( FALSE, start_port, num_ports, token );
}

ULONG WINAPI CreatePersistentUdpPortReservation( USHORT start_port, USHORT num_ports, ULONG64 *token )
{
    TRACE( "(%u, %u, %p)\n", ntohs( start_port ), num_ports, token );
    return port_res_create( TRUE, start_port, num_ports, token );
}

ULONG WINAPI DeletePersistentTcpPortReservation( USHORT start_port, USHORT num_ports )
{
    TRACE( "(%u, %u)\n", ntohs( start_port ), num_ports );
    return port_res_delete( FALSE, start_port, num_ports );
}

ULONG WINAPI DeletePersistentUdpPortReservation( USHORT start_port, USHORT num_ports )
{
    TRACE( "(%u, %u)\n", ntohs( start_port ), num_ports );
    return port_res_delete( TRUE, start_port, num_ports );
}

ULONG WINAPI LookupPersistentTcpPortReservation( USHORT start_port, USHORT num_ports, ULONG64 *token )
{
    TRACE( "(%u, %u, %p)\n", ntohs( start_port ), num_ports, token );
    return port_res_lookup( FALSE, start_port, num_ports, token );
}

ULONG WINAPI LookupPersistentUdpPortReservation( USHORT start_port, USHORT num_ports, ULONG64 *token )
{
    TRACE( "(%u, %u, %p)\n", ntohs( start_port ), num_ports, token );
    return port_res_lookup( TRUE, start_port, num_ports, token );
}

/* ==================== Adapter Order, Legacy Stack & Media Sense ==================== */

PIP_ADAPTER_ORDER_MAP_RAW WINAPI GetAdapterOrderMap( void )
{
    PIP_ADAPTER_ORDER_MAP_RAW map;
    ULONG size = 0;

    TRACE( "()\n" );

    if (GetInterfaceInfo( NULL, &size ) == ERROR_INSUFFICIENT_BUFFER && size >= sizeof(IP_INTERFACE_INFO))
    {
        IP_INTERFACE_INFO *info = HeapAlloc( GetProcessHeap(), 0, size );
        if (info)
        {
            if (GetInterfaceInfo( info, &size ) == NO_ERROR)
            {
                ULONG count = info->NumAdapters;
                ULONG i;
                map = LocalAlloc( LPTR, sizeof(ULONG) + max( 1UL, count ) * sizeof(ULONG) );
                if (map)
                {
                    map->NumAdapters = count;
                    for (i = 0; i < count; i++)
                        map->AdapterOrder[i] = info->Adapter[i].Index;
                }
                HeapFree( GetProcessHeap(), 0, info );
                return map;
            }
            HeapFree( GetProcessHeap(), 0, info );
        }
    }

    map = LocalAlloc( LPTR, sizeof(IP_ADAPTER_ORDER_MAP_RAW) );
    return map;
}

DWORD WINAPI AllocateAndGetInterfaceInfoFromStack( void **table_out, DWORD *count_out, BOOL order,
                                                   HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %d, %p, %#lx)\n", table_out, count_out, order, heap, flags );
    if (!table_out || !count_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    *count_out = 0;
    return NO_ERROR;
}

DWORD WINAPI NhpAllocateAndGetInterfaceInfoFromStack( void **table_out, DWORD *count_out, BOOL order,
                                                      HANDLE heap, DWORD flags )
{
    return AllocateAndGetInterfaceInfoFromStack( table_out, count_out, order, heap, flags );
}

DWORD WINAPI SetAdapterIpAddress( char *adapter_name, DWORD dhcp_enabled, DWORD ip_addr,
                                  DWORD subnet_mask, DWORD gateway )
{
    TRACE( "(%s, %lu, %#lx, %#lx, %#lx)\n", debugstr_a(adapter_name), dhcp_enabled, ip_addr, subnet_mask, gateway );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DisableMediaSense( HANDLE *handle_out, OVERLAPPED *ovl )
{
    TRACE( "(%p, %p)\n", handle_out, ovl );
    if (!handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *handle_out ? NO_ERROR : GetLastError();
}

DWORD WINAPI RestoreMediaSense( OVERLAPPED *ovl, DWORD *count_out )
{
    TRACE( "(%p, %p)\n", ovl, count_out );
    if (count_out) *count_out = 0;
    return NO_ERROR;
}

DWORD WINAPI ResolveNeighbor( SOCKADDR *network_addr, void *phys_addr, ULONG *phys_addr_len )
{
    TRACE( "(%p, %p, %p)\n", network_addr, phys_addr, phys_addr_len );
    if (!network_addr || !phys_addr || !phys_addr_len) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetNetworkInformation( const GUID *network_guid, NET_IF_COMPARTMENT_ID *compartment_id,
                                    ULONG *site_id, WCHAR *network_name, ULONG length )
{
    TRACE( "(%s, %p, %p, %p, %lu)\n", debugstr_guid(network_guid), compartment_id, site_id, network_name, length );
    if (!network_guid) return ERROR_INVALID_PARAMETER;
    if (compartment_id) *compartment_id = 1;
    if (site_id) *site_id = 0;
    if (network_name && length) network_name[0] = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI SetNetworkInformation( const GUID *network_guid, NET_IF_COMPARTMENT_ID compartment_id,
                                    const WCHAR *network_name )
{
    TRACE( "(%s, %u, %s)\n", debugstr_guid(network_guid), compartment_id, debugstr_w(network_name) );
    if (!network_guid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

/* ==================== Remote Interface Conversion & String->MAC ==================== */

DWORD WINAPI ConvertRemoteInterfaceAliasToLuid( HANDLE rpc_handle, const WCHAR *alias, NET_LUID *luid )
{
    TRACE( "(%p, %s, %p)\n", rpc_handle, debugstr_w(alias), luid );
    return ConvertInterfaceAliasToLuid( alias, luid );
}

DWORD WINAPI ConvertRemoteInterfaceGuidToLuid( HANDLE rpc_handle, const GUID *guid, NET_LUID *luid )
{
    TRACE( "(%p, %s, %p)\n", rpc_handle, debugstr_guid(guid), luid );
    return ConvertInterfaceGuidToLuid( guid, luid );
}

DWORD WINAPI ConvertRemoteInterfaceIndexToLuid( HANDLE rpc_handle, NET_IFINDEX idx, NET_LUID *luid )
{
    TRACE( "(%p, %lu, %p)\n", rpc_handle, idx, luid );
    return ConvertInterfaceIndexToLuid( idx, luid );
}

DWORD WINAPI ConvertRemoteInterfaceLuidToAlias( HANDLE rpc_handle, const NET_LUID *luid,
                                                WCHAR *alias, SIZE_T len )
{
    TRACE( "(%p, %p, %p, %Iu)\n", rpc_handle, luid, alias, len );
    return ConvertInterfaceLuidToAlias( luid, alias, len );
}

DWORD WINAPI ConvertRemoteInterfaceLuidToGuid( HANDLE rpc_handle, const NET_LUID *luid, GUID *guid )
{
    TRACE( "(%p, %p, %p)\n", rpc_handle, luid, guid );
    return ConvertInterfaceLuidToGuid( luid, guid );
}

DWORD WINAPI ConvertRemoteInterfaceLuidToIndex( HANDLE rpc_handle, const NET_LUID *luid, NET_IFINDEX *idx )
{
    TRACE( "(%p, %p, %p)\n", rpc_handle, luid, idx );
    return ConvertInterfaceLuidToIndex( luid, idx );
}

static int hex_nibble( WCHAR c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

DWORD WINAPI ConvertStringToInterfacePhysicalAddress( const WCHAR *str, BYTE *addr )
{
    int i;
    TRACE( "(%s, %p)\n", debugstr_w(str), addr );
    if (!str || !addr) return ERROR_INVALID_PARAMETER;
    for (i = 0; i < 6; i++)
    {
        int hi = hex_nibble( *str++ );
        int lo;
        if (hi < 0) return ERROR_INVALID_PARAMETER;
        lo = hex_nibble( *str++ );
        if (lo < 0) return ERROR_INVALID_PARAMETER;
        addr[i] = (BYTE)((hi << 4) | lo);
        if (i < 5)
        {
            if (*str != '-' && *str != ':') return ERROR_INVALID_PARAMETER;
            str++;
        }
    }
    return *str == 0 ? NO_ERROR : ERROR_INVALID_PARAMETER;
}

/* ==================== Compartments & Virtual Interfaces ==================== */

void WINAPI InitializeCompartmentEntry( void *row )
{
    TRACE( "(%p)\n", row );
    if (row) memset( row, 0, 32 );
}

DWORD WINAPI CreateCompartment( const void *row )
{
    TRACE( "(%p)\n", row );
    if (!row) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DeleteCompartment( const void *row )
{
    TRACE( "(%p)\n", row );
    if (!row) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI OpenCompartment( NET_IF_COMPARTMENT_ID id, HANDLE *handle_out )
{
    TRACE( "(%u, %p)\n", id, handle_out );
    if (!handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *handle_out ? NO_ERROR : GetLastError();
}

BOOL WINAPI CloseCompartment( HANDLE handle )
{
    TRACE( "(%p)\n", handle );
    return CloseHandle( handle );
}

DWORD WINAPI NotifyCompartmentChange( void *callback, void *context, BOOL initial, HANDLE *handle_out )
{
    TRACE( "(%p, %p, %d, %p)\n", callback, context, initial, handle_out );
    if (!callback || !handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *handle_out ? NO_ERROR : GetLastError();
}

void WINAPI InitializeFlVirtualInterfaceEntry( void *row )
{
    TRACE( "(%p)\n", row );
    if (row) memset( row, 0, 64 );
}

DWORD WINAPI CreateFlVirtualInterface( void *row )
{
    TRACE( "(%p)\n", row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DeleteFlVirtualInterface( void *row )
{
    TRACE( "(%p)\n", row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetFlVirtualInterface( void *row )
{
    TRACE( "(%p)\n", row );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI GetFlVirtualInterfaceTable( ADDRESS_FAMILY family, void **table_out )
{
    TRACE( "(%u, %p)\n", family, table_out );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SetFlVirtualInterface( void *row )
{
    TRACE( "(%p)\n", row );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI CloseGetIPPhysicalInterfaceForDestination( void *ctx )
{
    TRACE( "(%p)\n", ctx );
}

/* ==================== Interface Timestamping APIs ==================== */

DWORD WINAPI CaptureInterfaceHardwareCrossTimestamp( const NET_LUID *luid, void *cross_ts )
{
    TRACE( "(%p, %p)\n", luid, cross_ts );
    if (!luid || !cross_ts) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetInterfaceActiveTimestampCapabilities( const NET_LUID *luid, void *caps )
{
    TRACE( "(%p, %p)\n", luid, caps );
    if (!luid || !caps) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetInterfaceCurrentTimestampCapabilities( const NET_LUID *luid, void *caps )
{
    TRACE( "(%p, %p)\n", luid, caps );
    if (!luid || !caps) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetInterfaceHardwareTimestampCapabilities( const NET_LUID *luid, void *caps )
{
    TRACE( "(%p, %p)\n", luid, caps );
    if (!luid || !caps) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI GetInterfaceSupportedTimestampCapabilities( const NET_LUID *luid, void *caps )
{
    TRACE( "(%p, %p)\n", luid, caps );
    if (!luid || !caps) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI RegisterInterfaceTimestampConfigChange( void *callback, void *context, HANDLE *handle_out )
{
    TRACE( "(%p, %p, %p)\n", callback, context, handle_out );
    if (!callback || !handle_out) return ERROR_INVALID_PARAMETER;
    *handle_out = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *handle_out ? NO_ERROR : GetLastError();
}

DWORD WINAPI NotifyIfTimestampConfigChange( void *context, void *callback, HANDLE *handle_out )
{
    return RegisterInterfaceTimestampConfigChange( callback, context, handle_out );
}

void WINAPI UnregisterInterfaceTimestampConfigChange( HANDLE handle )
{
    TRACE( "(%p)\n", handle );
    if (handle) CloseHandle( handle );
}

void WINAPI CancelIfTimestampConfigChange( HANDLE handle )
{
    UnregisterInterfaceTimestampConfigChange( handle );
}

/* ==================== Per-TCP Connection Stats ==================== */

ULONG WINAPI GetPerTcpConnectionStats( MIB_TCPROW *row, DWORD stats_type, void *rw, ULONG rw_size,
                                       void *ros, ULONG ros_size, void *rod, ULONG rod_size )
{
    TRACE( "(%p, %lu, %p, %lu, %p, %lu, %p, %lu)\n", row, stats_type, rw, rw_size, ros, ros_size, rod, rod_size );
    if (!row) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI GetPerTcp6ConnectionStats( MIB_TCP6ROW *row, DWORD stats_type, void *rw, ULONG rw_size,
                                        void *ros, ULONG ros_size, void *rod, ULONG rod_size )
{
    TRACE( "(%p, %lu, %p, %lu, %p, %lu, %p, %lu)\n", row, stats_type, rw, rw_size, ros, ros_size, rod, rod_size );
    if (!row) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI SetPerTcpConnectionStats( MIB_TCPROW *row, DWORD stats_type, void *rw, ULONG rw_size, ULONG offset )
{
    TRACE( "(%p, %lu, %p, %lu, %lu)\n", row, stats_type, rw, rw_size, offset );
    if (!row) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

ULONG WINAPI SetPerTcp6ConnectionStats( MIB_TCP6ROW *row, DWORD stats_type, void *rw, ULONG rw_size, ULONG offset )
{
    TRACE( "(%p, %lu, %p, %lu, %lu)\n", row, stats_type, rw, rw_size, offset );
    if (!row) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

/* ==================== Internal* Table/Entry Wrappers ==================== */

DWORD WINAPI InternalCreateIpForwardEntry( MIB_IPFORWARDROW *route )
{
    return CreateIpForwardEntry( route );
}

DWORD WINAPI InternalCreateIpNetEntry( MIB_IPNETROW *arp )
{
    return CreateIpNetEntry( arp );
}

DWORD WINAPI InternalDeleteIpForwardEntry( MIB_IPFORWARDROW *route )
{
    return DeleteIpForwardEntry( route );
}

DWORD WINAPI InternalDeleteIpNetEntry( MIB_IPNETROW *arp )
{
    return DeleteIpNetEntry( arp );
}

DWORD WINAPI InternalSetIfEntry( MIB_IFROW *ifrow )
{
    return SetIfEntry( ifrow );
}

DWORD WINAPI InternalSetIpForwardEntry( MIB_IPFORWARDROW *route )
{
    return SetIpForwardEntry( route );
}

DWORD WINAPI InternalSetIpNetEntry( MIB_IPNETROW *arp )
{
    return SetIpNetEntry( arp );
}

DWORD WINAPI InternalSetIpStats( MIB_IPSTATS *stats )
{
    return SetIpStatistics( stats );
}

DWORD WINAPI InternalSetTcpEntry( MIB_TCPROW *row )
{
    return SetTcpEntry( row );
}

DWORD WINAPI InternalGetIfTable( MIB_IFTABLE **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    MIB_IFTABLE *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetIfTable( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_IFTABLE) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetIfTable( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetIpAddrTable( MIB_IPADDRTABLE **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    MIB_IPADDRTABLE *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetIpAddrTable( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_IPADDRTABLE) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetIpAddrTable( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetIpForwardTable( MIB_IPFORWARDTABLE **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    MIB_IPFORWARDTABLE *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetIpForwardTable( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_IPFORWARDTABLE) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetIpForwardTable( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetIpNetTable( MIB_IPNETTABLE **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    MIB_IPNETTABLE *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetIpNetTable( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_IPNETTABLE) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetIpNetTable( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetTcpTable( MIB_TCPTABLE **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    MIB_TCPTABLE *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetTcpTable( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_TCPTABLE) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetTcpTable( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetUdpTable( MIB_UDPTABLE **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    MIB_UDPTABLE *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetUdpTable( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_UDPTABLE) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetUdpTable( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalCleanupPersistentStore( ADDRESS_FAMILY family, HANDLE module )
{
    TRACE( "(%u, %p)\n", family, module );
    return NO_ERROR;
}

DWORD WINAPI InternalCreateAnycastIpAddressEntry( HANDLE module, void *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalCreateIpForwardEntry2( HANDLE module, MIB_IPFORWARD_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return CreateIpForwardEntry2( row );
}

DWORD WINAPI InternalCreateIpNetEntry2( HANDLE module, MIB_IPNET_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalCreateOrRefIpForwardEntry2( HANDLE module, MIB_IPFORWARD_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return CreateIpForwardEntry2( row );
}

DWORD WINAPI InternalCreateUnicastIpAddressEntry( HANDLE module, MIB_UNICASTIPADDRESS_ROW *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return CreateUnicastIpAddressEntry( row );
}

DWORD WINAPI InternalDeleteAnycastIpAddressEntry( HANDLE module, void *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalDeleteIpForwardEntry2( HANDLE module, MIB_IPFORWARD_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return DeleteIpForwardEntry2( row );
}

DWORD WINAPI InternalDeleteIpNetEntry2( HANDLE module, MIB_IPNET_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalDeleteUnicastIpAddressEntry( HANDLE module, MIB_UNICASTIPADDRESS_ROW *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return DeleteUnicastIpAddressEntry( row );
}

DWORD WINAPI InternalFindInterfaceByAddress( SOCKADDR_INET *addr, NET_LUID *luid )
{
    TRACE( "(%p, %p)\n", addr, luid );
    if (!addr || !luid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetAnycastIpAddressEntry( HANDLE module, void *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetAnycastIpAddressTable( HANDLE module, ADDRESS_FAMILY family, void **table )
{
    TRACE( "(%p, %u, %p)\n", module, family, table );
    return GetAnycastIpAddressTable( family, (MIB_ANYCASTIPADDRESS_TABLE **)table );
}

DWORD WINAPI InternalGetBoundTcp6EndpointTable( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetBoundTcpEndpointTable( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetForwardIpTable2( HANDLE module, ADDRESS_FAMILY family, MIB_IPFORWARD_TABLE2 **table )
{
    TRACE( "(%p, %u, %p)\n", module, family, table );
    return GetIpForwardTable2( family, table );
}

DWORD WINAPI InternalGetIPPhysicalInterfaceForDestination( SOCKADDR_INET *dest, DWORD flags, void *p3,
                                                           void *p4, void *p5, void *p6, void *p7 )
{
    TRACE( "(%p, %#lx)\n", dest, flags );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetIfEntry2( HANDLE module, MIB_IF_ROW2 *row )
{
    return GetIfEntry2( row );
}

DWORD WINAPI InternalGetIfTable2( HANDLE module, MIB_IF_TABLE2 **table )
{
    return GetIfTable2( table );
}

DWORD WINAPI InternalGetIpForwardEntry2( HANDLE module, MIB_IPFORWARD_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetIpInterfaceEntry( HANDLE module, MIB_IPINTERFACE_ROW *row )
{
    return GetIpInterfaceEntry( row );
}

DWORD WINAPI InternalGetIpInterfaceTable( HANDLE module, ADDRESS_FAMILY family, MIB_IPINTERFACE_TABLE **table )
{
    return GetIpInterfaceTable( family, table );
}

DWORD WINAPI InternalGetIpNetEntry2( HANDLE module, MIB_IPNET_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetIpNetTable2( HANDLE module, ADDRESS_FAMILY family, MIB_IPNET_TABLE2 **table )
{
    return GetIpNetTable2( family, table );
}

DWORD WINAPI InternalGetMulticastIpAddressEntry( HANDLE module, void *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetMulticastIpAddressTable( HANDLE module, ADDRESS_FAMILY family, void **table )
{
    TRACE( "(%p, %u, %p)\n", module, family, table );
    if (!table) return ERROR_INVALID_PARAMETER;
    *table = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetRtcSlotInformation( void *p1, void *p2, void *p3 )
{
    TRACE( "(%p, %p, %p)\n", p1, p2, p3 );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetTcp6Table2( void **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    void *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetTcp6Table2( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_TCP6TABLE2) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetTcp6Table2( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetTcp6TableWithOwnerModule( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetTcp6TableWithOwnerPid( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetTcpDynamicPortRange( USHORT *start_port, USHORT *num_ports )
{
    TRACE( "(%p, %p)\n", start_port, num_ports );
    if (!start_port || !num_ports) return ERROR_INVALID_PARAMETER;
    *start_port = 49152;
    *num_ports = 16384;
    return NO_ERROR;
}

DWORD WINAPI InternalGetTcpTable2( void **table_out, HANDLE heap, DWORD flags )
{
    ULONG size = 0;
    DWORD err;
    void *tbl;

    if (!table_out || !heap) return ERROR_INVALID_PARAMETER;
    err = GetTcpTable2( NULL, &size, FALSE );
    if (err != ERROR_INSUFFICIENT_BUFFER && err != NO_ERROR) return err;
    tbl = HeapAlloc( heap, flags, max( size, (ULONG)sizeof(MIB_TCPTABLE2) ) );
    if (!tbl) return ERROR_NOT_ENOUGH_MEMORY;
    err = GetTcpTable2( tbl, &size, FALSE );
    if (err != NO_ERROR) { HeapFree( heap, 0, tbl ); return err; }
    *table_out = tbl;
    return NO_ERROR;
}

DWORD WINAPI InternalGetTcpTableEx( void **table_out, HANDLE heap, DWORD flags )
{
    return InternalGetTcpTable2( table_out, heap, flags );
}

DWORD WINAPI InternalGetTcpTableWithOwnerModule( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetTcpTableWithOwnerPid( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetTunnelPhysicalAdapter( const NET_LUID *luid, void *out )
{
    TRACE( "(%p, %p)\n", luid, out );
    return ERROR_NOT_FOUND;
}

DWORD WINAPI InternalGetUdp6Table2( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetUdp6TableWithOwnerModule( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetUdp6TableWithOwnerPid( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetUdpDynamicPortRange( USHORT *start_port, USHORT *num_ports )
{
    TRACE( "(%p, %p)\n", start_port, num_ports );
    if (!start_port || !num_ports) return ERROR_INVALID_PARAMETER;
    *start_port = 49152;
    *num_ports = 16384;
    return NO_ERROR;
}

DWORD WINAPI InternalGetUdpTable2( void **table_out, HANDLE heap, DWORD flags )
{
    return InternalGetUdpTable( (MIB_UDPTABLE **)table_out, heap, flags );
}

DWORD WINAPI InternalGetUdpTableEx( void **table_out, HANDLE heap, DWORD flags )
{
    return InternalGetUdpTable( (MIB_UDPTABLE **)table_out, heap, flags );
}

DWORD WINAPI InternalGetUdpTableWithOwnerModule( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetUdpTableWithOwnerPid( void **table_out, HANDLE heap, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", table_out, heap, flags );
    if (!table_out) return ERROR_INVALID_PARAMETER;
    *table_out = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalGetUnicastIpAddressEntry( HANDLE module, MIB_UNICASTIPADDRESS_ROW *row )
{
    return GetUnicastIpAddressEntry( row );
}

DWORD WINAPI InternalGetUnicastIpAddressTable( HANDLE module, ADDRESS_FAMILY family, MIB_UNICASTIPADDRESS_TABLE **table )
{
    return GetUnicastIpAddressTable( family, table );
}

HANDLE WINAPI InternalIcmpCreateFileEx( DWORD flags )
{
    TRACE( "(%#lx)\n", flags );
    return IcmpCreateFile();
}

DWORD WINAPI InternalSetIpForwardEntry2( HANDLE module, MIB_IPFORWARD_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalSetIpInterfaceEntry( HANDLE module, MIB_IPINTERFACE_ROW *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalSetIpNetEntry2( HANDLE module, MIB_IPNET_ROW2 *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI InternalSetTcpDynamicPortRange( USHORT start_port, USHORT num_ports )
{
    TRACE( "(%u, %u)\n", start_port, num_ports );
    return NO_ERROR;
}

DWORD WINAPI InternalSetTeredoPort( USHORT port )
{
    TRACE( "(%u)\n", port );
    return NO_ERROR;
}

DWORD WINAPI InternalSetUdpDynamicPortRange( USHORT start_port, USHORT num_ports )
{
    TRACE( "(%u, %u)\n", start_port, num_ports );
    return NO_ERROR;
}

DWORD WINAPI InternalSetUnicastIpAddressEntry( HANDLE module, MIB_UNICASTIPADDRESS_ROW *row )
{
    TRACE( "(%p, %p)\n", module, row );
    return ERROR_NOT_SUPPORTED;
}

/* ==================== Packet Filter (Pf*) APIs ==================== */

DWORD WINAPI PfAddFiltersToInterface( INTERFACE_HANDLE iface, DWORD in_filters, PPF_FILTER_DESCRIPTOR in_filter_list,
                                      DWORD out_filters, PPF_FILTER_DESCRIPTOR out_filter_list, PFILTER_HANDLE filter_handles )
{
    TRACE( "(%p, %lu, %p, %lu, %p, %p)\n", iface, in_filters, in_filter_list, out_filters, out_filter_list, filter_handles );
    return NO_ERROR;
}

DWORD WINAPI PfAddGlobalFilterToInterface( INTERFACE_HANDLE iface, GLOBAL_FILTER global_filter )
{
    TRACE( "(%p, %u)\n", iface, global_filter );
    return NO_ERROR;
}

DWORD WINAPI PfBindInterfaceToIndex( INTERFACE_HANDLE iface, DWORD index, PFADDRESSTYPE addr_type, BYTE *link_addr )
{
    TRACE( "(%p, %lu, %u, %p)\n", iface, index, addr_type, link_addr );
    return NO_ERROR;
}

DWORD WINAPI PfDeleteLog( void )
{
    TRACE( "()\n" );
    return NO_ERROR;
}

DWORD WINAPI PfGetInterfaceStatistics( INTERFACE_HANDLE iface, PPF_INTERFACE_STATS stats, DWORD *buf_size, BOOL reset )
{
    TRACE( "(%p, %p, %p, %d)\n", iface, stats, buf_size, reset );
    if (!buf_size) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI PfMakeLog( HANDLE event )
{
    TRACE( "(%p)\n", event );
    return NO_ERROR;
}

DWORD WINAPI PfRebindFilters( INTERFACE_HANDLE iface, PPF_LATEBIND_INFO late_bind_info )
{
    TRACE( "(%p, %p)\n", iface, late_bind_info );
    return NO_ERROR;
}

DWORD WINAPI PfRemoveFilterHandles( INTERFACE_HANDLE iface, DWORD count, PFILTER_HANDLE handles )
{
    TRACE( "(%p, %lu, %p)\n", iface, count, handles );
    return NO_ERROR;
}

DWORD WINAPI PfRemoveFiltersFromInterface( INTERFACE_HANDLE iface, DWORD in_filters, PPF_FILTER_DESCRIPTOR in_list,
                                           DWORD out_filters, PPF_FILTER_DESCRIPTOR out_list )
{
    TRACE( "(%p, %lu, %p, %lu, %p)\n", iface, in_filters, in_list, out_filters, out_list );
    return NO_ERROR;
}

DWORD WINAPI PfRemoveGlobalFilterFromInterface( INTERFACE_HANDLE iface, GLOBAL_FILTER global_filter )
{
    TRACE( "(%p, %u)\n", iface, global_filter );
    return NO_ERROR;
}

DWORD WINAPI PfSetLogBuffer( BYTE *buf, DWORD size, DWORD threshold, DWORD entries, DWORD *logged_entries,
                             DWORD *lost_entries, DWORD *size_used )
{
    TRACE( "(%p, %lu, %lu, %lu)\n", buf, size, threshold, entries );
    if (logged_entries) *logged_entries = 0;
    if (lost_entries) *lost_entries = 0;
    if (size_used) *size_used = 0;
    return NO_ERROR;
}

DWORD WINAPI PfTestPacket( INTERFACE_HANDLE in_iface, INTERFACE_HANDLE out_iface, DWORD num_bytes,
                           BYTE *packet, PFFORWARD_ACTION *action )
{
    TRACE( "(%p, %p, %lu, %p, %p)\n", in_iface, out_iface, num_bytes, packet, action );
    if (action) *action = PF_ACTION_FORWARD;
    return NO_ERROR;
}

/* ==================== Legacy ICMP Echo Helpers ==================== */

DWORD WINAPI do_echo_req( HANDLE icmp_handle, DWORD dest, void *req_data, WORD req_size,
                          IP_OPTION_INFORMATION *req_opts, void *reply_buf, DWORD reply_size,
                          DWORD timeout, void *p9, void *p10 )
{
    TRACE( "(%p, %#lx, %p, %u, %p, %p, %lu, %lu)\n", icmp_handle, dest, req_data, req_size,
           req_opts, reply_buf, reply_size, timeout );
    return IcmpSendEcho( icmp_handle, dest, req_data, req_size, req_opts, reply_buf, reply_size, timeout );
}

DWORD WINAPI do_echo_rep( HANDLE icmp_handle, DWORD dest, void *req_data, WORD req_size,
                          IP_OPTION_INFORMATION *req_opts, void *reply_buf, DWORD reply_size,
                          DWORD timeout, void *p9, void *p10 )
{
    TRACE( "(%p, %#lx, %p, %u)\n", icmp_handle, dest, req_data, req_size );
    return 0;
}

DWORD WINAPI register_icmp( void )
{
    TRACE( "()\n" );
    return NO_ERROR;
}
