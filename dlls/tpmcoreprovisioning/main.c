/*
 * TPM Core Provisioning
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

WINE_DEFAULT_DEBUG_CHANNEL(tpmprov);

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI Tpm20CanClearUsingAuthPolicy(BOOL *can_clear)
{
    FIXME("(%p) stub\n", can_clear);
    if (!can_clear) return E_INVALIDARG;
    *can_clear = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm20ClearUsingAuthPolicy(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm20GetCompleteManufacturerVersion(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm20GetResetResumeCount(DWORD *reset_count, DWORD *resume_count)
{
    FIXME("(%p, %p) stub\n", reset_count, resume_count);
    if (reset_count) *reset_count = 0;
    if (resume_count) *resume_count = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm20IsResetLockoutCountNeeded(BOOL *needed)
{
    FIXME("(%p) stub\n", needed);
    if (needed) *needed = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm20ResetLockoutCountIfNeeded(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm2CreateWindowsNvBits(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm2ReadWindowsNvBit(DWORD bit, BOOL *value)
{
    FIXME("(%lu, %p) stub\n", bit, value);
    if (value) *value = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI Tpm2SetWindowsNvBit(DWORD bit)
{
    FIXME("(%lu) stub\n", bit);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmAddBlockedCommand(DWORD ordinal)
{
    FIXME("(%#lx) stub\n", ordinal);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmChangeOwnerAuth(const WCHAR *old_auth, const WCHAR *new_auth,
        DWORD flags, void *a4)
{
    FIXME("(%p, %p, %#lx, %p) stub\n", old_auth, new_auth, flags, a4);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCheckCreateWindowsAIK(BOOL *created)
{
    FIXME("(%p) stub\n", created);
    if (created) *created = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCheckIFXRSAKeyGenVulnerability(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmClear(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmClearUsingPhysicalPresence(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmClearWithPolicyOrPPI(DWORD flags, void *a2)
{
    FIXME("(%#lx, %p) stub\n", flags, a2);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmConvertToOwnerAuth(const WCHAR *password, WCHAR *out_auth, DWORD *cch)
{
    FIXME("(%p, %p, %p) stub\n", password, out_auth, cch);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCreateEndorsementKeyPair(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCreateHealthAttestationClaim(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, void *a6, void *a7)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmCreateHealthStatusClaim(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, void *a6, void *a7)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, a7);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmDeleteOwnerAuth(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmDisable(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmDisableAutoProvisioning(BOOL only_for_next_boot)
{
    FIXME("(%d) stub\n", only_for_next_boot);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmEnable(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmEnableAutoProvisioning(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmEnrollWindowsAikCertificate(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGatherLogs(const WCHAR *path)
{
    FIXME("(%s) stub\n", debugstr_w(path));
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGatherTpmData(void *data)
{
    FIXME("(%p) stub\n", data);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetCapLockoutInfo(DWORD *counter, DWORD *max_tries)
{
    FIXME("(%p, %p) stub\n", counter, max_tries);
    if (counter) *counter = 0;
    if (max_tries) *max_tries = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetDeviceInformation(void *info)
{
    FIXME("(%p) stub\n", info);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetDictionaryAttackParameters(DWORD *max_tries, DWORD *recovery_time,
        DWORD *lockout_recovery)
{
    FIXME("(%p, %p, %p) stub\n", max_tries, recovery_time, lockout_recovery);
    if (max_tries) *max_tries = 0;
    if (recovery_time) *recovery_time = 0;
    if (lockout_recovery) *lockout_recovery = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetEffectiveGroupPolicyOwnerAuthLevel(DWORD *level)
{
    FIXME("(%p) stub\n", level);
    if (level) *level = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetEndorsementKeyCertificateState(DWORD *state)
{
    FIXME("(%p) stub\n", state);
    if (state) *state = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetHealthCertRequest(const BYTE *a1, DWORD a2, BYTE **req, DWORD *req_len)
{
    FIXME("(%p, %lu, %p, %p) stub\n", a1, a2, req, req_len);
    if (req) *req = NULL;
    if (req_len) *req_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetInformationFromTcgLog(const BYTE *log, DWORD log_len, DWORD flags,
        void *a4, void *a5, void *a6, void *a7)
{
    FIXME("(%p, %lu, %#lx, %p, %p, %p, %p) stub\n", log, log_len, flags, a4, a5, a6, a7);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetInstalledEkCertificateCount(DWORD flags, DWORD *count, void *a3)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, count, a3);
    if (count) *count = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetIntelMEFirmwareVersion(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetNumberOfEkCertsInNV(DWORD *rsa_count, DWORD *ecc_count)
{
    FIXME("(%p, %p) stub\n", rsa_count, ecc_count);
    if (rsa_count) *rsa_count = 0;
    if (ecc_count) *ecc_count = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetOrderlyShutdownInfo(void *info)
{
    FIXME("(%p) stub\n", info);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetOwnerAuth(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetOwnerAuthForEscrow(DWORD flags, WCHAR *buf, DWORD *cch)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, buf, cch);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetOwnerAuthStatus(DWORD *status)
{
    FIXME("(%p) stub\n", status);
    if (status) *status = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetOwnershipAuthBits(DWORD *bits)
{
    FIXME("(%p) stub\n", bits);
    if (bits) *bits = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPPIVersion(WCHAR *buf, DWORD *cch, DWORD *major, DWORD *minor)
{
    FIXME("(%p, %p, %p, %p) stub\n", buf, cch, major, minor);
    if (buf && cch && *cch) buf[0] = 0;
    if (major) *major = 0;
    if (minor) *minor = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPcrValuesFromHardware(DWORD alg, BYTE *out, DWORD *out_len)
{
    FIXME("(%#lx, %p, %p) stub\n", alg, out, out_len);
    if (out_len) *out_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPhysicalPresenceConfirmationStatus(DWORD op, DWORD *status)
{
    FIXME("(%lu, %p) stub\n", op, status);
    if (status) *status = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPhysicalPresenceRequest(DWORD *req)
{
    FIXME("(%p) stub\n", req);
    if (req) *req = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPhysicalPresenceResponse(DWORD *req, DWORD *resp)
{
    FIXME("(%p, %p) stub\n", req, resp);
    if (req) *req = 0;
    if (resp) *resp = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPhysicalPresenceTransition(DWORD *transition)
{
    FIXME("(%p) stub\n", transition);
    if (transition) *transition = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetPssSalt(BYTE *buf, DWORD len, DWORD *out_len)
{
    FIXME("(%p, %lu, %p) stub\n", buf, len, out_len);
    if (out_len) *out_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetRandomAuthValue(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetSignedEKFromVendorCommand(const BYTE *a1, DWORD a2, const BYTE *a3,
        DWORD a4, BYTE **out, DWORD *out_len)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p) stub\n", a1, a2, a3, a4, out, out_len);
    if (out) *out = NULL;
    if (out_len) *out_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetSrkADThumbprint(const BYTE *a1, DWORD a2, BYTE *thumb, DWORD *thumb_len)
{
    FIXME("(%p, %lu, %p, %p) stub\n", a1, a2, thumb, thumb_len);
    if (thumb_len) *thumb_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetSrkPublicKeyModulus(BYTE **mod, DWORD *mod_len)
{
    FIXME("(%p, %p) stub\n", mod, mod_len);
    if (mod) *mod = NULL;
    if (mod_len) *mod_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetTaskCompletionStatus(DWORD task_id, DWORD *status)
{
    FIXME("(%lu, %p) stub\n", task_id, status);
    if (status) *status = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetTcgLog(BYTE **log, DWORD *log_len)
{
    FIXME("(%p, %p) stub\n", log, log_len);
    if (log) *log = NULL;
    if (log_len) *log_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetTpmVersion(DWORD *version)
{
    TRACE("(%p)\n", version);
    if (!version) return E_INVALIDARG;
    *version = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGetVerificationRequest(const BYTE *a1, DWORD a2, const BYTE *a3, DWORD a4,
        BYTE **req, DWORD *req_len)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p) stub\n", a1, a2, a3, a4, req, req_len);
    if (req) *req = NULL;
    if (req_len) *req_len = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGet_IsPpiVersion12(BOOL *is_v12)
{
    TRACE("(%p)\n", is_v12);
    if (!is_v12) return E_INVALIDARG;
    *is_v12 = FALSE;
    return S_OK;
}

HRESULT WINAPI TpmGet_IsTpmPresent(BOOL *present)
{
    TRACE("(%p)\n", present);
    if (!present) return E_INVALIDARG;
    *present = FALSE;
    return S_OK;
}

HRESULT WINAPI TpmGet_IsTpmVersion20(BOOL *is_v20)
{
    TRACE("(%p)\n", is_v20);
    if (!is_v20) return E_INVALIDARG;
    *is_v20 = FALSE;
    return S_OK;
}

HRESULT WINAPI TpmGet_ManufacturerId(DWORD *id)
{
    FIXME("(%p) stub\n", id);
    if (!id) return E_INVALIDARG;
    *id = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGet_ManufacturerVersion(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGet_ManufacturerVersionInfo(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGet_PhysicalPresenceVersionInfo(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmGet_SpecVersion(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmHasVulnerableFW(BOOL *vulnerable, DWORD *flags)
{
    FIXME("(%p, %p) stub\n", vulnerable, flags);
    if (vulnerable) *vulnerable = FALSE;
    if (flags) *flags = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmImportOwnerAuth(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsActivated(BOOL *activated)
{
    FIXME("(%p) stub\n", activated);
    if (!activated) return E_INVALIDARG;
    *activated = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsAutoProvisioningEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled) return E_INVALIDARG;
    *enabled = FALSE;
    return S_OK;
}

HRESULT WINAPI TpmIsAutoProvisioningEnabledEx(BOOL *enabled, DWORD *flags)
{
    TRACE("(%p, %p)\n", enabled, flags);
    if (!enabled) return E_INVALIDARG;
    *enabled = FALSE;
    if (flags) *flags = 0;
    return S_OK;
}

HRESULT WINAPI TpmIsCommandBlocked(DWORD ordinal, BOOL *blocked)
{
    FIXME("(%#lx, %p) stub\n", ordinal, blocked);
    if (blocked) *blocked = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsCommandPresent(DWORD ordinal, BOOL *present)
{
    FIXME("(%#lx, %p) stub\n", ordinal, present);
    if (present) *present = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsEnabled(BOOL *enabled)
{
    FIXME("(%p) stub\n", enabled);
    if (!enabled) return E_INVALIDARG;
    *enabled = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsEndorsementKeyPairPresent(BOOL *present)
{
    FIXME("(%p) stub\n", present);
    if (!present) return E_INVALIDARG;
    *present = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsFIPS(BOOL *fips)
{
    FIXME("(%p) stub\n", fips);
    if (!fips) return E_INVALIDARG;
    *fips = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsKeyAttestationCapable(BOOL *capable)
{
    FIXME("(%p) stub\n", capable);
    if (!capable) return E_INVALIDARG;
    *capable = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsLockedOut(BOOL *locked)
{
    FIXME("(%p) stub\n", locked);
    if (!locked) return E_INVALIDARG;
    *locked = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsOwned(BOOL *owned)
{
    FIXME("(%p) stub\n", owned);
    if (!owned) return E_INVALIDARG;
    *owned = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsOwnerClearDisabled(BOOL *disabled)
{
    FIXME("(%p) stub\n", disabled);
    if (!disabled) return E_INVALIDARG;
    *disabled = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsOwnershipAllowed(BOOL *allowed)
{
    FIXME("(%p) stub\n", allowed);
    if (!allowed) return E_INVALIDARG;
    *allowed = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsPhysicalClearDisabled(BOOL *disabled)
{
    FIXME("(%p) stub\n", disabled);
    if (!disabled) return E_INVALIDARG;
    *disabled = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsPhysicalPresenceHardwareEnabled(BOOL *enabled)
{
    FIXME("(%p) stub\n", enabled);
    if (!enabled) return E_INVALIDARG;
    *enabled = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsReady(BOOL *ready)
{
    TRACE("(%p)\n", ready);
    if (!ready) return E_INVALIDARG;
    *ready = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsReadyInformation(BOOL *ready, DWORD *info)
{
    TRACE("(%p, %p)\n", ready, info);
    if (ready) *ready = FALSE;
    if (info) *info = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmIsSrkAuthCompatible(BOOL *compatible)
{
    FIXME("(%p) stub\n", compatible);
    if (!compatible) return E_INVALIDARG;
    *compatible = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

BOOL WINAPI TpmIsUseLegacyDictionaryAttackParametersPolicySet(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI TpmOwnerAuthEscrowed(BOOL *escrowed)
{
    FIXME("(%p) stub\n", escrowed);
    if (!escrowed) return E_INVALIDARG;
    *escrowed = FALSE;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmPrepForNgc(DWORD flags, void *a2)
{
    FIXME("(%#lx, %p) stub\n", flags, a2);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmProvision(BOOL force_clear, BOOL force_srk, DWORD *info)
{
    FIXME("(%d, %d, %p) stub\n", force_clear, force_srk, info);
    if (info) *info = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRemoveBlockedCommand(DWORD ordinal)
{
    FIXME("(%#lx) stub\n", ordinal);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmRemoveRegisteredWindowsAIK(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmResetAuthLockOut(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmResetSrkAuth(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSelfTest(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    if (buf && cch && *cch) buf[0] = 0;
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSetDictionaryAttackParameters(DWORD max_tries, DWORD recovery_time,
        DWORD lockout_recovery, void *a4)
{
    FIXME("(%lu, %lu, %lu, %p) stub\n", max_tries, recovery_time, lockout_recovery, a4);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSetInstance(void *instance)
{
    FIXME("(%p) stub\n", instance);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSetPhysicalPresenceRequest(DWORD req)
{
    FIXME("(%lu) stub\n", req);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSetPhysicalPresenceRequestEx(DWORD req, DWORD param)
{
    FIXME("(%lu, %#lx) stub\n", req, param);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmSetToLegacyDictionaryAttackParameters(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmTakeOwnership(const WCHAR *owner_auth)
{
    FIXME("(%p) stub\n", owner_auth);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmTaskLogInformation(void *info)
{
    FIXME("(%p) stub\n", info);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmUnattendedSetup(DWORD a1, DWORD a2, DWORD a3, void *a4)
{
    FIXME("(%#lx, %#lx, %#lx, %p) stub\n", a1, a2, a3, a4);
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmVerifyDeviceHealth(void)
{
    FIXME("() stub\n");
    return TBS_E_TPM_NOT_FOUND;
}

HRESULT WINAPI TpmWriteInformationSnapshotFile(const WCHAR *path)
{
    FIXME("(%s) stub\n", debugstr_w(path));
    return TBS_E_TPM_NOT_FOUND;
}
