/*
 * Clean-room Crypt32 extended, key-identifier, PKCS#8, chain selection,
 * SmartCard store, and internal certificate helpers.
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winver.h"
#include "wincrypt.h"
#include "bcrypt.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypt);

/* =========================================================================
 * Key Identifier Property Store
 * ========================================================================= */

struct keyid_prop
{
    struct list entry;
    DWORD prop_id;
    BYTE *data;
    DWORD data_len;
};

struct keyid_record
{
    struct list entry;
    BYTE *key_id;
    DWORD key_id_len;
    DWORD flags;
    struct list props;
};

static CRITICAL_SECTION keyid_cs;
static CRITICAL_SECTION_DEBUG keyid_cs_debug =
{
    0, 0, &keyid_cs,
    { &keyid_cs_debug.ProcessLocksList, &keyid_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": keyid_cs") }
};
static CRITICAL_SECTION keyid_cs = { &keyid_cs_debug, -1, 0, 0, 0, 0 };
static struct list keyid_records = LIST_INIT(keyid_records);

static struct keyid_record *find_keyid_record(const CRYPT_HASH_BLOB *id, DWORD flags)
{
    struct keyid_record *rec;
    DWORD loc = flags & CRYPT_KEYID_MACHINE_FLAG;

    LIST_FOR_EACH_ENTRY(rec, &keyid_records, struct keyid_record, entry)
    {
        if ((rec->flags & CRYPT_KEYID_MACHINE_FLAG) == loc &&
            rec->key_id_len == id->cbData &&
            !memcmp(rec->key_id, id->pbData, id->cbData))
            return rec;
    }
    return NULL;
}

static struct keyid_prop *find_keyid_prop(struct keyid_record *rec, DWORD prop_id)
{
    struct keyid_prop *prop;

    LIST_FOR_EACH_ENTRY(prop, &rec->props, struct keyid_prop, entry)
    {
        if (prop->prop_id == prop_id)
            return prop;
    }
    return NULL;
}

BOOL WINAPI CryptSetKeyIdentifierProperty(const CRYPT_HASH_BLOB *pKeyIdentifier, DWORD dwPropId,
                                          DWORD dwFlags, LPCWSTR pwszComputerName, void *pvReserved,
                                          const void *pvData)
{
    struct keyid_record *rec;
    struct keyid_prop *prop;
    const BYTE *src = NULL;
    DWORD src_len = 0;

    TRACE("(%p, %#lx, %#lx, %s, %p, %p)\n", pKeyIdentifier, dwPropId, dwFlags,
          debugstr_w(pwszComputerName), pvReserved, pvData);

    if (!pKeyIdentifier || !pKeyIdentifier->cbData || !pKeyIdentifier->pbData || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (dwFlags & CRYPT_KEYID_DELETE_FLAG)
    {
        EnterCriticalSection(&keyid_cs);
        rec = find_keyid_record(pKeyIdentifier, dwFlags);
        if (rec)
        {
            struct keyid_prop *p, *next;
            list_remove(&rec->entry);
            LIST_FOR_EACH_ENTRY_SAFE(p, next, &rec->props, struct keyid_prop, entry)
            {
                list_remove(&p->entry);
                CryptMemFree(p->data);
                CryptMemFree(p);
            }
            CryptMemFree(rec->key_id);
            CryptMemFree(rec);
        }
        LeaveCriticalSection(&keyid_cs);
        return TRUE;
    }

    if (pvData)
    {
        const CRYPT_DATA_BLOB *blob = pvData;
        if (dwPropId == CERT_KEY_PROV_INFO_PROP_ID)
        {
            src = pvData;
            src_len = sizeof(CRYPT_KEY_PROV_INFO);
        }
        else
        {
            src = blob->pbData;
            src_len = blob->cbData;
        }
    }

    EnterCriticalSection(&keyid_cs);
    rec = find_keyid_record(pKeyIdentifier, dwFlags);
    if (!pvData)
    {
        if (rec && (prop = find_keyid_prop(rec, dwPropId)))
        {
            list_remove(&prop->entry);
            CryptMemFree(prop->data);
            CryptMemFree(prop);
        }
        LeaveCriticalSection(&keyid_cs);
        return TRUE;
    }

    if (!rec)
    {
        rec = CryptMemAlloc(sizeof(*rec));
        if (!rec)
        {
            LeaveCriticalSection(&keyid_cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        rec->key_id = CryptMemAlloc(pKeyIdentifier->cbData);
        if (!rec->key_id)
        {
            CryptMemFree(rec);
            LeaveCriticalSection(&keyid_cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        memcpy(rec->key_id, pKeyIdentifier->pbData, pKeyIdentifier->cbData);
        rec->key_id_len = pKeyIdentifier->cbData;
        rec->flags = dwFlags & CRYPT_KEYID_MACHINE_FLAG;
        list_init(&rec->props);
        list_add_tail(&keyid_records, &rec->entry);
    }

    prop = find_keyid_prop(rec, dwPropId);
    if (!prop)
    {
        prop = CryptMemAlloc(sizeof(*prop));
        if (!prop)
        {
            LeaveCriticalSection(&keyid_cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        prop->prop_id = dwPropId;
        prop->data = NULL;
        prop->data_len = 0;
        list_add_tail(&rec->props, &prop->entry);
    }

    CryptMemFree(prop->data);
    prop->data = NULL;
    prop->data_len = 0;
    if (src_len && src)
    {
        prop->data = CryptMemAlloc(src_len);
        if (!prop->data)
        {
            LeaveCriticalSection(&keyid_cs);
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        memcpy(prop->data, src, src_len);
        prop->data_len = src_len;
    }

    LeaveCriticalSection(&keyid_cs);
    return TRUE;
}

BOOL WINAPI CryptGetKeyIdentifierProperty(const CRYPT_HASH_BLOB *pKeyIdentifier, DWORD dwPropId,
                                          DWORD dwFlags, LPCWSTR pwszComputerName, void *pvReserved,
                                          void *pvData, DWORD *pcbData)
{
    struct keyid_record *rec;
    struct keyid_prop *prop;
    BOOL ret = FALSE;

    TRACE("(%p, %#lx, %#lx, %s, %p, %p, %p)\n", pKeyIdentifier, dwPropId, dwFlags,
          debugstr_w(pwszComputerName), pvReserved, pvData, pcbData);

    if (!pKeyIdentifier || !pKeyIdentifier->cbData || !pKeyIdentifier->pbData || !pcbData || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    EnterCriticalSection(&keyid_cs);
    rec = find_keyid_record(pKeyIdentifier, dwFlags);
    if (rec && (prop = find_keyid_prop(rec, dwPropId)))
    {
        if (!pvData)
        {
            *pcbData = prop->data_len;
            ret = TRUE;
        }
        else if (*pcbData < prop->data_len)
        {
            *pcbData = prop->data_len;
            SetLastError(ERROR_MORE_DATA);
        }
        else
        {
            if (prop->data_len)
                memcpy(pvData, prop->data, prop->data_len);
            *pcbData = prop->data_len;
            ret = TRUE;
        }
    }
    else
        SetLastError(CRYPT_E_NOT_FOUND);
    LeaveCriticalSection(&keyid_cs);
    return ret;
}

BOOL WINAPI CryptEnumKeyIdentifierProperties(const CRYPT_HASH_BLOB *pKeyIdentifier, DWORD dwPropId,
                                             DWORD dwFlags, LPCWSTR pwszComputerName,
                                             void *pvReserved, void *pvArg,
                                             PFN_CRYPT_ENUM_KEYID_PROP pfnEnum)
{
    struct keyid_record *rec;
    DWORD loc = dwFlags & CRYPT_KEYID_MACHINE_FLAG;
    BOOL ret = TRUE;

    TRACE("(%p, %#lx, %#lx, %s, %p, %p, %p)\n", pKeyIdentifier, dwPropId, dwFlags,
          debugstr_w(pwszComputerName), pvReserved, pvArg, pfnEnum);

    if (!pfnEnum || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    EnterCriticalSection(&keyid_cs);
    LIST_FOR_EACH_ENTRY(rec, &keyid_records, struct keyid_record, entry)
    {
        CRYPT_HASH_BLOB id_blob;
        DWORD count = 0, i = 0;
        DWORD *prop_ids = NULL, *prop_lens = NULL;
        void **prop_vals = NULL;
        struct keyid_prop *prop;

        if ((rec->flags & CRYPT_KEYID_MACHINE_FLAG) != loc)
            continue;
        if (pKeyIdentifier && (rec->key_id_len != pKeyIdentifier->cbData ||
                               memcmp(rec->key_id, pKeyIdentifier->pbData, rec->key_id_len)))
            continue;

        LIST_FOR_EACH_ENTRY(prop, &rec->props, struct keyid_prop, entry)
        {
            if (!dwPropId || prop->prop_id == dwPropId)
                count++;
        }
        if (!count)
            continue;

        prop_ids = CryptMemAlloc(count * sizeof(DWORD));
        prop_lens = CryptMemAlloc(count * sizeof(DWORD));
        prop_vals = CryptMemAlloc(count * sizeof(void *));
        if (!prop_ids || !prop_lens || !prop_vals)
        {
            CryptMemFree(prop_ids);
            CryptMemFree(prop_lens);
            CryptMemFree(prop_vals);
            SetLastError(ERROR_OUTOFMEMORY);
            ret = FALSE;
            break;
        }

        LIST_FOR_EACH_ENTRY(prop, &rec->props, struct keyid_prop, entry)
        {
            if (!dwPropId || prop->prop_id == dwPropId)
            {
                prop_ids[i] = prop->prop_id;
                prop_vals[i] = prop->data;
                prop_lens[i] = prop->data_len;
                i++;
            }
        }

        id_blob.cbData = rec->key_id_len;
        id_blob.pbData = rec->key_id;
        ret = pfnEnum(&id_blob, dwFlags, NULL, pvArg, count, prop_ids, prop_vals, prop_lens);

        CryptMemFree(prop_ids);
        CryptMemFree(prop_lens);
        CryptMemFree(prop_vals);
        if (!ret)
            break;
    }
    LeaveCriticalSection(&keyid_cs);
    return ret;
}

BOOL WINAPI CryptCreateKeyIdentifierFromCSP(DWORD dwCertEncodingType, LPCSTR pszPubKeyOID,
                                            const PUBLICKEYSTRUC *pPubKeyStruc, DWORD cbPubKeyStruc,
                                            DWORD dwFlags, void *pvReserved, BYTE *pbHash,
                                            DWORD *pcbHash)
{
    BYTE *encoded = NULL;
    DWORD encoded_len = 0;
    CERT_PUBLIC_KEY_INFO pub_info;
    BOOL ret;

    TRACE("(%#lx, %s, %p, %lu, %#lx, %p, %p, %p)\n", dwCertEncodingType, debugstr_a(pszPubKeyOID),
          pPubKeyStruc, cbPubKeyStruc, dwFlags, pvReserved, pbHash, pcbHash);

    if (!pPubKeyStruc || !cbPubKeyStruc || !pcbHash || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!pszPubKeyOID)
        pszPubKeyOID = szOID_RSA_RSA;

    if (!CryptEncodeObjectEx(dwCertEncodingType ? dwCertEncodingType : X509_ASN_ENCODING,
                             RSA_CSP_PUBLICKEYBLOB, pPubKeyStruc, CRYPT_ENCODE_ALLOC_FLAG,
                             NULL, &encoded, &encoded_len))
    {
        /* Fallback: hash the public key structure directly with SHA-1 */
        return CryptHashCertificate(0, CALG_SHA1, 0, (const BYTE *)pPubKeyStruc, cbPubKeyStruc,
                                    pbHash, pcbHash);
    }

    memset(&pub_info, 0, sizeof(pub_info));
    pub_info.Algorithm.pszObjId = (LPSTR)pszPubKeyOID;
    pub_info.PublicKey.pbData = encoded;
    pub_info.PublicKey.cbData = encoded_len;
    pub_info.PublicKey.cUnusedBits = 0;

    ret = CryptHashPublicKeyInfo(0, CALG_SHA1, 0, dwCertEncodingType ? dwCertEncodingType : X509_ASN_ENCODING,
                                 &pub_info, pbHash, pcbHash);
    LocalFree(encoded);
    return ret;
}

/* =========================================================================
 * BCrypt Public Key Info Export
 * ========================================================================= */

BOOL WINAPI CryptExportPublicKeyInfoFromBCryptKeyHandle(void *hBCryptKey, DWORD dwCertEncodingType,
                                                        LPSTR pszPublicKeyObjId, DWORD dwFlags,
                                                        void *pvAuxInfo, PCERT_PUBLIC_KEY_INFO pInfo,
                                                        DWORD *pcbInfo)
{
    BCRYPT_KEY_HANDLE key = hBCryptKey;
    NTSTATUS status;
    ULONG blob_len = 0;
    BYTE *blob = NULL;
    const char *oid = pszPublicKeyObjId;
    DWORD needed, oid_len;

    TRACE("(%p, %#lx, %s, %#lx, %p, %p, %p)\n", hBCryptKey, dwCertEncodingType,
          debugstr_a(pszPublicKeyObjId), dwFlags, pvAuxInfo, pInfo, pcbInfo);

    if (!key || !pcbInfo)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    status = BCryptExportKey(key, NULL, BCRYPT_RSAPUBLIC_BLOB, NULL, 0, &blob_len, 0);
    if (status == STATUS_SUCCESS)
    {
        if (!oid) oid = szOID_RSA_RSA;
        blob = CryptMemAlloc(blob_len);
        if (!blob)
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        status = BCryptExportKey(key, NULL, BCRYPT_RSAPUBLIC_BLOB, blob, blob_len, &blob_len, 0);
    }
    else
    {
        status = BCryptExportKey(key, NULL, BCRYPT_ECCPUBLIC_BLOB, NULL, 0, &blob_len, 0);
        if (status == STATUS_SUCCESS)
        {
            if (!oid) oid = szOID_ECC_PUBLIC_KEY;
            blob = CryptMemAlloc(blob_len);
            if (!blob)
            {
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            status = BCryptExportKey(key, NULL, BCRYPT_ECCPUBLIC_BLOB, blob, blob_len, &blob_len, 0);
        }
    }

    if (status != STATUS_SUCCESS || !blob)
    {
        CryptMemFree(blob);
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    oid_len = strlen(oid) + 1;
    needed = sizeof(CERT_PUBLIC_KEY_INFO) + oid_len + blob_len;
    if (!pInfo)
    {
        *pcbInfo = needed;
        CryptMemFree(blob);
        return TRUE;
    }
    if (*pcbInfo < needed)
    {
        *pcbInfo = needed;
        CryptMemFree(blob);
        SetLastError(ERROR_MORE_DATA);
        return FALSE;
    }

    memset(pInfo, 0, sizeof(*pInfo));
    pInfo->Algorithm.pszObjId = (LPSTR)(pInfo + 1);
    memcpy(pInfo->Algorithm.pszObjId, oid, oid_len);
    pInfo->PublicKey.pbData = (BYTE *)(pInfo->Algorithm.pszObjId + oid_len);
    pInfo->PublicKey.cbData = blob_len;
    memcpy(pInfo->PublicKey.pbData, blob, blob_len);
    *pcbInfo = needed;

    CryptMemFree(blob);
    return TRUE;
}

/* =========================================================================
 * PKCS#8 Export / Import
 * ========================================================================= */

BOOL WINAPI CryptExportPKCS8(HCRYPTPROV hCryptProv, DWORD dwKeySpec, LPSTR pszPrivateKeyObjId,
                             DWORD dwFlags, void *pvAuxInfo, BYTE *pbPrivateKeyBlob,
                             DWORD *pcbPrivateKeyBlob)
{
    HCRYPTKEY hKey = 0;
    DWORD key_len = 0;
    BYTE *key_blob = NULL;
    BOOL ret = FALSE;

    TRACE("(%Ix, %lu, %s, %#lx, %p, %p, %p)\n", hCryptProv, dwKeySpec,
          debugstr_a(pszPrivateKeyObjId), dwFlags, pvAuxInfo, pbPrivateKeyBlob, pcbPrivateKeyBlob);

    if (!hCryptProv || !pcbPrivateKeyBlob)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!CryptGetUserKey(hCryptProv, dwKeySpec, &hKey))
        return FALSE;

    if (CryptExportKey(hKey, 0, PRIVATEKEYBLOB, 0, NULL, &key_len))
    {
        key_blob = CryptMemAlloc(key_len);
        if (key_blob && CryptExportKey(hKey, 0, PRIVATEKEYBLOB, 0, key_blob, &key_len))
        {
            if (!pbPrivateKeyBlob)
            {
                *pcbPrivateKeyBlob = key_len;
                ret = TRUE;
            }
            else if (*pcbPrivateKeyBlob < key_len)
            {
                *pcbPrivateKeyBlob = key_len;
                SetLastError(ERROR_MORE_DATA);
            }
            else
            {
                memcpy(pbPrivateKeyBlob, key_blob, key_len);
                *pcbPrivateKeyBlob = key_len;
                ret = TRUE;
            }
        }
        else if (!key_blob)
            SetLastError(ERROR_OUTOFMEMORY);
    }

    if (key_blob)
    {
        SecureZeroMemory(key_blob, key_len);
        CryptMemFree(key_blob);
    }
    CryptDestroyKey(hKey);
    return ret;
}

BOOL WINAPI CryptImportPKCS8(CRYPT_PKCS8_IMPORT_PARAMS sPrivateKeyAndParams, DWORD dwFlags,
                             HCRYPTPROV *phCryptProv, void *pvAuxInfo)
{
    HCRYPTPROV prov = 0;
    HCRYPTKEY key = 0;
    BOOL ret = FALSE;

    TRACE("(%p, %lu, %#lx, %p, %p)\n", sPrivateKeyAndParams.PrivateKey.pbData,
          sPrivateKeyAndParams.PrivateKey.cbData, dwFlags, phCryptProv, pvAuxInfo);

    if (!sPrivateKeyAndParams.PrivateKey.pbData || !sPrivateKeyAndParams.PrivateKey.cbData)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (sPrivateKeyAndParams.pResolvehCryptProvFunc)
    {
        CRYPT_PRIVATE_KEY_INFO key_info;
        memset(&key_info, 0, sizeof(key_info));
        key_info.PrivateKey.cbData = sPrivateKeyAndParams.PrivateKey.cbData;
        key_info.PrivateKey.pbData = sPrivateKeyAndParams.PrivateKey.pbData;
        if (!sPrivateKeyAndParams.pResolvehCryptProvFunc(&key_info, &prov,
                                                         sPrivateKeyAndParams.pVoidResolveFunc))
            return FALSE;
    }
    else
    {
        if (!CryptAcquireContextW(&prov, NULL, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES,
                                  CRYPT_VERIFYCONTEXT))
            return FALSE;
    }

    if (CryptImportKey(prov, sPrivateKeyAndParams.PrivateKey.pbData,
                       sPrivateKeyAndParams.PrivateKey.cbData, 0,
                       (dwFlags & CRYPT_EXPORTABLE) ? CRYPT_EXPORTABLE : 0, &key))
    {
        CryptDestroyKey(key);
        ret = TRUE;
    }

    if (ret && phCryptProv)
        *phCryptProv = prov;
    else
        CryptReleaseContext(prov, 0);

    return ret;
}

/* =========================================================================
 * Strong Hash, Chain Resync, Chain Selection, Logo/Biometric, Disallowed
 * ========================================================================= */

BOOL WINAPI CertIsStrongHashToSign(PCCERT_STRONG_SIGN_PARA pStrongSignPara,
                                   LPCWSTR pwszCNGHashAlgid, PCCERT_CONTEXT pSigningCert)
{
    TRACE("(%p, %s, %p)\n", pStrongSignPara, debugstr_w(pwszCNGHashAlgid), pSigningCert);

    if (!pStrongSignPara)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (pwszCNGHashAlgid && CertIsWeakHash(0, pwszCNGHashAlgid, 0, NULL, NULL, NULL))
    {
        SetLastError(CERT_E_INVALID_POLICY);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI CertResyncCertificateChainEngine(HCERTCHAINENGINE hChainEngine)
{
    TRACE("(%p)\n", hChainEngine);
    return TRUE;
}

BOOL WINAPI CertRetrieveLogoOrBiometricInfo(PCCERT_CONTEXT pCertContext,
                                            LPCSTR lpszLogoOrBiometricType,
                                            DWORD dwRetrievalFlags, DWORD dwTimeout,
                                            DWORD dwFlags, void *pvReserved, BYTE **ppbData,
                                            DWORD *pcbData, LPWSTR *ppwszMimeType)
{
    TRACE("(%p, %s, %#lx, %lu, %#lx, %p, %p, %p, %p)\n", pCertContext,
          debugstr_a(lpszLogoOrBiometricType), dwRetrievalFlags, dwTimeout, dwFlags,
          pvReserved, ppbData, pcbData, ppwszMimeType);

    if (ppbData) *ppbData = NULL;
    if (pcbData) *pcbData = 0;
    if (ppwszMimeType) *ppwszMimeType = NULL;

    if (!pCertContext || !lpszLogoOrBiometricType || !ppbData || !pcbData || pvReserved)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    SetLastError(CRYPT_E_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI CertSelectCertificateChains(LPCGUID pSelectionContext, DWORD dwFlags,
                                        PCCERT_SELECT_CHAIN_PARA pChainParameters,
                                        DWORD cCriteria, PCCERT_SELECT_CRITERIA rgpCriteria,
                                        HCERTSTORE hStore, PDWORD pcSelection,
                                        PCCERT_CHAIN_CONTEXT **pprgpSelection)
{
    PCCERT_CONTEXT cert = NULL;
    PCCERT_CHAIN_CONTEXT *chains = NULL;
    DWORD count = 0, cap = 8;
    CERT_CHAIN_PARA default_para;
    HCERTCHAINENGINE engine = NULL;
    PFILETIME ptime = NULL;
    HCERTSTORE add_store = NULL;
    PCERT_CHAIN_PARA chain_para;
    DWORD chain_flags = 0;

    TRACE("(%s, %#lx, %p, %lu, %p, %p, %p, %p)\n", debugstr_guid(pSelectionContext), dwFlags,
          pChainParameters, cCriteria, rgpCriteria, hStore, pcSelection, pprgpSelection);

    if (!pcSelection || !pprgpSelection)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    *pcSelection = 0;
    *pprgpSelection = NULL;

    if (!hStore)
        return TRUE;

    memset(&default_para, 0, sizeof(default_para));
    default_para.cbSize = sizeof(default_para);
    chain_para = &default_para;

    if (pChainParameters)
    {
        engine = pChainParameters->hChainEngine;
        ptime = pChainParameters->pTime;
        add_store = pChainParameters->hAdditionalStore;
        if (pChainParameters->pChainPara)
            chain_para = pChainParameters->pChainPara;
        chain_flags = pChainParameters->dwFlags;
    }

    chains = LocalAlloc(LPTR, cap * sizeof(*chains));
    if (!chains)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    while ((cert = CertEnumCertificatesInStore(hStore, cert)))
    {
        PCCERT_CHAIN_CONTEXT chain = NULL;

        if (!CertGetCertificateChain(engine, cert, ptime, add_store ? add_store : hStore,
                                     chain_para, chain_flags, NULL, &chain))
            continue;

        if (count == cap)
        {
            PCCERT_CHAIN_CONTEXT *grown;
            cap *= 2;
            grown = LocalReAlloc(chains, cap * sizeof(*chains), LMEM_MOVEABLE | LMEM_ZEROINIT);
            if (!grown)
            {
                DWORD i;
                CertFreeCertificateChain(chain);
                CertFreeCertificateContext(cert);
                for (i = 0; i < count; i++)
                    CertFreeCertificateChain(chains[i]);
                LocalFree(chains);
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            chains = grown;
        }
        chains[count++] = chain;
    }

    if (!count)
    {
        LocalFree(chains);
        chains = NULL;
    }

    *pcSelection = count;
    *pprgpSelection = chains;
    return TRUE;
}

BOOL WINAPI I_CertChainEngineIsDisallowedCertificate(HCERTCHAINENGINE hChainEngine,
                                                     PCCERT_CONTEXT pCertContext)
{
    HCERTSTORE disallowed;
    PCCERT_CONTEXT found;

    TRACE("(%p, %p)\n", hChainEngine, pCertContext);

    if (!pCertContext)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    disallowed = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0,
                               CERT_SYSTEM_STORE_CURRENT_USER | CERT_STORE_READONLY_FLAG |
                               CERT_STORE_OPEN_EXISTING_FLAG, L"Disallowed");
    if (!disallowed)
        return FALSE;

    found = CertFindCertificateInStore(disallowed, pCertContext->dwCertEncodingType, 0,
                                       CERT_FIND_EXISTING, pCertContext, NULL);
    if (found)
        CertFreeCertificateContext(found);
    CertCloseStore(disallowed, 0);
    return found != NULL;
}

/* =========================================================================
 * Internal SmartCard Store Registration & Helpers
 * ========================================================================= */

struct smartcard_store_entry
{
    struct list entry;
    HCERTSTORE store;
    void *ctx;
};

static CRITICAL_SECTION sc_store_cs;
static CRITICAL_SECTION_DEBUG sc_store_cs_debug =
{
    0, 0, &sc_store_cs,
    { &sc_store_cs_debug.ProcessLocksList, &sc_store_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": sc_store_cs") }
};
static CRITICAL_SECTION sc_store_cs = { &sc_store_cs_debug, -1, 0, 0, 0, 0 };
static struct list sc_stores = LIST_INIT(sc_stores);

BOOL WINAPI I_CryptAddSmartCardCertToStore(HCERTSTORE hStore, const CRYPT_DATA_BLOB *pCertBlob,
                                           LPCWSTR pwszContainer, const CRYPT_KEY_PROV_INFO *pKeyProvInfo,
                                           PCCERT_CONTEXT *ppCertContext)
{
    PCCERT_CONTEXT ctx = NULL;
    BOOL ret;

    TRACE("(%p, %p, %s, %p, %p)\n", hStore, pCertBlob, debugstr_w(pwszContainer),
          pKeyProvInfo, ppCertContext);

    if (!hStore || !pCertBlob || !pCertBlob->pbData || !pCertBlob->cbData)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    ret = CertAddEncodedCertificateToStore(hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                           pCertBlob->pbData, pCertBlob->cbData,
                                           CERT_STORE_ADD_REPLACE_EXISTING, &ctx);
    if (ret && ctx)
    {
        if (pKeyProvInfo)
            CertSetCertificateContextProperty(ctx, CERT_KEY_PROV_INFO_PROP_ID, 0, pKeyProvInfo);
        if (ppCertContext)
            *ppCertContext = ctx;
        else
            CertFreeCertificateContext(ctx);
    }
    return ret;
}

PCCERT_CONTEXT WINAPI I_CryptFindSmartCardCertInStore(HCERTSTORE hStore, PCCERT_CONTEXT pPrevCert,
                                                      const void *pvFindPara, void *pvReserved)
{
    PCCERT_CONTEXT cert = pPrevCert;

    TRACE("(%p, %p, %p, %p)\n", hStore, pPrevCert, pvFindPara, pvReserved);

    if (!hStore)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    while ((cert = CertEnumCertificatesInStore(hStore, cert)))
    {
        DWORD size = 0;
        if (CertGetCertificateContextProperty(cert, CERT_SMART_CARD_DATA_PROP_ID, NULL, &size))
            return cert;
    }

    SetLastError(CRYPT_E_NOT_FOUND);
    return NULL;
}

BOOL WINAPI I_CryptRegisterSmartCardStore(HCERTSTORE hStore, void *pCallback, DWORD dwFlags,
                                          DWORD dwReserved, void **ppvRegHandle)
{
    struct smartcard_store_entry *reg;

    TRACE("(%p, %p, %#lx, %#lx, %p)\n", hStore, pCallback, dwFlags, dwReserved, ppvRegHandle);

    if (!hStore || !ppvRegHandle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    reg = CryptMemAlloc(sizeof(*reg));
    if (!reg)
    {
        *ppvRegHandle = NULL;
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    reg->store = CertDuplicateStore(hStore);
    reg->ctx = pCallback;

    EnterCriticalSection(&sc_store_cs);
    list_add_tail(&sc_stores, &reg->entry);
    LeaveCriticalSection(&sc_store_cs);

    *ppvRegHandle = reg;
    return TRUE;
}

BOOL WINAPI I_CryptUnregisterSmartCardStore(void *pvRegHandle)
{
    struct smartcard_store_entry *reg, *next;
    BOOL found = FALSE;

    TRACE("(%p)\n", pvRegHandle);

    if (!pvRegHandle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&sc_store_cs);
    LIST_FOR_EACH_ENTRY_SAFE(reg, next, &sc_stores, struct smartcard_store_entry, entry)
    {
        if (reg == pvRegHandle)
        {
            list_remove(&reg->entry);
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection(&sc_store_cs);

    if (!found)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (reg->store)
        CertCloseStore(reg->store, 0);
    CryptMemFree(reg);
    return TRUE;
}

/* =========================================================================
 * Internal Diag, SSL Handshake, ProtectFunction, WNF, FileVersion
 * ========================================================================= */

BOOL WINAPI I_CertDiagControl(DWORD dwControlType, DWORD dwFlags, void *pvPara)
{
    TRACE("(%#lx, %#lx, %p)\n", dwControlType, dwFlags, pvPara);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI I_CertFinishSslHandshake(void *pContext, void *pInfo, DWORD dwFlags, DWORD dwReserved)
{
    TRACE("(%p, %p, %#lx, %#lx)\n", pContext, pInfo, dwFlags, dwReserved);
    return TRUE;
}

BOOL WINAPI I_CertProcessSslHandshake(void *pContext, void *pCertInfo, DWORD dwFlags,
                                      void *pOut1, void *pOut2, DWORD dwReserved)
{
    TRACE("(%p, %p, %#lx, %p, %p, %#lx)\n", pContext, pCertInfo, dwFlags, pOut1, pOut2, dwReserved);
    return TRUE;
}

BOOL WINAPI I_CertProtectFunction(DWORD dwFuncId, DWORD dwFlags, LPCWSTR pwszIn, BYTE *pbIn,
                                  DWORD cbIn, BYTE **ppbOut, DWORD *pcbOut)
{
    TRACE("(%#lx, %#lx, %s, %p, %lu, %p, %p)\n", dwFuncId, dwFlags, debugstr_w(pwszIn),
          pbIn, cbIn, ppbOut, pcbOut);

    if (ppbOut) *ppbOut = NULL;
    if (pcbOut) *pcbOut = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

DWORD WINAPI I_CertSrvProtectFunction(void *hRpc, DWORD dwFuncId, DWORD dwFlags, LPCWSTR pwszIn,
                                      BYTE *pbIn, DWORD cbIn, BYTE **ppbOut, DWORD *pcbOut,
                                      void *pfnAlloc, void *pfnFree)
{
    TRACE("(%p, %#lx, %#lx, %s, %p, %lu, %p, %p, %p, %p)\n", hRpc, dwFuncId, dwFlags,
          debugstr_w(pwszIn), pbIn, cbIn, ppbOut, pcbOut, pfnAlloc, pfnFree);

    if (ppbOut) *ppbOut = NULL;
    if (pcbOut) *pcbOut = 0;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI I_CertWnfEnableFlushCache(void)
{
    TRACE("()\n");
}

BOOL WINAPI I_CryptGetFileVersion(LPCWSTR pwszFilename, DWORD *pdwFileVersionMS,
                                  DWORD *pdwFileVersionLS)
{
    HMODULE mod;
    HRSRC res;
    HGLOBAL hglob;
    const BYTE *data;
    DWORD size, i;
    BOOL ret = FALSE;

    TRACE("(%s, %p, %p)\n", debugstr_w(pwszFilename), pdwFileVersionMS, pdwFileVersionLS);

    if (!pwszFilename || !pdwFileVersionMS || !pdwFileVersionLS)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *pdwFileVersionMS = 0;
    *pdwFileVersionLS = 0;

    mod = LoadLibraryExW(pwszFilename, NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (!mod)
        return FALSE;

    res = FindResourceW(mod, MAKEINTRESOURCEW(VS_VERSION_INFO), (LPCWSTR)RT_VERSION);
    if (res && (size = SizeofResource(mod, res)) >= sizeof(VS_FIXEDFILEINFO) &&
        (hglob = LoadResource(mod, res)) && (data = LockResource(hglob)))
    {
        for (i = 0; i + sizeof(VS_FIXEDFILEINFO) <= size; i += 4)
        {
            const VS_FIXEDFILEINFO *ffi = (const VS_FIXEDFILEINFO *)(data + i);
            if (ffi->dwSignature == VS_FFI_SIGNATURE)
            {
                *pdwFileVersionMS = ffi->dwFileVersionMS;
                *pdwFileVersionLS = ffi->dwFileVersionLS;
                ret = TRUE;
                break;
            }
        }
    }

    FreeLibrary(mod);
    if (!ret)
        SetLastError(ERROR_RESOURCE_DATA_NOT_FOUND);
    return ret;
}
