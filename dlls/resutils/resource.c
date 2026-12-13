/*
 * Cluster resource, group, node enumeration, dependency, and Paxos utilities (resutils.dll)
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

/* ==================== Resource / Group Identification and Comparison ==================== */

DWORD WINAPI ResUtilGetResourceName(HRESOURCE hResource, PWSTR pszResourceName,
                                    DWORD *pcchResourceNameInOut)
{
    DWORD cb_buf, cb_ret = 0, err;

    TRACE("(%p, %p, %p)\n", hResource, pszResourceName, pcchResourceNameInOut);

    if (!hResource || !pcchResourceNameInOut)
        return ERROR_INVALID_PARAMETER;

    cb_buf = (*pcchResourceNameInOut) * sizeof(WCHAR);
    err = ClusterResourceControl(hResource, NULL, CLUSCTL_RESOURCE_GET_NAME, NULL, 0,
                                 pszResourceName, cb_buf, &cb_ret);
    if (err == ERROR_SUCCESS || err == ERROR_MORE_DATA)
        *pcchResourceNameInOut = cb_ret / sizeof(WCHAR);

    return err;
}

BOOL WINAPI ResUtilResourcesEqual(HRESOURCE hSelf, HRESOURCE hResource)
{
    WCHAR id1[128], id2[128];
    DWORD cb1 = 0, cb2 = 0;

    TRACE("(%p, %p)\n", hSelf, hResource);

    if (!hSelf || !hResource)
        return FALSE;
    if (hSelf == hResource)
        return TRUE;

    if (ClusterResourceControl(hSelf, NULL, CLUSCTL_RESOURCE_GET_ID, NULL, 0, id1, sizeof(id1), &cb1) != ERROR_SUCCESS)
        return FALSE;
    if (ClusterResourceControl(hResource, NULL, CLUSCTL_RESOURCE_GET_ID, NULL, 0, id2, sizeof(id2), &cb2) != ERROR_SUCCESS)
        return FALSE;

    return cb1 == cb2 && !lstrcmpiW(id1, id2);
}

DWORD WINAPI ResUtilGroupsEqual(HGROUP hSelf, HGROUP hGroup, PBOOL pEqual)
{
    WCHAR id1[128], id2[128];
    DWORD cb1 = 0, cb2 = 0, err;

    TRACE("(%p, %p, %p)\n", hSelf, hGroup, pEqual);

    if (!pEqual)
        return ERROR_INVALID_PARAMETER;

    *pEqual = FALSE;
    if (!hSelf || !hGroup)
        return ERROR_INVALID_PARAMETER;

    if (hSelf == hGroup)
    {
        *pEqual = TRUE;
        return ERROR_SUCCESS;
    }

    err = ClusterGroupControl(hSelf, NULL, CLUSCTL_GROUP_GET_ID, NULL, 0, id1, sizeof(id1), &cb1);
    if (err != ERROR_SUCCESS)
        return err;

    err = ClusterGroupControl(hGroup, NULL, CLUSCTL_GROUP_GET_ID, NULL, 0, id2, sizeof(id2), &cb2);
    if (err != ERROR_SUCCESS)
        return err;

    *pEqual = (cb1 == cb2 && !lstrcmpiW(id1, id2));
    return ERROR_SUCCESS;
}

BOOL WINAPI ResUtilResourceTypesEqual(LPCWSTR lpszResourceTypeName, HRESOURCE hResource)
{
    WCHAR type_name[256];
    DWORD cb_ret = 0;

    TRACE("(%s, %p)\n", debugstr_w(lpszResourceTypeName), hResource);

    if (!lpszResourceTypeName || !hResource)
        return FALSE;

    if (ClusterResourceControl(hResource, NULL, CLUSCTL_RESOURCE_GET_RESOURCE_TYPE, NULL, 0,
                               type_name, sizeof(type_name), &cb_ret) != ERROR_SUCCESS)
        return FALSE;

    return !lstrcmpiW(lpszResourceTypeName, type_name);
}

BOOL WINAPI ResUtilIsResourceClassEqual(PCLUS_RESOURCE_CLASS_INFO prci, HRESOURCE hResource)
{
    CLUS_RESOURCE_CLASS_INFO rci;
    DWORD cb_ret = 0;

    TRACE("(%p, %p)\n", prci, hResource);

    if (!prci || !hResource)
        return FALSE;

    memset(&rci, 0, sizeof(rci));
    if (ClusterResourceControl(hResource, NULL, CLUSCTL_RESOURCE_GET_CLASS_INFO, NULL, 0,
                               &rci, sizeof(rci), &cb_ret) != ERROR_SUCCESS)
        return FALSE;

    return rci.u.s.u.rc == prci->u.s.u.rc;
}

DWORD WINAPI ResUtilDupResource(HRESOURCE resource, HRESOURCE *copy)
{
    HCLUSTER cluster;
    WCHAR name[256];
    DWORD cch = ARRAY_SIZE(name), err;

    TRACE("(%p, %p)\n", resource, copy);

    if (!resource || !copy)
        return ERROR_INVALID_PARAMETER;

    *copy = NULL;
    err = ResUtilGetResourceName(resource, name, &cch);
    if (err != ERROR_SUCCESS)
        return err;

    cluster = GetClusterFromResource(resource);
    if (!cluster)
        return GetLastError();

    *copy = OpenClusterResource(cluster, name);
    err = *copy ? ERROR_SUCCESS : GetLastError();
    CloseCluster(cluster);
    return err;
}

DWORD WINAPI ResUtilDupGroup(HGROUP group, HGROUP *copy)
{
    HCLUSTER cluster;
    WCHAR name[256];
    DWORD cb_ret = 0, err;

    TRACE("(%p, %p)\n", group, copy);

    if (!group || !copy)
        return ERROR_INVALID_PARAMETER;

    *copy = NULL;
    err = ClusterGroupControl(group, NULL, 0x03000029 /* CLUSCTL_GROUP_GET_NAME */, NULL, 0,
                              name, sizeof(name), &cb_ret);
    if (err != ERROR_SUCCESS)
        return err;

    cluster = GetClusterFromGroup(group);
    if (!cluster)
        return GetLastError();

    *copy = OpenClusterGroup(cluster, name);
    err = *copy ? ERROR_SUCCESS : GetLastError();
    CloseCluster(cluster);
    return err;
}

/* ==================== Enumeration Helpers ==================== */

DWORD WINAPI ResUtilEnumResourcesEx2(HCLUSTER hCluster, HRESOURCE hSelf, LPCWSTR lpszResTypeName,
                                     LPRESOURCE_CALLBACK_EX pResCallBack, PVOID pParameter,
                                     DWORD dwDesiredAccess)
{
    HCLUSENUM henum;
    DWORD idx, err = ERROR_SUCCESS;

    TRACE("(%p, %p, %s, %p, %p, %#lx)\n", hCluster, hSelf, debugstr_w(lpszResTypeName),
          pResCallBack, pParameter, dwDesiredAccess);

    if (!hCluster || !pResCallBack)
        return ERROR_INVALID_PARAMETER;

    henum = ClusterOpenEnum(hCluster, CLUSTER_ENUM_RESOURCE);
    if (!henum)
        return GetLastError();

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0;
        HRESOURCE hres;

        err = ClusterEnum(henum, idx, &type, name, &cch);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        hres = OpenClusterResourceEx(hCluster, name, dwDesiredAccess, NULL);
        if (!hres)
            continue;

        if ((!hSelf || !ResUtilResourcesEqual(hSelf, hres)) &&
            (!lpszResTypeName || ResUtilResourceTypesEqual(lpszResTypeName, hres)))
        {
            err = pResCallBack(hCluster, hSelf, hres, pParameter);
            if (err != ERROR_SUCCESS)
            {
                CloseClusterResource(hres);
                break;
            }
        }

        CloseClusterResource(hres);
    }

    ClusterCloseEnum(henum);
    return err;
}

DWORD WINAPI ResUtilEnumResourcesEx(HCLUSTER hCluster, HRESOURCE hSelf, LPCWSTR lpszResTypeName,
                                    LPRESOURCE_CALLBACK_EX pResCallBack, PVOID pParameter)
{
    return ResUtilEnumResourcesEx2(hCluster, hSelf, lpszResTypeName, pResCallBack, pParameter, CLUS_ACCESS_ALL);
}

struct enum_res_v1_ctx
{
    LPRESOURCE_CALLBACK callback;
    PVOID               param;
};

static DWORD WINAPI enum_res_v1_thunk(HCLUSTER hCluster, HRESOURCE hSelf, HRESOURCE hEnum, PVOID pParameter)
{
    struct enum_res_v1_ctx *ctx = pParameter;
    return ctx->callback(hSelf, hEnum, ctx->param);
}

DWORD WINAPI ResUtilEnumResources(HRESOURCE hSelf, LPCWSTR lpszResTypeName,
                                  LPRESOURCE_CALLBACK pResCallBack, PVOID pParameter)
{
    HCLUSTER cluster;
    struct enum_res_v1_ctx ctx;
    DWORD err;

    TRACE("(%p, %s, %p, %p)\n", hSelf, debugstr_w(lpszResTypeName), pResCallBack, pParameter);

    if (!pResCallBack)
        return ERROR_INVALID_PARAMETER;

    cluster = hSelf ? GetClusterFromResource(hSelf) : OpenCluster(NULL);
    if (!cluster)
        return GetLastError();

    ctx.callback = pResCallBack;
    ctx.param = pParameter;
    err = ResUtilEnumResourcesEx2(cluster, hSelf, lpszResTypeName, enum_res_v1_thunk, &ctx, CLUS_ACCESS_ALL);
    CloseCluster(cluster);
    return err;
}

DWORD WINAPI ResUtilEnumGroupsEx(HCLUSTER hCluster, HGROUP hSelf, DWORD dwDesiredAccess,
                                 LPGROUP_CALLBACK_EX pGroupCallBack, PVOID pParameter)
{
    HCLUSENUM henum;
    DWORD idx, err = ERROR_SUCCESS;

    TRACE("(%p, %p, %#lx, %p, %p)\n", hCluster, hSelf, dwDesiredAccess, pGroupCallBack, pParameter);

    if (!hCluster || !pGroupCallBack)
        return ERROR_INVALID_PARAMETER;

    henum = ClusterOpenEnum(hCluster, CLUSTER_ENUM_GROUP);
    if (!henum)
        return GetLastError();

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0;
        HGROUP hgrp;
        BOOL eq = FALSE;

        err = ClusterEnum(henum, idx, &type, name, &cch);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        hgrp = OpenClusterGroupEx(hCluster, name, dwDesiredAccess, NULL);
        if (!hgrp)
            continue;

        if (hSelf)
            ResUtilGroupsEqual(hSelf, hgrp, &eq);

        if (!eq)
        {
            err = pGroupCallBack(hCluster, hSelf, hgrp, pParameter);
            if (err != ERROR_SUCCESS)
            {
                CloseClusterGroup(hgrp);
                break;
            }
        }

        CloseClusterGroup(hgrp);
    }

    ClusterCloseEnum(henum);
    return err;
}

DWORD WINAPI ResUtilEnumGroups(HCLUSTER hCluster, HGROUP hSelf,
                               LPGROUP_CALLBACK_EX pGroupCallBack, PVOID pParameter)
{
    return ResUtilEnumGroupsEx(hCluster, hSelf, CLUS_ACCESS_ALL, pGroupCallBack, pParameter);
}

DWORD WINAPI ResUtilNodeEnum(HCLUSTER hCluster, LPNODE_CALLBACK pNodeCallBack, PVOID pParameter)
{
    HCLUSENUM henum;
    DWORD idx, err = ERROR_SUCCESS;

    TRACE("(%p, %p, %p)\n", hCluster, pNodeCallBack, pParameter);

    if (!hCluster || !pNodeCallBack)
        return ERROR_INVALID_PARAMETER;

    henum = ClusterOpenEnum(hCluster, CLUSTER_ENUM_NODE);
    if (!henum)
        return GetLastError();

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0;
        HNODE hnode;

        err = ClusterEnum(henum, idx, &type, name, &cch);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        hnode = OpenClusterNode(hCluster, name);
        if (!hnode)
            continue;

        err = pNodeCallBack(hCluster, hnode, pParameter);
        CloseClusterNode(hnode);
        if (err != ERROR_SUCCESS)
            break;
    }

    ClusterCloseEnum(henum);
    return err;
}

DWORD WINAPI ResUtilResourceDepEnum(HRESOURCE hSelf, DWORD enumType,
                                    LPRESOURCE_CALLBACK pResCallBack, PVOID pParameter)
{
    HCLUSTER cluster;
    HRESENUM henum;
    DWORD idx, err = ERROR_SUCCESS;

    TRACE("(%p, %#lx, %p, %p)\n", hSelf, enumType, pResCallBack, pParameter);

    if (!hSelf || !pResCallBack)
        return ERROR_INVALID_PARAMETER;

    cluster = GetClusterFromResource(hSelf);
    if (!cluster)
        return GetLastError();

    henum = ClusterResourceOpenEnum(hSelf, enumType);
    if (!henum)
    {
        err = GetLastError();
        CloseCluster(cluster);
        return err;
    }

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0;
        HRESOURCE hdep;

        err = ClusterResourceEnum(henum, idx, &type, name, &cch);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        hdep = OpenClusterResource(cluster, name);
        if (!hdep)
            continue;

        err = pResCallBack(hSelf, hdep, pParameter);
        CloseClusterResource(hdep);
        if (err != ERROR_SUCCESS)
            break;
    }

    ClusterResourceCloseEnum(henum);
    CloseCluster(cluster);
    return err;
}

/* ==================== Core Resources, Groups, Role State, Cluster ID ==================== */

DWORD WINAPI ResUtilGetCoreClusterResourcesEx(HCLUSTER hCluster, HRESOURCE *phClusterNameResource,
                                              HRESOURCE *phClusterQuorumResource, DWORD dwDesiredAccess)
{
    HCLUSENUM henum;
    DWORD idx, err = ERROR_SUCCESS;

    TRACE("(%p, %p, %p, %#lx)\n", hCluster, phClusterNameResource, phClusterQuorumResource, dwDesiredAccess);

    if (!hCluster)
        return ERROR_INVALID_PARAMETER;

    if (phClusterNameResource) *phClusterNameResource = NULL;
    if (phClusterQuorumResource) *phClusterQuorumResource = NULL;

    henum = ClusterOpenEnum(hCluster, CLUSTER_ENUM_RESOURCE);
    if (!henum)
        return GetLastError();

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0, flags = 0, cb_ret = 0;
        HRESOURCE hres;

        err = ClusterEnum(henum, idx, &type, name, &cch);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = ERROR_SUCCESS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        hres = OpenClusterResourceEx(hCluster, name, dwDesiredAccess, NULL);
        if (!hres)
            continue;

        if (ClusterResourceControl(hres, NULL, CLUSCTL_RESOURCE_GET_FLAGS, NULL, 0,
                                   &flags, sizeof(flags), &cb_ret) == ERROR_SUCCESS &&
            (flags & CLUS_FLAG_CORE))
        {
            if (phClusterNameResource && !*phClusterNameResource &&
                ResUtilResourceTypesEqual(L"Network Name", hres))
            {
                *phClusterNameResource = hres;
                continue;
            }
            if (phClusterQuorumResource && !*phClusterQuorumResource &&
                (ResUtilResourceTypesEqual(L"Physical Disk", hres) ||
                 ResUtilResourceTypesEqual(L"File Share Witness", hres)))
            {
                *phClusterQuorumResource = hres;
                continue;
            }
        }

        CloseClusterResource(hres);
    }

    ClusterCloseEnum(henum);
    return err;
}

DWORD WINAPI ResUtilGetCoreClusterResources(HCLUSTER hCluster, HRESOURCE *phClusterNameResource,
                                            HRESOURCE *phClusterIPAddressResource,
                                            HRESOURCE *phClusterQuorumResource)
{
    TRACE("(%p, %p, %p, %p)\n", hCluster, phClusterNameResource,
          phClusterIPAddressResource, phClusterQuorumResource);

    if (phClusterIPAddressResource)
        *phClusterIPAddressResource = NULL;

    return ResUtilGetCoreClusterResourcesEx(hCluster, phClusterNameResource,
                                            phClusterQuorumResource, CLUS_ACCESS_ALL);
}

HGROUP WINAPI ResUtilGetCoreGroup(HCLUSTER hCluster)
{
    HCLUSENUM henum;
    HGROUP core_group = NULL;
    DWORD idx, err;

    TRACE("(%p)\n", hCluster);

    if (!hCluster)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    henum = ClusterOpenEnum(hCluster, CLUSTER_ENUM_GROUP);
    if (!henum)
        return NULL;

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0, flags = 0, cb_ret = 0;
        HGROUP hgrp;

        err = ClusterEnum(henum, idx, &type, name, &cch);
        if (err != ERROR_SUCCESS)
            break;

        hgrp = OpenClusterGroup(hCluster, name);
        if (!hgrp)
            continue;

        if (ClusterGroupControl(hgrp, NULL, CLUSCTL_GROUP_GET_FLAGS, NULL, 0,
                                &flags, sizeof(flags), &cb_ret) == ERROR_SUCCESS &&
            (flags & CLUS_FLAG_CORE))
        {
            core_group = hgrp;
            break;
        }
        CloseClusterGroup(hgrp);
    }

    ClusterCloseEnum(henum);
    if (!core_group)
        SetLastError(ERROR_GROUP_NOT_FOUND);
    return core_group;
}

DWORD WINAPI ResUtilGetClusterGroupType(HGROUP hGroup, CLUSGROUP_TYPE *groupType)
{
    HKEY hkey;
    DWORD val = 0, type = 0, size = sizeof(val), err;

    TRACE("(%p, %p)\n", hGroup, groupType);

    if (!hGroup || !groupType)
        return ERROR_INVALID_PARAMETER;

    hkey = GetClusterGroupKey(hGroup, KEY_READ);
    if (!hkey || hkey == INVALID_HANDLE_VALUE)
        return GetLastError();

    err = ClusterRegQueryValue(hkey, L"GroupType", &type, (LPBYTE)&val, &size);
    ClusterRegCloseKey(hkey);

    if (err == ERROR_FILE_NOT_FOUND)
    {
        *groupType = ClusGroupTypeUnknown;
        return ERROR_SUCCESS;
    }
    if (err != ERROR_SUCCESS)
        return err;

    *groupType = (CLUSGROUP_TYPE)val;
    return ERROR_SUCCESS;
}

static BOOL parse_guid_string(LPCWSTR str, GUID *guid)
{
    unsigned int d1, d2, d3, b[8];
    const WCHAR *p = str;
    int matched;

    if (!str || !guid)
        return FALSE;
    if (*p == '{')
        p++;

    matched = swscanf(p, L"%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                      &d1, &d2, &d3, &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7]);
    if (matched != 11)
        return FALSE;

    guid->Data1 = d1;
    guid->Data2 = (WORD)d2;
    guid->Data3 = (WORD)d3;
    guid->Data4[0] = (BYTE)b[0];
    guid->Data4[1] = (BYTE)b[1];
    guid->Data4[2] = (BYTE)b[2];
    guid->Data4[3] = (BYTE)b[3];
    guid->Data4[4] = (BYTE)b[4];
    guid->Data4[5] = (BYTE)b[5];
    guid->Data4[6] = (BYTE)b[6];
    guid->Data4[7] = (BYTE)b[7];
    return TRUE;
}

DWORD WINAPI ResUtilGetClusterId(HCLUSTER hCluster, GUID *guid)
{
    HKEY hkey;
    WCHAR buf[64];
    DWORD size = sizeof(buf), err;

    TRACE("(%p, %p)\n", hCluster, guid);

    if (!hCluster || !guid)
        return ERROR_INVALID_PARAMETER;

    hkey = GetClusterKey(hCluster, KEY_READ);
    if (!hkey || hkey == INVALID_HANDLE_VALUE)
        return GetLastError();

    err = ClusterRegQueryValue(hkey, L"ClusterId", NULL, (LPBYTE)buf, &size);
    ClusterRegCloseKey(hkey);
    if (err != ERROR_SUCCESS)
        return err;

    if (!parse_guid_string(buf, guid))
        return ERROR_INVALID_DATA;

    return ERROR_SUCCESS;
}

CLUSTER_ROLE_STATE WINAPI ResUtilGetClusterRoleState(HCLUSTER hCluster, CLUSTER_ROLE eClusterRole)
{
    HCLUSENUM henum;

    TRACE("(%p, %d)\n", hCluster, eClusterRole);

    if (!hCluster)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return ClusterRoleStateUnknown;
    }

    henum = ClusterOpenEnum(hCluster, CLUSTER_ENUM_RESOURCE);
    if (!henum)
        return ClusterRoleStateUnknown;

    ClusterCloseEnum(henum);
    return ClusterRoleUnclustered;
}

/* ==================== Resource Dependency Lookup ==================== */

HRESOURCE WINAPI ResUtilGetResourceDependencyByNameAndClass(HCLUSTER hCluster, HANDLE hSelf,
                                                            LPCWSTR lpszResourceType,
                                                            PCLUS_RESOURCE_CLASS_INFO prci,
                                                            BOOL bRecurse, DWORD dwDesiredAccess)
{
    HRESENUM henum;
    HRESOURCE found = NULL;
    DWORD idx, err;

    TRACE("(%p, %p, %s, %p, %d, %#lx)\n", hCluster, hSelf, debugstr_w(lpszResourceType),
          prci, bRecurse, dwDesiredAccess);

    if (!hCluster || !hSelf || (!lpszResourceType && !prci))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    henum = ClusterResourceOpenEnum((HRESOURCE)hSelf, CLUSTER_RESOURCE_ENUM_DEPENDS);
    if (!henum)
        return NULL;

    for (idx = 0; ; idx++)
    {
        WCHAR name[256];
        DWORD cch = ARRAY_SIZE(name), type = 0;
        HRESOURCE hdep;
        BOOL match;

        err = ClusterResourceEnum(henum, idx, &type, name, &cch);
        if (err != ERROR_SUCCESS)
            break;

        hdep = OpenClusterResourceEx(hCluster, name, dwDesiredAccess, NULL);
        if (!hdep)
            continue;

        match = TRUE;
        if (lpszResourceType && !ResUtilResourceTypesEqual(lpszResourceType, hdep))
            match = FALSE;
        if (match && prci && !ResUtilIsResourceClassEqual(prci, hdep))
            match = FALSE;

        if (match)
        {
            found = hdep;
            break;
        }

        if (bRecurse)
        {
            found = ResUtilGetResourceDependencyByNameAndClass(hCluster, hdep, lpszResourceType,
                                                               prci, TRUE, dwDesiredAccess);
            CloseClusterResource(hdep);
            if (found)
                break;
        }
        else
        {
            CloseClusterResource(hdep);
        }
    }

    ClusterResourceCloseEnum(henum);
    if (!found)
        SetLastError(ERROR_RESOURCE_NOT_FOUND);
    return found;
}

HRESOURCE WINAPI ResUtilGetResourceDependencyByNameEx(HCLUSTER hCluster, HANDLE hSelf,
                                                      LPCWSTR lpszResourceType, BOOL bRecurse,
                                                      DWORD dwDesiredAccess)
{
    return ResUtilGetResourceDependencyByNameAndClass(hCluster, hSelf, lpszResourceType, NULL,
                                                      bRecurse, dwDesiredAccess);
}

HRESOURCE WINAPI ResUtilGetResourceDependencyByName(HCLUSTER hCluster, HANDLE hSelf,
                                                    LPCWSTR lpszResourceType, BOOL bRecurse)
{
    return ResUtilGetResourceDependencyByNameAndClass(hCluster, hSelf, lpszResourceType, NULL,
                                                      bRecurse, CLUS_ACCESS_ALL);
}

HRESOURCE WINAPI ResUtilGetResourceDependencyByClassEx(HCLUSTER hCluster, HANDLE hSelf,
                                                       PCLUS_RESOURCE_CLASS_INFO prci,
                                                       BOOL bRecurse, DWORD dwDesiredAccess)
{
    return ResUtilGetResourceDependencyByNameAndClass(hCluster, hSelf, NULL, prci,
                                                      bRecurse, dwDesiredAccess);
}

HRESOURCE WINAPI ResUtilGetResourceDependencyByClass(HCLUSTER hCluster, HANDLE hSelf,
                                                     PCLUS_RESOURCE_CLASS_INFO prci, BOOL bRecurse)
{
    return ResUtilGetResourceDependencyByNameAndClass(hCluster, hSelf, NULL, prci,
                                                      bRecurse, CLUS_ACCESS_ALL);
}

HRESOURCE WINAPI ResUtilGetResourceDependencyEx(HANDLE hSelf, LPCWSTR lpszResourceType,
                                                DWORD dwDesiredAccess)
{
    HCLUSTER cluster;
    HRESOURCE found;

    TRACE("(%p, %s, %#lx)\n", hSelf, debugstr_w(lpszResourceType), dwDesiredAccess);

    if (!hSelf || !lpszResourceType)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    cluster = GetClusterFromResource((HRESOURCE)hSelf);
    if (!cluster)
        return NULL;

    found = ResUtilGetResourceDependencyByNameEx(cluster, hSelf, lpszResourceType, FALSE, dwDesiredAccess);
    CloseCluster(cluster);
    return found;
}

HRESOURCE WINAPI ResUtilGetResourceDependency(HANDLE hSelf, LPCWSTR lpszResourceType)
{
    return ResUtilGetResourceDependencyEx(hSelf, lpszResourceType, CLUS_ACCESS_ALL);
}

HRESOURCE WINAPI ResUtilGetResourceNameDependencyEx(LPCWSTR lpszResourceName,
                                                    LPCWSTR lpszResourceType,
                                                    DWORD dwDesiredAccess)
{
    HCLUSTER cluster;
    HRESOURCE self, dep;

    TRACE("(%s, %s, %#lx)\n", debugstr_w(lpszResourceName), debugstr_w(lpszResourceType), dwDesiredAccess);

    if (!lpszResourceName || !lpszResourceType)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    cluster = OpenCluster(NULL);
    if (!cluster)
        return NULL;

    self = OpenClusterResourceEx(cluster, lpszResourceName, dwDesiredAccess, NULL);
    if (!self)
    {
        DWORD err = GetLastError();
        CloseCluster(cluster);
        SetLastError(err);
        return NULL;
    }

    dep = ResUtilGetResourceDependencyByNameEx(cluster, self, lpszResourceType, FALSE, dwDesiredAccess);
    CloseClusterResource(self);
    CloseCluster(cluster);
    return dep;
}

HRESOURCE WINAPI ResUtilGetResourceNameDependency(LPCWSTR lpszResourceName, LPCWSTR lpszResourceType)
{
    return ResUtilGetResourceNameDependencyEx(lpszResourceName, lpszResourceType, CLUS_ACCESS_ALL);
}

DWORD WINAPI ResUtilGetResourceDependentIPAddressProps(HRESOURCE hResource,
                                                       LPWSTR pszAddress, DWORD *pcchAddress,
                                                       LPWSTR pszSubnetMask, DWORD *pcchSubnetMask,
                                                       LPWSTR pszNetwork, DWORD *pcchNetwork)
{
    HCLUSTER cluster;
    HRESOURCE ip_res;
    BYTE buf[1024];
    DWORD cb_ret = 0, err;
    LPWSTR val;

    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n", hResource, pszAddress, pcchAddress,
          pszSubnetMask, pcchSubnetMask, pszNetwork, pcchNetwork);

    if (!hResource)
        return ERROR_INVALID_PARAMETER;

    cluster = GetClusterFromResource(hResource);
    if (!cluster)
        return GetLastError();

    ip_res = ResUtilGetResourceDependencyByName(cluster, hResource, L"IP Address", TRUE);
    CloseCluster(cluster);
    if (!ip_res)
        return GetLastError();

    err = ClusterResourceControl(ip_res, NULL, CLUSCTL_RESOURCE_GET_PRIVATE_PROPERTIES, NULL, 0,
                                 buf, sizeof(buf), &cb_ret);
    CloseClusterResource(ip_res);
    if (err != ERROR_SUCCESS)
        return err;

    if (pszAddress && pcchAddress)
    {
        if (ResUtilFindSzProperty(buf, cb_ret, L"Address", &val) == ERROR_SUCCESS)
        {
            DWORD len = lstrlenW(val) + 1;
            if (*pcchAddress < len)
            {
                *pcchAddress = len;
                LocalFree(val);
                return ERROR_MORE_DATA;
            }
            memcpy(pszAddress, val, len * sizeof(WCHAR));
            *pcchAddress = len;
            LocalFree(val);
        }
    }

    if (pszSubnetMask && pcchSubnetMask)
    {
        if (ResUtilFindSzProperty(buf, cb_ret, L"SubnetMask", &val) == ERROR_SUCCESS)
        {
            DWORD len = lstrlenW(val) + 1;
            if (*pcchSubnetMask < len)
            {
                *pcchSubnetMask = len;
                LocalFree(val);
                return ERROR_MORE_DATA;
            }
            memcpy(pszSubnetMask, val, len * sizeof(WCHAR));
            *pcchSubnetMask = len;
            LocalFree(val);
        }
    }

    if (pszNetwork && pcchNetwork)
    {
        if (ResUtilFindSzProperty(buf, cb_ret, L"Network", &val) == ERROR_SUCCESS)
        {
            DWORD len = lstrlenW(val) + 1;
            if (*pcchNetwork < len)
            {
                *pcchNetwork = len;
                LocalFree(val);
                return ERROR_MORE_DATA;
            }
            memcpy(pszNetwork, val, len * sizeof(WCHAR));
            *pcchNetwork = len;
            LocalFree(val);
        }
    }

    return ERROR_SUCCESS;
}

DWORD WINAPI ResUtilFindDependentDiskResourceDriveLetter(HCLUSTER hCluster, HRESOURCE hResource,
                                                         LPWSTR pszDriveLetter, DWORD *pcchDriveLetter)
{
    CLUS_RESOURCE_CLASS_INFO rci;
    HRESOURCE disk_res;
    BYTE buf[1024];
    DWORD cb_ret = 0, err;
    const BYTE *ptr, *end;

    TRACE("(%p, %p, %p, %p)\n", hCluster, hResource, pszDriveLetter, pcchDriveLetter);

    if (!hCluster || !hResource || !pszDriveLetter || !pcchDriveLetter)
        return ERROR_INVALID_PARAMETER;

    memset(&rci, 0, sizeof(rci));
    rci.u.s.u.rc = CLUS_RESCLASS_STORAGE;

    disk_res = ResUtilGetResourceDependencyByClass(hCluster, hResource, &rci, TRUE);
    if (!disk_res)
        return GetLastError();

    err = ClusterResourceControl(disk_res, NULL, CLUSCTL_RESOURCE_STORAGE_GET_DISK_INFO, NULL, 0,
                                 buf, sizeof(buf), &cb_ret);
    CloseClusterResource(disk_res);
    if (err != ERROR_SUCCESS)
        return err;

    ptr = buf;
    end = buf + cb_ret;
    while ((SIZE_T)(end - ptr) >= sizeof(DWORD))
    {
        const CLUSPROP_VALUE *hdr = (const CLUSPROP_VALUE *)ptr;
        if (hdr->Syntax.dw == CLUSPROP_SYNTAX_ENDMARK)
            break;
        if ((SIZE_T)(end - ptr) < sizeof(CLUSPROP_VALUE))
            break;
        if (hdr->Syntax.dw == CLUSPROP_SYNTAX_PARTITION_INFO &&
            hdr->cbLength >= sizeof(CLUSPROP_PARTITION_INFO) - sizeof(CLUSPROP_VALUE))
        {
            const CLUSPROP_PARTITION_INFO *part = (const CLUSPROP_PARTITION_INFO *)ptr;
            DWORD len = lstrlenW(part->szDeviceName) + 1;
            if (*pcchDriveLetter < len)
            {
                *pcchDriveLetter = len;
                return ERROR_MORE_DATA;
            }
            memcpy(pszDriveLetter, part->szDeviceName, len * sizeof(WCHAR));
            *pcchDriveLetter = len;
            return ERROR_SUCCESS;
        }
        ptr += sizeof(CLUSPROP_VALUE) + ALIGN_CLUSPROP(hdr->cbLength);
    }

    return ERROR_NO_MORE_ITEMS;
}

/* ==================== Paxos Tag Comparison & Shutdown Verification ==================== */

BOOL WINAPI ResUtilLeftPaxosIsLessThanRight(const PAXOS_TAG *left, const PAXOS_TAG *right)
{
    TRACE("(%p, %p)\n", left, right);

    if (!left || !right)
        return FALSE;

    if (left->next_epoch != right->next_epoch)
        return left->next_epoch < right->next_epoch;
    if (left->next_node_id != right->next_node_id)
        return left->next_node_id < right->next_node_id;
    if (left->epoch != right->epoch)
        return left->epoch < right->epoch;
    if (left->node_id != right->node_id)
        return left->node_id < right->node_id;

    return left->sequence < right->sequence;
}

BOOL WINAPI ResUtilPaxosComparer(const PAXOS_TAG *left, const PAXOS_TAG *right)
{
    TRACE("(%p, %p)\n", left, right);

    if (!left || !right)
        return FALSE;

    return left->epoch == right->epoch &&
           left->node_id == right->node_id &&
           left->next_epoch == right->next_epoch &&
           left->next_node_id == right->next_node_id &&
           left->sequence == right->sequence;
}

DWORD WINAPI ResUtilVerifyShutdownSafe(DWORD flags, DWORD reason, PDWORD pResult)
{
    DWORD state = ClusterStateNotInstalled;

    TRACE("(%#lx, %#lx, %p)\n", flags, reason, pResult);

    if (!pResult)
        return ERROR_INVALID_PARAMETER;

    *pResult = 0;

    if (GetNodeClusterState(NULL, &state) != ERROR_SUCCESS || state != ClusterStateRunning)
        return ERROR_SUCCESS;

    return ERROR_SUCCESS;
}
