/*
 * OMA Device Management Client API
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

WINE_DEFAULT_DEBUG_CHANNEL(omadmapi);

HRESULT WINAPI CalcHash(const BYTE *data, DWORD len, BYTE *out)
{
    FIXME("(%p, %lu, %p) stub\n", data, len, out);
    if (!data || !out) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MdmSendAlert(const WCHAR *acct_id, void *alerts, DWORD count)
{
    FIXME("(%s, %p, %lu) stub\n", debugstr_w(acct_id), alerts, count);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmWaitForAllSessionsCompletion(const WCHAR *acct_id, DWORD timeout, void *a3)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_w(acct_id), timeout, a3);
    return S_OK;
}

HRESULT WINAPI OmaDmDeleteAcctInfoWaitForCompletion(const WCHAR *acct_id, DWORD flags, DWORD timeout)
{
    FIXME("(%s, %#lx, %lu) stub\n", debugstr_w(acct_id), flags, timeout);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmInitiateSession(const WCHAR *acct_id, DWORD initiator, void *alerts,
        DWORD alert_count, void **session, DWORD flags)
{
    FIXME("(%s, %lu, %p, %lu, %p, %#lx) stub\n",
            debugstr_w(acct_id), initiator, alerts, alert_count, session, flags);
    if (session) *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmCalcTriggerDigest(const BYTE *a1, DWORD a2, const BYTE *a3, DWORD a4,
        const BYTE *a5, DWORD a6, BYTE *digest, DWORD *digest_len)
{
    FIXME("(%p, %lu, %p, %lu, %p, %lu, %p, %p) stub\n", a1, a2, a3, a4, a5, a6, digest, digest_len);
    if (digest_len) *digest_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetAcctInfo(const WCHAR *acct_id, DWORD mask, void *info)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(acct_id), mask, info);
    if (!acct_id || !info) return E_INVALIDARG;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI OmaDmFreeAcctInfo(void *info)
{
    FIXME("(%p) stub\n", info);
    return S_OK;
}

HRESULT WINAPI OmaDmSetAcctInfo(const WCHAR *acct_id, void *info, DWORD flags)
{
    FIXME("(%s, %p, %#lx) stub\n", debugstr_w(acct_id), info, flags);
    if (!acct_id || !info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmDeleteAcctInfo(const WCHAR *acct_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(acct_id), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmEnumerateAccounts(DWORD flags, WCHAR ***accounts, DWORD *count)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, accounts, count);
    if (accounts) *accounts = NULL;
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI OmaDmClearAcctInfoValues(const WCHAR *acct_id, DWORD mask, void *a3)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(acct_id), mask, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI WriteBSTRToStream(void *stream, void *bstr)
{
    FIXME("(%p, %p) stub\n", stream, bstr);
    return E_NOTIMPL;
}

HRESULT WINAPI ReadBSTRFromStream(void *stream, void **bstr)
{
    FIXME("(%p, %p) stub\n", stream, bstr);
    if (bstr) *bstr = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI WriteVariantToStream(void *stream, void *var)
{
    FIXME("(%p, %p) stub\n", stream, var);
    return E_NOTIMPL;
}

HRESULT WINAPI ReadVariantFromStream(void *stream, void *var)
{
    FIXME("(%p, %p) stub\n", stream, var);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmInitiateSessionEx(const WCHAR *acct_id, const WCHAR *user_sid, DWORD initiator,
        void *alerts, DWORD alert_count, void **session, DWORD flags)
{
    FIXME("(%s, %s, %lu, %p, %lu, %p, %#lx) stub\n",
            debugstr_w(acct_id), debugstr_w(user_sid), initiator, alerts, alert_count, session, flags);
    if (session) *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetFirstMatchingAccountID(const WCHAR *pattern, WCHAR **acct_id)
{
    FIXME("(%s, %p) stub\n", debugstr_w(pattern), acct_id);
    if (acct_id) *acct_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI OmaDmEnumerateSessions(void **sessions, DWORD *count)
{
    FIXME("(%p, %p) stub\n", sessions, count);
    if (sessions) *sessions = NULL;
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI OmaDmCreateInternalAcctID(const WCHAR *acct_id, WCHAR **internal_id)
{
    FIXME("(%s, %p) stub\n", debugstr_w(acct_id), internal_id);
    if (internal_id) *internal_id = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetInitiationInfo(void *session, void *info)
{
    FIXME("(%p, %p) stub\n", session, info);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmFreeInitiationInfo(void *info)
{
    FIXME("(%p) stub\n", info);
    return S_OK;
}

HRESULT WINAPI OmaDmCloseSession(void *session)
{
    FIXME("(%p) stub\n", session);
    return S_OK;
}

HRESULT WINAPI OmaDmEnumerateInitiationInfo(const WCHAR *acct_id, DWORD flags,
        void **infos, DWORD *count)
{
    FIXME("(%s, %#lx, %p, %p) stub\n", debugstr_w(acct_id), flags, infos, count);
    if (infos) *infos = NULL;
    if (count) *count = 0;
    return S_OK;
}

HRESULT WINAPI OmaDmSaveAcctInfoToKey(void *hkey, void *info)
{
    FIXME("(%p, %p) stub\n", hkey, info);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetAcctInfoFromKey(void *hkey, void *info)
{
    FIXME("(%p, %p) stub\n", hkey, info);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetInternalAcctID(const WCHAR *acct_id, WCHAR *buf, DWORD *cch)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(acct_id), buf, cch);
    return E_NOTIMPL;
}

HRESULT WINAPI HashCert(const BYTE *cert, DWORD len, BYTE *hash, DWORD *hash_len)
{
    FIXME("(%p, %lu, %p, %p) stub\n", cert, len, hash, hash_len);
    if (hash_len) *hash_len = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetAllAcctInfo(const WCHAR *acct_id, void *a2, void *a3)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(acct_id), a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmFindAppAuthIndex(void *info, DWORD auth_level, DWORD *index)
{
    FIXME("(%p, %lu, %p) stub\n", info, auth_level, index);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmUnsetNodePresence(void *info, DWORD node, DWORD flags)
{
    FIXME("(%p, %lu, %#lx) stub\n", info, node, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetInitiationInfo(void *session, void *info, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", session, info, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmIsNodePresent(void *info, DWORD node, BOOL *present)
{
    FIXME("(%p, %lu, %p) stub\n", info, node, present);
    if (present) *present = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmIsNodeValuePresent(void *info, DWORD node, BOOL *present)
{
    FIXME("(%p, %lu, %p) stub\n", info, node, present);
    if (present) *present = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetValueInStruct(void *s, DWORD field, void *val, DWORD size, DWORD flags)
{
    FIXME("(%p, %lu, %p, %lu, %#lx) stub\n", s, field, val, size, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetValueFromStruct(void *s, DWORD field, void *val, DWORD size, DWORD *out_size)
{
    FIXME("(%p, %lu, %p, %lu, %p) stub\n", s, field, val, size, out_size);
    if (out_size) *out_size = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetNodePresence(void *info, DWORD node, BOOL present)
{
    FIXME("(%p, %lu, %d) stub\n", info, node, present);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetNodeValuePresence(void *info, DWORD node, BOOL present)
{
    FIXME("(%p, %lu, %d) stub\n", info, node, present);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetAcctMemberInfo(DWORD member, void *info)
{
    FIXME("(%lu, %p) stub\n", member, info);
    return E_NOTIMPL;
}

HRESULT WINAPI ProcessCommandLine(const WCHAR *cmd, void *a2, DWORD a3, void *a4, void *a5, void *a6)
{
    FIXME("(%s, %p, %lu, %p, %p, %p) stub\n", debugstr_w(cmd), a2, a3, a4, a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmValidateSslCertCriteria(const WCHAR *acct_id, void *cert)
{
    FIXME("(%s, %p) stub\n", debugstr_w(acct_id), cert);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmIsInformativeServerSessionActive(BOOL *active)
{
    FIXME("(%p) stub\n", active);
    if (!active) return E_INVALIDARG;
    *active = FALSE;
    return S_OK;
}

HRESULT WINAPI OmaDmAbortSession(void *session)
{
    FIXME("(%p) stub\n", session);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSendAlertNotification(const WCHAR *acct_id, void *alert)
{
    FIXME("(%s, %p) stub\n", debugstr_w(acct_id), alert);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSendAlertNotificationEx(const WCHAR *acct_id, void *alert, DWORD flags)
{
    FIXME("(%s, %p, %#lx) stub\n", debugstr_w(acct_id), alert, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSendAlertNotification3(const WCHAR *acct_id, const WCHAR *user_sid,
        void *alert, DWORD flags, void *a5)
{
    FIXME("(%s, %s, %p, %#lx, %p) stub\n",
            debugstr_w(acct_id), debugstr_w(user_sid), alert, flags, a5);
    return E_NOTIMPL;
}

HRESULT WINAPI WriteStringToStream(void *stream, const WCHAR *str)
{
    FIXME("(%p, %s) stub\n", stream, debugstr_w(str));
    return E_NOTIMPL;
}

HRESULT WINAPI ReadStringFromStream(void *stream, WCHAR **str)
{
    FIXME("(%p, %p) stub\n", stream, str);
    if (str) *str = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetUserInfo(const WCHAR *acct_id, const WCHAR *user_sid, DWORD mask, void *info)
{
    FIXME("(%s, %s, %#lx, %p) stub\n", debugstr_w(acct_id), debugstr_w(user_sid), mask, info);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetUserInfo(const WCHAR *acct_id, const WCHAR *user_sid, void *info, DWORD flags)
{
    FIXME("(%s, %s, %p, %#lx) stub\n", debugstr_w(acct_id), debugstr_w(user_sid), info, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmDeleteUserInfo(const WCHAR *acct_id, const WCHAR *user_sid)
{
    FIXME("(%s, %s) stub\n", debugstr_w(acct_id), debugstr_w(user_sid));
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmFreeUserInfo(void *info)
{
    FIXME("(%p) stub\n", info);
    return S_OK;
}

HRESULT WINAPI OmaDmSetUserInfoNodeValuePresence(void *info, DWORD node, BOOL present)
{
    FIXME("(%p, %lu, %d) stub\n", info, node, present);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetUserInfoValueInStruct(void *info, DWORD field, void *val,
        DWORD size, DWORD flags)
{
    FIXME("(%p, %lu, %p, %lu, %#lx) stub\n", info, field, val, size, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI ProcessCommandLineOption(const WCHAR *opt, const WCHAR *val, void *a3, DWORD a4,
        void *a5, void *a6)
{
    FIXME("(%s, %s, %p, %lu, %p, %p) stub\n", debugstr_w(opt), debugstr_w(val), a3, a4, a5, a6);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetDefaultAcctUID(WCHAR *buf, DWORD *cch)
{
    FIXME("(%p, %p) stub\n", buf, cch);
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI OmaDmGetAcctIDFromAcctUID(const WCHAR *uid, WCHAR **acct_id)
{
    FIXME("(%s, %p) stub\n", debugstr_w(uid), acct_id);
    if (acct_id) *acct_id = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI OmaDmGetNextSessionIDToUse(const WCHAR *acct_id, DWORD flags, DWORD *session_id)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(acct_id), flags, session_id);
    if (session_id) *session_id = 1;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmInitiateSessionWithSessionID(const WCHAR *acct_id, const WCHAR *user_sid,
        DWORD session_id, DWORD initiator, void *alerts, DWORD alert_count,
        void **session, DWORD flags)
{
    FIXME("(%s, %s, %lu, %lu, %p, %lu, %p, %#lx) stub\n",
            debugstr_w(acct_id), debugstr_w(user_sid), session_id, initiator,
            alerts, alert_count, session, flags);
    if (session) *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmFreeAlertInfo(void *alert)
{
    FIXME("(%p) stub\n", alert);
    return S_OK;
}

HRESULT WINAPI OmaDmInitiateSessionAsUser(const WCHAR *acct_id, const WCHAR *user_sid,
        const WCHAR *a3, DWORD initiator, void *alerts, DWORD alert_count,
        void **session, DWORD flags)
{
    FIXME("(%s, %s, %s, %lu, %p, %lu, %p, %#lx) stub\n",
            debugstr_w(acct_id), debugstr_w(user_sid), debugstr_w(a3),
            initiator, alerts, alert_count, session, flags);
    if (session) *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmInitiateSessionAsDevice(const WCHAR *acct_id, const WCHAR *a2,
        DWORD initiator, void *alerts, DWORD alert_count, void **session, DWORD flags)
{
    FIXME("(%s, %s, %lu, %p, %lu, %p, %#lx) stub\n",
            debugstr_w(acct_id), debugstr_w(a2), initiator, alerts, alert_count, session, flags);
    if (session) *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmInitiateSessionFullSync(const WCHAR *acct_id, const WCHAR *user_sid,
        DWORD a3, DWORD initiator, void *alerts, DWORD alert_count, void **session, DWORD flags)
{
    FIXME("(%s, %s, %lu, %lu, %p, %lu, %p, %#lx) stub\n",
            debugstr_w(acct_id), debugstr_w(user_sid), a3, initiator,
            alerts, alert_count, session, flags);
    if (session) *session = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FindEndOfHeader(const WCHAR *headers, DWORD len, const WCHAR **end)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_w(headers), len, end);
    if (end) *end = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FindHeaderValue(const WCHAR *headers, const WCHAR *name, WCHAR **value)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(headers), debugstr_w(name), value);
    if (value) *value = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI SaveStructInRegistry(void *hkey, const WCHAR *subkey, void *a3, DWORD a4,
        void *a5, DWORD a6, void *a7, DWORD a8, DWORD a9)
{
    FIXME("(%p, %s, %p, %lu, %p, %lu, %p, %lu, %#lx) stub\n",
            hkey, debugstr_w(subkey), a3, a4, a5, a6, a7, a8, a9);
    return E_NOTIMPL;
}

HRESULT WINAPI GetStructFromRegistry(void *hkey, const WCHAR *subkey, void *a3, DWORD a4,
        void *a5, DWORD a6, void *a7, DWORD a8, void *a9, DWORD a10)
{
    FIXME("(%p, %s, %p, %lu, %p, %lu, %p, %lu, %p, %#lx) stub\n",
            hkey, debugstr_w(subkey), a3, a4, a5, a6, a7, a8, a9, a10);
    return E_NOTIMPL;
}

HRESULT WINAPI FreeCommandLineOptions(void *a1, DWORD a2, void *a3, DWORD a4)
{
    FIXME("(%p, %lu, %p, %lu) stub\n", a1, a2, a3, a4);
    return S_OK;
}

HRESULT WINAPI AcquireOmaDmClientMutex(HANDLE *mutex)
{
    FIXME("(%p) stub\n", mutex);
    if (mutex) *mutex = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ReleaseOmaDmClientMutex(HANDLE mutex)
{
    FIXME("(%p) stub\n", mutex);
    return S_OK;
}

HRESULT WINAPI AcquireConfigRefreshMutex(const WCHAR *name, HANDLE *mutex)
{
    FIXME("(%s, %p) stub\n", debugstr_w(name), mutex);
    if (mutex) *mutex = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ReleaseConfigRefreshMutex(HANDLE mutex)
{
    FIXME("(%p) stub\n", mutex);
    return S_OK;
}

BOOL WINAPI IsConfigRefreshSemaphoreSignaled(HANDLE sem)
{
    FIXME("(%p) stub\n", sem);
    return FALSE;
}

HRESULT WINAPI DmGetHighestTemplateGroup(const WCHAR *a1, DWORD *group)
{
    FIXME("(%s, %p) stub\n", debugstr_w(a1), group);
    if (group) *group = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmSecRoleToGroupSID(DWORD role, WCHAR **sid)
{
    FIXME("(%#lx, %p) stub\n", role, sid);
    if (sid) *sid = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DmSecGroupSIDToRole(const WCHAR *sid, DWORD *role)
{
    FIXME("(%s, %p) stub\n", debugstr_w(sid), role);
    if (role) *role = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmCreateSecurityAccount(const WCHAR *acct, void *a2)
{
    FIXME("(%s, %p) stub\n", debugstr_w(acct), a2);
    return E_NOTIMPL;
}

HRESULT WINAPI DmSecurityRoleFromAccountName(const WCHAR *name, DWORD *role)
{
    FIXME("(%s, %p) stub\n", debugstr_w(name), role);
    if (role) *role = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI DmSecurityAccountInGroup(const WCHAR *acct, const WCHAR *group, BOOL *in_group)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_w(acct), debugstr_w(group), in_group);
    if (in_group) *in_group = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmInitiateSession_Impl(const WCHAR *a1, const WCHAR *a2, const WCHAR *a3,
        DWORD a4, DWORD a5, DWORD a6, void *a7, DWORD a8, void *a9, DWORD a10, void *a11)
{
    FIXME("(%s, %s, %s, %lu, %lu, %lu, %p, %lu, %p, %#lx, %p) stub\n",
            debugstr_w(a1), debugstr_w(a2), debugstr_w(a3), a4, a5, a6, a7, a8, a9, a10, a11);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmCloseSession_Impl(void *session)
{
    FIXME("(%p) stub\n", session);
    return S_OK;
}

HRESULT WINAPI OmaDmSetAcctInfo_Impl(const WCHAR *acct_id, void *info, DWORD flags)
{
    FIXME("(%s, %p, %#lx) stub\n", debugstr_w(acct_id), info, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmDeleteAcctInfo_Impl(const WCHAR *acct_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(acct_id), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmAbortSession_Impl(void *session)
{
    FIXME("(%p) stub\n", session);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetAcctInfoAllowed_Impl(const WCHAR *acct_id, void *info, BOOL *allowed)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(acct_id), info, allowed);
    if (allowed) *allowed = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmGetInternalAcctSID(const WCHAR *acct_id, WCHAR *buf, DWORD *cch)
{
    FIXME("(%s, %p, %p) stub\n", debugstr_w(acct_id), buf, cch);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmCreateSecurityAccount(const WCHAR *acct_id, void *a2)
{
    FIXME("(%s, %p) stub\n", debugstr_w(acct_id), a2);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmDeleteSecurityAccount(const WCHAR *acct_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(acct_id), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmCreateSessionPolicy(const WCHAR *acct_id, void *policy)
{
    FIXME("(%s, %p) stub\n", debugstr_w(acct_id), policy);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmDeleteSessionPolicy(const WCHAR *acct_id)
{
    FIXME("(%s) stub\n", debugstr_w(acct_id));
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmClearAcctInfo(const WCHAR *acct_id, DWORD mask, DWORD flags)
{
    FIXME("(%s, %#lx, %#lx) stub\n", debugstr_w(acct_id), mask, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI OmaDmSetAcctInfoEx(const WCHAR *acct_id, void *info, DWORD flags, DWORD extra)
{
    FIXME("(%s, %p, %#lx, %#lx) stub\n", debugstr_w(acct_id), info, flags, extra);
    return E_NOTIMPL;
}

HRESULT WINAPI SyncDmGroupMembershipToPolicy(const WCHAR *acct_id, DWORD flags)
{
    FIXME("(%s, %#lx) stub\n", debugstr_w(acct_id), flags);
    return E_NOTIMPL;
}
