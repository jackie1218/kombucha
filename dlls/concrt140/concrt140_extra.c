/*
 * Clean-room extra Concurrency Runtime implementations for concrt140.dll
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
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winternl.h"
#include "guiddef.h"
#include "wine/debug.h"
#include "wine/list.h"
#include "msvcrt.h"
#include "details.h"

WINE_DEFAULT_DEBUG_CHANNEL(concrt);

/* =========================================================================
 * External declarations from concrt140.c and msvcrt/concurrency.c
 * ========================================================================= */

extern const vtable_ptr type_info_vtable;
extern const vtable_ptr exception_vtable;
void* __thiscall exception_vector_dtor(exception*, unsigned int);
const char* __thiscall exception_what(exception*);
void __thiscall exception_dtor(exception*);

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

_StructuredTaskCollection* __thiscall _StructuredTaskCollection_ctor(
        _StructuredTaskCollection*, void*);
void __thiscall _StructuredTaskCollection_dtor(_StructuredTaskCollection*);
void __thiscall _StructuredTaskCollection__Cancel(_StructuredTaskCollection*);
void __thiscall _StructuredTaskCollection__Schedule(_StructuredTaskCollection*, _UnrealizedChore*);
void __thiscall _StructuredTaskCollection__Schedule_loc(_StructuredTaskCollection*,
        _UnrealizedChore*, void*);
_TaskCollectionStatus __stdcall _StructuredTaskCollection__RunAndWait(
        _StructuredTaskCollection*, _UnrealizedChore*);
bool __thiscall _StructuredTaskCollection__IsCanceling(_StructuredTaskCollection*);

typedef struct
{
    LONG state;
    LONG count;
} _ReaderWriterLock;

/* =========================================================================
 * 1. ETW ConcRT Event GUID Constants (13 missing exports)
 * ========================================================================= */

const GUID ConcRT_AgentEventGuid =
    { 0xb9b5b78c, 0x0713, 0x4898, { 0xa2, 0x1a, 0xc6, 0x79, 0x49, 0xdc, 0xed, 0x07 } };
const GUID ConcRT_ChoreEventGuid =
    { 0x7e854ec7, 0xcdc4, 0x405a, { 0xb5, 0xb2, 0xaa, 0xf7, 0xc9, 0xe7, 0xd4, 0x0c } };
const GUID ConcRT_ConcRTEventGuid =
    { 0x72b14a7d, 0x704c, 0x423e, { 0x92, 0xf8, 0x7e, 0x6d, 0x64, 0xbc, 0xb9, 0x2a } };
const GUID ConcRT_ProviderGuid =
    { 0xf7b697a3, 0x4db5, 0x4d3b, { 0xbe, 0x71, 0xc4, 0xd2, 0x84, 0xe6, 0x59, 0x2f } };
const GUID ConcRT_ContextEventGuid =
    { 0x5727a00f, 0x50be, 0x4519, { 0x82, 0x56, 0xf7, 0x69, 0x98, 0x71, 0xfe, 0xcb } };
const GUID ConcRT_LockEventGuid =
    { 0x79a60dc6, 0x5fc8, 0x4952, { 0xa4, 0x1c, 0x11, 0x63, 0xae, 0xec, 0x5e, 0xb8 } };
const GUID ConcRT_PPLParallelForEventGuid =
    { 0x31c8da6b, 0x6165, 0x4042, { 0x8b, 0x92, 0x94, 0x9e, 0x31, 0x5f, 0x4d, 0x84 } };
const GUID ConcRT_PPLParallelForeachEventGuid =
    { 0x5cb7d785, 0x9d66, 0x465d, { 0xba, 0xe1, 0x46, 0x11, 0x06, 0x1b, 0x54, 0x34 } };
const GUID ConcRT_PPLParallelInvokeEventGuid =
    { 0xd1b5b133, 0xec3d, 0x49f4, { 0x98, 0xa3, 0x46, 0x4d, 0x1a, 0x9e, 0x46, 0x82 } };
const GUID ConcRT_ResourceManagerEventGuid =
    { 0x2718d25b, 0x5bf5, 0x4479, { 0x8e, 0x88, 0xba, 0xbc, 0x64, 0xbd, 0xbf, 0xca } };
const GUID ConcRT_ScheduleGroupEventGuid =
    { 0xe8a3bf1f, 0xa86b, 0x4390, { 0x9c, 0x60, 0x53, 0x90, 0xb9, 0x69, 0xd2, 0x2c } };
const GUID ConcRT_SchedulerEventGuid =
    { 0xe2091f8a, 0x1e0a, 0x4731, { 0x84, 0xa2, 0x0d, 0xd5, 0x7c, 0x8a, 0x52, 0x61 } };
const GUID ConcRT_VirtualProcessorEventGuid =
    { 0x2f27805f, 0x1676, 0x4ecc, { 0x96, 0xfa, 0x7e, 0xb0, 0x9d, 0x44, 0x30, 0x2f } };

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

/* _ReaderWriterLock: state bit 31 = writer active, bits 0..30 = reader count */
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

/* _SpinLock */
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

/* _SpinWait operator= */
DEFINE_THISCALL_WRAPPER(SpinWait_op_assign, 8)
SpinWait* __thiscall SpinWait_op_assign(SpinWait *this, const SpinWait *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this != rhs)
        *this = *rhs;
    return this;
}

/* _Context */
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
 * 3. System / Topology / Utility / Tracing / Allocator Functions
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

#define CONCRT_CACHE_LINE_SIZE 64

size_t __cdecl Concurrency_details_NFS_GetLineSize(void)
{
    return CONCRT_CACHE_LINE_SIZE;
}

void* __cdecl Concurrency_details_NFS_Allocate(size_t n_element, size_t element_size, void *hint)
{
    size_t total;
    void *ptr;

    TRACE("(%Iu %Iu %p)\n", n_element, element_size, hint);

    if (element_size && n_element > (~(size_t)0) / element_size)
        _Xmem();

    total = n_element * element_size;
    if (!total)
        total = 1;

    ptr = _aligned_malloc(total, CONCRT_CACHE_LINE_SIZE);
    if (!ptr)
        _Xmem();
    return ptr;
}

void __cdecl Concurrency_details_NFS_Free(void *ptr)
{
    TRACE("(%p)\n", ptr);
    _aligned_free(ptr);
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

void WINAPIV Concurrency_details__ConcRT_Trace(int level, const wchar_t *fmt, ...)
{
    TRACE("(%d %s)\n", level, debugstr_w(fmt));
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
 * 5. Exception Classes (13 classes, 26 constructors)
 * ========================================================================= */

static exception* concrt_exc_init(exception *this, const char *str, const vtable_ptr *vtbl)
{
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
DEFINE_CONCRT_EXCEPTION(invalid_oversubscribe_operation, ".?AVinvalid_oversubscribe_operation@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(message_not_found, ".?AVmessage_not_found@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(nested_scheduler_missing_detach, ".?AVnested_scheduler_missing_detach@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(operation_timed_out, ".?AVoperation_timed_out@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(scheduler_not_attached, ".?AVscheduler_not_attached@Concurrency@@")
DEFINE_CONCRT_EXCEPTION(unsupported_os, ".?AVunsupported_os@Concurrency@@")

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
 * 6. _StructuredTaskCollection / _TaskCollection / _AsyncTaskCollection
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
    _StructuredTaskCollection_ctor(&this->base, token);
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
    _StructuredTaskCollection_dtor(&this->base);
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
    _StructuredTaskCollection__Schedule_loc(&this->base, chore, loc);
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
    _TaskCollection base;
} _AsyncTaskCollection;

extern const vtable_ptr _AsyncTaskCollection_vtable;
DEFINE_RTTI_DATA(_AsyncTaskCollection, 0, ".?AV_AsyncTaskCollection@details@Concurrency@@")

DEFINE_THISCALL_WRAPPER(_AsyncTaskCollection__Destroy, 4)
void __thiscall _AsyncTaskCollection__Destroy(_AsyncTaskCollection *this)
{
    TRACE("(%p)\n", this);
    if (!this)
        return;
    _TaskCollection_dtor(&this->base);
    operator_delete(this);
}

_AsyncTaskCollection* __cdecl _AsyncTaskCollection__NewCollection(void *token)
{
    _AsyncTaskCollection *col;

    TRACE("(%p)\n", token);

    col = operator_new(sizeof(*col));
    col->vtable = &_AsyncTaskCollection_vtable;
    _TaskCollection_ctor_token(&col->base, token);
    return col;
}

/* =========================================================================
 * 7. _Concurrent_queue_iterator_base_v4
 * ========================================================================= */

typedef struct _Page
{
    struct _Page *_Next;
    size_t _Mask;
    char data[1];
} _Page;

typedef struct
{
    LONG lock;
    _Page *head;
    _Page *tail;
    size_t head_pos;
    size_t tail_pos;
} threadsafe_queue;

#define QUEUES_NO 8

typedef struct
{
    size_t tail_pos;
    size_t head_pos;
    threadsafe_queue queues[QUEUES_NO];
} queue_data;

typedef struct
{
    const vtable_ptr *vtable;
    queue_data *data;
    size_t alloc_count;
    size_t item_size;
} _Concurrent_queue_base_v4;

typedef struct
{
    const _Concurrent_queue_base_v4 *queue;
    size_t pos;
} queue_iter_rep;

typedef struct
{
    queue_iter_rep *rep;
    void *item;
} _Concurrent_queue_iterator_base_v4;

static void* queue_iter_find_item(const _Concurrent_queue_base_v4 *q, size_t pos)
{
    const threadsafe_queue *sub;
    size_t sub_id, page_id, cur_page_id;
    const _Page *p;

    if (!q || !q->data || pos >= q->data->tail_pos)
        return NULL;

    sub = &q->data->queues[pos % QUEUES_NO];
    sub_id = pos / QUEUES_NO;
    page_id = sub_id & ~(q->alloc_count - 1);
    cur_page_id = sub->head_pos & ~(q->alloc_count - 1);
    p = sub->head;

    while (p && cur_page_id < page_id)
    {
        p = p->_Next;
        cur_page_id += q->alloc_count;
    }

    if (!p || cur_page_id != page_id)
        return NULL;

    if (!(p->_Mask & ((size_t)1 << (sub_id - page_id))))
        return NULL;

    return (char *)p->data + (sub_id - page_id) * q->item_size;
}

static void queue_iter_sync(_Concurrent_queue_iterator_base_v4 *this)
{
    const _Concurrent_queue_base_v4 *q;

    this->item = NULL;
    if (!this->rep || !this->rep->queue || !this->rep->queue->data)
        return;

    q = this->rep->queue;
    while (this->rep->pos < q->data->tail_pos)
    {
        void *found = queue_iter_find_item(q, this->rep->pos);
        if (found)
        {
            this->item = found;
            return;
        }
        this->rep->pos++;
    }
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4_ctor, 8)
_Concurrent_queue_iterator_base_v4* __thiscall _Concurrent_queue_iterator_base_v4_ctor(
        _Concurrent_queue_iterator_base_v4 *this, const _Concurrent_queue_base_v4 *queue)
{
    TRACE("(%p %p)\n", this, queue);

    this->rep = operator_new(sizeof(*this->rep));
    this->rep->queue = queue;
    this->rep->pos = (queue && queue->data) ? queue->data->head_pos : 0;
    queue_iter_sync(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4_dtor, 4)
void __thiscall _Concurrent_queue_iterator_base_v4_dtor(_Concurrent_queue_iterator_base_v4 *this)
{
    TRACE("(%p)\n", this);
    operator_delete(this->rep);
    this->rep = NULL;
    this->item = NULL;
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4__Advance, 4)
void __thiscall _Concurrent_queue_iterator_base_v4__Advance(_Concurrent_queue_iterator_base_v4 *this)
{
    TRACE("(%p)\n", this);
    if (!this->rep || !this->rep->queue || !this->rep->queue->data)
    {
        this->item = NULL;
        return;
    }
    this->rep->pos++;
    queue_iter_sync(this);
}

DEFINE_THISCALL_WRAPPER(_Concurrent_queue_iterator_base_v4__Assign, 8)
void __thiscall _Concurrent_queue_iterator_base_v4__Assign(
        _Concurrent_queue_iterator_base_v4 *this, const _Concurrent_queue_iterator_base_v4 *rhs)
{
    TRACE("(%p %p)\n", this, rhs);
    if (this == rhs)
        return;

    if (!rhs->rep)
    {
        operator_delete(this->rep);
        this->rep = NULL;
        this->item = NULL;
        return;
    }

    if (!this->rep)
        this->rep = operator_new(sizeof(*this->rep));
    *this->rep = *rhs->rep;
    this->item = rhs->item;
}

/* =========================================================================
 * 8. Concurrency::agent
 * ========================================================================= */

typedef enum
{
    AGENT_STATUS_CREATED = 0,
    AGENT_STATUS_RUNNABLE = 1,
    AGENT_STATUS_STARTED = 2,
    AGENT_STATUS_DONE = 3,
    AGENT_STATUS_CANCELED = 4
} agent_status;

typedef struct
{
    const vtable_ptr *vtable;
} Concurrency_agent;

extern const vtable_ptr Concurrency_agent_vtable;
DEFINE_RTTI_DATA(Concurrency_agent, 0, ".?AVagent@Concurrency@@")

#define call_agent_run(this) CALL_VTBL_FUNC(this, 4, void, (Concurrency_agent*), (this))

struct agent_entry
{
    struct list entry;
    Concurrency_agent *agent;
    Scheduler *scheduler;
    ScheduleGroup *schedule_group;
    volatile LONG status;
    HANDLE done_event;
    HANDLE thread;
};

static CRITICAL_SECTION agent_table_cs;
static CRITICAL_SECTION_DEBUG agent_table_cs_debug =
{
    0, 0, &agent_table_cs,
    { &agent_table_cs_debug.ProcessLocksList, &agent_table_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": agent_table_cs") }
};
static CRITICAL_SECTION agent_table_cs = { &agent_table_cs_debug, -1, 0, 0, 0, 0 };
static struct list agent_list = LIST_INIT(agent_list);

static struct agent_entry* find_agent_entry_locked(Concurrency_agent *a)
{
    struct agent_entry *e;

    LIST_FOR_EACH_ENTRY(e, &agent_list, struct agent_entry, entry)
    {
        if (e->agent == a)
            return e;
    }
    return NULL;
}

static Concurrency_agent* agent_init_common(Concurrency_agent *this,
        Scheduler *sched, ScheduleGroup *group)
{
    struct agent_entry *e;

    this->vtable = &Concurrency_agent_vtable;

    e = calloc(1, sizeof(*e));
    if (e)
    {
        e->agent = this;
        e->scheduler = sched;
        e->schedule_group = group;
        e->status = AGENT_STATUS_CREATED;
        e->done_event = CreateEventW(NULL, TRUE, FALSE, NULL);
        EnterCriticalSection(&agent_table_cs);
        list_add_head(&agent_list, &e->entry);
        LeaveCriticalSection(&agent_table_cs);
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(agent_ctor, 4)
Concurrency_agent* __thiscall agent_ctor(Concurrency_agent *this)
{
    TRACE("(%p)\n", this);
    return agent_init_common(this, NULL, NULL);
}

DEFINE_THISCALL_WRAPPER(agent_ctor_scheduler, 8)
Concurrency_agent* __thiscall agent_ctor_scheduler(Concurrency_agent *this, Scheduler *sched)
{
    TRACE("(%p %p)\n", this, sched);
    return agent_init_common(this, sched, NULL);
}

DEFINE_THISCALL_WRAPPER(agent_ctor_schedule_group, 8)
Concurrency_agent* __thiscall agent_ctor_schedule_group(Concurrency_agent *this,
        ScheduleGroup *group)
{
    TRACE("(%p %p)\n", this, group);
    return agent_init_common(this, NULL, group);
}

DEFINE_THISCALL_WRAPPER(agent_dtor, 4)
void __thiscall agent_dtor(Concurrency_agent *this)
{
    struct agent_entry *e;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e)
        list_remove(&e->entry);
    LeaveCriticalSection(&agent_table_cs);

    if (e)
    {
        if (e->thread)
            CloseHandle(e->thread);
        if (e->done_event)
            CloseHandle(e->done_event);
        free(e);
    }
}

DEFINE_THISCALL_WRAPPER(agent_vector_dtor, 8)
Concurrency_agent* __thiscall agent_vector_dtor(Concurrency_agent *this, unsigned int flags)
{
    agent_dtor(this);
    if (flags & 1)
        operator_delete(this);
    return this;
}

DEFINE_THISCALL_WRAPPER(agent_run_purecall, 4)
void __thiscall agent_run_purecall(Concurrency_agent *this)
{
    ERR("pure virtual agent::run called on %p\n", this);
}

DEFINE_THISCALL_WRAPPER(agent_done, 4)
bool __thiscall agent_done(Concurrency_agent *this)
{
    struct agent_entry *e;
    bool res = FALSE;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e && e->status == AGENT_STATUS_STARTED)
    {
        InterlockedExchange(&e->status, AGENT_STATUS_DONE);
        if (e->done_event)
            SetEvent(e->done_event);
        res = TRUE;
    }
    LeaveCriticalSection(&agent_table_cs);
    return res;
}

static unsigned int WINAPI agent_thread_proc(void *arg)
{
    Concurrency_agent *a = arg;
    struct agent_entry *e;

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(a);
    if (e)
        InterlockedExchange(&e->status, AGENT_STATUS_STARTED);
    LeaveCriticalSection(&agent_table_cs);

    call_agent_run(a);
    agent_done(a);
    return 0;
}

DEFINE_THISCALL_WRAPPER(agent_start, 4)
bool __thiscall agent_start(Concurrency_agent *this)
{
    struct agent_entry *e;
    HANDLE h;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (!e || e->status != AGENT_STATUS_CREATED)
    {
        LeaveCriticalSection(&agent_table_cs);
        return FALSE;
    }

    InterlockedExchange(&e->status, AGENT_STATUS_RUNNABLE);
    h = (HANDLE)_beginthreadex(NULL, 0, agent_thread_proc, this, 0, NULL);
    if (!h)
    {
        InterlockedExchange(&e->status, AGENT_STATUS_CREATED);
        LeaveCriticalSection(&agent_table_cs);
        return FALSE;
    }
    e->thread = h;
    LeaveCriticalSection(&agent_table_cs);
    return TRUE;
}

DEFINE_THISCALL_WRAPPER(agent_cancel, 4)
bool __thiscall agent_cancel(Concurrency_agent *this)
{
    struct agent_entry *e;
    bool res = FALSE;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e && (e->status == AGENT_STATUS_CREATED || e->status == AGENT_STATUS_RUNNABLE))
    {
        InterlockedExchange(&e->status, AGENT_STATUS_CANCELED);
        if (e->done_event)
            SetEvent(e->done_event);
        res = TRUE;
    }
    LeaveCriticalSection(&agent_table_cs);
    return res;
}

DEFINE_THISCALL_WRAPPER(agent_status_get, 4)
agent_status __thiscall agent_status_get(Concurrency_agent *this)
{
    struct agent_entry *e;
    agent_status st = AGENT_STATUS_CREATED;

    TRACE("(%p)\n", this);

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(this);
    if (e)
        st = (agent_status)e->status;
    LeaveCriticalSection(&agent_table_cs);
    return st;
}

DEFINE_THISCALL_WRAPPER(agent_status_port, 4)
void* __thiscall agent_status_port(Concurrency_agent *this)
{
    TRACE("(%p)\n", this);
    return (char *)this + 8;
}

agent_status __cdecl agent_wait(Concurrency_agent *a, unsigned int timeout)
{
    HANDLE ev = NULL;
    struct agent_entry *e;

    TRACE("(%p %u)\n", a, timeout);

    if (!a)
        return AGENT_STATUS_CANCELED;

    EnterCriticalSection(&agent_table_cs);
    e = find_agent_entry_locked(a);
    if (e)
        ev = e->done_event;
    LeaveCriticalSection(&agent_table_cs);

    if (ev)
        WaitForSingleObject(ev, timeout);

    return agent_status_get(a);
}

void __cdecl agent_wait_for_all(size_t count, Concurrency_agent **agents,
        agent_status *statuses, unsigned int timeout)
{
    ULONGLONG start = GetTickCount64();
    size_t i;

    TRACE("(%Iu %p %p %u)\n", count, agents, statuses, timeout);

    for (i = 0; i < count; i++)
    {
        unsigned int rem = timeout;
        agent_status st;

        if (timeout != INFINITE)
        {
            ULONGLONG elapsed = GetTickCount64() - start;
            rem = (elapsed >= timeout) ? 0 : (unsigned int)(timeout - elapsed);
        }

        st = agent_wait(agents[i], rem);
        if (statuses)
            statuses[i] = st;
    }
}

void __cdecl agent_wait_for_one(size_t count, Concurrency_agent **agents,
        agent_status *status_out, size_t *index_out, unsigned int timeout)
{
    HANDLE handles[MAXIMUM_WAIT_OBJECTS];
    size_t i, n;
    DWORD wait_res;

    TRACE("(%Iu %p %p %p %u)\n", count, agents, status_out, index_out, timeout);

    if (!count || !agents)
        return;

    n = count < MAXIMUM_WAIT_OBJECTS ? count : MAXIMUM_WAIT_OBJECTS;

    EnterCriticalSection(&agent_table_cs);
    for (i = 0; i < n; i++)
    {
        struct agent_entry *e = find_agent_entry_locked(agents[i]);
        handles[i] = e ? e->done_event : NULL;
    }
    LeaveCriticalSection(&agent_table_cs);

    wait_res = WaitForMultipleObjects((DWORD)n, handles, FALSE, timeout);
    if (wait_res >= WAIT_OBJECT_0 && wait_res < WAIT_OBJECT_0 + n)
    {
        size_t idx = wait_res - WAIT_OBJECT_0;
        if (index_out)
            *index_out = idx;
        if (status_out)
            *status_out = agent_status_get(agents[idx]);
    }
}

/* =========================================================================
 * Vtables
 * ========================================================================= */

DEFINE_RTTI_DATA(ResourceManagerImpl, 0, ".?AUIResourceManager@Concurrency@@")

#define ADD_CONCRT_EXCEPTION_VTABLE(name) \
    __ASM_VTABLE(name, \
            VTABLE_ADD_FUNC(exception_vector_dtor) \
            VTABLE_ADD_FUNC(exception_what));

__ASM_BLOCK_BEGIN(concrt140_extra_vtables)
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
    ADD_CONCRT_EXCEPTION_VTABLE(invalid_oversubscribe_operation)
    ADD_CONCRT_EXCEPTION_VTABLE(message_not_found)
    ADD_CONCRT_EXCEPTION_VTABLE(nested_scheduler_missing_detach)
    ADD_CONCRT_EXCEPTION_VTABLE(operation_timed_out)
    ADD_CONCRT_EXCEPTION_VTABLE(scheduler_not_attached)
    ADD_CONCRT_EXCEPTION_VTABLE(unsupported_os)
    ADD_CONCRT_EXCEPTION_VTABLE(scheduler_worker_creation_error)
    __ASM_VTABLE(_AsyncTaskCollection,
            VTABLE_ADD_FUNC(_AsyncTaskCollection__Destroy));
    __ASM_VTABLE(Concurrency_agent,
            VTABLE_ADD_FUNC(agent_vector_dtor)
            VTABLE_ADD_FUNC(agent_run_purecall));
__ASM_BLOCK_END
