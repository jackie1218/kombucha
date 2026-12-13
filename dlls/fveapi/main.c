/*
 * BitLocker Full Volume Encryption API (fveapi.dll)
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fveapi);

#define FVE_VOLUME_MAGIC 0x46564556 /* 'FVEV' */

struct fve_volume
{
    DWORD magic;
    DWORD flags;
    WCHAR name[MAX_PATH];
};

typedef struct _FVE_STATUS_V1
{
    DWORD StructureSize;
    DWORD StructureVersion;
    WORD FveVersion;
    DWORD Flags;
    double ConvertedPercent;
    HRESULT LastConvertStatus;
    DWORD VolType;
    DWORD ExtendedFlags;
} FVE_STATUS_V1;

static struct fve_volume *fve_alloc_volume(const WCHAR *volume_name, DWORD flags)
{
    struct fve_volume *vol = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*vol));
    if (vol)
    {
        vol->magic = FVE_VOLUME_MAGIC;
        vol->flags = flags;
        if (volume_name)
            lstrcpynW(vol->name, volume_name, ARRAY_SIZE(vol->name));
    }
    return vol;
}

static BOOL fve_valid_volume(HANDLE handle)
{
    struct fve_volume *vol = handle;
    return vol && vol->magic == FVE_VOLUME_MAGIC;
}

HRESULT WINAPI FveAddAuthMethodInformation(HANDLE vol, const void *auth_info, GUID *auth_guid)
{
    FIXME("(%p, %p, %p) stub\n", vol, auth_info, auth_guid);
    if (!fve_valid_volume(vol) || !auth_info)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAddAuthMethodSid(HANDLE vol, const void *sid, DWORD flags, const void *info, GUID *auth_guid)
{
    FIXME("(%p, %p, %#lx, %p, %p) stub\n", vol, sid, flags, info, auth_guid);
    if (!fve_valid_volume(vol) || !sid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAddPredictiveTpmProtector(HANDLE vol, GUID *auth_guid)
{
    FIXME("(%p, %p) stub\n", vol, auth_guid);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveApplyGroupPolicy(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveApplyNkpCertChanges(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAttemptAutoUnlock(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveAuthElementFromPassPhraseW(const WCHAR *passphrase, void *auth_element)
{
    FIXME("(%p, %p) stub\n", passphrase, auth_element);
    if (!passphrase || !auth_element)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementFromPinW(const WCHAR *pin, void *auth_element)
{
    FIXME("(%p, %p) stub\n", pin, auth_element);
    if (!pin || !auth_element)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementFromRecoveryPasswordW(const WCHAR *password, void *auth_element)
{
    FIXME("(%p, %p) stub\n", password, auth_element);
    if (!password || !auth_element)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementGetKeyFileNameW(const GUID *guid, WCHAR *filename, DWORD length)
{
    FIXME("(%s, %p, %lu) stub\n", debugstr_guid(guid), filename, length);
    if (!guid || !filename || !length)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementReadExternalKeyW(const WCHAR *path, void *auth_element, DWORD flags, GUID *guid)
{
    FIXME("(%s, %p, %#lx, %p) stub\n", debugstr_w(path), auth_element, flags, guid);
    if (!path || !auth_element)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementToRecoveryPasswordW(const void *auth_element, WCHAR *password, DWORD length)
{
    FIXME("(%p, %p, %lu) stub\n", auth_element, password, length);
    if (!auth_element || !password || !length)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementWriteExternalKeyExW(const void *auth_element, const WCHAR *path, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", auth_element, debugstr_w(path), flags);
    if (!auth_element || !path)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveAuthElementWriteExternalKeyW(const void *auth_element, const WCHAR *path)
{
    return FveAuthElementWriteExternalKeyExW(auth_element, path, 0);
}

HRESULT WINAPI FveBackupRecoveryInformationToAAD(HANDLE vol, const GUID *auth_guid, const WCHAR *param)
{
    FIXME("(%p, %s, %s) stub\n", vol, debugstr_guid(auth_guid), debugstr_w(param));
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveBackupRecoveryInformationToADEx(HANDLE vol, const GUID *auth_guid, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", vol, debugstr_guid(auth_guid), flags);
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveBackupRecoveryInformationToAD(HANDLE vol, const GUID *auth_guid)
{
    return FveBackupRecoveryInformationToADEx(vol, auth_guid, 0);
}

HRESULT WINAPI FveBindDataVolume(HANDLE data_vol, HANDLE os_vol)
{
    FIXME("(%p, %p) stub\n", data_vol, os_vol);
    if (!fve_valid_volume(data_vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveCanPinExceptionPolicyBeApplied(BOOL *can_apply)
{
    TRACE("(%p)\n", can_apply);
    if (!can_apply)
        return E_INVALIDARG;
    *can_apply = FALSE;
    return S_OK;
}

HRESULT WINAPI FveCanStandardUsersChangePassphraseByProxy(HANDLE vol, BOOL *can_change)
{
    TRACE("(%p, %p)\n", vol, can_change);
    if (!can_change)
        return E_INVALIDARG;
    *can_change = FALSE;
    return S_OK;
}

HRESULT WINAPI FveCanStandardUsersChangePin(BOOL *can_change)
{
    TRACE("(%p)\n", can_change);
    if (!can_change)
        return E_INVALIDARG;
    *can_change = FALSE;
    return S_OK;
}

HRESULT WINAPI FveCheckADRecoveryInfoBackupPolicyEx(HANDLE vol, DWORD flags, BOOL *required)
{
    FIXME("(%p, %#lx, %p) stub\n", vol, flags, required);
    if (!required)
        return E_INVALIDARG;
    *required = FALSE;
    return S_OK;
}

HRESULT WINAPI FveCheckADRecoveryInfoBackupPolicy(HANDLE vol, BOOL *required)
{
    return FveCheckADRecoveryInfoBackupPolicyEx(vol, 0, required);
}

HRESULT WINAPI FveCheckPassphrasePolicy(const WCHAR *passphrase, DWORD *result)
{
    FIXME("(%p, %p) stub\n", passphrase, result);
    if (!passphrase)
        return E_INVALIDARG;
    if (result)
        *result = 0;
    return S_OK;
}

HRESULT WINAPI FveCheckTpmCapability(DWORD *capability)
{
    FIXME("(%p) stub\n", capability);
    if (!capability)
        return E_INVALIDARG;
    *capability = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveClearRecoveryPasswordBackupInformation(HANDLE vol, const GUID *auth_guid, DWORD type, DWORD flags)
{
    FIXME("(%p, %s, %lu, %#lx) stub\n", vol, debugstr_guid(auth_guid), type, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveClearUserFlags(HANDLE vol, DWORD flags)
{
    struct fve_volume *v = vol;

    TRACE("(%p, %#lx)\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    v->flags &= ~flags;
    return S_OK;
}

HRESULT WINAPI FveCloseVolume(HANDLE vol)
{
    struct fve_volume *v = vol;

    TRACE("(%p)\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    v->magic = 0;
    HeapFree(GetProcessHeap(), 0, v);
    return S_OK;
}

HRESULT WINAPI FveCloseHandle(HANDLE handle)
{
    TRACE("(%p)\n", handle);
    if (fve_valid_volume(handle))
        return FveCloseVolume(handle);
    return S_OK;
}

HRESULT WINAPI FveCommitChangesEx(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveCommitChanges(HANDLE vol)
{
    return FveCommitChangesEx(vol, 0);
}

HRESULT WINAPI FveControl(HANDLE vol, DWORD code, void *in_buf, DWORD in_size, void *out_buf)
{
    FIXME("(%p, %#lx, %p, %lu, %p) stub\n", vol, code, in_buf, in_size, out_buf);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionDecryptEx(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionDecrypt(HANDLE vol)
{
    return FveConversionDecryptEx(vol, 0);
}

HRESULT WINAPI FveConversionEncryptEx(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionEncrypt(HANDLE vol)
{
    return FveConversionEncryptEx(vol, 0);
}

HRESULT WINAPI FveConversionEncryptPendingRebootEx(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionEncryptPendingReboot(HANDLE vol)
{
    return FveConversionEncryptPendingRebootEx(vol, 0);
}

HRESULT WINAPI FveConversionPause(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionResume(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionStopEx(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveConversionStop(HANDLE vol)
{
    return FveConversionStopEx(vol, 0);
}

HRESULT WINAPI FveDecrementClearKeyCounter(HANDLE vol, DWORD count)
{
    FIXME("(%p, %lu) stub\n", vol, count);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveDeleteAuthMethod(HANDLE vol, const GUID *auth_guid)
{
    FIXME("(%p, %s) stub\n", vol, debugstr_guid(auth_guid));
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveDeleteDeviceEncryptionOptOutForVolumeW(const WCHAR *volume_name)
{
    FIXME("(%s) stub\n", debugstr_w(volume_name));
    if (!volume_name)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveDisableDeviceLockoutState(void *param)
{
    FIXME("(%p) stub\n", param);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveDiscardChanges(HANDLE vol)
{
    TRACE("(%p)\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveDraCertPresentInRegistry(BOOL *present)
{
    TRACE("(%p)\n", present);
    if (!present)
        return E_INVALIDARG;
    *present = FALSE;
    return S_OK;
}

HRESULT WINAPI FveEnableRawAccessEx(HANDLE vol, BOOL enable, DWORD flags)
{
    FIXME("(%p, %d, %#lx) stub\n", vol, enable, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveEnableRawAccess(HANDLE vol, BOOL enable)
{
    return FveEnableRawAccessEx(vol, enable, 0);
}

HRESULT WINAPI FveEnableRawAccessW(const WCHAR *volume_name, BOOL enable)
{
    FIXME("(%s, %d) stub\n", debugstr_w(volume_name), enable);
    if (!volume_name)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveEraseDrive(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveEscrowEncryptedRecoveryKeyForRetailUnlock(HANDLE vol, void *info)
{
    FIXME("(%p, %p) stub\n", vol, info);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveExternalDataCreateEntry(HANDLE vol, const GUID *guid, DWORD size, const void *data, void *info)
{
    FIXME("(%p, %s, %lu, %p, %p) stub\n", vol, debugstr_guid(guid), size, data, info);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveExternalDataDeleteEntries(HANDLE vol, const GUID *guid, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", vol, debugstr_guid(guid), flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveExternalDataGetEntryInfo(HANDLE vol, const GUID *guid, void *p3, void *p4, void *p5, void *p6, void *p7)
{
    FIXME("(%p, %s, %p, %p, %p, %p, %p) stub\n", vol, debugstr_guid(guid), p3, p4, p5, p6, p7);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveExternalDataGetEntryRawData(HANDLE vol, const GUID *guid, void *buf, DWORD size, DWORD *out_size)
{
    FIXME("(%p, %s, %p, %lu, %p) stub\n", vol, debugstr_guid(guid), buf, size, out_size);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    if (out_size)
        *out_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveFindFirstVolume(WCHAR *volume_name, HANDLE *find_handle)
{
    FIXME("(%p, %p) stub\n", volume_name, find_handle);
    if (find_handle)
        *find_handle = INVALID_HANDLE_VALUE;
    return HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
}

HRESULT WINAPI FveFindNextVolume(HANDLE find_handle, WCHAR *volume_name)
{
    FIXME("(%p, %p) stub\n", find_handle, volume_name);
    return HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
}

HRESULT WINAPI FveFlagsToProtectorType(DWORD flags, DWORD *protector_type)
{
    TRACE("(%#lx, %p)\n", flags, protector_type);
    if (!protector_type)
        return E_INVALIDARG;
    *protector_type = flags & 0xffff;
    return S_OK;
}

HRESULT WINAPI FveGenerateNbp(HANDLE vol, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", vol, p2, p3);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveGenerateNkpSessionKeys(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveGetAllowKeyExport(BOOL *allow)
{
    TRACE("(%p)\n", allow);
    if (!allow)
        return E_INVALIDARG;
    *allow = FALSE;
    return S_OK;
}

HRESULT WINAPI FveGetAuthMethodGuids(HANDLE vol, GUID *guids, DWORD max_count, DWORD *actual_count)
{
    TRACE("(%p, %p, %lu, %p)\n", vol, guids, max_count, actual_count);
    if (!fve_valid_volume(vol) || !actual_count)
        return E_INVALIDARG;
    *actual_count = 0;
    return S_OK;
}

HRESULT WINAPI FveGetAuthMethodInformation(HANDLE vol, const GUID *auth_guid, DWORD buf_size, void *info)
{
    FIXME("(%p, %s, %lu, %p) stub\n", vol, debugstr_guid(auth_guid), buf_size, info);
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetAuthMethodSid(HANDLE vol, const GUID *auth_guid, DWORD buf_size, void *sid)
{
    FIXME("(%p, %s, %lu, %p) stub\n", vol, debugstr_guid(auth_guid), buf_size, sid);
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetAuthMethodSidInformation(HANDLE vol, const GUID *auth_guid, void *sid, DWORD buf_size, void *info)
{
    FIXME("(%p, %s, %p, %lu, %p) stub\n", vol, debugstr_guid(auth_guid), sid, buf_size, info);
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetClearKeyCounter(HANDLE vol, DWORD *count)
{
    TRACE("(%p, %p)\n", vol, count);
    if (!fve_valid_volume(vol) || !count)
        return E_INVALIDARG;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI FveGetDataSetEx(HANDLE vol, DWORD flags, void *buf, DWORD buf_size, DWORD *out_size)
{
    FIXME("(%p, %#lx, %p, %lu, %p) stub\n", vol, flags, buf, buf_size, out_size);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    if (out_size)
        *out_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetDataSet(HANDLE vol, void *buf, DWORD buf_size, DWORD *out_size)
{
    return FveGetDataSetEx(vol, 0, buf, buf_size, out_size);
}

HRESULT WINAPI FveGetDescriptionW(HANDLE vol, WCHAR *description, DWORD length, DWORD *required)
{
    FIXME("(%p, %p, %lu, %p) stub\n", vol, description, length, required);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    if (description && length)
        description[0] = 0;
    if (required)
        *required = 1;
    return S_OK;
}

HRESULT WINAPI FveGetDeviceLockoutData(void *p1, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", p1, p2, p3);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveGetExternalKeyBlob(HANDLE vol, void *blob)
{
    FIXME("(%p, %p) stub\n", vol, blob);
    if (!fve_valid_volume(vol) || !blob)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetFipsAllowDisabled(BOOL *allow)
{
    TRACE("(%p)\n", allow);
    if (!allow)
        return E_INVALIDARG;
    *allow = FALSE;
    return S_OK;
}

HRESULT WINAPI FveGetFveMethod(HANDLE vol, DWORD *method)
{
    TRACE("(%p, %p)\n", vol, method);
    if (!fve_valid_volume(vol) || !method)
        return E_INVALIDARG;
    *method = 0;
    return S_OK;
}

HRESULT WINAPI FveGetFveMethodEDrv(HANDLE vol, DWORD *method, DWORD *flags)
{
    TRACE("(%p, %p, %p)\n", vol, method, flags);
    if (!fve_valid_volume(vol) || !method)
        return E_INVALIDARG;
    *method = 0;
    if (flags)
        *flags = 0;
    return S_OK;
}

HRESULT WINAPI FveGetFveMethodEx(HANDLE vol, DWORD *method, DWORD *flags, DWORD *extra)
{
    TRACE("(%p, %p, %p, %p)\n", vol, method, flags, extra);
    if (!fve_valid_volume(vol) || !method)
        return E_INVALIDARG;
    *method = 0;
    if (flags)
        *flags = 0;
    if (extra)
        *extra = 0;
    return S_OK;
}

HRESULT WINAPI FveGetIdentificationFieldW(HANDLE vol, WCHAR *field, DWORD length, DWORD *required)
{
    FIXME("(%p, %p, %lu, %p) stub\n", vol, field, length, required);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    if (field && length)
        field[0] = 0;
    if (required)
        *required = 1;
    return S_OK;
}

HRESULT WINAPI FveGetIdentity(HANDLE vol, GUID *identity)
{
    FIXME("(%p, %p) stub\n", vol, identity);
    if (!fve_valid_volume(vol) || !identity)
        return E_INVALIDARG;
    memset(identity, 0, sizeof(*identity));
    return S_OK;
}

HRESULT WINAPI FveGetKeyPackage(HANDLE vol, const GUID *auth_guid, void *buf, DWORD buf_size, DWORD *out_size)
{
    FIXME("(%p, %s, %p, %lu, %p) stub\n", vol, debugstr_guid(auth_guid), buf, buf_size, out_size);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    if (out_size)
        *out_size = 0;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetRecoveryPasswordBackupAccountInformation(HANDLE vol, const GUID *auth_guid,
        WCHAR *account, DWORD length, DWORD *required, void *extra)
{
    FIXME("(%p, %s, %p, %lu, %p, %p) stub\n", vol, debugstr_guid(auth_guid), account, length, required, extra);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetRecoveryPasswordBackupInformation(HANDLE vol, const GUID *auth_guid, void *info)
{
    FIXME("(%p, %s, %p) stub\n", vol, debugstr_guid(auth_guid), info);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveGetSecureBootBindingState(DWORD *state)
{
    TRACE("(%p)\n", state);
    if (!state)
        return E_INVALIDARG;
    *state = 0;
    return S_OK;
}

HRESULT WINAPI FveGetStatus(HANDLE vol, void *status_ptr)
{
    FVE_STATUS_V1 *status = status_ptr;

    TRACE("(%p, %p)\n", vol, status_ptr);
    if (!fve_valid_volume(vol) || !status)
        return E_INVALIDARG;
    if (status->StructureSize < sizeof(DWORD) * 2)
        return E_INVALIDARG;
    if (status->StructureSize >= sizeof(*status))
    {
        DWORD sz = status->StructureSize;
        DWORD ver = status->StructureVersion;
        memset(status, 0, sz);
        status->StructureSize = sz;
        status->StructureVersion = ver;
        status->LastConvertStatus = S_OK;
    }
    return S_OK;
}

HRESULT WINAPI FveGetStatusW(const WCHAR *volume_name, void *status_ptr)
{
    FVE_STATUS_V1 *status = status_ptr;

    TRACE("(%s, %p)\n", debugstr_w(volume_name), status_ptr);
    if (!volume_name || !status)
        return E_INVALIDARG;
    if (status->StructureSize < sizeof(DWORD) * 2)
        return E_INVALIDARG;
    if (status->StructureSize >= sizeof(*status))
    {
        DWORD sz = status->StructureSize;
        DWORD ver = status->StructureVersion;
        memset(status, 0, sz);
        status->StructureSize = sz;
        status->StructureVersion = ver;
        status->LastConvertStatus = S_OK;
    }
    return S_OK;
}

HRESULT WINAPI FveGetUserFlags(HANDLE vol, DWORD *flags)
{
    struct fve_volume *v = vol;

    TRACE("(%p, %p)\n", vol, flags);
    if (!fve_valid_volume(vol) || !flags)
        return E_INVALIDARG;
    *flags = v->flags;
    return S_OK;
}

HRESULT WINAPI FveGetVolumeNameW(HANDLE vol, WCHAR *volume_name, DWORD length)
{
    struct fve_volume *v = vol;

    TRACE("(%p, %p, %lu)\n", vol, volume_name, length);
    if (!fve_valid_volume(vol) || !volume_name || !length)
        return E_INVALIDARG;
    lstrcpynW(volume_name, v->name, length);
    return S_OK;
}

HRESULT WINAPI FveInitVolumeEx(HANDLE vol, DWORD flags, const void *params)
{
    FIXME("(%p, %#lx, %p) stub\n", vol, flags, params);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveInitVolume(HANDLE vol, DWORD flags)
{
    return FveInitVolumeEx(vol, flags, NULL);
}

HRESULT WINAPI FveInitializeDeviceEncryption(void)
{
    FIXME("() stub\n");
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveInitializeDeviceEncryption2(DWORD flags, void *param)
{
    FIXME("(%#lx, %p) stub\n", flags, param);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveIsAnyDataVolumeBoundToOSVolume(HANDLE os_vol, BOOL *is_bound)
{
    TRACE("(%p, %p)\n", os_vol, is_bound);
    if (!is_bound)
        return E_INVALIDARG;
    *is_bound = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsBoundDataVolume(HANDLE vol, BOOL *is_bound, GUID *os_guid)
{
    TRACE("(%p, %p, %p)\n", vol, is_bound, os_guid);
    if (!is_bound)
        return E_INVALIDARG;
    *is_bound = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsBoundDataVolumeToOSVolume(HANDLE vol, HANDLE os_vol, BOOL *is_bound)
{
    TRACE("(%p, %p, %p)\n", vol, os_vol, is_bound);
    if (!is_bound)
        return E_INVALIDARG;
    *is_bound = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsDeviceLockable(BOOL *lockable)
{
    TRACE("(%p)\n", lockable);
    if (!lockable)
        return E_INVALIDARG;
    *lockable = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsDeviceLockedOut(BOOL *locked_out, void *extra)
{
    TRACE("(%p, %p)\n", locked_out, extra);
    if (!locked_out)
        return E_INVALIDARG;
    *locked_out = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsHardwareReadyForConversion(void)
{
    FIXME("() stub\n");
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveIsHybridVolume(HANDLE vol, BOOL *is_hybrid)
{
    TRACE("(%p, %p)\n", vol, is_hybrid);
    if (!is_hybrid)
        return E_INVALIDARG;
    *is_hybrid = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsHybridVolumeW(const WCHAR *volume_name, BOOL *is_hybrid)
{
    TRACE("(%s, %p)\n", debugstr_w(volume_name), is_hybrid);
    if (!is_hybrid)
        return E_INVALIDARG;
    *is_hybrid = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsPassphraseCompatibleW(const WCHAR *passphrase, BOOL *compatible)
{
    TRACE("(%p, %p)\n", passphrase, compatible);
    if (!passphrase || !compatible)
        return E_INVALIDARG;
    *compatible = TRUE;
    return S_OK;
}

HRESULT WINAPI FveIsRecoveryPasswordGroupValidW(const WCHAR *group, BOOL *valid)
{
    TRACE("(%p, %p)\n", group, valid);
    if (!group || !valid)
        return E_INVALIDARG;
    *valid = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsRecoveryPasswordValidW(const WCHAR *password, BOOL *valid)
{
    TRACE("(%p, %p)\n", password, valid);
    if (!password || !valid)
        return E_INVALIDARG;
    *valid = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsSchemaExtInstalled(BOOL *installed)
{
    TRACE("(%p)\n", installed);
    if (!installed)
        return E_INVALIDARG;
    *installed = FALSE;
    return S_OK;
}

HRESULT WINAPI FveIsVolumeEncryptable(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveKeyManagement(HANDLE vol, DWORD action, void *params)
{
    FIXME("(%p, %#lx, %p) stub\n", vol, action, params);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveLockDevice(void *param)
{
    FIXME("(%p) stub\n", param);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveLockVolume(HANDLE vol, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveLogRecoveryReason(HANDLE vol, const GUID *auth_guid, DWORD reason, const WCHAR *detail)
{
    FIXME("(%p, %s, %lu, %s) stub\n", vol, debugstr_guid(auth_guid), reason, debugstr_w(detail));
    return S_OK;
}

HRESULT WINAPI FveNeedsDiscoveryVolumeUpdate(HANDLE vol, BOOL *needs_update)
{
    TRACE("(%p, %p)\n", vol, needs_update);
    if (!needs_update)
        return E_INVALIDARG;
    *needs_update = FALSE;
    return S_OK;
}

HRESULT WINAPI FveNotifyVolumeAfterFormat(const WCHAR *volume_name)
{
    FIXME("(%s) stub\n", debugstr_w(volume_name));
    return S_OK;
}

HRESULT WINAPI FveOpenVolumeByHandle(HANDLE file_handle, BOOL need_write, DWORD flags,
        void *p4, void *p5, HANDLE *vol_handle)
{
    struct fve_volume *v;

    FIXME("(%p, %d, %#lx, %p, %p, %p) stub\n", file_handle, need_write, flags, p4, p5, vol_handle);
    if (!vol_handle)
        return E_INVALIDARG;
    v = fve_alloc_volume(NULL, flags);
    if (!v)
        return E_OUTOFMEMORY;
    *vol_handle = v;
    return S_OK;
}

HRESULT WINAPI FveOpenVolumeExW(const WCHAR *volume_name, BOOL need_write, DWORD flags,
        void *p4, void *p5, HANDLE *vol_handle)
{
    struct fve_volume *v;

    TRACE("(%s, %d, %#lx, %p, %p, %p)\n", debugstr_w(volume_name), need_write, flags, p4, p5, vol_handle);
    if (!volume_name || !vol_handle)
        return E_INVALIDARG;
    v = fve_alloc_volume(volume_name, flags);
    if (!v)
        return E_OUTOFMEMORY;
    *vol_handle = v;
    return S_OK;
}

HRESULT WINAPI FveOpenVolumeW(const WCHAR *volume_name, BOOL need_write, HANDLE *vol_handle)
{
    return FveOpenVolumeExW(volume_name, need_write, 0, NULL, NULL, vol_handle);
}

HRESULT WINAPI FvePcrMonPredictionsUpdated(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return S_OK;
}

HRESULT WINAPI FvePpfPredictionsUpdated(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return S_OK;
}

HRESULT WINAPI FveProtectorTypeToFlags(DWORD protector_type, DWORD *flags)
{
    TRACE("(%#lx, %p)\n", protector_type, flags);
    if (!flags)
        return E_INVALIDARG;
    *flags = protector_type;
    return S_OK;
}

HRESULT WINAPI FveQuery(HANDLE vol, DWORD code, void *in_buf, DWORD in_size, void *out_buf)
{
    FIXME("(%p, %#lx, %p, %lu, %p) stub\n", vol, code, in_buf, in_size, out_buf);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveQueryDeviceEncryptionSupport(DWORD *support)
{
    TRACE("(%p)\n", support);
    if (!support)
        return E_INVALIDARG;
    *support = 0;
    return S_OK;
}

HRESULT WINAPI FveRecalculateOffsetsAndMoveMetadata(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveRegenerateNbpSessionKey(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveResetTpmDictionaryAttackParameters(void)
{
    FIXME("() stub\n");
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveRevertVolume(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSaveRecoveryPasswordBackupFlag(HANDLE vol, const GUID *auth_guid, DWORD flags)
{
    FIXME("(%p, %s, %#lx) stub\n", vol, debugstr_guid(auth_guid), flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveSelectBestRecoveryPasswordByBackupInformation(HANDLE vol, GUID *auth_guid)
{
    FIXME("(%p, %p) stub\n", vol, auth_guid);
    if (!fve_valid_volume(vol) || !auth_guid)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI FveServiceDiscoveryVolume(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveSetAllowKeyExport(BOOL allow)
{
    FIXME("(%d) stub\n", allow);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetDescriptionW(HANDLE vol, const WCHAR *description)
{
    FIXME("(%p, %s) stub\n", vol, debugstr_w(description));
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetFipsAllowDisabled(BOOL allow)
{
    FIXME("(%d) stub\n", allow);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetFveMethodEx(HANDLE vol, DWORD method, DWORD flags, const void *extra)
{
    FIXME("(%p, %#lx, %#lx, %p) stub\n", vol, method, flags, extra);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetFveMethod(HANDLE vol, DWORD method)
{
    return FveSetFveMethodEx(vol, method, 0, NULL);
}

HRESULT WINAPI FveSetIdentificationFieldW(HANDLE vol, const WCHAR *field)
{
    FIXME("(%p, %s) stub\n", vol, debugstr_w(field));
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetRecoveryPasswordBackupAccountInformation(HANDLE vol, const GUID *auth_guid,
        const WCHAR *account, DWORD type, DWORD flags)
{
    FIXME("(%p, %s, %s, %lu, %#lx) stub\n", vol, debugstr_guid(auth_guid), debugstr_w(account), type, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetRecoveryPasswordBackupInformation(HANDLE vol, const GUID *auth_guid,
        DWORD type, DWORD flags, const void *p5, const void *p6)
{
    FIXME("(%p, %s, %lu, %#lx, %p, %p) stub\n", vol, debugstr_guid(auth_guid), type, flags, p5, p6);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveSetUserFlags(HANDLE vol, DWORD flags)
{
    struct fve_volume *v = vol;

    TRACE("(%p, %#lx)\n", vol, flags);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    v->flags |= flags;
    return S_OK;
}

HRESULT WINAPI FveSetupTpmCallback(void *callback, void *context)
{
    FIXME("(%p, %p) stub\n", callback, context);
    return S_OK;
}

HRESULT WINAPI FveSysClearUserFlags(HANDLE vol, DWORD flags)
{
    return FveClearUserFlags(vol, flags);
}

HRESULT WINAPI FveSysCloseVolume(HANDLE vol)
{
    return FveCloseVolume(vol);
}

HRESULT WINAPI FveSysGetUserFlags(HANDLE vol, DWORD *flags)
{
    return FveGetUserFlags(vol, flags);
}

HRESULT WINAPI FveSysOpenVolumeW(const WCHAR *volume_name, HANDLE *vol_handle)
{
    return FveOpenVolumeW(volume_name, FALSE, vol_handle);
}

HRESULT WINAPI FveSysSetUserFlags(HANDLE vol, DWORD flags)
{
    return FveSetUserFlags(vol, flags);
}

HRESULT WINAPI FveUnbindAllDataVolumeFromOSVolume(HANDLE os_vol)
{
    FIXME("(%p) stub\n", os_vol);
    if (!fve_valid_volume(os_vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveUnbindDataVolume(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FveUnlockVolumeWithAccessMode(HANDLE vol, const void *auth_info, DWORD access_mode)
{
    FIXME("(%p, %p, %#lx) stub\n", vol, auth_info, access_mode);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveUnlockVolume(HANDLE vol, const void *auth_info)
{
    return FveUnlockVolumeWithAccessMode(vol, auth_info, 0);
}

HRESULT WINAPI FveUnlockVolumeAuthMethodSid(HANDLE vol, const void *sid)
{
    FIXME("(%p, %p) stub\n", vol, sid);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveUpdateBandIdBcd(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveUpdateDeviceLockoutStateEx(void *p1, DWORD flags, void *p3, DWORD extra)
{
    FIXME("(%p, %#lx, %p, %#lx) stub\n", p1, flags, p3, extra);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveUpdateDeviceLockoutState(void *p1, DWORD flags, void *p3)
{
    return FveUpdateDeviceLockoutStateEx(p1, flags, p3, 0);
}

HRESULT WINAPI FveUpdatePinW(HANDLE vol, const GUID *auth_guid, const WCHAR *new_pin)
{
    FIXME("(%p, %s, %p) stub\n", vol, debugstr_guid(auth_guid), new_pin);
    if (!fve_valid_volume(vol) || !new_pin)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveUpgradeVolume(HANDLE vol)
{
    FIXME("(%p) stub\n", vol);
    if (!fve_valid_volume(vol))
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveValidateDeviceLockoutState(void *param)
{
    FIXME("(%p) stub\n", param);
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveValidateExistingPassphraseW(HANDLE vol, const GUID *auth_guid, const WCHAR *passphrase, BOOL *valid)
{
    FIXME("(%p, %s, %p, %p) stub\n", vol, debugstr_guid(auth_guid), passphrase, valid);
    if (!fve_valid_volume(vol) || !passphrase)
        return E_INVALIDARG;
    if (valid)
        *valid = FALSE;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

HRESULT WINAPI FveValidateExistingPinW(HANDLE vol, const GUID *auth_guid, const WCHAR *pin, BOOL *valid)
{
    FIXME("(%p, %s, %p, %p) stub\n", vol, debugstr_guid(auth_guid), pin, valid);
    if (!fve_valid_volume(vol) || !pin)
        return E_INVALIDARG;
    if (valid)
        *valid = FALSE;
    return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
}

BOOL WINAPI InternalFveIsVolumeEncrypted(const WCHAR *volume_name)
{
    TRACE("(%s) -> FALSE\n", debugstr_w(volume_name));
    return FALSE;
}

HRESULT WINAPI NgscbCheckDmaSecurityEx(DWORD flags, BOOL *dma_secure, DWORD *reason, void *extra)
{
    FIXME("(%#lx, %p, %p, %p) stub\n", flags, dma_secure, reason, extra);
    if (dma_secure)
        *dma_secure = FALSE;
    if (reason)
        *reason = 0;
    return S_OK;
}

HRESULT WINAPI NgscbCheckDmaSecurity(BOOL *dma_secure, DWORD *reason, void *extra)
{
    return NgscbCheckDmaSecurityEx(0, dma_secure, reason, extra);
}

HRESULT WINAPI NgscbCheckHSTIPrerequisitesVerified(BOOL *verified, DWORD *reason)
{
    TRACE("(%p, %p)\n", verified, reason);
    if (verified)
        *verified = FALSE;
    if (reason)
        *reason = 0;
    return S_OK;
}

HRESULT WINAPI NgscbCheckIsAOACDevice(BOOL *is_aoac)
{
    TRACE("(%p)\n", is_aoac);
    if (!is_aoac)
        return E_INVALIDARG;
    *is_aoac = FALSE;
    return S_OK;
}

HRESULT WINAPI NgscbCheckIsHSTIVerified(DWORD flags, BOOL *verified, DWORD *reason)
{
    TRACE("(%#lx, %p, %p)\n", flags, verified, reason);
    if (verified)
        *verified = FALSE;
    if (reason)
        *reason = 0;
    return S_OK;
}

HRESULT WINAPI NgscbCheckPreventDeviceEncryption(BOOL *prevent)
{
    TRACE("(%p)\n", prevent);
    if (!prevent)
        return E_INVALIDARG;
    *prevent = TRUE;
    return S_OK;
}

HRESULT WINAPI NgscbCheckPreventDeviceEncryptionForAad(BOOL *prevent)
{
    TRACE("(%p)\n", prevent);
    if (!prevent)
        return E_INVALIDARG;
    *prevent = TRUE;
    return S_OK;
}

HRESULT WINAPI NgscbGetWinReConfiguration(BOOL *enabled, WCHAR *path, DWORD *path_len)
{
    FIXME("(%p, %p, %p) stub\n", enabled, path, path_len);
    if (enabled)
        *enabled = FALSE;
    if (path_len)
        *path_len = 0;
    return S_OK;
}

HRESULT WINAPI NgscbIsHostOsOnRoamableDrive(BOOL *is_roamable)
{
    TRACE("(%p)\n", is_roamable);
    if (!is_roamable)
        return E_INVALIDARG;
    *is_roamable = FALSE;
    return S_OK;
}
