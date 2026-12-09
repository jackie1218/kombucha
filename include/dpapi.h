/*
 * Copyright (C) 2026 Kombucha Contributors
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

#ifndef __WINE_DPAPI_H
#define __WINE_DPAPI_H

#include <wincrypt.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CRYPTPROTECT_UI_FORBIDDEN
#define CRYPTPROTECT_UI_FORBIDDEN           0x00000001
#endif
#ifndef CRYPTPROTECT_LOCAL_MACHINE
#define CRYPTPROTECT_LOCAL_MACHINE          0x00000004
#endif
#ifndef CRYPTPROTECT_CRED_SYNC
#define CRYPTPROTECT_CRED_SYNC              0x00000008
#endif
#ifndef CRYPTPROTECT_AUDIT
#define CRYPTPROTECT_AUDIT                  0x00000010
#endif
#ifndef CRYPTPROTECT_NO_RECOVERY
#define CRYPTPROTECT_NO_RECOVERY            0x00000020
#endif
#ifndef CRYPTPROTECT_VERIFY_PROTECTION
#define CRYPTPROTECT_VERIFY_PROTECTION      0x00000040
#endif
#ifndef CRYPTPROTECT_CRED_REGENERATE
#define CRYPTPROTECT_CRED_REGENERATE        0x00000080
#endif
#ifndef CRYPTPROTECT_FIRST_RESERVED_FLAGVAL
#define CRYPTPROTECT_FIRST_RESERVED_FLAGVAL 0x0fffffff
#endif
#ifndef CRYPTPROTECT_LAST_RESERVED_FLAGVAL
#define CRYPTPROTECT_LAST_RESERVED_FLAGVAL  0xffffffff
#endif

#ifndef CRYPTPROTECT_PROMPT_RESERVED
#define CRYPTPROTECT_PROMPT_RESERVED        0x00000004
#endif
#ifndef CRYPTPROTECT_PROMPT_STRONG
#define CRYPTPROTECT_PROMPT_STRONG          0x00000008
#endif
#ifndef CRYPTPROTECT_PROMPT_REQUIRE_STRONG
#define CRYPTPROTECT_PROMPT_REQUIRE_STRONG  0x00000010
#endif

#ifndef CRYPTPROTECTMEMORY_BLOCK_SIZE
#define CRYPTPROTECTMEMORY_BLOCK_SIZE       16
#endif
#ifndef CRYPTPROTECTMEMORY_SAME_PROCESS
#define CRYPTPROTECTMEMORY_SAME_PROCESS     0x00000000
#endif
#ifndef CRYPTPROTECTMEMORY_CROSS_PROCESS
#define CRYPTPROTECTMEMORY_CROSS_PROCESS    0x00000001
#endif
#ifndef CRYPTPROTECTMEMORY_SAME_LOGON
#define CRYPTPROTECTMEMORY_SAME_LOGON       0x00000002
#endif
#ifndef CRYPTPROTECTMEMORY_FOR_SYSTEM
#define CRYPTPROTECTMEMORY_FOR_SYSTEM       0x00000004
#endif

#ifndef CRYPTPROTECT_RESET_NO_SAM_ROTATION
#define CRYPTPROTECT_RESET_NO_SAM_ROTATION  0x00000001
#endif

#define DPAPI_BLOB_TYPE_DATA                1
#define DPAPI_BLOB_TYPE_MASTERKEY           2
#define DPAPI_BLOB_TYPE_CAPI_KEY            3
#define DPAPI_BLOB_TYPE_CREDMAN             4

BOOL WINAPI CryptProtectDataNoUI(DATA_BLOB *pDataIn, LPCWSTR szDataDescr,
    DATA_BLOB *pOptionalEntropy, PVOID pvReserved,
    CRYPTPROTECT_PROMPTSTRUCT *pPromptStruct, DWORD dwFlags,
    const BYTE *pbOptionalPassword, DWORD cbOptionalPassword,
    DATA_BLOB *pDataOut);

BOOL WINAPI CryptUnprotectDataNoUI(DATA_BLOB *pDataIn, LPWSTR *ppszDataDescr,
    DATA_BLOB *pOptionalEntropy, PVOID pvReserved,
    CRYPTPROTECT_PROMPTSTRUCT *pPromptStruct, DWORD dwFlags,
    const BYTE *pbOptionalPassword, DWORD cbOptionalPassword,
    DATA_BLOB *pDataOut);

BOOL WINAPI CryptUpdateProtectedState(PSID pOldSid, LPCWSTR pwszOldPassword,
    DWORD dwFlags, DWORD *pdwSuccessCount, DWORD *pdwFailureCount);

DWORD WINAPI CryptResetMachineCredentials(DWORD dwFlags);

DWORD WINAPI iCryptIdentifyProtection(DWORD dwBlobType, const BYTE *pbBlob,
    DWORD cbBlob, ALG_ID *pAlgCrypt, ALG_ID *pAlgHash);

#ifdef __cplusplus
}
#endif

#endif /* __WINE_DPAPI_H */
