/*
 * Local Print Provider (localspl.dll) - Spl*, Local*, Print Processor, and Extended APIs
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

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(localspl);

extern const PRINTPROVIDOR *localspl_get_backend(void);

#define LOCALSPL_SPOOLER_MAGIC  0x4c53504c /* 'LSPL' */
#define LOCALSPL_PPROC_MAGIC    0x4c505052 /* 'LPPR' */

typedef struct {
    DWORD  magic;
    LPWSTR machine;
    LPVOID extra;
} local_spooler_t;

typedef struct {
    DWORD  magic;
    LPWSTR printer;
    LPWSTR datatype;
    DWORD  job_id;
} local_printproc_t;

static LPWSTR spl_strdup(LPCWSTR s)
{
    LPWSTR out;
    SIZE_T cb;
    if (!s) return NULL;
    cb = (lstrlenW(s) + 1) * sizeof(WCHAR);
    out = HeapAlloc(GetProcessHeap(), 0, cb);
    if (out) memcpy(out, s, cb);
    return out;
}

/* ==================== Monitor2 Entry Point ==================== */

LPMONITOR2 WINAPI InitializePrintMonitor2(PMONITORINIT pMonitorInit, PHANDLE phMonitor)
{
    TRACE("(%p, %p)\n", pMonitorInit, phMonitor);
    if (phMonitor) *phMonitor = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return NULL;
}

/* ==================== Print Processor APIs ==================== */

HANDLE WINAPI OpenPrintProcessor(LPWSTR pPrinterName, PPRINTPROCESSOROPENDATA pData)
{
    local_printproc_t *pp;

    TRACE("(%s, %p)\n", debugstr_w(pPrinterName), pData);
    if (!pPrinterName || !pData)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    pp = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*pp));
    if (!pp)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    pp->magic = LOCALSPL_PPROC_MAGIC;
    pp->printer = spl_strdup(pPrinterName);
    pp->datatype = spl_strdup(pData->pDatatype);
    pp->job_id = pData->JobId;
    return pp;
}

BOOL WINAPI ClosePrintProcessor(HANDLE hPrintProcessor)
{
    local_printproc_t *pp = hPrintProcessor;

    TRACE("(%p)\n", hPrintProcessor);
    if (!pp || pp->magic != LOCALSPL_PPROC_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    pp->magic = 0;
    HeapFree(GetProcessHeap(), 0, pp->printer);
    HeapFree(GetProcessHeap(), 0, pp->datatype);
    HeapFree(GetProcessHeap(), 0, pp);
    return TRUE;
}

BOOL WINAPI ControlPrintProcessor(HANDLE hPrintProcessor, DWORD Command)
{
    local_printproc_t *pp = hPrintProcessor;

    TRACE("(%p, %lu)\n", hPrintProcessor, Command);
    if (!pp || pp->magic != LOCALSPL_PPROC_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI PrintDocumentOnPrintProcessor(HANDLE hPrintProcessor, LPWSTR pDocumentName)
{
    local_printproc_t *pp = hPrintProcessor;

    TRACE("(%p, %s)\n", hPrintProcessor, debugstr_w(pDocumentName));
    if (!pp || pp->magic != LOCALSPL_PPROC_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI EnumPrintProcessorDatatypesW(LPWSTR pName, LPWSTR pPrintProcessorName, DWORD Level,
                                         LPBYTE pDatatypes, DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    static const WCHAR rawW[] = L"RAW";
    DWORD needed;

    TRACE("(%s, %s, %lu, %p, %lu, %p, %p)\n", debugstr_w(pName), debugstr_w(pPrintProcessorName),
          Level, pDatatypes, cbBuf, pcbNeeded, pcReturned);

    if (Level != 1)
    {
        SetLastError(ERROR_INVALID_LEVEL);
        return FALSE;
    }
    if (!pcbNeeded || !pcReturned)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    needed = sizeof(DATATYPES_INFO_1W) + sizeof(rawW);
    *pcbNeeded = needed;
    *pcReturned = 0;

    if (cbBuf < needed || !pDatatypes)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    {
        DATATYPES_INFO_1W *info = (DATATYPES_INFO_1W *)pDatatypes;
        LPWSTR dst = (LPWSTR)(info + 1);
        memcpy(dst, rawW, sizeof(rawW));
        info->pName = dst;
    }
    *pcReturned = 1;
    return TRUE;
}

DWORD WINAPI GetPrintProcessorCapabilities(LPWSTR pValueName, DWORD dwAttributes, LPBYTE pData,
                                           DWORD nSize, LPDWORD pcbNeeded)
{
    TRACE("(%s, %#lx, %p, %lu, %p)\n", debugstr_w(pValueName), dwAttributes, pData, nSize, pcbNeeded);
    if (pcbNeeded) *pcbNeeded = 0;
    return ERROR_NOT_SUPPORTED;
}

void WINAPI PrintProcLogEvent(DWORD dwType, DWORD dwEventId, LPWSTR pStr1, LPWSTR pStr2)
{
    TRACE("(%lu, %lu, %s, %s)\n", dwType, dwEventId, debugstr_w(pStr1), debugstr_w(pStr2));
}

/* ==================== Spooler Object Lifecycle ==================== */

HANDLE WINAPI SplCreateSpooler(LPWSTR pMachineName, DWORD Level, PVOID pSpooler, LPBYTE pReserved)
{
    local_spooler_t *spl;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_w(pMachineName), Level, pSpooler, pReserved);

    spl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*spl));
    if (!spl)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    spl->magic = LOCALSPL_SPOOLER_MAGIC;
    spl->machine = spl_strdup(pMachineName);
    return spl;
}

BOOL WINAPI SplCloseSpooler(HANDLE hSpooler)
{
    local_spooler_t *spl = hSpooler;

    TRACE("(%p)\n", hSpooler);
    if (!spl || spl->magic != LOCALSPL_SPOOLER_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    spl->magic = 0;
    HeapFree(GetProcessHeap(), 0, spl->machine);
    HeapFree(GetProcessHeap(), 0, spl);
    return TRUE;
}

BOOL WINAPI SplDeleteSpooler(HANDLE hSpooler)
{
    return SplCloseSpooler(hSpooler);
}

/* ==================== Local* Direct Provider Exports ==================== */

BOOL WINAPI LocalAddForm(HANDLE hPrinter, DWORD Level, LPBYTE pForm)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddForm ? (b->fpAddForm(hPrinter, Level, pForm) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI LocalDeleteForm(HANDLE hPrinter, LPWSTR pFormName)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpDeleteForm ? (b->fpDeleteForm(hPrinter, pFormName) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI LocalEnumForms(HANDLE hPrinter, DWORD Level, LPBYTE pForm, DWORD cbBuf,
                           LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpEnumForms ? (b->fpEnumForms(hPrinter, Level, pForm, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI LocalSetForm(HANDLE hPrinter, LPWSTR pFormName, DWORD Level, LPBYTE pForm)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpSetForm ? (b->fpSetForm(hPrinter, pFormName, Level, pForm) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI LocalReadPrinter(HANDLE hPrinter, LPVOID pBuf, DWORD cbBuf, LPDWORD pNoBytesRead)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpReadPrinter ? (b->fpReadPrinter(hPrinter, pBuf, cbBuf, pNoBytesRead) == ROUTER_SUCCESS) : FALSE;
}

/* ==================== Spl* Printer / Job / Form / Port / Monitor / Driver APIs ==================== */

BOOL WINAPI SplOpenPrinter(LPWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault,
                           HANDLE hSpooler, LPBYTE pClientInfo, DWORD Level)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpOpenPrinter ? (b->fpOpenPrinter(pPrinterName, phPrinter, pDefault) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplClosePrinter(HANDLE hPrinter)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpClosePrinter ? (b->fpClosePrinter(hPrinter) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplResetPrinter(HANDLE hPrinter, LPPRINTER_DEFAULTSW pDefault)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpResetPrinter ? (b->fpResetPrinter(hPrinter, pDefault) == ROUTER_SUCCESS) : FALSE;
}

HANDLE WINAPI SplAddPrinter(LPWSTR pName, DWORD Level, LPBYTE pPrinter, HANDLE hSpooler,
                            LPBYTE pClientInfo, DWORD ClientInfoLevel)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpAddPrinter) return b->fpAddPrinter(pName, Level, pPrinter);
    SetLastError(ERROR_NOT_SUPPORTED);
    return NULL;
}

BOOL WINAPI SplDeletePrinter(HANDLE hPrinter)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpDeletePrinter) return b->fpDeletePrinter(hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplDeletePrinterWithJobs(HANDLE hPrinter, DWORD dwFlags, LPWSTR pReserved)
{
    return SplDeletePrinter(hPrinter);
}

BOOL WINAPI SplGetPrinter(HANDLE hPrinter, DWORD Level, LPBYTE pPrinter, DWORD cbBuf, LPDWORD pcbNeeded)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpGetPrinter) return b->fpGetPrinter(hPrinter, Level, pPrinter, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplSetPrinter(HANDLE hPrinter, DWORD Level, LPBYTE pPrinter, DWORD Command)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpSetPrinter) return b->fpSetPrinter(hPrinter, Level, pPrinter, Command) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplEnumPrinters(DWORD Flags, LPWSTR Name, DWORD Level, LPBYTE pPrinterEnum, DWORD cbBuf,
                            LPDWORD pcbNeeded, LPDWORD pcReturned, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (b->fpEnumPrinters)
        return b->fpEnumPrinters(Flags, Name, Level, pPrinterEnum, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    return TRUE;
}

DWORD WINAPI SplStartDocPrinter(HANDLE hPrinter, DWORD Level, LPBYTE pDocInfo)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpStartDocPrinter ? b->fpStartDocPrinter(hPrinter, Level, pDocInfo) : 0;
}

BOOL WINAPI SplEndDocPrinter(HANDLE hPrinter)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpEndDocPrinter ? (b->fpEndDocPrinter(hPrinter) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplStartPagePrinter(HANDLE hPrinter)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpStartPagePrinter) return b->fpStartPagePrinter(hPrinter) == ROUTER_SUCCESS;
    return TRUE;
}

BOOL WINAPI SplEndPagePrinter(HANDLE hPrinter)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpEndPagePrinter) return b->fpEndPagePrinter(hPrinter) == ROUTER_SUCCESS;
    return TRUE;
}

BOOL WINAPI SplAbortPrinter(HANDLE hPrinter)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAbortPrinter ? (b->fpAbortPrinter(hPrinter) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplWritePrinter(HANDLE hPrinter, LPVOID pBuf, DWORD cbBuf, LPDWORD pcWritten)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpWritePrinter ? (b->fpWritePrinter(hPrinter, pBuf, cbBuf, pcWritten) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplAddJob(HANDLE hPrinter, DWORD Level, LPBYTE pData, DWORD cbBuf, LPDWORD pcbNeeded)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddJob ? (b->fpAddJob(hPrinter, Level, pData, cbBuf, pcbNeeded) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplGetJob(HANDLE hPrinter, DWORD JobId, DWORD Level, LPBYTE pJob, DWORD cbBuf, LPDWORD pcbNeeded)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpGetJob ? (b->fpGetJob(hPrinter, JobId, Level, pJob, cbBuf, pcbNeeded) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplSetJob(HANDLE hPrinter, DWORD JobId, DWORD Level, LPBYTE pJob, DWORD Command)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpSetJob ? (b->fpSetJob(hPrinter, JobId, Level, pJob, Command) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplEnumJobs(HANDLE hPrinter, DWORD FirstJob, DWORD NoJobs, DWORD Level, LPBYTE pJob,
                        DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (b->fpEnumJobs)
        return b->fpEnumJobs(hPrinter, FirstJob, NoJobs, Level, pJob, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    return TRUE;
}

BOOL WINAPI SplScheduleJob(HANDLE hPrinter, DWORD JobId)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpScheduleJob ? (b->fpScheduleJob(hPrinter, JobId) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplAddForm(HANDLE hPrinter, DWORD Level, LPBYTE pForm)
{
    return LocalAddForm(hPrinter, Level, pForm);
}

BOOL WINAPI SplDeleteForm(HANDLE hPrinter, LPWSTR pFormName)
{
    return LocalDeleteForm(hPrinter, pFormName);
}

BOOL WINAPI SplGetForm(HANDLE hPrinter, LPWSTR pFormName, DWORD Level, LPBYTE pForm, DWORD cbBuf, LPDWORD pcbNeeded)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpGetForm ? (b->fpGetForm(hPrinter, pFormName, Level, pForm, cbBuf, pcbNeeded) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplSetForm(HANDLE hPrinter, LPWSTR pFormName, DWORD Level, LPBYTE pForm)
{
    return LocalSetForm(hPrinter, pFormName, Level, pForm);
}

BOOL WINAPI SplEnumForms(HANDLE hPrinter, DWORD Level, LPBYTE pForm, DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    return LocalEnumForms(hPrinter, Level, pForm, cbBuf, pcbNeeded, pcReturned);
}

BOOL WINAPI SplAddMonitor(LPWSTR pName, DWORD Level, LPBYTE pMonitors, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddMonitor ? (b->fpAddMonitor(pName, Level, pMonitors) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplDeleteMonitor(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pMonitorName, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpDeleteMonitor ? (b->fpDeleteMonitor(pName, pEnvironment, pMonitorName) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplEnumMonitors(LPWSTR pName, DWORD Level, LPBYTE pMonitors, DWORD cbBuf,
                            LPDWORD pcbNeeded, LPDWORD pcReturned, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpEnumMonitors ? (b->fpEnumMonitors(pName, Level, pMonitors, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplMonitorIsInstalled(LPWSTR pMonitorName)
{
    TRACE("(%s)\n", debugstr_w(pMonitorName));
    if (!pMonitorName) return FALSE;
    return !wcsicmp(pMonitorName, L"Local Port");
}

BOOL WINAPI SplAddPort(LPWSTR pName, HWND hWnd, LPWSTR pMonitorName, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddPort ? (b->fpAddPort(pName, hWnd, pMonitorName) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplAddPortEx(LPWSTR pName, DWORD Level, LPBYTE lpBuffer, LPWSTR lpMonitorName, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddPortEx ? (b->fpAddPortEx(pName, Level, lpBuffer, lpMonitorName) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplDeletePort(LPWSTR pName, HWND hWnd, LPWSTR pPortName, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpDeletePort ? (b->fpDeletePort(pName, hWnd, pPortName) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplEnumPorts(LPWSTR pName, DWORD Level, LPBYTE pPorts, DWORD cbBuf,
                         LPDWORD pcbNeeded, LPDWORD pcReturned, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpEnumPorts ? (b->fpEnumPorts(pName, Level, pPorts, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplReenumeratePorts(HANDLE hSpooler)
{
    TRACE("(%p)\n", hSpooler);
    return TRUE;
}

BOOL WINAPI SplXcvData(HANDLE hXcv, LPCWSTR pszDataName, PBYTE pInputData, DWORD cbInputData,
                       PBYTE pOutputData, DWORD cbOutputData, PDWORD pcbOutputNeeded, PDWORD pdwStatus)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpXcvData ? (b->fpXcvData(hXcv, pszDataName, pInputData, cbInputData,
                                        pOutputData, cbOutputData, pcbOutputNeeded, pdwStatus) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplAddPrintProcessor(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pPathName,
                                 LPWSTR pPrintProcessorName, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddPrintProcessor ? (b->fpAddPrintProcessor(pName, pEnvironment, pPathName, pPrintProcessorName) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplDeletePrintProcessor(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pPrintProcessorName, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpDeletePrintProcessor)
        return b->fpDeletePrintProcessor(pName, pEnvironment, pPrintProcessorName) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplEnumPrintProcessors(LPWSTR pName, LPWSTR pEnvironment, DWORD Level, LPBYTE pPrintProcessorInfo,
                                   DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpEnumPrintProcessors ? (b->fpEnumPrintProcessors(pName, pEnvironment, Level, pPrintProcessorInfo,
                                                                 cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplEnumPrintProcessorDatatypes(LPWSTR pName, LPWSTR pPrintProcessorName, DWORD Level,
                                           LPBYTE pDatatypes, DWORD cbBuf, LPDWORD pcbNeeded,
                                           LPDWORD pcReturned, HANDLE hSpooler)
{
    return EnumPrintProcessorDatatypesW(pName, pPrintProcessorName, Level, pDatatypes, cbBuf, pcbNeeded, pcReturned);
}

BOOL WINAPI SplGetPrintProcessorDirectory(LPWSTR pName, LPWSTR pEnvironment, DWORD Level,
                                          LPBYTE pPrintProcessorInfo, DWORD cbBuf, LPDWORD pcbNeeded, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpGetPrintProcessorDirectory ? (b->fpGetPrintProcessorDirectory(pName, pEnvironment, Level,
                                                                               pPrintProcessorInfo, cbBuf, pcbNeeded) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplGetPrinterDriverDirectory(LPWSTR pName, LPWSTR pEnvironment, DWORD Level,
                                         LPBYTE pDriverDirectory, DWORD cbBuf, LPDWORD pcbNeeded, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpGetPrinterDriverDirectory ? (b->fpGetPrinterDriverDirectory(pName, pEnvironment, Level,
                                                                             pDriverDirectory, cbBuf, pcbNeeded) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplGetDriverDir(HANDLE hSpooler, LPWSTR pEnvironment, LPWSTR pDir)
{
    DWORD needed = 0;
    if (!pDir)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return SplGetPrinterDriverDirectory(NULL, pEnvironment, 1, (LPBYTE)pDir, MAX_PATH * sizeof(WCHAR), &needed, hSpooler);
}

BOOL WINAPI SplAddPrinterDriverEx(LPWSTR pName, DWORD Level, LPBYTE pDriverInfo, DWORD dwFileCopyFlags, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    return b->fpAddPrinterDriverEx ? (b->fpAddPrinterDriverEx(pName, Level, pDriverInfo, dwFileCopyFlags) == ROUTER_SUCCESS) : FALSE;
}

BOOL WINAPI SplDeletePrinterDriverEx(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pDriverName,
                                     DWORD dwDeleteFlag, DWORD dwVersionNum, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpDeletePrinterDriverEx)
        return b->fpDeletePrinterDriverEx(pName, pEnvironment, pDriverName, dwDeleteFlag, dwVersionNum) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplEnumPrinterDrivers(LPWSTR pName, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                  DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned, HANDLE hSpooler)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (b->fpEnumPrinterDrivers)
        return b->fpEnumPrinterDrivers(pName, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    return TRUE;
}

BOOL WINAPI SplGetPrinterDriver(HANDLE hPrinter, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                DWORD cbBuf, LPDWORD pcbNeeded)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpGetPrinterDriver)
        return b->fpGetPrinterDriver(hPrinter, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplGetPrinterDriverEx(HANDLE hPrinter, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                  DWORD cbBuf, LPDWORD pcbNeeded, DWORD dwClientMajorVersion,
                                  DWORD dwClientMinorVersion, PDWORD pdwServerMajorVersion,
                                  PDWORD pdwServerMinorVersion)
{
    const PRINTPROVIDOR *b = localspl_get_backend();
    if (b->fpGetPrinterDriverEx)
        return b->fpGetPrinterDriverEx(hPrinter, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded,
                                       dwClientMajorVersion, dwClientMinorVersion,
                                       pdwServerMajorVersion, pdwServerMinorVersion) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/* ==================== Printer Data / Keys / Extra / IC ==================== */

DWORD WINAPI SplGetPrinterData(HANDLE hPrinter, LPWSTR pValueName, LPDWORD pType, LPBYTE pData,
                               DWORD nSize, LPDWORD pcbNeeded)
{
    if (pcbNeeded) *pcbNeeded = 0;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplSetPrinterData(HANDLE hPrinter, LPWSTR pValueName, DWORD Type, LPBYTE pData, DWORD cbData)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplEnumPrinterData(HANDLE hPrinter, DWORD dwIndex, LPWSTR pValueName, DWORD cbValueName,
                                LPDWORD pcbValueName, LPDWORD pType, LPBYTE pData, DWORD cbData, LPDWORD pcbData)
{
    return ERROR_NO_MORE_ITEMS;
}

DWORD WINAPI SplDeletePrinterData(HANDLE hPrinter, LPWSTR pValueName)
{
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplGetPrinterDataEx(HANDLE hPrinter, LPCWSTR pKeyName, LPCWSTR pValueName, LPDWORD pType,
                                 LPBYTE pData, DWORD nSize, LPDWORD pcbNeeded)
{
    if (pcbNeeded) *pcbNeeded = 0;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplSetPrinterDataEx(HANDLE hPrinter, LPCWSTR pKeyName, LPCWSTR pValueName, DWORD Type,
                                 LPBYTE pData, DWORD cbData)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplEnumPrinterDataEx(HANDLE hPrinter, LPCWSTR pKeyName, LPBYTE pEnumValues, DWORD cbEnumValues,
                                  LPDWORD pcbEnumValues, LPDWORD pnEnumValues)
{
    if (pcbEnumValues) *pcbEnumValues = 0;
    if (pnEnumValues) *pnEnumValues = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI SplDeletePrinterDataEx(HANDLE hPrinter, LPCWSTR pKeyName, LPCWSTR pValueName)
{
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplEnumPrinterKey(HANDLE hPrinter, LPCWSTR pKeyName, LPWSTR pSubkey, DWORD cbSubkey, LPDWORD pcbSubkey)
{
    if (pcbSubkey) *pcbSubkey = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI SplDeletePrinterKey(HANDLE hPrinter, LPCWSTR pKeyName)
{
    return ERROR_FILE_NOT_FOUND;
}

HANDLE WINAPI SplCreatePrinterIC(HANDLE hPrinter, LPDEVMODEW pDevMode)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return NULL;
}

BOOL WINAPI SplDeletePrinterIC(HANDLE hPrinterIC)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplPlayGdiScriptOnPrinterIC(HANDLE hPrinterIC, LPBYTE pIn, DWORD cIn, LPBYTE pOut, DWORD cOut, DWORD ul)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplGetPrinterExtra(HANDLE hPrinter, LPVOID *ppExtra)
{
    if (ppExtra) *ppExtra = NULL;
    return TRUE;
}

BOOL WINAPI SplGetPrinterExtraEx(HANDLE hPrinter, LPVOID *ppExtra)
{
    if (ppExtra) *ppExtra = NULL;
    return TRUE;
}

BOOL WINAPI SplSetPrinterExtra(HANDLE hPrinter, LPVOID pExtra)
{
    return TRUE;
}

BOOL WINAPI SplSetPrinterExtraEx(HANDLE hPrinter, DWORD dwFlags)
{
    return TRUE;
}

LPVOID WINAPI SplGetJobExtra(HANDLE hPrinter, DWORD JobId)
{
    return NULL;
}

BOOL WINAPI SplSetJobExtra(HANDLE hPrinter, DWORD JobId, LPVOID pExtra)
{
    return TRUE;
}

/* ==================== Events / CopyFiles / Config / Session / Extended Win10 APIs ==================== */

BOOL WINAPI SplConfigChange(HANDLE hSpooler, DWORD dwFlags)
{
    return TRUE;
}

BOOL WINAPI SplBroadcastChange(HANDLE hSpooler, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return TRUE;
}

BOOL WINAPI SplCopyFileEvent(HANDLE hPrinter, LPWSTR pszKey, DWORD dwEvent)
{
    return TRUE;
}

BOOL WINAPI SplCopyNumberOfFiles(HANDLE hPrinter, LPWSTR pszSrcDir, DWORD dwCount, LPWSTR *ppszFiles, LPWSTR pszDstDir)
{
    return TRUE;
}

BOOL WINAPI SplDriverEvent(LPWSTR pName, INT PrinterEvent, LPARAM lParam, DWORD *pOut)
{
    return TRUE;
}

HMODULE WINAPI SplLoadLibraryTheCopyFileModule(LPWSTR pModuleName, DWORD dwFlags)
{
    return pModuleName ? LoadLibraryW(pModuleName) : NULL;
}

BOOL WINAPI LclIsSessionZero(HANDLE hToken, DWORD dwSessionId, PBOOL pbIsSessionZero)
{
    if (pbIsSessionZero) *pbIsSessionZero = (dwSessionId == 0);
    return TRUE;
}

DWORD WINAPI LclPromptUIPerSessionUser(HANDLE hPrinter, DWORD JobId, PVOID pContext, LPDWORD pResponse)
{
    if (pResponse) *pResponse = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplAddCSRPrinter(LPWSTR pName, LPWSTR pPrinterName, LPWSTR pDriverName, LPWSTR pPortName,
                              LPWSTR pPrintProcessor, HANDLE hSpooler)
{
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI SplDoesCSRPrinterDevnodeExist(LPCWSTR pDeviceId)
{
    return FALSE;
}

DWORD WINAPI SplEnableCSRPrinterDeviceInterface(LPCWSTR pDeviceId, BOOL bEnable)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplSetCSRPrinterDevnode(LPCWSTR pPrinterName, LPCWSTR pDeviceId, DWORD dwFlags)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplEnumJobNamedProperties(HANDLE hPrinter, DWORD JobId, LPDWORD pcProperties, PVOID *ppProperties)
{
    if (pcProperties) *pcProperties = 0;
    if (ppProperties) *ppProperties = NULL;
    return ERROR_SUCCESS;
}

DWORD WINAPI SplGetJobNamedPropertyValue(HANDLE hPrinter, DWORD JobId, LPCWSTR pszName, PVOID pValue)
{
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplSetJobNamedProperty(HANDLE hPrinter, DWORD JobId, PVOID pProperty)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplDeleteJobNamedProperty(HANDLE hPrinter, DWORD JobId, LPCWSTR pszName)
{
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplEnumPrintProcCacheData(HANDLE hSpooler, LPWSTR pKey, PVOID pBuf, DWORD cbBuf, LPDWORD pcbNeeded)
{
    if (pcbNeeded) *pcbNeeded = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI SplGetPrintProcCacheData(HANDLE hSpooler, LPWSTR pKey, LPWSTR pValue, DWORD dwFlags,
                                      LPBYTE pBuf, DWORD cbBuf, LPDWORD pcbNeeded)
{
    if (pcbNeeded) *pcbNeeded = 0;
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplSetPrintProcCacheData(HANDLE hSpooler, LPWSTR pKey, LPWSTR pValue, DWORD dwFlags,
                                      LPBYTE pBuf, DWORD cbBuf)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplDeletePrintProcCacheData(HANDLE hSpooler, LPWSTR pKey)
{
    return ERROR_FILE_NOT_FOUND;
}

DWORD WINAPI SplGetDriverUpdateStatus(LPCWSTR pDriverName, LPDWORD pdwStatus)
{
    if (pdwStatus) *pdwStatus = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI SplSetDriverUpdateStatus(LPCWSTR pDriverName, DWORD dwStatus)
{
    return ERROR_SUCCESS;
}

BOOL WINAPI SplGetLocalDevMode(HANDLE hPrinter, PDEVMODEW *ppDevMode)
{
    if (ppDevMode) *ppDevMode = NULL;
    return FALSE;
}

HRESULT WINAPI SplGetPrintClassObject(LPCWSTR pPrinter, REFIID riid, LPVOID *ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOINTERFACE;
}

HRESULT WINAPI SplGetPrintClassObject_4CSR(LPCWSTR pPrinter, REFIID riid, LPVOID *ppv)
{
    if (ppv) *ppv = NULL;
    return E_NOINTERFACE;
}

HRESULT WINAPI SplGetUserPropertyBag(HANDLE hPrinter, LPCWSTR pKey, DWORD dwFlags, PVOID *ppBag)
{
    if (ppBag) *ppBag = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI SplIsValidUserPropertyBag(PVOID pBag)
{
    return FALSE;
}

BOOL WINAPI SplIsCompatibleDriver(LPCWSTR pDriverName, LPCWSTR pInfPath, LPCWSTR pEnv, DWORD dwFlags)
{
    return FALSE;
}

BOOL WINAPI SplIsDriverInstalled(LPCWSTR pDriverName, DWORD dwVersion, LPCWSTR pEnv)
{
    return FALSE;
}

BOOL WINAPI SplIsLocalDriverAvailable(DWORD dwFlags, LPCWSTR pDriverName, LPCWSTR pEnv)
{
    return FALSE;
}

DWORD WINAPI SplNotifyServerStatus(DWORD dwStatus)
{
    return ERROR_SUCCESS;
}

HRESULT WINAPI SplPrintSupportOperation(HANDLE hPrinter, DWORD dwOp, PVOID pIn, DWORD cbIn, PVOID pOut, DWORD cbOut)
{
    return E_NOTIMPL;
}

HRESULT WINAPI SplRegeneratePrintDeviceCapabilities(HANDLE hPrinter, DWORD dwFlags)
{
    return S_OK;
}

HRESULT WINAPI SplReportJobProcessingProgress(HANDLE hPrinter, ULONG jobId, DWORD jobOperation, DWORD jobProgress)
{
    return S_OK;
}

DWORD WINAPI SplSetJobError(HANDLE hPrinter, DWORD JobId, DWORD dwError)
{
    return ERROR_SUCCESS;
}

/* ==================== IPP Printing APIs ==================== */

HRESULT WINAPI SplIppCreateJobOnPrinter(HANDLE hPrinter, LPCWSTR pJobName, LPCWSTR pDocFormat, DWORD dwFlags,
                                        PVOID pAttrs, LPDWORD pJobId, PVOID pResult)
{
    if (pJobId) *pJobId = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SplIppCreateJobOnPrinterWithAttributes(HANDLE hPrinter, LPCWSTR pJobName, LPCWSTR pDocFormat,
                                                      DWORD dwFlags, PVOID pAttrs, DWORD cAttrs,
                                                      PVOID pExtra, LPDWORD pJobId, PVOID pResult)
{
    if (pJobId) *pJobId = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SplIppGetJobAttributes(HANDLE hPrinter, DWORD JobId, PVOID pReqAttrs, DWORD cReqAttrs,
                                      PVOID *ppRespAttrs, LPDWORD pcRespAttrs)
{
    if (ppRespAttrs) *ppRespAttrs = NULL;
    if (pcRespAttrs) *pcRespAttrs = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SplIppGetPrinterAttributes(HANDLE hPrinter, PVOID pReqAttrs, DWORD cReqAttrs,
                                          PVOID *ppRespAttrs, LPDWORD pcRespAttrs)
{
    if (ppRespAttrs) *ppRespAttrs = NULL;
    if (pcRespAttrs) *pcRespAttrs = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI SplIppSetJobAttributes(HANDLE hPrinter, DWORD JobId, PVOID pAttrs, DWORD cAttrs,
                                      PVOID *ppResp, LPDWORD pcResp)
{
    return E_NOTIMPL;
}

HRESULT WINAPI SplIppSetPrinterAttributes(HANDLE hPrinter, PVOID pAttrs, DWORD cAttrs,
                                          PVOID *ppResp, LPDWORD pcResp)
{
    return E_NOTIMPL;
}
