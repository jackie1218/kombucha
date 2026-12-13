/*
 * Implementation of the Active Directory Service Interface
 *
 * Copyright 2005 Detlef Riekenberg
 * Copyright 2019 Dmitry Timoshkov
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "winuser.h"

#include "objbase.h"
#include "initguid.h"
#include "iads.h"
#include "adshlp.h"
#include "adserr.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(activeds);

/*****************************************************
 * ADsGetObject     [ACTIVEDS.3]
 */
HRESULT WINAPI ADsGetObject(LPCWSTR path, REFIID riid, void **obj)
{
    HRESULT hr;

    TRACE("(%s, %s, %p)\n", debugstr_w(path), wine_dbgstr_guid(riid), obj);

    hr = ADsOpenObject(path, NULL, NULL, ADS_SECURE_AUTHENTICATION, riid, obj);
    if (hr != S_OK && hr != E_ADS_BAD_PATHNAME)
        hr = ADsOpenObject(path, NULL, NULL, 0, riid, obj);
    return hr;
}

/*****************************************************
 * ADsBuildEnumerator    [ACTIVEDS.4]
 */
HRESULT WINAPI ADsBuildEnumerator(IADsContainer * pADsContainer, IEnumVARIANT** ppEnumVariant)
{
    FIXME("(%p)->(%p)!stub\n",pADsContainer, ppEnumVariant);
    return E_NOTIMPL;
}

/*****************************************************
 * ADsFreeEnumerator     [ACTIVEDS.5]
 */
HRESULT WINAPI ADsFreeEnumerator(IEnumVARIANT* pEnumVariant)
{
    FIXME("(%p)!stub\n",pEnumVariant);
    return E_NOTIMPL;
}

/*****************************************************
 * ADsEnumerateNext     [ACTIVEDS.6]
 */
HRESULT WINAPI ADsEnumerateNext(IEnumVARIANT* pEnumVariant, ULONG cElements, VARIANT* pvar, ULONG * pcElementsFetched)
{
    FIXME("(%p)->(%lu, %p, %p)!stub\n",pEnumVariant, cElements, pvar, pcElementsFetched);
    return E_NOTIMPL;
}

/*****************************************************
 * ADsBuildVarArrayStr     [ACTIVEDS.7]
 */
HRESULT WINAPI ADsBuildVarArrayStr(LPWSTR *str, DWORD count, VARIANT *var)
{
    HRESULT hr;
    SAFEARRAY *sa;
    LONG idx, end = count;

    TRACE("(%p, %lu, %p)\n", str, count, var);

    if (!var) return E_ADS_BAD_PARAMETER;

    sa = SafeArrayCreateVector(VT_VARIANT, 0, count);
    if (!sa) return E_OUTOFMEMORY;

    VariantInit(var);
    for (idx = 0; idx < end; idx++)
    {
        VARIANT item;

        V_VT(&item) = VT_BSTR;
        V_BSTR(&item) = SysAllocString(str[idx]);
        if (!V_BSTR(&item))
        {
            hr = E_OUTOFMEMORY;
            goto fail;
        }

        hr = SafeArrayPutElement(sa, &idx, &item);
        SysFreeString(V_BSTR(&item));
        if (hr != S_OK) goto fail;
    }

    V_VT(var) = VT_ARRAY | VT_VARIANT;
    V_ARRAY(var) = sa;
    return S_OK;

fail:
    SafeArrayDestroy(sa);
    return hr;
}

/*****************************************************
 * ADsBuildVarArrayInt     [ACTIVEDS.8]
 */
HRESULT WINAPI ADsBuildVarArrayInt(LPDWORD values, DWORD count, VARIANT* var)
{
    HRESULT hr;
    SAFEARRAY *sa;
    LONG idx, end = count;

    TRACE("(%p, %lu, %p)\n", values, count, var);

    if (!var) return E_ADS_BAD_PARAMETER;

    sa = SafeArrayCreateVector(VT_VARIANT, 0, count);
    if (!sa) return E_OUTOFMEMORY;

    VariantInit(var);
    for (idx = 0; idx < end; idx++)
    {
        VARIANT item;

        V_VT(&item) = VT_I4;
        V_UI4(&item) = values[idx];

        hr = SafeArrayPutElement(sa, &idx, &item);
        if (hr != S_OK)
        {
            SafeArrayDestroy(sa);
            return hr;
        }
    }

    V_VT(var) = VT_ARRAY | VT_VARIANT;
    V_ARRAY(var) = sa;
    return S_OK;
}

/*****************************************************
 * ADsOpenObject     [ACTIVEDS.9]
 */
HRESULT WINAPI ADsOpenObject(LPCWSTR path, LPCWSTR user, LPCWSTR password, DWORD reserved, REFIID riid, void **obj)
{
    HRESULT hr;
    HKEY hkey, hprov;
    WCHAR provider[MAX_PATH], progid[MAX_PATH];
    DWORD idx = 0;

    TRACE("(%s,%s,%lu,%s,%p)\n", debugstr_w(path), debugstr_w(user), reserved, debugstr_guid(riid), obj);

    if (!path || !riid || !obj)
        return E_INVALIDARG;

    hr = E_FAIL;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\ADs\\Providers", 0, KEY_READ, &hkey))
        return hr;

    for (;;)
    {
        if (RegEnumKeyW(hkey, idx++, provider, ARRAY_SIZE(provider)))
            break;

        TRACE("provider %s\n", debugstr_w(provider));

        if (!wcsnicmp(path, provider, wcslen(provider)) && path[wcslen(provider)] == ':')
        {
            LONG size;

            if (RegOpenKeyExW(hkey, provider, 0, KEY_READ, &hprov))
                break;

            size = ARRAY_SIZE(progid);
            if (!RegQueryValueW(hprov, NULL, progid, &size))
            {
                CLSID clsid;

                if (CLSIDFromProgID(progid, &clsid) == S_OK)
                {
                    IADsOpenDSObject *adsopen;
                    IDispatch *disp;

                    TRACE("ns %s => clsid %s\n", debugstr_w(progid), wine_dbgstr_guid(&clsid));
                    if (CoCreateInstance(&clsid, 0, CLSCTX_INPROC_SERVER, &IID_IADsOpenDSObject, (void **)&adsopen) == S_OK)
                    {
                        BSTR bpath, buser, bpassword;

                        bpath = SysAllocString(path);
                        buser = SysAllocString(user);
                        bpassword = SysAllocString(password);

                        hr = IADsOpenDSObject_OpenDSObject(adsopen, bpath, buser, bpassword, reserved, &disp);
                        if (hr == S_OK)
                        {
                            hr = IDispatch_QueryInterface(disp, riid, obj);
                            IDispatch_Release(disp);
                        }

                        SysFreeString(bpath);
                        SysFreeString(buser);
                        SysFreeString(bpassword);

                        IADsOpenDSObject_Release(adsopen);
                    }
                }
            }

            RegCloseKey(hprov);
            break;
        }
    }

    RegCloseKey(hkey);

    return hr;
}

/*****************************************************
 * ADsSetLastError    [ACTIVEDS.12]
 */
VOID WINAPI ADsSetLastError(DWORD dwErr, LPWSTR pszError, LPWSTR pszProvider)
{
    FIXME("(%ld,%p,%p)!stub\n", dwErr, pszError, pszProvider);
}

/*****************************************************
 * ADsGetLastError    [ACTIVEDS.13]
 */
HRESULT WINAPI ADsGetLastError(LPDWORD perror, LPWSTR errorbuf, DWORD errorbuflen, LPWSTR namebuf, DWORD namebuflen)
{
    FIXME("(%p,%p,%ld,%p,%ld)!stub\n", perror, errorbuf, errorbuflen, namebuf, namebuflen);
    return E_NOTIMPL;
}

/*****************************************************
 * AllocADsMem             [ACTIVEDS.14]
 */
LPVOID WINAPI AllocADsMem(DWORD cb)
{
    return malloc(cb);
}

/*****************************************************
 * FreeADsMem             [ACTIVEDS.15]
 */
BOOL WINAPI FreeADsMem(LPVOID pMem)
{
    free(pMem);
    return TRUE;
}

/*****************************************************
 * ReallocADsMem             [ACTIVEDS.16]
 */
LPVOID WINAPI ReallocADsMem(LPVOID pOldMem, DWORD cbOld, DWORD cbNew)
{
    return realloc(pOldMem, cbNew);
}

/*****************************************************
 * AllocADsStr             [ACTIVEDS.17]
 */
LPWSTR WINAPI AllocADsStr(LPWSTR pStr)
{
    TRACE("(%p)\n", pStr);
    return wcsdup(pStr);
}

/*****************************************************
 * FreeADsStr             [ACTIVEDS.18]
 */
BOOL WINAPI FreeADsStr(LPWSTR pStr)
{
    TRACE("(%p)\n", pStr);

    return FreeADsMem(pStr);
}

/*****************************************************
 * ReallocADsStr             [ACTIVEDS.19]
 */
BOOL WINAPI ReallocADsStr(LPWSTR *ppStr, LPWSTR pStr)
{
    FIXME("(%p,%p)!stub\n",*ppStr, pStr);
    return FALSE;
}

/*****************************************************
 * ADsEncodeBinaryData     [ACTIVEDS.20]
 */
HRESULT WINAPI ADsEncodeBinaryData(PBYTE pbSrcData, DWORD dwSrcLen, LPWSTR *ppszDestData)
{
    FIXME("(%p,%ld,%p)!stub\n", pbSrcData, dwSrcLen, *ppszDestData);
    return E_NOTIMPL;
}

static int hex_digit_val(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

HRESULT WINAPI ADsDecodeBinaryData(LPCWSTR src_data, PBYTE *dest_data, ULONG *dest_len)
{
    const WCHAR *p;
    ULONG count = 0;
    BYTE *buf, *dst;

    TRACE("(%s, %p, %p)\n", debugstr_w(src_data), dest_data, dest_len);

    if (dest_data) *dest_data = NULL;
    if (dest_len) *dest_len = 0;
    if (!src_data || !dest_data || !dest_len)
        return E_FAIL;

    for (p = src_data; *p; p++)
    {
        if (*p == '\\')
        {
            if (hex_digit_val(p[1]) < 0 || hex_digit_val(p[2]) < 0)
                return E_FAIL;
            p += 2;
        }
        count++;
    }

    if (!(buf = AllocADsMem(count ? count : 1)))
        return E_OUTOFMEMORY;

    dst = buf;
    for (p = src_data; *p; p++)
    {
        if (*p == '\\')
        {
            *dst++ = (BYTE)((hex_digit_val(p[1]) << 4) | hex_digit_val(p[2]));
            p += 2;
        }
        else
            *dst++ = (BYTE)*p;
    }

    *dest_data = buf;
    *dest_len = count;
    return S_OK;
}

HRESULT WINAPI PropVariantToAdsType(VARIANT *variant, DWORD num_variant,
        PADSVALUE *ads_values, DWORD *num_values)
{
    FIXME("(%p, %lu, %p, %p) stub\n", variant, num_variant, ads_values, num_values);
    if (ads_values) *ads_values = NULL;
    if (num_values) *num_values = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI AdsTypeToPropVariant(PADSVALUE ads_values, DWORD num_values, VARIANT *variant)
{
    FIXME("(%p, %lu, %p) stub\n", ads_values, num_values, variant);
    return E_NOTIMPL;
}

void WINAPI AdsFreeAdsValues(PADSVALUE ads_values, DWORD num_values)
{
    TRACE("(%p, %lu)\n", ads_values, num_values);
    FreeADsMem(ads_values);
}

HRESULT WINAPI AdsTypeToPropVariant2(PADSVALUE ads_values, DWORD num_values, VARIANT *variant,
        LPCWSTR server_name, void *creds, BOOL nt_ds, BOOL force_nt_ds)
{
    FIXME("(%p, %lu, %p, %s, %p, %d, %d) stub\n",
            ads_values, num_values, variant, debugstr_w(server_name), creds, nt_ds, force_nt_ds);
    return E_NOTIMPL;
}

HRESULT WINAPI PropVariantToAdsType2(VARIANT *variant, DWORD num_variant, PADSVALUE *ads_values,
        DWORD *num_values, LPCWSTR server_name, void *creds, BOOL nt_ds, BOOL force_nt_ds)
{
    FIXME("(%p, %lu, %p, %p, %s, %p, %d, %d) stub\n",
            variant, num_variant, ads_values, num_values, debugstr_w(server_name),
            creds, nt_ds, force_nt_ds);
    if (ads_values) *ads_values = NULL;
    if (num_values) *num_values = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertSecDescriptorToVariant(LPCWSTR server_name, void *creds,
        PSECURITY_DESCRIPTOR sd, VARIANT *var_sd, BOOL nt_ds, BOOL force_nt_ds)
{
    FIXME("(%s, %p, %p, %p, %d, %d) stub\n",
            debugstr_w(server_name), creds, sd, var_sd, nt_ds, force_nt_ds);
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertSecurityDescriptorToSecDes(LPCWSTR server_name, void *creds,
        void *sec_des, PSECURITY_DESCRIPTOR *sd, DWORD *sd_len,
        BOOL nt_ds, BOOL force_nt_ds)
{
    FIXME("(%s, %p, %p, %p, %p, %d, %d) stub\n",
            debugstr_w(server_name), creds, sec_des, sd, sd_len, nt_ds, force_nt_ds);
    if (sd) *sd = NULL;
    if (sd_len) *sd_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI BinarySDToSecurityDescriptor(PSECURITY_DESCRIPTOR sd, VARIANT *var_sd,
        LPCWSTR server_name, LPCWSTR user_name, LPCWSTR password, DWORD flags)
{
    FIXME("(%p, %p, %s, %s, %p, %#lx) stub\n",
            sd, var_sd, debugstr_w(server_name), debugstr_w(user_name), password, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI SecurityDescriptorToBinarySD(VARIANT var_sd, PSECURITY_DESCRIPTOR *sd,
        DWORD *sd_len, LPCWSTR server_name, LPCWSTR user_name, LPCWSTR password, DWORD flags)
{
    FIXME("(%p, %p, %s, %s, %p, %#lx) stub\n",
            sd, sd_len, debugstr_w(server_name), debugstr_w(user_name), password, flags);
    if (sd) *sd = NULL;
    if (sd_len) *sd_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertTrusteeToSid(LPCWSTR server_name, void *creds, LPCWSTR trustee,
        PSID *sid, DWORD *sid_size, BOOL nt_ds, BOOL force_nt_ds)
{
    FIXME("(%s, %p, %s, %p, %p, %d, %d) stub\n",
            debugstr_w(server_name), creds, debugstr_w(trustee), sid, sid_size, nt_ds, force_nt_ds);
    if (sid) *sid = NULL;
    if (sid_size) *sid_size = 0;
    return E_NOTIMPL;
}
