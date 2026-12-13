/*
 * Windows Hello / FIDO2 WebAuthn API (webauthn.dll)
 *
 * Copyright 2026 Wine contributors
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
#include "rpc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(webauthn);

#define WEBAUTHN_API_VERSION_7 7

/***********************************************************************
 *      WebAuthNGetApiVersionNumber (webauthn.@)
 */
DWORD WINAPI WebAuthNGetApiVersionNumber(void)
{
    TRACE("()\n");
    return WEBAUTHN_API_VERSION_7;
}

/***********************************************************************
 *      WebAuthNIsUserVerifyingPlatformAuthenticatorAvailable (webauthn.@)
 */
HRESULT WINAPI WebAuthNIsUserVerifyingPlatformAuthenticatorAvailable(BOOL *is_available)
{
    TRACE("(%p)\n", is_available);

    if (!is_available)
        return E_INVALIDARG;

    *is_available = FALSE;
    return S_OK;
}

/***********************************************************************
 *      WebAuthNGetCancellationId (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetCancellationId(GUID *cancellation_id)
{
    RPC_STATUS status;

    TRACE("(%p)\n", cancellation_id);

    if (!cancellation_id)
        return E_INVALIDARG;

    status = UuidCreate(cancellation_id);
    if (status != RPC_S_OK && status != RPC_S_UUID_LOCAL_ONLY)
        return HRESULT_FROM_WIN32(status);

    return S_OK;
}

/***********************************************************************
 *      WebAuthNCancelCurrentOperation (webauthn.@)
 */
HRESULT WINAPI WebAuthNCancelCurrentOperation(const GUID *cancellation_id)
{
    TRACE("(%s)\n", debugstr_guid(cancellation_id));

    if (!cancellation_id)
        return E_INVALIDARG;

    return S_OK;
}

/***********************************************************************
 *      WebAuthNGetErrorName (webauthn.@)
 */
LPCWSTR WINAPI WebAuthNGetErrorName(HRESULT hr)
{
    TRACE("(%#lx)\n", hr);

    switch (hr)
    {
    case S_OK:
        return L"Success";
    case NTE_EXISTS:
        return L"InvalidStateError";
    case NTE_NOT_SUPPORTED:
    case E_NOTIMPL:
        return L"NotSupportedError";
    case NTE_USER_CANCELLED:
    case __HRESULT_FROM_WIN32(ERROR_CANCELLED):
    case __HRESULT_FROM_WIN32(ERROR_TIMEOUT):
        return L"NotAllowedError";
    case NTE_DEVICE_NOT_FOUND:
    case NTE_NO_KEY:
        return L"ConstraintError";
    case E_INVALIDARG:
        return L"DataError";
    default:
        return L"UnknownError";
    }
}

/***********************************************************************
 *      WebAuthNGetW3CExceptionDOMError (webauthn.@)
 */
LPCWSTR WINAPI WebAuthNGetW3CExceptionDOMError(HRESULT hr)
{
    TRACE("(%#lx)\n", hr);
    return WebAuthNGetErrorName(hr);
}

/***********************************************************************
 *      WebAuthNGetCoseAlgorithmIdentifier (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetCoseAlgorithmIdentifier(LPCWSTR alg_name, LONG *cose_alg)
{
    static const struct
    {
        const WCHAR *name;
        LONG id;
    } alg_map[] = {
        { L"ES256", -7 },
        { L"EdDSA", -8 },
        { L"ES384", -35 },
        { L"ES512", -36 },
        { L"PS256", -37 },
        { L"PS384", -38 },
        { L"PS512", -39 },
        { L"RS256", -257 },
        { L"RS384", -258 },
        { L"RS512", -259 },
    };
    unsigned int i;

    TRACE("(%s, %p)\n", debugstr_w(alg_name), cose_alg);

    if (!alg_name || !cose_alg)
        return E_INVALIDARG;

    for (i = 0; i < ARRAY_SIZE(alg_map); i++)
    {
        if (!lstrcmpiW(alg_name, alg_map[i].name))
        {
            *cose_alg = alg_map[i].id;
            return S_OK;
        }
    }
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNAuthenticatorMakeCredential (webauthn.@)
 */
HRESULT WINAPI WebAuthNAuthenticatorMakeCredential(HWND hwnd, const void *rp_info,
                                                   const void *user_info, const void *pub_key_params,
                                                   const void *client_data, const void *options,
                                                   void **attestation)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", hwnd, rp_info, user_info, pub_key_params,
          client_data, options, attestation);

    if (!rp_info || !user_info || !pub_key_params || !client_data || !attestation)
        return E_INVALIDARG;

    *attestation = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNAuthenticatorMakeCredentialWithNgcContext (webauthn.@)
 */
HRESULT WINAPI WebAuthNAuthenticatorMakeCredentialWithNgcContext(HWND hwnd, const void *rp_info,
                                                                 const void *user_info, const void *pub_key_params,
                                                                 const void *client_data, const void *options,
                                                                 void *ngc_ctx, void **attestation)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p) stub\n", hwnd, rp_info, user_info, pub_key_params,
          client_data, options, ngc_ctx, attestation);

    if (attestation)
        *attestation = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNAuthenticatorGetAssertion (webauthn.@)
 */
HRESULT WINAPI WebAuthNAuthenticatorGetAssertion(HWND hwnd, LPCWSTR rp_id, const void *client_data,
                                                 const void *options, void **assertion)
{
    FIXME("(%p, %s, %p, %p, %p) stub\n", hwnd, debugstr_w(rp_id), client_data, options, assertion);

    if (!rp_id || !client_data || !assertion)
        return E_INVALIDARG;

    *assertion = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNAuthenticatorGetAssertionWithNgcContext (webauthn.@)
 */
HRESULT WINAPI WebAuthNAuthenticatorGetAssertionWithNgcContext(HWND hwnd, LPCWSTR rp_id,
                                                               const void *client_data, const void *options,
                                                               void *ngc_ctx, void **assertion)
{
    FIXME("(%p, %s, %p, %p, %p, %p) stub\n", hwnd, debugstr_w(rp_id), client_data, options, ngc_ctx, assertion);

    if (assertion)
        *assertion = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNFreeCredentialAttestation (webauthn.@)
 */
void WINAPI WebAuthNFreeCredentialAttestation(void *attestation)
{
    TRACE("(%p)\n", attestation);
    if (attestation)
        HeapFree(GetProcessHeap(), 0, attestation);
}

/***********************************************************************
 *      WebAuthNFreeAssertion (webauthn.@)
 */
void WINAPI WebAuthNFreeAssertion(void *assertion)
{
    TRACE("(%p)\n", assertion);
    if (assertion)
        HeapFree(GetProcessHeap(), 0, assertion);
}

/***********************************************************************
 *      WebAuthNFreeAuthenticatorList (webauthn.@)
 */
void WINAPI WebAuthNFreeAuthenticatorList(void *list)
{
    TRACE("(%p)\n", list);
    if (list)
        HeapFree(GetProcessHeap(), 0, list);
}

/***********************************************************************
 *      WebAuthNFreePlatformCredentialList (webauthn.@)
 */
void WINAPI WebAuthNFreePlatformCredentialList(void *list)
{
    TRACE("(%p)\n", list);
    if (list)
        HeapFree(GetProcessHeap(), 0, list);
}

/***********************************************************************
 *      WebAuthNFreeUserEntityList (webauthn.@)
 */
void WINAPI WebAuthNFreeUserEntityList(void *list)
{
    TRACE("(%p)\n", list);
    if (list)
        HeapFree(GetProcessHeap(), 0, list);
}

/***********************************************************************
 *      WebAuthNFreeDecodedAccountInformation (webauthn.@)
 */
void WINAPI WebAuthNFreeDecodedAccountInformation(void *info)
{
    TRACE("(%p)\n", info);
    if (info)
        HeapFree(GetProcessHeap(), 0, info);
}

/***********************************************************************
 *      WebAuthNFreeEncodedAccountInformation (webauthn.@)
 */
void WINAPI WebAuthNFreeEncodedAccountInformation(void *info)
{
    TRACE("(%p)\n", info);
    if (info)
        HeapFree(GetProcessHeap(), 0, info);
}

/***********************************************************************
 *      WebAuthNFreeDecodedGetAssertionRequest (webauthn.@)
 */
void WINAPI WebAuthNFreeDecodedGetAssertionRequest(void *req)
{
    TRACE("(%p)\n", req);
    if (req)
        HeapFree(GetProcessHeap(), 0, req);
}

/***********************************************************************
 *      WebAuthNFreeDecodedMakeCredentialRequest (webauthn.@)
 */
void WINAPI WebAuthNFreeDecodedMakeCredentialRequest(void *req)
{
    TRACE("(%p)\n", req);
    if (req)
        HeapFree(GetProcessHeap(), 0, req);
}

/***********************************************************************
 *      WebAuthNAuthenticatorDBFreeInfo (webauthn.@)
 */
void WINAPI WebAuthNAuthenticatorDBFreeInfo(void *info)
{
    TRACE("(%p)\n", info);
    if (info)
        HeapFree(GetProcessHeap(), 0, info);
}

/***********************************************************************
 *      WebAuthNAuthenticatorDBGetInfo (webauthn.@)
 */
HRESULT WINAPI WebAuthNAuthenticatorDBGetInfo(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6);
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNGetAuthenticatorList (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetAuthenticatorList(const void *options, void **list)
{
    FIXME("(%p, %p) stub\n", options, list);
    if (!list)
        return E_INVALIDARG;
    *list = NULL;
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNGetPlatformCredentialList (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetPlatformCredentialList(const void *options, void **list)
{
    FIXME("(%p, %p) stub\n", options, list);
    if (!list)
        return E_INVALIDARG;
    *list = NULL;
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNGetPlatformCredentialListServer (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetPlatformCredentialListServer(void *a1, void *a2, void *a3, void *a4,
                                                       void *a5, void *a6, void *a7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7);
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNGetPlatformCredentialListSettings (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetPlatformCredentialListSettings(void *a1, void **list)
{
    FIXME("(%p, %p) stub\n", a1, list);
    if (list) *list = NULL;
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNDeletePlatformCredential (webauthn.@)
 */
HRESULT WINAPI WebAuthNDeletePlatformCredential(DWORD cred_id_len, const BYTE *cred_id)
{
    FIXME("(%lu, %p) stub\n", cred_id_len, cred_id);
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNDeletePlatformCredentialServer (webauthn.@)
 */
HRESULT WINAPI WebAuthNDeletePlatformCredentialServer(void *a1, DWORD cred_id_len, const BYTE *cred_id)
{
    FIXME("(%p, %lu, %p) stub\n", a1, cred_id_len, cred_id);
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      WebAuthNGetCredentialIdFromAuthenticatorData (webauthn.@)
 */
HRESULT WINAPI WebAuthNGetCredentialIdFromAuthenticatorData(const BYTE *auth_data, DWORD auth_data_len,
                                                            BYTE **cred_id, DWORD *cred_id_len)
{
    FIXME("(%p, %lu, %p, %p) stub\n", auth_data, auth_data_len, cred_id, cred_id_len);
    if (cred_id) *cred_id = NULL;
    if (cred_id_len) *cred_id_len = 0;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNDecodeAccountInformation (webauthn.@)
 */
HRESULT WINAPI WebAuthNDecodeAccountInformation(const BYTE *data, DWORD len, void **decoded)
{
    FIXME("(%p, %lu, %p) stub\n", data, len, decoded);
    if (decoded) *decoded = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNEncodeAccountInformation (webauthn.@)
 */
HRESULT WINAPI WebAuthNEncodeAccountInformation(const void *info, BYTE **encoded, DWORD *len)
{
    FIXME("(%p, %p, %p) stub\n", info, encoded, len);
    if (encoded) *encoded = NULL;
    if (len) *len = 0;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNDecodeGetAssertionRequest (webauthn.@)
 */
HRESULT WINAPI WebAuthNDecodeGetAssertionRequest(const BYTE *data, DWORD len, void **decoded)
{
    FIXME("(%p, %lu, %p) stub\n", data, len, decoded);
    if (decoded) *decoded = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNEncodeGetAssertionResponse (webauthn.@)
 */
HRESULT WINAPI WebAuthNEncodeGetAssertionResponse(const void *resp, BYTE **encoded, DWORD *len)
{
    FIXME("(%p, %p, %p) stub\n", resp, encoded, len);
    if (encoded) *encoded = NULL;
    if (len) *len = 0;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNDecodeMakeCredentialRequest (webauthn.@)
 */
HRESULT WINAPI WebAuthNDecodeMakeCredentialRequest(const BYTE *data, DWORD len, void **decoded)
{
    FIXME("(%p, %lu, %p) stub\n", data, len, decoded);
    if (decoded) *decoded = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      WebAuthNEncodeMakeCredentialResponse (webauthn.@)
 */
HRESULT WINAPI WebAuthNEncodeMakeCredentialResponse(const void *resp, BYTE **encoded, DWORD *len)
{
    FIXME("(%p, %p, %p) stub\n", resp, encoded, len);
    if (encoded) *encoded = NULL;
    if (len) *len = 0;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      CryptsvcDllCtrl (webauthn.@)
 */
DWORD WINAPI CryptsvcDllCtrl(DWORD cmd, void *a2, DWORD a3, void *a4)
{
    FIXME("(%lu, %p, %lu, %p) stub\n", cmd, a2, a3, a4);
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      VirtualChannelGetInstance (webauthn.@)
 */
HRESULT WINAPI VirtualChannelGetInstance(REFIID iid, ULONG *num_objs, void **objs)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_guid(iid), num_objs, objs);
    if (num_objs) *num_objs = 0;
    return E_NOINTERFACE;
}

/***********************************************************************
 *      CTAP & RPC functions
 */
HRESULT WINAPI I_WebAuthNCtapDecodeGetAssertionRpcResponse(void *a1, DWORD a2, void *a3, void *a4,
                                                           void *a5, void *a6, void *a7, void *a8, void *a9)
{
    FIXME("(%p, %lu, ...) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI I_WebAuthNCtapDecodeMakeCredentialRpcResponse(void *a1, DWORD a2, void *a3, void *a4,
                                                             void *a5, void *a6, void *a7)
{
    FIXME("(%p, %lu, ...) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI I_WebAuthNCtapEncodeGetAssertionRpcRequest(void *a1, void *a2, void *a3, void *a4, void *a5,
                                                          void *a6, void *a7, void *a8, void *a9, void *a10,
                                                          void *a11, void *a12, void *a13, void *a14, void *a15)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI I_WebAuthNCtapEncodeMakeCredentialRpcRequest(void *a1, void *a2, void *a3, void *a4, void *a5,
                                                            void *a6, void *a7, void *a8, void *a9, void *a10,
                                                            void *a11, void *a12, void *a13, void *a14, void *a15)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapChangeClientPin(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapChangeClientPinForSelectedDevice(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

void WINAPI WebAuthNCtapFreeSelectedDeviceInformation(void *info)
{
    TRACE("(%p)\n", info);
    if (info)
        HeapFree(GetProcessHeap(), 0, info);
}

HRESULT WINAPI WebAuthNCtapGetAssertion(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6,
                                        void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapGetSupportedTransports(void *a1, DWORD *transports)
{
    TRACE("(%p, %p)\n", a1, transports);
    if (transports) *transports = 0;
    return S_OK;
}

HRESULT WINAPI WebAuthNCtapGetWnfLocalizedString(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

BOOL WINAPI WebAuthNCtapIsStopSendCommandError(HRESULT hr)
{
    TRACE("(%#lx)\n", hr);
    return FALSE;
}

HRESULT WINAPI WebAuthNCtapMakeCredential(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6,
                                          void *a7, void *a8, void *a9, void *a10, void *a11, void *a12, void *a13)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageAuthenticatePin(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageCancelEnrollFingerprint(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageChangePin(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageClose(void *handle)
{
    TRACE("(%p)\n", handle);
    return S_OK;
}

HRESULT WINAPI WebAuthNCtapManageDeleteCredential(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageEnableEnterpriseAttestation(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageEnrollFingerprint(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

void WINAPI WebAuthNCtapManageFreeDisplayCredentials(void *creds)
{
    TRACE("(%p)\n", creds);
    if (creds)
        HeapFree(GetProcessHeap(), 0, creds);
}

HRESULT WINAPI WebAuthNCtapManageGetDisplayCredentials(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageGetLargeBlobs(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageRemoveFingerprints(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageResetDevice(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageSelect(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageSetAlwaysUv(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageSetLargeBlobs(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageSetMinPinLength(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapManageSetPin(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapParseAuthenticatorData(const BYTE *data, DWORD len, void *a3, void *a4)
{
    FIXME("(%p, %lu, %p, %p) stub\n", data, len, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapResetDevice(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapRpcGetAssertionUserList(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapRpcGetCborCommand(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapRpcRenderQrCode(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapRpcSelectGetAssertion(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapSendCommand(void *a1, void *a2, DWORD a3, void *a4, void *a5, void *a6, void *a7)
{
    FIXME("(%p, %p, %lu, ...) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapSetClientPin(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNCtapStartDeviceChangeNotify(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI WebAuthNCtapStopDeviceChangeNotify(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI WebAuthNCtapVerifyGetAssertion(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, ...) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      Passkey Sync, Heartbeat, and Telemetry Events
 */
HRESULT WINAPI WebAuthNReportPasskeyHeartbeat(void *a1)
{
    TRACE("(%p)\n", a1);
    return S_OK;
}

HRESULT WINAPI WebAuthNReportPasskeyHeartbeatServer(void *a1, void *a2)
{
    TRACE("(%p, %p)\n", a1, a2);
    return S_OK;
}

HRESULT WINAPI WebAuthNSyncAddTrustedDevice(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncCheckEnableSaveLocalDevice(void)
{
    TRACE("()\n");
    return S_OK;
}

void WINAPI WebAuthNSyncFreeSyncStatus(void *status)
{
    TRACE("(%p)\n", status);
    if (status)
        HeapFree(GetProcessHeap(), 0, status);
}

void WINAPI WebAuthNSyncFreeTrustedDeviceList(void *list)
{
    TRACE("(%p)\n", list);
    if (list)
        HeapFree(GetProcessHeap(), 0, list);
}

HRESULT WINAPI WebAuthNSyncGetSyncStatus(void **status)
{
    FIXME("(%p) stub\n", status);
    if (status) *status = NULL;
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncGetTrustedDeviceList(void **list)
{
    FIXME("(%p) stub\n", list);
    if (list) *list = NULL;
    return NTE_NOT_FOUND;
}

HRESULT WINAPI WebAuthNSyncInvalidateCredentialCache(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI WebAuthNSyncIsFirstPartyProviderSupported(BOOL *supported)
{
    TRACE("(%p)\n", supported);
    if (!supported)
        return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI WebAuthNSyncIsSaveLocalDeviceEnabled(void *a1, BOOL *enabled)
{
    TRACE("(%p, %p)\n", a1, enabled);
    if (enabled) *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI WebAuthNSyncIsSyncEnabled(void *a1, BOOL *enabled)
{
    TRACE("(%p, %p)\n", a1, enabled);
    if (enabled) *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI WebAuthNSyncIsThirdPartyProviderSupported(BOOL *supported)
{
    TRACE("(%p)\n", supported);
    if (!supported)
        return E_INVALIDARG;
    *supported = FALSE;
    return S_OK;
}

HRESULT WINAPI WebAuthNSyncOTSApi(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncRemoveTrustedDevice(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncRenameTrustedDevice(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncResetAccount(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncRunSettingsOTS(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncToggleSaveLocalDevice(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

HRESULT WINAPI WebAuthNSyncToggleSync(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return NTE_NOT_SUPPORTED;
}

void WINAPI WebAuthNWriteEventCleanedupLocalStore(void)
{
    TRACE("()\n");
}

void WINAPI WebAuthNWriteEventCloudStoreOperationFailure(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5);
}

void WINAPI WebAuthNWriteEventCloudStoreOperationSuccess(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
}

void WINAPI WebAuthNWriteEventCreatedUserStorage(void *a1, void *a2)
{
    TRACE("(%p, %p)\n", a1, a2);
}

void WINAPI WebAuthNWriteEventDeletedTrustGroup(void)
{
    TRACE("()\n");
}

void WINAPI WebAuthNWriteEventKeyRotationFailure(void *a1)
{
    TRACE("(%p)\n", a1);
}

void WINAPI WebAuthNWriteEventKeyRotationSuccess(void *a1)
{
    TRACE("(%p)\n", a1);
}

void WINAPI WebAuthNWriteEventLocalStoreOperationFailure(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5);
}

void WINAPI WebAuthNWriteEventLocalStoreOperationSuccess(void *a1, void *a2, void *a3, void *a4)
{
    TRACE("(%p, %p, %p, %p)\n", a1, a2, a3, a4);
}

void WINAPI WebAuthNWriteEventSyncState(void *a1)
{
    TRACE("(%p)\n", a1);
}

void WINAPI WebAuthNWriteEventSyncTrustedGroupDeletion(void)
{
    TRACE("()\n");
}
