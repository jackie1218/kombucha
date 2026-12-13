/*
 * Implementation of the Spooler-Service helper DLL
 *
 * Copyright 2006 Detlef Riekenberg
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
#include <stdio.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "sddl.h"

#include "wingdi.h"
#include "winspool.h"
#include "ddk/winsplp.h"
#include "spoolss.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(spoolss);

static HMODULE hwinspool;
static BOOL spooler_initialized = FALSE;
static DWORD spooler_tls_index = TLS_OUT_OF_INDEXES;

/* ==================== DllMain ==================== */

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    TRACE("(%p, %ld, %p)\n", hinstDLL, fdwReason, lpvReserved);

    switch (fdwReason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinstDLL);
        spooler_tls_index = TlsAlloc();
        break;

    case DLL_PROCESS_DETACH:
        if (lpvReserved) break;
        backend_unload_all();
        if (spooler_tls_index != TLS_OUT_OF_INDEXES)
        {
            TlsFree(spooler_tls_index);
            spooler_tls_index = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}

/* ==================== Spooler Heap & String Allocators ==================== */

LPWSTR WINAPI AllocSplStr(LPCWSTR pwstr)
{
    LPWSTR res = NULL;
    DWORD len;

    TRACE("(%s)\n", debugstr_w(pwstr));
    if (!pwstr) return NULL;

    len = (lstrlenW(pwstr) + 1) * sizeof(WCHAR);
    res = HeapAlloc(GetProcessHeap(), 0, len);
    if (res) lstrcpyW(res, pwstr);

    return res;
}

LPWSTR WINAPI DllAllocSplStr(LPCWSTR pwstr)
{
    return AllocSplStr(pwstr);
}

LPVOID WINAPI DllAllocSplMem(DWORD size)
{
    LPVOID res = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    TRACE("(%ld) => %p\n", size, res);
    return res;
}

BOOL WINAPI DllFreeSplMem(LPBYTE memory)
{
    TRACE("(%p)\n", memory);
    if (!memory) return TRUE;
    return HeapFree(GetProcessHeap(), 0, memory);
}

BOOL WINAPI DllFreeSplStr(LPWSTR pwstr)
{
    TRACE("(%s) PTR: %p\n", debugstr_w(pwstr), pwstr);
    if (!pwstr) return TRUE;
    return HeapFree(GetProcessHeap(), 0, pwstr);
}

LPVOID WINAPI ReallocSplMem(LPVOID pOldMem, DWORD cbOld, DWORD cbNew)
{
    LPVOID pNew;

    TRACE("(%p, %lu, %lu)\n", pOldMem, cbOld, cbNew);

    pNew = DllAllocSplMem(cbNew);
    if (pNew && pOldMem)
    {
        DWORD cbCopy = (cbOld < cbNew) ? cbOld : cbNew;
        if (cbCopy)
            memcpy(pNew, pOldMem, cbCopy);
        DllFreeSplMem(pOldMem);
    }
    return pNew;
}

LPVOID WINAPI DllReallocSplMem(LPVOID pOldMem, DWORD cbOld, DWORD cbNew)
{
    return ReallocSplMem(pOldMem, cbOld, cbNew);
}

BOOL WINAPI ReallocSplStr(LPWSTR *ppStr, LPCWSTR pStr)
{
    LPWSTR pNew = NULL;

    TRACE("(%p, %s)\n", ppStr, debugstr_w(pStr));
    if (!ppStr)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (pStr)
    {
        pNew = AllocSplStr(pStr);
        if (!pNew)
            return FALSE;
    }

    if (*ppStr)
        DllFreeSplStr(*ppStr);
    *ppStr = pNew;
    return TRUE;
}

BOOL WINAPI DllReallocSplStr(LPWSTR *ppStr, LPCWSTR pStr)
{
    return ReallocSplStr(ppStr, pStr);
}

LPVOID WINAPI MIDL_user_allocate1(SIZE_T size)
{
    return DllAllocSplMem((DWORD)size);
}

void WINAPI MIDL_user_free1(LPVOID ptr)
{
    DllFreeSplMem(ptr);
}

/* ==================== String Packing & Structure Marshalling ==================== */

LPBYTE WINAPI PackStrings(LPWSTR *pSource, LPBYTE pDest, const DWORD *DestOffsets, LPBYTE pEnd)
{
    TRACE("(%p, %p, %p, %p)\n", pSource, pDest, DestOffsets, pEnd);

    if (!pSource || !pDest || !DestOffsets || !pEnd)
        return pEnd;

    while (*DestOffsets != (DWORD)-1)
    {
        LPWSTR *ppDst = (LPWSTR *)(pDest + *DestOffsets);
        if (*pSource)
        {
            DWORD cb = (lstrlenW(*pSource) + 1) * sizeof(WCHAR);
            pEnd -= cb;
            memcpy(pEnd, *pSource, cb);
            *ppDst = (LPWSTR)pEnd;
        }
        else
        {
            *ppDst = NULL;
        }
        pSource++;
        DestOffsets++;
    }
    return pEnd;
}

LPBYTE WINAPI PackStringToEOB(LPCWSTR pSource, LPBYTE pEnd, DWORD cbLimit)
{
    DWORD cb;

    if (!pSource || !pEnd)
        return NULL;

    cb = (lstrlenW(pSource) + 1) * sizeof(WCHAR);
    if (cb > cbLimit)
        return NULL;

    pEnd -= cb;
    memcpy(pEnd, pSource, cb);
    return pEnd;
}

DWORD_PTR WINAPI MakeOffset(const void *ptr, const void *base)
{
    if (!ptr) return 0;
    return (DWORD_PTR)((const BYTE *)ptr - (const BYTE *)base);
}

LPVOID WINAPI MakePTR(LPBYTE base, DWORD_PTR offset)
{
    if (!offset) return NULL;
    return base + offset;
}

BOOL WINAPI MarshallDownStructure(LPBYTE lpStructure, const DWORD *lpOffsets, DWORD cbBuffer, DWORD fFlags)
{
    TRACE("(%p, %p, %lu, %#lx)\n", lpStructure, lpOffsets, cbBuffer, fFlags);

    if (!lpStructure || !lpOffsets)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    while (*lpOffsets != (DWORD)-1)
    {
        LPBYTE *pp = (LPBYTE *)(lpStructure + *lpOffsets);
        if (*pp)
            *pp = (LPBYTE)(DWORD_PTR)(*pp - lpStructure);
        lpOffsets++;
    }
    return TRUE;
}

BOOL WINAPI MarshallDownStructuresArray(LPBYTE lpStructures, DWORD cStructures, const DWORD *lpOffsets,
                                        DWORD cbStructureSize, DWORD fFlags)
{
    DWORD i;

    if (!lpStructures || !lpOffsets)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (i = 0; i < cStructures; i++)
    {
        if (!MarshallDownStructure(lpStructures + i * cbStructureSize, lpOffsets, cbStructureSize, fFlags))
            return FALSE;
    }
    return TRUE;
}

BOOL WINAPI MarshallUpStructure(DWORD cbSize, LPBYTE lpStructure, const DWORD *lpOffsets, DWORD cbBuffer, DWORD fFlags)
{
    TRACE("(%lu, %p, %p, %lu, %#lx)\n", cbSize, lpStructure, lpOffsets, cbBuffer, fFlags);

    if (!lpStructure || !lpOffsets)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    while (*lpOffsets != (DWORD)-1)
    {
        DWORD_PTR *pp = (DWORD_PTR *)(lpStructure + *lpOffsets);
        if (*pp)
        {
            if (cbBuffer && *pp >= cbBuffer)
            {
                SetLastError(ERROR_INVALID_DATA);
                return FALSE;
            }
            *pp = (DWORD_PTR)(lpStructure + *pp);
        }
        lpOffsets++;
    }
    return TRUE;
}

BOOL WINAPI MarshallUpStructuresArray(DWORD cbSize, LPBYTE lpStructures, DWORD cStructures, const DWORD *lpOffsets,
                                      DWORD cbBuffer, DWORD fFlags)
{
    DWORD i;

    if (!lpStructures || !lpOffsets)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (i = 0; i < cStructures; i++)
    {
        if (!MarshallUpStructure(cbSize, lpStructures + i * cbSize, lpOffsets, cbBuffer, fFlags))
            return FALSE;
    }
    return TRUE;
}

BOOL WINAPI AdjustPointers(LPBYTE lpStructure, const DWORD *lpOffsets, DWORD_PTR cbOffset)
{
    if (!lpStructure || !lpOffsets)
        return FALSE;

    while (*lpOffsets != (DWORD)-1)
    {
        LPBYTE *pp = (LPBYTE *)(lpStructure + *lpOffsets);
        if (*pp)
            *pp += cbOffset;
        lpOffsets++;
    }
    return TRUE;
}

BOOL WINAPI AdjustPointersInStructuresArray(LPBYTE lpStructures, DWORD cStructures, const DWORD *lpOffsets,
                                            DWORD cbStructureSize, DWORD_PTR cbOffset)
{
    DWORD i;

    if (!lpStructures || !lpOffsets)
        return FALSE;

    for (i = 0; i < cStructures; i++)
        AdjustPointers(lpStructures + i * cbStructureSize, lpOffsets, cbOffset);
    return TRUE;
}

LPBYTE WINAPI AlignKMPtr(LPBYTE pBuf, DWORD cbBuf)
{
    return pBuf;
}

void WINAPI UndoAlignKMPtr(LPBYTE pBuf, LPBYTE pAligned)
{
    TRACE("(%p, %p)\n", pBuf, pAligned);
}

LPBYTE WINAPI AlignRpcPtr(LPBYTE pBuf, LPDWORD pcbBuf)
{
    return pBuf;
}

void WINAPI UndoAlignRpcPtr(LPBYTE pDest, LPBYTE pSrc, DWORD cbBuf, DWORD cbAlign)
{
    if (pDest && pSrc && pDest != pSrc && cbBuf)
        memmove(pDest, pSrc, cbBuf);
}

DWORD WINAPI GetShrinkedSize(DWORD cbSize, DWORD dwAlignment)
{
    if (!dwAlignment) return cbSize;
    return (cbSize + dwAlignment - 1) & ~(dwAlignment - 1);
}

BOOL WINAPI UpdateBufferSize(HANDLE hPrinter, DWORD dwLevel, LPBYTE pBuf, DWORD cbBuf, DWORD cbNeeded)
{
    TRACE("(%p, %lu, %p, %lu, %lu)\n", hPrinter, dwLevel, pBuf, cbBuf, cbNeeded);
    return TRUE;
}

/* ==================== Printer Name Formatting & Machine Name Helpers ==================== */

DWORD WINAPI FormatPrinterForRegistryKey(LPCWSTR pSource, LPWSTR pScratch, DWORD cchScratch)
{
    DWORD i = 0;

    if (!pSource || !pScratch || !cchScratch)
        return ERROR_INVALID_PARAMETER;

    while (pSource[i] && i + 1 < cchScratch)
    {
        pScratch[i] = (pSource[i] == '\\') ? ',' : pSource[i];
        i++;
    }
    pScratch[i] = 0;
    return pSource[i] ? ERROR_INSUFFICIENT_BUFFER : ERROR_SUCCESS;
}

DWORD WINAPI FormatRegistryKeyForPrinter(LPCWSTR pSource, LPWSTR pScratch, DWORD cchScratch)
{
    DWORD i = 0;

    if (!pSource || !pScratch || !cchScratch)
        return ERROR_INVALID_PARAMETER;

    while (pSource[i] && i + 1 < cchScratch)
    {
        pScratch[i] = (pSource[i] == ',') ? '\\' : pSource[i];
        i++;
    }
    pScratch[i] = 0;
    return pSource[i] ? ERROR_INSUFFICIENT_BUFFER : ERROR_SUCCESS;
}

BOOL WINAPI BuildOtherNamesFromMachineName(WCHAR ***ptr1, DWORD *ptr2)
{
    FIXME("(%p, %p) stub\n", ptr1, ptr2);

    if (ptr1) *ptr1 = NULL;
    if (ptr2) *ptr2 = 0;
    return FALSE;
}

void WINAPI FreeOtherNames(LPWSTR *ppszNames, DWORD cNames)
{
    DWORD i;

    TRACE("(%p, %lu)\n", ppszNames, cNames);
    if (!ppszNames) return;

    for (i = 0; i < cNames; i++)
        DllFreeSplStr(ppszNames[i]);
    DllFreeSplMem((LPBYTE)ppszNames);
}

/* ==================== Name Cache Helpers ==================== */

BOOL WINAPI CacheAddName(LPCWSTR pName)
{
    TRACE("(%s)\n", debugstr_w(pName));
    return pName != NULL;
}

HANDLE WINAPI CacheCreateAndAddNode(LPCWSTR pName, DWORD dwFlags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(pName), dwFlags);
    return (HANDLE)AllocSplStr(pName);
}

HANDLE WINAPI CacheCreateAndAddNodeWithIPAddresses(LPCWSTR pName, DWORD dwFlags, LPWSTR *ppszAddrs, DWORD cAddrs)
{
    TRACE("(%s, %#lx, %p, %lu)\n", debugstr_w(pName), dwFlags, ppszAddrs, cAddrs);
    return (HANDLE)AllocSplStr(pName);
}

BOOL WINAPI CacheDeleteNode(LPCWSTR pName)
{
    TRACE("(%s)\n", debugstr_w(pName));
    return TRUE;
}

BOOL WINAPI CacheIsNameCluster(LPCWSTR pName)
{
    TRACE("(%s)\n", debugstr_w(pName));
    return FALSE;
}

BOOL WINAPI CacheIsNameInNodeList(LPCWSTR pName)
{
    WCHAR computer[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(computer);

    TRACE("(%s)\n", debugstr_w(pName));
    if (!pName || !pName[0])
        return TRUE;

    if (pName[0] == '\\' && pName[1] == '\\')
        pName += 2;

    if (GetComputerNameW(computer, &len) && !wcsicmp(pName, computer))
        return TRUE;

    return FALSE;
}

BOOL WINAPI IsNameTheLocalMachineOrAClusterSpooler(LPCWSTR pName)
{
    return CacheIsNameInNodeList(pName);
}

DWORD WINAPI GetNetworkId(HKEY hKey, LPWSTR pNetId, DWORD cchNetId)
{
    if (pNetId && cchNetId) pNetId[0] = 0;
    return ERROR_FILE_NOT_FOUND;
}

/* ==================== Impersonation / RPC / Session / Policy ==================== */

BOOL WINAPI ImpersonatePrinterClient(HANDLE hToken)
{
    TRACE("(%p)\n", hToken);
    return TRUE;
}

HANDLE WINAPI RevertToPrinterSelf(void)
{
    TRACE("()\n");
    return (HANDLE)0xdead0947;
}

BOOL WINAPI InitializeRouter(void)
{
    TRACE("()\n");
    spooler_initialized = backend_load_all();
    return spooler_initialized;
}

BOOL WINAPI SplShutDownRouter(void)
{
    TRACE("()\n");
    backend_unload_all();
    spooler_initialized = FALSE;
    return TRUE;
}

BOOL WINAPI IsLocalCall(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI CheckLocalCall(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI IsNamedPipeRpcCall(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI AllowRemoteCalls(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI SplIsUpgrade(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI SpoolerHasInitialized(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI SpoolerInit(void)
{
    TRACE("()\n");
    spooler_initialized = TRUE;
    return TRUE;
}

BOOL WINAPI WaitForSpoolerInitialization(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI SplStartPhase2Init(void)
{
    TRACE("()\n");
    return TRUE;
}

BOOL WINAPI SplInitializeWinSpoolDrv(LPVOID *table)
{
    DWORD res;

    TRACE("(%p)\n", table);

    if (!table)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    hwinspool = LoadLibraryW(L"winspool.drv");
    if (!hwinspool) return FALSE;

    table[0] = (void *)GetProcAddress(hwinspool, "OpenPrinterW");
    table[1] = (void *)GetProcAddress(hwinspool, "ClosePrinter");
    table[2] = (void *)GetProcAddress(hwinspool, "SpoolerDevQueryPrintW");
    table[3] = (void *)GetProcAddress(hwinspool, "SpoolerPrinterEvent");
    table[4] = (void *)GetProcAddress(hwinspool, "DocumentPropertiesW");
    table[5] = (void *)GetProcAddress(hwinspool, (LPSTR)212);
    table[6] = (void *)GetProcAddress(hwinspool, (LPSTR)213);
    table[7] = (void *)GetProcAddress(hwinspool, (LPSTR)214);
    table[8] = (void *)GetProcAddress(hwinspool, (LPSTR)215);

    for (res = 0; res < 9; res++)
    {
        if (table[res] == NULL) return FALSE;
    }

    return TRUE;
}

DWORD WINAPI GetSpoolerTlsIndexes(LPDWORD pIdx1, LPDWORD pIdx2, LPDWORD pIdx3)
{
    if (pIdx1) *pIdx1 = spooler_tls_index;
    if (pIdx2) *pIdx2 = TLS_OUT_OF_INDEXES;
    if (pIdx3) *pIdx3 = TLS_OUT_OF_INDEXES;
    return ERROR_SUCCESS;
}

BOOL WINAPI GetServerPolicy(LPCWSTR pName, DWORD dwDefault)
{
    TRACE("(%s, %lu)\n", debugstr_w(pName), dwDefault);
    return dwDefault != 0;
}

DWORD WINAPI RouterSpoolerSetPolicy(LPCWSTR pName, DWORD dwValue)
{
    TRACE("(%s, %lu)\n", debugstr_w(pName), dwValue);
    return ERROR_SUCCESS;
}

BOOL WINAPI SplIsSessionZero(HANDLE hToken, DWORD dwSessionId, PBOOL pbIsSessionZero)
{
    if (pbIsSessionZero) *pbIsSessionZero = (dwSessionId == 0);
    return TRUE;
}

HKEY WINAPI SplGetClientUserHandle(REGSAM samDesired)
{
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, NULL, 0, samDesired, &hKey) == ERROR_SUCCESS)
        return hKey;
    return NULL;
}

HKEY WINAPI GetClientUserHandle(REGSAM samDesired)
{
    return SplGetClientUserHandle(samDesired);
}

DWORD WINAPI SplGetUserSidStringFromToken(HANDLE hToken, LPWSTR *ppszSid)
{
    if (!ppszSid) return ERROR_INVALID_PARAMETER;
    *ppszSid = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplQueryUserInfo(HANDLE hToken, DWORD dwLevel, LPVOID pInfo, DWORD cbInfo)
{
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SplProcessSessionEvent(DWORD dwEvent, LPVOID pEventData)
{
    return ERROR_SUCCESS;
}

DWORD WINAPI SplPromptUIInUsersSession(HANDLE hPrinter, DWORD JobId, PVOID pContext, LPDWORD pResponse)
{
    if (pResponse) *pResponse = 0;
    return ERROR_NOT_SUPPORTED;
}

HANDLE WINAPI SplRegisterForSessionEvents(LPVOID pCallback, LPVOID pContext)
{
    return NULL;
}

BOOL WINAPI SplUnregisterForSessionEvents(HANDLE hReg)
{
    return TRUE;
}

DWORD WINAPI SplProcessPnPEvent(DWORD dwEvent, LPVOID pEventData, DWORD dwFlags)
{
    return ERROR_SUCCESS;
}

HANDLE WINAPI SplRegisterForDeviceEvents(HANDLE hPrinter, LPCWSTR pDeviceName, LPVOID pCallback)
{
    return NULL;
}

BOOL WINAPI SplUnregisterForDeviceEvents(HANDLE hReg)
{
    return TRUE;
}

DWORD WINAPI SplUalCollectData(LPVOID pData)
{
    return ERROR_SUCCESS;
}

/* ==================== Legacy Win2k/XP Exports ==================== */

LPVOID WINAPI DbgGetPointers(void)
{
    return NULL;
}

HMODULE WINAPI LoadDriver(LPCWSTR pDriverFile)
{
    return pDriverFile ? LoadLibraryW(pDriverFile) : NULL;
}

HMODULE WINAPI LoadDriverFiletoConvertDevmode(LPCWSTR pDriverFile)
{
    return pDriverFile ? LoadLibraryW(pDriverFile) : NULL;
}

BOOL WINAPI UnloadDriver(HMODULE hMod)
{
    return hMod ? FreeLibrary(hMod) : FALSE;
}

BOOL WINAPI UnloadDriverFile(HMODULE hMod)
{
    return hMod ? FreeLibrary(hMod) : FALSE;
}

DWORD WINAPI SetAllocFailCount(HANDLE hPrinter, DWORD dwFailCount, DWORD dwFlags, DWORD dwReserved)
{
    return ERROR_SUCCESS;
}

LPSTR CDECL pszDbgAllocMsgA(LPCSTR fmt, ...)
{
    return NULL;
}

void CDECL vDbgLogError(DWORD dwSeverity, DWORD dwType, LPCSTR fmt, ...)
{
    TRACE("(%lu, %lu, %s)\n", dwSeverity, dwType, debugstr_a(fmt));
}
