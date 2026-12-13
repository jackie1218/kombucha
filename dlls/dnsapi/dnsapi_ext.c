/*
 * Extended DNSAPI functions: NRPT, Zero-Trust DNS, Interface Settings,
 * DNS-over-HTTPS/TLS helpers, Query/Packet/NetInfo/Socket/DHCP registration APIs.
 *
 * Clean-room implementation for dnsapi.dll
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
#include "windns.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dnsapi);

void WINAPI AdaptiveTimeout_ClearInterfaceSpecificConfiguration( void )
{
    TRACE( "()\n" );
}

void WINAPI AdaptiveTimeout_ResetAdaptiveTimeout( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI AddRefQueryBlobEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI BreakRecordsIntoBlob( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI Coalesce_UpdateNetVersion( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI CombineRecordsInBlob( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void * WINAPI CreateSendBlob( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

DNS_STATUS WINAPI DeRefQueryBlobEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI DelaySortDAServerlist( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsAddrArrayAddAddr( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsAddrArrayAddIp4( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


void * WINAPI DnsAddrArrayCreate( DWORD max_count )
{
    DWORD size = 32 + max_count * 64;
    DWORD *arr = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, size );
    TRACE( "(%lu)\n", max_count );
    if (arr) arr[0] = max_count;
    return arr;
}

DNS_STATUS WINAPI DnsAddrBuildFromDnsRecord( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsApiOnNetworkChange( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsApiSetDebugGlobals( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsAsyncRegisterHostAddrs( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8, ULONG_PTR p9, ULONG_PTR p10 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsAsyncRegisterInit( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void WINAPI DnsAsyncRegisterTerm( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsBuildDotHost( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsCheckNrptRuleIntegrity( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsCheckNrptRules( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsCleanupTcpConnections( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionDeletePolicyEntries( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionDeletePolicyEntriesByAppSid( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionDeletePolicyEntriesPrivate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionDeleteProxyInfo( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionGetHandleForHostUrlPrivate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsConnectionGetProxyInfo( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsConnectionSetPolicyEntries( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionSetPolicyEntriesPrivate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionSetProxyInfo( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsConnectionUpdateIfIndexTable( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsDeRegisterLocal( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsDeleteSettings( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsDeleteWellKnownServerProperty( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsDhcpRegisterAddrs( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsDhcpRegisterHostAddrs( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8, ULONG_PTR p9, ULONG_PTR p10 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsDhcpRegisterInit( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

void WINAPI DnsDhcpRegisterTerm( void )
{
    TRACE( "()\n" );
}

void WINAPI DnsDhcpRemoveRegistrations( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterHostAddr( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterHostAddrEx( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterHostName( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8, ULONG_PTR p9, ULONG_PTR p10, ULONG_PTR p11, ULONG_PTR p12 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterHostNameEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8, ULONG_PTR p9, ULONG_PTR p10, ULONG_PTR p11, ULONG_PTR p12, ULONG_PTR p13, ULONG_PTR p14, ULONG_PTR p15 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterInit( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterInitEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsDhcpSrvRegisterInitialize( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void WINAPI DnsDhcpSrvRegisterTerm( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsDisableIdnEncoding( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsFindAuthoritativeZone( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI DnsFreeAdaptersInfo( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreeConfigStructure( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreeNetworkServers( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreeNrptRule( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeNrptRuleNamesList( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreePolicyConfig( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeWellKnownServerProperty( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeWellKnownServerPropertyEx( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreeWellKnownServers( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreeZtClientCertConfig( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeZtConfig( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeZtRules( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI DnsFreeZtSettings( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeZtTrustedCa( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    HeapFree( GetProcessHeap(), 0, (void *)p1 );
}

void WINAPI DnsFreeZtTrustedServers( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

DNS_STATUS WINAPI DnsGetAdaptersInfo( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetApplicationIdentifier( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetCacheDataTableEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetCacheRecords( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetDdrInfo( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetDdrInfoCancel( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetDdrInfoInternal( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


DNS_STATUS WINAPI DnsGetInterfaceSettings( GUID iface, void *settings )
{
    TRACE( "(%s, %p)\n", debugstr_guid(&iface), settings );
    if (!settings) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}


DNS_STATUS WINAPI DnsGetInterfaceSettingsInProc( GUID iface, void *settings )
{
    TRACE( "(%s, %p)\n", debugstr_guid(&iface), settings );
    if (!settings) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsGetLastFailedUpdateInfo( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetNetworkServers( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetNrptRule( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetNrptRuleNamesList( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetPolicyTableInfo( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetPolicyTableInfoPrivate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetProxyInfoPrivate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetProxyInformationEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetQueryRetryTimeouts( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetSettings( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetWellKnownServerProperty( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetWellKnownServers( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtClientCertConfig( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtConfig( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtFilterIds( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtRules( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtSettings( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtTrustedCa( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsGetZtTrustedServers( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

BYTE DnsGlobals[256];


BOOL WINAPI DnsIsZtEnabled( void )
{
    TRACE( "()\n" );
    return FALSE;
}

DNS_STATUS WINAPI DnsLogEvent( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void * WINAPI DnsNetworkInfo_CreateFromFAZ( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void * WINAPI DnsNetworkInformation_CreateFromFAZ( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void WINAPI DnsNotifyProxyConfigChangePrivate( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsNotifyResolver( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsNotifyResolverClusterIp( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsNotifyResolverEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void * WINAPI DnsQueryConfigAllocEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

DNS_STATUS WINAPI DnsQueryConfigDword( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsQueryExA( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsQueryExUTF8( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsQueryExW( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void * WINAPI DnsRecordBuild_UTF8( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void * WINAPI DnsRecordBuild_W( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

DNS_STATUS WINAPI DnsRegisterLocal( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsRemoveNrptRule( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void WINAPI DnsRemoveRegistrations( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsResetQueryRetryTimeouts( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsResolverOp( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsResolverQueryHvsi( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsScreenLocalAddrsForRegistration( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsSetConfigDword( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetConfigValue( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}


DNS_STATUS WINAPI DnsSetInterfaceSettings( GUID iface, void *settings )
{
    TRACE( "(%s, %p)\n", debugstr_guid(&iface), settings );
    if (!settings) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetNrptRule( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetNrptRules( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetQueryRetryTimeouts( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetSettings( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetWellKnownServerProperty( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSetZtSettings( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI DnsSplitDotHost( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsStringToAddress( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsTraceServerConfig( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsUnicodeToUtf8( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsUpdate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsUpdateCaptivePortalPresence( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void WINAPI DnsUpdateMachinePresence( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI DnsUtf8ToUnicode( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


DNS_STATUS WINAPI DnsValidateNameOrIp_TempW( const WCHAR *name, DWORD format )
{
    TRACE( "(%s, %lu)\n", debugstr_w(name), format );
    return DnsValidateName_W( name, format );
}

DNS_STATUS WINAPI DnsValidateUtf8Byte( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsZtHelperGetSettings( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsZtHelperProcessClientCerts( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsZtHelperPromoteConfig( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI DnsZtNotifyDnscache( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI Dns_AddRecordsToMessage( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


void * WINAPI Dns_AllocateMsgBuf( DWORD extra_bytes )
{
    DWORD size = 512 + extra_bytes;
    TRACE( "(%lu)\n", extra_bytes );
    return HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, size );
}

DNS_STATUS WINAPI Dns_BuildPacket( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI Dns_CacheServiceCleanup( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI Dns_CacheServiceInit( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI Dns_CacheServiceInitEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void WINAPI Dns_CacheServiceStopIssued( void )
{
    TRACE( "()\n" );
}

void WINAPI Dns_CleanupWinsock( void )
{
    TRACE( "()\n" );
}

void WINAPI Dns_CloseConnection( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI Dns_CloseSocket( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
}

DNS_STATUS WINAPI Dns_CreateMulticastSocket( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_CreateSocket( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_CreateSocketEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_ExtractRecordsFromMessage( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_FindAuthoritativeZoneLib( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


void WINAPI Dns_FreeMsgBuf( void *msg )
{
    TRACE( "(%p)\n", msg );
    HeapFree( GetProcessHeap(), 0, msg );
}


WORD WINAPI Dns_GetRandomXid( void *seed_ptr )
{
    static LONG counter = 0x1234;
    TRACE( "(%p)\n", seed_ptr );
    return (WORD)(InterlockedIncrement( &counter ) ^ GetTickCount());
}

DNS_STATUS WINAPI Dns_InitializeMsgBuf( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_InitializeMsgRemoteSockaddr( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_InitializeWinsock( void )
{
    TRACE( "()\n" );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI Dns_OpenTcpConnectionAndSend( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_ParseMessage( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_ParsePacketRecord( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_PingAdapterServers( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_ReadPacketName( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void * WINAPI Dns_ReadPacketNameAllocate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

DNS_STATUS WINAPI Dns_ReadRecordStructureFromPacket( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_RecvTcp( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_ResetNetworkInfo( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_SendAndRecvUdp( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_SendEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_SetRecordDatalength( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


void WINAPI Dns_SetRecordsScopeId( DNS_RECORDW *record, DWORD scope_id, DWORD flags )
{
    TRACE( "(%p, %lu, %#lx)\n", record, scope_id, flags );
}


void WINAPI Dns_SetRecordsSection( DNS_RECORDW *record, DWORD section )
{
    TRACE( "(%p, %lu)\n", record, section );
    while (record)
    {
        record->Flags.S.Section = section & 3;
        record = record->pNext;
    }
}


void WINAPI Dns_SetRecordsTtl( DNS_RECORDW *record, DWORD ttl )
{
    TRACE( "(%p, %lu)\n", record, ttl );
    while (record)
    {
        record->dwTtl = ttl;
        record = record->pNext;
    }
}


BYTE * CDECL Dns_SkipPacketName( BYTE *pos, BYTE *end )
{
    TRACE( "(%p, %p)\n", pos, end );
    if (!pos || !end || pos >= end) return NULL;
    while (pos < end)
    {
        BYTE len = *pos++;
        if (len == 0) return pos;
        if ((len & 0xc0) == 0xc0)
            return (pos < end) ? pos + 1 : NULL;
        pos += len;
    }
    return NULL;
}

DNS_STATUS WINAPI Dns_SkipToRecord( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_UpdateLib( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_UpdateLibEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_WriteDottedNameToPacket( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_WriteQuestionToMessage( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Dns_WriteRecordStructureToPacketEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI ExtraInfo_Init( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

DNS_STATUS WINAPI Faz_AreServerListsInSameNameSpace( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI FlushDnsPolicyUnreachableStatus( void )
{
    TRACE( "()\n" );
}

void WINAPI HostsFile_Close( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
}

DNS_STATUS WINAPI HostsFile_Open( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI HostsFile_ReadLine( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI IpHelp_IsAddrOnLink( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Local_GetRecordsForLocalName( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Local_GetRecordsForLocalNameEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void * WINAPI NetInfo_Build( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void * WINAPI NetInfo_BuildEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void WINAPI NetInfo_Clean( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void * WINAPI NetInfo_Copy( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

DNS_STATUS WINAPI NetInfo_CopyNetworkIndex( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void * WINAPI NetInfo_CreatePerNetworkNetinfo( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void WINAPI NetInfo_Free( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
}

void * WINAPI NetInfo_GetAdapterByAddress( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void * WINAPI NetInfo_GetAdapterByInterfaceIndex( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

void * WINAPI NetInfo_GetAdapterByName( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return NULL;
}

DNS_STATUS WINAPI NetInfo_IsAddrConfig( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI NetInfo_IsForUpdate( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI NetInfo_IsTcpipConfigChange( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI NetInfo_ResetServerPriorities( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI NetInfo_UpdateDnsInterfaceConfigChange( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI NetInfo_UpdateNetworkProperties( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI NetInfo_UpdateServerReachability( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI QueryDirectEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8, ULONG_PTR p9, ULONG_PTR p10 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Query_Cancel( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Query_InProcSetCompletion( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Query_Main( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI Reg_FreeUpdateInfo( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

DNS_STATUS WINAPI Reg_GetValueEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Reg_ReadGlobalsEx( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Reg_ReadUpdateInfo( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Security_ContextListTimeout( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Send_AndRecvUdpWithParam( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Send_MessagePrivate( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Send_MessagePrivateEx( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Send_OpenTcpConnectionAndSend( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI Socket_CacheCleanup( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI Socket_CacheInit( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

void WINAPI Socket_CleanupWinsock( void )
{
    TRACE( "()\n" );
}

void WINAPI Socket_ClearMessageSockets( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI Socket_CloseEx( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
}

void WINAPI Socket_CloseMessageSockets( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
}

DNS_STATUS WINAPI Socket_Create( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_CreateMulticast( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_InitWinsock( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

DNS_STATUS WINAPI Socket_JoinMulticast( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_RecvFrom( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5, ULONG_PTR p6, ULONG_PTR p7, ULONG_PTR p8, ULONG_PTR p9, ULONG_PTR p10 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_SetMulticastInterface( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_SetMulticastLoopBack( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_SetTtl( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI Socket_TcpListen( ULONG_PTR p1 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

DNS_STATUS WINAPI ThreadPool_QueueWork( ULONG_PTR p1, ULONG_PTR p2 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}

void WINAPI Trace_Reset( void )
{
    TRACE( "()\n" );
}

DNS_STATUS WINAPI Update_ReplaceAddressRecordsW( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4, ULONG_PTR p5 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_NOT_SUPPORTED;
}


BOOL WINAPI Util_IsIp6Running( void )
{
    TRACE( "()\n" );
    return TRUE;
}


BOOL WINAPI Util_IsRunningOnXboxOne( void )
{
    TRACE( "()\n" );
    return FALSE;
}

DNS_STATUS WINAPI WriteDnsNrptRulesToRegistry( ULONG_PTR p1, ULONG_PTR p2, ULONG_PTR p3, ULONG_PTR p4 )
{
    TRACE( "(%Ix)\n", p1 );
    return ERROR_SUCCESS;
}

