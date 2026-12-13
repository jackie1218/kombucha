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

HRESULT WINAPI SLGetLicensingStatusInformation(HSLC handle, const SLID *app, const SLID *product,
                                               LPCWSTR name, UINT *count, SL_LICENSING_STATUS **status)
{
    FIXME("(%p %p %p %s %p %p) stub\n", handle, app, product, debugstr_w(name), count, status );

    return SL_E_RIGHT_NOT_CONSUMED;
}

HRESULT WINAPI SLOpen(HSLC *handle)
{
    FIXME("(%p) stub\n", handle );

    if (!handle)
        return E_INVALIDARG;

    *handle = (HSLC)0xdeadbeef;

    return S_OK;
}

HRESULT WINAPI SLClose(HSLC handle)
{
    FIXME("(%p) stub\n", handle );

    return S_OK;
}

HRESULT WINAPI SLPersistApplicationPolicies(const SLID *app, const SLID *product, DWORD flags)
{
    FIXME("(%s,%s,%lx) stub\n", wine_dbgstr_guid(app), wine_dbgstr_guid(product), flags);

    if (!app)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI SLCallServer(HSLC handle, void *in_buf, DWORD in_size, void **out_buf, DWORD *out_size)
{
    FIXME("(%p, %p, %lu, %p, %p) stub\n", handle, in_buf, in_size, out_buf, out_size);
    if (out_buf) *out_buf = NULL;
    if (out_size) *out_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SLpAuthenticateGenuineTicketResponse(void *p1, DWORD p2, void *p3, DWORD p4,
        void *p5, void *p6, void *p7, void *p8)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5, p6, p7, p8);
    return E_NOTIMPL;
}

HRESULT WINAPI SLpBeginGenuineTicketTransaction(const SLID *app, void *p2, void *p3, void *p4)
{
    FIXME("(%s, %p, %p, %p) stub\n", wine_dbgstr_guid(app), p2, p3, p4);
    return E_NOTIMPL;
}

HRESULT WINAPI SLpClearActivationInProgress(HSLC handle, const SLID *sku)
{
    FIXME("(%p, %s) stub\n", handle, wine_dbgstr_guid(sku));
    return S_OK;
}

HRESULT WINAPI SLpDepositDownlevelGenuineTicket(const SLID *app, void *p2, DWORD size, void *data)
{
    FIXME("(%s, %p, %lu, %p) stub\n", wine_dbgstr_guid(app), p2, size, data);
    return E_NOTIMPL;
}

HRESULT WINAPI SLpDepositTokenActivationResponse(HSLC handle, const SLID *sku, LPCWSTR challenge,
        LPCWSTR response, LPCWSTR cert_chain, LPCWSTR pin)
{
    FIXME("(%p, %s, %s, %s, %s, %s) stub\n", handle, wine_dbgstr_guid(sku), debugstr_w(challenge),
            debugstr_w(response), debugstr_w(cert_chain), debugstr_w(pin));
    return E_NOTIMPL;
}

HRESULT WINAPI SLpGenerateTokenActivationChallenge(HSLC handle, const SLID *sku, DWORD flags, LPWSTR *challenge)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", handle, wine_dbgstr_guid(sku), flags, challenge);
    if (challenge) *challenge = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLpGetGenuineBlob(const SLID *app, DWORD flags, void *p3, UINT *size, BYTE **blob)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", wine_dbgstr_guid(app), flags, p3, size, blob);
    if (size) *size = 0;
    if (blob) *blob = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLpGetGenuineLocal(const SLID *app, DWORD *state, void *options)
{
    FIXME("(%s, %p, %p) stub\n", wine_dbgstr_guid(app), state, options);
    if (!state) return E_INVALIDARG;
    *state = 0; /* SL_GEN_STATE_IS_GENUINE */
    return S_OK;
}

HRESULT WINAPI SLpGetLicenseAcquisitionInfo(HSLC handle, const SLID *sku, DWORD flags,
        void *p4, void *p5, void *p6, void *p7)
{
    FIXME("(%p, %s, %#lx, %p, %p, %p, %p) stub\n", handle, wine_dbgstr_guid(sku), flags, p4, p5, p6, p7);
    return E_NOTIMPL;
}

HRESULT WINAPI SLpGetMSPidInformation(HSLC handle, const SLID *sku, DWORD flags, void *p4,
        void *p5, void *p6, void *p7, void *p8, void *p9, void *p10)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", handle, wine_dbgstr_guid(sku), flags, p4);
    return E_NOTIMPL;
}

HRESULT WINAPI SLpGetMachineUGUID(HSLC handle, GUID *guid)
{
    FIXME("(%p, %p) stub\n", handle, guid);
    if (!guid) return E_INVALIDARG;
    memset(guid, 0, sizeof(*guid));
    return E_NOTIMPL;
}

HRESULT WINAPI SLpGetTokenActivationGrantInfo(HSLC handle, const SLID *sku, void *p3,
        void *p4, void *p5, void *p6)
{
    FIXME("(%p, %s, %p, %p, %p, %p) stub\n", handle, wine_dbgstr_guid(sku), p3, p4, p5, p6);
    return E_NOTIMPL;
}

HRESULT WINAPI SLpIAActivateProduct(HSLC handle, const SLID *sku)
{
    FIXME("(%p, %s) stub\n", handle, wine_dbgstr_guid(sku));
    return E_NOTIMPL;
}

HRESULT WINAPI SLpIsCurrentInstalledProductKeyDefaultKey(HSLC handle, BOOL *is_default)
{
    FIXME("(%p, %p) stub\n", handle, is_default);
    if (!is_default) return E_INVALIDARG;
    *is_default = FALSE;
    return S_OK;
}

HRESULT WINAPI SLpProcessVMPipeMessage(HSLC handle, void *in_buf, DWORD in_size, void **out_buf, DWORD *out_size)
{
    FIXME("(%p, %p, %lu, %p, %p) stub\n", handle, in_buf, in_size, out_buf, out_size);
    if (out_buf) *out_buf = NULL;
    if (out_size) *out_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SLpSetActivationInProgress(HSLC handle, const SLID *sku)
{
    FIXME("(%p, %s) stub\n", handle, wine_dbgstr_guid(sku));
    return S_OK;
}

HRESULT WINAPI SLpTriggerServiceWorker(HSLC handle, DWORD worker_id, void *p3, void *p4)
{
    FIXME("(%p, %lu, %p, %p) stub\n", handle, worker_id, p3, p4);
    return S_OK;
}

HRESULT WINAPI SLpVLActivateProduct(HSLC handle, const SLID *sku)
{
    FIXME("(%p, %s) stub\n", handle, wine_dbgstr_guid(sku));
    return E_NOTIMPL;
}

HRESULT WINAPI SLConsumeRight(HSLC handle, const SLID *app, const SLID *sku,
        LPCWSTR right_name, void *reserved)
{
    FIXME("(%p, %s, %s, %s, %p) stub\n", handle, wine_dbgstr_guid(app),
            wine_dbgstr_guid(sku), debugstr_w(right_name), reserved);
    return S_OK;
}

HRESULT WINAPI SLDepositMigrationBlob(HANDLE file)
{
    FIXME("(%p) stub\n", file);
    return E_NOTIMPL;
}

HRESULT WINAPI SLDepositOfflineConfirmationId(HSLC handle, const SLID *sku,
        LPCWSTR install_id, LPCWSTR confirm_id)
{
    FIXME("(%p, %s, %s, %s) stub\n", handle, wine_dbgstr_guid(sku),
            debugstr_w(install_id), debugstr_w(confirm_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLDepositOfflineConfirmationIdEx(HSLC handle, const SLID *sku,
        LPCWSTR install_id, LPCWSTR confirm_id, DWORD flags)
{
    FIXME("(%p, %s, %s, %s, %#lx) stub\n", handle, wine_dbgstr_guid(sku),
            debugstr_w(install_id), debugstr_w(confirm_id), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI SLDepositStoreToken(HSLC handle, UINT size, const BYTE *token)
{
    FIXME("(%p, %u, %p) stub\n", handle, size, token);
    return E_NOTIMPL;
}

HRESULT WINAPI SLFireEvent(HSLC handle, LPCWSTR event_id, const SLID *app)
{
    FIXME("(%p, %s, %s) stub\n", handle, debugstr_w(event_id), wine_dbgstr_guid(app));
    return S_OK;
}

HRESULT WINAPI SLGatherMigrationBlob(BOOL query_only, LPCWSTR computer_name, HANDLE file)
{
    FIXME("(%d, %s, %p) stub\n", query_only, debugstr_w(computer_name), file);
    return E_NOTIMPL;
}

HRESULT WINAPI SLGatherMigrationBlobEx(DWORD flags, LPCWSTR computer_name, HANDLE file)
{
    FIXME("(%#lx, %s, %p) stub\n", flags, debugstr_w(computer_name), file);
    return E_NOTIMPL;
}

HRESULT WINAPI SLGenerateOfflineInstallationId(HSLC handle, const SLID *sku, LPWSTR *install_id)
{
    FIXME("(%p, %s, %p) stub\n", handle, wine_dbgstr_guid(sku), install_id);
    if (install_id) *install_id = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGenerateOfflineInstallationIdEx(HSLC handle, const SLID *sku,
        const SL_ACTIVATION_INFO_HEADER *options, LPWSTR *install_id)
{
    FIXME("(%p, %s, %p, %p) stub\n", handle, wine_dbgstr_guid(sku), options, install_id);
    if (install_id) *install_id = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetActiveLicenseInfo(HSLC handle, const SLID *sku, UINT *size, BYTE **data)
{
    FIXME("(%p, %s, %p, %p) stub\n", handle, wine_dbgstr_guid(sku), size, data);
    if (size) *size = 0;
    if (data) *data = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetApplicationInformation(HSLC handle, const SLID *app, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", handle, wine_dbgstr_guid(app),
            debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetApplicationPolicy(HANDLE policy_ctx, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", policy_ctx, debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetAuthenticationResult(HSLC handle, UINT *size, BYTE **data)
{
    FIXME("(%p, %p, %p) stub\n", handle, size, data);
    if (size) *size = 0;
    if (data) *data = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetEncryptedPIDEx(HSLC handle, const SLID *pkey_id, UINT *size, BYTE **data)
{
    FIXME("(%p, %s, %p, %p) stub\n", handle, wine_dbgstr_guid(pkey_id), size, data);
    if (size) *size = 0;
    if (data) *data = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetGenuineInformation(const SLID *app, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%s, %s, %p, %p, %p) stub\n", wine_dbgstr_guid(app), debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetInstalledProductKeyIds(HSLC handle, const SLID *sku, UINT *count, SLID **ids)
{
    FIXME("(%p, %s, %p, %p) stub\n", handle, wine_dbgstr_guid(sku), count, ids);
    if (count) *count = 0;
    if (ids) *ids = NULL;
    return S_OK;
}

HRESULT WINAPI SLGetLicense(HSLC handle, const SLID *file_id, UINT *size, BYTE **blob)
{
    FIXME("(%p, %s, %p, %p) stub\n", handle, wine_dbgstr_guid(file_id), size, blob);
    if (size) *size = 0;
    if (blob) *blob = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetLicenseFileId(HSLC handle, UINT size, const BYTE *blob, SLID *file_id)
{
    FIXME("(%p, %u, %p, %p) stub\n", handle, size, blob, file_id);
    if (file_id) memset(file_id, 0, sizeof(*file_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetLicenseInformation(HSLC handle, const SLID *sku, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", handle, wine_dbgstr_guid(sku),
            debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetPKeyId(HSLC handle, LPCWSTR pkey_alg, LPCWSTR pkey_string,
        UINT data_size, const BYTE *data, SLID *pkey_id)
{
    FIXME("(%p, %s, %s, %u, %p, %p) stub\n", handle, debugstr_w(pkey_alg),
            debugstr_w(pkey_string), data_size, data, pkey_id);
    if (pkey_id) memset(pkey_id, 0, sizeof(*pkey_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLGetPKeyInformation(HSLC handle, const SLID *pkey_id, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", handle, wine_dbgstr_guid(pkey_id),
            debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetPolicyInformation(HSLC handle, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", handle, debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetPolicyInformationDWORD(HSLC handle, LPCWSTR name, DWORD *value)
{
    UNICODE_STRING nameW;
    NTSTATUS status;
    ULONG type, len;

    TRACE("(%p, %s, %p)\n", handle, debugstr_w(name), value);

    if (!name || !value)
        return E_INVALIDARG;
    if (!name[0])
        return SL_E_RIGHT_NOT_GRANTED;

    RtlInitUnicodeString(&nameW, name);
    status = NtQueryLicenseValue(&nameW, &type, value, sizeof(DWORD), &len);
    if (status == STATUS_OBJECT_NAME_NOT_FOUND)
        return SL_E_VALUE_NOT_FOUND;
    if ((!status || status == STATUS_BUFFER_TOO_SMALL) && type != REG_DWORD)
        return SL_E_DATATYPE_MISMATCHED;
    return status ? E_FAIL : S_OK;
}

HRESULT WINAPI SLGetProductSkuInformation(HSLC handle, const SLID *sku, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %s, %p, %p, %p) stub\n", handle, wine_dbgstr_guid(sku),
            debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLGetSLIDList(HSLC handle, SLIDTYPE query_type, const SLID *query_id,
        SLIDTYPE return_type, UINT *count, SLID **ids)
{
    FIXME("(%p, %u, %s, %u, %p, %p) stub\n", handle, query_type,
            wine_dbgstr_guid(query_id), return_type, count, ids);
    if (count) *count = 0;
    if (ids) *ids = NULL;
    return S_OK;
}

HRESULT WINAPI SLGetServiceInformation(HSLC handle, LPCWSTR name,
        SLDATATYPE *type, UINT *size, BYTE **value)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", handle, debugstr_w(name), type, size, value);
    if (size) *size = 0;
    if (value) *value = NULL;
    return SL_E_VALUE_NOT_FOUND;
}

HRESULT WINAPI SLInstallLicense(HSLC handle, UINT size, const BYTE *blob, SLID *file_id)
{
    FIXME("(%p, %u, %p, %p) stub\n", handle, size, blob, file_id);
    if (file_id) memset(file_id, 0, sizeof(*file_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLInstallProofOfPurchase(HSLC handle, LPCWSTR pkey_alg, LPCWSTR pkey_string,
        UINT data_size, const BYTE *data, SLID *pkey_id)
{
    FIXME("(%p, %s, %s, %u, %p, %p) stub\n", handle, debugstr_w(pkey_alg),
            debugstr_w(pkey_string), data_size, data, pkey_id);
    if (pkey_id) memset(pkey_id, 0, sizeof(*pkey_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLInstallProofOfPurchaseEx(HSLC handle, const SLID *app, const SLID *sku,
        LPCWSTR pkey_alg, LPCWSTR pkey_string, UINT data_size, const BYTE *data, SLID *pkey_id)
{
    FIXME("(%p, %s, %s, %s, %s, %u, %p, %p) stub\n", handle, wine_dbgstr_guid(app),
            wine_dbgstr_guid(sku), debugstr_w(pkey_alg), debugstr_w(pkey_string), data_size, data, pkey_id);
    if (pkey_id) memset(pkey_id, 0, sizeof(*pkey_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLIsGenuineLocalEx(const SLID *app, DWORD *state, void *options)
{
    FIXME("(%s, %p, %p) stub\n", wine_dbgstr_guid(app), state, options);
    if (!state) return E_INVALIDARG;
    *state = 0; /* SL_GEN_STATE_IS_GENUINE */
    return S_OK;
}

HRESULT WINAPI SLLoadApplicationPolicies(const SLID *app, const SLID *sku,
        DWORD flags, HANDLE *policy_ctx)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", wine_dbgstr_guid(app), wine_dbgstr_guid(sku), flags, policy_ctx);
    if (!app || !policy_ctx) return E_INVALIDARG;
    *policy_ctx = (HANDLE)0xdeadbeef;
    return S_OK;
}

HRESULT WINAPI SLPersistRTSPayloadOverride(HSLC handle, const SLID *app, const SLID *sku,
        UINT size, BYTE *data)
{
    FIXME("(%p, %s, %s, %u, %p) stub\n", handle, wine_dbgstr_guid(app),
            wine_dbgstr_guid(sku), size, data);
    return S_OK;
}

HRESULT WINAPI SLReArm(HSLC handle, const SLID *app, const SLID *sku, DWORD use_app_ext)
{
    FIXME("(%p, %s, %s, %lu) stub\n", handle, wine_dbgstr_guid(app), wine_dbgstr_guid(sku), use_app_ext);
    return E_NOTIMPL;
}

HRESULT WINAPI SLRegisterEvent(HSLC handle, LPCWSTR event_id, const SLID *app, HANDLE event)
{
    FIXME("(%p, %s, %s, %p) stub\n", handle, debugstr_w(event_id), wine_dbgstr_guid(app), event);
    return S_OK;
}

HRESULT WINAPI SLRegisterPlugin(HSLC handle, LPCWSTR name, void *info)
{
    FIXME("(%p, %s, %p) stub\n", handle, debugstr_w(name), info);
    return E_NOTIMPL;
}

HRESULT WINAPI SLSetAuthenticationData(HSLC handle, UINT size, const BYTE *data)
{
    FIXME("(%p, %u, %p) stub\n", handle, size, data);
    return S_OK;
}

HRESULT WINAPI SLSetCurrentProductKey(HSLC handle, const SLID *sku, const SLID *pkey_id)
{
    FIXME("(%p, %s, %s) stub\n", handle, wine_dbgstr_guid(sku), wine_dbgstr_guid(pkey_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLSetGenuineInformation(const SLID *app, LPCWSTR name,
        SLDATATYPE type, UINT size, const BYTE *value)
{
    FIXME("(%s, %s, %u, %u, %p) stub\n", wine_dbgstr_guid(app), debugstr_w(name), type, size, value);
    return E_NOTIMPL;
}

HRESULT WINAPI SLUninstallLicense(HSLC handle, const SLID *file_id)
{
    FIXME("(%p, %s) stub\n", handle, wine_dbgstr_guid(file_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLUninstallProofOfPurchase(HSLC handle, const SLID *pkey_id)
{
    FIXME("(%p, %s) stub\n", handle, wine_dbgstr_guid(pkey_id));
    return E_NOTIMPL;
}

HRESULT WINAPI SLUnloadApplicationPolicies(HANDLE policy_ctx, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", policy_ctx, flags);
    return S_OK;
}

HRESULT WINAPI SLUnregisterEvent(HSLC handle, LPCWSTR event_id, const SLID *app, HANDLE event)
{
    FIXME("(%p, %s, %s, %p) stub\n", handle, debugstr_w(event_id), wine_dbgstr_guid(app), event);
    return S_OK;
}

HRESULT WINAPI SLUnregisterPlugin(HSLC handle, LPCWSTR name)
{
    FIXME("(%p, %s) stub\n", handle, debugstr_w(name));
    return S_OK;
}
