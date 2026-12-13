/*
 * Windows Lockdown Policy (WLDP) implementation
 *
 * Copyright 2023 Nikolay Sivov for CodeWeavers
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
#include <stdlib.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"

#include "wldp.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wldp);

static LONG lockdown_restriction = WLDP_WINDOWS_LOCKDOWN_RESTRICTION_NONE;

/***********************************************************************
 *      WldpIsDynamicCodePolicyEnabled (wldp.@)
 */
HRESULT WINAPI WldpIsDynamicCodePolicyEnabled(BOOL *is_enabled)
{
    TRACE("(%p)\n", is_enabled);

    if (!is_enabled)
        return E_INVALIDARG;

    *is_enabled = FALSE;
    return S_OK;
}

/***********************************************************************
 *      WldpGetLockdownPolicy (wldp.@)
 */
HRESULT WINAPI WldpGetLockdownPolicy(WLDP_HOST_INFORMATION *info, DWORD *state, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", info, state, flags);

    if (!state)
        return E_INVALIDARG;

    if (!info && flags)
        return E_INVALIDARG;

    *state = WLDP_LOCKDOWN_DEFINED_FLAG;
    if (!info)
        return HRESULT_FROM_NT(STATUS_SUCCESS);

    if (info->dwRevision != WLDP_HOST_INFORMATION_REVISION)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpQueryWindowsLockdownMode (wldp.@)
 */
HRESULT WINAPI WldpQueryWindowsLockdownMode(WLDP_WINDOWS_LOCKDOWN_MODE *lockdown_mode)
{
    TRACE("(%p)\n", lockdown_mode);

    if (!lockdown_mode)
        return E_INVALIDARG;

    *lockdown_mode = WLDP_WINDOWS_LOCKDOWN_MODE_UNLOCKED;
    return S_OK;
}

/***********************************************************************
 *      WldpQueryWindowsLockdownRestriction (wldp.@)
 */
HRESULT WINAPI WldpQueryWindowsLockdownRestriction(WLDP_WINDOWS_LOCKDOWN_RESTRICTION *restriction)
{
    TRACE("(%p)\n", restriction);

    if (!restriction)
        return E_INVALIDARG;

    *restriction = (WLDP_WINDOWS_LOCKDOWN_RESTRICTION)InterlockedCompareExchange(&lockdown_restriction, 0, 0);
    return S_OK;
}

/***********************************************************************
 *      WldpSetWindowsLockdownRestriction (wldp.@)
 */
HRESULT WINAPI WldpSetWindowsLockdownRestriction(WLDP_WINDOWS_LOCKDOWN_RESTRICTION restriction)
{
    TRACE("(%u)\n", restriction);

    if (restriction >= WLDP_WINDOWS_LOCKDOWN_RESTRICTION_MAX)
        return E_INVALIDARG;

    if (restriction == WLDP_WINDOWS_LOCKDOWN_RESTRICTION_NOUNLOCK_PERMANENT)
        return E_ACCESSDENIED;

    InterlockedExchange(&lockdown_restriction, (LONG)restriction);
    return S_OK;
}

/***********************************************************************
 *      WldpCanExecuteBuffer (wldp.@)
 */
HRESULT WINAPI WldpCanExecuteBuffer(const GUID *host, WLDP_EXECUTION_EVALUATION_OPTIONS options,
        const BYTE *buffer, ULONG buffer_size, const WCHAR *audit_info, WLDP_EXECUTION_POLICY *result)
{
    TRACE("(%s, %#x, %p, %lu, %s, %p)\n", debugstr_guid(host), options,
            buffer, buffer_size, debugstr_w(audit_info), result);

    if (!host || !buffer || !buffer_size || !result)
        return E_INVALIDARG;

    *result = WLDP_EXECUTION_POLICY_ALLOWED;
    return S_OK;
}

/***********************************************************************
 *      WldpCanExecuteFile (wldp.@)
 */
HRESULT WINAPI WldpCanExecuteFile(const GUID *host, WLDP_EXECUTION_EVALUATION_OPTIONS options,
        HANDLE file_handle, const WCHAR *audit_info, WLDP_EXECUTION_POLICY *result)
{
    TRACE("(%s, %#x, %p, %s, %p)\n", debugstr_guid(host), options,
            file_handle, debugstr_w(audit_info), result);

    if (!host || !file_handle || file_handle == INVALID_HANDLE_VALUE || !result)
        return E_INVALIDARG;

    *result = WLDP_EXECUTION_POLICY_ALLOWED;
    return S_OK;
}

/***********************************************************************
 *      WldpCanExecuteFileFromDetachedSignature (wldp.@)
 */
HRESULT WINAPI WldpCanExecuteFileFromDetachedSignature(const GUID *host,
        WLDP_EXECUTION_EVALUATION_OPTIONS options, HANDLE file_handle,
        HANDLE signature_handle, const WCHAR *audit_info, WLDP_EXECUTION_POLICY *result)
{
    TRACE("(%s, %#x, %p, %p, %s, %p)\n", debugstr_guid(host), options,
            file_handle, signature_handle, debugstr_w(audit_info), result);

    if (!host || !file_handle || file_handle == INVALID_HANDLE_VALUE ||
            !signature_handle || signature_handle == INVALID_HANDLE_VALUE || !result)
        return E_INVALIDARG;

    *result = WLDP_EXECUTION_POLICY_ALLOWED;
    return S_OK;
}

/***********************************************************************
 *      WldpCanExecuteStream (wldp.@)
 */
HRESULT WINAPI WldpCanExecuteStream(const GUID *host, WLDP_EXECUTION_EVALUATION_OPTIONS options,
        struct IStream *stream, const WCHAR *audit_info, WLDP_EXECUTION_POLICY *result)
{
    TRACE("(%s, %#x, %p, %s, %p)\n", debugstr_guid(host), options,
            stream, debugstr_w(audit_info), result);

    if (!host || !stream || !result)
        return E_INVALIDARG;

    *result = WLDP_EXECUTION_POLICY_ALLOWED;
    return S_OK;
}

/***********************************************************************
 *      WldpGetApplicationSettingBoolean (wldp.@)
 */
HRESULT WINAPI WldpGetApplicationSettingBoolean(const WCHAR *id, const WCHAR *setting, BOOL *result)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(id), debugstr_w(setting), result);

    if (!id || !setting || !result)
        return E_INVALIDARG;

    *result = FALSE;
    return S_OK;
}

/***********************************************************************
 *      WldpGetApplicationSettingStringList (wldp.@)
 */
HRESULT WINAPI WldpGetApplicationSettingStringList(const WCHAR *id, const WCHAR *setting,
        SIZE_T data_count, SIZE_T *required_count, WCHAR *result)
{
    TRACE("(%s, %s, %Iu, %p, %p)\n", debugstr_w(id), debugstr_w(setting),
            data_count, required_count, result);

    if (!id || !setting || !required_count)
        return E_INVALIDARG;

    *required_count = 0;
    if (result && data_count)
        result[0] = 0;
    return S_OK;
}

/***********************************************************************
 *      WldpGetApplicationSettingStringSet (wldp.@)
 */
HRESULT WINAPI WldpGetApplicationSettingStringSet(const WCHAR *id, const WCHAR *setting,
        SIZE_T data_count, SIZE_T *required_count, WCHAR *result)
{
    TRACE("(%s, %s, %Iu, %p, %p)\n", debugstr_w(id), debugstr_w(setting),
            data_count, required_count, result);

    if (!id || !setting || !required_count)
        return E_INVALIDARG;

    *required_count = 0;
    if (result && data_count)
        result[0] = 0;
    return S_OK;
}

/***********************************************************************
 *      WldpIsClassInApprovedList (wldp.@)
 */
HRESULT WINAPI WldpIsClassInApprovedList(const GUID *class_id, WLDP_HOST_INFORMATION *host_info,
        BOOL *is_approved, DWORD optional_flags)
{
    TRACE("(%s, %p, %p, %#lx)\n", debugstr_guid(class_id), host_info, is_approved, optional_flags);

    if (!class_id || !host_info || !is_approved)
        return E_INVALIDARG;

    if (host_info->dwRevision != WLDP_HOST_INFORMATION_REVISION)
        return E_INVALIDARG;

    *is_approved = TRUE;
    return S_OK;
}

/***********************************************************************
 *      WldpIsAllowedEntryPoint (wldp.@)
 */
HRESULT WINAPI WldpIsAllowedEntryPoint(DWORD host_type, void *source, const WCHAR *entry_point,
        BOOL *is_allowed)
{
    TRACE("(%lu, %p, %s, %p)\n", host_type, source, debugstr_w(entry_point), is_allowed);

    if (!is_allowed)
        return E_INVALIDARG;

    *is_allowed = TRUE;
    return S_OK;
}

/***********************************************************************
 *      WldpIsAppApprovedByPolicy (wldp.@)
 */
HRESULT WINAPI WldpIsAppApprovedByPolicy(const WCHAR *package_family_name, UINT64 timestamp)
{
    TRACE("(%s, %I64u)\n", debugstr_w(package_family_name), timestamp);

    if (!package_family_name)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpIsDebugAllowed (wldp.@)
 */
HRESULT WINAPI WldpIsDebugAllowed(void *process_info, BOOL *is_allowed)
{
    TRACE("(%p, %p)\n", process_info, is_allowed);

    if (!process_info || !is_allowed)
        return E_INVALIDARG;

    *is_allowed = TRUE;
    return S_OK;
}

/***********************************************************************
 *      WldpIsProductionConfiguration (wldp.@)
 */
HRESULT WINAPI WldpIsProductionConfiguration(BOOL *is_production)
{
    TRACE("(%p)\n", is_production);

    if (!is_production)
        return E_INVALIDARG;

    *is_production = TRUE;
    return S_OK;
}

/***********************************************************************
 *      WldpIsWcosProductionConfiguration (wldp.@)
 */
HRESULT WINAPI WldpIsWcosProductionConfiguration(BOOL *is_production)
{
    TRACE("(%p)\n", is_production);

    if (!is_production)
        return E_INVALIDARG;

    *is_production = TRUE;
    return S_OK;
}

/***********************************************************************
 *      WldpResetProductionConfiguration (wldp.@)
 */
HRESULT WINAPI WldpResetProductionConfiguration(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *      WldpResetWcosProductionConfiguration (wldp.@)
 */
HRESULT WINAPI WldpResetWcosProductionConfiguration(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *      WldpCheckDeviceEncryptionNotStarted (wldp.@)
 */
HRESULT WINAPI WldpCheckDeviceEncryptionNotStarted(BOOL *not_started)
{
    TRACE("(%p)\n", not_started);

    if (!not_started)
        return E_POINTER;

    *not_started = TRUE;
    return S_OK;
}

/***********************************************************************
 *      WldpCheckWcosDeviceEncryptionSecure (wldp.@)
 */
HRESULT WINAPI WldpCheckWcosDeviceEncryptionSecure(BOOL *is_secure)
{
    TRACE("(%p)\n", is_secure);

    if (!is_secure)
        return E_POINTER;

    *is_secure = FALSE;
    return S_OK;
}

/***********************************************************************
 *      WldpQueryDeviceSecurityInformation (wldp.@)
 */
HRESULT WINAPI WldpQueryDeviceSecurityInformation(WLDP_DEVICE_SECURITY_INFORMATION *info,
        DWORD info_length, DWORD *return_length)
{
    const DWORD required = sizeof(*info) + 32;

    TRACE("(%p, %lu, %p)\n", info, info_length, return_length);

    if (info_length < required)
    {
        if (return_length)
            *return_length = required;
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    if (!info)
        return E_INVALIDARG;

    memset(info, 0, required);
    info->UnlockIdSize = 32;
    info->UnlockId = (BYTE *)(info + 1);
    if (return_length)
        *return_length = required;
    return S_OK;
}

/***********************************************************************
 *      WldpQueryDynamicCodeTrust (wldp.@)
 */
HRESULT WINAPI WldpQueryDynamicCodeTrust(HANDLE file_handle, void *base_image, ULONG image_size)
{
    TRACE("(%p, %p, %lu)\n", file_handle, base_image, image_size);

    if (!file_handle && !base_image)
        return E_INVALIDARG;

    if ((base_image && !image_size) || (!base_image && image_size))
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpSetDynamicCodeTrust (wldp.@)
 */
HRESULT WINAPI WldpSetDynamicCodeTrust(HANDLE file_handle)
{
    TRACE("(%p)\n", file_handle);

    if (!file_handle || file_handle == INVALID_HANDLE_VALUE)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpAddDeveloperCertificateForDynamicCodeTrust (wldp.@)
 */
HRESULT WINAPI WldpAddDeveloperCertificateForDynamicCodeTrust(const void *cert_context)
{
    TRACE("(%p)\n", cert_context);

    if (!cert_context)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpQueryPolicySettingEnabled (wldp.@)
 */
HRESULT WINAPI WldpQueryPolicySettingEnabled(WLDP_POLICY_SETTING setting, BOOL *enabled)
{
    TRACE("(%u, %p)\n", setting, enabled);

    if (!enabled)
        return HRESULT_FROM_NT(STATUS_INVALID_PARAMETER);

    *enabled = FALSE;
    if (setting != WLDP_POLICY_SETTING_AV_PERF_MODE)
        return HRESULT_FROM_NT(STATUS_INVALID_PARAMETER);

    return S_OK;
}

/***********************************************************************
 *      WldpQueryPolicySettingEnabled2 (wldp.@)
 */
HRESULT WINAPI WldpQueryPolicySettingEnabled2(const WCHAR *setting, BOOL *enabled)
{
    TRACE("(%s, %p)\n", debugstr_w(setting), enabled);

    if (!setting || !enabled)
        return HRESULT_FROM_NT(STATUS_INVALID_PARAMETER);

    *enabled = FALSE;
    return S_OK;
}

/***********************************************************************
 *      WldpQuerySecurityPolicy (wldp.@)
 */
HRESULT WINAPI WldpQuerySecurityPolicy(const UNICODE_STRING *provider, const UNICODE_STRING *key,
        const UNICODE_STRING *value_name, DWORD *value_type, void *value, DWORD *value_size)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", provider, key, value_name, value_type, value, value_size);

    if (!provider || !key || !value_name || !value_type || !value_size)
        return E_INVALIDARG;

    *value_type = 0;
    *value_size = 0;
    return HRESULT_FROM_NT(STATUS_OBJECT_NAME_NOT_FOUND);
}

/***********************************************************************
 *      WldpInstallEndpointSecurityPolicy (wldp.@)
 */
HRESULT WINAPI WldpInstallEndpointSecurityPolicy(const void *policy_id, const void *policy_data,
        UINT64 *result_handle)
{
    TRACE("(%p, %p, %p)\n", policy_id, policy_data, result_handle);

    if (!policy_id || !policy_data || !result_handle)
        return E_INVALIDARG;

    *result_handle = 0;
    return S_OK;
}

/***********************************************************************
 *      WldpUninstallEndpointSecurityPolicy (wldp.@)
 */
HRESULT WINAPI WldpUninstallEndpointSecurityPolicy(const void *policy_id, const void *policy_info)
{
    TRACE("(%p, %p)\n", policy_id, policy_info);

    if (!policy_id || !policy_info)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpSetProcessAgentId (wldp.@)
 */
HRESULT WINAPI WldpSetProcessAgentId(HANDLE process, const WCHAR *agent_id)
{
    TRACE("(%p, %s)\n", process, debugstr_w(agent_id));

    if (!process || !agent_id || !agent_id[0])
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WldpSendSmartAppControlBlockToast2 (wldp.@)
 */
HRESULT WINAPI WldpSendSmartAppControlBlockToast2(const WCHAR *app_name, const WCHAR *file_path,
        DWORD reason)
{
    TRACE("(%s, %s, %#lx)\n", debugstr_w(app_name), debugstr_w(file_path), reason);
    return S_OK;
}

/***********************************************************************
 *      WldpSendSmartAppControlSwitchEnforceToast (wldp.@)
 */
HRESULT WINAPI WldpSendSmartAppControlSwitchEnforceToast(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *      WldpSendWhqlOnlyBlockToast (wldp.@)
 */
HRESULT WINAPI WldpSendWhqlOnlyBlockToast(const WCHAR *driver_name)
{
    TRACE("(%s)\n", debugstr_w(driver_name));
    return S_OK;
}

/***********************************************************************
 *      Experimental_WldpQueryBaselineSecurityMode (wldp.@)
 */
HRESULT WINAPI Experimental_WldpQueryBaselineSecurityMode(DWORD *mode, DWORD *flags,
        DWORD buffer_size, void *buffer, DWORD *required_size)
{
    TRACE("(%p, %p, %lu, %p, %p)\n", mode, flags, buffer_size, buffer, required_size);

    if (!mode || !required_size)
        return E_INVALIDARG;

    *mode = 0;
    *required_size = 0;
    if (flags)
        *flags = 0;

    if (!buffer && buffer_size)
        return E_INVALIDARG;

    *required_size = 8;
    if (buffer)
    {
        if (buffer_size < 8)
            return HRESULT_FROM_WIN32(ERROR_MORE_DATA);
        memset(buffer, 0, 8);
    }

    return S_OK;
}
