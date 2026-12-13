/* Chakra JavaScript Engine
 *
 * Copyright (C) 2026 Mohamad Al-Jaf
 * Copyright (C) 2026 Wine Contributors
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

#include "chakra_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(chakra);

static DWORD current_ctx_tls = TLS_OUT_OF_INDEXES;

void *chakra_alloc(SIZE_T size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size ? size : 1);
}

void *chakra_realloc(void *ptr, SIZE_T size)
{
    if (!ptr) return chakra_alloc(size);
    return HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ptr, size ? size : 1);
}

void chakra_free(void *ptr)
{
    if (ptr) HeapFree(GetProcessHeap(), 0, ptr);
}

struct chakra_context *chakra_current_context(void)
{
    if (current_ctx_tls == TLS_OUT_OF_INDEXES) return NULL;
    return TlsGetValue(current_ctx_tls);
}

JsErrorCode chakra_require_context(struct chakra_context **out_ctx)
{
    struct chakra_context *ctx = chakra_current_context();
    if (!ctx || ctx->magic != CHAKRA_MAGIC_CONTEXT) return JsErrorNoCurrentContext;
    if (ctx->rt && ctx->rt->execution_disabled) return JsErrorInDisabledState;
    *out_ctx = ctx;
    return JsNoError;
}

struct chakra_value *chakra_alloc_value(struct chakra_context *ctx, JsValueType type)
{
    struct chakra_value *v = chakra_alloc(sizeof(*v));
    if (!v) return NULL;
    v->magic = CHAKRA_MAGIC_VALUE;
    v->refcount = 1;
    v->type = type;
    v->ctx = ctx;
    v->extensible = TRUE;
    if (ctx && ctx->rt)
    {
        v->next_in_rt = ctx->rt->values;
        ctx->rt->values = v;
        ctx->rt->memory_usage += sizeof(*v);
    }
    return v;
}

void chakra_destroy_value(struct chakra_value *v)
{
    if (!v) return;
    if (v->before_collect_cb)
        v->before_collect_cb(v, v->before_collect_state);
    if (v->finalize_cb && v->ext_data)
        v->finalize_cb(v->ext_data);
    chakra_free(v->str_val);
    chakra_free(v->props);
    chakra_free(v->elements);
    if (v->buf_data && !v->buf_external)
        chakra_free(v->buf_data);
    chakra_free(v);
}

JsErrorCode chakra_get_prop_id_for_name(struct chakra_runtime *rt, LPCWSTR name, struct chakra_prop_id **out)
{
    struct chakra_prop_id *p;
    SIZE_T bytes;

    if (!rt || !name || !out) return JsErrorNullArgument;
    for (p = rt->prop_ids; p; p = p->next)
    {
        if (p->type == JsPropertyIdTypeString && p->name && !lstrcmpW(p->name, name))
        {
            *out = p;
            return JsNoError;
        }
    }
    p = chakra_alloc(sizeof(*p));
    if (!p) return JsErrorOutOfMemory;
    p->magic = CHAKRA_MAGIC_PROPID;
    p->refcount = 1;
    p->type = JsPropertyIdTypeString;
    bytes = (lstrlenW(name) + 1) * sizeof(WCHAR);
    p->name = chakra_alloc(bytes);
    if (!p->name)
    {
        chakra_free(p);
        return JsErrorOutOfMemory;
    }
    memcpy(p->name, name, bytes);
    p->next = rt->prop_ids;
    rt->prop_ids = p;
    *out = p;
    return JsNoError;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        current_ctx_tls = TlsAlloc();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved && current_ctx_tls != TLS_OUT_OF_INDEXES)
        {
            TlsFree(current_ctx_tls);
            current_ctx_tls = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("clsid %s, riid %s, out %p stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

void * WINAPI CreateChakraEngine(void)
{
    FIXME("(): stub\n");
    return NULL;
}

void WINAPI DumpDiagInfo(void *a, void *b, void *c, DWORD d)
{
    FIXME("(%p, %p, %p, %#lx): stub\n", a, b, c, d);
}

/* Runtime & Context Management */

JsErrorCode WINAPI JsCreateRuntime(unsigned int attributes, void *thread_service, JsRuntimeHandle *runtime)
{
    struct chakra_runtime *rt;
    TRACE("(%#x, %p, %p)\n", attributes, thread_service, runtime);
    if (!runtime) return JsErrorNullArgument;
    *runtime = NULL;

    rt = chakra_alloc(sizeof(*rt));
    if (!rt) return JsErrorOutOfMemory;
    rt->magic = CHAKRA_MAGIC_RUNTIME;
    rt->attributes = attributes;
    rt->memory_limit = (SIZE_T)-1;
    rt->memory_usage = sizeof(*rt);
    *runtime = rt;
    return JsNoError;
}

JsErrorCode WINAPI JsDisposeRuntime(JsRuntimeHandle runtime)
{
    struct chakra_runtime *rt = runtime;
    struct chakra_value *v, *vnext;
    struct chakra_prop_id *p, *pnext;
    struct chakra_context *c, *cnext;

    TRACE("(%p)\n", runtime);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;

    if (chakra_current_context() && chakra_current_context()->rt == rt)
        TlsSetValue(current_ctx_tls, NULL);

    for (v = rt->values; v; v = vnext)
    {
        vnext = v->next_in_rt;
        chakra_destroy_value(v);
    }
    for (p = rt->prop_ids; p; p = pnext)
    {
        pnext = p->next;
        chakra_free(p->name);
        chakra_free(p);
    }
    for (c = rt->contexts; c; c = cnext)
    {
        cnext = c->next;
        chakra_free(c);
    }
    rt->magic = 0;
    chakra_free(rt);
    return JsNoError;
}

JsErrorCode WINAPI JsCollectGarbage(JsRuntimeHandle runtime)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p)\n", runtime);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    if (rt->before_collect_cb)
        rt->before_collect_cb(rt->before_collect_state);
    return JsNoError;
}

JsErrorCode WINAPI JsDisableRuntimeExecution(JsRuntimeHandle runtime)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p)\n", runtime);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    rt->execution_disabled = TRUE;
    return JsNoError;
}

JsErrorCode WINAPI JsEnableRuntimeExecution(JsRuntimeHandle runtime)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p)\n", runtime);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    rt->execution_disabled = FALSE;
    return JsNoError;
}

JsErrorCode WINAPI JsIsRuntimeExecutionDisabled(JsRuntimeHandle runtime, BOOLEAN *is_disabled)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p, %p)\n", runtime, is_disabled);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    if (!is_disabled) return JsErrorNullArgument;
    *is_disabled = rt->execution_disabled;
    return JsNoError;
}

JsErrorCode WINAPI JsGetRuntimeMemoryUsage(JsRuntimeHandle runtime, SIZE_T *memory_usage)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p, %p)\n", runtime, memory_usage);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    if (!memory_usage) return JsErrorNullArgument;
    *memory_usage = rt->memory_usage;
    return JsNoError;
}

JsErrorCode WINAPI JsGetRuntimeMemoryLimit(JsRuntimeHandle runtime, SIZE_T *memory_limit)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p, %p)\n", runtime, memory_limit);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    if (!memory_limit) return JsErrorNullArgument;
    *memory_limit = rt->memory_limit;
    return JsNoError;
}

JsErrorCode WINAPI JsSetRuntimeMemoryLimit(JsRuntimeHandle runtime, SIZE_T memory_limit)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p, %Iu)\n", runtime, memory_limit);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    rt->memory_limit = memory_limit;
    return JsNoError;
}

JsErrorCode WINAPI JsSetRuntimeMemoryAllocationCallback(JsRuntimeHandle runtime, void *callback_state,
                                                        JsMemoryAllocationCallback callback)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p, %p, %p)\n", runtime, callback_state, callback);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    rt->mem_alloc_cb = callback;
    rt->mem_alloc_state = callback_state;
    return JsNoError;
}

JsErrorCode WINAPI JsSetRuntimeBeforeCollectCallback(JsRuntimeHandle runtime, void *callback_state,
                                                     JsBeforeCollectCallback callback)
{
    struct chakra_runtime *rt = runtime;
    TRACE("(%p, %p, %p)\n", runtime, callback_state, callback);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    rt->before_collect_cb = callback;
    rt->before_collect_state = callback_state;
    return JsNoError;
}

JsErrorCode WINAPI JsCreateContext(JsRuntimeHandle runtime, JsContextRef *new_context)
{
    struct chakra_runtime *rt = runtime;
    struct chakra_context *ctx;

    TRACE("(%p, %p)\n", runtime, new_context);
    if (!rt || rt->magic != CHAKRA_MAGIC_RUNTIME) return JsErrorInvalidArgument;
    if (!new_context) return JsErrorNullArgument;
    *new_context = NULL;

    ctx = chakra_alloc(sizeof(*ctx));
    if (!ctx) return JsErrorOutOfMemory;
    ctx->magic = CHAKRA_MAGIC_CONTEXT;
    ctx->refcount = 1;
    ctx->rt = rt;
    ctx->val_undefined = chakra_alloc_value(ctx, JsUndefined);
    ctx->val_null = chakra_alloc_value(ctx, JsNull);
    ctx->val_true = chakra_alloc_value(ctx, JsBoolean);
    ctx->val_false = chakra_alloc_value(ctx, JsBoolean);
    ctx->global_obj = chakra_alloc_value(ctx, JsObject);
    if (!ctx->val_undefined || !ctx->val_null || !ctx->val_true || !ctx->val_false || !ctx->global_obj)
    {
        chakra_free(ctx);
        return JsErrorOutOfMemory;
    }
    ctx->val_true->bool_val = TRUE;
    ctx->val_false->bool_val = FALSE;
    ctx->next = rt->contexts;
    rt->contexts = ctx;
    *new_context = ctx;
    return JsNoError;
}

JsErrorCode WINAPI JsGetCurrentContext(JsContextRef *current_context)
{
    TRACE("(%p)\n", current_context);
    if (!current_context) return JsErrorNullArgument;
    *current_context = chakra_current_context();
    return JsNoError;
}

JsErrorCode WINAPI JsSetCurrentContext(JsContextRef context)
{
    struct chakra_context *ctx = context;
    TRACE("(%p)\n", context);
    if (ctx && ctx->magic != CHAKRA_MAGIC_CONTEXT) return JsErrorInvalidArgument;
    if (current_ctx_tls != TLS_OUT_OF_INDEXES)
        TlsSetValue(current_ctx_tls, ctx);
    return JsNoError;
}

JsErrorCode WINAPI JsGetRuntime(JsContextRef context, JsRuntimeHandle *runtime)
{
    struct chakra_context *ctx = context;
    TRACE("(%p, %p)\n", context, runtime);
    if (!ctx || ctx->magic != CHAKRA_MAGIC_CONTEXT) return JsErrorInvalidArgument;
    if (!runtime) return JsErrorNullArgument;
    *runtime = ctx->rt;
    return JsNoError;
}

JsErrorCode WINAPI JsGetContextData(JsContextRef context, void **data)
{
    struct chakra_context *ctx = context;
    TRACE("(%p, %p)\n", context, data);
    if (!ctx || ctx->magic != CHAKRA_MAGIC_CONTEXT) return JsErrorInvalidArgument;
    if (!data) return JsErrorNullArgument;
    *data = ctx->context_data;
    return JsNoError;
}

JsErrorCode WINAPI JsSetContextData(JsContextRef context, void *data)
{
    struct chakra_context *ctx = context;
    TRACE("(%p, %p)\n", context, data);
    if (!ctx || ctx->magic != CHAKRA_MAGIC_CONTEXT) return JsErrorInvalidArgument;
    ctx->context_data = data;
    return JsNoError;
}

JsErrorCode WINAPI JsGetContextOfObject(JsValueRef object, JsContextRef *context)
{
    struct chakra_value *v = object;
    TRACE("(%p, %p)\n", object, context);
    if (!v || v->magic != CHAKRA_MAGIC_VALUE) return JsErrorInvalidArgument;
    if (!context) return JsErrorNullArgument;
    *context = v->ctx;
    return JsNoError;
}

JsErrorCode WINAPI JsIdle(unsigned int *next_idle_tick)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    TRACE("(%p)\n", next_idle_tick);
    if (err != JsNoError) return err;
    if (next_idle_tick) *next_idle_tick = 1000;
    return JsNoError;
}

JsErrorCode WINAPI JsAddRef(JsRef ref, unsigned int *count)
{
    DWORD magic;
    LONG rc = 1;
    TRACE("(%p, %p)\n", ref, count);
    if (!ref) return JsErrorNullArgument;
    magic = *(DWORD *)ref;
    if (magic == CHAKRA_MAGIC_VALUE)
        rc = InterlockedIncrement(&((struct chakra_value *)ref)->refcount);
    else if (magic == CHAKRA_MAGIC_CONTEXT)
        rc = InterlockedIncrement(&((struct chakra_context *)ref)->refcount);
    else if (magic == CHAKRA_MAGIC_PROPID)
        rc = InterlockedIncrement(&((struct chakra_prop_id *)ref)->refcount);
    else
        return JsErrorInvalidArgument;
    if (count) *count = (unsigned int)rc;
    return JsNoError;
}

JsErrorCode WINAPI JsRelease(JsRef ref, unsigned int *count)
{
    DWORD magic;
    LONG rc = 0;
    TRACE("(%p, %p)\n", ref, count);
    if (!ref) return JsErrorNullArgument;
    magic = *(DWORD *)ref;
    if (magic == CHAKRA_MAGIC_VALUE)
        rc = InterlockedDecrement(&((struct chakra_value *)ref)->refcount);
    else if (magic == CHAKRA_MAGIC_CONTEXT)
        rc = InterlockedDecrement(&((struct chakra_context *)ref)->refcount);
    else if (magic == CHAKRA_MAGIC_PROPID)
        rc = InterlockedDecrement(&((struct chakra_prop_id *)ref)->refcount);
    else
        return JsErrorInvalidArgument;
    if (rc < 0) rc = 0;
    if (count) *count = (unsigned int)rc;
    return JsNoError;
}

JsErrorCode WINAPI JsHasException(BOOLEAN *has_exception)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    TRACE("(%p)\n", has_exception);
    if (err != JsNoError) return err;
    if (!has_exception) return JsErrorNullArgument;
    *has_exception = ctx->exception != NULL;
    return JsNoError;
}

JsErrorCode WINAPI JsGetAndClearException(JsValueRef *exception)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    TRACE("(%p)\n", exception);
    if (err != JsNoError) return err;
    if (!exception) return JsErrorNullArgument;
    if (!ctx->exception) return JsErrorInvalidArgument;
    *exception = ctx->exception;
    ctx->exception = NULL;
    return JsNoError;
}

JsErrorCode WINAPI JsSetException(JsValueRef exception)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    TRACE("(%p)\n", exception);
    if (err != JsNoError) return err;
    if (!exception) return JsErrorNullArgument;
    ctx->exception = exception;
    return JsNoError;
}

JsErrorCode WINAPI JsStartDebugging(void)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(): stub\n");
    if (err != JsNoError) return err;
    if (ctx->debugging) return JsErrorAlreadyDebuggingContext;
    ctx->debugging = TRUE;
    return JsNoError;
}

JsErrorCode WINAPI JsStartProfiling(void *callback, DWORD event_mask, HRESULT context)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p, %#lx, %#lx): stub\n", callback, event_mask, context);
    if (err != JsNoError) return err;
    if (!callback) return JsErrorNullArgument;
    if (ctx->profiling) return JsErrorAlreadyProfilingContext;
    ctx->profiling = TRUE;
    return JsNoError;
}

JsErrorCode WINAPI JsStopProfiling(HRESULT reason)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%#lx): stub\n", reason);
    if (err != JsNoError) return err;
    ctx->profiling = FALSE;
    return JsNoError;
}

JsErrorCode WINAPI JsEnumerateHeap(void **enumerator)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p): stub\n", enumerator);
    if (err != JsNoError) return err;
    if (!enumerator) return JsErrorNullArgument;
    *enumerator = NULL;
    return JsErrorNotImplemented;
}

JsErrorCode WINAPI JsIsEnumeratingHeap(BOOLEAN *is_enumerating)
{
    TRACE("(%p)\n", is_enumerating);
    if (!is_enumerating) return JsErrorNullArgument;
    *is_enumerating = FALSE;
    return JsNoError;
}

JsErrorCode WINAPI JsSetPromiseContinuationCallback(JsPromiseContinuationCallback callback, void *state)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    TRACE("(%p, %p)\n", callback, state);
    if (err != JsNoError) return err;
    ctx->promise_cb = callback;
    ctx->promise_state = state;
    return JsNoError;
}

JsErrorCode WINAPI JsSetProjectionEnqueueCallback(void *callback, void *state)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%p, %p): stub\n", callback, state);
    if (err != JsNoError) return err;
    return JsNoError;
}

JsErrorCode WINAPI JsProjectWinRTNamespace(LPCWSTR namespace_name)
{
    struct chakra_context *ctx;
    JsErrorCode err = chakra_require_context(&ctx);
    FIXME("(%s): stub\n", debugstr_w(namespace_name));
    if (err != JsNoError) return err;
    if (!namespace_name) return JsErrorNullArgument;
    return JsErrorNotImplemented;
}

HRESULT WINAPI JsCreateThreadService(void *a, void **out)
{
    FIXME("(%p, %p): stub\n", a, out);
    if (out) *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI JsInitializeJITServer(UUID *connection_uuid, void *security_descriptor, void *server_sec_desc)
{
    FIXME("(%p, %p, %p): stub\n", connection_uuid, security_descriptor, server_sec_desc);
    return E_NOTIMPL;
}

HRESULT WINAPI JsQueueBackgroundParse(void *a, void *b)
{
    FIXME("(%p, %p): stub\n", a, b);
    return E_NOTIMPL;
}

HRESULT WINAPI JsDiscardBackgroundParse(DWORD a, void *b)
{
    FIXME("(%#lx, %p): stub\n", a, b);
    return E_NOTIMPL;
}
