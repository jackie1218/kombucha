/*
 * Copyright 2025 Piotr Caban
 * Copyright 2025 Vibhav Pant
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

#define COBJMACROS

#include <math.h>
#include <malloc.h>

#include "initguid.h"
#include "roapi.h"
#include "winstring.h"
#define WIDL_using_Windows_Foundation
#include "windows.foundation.h"
#include "wine/asm.h"
#include "wine/debug.h"

#include "cxx.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(vccorlib);

CREATE_TYPE_INFO_VTABLE

HRESULT __cdecl InitializeData(int type)
{
    HRESULT hres;

    FIXME("(%d) semi-stub\n", type);

    if (!type) return S_OK;

    hres = RoInitialize(type == 1 ? RO_INIT_SINGLETHREADED : RO_INIT_MULTITHREADED);
    if (FAILED(hres)) return hres;
    return S_OK;
}

void __cdecl UninitializeData(int type)
{
    TRACE("(%d)\n", type);

    if (type) RoUninitialize();
}

HRESULT WINAPI GetActivationFactoryByPCWSTR(const WCHAR *name, const GUID *iid, void **out)
{
    HSTRING_HEADER hdr;
    HSTRING str;
    HRESULT hr;

    TRACE("(%s, %s, %p)\n", debugstr_w(name), debugstr_guid(iid), out);

    /* Use a fast-pass string to avoid an allocation. */
    hr = WindowsCreateStringReference(name, wcslen(name), &hdr, &str);
    if (FAILED(hr)) return hr;

    return RoGetActivationFactory(str, iid, out);
}

HRESULT WINAPI GetIidsFn(unsigned int count, unsigned int *copied, const GUID *src, GUID **dest)
{
    TRACE("(%u, %p, %p, %p)\n", count, copied, src, dest);

    if (!(*dest = CoTaskMemAlloc(count * sizeof(*src))))
    {
        *copied = 0;
        return E_OUTOFMEMORY;
    }

    *copied = count;
    memcpy(*dest, src, count * sizeof(*src));

    return S_OK;
}

static void *try_Allocate(size_t size)
{
    return malloc(size);
}

void *__cdecl Allocate(size_t size)
{
    void *addr;

    TRACE("(%Iu)\n", size);

    if (!(addr = try_Allocate(size)))
        __abi_WinRTraiseOutOfMemoryException();
    return addr;
}

static void *try_AllocateException(size_t size)
{
    struct exception_alloc *base;

    if (!(base = try_Allocate(offsetof(struct exception_alloc, data[size]))))
        return NULL;
    return &base->data;
}

void *__cdecl AllocateException(size_t size)
{
    void *addr;

    TRACE("(%Iu)\n", size);

    if (!(addr = try_AllocateException(size)))
        __abi_WinRTraiseOutOfMemoryException();
    return addr;
}

void __cdecl Free(void *addr)
{
    TRACE("(%p)\n", addr);

    free(addr);
}

void __cdecl FreeException(void *addr)
{
    struct exception_alloc *base = CONTAINING_RECORD(addr, struct exception_alloc, data);

    TRACE("(%p)\n", addr);

    Free(base);
}

static inline struct control_block *impl_from_IWeakReference(IWeakReference *iface)
{
    return CONTAINING_RECORD(iface, struct control_block, IWeakReference_iface);
}

static HRESULT WINAPI control_block_QueryInterface(IWeakReference *iface, const GUID *iid, void **out)
{
    struct control_block *impl = impl_from_IWeakReference(iface);

    TRACE("(%p, %s, %p)", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IWeakReference))
    {
        IWeakReference_AddRef((*out = &impl->IWeakReference_iface));
        return S_OK;
    }

    *out = NULL;
    ERR("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI control_block_AddRef(IWeakReference *iface)
{
    struct control_block *impl = impl_from_IWeakReference(iface);

    TRACE("(%p)\n", iface);

    return InterlockedIncrement(&impl->ref_weak);
}

static ULONG WINAPI control_block_Release(IWeakReference *iface)
{
    struct control_block *impl = impl_from_IWeakReference(iface);
    ULONG ref = InterlockedDecrement(&impl->ref_weak);

    TRACE("(%p)\n", iface);

    if (!ref) Free(impl);
    return ref;
}

static HRESULT WINAPI control_block_Resolve(IWeakReference *iface, const GUID *iid, IInspectable **out)
{
    struct control_block *impl = impl_from_IWeakReference(iface);
    HRESULT hr;
    LONG ref;

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);

    do
    {
        ref = ReadNoFence(&impl->ref_strong);
        if (ref <= 0)
            return S_OK;
    } while (ref != InterlockedCompareExchange(&impl->ref_strong, ref + 1, ref));

    hr = IUnknown_QueryInterface(impl->object, iid, (void **)out);
    IUnknown_Release(impl->object);
    return hr;
}

static const IWeakReferenceVtbl control_block_vtbl =
{
    control_block_QueryInterface,
    control_block_AddRef,
    control_block_Release,
    control_block_Resolve,
};

void *__cdecl AllocateWithWeakRef(ptrdiff_t offset, size_t size)
{
    const size_t inline_max = sizeof(void *) == 8 ? 128 : 64;
    struct control_block *weakref;
    void *object;

    TRACE("(%Iu, %Iu)\n", offset, size);

    if (size > inline_max)
    {
        weakref = Allocate(sizeof(*weakref));
        if (!(object = try_Allocate(size)))
        {
            Free(weakref);
            __abi_WinRTraiseOutOfMemoryException();
        }
        weakref->is_inline = FALSE;
    }
    else /* Perform an inline allocation */
    {
        weakref = Allocate(sizeof(*weakref) + size);
        object = (char *)weakref + sizeof(*weakref);
        weakref->is_inline = TRUE;
    }

    *(struct control_block **)((char *)object + offset) = weakref;
    weakref->IWeakReference_iface.lpVtbl = &control_block_vtbl;
    weakref->object = object;
    weakref->ref_strong = weakref->ref_weak = 1;
    weakref->is_aligned = FALSE;
    weakref->is_exception = FALSE;

    return weakref->object;
}

void *__cdecl AllocateExceptionWithWeakRef(ptrdiff_t offset, size_t size)
{
    struct control_block *weakref;
    void *excp;

    TRACE("(%Iu, %Iu)\n", offset, size);

    /* AllocateExceptionWithWeakRef does not store the control block inline, regardless of size. */
    weakref = Allocate(sizeof(*weakref));
    if (!(excp = try_AllocateException(size)))
    {
        Free(weakref);
        __abi_WinRTraiseOutOfMemoryException();
    }
    *(struct control_block **)((char *)excp + offset) = weakref;
    weakref->IWeakReference_iface.lpVtbl = &control_block_vtbl;
    weakref->object = excp;
    weakref->ref_strong = weakref->ref_weak = 1;
    weakref->is_inline = FALSE;
    weakref->is_aligned = FALSE;
    weakref->is_exception = TRUE;

    return excp;
}

void *__cdecl AlignedAllocate(size_t size, size_t align)
{
    void *addr;

    TRACE("(%Iu, %Iu)\n", size, align);

    if (!align) align = 1;
    if (!(addr = _aligned_malloc(size ? size : 1, align)))
        __abi_WinRTraiseOutOfMemoryException();
    return addr;
}

void *__cdecl AlignedAllocateWithWeakRef(ptrdiff_t offset, size_t size, size_t align)
{
    struct control_block *weakref;
    void *object;

    TRACE("(%Iu, %Iu, %Iu)\n", offset, size, align);

    if (!align) align = 1;
    weakref = Allocate(sizeof(*weakref));
    if (!(object = _aligned_malloc(size ? size : 1, align)))
    {
        Free(weakref);
        __abi_WinRTraiseOutOfMemoryException();
    }

    *(struct control_block **)((char *)object + offset) = weakref;
    weakref->IWeakReference_iface.lpVtbl = &control_block_vtbl;
    weakref->object = object;
    weakref->ref_strong = weakref->ref_weak = 1;
    weakref->is_inline = FALSE;
    weakref->is_aligned = TRUE;
    weakref->is_exception = FALSE;

    return object;
}

void *__cdecl AlignedAllocateException(size_t size, size_t align)
{
    struct exception_alloc *base;

    TRACE("(%Iu, %Iu)\n", size, align);

    if (!align) align = 1;
    if (!(base = _aligned_offset_malloc(offsetof(struct exception_alloc, data[size]),
                                        align, offsetof(struct exception_alloc, data))))
        __abi_WinRTraiseOutOfMemoryException();
    return &base->data;
}

void *__cdecl AlignedAllocateExceptionWithWeakRef(ptrdiff_t offset, size_t size, size_t align)
{
    struct control_block *weakref;
    struct exception_alloc *base;
    void *excp;

    TRACE("(%Iu, %Iu, %Iu)\n", offset, size, align);

    if (!align) align = 1;
    weakref = Allocate(sizeof(*weakref));
    if (!(base = _aligned_offset_malloc(offsetof(struct exception_alloc, data[size]),
                                        align, offsetof(struct exception_alloc, data))))
    {
        Free(weakref);
        __abi_WinRTraiseOutOfMemoryException();
    }
    excp = &base->data;
    *(struct control_block **)((char *)excp + offset) = weakref;
    weakref->IWeakReference_iface.lpVtbl = &control_block_vtbl;
    weakref->object = excp;
    weakref->ref_strong = weakref->ref_weak = 1;
    weakref->is_inline = FALSE;
    weakref->is_aligned = TRUE;
    weakref->is_exception = TRUE;

    return excp;
}

void __cdecl AlignedFree(void *addr)
{
    TRACE("(%p)\n", addr);
    _aligned_free(addr);
}

void __cdecl AlignedFreeException(void *addr)
{
    TRACE("(%p)\n", addr);
    if (!addr) return;
    _aligned_free(CONTAINING_RECORD(addr, struct exception_alloc, data));
}

DEFINE_THISCALL_WRAPPER(control_block_InitControlBlock, 20)
void __thiscall control_block_InitControlBlock(struct control_block *weakref, void *object,
                                               bool is_inline, bool is_aligned, bool is_exception)
{
    TRACE("(%p, %p, %d, %d, %d)\n", weakref, object, is_inline, is_aligned, is_exception);

    weakref->IWeakReference_iface.lpVtbl = &control_block_vtbl;
    weakref->ref_weak = 1;
    weakref->ref_strong = 1;
    weakref->object = object;
    weakref->is_inline = is_inline;
    weakref->is_aligned = is_aligned;
    weakref->is_exception = is_exception;
}

HRESULT WINAPI control_block___abi_Resolve(IWeakReference *iface, const GUID *iid, IInspectable **out)
{
    return control_block_Resolve(iface, iid, out);
}

DEFINE_THISCALL_WRAPPER(control_block_ReleaseTarget, 4)
void __thiscall control_block_ReleaseTarget(struct control_block *weakref)
{
    void *object;

    TRACE("(%p)\n", weakref);

    if (weakref->is_inline || ReadNoFence(&weakref->ref_strong) >= 0) return;
    if ((object = InterlockedCompareExchangePointer((void *)&weakref->object, NULL, weakref->object)))
    {
        if (weakref->is_exception)
        {
            if (weakref->is_aligned)
                AlignedFreeException(object);
            else
                FreeException(object);
        }
        else if (weakref->is_aligned)
            AlignedFree(object);
        else
            Free(object);
    }
}

IWeakReference *WINAPI GetWeakReference(IUnknown *obj)
{
    IWeakReferenceSource *src;
    IWeakReference *ref;
    HRESULT hr;

    TRACE("(%p)\n", obj);

    if (!obj)
        __abi_WinRTraiseInvalidArgumentException();
    if (SUCCEEDED((hr = IUnknown_QueryInterface(obj, &IID_IWeakReferenceSource, (void **)&src))))
    {
        hr = IWeakReferenceSource_GetWeakReference(src, &ref);
        IWeakReferenceSource_Release(src);
    }
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);

    return ref;
}

IUnknown *WINAPI ResolveWeakReference(const GUID *iid, IWeakReference **weakref)
{
    IUnknown *obj = NULL;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_guid(iid), weakref);

    if (*weakref && FAILED((hr = IWeakReference_Resolve(*weakref, iid, (IInspectable **)&obj))))
        __abi_WinRTraiseCOMException(hr);

    return obj;
}

struct __abi_type_descriptor
{
    const WCHAR *name;
    int type_id;
};

struct platform_type
{
    IInspectable IInspectable_iface;
    IStringable IPrintable_iface;
    IClosable IClosable_iface;
    IUnknown *marshal;
    const struct __abi_type_descriptor *desc;
    LONG ref;
    bool owns_desc;
    struct __abi_type_descriptor owned_desc;
    WCHAR *owned_name;
};

static inline struct platform_type *impl_from_IInspectable(IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct platform_type, IInspectable_iface);
}

HRESULT WINAPI platform_type_QueryInterface(IInspectable *iface, const GUID *iid, void **out)
{
    struct platform_type *impl = impl_from_IInspectable(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject))
    {
        IInspectable_AddRef((*out = &impl->IInspectable_iface));
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPrintable))
    {
        IStringable_AddRef((*out = &impl->IPrintable_iface));
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        IClosable_AddRef((*out = &impl->IClosable_iface));
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal))
        return IUnknown_QueryInterface(impl->marshal, iid, out);

    ERR("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI platform_type_AddRef(IInspectable *iface)
{
    struct platform_type *impl = impl_from_IInspectable(iface);
    TRACE("(%p)\n", iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI platform_type_Release(IInspectable *iface)
{
    struct platform_type *impl = impl_from_IInspectable(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    TRACE("(%p)\n", iface);

    if (!ref)
    {
        if (impl->owns_desc)
        {
            free(impl->owned_name);
            impl->owned_name = NULL;
        }
        IUnknown_Release(impl->marshal);
        Free(impl);
    }
    return ref;
}

static HRESULT WINAPI platform_type_GetIids(IInspectable *iface, ULONG *count, GUID **iids)
{
    FIXME("(%p, %p, %p) stub\n", iface, count, iids);
    return E_NOTIMPL;
}

static HRESULT WINAPI platform_type_GetRuntimeClassName(IInspectable *iface, HSTRING *name)
{
    static const WCHAR *str = L"Platform.Type";

    TRACE("(%p, %p)\n", iface, name);
    return WindowsCreateString(str, wcslen(str), name);
}

static HRESULT WINAPI platform_type_GetTrustLevel(IInspectable *iface, TrustLevel *level)
{
    FIXME("(%p, %p) stub\n", iface, level);
    return E_NOTIMPL;
}

DEFINE_RTTI_DATA(platform_type, 0, ".?AVType@Platform@@");
COM_VTABLE_RTTI_START(IInspectable, platform_type)
COM_VTABLE_ENTRY(platform_type_QueryInterface)
COM_VTABLE_ENTRY(platform_type_AddRef)
COM_VTABLE_ENTRY(platform_type_Release)
COM_VTABLE_ENTRY(platform_type_GetIids)
COM_VTABLE_ENTRY(platform_type_GetRuntimeClassName)
COM_VTABLE_ENTRY(platform_type_GetTrustLevel)
COM_VTABLE_RTTI_END;

DEFINE_IINSPECTABLE_(platform_type_printable, IStringable, struct platform_type,
    impl_platform_type_from_IStringable, IPrintable_iface, &impl->IInspectable_iface);

static HRESULT WINAPI platform_type_printable_ToString(IStringable *iface, HSTRING *str)
{
    struct platform_type *impl = impl_platform_type_from_IStringable(iface);

    TRACE("(%p, %p)\n", iface, str);

    return WindowsCreateString(impl->desc->name, impl->desc->name ? wcslen(impl->desc->name ) : 0, str);
}

DEFINE_RTTI_DATA(platform_type_printable, offsetof(struct platform_type, IPrintable_iface), ".?AVType@Platform@@");
COM_VTABLE_RTTI_START(IStringable, platform_type_printable)
COM_VTABLE_ENTRY(platform_type_printable_QueryInterface)
COM_VTABLE_ENTRY(platform_type_printable_AddRef)
COM_VTABLE_ENTRY(platform_type_printable_Release)
COM_VTABLE_ENTRY(platform_type_printable_GetIids)
COM_VTABLE_ENTRY(platform_type_printable_GetRuntimeClassName)
COM_VTABLE_ENTRY(platform_type_printable_GetTrustLevel)
COM_VTABLE_ENTRY(platform_type_printable_ToString)
COM_VTABLE_RTTI_END;

DEFINE_IINSPECTABLE(platform_type_closable, IClosable, struct platform_type, IInspectable_iface);

static HRESULT WINAPI platform_type_closable_Close(IClosable *iface)
{
    FIXME("(%p) stub\n", iface);
    return E_NOTIMPL;
}

DEFINE_RTTI_DATA(platform_type_closable, offsetof(struct platform_type, IClosable_iface), ".?AVType@Platform@@");
COM_VTABLE_RTTI_START(IClosable, platform_type_closable)
COM_VTABLE_ENTRY(platform_type_closable_QueryInterface)
COM_VTABLE_ENTRY(platform_type_closable_AddRef)
COM_VTABLE_ENTRY(platform_type_closable_Release)
COM_VTABLE_ENTRY(platform_type_closable_GetIids)
COM_VTABLE_ENTRY(platform_type_closable_GetRuntimeClassName)
COM_VTABLE_ENTRY(platform_type_closable_GetTrustLevel)
COM_VTABLE_ENTRY(platform_type_closable_Close)
COM_VTABLE_RTTI_END;

extern void __cdecl DECLSPEC_NORETURN _purecall(void);

static HRESULT WINAPI platform_object_QueryInterface(IInspectable *iface, const GUID *iid, void **out)
{
    TRACE("(%p, %p, %p)\n", iface, debugstr_guid(iid), out);
    _purecall();
}

static ULONG WINAPI platform_object_AddRef(IInspectable *iface)
{
    TRACE("(%p)\n", iface);
    _purecall();
}

static ULONG WINAPI platform_object_Release(IInspectable *iface)
{
    TRACE("(%p)\n", iface);
    _purecall();
}

static HRESULT WINAPI platform_object_GetIids(IInspectable *iface, ULONG *count, GUID **iids)
{
    TRACE("(%p, %p, %p)\n", iface, count, iids);
    _purecall();
}

static HRESULT WINAPI platform_object_GetRuntimeClassName(IInspectable *iface, HSTRING *name)
{
    TRACE("(%p, %p)\n", iface, name);
    _purecall();
}

static HRESULT WINAPI platform_object_GetTrustLevel(IInspectable *iface, TrustLevel *level)
{
    TRACE("(%p, %p)\n", iface, level);
    _purecall();
}

DEFINE_RTTI_DATA(platform_object, 0, ".?AVObject@Platform@@");
COM_VTABLE_RTTI_START(IInspectable, platform_object)
COM_VTABLE_ENTRY(platform_object_QueryInterface)
COM_VTABLE_ENTRY(platform_object_AddRef)
COM_VTABLE_ENTRY(platform_object_Release)
COM_VTABLE_ENTRY(platform_object_GetIids)
COM_VTABLE_ENTRY(platform_object_GetRuntimeClassName)
COM_VTABLE_ENTRY(platform_object_GetTrustLevel)
COM_VTABLE_RTTI_END;

static void init_platform_type(void *base)
{
    INIT_RTTI(type_info, base);
    INIT_RTTI(platform_type, base);
    INIT_RTTI(platform_type_printable, base);
    INIT_RTTI(platform_type_closable, base);
    INIT_RTTI(platform_object, base);
}

static const char *debugstr_abi_type_descriptor(const struct __abi_type_descriptor *desc)
{
    if (!desc) return "(null)";

    return wine_dbg_sprintf("{%s, %d}", debugstr_w(desc->name), desc->type_id);
}

void *WINAPI __abi_make_type_id(const struct __abi_type_descriptor *desc)
{
    /* TODO:
     * Implement IEquatable. */
    struct platform_type *obj;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_abi_type_descriptor(desc));

    obj = Allocate(sizeof(*obj));
    obj->IInspectable_iface.lpVtbl = &platform_type_vtable.vtable;
    obj->IPrintable_iface.lpVtbl = &platform_type_printable_vtable.vtable;
    obj->IClosable_iface.lpVtbl = &platform_type_closable_vtable.vtable;
    obj->desc = desc;
    obj->ref = 1;
    obj->owns_desc = FALSE;
    obj->owned_desc.name = NULL;
    obj->owned_desc.type_id = 0;
    obj->owned_name = NULL;
    hr = CoCreateFreeThreadedMarshaler((IUnknown *)&obj->IInspectable_iface, &obj->marshal);
    if (FAILED(hr))
    {
        Free(obj);
        __abi_WinRTraiseCOMException(hr);
    }
    return &obj->IInspectable_iface;
}

bool __cdecl platform_type_Equals_Object(struct platform_type *this, struct platform_type *object)
{
    TRACE("(%p, %p)\n", this, object);

    if (this == object)
        return TRUE;
    if (!this || !object || !this->desc || !object->desc)
        return FALSE;
    if (this->desc == object->desc)
        return TRUE;
    if (this->desc->name && object->desc->name)
        return !wcscmp(this->desc->name, object->desc->name);
    return FALSE;
}

int __cdecl platform_type_GetTypeCode(struct platform_type *this)
{
    TRACE("(%p)\n", this);

    return this->desc->type_id;
}

HSTRING __cdecl platform_type_ToString(struct platform_type *this)
{
    HSTRING str = NULL;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED(hr = IStringable_ToString(&this->IPrintable_iface, &str)))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl platform_type_get_FullName(struct platform_type *type)
{
    TRACE("(%p)\n", type);

    return platform_type_ToString(type);
}

enum typecode
{
    TYPECODE_BOOLEAN = 3,
    TYPECODE_CHAR16 = 4,
    TYPECODE_UINT8 = 6,
    TYPECODE_INT16 = 7,
    TYPECODE_UINT16 = 8,
    TYPECODE_INT32 = 9,
    TYPECODE_UINT32 = 10,
    TYPECODE_INT64 = 11,
    TYPECODE_UINT64 = 12,
    TYPECODE_SINGLE = 13,
    TYPECODE_DOUBLE = 14,
    TYPECODE_DATETIME = 16,
    TYPECODE_STRING = 18,
    TYPECODE_TIMESPAN = 19,
    TYPECODE_POINT = 20,
    TYPECODE_SIZE = 21,
    TYPECODE_RECT = 22,
    TYPECODE_GUID = 23,
};

static const char *debugstr_typecode(int typecode)
{
    static const char *str[] =  {
        [TYPECODE_BOOLEAN] = "Boolean",
        [TYPECODE_CHAR16] = "char16",
        [TYPECODE_UINT8] = "uint8",
        [TYPECODE_INT16] = "int16",
        [TYPECODE_UINT16] = "uint16",
        [TYPECODE_INT32] = "int32",
        [TYPECODE_UINT32] = "uint32",
        [TYPECODE_INT64] = "int64",
        [TYPECODE_UINT64] = "uint64",
        [TYPECODE_SINGLE] = "float32",
        [TYPECODE_DOUBLE] = "double",
        [TYPECODE_DATETIME] = "DateTime",
        [TYPECODE_STRING] = "String",
        [TYPECODE_POINT] = "Point",
        [TYPECODE_SIZE] = "Size",
        [TYPECODE_RECT] = "Rect",
        [TYPECODE_GUID] = "Guid",
    };
    if (typecode < ARRAY_SIZE(str) && str[typecode]) return wine_dbg_sprintf("%s", str[typecode]);
    return wine_dbg_sprintf("%d", typecode);
}

void *WINAPI CreateValue(int typecode, const void *val)
{
    IPropertyValueStatics *statics;
    IInspectable *obj;
    HRESULT hr;

    TRACE("(%s, %p)\n", debugstr_typecode(typecode), val);

    hr = GetActivationFactoryByPCWSTR(RuntimeClass_Windows_Foundation_PropertyValue, &IID_IPropertyValueStatics,
                                      (void **)&statics);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);
    switch (typecode)
    {
    case TYPECODE_BOOLEAN:
        hr = IPropertyValueStatics_CreateBoolean(statics, *(boolean *)val, &obj);
        break;
    case TYPECODE_CHAR16:
        hr = IPropertyValueStatics_CreateChar16(statics, *(WCHAR *)val, &obj);
        break;
    case TYPECODE_UINT8:
        hr = IPropertyValueStatics_CreateUInt8(statics, *(BYTE *)val, &obj);
        break;
    case TYPECODE_UINT16:
        hr = IPropertyValueStatics_CreateUInt16(statics, *(UINT16 *)val, &obj);
        break;
    case TYPECODE_INT16:
        hr = IPropertyValueStatics_CreateInt16(statics, *(INT16 *)val, &obj);
        break;
    case TYPECODE_INT32:
        hr = IPropertyValueStatics_CreateInt32(statics, *(INT32 *)val, &obj);
        break;
    case TYPECODE_UINT32:
        hr = IPropertyValueStatics_CreateUInt32(statics, *(UINT32 *)val, &obj);
        break;
    case TYPECODE_INT64:
        hr = IPropertyValueStatics_CreateInt64(statics, *(INT64 *)val, &obj);
        break;
    case TYPECODE_UINT64:
        hr = IPropertyValueStatics_CreateUInt64(statics, *(UINT64 *)val, &obj);
        break;
    case TYPECODE_SINGLE:
        hr = IPropertyValueStatics_CreateSingle(statics, *(FLOAT *)val, &obj);
        break;
    case TYPECODE_DOUBLE:
        hr = IPropertyValueStatics_CreateDouble(statics, *(DOUBLE *)val, &obj);
        break;
    case TYPECODE_DATETIME:
        hr = IPropertyValueStatics_CreateDateTime(statics, *(DateTime *)val, &obj);
        break;
    case TYPECODE_STRING:
        hr = IPropertyValueStatics_CreateString(statics, *(HSTRING *)val, &obj);
        break;
    case TYPECODE_TIMESPAN:
        hr = IPropertyValueStatics_CreateTimeSpan(statics, *(TimeSpan *)val, &obj);
        break;
    case TYPECODE_POINT:
        hr = IPropertyValueStatics_CreatePoint(statics, *(Point *)val, &obj);
        break;
    case TYPECODE_SIZE:
        hr = IPropertyValueStatics_CreateSize(statics, *(Size *)val, &obj);
        break;
    case TYPECODE_RECT:
        hr = IPropertyValueStatics_CreateRect(statics, *(Rect *)val, &obj);
        break;
    case TYPECODE_GUID:
        hr = IPropertyValueStatics_CreateGuid(statics, *(GUID *)val, &obj);
        break;
    default:
        obj = NULL;
        hr = S_OK;
        break;
    }

    IPropertyValueStatics_Release(statics);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);
    return obj;
}

static HRESULT hstring_sprintf(HSTRING *out, const WCHAR *fmt, ...)
{
    WCHAR buf[100];
    va_list args;
    int len;

    va_start(args, fmt);
    len = vswprintf(buf, ARRAY_SIZE(buf), fmt, args);
    va_end(args);
    return WindowsCreateString(buf, len, out);
}

HSTRING __cdecl Guid_ToString(const GUID *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%s)\n", debugstr_guid(this));

    hr = hstring_sprintf(&str, L"{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}", this->Data1, this->Data2,
                         this->Data3, this->Data4[0], this->Data4[1], this->Data4[2], this->Data4[3], this->Data4[4],
                         this->Data4[5], this->Data4[6], this->Data4[7]);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl Boolean_ToString(const boolean *this)
{
    const WCHAR *strW;
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    strW = *this ? L"true" : L"false";
    if (FAILED((hr = WindowsCreateString(strW, wcslen(strW), &str))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl char16_ToString(const WCHAR *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p): stub!\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%c", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl float32_ToString(const FLOAT *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%g", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl float64_ToString(const DOUBLE *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%g", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl int16_ToString(const INT16 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%hd", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl int32_ToString(const INT32 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%I32d", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl int64_ToString(const INT64 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%I64d", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl int8_ToString(const INT8 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%hhd", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl uint16_ToString(const UINT16 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%hu", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl uint32_ToString(const UINT32 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%I32u", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl uint64_ToString(const UINT64 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%I64u", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING __cdecl uint8_ToString(const UINT8 *this)
{
    HSTRING str;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (FAILED((hr = hstring_sprintf(&str, L"%hhu", *this))))
        __abi_WinRTraiseCOMException(hr);
    return str;
}

HSTRING WINAPI __abi_ObjectToString(IUnknown *obj, bool try_stringable)
{
    IInspectable *inspectable;
    IPropertyValue *propval;
    IStringable *stringable;
    HSTRING val = NULL;
    HRESULT hr = S_OK;

    TRACE("(%p, %d)\n", obj, try_stringable);

    if (!obj) return NULL;
    /* If try_stringable is true, native will first query for IStringable, and then IPrintable (which is just an alias
     * for IStringable). */
    if (try_stringable && (SUCCEEDED(IUnknown_QueryInterface(obj, &IID_IStringable, (void **)&stringable)) ||
                           SUCCEEDED(IUnknown_QueryInterface(obj, &IID_IPrintable, (void **)&stringable))))
    {
        hr = IStringable_ToString(stringable, &val);
        IStringable_Release(stringable);
    }
    /* Next, native checks if this is an boxed type (IPropertyValue) storing a numeric-like or string value. */
    else if (SUCCEEDED(IUnknown_QueryInterface(obj, &IID_IPropertyValue, (void **)&propval)))
    {
        PropertyType type;

        if (SUCCEEDED((hr = IPropertyValue_get_Type(propval, &type))))
        {
#define PROPVAL_SIMPLE(prop_type, pfx, c_type)                                        \
    case PropertyType_##prop_type:                                                    \
    {                                                                                 \
        c_type prop_type_##val;                                                       \
        if (SUCCEEDED(hr = IPropertyValue_Get##prop_type(propval, &prop_type_##val))) \
        {                                                                             \
           IPropertyValue_Release(propval);                                           \
           return pfx##_ToString(&prop_type_##val);                                   \
        }                                                                             \
        break;                                                                        \
    }
            switch (type)
            {
            PROPVAL_SIMPLE(Char16, char16, WCHAR)
            PROPVAL_SIMPLE(UInt8, uint8, UINT8)
            PROPVAL_SIMPLE(Int16, int16, INT16)
            PROPVAL_SIMPLE(UInt16, uint16, UINT16)
            PROPVAL_SIMPLE(Int32, int32, INT32)
            PROPVAL_SIMPLE(UInt32, uint32, UINT32)
            PROPVAL_SIMPLE(Int64, int64, INT64)
            PROPVAL_SIMPLE(UInt64, uint64, UINT64)
            PROPVAL_SIMPLE(Single, float32, FLOAT)
            PROPVAL_SIMPLE(Double, float64, DOUBLE)
            PROPVAL_SIMPLE(Boolean, Boolean, boolean)
            PROPVAL_SIMPLE(Guid, Guid, GUID)
            case PropertyType_String:
                hr = IPropertyValue_GetString(propval, &val);
                break;
            default:
                /* For other types, use the WinRT class name. */
                hr = IPropertyValue_GetRuntimeClassName(propval, &val);
            }
#undef PROPVAL_SIMPLE
        }
        IPropertyValue_Release(propval);
    }
    /* Finally, if this is an IInspectable, use the WinRT class name. Otherwise, return NULL. */
    else if (SUCCEEDED(IUnknown_QueryInterface(obj, &IID_IInspectable, (void **)&inspectable)))
    {
        hr = IInspectable_GetRuntimeClassName(inspectable, &val);
        IInspectable_Release(inspectable);
    }

    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);

    return val;
}

IInspectable *__cdecl platform_object_ctor(IInspectable *this)
{
    TRACE("(%p)\n", this);
    this->lpVtbl = &platform_object_vtable.vtable;
    return this;
}

/* Heap tracking state */
static LONG heap_break_on_alloc_id;
static LONG heap_break_on_free_id;
static LONG heap_current_alloc_id;
static LONG heap_object_count;
static LONG heap_tracking_level;

int __cdecl Heap_get_BreakOnAllocationId(void)
{
    return heap_break_on_alloc_id;
}

void __cdecl Heap_set_BreakOnAllocationId(int id)
{
    InterlockedExchange(&heap_break_on_alloc_id, id);
}

int __cdecl Heap_get_BreakOnFreeId(void)
{
    return heap_break_on_free_id;
}

void __cdecl Heap_set_BreakOnFreeId(int id)
{
    InterlockedExchange(&heap_break_on_free_id, id);
}

int __cdecl Heap_get_CurrentAllocationId(void)
{
    return heap_current_alloc_id;
}

int __cdecl Heap_get_ObjectCount(void)
{
    return heap_object_count;
}

int __cdecl Heap_get_TrackingLevel(void)
{
    return heap_tracking_level;
}

void __cdecl Heap_set_TrackingLevel(int level)
{
    InterlockedExchange(&heap_tracking_level, level);
}

void __cdecl Heap_EnumerateAllocatedObjects(IUnknown *handler)
{
    TRACE("(%p)\n", handler);
}

/* Factory cache, activation, module & context helpers */
static BOOL factory_cache_enabled;

void __cdecl EnableFactoryCache(void)
{
    TRACE("()\n");
    factory_cache_enabled = TRUE;
}

void WINAPI FlushFactoryCache(void)
{
    TRACE("(enabled=%d)\n", factory_cache_enabled);
}

HRESULT WINAPI __getActivationFactoryByHSTRING(HSTRING class_id, const GUID *iid, void **out)
{
    TRACE("(%s, %s, %p)\n", debugstr_hstring(class_id), debugstr_guid(iid), out);
    return RoGetActivationFactory(class_id, iid, out);
}

HRESULT WINAPI GetActivationFactory(void *module, HSTRING class_id, IActivationFactory **factory)
{
    FIXME("(%p, %s, %p): stub\n", module, debugstr_hstring(class_id), factory);
    if (factory)
        *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

IUnknown *WINAPI RegisterFactories(void **module, void **abi_module, void (WINAPI *callback)(void))
{
    FIXME("(%p, %p, %p): stub\n", module, abi_module, callback);
    return NULL;
}

void WINAPI RunApplicationServer(void **module, void **abi_module, const WCHAR *server_name)
{
    FIXME("(%p, %p, %s): stub\n", module, abi_module, debugstr_w(server_name));
}

void WINAPI RunServer(void **module, void **abi_module, const WCHAR *server_name)
{
    FIXME("(%p, %p, %s): stub\n", module, abi_module, debugstr_w(server_name));
}

bool WINAPI TerminateModule(void *module)
{
    TRACE("(%p)\n", module);
    return TRUE;
}

WCHAR **__cdecl GetCmdArguments(int *argc_out)
{
    static WCHAR **cached_argv;
    static int cached_argc;
    const WCHAR *cmdline;
    int count = 0;
    WCHAR **argv, *buf, *dst;
    const WCHAR *p;

    TRACE("(%p)\n", argc_out);

    if (!cached_argv)
    {
        cmdline = GetCommandLineW();
        if (!cmdline) cmdline = L"";

        /* Count arguments */
        p = cmdline;
        while (*p)
        {
            while (*p == ' ' || *p == '\t') p++;
            if (!*p) break;
            count++;
            if (*p == '"')
            {
                p++;
                while (*p && *p != '"') p++;
                if (*p == '"') p++;
            }
            else
            {
                while (*p && *p != ' ' && *p != '\t') p++;
            }
        }

        argv = calloc(count + 1, sizeof(WCHAR *));
        buf = calloc(wcslen(cmdline) + count + 1, sizeof(WCHAR));
        if (argv && buf)
        {
            int idx = 0;
            p = cmdline;
            dst = buf;
            while (*p && idx < count)
            {
                while (*p == ' ' || *p == '\t') p++;
                if (!*p) break;
                argv[idx++] = dst;
                if (*p == '"')
                {
                    p++;
                    while (*p && *p != '"') *dst++ = *p++;
                    if (*p == '"') p++;
                }
                else
                {
                    while (*p && *p != ' ' && *p != '\t') *dst++ = *p++;
                }
                *dst++ = 0;
            }
            cached_argv = argv;
            cached_argc = idx;
        }
        else
        {
            free(argv);
            free(buf);
        }
    }

    if (argc_out)
        *argc_out = cached_argc;
    return cached_argv;
}

IUnknown *WINAPI GetObjectContext(void)
{
    IUnknown *ctx = NULL;
    TRACE("()\n");
    if (FAILED(CoGetObjectContext(&IID_IUnknown, (void **)&ctx)))
        return NULL;
    return ctx;
}

HRESULT WINAPI GetProxyImpl(IUnknown *obj, const GUID *iid, IUnknown *context, IUnknown **proxy)
{
    TRACE("(%p, %s, %p, %p)\n", obj, debugstr_guid(iid), context, proxy);
    if (!proxy)
        return E_POINTER;
    *proxy = NULL;
    if (!obj)
        return E_INVALIDARG;
    return IUnknown_QueryInterface(obj, iid, (void **)proxy);
}

HRESULT WINAPI ReleaseInContextImpl(IUnknown *obj, IUnknown *context)
{
    TRACE("(%p, %p)\n", obj, context);
    if (obj)
        IUnknown_Release(obj);
    return S_OK;
}

static HRESULT WINAPI ibox_QueryInterface(IInspectable *iface, const GUID *iid, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ibox_AddRef(IInspectable *iface) { return 1; }
static ULONG WINAPI ibox_Release(IInspectable *iface) { return 0; }
static HRESULT WINAPI ibox_GetIids(IInspectable *iface, ULONG *count, IID **iids)
{
    *count = 0;
    *iids = NULL;
    return S_OK;
}
static HRESULT WINAPI ibox_GetRuntimeClassName(IInspectable *iface, HSTRING *name)
{
    *name = NULL;
    return S_OK;
}
static HRESULT WINAPI ibox_GetTrustLevel(IInspectable *iface, TrustLevel *level)
{
    *level = BaseTrust;
    return S_OK;
}

static const IInspectableVtbl ibox_vtable =
{
    ibox_QueryInterface,
    ibox_AddRef,
    ibox_Release,
    ibox_GetIids,
    ibox_GetRuntimeClassName,
    ibox_GetTrustLevel,
};

static const IInspectableVtbl ibox_array_vtable =
{
    ibox_QueryInterface,
    ibox_AddRef,
    ibox_Release,
    ibox_GetIids,
    ibox_GetRuntimeClassName,
    ibox_GetTrustLevel,
};

void *WINAPI GetIBoxVtable(void *dummy)
{
    TRACE("(%p)\n", dummy);
    return (void *)&ibox_vtable;
}

void *WINAPI GetIBoxArrayVtable(void *dummy)
{
    TRACE("(%p)\n", dummy);
    return (void *)&ibox_array_vtable;
}

void WINAPI DECLSPEC_NORETURN __abi_FailFast(void)
{
    TerminateProcess(GetCurrentProcess(), 0xc0000602);
    for (;;) {}
}

HSTRING WINAPI __abi_cast_Object_to_String(bool is_dynamic_cast, IUnknown *obj)
{
    IPropertyValue *propval;
    PropertyType type;
    HSTRING str = NULL;
    HRESULT hr;

    TRACE("(%d, %p)\n", is_dynamic_cast, obj);

    if (!obj)
        return NULL;

    hr = IUnknown_QueryInterface(obj, &IID_IPropertyValue, (void **)&propval);
    if (SUCCEEDED(hr))
    {
        hr = IPropertyValue_get_Type(propval, &type);
        if (SUCCEEDED(hr) && type == PropertyType_String)
            hr = IPropertyValue_GetString(propval, &str);
        else
            hr = E_NOINTERFACE;
        IPropertyValue_Release(propval);
    }

    if (FAILED(hr))
    {
        if (is_dynamic_cast)
            return NULL;
        __abi_WinRTraiseInvalidCastException();
    }

    return str;
}

void *WINAPI __abi_cast_String_to_Object(HSTRING str)
{
    TRACE("(%s)\n", debugstr_hstring(str));
    if (!str)
        return NULL;
    return CreateValue(TYPECODE_STRING, &str);
}

/* Console::WriteLine */
static void write_console_line(const WCHAR *text, UINT32 len)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written;

    if (out == INVALID_HANDLE_VALUE || !out)
        return;

    if (len)
    {
        if (!WriteConsoleW(out, text, len, &written, NULL))
        {
            int mb_len = WideCharToMultiByte(CP_ACP, 0, text, len, NULL, 0, NULL, NULL);
            if (mb_len > 0)
            {
                char *mb = malloc(mb_len);
                if (mb)
                {
                    WideCharToMultiByte(CP_ACP, 0, text, len, mb, mb_len, NULL, NULL);
                    WriteFile(out, mb, mb_len, &written, NULL);
                    free(mb);
                }
            }
        }
    }

    if (!WriteConsoleW(out, L"\r\n", 2, &written, NULL))
        WriteFile(out, "\r\n", 2, &written, NULL);
}

void __cdecl Console_WriteLine_void(void)
{
    TRACE("()\n");
    write_console_line(L"", 0);
}

void __cdecl Console_WriteLine_String(HSTRING str)
{
    UINT32 len = 0;
    const WCHAR *buf = WindowsGetStringRawBuffer(str, &len);
    TRACE("(%s)\n", debugstr_hstring(str));
    write_console_line(buf, len);
}

void __cdecl Console_WriteLine_Object(IUnknown *obj)
{
    HSTRING str;
    TRACE("(%p)\n", obj);
    str = __abi_ObjectToString(obj, TRUE);
    Console_WriteLine_String(str);
    WindowsDeleteString(str);
}

/* String::<Dispose> */
void __cdecl String_Dispose(HSTRING str)
{
    TRACE("(%s)\n", debugstr_hstring(str));
    WindowsDeleteString(str);
}

/* Platform::Object helpers */
static IUnknown *get_canonical_unknown(IUnknown *obj)
{
    IUnknown *unk = NULL;
    if (!obj) return NULL;
    if (SUCCEEDED(IUnknown_QueryInterface(obj, &IID_IUnknown, (void **)&unk)))
    {
        IUnknown_Release(unk);
        return unk;
    }
    return obj;
}

bool __cdecl platform_object_Equals(IUnknown *this, IUnknown *other)
{
    TRACE("(%p, %p)\n", this, other);
    if (this == other)
        return TRUE;
    if (!this || !other)
        return FALSE;
    return get_canonical_unknown(this) == get_canonical_unknown(other);
}

int __cdecl platform_object_GetHashCode(IUnknown *this)
{
    ULONG_PTR val;
    TRACE("(%p)\n", this);
    if (!this)
        return 0;
    val = (ULONG_PTR)get_canonical_unknown(this);
#ifdef _WIN64
    return (int)(val ^ (val >> 32));
#else
    return (int)val;
#endif
}

bool __cdecl platform_object_ReferenceEquals_Object(IUnknown *a, IUnknown *b)
{
    TRACE("(%p, %p)\n", a, b);
    return a == b;
}

bool __cdecl platform_object_ReferenceEquals_String(HSTRING a, HSTRING b)
{
    INT32 cmp = 0;
    TRACE("(%s, %s)\n", debugstr_hstring(a), debugstr_hstring(b));
    WindowsCompareStringOrdinal(a, b, &cmp);
    return cmp == 0;
}

/* Platform::Type additional methods */
struct platform_intptr
{
    void *value;
};

struct xaml_type_name
{
    HSTRING name;
    int kind;
};

static struct platform_type *create_platform_type_from_name(const WCHAR *name, int type_id)
{
    struct platform_type *obj;
    WCHAR *copy = NULL;
    HRESULT hr;

    if (name)
    {
        size_t len = wcslen(name) + 1;
        copy = malloc(len * sizeof(WCHAR));
        if (!copy)
            __abi_WinRTraiseOutOfMemoryException();
        memcpy(copy, name, len * sizeof(WCHAR));
    }

    obj = Allocate(sizeof(*obj));
    obj->IInspectable_iface.lpVtbl = &platform_type_vtable.vtable;
    obj->IPrintable_iface.lpVtbl = &platform_type_printable_vtable.vtable;
    obj->IClosable_iface.lpVtbl = &platform_type_closable_vtable.vtable;
    obj->owns_desc = TRUE;
    obj->owned_name = copy;
    obj->owned_desc.name = copy;
    obj->owned_desc.type_id = type_id;
    obj->desc = &obj->owned_desc;
    obj->ref = 1;

    hr = CoCreateFreeThreadedMarshaler((IUnknown *)&obj->IInspectable_iface, &obj->marshal);
    if (FAILED(hr))
    {
        free(copy);
        Free(obj);
        __abi_WinRTraiseCOMException(hr);
    }
    return obj;
}

static void init_platform_type_inplace(struct platform_type *this, const WCHAR *name, int type_id)
{
    WCHAR *copy = NULL;
    HRESULT hr;

    if (name)
    {
        size_t len = wcslen(name) + 1;
        copy = malloc(len * sizeof(WCHAR));
        if (!copy)
            __abi_WinRTraiseOutOfMemoryException();
        memcpy(copy, name, len * sizeof(WCHAR));
    }

    this->IInspectable_iface.lpVtbl = &platform_type_vtable.vtable;
    this->IPrintable_iface.lpVtbl = &platform_type_printable_vtable.vtable;
    this->IClosable_iface.lpVtbl = &platform_type_closable_vtable.vtable;
    this->owns_desc = TRUE;
    this->owned_name = copy;
    this->owned_desc.name = copy;
    this->owned_desc.type_id = type_id;
    this->desc = &this->owned_desc;
    this->ref = 1;
    hr = CoCreateFreeThreadedMarshaler((IUnknown *)&this->IInspectable_iface, &this->marshal);
    if (FAILED(hr))
    {
        free(copy);
        __abi_WinRTraiseCOMException(hr);
    }
}

void *__cdecl platform_object_GetType(IUnknown *this)
{
    IInspectable *insp;
    HSTRING name = NULL;
    struct platform_type *type;
    HRESULT hr;

    TRACE("(%p)\n", this);

    if (!this)
        __abi_WinRTraiseInvalidArgumentException();

    hr = IUnknown_QueryInterface(this, &IID_IInspectable, (void **)&insp);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);

    hr = IInspectable_GetRuntimeClassName(insp, &name);
    IInspectable_Release(insp);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);

    type = create_platform_type_from_name(WindowsGetStringRawBuffer(name, NULL), 1);
    WindowsDeleteString(name);
    return &type->IInspectable_iface;
}

void __cdecl platform_type_Dispose(struct platform_type *this)
{
    TRACE("(%p)\n", this);
    if (this && this->owns_desc)
    {
        free(this->owned_name);
        this->owned_name = NULL;
        this->owned_desc.name = NULL;
        this->owns_desc = FALSE;
    }
}

int __cdecl platform_type_GetHashCode(struct platform_type *this)
{
    const WCHAR *s;
    unsigned int hash = 2166136261u;

    TRACE("(%p)\n", this);
    if (!this || !this->desc || !this->desc->name)
        return 0;

    for (s = this->desc->name; *s; s++)
    {
        hash ^= (unsigned int)*s;
        hash *= 16777619u;
    }
    return (int)hash;
}

struct platform_type *__cdecl platform_type_ctor_Object(struct platform_type *this, IUnknown *obj)
{
    IInspectable *insp;
    HSTRING name = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", this, obj);

    if (!obj)
        __abi_WinRTraiseInvalidArgumentException();

    hr = IUnknown_QueryInterface(obj, &IID_IInspectable, (void **)&insp);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);

    hr = IInspectable_GetRuntimeClassName(insp, &name);
    IInspectable_Release(insp);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);

    init_platform_type_inplace(this, WindowsGetStringRawBuffer(name, NULL), 1);
    WindowsDeleteString(name);
    return this;
}

struct platform_type *__cdecl platform_type_ctor_IntPtr(struct platform_type *this, struct platform_intptr ptr)
{
    const struct __abi_type_descriptor *desc = ptr.value;
    HRESULT hr;

    TRACE("(%p, %p)\n", this, ptr.value);

    this->IInspectable_iface.lpVtbl = &platform_type_vtable.vtable;
    this->IPrintable_iface.lpVtbl = &platform_type_printable_vtable.vtable;
    this->IClosable_iface.lpVtbl = &platform_type_closable_vtable.vtable;
    this->desc = desc;
    this->ref = 1;
    this->owns_desc = FALSE;
    this->owned_desc.name = NULL;
    this->owned_desc.type_id = 0;
    this->owned_name = NULL;
    hr = CoCreateFreeThreadedMarshaler((IUnknown *)&this->IInspectable_iface, &this->marshal);
    if (FAILED(hr))
        __abi_WinRTraiseCOMException(hr);
    return this;
}

struct platform_type *__cdecl platform_type_ctor_TypeName(struct platform_type *this, struct xaml_type_name tn)
{
    TRACE("(%p, {%s, %d})\n", this, debugstr_hstring(tn.name), tn.kind);
    init_platform_type_inplace(this, WindowsGetStringRawBuffer(tn.name, NULL), tn.kind == 0 ? 1 : 0);
    return this;
}

struct xaml_type_name *__cdecl platform_type_to_TypeName(struct xaml_type_name *ret, struct platform_type *type)
{
    TRACE("(%p, %p)\n", ret, type);
    ret->name = NULL;
    ret->kind = 0;
    if (type && type->desc)
    {
        if (type->desc->name)
            WindowsCreateString(type->desc->name, wcslen(type->desc->name), &ret->name);
        ret->kind = (type->desc->type_id >= 3 && type->desc->type_id <= 18) ? 0 : 1;
    }
    return ret;
}

void *__cdecl platform_type_from_TypeName(struct xaml_type_name tn)
{
    struct platform_type *type;
    TRACE("({%s, %d})\n", debugstr_hstring(tn.name), tn.kind);
    type = create_platform_type_from_name(WindowsGetStringRawBuffer(tn.name, NULL), tn.kind == 0 ? 1 : 0);
    return &type->IInspectable_iface;
}

/* ValueType, Enum, Attribute and thread-model attributes */
#define DEFINE_SIMPLE_REF_CLASS(prefix, class_name)                                \
    void *__cdecl prefix##_ctor(void *this)                                        \
    {                                                                              \
        TRACE("(%p)\n", this);                                                     \
        return this;                                                               \
    }                                                                              \
    bool __cdecl prefix##_Equals(IUnknown *this, IUnknown *other)                  \
    {                                                                              \
        TRACE("(%p, %p)\n", this, other);                                          \
        return platform_object_Equals(this, other);                                \
    }                                                                              \
    int __cdecl prefix##_GetHashCode(IUnknown *this)                               \
    {                                                                              \
        TRACE("(%p)\n", this);                                                     \
        return platform_object_GetHashCode(this);                                  \
    }                                                                              \
    HSTRING __cdecl prefix##_ToString(IUnknown *this)                              \
    {                                                                              \
        HSTRING str = NULL;                                                        \
        HRESULT hr;                                                                \
        TRACE("(%p)\n", this);                                                     \
        if (this)                                                                  \
            return __abi_ObjectToString(this, FALSE);                              \
        if (FAILED(hr = WindowsCreateString(class_name, wcslen(class_name), &str))) \
            __abi_WinRTraiseCOMException(hr);                                      \
        return str;                                                                \
    }

DEFINE_SIMPLE_REF_CLASS(ValueType, L"Platform.ValueType")
DEFINE_SIMPLE_REF_CLASS(Enum, L"Platform.Enum")
DEFINE_SIMPLE_REF_CLASS(Attribute, L"Platform.Metadata.Attribute")
DEFINE_SIMPLE_REF_CLASS(MTAThreadAttribute, L"Platform.MTAThreadAttribute")
DEFINE_SIMPLE_REF_CLASS(STAThreadAttribute, L"Platform.STAThreadAttribute")
DEFINE_SIMPLE_REF_CLASS(OnePhaseConstructedAttribute, L"Platform.Runtime.CompilerServices.OnePhaseConstructedAttribute")
#undef DEFINE_SIMPLE_REF_CLASS

/* Primitive value types: ctors, Equals, GetHashCode, GetType */
static const struct __abi_type_descriptor desc_Boolean = { L"Platform.Boolean", TYPECODE_BOOLEAN };
static const struct __abi_type_descriptor desc_Guid    = { L"Platform.Guid",    TYPECODE_GUID };
static const struct __abi_type_descriptor desc_char16  = { L"default.char16",   TYPECODE_CHAR16 };
static const struct __abi_type_descriptor desc_int8    = { L"default.int8",     5 };
static const struct __abi_type_descriptor desc_uint8   = { L"default.uint8",    TYPECODE_UINT8 };
static const struct __abi_type_descriptor desc_int16   = { L"default.int16",    TYPECODE_INT16 };
static const struct __abi_type_descriptor desc_uint16  = { L"default.uint16",   TYPECODE_UINT16 };
static const struct __abi_type_descriptor desc_int32   = { L"default.int32",    TYPECODE_INT32 };
static const struct __abi_type_descriptor desc_uint32  = { L"default.uint32",   TYPECODE_UINT32 };
static const struct __abi_type_descriptor desc_int64   = { L"default.int64",    TYPECODE_INT64 };
static const struct __abi_type_descriptor desc_uint64  = { L"default.uint64",   TYPECODE_UINT64 };
static const struct __abi_type_descriptor desc_float32 = { L"default.float32",  TYPECODE_SINGLE };
static const struct __abi_type_descriptor desc_float64 = { L"default.float64",  TYPECODE_DOUBLE };

#define DEFINE_PRIMITIVE_CTOR(pfx, ctype)           \
    ctype *__cdecl pfx##_ctor(ctype *this, ctype v) \
    {                                               \
        *this = v;                                  \
        return this;                                \
    }

#define DEFINE_PRIMITIVE_GETTYPE(pfx, ctype)           \
    void *__cdecl pfx##_GetType(const ctype *this)     \
    {                                                  \
        return __abi_make_type_id(&desc_##pfx);        \
    }

#define DEFINE_PRIMITIVE_EQUALS(pfx, ctype, prop_name)                                   \
    bool __cdecl pfx##_Equals(const ctype *this, IUnknown *other)                        \
    {                                                                                    \
        IPropertyValue *pv;                                                              \
        PropertyType type;                                                               \
        ctype val;                                                                       \
        bool eq = FALSE;                                                                 \
        if (!this || !other) return FALSE;                                               \
        if (SUCCEEDED(IUnknown_QueryInterface(other, &IID_IPropertyValue, (void **)&pv))) \
        {                                                                                \
            if (SUCCEEDED(IPropertyValue_get_Type(pv, &type)) &&                         \
                type == PropertyType_##prop_name &&                                      \
                SUCCEEDED(IPropertyValue_Get##prop_name(pv, &val)))                      \
                eq = (*this == val);                                                     \
            IPropertyValue_Release(pv);                                                  \
        }                                                                                \
        return eq;                                                                       \
    }

DEFINE_PRIMITIVE_CTOR(Boolean, boolean)
DEFINE_PRIMITIVE_CTOR(char16, WCHAR)
DEFINE_PRIMITIVE_CTOR(int8, INT8)
DEFINE_PRIMITIVE_CTOR(uint8, UINT8)
DEFINE_PRIMITIVE_CTOR(int16, INT16)
DEFINE_PRIMITIVE_CTOR(uint16, UINT16)
DEFINE_PRIMITIVE_CTOR(int32, INT32)
DEFINE_PRIMITIVE_CTOR(uint32, UINT32)
DEFINE_PRIMITIVE_CTOR(int64, INT64)
DEFINE_PRIMITIVE_CTOR(uint64, UINT64)
DEFINE_PRIMITIVE_CTOR(float32, FLOAT)
DEFINE_PRIMITIVE_CTOR(float64, DOUBLE)

DEFINE_PRIMITIVE_GETTYPE(Boolean, boolean)
DEFINE_PRIMITIVE_GETTYPE(Guid, GUID)
DEFINE_PRIMITIVE_GETTYPE(char16, WCHAR)
DEFINE_PRIMITIVE_GETTYPE(int8, INT8)
DEFINE_PRIMITIVE_GETTYPE(uint8, UINT8)
DEFINE_PRIMITIVE_GETTYPE(int16, INT16)
DEFINE_PRIMITIVE_GETTYPE(uint16, UINT16)
DEFINE_PRIMITIVE_GETTYPE(int32, INT32)
DEFINE_PRIMITIVE_GETTYPE(uint32, UINT32)
DEFINE_PRIMITIVE_GETTYPE(int64, INT64)
DEFINE_PRIMITIVE_GETTYPE(uint64, UINT64)
DEFINE_PRIMITIVE_GETTYPE(float32, FLOAT)
DEFINE_PRIMITIVE_GETTYPE(float64, DOUBLE)

DEFINE_PRIMITIVE_EQUALS(Boolean, boolean, Boolean)
DEFINE_PRIMITIVE_EQUALS(char16, WCHAR, Char16)
DEFINE_PRIMITIVE_EQUALS(uint8, UINT8, UInt8)
DEFINE_PRIMITIVE_EQUALS(int16, INT16, Int16)
DEFINE_PRIMITIVE_EQUALS(uint16, UINT16, UInt16)
DEFINE_PRIMITIVE_EQUALS(int32, INT32, Int32)
DEFINE_PRIMITIVE_EQUALS(uint32, UINT32, UInt32)
DEFINE_PRIMITIVE_EQUALS(int64, INT64, Int64)
DEFINE_PRIMITIVE_EQUALS(uint64, UINT64, UInt64)
DEFINE_PRIMITIVE_EQUALS(float32, FLOAT, Single)
DEFINE_PRIMITIVE_EQUALS(float64, DOUBLE, Double)

bool __cdecl int8_Equals(const INT8 *this, IUnknown *other)
{
    IPropertyValue *pv;
    PropertyType type;
    UINT8 val;
    bool eq = FALSE;

    if (!this || !other) return FALSE;
    if (SUCCEEDED(IUnknown_QueryInterface(other, &IID_IPropertyValue, (void **)&pv)))
    {
        if (SUCCEEDED(IPropertyValue_get_Type(pv, &type)) &&
            type == PropertyType_UInt8 &&
            SUCCEEDED(IPropertyValue_GetUInt8(pv, &val)))
            eq = (*this == (INT8)val);
        IPropertyValue_Release(pv);
    }
    return eq;
}

int __cdecl Boolean_GetHashCode(const boolean *this) { return *this ? 1 : 0; }
int __cdecl char16_GetHashCode(const WCHAR *this) { return (int)*this | ((int)*this << 16); }
int __cdecl int8_GetHashCode(const INT8 *this) { return (int)*this; }
int __cdecl uint8_GetHashCode(const UINT8 *this) { return (int)*this; }
int __cdecl int16_GetHashCode(const INT16 *this) { return (int)(UINT16)*this | ((int)*this << 16); }
int __cdecl uint16_GetHashCode(const UINT16 *this) { return (int)*this; }
int __cdecl int32_GetHashCode(const INT32 *this) { return (int)*this; }
int __cdecl uint32_GetHashCode(const UINT32 *this) { return (int)*this; }
int __cdecl int64_GetHashCode(const INT64 *this) { return (int)((UINT64)*this ^ ((UINT64)*this >> 32)); }
int __cdecl uint64_GetHashCode(const UINT64 *this) { return (int)(*this ^ (*this >> 32)); }

int __cdecl float32_GetHashCode(const FLOAT *this)
{
    UINT32 bits;
    if (*this == 0.0f) return 0;
    memcpy(&bits, this, sizeof(bits));
    return (int)bits;
}

int __cdecl float64_GetHashCode(const DOUBLE *this)
{
    UINT64 bits;
    if (*this == 0.0) return 0;
    memcpy(&bits, this, sizeof(bits));
    return (int)(bits ^ (bits >> 32));
}

int __cdecl Guid_GetHashCode(const GUID *this)
{
    return (int)(this->Data1 ^ (((UINT32)this->Data2 << 16) | this->Data3) ^
                 (((UINT32)this->Data4[2] << 24) | this->Data4[7]));
}

#undef DEFINE_PRIMITIVE_CTOR
#undef DEFINE_PRIMITIVE_GETTYPE
#undef DEFINE_PRIMITIVE_EQUALS

/* IntPtr & SizeT */
struct platform_intptr *__cdecl IntPtr_ctor_int(struct platform_intptr *this, int val)
{
    this->value = (void *)(INT_PTR)val;
    return this;
}

struct platform_intptr *__cdecl IntPtr_ctor_ptr(struct platform_intptr *this, void *val)
{
    this->value = val;
    return this;
}

int __cdecl IntPtr_ToInt32(const struct platform_intptr *this)
{
    return (int)(INT_PTR)this->value;
}

struct platform_intptr *__cdecl IntPtr_from_int(struct platform_intptr *ret, int val)
{
    ret->value = (void *)(INT_PTR)val;
    return ret;
}

struct platform_intptr *__cdecl IntPtr_from_ptr(struct platform_intptr *ret, void *val)
{
    ret->value = val;
    return ret;
}

void *__cdecl IntPtr_to_ptr(struct platform_intptr val)
{
    return val.value;
}

size_t *__cdecl SizeT_ctor_int(size_t *this, int val)
{
    *this = (size_t)(INT_PTR)val;
    return this;
}

size_t *__cdecl SizeT_ctor_ptr(size_t *this, void *val)
{
    *this = (size_t)val;
    return this;
}

/* Windows::Foundation::Size & Rect */
Size *__cdecl Size_get_Empty(Size *ret)
{
    ret->Width = -INFINITY;
    ret->Height = -INFINITY;
    return ret;
}

Rect *__cdecl Rect_get_Empty(Rect *ret)
{
    ret->X = INFINITY;
    ret->Y = INFINITY;
    ret->Width = -INFINITY;
    ret->Height = -INFINITY;
    return ret;
}

Rect *__cdecl Rect_ctor_points(Rect *this, Point p1, Point p2)
{
    float min_x = p1.X < p2.X ? p1.X : p2.X;
    float max_x = p1.X > p2.X ? p1.X : p2.X;
    float min_y = p1.Y < p2.Y ? p1.Y : p2.Y;
    float max_y = p1.Y > p2.Y ? p1.Y : p2.Y;

    this->X = min_x;
    this->Y = min_y;
    this->Width = (max_x - min_x) > 0.0f ? (max_x - min_x) : 0.0f;
    this->Height = (max_y - min_y) > 0.0f ? (max_y - min_y) : 0.0f;
    return this;
}

Rect *__cdecl Rect_ctor_point_size(Rect *this, Point location, Size size)
{
    if (size.Width < 0.0f || size.Height < 0.0f)
        return Rect_get_Empty(this);

    this->X = location.X;
    this->Y = location.Y;
    this->Width = size.Width;
    this->Height = size.Height;
    return this;
}

float __cdecl Rect_get_Right(const Rect *this)
{
    if (this->Width < 0.0f)
        return -INFINITY;
    return this->X + this->Width;
}

float __cdecl Rect_get_Bottom(const Rect *this)
{
    if (this->Height < 0.0f)
        return -INFINITY;
    return this->Y + this->Height;
}

bool __cdecl Rect_Contains(const Rect *this, Point p)
{
    if (this->Width < 0.0f || this->Height < 0.0f)
        return FALSE;
    return p.X >= this->X && p.X <= this->X + this->Width &&
           p.Y >= this->Y && p.Y <= this->Y + this->Height;
}

bool __cdecl Rect_IntersectsWith(const Rect *this, Rect r)
{
    if (this->Width < 0.0f || this->Height < 0.0f || r.Width < 0.0f || r.Height < 0.0f)
        return FALSE;
    return (r.X <= this->X + this->Width) && (r.X + r.Width >= this->X) &&
           (r.Y <= this->Y + this->Height) && (r.Y + r.Height >= this->Y);
}

void __cdecl Rect_Intersect(Rect *this, Rect r)
{
    float left, top, right, bottom;

    if (!Rect_IntersectsWith(this, r))
    {
        Rect_get_Empty(this);
        return;
    }

    left = this->X > r.X ? this->X : r.X;
    top = this->Y > r.Y ? this->Y : r.Y;
    right = (this->X + this->Width) < (r.X + r.Width) ? (this->X + this->Width) : (r.X + r.Width);
    bottom = (this->Y + this->Height) < (r.Y + r.Height) ? (this->Y + this->Height) : (r.Y + r.Height);

    this->X = left;
    this->Y = top;
    this->Width = (right - left) > 0.0f ? (right - left) : 0.0f;
    this->Height = (bottom - top) > 0.0f ? (bottom - top) : 0.0f;
}

void __cdecl Rect_Union_Rect(Rect *this, Rect r)
{
    float left, top, right, bottom;

    if (this->Width < 0.0f || this->Height < 0.0f)
    {
        *this = r;
        return;
    }
    if (r.Width < 0.0f || r.Height < 0.0f)
        return;

    left = this->X < r.X ? this->X : r.X;
    top = this->Y < r.Y ? this->Y : r.Y;
    right = (this->X + this->Width) > (r.X + r.Width) ? (this->X + this->Width) : (r.X + r.Width);
    bottom = (this->Y + this->Height) > (r.Y + r.Height) ? (this->Y + this->Height) : (r.Y + r.Height);

    this->X = left;
    this->Y = top;
    this->Width = (right - left) > 0.0f ? (right - left) : 0.0f;
    this->Height = (bottom - top) > 0.0f ? (bottom - top) : 0.0f;
}

void __cdecl Rect_Union_Point(Rect *this, Point p)
{
    Rect r;
    Rect_ctor_points(&r, p, p);
    Rect_Union_Rect(this, r);
}

/* Windows::UI::Xaml::Duration */
enum duration_type
{
    DURATION_AUTOMATIC = 0,
    DURATION_TIMESPAN  = 1,
    DURATION_FOREVER   = 2,
};

struct xaml_duration
{
    INT64 time_span;
    int type;
};

struct xaml_duration *__cdecl Duration_add(struct xaml_duration *ret, struct xaml_duration a, struct xaml_duration b)
{
    if (a.type == DURATION_TIMESPAN && b.type == DURATION_TIMESPAN)
    {
        ret->time_span = a.time_span + b.time_span;
        ret->type = DURATION_TIMESPAN;
    }
    else if (a.type == DURATION_AUTOMATIC || b.type == DURATION_AUTOMATIC)
    {
        ret->time_span = 0;
        ret->type = DURATION_AUTOMATIC;
    }
    else
    {
        ret->time_span = 0;
        ret->type = DURATION_FOREVER;
    }
    return ret;
}

struct xaml_duration *__cdecl Duration_sub(struct xaml_duration *ret, struct xaml_duration a, struct xaml_duration b)
{
    if (a.type == DURATION_TIMESPAN && b.type == DURATION_TIMESPAN)
    {
        ret->time_span = a.time_span - b.time_span;
        ret->type = DURATION_TIMESPAN;
    }
    else if (a.type == DURATION_FOREVER && b.type == DURATION_TIMESPAN)
    {
        ret->time_span = 0;
        ret->type = DURATION_FOREVER;
    }
    else
    {
        ret->time_span = 0;
        ret->type = DURATION_AUTOMATIC;
    }
    return ret;
}

int __cdecl Duration_Compare(struct xaml_duration a, struct xaml_duration b)
{
    if (a.type != b.type)
        return a.type < b.type ? -1 : 1;
    if (a.type == DURATION_TIMESPAN)
    {
        if (a.time_span < b.time_span) return -1;
        if (a.time_span > b.time_span) return 1;
    }
    return 0;
}

bool __cdecl Duration_lt(struct xaml_duration a, struct xaml_duration b)
{
    if (a.type == DURATION_AUTOMATIC || b.type == DURATION_AUTOMATIC)
        return FALSE;
    if (a.type == DURATION_TIMESPAN)
    {
        if (b.type == DURATION_TIMESPAN)
            return a.time_span < b.time_span;
        return b.type == DURATION_FOREVER;
    }
    return FALSE;
}

bool __cdecl Duration_le(struct xaml_duration a, struct xaml_duration b)
{
    if (a.type == DURATION_AUTOMATIC || b.type == DURATION_AUTOMATIC)
        return FALSE;
    if (a.type == DURATION_TIMESPAN && b.type == DURATION_TIMESPAN)
        return a.time_span <= b.time_span;
    return b.type == DURATION_FOREVER;
}

bool __cdecl Duration_gt(struct xaml_duration a, struct xaml_duration b)
{
    return Duration_lt(b, a);
}

bool __cdecl Duration_ge(struct xaml_duration a, struct xaml_duration b)
{
    return Duration_le(b, a);
}

/* Windows::UI::Xaml::GridLength */
struct xaml_grid_length
{
    double value;
    int unit_type;
};

struct xaml_grid_length *__cdecl GridLength_ctor(struct xaml_grid_length *this, double value, int unit_type)
{
    if (isnan(value) || isinf(value) || value < 0.0 || unit_type < 0 || unit_type > 2)
        __abi_WinRTraiseInvalidArgumentException();

    this->value = (unit_type == 0) ? 1.0 : value;
    this->unit_type = unit_type;
    return this;
}

/* Windows::UI::Xaml::Media::Animation::RepeatBehavior */
struct xaml_repeat_behavior
{
    double count;
    INT64 duration;
    int type;
};

struct xaml_repeat_behavior *__cdecl RepeatBehavior_ctor(struct xaml_repeat_behavior *this, double count)
{
    if (isnan(count) || isinf(count) || count < 0.0)
        __abi_WinRTraiseInvalidArgumentException();

    this->count = count;
    this->duration = 0;
    this->type = 0;
    return this;
}

/* Windows::UI::Xaml::Media::Media3D::Matrix3D */
struct xaml_matrix3d
{
    double m[16];
};

struct xaml_matrix3d *__cdecl Matrix3D_mul(struct xaml_matrix3d *ret, struct xaml_matrix3d a, struct xaml_matrix3d b)
{
    int r, c, k;
    for (r = 0; r < 4; r++)
    {
        for (c = 0; c < 4; c++)
        {
            double sum = 0.0;
            for (k = 0; k < 4; k++)
                sum += a.m[r * 4 + k] * b.m[k * 4 + c];
            ret->m[r * 4 + c] = sum;
        }
    }
    return ret;
}

static double matrix3d_compute_adjugate(const double m[16], double adj[16])
{
    double s0 = m[0] * m[5]  - m[4] * m[1];
    double s1 = m[0] * m[6]  - m[4] * m[2];
    double s2 = m[0] * m[7]  - m[4] * m[3];
    double s3 = m[1] * m[6]  - m[5] * m[2];
    double s4 = m[1] * m[7]  - m[5] * m[3];
    double s5 = m[2] * m[7]  - m[6] * m[3];

    double c5 = m[10] * m[15] - m[14] * m[11];
    double c4 = m[9]  * m[15] - m[13] * m[11];
    double c3 = m[9]  * m[14] - m[13] * m[10];
    double c2 = m[8]  * m[15] - m[12] * m[11];
    double c1 = m[8]  * m[14] - m[12] * m[10];
    double c0 = m[8]  * m[13] - m[12] * m[9];

    if (adj)
    {
        adj[0]  =  m[5] * c5 - m[6] * c4 + m[7] * c3;
        adj[1]  = -m[1] * c5 + m[2] * c4 - m[3] * c3;
        adj[2]  =  m[13] * s5 - m[14] * s4 + m[15] * s3;
        adj[3]  = -m[9]  * s5 + m[10] * s4 - m[11] * s3;

        adj[4]  = -m[4] * c5 + m[6] * c2 - m[7] * c1;
        adj[5]  =  m[0] * c5 - m[2] * c2 + m[3] * c1;
        adj[6]  = -m[12] * s5 + m[14] * s2 - m[15] * s1;
        adj[7]  =  m[8]  * s5 - m[10] * s2 + m[11] * s1;

        adj[8]  =  m[4] * c4 - m[5] * c2 + m[7] * c0;
        adj[9]  = -m[0] * c4 + m[1] * c2 - m[3] * c0;
        adj[10] =  m[12] * s4 - m[13] * s2 + m[15] * s0;
        adj[11] = -m[8]  * s4 + m[9]  * s2 - m[11] * s0;

        adj[12] = -m[4] * c3 + m[5] * c1 - m[6] * c0;
        adj[13] =  m[0] * c3 - m[1] * c1 + m[2] * c0;
        adj[14] = -m[12] * s3 + m[13] * s1 - m[14] * s0;
        adj[15] =  m[8]  * s3 - m[9]  * s1 + m[10] * s0;
    }

    return s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
}

bool __cdecl Matrix3D_get_HasInverse(const struct xaml_matrix3d *this)
{
    double det = matrix3d_compute_adjugate(this->m, NULL);
    return det != 0.0 && !isnan(det);
}

void __cdecl Matrix3D_Invert(struct xaml_matrix3d *this)
{
    double adj[16], det, inv_det;
    int i;

    det = matrix3d_compute_adjugate(this->m, adj);
    if (det == 0.0 || isnan(det))
        __abi_WinRTraiseInvalidArgumentException();

    inv_det = 1.0 / det;
    for (i = 0; i < 16; i++)
        this->m[i] = adj[i] * inv_det;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        init_exception(inst);
        init_platform_type(inst);
        init_delegate(inst);
    }
    return TRUE;
}
