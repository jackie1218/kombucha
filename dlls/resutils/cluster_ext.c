/*
 * Extended cluster utilities: Crypto, Health Faults, CSV/Volume, Tasks, File Shares, Storage Spaces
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

#include "resutils_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(resutils);

/* ==================== Cluster Cryptographic Provider ==================== */

#define CLUSCRYPT_MAGIC 0x43525950 /* 'CRYP' */
#define CLUSCRYPT_BLOB_MAGIC 0x43424c42 /* 'CBLB' */

struct clus_crypt_provider
{
    DWORD  magic;
    DWORD  type;
    DWORD  flags;
    DWORD  key_seed;
    LPWSTR resource_name;
    LPWSTR property_name;
};

struct clus_crypt_blob_header
{
    DWORD magic;
    DWORD orig_size;
    DWORD seed;
};

static DWORD compute_seed(LPCWSTR s1, LPCWSTR s2)
{
    DWORD h = 0x811c9dc5u;
    const WCHAR *p;

    if (s1)
    {
        for (p = s1; *p; p++)
            h = (h ^ (DWORD)*p) * 0x01000193u;
    }
    if (s2)
    {
        for (p = s2; *p; p++)
            h = (h ^ (DWORD)*p) * 0x01000193u;
    }
    return h ? h : 0x5a5a5a5au;
}

static void xor_stream_transform(BYTE *dst, const BYTE *src, DWORD len, DWORD seed)
{
    DWORD state = seed;
    DWORD i;

    for (i = 0; i < len; i++)
    {
        state = state * 1664525u + 1013904223u;
        dst[i] = src[i] ^ (BYTE)(state >> 24);
    }
}

HCLUSCRYPTPROVIDER WINAPI OpenClusterCryptProviderEx(LPCWSTR lpszResource, LPCWSTR lpszProperty,
                                                     DWORD dwType, DWORD dwFlags, DWORD dwDesiredAccess)
{
    struct clus_crypt_provider *prov;

    TRACE("(%s, %s, %lu, %#lx, %#lx)\n", debugstr_w(lpszResource), debugstr_w(lpszProperty),
          dwType, dwFlags, dwDesiredAccess);

    if (!lpszResource || !lpszProperty)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    prov = LocalAlloc(LPTR, sizeof(*prov));
    if (!prov)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    prov->magic = CLUSCRYPT_MAGIC;
    prov->type = dwType;
    prov->flags = dwFlags;
    prov->resource_name = ResUtilDupString(lpszResource);
    prov->property_name = ResUtilDupString(lpszProperty);
    if (!prov->resource_name || !prov->property_name)
    {
        LocalFree(prov->resource_name);
        LocalFree(prov->property_name);
        LocalFree(prov);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    prov->key_seed = compute_seed(lpszResource, lpszProperty);
    return prov;
}

HCLUSCRYPTPROVIDER WINAPI OpenClusterCryptProvider(LPCWSTR lpszResource, LPCWSTR lpszProperty,
                                                   DWORD dwType, DWORD dwFlags)
{
    return OpenClusterCryptProviderEx(lpszResource, lpszProperty, dwType, dwFlags, CLUS_ACCESS_ALL);
}

DWORD WINAPI CloseClusterCryptProvider(HCLUSCRYPTPROVIDER hClusCryptProvider)
{
    struct clus_crypt_provider *prov = hClusCryptProvider;

    TRACE("(%p)\n", hClusCryptProvider);

    if (!prov || prov->magic != CLUSCRYPT_MAGIC)
        return ERROR_INVALID_HANDLE;

    prov->magic = 0;
    LocalFree(prov->resource_name);
    LocalFree(prov->property_name);
    LocalFree(prov);
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterEncrypt(HCLUSCRYPTPROVIDER hClusCryptProvider, PBYTE pData, DWORD cbData,
                            PBYTE *ppData, PDWORD pcbData)
{
    struct clus_crypt_provider *prov = hClusCryptProvider;
    struct clus_crypt_blob_header *hdr;
    PBYTE out;

    TRACE("(%p, %p, %lu, %p, %p)\n", hClusCryptProvider, pData, cbData, ppData, pcbData);

    if (!prov || prov->magic != CLUSCRYPT_MAGIC)
        return ERROR_INVALID_HANDLE;
    if (!ppData || !pcbData || (cbData && !pData))
        return ERROR_INVALID_PARAMETER;

    *ppData = NULL;
    *pcbData = 0;

    out = LocalAlloc(LMEM_FIXED, sizeof(*hdr) + cbData);
    if (!out)
        return ERROR_NOT_ENOUGH_MEMORY;

    hdr = (struct clus_crypt_blob_header *)out;
    hdr->magic = CLUSCRYPT_BLOB_MAGIC;
    hdr->orig_size = cbData;
    hdr->seed = prov->key_seed;

    if (cbData)
        xor_stream_transform(out + sizeof(*hdr), pData, cbData, prov->key_seed);

    *ppData = out;
    *pcbData = sizeof(*hdr) + cbData;
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterDecrypt(HCLUSCRYPTPROVIDER hClusCryptProvider, PBYTE pData, DWORD cbData,
                            PBYTE *ppData, PDWORD pcbData)
{
    struct clus_crypt_provider *prov = hClusCryptProvider;
    const struct clus_crypt_blob_header *hdr;
    PBYTE out;

    TRACE("(%p, %p, %lu, %p, %p)\n", hClusCryptProvider, pData, cbData, ppData, pcbData);

    if (!prov || prov->magic != CLUSCRYPT_MAGIC)
        return ERROR_INVALID_HANDLE;
    if (!pData || cbData < sizeof(*hdr) || !ppData || !pcbData)
        return ERROR_INVALID_PARAMETER;

    *ppData = NULL;
    *pcbData = 0;

    hdr = (const struct clus_crypt_blob_header *)pData;
    if (hdr->magic != CLUSCRYPT_BLOB_MAGIC || hdr->orig_size != cbData - sizeof(*hdr) ||
        hdr->seed != prov->key_seed)
        return ERROR_INVALID_DATA;

    out = LocalAlloc(LMEM_FIXED, hdr->orig_size ? hdr->orig_size : 1);
    if (!out)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (hdr->orig_size)
        xor_stream_transform(out, pData + sizeof(*hdr), hdr->orig_size, prov->key_seed);

    *ppData = out;
    *pcbData = hdr->orig_size;
    return ERROR_SUCCESS;
}

DWORD WINAPI FreeClusterCrypt(PVOID pData)
{
    TRACE("(%p)\n", pData);

    if (!pData)
        return ERROR_INVALID_PARAMETER;

    LocalFree(pData);
    return ERROR_SUCCESS;
}

/* ==================== Cluster Health Faults ==================== */

DWORD WINAPI InitializeClusterHealthFault(CLUSTER_HEALTH_FAULT *clusterHealthFault)
{
    TRACE("(%p)\n", clusterHealthFault);

    if (!clusterHealthFault)
        return ERROR_INVALID_PARAMETER;

    memset(clusterHealthFault, 0, sizeof(*clusterHealthFault));
    return ERROR_SUCCESS;
}

DWORD WINAPI InitializeClusterHealthFaultArray(CLUSTER_HEALTH_FAULT_ARRAY *clusterHealthFaultArray)
{
    TRACE("(%p)\n", clusterHealthFaultArray);

    if (!clusterHealthFaultArray)
        return ERROR_INVALID_PARAMETER;

    clusterHealthFaultArray->numFaults = 0;
    clusterHealthFaultArray->faults = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI FreeClusterHealthFault(CLUSTER_HEALTH_FAULT *clusterHealthFault)
{
    TRACE("(%p)\n", clusterHealthFault);

    if (!clusterHealthFault)
        return ERROR_INVALID_PARAMETER;

    LocalFree(clusterHealthFault->Id);
    LocalFree(clusterHealthFault->Description);
    LocalFree(clusterHealthFault->Provider);
    return InitializeClusterHealthFault(clusterHealthFault);
}

DWORD WINAPI FreeClusterHealthFaultArray(CLUSTER_HEALTH_FAULT_ARRAY *clusterHealthFaultArray)
{
    DWORD i;

    TRACE("(%p)\n", clusterHealthFaultArray);

    if (!clusterHealthFaultArray)
        return ERROR_INVALID_PARAMETER;

    if (clusterHealthFaultArray->faults)
    {
        for (i = 0; i < clusterHealthFaultArray->numFaults; i++)
            FreeClusterHealthFault(&clusterHealthFaultArray->faults[i]);
        LocalFree(clusterHealthFaultArray->faults);
    }

    return InitializeClusterHealthFaultArray(clusterHealthFaultArray);
}

DWORD WINAPI ClusAddClusterHealthFault(HCLUSTER hCluster, CLUSTER_HEALTH_FAULT *fault, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", hCluster, fault, flags);

    if (!hCluster || !fault || !fault->Id)
        return ERROR_INVALID_PARAMETER;

    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusGetClusterHealthFaults(HCLUSTER hCluster, CLUSTER_HEALTH_FAULT_ARRAY *faultArray, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", hCluster, faultArray, flags);

    if (!faultArray)
        return ERROR_INVALID_PARAMETER;

    InitializeClusterHealthFaultArray(faultArray);
    if (!hCluster)
        return ERROR_INVALID_HANDLE;

    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusRemoveClusterHealthFault(HCLUSTER hCluster, LPCWSTR id, DWORD flags)
{
    TRACE("(%p, %s, %#lx)\n", hCluster, debugstr_w(id), flags);

    if (!id)
        return ERROR_INVALID_PARAMETER;
    if (!hCluster)
        return ERROR_INVALID_HANDLE;

    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Cluster Shared Volume (CSV) & Disk Utilities ==================== */

DWORD WINAPI ClusterClearBackupStateForSharedVolume(LPCWSTR lpszVolumeName)
{
    TRACE("(%s)\n", debugstr_w(lpszVolumeName));
    return ClusterSharedVolumeClearBackupState(lpszVolumeName);
}

BOOL WINAPI ClusterGetVolumePathName(LPCWSTR lpszFileName, LPWSTR lpszVolumePathName, DWORD cchBufferLength)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(lpszFileName), lpszVolumePathName, cchBufferLength);
    return GetVolumePathNameW(lpszFileName, lpszVolumePathName, cchBufferLength);
}

BOOL WINAPI ClusterGetVolumeNameForVolumeMountPoint(LPCWSTR lpszVolumeMountPoint, LPWSTR lpszVolumeName,
                                                    DWORD cchBufferLength)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(lpszVolumeMountPoint), lpszVolumeName, cchBufferLength);

    if (!lpszVolumeMountPoint || !lpszVolumeName || !cchBufferLength)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return GetVolumeNameForVolumeMountPointW(lpszVolumeMountPoint, lpszVolumeName, cchBufferLength);
}

BOOL WINAPI ClusterIsPathOnSharedVolume(LPCWSTR lpszPathName)
{
    BOOL is_csv = FALSE;
    DWORD err;

    TRACE("(%s)\n", debugstr_w(lpszPathName));

    if (!lpszPathName)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    err = IsFileOnClusterSharedVolume(lpszPathName, &is_csv);
    if (err != ERROR_SUCCESS)
    {
        SetLastError(err);
        return FALSE;
    }

    return is_csv;
}

DWORD WINAPI ClusterIsClusterDisk(LPCWSTR lpszPath, BOOL *pbIsClusterDisk, BOOL *pbIsSharedVolume)
{
    WCHAR vol_path[MAX_PATH];

    TRACE("(%s, %p, %p)\n", debugstr_w(lpszPath), pbIsClusterDisk, pbIsSharedVolume);

    if (!pbIsClusterDisk || !pbIsSharedVolume)
        return ERROR_INVALID_PARAMETER;

    *pbIsClusterDisk = FALSE;
    *pbIsSharedVolume = FALSE;

    if (!lpszPath)
        return ERROR_INVALID_PARAMETER;

    if (ClusterIsPathOnSharedVolume(lpszPath))
    {
        *pbIsClusterDisk = TRUE;
        *pbIsSharedVolume = TRUE;
        return ERROR_SUCCESS;
    }

    if (!GetVolumePathNameW(lpszPath, vol_path, ARRAY_SIZE(vol_path)))
        return GetLastError();

    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterPrepareSharedVolumeForBackup(LPCWSTR lpszFileName, LPWSTR lpszVolumePathName,
                                                 LPDWORD lpcchVolumePathName, LPWSTR lpszVolumeName,
                                                 LPDWORD lpcchVolumeName)
{
    DWORD flags = 0, err;

    TRACE("(%s, %p, %p, %p, %p)\n", debugstr_w(lpszFileName), lpszVolumePathName,
          lpcchVolumePathName, lpszVolumeName, lpcchVolumeName);

    if (!lpszFileName || !lpszVolumePathName || !lpcchVolumePathName ||
        !lpszVolumeName || !lpcchVolumeName)
        return ERROR_INVALID_PARAMETER;

    err = GetClusterSharedVolumeNameForFile(lpszFileName, lpszVolumePathName, *lpcchVolumePathName,
                                            lpszVolumeName, *lpcchVolumeName, &flags);
    if (err == ERROR_SUCCESS)
    {
        *lpcchVolumePathName = lstrlenW(lpszVolumePathName) + 1;
        *lpcchVolumeName = lstrlenW(lpszVolumeName) + 1;
    }
    return err;
}

BOOL WINAPI ClusterSharedVolumeCheckSnapshotPresence(LPCWSTR lpszVolumeName)
{
    TRACE("(%s)\n", debugstr_w(lpszVolumeName));
    return FALSE;
}

HANDLE WINAPI ClusterSharedVolumeCreateSnapshot(LPCWSTR lpszVolumeName, LPWSTR lpszSnapshotPath)
{
    TRACE("(%s, %p)\n", debugstr_w(lpszVolumeName), lpszSnapshotPath);

    if (!lpszVolumeName)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI ClusterSharedVolumeReleaseSnapshot(HANDLE hSnapshot)
{
    TRACE("(%p)\n", hSnapshot);

    if (!hSnapshot)
        return FALSE;

    SetLastError(ERROR_INVALID_HANDLE);
    return FALSE;
}

/* ==================== Cluster Scheduled Tasks ==================== */

void WINAPI ClusterFreeTaskInfo(PCLUSTER_TASK_INFO pTaskInfo)
{
    TRACE("(%p)\n", pTaskInfo);

    if (!pTaskInfo)
        return;

    LocalFree(pTaskInfo->lpszName);
    pTaskInfo->lpszName = NULL;
    LocalFree(pTaskInfo->lpszDescription);
    pTaskInfo->lpszDescription = NULL;
    LocalFree(pTaskInfo->lpszApplicationName);
    pTaskInfo->lpszApplicationName = NULL;
    LocalFree(pTaskInfo->lpszApplicationParams);
    pTaskInfo->lpszApplicationParams = NULL;
    LocalFree(pTaskInfo->lpszResource);
    pTaskInfo->lpszResource = NULL;
    LocalFree(pTaskInfo->lpszCurrentDirectory);
    pTaskInfo->lpszCurrentDirectory = NULL;
    LocalFree(pTaskInfo->pTriggerArray);
    pTaskInfo->pTriggerArray = NULL;
    pTaskInfo->pNext = NULL;
    LocalFree(pTaskInfo);
}

void WINAPI ClusterFreeTaskList(PCLUSTER_TASK_LIST pTaskList)
{
    PCLUSTER_TASK_INFO cur, next;

    TRACE("(%p)\n", pTaskList);

    if (!pTaskList)
        return;

    cur = pTaskList->pFirst;
    while (cur)
    {
        next = cur->pNext;
        ClusterFreeTaskInfo(cur);
        cur = next;
    }
    LocalFree(pTaskList);
}

HRESULT WINAPI ClusterEnumTasks(LPCWSTR lpszClusterName, PCLUSTER_TASK_LIST *ppTaskList)
{
    TRACE("(%s, %p)\n", debugstr_w(lpszClusterName), ppTaskList);

    if (!ppTaskList)
        return E_INVALIDARG;

    *ppTaskList = NULL;
    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterGetTaskNode(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                  LPWSTR lpszNodeName, LPDWORD pcchNodeName)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName),
          lpszNodeName, pcchNodeName);

    if (!lpszTaskName || !lpszNodeName || !pcchNodeName)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskQuery(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                PCLUSTER_TASK_INFO *ppTaskInfo)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName), ppTaskInfo);

    if (!lpszTaskName || !ppTaskInfo)
        return E_INVALIDARG;

    *ppTaskInfo = NULL;
    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskDelete(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName)
{
    TRACE("(%s, %s)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName));

    if (!lpszTaskName)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskDelete_TS_V1(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName)
{
    TRACE("(%s, %s)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName));

    if (!lpszTaskName)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskExists_TS_V1(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                       LPWSTR lpszResourceName, LPDWORD pcchResourceName)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName),
          lpszResourceName, pcchResourceName);

    if (!lpszTaskName)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskCreateFromXML(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                        DWORD dwTaskType, LPCWSTR lpszResourceName, LPCWSTR lpszXml)
{
    TRACE("(%s, %s, %lu, %s, %p)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName),
          dwTaskType, debugstr_w(lpszResourceName), lpszXml);

    if (!lpszTaskName || !lpszXml)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskCreateFromXMLFile(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                            DWORD dwTaskType, LPCWSTR lpszResourceName,
                                            LPCWSTR lpszXmlFile)
{
    TRACE("(%s, %s, %lu, %s, %s)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName),
          dwTaskType, debugstr_w(lpszResourceName), debugstr_w(lpszXmlFile));

    if (!lpszTaskName || !lpszXmlFile)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskChangeFromXML(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName, LPCWSTR lpszXml)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName), lpszXml);

    if (!lpszTaskName || !lpszXml)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskChangeFromXMLFile(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                            LPCWSTR lpszXmlFile)
{
    TRACE("(%s, %s, %s)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName), debugstr_w(lpszXmlFile));

    if (!lpszTaskName || !lpszXmlFile)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskCreate_TS_V1(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName, DWORD dwTaskType,
                                       LPCWSTR lpszDescription, LPCWSTR lpszApplicationName,
                                       LPCWSTR lpszApplicationParams, DWORD dwTriggerCount,
                                       PVOID pTriggerArray, DWORD cbTriggerArraySize,
                                       LPCWSTR lpszCurrentDirectory)
{
    TRACE("(%s, %s, %lu, %s, %s, %s, %lu, %p, %lu, %s)\n", debugstr_w(lpszClusterName),
          debugstr_w(lpszTaskName), dwTaskType, debugstr_w(lpszDescription),
          debugstr_w(lpszApplicationName), debugstr_w(lpszApplicationParams),
          dwTriggerCount, pTriggerArray, cbTriggerArraySize, debugstr_w(lpszCurrentDirectory));

    if (dwTriggerCount > 48)
        return 0x8004131d; /* SCHED_E_TOO_MANY_TRIGGERS */

    if (dwTaskType != 4 || !lpszTaskName || !lpszApplicationName || !lpszApplicationParams ||
        !pTriggerArray || cbTriggerArraySize != dwTriggerCount * 48 || !lpszCurrentDirectory)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

HRESULT WINAPI ClusterTaskChange_TS_V1(LPCWSTR lpszClusterName, LPCWSTR lpszTaskName,
                                       DWORD dwTriggerCount, PVOID pTriggerArray,
                                       DWORD cbTriggerArraySize)
{
    TRACE("(%s, %s, %lu, %p, %lu)\n", debugstr_w(lpszClusterName), debugstr_w(lpszTaskName),
          dwTriggerCount, pTriggerArray, cbTriggerArraySize);

    if (dwTriggerCount > 48)
        return 0x8004131d; /* SCHED_E_TOO_MANY_TRIGGERS */

    if (!lpszTaskName || !pTriggerArray || cbTriggerArraySize != dwTriggerCount * 48)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CLUSTER_NODE_NOT_FOUND);
}

/* ==================== Cluster File Shares ==================== */

DWORD WINAPI ClusterFileShareCreate(DWORD dwFlags, LPCWSTR lpszServerName, LPCWSTR lpszShareName,
                                    LPCWSTR lpszPath, LPCWSTR lpszRemark, LPCWSTR lpszScopeName,
                                    LPCWSTR lpszSecurityDescriptor, PVOID pSecurityDescriptor,
                                    DWORD dwShareType, DWORD dwMaxUses, DWORD dwPermissions,
                                    DWORD dwShareFlags, DWORD dwCaTimeout)
{
    TRACE("(%#lx, %s, %s, %s, %s, %s, %s, %p, %lu, %lu, %#lx, %#lx, %lu)\n",
          dwFlags, debugstr_w(lpszServerName), debugstr_w(lpszShareName), debugstr_w(lpszPath),
          debugstr_w(lpszRemark), debugstr_w(lpszScopeName), debugstr_w(lpszSecurityDescriptor),
          pSecurityDescriptor, dwShareType, dwMaxUses, dwPermissions, dwShareFlags, dwCaTimeout);

    if (!lpszServerName || !lpszShareName || !lpszPath)
        return ERROR_INVALID_PARAMETER;

    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterFileShareDelete(DWORD dwFlags, LPCWSTR lpszServerName, LPCWSTR lpszShareName)
{
    TRACE("(%#lx, %s, %s)\n", dwFlags, debugstr_w(lpszServerName), debugstr_w(lpszShareName));

    if (!lpszServerName || !lpszShareName)
        return ERROR_INVALID_PARAMETER;

    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterFileShareUpdate(DWORD dwFlags, LPCWSTR lpszServerName, LPCWSTR lpszShareName,
                                    LPCWSTR lpszRemark, LPCWSTR lpszSecurityDescriptor,
                                    PVOID pSecurityDescriptor, DWORD dwMaxUses, DWORD dwPermissions,
                                    DWORD dwShareFlags, DWORD dwCaTimeout, DWORD dwUpdateFlags)
{
    TRACE("(%#lx, %s, %s, %s, %s, %p, %lu, %#lx, %#lx, %lu, %#lx)\n",
          dwFlags, debugstr_w(lpszServerName), debugstr_w(lpszShareName), debugstr_w(lpszRemark),
          debugstr_w(lpszSecurityDescriptor), pSecurityDescriptor, dwMaxUses, dwPermissions,
          dwShareFlags, dwCaTimeout, dwUpdateFlags);

    if (!lpszServerName || !lpszShareName)
        return ERROR_INVALID_PARAMETER;

    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Cluster Storage Spaces ==================== */

HRESULT WINAPI CreateClusterStorageSpacesClustering(PVOID pUnknown, PVOID *ppv)
{
    TRACE("(%p, %p)\n", pUnknown, ppv);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    return E_NOINTERFACE;
}

HRESULT WINAPI CreateClusterStorageSpacesResourceLocator(PVOID *ppv)
{
    TRACE("(%p)\n", ppv);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    return E_NOINTERFACE;
}

HRESULT WINAPI CreateClusterStorageSpacesSubProvider(PVOID pUnknown, PVOID *ppv)
{
    TRACE("(%p, %p)\n", pUnknown, ppv);

    if (!ppv)
        return E_POINTER;

    *ppv = NULL;
    return E_NOINTERFACE;
}
