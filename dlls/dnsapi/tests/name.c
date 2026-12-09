/*
 * Tests for name handling functions
 *
 * Copyright 2006 Hans Leidekker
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
#include "windns.h"

#include "wine/test.h"

BOOL WINAPI DnsFlushResolverCacheEntry_A(PCSTR);

static const struct
{
    LPCSTR name;
    DNS_NAME_FORMAT format;
    DNS_STATUS status;
    DNS_STATUS status_broken;
}
test_data[] =
{
    { "", DnsNameDomain, ERROR_INVALID_NAME },
    { ".", DnsNameDomain, ERROR_SUCCESS },
    { "..", DnsNameDomain, ERROR_INVALID_NAME },
    { ".a", DnsNameDomain, ERROR_INVALID_NAME },
    { "a.", DnsNameDomain, ERROR_SUCCESS },
    { "a..", DnsNameDomain, ERROR_INVALID_NAME },
    { "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", DnsNameDomain, ERROR_INVALID_NAME },
    { "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", DnsNameDomain, ERROR_INVALID_NAME },
    { "a.?", DnsNameDomain, DNS_ERROR_INVALID_NAME_CHAR },
    { "a.*", DnsNameDomain, DNS_ERROR_INVALID_NAME_CHAR },
    { "a ", DnsNameDomain, DNS_ERROR_INVALID_NAME_CHAR },
    { "a._b", DnsNameDomain, DNS_ERROR_NON_RFC_NAME },
    { "123", DnsNameDomain, ERROR_SUCCESS, DNS_ERROR_NUMERIC_NAME },
    { "123.456", DnsNameDomain, ERROR_SUCCESS, DNS_ERROR_NUMERIC_NAME },
    { "a.b", DnsNameDomain, ERROR_SUCCESS },

    { "", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { ".", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { "..", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { ".c", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { "c.", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { "c..", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { "?", DnsNameDomainLabel, DNS_ERROR_INVALID_NAME_CHAR },
    { "*", DnsNameDomainLabel, DNS_ERROR_INVALID_NAME_CHAR },
    { "c ", DnsNameDomainLabel, DNS_ERROR_INVALID_NAME_CHAR },
    { "_c", DnsNameDomainLabel, DNS_ERROR_NON_RFC_NAME },
    { "456", DnsNameDomainLabel, ERROR_SUCCESS },
    { "456.789", DnsNameDomainLabel, ERROR_INVALID_NAME },
    { "c.d", DnsNameDomainLabel, ERROR_INVALID_NAME },

    { "", DnsNameHostnameFull, ERROR_INVALID_NAME },
    { ".", DnsNameHostnameFull, ERROR_SUCCESS },
    { "..", DnsNameHostnameFull, ERROR_INVALID_NAME },
    { ".e", DnsNameHostnameFull, ERROR_INVALID_NAME },
    { "e.", DnsNameHostnameFull, ERROR_SUCCESS },
    { "e..", DnsNameHostnameFull, ERROR_INVALID_NAME },
    { "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", DnsNameDomain, ERROR_INVALID_NAME },
    { "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee.eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee.eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee.eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", DnsNameHostnameFull, ERROR_INVALID_NAME },
    { "?", DnsNameHostnameLabel, DNS_ERROR_INVALID_NAME_CHAR },
    { "e.?", DnsNameHostnameFull, DNS_ERROR_INVALID_NAME_CHAR },
    { "e.*", DnsNameHostnameFull, DNS_ERROR_INVALID_NAME_CHAR },
    { "e ", DnsNameHostnameFull, DNS_ERROR_INVALID_NAME_CHAR },
    { "e._f", DnsNameHostnameFull, DNS_ERROR_NON_RFC_NAME },
    { "789", DnsNameHostnameFull, ERROR_SUCCESS, DNS_ERROR_NUMERIC_NAME },
    { "789.456", DnsNameHostnameFull, ERROR_SUCCESS, DNS_ERROR_NUMERIC_NAME },
    { "e.f", DnsNameHostnameFull, ERROR_SUCCESS },

    { "", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { ".", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { "..", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { ".g", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { "g.", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { "g..", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { "gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { "*", DnsNameHostnameLabel, DNS_ERROR_INVALID_NAME_CHAR },
    { "g ", DnsNameHostnameLabel, DNS_ERROR_INVALID_NAME_CHAR },
    { "_g", DnsNameHostnameLabel, DNS_ERROR_NON_RFC_NAME },
    { "123", DnsNameHostnameLabel, ERROR_SUCCESS, DNS_ERROR_NUMERIC_NAME },
    { "123.456", DnsNameHostnameLabel, ERROR_INVALID_NAME },
    { "g.h", DnsNameHostnameLabel, ERROR_INVALID_NAME },

    { "", DnsNameWildcard, ERROR_INVALID_NAME },
    { ".", DnsNameWildcard, ERROR_INVALID_NAME },
    { "..", DnsNameWildcard, ERROR_INVALID_NAME },
    { ".j", DnsNameWildcard, ERROR_INVALID_NAME },
    { "j.", DnsNameWildcard, ERROR_INVALID_NAME },
    { "j..", DnsNameWildcard, ERROR_INVALID_NAME },
    { "jjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjj", DnsNameWildcard, ERROR_INVALID_NAME },
    { "jjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjj.jjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjj.jjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjj.jjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjjj", DnsNameWildcard, ERROR_INVALID_NAME },
    { "?", DnsNameWildcard, ERROR_INVALID_NAME },
    { "i ", DnsNameWildcard, ERROR_INVALID_NAME },
    { "_i", DnsNameWildcard, ERROR_INVALID_NAME },
    { "123", DnsNameWildcard, ERROR_INVALID_NAME },
    { "123.456", DnsNameWildcard, ERROR_INVALID_NAME },
    { "i.j", DnsNameWildcard, ERROR_INVALID_NAME },
    { "*", DnsNameWildcard, ERROR_SUCCESS },
    { "*j", DnsNameWildcard, DNS_ERROR_INVALID_NAME_CHAR },
    { "*.j", DnsNameWildcard, ERROR_SUCCESS },
    { "i.*", DnsNameWildcard, ERROR_INVALID_NAME },

    { "", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { ".", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "..", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { ".k", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "k.", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "k..", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk.kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk.kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk.kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "?", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "k ", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "_k", DnsNameSrvRecord, ERROR_SUCCESS },
    { "123", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "123.456", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "k.l", DnsNameSrvRecord, ERROR_INVALID_NAME },
    { "_", DnsNameSrvRecord, DNS_ERROR_NON_RFC_NAME },
    { "_k.l", DnsNameSrvRecord, ERROR_SUCCESS },
    { "k._l", DnsNameSrvRecord, ERROR_INVALID_NAME }
};

static void test_DnsValidateName_A( void )
{
    unsigned int i;
    DNS_STATUS status;

    status = DnsValidateName_A( NULL, DnsNameDomain );
    ok( status == ERROR_INVALID_NAME, "succeeded unexpectedly\n" );

    for (i = 0; i < ARRAY_SIZE(test_data); i++)
    {
        status = DnsValidateName_A( test_data[i].name, test_data[i].format );
        ok( status == test_data[i].status || broken(status == test_data[i].status_broken),
            "%u: \'%s\': got %ld, expected %ld\n", i, test_data[i].name, status, test_data[i].status );
    }
}

static void test_DnsNameCompare_A( void )
{
    static const CHAR empty[]          = "",
                      dot[]            = ".",
                      dotdot[]         = "..",
                      A[]              = "A",
                      a[]              = "a",
                      B[]              = "B",
                      b[]              = "b",
                      A_dot_B[]        = "A.B",
                      a_dot_a[]        = "a.a",
                      a_dot_b[]        = "a.b",
                      a_dot_b_dot[]    = "a.b.",
                      a_dot_b_dotdot[] = "a.b..",
                      B_dot_A[]        = "B.A",
                      b_dot_a[]        = "b.a",
                      b_dot_a_dot[]    = "b.a.",
                      b_dot_a_dotdot[] = "b.a..";

    ok( DnsNameCompare_A( NULL, NULL ) == TRUE, "failed unexpectedly\n" );

    ok( DnsNameCompare_A( empty, empty ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( dot, empty ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( empty, dot ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( dot, dotdot ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( dotdot, dot ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( a, a ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( a, A ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( A, a ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b, A_dot_B ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b, a_dot_b ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dot, a_dot_b_dot ) == TRUE, "failed unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dotdot, a_dot_b_dotdot ) == TRUE, "failed unexpectedly\n" );

    ok( DnsNameCompare_A( empty, NULL ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( NULL, empty ) == FALSE, "succeeded unexpectedly\n" );

    ok( DnsNameCompare_A( a, b ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a, B ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( A, b ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b, B_dot_A ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dot, b_dot_a_dot ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b, a_dot_a ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dotdot, b_dot_a_dotdot ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dot, b_dot_a_dotdot ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dotdot, b_dot_a_dot ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b_dot, b_dot_a ) == FALSE, "succeeded unexpectedly\n" );
    ok( DnsNameCompare_A( a_dot_b, b_dot_a_dot ) == FALSE, "succeeded unexpectedly\n" );
}

static void test_DnsFlushResolverCacheEntry_A(void)
{
    BOOL ret;
    DWORD err;

    SetLastError( 0xdeadbeef );
    ret = DnsFlushResolverCacheEntry_A( NULL );
    err = GetLastError();
    ok( !ret, "got %d\n", ret );
    ok( err == 0xdeadbeef, "got %lu\n", err );

    ret = DnsFlushResolverCacheEntry_A( "localhost" );
    ok( ret, "got %d\n", ret );

    ret = DnsFlushResolverCacheEntry_A( "nxdomain.test.winehq.org" );
    ok( ret, "got %d\n", ret );
}

static void test_DnsValidateName_edge_cases( void )
{
    char label63[64], label64[65], name254[255], name255_dot[256], name256[257];
    DNS_STATUS status;

    /* Invalid format enum values */
    status = DnsValidateName_A( "example.com", (DNS_NAME_FORMAT)7 );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );
    status = DnsValidateName_W( L"example.com", (DNS_NAME_FORMAT)-1 );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );
    status = DnsValidateName_UTF8( "example.com", (DNS_NAME_FORMAT)100 );
    ok( status == ERROR_INVALID_PARAMETER, "got %ld\n", status );

    /* SRV record rules */
    ok( DnsValidateName_A( "_http._tcp.example.com", DnsNameSrvRecord ) == ERROR_SUCCESS, "failed\n" );
    ok( DnsValidateName_A( "http._tcp.example.com", DnsNameSrvRecord ) == ERROR_INVALID_NAME, "failed\n" );
    ok( DnsValidateName_A( "_ht_tp.example.com", DnsNameSrvRecord ) == DNS_ERROR_NON_RFC_NAME, "failed\n" );

    /* Wildcard rules */
    ok( DnsValidateName_A( "*.example.com", DnsNameWildcard ) == ERROR_SUCCESS, "failed\n" );
    ok( DnsValidateName_A( "*", DnsNameWildcard ) == ERROR_SUCCESS, "failed\n" );
    ok( DnsValidateName_A( "a.*.example.com", DnsNameWildcard ) == ERROR_INVALID_NAME, "failed\n" );
    ok( DnsValidateName_A( "*.a*", DnsNameWildcard ) == DNS_ERROR_INVALID_NAME_CHAR, "failed\n" );

    /* Boundary lengths */
    memset( label63, 'a', 63 ); label63[63] = 0;
    memset( label64, 'a', 64 ); label64[64] = 0;
    ok( DnsValidateName_A( label63, DnsNameDomainLabel ) == ERROR_SUCCESS, "63-byte label failed\n" );
    ok( DnsValidateName_A( label64, DnsNameDomainLabel ) == ERROR_INVALID_NAME, "64-byte label succeeded\n" );

    /* 63 + 1 + 63 + 1 + 63 + 1 + 62 = 254 bytes */
    memset( name254, 'a', 254 );
    name254[63] = name254[127] = name254[191] = '.';
    name254[254] = 0;
    ok( DnsValidateName_A( name254, DnsNameDomain ) == ERROR_SUCCESS, "254-byte domain failed\n" );

    memcpy( name255_dot, name254, 254 );
    name255_dot[254] = '.';
    name255_dot[255] = 0;
    ok( DnsValidateName_A( name255_dot, DnsNameDomain ) == ERROR_SUCCESS, "255-byte dotted domain failed\n" );

    memcpy( name256, name254, 254 );
    name256[254] = 'b';
    name256[255] = '.';
    name256[256] = 0;
    ok( DnsValidateName_A( name256, DnsNameDomain ) == ERROR_INVALID_NAME, "256-byte domain succeeded\n" );

    /* UTF-8 validation */
    ok( DnsValidateName_UTF8( "caf\xc3\xa9.com", DnsNameDomain ) == DNS_ERROR_NON_RFC_NAME, "valid UTF-8 failed\n" );
    ok( DnsValidateName_UTF8( "\xff.com", DnsNameDomain ) == ERROR_INVALID_NAME, "invalid UTF-8 succeeded\n" );
}

static void test_DnsNameCompareEx( void )
{
    ok( DnsNameCompareEx_A( NULL, "a.com", 0 ) == DnsNameCompareInvalid, "failed\n" );
    ok( DnsNameCompareEx_A( "a.com", NULL, 0 ) == DnsNameCompareInvalid, "failed\n" );
    ok( DnsNameCompareEx_A( "a..b", "a.b", 0 ) == DnsNameCompareInvalid, "failed\n" );
    ok( DnsNameCompareEx_A( "Example.COM", "example.com.", 0 ) == DnsNameCompareEqual, "failed\n" );
    ok( DnsNameCompareEx_A( "example.com", "a.b.example.com", 0 ) == DnsNameCompareLeftParent, "failed\n" );
    ok( DnsNameCompareEx_A( ".", "com", 0 ) == DnsNameCompareLeftParent, "failed\n" );
    ok( DnsNameCompareEx_A( "www.example.com", "example.com", 0 ) == DnsNameCompareRightParent, "failed\n" );
    ok( DnsNameCompareEx_A( "ample.com", "example.com", 0 ) == DnsNameCompareNotEqual, "failed\n" );
    ok( DnsNameCompareEx_A( "_a.example.com", "_A.example.com.", 0 ) == DnsNameCompareEqual, "failed\n" );

    ok( DnsNameCompareEx_W( L"Example.COM", L"example.com.", 0 ) == DnsNameCompareEqual, "failed\n" );
    ok( DnsNameCompareEx_W( L"example.com", L"sub.example.com.", 0 ) == DnsNameCompareLeftParent, "failed\n" );
    ok( DnsNameCompareEx_W( L"sub.example.com", L"example.com", 0 ) == DnsNameCompareRightParent, "failed\n" );
    ok( DnsNameCompareEx_W( L"a.com", L"b.com", 0 ) == DnsNameCompareNotEqual, "failed\n" );

    ok( DnsNameCompareEx_UTF8( "caf\xc3\xa9.com", "CAF\xc3\x89.COM.", 0 ) == DnsNameCompareEqual, "failed\n" );
    ok( DnsNameCompareEx_UTF8( "\xff.com", "a.com", 0 ) == DnsNameCompareInvalid, "failed\n" );
}

static void test_DnsNameCompare_UTF8( void )
{
    ok( DnsNameCompare_UTF8( NULL, NULL ) == TRUE, "failed\n" );
    ok( DnsNameCompare_UTF8( NULL, "a" ) == FALSE, "failed\n" );
    ok( DnsNameCompare_UTF8( "a", NULL ) == FALSE, "failed\n" );
    ok( DnsNameCompare_UTF8( "foo.", "FOO" ) == TRUE, "failed\n" );
    ok( DnsNameCompare_UTF8( "foo..", "foo." ) == FALSE, "failed\n" );
    ok( DnsNameCompare_UTF8( "caf\xc3\xa9.com", "CAF\xc3\x89.COM." ) == TRUE, "failed\n" );
    ok( DnsNameCompare_UTF8( "\xff", "\xff" ) == TRUE, "same pointer failed\n" );
}

static void test_string_copy_helpers( void )
{
    HMODULE dnsapi = GetModuleHandleA( "dnsapi.dll" );
    char *(WINAPI *pDnsCreateStringCopy)( const char *, DWORD );
    DWORD (WINAPI *pDnsGetBufferLengthForStringCopy)( const char *, DWORD, DNS_CHARSET, DNS_CHARSET );
    DWORD (WINAPI *pDnsCopyStringEx)( BYTE *, const char *, DWORD, DNS_CHARSET, DNS_CHARSET );
    void *(WINAPI *pDnsStringCopyAllocateEx)( const char *, DWORD, DNS_CHARSET, DNS_CHARSET );
    char *copy;
    WCHAR *wcopy;
    DWORD len;

    pDnsCreateStringCopy = (void *)GetProcAddress( dnsapi, "DnsCreateStringCopy" );
    pDnsGetBufferLengthForStringCopy = (void *)GetProcAddress( dnsapi, "DnsGetBufferLengthForStringCopy" );
    pDnsCopyStringEx = (void *)GetProcAddress( dnsapi, "DnsCopyStringEx" );
    pDnsStringCopyAllocateEx = (void *)GetProcAddress( dnsapi, "DnsStringCopyAllocateEx" );

    if (pDnsCreateStringCopy)
    {
        ok( pDnsCreateStringCopy( NULL, 0 ) == NULL, "expected NULL\n" );
        ok( pDnsCreateStringCopy( "hello", MAXDWORD ) == NULL, "expected NULL for MAXDWORD\n" );
        copy = pDnsCreateStringCopy( "hello world", 5 );
        ok( copy && !strcmp( copy, "hello" ), "got %s\n", copy );
        DnsFree( copy, DnsFreeFlat );
    }

    if (pDnsGetBufferLengthForStringCopy && pDnsCopyStringEx && pDnsStringCopyAllocateEx)
    {
        len = pDnsGetBufferLengthForStringCopy( "abc", 0x80000000, DnsCharSetUtf8, DnsCharSetUnicode );
        ok( len == 0, "expected 0 for negative-signed len, got %lu\n", len );
        len = pDnsGetBufferLengthForStringCopy( (const char *)L"abc", 0x40000000, DnsCharSetUnicode, DnsCharSetUnicode );
        ok( len == 0, "expected 0 for overflowing wlen, got %lu\n", len );
        len = pDnsGetBufferLengthForStringCopy( "abc", 0, DnsCharSetUtf8, DnsCharSetUnicode );
        ok( len == 4 * sizeof(WCHAR), "got %lu\n", len );
        wcopy = pDnsStringCopyAllocateEx( "abc", 0, DnsCharSetUtf8, DnsCharSetUnicode );
        ok( wcopy && !wcscmp( wcopy, L"abc" ), "got %s\n", wine_dbgstr_w( wcopy ) );
        DnsFree( wcopy, DnsFreeFlat );
        wcopy = pDnsStringCopyAllocateEx( "", 0, DnsCharSetUtf8, DnsCharSetUnicode );
        ok( wcopy && !wcopy[0], "expected empty string\n" );
        DnsFree( wcopy, DnsFreeFlat );
    }
}

START_TEST(name)
{
    test_DnsValidateName_A();
    test_DnsValidateName_edge_cases();
    test_DnsNameCompare_A();
    test_DnsNameCompareEx();
    test_DnsNameCompare_UTF8();
    test_string_copy_helpers();
    test_DnsFlushResolverCacheEntry_A();
}
