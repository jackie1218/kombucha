/*
 * Copyright 2020 Dmitry Timoshkov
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

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winsock2.h"
#include "ws2ipdef.h"
#include "ws2tcpip.h"
#include "windns.h"
#include "iphlpapi.h"

#include "wine/test.h"

#define NS_MAXDNAME 1025

static void dump_dns_records(DNS_RECORDW *rec)
{
    while (rec)
    {
        if (rec->wType == DNS_TYPE_CNAME)
            printf("  %s type=CNAME -> %s\n", wine_dbgstr_w(rec->pName), wine_dbgstr_w(rec->Data.CNAME.pNameHost));
        else if (rec->wType == DNS_TYPE_A)
        {
            char buf[16];
            const char *addr;
            addr = inet_ntop(AF_INET, &rec->Data.A.IpAddress, buf, sizeof(buf));
            printf("  %s type=A -> %s\n", wine_dbgstr_w(rec->pName), addr ? addr : "(unknown IPv4 address)");
        }
        else if (rec->wType == DNS_TYPE_AAAA)
        {
            char buf[46];
            const char *addr;
            addr = inet_ntop(AF_INET6, &rec->Data.AAAA.Ip6Address, buf, sizeof(buf));
            printf("  %s type=AAAA -> %s\n", wine_dbgstr_w(rec->pName), addr ? addr : "(unknown IPv6 address)");
        }
        else
            printf("  %s type=%d\n", wine_dbgstr_w(rec->pName), rec->wType);
        rec = rec->pNext;
    }
}

static void test_DnsQuery(void)
{
    WCHAR domain[MAX_PATH];
    WCHAR name[NS_MAXDNAME];
    DWORD ret, size;
    DNS_RECORDW *rec, *ptr;
    DNS_STATUS status;

    /* IP in name. */
    status = DnsQuery_W(L" 192.168.111.11", DNS_TYPE_A, 0, NULL, &rec, NULL);
    ok(status == DNS_ERROR_INVALID_NAME_CHAR, "got %lu.\n", status);
    status = DnsQuery_W(L"192.168.111.11 ", DNS_TYPE_A, 0, NULL, &rec, NULL);
    ok(status == DNS_ERROR_INVALID_NAME_CHAR, "got %lu.\n", status);

    status = DnsQuery_W(L"192.168.111.11", DNS_TYPE_A, 0, NULL, &rec, NULL);
    ok(!status, "got %lu.\n", status);
    ok(rec->wType == DNS_TYPE_A, "got %u.\n", rec->wType);
    ok(rec->wDataLength == sizeof(rec->Data.A), "got %u.\n", rec->wDataLength);
    ok(rec->Data.A.IpAddress == 0x0b6fa8c0, "got %#lx.\n", rec->Data.A.IpAddress);
    ok(!rec->pNext, "got %p.\n", rec->pNext);
    ok(rec->dwTtl == 604800, "got %lu.\n", rec->dwTtl);
    ok(!wcscmp(rec->pName, L"192.168.111.11"), "got %s.\n", debugstr_w(rec->pName));
    ok(!rec->Flags.S.Section, "got %u.\n", rec->Flags.S.Section);
    ok(!rec->Flags.S.Delete, "got %u.\n", rec->Flags.S.Delete);
    ok(rec->Flags.S.CharSet == DnsCharSetUnicode, "got %u.\n", rec->Flags.S.CharSet);
    ok(!rec->Flags.S.Unused, "got %u.\n", rec->Flags.S.Unused);
    ok(rec->Flags.S.Reserved == 0x20, "got %u.\n", rec->Flags.S.Reserved);
    DnsRecordListFree(rec, DnsFreeRecordList);

    status = DnsQuery_W(L"2001:db8:3333:4444:5555:6666:7777:8888", DNS_TYPE_AAAA, 0, NULL, &rec, NULL);
    ok(!status, "got %lu.\n", status);
    ok(rec->wType == DNS_TYPE_AAAA, "got %u.\n", rec->wType);
    ok(rec->wDataLength == sizeof(rec->Data.AAAA), "got %u.\n", rec->wDataLength);
    ok(rec->Data.AAAA.Ip6Address.IP6Dword[0] == 0xb80d0120, "got %#lx.\n", rec->Data.AAAA.Ip6Address.IP6Dword[0]);
    ok(rec->Data.AAAA.Ip6Address.IP6Dword[1] == 0x44443333, "got %#lx.\n", rec->Data.AAAA.Ip6Address.IP6Dword[1]);
    ok(rec->Data.AAAA.Ip6Address.IP6Dword[2] == 0x66665555, "got %#lx.\n", rec->Data.AAAA.Ip6Address.IP6Dword[2]);
    ok(rec->Data.AAAA.Ip6Address.IP6Dword[3] == 0x88887777, "got %#lx.\n", rec->Data.AAAA.Ip6Address.IP6Dword[3]);
    ok(!rec->pNext, "got %p.\n", rec->pNext);
    ok(rec->dwTtl == 604800, "got %lu.\n", rec->dwTtl);
    ok(!wcscmp(rec->pName, L"2001:db8:3333:4444:5555:6666:7777:8888"), "got %s.\n", debugstr_w(rec->pName));
    ok(!rec->Flags.S.Section, "got %u.\n", rec->Flags.S.Section);
    ok(!rec->Flags.S.Delete, "got %u.\n", rec->Flags.S.Delete);
    ok(rec->Flags.S.CharSet == DnsCharSetUnicode, "got %u.\n", rec->Flags.S.CharSet);
    ok(!rec->Flags.S.Unused, "got %u.\n", rec->Flags.S.Unused);
    ok(rec->Flags.S.Reserved == 0x20, "got %u.\n", rec->Flags.S.Reserved);
    DnsRecordListFree(rec, DnsFreeRecordList);

    rec = NULL;
    status = DnsQuery_W(L"winehq.org", DNS_TYPE_A, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    if (status == ERROR_TIMEOUT)
    {
        skip("query timed out\n");
        return;
    }
    ok(status == ERROR_SUCCESS, "got %ld\n", status);
    DnsRecordListFree(rec, DnsFreeRecordList);

    /* Show that DNS_TYPE_A returns CNAMEs too */
    rec = NULL;
    wcscpy(domain, L"test-cname.winehq.org"); /* should be a CNAME */
    status = DnsQuery_W(domain, DNS_TYPE_A, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    if (status == ERROR_TIMEOUT)
    {
        skip("query timed out\n");
        return;
    }
    ok(status == ERROR_SUCCESS, "got %ld\n", status);
    if (status == ERROR_SUCCESS && winetest_debug > 1)
    {
        trace("DnsQuery DNS_TYPE_A:\n");
        dump_dns_records(rec);
    }

    ptr = rec; /* CNAMEs come first */
    ok(!wcscmp(domain, ptr->pName), "expected record name %s, got %s\n", wine_dbgstr_w(domain), wine_dbgstr_w(ptr->pName));
    ok(DNS_TYPE_CNAME == ptr->wType, "expected record type %u, got %u\n", DNS_TYPE_CNAME, ptr->wType);
    ok(ptr->wDataLength == sizeof(ptr->Data.CNAME), "got %u.\n", ptr->wDataLength);
    wcscpy(domain, L"test.winehq.org");
    if (ptr->wType == DNS_TYPE_CNAME)
        ok(!wcscmp(domain, ptr->Data.CNAME.pNameHost), "expected CNAME target %s, got %s\n", wine_dbgstr_w(domain),
           wine_dbgstr_w(ptr->Data.CNAME.pNameHost));
    ptr = ptr->pNext;

    ok(!wcscmp(domain, ptr->pName), "expected record name %s, got %s\n", wine_dbgstr_w(domain), wine_dbgstr_w(ptr->pName));
    ok(DNS_TYPE_A == ptr->wType, "expected record type %u, got %u\n", DNS_TYPE_A, ptr->wType);
    ptr = ptr->pNext;

    while (ptr)
    {
        ok(wcscmp(domain, ptr->pName), "did not expect a record for %s\n",
           wine_dbgstr_w(ptr->pName));
        ok(ptr->wType == DNS_TYPE_A || ptr->wType == DNS_TYPE_AAAA || ptr->wType == DNS_TYPE_OPT,
           "unexpected record type %u\n", ptr->wType);
        ptr = ptr->pNext;
    }

    DnsRecordListFree(rec, DnsFreeRecordList);

    /* DNS_TYPE_CNAME does not return a record for its target but it may still
     * return other related records!
     */
    rec = NULL;
    wcscpy(domain, L"test-cname.winehq.org");
    status = DnsQuery_W(L"test-cname.winehq.org", DNS_TYPE_CNAME, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    if (status == ERROR_TIMEOUT)
    {
        skip("query timed out\n");
        return;
    }
    if (status == DNS_INFO_NO_RECORDS)
    {
        skip("no CNAME records\n");
        return;
    }
    ok(status == ERROR_SUCCESS, "got %ld\n", status);
    if (status == ERROR_SUCCESS && winetest_debug > 1)
    {
        trace("DnsQuery DNS_TYPE_CNAME:\n");
        dump_dns_records(rec);
    }

    ptr = rec;
    ok(!wcscmp(domain, ptr->pName), "expected record name %s, got %s\n", wine_dbgstr_w(domain), wine_dbgstr_w(ptr->pName));
    ok(DNS_TYPE_CNAME == ptr->wType, "expected record type %u, got %u\n", DNS_TYPE_CNAME, ptr->wType);
    wcscpy(domain, L"test.winehq.org");
    if (ptr->wType == DNS_TYPE_CNAME)
        ok(!wcscmp(domain, ptr->Data.CNAME.pNameHost), "expected CNAME target %s, got %s\n", wine_dbgstr_w(domain), wine_dbgstr_w(ptr->Data.CNAME.pNameHost));
    DnsRecordListFree(rec, DnsFreeRecordList);

    status = DnsQuery_W(L"winehq.org", DNS_TYPE_MX, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    ok(!status, "got %lu.\n", status);
    ok(rec->wType == DNS_TYPE_MX, "got %u.\n", rec->wType);
    ok(rec->wDataLength == sizeof(rec->Data.MX), "got %u.\n", rec->wDataLength);
    DnsRecordListFree(rec, DnsFreeRecordList);

    size = sizeof(name);
    status = DnsQueryConfig( DnsConfigHostName_W, 0, NULL, NULL, name, &size );
    ok(status == ERROR_SUCCESS, "got %ld\n", status );

    status = DnsQuery_W(name, DNS_TYPE_A, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    ok(!status, "got %lu\n", status);
    if (rec->wType == DNS_TYPE_CNAME)
    {
        ok(!wcsicmp(name, rec->pName), "got %s\n", wine_dbgstr_w(rec->pName));
        ok(rec->pNext->wType == DNS_TYPE_A, "got %u\n", rec->pNext->wType);
    }
    else if (rec->wType == DNS_TYPE_A)
    {
        ok(!wcsicmp(name, rec->pName), "got %s\n", wine_dbgstr_w(rec->pName));
        ok(!rec->pNext, "got another record\n");
    }
    else ok(0, "unexpected type %u\n", rec->wType);
    DnsRecordListFree(rec, DnsFreeRecordList);

    status = DnsQuery_W(L"", DNS_TYPE_SRV, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    ok(status == DNS_ERROR_RCODE_NAME_ERROR || status == DNS_INFO_NO_RECORDS || status == ERROR_INVALID_NAME /* XP */,
       "got %ld\n", status);

    wcscpy(domain, L"_ldap._tcp.deadbeef");
    status = DnsQuery_W(domain, DNS_TYPE_SRV, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    ok(status == DNS_ERROR_RCODE_NAME_ERROR || status == DNS_INFO_NO_RECORDS || status == ERROR_INVALID_NAME /* XP */,
       "got %ld\n", status);

    wcscpy(domain, L"_ldap._tcp.dc._msdcs.");
    size = ARRAY_SIZE(domain) - wcslen(domain);
    ret = GetComputerNameExW(ComputerNameDnsDomain, domain + wcslen(domain), &size);
    ok(ret, "GetComputerNameEx error %lu\n", GetLastError());
    if (!size)
    {
        skip("computer is not in a domain\n");
        return;
    }

    status = DnsQuery_W(domain, DNS_TYPE_SRV, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    trace("DnsQuery_W(%s) => %ld\n", wine_dbgstr_w(domain), status);
    if (status != ERROR_SUCCESS)
    {
        skip("domain %s doesn't have an SRV entry\n", wine_dbgstr_w(domain));
        return;
    }

    trace("target %s, port %d\n", wine_dbgstr_w(rec->Data.Srv.pNameTarget), rec->Data.Srv.wPort);

    lstrcpynW(name, rec->Data.Srv.pNameTarget, ARRAY_SIZE(name));
    DnsRecordListFree(rec, DnsFreeRecordList);

    /* IPv4 */
    status = DnsQuery_W(name, DNS_TYPE_A, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    ok(status == ERROR_SUCCESS || status == DNS_ERROR_RCODE_NAME_ERROR, "DnsQuery_W(%s) => %ld\n",
       wine_dbgstr_w(name), status);
    if (status == ERROR_SUCCESS)
    {
        SOCKADDR_IN addr;
        WCHAR buf[IP4_ADDRESS_STRING_LENGTH];

        addr.sin_family = AF_INET;
        addr.sin_port = 0;
        addr.sin_addr.s_addr = rec->Data.A.IpAddress;
        size = sizeof(buf);
        ret = WSAAddressToStringW((SOCKADDR *)&addr, sizeof(addr), NULL, buf, &size);
        ok(!ret, "WSAAddressToStringW error %lu\n", ret);
        trace("WSAAddressToStringW => %s\n", wine_dbgstr_w(buf));

        DnsRecordListFree(rec, DnsFreeRecordList);
    }

    /* IPv6 */
    status = DnsQuery_W(name, DNS_TYPE_AAAA, DNS_QUERY_STANDARD, NULL, &rec, NULL);
    ok(status == ERROR_SUCCESS || status == DNS_ERROR_RCODE_NAME_ERROR, "DnsQuery_W(%s) => %ld\n",
       wine_dbgstr_w(name), status);
    if (status == ERROR_SUCCESS)
    {
        SOCKADDR_IN6 addr;
        WCHAR buf[IP6_ADDRESS_STRING_LENGTH];

        addr.sin6_family = AF_INET6;
        addr.sin6_port = 0;
        addr.sin6_scope_id = 0;
        memcpy(addr.sin6_addr.s6_addr, &rec->Data.AAAA.Ip6Address, sizeof(rec->Data.AAAA.Ip6Address));
        size = sizeof(buf);
        ret = WSAAddressToStringW((SOCKADDR *)&addr, sizeof(addr), NULL, buf, &size);
        ok(!ret, "WSAAddressToStringW error %lu\n", ret);
        trace("WSAAddressToStringW => %s\n", wine_dbgstr_w(buf));

        DnsRecordListFree(rec, DnsFreeRecordList);
    }
}

static IP_ADAPTER_ADDRESSES *get_adapters(void)
{
    ULONG err, size = 1024;
    IP_ADAPTER_ADDRESSES *ret = malloc( size );
    for (;;)
    {
        err = GetAdaptersAddresses( AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                                               GAA_FLAG_SKIP_FRIENDLY_NAME,
                                    NULL, ret, &size );
        if (err != ERROR_BUFFER_OVERFLOW) break;
        ret = realloc( ret, size );
    }
    if (err == ERROR_SUCCESS) return ret;
    free( ret );
    return NULL;
}

static void test_DnsQueryConfig( void )
{
    DNS_STATUS err;
    DWORD size, i, ipv6_count;
    WCHAR name[MAX_ADAPTER_NAME_LENGTH + 1];
    IP_ADAPTER_ADDRESSES *adapters, *ptr;
    DNS_ADDR_ARRAY *ipv4, *ipv6, *unspec;
    IP4_ARRAY *ip4_array;

    if (!(adapters = get_adapters())) return;

    for (ptr = adapters; ptr; ptr = ptr->Next)
    {
        MultiByteToWideChar( CP_ACP, 0, ptr->AdapterName, -1, name, ARRAY_SIZE(name) );
        if (ptr->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;

        size = 0;
        err = DnsQueryConfig( DnsConfigDnsServersIpv4, 0, name, NULL, NULL, &size );
        if (err) continue;
        ipv4 = malloc( size );
        size--;
        err = DnsQueryConfig( DnsConfigDnsServersIpv4, 0, name, NULL, ipv4, &size );
        ok( err == ERROR_MORE_DATA, "got %ld\n", err );
        size++;
        err = DnsQueryConfig( DnsConfigDnsServersIpv4, 0, name, NULL, ipv4, &size );
        ok( !err, "got %ld\n", err );

        ok( ipv4->AddrCount == ipv4->MaxCount, "got %lu vs %lu\n", ipv4->AddrCount, ipv4->MaxCount );
        ok( !ipv4->Tag, "got %#lx\n", ipv4->Tag );
        ok( !ipv4->Family, "got %d\n", ipv4->Family );
        ok( !ipv4->WordReserved, "got %#x\n", ipv4->WordReserved );
        ok( !ipv4->Flags, "got %#lx\n", ipv4->Flags );
        ok( !ipv4->MatchFlag, "got %#lx\n", ipv4->MatchFlag );
        ok( !ipv4->Reserved1, "got %#lx\n", ipv4->Reserved1 );
        ok( !ipv4->Reserved2, "got %#lx\n", ipv4->Reserved2 );

        size = 0;
        err = DnsQueryConfig( DnsConfigDnsServerList, 0, name, NULL, NULL, &size );
        ok( !err, "got %ld\n", err );
        ip4_array = malloc( size );
        err = DnsQueryConfig( DnsConfigDnsServerList, 0, name, NULL, ip4_array, &size );
        ok( !err, "got %ld\n", err );

        ok( ipv4->AddrCount == ip4_array->AddrCount, "got %lu vs %lu\n", ipv4->AddrCount, ip4_array->AddrCount );

        for (i = 0; i < ipv4->AddrCount; i++)
        {
            SOCKADDR_IN *sa = (SOCKADDR_IN *)ipv4->AddrArray[i].MaxSa;

            ok( sa->sin_family == AF_INET, "got %d\n", sa->sin_family );
            ok( sa->sin_addr.s_addr == ip4_array->AddrArray[i], "got %#lx vs %#lx\n",
                sa->sin_addr.s_addr, ip4_array->AddrArray[i] );
            ok( ipv4->AddrArray[i].Data.DnsAddrUserDword[0] == sizeof(*sa), "got %lu\n",
                ipv4->AddrArray[i].Data.DnsAddrUserDword[0] );
        }

        size = 0;
        err = DnsQueryConfig( DnsConfigDnsServersIpv6, 0, name, NULL, NULL, &size );
        ok( !err || err == DNS_ERROR_NO_DNS_SERVERS, "got %ld\n", err );
        ipv6_count = 0;
        ipv6 = NULL;
        if (!err)
        {
            ipv6 = malloc( size );
            err = DnsQueryConfig( DnsConfigDnsServersIpv6, 0, name, NULL, ipv6, &size );
            ok( !err, "got %ld\n", err );
            ipv6_count = ipv6->AddrCount;
        }

        size = 0;
        err = DnsQueryConfig( DnsConfigDnsServersUnspec, 0, name, NULL, NULL, &size );
        ok( !err, "got %ld\n", err );
        unspec = malloc( size );
        err = DnsQueryConfig( DnsConfigDnsServersUnspec, 0, name, NULL, unspec, &size );
        ok( !err, "got %ld\n", err );

        ok( unspec->AddrCount == ipv4->AddrCount + ipv6_count, "got %lu vs %lu + %lu\n",
            unspec->AddrCount, ipv4->AddrCount, ipv6_count );

        free( ip4_array );
        free( unspec );
        free( ipv6 );
        free( ipv4 );
    }

    free( adapters );
}

struct async_test_ctx
{
    HANDLE event;
    LONG callback_count;
    void *seen_ctx;
    DNS_QUERY_RESULT *seen_result;
    DNS_STATUS seen_status;
};

static void WINAPI async_test_callback( void *context, DNS_QUERY_RESULT *results )
{
    struct async_test_ctx *ctx = context;
    InterlockedIncrement( &ctx->callback_count );
    ctx->seen_ctx = context;
    ctx->seen_result = results;
    ctx->seen_status = results->QueryStatus;
    if (ctx->event) SetEvent( ctx->event );
}

static void test_DnsQueryEx( void )
{
    DNS_QUERY_REQUEST req;
    DNS_QUERY_REQUEST3 req3;
    DNS_QUERY_RESULT res;
    DNS_QUERY_CANCEL cancel;
    DNS_ADDR_ARRAY empty_servers;
    DNS_ADDR_ARRAY one_server;
    DNS_CUSTOM_SERVER custom_srv;
    static WCHAR doh_tmpl[] = L"https://example.com/dns-query";
    struct async_test_ctx ctx;
    DNS_STATUS status;
    DWORD wait_ret;

#ifdef _WIN64
    ok( sizeof(DNS_QUERY_REQUEST) == 0x40, "got %Iu\n", sizeof(DNS_QUERY_REQUEST) );
    ok( sizeof(DNS_QUERY_REQUEST3) == 0x58, "got %Iu\n", sizeof(DNS_QUERY_REQUEST3) );
    ok( sizeof(DNS_QUERY_RESULT) == 0x20, "got %Iu\n", sizeof(DNS_QUERY_RESULT) );
#else
    ok( sizeof(DNS_QUERY_REQUEST) == 0x28, "got %Iu\n", sizeof(DNS_QUERY_REQUEST) );
    ok( sizeof(DNS_QUERY_REQUEST3) == 0x38, "got %Iu\n", sizeof(DNS_QUERY_REQUEST3) );
    ok( sizeof(DNS_QUERY_RESULT) == 0x18, "got %Iu\n", sizeof(DNS_QUERY_RESULT) );
#endif
    ok( sizeof(DNS_QUERY_CANCEL) == 0x20, "got %Iu\n", sizeof(DNS_QUERY_CANCEL) );

    memset( &ctx, 0, sizeof(ctx) );
    ctx.event = CreateEventW( NULL, TRUE, FALSE, NULL );
    ok( ctx.event != NULL, "CreateEvent failed\n" );

    /* Parameter validation */
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    status = DnsQueryEx( NULL, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    memset( &req, 0, sizeof(req) );
    req.Version = 0;
    req.QueryName = L"localhost";
    req.QueryType = DNS_TYPE_A;
    req.pQueryCompletionCallback = async_test_callback;
    req.pQueryContext = &ctx;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    req.Version = 4;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    req.Version = DNS_QUERY_REQUEST_VERSION1;
    req.QueryName = NULL;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    req.QueryName = L"localhost";
    status = DnsQueryEx( &req, NULL, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    res.Version = 0;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    res.Version = 2;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );
    res.Version = DNS_QUERY_RESULTS_VERSION1;

    /* Option conflicts */
    req.QueryOptions = DNS_QUERY_BYPASS_CACHE | DNS_QUERY_NO_WIRE_QUERY;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    req.QueryOptions = DNS_QUERY_WIRE_ONLY | DNS_QUERY_NO_WIRE_QUERY;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    req.QueryOptions = DNS_QUERY_DUAL_ADDR;
    req.QueryType = DNS_TYPE_A;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );
    req.QueryOptions = DNS_QUERY_STANDARD;

    memset( &empty_servers, 0, sizeof(empty_servers) );
    req.pDnsServerList = &empty_servers;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    memset( &one_server, 0, sizeof(one_server) );
    one_server.AddrCount = 1;
    req.pDnsServerList = &one_server;
    req.InterfaceIndex = 1;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );
    req.pDnsServerList = NULL;
    req.InterfaceIndex = 0;

    /* V3 custom server validation */
    memset( &req3, 0, sizeof(req3) );
    req3.Version = DNS_QUERY_REQUEST_VERSION3;
    req3.QueryName = L"127.0.0.1";
    req3.QueryType = DNS_TYPE_A;
    req3.cCustomServers = 1;
    req3.pCustomServers = NULL;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    memset( &custom_srv, 0, sizeof(custom_srv) );
    req3.cCustomServers = 0;
    req3.pCustomServers = &custom_srv;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    req3.cCustomServers = 1;
    req3.pCustomServers = &custom_srv;
    req3.pDnsServerList = &one_server;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );
    req3.pDnsServerList = NULL;

    custom_srv.dwServerType = 99;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    custom_srv.dwServerType = DNS_CUSTOM_SERVER_TYPE_DOH;
    custom_srv.ServerAddr.si_family = AF_INET;
    custom_srv.pwszTemplate = NULL;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    custom_srv.dwServerType = DNS_CUSTOM_SERVER_TYPE_UDP;
    custom_srv.pwszTemplate = doh_tmpl;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    custom_srv.pwszTemplate = NULL;
    custom_srv.ullFlags = 0x100;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    custom_srv.ullFlags = 0;
    custom_srv.ServerAddr.si_family = AF_UNSPEC;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    custom_srv.ServerAddr.si_family = AF_INET;
    status = DnsQueryEx( (DNS_QUERY_REQUEST *)&req3, &res, NULL );
    ok( status == ERROR_SUCCESS, "got %ld\n", status );
    ok( res.pQueryRecords != NULL, "expected record\n" );
    DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );

    ok( ctx.callback_count == 0, "callback unexpectedly invoked %ld times\n", ctx.callback_count );

    /* Numeric IPv4 literal fast path (even with callback != NULL) */
    memset( &req, 0, sizeof(req) );
    req.Version = DNS_QUERY_REQUEST_VERSION1;
    req.QueryName = L"127.0.0.1";
    req.QueryType = DNS_TYPE_A;
    req.pQueryCompletionCallback = async_test_callback;
    req.pQueryContext = &ctx;
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_SUCCESS, "got %ld\n", status );
    ok( res.QueryStatus == ERROR_SUCCESS, "got %ld\n", res.QueryStatus );
    ok( ctx.callback_count == 0, "callback count %ld\n", ctx.callback_count );
    ok( res.pQueryRecords != NULL, "expected record\n" );
    if (res.pQueryRecords)
    {
        ok( res.pQueryRecords->wType == DNS_TYPE_A, "got %u\n", res.pQueryRecords->wType );
        ok( res.pQueryRecords->dwTtl == 604800, "got %lu\n", res.pQueryRecords->dwTtl );
        ok( res.pQueryRecords->Data.A.IpAddress == 0x0100007f, "got %#lx\n", res.pQueryRecords->Data.A.IpAddress );
        DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );
    }

    /* Numeric IPv6 literal fast path */
    req.QueryName = L"::1";
    req.QueryType = DNS_TYPE_AAAA;
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_SUCCESS, "got %ld\n", status );
    ok( ctx.callback_count == 0, "callback count %ld\n", ctx.callback_count );
    ok( res.pQueryRecords != NULL, "expected record\n" );
    if (res.pQueryRecords)
    {
        ok( res.pQueryRecords->wType == DNS_TYPE_AAAA, "got %u\n", res.pQueryRecords->wType );
        ok( res.pQueryRecords->dwTtl == 604800, "got %lu\n", res.pQueryRecords->dwTtl );
        DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );
    }

    /* IPv6 literal with DNS_TYPE_A -> synchronous DNS_ERROR_RCODE_NAME_ERROR */
    req.QueryType = DNS_TYPE_A;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == DNS_ERROR_RCODE_NAME_ERROR, "got %ld\n", status );
    ok( res.QueryStatus == DNS_ERROR_RCODE_NAME_ERROR, "got %ld\n", res.QueryStatus );
    ok( ctx.callback_count == 0, "callback count %ld\n", ctx.callback_count );

    /* Invalid name -> synchronous ERROR_INVALID_NAME even with callback */
    req.QueryName = L"bad..name";
    req.QueryType = DNS_TYPE_A;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_INVALID_NAME, "got %ld\n", status );
    ok( res.QueryStatus == ERROR_INVALID_NAME, "got %ld\n", res.QueryStatus );
    ok( ctx.callback_count == 0, "callback count %ld\n", ctx.callback_count );

    /* Synchronous query */
    memset( &req, 0, sizeof(req) );
    req.Version = DNS_QUERY_REQUEST_VERSION1;
    req.QueryName = L"localhost";
    req.QueryType = DNS_TYPE_A;
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == ERROR_SUCCESS, "got %ld\n", status );
    ok( res.QueryStatus == ERROR_SUCCESS, "got %ld\n", res.QueryStatus );
    ok( res.pQueryRecords != NULL, "expected records\n" );
    DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );

    /* Async query without cancel handle */
    ResetEvent( ctx.event );
    ctx.callback_count = 0;
    req.pQueryCompletionCallback = async_test_callback;
    req.pQueryContext = &ctx;
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    status = DnsQueryEx( &req, &res, NULL );
    ok( status == DNS_REQUEST_PENDING, "got %ld\n", status );
    wait_ret = WaitForSingleObject( ctx.event, 5000 );
    ok( wait_ret == WAIT_OBJECT_0, "wait returned %lu\n", wait_ret );
    ok( ctx.callback_count == 1, "callback count %ld\n", ctx.callback_count );
    ok( ctx.seen_ctx == &ctx, "wrong context\n" );
    ok( ctx.seen_result == &res, "wrong result ptr\n" );
    ok( res.QueryStatus == ERROR_SUCCESS, "got %ld\n", res.QueryStatus );
    ok( res.pQueryRecords != NULL, "expected records\n" );
    DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );

    /* DnsCancelQuery validation */
    status = DnsCancelQuery( NULL );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    memset( &cancel, 0, sizeof(cancel) );
    status = DnsCancelQuery( &cancel );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    /* Async query with cancel handle, then cancel AFTER completion */
    ResetEvent( ctx.event );
    ctx.callback_count = 0;
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    memset( &cancel, 0, sizeof(cancel) );
    status = DnsQueryEx( &req, &res, &cancel );
    ok( status == DNS_REQUEST_PENDING, "got %ld\n", status );
    wait_ret = WaitForSingleObject( ctx.event, 5000 );
    ok( wait_ret == WAIT_OBJECT_0, "wait returned %lu\n", wait_ret );
    ok( ctx.callback_count == 1, "callback count %ld\n", ctx.callback_count );
    DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );

    status = DnsCancelQuery( &cancel );
    ok( status == ERROR_SUCCESS, "got %ld\n", status );
    ok( ctx.callback_count == 1, "callback invoked again: %ld\n", ctx.callback_count );

    /* Cancel an in-flight async query */
    ResetEvent( ctx.event );
    ctx.callback_count = 0;
    memset( &res, 0, sizeof(res) );
    res.Version = DNS_QUERY_RESULTS_VERSION1;
    memset( &cancel, 0, sizeof(cancel) );
    status = DnsQueryEx( &req, &res, &cancel );
    ok( status == DNS_REQUEST_PENDING, "got %ld\n", status );
    status = DnsCancelQuery( &cancel );
    ok( status == ERROR_SUCCESS, "got %ld\n", status );
    wait_ret = WaitForSingleObject( ctx.event, 5000 );
    ok( wait_ret == WAIT_OBJECT_0, "wait returned %lu\n", wait_ret );
    ok( ctx.callback_count == 1, "callback count %ld\n", ctx.callback_count );
    ok( res.QueryStatus == ERROR_CANCELLED || res.QueryStatus == ERROR_SUCCESS,
        "unexpected status %ld\n", res.QueryStatus );
    if (res.QueryStatus == ERROR_CANCELLED)
        ok( res.pQueryRecords == NULL, "expected NULL records on cancel\n" );
    else
        DnsRecordListFree( res.pQueryRecords, DnsFreeRecordList );

    CloseHandle( ctx.event );
}

static void test_legacy_query_helpers( void )
{
    HMODULE dnsapi = GetModuleHandleA( "dnsapi.dll" );
    char *(WINAPI *pDnsIpv6AddressToString)( char *, const IP6_ADDRESS * );
    BOOL (WINAPI *pDnsIpv6StringToAddress)( IP6_ADDRESS *, const char *, DWORD );
    DWORD (WINAPI *pDnsGetDnsServerList)( IP4_ARRAY ** );
    IP6_ADDRESS ip6, ip6_out;
    char buf[64];
    IP4_ARRAY *servers = NULL;
    DWORD count;

    pDnsIpv6AddressToString = (void *)GetProcAddress( dnsapi, "DnsIpv6AddressToString" );
    pDnsIpv6StringToAddress = (void *)GetProcAddress( dnsapi, "DnsIpv6StringToAddress" );
    pDnsGetDnsServerList = (void *)GetProcAddress( dnsapi, "DnsGetDnsServerList" );
    ok( pDnsIpv6AddressToString != NULL, "missing DnsIpv6AddressToString\n" );
    ok( pDnsIpv6StringToAddress != NULL, "missing DnsIpv6StringToAddress\n" );
    ok( pDnsGetDnsServerList != NULL, "missing DnsGetDnsServerList\n" );

    if (pDnsIpv6StringToAddress && pDnsIpv6AddressToString)
    {
        ok( pDnsIpv6StringToAddress( &ip6, "2001:db8::1", 0 ), "failed to parse IPv6\n" );
        ok( !pDnsIpv6StringToAddress( &ip6, "not-an-ip", 0 ), "parsed invalid IPv6\n" );
        ok( !pDnsIpv6StringToAddress( NULL, "::1", 0 ), "accepted NULL addr\n" );
        ok( pDnsIpv6AddressToString( buf, &ip6 ) != NULL, "format failed\n" );
        ok( !strcmp( buf, "2001:db8::1" ), "got %s\n", buf );
        ok( pDnsIpv6StringToAddress( &ip6_out, buf, strlen( buf ) ), "round-trip failed\n" );
        ok( !memcmp( &ip6, &ip6_out, sizeof(ip6) ), "mismatch after round-trip\n" );
    }

    if (pDnsGetDnsServerList)
    {
        ok( pDnsGetDnsServerList( NULL ) == 0, "expected 0 for NULL\n" );
        count = pDnsGetDnsServerList( &servers );
        if (count)
        {
            ok( servers != NULL && servers->AddrCount == count, "count mismatch\n" );
            DnsFree( servers, DnsFreeFlat );
        }
    }
}

START_TEST(query)
{
    WSADATA data;

    WSAStartup(MAKEWORD(2, 2), &data);

    test_DnsQuery();
    test_DnsQueryConfig();
    test_DnsQueryEx();
    test_legacy_query_helpers();
}
