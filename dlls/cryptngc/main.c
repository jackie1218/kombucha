/*
 * Next Generation Cryptography / Windows Hello (cryptngc.dll)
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(cryptngc);

/***********************************************************************
 *      FidoCreateCredential (cryptngc.@)
 */
HRESULT WINAPI FidoCreateCredential(void *a1, void *a2, void *a3, void *a4, void *a5,
                                    void *a6, void *a7, void *a8, void *a9)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7, a8, a9);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      FidoGetCredential (cryptngc.@)
 */
HRESULT WINAPI FidoGetCredential(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6, void *a7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      FidoSignWithCredential (cryptngc.@)
 */
HRESULT WINAPI FidoSignWithCredential(void *a1, void *a2, void *a3, void *a4, void *a5,
                                      void *a6, void *a7, void *a8, void *a9, void *a10)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcAddBioProtector (cryptngc.@)
 */
HRESULT WINAPI NgcAddBioProtector(LPCWSTR container, void *a2, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(container), a2, a3);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcAddCompanionDeviceProtector (cryptngc.@)
 */
HRESULT WINAPI NgcAddCompanionDeviceProtector(LPCWSTR container, void *a2, void *a3, void *a4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(container), a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcAddPrebootProtector (cryptngc.@)
 */
HRESULT WINAPI NgcAddPrebootProtector(LPCWSTR container, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%s, %p, %p, %p, %p, %p) stub\n", debugstr_w(container), a2, a3, a4, a5, a6);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCancelPendingUIRequest (cryptngc.@)
 */
HRESULT WINAPI NgcCancelPendingUIRequest(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return S_OK;
}

/***********************************************************************
 *      NgcChangePin (cryptngc.@)
 */
HRESULT WINAPI NgcChangePin(LPCWSTR container, void *a2, void *a3, DWORD flags)
{
    FIXME("(%s, %p, %p, %#lx) stub\n", debugstr_w(container), a2, a3, flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcChangePinSilent (cryptngc.@)
 */
HRESULT WINAPI NgcChangePinSilent(LPCWSTR container, LPCWSTR old_pin, LPCWSTR new_pin, void *a4, DWORD flags)
{
    FIXME("(%s, %p, %p, %p, %#lx) stub\n", debugstr_w(container), old_pin, new_pin, a4, flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateContainer (cryptngc.@)
 */
HRESULT WINAPI NgcCreateContainer(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, void *a4, DWORD a5,
                                  void *a6, DWORD a7, void *a8, DWORD a9, void *a10, void *a11)
{
    FIXME("(%s, %s, %s, ...) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateContainerSilent (cryptngc.@)
 */
HRESULT WINAPI NgcCreateContainerSilent(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, void *a4, DWORD a5,
                                        void *a6, DWORD a7, void *a8)
{
    FIXME("(%s, %s, %s, ...) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateTicketForSmartCardKeyOperation (cryptngc.@)
 */
HRESULT WINAPI NgcCreateTicketForSmartCardKeyOperation(void *a1, void *a2, void *a3, void *a4)
{
    FIXME("(%p, %p, %p, %p) stub\n", a1, a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateTicketForSmartCardVpn (cryptngc.@)
 */
HRESULT WINAPI NgcCreateTicketForSmartCardVpn(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateUserIdKey (cryptngc.@)
 */
HRESULT WINAPI NgcCreateUserIdKey(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, LPCWSTR a4, void *a5,
                                  DWORD a6, void *a7, DWORD a8, void *a9, void *a10)
{
    FIXME("(%s, %s, %s, %s, ...) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateUserIdKeyEx (cryptngc.@)
 */
HRESULT WINAPI NgcCreateUserIdKeyEx(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, LPCWSTR a4, void *a5,
                                    DWORD a6, void *a7, DWORD a8, void *a9, void *a10, DWORD flags)
{
    FIXME("(%s, %s, %s, %s, ..., %#lx) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4), flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcCreateUserIdKeyHandle (cryptngc.@)
 */
HRESULT WINAPI NgcCreateUserIdKeyHandle(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, LPCWSTR a4, void *a5,
                                        DWORD a6, void *a7, DWORD a8, void *a9, void *a10,
                                        DWORD flags, void *a12, void *a13, void *a14)
{
    FIXME("(%s, %s, %s, %s, ..., %#lx) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4), flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDecryptComponentData (cryptngc.@)
 */
HRESULT WINAPI NgcDecryptComponentData(LPCWSTR a1, LPCWSTR a2, void *a3, DWORD a4, void *a5,
                                       DWORD a6, void *a7, DWORD a8, void *a9)
{
    FIXME("(%s, %s, ...) stub\n", debugstr_w(a1), debugstr_w(a2));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDecryptWithUserIdKey (cryptngc.@)
 */
HRESULT WINAPI NgcDecryptWithUserIdKey(LPCWSTR key_name, void *in_buf, DWORD in_len,
                                       void *out_buf, DWORD out_len, DWORD *result_len)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p) stub\n", debugstr_w(key_name), in_buf, in_len, out_buf, out_len, result_len);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDecryptWithUserIdKeySilent (cryptngc.@)
 */
HRESULT WINAPI NgcDecryptWithUserIdKeySilent(LPCWSTR key_name, LPCWSTR pin, void *in_buf, DWORD in_len,
                                             void *out_buf, DWORD out_len, DWORD *result_len)
{
    FIXME("(%s, %p, %p, %lu, %p, %lu, %p) stub\n", debugstr_w(key_name), pin, in_buf, in_len, out_buf, out_len, result_len);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDeleteComponentMetadata (cryptngc.@)
 */
HRESULT WINAPI NgcDeleteComponentMetadata(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, DWORD flags, void *a5)
{
    FIXME("(%s, %s, %s, %#lx, %p) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), flags, a5);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDeleteContainer (cryptngc.@)
 */
HRESULT WINAPI NgcDeleteContainer(LPCWSTR container, void *a2, DWORD flags)
{
    FIXME("(%s, %p, %#lx) stub\n", debugstr_w(container), a2, flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDeleteContainerEx (cryptngc.@)
 */
HRESULT WINAPI NgcDeleteContainerEx(LPCWSTR container, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(container), flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcDeleteUserIdKey (cryptngc.@)
 */
HRESULT WINAPI NgcDeleteUserIdKey(LPCWSTR key_name)
{
    FIXME("(%s) stub\n", debugstr_w(key_name));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcEncryptComponentData (cryptngc.@)
 */
HRESULT WINAPI NgcEncryptComponentData(LPCWSTR a1, LPCWSTR a2, void *a3, DWORD a4,
                                       void *a5, DWORD a6, void *a7, void *a8)
{
    FIXME("(%s, %s, ...) stub\n", debugstr_w(a1), debugstr_w(a2));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcEncryptWithAsymmetricKey (cryptngc.@)
 */
HRESULT WINAPI NgcEncryptWithAsymmetricKey(void *key, void *in_buf, DWORD in_len,
                                           void *out_buf, DWORD out_len, DWORD *result_len)
{
    FIXME("(%p, %p, %lu, %p, %lu, %p) stub\n", key, in_buf, in_len, out_buf, out_len, result_len);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcEnumContainers (cryptngc.@)
 */
HRESULT WINAPI NgcEnumContainers(void *a1, void **container, void **enum_state)
{
    FIXME("(%p, %p, %p) stub\n", a1, container, enum_state);
    if (container) *container = NULL;
    return NTE_NO_MORE_ITEMS;
}

/***********************************************************************
 *      NgcEnumUserIdKeys (cryptngc.@)
 */
HRESULT WINAPI NgcEnumUserIdKeys(LPCWSTR container, void *a2, void *a3, void *a4, void **key, void **enum_state)
{
    FIXME("(%s, %p, %p, %p, %p, %p) stub\n", debugstr_w(container), a2, a3, a4, key, enum_state);
    if (key) *key = NULL;
    return NTE_NO_MORE_ITEMS;
}

/***********************************************************************
 *      NgcEstablishSecureSession (cryptngc.@)
 */
HRESULT WINAPI NgcEstablishSecureSession(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcFreeEnumState (cryptngc.@)
 */
void WINAPI NgcFreeEnumState(void *enum_state)
{
    TRACE("(%p)\n", enum_state);
    if (enum_state)
        HeapFree(GetProcessHeap(), 0, enum_state);
}

/***********************************************************************
 *      NgcFreeUnlockedContainerTimeouts (cryptngc.@)
 */
void WINAPI NgcFreeUnlockedContainerTimeouts(void *timeouts, DWORD count)
{
    TRACE("(%p, %lu)\n", timeouts, count);
    if (timeouts)
        HeapFree(GetProcessHeap(), 0, timeouts);
}

/***********************************************************************
 *      NgcGetComponentMetadata (cryptngc.@)
 */
HRESULT WINAPI NgcGetComponentMetadata(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, void *out_buf,
                                       DWORD out_len, DWORD *result_len, DWORD flags)
{
    FIXME("(%s, %s, %s, %p, %lu, %p, %#lx) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), out_buf, out_len, result_len, flags);
    return NTE_NOT_FOUND;
}

/***********************************************************************
 *      NgcGetDefaultDecryptionKeyName (cryptngc.@)
 */
HRESULT WINAPI NgcGetDefaultDecryptionKeyName(LPCWSTR user_sid, DWORD a2, DWORD a3, WCHAR **key_name)
{
    FIXME("(%s, %#lx, %#lx, %p) stub\n", debugstr_w(user_sid), a2, a3, key_name);
    if (key_name) *key_name = NULL;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetEventInterface (cryptngc.@)
 */
HRESULT WINAPI NgcGetEventInterface(void **iface)
{
    FIXME("(%p) stub\n", iface);
    if (!iface)
        return E_INVALIDARG;
    *iface = NULL;
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetKeyAttestationForContainerService (cryptngc.@)
 */
HRESULT WINAPI NgcGetKeyAttestationForContainerService(LPCWSTR container, void *a2, DWORD a3,
                                                       void *a4, DWORD a5, void *a6, DWORD a7)
{
    FIXME("(%s, ...) stub\n", debugstr_w(container));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetKeyAttestationForUserIdKey (cryptngc.@)
 */
HRESULT WINAPI NgcGetKeyAttestationForUserIdKey(LPCWSTR key_name, void *a2, DWORD a3,
                                                void *a4, DWORD a5, void *a6, DWORD a7)
{
    FIXME("(%s, ...) stub\n", debugstr_w(key_name));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetKeyAttestationForUserIdKey2 (cryptngc.@)
 */
HRESULT WINAPI NgcGetKeyAttestationForUserIdKey2(LPCWSTR key_name, void *a2, DWORD a3,
                                                 void *a4, DWORD a5, void *a6, DWORD a7,
                                                 void *a8, void *a9)
{
    FIXME("(%s, ...) stub\n", debugstr_w(key_name));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetKeyImplType (cryptngc.@)
 */
HRESULT WINAPI NgcGetKeyImplType(LPCWSTR key_name, DWORD *impl_type)
{
    FIXME("(%s, %p) stub\n", debugstr_w(key_name), impl_type);
    if (impl_type) *impl_type = 0;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetLogonDecryptionKeyName (cryptngc.@)
 */
HRESULT WINAPI NgcGetLogonDecryptionKeyName(LPCWSTR user_sid, DWORD a2, DWORD a3, WCHAR **key_name)
{
    FIXME("(%s, %#lx, %#lx, %p) stub\n", debugstr_w(user_sid), a2, a3, key_name);
    if (key_name) *key_name = NULL;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetLogonDecryptionKeyNameForFirstLogonAfterUpgradeFromThreshold (cryptngc.@)
 */
HRESULT WINAPI NgcGetLogonDecryptionKeyNameForFirstLogonAfterUpgradeFromThreshold(LPCWSTR user_sid, WCHAR **key_name)
{
    FIXME("(%s, %p) stub\n", debugstr_w(user_sid), key_name);
    if (key_name) *key_name = NULL;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetPolicy (cryptngc.@)
 */
HRESULT WINAPI NgcGetPolicy(LPCWSTR user_sid, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%s, %p, %p, %p, %p) stub\n", debugstr_w(user_sid), a2, a3, a4, a5);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetPregenKeyState (cryptngc.@)
 */
HRESULT WINAPI NgcGetPregenKeyState(LPCWSTR user_sid, void *a2, void *a3, void *a4)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(user_sid), a2, a3, a4);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetPregenUserKey (cryptngc.@)
 */
HRESULT WINAPI NgcGetPregenUserKey(LPCWSTR user_sid, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%s, %p, %p, %p, %p, %p) stub\n", debugstr_w(user_sid), a2, a3, a4, a5, a6);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcGetUnlockedContainerTimeOuts (cryptngc.@)
 */
HRESULT WINAPI NgcGetUnlockedContainerTimeOuts(void **timeouts, DWORD *count)
{
    TRACE("(%p, %p)\n", timeouts, count);
    if (!timeouts || !count)
        return E_INVALIDARG;
    *timeouts = NULL;
    *count = 0;
    return S_OK;
}

/***********************************************************************
 *      NgcGetUserIdKeyCertificate (cryptngc.@)
 */
HRESULT WINAPI NgcGetUserIdKeyCertificate(LPCWSTR key_name, void **cert)
{
    FIXME("(%s, %p) stub\n", debugstr_w(key_name), cert);
    if (cert) *cert = NULL;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetUserIdKeyContainerStatus (cryptngc.@)
 */
HRESULT WINAPI NgcGetUserIdKeyContainerStatus(LPCWSTR key_name, DWORD *status)
{
    FIXME("(%s, %p) stub\n", debugstr_w(key_name), status);
    if (status) *status = 0;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetUserIdKeyName (cryptngc.@)
 */
HRESULT WINAPI NgcGetUserIdKeyName(LPCWSTR a1, void *a2, WCHAR **key_name)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(a1), a2, key_name);
    if (key_name) *key_name = NULL;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcGetUserIdKeyPublicKey (cryptngc.@)
 */
HRESULT WINAPI NgcGetUserIdKeyPublicKey(LPCWSTR key_name, void **pub_key, DWORD *pub_key_len)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(key_name), pub_key, pub_key_len);
    if (pub_key) *pub_key = NULL;
    if (pub_key_len) *pub_key_len = 0;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcIsAnyContainerInVsm (cryptngc.@)
 */
HRESULT WINAPI NgcIsAnyContainerInVsm(BOOL *in_vsm)
{
    TRACE("(%p)\n", in_vsm);
    if (!in_vsm)
        return E_INVALIDARG;
    *in_vsm = FALSE;
    return S_OK;
}

/***********************************************************************
 *      NgcIsContainerUnlocked (cryptngc.@)
 */
HRESULT WINAPI NgcIsContainerUnlocked(LPCWSTR container, BOOL *unlocked)
{
    TRACE("(%s, %p)\n", debugstr_w(container), unlocked);
    if (!unlocked)
        return E_INVALIDARG;
    *unlocked = FALSE;
    return S_OK;
}

/***********************************************************************
 *      NgcIsPinRemovable (cryptngc.@)
 */
HRESULT WINAPI NgcIsPinRemovable(LPCWSTR container, void *a2, void *a3, BOOL *removable)
{
    TRACE("(%s, %p, %p, %p)\n", debugstr_w(container), a2, a3, removable);
    if (!removable)
        return E_INVALIDARG;
    *removable = FALSE;
    return S_OK;
}

/***********************************************************************
 *      NgcNotifyVscProvisioned (cryptngc.@)
 */
HRESULT WINAPI NgcNotifyVscProvisioned(void)
{
    FIXME("() stub\n");
    return S_OK;
}

/***********************************************************************
 *      NgcOpenUserIdKey (cryptngc.@)
 */
HRESULT WINAPI NgcOpenUserIdKey(LPCWSTR key_name, void **key_handle)
{
    FIXME("(%s, %p) stub\n", debugstr_w(key_name), key_handle);
    if (key_handle) *key_handle = NULL;
    return NTE_NO_KEY;
}

/***********************************************************************
 *      NgcPackAuthBuffer (cryptngc.@)
 */
HRESULT WINAPI NgcPackAuthBuffer(void *a1, DWORD a2, LPCWSTR a3, LPCWSTR a4, LPCWSTR a5,
                                 LPCWSTR a6, void *a7, DWORD a8, void *a9, void *a10, void *a11)
{
    FIXME("(%p, %#lx, %s, ...) stub\n", a1, a2, debugstr_w(a3));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcPackAuthBufferEx (cryptngc.@)
 */
HRESULT WINAPI NgcPackAuthBufferEx(void *a1, DWORD a2, LPCWSTR a3, LPCWSTR a4, LPCWSTR a5,
                                   LPCWSTR a6, void *a7, DWORD a8, void *a9, void *a10,
                                   void *a11, DWORD flags)
{
    FIXME("(%p, %#lx, %s, ..., %#lx) stub\n", a1, a2, debugstr_w(a3), flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcPackPasswordChangeAuthBuffer (cryptngc.@)
 */
HRESULT WINAPI NgcPackPasswordChangeAuthBuffer(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, LPCWSTR a4,
                                               void *a5, DWORD a6, void *a7, void *a8)
{
    FIXME("(%s, %s, ...) stub\n", debugstr_w(a1), debugstr_w(a2));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcQueryEffectiveCertPolicy (cryptngc.@)
 */
HRESULT WINAPI NgcQueryEffectiveCertPolicy(LPCWSTR user_sid, void *a2, DWORD *policy)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(user_sid), a2, policy);
    if (policy) *policy = 0;
    return S_OK;
}

/***********************************************************************
 *      NgcQueryEnabled (cryptngc.@)
 */
HRESULT WINAPI NgcQueryEnabled(LPCWSTR user_sid, void *a2, void *a3, void *a4, BOOL *enabled, void *a6)
{
    TRACE("(%s, %p, %p, %p, %p, %p)\n", debugstr_w(user_sid), a2, a3, a4, enabled, a6);
    if (enabled) *enabled = FALSE;
    return S_OK;
}

/***********************************************************************
 *      NgcQueryHardwarePolicy (cryptngc.@)
 */
HRESULT WINAPI NgcQueryHardwarePolicy(LPCWSTR user_sid, void *a2, void *a3, DWORD *policy)
{
    FIXME("(%s, %p, %p, %p) stub\n", debugstr_w(user_sid), a2, a3, policy);
    if (policy) *policy = 0;
    return S_OK;
}

/***********************************************************************
 *      NgcRemoveBioProtector (cryptngc.@)
 */
HRESULT WINAPI NgcRemoveBioProtector(LPCWSTR container)
{
    FIXME("(%s) stub\n", debugstr_w(container));
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcRemoveCompanionDeviceProtector (cryptngc.@)
 */
HRESULT WINAPI NgcRemoveCompanionDeviceProtector(LPCWSTR container, void *a2, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(container), a2, a3);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcRemovePrebootProtector (cryptngc.@)
 */
HRESULT WINAPI NgcRemovePrebootProtector(LPCWSTR container, void *a2, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(container), a2, a3);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcSecureSessionCommand (cryptngc.@)
 */
HRESULT WINAPI NgcSecureSessionCommand(void *session, void *in_buf, DWORD in_len,
                                       void *out_buf, DWORD out_len, DWORD *result_len)
{
    FIXME("(%p, %p, %lu, %p, %lu, %p) stub\n", session, in_buf, in_len, out_buf, out_len, result_len);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcSetComponentMetadata (cryptngc.@)
 */
HRESULT WINAPI NgcSetComponentMetadata(LPCWSTR a1, LPCWSTR a2, LPCWSTR a3, void *in_buf,
                                       DWORD in_len, void *a6, DWORD flags)
{
    FIXME("(%s, %s, %s, %p, %lu, %p, %#lx) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), in_buf, in_len, a6, flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcSignWithUserIdKey (cryptngc.@)
 */
HRESULT WINAPI NgcSignWithUserIdKey(LPCWSTR key_name, void *hash, DWORD hash_len,
                                    void *sig, DWORD sig_len, DWORD *result_len)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p) stub\n", debugstr_w(key_name), hash, hash_len, sig, sig_len, result_len);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcSignWithUserIdKeyAndPadding (cryptngc.@)
 */
HRESULT WINAPI NgcSignWithUserIdKeyAndPadding(LPCWSTR key_name, void *hash, DWORD hash_len,
                                              void *padding, void *a5, DWORD a6, void *sig,
                                              DWORD sig_len, DWORD *result_len, DWORD flags)
{
    FIXME("(%s, %p, %lu, %p, ..., %#lx) stub\n", debugstr_w(key_name), hash, hash_len, padding, flags);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcSignWithUserIdKeyEx (cryptngc.@)
 */
HRESULT WINAPI NgcSignWithUserIdKeyEx(LPCWSTR key_name, void *hash, DWORD hash_len,
                                      void *sig, DWORD sig_len, DWORD *result_len,
                                      DWORD flags, void *a8)
{
    FIXME("(%s, %p, %lu, %p, %lu, %p, %#lx, %p) stub\n", debugstr_w(key_name), hash, hash_len, sig, sig_len, result_len, flags, a8);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcSignWithUserIdKeySilent (cryptngc.@)
 */
HRESULT WINAPI NgcSignWithUserIdKeySilent(LPCWSTR key_name, LPCWSTR pin, void *hash, DWORD hash_len,
                                          void *sig, DWORD sig_len, DWORD *result_len)
{
    FIXME("(%s, %p, %p, %lu, %p, %lu, %p) stub\n", debugstr_w(key_name), pin, hash, hash_len, sig, sig_len, result_len);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcUnpackAuthBuffer (cryptngc.@)
 */
HRESULT WINAPI NgcUnpackAuthBuffer(void *buf, DWORD buf_len, void *a3, void *a4,
                                   void *a5, void *a6, void *a7, void *a8)
{
    FIXME("(%p, %lu, %p, %p, %p, %p, %p, %p) stub\n", buf, buf_len, a3, a4, a5, a6, a7, a8);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcUnpackCredData (cryptngc.@)
 */
HRESULT WINAPI NgcUnpackCredData(void *buf, DWORD buf_len, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %lu, %p, %p, %p, %p) stub\n", buf, buf_len, a3, a4, a5, a6);
    return NTE_NOT_SUPPORTED;
}

/***********************************************************************
 *      NgcUnpackPasswordChangeAuthBuffer (cryptngc.@)
 */
HRESULT WINAPI NgcUnpackPasswordChangeAuthBuffer(void *buf, DWORD buf_len, void *a3, void *a4,
                                                 void *a5, void *a6, void *a7, void *a8)
{
    FIXME("(%p, %lu, %p, %p, %p, %p, %p, %p) stub\n", buf, buf_len, a3, a4, a5, a6, a7, a8);
    return NTE_NOT_SUPPORTED;
}
