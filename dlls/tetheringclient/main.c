/*
 * Mobile Hotspot / Tethering Client API
 *
 * Copyright 2026 Wine Contributors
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(tethering);

static BOOL peerless_timeout_enabled = TRUE;
static DWORD last_api_error = ERROR_SUCCESS;

HRESULT WINAPI TetheringInitApi(void)
{
    TRACE("()\n");
    last_api_error = ERROR_SUCCESS;
    return S_OK;
}

VOID WINAPI TetheringDeinitApi(void)
{
    TRACE("()\n");
}

VOID WINAPI TetheringFreeMemory(PVOID mem)
{
    TRACE("(%p)\n", mem);
    if (mem) HeapFree(GetProcessHeap(), 0, mem);
}

VOID WINAPI TetheringFreePeerList(PVOID peer_list)
{
    TRACE("(%p)\n", peer_list);
    if (peer_list) HeapFree(GetProcessHeap(), 0, peer_list);
}

DWORD WINAPI TetheringGetLastApiError(void)
{
    TRACE("()\n");
    return last_api_error;
}

LPCWSTR WINAPI TetheringGetErrorString(DWORD error)
{
    TRACE("(%#lx)\n", error);

    switch (error)
    {
    case ERROR_SUCCESS:
        return L"Success";
    case ERROR_INVALID_PARAMETER:
        return L"Invalid parameter";
    case ERROR_NOT_SUPPORTED:
        return L"Not supported";
    default:
        return L"Unknown tethering error";
    }
}

HRESULT WINAPI IsTetheringGPAllowed(BOOL *allowed)
{
    TRACE("(%p)\n", allowed);

    if (!allowed) return E_POINTER;
    *allowed = FALSE;
    return S_OK;
}

HRESULT WINAPI TetheringIsAllowed(const GUID *interface_guid, DWORD *capability)
{
    TRACE("(%s, %p)\n", debugstr_guid(interface_guid), capability);

    if (!capability) return E_POINTER;
    *capability = 0;
    return S_OK;
}

HRESULT WINAPI TetheringIsAuthSupported(const GUID *interface_guid, BOOL *supported)
{
    TRACE("(%s, %p)\n", debugstr_guid(interface_guid), supported);

    if (!supported) return E_POINTER;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI TetheringIsFrequencySupported(DWORD band, BOOL *supported)
{
    TRACE("(%lu, %p)\n", band, supported);

    if (!supported) return E_POINTER;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI TetheringGetSharingState(DWORD *state, DWORD *reason)
{
    TRACE("(%p, %p)\n", state, reason);

    if (!state) return E_POINTER;
    *state = 0;
    if (reason) *reason = 0;
    return S_OK;
}

HRESULT WINAPI TetheringGetClientCount(DWORD *count, DWORD *reserved)
{
    TRACE("(%p, %p)\n", count, reserved);

    if (!count) return E_POINTER;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI TetheringGetMaxClientCount(DWORD *max_count, DWORD *reserved)
{
    TRACE("(%p, %p)\n", max_count, reserved);

    if (!max_count) return E_POINTER;
    *max_count = 8;
    return S_OK;
}

HRESULT WINAPI TetheringGetIsPeerlessTimeoutEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);

    if (!enabled) return E_POINTER;
    *enabled = peerless_timeout_enabled;
    return S_OK;
}

HRESULT WINAPI TetheringSetIsPeerlessTimeoutEnabled(BOOL enabled)
{
    TRACE("(%d)\n", enabled);
    peerless_timeout_enabled = !!enabled;
    return S_OK;
}

HRESULT WINAPI TetheringGetPeerList(PVOID arg1, DWORD *count, PVOID *peer_list)
{
    TRACE("(%p, %p, %p)\n", arg1, count, peer_list);

    if (count) *count = 0;
    if (peer_list) *peer_list = NULL;
    return S_OK;
}

HRESULT WINAPI TetheringGetDefaultInterface(GUID *interface_guid, DWORD *if_type, PVOID reserved)
{
    FIXME("(%p, %p, %p): stub\n", interface_guid, if_type, reserved);
    last_api_error = ERROR_NOT_FOUND;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI TetheringGetPreferredInterface(GUID *interface_guid, DWORD *if_type)
{
    FIXME("(%p, %p): stub\n", interface_guid, if_type);
    last_api_error = ERROR_NOT_FOUND;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI TetheringSetPreferredInterface(const GUID *interface_guid, PVOID reserved)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(interface_guid), reserved);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringGetPrivateConnectionSettings(const GUID *interface_guid, DWORD flags,
                                                     PVOID settings, PVOID reserved)
{
    FIXME("(%s, %#lx, %p, %p): stub\n", debugstr_guid(interface_guid), flags, settings, reserved);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSetPrivateConnectionSettings(PVOID settings, PVOID reserved)
{
    FIXME("(%p, %p): stub\n", settings, reserved);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSetPrivateConnectionSettingsAsync(PVOID settings, PVOID callback)
{
    FIXME("(%p, %p): stub\n", settings, callback);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringGetPublicConnectionSettings(PVOID settings, PVOID reserved)
{
    FIXME("(%p, %p): stub\n", settings, reserved);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSetPublicConnectionSettings(PVOID settings, PVOID reserved)
{
    FIXME("(%p, %p): stub\n", settings, reserved);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringGetSharedInterfaceIndices(PVOID indices, DWORD *count)
{
    FIXME("(%p, %p): stub\n", indices, count);
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI TetheringGetSimIccidForInterfaceGuid(GUID interface_guid, LPWSTR *iccid)
{
    FIXME("(%s, %p): stub\n", debugstr_guid(&interface_guid), iccid);
    if (iccid) *iccid = NULL;
    last_api_error = ERROR_NOT_FOUND;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI TetheringAuthorize(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringRegisterNotification(PVOID callback, PVOID context,
                                             PVOID reserved, PHANDLE reg_handle)
{
    FIXME("(%p, %p, %p, %p): stub\n", callback, context, reserved, reg_handle);
    if (!reg_handle) return E_POINTER;
    *reg_handle = (HANDLE)(ULONG_PTR)1;
    return S_OK;
}

HRESULT WINAPI TetheringUnregisterNotification(HANDLE reg_handle)
{
    FIXME("(%p): stub\n", reg_handle);
    return S_OK;
}

HRESULT WINAPI TetheringSetSharingState(DWORD state, PVOID reserved)
{
    FIXME("(%lu, %p): stub\n", state, reserved);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSetSharingStateAsync(DWORD state, PVOID callback)
{
    FIXME("(%lu, %p): stub\n", state, callback);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringStartSharing(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringStartSharingAsync(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringStartSharingWithSessionSettingsAsync(PVOID arg1, PVOID arg2, PVOID arg3)
{
    FIXME("(%p, %p, %p): stub\n", arg1, arg2, arg3);
    last_api_error = ERROR_NOT_SUPPORTED;
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringStopSharing(void)
{
    FIXME("(): stub\n");
    return S_OK;
}

HRESULT WINAPI TetheringStopSharingAsync(void)
{
    FIXME("(): stub\n");
    return S_OK;
}

VOID WINAPI TetheringSettingsFreeAutoLoadSettings(void)
{
    TRACE("()\n");
}

VOID WINAPI TetheringSettingsFreeSettingValue(PVOID value)
{
    TRACE("(%p)\n", value);
    if (value) HeapFree(GetProcessHeap(), 0, value);
}

HRESULT WINAPI TetheringSettingsGenerateDefaultPrivateConnectionSettings(void)
{
    FIXME("(): stub\n");
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSettingsGenerateDefaultPublicConnectionSettings(void)
{
    FIXME("(): stub\n");
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSettingsLoadAutoLoadSettings(void)
{
    FIXME("(): stub\n");
    return S_OK;
}

PVOID WINAPI TetheringSettingsGetSettingValueGlobal(DWORD setting_id)
{
    FIXME("(%lu): stub\n", setting_id);
    return NULL;
}

PVOID WINAPI TetheringSettingsGetSettingValueWithGuid(const GUID *guid, DWORD setting_id)
{
    FIXME("(%s, %lu): stub\n", debugstr_guid(guid), setting_id);
    return NULL;
}

PVOID WINAPI TetheringSettingsGetSettingValueWithIccid(LPCWSTR iccid, DWORD setting_id)
{
    FIXME("(%s, %lu): stub\n", debugstr_w(iccid), setting_id);
    return NULL;
}

HRESULT WINAPI TetheringSettingsResetSettingToDefaultGlobal(DWORD setting_id)
{
    FIXME("(%lu): stub\n", setting_id);
    return S_OK;
}

HRESULT WINAPI TetheringSettingsResetSettingToDefaultWithGuid(const GUID *guid, DWORD setting_id)
{
    FIXME("(%s, %lu): stub\n", debugstr_guid(guid), setting_id);
    return S_OK;
}

HRESULT WINAPI TetheringSettingsResetSettingToDefaultWithIccid(LPCWSTR iccid, DWORD setting_id)
{
    FIXME("(%s, %lu): stub\n", debugstr_w(iccid), setting_id);
    return S_OK;
}

HRESULT WINAPI TetheringSettingsSaveSettingGlobal(DWORD setting_id, PVOID value, DWORD size)
{
    FIXME("(%lu, %p, %lu): stub\n", setting_id, value, size);
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSettingsSaveSettingWithGuid(const GUID *guid, DWORD setting_id,
                                                    PVOID value, DWORD size)
{
    FIXME("(%s, %lu, %p, %lu): stub\n", debugstr_guid(guid), setting_id, value, size);
    return E_NOTIMPL;
}

HRESULT WINAPI TetheringSettingsSaveSettingWithIccid(LPCWSTR iccid, DWORD setting_id,
                                                     PVOID value, DWORD size)
{
    FIXME("(%s, %lu, %p, %lu): stub\n", debugstr_w(iccid), setting_id, value, size);
    return E_NOTIMPL;
}
