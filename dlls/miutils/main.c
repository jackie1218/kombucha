/*
 * Management Infrastructure Utilities (miutils.dll) - core & C++ exports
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/asm.h"
#include "wine/debug.h"

#include "miutils_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(miutils);

/* ============================================================================
 * C++ class exports (ordinals 1..26)
 * ============================================================================ */

struct CAutoSetActivityId
{
    GUID prev_activity_id;
    BOOL is_set;
};

struct CCritSec
{
    CRITICAL_SECTION cs;
};

struct MiSchema
{
    const void *vtable;
    LONG flags;
};

struct StaticSchema
{
    struct MiSchema base;
    const void *module;
};

struct WMISchema
{
    struct MiSchema base;
    BOOL initialized;
    BOOL use_cache;
    void *reserved[18];
};

static const void *const dynamic_schema_vtable[4] = { NULL };
static const void *const indication_schema_vtable[4] = { NULL };
static const void *const static_schema_vtable[4] = { NULL };
static const void *const wmi_schema_vtable[4] = { NULL };

DEFINE_THISCALL_WRAPPER(MIUTILS_CAutoSetActivityId_ctor, 4)
struct CAutoSetActivityId * __thiscall MIUTILS_CAutoSetActivityId_ctor(struct CAutoSetActivityId *this)
{
    TRACE("(%p)\n", this);
    if (this) memset(this, 0, sizeof(*this));
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_CCritSec_ctor, 4)
struct CCritSec * __thiscall MIUTILS_CCritSec_ctor(struct CCritSec *this)
{
    TRACE("(%p)\n", this);
    if (this) InitializeCriticalSection(&this->cs);
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_DynamicSchema_ctor, 4)
struct MiSchema * __thiscall MIUTILS_DynamicSchema_ctor(struct MiSchema *this)
{
    TRACE("(%p)\n", this);
    if (this)
    {
        this->vtable = dynamic_schema_vtable;
        this->flags = 0;
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_IndicationSchema_ctor, 4)
struct MiSchema * __thiscall MIUTILS_IndicationSchema_ctor(struct MiSchema *this)
{
    TRACE("(%p)\n", this);
    if (this)
    {
        this->vtable = indication_schema_vtable;
        this->flags = 4;
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_StaticSchema_ctor, 4)
struct StaticSchema * __thiscall MIUTILS_StaticSchema_ctor(struct StaticSchema *this)
{
    TRACE("(%p)\n", this);
    if (this)
    {
        this->base.vtable = static_schema_vtable;
        this->base.flags = 0;
        this->module = NULL;
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_WMISchema_ctor, 4)
struct WMISchema * __thiscall MIUTILS_WMISchema_ctor(struct WMISchema *this)
{
    TRACE("(%p)\n", this);
    if (this)
    {
        memset(this, 0, sizeof(*this));
        this->base.vtable = wmi_schema_vtable;
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_WMISchema_ctor_bool, 8)
struct WMISchema * __thiscall MIUTILS_WMISchema_ctor_bool(struct WMISchema *this, DWORD use_cache)
{
    TRACE("(%p, %lu)\n", this, use_cache);
    if (this)
    {
        memset(this, 0, sizeof(*this));
        this->base.vtable = wmi_schema_vtable;
        this->use_cache = !!use_cache;
    }
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_CAutoSetActivityId_dtor, 4)
void __thiscall MIUTILS_CAutoSetActivityId_dtor(struct CAutoSetActivityId *this)
{
    TRACE("(%p)\n", this);
    if (this) this->is_set = FALSE;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_CCritSec_dtor, 4)
void __thiscall MIUTILS_CCritSec_dtor(struct CCritSec *this)
{
    TRACE("(%p)\n", this);
    if (this) DeleteCriticalSection(&this->cs);
}

DEFINE_THISCALL_WRAPPER(MIUTILS_WMISchema_dtor, 4)
void __thiscall MIUTILS_WMISchema_dtor(struct WMISchema *this)
{
    TRACE("(%p)\n", this);
    if (this) this->initialized = FALSE;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_CAutoSetActivityId_assign, 8)
struct CAutoSetActivityId * __thiscall MIUTILS_CAutoSetActivityId_assign(struct CAutoSetActivityId *this,
        const struct CAutoSetActivityId *other)
{
    TRACE("(%p, %p)\n", this, other);
    if (this && other && this != other)
        memcpy(this, other, sizeof(*this));
    return this;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_CCritSec_assign, 8)
struct CCritSec * __thiscall MIUTILS_CCritSec_assign(struct CCritSec *this, const struct CCritSec *other)
{
    TRACE("(%p, %p)\n", this, other);
    if (this && other && this != other)
        memcpy(this, other, sizeof(*this));
    return this;
}

HRESULT WINAPI MIUTILS_DynamicSchema_CreateInstance(void *this, const WCHAR *ns, void *wbem_obj,
        DWORD flags, const void *prop_set, DWORD keys_only, void **out_inst, void *conv_ctx)
{
    FIXME("(%p, %s, %p, %#lx, %p, %lu, %p, %p)\n", this, debugstr_w(ns), wbem_obj, flags,
            prop_set, keys_only, out_inst, conv_ctx);
    if (out_inst) *out_inst = NULL;
    if (!this || !wbem_obj || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_IndicationSchema_CreateInstance(void *this, const WCHAR *ns, void *wbem_obj,
        DWORD flags, const void *prop_set, DWORD keys_only, void **out_inst, void *conv_ctx)
{
    FIXME("(%p, %s, %p, %#lx, %p, %lu, %p, %p)\n", this, debugstr_w(ns), wbem_obj, flags,
            prop_set, keys_only, out_inst, conv_ctx);
    if (out_inst) *out_inst = NULL;
    if (!this || !wbem_obj || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_StaticSchema_CreateInstance(void *this, const WCHAR *ns, void *wbem_obj,
        DWORD flags, const void *prop_set, DWORD keys_only, void **out_inst, void *conv_ctx)
{
    FIXME("(%p, %s, %p, %#lx, %p, %lu, %p, %p)\n", this, debugstr_w(ns), wbem_obj, flags,
            prop_set, keys_only, out_inst, conv_ctx);
    if (out_inst) *out_inst = NULL;
    if (!this || !wbem_obj || !out_inst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_WMISchema_DeInitialize(struct WMISchema *this)
{
    TRACE("(%p)\n", this);
    if (!this) return E_INVALIDARG;
    this->initialized = FALSE;
    return S_OK;
}

LONG WINAPI MIUTILS_MiSchema_GetFlags(const struct MiSchema *this)
{
    TRACE("(%p)\n", this);
    return this ? this->flags : 0;
}

HRESULT WINAPI MIUTILS_DynamicSchema_GetMiClass(void *this, const WCHAR *server, const WCHAR *ns,
        const WCHAR *class_name, const void **out_class)
{
    FIXME("(%p, %s, %s, %s, %p)\n", this, debugstr_w(server), debugstr_w(ns), debugstr_w(class_name), out_class);
    if (out_class) *out_class = NULL;
    if (!this || !class_name || !out_class) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_IndicationSchema_GetMiClass(void *this, const WCHAR *server, const WCHAR *ns,
        const WCHAR *class_name, const void **out_class)
{
    FIXME("(%p, %s, %s, %s, %p)\n", this, debugstr_w(server), debugstr_w(ns), debugstr_w(class_name), out_class);
    if (out_class) *out_class = NULL;
    if (!this || !class_name || !out_class) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_StaticSchema_GetMiClass(void *this, const WCHAR *server, const WCHAR *ns,
        const WCHAR *class_name, const void **out_class)
{
    FIXME("(%p, %s, %s, %s, %p)\n", this, debugstr_w(server), debugstr_w(ns), debugstr_w(class_name), out_class);
    if (out_class) *out_class = NULL;
    if (!this || !class_name || !out_class) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_WMISchema_GetNoneCachedWmiClass(void *this, const WCHAR *class_name,
        void *wbem_services, void *out_class_ptr, void *conv_ctx)
{
    FIXME("(%p, %s, %p, %p, %p)\n", this, debugstr_w(class_name), wbem_services, out_class_ptr, conv_ctx);
    if (!this || !class_name || !out_class_ptr) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_WMISchema_GetWmiClass(void *this, const WCHAR *ns, const WCHAR *class_name,
        void *out_class_ptr, void *conv_ctx)
{
    FIXME("(%p, %s, %s, %p, %p)\n", this, debugstr_w(ns), debugstr_w(class_name), out_class_ptr, conv_ctx);
    if (!this || !class_name || !out_class_ptr) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_WMISchema_GetWmiIWbemServices(void *this, const WCHAR *ns, void *out_services_ptr)
{
    FIXME("(%p, %s, %p)\n", this, debugstr_w(ns), out_services_ptr);
    if (!this || !ns || !out_services_ptr) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MIUTILS_StaticSchema_Initialize(struct StaticSchema *this, const void *module)
{
    TRACE("(%p, %p)\n", this, module);
    if (!this || !module) return E_INVALIDARG;
    this->module = module;
    return S_OK;
}

DEFINE_THISCALL_WRAPPER(MIUTILS_WMISchema_Initialize, 8)
void __thiscall MIUTILS_WMISchema_Initialize(struct WMISchema *this, DWORD use_cache)
{
    TRACE("(%p, %lu)\n", this, use_cache);
    if (this)
    {
        this->use_cache = !!use_cache;
        this->initialized = TRUE;
    }
}

HRESULT WINAPI MIUTILS_MiSchema_SetFlags(struct MiSchema *this, LONG flags)
{
    TRACE("(%p, %#lx)\n", this, flags);
    if (!this) return E_INVALIDARG;
    this->flags = flags;
    return S_OK;
}

/* ============================================================================
 * Error, Result, Hash, Type & OSC Batch helpers
 * ============================================================================ */

MI_Result WINAPI ResultFromHRESULT(HRESULT hr)
{
    TRACE("(%#lx)\n", hr);
    if (SUCCEEDED(hr)) return MI_RESULT_OK;
    switch (hr)
    {
    case E_INVALIDARG:
    case WBEM_E_INVALID_PARAMETER:
        return MI_RESULT_INVALID_PARAMETER;
    case E_ACCESSDENIED:
    case WBEM_E_ACCESS_DENIED:
        return MI_RESULT_ACCESS_DENIED;
    case E_NOTIMPL:
    case WBEM_E_NOT_SUPPORTED:
    case WBEM_E_METHOD_NOT_IMPLEMENTED:
        return MI_RESULT_NOT_SUPPORTED;
    case WBEM_E_NOT_FOUND:
        return MI_RESULT_NOT_FOUND;
    case WBEM_E_INVALID_CLASS:
        return MI_RESULT_INVALID_CLASS;
    case WBEM_E_INVALID_NAMESPACE:
        return MI_RESULT_INVALID_NAMESPACE;
    case WBEM_E_INVALID_SUPERCLASS:
        return MI_RESULT_INVALID_SUPERCLASS;
    case WBEM_E_ALREADY_EXISTS:
        return MI_RESULT_ALREADY_EXISTS;
    case WBEM_E_TYPE_MISMATCH:
        return MI_RESULT_TYPE_MISMATCH;
    case WBEM_E_INVALID_QUERY:
        return MI_RESULT_INVALID_QUERY;
    case WBEM_E_INVALID_QUERY_TYPE:
        return MI_RESULT_QUERY_LANGUAGE_NOT_SUPPORTED;
    case WBEM_E_CLASS_HAS_CHILDREN:
        return MI_RESULT_CLASS_HAS_CHILDREN;
    case WBEM_E_CLASS_HAS_INSTANCES:
        return MI_RESULT_CLASS_HAS_INSTANCES;
    case WBEM_E_INVALID_METHOD:
        return MI_RESULT_METHOD_NOT_FOUND;
    default:
        return MI_RESULT_FAILED;
    }
}

HRESULT WINAPI ResultToHRESULT(MI_Result result)
{
    TRACE("(%u)\n", result);
    switch (result)
    {
    case MI_RESULT_OK:                      return S_OK;
    case MI_RESULT_ACCESS_DENIED:           return WBEM_E_ACCESS_DENIED;
    case MI_RESULT_INVALID_NAMESPACE:       return WBEM_E_INVALID_NAMESPACE;
    case MI_RESULT_INVALID_PARAMETER:       return WBEM_E_INVALID_PARAMETER;
    case MI_RESULT_INVALID_CLASS:           return WBEM_E_INVALID_CLASS;
    case MI_RESULT_NOT_FOUND:               return WBEM_E_NOT_FOUND;
    case MI_RESULT_NOT_SUPPORTED:           return WBEM_E_NOT_SUPPORTED;
    case MI_RESULT_CLASS_HAS_CHILDREN:      return WBEM_E_CLASS_HAS_CHILDREN;
    case MI_RESULT_CLASS_HAS_INSTANCES:     return WBEM_E_CLASS_HAS_INSTANCES;
    case MI_RESULT_INVALID_SUPERCLASS:      return WBEM_E_INVALID_SUPERCLASS;
    case MI_RESULT_ALREADY_EXISTS:          return WBEM_E_ALREADY_EXISTS;
    case MI_RESULT_NO_SUCH_PROPERTY:        return WBEM_E_NO_SUCH_PROPERTY;
    case MI_RESULT_TYPE_MISMATCH:           return WBEM_E_TYPE_MISMATCH;
    case MI_RESULT_QUERY_LANGUAGE_NOT_SUPPORTED: return WBEM_E_INVALID_QUERY_TYPE;
    case MI_RESULT_INVALID_QUERY:           return WBEM_E_INVALID_QUERY;
    case MI_RESULT_METHOD_NOT_FOUND:        return WBEM_E_INVALID_METHOD;
    default:                                return WBEM_E_FAILED;
    }
}

MI_Result WINAPI CimStatusCodeFromWindowsError(DWORD win32_err, MI_Uint32 *cim_status)
{
    MI_Uint32 code;

    TRACE("(%lu, %p)\n", win32_err, cim_status);
    if (!cim_status) return MI_RESULT_INVALID_PARAMETER;

    switch (win32_err)
    {
    case ERROR_SUCCESS:                 code = MI_RESULT_OK; break;
    case ERROR_ACCESS_DENIED:           code = MI_RESULT_ACCESS_DENIED; break;
    case ERROR_INVALID_PARAMETER:       code = MI_RESULT_INVALID_PARAMETER; break;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_NOT_FOUND:               code = MI_RESULT_NOT_FOUND; break;
    case ERROR_NOT_SUPPORTED:
    case ERROR_CALL_NOT_IMPLEMENTED:    code = MI_RESULT_NOT_SUPPORTED; break;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:             code = MI_RESULT_ALREADY_EXISTS; break;
    default:                            code = MI_RESULT_FAILED; break;
    }
    *cim_status = code;
    return MI_RESULT_OK;
}

MI_Result WINAPI MiErrorCategoryFromWindowsError(DWORD win32_err, MI_Uint32 *category)
{
    MI_Uint32 cat;

    TRACE("(%lu, %p)\n", win32_err, category);
    if (!category) return MI_RESULT_INVALID_PARAMETER;

    switch (win32_err)
    {
    case ERROR_ACCESS_DENIED:           cat = 18; /* PERMISSION_DENIED */ break;
    case ERROR_INVALID_PARAMETER:       cat = 5;  /* INVALID_ARGUMENT */ break;
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_NOT_FOUND:               cat = 13; /* OBJECT_NOT_FOUND */ break;
    case ERROR_NOT_SUPPORTED:
    case ERROR_CALL_NOT_IMPLEMENTED:    cat = 11; /* NOT_IMPLEMENTED */ break;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:             cat = 20; /* RESOURCE_EXISTS */ break;
    case WAIT_TIMEOUT:
    case ERROR_TIMEOUT:                 cat = 15; /* OPERATION_TIMEOUT */ break;
    default:                            cat = 0;  /* NOT_SPECIFIED */ break;
    }
    *category = cat;
    return MI_RESULT_OK;
}

MI_Uint32 WINAPI MI_Hash(const WCHAR *str)
{
    MI_Uint32 h = 0;

    if (!str) return 0;
    while (*str)
    {
        WCHAR c = towlower(*str++);
        h = (h * 31) + (MI_Uint32)c;
    }
    return h;
}

size_t WINAPI OSC_Type_GetSize(MI_Type type)
{
    switch (type)
    {
    case MI_BOOLEAN:
    case MI_UINT8:
    case MI_SINT8:
        return 1;
    case MI_UINT16:
    case MI_SINT16:
    case MI_CHAR16:
        return 2;
    case MI_UINT32:
    case MI_SINT32:
    case MI_REAL32:
        return 4;
    case MI_UINT64:
    case MI_SINT64:
    case MI_REAL64:
        return 8;
    case MI_DATETIME:
        return sizeof(MI_Datetime);
    case MI_STRING:
    case MI_REFERENCE:
    case MI_INSTANCE:
        return sizeof(void *);
    default:
        if (type >= MI_BOOLEANA && type <= MI_INSTANCEA)
            return sizeof(MI_Array);
        return 0;
    }
}

void * WINAPI OSC_Batch_Get(OSC_Batch *batch, size_t size)
{
    struct osc_batch_chunk *chunk;

    if (!size) size = 1;
    chunk = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*chunk) + size);
    if (!chunk) return NULL;
    chunk->size = size;
    if (batch)
    {
        chunk->next = batch->chunks;
        batch->chunks = chunk;
        batch->total_allocated += size;
    }
    return chunk + 1;
}

WCHAR * WINAPI OSC_Batch_Strdup(OSC_Batch *batch, const WCHAR *str)
{
    size_t bytes;
    WCHAR *copy;

    if (!str) return NULL;
    bytes = (lstrlenW(str) + 1) * sizeof(WCHAR);
    copy = OSC_Batch_Get(batch, bytes);
    if (copy) memcpy(copy, str, bytes);
    return copy;
}

void WINAPI OSC_Batch_Destroy(OSC_Batch *batch)
{
    struct osc_batch_chunk *cur, *next;

    if (!batch) return;
    cur = batch->chunks;
    while (cur)
    {
        next = cur->next;
        HeapFree(GetProcessHeap(), 0, cur);
        cur = next;
    }
    batch->chunks = NULL;
    batch->total_allocated = 0;
}

MI_Result WINAPI OSC_StringToMiValue(const WCHAR *str, MI_Type type, MI_Value *value)
{
    WCHAR *end = NULL;

    TRACE("(%s, %u, %p)\n", debugstr_w(str), type, value);
    if (!str || !value) return MI_RESULT_INVALID_PARAMETER;
    memset(value, 0, sizeof(*value));

    switch (type)
    {
    case MI_BOOLEAN:
        if (!wcsicmp(str, L"true") || !wcscmp(str, L"1"))
            value->boolean = 1;
        else if (!wcsicmp(str, L"false") || !wcscmp(str, L"0"))
            value->boolean = 0;
        else
            return MI_RESULT_INVALID_PARAMETER;
        return MI_RESULT_OK;
    case MI_UINT8:
        value->uint8 = (MI_Uint8)wcstoul(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_SINT8:
        value->sint8 = (MI_Sint8)wcstol(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_UINT16:
        value->uint16 = (MI_Uint16)wcstoul(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_SINT16:
        value->sint16 = (MI_Sint16)wcstol(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_UINT32:
        value->uint32 = (MI_Uint32)wcstoul(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_SINT32:
        value->sint32 = (MI_Sint32)wcstol(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_UINT64:
        value->uint64 = wcstoull(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_SINT64:
        value->sint64 = wcstoll(str, &end, 0);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_REAL32:
        value->real32 = (MI_Real32)wcstod(str, &end);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_REAL64:
        value->real64 = wcstod(str, &end);
        return (end && *end == 0) ? MI_RESULT_OK : MI_RESULT_INVALID_PARAMETER;
    case MI_CHAR16:
        value->char16 = str[0];
        return MI_RESULT_OK;
    case MI_STRING:
        value->string = (WCHAR *)str;
        return MI_RESULT_OK;
    default:
        return MI_RESULT_NOT_SUPPORTED;
    }
}

/* ============================================================================
 * Fast Lock synchronization primitives (ordinals 107..123)
 * ============================================================================ */

void WINAPI RtlpInitFastLock(SRWLOCK *lock)
{
    if (lock) InitializeSRWLock(lock);
}

void WINAPI RtlpReleaseIdleSlots(void)
{
    TRACE("()\n");
}

void WINAPI RtlInitializeCachedFastLock(DWORD spin_count, SRWLOCK *lock)
{
    TRACE("(%lu, %p)\n", spin_count, lock);
    if (lock) InitializeSRWLock(lock);
}

void WINAPI RtlDeleteCachedFastLock(SRWLOCK *lock)
{
    TRACE("(%p)\n", lock);
}

void WINAPI RtlQueueAcquireFastLockExclusive(SRWLOCK *lock)
{
    if (lock) AcquireSRWLockExclusive(lock);
}

void WINAPI RtlQueueAcquireFastLockShared(SRWLOCK *lock)
{
    if (lock) AcquireSRWLockShared(lock);
}

void WINAPI RtlReleaseFastLockExclusive(SRWLOCK *lock)
{
    if (lock) ReleaseSRWLockExclusive(lock);
}

void WINAPI RtlReleaseFastLockShared(SRWLOCK *lock)
{
    if (lock) ReleaseSRWLockShared(lock);
}

BOOLEAN WINAPI RtlTryAcquireFastLockExclusive(SRWLOCK *lock)
{
    return lock ? TryAcquireSRWLockExclusive(lock) : FALSE;
}

BOOLEAN WINAPI RtlTryAcquireFastLockShared(SRWLOCK *lock)
{
    return lock ? TryAcquireSRWLockShared(lock) : FALSE;
}

void WINAPI RtlQueueAcquireCachedFastLockExclusive(SRWLOCK *lock)
{
    if (lock) AcquireSRWLockExclusive(lock);
}

void WINAPI RtlQueueAcquireCachedFastLockShared(SRWLOCK *lock, void *slot_out)
{
    if (lock) AcquireSRWLockShared(lock);
    if (slot_out) *(void **)slot_out = lock;
}

void WINAPI RtlReleaseCachedFastLockExclusive(SRWLOCK *lock)
{
    if (lock) ReleaseSRWLockExclusive(lock);
}

void WINAPI RtlReleaseCachedFastLockShared(SRWLOCK *lock, void *slot)
{
    if (lock) ReleaseSRWLockShared(lock);
}

BOOLEAN WINAPI RtlTryAcquireCachedFastLockShared(SRWLOCK *lock, void *slot_out)
{
    BOOLEAN ok = lock ? TryAcquireSRWLockShared(lock) : FALSE;
    if (ok && slot_out) *(void **)slot_out = lock;
    return ok;
}

LONG WINAPI RtlInterlockedCompareWait(volatile LONG *addr, LONG expected, void *reserved, DWORD flags)
{
    TRACE("(%p, %ld, %p, %#lx)\n", addr, expected, reserved, flags);
    if (!addr) return 0;
    if (*addr == expected) Sleep(0);
    return 0;
}

LONG WINAPI RtlInterlockedWakeAll(volatile LONG *addr, void *reserved)
{
    TRACE("(%p, %p)\n", addr, reserved);
    return 0;
}

/* ============================================================================
 * Debug & Telemetry publishing helpers (ordinals 80..85, 139)
 * ============================================================================ */

HRESULT WINAPI PublishClientOperationInfo(DWORD op_type, const WCHAR *ns, const WCHAR *class_name,
        const WCHAR *op_name, const WCHAR *arg5, const WCHAR *arg6)
{
    TRACE("(%lu, %s, %s, %s, %s, %s)\n", op_type, debugstr_w(ns), debugstr_w(class_name),
            debugstr_w(op_name), debugstr_w(arg5), debugstr_w(arg6));
    return S_OK;
}

void __cdecl PublishDebugInfo(DWORD channel, const WCHAR *file, const WCHAR *func,
        const WCHAR *msg, DWORD line)
{
    TRACE("(%lu, %s, %s, %s, %lu)\n", channel, debugstr_w(file), debugstr_w(func), debugstr_w(msg), line);
}

void __cdecl PublishDebugMessage(DWORD channel, DWORD level, const WCHAR *fmt, ...)
{
    TRACE("(%lu, %lu, %s, ...)\n", channel, level, debugstr_w(fmt));
}

HRESULT WINAPI PublishProviderResult(DWORD arg1, const WCHAR *arg2, const WCHAR *arg3,
        const WCHAR *arg4, DWORD result, const WCHAR *arg6)
{
    TRACE("(%lu, %s, %s, %s, %lu, %s)\n", arg1, debugstr_w(arg2), debugstr_w(arg3),
            debugstr_w(arg4), result, debugstr_w(arg6));
    return S_OK;
}

HRESULT WINAPI PublishProviderWriteError(DWORD arg1, const WCHAR *arg2, const WCHAR *arg3,
        const WCHAR *arg4, DWORD err_code, const WCHAR *err_type, DWORD err_cat, const WCHAR *err_msg)
{
    TRACE("(%lu, %s, %s, %s, %lu, %s, %lu, %s)\n", arg1, debugstr_w(arg2), debugstr_w(arg3),
            debugstr_w(arg4), err_code, debugstr_w(err_type), err_cat, debugstr_w(err_msg));
    return S_OK;
}

HRESULT WINAPI PublishProviderWriteMessage(DWORD arg1, const WCHAR *arg2, const WCHAR *arg3,
        const WCHAR *arg4, DWORD channel, const WCHAR *msg)
{
    TRACE("(%lu, %s, %s, %s, %lu, %s)\n", arg1, debugstr_w(arg2), debugstr_w(arg3),
            debugstr_w(arg4), channel, debugstr_w(msg));
    return S_OK;
}

HRESULT WINAPI WriteWBEM_MC_CLIENT_REQUEST_FAILURE(const WCHAR *arg1, const WCHAR *arg2,
        const WCHAR *arg3, const WCHAR *arg4, DWORD err)
{
    TRACE("(%s, %s, %s, %s, %#lx)\n", debugstr_w(arg1), debugstr_w(arg2), debugstr_w(arg3),
            debugstr_w(arg4), err);
    return S_OK;
}

/* ============================================================================
 * XML / XMLDOM helpers (ordinals 140..148)
 * ============================================================================ */

struct xml_state
{
    const WCHAR *text;
    const WCHAR *pos;
    int status;
    WCHAR error_msg[128];
};

void WINAPI XML_Init(void *xml)
{
    TRACE("(%p)\n", xml);
    if (xml) memset(xml, 0, sizeof(struct xml_state));
}

void WINAPI XML_SetText(void *xml, WCHAR *text)
{
    struct xml_state *st = (struct xml_state *)xml;

    TRACE("(%p, %s)\n", xml, debugstr_w(text));
    if (!st) return;
    st->text = text;
    st->pos = text;
    st->status = 0;
}

int WINAPI XML_Next(void *xml, void *elem)
{
    struct xml_state *st = (struct xml_state *)xml;

    TRACE("(%p, %p)\n", xml, elem);
    if (!st || !elem) return -1;
    return 1; /* EOF */
}

void WINAPI XML_PutError(void *xml)
{
    TRACE("(%p)\n", xml);
}

void WINAPI XML_FormatError(void *xml, WCHAR *buf, size_t buf_len)
{
    struct xml_state *st = (struct xml_state *)xml;

    TRACE("(%p, %p, %Iu)\n", xml, buf, buf_len);
    if (!buf || !buf_len) return;
    if (st && st->error_msg[0])
        lstrcpynW(buf, st->error_msg, (int)buf_len);
    else
        buf[0] = 0;
}

int WINAPI XML_RegisterNameSpace(void *xml, DWORD id, const WCHAR *uri)
{
    TRACE("(%p, %lu, %s)\n", xml, id, debugstr_w(uri));
    if (!xml || !uri) return -1;
    return 0;
}

WCHAR * WINAPI XML_StripWhitespace(WCHAR *str)
{
    WCHAR *end;

    if (!str) return NULL;
    while (*str && iswspace(*str)) str++;
    end = str + lstrlenW(str);
    while (end > str && iswspace(end[-1])) *--end = 0;
    return str;
}

void * WINAPI XMLDOM_Parse(void *text, void *arg2, void *arg3, void *arg4)
{
    FIXME("(%p, %p, %p, %p)\n", text, arg2, arg3, arg4);
    return NULL;
}

void WINAPI XMLDOM_Free(void *dom)
{
    TRACE("(%p)\n", dom);
    if (dom) HeapFree(GetProcessHeap(), 0, dom);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
