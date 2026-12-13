/*
 * Universal C Runtime Debug Library (ucrtbased.dll)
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
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <direct.h>
#include <errno.h>
#include <malloc.h>
#include <mbstring.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ucrtbased);

#define UCRT_CRT_WARN               0
#define UCRT_CRT_ERROR              1
#define UCRT_CRT_ASSERT             2
#define UCRT_CRT_ERRCNT             3

#define UCRT_CRTDBG_MODE_FILE       0x1
#define UCRT_CRTDBG_MODE_DEBUG      0x2
#define UCRT_CRTDBG_MODE_WNDW       0x4
#define UCRT_CRTDBG_REPORT_MODE     -1

#define UCRT_CRTDBG_INVALID_HFILE   ((void *)(intptr_t)-1)
#define UCRT_CRTDBG_HFILE_ERROR     ((void *)(intptr_t)-2)
#define UCRT_CRTDBG_FILE_STDOUT     ((void *)(intptr_t)-4)
#define UCRT_CRTDBG_FILE_STDERR     ((void *)(intptr_t)-5)
#define UCRT_CRTDBG_REPORT_FILE     ((void *)(intptr_t)-6)

#define UCRT_FREE_BLOCK             0
#define UCRT_NORMAL_BLOCK           1
#define UCRT_CRT_BLOCK              2
#define UCRT_IGNORE_BLOCK           3
#define UCRT_CLIENT_BLOCK           4
#define UCRT_MAX_BLOCKS             5

#define UCRT_HOOK_ALLOC             1
#define UCRT_HOOK_REALLOC           2
#define UCRT_HOOK_FREE              3

#define UCRT_RPTHOOK_INSTALL        0
#define UCRT_RPTHOOK_REMOVE         1

#define UCRT_CRTDBG_ALLOC_MEM_DF    0x01
#define UCRT_CRTDBG_REPORT_FLAG     -1

#define BLOCK_TYPE_MASK(t)          ((t) & 0xffff)
#define DBG_BUCKET_COUNT            256

typedef int (__cdecl *ucrt_alloc_hook_t)(int, void *, size_t, int, LONG, const unsigned char *, int);
typedef void (__cdecl *ucrt_dump_client_t)(void *, size_t);
typedef int (__cdecl *ucrt_report_hook_t)(int, char *, int *);
typedef int (__cdecl *ucrt_report_hookw_t)(int, wchar_t *, int *);
typedef void (__cdecl *ucrt_client_enum_t)(void *, void *);

struct ucrt_mem_state
{
    void *pBlockHeader;
    size_t lCounts[UCRT_MAX_BLOCKS];
    size_t lSizes[UCRT_MAX_BLOCKS];
    size_t lHighWaterCount;
    size_t lTotalCount;
};

struct dbg_block
{
    void *ptr;
    size_t size;
    int block_type;
    LONG request_num;
    const char *filename;
    int line;
    struct dbg_block *hash_next;
    struct dbg_block *list_prev;
    struct dbg_block *list_next;
};

struct report_hook_node
{
    void *fn;
    int refcount;
    struct report_hook_node *next;
};

static CRITICAL_SECTION dbg_cs;
static CRITICAL_SECTION_DEBUG dbg_cs_debug =
{
    0, 0, &dbg_cs,
    { &dbg_cs_debug.ProcessLocksList, &dbg_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": dbg_cs") }
};
static CRITICAL_SECTION dbg_cs = { &dbg_cs_debug, -1, 0, 0, 0, 0 };

static LONG crt_break_alloc = -1;
static int crt_dbg_flag = UCRT_CRTDBG_ALLOC_MEM_DF;
static size_t crt_debug_fill_threshold = SIZE_MAX;
static LONG next_request_num = 1;

static ucrt_alloc_hook_t alloc_hook;
static ucrt_dump_client_t dump_client;
static ucrt_report_hook_t report_hook;
static struct report_hook_node *report_hooks_a;
static struct report_hook_node *report_hooks_w;

static int report_modes[UCRT_CRT_ERRCNT] =
{
    UCRT_CRTDBG_MODE_DEBUG,
    UCRT_CRTDBG_MODE_DEBUG | UCRT_CRTDBG_MODE_WNDW,
    UCRT_CRTDBG_MODE_DEBUG | UCRT_CRTDBG_MODE_WNDW
};

static void *report_files[UCRT_CRT_ERRCNT] =
{
    UCRT_CRTDBG_FILE_STDERR,
    UCRT_CRTDBG_FILE_STDERR,
    UCRT_CRTDBG_FILE_STDERR
};

static struct dbg_block *block_buckets[DBG_BUCKET_COUNT];
static struct dbg_block *block_head;
static struct dbg_block *block_tail;
static size_t cur_counts[UCRT_MAX_BLOCKS];
static size_t cur_sizes[UCRT_MAX_BLOCKS];
static size_t cur_total_bytes;
static size_t high_water_bytes;
static size_t cumulative_total_bytes;

static unsigned int ptr_hash(const void *p)
{
    uintptr_t v = (uintptr_t)p;
    v ^= v >> 16;
    v ^= v >> 8;
    return (unsigned int)(v & (DBG_BUCKET_COUNT - 1));
}

static struct dbg_block *find_block_locked(const void *ptr)
{
    struct dbg_block *b;

    if (!ptr)
        return NULL;

    for (b = block_buckets[ptr_hash(ptr)]; b; b = b->hash_next)
    {
        if (b->ptr == ptr)
            return b;
    }
    return NULL;
}

static void track_alloc(void *ptr, size_t size, int block_type, LONG req, const char *filename, int line)
{
    struct dbg_block *b;
    unsigned int bucket;
    int bt;

    if (!ptr)
        return;

    b = HeapAlloc(GetProcessHeap(), 0, sizeof(*b));
    if (!b)
        return;

    b->ptr = ptr;
    b->size = size;
    b->block_type = block_type;
    b->request_num = req;
    b->filename = filename;
    b->line = line;

    EnterCriticalSection(&dbg_cs);

    bucket = ptr_hash(ptr);
    b->hash_next = block_buckets[bucket];
    block_buckets[bucket] = b;

    b->list_prev = block_tail;
    b->list_next = NULL;
    if (block_tail)
        block_tail->list_next = b;
    else
        block_head = b;
    block_tail = b;

    bt = BLOCK_TYPE_MASK(block_type);
    if (bt >= 0 && bt < UCRT_MAX_BLOCKS)
    {
        cur_counts[bt]++;
        cur_sizes[bt] += size;
    }
    cur_total_bytes += size;
    cumulative_total_bytes += size;
    if (cur_total_bytes > high_water_bytes)
        high_water_bytes = cur_total_bytes;

    LeaveCriticalSection(&dbg_cs);
}

static void track_free(void *ptr)
{
    struct dbg_block **pp, *b = NULL;
    int bt;

    if (!ptr)
        return;

    EnterCriticalSection(&dbg_cs);

    pp = &block_buckets[ptr_hash(ptr)];
    while (*pp)
    {
        if ((*pp)->ptr == ptr)
        {
            b = *pp;
            *pp = b->hash_next;
            break;
        }
        pp = &(*pp)->hash_next;
    }

    if (b)
    {
        if (b->list_prev)
            b->list_prev->list_next = b->list_next;
        else
            block_head = b->list_next;

        if (b->list_next)
            b->list_next->list_prev = b->list_prev;
        else
            block_tail = b->list_prev;

        bt = BLOCK_TYPE_MASK(b->block_type);
        if (bt >= 0 && bt < UCRT_MAX_BLOCKS)
        {
            if (cur_counts[bt]) cur_counts[bt]--;
            if (cur_sizes[bt] >= b->size) cur_sizes[bt] -= b->size;
            else cur_sizes[bt] = 0;
        }
        if (cur_total_bytes >= b->size)
            cur_total_bytes -= b->size;
        else
            cur_total_bytes = 0;
    }

    LeaveCriticalSection(&dbg_cs);

    if (b)
        HeapFree(GetProcessHeap(), 0, b);
}

static LONG next_alloc_request(void)
{
    LONG req = InterlockedIncrement(&next_request_num);
    if (crt_break_alloc != -1 && req == crt_break_alloc)
        DebugBreak();
    return req;
}

static int invoke_alloc_hook(int alloc_type, void *user_data, size_t size, int block_type,
        LONG req, const char *filename, int line)
{
    ucrt_alloc_hook_t hook = alloc_hook;
    if (!hook)
        return 1;
    return hook(alloc_type, user_data, size, block_type, req, (const unsigned char *)filename, line);
}

/* Debug state getters/setters */

LONG * __cdecl ucrtbased_p_crtBreakAlloc(void)
{
    return &crt_break_alloc;
}

int * __cdecl ucrtbased_p_crtDbgFlag(void)
{
    return &crt_dbg_flag;
}

LONG __cdecl ucrtbased_CrtSetBreakAlloc(LONG new_break_alloc)
{
    LONG old = crt_break_alloc;
    crt_break_alloc = new_break_alloc;
    return old;
}

int __cdecl ucrtbased_CrtSetDbgFlag(int new_flag)
{
    int old = crt_dbg_flag;
    if (new_flag != UCRT_CRTDBG_REPORT_FLAG)
        crt_dbg_flag = new_flag;
    return old;
}

size_t __cdecl ucrtbased_CrtGetDebugFillThreshold(void)
{
    return crt_debug_fill_threshold;
}

size_t __cdecl ucrtbased_CrtSetDebugFillThreshold(size_t new_threshold)
{
    size_t old = crt_debug_fill_threshold;
    crt_debug_fill_threshold = new_threshold;
    return old;
}

void * __cdecl ucrtbased_CrtGetAllocHook(void)
{
    return (void *)alloc_hook;
}

void * __cdecl ucrtbased_CrtSetAllocHook(void *pfn)
{
    void *old = (void *)alloc_hook;
    alloc_hook = (ucrt_alloc_hook_t)pfn;
    return old;
}

void * __cdecl ucrtbased_CrtGetDumpClient(void)
{
    return (void *)dump_client;
}

void * __cdecl ucrtbased_CrtSetDumpClient(void *pfn)
{
    void *old = (void *)dump_client;
    dump_client = (ucrt_dump_client_t)pfn;
    return old;
}

void * __cdecl ucrtbased_CrtGetReportHook(void)
{
    return (void *)report_hook;
}

void * __cdecl ucrtbased_CrtSetReportHook(void *pfn)
{
    void *old = (void *)report_hook;
    report_hook = (ucrt_report_hook_t)pfn;
    return old;
}

static int modify_report_hook_list(struct report_hook_node **head, int mode, void *pfn)
{
    struct report_hook_node **pp, *node;
    int ret = -1;

    if (!pfn || (mode != UCRT_RPTHOOK_INSTALL && mode != UCRT_RPTHOOK_REMOVE))
    {
        *_errno() = EINVAL;
        return -1;
    }

    EnterCriticalSection(&dbg_cs);
    pp = head;
    while (*pp && (*pp)->fn != pfn)
        pp = &(*pp)->next;

    if (mode == UCRT_RPTHOOK_INSTALL)
    {
        if (*pp)
        {
            (*pp)->refcount++;
            ret = (*pp)->refcount;
        }
        else
        {
            node = HeapAlloc(GetProcessHeap(), 0, sizeof(*node));
            if (node)
            {
                node->fn = pfn;
                node->refcount = 1;
                node->next = *head;
                *head = node;
                ret = 1;
            }
        }
    }
    else
    {
        if (*pp)
        {
            node = *pp;
            node->refcount--;
            ret = node->refcount;
            if (node->refcount <= 0)
            {
                *pp = node->next;
                HeapFree(GetProcessHeap(), 0, node);
            }
        }
        else
        {
            ret = 0;
        }
    }
    LeaveCriticalSection(&dbg_cs);
    return ret;
}

int __cdecl ucrtbased_CrtSetReportHook2(int mode, void *pfn)
{
    return modify_report_hook_list(&report_hooks_a, mode, pfn);
}

int __cdecl ucrtbased_CrtSetReportHookW2(int mode, void *pfn)
{
    return modify_report_hook_list(&report_hooks_w, mode, pfn);
}

int __cdecl ucrtbased_CrtSetReportMode(int report_type, int report_mode)
{
    int old;

    if (report_type < 0 || report_type >= UCRT_CRT_ERRCNT)
    {
        *_errno() = EINVAL;
        return -1;
    }

    old = report_modes[report_type];
    if (report_mode != UCRT_CRTDBG_REPORT_MODE)
        report_modes[report_type] = report_mode;
    return old;
}

void * __cdecl ucrtbased_CrtSetReportFile(int report_type, void *report_file)
{
    void *old;

    if (report_type < 0 || report_type >= UCRT_CRT_ERRCNT)
    {
        *_errno() = EINVAL;
        return UCRT_CRTDBG_HFILE_ERROR;
    }

    old = report_files[report_type];
    if (report_file != UCRT_CRTDBG_REPORT_FILE)
        report_files[report_type] = report_file;
    return old;
}

/* Reporting */

static void write_report_file_a(void *hfile, const char *msg)
{
    HANDLE h;
    DWORD written;

    if (!msg || !*msg)
        return;

    if (hfile == UCRT_CRTDBG_FILE_STDOUT)
        h = GetStdHandle(STD_OUTPUT_HANDLE);
    else if (hfile == UCRT_CRTDBG_FILE_STDERR)
        h = GetStdHandle(STD_ERROR_HANDLE);
    else if (hfile == UCRT_CRTDBG_INVALID_HFILE || hfile == UCRT_CRTDBG_HFILE_ERROR || !hfile)
        return;
    else
        h = (HANDLE)hfile;

    if (h && h != INVALID_HANDLE_VALUE)
        WriteFile(h, msg, (DWORD)strlen(msg), &written, NULL);
}

int __cdecl ucrtbased_VCrtDbgReportA(int report_type, void *return_addr, const char *filename,
        int linenumber, const char *module_name, const char *format, va_list arglist)
{
    char msg[2048];
    char full[2560];
    int retval = 0;
    struct report_hook_node *node;
    int mode;

    if (report_type < 0 || report_type >= UCRT_CRT_ERRCNT)
        return -1;

    msg[0] = '\0';
    if (format)
        vsnprintf(msg, sizeof(msg), format, arglist);

    if (filename)
        snprintf(full, sizeof(full), "%s(%d) : %s", filename, linenumber, msg);
    else
        snprintf(full, sizeof(full), "%s", msg);

    EnterCriticalSection(&dbg_cs);
    for (node = report_hooks_a; node; node = node->next)
    {
        ucrt_report_hook_t fn = (ucrt_report_hook_t)node->fn;
        if (fn && fn(report_type, full, &retval))
        {
            LeaveCriticalSection(&dbg_cs);
            return retval;
        }
    }
    LeaveCriticalSection(&dbg_cs);

    if (report_hook && report_hook(report_type, full, &retval))
        return retval;

    mode = report_modes[report_type];
    if (mode & UCRT_CRTDBG_MODE_DEBUG)
        OutputDebugStringA(full);
    if (mode & UCRT_CRTDBG_MODE_FILE)
        write_report_file_a(report_files[report_type], full);

    WARN("report_type=%d %s\n", report_type, debugstr_a(full));
    return 0;
}

int __cdecl ucrtbased_VCrtDbgReportW(int report_type, void *return_addr, const wchar_t *filename,
        int linenumber, const wchar_t *module_name, const wchar_t *format, va_list arglist)
{
    wchar_t msg[2048];
    wchar_t full[2560];
    int retval = 0;
    struct report_hook_node *node;
    int mode;

    if (report_type < 0 || report_type >= UCRT_CRT_ERRCNT)
        return -1;

    msg[0] = 0;
    if (format)
        _vsnwprintf(msg, ARRAY_SIZE(msg) - 1, format, arglist);
    msg[ARRAY_SIZE(msg) - 1] = 0;

    if (filename)
        _snwprintf(full, ARRAY_SIZE(full) - 1, L"%ls(%d) : %ls", filename, linenumber, msg);
    else
        _snwprintf(full, ARRAY_SIZE(full) - 1, L"%ls", msg);
    full[ARRAY_SIZE(full) - 1] = 0;

    EnterCriticalSection(&dbg_cs);
    for (node = report_hooks_w; node; node = node->next)
    {
        ucrt_report_hookw_t fn = (ucrt_report_hookw_t)node->fn;
        if (fn && fn(report_type, full, &retval))
        {
            LeaveCriticalSection(&dbg_cs);
            return retval;
        }
    }
    LeaveCriticalSection(&dbg_cs);

    mode = report_modes[report_type];
    if (mode & UCRT_CRTDBG_MODE_DEBUG)
        OutputDebugStringW(full);

    WARN("report_type=%d %s\n", report_type, debugstr_w(full));
    return 0;
}

int WINAPIV ucrtbased_CrtDbgReport(int report_type, const char *filename, int linenumber,
        const char *module_name, const char *format, ...)
{
    va_list args;
    int ret;

    va_start(args, format);
    ret = ucrtbased_VCrtDbgReportA(report_type, NULL, filename, linenumber, module_name, format, args);
    va_end(args);
    return ret;
}

int WINAPIV ucrtbased_CrtDbgReportW(int report_type, const wchar_t *filename, int linenumber,
        const wchar_t *module_name, const wchar_t *format, ...)
{
    va_list args;
    int ret;

    va_start(args, format);
    ret = ucrtbased_VCrtDbgReportW(report_type, NULL, filename, linenumber, module_name, format, args);
    va_end(args);
    return ret;
}

/* Heap inspection and checkpoints */

int __cdecl ucrtbased_CrtCheckMemory(void)
{
    return HeapValidate(GetProcessHeap(), 0, NULL) ? 1 : 0;
}

int __cdecl ucrtbased_CrtIsValidHeapPointer(const void *user_data)
{
    int found;

    if (!user_data)
        return 0;

    EnterCriticalSection(&dbg_cs);
    found = find_block_locked(user_data) != NULL;
    LeaveCriticalSection(&dbg_cs);

    if (found)
        return 1;
    return HeapValidate(GetProcessHeap(), 0, user_data) ? 1 : 0;
}

int __cdecl ucrtbased_CrtIsValidPointer(const void *ptr, unsigned int bytes, int rw)
{
    return ptr != NULL;
}

int __cdecl ucrtbased_CrtIsMemoryBlock(const void *user_data, unsigned int size,
        LONG *request_number, char **filename, int *line_number)
{
    struct dbg_block *b;
    int ret = 0;

    if (!user_data)
        return 0;

    EnterCriticalSection(&dbg_cs);
    b = find_block_locked(user_data);
    if (b && b->size == size)
    {
        if (request_number) *request_number = b->request_num;
        if (filename) *filename = (char *)b->filename;
        if (line_number) *line_number = b->line;
        ret = 1;
    }
    LeaveCriticalSection(&dbg_cs);
    return ret;
}

int __cdecl ucrtbased_CrtReportBlockType(const void *block)
{
    struct dbg_block *b;
    int bt = -1;

    if (!block)
        return -1;

    EnterCriticalSection(&dbg_cs);
    b = find_block_locked(block);
    if (b)
        bt = b->block_type;
    LeaveCriticalSection(&dbg_cs);

    if (bt == -1 && HeapValidate(GetProcessHeap(), 0, block))
        bt = UCRT_NORMAL_BLOCK;
    return bt;
}

void __cdecl ucrtbased_CrtSetDbgBlockType(void *block, int block_type)
{
    struct dbg_block *b;
    int old_bt, new_bt;

    if (!block)
        return;

    EnterCriticalSection(&dbg_cs);
    b = find_block_locked(block);
    if (b)
    {
        old_bt = BLOCK_TYPE_MASK(b->block_type);
        new_bt = BLOCK_TYPE_MASK(block_type);
        if (old_bt >= 0 && old_bt < UCRT_MAX_BLOCKS)
        {
            if (cur_counts[old_bt]) cur_counts[old_bt]--;
            if (cur_sizes[old_bt] >= b->size) cur_sizes[old_bt] -= b->size;
            else cur_sizes[old_bt] = 0;
        }
        b->block_type = block_type;
        if (new_bt >= 0 && new_bt < UCRT_MAX_BLOCKS)
        {
            cur_counts[new_bt]++;
            cur_sizes[new_bt] += b->size;
        }
    }
    LeaveCriticalSection(&dbg_cs);
}

void __cdecl ucrtbased_CrtDoForAllClientObjects(ucrt_client_enum_t pfn, void *context)
{
    struct dbg_block *b;

    if (!pfn)
        return;

    EnterCriticalSection(&dbg_cs);
    for (b = block_head; b; b = b->list_next)
    {
        if (BLOCK_TYPE_MASK(b->block_type) == UCRT_CLIENT_BLOCK)
            pfn(b->ptr, context);
    }
    LeaveCriticalSection(&dbg_cs);
}

void __cdecl ucrtbased_CrtMemCheckpoint(struct ucrt_mem_state *state)
{
    int i;

    if (!state)
        return;

    EnterCriticalSection(&dbg_cs);
    state->pBlockHeader = block_tail;
    for (i = 0; i < UCRT_MAX_BLOCKS; i++)
    {
        state->lCounts[i] = cur_counts[i];
        state->lSizes[i] = cur_sizes[i];
    }
    state->lHighWaterCount = high_water_bytes;
    state->lTotalCount = cumulative_total_bytes;
    LeaveCriticalSection(&dbg_cs);
}

int __cdecl ucrtbased_CrtMemDifference(struct ucrt_mem_state *diff,
        const struct ucrt_mem_state *old_state, const struct ucrt_mem_state *new_state)
{
    int i, significant = 0;

    if (!diff || !old_state || !new_state)
        return 0;

    diff->pBlockHeader = new_state->pBlockHeader;
    for (i = 0; i < UCRT_MAX_BLOCKS; i++)
    {
        diff->lCounts[i] = new_state->lCounts[i] - old_state->lCounts[i];
        diff->lSizes[i] = new_state->lSizes[i] - old_state->lSizes[i];
        if ((i == UCRT_NORMAL_BLOCK || i == UCRT_CLIENT_BLOCK || i == UCRT_IGNORE_BLOCK) &&
            (diff->lCounts[i] != 0 || diff->lSizes[i] != 0))
            significant = 1;
    }
    diff->lHighWaterCount = (new_state->lHighWaterCount > old_state->lHighWaterCount)
            ? new_state->lHighWaterCount : old_state->lHighWaterCount;
    diff->lTotalCount = new_state->lTotalCount - old_state->lTotalCount;
    return significant;
}

void __cdecl ucrtbased_CrtMemDumpStatistics(const struct ucrt_mem_state *state)
{
    if (!state)
        return;

    TRACE("normal=%Iu (%Iu B), client=%Iu (%Iu B), crt=%Iu (%Iu B), high=%Iu B, total=%Iu B\n",
          state->lCounts[UCRT_NORMAL_BLOCK], state->lSizes[UCRT_NORMAL_BLOCK],
          state->lCounts[UCRT_CLIENT_BLOCK], state->lSizes[UCRT_CLIENT_BLOCK],
          state->lCounts[UCRT_CRT_BLOCK], state->lSizes[UCRT_CRT_BLOCK],
          state->lHighWaterCount, state->lTotalCount);
}

void __cdecl ucrtbased_CrtMemDumpAllObjectsSince(const struct ucrt_mem_state *state)
{
    struct dbg_block *b;

    EnterCriticalSection(&dbg_cs);
    b = state && state->pBlockHeader ? ((struct dbg_block *)state->pBlockHeader)->list_next : block_head;
    for (; b; b = b->list_next)
    {
        if (BLOCK_TYPE_MASK(b->block_type) == UCRT_CLIENT_BLOCK && dump_client)
            dump_client(b->ptr, b->size);
        TRACE("block %p size=%Iu type=%d req=%ld %s(%d)\n",
              b->ptr, b->size, b->block_type, b->request_num,
              debugstr_a(b->filename), b->line);
    }
    LeaveCriticalSection(&dbg_cs);
}

int __cdecl ucrtbased_CrtDumpMemoryLeaks(void)
{
    return 0;
}

/* Debug heap allocators (interoperable with ucrtbase malloc/free) */

void * __cdecl ucrtbased_malloc_dbg(size_t size, int block_type, const char *filename, int line)
{
    LONG req = next_alloc_request();
    void *ptr;

    if (!invoke_alloc_hook(UCRT_HOOK_ALLOC, NULL, size, block_type, req, filename, line))
        return NULL;

    ptr = malloc(size);
    if (ptr)
        track_alloc(ptr, size, block_type, req, filename, line);
    return ptr;
}

void * __cdecl ucrtbased_calloc_dbg(size_t count, size_t size, int block_type, const char *filename, int line)
{
    LONG req = next_alloc_request();
    size_t total = count * size;
    void *ptr;

    if (!invoke_alloc_hook(UCRT_HOOK_ALLOC, NULL, total, block_type, req, filename, line))
        return NULL;

    ptr = calloc(count, size);
    if (ptr)
        track_alloc(ptr, total, block_type, req, filename, line);
    return ptr;
}

void * __cdecl ucrtbased_realloc_dbg(void *ptr, size_t size, int block_type, const char *filename, int line)
{
    LONG req = next_alloc_request();
    void *ret;

    if (!ptr)
        return ucrtbased_malloc_dbg(size, block_type, filename, line);

    if (size == 0)
    {
        if (!invoke_alloc_hook(UCRT_HOOK_FREE, ptr, 0, block_type, 0, filename, line))
            return NULL;
        track_free(ptr);
        free(ptr);
        return NULL;
    }

    if (!invoke_alloc_hook(UCRT_HOOK_REALLOC, ptr, size, block_type, req, filename, line))
        return NULL;

    ret = realloc(ptr, size);
    if (ret)
    {
        track_free(ptr);
        track_alloc(ret, size, block_type, req, filename, line);
    }
    return ret;
}

void * __cdecl ucrtbased_recalloc_dbg(void *ptr, size_t count, size_t size, int block_type,
        const char *filename, int line)
{
    LONG req = next_alloc_request();
    size_t total = count * size;
    void *ret;

    if (!invoke_alloc_hook(ptr ? UCRT_HOOK_REALLOC : UCRT_HOOK_ALLOC, ptr, total, block_type, req, filename, line))
        return NULL;

    ret = _recalloc(ptr, count, size);
    if (ret)
    {
        if (ptr)
            track_free(ptr);
        track_alloc(ret, total, block_type, req, filename, line);
    }
    else if (ptr && total == 0)
    {
        track_free(ptr);
    }
    return ret;
}

void * __cdecl ucrtbased_expand_dbg(void *ptr, size_t size, int block_type, const char *filename, int line)
{
    LONG req = next_alloc_request();
    void *ret;

    if (!invoke_alloc_hook(UCRT_HOOK_REALLOC, ptr, size, block_type, req, filename, line))
        return NULL;

    ret = _expand(ptr, size);
    if (ret)
    {
        track_free(ptr);
        track_alloc(ret, size, block_type, req, filename, line);
    }
    return ret;
}

void __cdecl ucrtbased_free_dbg(void *ptr, int block_type)
{
    if (!ptr)
        return;

    if (!invoke_alloc_hook(UCRT_HOOK_FREE, ptr, 0, block_type, 0, NULL, 0))
        return;

    track_free(ptr);
    free(ptr);
}

size_t __cdecl ucrtbased_msize_dbg(void *ptr, int block_type)
{
    return _msize(ptr);
}

/* Aligned debug allocators */

void * __cdecl ucrtbased_aligned_malloc_dbg(size_t size, size_t alignment, const char *filename, int line)
{
    return _aligned_malloc(size, alignment);
}

void * __cdecl ucrtbased_aligned_realloc_dbg(void *ptr, size_t size, size_t alignment,
        const char *filename, int line)
{
    return _aligned_realloc(ptr, size, alignment);
}

void * __cdecl ucrtbased_aligned_recalloc_dbg(void *ptr, size_t count, size_t size, size_t alignment,
        const char *filename, int line)
{
    return _aligned_recalloc(ptr, count, size, alignment);
}

void * __cdecl ucrtbased_aligned_offset_malloc_dbg(size_t size, size_t alignment, size_t offset,
        const char *filename, int line)
{
    return _aligned_offset_malloc(size, alignment, offset);
}

void * __cdecl ucrtbased_aligned_offset_realloc_dbg(void *ptr, size_t size, size_t alignment, size_t offset,
        const char *filename, int line)
{
    return _aligned_offset_realloc(ptr, size, alignment, offset);
}

void * __cdecl ucrtbased_aligned_offset_recalloc_dbg(void *ptr, size_t count, size_t size, size_t alignment,
        size_t offset, const char *filename, int line)
{
    return _aligned_offset_recalloc(ptr, count, size, alignment, offset);
}

void __cdecl ucrtbased_aligned_free_dbg(void *ptr)
{
    _aligned_free(ptr);
}

size_t __cdecl ucrtbased_aligned_msize_dbg(void *ptr, size_t alignment, size_t offset)
{
    return _aligned_msize(ptr, alignment, offset);
}

/* String, path, and environment debug allocators */

char * __cdecl ucrtbased_strdup_dbg(const char *str, int block_type, const char *filename, int line)
{
    size_t len;
    char *ret;

    if (!str)
        return NULL;
    len = strlen(str) + 1;
    ret = ucrtbased_malloc_dbg(len, block_type, filename, line);
    if (ret)
        memcpy(ret, str, len);
    return ret;
}

wchar_t * __cdecl ucrtbased_wcsdup_dbg(const wchar_t *str, int block_type, const char *filename, int line)
{
    size_t len;
    wchar_t *ret;

    if (!str)
        return NULL;
    len = (wcslen(str) + 1) * sizeof(wchar_t);
    ret = ucrtbased_malloc_dbg(len, block_type, filename, line);
    if (ret)
        memcpy(ret, str, len);
    return ret;
}

unsigned char * __cdecl ucrtbased_mbsdup_dbg(const unsigned char *str, int block_type,
        const char *filename, int line)
{
    return (unsigned char *)ucrtbased_strdup_dbg((const char *)str, block_type, filename, line);
}

errno_t __cdecl ucrtbased_dupenv_s_dbg(char **buf, size_t *size, const char *name,
        int block_type, const char *filename, int line)
{
    return _dupenv_s(buf, size, name);
}

errno_t __cdecl ucrtbased_wdupenv_s_dbg(wchar_t **buf, size_t *size, const wchar_t *name,
        int block_type, const char *filename, int line)
{
    return _wdupenv_s(buf, size, name);
}

char * __cdecl ucrtbased_fullpath_dbg(char *abs_path, const char *rel_path, size_t max_len,
        int block_type, const char *filename, int line)
{
    return _fullpath(abs_path, rel_path, max_len);
}

wchar_t * __cdecl ucrtbased_wfullpath_dbg(wchar_t *abs_path, const wchar_t *rel_path, size_t max_len,
        int block_type, const char *filename, int line)
{
    return _wfullpath(abs_path, rel_path, max_len);
}

char * __cdecl ucrtbased_getcwd_dbg(char *buf, int maxlen, int block_type, const char *filename, int line)
{
    return _getcwd(buf, maxlen);
}

wchar_t * __cdecl ucrtbased_wgetcwd_dbg(wchar_t *buf, int maxlen, int block_type, const char *filename, int line)
{
    return _wgetcwd(buf, maxlen);
}

char * __cdecl ucrtbased_getdcwd_dbg(int drive, char *buf, int maxlen, int block_type,
        const char *filename, int line)
{
    return _getdcwd(drive, buf, maxlen);
}

wchar_t * __cdecl ucrtbased_wgetdcwd_dbg(int drive, wchar_t *buf, int maxlen, int block_type,
        const char *filename, int line)
{
    return _wgetdcwd(drive, buf, maxlen);
}

char * __cdecl ucrtbased_tempnam_dbg(const char *dir, const char *prefix, int block_type,
        const char *filename, int line)
{
    return _tempnam(dir, prefix);
}

wchar_t * __cdecl ucrtbased_wtempnam_dbg(const wchar_t *dir, const wchar_t *prefix, int block_type,
        const char *filename, int line)
{
    return _wtempnam(dir, prefix);
}

/* Character and invalid parameter validators */

int __cdecl ucrtbased_chvalidator(int c, int mask)
{
    if (c == EOF)
        return 0;
    return _isctype(c & 0xff, mask);
}

int __cdecl ucrtbased_chvalidator_l(_locale_t locale, int c, int mask)
{
    if (c == EOF)
        return 0;
    return _isctype_l(c & 0xff, mask, locale);
}

_ACRTIMP void __cdecl _invalid_parameter_noinfo(void);

void __cdecl ucrtbased_invalid_parameter(const wchar_t *expr, const wchar_t *func,
        const wchar_t *file, unsigned int line, uintptr_t reserved)
{
    _invalid_parameter_handler handler;

    TRACE("(%s %s %s %u %Ix)\n", debugstr_w(expr), debugstr_w(func), debugstr_w(file), line, reserved);

    handler = _get_thread_local_invalid_parameter_handler();
    if (!handler)
        handler = _get_invalid_parameter_handler();
    if (handler)
    {
        handler(expr, func, file, line, reserved);
        return;
    }

    _invalid_parameter_noinfo();
}
