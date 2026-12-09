/*
 * Copyright 2026 Wine Contributors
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

#ifndef __NCRYPTPROTECT_H__
#define __NCRYPTPROTECT_H__

#include <ncrypt.h>

#ifdef __cplusplus
extern "C" {
#endif

DECLARE_HANDLE(NCRYPT_DESCRIPTOR_HANDLE);
DECLARE_HANDLE(NCRYPT_STREAM_HANDLE);

typedef LPVOID (WINAPI *PFN_NCRYPT_ALLOC)(SIZE_T cbSize);
typedef VOID   (WINAPI *PFN_NCRYPT_FREE)(LPVOID pv);

typedef struct NCRYPT_ALLOC_PARA {
    DWORD            cbSize;
    PFN_NCRYPT_ALLOC pfnAlloc;
    PFN_NCRYPT_FREE  pfnFree;
} NCRYPT_ALLOC_PARA;

typedef SECURITY_STATUS (WINAPI *PFNCryptStreamOutputCallback)(
    void       *pvCallbackCtxt,
    const BYTE *pbData,
    SIZE_T      cbData,
    BOOL        fFinal);

typedef SECURITY_STATUS (WINAPI *PFNCryptStreamOutputCallbackEx)(
    void                    *pvCallbackCtxt,
    const BYTE              *pbData,
    SIZE_T                   cbData,
    NCRYPT_DESCRIPTOR_HANDLE hDescriptor,
    BOOL                     fFinal);

typedef struct NCRYPT_PROTECT_STREAM_INFO {
    PFNCryptStreamOutputCallback pfnStreamOutput;
    void                        *pvCallbackCtxt;
} NCRYPT_PROTECT_STREAM_INFO;

typedef struct NCRYPT_PROTECT_STREAM_INFO_EX {
    PFNCryptStreamOutputCallbackEx pfnStreamOutputEx;
    void                          *pvCallbackCtxt;
} NCRYPT_PROTECT_STREAM_INFO_EX;

#define NCRYPT_NAMED_DESCRIPTOR_FLAG                   0x00000001
#define NCRYPT_PROTECTION_INFO_TYPE_DESCRIPTOR_STRING  0x00000001
#define NCRYPT_UNPROTECT_NO_DECRYPT                    0x00000001
#define NCRYPT_PROTECT_STREAM_CALL                     0x20000000

SECURITY_STATUS WINAPI NCryptCreateProtectionDescriptor(
    LPCWSTR                   pszDescriptorString,
    DWORD                     dwFlags,
    NCRYPT_DESCRIPTOR_HANDLE *phDescriptor);

SECURITY_STATUS WINAPI NCryptCloseProtectionDescriptor(
    NCRYPT_DESCRIPTOR_HANDLE hDescriptor);

SECURITY_STATUS WINAPI NCryptGetProtectionDescriptorInfo(
    NCRYPT_DESCRIPTOR_HANDLE hDescriptor,
    const NCRYPT_ALLOC_PARA *pMemPara,
    DWORD                    dwInfoType,
    void                   **ppvInfo);

SECURITY_STATUS WINAPI NCryptRegisterProtectionDescriptorName(
    LPCWSTR pszName,
    LPCWSTR pszDescriptorString,
    DWORD   dwFlags);

SECURITY_STATUS WINAPI NCryptQueryProtectionDescriptorName(
    LPCWSTR pszName,
    LPWSTR  pDescriptorString,
    SIZE_T *pcDescriptorString,
    DWORD   dwFlags);

SECURITY_STATUS WINAPI NCryptProtectSecret(
    NCRYPT_DESCRIPTOR_HANDLE hDescriptor,
    DWORD                    dwFlags,
    const BYTE              *pbData,
    ULONG                    cbData,
    const NCRYPT_ALLOC_PARA *pMemPara,
    HWND                     hWnd,
    BYTE                   **ppbProtectedBlob,
    ULONG                   *pcbProtectedBlob);

SECURITY_STATUS WINAPI NCryptUnprotectSecret(
    NCRYPT_DESCRIPTOR_HANDLE *phDescriptor,
    DWORD                     dwFlags,
    const BYTE               *pbProtectedBlob,
    ULONG                     cbProtectedBlob,
    const NCRYPT_ALLOC_PARA  *pMemPara,
    HWND                      hWnd,
    BYTE                    **ppbData,
    ULONG                    *pcbData);

SECURITY_STATUS WINAPI NCryptStreamOpenToProtect(
    NCRYPT_DESCRIPTOR_HANDLE    hDescriptor,
    DWORD                       dwFlags,
    HWND                        hWnd,
    NCRYPT_PROTECT_STREAM_INFO *pStreamInfo,
    NCRYPT_STREAM_HANDLE       *phStream);

SECURITY_STATUS WINAPI NCryptStreamOpenToUnprotect(
    NCRYPT_PROTECT_STREAM_INFO *pStreamInfo,
    DWORD                       dwFlags,
    HWND                        hWnd,
    NCRYPT_STREAM_HANDLE       *phStream);

SECURITY_STATUS WINAPI NCryptStreamOpenToUnprotectEx(
    NCRYPT_PROTECT_STREAM_INFO_EX *pStreamInfo,
    DWORD                          dwFlags,
    HWND                           hWnd,
    NCRYPT_STREAM_HANDLE          *phStream);

SECURITY_STATUS WINAPI NCryptStreamUpdate(
    NCRYPT_STREAM_HANDLE hStream,
    const BYTE          *pbData,
    SIZE_T               cbData,
    BOOL                 fFinal);

SECURITY_STATUS WINAPI NCryptStreamClose(
    NCRYPT_STREAM_HANDLE hStream);

#ifdef __cplusplus
}
#endif

#endif /* __NCRYPTPROTECT_H__ */
