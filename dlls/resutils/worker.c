/*
 * Cluster worker thread utilities (resutils.dll)
 *
 * Copyright 2026 Wine Project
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

#include "resutils_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(resutils);

static CRITICAL_SECTION worker_cs;
static CRITICAL_SECTION_DEBUG worker_cs_debug =
{
    0, 0, &worker_cs,
    { &worker_cs_debug.ProcessLocksList, &worker_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": worker_cs") }
};
static CRITICAL_SECTION worker_cs = { &worker_cs_debug, -1, 0, 0, 0, 0 };

struct worker_start_context
{
    PCLUS_WORKER          worker;
    PWORKER_START_ROUTINE start_routine;
    PVOID                 parameter;
};

DWORD WINAPI ClusWorkerStart(PVOID lpContext)
{
    struct worker_start_context *ctx = lpContext;
    PCLUS_WORKER worker;
    PWORKER_START_ROUTINE start_routine;
    PVOID parameter;

    TRACE("(%p)\n", lpContext);

    if (!ctx)
        return ERROR_INVALID_PARAMETER;

    worker = ctx->worker;
    start_routine = ctx->start_routine;
    parameter = ctx->parameter;
    LocalFree(ctx);

    if (!start_routine)
        return ERROR_INVALID_PARAMETER;

    return start_routine(worker, parameter);
}

DWORD WINAPI ClusWorkerCreate(PCLUS_WORKER lpWorker, PWORKER_START_ROUTINE lpStartAddress, PVOID lpParameter)
{
    struct worker_start_context *ctx;
    HANDLE thread;
    DWORD thread_id;

    TRACE("(%p, %p, %p)\n", lpWorker, lpStartAddress, lpParameter);

    if (!lpWorker || !lpStartAddress)
        return ERROR_INVALID_PARAMETER;

    ctx = LocalAlloc(LPTR, sizeof(*ctx));
    if (!ctx)
        return ERROR_NOT_ENOUGH_MEMORY;

    ctx->worker = lpWorker;
    ctx->start_routine = lpStartAddress;
    ctx->parameter = lpParameter;

    lpWorker->hThread = NULL;
    lpWorker->Terminate = FALSE;

    thread = CreateThread(NULL, 0, ClusWorkerStart, ctx, CREATE_SUSPENDED, &thread_id);
    if (!thread)
    {
        DWORD err = GetLastError();
        LocalFree(ctx);
        return err ? err : ERROR_NOT_ENOUGH_MEMORY;
    }

    EnterCriticalSection(&worker_cs);
    lpWorker->hThread = thread;
    LeaveCriticalSection(&worker_cs);

    if (ResumeThread(thread) == (DWORD)-1)
    {
        DWORD err = GetLastError();
        EnterCriticalSection(&worker_cs);
        lpWorker->hThread = NULL;
        LeaveCriticalSection(&worker_cs);
        TerminateThread(thread, 0);
        CloseHandle(thread);
        LocalFree(ctx);
        return err ? err : ERROR_GEN_FAILURE;
    }

    return ERROR_SUCCESS;
}

BOOL WINAPI ClusWorkerCheckTerminate(PCLUS_WORKER lpWorker)
{
    TRACE("(%p)\n", lpWorker);

    if (!lpWorker)
        return FALSE;

    return lpWorker->Terminate;
}

DWORD WINAPI ClusWorkerTerminateEx(PCLUS_WORKER ClusWorker, DWORD TimeoutInMilliseconds, BOOL WaitOnly)
{
    HANDLE thread;
    DWORD wait_res;

    TRACE("(%p, %lu, %d)\n", ClusWorker, TimeoutInMilliseconds, WaitOnly);

    if (!ClusWorker)
        return ERROR_SUCCESS;

    EnterCriticalSection(&worker_cs);
    thread = ClusWorker->hThread;
    if (!thread)
    {
        LeaveCriticalSection(&worker_cs);
        return ERROR_SUCCESS;
    }

    if (!WaitOnly)
        ClusWorker->Terminate = TRUE;
    LeaveCriticalSection(&worker_cs);

    wait_res = WaitForSingleObject(thread, TimeoutInMilliseconds);
    if (wait_res == WAIT_OBJECT_0)
    {
        EnterCriticalSection(&worker_cs);
        if (ClusWorker->hThread == thread)
        {
            CloseHandle(thread);
            ClusWorker->hThread = NULL;
            ClusWorker->Terminate = FALSE;
        }
        LeaveCriticalSection(&worker_cs);
        return ERROR_SUCCESS;
    }

    if (wait_res == WAIT_TIMEOUT)
        return ERROR_TIMEOUT;

    return GetLastError();
}

void WINAPI ClusWorkerTerminate(PCLUS_WORKER lpWorker)
{
    TRACE("(%p)\n", lpWorker);
    ClusWorkerTerminateEx(lpWorker, INFINITE, FALSE);
}

DWORD WINAPI ClusWorkersTerminate(PCLUS_WORKER *ClusWorkers, const size_t ClusWorkersCount,
                                  DWORD TimeoutInMilliseconds, BOOL WaitOnly)
{
    ULONGLONG start_tick;
    DWORD ret = ERROR_SUCCESS;
    size_t i;

    TRACE("(%p, %Iu, %lu, %d)\n", ClusWorkers, ClusWorkersCount, TimeoutInMilliseconds, WaitOnly);

    if (!ClusWorkers || !ClusWorkersCount)
        return ERROR_SUCCESS;

    if (!WaitOnly)
    {
        EnterCriticalSection(&worker_cs);
        for (i = 0; i < ClusWorkersCount; i++)
        {
            if (ClusWorkers[i] && ClusWorkers[i]->hThread)
                ClusWorkers[i]->Terminate = TRUE;
        }
        LeaveCriticalSection(&worker_cs);
    }

    start_tick = GetTickCount64();

    for (i = 0; i < ClusWorkersCount; i++)
    {
        DWORD remaining;
        DWORD err;

        if (!ClusWorkers[i] || !ClusWorkers[i]->hThread)
            continue;

        if (TimeoutInMilliseconds == INFINITE)
        {
            remaining = INFINITE;
        }
        else
        {
            ULONGLONG elapsed = GetTickCount64() - start_tick;
            remaining = (elapsed >= TimeoutInMilliseconds) ? 0 : (DWORD)(TimeoutInMilliseconds - elapsed);
        }

        err = ClusWorkerTerminateEx(ClusWorkers[i], remaining, TRUE);
        if (err != ERROR_SUCCESS && ret == ERROR_SUCCESS)
            ret = err;
    }

    return ret;
}
