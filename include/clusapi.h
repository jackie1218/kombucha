/*
 * Copyright 2006 James Hawkins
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

#ifndef __WINE_CLUSAPI_H
#define __WINE_CLUSAPI_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _HCLUSTER *HCLUSTER;
typedef struct _HNODE *HNODE;
typedef struct _HRESOURCE *HRESOURCE;
typedef struct _HGROUP *HGROUP;
typedef struct _HNETWORK *HNETWORK;
typedef struct _HNETINTERFACE *HNETINTERFACE;
typedef struct _HCHANGE *HCHANGE;
typedef struct _HCLUSENUM *HCLUSENUM;
typedef struct _HCLUSENUMEX *HCLUSENUMEX;
typedef struct _HGROUPENUM *HGROUPENUM;
typedef struct _HGROUPENUMEX *HGROUPENUMEX;
typedef struct _HGROUPSET *HGROUPSET;
typedef struct _HGROUPSETENUM *HGROUPSETENUM;
typedef struct _HRESENUM *HRESENUM;
typedef struct _HRESENUMEX *HRESENUMEX;
typedef struct _HNODEENUM *HNODEENUM;
typedef struct _HNODEENUMEX *HNODEENUMEX;
typedef struct _HNETWORKENUM *HNETWORKENUM;
typedef struct _HNETINTERFACEENUM *HNETINTERFACEENUM;
typedef struct _HRESTYPEENUM *HRESTYPEENUM;
typedef struct _HREGBATCH *HREGBATCH;
typedef struct _HREGBATCHPORT *HREGBATCHPORT;
typedef struct _HREGBATCHNOTIFICATION *HREGBATCHNOTIFICATION;
typedef struct _HREGREADBATCH *HREGREADBATCH;
typedef struct _HREGREADBATCHREPLY *HREGREADBATCHREPLY;
typedef struct _HBATCH *HBATCH;
typedef struct _HKEYVALUESTORE *HKEYVALUESTORE;

typedef enum NODE_CLUSTER_STATE
{
    ClusterStateNotInstalled = 0x00000000,
    ClusterStateNotConfigured = 0x00000001,
    ClusterStateNotRunning = 0x00000003,
    ClusterStateRunning = 0x00000013
} NODE_CLUSTER_STATE;

typedef enum CLUSTER_NODE_STATE
{
    ClusterNodeStateUnknown = -1,
    ClusterNodeUp = 0,
    ClusterNodeDown,
    ClusterNodePaused,
    ClusterNodeJoining
} CLUSTER_NODE_STATE;

typedef enum CLUSTER_GROUP_STATE
{
    ClusterGroupStateUnknown = -1,
    ClusterGroupOnline = 0,
    ClusterGroupOffline,
    ClusterGroupFailed,
    ClusterGroupPartialOnline,
    ClusterGroupPending
} CLUSTER_GROUP_STATE;

typedef enum CLUSTER_RESOURCE_STATE
{
    ClusterResourceStateUnknown = -1,
    ClusterResourceInherited = 0,
    ClusterResourceInitializing,
    ClusterResourceOnline,
    ClusterResourceOffline,
    ClusterResourceFailed,
    ClusterResourcePending = 128,
    ClusterResourceOnlinePending,
    ClusterResourceOfflinePending
} CLUSTER_RESOURCE_STATE;

typedef enum CLUSTER_NETWORK_STATE
{
    ClusterNetworkStateUnknown = -1,
    ClusterNetworkUnavailable = 0,
    ClusterNetworkDown,
    ClusterNetworkPartitioned,
    ClusterNetworkUp
} CLUSTER_NETWORK_STATE;

typedef enum CLUSTER_NETINTERFACE_STATE
{
    ClusterNetInterfaceStateUnknown = -1,
    ClusterNetInterfaceUnavailable = 0,
    ClusterNetInterfaceFailed,
    ClusterNetInterfaceUnreachable,
    ClusterNetInterfaceUp
} CLUSTER_NETINTERFACE_STATE;

typedef struct _NOTIFY_FILTER_AND_TYPE
{
    DWORD dwObjectType;
    LONGLONG FilterFlags;
} NOTIFY_FILTER_AND_TYPE, *PNOTIFY_FILTER_AND_TYPE;

typedef struct _CLUSTERVERSIONINFO
{
    DWORD   dwVersionInfoSize;
    WORD    MajorVersion;
    WORD    MinorVersion;
    WORD    BuildNumber;
    WCHAR   szVendorId[64];
    WCHAR   szCSDVersion[64];
    DWORD   dwClusterHighestVersion;
    DWORD   dwClusterLowestVersion;
    DWORD   dwFlags;
    DWORD   dwReserved;
} CLUSTERVERSIONINFO, *LPCLUSTERVERSIONINFO;

typedef CLUSTERVERSIONINFO CLUSTERVERSIONINFO_NT4, *LPCLUSTERVERSIONINFO_NT4;

BOOL WINAPI CloseCluster(HCLUSTER hCluster);
BOOL WINAPI CloseClusterGroup(HGROUP hGroup);
BOOL WINAPI CloseClusterGroupSet(HGROUPSET hGroupSet);
BOOL WINAPI CloseClusterNetInterface(HNETINTERFACE hNetInterface);
BOOL WINAPI CloseClusterNetwork(HNETWORK hNetwork);
BOOL WINAPI CloseClusterNode(HNODE hNode);
BOOL WINAPI CloseClusterNotifyPort(HCHANGE hChange);
BOOL WINAPI CloseClusterResource(HRESOURCE hResource);
DWORD WINAPI GetClusterInformation(HCLUSTER hCluster, LPWSTR lpszClusterName,
                                   LPDWORD lpcchClusterName, LPCLUSTERVERSIONINFO lpClusterInfo);
DWORD WINAPI GetNodeClusterState(LPCWSTR lpszNodeName, LPDWORD pdwClusterState);
HCLUSTER WINAPI OpenCluster(LPCWSTR lpszClusterName);
HCLUSTER WINAPI OpenClusterEx(LPCWSTR lpszClusterName, DWORD dwDesiredAccess, LPDWORD lpdwGrantedAccess);
HCLUSENUM WINAPI ClusterOpenEnum(HCLUSTER hCluster, DWORD dwType);
DWORD WINAPI ClusterEnum(HCLUSENUM hEnum, DWORD dwIndex, LPDWORD lpdwType, LPWSTR lpszName, LPDWORD lpcchName);
DWORD WINAPI ClusterCloseEnum(HCLUSENUM hEnum);
DWORD WINAPI ClusterGetEnumCount(HCLUSENUM hEnum);
HCLUSTER WINAPI GetClusterFromGroup(HGROUP hGroup);
HCLUSTER WINAPI GetClusterFromNetInterface(HNETINTERFACE hNetInterface);
HCLUSTER WINAPI GetClusterFromNetwork(HNETWORK hNetwork);
HCLUSTER WINAPI GetClusterFromNode(HNODE hNode);
HCLUSTER WINAPI GetClusterFromResource(HRESOURCE hResource);
CLUSTER_GROUP_STATE WINAPI GetClusterGroupState(HGROUP hGroup, LPWSTR lpszNodeName, LPDWORD lpcchNodeName);
CLUSTER_NETINTERFACE_STATE WINAPI GetClusterNetInterfaceState(HNETINTERFACE hNetInterface);
CLUSTER_NETWORK_STATE WINAPI GetClusterNetworkState(HNETWORK hNetwork);
CLUSTER_NODE_STATE WINAPI GetClusterNodeState(HNODE hNode);
CLUSTER_RESOURCE_STATE WINAPI GetClusterResourceState(HRESOURCE hResource, LPWSTR lpszNodeName,
                                                      LPDWORD lpcchNodeName, LPWSTR lpszGroupName,
                                                      LPDWORD lpcchGroupName);
HGROUP WINAPI OpenClusterGroup(HCLUSTER hCluster, LPCWSTR lpszGroupName);
HNETINTERFACE WINAPI OpenClusterNetInterface(HCLUSTER hCluster, LPCWSTR lpszInterfaceName);
HNETWORK WINAPI OpenClusterNetwork(HCLUSTER hCluster, LPCWSTR lpszNetworkName);
HNODE WINAPI OpenClusterNode(HCLUSTER hCluster, LPCWSTR lpszNodeName);
HRESOURCE WINAPI OpenClusterResource(HCLUSTER hCluster, LPCWSTR lpszResourceName);
HCHANGE WINAPI CreateClusterNotifyPort(HCHANGE hChange, HCLUSTER hCluster, DWORD dwFilter, DWORD_PTR dwNotifyKey);
DWORD WINAPI RegisterClusterNotify(HCHANGE hChange, DWORD dwFilterType, HANDLE hObject, DWORD_PTR dwNotifyKey);
DWORD WINAPI GetClusterNotify(HCHANGE hChange, DWORD_PTR *lpdwNotifyKey, LPDWORD lpdwFilterType,
                              LPWSTR lpszName, LPDWORD lpcchName, DWORD dwMilliseconds);
HKEY WINAPI GetClusterKey(HCLUSTER hCluster, REGSAM samDesired);
LONG WINAPI ClusterRegCloseKey(HKEY hKey);
LONG WINAPI ClusterRegOpenKey(HKEY hKey, LPCWSTR lpszSubKey, REGSAM samDesired, PHKEY phkResult);
LONG WINAPI ClusterRegQueryValue(HKEY hKey, LPCWSTR lpszValueName, LPDWORD lpdwValueType,
                                 LPBYTE lpData, LPDWORD lpcbData);
LONG WINAPI ClusterRegSetValue(HKEY hKey, LPCWSTR lpszValueName, DWORD dwType,
                               const BYTE *lpData, DWORD cbData);
DWORD WINAPI IsFileOnClusterSharedVolume(LPCWSTR lpszPathName, PBOOL pbVolumeIsCSV);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_CLUSAPI_H */
