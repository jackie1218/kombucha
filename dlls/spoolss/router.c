/*
 * Routing for Spooler-Service helper DLL
 *
 * Copyright 2006-2009 Detlef Riekenberg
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
#include <stdlib.h>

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

#define MAX_BACKEND 3
#define ROUTER_PRINTER_MAGIC 0x53504c52 /* 'SPLR' */

typedef struct {
    /* PRINTPROVIDOR functions */
    DWORD  (WINAPI *fpOpenPrinter)(LPWSTR, HANDLE *, LPPRINTER_DEFAULTSW);
    DWORD  (WINAPI *fpSetJob)(HANDLE, DWORD, DWORD, LPBYTE, DWORD);
    DWORD  (WINAPI *fpGetJob)(HANDLE, DWORD, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpEnumJobs)(HANDLE, DWORD, DWORD, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    HANDLE (WINAPI *fpAddPrinter)(LPWSTR, DWORD, LPBYTE);
    DWORD  (WINAPI *fpDeletePrinter)(HANDLE);
    DWORD  (WINAPI *fpSetPrinter)(HANDLE, DWORD, LPBYTE, DWORD);
    DWORD  (WINAPI *fpGetPrinter)(HANDLE, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpEnumPrinters)(DWORD, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpAddPrinterDriver)(LPWSTR, DWORD, LPBYTE);
    DWORD  (WINAPI *fpEnumPrinterDrivers)(LPWSTR, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpGetPrinterDriver)(HANDLE, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpGetPrinterDriverDirectory)(LPWSTR, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpDeletePrinterDriver)(LPWSTR, LPWSTR, LPWSTR);
    DWORD  (WINAPI *fpAddPrintProcessor)(LPWSTR, LPWSTR, LPWSTR, LPWSTR);
    DWORD  (WINAPI *fpEnumPrintProcessors)(LPWSTR, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpGetPrintProcessorDirectory)(LPWSTR, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpDeletePrintProcessor)(LPWSTR, LPWSTR, LPWSTR);
    DWORD  (WINAPI *fpEnumPrintProcessorDatatypes)(LPWSTR, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpStartDocPrinter)(HANDLE, DWORD, LPBYTE);
    DWORD  (WINAPI *fpStartPagePrinter)(HANDLE);
    DWORD  (WINAPI *fpWritePrinter)(HANDLE, LPVOID, DWORD, LPDWORD);
    DWORD  (WINAPI *fpEndPagePrinter)(HANDLE);
    DWORD  (WINAPI *fpAbortPrinter)(HANDLE);
    DWORD  (WINAPI *fpReadPrinter)(HANDLE, LPVOID, DWORD, LPDWORD);
    DWORD  (WINAPI *fpEndDocPrinter)(HANDLE);
    DWORD  (WINAPI *fpAddJob)(HANDLE, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpScheduleJob)(HANDLE, DWORD);
    DWORD  (WINAPI *fpGetPrinterData)(HANDLE, LPWSTR, LPDWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpSetPrinterData)(HANDLE, LPWSTR, DWORD, LPBYTE, DWORD);
    DWORD  (WINAPI *fpWaitForPrinterChange)(HANDLE, DWORD);
    DWORD  (WINAPI *fpClosePrinter)(HANDLE);
    DWORD  (WINAPI *fpAddForm)(HANDLE, DWORD, LPBYTE);
    DWORD  (WINAPI *fpDeleteForm)(HANDLE, LPWSTR);
    DWORD  (WINAPI *fpGetForm)(HANDLE, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpSetForm)(HANDLE, LPWSTR, DWORD, LPBYTE);
    DWORD  (WINAPI *fpEnumForms)(HANDLE, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpEnumMonitors)(LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpEnumPorts)(LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpAddPort)(LPWSTR, HWND, LPWSTR);
    DWORD  (WINAPI *fpConfigurePort)(LPWSTR, HWND, LPWSTR);
    DWORD  (WINAPI *fpDeletePort)(LPWSTR, HWND, LPWSTR);
    HANDLE (WINAPI *fpCreatePrinterIC)(HANDLE, LPDEVMODEW);
    DWORD  (WINAPI *fpPlayGdiScriptOnPrinterIC)(HANDLE, LPBYTE, DWORD, LPBYTE, DWORD, DWORD);
    DWORD  (WINAPI *fpDeletePrinterIC)(HANDLE);
    DWORD  (WINAPI *fpAddPrinterConnection)(LPWSTR);
    DWORD  (WINAPI *fpDeletePrinterConnection)(LPWSTR);
    DWORD  (WINAPI *fpPrinterMessageBox)(HANDLE, DWORD, HWND, LPWSTR, LPWSTR, DWORD);
    DWORD  (WINAPI *fpAddMonitor)(LPWSTR, DWORD, LPBYTE);
    DWORD  (WINAPI *fpDeleteMonitor)(LPWSTR, LPWSTR, LPWSTR);
    DWORD  (WINAPI *fpResetPrinter)(HANDLE, LPPRINTER_DEFAULTSW);
    DWORD  (WINAPI *fpGetPrinterDriverEx)(HANDLE, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, DWORD, DWORD, PDWORD, PDWORD);
    HANDLE (WINAPI *fpFindFirstPrinterChangeNotification)(HANDLE, DWORD, DWORD, LPVOID);
    DWORD  (WINAPI *fpFindClosePrinterChangeNotification)(HANDLE);
    DWORD  (WINAPI *fpAddPortEx)(LPWSTR, DWORD, LPBYTE, LPWSTR);
    DWORD  (WINAPI *fpShutDown)(LPVOID);
    DWORD  (WINAPI *fpRefreshPrinterChangeNotification)(HANDLE, DWORD, PVOID, PVOID);
    DWORD  (WINAPI *fpOpenPrinterEx)(LPWSTR, LPHANDLE, LPPRINTER_DEFAULTSW, LPBYTE, DWORD);
    HANDLE (WINAPI *fpAddPrinterEx)(LPWSTR, DWORD, LPBYTE, LPBYTE, DWORD);
    DWORD  (WINAPI *fpSetPort)(LPWSTR, LPWSTR, DWORD, LPBYTE);
    DWORD  (WINAPI *fpEnumPrinterData)(HANDLE, DWORD, LPWSTR, DWORD, LPDWORD, LPDWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpDeletePrinterData)(HANDLE, LPWSTR);
    DWORD  (WINAPI *fpClusterSplOpen)(LPCWSTR, LPCWSTR, PHANDLE, LPCWSTR, LPCWSTR);
    DWORD  (WINAPI *fpClusterSplClose)(HANDLE);
    DWORD  (WINAPI *fpClusterSplIsAlive)(HANDLE);
    DWORD  (WINAPI *fpSetPrinterDataEx)(HANDLE, LPCWSTR, LPCWSTR, DWORD, LPBYTE, DWORD);
    DWORD  (WINAPI *fpGetPrinterDataEx)(HANDLE, LPCWSTR, LPCWSTR, LPDWORD, LPBYTE, DWORD, LPDWORD);
    DWORD  (WINAPI *fpEnumPrinterDataEx)(HANDLE, LPCWSTR, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpEnumPrinterKey)(HANDLE, LPCWSTR, LPWSTR, DWORD, LPDWORD);
    DWORD  (WINAPI *fpDeletePrinterDataEx)(HANDLE, LPCWSTR, LPCWSTR);
    DWORD  (WINAPI *fpDeletePrinterKey)(HANDLE hPrinter, LPCWSTR pKeyName);
    DWORD  (WINAPI *fpSeekPrinter)(HANDLE, LARGE_INTEGER, PLARGE_INTEGER, DWORD, BOOL);
    DWORD  (WINAPI *fpDeletePrinterDriverEx)(LPWSTR, LPWSTR, LPWSTR, DWORD, DWORD);
    DWORD  (WINAPI *fpAddPerMachineConnection)(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR);
    DWORD  (WINAPI *fpDeletePerMachineConnection)(LPCWSTR, LPCWSTR);
    DWORD  (WINAPI *fpEnumPerMachineConnections)(LPCWSTR, LPBYTE, DWORD, LPDWORD, LPDWORD);
    DWORD  (WINAPI *fpXcvData)(HANDLE, LPCWSTR, PBYTE, DWORD, PBYTE, DWORD, PDWORD, PDWORD);
    DWORD  (WINAPI *fpAddPrinterDriverEx)(LPWSTR, DWORD, LPBYTE, DWORD);
    DWORD  (WINAPI *fpSplReadPrinter)(HANDLE, LPBYTE *, DWORD);
    DWORD  (WINAPI *fpDriverUnloadComplete)(LPWSTR);
    DWORD  (WINAPI *fpGetSpoolFileInfo)(HANDLE, LPWSTR *, LPHANDLE, HANDLE, HANDLE);
    DWORD  (WINAPI *fpCommitSpoolData)(HANDLE, DWORD);
    DWORD  (WINAPI *fpCloseSpoolFileHandle)(HANDLE);
    DWORD  (WINAPI *fpFlushPrinter)(HANDLE, LPBYTE, DWORD, LPDWORD, DWORD);
    DWORD  (WINAPI *fpSendRecvBidiData)(HANDLE, LPCWSTR, LPBIDI_REQUEST_CONTAINER, LPBIDI_RESPONSE_CONTAINER *);
    DWORD  (WINAPI *fpAddDriverCatalog)(HANDLE, DWORD, VOID *, DWORD);
    /* Private Data */
    HMODULE dll;
    LPWSTR  dllname;
    LPWSTR  name;
    LPWSTR  regroot;
    DWORD   index;
} backend_t;

typedef struct {
    DWORD      magic;
    backend_t *pb;
    HANDLE     hPrinter;
} router_printer_t;

static backend_t *backend[MAX_BACKEND];
static DWORD used_backends = 0;

static CRITICAL_SECTION backend_cs;
static CRITICAL_SECTION_DEBUG backend_cs_debug =
{
    0, 0, &backend_cs,
    { &backend_cs_debug.ProcessLocksList, &backend_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": backend_cs") }
};
static CRITICAL_SECTION backend_cs = { &backend_cs_debug, -1, 0, 0, 0, 0 };

static WCHAR localsplW[] = L"localspl.dll";

void backend_unload_all(void)
{
    EnterCriticalSection(&backend_cs);
    while (used_backends > 0)
    {
        used_backends--;
        if (backend[used_backends]->fpShutDown)
            backend[used_backends]->fpShutDown(NULL);
        FreeLibrary(backend[used_backends]->dll);
        free(backend[used_backends]->dllname);
        free(backend[used_backends]->name);
        free(backend[used_backends]->regroot);
        free(backend[used_backends]);
        backend[used_backends] = NULL;
    }
    LeaveCriticalSection(&backend_cs);
}

static backend_t *backend_load(LPWSTR dllname, LPWSTR name, LPWSTR regroot)
{
    BOOL (WINAPI *pInitializePrintProvidor)(LPPRINTPROVIDOR, DWORD, LPWSTR);
    DWORD id;
    DWORD res;

    TRACE("(%s, %s, %s)\n", debugstr_w(dllname), debugstr_w(name), debugstr_w(regroot));

    EnterCriticalSection(&backend_cs);
    id = used_backends;
    if (id >= MAX_BACKEND)
    {
        LeaveCriticalSection(&backend_cs);
        return NULL;
    }

    backend[id] = calloc(1, sizeof(backend_t));
    if (!backend[id])
    {
        LeaveCriticalSection(&backend_cs);
        return NULL;
    }

    backend[id]->dllname = dllname ? wcsdup(dllname) : NULL;
    backend[id]->name = name ? wcsdup(name) : NULL;
    backend[id]->regroot = regroot ? wcsdup(regroot) : NULL;

    backend[id]->dll = LoadLibraryW(dllname);
    if (backend[id]->dll)
    {
        pInitializePrintProvidor = (void *)GetProcAddress(backend[id]->dll, "InitializePrintProvidor");
        if (pInitializePrintProvidor)
        {
            res = pInitializePrintProvidor((PRINTPROVIDOR *)backend[id], sizeof(PRINTPROVIDOR), regroot);
            if (res)
            {
                used_backends++;
                backend[id]->index = used_backends;
                LeaveCriticalSection(&backend_cs);
                TRACE("--> backend #%ld: %p (%s)\n", id, backend[id], debugstr_w(dllname));
                return backend[id];
            }
        }
        FreeLibrary(backend[id]->dll);
    }
    free(backend[id]->dllname);
    free(backend[id]->name);
    free(backend[id]->regroot);
    free(backend[id]);
    backend[id] = NULL;
    LeaveCriticalSection(&backend_cs);
    WARN("failed to init %s: %lu\n", debugstr_w(dllname), GetLastError());
    return NULL;
}

BOOL backend_load_all(void)
{
    static BOOL failed = FALSE;

    EnterCriticalSection(&backend_cs);
    if (!failed && (used_backends == 0))
    {
        backend_load(localsplW, NULL, NULL);
        failed = (used_backends == 0);
    }
    LeaveCriticalSection(&backend_cs);
    TRACE("-> %d\n", !failed);
    return !failed;
}

static backend_t *backend_first(LPCWSTR name)
{
    EnterCriticalSection(&backend_cs);
    if (used_backends || backend_load_all())
    {
        if (!name || !name[0])
        {
            LeaveCriticalSection(&backend_cs);
            return backend[0];
        }
    }
    FIXME("server %s not supported in %ld backends\n", debugstr_w(name), used_backends);
    LeaveCriticalSection(&backend_cs);
    return NULL;
}

static router_printer_t *unwrap_printer(HANDLE hPrinter)
{
    router_printer_t *rp = hPrinter;
    if (!rp || rp == INVALID_HANDLE_VALUE || rp->magic != ROUTER_PRINTER_MAGIC || !rp->pb)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }
    return rp;
}

static HANDLE wrap_printer(backend_t *pb, HANDLE hBackend)
{
    router_printer_t *rp = DllAllocSplMem(sizeof(*rp));
    if (!rp)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
    rp->magic = ROUTER_PRINTER_MAGIC;
    rp->pb = pb;
    rp->hPrinter = hBackend;
    return rp;
}

/* ==================== Printer Open / Close / CRUD ==================== */

BOOL WINAPI OpenPrinterW(LPWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault)
{
    backend_t *pb;
    HANDLE hBackend = NULL;
    DWORD res = ROUTER_UNKNOWN;

    TRACE("(%s, %p, %p)\n", debugstr_w(pPrinterName), phPrinter, pDefault);
    if (!phPrinter)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *phPrinter = NULL;

    pb = backend_first(NULL);
    if (pb && pb->fpOpenPrinter)
        res = pb->fpOpenPrinter(pPrinterName, &hBackend, pDefault);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    if (res != ROUTER_SUCCESS)
        return FALSE;

    *phPrinter = wrap_printer(pb, hBackend);
    return *phPrinter != NULL;
}

BOOL WINAPI OpenPrinterExW(LPWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault,
                           LPBYTE pClientInfo, DWORD Level)
{
    backend_t *pb;
    HANDLE hBackend = NULL;
    DWORD res = ROUTER_UNKNOWN;

    TRACE("(%s, %p, %p, %p, %lu)\n", debugstr_w(pPrinterName), phPrinter, pDefault, pClientInfo, Level);
    if (!phPrinter)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *phPrinter = NULL;

    pb = backend_first(NULL);
    if (pb && pb->fpOpenPrinterEx)
        res = pb->fpOpenPrinterEx(pPrinterName, &hBackend, pDefault, pClientInfo, Level);
    else if (pb && pb->fpOpenPrinter)
        res = pb->fpOpenPrinter(pPrinterName, &hBackend, pDefault);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    if (res != ROUTER_SUCCESS)
        return FALSE;

    *phPrinter = wrap_printer(pb, hBackend);
    return *phPrinter != NULL;
}

BOOL WINAPI OpenPrinter2W(LPWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault,
                          PPRINTER_OPTIONSW pOptions)
{
    return OpenPrinterW(pPrinterName, phPrinter, pDefault);
}

BOOL WINAPI OpenPrinterPortW(LPWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault)
{
    return OpenPrinterW(pPrinterName, phPrinter, pDefault);
}

BOOL WINAPI OpenPrinterPort2W(LPCWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault,
                              PPRINTER_OPTIONSW pOptions)
{
    return OpenPrinterW((LPWSTR)pPrinterName, phPrinter, pDefault);
}

BOOL WINAPI OpenPrinterPortWithClientInfo(LPWSTR pPrinterName, LPHANDLE phPrinter, LPPRINTER_DEFAULTSW pDefault,
                                          LPBYTE pClientInfo, DWORD Level, DWORD dwFlags)
{
    return OpenPrinterExW(pPrinterName, phPrinter, pDefault, pClientInfo, Level);
}

BOOL WINAPI ClosePrinter(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    BOOL ret = TRUE;

    TRACE("(%p)\n", hPrinter);
    if (!rp) return FALSE;

    if (rp->pb->fpClosePrinter)
        ret = (rp->pb->fpClosePrinter(rp->hPrinter) == ROUTER_SUCCESS);
    rp->magic = 0;
    DllFreeSplMem((LPBYTE)rp);
    return ret;
}

BOOL WINAPI ResetPrinterW(HANDLE hPrinter, LPPRINTER_DEFAULTSW pDefault)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpResetPrinter)
        return rp->pb->fpResetPrinter(rp->hPrinter, pDefault) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

HANDLE WINAPI AddPrinterW(LPWSTR pName, DWORD Level, LPBYTE pPrinter)
{
    backend_t *pb = backend_first(pName);
    HANDLE hBackend;

    if (!pb || !pb->fpAddPrinter)
    {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return NULL;
    }
    hBackend = pb->fpAddPrinter(pName, Level, pPrinter);
    return hBackend ? wrap_printer(pb, hBackend) : NULL;
}

HANDLE WINAPI AddPrinterExW(LPWSTR pName, DWORD Level, LPBYTE pPrinter, LPBYTE pClientInfo, DWORD ClientInfoLevel)
{
    backend_t *pb = backend_first(pName);
    HANDLE hBackend;

    if (!pb)
    {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return NULL;
    }
    if (pb->fpAddPrinterEx)
        hBackend = pb->fpAddPrinterEx(pName, Level, pPrinter, pClientInfo, ClientInfoLevel);
    else if (pb->fpAddPrinter)
        hBackend = pb->fpAddPrinter(pName, Level, pPrinter);
    else
    {
        SetLastError(ERROR_PROC_NOT_FOUND);
        return NULL;
    }
    return hBackend ? wrap_printer(pb, hBackend) : NULL;
}

BOOL WINAPI DeletePrinter(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpDeletePrinter)
        return rp->pb->fpDeletePrinter(rp->hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI GetPrinterW(HANDLE hPrinter, DWORD Level, LPBYTE pPrinter, DWORD cbBuf, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpGetPrinter)
        return rp->pb->fpGetPrinter(rp->hPrinter, Level, pPrinter, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetPrinterW(HANDLE hPrinter, DWORD Level, LPBYTE pPrinter, DWORD Command)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpSetPrinter)
        return rp->pb->fpSetPrinter(rp->hPrinter, Level, pPrinter, Command) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumPrintersW(DWORD Flags, LPWSTR Name, DWORD Level, LPBYTE pPrinterEnum, DWORD cbBuf,
                          LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb;
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    pb = backend_first(Name);
    if (pb && pb->fpEnumPrinters)
        return pb->fpEnumPrinters(Flags, Name, Level, pPrinterEnum, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

/* ==================== Document & I/O ==================== */

DWORD WINAPI StartDocPrinterW(HANDLE hPrinter, DWORD Level, LPBYTE pDocInfo)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return 0;
    if (rp->pb->fpStartDocPrinter)
        return rp->pb->fpStartDocPrinter(rp->hPrinter, Level, pDocInfo);
    SetLastError(ERROR_PROC_NOT_FOUND);
    return 0;
}

BOOL WINAPI EndDocPrinter(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpEndDocPrinter)
        return rp->pb->fpEndDocPrinter(rp->hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI StartPagePrinter(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpStartPagePrinter)
        return rp->pb->fpStartPagePrinter(rp->hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EndPagePrinter(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpEndPagePrinter)
        return rp->pb->fpEndPagePrinter(rp->hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AbortPrinter(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpAbortPrinter)
        return rp->pb->fpAbortPrinter(rp->hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WritePrinter(HANDLE hPrinter, LPVOID pBuf, DWORD cbBuf, LPDWORD pcWritten)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpWritePrinter)
        return rp->pb->fpWritePrinter(rp->hPrinter, pBuf, cbBuf, pcWritten) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI ReadPrinter(HANDLE hPrinter, LPVOID pBuf, DWORD cbBuf, LPDWORD pNoBytesRead)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpReadPrinter)
        return rp->pb->fpReadPrinter(rp->hPrinter, pBuf, cbBuf, pNoBytesRead) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI FlushPrinter(HANDLE hPrinter, LPBYTE pBuf, DWORD cbBuf, LPDWORD pcWritten, DWORD cSleep)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpFlushPrinter)
        return rp->pb->fpFlushPrinter(rp->hPrinter, pBuf, cbBuf, pcWritten, cSleep) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SeekPrinter(HANDLE hPrinter, LARGE_INTEGER liDistanceToMove, PLARGE_INTEGER pliNewPointer,
                        DWORD dwMoveMethod, BOOL bWrite)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpSeekPrinter)
        return rp->pb->fpSeekPrinter(rp->hPrinter, liDistanceToMove, pliNewPointer, dwMoveMethod, bWrite) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SplReadPrinter(HANDLE hPrinter, LPBYTE *pBuf, DWORD cbBuf)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpSplReadPrinter)
        return rp->pb->fpSplReadPrinter(rp->hPrinter, pBuf, cbBuf) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

/* ==================== Jobs ==================== */

BOOL WINAPI AddJobW(HANDLE hPrinter, DWORD Level, LPBYTE pData, DWORD cbBuf, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpAddJob)
        return rp->pb->fpAddJob(rp->hPrinter, Level, pData, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI GetJobW(HANDLE hPrinter, DWORD JobId, DWORD Level, LPBYTE pJob, DWORD cbBuf, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpGetJob)
        return rp->pb->fpGetJob(rp->hPrinter, JobId, Level, pJob, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetJobW(HANDLE hPrinter, DWORD JobId, DWORD Level, LPBYTE pJob, DWORD Command)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpSetJob)
        return rp->pb->fpSetJob(rp->hPrinter, JobId, Level, pJob, Command) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumJobsW(HANDLE hPrinter, DWORD FirstJob, DWORD NoJobs, DWORD Level, LPBYTE pJob,
                      DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpEnumJobs)
        return rp->pb->fpEnumJobs(rp->hPrinter, FirstJob, NoJobs, Level, pJob, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI ScheduleJob(HANDLE hPrinter, DWORD JobId)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpScheduleJob)
        return rp->pb->fpScheduleJob(rp->hPrinter, JobId) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

/* ==================== Forms ==================== */

BOOL WINAPI AddFormW(HANDLE hPrinter, DWORD Level, LPBYTE pForm)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpAddForm)
        return rp->pb->fpAddForm(rp->hPrinter, Level, pForm) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeleteFormW(HANDLE hPrinter, LPWSTR pFormName)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpDeleteForm)
        return rp->pb->fpDeleteForm(rp->hPrinter, pFormName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI GetFormW(HANDLE hPrinter, LPWSTR pFormName, DWORD Level, LPBYTE pForm, DWORD cbBuf, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpGetForm)
        return rp->pb->fpGetForm(rp->hPrinter, pFormName, Level, pForm, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetFormW(HANDLE hPrinter, LPWSTR pFormName, DWORD Level, LPBYTE pForm)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpSetForm)
        return rp->pb->fpSetForm(rp->hPrinter, pFormName, Level, pForm) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumFormsW(HANDLE hPrinter, DWORD Level, LPBYTE pForm, DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpEnumForms)
        return rp->pb->fpEnumForms(rp->hPrinter, Level, pForm, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

/* ==================== Monitors & Ports ==================== */

BOOL WINAPI AddMonitorW(LPWSTR pName, DWORD Level, LPBYTE pMonitors)
{
    backend_t *pb;
    DWORD res = ROUTER_UNKNOWN;

    TRACE("(%s, %ld, %p)\n", debugstr_w(pName), Level, pMonitors);

    if (Level != 2)
    {
        SetLastError(ERROR_INVALID_LEVEL);
        return FALSE;
    }

    pb = backend_first(pName);
    if (pb && pb->fpAddMonitor)
        res = pb->fpAddMonitor(pName, Level, pMonitors);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    return (res == ROUTER_SUCCESS);
}

BOOL WINAPI DeleteMonitorW(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pMonitorName)
{
    backend_t *pb;
    DWORD res = ROUTER_UNKNOWN;

    TRACE("(%s, %s, %s)\n", debugstr_w(pName), debugstr_w(pEnvironment), debugstr_w(pMonitorName));

    pb = backend_first(pName);
    if (pb && pb->fpDeleteMonitor)
        res = pb->fpDeleteMonitor(pName, pEnvironment, pMonitorName);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    return (res == ROUTER_SUCCESS);
}

BOOL WINAPI EnumMonitorsW(LPWSTR pName, DWORD Level, LPBYTE pMonitors, DWORD cbBuf,
                          LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb;
    DWORD res = ROUTER_UNKNOWN;

    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;

    pb = backend_first(pName);
    if (pb && pb->fpEnumMonitors)
        res = pb->fpEnumMonitors(pName, Level, pMonitors, cbBuf, pcbNeeded, pcReturned);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    return (res == ROUTER_SUCCESS);
}

BOOL WINAPI EnumPortsW(LPWSTR pName, DWORD Level, LPBYTE pPorts, DWORD cbBuf,
                       LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb;
    DWORD res = ROUTER_UNKNOWN;

    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;

    pb = backend_first(pName);
    if (pb && pb->fpEnumPorts)
        res = pb->fpEnumPorts(pName, Level, pPorts, cbBuf, pcbNeeded, pcReturned);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    return (res == ROUTER_SUCCESS);
}

BOOL WINAPI AddPortW(LPWSTR pName, HWND hWnd, LPWSTR pMonitorName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpAddPort)
        return pb->fpAddPort(pName, hWnd, pMonitorName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AddPortExW(LPWSTR pName, DWORD Level, LPBYTE lpBuffer, LPWSTR lpMonitorName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpAddPortEx)
        return pb->fpAddPortEx(pName, Level, lpBuffer, lpMonitorName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI ConfigurePortW(LPWSTR pName, HWND hWnd, LPWSTR pPortName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpConfigurePort)
        return pb->fpConfigurePort(pName, hWnd, pPortName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeletePortW(LPWSTR pName, HWND hWnd, LPWSTR pPortName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpDeletePort)
        return pb->fpDeletePort(pName, hWnd, pPortName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SetPortW(LPWSTR pName, LPWSTR pPortName, DWORD dwLevel, LPBYTE pPortInfo)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpSetPort)
        return pb->fpSetPort(pName, pPortName, dwLevel, pPortInfo) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI XcvDataW(HANDLE hXcv, LPCWSTR pszDataName, PBYTE pInputData, DWORD cbInputData,
                     PBYTE pOutputData, DWORD cbOutputData, PDWORD pcbOutputNeeded, PDWORD pdwStatus)
{
    router_printer_t *rp = unwrap_printer(hXcv);
    if (!rp) return FALSE;
    if (rp->pb->fpXcvData)
        return rp->pb->fpXcvData(rp->hPrinter, pszDataName, pInputData, cbInputData,
                                 pOutputData, cbOutputData, pcbOutputNeeded, pdwStatus) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

/* ==================== Drivers, Print Processors & Providers ==================== */

BOOL WINAPI AddPrinterDriverW(LPWSTR pName, DWORD Level, LPBYTE pDriverInfo)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpAddPrinterDriver)
        return pb->fpAddPrinterDriver(pName, Level, pDriverInfo) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AddPrinterDriverExW(LPWSTR pName, DWORD level, LPBYTE pDriverInfo, DWORD dwFileCopyFlags)
{
    backend_t *pb;
    DWORD res = ROUTER_UNKNOWN;

    if (!pDriverInfo)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    pb = backend_first(pName);
    if (pb && pb->fpAddPrinterDriverEx)
        res = pb->fpAddPrinterDriverEx(pName, level, pDriverInfo, dwFileCopyFlags);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    return (res == ROUTER_SUCCESS);
}

BOOL WINAPI DeletePrinterDriverW(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pDriverName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpDeletePrinterDriver)
        return pb->fpDeletePrinterDriver(pName, pEnvironment, pDriverName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeletePrinterDriverExW(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pDriverName,
                                   DWORD dwDeleteFlag, DWORD dwVersionFlag)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpDeletePrinterDriverEx)
        return pb->fpDeletePrinterDriverEx(pName, pEnvironment, pDriverName, dwDeleteFlag, dwVersionFlag) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumPrinterDriversW(LPWSTR pName, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb = backend_first(pName);
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (pb && pb->fpEnumPrinterDrivers)
        return pb->fpEnumPrinterDrivers(pName, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI GetPrinterDriverW(HANDLE hPrinter, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                              DWORD cbBuf, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpGetPrinterDriver)
        return rp->pb->fpGetPrinterDriver(rp->hPrinter, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI OldGetPrinterDriverW(HANDLE hPrinter, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                 DWORD cbBuf, LPDWORD pcbNeeded)
{
    return GetPrinterDriverW(hPrinter, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded);
}

BOOL WINAPI GetPrinterDriverExW(HANDLE hPrinter, LPWSTR pEnvironment, DWORD Level, LPBYTE pDriverInfo,
                                DWORD cbBuf, LPDWORD pcbNeeded, DWORD dwClientMajorVersion,
                                DWORD dwClientMinorVersion, PDWORD pdwServerMajorVersion,
                                PDWORD pdwServerMinorVersion)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpGetPrinterDriverEx)
        return rp->pb->fpGetPrinterDriverEx(rp->hPrinter, pEnvironment, Level, pDriverInfo, cbBuf, pcbNeeded,
                                            dwClientMajorVersion, dwClientMinorVersion,
                                            pdwServerMajorVersion, pdwServerMinorVersion) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI GetPrinterDriverDirectoryW(LPWSTR pName, LPWSTR pEnvironment, DWORD Level,
                                       LPBYTE pDriverDirectory, DWORD cbBuf, LPDWORD pcbNeeded)
{
    backend_t *pb;
    DWORD res = ROUTER_UNKNOWN;

    if (pcbNeeded) *pcbNeeded = 0;

    pb = backend_first(pName);
    if (pb && pb->fpGetPrinterDriverDirectory)
        res = pb->fpGetPrinterDriverDirectory(pName, pEnvironment, Level, pDriverDirectory, cbBuf, pcbNeeded);
    else
        SetLastError(ERROR_PROC_NOT_FOUND);

    return (res == ROUTER_SUCCESS);
}

BOOL WINAPI AddPrintProcessorW(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pPathName, LPWSTR pPrintProcessorName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpAddPrintProcessor)
        return pb->fpAddPrintProcessor(pName, pEnvironment, pPathName, pPrintProcessorName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeletePrintProcessorW(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pPrintProcessorName)
{
    backend_t *pb = backend_first(pName);
    if (pb && pb->fpDeletePrintProcessor)
        return pb->fpDeletePrintProcessor(pName, pEnvironment, pPrintProcessorName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumPrintProcessorsW(LPWSTR pName, LPWSTR pEnvironment, DWORD Level, LPBYTE pPrintProcessorInfo,
                                 DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb = backend_first(pName);
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (pb && pb->fpEnumPrintProcessors)
        return pb->fpEnumPrintProcessors(pName, pEnvironment, Level, pPrintProcessorInfo, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI GetPrintProcessorDirectoryW(LPWSTR pName, LPWSTR pEnvironment, DWORD Level,
                                        LPBYTE pPrintProcessorInfo, DWORD cbBuf, LPDWORD pcbNeeded)
{
    backend_t *pb = backend_first(pName);
    if (pcbNeeded) *pcbNeeded = 0;
    if (pb && pb->fpGetPrintProcessorDirectory)
        return pb->fpGetPrintProcessorDirectory(pName, pEnvironment, Level, pPrintProcessorInfo, cbBuf, pcbNeeded) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumPrintProcessorDatatypesW(LPWSTR pName, LPWSTR pPrintProcessorName, DWORD Level,
                                         LPBYTE pDatatypes, DWORD cbBuf, LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb = backend_first(pName);
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (pb && pb->fpEnumPrintProcessorDatatypes)
        return pb->fpEnumPrintProcessorDatatypes(pName, pPrintProcessorName, Level, pDatatypes, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AddPrintProvidorW(LPWSTR pName, DWORD Level, LPBYTE pProvidorInfo)
{
    FIXME("(%s, %lu, %p) stub\n", debugstr_w(pName), Level, pProvidorInfo);
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI DeletePrintProvidorW(LPWSTR pName, LPWSTR pEnvironment, LPWSTR pPrintProvidorName)
{
    FIXME("(%s, %s, %s) stub\n", debugstr_w(pName), debugstr_w(pEnvironment), debugstr_w(pPrintProvidorName));
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/* ==================== Connections ==================== */

BOOL WINAPI AddPrinterConnectionW(LPWSTR pName)
{
    backend_t *pb = backend_first(NULL);
    if (pb && pb->fpAddPrinterConnection)
        return pb->fpAddPrinterConnection(pName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeletePrinterConnectionW(LPWSTR pName)
{
    backend_t *pb = backend_first(NULL);
    if (pb && pb->fpDeletePrinterConnection)
        return pb->fpDeletePrinterConnection(pName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI AddPerMachineConnectionW(LPCWSTR pServer, LPCWSTR pPrinterName, LPCWSTR pPrintServer, LPCWSTR pProvider)
{
    backend_t *pb = backend_first(pServer);
    if (pb && pb->fpAddPerMachineConnection)
        return pb->fpAddPerMachineConnection(pServer, pPrinterName, pPrintServer, pProvider) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeletePerMachineConnectionW(LPCWSTR pServer, LPCWSTR pPrinterName)
{
    backend_t *pb = backend_first(pServer);
    if (pb && pb->fpDeletePerMachineConnection)
        return pb->fpDeletePerMachineConnection(pServer, pPrinterName) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI EnumPerMachineConnectionsW(LPCWSTR pServer, LPBYTE pPrinterEnum, DWORD cbBuf,
                                       LPDWORD pcbNeeded, LPDWORD pcReturned)
{
    backend_t *pb = backend_first(pServer);
    if (pcbNeeded) *pcbNeeded = 0;
    if (pcReturned) *pcReturned = 0;
    if (pb && pb->fpEnumPerMachineConnections)
        return pb->fpEnumPerMachineConnections(pServer, pPrinterEnum, cbBuf, pcbNeeded, pcReturned) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

/* ==================== Printer Data & Registry Keys ==================== */

DWORD WINAPI GetPrinterDataW(HANDLE hPrinter, LPWSTR pValueName, LPDWORD pType, LPBYTE pData,
                             DWORD nSize, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpGetPrinterData)
        return rp->pb->fpGetPrinterData(rp->hPrinter, pValueName, pType, pData, nSize, pcbNeeded);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI SetPrinterDataW(HANDLE hPrinter, LPWSTR pValueName, DWORD Type, LPBYTE pData, DWORD cbData)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpSetPrinterData)
        return rp->pb->fpSetPrinterData(rp->hPrinter, pValueName, Type, pData, cbData);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI EnumPrinterDataW(HANDLE hPrinter, DWORD dwIndex, LPWSTR pValueName, DWORD cbValueName,
                              LPDWORD pcbValueName, LPDWORD pType, LPBYTE pData, DWORD cbData, LPDWORD pcbData)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpEnumPrinterData)
        return rp->pb->fpEnumPrinterData(rp->hPrinter, dwIndex, pValueName, cbValueName, pcbValueName,
                                         pType, pData, cbData, pcbData);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DeletePrinterDataW(HANDLE hPrinter, LPWSTR pValueName)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpDeletePrinterData)
        return rp->pb->fpDeletePrinterData(rp->hPrinter, pValueName);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI GetPrinterDataExW(HANDLE hPrinter, LPCWSTR pKeyName, LPCWSTR pValueName, LPDWORD pType,
                               LPBYTE pData, DWORD nSize, LPDWORD pcbNeeded)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpGetPrinterDataEx)
        return rp->pb->fpGetPrinterDataEx(rp->hPrinter, pKeyName, pValueName, pType, pData, nSize, pcbNeeded);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI SetPrinterDataExW(HANDLE hPrinter, LPCWSTR pKeyName, LPCWSTR pValueName, DWORD Type,
                               LPBYTE pData, DWORD cbData)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpSetPrinterDataEx)
        return rp->pb->fpSetPrinterDataEx(rp->hPrinter, pKeyName, pValueName, Type, pData, cbData);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI EnumPrinterDataExW(HANDLE hPrinter, LPCWSTR pKeyName, LPBYTE pEnumValues, DWORD cbEnumValues,
                                LPDWORD pcbEnumValues, LPDWORD pnEnumValues)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpEnumPrinterDataEx)
        return rp->pb->fpEnumPrinterDataEx(rp->hPrinter, pKeyName, pEnumValues, cbEnumValues, pcbEnumValues, pnEnumValues);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DeletePrinterDataExW(HANDLE hPrinter, LPCWSTR pKeyName, LPCWSTR pValueName)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpDeletePrinterDataEx)
        return rp->pb->fpDeletePrinterDataEx(rp->hPrinter, pKeyName, pValueName);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI EnumPrinterKeyW(HANDLE hPrinter, LPCWSTR pKeyName, LPWSTR pSubkey, DWORD cbSubkey, LPDWORD pcbSubkey)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpEnumPrinterKey)
        return rp->pb->fpEnumPrinterKey(rp->hPrinter, pKeyName, pSubkey, cbSubkey, pcbSubkey);
    return ERROR_PROC_NOT_FOUND;
}

DWORD WINAPI DeletePrinterKeyW(HANDLE hPrinter, LPCWSTR pKeyName)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpDeletePrinterKey)
        return rp->pb->fpDeletePrinterKey(rp->hPrinter, pKeyName);
    return ERROR_PROC_NOT_FOUND;
}

/* ==================== Misc Provider Operations ==================== */

HANDLE WINAPI CreatePrinterIC(HANDLE hPrinter, LPDEVMODEW pDevMode)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return NULL;
    if (rp->pb->fpCreatePrinterIC)
        return rp->pb->fpCreatePrinterIC(rp->hPrinter, pDevMode);
    SetLastError(ERROR_PROC_NOT_FOUND);
    return NULL;
}

BOOL WINAPI PlayGdiScriptOnPrinterIC(HANDLE hPrinterIC, LPBYTE pIn, DWORD cIn, LPBYTE pOut, DWORD cOut, DWORD ul)
{
    backend_t *pb = backend_first(NULL);
    if (pb && pb->fpPlayGdiScriptOnPrinterIC)
        return pb->fpPlayGdiScriptOnPrinterIC(hPrinterIC, pIn, cIn, pOut, cOut, ul) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI DeletePrinterIC(HANDLE hPrinterIC)
{
    backend_t *pb = backend_first(NULL);
    if (pb && pb->fpDeletePrinterIC)
        return pb->fpDeletePrinterIC(hPrinterIC) == ROUTER_SUCCESS;
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

DWORD WINAPI PrinterMessageBoxW(HANDLE hPrinter, DWORD Error, HWND hWnd, LPWSTR pText, LPWSTR pCaption, DWORD dwType)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return 0;
    if (rp->pb->fpPrinterMessageBox)
        return rp->pb->fpPrinterMessageBox(rp->hPrinter, Error, hWnd, pText, pCaption, dwType);
    return 0;
}

DWORD WINAPI WaitForPrinterChange(HANDLE hPrinter, DWORD Flags)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return 0;
    if (rp->pb->fpWaitForPrinterChange)
        return rp->pb->fpWaitForPrinterChange(rp->hPrinter, Flags);
    SetLastError(ERROR_PROC_NOT_FOUND);
    return 0;
}

DWORD WINAPI SendRecvBidiData(HANDLE hPrinter, LPCWSTR pAction, LPBIDI_REQUEST_CONTAINER pReqData,
                              LPBIDI_RESPONSE_CONTAINER *ppResData)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return ERROR_INVALID_HANDLE;
    if (rp->pb->fpSendRecvBidiData)
        return rp->pb->fpSendRecvBidiData(rp->hPrinter, pAction, pReqData, ppResData);
    return ERROR_NOT_SUPPORTED;
}

BOOL WINAPI SplGetSpoolFileInfo(HANDLE hPrinter, LPWSTR *pSpoolDir, LPHANDLE phFile,
                                HANDLE hSpoolerProcess, HANDLE hAppProcess)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpGetSpoolFileInfo)
        return rp->pb->fpGetSpoolFileInfo(rp->hPrinter, pSpoolDir, phFile, hSpoolerProcess, hAppProcess) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplCommitSpoolData(HANDLE hPrinter, DWORD cbCommit)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpCommitSpoolData)
        return rp->pb->fpCommitSpoolData(rp->hPrinter, cbCommit) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplCloseSpoolFileHandle(HANDLE hPrinter)
{
    router_printer_t *rp = unwrap_printer(hPrinter);
    if (!rp) return FALSE;
    if (rp->pb->fpCloseSpoolFileHandle)
        return rp->pb->fpCloseSpoolFileHandle(rp->hPrinter) == ROUTER_SUCCESS;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI SplDriverUnloadComplete(LPWSTR pDriverFile)
{
    backend_t *pb = backend_first(NULL);
    if (pb && pb->fpDriverUnloadComplete)
        return pb->fpDriverUnloadComplete(pDriverFile) == ROUTER_SUCCESS;
    return TRUE;
}

BOOL WINAPI ClusterSplOpen(LPCWSTR pszServer, LPCWSTR pszResource, PHANDLE phSpooler,
                           LPCWSTR pszName, LPCWSTR pszAddress)
{
    if (phSpooler) *phSpooler = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

BOOL WINAPI ClusterSplClose(HANDLE hSpooler)
{
    return TRUE;
}

BOOL WINAPI ClusterSplIsAlive(HANDLE hSpooler)
{
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}
