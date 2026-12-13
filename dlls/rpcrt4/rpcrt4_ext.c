/*
 * Additional RPC runtime, NDR, MES, RpcSs/RpcSm, and I_Rpc* APIs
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
#include "winerror.h"
#include "objbase.h"
#include "rpc.h"
#include "rpcndr.h"
#include "rpcasync.h"
#include "midles.h"
#include "rpcproxy.h"
#include "ndr_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rpc);

/* =========================================================================
 * NDR Simple Type / Type Flags / Routine Tables (data exports + accessors)
 * ========================================================================= */

const unsigned char SimpleTypeAlignment[256] =
{
    0, /* 0x00 FC_ZERO */
    0, /* 0x01 FC_BYTE */
    0, /* 0x02 FC_CHAR */
    0, /* 0x03 FC_SMALL */
    0, /* 0x04 FC_USMALL */
    1, /* 0x05 FC_WCHAR */
    1, /* 0x06 FC_SHORT */
    1, /* 0x07 FC_USHORT */
    3, /* 0x08 FC_LONG */
    3, /* 0x09 FC_ULONG */
    3, /* 0x0a FC_FLOAT */
    7, /* 0x0b FC_HYPER */
    7, /* 0x0c FC_DOUBLE */
    1, /* 0x0d FC_ENUM16 */
    3, /* 0x0e FC_ENUM32 */
    0, /* 0x0f FC_IGNORE */
    3, /* 0x10 FC_ERROR_STATUS_T */
};

const unsigned char SimpleTypeBufferSize[256] =
{
    0, /* 0x00 FC_ZERO */
    1, /* 0x01 FC_BYTE */
    1, /* 0x02 FC_CHAR */
    1, /* 0x03 FC_SMALL */
    1, /* 0x04 FC_USMALL */
    2, /* 0x05 FC_WCHAR */
    2, /* 0x06 FC_SHORT */
    2, /* 0x07 FC_USHORT */
    4, /* 0x08 FC_LONG */
    4, /* 0x09 FC_ULONG */
    4, /* 0x0a FC_FLOAT */
    8, /* 0x0b FC_HYPER */
    8, /* 0x0c FC_DOUBLE */
    2, /* 0x0d FC_ENUM16 */
    4, /* 0x0e FC_ENUM32 */
    0, /* 0x0f FC_IGNORE */
    4, /* 0x10 FC_ERROR_STATUS_T */
};

const unsigned char SimpleTypeMemorySize[256] =
{
    0, /* 0x00 FC_ZERO */
    1, /* 0x01 FC_BYTE */
    1, /* 0x02 FC_CHAR */
    1, /* 0x03 FC_SMALL */
    1, /* 0x04 FC_USMALL */
    2, /* 0x05 FC_WCHAR */
    2, /* 0x06 FC_SHORT */
    2, /* 0x07 FC_USHORT */
    4, /* 0x08 FC_LONG */
    4, /* 0x09 FC_ULONG */
    4, /* 0x0a FC_FLOAT */
    8, /* 0x0b FC_HYPER */
    8, /* 0x0c FC_DOUBLE */
    4, /* 0x0d FC_ENUM16 */
    4, /* 0x0e FC_ENUM32 */
    0, /* 0x0f FC_IGNORE */
    4, /* 0x10 FC_ERROR_STATUS_T */
};

const unsigned long NdrTypeFlags[256] =
{
    0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01,
};

const void *pfnMarshallRoutines[1] = { NdrMarshaller };
const void *pfnUnmarshallRoutines[1] = { NdrUnmarshaller };
const void *pfnSizeRoutines[1] = { NdrBufferSizer };
const void *pfnFreeRoutines[1] = { NdrFreer };

unsigned char RPC_ENTRY NdrGetSimpleTypeBufferAlignment(unsigned char fc)
{
    return SimpleTypeAlignment[fc];
}

unsigned char RPC_ENTRY NdrGetSimpleTypeBufferSize(unsigned char fc)
{
    return SimpleTypeBufferSize[fc];
}

unsigned char RPC_ENTRY NdrGetSimpleTypeMemorySize(unsigned char fc)
{
    return SimpleTypeMemorySize[fc];
}

unsigned long RPC_ENTRY NdrGetTypeFlags(unsigned char fc)
{
    return NdrTypeFlags[fc];
}

/* =========================================================================
 * RpcSs / RpcSm / NdrRpcSs / NdrRpcSm per-thread memory allocator
 * ========================================================================= */

typedef void * (RPC_ENTRY *RPC_CLIENT_ALLOC_FN)(size_t size);
typedef void   (RPC_ENTRY *RPC_CLIENT_FREE_FN)(void *ptr);

struct rpcss_thread_state
{
    LONG enabled_count;
    RPC_CLIENT_ALLOC_FN alloc_fn;
    RPC_CLIENT_FREE_FN free_fn;
};

static DWORD g_rpcss_tls = TLS_OUT_OF_INDEXES;

static void * RPC_ENTRY default_rpcss_alloc(size_t size)
{
    return HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
}

static void RPC_ENTRY default_rpcss_free(void *ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

static struct rpcss_thread_state *get_rpcss_state(BOOL create)
{
    struct rpcss_thread_state *st;

    if (g_rpcss_tls == TLS_OUT_OF_INDEXES)
    {
        DWORD idx = TlsAlloc();
        if (idx == TLS_OUT_OF_INDEXES)
            return NULL;
        if (InterlockedCompareExchange((LONG *)&g_rpcss_tls, (LONG)idx, (LONG)TLS_OUT_OF_INDEXES) != (LONG)TLS_OUT_OF_INDEXES)
            TlsFree(idx);
    }

    st = TlsGetValue(g_rpcss_tls);
    if (!st && create)
    {
        st = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*st));
        if (st)
        {
            st->alloc_fn = default_rpcss_alloc;
            st->free_fn = default_rpcss_free;
            TlsSetValue(g_rpcss_tls, st);
        }
    }
    return st;
}

void * RPC_ENTRY RpcSsAllocate(size_t size)
{
    struct rpcss_thread_state *st = get_rpcss_state(FALSE);
    void *ptr = (st && st->alloc_fn) ? st->alloc_fn(size) : default_rpcss_alloc(size);
    if (!ptr)
        RpcRaiseException(RPC_S_OUT_OF_MEMORY);
    return ptr;
}

void RPC_ENTRY RpcSsFree(void *node)
{
    struct rpcss_thread_state *st = get_rpcss_state(FALSE);
    if (!node)
        return;
    if (st && st->free_fn)
        st->free_fn(node);
    else
        default_rpcss_free(node);
}

void RPC_ENTRY RpcSsEnableAllocate(void)
{
    struct rpcss_thread_state *st = get_rpcss_state(TRUE);
    if (!st)
        RpcRaiseException(RPC_S_OUT_OF_MEMORY);
    st->enabled_count++;
}

void RPC_ENTRY RpcSsDisableAllocate(void)
{
    struct rpcss_thread_state *st = get_rpcss_state(FALSE);
    if (st && st->enabled_count > 0)
        st->enabled_count--;
}

void * RPC_ENTRY RpcSsGetThreadHandle(void)
{
    return get_rpcss_state(FALSE);
}

void RPC_ENTRY RpcSsSetThreadHandle(void *id)
{
    if (g_rpcss_tls == TLS_OUT_OF_INDEXES)
        get_rpcss_state(TRUE);
    if (g_rpcss_tls != TLS_OUT_OF_INDEXES)
        TlsSetValue(g_rpcss_tls, id);
}

void RPC_ENTRY RpcSsSetClientAllocFree(RPC_CLIENT_ALLOC_FN alloc_fn, RPC_CLIENT_FREE_FN free_fn)
{
    struct rpcss_thread_state *st = get_rpcss_state(TRUE);
    if (!st)
        RpcRaiseException(RPC_S_OUT_OF_MEMORY);
    st->alloc_fn = alloc_fn ? alloc_fn : default_rpcss_alloc;
    st->free_fn = free_fn ? free_fn : default_rpcss_free;
}

void RPC_ENTRY RpcSsSwapClientAllocFree(RPC_CLIENT_ALLOC_FN alloc_fn, RPC_CLIENT_FREE_FN free_fn,
        RPC_CLIENT_ALLOC_FN *old_alloc, RPC_CLIENT_FREE_FN *old_free)
{
    struct rpcss_thread_state *st = get_rpcss_state(TRUE);
    if (!st)
        RpcRaiseException(RPC_S_OUT_OF_MEMORY);
    if (old_alloc) *old_alloc = st->alloc_fn;
    if (old_free) *old_free = st->free_fn;
    st->alloc_fn = alloc_fn ? alloc_fn : default_rpcss_alloc;
    st->free_fn = free_fn ? free_fn : default_rpcss_free;
}

RPC_STATUS RPC_ENTRY RpcSsContextLockExclusive(RPC_BINDING_HANDLE binding, PVOID user_context)
{
    TRACE("(%p, %p)\n", binding, user_context);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSsContextLockShared(RPC_BINDING_HANDLE binding, PVOID user_context)
{
    TRACE("(%p, %p)\n", binding, user_context);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSsGetContextBinding(PVOID context_handle, RPC_BINDING_HANDLE *binding)
{
    TRACE("(%p, %p)\n", context_handle, binding);
    if (!binding)
        return RPC_S_INVALID_ARG;
    *binding = NULL;
    if (!context_handle)
        return RPC_S_INVALID_BINDING;
    return RPC_S_OK;
}

void * RPC_ENTRY RpcSmAllocate(size_t size, RPC_STATUS *status)
{
    struct rpcss_thread_state *st = get_rpcss_state(FALSE);
    void *ptr = (st && st->alloc_fn) ? st->alloc_fn(size) : default_rpcss_alloc(size);
    if (status)
        *status = ptr ? RPC_S_OK : RPC_S_OUT_OF_MEMORY;
    return ptr;
}

RPC_STATUS RPC_ENTRY RpcSmFree(void *node)
{
    RpcSsFree(node);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSmClientFree(void *node)
{
    RpcSsFree(node);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSmEnableAllocate(void)
{
    struct rpcss_thread_state *st = get_rpcss_state(TRUE);
    if (!st)
        return RPC_S_OUT_OF_MEMORY;
    st->enabled_count++;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSmDisableAllocate(void)
{
    RpcSsDisableAllocate();
    return RPC_S_OK;
}

void * RPC_ENTRY RpcSmGetThreadHandle(RPC_STATUS *status)
{
    void *h = RpcSsGetThreadHandle();
    if (status)
        *status = RPC_S_OK;
    return h;
}

RPC_STATUS RPC_ENTRY RpcSmSetThreadHandle(void *id)
{
    RpcSsSetThreadHandle(id);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSmSetClientAllocFree(RPC_CLIENT_ALLOC_FN alloc_fn, RPC_CLIENT_FREE_FN free_fn)
{
    struct rpcss_thread_state *st = get_rpcss_state(TRUE);
    if (!st)
        return RPC_S_OUT_OF_MEMORY;
    st->alloc_fn = alloc_fn ? alloc_fn : default_rpcss_alloc;
    st->free_fn = free_fn ? free_fn : default_rpcss_free;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcSmSwapClientAllocFree(RPC_CLIENT_ALLOC_FN alloc_fn, RPC_CLIENT_FREE_FN free_fn,
        RPC_CLIENT_ALLOC_FN *old_alloc, RPC_CLIENT_FREE_FN *old_free)
{
    struct rpcss_thread_state *st = get_rpcss_state(TRUE);
    if (!st)
        return RPC_S_OUT_OF_MEMORY;
    if (old_alloc) *old_alloc = st->alloc_fn;
    if (old_free) *old_free = st->free_fn;
    st->alloc_fn = alloc_fn ? alloc_fn : default_rpcss_alloc;
    st->free_fn = free_fn ? free_fn : default_rpcss_free;
    return RPC_S_OK;
}

void * RPC_ENTRY NdrRpcSmClientAllocate(size_t size)
{
    return RpcSsAllocate(size);
}

void RPC_ENTRY NdrRpcSmClientFree(void *node)
{
    RpcSsFree(node);
}

void RPC_ENTRY NdrRpcSmSetClientToOsf(PMIDL_STUB_MESSAGE stub_msg)
{
    TRACE("(%p)\n", stub_msg);
    if (stub_msg)
    {
        stub_msg->pfnAllocate = NdrRpcSmClientAllocate;
        stub_msg->pfnFree = NdrRpcSmClientFree;
    }
}

void * RPC_ENTRY NdrRpcSsDefaultAllocate(size_t size)
{
    return default_rpcss_alloc(size);
}

void RPC_ENTRY NdrRpcSsDefaultFree(void *node)
{
    default_rpcss_free(node);
}

void RPC_ENTRY NdrRpcSsEnableAllocate(PMIDL_STUB_MESSAGE stub_msg)
{
    TRACE("(%p)\n", stub_msg);
    RpcSsEnableAllocate();
    if (stub_msg)
    {
        stub_msg->pfnAllocate = NdrRpcSmClientAllocate;
        stub_msg->pfnFree = NdrRpcSmClientFree;
    }
}

void RPC_ENTRY NdrRpcSsDisableAllocate(PMIDL_STUB_MESSAGE stub_msg)
{
    TRACE("(%p)\n", stub_msg);
    RpcSsDisableAllocate();
}

void RPC_ENTRY RpcUserFree(handle_t async_handle, void *buf)
{
    TRACE("(%p, %p)\n", async_handle, buf);
    if (buf)
        HeapFree(GetProcessHeap(), 0, buf);
}

/* =========================================================================
 * NDR Initialization, Type Dispatch, Partial Ignore, MES, and NDR64 APIs
 * ========================================================================= */

void RPC_ENTRY NdrClientInitialize(PRPC_MESSAGE rpc_msg, PMIDL_STUB_MESSAGE stub_msg,
        PMIDL_STUB_DESC stub_desc, unsigned int proc_num)
{
    TRACE("(%p, %p, %p, %u)\n", rpc_msg, stub_msg, stub_desc, proc_num);
    NdrClientInitializeNew(rpc_msg, stub_msg, stub_desc, proc_num);
}

unsigned char * RPC_ENTRY NdrServerInitialize(PRPC_MESSAGE rpc_msg, PMIDL_STUB_MESSAGE stub_msg,
        PMIDL_STUB_DESC stub_desc)
{
    TRACE("(%p, %p, %p)\n", rpc_msg, stub_msg, stub_desc);
    return NdrServerInitializeNew(rpc_msg, stub_msg, stub_desc);
}

unsigned char * RPC_ENTRY NdrServerInitializeUnmarshall(PMIDL_STUB_MESSAGE stub_msg,
        PMIDL_STUB_DESC stub_desc, PRPC_MESSAGE rpc_msg)
{
    TRACE("(%p, %p, %p)\n", stub_msg, stub_desc, rpc_msg);
    return NdrServerInitializeNew(rpc_msg, stub_msg, stub_desc);
}

void RPC_ENTRY NdrServerInitializeMarshall(PRPC_MESSAGE rpc_msg, PMIDL_STUB_MESSAGE stub_msg)
{
    TRACE("(%p, %p)\n", rpc_msg, stub_msg);
    if (stub_msg && rpc_msg)
    {
        stub_msg->Buffer = rpc_msg->Buffer;
        stub_msg->BufferStart = rpc_msg->Buffer;
        stub_msg->BufferEnd = stub_msg->BufferStart + rpc_msg->BufferLength;
    }
}

void RPC_ENTRY NdrServerInitializePartial(PRPC_MESSAGE rpc_msg, PMIDL_STUB_MESSAGE stub_msg,
        PMIDL_STUB_DESC stub_desc, unsigned long requested_buffer_size)
{
    TRACE("(%p, %p, %p, %lu)\n", rpc_msg, stub_msg, stub_desc, requested_buffer_size);
    NdrServerInitializeNew(rpc_msg, stub_msg, stub_desc);
    if (stub_msg)
        stub_msg->BufferLength = requested_buffer_size;
}

void RPC_ENTRY NdrStubInitializeMarshall(PRPC_MESSAGE rpc_msg, PMIDL_STUB_MESSAGE stub_msg,
        LPRPCCHANNELBUFFER channel)
{
    TRACE("(%p, %p, %p)\n", rpc_msg, stub_msg, channel);
    if (stub_msg)
    {
        stub_msg->pRpcChannelBuffer = channel;
        if (rpc_msg)
        {
            stub_msg->Buffer = rpc_msg->Buffer;
            stub_msg->BufferStart = rpc_msg->Buffer;
            stub_msg->BufferEnd = stub_msg->BufferStart + rpc_msg->BufferLength;
        }
    }
}

unsigned char * RPC_ENTRY NdrTypeMarshall(PMIDL_STUB_MESSAGE stub_msg, unsigned char *mem,
        PFORMAT_STRING fmt)
{
    TRACE("(%p, %p, %p)\n", stub_msg, mem, fmt);
    if (!stub_msg || !fmt)
        return NULL;
    if (NdrMarshaller[*fmt])
        return NdrMarshaller[*fmt](stub_msg, mem, fmt);
    return stub_msg->Buffer;
}

unsigned char * RPC_ENTRY NdrTypeUnmarshall(PMIDL_STUB_MESSAGE stub_msg, unsigned char **mem,
        PFORMAT_STRING fmt, unsigned char must_alloc)
{
    TRACE("(%p, %p, %p, %u)\n", stub_msg, mem, fmt, must_alloc);
    if (!stub_msg || !fmt)
        return NULL;
    if (NdrUnmarshaller[*fmt])
        return NdrUnmarshaller[*fmt](stub_msg, mem, fmt, must_alloc);
    return stub_msg->Buffer;
}

void RPC_ENTRY NdrTypeSize(PMIDL_STUB_MESSAGE stub_msg, unsigned char *mem, PFORMAT_STRING fmt)
{
    TRACE("(%p, %p, %p)\n", stub_msg, mem, fmt);
    if (!stub_msg || !fmt)
        return;
    if (NdrBufferSizer[*fmt])
        NdrBufferSizer[*fmt](stub_msg, mem, fmt);
}

void RPC_ENTRY NdrTypeFree(PMIDL_STUB_MESSAGE stub_msg, unsigned char *mem, PFORMAT_STRING fmt)
{
    TRACE("(%p, %p, %p)\n", stub_msg, mem, fmt);
    if (!stub_msg || !fmt)
        return;
    if (NdrFreer[*fmt])
        NdrFreer[*fmt](stub_msg, mem, fmt);
}

void RPC_ENTRY NdrUnmarshallBasetypeInline(PMIDL_STUB_MESSAGE stub_msg, unsigned char *arg,
        unsigned char format)
{
    unsigned char align, size;

    TRACE("(%p, %p, %#x)\n", stub_msg, arg, format);
    if (!stub_msg || !arg)
        return;

    align = SimpleTypeAlignment[format];
    size = SimpleTypeBufferSize[format];
    stub_msg->Buffer = (unsigned char *)(((ULONG_PTR)stub_msg->Buffer + align) & ~(ULONG_PTR)align);
    if (size)
    {
        memcpy(arg, stub_msg->Buffer, size);
        stub_msg->Buffer += size;
    }
}

void RPC_ENTRY NdrOutInit(PMIDL_STUB_MESSAGE stub_msg, PFORMAT_STRING fmt, unsigned char **pp)
{
    unsigned long size = 0;

    TRACE("(%p, %p, %p)\n", stub_msg, fmt, pp);
    if (!stub_msg || !fmt || !pp)
        return;

    size = SimpleTypeMemorySize[*fmt];
    if (!size)
        size = sizeof(void *);
    *pp = stub_msg->pfnAllocate ? stub_msg->pfnAllocate(size) : default_rpcss_alloc(size);
    if (*pp)
        memset(*pp, 0, size);
}

unsigned char * RPC_ENTRY NdrUserMarshalSimpleTypeConvert(unsigned long *flags,
        unsigned char *buffer, unsigned char format_char)
{
    TRACE("(%p, %p, %#x)\n", flags, buffer, format_char);
    return buffer + SimpleTypeBufferSize[format_char];
}

void RPC_ENTRY NdrPartialIgnoreClientBufferSize(PMIDL_STUB_MESSAGE stub_msg, void *mem)
{
    TRACE("(%p, %p)\n", stub_msg, mem);
    if (stub_msg)
        stub_msg->BufferLength = (stub_msg->BufferLength + 3) & ~3u, stub_msg->BufferLength += 4;
}

void RPC_ENTRY NdrPartialIgnoreClientMarshall(PMIDL_STUB_MESSAGE stub_msg, void *mem)
{
    TRACE("(%p, %p)\n", stub_msg, mem);
    if (stub_msg && stub_msg->Buffer)
    {
        stub_msg->Buffer = (unsigned char *)(((ULONG_PTR)stub_msg->Buffer + 3) & ~(ULONG_PTR)3);
        *(DWORD *)stub_msg->Buffer = mem ? 1 : 0;
        stub_msg->Buffer += 4;
    }
}

void RPC_ENTRY NdrPartialIgnoreServerInitialize(PMIDL_STUB_MESSAGE stub_msg, void **mem,
        PFORMAT_STRING fmt)
{
    TRACE("(%p, %p, %p)\n", stub_msg, mem, fmt);
    if (mem)
        *mem = NULL;
}

void RPC_ENTRY NdrPartialIgnoreServerUnmarshall(PMIDL_STUB_MESSAGE stub_msg, void **mem)
{
    TRACE("(%p, %p)\n", stub_msg, mem);
    if (stub_msg && stub_msg->Buffer)
    {
        stub_msg->Buffer = (unsigned char *)(((ULONG_PTR)stub_msg->Buffer + 3) & ~(ULONG_PTR)3);
        if (mem)
            *mem = *(DWORD *)stub_msg->Buffer ? (void *)(ULONG_PTR)1 : NULL;
        stub_msg->Buffer += 4;
    }
}

unsigned char * RPC_ENTRY NdrNsGetBuffer(PMIDL_STUB_MESSAGE stub_msg, unsigned long len,
        RPC_BINDING_HANDLE handle)
{
    TRACE("(%p, %lu, %p)\n", stub_msg, len, handle);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
    return NULL;
}

unsigned char * RPC_ENTRY NdrNsSendReceive(PMIDL_STUB_MESSAGE stub_msg, unsigned char *buf_end,
        RPC_BINDING_HANDLE *auto_handle)
{
    TRACE("(%p, %p, %p)\n", stub_msg, buf_end, auto_handle);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
    return NULL;
}

HRESULT RPC_ENTRY NdrGetDcomProtocolVersion(PMIDL_STUB_MESSAGE stub_msg, RPC_VERSION *version)
{
    TRACE("(%p, %p)\n", stub_msg, version);
    if (!version)
        return E_INVALIDARG;
    version->MajorVersion = 5;
    version->MinorVersion = 7;
    return S_OK;
}

CLIENT_CALL_RETURN RPC_VAR_ENTRY NdrDcomAsyncClientCall(PMIDL_STUB_DESC stub_desc,
        PFORMAT_STRING fmt, ...)
{
    CLIENT_CALL_RETURN ret;
    FIXME("(%p, %p, ...)\n", stub_desc, fmt);
    ret.Simple = E_NOTIMPL;
    return ret;
}

LONG RPC_ENTRY NdrDcomAsyncStubCall(IRpcStubBuffer *this_ptr, IRpcChannelBuffer *channel,
        PRPC_MESSAGE rpc_msg, unsigned long *stub_phase)
{
    FIXME("(%p, %p, %p, %p)\n", this_ptr, channel, rpc_msg, stub_phase);
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrCreateServerInterfaceFromStub(IRpcStubBuffer *stub,
        RPC_SERVER_INTERFACE *server_if)
{
    TRACE("(%p, %p)\n", stub, server_if);
    if (!stub || !server_if)
        return E_INVALIDARG;
    memset(server_if, 0, sizeof(*server_if));
    server_if->Length = sizeof(*server_if);
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrGetBaseInterfaceFromStub(IRpcStubBuffer *stub,
        IRpcStubBuffer **base_stub, IID *base_iid)
{
    TRACE("(%p, %p, %p)\n", stub, base_stub, base_iid);
    if (base_stub) *base_stub = NULL;
    if (base_iid) memset(base_iid, 0, sizeof(*base_iid));
    if (!stub)
        return E_INVALIDARG;
    return E_NOINTERFACE;
}

HRESULT RPC_ENTRY NdrpCreateProxy(REFIID riid, IUnknown *outer, IRpcProxyBuffer **proxy, void **ppv)
{
    TRACE("(%s, %p, %p, %p)\n", debugstr_guid(riid), outer, proxy, ppv);
    if (proxy) *proxy = NULL;
    if (ppv) *ppv = NULL;
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrpCreateStub(REFIID riid, IUnknown *server, IRpcStubBuffer **stub)
{
    TRACE("(%s, %p, %p)\n", debugstr_guid(riid), server, stub);
    if (stub) *stub = NULL;
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrpGetProcFormatString(void *cookie, ITypeInfo *typeinfo, FUNCDESC *funcdesc,
        USHORT method, unsigned char *format, USHORT *stack_size)
{
    TRACE("(%p, %p, %p, %u, %p, %p)\n", cookie, typeinfo, funcdesc, method, format, stack_size);
    if (stack_size) *stack_size = 0;
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrpGetTypeFormatString(void *cookie, unsigned char **format, ULONG *length)
{
    TRACE("(%p, %p, %p)\n", cookie, format, length);
    if (format) *format = NULL;
    if (length) *length = 0;
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrpGetTypeGenCookie(void **cookie)
{
    TRACE("(%p)\n", cookie);
    if (!cookie)
        return E_INVALIDARG;
    *cookie = NULL;
    return E_NOTIMPL;
}

HRESULT RPC_ENTRY NdrpReleaseTypeGenCookie(void *cookie)
{
    TRACE("(%p)\n", cookie);
    return S_OK;
}

HRESULT RPC_ENTRY NdrpReleaseTypeFormatString(unsigned char *format)
{
    TRACE("(%p)\n", format);
    return S_OK;
}

unsigned char * RPC_ENTRY NdrpMemoryIncrement(PMIDL_STUB_MESSAGE stub_msg, unsigned char *mem,
        PFORMAT_STRING fmt)
{
    TRACE("(%p, %p, %p)\n", stub_msg, mem, fmt);
    if (!mem || !fmt)
        return mem;
    return mem + SimpleTypeMemorySize[*fmt];
}

HRESULT RPC_ENTRY NdrpVarVtOfTypeDesc(ITypeInfo *typeinfo, TYPEDESC *tdesc, VARTYPE *vt)
{
    TRACE("(%p, %p, %p)\n", typeinfo, tdesc, vt);
    if (!tdesc || !vt)
        return E_INVALIDARG;
    *vt = tdesc->vt;
    return S_OK;
}

RPC_STATUS RPC_ENTRY MesInqProcEncodingId(handle_t handle, PRPC_SYNTAX_IDENTIFIER if_id,
        unsigned long *proc_num)
{
    TRACE("(%p, %p, %p)\n", handle, if_id, proc_num);
    if (!handle || !if_id || !proc_num)
        return RPC_S_INVALID_ARG;
    return RPC_S_CANNOT_SUPPORT;
}

void RPC_VAR_ENTRY NdrMesProcEncodeDecode2(handle_t handle, const MIDL_STUB_DESC *stub_desc,
        PFORMAT_STRING fmt, ...)
{
    FIXME("(%p, %p, %p, ...)\n", handle, stub_desc, fmt);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
}

size_t RPC_ENTRY NdrMesSimpleTypeAlignSize(handle_t handle)
{
    TRACE("(%p)\n", handle);
    return 16;
}

void RPC_ENTRY NdrMesSimpleTypeDecode(handle_t handle, void *obj, short size)
{
    FIXME("(%p, %p, %d)\n", handle, obj, size);
    if (obj && size > 0)
        memset(obj, 0, size);
}

void RPC_ENTRY NdrMesSimpleTypeEncode(handle_t handle, const MIDL_STUB_DESC *stub_desc,
        const void *obj, short size)
{
    FIXME("(%p, %p, %p, %d)\n", handle, stub_desc, obj, size);
}

size_t RPC_ENTRY NdrMesTypeAlignSize(handle_t handle, const MIDL_STUB_DESC *stub_desc,
        PFORMAT_STRING fmt, const void *obj)
{
    FIXME("(%p, %p, %p, %p)\n", handle, stub_desc, fmt, obj);
    return 16;
}

size_t RPC_ENTRY NdrMesTypeAlignSize2(handle_t handle, const MIDL_TYPE_PICKLING_INFO *pickling_info,
        const MIDL_STUB_DESC *stub_desc, PFORMAT_STRING fmt, const void *obj)
{
    FIXME("(%p, %p, %p, %p, %p)\n", handle, pickling_info, stub_desc, fmt, obj);
    return 16;
}

void RPC_ENTRY NdrMesTypeDecode(handle_t handle, const MIDL_STUB_DESC *stub_desc,
        PFORMAT_STRING fmt, void *obj)
{
    FIXME("(%p, %p, %p, %p)\n", handle, stub_desc, fmt, obj);
}

void RPC_ENTRY NdrMesTypeEncode(handle_t handle, const MIDL_STUB_DESC *stub_desc,
        PFORMAT_STRING fmt, const void *obj)
{
    FIXME("(%p, %p, %p, %p)\n", handle, stub_desc, fmt, obj);
}

#ifdef __x86_64__
void RPC_ENTRY Ndr64AsyncServerCall64(PRPC_MESSAGE rpc_msg)
{
    FIXME("(%p)\n", rpc_msg);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
}

void RPC_ENTRY Ndr64AsyncServerCallAll(PRPC_MESSAGE rpc_msg)
{
    FIXME("(%p)\n", rpc_msg);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
}

CLIENT_CALL_RETURN RPC_VAR_ENTRY Ndr64DcomAsyncClientCall(MIDL_STUBLESS_PROXY_INFO *proxy_info,
        unsigned long proc_num, void *return_value, ...)
{
    CLIENT_CALL_RETURN ret;
    FIXME("(%p, %lu, %p, ...)\n", proxy_info, proc_num, return_value);
    ret.Simple = E_NOTIMPL;
    return ret;
}

LONG RPC_ENTRY Ndr64DcomAsyncStubCall(IRpcStubBuffer *this_ptr, IRpcChannelBuffer *channel,
        PRPC_MESSAGE rpc_msg, unsigned long *stub_phase)
{
    FIXME("(%p, %p, %p, %p)\n", this_ptr, channel, rpc_msg, stub_phase);
    return E_NOTIMPL;
}

void RPC_VAR_ENTRY NdrMesProcEncodeDecode3(handle_t handle, const MIDL_STUBLESS_PROXY_INFO *proxy_info,
        unsigned long proc_num, void *return_value, ...)
{
    FIXME("(%p, %p, %lu, %p, ...)\n", handle, proxy_info, proc_num, return_value);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
}

size_t RPC_ENTRY NdrMesSimpleTypeAlignSizeAll(handle_t handle)
{
    return 16;
}

void RPC_ENTRY NdrMesSimpleTypeDecodeAll(handle_t handle, void *obj, short size)
{
    NdrMesSimpleTypeDecode(handle, obj, size);
}

void RPC_ENTRY NdrMesSimpleTypeEncodeAll(handle_t handle, const MIDL_STUBLESS_PROXY_INFO *proxy_info,
        const void *obj, short size)
{
    FIXME("(%p, %p, %p, %d)\n", handle, proxy_info, obj, size);
}

size_t RPC_ENTRY NdrMesTypeAlignSize3(handle_t handle, const MIDL_TYPE_PICKLING_INFO *pickling_info,
        const MIDL_STUBLESS_PROXY_INFO *proxy_info, const unsigned long *type_offset,
        unsigned int type_index, const void *obj)
{
    FIXME("(%p, %p, %p, %p, %u, %p)\n", handle, pickling_info, proxy_info, type_offset, type_index, obj);
    return 16;
}

void RPC_ENTRY NdrMesTypeDecode3(handle_t handle, const MIDL_TYPE_PICKLING_INFO *pickling_info,
        const MIDL_STUBLESS_PROXY_INFO *proxy_info, const unsigned long *type_offset,
        unsigned int type_index, void *obj)
{
    FIXME("(%p, %p, %p, %p, %u, %p)\n", handle, pickling_info, proxy_info, type_offset, type_index, obj);
}

void RPC_ENTRY NdrMesTypeEncode3(handle_t handle, const MIDL_TYPE_PICKLING_INFO *pickling_info,
        const MIDL_STUBLESS_PROXY_INFO *proxy_info, const unsigned long *type_offset,
        unsigned int type_index, const void *obj)
{
    FIXME("(%p, %p, %p, %p, %u, %p)\n", handle, pickling_info, proxy_info, type_offset, type_index, obj);
}

void RPC_ENTRY NdrMesTypeFree3(handle_t handle, const MIDL_TYPE_PICKLING_INFO *pickling_info,
        const MIDL_STUBLESS_PROXY_INFO *proxy_info, const unsigned long *type_offset,
        unsigned int type_index, void *obj)
{
    FIXME("(%p, %p, %p, %p, %u, %p)\n", handle, pickling_info, proxy_info, type_offset, type_index, obj);
}

void RPC_ENTRY NdrServerCallNdr64(PRPC_MESSAGE rpc_msg)
{
    FIXME("(%p)\n", rpc_msg);
    RpcRaiseException(RPC_S_CANNOT_SUPPORT);
}

LONG RPC_ENTRY NdrStubCall3(IRpcStubBuffer *this_ptr, IRpcChannelBuffer *channel,
        PRPC_MESSAGE rpc_msg, unsigned long *stub_phase)
{
    FIXME("(%p, %p, %p, %p)\n", this_ptr, channel, rpc_msg, stub_phase);
    return E_NOTIMPL;
}

RPC_STATUS RPC_ENTRY I_RpcFixTransferSyntax(PRPC_MESSAGE msg)
{
    TRACE("(%p)\n", msg);
    return RPC_S_OK;
}
#endif

/* =========================================================================
 * Public Rpc* Server, Binding, Mgmt, Error, Auth, and InterfaceGroup APIs
 * ========================================================================= */

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(riid), ppv);
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

RPC_STATUS RPC_ENTRY RpcAsyncRegisterInfo(PRPC_ASYNC_STATE async)
{
    TRACE("(%p)\n", async);
    if (!async)
        return RPC_S_INVALID_ARG;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcBindingInqOption(RPC_BINDING_HANDLE binding, ULONG option,
        ULONG_PTR *option_value)
{
    TRACE("(%p, %lu, %p)\n", binding, option, option_value);
    if (!binding)
        return RPC_S_INVALID_BINDING;
    if (!option_value)
        return RPC_S_INVALID_ARG;
    *option_value = 0;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcBindingInqMaxCalls(RPC_BINDING_HANDLE binding, unsigned int *max_calls)
{
    TRACE("(%p, %p)\n", binding, max_calls);
    if (!binding)
        return RPC_S_INVALID_BINDING;
    if (!max_calls)
        return RPC_S_INVALID_ARG;
    *max_calls = RPC_C_LISTEN_MAX_CALLS_DEFAULT;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcBindingCreateA(void *tmpl, void *security, void *options,
        RPC_BINDING_HANDLE *binding)
{
    TRACE("(%p, %p, %p, %p)\n", tmpl, security, options, binding);
    if (!tmpl || !binding)
        return RPC_S_INVALID_ARG;
    *binding = NULL;
    return RpcBindingFromStringBindingA((RPC_CSTR)"ncalrpc:", binding);
}

RPC_STATUS RPC_ENTRY RpcBindingCreateW(void *tmpl, void *security, void *options,
        RPC_BINDING_HANDLE *binding)
{
    static const WCHAR ncalrpcW[] = L"ncalrpc:";
    TRACE("(%p, %p, %p, %p)\n", tmpl, security, options, binding);
    if (!tmpl || !binding)
        return RPC_S_INVALID_ARG;
    *binding = NULL;
    return RpcBindingFromStringBindingW((RPC_WSTR)ncalrpcW, binding);
}

RPC_STATUS RPC_ENTRY RpcBindingBind(PRPC_ASYNC_STATE async, RPC_BINDING_HANDLE binding,
        RPC_IF_HANDLE if_spec)
{
    TRACE("(%p, %p, %p)\n", async, binding, if_spec);
    if (!binding)
        return RPC_S_INVALID_BINDING;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcBindingUnbind(RPC_BINDING_HANDLE binding)
{
    TRACE("(%p)\n", binding);
    if (!binding)
        return RPC_S_INVALID_BINDING;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcCertGeneratePrincipalNameA(const void *cert_context, DWORD flags,
        RPC_CSTR *princ_name)
{
    TRACE("(%p, %#lx, %p)\n", cert_context, flags, princ_name);
    if (princ_name) *princ_name = NULL;
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY RpcCertGeneratePrincipalNameW(const void *cert_context, DWORD flags,
        RPC_WSTR *princ_name)
{
    TRACE("(%p, %#lx, %p)\n", cert_context, flags, princ_name);
    if (princ_name) *princ_name = NULL;
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY RpcCertMatchPrincipalName(const void *cert_context, RPC_WSTR princ_name)
{
    TRACE("(%p, %s)\n", cert_context, debugstr_w(princ_name));
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY RpcErrorAddRecord(RPC_EXTENDED_ERROR_INFO *error_info)
{
    TRACE("(%p)\n", error_info);
    if (!error_info)
        return RPC_S_INVALID_ARG;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcErrorClearInformation(void)
{
    TRACE("()\n");
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcErrorResetEnumeration(RPC_ERROR_ENUM_HANDLE *enum_handle)
{
    TRACE("(%p)\n", enum_handle);
    if (!enum_handle)
        return RPC_S_INVALID_ARG;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcErrorGetNumberOfRecords(RPC_ERROR_ENUM_HANDLE *enum_handle, int *records)
{
    TRACE("(%p, %p)\n", enum_handle, records);
    if (!enum_handle || !records)
        return RPC_S_INVALID_ARG;
    *records = 0;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcGetAuthorizationContextForClient(RPC_BINDING_HANDLE client_binding,
        BOOL impersonate, void *reserved1, PLARGE_INTEGER expiration_time, LUID reserved2,
        DWORD reserved3, void *reserved4, void **authz_context)
{
    TRACE("(%p, %d, %p, %p, %lx:%lx, %#lx, %p, %p)\n",
          client_binding, impersonate, reserved1, expiration_time,
          reserved2.HighPart, reserved2.LowPart, reserved3, reserved4, authz_context);
    if (authz_context) *authz_context = NULL;
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY RpcFreeAuthorizationContext(void **authz_context)
{
    TRACE("(%p)\n", authz_context);
    if (!authz_context)
        return RPC_S_INVALID_ARG;
    *authz_context = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcImpersonateClient2(RPC_BINDING_HANDLE binding)
{
    return RpcImpersonateClient(binding);
}

RPC_STATUS RPC_ENTRY RpcImpersonateClientContainer(RPC_BINDING_HANDLE binding)
{
    TRACE("(%p)\n", binding);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY RpcRevertContainerImpersonation(void)
{
    TRACE("()\n");
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcIfIdVectorFree(RPC_IF_ID_VECTOR **vector)
{
    TRACE("(%p)\n", vector);
    if (!vector || !*vector)
        return RPC_S_INVALID_ARG;
    HeapFree(GetProcessHeap(), 0, *vector);
    *vector = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcMgmtEpEltInqDone(RPC_EP_INQ_HANDLE *inq_context)
{
    TRACE("(%p)\n", inq_context);
    if (!inq_context)
        return RPC_S_INVALID_ARG;
    *inq_context = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcMgmtEpEltInqNextA(RPC_EP_INQ_HANDLE inq_context, RPC_IF_ID *if_id,
        RPC_BINDING_HANDLE *binding, UUID *object_uuid, RPC_CSTR *annotation)
{
    TRACE("(%p, %p, %p, %p, %p)\n", inq_context, if_id, binding, object_uuid, annotation);
    if (binding) *binding = NULL;
    if (annotation) *annotation = NULL;
    return RPC_X_NO_MORE_ENTRIES;
}

RPC_STATUS RPC_ENTRY RpcMgmtEpEltInqNextW(RPC_EP_INQ_HANDLE inq_context, RPC_IF_ID *if_id,
        RPC_BINDING_HANDLE *binding, UUID *object_uuid, RPC_WSTR *annotation)
{
    TRACE("(%p, %p, %p, %p, %p)\n", inq_context, if_id, binding, object_uuid, annotation);
    if (binding) *binding = NULL;
    if (annotation) *annotation = NULL;
    return RPC_X_NO_MORE_ENTRIES;
}

RPC_STATUS RPC_ENTRY RpcMgmtEpUnregister(RPC_BINDING_HANDLE ep_binding, RPC_IF_ID *if_id,
        RPC_BINDING_HANDLE binding, UUID *object_uuid)
{
    TRACE("(%p, %p, %p, %p)\n", ep_binding, if_id, binding, object_uuid);
    RpcRaiseException(EPT_S_NOT_REGISTERED);
    return EPT_S_NOT_REGISTERED;
}

RPC_STATUS RPC_ENTRY RpcMgmtInqComTimeout(RPC_BINDING_HANDLE binding, unsigned int *timeout)
{
    TRACE("(%p, %p)\n", binding, timeout);
    if (!binding)
        return RPC_S_INVALID_BINDING;
    if (!timeout)
        return RPC_S_INVALID_ARG;
    *timeout = RPC_C_BINDING_DEFAULT_TIMEOUT;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcMgmtInqDefaultProtectLevel(unsigned long authn_svc,
        unsigned long *authn_level)
{
    TRACE("(%lu, %p)\n", authn_svc, authn_level);
    if (!authn_level)
        return RPC_S_INVALID_ARG;
    *authn_level = RPC_C_AUTHN_LEVEL_CONNECT;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcMgmtInqServerPrincNameA(RPC_BINDING_HANDLE binding,
        unsigned long authn_svc, RPC_CSTR *princ_name)
{
    TRACE("(%p, %lu, %p)\n", binding, authn_svc, princ_name);
    if (!princ_name)
        return RPC_S_INVALID_ARG;
    *princ_name = NULL;
    return RPC_S_UNKNOWN_AUTHN_SERVICE;
}

RPC_STATUS RPC_ENTRY RpcMgmtInqServerPrincNameW(RPC_BINDING_HANDLE binding,
        unsigned long authn_svc, RPC_WSTR *princ_name)
{
    TRACE("(%p, %lu, %p)\n", binding, authn_svc, princ_name);
    if (!princ_name)
        return RPC_S_INVALID_ARG;
    *princ_name = NULL;
    return RPC_S_UNKNOWN_AUTHN_SERVICE;
}

RPC_STATUS RPC_ENTRY RpcNsBindingInqEntryNameA(RPC_BINDING_HANDLE binding,
        unsigned long name_syntax, RPC_CSTR *entry_name)
{
    TRACE("(%p, %lu, %p)\n", binding, name_syntax, entry_name);
    if (entry_name) *entry_name = NULL;
    return RPC_S_NO_ENTRY_NAME;
}

RPC_STATUS RPC_ENTRY RpcNsBindingInqEntryNameW(RPC_BINDING_HANDLE binding,
        unsigned long name_syntax, RPC_WSTR *entry_name)
{
    TRACE("(%p, %lu, %p)\n", binding, name_syntax, entry_name);
    if (entry_name) *entry_name = NULL;
    return RPC_S_NO_ENTRY_NAME;
}

typedef void (RPC_ENTRY *wine_rpc_object_inq_fn)(UUID *, UUID *, RPC_STATUS *);
static wine_rpc_object_inq_fn volatile g_object_inq_fn;

RPC_STATUS RPC_ENTRY RpcObjectSetInqFn(wine_rpc_object_inq_fn inquiry_fn)
{
    TRACE("(%p)\n", inquiry_fn);
    InterlockedExchangePointer((void *volatile *)&g_object_inq_fn, inquiry_fn);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcObjectInqType(UUID *obj_uuid, UUID *type_uuid)
{
    wine_rpc_object_inq_fn fn = g_object_inq_fn;

    TRACE("(%s, %p)\n", debugstr_guid(obj_uuid), type_uuid);
    if (!type_uuid)
        return RPC_S_INVALID_ARG;

    if (fn)
    {
        RPC_STATUS status = RPC_S_OK;
        fn(obj_uuid, type_uuid, &status);
        return status;
    }

    memset(type_uuid, 0, sizeof(*type_uuid));
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerInqCallAttributesA(RPC_BINDING_HANDLE binding, void *attributes)
{
    TRACE("(%p, %p)\n", binding, attributes);
    if (!attributes)
        return RPC_S_INVALID_ARG;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY RpcServerInqCallAttributesW(RPC_BINDING_HANDLE binding, void *attributes)
{
    TRACE("(%p, %p)\n", binding, attributes);
    if (!attributes)
        return RPC_S_INVALID_ARG;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY RpcServerInqIf(RPC_IF_HANDLE if_spec, UUID *mgr_type_uuid,
        RPC_MGR_EPV **mgr_epv)
{
    TRACE("(%p, %s, %p)\n", if_spec, debugstr_guid(mgr_type_uuid), mgr_epv);
    if (!if_spec || !mgr_epv)
        return RPC_S_INVALID_ARG;
    *mgr_epv = NULL;
    return RPC_S_UNKNOWN_IF;
}

RPC_STATUS RPC_ENTRY RpcServerInqBindingHandle(RPC_BINDING_HANDLE *binding)
{
    TRACE("(%p)\n", binding);
    if (!binding)
        return RPC_S_INVALID_ARG;
    *binding = NULL;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY RpcServerInqBindingsEx(void *security_desc, RPC_BINDING_VECTOR **vector)
{
    TRACE("(%p, %p)\n", security_desc, vector);
    return RpcServerInqBindings(vector);
}

RPC_STATUS RPC_ENTRY RpcServerCompleteSecurityCallback(RPC_BINDING_HANDLE binding, RPC_STATUS status)
{
    TRACE("(%p, %ld)\n", binding, status);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerUseAllProtseqs(unsigned int max_calls, void *sd)
{
    TRACE("(%u, %p)\n", max_calls, sd);
    return RpcServerUseProtseqA((RPC_CSTR)"ncalrpc", max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseAllProtseqsEx(unsigned int max_calls, void *sd,
        PRPC_POLICY policy)
{
    TRACE("(%u, %p, %p)\n", max_calls, sd, policy);
    return RpcServerUseAllProtseqs(max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseAllProtseqsIf(unsigned int max_calls, RPC_IF_HANDLE if_spec,
        void *sd)
{
    TRACE("(%u, %p, %p)\n", max_calls, if_spec, sd);
    return RpcServerUseAllProtseqs(max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseAllProtseqsIfEx(unsigned int max_calls, RPC_IF_HANDLE if_spec,
        void *sd, PRPC_POLICY policy)
{
    TRACE("(%u, %p, %p, %p)\n", max_calls, if_spec, sd, policy);
    return RpcServerUseAllProtseqs(max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseProtseqExA(RPC_CSTR protseq, unsigned int max_calls, void *sd,
        PRPC_POLICY policy)
{
    TRACE("(%s, %u, %p, %p)\n", debugstr_a((const char *)protseq), max_calls, sd, policy);
    return RpcServerUseProtseqA(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseProtseqExW(RPC_WSTR protseq, unsigned int max_calls, void *sd,
        PRPC_POLICY policy)
{
    TRACE("(%s, %u, %p, %p)\n", debugstr_w(protseq), max_calls, sd, policy);
    return RpcServerUseProtseqW(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseProtseqIfA(RPC_CSTR protseq, unsigned int max_calls,
        RPC_IF_HANDLE if_spec, void *sd)
{
    TRACE("(%s, %u, %p, %p)\n", debugstr_a((const char *)protseq), max_calls, if_spec, sd);
    return RpcServerUseProtseqA(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseProtseqIfW(RPC_WSTR protseq, unsigned int max_calls,
        RPC_IF_HANDLE if_spec, void *sd)
{
    TRACE("(%s, %u, %p, %p)\n", debugstr_w(protseq), max_calls, if_spec, sd);
    return RpcServerUseProtseqW(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseProtseqIfExA(RPC_CSTR protseq, unsigned int max_calls,
        RPC_IF_HANDLE if_spec, void *sd, PRPC_POLICY policy)
{
    TRACE("(%s, %u, %p, %p, %p)\n", debugstr_a((const char *)protseq), max_calls, if_spec, sd, policy);
    return RpcServerUseProtseqA(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY RpcServerUseProtseqIfExW(RPC_WSTR protseq, unsigned int max_calls,
        RPC_IF_HANDLE if_spec, void *sd, PRPC_POLICY policy)
{
    TRACE("(%s, %u, %p, %p, %p)\n", debugstr_w(protseq), max_calls, if_spec, sd, policy);
    return RpcServerUseProtseqW(protseq, max_calls, sd);
}

struct rpc_if_group
{
    BOOL active;
};

RPC_STATUS RPC_ENTRY RpcServerInterfaceGroupCreateA(void *interfaces, unsigned long num_if,
        void *endpoints, unsigned long num_ep, unsigned long idle_period,
        void *idle_cb, void *idle_ctx, void **if_group)
{
    struct rpc_if_group *grp;

    TRACE("(%p, %lu, %p, %lu, %lu, %p, %p, %p)\n",
          interfaces, num_if, endpoints, num_ep, idle_period, idle_cb, idle_ctx, if_group);
    if (!if_group)
        return RPC_S_INVALID_ARG;
    grp = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*grp));
    if (!grp)
        return RPC_S_OUT_OF_MEMORY;
    *if_group = grp;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerInterfaceGroupCreateW(void *interfaces, unsigned long num_if,
        void *endpoints, unsigned long num_ep, unsigned long idle_period,
        void *idle_cb, void *idle_ctx, void **if_group)
{
    return RpcServerInterfaceGroupCreateA(interfaces, num_if, endpoints, num_ep,
                                          idle_period, idle_cb, idle_ctx, if_group);
}

RPC_STATUS RPC_ENTRY RpcServerInterfaceGroupActivate(void *if_group)
{
    struct rpc_if_group *grp = if_group;
    TRACE("(%p)\n", if_group);
    if (!grp)
        return RPC_S_INVALID_ARG;
    grp->active = TRUE;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerInterfaceGroupDeactivate(void *if_group, unsigned long force)
{
    struct rpc_if_group *grp = if_group;
    TRACE("(%p, %lu)\n", if_group, force);
    if (!grp)
        return RPC_S_INVALID_ARG;
    grp->active = FALSE;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerInterfaceGroupClose(void *if_group)
{
    TRACE("(%p)\n", if_group);
    if (!if_group)
        return RPC_S_INVALID_ARG;
    HeapFree(GetProcessHeap(), 0, if_group);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerInterfaceGroupInqBindings(void *if_group,
        RPC_BINDING_VECTOR **vector)
{
    TRACE("(%p, %p)\n", if_group, vector);
    if (!if_group || !vector)
        return RPC_S_INVALID_ARG;
    return RpcServerInqBindings(vector);
}

RPC_STATUS RPC_ENTRY RpcServerSubscribeForNotification(RPC_BINDING_HANDLE binding,
        DWORD notification, DWORD notification_type, void *notification_info)
{
    TRACE("(%p, %#lx, %#lx, %p)\n", binding, notification, notification_type, notification_info);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY RpcServerUnsubscribeForNotification(RPC_BINDING_HANDLE binding,
        DWORD notification, unsigned long *notifications_queued)
{
    TRACE("(%p, %#lx, %p)\n", binding, notification, notifications_queued);
    if (notifications_queued)
        *notifications_queued = 0;
    return RPC_S_OK;
}

/* =========================================================================
 * Internal I_Rpc* Runtime Functions
 * ========================================================================= */

static void *volatile g_addr_change_fn;
static void *volatile g_forward_fn;

void * RPC_ENTRY I_RpcBCacheAllocate(unsigned int size)
{
    return HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
}

void RPC_ENTRY I_RpcBCacheFree(void *obj)
{
    if (obj)
        HeapFree(GetProcessHeap(), 0, obj);
}

void RPC_ENTRY I_RpcRequestMutex(void **mutex)
{
    CRITICAL_SECTION *cs;
    if (!mutex)
        return;
    cs = *mutex;
    if (!cs)
    {
        cs = HeapAlloc(GetProcessHeap(), 0, sizeof(*cs));
        if (!cs)
            return;
        InitializeCriticalSection(cs);
        if (InterlockedCompareExchangePointer(mutex, cs, NULL) != NULL)
        {
            DeleteCriticalSection(cs);
            HeapFree(GetProcessHeap(), 0, cs);
            cs = *mutex;
        }
    }
    EnterCriticalSection(cs);
}

void RPC_ENTRY I_RpcClearMutex(void *mutex)
{
    if (mutex)
        LeaveCriticalSection((CRITICAL_SECTION *)mutex);
}

void RPC_ENTRY I_RpcDeleteMutex(void *mutex)
{
    if (mutex)
    {
        DeleteCriticalSection((CRITICAL_SECTION *)mutex);
        HeapFree(GetProcessHeap(), 0, mutex);
    }
}

void RPC_ENTRY I_RpcPauseExecution(unsigned long milliseconds)
{
    Sleep(milliseconds);
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqSecurityContext(RPC_BINDING_HANDLE binding, void **sec_ctx)
{
    TRACE("(%p, %p)\n", binding, sec_ctx);
    if (sec_ctx) *sec_ctx = NULL;
    return RPC_S_INVALID_BINDING;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqSecurityContextKeyInfo(RPC_BINDING_HANDLE binding, void *key_info)
{
    TRACE("(%p, %p)\n", binding, key_info);
    return RPC_S_INVALID_BINDING;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqWireIdForSnego(RPC_BINDING_HANDLE binding, RPC_CSTR wire_id)
{
    TRACE("(%p, %p)\n", binding, wire_id);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcBindingToStaticStringBindingW(RPC_BINDING_HANDLE binding, RPC_WSTR *str)
{
    return RpcBindingToStringBindingW(binding, str);
}

RPC_STATUS RPC_ENTRY I_RpcBindingCreateNP(RPC_WSTR server_name, RPC_WSTR service_name,
        RPC_WSTR network_options, RPC_BINDING_HANDLE *binding)
{
    RPC_WSTR str = NULL;
    RPC_STATUS status;

    TRACE("(%s, %s, %s, %p)\n", debugstr_w(server_name), debugstr_w(service_name),
          debugstr_w(network_options), binding);
    if (!binding)
        return RPC_S_INVALID_ARG;
    *binding = NULL;

    status = RpcStringBindingComposeW(NULL, (RPC_WSTR)L"ncacn_np", server_name,
                                      service_name, network_options, &str);
    if (status == RPC_S_OK)
    {
        status = RpcBindingFromStringBindingW(str, binding);
        RpcStringFreeW(&str);
    }
    return status;
}

RPC_STATUS RPC_ENTRY I_RpcBindingHandleToAsyncHandle(RPC_BINDING_HANDLE binding, void **async_handle)
{
    TRACE("(%p, %p)\n", binding, async_handle);
    if (!async_handle)
        return RPC_S_INVALID_ARG;
    *async_handle = binding;
    return binding ? RPC_S_OK : RPC_S_INVALID_BINDING;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqClientTokenAttributes(RPC_BINDING_HANDLE binding,
        LUID *token_id, LUID *auth_id, LUID *modified_id)
{
    TRACE("(%p, %p, %p, %p)\n", binding, token_id, auth_id, modified_id);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqCurrentModifiedId(RPC_BINDING_HANDLE binding, LUID *modified_id)
{
    TRACE("(%p, %p)\n", binding, modified_id);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqDynamicEndpointA(RPC_BINDING_HANDLE binding, RPC_CSTR *endpoint)
{
    TRACE("(%p, %p)\n", binding, endpoint);
    if (!endpoint)
        return RPC_S_INVALID_ARG;
    *endpoint = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqDynamicEndpointW(RPC_BINDING_HANDLE binding, RPC_WSTR *endpoint)
{
    TRACE("(%p, %p)\n", binding, endpoint);
    if (!endpoint)
        return RPC_S_INVALID_ARG;
    *endpoint = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcBindingInqMarshalledTargetInfo(RPC_BINDING_HANDLE binding,
        unsigned long *size, RPC_CSTR *target_info)
{
    TRACE("(%p, %p, %p)\n", binding, size, target_info);
    if (size) *size = 0;
    if (target_info) *target_info = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcBindingIsServerLocal(RPC_BINDING_HANDLE binding, unsigned int *is_local)
{
    TRACE("(%p, %p)\n", binding, is_local);
    if (!is_local)
        return RPC_S_INVALID_ARG;
    *is_local = 1;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcBindingSetPrivateOption(RPC_BINDING_HANDLE binding,
        unsigned long option, ULONG_PTR value)
{
    TRACE("(%p, %lu, %Ix)\n", binding, option, value);
    if (!binding)
        return RPC_S_INVALID_BINDING;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcCertProcessAndProvision(const void *cert_ctx, void *a2, void *a3, void *a4)
{
    TRACE("(%p, %p, %p, %p)\n", cert_ctx, a2, a3, a4);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcCompleteAndFree(void *a1, void *a2, void *a3)
{
    TRACE("(%p, %p, %p)\n", a1, a2, a3);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcEnableWmiTrace(BOOL enable, BOOL *previous)
{
    TRACE("(%d, %p)\n", enable, previous);
    if (previous) *previous = FALSE;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcFilterDCOMActivation(void *a1, void *a2, void *a3, void *a4, void *a5)
{
    TRACE("(%p, %p, %p, %p, %p)\n", a1, a2, a3, a4, a5);
    return RPC_S_OK;
}

void RPC_ENTRY I_RpcFreePipeBuffer(PRPC_MESSAGE msg)
{
    TRACE("(%p)\n", msg);
    if (msg && msg->Buffer)
    {
        HeapFree(GetProcessHeap(), 0, msg->Buffer);
        msg->Buffer = NULL;
    }
}

RPC_STATUS RPC_ENTRY I_RpcReallocPipeBuffer(PRPC_MESSAGE msg, unsigned int new_size)
{
    void *buf;
    TRACE("(%p, %u)\n", msg, new_size);
    if (!msg)
        return RPC_S_INVALID_ARG;
    buf = msg->Buffer ? HeapReAlloc(GetProcessHeap(), 0, msg->Buffer, new_size ? new_size : 1)
                      : HeapAlloc(GetProcessHeap(), 0, new_size ? new_size : 1);
    if (!buf)
        return RPC_S_OUT_OF_MEMORY;
    msg->Buffer = buf;
    msg->BufferLength = new_size;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcFreeSystemHandle(unsigned char type, void *handle)
{
    TRACE("(%u, %p)\n", type, handle);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcFreeSystemHandleCollection(void *call_obj, unsigned long flags)
{
    TRACE("(%p, %#lx)\n", call_obj, flags);
    return RPC_S_OK;
}

void RPC_ENTRY I_RpcFwThisIsTheManager(void)
{
    TRACE("()\n");
}

RPC_STATUS RPC_ENTRY I_RpcGetBufferWithObject(PRPC_MESSAGE msg, UUID *object_uuid)
{
    TRACE("(%p, %s)\n", msg, debugstr_guid(object_uuid));
    return I_RpcGetBuffer(msg);
}

RPC_STATUS RPC_ENTRY I_RpcGetDefaultSD(void **sd)
{
    TRACE("(%p)\n", sd);
    if (!sd)
        return RPC_S_INVALID_ARG;
    *sd = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcGetPortAllocationData(void **data)
{
    TRACE("(%p)\n", data);
    if (!data)
        return RPC_S_INVALID_ARG;
    *data = NULL;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcGetSystemHandle(unsigned char *buffer, unsigned char type,
        unsigned long access, unsigned long flags, void **handle)
{
    TRACE("(%p, %u, %#lx, %#lx, %p)\n", buffer, type, access, flags, handle);
    if (handle) *handle = NULL;
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcSetSystemHandle(void *handle, unsigned char type,
        unsigned long access, void *call_obj, unsigned long *index)
{
    TRACE("(%p, %u, %#lx, %p, %p)\n", handle, type, access, call_obj, index);
    if (index) *index = 0;
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcSystemHandleTypeSpecificWork(void *handle, unsigned char actual_type,
        unsigned char idl_type, unsigned long marshalling_op)
{
    TRACE("(%p, %u, %u, %lu)\n", handle, actual_type, idl_type, marshalling_op);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcIfInqTransferSyntaxes(RPC_IF_HANDLE if_handle,
        RPC_SYNTAX_IDENTIFIER *syntaxes, unsigned int size, unsigned int *count)
{
    TRACE("(%p, %p, %u, %p)\n", if_handle, syntaxes, size, count);
    if (!count)
        return RPC_S_INVALID_ARG;
    *count = 0;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcInitFwImports(void *imports)
{
    TRACE("(%p)\n", imports);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcInitHttpImports(void *imports)
{
    TRACE("(%p)\n", imports);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcInitImports(void *imports)
{
    TRACE("(%p)\n", imports);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcInitNdrImports(void *imports)
{
    TRACE("(%p)\n", imports);
    return RPC_S_OK;
}

void RPC_ENTRY I_RpcLogEvent(unsigned char subject, unsigned char verb, void *subject_ptr,
        void *object_ptr, ULONG_PTR data, BOOL capture_stack, int additional_frames)
{
    TRACE("(%u, %u, %p, %p, %Ix, %d, %d)\n",
          subject, verb, subject_ptr, object_ptr, data, capture_stack, additional_frames);
}

RPC_STATUS RPC_ENTRY I_RpcMarshalBindingHandleAndInterfaceForNDF(RPC_BINDING_HANDLE binding,
        RPC_IF_HANDLE if_handle, void *a3, void *a4, void *a5, void *a6)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", binding, if_handle, a3, a4, a5, a6);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcMgmtEnableDedicatedThreadPool(void)
{
    TRACE("()\n");
    return RPC_S_OK;
}

BOOL RPC_ENTRY I_RpcMgmtQueryDedicatedThreadPool(void)
{
    TRACE("()\n");
    return FALSE;
}

RPC_STATUS RPC_ENTRY I_RpcNDRCGetWireRepresentation(void *context, void *wire_rep)
{
    TRACE("(%p, %p)\n", context, wire_rep);
    return RPC_S_CANNOT_SUPPORT;
}

void RPC_ENTRY I_RpcNDRSContextEmergencyCleanup(RPC_BINDING_HANDLE binding, void *context)
{
    TRACE("(%p, %p)\n", binding, context);
}

RPC_STATUS RPC_ENTRY I_RpcNsBindingSetEntryNameA(RPC_BINDING_HANDLE binding,
        unsigned long name_syntax, RPC_CSTR entry_name)
{
    TRACE("(%p, %lu, %s)\n", binding, name_syntax, debugstr_a((const char *)entry_name));
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcNsBindingSetEntryNameW(RPC_BINDING_HANDLE binding,
        unsigned long name_syntax, RPC_WSTR entry_name)
{
    TRACE("(%p, %lu, %s)\n", binding, name_syntax, debugstr_w(entry_name));
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcNsInterfaceExported(unsigned long entry_name_syntax,
        unsigned short *entry_name, RPC_SERVER_INTERFACE *server_if)
{
    TRACE("(%lu, %p, %p)\n", entry_name_syntax, entry_name, server_if);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcNsInterfaceUnexported(unsigned long entry_name_syntax,
        unsigned short *entry_name, RPC_SERVER_INTERFACE *server_if)
{
    TRACE("(%lu, %p, %p)\n", entry_name_syntax, entry_name, server_if);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcOpenClientProcess(RPC_BINDING_HANDLE binding, unsigned long desired_access,
        void **client_process)
{
    TRACE("(%p, %#lx, %p)\n", binding, desired_access, client_process);
    if (!client_process)
        return RPC_S_INVALID_ARG;
    *client_process = NULL;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY I_RpcOpenClientThread(RPC_BINDING_HANDLE binding, unsigned long desired_access,
        void **client_thread)
{
    TRACE("(%p, %#lx, %p)\n", binding, desired_access, client_thread);
    if (!client_thread)
        return RPC_S_INVALID_ARG;
    *client_thread = NULL;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY I_RpcParseSecurity(RPC_WSTR network_options,
        SECURITY_QUALITY_OF_SERVICE *qos)
{
    TRACE("(%s, %p)\n", debugstr_w(network_options), qos);
    if (!qos)
        return RPC_S_INVALID_ARG;
    memset(qos, 0, sizeof(*qos));
    qos->Length = sizeof(*qos);
    qos->ImpersonationLevel = SecurityImpersonation;
    return RPC_S_OK;
}

void RPC_ENTRY I_RpcRecordCalloutFailure(RPC_STATUS status, void *callout_state,
        unsigned short *dll_name)
{
    TRACE("(%ld, %p, %s)\n", status, callout_state, debugstr_w(dll_name));
}

RPC_STATUS RPC_ENTRY I_RpcSNCHOption(unsigned int option, unsigned char *option_val)
{
    TRACE("(%u, %p)\n", option, option_val);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerAllocateIpPort(unsigned long flags, unsigned short *port)
{
    TRACE("(%#lx, %p)\n", flags, port);
    if (!port)
        return RPC_S_INVALID_ARG;
    *port = 0;
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcServerCheckClientRestriction(RPC_BINDING_HANDLE binding)
{
    TRACE("(%p)\n", binding);
    return RPC_S_OK;
}

void RPC_ENTRY I_RpcServerDisableExceptionFilter(void)
{
    TRACE("()\n");
}

RPC_STATUS RPC_ENTRY I_RpcServerGetAssociationID(RPC_BINDING_HANDLE binding,
        unsigned long *assoc_id)
{
    TRACE("(%p, %p)\n", binding, assoc_id);
    if (!assoc_id)
        return RPC_S_INVALID_ARG;
    *assoc_id = 0;
    return RPC_S_OK;
}

void * RPC_ENTRY I_RpcServerInqAddressChangeFn(void)
{
    return g_addr_change_fn;
}

RPC_STATUS RPC_ENTRY I_RpcServerSetAddressChangeFn(void *fn)
{
    TRACE("(%p)\n", fn);
    InterlockedExchangePointer(&g_addr_change_fn, fn);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerInqLocalConnAddress(RPC_BINDING_HANDLE binding, void *buf,
        unsigned long *buf_size, unsigned long *addr_format)
{
    TRACE("(%p, %p, %p, %p)\n", binding, buf, buf_size, addr_format);
    if (buf_size) *buf_size = 0;
    if (addr_format) *addr_format = 0;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY I_RpcServerInqRemoteConnAddress(RPC_BINDING_HANDLE binding, void *buf,
        unsigned long *buf_size, unsigned long *addr_format)
{
    TRACE("(%p, %p, %p, %p)\n", binding, buf, buf_size, addr_format);
    if (buf_size) *buf_size = 0;
    if (addr_format) *addr_format = 0;
    return RPC_S_NO_CALL_ACTIVE;
}

RPC_STATUS RPC_ENTRY I_RpcServerInqTransportType(unsigned int *type)
{
    TRACE("(%p)\n", type);
    if (!type)
        return RPC_S_INVALID_ARG;
    *type = TRANSPORT_TYPE_LPC;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerIsClientDisconnected(RPC_BINDING_HANDLE binding,
        BOOL *disconnected)
{
    TRACE("(%p, %p)\n", binding, disconnected);
    if (!disconnected)
        return RPC_S_INVALID_ARG;
    *disconnected = FALSE;
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerRegisterForwardFunction(void *fn)
{
    TRACE("(%p)\n", fn);
    InterlockedExchangePointer(&g_forward_fn, fn);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerStartService(RPC_WSTR protseq, RPC_WSTR endpoint,
        RPC_IF_HANDLE if_spec)
{
    TRACE("(%s, %s, %p)\n", debugstr_w(protseq), debugstr_w(endpoint), if_spec);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerSubscribeForDisconnectNotification(RPC_BINDING_HANDLE binding,
        void *context)
{
    TRACE("(%p, %p)\n", binding, context);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerSubscribeForDisconnectNotification2(RPC_BINDING_HANDLE binding,
        void *context, UUID *subscription_id)
{
    TRACE("(%p, %p, %p)\n", binding, context, subscription_id);
    if (subscription_id)
        UuidCreate(subscription_id);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerUnsubscribeForDisconnectNotification(RPC_BINDING_HANDLE binding,
        UUID subscription_id)
{
    TRACE("(%p, %s)\n", binding, debugstr_guid(&subscription_id));
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerTurnOnOffKeepalives(RPC_BINDING_HANDLE binding, int turn_on,
        unsigned long keepalive_time, unsigned long keepalive_interval)
{
    TRACE("(%p, %d, %lu, %lu)\n", binding, turn_on, keepalive_time, keepalive_interval);
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcServerUseProtseq2A(RPC_CSTR net_addr, RPC_CSTR protseq,
        unsigned int max_calls, void *sd, void *policy)
{
    TRACE("(%s, %s, %u, %p, %p)\n", debugstr_a((const char *)net_addr),
          debugstr_a((const char *)protseq), max_calls, sd, policy);
    return RpcServerUseProtseqA(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY I_RpcServerUseProtseq2W(RPC_WSTR net_addr, RPC_WSTR protseq,
        unsigned int max_calls, void *sd, void *policy)
{
    TRACE("(%s, %s, %u, %p, %p)\n", debugstr_w(net_addr), debugstr_w(protseq), max_calls, sd, policy);
    return RpcServerUseProtseqW(protseq, max_calls, sd);
}

RPC_STATUS RPC_ENTRY I_RpcServerUseProtseqEp2A(RPC_CSTR net_addr, RPC_CSTR protseq,
        unsigned int max_calls, RPC_CSTR endpoint, void *sd, void *policy)
{
    TRACE("(%s, %s, %u, %s, %p, %p)\n", debugstr_a((const char *)net_addr),
          debugstr_a((const char *)protseq), max_calls, debugstr_a((const char *)endpoint), sd, policy);
    return RpcServerUseProtseqEpA(protseq, max_calls, endpoint, sd);
}

RPC_STATUS RPC_ENTRY I_RpcServerUseProtseqEp2W(RPC_WSTR net_addr, RPC_WSTR protseq,
        unsigned int max_calls, RPC_WSTR endpoint, void *sd, void *policy)
{
    TRACE("(%s, %s, %u, %s, %p, %p)\n", debugstr_w(net_addr), debugstr_w(protseq),
          max_calls, debugstr_w(endpoint), sd, policy);
    return RpcServerUseProtseqEpW(protseq, max_calls, endpoint, sd);
}

RPC_STATUS RPC_ENTRY I_RpcSessionStrictContextHandle(void)
{
    TRACE("()\n");
    return RPC_S_OK;
}

RPC_STATUS RPC_ENTRY I_RpcSetDCOMAppId(const GUID *app_id)
{
    TRACE("(%s)\n", debugstr_guid(app_id));
    return RPC_S_OK;
}

void RPC_ENTRY I_RpcSsDontSerializeContext(void)
{
    TRACE("()\n");
}

RPC_STATUS RPC_ENTRY I_RpcSystemFunction001(void *a1, void *a2, void *a3)
{
    TRACE("(%p, %p, %p)\n", a1, a2, a3);
    return RPC_S_OK;
}

void * RPC_ENTRY I_RpcTransConnectionAllocatePacket(void *conn, unsigned int size)
{
    return HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
}

void RPC_ENTRY I_RpcTransConnectionFreePacket(void *conn, void *packet)
{
    if (packet)
        HeapFree(GetProcessHeap(), 0, packet);
}

void * RPC_ENTRY I_RpcTransConnectionReallocPacket(void *conn, void *packet,
        unsigned int old_size, unsigned int new_size)
{
    return packet ? HeapReAlloc(GetProcessHeap(), 0, packet, new_size ? new_size : 1)
                  : HeapAlloc(GetProcessHeap(), 0, new_size ? new_size : 1);
}

RPC_STATUS RPC_ENTRY I_RpcTransDatagramAllocate(void *endpoint, void **buf,
        unsigned int *buf_len, void **address)
{
    TRACE("(%p, %p, %p, %p)\n", endpoint, buf, buf_len, address);
    return RPC_S_CANNOT_SUPPORT;
}

RPC_STATUS RPC_ENTRY I_RpcTransDatagramAllocate2(void *endpoint, void **buf,
        unsigned int *buf_len, void **address)
{
    TRACE("(%p, %p, %p, %p)\n", endpoint, buf, buf_len, address);
    return RPC_S_CANNOT_SUPPORT;
}

void RPC_ENTRY I_RpcTransDatagramFree(void *endpoint, void *buf)
{
    if (buf)
        HeapFree(GetProcessHeap(), 0, buf);
}

HANDLE RPC_ENTRY I_RpcTransGetThreadEvent(void)
{
    return NULL;
}

HANDLE RPC_ENTRY I_RpcTransGetThreadEventThreadOptional(void)
{
    return NULL;
}

int RPC_ENTRY I_RpcTransIoCancelled(void *conn, void *overlapped)
{
    TRACE("(%p, %p)\n", conn, overlapped);
    return 0;
}

void * RPC_ENTRY I_RpcTransServerNewConnection(void *address)
{
    TRACE("(%p)\n", address);
    return NULL;
}

RPC_STATUS RPC_ENTRY I_RpcTurnOnEEInfoPropagation(void)
{
    TRACE("()\n");
    return RPC_S_OK;
}

BOOL RPC_ENTRY I_RpcVerifierCorruptionExpected(void)
{
    return FALSE;
}
