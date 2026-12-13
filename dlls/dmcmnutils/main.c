/*
 * Device Management Common Utilities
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
#include "winreg.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dmcmnutils);

HRESULT WINAPI ComputeHmac(const BYTE *key, DWORD key_len, const BYTE *data, DWORD data_len,
        const WCHAR *alg, DWORD flags, BYTE *out, DWORD *out_len)
{
    FIXME("(%p, %lu, %p, %lu, %s, %#lx, %p, %p) stub\n",
            key, key_len, data, data_len, debugstr_w(alg), flags, out, out_len);
    if (!key || !data || !out_len) return E_INVALIDARG;
    *out_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateBstrArray(void *a1, void *a2, void *a3, DWORD a4)
{
    FIXME("(%p, %p, %p, %#lx) stub\n", a1, a2, a3, a4);
    if (!a1 || !a2) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateRebootCSPTasksFromRegistry(const WCHAR *path)
{
    FIXME("(%s) stub\n", debugstr_w(path));
    return E_NOTIMPL;
}

HRESULT WINAPI DMGetClientHardwareUID(WCHAR *buf, DWORD cch)
{
    FIXME("(%p, %lu) stub\n", buf, cch);
    if (!buf || !cch) return E_INVALIDARG;
    buf[0] = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DMGetDeviceClientID(WCHAR **out)
{
    FIXME("(%p) stub\n", out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DMSetDeviceClientID(const WCHAR *id)
{
    FIXME("(%s) stub\n", debugstr_w(id));
    if (!id) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI DeleteRebootCSPTaskInRegistry(const WCHAR *a1, const WCHAR *a2)
{
    FIXME("(%s, %s) stub\n", debugstr_w(a1), debugstr_w(a2));
    return E_NOTIMPL;
}

HRESULT WINAPI DmCancelGetUserPermissionAsync(void *ctx)
{
    FIXME("(%p) stub\n", ctx);
    return E_NOTIMPL;
}

HRESULT WINAPI DmCheckAik(const WCHAR *aik_name, BOOL *exists)
{
    FIXME("(%s, %p) stub\n", debugstr_w(aik_name), exists);
    if (exists) *exists = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI DmCheckIfAadAccountLoggedOn(BOOL *logged_on)
{
    FIXME("(%p) stub\n", logged_on);
    if (!logged_on) return E_INVALIDARG;
    *logged_on = FALSE;
    return S_OK;
}

HRESULT WINAPI DmCleanupAgentGovernanceAgentIds(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI DmCopyDirectoryRecursive(const WCHAR *src, const WCHAR *dst)
{
    FIXME("(%s, %s) stub\n", debugstr_w(src), debugstr_w(dst));
    if (!src || !dst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HANDLE WINAPI DmCreateFileSafe(const WCHAR *filename, DWORD access, DWORD share,
        SECURITY_ATTRIBUTES *sa, DWORD disposition, DWORD flags, HANDLE template_file)
{
    FIXME("(%s, %#lx, %#lx, %p, %lu, %#lx, %p) stub\n",
            debugstr_w(filename), access, share, sa, disposition, flags, template_file);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return INVALID_HANDLE_VALUE;
}

HRESULT WINAPI DmCreateTask(const WCHAR *folder, const WCHAR *name, const WCHAR *xml,
        const WCHAR *sddl, DWORD flags, DWORD logon_type)
{
    FIXME("(%s, %s, %p, %s, %#lx, %lu) stub\n",
            debugstr_w(folder), debugstr_w(name), xml, debugstr_w(sddl), flags, logon_type);
    return E_NOTIMPL;
}

HRESULT WINAPI DmDeleteTask(const WCHAR *folder, const WCHAR *name, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(folder), debugstr_w(name), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DmDeleteTaskFolder(const WCHAR *folder, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(folder), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DmDiagnoseEkAikMissing(void *a1, DWORD a2, void *a3, DWORD a4, void *a5)
{
    FIXME("(%p, %#lx, %p, %#lx, %p) stub\n", a1, a2, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI DmDisableTask(const WCHAR *folder, const WCHAR *name, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(folder), debugstr_w(name), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DmEnableTask(const WCHAR *folder, const WCHAR *name, DWORD flags)
{
    FIXME("(%s, %s, %#lx) stub\n", debugstr_w(folder), debugstr_w(name), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DmEnumUsers(void **users, DWORD *count)
{
    FIXME("(%p, %p) stub\n", users, count);
    if (users) *users = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmExecuteProcessAndCollect(const WCHAR *app, const WCHAR *cmd, DWORD timeout,
        void *a4, void *a5)
{
    FIXME("(%s, %s, %lu, %p, %p) stub\n", debugstr_w(app), debugstr_w(cmd), timeout, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGenerateAttestationClaims(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, DWORD a6, void *a7, DWORD a8, void *a9, DWORD a10, void *a11, DWORD a12,
        void *a13, DWORD a14, void *a15, void *a16)
{
    FIXME("(%p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGenerateMaaAttestationClaims(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, DWORD a6, void *a7, DWORD a8, void *a9, DWORD a10, void *a11, DWORD a12,
        void *a13, DWORD a14, void *a15, void *a16)
{
    FIXME("(%p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGenerateMaaAttestationClaimsOld(void *a1, DWORD a2, void *a3, DWORD a4,
        void *a5, DWORD a6, void *a7, DWORD a8, void *a9, void *a10, void *a11)
{
    FIXME("(%p, %#lx, %p, %#lx, %p, %#lx, %p, %#lx, %p, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAadDeviceMdmEnrollmentResourceUrlForRecovery(const WCHAR *a1, const WCHAR *a2,
        void *a3, void *a4)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(a1), debugstr_w(a2), a3, a4);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAadDeviceMdmEnrollmentResourceUrlWithDiscovery(const WCHAR *a1, const WCHAR *a2,
        const WCHAR *a3, const WCHAR *a4, void *a5, void *a6)
{
    FIXME("(%s, %s, %s, %s, %p, %p) stub\n",
            debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4), a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAadDeviceToken(const WCHAR *a1, const WCHAR *a2, void *a3, void *a4)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(a1), debugstr_w(a2), a3, a4);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAadDeviceTokenWithDiscovery(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3,
        const WCHAR *a4, void *a5, void *a6)
{
    FIXME("(%s, %s, %s, %s, %p, %p) stub\n",
            debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4), a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAadEnrollmentResource(const WCHAR *a1, WCHAR **out)
{
    FIXME("(%s, %p) stub\n", debugstr_w(a1), out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAadUserToken(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3,
        void *a4, void *a5)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetActiveUserSid(WCHAR **sid)
{
    FIXME("(%p) stub\n", sid);
    if (!sid) return E_INVALIDARG;
    *sid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAikKeyForAlgorithm(const WCHAR *alg, DWORD flags, void *a3, void *a4, void *a5)
{
    FIXME("(%s, %#lx, %p, %p, %p) stub\n", debugstr_w(alg), flags, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetAllActiveUserSids(WCHAR ***sids, DWORD *count)
{
    FIXME("(%p, %p) stub\n", sids, count);
    if (sids) *sids = NULL;
    if (count) *count = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetCorrelationVectorForDmSession(char **cv)
{
    FIXME("(%p) stub\n", cv);
    if (cv) *cv = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetCurrentUserSid(WCHAR **sid)
{
    FIXME("(%p) stub\n", sid);
    if (!sid) return E_INVALIDARG;
    *sid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetCurrentUserToken(HANDLE *token)
{
    FIXME("(%p) stub\n", token);
    if (!token) return E_INVALIDARG;
    *token = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetIMEI(WCHAR **imei)
{
    FIXME("(%p) stub\n", imei);
    if (imei) *imei = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetKeyFromContext(void *ctx, const WCHAR *name, void **key)
{
    FIXME("(%p, %s, %p) stub\n", ctx, debugstr_w(name), key);
    if (key) *key = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetKeyNameFromContext(void *ctx, WCHAR **name, DWORD *flags)
{
    FIXME("(%p, %p, %p) stub\n", ctx, name, flags);
    if (name) *name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetSmbiosSerialNumber(WCHAR **serial)
{
    FIXME("(%p) stub\n", serial);
    if (serial) *serial = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetTargetAik(const WCHAR *a1, void *a2, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(a1), a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetTargetAikWithRetry(const WCHAR *a1, DWORD a2, DWORD a3, void *a4, void *a5)
{
    FIXME("(%s, %lu, %lu, %p, %p) stub\n", debugstr_w(a1), a2, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetTpmInfo(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetTpmIsAlgorithmSupported(DWORD alg, BOOL *supported)
{
    FIXME("(%#lx, %p) stub\n", alg, supported);
    if (supported) *supported = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetTpmState(DWORD *state)
{
    FIXME("(%p) stub\n", state);
    if (!state) return E_INVALIDARG;
    *state = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetUserEditFieldInput(void *a1, void *a2, void *a3, void *a4, void *a5,
        void *a6, void *a7, void *a8, void *a9, void *a10)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetUserOidFromTokenBroker(const WCHAR *a1, void *a2, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(a1), a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetUserPermission(void *a1, void *a2, void *a3, void *a4, void *a5,
        void *a6, void *a7, void *a8, void *a9)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetUserPermissionAsync(void *a1, void *a2, void *a3, void *a4, void *a5,
        void *a6, void *a7, void *a8, void *a9, void *a10)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p) stub\n",
            a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetUserSidFromToken(HANDLE token, WCHAR **sid)
{
    FIXME("(%p, %p) stub\n", token, sid);
    if (sid) *sid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmGetUserTokenFromSid(const WCHAR *sid, HANDLE *token, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(sid), token, a3);
    if (token) *token = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmImpersonate(const WCHAR *sid)
{
    FIXME("(%s) stub\n", debugstr_w(sid));
    return E_NOTIMPL;
}

HRESULT WINAPI DmInformUser(void *a1, void *a2, void *a3, void *a4, void *a5, void *a6)
{
    FIXME("(%p, %p, %p, %p, %p, %p) stub\n", a1, a2, a3, a4, a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI DmInitializeCVForLocalConfigSession(const WCHAR *session)
{
    FIXME("(%s) stub\n", debugstr_w(session));
    return S_OK;
}

HRESULT WINAPI DmInitializeContainer(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI DmInvalidateAadDeviceToken(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3));
    return E_NOTIMPL;
}

HRESULT WINAPI DmInvalidateAadUserToken(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3));
    return E_NOTIMPL;
}

HRESULT WINAPI DmIsDeviceConnected(BOOL *connected)
{
    FIXME("(%p) stub\n", connected);
    if (!connected) return E_INVALIDARG;
    *connected = TRUE;
    return S_OK;
}

HRESULT WINAPI DmIsDeviceRoaming(BOOL *roaming)
{
    FIXME("(%p) stub\n", roaming);
    if (!roaming) return E_INVALIDARG;
    *roaming = FALSE;
    return S_OK;
}

HRESULT WINAPI DmIsRunningInSystemContext(BOOL *is_system)
{
    FIXME("(%p) stub\n", is_system);
    if (!is_system) return E_INVALIDARG;
    *is_system = FALSE;
    return S_OK;
}

HRESULT WINAPI DmIsSystemOrAdmin(BOOL *is_admin)
{
    FIXME("(%p) stub\n", is_admin);
    if (!is_admin) return E_INVALIDARG;
    *is_admin = TRUE;
    return S_OK;
}

HRESULT WINAPI DmIsSystemOrUserIsAdmin(BOOL *is_admin)
{
    FIXME("(%p) stub\n", is_admin);
    if (!is_admin) return E_INVALIDARG;
    *is_admin = TRUE;
    return S_OK;
}

HRESULT WINAPI DmIsTaskScheduled(const WCHAR *folder, const WCHAR *name, BOOL *scheduled, void *a4)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(folder), debugstr_w(name), scheduled, a4);
    if (scheduled) *scheduled = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI DmIsTaskScheduledAndEnabled(const WCHAR *folder, const WCHAR *name,
        BOOL *scheduled, BOOL *enabled, void *a5)
{
    FIXME("(%s, %s, %p, %p, %p) stub\n",
            debugstr_w(folder), debugstr_w(name), scheduled, enabled, a5);
    if (scheduled) *scheduled = FALSE;
    if (enabled) *enabled = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI DmMdmSign(const BYTE *data, DWORD len, BYTE **sig, DWORD *sig_len)
{
    FIXME("(%p, %lu, %p, %p) stub\n", data, len, sig, sig_len);
    if (sig) *sig = NULL;
    if (sig_len) *sig_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmPlayNotificationSound(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI DmProcessAgentGovernancePolicy(void *a1, void *a2)
{
    FIXME("(%p, %p) stub\n", a1, a2);
    return E_NOTIMPL;
}

HRESULT WINAPI DmQueryGraphAgentUser(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p) stub\n", a1, a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI DmRaiseToastNotification(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3,
        const WCHAR *a4, DWORD a5, void *a6)
{
    FIXME("(%s, %s, %s, %s, %#lx, %p) stub\n",
            debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4), a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI DmRaiseToastNotificationAndWait(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3,
        const WCHAR *a4, DWORD a5, DWORD a6, void *a7, void *a8, void *a9)
{
    FIXME("(%s, %s, %s, %s, %#lx, %#lx, %p, %p, %p) stub\n",
            debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), debugstr_w(a4), a5, a6, a7, a8, a9);
    return E_NOTIMPL;
}

HRESULT WINAPI DmRegisterRoamingNotification(void *cb, void **handle)
{
    FIXME("(%p, %p) stub\n", cb, handle);
    if (handle) *handle = NULL;
    return E_NOTIMPL;
}

void WINAPI DmReleaseContainer(void)
{
    FIXME("() stub\n");
}

HRESULT WINAPI DmRemoveToastNotification(const WCHAR *tag, const WCHAR *group)
{
    FIXME("(%s, %s) stub\n", debugstr_w(tag), debugstr_w(group));
    return E_NOTIMPL;
}

HRESULT WINAPI DmRemoveToastNotificationByExecutablePath(const WCHAR *path)
{
    FIXME("(%s) stub\n", debugstr_w(path));
    return E_NOTIMPL;
}

HRESULT WINAPI DmRequestAadUserToken(const WCHAR *a1, const WCHAR *a2, void *a3, void *a4)
{
    FIXME("(%s, %s, %p, %p) stub\n", debugstr_w(a1), debugstr_w(a2), a3, a4);
    return E_NOTIMPL;
}

HRESULT WINAPI DmRevertToSelf(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI DmRunTask(const WCHAR *folder, const WCHAR *name, DWORD flags, void *a4)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(folder), debugstr_w(name), flags, a4);
    return E_NOTIMPL;
}

HRESULT WINAPI DmSetWindowsAIKStorageLocationOld(const WCHAR *loc)
{
    FIXME("(%s) stub\n", debugstr_w(loc));
    return E_NOTIMPL;
}

HRESULT WINAPI DmStartContainerActivity(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return E_NOTIMPL;
}

HRESULT WINAPI DmStopContainerActivity(void *a1)
{
    FIXME("(%p) stub\n", a1);
    return E_NOTIMPL;
}

HRESULT WINAPI DmUnregisterRoamingNotification(void *handle)
{
    FIXME("(%p) stub\n", handle);
    return E_NOTIMPL;
}

HRESULT WINAPI DmWnfGetNotification(ULONGLONG state_name, DWORD buf_size, void *buf,
        DWORD *out_size, DWORD timeout)
{
    FIXME("(%I64x, %lu, %p, %p, %lu) stub\n", state_name, buf_size, buf, out_size, timeout);
    if (!buf_size || !buf || !out_size) return E_INVALIDARG;
    *out_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmWnfPublish(ULONGLONG state_name, const void *data, DWORD size)
{
    FIXME("(%I64x, %p, %lu) stub\n", state_name, data, size);
    if (!data || !size) return S_OK;
    return E_NOTIMPL;
}

HRESULT WINAPI DmWnfQuery(ULONGLONG state_name, DWORD buf_size, void *buf, DWORD *out_size)
{
    FIXME("(%I64x, %lu, %p, %p) stub\n", state_name, buf_size, buf, out_size);
    if (!buf_size || !buf || !out_size) return E_INVALIDARG;
    *out_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI GetHeader(const WCHAR *headers, const WCHAR *name, WCHAR **value)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(headers), debugstr_w(name), value);
    if (value) *value = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetICCID(WCHAR **iccid)
{
    FIXME("(%p) stub\n", iccid);
    if (iccid) *iccid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetIMEI(WCHAR **imei)
{
    FIXME("(%p) stub\n", imei);
    if (imei) *imei = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetIMSI(WCHAR **imsi)
{
    FIXME("(%p) stub\n", imsi);
    if (imsi) *imsi = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetIMSIByIccID(const WCHAR *iccid, WCHAR **imsi, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(iccid), imsi, a3);
    if (imsi) *imsi = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPGListRegKeyName(const WCHAR *a1, WCHAR **out)
{
    FIXME("(%s, %p) stub\n", debugstr_w(a1), out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPhoneNumber(WCHAR **number)
{
    FIXME("(%p) stub\n", number);
    if (number) *number = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI GetPhoneUID(WCHAR **uid)
{
    FIXME("(%p) stub\n", uid);
    if (uid) *uid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI Hash_Create(DWORD buckets, void *hash_fn, void *cmp_fn, void *free_fn, void **table)
{
    FIXME("(%lu, %p, %p, %p, %p) stub\n", buckets, hash_fn, cmp_fn, free_fn, table);
    if (!table) return E_INVALIDARG;
    *table = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI Hash_Delete(void *table, const void *key, void **val)
{
    FIXME("(%p, %p, %p) stub\n", table, key, val);
    if (!table) return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI Hash_Destroy(void *table)
{
    FIXME("(%p) stub\n", table);
}

void WINAPI Hash_DestroyCallback(void *table, void *cb, void *ctx)
{
    FIXME("(%p, %p, %p) stub\n", table, cb, ctx);
}

HRESULT WINAPI Hash_EnumCallback(void *table, void *cb, void *ctx)
{
    FIXME("(%p, %p, %p) stub\n", table, cb, ctx);
    if (!table) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI Hash_Get(void *table, const void *key, void **val)
{
    FIXME("(%p, %p, %p) stub\n", table, key, val);
    if (!table) return E_INVALIDARG;
    if (val) *val = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI Hash_Insert(void *table, const void *key, void *val)
{
    FIXME("(%p, %p, %p) stub\n", table, key, val);
    if (!table) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI Hash_SetBucketThreshold(void *table, int threshold, void *cb)
{
    FIXME("(%p, %d, %p) stub\n", table, threshold, cb);
    if (!table || threshold < 0 || (threshold > 0 && !cb))
        return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI OmDmRegistryAllocAndGetString(HKEY root, const WCHAR *subkey, DWORD flags,
        WCHAR **out)
{
    FIXME("(%p, %s, %#lx, %p) stub\n", root, debugstr_w(subkey), flags, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmRegistryGetAllSubKeys(HKEY root, const WCHAR *subkey, void *out)
{
    FIXME("(%p, %s, %p) stub\n", root, debugstr_w(subkey), out);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmRegistryGetAllValues(HKEY root, const WCHAR *subkey, void *out)
{
    FIXME("(%p, %s, %p) stub\n", root, debugstr_w(subkey), out);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmRegistryRetrieveCurrentUsersHKCU(HKEY *hkcu, void *a2)
{
    FIXME("(%p, %p) stub\n", hkcu, a2);
    if (hkcu) *hkcu = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI QueryPolicy(const WCHAR *name, DWORD *value)
{
    FIXME("(%s, %p) stub\n", debugstr_w(name), value);
    if (!name || !value) return E_INVALIDARG;
    *value = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SetConnectionPriority(const WCHAR *conn, DWORD priority)
{
    FIXME("(%s, %lu) stub\n", debugstr_w(conn), priority);
    return E_NOTIMPL;
}

HRESULT WINAPI SetPolicy(const WCHAR *name, DWORD value)
{
    FIXME("(%s, %lu) stub\n", debugstr_w(name), value);
    return E_NOTIMPL;
}

HRESULT WINAPI WriteRebootCSPTaskToRegistry(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3,
        DWORD a4, DWORD a5)
{
    FIXME("(%s, %s, %s, %#lx, %#lx) stub\n", debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), a4, a5);
    return E_NOTIMPL;
}
