/*
 *
 * Copyright 2008 Alistair Leslie-Hughes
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "wine/debug.h"

#include "slpublic.h"
#include "slerror.h"

WINE_DEFAULT_DEBUG_CHANNEL(slc);

HRESULT WINAPI SLGetWindowsInformation(LPCWSTR name, SLDATATYPE *type, UINT *val, LPBYTE *size)
{
    FIXME("(%s %p %p %p) stub\n", debugstr_w(name), type, val, size );

    return SL_E_RIGHT_NOT_GRANTED;
}

HRESULT WINAPI SLGetWindowsInformationDWORD(LPCWSTR lpszValueName, LPDWORD pdwValue)
{
    UNICODE_STRING nameW;
    NTSTATUS status;
    ULONG type, len;

    TRACE("(%s)\n", debugstr_w(lpszValueName) );

    if (!lpszValueName || !pdwValue)
        return E_INVALIDARG;
    if (!lpszValueName[0])
        return SL_E_RIGHT_NOT_GRANTED;

    RtlInitUnicodeString( &nameW, lpszValueName );
    status = NtQueryLicenseValue( &nameW, &type, pdwValue, sizeof(DWORD), &len );

    if (status == STATUS_OBJECT_NAME_NOT_FOUND)
        return SL_E_VALUE_NOT_FOUND;
    if ((!status || status == STATUS_BUFFER_TOO_SMALL) && (type != REG_DWORD))
        return SL_E_DATATYPE_MISMATCHED;

    return status ? E_FAIL : S_OK;
}

HRESULT WINAPI SLConsumeRight(HSLC hslc, const SLID *app_id, const SLID *sku_id,
        LPCWSTR right_name, PVOID reserved)
{
    FIXME("(%p, %s, %s, %s, %p) stub\n", hslc, wine_dbgstr_guid(app_id),
            wine_dbgstr_guid(sku_id), debugstr_w(right_name), reserved);
    if (!hslc || !app_id)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SLConsumeWindowsRight(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return S_OK;
}

HRESULT WINAPI SLDepositOfflineConfirmationId(HSLC hslc, const SLID *sku_id,
        LPCWSTR iid, LPCWSTR cid)
{
    FIXME("(%p, %s, %s, %s) stub\n", hslc, wine_dbgstr_guid(sku_id),
            debugstr_w(iid), debugstr_w(cid));
    if (!hslc || !sku_id || !iid || !cid)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLDepositOfflineConfirmationIdEx(HSLC hslc, const SLID *sku_id,
        LPCWSTR iid, LPCWSTR cid, DWORD flags)
{
    FIXME("(%p, %s, %s, %s, %#lx) stub\n", hslc, wine_dbgstr_guid(sku_id),
            debugstr_w(iid), debugstr_w(cid), flags);
    if (!hslc || !sku_id || !iid || !cid)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLFireEvent(HSLC hslc, LPCWSTR event_id, const SLID *app_id)
{
    FIXME("(%p, %s, %s) stub\n", hslc, debugstr_w(event_id), wine_dbgstr_guid(app_id));
    if (!hslc || !event_id || !app_id)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SLGenerateOfflineInstallationId(HSLC hslc, const SLID *sku_id, LPWSTR *iid)
{
    FIXME("(%p, %s, %p) stub\n", hslc, wine_dbgstr_guid(sku_id), iid);
    if (!hslc || !sku_id || !iid)
        return E_INVALIDARG;
    *iid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGenerateOfflineInstallationIdEx(HSLC hslc, const SLID *sku_id,
        const SL_ACTIVATION_INFO_HEADER *info, LPWSTR *iid)
{
    FIXME("(%p, %s, %p, %p) stub\n", hslc, wine_dbgstr_guid(sku_id), info, iid);
    if (!hslc || !sku_id || !iid)
        return E_INVALIDARG;
    *iid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetApplicationInformation(HSLC hslc, const SLID *app_id, LPCWSTR name,
        SLDATATYPE *type, UINT *size, LPBYTE *value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", hslc, wine_dbgstr_guid(app_id),
            debugstr_w(name), type, size, value);
    if (!hslc || !app_id || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetGenuineInformation(const SLID *query_id, LPCWSTR name,
        SLDATATYPE *type, UINT *size, LPBYTE *value)
{
    FIXME("(%s, %s, %p, %p, %p) stub\n", wine_dbgstr_guid(query_id),
            debugstr_w(name), type, size, value);
    if (!query_id || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetInstalledProductKeyIds(HSLC hslc, const SLID *sku_id,
        UINT *count, SLID **ids)
{
    FIXME("(%p, %s, %p, %p) stub\n", hslc, wine_dbgstr_guid(sku_id), count, ids);
    if (!hslc || !sku_id || !count || !ids)
        return E_INVALIDARG;
    *count = 0;
    *ids = NULL;
    return S_OK;
}

HRESULT WINAPI SLGetLicense(HSLC hslc, const SLID *file_id, UINT *size, LPBYTE *data)
{
    FIXME("(%p, %s, %p, %p) stub\n", hslc, wine_dbgstr_guid(file_id), size, data);
    if (!hslc || !file_id || !size || !data)
        return E_INVALIDARG;
    *size = 0;
    *data = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetLicenseFileId(HSLC hslc, UINT size, const BYTE *blob, SLID *file_id)
{
    FIXME("(%p, %u, %p, %p) stub\n", hslc, size, blob, file_id);
    if (!hslc || !size || !blob || !file_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetLicenseInformation(HSLC hslc, const SLID *file_id, LPCWSTR name,
        SLDATATYPE *type, UINT *size, LPBYTE *value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", hslc, wine_dbgstr_guid(file_id),
            debugstr_w(name), type, size, value);
    if (!hslc || !file_id || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetPKeyId(HSLC hslc, LPCWSTR algo, LPCWSTR key, UINT data_size,
        const BYTE *data, SLID *pkey_id)
{
    FIXME("(%p, %s, %p, %u, %p, %p) stub\n", hslc, debugstr_w(algo), key,
            data_size, data, pkey_id);
    if (!hslc || !algo || !key || !pkey_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetPKeyInformation(HSLC hslc, const SLID *pkey_id, LPCWSTR name,
        SLDATATYPE *type, UINT *size, LPBYTE *value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", hslc, wine_dbgstr_guid(pkey_id),
            debugstr_w(name), type, size, value);
    if (!hslc || !pkey_id || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetPolicyInformation(HSLC hslc, LPCWSTR name, SLDATATYPE *type,
        UINT *size, LPBYTE *value)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", hslc, debugstr_w(name), type, size, value);
    if (!hslc || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetPolicyInformationDWORD(HSLC hslc, LPCWSTR name, LPDWORD value)
{
    TRACE("(%p, %s, %p)\n", hslc, debugstr_w(name), value);
    if (!hslc)
        return E_INVALIDARG;
    return SLGetWindowsInformationDWORD(name, value);
}

HRESULT WINAPI SLGetProductSkuInformation(HSLC hslc, const SLID *sku_id, LPCWSTR name,
        SLDATATYPE *type, UINT *size, LPBYTE *value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", hslc, wine_dbgstr_guid(sku_id),
            debugstr_w(name), type, size, value);
    if (!hslc || !sku_id || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetSLIDList(HSLC hslc, SLIDTYPE query_type, const SLID *query_id,
        SLIDTYPE return_type, UINT *count, SLID **ids)
{
    FIXME("(%p, %u, %s, %u, %p, %p) stub\n", hslc, query_type, wine_dbgstr_guid(query_id),
            return_type, count, ids);
    if (!hslc || !count || !ids)
        return E_INVALIDARG;
    *count = 0;
    *ids = NULL;
    return S_OK;
}

HRESULT WINAPI SLGetServiceInformation(HSLC hslc, LPCWSTR name, SLDATATYPE *type,
        UINT *size, LPBYTE *value)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", hslc, debugstr_w(name), type, size, value);
    if (!hslc || !name || !size || !value)
        return E_INVALIDARG;
    *size = 0;
    *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLInstallLicense(HSLC hslc, UINT size, const BYTE *blob, SLID *file_id)
{
    FIXME("(%p, %u, %p, %p) stub\n", hslc, size, blob, file_id);
    if (!hslc || !size || !blob)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLInstallProofOfPurchase(HSLC hslc, LPCWSTR algo, LPCWSTR key,
        UINT data_size, const BYTE *data, SLID *pkey_id)
{
    FIXME("(%p, %s, %p, %u, %p, %p) stub\n", hslc, debugstr_w(algo), key,
            data_size, data, pkey_id);
    if (!hslc || !algo || !key)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLIsWindowsGenuineLocal(SL_GENUINE_STATE *state)
{
    FIXME("(%p) stub\n", state);
    if (!state)
        return E_INVALIDARG;
    *state = SL_GEN_STATE_IS_GENUINE;
    return S_OK;
}

HRESULT WINAPI SLReArmWindows(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI SLRegisterEvent(HSLC hslc, LPCWSTR event_id, const SLID *app_id, HANDLE event)
{
    FIXME("(%p, %s, %s, %p) stub\n", hslc, debugstr_w(event_id), wine_dbgstr_guid(app_id), event);
    if (!hslc || !event_id || !app_id || !event)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SLRegisterWindowsEvent(HANDLE event, BOOL reserved)
{
    FIXME("(%p, %d) stub\n", event, reserved);
    if (!event)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SLSetCurrentProductKey(HSLC hslc, const SLID *sku_id, const SLID *pkey_id)
{
    FIXME("(%p, %s, %s) stub\n", hslc, wine_dbgstr_guid(sku_id), wine_dbgstr_guid(pkey_id));
    if (!hslc || !sku_id || !pkey_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLSetGenuineInformation(const SLID *query_id, LPCWSTR name,
        SLDATATYPE type, UINT size, const BYTE *value)
{
    FIXME("(%s, %s, %u, %u, %p) stub\n", wine_dbgstr_guid(query_id),
            debugstr_w(name), type, size, value);
    if (!query_id || !name)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLUninstallLicense(HSLC hslc, const SLID *file_id)
{
    FIXME("(%p, %s) stub\n", hslc, wine_dbgstr_guid(file_id));
    if (!hslc || !file_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLUninstallProofOfPurchase(HSLC hslc, const SLID *pkey_id)
{
    FIXME("(%p, %s) stub\n", hslc, wine_dbgstr_guid(pkey_id));
    if (!hslc || !pkey_id)
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI SLUnregisterEvent(HSLC hslc, LPCWSTR event_id, const SLID *app_id, HANDLE event)
{
    FIXME("(%p, %s, %s, %p) stub\n", hslc, debugstr_w(event_id), wine_dbgstr_guid(app_id), event);
    if (!hslc || !event_id || !app_id || !event)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SLUnregisterWindowsEvent(HANDLE event, BOOL reserved)
{
    FIXME("(%p, %d) stub\n", event, reserved);
    if (!event)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI SLpCheckProductKey(LPCWSTR key, DWORD *result)
{
    FIXME("(%p, %p) stub\n", key, result);
    if (!key)
        return E_INVALIDARG;
    if (result)
        *result = 0;
    return S_OK;
}

HRESULT WINAPI SLpGetGenuineLocal(const SLID *app_id, SL_GENUINE_STATE *state, void *info)
{
    FIXME("(%s, %p, %p) stub\n", wine_dbgstr_guid(app_id), state, info);
    if (!state)
        return E_INVALIDARG;
    *state = SL_GEN_STATE_IS_GENUINE;
    return S_OK;
}

HRESULT WINAPI SLpUpdateComponentTokens(LPCWSTR arg1, DWORD arg2)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(arg1), arg2);
    return S_OK;
}
