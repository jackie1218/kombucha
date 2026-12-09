/*
 * WinRT Windows.Foundation.MemoryBuffer & Windows.Foundation.Deferral Implementation
 *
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

#include <stdlib.h>
#include <string.h>

#include "private.h"
#include "robuffer.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintypes);

typedef __FITypedEventHandler_2_Windows__CFoundation__CIMemoryBufferReference_IInspectable membuf_closed_handler;

/***********************************************************************
 *      Windows.Foundation.MemoryBuffer & MemoryBufferReference
 */
struct mem_block
{
    LONG ref;
    SRWLOCK lock;
    BOOL closed;
    BYTE *data;
    UINT32 capacity;
    IBuffer *backing_ibuffer;
    struct list refs;
};

struct closed_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    membuf_closed_handler *handler;
};

struct mem_buffer_ref
{
    IMemoryBufferReference IMemoryBufferReference_iface;
    IMemoryBufferByteAccess IMemoryBufferByteAccess_iface;
    IClosable IClosable_iface;
    LONG ref;

    struct mem_block *block;
    struct list block_entry;
    BOOL in_block_list;
    BOOL closed;
    SRWLOCK lock;
    INT64 next_token;
    struct list closed_handlers;
};

struct mem_buffer
{
    IMemoryBuffer IMemoryBuffer_iface;
    IClosable IClosable_iface;
    LONG ref;
    struct mem_block *block;
};

static void mem_block_addref(struct mem_block *block)
{
    InterlockedIncrement(&block->ref);
}

static void mem_block_release(struct mem_block *block)
{
    if (!InterlockedDecrement(&block->ref))
    {
        if (block->backing_ibuffer)
            IBuffer_Release(block->backing_ibuffer);
        else
            free(block->data);
        free(block);
    }
}

static inline struct mem_buffer_ref *impl_from_IMemoryBufferReference(IMemoryBufferReference *iface)
{
    return CONTAINING_RECORD(iface, struct mem_buffer_ref, IMemoryBufferReference_iface);
}

static inline struct mem_buffer_ref *impl_from_IMemoryBufferByteAccess(IMemoryBufferByteAccess *iface)
{
    return CONTAINING_RECORD(iface, struct mem_buffer_ref, IMemoryBufferByteAccess_iface);
}

static BOOL try_addref(LONG *ref)
{
    LONG cur = *ref;
    while (cur > 0)
    {
        LONG prev = InterlockedCompareExchange(ref, cur + 1, cur);
        if (prev == cur) return TRUE;
        cur = prev;
    }
    return FALSE;
}

static void mem_buffer_ref_fire_closed(struct mem_buffer_ref *impl)
{
    struct list handlers = LIST_INIT(handlers);
    struct closed_handler_entry *entry, *next;
    BOOL should_fire = FALSE;

    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->closed)
    {
        impl->closed = TRUE;
        should_fire = TRUE;
        list_move_tail(&handlers, &impl->closed_handlers);
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (should_fire && !list_empty(&handlers))
    {
        IMemoryBufferReference_AddRef(&impl->IMemoryBufferReference_iface);
        LIST_FOR_EACH_ENTRY_SAFE(entry, next, &handlers, struct closed_handler_entry, entry)
        {
            list_remove(&entry->entry);
            entry->handler->lpVtbl->Invoke(entry->handler, &impl->IMemoryBufferReference_iface, NULL);
            entry->handler->lpVtbl->Release(entry->handler);
            free(entry);
        }
        IMemoryBufferReference_Release(&impl->IMemoryBufferReference_iface);
    }
}

static HRESULT WINAPI mem_buffer_ref_QueryInterface(IMemoryBufferReference *iface, REFIID riid, void **out)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferReference(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IMemoryBufferReference))
    {
        *out = &impl->IMemoryBufferReference_iface;
    }
    else if (IsEqualIID(riid, &IID_IMemoryBufferByteAccess))
    {
        *out = &impl->IMemoryBufferByteAccess_iface;
    }
    else if (IsEqualIID(riid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
    }
    else
    {
        WARN("interface %s not implemented\n", debugstr_guid(riid));
        return E_NOINTERFACE;
    }

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG WINAPI mem_buffer_ref_AddRef(IMemoryBufferReference *iface)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferReference(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI mem_buffer_ref_Release(IMemoryBufferReference *iface)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferReference(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        struct closed_handler_entry *entry, *next;

        AcquireSRWLockExclusive(&impl->block->lock);
        if (impl->in_block_list)
        {
            list_remove(&impl->block_entry);
            impl->in_block_list = FALSE;
        }
        ReleaseSRWLockExclusive(&impl->block->lock);

        LIST_FOR_EACH_ENTRY_SAFE(entry, next, &impl->closed_handlers, struct closed_handler_entry, entry)
        {
            list_remove(&entry->entry);
            entry->handler->lpVtbl->Release(entry->handler);
            free(entry);
        }
        mem_block_release(impl->block);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI mem_buffer_ref_GetIids(IMemoryBufferReference *iface, ULONG *iid_count, IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(2 * sizeof(IID));
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IMemoryBufferReference;
    out[1] = IID_IClosable;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI mem_buffer_ref_GetRuntimeClassName(IMemoryBufferReference *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.MemoryBufferReference";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI mem_buffer_ref_GetTrustLevel(IMemoryBufferReference *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mem_buffer_ref_get_Capacity(IMemoryBufferReference *iface, UINT32 *value)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferReference(iface);
    BOOL is_closed;

    if (!value) return E_POINTER;

    AcquireSRWLockShared(&impl->block->lock);
    AcquireSRWLockShared(&impl->lock);
    is_closed = impl->closed || impl->block->closed;
    *value = is_closed ? 0 : impl->block->capacity;
    ReleaseSRWLockShared(&impl->lock);
    ReleaseSRWLockShared(&impl->block->lock);
    return S_OK;
}

static HRESULT WINAPI mem_buffer_ref_add_Closed(IMemoryBufferReference *iface,
        membuf_closed_handler *handler, EventRegistrationToken *cookie)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferReference(iface);
    struct closed_handler_entry *entry;

    if (!cookie) return E_POINTER;
    cookie->value = 0;
    if (!handler) return E_INVALIDARG;

    if (!(entry = malloc(sizeof(*entry))))
        return E_OUTOFMEMORY;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        free(entry);
        return S_OK;
    }
    entry->token.value = ++impl->next_token;
    entry->handler = handler;
    handler->lpVtbl->AddRef(handler);
    list_add_tail(&impl->closed_handlers, &entry->entry);
    *cookie = entry->token;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI mem_buffer_ref_remove_Closed(IMemoryBufferReference *iface, EventRegistrationToken cookie)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferReference(iface);
    struct closed_handler_entry *entry, *found = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(entry, &impl->closed_handlers, struct closed_handler_entry, entry)
    {
        if (entry->token.value == cookie.value)
        {
            list_remove(&entry->entry);
            found = entry;
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (found)
    {
        found->handler->lpVtbl->Release(found->handler);
        free(found);
    }
    return S_OK;
}

static const IMemoryBufferReferenceVtbl mem_buffer_ref_vtbl =
{
    mem_buffer_ref_QueryInterface,
    mem_buffer_ref_AddRef,
    mem_buffer_ref_Release,
    mem_buffer_ref_GetIids,
    mem_buffer_ref_GetRuntimeClassName,
    mem_buffer_ref_GetTrustLevel,
    mem_buffer_ref_get_Capacity,
    mem_buffer_ref_add_Closed,
    mem_buffer_ref_remove_Closed,
};

static HRESULT WINAPI mem_byte_access_QueryInterface(IMemoryBufferByteAccess *iface, REFIID riid, void **out)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferByteAccess(iface);
    return IMemoryBufferReference_QueryInterface(&impl->IMemoryBufferReference_iface, riid, out);
}

static ULONG WINAPI mem_byte_access_AddRef(IMemoryBufferByteAccess *iface)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferByteAccess(iface);
    return IMemoryBufferReference_AddRef(&impl->IMemoryBufferReference_iface);
}

static ULONG WINAPI mem_byte_access_Release(IMemoryBufferByteAccess *iface)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferByteAccess(iface);
    return IMemoryBufferReference_Release(&impl->IMemoryBufferReference_iface);
}

static HRESULT WINAPI mem_byte_access_GetBuffer(IMemoryBufferByteAccess *iface, BYTE **value, UINT32 *capacity)
{
    struct mem_buffer_ref *impl = impl_from_IMemoryBufferByteAccess(iface);
    BOOL is_closed;

    if (!value || !capacity) return E_POINTER;

    AcquireSRWLockShared(&impl->block->lock);
    AcquireSRWLockShared(&impl->lock);
    is_closed = impl->closed || impl->block->closed;
    if (is_closed)
    {
        *value = NULL;
        *capacity = 0;
    }
    else
    {
        *value = impl->block->data;
        *capacity = impl->block->capacity;
    }
    ReleaseSRWLockShared(&impl->lock);
    ReleaseSRWLockShared(&impl->block->lock);
    return S_OK;
}

static const IMemoryBufferByteAccessVtbl mem_byte_access_vtbl =
{
    mem_byte_access_QueryInterface,
    mem_byte_access_AddRef,
    mem_byte_access_Release,
    mem_byte_access_GetBuffer,
};

DEFINE_IINSPECTABLE(mem_buffer_ref_closable, IClosable, struct mem_buffer_ref, IMemoryBufferReference_iface)

static HRESULT WINAPI mem_buffer_ref_closable_Close(IClosable *iface)
{
    struct mem_buffer_ref *impl = impl_from_IClosable(iface);

    AcquireSRWLockExclusive(&impl->block->lock);
    if (impl->in_block_list)
    {
        list_remove(&impl->block_entry);
        impl->in_block_list = FALSE;
    }
    ReleaseSRWLockExclusive(&impl->block->lock);

    mem_buffer_ref_fire_closed(impl);
    return S_OK;
}

static const IClosableVtbl mem_buffer_ref_closable_vtbl =
{
    mem_buffer_ref_closable_QueryInterface,
    mem_buffer_ref_closable_AddRef,
    mem_buffer_ref_closable_Release,
    mem_buffer_ref_closable_GetIids,
    mem_buffer_ref_closable_GetRuntimeClassName,
    mem_buffer_ref_closable_GetTrustLevel,
    mem_buffer_ref_closable_Close,
};

static inline struct mem_buffer *impl_from_IMemoryBuffer(IMemoryBuffer *iface)
{
    return CONTAINING_RECORD(iface, struct mem_buffer, IMemoryBuffer_iface);
}

static HRESULT WINAPI mem_buffer_QueryInterface(IMemoryBuffer *iface, REFIID riid, void **out)
{
    struct mem_buffer *impl = impl_from_IMemoryBuffer(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IMemoryBuffer))
    {
        *out = &impl->IMemoryBuffer_iface;
    }
    else if (IsEqualIID(riid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
    }
    else
    {
        WARN("interface %s not implemented\n", debugstr_guid(riid));
        return E_NOINTERFACE;
    }

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG WINAPI mem_buffer_AddRef(IMemoryBuffer *iface)
{
    struct mem_buffer *impl = impl_from_IMemoryBuffer(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI mem_buffer_Release(IMemoryBuffer *iface)
{
    struct mem_buffer *impl = impl_from_IMemoryBuffer(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        mem_block_release(impl->block);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI mem_buffer_GetIids(IMemoryBuffer *iface, ULONG *iid_count, IID **iids)
{
    IID *out;

    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(2 * sizeof(IID));
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IMemoryBuffer;
    out[1] = IID_IClosable;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI mem_buffer_GetRuntimeClassName(IMemoryBuffer *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.MemoryBuffer";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI mem_buffer_GetTrustLevel(IMemoryBuffer *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mem_buffer_CreateReference(IMemoryBuffer *iface, IMemoryBufferReference **reference)
{
    struct mem_buffer *impl = impl_from_IMemoryBuffer(iface);
    struct mem_buffer_ref *ref_obj;

    if (!reference) return E_POINTER;
    *reference = NULL;

    if (!(ref_obj = calloc(1, sizeof(*ref_obj))))
        return E_OUTOFMEMORY;

    ref_obj->IMemoryBufferReference_iface.lpVtbl = &mem_buffer_ref_vtbl;
    ref_obj->IMemoryBufferByteAccess_iface.lpVtbl = &mem_byte_access_vtbl;
    ref_obj->IClosable_iface.lpVtbl = &mem_buffer_ref_closable_vtbl;
    ref_obj->ref = 1;
    InitializeSRWLock(&ref_obj->lock);
    list_init(&ref_obj->closed_handlers);
    ref_obj->block = impl->block;
    mem_block_addref(impl->block);

    AcquireSRWLockExclusive(&impl->block->lock);
    if (impl->block->closed)
    {
        ref_obj->closed = TRUE;
    }
    else
    {
        list_add_tail(&impl->block->refs, &ref_obj->block_entry);
        ref_obj->in_block_list = TRUE;
    }
    ReleaseSRWLockExclusive(&impl->block->lock);

    *reference = &ref_obj->IMemoryBufferReference_iface;
    return S_OK;
}

static const IMemoryBufferVtbl mem_buffer_vtbl =
{
    mem_buffer_QueryInterface,
    mem_buffer_AddRef,
    mem_buffer_Release,
    mem_buffer_GetIids,
    mem_buffer_GetRuntimeClassName,
    mem_buffer_GetTrustLevel,
    mem_buffer_CreateReference,
};

DEFINE_IINSPECTABLE_(mem_buffer_closable, IClosable, struct mem_buffer, impl_mem_buffer_from_IClosable,
        IClosable_iface, &impl->IMemoryBuffer_iface)

static HRESULT WINAPI mem_buffer_closable_Close(IClosable *iface)
{
    struct mem_buffer *impl = impl_mem_buffer_from_IClosable(iface);
    struct mem_buffer_ref **to_close = NULL;
    size_t count = 0, cap = 0, i;
    struct mem_buffer_ref *ref_obj, *next;

    AcquireSRWLockExclusive(&impl->block->lock);
    if (!impl->block->closed)
    {
        impl->block->closed = TRUE;
        LIST_FOR_EACH_ENTRY_SAFE(ref_obj, next, &impl->block->refs, struct mem_buffer_ref, block_entry)
        {
            list_remove(&ref_obj->block_entry);
            ref_obj->in_block_list = FALSE;
            if (try_addref(&ref_obj->ref))
            {
                if (count == cap)
                {
                    size_t new_cap = cap ? cap * 2 : 8;
                    struct mem_buffer_ref **tmp = realloc(to_close, new_cap * sizeof(*to_close));
                    if (tmp)
                    {
                        to_close = tmp;
                        cap = new_cap;
                    }
                }
                if (count < cap)
                    to_close[count++] = ref_obj;
                else
                    IMemoryBufferReference_Release(&ref_obj->IMemoryBufferReference_iface);
            }
        }
    }
    ReleaseSRWLockExclusive(&impl->block->lock);

    for (i = 0; i < count; i++)
    {
        mem_buffer_ref_fire_closed(to_close[i]);
        IMemoryBufferReference_Release(&to_close[i]->IMemoryBufferReference_iface);
    }
    free(to_close);
    return S_OK;
}

static const IClosableVtbl mem_buffer_closable_vtbl =
{
    mem_buffer_closable_QueryInterface,
    mem_buffer_closable_AddRef,
    mem_buffer_closable_Release,
    mem_buffer_closable_GetIids,
    mem_buffer_closable_GetRuntimeClassName,
    mem_buffer_closable_GetTrustLevel,
    mem_buffer_closable_Close,
};

static HRESULT mem_buffer_create_from_block(struct mem_block *block, IMemoryBuffer **out)
{
    struct mem_buffer *impl;

    if (!(impl = calloc(1, sizeof(*impl))))
    {
        mem_block_release(block);
        return E_OUTOFMEMORY;
    }

    impl->IMemoryBuffer_iface.lpVtbl = &mem_buffer_vtbl;
    impl->IClosable_iface.lpVtbl = &mem_buffer_closable_vtbl;
    impl->ref = 1;
    impl->block = block;

    *out = &impl->IMemoryBuffer_iface;
    return S_OK;
}

HRESULT memory_buffer_create_over_ibuffer(IBuffer *input, IMemoryBuffer **out)
{
    IBufferByteAccess *access = NULL;
    struct mem_block *block;
    BYTE *ptr = NULL;
    UINT32 len = 0;
    HRESULT hr;

    if (!input || !out) return E_INVALIDARG;
    *out = NULL;

    hr = IBuffer_get_Length(input, &len);
    if (FAILED(hr)) return hr;

    hr = IBuffer_QueryInterface(input, &IID_IBufferByteAccess, (void **)&access);
    if (FAILED(hr)) return hr;
    hr = IBufferByteAccess_Buffer(access, &ptr);
    IBufferByteAccess_Release(access);
    if (FAILED(hr)) return hr;

    if (!(block = calloc(1, sizeof(*block))))
        return E_OUTOFMEMORY;

    block->ref = 1;
    InitializeSRWLock(&block->lock);
    list_init(&block->refs);
    block->data = ptr;
    block->capacity = len;
    block->backing_ibuffer = input;
    IBuffer_AddRef(input);

    return mem_buffer_create_from_block(block, out);
}

struct memory_buffer_factory
{
    IActivationFactory IActivationFactory_iface;
    IMemoryBufferFactory IMemoryBufferFactory_iface;
    LONG ref;
};

static inline struct memory_buffer_factory *impl_mbf_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct memory_buffer_factory, IActivationFactory_iface);
}

static HRESULT WINAPI mbf_QueryInterface(IActivationFactory *iface, REFIID riid, void **out)
{
    struct memory_buffer_factory *impl = impl_mbf_from_IActivationFactory(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
    }
    else if (IsEqualIID(riid, &IID_IMemoryBufferFactory))
    {
        *out = &impl->IMemoryBufferFactory_iface;
    }
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG WINAPI mbf_AddRef(IActivationFactory *iface)
{
    struct memory_buffer_factory *impl = impl_mbf_from_IActivationFactory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI mbf_Release(IActivationFactory *iface)
{
    struct memory_buffer_factory *impl = impl_mbf_from_IActivationFactory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI mbf_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(sizeof(IID));
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IMemoryBufferFactory;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI mbf_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.MemoryBuffer";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI mbf_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mbf_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl mbf_activation_vtbl =
{
    mbf_QueryInterface,
    mbf_AddRef,
    mbf_Release,
    mbf_GetIids,
    mbf_GetRuntimeClassName,
    mbf_GetTrustLevel,
    mbf_ActivateInstance,
};

DEFINE_IINSPECTABLE(mbf_factory, IMemoryBufferFactory, struct memory_buffer_factory, IActivationFactory_iface)

static HRESULT WINAPI mbf_factory_Create(IMemoryBufferFactory *iface, UINT32 capacity, IMemoryBuffer **value)
{
    struct mem_block *block;

    TRACE("(%p, %u, %p)\n", iface, capacity, value);

    if (!value || capacity > 0x7fffffffu)
        return E_INVALIDARG;
    *value = NULL;

    if (!(block = calloc(1, sizeof(*block))))
        return E_OUTOFMEMORY;

    if (capacity)
    {
        if (!(block->data = calloc(1, capacity)))
        {
            free(block);
            return E_OUTOFMEMORY;
        }
    }
    block->ref = 1;
    InitializeSRWLock(&block->lock);
    list_init(&block->refs);
    block->capacity = capacity;

    return mem_buffer_create_from_block(block, value);
}

static const IMemoryBufferFactoryVtbl mbf_factory_vtbl =
{
    mbf_factory_QueryInterface,
    mbf_factory_AddRef,
    mbf_factory_Release,
    mbf_factory_GetIids,
    mbf_factory_GetRuntimeClassName,
    mbf_factory_GetTrustLevel,
    mbf_factory_Create,
};

static struct memory_buffer_factory memory_buffer_factory =
{
    { &mbf_activation_vtbl },
    { &mbf_factory_vtbl },
    1
};

IActivationFactory *memory_buffer_activation_factory = &memory_buffer_factory.IActivationFactory_iface;

/***********************************************************************
 *      Windows.Foundation.Deferral
 */
struct deferral
{
    IDeferral IDeferral_iface;
    IClosable IClosable_iface;
    LONG ref;
    IDeferralCompletedHandler *handler;
};

static inline struct deferral *impl_from_IDeferral(IDeferral *iface)
{
    return CONTAINING_RECORD(iface, struct deferral, IDeferral_iface);
}

static HRESULT WINAPI deferral_QueryInterface(IDeferral *iface, REFIID riid, void **out)
{
    struct deferral *impl = impl_from_IDeferral(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IDeferral))
    {
        *out = &impl->IDeferral_iface;
    }
    else if (IsEqualIID(riid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface;
    }
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG WINAPI deferral_AddRef(IDeferral *iface)
{
    struct deferral *impl = impl_from_IDeferral(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI deferral_Release(IDeferral *iface)
{
    struct deferral *impl = impl_from_IDeferral(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        IDeferralCompletedHandler *h = InterlockedExchangePointer((void **)&impl->handler, NULL);
        if (h)
            IDeferralCompletedHandler_Release(h);
        free(impl);
    }
    return ref;
}

static HRESULT WINAPI deferral_GetIids(IDeferral *iface, ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(2 * sizeof(IID));
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IDeferral;
    out[1] = IID_IClosable;
    *iid_count = 2;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI deferral_GetRuntimeClassName(IDeferral *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Deferral";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI deferral_GetTrustLevel(IDeferral *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI deferral_Complete(IDeferral *iface)
{
    struct deferral *impl = impl_from_IDeferral(iface);
    IDeferralCompletedHandler *h = InterlockedExchangePointer((void **)&impl->handler, NULL);

    if (h)
    {
        HRESULT hr = IDeferralCompletedHandler_Invoke(h);
        IDeferralCompletedHandler_Release(h);
        return hr;
    }
    return S_OK;
}

static const IDeferralVtbl deferral_vtbl =
{
    deferral_QueryInterface,
    deferral_AddRef,
    deferral_Release,
    deferral_GetIids,
    deferral_GetRuntimeClassName,
    deferral_GetTrustLevel,
    deferral_Complete,
};

DEFINE_IINSPECTABLE_(deferral_closable, IClosable, struct deferral, impl_deferral_from_IClosable,
        IClosable_iface, &impl->IDeferral_iface)

static HRESULT WINAPI deferral_closable_Close(IClosable *iface)
{
    struct deferral *impl = impl_deferral_from_IClosable(iface);
    return deferral_Complete(&impl->IDeferral_iface);
}

static const IClosableVtbl deferral_closable_vtbl =
{
    deferral_closable_QueryInterface,
    deferral_closable_AddRef,
    deferral_closable_Release,
    deferral_closable_GetIids,
    deferral_closable_GetRuntimeClassName,
    deferral_closable_GetTrustLevel,
    deferral_closable_Close,
};

struct deferral_factory
{
    IActivationFactory IActivationFactory_iface;
    IDeferralFactory IDeferralFactory_iface;
    LONG ref;
};

static inline struct deferral_factory *impl_df_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct deferral_factory, IActivationFactory_iface);
}

static HRESULT WINAPI df_QueryInterface(IActivationFactory *iface, REFIID riid, void **out)
{
    struct deferral_factory *impl = impl_df_from_IActivationFactory(iface);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!riid) return E_INVALIDARG;

    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_IInspectable) ||
        IsEqualIID(riid, &IID_IAgileObject) ||
        IsEqualIID(riid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
    }
    else if (IsEqualIID(riid, &IID_IDeferralFactory))
    {
        *out = &impl->IDeferralFactory_iface;
    }
    else
        return E_NOINTERFACE;

    IUnknown_AddRef((IUnknown *)*out);
    return S_OK;
}

static ULONG WINAPI df_AddRef(IActivationFactory *iface)
{
    struct deferral_factory *impl = impl_df_from_IActivationFactory(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI df_Release(IActivationFactory *iface)
{
    struct deferral_factory *impl = impl_df_from_IActivationFactory(iface);
    return InterlockedDecrement(&impl->ref);
}

static HRESULT WINAPI df_GetIids(IActivationFactory *iface, ULONG *iid_count, IID **iids)
{
    IID *out;
    if (!iid_count || !iids) return E_POINTER;
    out = CoTaskMemAlloc(sizeof(IID));
    if (!out) return E_OUTOFMEMORY;
    out[0] = IID_IDeferralFactory;
    *iid_count = 1;
    *iids = out;
    return S_OK;
}

static HRESULT WINAPI df_GetRuntimeClassName(IActivationFactory *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.Deferral";
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI df_GetTrustLevel(IActivationFactory *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI df_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl df_activation_vtbl =
{
    df_QueryInterface,
    df_AddRef,
    df_Release,
    df_GetIids,
    df_GetRuntimeClassName,
    df_GetTrustLevel,
    df_ActivateInstance,
};

DEFINE_IINSPECTABLE(df_factory, IDeferralFactory, struct deferral_factory, IActivationFactory_iface)

static HRESULT WINAPI df_factory_Create(IDeferralFactory *iface, IDeferralCompletedHandler *handler, IDeferral **result)
{
    struct deferral *impl;

    TRACE("(%p, %p, %p)\n", iface, handler, result);

    if (!handler || !result)
        return E_INVALIDARG;
    *result = NULL;

    if (!(impl = calloc(1, sizeof(*impl))))
        return E_OUTOFMEMORY;

    impl->IDeferral_iface.lpVtbl = &deferral_vtbl;
    impl->IClosable_iface.lpVtbl = &deferral_closable_vtbl;
    impl->ref = 1;
    impl->handler = handler;
    IDeferralCompletedHandler_AddRef(handler);

    *result = &impl->IDeferral_iface;
    return S_OK;
}

static const IDeferralFactoryVtbl df_factory_vtbl =
{
    df_factory_QueryInterface,
    df_factory_AddRef,
    df_factory_Release,
    df_factory_GetIids,
    df_factory_GetRuntimeClassName,
    df_factory_GetTrustLevel,
    df_factory_Create,
};

static struct deferral_factory deferral_factory =
{
    { &df_activation_vtbl },
    { &df_factory_vtbl },
    1
};

IActivationFactory *deferral_activation_factory = &deferral_factory.IActivationFactory_iface;
