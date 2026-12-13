/*
 * Failover Cluster API - Extended cluster management, Fault Domains, Enclosures,
 * Affinity Rules, VM Reservations, WPR, LiveDump, and Helper APIs
 *
 * Copyright 2024 Wine Project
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

#include "clusapi_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(clusapi);

static PVOID g_reason_handler = NULL;

/* ==================== Memory & Structure Lifecycle Helpers ==================== */

void WINAPI ClusterFreeMemory(void *ptr)
{
    if (ptr) LocalFree(ptr);
}

void WINAPI CluFreeStr(LPWSTR str)
{
    if (str) LocalFree(str);
}

void WINAPI CluFreeGuidArrayPtr(GUID *arr)
{
    if (arr) LocalFree(arr);
}

void WINAPI CluFreeFaultDomainInfo(void *info)
{
    if (info) LocalFree(info);
}

void WINAPI ClusterFreeMrrResponse(void *resp)
{
    if (resp) LocalFree(resp);
}

void WINAPI ClusterNetworkHealthFreeInterfaceConnections(void *conns)
{
    if (conns) LocalFree(conns);
}

void WINAPI ClusterNetworkHealthFreeNodeConnections(void *conns)
{
    if (conns) LocalFree(conns);
}

void WINAPI FreeClusFaultDomainInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusFaultDomainInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusFaultDomainXML(LPWSTR p) { if (p) LocalFree(p); }
void WINAPI FreeClusKeyValueEntry(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusKeyValueEntryArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusKeyValueStoreInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusKeyValueStoreInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusKeyValueStoreManagerInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusKeyValueStoreManagerInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusStorageEnclosureInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI FreeClusStorageEnclosureInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }

void WINAPI InitializeClusFaultDomainInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusFaultDomainInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusKeyValueEntry(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusKeyValueEntryArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusKeyValueStoreInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusKeyValueStoreInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusKeyValueStoreManagerInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusKeyValueStoreManagerInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusStorageEnclosureInfo(void *p) { if (p) memset(p, 0, sizeof(void *)); }
void WINAPI InitializeClusStorageEnclosureInfoArray(void *p) { if (p) memset(p, 0, sizeof(void *)); }

PVOID WINAPI ClusapiSetReasonHandler(PVOID handler)
{
    PVOID prev = g_reason_handler;
    g_reason_handler = handler;
    return prev;
}

/* ==================== Cluster Creation / Destruction / Account ==================== */

HCLUSTER WINAPI CreateCluster(PVOID pConfig, PVOID pfnProgressCallback, PVOID pvCallbackArg)
{
    FIXME("(%p, %p, %p) stub\n", pConfig, pfnProgressCallback, pvCallbackArg);
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI DestroyCluster(HCLUSTER hCluster, PVOID pfnProgressCallback, PVOID pvCallbackArg, BOOL fdeleteVirtualComputerObjects)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CreateClusterNameAccount(HCLUSTER hCluster, PVOID pConfig, PVOID pfnProgressCallback, PVOID pvCallbackArg)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!pConfig) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterNameAccount(HCLUSTER hCluster, BOOL fDeleteComputerObjects)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RepairClusterNameAccount(HCLUSTER hCluster, LPCWSTR lpszAccountName, PVOID pfnProgressCallback, PVOID pvCallbackArg)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CreateClusterManagementPoint(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwType, PVOID pfnCallback, PVOID pvArg)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CreateClusterAvailabilitySet(HCLUSTER hCluster, LPCWSTR lpszName, PVOID pConfig)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterUpgradeFunctionalLevel(HCLUSTER hCluster, BOOL bPerform, PVOID pfnCallback, PVOID pvArg)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterUpgradeFunctionalLevelEx(HCLUSTER hCluster, BOOL bPerform, DWORD dwFlags, PVOID pfnCallback, PVOID pvArg)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterNodeReplacement(HCLUSTER hCluster, LPCWSTR lpszOldNode, LPCWSTR lpszNewNode)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSetAccountAccess(HCLUSTER hCluster, LPCWSTR szAccountSID, DWORD dwAccess, DWORD dwControlType)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!szAccountSID) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetMaximumAccessForToken(HCLUSTER hCluster, HANDLE hToken, LPDWORD lpdwAccess)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (lpdwAccess) *lpdwAccess = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterFabricControllerManager(HCLUSTER hCluster, LPCWSTR lpszName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterFabricControllerManager(HCLUSTER hCluster, LPCWSTR lpszName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterStorageNode(HCLUSTER hCluster, LPCWSTR lpszName, LPCWSTR lpszDesc, LPCWSTR lpszLoc, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterStorageNode(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags, PVOID pReserved)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Cloud / CNO / UserMgr / NativeUpdate ==================== */

DWORD WINAPI DetermineCNOResTypeFromCluster(HCLUSTER hCluster, LPDWORD pdwType)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (pdwType) *pdwType = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DetermineCNOResTypeFromNodelist(DWORD cNodes, LPCWSTR *ppszNodes, LPDWORD pdwType)
{
    if (pdwType) *pdwType = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DetermineClusterCloudTypeFromCluster(HCLUSTER hCluster, LPDWORD pdwCloudType)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (pdwCloudType) *pdwCloudType = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DetermineClusterCloudTypeFromNodelist(DWORD cNodes, LPCWSTR *ppszNodes, LPDWORD pdwCloudType)
{
    if (pdwCloudType) *pdwCloudType = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI GetNodeCloudTypeDW(LPCWSTR lpszNodeName, LPDWORD pdwCloudType)
{
    if (!pdwCloudType) return ERROR_INVALID_PARAMETER;
    *pdwCloudType = 0;
    return ERROR_SUCCESS;
}

HRESOURCE WINAPI GetClusterUserMgrResource(HCLUSTER hCluster)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_RESOURCE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI GetClusterUserMgrCredential(HCLUSTER hCluster, LPCWSTR lpszUser, DWORD dwFlags, PVOID pCred, LPDWORD pcbCred)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI InvokeClusterNativeUpdateControl(HCLUSTER hCluster, DWORD dwCode, PVOID pIn, DWORD cbIn,
                                              PVOID pOut, DWORD cbOut, LPDWORD pcbRet)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (pcbRet) *pcbRet = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Affinity Rules ==================== */

DWORD WINAPI ClusterCreateAffinityRule(HCLUSTER hCluster, LPCWSTR lpszRuleName, DWORD dwRuleType)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRemoveAffinityRule(HCLUSTER hCluster, LPCWSTR lpszRuleName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterAddGroupToAffinityRule(HCLUSTER hCluster, LPCWSTR lpszRuleName, LPCWSTR lpszGroupName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRemoveGroupFromAffinityRule(HCLUSTER hCluster, LPCWSTR lpszRuleName, LPCWSTR lpszGroupName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterAffinityRuleControl(HCLUSTER hCluster, LPCWSTR lpszRuleName, DWORD dwControlCode,
                                        LPVOID lpInBuffer, DWORD nInBufferSize, LPVOID lpOutBuffer,
                                        DWORD nOutBufferSize, LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Fault Domains & Storage Enclosures ==================== */

DWORD WINAPI ClusterCreateFaultDomain(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwType, LPCWSTR lpszParent,
                                      LPCWSTR lpszDesc, LPCWSTR lpszLoc, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateFaultDomainFromXML(HCLUSTER hCluster, LPCWSTR lpszXml, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRemoveFaultDomain(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSetFaultDomain(HCLUSTER hCluster, LPCWSTR lpszName, LPCWSTR lpszNewName, LPCWSTR lpszParent,
                                   LPCWSTR lpszDesc, LPCWSTR lpszLoc, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSetNodeFaultDomain(HNODE hNode, LPCWSTR lpszFaultDomain, DWORD dwFlags)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetFaultDomainObject(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetFaultDomainObjects(HCLUSTER hCluster, DWORD dwType, LPCWSTR lpszFilter, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetFaultDomainState(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags, LPDWORD pdwState)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetFaultDomainXML(HCLUSTER hCluster, DWORD dwFlags, LPWSTR *ppszXml)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (ppszXml) *ppszXml = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CluGetFaultDomainObject(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CluGetFaultDomainObjects(HCLUSTER hCluster, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CluRemoveFaultDomainObject(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CluGetDriveInfo(HCLUSTER hCluster, LPCWSTR lpszId, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetDriveInfo(HCLUSTER hCluster, LPCWSTR lpszId, DWORD dwType, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateClusterStorageEnclosure(HCLUSTER hCluster, LPCWSTR a2, LPCWSTR a3, LPCWSTR a4, LPCWSTR a5,
                                                  LPCWSTR a6, LPCWSTR a7, LPCWSTR a8, LPCWSTR a9, LPCWSTR a10,
                                                  LPCWSTR a11, DWORD a12, DWORD a13)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRemoveClusterStorageEnclosure(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSetClusterStorageEnclosure(HCLUSTER hCluster, LPCWSTR a2, LPCWSTR a3, LPCWSTR a4, LPCWSTR a5,
                                               LPCWSTR a6, LPCWSTR a7, LPCWSTR a8, LPCWSTR a9, DWORD a10, DWORD a11)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetClusterStorageEnclosureObject(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetClusterStorageEnclosureObjects(HCLUSTER hCluster, LPCWSTR lpszFilter, DWORD dwType, DWORD dwFlags, PVOID pOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== VM Reservation / Placement / MRR / Health / CSV / STM ==================== */

DWORD WINAPI ClusterChangeVMSettings(HCLUSTER hCluster, LPCWSTR lpszVmId, PVOID pSettings)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateVMReservation(HCLUSTER hCluster, DWORD dwNodeId, DWORD dwFlags, PVOID pInfo,
                                        LPWSTR lpszReservationId, LPDWORD pcchReservationId)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateVMReservationEx(HCLUSTER hCluster, DWORD dwNodeId, DWORD dwFlags, PVOID pInfo,
                                          LPWSTR lpszReservationId, LPDWORD pcchReservationId)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateVMReservationWithDomains(HCLUSTER hCluster, DWORD dwNodeId, DWORD dwFaultDomain,
                                                   DWORD dwUpdateDomain, DWORD dwFlags, PVOID pInfo,
                                                   LPWSTR lpszReservationId, LPDWORD pcchReservationId)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateVMReservationWithDomainsEx(HCLUSTER hCluster, DWORD dwNodeId, DWORD dwFaultDomain,
                                                     DWORD dwUpdateDomain, DWORD dwFlags, PVOID pInfo,
                                                     LPWSTR lpszReservationId, LPDWORD pcchReservationId)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterFreeVMReservation(HCLUSTER hCluster, LPCWSTR lpszReservationId, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetPlacementScore(HCLUSTER hCluster, LPCWSTR lpszNodeName, PVOID pParams, DWORD dwFlags,
                                      PVOID pResults, LPDWORD pcbResults)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetPlacementScoreEx(HCLUSTER hCluster, LPCWSTR lpszNodeName, PVOID pParams, DWORD dwFlags,
                                        PVOID pResults, LPDWORD pcbResults)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterNetworkHealthGetInterfaceConnections(HCLUSTER hCluster, DWORD dwFlags, PVOID *ppConns)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (ppConns) *ppConns = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterNetworkHealthGetNodeConnections(HCLUSTER hCluster, DWORD dwFlags, PVOID *ppConns)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (ppConns) *ppConns = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSendReceiveMrr(HCLUSTER hCluster, DWORD dwNodeCount, LPDWORD pNodeIds, DWORD dwTimeout,
                                     DWORD dwFlags, DWORD dwControlCode, LPVOID lpInBuf, DWORD cbInBuf,
                                     PVOID *ppResponse, LPDWORD pcbResponse)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (ppResponse) *ppResponse = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSendReceiveMrrAsUser(HCLUSTER hCluster, DWORD dwNodeCount, LPDWORD pNodeIds, DWORD dwTimeout,
                                           DWORD dwFlags, DWORD dwControlCode, LPVOID lpInBuf, DWORD cbInBuf,
                                           PVOID *ppResponse, LPDWORD pcbResponse)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (ppResponse) *ppResponse = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSharedVolumeClearBackupState(LPCWSTR lpszVolumeName)
{
    if (!lpszVolumeName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterSharedVolumeSetSnapshotState(GUID guidSnapshotSet, LPCWSTR lpszVolumeName, DWORD eState)
{
    if (!lpszVolumeName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterStmFindDisk(HCLUSTER hCluster, LPCWSTR lpszNode, PVOID pIn, DWORD cbIn, PVOID pOut, LPDWORD pcbOut)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== WPR & LiveDump ==================== */

DWORD WINAPI ClusterWprStart(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8,
                             DWORD a9, DWORD a10, DWORD a11, DWORD a12, DWORD a13, DWORD a14, DWORD a15, DWORD a16)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprStop(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprStop2(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9, DWORD a10)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprFlush(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprFlush2(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9, DWORD a10)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprCancel(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprAddMarker(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterWprCaptureState(HCLUSTER hCluster, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7, DWORD a8, DWORD a9)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCaptureLiveDump(HCLUSTER hCluster, LPCWSTR lpszNodeName, GUID guidGuid, DWORD dwFlags,
                                    DWORD dwBugCheckCode, ULONGLONG p1, ULONGLONG p2, ULONGLONG p3, ULONGLONG p4,
                                    ULONGLONG p5, ULONGLONG p6, DWORD dwTimeout, GUID guidActivityId)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCaptureLiveDumpEx(HCLUSTER hCluster, LPCWSTR lpszNodeName, GUID guidGuid, DWORD dwFlags,
                                      DWORD dwBugCheckCode, ULONGLONG p1, ULONGLONG p2, ULONGLONG p3, ULONGLONG p4,
                                      ULONGLONG p5, ULONGLONG p6, DWORD dwTimeout, GUID guidActivityId, DWORD dwExtra)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Cluster Creation Helpers (CCHlp*) ==================== */

DWORD WINAPI CCHlpAddNodeUpdateCluster(HCLUSTER hCluster, LPCWSTR lpszNode, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CCHlpConfigureNode(LPCWSTR a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7,
                                DWORD a8, DWORD a9, DWORD a10, DWORD a11, DWORD a12, DWORD a13, DWORD a14)
{
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CCHlpCreateClusterNameCOIfNotExists(LPCWSTR a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7,
                                                 DWORD a8, DWORD a9, DWORD a10, DWORD a11, DWORD a12, DWORD a13, DWORD a14)
{
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CCHlpCreateClusterNameInAD(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, DWORD a4, PVOID a5, PVOID a6)
{
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CCHlpGetClusterServiceSecret(LPCWSTR a1, PVOID a2)
{
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CCHlpGetDNSHostLabel(LPCWSTR lpszName, LPWSTR *ppszLabel)
{
    if (ppszLabel) *ppszLabel = NULL;
    return ERROR_INVALID_PARAMETER;
}

DWORD WINAPI CCHlpRestoreClusterVirtualObjectToInitialState(LPCWSTR a1, LPCWSTR a2, DWORD a3, PVOID a4)
{
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}
