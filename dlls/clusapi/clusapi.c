/*
 * Failover Cluster API (clusapi.dll) core implementation
 *
 * Copyright 2006 Benjamin Arai (Google)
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

/* ==================== Cluster Lifecycle & Info ==================== */

DWORD WINAPI GetNodeClusterState(LPCWSTR lpszNodeName, LPDWORD pdwClusterState)
{
    TRACE("(%s, %p)\n", debugstr_w(lpszNodeName), pdwClusterState);

    if (!pdwClusterState)
        return ERROR_INVALID_PARAMETER;

    *pdwClusterState = ClusterStateNotInstalled;
    return ERROR_SUCCESS;
}

HCLUSTER WINAPI OpenCluster(LPCWSTR lpszClusterName)
{
    FIXME("(%s) cluster service unavailable\n", debugstr_w(lpszClusterName));
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HCLUSTER WINAPI OpenClusterEx(LPCWSTR lpszClusterName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess)
{
    FIXME("(%s, %#lx, %p) cluster service unavailable\n", debugstr_w(lpszClusterName), dwDesiredAccess, lpdwGrantedAccess);
    if (lpdwGrantedAccess)
        *lpdwGrantedAccess = 0;
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HCLUSTER WINAPI OpenClusterEx2(LPCWSTR lpszClusterName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess, DWORD dwFlags)
{
    FIXME("(%s, %#lx, %p, %#lx) cluster service unavailable\n",
          debugstr_w(lpszClusterName), dwDesiredAccess, lpdwGrantedAccess, dwFlags);
    if (lpdwGrantedAccess)
        *lpdwGrantedAccess = 0;
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseCluster(HCLUSTER hCluster)
{
    TRACE("(%p)\n", hCluster);
    if (!is_valid_handle(hCluster))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI GetClusterInformation(HCLUSTER hCluster, LPWSTR lpszClusterName,
                                   LPDWORD lpcchClusterName, LPCLUSTERVERSIONINFO lpClusterInfo)
{
    TRACE("(%p, %p, %p, %p)\n", hCluster, lpszClusterName, lpcchClusterName, lpClusterInfo);

    if (!is_valid_handle(hCluster))
        return ERROR_INVALID_HANDLE;
    if (!lpcchClusterName)
        return ERROR_INVALID_PARAMETER;

    *lpcchClusterName = 0;
    if (lpszClusterName)
        lpszClusterName[0] = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterName(HCLUSTER hCluster, LPCWSTR lpszNewClusterName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszNewClusterName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterNameEx(HCLUSTER hCluster, LPCWSTR lpszNewClusterName, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszNewClusterName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI BackupClusterDatabase(HCLUSTER hCluster, LPCWSTR lpszPathName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszPathName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RestoreClusterDatabase(LPCWSTR lpszPathName, BOOL bForce, LPCWSTR lpszQuorumDriveLetter)
{
    if (!lpszPathName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterServiceAccountPassword(LPCWSTR lpszClusterName, LPCWSTR lpszNewPassword,
                                              DWORD dwFlags, PVOID lpReturnStatusBuffer, LPDWORD lpcbReturnStatusBufferSize)
{
    if (!lpszNewPassword) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI GetClusterQuorumResource(HCLUSTER hCluster, LPWSTR lpszResourceName, LPDWORD lpcchResourceName,
                                      LPWSTR lpszDeviceName, LPDWORD lpcchDeviceName, LPDWORD lpdwMaxQuorumLogSize)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpcchResourceName || !lpcchDeviceName || !lpdwMaxQuorumLogSize) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterQuorumResource(HRESOURCE hResource, LPCWSTR lpszDeviceName, DWORD dwMaxQuorumLogSize)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterQuorumResourceEx(HRESOURCE hResource, LPCWSTR lpszDeviceName, DWORD dwMaxQuorumLogSize, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Enumeration APIs ==================== */

HCLUSENUM WINAPI ClusterOpenEnum(HCLUSTER hCluster, DWORD dwType)
{
    TRACE("(%p, %#lx)\n", hCluster, dwType);
    if (!is_valid_handle(hCluster))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HCLUSENUMEX WINAPI ClusterOpenEnumEx(HCLUSTER hCluster, DWORD dwType, PVOID pOptions)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterEnum(HCLUSENUM hEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hEnum)) return ERROR_INVALID_HANDLE;
    if (!lpdwType || !lpcchName) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterEnumEx(HCLUSENUMEX hEnum, DWORD dwIndex, PVOID pItem, LPDWORD pcbItem)
{
    if (!is_valid_handle(hEnum)) return ERROR_INVALID_HANDLE;
    if (!pcbItem) return ERROR_INVALID_PARAMETER;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterGetEnumCount(HCLUSENUM hEnum)
{
    if (!is_valid_handle(hEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterGetEnumCountEx(HCLUSENUMEX hEnum)
{
    if (!is_valid_handle(hEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterCloseEnum(HCLUSENUM hEnum)
{
    if (!is_valid_handle(hEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterCloseEnumEx(HCLUSENUMEX hEnum)
{
    if (!is_valid_handle(hEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* ==================== Node APIs ==================== */

HNODE WINAPI OpenClusterNode(HCLUSTER hCluster, LPCWSTR lpszNodeName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszNodeName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HNODE WINAPI OpenClusterNodeById(HCLUSTER hCluster, DWORD dwNodeId)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HNODE WINAPI OpenClusterNodeEx(HCLUSTER hCluster, LPCWSTR lpszNodeName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszNodeName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (lpdwGrantedAccess) *lpdwGrantedAccess = 0;
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseClusterNode(HNODE hNode)
{
    if (!is_valid_handle(hNode)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

HCLUSTER WINAPI GetClusterFromNode(HNODE hNode)
{
    if (!is_valid_handle(hNode)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_INVALID_HANDLE);
    return NULL;
}

CLUSTER_NODE_STATE WINAPI GetClusterNodeState(HNODE hNode)
{
    if (!is_valid_handle(hNode)) { SetLastError(ERROR_INVALID_HANDLE); return ClusterNodeStateUnknown; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return ClusterNodeStateUnknown;
}

DWORD WINAPI GetClusterNodeId(HNODE hNode, LPWSTR lpszNodeId, LPDWORD lpcchName)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    if (!lpcchName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI PauseClusterNode(HNODE hNode)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI PauseClusterNodeEx(HNODE hNode, BOOL bDrainNode, DWORD dwPauseFlags, HNODE hNodeDrainTarget)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI PauseClusterNodeEx2(HNODE hNode, BOOL bDrainNode, DWORD dwPauseFlags, HNODE hNodeDrainTarget, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ResumeClusterNode(HNODE hNode)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ResumeClusterNodeEx(HNODE hNode, DWORD eResumeFailbackType, DWORD dwResumeFlagsReserved)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ResumeClusterNodeEx2(HNODE hNode, DWORD eResumeFailbackType, DWORD dwResumeFlagsReserved, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI EvictClusterNode(HNODE hNode)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI EvictClusterNodeEx(HNODE hNode, DWORD dwTimeOut, HRESULT *phrCleanupStatus)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    if (phrCleanupStatus) *phrCleanupStatus = E_FAIL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI EvictClusterNodeEx2(HNODE hNode, DWORD dwTimeOut, HRESULT *phrCleanupStatus, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    if (phrCleanupStatus) *phrCleanupStatus = E_FAIL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HNODE WINAPI AddClusterNode(HCLUSTER hCluster, LPCWSTR lpszNodeName, PVOID pfnProgressCallback, PVOID pvCallbackArg)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszNodeName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HNODE WINAPI AddClusterNodeEx(HCLUSTER hCluster, LPCWSTR lpszNodeName, PVOID pfnProgressCallback, PVOID pvCallbackArg, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszNodeName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HNODEENUM WINAPI ClusterNodeOpenEnum(HNODE hNode, DWORD dwType)
{
    if (!is_valid_handle(hNode)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HNODEENUMEX WINAPI ClusterNodeOpenEnumEx(HNODE hNode, DWORD dwType, PVOID pOptions)
{
    if (!is_valid_handle(hNode)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterNodeEnum(HNODEENUM hNodeEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hNodeEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterNodeEnumEx(HNODEENUMEX hNodeEnum, DWORD dwIndex, PVOID pItem, LPDWORD pcbItem)
{
    if (!is_valid_handle(hNodeEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterNodeGetEnumCount(HNODEENUM hNodeEnum)
{
    if (!is_valid_handle(hNodeEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterNodeGetEnumCountEx(HNODEENUMEX hNodeEnum)
{
    if (!is_valid_handle(hNodeEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterNodeCloseEnum(HNODEENUM hNodeEnum)
{
    if (!is_valid_handle(hNodeEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterNodeCloseEnumEx(HNODEENUMEX hNodeEnum)
{
    if (!is_valid_handle(hNodeEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* ==================== Group & GroupSet APIs ==================== */

HGROUP WINAPI OpenClusterGroup(HCLUSTER hCluster, LPCWSTR lpszGroupName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszGroupName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_GROUP_NOT_FOUND);
    return NULL;
}

HGROUP WINAPI OpenClusterGroupEx(HCLUSTER hCluster, LPCWSTR lpszGroupName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszGroupName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (lpdwGrantedAccess) *lpdwGrantedAccess = 0;
    SetLastError(ERROR_GROUP_NOT_FOUND);
    return NULL;
}

HGROUP WINAPI CreateClusterGroup(HCLUSTER hCluster, LPCWSTR lpszGroupName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszGroupName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HGROUP WINAPI CreateClusterGroupEx(HCLUSTER hCluster, LPCWSTR lpszGroupName, PVOID pGroupInfo)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszGroupName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseClusterGroup(HGROUP hGroup)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

DWORD WINAPI DeleteClusterGroup(HGROUP hGroup)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DeleteClusterGroupEx(HGROUP hGroup, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DestroyClusterGroup(HGROUP hGroup)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DestroyClusterGroupEx(HGROUP hGroup, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HCLUSTER WINAPI GetClusterFromGroup(HGROUP hGroup)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_INVALID_HANDLE);
    return NULL;
}

CLUSTER_GROUP_STATE WINAPI GetClusterGroupState(HGROUP hGroup, LPWSTR lpszNodeName, LPDWORD lpcchNodeName)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return ClusterGroupStateUnknown; }
    SetLastError(ERROR_GROUP_NOT_FOUND);
    return ClusterGroupStateUnknown;
}

DWORD WINAPI SetClusterGroupName(HGROUP hGroup, LPCWSTR lpszGroupName)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    if (!lpszGroupName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterGroupNameEx(HGROUP hGroup, LPCWSTR lpszGroupName, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    if (!lpszGroupName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterGroupNodeList(HGROUP hGroup, DWORD NodeCount, HNODE *NodeList)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterGroupNodeListEx(HGROUP hGroup, DWORD NodeCount, HNODE *NodeList, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OnlineClusterGroup(HGROUP hGroup, HNODE hDestinationNode)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OnlineClusterGroupEx(HGROUP hGroup, HNODE hDestinationNode, DWORD dwOnlineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OnlineClusterGroupEx2(HGROUP hGroup, HNODE hDestinationNode, DWORD dwOnlineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OfflineClusterGroup(HGROUP hGroup)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OfflineClusterGroupEx(HGROUP hGroup, DWORD dwOfflineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OfflineClusterGroupEx2(HGROUP hGroup, DWORD dwOfflineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI MoveClusterGroup(HGROUP hGroup, HNODE hDestinationNode)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI MoveClusterGroupEx(HGROUP hGroup, HNODE hDestinationNode, DWORD dwMoveFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI MoveClusterGroupEx2(HGROUP hGroup, HNODE hDestinationNode, DWORD dwMoveFlags, PBYTE lpInBuffer, DWORD cbInBufferSize, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CancelClusterGroupOperation(HGROUP hGroup, DWORD dwCancelFlags_RESERVED)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HGROUPENUM WINAPI ClusterGroupOpenEnum(HGROUP hGroup, DWORD dwType)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HGROUPENUMEX WINAPI ClusterGroupOpenEnumEx(HCLUSTER hCluster, LPCWSTR lpszProperties, DWORD cbProperties,
                                           LPCWSTR lpszRoProperties, DWORD cbRoProperties, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterGroupEnum(HGROUPENUM hGroupEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszResourceName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hGroupEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterGroupEnumEx(HGROUPENUMEX hGroupEnumEx, DWORD dwIndex, PVOID *ppItem, LPDWORD pcbItem)
{
    if (!is_valid_handle(hGroupEnumEx)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterGroupGetEnumCount(HGROUPENUM hGroupEnum)
{
    if (!is_valid_handle(hGroupEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterGroupGetEnumCountEx(HGROUPENUMEX hGroupEnumEx)
{
    if (!is_valid_handle(hGroupEnumEx)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterGroupCloseEnum(HGROUPENUM hGroupEnum)
{
    if (!is_valid_handle(hGroupEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterGroupCloseEnumEx(HGROUPENUMEX hGroupEnumEx)
{
    if (!is_valid_handle(hGroupEnumEx)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

HGROUPSET WINAPI CreateClusterGroupSet(HCLUSTER hCluster, LPCWSTR lpszGroupSetName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszGroupSetName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HGROUPSET WINAPI OpenClusterGroupSet(HCLUSTER hCluster, LPCWSTR lpszGroupSetName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszGroupSetName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_GROUP_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseClusterGroupSet(HGROUPSET hGroupSet)
{
    if (!is_valid_handle(hGroupSet)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

DWORD WINAPI DeleteClusterGroupSet(HGROUPSET hGroupSet)
{
    if (!is_valid_handle(hGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DeleteClusterGroupSetEx(HGROUPSET hGroupSet, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterAddGroupToGroupSet(HGROUPSET hGroupSet, HGROUP hGroup)
{
    if (!is_valid_handle(hGroupSet) || !is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterAddGroupToGroupSetWithDomains(HGROUPSET hGroupSet, HGROUP hGroup, DWORD dwFaultDomain, DWORD dwUpdateDomain)
{
    if (!is_valid_handle(hGroupSet) || !is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterAddGroupToGroupSetWithDomainsEx(HGROUPSET hGroupSet, HGROUP hGroup, DWORD dwFaultDomain, DWORD dwUpdateDomain, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroupSet) || !is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRemoveGroupFromGroupSet(HGROUP hGroup)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRemoveGroupFromGroupSetEx(HGROUP hGroup, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HGROUPSETENUM WINAPI ClusterGroupSetOpenEnum(HCLUSTER hCluster)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterGroupSetEnum(HGROUPSETENUM hGroupSetEnum, DWORD dwIndex, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hGroupSetEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterGroupSetGetEnumCount(HGROUPSETENUM hGroupSetEnum)
{
    if (!is_valid_handle(hGroupSetEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterGroupSetCloseEnum(HGROUPSETENUM hGroupSetEnum)
{
    if (!is_valid_handle(hGroupSetEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI AddClusterGroupDependency(HGROUP hDependentGroup, HGROUP hProviderGroup)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterGroupDependencyEx(HGROUP hDependentGroup, HGROUP hProviderGroup, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterGroupDependency(HGROUP hDependentGroup, HGROUP hProviderGroup)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterGroupDependencyEx(HGROUP hDependentGroup, HGROUP hProviderGroup, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterGroupSetDependency(HGROUPSET hDependentGroupSet, HGROUPSET hProviderGroupSet)
{
    if (!is_valid_handle(hDependentGroupSet) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterGroupSetDependencyEx(HGROUPSET hDependentGroupSet, HGROUPSET hProviderGroupSet, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hDependentGroupSet) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterGroupSetDependency(HGROUPSET hDependentGroupSet, HGROUPSET hProviderGroupSet)
{
    if (!is_valid_handle(hDependentGroupSet) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterGroupSetDependencyEx(HGROUPSET hDependentGroupSet, HGROUPSET hProviderGroupSet, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hDependentGroupSet) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterGroupToGroupSetDependency(HGROUP hDependentGroup, HGROUPSET hProviderGroupSet)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterGroupToGroupSetDependencyEx(HGROUP hDependentGroup, HGROUPSET hProviderGroupSet, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterGroupToGroupSetDependency(HGROUP hDependentGroup, HGROUPSET hProviderGroupSet)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterGroupToGroupSetDependencyEx(HGROUP hDependentGroup, HGROUPSET hProviderGroupSet, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hDependentGroup) || !is_valid_handle(hProviderGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddCrossClusterGroupSetDependency(HGROUPSET hDependentGroupSet, LPCWSTR lpszRemoteCluster, LPCWSTR lpszRemoteGroupSet)
{
    if (!is_valid_handle(hDependentGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveCrossClusterGroupSetDependency(HGROUPSET hDependentGroupSet, LPCWSTR lpszRemoteCluster, LPCWSTR lpszRemoteGroupSet)
{
    if (!is_valid_handle(hDependentGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterGroupSetDependencyExpression(HGROUPSET hGroupSet, LPCWSTR lpszDependencyExpression)
{
    if (!is_valid_handle(hGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterGroupSetDependencyExpressionEx(HGROUPSET hGroupSet, LPCWSTR lpszDependencyExpression, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroupSet)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetGroupDependencyExpression(HGROUP hGroup, LPCWSTR lpszDependencyExpression)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetGroupDependencyExpressionEx(HGROUP hGroup, LPCWSTR lpszDependencyExpression, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Resource & ResourceType APIs ==================== */

HRESOURCE WINAPI OpenClusterResource(HCLUSTER hCluster, LPCWSTR lpszResourceName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszResourceName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_RESOURCE_NOT_FOUND);
    return NULL;
}

HRESOURCE WINAPI OpenClusterResourceEx(HCLUSTER hCluster, LPCWSTR lpszResourceName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszResourceName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (lpdwGrantedAccess) *lpdwGrantedAccess = 0;
    SetLastError(ERROR_RESOURCE_NOT_FOUND);
    return NULL;
}

HRESOURCE WINAPI CreateClusterResource(HGROUP hGroup, LPCWSTR lpszResourceName, LPCWSTR lpszResourceType, DWORD dwFlags)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszResourceName || !lpszResourceType) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HRESOURCE WINAPI CreateClusterResourceEx(HGROUP hGroup, LPCWSTR lpszResourceName, LPCWSTR lpszResourceType, DWORD dwFlags, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszResourceName || !lpszResourceType) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HRESOURCE WINAPI CreateClusterResourceWithId(HGROUP hGroup, LPCWSTR lpszResourceName, LPCWSTR lpszResourceType, DWORD dwFlags, LPCWSTR lpszId)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszResourceName || !lpszResourceType) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseClusterResource(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

DWORD WINAPI DeleteClusterResource(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DeleteClusterResourceEx(HRESOURCE hResource, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HCLUSTER WINAPI GetClusterFromResource(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_INVALID_HANDLE);
    return NULL;
}

CLUSTER_RESOURCE_STATE WINAPI GetClusterResourceState(HRESOURCE hResource, LPWSTR lpszNodeName, LPDWORD lpcchNodeName,
                                                      LPWSTR lpszGroupName, LPDWORD lpcchGroupName)
{
    if (!is_valid_handle(hResource)) { SetLastError(ERROR_INVALID_HANDLE); return ClusterResourceStateUnknown; }
    SetLastError(ERROR_RESOURCE_NOT_FOUND);
    return ClusterResourceStateUnknown;
}

BOOL WINAPI GetClusterResourceNetworkName(HRESOURCE hResource, LPWSTR lpBuffer, LPDWORD nSize)
{
    if (!is_valid_handle(hResource)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    SetLastError(ERROR_RESOURCE_NOT_FOUND);
    return FALSE;
}

DWORD WINAPI SetClusterResourceName(HRESOURCE hResource, LPCWSTR lpszResourceName)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterResourceNameEx(HRESOURCE hResource, LPCWSTR lpszResourceName, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OnlineClusterResource(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OnlineClusterResourceEx(HRESOURCE hResource, DWORD dwOnlineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OnlineClusterResourceEx2(HRESOURCE hResource, DWORD dwOnlineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OfflineClusterResource(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OfflineClusterResourceEx(HRESOURCE hResource, DWORD dwOfflineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI OfflineClusterResourceEx2(HRESOURCE hResource, DWORD dwOfflineFlags, PBYTE lpInBuffer, DWORD cbInBufferSize, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI FailClusterResource(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI FailClusterResourceEx(HRESOURCE hResource, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RestartClusterResource(HRESOURCE hResource, DWORD dwFlags)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RestartClusterResourceEx(HRESOURCE hResource, DWORD dwFlags, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ChangeClusterResourceGroup(HRESOURCE hResource, HGROUP hGroup)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ChangeClusterResourceGroupEx(HRESOURCE hResource, HGROUP hGroup, DWORD dwFlags, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ChangeClusterResourceGroupEx2(HRESOURCE hResource, HGROUP hGroup, DWORD dwFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterResourceDependency(HRESOURCE hResource, HRESOURCE hDependsOn)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hDependsOn)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterResourceDependencyEx(HRESOURCE hResource, HRESOURCE hDependsOn, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hDependsOn)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterResourceDependency(HRESOURCE hResource, HRESOURCE hDependsOn)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hDependsOn)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterResourceDependencyEx(HRESOURCE hResource, HRESOURCE hDependsOn, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hDependsOn)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

BOOL WINAPI CanResourceBeDependent(HRESOURCE hResource, HRESOURCE hResourceDependent)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hResourceDependent))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return FALSE;
}

DWORD WINAPI GetClusterResourceDependencyExpression(HRESOURCE hResource, LPWSTR lpszDependencyExpression, LPDWORD lpcchDependencyExpression)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (!lpcchDependencyExpression) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI SetClusterResourceDependencyExpression(HRESOURCE hResource, LPCWSTR lpszDependencyExpression)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterResourceNode(HRESOURCE hResource, HNODE hNode)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddClusterResourceNodeEx(HRESOURCE hResource, HNODE hNode, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterResourceNode(HRESOURCE hResource, HNODE hNode)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveClusterResourceNodeEx(HRESOURCE hResource, HNODE hNode, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource) || !is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddResourceToClusterSharedVolumes(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddResourceToClusterSharedVolumesEx(HRESOURCE hResource, DWORD dwFlags, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI AddResourceToClusterSharedVolumesEx2(HRESOURCE hResource, DWORD dwFlags, PBYTE lpInBuffer, DWORD cbInBufferSize)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RemoveResourceFromClusterSharedVolumes(HRESOURCE hResource)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI IsFileOnClusterSharedVolume(LPCWSTR lpszPathName, PBOOL pbVolumeIsCSV)
{
    TRACE("(%s, %p)\n", debugstr_w(lpszPathName), pbVolumeIsCSV);
    if (!lpszPathName || !pbVolumeIsCSV)
        return ERROR_INVALID_PARAMETER;
    *pbVolumeIsCSV = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI GetClusterSharedVolumeNameForFile(LPCWSTR lpszFileName, LPWSTR lpszVolumeName, DWORD cchVolumeName,
                                               LPWSTR lpszUniqueVolumeName, DWORD cchUniqueVolumeName, LPDWORD lpdwFlags)
{
    if (!lpszFileName) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

HRESENUM WINAPI ClusterResourceOpenEnum(HRESOURCE hResource, DWORD dwType)
{
    if (!is_valid_handle(hResource)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HRESENUMEX WINAPI ClusterResourceOpenEnumEx(HCLUSTER hCluster, LPCWSTR lpszProperties, DWORD cbProperties,
                                            LPCWSTR lpszRoProperties, DWORD cbRoProperties, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterResourceEnum(HRESENUM hResEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hResEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterResourceEnumEx(HRESENUMEX hResEnumEx, DWORD dwIndex, PVOID *ppItem, LPDWORD pcbItem)
{
    if (!is_valid_handle(hResEnumEx)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterResourceGetEnumCount(HRESENUM hResEnum)
{
    if (!is_valid_handle(hResEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterResourceGetEnumCountEx(HRESENUMEX hResEnumEx)
{
    if (!is_valid_handle(hResEnumEx)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterResourceCloseEnum(HRESENUM hResEnum)
{
    if (!is_valid_handle(hResEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterResourceCloseEnumEx(HRESENUMEX hResEnumEx)
{
    if (!is_valid_handle(hResEnumEx)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI CreateClusterResourceType(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, LPCWSTR lpszDisplayName,
                                       LPCWSTR lpszResourceTypeDll, DWORD dwLooksAlivePollInterval, DWORD dwIsAlivePollInterval)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName || !lpszResourceTypeDll) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI CreateClusterResourceTypeEx(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, LPCWSTR lpszDisplayName,
                                         LPCWSTR lpszResourceTypeDll, DWORD dwLooksAlivePollInterval,
                                         DWORD dwIsAlivePollInterval, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName || !lpszResourceTypeDll) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DeleteClusterResourceType(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI DeleteClusterResourceTypeEx(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HRESTYPEENUM WINAPI ClusterResourceTypeOpenEnum(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, DWORD dwType)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterResourceTypeEnum(HRESTYPEENUM hResTypeEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hResTypeEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterResourceTypeGetEnumCount(HRESTYPEENUM hResTypeEnum)
{
    if (!is_valid_handle(hResTypeEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterResourceTypeCloseEnum(HRESTYPEENUM hResTypeEnum)
{
    if (!is_valid_handle(hResTypeEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* ==================== Network & NetInterface APIs ==================== */

HNETWORK WINAPI OpenClusterNetwork(HCLUSTER hCluster, LPCWSTR lpszNetworkName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszNetworkName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NETWORK_NOT_FOUND);
    return NULL;
}

HNETWORK WINAPI OpenClusterNetworkEx(HCLUSTER hCluster, LPCWSTR lpszNetworkName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszNetworkName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (lpdwGrantedAccess) *lpdwGrantedAccess = 0;
    SetLastError(ERROR_CLUSTER_NETWORK_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseClusterNetwork(HNETWORK hNetwork)
{
    if (!is_valid_handle(hNetwork)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

HCLUSTER WINAPI GetClusterFromNetwork(HNETWORK hNetwork)
{
    if (!is_valid_handle(hNetwork)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_INVALID_HANDLE);
    return NULL;
}

CLUSTER_NETWORK_STATE WINAPI GetClusterNetworkState(HNETWORK hNetwork)
{
    if (!is_valid_handle(hNetwork)) { SetLastError(ERROR_INVALID_HANDLE); return ClusterNetworkStateUnknown; }
    SetLastError(ERROR_CLUSTER_NETWORK_NOT_FOUND);
    return ClusterNetworkStateUnknown;
}

DWORD WINAPI GetClusterNetworkId(HNETWORK hNetwork, LPWSTR lpszNetworkId, LPDWORD lpcchName)
{
    if (!is_valid_handle(hNetwork)) return ERROR_INVALID_HANDLE;
    if (!lpcchName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NETWORK_NOT_FOUND;
}

DWORD WINAPI SetClusterNetworkName(HNETWORK hNetwork, LPCWSTR lpszName)
{
    if (!is_valid_handle(hNetwork)) return ERROR_INVALID_HANDLE;
    if (!lpszName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NETWORK_NOT_FOUND;
}

DWORD WINAPI SetClusterNetworkNameEx(HNETWORK hNetwork, LPCWSTR lpszName, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNetwork)) return ERROR_INVALID_HANDLE;
    if (!lpszName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NETWORK_NOT_FOUND;
}

DWORD WINAPI SetClusterNetworkPriorityOrder(HCLUSTER hCluster, DWORD NetworkCount, HNETWORK *NetworkList)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

HNETWORKENUM WINAPI ClusterNetworkOpenEnum(HNETWORK hNetwork, DWORD dwType)
{
    if (!is_valid_handle(hNetwork)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NETWORK_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterNetworkEnum(HNETWORKENUM hNetworkEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hNetworkEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterNetworkGetEnumCount(HNETWORKENUM hNetworkEnum)
{
    if (!is_valid_handle(hNetworkEnum)) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    return 0;
}

DWORD WINAPI ClusterNetworkCloseEnum(HNETWORKENUM hNetworkEnum)
{
    if (!is_valid_handle(hNetworkEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

HNETINTERFACE WINAPI OpenClusterNetInterface(HCLUSTER hCluster, LPCWSTR lpszInterfaceName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszInterfaceName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NETINTERFACE_NOT_FOUND);
    return NULL;
}

HNETINTERFACE WINAPI OpenClusterNetInterfaceEx(HCLUSTER hCluster, LPCWSTR lpszInterfaceName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszInterfaceName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (lpdwGrantedAccess) *lpdwGrantedAccess = 0;
    SetLastError(ERROR_CLUSTER_NETINTERFACE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseClusterNetInterface(HNETINTERFACE hNetInterface)
{
    if (!is_valid_handle(hNetInterface)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

HCLUSTER WINAPI GetClusterFromNetInterface(HNETINTERFACE hNetInterface)
{
    if (!is_valid_handle(hNetInterface)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_INVALID_HANDLE);
    return NULL;
}

CLUSTER_NETINTERFACE_STATE WINAPI GetClusterNetInterfaceState(HNETINTERFACE hNetInterface)
{
    if (!is_valid_handle(hNetInterface)) { SetLastError(ERROR_INVALID_HANDLE); return ClusterNetInterfaceStateUnknown; }
    SetLastError(ERROR_CLUSTER_NETINTERFACE_NOT_FOUND);
    return ClusterNetInterfaceStateUnknown;
}

DWORD WINAPI GetClusterNetInterface(HCLUSTER hCluster, LPCWSTR lpszNodeName, LPCWSTR lpszNetworkName,
                                    LPWSTR lpszInterfaceName, LPDWORD lpcchInterfaceName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszNodeName || !lpszNetworkName || !lpcchInterfaceName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NETINTERFACE_NOT_FOUND;
}

HNETINTERFACEENUM WINAPI ClusterNetInterfaceOpenEnum(HCLUSTER hCluster, LPCWSTR lpszNodeName, LPCWSTR lpszNetworkName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

DWORD WINAPI ClusterNetInterfaceEnum(HNETINTERFACEENUM hNetInterfaceEnum, DWORD dwIndex, LPWSTR lpszName, LPDWORD lpcchName)
{
    if (!is_valid_handle(hNetInterfaceEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI ClusterNetInterfaceCloseEnum(HNETINTERFACEENUM hNetInterfaceEnum)
{
    if (!is_valid_handle(hNetInterfaceEnum)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* ==================== Control APIs ==================== */

DWORD WINAPI ClusterControl(HCLUSTER hCluster, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                            DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterControlEx(HCLUSTER hCluster, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                              DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                              LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterNodeControl(HNODE hNode, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterNodeControlEx(HNODE hNode, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                  DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                                  LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNode)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGroupControl(HGROUP hGroup, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                 DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGroupControlEx(HGROUP hGroup, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                   DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                                   LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroup)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGroupSetControl(HGROUPSET hGroupSet, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                    DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hGroupSet)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGroupSetControlEx(HGROUPSET hGroupSet, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                      DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                                      LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hGroupSet)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceControl(HRESOURCE hResource, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                    DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceControlEx(HRESOURCE hResource, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                      DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                                      LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceControlAsUser(HRESOURCE hResource, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                          DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceControlAsUserEx(HRESOURCE hResource, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                            DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                                            LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hResource)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceTypeControl(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, HNODE hHostNode,
                                        DWORD dwControlCode, LPVOID lpInBuffer, DWORD nInBufferSize,
                                        LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName) return ERROR_INVALID_PARAMETER;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceTypeControlEx(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, HNODE hHostNode,
                                          DWORD dwControlCode, LPVOID lpInBuffer, DWORD nInBufferSize,
                                          LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned,
                                          LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName) return ERROR_INVALID_PARAMETER;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceTypeControlAsUser(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, HNODE hHostNode,
                                              DWORD dwControlCode, LPVOID lpInBuffer, DWORD nInBufferSize,
                                              LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName) return ERROR_INVALID_PARAMETER;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterResourceTypeControlAsUserEx(HCLUSTER hCluster, LPCWSTR lpszResourceTypeName, HNODE hHostNode,
                                                DWORD dwControlCode, LPVOID lpInBuffer, DWORD nInBufferSize,
                                                LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned,
                                                LPCWSTR lpszReason)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!lpszResourceTypeName) return ERROR_INVALID_PARAMETER;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterNetworkControl(HNETWORK hNetwork, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                   DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hNetwork)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NETWORK_NOT_FOUND;
}

DWORD WINAPI ClusterNetworkControlEx(HNETWORK hNetwork, HNODE hHostNode, DWORD dwControlCode, LPVOID lpInBuffer,
                                     DWORD nInBufferSize, LPVOID lpOutBuffer, DWORD nOutBufferSize,
                                     LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNetwork)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NETWORK_NOT_FOUND;
}

DWORD WINAPI ClusterNetInterfaceControl(HNETINTERFACE hNetInterface, HNODE hHostNode, DWORD dwControlCode,
                                        LPVOID lpInBuffer, DWORD nInBufferSize, LPVOID lpOutBuffer,
                                        DWORD nOutBufferSize, LPDWORD lpBytesReturned)
{
    if (!is_valid_handle(hNetInterface)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NETINTERFACE_NOT_FOUND;
}

DWORD WINAPI ClusterNetInterfaceControlEx(HNETINTERFACE hNetInterface, HNODE hHostNode, DWORD dwControlCode,
                                          LPVOID lpInBuffer, DWORD nInBufferSize, LPVOID lpOutBuffer,
                                          DWORD nOutBufferSize, LPDWORD lpBytesReturned, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hNetInterface)) return ERROR_INVALID_HANDLE;
    if (lpBytesReturned) *lpBytesReturned = 0;
    return ERROR_CLUSTER_NETINTERFACE_NOT_FOUND;
}
