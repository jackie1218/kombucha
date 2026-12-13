/*
 * Spooler-Service Notifications, Bidi, Driver Packages, and Extended Router APIs
 *
 * Copyright 2024 Wine Project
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "wingdi.h"
#include "winspool.h"
#include "ddk/winsplp.h"
#include "spoolss.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(spoolss);

/* ==================== Printer Notify Info Helpers ==================== */

PPRINTER_NOTIFY_INFO WINAPI spoolss_RouterAllocPrinterNotifyInfo(DWORD cPrinterNotifyInfoData)
{
    SIZE_T size = FIELD_OFFSET(PRINTER_NOTIFY_INFO, aData[cPrinterNotifyInfoData]);
    PPRINTER_NOTIFY_INFO info;

    TRACE("(%lu)\n", cPrinterNotifyInfoData);

    info = DllAllocSplMem((DWORD)size);
    if (info)
    {
        info->Version = 2;
        info->Flags = 0;
        info->Count = 0;
    }
    return info;
}

BOOL WINAPI RouterFreePrinterNotifyInfo(PPRINTER_NOTIFY_INFO pInfo)
{
    TRACE("(%p)\n", pInfo);
    if (!pInfo) return TRUE;
    return DllFreeSplMem((LPBYTE)pInfo);
}

void WINAPI SpoolerFreePrinterNotifyInfo(PPRINTER_NOTIFY_INFO pInfo)
{
    RouterFreePrinterNotifyInfo(pInfo);
}

BOOL WINAPI AppendPrinterNotifyInfoData(PPRINTER_NOTIFY_INFO pInfoDest,
                                        PPRINTER_NOTIFY_INFO_DATA pInfoDataSrc, DWORD fdwFlags)
{
    TRACE("(%p, %p, %#lx)\n", pInfoDest, pInfoDataSrc, fdwFlags);

    if (!pInfoDest || !pInfoDataSrc)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    pInfoDest->aData[pInfoDest->Count] = *pInfoDataSrc;
    pInfoDest->Count++;
    return TRUE;
}

/* ==================== Change Notifications ==================== */

BOOL WINAPI FindClosePrinterChangeNotification(HANDLE hChange)
{
    TRACE("(%p)\n", hChange);
    if (!hChange || hChange == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return CloseHandle(hChange);
}

BOOL WINAPI SpoolerFindFirstPrinterChangeNotification(HANDLE hPrinter, DWORD fdwFlags, DWORD fdwOptions,
                                                      PHANDLE phEvent, PVOID pPrinterNotifyOptions, PVOID pvReserved)
{
    FIXME("(%p, %#lx, %#lx, %p, %p, %p) stub\n", hPrinter, fdwFlags, fdwOptions, phEvent, pPrinterNotifyOptions, pvReserved);
    if (phEvent) *phEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    return TRUE;
}

BOOL WINAPI SpoolerFindNextPrinterChangeNotification(HANDLE hPrinter, LPDWORD pfdwChange,
                                                     PVOID pvReserved0, PVOID ppPrinterNotifyInfo)
{
    if (pfdwChange) *pfdwChange = 0;
    if (ppPrinterNotifyInfo) *(PVOID *)ppPrinterNotifyInfo = NULL;
    return TRUE;
}

BOOL WINAPI SpoolerFindClosePrinterChangeNotification(HANDLE hPrinter)
{
    return TRUE;
}

BOOL WINAPI SpoolerRefreshPrinterChangeNotification(HANDLE hPrinter, DWORD dwColor, PVOID pOptions, PVOID ppInfo)
{
    if (ppInfo) *(PVOID *)ppInfo = NULL;
    return TRUE;
}

BOOL WINAPI RouterFindFirstPrinterChangeNotification(HANDLE hPrinter, DWORD fdwFlags, DWORD fdwOptions,
                                                     HANDLE hNotify, PVOID pPrinterNotifyOptions)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI RouterFindNextPrinterChangeNotification(HANDLE hPrinter, LPDWORD pfdwChange,
                                                    PVOID pPrinterNotifyOptions, PVOID ppPrinterNotifyInfo)
{
    if (pfdwChange) *pfdwChange = 0;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI RouterRefreshPrinterChangeNotification(HANDLE hPrinter, DWORD dwColor, PVOID pOptions, PVOID ppInfo)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI RouterReplyPrinter(HANDLE hNotify, DWORD fdwFlags, DWORD cbBuf, LPBYTE pBuf)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI ReplyOpenPrinter(HANDLE hPrinter, PHANDLE phNotify, DWORD dwType, DWORD cbBuffer, LPBYTE pBuffer)
{
    if (phNotify) *phNotify = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI ReplyClosePrinter(HANDLE hNotify)
{
    return TRUE;
}

BOOL WINAPI ReplyPrinterChangeNotification(HANDLE hNotify, DWORD fdwFlags, PDWORD pdwResult, PVOID pPrinterNotifyInfo)
{
    if (pdwResult) *pdwResult = 0;
    return TRUE;
}

BOOL WINAPI ReplyPrinterChangeNotificationEx(HANDLE hNotify, DWORD dwColor, DWORD fdwFlags, PDWORD pdwResult,
                                             PVOID pPrinterNotifyInfo)
{
    if (pdwResult) *pdwResult = 0;
    return TRUE;
}

BOOL WINAPI PartialReplyPrinterChangeNotification(HANDLE hNotify, PPRINTER_NOTIFY_INFO_DATA pInfoDataSrc)
{
    return TRUE;
}

DWORD WINAPI CallRouterFindFirstPrinterChangeNotification(HANDLE hPrinter, DWORD fdwFlags, DWORD fdwOptions,
                                                          HANDLE hNotify, PVOID pvReserved)
{
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI ProvidorFindFirstPrinterChangeNotification(HANDLE hPrinter, DWORD fdwFlags, DWORD fdwOptions,
                                                       HANDLE hNotify, PVOID pvReserved0, PVOID pvReserved1)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI ProvidorFindClosePrinterChangeNotification(HANDLE hPrinter)
{
    return TRUE;
}

BOOL WINAPI RemoteFindFirstPrinterChangeNotification(HANDLE hPrinter, DWORD fdwFlags, DWORD fdwOptions,
                                                     LPWSTR pszLocalMachine, DWORD dwPrinterLocal,
                                                     DWORD cbBuffer, LPBYTE pBuffer)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/* ==================== Bidi Memory Helpers ==================== */

LPVOID WINAPI RouterAllocBidiMem(SIZE_T NumBytes)
{
    return DllAllocSplMem((DWORD)NumBytes);
}

void WINAPI RouterFreeBidiMem(LPVOID pMem)
{
    DllFreeSplMem(pMem);
}

PBIDI_RESPONSE_CONTAINER WINAPI RouterAllocBidiResponseContainer(DWORD Count)
{
    SIZE_T size = FIELD_OFFSET(BIDI_RESPONSE_CONTAINER, aData[Count]);
    PBIDI_RESPONSE_CONTAINER p = DllAllocSplMem((DWORD)size);
    if (p)
    {
        p->Version = 1;
        p->Flags = 0;
        p->Count = Count;
    }
    return p;
}

void WINAPI RouterFreeBidiResponseContainer(PBIDI_RESPONSE_CONTAINER pData)
{
    DllFreeSplMem((LPBYTE)pData);
}

/* ==================== Extended Router / Driver Package / Async Notification ==================== */

BOOL WINAPI RouterAddPrinterConnection2(LPCWSTR pName, DWORD dwLevel, LPBYTE pConnectionInfo)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

DWORD WINAPI RouterBroadcastMessage(LPCWSTR pServer, UINT uMsg, WPARAM wParam, LPARAM lParam, DWORD dwFlags)
{
    return ERROR_SUCCESS;
}

HRESULT WINAPI RouterCorePrinterDriverInstalled(LPCWSTR pszServer, LPCWSTR pszEnvironment, GUID CoreDriverGUID,
                                                FILETIME ftDriverDate, DWORDLONG dwlDriverVersion, BOOL *pbDriverInstalled)
{
    if (pbDriverInstalled) *pbDriverInstalled = FALSE;
    return E_NOTIMPL;
}

HRESULT WINAPI RouterCreatePrintAsyncNotificationChannel(LPCWSTR pName, const GUID *pNotificationType,
                                                         DWORD eNotifyFilter, DWORD eConversationStyle,
                                                         PVOID pCallback, PVOID *ppIAsynchNotification)
{
    if (ppIAsynchNotification) *ppIAsynchNotification = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RouterDeletePrinterDriverPackage(LPCWSTR pszServer, LPCWSTR pszInfPath, LPCWSTR pszEnvironment)
{
    return E_NOTIMPL;
}

BOOL WINAPI RouterFindCompatibleDriver(LPCWSTR pServer, LPCWSTR pEnvironment, LPCWSTR pDriverName,
                                       LPCWSTR pInfPath, LPWSTR pOutDriver, DWORD cchOutDriver,
                                       LPWSTR pOutInf, DWORD cchOutInf, LPDWORD pdwFlags)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

HRESULT WINAPI RouterGetCorePrinterDrivers(LPCWSTR pszServer, LPCWSTR pszEnvironment, LPCWSTR pszzCoreDriverDependencies,
                                           DWORD cCorePrinterDrivers, PVOID pCorePrinterDrivers)
{
    return E_NOTIMPL;
}

HRESULT WINAPI RouterGetPrintClassObject(LPCWSTR pPrinter, REFIID riid, LPVOID *ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOINTERFACE;
}

HRESULT WINAPI RouterGetPrinterDriverPackagePath(LPCWSTR pszServer, LPCWSTR pszEnvironment, LPCWSTR pszLanguage,
                                                 LPCWSTR pszPackageID, LPWSTR pszDriverPackageCab,
                                                 DWORD cchDriverPackageCab, LPDWORD pcchRequiredSize)
{
    if (pcchRequiredSize) *pcchRequiredSize = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI RouterInstallPrinterDriverFromPackage(LPCWSTR pszServer, LPCWSTR pszInfPath, LPCWSTR pszDriverName,
                                                     LPCWSTR pszEnvironment, DWORD dwFlags)
{
    return E_NOTIMPL;
}

HRESULT WINAPI RouterInstallPrinterDriverPackageFromConnection(LPCWSTR pszServer, LPCWSTR pszConnection, DWORD dwFlags)
{
    return E_NOTIMPL;
}

BOOL WINAPI RouterInternalGetPrinterDriver(HANDLE hPrinter, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                           DWORD cbBuf, LPDWORD pcbNeeded, DWORD dwClientMajorVersion,
                                           DWORD dwClientMinorVersion, PDWORD pdwServerMajorVersion,
                                           PDWORD pdwServerMinorVersion)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

HRESULT WINAPI RouterRegisterForPrintAsyncNotifications(LPCWSTR pName, const GUID *pNotificationType,
                                                        DWORD eNotifyFilter, DWORD eConversationStyle,
                                                        PVOID pCallback, HANDLE *phNotify)
{
    if (phNotify) *phNotify = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RouterUnregisterForPrintAsyncNotifications(HANDLE hNotify)
{
    return S_OK;
}

HRESULT WINAPI RouterUploadPrinterDriverPackage(LPCWSTR pszServer, LPCWSTR pszInfPath, LPCWSTR pszEnvironment,
                                                DWORD dwFlags, HWND hwnd, LPWSTR pszDestInfPath,
                                                PULONG pcchDestInfPath)
{
    return E_NOTIMPL;
}

/* ==================== Print Device Objects, DevMode, Job Properties ==================== */

HRESULT WINAPI AddPrintDeviceObject(LPCWSTR pszPrinterName, LPCWSTR pszDeviceName, PVOID pInfo)
{
    return E_NOTIMPL;
}

HRESULT WINAPI RemovePrintDeviceObject(LPCWSTR pszPrinterName, DWORD dwFlags)
{
    return E_NOTIMPL;
}

HRESULT WINAPI UpdatePrintDeviceObject(LPCWSTR pszPrinterName, LPCWSTR pszDeviceName, PVOID pInfo)
{
    return E_NOTIMPL;
}

DWORD WINAPI UpdatePrinterRegAll(LPWSTR pPrinterName, LPWSTR pOldName, DWORD dwFlags)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI UpdatePrinterRegAllEx(LPWSTR pPrinterName, LPWSTR pOldName, DWORD dwFlags,
                                   LPCWSTR pUser, LPCWSTR pDomain, PVOID pReserved)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI UpdatePrinterRegUser(HKEY hKey, LPCWSTR pKeyName, LPWSTR pPrinterName, LPWSTR pOldName, DWORD dwFlags)
{
    return ERROR_SUCCESS;
}

BOOL WINAPI bGetDevModePerUser(HKEY hKeyUser, LPCWSTR pszPrinter, PDEVMODEW *ppDevMode)
{
    if (ppDevMode) *ppDevMode = NULL;
    return FALSE;
}

BOOL WINAPI bSetDevModePerUser(HKEY hKeyUser, LPCWSTR pszPrinter, PDEVMODEW pDevMode)
{
    return FALSE;
}

BOOL WINAPI CallDrvDevModeConversion(LPWSTR pszDriverName, LPWSTR pszPrinterName, LPBYTE pDevModeIn,
                                     LPBYTE *ppDevModeOut, LPDWORD pcbOut, DWORD dwFlags)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI GetJobAttributes(LPWSTR pPrinterName, LPDEVMODEW pDevmode, PVOID pAttributeInfo)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI GetJobAttributesEx(LPWSTR pPrinterName, LPDEVMODEW pDevmode, DWORD dwLevel,
                               LPBYTE pAttributeInfo, DWORD nSize, DWORD dwFlags)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

DWORD WINAPI GetJobNamedPropertyValue(HANDLE hPrinter, DWORD JobId, LPCWSTR pszName, PVOID pValue)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SetJobNamedProperty(HANDLE hPrinter, DWORD JobId, PVOID pProperty)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI DeleteJobNamedProperty(HANDLE hPrinter, DWORD JobId, LPCWSTR pszName)
{
    return ERROR_NOT_SUPPORTED;
}

HRESULT WINAPI ReportJobProcessingProgress(HANDLE hPrinter, ULONG jobId, DWORD jobOperation, DWORD jobProgress)
{
    return S_OK;
}

void WINAPI FreePrintPropertyValue(PVOID pValue)
{
    TRACE("(%p)\n", pValue);
}

void WINAPI PrinterHandleRundown(HANDLE hPrinter)
{
    TRACE("(%p)\n", hPrinter);
    ClosePrinter(hPrinter);
}
