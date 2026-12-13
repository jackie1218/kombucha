/*
 * Private definitions for Windows Deployment Services Core (wdscore.dll)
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

#ifndef __WINE_WDSCORE_PRIVATE_H
#define __WINE_WDSCORE_PRIVATE_H

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winerror.h"
#include "wine/debug.h"

/* WDS_DATA types matching Windows 11 wdscore.dll */
#define WDS_DATA_TYPE_NONE     0
#define WDS_DATA_TYPE_STRINGW  1
#define WDS_DATA_TYPE_BINARY   2
#define WDS_DATA_TYPE_STRINGA  3
#define WDS_DATA_TYPE_UINT32   4
#define WDS_DATA_TYPE_UINT64   5

typedef struct _WDS_DATA
{
    DWORD Type;
    DWORD Size;
    union
    {
        LPWSTR StringW;
        LPSTR  StringA;
        BYTE  *Binary;
        DWORD  UInt32;
        UINT64 UInt64;
        PVOID  Ptr;
    } u;
} WDS_DATA, *PWDS_DATA;

typedef struct _WDS_PARTIAL_MSG
{
    DWORD Severity;
    DWORD Flags;
    LPWSTR MessageW;
    LPSTR  MessageA;
    BYTE   Indent;
    BYTE   Reserved[3];
} WDS_PARTIAL_MSG, *PWDS_PARTIAL_MSG;

/* Shared internal lifecycle hooks */
void wdscore_blackboard_init(void);
void wdscore_blackboard_cleanup(void);
void wdscore_logging_init(void);
void wdscore_logging_cleanup(void);
void wdscore_logging_thread_detach(void);
void wdscore_workqueue_init(void);
void wdscore_workqueue_cleanup(void);

/* Exported data symbols */
extern void *g_Kernel32;
extern BOOL g_bEnableDiagnosticMode;

/* Cross-module exported helpers */
PVOID WINAPI WdsSeqAlloc(PVOID existing, SIZE_T size);
void WINAPI WdsSeqFree(PVOID ptr);
BOOL WINAPI WdsDuplicateData(const WDS_DATA *src, WDS_DATA *dst);
void WINAPI WdsFreeData(WDS_DATA *data);
BOOL WINAPI WdsInitializeDataStringW(WDS_DATA *data, LPCWSTR str);
BOOL WINAPI WdsInitializeDataStringA(WDS_DATA *data, LPCSTR str);
BOOL WINAPI WdsInitializeDataBinary(WDS_DATA *data, const void *buf, DWORD size);
void WINAPI WdsInitializeDataUInt32(WDS_DATA *data, DWORD val);
void WINAPI WdsInitializeDataUInt64(WDS_DATA *data, UINT64 val);
PWDS_PARTIAL_MSG WINAPI ConstructPartialMsgVA(DWORD flags, LPCSTR fmt, va_list args);
PWDS_PARTIAL_MSG WINAPI ConstructPartialMsgVW(DWORD flags, LPCWSTR fmt, va_list args);
void WINAPI DestructPartialMsg(void);
BOOL WINAPI WdsSetupLogInit(HANDLE log_handle, DWORD flags, LPCWSTR log_path);
void WINAPI WdsSetupLogDestroy(void);

#endif /* __WINE_WDSCORE_PRIVATE_H */
