/*
 * Failover Cluster API - Registry, Batch, KeyValueStore, and Notification APIs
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

/* ==================== Notification Ports ==================== */

HCHANGE WINAPI CreateClusterNotifyPort(HCHANGE hChange, HCLUSTER hCluster, DWORD dwFilter, DWORD_PTR dwNotifyKey)
{
    struct _HCHANGE *port;

    TRACE("(%p, %p, %#lx, %Ix)\n", hChange, hCluster, dwFilter, dwNotifyKey);

    if (hChange != INVALID_HANDLE_VALUE)
    {
        if (!is_valid_hchange(hChange))
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return NULL;
        }
        return hChange;
    }

    if (hCluster && !is_valid_handle(hCluster))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    port = LocalAlloc(LPTR, sizeof(*port));
    if (!port)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    port->magic = CLUS_MAGIC_CHANGE;
    port->event = CreateEventW(NULL, TRUE, FALSE, NULL);
    port->is_v2 = FALSE;
    return port;
}

HCHANGE WINAPI CreateClusterNotifyPortV2(HCHANGE hChange, HCLUSTER hCluster, PNOTIFY_FILTER_AND_TYPE pcFilters,
                                         DWORD dwFilterCount, DWORD_PTR dwNotifyKey)
{
    struct _HCHANGE *port;

    TRACE("(%p, %p, %p, %lu, %Ix)\n", hChange, hCluster, pcFilters, dwFilterCount, dwNotifyKey);

    if (hChange != INVALID_HANDLE_VALUE)
    {
        if (!is_valid_hchange(hChange))
        {
            SetLastError(ERROR_INVALID_HANDLE);
            return NULL;
        }
        return hChange;
    }

    port = LocalAlloc(LPTR, sizeof(*port));
    if (!port)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    port->magic = CLUS_MAGIC_CHANGE;
    port->event = CreateEventW(NULL, TRUE, FALSE, NULL);
    port->is_v2 = TRUE;
    return port;
}

BOOL WINAPI CloseClusterNotifyPort(HCHANGE hChange)
{
    TRACE("(%p)\n", hChange);

    if (!is_valid_hchange(hChange))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    hChange->magic = 0;
    if (hChange->event)
        CloseHandle(hChange->event);
    LocalFree(hChange);
    return TRUE;
}

DWORD WINAPI GetNotifyEventHandle(HCHANGE hChange, HANDLE *phEvent)
{
    if (!is_valid_hchange(hChange)) return ERROR_INVALID_HANDLE;
    if (!phEvent) return ERROR_INVALID_PARAMETER;
    *phEvent = hChange->event;
    return ERROR_SUCCESS;
}

DWORD WINAPI RegisterClusterNotify(HCHANGE hChange, DWORD dwFilterType, HANDLE hObject, DWORD_PTR dwNotifyKey)
{
    if (!is_valid_hchange(hChange)) return ERROR_INVALID_HANDLE;
    if (!is_valid_handle(hObject)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RegisterClusterNotifyV2(HCHANGE hChange, NOTIFY_FILTER_AND_TYPE Filter, HANDLE hObject, DWORD_PTR dwNotifyKey)
{
    if (!is_valid_hchange(hChange)) return ERROR_INVALID_HANDLE;
    if (!is_valid_handle(hObject)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI RegisterClusterResourceTypeNotifyV2(HCHANGE hChange, HCLUSTER hCluster, LONGLONG Flags,
                                                 LPCWSTR resTypeName, DWORD_PTR dwNotifyKey)
{
    if (!is_valid_hchange(hChange) || !is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    if (!resTypeName) return ERROR_INVALID_PARAMETER;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI GetClusterNotify(HCHANGE hChange, DWORD_PTR *lpdwNotifyKey, LPDWORD lpdwFilterType,
                              LPWSTR lpszName, LPDWORD lpcchName, DWORD dwMilliseconds)
{
    if (!is_valid_hchange(hChange)) return ERROR_INVALID_HANDLE;
    if (hChange->event && dwMilliseconds)
        WaitForSingleObject(hChange->event, dwMilliseconds);
    return WAIT_TIMEOUT;
}

DWORD WINAPI GetClusterNotifyV2(HCHANGE hChange, DWORD_PTR *lpdwNotifyKey, PNOTIFY_FILTER_AND_TYPE pFilterAndType,
                                BYTE *buffer, LPDWORD lpbBufferSize, LPWSTR lpszObjectId, LPDWORD lpcchObjectId,
                                LPWSTR lpszParentId, LPDWORD lpcchParentId, LPWSTR lpszName, LPDWORD lpcchName,
                                LPWSTR lpszType, LPDWORD lpcchType, DWORD dwMilliseconds)
{
    if (!is_valid_hchange(hChange)) return ERROR_INVALID_HANDLE;
    if (hChange->event && dwMilliseconds)
        WaitForSingleObject(hChange->event, dwMilliseconds);
    return WAIT_TIMEOUT;
}

/* ==================== Cluster Registry Key Openers ==================== */

HKEY WINAPI GetClusterKey(HCLUSTER hCluster, REGSAM samDesired)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HKEY WINAPI GetClusterGroupKey(HGROUP hGroup, REGSAM samDesired)
{
    if (!is_valid_handle(hGroup)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HKEY WINAPI GetClusterNodeKey(HNODE hNode, REGSAM samDesired)
{
    if (!is_valid_handle(hNode)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HKEY WINAPI GetClusterResourceKey(HRESOURCE hResource, REGSAM samDesired)
{
    if (!is_valid_handle(hResource)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HKEY WINAPI GetClusterResourceTypeKey(HCLUSTER hCluster, LPCWSTR lpszTypeName, REGSAM samDesired)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (!lpszTypeName) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

HKEY WINAPI GetClusterNetworkKey(HNETWORK hNetwork, REGSAM samDesired)
{
    if (!is_valid_handle(hNetwork)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NETWORK_NOT_FOUND);
    return NULL;
}

HKEY WINAPI GetClusterNetInterfaceKey(HNETINTERFACE hNetInterface, REGSAM samDesired)
{
    if (!is_valid_handle(hNetInterface)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NETINTERFACE_NOT_FOUND);
    return NULL;
}

/* ==================== Cluster Registry Operations ==================== */

LONG WINAPI ClusterRegCloseKey(HKEY hKey)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegCreateKey(HKEY hKey, LPCWSTR lpszSubKey, DWORD dwOptions, REGSAM samDesired,
                                LPSECURITY_ATTRIBUTES lpSecurityAttributes, PHKEY phkResult, LPDWORD lpdwDisposition)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!lpszSubKey || !phkResult) return ERROR_INVALID_PARAMETER;
    *phkResult = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegCreateKeyEx(HKEY hKey, LPCWSTR lpszSubKey, DWORD dwOptions, REGSAM samDesired,
                                  LPSECURITY_ATTRIBUTES lpSecurityAttributes, PHKEY phkResult,
                                  LPDWORD lpdwDisposition, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!lpszSubKey || !phkResult) return ERROR_INVALID_PARAMETER;
    *phkResult = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegCreateKeyForceSync(HKEY hKey, LPCWSTR lpszSubKey, DWORD dwOptions, REGSAM samDesired)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegOpenKey(HKEY hKey, LPCWSTR lpszSubKey, REGSAM samDesired, PHKEY phkResult)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!phkResult) return ERROR_INVALID_PARAMETER;
    *phkResult = NULL;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegDeleteKey(HKEY hKey, LPCWSTR lpszSubKey)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!lpszSubKey) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegDeleteKeyEx(HKEY hKey, LPCWSTR lpszSubKey, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!lpszSubKey) return ERROR_INVALID_PARAMETER;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegDeleteKeyForceSync(HKEY hKey, LPCWSTR lpszSubKey)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegDeleteValue(HKEY hKey, LPCWSTR lpszValueName)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegDeleteValueEx(HKEY hKey, LPCWSTR lpszValueName, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegDeleteValueForceSync(HKEY hKey, LPCWSTR lpszValueName)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegEnumKey(HKEY hKey, DWORD dwIndex, LPWSTR lpszName, LPDWORD lpcchName, PFILETIME lpftLastWriteTime)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

LONG WINAPI ClusterRegEnumValue(HKEY hKey, DWORD dwIndex, LPWSTR lpszValueName, LPDWORD lpcchValueName,
                                LPDWORD lpdwType, LPBYTE lpData, LPDWORD lpcbData)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

LONG WINAPI ClusterRegQueryInfoKey(HKEY hKey, LPDWORD lpcSubKeys, LPDWORD lpcchMaxSubKeyLen, LPDWORD lpcValues,
                                   LPDWORD lpcchMaxValueNameLen, LPDWORD lpcbMaxValueLen,
                                   LPDWORD lpcbSecurityDescriptor, PFILETIME lpftLastWriteTime)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegQueryValue(HKEY hKey, LPCWSTR lpszValueName, LPDWORD lpdwValueType, LPBYTE lpData, LPDWORD lpcbData)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI ClusterRegQueryAllValues(HKEY hKey, PVOID *ppValues, LPDWORD lpcbValues)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegSetValue(HKEY hKey, LPCWSTR lpszValueName, DWORD dwType, const BYTE *lpData, DWORD cbData)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegSetValueEx(HKEY hKey, LPCWSTR lpszValueName, DWORD dwType, const BYTE *lpData, DWORD cbData, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegSetValueForceSync(HKEY hKey, LPCWSTR lpszValueName, DWORD dwType, const BYTE *lpData, DWORD cbData)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegGetKeySecurity(HKEY hKey, SECURITY_INFORMATION RequestedInformation,
                                     PSECURITY_DESCRIPTOR pSecurityDescriptor, LPDWORD lpcbSecurityDescriptor)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegSetKeySecurity(HKEY hKey, SECURITY_INFORMATION SecurityInformation, PSECURITY_DESCRIPTOR pSecurityDescriptor)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegSetKeySecurityEx(HKEY hKey, SECURITY_INFORMATION SecurityInformation,
                                       PSECURITY_DESCRIPTOR pSecurityDescriptor, LPCWSTR lpszReason)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegSyncDatabase(HCLUSTER hCluster, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

/* ==================== Cluster Registry Batch APIs ==================== */

LONG WINAPI ClusterRegCreateBatch(HKEY hKey, HREGBATCH *pHREGBATCH)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!pHREGBATCH) return ERROR_INVALID_PARAMETER;
    *pHREGBATCH = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegBatchAddCommand(HREGBATCH hRegBatch, DWORD dwCommand, LPCWSTR wzName, DWORD dwOptions,
                                      const void *lpData, DWORD cbData)
{
    if (!is_valid_handle(hRegBatch)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegCloseBatch(HREGBATCH hRegBatch, BOOL bCommit, INT *failedCommandNumber)
{
    if (!is_valid_handle(hRegBatch)) return ERROR_INVALID_HANDLE;
    if (failedCommandNumber) *failedCommandNumber = 0;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegCloseBatchEx(HREGBATCH hRegBatch, DWORD flags, INT *failedCommandNumber)
{
    if (!is_valid_handle(hRegBatch)) return ERROR_INVALID_HANDLE;
    if (failedCommandNumber) *failedCommandNumber = 0;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegCreateBatchNotifyPort(HKEY hKey, HREGBATCHPORT *phBatchNotifyPort)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!phBatchNotifyPort) return ERROR_INVALID_PARAMETER;
    *phBatchNotifyPort = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegCloseBatchNotifyPort(HREGBATCHPORT hBatchNotifyPort)
{
    if (!is_valid_handle(hBatchNotifyPort)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegGetBatchNotification(HREGBATCHPORT hBatchNotify, HREGBATCHNOTIFICATION *phBatchNotification)
{
    if (!is_valid_handle(hBatchNotify)) return ERROR_INVALID_HANDLE;
    if (!phBatchNotification) return ERROR_INVALID_PARAMETER;
    *phBatchNotification = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegBatchReadCommand(HREGBATCHNOTIFICATION hBatchNotification, PVOID pBatchCommand)
{
    if (!is_valid_handle(hBatchNotification)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

LONG WINAPI ClusterRegBatchCloseNotification(HREGBATCHNOTIFICATION hBatchNotification)
{
    if (!is_valid_handle(hBatchNotification)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegCreateReadBatch(HKEY hKey, HREGREADBATCH *phRegReadBatch)
{
    if (!is_valid_handle(hKey)) return ERROR_INVALID_HANDLE;
    if (!phRegReadBatch) return ERROR_INVALID_PARAMETER;
    *phRegReadBatch = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegReadBatchAddCommand(HREGREADBATCH hRegReadBatch, LPCWSTR wzSubkeyName, LPCWSTR wzValueName)
{
    if (!is_valid_handle(hRegReadBatch)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

LONG WINAPI ClusterRegCloseReadBatch(HREGREADBATCH hRegReadBatch, HREGREADBATCHREPLY *phRegReadBatchReply)
{
    if (!is_valid_handle(hRegReadBatch)) return ERROR_INVALID_HANDLE;
    if (phRegReadBatchReply) *phRegReadBatchReply = NULL;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegCloseReadBatchEx(HREGREADBATCH hRegReadBatch, DWORD flags, HREGREADBATCHREPLY *phRegReadBatchReply)
{
    if (!is_valid_handle(hRegReadBatch)) return ERROR_INVALID_HANDLE;
    if (phRegReadBatchReply) *phRegReadBatchReply = NULL;
    return ERROR_SUCCESS;
}

LONG WINAPI ClusterRegReadBatchReplyNextCommand(HREGREADBATCHREPLY hRegReadBatchReply, PVOID pBatchCommand)
{
    if (!is_valid_handle(hRegReadBatchReply)) return ERROR_INVALID_HANDLE;
    return ERROR_NO_MORE_ITEMS;
}

LONG WINAPI ClusterRegCloseReadBatchReply(HREGREADBATCHREPLY hRegReadBatchReply)
{
    if (!is_valid_handle(hRegReadBatchReply)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

/* ==================== Key-Value Store APIs ==================== */

HKEYVALUESTORE WINAPI OpenKeyValueStore(HCLUSTER hCluster, LPCWSTR lpszManagerName, LPCWSTR lpszStoreName)
{
    if (!is_valid_handle(hCluster)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    SetLastError(ERROR_CLUSTER_NODE_NOT_FOUND);
    return NULL;
}

BOOL WINAPI CloseKeyValueStore(HKEYVALUESTORE hKeyValueStore)
{
    if (!is_valid_handle(hKeyValueStore)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return TRUE;
}

DWORD WINAPI ClusterCreateKeyValueStoreManager(HCLUSTER hCluster, LPCWSTR lpszName, LPCWSTR lpszPath, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterDeleteKeyValueStoreManager(HCLUSTER hCluster, LPCWSTR lpszName, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetKeyValueStoreManagers(HCLUSTER hCluster, DWORD dwFlags, PVOID pManagers)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterCreateKeyValueStore(HCLUSTER hCluster, LPCWSTR lpszManagerName, LPCWSTR lpszStoreName, DWORD dwType, DWORD dwFlags)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterDeleteKeyValueStore(HCLUSTER hCluster, LPCWSTR lpszStoreName)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterGetKeyValueStores(HCLUSTER hCluster, LPCWSTR lpszManagerName, DWORD dwFlags, PVOID pStores)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterBackupKeyValueStore(HCLUSTER hCluster, LPCWSTR lpszStoreName, LPCWSTR lpszPath)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterRestoreKeyValueStore(HCLUSTER hCluster, LPCWSTR lpszStoreName, LPCWSTR lpszPath)
{
    if (!is_valid_handle(hCluster)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueStoreCreateKey(HKEYVALUESTORE hStore, LPCWSTR lpszKey, LPCWSTR lpszLabel,
                                           const BYTE *lpValue, DWORD cbValue, DWORD dwFlags)
{
    if (!is_valid_handle(hStore)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueStoreUpdateKey(HKEYVALUESTORE hStore, LPCWSTR lpszKey, LPCWSTR lpszLabel,
                                           const BYTE *lpValue, DWORD cbValue, DWORD dwSequenceNumber, DWORD dwFlags)
{
    if (!is_valid_handle(hStore)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueStoreDeleteKey(HKEYVALUESTORE hStore, LPCWSTR lpszKey, LPCWSTR lpszLabel,
                                           DWORD dwSequenceNumber, DWORD dwFlags)
{
    if (!is_valid_handle(hStore)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueStoreQuery(HKEYVALUESTORE hStore, LPCWSTR lpszKey, LPCWSTR lpszLabel,
                                       DWORD dwFlags, PVOID pResult)
{
    if (!is_valid_handle(hStore)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueStoreQuery2(HKEYVALUESTORE hStore, LPCWSTR lpszKey, LPCWSTR lpszLabel,
                                        DWORD dwFlags, DWORD dwMaxCount, PVOID pResult)
{
    if (!is_valid_handle(hStore)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueCreateBatch(HKEYVALUESTORE hStore, LPCWSTR lpszKey, DWORD dwFlags, HBATCH *phBatch)
{
    if (!is_valid_handle(hStore)) return ERROR_INVALID_HANDLE;
    if (phBatch) *phBatch = NULL;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueBatchAddCommand(HBATCH hBatch, DWORD dwCommand, LPCWSTR lpszKey, LPCWSTR lpszLabel,
                                            const BYTE *lpValue, DWORD cbValue, DWORD dwSequenceNumber, DWORD dwFlags)
{
    if (!is_valid_handle(hBatch)) return ERROR_INVALID_HANDLE;
    return ERROR_CLUSTER_NODE_NOT_FOUND;
}

DWORD WINAPI ClusterKeyValueCloseBatch(HBATCH hBatch, BOOL bCommit, INT *pFailedCommand)
{
    if (!is_valid_handle(hBatch)) return ERROR_INVALID_HANDLE;
    if (pFailedCommand) *pFailedCommand = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI ClusterKeyValueCloseBatchEx(HBATCH hBatch, BOOL bCommit, INT *pFailedCommand, PVOID pResult)
{
    if (!is_valid_handle(hBatch)) return ERROR_INVALID_HANDLE;
    if (pFailedCommand) *pFailedCommand = 0;
    return ERROR_SUCCESS;
}
