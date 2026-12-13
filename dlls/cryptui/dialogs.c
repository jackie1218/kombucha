/*
 * CryptUI dialog, property sheet, and wizard exports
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

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "commctrl.h"
#include "prsht.h"
#include "cryptuiapi.h"
#include "cryptuires.h"
#include "cryptui_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(cryptui);

#ifdef _WIN64
C_ASSERT(sizeof(CRYPTUI_VIEWCRL_STRUCTA) == 0x48);
C_ASSERT(sizeof(CRYPTUI_VIEWCRL_STRUCTW) == 0x48);
C_ASSERT(sizeof(CRYPTUI_VIEWCTL_STRUCTA) == 0x58);
C_ASSERT(sizeof(CRYPTUI_VIEWCTL_STRUCTW) == 0x58);
C_ASSERT(sizeof(CRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTA) == 0x58);
C_ASSERT(sizeof(CRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTW) == 0x58);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNATURES_STRUCTA) == 0x78);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNATURES_STRUCTW) == 0x78);
C_ASSERT(sizeof(CRYPTUI_SELECT_CA_STRUCT) == 0x48);
C_ASSERT(sizeof(CRYPTUI_SELECT_POLICY_SERVER_STRUCT) == 0x48);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNERINFO_STRUCTA) == 0x60);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNERINFO_STRUCTW) == 0x60);
#else
C_ASSERT(sizeof(CRYPTUI_VIEWCRL_STRUCTA) == 0x24);
C_ASSERT(sizeof(CRYPTUI_VIEWCRL_STRUCTW) == 0x24);
C_ASSERT(sizeof(CRYPTUI_VIEWCTL_STRUCTA) == 0x2c);
C_ASSERT(sizeof(CRYPTUI_VIEWCTL_STRUCTW) == 0x2c);
C_ASSERT(sizeof(CRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTA) == 0x2c);
C_ASSERT(sizeof(CRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTW) == 0x2c);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNATURES_STRUCTA) == 0x3c);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNATURES_STRUCTW) == 0x3c);
C_ASSERT(sizeof(CRYPTUI_SELECT_CA_STRUCT) == 0x24);
C_ASSERT(sizeof(CRYPTUI_SELECT_POLICY_SERVER_STRUCT) == 0x24);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNERINFO_STRUCTA) == 0x30);
C_ASSERT(sizeof(CRYPTUI_VIEWSIGNERINFO_STRUCTW) == 0x30);
#endif

/* Minimal in-memory dialog template for dynamically constructed property pages */
struct simple_dlg_template
{
    DLGTEMPLATE dlg;
    WORD menu;
    WORD wnd_class;
    WCHAR title[1];
};

static const struct simple_dlg_template empty_page_template =
{
    { DS_CONTROL | WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, 252, 218 },
    0,
    0,
    { 0 }
};

static INT_PTR CALLBACK generic_info_page_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_INITDIALOG:
        return TRUE;
    }
    return FALSE;
}

/***********************************************************************
 *		CryptUIGetCertificatePropertiesPagesW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIGetCertificatePropertiesPagesW(
 PCCRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTW pcvcp, BOOL *pfPropertiesChanged,
 LPPROPSHEETPAGEW *prgpPropSheetPages, DWORD *pcPropSheetPages)
{
    LPPROPSHEETPAGEW pages;

    TRACE("(%p, %p, %p, %p)\n", pcvcp, pfPropertiesChanged, prgpPropSheetPages, pcPropSheetPages);

    if (!pcvcp || !prgpPropSheetPages || !pcPropSheetPages ||
        pcvcp->dwSize != sizeof(*pcvcp) || !pcvcp->pCertContext)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!CommonInit())
        return FALSE;

    pages = LocalAlloc(LPTR, sizeof(PROPSHEETPAGEW));
    if (!pages)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (!cryptui_init_cert_properties_page(&pages[0], pcvcp->pCertContext, pfPropertiesChanged))
    {
        LocalFree(pages);
        return FALSE;
    }

    *prgpPropSheetPages = pages;
    *pcPropSheetPages = 1;
    return TRUE;
}

/***********************************************************************
 *		CryptUIGetCertificatePropertiesPagesA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIGetCertificatePropertiesPagesA(
 PCCRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTA pcvcp, BOOL *pfPropertiesChanged,
 LPPROPSHEETPAGEA *prgpPropSheetPages, DWORD *pcPropSheetPages)
{
    TRACE("(%p, %p, %p, %p)\n", pcvcp, pfPropertiesChanged, prgpPropSheetPages, pcPropSheetPages);

    return CryptUIGetCertificatePropertiesPagesW(
        (PCCRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTW)pcvcp,
        pfPropertiesChanged,
        (LPPROPSHEETPAGEW *)prgpPropSheetPages,
        pcPropSheetPages);
}

/***********************************************************************
 *		CryptUIFreeCertificatePropertiesPagesW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIFreeCertificatePropertiesPagesW(
 LPPROPSHEETPAGEW pPropSheetPages, DWORD cPropSheetPages)
{
    TRACE("(%p, %lu)\n", pPropSheetPages, cPropSheetPages);
    LocalFree(pPropSheetPages);
    return TRUE;
}

/***********************************************************************
 *		CryptUIFreeCertificatePropertiesPagesA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIFreeCertificatePropertiesPagesA(
 LPPROPSHEETPAGEA pPropSheetPages, DWORD cPropSheetPages)
{
    TRACE("(%p, %lu)\n", pPropSheetPages, cPropSheetPages);
    LocalFree(pPropSheetPages);
    return TRUE;
}

/***********************************************************************
 *		CryptUIDlgViewCertificatePropertiesW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewCertificatePropertiesW(
 PCCRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTW pcvcp, BOOL *pfPropertiesChanged)
{
    LPPROPSHEETPAGEW base_pages = NULL, all_pages = NULL;
    DWORD base_count = 0, total_count;
    PROPSHEETHEADERW hdr;
    INT_PTR res;

    TRACE("(%p, %p)\n", pcvcp, pfPropertiesChanged);

    if (!pcvcp || pcvcp->dwSize != sizeof(*pcvcp))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!CommonInit())
        return FALSE;

    if (pfPropertiesChanged)
        *pfPropertiesChanged = FALSE;

    if (pcvcp->cPropSheetPages > 255)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!CryptUIGetCertificatePropertiesPagesW(pcvcp, pfPropertiesChanged, &base_pages, &base_count))
        return FALSE;

    total_count = base_count + pcvcp->cPropSheetPages;
    all_pages = LocalAlloc(LPTR, total_count * sizeof(PROPSHEETPAGEW));
    if (!all_pages)
    {
        CryptUIFreeCertificatePropertiesPagesW(base_pages, base_count);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    memcpy(all_pages, base_pages, base_count * sizeof(PROPSHEETPAGEW));
    if (pcvcp->cPropSheetPages && pcvcp->rgPropSheetPages)
        memcpy(all_pages + base_count, pcvcp->rgPropSheetPages,
               pcvcp->cPropSheetPages * sizeof(PROPSHEETPAGEW));

    memset(&hdr, 0, sizeof(hdr));
    hdr.dwSize = sizeof(hdr);
    hdr.dwFlags = PSH_PROPSHEETPAGE;
    hdr.hwndParent = pcvcp->hwndParent ? pcvcp->hwndParent : GetDesktopWindow();
    hdr.hInstance = cryptui_hinstance;
    hdr.pszCaption = pcvcp->szTitle ? pcvcp->szTitle : MAKEINTRESOURCEW(IDS_CERTIFICATE_PROPERTIES);
    hdr.nPages = total_count;
    hdr.ppsp = all_pages;

    res = PropertySheetW(&hdr);
    LocalFree(all_pages);
    CryptUIFreeCertificatePropertiesPagesW(base_pages, base_count);
    return res >= 0;
}

/***********************************************************************
 *		CryptUIDlgViewCertificatePropertiesA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewCertificatePropertiesA(
 PCCRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTA pcvcp, BOOL *pfPropertiesChanged)
{
    CRYPTUI_VIEWCERTIFICATEPROPERTIES_STRUCTW infoW;
    WCHAR *title = NULL;
    PROPSHEETPAGEW *pages = NULL;
    BOOL ret = FALSE;

    TRACE("(%p, %p)\n", pcvcp, pfPropertiesChanged);

    if (!pcvcp || pcvcp->dwSize != sizeof(*pcvcp))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    memcpy(&infoW, pcvcp, sizeof(infoW));
    if (pcvcp->szTitle)
    {
        title = cryptui_strdupAtoW(pcvcp->szTitle);
        if (!title)
            return FALSE;
        infoW.szTitle = title;
    }
    if (pcvcp->cPropSheetPages && pcvcp->rgPropSheetPages)
    {
        pages = cryptui_prop_sheet_pages_AtoW(pcvcp->rgPropSheetPages, pcvcp->cPropSheetPages);
        if (!pages)
        {
            free(title);
            return FALSE;
        }
        infoW.rgPropSheetPages = pages;
    }

    ret = CryptUIDlgViewCertificatePropertiesW(&infoW, pfPropertiesChanged);

    free(title);
    if (pages)
        cryptui_free_prop_sheet_pages(pages, pcvcp->cPropSheetPages);
    return ret;
}

struct view_signatures_ctx
{
    HCERTSTORE store;
};

static UINT CALLBACK view_signatures_page_callback(HWND hwnd, UINT msg, PROPSHEETPAGEW *page)
{
    if (msg == PSPCB_RELEASE && page && page->lParam)
    {
        struct view_signatures_ctx *ctx = (struct view_signatures_ctx *)page->lParam;

        if (ctx->store)
            CertCloseStore(ctx->store, 0);
        LocalFree(ctx);
        page->lParam = 0;
    }
    return 1;
}

/***********************************************************************
 *		CryptUIGetViewSignaturesPagesW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIGetViewSignaturesPagesW(
 PCCRYPTUI_VIEWSIGNATURES_STRUCTW pcvsw,
 LPPROPSHEETPAGEW *prgpPropSheetPages, DWORD *pcPropSheetPages)
{
    LPPROPSHEETPAGEW pages;
    struct view_signatures_ctx *ctx;

    TRACE("(%p, %p, %p)\n", pcvsw, prgpPropSheetPages, pcPropSheetPages);

    if (!pcvsw || !prgpPropSheetPages || !pcPropSheetPages || pcvsw->dwSize != sizeof(*pcvsw))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (!CommonInit())
        return FALSE;

    ctx = LocalAlloc(LPTR, sizeof(*ctx));
    if (!ctx)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    if (pcvsw->choice == CRYPTUI_VIEWSIGNATURES_BLOB)
    {
        CRYPT_DATA_BLOB blob = pcvsw->u.blob;
        ctx->store = CertOpenStore(CERT_STORE_PROV_PKCS7, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                   0, 0, &blob);
    }
    else if (pcvsw->choice == CRYPTUI_VIEWSIGNATURES_MSG)
    {
        ctx->store = CertOpenStore(CERT_STORE_PROV_MSG, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                   0, 0, pcvsw->u.hMsg);
    }

    pages = LocalAlloc(LPTR, sizeof(PROPSHEETPAGEW));
    if (!pages)
    {
        if (ctx->store)
            CertCloseStore(ctx->store, 0);
        LocalFree(ctx);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    pages[0].dwSize = sizeof(PROPSHEETPAGEW);
    pages[0].dwFlags = PSP_DLGINDIRECT | PSP_USETITLE | PSP_USECALLBACK;
    pages[0].hInstance = cryptui_hinstance;
    pages[0].pResource = &empty_page_template.dlg;
    pages[0].pszTitle = L"Digital Signatures";
    pages[0].pfnDlgProc = generic_info_page_proc;
    pages[0].pfnCallback = view_signatures_page_callback;
    pages[0].lParam = (LPARAM)ctx;

    *prgpPropSheetPages = pages;
    *pcPropSheetPages = 1;
    return TRUE;
}

/***********************************************************************
 *		CryptUIGetViewSignaturesPagesA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIGetViewSignaturesPagesA(
 PCCRYPTUI_VIEWSIGNATURES_STRUCTA pcvsa,
 LPPROPSHEETPAGEA *prgpPropSheetPages, DWORD *pcPropSheetPages)
{
    CRYPTUI_VIEWSIGNATURES_STRUCTW infoW;
    WCHAR *filename = NULL;
    BOOL ret;

    TRACE("(%p, %p, %p)\n", pcvsa, prgpPropSheetPages, pcPropSheetPages);

    if (!pcvsa || pcvsa->dwSize != sizeof(*pcvsa))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    memcpy(&infoW, pcvsa, sizeof(infoW));
    if (pcvsa->szFileName)
    {
        filename = cryptui_strdupAtoW(pcvsa->szFileName);
        if (!filename)
            return FALSE;
        infoW.szFileName = filename;
    }

    ret = CryptUIGetViewSignaturesPagesW(&infoW, (LPPROPSHEETPAGEW *)prgpPropSheetPages, pcPropSheetPages);
    free(filename);
    return ret;
}

/***********************************************************************
 *		CryptUIFreeViewSignaturesPagesW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIFreeViewSignaturesPagesW(
 LPPROPSHEETPAGEW pPropSheetPages, DWORD cPropSheetPages)
{
    TRACE("(%p, %lu)\n", pPropSheetPages, cPropSheetPages);
    LocalFree(pPropSheetPages);
    return TRUE;
}

/***********************************************************************
 *		CryptUIFreeViewSignaturesPagesA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIFreeViewSignaturesPagesA(
 LPPROPSHEETPAGEA pPropSheetPages, DWORD cPropSheetPages)
{
    TRACE("(%p, %lu)\n", pPropSheetPages, cPropSheetPages);
    LocalFree(pPropSheetPages);
    return TRUE;
}

/***********************************************************************
 *		CryptUIDlgViewCRLW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewCRLW(PCCRYPTUI_VIEWCRL_STRUCTW pcvcrl)
{
    LPPROPSHEETPAGEW pages;
    DWORD total_pages;
    PROPSHEETHEADERW hdr;
    INT_PTR res;

    TRACE("(%p)\n", pcvcrl);

    if (!CommonInit())
        return FALSE;

    if (!pcvcrl || pcvcrl->dwSize != sizeof(*pcvcrl) || pcvcrl->cPropSheetPages > 255)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    total_pages = 1 + pcvcrl->cPropSheetPages;
    pages = LocalAlloc(LPTR, total_pages * sizeof(PROPSHEETPAGEW));
    if (!pages)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    pages[0].dwSize = sizeof(PROPSHEETPAGEW);
    pages[0].dwFlags = PSP_DLGINDIRECT | PSP_USETITLE;
    pages[0].hInstance = cryptui_hinstance;
    pages[0].pResource = &empty_page_template.dlg;
    pages[0].pszTitle = L"General";
    pages[0].pfnDlgProc = generic_info_page_proc;
    pages[0].lParam = (LPARAM)pcvcrl;

    if (pcvcrl->cPropSheetPages && pcvcrl->rgPropSheetPages)
        memcpy(pages + 1, pcvcrl->rgPropSheetPages,
               pcvcrl->cPropSheetPages * sizeof(PROPSHEETPAGEW));

    memset(&hdr, 0, sizeof(hdr));
    hdr.dwSize = sizeof(hdr);
    hdr.dwFlags = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW;
    hdr.hwndParent = pcvcrl->hwndParent ? pcvcrl->hwndParent : GetDesktopWindow();
    hdr.hInstance = cryptui_hinstance;
    hdr.pszCaption = pcvcrl->szTitle ? pcvcrl->szTitle : L"Certificate Revocation List";
    hdr.nPages = total_pages;
    hdr.ppsp = pages;

    res = PropertySheetW(&hdr);
    LocalFree(pages);
    return res >= 0;
}

/***********************************************************************
 *		CryptUIDlgViewCRLA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewCRLA(PCCRYPTUI_VIEWCRL_STRUCTA pcvcrl)
{
    CRYPTUI_VIEWCRL_STRUCTW infoW;
    WCHAR *title = NULL;
    PROPSHEETPAGEW *pages = NULL;
    BOOL ret = FALSE;

    TRACE("(%p)\n", pcvcrl);

    if (!pcvcrl || pcvcrl->dwSize != sizeof(*pcvcrl))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    memcpy(&infoW, pcvcrl, sizeof(infoW));
    if (pcvcrl->szTitle)
    {
        title = cryptui_strdupAtoW(pcvcrl->szTitle);
        if (!title)
            return FALSE;
        infoW.szTitle = title;
    }
    if (pcvcrl->cPropSheetPages && pcvcrl->rgPropSheetPages)
    {
        pages = cryptui_prop_sheet_pages_AtoW(pcvcrl->rgPropSheetPages, pcvcrl->cPropSheetPages);
        if (!pages)
        {
            free(title);
            return FALSE;
        }
        infoW.rgPropSheetPages = pages;
    }

    ret = CryptUIDlgViewCRLW(&infoW);

    free(title);
    if (pages)
        cryptui_free_prop_sheet_pages(pages, pcvcrl->cPropSheetPages);
    return ret;
}

/***********************************************************************
 *		CryptUIDlgViewCTLW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewCTLW(PCCRYPTUI_VIEWCTL_STRUCTW pcvctl)
{
    LPPROPSHEETPAGEW pages;
    DWORD total_pages;
    PROPSHEETHEADERW hdr;
    HCERTSTORE msg_store = NULL;
    INT_PTR res;

    TRACE("(%p)\n", pcvctl);

    if (!CommonInit())
        return FALSE;

    if (!pcvctl || pcvctl->dwSize != sizeof(*pcvctl) || pcvctl->cPropSheetPages > 255)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (pcvctl->pCTLContext && pcvctl->pCTLContext->hCryptMsg)
        msg_store = CertOpenStore(CERT_STORE_PROV_MSG, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                                  0, 0, pcvctl->pCTLContext->hCryptMsg);

    total_pages = 1 + pcvctl->cPropSheetPages;
    pages = LocalAlloc(LPTR, total_pages * sizeof(PROPSHEETPAGEW));
    if (!pages)
    {
        if (msg_store)
            CertCloseStore(msg_store, 0);
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    pages[0].dwSize = sizeof(PROPSHEETPAGEW);
    pages[0].dwFlags = PSP_DLGINDIRECT | PSP_USETITLE;
    pages[0].hInstance = cryptui_hinstance;
    pages[0].pResource = &empty_page_template.dlg;
    pages[0].pszTitle = L"General";
    pages[0].pfnDlgProc = generic_info_page_proc;
    pages[0].lParam = (LPARAM)pcvctl;

    if (pcvctl->cPropSheetPages && pcvctl->rgPropSheetPages)
        memcpy(pages + 1, pcvctl->rgPropSheetPages,
               pcvctl->cPropSheetPages * sizeof(PROPSHEETPAGEW));

    memset(&hdr, 0, sizeof(hdr));
    hdr.dwSize = sizeof(hdr);
    hdr.dwFlags = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW;
    hdr.hwndParent = pcvctl->hwndParent ? pcvctl->hwndParent : GetDesktopWindow();
    hdr.hInstance = cryptui_hinstance;
    hdr.pszCaption = pcvctl->szTitle ? pcvctl->szTitle : L"Certificate Trust List";
    hdr.nPages = total_pages;
    hdr.ppsp = pages;

    res = PropertySheetW(&hdr);
    LocalFree(pages);
    if (msg_store)
        CertCloseStore(msg_store, 0);
    return res >= 0;
}

/***********************************************************************
 *		CryptUIDlgViewCTLA (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewCTLA(PCCRYPTUI_VIEWCTL_STRUCTA pcvctl)
{
    CRYPTUI_VIEWCTL_STRUCTW infoW;
    WCHAR *title = NULL;
    PROPSHEETPAGEW *pages = NULL;
    BOOL ret = FALSE;

    TRACE("(%p)\n", pcvctl);

    if (!pcvctl || pcvctl->dwSize != sizeof(*pcvctl))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    memcpy(&infoW, pcvctl, sizeof(infoW));
    if (pcvctl->szTitle)
    {
        title = cryptui_strdupAtoW(pcvctl->szTitle);
        if (!title)
            return FALSE;
        infoW.szTitle = title;
    }
    if (pcvctl->cPropSheetPages && pcvctl->rgPropSheetPages)
    {
        pages = cryptui_prop_sheet_pages_AtoW(pcvctl->rgPropSheetPages, pcvctl->cPropSheetPages);
        if (!pages)
        {
            free(title);
            return FALSE;
        }
        infoW.rgPropSheetPages = pages;
    }

    ret = CryptUIDlgViewCTLW(&infoW);

    free(title);
    if (pages)
        cryptui_free_prop_sheet_pages(pages, pcvctl->cPropSheetPages);
    return ret;
}

/***********************************************************************
 *		CryptUIDlgViewSignerInfoExW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewSignerInfoExW(PCCRYPTUI_VIEWSIGNERINFO_EX_STRUCTW pcvsiEx)
{
    CRYPTUI_VIEWSIGNERINFO_STRUCTW *pcvsi;
    LPPROPSHEETPAGEW pages;
    DWORD total_pages;
    PROPSHEETHEADERW hdr;
    INT_PTR res;

    TRACE("(%p)\n", pcvsiEx);

    if (!CommonInit())
        return FALSE;

    if (!pcvsiEx || !pcvsiEx->cViewSignerInfo || !pcvsiEx->rgpViewSignerInfo ||
        !pcvsiEx->rgpViewSignerInfo[0] ||
        pcvsiEx->rgpViewSignerInfo[0]->dwSize != sizeof(CRYPTUI_VIEWSIGNERINFO_STRUCTW))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    pcvsi = pcvsiEx->rgpViewSignerInfo[0];
    if (pcvsi->cPropSheetPages > 255)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    total_pages = 1 + pcvsi->cPropSheetPages;
    pages = LocalAlloc(LPTR, total_pages * sizeof(PROPSHEETPAGEW));
    if (!pages)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    pages[0].dwSize = sizeof(PROPSHEETPAGEW);
    pages[0].dwFlags = PSP_DLGINDIRECT | PSP_USETITLE;
    pages[0].hInstance = cryptui_hinstance;
    pages[0].pResource = &empty_page_template.dlg;
    pages[0].pszTitle = L"General";
    pages[0].pfnDlgProc = generic_info_page_proc;
    pages[0].lParam = (LPARAM)pcvsi;

    if (pcvsi->cPropSheetPages && pcvsi->rgPropSheetPages)
        memcpy(pages + 1, pcvsi->rgPropSheetPages,
               pcvsi->cPropSheetPages * sizeof(PROPSHEETPAGEW));

    memset(&hdr, 0, sizeof(hdr));
    hdr.dwSize = sizeof(hdr);
    hdr.dwFlags = PSH_PROPSHEETPAGE | PSH_NOAPPLYNOW;
    hdr.hwndParent = pcvsi->hwndParent ? pcvsi->hwndParent : GetDesktopWindow();
    hdr.hInstance = cryptui_hinstance;
    hdr.pszCaption = pcvsi->szTitle ? pcvsi->szTitle : L"Digital Signature Details";
    hdr.nPages = total_pages;
    hdr.ppsp = pages;

    res = PropertySheetW(&hdr);
    LocalFree(pages);
    return res >= 0;
}

/***********************************************************************
 *		CryptUIDlgViewSignerInfoW (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgViewSignerInfoW(CRYPTUI_VIEWSIGNERINFO_STRUCTW *pcvsi)
{
    CRYPTUI_VIEWSIGNERINFO_EX_STRUCTW ex;

    TRACE("(%p)\n", pcvsi);

    ex.cViewSignerInfo = 1;
    ex.rgpViewSignerInfo = &pcvsi;
    return CryptUIDlgViewSignerInfoExW(&ex);
}

/***********************************************************************
 *		CryptUIStartCertMgr (CRYPTUI.@)
 */
void CALLBACK CryptUIStartCertMgr(HWND hwnd, HINSTANCE hinst,
 LPSTR lpszCmdLine, int nCmdShow)
{
    CRYPTUI_CERT_MGR_STRUCT cert_mgr;

    TRACE("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_a(lpszCmdLine), nCmdShow);

    memset(&cert_mgr, 0, sizeof(cert_mgr));
    cert_mgr.dwSize = sizeof(cert_mgr);
    CryptUIDlgCertMgr(&cert_mgr);
}

/***********************************************************************
 *		CryptUIViewExpiringCerts (CRYPTUI.@)
 */
HRESULT WINAPI CryptUIViewExpiringCerts(HWND hwndParent,
 PCCERT_CONTEXT *rgpUserCerts, DWORD_PTR cUserCerts,
 PCCERT_CONTEXT *rgpMachineCerts, DWORD_PTR cMachineCerts, DWORD dwFlags)
{
    TRACE("(%p, %p, %Iu, %p, %Iu, %08lx)\n", hwndParent, rgpUserCerts, cUserCerts,
          rgpMachineCerts, cMachineCerts, dwFlags);

    if ((!rgpUserCerts || !cUserCerts) && (!rgpMachineCerts || !cMachineCerts))
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *		CryptUIDlgFreeCAContext (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgFreeCAContext(PCCRYPTUI_CA_CONTEXT pCAContext)
{
    TRACE("(%p)\n", pCAContext);

    if (pCAContext)
    {
        LocalFree((LPWSTR)pCAContext->pwszCAName);
        LocalFree((LPWSTR)pCAContext->pwszCAMachineName);
        LocalFree((void *)pCAContext);
    }
    return TRUE;
}

/***********************************************************************
 *		CryptUIDlgSelectCA (CRYPTUI.@)
 */
PCCRYPTUI_CA_CONTEXT WINAPI CryptUIDlgSelectCA(
 PCCRYPTUI_SELECT_CA_STRUCT pCryptUISelectCA)
{
    TRACE("(%p)\n", pCryptUISelectCA);

    if (!pCryptUISelectCA || pCryptUISelectCA->dwSize != sizeof(*pCryptUISelectCA))
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    if (!CommonInit())
        return NULL;

    SetLastError(ERROR_CANCELLED);
    return NULL;
}

/***********************************************************************
 *		CryptUIDlgFreePolicyServerContext (CRYPTUI.@)
 */
BOOL WINAPI CryptUIDlgFreePolicyServerContext(
 PCCRYPTUI_POLICY_SERVER_CONTEXT pPolicyServerContext)
{
    TRACE("(%p)\n", pPolicyServerContext);

    if (pPolicyServerContext)
    {
        LocalFree((LPWSTR)pPolicyServerContext->pwszFriendlyName);
        LocalFree((LPWSTR)pPolicyServerContext->pwszPolicyServerId);
        LocalFree((LPWSTR)pPolicyServerContext->pwszPolicyServerUrl);
        LocalFree((void *)pPolicyServerContext);
    }
    return TRUE;
}

/***********************************************************************
 *		CryptUIDlgSelectPolicyServer (CRYPTUI.@)
 */
PCCRYPTUI_POLICY_SERVER_CONTEXT WINAPI CryptUIDlgSelectPolicyServer(
 PCCRYPTUI_SELECT_POLICY_SERVER_STRUCT pSelectPolicyServer)
{
    TRACE("(%p)\n", pSelectPolicyServer);

    if (!pSelectPolicyServer || pSelectPolicyServer->dwSize != sizeof(*pSelectPolicyServer))
    {
        SetLastError(E_INVALIDARG);
        return NULL;
    }

    if (!CommonInit())
        return NULL;

    SetLastError(ERROR_CANCELLED);
    return NULL;
}

/***********************************************************************
 *		CryptUIDlgAddPolicyServerWithPriority (CRYPTUI.@)
 */
HRESULT WINAPI CryptUIDlgAddPolicyServerWithPriority(HWND hwndParent, DWORD dwFlags,
 DWORD dwAuthFlags, void *pvReserved1, LPCWSTR pwszUrl, DWORD dwAuthType,
 LPWSTR *ppwszOutUrl, DWORD *pdwOutAuthType, DWORD *pdwOutFlags,
 LPWSTR *ppwszOutFriendlyName, LPWSTR *ppwszOutId, DWORD *pdwOutPriority)
{
    TRACE("(%p, %08lx, %08lx, %p, %s, %lu, %p, %p, %p, %p, %p, %p)\n",
          hwndParent, dwFlags, dwAuthFlags, pvReserved1, debugstr_w(pwszUrl),
          dwAuthType, ppwszOutUrl, pdwOutAuthType, pdwOutFlags,
          ppwszOutFriendlyName, ppwszOutId, pdwOutPriority);

    if (!ppwszOutUrl || !pdwOutAuthType || !pdwOutFlags ||
        !ppwszOutFriendlyName || !ppwszOutId)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/***********************************************************************
 *		CryptUIDlgAddPolicyServer (CRYPTUI.@)
 */
HRESULT WINAPI CryptUIDlgAddPolicyServer(HWND hwndParent, DWORD dwFlags,
 DWORD dwAuthFlags, void *pvReserved1, LPCWSTR pwszUrl, DWORD dwAuthType,
 LPWSTR *ppwszOutUrl, DWORD *pdwOutAuthType, DWORD *pdwOutFlags,
 LPWSTR *ppwszOutFriendlyName, LPWSTR *ppwszOutId)
{
    return CryptUIDlgAddPolicyServerWithPriority(hwndParent, dwFlags, dwAuthFlags,
        pvReserved1, pwszUrl, dwAuthType, ppwszOutUrl, pdwOutAuthType, pdwOutFlags,
        ppwszOutFriendlyName, ppwszOutId, NULL);
}

/***********************************************************************
 *		CryptUIDlgPropertyPolicy (CRYPTUI.@)
 */
HRESULT WINAPI CryptUIDlgPropertyPolicy(HWND hwndParent, BOOL fReadOnly,
 DWORD dwFlags, LPCWSTR pwszTitle, void *pvPolicy, DWORD dwPolicyFlags,
 void *pvPolicyList, DWORD cPolicyList, DWORD *pdwOutFlags,
 void *pvReserved1, void *pvReserved2)
{
    TRACE("(%p, %d, %08lx, %s, %p, %08lx, %p, %lu, %p, %p, %p)\n",
          hwndParent, fReadOnly, dwFlags, debugstr_w(pwszTitle), pvPolicy,
          dwPolicyFlags, pvPolicyList, cPolicyList, pdwOutFlags, pvReserved1, pvReserved2);

    if (!pvPolicyList || !cPolicyList)
        return E_INVALIDARG;

    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/***********************************************************************
 *		CryptUIWizFreeDigitalSignContext (CRYPTUI.@)
 */
BOOL WINAPI CryptUIWizFreeDigitalSignContext(
 PCRYPTUI_WIZ_DIGITAL_SIGN_CONTEXT pSignContext)
{
    TRACE("(%p)\n", pSignContext);

    if (!pSignContext)
        return TRUE;

    LocalFree(pSignContext->pbBlob);
    LocalFree(pSignContext);
    return TRUE;
}

/***********************************************************************
 *		CryptUIWizBuildCTL (CRYPTUI.@)
 */
BOOL WINAPI CryptUIWizBuildCTL(DWORD dwFlags, HWND hwndParent,
 LPCWSTR pwszWizardTitle, PCCRYPTUI_WIZ_BUILDCTL_SRC_INFO pBuildCTLSrc,
 HCERTSTORE hCertStore, PCCTL_CONTEXT *ppCTLContext)
{
    TRACE("(%08lx, %p, %s, %p, %p, %p)\n", dwFlags, hwndParent,
          debugstr_w(pwszWizardTitle), pBuildCTLSrc, hCertStore, ppCTLContext);

    if (ppCTLContext)
        *ppCTLContext = NULL;

    if (!pBuildCTLSrc)
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (pBuildCTLSrc->dwSize != sizeof(*pBuildCTLSrc))
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    if (pBuildCTLSrc->dwSourceChoice == CRYPTUI_WIZ_BUILDCTL_SRC_EXISTING_CTL_CONTEXT)
    {
        if (!pBuildCTLSrc->pCTLContext)
        {
            SetLastError(E_INVALIDARG);
            return FALSE;
        }
        if (hCertStore)
            return CertAddCTLContextToStore(hCertStore, pBuildCTLSrc->pCTLContext,
                                            CERT_STORE_ADD_REPLACE_EXISTING, ppCTLContext);
        if (ppCTLContext)
            *ppCTLContext = CertDuplicateCTLContext(pBuildCTLSrc->pCTLContext);
        return TRUE;
    }

    if (pBuildCTLSrc->dwSourceChoice == CRYPTUI_WIZ_BUILDCTL_SRC_NEW_CTL_INFO)
    {
        if (!pBuildCTLSrc->pNewCTLInfo ||
            pBuildCTLSrc->pNewCTLInfo->dwSize != sizeof(*pBuildCTLSrc->pNewCTLInfo))
        {
            SetLastError(E_INVALIDARG);
            return FALSE;
        }
    }
    else
    {
        SetLastError(E_INVALIDARG);
        return FALSE;
    }

    SetLastError((dwFlags & CRYPTUI_WIZ_NO_UI) ? ERROR_NOT_SUPPORTED : ERROR_CANCELLED);
    return FALSE;
}

/***********************************************************************
 *		CryptUIWizImportInternal (CRYPTUI.@)
 */
BOOL WINAPI CryptUIWizImportInternal(DWORD dwFlags, HWND hwndParent,
 LPCWSTR pwszWizardTitle, PCCRYPTUI_WIZ_IMPORT_SRC_INFO pImportSrc,
 HCERTSTORE hDestCertStore)
{
    TRACE("(%08lx, %p, %s, %p, %p)\n", dwFlags, hwndParent,
          debugstr_w(pwszWizardTitle), pImportSrc, hDestCertStore);

    return CryptUIWizImport(dwFlags, hwndParent, pwszWizardTitle, pImportSrc, hDestCertStore);
}
