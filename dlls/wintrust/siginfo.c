/*
 * WinTrust SignatureInfo & ConfigCI functions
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
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "guiddef.h"
#include "wintrust.h"
#include "softpub.h"
#include "mscat.h"
#include "wintrust_priv.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintrust);

static void copy_wide_string_field(const WCHAR *src, PWSTR dst, DWORD *cch)
{
    DWORD needed;

    if (!src || !cch)
        return;

    needed = lstrlenW(src) + 1;
    if (dst && *cch >= needed)
        memcpy(dst, src, needed * sizeof(WCHAR));
    *cch = needed;
}

/***********************************************************************
 *              WTGetSignatureInfo (WINTRUST.@)
 */
HRESULT WINAPI WTGetSignatureInfo(LPCWSTR pszFile, HANDLE hFile, DWORD sigInfoFlags,
                                  SIGNATURE_INFO *psiginfo, PCCERT_CONTEXT *ppCertContext,
                                  HANDLE *phWVTStateData)
{
    static GUID generic_verify_v2 = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_FILE_INFO file_info;
    WINTRUST_DATA wt_data;
    LONG status;
    CRYPT_PROVIDER_DATA *prov_data;
    CRYPT_PROVIDER_SGNR *sgnr;
    CRYPT_PROVIDER_CERT *cert;
    HANDLE state_data = NULL;

    TRACE("(%s, %p, %#lx, %p, %p, %p)\n", debugstr_w(pszFile), hFile,
          sigInfoFlags, psiginfo, ppCertContext, phWVTStateData);

    if (ppCertContext)
        *ppCertContext = NULL;
    if (phWVTStateData)
        *phWVTStateData = NULL;

    if (!psiginfo || psiginfo->cbSize < sizeof(SIGNATURE_INFO))
        return E_INVALIDARG;
    if (!pszFile && (!hFile || hFile == INVALID_HANDLE_VALUE))
        return E_INVALIDARG;

    psiginfo->nSignatureState = SIGNATURE_STATE_UNSIGNED_MISSING;
    psiginfo->nSignatureType = SIT_UNKNOWN;
    psiginfo->dwSignatureInfoAvailability = 0;
    psiginfo->dwInfoAvailability = 0;
    psiginfo->fOSBinary = FALSE;

    memset(&file_info, 0, sizeof(file_info));
    file_info.cbStruct = sizeof(file_info);
    file_info.pcwszFilePath = pszFile;
    file_info.hFile = hFile;

    memset(&wt_data, 0, sizeof(wt_data));
    wt_data.cbStruct = sizeof(wt_data);
    wt_data.dwUIChoice = WTD_UI_NONE;
    wt_data.fdwRevocationChecks = WTD_REVOKE_NONE;
    wt_data.dwUnionChoice = WTD_CHOICE_FILE;
    wt_data.pFile = &file_info;
    wt_data.dwStateAction = WTD_STATEACTION_VERIFY;
    wt_data.dwProvFlags = WTD_REVOCATION_CHECK_NONE | WTD_CACHE_ONLY_URL_RETRIEVAL;

    status = WinVerifyTrust(INVALID_HANDLE_VALUE, &generic_verify_v2, &wt_data);
    state_data = wt_data.hWVTStateData;

    switch (status)
    {
    case ERROR_SUCCESS:
        psiginfo->nSignatureState = SIGNATURE_STATE_VALID;
        psiginfo->nSignatureType = SIT_AUTHENTICODE;
        break;
    case TRUST_E_NOSIGNATURE:
        psiginfo->nSignatureState = SIGNATURE_STATE_UNSIGNED_MISSING;
        break;
    case TRUST_E_SUBJECT_FORM_UNKNOWN:
        psiginfo->nSignatureState = SIGNATURE_STATE_UNSIGNED_UNSUPPORTED;
        break;
    case TRUST_E_EXPLICIT_DISTRUST:
    case CERT_E_UNTRUSTEDROOT:
    case TRUST_E_SUBJECT_NOT_TRUSTED:
        psiginfo->nSignatureState = SIGNATURE_STATE_UNTRUSTED;
        psiginfo->nSignatureType = SIT_AUTHENTICODE;
        break;
    case TRUST_E_BAD_DIGEST:
    case CRYPT_E_HASH_VALUE:
        psiginfo->nSignatureState = SIGNATURE_STATE_INVALID_CORRUPT;
        psiginfo->nSignatureType = SIT_AUTHENTICODE;
        break;
    default:
        psiginfo->nSignatureState = SIGNATURE_STATE_INVALID_POLICY;
        psiginfo->nSignatureType = SIT_AUTHENTICODE;
        break;
    }

    if (state_data)
    {
        prov_data = WTHelperProvDataFromStateData(state_data);
        if (prov_data)
        {
            sgnr = WTHelperGetProvSignerFromChain(prov_data, 0, FALSE, 0);
            if (sgnr)
            {
                cert = WTHelperGetProvCertFromChain(sgnr, 0);
                if (cert && cert->pCert)
                {
                    WCHAR name_buf[256];
                    if (CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE,
                                           0, NULL, name_buf, ARRAY_SIZE(name_buf)) > 1)
                    {
                        psiginfo->dwSignatureInfoAvailability |= SIA_PUBLISHERNAME;
                        psiginfo->dwInfoAvailability |= SIA_PUBLISHERNAME;
                        copy_wide_string_field(name_buf, psiginfo->pszPublisherName,
                                               &psiginfo->cchPublisherName);
                    }
                    if (ppCertContext)
                        *ppCertContext = CertDuplicateCertificateContext(cert->pCert);
                }
            }
        }
    }

    if (psiginfo->prgbHash && psiginfo->cbHash && pszFile)
    {
        DWORD hash_len = psiginfo->cbHash;
        if (SUCCEEDED(WTHelperGetFileHash(pszFile, 0, NULL, psiginfo->prgbHash,
                                          &hash_len, NULL)))
        {
            psiginfo->cbHash = hash_len;
            psiginfo->dwInfoAvailability |= SIA_HASH;
        }
    }

    if (phWVTStateData)
        *phWVTStateData = state_data;
    else if (state_data)
    {
        wt_data.dwStateAction = WTD_STATEACTION_CLOSE;
        WinVerifyTrust(INVALID_HANDLE_VALUE, &generic_verify_v2, &wt_data);
    }

    return S_OK;
}

/***********************************************************************
 *              WTGetPluginSignatureInfo (WINTRUST.@)
 */
HRESULT WINAPI WTGetPluginSignatureInfo(LPCWSTR pszFile, HANDLE hFile, DWORD sigInfoFlags,
                                        SIGNATURE_INFO *psiginfo, PCCERT_CONTEXT *ppCertContext,
                                        HANDLE *phWVTStateData)
{
    TRACE("(%s, %p, %#lx, %p, %p, %p)\n", debugstr_w(pszFile), hFile,
          sigInfoFlags, psiginfo, ppCertContext, phWVTStateData);
    return WTGetSignatureInfo(pszFile, hFile, sigInfoFlags, psiginfo,
                              ppCertContext, phWVTStateData);
}

/***********************************************************************
 *              WTValidateBioSignaturePolicy (WINTRUST.@)
 */
HRESULT WINAPI WTValidateBioSignaturePolicy(CRYPT_PROVIDER_DATA *pProvData, BOOLEAN *pfValid)
{
    CRYPT_PROVIDER_SGNR *sgnr;
    CRYPT_PROVIDER_CERT *cert;

    TRACE("(%p, %p)\n", pProvData, pfValid);

    if (!pfValid)
        return E_INVALIDARG;

    *pfValid = FALSE;
    if (!pProvData || !pProvData->csSigners || !pProvData->pasSigners)
        return TRUST_E_SUBJECT_NOT_TRUSTED;

    sgnr = WTHelperGetProvSignerFromChain(pProvData, 0, FALSE, 0);
    if (!sgnr)
        return TRUST_E_SUBJECT_NOT_TRUSTED;

    cert = WTHelperGetProvCertFromChain(sgnr, 0);
    if (!cert || !cert->pCert)
        return TRUST_E_SUBJECT_NOT_TRUSTED;

    if (pProvData->dwFinalError == ERROR_SUCCESS)
    {
        *pfValid = TRUE;
        return S_OK;
    }

    return TRUST_E_SUBJECT_NOT_TRUSTED;
}

/***********************************************************************
 *              WTGetBioSignatureInfo (WINTRUST.@)
 */
HRESULT WINAPI WTGetBioSignatureInfo(LPCWSTR pszFile, HANDLE hFile, DWORD sigInfoFlags,
                                     SIGNATURE_INFO *psiginfo, PCCERT_CONTEXT *ppCertContext,
                                     HANDLE *phWVTStateData)
{
    HANDLE state_data = NULL;
    HRESULT hr;

    TRACE("(%s, %p, %#lx, %p, %p, %p)\n", debugstr_w(pszFile), hFile,
          sigInfoFlags, psiginfo, ppCertContext, phWVTStateData);

    hr = WTGetSignatureInfo(pszFile, hFile, sigInfoFlags, psiginfo, ppCertContext,
                            &state_data);
    if (SUCCEEDED(hr) && state_data && psiginfo &&
        psiginfo->nSignatureState == SIGNATURE_STATE_VALID)
    {
        BOOLEAN bio_valid = FALSE;
        CRYPT_PROVIDER_DATA *prov_data = WTHelperProvDataFromStateData(state_data);
        if (prov_data)
            WTValidateBioSignaturePolicy(prov_data, &bio_valid);
        if (!bio_valid)
            psiginfo->nSignatureState = SIGNATURE_STATE_INVALID_POLICY;
    }

    if (phWVTStateData)
        *phWVTStateData = state_data;
    else if (state_data)
    {
        static GUID generic_verify_v2 = WINTRUST_ACTION_GENERIC_VERIFY_V2;
        WINTRUST_DATA wt_data;
        memset(&wt_data, 0, sizeof(wt_data));
        wt_data.cbStruct = sizeof(wt_data);
        wt_data.dwStateAction = WTD_STATEACTION_CLOSE;
        wt_data.hWVTStateData = state_data;
        WinVerifyTrust(INVALID_HANDLE_VALUE, &generic_verify_v2, &wt_data);
    }

    return hr;
}

/***********************************************************************
 *              ConfigCiFinalPolicy (WINTRUST.@)
 */
HRESULT WINAPI ConfigCiFinalPolicy(CRYPT_PROVIDER_DATA *pProvData)
{
    TRACE("(%p)\n", pProvData);

    if (!pProvData)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *              ConfigCiPackageFamilyNameCheck (WINTRUST.@)
 */
HRESULT WINAPI ConfigCiPackageFamilyNameCheck(LPCWSTR pwszPackageFamilyName,
                                              HANDLE hFile, DWORD *pdwResult)
{
    TRACE("(%s, %p, %p)\n", debugstr_w(pwszPackageFamilyName), hFile, pdwResult);

    if (pdwResult)
        *pdwResult = 0;
    return S_OK;
}

/***********************************************************************
 *              SrpCheckSmartlockerEAandProcessToken (WINTRUST.@)
 */
HRESULT WINAPI SrpCheckSmartlockerEAandProcessToken(HANDLE hFile, HANDLE hToken,
                                                    DWORD *pdwResult)
{
    TRACE("(%p, %p, %p)\n", hFile, hToken, pdwResult);

    if (pdwResult)
        *pdwResult = 0;
    return S_OK;
}

/***********************************************************************
 *              WTConfigCiFreePrivateData (WINTRUST.@)
 */
void WINAPI WTConfigCiFreePrivateData(void *pPrivateData)
{
    TRACE("(%p)\n", pPrivateData);
    /* No-op for NULL or empty ConfigCI private data */
}

struct wt_chain_info
{
    DWORD cbSize;
    DWORD dwReserved;
    PCCERT_CONTEXT pCertContext;
    PCCERT_CHAIN_CONTEXT pChainContext;
    ULONG_PTR reserved[4];
};

/***********************************************************************
 *              WTConvertCertCtxToChainInfo (WINTRUST.@)
 */
HRESULT WINAPI WTConvertCertCtxToChainInfo(PCCERT_CONTEXT pCertContext,
                                           PCCERT_CHAIN_CONTEXT pChainContext,
                                           void *pChainInfo)
{
    struct wt_chain_info *info = pChainInfo;

    TRACE("(%p, %p, %p)\n", pCertContext, pChainContext, pChainInfo);

    if (!info)
        return E_INVALIDARG;

    memset(info, 0, sizeof(*info));
    info->cbSize = 0x38;
    info->pCertContext = pCertContext;
    info->pChainContext = pChainContext;
    return S_OK;
}

struct config_ci_result
{
    DWORD cbSize;
    DWORD dwReserved;
    DWORD dwResultType;
    DWORD dwFlags;
    BOOLEAN fAllowed;
};

/***********************************************************************
 *              WTIsFirstConfigCiResultPreferred (WINTRUST.@)
 */
HRESULT WINAPI WTIsFirstConfigCiResultPreferred(const void *pFirst,
                                                const void *pSecond,
                                                BOOLEAN *pfFirstPreferred)
{
    const struct config_ci_result *first = pFirst;
    const struct config_ci_result *second = pSecond;

    TRACE("(%p, %p, %p)\n", pFirst, pSecond, pfFirstPreferred);

    if (!first || !second || !pfFirstPreferred)
        return E_INVALIDARG;

    if (first->fAllowed != second->fAllowed)
        *pfFirstPreferred = first->fAllowed;
    else if (first->dwResultType == 1)
        *pfFirstPreferred = TRUE;
    else if (second->dwResultType == 1)
        *pfFirstPreferred = FALSE;
    else if (first->dwResultType == 2)
        *pfFirstPreferred = TRUE;
    else if (second->dwResultType == 2)
        *pfFirstPreferred = FALSE;
    else
        *pfFirstPreferred = first->fAllowed;

    return S_OK;
}

/***********************************************************************
 *              WTLogConfigCiScriptEvent2 (WINTRUST.@)
 */
HRESULT WINAPI WTLogConfigCiScriptEvent2(const GUID *pCorrelationId, DWORD dwEventId,
                                         DWORD dwFlags, LPCWSTR pwszScriptPath,
                                         HANDLE hFile, DWORD dwPolicyInfo,
                                         const void *pExtra)
{
    TRACE("(%s, %#lx, %#lx, %s, %p, %#lx, %p)\n", debugstr_guid(pCorrelationId),
          dwEventId, dwFlags, debugstr_w(pwszScriptPath), hFile, dwPolicyInfo, pExtra);
    return S_OK;
}

/***********************************************************************
 *              WTLogConfigCiScriptEvent (WINTRUST.@)
 */
HRESULT WINAPI WTLogConfigCiScriptEvent(const GUID *pCorrelationId, DWORD dwEventId,
                                        DWORD dwFlags, LPCWSTR pwszScriptPath,
                                        HANDLE hFile)
{
    TRACE("(%s, %#lx, %#lx, %s, %p)\n", debugstr_guid(pCorrelationId),
          dwEventId, dwFlags, debugstr_w(pwszScriptPath), hFile);
    return WTLogConfigCiScriptEvent2(pCorrelationId, dwEventId, dwFlags,
                                     pwszScriptPath, hFile, 0, NULL);
}

/***********************************************************************
 *              WTLogConfigCiSignerEvent (WINTRUST.@)
 */
HRESULT WINAPI WTLogConfigCiSignerEvent(const GUID *pCorrelationId,
                                        PCCERT_CONTEXT pCertContext,
                                        DWORD dwEventId, DWORD dwFlags)
{
    TRACE("(%s, %p, %#lx, %#lx)\n", debugstr_guid(pCorrelationId),
          pCertContext, dwEventId, dwFlags);

    if (!pCorrelationId)
        return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *              WTLogSmartAppControlDefenderInfo (WINTRUST.@)
 */
HRESULT WINAPI WTLogSmartAppControlDefenderInfo(LPCWSTR pwszFilePath,
                                                DWORD dwFlags,
                                                const void *pInfo)
{
    TRACE("(%s, %#lx, %p)\n", debugstr_w(pwszFilePath), dwFlags, pInfo);
    return S_OK;
}

/***********************************************************************
 *              WintrustUserWriteabilityCheck (WINTRUST.@)
 */
BOOL WINAPI WintrustUserWriteabilityCheck(HANDLE hFile)
{
    BY_HANDLE_FILE_INFORMATION info;

    TRACE("(%p)\n", hFile);

    if (!hFile || hFile == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!GetFileInformationByHandle(hFile, &info))
        return FALSE;

    return !(info.dwFileAttributes & FILE_ATTRIBUTE_READONLY);
}
