/*
 * Crypto Shell Extensions
 *
 * Copyright 2014 Austin English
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
#include "winnls.h"
#include "wincrypt.h"
#include "winuser.h"
#include "cryptuiapi.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(cryptext);

static inline WCHAR *strdupAW(const char *src)
{
    WCHAR *dst = NULL;
    if (src)
    {
        int len = MultiByteToWideChar(CP_ACP, 0, src, -1, NULL, 0);
        dst = malloc(len * sizeof(WCHAR));
        if (dst) MultiByteToWideChar(CP_ACP, 0, src, -1, dst, len);
    }
    return dst;
}

/***********************************************************************
 * CryptExtAddPFXW (CRYPTEXT.@)
 */
HRESULT WINAPI CryptExtAddPFXW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("stub: (%p, %p, %s, %lu)\n", hwnd, hinst, debugstr_w(filename), showcmd);
    if (!filename)
        return E_FAIL;
    return E_NOTIMPL;
}

/***********************************************************************
 * CryptExtAddPFX (CRYPTEXT.@)
 */
HRESULT WINAPI CryptExtAddPFX(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    HRESULT hr;
    LPWSTR filenameW;

    TRACE("(%p, %p, %s, %lu)\n", hwnd, hinst, debugstr_a(filename), showcmd);

    if (!filename)
        return E_FAIL;

    filenameW = strdupAW(filename);
    if (!filenameW)
        return E_OUTOFMEMORY;

    hr = CryptExtAddPFXW(hwnd, hinst, filenameW, showcmd);
    free(filenameW);
    return hr;
}

/***********************************************************************
 * CryptExtOpenCERW (CRYPTEXT.@)
 */
HRESULT WINAPI CryptExtOpenCERW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    PCCERT_CONTEXT ctx;
    CRYPTUI_VIEWCERTIFICATE_STRUCTW info;

    TRACE("(%p, %p, %s, %lu)\n", hwnd, hinst, debugstr_w(filename), showcmd);

    if (!CryptQueryObject(CERT_QUERY_OBJECT_FILE, filename, CERT_QUERY_CONTENT_FLAG_CERT,
                          CERT_QUERY_FORMAT_FLAG_ALL, 0, NULL, NULL, NULL, NULL, NULL,
                          (const void **)&ctx))
    {
        /* FIXME: move to the resources */
        MessageBoxW(NULL, L"This is not a valid certificate", filename, MB_OK | MB_ICONERROR);
        return S_OK; /* according to the tests */
    }

    memset(&info, 0, sizeof(info));
    info.dwSize = sizeof(info);
    info.hwndParent = hwnd;
    info.pCertContext = ctx;
    CryptUIDlgViewCertificateW(&info, NULL);
    CertFreeCertificateContext(ctx);

    return S_OK;
}

/***********************************************************************
 * CryptExtOpenCER (CRYPTEXT.@)
 */
HRESULT WINAPI CryptExtOpenCER(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    HRESULT hr;
    LPWSTR filenameW;

    TRACE("(%p, %p, %s, %lu)\n", hwnd, hinst, debugstr_a(filename), showcmd);

    filenameW = strdupAW(filename);
    hr = CryptExtOpenCERW(hwnd, hinst, filenameW, showcmd);
    free(filenameW);
    return hr;
}

static HRESULT cryptext_call_w(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd,
                               HRESULT (WINAPI *fn)(HWND, HINSTANCE, LPCWSTR, DWORD))
{
    WCHAR *filenameW;
    HRESULT hr;

    if (!filename) return E_FAIL;
    if (!(filenameW = strdupAW(filename))) return E_OUTOFMEMORY;
    hr = fn(hwnd, hinst, filenameW, showcmd);
    free(filenameW);
    return hr;
}

HRESULT WINAPI CryptExtAddCERW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddCER(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtAddCERW);
}

HRESULT WINAPI CryptExtAddCERMachineOnlyAndHwndW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddCRLW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddCRL(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtAddCRLW);
}

HRESULT WINAPI CryptExtAddCTLW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddCTL(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtAddCTLW);
}

HRESULT WINAPI CryptExtAddP7RW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddP7R(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtAddP7RW);
}

HRESULT WINAPI CryptExtAddPFXMachineOnlyAndHwndW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddSPCW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtAddSPC(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtAddSPCW);
}

HRESULT WINAPI CryptExtOpenCATW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtOpenCAT(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenCATW);
}

HRESULT WINAPI CryptExtOpenCRLW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtOpenCRL(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenCRLW);
}

HRESULT WINAPI CryptExtOpenCTLW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtOpenCTL(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenCTLW);
}

HRESULT WINAPI CryptExtOpenPKCS7W(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtOpenPKCS7(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenPKCS7W);
}

HRESULT WINAPI CryptExtOpenP7RW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    return CryptExtOpenPKCS7W(hwnd, hinst, filename, showcmd);
}

HRESULT WINAPI CryptExtOpenP7R(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenP7RW);
}

HRESULT WINAPI CryptExtOpenPFXW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    return CryptExtAddPFXW(hwnd, hinst, filename, showcmd);
}

HRESULT WINAPI CryptExtOpenPFX(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenPFXW);
}

HRESULT WINAPI CryptExtOpenSTRW(HWND hwnd, HINSTANCE hinst, LPCWSTR filename, DWORD showcmd)
{
    FIXME("(%p, %p, %s, %lu): stub\n", hwnd, hinst, debugstr_w(filename), showcmd);
    return filename ? E_NOTIMPL : E_FAIL;
}

HRESULT WINAPI CryptExtOpenSTR(HWND hwnd, HINSTANCE hinst, LPCSTR filename, DWORD showcmd)
{
    return cryptext_call_w(hwnd, hinst, filename, showcmd, CryptExtOpenSTRW);
}

HRESULT WINAPI I_InvokeCommand(void *ctx, void *verb, DWORD flags)
{
    FIXME("(%p, %p, %#lx): stub\n", ctx, verb, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
