/*
 * DNS support
 *
 * Copyright (C) 2006 Matthew Kehrer
 * Copyright (C) 2006 Hans Leidekker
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
#include "winternl.h"
#include "winbase.h"
#include "winerror.h"
#include "windns.h"
#include "dnsapi.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dnsapi);

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    TRACE( "(%p, %lu, %p)\n", hinst, reason, reserved );

    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls( hinst );
        if (!__wine_init_unix_call()) init_hostinfo();
        else ERR( "No libresolv support, expect problems\n" );
        break;
    case DLL_PROCESS_DETACH:
        if (reserved) break;
        free_host_entries();
        destroy_cache();
        break;
    }
    return TRUE;
}

/******************************************************************************
 * DnsAcquireContextHandle_A              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsAcquireContextHandle_A( DWORD flags, void *cred, HANDLE *context )
{
    FIXME( "(%#lx, %p, %p) stub\n", flags, cred, context );

    *context = (HANDLE)0xdeadbeef;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsAcquireContextHandle_UTF8              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsAcquireContextHandle_UTF8( DWORD flags, void *cred, HANDLE *context )
{
    FIXME( "(%#lx, %p, %p) stub\n", flags, cred, context );

    *context = (HANDLE)0xdeadbeef;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsAcquireContextHandle_W              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsAcquireContextHandle_W( DWORD flags, void *cred, HANDLE *context )
{
    FIXME( "(%#lx, %p, %p) stub\n", flags, cred, context );

    *context = (HANDLE)0xdeadbeef;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsFlushResolverCache               [DNSAPI.@]
 *
 */
void WINAPI DnsFlushResolverCache( void )
{
    FIXME( "stub\n" );
}

/******************************************************************************
 * DnsFlushResolverCacheEntry_A               [DNSAPI.@]
 *
 */
BOOL WINAPI DnsFlushResolverCacheEntry_A( const char *entry )
{
    FIXME( "(%s) stub\n", debugstr_a(entry) );
    if (!entry) return FALSE;
    return TRUE;
}

/******************************************************************************
 * DnsFlushResolverCacheEntry_UTF8               [DNSAPI.@]
 *
 */
BOOL WINAPI DnsFlushResolverCacheEntry_UTF8( const char *entry )
{
    FIXME( "(%s) stub\n", debugstr_a(entry) );
    if (!entry) return FALSE;
    return TRUE;
}

/******************************************************************************
 * DnsFlushResolverCacheEntry_W               [DNSAPI.@]
 *
 */
BOOL WINAPI DnsFlushResolverCacheEntry_W( const WCHAR *entry )
{
    FIXME( "(%s) stub\n", debugstr_w(entry) );
    if (!entry) return FALSE;
    return TRUE;
}

/******************************************************************************
 * DnsGetCacheDataTable                    [DNSAPI.@]
 *
 */
BOOL WINAPI DnsGetCacheDataTable( DNS_CACHE_ENTRY **entry )
{
    TRACE( "(%p)\n", entry );
    return get_cache_data_table( entry );
}

/******************************************************************************
 * DnsReleaseContextHandle                [DNSAPI.@]
 *
 */
void WINAPI DnsReleaseContextHandle( HANDLE context )
{
    FIXME( "(%p) stub\n", context );
}

/******************************************************************************
 * DnsModifyRecordsInSet_A                 [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsModifyRecordsInSet_A( DNS_RECORDA *add, DNS_RECORDA *delete, DWORD options, HANDLE context,
                                           void *servers, void *reserved )
{
    FIXME( "(%p, %p, %#lx, %p, %p, %p) stub\n", add, delete, options, context, servers, reserved );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsModifyRecordsInSet_UTF8              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsModifyRecordsInSet_UTF8( DNS_RECORDA *add, DNS_RECORDA *delete, DWORD options, HANDLE context,
                                              void *servers, void *reserved )
{
    FIXME( "(%p, %p, %#lx, %p, %p, %p) stub\n", add, delete, options, context, servers, reserved );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsModifyRecordsInSet_W                 [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsModifyRecordsInSet_W( DNS_RECORDW *add, DNS_RECORDW *delete, DWORD options, HANDLE context,
                                           void *servers, void *reserved )
{
    FIXME( "(%p, %p, %#lx, %p, %p, %p) stub\n", add, delete, options, context, servers, reserved );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsWriteQuestionToBuffer_UTF8          [DNSAPI.@]
 *
 */
BOOL WINAPI DnsWriteQuestionToBuffer_UTF8( DNS_MESSAGE_BUFFER *buffer, DWORD *size, const char *name, WORD type,
                                           WORD xid, BOOL recurse )
{
    FIXME( "(%p, %p, %s, %d, %d, %d) stub\n", buffer, size, debugstr_a(name), type, xid, recurse );
    return FALSE;
}

/******************************************************************************
 * DnsWriteQuestionToBuffer_W              [DNSAPI.@]
 *
 */
BOOL WINAPI DnsWriteQuestionToBuffer_W( DNS_MESSAGE_BUFFER *buffer, DWORD *size, const WCHAR *name, WORD type,
                                        WORD xid, BOOL recurse )
{
    FIXME( "(%p, %p, %s, %d, %d, %d) stub\n", buffer, size, debugstr_w(name), type, xid, recurse );
    return FALSE;
}

/******************************************************************************
 * DnsReplaceRecordSetA                    [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsReplaceRecordSetA( DNS_RECORDA *set, DWORD options, HANDLE context, void *servers,
                                        void *reserved )
{
    FIXME( "(%p, %#lx, %p, %p, %p) stub\n", set, options, context, servers, reserved );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsReplaceRecordSetUTF8                 [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsReplaceRecordSetUTF8( DNS_RECORDA *set, DWORD options, HANDLE context, void *servers,
                                           void *reserved )
{
    FIXME( "(%p, %#lx, %p, %p, %p) stub\n", set, options, context, servers, reserved );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsReplaceRecordSetW                    [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsReplaceRecordSetW( DNS_RECORDW *set, DWORD options, HANDLE context, void *servers,
                                        void *reserved )
{
    FIXME( "(%p, %#lx, %p, %p, %p) stub\n", set, options, context, servers, reserved );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsServiceBrowse                        [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceBrowse( DNS_SERVICE_BROWSE_REQUEST *request, DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p, %p) stub\n", request, cancel );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsServiceConstructInstance              [DNSAPI.@]
 *
 */
DNS_SERVICE_INSTANCE * WINAPI DnsServiceConstructInstance( const WCHAR *name, const WCHAR *host,
        IP4_ADDRESS *ip4, IP6_ADDRESS *ip6, WORD port, WORD priority, WORD weight,
        DWORD count, const WCHAR **keys, const WCHAR **values )
{
    DNS_SERVICE_INSTANCE *instance;
    DWORD i;

    TRACE( "(%s, %s, %p, %p, %u, %u, %u, %lu, %p, %p)\n", debugstr_w(name), debugstr_w(host),
           ip4, ip6, port, priority, weight, count, keys, values );

    if (!(instance = calloc( 1, sizeof(*instance) ))) return NULL;

    if (name) instance->pszInstanceName = wcsdup( name );
    if (host) instance->pszHostName = wcsdup( host );
    if (ip4 && (instance->ip4Address = malloc( sizeof(*ip4) ))) *instance->ip4Address = *ip4;
    if (ip6 && (instance->ip6Address = malloc( sizeof(*ip6) ))) *instance->ip6Address = *ip6;
    instance->wPort = port;
    instance->wPriority = priority;
    instance->wWeight = weight;
    instance->dwPropertyCount = count;

    if (count && (instance->keys = calloc( count, sizeof(*keys) )))
        for (i = 0; i < count; i++) instance->keys[i] = wcsdup( keys[i] );
    if (count && (instance->values = calloc( count, sizeof(*values) )))
        for (i = 0; i < count; i++) instance->values[i] = wcsdup( values[i] );

    return instance;
}

/******************************************************************************
 * DnsServiceFreeInstance                   [DNSAPI.@]
 *
 */
void WINAPI DnsServiceFreeInstance( DNS_SERVICE_INSTANCE *instance )
{
    DWORD i;

    TRACE( "(%p)\n", instance );

    if (!instance) return;

    free( instance->pszInstanceName );
    free( instance->pszHostName );
    free( instance->ip4Address );
    free( instance->ip6Address );
    for (i = 0; i < instance->dwPropertyCount; i++)
    {
        if (instance->keys) free( instance->keys[i] );
        if (instance->values) free( instance->values[i] );
    }
    free( instance->keys );
    free( instance->values );
    free( instance );
}

/******************************************************************************
 * DnsServiceRegister                       [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceRegister( DNS_SERVICE_REGISTER_REQUEST *request, DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p, %p) stub\n", request, cancel );

    if (!request) return ERROR_INVALID_PARAMETER;

    /* Registration needs mDNS support, which is not implemented. Fail
     * synchronously: the completion callback must only run when this returns
     * DNS_REQUEST_PENDING, and calling it inline would re-enter the caller
     * while it still believes the operation is outstanding. */
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsServiceDeRegister                     [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceDeRegister( DNS_SERVICE_REGISTER_REQUEST *request, DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p, %p) stub\n", request, cancel );

    if (!request) return ERROR_INVALID_PARAMETER;

    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsServiceRegisterCancel                 [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceRegisterCancel( DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p) stub\n", cancel );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsServiceResolve                        [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceResolve( DNS_SERVICE_RESOLVE_REQUEST *request, DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p, %p) stub\n", request, cancel );

    if (!request) return ERROR_INVALID_PARAMETER;

    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsServiceResolveCancel                  [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceResolveCancel( DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p) stub\n", cancel );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsServiceBrowseCancel                   [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsServiceBrowseCancel( DNS_SERVICE_CANCEL *cancel )
{
    FIXME( "(%p) stub\n", cancel );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsStartMulticastQuery                  [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsStartMulticastQuery( MDNS_QUERY_REQUEST *request, MDNS_QUERY_HANDLE *handle )
{
    FIXME( "(%p, %p) stub\n", request, handle );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsStopMulticastQuery                   [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsStopMulticastQuery( MDNS_QUERY_HANDLE *handle )
{
    FIXME( "(%p) stub\n", handle );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsServiceCopyInstance                  [DNSAPI.@]
 */
DNS_SERVICE_INSTANCE * WINAPI DnsServiceCopyInstance( DNS_SERVICE_INSTANCE *orig )
{
    DNS_SERVICE_INSTANCE *copy;

    TRACE( "(%p)\n", orig );

    if (!orig) return NULL;

    copy = DnsServiceConstructInstance( orig->pszInstanceName, orig->pszHostName,
                                        orig->ip4Address, orig->ip6Address,
                                        orig->wPort, orig->wPriority, orig->wWeight,
                                        orig->dwPropertyCount,
                                        (const WCHAR **)orig->keys,
                                        (const WCHAR **)orig->values );
    if (copy)
        copy->dwInterfaceIndex = orig->dwInterfaceIndex;
    return copy;
}

/******************************************************************************
 * DnsGetProxyInformation                  [DNSAPI.@]
 */
DWORD WINAPI DnsGetProxyInformation( const WCHAR *host_name, DNS_PROXY_INFORMATION *proxy_info,
                                     DNS_PROXY_INFORMATION *default_proxy_info,
                                     DNS_PROXY_COMPLETION_ROUTINE completion, void *context )
{
    TRACE( "(%s, %p, %p, %p, %p)\n", debugstr_w(host_name), proxy_info,
           default_proxy_info, completion, context );

    if (!host_name || !proxy_info || proxy_info->version != 1)
        return ERROR_INVALID_PARAMETER;

    proxy_info->proxyInformationType = DNS_PROXY_INFORMATION_DIRECT;
    proxy_info->proxyName = NULL;

    if (default_proxy_info)
    {
        if (default_proxy_info->version != 1)
            return ERROR_INVALID_PARAMETER;
        default_proxy_info->proxyInformationType = DNS_PROXY_INFORMATION_DIRECT;
        default_proxy_info->proxyName = NULL;
    }

    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsFreeProxyName                        [DNSAPI.@]
 */
void WINAPI DnsFreeProxyName( WCHAR *proxy_name )
{
    TRACE( "(%p)\n", proxy_name );
    free( proxy_name );
}

/******************************************************************************
 * DnsApiAlloc                             [DNSAPI.@]
 */
void * WINAPI DnsApiAlloc( SIZE_T size )
{
    return malloc( size );
}

/******************************************************************************
 * DnsApiAllocZero                         [DNSAPI.@]
 */
void * WINAPI DnsApiAllocZero( SIZE_T size )
{
    return calloc( 1, size );
}

/******************************************************************************
 * DnsApiRealloc                           [DNSAPI.@]
 */
void * WINAPI DnsApiRealloc( void *ptr, SIZE_T size )
{
    return realloc( ptr, size );
}

/******************************************************************************
 * DnsApiFree                              [DNSAPI.@]
 */
void WINAPI DnsApiFree( void *ptr )
{
    free( ptr );
}

/******************************************************************************
 * DnsApiHeapReset                         [DNSAPI.@]
 */
void WINAPI DnsApiHeapReset( void *alloc_fn, void *realloc_fn, void *free_fn )
{
    FIXME( "(%p, %p, %p): stub\n", alloc_fn, realloc_fn, free_fn );
}

/******************************************************************************
 * DnsAllocateRecord                       [DNSAPI.@]
 */
DNS_RECORD * WINAPI DnsAllocateRecord( WORD length )
{
    TRACE( "(%u)\n", length );
    return calloc( 1, FIELD_OFFSET(DNS_RECORD, Data) + length );
}

/******************************************************************************
 * DnsWriteReverseNameStringForIpAddress   [DNSAPI.@]
 */
char * WINAPI DnsWriteReverseNameStringForIpAddress( char *buffer, IP4_ADDRESS ip )
{
    int len;

    TRACE( "(%p, %#lx)\n", buffer, ip );

    if (!buffer) return NULL;

    len = sprintf( buffer, "%lu.%lu.%lu.%lu.in-addr.arpa.",
                   (ip >> 24) & 0xff, (ip >> 16) & 0xff, (ip >> 8) & 0xff, ip & 0xff );
    return buffer + len;
}

/******************************************************************************
 * DnsWriteReverseNameStringForIpAddressW  [DNSAPI.@]
 */
WCHAR * WINAPI DnsWriteReverseNameStringForIpAddressW( WCHAR *buffer, IP4_ADDRESS ip )
{
    int len;

    TRACE( "(%p, %#lx)\n", buffer, ip );

    if (!buffer) return NULL;

    len = swprintf( buffer, 64, L"%lu.%lu.%lu.%lu.in-addr.arpa.",
                    (ip >> 24) & 0xff, (ip >> 16) & 0xff, (ip >> 8) & 0xff, ip & 0xff );
    return buffer + len;
}

/******************************************************************************
 * DnsCreateReverseNameStringForIpAddress  [DNSAPI.@]
 */
char * WINAPI DnsCreateReverseNameStringForIpAddress( IP4_ADDRESS ip )
{
    char *buf;

    TRACE( "(%#lx)\n", ip );

    buf = malloc( 32 );
    if (!buf) return NULL;
    DnsWriteReverseNameStringForIpAddress( buf, ip );
    return buf;
}

/******************************************************************************
 * DnsIp6AddressToReverseNameW             [DNSAPI.@]
 */
WCHAR * WINAPI DnsIp6AddressToReverseNameW( WCHAR *buffer, IP6_ADDRESS addr )
{
    static const WCHAR hex[] = L"0123456789abcdef";
    static const WCHAR suffix[] = L"ip6.arpa.";
    const BYTE *bytes = (const BYTE *)addr.IP6Dword;
    WCHAR *p = buffer;
    int i;

    TRACE( "(%p)\n", buffer );

    if (!buffer) return NULL;

    for (i = 15; i >= 0; i--)
    {
        BYTE b = bytes[i];
        *p++ = hex[b & 0x0f];
        *p++ = '.';
        *p++ = hex[(b >> 4) & 0x0f];
        *p++ = '.';
    }
    memcpy( p, suffix, sizeof(suffix) );
    return p + ARRAY_SIZE(suffix) - 1;
}

/******************************************************************************
 * DnsIp6ReverseNameToAddressW             [DNSAPI.@]
 */
BOOL WINAPI DnsIp6ReverseNameToAddressW( IP6_ADDRESS *addr, const WCHAR *name )
{
    const WCHAR *p = name;
    BYTE *bytes;
    int i;

    TRACE( "(%p, %s)\n", addr, debugstr_w(name) );

    if (!addr || !name) return FALSE;

    memset( addr, 0, sizeof(*addr) );
    bytes = (BYTE *)addr->IP6Dword;
    for (i = 15; i >= 0; i--)
    {
        int lo, hi;
        WCHAR c = *p++;
        if (c >= '0' && c <= '9') lo = c - '0';
        else if (c >= 'a' && c <= 'f') lo = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') lo = c - 'A' + 10;
        else return FALSE;
        if (*p++ != '.') return FALSE;

        c = *p++;
        if (c >= '0' && c <= '9') hi = c - '0';
        else if (c >= 'a' && c <= 'f') hi = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') hi = c - 'A' + 10;
        else return FALSE;
        if (*p++ != '.') return FALSE;

        bytes[i] = (BYTE)((hi << 4) | lo);
    }

    if (wcsicmp( p, L"ip6.arpa" ) && wcsicmp( p, L"ip6.arpa." ))
        return FALSE;

    return TRUE;
}

/******************************************************************************
 * DnsRecordListUnmapV4MappedAAAAInPlace   [DNSAPI.@]
 */
void WINAPI DnsRecordListUnmapV4MappedAAAAInPlace( DNS_RECORD *list )
{
    static const BYTE v4_mapped_prefix[12] = { 0,0,0,0, 0,0,0,0, 0,0,0xff,0xff };
    DNS_RECORD *rec;

    TRACE( "(%p)\n", list );

    for (rec = list; rec; rec = rec->pNext)
    {
        const BYTE *bytes = (const BYTE *)rec->Data.AAAA.Ip6Address.IP6Dword;
        if (rec->wType == DNS_TYPE_AAAA && rec->wDataLength == sizeof(DNS_AAAA_DATA) &&
            !memcmp( bytes, v4_mapped_prefix, sizeof(v4_mapped_prefix) ))
        {
            IP4_ADDRESS ip4;
            memcpy( &ip4, &bytes[12], sizeof(ip4) );
            rec->wType = DNS_TYPE_A;
            rec->wDataLength = sizeof(DNS_A_DATA);
            rec->Data.A.IpAddress = ip4;
        }
    }
}

/******************************************************************************
 * DnsIsFlatRecord                         [DNSAPI.@]
 */
BOOL WINAPI DnsIsFlatRecord( DNS_RECORD *rec, DWORD flags, DWORD unused1, DWORD unused2 )
{
    TRACE( "(%p, %#lx, %#lx, %#lx)\n", rec, flags, unused1, unused2 );

    if (!rec) return FALSE;

    switch (rec->wType)
    {
    case DNS_TYPE_A:
    case DNS_TYPE_AAAA:
    case DNS_TYPE_NULL:
    case DNS_TYPE_WKS:
    case DNS_TYPE_KEY:
    case DNS_TYPE_DNSKEY:
    case DNS_TYPE_DS:
    case DNS_TYPE_NSEC3:
    case DNS_TYPE_NSEC3PARAM:
    case DNS_TYPE_DHCID:
    case DNS_TYPE_TLSA:
    case DNS_TYPE_WINS:
    case DNS_TYPE_OPT:
        return TRUE;
    default:
        return FALSE;
    }
}

/******************************************************************************
 * DnsIsAMailboxType                       [DNSAPI.@]
 */
BOOL FASTCALL DnsIsAMailboxType( WORD type )
{
    switch (type)
    {
    case DNS_TYPE_MB:
    case DNS_TYPE_MG:
    case DNS_TYPE_MR:
    case DNS_TYPE_MINFO:
    case DNS_TYPE_RP:
        return TRUE;
    default:
        return FALSE;
    }
}

/******************************************************************************
 * DnsIsNSECType                           [DNSAPI.@]
 */
BOOL FASTCALL DnsIsNSECType( WORD type )
{
    return type == DNS_TYPE_NSEC || type == DNS_TYPE_NSEC3 || type == DNS_TYPE_NSEC3PARAM;
}

/******************************************************************************
 * DnsIsStringCountValidForTextType        [DNSAPI.@]
 */
BOOL WINAPI DnsIsStringCountValidForTextType( WORD type, WORD count )
{
    switch (type)
    {
    case DNS_TYPE_TEXT:
        return count >= 1;
    case DNS_TYPE_HINFO:
        return count == 2;
    case DNS_TYPE_ISDN:
        return count == 1 || count == 2;
    case DNS_TYPE_X25:
        return count == 1;
    default:
        return FALSE;
    }
}

/******************************************************************************
 * DnsRecordStringForWritableType          [DNSAPI.@]
 */
const char * WINAPI DnsRecordStringForWritableType( WORD type )
{
    return DnsRecordStringForType( type );
}

/******************************************************************************
 * DnsGetDomainName                        [DNSAPI.@]
 */
char * WINAPI DnsGetDomainName( void )
{
    extern char * WINAPI DnsGetPrimaryDomainName_A( void );
    return DnsGetPrimaryDomainName_A();
}

/******************************************************************************
 * DnsDowncaseDnsNameLabel                 [DNSAPI.@]
 */
DWORD WINAPI DnsDowncaseDnsNameLabel( char *dst, DWORD dst_len, const char *src, DWORD src_len )
{
    DWORD i;

    TRACE( "(%p, %lu, %p, %lu)\n", dst, dst_len, src, src_len );

    if (!dst || !src)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }

    if (!src_len) src_len = strlen( src );
    if (dst_len <= src_len)
    {
        SetLastError( ERROR_MORE_DATA );
        return 0;
    }

    for (i = 0; i < src_len; i++)
    {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : (char)c;
    }
    dst[src_len] = '\0';
    return src_len;
}

extern DWORD WINAPI DnsGetBufferLengthForStringCopy( const char *str, DWORD len, DNS_CHARSET in, DNS_CHARSET out );
extern DWORD WINAPI DnsCopyStringEx( BYTE *buf, const char *str, DWORD len, DNS_CHARSET in, DNS_CHARSET out );
extern void * WINAPI DnsStringCopyAllocateEx( const char *str, DWORD len, DNS_CHARSET in, DNS_CHARSET out );

/******************************************************************************
 * DnsNameCopy                             [DNSAPI.@]
 */
DWORD WINAPI DnsNameCopy( void *dst, DWORD *dst_len, const void *src, DWORD src_len,
                          DWORD char_set_in, DWORD char_set_out )
{
    DWORD needed;

    TRACE( "(%p, %p, %p, %lu, %lu, %lu)\n", dst, dst_len, src, src_len, char_set_in, char_set_out );

    if (!src || !dst_len)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }

    needed = DnsGetBufferLengthForStringCopy( src, src_len, char_set_in, char_set_out );
    if (!needed) return 0;

    if (!dst || *dst_len < needed)
    {
        *dst_len = needed;
        SetLastError( ERROR_MORE_DATA );
        return 0;
    }

    return DnsCopyStringEx( dst, src, src_len, char_set_in, char_set_out );
}

/******************************************************************************
 * DnsNameCopyAllocate                     [DNSAPI.@]
 */
void * WINAPI DnsNameCopyAllocate( const void *src, DWORD src_len, DWORD char_set_in, DWORD char_set_out )
{
    TRACE( "(%p, %lu, %lu, %lu)\n", src, src_len, char_set_in, char_set_out );
    return DnsStringCopyAllocateEx( src, src_len, char_set_in, char_set_out );
}

/******************************************************************************
 * DnsCreateStandardDnsNameCopy            [DNSAPI.@]
 */
char * WINAPI DnsCreateStandardDnsNameCopy( const char *src, DWORD src_len, DWORD char_set )
{
    TRACE( "(%p, %lu, %lu)\n", src, src_len, char_set );
    return DnsStringCopyAllocateEx( src, src_len, char_set, DnsCharSetUtf8 );
}

/******************************************************************************
 * GetCurrentTimeInSeconds                 [DNSAPI.@]
 */
DWORD WINAPI GetCurrentTimeInSeconds( void )
{
    FILETIME ft;
    ULONGLONG ticks;

    GetSystemTimeAsFileTime( &ft );
    ticks = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (DWORD)(ticks / 10000000ULL - 11644473600ULL);
}

/******************************************************************************
 * DnsValidateServerStatus                 [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsValidateServerStatus( void *server, const WCHAR *query_name, DWORD *status )
{
    FIXME( "(%p, %s, %p): stub\n", server, debugstr_w(query_name), status );

    if (!server || !status) return ERROR_INVALID_PARAMETER;
    *status = ERROR_SUCCESS;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsValidateServer_W                     [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsValidateServer_W( void *server, const WCHAR *query_name, DWORD *status )
{
    return DnsValidateServerStatus( server, query_name, status );
}

/******************************************************************************
 * DnsValidateServer_A                     [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsValidateServer_A( void *server, const char *query_name, DWORD *status )
{
    FIXME( "(%p, %s, %p): stub\n", server, debugstr_a(query_name), status );

    if (!server || !status) return ERROR_INVALID_PARAMETER;
    *status = ERROR_SUCCESS;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsValidateServerArray_W                [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsValidateServerArray_W( void *servers, const WCHAR *query_name, DWORD *status )
{
    FIXME( "(%p, %s, %p): stub\n", servers, debugstr_w(query_name), status );

    if (!servers || !status) return ERROR_INVALID_PARAMETER;
    *status = ERROR_SUCCESS;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsValidateServerArray_A                [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsValidateServerArray_A( void *servers, const char *query_name, DWORD *status )
{
    FIXME( "(%p, %s, %p): stub\n", servers, debugstr_a(query_name), status );

    if (!servers || !status) return ERROR_INVALID_PARAMETER;
    *status = ERROR_SUCCESS;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsUpdateTest_W                         [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsUpdateTest_W( HANDLE context, const WCHAR *name, DWORD flags, void *servers )
{
    FIXME( "(%p, %s, %#lx, %p): stub\n", context, debugstr_w(name), flags, servers );
    if (!name) return ERROR_INVALID_PARAMETER;
    return DNS_ERROR_RCODE_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsUpdateTest_A                         [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsUpdateTest_A( HANDLE context, const char *name, DWORD flags, void *servers )
{
    FIXME( "(%p, %s, %#lx, %p): stub\n", context, debugstr_a(name), flags, servers );
    if (!name) return ERROR_INVALID_PARAMETER;
    return DNS_ERROR_RCODE_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsUpdateTest_UTF8                      [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsUpdateTest_UTF8( HANDLE context, const char *name, DWORD flags, void *servers )
{
    FIXME( "(%p, %s, %#lx, %p): stub\n", context, debugstr_a(name), flags, servers );
    if (!name) return ERROR_INVALID_PARAMETER;
    return DNS_ERROR_RCODE_NOT_IMPLEMENTED;
}

/******************************************************************************
 * DnsQueryRaw                             [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsQueryRaw( DNS_QUERY_RAW_REQUEST *request, DNS_QUERY_RAW_CANCEL *cancel )
{
    FIXME( "(%p, %p): stub\n", request, cancel );

    if (!request || request->version != 1 || !request->queryCompletionCallback)
        return ERROR_INVALID_PARAMETER;

    return ERROR_NOT_SUPPORTED;
}

/******************************************************************************
 * DnsCancelQueryRaw                       [DNSAPI.@]
 */
DNS_STATUS WINAPI DnsCancelQueryRaw( DNS_QUERY_RAW_CANCEL *cancel )
{
    FIXME( "(%p): stub\n", cancel );
    if (!cancel) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsQueryRawResultFree                   [DNSAPI.@]
 */
void WINAPI DnsQueryRawResultFree( DNS_QUERY_RAW_RESULT *result )
{
    TRACE( "(%p)\n", result );
    if (!result) return;
    if (result->queryRecords) DnsRecordListFree( result->queryRecords, DnsFreeRecordList );
    free( result->queryRawResponse );
    free( result );
}

/******************************************************************************
 * DnsGetApplicationSettings               [DNSAPI.@]
 */
DWORD WINAPI DnsGetApplicationSettings( DWORD *server_count, DNS_CUSTOM_SERVER **servers,
                                        DNS_APPLICATION_SETTINGS *settings )
{
    TRACE( "(%p, %p, %p)\n", server_count, servers, settings );

    if (!settings || settings->Version != 1)
        return ERROR_INVALID_PARAMETER;

    settings->Flags = 0;
    if (server_count) *server_count = 0;
    if (servers) *servers = NULL;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsSetApplicationSettings               [DNSAPI.@]
 */
DWORD WINAPI DnsSetApplicationSettings( DWORD server_count, const DNS_CUSTOM_SERVER *servers,
                                        const DNS_APPLICATION_SETTINGS *settings )
{
    FIXME( "(%lu, %p, %p): stub\n", server_count, servers, settings );

    if (!settings || settings->Version != 1 || (server_count && !servers))
        return ERROR_INVALID_PARAMETER;

    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsFreeCustomServers                    [DNSAPI.@]
 */
void WINAPI DnsFreeCustomServers( DWORD *server_count, DNS_CUSTOM_SERVER **servers )
{
    DWORD i;

    TRACE( "(%p, %p)\n", server_count, servers );

    if (!server_count || !servers || !*servers) return;

    for (i = 0; i < *server_count; i++)
        free( (*servers)[i].pwszTemplate );
    free( *servers );
    *servers = NULL;
    *server_count = 0;
}

/******************************************************************************
 * DnsConnectionFreeProxyInfo              [DNSAPI.@]
 */
void WINAPI DnsConnectionFreeProxyInfo( DNS_CONNECTION_PROXY_INFO *info )
{
    TRACE( "(%p)\n", info );
    if (!info) return;
    free( info->pwszFriendlyName );
    if (info->Switch == 1)
    {
        free( info->Config.pwszServer );
        free( info->Config.pwszUsername );
        free( info->Config.pwszPassword );
        free( info->Config.pwszException );
        free( info->Config.pwszExtraInfo );
    }
    else if (info->Switch == 2)
    {
        free( info->Script.pwszScript );
        free( info->Script.pwszUsername );
        free( info->Script.pwszPassword );
    }
    memset( info, 0, sizeof(*info) );
}

/******************************************************************************
 * DnsConnectionFreeProxyInfoEx            [DNSAPI.@]
 */
void WINAPI DnsConnectionFreeProxyInfoEx( DNS_CONNECTION_PROXY_INFO_EX *info )
{
    TRACE( "(%p)\n", info );
    if (!info) return;
    DnsConnectionFreeProxyInfo( &info->ProxyInfo );
    free( info->pwszConnectionName );
    memset( info, 0, sizeof(*info) );
}

/******************************************************************************
 * DnsConnectionGetProxyInfoForHostUrl     [DNSAPI.@]
 */
DWORD WINAPI DnsConnectionGetProxyInfoForHostUrl( const WCHAR *url, BYTE *selection_ctx,
                                                  DWORD selection_ctx_len, DWORD flags,
                                                  DNS_CONNECTION_PROXY_INFO *info )
{
    TRACE( "(%s, %p, %lu, %#lx, %p)\n", debugstr_w(url), selection_ctx, selection_ctx_len, flags, info );

    if (!url || !info) return ERROR_INVALID_PARAMETER;
    memset( info, 0, sizeof(*info) );
    return ERROR_NOT_FOUND;
}

/******************************************************************************
 * DnsConnectionGetProxyInfoForHostUrlEx   [DNSAPI.@]
 */
DWORD WINAPI DnsConnectionGetProxyInfoForHostUrlEx( const WCHAR *url, BYTE *selection_ctx,
                                                    DWORD selection_ctx_len, DWORD flags,
                                                    const WCHAR *connection_name,
                                                    DNS_CONNECTION_PROXY_INFO_EX *info )
{
    TRACE( "(%s, %p, %lu, %#lx, %s, %p)\n", debugstr_w(url), selection_ctx,
           selection_ctx_len, flags, debugstr_w(connection_name), info );

    if (!url || !info) return ERROR_INVALID_PARAMETER;
    memset( info, 0, sizeof(*info) );
    return ERROR_NOT_FOUND;
}

/******************************************************************************
 * DnsConnectionFreeNameList               [DNSAPI.@]
 */
void WINAPI DnsConnectionFreeNameList( DNS_CONNECTION_NAME_LIST *list )
{
    TRACE( "(%p)\n", list );
    if (!list) return;
    free( list->pNames );
    list->pNames = NULL;
    list->cNames = 0;
}

/******************************************************************************
 * DnsConnectionGetNameList                [DNSAPI.@]
 */
DWORD WINAPI DnsConnectionGetNameList( DNS_CONNECTION_NAME_LIST *list )
{
    TRACE( "(%p)\n", list );
    if (!list) return ERROR_INVALID_PARAMETER;
    list->cNames = 0;
    list->pNames = NULL;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsConnectionFreeProxyList              [DNSAPI.@]
 */
void WINAPI DnsConnectionFreeProxyList( DNS_CONNECTION_PROXY_LIST *list )
{
    DWORD i;

    TRACE( "(%p)\n", list );
    if (!list) return;
    for (i = 0; i < list->cProxies; i++)
        DnsConnectionFreeProxyInfo( &list->pProxies[i].Info );
    free( list->pProxies );
    list->pProxies = NULL;
    list->cProxies = 0;
}

/******************************************************************************
 * DnsConnectionGetProxyList               [DNSAPI.@]
 */
DWORD WINAPI DnsConnectionGetProxyList( const WCHAR *connection_name, DNS_CONNECTION_PROXY_LIST *list )
{
    TRACE( "(%s, %p)\n", debugstr_w(connection_name), list );
    if (!connection_name || !list) return ERROR_INVALID_PARAMETER;
    list->cProxies = 0;
    list->pProxies = NULL;
    return ERROR_SUCCESS;
}
