/*
 * Task Scheduler Client (schedcli.dll)
 *
 * Copyright 2026 Wine contributors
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmapibuf.h"
#include "lmat.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(schedcli);

#ifndef APE_AT_ID_NOT_FOUND
#define APE_AT_ID_NOT_FOUND 3806
#endif

#define MAX_JOB_TIME_MS (24U * 60U * 60U * 1000U)

struct at_job_entry
{
    struct list entry;
    DWORD job_id;
    DWORD_PTR job_time;
    DWORD days_of_month;
    UCHAR days_of_week;
    UCHAR flags;
    WCHAR *command;
};

static CRITICAL_SECTION job_cs;
static CRITICAL_SECTION_DEBUG job_cs_debug =
{
    0, 0, &job_cs,
    { &job_cs_debug.ProcessLocksList, &job_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": job_cs") }
};
static CRITICAL_SECTION job_cs = { &job_cs_debug, -1, 0, 0, 0, 0 };

static struct list job_list = LIST_INIT(job_list);
static DWORD next_job_id = 1;

static BOOL is_local_server(LPCWSTR servername)
{
    WCHAR computer_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(computer_name);
    const WCHAR *name;

    if (!servername || !servername[0])
        return TRUE;

    name = servername;
    if (name[0] == '\\' && name[1] == '\\')
        name += 2;

    if (!wcscmp(name, L".") || !_wcsicmp(name, L"localhost"))
        return TRUE;

    if (GetComputerNameW(computer_name, &len) && !_wcsicmp(name, computer_name))
        return TRUE;

    return FALSE;
}

static void free_all_jobs(void)
{
    struct at_job_entry *job, *next;

    EnterCriticalSection(&job_cs);
    LIST_FOR_EACH_ENTRY_SAFE(job, next, &job_list, struct at_job_entry, entry)
    {
        list_remove(&job->entry);
        free(job->command);
        free(job);
    }
    LeaveCriticalSection(&job_cs);
}

NET_API_STATUS WINAPI NetScheduleJobAdd(LPCWSTR servername, LPBYTE bufptr, LPDWORD jobid)
{
    const AT_INFO *info;
    struct at_job_entry *job;
    size_t cmd_len;

    TRACE("(%s, %p, %p)\n", debugstr_w(servername), bufptr, jobid);

    if (!bufptr || !jobid)
        return ERROR_INVALID_PARAMETER;

    *jobid = 0;

    if (!is_local_server(servername))
        return ERROR_BAD_NETPATH;

    info = (const AT_INFO *)bufptr;
    if (!info->Command || !info->Command[0])
        return ERROR_INVALID_PARAMETER;

    if (info->JobTime >= MAX_JOB_TIME_MS)
        return ERROR_INVALID_PARAMETER;

    if (info->Flags & ~JOB_INPUT_FLAGS)
        return ERROR_INVALID_PARAMETER;

    job = calloc(1, sizeof(*job));
    if (!job)
        return ERROR_NOT_ENOUGH_MEMORY;

    cmd_len = wcslen(info->Command) + 1;
    job->command = malloc(cmd_len * sizeof(WCHAR));
    if (!job->command)
    {
        free(job);
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    memcpy(job->command, info->Command, cmd_len * sizeof(WCHAR));

    job->job_time = info->JobTime;
    job->days_of_month = info->DaysOfMonth;
    job->days_of_week = info->DaysOfWeek;
    job->flags = info->Flags & (JOB_RUN_PERIODICALLY | JOB_NONINTERACTIVE);

    EnterCriticalSection(&job_cs);
    job->job_id = next_job_id++;
    list_add_tail(&job_list, &job->entry);
    *jobid = job->job_id;
    LeaveCriticalSection(&job_cs);

    return NERR_Success;
}

NET_API_STATUS WINAPI NetScheduleJobDel(LPCWSTR servername, DWORD minjobid, DWORD maxjobid)
{
    struct at_job_entry *job, *next;
    BOOL deleted = FALSE;

    TRACE("(%s, %lu, %lu)\n", debugstr_w(servername), minjobid, maxjobid);

    if (minjobid > maxjobid)
        return ERROR_INVALID_PARAMETER;

    if (!is_local_server(servername))
        return ERROR_BAD_NETPATH;

    EnterCriticalSection(&job_cs);
    LIST_FOR_EACH_ENTRY_SAFE(job, next, &job_list, struct at_job_entry, entry)
    {
        if (job->job_id >= minjobid && job->job_id <= maxjobid)
        {
            list_remove(&job->entry);
            free(job->command);
            free(job);
            deleted = TRUE;
        }
    }
    LeaveCriticalSection(&job_cs);

    return deleted ? NERR_Success : APE_AT_ID_NOT_FOUND;
}

NET_API_STATUS WINAPI NetScheduleJobEnum(LPCWSTR servername, LPBYTE *bufptr, DWORD prefmaxlen,
                                         LPDWORD entriesread, LPDWORD totalentries, LPDWORD resumehandle)
{
    struct at_job_entry *job;
    DWORD total = 0, count = 0, skip = 0, idx = 0;
    size_t total_bytes = 0, string_bytes = 0;
    AT_ENUM *out_entries = NULL;
    WCHAR *str_cursor;
    NET_API_STATUS status;

    TRACE("(%s, %p, %lu, %p, %p, %p)\n", debugstr_w(servername), bufptr, prefmaxlen,
          entriesread, totalentries, resumehandle);

    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;

    *bufptr = NULL;
    *entriesread = 0;
    *totalentries = 0;

    if (!is_local_server(servername))
        return ERROR_BAD_NETPATH;

    if (resumehandle)
        skip = *resumehandle;

    EnterCriticalSection(&job_cs);

    LIST_FOR_EACH_ENTRY(job, &job_list, struct at_job_entry, entry)
    {
        if (idx++ < skip)
            continue;
        total++;
        string_bytes += (wcslen(job->command) + 1) * sizeof(WCHAR);
    }

    *totalentries = total;

    if (total == 0)
    {
        if (resumehandle)
            *resumehandle = 0;
        LeaveCriticalSection(&job_cs);
        return NERR_Success;
    }

    total_bytes = total * sizeof(AT_ENUM) + string_bytes;
    if (prefmaxlen != MAX_PREFERRED_LENGTH && total_bytes > prefmaxlen)
    {
        /* Fit as many entries as prefmaxlen allows */
        size_t used = 0;
        count = 0;
        idx = 0;
        LIST_FOR_EACH_ENTRY(job, &job_list, struct at_job_entry, entry)
        {
            size_t entry_size;
            if (idx++ < skip)
                continue;
            entry_size = sizeof(AT_ENUM) + (wcslen(job->command) + 1) * sizeof(WCHAR);
            if (used + entry_size > prefmaxlen)
                break;
            used += entry_size;
            count++;
        }
        if (count == 0)
        {
            LeaveCriticalSection(&job_cs);
            return ERROR_MORE_DATA;
        }
        total_bytes = used;
    }
    else
    {
        count = total;
    }

    status = NetApiBufferAllocate((DWORD)total_bytes, (void **)&out_entries);
    if (status != NERR_Success)
    {
        LeaveCriticalSection(&job_cs);
        return status;
    }

    str_cursor = (WCHAR *)(out_entries + count);
    idx = 0;
    total = 0;
    LIST_FOR_EACH_ENTRY(job, &job_list, struct at_job_entry, entry)
    {
        size_t len;
        if (idx++ < skip)
            continue;
        if (total >= count)
            break;
        out_entries[total].JobId = job->job_id;
        out_entries[total].JobTime = job->job_time;
        out_entries[total].DaysOfMonth = job->days_of_month;
        out_entries[total].DaysOfWeek = job->days_of_week;
        out_entries[total].Flags = job->flags;
        len = wcslen(job->command) + 1;
        memcpy(str_cursor, job->command, len * sizeof(WCHAR));
        out_entries[total].Command = str_cursor;
        str_cursor += len;
        total++;
    }

    *bufptr = (LPBYTE)out_entries;
    *entriesread = count;

    if (count < *totalentries)
    {
        if (resumehandle)
            *resumehandle = skip + count;
        LeaveCriticalSection(&job_cs);
        return ERROR_MORE_DATA;
    }

    if (resumehandle)
        *resumehandle = 0;

    LeaveCriticalSection(&job_cs);
    return NERR_Success;
}

NET_API_STATUS WINAPI NetScheduleJobGetInfo(LPCWSTR servername, DWORD jobid, LPBYTE *bufptr)
{
    struct at_job_entry *job;
    AT_INFO *out_info = NULL;
    NET_API_STATUS status = APE_AT_ID_NOT_FOUND;

    TRACE("(%s, %lu, %p)\n", debugstr_w(servername), jobid, bufptr);

    if (!bufptr)
        return ERROR_INVALID_PARAMETER;

    *bufptr = NULL;

    if (!is_local_server(servername))
        return ERROR_BAD_NETPATH;

    EnterCriticalSection(&job_cs);
    LIST_FOR_EACH_ENTRY(job, &job_list, struct at_job_entry, entry)
    {
        if (job->job_id == jobid)
        {
            size_t len = wcslen(job->command) + 1;
            size_t bytes = sizeof(AT_INFO) + len * sizeof(WCHAR);
            status = NetApiBufferAllocate((DWORD)bytes, (void **)&out_info);
            if (status == NERR_Success)
            {
                WCHAR *cmd_dst = (WCHAR *)(out_info + 1);
                out_info->JobTime = job->job_time;
                out_info->DaysOfMonth = job->days_of_month;
                out_info->DaysOfWeek = job->days_of_week;
                out_info->Flags = job->flags;
                memcpy(cmd_dst, job->command, len * sizeof(WCHAR));
                out_info->Command = cmd_dst;
                *bufptr = (LPBYTE)out_info;
            }
            break;
        }
    }
    LeaveCriticalSection(&job_cs);

    return status;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
            free_all_jobs();
        break;
    }
    return TRUE;
}
