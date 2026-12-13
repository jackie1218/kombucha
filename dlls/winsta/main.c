/*
 * Winstation library core implementation
 *
 * Copyright 2011 Austin English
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
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winternl.h"
#include "wine/debug.h"
#include "winsta.h"

WINE_DEFAULT_DEBUG_CHANNEL(winsta);

static CRITICAL_SECTION g_winsta_cs;
static CRITICAL_SECTION_DEBUG g_winsta_cs_debug =
{
    0, 0, &g_winsta_cs,
    { &g_winsta_cs_debug.ProcessLocksList, &g_winsta_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": g_winsta_cs") }
};
static CRITICAL_SECTION g_winsta_cs = { &g_winsta_cs_debug, -1, 0, 0, 0, 0 };

#define MAX_NOTIF_ENTRIES 64

struct notif_entry
{
    BOOL   used;
    HWND   hwnd;
    HANDLE event_handle;
    ULONG  flags;
};

static struct notif_entry g_console_notifs[MAX_NOTIF_ENTRIES];
static struct notif_entry g_session_notifs[MAX_NOTIF_ENTRIES];

static BOOL is_local_computer_name(LPCWSTR name)
{
    WCHAR comp[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp);

    if (!name || !*name)
        return TRUE;
    if (!wcsicmp(name, L"localhost") || !wcscmp(name, L".") || !wcscmp(name, L"127.0.0.1"))
        return TRUE;
    if (name[0] == '\\' && name[1] == '\\')
        name += 2;
    if (GetComputerNameW(comp, &len) && !wcsicmp(name, comp))
        return TRUE;
    return FALSE;
}

BOOL winsta_is_valid_server(HANDLE server)
{
    struct winsta_server *srv;

    if (server == SERVERNAME_CURRENT)
        return TRUE;
    srv = (struct winsta_server *)server;
    return srv && srv->magic == WINSTA_SERVER_MAGIC;
}

ULONG winsta_get_console_session_id(void)
{
    DWORD sid = 1;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &sid) && sid != 0)
        return sid;
    return 1;
}

ULONG winsta_resolve_session_id(ULONG logon_id)
{
    if (logon_id == LOGONID_CURRENT)
        return winsta_get_console_session_id();
    return logon_id;
}

BOOL winsta_is_known_session(ULONG logon_id)
{
    ULONG sid = winsta_resolve_session_id(logon_id);
    return (sid == 0 || sid == winsta_get_console_session_id());
}

static void get_current_user_and_domain_w(WCHAR *user, DWORD user_len, WCHAR *domain, DWORD domain_len)
{
    DWORD ulen = user_len;
    DWORD clen = domain_len;

    if (user && user_len)
    {
        if (!GetUserNameW(user, &ulen))
            lstrcpynW(user, L"Administrator", user_len);
    }
    if (domain && domain_len)
    {
        if (!GetComputerNameW(domain, &clen))
            lstrcpynW(domain, L"WORKGROUP", domain_len);
    }
}

/* Server handle APIs */
HANDLE WINAPI WinStationOpenServerW(LPWSTR server_name)
{
    struct winsta_server *srv;

    TRACE("(%s)\n", debugstr_w(server_name));

    if (!is_local_computer_name(server_name))
    {
        SetLastError(RPC_S_SERVER_UNAVAILABLE);
        return NULL;
    }

    srv = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*srv));
    if (!srv)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    srv->magic = WINSTA_SERVER_MAGIC;
    srv->is_local = TRUE;
    if (server_name && *server_name)
        lstrcpynW(srv->name, server_name, ARRAY_SIZE(srv->name));
    else
    {
        DWORD len = ARRAY_SIZE(srv->name);
        GetComputerNameW(srv->name, &len);
    }
    return (HANDLE)srv;
}

HANDLE WINAPI WinStationOpenServerA(LPSTR server_name)
{
    WCHAR name_w[MAX_COMPUTERNAME_LENGTH + 3];

    TRACE("(%s)\n", debugstr_a(server_name));

    if (!server_name || !*server_name)
        return WinStationOpenServerW(NULL);

    if (!MultiByteToWideChar(CP_ACP, 0, server_name, -1, name_w, ARRAY_SIZE(name_w)))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    return WinStationOpenServerW(name_w);
}

HANDLE WINAPI WinStationOpenServerExW(LPWSTR server_name)
{
    return WinStationOpenServerW(server_name);
}

HANDLE WINAPI WinStationOpenServerExA(LPSTR server_name)
{
    return WinStationOpenServerA(server_name);
}

BOOLEAN WINAPI WinStationCloseServer(HANDLE server)
{
    struct winsta_server *srv;

    TRACE("(%p)\n", server);

    if (server == SERVERNAME_CURRENT)
        return TRUE;

    srv = (struct winsta_server *)server;
    if (!srv || srv->magic != WINSTA_SERVER_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    srv->magic = 0;
    HeapFree(GetProcessHeap(), 0, srv);
    return TRUE;
}

BOOLEAN WINAPI WinStationServerPing(HANDLE server)
{
    TRACE("(%p)\n", server);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

/* Memory management helpers */
BOOLEAN WINAPI WinStationFreeMemory(PVOID buffer)
{
    TRACE("(%p)\n", buffer);
    if (!buffer)
        return TRUE;
    return HeapFree(GetProcessHeap(), 0, buffer) ? TRUE : FALSE;
}

BOOLEAN WINAPI WinStationFreeGAPMemory(ULONG level, PTS_ALL_PROCESSES_INFO info, ULONG count)
{
    ULONG i;

    TRACE("(%lu, %p, %lu)\n", level, info, count);

    if (!info)
        return TRUE;

    for (i = 0; i < count; i++)
    {
        if (info[i].pTsProcessInfo)
        {
            HeapFree(GetProcessHeap(), 0, info[i].pTsProcessInfo->ImageName.Buffer);
            HeapFree(GetProcessHeap(), 0, info[i].pTsProcessInfo);
        }
        HeapFree(GetProcessHeap(), 0, info[i].pSid);
    }
    HeapFree(GetProcessHeap(), 0, info);
    return TRUE;
}

void WINAPI WinStationFreeConsoleNotification(HANDLE server, PVOID notification)
{
    TRACE("(%p, %p)\n", server, notification);
    HeapFree(GetProcessHeap(), 0, notification);
}

void WINAPI WinStationFreeSessionNotification(HANDLE server, PVOID notification)
{
    TRACE("(%p, %p)\n", server, notification);
    HeapFree(GetProcessHeap(), 0, notification);
}

void WINAPI WinStationFreeEnvironmentVariables(PVOID env)
{
    TRACE("(%p)\n", env);
    HeapFree(GetProcessHeap(), 0, env);
}

void WINAPI WinStationFreePropertyValue(PVOID prop)
{
    TRACE("(%p)\n", prop);
    HeapFree(GetProcessHeap(), 0, prop);
}

void WINAPI WinStationFreeUserCertificates(PVOID certs)
{
    TRACE("(%p)\n", certs);
    HeapFree(GetProcessHeap(), 0, certs);
}

void WINAPI WinStationFreeUserCredentials(PVOID creds)
{
    TRACE("(%p)\n", creds);
    HeapFree(GetProcessHeap(), 0, creds);
}

void WINAPI WinStationFreeUserSessionInfo(PVOID info, ULONG count)
{
    TRACE("(%p, %lu)\n", info, count);
    HeapFree(GetProcessHeap(), 0, info);
}

void WINAPI WinStationFreeEXECENVDATAEX(PVOID data, ULONG count)
{
    TRACE("(%p, %lu)\n", data, count);
    HeapFree(GetProcessHeap(), 0, data);
}

/* Session enumeration and name/ID mapping */
BOOLEAN WINAPI WinStationEnumerateW(HANDLE server, PSESSIONIDW *sessionids, ULONG *count)
{
    PSESSIONIDW list;
    ULONG console_sid;

    TRACE("(%p, %p, %p)\n", server, sessionids, count);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!sessionids || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    console_sid = winsta_get_console_session_id();
    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 2 * sizeof(*list));
    if (!list)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    list[0].SessionId = 0;
    lstrcpyW(list[0].WinStationName, L"Services");
    list[0].State = State_Disconnected;

    list[1].SessionId = console_sid;
    lstrcpyW(list[1].WinStationName, L"Console");
    list[1].State = State_Active;

    *sessionids = list;
    *count = 2;
    return TRUE;
}

BOOLEAN WINAPI WinStationEnumerateA(HANDLE server, PSESSIONIDA *sessionids, ULONG *count)
{
    PSESSIONIDA list;
    ULONG console_sid;

    TRACE("(%p, %p, %p)\n", server, sessionids, count);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!sessionids || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    console_sid = winsta_get_console_session_id();
    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 2 * sizeof(*list));
    if (!list)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    list[0].SessionId = 0;
    lstrcpyA(list[0].WinStationName, "Services");
    list[0].State = State_Disconnected;

    list[1].SessionId = console_sid;
    lstrcpyA(list[1].WinStationName, "Console");
    list[1].State = State_Active;

    *sessionids = list;
    *count = 2;
    return TRUE;
}

BOOLEAN WINAPI WinStationEnumerateExW(HANDLE server, PSESSIONIDW *sessionids, ULONG *count)
{
    return WinStationEnumerateW(server, sessionids, count);
}

BOOLEAN WINAPI WinStationEnumerate_IndexedW(HANDLE server, PULONG entries, PSESSIONIDW sessionids,
                                            PULONG byte_count, PULONG index)
{
    PSESSIONIDW all = NULL;
    ULONG total = 0, start, avail, copy_cnt;

    TRACE("(%p, %p, %p, %p, %p)\n", server, entries, sessionids, byte_count, index);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!entries || !byte_count || !index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!WinStationEnumerateW(server, &all, &total))
        return FALSE;

    start = *index;
    if (start >= total)
    {
        WinStationFreeMemory(all);
        *entries = 0;
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    avail = total - start;
    copy_cnt = *byte_count / sizeof(SESSIONIDW);
    if (!sessionids || copy_cnt == 0)
    {
        *byte_count = avail * sizeof(SESSIONIDW);
        WinStationFreeMemory(all);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    if (copy_cnt > avail)
        copy_cnt = avail;

    memcpy(sessionids, &all[start], copy_cnt * sizeof(SESSIONIDW));
    *entries = copy_cnt;
    *index = start + copy_cnt;
    WinStationFreeMemory(all);
    return TRUE;
}

BOOLEAN WINAPI WinStationEnumerate_IndexedA(HANDLE server, PULONG entries, PSESSIONIDA sessionids,
                                            PULONG byte_count, PULONG index)
{
    PSESSIONIDA all = NULL;
    ULONG total = 0, start, avail, copy_cnt;

    TRACE("(%p, %p, %p, %p, %p)\n", server, entries, sessionids, byte_count, index);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!entries || !byte_count || !index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!WinStationEnumerateA(server, &all, &total))
        return FALSE;

    start = *index;
    if (start >= total)
    {
        WinStationFreeMemory(all);
        *entries = 0;
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    avail = total - start;
    copy_cnt = *byte_count / sizeof(SESSIONIDA);
    if (!sessionids || copy_cnt == 0)
    {
        *byte_count = avail * sizeof(SESSIONIDA);
        WinStationFreeMemory(all);
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    if (copy_cnt > avail)
        copy_cnt = avail;

    memcpy(sessionids, &all[start], copy_cnt * sizeof(SESSIONIDA));
    *entries = copy_cnt;
    *index = start + copy_cnt;
    WinStationFreeMemory(all);
    return TRUE;
}

BOOLEAN WINAPI WinStationGetSessionIds(HANDLE server, PULONG *session_ids, PULONG count)
{
    PULONG ids;

    TRACE("(%p, %p, %p)\n", server, session_ids, count);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!session_ids || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    ids = HeapAlloc(GetProcessHeap(), 0, 2 * sizeof(ULONG));
    if (!ids)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    ids[0] = 0;
    ids[1] = winsta_get_console_session_id();
    *session_ids = ids;
    *count = 2;
    return TRUE;
}

BOOLEAN WINAPI WinStationGetAllSessionsW(HANDLE server, ULONG level, PVOID *sessions, PULONG count)
{
    TRACE("(%p, %lu, %p, %p)\n", server, level, sessions, count);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!sessions || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return WinStationEnumerateW(server, (PSESSIONIDW *)sessions, count);
}

BOOLEAN WINAPI WinStationGetAllSessionsEx(HANDLE server, ULONG level, PVOID *sessions, PULONG count)
{
    return WinStationGetAllSessionsW(server, level, sessions, count);
}

BOOLEAN WINAPI WinStationGetAllUserSessions(HANDLE server, ULONG level, PVOID *sessions, PULONG count)
{
    PSESSIONIDW list;

    TRACE("(%p, %lu, %p, %p)\n", server, level, sessions, count);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!sessions || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*list));
    if (!list)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    list[0].SessionId = winsta_get_console_session_id();
    lstrcpyW(list[0].WinStationName, L"Console");
    list[0].State = State_Active;
    *sessions = list;
    *count = 1;
    return TRUE;
}

BOOLEAN WINAPI WinStationActiveSessionExists(PBOOLEAN exists)
{
    TRACE("(%p)\n", exists);
    if (!exists)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *exists = TRUE;
    return TRUE;
}

BOOLEAN WINAPI WinStationGetLoggedOnCount(PULONG user_sessions, PULONG device_sessions)
{
    TRACE("(%p, %p)\n", user_sessions, device_sessions);
    if (user_sessions) *user_sessions = 1;
    if (device_sessions) *device_sessions = 0;
    return TRUE;
}

BOOLEAN WINAPI WinStationNameFromLogonIdW(HANDLE server, ULONG logon_id, LPWSTR name)
{
    ULONG sid;

    TRACE("(%p, %lu, %p)\n", server, logon_id, name);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    sid = winsta_resolve_session_id(logon_id);
    if (sid == 0)
    {
        lstrcpyW(name, L"Services");
        return TRUE;
    }
    if (sid == winsta_get_console_session_id())
    {
        lstrcpyW(name, L"Console");
        return TRUE;
    }

    SetLastError(ERROR_CTX_WINSTATION_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI WinStationNameFromLogonIdA(HANDLE server, ULONG logon_id, LPSTR name)
{
    WINSTATIONNAMEW name_w;

    TRACE("(%p, %lu, %p)\n", server, logon_id, name);

    if (!name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!WinStationNameFromLogonIdW(server, logon_id, name_w))
        return FALSE;

    WideCharToMultiByte(CP_ACP, 0, name_w, -1, name, WINSTATIONNAME_LENGTH + 1, NULL, NULL);
    return TRUE;
}

BOOLEAN WINAPI LogonIdFromWinStationNameW(HANDLE server, LPCWSTR name, PULONG logon_id)
{
    TRACE("(%p, %s, %p)\n", server, debugstr_w(name), logon_id);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!name || !logon_id)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!wcsicmp(name, L"Console"))
    {
        *logon_id = winsta_get_console_session_id();
        return TRUE;
    }
    if (!wcsicmp(name, L"Services"))
    {
        *logon_id = 0;
        return TRUE;
    }

    SetLastError(ERROR_CTX_WINSTATION_NOT_FOUND);
    return FALSE;
}

BOOLEAN WINAPI LogonIdFromWinStationNameA(HANDLE server, LPCSTR name, PULONG logon_id)
{
    WINSTATIONNAMEW name_w;

    TRACE("(%p, %s, %p)\n", server, debugstr_a(name), logon_id);

    if (!name || !logon_id)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!MultiByteToWideChar(CP_ACP, 0, name, -1, name_w, ARRAY_SIZE(name_w)))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return LogonIdFromWinStationNameW(server, name_w, logon_id);
}

/* Query / Set Information APIs */
BOOLEAN WINAPI WinStationQueryInformationW(HANDLE server, ULONG logon_id, WINSTATIONINFOCLASS cls,
                                           void *info, ULONG len, ULONG *ret_len)
{
    ULONG sid;

    TRACE("(%p, %lu, %u, %p, %lu, %p)\n", server, logon_id, cls, info, len, ret_len);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    sid = winsta_resolve_session_id(logon_id);
    if (!winsta_is_known_session(sid))
    {
        SetLastError(ERROR_CTX_WINSTATION_NOT_FOUND);
        return FALSE;
    }

    switch ((DWORD)cls)
    {
    case WINSTA_INFO_INFORMATION:
    {
        WINSTA_INFORMATION_W wi;
        FILETIME ft;

        if (ret_len) *ret_len = sizeof(wi);
        if (!info || len < sizeof(wi))
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }

        memset(&wi, 0, sizeof(wi));
        wi.LogonId = sid;
        if (sid == 0)
        {
            wi.ConnectState = State_Disconnected;
            lstrcpyW(wi.WinStationName, L"Services");
        }
        else
        {
            wi.ConnectState = State_Active;
            lstrcpyW(wi.WinStationName, L"Console");
            get_current_user_and_domain_w(wi.UserName, ARRAY_SIZE(wi.UserName),
                                          wi.Domain, ARRAY_SIZE(wi.Domain));
        }
        GetSystemTimeAsFileTime(&ft);
        wi.CurrentTime.LowPart = ft.dwLowDateTime;
        wi.CurrentTime.HighPart = ft.dwHighDateTime;
        wi.ConnectTime = wi.CurrentTime;
        wi.LogonTime = wi.CurrentTime;
        wi.LastInputTime = wi.CurrentTime;

        memcpy(info, &wi, sizeof(wi));
        return TRUE;
    }
    case WINSTA_INFO_USER_TOKEN:
    {
        WINSTATIONUSERTOKEN *ut = (WINSTATIONUSERTOKEN *)info;
        HANDLE tok = NULL, dup_tok = NULL;

        if (ret_len) *ret_len = sizeof(*ut);
        if (!ut || len < sizeof(*ut))
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY, &tok))
            return FALSE;
        if (!DuplicateTokenEx(tok, MAXIMUM_ALLOWED, NULL, SecurityImpersonation,
                              TokenPrimary, &dup_tok))
        {
            CloseHandle(tok);
            return FALSE;
        }
        CloseHandle(tok);
        ut->UserToken = dup_tok;
        return TRUE;
    }
    case WINSTA_INFO_LOCKED_STATE:
    case WINSTA_INFO_IS_ADMIN_LOGGED_ON:
    case WINSTA_INFO_TYPE:
    case WINSTA_INFO_IDLE_TIME:
    {
        DWORD val = 0;
        if (ret_len) *ret_len = sizeof(DWORD);
        if (!info || len < sizeof(DWORD))
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        memcpy(info, &val, sizeof(DWORD));
        return TRUE;
    }
    case WINSTA_INFO_CLIENT:
    case WINSTA_INFO_REMOTE_ADDRESS:
    case WINSTA_INFO_SHADOW_INFO:
    case WINSTA_INFO_CONFIGURATION:
    case WINSTA_INFO_CREATE_DATA:
    case WINSTA_INFO_INFORMATION_EX:
    {
        if (ret_len) *ret_len = len;
        if (info && len)
            memset(info, 0, len);
        return TRUE;
    }
    default:
        FIXME("unhandled class %u\n", cls);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
}

BOOLEAN WINAPI WinStationQueryInformationA(HANDLE server, ULONG logon_id, WINSTATIONINFOCLASS cls,
                                           void *info, ULONG len, ULONG *ret_len)
{
    TRACE("(%p, %lu, %u, %p, %lu, %p)\n", server, logon_id, cls, info, len, ret_len);

    if ((DWORD)cls == WINSTA_INFO_INFORMATION)
    {
        WINSTA_INFORMATION_W wiW;
        WINSTA_INFORMATION_A wiA;
        ULONG out_len = 0;

        if (ret_len) *ret_len = sizeof(wiA);
        if (!info || len < sizeof(wiA))
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }

        if (!WinStationQueryInformationW(server, logon_id, cls, &wiW, sizeof(wiW), &out_len))
            return FALSE;

        memset(&wiA, 0, sizeof(wiA));
        wiA.ConnectState = wiW.ConnectState;
        wiA.LogonId = wiW.LogonId;
        wiA.ConnectTime = wiW.ConnectTime;
        wiA.DisconnectTime = wiW.DisconnectTime;
        wiA.LastInputTime = wiW.LastInputTime;
        wiA.LogonTime = wiW.LogonTime;
        wiA.CurrentTime = wiW.CurrentTime;
        WideCharToMultiByte(CP_ACP, 0, wiW.WinStationName, -1, wiA.WinStationName,
                            sizeof(wiA.WinStationName), NULL, NULL);
        WideCharToMultiByte(CP_ACP, 0, wiW.Domain, -1, wiA.Domain,
                            sizeof(wiA.Domain), NULL, NULL);
        WideCharToMultiByte(CP_ACP, 0, wiW.UserName, -1, wiA.UserName,
                            sizeof(wiA.UserName), NULL, NULL);
        memcpy(info, &wiA, sizeof(wiA));
        return TRUE;
    }

    return WinStationQueryInformationW(server, logon_id, cls, info, len, ret_len);
}

BOOLEAN WINAPI WinStationQueryCurrentSessionInformation(WINSTATIONINFOCLASS cls, PVOID info,
                                                         ULONG len, PULONG ret_len)
{
    return WinStationQueryInformationW(SERVERNAME_CURRENT, LOGONID_CURRENT, cls, info, len, ret_len);
}

BOOLEAN WINAPI WinStationSetInformationW(HANDLE server, ULONG logon_id, WINSTATIONINFOCLASS cls,
                                         PVOID info, ULONG len)
{
    TRACE("(%p, %lu, %u, %p, %lu)\n", server, logon_id, cls, info, len);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!winsta_is_known_session(logon_id))
    {
        SetLastError(ERROR_CTX_WINSTATION_NOT_FOUND);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN WINAPI WinStationSetInformationA(HANDLE server, ULONG logon_id, WINSTATIONINFOCLASS cls,
                                         PVOID info, ULONG len)
{
    return WinStationSetInformationW(server, logon_id, cls, info, len);
}

/* Process enumeration & SID APIs */
BOOLEAN WINAPI WinStationGetProcessSid(HANDLE server, ULONG process_id, FILETIME process_start_time,
                                       PVOID process_user_sid, PULONG sid_size)
{
    HANDLE hproc, htok = NULL;
    BYTE tok_buf[256];
    TOKEN_USER *tu = (TOKEN_USER *)tok_buf;
    DWORD needed = 0, slen;
    BOOL ret = FALSE;

    TRACE("(%p, %lu, %I64x, %p, %p)\n", server, process_id,
          ((UINT64)process_start_time.dwHighDateTime << 32) | process_start_time.dwLowDateTime,
          process_user_sid, sid_size);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!sid_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (process_id == GetCurrentProcessId())
        hproc = GetCurrentProcess();
    else
    {
        hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
        if (!hproc)
            return FALSE;
    }

    if (OpenProcessToken(hproc, TOKEN_QUERY, &htok))
    {
        if (GetTokenInformation(htok, TokenUser, tu, sizeof(tok_buf), &needed))
        {
            slen = GetLengthSid(tu->User.Sid);
            if (!process_user_sid || *sid_size < slen)
            {
                *sid_size = slen;
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
            }
            else
            {
                if (CopySid(*sid_size, process_user_sid, tu->User.Sid))
                {
                    *sid_size = slen;
                    ret = TRUE;
                }
            }
        }
        CloseHandle(htok);
    }

    if (hproc != GetCurrentProcess())
        CloseHandle(hproc);
    return ret;
}

BOOLEAN WINAPI WinStationEnumerateProcesses(HANDLE server, PVOID *processes)
{
    ULONG buf_size = 65536, ret_len = 0;
    PVOID buf;
    NTSTATUS status;

    TRACE("(%p, %p)\n", server, processes);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!processes)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (;;)
    {
        buf = HeapAlloc(GetProcessHeap(), 0, buf_size);
        if (!buf)
        {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        status = NtQuerySystemInformation(SystemProcessInformation, buf, buf_size, &ret_len);
        if (status == STATUS_INFO_LENGTH_MISMATCH)
        {
            HeapFree(GetProcessHeap(), 0, buf);
            buf_size = ret_len ? ret_len + 8192 : buf_size * 2;
            continue;
        }
        if (!NT_SUCCESS(status))
        {
            HeapFree(GetProcessHeap(), 0, buf);
            SetLastError(RtlNtStatusToDosError(status));
            return FALSE;
        }
        *processes = buf;
        return TRUE;
    }
}

BOOLEAN WINAPI WinStationGetAllProcesses(HANDLE server, ULONG level,
                                         ULONG *process_count, PTS_ALL_PROCESSES_INFO *info)
{
    PVOID raw = NULL;
    SYSTEM_PROCESS_INFORMATION *spi;
    PTS_ALL_PROCESSES_INFO arr;
    ULONG count = 0, i = 0;

    TRACE("(%p, %lu, %p, %p)\n", server, level, process_count, info);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!process_count || !info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *process_count = 0;
    *info = NULL;

    if (!WinStationEnumerateProcesses(server, &raw))
        return FALSE;

    spi = (SYSTEM_PROCESS_INFORMATION *)raw;
    for (;;)
    {
        count++;
        if (!spi->NextEntryOffset)
            break;
        spi = (SYSTEM_PROCESS_INFORMATION *)((BYTE *)spi + spi->NextEntryOffset);
    }

    arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(*arr));
    if (!arr)
    {
        WinStationFreeMemory(raw);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    spi = (SYSTEM_PROCESS_INFORMATION *)raw;
    for (i = 0; i < count; i++)
    {
        PTS_SYS_PROCESS_INFORMATION pinfo = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*pinfo));
        if (pinfo)
        {
            pinfo->NumberOfThreads = spi->dwThreadCount;
            pinfo->CreateTime = spi->CreationTime;
            pinfo->UserTime = spi->UserTime;
            pinfo->KernelTime = spi->KernelTime;
            pinfo->BasePriority = spi->dwBasePriority;
            pinfo->UniqueProcessId = (ULONG)(ULONG_PTR)spi->UniqueProcessId;
            pinfo->InheritedFromUniqueProcessId = (ULONG)(ULONG_PTR)spi->ParentProcessId;
            pinfo->HandleCount = spi->HandleCount;
            pinfo->SessionId = spi->SessionId;
            if (spi->ProcessName.Buffer && spi->ProcessName.Length)
            {
                WCHAR *nbuf = HeapAlloc(GetProcessHeap(), 0, spi->ProcessName.Length + sizeof(WCHAR));
                if (nbuf)
                {
                    memcpy(nbuf, spi->ProcessName.Buffer, spi->ProcessName.Length);
                    nbuf[spi->ProcessName.Length / sizeof(WCHAR)] = 0;
                    pinfo->ImageName.Buffer = nbuf;
                    pinfo->ImageName.Length = spi->ProcessName.Length;
                    pinfo->ImageName.MaximumLength = spi->ProcessName.Length + sizeof(WCHAR);
                }
            }
            arr[i].pTsProcessInfo = pinfo;
        }

        if (!spi->NextEntryOffset)
            break;
        spi = (SYSTEM_PROCESS_INFORMATION *)((BYTE *)spi + spi->NextEntryOffset);
    }

    WinStationFreeMemory(raw);
    *process_count = count;
    *info = arr;
    return TRUE;
}

BOOLEAN WINAPI WinStationTerminateProcess(HANDLE server, ULONG process_id, ULONG exit_code)
{
    HANDLE hproc;
    BOOL ret;

    TRACE("(%p, %lu, %lu)\n", server, process_id, exit_code);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    hproc = OpenProcess(PROCESS_TERMINATE, FALSE, process_id);
    if (!hproc)
        return FALSE;

    ret = TerminateProcess(hproc, exit_code);
    CloseHandle(hproc);
    return ret ? TRUE : FALSE;
}

/* Remoteability checks */
BOOLEAN WINAPI WinStationIsSessionRemoteable(HANDLE server, ULONG logon_id, PBOOLEAN is_remoteable)
{
    TRACE("(%p, %lu, %p)\n", server, logon_id, is_remoteable);

    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!is_remoteable)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *is_remoteable = FALSE;
    return TRUE;
}

BOOLEAN WINAPI WinStationIsCurrentSessionRemoteable(PBOOLEAN is_remoteable)
{
    return WinStationIsSessionRemoteable(SERVERNAME_CURRENT, LOGONID_CURRENT, is_remoteable);
}

/* Notification registration APIs */
static BOOLEAN register_notif_hwnd(struct notif_entry *table, HWND hwnd, ULONG flags)
{
    int i, free_slot = -1;

    if (!hwnd)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&g_winsta_cs);
    for (i = 0; i < MAX_NOTIF_ENTRIES; i++)
    {
        if (table[i].used && table[i].hwnd == hwnd)
        {
            table[i].flags = flags;
            LeaveCriticalSection(&g_winsta_cs);
            return TRUE;
        }
        if (!table[i].used && free_slot < 0)
            free_slot = i;
    }
    if (free_slot >= 0)
    {
        table[free_slot].used = TRUE;
        table[free_slot].hwnd = hwnd;
        table[free_slot].event_handle = NULL;
        table[free_slot].flags = flags;
    }
    LeaveCriticalSection(&g_winsta_cs);
    return TRUE;
}

static BOOLEAN unregister_notif_hwnd(struct notif_entry *table, HWND hwnd)
{
    int i;

    if (!hwnd)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&g_winsta_cs);
    for (i = 0; i < MAX_NOTIF_ENTRIES; i++)
    {
        if (table[i].used && table[i].hwnd == hwnd)
        {
            table[i].used = FALSE;
            table[i].hwnd = NULL;
            break;
        }
    }
    LeaveCriticalSection(&g_winsta_cs);
    return TRUE;
}

BOOLEAN WINAPI WinStationRegisterConsoleNotification(HANDLE server, HWND hwnd, ULONG flags)
{
    TRACE("(%p, %p, %#lx)\n", server, hwnd, flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return register_notif_hwnd(g_console_notifs, hwnd, flags);
}

BOOLEAN WINAPI WinStationRegisterConsoleNotificationEx(HANDLE server, HWND hwnd, ULONG flags, PVOID reserved)
{
    return WinStationRegisterConsoleNotification(server, hwnd, flags);
}

BOOLEAN WINAPI WinStationRegisterConsoleNotificationEx2(HANDLE server, HWND hwnd, ULONG flags, PVOID reserved)
{
    return WinStationRegisterConsoleNotification(server, hwnd, flags);
}

BOOLEAN WINAPI WinStationUnRegisterConsoleNotification(HANDLE server, HWND hwnd)
{
    TRACE("(%p, %p)\n", server, hwnd);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return unregister_notif_hwnd(g_console_notifs, hwnd);
}

BOOLEAN WINAPI WinStationRegisterSessionNotification(HANDLE server, HWND hwnd, ULONG flags)
{
    TRACE("(%p, %p, %#lx)\n", server, hwnd, flags);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return register_notif_hwnd(g_session_notifs, hwnd, flags);
}

BOOLEAN WINAPI WinStationRegisterSessionNotificationEx(HANDLE server, HWND hwnd, ULONG flags, PVOID reserved)
{
    return WinStationRegisterSessionNotification(server, hwnd, flags);
}

BOOLEAN WINAPI WinStationUnRegisterSessionNotification(HANDLE server, HWND hwnd)
{
    TRACE("(%p, %p)\n", server, hwnd);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return unregister_notif_hwnd(g_session_notifs, hwnd);
}

BOOL WINAPI WTSRegisterSessionNotificationEx(HANDLE server, HWND hwnd, DWORD flags)
{
    return WinStationRegisterSessionNotification(server, hwnd, flags);
}

BOOL WINAPI WTSUnRegisterSessionNotificationEx(HANDLE server, HWND hwnd)
{
    return WinStationUnRegisterSessionNotification(server, hwnd);
}

BOOLEAN WINAPI WinStationRegisterNotificationEvent(HANDLE server, HANDLE *event_out, ULONG flags, ULONG mask)
{
    HANDLE ev;

    TRACE("(%p, %p, %#lx, %#lx)\n", server, event_out, flags, mask);
    if (!winsta_is_valid_server(server))
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!event_out)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!ev)
        return FALSE;
    *event_out = ev;
    return TRUE;
}

BOOLEAN WINAPI WinStationRegisterCurrentSessionNotificationEvent(HANDLE *event_out, ULONG flags, ULONG mask)
{
    return WinStationRegisterNotificationEvent(SERVERNAME_CURRENT, event_out, flags, mask);
}

BOOLEAN WINAPI WinStationUnRegisterNotificationEvent(HANDLE event_handle)
{
    TRACE("(%p)\n", event_handle);
    if (!event_handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    CloseHandle(event_handle);
    return TRUE;
}
