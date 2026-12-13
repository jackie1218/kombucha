/*
 * Private definitions for Terminal Services Registry API (regapi.dll)
 *
 * Copyright 2026 Kombucha Contributors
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

#ifndef __WINE_REGAPI_PRIVATE_H
#define __WINE_REGAPI_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winreg.h"
#include "winerror.h"
#include "winternl.h"
#include "wine/debug.h"

/* Minimum buffer sizes verified against Windows 11 regapi.dll */
#define REGAPI_CDCONFIGA_SIZE         0x4c
#define REGAPI_CDCONFIGW_SIZE         0x8c
#define REGAPI_PDCONFIGA_SIZE         0x200
#define REGAPI_PDCONFIGW_SIZE         0x3c4
#define REGAPI_WDCONFIGA_SIZE         0x6d4
#define REGAPI_WDCONFIGW_SIZE         0xd48
#define REGAPI_USERCONFIGA_SIZE       0x504
#define REGAPI_USERCONFIGW_SIZE       0x9e8
#define REGAPI_WINSTATIONCONFIGA_SIZE 0x16a0
#define REGAPI_WINSTATIONCONFIGW_SIZE 0x28e8
#define REGAPI_POLICY_MACHINE_SIZE    0x1678

#define REGAPI_NAME_LENGTH            32
#define REGAPI_NAME_BUF_LEN           (REGAPI_NAME_LENGTH + 1)

/* Standard Terminal Services registry paths */
#define TS_REG_BASE             L"System\\CurrentControlSet\\Control\\Terminal Server"
#define TS_REG_WINSTATIONS      L"System\\CurrentControlSet\\Control\\Terminal Server\\WinStations"
#define TS_REG_WDS              L"System\\CurrentControlSet\\Control\\Terminal Server\\Wds"
#define TS_REG_DEFAULT_USERCFG  L"System\\CurrentControlSet\\Control\\Terminal Server\\DefaultUserConfiguration"
#define TS_REG_LICENSING_CORE   L"System\\CurrentControlSet\\Control\\Terminal Server\\RCM\\Licensing Core"
#define TS_REG_TERMINAL_TYPES   L"System\\CurrentControlSet\\Control\\Terminal Server\\TerminalTypes"
#define TS_REG_CONN_HANDLER     L"System\\CurrentControlSet\\Control\\Terminal Server\\ConnectionHandler"
#define TS_REG_POLICIES         L"Software\\Policies\\Microsoft\\Windows NT\\Terminal Services"
#define TS_REG_POLICIES_ROOT    L"SOFTWARE\\Policies"
#define TS_REG_CURRENT_VERSION  L"Software\\Microsoft\\Windows NT\\CurrentVersion"
#define TS_REG_LSA              L"System\\CurrentControlSet\\Control\\LSA"
#define TS_REG_LSA_FIPS         L"System\\CurrentControlSet\\Control\\LSA\\FipsAlgorithmPolicy"

/* Shared helpers */
static inline HKEY regapi_root_key(HANDLE server)
{
    return server ? (HKEY)server : HKEY_LOCAL_MACHINE;
}

WCHAR *regapi_ansi_to_wide(LPCSTR str);
LONG regapi_query_dword(HKEY key, LPCWSTR value_name, DWORD *out_val);
LONG regapi_query_dword_at(HKEY root, LPCWSTR subkey, LPCWSTR value_name, DWORD *out_val);
LONG regapi_set_dword_at(HKEY root, LPCWSTR subkey, LPCWSTR value_name, DWORD val);

/* Cross-file exported API prototypes used internally */
HANDLE WINAPI RegOpenServerW(LPCWSTR server_name);
LONG WINAPI RegCloseServer(HANDLE server);
BOOLEAN WINAPI RegDenyTSConnectionsPolicy(void);
BOOLEAN WINAPI RegIsMachineInHelpMode(void);
BOOLEAN WINAPI RegIsMachinePolicyAllowHelp(void);
void WINAPI RegGetMachinePolicyNew(PVOID policy);
void WINAPI RegMergeOnlyMachinePolicy(PVOID machine_policy, PVOID dst_config, PVOID src_config);
void WINAPI RegMergeMachineAndProtocolPolicy(PVOID machine_policy, PVOID dst_config, PVOID src_config);
LONG WINAPI QueryUserConfig(HKEY key, PVOID user_config, PVOID policy);
LONG WINAPI RegSAMUserConfig(DWORD flags, LPCWSTR server, LPCWSTR user, PVOID user_config);
NTSTATUS WINAPI QueryUserProperty(LPWSTR user_parms, LPWSTR property, USHORT *flag, PUNICODE_STRING value);
NTSTATUS WINAPI SetUserProperty(LPWSTR user_parms, LPWSTR property, UNICODE_STRING value,
                                USHORT flag, DWORD reserved, LPWSTR *new_user_parms, BOOL *update);
NTSTATUS WINAPI CheckStringForAsciiConversion(LPCWSTR str, ULONG length, BOOL *is_ascii);

#endif /* __WINE_REGAPI_PRIVATE_H */
