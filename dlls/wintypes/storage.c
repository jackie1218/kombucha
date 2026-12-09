/*
 * Copyright 2022-2024 Zhiyi Zhang for CodeWeavers
 * Copyright 2025 Jactry Zeng for CodeWeavers
 * Copyright 2026 Conor McCarthy for CodeWeavers
 * Copyright 2026 Wine Contributors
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

#include <string.h>
#include "private.h"
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintypes);

static inline UINT16 swap_u16(UINT16 v)
{
    return (UINT16)((v >> 8) | (v << 8));
}

static inline UINT32 swap_u32(UINT32 v)
{
    return ((v & 0x000000ffu) << 24)
         | ((v & 0x0000ff00u) << 8)
         | ((v & 0x00ff0000u) >> 8)
         | ((v & 0xff000000u) >> 24);
}

static inline UINT64 swap_u64(UINT64 v)
{
    return ((UINT64)swap_u32((UINT32)(v & 0xffffffffu)) << 32)
         | (UINT64)swap_u32((UINT32)(v >> 32));
}

static inline GUID swap_guid_fields(GUID g)
{
    GUID out;
    unsigned int i;

    out.Data1 = swap_u32(g.Data1);
    out.Data2 = swap_u16(g.Data2);
    out.Data3 = swap_u16(g.Data3);
    for (i = 0; i < 8; i++)
        out.Data4[i] = g.Data4[7 - i];
    return out;
}

/* Synchronous wrapper for async operations returned by IOutputStream async methods.
 * The IAsyncInfo object is queried from the inner operation. */

#define DEFINE_IASYNCOPERATION(iface_type, cs_type_str, impl_type, result_type,                                   \
        handler_iface_type, inner_op_iface_type, outer_handler_iface_type)                                        \
struct impl_type                                                                                                  \
{                                                                                                                 \
    iface_type iface_type##_iface;                                                                                \
    handler_iface_type handler_iface_type##_iface;                                                                \
    IAsyncInfo *async_inner;                                                                                      \
    LONG refcount;                                                                                                \
    struct data_writer *data_writer;                                                                              \
    outer_handler_iface_type *outer_handler;                                                                      \
    AsyncStatus status;                                                                                           \
    result_type result;                                                                                           \
};                                                                                                                \
                                                                                                                  \
static inline struct impl_type *impl_from_##handler_iface_type(handler_iface_type *iface)                         \
{                                                                                                                 \
    return CONTAINING_RECORD(iface, struct impl_type, handler_iface_type##_iface);                                \
}                                                                                                                 \
                                                                                                                  \
static HRESULT WINAPI impl_type##_handler_QueryInterface(handler_iface_type *iface, REFIID iid, void **out)       \
{                                                                                                                 \
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IAgileObject) ||                                 \
        IsEqualGUID(iid, &IID_##handler_iface_type))                                                              \
    {                                                                                                             \
        IUnknown_AddRef(iface);                                                                                   \
        *out = iface;                                                                                             \
        return S_OK;                                                                                              \
    }                                                                                                             \
                                                                                                                  \
    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));                                   \
    *out = NULL;                                                                                                  \
    return E_NOINTERFACE;                                                                                         \
}                                                                                                                 \
                                                                                                                  \
static ULONG WINAPI impl_type##_handler_AddRef(handler_iface_type *iface)                                         \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##handler_iface_type(iface);                                               \
    return iface_type##_AddRef(&impl->iface_type##_iface);                                                        \
}                                                                                                                 \
                                                                                                                  \
static ULONG WINAPI impl_type##_handler_Release(handler_iface_type *iface)                                        \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##handler_iface_type(iface);                                               \
    return iface_type##_Release(&impl->iface_type##_iface);                                                       \
}                                                                                                                 \
                                                                                                                  \
static HRESULT impl_type##_handle_completion(struct impl_type *impl)                                              \
{                                                                                                                 \
    if (impl->status && impl->outer_handler)                                                                      \
        return outer_handler_iface_type##_Invoke(impl->outer_handler, &impl->iface_type##_iface, impl->status);   \
    return S_OK;                                                                                                  \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_handler_Invoke(handler_iface_type *iface,                                       \
        inner_op_iface_type *operation, AsyncStatus status)                                                       \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##handler_iface_type(iface);                                               \
    HRESULT hr;                                                                                                   \
    if (!status) return S_OK;                                                                                     \
    if (status == Completed && FAILED(hr = inner_op_iface_type##_GetResults(operation, &impl->result)))           \
        status = Error;                                                                                           \
    impl->status = status;                                                                                        \
    data_writer_async_complete(impl->data_writer);                                                                \
    return impl_type##_handle_completion(impl);                                                                   \
}                                                                                                                 \
                                                                                                                  \
static handler_iface_type##Vtbl impl_type##_handler_vtbl =                                                        \
{                                                                                                                 \
    impl_type##_handler_QueryInterface,                                                                           \
    impl_type##_handler_AddRef,                                                                                   \
    impl_type##_handler_Release,                                                                                  \
    impl_type##_handler_Invoke,                                                                                   \
};                                                                                                                \
                                                                                                                  \
static inline struct impl_type *impl_from_##iface_type(iface_type *iface)                                         \
{                                                                                                                 \
    return CONTAINING_RECORD(iface, struct impl_type, iface_type##_iface);                                        \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_QueryInterface(iface_type *iface, REFIID iid, void **out)                       \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##iface_type(iface);                                                       \
                                                                                                                  \
    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);                                         \
                                                                                                                  \
    if (IsEqualGUID(iid, &IID_IUnknown) ||                                                                        \
        IsEqualGUID(iid, &IID_IInspectable) ||                                                                    \
        IsEqualGUID(iid, &IID_IAgileObject) ||                                                                    \
        IsEqualGUID(iid, &IID_##iface_type))                                                                      \
    {                                                                                                             \
        iface_type##_AddRef((*out = &impl->iface_type##_iface));                                                  \
        return S_OK;                                                                                              \
    }                                                                                                             \
                                                                                                                  \
    if (IsEqualGUID(iid, &IID_IAsyncInfo))                                                                        \
    {                                                                                                             \
        IAsyncInfo_AddRef(*out = impl->async_inner);                                                              \
        return S_OK;                                                                                              \
    }                                                                                                             \
                                                                                                                  \
    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));                                   \
    *out = NULL;                                                                                                  \
    return E_NOINTERFACE;                                                                                         \
}                                                                                                                 \
static ULONG WINAPI impl_type##_AddRef(iface_type *iface)                                                         \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##iface_type(iface);                                                       \
    ULONG ref = InterlockedIncrement(&impl->refcount);                                                            \
    TRACE("iface %p, ref %lu.\n", iface, ref);                                                                    \
    return ref;                                                                                                   \
}                                                                                                                 \
static ULONG WINAPI impl_type##_Release(iface_type *iface)                                                        \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##iface_type(iface);                                                       \
    ULONG ref = InterlockedDecrement(&impl->refcount);                                                            \
    TRACE("iface %p, ref %lu.\n", iface, ref);                                                                    \
                                                                                                                  \
    if (!ref)                                                                                                     \
    {                                                                                                             \
        IDataWriter_Release(&impl->data_writer->IDataWriter_iface);                                               \
        IAsyncInfo_Release(impl->async_inner);                                                                    \
        if (impl->outer_handler)                                                                                  \
            outer_handler_iface_type##_Release(impl->outer_handler);                                              \
        free(impl);                                                                                               \
    }                                                                                                             \
                                                                                                                  \
    return ref;                                                                                                   \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_GetIids(iface_type *iface, ULONG *iid_count, IID **iids)                        \
{                                                                                                                 \
    if (!iid_count || !iids) return E_POINTER;                                                                    \
    *iid_count = 0;                                                                                               \
    *iids = NULL;                                                                                                 \
    return S_OK;                                                                                                  \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_GetRuntimeClassName(iface_type *iface, HSTRING *class_name)                     \
{                                                                                                                 \
    return WindowsCreateString(L"Windows.Foundation.IAsyncOperation`1<"cs_type_str">",                            \
                                ARRAY_SIZE(L"Windows.Foundation.IAsyncOperation`1<"cs_type_str">") - 1,           \
                                class_name);                                                                      \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_GetTrustLevel(iface_type *iface, TrustLevel *trust_level)                       \
{                                                                                                                 \
    if (!trust_level) return E_POINTER;                                                                           \
    *trust_level = BaseTrust;                                                                                     \
    return S_OK;                                                                                                  \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_put_Completed(iface_type *iface, outer_handler_iface_type *handler)             \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##iface_type(iface);                                                       \
    TRACE("iface %p, handler %p.\n", iface, handler);                                                             \
    if (impl->outer_handler)                                                                                      \
        outer_handler_iface_type##_Release(impl->outer_handler);                                                  \
    impl->outer_handler = handler;                                                                                \
    if (impl->outer_handler)                                                                                      \
        outer_handler_iface_type##_AddRef(impl->outer_handler);                                                   \
    return impl_type##_handle_completion(impl);                                                                   \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_get_Completed(iface_type *iface, outer_handler_iface_type **handler)            \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##iface_type(iface);                                                       \
    TRACE("iface %p, handler %p.\n", iface, handler);                                                             \
    if (!handler) return E_POINTER;                                                                               \
    if ((*handler = impl->outer_handler))                                                                         \
        outer_handler_iface_type##_AddRef(*handler);                                                              \
    return S_OK;                                                                                                  \
}                                                                                                                 \
static HRESULT WINAPI impl_type##_GetResults(iface_type *iface, result_type *results)                             \
{                                                                                                                 \
    struct impl_type *impl = impl_from_##iface_type(iface);                                                       \
                                                                                                                  \
    TRACE("iface %p, results %p.\n", iface, results);                                                             \
                                                                                                                  \
    if (!results) return E_POINTER;                                                                               \
    if (impl->status != Completed)                                                                                \
        return E_ILLEGAL_METHOD_CALL;                                                                             \
                                                                                                                  \
    *results = impl->result;                                                                                      \
    return S_OK;                                                                                                  \
}                                                                                                                 \
static const struct iface_type##Vtbl impl_type##_vtbl =                                                           \
{                                                                                                                 \
    /* IUnknown methods */                                                                                        \
    impl_type##_QueryInterface,                                                                                   \
    impl_type##_AddRef,                                                                                           \
    impl_type##_Release,                                                                                          \
    /* IInspectable methods */                                                                                    \
    impl_type##_GetIids,                                                                                          \
    impl_type##_GetRuntimeClassName,                                                                              \
    impl_type##_GetTrustLevel,                                                                                    \
    /* IAsyncOperation<iface_type> */                                                                             \
    impl_type##_put_Completed,                                                                                    \
    impl_type##_get_Completed,                                                                                    \
    impl_type##_GetResults,                                                                                       \
};                                                                                                                \
static HRESULT async_operation_##result_type##_create(struct data_writer *data_writer,                            \
        inner_op_iface_type *inner_op, iface_type **out)                                                          \
{                                                                                                                 \
    struct impl_type *impl;                                                                                       \
    HRESULT hr;                                                                                                   \
                                                                                                                  \
    *out = NULL;                                                                                                  \
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;                                                 \
                                                                                                                  \
    impl->iface_type##_iface.lpVtbl = &impl_type##_vtbl;                                                          \
    impl->handler_iface_type##_iface.lpVtbl = &impl_type##_handler_vtbl;                                          \
    impl->data_writer = data_writer;                                                                              \
    impl->refcount = 1;                                                                                           \
                                                                                                                  \
    if (FAILED(hr = inner_op_iface_type##_QueryInterface(inner_op, &IID_IAsyncInfo, (void **)&impl->async_inner)) \
            || FAILED(hr = inner_op_iface_type##_put_Completed(inner_op, &impl->handler_iface_type##_iface)))     \
    {                                                                                                             \
        if (impl->async_inner)                                                                                    \
            IAsyncInfo_Release(impl->async_inner);                                                                \
        free(impl);                                                                                               \
        return hr;                                                                                                \
    }                                                                                                             \
                                                                                                                  \
    IDataWriter_AddRef(&data_writer->IDataWriter_iface);                                                          \
                                                                                                                  \
    *out = &impl->iface_type##_iface;                                                                             \
    TRACE("created IAsyncOperation %p\n", *out);                                                                  \
    return S_OK;                                                                                                  \
}

static HRESULT buffer_create(UINT32 capacity, IBuffer **out)
{
    return buffer_create_with_capacity(capacity, out);
}

struct data_writer
{
    IDataWriter IDataWriter_iface;
    IClosable IClosable_iface;
    LONG ref;

    IOutputStream *stream;
    IBuffer *buffer;
    byte *data;
    ByteOrder byte_order;
    UnicodeEncoding unicode_encoding;
    BOOL storing;
    BOOL closed;
};

static HRESULT data_writer_async_complete(struct data_writer *impl);

DEFINE_IASYNCOPERATION(IAsyncOperation_UINT32, "UInt32", async_uint32, UINT32, \
        IAsyncOperationWithProgressCompletedHandler_UINT32_UINT32, \
        IAsyncOperationWithProgress_UINT32_UINT32, \
        IAsyncOperationCompletedHandler_UINT32)

static HRESULT data_writer_init_buffer(struct data_writer *impl, UINT32 extra_capacity)
{
    /* Native capacity starts at 0x88 */
    UINT32 new_capacity, capacity = max(extra_capacity, 0x88u), pos = 0;
    IBufferByteAccess *access;
    IBuffer *buffer;
    HRESULT hr;
    byte *data;

    if (impl->buffer)
    {
        IBuffer_get_Capacity(impl->buffer, &capacity);
        IBuffer_get_Length(impl->buffer, &pos);

        new_capacity = pos + extra_capacity;
        if (new_capacity < pos || new_capacity < extra_capacity || new_capacity > 0x7fffffffu)
            return E_OUTOFMEMORY;
        if (new_capacity <= capacity)
            return S_OK;

        /* If allocation size grows by 50%, the sixth allocation can fit in freed
         * memory of the first four if they were contiguous. This matches native. */
        {
            UINT32 grown = (capacity <= 0x7fffffffu - capacity / 2u) ? (capacity + capacity / 2u) : 0x7fffffffu;
            capacity = max(new_capacity, grown);
        }
    }

    if (FAILED(hr = buffer_create(capacity, &buffer)))
        return hr;

    IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access);
    IBufferByteAccess_Buffer(access, &data);
    IBufferByteAccess_Release(access);

    if (impl->buffer)
    {
        memcpy(data, impl->data, pos);
        IBuffer_put_Length(buffer, pos);
        IBuffer_Release(impl->buffer);
    }

    impl->buffer = buffer;
    impl->data = data;

    return S_OK;
}

static HRESULT data_writer_append(struct data_writer *impl, const void *src, UINT32 size)
{
    UINT32 pos = 0;
    HRESULT hr;

    if (impl->closed)
        return RO_E_CLOSED;
    if (!size)
        return S_OK;
    if (FAILED(hr = data_writer_init_buffer(impl, size)))
        return hr;

    IBuffer_get_Length(impl->buffer, &pos);
    memcpy(&impl->data[pos], src, size);
    IBuffer_put_Length(impl->buffer, pos + size);
    return S_OK;
}

static void data_writer_close_internal(struct data_writer *impl)
{
    if (impl->stream)
    {
        IClosable *closable;
        HRESULT hr;

        if (SUCCEEDED(hr = IOutputStream_QueryInterface(impl->stream, &IID_IClosable, (void **)&closable)))
        {
            hr = IClosable_Close(closable);
            IClosable_Release(closable);
        }

        if (FAILED(hr))
            WARN("Failed to close stream, hr %#lx.\n", hr);

        IOutputStream_Release(impl->stream);
        impl->stream = NULL;
    }
    if (impl->buffer)
    {
        IBuffer_Release(impl->buffer);
        impl->buffer = NULL;
        impl->data = NULL;
    }
    impl->closed = TRUE;
}

static struct data_writer *impl_from_IDataWriter(IDataWriter *iface)
{
    return CONTAINING_RECORD(iface, struct data_writer, IDataWriter_iface);
}

static HRESULT WINAPI data_writer_QueryInterface(IDataWriter *iface, REFIID iid, void **out)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IDataWriter))
    {
        *out = iface;
        IDataWriter_AddRef(iface);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
        IDataWriter_AddRef(iface);
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI data_writer_AddRef(IDataWriter *iface)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG WINAPI data_writer_Release(IDataWriter *iface)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    TRACE("iface %p, ref %lu.\n", iface, ref);

    if (!ref)
    {
        data_writer_close_internal(impl);
        free(impl);
    }

    return ref;
}

static HRESULT WINAPI data_writer_GetIids(IDataWriter *iface, ULONG *iid_count, IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IDataWriter;
    out[1] = IID_IClosable;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI data_writer_GetRuntimeClassName(IDataWriter *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataWriter";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI data_writer_GetTrustLevel(IDataWriter *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI data_writer_get_UnstoredBufferLength(IDataWriter *iface, UINT32 *value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    if (!value) return E_POINTER;
    *value = 0;
    if (impl->closed) return RO_E_CLOSED;
    if (!impl->buffer) return S_OK;
    return IBuffer_get_Length(impl->buffer, value);
}

static HRESULT WINAPI data_writer_get_UnicodeEncoding(IDataWriter *iface, UnicodeEncoding *value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    if (!value) return E_POINTER;
    *value = impl->unicode_encoding;
    return S_OK;
}

static HRESULT WINAPI data_writer_put_UnicodeEncoding(IDataWriter *iface, UnicodeEncoding value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, value %u.\n", iface, value);

    impl->unicode_encoding = value;
    return S_OK;
}

static HRESULT WINAPI data_writer_get_ByteOrder(IDataWriter *iface, ByteOrder *value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, value %p.\n", iface, value);

    if (!value) return E_POINTER;
    *value = impl->byte_order;
    return S_OK;
}

static HRESULT WINAPI data_writer_put_ByteOrder(IDataWriter *iface, ByteOrder value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, value %u.\n", iface, value);

    impl->byte_order = value;
    return S_OK;
}

static HRESULT WINAPI data_writer_WriteByte(IDataWriter *iface, BYTE value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    TRACE("iface %p, value %u.\n", iface, value);
    return data_writer_append(impl, &value, sizeof(value));
}

static HRESULT WINAPI data_writer_WriteBytes(IDataWriter *iface, UINT32 value_size, BYTE *value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, value_size %u, value %p.\n", iface, value_size, value);

    if (value_size && !value) return E_POINTER;
    return data_writer_append(impl, value, value_size);
}

static HRESULT WINAPI data_writer_WriteBuffer(IDataWriter *iface, IBuffer *buffer)
{
    UINT32 length = 0;
    HRESULT hr;

    TRACE("iface %p, buffer %p.\n", iface, buffer);

    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = IBuffer_get_Length(buffer, &length))) return hr;
    return IDataWriter_WriteBufferRange(iface, buffer, 0, length);
}

static HRESULT WINAPI data_writer_WriteBufferRange(IDataWriter *iface, IBuffer *buffer, UINT32 start, UINT32 count)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    IBufferByteAccess *access = NULL;
    UINT32 capacity = 0;
    BYTE *src = NULL;
    HRESULT hr;

    TRACE("iface %p, buffer %p, start %u, count %u.\n", iface, buffer, start, count);

    if (impl->closed) return RO_E_CLOSED;
    if (!buffer) return E_INVALIDARG;
    if (FAILED(hr = IBuffer_get_Capacity(buffer, &capacity))) return hr;
    if (start > capacity || count > capacity - start) return E_INVALIDARG;
    if (!count) return S_OK;

    if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access)))
        return hr;
    hr = IBufferByteAccess_Buffer(access, &src);
    IBufferByteAccess_Release(access);
    if (FAILED(hr)) return hr;
    if (!src) return E_UNEXPECTED;

    return data_writer_append(impl, src + start, count);
}

static HRESULT WINAPI data_writer_WriteBoolean(IDataWriter *iface, boolean value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    BYTE b = value ? 1 : 0;
    TRACE("iface %p, value %u.\n", iface, value);
    return data_writer_append(impl, &b, sizeof(b));
}

static HRESULT WINAPI data_writer_WriteGuid(IDataWriter *iface, GUID value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    GUID out;

    TRACE("iface %p, value %s.\n", iface, debugstr_guid(&value));

    out = (impl->byte_order == ByteOrder_BigEndian) ? swap_guid_fields(value) : value;
    return data_writer_append(impl, &out, sizeof(out));
}

static HRESULT WINAPI data_writer_WriteInt16(IDataWriter *iface, INT16 value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT16 v = (UINT16)value;
    TRACE("iface %p, value %d.\n", iface, value);
    if (impl->byte_order == ByteOrder_BigEndian) v = swap_u16(v);
    return data_writer_append(impl, &v, sizeof(v));
}

static HRESULT WINAPI data_writer_WriteInt32(IDataWriter *iface, INT32 value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT32 v = (UINT32)value;
    TRACE("iface %p, value %d.\n", iface, value);
    if (impl->byte_order == ByteOrder_BigEndian) v = swap_u32(v);
    return data_writer_append(impl, &v, sizeof(v));
}

static HRESULT WINAPI data_writer_WriteInt64(IDataWriter *iface, INT64 value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT64 v = (UINT64)value;
    TRACE("iface %p, value %I64d.\n", iface, value);
    if (impl->byte_order == ByteOrder_BigEndian) v = swap_u64(v);
    return data_writer_append(impl, &v, sizeof(v));
}

static HRESULT WINAPI data_writer_WriteUInt16(IDataWriter *iface, UINT16 value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    TRACE("iface %p, value %u.\n", iface, value);
    if (impl->byte_order == ByteOrder_BigEndian) value = swap_u16(value);
    return data_writer_append(impl, &value, sizeof(value));
}

static HRESULT WINAPI data_writer_WriteUInt32(IDataWriter *iface, UINT32 value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    TRACE("iface %p, value %u.\n", iface, value);
    if (impl->byte_order == ByteOrder_BigEndian) value = swap_u32(value);
    return data_writer_append(impl, &value, sizeof(value));
}

static HRESULT WINAPI data_writer_WriteUInt64(IDataWriter *iface, UINT64 value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    TRACE("iface %p, value %I64u.\n", iface, value);
    if (impl->byte_order == ByteOrder_BigEndian) value = swap_u64(value);
    return data_writer_append(impl, &value, sizeof(value));
}

static HRESULT WINAPI data_writer_WriteSingle(IDataWriter *iface, FLOAT value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT32 raw;
    TRACE("iface %p, value %.7f.\n", iface, value);
    memcpy(&raw, &value, sizeof(raw));
    if (impl->byte_order == ByteOrder_BigEndian) raw = swap_u32(raw);
    return data_writer_append(impl, &raw, sizeof(raw));
}

static HRESULT WINAPI data_writer_WriteDouble(IDataWriter *iface, DOUBLE value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT64 raw;
    TRACE("iface %p, value %.15f.\n", iface, value);
    memcpy(&raw, &value, sizeof(raw));
    if (impl->byte_order == ByteOrder_BigEndian) raw = swap_u64(raw);
    return data_writer_append(impl, &raw, sizeof(raw));
}

static HRESULT WINAPI data_writer_WriteDateTime(IDataWriter *iface, DateTime value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT64 v = (UINT64)value.UniversalTime;
    TRACE("iface %p, value %I64d.\n", iface, value.UniversalTime);
    if (impl->byte_order == ByteOrder_BigEndian) v = swap_u64(v);
    return data_writer_append(impl, &v, sizeof(v));
}

static HRESULT WINAPI data_writer_WriteTimeSpan(IDataWriter *iface, TimeSpan value)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    UINT64 v = (UINT64)value.Duration;
    TRACE("iface %p, value %I64d.\n", iface, value.Duration);
    if (impl->byte_order == ByteOrder_BigEndian) v = swap_u64(v);
    return data_writer_append(impl, &v, sizeof(v));
}

static HRESULT WINAPI data_writer_WriteString(IDataWriter *iface, HSTRING value, UINT32 *code_unit_count)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    const WCHAR *wstr;
    UINT32 wlen = 0;
    HRESULT hr;

    TRACE("iface %p, value %s, code_unit_count %p.\n", iface, debugstr_hstring(value), code_unit_count);

    if (!code_unit_count) return E_POINTER;
    *code_unit_count = 0;
    if (impl->closed) return RO_E_CLOSED;

    wstr = WindowsGetStringRawBuffer(value, &wlen);
    if (!wlen) return S_OK;

    switch (impl->unicode_encoding)
    {
    case UnicodeEncoding_Utf8:
    {
        int utf8_len;
        char *buf;

        if (wlen > (UINT32)INT_MAX) return E_OUTOFMEMORY;
        utf8_len = WideCharToMultiByte(CP_UTF8, 0, wstr, (int)wlen, NULL, 0, NULL, NULL);
        if (utf8_len <= 0)
            return HRESULT_FROM_WIN32(GetLastError());
        if (!(buf = malloc(utf8_len)))
            return E_OUTOFMEMORY;
        WideCharToMultiByte(CP_UTF8, 0, wstr, (int)wlen, buf, utf8_len, NULL, NULL);
        hr = data_writer_append(impl, buf, (UINT32)utf8_len);
        free(buf);
        if (SUCCEEDED(hr))
            *code_unit_count = (UINT32)utf8_len;
        return hr;
    }
    case UnicodeEncoding_Utf16LE:
        if (wlen > 0xffffffffu / sizeof(WCHAR)) return E_OUTOFMEMORY;
        hr = data_writer_append(impl, wstr, wlen * sizeof(WCHAR));
        if (SUCCEEDED(hr))
            *code_unit_count = wlen;
        return hr;
    case UnicodeEncoding_Utf16BE:
    {
        UINT16 *buf;
        UINT32 i;

        if (wlen > 0xffffffffu / sizeof(UINT16)) return E_OUTOFMEMORY;
        if (!(buf = malloc((size_t)wlen * sizeof(UINT16))))
            return E_OUTOFMEMORY;
        for (i = 0; i < wlen; i++)
            buf[i] = swap_u16(wstr[i]);
        hr = data_writer_append(impl, buf, wlen * sizeof(UINT16));
        free(buf);
        if (SUCCEEDED(hr))
            *code_unit_count = wlen;
        return hr;
    }
    default:
        return E_UNEXPECTED;
    }
}

static HRESULT WINAPI data_writer_MeasureString(IDataWriter *iface, HSTRING value, UINT32 *code_unit_count)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    const WCHAR *wstr;
    UINT32 wlen = 0;

    TRACE("iface %p, value %s, code_unit_count %p.\n", iface, debugstr_hstring(value), code_unit_count);

    if (!code_unit_count) return E_POINTER;
    *code_unit_count = 0;
    if (impl->closed) return RO_E_CLOSED;

    wstr = WindowsGetStringRawBuffer(value, &wlen);
    if (!wlen) return S_OK;

    switch (impl->unicode_encoding)
    {
    case UnicodeEncoding_Utf8:
    {
        int utf8_len;

        if (wlen > (UINT32)INT_MAX) return E_OUTOFMEMORY;
        utf8_len = WideCharToMultiByte(CP_UTF8, 0, wstr, (int)wlen, NULL, 0, NULL, NULL);
        if (utf8_len <= 0)
            return HRESULT_FROM_WIN32(GetLastError());
        *code_unit_count = (UINT32)utf8_len;
        return S_OK;
    }
    case UnicodeEncoding_Utf16LE:
    case UnicodeEncoding_Utf16BE:
        *code_unit_count = wlen;
        return S_OK;
    default:
        return E_UNEXPECTED;
    }
}

static HRESULT data_writer_async_complete(struct data_writer *impl)
{
    impl->storing = FALSE;
    return S_OK;
}

static HRESULT WINAPI data_writer_StoreAsync(IDataWriter *iface, IAsyncOperation_UINT32 **operation)
{
    IAsyncOperationWithProgress_UINT32_UINT32 *inner_operation;
    struct data_writer *impl = impl_from_IDataWriter(iface);
    HRESULT hr;

    TRACE("iface %p, operation %p.\n", iface, operation);

    if (!operation) return E_POINTER;
    *operation = NULL;

    if (impl->closed)
        return RO_E_CLOSED;

    if (!impl->stream)
        return HRESULT_FROM_WIN32(ERROR_INVALID_OPERATION);

    if (FAILED(hr = IOutputStream_WriteAsync(impl->stream, impl->buffer, &inner_operation)))
        return hr;
    IBuffer_Release(impl->buffer);
    impl->buffer = NULL;
    impl->data = NULL;
    impl->storing = TRUE;

    hr = async_operation_UINT32_create(impl, inner_operation, operation);
    IAsyncOperationWithProgress_UINT32_UINT32_Release(inner_operation);

    if (SUCCEEDED(hr))
        hr = data_writer_init_buffer(impl, 0);

    return hr;
}

static HRESULT WINAPI data_writer_FlushAsync(IDataWriter *iface, IAsyncOperation_boolean **operation)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, operation %p.\n", iface, operation);

    if (!operation) return E_POINTER;
    *operation = NULL;

    if (impl->closed)
        return RO_E_CLOSED;

    if (!impl->stream)
        return HRESULT_FROM_WIN32(ERROR_INVALID_OPERATION);

    return IOutputStream_FlushAsync(impl->stream, operation);
}

static HRESULT WINAPI data_writer_DetachBuffer(IDataWriter *iface, IBuffer **buffer)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);
    IBuffer *fresh_buf = NULL;
    IBufferByteAccess *access = NULL;
    byte *fresh_data = NULL;
    HRESULT hr;

    TRACE("iface %p, buffer %p.\n", iface, buffer);

    if (!buffer) return E_POINTER;
    *buffer = NULL;
    if (impl->closed) return RO_E_CLOSED;

    if (FAILED(hr = buffer_create(0x88, &fresh_buf)))
        return hr;
    if (FAILED(hr = IBuffer_QueryInterface(fresh_buf, &IID_IBufferByteAccess, (void **)&access)))
    {
        IBuffer_Release(fresh_buf);
        return hr;
    }
    hr = IBufferByteAccess_Buffer(access, &fresh_data);
    IBufferByteAccess_Release(access);
    if (FAILED(hr))
    {
        IBuffer_Release(fresh_buf);
        return hr;
    }

    *buffer = impl->buffer;
    impl->buffer = fresh_buf;
    impl->data = fresh_data;
    return S_OK;
}

static HRESULT WINAPI data_writer_DetachStream(IDataWriter *iface, IOutputStream **output_stream)
{
    struct data_writer *impl = impl_from_IDataWriter(iface);

    TRACE("iface %p, output_stream %p.\n", iface, output_stream);

    if (!output_stream) return E_POINTER;
    *output_stream = NULL;

    if (impl->closed)
        return RO_E_CLOSED;

    if (impl->storing)
        return HRESULT_FROM_WIN32(ERROR_INVALID_OPERATION);

    *output_stream = impl->stream;
    impl->stream = NULL;
    return S_OK;
}

static const struct IDataWriterVtbl data_writer_vtbl =
{
    /* IUnknown methods */
    data_writer_QueryInterface,
    data_writer_AddRef,
    data_writer_Release,
    /* IInspectable methods */
    data_writer_GetIids,
    data_writer_GetRuntimeClassName,
    data_writer_GetTrustLevel,
    /* IDataWriter */
    data_writer_get_UnstoredBufferLength,
    data_writer_get_UnicodeEncoding,
    data_writer_put_UnicodeEncoding,
    data_writer_get_ByteOrder,
    data_writer_put_ByteOrder,
    data_writer_WriteByte,
    data_writer_WriteBytes,
    data_writer_WriteBuffer,
    data_writer_WriteBufferRange,
    data_writer_WriteBoolean,
    data_writer_WriteGuid,
    data_writer_WriteInt16,
    data_writer_WriteInt32,
    data_writer_WriteInt64,
    data_writer_WriteUInt16,
    data_writer_WriteUInt32,
    data_writer_WriteUInt64,
    data_writer_WriteSingle,
    data_writer_WriteDouble,
    data_writer_WriteDateTime,
    data_writer_WriteTimeSpan,
    data_writer_WriteString,
    data_writer_MeasureString,
    data_writer_StoreAsync,
    data_writer_FlushAsync,
    data_writer_DetachBuffer,
    data_writer_DetachStream,
};

DEFINE_IINSPECTABLE(data_writer_closable, IClosable, struct data_writer, IDataWriter_iface)

static HRESULT WINAPI data_writer_closable_Close(IClosable *iface)
{
    struct data_writer *impl = impl_from_IClosable(iface);
    TRACE("iface %p.\n", iface);
    data_writer_close_internal(impl);
    return S_OK;
}

static const struct IClosableVtbl data_writer_closable_vtbl =
{
    data_writer_closable_QueryInterface,
    data_writer_closable_AddRef,
    data_writer_closable_Release,
    data_writer_closable_GetIids,
    data_writer_closable_GetRuntimeClassName,
    data_writer_closable_GetTrustLevel,
    data_writer_closable_Close,
};

static HRESULT data_writer_create(IOutputStream *output_stream, IDataWriter **out)
{
    struct data_writer *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IDataWriter_iface.lpVtbl = &data_writer_vtbl;
    impl->IClosable_iface.lpVtbl = &data_writer_closable_vtbl;
    impl->stream = output_stream;
    impl->byte_order = ByteOrder_BigEndian;
    impl->unicode_encoding = UnicodeEncoding_Utf8;
    impl->ref = 1;

    if (FAILED(hr = data_writer_init_buffer(impl, 0)))
    {
        free(impl);
        return hr;
    }

    if (output_stream)
        IOutputStream_AddRef(output_stream);

    *out = &impl->IDataWriter_iface;
    return S_OK;
}

struct data_writer_factory
{
    IActivationFactory IActivationFactory_iface;
    IDataWriterFactory IDataWriterFactory_iface;
    LONG ref;
};

static inline struct data_writer_factory *impl_data_writer_factory_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct data_writer_factory, IActivationFactory_iface);
}

static inline struct data_writer_factory *impl_data_writer_factory_from_IDataWriterFactory(IDataWriterFactory *iface)
{
    return CONTAINING_RECORD(iface, struct data_writer_factory, IDataWriterFactory_iface);
}

static HRESULT STDMETHODCALLTYPE data_writer_activation_factory_QueryInterface(IActivationFactory *iface, REFIID iid,
        void **out)
{
    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IDataWriterFactory))
    {
        struct data_writer_factory *impl = impl_data_writer_factory_from_IActivationFactory(iface);
        IDataWriterFactory_AddRef(&impl->IDataWriterFactory_iface);
        *out = &impl->IDataWriterFactory_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE data_writer_activation_factory_AddRef(IActivationFactory *iface)
{
    struct data_writer_factory *impl = impl_data_writer_factory_from_IActivationFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE data_writer_activation_factory_Release(IActivationFactory *iface)
{
    struct data_writer_factory *impl = impl_data_writer_factory_from_IActivationFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT STDMETHODCALLTYPE data_writer_activation_factory_GetIids(IActivationFactory *iface, ULONG *iid_count,
        IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE data_writer_activation_factory_GetRuntimeClassName(IActivationFactory *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataWriter";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE data_writer_activation_factory_GetTrustLevel(IActivationFactory *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE data_writer_activation_factory_ActivateInstance(IActivationFactory *iface,
        IInspectable **instance)
{
    IDataWriter *data_writer;
    HRESULT hr;

    TRACE("iface %p, instance %p.\n", iface, instance);

    if (FAILED(hr = data_writer_create(NULL, &data_writer)))
        return hr;

    hr = IDataWriter_QueryInterface(data_writer, &IID_IInspectable, (void **)instance);
    IDataWriter_Release(data_writer);

    return hr;
}

static const struct IActivationFactoryVtbl data_writer_activation_factory_vtbl =
{
    data_writer_activation_factory_QueryInterface,
    data_writer_activation_factory_AddRef,
    data_writer_activation_factory_Release,
    /* IInspectable methods */
    data_writer_activation_factory_GetIids,
    data_writer_activation_factory_GetRuntimeClassName,
    data_writer_activation_factory_GetTrustLevel,
    /* IActivationFactory methods */
    data_writer_activation_factory_ActivateInstance,
};

static HRESULT STDMETHODCALLTYPE data_writer_factory_QueryInterface(IDataWriterFactory *iface, REFIID iid, void **out)
{
    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IDataWriterFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }

    if (IsEqualGUID(iid, &IID_IActivationFactory))
    {
        struct data_writer_factory *impl = impl_data_writer_factory_from_IDataWriterFactory(iface);
        IActivationFactory_AddRef(&impl->IActivationFactory_iface);
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE data_writer_factory_AddRef(IDataWriterFactory *iface)
{
    struct data_writer_factory *impl = impl_data_writer_factory_from_IDataWriterFactory(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static ULONG STDMETHODCALLTYPE data_writer_factory_Release(IDataWriterFactory *iface)
{
    struct data_writer_factory *impl = impl_data_writer_factory_from_IDataWriterFactory(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    TRACE("iface %p, ref %lu.\n", iface, ref);
    return ref;
}

static HRESULT STDMETHODCALLTYPE data_writer_factory_GetIids(IDataWriterFactory *iface, ULONG *iid_count,
        IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE data_writer_factory_GetRuntimeClassName(IDataWriterFactory *iface,
        HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataWriter";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE data_writer_factory_GetTrustLevel(IDataWriterFactory *iface,
        TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE data_writer_factory_CreateDataWriter(IDataWriterFactory *iface,
        IOutputStream *output_stream, IDataWriter **data_writer)
{
    TRACE("iface %p, output_stream %p, data_writer %p.\n", iface, output_stream, data_writer);
    return data_writer_create(output_stream, data_writer);
}

static const struct IDataWriterFactoryVtbl data_writer_factory_vtbl =
{
    data_writer_factory_QueryInterface,
    data_writer_factory_AddRef,
    data_writer_factory_Release,
    /* IInspectable methods */
    data_writer_factory_GetIids,
    data_writer_factory_GetRuntimeClassName,
    data_writer_factory_GetTrustLevel,
    /* IDataWriterFactory methods */
    data_writer_factory_CreateDataWriter,
};

static struct data_writer_factory data_writer_factory =
{
    {&data_writer_activation_factory_vtbl},
    {&data_writer_factory_vtbl},
    1
};

IActivationFactory *data_writer_activation_factory = &data_writer_factory.IActivationFactory_iface;

/***********************************************************************
 *      Windows.Storage.Streams.DataReader
 */

#ifndef ____x_ABI_CWindows_CStorage_CStreams_CIDataReader_INTERFACE_DEFINED__
#define ____x_ABI_CWindows_CStorage_CStreams_CIDataReader_INTERFACE_DEFINED__

typedef struct IDataReader IDataReader;
typedef struct IDataReaderFactory IDataReaderFactory;
typedef struct IDataReaderStatics IDataReaderStatics;

static const GUID IID_IDataReader =
    {0xe2b50029, 0xb4c1, 0x4314, {0xa4, 0xb8, 0xfb, 0x81, 0x3a, 0x2f, 0x27, 0x5e}};
static const GUID IID_IDataReaderFactory =
    {0xd7527847, 0x57da, 0x4e15, {0x91, 0x4c, 0x06, 0x80, 0x66, 0x99, 0xa0, 0x98}};
static const GUID IID_IDataReaderStatics =
    {0x11fcbfc8, 0xf93a, 0x471b, {0xb1, 0x21, 0xf3, 0x79, 0xe3, 0x49, 0x31, 0x3c}};

typedef struct IDataReaderVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDataReader *iface, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(IDataReader *iface);
    ULONG   (STDMETHODCALLTYPE *Release)(IDataReader *iface);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDataReader *iface, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDataReader *iface, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDataReader *iface, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *get_UnconsumedBufferLength)(IDataReader *iface, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *get_UnicodeEncoding)(IDataReader *iface, UnicodeEncoding *value);
    HRESULT (STDMETHODCALLTYPE *put_UnicodeEncoding)(IDataReader *iface, UnicodeEncoding value);
    HRESULT (STDMETHODCALLTYPE *get_ByteOrder)(IDataReader *iface, ByteOrder *value);
    HRESULT (STDMETHODCALLTYPE *put_ByteOrder)(IDataReader *iface, ByteOrder value);
    HRESULT (STDMETHODCALLTYPE *get_InputStreamOptions)(IDataReader *iface, InputStreamOptions *value);
    HRESULT (STDMETHODCALLTYPE *put_InputStreamOptions)(IDataReader *iface, InputStreamOptions value);
    HRESULT (STDMETHODCALLTYPE *ReadByte)(IDataReader *iface, BYTE *value);
    HRESULT (STDMETHODCALLTYPE *ReadBytes)(IDataReader *iface, UINT32 valueSize, BYTE *value);
    HRESULT (STDMETHODCALLTYPE *ReadBuffer)(IDataReader *iface, UINT32 length, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *ReadBoolean)(IDataReader *iface, boolean *value);
    HRESULT (STDMETHODCALLTYPE *ReadGuid)(IDataReader *iface, GUID *value);
    HRESULT (STDMETHODCALLTYPE *ReadInt16)(IDataReader *iface, INT16 *value);
    HRESULT (STDMETHODCALLTYPE *ReadInt32)(IDataReader *iface, INT32 *value);
    HRESULT (STDMETHODCALLTYPE *ReadInt64)(IDataReader *iface, INT64 *value);
    HRESULT (STDMETHODCALLTYPE *ReadUInt16)(IDataReader *iface, UINT16 *value);
    HRESULT (STDMETHODCALLTYPE *ReadUInt32)(IDataReader *iface, UINT32 *value);
    HRESULT (STDMETHODCALLTYPE *ReadUInt64)(IDataReader *iface, UINT64 *value);
    HRESULT (STDMETHODCALLTYPE *ReadSingle)(IDataReader *iface, FLOAT *value);
    HRESULT (STDMETHODCALLTYPE *ReadDouble)(IDataReader *iface, DOUBLE *value);
    HRESULT (STDMETHODCALLTYPE *ReadString)(IDataReader *iface, UINT32 codeUnitCount, HSTRING *value);
    HRESULT (STDMETHODCALLTYPE *ReadDateTime)(IDataReader *iface, DateTime *value);
    HRESULT (STDMETHODCALLTYPE *ReadTimeSpan)(IDataReader *iface, TimeSpan *value);
    HRESULT (STDMETHODCALLTYPE *LoadAsync)(IDataReader *iface, UINT32 count, IAsyncOperation_UINT32 **operation);
    HRESULT (STDMETHODCALLTYPE *DetachBuffer)(IDataReader *iface, IBuffer **buffer);
    HRESULT (STDMETHODCALLTYPE *DetachStream)(IDataReader *iface, IInputStream **stream);
} IDataReaderVtbl;

struct IDataReader
{
    const IDataReaderVtbl *lpVtbl;
};

typedef struct IDataReaderFactoryVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDataReaderFactory *iface, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(IDataReaderFactory *iface);
    ULONG   (STDMETHODCALLTYPE *Release)(IDataReaderFactory *iface);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDataReaderFactory *iface, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDataReaderFactory *iface, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDataReaderFactory *iface, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *CreateDataReader)(IDataReaderFactory *iface, IInputStream *inputStream, IDataReader **dataReader);
} IDataReaderFactoryVtbl;

struct IDataReaderFactory
{
    const IDataReaderFactoryVtbl *lpVtbl;
};

typedef struct IDataReaderStaticsVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IDataReaderStatics *iface, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(IDataReaderStatics *iface);
    ULONG   (STDMETHODCALLTYPE *Release)(IDataReaderStatics *iface);
    HRESULT (STDMETHODCALLTYPE *GetIids)(IDataReaderStatics *iface, ULONG *iidCount, IID **iids);
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(IDataReaderStatics *iface, HSTRING *className);
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(IDataReaderStatics *iface, TrustLevel *trustLevel);
    HRESULT (STDMETHODCALLTYPE *FromBuffer)(IDataReaderStatics *iface, IBuffer *buffer, IDataReader **dataReader);
} IDataReaderStaticsVtbl;

struct IDataReaderStatics
{
    const IDataReaderStaticsVtbl *lpVtbl;
};

#define IDataReader_AddRef(This)  (This)->lpVtbl->AddRef(This)
#define IDataReader_Release(This) (This)->lpVtbl->Release(This)

#endif /* ____x_ABI_CWindows_CStorage_CStreams_CIDataReader_INTERFACE_DEFINED__ */

struct data_reader
{
    IDataReader IDataReader_iface;
    IClosable IClosable_iface;
    LONG ref;
    SRWLOCK lock;

    IInputStream *stream;
    IBuffer *buffer;
    BYTE *data;
    UINT32 cursor;
    ByteOrder byte_order;
    UnicodeEncoding unicode_encoding;
    InputStreamOptions stream_options;
    BOOL loading;
    BOOL closed;
};

struct data_reader_load_op
{
    IAsyncOperation_UINT32 IAsyncOperation_UINT32_iface;
    IAsyncInfo IAsyncInfo_iface;
    IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 handler_iface;
    IAsyncInfo *async_inner;
    LONG ref;
    SRWLOCK lock;
    struct data_reader *reader;
    IAsyncOperationCompletedHandler_UINT32 *outer_handler;
    AsyncStatus status;
    HRESULT error;
    UINT32 result;
    UINT32 id;
    BOOL closed;
};

static LONG next_dr_load_op_id = 1;

static inline struct data_reader *impl_from_IDataReader(IDataReader *iface)
{
    return CONTAINING_RECORD(iface, struct data_reader, IDataReader_iface);
}

static UINT32 data_reader_remaining_locked(struct data_reader *impl)
{
    UINT32 len = 0;

    if (!impl->buffer) return 0;
    if (FAILED(IBuffer_get_Length(impl->buffer, &len))) return 0;
    return (len > impl->cursor) ? (len - impl->cursor) : 0;
}

static HRESULT data_reader_merge_loaded_buffer(struct data_reader *impl, IBuffer *loaded_buf, UINT32 *loaded_out)
{
    IBufferByteAccess *access = NULL;
    UINT32 loaded_len = 0, remaining, total;
    BYTE *loaded_data = NULL, *new_data = NULL;
    IBuffer *new_buf = NULL;
    HRESULT hr = S_OK;

    *loaded_out = 0;
    if (loaded_buf)
        IBuffer_get_Length(loaded_buf, &loaded_len);

    if (loaded_len)
    {
        if (FAILED(hr = IBuffer_QueryInterface(loaded_buf, &IID_IBufferByteAccess, (void **)&access)))
        {
            AcquireSRWLockExclusive(&impl->lock);
            impl->loading = FALSE;
            ReleaseSRWLockExclusive(&impl->lock);
            return hr;
        }
        hr = IBufferByteAccess_Buffer(access, &loaded_data);
        IBufferByteAccess_Release(access);
        if (SUCCEEDED(hr) && !loaded_data)
            hr = E_UNEXPECTED;
        if (FAILED(hr))
        {
            AcquireSRWLockExclusive(&impl->lock);
            impl->loading = FALSE;
            ReleaseSRWLockExclusive(&impl->lock);
            return hr;
        }
    }

    AcquireSRWLockExclusive(&impl->lock);
    impl->loading = FALSE;

    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return S_OK;
    }

    remaining = data_reader_remaining_locked(impl);
    if (loaded_len > 0xffffffffu - remaining)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_OUTOFMEMORY;
    }
    total = remaining + loaded_len;

    if (total == 0)
    {
        if (impl->buffer)
        {
            IBuffer_Release(impl->buffer);
            impl->buffer = NULL;
            impl->data = NULL;
        }
        impl->cursor = 0;
        *loaded_out = 0;
        ReleaseSRWLockExclusive(&impl->lock);
        return S_OK;
    }

    hr = buffer_create_with_capacity(total, &new_buf);
    if (SUCCEEDED(hr))
    {
        hr = IBuffer_QueryInterface(new_buf, &IID_IBufferByteAccess, (void **)&access);
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer(access, &new_data);
            IBufferByteAccess_Release(access);
        }
        if (SUCCEEDED(hr))
        {
            if (remaining && impl->data)
                memcpy(new_data, impl->data + impl->cursor, remaining);
            if (loaded_len && loaded_data)
                memcpy(new_data + remaining, loaded_data, loaded_len);
            IBuffer_put_Length(new_buf, total);

            if (impl->buffer)
                IBuffer_Release(impl->buffer);
            impl->buffer = new_buf;
            impl->data = new_data;
            impl->cursor = 0;
            *loaded_out = loaded_len;
        }
        else
        {
            IBuffer_Release(new_buf);
        }
    }

    ReleaseSRWLockExclusive(&impl->lock);
    return hr;
}

static inline struct data_reader_load_op *load_op_from_IAsyncOperation(IAsyncOperation_UINT32 *iface)
{
    return CONTAINING_RECORD(iface, struct data_reader_load_op, IAsyncOperation_UINT32_iface);
}

static inline struct data_reader_load_op *load_op_from_handler(
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface)
{
    return CONTAINING_RECORD(iface, struct data_reader_load_op, handler_iface);
}

static HRESULT WINAPI dr_load_handler_QueryInterface(
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dr_load_handler_AddRef(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface)
{
    struct data_reader_load_op *impl = load_op_from_handler(iface);
    return IAsyncOperation_UINT32_AddRef(&impl->IAsyncOperation_UINT32_iface);
}

static ULONG WINAPI dr_load_handler_Release(IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface)
{
    struct data_reader_load_op *impl = load_op_from_handler(iface);
    return IAsyncOperation_UINT32_Release(&impl->IAsyncOperation_UINT32_iface);
}

static HRESULT WINAPI dr_load_handler_Invoke(
        IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32 *iface,
        IAsyncOperationWithProgress_IBuffer_UINT32 *operation, AsyncStatus status)
{
    struct data_reader_load_op *impl = load_op_from_handler(iface);
    IAsyncOperationCompletedHandler_UINT32 *cb = NULL;
    IBuffer *result_buf = NULL;
    UINT32 loaded = 0;
    HRESULT hr = S_OK, err_code = S_OK;

    if (!status) return S_OK;

    if (status == Completed)
    {
        hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults(operation, &result_buf);
        if (SUCCEEDED(hr))
        {
            hr = data_reader_merge_loaded_buffer(impl->reader, result_buf, &loaded);
            if (result_buf) IBuffer_Release(result_buf);
        }
        else
        {
            AcquireSRWLockExclusive(&impl->reader->lock);
            impl->reader->loading = FALSE;
            ReleaseSRWLockExclusive(&impl->reader->lock);
        }
        if (FAILED(hr))
        {
            status = Error;
            err_code = hr;
        }
    }
    else
    {
        AcquireSRWLockExclusive(&impl->reader->lock);
        impl->reader->loading = FALSE;
        ReleaseSRWLockExclusive(&impl->reader->lock);
        if (status == Error && impl->async_inner)
        {
            if (FAILED(IAsyncInfo_get_ErrorCode(impl->async_inner, &err_code)) || SUCCEEDED(err_code))
                err_code = E_FAIL;
        }
    }

    AcquireSRWLockExclusive(&impl->lock);
    impl->result = loaded;
    impl->error = err_code;
    impl->status = status;
    cb = impl->outer_handler;
    if (cb) IAsyncOperationCompletedHandler_UINT32_AddRef(cb);
    ReleaseSRWLockExclusive(&impl->lock);

    if (cb)
    {
        IAsyncOperation_UINT32_AddRef(&impl->IAsyncOperation_UINT32_iface);
        IAsyncOperationCompletedHandler_UINT32_Invoke(cb, &impl->IAsyncOperation_UINT32_iface, status);
        IAsyncOperation_UINT32_Release(&impl->IAsyncOperation_UINT32_iface);
        IAsyncOperationCompletedHandler_UINT32_Release(cb);
    }
    return S_OK;
}

static const IAsyncOperationWithProgressCompletedHandler_IBuffer_UINT32Vtbl dr_load_handler_vtbl =
{
    dr_load_handler_QueryInterface,
    dr_load_handler_AddRef,
    dr_load_handler_Release,
    dr_load_handler_Invoke,
};

static inline struct data_reader_load_op *load_op_from_IAsyncInfo(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct data_reader_load_op, IAsyncInfo_iface);
}

static HRESULT WINAPI dr_load_info_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    return IAsyncOperation_UINT32_QueryInterface(&impl->IAsyncOperation_UINT32_iface, iid, out);
}

static ULONG WINAPI dr_load_info_AddRef(IAsyncInfo *iface)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    return IAsyncOperation_UINT32_AddRef(&impl->IAsyncOperation_UINT32_iface);
}

static ULONG WINAPI dr_load_info_Release(IAsyncInfo *iface)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    return IAsyncOperation_UINT32_Release(&impl->IAsyncOperation_UINT32_iface);
}

static HRESULT WINAPI dr_load_info_GetIids(IAsyncInfo *iface, ULONG *iid_count, IID **iids)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    return IAsyncOperation_UINT32_GetIids(&impl->IAsyncOperation_UINT32_iface, iid_count, iids);
}

static HRESULT WINAPI dr_load_info_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *class_name)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    return IAsyncOperation_UINT32_GetRuntimeClassName(&impl->IAsyncOperation_UINT32_iface, class_name);
}

static HRESULT WINAPI dr_load_info_GetTrustLevel(IAsyncInfo *iface, TrustLevel *trust_level)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    return IAsyncOperation_UINT32_GetTrustLevel(&impl->IAsyncOperation_UINT32_iface, trust_level);
}

static HRESULT WINAPI dr_load_info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    BOOL is_closed;

    if (!id) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    is_closed = impl->closed;
    *id = impl->id;
    ReleaseSRWLockShared(&impl->lock);
    return is_closed ? E_ILLEGAL_METHOD_CALL : S_OK;
}

static HRESULT WINAPI dr_load_info_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    BOOL is_closed;

    if (!status) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    is_closed = impl->closed;
    *status = impl->status;
    ReleaseSRWLockShared(&impl->lock);
    return is_closed ? E_ILLEGAL_METHOD_CALL : S_OK;
}

static HRESULT WINAPI dr_load_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    BOOL is_closed;

    if (!error_code) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    is_closed = impl->closed;
    *error_code = impl->error;
    ReleaseSRWLockShared(&impl->lock);
    return is_closed ? E_ILLEGAL_METHOD_CALL : S_OK;
}

static HRESULT WINAPI dr_load_info_Cancel(IAsyncInfo *iface)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    BOOL is_closed;

    AcquireSRWLockShared(&impl->lock);
    is_closed = impl->closed;
    ReleaseSRWLockShared(&impl->lock);
    if (is_closed) return E_ILLEGAL_METHOD_CALL;
    return impl->async_inner ? IAsyncInfo_Cancel(impl->async_inner) : S_OK;
}

static HRESULT WINAPI dr_load_info_Close(IAsyncInfo *iface)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncInfo(iface);
    BOOL already_closed;

    AcquireSRWLockExclusive(&impl->lock);
    already_closed = impl->closed;
    impl->closed = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    if (!already_closed && impl->async_inner)
        return IAsyncInfo_Close(impl->async_inner);
    return S_OK;
}

static const IAsyncInfoVtbl dr_load_info_vtbl =
{
    dr_load_info_QueryInterface,
    dr_load_info_AddRef,
    dr_load_info_Release,
    dr_load_info_GetIids,
    dr_load_info_GetRuntimeClassName,
    dr_load_info_GetTrustLevel,
    dr_load_info_get_Id,
    dr_load_info_get_Status,
    dr_load_info_get_ErrorCode,
    dr_load_info_Cancel,
    dr_load_info_Close,
};

static HRESULT WINAPI dr_load_op_QueryInterface(IAsyncOperation_UINT32 *iface, REFIID iid, void **out)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncOperation(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IAsyncOperation_UINT32))
    {
        IAsyncOperation_UINT32_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        IAsyncOperation_UINT32_AddRef(iface);
        *out = &impl->IAsyncInfo_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dr_load_op_AddRef(IAsyncOperation_UINT32 *iface)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncOperation(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI dr_load_op_Release(IAsyncOperation_UINT32 *iface)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncOperation(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        IDataReader_Release(&impl->reader->IDataReader_iface);
        IAsyncInfo_Release(impl->async_inner);
        if (impl->outer_handler)
            IAsyncOperationCompletedHandler_UINT32_Release(impl->outer_handler);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI dr_load_op_GetIids(IAsyncOperation_UINT32 *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI dr_load_op_GetRuntimeClassName(IAsyncOperation_UINT32 *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataReaderLoadOperation";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI dr_load_op_GetTrustLevel(IAsyncOperation_UINT32 *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dr_load_op_put_Completed(IAsyncOperation_UINT32 *iface,
        IAsyncOperationCompletedHandler_UINT32 *handler)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncOperation(iface);
    IAsyncOperationCompletedHandler_UINT32 *prev_handler;
    AsyncStatus cur_status;
    HRESULT hr = S_OK;

    AcquireSRWLockExclusive(&impl->lock);
    prev_handler = impl->outer_handler;
    impl->outer_handler = handler;
    if (handler)
        IAsyncOperationCompletedHandler_UINT32_AddRef(handler);
    cur_status = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (prev_handler)
        IAsyncOperationCompletedHandler_UINT32_Release(prev_handler);

    if (cur_status && handler)
    {
        IAsyncOperation_UINT32_AddRef(iface);
        IAsyncOperationCompletedHandler_UINT32_AddRef(handler);
        hr = IAsyncOperationCompletedHandler_UINT32_Invoke(handler, iface, cur_status);
        IAsyncOperationCompletedHandler_UINT32_Release(handler);
        IAsyncOperation_UINT32_Release(iface);
    }
    return hr;
}

static HRESULT WINAPI dr_load_op_get_Completed(IAsyncOperation_UINT32 *iface,
        IAsyncOperationCompletedHandler_UINT32 **handler)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncOperation(iface);

    if (!handler) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->outer_handler;
    if (*handler) IAsyncOperationCompletedHandler_UINT32_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI dr_load_op_GetResults(IAsyncOperation_UINT32 *iface, UINT32 *results)
{
    struct data_reader_load_op *impl = load_op_from_IAsyncOperation(iface);
    AsyncStatus st;
    UINT32 val;

    if (!results) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    st = impl->status;
    val = impl->result;
    ReleaseSRWLockShared(&impl->lock);

    if (st != Completed)
        return E_ILLEGAL_METHOD_CALL;
    *results = val;
    return S_OK;
}

static const IAsyncOperation_UINT32Vtbl dr_load_op_vtbl =
{
    dr_load_op_QueryInterface,
    dr_load_op_AddRef,
    dr_load_op_Release,
    dr_load_op_GetIids,
    dr_load_op_GetRuntimeClassName,
    dr_load_op_GetTrustLevel,
    dr_load_op_put_Completed,
    dr_load_op_get_Completed,
    dr_load_op_GetResults,
};

static HRESULT data_reader_load_op_create(struct data_reader *reader,
        IAsyncOperationWithProgress_IBuffer_UINT32 *inner_op, IAsyncOperation_UINT32 **out)
{
    struct data_reader_load_op *impl;
    HRESULT hr;

    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IAsyncOperation_UINT32_iface.lpVtbl = &dr_load_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &dr_load_info_vtbl;
    impl->handler_iface.lpVtbl = &dr_load_handler_vtbl;
    impl->ref = 1;
    impl->id = (UINT32)InterlockedIncrement(&next_dr_load_op_id);
    InitializeSRWLock(&impl->lock);
    impl->reader = reader;
    IDataReader_AddRef(&reader->IDataReader_iface);

    hr = IAsyncOperationWithProgress_IBuffer_UINT32_QueryInterface(inner_op, &IID_IAsyncInfo,
            (void **)&impl->async_inner);
    if (SUCCEEDED(hr))
        hr = IAsyncOperationWithProgress_IBuffer_UINT32_put_Completed(inner_op, &impl->handler_iface);

    if (FAILED(hr))
    {
        if (impl->async_inner) IAsyncInfo_Release(impl->async_inner);
        IDataReader_Release(&reader->IDataReader_iface);
        free(impl);
        return hr;
    }

    *out = &impl->IAsyncOperation_UINT32_iface;
    return S_OK;
}

static void data_reader_close_internal(struct data_reader *impl)
{
    IInputStream *stream;
    IBuffer *buffer;

    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    stream = impl->stream;
    impl->stream = NULL;
    buffer = impl->buffer;
    impl->buffer = NULL;
    impl->data = NULL;
    impl->cursor = 0;
    ReleaseSRWLockExclusive(&impl->lock);

    if (stream)
    {
        IClosable *closable;
        if (SUCCEEDED(IInputStream_QueryInterface(stream, &IID_IClosable, (void **)&closable)))
        {
            IClosable_Close(closable);
            IClosable_Release(closable);
        }
        IInputStream_Release(stream);
    }
    if (buffer)
        IBuffer_Release(buffer);
}

static HRESULT WINAPI data_reader_QueryInterface(IDataReader *iface, REFIID iid, void **out)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IDataReader))
    {
        *out = iface;
        IDataReader_AddRef(iface);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
        IDataReader_AddRef(iface);
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI data_reader_AddRef(IDataReader *iface)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI data_reader_Release(IDataReader *iface)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        data_reader_close_internal(impl);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI data_reader_GetIids(IDataReader *iface, ULONG *iid_count, IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    if (!(out = CoTaskMemAlloc(2 * sizeof(IID)))) return E_OUTOFMEMORY;
    out[0] = IID_IDataReader;
    out[1] = IID_IClosable;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI data_reader_GetRuntimeClassName(IDataReader *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataReader";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI data_reader_GetTrustLevel(IDataReader *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI data_reader_get_UnconsumedBufferLength(IDataReader *iface, UINT32 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    *value = 0;

    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
        hr = RO_E_CLOSED;
    else
        *value = data_reader_remaining_locked(impl);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static HRESULT WINAPI data_reader_get_UnicodeEncoding(IDataReader *iface, UnicodeEncoding *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    if (!value) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->unicode_encoding;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI data_reader_put_UnicodeEncoding(IDataReader *iface, UnicodeEncoding value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->unicode_encoding = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI data_reader_get_ByteOrder(IDataReader *iface, ByteOrder *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    if (!value) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->byte_order;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI data_reader_put_ByteOrder(IDataReader *iface, ByteOrder value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->byte_order = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI data_reader_get_InputStreamOptions(IDataReader *iface, InputStreamOptions *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    if (!value) return E_POINTER;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->stream_options;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI data_reader_put_InputStreamOptions(IDataReader *iface, InputStreamOptions value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    AcquireSRWLockExclusive(&impl->lock);
    impl->stream_options = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT data_reader_read_raw(struct data_reader *impl, void *dst, UINT32 size, ByteOrder *order_out)
{
    UINT32 remaining;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    remaining = data_reader_remaining_locked(impl);
    if (size > remaining)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_BOUNDS;
    }
    if (size)
    {
        if (!impl->data)
        {
            ReleaseSRWLockExclusive(&impl->lock);
            return E_UNEXPECTED;
        }
        memcpy(dst, impl->data + impl->cursor, size);
        impl->cursor += size;
    }
    if (order_out)
        *order_out = impl->byte_order;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI data_reader_ReadByte(IDataReader *iface, BYTE *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, value, 1, NULL);
    return hr;
}

static HRESULT WINAPI data_reader_ReadBytes(IDataReader *iface, UINT32 count, BYTE *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    if (count && !value) return E_POINTER;
    return data_reader_read_raw(impl, value, count, NULL);
}

static HRESULT WINAPI data_reader_ReadBuffer(IDataReader *iface, UINT32 length, IBuffer **buffer)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    IBufferByteAccess *access = NULL;
    IBuffer *out_buf = NULL;
    BYTE *dst = NULL;
    UINT32 remaining;
    HRESULT hr;

    if (!buffer) return E_POINTER;
    *buffer = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    remaining = data_reader_remaining_locked(impl);
    if (length > remaining)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_BOUNDS;
    }
    if (length && !impl->data)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_UNEXPECTED;
    }

    hr = buffer_create_with_capacity(length, &out_buf);
    if (SUCCEEDED(hr) && length)
    {
        hr = IBuffer_QueryInterface(out_buf, &IID_IBufferByteAccess, (void **)&access);
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer(access, &dst);
            IBufferByteAccess_Release(access);
        }
        if (SUCCEEDED(hr))
        {
            memcpy(dst, impl->data + impl->cursor, length);
            IBuffer_put_Length(out_buf, length);
            impl->cursor += length;
        }
        else
        {
            IBuffer_Release(out_buf);
            out_buf = NULL;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (SUCCEEDED(hr))
        *buffer = out_buf;
    return hr;
}

static HRESULT WINAPI data_reader_ReadBoolean(IDataReader *iface, boolean *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    BYTE b = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = FALSE;
    hr = data_reader_read_raw(impl, &b, 1, NULL);
    if (SUCCEEDED(hr))
        *value = b ? TRUE : FALSE;
    return hr;
}

static HRESULT WINAPI data_reader_ReadGuid(IDataReader *iface, GUID *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    GUID g;
    HRESULT hr;

    if (!value) return E_POINTER;
    memset(value, 0, sizeof(*value));
    hr = data_reader_read_raw(impl, &g, sizeof(g), &order);
    if (SUCCEEDED(hr))
        *value = (order == ByteOrder_BigEndian) ? swap_guid_fields(g) : g;
    return hr;
}

static HRESULT WINAPI data_reader_ReadInt16(IDataReader *iface, INT16 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT16 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        *value = (INT16)(order == ByteOrder_BigEndian ? swap_u16(v) : v);
    return hr;
}

static HRESULT WINAPI data_reader_ReadInt32(IDataReader *iface, INT32 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT32 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        *value = (INT32)(order == ByteOrder_BigEndian ? swap_u32(v) : v);
    return hr;
}

static HRESULT WINAPI data_reader_ReadInt64(IDataReader *iface, INT64 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT64 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        *value = (INT64)(order == ByteOrder_BigEndian ? swap_u64(v) : v);
    return hr;
}

static HRESULT WINAPI data_reader_ReadUInt16(IDataReader *iface, UINT16 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT16 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        *value = (order == ByteOrder_BigEndian) ? swap_u16(v) : v;
    return hr;
}

static HRESULT WINAPI data_reader_ReadUInt32(IDataReader *iface, UINT32 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT32 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        *value = (order == ByteOrder_BigEndian) ? swap_u32(v) : v;
    return hr;
}

static HRESULT WINAPI data_reader_ReadUInt64(IDataReader *iface, UINT64 *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT64 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        *value = (order == ByteOrder_BigEndian) ? swap_u64(v) : v;
    return hr;
}

static HRESULT WINAPI data_reader_ReadSingle(IDataReader *iface, FLOAT *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT32 raw = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0.0f;
    hr = data_reader_read_raw(impl, &raw, sizeof(raw), &order);
    if (SUCCEEDED(hr))
    {
        if (order == ByteOrder_BigEndian) raw = swap_u32(raw);
        memcpy(value, &raw, sizeof(*value));
    }
    return hr;
}

static HRESULT WINAPI data_reader_ReadDouble(IDataReader *iface, DOUBLE *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT64 raw = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = 0.0;
    hr = data_reader_read_raw(impl, &raw, sizeof(raw), &order);
    if (SUCCEEDED(hr))
    {
        if (order == ByteOrder_BigEndian) raw = swap_u64(raw);
        memcpy(value, &raw, sizeof(*value));
    }
    return hr;
}

static HRESULT WINAPI data_reader_ReadString(IDataReader *iface, UINT32 code_unit_count, HSTRING *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    UINT32 remaining;
    HRESULT hr = S_OK;

    if (!value) return E_POINTER;
    *value = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    if (!code_unit_count)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return S_OK;
    }

    remaining = data_reader_remaining_locked(impl);

    switch (impl->unicode_encoding)
    {
    case UnicodeEncoding_Utf8:
    {
        const char *src;
        int wlen;
        WCHAR *wbuf = NULL;
        HSTRING_BUFFER hbuf = NULL;

        if (code_unit_count > remaining)
        {
            hr = E_BOUNDS;
            break;
        }
        if (!impl->data)
        {
            hr = E_UNEXPECTED;
            break;
        }
        if (code_unit_count > (UINT32)INT_MAX)
        {
            hr = E_OUTOFMEMORY;
            break;
        }
        src = (const char *)(impl->data + impl->cursor);
        wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, (int)code_unit_count, NULL, 0);
        if (wlen <= 0)
        {
            DWORD err = GetLastError();
            hr = HRESULT_FROM_WIN32(err ? err : ERROR_NO_UNICODE_TRANSLATION);
            break;
        }
        if (SUCCEEDED(hr = WindowsPreallocateStringBuffer((UINT32)wlen, &wbuf, &hbuf)))
        {
            if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, src, (int)code_unit_count, wbuf, wlen) <= 0)
            {
                DWORD err = GetLastError();
                WindowsDeleteStringBuffer(hbuf);
                hr = HRESULT_FROM_WIN32(err ? err : ERROR_NO_UNICODE_TRANSLATION);
            }
            else if (SUCCEEDED(hr = WindowsPromoteStringBuffer(hbuf, value)))
            {
                impl->cursor += code_unit_count;
            }
            else
            {
                WindowsDeleteStringBuffer(hbuf);
            }
        }
        break;
    }
    case UnicodeEncoding_Utf16LE:
    {
        if (code_unit_count > remaining / 2)
        {
            hr = E_BOUNDS;
            break;
        }
        if (!impl->data)
        {
            hr = E_UNEXPECTED;
            break;
        }
        hr = WindowsCreateString((const WCHAR *)(impl->data + impl->cursor), code_unit_count, value);
        if (SUCCEEDED(hr))
            impl->cursor += code_unit_count * 2;
        break;
    }
    case UnicodeEncoding_Utf16BE:
    {
        WCHAR *wbuf = NULL;
        HSTRING_BUFFER hbuf = NULL;
        const BYTE *src;
        UINT32 i;

        if (code_unit_count > remaining / 2)
        {
            hr = E_BOUNDS;
            break;
        }
        if (!impl->data)
        {
            hr = E_UNEXPECTED;
            break;
        }
        src = impl->data + impl->cursor;
        if (SUCCEEDED(hr = WindowsPreallocateStringBuffer(code_unit_count, &wbuf, &hbuf)))
        {
            for (i = 0; i < code_unit_count; i++)
                wbuf[i] = (WCHAR)(((UINT16)src[2 * i] << 8) | src[2 * i + 1]);
            if (SUCCEEDED(hr = WindowsPromoteStringBuffer(hbuf, value)))
                impl->cursor += code_unit_count * 2;
            else
                WindowsDeleteStringBuffer(hbuf);
        }
        break;
    }
    default:
        hr = E_UNEXPECTED;
        break;
    }

    ReleaseSRWLockExclusive(&impl->lock);
    return hr;
}

static HRESULT WINAPI data_reader_ReadDateTime(IDataReader *iface, DateTime *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT64 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    value->UniversalTime = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        value->UniversalTime = (INT64)(order == ByteOrder_BigEndian ? swap_u64(v) : v);
    return hr;
}

static HRESULT WINAPI data_reader_ReadTimeSpan(IDataReader *iface, TimeSpan *value)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    ByteOrder order = ByteOrder_BigEndian;
    UINT64 v = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    value->Duration = 0;
    hr = data_reader_read_raw(impl, &v, sizeof(v), &order);
    if (SUCCEEDED(hr))
        value->Duration = (INT64)(order == ByteOrder_BigEndian ? swap_u64(v) : v);
    return hr;
}

static HRESULT WINAPI data_reader_LoadAsync(IDataReader *iface, UINT32 count, IAsyncOperation_UINT32 **operation)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    IAsyncOperationWithProgress_IBuffer_UINT32 *inner_op = NULL;
    IInputStream *stream = NULL;
    InputStreamOptions opts;
    IBuffer *read_buf = NULL;
    HRESULT hr;

    TRACE("iface %p, count %u, operation %p.\n", iface, count, operation);

    if (!operation) return E_POINTER;
    *operation = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    if (!impl->stream)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_UNEXPECTED;
    }
    if (impl->loading)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return HRESULT_FROM_WIN32(ERROR_INVALID_OPERATION);
    }
    impl->loading = TRUE;
    stream = impl->stream;
    IInputStream_AddRef(stream);
    opts = impl->stream_options;
    ReleaseSRWLockExclusive(&impl->lock);

    hr = buffer_create_with_capacity(count, &read_buf);
    if (SUCCEEDED(hr))
    {
        hr = IInputStream_ReadAsync(stream, read_buf, count, opts, &inner_op);
        IBuffer_Release(read_buf);
    }
    IInputStream_Release(stream);

    if (FAILED(hr))
    {
        AcquireSRWLockExclusive(&impl->lock);
        impl->loading = FALSE;
        ReleaseSRWLockExclusive(&impl->lock);
        return hr;
    }

    hr = data_reader_load_op_create(impl, inner_op, operation);
    IAsyncOperationWithProgress_IBuffer_UINT32_Release(inner_op);
    if (FAILED(hr))
    {
        AcquireSRWLockExclusive(&impl->lock);
        impl->loading = FALSE;
        ReleaseSRWLockExclusive(&impl->lock);
    }
    return hr;
}

static HRESULT WINAPI data_reader_DetachBuffer(IDataReader *iface, IBuffer **buffer)
{
    struct data_reader *impl = impl_from_IDataReader(iface);
    UINT32 remaining;
    IBuffer *detached = NULL;
    HRESULT hr = S_OK;

    TRACE("iface %p, buffer %p.\n", iface, buffer);

    if (!buffer) return E_POINTER;
    *buffer = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }

    if (!impl->buffer)
    {
        hr = buffer_create_with_capacity(0, &detached);
    }
    else
    {
        remaining = data_reader_remaining_locked(impl);
        if (impl->cursor > 0)
        {
            if (remaining && impl->data)
                memmove(impl->data, impl->data + impl->cursor, remaining);
            IBuffer_put_Length(impl->buffer, remaining);
        }
        detached = impl->buffer;
        impl->buffer = NULL;
        impl->data = NULL;
        impl->cursor = 0;
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (SUCCEEDED(hr))
        *buffer = detached;
    return hr;
}

static HRESULT WINAPI data_reader_DetachStream(IDataReader *iface, IInputStream **stream)
{
    struct data_reader *impl = impl_from_IDataReader(iface);

    TRACE("iface %p, stream %p.\n", iface, stream);

    if (!stream) return E_POINTER;
    *stream = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    if (impl->loading)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return HRESULT_FROM_WIN32(ERROR_INVALID_OPERATION);
    }
    *stream = impl->stream;
    impl->stream = NULL;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IDataReaderVtbl data_reader_vtbl =
{
    data_reader_QueryInterface,
    data_reader_AddRef,
    data_reader_Release,
    data_reader_GetIids,
    data_reader_GetRuntimeClassName,
    data_reader_GetTrustLevel,
    data_reader_get_UnconsumedBufferLength,
    data_reader_get_UnicodeEncoding,
    data_reader_put_UnicodeEncoding,
    data_reader_get_ByteOrder,
    data_reader_put_ByteOrder,
    data_reader_get_InputStreamOptions,
    data_reader_put_InputStreamOptions,
    data_reader_ReadByte,
    data_reader_ReadBytes,
    data_reader_ReadBuffer,
    data_reader_ReadBoolean,
    data_reader_ReadGuid,
    data_reader_ReadInt16,
    data_reader_ReadInt32,
    data_reader_ReadInt64,
    data_reader_ReadUInt16,
    data_reader_ReadUInt32,
    data_reader_ReadUInt64,
    data_reader_ReadSingle,
    data_reader_ReadDouble,
    data_reader_ReadString,
    data_reader_ReadDateTime,
    data_reader_ReadTimeSpan,
    data_reader_LoadAsync,
    data_reader_DetachBuffer,
    data_reader_DetachStream,
};

DEFINE_IINSPECTABLE_(data_reader_closable, IClosable, struct data_reader, impl_from_dr_IClosable,
        IClosable_iface, &impl->IDataReader_iface)

static HRESULT WINAPI data_reader_closable_Close(IClosable *iface)
{
    struct data_reader *impl = impl_from_dr_IClosable(iface);
    TRACE("iface %p.\n", iface);
    data_reader_close_internal(impl);
    return S_OK;
}

static const IClosableVtbl data_reader_closable_vtbl =
{
    data_reader_closable_QueryInterface,
    data_reader_closable_AddRef,
    data_reader_closable_Release,
    data_reader_closable_GetIids,
    data_reader_closable_GetRuntimeClassName,
    data_reader_closable_GetTrustLevel,
    data_reader_closable_Close,
};

static HRESULT data_reader_create_internal(IInputStream *stream, IBuffer *buffer, IDataReader **out)
{
    struct data_reader *impl;
    IBufferByteAccess *access = NULL;
    BYTE *data = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (buffer)
    {
        if (FAILED(hr = IBuffer_QueryInterface(buffer, &IID_IBufferByteAccess, (void **)&access)))
            return hr;
        hr = IBufferByteAccess_Buffer(access, &data);
        IBufferByteAccess_Release(access);
        if (FAILED(hr)) return hr;
    }

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IDataReader_iface.lpVtbl = &data_reader_vtbl;
    impl->IClosable_iface.lpVtbl = &data_reader_closable_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->byte_order = ByteOrder_BigEndian;
    impl->unicode_encoding = UnicodeEncoding_Utf8;
    impl->stream_options = InputStreamOptions_None;

    if (stream)
    {
        impl->stream = stream;
        IInputStream_AddRef(stream);
    }
    if (buffer)
    {
        impl->buffer = buffer;
        impl->data = data;
        IBuffer_AddRef(buffer);
    }

    *out = &impl->IDataReader_iface;
    return S_OK;
}

struct data_reader_factory
{
    IActivationFactory IActivationFactory_iface;
    IDataReaderFactory IDataReaderFactory_iface;
    IDataReaderStatics IDataReaderStatics_iface;
    LONG ref;
};

static inline struct data_reader_factory *dr_factory_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct data_reader_factory, IActivationFactory_iface);
}

static HRESULT STDMETHODCALLTYPE data_reader_af_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct data_reader_factory *impl = dr_factory_from_IActivationFactory(iface);

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IUnknown)
            || IsEqualGUID(iid, &IID_IInspectable)
            || IsEqualGUID(iid, &IID_IAgileObject)
            || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        IUnknown_AddRef(iface);
        *out = iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataReaderFactory))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IDataReaderFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDataReaderStatics))
    {
        IUnknown_AddRef(iface);
        *out = &impl->IDataReaderStatics_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE data_reader_af_AddRef(IActivationFactory *iface)
{
    struct data_reader_factory *impl = dr_factory_from_IActivationFactory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG STDMETHODCALLTYPE data_reader_af_Release(IActivationFactory *iface)
{
    struct data_reader_factory *impl = dr_factory_from_IActivationFactory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT STDMETHODCALLTYPE data_reader_af_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_POINTER;
    *iid_count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE data_reader_af_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Storage.Streams.DataReader";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT STDMETHODCALLTYPE data_reader_af_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE data_reader_af_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl data_reader_af_vtbl =
{
    data_reader_af_QueryInterface,
    data_reader_af_AddRef,
    data_reader_af_Release,
    data_reader_af_GetIids,
    data_reader_af_GetRuntimeClassName,
    data_reader_af_GetTrustLevel,
    data_reader_af_ActivateInstance,
};

DEFINE_IINSPECTABLE(dr_factory, IDataReaderFactory, struct data_reader_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE dr_factory_CreateDataReader(IDataReaderFactory *iface,
        IInputStream *input_stream, IDataReader **data_reader)
{
    TRACE("iface %p, input_stream %p, data_reader %p.\n", iface, input_stream, data_reader);

    if (!data_reader) return E_POINTER;
    *data_reader = NULL;
    if (!input_stream) return E_INVALIDARG;
    return data_reader_create_internal(input_stream, NULL, data_reader);
}

static const IDataReaderFactoryVtbl data_reader_factory_vtbl =
{
    dr_factory_QueryInterface,
    dr_factory_AddRef,
    dr_factory_Release,
    dr_factory_GetIids,
    dr_factory_GetRuntimeClassName,
    dr_factory_GetTrustLevel,
    dr_factory_CreateDataReader,
};

DEFINE_IINSPECTABLE(dr_statics, IDataReaderStatics, struct data_reader_factory, IActivationFactory_iface)

static HRESULT STDMETHODCALLTYPE dr_statics_FromBuffer(IDataReaderStatics *iface,
        IBuffer *buffer, IDataReader **data_reader)
{
    TRACE("iface %p, buffer %p, data_reader %p.\n", iface, buffer, data_reader);

    if (!data_reader) return E_POINTER;
    *data_reader = NULL;
    if (!buffer) return E_INVALIDARG;
    return data_reader_create_internal(NULL, buffer, data_reader);
}

static const IDataReaderStaticsVtbl data_reader_statics_vtbl =
{
    dr_statics_QueryInterface,
    dr_statics_AddRef,
    dr_statics_Release,
    dr_statics_GetIids,
    dr_statics_GetRuntimeClassName,
    dr_statics_GetTrustLevel,
    dr_statics_FromBuffer,
};

static struct data_reader_factory data_reader_factory =
{
    {&data_reader_af_vtbl},
    {&data_reader_factory_vtbl},
    {&data_reader_statics_vtbl},
    1
};

IActivationFactory *data_reader_activation_factory = &data_reader_factory.IActivationFactory_iface;
