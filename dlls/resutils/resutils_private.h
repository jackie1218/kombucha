/*
 * Internal definitions for resutils.dll
 *
 * Copyright 2026 Wine Project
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

#ifndef __WINE_RESUTILS_PRIVATE_H
#define __WINE_RESUTILS_PRIVATE_H

#include <stdarg.h>
#include <stddef.h>
#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winsvc.h"
#include "winerror.h"
#include "winternl.h"
#include "clusapi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ==================== Cluster API declarations not in include/clusapi.h ==================== */

#ifndef CLUS_ACCESS_ALL
#define CLUS_ACCESS_ALL 0x00000003
#endif

#ifndef CLUSTER_ENUM_NODE
#define CLUSTER_ENUM_NODE       0x00000001
#define CLUSTER_ENUM_RESTYPE    0x00000002
#define CLUSTER_ENUM_RESOURCE   0x00000004
#define CLUSTER_ENUM_GROUP      0x00000008
#define CLUSTER_ENUM_NETWORK    0x00000010
#define CLUSTER_ENUM_NETINTERFACE 0x00000020
#define CLUSTER_ENUM_ALL        0x0000007f
#endif

#ifndef CLUSTER_RESOURCE_ENUM_DEPENDS
#define CLUSTER_RESOURCE_ENUM_DEPENDS  0x00000001
#define CLUSTER_RESOURCE_ENUM_PROVIDES 0x00000002
#define CLUSTER_RESOURCE_ENUM_NODES    0x00000004
#define CLUSTER_RESOURCE_ENUM_ALL      0x00000007
#endif

/* Cluster control codes */
#ifndef CLUSCTL_RESOURCE_GET_CLASS_INFO
#define CLUSCTL_RESOURCE_GET_CLASS_INFO                 0x01000011
#define CLUSCTL_RESOURCE_GET_RESOURCE_TYPE              0x0100002d
#define CLUSCTL_RESOURCE_GET_ID                         0x01000039
#define CLUSCTL_RESOURCE_GET_NAME                       0x01000029
#define CLUSCTL_RESOURCE_GET_FLAGS                      0x01000009
#define CLUSCTL_RESOURCE_GET_RO_COMMON_PROPERTIES       0x01000051
#define CLUSCTL_RESOURCE_GET_COMMON_PROPERTIES          0x01000055
#define CLUSCTL_RESOURCE_GET_RO_PRIVATE_PROPERTIES      0x01000079
#define CLUSCTL_RESOURCE_GET_PRIVATE_PROPERTIES         0x0100007d
#define CLUSCTL_RESOURCE_STORAGE_GET_DISK_INFO          0x01000191
#define CLUSCTL_GROUP_GET_ID                            0x03000039
#define CLUSCTL_GROUP_GET_FLAGS                         0x03000009
#define CLUSCTL_CLUSTER_GET_COMMON_PROPERTY_FMTS        0x07000051
#endif

#ifndef CLUS_FLAG_CORE
#define CLUS_FLAG_CORE 0x00000001
#endif

#ifndef CLUS_RESCLASS_UNKNOWN
#define CLUS_RESCLASS_UNKNOWN 0
#define CLUS_RESCLASS_STORAGE 1
#define CLUS_RESCLASS_NETWORK 2
#define CLUS_RESCLASS_USER    32768
#endif

#ifndef CLUSREG_SET_VALUE
#define CLUSREG_SET_VALUE 1
#endif

typedef struct _CLUS_RESOURCE_CLASS_INFO
{
    union
    {
        struct
        {
            union
            {
                DWORD dw;
                DWORD rc;
            } u;
            DWORD SubClass;
        } s;
        ULARGE_INTEGER li;
    } u;
} CLUS_RESOURCE_CLASS_INFO, *PCLUS_RESOURCE_CLASS_INFO;

/* Additional clusapi.dll functions exported by Wine's clusapi.spec */
HRESENUM WINAPI ClusterResourceOpenEnum(HRESOURCE hResource, DWORD dwType);
DWORD WINAPI ClusterResourceEnum(HRESENUM hResEnum, DWORD dwIndex, LPDWORD lpdwType,
                                 LPWSTR lpszName, LPDWORD lpcchName);
DWORD WINAPI ClusterResourceCloseEnum(HRESENUM hResEnum);
DWORD WINAPI ClusterResourceControl(HRESOURCE hResource, HNODE hHostNode, DWORD dwControlCode,
                                    LPVOID lpInBuffer, DWORD cbInBufferSize, LPVOID lpOutBuffer,
                                    DWORD cbOutBufferSize, LPDWORD lpcbBytesReturned);
DWORD WINAPI ClusterGroupControl(HGROUP hGroup, HNODE hHostNode, DWORD dwControlCode,
                                 LPVOID lpInBuffer, DWORD cbInBufferSize, LPVOID lpOutBuffer,
                                 DWORD cbOutBufferSize, LPDWORD lpcbBytesReturned);
DWORD WINAPI ClusterControl(HCLUSTER hCluster, HNODE hHostNode, DWORD dwControlCode,
                            LPVOID lpInBuffer, DWORD cbInBufferSize, LPVOID lpOutBuffer,
                            DWORD cbOutBufferSize, LPDWORD lpcbBytesReturned);
HRESOURCE WINAPI OpenClusterResourceEx(HCLUSTER hCluster, LPCWSTR lpszResourceName,
                                       DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess);
HGROUP WINAPI OpenClusterGroupEx(HCLUSTER hCluster, LPCWSTR lpszGroupName,
                                 DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess);
HKEY WINAPI GetClusterGroupKey(HGROUP hGroup, REGSAM samDesired);
HKEY WINAPI GetClusterResourceKey(HRESOURCE hResource, REGSAM samDesired);
BOOL WINAPI GetClusterResourceNetworkName(HRESOURCE hResource, LPWSTR lpBuffer, LPDWORD nSize);
LONG WINAPI ClusterRegEnumKey(HKEY hKey, DWORD dwIndex, LPWSTR lpszName, LPDWORD lpcchName,
                              PFILETIME lpftLastWriteTime);
LONG WINAPI ClusterRegEnumValue(HKEY hKey, DWORD dwIndex, LPWSTR lpszValueName,
                                LPDWORD lpcchValueName, LPDWORD lpdwType, LPBYTE lpData,
                                LPDWORD lpcbData);
LONG WINAPI ClusterRegDeleteKey(HKEY hKey, LPCWSTR lpszSubKey);
LONG WINAPI ClusterRegDeleteValue(HKEY hKey, LPCWSTR lpszValueName);
LONG WINAPI ClusterRegCreateBatch(HKEY hKey, HREGBATCH *pHREGBATCH);
LONG WINAPI ClusterRegBatchAddCommand(HREGBATCH hRegBatch, DWORD dwCommand, LPCWSTR wzName,
                                      DWORD dwOptions, const void *lpData, DWORD cbData);
LONG WINAPI ClusterRegCloseBatch(HREGBATCH hRegBatch, BOOL bCommit, INT *failedCommandNumber);
LONG WINAPI ClusterRegCloseBatchEx(HREGBATCH hRegBatch, DWORD flags, INT *failedCommandNumber);
DWORD WINAPI ClusterSharedVolumeClearBackupState(LPCWSTR lpszVolumeName);
DWORD WINAPI GetClusterSharedVolumeNameForFile(LPCWSTR lpszFileName, LPWSTR lpszVolumePathName,
                                               DWORD cchBufferLength, LPWSTR lpszVolumeName,
                                               DWORD cchVolumeNameBufferLength, LPDWORD lpdwFlags);

/* ==================== Cluster Property List Definitions ==================== */

#define ALIGN_CLUSPROP(count) (((count) + 3) & ~3)

#define CLUSPROP_TYPE_ENDMARK              0x0000
#define CLUSPROP_TYPE_LIST_VALUE           0x0001
#define CLUSPROP_TYPE_RESCLASS             0x0002
#define CLUSPROP_TYPE_NAME                 0x0004
#define CLUSPROP_TYPE_SIGNATURE            0x0005
#define CLUSPROP_TYPE_SCSI_ADDRESS         0x0006
#define CLUSPROP_TYPE_DISK_NUMBER          0x0007
#define CLUSPROP_TYPE_PARTITION_INFO       0x0008
#define CLUSPROP_TYPE_DISK_SERIALNUMBER    0x000a
#define CLUSPROP_TYPE_DISK_GUID            0x000b
#define CLUSPROP_TYPE_DISK_SIZE            0x000c
#define CLUSPROP_TYPE_PARTITION_INFO_EX    0x000d

#define CLUSPROP_FORMAT_UNKNOWN             0x0000
#define CLUSPROP_FORMAT_BINARY              0x0001
#define CLUSPROP_FORMAT_DWORD               0x0002
#define CLUSPROP_FORMAT_SZ                  0x0003
#define CLUSPROP_FORMAT_EXPAND_SZ           0x0004
#define CLUSPROP_FORMAT_MULTI_SZ            0x0005
#define CLUSPROP_FORMAT_ULARGE_INTEGER      0x0006
#define CLUSPROP_FORMAT_LONG                0x0007
#define CLUSPROP_FORMAT_EXPANDED_SZ         0x0008
#define CLUSPROP_FORMAT_SECURITY_DESCRIPTOR 0x0009
#define CLUSPROP_FORMAT_LARGE_INTEGER       0x000a
#define CLUSPROP_FORMAT_WORD                0x000b
#define CLUSPROP_FORMAT_FILETIME            0x000c

#define CLUSPROP_SYNTAX_VALUE(type, format) ((DWORD)(((DWORD)(type) << 16) | (DWORD)(format)))

#define CLUSPROP_SYNTAX_ENDMARK                         CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_ENDMARK, CLUSPROP_FORMAT_UNKNOWN)
#define CLUSPROP_SYNTAX_NAME                            CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_NAME, CLUSPROP_FORMAT_SZ)
#define CLUSPROP_SYNTAX_LIST_VALUE_BINARY               CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_BINARY)
#define CLUSPROP_SYNTAX_LIST_VALUE_DWORD                CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_DWORD)
#define CLUSPROP_SYNTAX_LIST_VALUE_SZ                   CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_SZ)
#define CLUSPROP_SYNTAX_LIST_VALUE_EXPAND_SZ            CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_EXPAND_SZ)
#define CLUSPROP_SYNTAX_LIST_VALUE_MULTI_SZ             CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_MULTI_SZ)
#define CLUSPROP_SYNTAX_LIST_VALUE_ULARGE_INTEGER       CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_ULARGE_INTEGER)
#define CLUSPROP_SYNTAX_LIST_VALUE_LONG                 CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_LONG)
#define CLUSPROP_SYNTAX_LIST_VALUE_EXPANDED_SZ          CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_EXPANDED_SZ)
#define CLUSPROP_SYNTAX_LIST_VALUE_SECURITY_DESCRIPTOR  CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_SECURITY_DESCRIPTOR)
#define CLUSPROP_SYNTAX_LIST_VALUE_LARGE_INTEGER        CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_LARGE_INTEGER)
#define CLUSPROP_SYNTAX_LIST_VALUE_WORD                 CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_WORD)
#define CLUSPROP_SYNTAX_LIST_VALUE_FILETIME             CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_LIST_VALUE, CLUSPROP_FORMAT_FILETIME)
#define CLUSPROP_SYNTAX_PARTITION_INFO                  CLUSPROP_SYNTAX_VALUE(CLUSPROP_TYPE_PARTITION_INFO, CLUSPROP_FORMAT_BINARY)

typedef union _CLUSPROP_SYNTAX
{
    DWORD dw;
    struct
    {
        WORD wFormat;
        WORD wType;
    } s;
} CLUSPROP_SYNTAX, *PCLUSPROP_SYNTAX;

typedef struct _CLUSPROP_VALUE
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
} CLUSPROP_VALUE, *PCLUSPROP_VALUE;

typedef struct _CLUSPROP_BINARY
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    BYTE            rgb[1];
} CLUSPROP_BINARY, *PCLUSPROP_BINARY;

typedef struct _CLUSPROP_DWORD
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    DWORD           dw;
} CLUSPROP_DWORD, *PCLUSPROP_DWORD;

typedef struct _CLUSPROP_LONG
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    LONG            l;
} CLUSPROP_LONG, *PCLUSPROP_LONG;

typedef struct _CLUSPROP_WORD
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    WORD            w;
} CLUSPROP_WORD, *PCLUSPROP_WORD;

typedef struct _CLUSPROP_SZ
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    WCHAR           sz[1];
} CLUSPROP_SZ, *PCLUSPROP_SZ;

typedef CLUSPROP_SZ CLUSPROP_PROPERTY_NAME, *PCLUSPROP_PROPERTY_NAME;

typedef struct _CLUSPROP_ULARGE_INTEGER
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    ULARGE_INTEGER  li;
} CLUSPROP_ULARGE_INTEGER, *PCLUSPROP_ULARGE_INTEGER;

typedef struct _CLUSPROP_LARGE_INTEGER
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    LARGE_INTEGER   li;
} CLUSPROP_LARGE_INTEGER, *PCLUSPROP_LARGE_INTEGER;

typedef struct _CLUSPROP_FILETIME
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    FILETIME        ft;
} CLUSPROP_FILETIME, *PCLUSPROP_FILETIME;

typedef struct _CLUSPROP_PARTITION_INFO
{
    CLUSPROP_SYNTAX Syntax;
    DWORD           cbLength;
    DWORD           dwFlags;
    WCHAR           szDeviceName[MAX_PATH];
    WCHAR           szVolumeLabel[MAX_PATH];
    DWORD           dwSerialNumber;
    DWORD           rgdwMaximumComponentLength;
    DWORD           dwFileSystemFlags;
    WCHAR           szFileSystem[32];
} CLUSPROP_PARTITION_INFO, *PCLUSPROP_PARTITION_INFO;

typedef struct _CLUSPROP_LIST
{
    DWORD                  nPropertyCount;
    CLUSPROP_PROPERTY_NAME PropertyName;
} CLUSPROP_LIST, *PCLUSPROP_LIST;

/* ==================== Property Table Definitions ==================== */

#define RESUTIL_PROPITEM_READ_ONLY 0x00000001
#define RESUTIL_PROPITEM_REQUIRED  0x00000002
#define RESUTIL_PROPITEM_SIGNED    0x00000004
#define RESUTIL_PROPITEM_IN_MEMORY 0x00000008

typedef struct _RESUTIL_PROPERTY_ITEM
{
    LPWSTR Name;
    LPWSTR KeyName;
    DWORD  Format;
    union
    {
        DWORD_PTR DefaultPtr;
        DWORD     Default;
        LPVOID    lpDefault;
    } u;
    DWORD  Minimum;
    DWORD  Maximum;
    DWORD  Flags;
    DWORD  Offset;
} RESUTIL_PROPERTY_ITEM, *PRESUTIL_PROPERTY_ITEM;

typedef struct _RESUTIL_LARGEINT_DATA
{
    LARGE_INTEGER Default;
    LARGE_INTEGER Minimum;
    LARGE_INTEGER Maximum;
} RESUTIL_LARGEINT_DATA, *PRESUTIL_LARGEINT_DATA;

typedef struct _RESUTIL_ULARGEINT_DATA
{
    ULARGE_INTEGER Default;
    ULARGE_INTEGER Minimum;
    ULARGE_INTEGER Maximum;
} RESUTIL_ULARGEINT_DATA, *PRESUTIL_ULARGEINT_DATA;

typedef struct _RESUTIL_FILETIME_DATA
{
    FILETIME Default;
    FILETIME Minimum;
    FILETIME Maximum;
} RESUTIL_FILETIME_DATA, *PRESUTIL_FILETIME_DATA;

typedef struct _RESUTIL_BINARY_DATA
{
    LPBYTE pbData;
    DWORD  cbData;
} RESUTIL_BINARY_DATA, *PRESUTIL_BINARY_DATA;

/* ==================== Worker Thread Definitions ==================== */

typedef struct _CLUS_WORKER
{
    HANDLE hThread;
    BOOL   Terminate;
} CLUS_WORKER, *PCLUS_WORKER;

typedef DWORD (WINAPI *PWORKER_START_ROUTINE)(PCLUS_WORKER pWorker, LPVOID lpThreadParameter);

/* ==================== Resource Callback / Logging Definitions ==================== */

typedef PVOID RESOURCE_HANDLE;

typedef enum _LOG_LEVEL
{
    LOG_INFORMATION = 0,
    LOG_WARNING,
    LOG_ERROR,
    LOG_SEVERE
} LOG_LEVEL;

typedef VOID (__cdecl *PLOG_EVENT_ROUTINE)(RESOURCE_HANDLE ResourceHandle, LOG_LEVEL LogLevel,
                                           LPCWSTR FormatString, ...);

typedef DWORD (WINAPI *LPRESOURCE_CALLBACK)(HRESOURCE hSelf, HRESOURCE hEnum, PVOID pParameter);
typedef DWORD (WINAPI *LPRESOURCE_CALLBACK_EX)(HCLUSTER hCluster, HRESOURCE hSelf, HRESOURCE hEnum, PVOID pParameter);
typedef DWORD (WINAPI *LPGROUP_CALLBACK_EX)(HCLUSTER hCluster, HGROUP hSelf, HGROUP hEnum, PVOID pParameter);
typedef DWORD (WINAPI *LPNODE_CALLBACK)(HCLUSTER hCluster, HNODE hNode, PVOID pParameter);

/* ==================== Group Type, Role State, Paxos, Health Faults, Crypto, Tasks ==================== */

typedef enum _CLUSGROUP_TYPE
{
    ClusGroupTypeCoreCluster = 1,
    ClusGroupTypeAvailableStorage = 2,
    ClusGroupTypeTemporary = 3,
    ClusGroupTypeSharedVolume = 4,
    ClusGroupTypeStoragePool = 5,
    ClusGroupTypeFileServer = 100,
    ClusGroupTypeUnknown = 9999
} CLUSGROUP_TYPE, *PCLUSGROUP_TYPE;

typedef enum _CLUSTER_ROLE
{
    ClusterRoleDHCP = 0,
    ClusterRoleDTC,
    ClusterRoleFileServer,
    ClusterRoleGenericApplication,
    ClusterRoleGenericScript,
    ClusterRoleGenericService,
    ClusterRoleISNS,
    ClusterRoleMSMQ,
    ClusterRoleNFS,
    ClusterRolePrintSpooler,
    ClusterRoleStandAloneNamespaceServer,
    ClusterRoleVolumeShadowCopyServiceTask,
    ClusterRoleWINS,
    ClusterRoleTaskScheduler,
    ClusterRoleNetworkFileSystem,
    ClusterRoleDFSReplicatedFolder,
    ClusterRoleDistributedFileSystem,
    ClusterRoleDistributedNetworkName,
    ClusterRoleFileShare,
    ClusterRoleFileShareWitness,
    ClusterRoleHardDisk,
    ClusterRoleIPAddress,
    ClusterRoleIPV6Address,
    ClusterRoleIPV6TunnelAddress,
    ClusterRoleISCSITargetServer,
    ClusterRoleNetworkName,
    ClusterRolePhysicalDisk,
    ClusterRoleSmbShare,
    ClusterRoleSmbWitness,
    ClusterRoleStoragePool,
    ClusterRoleVirtualMachine,
    ClusterRoleVirtualMachineConfiguration
} CLUSTER_ROLE;

typedef enum _CLUSTER_ROLE_STATE
{
    ClusterRoleStateUnknown = -1,
    ClusterRoleClustered = 0,
    ClusterRoleUnclustered = 1
} CLUSTER_ROLE_STATE;

/* Paxos tag layout verified against Win11 x64 and x86 resutils.dll */
typedef struct _PAXOS_TAG
{
    BYTE      reserved0[0x18];   /* +0x00 */
    ULONGLONG epoch;             /* +0x18 */
    INT       node_id;           /* +0x20 */
    BYTE      reserved1[0x14];   /* +0x24 */
    ULONGLONG next_epoch;        /* +0x38 */
    INT       next_node_id;      /* +0x40 */
    DWORD     pad;               /* +0x44 */
    INT       sequence;          /* +0x48 */
} PAXOS_TAG, *PPAXOS_TAG;

/* Health fault layout verified against Win11 x64 (0x28) and x86 (0x1c) resutils.dll */
typedef struct _CLUSTER_HEALTH_FAULT
{
    LPWSTR Id;
    DWORD  ErrorType;
    DWORD  ErrorCode;
    LPWSTR Description;
    LPWSTR Provider;
    DWORD  Flags;
    DWORD  Reserved;
} CLUSTER_HEALTH_FAULT, *PCLUSTER_HEALTH_FAULT;

typedef struct _CLUSTER_HEALTH_FAULT_ARRAY
{
    DWORD                 numFaults;
    CLUSTER_HEALTH_FAULT *faults;
} CLUSTER_HEALTH_FAULT_ARRAY, *PCLUSTER_HEALTH_FAULT_ARRAY;

typedef PVOID HCLUSCRYPTPROVIDER;

/* Task info layout verified against Win11 resutils.dll */
typedef struct _CLUSTER_TASK_INFO
{
    struct _CLUSTER_TASK_INFO *pNext;
    LPWSTR lpszName;
    DWORD  dwType;
    LPWSTR lpszDescription;
    LPWSTR lpszApplicationName;
    LPWSTR lpszApplicationParams;
    LPWSTR lpszResource;
    LPWSTR lpszCurrentDirectory;
    DWORD  cbTriggerArraySize;
    PVOID  pTriggerArray;
} CLUSTER_TASK_INFO, *PCLUSTER_TASK_INFO;

typedef struct _CLUSTER_TASK_LIST
{
    DWORD              dwCount;
    PCLUSTER_TASK_INFO pFirst;
} CLUSTER_TASK_LIST, *PCLUSTER_TASK_LIST;

/* Cross-module resutils declarations */
LPWSTR WINAPI ResUtilDupString(LPCWSTR pszInString);
LPWSTR WINAPI ResUtilExpandEnvironmentStrings(LPCWSTR pszSrc);
LPWSTR WINAPI ResUtilGetSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName);
DWORD WINAPI ResUtilGetBinaryValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                   LPBYTE *ppbOutValue, LPDWORD pcbOutValueSize);
DWORD WINAPI ResUtilGetDwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  LPDWORD pdwOutValue, DWORD dwDefaultValue);
DWORD WINAPI ResUtilGetQwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  PULONGLONG pqwOutValue, ULONGLONG qwDefaultValue);
DWORD WINAPI ResUtilSetSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                               LPCWSTR pszNewValue, LPWSTR *ppszOutString);
DWORD WINAPI ResUtilSetExpandSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                     LPCWSTR pszNewValue, LPWSTR *ppszOutString);
DWORD WINAPI ResUtilSetMultiSzValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                    LPCWSTR pszNewValue, DWORD cbNewValueSize,
                                    LPWSTR *ppszOutValue, LPDWORD pcbOutValueSize);
DWORD WINAPI ResUtilSetBinaryValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                   const LPBYTE pbNewValue, DWORD cbNewValueSize,
                                   LPBYTE *ppbOutValue, LPDWORD pcbOutValueSize);
DWORD WINAPI ResUtilSetDwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  DWORD dwNewValue, LPDWORD pdwOutValue);
DWORD WINAPI ResUtilSetQwordValue(HKEY hkeyClusterKey, LPCWSTR pszValueName,
                                  ULONGLONG qwNewValue, PULONGLONG pqwOutValue);
DWORD WINAPI ResUtilSetValueEx(HKEY hkeyClusterKey, LPCWSTR valueName, DWORD valueType,
                               const LPBYTE valueData, DWORD valueSize, DWORD flags);
DWORD WINAPI ResUtilFindSzProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                   LPCWSTR pszPropertyName, LPWSTR *pszPropertyValue);
DWORD WINAPI ResUtilFindDwordProperty(const PVOID pPropertyList, DWORD cbPropertyListSize,
                                      LPCWSTR pszPropertyName, LPDWORD pdwPropertyValue);
DWORD WINAPI ResUtilGetResourceName(HRESOURCE hResource, PWSTR pszResourceName,
                                    DWORD *pcchResourceNameInOut);
LPVOID WINAPI ResUtilGetEnvironmentWithNetName(HRESOURCE hResource);
DWORD WINAPI ResUtilFreeEnvironment(LPVOID lpEnvironment);
DWORD WINAPI ResUtilStopService(SC_HANDLE hServiceHandle);
DWORD WINAPI ResUtilVerifyService(SC_HANDLE hServiceHandle);
DWORD WINAPI ResUtilVerifyPropertyTable(const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                        PVOID Reserved, BOOL bAllowUnknownProperties,
                                        const PVOID pInPropertyList, DWORD cbInPropertyListSize,
                                        LPBYTE pOutParams);
DWORD WINAPI ResUtilSetPropertyTableEx(HKEY hkeyClusterKey,
                                       const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                       PVOID Reserved, BOOL bAllowUnknownProperties,
                                       const PVOID pInPropertyList, DWORD cbInPropertyListSize,
                                       BOOL bForceWrite, LPBYTE pOutParams);
DWORD WINAPI ResUtilSetPropertyParameterBlockEx(HKEY hkeyClusterKey,
                                                const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                                PVOID Reserved, const LPBYTE pInParams,
                                                const PVOID pInPropertyList,
                                                DWORD cbInPropertyListSize, BOOL bForceWrite,
                                                LPBYTE pOutParams);
DWORD WINAPI ResUtilSetUnknownProperties(HKEY hkeyClusterKey,
                                         const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                         const PVOID pInPropertyList, DWORD cbInPropertyListSize);
DWORD WINAPI ResUtilAddUnknownProperties(HKEY hkeyClusterKey,
                                         const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                         PVOID pOutPropertyList, DWORD cbOutPropertyListSize,
                                         LPDWORD pcbBytesReturned, LPDWORD pcbRequired);
DWORD WINAPI ResUtilGetPropertySize(HKEY hkeyClusterKey,
                                    const PRESUTIL_PROPERTY_ITEM pPropertyTableItem,
                                    LPDWORD pcbOutPropertyListSize, LPDWORD pnPropertyCount);
DWORD WINAPI ResUtilGetProperty(HKEY hkeyClusterKey,
                                const PRESUTIL_PROPERTY_ITEM pPropertyTableItem,
                                PVOID *pOutPropertyItem, LPDWORD pcbOutPropertyItemSize);
DWORD WINAPI ResUtilGetProperties(HKEY hkeyClusterKey,
                                  const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                  PVOID pOutPropertyList, DWORD cbOutPropertyListSize,
                                  LPDWORD pcbBytesReturned, LPDWORD pcbRequired);
DWORD WINAPI ResUtilGetPrivateProperties(HKEY hkeyClusterKey, PVOID pOutPropertyList,
                                         DWORD cbOutPropertyListSize, LPDWORD pcbBytesReturned,
                                         LPDWORD pcbRequired);
DWORD WINAPI ResUtilGetAllProperties(HKEY hkeyClusterKey,
                                     const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                     PVOID pOutPropertyList, DWORD cbOutPropertyListSize,
                                     LPDWORD pcbBytesReturned, LPDWORD pcbRequired);
DWORD WINAPI ResUtilEnumProperties(const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                   LPWSTR pszOutProperties, DWORD cbOutPropertiesSize,
                                   LPDWORD pcbBytesReturned, LPDWORD pcbRequired);
DWORD WINAPI ResUtilEnumPrivateProperties(HKEY hkeyClusterKey, LPWSTR pszOutProperties,
                                          DWORD cbOutPropertiesSize, LPDWORD pcbBytesReturned,
                                          LPDWORD pcbRequired);
DWORD WINAPI ResUtilFreeParameterBlock(LPBYTE pOutParams, const LPBYTE pInParams,
                                       const PRESUTIL_PROPERTY_ITEM pPropertyTable);
DWORD WINAPI ResUtilDupParameterBlock(LPBYTE pOutParams, const LPBYTE pInParams,
                                      const PRESUTIL_PROPERTY_ITEM pPropertyTable);
DWORD WINAPI ResUtilPropertyListFromParameterBlock(const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                                   PVOID pOutPropertyList,
                                                   LPDWORD pcbOutPropertyListSize,
                                                   const LPBYTE pInParams,
                                                   LPDWORD pcbBytesReturned,
                                                   LPDWORD pcbRequired);
DWORD WINAPI ResUtilGetPropertiesToParameterBlock(HKEY hkeyClusterKey,
                                                  const PRESUTIL_PROPERTY_ITEM pPropertyTable,
                                                  LPBYTE pOutParams, BOOL bCheckForRequiredProperties,
                                                  LPWSTR *pszNameOfPropInError);
DWORD WINAPI InitializeClusterHealthFault(CLUSTER_HEALTH_FAULT *clusterHealthFault);
DWORD WINAPI InitializeClusterHealthFaultArray(CLUSTER_HEALTH_FAULT_ARRAY *clusterHealthFaultArray);
DWORD WINAPI FreeClusterHealthFault(CLUSTER_HEALTH_FAULT *clusterHealthFault);
DWORD WINAPI FreeClusterHealthFaultArray(CLUSTER_HEALTH_FAULT_ARRAY *clusterHealthFaultArray);
void WINAPI ClusterFreeTaskInfo(PCLUSTER_TASK_INFO pTaskInfo);
void WINAPI ClusterFreeTaskList(PCLUSTER_TASK_LIST pTaskList);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_RESUTILS_PRIVATE_H */
