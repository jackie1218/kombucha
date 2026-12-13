/*
 * Copyright 2011 Stefan Leichter
 * Copyright 2019 Hans Leidekker for CodeWeavers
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
#include "winnls.h"
#include "dhcpcsdk.h"
#include "winioctl.h"
#include "winternl.h"
#include "ws2def.h"
#include "ws2ipdef.h"
#include "iphlpapi.h"
#include "netioapi.h"
#define WINE_MOUNTMGR_EXTENSIONS
#include "ddk/mountmgr.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dhcpcsvc);

void WINAPI DhcpCApiCleanup(void)
{
    FIXME(": stub\n");
}

DWORD WINAPI DhcpCApiInitialize(LPDWORD version)
{
    *version = 2; /* 98, XP, and 8 */
    FIXME(": stub\n");
    return ERROR_SUCCESS;
}

static DWORD get_adapter_luid( const WCHAR *adapter, NET_LUID *luid )
{
    UNICODE_STRING ustr;
    NTSTATUS status;
    GUID guid;

    if (adapter[0] == '{')
    {
        RtlInitUnicodeString( &ustr, adapter );
        status = RtlGUIDFromString( &ustr, &guid );
        if (!status) return ConvertInterfaceGuidToLuid( &guid, luid );
    }
    return ConvertInterfaceNameToLuidW( adapter, luid );
}

#define IF_NAMESIZE 16
static DWORD get_adapter_name( const WCHAR *adapter, char *unix_name, DWORD len )
{
    WCHAR unix_nameW[IF_NAMESIZE];
    NET_LUID luid;
    DWORD ret;

    if ((ret = get_adapter_luid( adapter, &luid ))) return ret;
    if ((ret = ConvertInterfaceLuidToAlias( &luid, unix_nameW, ARRAY_SIZE(unix_nameW) ))) return ret;
    if (!WideCharToMultiByte( CP_UNIXCP, 0, unix_nameW, -1, unix_name, len, NULL, NULL ))
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpRequestParams( DWORD flags, void *reserved, WCHAR *adapter, DHCPCAPI_CLASSID *class_id,
                                DHCPCAPI_PARAMS_ARRAY send_params, DHCPCAPI_PARAMS_ARRAY recv_params, BYTE *buf,
                                DWORD *buflen, WCHAR *request_id )
{
    struct mountmgr_dhcp_request_params *query;
    DWORD i, size, err;
    BYTE *src, *dst;
    HANDLE mgr;
    char unix_name[IF_NAMESIZE];

    TRACE( "(%08lx, %p, %s, %p, %lu, %lu, %p, %p, %s)\n", flags, reserved, debugstr_w(adapter), class_id,
           send_params.nParams, recv_params.nParams, buf, buflen, debugstr_w(request_id) );

    if (!adapter || !buflen) return ERROR_INVALID_PARAMETER;
    if (flags != DHCPCAPI_REQUEST_SYNCHRONOUS) FIXME( "unsupported flags %08lx\n", flags );
    if ((err = get_adapter_name( adapter, unix_name, sizeof(unix_name) ))) return err;

    for (i = 0; i < send_params.nParams; i++)
        FIXME( "send option %lu not supported\n", send_params.Params->OptionId );

    mgr = CreateFileW( MOUNTMGR_DOS_DEVICE_NAME, GENERIC_READ|GENERIC_WRITE, FILE_SHARE_READ|FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, 0, 0 );
    if (mgr == INVALID_HANDLE_VALUE) return GetLastError();

    size = FIELD_OFFSET(struct mountmgr_dhcp_request_params, params[recv_params.nParams]) + *buflen;
    if (!(query = calloc( 1, size )))
    {
        err = ERROR_OUTOFMEMORY;
        goto done;
    }
    for (i = 0; i < recv_params.nParams; i++) query->params[i].id = recv_params.Params[i].OptionId;
    query->count = recv_params.nParams;
    strcpy( query->unix_name, unix_name );

    if (!DeviceIoControl( mgr, IOCTL_MOUNTMGR_QUERY_DHCP_REQUEST_PARAMS, query, size, query, size, NULL, NULL ))
    {
        err = GetLastError();
        if (err == ERROR_MORE_DATA) *buflen = query->size - (size - *buflen);
        goto done;
    }

    dst = buf;
    for (i = 0; i < query->count; i++)
    {
        if (buf)
        {
            recv_params.Params[i].OptionId = query->params[i].id;
            recv_params.Params[i].IsVendor = FALSE; /* FIXME */
            if (query->params[i].size)
            {
                src = (BYTE *)query + query->params[i].offset;
                memcpy( dst, src, query->params[i].size );

                recv_params.Params[i].Data = dst;
                recv_params.Params[i].nBytesData = query->params[i].size;
            }
            else
            {
                recv_params.Params[i].Data = NULL;
                recv_params.Params[i].nBytesData = 0;
            }
        }
        dst += query->params[i].size;
    }

    *buflen = dst - buf;
    err = ERROR_SUCCESS;

done:
    free( query );
    CloseHandle( mgr );
    return err;
}

/* ==================== Global state exports ==================== */

BOOL DhcpGlobalIsShuttingDown = FALSE;
HANDLE DhcpGlobalServiceSyncEvent = NULL;
HANDLE DhcpGlobalTerminateEvent = NULL;

static HANDLE dhcp_global_event;

/* ==================== DHCP Client & Lease APIs ==================== */

DWORD WINAPI DhcpAcquireParameters( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpAcquireParametersByBroadcast( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpClient_Generalize( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpDeRegisterConnectionStateNotification( const WCHAR *adapter, HANDLE event )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), event );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpDeRegisterOptions( HANDLE event )
{
    TRACE( "(%p)\n", event );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpDeRegisterParamChange( DWORD flags, void *reserved, void *event )
{
    TRACE( "(%#lx, %p, %p)\n", flags, reserved, event );
    if (flags) return ERROR_INVALID_PARAMETER;
    if (event) CloseHandle( (HANDLE)event );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpDelPersistentRequestParams( const WCHAR *adapter, const WCHAR *req_id )
{
    TRACE( "(%s, %s)\n", debugstr_w(adapter), debugstr_w(req_id) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpEnableDhcp( const WCHAR *adapter, BOOL enable )
{
    TRACE( "(%s, %d)\n", debugstr_w(adapter), enable );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpEnableDhcpAdvanced( const WCHAR *adapter, BOOL enable, DWORD p3, DWORD p4, void *p5, void *p6 )
{
    TRACE( "(%s, %d, %#lx, %#lx, %p, %p)\n", debugstr_w(adapter), enable, p3, p4, p5, p6 );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpEnableTracing( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpEnumClasses( DWORD flags, const WCHAR *adapter, DWORD *count, void *info )
{
    TRACE( "(%#lx, %s, %p, %p)\n", flags, debugstr_w(adapter), count, info );
    if (!adapter || !count) return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpEnumInterfaces( void *interfaces_out )
{
    TRACE( "(%p)\n", interfaces_out );
    if (!interfaces_out) return ERROR_INVALID_PARAMETER;
    memset( interfaces_out, 0, sizeof(DWORD) + sizeof(void *) );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpFallbackRefreshParams( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

void WINAPI DhcpFreeCachedParamsData( DWORD count, void *data )
{
    TRACE( "(%lu, %p)\n", count, data );
    HeapFree( GetProcessHeap(), 0, data );
}

void WINAPI DhcpFreeEnumeratedInterfaces( void *interfaces )
{
    TRACE( "(%p)\n", interfaces );
    HeapFree( GetProcessHeap(), 0, interfaces );
}

void WINAPI DhcpFreeLeaseInfo( void *lease_info )
{
    TRACE( "(%p)\n", lease_info );
    HeapFree( GetProcessHeap(), 0, lease_info );
}

void WINAPI DhcpFreeLeaseInfoArray( DWORD count, void *lease_infos )
{
    TRACE( "(%lu, %p)\n", count, lease_infos );
    HeapFree( GetProcessHeap(), 0, lease_infos );
}

void WINAPI DhcpFreeMem( void *ptr )
{
    TRACE( "(%p)\n", ptr );
    HeapFree( GetProcessHeap(), 0, ptr );
}

DWORD WINAPI DhcpGetClassId( const WCHAR *adapter, void *class_id_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), class_id_out );
    if (!adapter || !class_id_out) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpGetClientId( const WCHAR *adapter, void *client_id_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), client_id_out );
    if (!adapter || !client_id_out) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpGetDhcpServicedConnections( WCHAR **names, DWORD *count, DWORD flags )
{
    TRACE( "(%p, %p, %#lx)\n", names, count, flags );
    if (names) *names = NULL;
    if (count) *count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpGetDhcpServicedConnctions( WCHAR **names, DWORD *count, DWORD flags )
{
    return DhcpGetDhcpServicedConnections( names, count, flags );
}

DWORD WINAPI DhcpGetFallbackParams( const WCHAR *adapter, void *params_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), params_out );
    if (!adapter || !params_out) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpGetNotificationStatus( const WCHAR *adapter, DWORD *status_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), status_out );
    if (!status_out) return ERROR_INVALID_PARAMETER;
    *status_out = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpGetOriginalSubnetMask( const WCHAR *adapter, DWORD *mask_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), mask_out );
    if (!adapter || !mask_out) return ERROR_INVALID_PARAMETER;
    *mask_out = 0;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpGetTraceArray( void *trace_out )
{
    TRACE( "(%p)\n", trace_out );
    if (!trace_out) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpHandlePnPEvent( DWORD flags, DWORD caller, const WCHAR *adapter, void *changes, void *reserved )
{
    TRACE( "(%#lx, %#lx, %s, %p, %p)\n", flags, caller, debugstr_w(adapter), changes, reserved );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpIsEnabled( const WCHAR *adapter, BOOL *enabled_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), enabled_out );
    if (!adapter || !enabled_out) return ERROR_INVALID_PARAMETER;
    *enabled_out = TRUE;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpIsMeteredDetected( const WCHAR *adapter, BOOL *metered_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), metered_out );
    if (!adapter || !metered_out) return ERROR_INVALID_PARAMETER;
    *metered_out = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpLeaseIpAddress( DWORD context, void *client_uid, DWORD desired_ip, void *options,
                                 void **lease_out, void **option_info_out )
{
    TRACE( "(%#lx, %p, %#lx, %p, %p, %p)\n", context, client_uid, desired_ip, options, lease_out, option_info_out );
    if (lease_out) *lease_out = NULL;
    if (option_info_out) *option_info_out = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DhcpLeaseIpAddressEx( DWORD context, void *client_uid, DWORD desired_ip, void *options,
                                   void **lease_out, void **option_info_out, DWORD p7, DWORD p8 )
{
    TRACE( "(%#lx, %p, %#lx, %p, %p, %p, %#lx, %#lx)\n", context, client_uid, desired_ip,
           options, lease_out, option_info_out, p7, p8 );
    if (lease_out) *lease_out = NULL;
    if (option_info_out) *option_info_out = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DhcpNotifyConfigChange( const WCHAR *server, const WCHAR *adapter, BOOL is_new_ip,
                                     DWORD ip_index, DWORD ip_addr, DWORD subnet_mask, DWORD service_enable )
{
    TRACE( "(%s, %s, %d, %lu, %#lx, %#lx, %lu)\n", debugstr_w(server), debugstr_w(adapter),
           is_new_ip, ip_index, ip_addr, subnet_mask, service_enable );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpNotifyConfigChangeEx( const WCHAR *server, const WCHAR *adapter, BOOL is_new_ip,
                                       DWORD ip_index, DWORD ip_addr, DWORD subnet_mask,
                                       DWORD service_enable, DWORD flags )
{
    TRACE( "(%s, %s, %d, %lu, %#lx, %#lx, %lu, %#lx)\n", debugstr_w(server), debugstr_w(adapter),
           is_new_ip, ip_index, ip_addr, subnet_mask, service_enable, flags );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpNotifyMediaReconnected( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    return ERROR_SUCCESS;
}

HANDLE WINAPI DhcpOpenGlobalEvent( void )
{
    TRACE( "()\n" );
    if (!dhcp_global_event)
        dhcp_global_event = CreateEventW( NULL, TRUE, FALSE, NULL );
    return dhcp_global_event;
}

DWORD WINAPI DhcpPersistentRequestParams( DWORD flags, void *reserved, WCHAR *adapter,
                                          DHCPCAPI_CLASSID *class_id, DHCPCAPI_PARAMS_ARRAY params,
                                          void *reserved2 )
{
    TRACE( "(%#lx, %p, %s, %p, %lu, %p)\n", flags, reserved, debugstr_w(adapter), class_id, params.nParams, reserved2 );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpQueryHWInfo( DWORD context, DWORD *hw_type, DWORD *hw_len, BYTE **hw_addr )
{
    TRACE( "(%#lx, %p, %p, %p)\n", context, hw_type, hw_len, hw_addr );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DhcpQueryLeaseInfo( const WCHAR *adapter, void **lease_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), lease_out );
    if (!adapter || !lease_out) return ERROR_INVALID_PARAMETER;
    *lease_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpQueryLeaseInfoArray( DWORD flags, void **leases_out, DWORD *count_out )
{
    TRACE( "(%#lx, %p, %p)\n", flags, leases_out, count_out );
    if (!leases_out || !count_out) return ERROR_INVALID_PARAMETER;
    *leases_out = NULL;
    *count_out = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpQueryLeaseInfoEx( const WCHAR *adapter, DWORD flags, void **lease_out )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(adapter), flags, lease_out );
    if (!adapter || !lease_out) return ERROR_INVALID_PARAMETER;
    *lease_out = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpRegisterConnectionStateNotification( const WCHAR *adapter, DWORD flags, HANDLE *event_out )
{
    TRACE( "(%s, %#lx, %p)\n", debugstr_w(adapter), flags, event_out );
    if (!event_out) return ERROR_INVALID_PARAMETER;
    *event_out = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *event_out ? ERROR_SUCCESS : GetLastError();
}

DWORD WINAPI DhcpRegisterOptions( const WCHAR *adapter, BYTE *opt_list, DWORD opt_count, HANDLE *event_out )
{
    TRACE( "(%s, %p, %lu, %p)\n", debugstr_w(adapter), opt_list, opt_count, event_out );
    if (!event_out) return ERROR_INVALID_PARAMETER;
    *event_out = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *event_out ? ERROR_SUCCESS : GetLastError();
}

DWORD WINAPI DhcpRegisterParamChange( DWORD flags, void *reserved, WCHAR *adapter,
                                      DHCPCAPI_CLASSID *class_id, DHCPCAPI_PARAMS_ARRAY params,
                                      void *handle_out )
{
    HANDLE *ev = handle_out;
    TRACE( "(%#lx, %p, %s, %p, %lu, %p)\n", flags, reserved, debugstr_w(adapter), class_id, params.nParams, handle_out );
    if (!adapter || !ev) return ERROR_INVALID_PARAMETER;
    *ev = CreateEventW( NULL, TRUE, FALSE, NULL );
    return *ev ? ERROR_SUCCESS : GetLastError();
}

DWORD WINAPI DhcpReleaseIpAddressLease( DWORD context, void *lease_info )
{
    TRACE( "(%#lx, %p)\n", context, lease_info );
    if (!lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpReleaseIpAddressLeaseEx( DWORD context, void *lease_info, DWORD p3, DWORD p4 )
{
    TRACE( "(%#lx, %p, %#lx, %#lx)\n", context, lease_info, p3, p4 );
    if (!lease_info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpReleaseParameters( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpRemoveDNSRegistrations( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpRemoveDNSRegistration( void )
{
    return DhcpRemoveDNSRegistrations();
}

DWORD WINAPI DhcpRenewIpAddressLease( DWORD context, void *lease_info, void *options, void **option_info_out )
{
    TRACE( "(%#lx, %p, %p, %p)\n", context, lease_info, options, option_info_out );
    if (!lease_info) return ERROR_INVALID_PARAMETER;
    if (option_info_out) *option_info_out = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DhcpRenewIpAddressLeaseEx( DWORD context, void *lease_info, void *options,
                                        void **option_info_out, DWORD p5, DWORD p6 )
{
    TRACE( "(%#lx, %p, %p, %p, %#lx, %#lx)\n", context, lease_info, options, option_info_out, p5, p6 );
    if (!lease_info) return ERROR_INVALID_PARAMETER;
    if (option_info_out) *option_info_out = NULL;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI DhcpRequestCachedParams( const WCHAR *adapter, DWORD flags, void *params, DWORD *count, void **data )
{
    TRACE( "(%s, %#lx, %p, %p, %p)\n", debugstr_w(adapter), flags, params, count, data );
    if (count) *count = 0;
    if (data) *data = NULL;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpRequestOptions( const WCHAR *adapter, BYTE *opt_list, DWORD opt_count,
                                 BYTE **out_opts, DWORD *out_len, BYTE **out_data, DWORD *out_data_len )
{
    TRACE( "(%s, %p, %lu)\n", debugstr_w(adapter), opt_list, opt_count );
    if (out_opts) *out_opts = NULL;
    if (out_len) *out_len = 0;
    if (out_data) *out_data = NULL;
    if (out_data_len) *out_data_len = 0;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpRetrieveOptionsViaInform( const WCHAR *adapter, DWORD flags, void *params, void *buf, DWORD *buflen )
{
    TRACE( "(%s, %#lx, %p, %p, %p)\n", debugstr_w(adapter), flags, params, buf, buflen );
    if (!adapter || !buflen) return ERROR_INVALID_PARAMETER;
    *buflen = 0;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI DhcpSetClassId( const WCHAR *adapter, void *class_id )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), class_id );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpSetClientId( const WCHAR *adapter, void *client_id )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), client_id );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpSetFallbackParams( const WCHAR *adapter, void *params )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), params );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpSetMSFTVendorSpecificOptions( const WCHAR *adapter, BYTE *opt_list, DWORD opt_count,
                                               void *in_data, DWORD in_len, DWORD flags )
{
    TRACE( "(%s, %p, %lu, %p, %lu, %#lx)\n", debugstr_w(adapter), opt_list, opt_count, in_data, in_len, flags );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpStaticRefreshParams( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI DhcpUndoRequestParams( DWORD flags, void *reserved, const WCHAR *adapter, const WCHAR *req_id )
{
    TRACE( "(%#lx, %p, %s, %s)\n", flags, reserved, debugstr_w(adapter), debugstr_w(req_id) );
    if (!req_id) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI Dhcpv4CheckServerAvailability( const WCHAR *adapter, BOOL *available_out )
{
    TRACE( "(%s, %p)\n", debugstr_w(adapter), available_out );
    if (!adapter || !available_out) return ERROR_INVALID_PARAMETER;
    *available_out = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI Dhcpv4EnableDhcpEx( const WCHAR *adapter )
{
    TRACE( "(%s)\n", debugstr_w(adapter) );
    if (!adapter) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/* ==================== MADCAP Multicast Address Allocation APIs ==================== */

void WINAPI McastApiCleanup( void )
{
    TRACE( "()\n" );
}

DWORD WINAPI McastApiStartup( DWORD *version )
{
    TRACE( "(%p)\n", version );
    if (!version) return ERROR_INVALID_PARAMETER;
    if (*version == 0 || *version == 1)
    {
        *version = 1;
        return ERROR_SUCCESS;
    }
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI McastEnumerateScopes( WORD addr_family, BOOL requery, void *scope_list,
                                   DWORD *scope_len, DWORD *scope_count )
{
    TRACE( "(%u, %d, %p, %p, %p)\n", addr_family, requery, scope_list, scope_len, scope_count );
    if (!scope_len || !scope_count) return ERROR_INVALID_PARAMETER;
    *scope_count = 0;
    *scope_len = 0;
    return ERROR_SUCCESS;
}

typedef struct _MCAST_CLIENT_UID_RAW
{
    BYTE *ClientUID;
    DWORD ClientUIDLength;
} MCAST_CLIENT_UID_RAW;

DWORD WINAPI McastGenUID( MCAST_CLIENT_UID_RAW *req_id )
{
    DWORD i;
    ULONG seed;

    TRACE( "(%p)\n", req_id );
    if (!req_id || !req_id->ClientUID || req_id->ClientUIDLength < 6)
        return ERROR_INVALID_PARAMETER;
    seed = GetTickCount() ^ GetCurrentProcessId();
    for (i = 0; i < req_id->ClientUIDLength; i++)
    {
        seed = seed * 1103515245 + 12345;
        req_id->ClientUID[i] = (BYTE)(seed >> 16);
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI McastReleaseAddress( WORD addr_family, void *req_id, void *release_req )
{
    TRACE( "(%u, %p, %p)\n", addr_family, req_id, release_req );
    if (!req_id || !release_req) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI McastRenewAddress( WORD addr_family, void *req_id, void *renew_req, void *renew_resp )
{
    TRACE( "(%u, %p, %p, %p)\n", addr_family, req_id, renew_req, renew_resp );
    if (!req_id || !renew_req || !renew_resp) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

DWORD WINAPI McastRequestAddress( WORD addr_family, void *req_id, void *scope_ctx,
                                  void *addr_req, void *addr_resp )
{
    TRACE( "(%u, %p, %p, %p, %p)\n", addr_family, req_id, scope_ctx, addr_req, addr_resp );
    if (!req_id || !scope_ctx || !addr_req || !addr_resp) return ERROR_INVALID_PARAMETER;
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI ServiceMain( DWORD argc, LPWSTR *argv )
{
    TRACE( "(%lu, %p)\n", argc, argv );
}
