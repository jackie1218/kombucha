/*
 * Win32 processes
 *
 * Copyright 1996, 1998 Alexandre Julliard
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

#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

#include "ntstatus.h"
#include "winternl.h"
#include "winbase.h"
#include "winnls.h"
#include "wincon.h"
#include "kernel_private.h"
#include "psapi.h"
#include "ddk/wdm.h"
#include "wine/asm.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(process);

static const struct _KUSER_SHARED_DATA *user_shared_data = (struct _KUSER_SHARED_DATA *)0x7ffe0000;

typedef struct
{
    LPSTR lpEnvAddress;
    LPSTR lpCmdLine;
    LPSTR lpCmdShow;
    DWORD dwReserved;
} LOADPARMS32;

SYSTEM_BASIC_INFORMATION system_info = { 0 };

/* Process flags */
#define PDB32_DEBUGGED      0x0001  /* Process is being debugged */
#define PDB32_WIN16_PROC    0x0008  /* Win16 process */
#define PDB32_DOS_PROC      0x0010  /* Dos process */
#define PDB32_CONSOLE_PROC  0x0020  /* Console process */
#define PDB32_FILE_APIS_OEM 0x0040  /* File APIs are OEM */
#define PDB32_WIN32S_PROC   0x8000  /* Win32s process */

static DWORD (WINAPI *wait_input_idle)( HANDLE process, DWORD timeout );

/***********************************************************************
 *           RegisterWaitForInputIdle   (KERNEL32.@)
 */
void WINAPI RegisterWaitForInputIdle( void *ptr )
{
    wait_input_idle = ptr;
}

/***********************************************************************
 *           WinExec   (KERNEL32.@)
 */
UINT WINAPI DECLSPEC_HOTPATCH WinExec( LPCSTR lpCmdLine, UINT nCmdShow )
{
    PROCESS_INFORMATION info;
    STARTUPINFOA startup;
    char *cmdline;
    UINT ret;

    memset( &startup, 0, sizeof(startup) );
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = nCmdShow;

    /* cmdline needs to be writable for CreateProcess */
    if (!(cmdline = HeapAlloc( GetProcessHeap(), 0, strlen(lpCmdLine)+1 ))) return 0;
    strcpy( cmdline, lpCmdLine );

    if (CreateProcessA( NULL, cmdline, NULL, NULL, FALSE,
                        0, NULL, NULL, &startup, &info ))
    {
        /* Give 30 seconds to the app to come up */
        if (wait_input_idle) wait_input_idle( info.hProcess, 30000 );
        ret = 33;
        /* Close off the handles */
        CloseHandle( info.hThread );
        CloseHandle( info.hProcess );
    }
    else if ((ret = GetLastError()) >= 32)
    {
        FIXME("Strange error set by CreateProcess: %d\n", ret );
        ret = 11;
    }
    HeapFree( GetProcessHeap(), 0, cmdline );
    return ret;
}


/**********************************************************************
 *	    LoadModule    (KERNEL32.@)
 */
DWORD WINAPI LoadModule( LPCSTR name, LPVOID paramBlock )
{
    LOADPARMS32 *params = paramBlock;
    PROCESS_INFORMATION info;
    STARTUPINFOA startup;
    DWORD ret;
    LPSTR cmdline, p;
    char filename[MAX_PATH];
    BYTE len;

    if (!name) return ERROR_FILE_NOT_FOUND;

    if (!SearchPathA( NULL, name, ".exe", sizeof(filename), filename, NULL ) &&
        !SearchPathA( NULL, name, NULL, sizeof(filename), filename, NULL ))
        return GetLastError();

    len = (BYTE)params->lpCmdLine[0];
    if (!(cmdline = HeapAlloc( GetProcessHeap(), 0, strlen(filename) + len + 2 )))
        return ERROR_NOT_ENOUGH_MEMORY;

    strcpy( cmdline, filename );
    p = cmdline + strlen(cmdline);
    *p++ = ' ';
    memcpy( p, params->lpCmdLine + 1, len );
    p[len] = 0;

    memset( &startup, 0, sizeof(startup) );
    startup.cb = sizeof(startup);
    if (params->lpCmdShow)
    {
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = ((WORD *)params->lpCmdShow)[1];
    }

    if (CreateProcessA( filename, cmdline, NULL, NULL, FALSE, 0,
                        params->lpEnvAddress, NULL, &startup, &info ))
    {
        /* Give 30 seconds to the app to come up */
        if (wait_input_idle) wait_input_idle( info.hProcess, 30000 );
        ret = 33;
        /* Close off the handles */
        CloseHandle( info.hThread );
        CloseHandle( info.hProcess );
    }
    else if ((ret = GetLastError()) >= 32)
    {
        FIXME("Strange error set by CreateProcess: %lu\n", ret );
        ret = 11;
    }

    HeapFree( GetProcessHeap(), 0, cmdline );
    return ret;
}


/***********************************************************************
 *           ExitProcess   (KERNEL32.@)
 *
 * Exits the current process.
 *
 * PARAMS
 *  status [I] Status code to exit with.
 *
 * RETURNS
 *  Nothing.
 */
#ifdef __i386__
__ASM_STDCALL_FUNC( ExitProcess, 4, /* Shrinker depend on this particular ExitProcess implementation */
                   "pushl %ebp\n\t"
                   ".byte 0x8B, 0xEC\n\t" /* movl %esp, %ebp */
                   ".byte 0x6A, 0x00\n\t" /* pushl $0 */
                   ".byte 0x68, 0x00, 0x00, 0x00, 0x00\n\t" /* pushl $0 - 4 bytes immediate */
                   "pushl 8(%ebp)\n\t"
                   "call " __ASM_STDCALL("RtlExitUserProcess",4) "\n\t"
                   "leave\n\t"
                   "ret $4" )
#else

void WINAPI ExitProcess( DWORD status )
{
    RtlExitUserProcess( status );
}

#endif

/***********************************************************************
 * GetExitCodeProcess           [KERNEL32.@]
 *
 * Gets termination status of specified process.
 *
 * PARAMS
 *   hProcess   [in]  Handle to the process.
 *   lpExitCode [out] Address to receive termination status.
 *
 * RETURNS
 *   Success: TRUE
 *   Failure: FALSE
 */
BOOL WINAPI GetExitCodeProcess( HANDLE hProcess, LPDWORD lpExitCode )
{
    PROCESS_BASIC_INFORMATION pbi;

    if (!set_ntstatus( NtQueryInformationProcess( hProcess, ProcessBasicInformation, &pbi, sizeof(pbi), NULL )))
        return FALSE;
    if (lpExitCode) *lpExitCode = pbi.ExitStatus;
    return TRUE;
}


/**************************************************************************
 *           FatalExit   (KERNEL32.@)
 */
void WINAPI FatalExit( int code )
{
    WARN( "FatalExit\n" );
    ExitProcess( code );
}


/***********************************************************************
 *           GetProcessFlags    (KERNEL32.@)
 */
DWORD WINAPI GetProcessFlags( DWORD processid )
{
    IMAGE_NT_HEADERS *nt;
    DWORD flags = 0;

    if (processid && processid != GetCurrentProcessId()) return 0;

    if ((nt = RtlImageNtHeader( NtCurrentTeb()->Peb->ImageBaseAddress )))
    {
        if (nt->OptionalHeader.Subsystem == IMAGE_SUBSYSTEM_WINDOWS_CUI)
            flags |= PDB32_CONSOLE_PROC;
    }
    if (!AreFileApisANSI()) flags |= PDB32_FILE_APIS_OEM;
    if (IsDebuggerPresent()) flags |= PDB32_DEBUGGED;
    return flags;
}


/***********************************************************************
 *           ConvertToGlobalHandle  (KERNEL32.@)
 */
HANDLE WINAPI ConvertToGlobalHandle(HANDLE hSrc)
{
    HANDLE ret = INVALID_HANDLE_VALUE;
    DuplicateHandle( GetCurrentProcess(), hSrc, GetCurrentProcess(), &ret, 0, FALSE,
                     DUPLICATE_MAKE_GLOBAL | DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE );
    return ret;
}


/***********************************************************************
 *           SetHandleContext   (KERNEL32.@)
 */
BOOL WINAPI SetHandleContext(HANDLE hnd,DWORD context)
{
    FIXME("(%p,%ld), stub. In case this got called by WSOCK32/WS2_32: "
          "the external WINSOCK DLLs won't work with WINE, don't use them.\n",hnd,context);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}


/***********************************************************************
 *           GetHandleContext   (KERNEL32.@)
 */
DWORD WINAPI GetHandleContext(HANDLE hnd)
{
    FIXME("(%p), stub. In case this got called by WSOCK32/WS2_32: "
          "the external WINSOCK DLLs won't work with WINE, don't use them.\n",hnd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}


/***********************************************************************
 *           CreateSocketHandle   (KERNEL32.@)
 */
HANDLE WINAPI CreateSocketHandle(void)
{
    FIXME("(), stub. In case this got called by WSOCK32/WS2_32: "
          "the external WINSOCK DLLs won't work with WINE, don't use them.\n");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return INVALID_HANDLE_VALUE;
}


/***********************************************************************
 *          SetProcessAffinityMask   (KERNEL32.@)
 */
BOOL WINAPI SetProcessAffinityMask( HANDLE hProcess, DWORD_PTR affmask )
{
    return set_ntstatus( NtSetInformationProcess( hProcess, ProcessAffinityMask,
                                                  &affmask, sizeof(DWORD_PTR) ));
}


/**********************************************************************
 *          GetProcessAffinityMask    (KERNEL32.@)
 */
BOOL WINAPI GetProcessAffinityMask( HANDLE hProcess, PDWORD_PTR process_mask, PDWORD_PTR system_mask )
{
    if (process_mask)
    {
        if (!set_ntstatus( NtQueryInformationProcess( hProcess, ProcessAffinityMask,
                                                      process_mask, sizeof(*process_mask), NULL )))
            return FALSE;
    }
    if (system_mask)
    {
        SYSTEM_BASIC_INFORMATION info;

        if (!set_ntstatus( NtQuerySystemInformation( SystemBasicInformation, &info, sizeof(info), NULL )))
            return FALSE;
        *system_mask = info.ActiveProcessorsAffinityMask;
    }
    return TRUE;
}


/***********************************************************************
 *		SetProcessWorkingSetSize	[KERNEL32.@]
 * Sets the min/max working set sizes for a specified process.
 *
 * PARAMS
 *    process  [I] Handle to the process of interest
 *    minset   [I] Specifies minimum working set size
 *    maxset   [I] Specifies maximum working set size
 *
 * RETURNS
 *  Success: TRUE
 *  Failure: FALSE
 */
BOOL WINAPI SetProcessWorkingSetSize(HANDLE process, SIZE_T minset, SIZE_T maxset)
{
    return SetProcessWorkingSetSizeEx(process, minset, maxset, 0);
}

/***********************************************************************
 *           GetProcessWorkingSetSize    (KERNEL32.@)
 */
BOOL WINAPI GetProcessWorkingSetSize(HANDLE process, SIZE_T *minset, SIZE_T *maxset)
{
    return GetProcessWorkingSetSizeEx(process, minset, maxset, NULL);
}


/******************************************************************
 *		GetProcessIoCounters (KERNEL32.@)
 */
BOOL WINAPI GetProcessIoCounters(HANDLE hProcess, PIO_COUNTERS ioc)
{
    return set_ntstatus( NtQueryInformationProcess(hProcess, ProcessIoCounters, ioc, sizeof(*ioc), NULL ));
}

/***********************************************************************
 *		RegisterServiceProcess (KERNEL32.@)
 *
 * A service process calls this function to ensure that it continues to run
 * even after a user logged off.
 */
DWORD WINAPI RegisterServiceProcess(DWORD dwProcessId, DWORD dwType)
{
    /* I don't think that Wine needs to do anything in this function */
    return 1; /* success */
}


/***********************************************************************
 *           GetCurrentProcess   (KERNEL32.@)
 *
 * Get a handle to the current process.
 *
 * PARAMS
 *  None.
 *
 * RETURNS
 *  A handle representing the current process.
 */
HANDLE WINAPI KERNEL32_GetCurrentProcess(void)
{
    return (HANDLE)~(ULONG_PTR)0;
}


/***********************************************************************
 *           CreateActCtxA   (KERNEL32.@)
 */
HANDLE WINAPI DECLSPEC_HOTPATCH CreateActCtxA( const ACTCTXA *actctx )
{
    ACTCTXW actw;
    SIZE_T len;
    HANDLE ret = INVALID_HANDLE_VALUE;
    LPWSTR src = NULL, assdir = NULL, resname = NULL, appname = NULL;

    TRACE("%p %08lx\n", actctx, actctx ? actctx->dwFlags : 0);

#define CHECK_LIMIT( field ) (actctx->cbSize >= RTL_SIZEOF_THROUGH_FIELD( ACTCTXA, field ))
    if (!actctx || !CHECK_LIMIT( lpSource ) ||
        ((actctx->dwFlags & ACTCTX_FLAG_PROCESSOR_ARCHITECTURE_VALID) && !CHECK_LIMIT( wProcessorArchitecture )) ||
        ((actctx->dwFlags & ACTCTX_FLAG_LANGID_VALID) && !CHECK_LIMIT( wLangId )) ||
        ((actctx->dwFlags & ACTCTX_FLAG_ASSEMBLY_DIRECTORY_VALID) && !CHECK_LIMIT( lpAssemblyDirectory )) ||
        ((actctx->dwFlags & ACTCTX_FLAG_RESOURCE_NAME_VALID) && !CHECK_LIMIT( lpResourceName )) ||
        ((actctx->dwFlags & ACTCTX_FLAG_APPLICATION_NAME_VALID) && !CHECK_LIMIT( lpApplicationName )) ||
        ((actctx->dwFlags & ACTCTX_FLAG_HMODULE_VALID) && !CHECK_LIMIT( hModule )))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
#undef CHECK_LIMIT

    actw.cbSize = sizeof(actw);
    actw.dwFlags = actctx->dwFlags;
    if (actctx->lpSource)
    {
        len = MultiByteToWideChar(CP_ACP, 0, actctx->lpSource, -1, NULL, 0);
        src = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
        if (!src) return INVALID_HANDLE_VALUE;
        MultiByteToWideChar(CP_ACP, 0, actctx->lpSource, -1, src, len);
    }
    actw.lpSource = src;

    if (actw.dwFlags & ACTCTX_FLAG_PROCESSOR_ARCHITECTURE_VALID)
        actw.wProcessorArchitecture = actctx->wProcessorArchitecture;
    if (actw.dwFlags & ACTCTX_FLAG_LANGID_VALID)
        actw.wLangId = actctx->wLangId;
    if (actw.dwFlags & ACTCTX_FLAG_ASSEMBLY_DIRECTORY_VALID)
    {
        len = MultiByteToWideChar(CP_ACP, 0, actctx->lpAssemblyDirectory, -1, NULL, 0);
        assdir = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
        if (!assdir) goto done;
        MultiByteToWideChar(CP_ACP, 0, actctx->lpAssemblyDirectory, -1, assdir, len);
        actw.lpAssemblyDirectory = assdir;
    }
    if (actw.dwFlags & ACTCTX_FLAG_RESOURCE_NAME_VALID)
    {
        if ((ULONG_PTR)actctx->lpResourceName >> 16)
        {
            len = MultiByteToWideChar(CP_ACP, 0, actctx->lpResourceName, -1, NULL, 0);
            resname = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
            if (!resname) goto done;
            MultiByteToWideChar(CP_ACP, 0, actctx->lpResourceName, -1, resname, len);
            actw.lpResourceName = resname;
        }
        else actw.lpResourceName = (LPCWSTR)actctx->lpResourceName;
    }
    if (actw.dwFlags & ACTCTX_FLAG_APPLICATION_NAME_VALID)
    {
        len = MultiByteToWideChar(CP_ACP, 0, actctx->lpApplicationName, -1, NULL, 0);
        appname = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
        if (!appname) goto done;
        MultiByteToWideChar(CP_ACP, 0, actctx->lpApplicationName, -1, appname, len);
        actw.lpApplicationName = appname;
    }
    if (actw.dwFlags & ACTCTX_FLAG_HMODULE_VALID)
        actw.hModule = actctx->hModule;

    ret = CreateActCtxW(&actw);

done:
    HeapFree(GetProcessHeap(), 0, src);
    HeapFree(GetProcessHeap(), 0, assdir);
    HeapFree(GetProcessHeap(), 0, resname);
    HeapFree(GetProcessHeap(), 0, appname);
    return ret;
}

/***********************************************************************
 *           FindActCtxSectionStringA   (KERNEL32.@)
 */
BOOL WINAPI FindActCtxSectionStringA( DWORD flags, const GUID *guid, ULONG id, const char *search,
                                      ACTCTX_SECTION_KEYED_DATA *info )
{
    LPWSTR searchW;
    DWORD len;
    BOOL ret;

    TRACE("%08lx %s %lu %s %p\n", flags, debugstr_guid(guid), id, debugstr_a(search), info);

    if (!search || !info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    len = MultiByteToWideChar(CP_ACP, 0, search, -1, NULL, 0);
    searchW = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    MultiByteToWideChar(CP_ACP, 0, search, -1, searchW, len);
    ret = FindActCtxSectionStringW( flags, guid, id, searchW, info );
    HeapFree(GetProcessHeap(), 0, searchW);
    return ret;
}


/***********************************************************************
 *           CmdBatNotification   (KERNEL32.@)
 *
 * Notifies the system that a batch file has started or finished.
 *
 * PARAMS
 *  bBatchRunning [I]  TRUE if a batch file has started or 
 *                     FALSE if a batch file has finished executing.
 *
 * RETURNS
 *  Unknown.
 */
BOOL WINAPI CmdBatNotification( BOOL bBatchRunning )
{
    FIXME("%d\n", bBatchRunning);
    return FALSE;
}

/***********************************************************************
 *           RegisterApplicationRestart       (KERNEL32.@)
 */
HRESULT WINAPI RegisterApplicationRestart(PCWSTR pwzCommandLine, DWORD dwFlags)
{
    FIXME("(%s,%ld)\n", debugstr_w(pwzCommandLine), dwFlags);

    return S_OK;
}

/**********************************************************************
 *           WTSGetActiveConsoleSessionId     (KERNEL32.@)
 */
DWORD WINAPI WTSGetActiveConsoleSessionId(void)
{
    static int once;
    if (!once++) FIXME("stub\n");
    /* Return current session id. */
    return NtCurrentTeb()->Peb->SessionId;
}

/**********************************************************************
 *           GetSystemDEPPolicy     (KERNEL32.@)
 */
DEP_SYSTEM_POLICY_TYPE WINAPI GetSystemDEPPolicy(void)
{
    return user_shared_data->NXSupportPolicy;
}

/**********************************************************************
 *           SetProcessDEPPolicy     (KERNEL32.@)
 */
BOOL WINAPI SetProcessDEPPolicy( DWORD flags )
{
    ULONG dep_flags = 0;

    TRACE("%#lx\n", flags);

    if (flags & PROCESS_DEP_ENABLE)
        dep_flags |= MEM_EXECUTE_OPTION_DISABLE | MEM_EXECUTE_OPTION_PERMANENT;
    if (flags & PROCESS_DEP_DISABLE_ATL_THUNK_EMULATION)
        dep_flags |= MEM_EXECUTE_OPTION_DISABLE_THUNK_EMULATION;

    return set_ntstatus( NtSetInformationProcess( GetCurrentProcess(), ProcessExecuteFlags,
                                                  &dep_flags, sizeof(dep_flags) ) );
}

/**********************************************************************
 *           ApplicationRecoveryFinished     (KERNEL32.@)
 */
VOID WINAPI ApplicationRecoveryFinished(BOOL success)
{
    FIXME(": stub\n");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
}

/**********************************************************************
 *           ApplicationRecoveryInProgress     (KERNEL32.@)
 */
HRESULT WINAPI ApplicationRecoveryInProgress(PBOOL canceled)
{
    FIXME(":%p stub\n", canceled);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return E_FAIL;
}

/**********************************************************************
 *           RegisterApplicationRecoveryCallback     (KERNEL32.@)
 */
HRESULT WINAPI RegisterApplicationRecoveryCallback(APPLICATION_RECOVERY_CALLBACK callback, PVOID param, DWORD pingint, DWORD flags)
{
    FIXME("%p, %p, %ld, %ld: stub, faking success\n", callback, param, pingint, flags);
    return S_OK;
}

static SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *get_logical_processor_info(void)
{
    DWORD size = 0;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *info;

    GetLogicalProcessorInformationEx( RelationGroup, NULL, &size );
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return NULL;
    if (!(info = HeapAlloc( GetProcessHeap(), 0, size ))) return NULL;
    if (!GetLogicalProcessorInformationEx( RelationGroup, info, &size ))
    {
        HeapFree( GetProcessHeap(), 0, info );
        return NULL;
    }
    return info;
}


/***********************************************************************
 *           GetActiveProcessorGroupCount (KERNEL32.@)
 */
WORD WINAPI GetActiveProcessorGroupCount(void)
{
    WORD groups;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *info;

    TRACE("()\n");

    if (!(info = get_logical_processor_info())) return 0;

    groups = info->Group.ActiveGroupCount;

    HeapFree(GetProcessHeap(), 0, info);
    return groups;
}

/***********************************************************************
 *           GetActiveProcessorCount (KERNEL32.@)
 */
DWORD WINAPI GetActiveProcessorCount(WORD group)
{
    DWORD cpus = 0;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *info;

    TRACE("(0x%x)\n", group);

    if (!(info = get_logical_processor_info())) return 0;

    if (group == ALL_PROCESSOR_GROUPS)
    {
        for (group = 0; group < info->Group.ActiveGroupCount; group++)
            cpus += info->Group.GroupInfo[group].ActiveProcessorCount;
    }
    else
    {
        if (group < info->Group.ActiveGroupCount)
            cpus = info->Group.GroupInfo[group].ActiveProcessorCount;
    }

    HeapFree(GetProcessHeap(), 0, info);
    return cpus;
}

/***********************************************************************
 *           GetMaximumProcessorCount (KERNEL32.@)
 */
DWORD WINAPI GetMaximumProcessorCount(WORD group)
{
    DWORD cpus = 0;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *info;

    TRACE("(0x%x)\n", group);

    if (!(info = get_logical_processor_info())) return 0;

    if (group == ALL_PROCESSOR_GROUPS)
    {
        for (group = 0; group < info->Group.MaximumGroupCount; group++)
            cpus += info->Group.GroupInfo[group].MaximumProcessorCount;
    }
    else
    {
        if (group < info->Group.MaximumGroupCount)
            cpus = info->Group.GroupInfo[group].MaximumProcessorCount;
    }

    HeapFree(GetProcessHeap(), 0, info);
    return cpus;
}

/***********************************************************************
 *           GetMaximumProcessorGroupCount (KERNEL32.@)
 */
WORD WINAPI GetMaximumProcessorGroupCount(void)
{
    WORD groups;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *info;

    TRACE("()\n");

    if (!(info = get_logical_processor_info())) return 0;

    groups = info->Group.MaximumGroupCount;

    HeapFree(GetProcessHeap(), 0, info);
    return groups;
}

/***********************************************************************
 *           GetFirmwareEnvironmentVariableA     (KERNEL32.@)
 */
DWORD WINAPI GetFirmwareEnvironmentVariableA(LPCSTR name, LPCSTR guid, PVOID buffer, DWORD size)
{
    FIXME("stub: %s %s %p %lu\n", debugstr_a(name), debugstr_a(guid), buffer, size);
    SetLastError(ERROR_INVALID_FUNCTION);
    return 0;
}

/***********************************************************************
 *           GetFirmwareEnvironmentVariableW     (KERNEL32.@)
 */
DWORD WINAPI GetFirmwareEnvironmentVariableW(LPCWSTR name, LPCWSTR guid, PVOID buffer, DWORD size)
{
    FIXME("stub: %s %s %p %lu\n", debugstr_w(name), debugstr_w(guid), buffer, size);
    SetLastError(ERROR_INVALID_FUNCTION);
    return 0;
}

/***********************************************************************
 *           SetFirmwareEnvironmentVariableA     (KERNEL32.@)
 */
BOOL WINAPI SetFirmwareEnvironmentVariableA(const char *name, const char *guid, void *buffer, DWORD size)
{
    FIXME("stub: %s %s %p %lu\n", debugstr_a(name), debugstr_a(guid), buffer, size);
    SetLastError(ERROR_INVALID_FUNCTION);
    return FALSE;
}

/***********************************************************************
 *           SetFirmwareEnvironmentVariableW     (KERNEL32.@)
 */
BOOL WINAPI SetFirmwareEnvironmentVariableW(const WCHAR *name, const WCHAR *guid, void *buffer, DWORD size)
{
    FIXME("stub: %s %s %p %lu\n", debugstr_w(name), debugstr_w(guid), buffer, size);
    SetLastError(ERROR_INVALID_FUNCTION);
    return FALSE;
}

/***********************************************************************
 *           GetFirmwareType     (KERNEL32.@)
 */
BOOL WINAPI GetFirmwareType(FIRMWARE_TYPE *type)
{
    if (!type)
        return FALSE;

    *type = FirmwareTypeUnknown;
    return TRUE;
}

/**********************************************************************
 *           GetNumaNodeProcessorMask     (KERNEL32.@)
 */
BOOL WINAPI GetNumaNodeProcessorMask( UCHAR node, ULONGLONG *mask )
{
    SYSTEM_NUMA_INFORMATION info;
    NTSTATUS status;

    TRACE( "node %u, mask %p.\n", node, mask );

    if ((status = NtQuerySystemInformation( SystemNumaProcessorMap, &info, sizeof(info), NULL )))
        return set_ntstatus( status );

    if (node > info.HighestNodeNumber || info.ActiveProcessorsGroupAffinity[node].Group)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *mask = info.ActiveProcessorsGroupAffinity[node].Mask;
    return TRUE;
}

/**********************************************************************
 *           GetNumaAvailableMemoryNode     (KERNEL32.@)
 */
BOOL WINAPI GetNumaAvailableMemoryNode(UCHAR node, PULONGLONG available_bytes)
{
    FIXME("(%c %p): stub\n", node, available_bytes);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/**********************************************************************
 *           GetNumaAvailableMemoryNodeEx     (KERNEL32.@)
 */
BOOL WINAPI GetNumaAvailableMemoryNodeEx(USHORT node, PULONGLONG available_bytes)
{
    FIXME("(%hu %p): stub\n", node, available_bytes);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/***********************************************************************
 *           GetNumaProcessorNode (KERNEL32.@)
 */
BOOL WINAPI GetNumaProcessorNode( UCHAR processor, UCHAR *ret_node )
{
    PROCESSOR_NUMBER proc = { .Number = processor };
    USHORT node;
    BOOL ret;

    TRACE(" processor %u, ret_node %p.\n", processor, ret_node );

    ret = GetNumaProcessorNodeEx( &proc, &node );
    *ret_node = node;
    return ret;
}

/***********************************************************************
 *           GetNumaProcessorNodeEx (KERNEL32.@)
 */
BOOL WINAPI GetNumaProcessorNodeEx( PROCESSOR_NUMBER *processor, USHORT *node_number )
{
    SYSTEM_NUMA_INFORMATION info;
    NTSTATUS status;
    unsigned int i;
    GROUP_AFFINITY *a;

    TRACE( "processor %p, node_number %p.\n", processor, node_number );

    if ((status = NtQuerySystemInformation( SystemNumaProcessorMap, &info, sizeof(info), NULL )))
        return set_ntstatus( status );

    if (processor->Reserved || processor->Number >= sizeof(a->Mask) * 8) goto not_found;

    for (i = 0; i <= info.HighestNodeNumber; ++i)
    {
        a = &info.ActiveProcessorsGroupAffinity[i];
        if (a->Group == processor->Group && (a->Mask & ((ULONG_PTR)1 << processor->Number)))
        {
            *node_number = i;
            return TRUE;
        }
    }

not_found:
    *node_number = 0xffff;
    SetLastError( ERROR_INVALID_PARAMETER );
    return FALSE;
}

/***********************************************************************
 *           GetNumaProximityNode (KERNEL32.@)
 */
BOOL WINAPI GetNumaProximityNode( ULONG proximity_id, UCHAR *node_number )
{
    FIXME( "proximity_id %lu, node_number %p stub.\n", proximity_id, node_number );

    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/**********************************************************************
 *           GetProcessDEPPolicy     (KERNEL32.@)
 */
BOOL WINAPI GetProcessDEPPolicy(HANDLE process, LPDWORD flags, PBOOL permanent)
{
    ULONG dep_flags;

    TRACE("(%p %p %p)\n", process, flags, permanent);

    if (!set_ntstatus( NtQueryInformationProcess( GetCurrentProcess(), ProcessExecuteFlags,
                                                  &dep_flags, sizeof(dep_flags), NULL )))
        return FALSE;

    if (flags)
    {
        *flags = 0;
        if (dep_flags & MEM_EXECUTE_OPTION_DISABLE)
            *flags |= PROCESS_DEP_ENABLE;
        if (dep_flags & MEM_EXECUTE_OPTION_DISABLE_THUNK_EMULATION)
            *flags |= PROCESS_DEP_DISABLE_ATL_THUNK_EMULATION;
    }

    if (permanent) *permanent = (dep_flags & MEM_EXECUTE_OPTION_PERMANENT) != 0;
    return TRUE;
}

/***********************************************************************
 *           UnregisterApplicationRestart       (KERNEL32.@)
 */
HRESULT WINAPI UnregisterApplicationRestart(void)
{
    FIXME(": stub\n");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return S_OK;
}

/***********************************************************************
 *           CreateUmsCompletionList   (KERNEL32.@)
 */
BOOL WINAPI CreateUmsCompletionList(PUMS_COMPLETION_LIST *list)
{
    FIXME( "%p: stub\n", list );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           CreateUmsThreadContext   (KERNEL32.@)
 */
BOOL WINAPI CreateUmsThreadContext(PUMS_CONTEXT *ctx)
{
    FIXME( "%p: stub\n", ctx );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           DeleteUmsCompletionList   (KERNEL32.@)
 */
BOOL WINAPI DeleteUmsCompletionList(PUMS_COMPLETION_LIST list)
{
    FIXME( "%p: stub\n", list );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           DeleteUmsThreadContext   (KERNEL32.@)
 */
BOOL WINAPI DeleteUmsThreadContext(PUMS_CONTEXT ctx)
{
    FIXME( "%p: stub\n", ctx );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           DequeueUmsCompletionListItems   (KERNEL32.@)
 */
BOOL WINAPI DequeueUmsCompletionListItems(void *list, DWORD timeout, PUMS_CONTEXT *ctx)
{
    FIXME( "%p,%08lx,%p: stub\n", list, timeout, ctx );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           EnterUmsSchedulingMode   (KERNEL32.@)
 */
BOOL WINAPI EnterUmsSchedulingMode(UMS_SCHEDULER_STARTUP_INFO *info)
{
    FIXME( "%p: stub\n", info );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           ExecuteUmsThread   (KERNEL32.@)
 */
BOOL WINAPI ExecuteUmsThread(PUMS_CONTEXT ctx)
{
    FIXME( "%p: stub\n", ctx );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           GetCurrentUmsThread   (KERNEL32.@)
 */
PUMS_CONTEXT WINAPI GetCurrentUmsThread(void)
{
    FIXME( "stub\n" );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           GetNextUmsListItem   (KERNEL32.@)
 */
PUMS_CONTEXT WINAPI GetNextUmsListItem(PUMS_CONTEXT ctx)
{
    FIXME( "%p: stub\n", ctx );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return NULL;
}

/***********************************************************************
 *           GetUmsCompletionListEvent   (KERNEL32.@)
 */
BOOL WINAPI GetUmsCompletionListEvent(PUMS_COMPLETION_LIST list, HANDLE *event)
{
    FIXME( "%p,%p: stub\n", list, event );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           QueryUmsThreadInformation   (KERNEL32.@)
 */
BOOL WINAPI QueryUmsThreadInformation(PUMS_CONTEXT ctx, UMS_THREAD_INFO_CLASS class,
                                       void *buf, ULONG length, ULONG *ret_length)
{
    FIXME( "%p,%08x,%p,%08lx,%p: stub\n", ctx, class, buf, length, ret_length );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           SetUmsThreadInformation   (KERNEL32.@)
 */
BOOL WINAPI SetUmsThreadInformation(PUMS_CONTEXT ctx, UMS_THREAD_INFO_CLASS class,
                                     void *buf, ULONG length)
{
    FIXME( "%p,%08x,%p,%08lx: stub\n", ctx, class, buf, length );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

/***********************************************************************
 *           UmsThreadYield   (KERNEL32.@)
 */
BOOL WINAPI UmsThreadYield(void *param)
{
    FIXME( "%p: stub\n", param );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

BOOL WINAPI ExitVDM(BOOL is_wow, ULONG i_wow_task)
{
    TRACE("(%d, %lu)\n", is_wow, i_wow_task);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI GetNextVDMCommand(void *vdm_info)
{
    TRACE("(%p)\n", vdm_info);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

DWORD WINAPI GetVDMCurrentDirectories(ULONG len, LPSTR buf)
{
    TRACE("(%lu, %p)\n", len, buf);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

BOOL WINAPI SetVDMCurrentDirectories(ULONG len, LPSTR buf)
{
    TRACE("(%lu, %p)\n", len, buf);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

void WINAPI RegisterWowBaseHandlers(void *handlers)
{
    TRACE("(%p)\n", handlers);
}

BOOL WINAPI RegisterWowExec(HANDLE hwnd)
{
    TRACE("(%p)\n", hwnd);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI VDMOperationStarted(BOOL is_wow)
{
    TRACE("(%d)\n", is_wow);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}


/***********************************************************************
 *           CreateJobSet   (KERNEL32.@)
 */
BOOL WINAPI CreateJobSet(ULONG num_jobs, void *user_job_set, ULONG flags)
{
    TRACE("(%lu, %p, 0x%08lx)\n", num_jobs, user_job_set, flags);
    if (!user_job_set && num_jobs)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *           FreeMemoryJobObject   (KERNEL32.@)
 */
void WINAPI FreeMemoryJobObject(void *buffer)
{
    HeapFree(GetProcessHeap(), 0, buffer);
}

/***********************************************************************
 *           QueryIoRateControlInformationJobObject   (KERNEL32.@)
 */
DWORD WINAPI QueryIoRateControlInformationJobObject(HANDLE job, PCWSTR volume_name,
                                                    void **info_blocks, ULONG *info_block_count)
{
    TRACE("(%p, %s, %p, %p)\n", job, debugstr_w(volume_name), info_blocks, info_block_count);
    if (!info_blocks || !info_block_count) return ERROR_INVALID_PARAMETER;
    *info_blocks = NULL;
    *info_block_count = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           SetIoRateControlInformationJobObject   (KERNEL32.@)
 */
DWORD WINAPI SetIoRateControlInformationJobObject(HANDLE job, void *info)
{
    TRACE("(%p, %p)\n", job, info);
    if (!info) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

static ULONG complus_package_status;

/***********************************************************************
 *           GetComPlusPackageInstallStatus   (KERNEL32.@)
 */
ULONG WINAPI GetComPlusPackageInstallStatus(void)
{
    return complus_package_status;
}

/***********************************************************************
 *           SetComPlusPackageInstallStatus   (KERNEL32.@)
 */
BOOL WINAPI SetComPlusPackageInstallStatus(ULONG flags)
{
    complus_package_status = flags;
    return TRUE;
}

/***********************************************************************
 *           UnregisterApplicationRecoveryCallback   (KERNEL32.@)
 */
HRESULT WINAPI UnregisterApplicationRecoveryCallback(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *           CheckElevationEnabled   (KERNEL32.@)
 */
DWORD WINAPI CheckElevationEnabled(BOOL *enabled)
{
    TRACE("(%p)\n", enabled);
    if (!enabled) return ERROR_INVALID_PARAMETER;
    *enabled = FALSE;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           BaseIsDosApplication   (KERNEL32.@)
 */
ULONG WINAPI BaseIsDosApplication(PUNICODE_STRING path, NTSTATUS status)
{
    TRACE("(%p, 0x%08lx)\n", path, status);
    return 0;
}

/***********************************************************************
 *           Process Creation / Elevation / AppCompat / VDM / SxS / Virtualization Helpers
 */
NTSTATUS WINAPI BaseCheckElevation( HANDLE process, LPCWSTR path, HANDLE file, DWORD flags,
                                    DWORD *reason, void *p6, void *p7, void *p8,
                                    void *p9, void *p10, void *p11, void *p12 )
{
    TRACE( "(%p, %s, %p, %#lx, %p)\n", process, debugstr_w(path), file, flags, reason );
    if (reason) *reason = 0;
    return STATUS_SUCCESS;
}

BOOL WINAPI BaseDestroyVDMEnvironment( ANSI_STRING *ansi_env, UNICODE_STRING *unicode_env )
{
    TRACE( "(%p, %p)\n", ansi_env, unicode_env );
    if (ansi_env && ansi_env->Buffer) RtlFreeHeap( GetProcessHeap(), 0, ansi_env->Buffer );
    if (unicode_env && unicode_env->Buffer) RtlFreeHeap( GetProcessHeap(), 0, unicode_env->Buffer );
    return TRUE;
}

NTSTATUS WINAPI BaseElevationPostProcessing( DWORD flags, ULONG_PTR proc_id, HANDLE process )
{
    TRACE( "(%#lx, %Ix, %p)\n", flags, proc_id, process );
    return STATUS_SUCCESS;
}

BOOL WINAPI BaseGenerateAppCompatData( LPCWSTR path, LPCWSTR env, void *p3, void *p4, void **data, DWORD *size )
{
    TRACE( "(%s, %p, %p, %p, %p, %p)\n", debugstr_w(path), env, p3, p4, data, size );
    if (data) *data = NULL;
    if (size) *size = 0;
    return TRUE;
}

NTSTATUS WINAPI BaseMarkProcessTokenForInstallers( HANDLE token, void *p2, void *p3, void *p4,
                                                   void *p5, void *p6, void *p7 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %p)\n", token, p2, p3, p4, p5, p6, p7 );
    return STATUS_SUCCESS;
}

BOOL WINAPI BaseUpdateVDMEntry( ULONG index, HANDLE *wait_handle, ULONG binary_type, ULONG vdm_task )
{
    TRACE( "(%lu, %p, %lu, %lu)\n", index, wait_handle, binary_type, vdm_task );
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return FALSE;
}

void WINAPI BaseWriteErrorElevationRequiredEvent( void )
{
    TRACE( "()\n" );
}

NTSTATUS WINAPI BasepAppContainerEnvironmentExtension( PSID sid, void *env, void **out_env )
{
    TRACE( "(%p, %p, %p)\n", sid, env, out_env );
    if (out_env) *out_env = NULL;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BasepAppXExtension( void *p1, void *p2, void *p3, void *p4, void *p5, void *p6 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6 );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BasepBrokerSandboxedCreateProcess( void *ctx )
{
    TRACE( "(%p)\n", ctx );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI BasepCheckAppCompat( void *p1, void *p2, void *p3, void *p4 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BasepCheckWebBladeHashes( HANDLE file )
{
    TRACE( "(%p)\n", file );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BasepCheckWinSaferRestrictions( HANDLE token, LPCWSTR path, HANDLE file, void *reserved )
{
    TRACE( "(%p, %s, %p, %p)\n", token, debugstr_w(path), file, reserved );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BasepConstructSxsCreateProcessMessage( void *p1, void *p2, void *p3, void *p4, void *p5,
                                                       void *p6, void *p7, void *p8, void *p9, void *p10,
                                                       void *p11, void *p12, void *p13, void *p14, void *p15,
                                                       void *p16, void *p17, void *p18, void *p19, void *p20 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI BasepCreateProcessAsUserInsideSecurityEnvironment( void *p1, void *p2, void *p3 )
{
    TRACE( "(%p, %p, %p)\n", p1, p2, p3 );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI BasepFinishPackageActivation( void *p1, void *p2, void *p3, void *p4,
                                              void *p5, void *p6, void *p7 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6, p7 );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI BasepFinishPackageActivationForSxS( void *p1, void *p2, void *p3,
                                                    void *p4, void *p5, void *p6 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6 );
    return STATUS_SUCCESS;
}

void WINAPI BasepFreeActivationTokenInfo( void *info )
{
    TRACE( "(%p)\n", info );
}

void WINAPI BasepFreeAppCompatData( void *compat_data, void *sxs_data, void *fusion_data )
{
    TRACE( "(%p, %p, %p)\n", compat_data, sxs_data, fusion_data );
    if (compat_data) RtlFreeHeap( GetProcessHeap(), 0, compat_data );
    if (sxs_data) RtlFreeHeap( GetProcessHeap(), 0, sxs_data );
    if (fusion_data) RtlFreeHeap( GetProcessHeap(), 0, fusion_data );
}

BOOL WINAPI BasepGetAppCompatData( void *p1, void *p2, void *p3, void *p4, void *p5,
                                   void *p6, void *p7, void *p8, void *p9, void *p10,
                                   void *p11, void *p12, void *p13, void *p14, void *p15 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
    return FALSE;
}

NTSTATUS WINAPI BasepGetExeArchType( USHORT *arch, HANDLE file, LPCWSTR path )
{
    TRACE( "(%p, %p, %s)\n", arch, file, debugstr_w(path) );
    if (arch) *arch = IMAGE_FILE_MACHINE_UNKNOWN;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI BasepGetPackageActivationTokenForFilePath( LPCWSTR path, HANDLE token, void **out_info )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(path), token, out_info );
    if (out_info) *out_info = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BasepGetPackageActivationTokenForFilePath2( LPCWSTR path, HANDLE token, void **out_info )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(path), token, out_info );
    if (out_info) *out_info = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BasepGetPackageActivationTokenForSxS( void *p1, HANDLE token, void **out_info )
{
    TRACE( "(%p, %p, %p)\n", p1, token, out_info );
    if (out_info) *out_info = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BasepGetPackageActivationTokenForSxS2( void *p1, HANDLE token, void **out_info )
{
    TRACE( "(%p, %p, %p)\n", p1, token, out_info );
    if (out_info) *out_info = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI BasepGetPackageActivationTokenForSxS3( void *p1, HANDLE token, DWORD flags, void **out_info )
{
    TRACE( "(%p, %p, %#lx, %p)\n", p1, token, flags, out_info );
    if (out_info) *out_info = NULL;
    return STATUS_NOT_FOUND;
}

BOOL WINAPI BasepInitAppCompatData( HANDLE process, void *data, SIZE_T size )
{
    TRACE( "(%p, %p, %Iu)\n", process, data, size );
    return TRUE;
}

NTSTATUS WINAPI BasepIsProcessAllowed( LPCWSTR app_name )
{
    TRACE( "(%s)\n", debugstr_w(app_name) );
    return STATUS_SUCCESS;
}

HRESULT WINAPI BasepNotifyLoadStringResource( HMODULE module, LPCWSTR str, HANDLE handle, DWORD flags )
{
    TRACE( "(%p, %s, %p, %#lx)\n", module, debugstr_w(str), handle, flags );
    return E_NOTIMPL;
}

NTSTATUS WINAPI BasepProcessInvalidImage( NTSTATUS status, HANDLE token, LPCWSTR path, LPCWSTR *p4,
                                          void *p5, void *p6, void *p7, void *p8, void *p9,
                                          void *p10, void *p11, void *p12, void *p13, void *p14,
                                          void *p15, void *p16, void *p17, void *p18, void *p19,
                                          void *p20, void *p21 )
{
    TRACE( "(%#lx, %p, %s)\n", status, token, debugstr_w(path) );
    return status ? status : STATUS_INVALID_IMAGE_FORMAT;
}

BOOL WINAPI BasepQueryAppCompat( void *p1, void *p2, void *p3, void *p4, void *p5, void *p6,
                                 void *p7, void *p8, void *p9, void *p10, void *p11, void *p12,
                                 void *p13, void *p14, void *p15, void *p16, void *p17, void *p18 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
    return FALSE;
}

void WINAPI BasepReleaseSxsCreateProcessUtilityStruct( void *sxs_struct )
{
    TRACE( "(%p)\n", sxs_struct );
}

BOOL WINAPI BasepSandboxEngineCreateProcessHooks_IsSandboxedLaunchSignaled( void )
{
    TRACE( "()\n" );
    return FALSE;
}

NTSTATUS WINAPI BasepSandboxEngineCreateProcessHooks_SetMsixPackageSignal( void *p1, void *p2, void *p3,
                                                                           void *p4, void *p5 )
{
    TRACE( "(%p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5 );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI CheckElevation( LPCWSTR app_name, DWORD *flags, HANDLE token, DWORD *run_level, DWORD *reason )
{
    TRACE( "(%s, %p, %p, %p, %p)\n", debugstr_w(app_name), flags, token, run_level, reason );
    if (run_level) *run_level = 0;
    if (reason) *reason = 0;
    return STATUS_SUCCESS;
}

BOOL WINAPI NtVdm64CreateProcessInternalW( HANDLE token, LPCWSTR app_name, LPWSTR cmd_line,
                                           LPSECURITY_ATTRIBUTES proc_attr, LPSECURITY_ATTRIBUTES thread_attr,
                                           BOOL inherit, DWORD flags, LPVOID env, LPCWSTR cur_dir,
                                           LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi, PHANDLE new_token )
{
    TRACE( "(%p, %s, %s)\n", token, debugstr_w(app_name), debugstr_w(cmd_line) );
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

void WINAPI RaiseInvalid16BitExeError( const UNICODE_STRING *path )
{
    TRACE( "(%p)\n", path );
    SetLastError( ERROR_BAD_EXE_FORMAT );
}

/***********************************************************************
 *           Package Virtualization Context APIs
 */
HRESULT WINAPI ActivatePackageVirtualizationContext( HANDLE context, ULONG_PTR *cookie )
{
    TRACE( "(%p, %p)\n", context, cookie );
    if (cookie) *cookie = 0;
    if (!context || !cookie) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI CreatePackageVirtualizationContext( LPCWSTR package_family_name, HANDLE *context )
{
    TRACE( "(%s, %p)\n", debugstr_w(package_family_name), context );
    if (context) *context = NULL;
    if (!package_family_name || !context) return E_INVALIDARG;
    return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );
}

void WINAPI DeactivatePackageVirtualizationContext( ULONG_PTR cookie )
{
    TRACE( "(%Ix)\n", cookie );
}

HRESULT WINAPI DuplicatePackageVirtualizationContext( HANDLE source, HANDLE *dest )
{
    TRACE( "(%p, %p)\n", source, dest );
    if (dest) *dest = NULL;
    if (!source || !dest) return E_INVALIDARG;
    return E_NOTIMPL;
}

HANDLE WINAPI GetCurrentPackageVirtualizationContext( void )
{
    TRACE( "()\n" );
    return NULL;
}

HRESULT WINAPI GetProcessesInVirtualizationContext( LPCWSTR package_family_name, UINT32 *count, DWORD **processes )
{
    TRACE( "(%s, %p, %p)\n", debugstr_w(package_family_name), count, processes );
    if (count) *count = 0;
    if (processes) *processes = NULL;
    if (!package_family_name || !count || !processes) return E_INVALIDARG;
    return S_OK;
}

void WINAPI ReleasePackageVirtualizationContext( HANDLE context )
{
    TRACE( "(%p)\n", context );
}
