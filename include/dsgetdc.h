/*
 * Copyright (C) 2006 Robert Reif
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

#ifndef __WINE_DSGETDC_H
#define __WINE_DSGETDC_H

#ifdef __cplusplus
extern "C" {
#endif

#define DS_INET_ADDRESS                 1
#define DS_NETBIOS_ADDRESS              2

#define DS_DNS_CONTROLLER_FLAG          0x20000000
#define DS_DNS_DOMAIN_FLAG              0x40000000
#define DS_DNS_FOREST_FLAG              0x80000000

#define DS_FORCE_REDISCOVERY            0x00000001
#define DS_DIRECTORY_SERVICE_REQUIRED   0x00000010
#define DS_DIRECTORY_SERVICE_PREFERRED  0x00000020
#define DS_GC_SERVER_REQUIRED           0x00000040
#define DS_PDC_REQUIRED                 0x00000080
#define DS_BACKGROUND_ONLY              0x00000100
#define DS_IP_REQUIRED                  0x00000200
#define DS_KDC_REQUIRED                 0x00000400
#define DS_TIMESERV_REQUIRED            0x00000800
#define DS_WRITABLE_REQUIRED            0x00001000
#define DS_GOOD_TIMESERV_PREFERRED      0x00002000
#define DS_AVOID_SELF                   0x00004000
#define DS_ONLY_LDAP_NEEDED             0x00008000

#define DS_IS_FLAT_NAME                 0x00010000
#define DS_IS_DNS_NAME                  0x00020000
#define DS_TRY_NEXTCLOSEST_SITE         0x00040000
#define DS_DIRECTORY_SERVICE_6_REQUIRED 0x00080000
#define DS_WEB_SERVICE_REQUIRED         0x00100000
#define DS_DIRECTORY_SERVICE_8_REQUIRED 0x00200000
#define DS_DIRECTORY_SERVICE_9_REQUIRED 0x00400000
#define DS_DIRECTORY_SERVICE_10_REQUIRED 0x00800000
#define DS_KEY_LIST_SUPPORT_REQUIRED    0x01000000
#define DS_DIRECTORY_SERVICE_13_REQUIRED 0x02000000

#define DS_RETURN_DNS_NAME              0x40000000
#define DS_RETURN_FLAT_NAME             0x80000000

#define DSGETDC_VALID_FLAGS ( \
    DS_FORCE_REDISCOVERY | \
    DS_DIRECTORY_SERVICE_REQUIRED | \
    DS_DIRECTORY_SERVICE_PREFERRED | \
    DS_GC_SERVER_REQUIRED | \
    DS_PDC_REQUIRED | \
    DS_BACKGROUND_ONLY | \
    DS_IP_REQUIRED | \
    DS_KDC_REQUIRED | \
    DS_TIMESERV_REQUIRED | \
    DS_WRITABLE_REQUIRED | \
    DS_GOOD_TIMESERV_PREFERRED | \
    DS_AVOID_SELF | \
    DS_ONLY_LDAP_NEEDED | \
    DS_IS_FLAT_NAME | \
    DS_IS_DNS_NAME | \
    DS_TRY_NEXTCLOSEST_SITE | \
    DS_DIRECTORY_SERVICE_6_REQUIRED | \
    DS_WEB_SERVICE_REQUIRED | \
    DS_DIRECTORY_SERVICE_8_REQUIRED | \
    DS_DIRECTORY_SERVICE_9_REQUIRED | \
    DS_DIRECTORY_SERVICE_10_REQUIRED | \
    DS_KEY_LIST_SUPPORT_REQUIRED | \
    DS_DIRECTORY_SERVICE_13_REQUIRED | \
    DS_RETURN_FLAT_NAME | \
    DS_RETURN_DNS_NAME )

#define DS_ONLY_DO_SITE_NAME            0x01
#define DS_NOTIFY_AFTER_SITE_RECORDS    0x02

#define DS_DOMAIN_IN_FOREST             0x0001
#define DS_DOMAIN_DIRECT_OUTBOUND       0x0002
#define DS_DOMAIN_TREE_ROOT             0x0004
#define DS_DOMAIN_PRIMARY               0x0008
#define DS_DOMAIN_NATIVE_MODE           0x0010
#define DS_DOMAIN_DIRECT_INBOUND        0x0020
#define DS_DOMAIN_VALID_FLAGS ( \
    DS_DOMAIN_IN_FOREST | \
    DS_DOMAIN_DIRECT_OUTBOUND | \
    DS_DOMAIN_TREE_ROOT | \
    DS_DOMAIN_PRIMARY | \
    DS_DOMAIN_NATIVE_MODE | \
    DS_DOMAIN_DIRECT_INBOUND )

#define DS_GFTI_UPDATE_TDO              0x1
#define DS_GFTI_VALID_FLAGS             0x1

typedef struct _DOMAIN_CONTROLLER_INFOA {
    LPSTR DomainControllerName;
    LPSTR DomainControllerAddress;
    ULONG DomainControllerAddressType;
    GUID DomainGuid;
    LPSTR DomainName;
    LPSTR DnsForestName;
    ULONG Flags;
    LPSTR DcSiteName;
    LPSTR ClientSiteName;
} DOMAIN_CONTROLLER_INFOA, *PDOMAIN_CONTROLLER_INFOA;

typedef struct _DOMAIN_CONTROLLER_INFOW {
    LPWSTR DomainControllerName;
    LPWSTR DomainControllerAddress;
    ULONG DomainControllerAddressType;
    GUID DomainGuid;
    LPWSTR DomainName;
    LPWSTR DnsForestName;
    ULONG Flags;
    LPWSTR DcSiteName;
    LPWSTR ClientSiteName;
} DOMAIN_CONTROLLER_INFOW, *PDOMAIN_CONTROLLER_INFOW;

typedef struct _DS_DOMAIN_TRUSTSA {
    LPSTR NetbiosDomainName;
    LPSTR DnsDomainName;
    ULONG Flags;
    ULONG ParentIndex;
    ULONG TrustType;
    ULONG TrustAttributes;
    PSID DomainSid;
    GUID DomainGuid;
} DS_DOMAIN_TRUSTSA, *PDS_DOMAIN_TRUSTSA;

typedef struct _DS_DOMAIN_TRUSTSW {
    LPWSTR NetbiosDomainName;
    LPWSTR DnsDomainName;
    ULONG Flags;
    ULONG ParentIndex;
    ULONG TrustType;
    ULONG TrustAttributes;
    PSID DomainSid;
    GUID DomainGuid;
} DS_DOMAIN_TRUSTSW, *PDS_DOMAIN_TRUSTSW;

DECL_WINELIB_TYPE_AW(DOMAIN_CONTROLLER_INFO)
DECL_WINELIB_TYPE_AW(DS_DOMAIN_TRUSTS)

#ifdef _NTSECAPI_
#ifndef LSA_TLN_DISABLED_NEW
#define LSA_TLN_DISABLED_NEW            0x00000001
#define LSA_TLN_DISABLED_ADMIN          0x00000002
#define LSA_TLN_DISABLED_CONFLICT       0x00000004
#define LSA_SID_DISABLED_ADMIN          0x00000001
#define LSA_SID_DISABLED_CONFLICT       0x00000002
#define LSA_NB_DISABLED_ADMIN           0x00000004
#define LSA_NB_DISABLED_CONFLICT        0x00000008

typedef enum _LSA_FOREST_TRUST_RECORD_TYPE {
    ForestTrustTopLevelName = 0,
    ForestTrustTopLevelNameEx,
    ForestTrustDomainInfo,
    ForestTrustRecordTypeLast = ForestTrustDomainInfo
} LSA_FOREST_TRUST_RECORD_TYPE;

typedef struct _LSA_FOREST_TRUST_BINARY_DATA {
    ULONG Length;
    PUCHAR Buffer;
} LSA_FOREST_TRUST_BINARY_DATA, *PLSA_FOREST_TRUST_BINARY_DATA;

typedef struct _LSA_FOREST_TRUST_DOMAIN_INFO {
    PSID Sid;
    LSA_UNICODE_STRING DnsName;
    LSA_UNICODE_STRING NetbiosName;
} LSA_FOREST_TRUST_DOMAIN_INFO, *PLSA_FOREST_TRUST_DOMAIN_INFO;

typedef struct _LSA_FOREST_TRUST_RECORD {
    ULONG Flags;
    LSA_FOREST_TRUST_RECORD_TYPE ForestTrustType;
    LARGE_INTEGER Time;
    union {
        LSA_UNICODE_STRING TopLevelName;
        LSA_FOREST_TRUST_DOMAIN_INFO DomainInfo;
        LSA_FOREST_TRUST_BINARY_DATA Data;
    } ForestTrustData;
} LSA_FOREST_TRUST_RECORD, *PLSA_FOREST_TRUST_RECORD;

typedef struct _LSA_FOREST_TRUST_INFORMATION {
    ULONG RecordCount;
    PLSA_FOREST_TRUST_RECORD *Entries;
} LSA_FOREST_TRUST_INFORMATION, *PLSA_FOREST_TRUST_INFORMATION;
#endif
#endif

struct _SOCKET_ADDRESS;

DWORD WINAPI DsGetDcNameA(LPCSTR,LPCSTR,GUID*,LPCSTR,ULONG,PDOMAIN_CONTROLLER_INFOA*);
DWORD WINAPI DsGetDcNameW(LPCWSTR,LPCWSTR,GUID*,LPCWSTR,ULONG,PDOMAIN_CONTROLLER_INFOW*);
#define     DsGetDcName WINELIB_NAME_AW(DsGetDcName)

DWORD WINAPI DsGetDcNameWithAccountA(LPCSTR,LPCSTR,ULONG,LPCSTR,GUID*,LPCSTR,ULONG,PDOMAIN_CONTROLLER_INFOA*);
DWORD WINAPI DsGetDcNameWithAccountW(LPCWSTR,LPCWSTR,ULONG,LPCWSTR,GUID*,LPCWSTR,ULONG,PDOMAIN_CONTROLLER_INFOW*);
#define     DsGetDcNameWithAccount WINELIB_NAME_AW(DsGetDcNameWithAccount)

DWORD WINAPI DsGetSiteNameA(LPCSTR ComputerName, LPSTR *SiteName);
DWORD WINAPI DsGetSiteNameW(LPCWSTR ComputerName, LPWSTR *SiteName);
#define     DsGetSiteName WINELIB_NAME_AW(DsGetSiteName)

DWORD WINAPI DsValidateSubnetNameA(LPCSTR SubnetName);
DWORD WINAPI DsValidateSubnetNameW(LPCWSTR SubnetName);
#define     DsValidateSubnetName WINELIB_NAME_AW(DsValidateSubnetName)

DWORD WINAPI DsGetDcOpenA(LPCSTR,ULONG,LPCSTR,GUID*,LPCSTR,ULONG,PHANDLE);
DWORD WINAPI DsGetDcOpenW(LPCWSTR,ULONG,LPCWSTR,GUID*,LPCWSTR,ULONG,PHANDLE);
#define     DsGetDcOpen WINELIB_NAME_AW(DsGetDcOpen)

DWORD WINAPI DsGetDcNextA(HANDLE,PULONG,struct _SOCKET_ADDRESS**,LPSTR*);
DWORD WINAPI DsGetDcNextW(HANDLE,PULONG,struct _SOCKET_ADDRESS**,LPWSTR*);
#define     DsGetDcNext WINELIB_NAME_AW(DsGetDcNext)

void WINAPI DsGetDcCloseW(HANDLE GetDcContextHandle);
#define     DsGetDcClose DsGetDcCloseW

DWORD WINAPI DsAddressToSiteNamesA(LPCSTR,DWORD,struct _SOCKET_ADDRESS*,LPSTR**);
DWORD WINAPI DsAddressToSiteNamesW(LPCWSTR,DWORD,struct _SOCKET_ADDRESS*,LPWSTR**);
#define     DsAddressToSiteNames WINELIB_NAME_AW(DsAddressToSiteNames)

DWORD WINAPI DsAddressToSiteNamesExA(LPCSTR,DWORD,struct _SOCKET_ADDRESS*,LPSTR**,LPSTR**);
DWORD WINAPI DsAddressToSiteNamesExW(LPCWSTR,DWORD,struct _SOCKET_ADDRESS*,LPWSTR**,LPWSTR**);
#define     DsAddressToSiteNamesEx WINELIB_NAME_AW(DsAddressToSiteNamesEx)

DWORD WINAPI DsGetDcSiteCoverageA(LPCSTR,PULONG,LPSTR**);
DWORD WINAPI DsGetDcSiteCoverageW(LPCWSTR,PULONG,LPWSTR**);
#define     DsGetDcSiteCoverage WINELIB_NAME_AW(DsGetDcSiteCoverage)

DWORD WINAPI DsDeregisterDnsHostRecordsA(LPSTR,LPSTR,GUID*,GUID*,LPSTR);
DWORD WINAPI DsDeregisterDnsHostRecordsW(LPWSTR,LPWSTR,GUID*,GUID*,LPWSTR);
#define     DsDeregisterDnsHostRecords WINELIB_NAME_AW(DsDeregisterDnsHostRecords)

DWORD WINAPI DsEnumerateDomainTrustsA(LPSTR, ULONG, PDS_DOMAIN_TRUSTSA*, PULONG);
DWORD WINAPI DsEnumerateDomainTrustsW(LPWSTR, ULONG, PDS_DOMAIN_TRUSTSW*, PULONG);
#define      DsEnumerateDomainTrusts WINELIB_NAME_AW(DsEnumerateDomainTrusts)

#ifdef _NTSECAPI_
DWORD WINAPI DsGetForestTrustInformationW(LPCWSTR,LPCWSTR,DWORD,PLSA_FOREST_TRUST_INFORMATION*);
DWORD WINAPI DsMergeForestTrustInformationW(LPCWSTR,PLSA_FOREST_TRUST_INFORMATION,
                                            PLSA_FOREST_TRUST_INFORMATION,PLSA_FOREST_TRUST_INFORMATION*);
#endif

#ifdef __cplusplus
}
#endif

#endif /* __WINE_DSGETDC_H */
