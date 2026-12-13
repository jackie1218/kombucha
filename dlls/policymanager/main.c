/*
 * MDM Policy Manager API (policymanager.dll)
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(policymanager);

#define PM_MERGE_LOCK_MAGIC 0x504D4C4Bu /* 'PMLK' */

struct pm_merge_lock
{
    DWORD magic;
};

static HRESULT return_default_int_policy(int *value, int default_val, const char *name)
{
    TRACE("%s(%p) -> %d\n", name, value, default_val);
    if (!value)
        return E_INVALIDARG;
    *value = default_val;
    return S_OK;
}

/* DeviceManagement */

HRESULT WINAPI DeviceManagement_CompareSettingValues(PVOID val1, PVOID val2, PVOID type_info, int *result)
{
    FIXME("(%p, %p, %p, %p) stub\n", val1, val2, type_info, result);
    if (!result)
        return E_INVALIDARG;
    *result = 0;
    return S_OK;
}

/* EnterprisePolicyManagerStore */

HRESULT WINAPI EnterprisePolicyManagerStore_AcquireMergeLock(HANDLE *lock_handle)
{
    struct pm_merge_lock *lock;

    TRACE("(%p)\n", lock_handle);

    if (!lock_handle)
        return E_INVALIDARG;

    lock = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*lock));
    if (!lock)
        return E_OUTOFMEMORY;

    lock->magic = PM_MERGE_LOCK_MAGIC;
    *lock_handle = lock;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_ReleaseMergeLock(HANDLE lock_handle)
{
    struct pm_merge_lock *lock = lock_handle;

    TRACE("(%p)\n", lock_handle);

    if (!lock || lock->magic != PM_MERGE_LOCK_MAGIC)
        return E_INVALIDARG;

    lock->magic = 0;
    HeapFree(GetProcessHeap(), 0, lock);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceAreaCreateNodeInstance(LPCWSTR provider,
                                                                                    LPCWSTR area, PVOID out)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(provider), debugstr_w(area), out);
    if (!provider || !area)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceAreaDeleteChild(LPCWSTR provider,
                                                                           LPCWSTR area, LPCWSTR child)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(child));
    if (!provider || !area || !child)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceAreaGetChildNodeNames(LPCWSTR provider, LPCWSTR area,
                                                                                 LPWSTR **names, DWORD *count)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(provider), debugstr_w(area), names, count);
    if (names)
        *names = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceAreaPolicyCreateNodeInstance(LPCWSTR provider,
                                                                                          LPCWSTR area,
                                                                                          LPCWSTR policy, PVOID out)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(policy), out);
    if (!provider || !area || !policy)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceAreaPolicyGetValue(LPCWSTR provider, LPCWSTR area,
                                                                              LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(policy), value);
    if (!provider || !area || !policy || !value)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceAreaPolicySetValue(LPCWSTR provider, LPCWSTR area,
                                                                              LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(policy), value);
    if (!provider || !area || !policy)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPConfigSourceDeleteChild(LPCWSTR provider, LPCWSTR child)
{
    FIXME("(%s, %s) stub\n", debugstr_w(provider), debugstr_w(child));
    if (!provider || !child)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPResultAreaGetChildNodeNames(LPCWSTR sid, LPCWSTR area,
                                                                           LPWSTR **names, DWORD *count)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(sid), debugstr_w(area), names, count);
    if (names)
        *names = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPResultAreaPolicyGetValue(LPCWSTR sid, LPCWSTR area,
                                                                        LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), value);
    if (!area || !policy || !value)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPResultGetAreaChildNodeNames(LPCWSTR sid, LPWSTR **names, DWORD *count)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(sid), names, count);
    if (names)
        *names = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CSPStoreLinkedAccount(LPCWSTR account)
{
    FIXME("(%s) stub\n", debugstr_w(account));
    if (!account)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_CreateProviderHive(LPCWSTR provider, LPCWSTR context)
{
    FIXME("(%s, %s) stub\n", debugstr_w(provider), debugstr_w(context));
    if (!provider)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteEnrollmentAdmxMetadata(LPCWSTR enrollment, LPCWSTR app)
{
    FIXME("(%s, %s) stub\n", debugstr_w(enrollment), debugstr_w(app));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteEnrollmentAppAdmxMetadata(LPCWSTR enrollment, LPCWSTR app)
{
    FIXME("(%s, %s) stub\n", debugstr_w(enrollment), debugstr_w(app));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteEnrollmentAppSettingTypeAdmxMetadata(LPCWSTR enrollment, LPCWSTR app,
                                                                                       LPCWSTR setting_type,
                                                                                       LPCWSTR sid, DWORD flags)
{
    FIXME("(%s, %s, %s, %s, %#lx) stub\n",
          debugstr_w(enrollment), debugstr_w(app), debugstr_w(setting_type), debugstr_w(sid), flags);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteEnrollmentAppSettingTypeUidAdmxMetadata(LPCWSTR enrollment,
                                                                                          LPCWSTR app,
                                                                                          LPCWSTR setting_type,
                                                                                          LPCWSTR uid, LPCWSTR sid,
                                                                                          DWORD flags)
{
    FIXME("(%s, %s, %s, %s, %s, %#lx) stub\n",
          debugstr_w(enrollment), debugstr_w(app), debugstr_w(setting_type),
          debugstr_w(uid), debugstr_w(sid), flags);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteProvider(LPCWSTR provider)
{
    FIXME("(%s) stub\n", debugstr_w(provider));
    if (!provider)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteProviderContextSidArea(LPCWSTR provider_sid, LPCWSTR area)
{
    FIXME("(%s, %s) stub\n", debugstr_w(provider_sid), debugstr_w(area));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteProviderContextSidAreaPolicy(LPCWSTR provider_sid,
                                                                               LPCWSTR area, LPCWSTR policy)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(provider_sid), debugstr_w(area), debugstr_w(policy));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteProviderIdAndMerge(LPCWSTR provider_id)
{
    FIXME("(%s) stub\n", debugstr_w(provider_id));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteProviderIdAndMergeScopeData(LPCWSTR provider_id)
{
    FIXME("(%s) stub\n", debugstr_w(provider_id));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DeleteVirtuallyDeletedHive(LPCWSTR provider_id)
{
    FIXME("(%s) stub\n", debugstr_w(provider_id));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DoesProviderContextNameExist(LPCWSTR provider, LPCWSTR sid,
                                                                         LPCWSTR name, BOOL *exists)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(provider), debugstr_w(sid), debugstr_w(name), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DoesProviderContextSidAreaExist(LPCWSTR provider_sid,
                                                                            LPCWSTR area, BOOL *exists)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(provider_sid), debugstr_w(area), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DoesProviderContextSidAreaPolicyValueExist(LPCWSTR provider_sid,
                                                                                       LPCWSTR area, LPCWSTR policy,
                                                                                       BOOL *exists)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(provider_sid), debugstr_w(area), debugstr_w(policy), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_DoesProviderExist(LPCWSTR provider, LPCWSTR context, BOOL *exists)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(provider), debugstr_w(context), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_EDPCSPConfigSourceAreaDeleteChild(LPCWSTR provider,
                                                                              LPCWSTR area, LPCWSTR child)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(child));
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_EDPCSPConfigSourceAreaPolicyGetValue(LPCWSTR provider, LPCWSTR area,
                                                                                 LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(policy), value);
    if (!value)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_EDPCSPConfigSourceAreaPolicySetValue(LPCWSTR provider, LPCWSTR area,
                                                                                 LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(provider), debugstr_w(area), debugstr_w(policy), value);
    return E_NOTIMPL;
}

HRESULT WINAPI EnterprisePolicyManagerStore_EnsureProviderContextNameExist(LPCWSTR provider, LPCWSTR sid, LPCWSTR name)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(provider), debugstr_w(sid), debugstr_w(name));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_EnsureProviderContextSidAreaExist(LPCWSTR provider_sid, LPCWSTR area)
{
    FIXME("(%s, %s) stub\n", debugstr_w(provider_sid), debugstr_w(area));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_EvaluatePoliciesUpdateCurrent(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_FreeURIsOfProviders(LPWSTR *uris, DWORD count)
{
    DWORD i;

    TRACE("(%p, %lu)\n", uris, count);

    if (uris)
    {
        for (i = 0; i < count; i++)
            LocalFree(uris[i]);
        LocalFree(uris);
    }
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAdmxFileData(LPCWSTR enrollment, LPCWSTR app, LPCWSTR uid,
                                                            LPWSTR *data, DWORD *size)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(enrollment), debugstr_w(app), debugstr_w(uid), data, size);
    if (data)
        *data = NULL;
    if (size)
        *size = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllCurrentSidAreaPolicies(LPCWSTR sid, LPCWSTR area, LPCWSTR filter,
                                                                         LPWSTR **policies, DWORD *count)
{
    TRACE("(%s, %s, %s, %p, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(filter), policies, count);
    if (policies)
        *policies = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllCurrentSidAreas(LPCWSTR sid, LPCWSTR filter,
                                                                  LPWSTR **areas, DWORD *count)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(sid), debugstr_w(filter), areas, count);
    if (areas)
        *areas = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllCurrentSids(LPWSTR **sids, DWORD *count)
{
    TRACE("(%p, %p)\n", sids, count);
    if (sids)
        *sids = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllDefaultAreaPolicies(LPCWSTR area, LPCWSTR filter,
                                                                      LPWSTR **policies, DWORD *count)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(area), debugstr_w(filter), policies, count);
    if (policies)
        *policies = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllDefaultAreas(LPWSTR **areas, DWORD *count)
{
    TRACE("(%p, %p)\n", areas, count);
    if (areas)
        *areas = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllProviderContextSidAreaPolicies(LPCWSTR provider_sid, LPCWSTR area,
                                                                                 LPWSTR **policies, DWORD *count)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(provider_sid), debugstr_w(area), policies, count);
    if (policies)
        *policies = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllProviderContextSidAreas(LPCWSTR provider_sid,
                                                                          LPWSTR **areas, DWORD *count)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(provider_sid), areas, count);
    if (areas)
        *areas = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllProviderContextSids(LPCWSTR provider, LPWSTR **sids, DWORD *count)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(provider), sids, count);
    if (sids)
        *sids = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllProviderIds(LPCWSTR filter, LPWSTR **ids, DWORD *count)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(filter), ids, count);
    if (ids)
        *ids = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllProviderPolicyStringValues(LPCWSTR sid, LPCWSTR area,
                                                                             LPCWSTR policy, LPWSTR **values,
                                                                             DWORD *count)
{
    TRACE("(%s, %s, %s, %p, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), values, count);
    if (values)
        *values = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetAllURIsOfProviders(LPCWSTR provider, LPWSTR **uris, DWORD *count)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(provider), uris, count);
    if (uris)
        *uris = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetBinaryPolicyValue(LPCWSTR enrollment, LPCWSTR sid, LPCWSTR area,
                                                                 LPCWSTR policy, BYTE **data, DWORD *size)
{
    FIXME("(%s, %s, %s, %s, %p, %p) stub\n",
          debugstr_w(enrollment), debugstr_w(sid), debugstr_w(area), debugstr_w(policy), data, size);
    if (data)
        *data = NULL;
    if (size)
        *size = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetCurrentPolicyValue(LPCWSTR sid, LPCWSTR area,
                                                                  LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), value);
    if (!area || !policy || !value)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetEnrollmentState(LPCWSTR enrollment, DWORD *state)
{
    TRACE("(%s, %p)\n", debugstr_w(enrollment), state);
    if (!state)
        return E_INVALIDARG;
    *state = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetEnrollmentTypeFromEnrollment(LPCWSTR enrollment, DWORD *type)
{
    TRACE("(%s, %p)\n", debugstr_w(enrollment), type);
    if (!type)
        return E_INVALIDARG;
    *type = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetIntPolicyValue(LPCWSTR enrollment, LPCWSTR sid, LPCWSTR area,
                                                              LPCWSTR policy, int *value)
{
    FIXME("(%s, %s, %s, %s, %p) stub\n",
          debugstr_w(enrollment), debugstr_w(sid), debugstr_w(area), debugstr_w(policy), value);
    if (!area || !policy || !value)
        return E_INVALIDARG;
    *value = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetPolicyDoNotAllowFromMetadata(LPCWSTR area, LPCWSTR policy,
                                                                            BOOL *do_not_allow)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(area), debugstr_w(policy), do_not_allow);
    if (!do_not_allow)
        return E_INVALIDARG;
    *do_not_allow = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetPolicyLowHighRangeFromMetadata(LPCWSTR area, LPCWSTR policy,
                                                                              int *low, int *high)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(area), debugstr_w(policy), low, high);
    if (low)
        *low = 0;
    if (high)
        *high = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetPolicyTypeFromMetadata(LPCWSTR area, LPCWSTR policy,
                                                                      LPCWSTR sid, DWORD *type)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(area), debugstr_w(policy), debugstr_w(sid), type);
    if (!type)
        return E_INVALIDARG;
    *type = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetProviderContextSidAreaPolicyValue(LPCWSTR provider_sid, LPCWSTR area,
                                                                                 LPCWSTR policy, PVOID value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(provider_sid), debugstr_w(area), debugstr_w(policy), value);
    if (!value)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetSnapshotOfPolicyValue(LPCWSTR sid, LPCWSTR area, LPCWSTR policy,
                                                                     PVOID in_opt, PVOID *out_data)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), in_opt, out_data);
    if (out_data)
        *out_data = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetStringPolicyValue(LPCWSTR enrollment, LPCWSTR sid, LPCWSTR area,
                                                                 LPCWSTR policy, LPWSTR *value)
{
    FIXME("(%s, %s, %s, %s, %p) stub\n",
          debugstr_w(enrollment), debugstr_w(sid), debugstr_w(area), debugstr_w(policy), value);
    if (value)
        *value = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetTrueArea(LPCWSTR area, LPCWSTR policy, LPWSTR *true_area, BOOL *found)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(area), debugstr_w(policy), true_area, found);
    if (true_area)
        *true_area = NULL;
    if (found)
        *found = FALSE;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_GetWinningProvider(LPCWSTR sid, LPCWSTR area, LPCWSTR policy,
                                                               LPWSTR *provider)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), provider);
    if (provider)
        *provider = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_IngestAdmxTextBlob(LPCWSTR enrollment, LPCWSTR app, LPCWSTR setting_type,
                                                               LPCWSTR uid, LPCWSTR admx_text)
{
    FIXME("(%s, %s, %s, %s, %p) stub\n",
          debugstr_w(enrollment), debugstr_w(app), debugstr_w(setting_type), debugstr_w(uid), admx_text);
    return E_NOTIMPL;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsADMXIngestionAllowed(BOOL *allowed)
{
    TRACE("(%p)\n", allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsAreaPolicySLAPIAllowed(LPCWSTR sid, LPCWSTR area, LPCWSTR policy,
                                                                     LPCWSTR enrollment, BOOL *allowed)
{
    TRACE("(%s, %s, %s, %s, %p)\n",
          debugstr_w(sid), debugstr_w(area), debugstr_w(policy), debugstr_w(enrollment), allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsAreaPolicySLAPIAllowedGivenSLAPIPolicyString(LPCWSTR sid, LPCWSTR area,
                                                                                           LPCWSTR slapi_str,
                                                                                           BOOL *allowed)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(slapi_str), allowed);
    if (!allowed)
        return E_INVALIDARG;
    *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsPolicyAreaForIngestedAdmx(LPCWSTR area, BOOL *is_admx)
{
    TRACE("(%s, %p)\n", debugstr_w(area), is_admx);
    if (!is_admx)
        return E_INVALIDARG;
    *is_admx = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsPolicySetByMobileDeviceManager(LPCWSTR sid, LPCWSTR area,
                                                                             LPCWSTR policy, BOOL *is_set)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), is_set);
    if (!is_set)
        return E_INVALIDARG;
    *is_set = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsURISetByProvider(LPCWSTR provider, LPCWSTR uri, BOOL *is_set)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(provider), debugstr_w(uri), is_set);
    if (!is_set)
        return E_INVALIDARG;
    *is_set = FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsValidArea(LPCWSTR sid, LPCWSTR area, BOOL *valid)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(sid), debugstr_w(area), valid);
    if (!valid)
        return E_INVALIDARG;
    *valid = (area && area[0]) ? TRUE : FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_IsValidPolicy(LPCWSTR sid, LPCWSTR area, LPCWSTR policy, BOOL *valid)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), valid);
    if (!valid)
        return E_INVALIDARG;
    *valid = (area && area[0] && policy && policy[0]) ? TRUE : FALSE;
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_PerformEvaluatorMerge(LPCWSTR sid, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(sid), flags);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_PublishAnyDelayedWnfs(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_PublishPolicyWNFCache(LPCWSTR area, LPCWSTR policy)
{
    FIXME("(%s, %s) stub\n", debugstr_w(area), debugstr_w(policy));
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_ReadPolicyMetadata(LPCWSTR area, LPCWSTR policy, PVOID meta, DWORD *flags)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(area), debugstr_w(policy), meta, flags);
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI EnterprisePolicyManagerStore_RefreshAll(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_RefreshPerUserPoliciesForMDMEnrollments(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_RemoveRegistryKeypathEASPoliciesIfExchangeDeviceLockPoliciesNotSet(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_SetEnrollmentDormantState(LPCWSTR enrollment, BOOL dormant)
{
    FIXME("(%s, %d) stub\n", debugstr_w(enrollment), dormant);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_SetGlobalValueChangedDirtyFlagInCurrentForArea(LPCWSTR area, BOOL dirty)
{
    FIXME("(%s, %d) stub\n", debugstr_w(area), dirty);
    return S_OK;
}

HRESULT WINAPI EnterprisePolicyManagerStore_SetProviderContextSidAreaPolicyValue(LPCWSTR provider_sid, LPCWSTR area,
                                                                                 LPCWSTR policy, PVOID value,
                                                                                 DWORD flags)
{
    FIXME("(%s, %s, %s, %p, %#lx) stub\n",
          debugstr_w(provider_sid), debugstr_w(area), debugstr_w(policy), value, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI EnterprisePolicyManagerStore_VerifyAdmxPoliciesAreNotSet(LPCWSTR enrollment, LPCWSTR app,
                                                                        LPCWSTR setting_type, LPCWSTR uid, DWORD flags)
{
    TRACE("(%s, %s, %s, %s, %#lx)\n",
          debugstr_w(enrollment), debugstr_w(app), debugstr_w(setting_type), debugstr_w(uid), flags);
    return S_OK;
}

/* MDMWinsOverGP */

HRESULT WINAPI MDMWinsOverGP_IsGPPolicySetByMDMEx(LPCWSTR sid, LPCWSTR area, LPCWSTR policy, BOOL *is_set)
{
    TRACE("(%s, %s, %s, %p)\n", debugstr_w(sid), debugstr_w(area), debugstr_w(policy), is_set);
    if (!is_set)
        return E_INVALIDARG;
    *is_set = FALSE;
    return S_OK;
}

/* PolicyManager memory & generic getters */

HRESULT WINAPI PolicyManager_FreeBinaryValue(BYTE *value)
{
    TRACE("(%p)\n", value);
    if (value)
        LocalFree(value);
    return S_OK;
}

HRESULT WINAPI PolicyManager_FreeGetPolicyData(PVOID policy_data)
{
    TRACE("(%p)\n", policy_data);
    if (policy_data)
        LocalFree(policy_data);
    return S_OK;
}

HRESULT WINAPI PolicyManager_FreeGroupAreaPolicyCollection(PVOID collection)
{
    TRACE("(%p)\n", collection);
    if (collection)
        LocalFree(collection);
    return S_OK;
}

HRESULT WINAPI PolicyManager_FreeStringValue(LPWSTR value)
{
    TRACE("(%p)\n", value);
    if (value)
        LocalFree(value);
    return S_OK;
}

HRESULT WINAPI PolicyManager_FreeStringValues(LPWSTR *values, DWORD count)
{
    DWORD i;

    TRACE("(%p, %lu)\n", values, count);

    if (values)
    {
        for (i = 0; i < count; i++)
            LocalFree(values[i]);
        LocalFree(values);
    }
    return S_OK;
}

HRESULT WINAPI PolicyManager_GetGroupAreaPolicyCollectionGivenGroupName(LPCWSTR group_name, PVOID *collection)
{
    FIXME("(%s, %p) stub\n", debugstr_w(group_name), collection);
    if (!group_name || !collection)
        return E_INVALIDARG;
    *collection = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicy(LPCWSTR area, LPCWSTR name, PVOID in_data, PVOID *out_data)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(area), debugstr_w(name), in_data, out_data);
    if (!area || !name || !out_data)
        return E_INVALIDARG;
    *out_data = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyBinary(LPCWSTR area, LPCWSTR name, BYTE **data, DWORD *size)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(area), debugstr_w(name), data, size);
    if (!area || !name || !data || !size)
        return E_INVALIDARG;
    *data = NULL;
    *size = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyBinaryGivenEnrollmentId(LPCWSTR enrollment, LPCWSTR area, LPCWSTR name,
                                                              BYTE **data, DWORD *size)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(enrollment), debugstr_w(area), debugstr_w(name), data, size);
    if (!area || !name || !data || !size)
        return E_INVALIDARG;
    *data = NULL;
    *size = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyInt(LPCWSTR area, LPCWSTR name, int *value)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(area), debugstr_w(name), value);
    if (!area || !name || !value)
        return E_INVALIDARG;
    *value = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyIntGivenEnrollmentId(LPCWSTR enrollment, LPCWSTR area, LPCWSTR name, int *value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(enrollment), debugstr_w(area), debugstr_w(name), value);
    if (!area || !name || !value)
        return E_INVALIDARG;
    *value = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyString(LPCWSTR area, LPCWSTR name, LPWSTR *value)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(area), debugstr_w(name), value);
    if (!area || !name || !value)
        return E_INVALIDARG;
    *value = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyStringGivenEnrollmentId(LPCWSTR enrollment, LPCWSTR area,
                                                              LPCWSTR name, LPWSTR *value)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(enrollment), debugstr_w(area), debugstr_w(name), value);
    if (!area || !name || !value)
        return E_INVALIDARG;
    *value = NULL;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_GetPolicyStringValues(LPCWSTR area, LPCWSTR name, LPWSTR **values, DWORD *count)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(area), debugstr_w(name), values, count);
    if (!area || !name || !values || !count)
        return E_INVALIDARG;
    *values = NULL;
    *count = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI PolicyManager_IsPolicySetByMobileDeviceManager(LPCWSTR area, LPCWSTR name, BOOL *is_set)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(area), debugstr_w(name), is_set);
    if (!area || !name || !is_set)
        return E_INVALIDARG;
    *is_set = FALSE;
    return S_OK;
}

HRESULT WINAPI PolicyManager_PublishPolicyWNFCache(LPCWSTR area, LPCWSTR name)
{
    FIXME("(%s, %s) stub\n", debugstr_w(area), debugstr_w(name));
    return S_OK;
}

/* PolicyManager typed policy helpers (sensible non-MDM defaults) */

HRESULT WINAPI PolicyManager_GetAboveLockPolicy_AllowActionCenterNotifications(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetAccountsPolicy_AllowAddingNonMicrosoftAccountsManually(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetAccountsPolicy_AllowMicrosoftAccountConnection(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetApplicationManagementPolicy_AllowStore(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetApplicationManagementPolicy_ApplicationRestrictions(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetBrowserPolicy_AllowBrowser(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetCameraPolicy_AllowCamera(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetConnectivityPolicy_AllowNFC(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetConnectivityPolicy_AllowUSBConnection(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_AllowIdleReturnWithoutPassword(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_AllowSimpleDevicePassword(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_AlphanumericDevicePasswordRequired(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_DevicePasswordEnabled(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_DevicePasswordExpiration(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_DevicePasswordHistory(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_MaxDevicePasswordFailedAttempts(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_MaxInactivityTimeDeviceLock(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_MinDevicePasswordComplexCharacters(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetDeviceLockPolicy_MinDevicePasswordLength(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetExperiencePolicy_AllowCopyPaste(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetExperiencePolicy_AllowCortana(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetExperiencePolicy_AllowScreenCapture(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetExperiencePolicy_AllowSyncMySettings(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetExperiencePolicy_AllowVoiceRecording(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetSearchPolicy_AllowSearchToUseLocation(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetSearchPolicy_SafeSearchPermissions(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetSecurityPolicy_AllowManualRootCertificateInstallation(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetSecurityPolicy_RequireDeviceEncryption(int *v)
{ return return_default_int_policy(v, 0, __func__); }

HRESULT WINAPI PolicyManager_GetSystemPolicy_AllowLocation(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetSystemPolicy_AllowStorageCard(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetSystemPolicy_AllowUserToResetPhone(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetWiFiPolicy_AllowAutoConnectToWiFiSenseHotspots(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetWiFiPolicy_AllowInternetSharing(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetWiFiPolicy_AllowManualWiFiConfiguration(int *v)
{ return return_default_int_policy(v, 1, __func__); }

HRESULT WINAPI PolicyManager_GetWiFiPolicy_AllowWiFi(int *v)
{ return return_default_int_policy(v, 1, __func__); }

/* SettingsManagerStore */

HRESULT WINAPI SettingsManagerStore_GetWnfsForSettingPath(LPCWSTR area, LPCWSTR policy, LPCWSTR sid,
                                                          ULONGLONG **wnfs, DWORD *count)
{
    TRACE("(%s, %s, %s, %p, %p)\n", debugstr_w(area), debugstr_w(policy), debugstr_w(sid), wnfs, count);
    if (wnfs)
        *wnfs = NULL;
    if (count)
        *count = 0;
    return S_OK;
}

HRESULT WINAPI SettingsManagerStore_ReleaseWnfNames(ULONGLONG *wnfs, DWORD count)
{
    TRACE("(%p, %lu)\n", wnfs, count);
    if (wnfs)
        LocalFree(wnfs);
    return S_OK;
}
