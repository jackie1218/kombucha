/*
 * Windows.UI.Composition Visual tree, CompositionObject, PropertySet,
 * Clips, Geometries, Shapes, Shadows, and Lights
 *
 * Copyright (C) 2026 Wine Project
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

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(dcomp);

/* NativeAOT / XAML IReferenceTracker IID */
const GUID IID_IReferenceTracker_dcomp =
    {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};

HRESULT comp_hstring_create(const WCHAR *str, HSTRING *out)
{
    if (!out)
        return E_POINTER;
    if (!str || !*str)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString(str, wcslen(str), out);
}

HRESULT comp_get_iids_helper(ULONG count, const IID *const *iids, ULONG *out_count, IID **out_iids)
{
    IID *buf;
    ULONG i;

    if (!out_count || !out_iids)
        return E_POINTER;

    *out_count = 0;
    *out_iids = NULL;

    if (!count)
        return S_OK;

    buf = CoTaskMemAlloc(count * sizeof(IID));
    if (!buf)
        return E_OUTOFMEMORY;

    for (i = 0; i < count; i++)
        buf[i] = *iids[i];
    *out_count = count;
    *out_iids = buf;
    return S_OK;
}

/* =========================================================================
 * CompositionObject base
 * ========================================================================= */

static inline struct comp_object *obj_from_ICompositionObject(ICompositionObject *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, ICompositionObject_iface);
}

static inline struct comp_object *obj_from_ICompositionObject2(ICompositionObject2 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, ICompositionObject2_iface);
}

static inline struct comp_object *obj_from_ICompositionObject3(ICompositionObject3 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, ICompositionObject3_iface);
}

static inline struct comp_object *obj_from_ICompositionObject4(ICompositionObject4 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, ICompositionObject4_iface);
}

static inline struct comp_object *obj_from_ICompositionObject5(ICompositionObject5 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, ICompositionObject5_iface);
}

static inline struct comp_object *obj_from_IAnimationObject(IAnimationObject *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, IAnimationObject_iface);
}

static inline struct comp_object *obj_from_IClosable(IClosable *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, IClosable_iface);
}

static inline struct comp_object *obj_from_IAgileObject(IAgileObject *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, IAgileObject_iface);
}

static inline struct comp_object *obj_from_IWeakReferenceSource(IWeakReferenceSource *iface)
{
    return CONTAINING_RECORD(iface, struct comp_object, IWeakReferenceSource_iface);
}

struct comp_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IUnknown *target;
};

static inline struct comp_weak_ref *comp_weak_from_iface(IWeakReference *i)
{
    return CONTAINING_RECORD(i, struct comp_weak_ref, IWeakReference_iface);
}

static HRESULT WINAPI comp_weak_QI(IWeakReference *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IWeakReference) ||
        IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = iface;
        IWeakReference_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI comp_weak_AddRef(IWeakReference *iface)
{
    return InterlockedIncrement(&comp_weak_from_iface(iface)->ref);
}

static ULONG WINAPI comp_weak_Release(IWeakReference *iface)
{
    struct comp_weak_ref *w = comp_weak_from_iface(iface);
    ULONG ref = InterlockedDecrement(&w->ref);
    if (!ref) free(w);
    return ref;
}

static HRESULT WINAPI comp_weak_Resolve(IWeakReference *iface, REFIID iid, IInspectable **out)
{
    struct comp_weak_ref *w = comp_weak_from_iface(iface);
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared(&w->lock);
    if (w->target)
    {
        hr = IUnknown_QueryInterface(w->target, iid, (void **)out);
        if (hr == E_NOINTERFACE) hr = S_OK;
    }
    ReleaseSRWLockShared(&w->lock);
    return hr;
}

static const IWeakReferenceVtbl comp_weak_vtbl =
{
    comp_weak_QI, comp_weak_AddRef, comp_weak_Release, comp_weak_Resolve,
};

HRESULT comp_weak_ref_get(struct comp_weak_ref **slot, IUnknown *target, IWeakReference **out)
{
    struct comp_weak_ref *w;
    if (!slot || !out) return E_POINTER;
    *out = NULL;
    w = *slot;
    if (!w)
    {
        struct comp_weak_ref *nw = calloc(1, sizeof(*nw));
        if (!nw) return E_OUTOFMEMORY;
        nw->IWeakReference_iface.lpVtbl = &comp_weak_vtbl;
        nw->ref = 1;
        InitializeSRWLock(&nw->lock);
        nw->target = target;
        w = InterlockedCompareExchangePointer((void **)slot, nw, NULL);
        if (w) free(nw);
        else w = nw;
    }
    *out = &w->IWeakReference_iface;
    IWeakReference_AddRef(*out);
    return S_OK;
}

void comp_weak_ref_invalidate(struct comp_weak_ref **slot)
{
    struct comp_weak_ref *w;
    if (!slot || !*slot) return;
    w = *slot;
    *slot = NULL;
    AcquireSRWLockExclusive(&w->lock);
    w->target = NULL;
    ReleaseSRWLockExclusive(&w->lock);
    IWeakReference_Release(&w->IWeakReference_iface);
}

HRESULT comp_object_qi(struct comp_object *obj, REFIID iid, void **out)
{
    if (!out)
        return E_POINTER;
    *out = NULL;

    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp))
        return E_NOINTERFACE;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_ICompositionObject))
    {
        *out = &obj->ICompositionObject_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICompositionObject2))
    {
        *out = &obj->ICompositionObject2_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICompositionObject3))
    {
        *out = &obj->ICompositionObject3_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICompositionObject4))
    {
        *out = &obj->ICompositionObject4_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICompositionObject5))
    {
        *out = &obj->ICompositionObject5_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAnimationObject))
    {
        *out = &obj->IAnimationObject_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        *out = &obj->IClosable_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &obj->IAgileObject_iface;
        comp_object_addref(obj);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource))
    {
        *out = &obj->IWeakReferenceSource_iface;
        comp_object_addref(obj);
        return S_OK;
    }

    if (obj->qi)
    {
        HRESULT hr = obj->qi(obj, iid, out);
        if (SUCCEEDED(hr))
        {
            comp_object_addref(obj);
            return S_OK;
        }
    }

    TRACE("Unsupported interface %s on %s\n", debugstr_guid(iid), debugstr_w(obj->class_name));
    return E_NOINTERFACE;
}

ULONG comp_object_addref(struct comp_object *obj)
{
    return InterlockedIncrement(&obj->ref);
}

static void comp_object_clear_animations(struct comp_object *obj)
{
    struct comp_active_anim *cur, *next;

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &obj->active_animations, struct comp_active_anim, entry)
    {
        list_remove(&cur->entry);
        WindowsDeleteString(cur->property_name);
        if (cur->animation)
            ICompositionAnimation_Release(cur->animation);
        if (cur->controller)
            IAnimationController_Release(cur->controller);
        free(cur);
    }
}

ULONG comp_object_release(struct comp_object *obj)
{
    ULONG ref = InterlockedDecrement(&obj->ref);

    if (!ref)
    {
        comp_weak_ref_invalidate(&obj->weak_ref);
        if (obj->destroy)
            obj->destroy(obj);

        comp_object_clear_animations(obj);
        WindowsDeleteString(obj->comment);
        if (obj->implicit_animations)
            IImplicitAnimationCollection_Release(obj->implicit_animations);
        if (obj->properties)
            comp_object_release((struct comp_object *)obj->properties);
        if (obj->compositor)
            ICompositor_Release(&obj->compositor->ICompositor_iface);
        DeleteCriticalSection(&obj->cs);
        dcomp_module_unlock();
        free(obj);
    }
    return ref;
}

HRESULT comp_object_get_runtime_class_name(struct comp_object *obj, HSTRING *out)
{
    return comp_hstring_create(obj->class_name, out);
}

HRESULT comp_object_get_trust_level(struct comp_object *obj, TrustLevel *out)
{
    if (!out)
        return E_POINTER;
    *out = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI comp_obj_QueryInterface(ICompositionObject *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_ICompositionObject(iface), iid, out);
}

static ULONG WINAPI comp_obj_AddRef(ICompositionObject *iface)
{
    return comp_object_addref(obj_from_ICompositionObject(iface));
}

static ULONG WINAPI comp_obj_Release(ICompositionObject *iface)
{
    return comp_object_release(obj_from_ICompositionObject(iface));
}

static HRESULT WINAPI comp_obj_GetIids(ICompositionObject *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = {
        &IID_ICompositionObject,
        &IID_ICompositionObject2,
        &IID_ICompositionObject3,
        &IID_ICompositionObject4,
        &IID_ICompositionObject5,
        &IID_IAnimationObject,
        &IID_IClosable,
    };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}

static HRESULT WINAPI comp_obj_GetRuntimeClassName(ICompositionObject *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_ICompositionObject(iface), name);
}

static HRESULT WINAPI comp_obj_GetTrustLevel(ICompositionObject *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_ICompositionObject(iface), level);
}

static HRESULT WINAPI comp_obj_get_Compositor(ICompositionObject *iface, ICompositor **value)
{
    struct comp_object *obj = obj_from_ICompositionObject(iface);

    if (!value)
        return E_POINTER;
    *value = NULL;
    if (obj->closed)
        return RO_E_CLOSED;
    if (obj->compositor)
    {
        *value = &obj->compositor->ICompositor_iface;
        ICompositor_AddRef(*value);
    }
    return S_OK;
}

static HRESULT WINAPI comp_obj_get_Dispatcher(ICompositionObject *iface, ICoreDispatcher **value)
{
    struct comp_object *obj = obj_from_ICompositionObject(iface);

    if (!value)
        return E_POINTER;
    *value = NULL;
    if (obj->closed)
        return RO_E_CLOSED;
    return S_OK;
}

static HRESULT WINAPI comp_obj_get_Properties(ICompositionObject *iface, ICompositionPropertySet **value)
{
    struct comp_object *obj = obj_from_ICompositionObject(iface);

    if (!value)
        return E_POINTER;
    *value = NULL;
    if (obj->closed)
        return RO_E_CLOSED;

    EnterCriticalSection(&obj->cs);
    if (!obj->properties)
    {
        obj->properties = comp_property_set_create_internal(obj->compositor);
        if (!obj->properties)
        {
            LeaveCriticalSection(&obj->cs);
            return E_OUTOFMEMORY;
        }
    }
    comp_object_qi((struct comp_object *)obj->properties, &IID_ICompositionPropertySet, (void **)value);
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static HRESULT comp_obj_start_animation_internal(struct comp_object *obj, HSTRING property_name,
        ICompositionAnimation *animation, IAnimationController *controller)
{
    const WCHAR *name_str;
    struct comp_active_anim *cur, *entry;

    if (obj->closed)
        return RO_E_CLOSED;
    if (!property_name || !animation)
        return E_INVALIDARG;

    name_str = WindowsGetStringRawBuffer(property_name, NULL);

    EnterCriticalSection(&obj->cs);
    LIST_FOR_EACH_ENTRY(cur, &obj->active_animations, struct comp_active_anim, entry)
    {
        const WCHAR *cur_str = WindowsGetStringRawBuffer(cur->property_name, NULL);
        if (!wcscmp(cur_str, name_str))
        {
            if (cur->animation)
                ICompositionAnimation_Release(cur->animation);
            if (cur->controller)
                IAnimationController_Release(cur->controller);
            cur->animation = animation;
            ICompositionAnimation_AddRef(animation);
            cur->controller = controller;
            if (controller)
                IAnimationController_AddRef(controller);
            LeaveCriticalSection(&obj->cs);
            comp_animation_apply_initial(obj, name_str, animation);
            comp_scoped_batch_record_animation(obj, property_name, animation);
            return S_OK;
        }
    }

    entry = calloc(1, sizeof(*entry));
    if (!entry)
    {
        LeaveCriticalSection(&obj->cs);
        return E_OUTOFMEMORY;
    }
    WindowsDuplicateString(property_name, &entry->property_name);
    entry->animation = animation;
    ICompositionAnimation_AddRef(animation);
    entry->controller = controller;
    if (controller)
        IAnimationController_AddRef(controller);
    list_add_tail(&obj->active_animations, &entry->entry);
    LeaveCriticalSection(&obj->cs);
    comp_animation_apply_initial(obj, name_str, animation);
    comp_scoped_batch_record_animation(obj, property_name, animation);
    return S_OK;
}

static HRESULT WINAPI comp_obj_StartAnimation(ICompositionObject *iface, HSTRING name,
        ICompositionAnimation *animation)
{
    return comp_obj_start_animation_internal(obj_from_ICompositionObject(iface), name, animation, NULL);
}

static HRESULT WINAPI comp_obj_StopAnimation(ICompositionObject *iface, HSTRING name)
{
    struct comp_object *obj = obj_from_ICompositionObject(iface);
    const WCHAR *name_str;
    struct comp_active_anim *cur, *next;

    if (obj->closed)
        return RO_E_CLOSED;
    if (!name)
        return E_INVALIDARG;

    name_str = WindowsGetStringRawBuffer(name, NULL);

    EnterCriticalSection(&obj->cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &obj->active_animations, struct comp_active_anim, entry)
    {
        const WCHAR *cur_str = WindowsGetStringRawBuffer(cur->property_name, NULL);
        if (!wcscmp(cur_str, name_str))
        {
            list_remove(&cur->entry);
            WindowsDeleteString(cur->property_name);
            if (cur->animation)
                ICompositionAnimation_Release(cur->animation);
            if (cur->controller)
                IAnimationController_Release(cur->controller);
            free(cur);
            break;
        }
    }
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static const ICompositionObjectVtbl comp_obj_vtbl =
{
    comp_obj_QueryInterface,
    comp_obj_AddRef,
    comp_obj_Release,
    comp_obj_GetIids,
    comp_obj_GetRuntimeClassName,
    comp_obj_GetTrustLevel,
    comp_obj_get_Compositor,
    comp_obj_get_Dispatcher,
    comp_obj_get_Properties,
    comp_obj_StartAnimation,
    comp_obj_StopAnimation,
};

/* ICompositionObject2 */
static HRESULT WINAPI comp_obj2_QueryInterface(ICompositionObject2 *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_ICompositionObject2(iface), iid, out);
}

static ULONG WINAPI comp_obj2_AddRef(ICompositionObject2 *iface)
{
    return comp_object_addref(obj_from_ICompositionObject2(iface));
}

static ULONG WINAPI comp_obj2_Release(ICompositionObject2 *iface)
{
    return comp_object_release(obj_from_ICompositionObject2(iface));
}

static HRESULT WINAPI comp_obj2_GetIids(ICompositionObject2 *iface, ULONG *count, IID **iids)
{
    return comp_obj_GetIids(&obj_from_ICompositionObject2(iface)->ICompositionObject_iface, count, iids);
}

static HRESULT WINAPI comp_obj2_GetRuntimeClassName(ICompositionObject2 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_ICompositionObject2(iface), name);
}

static HRESULT WINAPI comp_obj2_GetTrustLevel(ICompositionObject2 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_ICompositionObject2(iface), level);
}

static HRESULT WINAPI comp_obj2_get_Comment(ICompositionObject2 *iface, HSTRING *value)
{
    struct comp_object *obj = obj_from_ICompositionObject2(iface);
    HRESULT hr;

    if (!value)
        return E_POINTER;
    if (obj->closed)
        return RO_E_CLOSED;

    EnterCriticalSection(&obj->cs);
    hr = WindowsDuplicateString(obj->comment, value);
    LeaveCriticalSection(&obj->cs);
    return hr;
}

static HRESULT WINAPI comp_obj2_put_Comment(ICompositionObject2 *iface, HSTRING value)
{
    struct comp_object *obj = obj_from_ICompositionObject2(iface);
    HSTRING dup = NULL;
    HRESULT hr;

    if (obj->closed)
        return RO_E_CLOSED;

    hr = WindowsDuplicateString(value, &dup);
    if (FAILED(hr))
        return hr;

    EnterCriticalSection(&obj->cs);
    WindowsDeleteString(obj->comment);
    obj->comment = dup;
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static HRESULT WINAPI comp_obj2_get_ImplicitAnimations(ICompositionObject2 *iface,
        IImplicitAnimationCollection **value)
{
    struct comp_object *obj = obj_from_ICompositionObject2(iface);

    if (!value)
        return E_POINTER;
    *value = NULL;
    if (obj->closed)
        return RO_E_CLOSED;

    EnterCriticalSection(&obj->cs);
    if (obj->implicit_animations)
    {
        *value = obj->implicit_animations;
        IImplicitAnimationCollection_AddRef(*value);
    }
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static HRESULT WINAPI comp_obj2_put_ImplicitAnimations(ICompositionObject2 *iface,
        IImplicitAnimationCollection *value)
{
    struct comp_object *obj = obj_from_ICompositionObject2(iface);

    if (obj->closed)
        return RO_E_CLOSED;

    EnterCriticalSection(&obj->cs);
    if (obj->implicit_animations)
        IImplicitAnimationCollection_Release(obj->implicit_animations);
    obj->implicit_animations = value;
    if (value)
        IImplicitAnimationCollection_AddRef(value);
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static HRESULT WINAPI comp_obj2_StartAnimationGroup(ICompositionObject2 *iface,
        ICompositionAnimationBase *value)
{
    struct comp_object *obj = obj_from_ICompositionObject2(iface);
    if (obj->closed)
        return RO_E_CLOSED;
    if (!value)
        return E_INVALIDARG;
    return S_OK;
}

static HRESULT WINAPI comp_obj2_StopAnimationGroup(ICompositionObject2 *iface,
        ICompositionAnimationBase *value)
{
    struct comp_object *obj = obj_from_ICompositionObject2(iface);
    if (obj->closed)
        return RO_E_CLOSED;
    if (!value)
        return E_INVALIDARG;
    return S_OK;
}

static const ICompositionObject2Vtbl comp_obj2_vtbl =
{
    comp_obj2_QueryInterface,
    comp_obj2_AddRef,
    comp_obj2_Release,
    comp_obj2_GetIids,
    comp_obj2_GetRuntimeClassName,
    comp_obj2_GetTrustLevel,
    comp_obj2_get_Comment,
    comp_obj2_put_Comment,
    comp_obj2_get_ImplicitAnimations,
    comp_obj2_put_ImplicitAnimations,
    comp_obj2_StartAnimationGroup,
    comp_obj2_StopAnimationGroup,
};

/* ICompositionObject3 */
static HRESULT WINAPI comp_obj3_QueryInterface(ICompositionObject3 *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_ICompositionObject3(iface), iid, out);
}

static ULONG WINAPI comp_obj3_AddRef(ICompositionObject3 *iface)
{
    return comp_object_addref(obj_from_ICompositionObject3(iface));
}

static ULONG WINAPI comp_obj3_Release(ICompositionObject3 *iface)
{
    return comp_object_release(obj_from_ICompositionObject3(iface));
}

static HRESULT WINAPI comp_obj3_GetIids(ICompositionObject3 *iface, ULONG *count, IID **iids)
{
    return comp_obj_GetIids(&obj_from_ICompositionObject3(iface)->ICompositionObject_iface, count, iids);
}

static HRESULT WINAPI comp_obj3_GetRuntimeClassName(ICompositionObject3 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_ICompositionObject3(iface), name);
}

static HRESULT WINAPI comp_obj3_GetTrustLevel(ICompositionObject3 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_ICompositionObject3(iface), level);
}

static HRESULT WINAPI comp_obj3_get_DispatcherQueue(ICompositionObject3 *iface, IDispatcherQueue **value)
{
    struct comp_object *obj = obj_from_ICompositionObject3(iface);

    if (!value)
        return E_POINTER;
    *value = NULL;
    if (obj->closed)
        return RO_E_CLOSED;
    if (obj->compositor && obj->compositor->dispatcher_queue)
    {
        *value = obj->compositor->dispatcher_queue;
        IDispatcherQueue_AddRef(*value);
    }
    return S_OK;
}

static const ICompositionObject3Vtbl comp_obj3_vtbl =
{
    comp_obj3_QueryInterface,
    comp_obj3_AddRef,
    comp_obj3_Release,
    comp_obj3_GetIids,
    comp_obj3_GetRuntimeClassName,
    comp_obj3_GetTrustLevel,
    comp_obj3_get_DispatcherQueue,
};

/* ICompositionObject4 */
static HRESULT WINAPI comp_obj4_QueryInterface(ICompositionObject4 *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_ICompositionObject4(iface), iid, out);
}

static ULONG WINAPI comp_obj4_AddRef(ICompositionObject4 *iface)
{
    return comp_object_addref(obj_from_ICompositionObject4(iface));
}

static ULONG WINAPI comp_obj4_Release(ICompositionObject4 *iface)
{
    return comp_object_release(obj_from_ICompositionObject4(iface));
}

static HRESULT WINAPI comp_obj4_GetIids(ICompositionObject4 *iface, ULONG *count, IID **iids)
{
    return comp_obj_GetIids(&obj_from_ICompositionObject4(iface)->ICompositionObject_iface, count, iids);
}

static HRESULT WINAPI comp_obj4_GetRuntimeClassName(ICompositionObject4 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_ICompositionObject4(iface), name);
}

static HRESULT WINAPI comp_obj4_GetTrustLevel(ICompositionObject4 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_ICompositionObject4(iface), level);
}

static HRESULT WINAPI comp_obj4_TryGetAnimationController(ICompositionObject4 *iface,
        HSTRING property_name, IAnimationController **result)
{
    struct comp_object *obj = obj_from_ICompositionObject4(iface);
    const WCHAR *name_str;
    struct comp_active_anim *cur;

    if (!result)
        return E_POINTER;
    *result = NULL;
    if (obj->closed)
        return RO_E_CLOSED;
    if (!property_name)
        return S_OK;

    name_str = WindowsGetStringRawBuffer(property_name, NULL);

    EnterCriticalSection(&obj->cs);
    LIST_FOR_EACH_ENTRY(cur, &obj->active_animations, struct comp_active_anim, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->property_name, NULL), name_str))
        {
            if (!cur->controller)
                comp_animation_controller_create(obj->compositor, &cur->controller);
            if (cur->controller)
            {
                *result = cur->controller;
                IAnimationController_AddRef(*result);
            }
            break;
        }
    }
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static const ICompositionObject4Vtbl comp_obj4_vtbl =
{
    comp_obj4_QueryInterface,
    comp_obj4_AddRef,
    comp_obj4_Release,
    comp_obj4_GetIids,
    comp_obj4_GetRuntimeClassName,
    comp_obj4_GetTrustLevel,
    comp_obj4_TryGetAnimationController,
};

/* ICompositionObject5 */
static HRESULT WINAPI comp_obj5_QueryInterface(ICompositionObject5 *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_ICompositionObject5(iface), iid, out);
}

static ULONG WINAPI comp_obj5_AddRef(ICompositionObject5 *iface)
{
    return comp_object_addref(obj_from_ICompositionObject5(iface));
}

static ULONG WINAPI comp_obj5_Release(ICompositionObject5 *iface)
{
    return comp_object_release(obj_from_ICompositionObject5(iface));
}

static HRESULT WINAPI comp_obj5_GetIids(ICompositionObject5 *iface, ULONG *count, IID **iids)
{
    return comp_obj_GetIids(&obj_from_ICompositionObject5(iface)->ICompositionObject_iface, count, iids);
}

static HRESULT WINAPI comp_obj5_GetRuntimeClassName(ICompositionObject5 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_ICompositionObject5(iface), name);
}

static HRESULT WINAPI comp_obj5_GetTrustLevel(ICompositionObject5 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_ICompositionObject5(iface), level);
}

static HRESULT WINAPI comp_obj5_StartAnimationWithController(ICompositionObject5 *iface,
        HSTRING property_name, ICompositionAnimation *animation, IAnimationController *controller)
{
    return comp_obj_start_animation_internal(obj_from_ICompositionObject5(iface), property_name, animation, controller);
}

static const ICompositionObject5Vtbl comp_obj5_vtbl =
{
    comp_obj5_QueryInterface,
    comp_obj5_AddRef,
    comp_obj5_Release,
    comp_obj5_GetIids,
    comp_obj5_GetRuntimeClassName,
    comp_obj5_GetTrustLevel,
    comp_obj5_StartAnimationWithController,
};

/* IAnimationObject */
static HRESULT WINAPI comp_animobj_QueryInterface(IAnimationObject *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_IAnimationObject(iface), iid, out);
}

static ULONG WINAPI comp_animobj_AddRef(IAnimationObject *iface)
{
    return comp_object_addref(obj_from_IAnimationObject(iface));
}

static ULONG WINAPI comp_animobj_Release(IAnimationObject *iface)
{
    return comp_object_release(obj_from_IAnimationObject(iface));
}

static HRESULT WINAPI comp_animobj_GetIids(IAnimationObject *iface, ULONG *count, IID **iids)
{
    return comp_obj_GetIids(&obj_from_IAnimationObject(iface)->ICompositionObject_iface, count, iids);
}

static HRESULT WINAPI comp_animobj_GetRuntimeClassName(IAnimationObject *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_IAnimationObject(iface), name);
}

static HRESULT WINAPI comp_animobj_GetTrustLevel(IAnimationObject *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_IAnimationObject(iface), level);
}

static HRESULT WINAPI comp_animobj_PopulatePropertyInfo(IAnimationObject *iface,
        HSTRING property_name, IAnimationPropertyInfo *property_info)
{
    if (!property_name || !property_info)
        return E_INVALIDARG;
    IAnimationPropertyInfo_put_AccessMode(property_info, AnimationPropertyAccessMode_ReadWrite);
    return S_OK;
}

static const IAnimationObjectVtbl comp_animobj_vtbl =
{
    comp_animobj_QueryInterface,
    comp_animobj_AddRef,
    comp_animobj_Release,
    comp_animobj_GetIids,
    comp_animobj_GetRuntimeClassName,
    comp_animobj_GetTrustLevel,
    comp_animobj_PopulatePropertyInfo,
};

/* IClosable */
static HRESULT WINAPI comp_closable_QueryInterface(IClosable *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_IClosable(iface), iid, out);
}

static ULONG WINAPI comp_closable_AddRef(IClosable *iface)
{
    return comp_object_addref(obj_from_IClosable(iface));
}

static ULONG WINAPI comp_closable_Release(IClosable *iface)
{
    return comp_object_release(obj_from_IClosable(iface));
}

static HRESULT WINAPI comp_closable_GetIids(IClosable *iface, ULONG *count, IID **iids)
{
    return comp_obj_GetIids(&obj_from_IClosable(iface)->ICompositionObject_iface, count, iids);
}

static HRESULT WINAPI comp_closable_GetRuntimeClassName(IClosable *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(obj_from_IClosable(iface), name);
}

static HRESULT WINAPI comp_closable_GetTrustLevel(IClosable *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(obj_from_IClosable(iface), level);
}

static HRESULT WINAPI comp_closable_Close(IClosable *iface)
{
    struct comp_object *obj = obj_from_IClosable(iface);

    EnterCriticalSection(&obj->cs);
    if (!obj->closed)
    {
        obj->closed = TRUE;
        if (obj->close)
            obj->close(obj);
        comp_object_clear_animations(obj);
    }
    LeaveCriticalSection(&obj->cs);
    return S_OK;
}

static const IClosableVtbl comp_closable_vtbl =
{
    comp_closable_QueryInterface,
    comp_closable_AddRef,
    comp_closable_Release,
    comp_closable_GetIids,
    comp_closable_GetRuntimeClassName,
    comp_closable_GetTrustLevel,
    comp_closable_Close,
};

/* IAgileObject */
static HRESULT WINAPI comp_agile_QueryInterface(IAgileObject *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_IAgileObject(iface), iid, out);
}

static ULONG WINAPI comp_agile_AddRef(IAgileObject *iface)
{
    return comp_object_addref(obj_from_IAgileObject(iface));
}

static ULONG WINAPI comp_agile_Release(IAgileObject *iface)
{
    return comp_object_release(obj_from_IAgileObject(iface));
}

static const IAgileObjectVtbl comp_agile_vtbl =
{
    comp_agile_QueryInterface,
    comp_agile_AddRef,
    comp_agile_Release,
};

static HRESULT WINAPI comp_wrs_QueryInterface(IWeakReferenceSource *iface, REFIID iid, void **out)
{
    return comp_object_qi(obj_from_IWeakReferenceSource(iface), iid, out);
}

static ULONG WINAPI comp_wrs_AddRef(IWeakReferenceSource *iface)
{
    return comp_object_addref(obj_from_IWeakReferenceSource(iface));
}

static ULONG WINAPI comp_wrs_Release(IWeakReferenceSource *iface)
{
    return comp_object_release(obj_from_IWeakReferenceSource(iface));
}

static HRESULT WINAPI comp_wrs_GetWeakReference(IWeakReferenceSource *iface, IWeakReference **weak_ref)
{
    struct comp_object *obj = obj_from_IWeakReferenceSource(iface);
    return comp_weak_ref_get(&obj->weak_ref, (IUnknown *)&obj->ICompositionObject_iface, weak_ref);
}

static const IWeakReferenceSourceVtbl comp_wrs_vtbl =
{
    comp_wrs_QueryInterface,
    comp_wrs_AddRef,
    comp_wrs_Release,
    comp_wrs_GetWeakReference,
};

void comp_object_init(struct comp_object *obj, struct comp_compositor *compositor,
        const WCHAR *class_name,
        HRESULT (*qi)(struct comp_object *, REFIID, void **),
        void (*close_fn)(struct comp_object *),
        void (*destroy)(struct comp_object *))
{
    obj->ICompositionObject_iface.lpVtbl = &comp_obj_vtbl;
    obj->ICompositionObject2_iface.lpVtbl = &comp_obj2_vtbl;
    obj->ICompositionObject3_iface.lpVtbl = &comp_obj3_vtbl;
    obj->ICompositionObject4_iface.lpVtbl = &comp_obj4_vtbl;
    obj->ICompositionObject5_iface.lpVtbl = &comp_obj5_vtbl;
    obj->IAnimationObject_iface.lpVtbl = &comp_animobj_vtbl;
    obj->IClosable_iface.lpVtbl = &comp_closable_vtbl;
    obj->IAgileObject_iface.lpVtbl = &comp_agile_vtbl;
    obj->IWeakReferenceSource_iface.lpVtbl = &comp_wrs_vtbl;
    obj->weak_ref = NULL;
    obj->ref = 1;
    obj->closed = FALSE;
    obj->compositor = compositor;
    if (compositor)
        ICompositor_AddRef(&compositor->ICompositor_iface);
    obj->properties = NULL;
    obj->comment = NULL;
    obj->implicit_animations = NULL;
    list_init(&obj->active_animations);
    InitializeCriticalSection(&obj->cs);
    obj->class_name = class_name;
    obj->qi = qi;
    obj->close = close_fn;
    obj->destroy = destroy;
    dcomp_module_lock();
}

/* =========================================================================
 * CompositionPropertySet
 * ========================================================================= */

enum prop_value_type
{
    PROP_TYPE_SCALAR = 1,
    PROP_TYPE_VECTOR2,
    PROP_TYPE_VECTOR3,
    PROP_TYPE_VECTOR4,
    PROP_TYPE_COLOR,
    PROP_TYPE_MATRIX3X2,
    PROP_TYPE_MATRIX4X4,
    PROP_TYPE_QUATERNION,
    PROP_TYPE_BOOLEAN,
};

struct prop_entry
{
    struct list entry;
    HSTRING key;
    enum prop_value_type type;
    union
    {
        FLOAT scalar;
        Vector2 vec2;
        Vector3 vec3;
        Vector4 vec4;
        Color color;
        Matrix3x2 mat3x2;
        Matrix4x4 mat4x4;
        Quaternion quat;
        boolean bool_val;
    } u;
};

struct comp_property_set
{
    struct comp_object base;
    ICompositionPropertySet ICompositionPropertySet_iface;
    ICompositionPropertySet2 ICompositionPropertySet2_iface;
    struct list entries;
};

static inline struct comp_property_set *propset_from_iface(ICompositionPropertySet *iface)
{
    return CONTAINING_RECORD(iface, struct comp_property_set, ICompositionPropertySet_iface);
}

static inline struct comp_property_set *propset_from_iface2(ICompositionPropertySet2 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_property_set, ICompositionPropertySet2_iface);
}

static struct prop_entry *propset_find_or_create(struct comp_property_set *ps, HSTRING name, BOOL create)
{
    const WCHAR *name_str = WindowsGetStringRawBuffer(name, NULL);
    struct prop_entry *cur;

    LIST_FOR_EACH_ENTRY(cur, &ps->entries, struct prop_entry, entry)
    {
        if (!wcscmp(WindowsGetStringRawBuffer(cur->key, NULL), name_str))
            return cur;
    }

    if (!create)
        return NULL;

    cur = calloc(1, sizeof(*cur));
    if (!cur)
        return NULL;
    WindowsDuplicateString(name, &cur->key);
    list_add_tail(&ps->entries, &cur->entry);
    return cur;
}

static HRESULT WINAPI propset_QueryInterface(ICompositionPropertySet *iface, REFIID iid, void **out)
{
    return comp_object_qi(&propset_from_iface(iface)->base, iid, out);
}

static ULONG WINAPI propset_AddRef(ICompositionPropertySet *iface)
{
    return comp_object_addref(&propset_from_iface(iface)->base);
}

static ULONG WINAPI propset_Release(ICompositionPropertySet *iface)
{
    return comp_object_release(&propset_from_iface(iface)->base);
}

static HRESULT WINAPI propset_GetIids(ICompositionPropertySet *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_ICompositionPropertySet, &IID_ICompositionPropertySet2 };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}

static HRESULT WINAPI propset_GetRuntimeClassName(ICompositionPropertySet *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&propset_from_iface(iface)->base, name);
}

static HRESULT WINAPI propset_GetTrustLevel(ICompositionPropertySet *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&propset_from_iface(iface)->base, level);
}

#define PROPSET_INSERT(fn, ptype, field, ctype) \
static HRESULT WINAPI propset_Insert##fn(ICompositionPropertySet *iface, HSTRING name, ctype value) \
{ \
    struct comp_property_set *ps = propset_from_iface(iface); \
    struct prop_entry *e; \
    if (!name) return E_INVALIDARG; \
    EnterCriticalSection(&ps->base.cs); \
    e = propset_find_or_create(ps, name, TRUE); \
    if (!e) { LeaveCriticalSection(&ps->base.cs); return E_OUTOFMEMORY; } \
    e->type = ptype; \
    e->u.field = value; \
    LeaveCriticalSection(&ps->base.cs); \
    return S_OK; \
}

PROPSET_INSERT(Color, PROP_TYPE_COLOR, color, Color)
PROPSET_INSERT(Matrix3x2, PROP_TYPE_MATRIX3X2, mat3x2, Matrix3x2)
PROPSET_INSERT(Matrix4x4, PROP_TYPE_MATRIX4X4, mat4x4, Matrix4x4)
PROPSET_INSERT(Quaternion, PROP_TYPE_QUATERNION, quat, Quaternion)
PROPSET_INSERT(Scalar, PROP_TYPE_SCALAR, scalar, FLOAT)
PROPSET_INSERT(Vector2, PROP_TYPE_VECTOR2, vec2, Vector2)
PROPSET_INSERT(Vector3, PROP_TYPE_VECTOR3, vec3, Vector3)
PROPSET_INSERT(Vector4, PROP_TYPE_VECTOR4, vec4, Vector4)

#define PROPSET_TRYGET(fn, ptype, field, ctype) \
static HRESULT WINAPI propset_TryGet##fn(ICompositionPropertySet *iface, HSTRING name, ctype *value, CompositionGetValueStatus *result) \
{ \
    struct comp_property_set *ps = propset_from_iface(iface); \
    struct prop_entry *e; \
    if (!value || !result) return E_POINTER; \
    if (!name) { *result = CompositionGetValueStatus_NotFound; return S_OK; } \
    EnterCriticalSection(&ps->base.cs); \
    e = propset_find_or_create(ps, name, FALSE); \
    if (!e) { *result = CompositionGetValueStatus_NotFound; } \
    else if (e->type != ptype) { *result = CompositionGetValueStatus_TypeMismatch; } \
    else { *value = e->u.field; *result = CompositionGetValueStatus_Succeeded; } \
    LeaveCriticalSection(&ps->base.cs); \
    return S_OK; \
}

PROPSET_TRYGET(Color, PROP_TYPE_COLOR, color, Color)
PROPSET_TRYGET(Matrix3x2, PROP_TYPE_MATRIX3X2, mat3x2, Matrix3x2)
PROPSET_TRYGET(Matrix4x4, PROP_TYPE_MATRIX4X4, mat4x4, Matrix4x4)
PROPSET_TRYGET(Quaternion, PROP_TYPE_QUATERNION, quat, Quaternion)
static HRESULT WINAPI propset_TryGetScalar(ICompositionPropertySet *iface, HSTRING name, FLOAT *value, CompositionGetValueStatus *result)
{
    struct comp_property_set *ps = propset_from_iface(iface);
    struct prop_entry *e;
    FLOAT eval_val = 0.0f;
    if (!value || !result) return E_POINTER;
    if (!name) { *result = CompositionGetValueStatus_NotFound; return S_OK; }
    if (comp_object_eval_active_scalar_animation(&ps->base, WindowsGetStringRawBuffer(name, NULL), &eval_val))
    {
        *value = eval_val;
        *result = CompositionGetValueStatus_Succeeded;
        return S_OK;
    }
    EnterCriticalSection(&ps->base.cs);
    e = propset_find_or_create(ps, name, FALSE);
    if (!e) { *result = CompositionGetValueStatus_NotFound; }
    else if (e->type != PROP_TYPE_SCALAR) { *result = CompositionGetValueStatus_TypeMismatch; }
    else { *value = e->u.scalar; *result = CompositionGetValueStatus_Succeeded; }
    LeaveCriticalSection(&ps->base.cs);
    return S_OK;
}
PROPSET_TRYGET(Vector2, PROP_TYPE_VECTOR2, vec2, Vector2)
PROPSET_TRYGET(Vector3, PROP_TYPE_VECTOR3, vec3, Vector3)
PROPSET_TRYGET(Vector4, PROP_TYPE_VECTOR4, vec4, Vector4)

static const ICompositionPropertySetVtbl propset_vtbl =
{
    propset_QueryInterface,
    propset_AddRef,
    propset_Release,
    propset_GetIids,
    propset_GetRuntimeClassName,
    propset_GetTrustLevel,
    propset_InsertColor,
    propset_InsertMatrix3x2,
    propset_InsertMatrix4x4,
    propset_InsertQuaternion,
    propset_InsertScalar,
    propset_InsertVector2,
    propset_InsertVector3,
    propset_InsertVector4,
    propset_TryGetColor,
    propset_TryGetMatrix3x2,
    propset_TryGetMatrix4x4,
    propset_TryGetQuaternion,
    propset_TryGetScalar,
    propset_TryGetVector2,
    propset_TryGetVector3,
    propset_TryGetVector4,
};

static HRESULT WINAPI propset2_QueryInterface(ICompositionPropertySet2 *iface, REFIID iid, void **out)
{
    return comp_object_qi(&propset_from_iface2(iface)->base, iid, out);
}

static ULONG WINAPI propset2_AddRef(ICompositionPropertySet2 *iface)
{
    return comp_object_addref(&propset_from_iface2(iface)->base);
}

static ULONG WINAPI propset2_Release(ICompositionPropertySet2 *iface)
{
    return comp_object_release(&propset_from_iface2(iface)->base);
}

static HRESULT WINAPI propset2_GetIids(ICompositionPropertySet2 *iface, ULONG *count, IID **iids)
{
    return propset_GetIids(&propset_from_iface2(iface)->ICompositionPropertySet_iface, count, iids);
}

static HRESULT WINAPI propset2_GetRuntimeClassName(ICompositionPropertySet2 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&propset_from_iface2(iface)->base, name);
}

static HRESULT WINAPI propset2_GetTrustLevel(ICompositionPropertySet2 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&propset_from_iface2(iface)->base, level);
}

static HRESULT WINAPI propset2_InsertBoolean(ICompositionPropertySet2 *iface, HSTRING name, boolean value)
{
    struct comp_property_set *ps = propset_from_iface2(iface);
    struct prop_entry *e;

    if (!name)
        return E_INVALIDARG;
    EnterCriticalSection(&ps->base.cs);
    e = propset_find_or_create(ps, name, TRUE);
    if (!e)
    {
        LeaveCriticalSection(&ps->base.cs);
        return E_OUTOFMEMORY;
    }
    e->type = PROP_TYPE_BOOLEAN;
    e->u.bool_val = value;
    LeaveCriticalSection(&ps->base.cs);
    return S_OK;
}

static HRESULT WINAPI propset2_TryGetBoolean(ICompositionPropertySet2 *iface, HSTRING name,
        boolean *value, CompositionGetValueStatus *result)
{
    struct comp_property_set *ps = propset_from_iface2(iface);
    struct prop_entry *e;

    if (!value || !result)
        return E_POINTER;
    if (!name)
    {
        *result = CompositionGetValueStatus_NotFound;
        return S_OK;
    }
    EnterCriticalSection(&ps->base.cs);
    e = propset_find_or_create(ps, name, FALSE);
    if (!e)
        *result = CompositionGetValueStatus_NotFound;
    else if (e->type != PROP_TYPE_BOOLEAN)
        *result = CompositionGetValueStatus_TypeMismatch;
    else
    {
        *value = e->u.bool_val;
        *result = CompositionGetValueStatus_Succeeded;
    }
    LeaveCriticalSection(&ps->base.cs);
    return S_OK;
}

static const ICompositionPropertySet2Vtbl propset2_vtbl =
{
    propset2_QueryInterface,
    propset2_AddRef,
    propset2_Release,
    propset2_GetIids,
    propset2_GetRuntimeClassName,
    propset2_GetTrustLevel,
    propset2_InsertBoolean,
    propset2_TryGetBoolean,
};

static HRESULT propset_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_property_set *ps = CONTAINING_RECORD(obj, struct comp_property_set, base);

    if (IsEqualGUID(iid, &IID_ICompositionPropertySet))
    {
        *out = &ps->ICompositionPropertySet_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_ICompositionPropertySet2))
    {
        *out = &ps->ICompositionPropertySet2_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static void propset_destroy(struct comp_object *obj)
{
    struct comp_property_set *ps = CONTAINING_RECORD(obj, struct comp_property_set, base);
    struct prop_entry *cur, *next;

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &ps->entries, struct prop_entry, entry)
    {
        list_remove(&cur->entry);
        WindowsDeleteString(cur->key);
        free(cur);
    }
}

struct comp_property_set *comp_property_set_create_internal(struct comp_compositor *compositor)
{
    struct comp_property_set *ps = calloc(1, sizeof(*ps));
    if (!ps)
        return NULL;

    comp_object_init(&ps->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionPropertySet,
            propset_qi, NULL, propset_destroy);
    ps->ICompositionPropertySet_iface.lpVtbl = &propset_vtbl;
    ps->ICompositionPropertySet2_iface.lpVtbl = &propset2_vtbl;
    list_init(&ps->entries);
    return ps;
}

HRESULT comp_property_set_create(struct comp_compositor *compositor, ICompositionPropertySet **out)
{
    struct comp_property_set *ps;

    if (!out)
        return E_POINTER;
    ps = comp_property_set_create_internal(compositor);
    if (!ps)
        return E_OUTOFMEMORY;
    *out = &ps->ICompositionPropertySet_iface;
    return S_OK;
}

/* =========================================================================
 * Visual / ContainerVisual / SpriteVisual / LayerVisual / ShapeVisual / RedirectVisual
 * and VisualCollection / VisualUnorderedCollection
 * ========================================================================= */

enum visual_kind
{
    VISUAL_KIND_CONTAINER = 1,
    VISUAL_KIND_SPRITE,
    VISUAL_KIND_LAYER,
    VISUAL_KIND_SHAPE,
    VISUAL_KIND_REDIRECT,
};

struct comp_visual_collection;

struct comp_visual
{
    struct comp_object base;
    IVisual IVisual_iface;
    IVisual2 IVisual2_iface;
    IVisualElement IVisualElement_iface;
    IContainerVisual IContainerVisual_iface;
    ISpriteVisual ISpriteVisual_iface;
    ISpriteVisual2 ISpriteVisual2_iface;
    ILayerVisual ILayerVisual_iface;
    ILayerVisual2 ILayerVisual2_iface;
    IShapeVisual IShapeVisual_iface;
    IRedirectVisual IRedirectVisual_iface;

    enum visual_kind kind;
    struct list sibling_entry;
    struct comp_visual *parent; /* weak pointer managed by parent's VisualCollection */
    struct comp_visual_collection *children;

    /* IVisual properties */
    Vector2 anchor_point;
    CompositionBackfaceVisibility backface_visibility;
    CompositionBorderMode border_mode;
    Vector3 center_point;
    ICompositionClip *clip;
    CompositionCompositeMode composite_mode;
    boolean is_visible;
    Vector3 offset;
    FLOAT opacity;
    Quaternion orientation;
    FLOAT rotation_angle;
    Vector3 rotation_axis;
    Vector3 scale;
    Vector2 size;
    Matrix4x4 transform_matrix;

    /* IVisual2 properties */
    IVisual *parent_for_transform;
    Vector3 relative_offset_adjustment;
    Vector2 relative_size_adjustment;

    /* Subclass properties */
    ICompositionBrush *brush;
    ICompositionShadow *shadow;
    ICompositionEffectBrush *effect;
    IVector_CompositionShape *shapes;
    ICompositionViewBox *viewbox;
    IVisual *redirect_source;
};

struct comp_visual_collection
{
    struct comp_object base;
    IVisualCollection IVisualCollection_iface;
    IIterable_Visual IIterable_iface;
    struct comp_visual *owner; /* weak pointer, cleared when owner is destroyed */
    struct list children;
    INT32 count;
};

struct visual_iterator
{
    IIterator_Visual IIterator_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    IVisual **items;
    UINT32 count;
    UINT32 index;
};

static inline struct visual_iterator *vis_iter_from_iface(IIterator_Visual *iface)
{
    return CONTAINING_RECORD(iface, struct visual_iterator, IIterator_iface);
}

static inline struct visual_iterator *vis_iter_from_agile(IAgileObject *iface)
{
    return CONTAINING_RECORD(iface, struct visual_iterator, IAgileObject_iface);
}

static HRESULT WINAPI vis_iter_QueryInterface(IIterator_Visual *iface, REFIID iid, void **out)
{
    struct visual_iterator *it = vis_iter_from_iface(iface);
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp))
        return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IIterator_Visual))
    {
        *out = &it->IIterator_iface;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &it->IAgileObject_iface;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI vis_iter_AddRef(IIterator_Visual *iface)
{
    return InterlockedIncrement(&vis_iter_from_iface(iface)->ref);
}

static ULONG WINAPI vis_iter_Release(IIterator_Visual *iface)
{
    struct visual_iterator *it = vis_iter_from_iface(iface);
    ULONG ref = InterlockedDecrement(&it->ref);
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < it->count; i++)
            IVisual_Release(it->items[i]);
        free(it->items);
        dcomp_module_unlock();
        free(it);
    }
    return ref;
}

static HRESULT WINAPI vis_iter_GetIids(IIterator_Visual *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_IIterator_Visual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}

static HRESULT WINAPI vis_iter_GetRuntimeClassName(IIterator_Visual *iface, HSTRING *name)
{
    return comp_hstring_create(L"Windows.Foundation.Collections.IIterator`1<Windows.UI.Composition.Visual>", name);
}

static HRESULT WINAPI vis_iter_GetTrustLevel(IIterator_Visual *iface, TrustLevel *level)
{
    if (!level)
        return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI vis_iter_get_Current(IIterator_Visual *iface, IVisual **value)
{
    struct visual_iterator *it = vis_iter_from_iface(iface);
    if (!value)
        return E_POINTER;
    if (it->index >= it->count)
    {
        *value = NULL;
        return E_BOUNDS;
    }
    *value = it->items[it->index];
    IVisual_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI vis_iter_get_HasCurrent(IIterator_Visual *iface, boolean *value)
{
    struct visual_iterator *it = vis_iter_from_iface(iface);
    if (!value)
        return E_POINTER;
    *value = (it->index < it->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI vis_iter_MoveNext(IIterator_Visual *iface, boolean *value)
{
    struct visual_iterator *it = vis_iter_from_iface(iface);
    if (!value)
        return E_POINTER;
    if (it->index < it->count)
        it->index++;
    *value = (it->index < it->count) ? TRUE : FALSE;
    return S_OK;
}

static HRESULT WINAPI vis_iter_GetMany(IIterator_Visual *iface, UINT32 capacity, IVisual **items, UINT32 *actual)
{
    struct visual_iterator *it = vis_iter_from_iface(iface);
    UINT32 n = 0;

    if (!actual)
        return E_POINTER;
    while (n < capacity && it->index < it->count)
    {
        items[n] = it->items[it->index++];
        IVisual_AddRef(items[n]);
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_VisualVtbl vis_iter_vtbl =
{
    vis_iter_QueryInterface,
    vis_iter_AddRef,
    vis_iter_Release,
    vis_iter_GetIids,
    vis_iter_GetRuntimeClassName,
    vis_iter_GetTrustLevel,
    vis_iter_get_Current,
    vis_iter_get_HasCurrent,
    vis_iter_MoveNext,
    vis_iter_GetMany,
};

static HRESULT WINAPI vis_iter_agile_QI(IAgileObject *iface, REFIID iid, void **out)
{
    return vis_iter_QueryInterface(&vis_iter_from_agile(iface)->IIterator_iface, iid, out);
}
static ULONG WINAPI vis_iter_agile_AddRef(IAgileObject *iface)
{
    return vis_iter_AddRef(&vis_iter_from_agile(iface)->IIterator_iface);
}
static ULONG WINAPI vis_iter_agile_Release(IAgileObject *iface)
{
    return vis_iter_Release(&vis_iter_from_agile(iface)->IIterator_iface);
}

static const IAgileObjectVtbl vis_iter_agile_vtbl =
{
    vis_iter_agile_QI,
    vis_iter_agile_AddRef,
    vis_iter_agile_Release,
};

static struct comp_visual *visual_from_IVisual(IVisual *iface);

static inline struct comp_visual_collection *viscol_from_iface(IVisualCollection *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual_collection, IVisualCollection_iface);
}

static inline struct comp_visual_collection *viscol_from_iter(IIterable_Visual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual_collection, IIterable_iface);
}

static HRESULT WINAPI viscol_QueryInterface(IVisualCollection *iface, REFIID iid, void **out)
{
    return comp_object_qi(&viscol_from_iface(iface)->base, iid, out);
}

static ULONG WINAPI viscol_AddRef(IVisualCollection *iface)
{
    return comp_object_addref(&viscol_from_iface(iface)->base);
}

static ULONG WINAPI viscol_Release(IVisualCollection *iface)
{
    return comp_object_release(&viscol_from_iface(iface)->base);
}

static HRESULT WINAPI viscol_GetIids(IVisualCollection *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_IVisualCollection, &IID_IIterable_Visual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}

static HRESULT WINAPI viscol_GetRuntimeClassName(IVisualCollection *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&viscol_from_iface(iface)->base, name);
}

static HRESULT WINAPI viscol_GetTrustLevel(IVisualCollection *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&viscol_from_iface(iface)->base, level);
}

static HRESULT WINAPI viscol_get_Count(IVisualCollection *iface, INT32 *value)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&col->base.cs);
    *value = col->count;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI viscol_InsertAtTop(IVisualCollection *iface, IVisual *child_iface)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    struct comp_visual *child;

    if (!child_iface)
        return E_INVALIDARG;
    child = visual_from_IVisual(child_iface);
    if (!child)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    if (child->parent || child == col->owner)
    {
        LeaveCriticalSection(&col->base.cs);
        return E_INVALIDARG;
    }
    child->parent = col->owner;
    comp_object_addref(&child->base);
    list_add_tail(&col->children, &child->sibling_entry);
    col->count++;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI viscol_InsertAtBottom(IVisualCollection *iface, IVisual *child_iface)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    struct comp_visual *child;

    if (!child_iface)
        return E_INVALIDARG;
    child = visual_from_IVisual(child_iface);
    if (!child)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    if (child->parent || child == col->owner)
    {
        LeaveCriticalSection(&col->base.cs);
        return E_INVALIDARG;
    }
    child->parent = col->owner;
    comp_object_addref(&child->base);
    list_add_head(&col->children, &child->sibling_entry);
    col->count++;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI viscol_InsertAbove(IVisualCollection *iface, IVisual *child_iface, IVisual *sibling_iface)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    struct comp_visual *child, *sibling;

    if (!child_iface)
        return E_INVALIDARG;
    if (!sibling_iface)
        return viscol_InsertAtTop(iface, child_iface);

    child = visual_from_IVisual(child_iface);
    sibling = visual_from_IVisual(sibling_iface);
    if (!child || !sibling)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    if (child->parent || child == col->owner || sibling->parent != col->owner)
    {
        LeaveCriticalSection(&col->base.cs);
        return E_INVALIDARG;
    }
    child->parent = col->owner;
    comp_object_addref(&child->base);
    list_add_after(&sibling->sibling_entry, &child->sibling_entry);
    col->count++;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI viscol_InsertBelow(IVisualCollection *iface, IVisual *child_iface, IVisual *sibling_iface)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    struct comp_visual *child, *sibling;

    if (!child_iface)
        return E_INVALIDARG;
    if (!sibling_iface)
        return viscol_InsertAtBottom(iface, child_iface);

    child = visual_from_IVisual(child_iface);
    sibling = visual_from_IVisual(sibling_iface);
    if (!child || !sibling)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    if (child->parent || child == col->owner || sibling->parent != col->owner)
    {
        LeaveCriticalSection(&col->base.cs);
        return E_INVALIDARG;
    }
    child->parent = col->owner;
    comp_object_addref(&child->base);
    list_add_before(&sibling->sibling_entry, &child->sibling_entry);
    col->count++;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI viscol_Remove(IVisualCollection *iface, IVisual *child_iface)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    struct comp_visual *child;

    if (!child_iface)
        return E_INVALIDARG;
    child = visual_from_IVisual(child_iface);
    if (!child)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    if (child->parent != col->owner)
    {
        LeaveCriticalSection(&col->base.cs);
        return E_INVALIDARG;
    }
    list_remove(&child->sibling_entry);
    child->parent = NULL;
    col->count--;
    LeaveCriticalSection(&col->base.cs);

    comp_object_release(&child->base);
    return S_OK;
}

static HRESULT WINAPI viscol_RemoveAll(IVisualCollection *iface)
{
    struct comp_visual_collection *col = viscol_from_iface(iface);
    struct comp_visual *cur, *next;
    struct list detached = LIST_INIT(detached);

    EnterCriticalSection(&col->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &col->children, struct comp_visual, sibling_entry)
    {
        list_remove(&cur->sibling_entry);
        cur->parent = NULL;
        list_add_tail(&detached, &cur->sibling_entry);
    }
    col->count = 0;
    LeaveCriticalSection(&col->base.cs);

    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &detached, struct comp_visual, sibling_entry)
    {
        list_remove(&cur->sibling_entry);
        comp_object_release(&cur->base);
    }
    return S_OK;
}

static const IVisualCollectionVtbl viscol_vtbl =
{
    viscol_QueryInterface,
    viscol_AddRef,
    viscol_Release,
    viscol_GetIids,
    viscol_GetRuntimeClassName,
    viscol_GetTrustLevel,
    viscol_get_Count,
    viscol_InsertAbove,
    viscol_InsertAtBottom,
    viscol_InsertAtTop,
    viscol_InsertBelow,
    viscol_Remove,
    viscol_RemoveAll,
};

static HRESULT WINAPI viscol_iter_QueryInterface(IIterable_Visual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&viscol_from_iter(iface)->base, iid, out);
}
static ULONG WINAPI viscol_iter_AddRef(IIterable_Visual *iface)
{
    return comp_object_addref(&viscol_from_iter(iface)->base);
}
static ULONG WINAPI viscol_iter_Release(IIterable_Visual *iface)
{
    return comp_object_release(&viscol_from_iter(iface)->base);
}
static HRESULT WINAPI viscol_iter_GetIids(IIterable_Visual *iface, ULONG *count, IID **iids)
{
    return viscol_GetIids(&viscol_from_iter(iface)->IVisualCollection_iface, count, iids);
}
static HRESULT WINAPI viscol_iter_GetRuntimeClassName(IIterable_Visual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&viscol_from_iter(iface)->base, name);
}
static HRESULT WINAPI viscol_iter_GetTrustLevel(IIterable_Visual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&viscol_from_iter(iface)->base, level);
}

static HRESULT WINAPI viscol_iter_First(IIterable_Visual *iface, IIterator_Visual **out)
{
    struct comp_visual_collection *col = viscol_from_iter(iface);
    struct visual_iterator *it;
    struct comp_visual *cur;
    UINT32 idx = 0;

    if (!out)
        return E_POINTER;

    it = calloc(1, sizeof(*it));
    if (!it)
        return E_OUTOFMEMORY;

    it->IIterator_iface.lpVtbl = &vis_iter_vtbl;
    it->IAgileObject_iface.lpVtbl = &vis_iter_agile_vtbl;
    it->ref = 1;
    dcomp_module_lock();

    EnterCriticalSection(&col->base.cs);
    if (col->count > 0)
    {
        it->items = calloc(col->count, sizeof(*it->items));
        if (!it->items)
        {
            LeaveCriticalSection(&col->base.cs);
            dcomp_module_unlock();
            free(it);
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY(cur, &col->children, struct comp_visual, sibling_entry)
        {
            it->items[idx] = &cur->IVisual_iface;
            IVisual_AddRef(it->items[idx]);
            idx++;
        }
        it->count = idx;
    }
    LeaveCriticalSection(&col->base.cs);

    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_VisualVtbl viscol_iter_vtbl =
{
    viscol_iter_QueryInterface,
    viscol_iter_AddRef,
    viscol_iter_Release,
    viscol_iter_GetIids,
    viscol_iter_GetRuntimeClassName,
    viscol_iter_GetTrustLevel,
    viscol_iter_First,
};

static HRESULT viscol_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_visual_collection *col = CONTAINING_RECORD(obj, struct comp_visual_collection, base);

    if (IsEqualGUID(iid, &IID_IVisualCollection))
    {
        *out = &col->IVisualCollection_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_Visual))
    {
        *out = &col->IIterable_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static void viscol_destroy(struct comp_object *obj)
{
    struct comp_visual_collection *col = CONTAINING_RECORD(obj, struct comp_visual_collection, base);
    viscol_RemoveAll(&col->IVisualCollection_iface);
}

static struct comp_visual_collection *comp_visual_collection_create(struct comp_compositor *compositor,
        struct comp_visual *owner)
{
    struct comp_visual_collection *col = calloc(1, sizeof(*col));
    if (!col)
        return NULL;

    comp_object_init(&col->base, compositor, RuntimeClass_Windows_UI_Composition_VisualCollection,
            viscol_qi, NULL, viscol_destroy);
    col->IVisualCollection_iface.lpVtbl = &viscol_vtbl;
    col->IIterable_iface.lpVtbl = &viscol_iter_vtbl;
    col->owner = owner;
    list_init(&col->children);
    return col;
}

/* VisualUnorderedCollection */
struct unordered_vis_entry
{
    struct list entry;
    IVisual *visual;
};

struct comp_visual_unordered_collection
{
    struct comp_object base;
    IVisualUnorderedCollection IVisualUnorderedCollection_iface;
    IIterable_Visual IIterable_iface;
    struct list items;
    INT32 count;
};

static inline struct comp_visual_unordered_collection *vucol_from_iface(IVisualUnorderedCollection *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual_unordered_collection, IVisualUnorderedCollection_iface);
}

static inline struct comp_visual_unordered_collection *vucol_from_iter(IIterable_Visual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual_unordered_collection, IIterable_iface);
}

static HRESULT WINAPI vucol_QueryInterface(IVisualUnorderedCollection *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vucol_from_iface(iface)->base, iid, out);
}
static ULONG WINAPI vucol_AddRef(IVisualUnorderedCollection *iface)
{
    return comp_object_addref(&vucol_from_iface(iface)->base);
}
static ULONG WINAPI vucol_Release(IVisualUnorderedCollection *iface)
{
    return comp_object_release(&vucol_from_iface(iface)->base);
}
static HRESULT WINAPI vucol_GetIids(IVisualUnorderedCollection *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_IVisualUnorderedCollection, &IID_IIterable_Visual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}
static HRESULT WINAPI vucol_GetRuntimeClassName(IVisualUnorderedCollection *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vucol_from_iface(iface)->base, name);
}
static HRESULT WINAPI vucol_GetTrustLevel(IVisualUnorderedCollection *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vucol_from_iface(iface)->base, level);
}

static HRESULT WINAPI vucol_get_Count(IVisualUnorderedCollection *iface, INT32 *value)
{
    struct comp_visual_unordered_collection *col = vucol_from_iface(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&col->base.cs);
    *value = col->count;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI vucol_Add(IVisualUnorderedCollection *iface, IVisual *visual)
{
    struct comp_visual_unordered_collection *col = vucol_from_iface(iface);
    struct unordered_vis_entry *cur, *e;

    if (!visual)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &col->items, struct unordered_vis_entry, entry)
    {
        if (cur->visual == visual)
        {
            LeaveCriticalSection(&col->base.cs);
            return S_OK;
        }
    }
    e = calloc(1, sizeof(*e));
    if (!e)
    {
        LeaveCriticalSection(&col->base.cs);
        return E_OUTOFMEMORY;
    }
    e->visual = visual;
    IVisual_AddRef(visual);
    list_add_tail(&col->items, &e->entry);
    col->count++;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI vucol_Remove(IVisualUnorderedCollection *iface, IVisual *visual)
{
    struct comp_visual_unordered_collection *col = vucol_from_iface(iface);
    struct unordered_vis_entry *cur, *next;

    if (!visual)
        return E_INVALIDARG;

    EnterCriticalSection(&col->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &col->items, struct unordered_vis_entry, entry)
    {
        if (cur->visual == visual)
        {
            list_remove(&cur->entry);
            col->count--;
            LeaveCriticalSection(&col->base.cs);
            IVisual_Release(cur->visual);
            free(cur);
            return S_OK;
        }
    }
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static HRESULT WINAPI vucol_RemoveAll(IVisualUnorderedCollection *iface)
{
    struct comp_visual_unordered_collection *col = vucol_from_iface(iface);
    struct unordered_vis_entry *cur, *next;

    EnterCriticalSection(&col->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &col->items, struct unordered_vis_entry, entry)
    {
        list_remove(&cur->entry);
        IVisual_Release(cur->visual);
        free(cur);
    }
    col->count = 0;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}

static const IVisualUnorderedCollectionVtbl vucol_vtbl =
{
    vucol_QueryInterface,
    vucol_AddRef,
    vucol_Release,
    vucol_GetIids,
    vucol_GetRuntimeClassName,
    vucol_GetTrustLevel,
    vucol_get_Count,
    vucol_Add,
    vucol_Remove,
    vucol_RemoveAll,
};

static HRESULT WINAPI vucol_iter_QI(IIterable_Visual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vucol_from_iter(iface)->base, iid, out);
}
static ULONG WINAPI vucol_iter_AddRef(IIterable_Visual *iface)
{
    return comp_object_addref(&vucol_from_iter(iface)->base);
}
static ULONG WINAPI vucol_iter_Release(IIterable_Visual *iface)
{
    return comp_object_release(&vucol_from_iter(iface)->base);
}
static HRESULT WINAPI vucol_iter_GetIids(IIterable_Visual *iface, ULONG *count, IID **iids)
{
    return vucol_GetIids(&vucol_from_iter(iface)->IVisualUnorderedCollection_iface, count, iids);
}
static HRESULT WINAPI vucol_iter_GetRuntimeClassName(IIterable_Visual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vucol_from_iter(iface)->base, name);
}
static HRESULT WINAPI vucol_iter_GetTrustLevel(IIterable_Visual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vucol_from_iter(iface)->base, level);
}

static HRESULT WINAPI vucol_iter_First(IIterable_Visual *iface, IIterator_Visual **out)
{
    struct comp_visual_unordered_collection *col = vucol_from_iter(iface);
    struct visual_iterator *it;
    struct unordered_vis_entry *cur;
    UINT32 idx = 0;

    if (!out)
        return E_POINTER;

    it = calloc(1, sizeof(*it));
    if (!it)
        return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &vis_iter_vtbl;
    it->IAgileObject_iface.lpVtbl = &vis_iter_agile_vtbl;
    it->ref = 1;
    dcomp_module_lock();

    EnterCriticalSection(&col->base.cs);
    if (col->count > 0)
    {
        it->items = calloc(col->count, sizeof(*it->items));
        if (!it->items)
        {
            LeaveCriticalSection(&col->base.cs);
            dcomp_module_unlock();
            free(it);
            return E_OUTOFMEMORY;
        }
        LIST_FOR_EACH_ENTRY(cur, &col->items, struct unordered_vis_entry, entry)
        {
            it->items[idx] = cur->visual;
            IVisual_AddRef(cur->visual);
            idx++;
        }
        it->count = idx;
    }
    LeaveCriticalSection(&col->base.cs);

    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_VisualVtbl vucol_iter_vtbl =
{
    vucol_iter_QI,
    vucol_iter_AddRef,
    vucol_iter_Release,
    vucol_iter_GetIids,
    vucol_iter_GetRuntimeClassName,
    vucol_iter_GetTrustLevel,
    vucol_iter_First,
};

static HRESULT vucol_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_visual_unordered_collection *col = CONTAINING_RECORD(obj, struct comp_visual_unordered_collection, base);
    if (IsEqualGUID(iid, &IID_IVisualUnorderedCollection))
    {
        *out = &col->IVisualUnorderedCollection_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_Visual))
    {
        *out = &col->IIterable_iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static void vucol_destroy(struct comp_object *obj)
{
    struct comp_visual_unordered_collection *col = CONTAINING_RECORD(obj, struct comp_visual_unordered_collection, base);
    vucol_RemoveAll(&col->IVisualUnorderedCollection_iface);
}

HRESULT comp_visual_unordered_collection_create(struct comp_compositor *compositor,
        IVisualUnorderedCollection **out)
{
    struct comp_visual_unordered_collection *col = calloc(1, sizeof(*col));
    if (!col)
        return E_OUTOFMEMORY;

    comp_object_init(&col->base, compositor, RuntimeClass_Windows_UI_Composition_VisualUnorderedCollection,
            vucol_qi, NULL, vucol_destroy);
    col->IVisualUnorderedCollection_iface.lpVtbl = &vucol_vtbl;
    col->IIterable_iface.lpVtbl = &vucol_iter_vtbl;
    list_init(&col->items);
    *out = &col->IVisualUnorderedCollection_iface;
    return S_OK;
}

/* IVisual methods */
static inline struct comp_visual *vis_from_IVisual(IVisual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, IVisual_iface);
}
static inline struct comp_visual *vis_from_IVisual2(IVisual2 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, IVisual2_iface);
}
static inline struct comp_visual *vis_from_IVisualElement(IVisualElement *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, IVisualElement_iface);
}
static inline struct comp_visual *vis_from_IContainerVisual(IContainerVisual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, IContainerVisual_iface);
}
static inline struct comp_visual *vis_from_ISpriteVisual(ISpriteVisual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, ISpriteVisual_iface);
}
static inline struct comp_visual *vis_from_ISpriteVisual2(ISpriteVisual2 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, ISpriteVisual2_iface);
}
static inline struct comp_visual *vis_from_ILayerVisual(ILayerVisual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, ILayerVisual_iface);
}
static inline struct comp_visual *vis_from_ILayerVisual2(ILayerVisual2 *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, ILayerVisual2_iface);
}
static inline struct comp_visual *vis_from_IShapeVisual(IShapeVisual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, IShapeVisual_iface);
}
static inline struct comp_visual *vis_from_IRedirectVisual(IRedirectVisual *iface)
{
    return CONTAINING_RECORD(iface, struct comp_visual, IRedirectVisual_iface);
}

static const IVisualVtbl visual_vtbl;

static struct comp_visual *visual_from_IVisual(IVisual *iface)
{
    if (!iface || iface->lpVtbl != &visual_vtbl)
        return NULL;
    return vis_from_IVisual(iface);
}

static HRESULT WINAPI vis_QueryInterface(IVisual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_IVisual(iface)->base, iid, out);
}
static ULONG WINAPI vis_AddRef(IVisual *iface)
{
    return comp_object_addref(&vis_from_IVisual(iface)->base);
}
static ULONG WINAPI vis_Release(IVisual *iface)
{
    return comp_object_release(&vis_from_IVisual(iface)->base);
}
static HRESULT WINAPI vis_GetIids(IVisual *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_IVisual, &IID_IVisual2, &IID_IContainerVisual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}
static HRESULT WINAPI vis_GetRuntimeClassName(IVisual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_IVisual(iface)->base, name);
}
static HRESULT WINAPI vis_GetTrustLevel(IVisual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_IVisual(iface)->base, level);
}

#define VIS_PROP_GETPUT(name, field, type) \
static HRESULT WINAPI vis_get_##name(IVisual *iface, type *value) \
{ \
    struct comp_visual *v = vis_from_IVisual(iface); \
    if (!value) return E_POINTER; \
    EnterCriticalSection(&v->base.cs); \
    *value = v->field; \
    LeaveCriticalSection(&v->base.cs); \
    return S_OK; \
} \
static HRESULT WINAPI vis_put_##name(IVisual *iface, type value) \
{ \
    struct comp_visual *v = vis_from_IVisual(iface); \
    EnterCriticalSection(&v->base.cs); \
    v->field = value; \
    LeaveCriticalSection(&v->base.cs); \
    return S_OK; \
}

VIS_PROP_GETPUT(AnchorPoint, anchor_point, Vector2)
VIS_PROP_GETPUT(BackfaceVisibility, backface_visibility, CompositionBackfaceVisibility)
VIS_PROP_GETPUT(BorderMode, border_mode, CompositionBorderMode)
VIS_PROP_GETPUT(CenterPoint, center_point, Vector3)
VIS_PROP_GETPUT(CompositeMode, composite_mode, CompositionCompositeMode)
VIS_PROP_GETPUT(IsVisible, is_visible, boolean)
VIS_PROP_GETPUT(Offset, offset, Vector3)
static HRESULT WINAPI vis_get_Opacity(IVisual *iface, FLOAT *value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    FLOAT eval_val = 0.0f;
    if (!value) return E_POINTER;
    if (comp_object_eval_active_scalar_animation(&v->base, L"Opacity", &eval_val))
    {
        *value = eval_val;
        return S_OK;
    }
    EnterCriticalSection(&v->base.cs);
    *value = v->opacity;
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}
static HRESULT WINAPI vis_put_Opacity(IVisual *iface, FLOAT value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    EnterCriticalSection(&v->base.cs);
    v->opacity = value;
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}
VIS_PROP_GETPUT(Orientation, orientation, Quaternion)
VIS_PROP_GETPUT(RotationAngle, rotation_angle, FLOAT)
VIS_PROP_GETPUT(RotationAxis, rotation_axis, Vector3)
VIS_PROP_GETPUT(Scale, scale, Vector3)
VIS_PROP_GETPUT(Size, size, Vector2)
VIS_PROP_GETPUT(TransformMatrix, transform_matrix, Matrix4x4)

static HRESULT WINAPI vis_get_Clip(IVisual *iface, ICompositionClip **value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->clip;
    if (*value)
        ICompositionClip_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis_put_Clip(IVisual *iface, ICompositionClip *value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    ICompositionClip *old;
    EnterCriticalSection(&v->base.cs);
    old = v->clip;
    v->clip = value;
    if (value)
        ICompositionClip_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        ICompositionClip_Release(old);
    return S_OK;
}

static HRESULT WINAPI vis_get_Parent(IVisual *iface, IContainerVisual **value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    if (!value)
        return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&v->base.cs);
    if (v->parent)
    {
        *value = &v->parent->IContainerVisual_iface;
        IContainerVisual_AddRef(*value);
    }
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis_get_RotationAngleInDegrees(IVisual *iface, FLOAT *value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->rotation_angle * (FLOAT)(180.0 / M_PI);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis_put_RotationAngleInDegrees(IVisual *iface, FLOAT value)
{
    struct comp_visual *v = vis_from_IVisual(iface);
    EnterCriticalSection(&v->base.cs);
    v->rotation_angle = value * (FLOAT)(M_PI / 180.0);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static const IVisualVtbl visual_vtbl =
{
    vis_QueryInterface,
    vis_AddRef,
    vis_Release,
    vis_GetIids,
    vis_GetRuntimeClassName,
    vis_GetTrustLevel,
    vis_get_AnchorPoint,
    vis_put_AnchorPoint,
    vis_get_BackfaceVisibility,
    vis_put_BackfaceVisibility,
    vis_get_BorderMode,
    vis_put_BorderMode,
    vis_get_CenterPoint,
    vis_put_CenterPoint,
    vis_get_Clip,
    vis_put_Clip,
    vis_get_CompositeMode,
    vis_put_CompositeMode,
    vis_get_IsVisible,
    vis_put_IsVisible,
    vis_get_Offset,
    vis_put_Offset,
    vis_get_Opacity,
    vis_put_Opacity,
    vis_get_Orientation,
    vis_put_Orientation,
    vis_get_Parent,
    vis_get_RotationAngle,
    vis_put_RotationAngle,
    vis_get_RotationAngleInDegrees,
    vis_put_RotationAngleInDegrees,
    vis_get_RotationAxis,
    vis_put_RotationAxis,
    vis_get_Scale,
    vis_put_Scale,
    vis_get_Size,
    vis_put_Size,
    vis_get_TransformMatrix,
    vis_put_TransformMatrix,
};

/* IVisual2 */
static HRESULT WINAPI vis2_QueryInterface(IVisual2 *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_IVisual2(iface)->base, iid, out);
}
static ULONG WINAPI vis2_AddRef(IVisual2 *iface)
{
    return comp_object_addref(&vis_from_IVisual2(iface)->base);
}
static ULONG WINAPI vis2_Release(IVisual2 *iface)
{
    return comp_object_release(&vis_from_IVisual2(iface)->base);
}
static HRESULT WINAPI vis2_GetIids(IVisual2 *iface, ULONG *count, IID **iids)
{
    return vis_GetIids(&vis_from_IVisual2(iface)->IVisual_iface, count, iids);
}
static HRESULT WINAPI vis2_GetRuntimeClassName(IVisual2 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_IVisual2(iface)->base, name);
}
static HRESULT WINAPI vis2_GetTrustLevel(IVisual2 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_IVisual2(iface)->base, level);
}

static HRESULT WINAPI vis2_get_ParentForTransform(IVisual2 *iface, IVisual **value)
{
    struct comp_visual *v = vis_from_IVisual2(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->parent_for_transform;
    if (*value)
        IVisual_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis2_put_ParentForTransform(IVisual2 *iface, IVisual *value)
{
    struct comp_visual *v = vis_from_IVisual2(iface);
    IVisual *old;
    EnterCriticalSection(&v->base.cs);
    old = v->parent_for_transform;
    v->parent_for_transform = value;
    if (value)
        IVisual_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        IVisual_Release(old);
    return S_OK;
}

static HRESULT WINAPI vis2_get_RelativeOffsetAdjustment(IVisual2 *iface, Vector3 *value)
{
    struct comp_visual *v = vis_from_IVisual2(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->relative_offset_adjustment;
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis2_put_RelativeOffsetAdjustment(IVisual2 *iface, Vector3 value)
{
    struct comp_visual *v = vis_from_IVisual2(iface);
    EnterCriticalSection(&v->base.cs);
    v->relative_offset_adjustment = value;
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis2_get_RelativeSizeAdjustment(IVisual2 *iface, Vector2 *value)
{
    struct comp_visual *v = vis_from_IVisual2(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->relative_size_adjustment;
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI vis2_put_RelativeSizeAdjustment(IVisual2 *iface, Vector2 value)
{
    struct comp_visual *v = vis_from_IVisual2(iface);
    EnterCriticalSection(&v->base.cs);
    v->relative_size_adjustment = value;
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static const IVisual2Vtbl visual2_vtbl =
{
    vis2_QueryInterface,
    vis2_AddRef,
    vis2_Release,
    vis2_GetIids,
    vis2_GetRuntimeClassName,
    vis2_GetTrustLevel,
    vis2_get_ParentForTransform,
    vis2_put_ParentForTransform,
    vis2_get_RelativeOffsetAdjustment,
    vis2_put_RelativeOffsetAdjustment,
    vis2_get_RelativeSizeAdjustment,
    vis2_put_RelativeSizeAdjustment,
};

/* IVisualElement */
static HRESULT WINAPI viselem_QI(IVisualElement *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_IVisualElement(iface)->base, iid, out);
}
static ULONG WINAPI viselem_AddRef(IVisualElement *iface)
{
    return comp_object_addref(&vis_from_IVisualElement(iface)->base);
}
static ULONG WINAPI viselem_Release(IVisualElement *iface)
{
    return comp_object_release(&vis_from_IVisualElement(iface)->base);
}
static HRESULT WINAPI viselem_GetIids(IVisualElement *iface, ULONG *count, IID **iids)
{
    return vis_GetIids(&vis_from_IVisualElement(iface)->IVisual_iface, count, iids);
}
static HRESULT WINAPI viselem_GetRuntimeClassName(IVisualElement *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_IVisualElement(iface)->base, name);
}
static HRESULT WINAPI viselem_GetTrustLevel(IVisualElement *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_IVisualElement(iface)->base, level);
}

static const IVisualElementVtbl visual_element_vtbl =
{
    viselem_QI,
    viselem_AddRef,
    viselem_Release,
    viselem_GetIids,
    viselem_GetRuntimeClassName,
    viselem_GetTrustLevel,
};

/* IContainerVisual */
static HRESULT WINAPI container_vis_QI(IContainerVisual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_IContainerVisual(iface)->base, iid, out);
}
static ULONG WINAPI container_vis_AddRef(IContainerVisual *iface)
{
    return comp_object_addref(&vis_from_IContainerVisual(iface)->base);
}
static ULONG WINAPI container_vis_Release(IContainerVisual *iface)
{
    return comp_object_release(&vis_from_IContainerVisual(iface)->base);
}
static HRESULT WINAPI container_vis_GetIids(IContainerVisual *iface, ULONG *count, IID **iids)
{
    return vis_GetIids(&vis_from_IContainerVisual(iface)->IVisual_iface, count, iids);
}
static HRESULT WINAPI container_vis_GetRuntimeClassName(IContainerVisual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_IContainerVisual(iface)->base, name);
}
static HRESULT WINAPI container_vis_GetTrustLevel(IContainerVisual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_IContainerVisual(iface)->base, level);
}

static HRESULT WINAPI container_vis_get_Children(IContainerVisual *iface, IVisualCollection **value)
{
    struct comp_visual *v = vis_from_IContainerVisual(iface);
    if (!value)
        return E_POINTER;
    *value = NULL;
    EnterCriticalSection(&v->base.cs);
    if (!v->children)
    {
        v->children = comp_visual_collection_create(v->base.compositor, v);
        if (!v->children)
        {
            LeaveCriticalSection(&v->base.cs);
            return E_OUTOFMEMORY;
        }
    }
    *value = &v->children->IVisualCollection_iface;
    IVisualCollection_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static const IContainerVisualVtbl container_vis_vtbl =
{
    container_vis_QI,
    container_vis_AddRef,
    container_vis_Release,
    container_vis_GetIids,
    container_vis_GetRuntimeClassName,
    container_vis_GetTrustLevel,
    container_vis_get_Children,
};

/* ISpriteVisual & ISpriteVisual2 */
static HRESULT WINAPI sprite_vis_QI(ISpriteVisual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_ISpriteVisual(iface)->base, iid, out);
}
static ULONG WINAPI sprite_vis_AddRef(ISpriteVisual *iface)
{
    return comp_object_addref(&vis_from_ISpriteVisual(iface)->base);
}
static ULONG WINAPI sprite_vis_Release(ISpriteVisual *iface)
{
    return comp_object_release(&vis_from_ISpriteVisual(iface)->base);
}
static HRESULT WINAPI sprite_vis_GetIids(ISpriteVisual *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_ISpriteVisual, &IID_ISpriteVisual2, &IID_IContainerVisual, &IID_IVisual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}
static HRESULT WINAPI sprite_vis_GetRuntimeClassName(ISpriteVisual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_ISpriteVisual(iface)->base, name);
}
static HRESULT WINAPI sprite_vis_GetTrustLevel(ISpriteVisual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_ISpriteVisual(iface)->base, level);
}

static HRESULT WINAPI sprite_vis_get_Brush(ISpriteVisual *iface, ICompositionBrush **value)
{
    struct comp_visual *v = vis_from_ISpriteVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->brush;
    if (*value)
        ICompositionBrush_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI sprite_vis_put_Brush(ISpriteVisual *iface, ICompositionBrush *value)
{
    struct comp_visual *v = vis_from_ISpriteVisual(iface);
    ICompositionBrush *old;
    EnterCriticalSection(&v->base.cs);
    old = v->brush;
    v->brush = value;
    if (value)
        ICompositionBrush_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        ICompositionBrush_Release(old);
    return S_OK;
}

static const ISpriteVisualVtbl sprite_vis_vtbl =
{
    sprite_vis_QI,
    sprite_vis_AddRef,
    sprite_vis_Release,
    sprite_vis_GetIids,
    sprite_vis_GetRuntimeClassName,
    sprite_vis_GetTrustLevel,
    sprite_vis_get_Brush,
    sprite_vis_put_Brush,
};

static HRESULT WINAPI sprite_vis2_QI(ISpriteVisual2 *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_ISpriteVisual2(iface)->base, iid, out);
}
static ULONG WINAPI sprite_vis2_AddRef(ISpriteVisual2 *iface)
{
    return comp_object_addref(&vis_from_ISpriteVisual2(iface)->base);
}
static ULONG WINAPI sprite_vis2_Release(ISpriteVisual2 *iface)
{
    return comp_object_release(&vis_from_ISpriteVisual2(iface)->base);
}
static HRESULT WINAPI sprite_vis2_GetIids(ISpriteVisual2 *iface, ULONG *count, IID **iids)
{
    return sprite_vis_GetIids(&vis_from_ISpriteVisual2(iface)->ISpriteVisual_iface, count, iids);
}
static HRESULT WINAPI sprite_vis2_GetRuntimeClassName(ISpriteVisual2 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_ISpriteVisual2(iface)->base, name);
}
static HRESULT WINAPI sprite_vis2_GetTrustLevel(ISpriteVisual2 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_ISpriteVisual2(iface)->base, level);
}

static HRESULT WINAPI sprite_vis2_get_Shadow(ISpriteVisual2 *iface, ICompositionShadow **value)
{
    struct comp_visual *v = vis_from_ISpriteVisual2(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->shadow;
    if (*value)
        ICompositionShadow_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI sprite_vis2_put_Shadow(ISpriteVisual2 *iface, ICompositionShadow *value)
{
    struct comp_visual *v = vis_from_ISpriteVisual2(iface);
    ICompositionShadow *old;
    EnterCriticalSection(&v->base.cs);
    old = v->shadow;
    v->shadow = value;
    if (value)
        ICompositionShadow_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        ICompositionShadow_Release(old);
    return S_OK;
}

static const ISpriteVisual2Vtbl sprite_vis2_vtbl =
{
    sprite_vis2_QI,
    sprite_vis2_AddRef,
    sprite_vis2_Release,
    sprite_vis2_GetIids,
    sprite_vis2_GetRuntimeClassName,
    sprite_vis2_GetTrustLevel,
    sprite_vis2_get_Shadow,
    sprite_vis2_put_Shadow,
};

/* ILayerVisual & ILayerVisual2 */
static HRESULT WINAPI layer_vis_QI(ILayerVisual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_ILayerVisual(iface)->base, iid, out);
}
static ULONG WINAPI layer_vis_AddRef(ILayerVisual *iface)
{
    return comp_object_addref(&vis_from_ILayerVisual(iface)->base);
}
static ULONG WINAPI layer_vis_Release(ILayerVisual *iface)
{
    return comp_object_release(&vis_from_ILayerVisual(iface)->base);
}
static HRESULT WINAPI layer_vis_GetIids(ILayerVisual *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_ILayerVisual, &IID_ILayerVisual2, &IID_IContainerVisual, &IID_IVisual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}
static HRESULT WINAPI layer_vis_GetRuntimeClassName(ILayerVisual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_ILayerVisual(iface)->base, name);
}
static HRESULT WINAPI layer_vis_GetTrustLevel(ILayerVisual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_ILayerVisual(iface)->base, level);
}

static HRESULT WINAPI layer_vis_get_Effect(ILayerVisual *iface, ICompositionEffectBrush **value)
{
    struct comp_visual *v = vis_from_ILayerVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->effect;
    if (*value)
        ICompositionEffectBrush_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI layer_vis_put_Effect(ILayerVisual *iface, ICompositionEffectBrush *value)
{
    struct comp_visual *v = vis_from_ILayerVisual(iface);
    ICompositionEffectBrush *old;
    EnterCriticalSection(&v->base.cs);
    old = v->effect;
    v->effect = value;
    if (value)
        ICompositionEffectBrush_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        ICompositionEffectBrush_Release(old);
    return S_OK;
}

static const ILayerVisualVtbl layer_vis_vtbl =
{
    layer_vis_QI,
    layer_vis_AddRef,
    layer_vis_Release,
    layer_vis_GetIids,
    layer_vis_GetRuntimeClassName,
    layer_vis_GetTrustLevel,
    layer_vis_get_Effect,
    layer_vis_put_Effect,
};

static HRESULT WINAPI layer_vis2_QI(ILayerVisual2 *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_ILayerVisual2(iface)->base, iid, out);
}
static ULONG WINAPI layer_vis2_AddRef(ILayerVisual2 *iface)
{
    return comp_object_addref(&vis_from_ILayerVisual2(iface)->base);
}
static ULONG WINAPI layer_vis2_Release(ILayerVisual2 *iface)
{
    return comp_object_release(&vis_from_ILayerVisual2(iface)->base);
}
static HRESULT WINAPI layer_vis2_GetIids(ILayerVisual2 *iface, ULONG *count, IID **iids)
{
    return layer_vis_GetIids(&vis_from_ILayerVisual2(iface)->ILayerVisual_iface, count, iids);
}
static HRESULT WINAPI layer_vis2_GetRuntimeClassName(ILayerVisual2 *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_ILayerVisual2(iface)->base, name);
}
static HRESULT WINAPI layer_vis2_GetTrustLevel(ILayerVisual2 *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_ILayerVisual2(iface)->base, level);
}
static HRESULT WINAPI layer_vis2_get_Shadow(ILayerVisual2 *iface, ICompositionShadow **value)
{
    return sprite_vis2_get_Shadow(&vis_from_ILayerVisual2(iface)->ISpriteVisual2_iface, value);
}
static HRESULT WINAPI layer_vis2_put_Shadow(ILayerVisual2 *iface, ICompositionShadow *value)
{
    return sprite_vis2_put_Shadow(&vis_from_ILayerVisual2(iface)->ISpriteVisual2_iface, value);
}

static const ILayerVisual2Vtbl layer_vis2_vtbl =
{
    layer_vis2_QI,
    layer_vis2_AddRef,
    layer_vis2_Release,
    layer_vis2_GetIids,
    layer_vis2_GetRuntimeClassName,
    layer_vis2_GetTrustLevel,
    layer_vis2_get_Shadow,
    layer_vis2_put_Shadow,
};

/* ShapeCollection (IVector<CompositionShape*>) */
static HRESULT comp_shape_collection_create(struct comp_compositor *compositor,
        IVector_CompositionShape **out);

/* IShapeVisual */
static HRESULT WINAPI shape_vis_QI(IShapeVisual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_IShapeVisual(iface)->base, iid, out);
}
static ULONG WINAPI shape_vis_AddRef(IShapeVisual *iface)
{
    return comp_object_addref(&vis_from_IShapeVisual(iface)->base);
}
static ULONG WINAPI shape_vis_Release(IShapeVisual *iface)
{
    return comp_object_release(&vis_from_IShapeVisual(iface)->base);
}
static HRESULT WINAPI shape_vis_GetIids(IShapeVisual *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_IShapeVisual, &IID_IContainerVisual, &IID_IVisual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}
static HRESULT WINAPI shape_vis_GetRuntimeClassName(IShapeVisual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_IShapeVisual(iface)->base, name);
}
static HRESULT WINAPI shape_vis_GetTrustLevel(IShapeVisual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_IShapeVisual(iface)->base, level);
}

static HRESULT WINAPI shape_vis_get_Shapes(IShapeVisual *iface, IVector_CompositionShape **value)
{
    struct comp_visual *v = vis_from_IShapeVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    if (!v->shapes)
        comp_shape_collection_create(v->base.compositor, &v->shapes);
    *value = v->shapes;
    if (*value)
        IVector_CompositionShape_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return *value ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI shape_vis_get_ViewBox(IShapeVisual *iface, ICompositionViewBox **value)
{
    struct comp_visual *v = vis_from_IShapeVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->viewbox;
    if (*value)
        ICompositionViewBox_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI shape_vis_put_ViewBox(IShapeVisual *iface, ICompositionViewBox *value)
{
    struct comp_visual *v = vis_from_IShapeVisual(iface);
    ICompositionViewBox *old;
    EnterCriticalSection(&v->base.cs);
    old = v->viewbox;
    v->viewbox = value;
    if (value)
        ICompositionViewBox_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        ICompositionViewBox_Release(old);
    return S_OK;
}

static const IShapeVisualVtbl shape_vis_vtbl =
{
    shape_vis_QI,
    shape_vis_AddRef,
    shape_vis_Release,
    shape_vis_GetIids,
    shape_vis_GetRuntimeClassName,
    shape_vis_GetTrustLevel,
    shape_vis_get_Shapes,
    shape_vis_get_ViewBox,
    shape_vis_put_ViewBox,
};

/* IRedirectVisual */
static HRESULT WINAPI redirect_vis_QI(IRedirectVisual *iface, REFIID iid, void **out)
{
    return comp_object_qi(&vis_from_IRedirectVisual(iface)->base, iid, out);
}
static ULONG WINAPI redirect_vis_AddRef(IRedirectVisual *iface)
{
    return comp_object_addref(&vis_from_IRedirectVisual(iface)->base);
}
static ULONG WINAPI redirect_vis_Release(IRedirectVisual *iface)
{
    return comp_object_release(&vis_from_IRedirectVisual(iface)->base);
}
static HRESULT WINAPI redirect_vis_GetIids(IRedirectVisual *iface, ULONG *count, IID **iids)
{
    static const IID *const list[] = { &IID_IRedirectVisual, &IID_IContainerVisual, &IID_IVisual };
    return comp_get_iids_helper(ARRAY_SIZE(list), list, count, iids);
}
static HRESULT WINAPI redirect_vis_GetRuntimeClassName(IRedirectVisual *iface, HSTRING *name)
{
    return comp_object_get_runtime_class_name(&vis_from_IRedirectVisual(iface)->base, name);
}
static HRESULT WINAPI redirect_vis_GetTrustLevel(IRedirectVisual *iface, TrustLevel *level)
{
    return comp_object_get_trust_level(&vis_from_IRedirectVisual(iface)->base, level);
}

static HRESULT WINAPI redirect_vis_get_Source(IRedirectVisual *iface, IVisual **value)
{
    struct comp_visual *v = vis_from_IRedirectVisual(iface);
    if (!value)
        return E_POINTER;
    EnterCriticalSection(&v->base.cs);
    *value = v->redirect_source;
    if (*value)
        IVisual_AddRef(*value);
    LeaveCriticalSection(&v->base.cs);
    return S_OK;
}

static HRESULT WINAPI redirect_vis_put_Source(IRedirectVisual *iface, IVisual *value)
{
    struct comp_visual *v = vis_from_IRedirectVisual(iface);
    IVisual *old;
    EnterCriticalSection(&v->base.cs);
    old = v->redirect_source;
    v->redirect_source = value;
    if (value)
        IVisual_AddRef(value);
    LeaveCriticalSection(&v->base.cs);
    if (old)
        IVisual_Release(old);
    return S_OK;
}

static const IRedirectVisualVtbl redirect_vis_vtbl =
{
    redirect_vis_QI,
    redirect_vis_AddRef,
    redirect_vis_Release,
    redirect_vis_GetIids,
    redirect_vis_GetRuntimeClassName,
    redirect_vis_GetTrustLevel,
    redirect_vis_get_Source,
    redirect_vis_put_Source,
};

static HRESULT visual_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_visual *v = CONTAINING_RECORD(obj, struct comp_visual, base);

    if (IsEqualGUID(iid, &IID_IVisual))
    {
        *out = &v->IVisual_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IVisual2))
    {
        *out = &v->IVisual2_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IVisualElement))
    {
        *out = &v->IVisualElement_iface;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IContainerVisual))
    {
        *out = &v->IContainerVisual_iface;
        return S_OK;
    }
    if (v->kind == VISUAL_KIND_SPRITE)
    {
        if (IsEqualGUID(iid, &IID_ISpriteVisual))
        {
            *out = &v->ISpriteVisual_iface;
            return S_OK;
        }
        if (IsEqualGUID(iid, &IID_ISpriteVisual2))
        {
            *out = &v->ISpriteVisual2_iface;
            return S_OK;
        }
    }
    else if (v->kind == VISUAL_KIND_LAYER)
    {
        if (IsEqualGUID(iid, &IID_ILayerVisual))
        {
            *out = &v->ILayerVisual_iface;
            return S_OK;
        }
        if (IsEqualGUID(iid, &IID_ILayerVisual2))
        {
            *out = &v->ILayerVisual2_iface;
            return S_OK;
        }
    }
    else if (v->kind == VISUAL_KIND_SHAPE)
    {
        if (IsEqualGUID(iid, &IID_IShapeVisual))
        {
            *out = &v->IShapeVisual_iface;
            return S_OK;
        }
    }
    else if (v->kind == VISUAL_KIND_REDIRECT)
    {
        if (IsEqualGUID(iid, &IID_IRedirectVisual))
        {
            *out = &v->IRedirectVisual_iface;
            return S_OK;
        }
    }
    return E_NOINTERFACE;
}

static void visual_destroy(struct comp_object *obj)
{
    struct comp_visual *v = CONTAINING_RECORD(obj, struct comp_visual, base);

    if (v->children)
    {
        v->children->owner = NULL;
        viscol_RemoveAll(&v->children->IVisualCollection_iface);
        comp_object_release(&v->children->base);
    }
    if (v->clip)
        ICompositionClip_Release(v->clip);
    if (v->parent_for_transform)
        IVisual_Release(v->parent_for_transform);
    if (v->brush)
        ICompositionBrush_Release(v->brush);
    if (v->shadow)
        ICompositionShadow_Release(v->shadow);
    if (v->effect)
        ICompositionEffectBrush_Release(v->effect);
    if (v->shapes)
        IVector_CompositionShape_Release(v->shapes);
    if (v->viewbox)
        ICompositionViewBox_Release(v->viewbox);
    if (v->redirect_source)
        IVisual_Release(v->redirect_source);
}

static struct comp_visual *comp_visual_alloc(struct comp_compositor *compositor,
        enum visual_kind kind, const WCHAR *class_name)
{
    struct comp_visual *v = calloc(1, sizeof(*v));
    if (!v)
        return NULL;

    comp_object_init(&v->base, compositor, class_name, visual_qi, NULL, visual_destroy);
    v->IVisual_iface.lpVtbl = &visual_vtbl;
    v->IVisual2_iface.lpVtbl = &visual2_vtbl;
    v->IVisualElement_iface.lpVtbl = &visual_element_vtbl;
    v->IContainerVisual_iface.lpVtbl = &container_vis_vtbl;
    v->ISpriteVisual_iface.lpVtbl = &sprite_vis_vtbl;
    v->ISpriteVisual2_iface.lpVtbl = &sprite_vis2_vtbl;
    v->ILayerVisual_iface.lpVtbl = &layer_vis_vtbl;
    v->ILayerVisual2_iface.lpVtbl = &layer_vis2_vtbl;
    v->IShapeVisual_iface.lpVtbl = &shape_vis_vtbl;
    v->IRedirectVisual_iface.lpVtbl = &redirect_vis_vtbl;

    v->kind = kind;
    v->is_visible = TRUE;
    v->opacity = 1.0f;
    v->scale.X = 1.0f;
    v->scale.Y = 1.0f;
    v->scale.Z = 1.0f;
    v->rotation_axis.Z = 1.0f;
    v->orientation.W = 1.0f;
    v->transform_matrix.M11 = 1.0f;
    v->transform_matrix.M22 = 1.0f;
    v->transform_matrix.M33 = 1.0f;
    v->transform_matrix.M44 = 1.0f;
    return v;
}

HRESULT comp_container_visual_create(struct comp_compositor *compositor, IContainerVisual **out)
{
    struct comp_visual *v;
    if (!out)
        return E_POINTER;
    v = comp_visual_alloc(compositor, VISUAL_KIND_CONTAINER, RuntimeClass_Windows_UI_Composition_ContainerVisual);
    if (!v)
        return E_OUTOFMEMORY;
    *out = &v->IContainerVisual_iface;
    return S_OK;
}

HRESULT comp_sprite_visual_create(struct comp_compositor *compositor, ISpriteVisual **out)
{
    struct comp_visual *v;
    if (!out)
        return E_POINTER;
    v = comp_visual_alloc(compositor, VISUAL_KIND_SPRITE, RuntimeClass_Windows_UI_Composition_SpriteVisual);
    if (!v)
        return E_OUTOFMEMORY;
    *out = &v->ISpriteVisual_iface;
    return S_OK;
}

HRESULT comp_layer_visual_create(struct comp_compositor *compositor, ILayerVisual **out)
{
    struct comp_visual *v;
    if (!out)
        return E_POINTER;
    v = comp_visual_alloc(compositor, VISUAL_KIND_LAYER, RuntimeClass_Windows_UI_Composition_LayerVisual);
    if (!v)
        return E_OUTOFMEMORY;
    *out = &v->ILayerVisual_iface;
    return S_OK;
}

HRESULT comp_shape_visual_create(struct comp_compositor *compositor, IShapeVisual **out)
{
    struct comp_visual *v;
    if (!out)
        return E_POINTER;
    v = comp_visual_alloc(compositor, VISUAL_KIND_SHAPE, RuntimeClass_Windows_UI_Composition_ShapeVisual);
    if (!v)
        return E_OUTOFMEMORY;
    *out = &v->IShapeVisual_iface;
    return S_OK;
}

HRESULT comp_redirect_visual_create(struct comp_compositor *compositor, IVisual *source, IRedirectVisual **out)
{
    struct comp_visual *v;
    if (!out)
        return E_POINTER;
    v = comp_visual_alloc(compositor, VISUAL_KIND_REDIRECT, RuntimeClass_Windows_UI_Composition_RedirectVisual);
    if (!v)
        return E_OUTOFMEMORY;
    if (source)
    {
        v->redirect_source = source;
        IVisual_AddRef(source);
    }
    *out = &v->IRedirectVisual_iface;
    return S_OK;
}

/* =========================================================================
 * Clips: InsetClip, RectangleClip, CompositionGeometricClip
 * ========================================================================= */

enum clip_kind
{
    CLIP_KIND_INSET = 1,
    CLIP_KIND_RECTANGLE,
    CLIP_KIND_GEOMETRIC,
};

struct comp_clip
{
    struct comp_object base;
    ICompositionClip ICompositionClip_iface;
    ICompositionClip2 ICompositionClip2_iface;
    IInsetClip IInsetClip_iface;
    IRectangleClip IRectangleClip_iface;
    ICompositionGeometricClip ICompositionGeometricClip_iface;

    enum clip_kind kind;
    Vector2 anchor_point;
    Vector2 center_point;
    Vector2 offset;
    FLOAT rotation_angle;
    Vector2 scale;
    Matrix3x2 transform_matrix;

    FLOAT left, top, right, bottom;
    Vector2 tl_radius, tr_radius, br_radius, bl_radius;
    ICompositionGeometry *geometry;
    ICompositionViewBox *viewbox;
};

static inline struct comp_clip *clip_from_base(ICompositionClip *iface) { return CONTAINING_RECORD(iface, struct comp_clip, ICompositionClip_iface); }
static inline struct comp_clip *clip_from_base2(ICompositionClip2 *iface) { return CONTAINING_RECORD(iface, struct comp_clip, ICompositionClip2_iface); }
static inline struct comp_clip *clip_from_inset(IInsetClip *iface) { return CONTAINING_RECORD(iface, struct comp_clip, IInsetClip_iface); }
static inline struct comp_clip *clip_from_rect(IRectangleClip *iface) { return CONTAINING_RECORD(iface, struct comp_clip, IRectangleClip_iface); }
static inline struct comp_clip *clip_from_geom(ICompositionGeometricClip *iface) { return CONTAINING_RECORD(iface, struct comp_clip, ICompositionGeometricClip_iface); }

static HRESULT WINAPI clip_QI(ICompositionClip *i, REFIID iid, void **o) { return comp_object_qi(&clip_from_base(i)->base, iid, o); }
static ULONG WINAPI clip_AddRef(ICompositionClip *i) { return comp_object_addref(&clip_from_base(i)->base); }
static ULONG WINAPI clip_Release(ICompositionClip *i) { return comp_object_release(&clip_from_base(i)->base); }
static HRESULT WINAPI clip_GetIids(ICompositionClip *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionClip, &IID_ICompositionClip2 }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI clip_GetRuntimeClassName(ICompositionClip *i, HSTRING *n) { return comp_object_get_runtime_class_name(&clip_from_base(i)->base, n); }
static HRESULT WINAPI clip_GetTrustLevel(ICompositionClip *i, TrustLevel *t) { return comp_object_get_trust_level(&clip_from_base(i)->base, t); }

static const ICompositionClipVtbl clip_vtbl = { clip_QI, clip_AddRef, clip_Release, clip_GetIids, clip_GetRuntimeClassName, clip_GetTrustLevel };

static HRESULT WINAPI clip2_QI(ICompositionClip2 *i, REFIID iid, void **o) { return comp_object_qi(&clip_from_base2(i)->base, iid, o); }
static ULONG WINAPI clip2_AddRef(ICompositionClip2 *i) { return comp_object_addref(&clip_from_base2(i)->base); }
static ULONG WINAPI clip2_Release(ICompositionClip2 *i) { return comp_object_release(&clip_from_base2(i)->base); }
static HRESULT WINAPI clip2_GetIids(ICompositionClip2 *i, ULONG *c, IID **ids) { return clip_GetIids(&clip_from_base2(i)->ICompositionClip_iface, c, ids); }
static HRESULT WINAPI clip2_GetRuntimeClassName(ICompositionClip2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&clip_from_base2(i)->base, n); }
static HRESULT WINAPI clip2_GetTrustLevel(ICompositionClip2 *i, TrustLevel *t) { return comp_object_get_trust_level(&clip_from_base2(i)->base, t); }
static HRESULT WINAPI clip2_get_AnchorPoint(ICompositionClip2 *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->anchor_point; return S_OK; }
static HRESULT WINAPI clip2_put_AnchorPoint(ICompositionClip2 *i, Vector2 v) { clip_from_base2(i)->anchor_point = v; return S_OK; }
static HRESULT WINAPI clip2_get_CenterPoint(ICompositionClip2 *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->center_point; return S_OK; }
static HRESULT WINAPI clip2_put_CenterPoint(ICompositionClip2 *i, Vector2 v) { clip_from_base2(i)->center_point = v; return S_OK; }
static HRESULT WINAPI clip2_get_Offset(ICompositionClip2 *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->offset; return S_OK; }
static HRESULT WINAPI clip2_put_Offset(ICompositionClip2 *i, Vector2 v) { clip_from_base2(i)->offset = v; return S_OK; }
static HRESULT WINAPI clip2_get_RotationAngle(ICompositionClip2 *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->rotation_angle; return S_OK; }
static HRESULT WINAPI clip2_put_RotationAngle(ICompositionClip2 *i, FLOAT v) { clip_from_base2(i)->rotation_angle = v; return S_OK; }
static HRESULT WINAPI clip2_get_RotationAngleInDegrees(ICompositionClip2 *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->rotation_angle * (FLOAT)(180.0 / M_PI); return S_OK; }
static HRESULT WINAPI clip2_put_RotationAngleInDegrees(ICompositionClip2 *i, FLOAT v) { clip_from_base2(i)->rotation_angle = v * (FLOAT)(M_PI / 180.0); return S_OK; }
static HRESULT WINAPI clip2_get_Scale(ICompositionClip2 *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->scale; return S_OK; }
static HRESULT WINAPI clip2_put_Scale(ICompositionClip2 *i, Vector2 v) { clip_from_base2(i)->scale = v; return S_OK; }
static HRESULT WINAPI clip2_get_TransformMatrix(ICompositionClip2 *i, Matrix3x2 *v) { if (!v) return E_POINTER; *v = clip_from_base2(i)->transform_matrix; return S_OK; }
static HRESULT WINAPI clip2_put_TransformMatrix(ICompositionClip2 *i, Matrix3x2 v) { clip_from_base2(i)->transform_matrix = v; return S_OK; }

static const ICompositionClip2Vtbl clip2_vtbl =
{
    clip2_QI, clip2_AddRef, clip2_Release, clip2_GetIids, clip2_GetRuntimeClassName, clip2_GetTrustLevel,
    clip2_get_AnchorPoint, clip2_put_AnchorPoint, clip2_get_CenterPoint, clip2_put_CenterPoint,
    clip2_get_Offset, clip2_put_Offset, clip2_get_RotationAngle, clip2_put_RotationAngle,
    clip2_get_RotationAngleInDegrees, clip2_put_RotationAngleInDegrees,
    clip2_get_Scale, clip2_put_Scale, clip2_get_TransformMatrix, clip2_put_TransformMatrix,
};

static HRESULT WINAPI inset_QI(IInsetClip *i, REFIID iid, void **o) { return comp_object_qi(&clip_from_inset(i)->base, iid, o); }
static ULONG WINAPI inset_AddRef(IInsetClip *i) { return comp_object_addref(&clip_from_inset(i)->base); }
static ULONG WINAPI inset_Release(IInsetClip *i) { return comp_object_release(&clip_from_inset(i)->base); }
static HRESULT WINAPI inset_GetIids(IInsetClip *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IInsetClip, &IID_ICompositionClip }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI inset_GetRuntimeClassName(IInsetClip *i, HSTRING *n) { return comp_object_get_runtime_class_name(&clip_from_inset(i)->base, n); }
static HRESULT WINAPI inset_GetTrustLevel(IInsetClip *i, TrustLevel *t) { return comp_object_get_trust_level(&clip_from_inset(i)->base, t); }
static HRESULT WINAPI inset_get_Bottom(IInsetClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_inset(i)->bottom; return S_OK; }
static HRESULT WINAPI inset_put_Bottom(IInsetClip *i, FLOAT v) { clip_from_inset(i)->bottom = v; return S_OK; }
static HRESULT WINAPI inset_get_Left(IInsetClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_inset(i)->left; return S_OK; }
static HRESULT WINAPI inset_put_Left(IInsetClip *i, FLOAT v) { clip_from_inset(i)->left = v; return S_OK; }
static HRESULT WINAPI inset_get_Right(IInsetClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_inset(i)->right; return S_OK; }
static HRESULT WINAPI inset_put_Right(IInsetClip *i, FLOAT v) { clip_from_inset(i)->right = v; return S_OK; }
static HRESULT WINAPI inset_get_Top(IInsetClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_inset(i)->top; return S_OK; }
static HRESULT WINAPI inset_put_Top(IInsetClip *i, FLOAT v) { clip_from_inset(i)->top = v; return S_OK; }

static const IInsetClipVtbl inset_clip_vtbl =
{
    inset_QI, inset_AddRef, inset_Release, inset_GetIids, inset_GetRuntimeClassName, inset_GetTrustLevel,
    inset_get_Bottom, inset_put_Bottom, inset_get_Left, inset_put_Left,
    inset_get_Right, inset_put_Right, inset_get_Top, inset_put_Top,
};

static HRESULT WINAPI rectclip_QI(IRectangleClip *i, REFIID iid, void **o) { return comp_object_qi(&clip_from_rect(i)->base, iid, o); }
static ULONG WINAPI rectclip_AddRef(IRectangleClip *i) { return comp_object_addref(&clip_from_rect(i)->base); }
static ULONG WINAPI rectclip_Release(IRectangleClip *i) { return comp_object_release(&clip_from_rect(i)->base); }
static HRESULT WINAPI rectclip_GetIids(IRectangleClip *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IRectangleClip, &IID_ICompositionClip }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI rectclip_GetRuntimeClassName(IRectangleClip *i, HSTRING *n) { return comp_object_get_runtime_class_name(&clip_from_rect(i)->base, n); }
static HRESULT WINAPI rectclip_GetTrustLevel(IRectangleClip *i, TrustLevel *t) { return comp_object_get_trust_level(&clip_from_rect(i)->base, t); }
static HRESULT WINAPI rectclip_get_Bottom(IRectangleClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->bottom; return S_OK; }
static HRESULT WINAPI rectclip_put_Bottom(IRectangleClip *i, FLOAT v) { clip_from_rect(i)->bottom = v; return S_OK; }
static HRESULT WINAPI rectclip_get_BottomLeftRadius(IRectangleClip *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->bl_radius; return S_OK; }
static HRESULT WINAPI rectclip_put_BottomLeftRadius(IRectangleClip *i, Vector2 v) { clip_from_rect(i)->bl_radius = v; return S_OK; }
static HRESULT WINAPI rectclip_get_BottomRightRadius(IRectangleClip *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->br_radius; return S_OK; }
static HRESULT WINAPI rectclip_put_BottomRightRadius(IRectangleClip *i, Vector2 v) { clip_from_rect(i)->br_radius = v; return S_OK; }
static HRESULT WINAPI rectclip_get_Left(IRectangleClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->left; return S_OK; }
static HRESULT WINAPI rectclip_put_Left(IRectangleClip *i, FLOAT v) { clip_from_rect(i)->left = v; return S_OK; }
static HRESULT WINAPI rectclip_get_Right(IRectangleClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->right; return S_OK; }
static HRESULT WINAPI rectclip_put_Right(IRectangleClip *i, FLOAT v) { clip_from_rect(i)->right = v; return S_OK; }
static HRESULT WINAPI rectclip_get_Top(IRectangleClip *i, FLOAT *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->top; return S_OK; }
static HRESULT WINAPI rectclip_put_Top(IRectangleClip *i, FLOAT v) { clip_from_rect(i)->top = v; return S_OK; }
static HRESULT WINAPI rectclip_get_TopLeftRadius(IRectangleClip *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->tl_radius; return S_OK; }
static HRESULT WINAPI rectclip_put_TopLeftRadius(IRectangleClip *i, Vector2 v) { clip_from_rect(i)->tl_radius = v; return S_OK; }
static HRESULT WINAPI rectclip_get_TopRightRadius(IRectangleClip *i, Vector2 *v) { if (!v) return E_POINTER; *v = clip_from_rect(i)->tr_radius; return S_OK; }
static HRESULT WINAPI rectclip_put_TopRightRadius(IRectangleClip *i, Vector2 v) { clip_from_rect(i)->tr_radius = v; return S_OK; }

static const IRectangleClipVtbl rect_clip_vtbl =
{
    rectclip_QI, rectclip_AddRef, rectclip_Release, rectclip_GetIids, rectclip_GetRuntimeClassName, rectclip_GetTrustLevel,
    rectclip_get_Bottom, rectclip_put_Bottom, rectclip_get_BottomLeftRadius, rectclip_put_BottomLeftRadius,
    rectclip_get_BottomRightRadius, rectclip_put_BottomRightRadius, rectclip_get_Left, rectclip_put_Left,
    rectclip_get_Right, rectclip_put_Right, rectclip_get_Top, rectclip_put_Top,
    rectclip_get_TopLeftRadius, rectclip_put_TopLeftRadius, rectclip_get_TopRightRadius, rectclip_put_TopRightRadius,
};

static HRESULT WINAPI geomclip_QI(ICompositionGeometricClip *i, REFIID iid, void **o) { return comp_object_qi(&clip_from_geom(i)->base, iid, o); }
static ULONG WINAPI geomclip_AddRef(ICompositionGeometricClip *i) { return comp_object_addref(&clip_from_geom(i)->base); }
static ULONG WINAPI geomclip_Release(ICompositionGeometricClip *i) { return comp_object_release(&clip_from_geom(i)->base); }
static HRESULT WINAPI geomclip_GetIids(ICompositionGeometricClip *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionGeometricClip, &IID_ICompositionClip }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI geomclip_GetRuntimeClassName(ICompositionGeometricClip *i, HSTRING *n) { return comp_object_get_runtime_class_name(&clip_from_geom(i)->base, n); }
static HRESULT WINAPI geomclip_GetTrustLevel(ICompositionGeometricClip *i, TrustLevel *t) { return comp_object_get_trust_level(&clip_from_geom(i)->base, t); }

static HRESULT WINAPI geomclip_get_Geometry(ICompositionGeometricClip *i, ICompositionGeometry **v)
{
    struct comp_clip *c = clip_from_geom(i);
    if (!v) return E_POINTER;
    *v = c->geometry;
    if (*v) ICompositionGeometry_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI geomclip_put_Geometry(ICompositionGeometricClip *i, ICompositionGeometry *v)
{
    struct comp_clip *c = clip_from_geom(i);
    if (c->geometry) ICompositionGeometry_Release(c->geometry);
    c->geometry = v;
    if (v) ICompositionGeometry_AddRef(v);
    return S_OK;
}
static HRESULT WINAPI geomclip_get_ViewBox(ICompositionGeometricClip *i, ICompositionViewBox **v)
{
    struct comp_clip *c = clip_from_geom(i);
    if (!v) return E_POINTER;
    *v = c->viewbox;
    if (*v) ICompositionViewBox_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI geomclip_put_ViewBox(ICompositionGeometricClip *i, ICompositionViewBox *v)
{
    struct comp_clip *c = clip_from_geom(i);
    if (c->viewbox) ICompositionViewBox_Release(c->viewbox);
    c->viewbox = v;
    if (v) ICompositionViewBox_AddRef(v);
    return S_OK;
}

static const ICompositionGeometricClipVtbl geom_clip_vtbl =
{
    geomclip_QI, geomclip_AddRef, geomclip_Release, geomclip_GetIids, geomclip_GetRuntimeClassName, geomclip_GetTrustLevel,
    geomclip_get_Geometry, geomclip_put_Geometry, geomclip_get_ViewBox, geomclip_put_ViewBox,
};

static HRESULT clip_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_clip *c = CONTAINING_RECORD(obj, struct comp_clip, base);
    if (IsEqualGUID(iid, &IID_ICompositionClip)) { *out = &c->ICompositionClip_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionClip2)) { *out = &c->ICompositionClip2_iface; return S_OK; }
    if (c->kind == CLIP_KIND_INSET && IsEqualGUID(iid, &IID_IInsetClip)) { *out = &c->IInsetClip_iface; return S_OK; }
    if (c->kind == CLIP_KIND_RECTANGLE && IsEqualGUID(iid, &IID_IRectangleClip)) { *out = &c->IRectangleClip_iface; return S_OK; }
    if (c->kind == CLIP_KIND_GEOMETRIC && IsEqualGUID(iid, &IID_ICompositionGeometricClip)) { *out = &c->ICompositionGeometricClip_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void clip_destroy(struct comp_object *obj)
{
    struct comp_clip *c = CONTAINING_RECORD(obj, struct comp_clip, base);
    if (c->geometry) ICompositionGeometry_Release(c->geometry);
    if (c->viewbox) ICompositionViewBox_Release(c->viewbox);
}

static struct comp_clip *comp_clip_alloc(struct comp_compositor *compositor, enum clip_kind kind, const WCHAR *cls)
{
    struct comp_clip *c = calloc(1, sizeof(*c));
    if (!c) return NULL;
    comp_object_init(&c->base, compositor, cls, clip_qi, NULL, clip_destroy);
    c->ICompositionClip_iface.lpVtbl = &clip_vtbl;
    c->ICompositionClip2_iface.lpVtbl = &clip2_vtbl;
    c->IInsetClip_iface.lpVtbl = &inset_clip_vtbl;
    c->IRectangleClip_iface.lpVtbl = &rect_clip_vtbl;
    c->ICompositionGeometricClip_iface.lpVtbl = &geom_clip_vtbl;
    c->kind = kind;
    c->scale.X = 1.0f;
    c->scale.Y = 1.0f;
    c->transform_matrix.M11 = 1.0f;
    c->transform_matrix.M22 = 1.0f;
    return c;
}

HRESULT comp_inset_clip_create(struct comp_compositor *compositor,
        FLOAT left, FLOAT top, FLOAT right, FLOAT bottom, IInsetClip **out)
{
    struct comp_clip *c;
    if (!out) return E_POINTER;
    c = comp_clip_alloc(compositor, CLIP_KIND_INSET, RuntimeClass_Windows_UI_Composition_InsetClip);
    if (!c) return E_OUTOFMEMORY;
    c->left = left; c->top = top; c->right = right; c->bottom = bottom;
    *out = &c->IInsetClip_iface;
    return S_OK;
}

HRESULT comp_rectangle_clip_create(struct comp_compositor *compositor,
        FLOAT left, FLOAT top, FLOAT right, FLOAT bottom,
        Vector2 tl, Vector2 tr, Vector2 br, Vector2 bl, IRectangleClip **out)
{
    struct comp_clip *c;
    if (!out) return E_POINTER;
    c = comp_clip_alloc(compositor, CLIP_KIND_RECTANGLE, RuntimeClass_Windows_UI_Composition_RectangleClip);
    if (!c) return E_OUTOFMEMORY;
    c->left = left; c->top = top; c->right = right; c->bottom = bottom;
    c->tl_radius = tl; c->tr_radius = tr; c->br_radius = br; c->bl_radius = bl;
    *out = &c->IRectangleClip_iface;
    return S_OK;
}

HRESULT comp_geometric_clip_create(struct comp_compositor *compositor,
        ICompositionGeometry *geometry, ICompositionGeometricClip **out)
{
    struct comp_clip *c;
    if (!out) return E_POINTER;
    c = comp_clip_alloc(compositor, CLIP_KIND_GEOMETRIC, RuntimeClass_Windows_UI_Composition_CompositionGeometricClip);
    if (!c) return E_OUTOFMEMORY;
    if (geometry)
    {
        c->geometry = geometry;
        ICompositionGeometry_AddRef(geometry);
    }
    *out = &c->ICompositionGeometricClip_iface;
    return S_OK;
}

/* =========================================================================
 * Geometries & CompositionPath
 * ========================================================================= */

struct comp_path
{
    ICompositionPath ICompositionPath_iface;
    IGeometrySource2D IGeometrySource2D_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    IGeometrySource2D *source;
};

static inline struct comp_path *path_from_iface(ICompositionPath *i) { return CONTAINING_RECORD(i, struct comp_path, ICompositionPath_iface); }
static inline struct comp_path *path_from_src(IGeometrySource2D *i) { return CONTAINING_RECORD(i, struct comp_path, IGeometrySource2D_iface); }
static inline struct comp_path *path_from_agile(IAgileObject *i) { return CONTAINING_RECORD(i, struct comp_path, IAgileObject_iface); }

static HRESULT WINAPI path_QI(ICompositionPath *iface, REFIID iid, void **out)
{
    struct comp_path *p = path_from_iface(iface);
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_ICompositionPath))
    {
        *out = &p->ICompositionPath_iface;
        InterlockedIncrement(&p->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IGeometrySource2D))
    {
        *out = &p->IGeometrySource2D_iface;
        InterlockedIncrement(&p->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = &p->IAgileObject_iface;
        InterlockedIncrement(&p->ref);
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI path_AddRef(ICompositionPath *i) { return InterlockedIncrement(&path_from_iface(i)->ref); }
static ULONG WINAPI path_Release(ICompositionPath *i)
{
    struct comp_path *p = path_from_iface(i);
    ULONG ref = InterlockedDecrement(&p->ref);
    if (!ref)
    {
        if (p->source) IGeometrySource2D_Release(p->source);
        dcomp_module_unlock();
        free(p);
    }
    return ref;
}
static HRESULT WINAPI path_GetIids(ICompositionPath *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionPath, &IID_IGeometrySource2D }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI path_GetRuntimeClassName(ICompositionPath *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_CompositionPath, n); }
static HRESULT WINAPI path_GetTrustLevel(ICompositionPath *i, TrustLevel *t) { if (!t) return E_POINTER; *t = BaseTrust; return S_OK; }

static const ICompositionPathVtbl comp_path_vtbl = { path_QI, path_AddRef, path_Release, path_GetIids, path_GetRuntimeClassName, path_GetTrustLevel };

static HRESULT WINAPI path_src_QI(IGeometrySource2D *i, REFIID iid, void **o) { return path_QI(&path_from_src(i)->ICompositionPath_iface, iid, o); }
static ULONG WINAPI path_src_AddRef(IGeometrySource2D *i) { return path_AddRef(&path_from_src(i)->ICompositionPath_iface); }
static ULONG WINAPI path_src_Release(IGeometrySource2D *i) { return path_Release(&path_from_src(i)->ICompositionPath_iface); }
static HRESULT WINAPI path_src_GetIids(IGeometrySource2D *i, ULONG *c, IID **ids) { return path_GetIids(&path_from_src(i)->ICompositionPath_iface, c, ids); }
static HRESULT WINAPI path_src_GetRuntimeClassName(IGeometrySource2D *i, HSTRING *n) { return path_GetRuntimeClassName(&path_from_src(i)->ICompositionPath_iface, n); }
static HRESULT WINAPI path_src_GetTrustLevel(IGeometrySource2D *i, TrustLevel *t) { return path_GetTrustLevel(&path_from_src(i)->ICompositionPath_iface, t); }
static const IGeometrySource2DVtbl comp_path_src_vtbl = { path_src_QI, path_src_AddRef, path_src_Release, path_src_GetIids, path_src_GetRuntimeClassName, path_src_GetTrustLevel };

static HRESULT WINAPI path_agile_QI(IAgileObject *i, REFIID iid, void **o) { return path_QI(&path_from_agile(i)->ICompositionPath_iface, iid, o); }
static ULONG WINAPI path_agile_AddRef(IAgileObject *i) { return path_AddRef(&path_from_agile(i)->ICompositionPath_iface); }
static ULONG WINAPI path_agile_Release(IAgileObject *i) { return path_Release(&path_from_agile(i)->ICompositionPath_iface); }
static const IAgileObjectVtbl comp_path_agile_vtbl = { path_agile_QI, path_agile_AddRef, path_agile_Release };

HRESULT comp_path_create(IGeometrySource2D *source, ICompositionPath **out)
{
    struct comp_path *p;
    if (!out) return E_POINTER;
    p = calloc(1, sizeof(*p));
    if (!p) return E_OUTOFMEMORY;
    p->ICompositionPath_iface.lpVtbl = &comp_path_vtbl;
    p->IGeometrySource2D_iface.lpVtbl = &comp_path_src_vtbl;
    p->IAgileObject_iface.lpVtbl = &comp_path_agile_vtbl;
    p->ref = 1;
    if (source)
    {
        p->source = source;
        IGeometrySource2D_AddRef(source);
    }
    dcomp_module_lock();
    *out = &p->ICompositionPath_iface;
    return S_OK;
}

enum geom_kind { GEOM_RECT = 1, GEOM_ROUNDRECT, GEOM_ELLIPSE, GEOM_LINE, GEOM_PATH };

struct comp_geometry
{
    struct comp_object base;
    ICompositionGeometry ICompositionGeometry_iface;
    ICompositionRectangleGeometry ICompositionRectangleGeometry_iface;
    ICompositionRoundedRectangleGeometry ICompositionRoundedRectangleGeometry_iface;
    ICompositionEllipseGeometry ICompositionEllipseGeometry_iface;
    ICompositionLineGeometry ICompositionLineGeometry_iface;
    ICompositionPathGeometry ICompositionPathGeometry_iface;

    enum geom_kind kind;
    FLOAT trim_start, trim_end, trim_offset;
    Vector2 v1, v2, v3;
    ICompositionPath *path;
};

static inline struct comp_geometry *geom_from_base(ICompositionGeometry *i) { return CONTAINING_RECORD(i, struct comp_geometry, ICompositionGeometry_iface); }
static inline struct comp_geometry *geom_from_rect(ICompositionRectangleGeometry *i) { return CONTAINING_RECORD(i, struct comp_geometry, ICompositionRectangleGeometry_iface); }
static inline struct comp_geometry *geom_from_rrect(ICompositionRoundedRectangleGeometry *i) { return CONTAINING_RECORD(i, struct comp_geometry, ICompositionRoundedRectangleGeometry_iface); }
static inline struct comp_geometry *geom_from_ell(ICompositionEllipseGeometry *i) { return CONTAINING_RECORD(i, struct comp_geometry, ICompositionEllipseGeometry_iface); }
static inline struct comp_geometry *geom_from_line(ICompositionLineGeometry *i) { return CONTAINING_RECORD(i, struct comp_geometry, ICompositionLineGeometry_iface); }
static inline struct comp_geometry *geom_from_path(ICompositionPathGeometry *i) { return CONTAINING_RECORD(i, struct comp_geometry, ICompositionPathGeometry_iface); }

static HRESULT WINAPI geom_QI(ICompositionGeometry *i, REFIID iid, void **o) { return comp_object_qi(&geom_from_base(i)->base, iid, o); }
static ULONG WINAPI geom_AddRef(ICompositionGeometry *i) { return comp_object_addref(&geom_from_base(i)->base); }
static ULONG WINAPI geom_Release(ICompositionGeometry *i) { return comp_object_release(&geom_from_base(i)->base); }
static HRESULT WINAPI geom_GetIids(ICompositionGeometry *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionGeometry }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI geom_GetRuntimeClassName(ICompositionGeometry *i, HSTRING *n) { return comp_object_get_runtime_class_name(&geom_from_base(i)->base, n); }
static HRESULT WINAPI geom_GetTrustLevel(ICompositionGeometry *i, TrustLevel *t) { return comp_object_get_trust_level(&geom_from_base(i)->base, t); }
static HRESULT WINAPI geom_get_TrimEnd(ICompositionGeometry *i, FLOAT *v) { if (!v) return E_POINTER; *v = geom_from_base(i)->trim_end; return S_OK; }
static HRESULT WINAPI geom_put_TrimEnd(ICompositionGeometry *i, FLOAT v) { geom_from_base(i)->trim_end = v; return S_OK; }
static HRESULT WINAPI geom_get_TrimOffset(ICompositionGeometry *i, FLOAT *v) { if (!v) return E_POINTER; *v = geom_from_base(i)->trim_offset; return S_OK; }
static HRESULT WINAPI geom_put_TrimOffset(ICompositionGeometry *i, FLOAT v) { geom_from_base(i)->trim_offset = v; return S_OK; }
static HRESULT WINAPI geom_get_TrimStart(ICompositionGeometry *i, FLOAT *v) { if (!v) return E_POINTER; *v = geom_from_base(i)->trim_start; return S_OK; }
static HRESULT WINAPI geom_put_TrimStart(ICompositionGeometry *i, FLOAT v) { geom_from_base(i)->trim_start = v; return S_OK; }

static const ICompositionGeometryVtbl geom_vtbl =
{
    geom_QI, geom_AddRef, geom_Release, geom_GetIids, geom_GetRuntimeClassName, geom_GetTrustLevel,
    geom_get_TrimEnd, geom_put_TrimEnd, geom_get_TrimOffset, geom_put_TrimOffset, geom_get_TrimStart, geom_put_TrimStart,
};

static HRESULT WINAPI rectgeom_QI(ICompositionRectangleGeometry *i, REFIID iid, void **o) { return comp_object_qi(&geom_from_rect(i)->base, iid, o); }
static ULONG WINAPI rectgeom_AddRef(ICompositionRectangleGeometry *i) { return comp_object_addref(&geom_from_rect(i)->base); }
static ULONG WINAPI rectgeom_Release(ICompositionRectangleGeometry *i) { return comp_object_release(&geom_from_rect(i)->base); }
static HRESULT WINAPI rectgeom_GetIids(ICompositionRectangleGeometry *i, ULONG *c, IID **ids) { return geom_GetIids(&geom_from_rect(i)->ICompositionGeometry_iface, c, ids); }
static HRESULT WINAPI rectgeom_GetRuntimeClassName(ICompositionRectangleGeometry *i, HSTRING *n) { return comp_object_get_runtime_class_name(&geom_from_rect(i)->base, n); }
static HRESULT WINAPI rectgeom_GetTrustLevel(ICompositionRectangleGeometry *i, TrustLevel *t) { return comp_object_get_trust_level(&geom_from_rect(i)->base, t); }
static HRESULT WINAPI rectgeom_get_Offset(ICompositionRectangleGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_rect(i)->v1; return S_OK; }
static HRESULT WINAPI rectgeom_put_Offset(ICompositionRectangleGeometry *i, Vector2 v) { geom_from_rect(i)->v1 = v; return S_OK; }
static HRESULT WINAPI rectgeom_get_Size(ICompositionRectangleGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_rect(i)->v2; return S_OK; }
static HRESULT WINAPI rectgeom_put_Size(ICompositionRectangleGeometry *i, Vector2 v) { geom_from_rect(i)->v2 = v; return S_OK; }
static const ICompositionRectangleGeometryVtbl rectgeom_vtbl = { rectgeom_QI, rectgeom_AddRef, rectgeom_Release, rectgeom_GetIids, rectgeom_GetRuntimeClassName, rectgeom_GetTrustLevel, rectgeom_get_Offset, rectgeom_put_Offset, rectgeom_get_Size, rectgeom_put_Size };

static HRESULT WINAPI rrectgeom_QI(ICompositionRoundedRectangleGeometry *i, REFIID iid, void **o) { return comp_object_qi(&geom_from_rrect(i)->base, iid, o); }
static ULONG WINAPI rrectgeom_AddRef(ICompositionRoundedRectangleGeometry *i) { return comp_object_addref(&geom_from_rrect(i)->base); }
static ULONG WINAPI rrectgeom_Release(ICompositionRoundedRectangleGeometry *i) { return comp_object_release(&geom_from_rrect(i)->base); }
static HRESULT WINAPI rrectgeom_GetIids(ICompositionRoundedRectangleGeometry *i, ULONG *c, IID **ids) { return geom_GetIids(&geom_from_rrect(i)->ICompositionGeometry_iface, c, ids); }
static HRESULT WINAPI rrectgeom_GetRuntimeClassName(ICompositionRoundedRectangleGeometry *i, HSTRING *n) { return comp_object_get_runtime_class_name(&geom_from_rrect(i)->base, n); }
static HRESULT WINAPI rrectgeom_GetTrustLevel(ICompositionRoundedRectangleGeometry *i, TrustLevel *t) { return comp_object_get_trust_level(&geom_from_rrect(i)->base, t); }
static HRESULT WINAPI rrectgeom_get_CornerRadius(ICompositionRoundedRectangleGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_rrect(i)->v3; return S_OK; }
static HRESULT WINAPI rrectgeom_put_CornerRadius(ICompositionRoundedRectangleGeometry *i, Vector2 v) { geom_from_rrect(i)->v3 = v; return S_OK; }
static HRESULT WINAPI rrectgeom_get_Offset(ICompositionRoundedRectangleGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_rrect(i)->v1; return S_OK; }
static HRESULT WINAPI rrectgeom_put_Offset(ICompositionRoundedRectangleGeometry *i, Vector2 v) { geom_from_rrect(i)->v1 = v; return S_OK; }
static HRESULT WINAPI rrectgeom_get_Size(ICompositionRoundedRectangleGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_rrect(i)->v2; return S_OK; }
static HRESULT WINAPI rrectgeom_put_Size(ICompositionRoundedRectangleGeometry *i, Vector2 v) { geom_from_rrect(i)->v2 = v; return S_OK; }
static const ICompositionRoundedRectangleGeometryVtbl rrectgeom_vtbl = { rrectgeom_QI, rrectgeom_AddRef, rrectgeom_Release, rrectgeom_GetIids, rrectgeom_GetRuntimeClassName, rrectgeom_GetTrustLevel, rrectgeom_get_CornerRadius, rrectgeom_put_CornerRadius, rrectgeom_get_Offset, rrectgeom_put_Offset, rrectgeom_get_Size, rrectgeom_put_Size };

static HRESULT WINAPI ellgeom_QI(ICompositionEllipseGeometry *i, REFIID iid, void **o) { return comp_object_qi(&geom_from_ell(i)->base, iid, o); }
static ULONG WINAPI ellgeom_AddRef(ICompositionEllipseGeometry *i) { return comp_object_addref(&geom_from_ell(i)->base); }
static ULONG WINAPI ellgeom_Release(ICompositionEllipseGeometry *i) { return comp_object_release(&geom_from_ell(i)->base); }
static HRESULT WINAPI ellgeom_GetIids(ICompositionEllipseGeometry *i, ULONG *c, IID **ids) { return geom_GetIids(&geom_from_ell(i)->ICompositionGeometry_iface, c, ids); }
static HRESULT WINAPI ellgeom_GetRuntimeClassName(ICompositionEllipseGeometry *i, HSTRING *n) { return comp_object_get_runtime_class_name(&geom_from_ell(i)->base, n); }
static HRESULT WINAPI ellgeom_GetTrustLevel(ICompositionEllipseGeometry *i, TrustLevel *t) { return comp_object_get_trust_level(&geom_from_ell(i)->base, t); }
static HRESULT WINAPI ellgeom_get_Center(ICompositionEllipseGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_ell(i)->v1; return S_OK; }
static HRESULT WINAPI ellgeom_put_Center(ICompositionEllipseGeometry *i, Vector2 v) { geom_from_ell(i)->v1 = v; return S_OK; }
static HRESULT WINAPI ellgeom_get_Radius(ICompositionEllipseGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_ell(i)->v2; return S_OK; }
static HRESULT WINAPI ellgeom_put_Radius(ICompositionEllipseGeometry *i, Vector2 v) { geom_from_ell(i)->v2 = v; return S_OK; }
static const ICompositionEllipseGeometryVtbl ellgeom_vtbl = { ellgeom_QI, ellgeom_AddRef, ellgeom_Release, ellgeom_GetIids, ellgeom_GetRuntimeClassName, ellgeom_GetTrustLevel, ellgeom_get_Center, ellgeom_put_Center, ellgeom_get_Radius, ellgeom_put_Radius };

static HRESULT WINAPI linegeom_QI(ICompositionLineGeometry *i, REFIID iid, void **o) { return comp_object_qi(&geom_from_line(i)->base, iid, o); }
static ULONG WINAPI linegeom_AddRef(ICompositionLineGeometry *i) { return comp_object_addref(&geom_from_line(i)->base); }
static ULONG WINAPI linegeom_Release(ICompositionLineGeometry *i) { return comp_object_release(&geom_from_line(i)->base); }
static HRESULT WINAPI linegeom_GetIids(ICompositionLineGeometry *i, ULONG *c, IID **ids) { return geom_GetIids(&geom_from_line(i)->ICompositionGeometry_iface, c, ids); }
static HRESULT WINAPI linegeom_GetRuntimeClassName(ICompositionLineGeometry *i, HSTRING *n) { return comp_object_get_runtime_class_name(&geom_from_line(i)->base, n); }
static HRESULT WINAPI linegeom_GetTrustLevel(ICompositionLineGeometry *i, TrustLevel *t) { return comp_object_get_trust_level(&geom_from_line(i)->base, t); }
static HRESULT WINAPI linegeom_get_End(ICompositionLineGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_line(i)->v2; return S_OK; }
static HRESULT WINAPI linegeom_put_End(ICompositionLineGeometry *i, Vector2 v) { geom_from_line(i)->v2 = v; return S_OK; }
static HRESULT WINAPI linegeom_get_Start(ICompositionLineGeometry *i, Vector2 *v) { if (!v) return E_POINTER; *v = geom_from_line(i)->v1; return S_OK; }
static HRESULT WINAPI linegeom_put_Start(ICompositionLineGeometry *i, Vector2 v) { geom_from_line(i)->v1 = v; return S_OK; }
static const ICompositionLineGeometryVtbl linegeom_vtbl = { linegeom_QI, linegeom_AddRef, linegeom_Release, linegeom_GetIids, linegeom_GetRuntimeClassName, linegeom_GetTrustLevel, linegeom_get_End, linegeom_put_End, linegeom_get_Start, linegeom_put_Start };

static HRESULT WINAPI pathgeom_QI(ICompositionPathGeometry *i, REFIID iid, void **o) { return comp_object_qi(&geom_from_path(i)->base, iid, o); }
static ULONG WINAPI pathgeom_AddRef(ICompositionPathGeometry *i) { return comp_object_addref(&geom_from_path(i)->base); }
static ULONG WINAPI pathgeom_Release(ICompositionPathGeometry *i) { return comp_object_release(&geom_from_path(i)->base); }
static HRESULT WINAPI pathgeom_GetIids(ICompositionPathGeometry *i, ULONG *c, IID **ids) { return geom_GetIids(&geom_from_path(i)->ICompositionGeometry_iface, c, ids); }
static HRESULT WINAPI pathgeom_GetRuntimeClassName(ICompositionPathGeometry *i, HSTRING *n) { return comp_object_get_runtime_class_name(&geom_from_path(i)->base, n); }
static HRESULT WINAPI pathgeom_GetTrustLevel(ICompositionPathGeometry *i, TrustLevel *t) { return comp_object_get_trust_level(&geom_from_path(i)->base, t); }
static HRESULT WINAPI pathgeom_get_Path(ICompositionPathGeometry *i, ICompositionPath **v)
{
    struct comp_geometry *g = geom_from_path(i);
    if (!v) return E_POINTER;
    *v = g->path;
    if (*v) ICompositionPath_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI pathgeom_put_Path(ICompositionPathGeometry *i, ICompositionPath *v)
{
    struct comp_geometry *g = geom_from_path(i);
    if (g->path) ICompositionPath_Release(g->path);
    g->path = v;
    if (v) ICompositionPath_AddRef(v);
    return S_OK;
}
static const ICompositionPathGeometryVtbl pathgeom_vtbl = { pathgeom_QI, pathgeom_AddRef, pathgeom_Release, pathgeom_GetIids, pathgeom_GetRuntimeClassName, pathgeom_GetTrustLevel, pathgeom_get_Path, pathgeom_put_Path };

static HRESULT geom_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_geometry *g = CONTAINING_RECORD(obj, struct comp_geometry, base);
    if (IsEqualGUID(iid, &IID_ICompositionGeometry)) { *out = &g->ICompositionGeometry_iface; return S_OK; }
    if (g->kind == GEOM_RECT && IsEqualGUID(iid, &IID_ICompositionRectangleGeometry)) { *out = &g->ICompositionRectangleGeometry_iface; return S_OK; }
    if (g->kind == GEOM_ROUNDRECT && IsEqualGUID(iid, &IID_ICompositionRoundedRectangleGeometry)) { *out = &g->ICompositionRoundedRectangleGeometry_iface; return S_OK; }
    if (g->kind == GEOM_ELLIPSE && IsEqualGUID(iid, &IID_ICompositionEllipseGeometry)) { *out = &g->ICompositionEllipseGeometry_iface; return S_OK; }
    if (g->kind == GEOM_LINE && IsEqualGUID(iid, &IID_ICompositionLineGeometry)) { *out = &g->ICompositionLineGeometry_iface; return S_OK; }
    if (g->kind == GEOM_PATH && IsEqualGUID(iid, &IID_ICompositionPathGeometry)) { *out = &g->ICompositionPathGeometry_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void geom_destroy(struct comp_object *obj)
{
    struct comp_geometry *g = CONTAINING_RECORD(obj, struct comp_geometry, base);
    if (g->path) ICompositionPath_Release(g->path);
}

static struct comp_geometry *comp_geom_alloc(struct comp_compositor *compositor, enum geom_kind kind, const WCHAR *cls)
{
    struct comp_geometry *g = calloc(1, sizeof(*g));
    if (!g) return NULL;
    comp_object_init(&g->base, compositor, cls, geom_qi, NULL, geom_destroy);
    g->ICompositionGeometry_iface.lpVtbl = &geom_vtbl;
    g->ICompositionRectangleGeometry_iface.lpVtbl = &rectgeom_vtbl;
    g->ICompositionRoundedRectangleGeometry_iface.lpVtbl = &rrectgeom_vtbl;
    g->ICompositionEllipseGeometry_iface.lpVtbl = &ellgeom_vtbl;
    g->ICompositionLineGeometry_iface.lpVtbl = &linegeom_vtbl;
    g->ICompositionPathGeometry_iface.lpVtbl = &pathgeom_vtbl;
    g->kind = kind;
    g->trim_end = 1.0f;
    return g;
}

HRESULT comp_rectangle_geometry_create(struct comp_compositor *compositor, ICompositionRectangleGeometry **out)
{
    struct comp_geometry *g;
    if (!out) return E_POINTER;
    g = comp_geom_alloc(compositor, GEOM_RECT, RuntimeClass_Windows_UI_Composition_CompositionRectangleGeometry);
    if (!g) return E_OUTOFMEMORY;
    *out = &g->ICompositionRectangleGeometry_iface;
    return S_OK;
}

HRESULT comp_rounded_rectangle_geometry_create(struct comp_compositor *compositor, ICompositionRoundedRectangleGeometry **out)
{
    struct comp_geometry *g;
    if (!out) return E_POINTER;
    g = comp_geom_alloc(compositor, GEOM_ROUNDRECT, RuntimeClass_Windows_UI_Composition_CompositionRoundedRectangleGeometry);
    if (!g) return E_OUTOFMEMORY;
    *out = &g->ICompositionRoundedRectangleGeometry_iface;
    return S_OK;
}

HRESULT comp_ellipse_geometry_create(struct comp_compositor *compositor, ICompositionEllipseGeometry **out)
{
    struct comp_geometry *g;
    if (!out) return E_POINTER;
    g = comp_geom_alloc(compositor, GEOM_ELLIPSE, RuntimeClass_Windows_UI_Composition_CompositionEllipseGeometry);
    if (!g) return E_OUTOFMEMORY;
    *out = &g->ICompositionEllipseGeometry_iface;
    return S_OK;
}

HRESULT comp_line_geometry_create(struct comp_compositor *compositor, ICompositionLineGeometry **out)
{
    struct comp_geometry *g;
    if (!out) return E_POINTER;
    g = comp_geom_alloc(compositor, GEOM_LINE, RuntimeClass_Windows_UI_Composition_CompositionLineGeometry);
    if (!g) return E_OUTOFMEMORY;
    *out = &g->ICompositionLineGeometry_iface;
    return S_OK;
}

HRESULT comp_path_geometry_create(struct comp_compositor *compositor, ICompositionPath *path, ICompositionPathGeometry **out)
{
    struct comp_geometry *g;
    if (!out) return E_POINTER;
    g = comp_geom_alloc(compositor, GEOM_PATH, RuntimeClass_Windows_UI_Composition_CompositionPathGeometry);
    if (!g) return E_OUTOFMEMORY;
    if (path) { g->path = path; ICompositionPath_AddRef(path); }
    *out = &g->ICompositionPathGeometry_iface;
    return S_OK;
}

/* =========================================================================
 * Shapes, ShapeCollection, StrokeDashArray, ViewBox
 * ========================================================================= */

struct comp_shape_collection
{
    struct comp_object base;
    IVector_CompositionShape IVector_iface;
    IIterable_CompositionShape IIterable_iface;
    ICompositionShape **items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct comp_shape_collection *shcol_from_vec(IVector_CompositionShape *i) { return CONTAINING_RECORD(i, struct comp_shape_collection, IVector_iface); }
static inline struct comp_shape_collection *shcol_from_iter(IIterable_CompositionShape *i) { return CONTAINING_RECORD(i, struct comp_shape_collection, IIterable_iface); }

static HRESULT WINAPI shcol_QI(IVector_CompositionShape *i, REFIID iid, void **o) { return comp_object_qi(&shcol_from_vec(i)->base, iid, o); }
static ULONG WINAPI shcol_AddRef(IVector_CompositionShape *i) { return comp_object_addref(&shcol_from_vec(i)->base); }
static ULONG WINAPI shcol_Release(IVector_CompositionShape *i) { return comp_object_release(&shcol_from_vec(i)->base); }
static HRESULT WINAPI shcol_GetIids(IVector_CompositionShape *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IVector_CompositionShape, &IID_IIterable_CompositionShape }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI shcol_GetRuntimeClassName(IVector_CompositionShape *i, HSTRING *n) { return comp_object_get_runtime_class_name(&shcol_from_vec(i)->base, n); }
static HRESULT WINAPI shcol_GetTrustLevel(IVector_CompositionShape *i, TrustLevel *t) { return comp_object_get_trust_level(&shcol_from_vec(i)->base, t); }

static HRESULT WINAPI shcol_GetAt(IVector_CompositionShape *iface, UINT32 index, ICompositionShape **out)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    if (!out) return E_POINTER;
    EnterCriticalSection(&col->base.cs);
    if (index >= col->count) { LeaveCriticalSection(&col->base.cs); return E_BOUNDS; }
    *out = col->items[index];
    ICompositionShape_AddRef(*out);
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_get_Size(IVector_CompositionShape *iface, UINT32 *size)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    if (!size) return E_POINTER;
    *size = col->count;
    return S_OK;
}
static HRESULT WINAPI shcol_GetView(IVector_CompositionShape *iface, IVectorView_CompositionShape **view)
{
    if (!view) return E_POINTER;
    *view = NULL;
    return E_NOTIMPL;
}
static HRESULT WINAPI shcol_IndexOf(IVector_CompositionShape *iface, ICompositionShape *val, UINT32 *index, boolean *found)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    UINT32 i;
    if (!index || !found) return E_POINTER;
    *found = FALSE; *index = 0;
    EnterCriticalSection(&col->base.cs);
    for (i = 0; i < col->count; i++)
    {
        if (col->items[i] == val) { *index = i; *found = TRUE; break; }
    }
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_SetAt(IVector_CompositionShape *iface, UINT32 index, ICompositionShape *val)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    if (!val) return E_INVALIDARG;
    EnterCriticalSection(&col->base.cs);
    if (index >= col->count) { LeaveCriticalSection(&col->base.cs); return E_BOUNDS; }
    ICompositionShape_Release(col->items[index]);
    col->items[index] = val;
    ICompositionShape_AddRef(val);
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_InsertAt(IVector_CompositionShape *iface, UINT32 index, ICompositionShape *val)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    if (!val) return E_INVALIDARG;
    EnterCriticalSection(&col->base.cs);
    if (index > col->count) { LeaveCriticalSection(&col->base.cs); return E_BOUNDS; }
    if (col->count == col->capacity)
    {
        UINT32 new_cap = col->capacity ? col->capacity * 2 : 8;
        ICompositionShape **n = realloc(col->items, new_cap * sizeof(*n));
        if (!n) { LeaveCriticalSection(&col->base.cs); return E_OUTOFMEMORY; }
        col->items = n;
        col->capacity = new_cap;
    }
    if (index < col->count)
        memmove(&col->items[index + 1], &col->items[index], (col->count - index) * sizeof(*col->items));
    col->items[index] = val;
    ICompositionShape_AddRef(val);
    col->count++;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_RemoveAt(IVector_CompositionShape *iface, UINT32 index)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    EnterCriticalSection(&col->base.cs);
    if (index >= col->count) { LeaveCriticalSection(&col->base.cs); return E_BOUNDS; }
    ICompositionShape_Release(col->items[index]);
    if (index + 1 < col->count)
        memmove(&col->items[index], &col->items[index + 1], (col->count - index - 1) * sizeof(*col->items));
    col->count--;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_Append(IVector_CompositionShape *iface, ICompositionShape *val)
{
    return shcol_InsertAt(iface, shcol_from_vec(iface)->count, val);
}
static HRESULT WINAPI shcol_RemoveAtEnd(IVector_CompositionShape *iface)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    if (!col->count) return E_BOUNDS;
    return shcol_RemoveAt(iface, col->count - 1);
}
static HRESULT WINAPI shcol_Clear(IVector_CompositionShape *iface)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    UINT32 i;
    EnterCriticalSection(&col->base.cs);
    for (i = 0; i < col->count; i++) ICompositionShape_Release(col->items[i]);
    col->count = 0;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_GetMany(IVector_CompositionShape *iface, UINT32 start, UINT32 cap, ICompositionShape **items, UINT32 *actual)
{
    struct comp_shape_collection *col = shcol_from_vec(iface);
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    EnterCriticalSection(&col->base.cs);
    while (n < cap && start + n < col->count)
    {
        items[n] = col->items[start + n];
        ICompositionShape_AddRef(items[n]);
        n++;
    }
    *actual = n;
    LeaveCriticalSection(&col->base.cs);
    return S_OK;
}
static HRESULT WINAPI shcol_ReplaceAll(IVector_CompositionShape *iface, UINT32 count, ICompositionShape **items)
{
    UINT32 i;
    shcol_Clear(iface);
    for (i = 0; i < count; i++) shcol_Append(iface, items[i]);
    return S_OK;
}

static const IVector_CompositionShapeVtbl shcol_vtbl =
{
    shcol_QI, shcol_AddRef, shcol_Release, shcol_GetIids, shcol_GetRuntimeClassName, shcol_GetTrustLevel,
    shcol_GetAt, shcol_get_Size, shcol_GetView, shcol_IndexOf, shcol_SetAt, shcol_InsertAt,
    shcol_RemoveAt, shcol_Append, shcol_RemoveAtEnd, shcol_Clear, shcol_GetMany, shcol_ReplaceAll,
};

static HRESULT WINAPI shcol_iter_QI(IIterable_CompositionShape *i, REFIID iid, void **o) { return comp_object_qi(&shcol_from_iter(i)->base, iid, o); }
static ULONG WINAPI shcol_iter_AddRef(IIterable_CompositionShape *i) { return comp_object_addref(&shcol_from_iter(i)->base); }
static ULONG WINAPI shcol_iter_Release(IIterable_CompositionShape *i) { return comp_object_release(&shcol_from_iter(i)->base); }
static HRESULT WINAPI shcol_iter_GetIids(IIterable_CompositionShape *i, ULONG *c, IID **ids) { return shcol_GetIids(&shcol_from_iter(i)->IVector_iface, c, ids); }
static HRESULT WINAPI shcol_iter_GetRuntimeClassName(IIterable_CompositionShape *i, HSTRING *n) { return comp_object_get_runtime_class_name(&shcol_from_iter(i)->base, n); }
static HRESULT WINAPI shcol_iter_GetTrustLevel(IIterable_CompositionShape *i, TrustLevel *t) { return comp_object_get_trust_level(&shcol_from_iter(i)->base, t); }
static HRESULT WINAPI shcol_iter_First(IIterable_CompositionShape *i, IIterator_CompositionShape **out) { if (!out) return E_POINTER; *out = NULL; return E_NOTIMPL; }
static const IIterable_CompositionShapeVtbl shcol_iter_vtbl = { shcol_iter_QI, shcol_iter_AddRef, shcol_iter_Release, shcol_iter_GetIids, shcol_iter_GetRuntimeClassName, shcol_iter_GetTrustLevel, shcol_iter_First };

static HRESULT shcol_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_shape_collection *col = CONTAINING_RECORD(obj, struct comp_shape_collection, base);
    if (IsEqualGUID(iid, &IID_IVector_CompositionShape)) { *out = &col->IVector_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IIterable_CompositionShape)) { *out = &col->IIterable_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void shcol_destroy(struct comp_object *obj)
{
    struct comp_shape_collection *col = CONTAINING_RECORD(obj, struct comp_shape_collection, base);
    shcol_Clear(&col->IVector_iface);
    free(col->items);
}

static HRESULT comp_shape_collection_create(struct comp_compositor *compositor, IVector_CompositionShape **out)
{
    struct comp_shape_collection *col = calloc(1, sizeof(*col));
    if (!col) return E_OUTOFMEMORY;
    comp_object_init(&col->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionShapeCollection,
            shcol_qi, NULL, shcol_destroy);
    col->IVector_iface.lpVtbl = &shcol_vtbl;
    col->IIterable_iface.lpVtbl = &shcol_iter_vtbl;
    *out = &col->IVector_iface;
    return S_OK;
}

/* CompositionStrokeDashArray (IVector<FLOAT>) */
struct comp_dash_array
{
    struct comp_object base;
    IVector_FLOAT IVector_iface;
    FLOAT *items;
    UINT32 count, capacity;
};
static inline struct comp_dash_array *dash_from_vec(IVector_FLOAT *i) { return CONTAINING_RECORD(i, struct comp_dash_array, IVector_iface); }
static HRESULT WINAPI dash_QI(IVector_FLOAT *i, REFIID iid, void **o) { return comp_object_qi(&dash_from_vec(i)->base, iid, o); }
static ULONG WINAPI dash_AddRef(IVector_FLOAT *i) { return comp_object_addref(&dash_from_vec(i)->base); }
static ULONG WINAPI dash_Release(IVector_FLOAT *i) { return comp_object_release(&dash_from_vec(i)->base); }
static HRESULT WINAPI dash_GetIids(IVector_FLOAT *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IVector_FLOAT }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI dash_GetRuntimeClassName(IVector_FLOAT *i, HSTRING *n) { return comp_object_get_runtime_class_name(&dash_from_vec(i)->base, n); }
static HRESULT WINAPI dash_GetTrustLevel(IVector_FLOAT *i, TrustLevel *t) { return comp_object_get_trust_level(&dash_from_vec(i)->base, t); }
static HRESULT WINAPI dash_GetAt(IVector_FLOAT *i, UINT32 idx, FLOAT *v) { struct comp_dash_array *d = dash_from_vec(i); if (!v) return E_POINTER; if (idx >= d->count) return E_BOUNDS; *v = d->items[idx]; return S_OK; }
static HRESULT WINAPI dash_get_Size(IVector_FLOAT *i, UINT32 *s) { if (!s) return E_POINTER; *s = dash_from_vec(i)->count; return S_OK; }
static HRESULT WINAPI dash_GetView(IVector_FLOAT *i, IVectorView_FLOAT **v) { if (!v) return E_POINTER; *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI dash_IndexOf(IVector_FLOAT *i, FLOAT val, UINT32 *idx, boolean *found)
{
    struct comp_dash_array *d = dash_from_vec(i);
    UINT32 k;
    *found = FALSE; *idx = 0;
    for (k = 0; k < d->count; k++) if (d->items[k] == val) { *idx = k; *found = TRUE; break; }
    return S_OK;
}
static HRESULT WINAPI dash_SetAt(IVector_FLOAT *i, UINT32 idx, FLOAT v) { struct comp_dash_array *d = dash_from_vec(i); if (idx >= d->count) return E_BOUNDS; d->items[idx] = v; return S_OK; }
static HRESULT WINAPI dash_InsertAt(IVector_FLOAT *i, UINT32 idx, FLOAT v)
{
    struct comp_dash_array *d = dash_from_vec(i);
    if (idx > d->count) return E_BOUNDS;
    if (d->count == d->capacity)
    {
        UINT32 nc = d->capacity ? d->capacity * 2 : 8;
        FLOAT *n = realloc(d->items, nc * sizeof(*n));
        if (!n) return E_OUTOFMEMORY;
        d->items = n; d->capacity = nc;
    }
    if (idx < d->count) memmove(&d->items[idx + 1], &d->items[idx], (d->count - idx) * sizeof(FLOAT));
    d->items[idx] = v;
    d->count++;
    return S_OK;
}
static HRESULT WINAPI dash_RemoveAt(IVector_FLOAT *i, UINT32 idx)
{
    struct comp_dash_array *d = dash_from_vec(i);
    if (idx >= d->count) return E_BOUNDS;
    if (idx + 1 < d->count) memmove(&d->items[idx], &d->items[idx + 1], (d->count - idx - 1) * sizeof(FLOAT));
    d->count--;
    return S_OK;
}
static HRESULT WINAPI dash_Append(IVector_FLOAT *i, FLOAT v) { return dash_InsertAt(i, dash_from_vec(i)->count, v); }
static HRESULT WINAPI dash_RemoveAtEnd(IVector_FLOAT *i) { struct comp_dash_array *d = dash_from_vec(i); return d->count ? dash_RemoveAt(i, d->count - 1) : E_BOUNDS; }
static HRESULT WINAPI dash_Clear(IVector_FLOAT *i) { dash_from_vec(i)->count = 0; return S_OK; }
static HRESULT WINAPI dash_GetMany(IVector_FLOAT *i, UINT32 start, UINT32 cap, FLOAT *items, UINT32 *actual)
{
    struct comp_dash_array *d = dash_from_vec(i);
    UINT32 n = 0;
    while (n < cap && start + n < d->count) { items[n] = d->items[start + n]; n++; }
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI dash_ReplaceAll(IVector_FLOAT *i, UINT32 count, FLOAT *items)
{
    UINT32 k;
    dash_Clear(i);
    for (k = 0; k < count; k++) dash_Append(i, items[k]);
    return S_OK;
}
static const IVector_FLOATVtbl dash_vtbl = { dash_QI, dash_AddRef, dash_Release, dash_GetIids, dash_GetRuntimeClassName, dash_GetTrustLevel, dash_GetAt, dash_get_Size, dash_GetView, dash_IndexOf, dash_SetAt, dash_InsertAt, dash_RemoveAt, dash_Append, dash_RemoveAtEnd, dash_Clear, dash_GetMany, dash_ReplaceAll };

static HRESULT dash_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_dash_array *d = CONTAINING_RECORD(obj, struct comp_dash_array, base);
    if (IsEqualGUID(iid, &IID_IVector_FLOAT)) { *out = &d->IVector_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void dash_destroy(struct comp_object *obj) { free(CONTAINING_RECORD(obj, struct comp_dash_array, base)->items); }

static HRESULT comp_dash_array_create(struct comp_compositor *compositor, IVector_FLOAT **out)
{
    struct comp_dash_array *d = calloc(1, sizeof(*d));
    if (!d) return E_OUTOFMEMORY;
    comp_object_init(&d->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionStrokeDashArray,
            dash_qi, NULL, dash_destroy);
    d->IVector_iface.lpVtbl = &dash_vtbl;
    *out = &d->IVector_iface;
    return S_OK;
}

/* Shapes: SpriteShape & ContainerShape */
struct comp_shape
{
    struct comp_object base;
    ICompositionShape ICompositionShape_iface;
    ICompositionSpriteShape ICompositionSpriteShape_iface;
    ICompositionContainerShape ICompositionContainerShape_iface;
    BOOL is_container;

    Vector2 center_point, offset, scale;
    FLOAT rotation_angle;
    Matrix3x2 transform_matrix;

    ICompositionBrush *fill_brush;
    ICompositionGeometry *geometry;
    boolean is_stroke_non_scaling;
    ICompositionBrush *stroke_brush;
    IVector_FLOAT *stroke_dash_array;
    CompositionStrokeCap dash_cap, end_cap, start_cap;
    FLOAT dash_offset, miter_limit, stroke_thickness;
    CompositionStrokeLineJoin line_join;

    IVector_CompositionShape *children;
};

static inline struct comp_shape *shape_from_base(ICompositionShape *i) { return CONTAINING_RECORD(i, struct comp_shape, ICompositionShape_iface); }
static inline struct comp_shape *shape_from_sprite(ICompositionSpriteShape *i) { return CONTAINING_RECORD(i, struct comp_shape, ICompositionSpriteShape_iface); }
static inline struct comp_shape *shape_from_container(ICompositionContainerShape *i) { return CONTAINING_RECORD(i, struct comp_shape, ICompositionContainerShape_iface); }

static HRESULT WINAPI shape_QI(ICompositionShape *i, REFIID iid, void **o) { return comp_object_qi(&shape_from_base(i)->base, iid, o); }
static ULONG WINAPI shape_AddRef(ICompositionShape *i) { return comp_object_addref(&shape_from_base(i)->base); }
static ULONG WINAPI shape_Release(ICompositionShape *i) { return comp_object_release(&shape_from_base(i)->base); }
static HRESULT WINAPI shape_GetIids(ICompositionShape *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionShape }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI shape_GetRuntimeClassName(ICompositionShape *i, HSTRING *n) { return comp_object_get_runtime_class_name(&shape_from_base(i)->base, n); }
static HRESULT WINAPI shape_GetTrustLevel(ICompositionShape *i, TrustLevel *t) { return comp_object_get_trust_level(&shape_from_base(i)->base, t); }
static HRESULT WINAPI shape_get_CenterPoint(ICompositionShape *i, Vector2 *v) { *v = shape_from_base(i)->center_point; return S_OK; }
static HRESULT WINAPI shape_put_CenterPoint(ICompositionShape *i, Vector2 v) { shape_from_base(i)->center_point = v; return S_OK; }
static HRESULT WINAPI shape_get_Offset(ICompositionShape *i, Vector2 *v) { *v = shape_from_base(i)->offset; return S_OK; }
static HRESULT WINAPI shape_put_Offset(ICompositionShape *i, Vector2 v) { shape_from_base(i)->offset = v; return S_OK; }
static HRESULT WINAPI shape_get_RotationAngle(ICompositionShape *i, FLOAT *v) { *v = shape_from_base(i)->rotation_angle; return S_OK; }
static HRESULT WINAPI shape_put_RotationAngle(ICompositionShape *i, FLOAT v) { shape_from_base(i)->rotation_angle = v; return S_OK; }
static HRESULT WINAPI shape_get_RotationAngleInDegrees(ICompositionShape *i, FLOAT *v) { *v = shape_from_base(i)->rotation_angle * (FLOAT)(180.0 / M_PI); return S_OK; }
static HRESULT WINAPI shape_put_RotationAngleInDegrees(ICompositionShape *i, FLOAT v) { shape_from_base(i)->rotation_angle = v * (FLOAT)(M_PI / 180.0); return S_OK; }
static HRESULT WINAPI shape_get_Scale(ICompositionShape *i, Vector2 *v) { *v = shape_from_base(i)->scale; return S_OK; }
static HRESULT WINAPI shape_put_Scale(ICompositionShape *i, Vector2 v) { shape_from_base(i)->scale = v; return S_OK; }
static HRESULT WINAPI shape_get_TransformMatrix(ICompositionShape *i, Matrix3x2 *v) { *v = shape_from_base(i)->transform_matrix; return S_OK; }
static HRESULT WINAPI shape_put_TransformMatrix(ICompositionShape *i, Matrix3x2 v) { shape_from_base(i)->transform_matrix = v; return S_OK; }

static const ICompositionShapeVtbl shape_vtbl =
{
    shape_QI, shape_AddRef, shape_Release, shape_GetIids, shape_GetRuntimeClassName, shape_GetTrustLevel,
    shape_get_CenterPoint, shape_put_CenterPoint, shape_get_Offset, shape_put_Offset,
    shape_get_RotationAngle, shape_put_RotationAngle, shape_get_RotationAngleInDegrees, shape_put_RotationAngleInDegrees,
    shape_get_Scale, shape_put_Scale, shape_get_TransformMatrix, shape_put_TransformMatrix,
};

static HRESULT WINAPI sshape_QI(ICompositionSpriteShape *i, REFIID iid, void **o) { return comp_object_qi(&shape_from_sprite(i)->base, iid, o); }
static ULONG WINAPI sshape_AddRef(ICompositionSpriteShape *i) { return comp_object_addref(&shape_from_sprite(i)->base); }
static ULONG WINAPI sshape_Release(ICompositionSpriteShape *i) { return comp_object_release(&shape_from_sprite(i)->base); }
static HRESULT WINAPI sshape_GetIids(ICompositionSpriteShape *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionSpriteShape, &IID_ICompositionShape }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI sshape_GetRuntimeClassName(ICompositionSpriteShape *i, HSTRING *n) { return comp_object_get_runtime_class_name(&shape_from_sprite(i)->base, n); }
static HRESULT WINAPI sshape_GetTrustLevel(ICompositionSpriteShape *i, TrustLevel *t) { return comp_object_get_trust_level(&shape_from_sprite(i)->base, t); }
static HRESULT WINAPI sshape_get_FillBrush(ICompositionSpriteShape *i, ICompositionBrush **v) { struct comp_shape *s = shape_from_sprite(i); *v = s->fill_brush; if (*v) ICompositionBrush_AddRef(*v); return S_OK; }
static HRESULT WINAPI sshape_put_FillBrush(ICompositionSpriteShape *i, ICompositionBrush *v) { struct comp_shape *s = shape_from_sprite(i); if (s->fill_brush) ICompositionBrush_Release(s->fill_brush); s->fill_brush = v; if (v) ICompositionBrush_AddRef(v); return S_OK; }
static HRESULT WINAPI sshape_get_Geometry(ICompositionSpriteShape *i, ICompositionGeometry **v) { struct comp_shape *s = shape_from_sprite(i); *v = s->geometry; if (*v) ICompositionGeometry_AddRef(*v); return S_OK; }
static HRESULT WINAPI sshape_put_Geometry(ICompositionSpriteShape *i, ICompositionGeometry *v) { struct comp_shape *s = shape_from_sprite(i); if (s->geometry) ICompositionGeometry_Release(s->geometry); s->geometry = v; if (v) ICompositionGeometry_AddRef(v); return S_OK; }
static HRESULT WINAPI sshape_get_IsStrokeNonScaling(ICompositionSpriteShape *i, boolean *v) { *v = shape_from_sprite(i)->is_stroke_non_scaling; return S_OK; }
static HRESULT WINAPI sshape_put_IsStrokeNonScaling(ICompositionSpriteShape *i, boolean v) { shape_from_sprite(i)->is_stroke_non_scaling = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeBrush(ICompositionSpriteShape *i, ICompositionBrush **v) { struct comp_shape *s = shape_from_sprite(i); *v = s->stroke_brush; if (*v) ICompositionBrush_AddRef(*v); return S_OK; }
static HRESULT WINAPI sshape_put_StrokeBrush(ICompositionSpriteShape *i, ICompositionBrush *v) { struct comp_shape *s = shape_from_sprite(i); if (s->stroke_brush) ICompositionBrush_Release(s->stroke_brush); s->stroke_brush = v; if (v) ICompositionBrush_AddRef(v); return S_OK; }
static HRESULT WINAPI sshape_get_StrokeDashArray(ICompositionSpriteShape *i, IVector_FLOAT **v)
{
    struct comp_shape *s = shape_from_sprite(i);
    if (!s->stroke_dash_array) comp_dash_array_create(s->base.compositor, &s->stroke_dash_array);
    *v = s->stroke_dash_array;
    if (*v) IVector_FLOAT_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI sshape_get_StrokeDashCap(ICompositionSpriteShape *i, CompositionStrokeCap *v) { *v = shape_from_sprite(i)->dash_cap; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeDashCap(ICompositionSpriteShape *i, CompositionStrokeCap v) { shape_from_sprite(i)->dash_cap = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeDashOffset(ICompositionSpriteShape *i, FLOAT *v) { *v = shape_from_sprite(i)->dash_offset; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeDashOffset(ICompositionSpriteShape *i, FLOAT v) { shape_from_sprite(i)->dash_offset = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeEndCap(ICompositionSpriteShape *i, CompositionStrokeCap *v) { *v = shape_from_sprite(i)->end_cap; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeEndCap(ICompositionSpriteShape *i, CompositionStrokeCap v) { shape_from_sprite(i)->end_cap = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeLineJoin(ICompositionSpriteShape *i, CompositionStrokeLineJoin *v) { *v = shape_from_sprite(i)->line_join; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeLineJoin(ICompositionSpriteShape *i, CompositionStrokeLineJoin v) { shape_from_sprite(i)->line_join = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeMiterLimit(ICompositionSpriteShape *i, FLOAT *v) { *v = shape_from_sprite(i)->miter_limit; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeMiterLimit(ICompositionSpriteShape *i, FLOAT v) { shape_from_sprite(i)->miter_limit = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeStartCap(ICompositionSpriteShape *i, CompositionStrokeCap *v) { *v = shape_from_sprite(i)->start_cap; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeStartCap(ICompositionSpriteShape *i, CompositionStrokeCap v) { shape_from_sprite(i)->start_cap = v; return S_OK; }
static HRESULT WINAPI sshape_get_StrokeThickness(ICompositionSpriteShape *i, FLOAT *v) { *v = shape_from_sprite(i)->stroke_thickness; return S_OK; }
static HRESULT WINAPI sshape_put_StrokeThickness(ICompositionSpriteShape *i, FLOAT v) { shape_from_sprite(i)->stroke_thickness = v; return S_OK; }

static const ICompositionSpriteShapeVtbl sshape_vtbl =
{
    sshape_QI, sshape_AddRef, sshape_Release, sshape_GetIids, sshape_GetRuntimeClassName, sshape_GetTrustLevel,
    sshape_get_FillBrush, sshape_put_FillBrush, sshape_get_Geometry, sshape_put_Geometry,
    sshape_get_IsStrokeNonScaling, sshape_put_IsStrokeNonScaling, sshape_get_StrokeBrush, sshape_put_StrokeBrush,
    sshape_get_StrokeDashArray, sshape_get_StrokeDashCap, sshape_put_StrokeDashCap,
    sshape_get_StrokeDashOffset, sshape_put_StrokeDashOffset, sshape_get_StrokeEndCap, sshape_put_StrokeEndCap,
    sshape_get_StrokeLineJoin, sshape_put_StrokeLineJoin, sshape_get_StrokeMiterLimit, sshape_put_StrokeMiterLimit,
    sshape_get_StrokeStartCap, sshape_put_StrokeStartCap, sshape_get_StrokeThickness, sshape_put_StrokeThickness,
};

static HRESULT WINAPI cshape_QI(ICompositionContainerShape *i, REFIID iid, void **o) { return comp_object_qi(&shape_from_container(i)->base, iid, o); }
static ULONG WINAPI cshape_AddRef(ICompositionContainerShape *i) { return comp_object_addref(&shape_from_container(i)->base); }
static ULONG WINAPI cshape_Release(ICompositionContainerShape *i) { return comp_object_release(&shape_from_container(i)->base); }
static HRESULT WINAPI cshape_GetIids(ICompositionContainerShape *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionContainerShape, &IID_ICompositionShape }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI cshape_GetRuntimeClassName(ICompositionContainerShape *i, HSTRING *n) { return comp_object_get_runtime_class_name(&shape_from_container(i)->base, n); }
static HRESULT WINAPI cshape_GetTrustLevel(ICompositionContainerShape *i, TrustLevel *t) { return comp_object_get_trust_level(&shape_from_container(i)->base, t); }
static HRESULT WINAPI cshape_get_Shapes(ICompositionContainerShape *i, IVector_CompositionShape **v)
{
    struct comp_shape *s = shape_from_container(i);
    if (!s->children) comp_shape_collection_create(s->base.compositor, &s->children);
    *v = s->children;
    if (*v) IVector_CompositionShape_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static const ICompositionContainerShapeVtbl cshape_vtbl = { cshape_QI, cshape_AddRef, cshape_Release, cshape_GetIids, cshape_GetRuntimeClassName, cshape_GetTrustLevel, cshape_get_Shapes };

static HRESULT shape_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_shape *s = CONTAINING_RECORD(obj, struct comp_shape, base);
    if (IsEqualGUID(iid, &IID_ICompositionShape)) { *out = &s->ICompositionShape_iface; return S_OK; }
    if (!s->is_container && IsEqualGUID(iid, &IID_ICompositionSpriteShape)) { *out = &s->ICompositionSpriteShape_iface; return S_OK; }
    if (s->is_container && IsEqualGUID(iid, &IID_ICompositionContainerShape)) { *out = &s->ICompositionContainerShape_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void shape_destroy(struct comp_object *obj)
{
    struct comp_shape *s = CONTAINING_RECORD(obj, struct comp_shape, base);
    if (s->fill_brush) ICompositionBrush_Release(s->fill_brush);
    if (s->geometry) ICompositionGeometry_Release(s->geometry);
    if (s->stroke_brush) ICompositionBrush_Release(s->stroke_brush);
    if (s->stroke_dash_array) IVector_FLOAT_Release(s->stroke_dash_array);
    if (s->children) IVector_CompositionShape_Release(s->children);
}

HRESULT comp_sprite_shape_create(struct comp_compositor *compositor, ICompositionGeometry *geometry, ICompositionSpriteShape **out)
{
    struct comp_shape *s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionSpriteShape,
            shape_qi, NULL, shape_destroy);
    s->ICompositionShape_iface.lpVtbl = &shape_vtbl;
    s->ICompositionSpriteShape_iface.lpVtbl = &sshape_vtbl;
    s->ICompositionContainerShape_iface.lpVtbl = &cshape_vtbl;
    s->scale.X = 1.0f; s->scale.Y = 1.0f;
    s->transform_matrix.M11 = 1.0f; s->transform_matrix.M22 = 1.0f;
    s->miter_limit = 10.0f; s->stroke_thickness = 1.0f;
    if (geometry) { s->geometry = geometry; ICompositionGeometry_AddRef(geometry); }
    *out = &s->ICompositionSpriteShape_iface;
    return S_OK;
}

HRESULT comp_container_shape_create(struct comp_compositor *compositor, ICompositionContainerShape **out)
{
    struct comp_shape *s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionContainerShape,
            shape_qi, NULL, shape_destroy);
    s->ICompositionShape_iface.lpVtbl = &shape_vtbl;
    s->ICompositionSpriteShape_iface.lpVtbl = &sshape_vtbl;
    s->ICompositionContainerShape_iface.lpVtbl = &cshape_vtbl;
    s->is_container = TRUE;
    s->scale.X = 1.0f; s->scale.Y = 1.0f;
    s->transform_matrix.M11 = 1.0f; s->transform_matrix.M22 = 1.0f;
    *out = &s->ICompositionContainerShape_iface;
    return S_OK;
}

/* ViewBox */
struct comp_viewbox
{
    struct comp_object base;
    ICompositionViewBox ICompositionViewBox_iface;
    FLOAT halign, valign;
    Vector2 offset, size;
    CompositionStretch stretch;
};
static inline struct comp_viewbox *vb_from_iface(ICompositionViewBox *i) { return CONTAINING_RECORD(i, struct comp_viewbox, ICompositionViewBox_iface); }
static HRESULT WINAPI vb_QI(ICompositionViewBox *i, REFIID iid, void **o) { return comp_object_qi(&vb_from_iface(i)->base, iid, o); }
static ULONG WINAPI vb_AddRef(ICompositionViewBox *i) { return comp_object_addref(&vb_from_iface(i)->base); }
static ULONG WINAPI vb_Release(ICompositionViewBox *i) { return comp_object_release(&vb_from_iface(i)->base); }
static HRESULT WINAPI vb_GetIids(ICompositionViewBox *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionViewBox }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI vb_GetRuntimeClassName(ICompositionViewBox *i, HSTRING *n) { return comp_object_get_runtime_class_name(&vb_from_iface(i)->base, n); }
static HRESULT WINAPI vb_GetTrustLevel(ICompositionViewBox *i, TrustLevel *t) { return comp_object_get_trust_level(&vb_from_iface(i)->base, t); }
static HRESULT WINAPI vb_get_HAlign(ICompositionViewBox *i, FLOAT *v) { *v = vb_from_iface(i)->halign; return S_OK; }
static HRESULT WINAPI vb_put_HAlign(ICompositionViewBox *i, FLOAT v) { vb_from_iface(i)->halign = v; return S_OK; }
static HRESULT WINAPI vb_get_Offset(ICompositionViewBox *i, Vector2 *v) { *v = vb_from_iface(i)->offset; return S_OK; }
static HRESULT WINAPI vb_put_Offset(ICompositionViewBox *i, Vector2 v) { vb_from_iface(i)->offset = v; return S_OK; }
static HRESULT WINAPI vb_get_Size(ICompositionViewBox *i, Vector2 *v) { *v = vb_from_iface(i)->size; return S_OK; }
static HRESULT WINAPI vb_put_Size(ICompositionViewBox *i, Vector2 v) { vb_from_iface(i)->size = v; return S_OK; }
static HRESULT WINAPI vb_get_Stretch(ICompositionViewBox *i, CompositionStretch *v) { *v = vb_from_iface(i)->stretch; return S_OK; }
static HRESULT WINAPI vb_put_Stretch(ICompositionViewBox *i, CompositionStretch v) { vb_from_iface(i)->stretch = v; return S_OK; }
static HRESULT WINAPI vb_get_VAlign(ICompositionViewBox *i, FLOAT *v) { *v = vb_from_iface(i)->valign; return S_OK; }
static HRESULT WINAPI vb_put_VAlign(ICompositionViewBox *i, FLOAT v) { vb_from_iface(i)->valign = v; return S_OK; }
static const ICompositionViewBoxVtbl viewbox_vtbl = { vb_QI, vb_AddRef, vb_Release, vb_GetIids, vb_GetRuntimeClassName, vb_GetTrustLevel, vb_get_HAlign, vb_put_HAlign, vb_get_Offset, vb_put_Offset, vb_get_Size, vb_put_Size, vb_get_Stretch, vb_put_Stretch, vb_get_VAlign, vb_put_VAlign };

static HRESULT vb_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_viewbox *v = CONTAINING_RECORD(obj, struct comp_viewbox, base);
    if (IsEqualGUID(iid, &IID_ICompositionViewBox)) { *out = &v->ICompositionViewBox_iface; return S_OK; }
    return E_NOINTERFACE;
}

HRESULT comp_viewbox_create(struct comp_compositor *compositor, ICompositionViewBox **out)
{
    struct comp_viewbox *v = calloc(1, sizeof(*v));
    if (!v) return E_OUTOFMEMORY;
    comp_object_init(&v->base, compositor, RuntimeClass_Windows_UI_Composition_CompositionViewBox, vb_qi, NULL, NULL);
    v->ICompositionViewBox_iface.lpVtbl = &viewbox_vtbl;
    v->halign = 0.5f; v->valign = 0.5f; v->stretch = CompositionStretch_Uniform;
    *out = &v->ICompositionViewBox_iface;
    return S_OK;
}

/* =========================================================================
 * DropShadow & Lights
 * ========================================================================= */

struct comp_drop_shadow
{
    struct comp_object base;
    ICompositionShadow ICompositionShadow_iface;
    IDropShadow IDropShadow_iface;
    IDropShadow2 IDropShadow2_iface;

    FLOAT blur_radius, opacity;
    Color color;
    ICompositionBrush *mask;
    Vector3 offset;
    CompositionDropShadowSourcePolicy source_policy;
};

static inline struct comp_drop_shadow *ds_from_base(ICompositionShadow *i) { return CONTAINING_RECORD(i, struct comp_drop_shadow, ICompositionShadow_iface); }
static inline struct comp_drop_shadow *ds_from_iface(IDropShadow *i) { return CONTAINING_RECORD(i, struct comp_drop_shadow, IDropShadow_iface); }
static inline struct comp_drop_shadow *ds_from_iface2(IDropShadow2 *i) { return CONTAINING_RECORD(i, struct comp_drop_shadow, IDropShadow2_iface); }

static HRESULT WINAPI dsb_QI(ICompositionShadow *i, REFIID iid, void **o) { return comp_object_qi(&ds_from_base(i)->base, iid, o); }
static ULONG WINAPI dsb_AddRef(ICompositionShadow *i) { return comp_object_addref(&ds_from_base(i)->base); }
static ULONG WINAPI dsb_Release(ICompositionShadow *i) { return comp_object_release(&ds_from_base(i)->base); }
static HRESULT WINAPI dsb_GetIids(ICompositionShadow *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IDropShadow, &IID_IDropShadow2, &IID_ICompositionShadow }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI dsb_GetRuntimeClassName(ICompositionShadow *i, HSTRING *n) { return comp_object_get_runtime_class_name(&ds_from_base(i)->base, n); }
static HRESULT WINAPI dsb_GetTrustLevel(ICompositionShadow *i, TrustLevel *t) { return comp_object_get_trust_level(&ds_from_base(i)->base, t); }
static const ICompositionShadowVtbl comp_shadow_vtbl = { dsb_QI, dsb_AddRef, dsb_Release, dsb_GetIids, dsb_GetRuntimeClassName, dsb_GetTrustLevel };

static HRESULT WINAPI ds_QI(IDropShadow *i, REFIID iid, void **o) { return comp_object_qi(&ds_from_iface(i)->base, iid, o); }
static ULONG WINAPI ds_AddRef(IDropShadow *i) { return comp_object_addref(&ds_from_iface(i)->base); }
static ULONG WINAPI ds_Release(IDropShadow *i) { return comp_object_release(&ds_from_iface(i)->base); }
static HRESULT WINAPI ds_GetIids(IDropShadow *i, ULONG *c, IID **ids) { return dsb_GetIids(&ds_from_iface(i)->ICompositionShadow_iface, c, ids); }
static HRESULT WINAPI ds_GetRuntimeClassName(IDropShadow *i, HSTRING *n) { return comp_object_get_runtime_class_name(&ds_from_iface(i)->base, n); }
static HRESULT WINAPI ds_GetTrustLevel(IDropShadow *i, TrustLevel *t) { return comp_object_get_trust_level(&ds_from_iface(i)->base, t); }
static HRESULT WINAPI ds_get_BlurRadius(IDropShadow *i, FLOAT *v) { *v = ds_from_iface(i)->blur_radius; return S_OK; }
static HRESULT WINAPI ds_put_BlurRadius(IDropShadow *i, FLOAT v) { ds_from_iface(i)->blur_radius = v; return S_OK; }
static HRESULT WINAPI ds_get_Color(IDropShadow *i, Color *v) { *v = ds_from_iface(i)->color; return S_OK; }
static HRESULT WINAPI ds_put_Color(IDropShadow *i, Color v) { ds_from_iface(i)->color = v; return S_OK; }
static HRESULT WINAPI ds_get_Mask(IDropShadow *i, ICompositionBrush **v) { struct comp_drop_shadow *d = ds_from_iface(i); *v = d->mask; if (*v) ICompositionBrush_AddRef(*v); return S_OK; }
static HRESULT WINAPI ds_put_Mask(IDropShadow *i, ICompositionBrush *v) { struct comp_drop_shadow *d = ds_from_iface(i); if (d->mask) ICompositionBrush_Release(d->mask); d->mask = v; if (v) ICompositionBrush_AddRef(v); return S_OK; }
static HRESULT WINAPI ds_get_Offset(IDropShadow *i, Vector3 *v) { *v = ds_from_iface(i)->offset; return S_OK; }
static HRESULT WINAPI ds_put_Offset(IDropShadow *i, Vector3 v) { ds_from_iface(i)->offset = v; return S_OK; }
static HRESULT WINAPI ds_get_Opacity(IDropShadow *i, FLOAT *v) { *v = ds_from_iface(i)->opacity; return S_OK; }
static HRESULT WINAPI ds_put_Opacity(IDropShadow *i, FLOAT v) { ds_from_iface(i)->opacity = v; return S_OK; }
static const IDropShadowVtbl drop_shadow_vtbl = { ds_QI, ds_AddRef, ds_Release, ds_GetIids, ds_GetRuntimeClassName, ds_GetTrustLevel, ds_get_BlurRadius, ds_put_BlurRadius, ds_get_Color, ds_put_Color, ds_get_Mask, ds_put_Mask, ds_get_Offset, ds_put_Offset, ds_get_Opacity, ds_put_Opacity };

static HRESULT WINAPI ds2_QI(IDropShadow2 *i, REFIID iid, void **o) { return comp_object_qi(&ds_from_iface2(i)->base, iid, o); }
static ULONG WINAPI ds2_AddRef(IDropShadow2 *i) { return comp_object_addref(&ds_from_iface2(i)->base); }
static ULONG WINAPI ds2_Release(IDropShadow2 *i) { return comp_object_release(&ds_from_iface2(i)->base); }
static HRESULT WINAPI ds2_GetIids(IDropShadow2 *i, ULONG *c, IID **ids) { return dsb_GetIids(&ds_from_iface2(i)->ICompositionShadow_iface, c, ids); }
static HRESULT WINAPI ds2_GetRuntimeClassName(IDropShadow2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&ds_from_iface2(i)->base, n); }
static HRESULT WINAPI ds2_GetTrustLevel(IDropShadow2 *i, TrustLevel *t) { return comp_object_get_trust_level(&ds_from_iface2(i)->base, t); }
static HRESULT WINAPI ds2_get_SourcePolicy(IDropShadow2 *i, CompositionDropShadowSourcePolicy *v) { *v = ds_from_iface2(i)->source_policy; return S_OK; }
static HRESULT WINAPI ds2_put_SourcePolicy(IDropShadow2 *i, CompositionDropShadowSourcePolicy v) { ds_from_iface2(i)->source_policy = v; return S_OK; }
static const IDropShadow2Vtbl drop_shadow2_vtbl = { ds2_QI, ds2_AddRef, ds2_Release, ds2_GetIids, ds2_GetRuntimeClassName, ds2_GetTrustLevel, ds2_get_SourcePolicy, ds2_put_SourcePolicy };

static HRESULT ds_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_drop_shadow *d = CONTAINING_RECORD(obj, struct comp_drop_shadow, base);
    if (IsEqualGUID(iid, &IID_ICompositionShadow)) { *out = &d->ICompositionShadow_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IDropShadow)) { *out = &d->IDropShadow_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IDropShadow2)) { *out = &d->IDropShadow2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void ds_destroy(struct comp_object *obj)
{
    struct comp_drop_shadow *d = CONTAINING_RECORD(obj, struct comp_drop_shadow, base);
    if (d->mask) ICompositionBrush_Release(d->mask);
}

HRESULT comp_drop_shadow_create(struct comp_compositor *compositor, IDropShadow **out)
{
    struct comp_drop_shadow *d = calloc(1, sizeof(*d));
    if (!d) return E_OUTOFMEMORY;
    comp_object_init(&d->base, compositor, RuntimeClass_Windows_UI_Composition_DropShadow, ds_qi, NULL, ds_destroy);
    d->ICompositionShadow_iface.lpVtbl = &comp_shadow_vtbl;
    d->IDropShadow_iface.lpVtbl = &drop_shadow_vtbl;
    d->IDropShadow2_iface.lpVtbl = &drop_shadow2_vtbl;
    d->blur_radius = 9.0f;
    d->opacity = 1.0f;
    d->color.A = 255;
    *out = &d->IDropShadow_iface;
    return S_OK;
}

/* Lights: AmbientLight, DistantLight, PointLight, SpotLight */
enum light_kind { LIGHT_AMBIENT = 1, LIGHT_DISTANT, LIGHT_POINT, LIGHT_SPOT };

struct comp_light
{
    struct comp_object base;
    ICompositionLight ICompositionLight_iface;
    ICompositionLight2 ICompositionLight2_iface;
    ICompositionLight3 ICompositionLight3_iface;
    IAmbientLight IAmbientLight_iface;
    IAmbientLight2 IAmbientLight2_iface;
    IDistantLight IDistantLight_iface;
    IPointLight IPointLight_iface;
    ISpotLight ISpotLight_iface;
    ISpotLight2 ISpotLight2_iface;

    enum light_kind kind;
    IVisualUnorderedCollection *targets;
    IVisualUnorderedCollection *exclusions;
    boolean is_enabled;

    Color color, outer_color;
    FLOAT intensity, outer_intensity;
    FLOAT const_atten, linear_atten, quad_atten;
    FLOAT inner_angle, outer_angle;
    IVisual *coord_space;
    Vector3 direction, offset;
};

static inline struct comp_light *lgt_from_base(ICompositionLight *i) { return CONTAINING_RECORD(i, struct comp_light, ICompositionLight_iface); }
static inline struct comp_light *lgt_from_base2(ICompositionLight2 *i) { return CONTAINING_RECORD(i, struct comp_light, ICompositionLight2_iface); }
static inline struct comp_light *lgt_from_base3(ICompositionLight3 *i) { return CONTAINING_RECORD(i, struct comp_light, ICompositionLight3_iface); }
static inline struct comp_light *lgt_from_amb(IAmbientLight *i) { return CONTAINING_RECORD(i, struct comp_light, IAmbientLight_iface); }
static inline struct comp_light *lgt_from_amb2(IAmbientLight2 *i) { return CONTAINING_RECORD(i, struct comp_light, IAmbientLight2_iface); }
static inline struct comp_light *lgt_from_dist(IDistantLight *i) { return CONTAINING_RECORD(i, struct comp_light, IDistantLight_iface); }
static inline struct comp_light *lgt_from_pt(IPointLight *i) { return CONTAINING_RECORD(i, struct comp_light, IPointLight_iface); }
static inline struct comp_light *lgt_from_spot(ISpotLight *i) { return CONTAINING_RECORD(i, struct comp_light, ISpotLight_iface); }
static inline struct comp_light *lgt_from_spot2(ISpotLight2 *i) { return CONTAINING_RECORD(i, struct comp_light, ISpotLight2_iface); }

static HRESULT WINAPI lgt_QI(ICompositionLight *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_base(i)->base, iid, o); }
static ULONG WINAPI lgt_AddRef(ICompositionLight *i) { return comp_object_addref(&lgt_from_base(i)->base); }
static ULONG WINAPI lgt_Release(ICompositionLight *i) { return comp_object_release(&lgt_from_base(i)->base); }
static HRESULT WINAPI lgt_GetIids(ICompositionLight *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionLight, &IID_ICompositionLight2, &IID_ICompositionLight3 }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI lgt_GetRuntimeClassName(ICompositionLight *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_base(i)->base, n); }
static HRESULT WINAPI lgt_GetTrustLevel(ICompositionLight *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_base(i)->base, t); }
static HRESULT WINAPI lgt_get_Targets(ICompositionLight *i, IVisualUnorderedCollection **v)
{
    struct comp_light *l = lgt_from_base(i);
    if (!l->targets) comp_visual_unordered_collection_create(l->base.compositor, &l->targets);
    *v = l->targets;
    if (*v) IVisualUnorderedCollection_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static const ICompositionLightVtbl comp_light_vtbl = { lgt_QI, lgt_AddRef, lgt_Release, lgt_GetIids, lgt_GetRuntimeClassName, lgt_GetTrustLevel, lgt_get_Targets };

static HRESULT WINAPI lgt2_QI(ICompositionLight2 *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_base2(i)->base, iid, o); }
static ULONG WINAPI lgt2_AddRef(ICompositionLight2 *i) { return comp_object_addref(&lgt_from_base2(i)->base); }
static ULONG WINAPI lgt2_Release(ICompositionLight2 *i) { return comp_object_release(&lgt_from_base2(i)->base); }
static HRESULT WINAPI lgt2_GetIids(ICompositionLight2 *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_base2(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI lgt2_GetRuntimeClassName(ICompositionLight2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_base2(i)->base, n); }
static HRESULT WINAPI lgt2_GetTrustLevel(ICompositionLight2 *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_base2(i)->base, t); }
static HRESULT WINAPI lgt2_get_Exclusions(ICompositionLight2 *i, IVisualUnorderedCollection **v)
{
    struct comp_light *l = lgt_from_base2(i);
    if (!l->exclusions) comp_visual_unordered_collection_create(l->base.compositor, &l->exclusions);
    *v = l->exclusions;
    if (*v) IVisualUnorderedCollection_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static const ICompositionLight2Vtbl comp_light2_vtbl = { lgt2_QI, lgt2_AddRef, lgt2_Release, lgt2_GetIids, lgt2_GetRuntimeClassName, lgt2_GetTrustLevel, lgt2_get_Exclusions };

static HRESULT WINAPI lgt3_QI(ICompositionLight3 *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_base3(i)->base, iid, o); }
static ULONG WINAPI lgt3_AddRef(ICompositionLight3 *i) { return comp_object_addref(&lgt_from_base3(i)->base); }
static ULONG WINAPI lgt3_Release(ICompositionLight3 *i) { return comp_object_release(&lgt_from_base3(i)->base); }
static HRESULT WINAPI lgt3_GetIids(ICompositionLight3 *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_base3(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI lgt3_GetRuntimeClassName(ICompositionLight3 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_base3(i)->base, n); }
static HRESULT WINAPI lgt3_GetTrustLevel(ICompositionLight3 *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_base3(i)->base, t); }
static HRESULT WINAPI lgt3_get_IsEnabled(ICompositionLight3 *i, boolean *v) { *v = lgt_from_base3(i)->is_enabled; return S_OK; }
static HRESULT WINAPI lgt3_put_IsEnabled(ICompositionLight3 *i, boolean v) { lgt_from_base3(i)->is_enabled = v; return S_OK; }
static const ICompositionLight3Vtbl comp_light3_vtbl = { lgt3_QI, lgt3_AddRef, lgt3_Release, lgt3_GetIids, lgt3_GetRuntimeClassName, lgt3_GetTrustLevel, lgt3_get_IsEnabled, lgt3_put_IsEnabled };

/* AmbientLight */
static HRESULT WINAPI amb_QI(IAmbientLight *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_amb(i)->base, iid, o); }
static ULONG WINAPI amb_AddRef(IAmbientLight *i) { return comp_object_addref(&lgt_from_amb(i)->base); }
static ULONG WINAPI amb_Release(IAmbientLight *i) { return comp_object_release(&lgt_from_amb(i)->base); }
static HRESULT WINAPI amb_GetIids(IAmbientLight *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_amb(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI amb_GetRuntimeClassName(IAmbientLight *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_amb(i)->base, n); }
static HRESULT WINAPI amb_GetTrustLevel(IAmbientLight *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_amb(i)->base, t); }
static HRESULT WINAPI amb_get_Color(IAmbientLight *i, Color *v) { *v = lgt_from_amb(i)->color; return S_OK; }
static HRESULT WINAPI amb_put_Color(IAmbientLight *i, Color v) { lgt_from_amb(i)->color = v; return S_OK; }
static const IAmbientLightVtbl amb_vtbl = { amb_QI, amb_AddRef, amb_Release, amb_GetIids, amb_GetRuntimeClassName, amb_GetTrustLevel, amb_get_Color, amb_put_Color };

static HRESULT WINAPI amb2_QI(IAmbientLight2 *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_amb2(i)->base, iid, o); }
static ULONG WINAPI amb2_AddRef(IAmbientLight2 *i) { return comp_object_addref(&lgt_from_amb2(i)->base); }
static ULONG WINAPI amb2_Release(IAmbientLight2 *i) { return comp_object_release(&lgt_from_amb2(i)->base); }
static HRESULT WINAPI amb2_GetIids(IAmbientLight2 *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_amb2(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI amb2_GetRuntimeClassName(IAmbientLight2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_amb2(i)->base, n); }
static HRESULT WINAPI amb2_GetTrustLevel(IAmbientLight2 *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_amb2(i)->base, t); }
static HRESULT WINAPI amb2_get_Intensity(IAmbientLight2 *i, FLOAT *v) { *v = lgt_from_amb2(i)->intensity; return S_OK; }
static HRESULT WINAPI amb2_put_Intensity(IAmbientLight2 *i, FLOAT v) { lgt_from_amb2(i)->intensity = v; return S_OK; }
static const IAmbientLight2Vtbl amb2_vtbl = { amb2_QI, amb2_AddRef, amb2_Release, amb2_GetIids, amb2_GetRuntimeClassName, amb2_GetTrustLevel, amb2_get_Intensity, amb2_put_Intensity };

/* DistantLight */
static HRESULT WINAPI dist_QI(IDistantLight *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_dist(i)->base, iid, o); }
static ULONG WINAPI dist_AddRef(IDistantLight *i) { return comp_object_addref(&lgt_from_dist(i)->base); }
static ULONG WINAPI dist_Release(IDistantLight *i) { return comp_object_release(&lgt_from_dist(i)->base); }
static HRESULT WINAPI dist_GetIids(IDistantLight *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_dist(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI dist_GetRuntimeClassName(IDistantLight *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_dist(i)->base, n); }
static HRESULT WINAPI dist_GetTrustLevel(IDistantLight *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_dist(i)->base, t); }
static HRESULT WINAPI dist_get_Color(IDistantLight *i, Color *v) { *v = lgt_from_dist(i)->color; return S_OK; }
static HRESULT WINAPI dist_put_Color(IDistantLight *i, Color v) { lgt_from_dist(i)->color = v; return S_OK; }
static HRESULT WINAPI dist_get_CoordSpace(IDistantLight *i, IVisual **v) { struct comp_light *l = lgt_from_dist(i); *v = l->coord_space; if (*v) IVisual_AddRef(*v); return S_OK; }
static HRESULT WINAPI dist_put_CoordSpace(IDistantLight *i, IVisual *v) { struct comp_light *l = lgt_from_dist(i); if (l->coord_space) IVisual_Release(l->coord_space); l->coord_space = v; if (v) IVisual_AddRef(v); return S_OK; }
static HRESULT WINAPI dist_get_Direction(IDistantLight *i, Vector3 *v) { *v = lgt_from_dist(i)->direction; return S_OK; }
static HRESULT WINAPI dist_put_Direction(IDistantLight *i, Vector3 v) { lgt_from_dist(i)->direction = v; return S_OK; }
static const IDistantLightVtbl dist_vtbl = { dist_QI, dist_AddRef, dist_Release, dist_GetIids, dist_GetRuntimeClassName, dist_GetTrustLevel, dist_get_Color, dist_put_Color, dist_get_CoordSpace, dist_put_CoordSpace, dist_get_Direction, dist_put_Direction };

/* PointLight */
static HRESULT WINAPI pt_QI(IPointLight *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_pt(i)->base, iid, o); }
static ULONG WINAPI pt_AddRef(IPointLight *i) { return comp_object_addref(&lgt_from_pt(i)->base); }
static ULONG WINAPI pt_Release(IPointLight *i) { return comp_object_release(&lgt_from_pt(i)->base); }
static HRESULT WINAPI pt_GetIids(IPointLight *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_pt(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI pt_GetRuntimeClassName(IPointLight *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_pt(i)->base, n); }
static HRESULT WINAPI pt_GetTrustLevel(IPointLight *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_pt(i)->base, t); }
static HRESULT WINAPI pt_get_Color(IPointLight *i, Color *v) { *v = lgt_from_pt(i)->color; return S_OK; }
static HRESULT WINAPI pt_put_Color(IPointLight *i, Color v) { lgt_from_pt(i)->color = v; return S_OK; }
static HRESULT WINAPI pt_get_ConstAtten(IPointLight *i, FLOAT *v) { *v = lgt_from_pt(i)->const_atten; return S_OK; }
static HRESULT WINAPI pt_put_ConstAtten(IPointLight *i, FLOAT v) { lgt_from_pt(i)->const_atten = v; return S_OK; }
static HRESULT WINAPI pt_get_CoordSpace(IPointLight *i, IVisual **v) { struct comp_light *l = lgt_from_pt(i); *v = l->coord_space; if (*v) IVisual_AddRef(*v); return S_OK; }
static HRESULT WINAPI pt_put_CoordSpace(IPointLight *i, IVisual *v) { struct comp_light *l = lgt_from_pt(i); if (l->coord_space) IVisual_Release(l->coord_space); l->coord_space = v; if (v) IVisual_AddRef(v); return S_OK; }
static HRESULT WINAPI pt_get_LinearAtten(IPointLight *i, FLOAT *v) { *v = lgt_from_pt(i)->linear_atten; return S_OK; }
static HRESULT WINAPI pt_put_LinearAtten(IPointLight *i, FLOAT v) { lgt_from_pt(i)->linear_atten = v; return S_OK; }
static HRESULT WINAPI pt_get_Offset(IPointLight *i, Vector3 *v) { *v = lgt_from_pt(i)->offset; return S_OK; }
static HRESULT WINAPI pt_put_Offset(IPointLight *i, Vector3 v) { lgt_from_pt(i)->offset = v; return S_OK; }
static HRESULT WINAPI pt_get_QuadAtten(IPointLight *i, FLOAT *v) { *v = lgt_from_pt(i)->quad_atten; return S_OK; }
static HRESULT WINAPI pt_put_QuadAtten(IPointLight *i, FLOAT v) { lgt_from_pt(i)->quad_atten = v; return S_OK; }
static const IPointLightVtbl pt_vtbl = { pt_QI, pt_AddRef, pt_Release, pt_GetIids, pt_GetRuntimeClassName, pt_GetTrustLevel, pt_get_Color, pt_put_Color, pt_get_ConstAtten, pt_put_ConstAtten, pt_get_CoordSpace, pt_put_CoordSpace, pt_get_LinearAtten, pt_put_LinearAtten, pt_get_Offset, pt_put_Offset, pt_get_QuadAtten, pt_put_QuadAtten };

/* SpotLight */
static HRESULT WINAPI spot_QI(ISpotLight *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_spot(i)->base, iid, o); }
static ULONG WINAPI spot_AddRef(ISpotLight *i) { return comp_object_addref(&lgt_from_spot(i)->base); }
static ULONG WINAPI spot_Release(ISpotLight *i) { return comp_object_release(&lgt_from_spot(i)->base); }
static HRESULT WINAPI spot_GetIids(ISpotLight *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_spot(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI spot_GetRuntimeClassName(ISpotLight *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_spot(i)->base, n); }
static HRESULT WINAPI spot_GetTrustLevel(ISpotLight *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_spot(i)->base, t); }
static HRESULT WINAPI spot_get_ConstAtten(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->const_atten; return S_OK; }
static HRESULT WINAPI spot_put_ConstAtten(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->const_atten = v; return S_OK; }
static HRESULT WINAPI spot_get_CoordSpace(ISpotLight *i, IVisual **v) { struct comp_light *l = lgt_from_spot(i); *v = l->coord_space; if (*v) IVisual_AddRef(*v); return S_OK; }
static HRESULT WINAPI spot_put_CoordSpace(ISpotLight *i, IVisual *v) { struct comp_light *l = lgt_from_spot(i); if (l->coord_space) IVisual_Release(l->coord_space); l->coord_space = v; if (v) IVisual_AddRef(v); return S_OK; }
static HRESULT WINAPI spot_get_Direction(ISpotLight *i, Vector3 *v) { *v = lgt_from_spot(i)->direction; return S_OK; }
static HRESULT WINAPI spot_put_Direction(ISpotLight *i, Vector3 v) { lgt_from_spot(i)->direction = v; return S_OK; }
static HRESULT WINAPI spot_get_InnerConeAngle(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->inner_angle; return S_OK; }
static HRESULT WINAPI spot_put_InnerConeAngle(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->inner_angle = v; return S_OK; }
static HRESULT WINAPI spot_get_InnerConeAngleInDegrees(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->inner_angle * (FLOAT)(180.0 / M_PI); return S_OK; }
static HRESULT WINAPI spot_put_InnerConeAngleInDegrees(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->inner_angle = v * (FLOAT)(M_PI / 180.0); return S_OK; }
static HRESULT WINAPI spot_get_InnerConeColor(ISpotLight *i, Color *v) { *v = lgt_from_spot(i)->color; return S_OK; }
static HRESULT WINAPI spot_put_InnerConeColor(ISpotLight *i, Color v) { lgt_from_spot(i)->color = v; return S_OK; }
static HRESULT WINAPI spot_get_LinearAtten(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->linear_atten; return S_OK; }
static HRESULT WINAPI spot_put_LinearAtten(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->linear_atten = v; return S_OK; }
static HRESULT WINAPI spot_get_Offset(ISpotLight *i, Vector3 *v) { *v = lgt_from_spot(i)->offset; return S_OK; }
static HRESULT WINAPI spot_put_Offset(ISpotLight *i, Vector3 v) { lgt_from_spot(i)->offset = v; return S_OK; }
static HRESULT WINAPI spot_get_OuterConeAngle(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->outer_angle; return S_OK; }
static HRESULT WINAPI spot_put_OuterConeAngle(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->outer_angle = v; return S_OK; }
static HRESULT WINAPI spot_get_OuterConeAngleInDegrees(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->outer_angle * (FLOAT)(180.0 / M_PI); return S_OK; }
static HRESULT WINAPI spot_put_OuterConeAngleInDegrees(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->outer_angle = v * (FLOAT)(M_PI / 180.0); return S_OK; }
static HRESULT WINAPI spot_get_OuterConeColor(ISpotLight *i, Color *v) { *v = lgt_from_spot(i)->outer_color; return S_OK; }
static HRESULT WINAPI spot_put_OuterConeColor(ISpotLight *i, Color v) { lgt_from_spot(i)->outer_color = v; return S_OK; }
static HRESULT WINAPI spot_get_QuadAtten(ISpotLight *i, FLOAT *v) { *v = lgt_from_spot(i)->quad_atten; return S_OK; }
static HRESULT WINAPI spot_put_QuadAtten(ISpotLight *i, FLOAT v) { lgt_from_spot(i)->quad_atten = v; return S_OK; }
static const ISpotLightVtbl spot_vtbl =
{
    spot_QI, spot_AddRef, spot_Release, spot_GetIids, spot_GetRuntimeClassName, spot_GetTrustLevel,
    spot_get_ConstAtten, spot_put_ConstAtten, spot_get_CoordSpace, spot_put_CoordSpace,
    spot_get_Direction, spot_put_Direction, spot_get_InnerConeAngle, spot_put_InnerConeAngle,
    spot_get_InnerConeAngleInDegrees, spot_put_InnerConeAngleInDegrees, spot_get_InnerConeColor, spot_put_InnerConeColor,
    spot_get_LinearAtten, spot_put_LinearAtten, spot_get_Offset, spot_put_Offset,
    spot_get_OuterConeAngle, spot_put_OuterConeAngle, spot_get_OuterConeAngleInDegrees, spot_put_OuterConeAngleInDegrees,
    spot_get_OuterConeColor, spot_put_OuterConeColor, spot_get_QuadAtten, spot_put_QuadAtten,
};

static HRESULT WINAPI spot2_QI(ISpotLight2 *i, REFIID iid, void **o) { return comp_object_qi(&lgt_from_spot2(i)->base, iid, o); }
static ULONG WINAPI spot2_AddRef(ISpotLight2 *i) { return comp_object_addref(&lgt_from_spot2(i)->base); }
static ULONG WINAPI spot2_Release(ISpotLight2 *i) { return comp_object_release(&lgt_from_spot2(i)->base); }
static HRESULT WINAPI spot2_GetIids(ISpotLight2 *i, ULONG *c, IID **ids) { return lgt_GetIids(&lgt_from_spot2(i)->ICompositionLight_iface, c, ids); }
static HRESULT WINAPI spot2_GetRuntimeClassName(ISpotLight2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&lgt_from_spot2(i)->base, n); }
static HRESULT WINAPI spot2_GetTrustLevel(ISpotLight2 *i, TrustLevel *t) { return comp_object_get_trust_level(&lgt_from_spot2(i)->base, t); }
static HRESULT WINAPI spot2_get_InnerIntensity(ISpotLight2 *i, FLOAT *v) { *v = lgt_from_spot2(i)->intensity; return S_OK; }
static HRESULT WINAPI spot2_put_InnerIntensity(ISpotLight2 *i, FLOAT v) { lgt_from_spot2(i)->intensity = v; return S_OK; }
static HRESULT WINAPI spot2_get_OuterIntensity(ISpotLight2 *i, FLOAT *v) { *v = lgt_from_spot2(i)->outer_intensity; return S_OK; }
static HRESULT WINAPI spot2_put_OuterIntensity(ISpotLight2 *i, FLOAT v) { lgt_from_spot2(i)->outer_intensity = v; return S_OK; }
static const ISpotLight2Vtbl spot2_vtbl = { spot2_QI, spot2_AddRef, spot2_Release, spot2_GetIids, spot2_GetRuntimeClassName, spot2_GetTrustLevel, spot2_get_InnerIntensity, spot2_put_InnerIntensity, spot2_get_OuterIntensity, spot2_put_OuterIntensity };

static HRESULT light_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_light *l = CONTAINING_RECORD(obj, struct comp_light, base);
    if (IsEqualGUID(iid, &IID_ICompositionLight)) { *out = &l->ICompositionLight_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionLight2)) { *out = &l->ICompositionLight2_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionLight3)) { *out = &l->ICompositionLight3_iface; return S_OK; }
    if (l->kind == LIGHT_AMBIENT)
    {
        if (IsEqualGUID(iid, &IID_IAmbientLight)) { *out = &l->IAmbientLight_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_IAmbientLight2)) { *out = &l->IAmbientLight2_iface; return S_OK; }
    }
    else if (l->kind == LIGHT_DISTANT && IsEqualGUID(iid, &IID_IDistantLight)) { *out = &l->IDistantLight_iface; return S_OK; }
    else if (l->kind == LIGHT_POINT && IsEqualGUID(iid, &IID_IPointLight)) { *out = &l->IPointLight_iface; return S_OK; }
    else if (l->kind == LIGHT_SPOT)
    {
        if (IsEqualGUID(iid, &IID_ISpotLight)) { *out = &l->ISpotLight_iface; return S_OK; }
        if (IsEqualGUID(iid, &IID_ISpotLight2)) { *out = &l->ISpotLight2_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}

static void light_destroy(struct comp_object *obj)
{
    struct comp_light *l = CONTAINING_RECORD(obj, struct comp_light, base);
    if (l->targets) IVisualUnorderedCollection_Release(l->targets);
    if (l->exclusions) IVisualUnorderedCollection_Release(l->exclusions);
    if (l->coord_space) IVisual_Release(l->coord_space);
}

static struct comp_light *comp_light_alloc(struct comp_compositor *compositor, enum light_kind kind, const WCHAR *cls)
{
    struct comp_light *l = calloc(1, sizeof(*l));
    if (!l) return NULL;
    comp_object_init(&l->base, compositor, cls, light_qi, NULL, light_destroy);
    l->ICompositionLight_iface.lpVtbl = &comp_light_vtbl;
    l->ICompositionLight2_iface.lpVtbl = &comp_light2_vtbl;
    l->ICompositionLight3_iface.lpVtbl = &comp_light3_vtbl;
    l->IAmbientLight_iface.lpVtbl = &amb_vtbl;
    l->IAmbientLight2_iface.lpVtbl = &amb2_vtbl;
    l->IDistantLight_iface.lpVtbl = &dist_vtbl;
    l->IPointLight_iface.lpVtbl = &pt_vtbl;
    l->ISpotLight_iface.lpVtbl = &spot_vtbl;
    l->ISpotLight2_iface.lpVtbl = &spot2_vtbl;
    l->kind = kind;
    l->is_enabled = TRUE;
    l->color.A = l->color.R = l->color.G = l->color.B = 255;
    l->outer_color = l->color;
    l->intensity = 1.0f;
    l->outer_intensity = 1.0f;
    l->const_atten = 1.0f;
    l->direction.Z = -1.0f;
    l->outer_angle = (FLOAT)(M_PI / 2.0);
    return l;
}

HRESULT comp_ambient_light_create(struct comp_compositor *c, IAmbientLight **out)
{
    struct comp_light *l = comp_light_alloc(c, LIGHT_AMBIENT, RuntimeClass_Windows_UI_Composition_AmbientLight);
    if (!l) return E_OUTOFMEMORY;
    *out = &l->IAmbientLight_iface;
    return S_OK;
}
HRESULT comp_distant_light_create(struct comp_compositor *c, IDistantLight **out)
{
    struct comp_light *l = comp_light_alloc(c, LIGHT_DISTANT, RuntimeClass_Windows_UI_Composition_DistantLight);
    if (!l) return E_OUTOFMEMORY;
    *out = &l->IDistantLight_iface;
    return S_OK;
}
HRESULT comp_point_light_create(struct comp_compositor *c, IPointLight **out)
{
    struct comp_light *l = comp_light_alloc(c, LIGHT_POINT, RuntimeClass_Windows_UI_Composition_PointLight);
    if (!l) return E_OUTOFMEMORY;
    *out = &l->IPointLight_iface;
    return S_OK;
}
HRESULT comp_spot_light_create(struct comp_compositor *c, ISpotLight **out)
{
    struct comp_light *l = comp_light_alloc(c, LIGHT_SPOT, RuntimeClass_Windows_UI_Composition_SpotLight);
    if (!l) return E_OUTOFMEMORY;
    *out = &l->ISpotLight_iface;
    return S_OK;
}
