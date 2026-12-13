/*
 * Copyright 2001 Rein Klazes
 * Copyright 2007 Juan Lang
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
#include "winreg.h"
#include "guiddef.h"
#include "wintrust.h"
#include "softpub.h"
#include "mscat.h"
#include "objbase.h"
#include "winuser.h"
#include "cryptdlg.h"
#include "cryptuiapi.h"
#include "wintrust_priv.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintrust);

/***********************************************************************
 *		TrustIsCertificateSelfSigned (WINTRUST.@)
 */
BOOL WINAPI TrustIsCertificateSelfSigned( PCCERT_CONTEXT cert, DWORD encoding, DWORD flags )
{
    DWORD verify_flags = CERT_STORE_SIGNATURE_FLAG;

    TRACE("(%p, %#lx, %#lx)\n", cert, encoding, flags);

    if (!cert || flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!CertCompareCertificateName(encoding, &cert->pCertInfo->Issuer,
     &cert->pCertInfo->Subject))
        return FALSE;

    if (!CertVerifySubjectCertificateContext(cert, cert, &verify_flags))
        return FALSE;

    return !(verify_flags & CERT_STORE_SIGNATURE_FLAG);
}

typedef HRESULT (WINAPI *wintrust_step_func)(CRYPT_PROVIDER_DATA *data);

struct wintrust_step
{
    wintrust_step_func func;
    DWORD              error_index;
};

static DWORD WINTRUST_ExecuteSteps(const struct wintrust_step *steps,
 DWORD numSteps, CRYPT_PROVIDER_DATA *provData)
{
    DWORD i, err = ERROR_SUCCESS;

    for (i = 0; !err && i < numSteps; i++)
    {
        err = steps[i].func(provData);
        if (err)
            err = provData->padwTrustStepErrors[steps[i].error_index];
    }
    return err;
}

static CRYPT_PROVIDER_DATA *WINTRUST_AllocateProviderData(void)
{
    CRYPT_PROVIDER_DATA *provData;

    provData = calloc(1, sizeof(CRYPT_PROVIDER_DATA));
    if (!provData)
        goto oom;
    provData->cbStruct = sizeof(CRYPT_PROVIDER_DATA);

    provData->padwTrustStepErrors = calloc(TRUSTERROR_MAX_STEPS, sizeof(DWORD));
    if (!provData->padwTrustStepErrors)
        goto oom;
    provData->cdwTrustStepErrors = TRUSTERROR_MAX_STEPS;

    provData->pPDSip = calloc(1, sizeof(PROVDATA_SIP));
    if (!provData->pPDSip)
        goto oom;
    provData->pPDSip->cbStruct = sizeof(PROVDATA_SIP);

    provData->psPfns = calloc(1, sizeof(CRYPT_PROVIDER_FUNCTIONS));
    if (!provData->psPfns)
        goto oom;
    provData->psPfns->cbStruct = sizeof(CRYPT_PROVIDER_FUNCTIONS);
    return provData;

oom:
    if (provData)
    {
        free(provData->padwTrustStepErrors);
        free(provData->pPDSip);
        free(provData->psPfns);
        free(provData);
    }
    return NULL;
}

/* Adds trust steps for each function in psPfns.  Assumes steps has at least
 * 5 entries.  Returns the number of steps added.
 */
static DWORD WINTRUST_AddTrustStepsFromFunctions(struct wintrust_step *steps,
 const CRYPT_PROVIDER_FUNCTIONS *psPfns)
{
    DWORD numSteps = 0;

    if (psPfns->pfnInitialize)
    {
        steps[numSteps].func = psPfns->pfnInitialize;
        steps[numSteps++].error_index = TRUSTERROR_STEP_FINAL_WVTINIT;
    }
    if (psPfns->pfnObjectTrust)
    {
        steps[numSteps].func = psPfns->pfnObjectTrust;
        steps[numSteps++].error_index = TRUSTERROR_STEP_FINAL_OBJPROV;
    }
    if (psPfns->pfnSignatureTrust)
    {
        steps[numSteps].func = psPfns->pfnSignatureTrust;
        steps[numSteps++].error_index = TRUSTERROR_STEP_FINAL_SIGPROV;
    }
    if (psPfns->pfnCertificateTrust)
    {
        steps[numSteps].func = psPfns->pfnCertificateTrust;
        steps[numSteps++].error_index = TRUSTERROR_STEP_FINAL_CERTPROV;
    }
    if (psPfns->pfnFinalPolicy)
    {
        steps[numSteps].func = psPfns->pfnFinalPolicy;
        steps[numSteps++].error_index = TRUSTERROR_STEP_FINAL_POLICYPROV;
    }
    return numSteps;
}

static LONG WINTRUST_DefaultVerify(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    DWORD err = ERROR_SUCCESS, numSteps = 0;
    CRYPT_PROVIDER_DATA *provData;
    BOOL ret;
    struct wintrust_step verifySteps[5];

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(actionID), data);

    provData = WINTRUST_AllocateProviderData();
    if (!provData)
        return ERROR_OUTOFMEMORY;

    ret = WintrustLoadFunctionPointers(actionID, provData->psPfns);
    if (!ret)
    {
        err = GetLastError();
        goto error;
    }

    data->hWVTStateData = provData;
    provData->pWintrustData = data;

    if (WVT_ISINSTRUCT(WINTRUST_DATA, data->cbStruct, pSignatureSettings))
        provData->pSigSettings = data->pSignatureSettings;

    provData->hWndParent = hwnd;
    provData->pgActionID = actionID;
    WintrustGetRegPolicyFlags(&provData->dwRegPolicySettings);

    numSteps = WINTRUST_AddTrustStepsFromFunctions(verifySteps,
     provData->psPfns);
    err = WINTRUST_ExecuteSteps(verifySteps, numSteps, provData);
    goto done;

error:
    free(provData->padwTrustStepErrors);
    free(provData->pPDSip);
    free(provData->psPfns);
    free(provData);

done:
    TRACE("returning %08lx\n", err);
    return err;
}

static LONG WINTRUST_DefaultClose(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    DWORD err = ERROR_SUCCESS;
    CRYPT_PROVIDER_DATA *provData = data->hWVTStateData;

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(actionID), data);

    if (provData)
    {
        if (provData->psPfns->pfnCleanupPolicy)
            err = provData->psPfns->pfnCleanupPolicy(provData);

        free(provData->padwTrustStepErrors);
        free(provData->pPDSip);
        free(provData->psPfns);
        free(provData);
        data->hWVTStateData = NULL;
    }
    TRACE("returning %08lx\n", err);
    return err;
}

static LONG WINTRUST_DefaultVerifyAndClose(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    LONG err;

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(actionID), data);

    err = WINTRUST_DefaultVerify(hwnd, actionID, data);
    WINTRUST_DefaultClose(hwnd, actionID, data);
    TRACE("returning %08lx\n", err);
    return err;
}

static LONG WINTRUST_PublishedSoftware(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    WINTRUST_DATA wintrust_data = { sizeof(wintrust_data), 0 };
    /* Undocumented: the published software action is passed a path,
     * and pSIPClientData points to a WIN_TRUST_SUBJECT_FILE.
     */
    LPWIN_TRUST_SUBJECT_FILE subjectFile = data->pSIPClientData;
    WINTRUST_FILE_INFO fileInfo = { sizeof(fileInfo), 0 };

    TRACE("subjectFile->hFile: %p\n", subjectFile->hFile);
    TRACE("subjectFile->lpPath: %s\n", debugstr_w(subjectFile->lpPath));
    fileInfo.pcwszFilePath = subjectFile->lpPath;
    fileInfo.hFile = subjectFile->hFile;
    wintrust_data.pFile = &fileInfo;
    wintrust_data.dwUnionChoice = WTD_CHOICE_FILE;
    wintrust_data.dwUIChoice = WTD_UI_NONE;

    return WINTRUST_DefaultVerifyAndClose(hwnd, actionID, &wintrust_data);
}

/* Sadly, the function to load the cert for the CERT_CERTIFICATE_ACTION_VERIFY
 * action is not stored in the registry and is located in wintrust, not in
 * cryptdlg along with the rest of the implementation (verified by running the
 * action with a native wintrust.dll.)
 */
static HRESULT WINAPI WINTRUST_CertVerifyObjTrust(CRYPT_PROVIDER_DATA *data)
{
    BOOL ret;

    TRACE("(%p)\n", data);

    if (!data->padwTrustStepErrors)
        return S_FALSE;

    switch (data->pWintrustData->dwUnionChoice)
    {
    case WTD_CHOICE_BLOB:
        if (data->pWintrustData->pBlob &&
         WVT_IS_CBSTRUCT_GT_MEMBEROFFSET(WINTRUST_BLOB_INFO,
         data->pWintrustData->pBlob->cbStruct, pbMemObject) &&
         data->pWintrustData->pBlob->cbMemObject ==
         sizeof(CERT_VERIFY_CERTIFICATE_TRUST) &&
         data->pWintrustData->pBlob->pbMemObject)
        {
            CERT_VERIFY_CERTIFICATE_TRUST *pCert =
             (CERT_VERIFY_CERTIFICATE_TRUST *)
             data->pWintrustData->pBlob->pbMemObject;

            if (pCert->cbSize == sizeof(CERT_VERIFY_CERTIFICATE_TRUST) &&
             pCert->pccert)
            {
                CRYPT_PROVIDER_SGNR signer = { sizeof(signer), { 0 } };
                DWORD i;
                SYSTEMTIME sysTime;

                /* Add a signer with nothing but the time to verify, so we can
                 * add a cert to it
                 */
                GetSystemTime(&sysTime);
                SystemTimeToFileTime(&sysTime, &signer.sftVerifyAsOf);
                ret = data->psPfns->pfnAddSgnr2Chain(data, FALSE, 0, &signer);
                if (!ret)
                    goto error;
                ret = data->psPfns->pfnAddCert2Chain(data, 0, FALSE, 0,
                 pCert->pccert);
                if (!ret)
                    goto error;
                for (i = 0; ret && i < pCert->cRootStores; i++)
                    ret = data->psPfns->pfnAddStore2Chain(data,
                     pCert->rghstoreRoots[i]);
                for (i = 0; ret && i < pCert->cStores; i++)
                    ret = data->psPfns->pfnAddStore2Chain(data,
                     pCert->rghstoreCAs[i]);
                for (i = 0; ret && i < pCert->cTrustStores; i++)
                    ret = data->psPfns->pfnAddStore2Chain(data,
                     pCert->rghstoreTrust[i]);
            }
            else
            {
                SetLastError(ERROR_INVALID_PARAMETER);
                ret = FALSE;
            }
        }
        else
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            ret = FALSE;
        }
        break;
    default:
        FIXME("unimplemented for %ld\n", data->pWintrustData->dwUnionChoice);
        SetLastError(ERROR_INVALID_PARAMETER);
        ret = FALSE;
    }

error:
    if (!ret)
        data->padwTrustStepErrors[TRUSTERROR_STEP_FINAL_OBJPROV] =
         GetLastError();
    TRACE("returning %ld (%08lx)\n", ret ? S_OK : S_FALSE,
     data->padwTrustStepErrors[TRUSTERROR_STEP_FINAL_OBJPROV]);
    return ret ? S_OK : S_FALSE;
}

static LONG WINTRUST_CertVerify(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    DWORD err = ERROR_SUCCESS, numSteps = 0;
    CRYPT_PROVIDER_DATA *provData;
    BOOL ret;
    struct wintrust_step verifySteps[5];

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(actionID), data);

    provData = WINTRUST_AllocateProviderData();
    if (!provData)
        return ERROR_OUTOFMEMORY;

    ret = WintrustLoadFunctionPointers(actionID, provData->psPfns);
    if (!ret)
    {
        err = GetLastError();
        goto error;
    }
    if (!provData->psPfns->pfnObjectTrust)
        provData->psPfns->pfnObjectTrust = WINTRUST_CertVerifyObjTrust;
    /* Not sure why, but native skips the policy check */
    provData->psPfns->pfnCertCheckPolicy = NULL;

    data->hWVTStateData = provData;
    provData->pWintrustData = data;
    provData->hWndParent = hwnd;
    provData->pgActionID = actionID;
    WintrustGetRegPolicyFlags(&provData->dwRegPolicySettings);

    numSteps = WINTRUST_AddTrustStepsFromFunctions(verifySteps,
     provData->psPfns);
    err = WINTRUST_ExecuteSteps(verifySteps, numSteps, provData);
    goto done;

error:
    free(provData->padwTrustStepErrors);
    free(provData->pPDSip);
    free(provData->psPfns);
    free(provData);

done:
    TRACE("returning %08lx\n", err);
    return err;
}

static LONG WINTRUST_CertVerifyAndClose(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    LONG err;

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(actionID), data);

    err = WINTRUST_CertVerify(hwnd, actionID, data);
    WINTRUST_DefaultClose(hwnd, actionID, data);
    TRACE("returning %08lx\n", err);
    return err;
}

static LONG WINTRUST_CertActionVerify(HWND hwnd, GUID *actionID,
 WINTRUST_DATA *data)
{
    DWORD stateAction;
    LONG err = ERROR_SUCCESS;

    if (WVT_ISINSTRUCT(WINTRUST_DATA, data->cbStruct, dwStateAction))
        stateAction = data->dwStateAction;
    else
    {
        TRACE("no dwStateAction, assuming WTD_STATEACTION_IGNORE\n");
        stateAction = WTD_STATEACTION_IGNORE;
    }
    switch (stateAction)
    {
    case WTD_STATEACTION_IGNORE:
        err = WINTRUST_CertVerifyAndClose(hwnd, actionID, data);
        break;
    case WTD_STATEACTION_VERIFY:
        err = WINTRUST_CertVerify(hwnd, actionID, data);
        break;
    case WTD_STATEACTION_CLOSE:
        err = WINTRUST_DefaultClose(hwnd, actionID, data);
        break;
    default:
        FIXME("unimplemented for %ld\n", data->dwStateAction);
    }
    return err;
}

static void dump_file_info(WINTRUST_FILE_INFO *pFile)
{
    TRACE("%p\n", pFile);
    if (pFile)
    {
        TRACE("cbStruct: %ld\n", pFile->cbStruct);
        TRACE("pcwszFilePath: %s\n", debugstr_w(pFile->pcwszFilePath));
        TRACE("hFile: %p\n", pFile->hFile);
        TRACE("pgKnownSubject: %s\n", debugstr_guid(pFile->pgKnownSubject));
    }
}

static void dump_catalog_info(WINTRUST_CATALOG_INFO *catalog)
{
    TRACE("%p\n", catalog);
    if (catalog)
    {
        TRACE("cbStruct: %ld\n", catalog->cbStruct);
        TRACE("dwCatalogVersion: %ld\n", catalog->dwCatalogVersion);
        TRACE("pcwszCatalogFilePath: %s\n",
         debugstr_w(catalog->pcwszCatalogFilePath));
        TRACE("pcwszMemberTag: %s\n", debugstr_w(catalog->pcwszMemberTag));
        TRACE("pcwszMemberFilePath: %s\n",
         debugstr_w(catalog->pcwszMemberFilePath));
        TRACE("hMemberFile: %p\n", catalog->hMemberFile);
        TRACE("pbCalculatedFileHash: %p\n", catalog->pbCalculatedFileHash);
        TRACE("cbCalculatedFileHash: %ld\n", catalog->cbCalculatedFileHash);
        TRACE("pcCatalogContext: %p\n", catalog->pcCatalogContext);
    }
}

static void dump_blob_info(WINTRUST_BLOB_INFO *blob)
{
    TRACE("%p\n", blob);
    if (blob)
    {
        TRACE("cbStruct: %ld\n", blob->cbStruct);
        TRACE("gSubject: %s\n", debugstr_guid(&blob->gSubject));
        TRACE("pcwszDisplayName: %s\n", debugstr_w(blob->pcwszDisplayName));
        TRACE("cbMemObject: %ld\n", blob->cbMemObject);
        TRACE("pbMemObject: %p\n", blob->pbMemObject);
        TRACE("cbMemSignedMsg: %ld\n", blob->cbMemSignedMsg);
        TRACE("pbMemSignedMsg: %p\n", blob->pbMemSignedMsg);
    }
}

static void dump_sgnr_info(WINTRUST_SGNR_INFO *sgnr)
{
    TRACE("%p\n", sgnr);
    if (sgnr)
    {
        TRACE("cbStruct: %ld\n", sgnr->cbStruct);
        TRACE("pcwszDisplayName: %s\n", debugstr_w(sgnr->pcwszDisplayName));
        TRACE("psSignerInfo: %p\n", sgnr->psSignerInfo);
        TRACE("chStores: %ld\n", sgnr->chStores);
    }
}

static void dump_cert_info(WINTRUST_CERT_INFO *cert)
{
    TRACE("%p\n", cert);
    if (cert)
    {
        TRACE("cbStruct: %ld\n", cert->cbStruct);
        TRACE("pcwszDisplayName: %s\n", debugstr_w(cert->pcwszDisplayName));
        TRACE("psCertContext: %p\n", cert->psCertContext);
        TRACE("chStores: %ld\n", cert->chStores);
        TRACE("dwFlags: %08lx\n", cert->dwFlags);
        TRACE("psftVerifyAsOf: %p\n", cert->psftVerifyAsOf);
    }
}

static void dump_wintrust_data(WINTRUST_DATA *data)
{
    TRACE("%p\n", data);
    if (data)
    {
        TRACE("cbStruct: %ld\n", data->cbStruct);
        TRACE("pPolicyCallbackData: %p\n", data->pPolicyCallbackData);
        TRACE("pSIPClientData: %p\n", data->pSIPClientData);
        TRACE("dwUIChoice: %ld\n", data->dwUIChoice);
        TRACE("fdwRevocationChecks: %08lx\n", data->fdwRevocationChecks);
        TRACE("dwUnionChoice: %ld\n", data->dwUnionChoice);
        switch (data->dwUnionChoice)
        {
        case WTD_CHOICE_FILE:
            dump_file_info(data->pFile);
            break;
        case WTD_CHOICE_CATALOG:
            dump_catalog_info(data->pCatalog);
            break;
        case WTD_CHOICE_BLOB:
            dump_blob_info(data->pBlob);
            break;
        case WTD_CHOICE_SIGNER:
            dump_sgnr_info(data->pSgnr);
            break;
        case WTD_CHOICE_CERT:
            dump_cert_info(data->pCert);
            break;
        }
        TRACE("dwStateAction: %ld\n", data->dwStateAction);
        TRACE("hWVTStateData: %p\n", data->hWVTStateData);
        TRACE("pwszURLReference: %s\n", debugstr_w(data->pwszURLReference));
        TRACE("dwProvFlags: %08lx\n", data->dwProvFlags);
        TRACE("dwUIContext: %ld\n", data->dwUIContext);
    }
}

/***********************************************************************
 *		WinVerifyTrust (WINTRUST.@)
 *
 * Verifies an object by calling the specified trust provider.
 *
 * PARAMS
 *   hwnd       [I] Handle to a caller window.
 *   ActionID   [I] Pointer to a GUID that identifies the action to perform.
 *   ActionData [I] Information used by the trust provider to verify the object.
 *
 * RETURNS
 *   Success: Zero.
 *   Failure: A TRUST_E_* error code.
 *
 * NOTES
 *   Trust providers can be found at:
 *   HKLM\SOFTWARE\Microsoft\Cryptography\Providers\Trust\
 */
LONG WINAPI WinVerifyTrust( HWND hwnd, GUID *ActionID, LPVOID ActionData )
{
    static const GUID unknown = { 0xC689AAB8, 0x8E78, 0x11D0, { 0x8C,0x47,
     0x00,0xC0,0x4F,0xC2,0x95,0xEE } };
    static const GUID published_software = WIN_SPUB_ACTION_PUBLISHED_SOFTWARE;
    static const GUID generic_verify_v2 = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    static const GUID generic_cert_verify = WINTRUST_ACTION_GENERIC_CERT_VERIFY;
    static const GUID generic_chain_verify = WINTRUST_ACTION_GENERIC_CHAIN_VERIFY;
    static const GUID cert_action_verify = CERT_CERTIFICATE_ACTION_VERIFY;
    LONG err = ERROR_SUCCESS;
    WINTRUST_DATA *actionData = ActionData;

    TRACE("(%p, %s, %p)\n", hwnd, debugstr_guid(ActionID), ActionData);
    dump_wintrust_data(ActionData);

    /* Support for known old-style callers: */
    if (IsEqualGUID(ActionID, &published_software))
        err = WINTRUST_PublishedSoftware(hwnd, ActionID, ActionData);
    else if (IsEqualGUID(ActionID, &cert_action_verify))
        err = WINTRUST_CertActionVerify(hwnd, ActionID, ActionData);
    else
    {
        DWORD stateAction;

        /* Check known actions to warn of possible problems */
        if (!IsEqualGUID(ActionID, &unknown) &&
         !IsEqualGUID(ActionID, &generic_verify_v2) &&
         !IsEqualGUID(ActionID, &generic_cert_verify) &&
         !IsEqualGUID(ActionID, &generic_chain_verify))
            WARN("unknown action %s, default behavior may not be right\n",
             debugstr_guid(ActionID));
        if (WVT_ISINSTRUCT(WINTRUST_DATA, actionData->cbStruct, dwStateAction))
            stateAction = actionData->dwStateAction;
        else
        {
            TRACE("no dwStateAction, assuming WTD_STATEACTION_IGNORE\n");
            stateAction = WTD_STATEACTION_IGNORE;
        }
        switch (stateAction)
        {
        case WTD_STATEACTION_IGNORE:
            err = WINTRUST_DefaultVerifyAndClose(hwnd, ActionID, ActionData);
            break;
        case WTD_STATEACTION_VERIFY:
            err = WINTRUST_DefaultVerify(hwnd, ActionID, ActionData);
            break;
        case WTD_STATEACTION_CLOSE:
            err = WINTRUST_DefaultClose(hwnd, ActionID, ActionData);
            break;
        default:
            FIXME("unimplemented for %ld\n", actionData->dwStateAction);
        }
    }

    if (err) SetLastError(err);
    TRACE("returning %08lx\n", err);
    return err;
}

/***********************************************************************
 *		WinVerifyTrustEx (WINTRUST.@)
 */
HRESULT WINAPI WinVerifyTrustEx( HWND hwnd, GUID *ActionID,
 WINTRUST_DATA* ActionData )
{
    return WinVerifyTrust(hwnd, ActionID, ActionData);
}

/***********************************************************************
 *		WTHelperGetProvSignerFromChain (WINTRUST.@)
 */
CRYPT_PROVIDER_SGNR * WINAPI WTHelperGetProvSignerFromChain(
 CRYPT_PROVIDER_DATA *pProvData, DWORD idxSigner, BOOL fCounterSigner,
 DWORD idxCounterSigner)
{
    CRYPT_PROVIDER_SGNR *sgnr;

    TRACE("(%p %ld %d %ld)\n", pProvData, idxSigner, fCounterSigner,
     idxCounterSigner);

    if (idxSigner >= pProvData->csSigners || !pProvData->pasSigners)
        return NULL;
    sgnr = &pProvData->pasSigners[idxSigner];
    if (fCounterSigner)
    {
        if (idxCounterSigner >= sgnr->csCounterSigners ||
         !sgnr->pasCounterSigners)
            return NULL;
        sgnr = &sgnr->pasCounterSigners[idxCounterSigner];
    }
    TRACE("returning %p\n", sgnr);
    return sgnr;
}

/***********************************************************************
 *		WTHelperGetProvCertFromChain (WINTRUST.@)
 */
CRYPT_PROVIDER_CERT * WINAPI WTHelperGetProvCertFromChain(
 CRYPT_PROVIDER_SGNR *pSgnr, DWORD idxCert)
{
    CRYPT_PROVIDER_CERT *cert;

    TRACE("(%p %ld)\n", pSgnr, idxCert);

    if (!pSgnr || idxCert >= pSgnr->csCertChain || !pSgnr->pasCertChain)
        return NULL;
    cert = &pSgnr->pasCertChain[idxCert];
    TRACE("returning %p\n", cert);
    return cert;
}

CRYPT_PROVIDER_PRIVDATA *WINAPI WTHelperGetProvPrivateDataFromChain(
 CRYPT_PROVIDER_DATA* pProvData,
 GUID* pgProviderID)
{
    CRYPT_PROVIDER_PRIVDATA *privdata = NULL;
    DWORD i;

    TRACE("(%p, %s)\n", pProvData, debugstr_guid(pgProviderID));

    for (i = 0; i < pProvData->csProvPrivData; i++)
        if (IsEqualGUID(pgProviderID, &pProvData->pasProvPrivData[i].gProviderID))
        {
            privdata = &pProvData->pasProvPrivData[i];
            break;
        }

    return privdata;
}

/***********************************************************************
 *		WTHelperProvDataFromStateData (WINTRUST.@)
 */
CRYPT_PROVIDER_DATA * WINAPI WTHelperProvDataFromStateData(HANDLE hStateData)
{
    TRACE("%p\n", hStateData);
    return hStateData;
}

/***********************************************************************
 *		WTHelperGetFileName(WINTRUST.@)
 */
LPCWSTR WINAPI WTHelperGetFileName(WINTRUST_DATA *data)
{
    TRACE("%p\n",data);
    if (data->dwUnionChoice == WTD_CHOICE_FILE)
        return data->pFile->pcwszFilePath;
    else
        return NULL;
}

/***********************************************************************
 *		WTHelperGetFileHandle(WINTRUST.@)
 */
HANDLE WINAPI WTHelperGetFileHandle(WINTRUST_DATA *data)
{
    TRACE("%p\n",data);
    if (data->dwUnionChoice == WTD_CHOICE_FILE)
        return data->pFile->hFile;
    else
        return INVALID_HANDLE_VALUE;
}

static BOOL WINAPI WINTRUST_enumUsages(PCCRYPT_OID_INFO pInfo, void *pvArg)
{
    PCCRYPT_OID_INFO **usages = pvArg;
    DWORD cUsages;
    BOOL ret;

    if (!*usages)
    {
        cUsages = 0;
        *usages = malloc(2 * sizeof(PCCRYPT_OID_INFO));
    }
    else
    {
        PCCRYPT_OID_INFO *ptr;

        /* Count the existing usages.
         * FIXME: make sure the new usage doesn't duplicate any in the list?
         */
        for (cUsages = 0, ptr = *usages; *ptr; ptr++, cUsages++)
            ;
        *usages = realloc(*usages, (cUsages + 2) * sizeof(PCCRYPT_OID_INFO));
    }
    if (*usages)
    {
        (*usages)[cUsages] = pInfo;
        (*usages)[cUsages + 1] = NULL;
        ret = TRUE;
    }
    else
    {
        SetLastError(ERROR_OUTOFMEMORY);
        ret = FALSE;
    }
    return ret;
}

/***********************************************************************
 *		WTHelperGetKnownUsages(WINTRUST.@)
 *
 * Enumerates the known enhanced key usages as an array of PCCRYPT_OID_INFOs.
 *
 * PARAMS
 *  action      [In]     1 => allocate and return known usages, 2 => free previously
 *                       allocated usages.
 *  usages      [In/Out] If action == 1, *usages is set to an array of
 *                       PCCRYPT_OID_INFO *.  The array is terminated with a NULL
 *                       pointer.
 *                       If action == 2, *usages is freed.
 *
 * RETURNS
 *  TRUE on success, FALSE on failure.
 */
BOOL WINAPI WTHelperGetKnownUsages(DWORD action, PCCRYPT_OID_INFO **usages)
{
    BOOL ret;

    TRACE("(%ld, %p)\n", action, usages);

    if (!usages)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (action == 1)
    {
        *usages = NULL;
        ret = CryptEnumOIDInfo(CRYPT_ENHKEY_USAGE_OID_GROUP_ID, 0, usages,
         WINTRUST_enumUsages);
    }
    else if (action == 2)
    {
        free(*usages);
        *usages = NULL;
        ret = TRUE;
    }
    else
    {
        WARN("unknown action %ld\n", action);
        SetLastError(ERROR_INVALID_PARAMETER);
        ret = FALSE;
    }
    return ret;
}

static const WCHAR Software_Publishing[] = {
 'S','o','f','t','w','a','r','e','\\',
 'M','i','c','r','o','s','o','f','t','\\',
 'W','i','n','d','o','w','s','\\',
 'C','u','r','r','e','n','t','V','e','r','s','i','o','n','\\',
 'W','i','n','t','r','u','s','t','\\',
 'T','r','u','s','t',' ','P','r','o','v','i','d','e','r','s','\\',
 'S','o','f','t','w','a','r','e',' ',
 'P','u','b','l','i','s','h','i','n','g',0 };
static const WCHAR State[] = { 'S','t','a','t','e',0 };

static CRITICAL_SECTION policy_cs;
static CRITICAL_SECTION_DEBUG policy_cs_debug =
{
    0, 0, &policy_cs,
    { &policy_cs_debug.ProcessLocksList, &policy_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": policy_cs") }
};
static CRITICAL_SECTION policy_cs = { &policy_cs_debug, -1, 0, 0, 0, 0 };
static HKEY policy_key;
static HANDLE policy_event;
static DWORD cached_policy_flags;
static BOOL policy_cached;

/***********************************************************************
 *		WintrustGetRegPolicyFlags (WINTRUST.@)
 */
void WINAPI WintrustGetRegPolicyFlags( DWORD* pdwPolicyFlags )
{
    DWORD flags = 0, size;
    BOOL need_set_default = FALSE;
    LONG r, notify_r;
    int attempt;

    TRACE("%p\n", pdwPolicyFlags);

    EnterCriticalSection(&policy_cs);
    if (policy_cached && policy_event && WaitForSingleObject(policy_event, 0) == WAIT_TIMEOUT)
    {
        *pdwPolicyFlags = cached_policy_flags;
        LeaveCriticalSection(&policy_cs);
        return;
    }

    policy_cached = FALSE;
    for (attempt = 0; attempt < 2; attempt++)
    {
        if (!policy_key)
        {
            r = RegCreateKeyExW(HKEY_CURRENT_USER, Software_Publishing, 0, NULL, 0,
             KEY_READ, NULL, &policy_key, NULL);
            if (r)
            {
                policy_key = NULL;
                break;
            }
        }

        if (!policy_event)
            policy_event = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (policy_event)
        {
            ResetEvent(policy_event);
            notify_r = RegNotifyChangeKeyValue(policy_key, FALSE, REG_NOTIFY_CHANGE_LAST_SET,
             policy_event, TRUE);
        }
        else
            notify_r = ERROR_INVALID_HANDLE;

        if (notify_r != ERROR_SUCCESS)
        {
            RegCloseKey(policy_key);
            policy_key = NULL;
            policy_cached = FALSE;
            if (attempt == 0)
                continue;
            r = RegCreateKeyExW(HKEY_CURRENT_USER, Software_Publishing, 0, NULL, 0,
             KEY_READ, NULL, &policy_key, NULL);
            if (r)
            {
                policy_key = NULL;
                break;
            }
        }

        size = sizeof(DWORD);
        r = RegQueryValueExW(policy_key, State, NULL, NULL, (LPBYTE)&flags, &size);
        if (r == ERROR_KEY_DELETED)
        {
            RegCloseKey(policy_key);
            policy_key = NULL;
            policy_cached = FALSE;
            continue;
        }
        if (!r)
        {
            cached_policy_flags = flags;
            if (notify_r == ERROR_SUCCESS)
                policy_cached = TRUE;
            else
            {
                RegCloseKey(policy_key);
                policy_key = NULL;
                policy_cached = FALSE;
            }
        }
        else
        {
            /* Failed to query, create and return default value */
            flags = WTPF_IGNOREREVOCATIONONTS |
             WTPF_OFFLINEOKNBU_COM |
             WTPF_OFFLINEOKNBU_IND |
             WTPF_OFFLINEOK_COM |
             WTPF_OFFLINEOK_IND;
            if (notify_r != ERROR_SUCCESS)
            {
                RegCloseKey(policy_key);
                policy_key = NULL;
            }
            policy_cached = FALSE;
            need_set_default = TRUE;
        }
        break;
    }
    LeaveCriticalSection(&policy_cs);

    if (need_set_default)
        WintrustSetRegPolicyFlags(flags);
    *pdwPolicyFlags = flags;
}

/***********************************************************************
 *		WintrustSetRegPolicyFlags (WINTRUST.@)
 */
BOOL WINAPI WintrustSetRegPolicyFlags( DWORD dwPolicyFlags)
{
    HKEY key;
    LONG r;

    TRACE("%lx\n", dwPolicyFlags);

    r = RegCreateKeyExW(HKEY_CURRENT_USER, Software_Publishing, 0,
     NULL, 0, KEY_WRITE, NULL, &key, NULL);
    if (!r)
    {
        r = RegSetValueExW(key, State, 0, REG_DWORD, (LPBYTE)&dwPolicyFlags,
         sizeof(DWORD));
        RegCloseKey(key);
    }
    if (!r)
    {
        EnterCriticalSection(&policy_cs);
        policy_cached = FALSE;
        LeaveCriticalSection(&policy_cs);
    }
    if (r) SetLastError(r);
    return r == ERROR_SUCCESS;
}

static HCRYPTPROV cached_prov_rsa_full;
static HCRYPTPROV cached_prov_rsa_aes;

HCRYPTPROV WINTRUST_GetDefaultProv(DWORD providerType)
{
    HCRYPTPROV *slot;
    const WCHAR *providerName;
    HCRYPTPROV prov, existing;

    if (providerType == PROV_RSA_AES)
    {
        slot = &cached_prov_rsa_aes;
        providerName = MS_ENH_RSA_AES_PROV_W;
    }
    else if (providerType == PROV_RSA_FULL)
    {
        slot = &cached_prov_rsa_full;
        providerName = MS_DEF_PROV_W;
    }
    else
        return 0;

    prov = (HCRYPTPROV)InterlockedCompareExchangePointer((void **)slot, NULL, NULL);
    if (prov)
        return prov;

    if (!CryptAcquireContextW(&prov, NULL, providerName, providerType, CRYPT_VERIFYCONTEXT))
        return 0;

    existing = (HCRYPTPROV)InterlockedCompareExchangePointer((void **)slot, (void *)prov, NULL);
    if (existing)
    {
        CryptReleaseContext(prov, 0);
        return existing;
    }
    return prov;
}

/* Utility functions */

BOOL WINAPI WINTRUST_AddStore(CRYPT_PROVIDER_DATA *data, HCERTSTORE store)
{
    BOOL ret = FALSE;

    TRACE("(%p, %p)\n", data, store);

    data->pahStores = realloc(data->pahStores, (data->chStores + 1) * sizeof(HCERTSTORE));
    if (data->pahStores)
    {
        data->pahStores[data->chStores++] = CertDuplicateStore(store);
        ret = TRUE;
    }
    else
        SetLastError(ERROR_OUTOFMEMORY);
    return ret;
}

BOOL WINAPI WINTRUST_AddSgnr(CRYPT_PROVIDER_DATA *data,
 BOOL fCounterSigner, DWORD idxSigner, CRYPT_PROVIDER_SGNR *sgnr)
{
    BOOL ret = FALSE;

    TRACE("(%p, %d, %ld, %p)\n", data, fCounterSigner, idxSigner, sgnr);

    if (sgnr->cbStruct > sizeof(CRYPT_PROVIDER_SGNR))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (fCounterSigner)
    {
        FIXME("unimplemented for counter signers\n");
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    data->pasSigners = realloc(data->pasSigners,
     (data->csSigners + 1) * sizeof(CRYPT_PROVIDER_SGNR));
    if (data->pasSigners)
    {
        if (idxSigner < data->csSigners)
            memmove(&data->pasSigners[idxSigner],
             &data->pasSigners[idxSigner + 1],
             (data->csSigners - idxSigner) * sizeof(CRYPT_PROVIDER_SGNR));
        ret = TRUE;
        if (sgnr->cbStruct == sizeof(CRYPT_PROVIDER_SGNR))
        {
            /* The PSDK says psSigner should be allocated using pfnAlloc, but
             * it doesn't say anything about ownership.  Since callers are
             * internal, assume ownership is passed, and just store the
             * pointer.
             */
            memcpy(&data->pasSigners[idxSigner], sgnr,
             sizeof(CRYPT_PROVIDER_SGNR));
        }
        else
            memset(&data->pasSigners[idxSigner], 0,
             sizeof(CRYPT_PROVIDER_SGNR));
        data->csSigners++;
    }
    else
        SetLastError(ERROR_OUTOFMEMORY);
    return ret;
}

BOOL WINAPI WINTRUST_AddCert(CRYPT_PROVIDER_DATA *data, DWORD idxSigner,
 BOOL fCounterSigner, DWORD idxCounterSigner, PCCERT_CONTEXT pCert2Add)
{
    BOOL ret = FALSE;

    TRACE("(%p, %ld, %d, %ld, %p)\n", data, idxSigner, fCounterSigner,
     idxSigner, pCert2Add);

    if (fCounterSigner)
    {
        FIXME("unimplemented for counter signers\n");
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    data->pasSigners[idxSigner].pasCertChain =
     realloc(data->pasSigners[idxSigner].pasCertChain,
     (data->pasSigners[idxSigner].csCertChain + 1) *
     sizeof(CRYPT_PROVIDER_CERT));
    if (data->pasSigners[idxSigner].pasCertChain)
    {
        CRYPT_PROVIDER_CERT *cert = &data->pasSigners[idxSigner].pasCertChain[
         data->pasSigners[idxSigner].csCertChain];

        memset(cert, 0, sizeof(*cert));
        cert->cbStruct = sizeof(CRYPT_PROVIDER_CERT);
        cert->pCert = CertDuplicateCertificateContext(pCert2Add);
        data->pasSigners[idxSigner].csCertChain++;
        ret = TRUE;
    }
    else
        SetLastError(ERROR_OUTOFMEMORY);
    return ret;
}

BOOL WINAPI WINTRUST_AddPrivData(CRYPT_PROVIDER_DATA *data,
 CRYPT_PROVIDER_PRIVDATA *pPrivData2Add)
{
    BOOL ret = FALSE;

    TRACE("(%p, %p)\n", data, pPrivData2Add);

    if (pPrivData2Add->cbStruct > sizeof(CRYPT_PROVIDER_PRIVDATA))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        WARN("invalid struct size\n");
        return FALSE;
    }
    data->pasProvPrivData = realloc(data->pasProvPrivData,
     (data->csProvPrivData + 1) * sizeof(*data->pasProvPrivData));
    if (data->pasProvPrivData)
    {
        DWORD i;

        for (i = 0; i < data->csProvPrivData; i++)
            if (IsEqualGUID(&pPrivData2Add->gProviderID, &data->pasProvPrivData[i]))
                break;

        data->pasProvPrivData[i] = *pPrivData2Add;
        if (i == data->csProvPrivData)
            data->csProvPrivData++;
    }
    else
        SetLastError(ERROR_OUTOFMEMORY);
    return ret;
}

/***********************************************************************
 *		OpenPersonalTrustDBDialog (WINTRUST.@)
 *
 * Opens the certificate manager dialog, showing only the stores that
 * contain trusted software publishers.
 *
 * PARAMS
 *  hwnd [I] handle of parent window
 *
 * RETURNS
 *  TRUE if the dialog could be opened, FALSE if not.
 */
BOOL WINAPI OpenPersonalTrustDBDialog(HWND hwnd)
{
    CRYPTUI_CERT_MGR_STRUCT uiCertMgr;

    uiCertMgr.dwSize = sizeof(uiCertMgr);
    uiCertMgr.hwndParent = hwnd;
    uiCertMgr.dwFlags = CRYPTUI_CERT_MGR_PUBLISHER_TAB;
    uiCertMgr.pwszTitle = NULL;
    uiCertMgr.pszInitUsageOID = NULL;
    return CryptUIDlgCertMgr(&uiCertMgr);
}

/***********************************************************************
 *		WTHelperCertCheckValidSignature
 */
HRESULT WINAPI WTHelperCertCheckValidSignature(CRYPT_PROVIDER_DATA *pProvData)
{
    FIXME("Stub\n");
    return S_OK;
}

/***********************************************************************
 *              IsCatalogFile
 */
BOOL WINAPI IsCatalogFile(HANDLE hFile, WCHAR *pwszFileName)
{
    static const GUID catGUID = { 0xDE351A43, 0x8E59, 0x11D0, { 0x8C,0x47,0x00,0xC0,0x4F,0xC2,0x95,0xEE }};
    GUID guid;

    TRACE("(%p, %s)\n", hFile, debugstr_w(pwszFileName));

    if (!CryptSIPRetrieveSubjectGuid(pwszFileName, hFile, &guid))
        return FALSE;
    return IsEqualGUID(&guid, &catGUID);
}

/***********************************************************************
 *              FindCertsByIssuer
 */
HRESULT WINAPI FindCertsByIssuer(PCERT_CHAIN pCertChains, DWORD *pcbCertChains,
 DWORD *pcCertChains, BYTE* pbEncodedIssuerName, DWORD cbEncodedIssuerName,
 LPCWSTR pwszPurpose, DWORD dwKeySpec)
{
    FIXME("(%p, %p, %p, %p, %ld, %s, %ld): stub\n", pCertChains, pcbCertChains,
     pcCertChains, pbEncodedIssuerName, cbEncodedIssuerName,
     debugstr_w(pwszPurpose), dwKeySpec);
    return E_FAIL;
}

static BOOL default_include_pe_page_hashes;

/***********************************************************************
 *              WintrustSetDefaultIncludePEPageHashes (WINTRUST.@)
 */
void WINAPI WintrustSetDefaultIncludePEPageHashes(BOOL include)
{
    TRACE("(%d)\n", include);
    default_include_pe_page_hashes = include;
}

/***********************************************************************
 *              WTHelperCertIsSelfSigned (WINTRUST.@)
 */
BOOL WINAPI WTHelperCertIsSelfSigned(DWORD encoding, CERT_INFO *cert)
{
    TRACE("(%#lx, %p)\n", encoding, cert);

    if (!cert)
        return FALSE;

    return CertCompareCertificateName(encoding, &cert->Issuer, &cert->Subject);
}

/***********************************************************************
 *              AddPersonalTrustDBPages (WINTRUST.@)
 */
BOOL WINAPI AddPersonalTrustDBPages(LPVOID lpvObj, DWORD dwFlags, LPVOID lpvReserved)
{
    TRACE("(%p, %#lx, %p)\n", lpvObj, dwFlags, lpvReserved);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/***********************************************************************
 *              OpenPersonalTrustDBDialogEx (WINTRUST.@)
 */
BOOL WINAPI OpenPersonalTrustDBDialogEx(HWND hwndParent, DWORD dwFlags, PVOID *pvReserved)
{
    CRYPTUI_CERT_MGR_STRUCT uiCertMgr;

    TRACE("(%p, %#lx, %p)\n", hwndParent, dwFlags, pvReserved);

    if (dwFlags & WT_TRUSTDBDIALOG_NOUI_FLAG)
        return TRUE;

    memset(&uiCertMgr, 0, sizeof(uiCertMgr));
    uiCertMgr.dwSize = sizeof(uiCertMgr);
    uiCertMgr.hwndParent = hwndParent;
    if (dwFlags & WT_TRUSTDBDIALOG_ONLY_PUB_TAB_FLAG)
        uiCertMgr.dwFlags = CRYPTUI_CERT_MGR_PUBLISHER_TAB;
    return CryptUIDlgCertMgr(&uiCertMgr);
}

/***********************************************************************
 *              SetMessageDigestInfo (WINTRUST.@)
 */
HRESULT WINAPI SetMessageDigestInfo(void)
{
    TRACE("()\n");
    return E_NOTIMPL;
}

/***********************************************************************
 *              TrustDecode (WINTRUST.@)
 */
BOOL WINAPI TrustDecode(DWORD dwTrustType, BYTE **ppbDecoded, DWORD *pcbDecoded,
                        DWORD cbHint, DWORD dwEncoding, LPCSTR lpszStructType,
                        const BYTE *pbEncoded, DWORD cbEncoded, DWORD dwFlags)
{
    DWORD size = 0;
    BYTE *buf;

    TRACE("(%#lx, %p, %p, %lu, %#lx, %s, %p, %lu, %#lx)\n",
          dwTrustType, ppbDecoded, pcbDecoded, cbHint, dwEncoding,
          debugstr_a(lpszStructType), pbEncoded, cbEncoded, dwFlags);

    if (!ppbDecoded || !pcbDecoded || !pbEncoded)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *ppbDecoded = NULL;
    *pcbDecoded = 0;

    if (cbHint)
    {
        buf = malloc(cbHint);
        if (!buf)
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        size = cbHint;
        if (CryptDecodeObject(dwEncoding, lpszStructType, pbEncoded, cbEncoded,
                              dwFlags, buf, &size))
        {
            *ppbDecoded = buf;
            *pcbDecoded = size;
            return TRUE;
        }
        free(buf);
        if (GetLastError() != ERROR_MORE_DATA)
            return FALSE;
    }
    else if (!CryptDecodeObject(dwEncoding, lpszStructType, pbEncoded, cbEncoded,
                                dwFlags, NULL, &size))
        return FALSE;

    if (!(buf = malloc(size)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (!CryptDecodeObject(dwEncoding, lpszStructType, pbEncoded, cbEncoded,
                           dwFlags, buf, &size))
    {
        free(buf);
        return FALSE;
    }

    *ppbDecoded = buf;
    *pcbDecoded = size;
    return TRUE;
}

/***********************************************************************
 *              TrustFreeDecode (WINTRUST.@)
 */
BOOL WINAPI TrustFreeDecode(DWORD dwTrustType, BYTE **ppbDecoded)
{
    TRACE("(%#lx, %p)\n", dwTrustType, ppbDecoded);

    if (ppbDecoded && *ppbDecoded)
    {
        free(*ppbDecoded);
        *ppbDecoded = NULL;
    }
    return TRUE;
}

/***********************************************************************
 *              TrustOpenStores (WINTRUST.@)
 */
BOOL WINAPI TrustOpenStores(HCRYPTPROV hProv, DWORD *pchStores,
                            HCERTSTORE *pahStores, DWORD dwFlags)
{
    static const WCHAR * const store_names[] = { L"Root", L"Trust", L"CA", L"MY" };
    DWORD count = 0, i;

    TRACE("(%Ix, %p, %p, %#lx)\n", hProv, pchStores, pahStores, dwFlags);

    if (!pchStores || dwFlags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!pahStores)
    {
        *pchStores = ARRAY_SIZE(store_names);
        return TRUE;
    }

    if (*pchStores < ARRAY_SIZE(store_names))
    {
        *pchStores = ARRAY_SIZE(store_names);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    for (i = 0; i < ARRAY_SIZE(store_names); i++)
    {
        HCERTSTORE store = CertOpenSystemStoreW(hProv, store_names[i]);
        if (store)
            pahStores[count++] = store;
    }

    *pchStores = count;
    return count > 0;
}

/***********************************************************************
 *              WTHelperOpenKnownStores (WINTRUST.@)
 */
BOOL WINAPI WTHelperOpenKnownStores(CRYPT_PROVIDER_DATA *pProvData)
{
    HCERTSTORE stores[4];
    DWORD count = ARRAY_SIZE(stores), i;

    TRACE("(%p)\n", pProvData);

    if (!pProvData || !pProvData->psPfns || !pProvData->psPfns->pfnAddStore2Chain)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!TrustOpenStores(pProvData->hProv, &count, stores, 0))
        return FALSE;

    for (i = 0; i < count; i++)
    {
        pProvData->psPfns->pfnAddStore2Chain(pProvData, stores[i]);
        CertCloseStore(stores[i], 0);
    }

    return TRUE;
}

/***********************************************************************
 *              TrustFindIssuerCertificate (WINTRUST.@)
 */
PCCERT_CONTEXT WINAPI TrustFindIssuerCertificate(
    PCCERT_CONTEXT pChildContext, DWORD chStores, HCERTSTORE *pahStores,
    FILETIME *psftVerifyAsOf, DWORD dwEncoding, DWORD *pdwConfidence,
    DWORD *pdwError, DWORD dwFlags)
{
    PCCERT_CONTEXT issuer = NULL;
    DWORD i, confidence = 0, err = 0;

    TRACE("(%p, %lu, %p, %p, %#lx, %p, %p, %#lx)\n", pChildContext, chStores,
          pahStores, psftVerifyAsOf, dwEncoding, pdwConfidence, pdwError, dwFlags);

    if (!pChildContext || (chStores && !pahStores))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    for (i = 0; i < chStores; i++)
    {
        DWORD check_flags = CERT_STORE_SIGNATURE_FLAG | CERT_STORE_TIME_VALIDITY_FLAG;
        if (!pahStores[i])
            continue;
        issuer = CertGetIssuerCertificateFromStore(pahStores[i], pChildContext,
                                                   NULL, &check_flags);
        if (issuer)
        {
            if (!(check_flags & CERT_STORE_SIGNATURE_FLAG))
                confidence |= CERT_CONFIDENCE_SIG;
            if (!(check_flags & CERT_STORE_TIME_VALIDITY_FLAG))
                confidence |= CERT_CONFIDENCE_TIME;
            if (psftVerifyAsOf && !CertVerifyTimeValidity(psftVerifyAsOf, issuer->pCertInfo))
                confidence |= CERT_CONFIDENCE_TIMENEST;
            break;
        }
    }

    if (!issuer)
        err = CERT_E_CHAINING;
    if (pdwConfidence)
        *pdwConfidence = confidence;
    if (pdwError)
        *pdwError = err;
    return issuer;
}

/***********************************************************************
 *              WTHelperCertFindIssuerCertificate (WINTRUST.@)
 */
PCCERT_CONTEXT WINAPI WTHelperCertFindIssuerCertificate(
    PCCERT_CONTEXT pChildContext, DWORD chStores, HCERTSTORE *pahStores,
    FILETIME *psftVerifyAsOf, DWORD dwEncoding, DWORD *pdwConfidence,
    DWORD *pdwError)
{
    TRACE("(%p, %lu, %p, %p, %#lx, %p, %p)\n", pChildContext, chStores,
          pahStores, psftVerifyAsOf, dwEncoding, pdwConfidence, pdwError);
    return TrustFindIssuerCertificate(pChildContext, chStores, pahStores,
                                      psftVerifyAsOf, dwEncoding, pdwConfidence,
                                      pdwError, 0);
}

/***********************************************************************
 *              WTHelperCheckCertUsage (WINTRUST.@)
 */
BOOL WINAPI WTHelperCheckCertUsage(PCCERT_CONTEXT pCertContext, LPCSTR pszOID)
{
    CERT_ENHKEY_USAGE *usage;
    DWORD size = 0, i;
    BOOL ret = FALSE;

    TRACE("(%p, %s)\n", pCertContext, debugstr_a(pszOID));

    if (!pCertContext || !pszOID)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!CertGetEnhancedKeyUsage(pCertContext, CERT_FIND_EXT_ONLY_ENHKEY_USAGE_FLAG,
                                 NULL, &size))
    {
        if (GetLastError() == CRYPT_E_NOT_FOUND)
            return TRUE;
        return FALSE;
    }

    if (!size)
        return TRUE;

    usage = malloc(size);
    if (!usage)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (CertGetEnhancedKeyUsage(pCertContext, CERT_FIND_EXT_ONLY_ENHKEY_USAGE_FLAG,
                                usage, &size))
    {
        if (!usage->cUsageIdentifier)
            ret = TRUE;
        else
        {
            for (i = 0; i < usage->cUsageIdentifier; i++)
            {
                if (!strcmp(usage->rgpszUsageIdentifier[i], pszOID))
                {
                    ret = TRUE;
                    break;
                }
            }
        }
    }

    free(usage);
    return ret;
}

/***********************************************************************
 *              WTHelperGetAgencyInfo (WINTRUST.@)
 */
BOOL WINAPI WTHelperGetAgencyInfo(PCCERT_CONTEXT pCert, DWORD *pcbAgencyInfo,
                                  SPC_SP_AGENCY_INFO *pAgencyInfo)
{
    PCERT_EXTENSION ext;

    TRACE("(%p, %p, %p)\n", pCert, pcbAgencyInfo, pAgencyInfo);

    if (!pCert || !pcbAgencyInfo || !pCert->pCertInfo)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    ext = CertFindExtension(SPC_SP_AGENCY_INFO_OBJID, pCert->pCertInfo->cExtension,
                            pCert->pCertInfo->rgExtension);
    if (!ext)
    {
        SetLastError(CRYPT_E_NOT_FOUND);
        return FALSE;
    }

    return CryptDecodeObject(pCert->dwCertEncodingType, SPC_SP_AGENCY_INFO_STRUCT,
                             ext->Value.pbData, ext->Value.cbData, 0,
                             pAgencyInfo, pcbAgencyInfo);
}

/***********************************************************************
 *              WTHelperIsInRootStore (WINTRUST.@)
 */
BOOL WINAPI WTHelperIsInRootStore(CRYPT_PROVIDER_DATA *pProvData,
                                  PCCERT_CONTEXT pCertContext)
{
    PCCERT_CONTEXT found;

    TRACE("(%p, %p)\n", pProvData, pCertContext);

    if (!pProvData || !pCertContext || !pProvData->chStores || !pProvData->pahStores)
        return FALSE;

    if (pCertContext->hCertStore == pProvData->pahStores[0])
        return TRUE;

    found = CertFindCertificateInStore(pProvData->pahStores[0],
                                       pCertContext->dwCertEncodingType, 0,
                                       CERT_FIND_EXISTING, pCertContext, NULL);
    if (found)
    {
        CertFreeCertificateContext(found);
        return TRUE;
    }

    return FALSE;
}

/***********************************************************************
 *              WTHelperGetFileHash (WINTRUST.@)
 */
HRESULT WINAPI WTHelperGetFileHash(LPCWSTR pwszFilename, DWORD dwFlags,
                                   PVOID pvReserved, BYTE *pbFileHash,
                                   DWORD *pcbFileHash, ALG_ID *pHashAlgid)
{
    HCATADMIN admin = NULL;
    HANDLE file;
    DWORD hash_len;
    HRESULT hr = S_OK;

    TRACE("(%s, %#lx, %p, %p, %p, %p)\n", debugstr_w(pwszFilename),
          dwFlags, pvReserved, pbFileHash, pcbFileHash, pHashAlgid);

    if (!pwszFilename || !pcbFileHash)
        return E_INVALIDARG;

    file = CreateFileW(pwszFilename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!CryptCATAdminAcquireContext2(&admin, NULL, L"SHA256", NULL, 0))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        CloseHandle(file);
        return hr;
    }

    hash_len = *pcbFileHash;
    if (!CryptCATAdminCalcHashFromFileHandle2(admin, file, &hash_len, pbFileHash, 0))
    {
        DWORD err = GetLastError();
        *pcbFileHash = hash_len;
        hr = HRESULT_FROM_WIN32(err);
    }
    else
    {
        *pcbFileHash = hash_len;
        if (pHashAlgid)
            *pHashAlgid = CALG_SHA_256;
    }

    CryptCATAdminReleaseContext(admin, 0);
    CloseHandle(file);
    return hr;
}

#ifndef CERT_CHAIN_POLICY_MICROSOFT_ROOT
#define CERT_CHAIN_POLICY_MICROSOFT_ROOT ((LPCSTR)7)
#endif
#ifndef MICROSOFT_ROOT_CERT_CHAIN_POLICY_ENABLE_TEST_ROOT_FLAG
#define MICROSOFT_ROOT_CERT_CHAIN_POLICY_ENABLE_TEST_ROOT_FLAG 0x00010000
#endif

/***********************************************************************
 *              WTHelperIsChainedToMicrosoft (WINTRUST.@)
 */
BOOL WINAPI WTHelperIsChainedToMicrosoft(PCCERT_CONTEXT pCertContext,
                                         HCERTSTORE hAdditionalStore,
                                         BOOL fIncludeTestRoots)
{
    CERT_CHAIN_PARA chain_para;
    PCCERT_CHAIN_CONTEXT chain = NULL;
    CERT_CHAIN_POLICY_PARA policy_para;
    CERT_CHAIN_POLICY_STATUS policy_status;
    BOOL ret = FALSE;

    TRACE("(%p, %p, %d)\n", pCertContext, hAdditionalStore, fIncludeTestRoots);

    if (!pCertContext)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    memset(&chain_para, 0, sizeof(chain_para));
    chain_para.cbSize = sizeof(chain_para);

    if (!CertGetCertificateChain(NULL, pCertContext, NULL, hAdditionalStore,
                                 &chain_para, 0, NULL, &chain))
        return FALSE;

    memset(&policy_para, 0, sizeof(policy_para));
    policy_para.cbSize = sizeof(policy_para);
    if (fIncludeTestRoots)
        policy_para.dwFlags = MICROSOFT_ROOT_CERT_CHAIN_POLICY_ENABLE_TEST_ROOT_FLAG;

    memset(&policy_status, 0, sizeof(policy_status));
    policy_status.cbSize = sizeof(policy_status);

    if (CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_MICROSOFT_ROOT,
                                         chain, &policy_para, &policy_status))
        ret = (policy_status.dwError == ERROR_SUCCESS);

    CertFreeCertificateChain(chain);
    return ret;
}

/***********************************************************************
 *              WTHelperIsChainedToMicrosoftFromStateData (WINTRUST.@)
 */
BOOL WINAPI WTHelperIsChainedToMicrosoftFromStateData(HANDLE hStateData,
                                                      BOOL fIncludeTestRoots)
{
    CRYPT_PROVIDER_DATA *prov_data;
    CRYPT_PROVIDER_SGNR *sgnr;
    CRYPT_PROVIDER_CERT *cert;
    HCERTSTORE store = NULL;

    TRACE("(%p, %d)\n", hStateData, fIncludeTestRoots);

    if (!hStateData)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    prov_data = WTHelperProvDataFromStateData(hStateData);
    if (!prov_data)
        return FALSE;

    sgnr = WTHelperGetProvSignerFromChain(prov_data, 0, FALSE, 0);
    if (!sgnr)
        return FALSE;

    cert = WTHelperGetProvCertFromChain(sgnr, 0);
    if (!cert || !cert->pCert)
        return FALSE;

    if (prov_data->chStores && prov_data->pahStores)
        store = prov_data->pahStores[0];

    return WTHelperIsChainedToMicrosoft(cert->pCert, store, fIncludeTestRoots);
}
