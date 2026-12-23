/*
 * Clean-room extra Concurrency Runtime & CRT exports for msvcr100/110/120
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

#include <limits.h>
#include <malloc.h>
#include <process.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "errhandlingapi.h"
#include "processthreadsapi.h"
#include "winerror.h"
#include "winnls.h"
#include "winternl.h"
#include "guiddef.h"
#include "wine/debug.h"
#include "wine/list.h"
#include "msvcrt.h"
#include "cxx.h"

#if _MSVCR_VER >= 100 && _MSVCR_VER <= 120

WINE_DEFAULT_DEBUG_CHANNEL(msvcrt);

/* =========================================================================
 * External declarations from msvcrt parent sources
 * ========================================================================= */

extern const vtable_ptr type_info_vtable;
extern const vtable_ptr exception_vtable;
void* __thiscall exception_vector_dtor(exception*, unsigned int);
const char* __thiscall exception_what(exception*);
void __thiscall exception_dtor(exception*);

typedef int (__cdecl *MSVCRT_new_handler_func)(size_t);
MSVCRT_new_handler_func __cdecl _set_new_handler(MSVCRT_new_handler_func);
_se_translator_function __cdecl _set_se_translator(_se_translator_function);
WINBASEAPI BOOL WINAPI SetThreadStackGuarantee(PULONG);
char* __cdecl _getdcwd(int, char*, int);
wchar_t* __cdecl _wgetdcwd(int, wchar_t*, int);

unsigned int __cdecl Context_Id(void);
unsigned int __cdecl CurrentScheduler_Id(void);

typedef struct Context Context;
typedef struct Scheduler Scheduler;
typedef struct ScheduleGroup ScheduleGroup;

typedef struct
{
    Context *context;
} _Context;

typedef enum
{
    SPINWAIT_INIT,
    SPINWAIT_SPIN,
    SPINWAIT_YIELD,
    SPINWAIT_DONE
} SpinWait_state;

typedef void (__cdecl *yield_func)(void);

typedef struct
{
    ULONG spin;
    ULONG unknown;
    SpinWait_state state;
    yield_func yield_func;
} SpinWait;

#define FINISHED_INITIAL 0x80000000

typedef struct _StructuredTaskCollection
{
    void *unk1;
    unsigned int unk2;
    void *unk3;
    Context *context;
    volatile LONG count;
    volatile LONG finished;
    void *exception;
    Context *event;
} _StructuredTaskCollection;

typedef enum
{
    TASK_COLLECTION_SUCCESS = 1,
    TASK_COLLECTION_CANCELLED
} _TaskCollectionStatus;

typedef struct _UnrealizedChore _UnrealizedChore;

#if _MSVCR_VER >= 110
_StructuredTaskCollection* __thiscall _StructuredTaskCollection_ctor(
        _StructuredTaskCollection*, void*);
void __thiscall _StructuredTaskCollection__Schedule_loc(_StructuredTaskCollection*,
        _UnrealizedChore*, void*);
#endif
#if _MSVCR_VER >= 120
void __thiscall _StructuredTaskCollection_dtor(_StructuredTaskCollection*);
#endif
void __thiscall _StructuredTaskCollection__Cancel(_StructuredTaskCollection*);
void __thiscall _StructuredTaskCollection__Schedule(_StructuredTaskCollection*, _UnrealizedChore*);
_TaskCollectionStatus __stdcall _StructuredTaskCollection__RunAndWait(
        _StructuredTaskCollection*, _UnrealizedChore*);
bool __thiscall _StructuredTaskCollection__IsCanceling(_StructuredTaskCollection*);

typedef struct
{
    LONG state;
    LONG count;
} _ReaderWriterLock;

/* =========================================================================
 * 1. Core CRT Internals & Win32 __crt* Wrappers
 * ========================================================================= */

DWORD __cdecl __get_flsindex(void)
{
    return msvcrt_tls_index;
}

DWORD __cdecl __get_tlsindex(void)
{
    return msvcrt_tls_index;
}

void* __cdecl __set_flsgetvalue(void)
{
    return (void *)TlsGetValue;
}

void __cdecl _initptd(thread_data_t *ptd, void *tloci)
{
    TRACE("(%p %p)\n", ptd, tloci);
    if (!ptd)
        return;
    memset(ptd, 0, sizeof(*ptd));
    ptd->tid = GetCurrentThreadId();
    ptd->handle = INVALID_HANDLE_VALUE;
}

char* __cdecl __unDNameHelper(char *buffer, const char *mangled, int buflen, unsigned short flags)
{
    return __unDName(buffer, mangled, buflen, malloc, free, flags);
}

char* __cdecl _getdcwd_nolock(int drive, char *buf, int size)
{
    return _getdcwd(drive, buf, size);
}

wchar_t* __cdecl _wgetdcwd_nolock(int drive, wchar_t *buf, int size)
{
    return _wgetdcwd(drive, buf, size);
}

void __cdecl _FPE_Raise(int exc)
{
    TRACE("(%d)\n", exc);
    raise(SIGFPE);
}

/* C++ exception unwind helpers (msvcr100) */
void __cdecl __CxxCallUnwindDtor(void (__thiscall *pDtor)(void *), void *pThis)
{
    TRACE("(%p %p)\n", pDtor, pThis);
    if (pDtor)
        pDtor(pThis);
}

void __cdecl __CxxCallUnwindDelDtor(void (__thiscall *pDtor)(void *), void *pThis)
{
    TRACE("(%p %p)\n", pDtor, pThis);
    if (pDtor)
        pDtor(pThis);
}

void __cdecl __CxxCallUnwindStdDelDtor(void (__stdcall *pDtor)(void *), void *pThis)
{
    TRACE("(%p %p)\n", pDtor, pThis);
    if (pDtor)
        pDtor(pThis);
}

void __cdecl __CxxCallUnwindVecDtor(
        void (__stdcall *pVecDtor)(void *, size_t, int, void (__thiscall *)(void *)),
        void *ptr, size_t size, int count, void (__thiscall *pDtor)(void *))
{
    TRACE("(%p %p %Iu %d %p)\n", pVecDtor, ptr, size, count, pDtor);
    if (pVecDtor)
        pVecDtor(ptr, size, count, pDtor);
}

/* std::exception::_Copy_str and _Tidy */
DEFINE_THISCALL_WRAPPER(exception__Tidy, 4)
void __thiscall exception__Tidy(exception *this)
{
    TRACE("(%p)\n", this);
    if (this->do_free)
        free(this->name);
    this->name = NULL;
    this->do_free = FALSE;
}

DEFINE_THISCALL_WRAPPER(exception__Copy_str, 8)
void __thiscall exception__Copy_str(exception *this, const char *str)
{
    TRACE("(%p %s)\n", this, debugstr_a(str));
    if (str)
    {
        size_t len = strlen(str) + 1;
        this->name = malloc(len);
        if (this->name)
        {
            memcpy(this->name, str, len);
            this->do_free = TRUE;
        }
        else
        {
            this->do_free = FALSE;
        }
    }
    else
    {
        this->name = NULL;
        this->do_free = FALSE;
    }
}

/* Integer 0 overloads of _set_new_handler and _set_se_translator */
MSVCRT_new_handler_func __cdecl _set_new_handler_int(int zero)
{
    TRACE("(%d)\n", zero);
    return _set_new_handler(NULL);
}

_se_translator_function __cdecl _set_se_translator_int(int zero)
{
    TRACE("(%d)\n", zero);
    return _set_se_translator(NULL);
}

/* Win32 __crt* cdecl wrappers (msvcr110/120) */
int __cdecl __crtCompareStringEx(LPCWSTR locale, DWORD flags, LPCWSTR s1, int c1,
        LPCWSTR s2, int c2, LPNLSVERSIONINFO ver, LPVOID reserved, LPARAM lparam)
{
    return CompareStringEx(locale, flags, s1, c1, s2, c2, ver, reserved, lparam);
}

HANDLE __cdecl __crtCreateEventExW(LPSECURITY_ATTRIBUTES sa, LPCWSTR name, DWORD flags, DWORD access)
{
    return CreateEventExW(sa, name, flags, access);
}

BOOL __cdecl __crtEnumSystemLocalesEx(LOCALE_ENUMPROCEX proc, DWORD flags, LPARAM lparam, LPVOID reserved)
{
    return EnumSystemLocalesEx(proc, flags, lparam, reserved);
}

DWORD __cdecl __crtFlsAlloc(PFLS_CALLBACK_FUNCTION cb)
{
    return FlsAlloc(cb);
}

BOOL __cdecl __crtFlsFree(DWORD idx)
{
    return FlsFree(idx);
}

PVOID __cdecl __crtFlsGetValue(DWORD idx)
{
    return FlsGetValue(idx);
}

BOOL __cdecl __crtFlsSetValue(DWORD idx, PVOID data)
{
    return FlsSetValue(idx, data);
}

int __cdecl __crtGetDateFormatEx(LPCWSTR locale, DWORD flags, const SYSTEMTIME *date,
        LPCWSTR fmt, LPWSTR buf, int cch, LPCWSTR cal)
{
    return GetDateFormatEx(locale, flags, date, fmt, buf, cch, cal);
}

BOOL __cdecl __crtGetFileInformationByHandleEx(HANDLE file, FILE_INFO_BY_HANDLE_CLASS cls,
        LPVOID info, DWORD size)
{
    return GetFileInformationByHandleEx(file, cls, info, size);
}

ULONGLONG __cdecl __crtGetTickCount64(void)
{
    return GetTickCount64();
}

int __cdecl __crtGetTimeFormatEx(LPCWSTR locale, DWORD flags, const SYSTEMTIME *time,
        LPCWSTR fmt, LPWSTR buf, int cch)
{
    return GetTimeFormatEx(locale, flags, time, fmt, buf, cch);
}

int __cdecl __crtGetUserDefaultLocaleName(LPWSTR buf, int cch)
{
    return GetUserDefaultLocaleName(buf, cch);
}

BOOL __cdecl __crtIsPackagedApp(void)
{
    return FALSE;
}

BOOL __cdecl __crtIsValidLocaleName(LPCWSTR locale)
{
    return IsValidLocaleName(locale);
}

int __cdecl __crtLCMapStringEx(LPCWSTR locale, DWORD flags, LPCWSTR src, int srclen,
        LPWSTR dst, int dstlen, LPNLSVERSIONINFO ver, LPVOID reserved, LPARAM lparam)
{
    return LCMapStringEx(locale, flags, src, srclen, dst, dstlen, ver, reserved, lparam);
}

BOOL __cdecl __crtSetFileInformationByHandle(HANDLE file, FILE_INFO_BY_HANDLE_CLASS cls,
        LPVOID info, DWORD size)
{
    return SetFileInformationByHandle(file, cls, info, size);
}

BOOL __cdecl __crtSetThreadStackGuarantee(PULONG stack_size)
{
    return SetThreadStackGuarantee(stack_size);
}

/* =========================================================================
 * 2. Locking & Synchronization Primitives
 *    (_ReentrantLock, _ReaderWriterLock, _SpinLock, _SpinWait, _Context)
 * ========================================================================= */

typedef struct
{
    volatile LONG count;
    volatile LONG owner;
} _ReentrantLock;

DEFINE_THISCALL_WRAPPER(_ReentrantLock_ctor, 4)
_ReentrantLock* __thiscall _ReentrantLock_ctor(_ReentrantLock *this)
{
    TRACE("(%p)\n", this);
    this->count = 0;
    this->owner = -1;
    return this;
}

DEFINE_THISCALL_WRAPPER(_ReentrantLock__TryAcquire, 4)
bool __thiscall _ReentrantLock__TryAcquire(_ReentrantLock *this)
{
    LONG tid = (LONG)GetCurrentThreadId();

    TRACE("(%p)\n", this);

    if (this->owner == tid)
    {
        this->count++;
        return TRUE;
    }

    if (InterlockedCompareExchange(&this->owner, tid, -1) == -1)
    {
        this->count = 1;
        return TRUE;
    }

    return FALSE;
}

DEFINE_THISCALL_WRAPPER(_ReentrantLock__Acquire, 4)
void __thiscall _ReentrantLock__Acquire(_ReentrantLock *this)
{
    LONG tid = (LONG)GetCurrentThreadId();
    int spin = 0;

    TRACE("(%p)\n", this);

    if (this->owner == tid)
    {
        this->count++;
        return;
    }

    while (InterlockedCompareExchange(&this->owner, tid, -1) != -1)
    {
        if (++spin > 1000)
        {
            spin = 0;
            SwitchToThread();
        }
    }
    this->count = 1;
}

DEFINE_THISCALL_WRAPPER(_ReentrantLock__Release, 4)
void __thiscall _ReentrantLock__Release(_ReentrantLock *this)
{
    TRACE("(%p)\n", this);

    if (--this->count == 0)
        InterlockedExchange(&this->owner, -1);
}

#define RWL_WRITER_BIT ((LONG)0x80000000)

DEFINE_THISCALL_WRAPPER(_ReaderWriterLock__AcquireRead, 4)
void __thiscall _ReaderWriterLock__AcquireRead(_ReaderWriterLock *this)
{
    int spin = 0;

    TRACE("(%p)\n", this);

    for (;;)
    {
        LONG cur = this->state;
        if (!(cur & RWL_WRITER_BIT))
        {
            if (InterlockedCompareExchange(&this->state, cur + 1, cur) == cur)
                return;
        }
        if (++spin > 1000)
        {
            spin = 0;
            SwitchToThread();
        }
    }
}

DEFINE_THISCALL_WRAPPER(_ReaderWriterLock__ReleaseRead, 4)
void __thiscall _ReaderWriterLock__ReleaseRead(_ReaderWriterLock *this)
{
    TRACE("(%p)\n", this);
    InterlockedDecrement(&this->state);
}

DEFINE_THISCALL_WRAPPER(_ReaderWriterLock__TryAcquireWrite, 4)
bool __thiscall _ReaderWriterLock__TryAcquireWrite(_ReaderWriterLock *this)
{
    TRACE("(%p)\n", this);
    return InterlockedCompareExchange(&this->state, RWL_WRITER_BIT, 0) == 0;
}

DEFINE_THISCALL_WRAPPER(_ReaderWriterLock__AcquireWrite, 4)
void __thiscall _ReaderWriterLock__AcquireWrite(_ReaderWriterLock *this)
{
    int spin = 0;

    TRACE("(%p)\n", this);

    while (InterlockedCompareExchange(&this->state, RWL_WRITER_BIT, 0) != 0)
    {
        if (++spin > 1000)
        {
            spin = 0;
            SwitchToThread();
        }
    }
}

DEFINE_THISCALL_WRAPPER(_ReaderWriterLock__ReleaseWrite, 4)
void __thiscall _ReaderWriterLock__ReleaseWrite(_ReaderWriterLock *this)
{
    TRACE("(%p)\n", this);
    InterlockedExchange(&this->state, 0);
}

typedef struct
{
    volatile LONG *lock;
} _SpinLock;

DEFINE_THISCALL_WRAPPER(_SpinLock_ctor, 8)
_SpinLock* __thiscall _SpinLock_ctor(_SpinLock *this, volatile LONG *flag)
{
    int spin = 0;

    TRACE("(%p %p)\n", this, flag);

    this->lock = flag;
    while (InterlockedCompareExchange(flag, 1, 0) != 0)
    {
        if (++spin > 1000)
        {
            spin = 0;
            SwitchToThread();
        }
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(_SpinLock_dtor, 4)
void __thiscall _SpinLock_dtor(_SpinLock *this)
{
    TRACE("(%p)\n", this);
    if (this->lock)
        InterlockedExchange(this->lock, 0);
}

DEFINE_THISCALL_WRAPPER(SpinWait_op_assign, 8)
SpinWait* __thiscall SpinWait_op_assign(SpinWait *this, const SpinWait *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
        *this = *rhs;
    return this;
}

DEFINE_THISCALL_WRAPPER(_Context_ctor_ctx, 8)
_Context* __thiscall _Context_ctor_ctx(_Context *this, Context *ctx)
{
    TRACE("(%p %p)\n", this, ctx);
    this->context = ctx;
    return this;
}

DEFINE_THISCALL_WRAPPER(_Context_default_ctor, 4)
_Context* __thiscall _Context_default_ctor(_Context *this)
{
    TRACE("(%p)\n", this);
    this->context = NULL;
    return this;
}

void __cdecl _Context__Oversubscribe(bool begin)
{
    TRACE("(%d)\n", begin);
}

/* =========================================================================
 * 3. ConCRT Topology / Utility / Tracing / Diagnostics
 * ========================================================================= */

void __cdecl Concurrency_details__UnderlyingYield(void)
{
    SwitchToThread();
}

ULONG __cdecl Concurrency_details_Log2(size_t val)
{
    ULONG res = 0;

    while (val >>= 1)
        res++;
    return res;
}

unsigned int __cdecl Concurrency_GetProcessorCount(void)
{
    DWORD count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);

    if (!count)
    {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        count = si.dwNumberOfProcessors;
    }
    return count ? count : 1;
}

unsigned int __cdecl Concurrency_GetProcessorNodeCount(void)
{
    ULONG highest = 0;

    if (GetNumaHighestNodeNumber(&highest))
        return highest + 1;
    return 1;
}

typedef enum
{
    CONCRT_OS_VISTA = 0,
    CONCRT_OS_WIN7 = 1,
    CONCRT_OS_WIN8 = 2,
    CONCRT_OS_WIN8_1 = 3
} OSVersion;

OSVersion __cdecl Concurrency_GetOSVersion(void)
{
    return CONCRT_OS_WIN8_1;
}

unsigned int __cdecl Concurrency_GetExecutionContextId(void)
{
    return Context_Id();
}

unsigned int __cdecl Concurrency_GetSchedulerId(void)
{
    return CurrentScheduler_Id();
}

static HANDLE shared_timer_queue;

HANDLE __cdecl Concurrency_details_GetSharedTimerQueue(void)
{
    HANDLE queue = shared_timer_queue;

    if (!queue)
    {
        HANDLE created = CreateTimerQueue();
        if (!created)
            return NULL;
        queue = InterlockedCompareExchangePointer(&shared_timer_queue, created, NULL);
        if (queue)
            DeleteTimerQueue(created);
        else
            queue = created;
    }
    return queue;
}

typedef struct
{
    ULONGLONG registration_handle;
    DWORD flags;
    BYTE level;
    BOOL enabled;
} _CONCRT_TRACE_INFO;

static _CONCRT_TRACE_INFO concrt_trace_info;

HRESULT __cdecl Concurrency_EnableTracing(void)
{
    TRACE("()\n");
    concrt_trace_info.enabled = TRUE;
    return S_OK;
}

HRESULT __cdecl Concurrency_DisableTracing(void)
{
    TRACE("()\n");
    concrt_trace_info.enabled = FALSE;
    return S_OK;
}

const _CONCRT_TRACE_INFO* __cdecl Concurrency__GetConcRTTraceInfo(void)
{
    TRACE("()\n");
    return &concrt_trace_info;
}

void __cdecl Concurrency_details__ConcRT_CoreAssert(const char *msg, const char *file, int line)
{
    ERR("ConcRT assertion failed: %s (%s:%d)\n", debugstr_a(msg), debugstr_a(file), line);
}

void __cdecl Concurrency_details__ConcRT_Assert(const char *msg, const char *file, int line)
{
    ERR("ConcRT assertion failed: %s (%s:%d)\n", debugstr_a(msg), debugstr_a(file), line);
}

void WINAPIV Concurrency_details__ConcRT_Trace(int level, const wchar_t *fmt, ...)
{
    TRACE("(%d %s)\n", level, debugstr_w(fmt));
}

void WINAPIV Concurrency_details__ConcRT_DumpMessage(const wchar_t *fmt, ...)
{
    TRACE("(%s)\n", debugstr_w(fmt));
}

static void (__cdecl *unobserved_exception_handler)(void);

void __cdecl Concurrency_details__SetUnobservedExceptionHandler(void (__cdecl *handler)(void))
{
    TRACE("(%p)\n", handler);
    InterlockedExchangePointer((void **)&unobserved_exception_handler, (void *)handler);
}

void __cdecl Concurrency_details__ReportUnobservedException(void)
{
    void (__cdecl *handler)(void) = unobserved_exception_handler;

    TRACE("()\n");
    if (handler)
    {
        handler();
        return;
    }
    RaiseFailFastException(NULL, NULL, FAIL_FAST_GENERATE_EXCEPTION_ADDRESS);
    abort();
}

size_t __cdecl Concurrency_details_platform_CaptureCallstack(void **stack_data,
        size_t max_frames, size_t skip_frames)
{
    TRACE("(%p %Iu %Iu)\n", stack_data, max_frames, skip_frames);
    if (!stack_data || !max_frames)
        return 0;
    return RtlCaptureStackBackTrace((DWORD)(skip_frames + 1), (DWORD)max_frames, stack_data, NULL);
}

static DWORD inline_depth_tls = TLS_OUT_OF_INDEXES;
static size_t fallback_inline_depth;

size_t* __cdecl _StackGuard__GetCurrentInlineDepth(void)
{
    DWORD slot = inline_depth_tls;
    size_t *depth;

    if (slot == TLS_OUT_OF_INDEXES)
    {
        DWORD allocated = TlsAlloc();
        if (allocated == TLS_OUT_OF_INDEXES)
            return &fallback_inline_depth;
        if (InterlockedCompareExchange((LONG *)&inline_depth_tls, (LONG)allocated,
                (LONG)TLS_OUT_OF_INDEXES) != (LONG)TLS_OUT_OF_INDEXES)
            TlsFree(allocated);
        slot = inline_depth_tls;
    }

    depth = TlsGetValue(slot);
    if (!depth)
    {
        depth = calloc(1, sizeof(*depth));
        if (!depth)
            return &fallback_inline_depth;
        TlsSetValue(slot, depth);
    }
    return depth;
}

/* location */
typedef struct
{
    DWORD type;
    DWORD reserved;
    ULONG_PTR id;
    void *extra;
} location;

location* __cdecl location_current(location *ret)
{
    TRACE("(%p)\n", ret);
    memset(ret, 0, sizeof(*ret));
    return ret;
}

location* __cdecl location__Current_node(location *ret)
{
    TRACE("(%p)\n", ret);
    ret->type = 1;
    ret->reserved = 0;
    ret->id = 0;
    ret->extra = NULL;
    return ret;
}

location* __cdecl location_from_numa_node(location *ret, unsigned short node)
{
    TRACE("(%p %u)\n", ret, node);
    ret->type = 1;
    ret->reserved = 0;
    ret->id = node;
    ret->extra = NULL;
    return ret;
}

void __cdecl Concurrency_set_task_execution_resources_mask(DWORD_PTR mask)
{
    TRACE("(%#Ix)\n", mask);
}

void __cdecl Concurrency_set_task_execution_resources_affinity(unsigned short count,
        PGROUP_AFFINITY affinity)
{
    TRACE("(%u %p)\n", count, affinity);
}

/* =========================================================================
 * 4. IResourceManager / CreateResourceManager
 * ========================================================================= */

typedef struct
{
    const vtable_ptr *vtable;
    LONG ref;
} ResourceManagerImpl;

extern const vtable_ptr ResourceManagerImpl_vtable;

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_Reference, 4)
unsigned int __thiscall ResourceManagerImpl_Reference(ResourceManagerImpl *this)
{
    return (unsigned int)InterlockedIncrement(&this->ref);
}

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_Release, 4)
unsigned int __thiscall ResourceManagerImpl_Release(ResourceManagerImpl *this)
{
    LONG r = InterlockedDecrement(&this->ref);
    return r > 0 ? (unsigned int)r : 0;
}

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_RegisterScheduler, 12)
void* __thiscall ResourceManagerImpl_RegisterScheduler(ResourceManagerImpl *this,
        void *scheduler, unsigned int version)
{
    FIXME("(%p %p %u) stub\n", this, scheduler, version);
    return NULL;
}

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_GetAvailableNodeCount, 4)
unsigned int __thiscall ResourceManagerImpl_GetAvailableNodeCount(ResourceManagerImpl *this)
{
    return Concurrency_GetProcessorNodeCount();
}

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_GetFirstNode, 4)
void* __thiscall ResourceManagerImpl_GetFirstNode(ResourceManagerImpl *this)
{
    FIXME("(%p) stub\n", this);
    return NULL;
}

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_CreateNodeTopology, 16)
void __thiscall ResourceManagerImpl_CreateNodeTopology(ResourceManagerImpl *this,
        unsigned int migration_enabled, unsigned int *core_count, unsigned int *node_count)
{
    TRACE("(%p %u %p %p)\n", this, migration_enabled, core_count, node_count);
    if (core_count)
        *core_count = Concurrency_GetProcessorCount();
    if (node_count)
        *node_count = Concurrency_GetProcessorNodeCount();
}

DEFINE_THISCALL_WRAPPER(ResourceManagerImpl_GetOSVersion, 4)
OSVersion __thiscall ResourceManagerImpl_GetOSVersion(ResourceManagerImpl *this)
{
    return Concurrency_GetOSVersion();
}

static ResourceManagerImpl global_resource_manager = { &ResourceManagerImpl_vtable, 1 };

void* __cdecl Concurrency_CreateResourceManager(void)
{
    TRACE("()\n");
    InterlockedIncrement(&global_resource_manager.ref);
    return &global_resource_manager;
}

/* =========================================================================
 * 5. ConCRT Exception Classes
 * ========================================================================= */

static exception* concrt_exc_init(exception *this, const char *str, const vtable_ptr *vtbl)
{
    exception__Copy_str(this, str);
    this->vtable = vtbl;
    return this;
}

DEFINE_RTTI_DATA(concrt_extra_exception, 0, ".?AVexception@std@@")

#define DEFINE_CONCRT_EXCEPTION(name, mangled) \
    extern const vtable_ptr name ## _vtable; \
    DEFINE_RTTI_DATA(name, 0, mangled, concrt_extra_exception_rtti_base_descriptor) \
    DEFINE_THISCALL_WRAPPER(name ## _ctor_str, 8) \
    exception* __thiscall name ## _ctor_str(exception *this, const char *str) \
    { \
        TRACE("(%p %s)\n", this, debugstr_a(str)); \
        return concrt_exc_init(this, str, &name ## _vtable); \
    } \
    DEFINE_THISCALL_WRAPPER(name ## _ctor, 4) \
    exception* __thiscall name ## _ctor(exception *this) \
    { \
        return name ## _ctor_str(this, NULL); \
    }

DEFINE_CONCRT_EXCEPTION(bad_target, ".?AVbad_target@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(context_self_unblock, ".?AVcontext_self_unblock@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(context_unblock_unbalanced, ".?AVcontext_unblock_unbalanced@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(default_scheduler_exists, ".?AVdefault_scheduler_exists@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(improper_scheduler_reference, ".?AVimproper_scheduler_reference@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(invalid_link_target, ".?AVinvalid_link_target@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(invalid_operation, ".?AVinvalid_operation@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(invalid_oversubscribe_operation, ".?AVinvalid_oversubscribe_operation@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(message_not_found, ".?AVmessage_not_found@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(nested_scheduler_missing_detach, ".?AVnested_scheduler_missing_detach@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(operation_timed_out, ".?AVoperation_timed_out@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(scheduler_not_attached, ".?AVscheduler_not_attached@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(unsupported_os, ".?AVunsupported_os@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(task_canceled, ".?AVtask_canceled@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(details_task_canceled, ".?AVtask_canceled@details@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(_Interruption_exception, ".?AV_Interruption_exception@details@Concurrency@@")

typedef struct
{
    exception e;
    HRESULT hr;
} scheduler_worker_creation_error;

extern const vtable_ptr scheduler_worker_creation_error_vtable;

DEFINE_RTTI_DATA(concrt_extra_srae, 0, ".?AVscheduler_resource_allocation_error@Concurrency@@",
        concrt_extra_exception_rtti_base_descriptor)
DEFINE_RTTI_DATA(scheduler_worker_creation_error, 0,
        ".?AVscheduler_worker_creation_error@Concurrency@@",
        concrt_extra_srae_rtti_base_descriptor, concrt_extra_exception_rtti_base_descriptor)

DEFINE_THISCALL_WRAPPER(scheduler_worker_creation_error_ctor_name, 12)
scheduler_worker_creation_error* __thiscall scheduler_worker_creation_error_ctor_name(
        scheduler_worker_creation_error *this, const char *name, HRESULT hr)
{
    TRACE("(%p %s %#lx)\n", this, debugstr_a(name), hr);
    concrt_exc_init(&this->e, name, &scheduler_worker_creation_error_vtable);
    this->hr = hr;
    return this;
}

DEFINE_THISCALL_WRAPPER(scheduler_worker_creation_error_ctor, 8)
scheduler_worker_creation_error* __thiscall scheduler_worker_creation_error_ctor(
        scheduler_worker_creation_error *this, HRESULT hr)
{
    return scheduler_worker_creation_error_ctor_name(this, NULL, hr);
}

/* =========================================================================
 * 6. _CancellationTokenState & _CancellationTokenRegistration (msvcr110)
 * ========================================================================= */

typedef struct _CancellationTokenState _CancellationTokenState;

typedef struct _CancellationTokenRegistration
{
    const vtable_ptr *vtable;
    volatile LONG ref_count;
    volatile LONG state;
    _CancellationTokenState *token_state;
    void (__cdecl *callback)(void *);
    void *data;
    struct list entry;
} _CancellationTokenRegistration;

struct _CancellationTokenState
{
    const vtable_ptr *vtable;
    volatile LONG ref_count;
    volatile LONG state_flag; /* 0 = active, 1 = canceling, 2 = canceled */
    CRITICAL_SECTION cs;
    struct list registrations;
};

extern const vtable_ptr _CancellationTokenState_vtable;
extern const vtable_ptr _CancellationTokenRegistration_vtable;

DEFINE_RTTI_DATA(_CancellationTokenState, 0, ".?AV_CancellationTokenState@details@Concurrency@@")
DEFINE_RTTI_DATA(_CancellationTokenRegistration, 0, ".?AV_CancellationTokenRegistration@details@Concurrency@@")

DEFINE_THISCALL_WRAPPER(_CancellationTokenRegistration__Invoke, 4)
void __thiscall _CancellationTokenRegistration__Invoke(_CancellationTokenRegistration *this)
{
    TRACE("(%p)\n", this);
    if (this && this->callback)
        this->callback(this->data);
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenRegistration_vector_dtor, 8)
_CancellationTokenRegistration* __thiscall _CancellationTokenRegistration_vector_dtor(
        _CancellationTokenRegistration *this, unsigned int flags)
{
    if (flags & 1)
        operator_delete(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState_ctor, 4)
_CancellationTokenState* __thiscall _CancellationTokenState_ctor(_CancellationTokenState *this)
{
    TRACE("(%p)\n", this);
    this->vtable = &_CancellationTokenState_vtable;
    this->ref_count = 1;
    this->state_flag = 0;
    InitializeCriticalSection(&this->cs);
    list_init(&this->registrations);
    return this;
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState_dtor, 4)
void __thiscall _CancellationTokenState_dtor(_CancellationTokenState *this)
{
    TRACE("(%p)\n", this);
    DeleteCriticalSection(&this->cs);
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState_vector_dtor, 8)
_CancellationTokenState* __thiscall _CancellationTokenState_vector_dtor(
        _CancellationTokenState *this, unsigned int flags)
{
    _CancellationTokenState_dtor(this);
    if (flags & 1)
        operator_delete(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState__Destroy, 4)
void __thiscall _CancellationTokenState__Destroy(_CancellationTokenState *this)
{
    TRACE("(%p)\n", this);
    if (!this)
        return;
    _CancellationTokenState_dtor(this);
    operator_delete(this);
}

_CancellationTokenState* __cdecl _CancellationTokenState__NewTokenState(void)
{
    _CancellationTokenState *state = operator_new(sizeof(*state));
    return _CancellationTokenState_ctor(state);
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState__RegisterCallback_reg, 8)
void __thiscall _CancellationTokenState__RegisterCallback_reg(
        _CancellationTokenState *this, _CancellationTokenRegistration *reg)
{
    BOOL already_canceled;

    TRACE("(%p %p)\n", this, reg);
    if (!this || !reg)
        return;

    reg->token_state = this;
    EnterCriticalSection(&this->cs);
    already_canceled = (this->state_flag != 0);
    if (!already_canceled)
        list_add_tail(&this->registrations, &reg->entry);
    LeaveCriticalSection(&this->cs);

    if (already_canceled)
        _CancellationTokenRegistration__Invoke(reg);
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState__RegisterCallback_fn, 16)
_CancellationTokenRegistration* __thiscall _CancellationTokenState__RegisterCallback_fn(
        _CancellationTokenState *this, void (__cdecl *cb)(void *), void *data, int initial_refs)
{
    _CancellationTokenRegistration *reg;

    TRACE("(%p %p %p %d)\n", this, cb, data, initial_refs);
    reg = operator_new(sizeof(*reg));
    memset(reg, 0, sizeof(*reg));
    reg->vtable = &_CancellationTokenRegistration_vtable;
    reg->ref_count = initial_refs > 0 ? initial_refs : 1;
    reg->callback = cb;
    reg->data = data;
    _CancellationTokenState__RegisterCallback_reg(this, reg);
    return reg;
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState__DeregisterCallback, 8)
void __thiscall _CancellationTokenState__DeregisterCallback(
        _CancellationTokenState *this, _CancellationTokenRegistration *reg)
{
    struct list *cur;

    TRACE("(%p %p)\n", this, reg);
    if (!this || !reg)
        return;

    EnterCriticalSection(&this->cs);
    LIST_FOR_EACH(cur, &this->registrations)
    {
        if (cur == &reg->entry)
        {
            list_remove(cur);
            break;
        }
    }
    LeaveCriticalSection(&this->cs);
}

DEFINE_THISCALL_WRAPPER(_CancellationTokenState__Cancel, 4)
void __thiscall _CancellationTokenState__Cancel(_CancellationTokenState *this)
{
    struct list pending = LIST_INIT(pending);
    _CancellationTokenRegistration *reg, *next;

    TRACE("(%p)\n", this);
    if (!this)
        return;

    EnterCriticalSection(&this->cs);
    if (this->state_flag == 0)
    {
        this->state_flag = 1;
        list_move_tail(&pending, &this->registrations);
    }
    LeaveCriticalSection(&this->cs);

    LIST_FOR_EACH_ENTRY_SAFE(reg, next, &pending, _CancellationTokenRegistration, entry)
    {
        list_remove(&reg->entry);
        _CancellationTokenRegistration__Invoke(reg);
    }

    InterlockedExchange(&this->state_flag, 2);
}

/* =========================================================================
 * 7. _StructuredTaskCollection / _TaskCollection / _AsyncTaskCollection
 * ========================================================================= */

DEFINE_THISCALL_WRAPPER(_StructuredTaskCollection__Abort, 4)
void __thiscall _StructuredTaskCollection__Abort(_StructuredTaskCollection *this)
{
    TRACE("(%p)\n", this);
    _StructuredTaskCollection__Cancel(this);
}

DEFINE_THISCALL_WRAPPER(_StructuredTaskCollection__CleanupToken, 4)
void __thiscall _StructuredTaskCollection__CleanupToken(_StructuredTaskCollection *this)
{
    TRACE("(%p)\n", this);
}

typedef struct
{
    _StructuredTaskCollection base;
} _TaskCollection;

DEFINE_THISCALL_WRAPPER(_TaskCollection_ctor_token, 8)
_TaskCollection* __thiscall _TaskCollection_ctor_token(_TaskCollection *this, void *token)
{
    TRACE("(%p %p)\n", this, token);
#if _MSVCR_VER >= 110
    _StructuredTaskCollection_ctor(&this->base, token);
#else
    memset(&this->base, 0, sizeof(this->base));
    this->base.finished = FINISHED_INITIAL;
#endif
    return this;
}

DEFINE_THISCALL_WRAPPER(_TaskCollection_ctor, 4)
_TaskCollection* __thiscall _TaskCollection_ctor(_TaskCollection *this)
{
    return _TaskCollection_ctor_token(this, NULL);
}

DEFINE_THISCALL_WRAPPER(_TaskCollection_dtor, 4)
void __thiscall _TaskCollection_dtor(_TaskCollection *this)
{
    TRACE("(%p)\n", this);
#if _MSVCR_VER >= 120
    _StructuredTaskCollection_dtor(&this->base);
#endif
}

DEFINE_THISCALL_WRAPPER(_TaskCollection__Cancel, 4)
void __thiscall _TaskCollection__Cancel(_TaskCollection *this)
{
    TRACE("(%p)\n", this);
    _StructuredTaskCollection__Cancel(&this->base);
}

DEFINE_THISCALL_WRAPPER(_TaskCollection__IsCanceling, 4)
bool __thiscall _TaskCollection__IsCanceling(_TaskCollection *this)
{
    TRACE("(%p)\n", this);
    return _StructuredTaskCollection__IsCanceling(&this->base);
}

DEFINE_THISCALL_WRAPPER(_TaskCollection__Schedule, 8)
void __thiscall _TaskCollection__Schedule(_TaskCollection *this, _UnrealizedChore *chore)
{
    TRACE("(%p %p)\n", this, chore);
    _StructuredTaskCollection__Schedule(&this->base, chore);
}

DEFINE_THISCALL_WRAPPER(_TaskCollection__Schedule_loc, 12)
void __thiscall _TaskCollection__Schedule_loc(_TaskCollection *this,
        _UnrealizedChore *chore, location *loc)
{
    TRACE("(%p %p %p)\n", this, chore, loc);
#if _MSVCR_VER >= 110
    _StructuredTaskCollection__Schedule_loc(&this->base, chore, loc);
#else
    _StructuredTaskCollection__Schedule(&this->base, chore);
#endif
}

_TaskCollectionStatus __stdcall _TaskCollection__RunAndWait(_TaskCollection *this,
        _UnrealizedChore *chore)
{
    TRACE("(%p %p)\n", this, chore);
    return _StructuredTaskCollection__RunAndWait(&this->base, chore);
}

typedef struct
{
    const vtable_ptr *vtable;
    volatile LONG ref_count;
    _TaskCollection base;
} _AsyncTaskCollection;

extern const vtable_ptr _AsyncTaskCollection_vtable;
DEFINE_RTTI_DATA(_AsyncTaskCollection, 0, ".?AV_AsyncTaskCollection@details@Concurrency@@")

DEFINE_THISCALL_WRAPPER(_AsyncTaskCollection_vector_dtor, 8)
_AsyncTaskCollection* __thiscall _AsyncTaskCollection_vector_dtor(
        _AsyncTaskCollection *this, unsigned int flags)
{
    TRACE("(%p %x)\n", this, flags);
    if (flags & 1)
        operator_delete(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(_AsyncTaskCollection__Destroy, 4)
void __thiscall _AsyncTaskCollection__Destroy(_AsyncTaskCollection *this)
{
    TRACE("(%p)\n", this);
    if (!this)
        return;
    operator_delete(this);
}

_AsyncTaskCollection* __cdecl _AsyncTaskCollection__NewCollection(void *token)
{
    _AsyncTaskCollection *col;

    TRACE("(%p)\n", token);

    col = operator_new(sizeof(*col));
    col->vtable = &_AsyncTaskCollection_vtable;
    col->ref_count = 1;
    _TaskCollection_ctor_token(&col->base, token);
    return col;
}

/* =========================================================================
 * Vtables
 * ========================================================================= */

DEFINE_RTTI_DATA(ResourceManagerImpl, 0, ".?AUIResourceManager@Concurrency@@")

#define ADD_CONCRT_EXCEPTION_VTABLE(name) \
    __ASM_VTABLE(name, \
            VTABLE_ADD_FUNC(exception_vector_dtor) \
            VTABLE_ADD_FUNC(exception_what));

__ASM_BLOCK_BEGIN(msvcr100_120_extra_vtables)
    __ASM_VTABLE(ResourceManagerImpl,
            VTABLE_ADD_FUNC(ResourceManagerImpl_Reference)
            VTABLE_ADD_FUNC(ResourceManagerImpl_Release)
            VTABLE_ADD_FUNC(ResourceManagerImpl_RegisterScheduler)
            VTABLE_ADD_FUNC(ResourceManagerImpl_GetAvailableNodeCount)
            VTABLE_ADD_FUNC(ResourceManagerImpl_GetFirstNode)
            VTABLE_ADD_FUNC(ResourceManagerImpl_CreateNodeTopology)
            VTABLE_ADD_FUNC(ResourceManagerImpl_GetOSVersion));
    ADD_CONCRT_EXCEPTION_VTABLE(bad_target)
    ADD_CONCRT_EXCEPTION_VTABLE(context_self_unblock)
    ADD_CONCRT_EXCEPTION_VTABLE(context_unblock_unbalanced)
    ADD_CONCRT_EXCEPTION_VTABLE(default_scheduler_exists)
    ADD_CONCRT_EXCEPTION_VTABLE(improper_scheduler_reference)
    ADD_CONCRT_EXCEPTION_VTABLE(invalid_link_target)
    ADD_CONCRT_EXCEPTION_VTABLE(invalid_operation)
    ADD_CONCRT_EXCEPTION_VTABLE(invalid_oversubscribe_operation)
    ADD_CONCRT_EXCEPTION_VTABLE(message_not_found)
    ADD_CONCRT_EXCEPTION_VTABLE(nested_scheduler_missing_detach)
    ADD_CONCRT_EXCEPTION_VTABLE(operation_timed_out)
    ADD_CONCRT_EXCEPTION_VTABLE(scheduler_not_attached)
    ADD_CONCRT_EXCEPTION_VTABLE(unsupported_os)
    ADD_CONCRT_EXCEPTION_VTABLE(task_canceled)
    ADD_CONCRT_EXCEPTION_VTABLE(details_task_canceled)
    ADD_CONCRT_EXCEPTION_VTABLE(_Interruption_exception)
    ADD_CONCRT_EXCEPTION_VTABLE(scheduler_worker_creation_error)
    __ASM_VTABLE(_CancellationTokenState,
            VTABLE_ADD_FUNC(_CancellationTokenState_vector_dtor)
            VTABLE_ADD_FUNC(_CancellationTokenState__Destroy));
    __ASM_VTABLE(_CancellationTokenRegistration,
            VTABLE_ADD_FUNC(_CancellationTokenRegistration_vector_dtor)
            VTABLE_ADD_FUNC(_CancellationTokenRegistration__Invoke));
    __ASM_VTABLE(_AsyncTaskCollection,
            VTABLE_ADD_FUNC(_AsyncTaskCollection_vector_dtor)
            VTABLE_ADD_FUNC(_AsyncTaskCollection__Destroy));
__ASM_BLOCK_END

#endif /* _MSVCR_VER >= 100 && _MSVCR_VER <= 120 */
