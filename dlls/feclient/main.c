/*
 * File Encryption Client (feclient.dll)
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

WINE_DEFAULT_DEBUG_CHANNEL(feclient);

/*
 * EFS Client APIs
 */

DWORD WINAPI EfsClientEncryptFile(LPCWSTR filename)
{
    FIXME("(%s) stub\n", debugstr_w(filename));
    if (!filename)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientEncryptFileEx(LPCWSTR filename, LPCWSTR protector_desc)
{
    FIXME("(%s, %s) stub\n", debugstr_w(filename), debugstr_w(protector_desc));
    if (!filename)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientDecryptFile(LPCWSTR filename, DWORD reserved)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(filename), reserved);
    if (!filename)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI EfsClientFileEncryptionStatus(LPCWSTR filename, DWORD *status)
{
    DWORD attrs;

    TRACE("(%s, %p)\n", debugstr_w(filename), status);

    if (!filename || !status)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    attrs = GetFileAttributesW(filename);
    if (attrs == INVALID_FILE_ATTRIBUTES)
    {
        *status = GetLastError();
        return FALSE;
    }

    if (attrs & FILE_ATTRIBUTE_ENCRYPTED)
        *status = FILE_IS_ENCRYPTED;
    else if (attrs & FILE_ATTRIBUTE_SYSTEM)
        *status = FILE_SYSTEM_ATTR;
    else if (attrs & FILE_ATTRIBUTE_READONLY)
        *status = FILE_READ_ONLY;
    else
        *status = FILE_ENCRYPTABLE;

    return TRUE;
}

DWORD WINAPI EfsClientOpenFileRaw(LPCWSTR filename, ULONG flags, void **context)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(filename), flags, context);
    if (!filename || !context)
        return ERROR_INVALID_PARAMETER;
    *context = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientReadFileRaw(void *export_callback, void *callback_context, void *context)
{
    FIXME("(%p, %p, %p) stub\n", export_callback, callback_context, context);
    if (!export_callback || !context)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientWriteFileRaw(void *import_callback, void *callback_context, void *context)
{
    FIXME("(%p, %p, %p) stub\n", import_callback, callback_context, context);
    if (!import_callback || !context)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientWriteFileWithHeaderRaw(void *import_callback, void *callback_context,
        void *context, void *arg4, DWORD arg5, void *arg6, DWORD arg7, DWORD arg8)
{
    FIXME("(%p, %p, %p, %p, %#lx, %p, %#lx, %#lx) stub\n",
            import_callback, callback_context, context, arg4, arg5, arg6, arg7, arg8);
    if (!import_callback || !context)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI EfsClientCloseFileRaw(void *context)
{
    FIXME("(%p) stub\n", context);
}

DWORD WINAPI EfsClientCopyFileRaw(void *src, void *dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (!src || !dst)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientAddUsers(LPCWSTR filename, void *users)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), users);
    if (!filename || !users)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientRemoveUsers(LPCWSTR filename, void *hashes)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), hashes);
    if (!filename || !hashes)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientQueryUsers(LPCWSTR filename, void **users)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), users);
    if (!filename || !users)
        return ERROR_INVALID_PARAMETER;
    *users = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientQueryRecoveryAgents(LPCWSTR filename, void **agents)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), agents);
    if (!filename || !agents)
        return ERROR_INVALID_PARAMETER;
    *agents = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientQueryProtectors(LPCWSTR filename, void **protectors)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), protectors);
    if (!filename || !protectors)
        return ERROR_INVALID_PARAMETER;
    *protectors = NULL;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI EfsClientFreeHashList(void *list)
{
    TRACE("(%p)\n", list);
    if (!list)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return;
    }
    LocalFree(list);
}

void WINAPI EfsClientFreeKeyInfo(void *info)
{
    TRACE("(%p)\n", info);
    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return;
    }
    LocalFree(info);
}

void WINAPI EfsClientFreeProtectorList(void *list)
{
    TRACE("(%p)\n", list);
    if (!list)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return;
    }
    LocalFree(list);
}

DWORD WINAPI EfsClientDuplicateEncryptionInfo(LPCWSTR src, LPCWSTR dst, DWORD creation_disp,
        DWORD attrs, SECURITY_ATTRIBUTES *sa)
{
    FIXME("(%s, %s, %#lx, %#lx, %p) stub\n", debugstr_w(src), debugstr_w(dst), creation_disp, attrs, sa);
    if (!src || !dst)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientGetEncryptedFileVersion(LPCWSTR filename, DWORD *major, DWORD *minor)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(filename), major, minor);
    if (!filename || !major || !minor)
        return ERROR_INVALID_PARAMETER;
    *major = 0;
    *minor = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsClientGetKeyInfo(LPCWSTR filename, DWORD info_class, void **key_info)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(filename), info_class, key_info);
    if (!filename || !key_info)
        return ERROR_INVALID_PARAMETER;
    *key_info = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsReprotectFile(LPCWSTR filename, LPCWSTR protector_desc)
{
    FIXME("(%s, %s) stub\n", debugstr_w(filename), debugstr_w(protector_desc));
    if (!filename)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilGetCurrentKey(void *arg1, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

HRESULT WINAPI EfsValidateTokenForConsumer(HANDLE token, BOOL *valid)
{
    FIXME("(%p, %p) stub\n", token, valid);
    if (!valid)
        return E_INVALIDARG;
    *valid = FALSE;
    return S_OK;
}

HRESULT WINAPI EfsValidateUserForConsumer(LPCWSTR user_sid, BOOL *valid)
{
    FIXME("(%s, %p) stub\n", debugstr_w(user_sid), valid);
    if (!valid)
        return E_INVALIDARG;
    *valid = FALSE;
    return S_OK;
}

/*
 * FeClient initialization and info APIs
 */

struct fe_client_dispatch
{
    void *encrypt_file;
    void *decrypt_file;
    void *file_encryption_status;
    void *open_file_raw;
    void *read_file_raw;
    void *write_file_raw;
    void *close_file_raw;
    void *add_users;
    void *remove_users;
    void *query_users;
    void *query_recovery_agents;
    void *free_hash_list;
    void *duplicate_encryption_info;
    void *encrypt_file_ex;
    void *query_protectors;
    void *free_protector_list;
};

struct fe_client_info
{
    DWORD version;
    const struct fe_client_dispatch *dispatch;
};

static const struct fe_client_dispatch fe_dispatch =
{
    EfsClientEncryptFile,
    EfsClientDecryptFile,
    EfsClientFileEncryptionStatus,
    EfsClientOpenFileRaw,
    EfsClientReadFileRaw,
    EfsClientWriteFileRaw,
    EfsClientCloseFileRaw,
    EfsClientAddUsers,
    EfsClientRemoveUsers,
    EfsClientQueryUsers,
    EfsClientQueryRecoveryAgents,
    EfsClientFreeHashList,
    EfsClientDuplicateEncryptionInfo,
    EfsClientEncryptFileEx,
    EfsClientQueryProtectors,
    EfsClientFreeProtectorList,
};

static const struct fe_client_info fe_info =
{
    0x10000,
    &fe_dispatch,
};

BOOL WINAPI FeClientInitialize(DWORD version, const struct fe_client_info **info)
{
    TRACE("(%#lx, %p)\n", version, info);
    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *info = &fe_info;
    return TRUE;
}

DWORD WINAPI FeClClearCaches(void)
{
    TRACE("()\n");
    return ERROR_SUCCESS;
}

DWORD WINAPI FeClQueryInfo(DWORD info_class, DWORD buf_size, void *buf, DWORD *ret_size)
{
    FIXME("(%#lx, %lu, %p, %p) stub\n", info_class, buf_size, buf, ret_size);
    if (ret_size)
        *ret_size = 0;
    if (buf_size && !buf)
        return ERROR_INVALID_PARAMETER;
    if (buf_size && buf)
        memset(buf, 0, buf_size);
    return ERROR_NOT_SUPPORTED;
}

/*
 * DP / EDP / OEFS / LockSession APIs
 */

HRESULT WINAPI DpQueryUserProtectorDescriptor(LPCWSTR user_sid, DWORD flags,
        LPWSTR *descriptor, DWORD *status)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(user_sid), flags, descriptor, status);
    if (descriptor) *descriptor = NULL;
    if (status) *status = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DpQueryUserProtectorDescriptorInfo(LPCWSTR descriptor, DWORD info_class,
        void *info, DWORD *info_size)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(descriptor), info_class, info, info_size);
    if (info_size) *info_size = 0;
    return E_NOTIMPL;
}

void WINAPI EdpFree(void *ptr)
{
    TRACE("(%p)\n", ptr);
    LocalFree(ptr);
}

HRESULT WINAPI EdpAllowFileAccessForProcess(LPCWSTR filename, DWORD process_id, LPCWSTR identity)
{
    FIXME("(%s, %lu, %s) stub\n", debugstr_w(filename), process_id, debugstr_w(identity));
    if (!filename)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpContainerizeFile(LPCWSTR filename, LPCWSTR identity, DWORD flags,
        void *arg4, void *arg5)
{
    FIXME("(%s, %s, %#lx, %p, %p) stub\n", debugstr_w(filename), debugstr_w(identity), flags, arg4, arg5);
    if (!filename)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpDecontainerizeFile(LPCWSTR filename, DWORD flags, void *arg3)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(filename), flags, arg3);
    if (!filename)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpUnprotectFile(LPCWSTR filename, void *arg2)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), arg2);
    if (!filename)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpGetContainerIdentity(LPCWSTR filename, LPWSTR *identity)
{
    FIXME("(%s, %p) stub\n", debugstr_w(filename), identity);
    if (identity) *identity = NULL;
    if (!filename || !identity)
        return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI EdpCredentialCreate(LPCWSTR arg1, LPCWSTR arg2, LPCWSTR arg3, LPWSTR *arg4)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(arg1), debugstr_w(arg2), debugstr_w(arg3), arg4);
    if (arg4) *arg4 = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI EdpCredentialDelete(DWORD arg1, LPCWSTR arg2, LPCWSTR arg3, LPCWSTR arg4, LPCWSTR arg5)
{
    FIXME("(%#lx, %s, %s, %s, %s) stub\n", arg1, debugstr_w(arg2), debugstr_w(arg3),
            debugstr_w(arg4), debugstr_w(arg5));
    return E_NOTIMPL;
}

HRESULT WINAPI EdpCredentialExists(LPCWSTR arg1, LPCWSTR arg2, LPCWSTR arg3, BOOL *exists)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(arg1), debugstr_w(arg2), debugstr_w(arg3), exists);
    if (!exists)
        return E_INVALIDARG;
    *exists = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpCredentialQuery(LPCWSTR arg1, LPCWSTR arg2, LPCWSTR arg3, LPWSTR *arg4)
{
    FIXME("(%s, %s, %s, %p) stub\n", debugstr_w(arg1), debugstr_w(arg2), debugstr_w(arg3), arg4);
    if (arg4) *arg4 = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI EdpDplPolicyEnabledForUser(LPCWSTR user_sid, BOOL *enabled)
{
    FIXME("(%s, %p) stub\n", debugstr_w(user_sid), enabled);
    if (!enabled)
        return E_INVALIDARG;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpDplStartCredServiceIfDplEnabledForUser(LPCWSTR user_sid)
{
    FIXME("(%s) stub\n", debugstr_w(user_sid));
    return S_OK;
}

HRESULT WINAPI EdpDplUpgradePinInfo(LPCWSTR user_sid, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(user_sid), arg2, arg3, arg4);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpDplUpgradeVerifyUser(LPCWSTR user_sid, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(user_sid), arg2, arg3, arg4);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpDplUserCredentialsSet(LPCWSTR user_sid, void *arg2, DWORD arg3, void *arg4)
{
    FIXME("(%s, %p, %#lx, %p) stub\n", debugstr_w(user_sid), arg2, arg3, arg4);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpDplUserUnlockComplete(LPCWSTR user_sid, void *arg2, DWORD arg3)
{
    FIXME("(%s, %p, %#lx) stub\n", debugstr_w(user_sid), arg2, arg3);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpDplUserUnlockStart(LPCWSTR user_sid, void *arg2, DWORD arg3, void *arg4, void *arg5)
{
    FIXME("(%s, %p, %#lx, %p, %p) stub\n", debugstr_w(user_sid), arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpGetCredServiceState(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7, void *arg8, void *arg9)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
            arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpIsConsumerDataProtectionSupported(BOOL *supported)
{
    TRACE("(%p)\n", supported);
    if (!supported)
        return E_POINTER;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI EdpIsConsumerDataProtectionEnforced(LPCWSTR path, BOOL *enforced)
{
    TRACE("(%s, %p)\n", debugstr_w(path), enforced);
    if (!enforced)
        return E_POINTER;
    *enforced = FALSE;
    if (!path)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI EdpPurgeAppLearningEvents(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI EdpQueryCredServiceInfo(void *arg1, DWORD arg2, void *arg3, void *arg4, void *arg5)
{
    FIXME("(%p, %#lx, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpQueryDplEnforcedPolicyOwnerIds(DWORD *count, LPWSTR **ids)
{
    FIXME("(%p, %p) stub\n", count, ids);
    if (count) *count = 0;
    if (ids) *ids = NULL;
    return S_OK;
}

HRESULT WINAPI EdpQueryRevokedPolicyOwnerIds(LPCWSTR arg1, DWORD *count, LPWSTR **ids)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(arg1), count, ids);
    if (count) *count = 0;
    if (ids) *ids = NULL;
    return S_OK;
}

HRESULT WINAPI EdpRmsClearKeys(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI EdpSetCredServiceInfo(void *arg1, DWORD arg2, void *arg3, DWORD arg4, void *arg5)
{
    FIXME("(%p, %#lx, %p, %#lx, %p) stub\n", arg1, arg2, arg3, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI EdpWriteLogSiteLearningEvents(void *events)
{
    FIXME("(%p) stub\n", events);
    return S_OK;
}

HRESULT WINAPI GetLockSessionUnwrappedKey(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return E_NOTIMPL;
}

HRESULT WINAPI GetLockSessionWrappedKey(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4, arg5, arg6, arg7);
    return E_NOTIMPL;
}

HRESULT WINAPI OefsCheckSupport(LPCWSTR path, BOOL *supported)
{
    FIXME("(%s, %p) stub\n", debugstr_w(path), supported);
    if (supported) *supported = FALSE;
    return S_OK;
}
