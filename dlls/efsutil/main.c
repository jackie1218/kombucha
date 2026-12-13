/*
 * Encrypting File System Utilities Library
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
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(efsutil);

DWORD WINAPI EfsUtilApplyGroupPolicy(DWORD flags, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7, void *arg8)
{
    FIXME("(%#lx, %p, %p, %p, %p, %p, %p, %p) stub\n",
          flags, arg2, arg3, arg4, arg5, arg6, arg7, arg8);
    return ERROR_SUCCESS;
}

DWORD WINAPI EfsUtilCheckCurrentKeyCapabilities(void *arg1, DWORD *caps, void *arg3)
{
    FIXME("(%p, %p, %p) stub\n", arg1, caps, arg3);
    if (caps) *caps = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilCreateSelfSignedCertificate(void *arg1, void *arg2, void *arg3, void *arg4,
        void *arg5, void *arg6, void *arg7, void *arg8, void *arg9, void *arg10, void *arg11)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
          arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11);
    return ERROR_NOT_SUPPORTED;
}

void WINAPI EfsUtilFreeParsedRecoveryPolicy(void *policy)
{
    TRACE("(%p)\n", policy);
    if (policy)
        LocalFree(policy);
}

DWORD WINAPI EfsUtilGetCertContextFromCertHash(const BYTE *hash, DWORD hash_len,
        void **cert_ctx, void *arg4)
{
    FIXME("(%p, %lu, %p, %p) stub\n", hash, hash_len, cert_ctx, arg4);
    if (cert_ctx) *cert_ctx = NULL;
    if (!hash || !hash_len || !cert_ctx) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

LPWSTR WINAPI EfsUtilGetCertDisplayInformation(const void *cert_ctx)
{
    FIXME("(%p) stub\n", cert_ctx);
    SetLastError(ERROR_NOT_SUPPORTED);
    return NULL;
}

DWORD WINAPI EfsUtilGetCertNameFromCertContext(const void *cert_ctx, LPWSTR *name)
{
    FIXME("(%p, %p) stub\n", cert_ctx, name);
    if (!cert_ctx || !name) return ERROR_INVALID_PARAMETER;
    *name = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilGetCurrentKey(void *arg1, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI EfsUtilGetCurrentKey_Deprecated(void *arg1, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p) stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI EfsUtilGetCurrentUserInformation(LPWSTR *user_name, LPWSTR *domain_name, void **sid)
{
    FIXME("(%p, %p, %p) stub\n", user_name, domain_name, sid);
    if (user_name) *user_name = NULL;
    if (domain_name) *domain_name = NULL;
    if (sid) *sid = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilGetProvider(void *arg1, void *arg2, void **provider)
{
    FIXME("(%p, %p, %p) stub\n", arg1, arg2, provider);
    if (provider) *provider = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilGetPublicKeyType(const void *cert_ctx, DWORD *key_type)
{
    FIXME("(%p, %p) stub\n", cert_ctx, key_type);
    if (!cert_ctx || !key_type) return ERROR_INVALID_PARAMETER;
    *key_type = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilGetSmartcardProviderName(void *arg1, LPWSTR *provider_name)
{
    FIXME("(%p, %p) stub\n", arg1, provider_name);
    if (provider_name) *provider_name = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI EfsUtilGetUserKey(void *arg1, void *arg2, void **user_key)
{
    FIXME("(%p, %p, %p) stub\n", arg1, arg2, user_key);
    if (user_key) *user_key = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI EfsUtilIsSmartcardKey(const void *key_info, BOOL *is_smartcard)
{
    TRACE("(%p, %p)\n", key_info, is_smartcard);
    if (!key_info || !is_smartcard) return ERROR_INVALID_PARAMETER;
    *is_smartcard = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI EfsUtilIsSmartcardProvider(LPCWSTR provider_name, BOOL *is_smartcard)
{
    TRACE("(%s, %p)\n", debugstr_w(provider_name), is_smartcard);
    if (!provider_name || !is_smartcard) return ERROR_INVALID_PARAMETER;
    *is_smartcard = FALSE;
    return ERROR_SUCCESS;
}

DWORD WINAPI EfsUtilParseDataRecoveryPolicy_1_1(const void *policy_blob, void **parsed)
{
    FIXME("(%p, %p) stub\n", policy_blob, parsed);
    if (!policy_blob || !parsed) return ERROR_INVALID_PARAMETER;
    *parsed = NULL;
    return ERROR_NOT_SUPPORTED;
}

HRESULT WINAPI EfsUtilPdeConvertPathsInPolicy(void *policy)
{
    FIXME("(%p) stub\n", policy);
    if (!policy) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI EfsUtilPdeCreateMaintenanceTaskIfNeeded(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI EfsUtilPdeGetConversionModeFromModeStr(LPCWSTR mode_str, DWORD *mode)
{
    TRACE("(%s, %p)\n", debugstr_w(mode_str), mode);
    if (!mode) return E_INVALIDARG;
    *mode = 4;
    if (!mode_str) return E_INVALIDARG;
    if (!_wcsicmp(mode_str, L"AfterFirstUnlock"))
    {
        *mode = 1;
        return S_OK;
    }
    if (!_wcsicmp(mode_str, L"WhenUnlocked"))
    {
        *mode = 2;
        return S_OK;
    }
    if (!_wcsicmp(mode_str, L"None"))
    {
        *mode = 3;
        return S_OK;
    }
    return E_INVALIDARG;
}

HRESULT WINAPI EfsUtilPdeGetConversionModeStrFromMode(DWORD mode, LPCWSTR *mode_str)
{
    TRACE("(%lu, %p)\n", mode, mode_str);
    if (!mode_str) return E_INVALIDARG;
    *mode_str = NULL;
    switch (mode)
    {
    case 1: *mode_str = L"AfterFirstUnlock"; return S_OK;
    case 2: *mode_str = L"WhenUnlocked"; return S_OK;
    case 3: *mode_str = L"None"; return S_OK;
    default: return E_INVALIDARG;
    }
}

HRESULT WINAPI EfsUtilPdeTriggerPathsConversionIfNeeded(void *arg1, void *arg2)
{
    FIXME("(%p, %p) stub\n", arg1, arg2);
    return S_OK;
}

void WINAPI EfsUtilReleaseProvider(void *provider)
{
    TRACE("(%p)\n", provider);
}

void WINAPI EfsUtilReleaseUserKey(void *user_key)
{
    TRACE("(%p)\n", user_key);
}

DWORD WINAPI EfsUtilSetCurrentKey(void *arg1, void *arg2, DWORD flags, void *arg4)
{
    FIXME("(%p, %p, %#lx, %p) stub\n", arg1, arg2, flags, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI EfsUtilSetSmartcardPin(void *key, LPCWSTR pin)
{
    FIXME("(%p, %p) stub\n", key, pin);
    if (!key) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI EfsUtilSmartcardCredsNeededError(DWORD error)
{
    TRACE("(%#lx)\n", error);
    return (error == SCARD_W_WRONG_CHV || error == SCARD_W_CHV_BLOCKED ||
            error == SCARD_W_CARD_NOT_AUTHENTICATED || error == SCARD_W_CANCELLED_BY_USER);
}
