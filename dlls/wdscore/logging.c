/*
 * Windows Deployment Services Core (wdscore.dll) - Logging, PartialMsg & Tasks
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

#include "wdscore_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wdscore);

#define MAX_TASK_DEPTH 32
#define MAX_LOG_PROVIDERS 32

typedef struct _MINOR_TASK
{
    LPWSTR name_w;
    LPSTR  name_a;
} MINOR_TASK;

typedef struct _MAJOR_TASK
{
    LPWSTR name_w;
    LPSTR  name_a;
    MINOR_TASK *minors[MAX_TASK_DEPTH];
    DWORD minor_count;
} MAJOR_TASK;

typedef struct _TASK_STACK
{
    MAJOR_TASK *majors[MAX_TASK_DEPTH];
    DWORD major_count;
} TASK_STACK;

typedef struct _WDS_LOG_INSTANCE
{
    DWORD magic;
    DWORD flags;
    LPWSTR log_path;
} WDS_LOG_INSTANCE;

typedef struct _WDS_LOG_PROVIDER_ENTRY
{
    BOOL in_use;
    GUID guid;
    PVOID factory;
} WDS_LOG_PROVIDER_ENTRY;

#define WDS_LOG_MAGIC 0x5744534c /* 'WDSL' */

static CRITICAL_SECTION g_log_cs;
static BOOL g_log_cs_init = FALSE;
static DWORD g_partial_msg_tls = TLS_OUT_OF_INDEXES;
static DWORD g_task_stack_tls = TLS_OUT_OF_INDEXES;
static WDS_LOG_INSTANCE *g_setup_log = NULL;
static DWORD g_assert_flags = 0;
static BOOL g_stock_providers_reg = FALSE;
static WDS_LOG_PROVIDER_ENTRY g_providers[MAX_LOG_PROVIDERS];

static LPWSTR alloc_wstr_copy(LPCWSTR s)
{
    DWORD bytes;
    LPWSTR out;

    if (!s)
        s = L"";
    bytes = (lstrlenW(s) + 1) * sizeof(WCHAR);
    out = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (out)
        memcpy(out, s, bytes);
    return out;
}

static LPSTR alloc_astr_from_wstr(LPCWSTR s)
{
    int len;
    LPSTR out;

    if (!s)
        s = L"";
    len = WideCharToMultiByte(CP_ACP, 0, s, -1, NULL, 0, NULL, NULL);
    if (len <= 0)
        len = 1;
    out = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len);
    if (out)
        WideCharToMultiByte(CP_ACP, 0, s, -1, out, len, NULL, NULL);
    return out;
}

static void free_minor_task(MINOR_TASK *m)
{
    if (!m)
        return;
    HeapFree(GetProcessHeap(), 0, m->name_w);
    HeapFree(GetProcessHeap(), 0, m->name_a);
    HeapFree(GetProcessHeap(), 0, m);
}

static void free_major_task(MAJOR_TASK *maj)
{
    DWORD i;

    if (!maj)
        return;
    for (i = 0; i < maj->minor_count; i++)
        free_minor_task(maj->minors[i]);
    HeapFree(GetProcessHeap(), 0, maj->name_w);
    HeapFree(GetProcessHeap(), 0, maj->name_a);
    HeapFree(GetProcessHeap(), 0, maj);
}

static void free_task_stack(TASK_STACK *stack)
{
    DWORD i;

    if (!stack)
        return;
    for (i = 0; i < stack->major_count; i++)
        free_major_task(stack->majors[i]);
    HeapFree(GetProcessHeap(), 0, stack);
}

static void free_partial_msg(WDS_PARTIAL_MSG *msg)
{
    if (!msg)
        return;
    HeapFree(GetProcessHeap(), 0, msg->MessageW);
    HeapFree(GetProcessHeap(), 0, msg->MessageA);
    HeapFree(GetProcessHeap(), 0, msg);
}

void wdscore_logging_init(void)
{
    if (!g_log_cs_init)
    {
        InitializeCriticalSection(&g_log_cs);
        g_log_cs_init = TRUE;
    }
    if (g_partial_msg_tls == TLS_OUT_OF_INDEXES)
        g_partial_msg_tls = TlsAlloc();
    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        g_task_stack_tls = TlsAlloc();
}

void wdscore_logging_thread_detach(void)
{
    if (g_partial_msg_tls != TLS_OUT_OF_INDEXES)
    {
        WDS_PARTIAL_MSG *msg = (WDS_PARTIAL_MSG *)TlsGetValue(g_partial_msg_tls);
        if (msg)
        {
            free_partial_msg(msg);
            TlsSetValue(g_partial_msg_tls, NULL);
        }
    }
    if (g_task_stack_tls != TLS_OUT_OF_INDEXES)
    {
        TASK_STACK *stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
        if (stack)
        {
            free_task_stack(stack);
            TlsSetValue(g_task_stack_tls, NULL);
        }
    }
}

void wdscore_logging_cleanup(void)
{
    wdscore_logging_thread_detach();

    WdsSetupLogDestroy();

    if (g_partial_msg_tls != TLS_OUT_OF_INDEXES)
    {
        TlsFree(g_partial_msg_tls);
        g_partial_msg_tls = TLS_OUT_OF_INDEXES;
    }
    if (g_task_stack_tls != TLS_OUT_OF_INDEXES)
    {
        TlsFree(g_task_stack_tls);
        g_task_stack_tls = TLS_OUT_OF_INDEXES;
    }
    if (g_log_cs_init)
    {
        DeleteCriticalSection(&g_log_cs);
        g_log_cs_init = FALSE;
    }
}

static WDS_PARTIAL_MSG *get_or_create_partial_msg(void)
{
    WDS_PARTIAL_MSG *msg;

    wdscore_logging_init();
    if (g_partial_msg_tls == TLS_OUT_OF_INDEXES)
        return NULL;

    msg = (WDS_PARTIAL_MSG *)TlsGetValue(g_partial_msg_tls);
    if (!msg)
    {
        msg = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*msg));
        if (msg)
            TlsSetValue(g_partial_msg_tls, msg);
    }
    return msg;
}

static TASK_STACK *get_or_create_task_stack(void)
{
    TASK_STACK *stack;

    wdscore_logging_init();
    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return NULL;

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack)
    {
        stack = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*stack));
        if (stack)
            TlsSetValue(g_task_stack_tls, stack);
    }
    return stack;
}

/***********************************************************************
 *          Partial Message API
 */
PWDS_PARTIAL_MSG WINAPI ConstructPartialMsgVA(DWORD flags, LPCSTR fmt, va_list args)
{
    WDS_PARTIAL_MSG *msg;
    DWORD saved_err = GetLastError();
    char buf[1024];
    int len;

    msg = get_or_create_partial_msg();
    if (!msg)
    {
        SetLastError(saved_err);
        return NULL;
    }

    msg->Severity = flags & 0xff000000;
    msg->Flags = flags;

    HeapFree(GetProcessHeap(), 0, msg->MessageA);
    HeapFree(GetProcessHeap(), 0, msg->MessageW);
    msg->MessageA = NULL;
    msg->MessageW = NULL;

    if (fmt)
    {
        len = _vsnprintf(buf, sizeof(buf) - 1, fmt, args);
        if (len < 0)
            len = sizeof(buf) - 1;
        buf[len] = '\0';

        msg->MessageA = HeapAlloc(GetProcessHeap(), 0, len + 1);
        if (msg->MessageA)
            memcpy(msg->MessageA, buf, len + 1);
    }

    SetLastError(saved_err);
    return msg;
}

PWDS_PARTIAL_MSG WINAPI ConstructPartialMsgVW(DWORD flags, LPCWSTR fmt, va_list args)
{
    WDS_PARTIAL_MSG *msg;
    DWORD saved_err = GetLastError();
    WCHAR buf[1024];
    int len;

    msg = get_or_create_partial_msg();
    if (!msg)
    {
        SetLastError(saved_err);
        return NULL;
    }

    msg->Severity = flags & 0xff000000;
    msg->Flags = flags;

    HeapFree(GetProcessHeap(), 0, msg->MessageA);
    HeapFree(GetProcessHeap(), 0, msg->MessageW);
    msg->MessageA = NULL;
    msg->MessageW = NULL;

    if (fmt)
    {
        len = _vsnwprintf(buf, ARRAY_SIZE(buf) - 1, fmt, args);
        if (len < 0)
            len = ARRAY_SIZE(buf) - 1;
        buf[len] = 0;

        msg->MessageW = HeapAlloc(GetProcessHeap(), 0, (len + 1) * sizeof(WCHAR));
        if (msg->MessageW)
            memcpy(msg->MessageW, buf, (len + 1) * sizeof(WCHAR));
    }

    SetLastError(saved_err);
    return msg;
}

PWDS_PARTIAL_MSG WINAPIV ConstructPartialMsgIfA(BOOL cond, DWORD flags, LPCSTR fmt, ...)
{
    va_list args;
    PWDS_PARTIAL_MSG ret;

    if (!cond)
        return NULL;

    va_start(args, fmt);
    ret = ConstructPartialMsgVA(flags, fmt, args);
    va_end(args);
    return ret;
}

PWDS_PARTIAL_MSG WINAPIV ConstructPartialMsgIfW(BOOL cond, DWORD flags, LPCWSTR fmt, ...)
{
    va_list args;
    PWDS_PARTIAL_MSG ret;

    if (!cond)
        return NULL;

    va_start(args, fmt);
    ret = ConstructPartialMsgVW(flags, fmt, args);
    va_end(args);
    return ret;
}

void WINAPI DestructPartialMsg(void)
{
    WDS_PARTIAL_MSG *msg;

    if (g_partial_msg_tls == TLS_OUT_OF_INDEXES)
        return;

    msg = (WDS_PARTIAL_MSG *)TlsGetValue(g_partial_msg_tls);
    if (msg)
    {
        free_partial_msg(msg);
        TlsSetValue(g_partial_msg_tls, NULL);
    }
}

BYTE WINAPI GetPartialMsgIndent(void)
{
    WDS_PARTIAL_MSG *msg;

    if (g_partial_msg_tls == TLS_OUT_OF_INDEXES)
        return 0;

    msg = (WDS_PARTIAL_MSG *)TlsGetValue(g_partial_msg_tls);
    return msg ? msg->Indent : 0;
}

void WINAPI IncrementPartialMsgIndent(BYTE delta)
{
    WDS_PARTIAL_MSG *msg = get_or_create_partial_msg();
    BYTE next;

    if (!msg)
        return;

    next = (BYTE)(msg->Indent + delta);
    if (next >= msg->Indent)
        msg->Indent = next;
}

void WINAPI DecrementPartialMsgIndent(BYTE delta)
{
    WDS_PARTIAL_MSG *msg;

    if (g_partial_msg_tls == TLS_OUT_OF_INDEXES)
        return;

    msg = (WDS_PARTIAL_MSG *)TlsGetValue(g_partial_msg_tls);
    if (!msg)
        return;

    if (msg->Indent >= delta)
        msg->Indent = (BYTE)(msg->Indent - delta);
}

/***********************************************************************
 *          Major / Minor Task Stack API
 */
void WINAPI StartMajorTask(LPCWSTR task_name)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;

    TRACE("(%s)\n", debugstr_w(task_name));

    stack = get_or_create_task_stack();
    if (!stack || stack->major_count >= MAX_TASK_DEPTH)
        return;

    maj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*maj));
    if (!maj)
        return;

    maj->name_w = alloc_wstr_copy(task_name);
    maj->name_a = alloc_astr_from_wstr(task_name);
    stack->majors[stack->major_count++] = maj;
}

void WINAPI EndMajorTask(void)
{
    TASK_STACK *stack;

    TRACE("()\n");

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return;

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return;

    free_major_task(stack->majors[--stack->major_count]);
    stack->majors[stack->major_count] = NULL;
}

LPCWSTR WINAPI GetMajorTask(void)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return L"";

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return L"";

    maj = stack->majors[stack->major_count - 1];
    return (maj && maj->name_w) ? maj->name_w : L"";
}

LPCSTR WINAPI GetMajorTaskA(void)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return "";

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return "";

    maj = stack->majors[stack->major_count - 1];
    return (maj && maj->name_a) ? maj->name_a : "";
}

void WINAPI StartMinorTask(LPCWSTR task_name)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;
    MINOR_TASK *min;

    TRACE("(%s)\n", debugstr_w(task_name));

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return;

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return;

    maj = stack->majors[stack->major_count - 1];
    if (!maj || maj->minor_count >= MAX_TASK_DEPTH)
        return;

    min = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*min));
    if (!min)
        return;

    min->name_w = alloc_wstr_copy(task_name);
    min->name_a = alloc_astr_from_wstr(task_name);
    maj->minors[maj->minor_count++] = min;
}

void WINAPI EndMinorTask(void)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;

    TRACE("()\n");

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return;

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return;

    maj = stack->majors[stack->major_count - 1];
    if (!maj || !maj->minor_count)
        return;

    free_minor_task(maj->minors[--maj->minor_count]);
    maj->minors[maj->minor_count] = NULL;
}

LPCWSTR WINAPI GetMinorTask(void)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;
    MINOR_TASK *min;

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return L"";

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return L"";

    maj = stack->majors[stack->major_count - 1];
    if (!maj || !maj->minor_count)
        return L"";

    min = maj->minors[maj->minor_count - 1];
    return (min && min->name_w) ? min->name_w : L"";
}

LPCSTR WINAPI GetMinorTaskA(void)
{
    TASK_STACK *stack;
    MAJOR_TASK *maj;
    MINOR_TASK *min;

    if (g_task_stack_tls == TLS_OUT_OF_INDEXES)
        return "";

    stack = (TASK_STACK *)TlsGetValue(g_task_stack_tls);
    if (!stack || !stack->major_count)
        return "";

    maj = stack->majors[stack->major_count - 1];
    if (!maj || !maj->minor_count)
        return "";

    min = maj->minors[maj->minor_count - 1];
    return (min && min->name_a) ? min->name_a : "";
}

/***********************************************************************
 *          Setup Log & Provider Management API
 */
DWORD WINAPI WdsGetAssertFlags(void)
{
    return g_assert_flags & 0x000c0000;
}

void WINAPI WdsSetAssertFlags(DWORD flags)
{
    TRACE("(%#lx)\n", (unsigned long)flags);
    g_assert_flags = (g_assert_flags & ~0x000c0000) | (flags & 0x000c0000);
}

HANDLE WINAPI WdsLogCreate(LPCWSTR log_path, LPCWSTR config_xml, DWORD flags)
{
    WDS_LOG_INSTANCE *log;

    TRACE("(%s, %s, %#lx)\n", debugstr_w(log_path), debugstr_w(config_xml), (unsigned long)flags);

    log = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*log));
    if (!log)
        return NULL;

    log->magic = WDS_LOG_MAGIC;
    log->flags = flags;
    if (log_path)
        log->log_path = alloc_wstr_copy(log_path);
    return log;
}

void WINAPI WdsLogDestroy(HANDLE log_handle)
{
    WDS_LOG_INSTANCE *log = (WDS_LOG_INSTANCE *)log_handle;

    TRACE("(%p)\n", log_handle);

    if (!log || log->magic != WDS_LOG_MAGIC)
        return;

    log->magic = 0;
    HeapFree(GetProcessHeap(), 0, log->log_path);
    HeapFree(GetProcessHeap(), 0, log);
}

BOOL WINAPI WdsLogRegStockProviders(void)
{
    TRACE("(was %d)\n", g_stock_providers_reg);
    g_stock_providers_reg = TRUE;
    return TRUE;
}

void WINAPI WdsLogUnRegStockProviders(void)
{
    TRACE("(was %d)\n", g_stock_providers_reg);
    g_stock_providers_reg = FALSE;
}

BOOL WINAPI WdsLogRegisterProvider(const GUID *guid, PVOID factory)
{
    int i, free_slot = -1;

    TRACE("(%s, %p)\n", debugstr_guid(guid), factory);

    if (!guid || !factory)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    wdscore_logging_init();
    EnterCriticalSection(&g_log_cs);
    for (i = 0; i < MAX_LOG_PROVIDERS; i++)
    {
        if (g_providers[i].in_use && !memcmp(&g_providers[i].guid, guid, sizeof(GUID)))
        {
            g_providers[i].factory = factory;
            LeaveCriticalSection(&g_log_cs);
            return TRUE;
        }
        if (!g_providers[i].in_use && free_slot < 0)
            free_slot = i;
    }

    if (free_slot >= 0)
    {
        g_providers[free_slot].in_use = TRUE;
        g_providers[free_slot].guid = *guid;
        g_providers[free_slot].factory = factory;
        LeaveCriticalSection(&g_log_cs);
        return TRUE;
    }

    LeaveCriticalSection(&g_log_cs);
    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
}

BOOL WINAPI WdsLogUnRegisterProvider(const GUID *guid)
{
    int i;

    TRACE("(%s)\n", debugstr_guid(guid));

    if (!guid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!g_log_cs_init)
        return FALSE;

    EnterCriticalSection(&g_log_cs);
    for (i = 0; i < MAX_LOG_PROVIDERS; i++)
    {
        if (g_providers[i].in_use && !memcmp(&g_providers[i].guid, guid, sizeof(GUID)))
        {
            g_providers[i].in_use = FALSE;
            g_providers[i].factory = NULL;
            LeaveCriticalSection(&g_log_cs);
            return TRUE;
        }
    }
    LeaveCriticalSection(&g_log_cs);
    return FALSE;
}

BOOL WINAPI WdsSetupLogInit(HANDLE log_handle, DWORD flags, LPCWSTR log_path)
{
    TRACE("(%p, %#lx, %s)\n", log_handle, (unsigned long)flags, debugstr_w(log_path));

    wdscore_logging_init();
    EnterCriticalSection(&g_log_cs);
    if (!g_setup_log)
        g_setup_log = (WDS_LOG_INSTANCE *)WdsLogCreate(log_path, NULL, flags);
    LeaveCriticalSection(&g_log_cs);
    return g_setup_log != NULL;
}

BOOL WINAPI WdsGenericSetupLogInit(LPCWSTR log_path, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(log_path), (unsigned long)flags);
    return WdsSetupLogInit(NULL, flags, log_path);
}

void WINAPI WdsSetupLogDestroy(void)
{
    WDS_LOG_INSTANCE *log;

    TRACE("()\n");

    if (!g_log_cs_init)
        return;

    EnterCriticalSection(&g_log_cs);
    log = g_setup_log;
    g_setup_log = NULL;
    LeaveCriticalSection(&g_log_cs);

    if (log)
        WdsLogDestroy(log);
}

HANDLE WINAPI WdsGetSetupLog(void)
{
    return g_setup_log;
}

BOOL WINAPI WdsAddUsmtLogStack(LPCWSTR log_path, DWORD flags, DWORD severity)
{
    TRACE("(%s, %#lx, %#lx)\n", debugstr_w(log_path), (unsigned long)flags, (unsigned long)severity);
    return WdsSetupLogInit(NULL, flags, log_path);
}

BOOL WINAPI WdsSetupLogMessageA(PWDS_PARTIAL_MSG partial_msg, DWORD facility, LPCSTR component,
                                LPCSTR reserved, DWORD line, LPCSTR file, LPCSTR func,
                                PVOID ip, DWORD last_error, PVOID reserved2, DWORD flags)
{
    DWORD saved_err = GetLastError();

    TRACE("[%s] %s:%lu (%s): %s\n",
          component ? component : "", file ? file : "", (unsigned long)line,
          func ? func : "", (partial_msg && partial_msg->MessageA) ? partial_msg->MessageA : "");

    SetLastError(saved_err);
    return TRUE;
}

BOOL WINAPI WdsSetupLogMessageW(PWDS_PARTIAL_MSG partial_msg, DWORD facility, LPCWSTR component,
                                LPCWSTR reserved, DWORD line, LPCWSTR file, LPCWSTR func,
                                PVOID ip, DWORD last_error, PVOID reserved2, DWORD flags)
{
    DWORD saved_err = GetLastError();

    TRACE("[%s] %s:%lu (%s): %s\n",
          debugstr_w(component), debugstr_w(file), (unsigned long)line,
          debugstr_w(func), debugstr_w(partial_msg ? partial_msg->MessageW : NULL));

    SetLastError(saved_err);
    return TRUE;
}

LONG WINAPI WdsLogStructuredException(PEXCEPTION_POINTERS exc_ptrs)
{
    TRACE("(%p)\n", exc_ptrs);
    return EXCEPTION_CONTINUE_SEARCH;
}
