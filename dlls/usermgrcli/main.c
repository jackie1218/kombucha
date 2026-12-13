/*
 * User Manager Client API (usermgrcli.dll)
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
#include "winnt.h"
#include "winerror.h"
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(usermgrcli);

typedef ULONGLONG USER_CONTEXT;

typedef struct _SESSION_USER_CONTEXT
{
    ULONGLONG contextToken;
    DWORD sessionId;
} SESSION_USER_CONTEXT;

static DWORD get_current_session_id(void)
{
    DWORD session_id = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session_id);
    return session_id;
}

static HRESULT duplicate_current_token(BOOL impersonation, HANDLE *out_token)
{
    HANDLE proc_token = NULL;
    HANDLE dup_token = NULL;
    HRESULT hr = S_OK;

    if (!out_token)
        return E_INVALIDARG;

    *out_token = NULL;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY, &proc_token))
        return HRESULT_FROM_WIN32(GetLastError());

    if (!DuplicateTokenEx(proc_token, TOKEN_ALL_ACCESS, NULL,
                          SecurityImpersonation,
                          impersonation ? TokenImpersonation : TokenPrimary,
                          &dup_token))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
    }
    else
    {
        *out_token = dup_token;
    }

    CloseHandle(proc_token);
    return hr;
}

static ULONGLONG get_current_user_context_id(HANDLE token)
{
    HANDLE h = token;
    HANDLE owned = NULL;
    TOKEN_STATISTICS stats;
    DWORD ret_len = 0;
    ULONGLONG ctx = 1;

    if (!h)
    {
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &owned))
            h = owned;
    }

    if (h && GetTokenInformation(h, TokenStatistics, &stats, sizeof(stats), &ret_len))
    {
        ctx = ((ULONGLONG)(ULONG)stats.AuthenticationId.HighPart << 32) |
              (ULONGLONG)stats.AuthenticationId.LowPart;
        if (!ctx)
            ctx = 1;
    }

    if (owned)
        CloseHandle(owned);

    return ctx;
}

BOOL WINAPI QueryActiveSession(DWORD *session_id)
{
    TRACE("(%p)\n", session_id);

    if (!session_id)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *session_id = get_current_session_id();
    return TRUE;
}

BOOL WINAPI IsInteractiveUserSession(DWORD session_id)
{
    DWORD active_session = 0;

    TRACE("(%lu)\n", session_id);

    if (!QueryActiveSession(&active_session))
        return FALSE;

    return session_id == active_session;
}

BOOL WINAPI QueryUserToken(DWORD session_id, HANDLE *token)
{
    HRESULT hr;

    TRACE("(%lu, %p)\n", session_id, token);

    if (!token)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    hr = duplicate_current_token(FALSE, token);
    if (FAILED(hr))
    {
        SetLastError(HRESULT_CODE(hr));
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI RegisterUsertokenForNoWinlogon(void)
{
    FIXME("() stub\n");
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

HRESULT WINAPI UMgrChangeSessionActiveShellUser(DWORD session_id, USER_CONTEXT user_context)
{
    FIXME("(%lu, %#I64x) stub\n", session_id, user_context);
    return S_OK;
}

HRESULT WINAPI UMgrChangeSessionUserToken(HANDLE token)
{
    FIXME("(%p) stub\n", token);
    if (!token)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI UMgrClearDefaultSignInAccount(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI UMgrConnectLocalUser(PVOID arg1, GUID user_id, PVOID arg3, DWORD flags)
{
    FIXME("(%p, %s, %p, %#lx) stub\n", arg1, debugstr_guid(&user_id), arg3, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI UMgrDisconnectLocalUser(GUID user_id, PVOID arg2, DWORD flags, PVOID arg4, PVOID arg5)
{
    FIXME("(%s, %p, %#lx, %p, %p) stub\n", debugstr_guid(&user_id), arg2, flags, arg4, arg5);
    return E_NOTIMPL;
}

HRESULT WINAPI UMgrEnumerateSessionUsers(DWORD *count, SESSION_USER_CONTEXT **users)
{
    SESSION_USER_CONTEXT *arr;

    TRACE("(%p, %p)\n", count, users);

    if (!count || !users)
        return E_INVALIDARG;

    arr = LocalAlloc(LPTR, sizeof(*arr));
    if (!arr)
        return E_OUTOFMEMORY;

    arr[0].contextToken = get_current_user_context_id(NULL);
    arr[0].sessionId = get_current_session_id();
    *count = 1;
    *users = arr;
    return S_OK;
}

void WINAPI UMgrFreeSessionUsers(SESSION_USER_CONTEXT *users)
{
    TRACE("(%p)\n", users);
    if (users)
        LocalFree(users);
}

HRESULT WINAPI UMgrFreeUserCredentials(PVOID credentials)
{
    TRACE("(%p)\n", credentials);
    if (credentials)
        LocalFree(credentials);
    return S_OK;
}

HRESULT WINAPI UMgrGetCachedCredentials(PVOID arg1, PVOID *credentials)
{
    FIXME("(%p, %p) stub\n", arg1, credentials);
    if (!credentials)
        return E_INVALIDARG;
    *credentials = NULL;
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI UMgrGetConstrainedUserToken(HANDLE token, USER_CONTEXT user_context,
                                           PVOID capability_sid, HANDLE *out_token)
{
    FIXME("(%p, %#I64x, %p, %p) stub\n", token, user_context, capability_sid, out_token);
    return duplicate_current_token(FALSE, out_token);
}

HRESULT WINAPI UMgrGetDefaultSignInAccount(void)
{
    FIXME("() stub\n");
    return E_NOTIMPL;
}

HRESULT WINAPI UMgrGetImpersonationTokenForContext(HANDLE token, USER_CONTEXT user_context, HANDLE *out_token)
{
    TRACE("(%p, %#I64x, %p)\n", token, user_context, out_token);
    return duplicate_current_token(TRUE, out_token);
}

HRESULT WINAPI UMgrGetSessionActiveShellUserToken(DWORD session_id, HANDLE *out_token)
{
    TRACE("(%lu, %p)\n", session_id, out_token);
    return duplicate_current_token(FALSE, out_token);
}

HRESULT WINAPI UMgrGetStandardAccessImpersonationTokenForContext(HANDLE token, USER_CONTEXT user_context,
                                                                 HANDLE *out_token)
{
    TRACE("(%p, %#I64x, %p)\n", token, user_context, out_token);
    return duplicate_current_token(TRUE, out_token);
}

HRESULT WINAPI UMgrInformFlags(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return S_OK;
}

HRESULT WINAPI UMgrInformSecondaryUserLogoff(PVOID arg1, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", arg1, flags);
    return S_OK;
}

HRESULT WINAPI UMgrInformSecondaryUserLogon(PVOID arg1, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", arg1, flags);
    return S_OK;
}

HRESULT WINAPI UMgrInformUserLogoff(DWORD session_id)
{
    FIXME("(%lu) stub\n", session_id);
    return S_OK;
}

HRESULT WINAPI UMgrInformUserLogon(DWORD session_id)
{
    FIXME("(%lu) stub\n", session_id);
    return S_OK;
}

HRESULT WINAPI UMgrIsAllowedToActivateAsUser(HANDLE token, USER_CONTEXT user_context, BOOL *allowed)
{
    TRACE("(%p, %#I64x, %p)\n", token, user_context, allowed);

    if (!allowed)
        return E_INVALIDARG;

    *allowed = TRUE;
    return S_OK;
}

HRESULT WINAPI UMgrLaunchShell(DWORD session_id)
{
    FIXME("(%lu) stub\n", session_id);
    return E_NOTIMPL;
}

HRESULT WINAPI UMgrLaunchShellInfrastructureHost(DWORD session_id)
{
    FIXME("(%lu) stub\n", session_id);
    return E_NOTIMPL;
}

HRESULT WINAPI UMgrLogonUser(PVOID a1, DWORD a2, DWORD a3, PVOID a4, PVOID a5, PVOID a6,
                             PVOID a7, PVOID a8, PVOID a9, PVOID a10, PVOID a11, PVOID a12,
                             PVOID a13, PVOID a14, PVOID a15, PVOID a16, PVOID a17, PVOID a18)
{
    FIXME("(%p, %#lx, %#lx, %p, ...) stub\n", a1, a2, a3, a4);
    return E_NOTIMPL;
}

HRESULT WINAPI UMgrOpenProcessHandleForAccess(DWORD desired_access, DWORD process_id, HANDLE *process_handle)
{
    HANDLE h;

    TRACE("(%#lx, %lu, %p)\n", desired_access, process_id, process_handle);

    if (!process_handle)
        return E_INVALIDARG;

    *process_handle = NULL;
    h = OpenProcess(desired_access, FALSE, process_id);
    if (!h)
        return HRESULT_FROM_WIN32(GetLastError());

    *process_handle = h;
    return S_OK;
}

HRESULT WINAPI UMgrOpenProcessTokenForQuery(DWORD process_id, HANDLE *token)
{
    HANDLE proc;
    HRESULT hr = S_OK;

    TRACE("(%lu, %p)\n", process_id, token);

    if (!token)
        return E_INVALIDARG;

    *token = NULL;
    proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
    if (!proc)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!OpenProcessToken(proc, TOKEN_QUERY, token))
        hr = HRESULT_FROM_WIN32(GetLastError());

    CloseHandle(proc);
    return hr;
}

HRESULT WINAPI UMgrQueryDefaultAccountToken(HANDLE *token)
{
    TRACE("(%p)\n", token);
    return duplicate_current_token(FALSE, token);
}

HRESULT WINAPI UMgrQuerySessionUserToken(DWORD session_id, HANDLE *token)
{
    TRACE("(%lu, %p)\n", session_id, token);
    return duplicate_current_token(FALSE, token);
}

HRESULT WINAPI UMgrQuerySessionVirtualAccountToken(DWORD session_id, HANDLE *token)
{
    TRACE("(%lu, %p)\n", session_id, token);
    return duplicate_current_token(FALSE, token);
}

HRESULT WINAPI UMgrQueryUserContext(HANDLE token, USER_CONTEXT *user_context)
{
    TRACE("(%p, %p)\n", token, user_context);

    if (!user_context)
        return E_INVALIDARG;

    *user_context = get_current_user_context_id(token);
    return S_OK;
}

HRESULT WINAPI UMgrQueryUserContextFromName(LPCWSTR user_name, USER_CONTEXT *user_context)
{
    TRACE("(%s, %p)\n", debugstr_w(user_name), user_context);

    if (!user_name || !user_context)
        return E_INVALIDARG;

    *user_context = get_current_user_context_id(NULL);
    return S_OK;
}

HRESULT WINAPI UMgrQueryUserContextFromSid(PSID sid, USER_CONTEXT *user_context)
{
    TRACE("(%p, %p)\n", sid, user_context);

    if (!sid || !user_context)
        return E_INVALIDARG;

    *user_context = get_current_user_context_id(NULL);
    return S_OK;
}

HRESULT WINAPI UMgrQueryUserToken(USER_CONTEXT user_context, HANDLE *token)
{
    TRACE("(%#I64x, %p)\n", user_context, token);
    return duplicate_current_token(FALSE, token);
}

HRESULT WINAPI UMgrQueryUserTokenFromName(LPCWSTR user_name, HANDLE *token)
{
    TRACE("(%s, %p)\n", debugstr_w(user_name), token);

    if (!user_name)
        return E_INVALIDARG;

    return duplicate_current_token(FALSE, token);
}

HRESULT WINAPI UMgrQueryUserTokenFromSid(PSID sid, HANDLE *token)
{
    TRACE("(%p, %p)\n", sid, token);

    if (!sid)
        return E_INVALIDARG;

    return duplicate_current_token(FALSE, token);
}

HRESULT WINAPI UMgrSetCachedCredentials(DWORD flags, PVOID arg2, PVOID arg3)
{
    FIXME("(%#lx, %p, %p) stub\n", flags, arg2, arg3);
    return S_OK;
}

HRESULT WINAPI UMgrSetShellInformation(PVOID info)
{
    FIXME("(%p) stub\n", info);
    if (!info)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI UMgrpGetRegistryLocation(PVOID arg1, PVOID arg2)
{
    TRACE("(%p, %p)\n", arg1, arg2);
    return E_NOTIMPL;
}
