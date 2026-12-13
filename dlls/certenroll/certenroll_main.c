/*
 * Certificate Enrollment Control (certenroll.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include "wincrypt.h"
#include "objbase.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(certenroll);

/* =========================================================================
 * COM / WinRT & DLL entry points
 * ========================================================================= */

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_INVALIDARG;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(void *class_id, void **factory)
{
    FIXME("(%p, %p) stub\n", class_id, factory);
    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    FIXME("() stub\n");
    return S_OK;
}

/* =========================================================================
 * Certificate audit logging helpers
 * ========================================================================= */

HRESULT WINAPI LogCertReplace(PCCERT_CONTEXT old_cert, PCCERT_CONTEXT new_cert,
                              const void *store_info, DWORD flags)
{
    TRACE("(%p, %p, %p, %#lx)\n", old_cert, new_cert, store_info, flags);
    if (!old_cert && !new_cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertDelete(PCCERT_CONTEXT cert, DWORD flags)
{
    TRACE("(%p, %#lx)\n", cert, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertArchive(PCCERT_CONTEXT cert, DWORD flags)
{
    TRACE("(%p, %#lx)\n", cert, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertExpire(PCCERT_CONTEXT cert, const void *info, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", cert, info, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertInstall(PCCERT_CONTEXT cert, DWORD flags)
{
    TRACE("(%p, %#lx)\n", cert, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertCopy(PCCERT_CONTEXT cert, DWORD flags)
{
    TRACE("(%p, %#lx)\n", cert, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertImport(PCCERT_CONTEXT cert, DWORD flags)
{
    TRACE("(%p, %#lx)\n", cert, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI LogCertExport(PCCERT_CONTEXT cert, DWORD flags)
{
    TRACE("(%p, %#lx)\n", cert, flags);
    if (!cert) return E_INVALIDARG;
    return S_OK;
}

/* =========================================================================
 * PFX import & Logon certificate enrollment APIs
 * ========================================================================= */

HRESULT WINAPI ImportPFXToProvider(HWND parent, const CRYPT_DATA_BLOB *pfx, const WCHAR *password,
                                   const WCHAR *provider_name, DWORD provider_type,
                                   const WCHAR *reader_name, DWORD flags, DWORD cert_flags,
                                   DWORD *out_count, void **out_data, void *reserved1,
                                   void *reserved2)
{
    FIXME("(%p, %p, %p, %s, %lu, %s, %#lx, %#lx, %p, %p, %p, %p) stub\n",
          parent, pfx, password, debugstr_w(provider_name), provider_type,
          debugstr_w(reader_name), flags, cert_flags, out_count, out_data, reserved1, reserved2);

    if (out_count) *out_count = 0;
    if (out_data) *out_data = NULL;
    if (!pfx || !pfx->pbData || !pfx->cbData) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ImportPFXToProviderFreeData(DWORD count, void *data)
{
    TRACE("(%lu, %p)\n", count, data);
    if (data)
        LocalFree(data);
    return S_OK;
}

HRESULT WINAPI IsLogonCertificateTemplateAvailable(BOOL *available)
{
    FIXME("(%p) stub\n", available);
    if (!available) return E_INVALIDARG;
    *available = FALSE;
    return S_OK;
}

HRESULT WINAPI CreateLogonCertificateRequest(const WCHAR *template_name, DWORD flags,
                                             void *key_info, BYTE **request_out,
                                             DWORD *request_len)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(template_name), flags,
          key_info, request_out, request_len);
    if (request_out) *request_out = NULL;
    if (request_len) *request_len = 0;
    if (!template_name) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI InstallLogonCertificateResponse(const WCHAR *template_name, DWORD flags,
                                               const BYTE *response, DWORD response_len,
                                               void *reserved1, void *reserved2)
{
    FIXME("(%s, %#lx, %p, %lu, %p, %p) stub\n", debugstr_w(template_name), flags,
          response, response_len, reserved1, reserved2);
    if (!response || !response_len) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DeleteLogonCertificateRequest(const WCHAR *request_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(request_id), flags);
    if (!request_id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI UpdateMachinePolicyConfigurationForTemplate(const WCHAR *template_name)
{
    FIXME("(%s) stub\n", debugstr_w(template_name));
    if (!template_name) return E_INVALIDARG;
    return S_OK;
}

/* =========================================================================
 * Ordinal-only internal exports
 * ========================================================================= */

HRESULT WINAPI certenroll_ord_15(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_16(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_18(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_19(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_20(void)
{
    FIXME("() stub\n");
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_21(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_22(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_23(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_24(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_25(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_26(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_27(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_28(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_29(void *a1, void *a2, void *a3, void *a4,
                                 void *a5, void *a6, void *a7, void *a8)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7, a8);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_30(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_31(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_36(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_37(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_38(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_43(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_44(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_47(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_48(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI certenroll_ord_54(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6);
    return E_NOTIMPL;
}
