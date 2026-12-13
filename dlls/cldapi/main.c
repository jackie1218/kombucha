/*
 * Copyright 2026 Louis Lenders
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
#include "cfapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(cldapi);

#define CF_PLACEHOLDER_STATE_NO_STATES              0x00000000
#define CF_PLACEHOLDER_STATE_PLACEHOLDER            0x00000001
#define CF_PLACEHOLDER_STATE_SYNC_ROOT              0x00000002
#define CF_PLACEHOLDER_STATE_ESSENTIAL_PROP_PRESENT 0x00000004
#define CF_PLACEHOLDER_STATE_IN_SYNC                0x00000008
#define CF_PLACEHOLDER_STATE_PARTIAL                0x00000010
#define CF_PLACEHOLDER_STATE_PARTIALLY_ON_DISK      0x00000020
#define CF_PLACEHOLDER_STATE_INVALID                0xffffffff

#ifndef IO_REPARSE_TAG_CLOUD_MASK
#define IO_REPARSE_TAG_CLOUD_MASK 0x0000f000
#endif
#ifndef IO_REPARSE_TAG_CLOUD
#define IO_REPARSE_TAG_CLOUD      0x9000001a
#endif

HRESULT WINAPI CfGetPlaceholderInfo(HANDLE h, CF_PLACEHOLDER_INFO_CLASS info, void *buf, DWORD len, DWORD *retlen)
{
    FIXME("(%p, %d, %p, %lu, %p): stub\n", h, info, buf, len, retlen);
    if (retlen) *retlen = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI CfGetPlatformInfo(CF_PLATFORM_INFO *info)
{
    TRACE("(%p)\n", info);
    if (!info) return E_INVALIDARG;
    info->BuildNumber = 26100;
    info->RevisionNumber = 0;
    info->IntegrationNumber = 0;
    return S_OK;
}

HRESULT WINAPI CfAbortOperation(LONGLONG connection_key, DWORD flags)
{
    FIXME("(%I64d, %#lx): stub\n", connection_key, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI CfCloseAppPolicy(HANDLE policy, void *reserved)
{
    FIXME("(%p, %p): stub\n", policy, reserved);
    return S_OK;
}

void WINAPI CfCloseHandle(HANDLE file_handle)
{
    TRACE("(%p)\n", file_handle);
    if (file_handle && file_handle != INVALID_HANDLE_VALUE)
        CloseHandle(file_handle);
}

HRESULT WINAPI CfConnectSyncRoot(LPCWSTR sync_root_path, const void *callback_table,
                                 const void *callback_context, DWORD connect_flags,
                                 LONGLONG *connection_key)
{
    FIXME("(%s, %p, %p, %#lx, %p): stub\n",
          debugstr_w(sync_root_path), callback_table, callback_context, connect_flags, connection_key);
    if (!sync_root_path || !callback_table || !connection_key) return E_INVALIDARG;
    *connection_key = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI CfConvertToPlaceholder(HANDLE file_handle, const void *file_identity,
                                      DWORD file_identity_len, DWORD convert_flags,
                                      LONGLONG *convert_usn, OVERLAPPED *overlapped)
{
    FIXME("(%p, %p, %lu, %#lx, %p, %p): stub\n",
          file_handle, file_identity, file_identity_len, convert_flags, convert_usn, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfCreatePlaceholders(LPCWSTR base_dir_path, void *placeholder_array,
                                    DWORD placeholder_count, DWORD create_flags,
                                    DWORD *entries_processed)
{
    FIXME("(%s, %p, %lu, %#lx, %p): stub\n",
          debugstr_w(base_dir_path), placeholder_array, placeholder_count, create_flags, entries_processed);
    if (entries_processed) *entries_processed = 0;
    if (!base_dir_path || !placeholder_array) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfDehydratePlaceholder(HANDLE file_handle, LONGLONG starting_offset,
                                      LONGLONG length, DWORD dehydrate_flags,
                                      OVERLAPPED *overlapped)
{
    FIXME("(%p, %I64d, %I64d, %#lx, %p): stub\n",
          file_handle, starting_offset, length, dehydrate_flags, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfDehydratePlaceholderEx(HANDLE file_handle, LONGLONG starting_offset,
                                        LONGLONG length, DWORD dehydrate_flags,
                                        DWORD extra_flags, OVERLAPPED *overlapped)
{
    FIXME("(%p, %I64d, %I64d, %#lx, %#lx, %p): stub\n",
          file_handle, starting_offset, length, dehydrate_flags, extra_flags, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfDisconnectSyncRoot(LONGLONG connection_key)
{
    FIXME("(%I64d): stub\n", connection_key);
    if (!connection_key) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfEnumAppPolicy(HANDLE policy, void *arg2, DWORD arg3, DWORD arg4,
                               void *buf, DWORD buf_len, DWORD *ret_len, void *arg8)
{
    FIXME("(%p, %p, %lu, %lu, %p, %lu, %p, %p): stub\n",
          policy, arg2, arg3, arg4, buf, buf_len, ret_len, arg8);
    if (ret_len) *ret_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI CfExecute(const void *op_info, void *op_params)
{
    FIXME("(%p, %p): stub\n", op_info, op_params);
    if (!op_info || !op_params) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfGetCorrelationVector(HANDLE file_handle, void *correlation_vector)
{
    FIXME("(%p, %p): stub\n", file_handle, correlation_vector);
    if (!file_handle || !correlation_vector) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfGetLastSyncStatus(void *arg1, void *buf, DWORD buf_len, DWORD *ret_len)
{
    FIXME("(%p, %p, %lu, %p): stub\n", arg1, buf, buf_len, ret_len);
    if (ret_len) *ret_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI CfGetPlaceholderRangeInfo(HANDLE file_handle, DWORD info_class,
                                         LONGLONG starting_offset, LONGLONG length,
                                         void *info_buffer, DWORD info_buffer_len,
                                         DWORD *returned_len)
{
    FIXME("(%p, %lu, %I64d, %I64d, %p, %lu, %p): stub\n",
          file_handle, info_class, starting_offset, length, info_buffer, info_buffer_len, returned_len);
    if (returned_len) *returned_len = 0;
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfGetPlaceholderRangeInfoForHydration(LONGLONG connection_key, LONGLONG transfer_key,
                                                     LONGLONG file_id, DWORD info_class,
                                                     LONGLONG starting_offset, LONGLONG length,
                                                     void *info_buffer, DWORD info_buffer_len,
                                                     DWORD *returned_len)
{
    FIXME("(%I64d, %I64d, %I64d, %lu, %I64d, %I64d, %p, %lu, %p): stub\n",
          connection_key, transfer_key, file_id, info_class, starting_offset, length,
          info_buffer, info_buffer_len, returned_len);
    if (returned_len) *returned_len = 0;
    return E_NOTIMPL;
}

DWORD WINAPI CfGetPlaceholderStateFromAttributeTag(DWORD file_attributes, DWORD reparse_tag)
{
    DWORD state = CF_PLACEHOLDER_STATE_NO_STATES;

    TRACE("(%#lx, %#lx)\n", file_attributes, reparse_tag);
    if (file_attributes == INVALID_FILE_ATTRIBUTES)
        return CF_PLACEHOLDER_STATE_INVALID;
    if ((file_attributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        ((reparse_tag & ~IO_REPARSE_TAG_CLOUD_MASK) == IO_REPARSE_TAG_CLOUD))
    {
        state |= CF_PLACEHOLDER_STATE_PLACEHOLDER;
        if (file_attributes & FILE_ATTRIBUTE_OFFLINE)
            state |= CF_PLACEHOLDER_STATE_PARTIAL;
    }
    return state;
}

DWORD WINAPI CfGetPlaceholderStateFromFileInfo(const void *info_buffer, DWORD info_class)
{
    TRACE("(%p, %lu)\n", info_buffer, info_class);
    if (!info_buffer) return CF_PLACEHOLDER_STATE_INVALID;
    return CF_PLACEHOLDER_STATE_NO_STATES;
}

DWORD WINAPI CfGetPlaceholderStateFromFindData(const WIN32_FIND_DATAW *find_data)
{
    TRACE("(%p)\n", find_data);
    if (!find_data) return CF_PLACEHOLDER_STATE_INVALID;
    return CfGetPlaceholderStateFromAttributeTag(find_data->dwFileAttributes, find_data->dwReserved0);
}

HRESULT WINAPI CfGetSyncRootInfoByHandle(HANDLE file_handle, DWORD info_class, void *info_buffer,
                                         DWORD info_buffer_len, DWORD *returned_len)
{
    FIXME("(%p, %lu, %p, %lu, %p): stub\n", file_handle, info_class, info_buffer, info_buffer_len, returned_len);
    if (returned_len) *returned_len = 0;
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_CLOUD_FILE_NOT_UNDER_SYNC_ROOT);
}

HRESULT WINAPI CfGetSyncRootInfoByPath(LPCWSTR file_path, DWORD info_class, void *info_buffer,
                                       DWORD info_buffer_len, DWORD *returned_len)
{
    FIXME("(%s, %lu, %p, %lu, %p): stub\n",
          debugstr_w(file_path), info_class, info_buffer, info_buffer_len, returned_len);
    if (returned_len) *returned_len = 0;
    if (!file_path) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_CLOUD_FILE_NOT_UNDER_SYNC_ROOT);
}

HRESULT WINAPI CfGetTransferKey(HANDLE file_handle, LONGLONG *transfer_key)
{
    FIXME("(%p, %p): stub\n", file_handle, transfer_key);
    if (!file_handle || !transfer_key) return E_INVALIDARG;
    *transfer_key = 0;
    return E_NOTIMPL;
}

HANDLE WINAPI CfGetWin32HandleFromProtectedHandle(HANDLE protected_handle)
{
    TRACE("(%p)\n", protected_handle);
    if (!protected_handle) return INVALID_HANDLE_VALUE;
    return protected_handle;
}

HRESULT WINAPI CfHydratePlaceholder(HANDLE file_handle, LONGLONG starting_offset,
                                    LONGLONG length, DWORD hydrate_flags,
                                    OVERLAPPED *overlapped)
{
    FIXME("(%p, %I64d, %I64d, %#lx, %p): stub\n",
          file_handle, starting_offset, length, hydrate_flags, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfHydratePlaceholderWithAttributionPrivate(HANDLE file_handle, LONGLONG starting_offset,
                                                          LONGLONG length, DWORD hydrate_flags,
                                                          void *arg5, void *arg6, OVERLAPPED *overlapped)
{
    FIXME("(%p, %I64d, %I64d, %#lx, %p, %p, %p): stub\n",
          file_handle, starting_offset, length, hydrate_flags, arg5, arg6, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfLockProperties(HANDLE file_handle, void *prop_array, DWORD prop_count,
                                DWORD lock_flags, OVERLAPPED *overlapped)
{
    FIXME("(%p, %p, %lu, %#lx, %p): stub\n", file_handle, prop_array, prop_count, lock_flags, overlapped);
    return E_NOTIMPL;
}

HRESULT WINAPI CfOpenAppPolicy(DWORD flags, HANDLE *policy)
{
    FIXME("(%#lx, %p): stub\n", flags, policy);
    if (!policy) return E_INVALIDARG;
    *policy = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CfOpenFileWithOplock(LPCWSTR file_path, DWORD flags, HANDLE *protected_handle)
{
    HANDLE h;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(file_path), flags, protected_handle);
    if (!file_path || !protected_handle) return E_INVALIDARG;
    *protected_handle = INVALID_HANDLE_VALUE;
    h = CreateFileW(file_path, (flags & 2) ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
    *protected_handle = h;
    return S_OK;
}

HANDLE WINAPI CfOpenProgressEvent(HANDLE file_handle)
{
    FIXME("(%p): stub\n", file_handle);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

HRESULT WINAPI CfQueryProgress(HANDLE file_handle, LONGLONG *progress_total, LONGLONG *progress_completed)
{
    FIXME("(%p, %p, %p): stub\n", file_handle, progress_total, progress_completed);
    if (progress_total) *progress_total = 0;
    if (progress_completed) *progress_completed = 0;
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfQuerySyncProviderStatus(LONGLONG connection_key, DWORD *provider_status)
{
    FIXME("(%I64d, %p): stub\n", connection_key, provider_status);
    if (!provider_status) return E_INVALIDARG;
    *provider_status = 0;
    return E_NOTIMPL;
}

BOOLEAN WINAPI CfReferenceProtectedHandle(HANDLE protected_handle)
{
    TRACE("(%p)\n", protected_handle);
    return protected_handle && protected_handle != INVALID_HANDLE_VALUE;
}

HRESULT WINAPI CfRegisterSyncRoot(LPCWSTR sync_root_path, const void *registration,
                                  const void *policies, DWORD register_flags)
{
    FIXME("(%s, %p, %p, %#lx): stub\n", debugstr_w(sync_root_path), registration, policies, register_flags);
    if (!sync_root_path || !registration || !policies) return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI CfReleaseProtectedHandle(HANDLE protected_handle)
{
    TRACE("(%p)\n", protected_handle);
}

void WINAPI CfReleaseTransferKey(HANDLE file_handle, LONGLONG *transfer_key)
{
    TRACE("(%p, %p)\n", file_handle, transfer_key);
    if (transfer_key) *transfer_key = 0;
}

HRESULT WINAPI CfReportProviderProgress(LONGLONG connection_key, LONGLONG transfer_key,
                                        LONGLONG progress_total, LONGLONG progress_completed)
{
    FIXME("(%I64d, %I64d, %I64d, %I64d): stub\n",
          connection_key, transfer_key, progress_total, progress_completed);
    return E_NOTIMPL;
}

HRESULT WINAPI CfReportProviderProgress2(LONGLONG connection_key, LONGLONG transfer_key,
                                         LONGLONG request_key, LONGLONG progress_total,
                                         LONGLONG progress_completed, DWORD target_session_id)
{
    FIXME("(%I64d, %I64d, %I64d, %I64d, %I64d, %lu): stub\n",
          connection_key, transfer_key, request_key, progress_total, progress_completed, target_session_id);
    return E_NOTIMPL;
}

HRESULT WINAPI CfReportSyncStatus(LPCWSTR sync_root_path, void *sync_status)
{
    FIXME("(%s, %p): stub\n", debugstr_w(sync_root_path), sync_status);
    if (!sync_root_path) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfRetrieveProperties(HANDLE file_handle, void *prop_array, DWORD prop_count)
{
    FIXME("(%p, %p, %lu): stub\n", file_handle, prop_array, prop_count);
    return E_NOTIMPL;
}

HRESULT WINAPI CfRevertPlaceholder(HANDLE file_handle, DWORD revert_flags, OVERLAPPED *overlapped)
{
    FIXME("(%p, %#lx, %p): stub\n", file_handle, revert_flags, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfSetAppPolicy(HANDLE policy, DWORD prop_id, DWORD value, DWORD flags)
{
    FIXME("(%p, %lu, %lu, %#lx): stub\n", policy, prop_id, value, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI CfSetCorrelationVector(HANDLE file_handle, const void *correlation_vector)
{
    FIXME("(%p, %p): stub\n", file_handle, correlation_vector);
    if (!file_handle || !correlation_vector) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfSetInSyncState(HANDLE file_handle, DWORD in_sync_state,
                                DWORD in_sync_flags, LONGLONG *in_sync_usn)
{
    FIXME("(%p, %lu, %#lx, %p): stub\n", file_handle, in_sync_state, in_sync_flags, in_sync_usn);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfSetPinState(HANDLE file_handle, DWORD pin_state,
                             DWORD pin_flags, OVERLAPPED *overlapped)
{
    FIXME("(%p, %lu, %#lx, %p): stub\n", file_handle, pin_state, pin_flags, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfStoreProperties(HANDLE file_handle, void *prop_array, DWORD prop_count)
{
    FIXME("(%p, %p, %lu): stub\n", file_handle, prop_array, prop_count);
    return E_NOTIMPL;
}

HRESULT WINAPI CfTestToggleSyncMsgThreadWaitEvent(DWORD flags)
{
    FIXME("(%#lx): stub\n", flags);
    return E_NOTIMPL;
}

HRESULT WINAPI CfUnlockProperties(HANDLE file_handle, void *prop_array, DWORD prop_count)
{
    FIXME("(%p, %p, %lu): stub\n", file_handle, prop_array, prop_count);
    return E_NOTIMPL;
}

HRESULT WINAPI CfUnregisterSyncRoot(LPCWSTR sync_root_path)
{
    FIXME("(%s): stub\n", debugstr_w(sync_root_path));
    if (!sync_root_path) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfUpdatePlaceholder(HANDLE file_handle, const void *fs_metadata,
                                   const void *file_identity, DWORD file_identity_len,
                                   const void *dehydrate_range_array, DWORD dehydrate_range_count,
                                   DWORD update_flags, LONGLONG *update_usn, OVERLAPPED *overlapped)
{
    FIXME("(%p, %p, %p, %lu, %p, %lu, %#lx, %p, %p): stub\n",
          file_handle, fs_metadata, file_identity, file_identity_len,
          dehydrate_range_array, dehydrate_range_count, update_flags, update_usn, overlapped);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CfUpdateSyncProviderStatus(LONGLONG connection_key, DWORD provider_status)
{
    FIXME("(%I64d, %lu): stub\n", connection_key, provider_status);
    if (!connection_key) return E_INVALIDARG;
    return E_NOTIMPL;
}
