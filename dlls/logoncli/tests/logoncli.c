/*
 * Conformance tests for logoncli.dll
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
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winsock2.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmaccess.h"
#include "lmapibuf.h"
#include "ntsecapi.h"
#include "dsgetdc.h"
#include "wine/test.h"

static void test_exports_forwarding_and_apiset(void)
{
    static const char *forwarded_exports[] =
    {
        "DsAddressToSiteNamesA",
        "DsAddressToSiteNamesExA",
        "DsAddressToSiteNamesExW",
        "DsAddressToSiteNamesW",
        "DsDeregisterDnsHostRecordsA",
        "DsDeregisterDnsHostRecordsW",
        "DsEnumerateDomainTrustsA",
        "DsEnumerateDomainTrustsW",
        "DsGetDcCloseW",
        "DsGetDcNameA",
        "DsGetDcNameW",
        "DsGetDcNameWithAccountA",
        "DsGetDcNameWithAccountW",
        "DsGetDcNextA",
        "DsGetDcNextW",
        "DsGetDcOpenA",
        "DsGetDcOpenW",
        "DsGetDcSiteCoverageA",
        "DsGetDcSiteCoverageW",
        "DsGetForestTrustInformationW",
        "DsGetSiteNameA",
        "DsGetSiteNameW",
        "DsMergeForestTrustInformationW",
        "DsValidateSubnetNameA",
        "DsValidateSubnetNameW",
        "I_DsUpdateReadOnlyServerDnsRecords",
        "I_NetAccountDeltas",
        "I_NetAccountSync",
        "I_NetChainSetClientAttributes",
        "I_NetChainSetClientAttributes2",
        "I_NetDatabaseDeltas",
        "I_NetDatabaseRedo",
        "I_NetDatabaseSync",
        "I_NetDatabaseSync2",
        "I_NetGetDCList",
        "I_NetGetForestTrustInformation",
        "I_NetLogonControl",
        "I_NetLogonControl2",
        "I_NetLogonGetDomainInfo",
        "I_NetLogonSamLogoff",
        "I_NetLogonSamLogon",
        "I_NetLogonSamLogonEx",
        "I_NetLogonSamLogonWithFlags",
        "I_NetLogonSendToSam",
        "I_NetLogonUasLogoff",
        "I_NetLogonUasLogon",
        "I_NetServerAuthenticate",
        "I_NetServerAuthenticate2",
        "I_NetServerAuthenticate3",
        "I_NetServerAuthenticateKerberos",
        "I_NetServerGetTrustInfo",
        "I_NetServerPasswordGet",
        "I_NetServerPasswordSet",
        "I_NetServerPasswordSet2",
        "I_NetServerReqChallenge",
        "I_NetServerTrustPasswordsGet",
        "I_NetlogonComputeClientDigest",
        "I_NetlogonComputeServerDigest",
        "NetAddServiceAccount",
        "NetEnumerateServiceAccounts",
        "NetEnumerateTrustedDomains",
        "NetGetAnyDCName",
        "NetGetDCName",
        "NetIsServiceAccount",
        "NetIsServiceAccount2",
        "NetLogonGetTimeServiceParentDomain",
        "NetLogonSetServiceBits",
        "NetQueryServiceAccount",
        "NetRemoveServiceAccount",
        "NlBindingAddServerToCache",
        "NlBindingRemoveServerFromCache",
        "NlBindingSetAuthInfo",
    };
    static const char *direct_only_exports[] =
    {
        "AuthzrExtAccessCheck",
        "AuthzrExtFreeContext",
        "AuthzrExtFreeResourceManager",
        "AuthzrExtGetInformationFromContext",
        "AuthzrExtInitializeCompoundContext",
        "AuthzrExtInitializeContextFromSid",
        "AuthzrExtInitializeRemoteResourceManager",
        "AuthzrExtModifyClaims",
        "I_NetExtendMachinePasswordExpirationTimeout",
        "I_NetLogonGetCapabilities",
        "I_NetQueryLocatorNameMappings",
        "I_NetQuerySecureChannelDCInfo",
        "I_NetRequestLocatorNameMappingsUpdate",
        "I_NetlogonComputeClientSignature",
        "I_NetlogonComputeServerSignature",
        "I_NetlogonGetTrustRid",
        "I_RpcExtInitializeExtensionPoint",
        "NlSetDsIsCloningPDC",
    };
    static const char *authz_exports[] =
    {
        "AuthzrExtAccessCheck",
        "AuthzrExtFreeContext",
        "AuthzrExtFreeResourceManager",
        "AuthzrExtGetInformationFromContext",
        "AuthzrExtInitializeCompoundContext",
        "AuthzrExtInitializeContextFromSid",
        "AuthzrExtInitializeRemoteResourceManager",
        "AuthzrExtModifyClaims",
    };
    HMODULE hlogon, hnet, hapi;
    DWORD i;

    hlogon = LoadLibraryA("logoncli.dll");
    ok(hlogon != NULL, "Failed to load logoncli.dll: %lu\n", GetLastError());
    hnet = LoadLibraryA("netapi32.dll");
    ok(hnet != NULL, "Failed to load netapi32.dll: %lu\n", GetLastError());
    if (!hlogon || !hnet) return;

    ok(ARRAY_SIZE(forwarded_exports) == 72, "expected 72 forwarded exports\n");
    ok(ARRAY_SIZE(direct_only_exports) == 18, "expected 18 direct exports\n");

    for (i = 0; i < ARRAY_SIZE(forwarded_exports); i++)
    {
        FARPROC p1 = GetProcAddress(hlogon, forwarded_exports[i]);
        FARPROC p2 = GetProcAddress(hnet, forwarded_exports[i]);
        ok(p1 != NULL, "logoncli missing %s\n", forwarded_exports[i]);
        ok(p2 != NULL, "netapi32 missing %s\n", forwarded_exports[i]);
        ok(p1 == p2, "netapi32.%s (%p) != logoncli.%s (%p)\n",
           forwarded_exports[i], p2, forwarded_exports[i], p1);
    }

    for (i = 0; i < ARRAY_SIZE(direct_only_exports); i++)
    {
        FARPROC p1 = GetProcAddress(hlogon, direct_only_exports[i]);
        ok(p1 != NULL, "logoncli missing direct export %s\n", direct_only_exports[i]);
    }

    /* Verify ext-ms-win-authz-remote-l1-1-0 resolves to logoncli */
    hapi = LoadLibraryA("ext-ms-win-authz-remote-l1-1-0.dll");
    ok(hapi != NULL, "Failed to load ext-ms-win-authz-remote-l1-1-0.dll: %lu\n", GetLastError());
    if (hapi)
    {
        for (i = 0; i < ARRAY_SIZE(authz_exports); i++)
        {
            FARPROC p1 = GetProcAddress(hlogon, authz_exports[i]);
            FARPROC p2 = GetProcAddress(hapi, authz_exports[i]);
            ok(p2 != NULL && p1 == p2, "apiset %s (%p) != logoncli (%p)\n",
               authz_exports[i], p2, p1);
        }
        FreeLibrary(hapi);
    }

    FreeLibrary(hnet);
    FreeLibrary(hlogon);
}

static void run_subnet_matrix(void)
{
    static const struct
    {
        const char *subnetA;
        const WCHAR *subnetW;
        DWORD expected;
    }
    cases[] =
    {
        /* Valid IPv4 */
        { "10.0.0.0/8",              L"10.0.0.0/8",              ERROR_SUCCESS },
        { "192.168.1.0/24",          L"192.168.1.0/24",          ERROR_SUCCESS },
        { "192.168.1.1/32",          L"192.168.1.1/32",          ERROR_SUCCESS },
        { "172.16.0.0/12",           L"172.16.0.0/12",           ERROR_SUCCESS },
        { "1.0.0.0/8",               L"1.0.0.0/8",               ERROR_SUCCESS },
        { "64.0.0.0/2",              L"64.0.0.0/2",              ERROR_SUCCESS },
        /* Invalid IPv4 */
        { NULL,                      NULL,                       ERROR_INVALID_NAME },
        { "",                        L"",                        ERROR_INVALID_NAME },
        { "192.168.1.0",             L"192.168.1.0",             ERROR_INVALID_NAME },
        { "192.168.1.0/0",           L"192.168.1.0/0",           ERROR_INVALID_NAME },
        { "192.168.1.0/33",          L"192.168.1.0/33",          ERROR_INVALID_NAME },
        { "192.168.1.0/08",          L"192.168.1.0/08",          ERROR_INVALID_NAME },
        { "192.168.1.0/+24",         L"192.168.1.0/+24",         ERROR_INVALID_NAME },
        { "192.168.1.0/ 24",         L"192.168.1.0/ 24",         ERROR_INVALID_NAME },
        { "192.168.1.0/24x",         L"192.168.1.0/24x",         ERROR_INVALID_NAME },
        { "192.168.01.0/24",         L"192.168.01.0/24",         ERROR_INVALID_NAME },
        { "192.168.1.1/24",          L"192.168.1.1/24",          ERROR_INVALID_NAME },
        { "1.0.0.0/1",               L"1.0.0.0/1",               ERROR_INVALID_NAME },
        { "0.0.0.0/8",               L"0.0.0.0/8",               ERROR_INVALID_NAME },
        { "0.0.0.0/32",              L"0.0.0.0/32",              ERROR_INVALID_NAME },
        { "255.255.255.0/24",        L"255.255.255.0/24",        ERROR_INVALID_NAME },
        { "128.0.0.0/1",             L"128.0.0.0/1",             ERROR_INVALID_NAME },
        { "255.255.255.255/32",      L"255.255.255.255/32",      ERROR_INVALID_NAME },
        { "10.0.0.0:80/8",           L"10.0.0.0:80/8",           ERROR_INVALID_NAME },
        /* Valid IPv6 */
        { "2001:db8::/32",           L"2001:db8::/32",           ERROR_SUCCESS },
        { "2001:db8::/48",           L"2001:db8::/48",           ERROR_SUCCESS },
        { "::/64",                   L"::/64",                   ERROR_SUCCESS },
        { "::/128",                  L"::/128",                  ERROR_SUCCESS },
        { "ffff::/16",               L"ffff::/16",               ERROR_SUCCESS },
        { "fe80::/10",               L"fe80::/10",               ERROR_SUCCESS },
        { "2001:db8::1/128",         L"2001:db8::1/128",         ERROR_SUCCESS },
        /* Invalid IPv6 */
        { "2001:db8::/0",            L"2001:db8::/0",            ERROR_INVALID_NAME },
        { "2001:db8::/129",          L"2001:db8::/129",          ERROR_INVALID_NAME },
        { "2001:0db8::/32",          L"2001:0db8::/32",          ERROR_INVALID_NAME },
        { "2001:db8:0:0::/32",       L"2001:db8:0:0::/32",       ERROR_INVALID_NAME },
        { "2001:db8::1/64",          L"2001:db8::1/64",          ERROR_INVALID_NAME },
        { "2001:db8::8000:0:0:0/64", L"2001:db8::8000:0:0:0/64", ERROR_INVALID_NAME },
        { "fe80::%1/64",             L"fe80::%1/64",             ERROR_INVALID_NAME },
    };
    DWORD i, rc;

    for (i = 0; i < ARRAY_SIZE(cases); i++)
    {
        rc = DsValidateSubnetNameW(cases[i].subnetW);
        ok(rc == cases[i].expected, "W[%lu] %s: expected %lu, got %lu\n",
           i, wine_dbgstr_w(cases[i].subnetW), cases[i].expected, rc);

        rc = DsValidateSubnetNameA(cases[i].subnetA);
        ok(rc == cases[i].expected, "A[%lu] %s: expected %lu, got %lu\n",
           i, wine_dbgstr_a(cases[i].subnetA), cases[i].expected, rc);
    }
}

static void test_validate_subnet_name(void)
{
    WSADATA wsa;
    /* Before WSAStartup */
    run_subnet_matrix();
    /* After WSAStartup */
    ok(WSAStartup(MAKEWORD(2, 2), &wsa) == 0, "WSAStartup failed\n");
    run_subnet_matrix();
    WSACleanup();
}

static void test_dc_name_flags_and_workgroup(void)
{
    PDOMAIN_CONTROLLER_INFOW infoW = (PDOMAIN_CONTROLLER_INFOW)0xdeadbeef;
    PDOMAIN_CONTROLLER_INFOA infoA = (PDOMAIN_CONTROLLER_INFOA)0xdeadbeef;
    GUID dummy_guid = { 1, 2, 3, { 4, 5, 6, 7, 8, 9, 10, 11 } };
    DWORD rc;

    /* Standalone workgroup with NULL / empty DomainName -> ERROR_NO_SUCH_DOMAIN */
    rc = DsGetDcNameW(NULL, NULL, NULL, NULL, 0, &infoW);
    ok(rc == ERROR_NO_SUCH_DOMAIN && infoW == NULL, "NULL domain W got %lu info=%p\n", rc, infoW);

    infoA = (PDOMAIN_CONTROLLER_INFOA)0xdeadbeef;
    rc = DsGetDcNameA(NULL, "", NULL, NULL, 0, &infoA);
    ok(rc == ERROR_NO_SUCH_DOMAIN && infoA == NULL, "empty domain A got %lu info=%p\n", rc, infoA);

    /* Flag validation matrix with explicit DomainName */
    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, DS_RETURN_DNS_NAME | DS_RETURN_FLAT_NAME, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "RETURN DNS+FLAT got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, DS_IS_FLAT_NAME | DS_IS_DNS_NAME, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "IS FLAT+DNS got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, 0x00000002, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "unknown bit 0x2 got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, 0x04000000, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "unknown bit 0x04000000 got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, DS_GC_SERVER_REQUIRED | DS_PDC_REQUIRED, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "GC+PDC got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL,
                      DS_DIRECTORY_SERVICE_REQUIRED | DS_DIRECTORY_SERVICE_6_REQUIRED, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "DS+DS6 got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, DS_KEY_LIST_SUPPORT_REQUIRED, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "KEY_LIST without KDC got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, L"MySite", DS_TRY_NEXTCLOSEST_SITE, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "Site + TRY_NEXTCLOSEST got %lu\n", rc);

    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL,
                      DS_GOOD_TIMESERV_PREFERRED | DS_PDC_REQUIRED, &infoW);
    ok(rc == ERROR_INVALID_FLAGS, "GOOD_TIMESERV+PDC got %lu\n", rc);

    /* GC with GUID or AccountName -> ERROR_INVALID_PARAMETER */
    rc = DsGetDcNameW(NULL, L"example.invalid", &dummy_guid, NULL, DS_GC_SERVER_REQUIRED, &infoW);
    ok(rc == ERROR_INVALID_PARAMETER, "GC+GUID got %lu\n", rc);

    rc = DsGetDcNameWithAccountW(NULL, L"user1", 0, L"example.invalid", NULL, NULL,
                                 DS_GC_SERVER_REQUIRED, &infoW);
    ok(rc == ERROR_INVALID_PARAMETER, "GC+AccountName W got %lu\n", rc);

    rc = DsGetDcNameWithAccountA(NULL, "user1", 0, "example.invalid", NULL, NULL,
                                 DS_GC_SERVER_REQUIRED, &infoA);
    ok(rc == ERROR_INVALID_PARAMETER, "GC+AccountName A got %lu\n", rc);

    /* Invalid domain syntax -> ERROR_INVALID_DOMAINNAME */
    rc = DsGetDcNameW(NULL, L"bad domain name!!!", NULL, NULL, 0, &infoW);
    ok(rc == ERROR_INVALID_DOMAINNAME, "bad domain W got %lu\n", rc);

    rc = DsGetDcNameA(NULL, "bad domain name!!!", NULL, NULL, 0, &infoA);
    ok(rc == ERROR_INVALID_DOMAINNAME, "bad domain A got %lu\n", rc);

    /* Valid nonexistent domain -> ERROR_NO_SUCH_DOMAIN */
    rc = DsGetDcNameW(NULL, L"example.invalid", NULL, NULL, 0, &infoW);
    ok(rc == ERROR_NO_SUCH_DOMAIN, "nonexistent domain W got %lu\n", rc);

    rc = DsGetDcNameA(NULL, "example.invalid", NULL, NULL, 0, &infoA);
    ok(rc == ERROR_NO_SUCH_DOMAIN, "nonexistent domain A got %lu\n", rc);
}

static void test_dc_open_next_close(void)
{
    HANDLE ctx = NULL;
    ULONG addr_cnt = 99;
    LPSOCKET_ADDRESS addrs = (LPSOCKET_ADDRESS)0xdeadbeef;
    LPWSTR hostW = (LPWSTR)0xdeadbeef;
    LPSTR hostA = (LPSTR)0xdeadbeef;
    DWORD rc;

    rc = DsGetDcOpenW(NULL, 0, NULL, NULL, NULL, 0, &ctx);
    ok(rc == ERROR_INVALID_PARAMETER, "NULL DnsName got %lu\n", rc);
    rc = DsGetDcOpenW(L"", 0, NULL, NULL, NULL, 0, &ctx);
    ok(rc == ERROR_INVALID_PARAMETER, "empty DnsName got %lu\n", rc);
    rc = DsGetDcOpenW(L"nonexistent.invalid", 0, NULL, NULL, NULL, 0, NULL);
    ok(rc == ERROR_INVALID_PARAMETER, "NULL ctx got %lu\n", rc);
    rc = DsGetDcOpenW(L"nonexistent.invalid", 0x4, NULL, NULL, NULL, 0, &ctx);
    ok(rc == ERROR_INVALID_FLAGS, "bad OptionFlags got %lu\n", rc);
    rc = DsGetDcOpenW(L"nonexistent.invalid", 0, NULL, NULL, NULL, 0x2, &ctx);
    ok(rc == ERROR_INVALID_FLAGS, "bad DcFlags got %lu\n", rc);
    rc = DsGetDcOpenW(L"nonexistent.invalid", 0, NULL, NULL, NULL,
                      DS_GC_SERVER_REQUIRED | DS_KDC_REQUIRED, &ctx);
    ok(rc == ERROR_INVALID_FLAGS, "GC+KDC got %lu\n", rc);

    /* Valid open/next/close W */
    rc = DsGetDcOpenW(L"nonexistent.invalid", 0, NULL, NULL, NULL, 0, &ctx);
    ok(rc == ERROR_SUCCESS && ctx != NULL, "DsGetDcOpenW got %lu ctx=%p\n", rc, ctx);
    if (ctx)
    {
        rc = DsGetDcNextW(ctx, &addr_cnt, &addrs, &hostW);
        ok(rc == ERROR_NO_MORE_ITEMS && addr_cnt == 0 && addrs == NULL && hostW == NULL,
           "DsGetDcNextW got %lu\n", rc);
        DsGetDcCloseW(ctx);
    }

    /* DS_NOTIFY_AFTER_SITE_RECORDS -> ERROR_FILEMARK_DETECTED then ERROR_NO_MORE_ITEMS */
    ctx = NULL;
    rc = DsGetDcOpenA("nonexistent.invalid", DS_NOTIFY_AFTER_SITE_RECORDS, "SiteA", NULL, NULL, 0, &ctx);
    ok(rc == ERROR_SUCCESS && ctx != NULL, "DsGetDcOpenA site got %lu\n", rc);
    if (ctx)
    {
        rc = DsGetDcNextA(ctx, &addr_cnt, &addrs, &hostA);
        ok(rc == ERROR_FILEMARK_DETECTED, "expected ERROR_FILEMARK_DETECTED, got %lu\n", rc);
        rc = DsGetDcNextA(ctx, &addr_cnt, &addrs, &hostA);
        ok(rc == ERROR_NO_MORE_ITEMS, "expected ERROR_NO_MORE_ITEMS, got %lu\n", rc);
        DsGetDcCloseW(ctx);
    }

    /* DsGetDcCloseW(NULL) is safe */
    DsGetDcCloseW(NULL);
}

static void test_site_and_trusts(void)
{
    LPWSTR siteW = (LPWSTR)0xdeadbeef;
    LPSTR siteA = (LPSTR)0xdeadbeef;
    LPWSTR *sitesW = (LPWSTR *)0xdeadbeef, *subnetsW = (LPWSTR *)0xdeadbeef;
    LPSTR *sitesA = (LPSTR *)0xdeadbeef, *subnetsA = (LPSTR *)0xdeadbeef;
    PDS_DOMAIN_TRUSTSW domsW = (PDS_DOMAIN_TRUSTSW)0xdeadbeef;
    PDS_DOMAIN_TRUSTSA domsA = (PDS_DOMAIN_TRUSTSA)0xdeadbeef;
    ULONG cnt = 99;
    DWORD rc;

    rc = DsGetSiteNameW(NULL, &siteW);
    ok(rc == ERROR_NO_SITENAME && siteW == NULL, "DsGetSiteNameW got %lu site=%p\n", rc, siteW);
    rc = DsGetSiteNameA(NULL, &siteA);
    ok(rc == ERROR_NO_SITENAME && siteA == NULL, "DsGetSiteNameA got %lu site=%p\n", rc, siteA);

    rc = DsAddressToSiteNamesW(NULL, 0, NULL, &sitesW);
    ok(rc == ERROR_INVALID_PARAMETER && sitesW == NULL, "AddrToSite W got %lu\n", rc);
    rc = DsAddressToSiteNamesA(NULL, 0, NULL, &sitesA);
    ok(rc == ERROR_INVALID_PARAMETER && sitesA == NULL, "AddrToSite A got %lu\n", rc);
    rc = DsAddressToSiteNamesExW(NULL, 0, NULL, &sitesW, &subnetsW);
    ok(rc == ERROR_INVALID_PARAMETER && sitesW == NULL && subnetsW == NULL, "AddrToSiteEx W got %lu\n", rc);
    rc = DsAddressToSiteNamesExA(NULL, 0, NULL, &sitesA, &subnetsA);
    ok(rc == ERROR_INVALID_PARAMETER && sitesA == NULL && subnetsA == NULL, "AddrToSiteEx A got %lu\n", rc);

    rc = DsGetDcSiteCoverageW(NULL, &cnt, &sitesW);
    ok(rc == ERROR_NO_SUCH_DOMAIN && cnt == 0 && sitesW == NULL, "SiteCoverage W got %lu\n", rc);
    rc = DsGetDcSiteCoverageA(NULL, &cnt, &sitesA);
    ok(rc == ERROR_NO_SUCH_DOMAIN && cnt == 0 && sitesA == NULL, "SiteCoverage A got %lu\n", rc);

    rc = DsEnumerateDomainTrustsW(NULL, 0, &domsW, &cnt);
    ok(rc == ERROR_INVALID_FLAGS && domsW == NULL && cnt == 0, "Trusts flags=0 W got %lu\n", rc);
    rc = DsEnumerateDomainTrustsA(NULL, 0x40, &domsA, &cnt);
    ok(rc == ERROR_INVALID_FLAGS && domsA == NULL && cnt == 0, "Trusts flags=0x40 A got %lu\n", rc);

    rc = DsDeregisterDnsHostRecordsW(NULL, NULL, NULL, NULL, NULL);
    ok(rc == ERROR_INVALID_PARAMETER, "Deregister W NULL host got %lu\n", rc);
    rc = DsDeregisterDnsHostRecordsA(NULL, NULL, NULL, NULL, NULL);
    ok(rc == ERROR_INVALID_PARAMETER, "Deregister A NULL host got %lu\n", rc);
}

static void init_lsa_str(LSA_UNICODE_STRING *u, const WCHAR *s)
{
    u->Length = (USHORT)(wcslen(s) * sizeof(WCHAR));
    u->MaximumLength = u->Length + sizeof(WCHAR);
    u->Buffer = (PWSTR)s;
}

static void test_merge_forest_trust(void)
{
    LSA_FOREST_TRUST_INFORMATION new_info, old_info;
    PLSA_FOREST_TRUST_INFORMATION merged = NULL;
    LSA_FOREST_TRUST_RECORD new_tln, new_dom, old_tln, old_ex, old_dom;
    PLSA_FOREST_TRUST_RECORD new_entries[2], old_entries[3];
    SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    BYTE sid_buf[SECURITY_MAX_SID_SIZE];
    PSID dom_sid = (PSID)sid_buf;
    DWORD rc;

    rc = DsMergeForestTrustInformationW(L"corp.example.com", NULL, NULL, &merged);
    ok(rc == ERROR_INVALID_PARAMETER && merged == NULL, "NULL new info got %lu\n", rc);

    InitializeSid(dom_sid, &nt_auth, 4);
    *GetSidSubAuthority(dom_sid, 0) = 21;
    *GetSidSubAuthority(dom_sid, 1) = 111;
    *GetSidSubAuthority(dom_sid, 2) = 222;
    *GetSidSubAuthority(dom_sid, 3) = 333;

    memset(&new_tln, 0, sizeof(new_tln));
    new_tln.ForestTrustType = ForestTrustTopLevelName;
    init_lsa_str(&new_tln.ForestTrustData.TopLevelName, L"example.com");

    memset(&new_dom, 0, sizeof(new_dom));
    new_dom.ForestTrustType = ForestTrustDomainInfo;
    new_dom.ForestTrustData.DomainInfo.Sid = dom_sid;
    init_lsa_str(&new_dom.ForestTrustData.DomainInfo.DnsName, L"corp.example.com");
    init_lsa_str(&new_dom.ForestTrustData.DomainInfo.NetbiosName, L"CORP");

    new_entries[0] = &new_tln;
    new_entries[1] = &new_dom;
    new_info.RecordCount = 2;
    new_info.Entries = new_entries;

    /* Domain not covered by TLN -> ERROR_INVALID_PARAMETER */
    rc = DsMergeForestTrustInformationW(L"other.org", &new_info, NULL, &merged);
    ok(rc == ERROR_INVALID_PARAMETER, "uncovered domain got %lu\n", rc);

    /* Merge with Old containing TLNEx and admin-disabled domain flag */
    memset(&old_tln, 0, sizeof(old_tln));
    old_tln.ForestTrustType = ForestTrustTopLevelName;
    old_tln.Flags = LSA_TLN_DISABLED_ADMIN;
    init_lsa_str(&old_tln.ForestTrustData.TopLevelName, L"example.com");

    memset(&old_ex, 0, sizeof(old_ex));
    old_ex.ForestTrustType = ForestTrustTopLevelNameEx;
    init_lsa_str(&old_ex.ForestTrustData.TopLevelName, L"excluded.example.com");

    memset(&old_dom, 0, sizeof(old_dom));
    old_dom.ForestTrustType = ForestTrustDomainInfo;
    old_dom.Flags = LSA_SID_DISABLED_ADMIN;
    old_dom.ForestTrustData.DomainInfo.Sid = dom_sid;
    init_lsa_str(&old_dom.ForestTrustData.DomainInfo.DnsName, L"corp.example.com");
    init_lsa_str(&old_dom.ForestTrustData.DomainInfo.NetbiosName, L"CORP");

    old_entries[0] = &old_tln;
    old_entries[1] = &old_ex;
    old_entries[2] = &old_dom;
    old_info.RecordCount = 3;
    old_info.Entries = old_entries;

    rc = DsMergeForestTrustInformationW(L"corp.example.com", &new_info, &old_info, &merged);
    ok(rc == ERROR_SUCCESS && merged != NULL, "merge got %lu merged=%p\n", rc, merged);
    if (rc == ERROR_SUCCESS && merged)
    {
        ok(merged->RecordCount == 3, "expected 3 merged records, got %lu\n", merged->RecordCount);
        ok(merged->Entries[0]->ForestTrustType == ForestTrustTopLevelName &&
           (merged->Entries[0]->Flags & LSA_TLN_DISABLED_ADMIN),
           "TLN flags not preserved: 0x%lx\n", merged->Entries[0]->Flags);
        ok(merged->Entries[1]->ForestTrustType == ForestTrustTopLevelNameEx,
           "TLNEx not preserved\n");
        ok(merged->Entries[2]->ForestTrustType == ForestTrustDomainInfo &&
           (merged->Entries[2]->Flags & LSA_SID_DISABLED_ADMIN) &&
           EqualSid(merged->Entries[2]->ForestTrustData.DomainInfo.Sid, dom_sid),
           "DomainInfo merge mismatch\n");
        ok(NetApiBufferFree(merged) == NERR_Success, "NetApiBufferFree(merged) failed\n");
    }
}

static void test_netlogon_service_binding_and_authz(void)
{
    HMODULE hlogon = GetModuleHandleA("logoncli.dll");
    NTSTATUS (WINAPI *pNetEnumerateServiceAccounts)(LPWSTR, DWORD, DWORD *, LPWSTR **);
    NTSTATUS (WINAPI *pNetQueryServiceAccount)(LPWSTR, LPWSTR, DWORD, PBYTE *);
    NTSTATUS (WINAPI *pNetIsServiceAccount)(LPWSTR, LPWSTR, BOOL *);
    NTSTATUS (WINAPI *pNetIsServiceAccount2)(LPWSTR, LPWSTR, BOOL *, DWORD *);
    NTSTATUS (WINAPI *pNlBindingAddServerToCache)(LPWSTR, DWORD);
    NTSTATUS (WINAPI *pNlBindingRemoveServerFromCache)(LPWSTR, DWORD);
    NTSTATUS (WINAPI *pNlBindingSetAuthInfo)(LPWSTR, LPWSTR, DWORD, PVOID, LPWSTR);
    void (WINAPI *pNlSetDsIsCloningPDC)(BOOLEAN);
    NTSTATUS (WINAPI *pI_NetAccountDeltas)(LPWSTR, LPWSTR, PVOID, PVOID, PVOID, ULONG, ULONG, ULONG, PVOID, PVOID, PVOID, PVOID);
    NTSTATUS (WINAPI *pI_NetAccountSync)(LPWSTR, LPWSTR, PVOID, PVOID, PVOID, ULONG, ULONG, PVOID, PVOID, PVOID, PVOID, PVOID);
    NTSTATUS (WINAPI *pI_NetDatabaseDeltas)(LPWSTR, LPWSTR, PVOID, PVOID, ULONG, PVOID, ULONG, PVOID);
    NTSTATUS (WINAPI *pI_NetDatabaseRedo)(LPWSTR, LPWSTR, PVOID, PVOID, PVOID, ULONG, PVOID);
    NTSTATUS (WINAPI *pI_NetDatabaseSync)(LPWSTR, LPWSTR, PVOID, PVOID, ULONG, PVOID, ULONG, PVOID);
    NTSTATUS (WINAPI *pI_NetDatabaseSync2)(LPWSTR, LPWSTR, PVOID, PVOID, ULONG, ULONG, PVOID, ULONG, PVOID);
    DWORD (WINAPI *pAuthzrExtInitializeCompoundContext)(HANDLE, HANDLE, HANDLE *);
    DWORD (WINAPI *pAuthzrExtFreeContext)(HANDLE *);
    BOOL (WINAPI *pAuthzrExtFreeResourceManager)(PVOID);
    LPBYTE buf = (LPBYTE)0xdeadbeef;
    NTSTATUS st;
    DWORD rc;
    BOOL is_svc = TRUE;
    DWORD acct_type = 99;
    HANDLE ctx = NULL, hsame = (HANDLE)0x1234;
    PVOID null_binding = NULL;

    /* NetGetDCName & NetGetAnyDCName */
    rc = NetGetDCName(NULL, NULL, &buf);
    ok(rc == NERR_DCNotFound && buf == NULL, "NetGetDCName got %lu buf=%p\n", rc, buf);

    buf = (LPBYTE)0xdeadbeef;
    rc = NetGetAnyDCName(NULL, NULL, &buf);
    ok(rc == NERR_DCNotFound && buf == NULL, "NetGetAnyDCName got %lu buf=%p\n", rc, buf);

    /* Managed Service Accounts */
    pNetEnumerateServiceAccounts = (void *)GetProcAddress(hlogon, "NetEnumerateServiceAccounts");
    pNetQueryServiceAccount = (void *)GetProcAddress(hlogon, "NetQueryServiceAccount");
    pNetIsServiceAccount = (void *)GetProcAddress(hlogon, "NetIsServiceAccount");
    pNetIsServiceAccount2 = (void *)GetProcAddress(hlogon, "NetIsServiceAccount2");

    st = pNetEnumerateServiceAccounts(NULL, 0, NULL, NULL);
    ok(st == STATUS_INVALID_PARAMETER, "EnumSvcAccts NULL got 0x%lx\n", st);
    st = pNetQueryServiceAccount(NULL, (LPWSTR)L"svc", 0, NULL);
    ok(st == STATUS_INVALID_PARAMETER, "QuerySvcAcct NULL got 0x%lx\n", st);
    st = pNetIsServiceAccount(NULL, (LPWSTR)L"svc", &is_svc);
    ok(st == STATUS_NO_SUCH_DOMAIN && !is_svc, "IsSvcAcct got 0x%lx is_svc=%d\n", st, is_svc);
    st = pNetIsServiceAccount2(NULL, (LPWSTR)L"svc", &is_svc, &acct_type);
    ok(st == STATUS_NO_SUCH_DOMAIN && !is_svc && acct_type == 0, "IsSvcAcct2 got 0x%lx\n", st);

    /* Obsolete replication APIs (verifies exact i386 stack purge for 7..12 arg functions!) */
    pI_NetAccountDeltas = (void *)GetProcAddress(hlogon, "I_NetAccountDeltas");
    pI_NetAccountSync = (void *)GetProcAddress(hlogon, "I_NetAccountSync");
    pI_NetDatabaseDeltas = (void *)GetProcAddress(hlogon, "I_NetDatabaseDeltas");
    pI_NetDatabaseRedo = (void *)GetProcAddress(hlogon, "I_NetDatabaseRedo");
    pI_NetDatabaseSync = (void *)GetProcAddress(hlogon, "I_NetDatabaseSync");
    pI_NetDatabaseSync2 = (void *)GetProcAddress(hlogon, "I_NetDatabaseSync2");

    ok(pI_NetAccountDeltas(NULL, NULL, NULL, NULL, NULL, 0, 0, 0, NULL, NULL, NULL, NULL) == STATUS_NOT_SUPPORTED,
       "I_NetAccountDeltas\n");
    ok(pI_NetAccountSync(NULL, NULL, NULL, NULL, NULL, 0, 0, NULL, NULL, NULL, NULL, NULL) == STATUS_NOT_SUPPORTED,
       "I_NetAccountSync\n");
    ok(pI_NetDatabaseDeltas(NULL, NULL, NULL, NULL, 0, NULL, 0, NULL) == STATUS_NOT_SUPPORTED,
       "I_NetDatabaseDeltas\n");
    ok(pI_NetDatabaseRedo(NULL, NULL, NULL, NULL, NULL, 0, NULL) == STATUS_NOT_SUPPORTED,
       "I_NetDatabaseRedo\n");
    ok(pI_NetDatabaseSync(NULL, NULL, NULL, NULL, 0, NULL, 0, NULL) == STATUS_NOT_SUPPORTED,
       "I_NetDatabaseSync\n");
    ok(pI_NetDatabaseSync2(NULL, NULL, NULL, NULL, 0, 0, NULL, 0, NULL) == STATUS_NOT_SUPPORTED,
       "I_NetDatabaseSync2\n");

    /* NlBinding cache round-trip (verifies 2-arg NlBindingRemoveServerFromCache@8!) */
    pNlBindingAddServerToCache = (void *)GetProcAddress(hlogon, "NlBindingAddServerToCache");
    pNlBindingRemoveServerFromCache = (void *)GetProcAddress(hlogon, "NlBindingRemoveServerFromCache");
    pNlBindingSetAuthInfo = (void *)GetProcAddress(hlogon, "NlBindingSetAuthInfo");
    pNlSetDsIsCloningPDC = (void *)GetProcAddress(hlogon, "NlSetDsIsCloningPDC");

    st = pNlBindingSetAuthInfo((LPWSTR)L"\\\\DC01", (LPWSTR)L"DOM", 0, NULL, NULL);
    ok(st == RPC_NT_INVALID_BINDING, "uncached SetAuthInfo got 0x%lx\n", st);

    st = pNlBindingAddServerToCache((LPWSTR)L"\\\\DC01", 1);
    ok(st == STATUS_SUCCESS, "AddServerToCache got 0x%lx\n", st);

    st = pNlBindingSetAuthInfo((LPWSTR)L"DC01", (LPWSTR)L"DOM", 1, NULL, (LPWSTR)L"host/dc01");
    ok(st == STATUS_SUCCESS, "cached SetAuthInfo got 0x%lx\n", st);

    st = pNlBindingRemoveServerFromCache((LPWSTR)L"\\\\DC01", 0);
    ok(st == STATUS_SUCCESS, "RemoveServerFromCache got 0x%lx\n", st);

    st = pNlBindingSetAuthInfo((LPWSTR)L"DC01", (LPWSTR)L"DOM", 0, NULL, NULL);
    ok(st == RPC_NT_INVALID_BINDING, "removed SetAuthInfo got 0x%lx\n", st);

    pNlSetDsIsCloningPDC(TRUE);
    pNlSetDsIsCloningPDC(FALSE);

    /* AuthzrExt* */
    pAuthzrExtInitializeCompoundContext = (void *)GetProcAddress(hlogon, "AuthzrExtInitializeCompoundContext");
    pAuthzrExtFreeContext = (void *)GetProcAddress(hlogon, "AuthzrExtFreeContext");
    pAuthzrExtFreeResourceManager = (void *)GetProcAddress(hlogon, "AuthzrExtFreeResourceManager");

    rc = pAuthzrExtInitializeCompoundContext(hsame, hsame, &ctx);
    ok(rc == ERROR_INVALID_PARAMETER && ctx == NULL, "same handles compound got %lu\n", rc);

    ctx = NULL;
    ok(pAuthzrExtFreeContext(&ctx) == ERROR_SUCCESS, "FreeContext(NULL) failed\n");
    ok(pAuthzrExtFreeResourceManager(&null_binding) == TRUE, "FreeResourceManager failed\n");
}

START_TEST(logoncli)
{
    test_exports_forwarding_and_apiset();
    test_validate_subnet_name();
    test_dc_name_flags_and_workgroup();
    test_dc_open_next_close();
    test_site_and_trusts();
    test_merge_forest_trust();
    test_netlogon_service_binding_and_authz();
}
