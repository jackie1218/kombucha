/*
 * Winstation library internal definitions
 *
 * Copyright (C) 2015 Austin English
 * Copyright (C) 2026 Wine contributors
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

#ifndef _WINSTA_H
#define _WINSTA_H

#define WINSTATIONNAME_LENGTH 32
#define DOMAIN_LENGTH         17
#define USERNAME_LENGTH       20
#define CLIENTNAME_LENGTH     20
#define CLIENTADDRESS_LENGTH  30

#define LOGONID_CURRENT       ((ULONG)-1)
#define SERVERNAME_CURRENT    ((HANDLE)NULL)

typedef WCHAR WINSTATIONNAME[WINSTATIONNAME_LENGTH + 1];
typedef CHAR  WINSTATIONNAMEA[WINSTATIONNAME_LENGTH + 1];
typedef WCHAR WINSTATIONNAMEW[WINSTATIONNAME_LENGTH + 1];

typedef enum _WINSTATIONSTATECLASS
{
    State_Active,
    State_Connected,
    State_ConnectQuery,
    State_Shadow,
    State_Disconnected,
    State_Idle,
    State_Listen,
    State_Reset,
    State_Down,
    State_Init
} WINSTATIONSTATECLASS;

/* Extended WINSTATIONINFOCLASS constants (WinStationInformation = 8 in winternl.h) */
#define WINSTA_INFO_CREATE_DATA           0
#define WINSTA_INFO_CONFIGURATION         1
#define WINSTA_INFO_CLIENT                6
#define WINSTA_INFO_INFORMATION           8
#define WINSTA_INFO_USER_TOKEN            14
#define WINSTA_INFO_SHADOW_INFO           26
#define WINSTA_INFO_LOCKED_STATE          28
#define WINSTA_INFO_REMOTE_ADDRESS        29
#define WINSTA_INFO_IDLE_TIME             30
#define WINSTA_INFO_IS_ADMIN_LOGGED_ON    36
#define WINSTA_INFO_TYPE                  39
#define WINSTA_INFO_INFORMATION_EX        40

typedef struct _SESSIONIDA
{
    union
    {
        ULONG SessionId;
        ULONG LogonId;
    } DUMMYUNIONNAME;
    WINSTATIONNAMEA WinStationName;
    WINSTATIONSTATECLASS State;
} SESSIONIDA, *PSESSIONIDA;

typedef struct _SESSIONIDW
{
    union
    {
        ULONG SessionId;
        ULONG LogonId;
    } DUMMYUNIONNAME;
    WINSTATIONNAME WinStationName;
    WINSTATIONSTATECLASS State;
} SESSIONIDW, *PSESSIONIDW;

typedef struct _WINSTA_INFORMATION_W
{
    WINSTATIONSTATECLASS ConnectState;
    WINSTATIONNAMEW      WinStationName;
    ULONG                LogonId;
    LARGE_INTEGER        ConnectTime;
    LARGE_INTEGER        DisconnectTime;
    LARGE_INTEGER        LastInputTime;
    LARGE_INTEGER        LogonTime;
    BYTE                 Status[1016];
    WCHAR                Domain[DOMAIN_LENGTH + 1];
    WCHAR                UserName[USERNAME_LENGTH + 1];
    LARGE_INTEGER        CurrentTime;
} WINSTA_INFORMATION_W, *PWINSTA_INFORMATION_W;

typedef struct _WINSTA_INFORMATION_A
{
    WINSTATIONSTATECLASS ConnectState;
    WINSTATIONNAMEA      WinStationName;
    ULONG                LogonId;
    LARGE_INTEGER        ConnectTime;
    LARGE_INTEGER        DisconnectTime;
    LARGE_INTEGER        LastInputTime;
    LARGE_INTEGER        LogonTime;
    BYTE                 Status[1016];
    CHAR                 Domain[DOMAIN_LENGTH + 1];
    CHAR                 UserName[USERNAME_LENGTH + 1];
    LARGE_INTEGER        CurrentTime;
} WINSTA_INFORMATION_A, *PWINSTA_INFORMATION_A;

typedef struct _WINSTATIONUSERTOKEN
{
    HANDLE ProcessId;
    HANDLE ThreadId;
    HANDLE UserToken;
} WINSTATIONUSERTOKEN, *PWINSTATIONUSERTOKEN;

typedef struct _TS_SYS_PROCESS_INFORMATION
{
    ULONG NextEntryOffset;
    ULONG NumberOfThreads;
    LARGE_INTEGER SpareLi1;
    LARGE_INTEGER SpareLi2;
    LARGE_INTEGER SpareLi3;
    LARGE_INTEGER CreateTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER KernelTime;
    UNICODE_STRING ImageName;
    LONG BasePriority;
    ULONG UniqueProcessId;
    ULONG InheritedFromUniqueProcessId;
    ULONG HandleCount;
    ULONG SessionId;
    ULONG SpareUl3;
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    ULONG PeakWorkingSetSize;
    ULONG WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivatePageCount;
} TS_SYS_PROCESS_INFORMATION, *PTS_SYS_PROCESS_INFORMATION;

typedef struct _TS_ALL_PROCESSES_INFO
{
    PTS_SYS_PROCESS_INFORMATION pTsProcessInfo;
    DWORD SizeOfSid;
    PBYTE pSid;
} TS_ALL_PROCESSES_INFO, *PTS_ALL_PROCESSES_INFO;

#define WINSTA_SERVER_MAGIC 0x57535256 /* 'WSRV' */

struct winsta_server
{
    DWORD magic;
    BOOL  is_local;
    WCHAR name[MAX_COMPUTERNAME_LENGTH + 1];
};

/* Internal helpers shared across winsta C files */
BOOL winsta_is_valid_server(HANDLE server);
ULONG winsta_get_console_session_id(void);
ULONG winsta_resolve_session_id(ULONG logon_id);
BOOL winsta_is_known_session(ULONG logon_id);

/* Core exported prototypes */
HANDLE WINAPI WinStationOpenServerW(LPWSTR server_name);
HANDLE WINAPI WinStationOpenServerA(LPSTR server_name);
BOOLEAN WINAPI WinStationCloseServer(HANDLE server);
BOOLEAN WINAPI WinStationFreeMemory(PVOID buffer);
BOOLEAN WINAPI WinStationEnumerateW(HANDLE server, PSESSIONIDW *sessionids, ULONG *count);
BOOLEAN WINAPI WinStationEnumerateA(HANDLE server, PSESSIONIDA *sessionids, ULONG *count);
BOOLEAN WINAPI WinStationGetAllProcesses(HANDLE server, ULONG level, PULONG count, PTS_ALL_PROCESSES_INFO *info);
BOOLEAN WINAPI WinStationGetProcessSid(HANDLE server, ULONG process_id, FILETIME start_time, PVOID sid, PULONG sid_size);
BOOLEAN WINAPI WinStationQueryInformationW(HANDLE server, ULONG logon_id, WINSTATIONINFOCLASS cls, PVOID info, ULONG len, PULONG ret_len);
BOOLEAN WINAPI WinStationQueryInformationA(HANDLE server, ULONG logon_id, WINSTATIONINFOCLASS cls, PVOID info, ULONG len, PULONG ret_len);
BOOLEAN WINAPI WinStationRegisterConsoleNotification(HANDLE server, HWND hwnd, ULONG flags);
BOOLEAN WINAPI WinStationUnRegisterConsoleNotification(HANDLE server, HWND hwnd);
BOOLEAN WINAPI WinStationNameFromLogonIdW(HANDLE server, ULONG logon_id, LPWSTR name);
BOOLEAN WINAPI WinStationNameFromLogonIdA(HANDLE server, ULONG logon_id, LPSTR name);
BOOLEAN WINAPI LogonIdFromWinStationNameW(HANDLE server, LPCWSTR name, PULONG logon_id);
BOOLEAN WINAPI LogonIdFromWinStationNameA(HANDLE server, LPCSTR name, PULONG logon_id);
BOOLEAN WINAPI WinStationIsSessionRemoteable(HANDLE server, ULONG logon_id, PBOOLEAN is_remoteable);

#endif /* _WINSTA_H */
