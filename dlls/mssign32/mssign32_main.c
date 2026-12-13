/*
 * MSSIGN32 implementation
 *
 * Copyright 2009 Austin English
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
#include "wincrypt.h"

#include "wine/debug.h"
#include "wine/mssign.h"

WINE_DEFAULT_DEBUG_CHANNEL(mssign);

HRESULT WINAPI PvkGetCryptProv(HWND hwnd, LPCWSTR pwszCaption, LPCWSTR pwszCapiProvider,
                    DWORD dwProviderType, LPCWSTR pwszPvkFile, LPCWSTR pwszKeyContainerName,
                    DWORD *pdwKeySpec, LPWSTR *ppwszTmpContainer, HCRYPTPROV *phCryptProv)
{
    FIXME("%p %s %s %ld %s %s %p %p %p stub\n", hwnd, debugstr_w(pwszCaption), debugstr_w(pwszCapiProvider),
                    dwProviderType, debugstr_w(pwszPvkFile), debugstr_w(pwszKeyContainerName),
                    pdwKeySpec, ppwszTmpContainer, phCryptProv);

    return E_FAIL;
}

BOOL WINAPI PvkPrivateKeyAcquireContextFromMemory(LPCWSTR pwszProvName, DWORD dwProvType,
                    BYTE *pbData, DWORD cbData, HWND hwndOwner, LPCWSTR pwszKeyName,
                    DWORD *pdwKeySpec, HCRYPTPROV *phCryptProv, LPWSTR *ppwszTmpContainer)
{
    FIXME("%s %ld %p %ld %p %s %p %p %p stub\n", debugstr_w(pwszProvName), dwProvType,
                    pbData, cbData, hwndOwner, debugstr_w(pwszKeyName), pdwKeySpec,
                    phCryptProv, ppwszTmpContainer);

    return FALSE;
}

void WINAPI PvkFreeCryptProv(HCRYPTPROV hProv, LPCWSTR pwszCapiProvider, DWORD dwProviderType,
                    LPWSTR pwszTmpContainer)
{
    FIXME("%08Ix %s %ld %s stub\n", hProv, debugstr_w(pwszCapiProvider), dwProviderType,
                    debugstr_w(pwszTmpContainer));
}

HRESULT WINAPI SignerSign(SIGNER_SUBJECT_INFO *subject, SIGNER_CERT *cert, SIGNER_SIGNATURE_INFO *signature,
        SIGNER_PROVIDER_INFO *provider, const WCHAR *timestamp, CRYPT_ATTRIBUTES *attrs, void *sip_data)
{
    FIXME("%p %p %p %p %s %p %p stub\n", subject, cert, signature, provider, debugstr_w(timestamp), attrs, sip_data);
    return E_NOTIMPL;
}

HRESULT WINAPI SignerSignEx(DWORD flags, SIGNER_SUBJECT_INFO *subject_info, SIGNER_CERT *signer_cert,
                            SIGNER_SIGNATURE_INFO *signature_info, SIGNER_PROVIDER_INFO *provider_info,
                            const WCHAR *http_time_stamp, CRYPT_ATTRIBUTES *request, void *sip_data,
                            SIGNER_CONTEXT **signer_context)
{
    FIXME("%lx %p %p %p %p %s %p %p %p stub\n", flags, subject_info, signer_cert, signature_info, provider_info,
                    wine_dbgstr_w(http_time_stamp), request, sip_data, signer_cert);
    return E_NOTIMPL;
}

HRESULT WINAPI SignerFreeSignerContext(SIGNER_CONTEXT *signer_context)
{
    return S_OK;
}

void WINAPI FreeCryptProvFromCert(BOOL acquired, HCRYPTPROV prov, LPWSTR capi_provider,
        DWORD provider_type, LPWSTR tmp_container)
{
    FIXME("(%d, %08Ix, %s, %lu, %s): stub\n", acquired, prov, debugstr_w(capi_provider),
            provider_type, debugstr_w(tmp_container));
}

void WINAPI FreeCryptProvFromCertEx(BOOL acquired, HCRYPTPROV_OR_NCRYPT_KEY_HANDLE prov,
        DWORD key_spec, LPWSTR capi_provider, DWORD provider_type, LPWSTR tmp_container)
{
    FIXME("(%d, %08Ix, %lu, %s, %lu, %s): stub\n", acquired, prov, key_spec,
            debugstr_w(capi_provider), provider_type, debugstr_w(tmp_container));
}

BOOL WINAPI GetCryptProvFromCert(HWND hwnd, PCCERT_CONTEXT cert, HCRYPTPROV *prov,
        DWORD *key_spec, BOOL *did_crypt_acquire, LPWSTR *tmp_container,
        LPWSTR *provider_name, DWORD *provider_type)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p): stub\n", hwnd, cert, prov, key_spec,
            did_crypt_acquire, tmp_container, provider_name, provider_type);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetCryptProvFromCertEx(HWND hwnd, PCCERT_CONTEXT cert, HCRYPTPROV_OR_NCRYPT_KEY_HANDLE *prov,
        DWORD *key_spec, BOOL *did_crypt_acquire, LPWSTR *tmp_container,
        LPWSTR *provider_name, DWORD *provider_type)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p): stub\n", hwnd, cert, prov, key_spec,
            did_crypt_acquire, tmp_container, provider_name, provider_type);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyAcquireContext(LPCWSTR prov_name, LPCWSTR container_name, HWND hwnd,
        LPCWSTR key_name, DWORD flags, HCRYPTPROV *prov, LPWSTR *tmp_container, DWORD *key_spec)
{
    FIXME("(%s, %s, %p, %s, %#lx, %p, %p, %p): stub\n", debugstr_w(prov_name),
            debugstr_w(container_name), hwnd, debugstr_w(key_name), flags, prov, tmp_container, key_spec);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyAcquireContextA(LPCSTR prov_name, LPCSTR container_name, HWND hwnd,
        LPCSTR key_name, DWORD flags, HCRYPTPROV *prov, LPSTR *tmp_container, DWORD *key_spec)
{
    FIXME("(%s, %s, %p, %s, %#lx, %p, %p, %p): stub\n", debugstr_a(prov_name),
            debugstr_a(container_name), hwnd, debugstr_a(key_name), flags, prov, tmp_container, key_spec);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyAcquireContextFromMemoryA(LPCSTR prov_name, DWORD prov_type, BYTE *data,
        DWORD data_len, HWND hwnd, LPCSTR key_name, DWORD *key_spec, HCRYPTPROV *prov, LPSTR *tmp_container)
{
    FIXME("(%s, %lu, %p, %lu, %p, %s, %p, %p, %p): stub\n", debugstr_a(prov_name), prov_type,
            data, data_len, hwnd, debugstr_a(key_name), key_spec, prov, tmp_container);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyLoad(HCRYPTPROV prov, HANDLE file, HWND hwnd, LPCWSTR key_name,
        DWORD flags, DWORD *key_spec)
{
    FIXME("(%08Ix, %p, %p, %s, %#lx, %p): stub\n", prov, file, hwnd, debugstr_w(key_name), flags, key_spec);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyLoadA(HCRYPTPROV prov, HANDLE file, HWND hwnd, LPCSTR key_name,
        DWORD flags, DWORD *key_spec)
{
    FIXME("(%08Ix, %p, %p, %s, %#lx, %p): stub\n", prov, file, hwnd, debugstr_a(key_name), flags, key_spec);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyLoadFromMemory(HCRYPTPROV prov, BYTE *data, DWORD data_len, HWND hwnd,
        LPCWSTR key_name, DWORD flags, DWORD *key_spec)
{
    FIXME("(%08Ix, %p, %lu, %p, %s, %#lx, %p): stub\n", prov, data, data_len, hwnd,
            debugstr_w(key_name), flags, key_spec);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyLoadFromMemoryA(HCRYPTPROV prov, BYTE *data, DWORD data_len, HWND hwnd,
        LPCSTR key_name, DWORD flags, DWORD *key_spec)
{
    FIXME("(%08Ix, %p, %lu, %p, %s, %#lx, %p): stub\n", prov, data, data_len, hwnd,
            debugstr_a(key_name), flags, key_spec);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeyReleaseContext(HCRYPTPROV prov, LPCWSTR prov_name, DWORD prov_type,
        LPWSTR tmp_container)
{
    FIXME("(%08Ix, %s, %lu, %s): stub\n", prov, debugstr_w(prov_name), prov_type, debugstr_w(tmp_container));
    return TRUE;
}

BOOL WINAPI PvkPrivateKeyReleaseContextA(HCRYPTPROV prov, LPCSTR prov_name, DWORD prov_type,
        LPSTR tmp_container)
{
    FIXME("(%08Ix, %s, %lu, %s): stub\n", prov, debugstr_a(prov_name), prov_type, debugstr_a(tmp_container));
    return TRUE;
}

BOOL WINAPI PvkPrivateKeySave(HCRYPTPROV prov, HANDLE file, DWORD key_spec, HWND hwnd,
        LPCWSTR key_name, DWORD flags)
{
    FIXME("(%08Ix, %p, %lu, %p, %s, %#lx): stub\n", prov, file, key_spec, hwnd, debugstr_w(key_name), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeySaveA(HCRYPTPROV prov, HANDLE file, DWORD key_spec, HWND hwnd,
        LPCSTR key_name, DWORD flags)
{
    FIXME("(%08Ix, %p, %lu, %p, %s, %#lx): stub\n", prov, file, key_spec, hwnd, debugstr_a(key_name), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeySaveToMemory(HCRYPTPROV prov, DWORD key_spec, HWND hwnd, LPCWSTR key_name,
        DWORD flags, BYTE *data, DWORD *data_len)
{
    FIXME("(%08Ix, %lu, %p, %s, %#lx, %p, %p): stub\n", prov, key_spec, hwnd,
            debugstr_w(key_name), flags, data, data_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI PvkPrivateKeySaveToMemoryA(HCRYPTPROV prov, DWORD key_spec, HWND hwnd, LPCSTR key_name,
        DWORD flags, BYTE *data, DWORD *data_len)
{
    FIXME("(%08Ix, %lu, %p, %s, %#lx, %p, %p): stub\n", prov, key_spec, hwnd,
            debugstr_a(key_name), flags, data, data_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

HRESULT WINAPI SignError(void)
{
    TRACE("()\n");
    return HRESULT_FROM_WIN32(GetLastError());
}

HRESULT WINAPI SignerAddTimeStampResponse(SIGNER_SUBJECT_INFO *subject, BYTE *response,
        DWORD response_len, void *sip_data)
{
    FIXME("(%p, %p, %lu, %p): stub\n", subject, response, response_len, sip_data);
    return E_NOTIMPL;
}

HRESULT WINAPI SignerAddTimeStampResponseEx(DWORD flags, SIGNER_SUBJECT_INFO *subject,
        BYTE *response, DWORD response_len, void *sip_data, SIGNER_CONTEXT **context)
{
    FIXME("(%#lx, %p, %p, %lu, %p, %p): stub\n", flags, subject, response, response_len, sip_data, context);
    if (context) *context = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SignerCreateTimeStampRequest(SIGNER_SUBJECT_INFO *subject, BYTE *request,
        DWORD *request_len, void *sip_data, void *reserved)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", subject, request, request_len, sip_data, reserved);
    return E_NOTIMPL;
}

HRESULT WINAPI SignerSignEx2(DWORD flags, SIGNER_SUBJECT_INFO *subject, SIGNER_CERT *cert,
        SIGNER_SIGNATURE_INFO *sig_info, SIGNER_PROVIDER_INFO *prov_info, DWORD timestamp_flags,
        LPCSTR alg_oid, LPCWSTR http_timestamp, CRYPT_ATTRIBUTES *request, void *sip_data,
        SIGNER_CONTEXT **context, PCERT_STRONG_SIGN_PARA policy, void *reserved)
{
    FIXME("(%#lx, %p, %p, %p, %p, %#lx, %s, %s, %p, %p, %p, %p, %p): stub\n",
            flags, subject, cert, sig_info, prov_info, timestamp_flags, debugstr_a(alg_oid),
            debugstr_w(http_timestamp), request, sip_data, context, policy, reserved);
    if (context) *context = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SignerSignEx3(DWORD flags, SIGNER_SUBJECT_INFO *subject, SIGNER_CERT *cert,
        SIGNER_SIGNATURE_INFO *sig_info, SIGNER_PROVIDER_INFO *prov_info, DWORD timestamp_flags,
        LPCSTR alg_oid, LPCWSTR http_timestamp, CRYPT_ATTRIBUTES *request, void *sip_data,
        SIGNER_CONTEXT **context, PCERT_STRONG_SIGN_PARA policy, void *sign_params, void *reserved)
{
    FIXME("(%#lx, %p, %p, %p, %p, %#lx, %s, %s, %p, %p, %p, %p, %p, %p): stub\n",
            flags, subject, cert, sig_info, prov_info, timestamp_flags, debugstr_a(alg_oid),
            debugstr_w(http_timestamp), request, sip_data, context, policy, sign_params, reserved);
    if (context) *context = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SignerTimeStamp(SIGNER_SUBJECT_INFO *subject, LPCWSTR url,
        CRYPT_ATTRIBUTES *request, void *sip_data)
{
    FIXME("(%p, %s, %p, %p): stub\n", subject, debugstr_w(url), request, sip_data);
    return E_NOTIMPL;
}

HRESULT WINAPI SignerTimeStampEx(DWORD flags, SIGNER_SUBJECT_INFO *subject, LPCWSTR url,
        CRYPT_ATTRIBUTES *request, void *sip_data, SIGNER_CONTEXT **context)
{
    FIXME("(%#lx, %p, %s, %p, %p, %p): stub\n", flags, subject, debugstr_w(url), request, sip_data, context);
    if (context) *context = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SignerTimeStampEx2(DWORD flags, SIGNER_SUBJECT_INFO *subject, LPCWSTR url,
        ALG_ID alg_id, CRYPT_ATTRIBUTES *request, void *sip_data, SIGNER_CONTEXT **context)
{
    FIXME("(%#lx, %p, %s, %#x, %p, %p, %p): stub\n", flags, subject, debugstr_w(url),
            alg_id, request, sip_data, context);
    if (context) *context = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SignerTimeStampEx3(DWORD flags, DWORD index, SIGNER_SUBJECT_INFO *subject,
        LPCWSTR url, LPCSTR alg_oid, DWORD timeout, CRYPT_ATTRIBUTES *request, void *sip_data,
        SIGNER_CONTEXT **context, void *reserved)
{
    FIXME("(%#lx, %lu, %p, %s, %s, %lu, %p, %p, %p, %p): stub\n", flags, index, subject,
            debugstr_w(url), debugstr_a(alg_oid), timeout, request, sip_data, context, reserved);
    if (context) *context = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI SpcGetCertFromKey(DWORD encoding, HCERTSTORE store, HCRYPTPROV prov,
        DWORD key_spec, PCCERT_CONTEXT *cert)
{
    FIXME("(%#lx, %p, %08Ix, %lu, %p): stub\n", encoding, store, prov, key_spec, cert);
    if (cert) *cert = NULL;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
