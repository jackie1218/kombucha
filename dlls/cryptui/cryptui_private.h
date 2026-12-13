/*
 * CryptUI private declarations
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

#ifndef __CRYPTUI_PRIVATE_H__
#define __CRYPTUI_PRIVATE_H__

#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "commctrl.h"
#include "cryptuiapi.h"

extern HINSTANCE cryptui_hinstance;

WCHAR *cryptui_strdupAtoW(const char *str);
WCHAR *cryptui_local_strdupW(const WCHAR *str);
PROPSHEETPAGEW *cryptui_prop_sheet_pages_AtoW(LPCPROPSHEETPAGEA pages, DWORD num);
void cryptui_free_prop_sheet_pages(PROPSHEETPAGEW *pages, DWORD num);
BOOL cryptui_init_cert_properties_page(PROPSHEETPAGEW *page, PCCERT_CONTEXT cert,
 BOOL *pfPropertiesChanged);

/* Internal / Win11 exported helper prototypes */
BOOL WINAPI CommonInit(void);
BOOL WINAPI FormatDateStringAutoLayout(LPWSTR *ppwszDate, FILETIME ft, BOOL fIncludeTime);
BOOL WINAPI MyFormatEnhancedKeyUsageString(LPWSTR *ppwszEKU, PCCERT_CONTEXT pCertContext,
 BOOL fPropertiesOnly, BOOL fMultiline);
int CALLBACK CompareCertificate(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort);
BOOL WINAPI AddChainToStore(HCERTSTORE hCertStore, PCCERT_CONTEXT pCertContext,
 DWORD cStores, HCERTSTORE *rghStores, BOOL fDontAddRoot, CERT_TRUST_STATUS *pTrustStatus);
BOOL WINAPI GetUnknownErrorString(LPWSTR *ppwszError, DWORD dwError);
void WINAPI DisplayHtmlHelp(HWND hwnd, LPCWSTR pwszTopic);
void WINAPI InvokeHelpLink(HWND hwndLink);
BOOL WINAPI IsWizardExtensionAvailable(void);

typedef struct _ACUI_INVOKE_INFO
{
    DWORD                cbSize;
    HWND                 hDisplay;
    CRYPT_PROVIDER_DATA *pData;
    HRESULT              hrInvokeReason;
    void                *pPersonalTrustDB;
    LPCWSTR              pwszDisplayName;
    void                *pvCallbackData;
    DWORD                dwFlags;
} ACUI_INVOKE_INFO, *PACUI_INVOKE_INFO;

HRESULT WINAPI ACUIProviderInvokeUI(PACUI_INVOKE_INFO pInvokeInfo);

typedef struct _CRYPTUI_POLICY_SERVER_CONTEXT
{
    DWORD   dwSize;
    LPCWSTR pwszPolicyServerUrl;
    LPCWSTR pwszPolicyServerId;
    LPCWSTR pwszFriendlyName;
} CRYPTUI_POLICY_SERVER_CONTEXT, *PCRYPTUI_POLICY_SERVER_CONTEXT;
typedef const CRYPTUI_POLICY_SERVER_CONTEXT *PCCRYPTUI_POLICY_SERVER_CONTEXT;

typedef struct _CRYPTUI_SELECT_POLICY_SERVER_STRUCT
{
    DWORD                           dwSize;
    HWND                            hwndParent;
    DWORD                           dwFlags;
    LPCWSTR                         wszTitle;
    LPCWSTR                         wszDisplayString;
    DWORD                           cPolicyServerContext;
    PCCRYPTUI_POLICY_SERVER_CONTEXT *rgpPolicyServerContext;
    void                           *pfnCallback;
    void                           *pvCallbackData;
} CRYPTUI_SELECT_POLICY_SERVER_STRUCT, *PCRYPTUI_SELECT_POLICY_SERVER_STRUCT;
typedef const CRYPTUI_SELECT_POLICY_SERVER_STRUCT *PCCRYPTUI_SELECT_POLICY_SERVER_STRUCT;

PCCRYPTUI_POLICY_SERVER_CONTEXT WINAPI CryptUIDlgSelectPolicyServer(
 PCCRYPTUI_SELECT_POLICY_SERVER_STRUCT pSelectPolicyServer);
BOOL WINAPI CryptUIDlgFreePolicyServerContext(
 PCCRYPTUI_POLICY_SERVER_CONTEXT pPolicyServerContext);

HRESULT WINAPI CryptUIDlgAddPolicyServerWithPriority(HWND hwndParent, DWORD dwFlags,
 DWORD dwAuthFlags, void *pvReserved1, LPCWSTR pwszUrl, DWORD dwAuthType,
 LPWSTR *ppwszOutUrl, DWORD *pdwOutAuthType, DWORD *pdwOutFlags,
 LPWSTR *ppwszOutFriendlyName, LPWSTR *ppwszOutId, DWORD *pdwOutPriority);
HRESULT WINAPI CryptUIDlgAddPolicyServer(HWND hwndParent, DWORD dwFlags,
 DWORD dwAuthFlags, void *pvReserved1, LPCWSTR pwszUrl, DWORD dwAuthType,
 LPWSTR *ppwszOutUrl, DWORD *pdwOutAuthType, DWORD *pdwOutFlags,
 LPWSTR *ppwszOutFriendlyName, LPWSTR *ppwszOutId);
HRESULT WINAPI CryptUIDlgPropertyPolicy(HWND hwndParent, BOOL fReadOnly,
 DWORD dwFlags, LPCWSTR pwszTitle, void *pvPolicy, DWORD dwPolicyFlags,
 void *pvPolicyList, DWORD cPolicyList, DWORD *pdwOutFlags,
 void *pvReserved1, void *pvReserved2);

void CALLBACK CryptUIStartCertMgr(HWND hwnd, HINSTANCE hinst,
 LPSTR lpszCmdLine, int nCmdShow);
HRESULT WINAPI CryptUIViewExpiringCerts(HWND hwndParent,
 PCCERT_CONTEXT *rgpUserCerts, DWORD_PTR cUserCerts,
 PCCERT_CONTEXT *rgpMachineCerts, DWORD_PTR cMachineCerts, DWORD dwFlags);
BOOL WINAPI CryptUIWizImportInternal(DWORD dwFlags, HWND hwndParent,
 LPCWSTR pwszWizardTitle, PCCRYPTUI_WIZ_IMPORT_SRC_INFO pImportSrc,
 HCERTSTORE hDestCertStore);

HRESULT WINAPI CertDllLogMismatchPinRules(LPCWSTR pwszServerName,
 LPCWSTR pwszPinRuleName, PCCERT_CONTEXT pCertContext, DWORD dwErrorStatus,
 DWORD dwFlags, const void *pvPinRules, void *pvReserved);
int WINAPI CertDllProtectedRootMessageBox(void *hRpc,
 PCCERT_CONTEXT pCertContext, DWORD dwAction, UINT uType);
DWORD WINAPI CryptDllProtectPrompt(HWND hwndParent, DWORD dwFlags,
 DWORD dwOperation, void *pPromptInfo);

#endif /* __CRYPTUI_PRIVATE_H__ */
