/*
 * CryptUI helper and utility exports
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
#include <wchar.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winuser.h"
#include "ole2.h"
#include "commctrl.h"
#include "urlmon.h"
#include "hlink.h"
#include "cryptuiapi.h"
#include "cryptuires.h"
#include "cryptui_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(cryptui);

#ifdef _WIN64
C_ASSERT(sizeof(ACUI_INVOKE_INFO) == 0x40);
#else
C_ASSERT(sizeof(ACUI_INVOKE_INFO) == 0x20);
#endif

WCHAR *cryptui_local_strdupW(const WCHAR *str)
{
    size_t len;
    WCHAR *copy;

    if (!str)
        return NULL;
    len = (wcslen(str) + 1) * sizeof(WCHAR);
    copy = LocalAlloc(LPTR, len);
    if (copy)
        memcpy(copy, str, len);
    return copy;
}

/***********************************************************************
 *		CommonInit (CRYPTUI.@)
 */
BOOL WINAPI CommonInit(void)
{
    INITCOMMONCONTROLSEX iccex;

    TRACE("()\n");

    iccex.dwSize = sizeof(iccex);
    iccex.dwICC = ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES |
                  ICC_STANDARD_CLASSES | ICC_LINK_CLASS | ICC_NATIVEFNTCTL_CLASS;
    InitCommonControlsEx(&iccex);
    return TRUE;
}

/***********************************************************************
 *		FormatDateStringAutoLayout (CRYPTUI.@)
 */
BOOL WINAPI FormatDateStringAutoLayout(LPWSTR *ppwszDate, FILETIME ft, BOOL fIncludeTime)
{
    FILETIME local_ft;
    SYSTEMTIME st;
    int date_len, time_len, total_chars;
    WCHAR *buf;

    TRACE("(%p, {%08lx, %08lx}, %d)\n", ppwszDate, ft.dwLowDateTime, ft.dwHighDateTime, fIncludeTime);

    if (!ppwszDate)
        return FALSE;

    memset(&local_ft, 0, sizeof(local_ft));
    memset(&st, 0, sizeof(st));

    if (!FileTimeToLocalFileTime(&ft, &local_ft))
        return FALSE;

    if (!FileTimeToSystemTime(&local_ft, &st) && !FileTimeToSystemTime(&ft, &st))
        return FALSE;

    date_len = GetDateFormatEx(NULL, DATE_AUTOLAYOUT, &st, NULL, NULL, 0, NULL);
    time_len = GetTimeFormatEx(NULL, 0, &st, NULL, NULL, 0);
    total_chars = date_len + time_len + 5;

    buf = LocalAlloc(LPTR, (total_chars + 5) * sizeof(WCHAR));
    if (!buf)
        return FALSE;

    date_len = GetDateFormatEx(NULL, DATE_AUTOLAYOUT, &st, NULL, buf, total_chars, NULL);
    if (fIncludeTime && date_len > 0 && date_len < total_chars)
    {
        buf[date_len - 1] = L' ';
        GetTimeFormatEx(NULL, 0, &st, NULL, buf + date_len, total_chars - date_len);
    }

    *ppwszDate = buf;
    return TRUE;
}

static WCHAR *resolve_eku_oid_name(const char *oid)
{
    PCCRYPT_OID_INFO info;
    DWORD len;
    WCHAR *name;

    info = CryptFindOIDInfo(CRYPT_OID_INFO_OID_KEY, (void *)oid, CRYPT_ENHKEY_USAGE_OID_GROUP_ID);
    if (info && info->pwszName && info->pwszName[0])
        return cryptui_local_strdupW(info->pwszName);

    len = MultiByteToWideChar(CP_ACP, 0, oid, -1, NULL, 0);
    if (!len)
        return NULL;
    name = LocalAlloc(LPTR, len * sizeof(WCHAR));
    if (name)
        MultiByteToWideChar(CP_ACP, 0, oid, -1, name, len);
    return name;
}

/***********************************************************************
 *		MyFormatEnhancedKeyUsageString (CRYPTUI.@)
 */
BOOL WINAPI MyFormatEnhancedKeyUsageString(LPWSTR *ppwszEKU, PCCERT_CONTEXT pCertContext,
 BOOL fPropertiesOnly, BOOL fMultiline)
{
    DWORD flags, cb_usage = 0, i;
    PCERT_ENHKEY_USAGE usage = NULL;
    WCHAR buf[256];
    const WCHAR *sep;
    size_t sep_len, total_len = 0;
    WCHAR **names = NULL;
    WCHAR *result = NULL, *dst;

    TRACE("(%p, %p, %d, %d)\n", ppwszEKU, pCertContext, fPropertiesOnly, fMultiline);

    if (!ppwszEKU || !pCertContext)
        return FALSE;

    *ppwszEKU = NULL;
    flags = fPropertiesOnly ? CERT_FIND_PROP_ONLY_ENHKEY_USAGE_FLAG : 0;

    if (!CertGetEnhancedKeyUsage(pCertContext, flags, NULL, &cb_usage))
    {
        if (GetLastError() == CRYPT_E_NOT_FOUND)
        {
            if (LoadStringW(cryptui_hinstance, IDS_ALLOWED_PURPOSE_ALL, buf, ARRAY_SIZE(buf)))
                *ppwszEKU = cryptui_local_strdupW(buf);
            else
                *ppwszEKU = cryptui_local_strdupW(L"<All>");
            return *ppwszEKU != NULL;
        }
        return FALSE;
    }

    usage = LocalAlloc(LPTR, cb_usage);
    if (!usage)
        return FALSE;

    if (!CertGetEnhancedKeyUsage(pCertContext, flags, usage, &cb_usage))
    {
        LocalFree(usage);
        return FALSE;
    }

    if (!usage->cUsageIdentifier)
    {
        DWORD err = GetLastError();
        UINT res_id = (err == CRYPT_E_NOT_FOUND) ? IDS_ALLOWED_PURPOSE_ALL : IDS_ALLOWED_PURPOSE_NONE;
        const WCHAR *fallback = (err == CRYPT_E_NOT_FOUND) ? L"<All>" : L"<None>";

        LocalFree(usage);
        if (LoadStringW(cryptui_hinstance, res_id, buf, ARRAY_SIZE(buf)))
            *ppwszEKU = cryptui_local_strdupW(buf);
        else
            *ppwszEKU = cryptui_local_strdupW(fallback);
        return *ppwszEKU != NULL;
    }

    sep = fMultiline ? L"\r\n" : L", ";
    sep_len = wcslen(sep);
    names = LocalAlloc(LPTR, usage->cUsageIdentifier * sizeof(WCHAR *));
    if (!names)
    {
        LocalFree(usage);
        return FALSE;
    }

    for (i = 0; i < usage->cUsageIdentifier; i++)
    {
        names[i] = resolve_eku_oid_name(usage->rgpszUsageIdentifier[i]);
        if (names[i])
            total_len += wcslen(names[i]) + (i ? sep_len : 0);
    }

    result = LocalAlloc(LPTR, (total_len + 1) * sizeof(WCHAR));
    if (result)
    {
        dst = result;
        for (i = 0; i < usage->cUsageIdentifier; i++)
        {
            if (!names[i])
                continue;
            if (dst != result)
            {
                memcpy(dst, sep, sep_len * sizeof(WCHAR));
                dst += sep_len;
            }
            memcpy(dst, names[i], wcslen(names[i]) * sizeof(WCHAR));
            dst += wcslen(names[i]);
        }
        *dst = 0;
    }

    for (i = 0; i < usage->cUsageIdentifier; i++)
        LocalFree(names[i]);
    LocalFree(names);
    LocalFree(usage);

    *ppwszEKU = result;
    return result != NULL;
}

static WCHAR *get_cert_display_name_local(PCCERT_CONTEXT cert, DWORD flags)
{
    DWORD len;
    WCHAR *name;

    len = CertGetNameStringW(cert, CERT_NAME_SIMPLE_DISPLAY_TYPE, flags, NULL, NULL, 0);
    if (!len)
        return NULL;
    name = LocalAlloc(LPTR, len * sizeof(WCHAR));
    if (name)
        CertGetNameStringW(cert, CERT_NAME_SIMPLE_DISPLAY_TYPE, flags, NULL, name, len);
    return name;
}

static WCHAR *get_cert_friendly_name_local(PCCERT_CONTEXT cert)
{
    DWORD cb = 0;
    WCHAR *name;

    if (!CertGetCertificateContextProperty(cert, CERT_FRIENDLY_NAME_PROP_ID, NULL, &cb) || !cb)
        return cryptui_local_strdupW(L"");
    name = LocalAlloc(LPTR, cb + sizeof(WCHAR));
    if (name && !CertGetCertificateContextProperty(cert, CERT_FRIENDLY_NAME_PROP_ID, name, &cb))
    {
        LocalFree(name);
        return cryptui_local_strdupW(L"");
    }
    return name;
}

static WCHAR *get_cert_store_name_local(PCCERT_CONTEXT cert)
{
    DWORD cb = 0;
    WCHAR *name;

    if (cert->hCertStore &&
        CertGetStoreProperty(cert->hCertStore, CERT_STORE_LOCALIZED_NAME_PROP_ID, NULL, &cb) && cb)
    {
        name = LocalAlloc(LPTR, cb + sizeof(WCHAR));
        if (name && CertGetStoreProperty(cert->hCertStore, CERT_STORE_LOCALIZED_NAME_PROP_ID, name, &cb))
            return name;
        LocalFree(name);
    }
    return cryptui_local_strdupW(L"");
}

/***********************************************************************
 *		CompareCertificate (CRYPTUI.@)
 */
int CALLBACK CompareCertificate(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort)
{
    PCCERT_CONTEXT cert1 = (PCCERT_CONTEXT)lParam1;
    PCCERT_CONTEXT cert2 = (PCCERT_CONTEXT)lParam2;
    WORD column = LOWORD(lParamSort);
    WORD desc = HIWORD(lParamSort);
    WCHAR *str1 = NULL, *str2 = NULL;
    int ret = 0;

    TRACE("(%p, %p, %08Ix)\n", cert1, cert2, lParamSort);

    if (!cert1 || !cert2)
        return 0;

    switch (column)
    {
    case 0x01: /* Subject */
        str1 = get_cert_display_name_local(cert1, 0);
        str2 = get_cert_display_name_local(cert2, 0);
        break;
    case 0x02: /* Issuer */
        str1 = get_cert_display_name_local(cert1, CERT_NAME_ISSUER_FLAG);
        str2 = get_cert_display_name_local(cert2, CERT_NAME_ISSUER_FLAG);
        break;
    case 0x04: /* Expiration date */
        if (cert1->pCertInfo && cert2->pCertInfo)
            ret = CompareFileTime(&cert1->pCertInfo->NotAfter, &cert2->pCertInfo->NotAfter);
        return desc ? -ret : ret;
    case 0x08: /* Friendly name */
        str1 = get_cert_friendly_name_local(cert1);
        str2 = get_cert_friendly_name_local(cert2);
        break;
    case 0x10: /* Store / location */
        str1 = get_cert_store_name_local(cert1);
        str2 = get_cert_store_name_local(cert2);
        break;
    case 0x20: /* Enhanced key usage */
        if (!MyFormatEnhancedKeyUsageString(&str1, cert1, FALSE, FALSE))
            return 0;
        if (!MyFormatEnhancedKeyUsageString(&str2, cert2, FALSE, FALSE))
        {
            LocalFree(str1);
            return 0;
        }
        break;
    default:
        return 0;
    }

    if (str1 && str2)
        ret = CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE, str1, -1, str2, -1) - CSTR_EQUAL;
    else if (str1)
        ret = 1;
    else if (str2)
        ret = -1;

    LocalFree(str1);
    LocalFree(str2);
    return desc ? -ret : ret;
}

/***********************************************************************
 *		AddChainToStore (CRYPTUI.@)
 */
BOOL WINAPI AddChainToStore(HCERTSTORE hCertStore, PCCERT_CONTEXT pCertContext,
 DWORD cStores, HCERTSTORE *rghStores, BOOL fDontAddRoot, CERT_TRUST_STATUS *pTrustStatus)
{
    CERT_CHAIN_ENGINE_CONFIG config;
    HCERTCHAINENGINE engine = NULL;
    CERT_CHAIN_PARA chain_para;
    PCCERT_CHAIN_CONTEXT chain_ctx = NULL;
    BOOL ret = FALSE;
    DWORD i;

    TRACE("(%p, %p, %lu, %p, %d, %p)\n", hCertStore, pCertContext, cStores,
          rghStores, fDontAddRoot, pTrustStatus);

    if (!hCertStore || !pCertContext)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    memset(&config, 0, sizeof(config));
    config.cbSize = sizeof(config);
    config.cAdditionalStore = cStores;
    config.rghAdditionalStore = rghStores;

    if (!CertCreateCertificateChainEngine(&config, &engine))
        return FALSE;

    memset(&chain_para, 0, sizeof(chain_para));
    chain_para.cbSize = sizeof(chain_para);

    if (CertGetCertificateChain(engine, pCertContext, NULL, NULL, &chain_para, 0, NULL, &chain_ctx) &&
        chain_ctx && chain_ctx->cChain > 0)
    {
        PCERT_SIMPLE_CHAIN simple = chain_ctx->rgpChain[0];

        ret = TRUE;
        for (i = 0; i < simple->cElement; i++)
        {
            PCERT_CHAIN_ELEMENT elem = simple->rgpElement[i];
            PCCERT_CONTEXT added = NULL;

            if (fDontAddRoot && (elem->TrustStatus.dwInfoStatus & CERT_TRUST_IS_SELF_SIGNED))
                continue;

            if (CertAddCertificateContextToStore(hCertStore, elem->pCertContext,
                    CERT_STORE_ADD_REPLACE_EXISTING, &added) && added)
            {
                CertSetCertificateContextProperty(added, CERT_KEY_PROV_INFO_PROP_ID, 0, NULL);
                CertFreeCertificateContext(added);
            }
        }

        if (pTrustStatus)
        {
            pTrustStatus->dwErrorStatus = chain_ctx->TrustStatus.dwErrorStatus;
            pTrustStatus->dwInfoStatus = chain_ctx->TrustStatus.dwInfoStatus;
        }
    }

    if (chain_ctx)
        CertFreeCertificateChain(chain_ctx);
    if (engine)
        CertFreeCertificateChainEngine(engine);
    return ret;
}

/***********************************************************************
 *		GetUnknownErrorString (CRYPTUI.@)
 */
BOOL WINAPI GetUnknownErrorString(LPWSTR *ppwszError, DWORD dwError)
{
    WCHAR *msg = NULL;
    WCHAR fallback[256];

    TRACE("(%p, %08lx)\n", ppwszError, dwError);

    if (!ppwszError)
        return FALSE;

    if (FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
            NULL, dwError, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            (LPWSTR)&msg, 0, NULL) && msg)
    {
        *ppwszError = cryptui_local_strdupW(msg);
        LocalFree(msg);
        return TRUE;
    }

    swprintf(fallback, ARRAY_SIZE(fallback), L"Unknown error (0x%08lx)", dwError);
    *ppwszError = cryptui_local_strdupW(fallback);
    return TRUE;
}

/***********************************************************************
 *		DisplayHtmlHelp (CRYPTUI.@)
 */
void WINAPI DisplayHtmlHelp(HWND hwnd, LPCWSTR pwszTopic)
{
    HRESULT hr;

    TRACE("(%p, %s)\n", hwnd, debugstr_w(pwszTopic));

    if (!pwszTopic || !pwszTopic[0])
        return;

    hr = OleInitialize(NULL);
    if (!wcsnicmp(pwszTopic, L"http://", 7) || !wcsnicmp(pwszTopic, L"https://", 8))
    {
        IBindCtx *bctx = NULL;

        if (SUCCEEDED(CreateBindCtx(0, &bctx)))
        {
            HlinkSimpleNavigateToString(pwszTopic, NULL, NULL, NULL, bctx, NULL, 0, 0);
            IBindCtx_Release(bctx);
        }
    }
    if (SUCCEEDED(hr))
        OleUninitialize();
}

/***********************************************************************
 *		InvokeHelpLink (CRYPTUI.@)
 */
void WINAPI InvokeHelpLink(HWND hwndLink)
{
    LITEM item;

    TRACE("(%p)\n", hwndLink);

    if (!hwndLink)
        return;

    memset(&item, 0, sizeof(item));
    item.mask = LIF_ITEMINDEX | LIF_URL;
    item.iLink = 0;

    if (SendMessageW(hwndLink, LM_GETITEM, 0, (LPARAM)&item))
        DisplayHtmlHelp(hwndLink, item.szUrl);
}

static HRESULT serialize_store_with_header(HCERTSTORE store, DWORD flags,
 void **ppOutBuffer, ULONG *pulOutBufferSize)
{
    /* Header GUID {48969bab-0ed2-410c-a3f6-62e74712b66c} */
    static const DWORD header_magic[4] = { 0xab9b9648, 0x410c0ed2, 0xe762f6a3, 0x6cb61247 };
    CRYPT_DATA_BLOB blob;
    BYTE *tmp = NULL, *out = NULL;
    DWORD total_size;
    HRESULT hr;

    if (!ppOutBuffer)
        return E_POINTER;

    *ppOutBuffer = NULL;
    memset(&blob, 0, sizeof(blob));

    if (!CertSaveStore(store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            CERT_STORE_SAVE_AS_STORE, CERT_STORE_SAVE_TO_MEMORY, &blob, 0))
    {
        DWORD err = GetLastError();
        return err ? HRESULT_FROM_WIN32(err) : E_FAIL;
    }

    tmp = LocalAlloc(LPTR, blob.cbData);
    if (!tmp)
        return E_OUTOFMEMORY;

    blob.pbData = tmp;
    if (!CertSaveStore(store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            CERT_STORE_SAVE_AS_STORE, CERT_STORE_SAVE_TO_MEMORY, &blob, 0))
    {
        DWORD err = GetLastError();
        LocalFree(tmp);
        return err ? HRESULT_FROM_WIN32(err) : E_FAIL;
    }

    total_size = blob.cbData + 0x18;
    out = LocalAlloc(LPTR, total_size);
    if (!out)
    {
        LocalFree(tmp);
        return E_OUTOFMEMORY;
    }

    memcpy(out, header_magic, sizeof(header_magic));
    *(DWORD *)(out + 0x10) = flags;
    *(DWORD *)(out + 0x14) = blob.cbData;
    memcpy(out + 0x18, tmp, blob.cbData);

    *ppOutBuffer = out;
    *pulOutBufferSize = total_size;
    hr = S_OK;

    LocalFree(tmp);
    return hr;
}

/***********************************************************************
 *		CertSelectionGetSerializedBlob (CRYPTUI.@)
 */
HRESULT WINAPI CertSelectionGetSerializedBlob(PCERT_SELECTUI_INPUT pcsi,
 void **ppOutBuffer, ULONG *pulOutBufferSize)
{
    HCERTSTORE mem_store = NULL;
    HRESULT hr = S_OK;
    DWORD i;

    TRACE("(%p, %p, %p)\n", pcsi, ppOutBuffer, pulOutBufferSize);

    if (!pcsi || !ppOutBuffer || !pulOutBufferSize)
        return E_INVALIDARG;

    if (pcsi->hStore && pcsi->prgpChain)
        return E_INVALIDARG;

    *ppOutBuffer = NULL;
    *pulOutBufferSize = 0;

    if (pcsi->hStore)
        return serialize_store_with_header(pcsi->hStore, 0, ppOutBuffer, pulOutBufferSize);

    if (!pcsi->prgpChain)
        return S_OK;

    mem_store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
    if (!mem_store)
    {
        DWORD err = GetLastError();
        return err ? HRESULT_FROM_WIN32(err) : E_FAIL;
    }

    for (i = 0; i < pcsi->cChain; i++)
    {
        PCCERT_CHAIN_CONTEXT chain = pcsi->prgpChain[i];

        if (chain && chain->cChain > 0 && chain->rgpChain[0] &&
            chain->rgpChain[0]->cElement > 0 && chain->rgpChain[0]->rgpElement[0])
        {
            CertAddCertificateContextToStore(mem_store,
                chain->rgpChain[0]->rgpElement[0]->pCertContext,
                CERT_STORE_ADD_ALWAYS, NULL);
        }
    }

    hr = serialize_store_with_header(mem_store, 0, ppOutBuffer, pulOutBufferSize);
    CertCloseStore(mem_store, 0);
    return hr;
}

/***********************************************************************
 *		IsWizardExtensionAvailable (CRYPTUI.@)
 */
BOOL WINAPI IsWizardExtensionAvailable(void)
{
    TRACE("()\n");
    return TRUE;
}

/***********************************************************************
 *		CertDllLogMismatchPinRules (CRYPTUI.@)
 */
HRESULT WINAPI CertDllLogMismatchPinRules(LPCWSTR pwszServerName,
 LPCWSTR pwszPinRuleName, PCCERT_CONTEXT pCertContext, DWORD dwErrorStatus,
 DWORD dwFlags, const void *pvPinRules, void *pvReserved)
{
    TRACE("(%s, %s, %p, %08lx, %08lx, %p, %p)\n", debugstr_w(pwszServerName),
          debugstr_w(pwszPinRuleName), pCertContext, dwErrorStatus, dwFlags,
          pvPinRules, pvReserved);
    return S_OK;
}

/***********************************************************************
 *		CertDllProtectedRootMessageBox (CRYPTUI.@)
 */
int WINAPI CertDllProtectedRootMessageBox(void *hRpc,
 PCCERT_CONTEXT pCertContext, DWORD dwAction, UINT uType)
{
    WCHAR *subject = NULL;
    WCHAR msg[512];
    int ret;

    TRACE("(%p, %p, %lu, %08x)\n", hRpc, pCertContext, dwAction, uType);

    if (dwAction != 1 && dwAction != 2)
    {
        SetLastError(E_INVALIDARG);
        return IDCANCEL;
    }

    if (pCertContext)
        subject = get_cert_display_name_local(pCertContext, 0);

    swprintf(msg, ARRAY_SIZE(msg),
             dwAction == 1 ? L"Do you want to install root certificate '%s'?"
                           : L"Do you want to delete root certificate '%s'?",
             subject ? subject : L"");
    LocalFree(subject);

    ret = MessageBoxW(NULL, msg, L"Root Certificate Store",
                      uType ? uType : (MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2));
    return ret ? ret : IDCANCEL;
}

/***********************************************************************
 *		CryptDllProtectPrompt (CRYPTUI.@)
 */
DWORD WINAPI CryptDllProtectPrompt(HWND hwndParent, DWORD dwFlags,
 DWORD dwOperation, void *pPromptInfo)
{
    TRACE("(%p, %08lx, %lu, %p)\n", hwndParent, dwFlags, dwOperation, pPromptInfo);

    if (dwOperation == 1)
    {
        DWORD min_size = sizeof(void *) == 8 ? 0x38 : 0x24;

        if (!pPromptInfo || *(const DWORD *)pPromptInfo < min_size)
            return ERROR_CALL_NOT_IMPLEMENTED;
    }
    else if (dwOperation == 2)
    {
        if (pPromptInfo)
            return ERROR_CALL_NOT_IMPLEMENTED;
        return ERROR_SUCCESS;
    }

    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *		ACUIProviderInvokeUI (CRYPTUI.@)
 */
HRESULT WINAPI ACUIProviderInvokeUI(PACUI_INVOKE_INFO pInvokeInfo)
{
    HWND hwnd;

    TRACE("(%p)\n", pInvokeInfo);

    if (!CommonInit())
        return E_INVALIDARG;

    if (!pInvokeInfo || pInvokeInfo->cbSize < sizeof(ACUI_INVOKE_INFO))
        return E_INVALIDARG;

    hwnd = pInvokeInfo->hDisplay ? pInvokeInfo->hDisplay : GetDesktopWindow();
    if (!hwnd)
    {
        DWORD err = GetLastError();
        HRESULT hr = err ? HRESULT_FROM_WIN32(err) : TRUST_E_SUBJECT_NOT_TRUSTED;
        return FAILED(hr) ? hr : TRUST_E_SUBJECT_NOT_TRUSTED;
    }

    WARN("Authenticode UI prompt not implemented interactively, returning untrusted\n");
    return TRUST_E_SUBJECT_NOT_TRUSTED;
}
