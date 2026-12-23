/*
 * Windows.UI.Composition.Interactions Implementation
 * (InteractionTracker, VisualInteractionSource, RestingValue, ConditionalValue)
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

/* =========================================================================
 * InteractionTrackerValuesChangedArgs
 * ========================================================================= */

struct tracker_values_args
{
    IInteractionTrackerValuesChangedArgs IArgs_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    Vector3 position;
    INT32 request_id;
    FLOAT scale;
};

static inline struct tracker_values_args *tva_from_i(IInteractionTrackerValuesChangedArgs *i)
{
    return CONTAINING_RECORD(i, struct tracker_values_args, IArgs_iface);
}
static inline struct tracker_values_args *tva_from_a(IAgileObject *i)
{
    return CONTAINING_RECORD(i, struct tracker_values_args, IAgileObject_iface);
}

static HRESULT WINAPI tva_QI(IInteractionTrackerValuesChangedArgs *i, REFIID iid, void **o)
{
    struct tracker_values_args *a = tva_from_i(i);
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IInteractionTrackerValuesChangedArgs))
    { *o = &a->IArgs_iface; InterlockedIncrement(&a->ref); return S_OK; }
    if (IsEqualGUID(iid, &IID_IAgileObject))
    { *o = &a->IAgileObject_iface; InterlockedIncrement(&a->ref); return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI tva_AddRef(IInteractionTrackerValuesChangedArgs *i) { return InterlockedIncrement(&tva_from_i(i)->ref); }
static ULONG WINAPI tva_Release(IInteractionTrackerValuesChangedArgs *i)
{
    struct tracker_values_args *a = tva_from_i(i);
    ULONG ref = InterlockedDecrement(&a->ref);
    if (!ref) { dcomp_module_unlock(); free(a); }
    return ref;
}
static HRESULT WINAPI tva_GetIids(IInteractionTrackerValuesChangedArgs *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IInteractionTrackerValuesChangedArgs }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI tva_GetRuntimeClassName(IInteractionTrackerValuesChangedArgs *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Interactions_InteractionTrackerValuesChangedArgs, n); }
static HRESULT WINAPI tva_GetTrustLevel(IInteractionTrackerValuesChangedArgs *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tva_get_Position(IInteractionTrackerValuesChangedArgs *i, Vector3 *v) { *v = tva_from_i(i)->position; return S_OK; }
static HRESULT WINAPI tva_get_RequestId(IInteractionTrackerValuesChangedArgs *i, INT32 *v) { *v = tva_from_i(i)->request_id; return S_OK; }
static HRESULT WINAPI tva_get_Scale(IInteractionTrackerValuesChangedArgs *i, FLOAT *v) { *v = tva_from_i(i)->scale; return S_OK; }
static const IInteractionTrackerValuesChangedArgsVtbl tva_vtbl = { tva_QI, tva_AddRef, tva_Release, tva_GetIids, tva_GetRuntimeClassName, tva_GetTrustLevel, tva_get_Position, tva_get_RequestId, tva_get_Scale };

static HRESULT WINAPI tva_a_QI(IAgileObject *i, REFIID iid, void **o) { return tva_QI(&tva_from_a(i)->IArgs_iface, iid, o); }
static ULONG WINAPI tva_a_AddRef(IAgileObject *i) { return tva_AddRef(&tva_from_a(i)->IArgs_iface); }
static ULONG WINAPI tva_a_Release(IAgileObject *i) { return tva_Release(&tva_from_a(i)->IArgs_iface); }
static const IAgileObjectVtbl tva_agile_vtbl = { tva_a_QI, tva_a_AddRef, tva_a_Release };

/* =========================================================================
 * CompositionInteractionSourceCollection
 * ========================================================================= */

struct isrc_entry { struct list entry; ICompositionInteractionSource *src; };

struct comp_isrc_collection
{
    struct comp_object base;
    ICompositionInteractionSourceCollection ICol_iface;
    struct list items;
    INT32 count;
};
static inline struct comp_isrc_collection *isc_from_i(ICompositionInteractionSourceCollection *i) { return CONTAINING_RECORD(i, struct comp_isrc_collection, ICol_iface); }
static HRESULT WINAPI isc_QI(ICompositionInteractionSourceCollection *i, REFIID iid, void **o) { return comp_object_qi(&isc_from_i(i)->base, iid, o); }
static ULONG WINAPI isc_AddRef(ICompositionInteractionSourceCollection *i) { return comp_object_addref(&isc_from_i(i)->base); }
static ULONG WINAPI isc_Release(ICompositionInteractionSourceCollection *i) { return comp_object_release(&isc_from_i(i)->base); }
static HRESULT WINAPI isc_GetIids(ICompositionInteractionSourceCollection *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionInteractionSourceCollection }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI isc_GetRuntimeClassName(ICompositionInteractionSourceCollection *i, HSTRING *n) { return comp_object_get_runtime_class_name(&isc_from_i(i)->base, n); }
static HRESULT WINAPI isc_GetTrustLevel(ICompositionInteractionSourceCollection *i, TrustLevel *t) { return comp_object_get_trust_level(&isc_from_i(i)->base, t); }
static HRESULT WINAPI isc_get_Count(ICompositionInteractionSourceCollection *i, INT32 *v) { *v = isc_from_i(i)->count; return S_OK; }
static HRESULT WINAPI isc_Add(ICompositionInteractionSourceCollection *i, ICompositionInteractionSource *val)
{
    struct comp_isrc_collection *c = isc_from_i(i);
    struct isrc_entry *cur, *e;
    if (!val) return E_INVALIDARG;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY(cur, &c->items, struct isrc_entry, entry)
        if (cur->src == val) { LeaveCriticalSection(&c->base.cs); return S_OK; }
    e = calloc(1, sizeof(*e));
    if (!e) { LeaveCriticalSection(&c->base.cs); return E_OUTOFMEMORY; }
    e->src = val; ICompositionInteractionSource_AddRef(val);
    list_add_tail(&c->items, &e->entry);
    c->count++;
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static HRESULT WINAPI isc_Remove(ICompositionInteractionSourceCollection *i, ICompositionInteractionSource *val)
{
    struct comp_isrc_collection *c = isc_from_i(i);
    struct isrc_entry *cur, *next;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->items, struct isrc_entry, entry)
    {
        if (cur->src == val) { list_remove(&cur->entry); c->count--; LeaveCriticalSection(&c->base.cs); ICompositionInteractionSource_Release(cur->src); free(cur); return S_OK; }
    }
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static HRESULT WINAPI isc_RemoveAll(ICompositionInteractionSourceCollection *i)
{
    struct comp_isrc_collection *c = isc_from_i(i);
    struct isrc_entry *cur, *next;
    EnterCriticalSection(&c->base.cs);
    LIST_FOR_EACH_ENTRY_SAFE(cur, next, &c->items, struct isrc_entry, entry)
    { list_remove(&cur->entry); ICompositionInteractionSource_Release(cur->src); free(cur); }
    c->count = 0;
    LeaveCriticalSection(&c->base.cs);
    return S_OK;
}
static const ICompositionInteractionSourceCollectionVtbl isc_vtbl = { isc_QI, isc_AddRef, isc_Release, isc_GetIids, isc_GetRuntimeClassName, isc_GetTrustLevel, isc_get_Count, isc_Add, isc_Remove, isc_RemoveAll };

static HRESULT isc_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_isrc_collection *c = CONTAINING_RECORD(obj, struct comp_isrc_collection, base);
    if (IsEqualGUID(iid, &IID_ICompositionInteractionSourceCollection)) { *out = &c->ICol_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void isc_destroy(struct comp_object *obj) { isc_RemoveAll(&CONTAINING_RECORD(obj, struct comp_isrc_collection, base)->ICol_iface); }

static HRESULT comp_isrc_collection_create(struct comp_compositor *c, ICompositionInteractionSourceCollection **out)
{
    struct comp_isrc_collection *col = calloc(1, sizeof(*col));
    if (!col) return E_OUTOFMEMORY;
    comp_object_init(&col->base, c, RuntimeClass_Windows_UI_Composition_Interactions_CompositionInteractionSourceCollection,
            isc_qi, NULL, isc_destroy);
    col->ICol_iface.lpVtbl = &isc_vtbl;
    list_init(&col->items);
    *out = &col->ICol_iface;
    return S_OK;
}

/* =========================================================================
 * InteractionTracker
 * ========================================================================= */

struct comp_interaction_tracker
{
    struct comp_object base;
    IInteractionTracker ITracker_iface;
    IInteractionTracker2 ITracker2_iface;
    IInteractionTracker4 ITracker4_iface;

    ICompositionInteractionSourceCollection *sources;
    IInteractionTrackerOwner *owner;
    Vector3 position, min_position, max_position, velocity;
    FLOAT scale, min_scale, max_scale, scale_velocity;
    IReference_Vector3 *pos_decay;
    IReference_FLOAT *scale_decay;
    INT32 next_request_id;
};

static inline struct comp_interaction_tracker *it_from_1(IInteractionTracker *i) { return CONTAINING_RECORD(i, struct comp_interaction_tracker, ITracker_iface); }
static inline struct comp_interaction_tracker *it_from_2(IInteractionTracker2 *i) { return CONTAINING_RECORD(i, struct comp_interaction_tracker, ITracker2_iface); }
static inline struct comp_interaction_tracker *it_from_4(IInteractionTracker4 *i) { return CONTAINING_RECORD(i, struct comp_interaction_tracker, ITracker4_iface); }

static FLOAT clamp_f(FLOAT v, FLOAT lo, FLOAT hi)
{
    if (lo > hi) return v;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void tracker_notify_values_changed(struct comp_interaction_tracker *t, INT32 req_id)
{
    IInteractionTrackerOwner *owner;
    struct tracker_values_args *args;

    EnterCriticalSection(&t->base.cs);
    owner = t->owner;
    if (owner) IInteractionTrackerOwner_AddRef(owner);
    LeaveCriticalSection(&t->base.cs);

    if (!owner) return;

    args = calloc(1, sizeof(*args));
    if (args)
    {
        args->IArgs_iface.lpVtbl = &tva_vtbl;
        args->IAgileObject_iface.lpVtbl = &tva_agile_vtbl;
        args->ref = 1;
        args->position = t->position;
        args->scale = t->scale;
        args->request_id = req_id;
        dcomp_module_lock();
        IInteractionTrackerOwner_ValuesChanged(owner, &t->ITracker_iface, &args->IArgs_iface);
        IInteractionTrackerValuesChangedArgs_Release(&args->IArgs_iface);
    }
    IInteractionTrackerOwner_Release(owner);
}

static HRESULT WINAPI it_QI(IInteractionTracker *i, REFIID iid, void **o) { return comp_object_qi(&it_from_1(i)->base, iid, o); }
static ULONG WINAPI it_AddRef(IInteractionTracker *i) { return comp_object_addref(&it_from_1(i)->base); }
static ULONG WINAPI it_Release(IInteractionTracker *i) { return comp_object_release(&it_from_1(i)->base); }
static HRESULT WINAPI it_GetIids(IInteractionTracker *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IInteractionTracker, &IID_IInteractionTracker2, &IID_IInteractionTracker4 }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI it_GetRuntimeClassName(IInteractionTracker *i, HSTRING *n) { return comp_object_get_runtime_class_name(&it_from_1(i)->base, n); }
static HRESULT WINAPI it_GetTrustLevel(IInteractionTracker *i, TrustLevel *t) { return comp_object_get_trust_level(&it_from_1(i)->base, t); }

static HRESULT WINAPI it_get_InteractionSources(IInteractionTracker *i, ICompositionInteractionSourceCollection **v)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    if (!v) return E_POINTER;
    EnterCriticalSection(&t->base.cs);
    if (!t->sources) comp_isrc_collection_create(t->base.compositor, &t->sources);
    *v = t->sources;
    if (*v) ICompositionInteractionSourceCollection_AddRef(*v);
    LeaveCriticalSection(&t->base.cs);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static HRESULT WINAPI it_get_IsPositionRoundingSuggested(IInteractionTracker *i, boolean *v) { *v = FALSE; return S_OK; }
static HRESULT WINAPI it_get_MaxPosition(IInteractionTracker *i, Vector3 *v) { *v = it_from_1(i)->max_position; return S_OK; }
static HRESULT WINAPI it_put_MaxPosition(IInteractionTracker *i, Vector3 v) { it_from_1(i)->max_position = v; return S_OK; }
static HRESULT WINAPI it_get_MaxScale(IInteractionTracker *i, FLOAT *v) { *v = it_from_1(i)->max_scale; return S_OK; }
static HRESULT WINAPI it_put_MaxScale(IInteractionTracker *i, FLOAT v) { it_from_1(i)->max_scale = v; return S_OK; }
static HRESULT WINAPI it_get_MinPosition(IInteractionTracker *i, Vector3 *v) { *v = it_from_1(i)->min_position; return S_OK; }
static HRESULT WINAPI it_put_MinPosition(IInteractionTracker *i, Vector3 v) { it_from_1(i)->min_position = v; return S_OK; }
static HRESULT WINAPI it_get_MinScale(IInteractionTracker *i, FLOAT *v) { *v = it_from_1(i)->min_scale; return S_OK; }
static HRESULT WINAPI it_put_MinScale(IInteractionTracker *i, FLOAT v) { it_from_1(i)->min_scale = v; return S_OK; }
static HRESULT WINAPI it_get_NaturalRestingPosition(IInteractionTracker *i, Vector3 *v) { *v = it_from_1(i)->position; return S_OK; }
static HRESULT WINAPI it_get_NaturalRestingScale(IInteractionTracker *i, FLOAT *v) { *v = it_from_1(i)->scale; return S_OK; }
static HRESULT WINAPI it_get_Owner(IInteractionTracker *i, IInteractionTrackerOwner **v) { struct comp_interaction_tracker *t = it_from_1(i); *v = t->owner; if (*v) IInteractionTrackerOwner_AddRef(*v); return S_OK; }
static HRESULT WINAPI it_get_Position(IInteractionTracker *i, Vector3 *v) { *v = it_from_1(i)->position; return S_OK; }
static HRESULT WINAPI it_get_PosDecay(IInteractionTracker *i, IReference_Vector3 **v) { struct comp_interaction_tracker *t = it_from_1(i); *v = t->pos_decay; if (*v) IReference_Vector3_AddRef(*v); return S_OK; }
static HRESULT WINAPI it_put_PosDecay(IInteractionTracker *i, IReference_Vector3 *v) { struct comp_interaction_tracker *t = it_from_1(i); if (t->pos_decay) IReference_Vector3_Release(t->pos_decay); t->pos_decay = v; if (v) IReference_Vector3_AddRef(v); return S_OK; }
static HRESULT WINAPI it_get_PosVel(IInteractionTracker *i, Vector3 *v) { *v = it_from_1(i)->velocity; return S_OK; }
static HRESULT WINAPI it_get_Scale(IInteractionTracker *i, FLOAT *v) { *v = it_from_1(i)->scale; return S_OK; }
static HRESULT WINAPI it_get_ScaleDecay(IInteractionTracker *i, IReference_FLOAT **v) { struct comp_interaction_tracker *t = it_from_1(i); *v = t->scale_decay; if (*v) IReference_FLOAT_AddRef(*v); return S_OK; }
static HRESULT WINAPI it_put_ScaleDecay(IInteractionTracker *i, IReference_FLOAT *v) { struct comp_interaction_tracker *t = it_from_1(i); if (t->scale_decay) IReference_FLOAT_Release(t->scale_decay); t->scale_decay = v; if (v) IReference_FLOAT_AddRef(v); return S_OK; }
static HRESULT WINAPI it_get_ScaleVel(IInteractionTracker *i, FLOAT *v) { *v = it_from_1(i)->scale_velocity; return S_OK; }
static HRESULT WINAPI it_AdjustPosX(IInteractionTracker *i, FLOAT adj, FLOAT thresh)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    if (t->position.X > thresh) t->position.X += adj;
    return S_OK;
}
static HRESULT WINAPI it_AdjustPosY(IInteractionTracker *i, FLOAT adj, FLOAT thresh)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    if (t->position.Y > thresh) t->position.Y += adj;
    return S_OK;
}
static HRESULT WINAPI it_ConfigPosXMod(IInteractionTracker *i, IIterable_InteractionTrackerInertiaModifier *m) { return S_OK; }
static HRESULT WINAPI it_ConfigPosYMod(IInteractionTracker *i, IIterable_InteractionTrackerInertiaModifier *m) { return S_OK; }
static HRESULT WINAPI it_ConfigScaleMod(IInteractionTracker *i, IIterable_InteractionTrackerInertiaModifier *m) { return S_OK; }

static HRESULT WINAPI it_TryUpdatePosition(IInteractionTracker *i, Vector3 val, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    INT32 id;
    EnterCriticalSection(&t->base.cs);
    t->position.X = clamp_f(val.X, t->min_position.X, t->max_position.X);
    t->position.Y = clamp_f(val.Y, t->min_position.Y, t->max_position.Y);
    t->position.Z = clamp_f(val.Z, t->min_position.Z, t->max_position.Z);
    id = ++t->next_request_id;
    LeaveCriticalSection(&t->base.cs);
    if (req_id) *req_id = id;
    tracker_notify_values_changed(t, id);
    return S_OK;
}

static HRESULT WINAPI it_TryUpdatePositionBy(IInteractionTracker *i, Vector3 amt, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    Vector3 target;
    target.X = t->position.X + amt.X;
    target.Y = t->position.Y + amt.Y;
    target.Z = t->position.Z + amt.Z;
    return it_TryUpdatePosition(i, target, req_id);
}

static HRESULT WINAPI it_TryUpdatePositionWithAnim(IInteractionTracker *i, ICompositionAnimation *anim, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    INT32 id = InterlockedIncrement((LONG *)&t->next_request_id);
    if (req_id) *req_id = id;
    return S_OK;
}

static HRESULT WINAPI it_TryUpdatePositionWithVel(IInteractionTracker *i, Vector3 vel, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    INT32 id = InterlockedIncrement((LONG *)&t->next_request_id);
    t->velocity = vel;
    if (req_id) *req_id = id;
    return S_OK;
}

static HRESULT WINAPI it_TryUpdateScale(IInteractionTracker *i, FLOAT val, Vector3 center, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    INT32 id;
    EnterCriticalSection(&t->base.cs);
    t->scale = clamp_f(val, t->min_scale, t->max_scale);
    id = ++t->next_request_id;
    LeaveCriticalSection(&t->base.cs);
    if (req_id) *req_id = id;
    tracker_notify_values_changed(t, id);
    return S_OK;
}

static HRESULT WINAPI it_TryUpdateScaleWithAnim(IInteractionTracker *i, ICompositionAnimation *anim, Vector3 center, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    INT32 id = InterlockedIncrement((LONG *)&t->next_request_id);
    if (req_id) *req_id = id;
    return S_OK;
}

static HRESULT WINAPI it_TryUpdateScaleWithVel(IInteractionTracker *i, FLOAT vel, Vector3 center, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_1(i);
    INT32 id = InterlockedIncrement((LONG *)&t->next_request_id);
    t->scale_velocity = vel;
    if (req_id) *req_id = id;
    return S_OK;
}

static const IInteractionTrackerVtbl tracker_vtbl =
{
    it_QI, it_AddRef, it_Release, it_GetIids, it_GetRuntimeClassName, it_GetTrustLevel,
    it_get_InteractionSources, it_get_IsPositionRoundingSuggested,
    it_get_MaxPosition, it_put_MaxPosition, it_get_MaxScale, it_put_MaxScale,
    it_get_MinPosition, it_put_MinPosition, it_get_MinScale, it_put_MinScale,
    it_get_NaturalRestingPosition, it_get_NaturalRestingScale, it_get_Owner,
    it_get_Position, it_get_PosDecay, it_put_PosDecay, it_get_PosVel,
    it_get_Scale, it_get_ScaleDecay, it_put_ScaleDecay, it_get_ScaleVel,
    it_AdjustPosX, it_AdjustPosY, it_ConfigPosXMod, it_ConfigPosYMod, it_ConfigScaleMod,
    it_TryUpdatePosition, it_TryUpdatePositionBy, it_TryUpdatePositionWithAnim, it_TryUpdatePositionWithVel,
    it_TryUpdateScale, it_TryUpdateScaleWithAnim, it_TryUpdateScaleWithVel,
};

static HRESULT WINAPI it2_QI(IInteractionTracker2 *i, REFIID iid, void **o) { return comp_object_qi(&it_from_2(i)->base, iid, o); }
static ULONG WINAPI it2_AddRef(IInteractionTracker2 *i) { return comp_object_addref(&it_from_2(i)->base); }
static ULONG WINAPI it2_Release(IInteractionTracker2 *i) { return comp_object_release(&it_from_2(i)->base); }
static HRESULT WINAPI it2_GetIids(IInteractionTracker2 *i, ULONG *c, IID **ids) { return it_GetIids(&it_from_2(i)->ITracker_iface, c, ids); }
static HRESULT WINAPI it2_GetRuntimeClassName(IInteractionTracker2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&it_from_2(i)->base, n); }
static HRESULT WINAPI it2_GetTrustLevel(IInteractionTracker2 *i, TrustLevel *t) { return comp_object_get_trust_level(&it_from_2(i)->base, t); }
static HRESULT WINAPI it2_ConfigCPX(IInteractionTracker2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static HRESULT WINAPI it2_ConfigCPY(IInteractionTracker2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static const IInteractionTracker2Vtbl tracker2_vtbl = { it2_QI, it2_AddRef, it2_Release, it2_GetIids, it2_GetRuntimeClassName, it2_GetTrustLevel, it2_ConfigCPX, it2_ConfigCPY };

static HRESULT WINAPI it4_QI(IInteractionTracker4 *i, REFIID iid, void **o) { return comp_object_qi(&it_from_4(i)->base, iid, o); }
static ULONG WINAPI it4_AddRef(IInteractionTracker4 *i) { return comp_object_addref(&it_from_4(i)->base); }
static ULONG WINAPI it4_Release(IInteractionTracker4 *i) { return comp_object_release(&it_from_4(i)->base); }
static HRESULT WINAPI it4_GetIids(IInteractionTracker4 *i, ULONG *c, IID **ids) { return it_GetIids(&it_from_4(i)->ITracker_iface, c, ids); }
static HRESULT WINAPI it4_GetRuntimeClassName(IInteractionTracker4 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&it_from_4(i)->base, n); }
static HRESULT WINAPI it4_GetTrustLevel(IInteractionTracker4 *i, TrustLevel *t) { return comp_object_get_trust_level(&it_from_4(i)->base, t); }
static HRESULT WINAPI it4_TryUpdatePosOpt(IInteractionTracker4 *i, Vector3 val, InteractionTrackerClampingOption opt, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_4(i);
    if (opt == InteractionTrackerClampingOption_Disabled)
    {
        INT32 id;
        EnterCriticalSection(&t->base.cs);
        t->position = val;
        id = ++t->next_request_id;
        LeaveCriticalSection(&t->base.cs);
        if (req_id) *req_id = id;
        tracker_notify_values_changed(t, id);
        return S_OK;
    }
    return it_TryUpdatePosition(&t->ITracker_iface, val, req_id);
}
static HRESULT WINAPI it4_TryUpdatePosByOpt(IInteractionTracker4 *i, Vector3 amt, InteractionTrackerClampingOption opt, INT32 *req_id)
{
    struct comp_interaction_tracker *t = it_from_4(i);
    Vector3 target;
    target.X = t->position.X + amt.X;
    target.Y = t->position.Y + amt.Y;
    target.Z = t->position.Z + amt.Z;
    return it4_TryUpdatePosOpt(i, target, opt, req_id);
}
static HRESULT WINAPI it4_get_IsInertiaFromImpulse(IInteractionTracker4 *i, boolean *v) { *v = FALSE; return S_OK; }
static const IInteractionTracker4Vtbl tracker4_vtbl = { it4_QI, it4_AddRef, it4_Release, it4_GetIids, it4_GetRuntimeClassName, it4_GetTrustLevel, it4_TryUpdatePosOpt, it4_TryUpdatePosByOpt, it4_get_IsInertiaFromImpulse };

static HRESULT tracker_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_interaction_tracker *t = CONTAINING_RECORD(obj, struct comp_interaction_tracker, base);
    if (IsEqualGUID(iid, &IID_IInteractionTracker)) { *out = &t->ITracker_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IInteractionTracker2)) { *out = &t->ITracker2_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IInteractionTracker4)) { *out = &t->ITracker4_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void tracker_destroy(struct comp_object *obj)
{
    struct comp_interaction_tracker *t = CONTAINING_RECORD(obj, struct comp_interaction_tracker, base);
    if (t->sources) ICompositionInteractionSourceCollection_Release(t->sources);
    if (t->owner) IInteractionTrackerOwner_Release(t->owner);
    if (t->pos_decay) IReference_Vector3_Release(t->pos_decay);
    if (t->scale_decay) IReference_FLOAT_Release(t->scale_decay);
}

static HRESULT comp_interaction_tracker_create(ICompositor *comp_iface, IInteractionTrackerOwner *owner,
        IInteractionTracker **out)
{
    struct comp_interaction_tracker *t;
    struct comp_compositor *c;

    if (!out) return E_POINTER;
    if (!comp_iface) return E_INVALIDARG;
    c = comp_compositor_from_iface(comp_iface);

    t = calloc(1, sizeof(*t));
    if (!t) return E_OUTOFMEMORY;
    comp_object_init(&t->base, c, RuntimeClass_Windows_UI_Composition_Interactions_InteractionTracker,
            tracker_qi, NULL, tracker_destroy);
    t->ITracker_iface.lpVtbl = &tracker_vtbl;
    t->ITracker2_iface.lpVtbl = &tracker2_vtbl;
    t->ITracker4_iface.lpVtbl = &tracker4_vtbl;
    t->scale = 1.0f;
    t->min_scale = 1.0f;
    t->max_scale = 1.0f;
    if (owner) { t->owner = owner; IInteractionTrackerOwner_AddRef(owner); }
    *out = &t->ITracker_iface;
    return S_OK;
}

/* =========================================================================
 * InteractionSourceConfiguration & VisualInteractionSource
 * ========================================================================= */

struct comp_isrc_config
{
    struct comp_object base;
    IInteractionSourceConfiguration IConfig_iface;
    InteractionSourceRedirectionMode pos_x, pos_y, scale;
};
static inline struct comp_isrc_config *iscfg_from_i(IInteractionSourceConfiguration *i) { return CONTAINING_RECORD(i, struct comp_isrc_config, IConfig_iface); }
static HRESULT WINAPI iscfg_QI(IInteractionSourceConfiguration *i, REFIID iid, void **o) { return comp_object_qi(&iscfg_from_i(i)->base, iid, o); }
static ULONG WINAPI iscfg_AddRef(IInteractionSourceConfiguration *i) { return comp_object_addref(&iscfg_from_i(i)->base); }
static ULONG WINAPI iscfg_Release(IInteractionSourceConfiguration *i) { return comp_object_release(&iscfg_from_i(i)->base); }
static HRESULT WINAPI iscfg_GetIids(IInteractionSourceConfiguration *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IInteractionSourceConfiguration }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI iscfg_GetRuntimeClassName(IInteractionSourceConfiguration *i, HSTRING *n) { return comp_object_get_runtime_class_name(&iscfg_from_i(i)->base, n); }
static HRESULT WINAPI iscfg_GetTrustLevel(IInteractionSourceConfiguration *i, TrustLevel *t) { return comp_object_get_trust_level(&iscfg_from_i(i)->base, t); }
static HRESULT WINAPI iscfg_get_PX(IInteractionSourceConfiguration *i, InteractionSourceRedirectionMode *v) { *v = iscfg_from_i(i)->pos_x; return S_OK; }
static HRESULT WINAPI iscfg_put_PX(IInteractionSourceConfiguration *i, InteractionSourceRedirectionMode v) { iscfg_from_i(i)->pos_x = v; return S_OK; }
static HRESULT WINAPI iscfg_get_PY(IInteractionSourceConfiguration *i, InteractionSourceRedirectionMode *v) { *v = iscfg_from_i(i)->pos_y; return S_OK; }
static HRESULT WINAPI iscfg_put_PY(IInteractionSourceConfiguration *i, InteractionSourceRedirectionMode v) { iscfg_from_i(i)->pos_y = v; return S_OK; }
static HRESULT WINAPI iscfg_get_Sc(IInteractionSourceConfiguration *i, InteractionSourceRedirectionMode *v) { *v = iscfg_from_i(i)->scale; return S_OK; }
static HRESULT WINAPI iscfg_put_Sc(IInteractionSourceConfiguration *i, InteractionSourceRedirectionMode v) { iscfg_from_i(i)->scale = v; return S_OK; }
static const IInteractionSourceConfigurationVtbl iscfg_vtbl = { iscfg_QI, iscfg_AddRef, iscfg_Release, iscfg_GetIids, iscfg_GetRuntimeClassName, iscfg_GetTrustLevel, iscfg_get_PX, iscfg_put_PX, iscfg_get_PY, iscfg_put_PY, iscfg_get_Sc, iscfg_put_Sc };

static HRESULT iscfg_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_isrc_config *c = CONTAINING_RECORD(obj, struct comp_isrc_config, base);
    if (IsEqualGUID(iid, &IID_IInteractionSourceConfiguration)) { *out = &c->IConfig_iface; return S_OK; }
    return E_NOINTERFACE;
}

static HRESULT comp_isrc_config_create(struct comp_compositor *c, IInteractionSourceConfiguration **out)
{
    struct comp_isrc_config *cfg = calloc(1, sizeof(*cfg));
    if (!cfg) return E_OUTOFMEMORY;
    comp_object_init(&cfg->base, c, RuntimeClass_Windows_UI_Composition_Interactions_InteractionSourceConfiguration, iscfg_qi, NULL, NULL);
    cfg->IConfig_iface.lpVtbl = &iscfg_vtbl;
    *out = &cfg->IConfig_iface;
    return S_OK;
}

struct comp_visual_interaction_source
{
    struct comp_object base;
    IVisualInteractionSource ISrc_iface;
    IVisualInteractionSource2 ISrc2_iface;
    IVisualInteractionSource3 ISrc3_iface;
    ICompositionInteractionSource ICompSrc_iface;

    IVisual *source;
    boolean rails_x, rails_y;
    VisualInteractionSourceRedirectionMode redir_mode;
    InteractionChainingMode chain_x, chain_y, chain_scale;
    InteractionSourceMode mode_x, mode_y, mode_scale;
    IInteractionSourceConfiguration *wheel_config;
};

static inline struct comp_visual_interaction_source *visrc_from_1(IVisualInteractionSource *i) { return CONTAINING_RECORD(i, struct comp_visual_interaction_source, ISrc_iface); }
static inline struct comp_visual_interaction_source *visrc_from_2(IVisualInteractionSource2 *i) { return CONTAINING_RECORD(i, struct comp_visual_interaction_source, ISrc2_iface); }
static inline struct comp_visual_interaction_source *visrc_from_3(IVisualInteractionSource3 *i) { return CONTAINING_RECORD(i, struct comp_visual_interaction_source, ISrc3_iface); }
static inline struct comp_visual_interaction_source *visrc_from_cs(ICompositionInteractionSource *i) { return CONTAINING_RECORD(i, struct comp_visual_interaction_source, ICompSrc_iface); }

static HRESULT WINAPI visrc_QI(IVisualInteractionSource *i, REFIID iid, void **o) { return comp_object_qi(&visrc_from_1(i)->base, iid, o); }
static ULONG WINAPI visrc_AddRef(IVisualInteractionSource *i) { return comp_object_addref(&visrc_from_1(i)->base); }
static ULONG WINAPI visrc_Release(IVisualInteractionSource *i) { return comp_object_release(&visrc_from_1(i)->base); }
static HRESULT WINAPI visrc_GetIids(IVisualInteractionSource *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IVisualInteractionSource, &IID_IVisualInteractionSource2, &IID_IVisualInteractionSource3, &IID_ICompositionInteractionSource }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI visrc_GetRuntimeClassName(IVisualInteractionSource *i, HSTRING *n) { return comp_object_get_runtime_class_name(&visrc_from_1(i)->base, n); }
static HRESULT WINAPI visrc_GetTrustLevel(IVisualInteractionSource *i, TrustLevel *t) { return comp_object_get_trust_level(&visrc_from_1(i)->base, t); }
static HRESULT WINAPI visrc_get_RX(IVisualInteractionSource *i, boolean *v) { *v = visrc_from_1(i)->rails_x; return S_OK; }
static HRESULT WINAPI visrc_put_RX(IVisualInteractionSource *i, boolean v) { visrc_from_1(i)->rails_x = v; return S_OK; }
static HRESULT WINAPI visrc_get_RY(IVisualInteractionSource *i, boolean *v) { *v = visrc_from_1(i)->rails_y; return S_OK; }
static HRESULT WINAPI visrc_put_RY(IVisualInteractionSource *i, boolean v) { visrc_from_1(i)->rails_y = v; return S_OK; }
static HRESULT WINAPI visrc_get_Redir(IVisualInteractionSource *i, VisualInteractionSourceRedirectionMode *v) { *v = visrc_from_1(i)->redir_mode; return S_OK; }
static HRESULT WINAPI visrc_put_Redir(IVisualInteractionSource *i, VisualInteractionSourceRedirectionMode v) { visrc_from_1(i)->redir_mode = v; return S_OK; }
static HRESULT WINAPI visrc_get_CX(IVisualInteractionSource *i, InteractionChainingMode *v) { *v = visrc_from_1(i)->chain_x; return S_OK; }
static HRESULT WINAPI visrc_put_CX(IVisualInteractionSource *i, InteractionChainingMode v) { visrc_from_1(i)->chain_x = v; return S_OK; }
static HRESULT WINAPI visrc_get_MX(IVisualInteractionSource *i, InteractionSourceMode *v) { *v = visrc_from_1(i)->mode_x; return S_OK; }
static HRESULT WINAPI visrc_put_MX(IVisualInteractionSource *i, InteractionSourceMode v) { visrc_from_1(i)->mode_x = v; return S_OK; }
static HRESULT WINAPI visrc_get_CY(IVisualInteractionSource *i, InteractionChainingMode *v) { *v = visrc_from_1(i)->chain_y; return S_OK; }
static HRESULT WINAPI visrc_put_CY(IVisualInteractionSource *i, InteractionChainingMode v) { visrc_from_1(i)->chain_y = v; return S_OK; }
static HRESULT WINAPI visrc_get_MY(IVisualInteractionSource *i, InteractionSourceMode *v) { *v = visrc_from_1(i)->mode_y; return S_OK; }
static HRESULT WINAPI visrc_put_MY(IVisualInteractionSource *i, InteractionSourceMode v) { visrc_from_1(i)->mode_y = v; return S_OK; }
static HRESULT WINAPI visrc_get_CS(IVisualInteractionSource *i, InteractionChainingMode *v) { *v = visrc_from_1(i)->chain_scale; return S_OK; }
static HRESULT WINAPI visrc_put_CS(IVisualInteractionSource *i, InteractionChainingMode v) { visrc_from_1(i)->chain_scale = v; return S_OK; }
static HRESULT WINAPI visrc_get_MS(IVisualInteractionSource *i, InteractionSourceMode *v) { *v = visrc_from_1(i)->mode_scale; return S_OK; }
static HRESULT WINAPI visrc_put_MS(IVisualInteractionSource *i, InteractionSourceMode v) { visrc_from_1(i)->mode_scale = v; return S_OK; }
static HRESULT WINAPI visrc_get_Source(IVisualInteractionSource *i, IVisual **v) { struct comp_visual_interaction_source *s = visrc_from_1(i); *v = s->source; if (*v) IVisual_AddRef(*v); return S_OK; }
static HRESULT WINAPI visrc_TryRedirect(IVisualInteractionSource *i, IPointerPoint *pt) { return S_OK; }

static const IVisualInteractionSourceVtbl visrc_vtbl =
{
    visrc_QI, visrc_AddRef, visrc_Release, visrc_GetIids, visrc_GetRuntimeClassName, visrc_GetTrustLevel,
    visrc_get_RX, visrc_put_RX, visrc_get_RY, visrc_put_RY, visrc_get_Redir, visrc_put_Redir,
    visrc_get_CX, visrc_put_CX, visrc_get_MX, visrc_put_MX, visrc_get_CY, visrc_put_CY,
    visrc_get_MY, visrc_put_MY, visrc_get_CS, visrc_put_CS, visrc_get_MS, visrc_put_MS,
    visrc_get_Source, visrc_TryRedirect,
};

static HRESULT WINAPI visrc2_QI(IVisualInteractionSource2 *i, REFIID iid, void **o) { return comp_object_qi(&visrc_from_2(i)->base, iid, o); }
static ULONG WINAPI visrc2_AddRef(IVisualInteractionSource2 *i) { return comp_object_addref(&visrc_from_2(i)->base); }
static ULONG WINAPI visrc2_Release(IVisualInteractionSource2 *i) { return comp_object_release(&visrc_from_2(i)->base); }
static HRESULT WINAPI visrc2_GetIids(IVisualInteractionSource2 *i, ULONG *c, IID **ids) { return visrc_GetIids(&visrc_from_2(i)->ISrc_iface, c, ids); }
static HRESULT WINAPI visrc2_GetRuntimeClassName(IVisualInteractionSource2 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&visrc_from_2(i)->base, n); }
static HRESULT WINAPI visrc2_GetTrustLevel(IVisualInteractionSource2 *i, TrustLevel *t) { return comp_object_get_trust_level(&visrc_from_2(i)->base, t); }
static HRESULT WINAPI visrc2_get_DP(IVisualInteractionSource2 *i, Vector3 *v) { memset(v, 0, sizeof(*v)); return S_OK; }
static HRESULT WINAPI visrc2_get_DS(IVisualInteractionSource2 *i, FLOAT *v) { *v = 1.0f; return S_OK; }
static HRESULT WINAPI visrc2_get_Pos(IVisualInteractionSource2 *i, Vector3 *v) { memset(v, 0, sizeof(*v)); return S_OK; }
static HRESULT WINAPI visrc2_get_PV(IVisualInteractionSource2 *i, Vector3 *v) { memset(v, 0, sizeof(*v)); return S_OK; }
static HRESULT WINAPI visrc2_get_Sc(IVisualInteractionSource2 *i, FLOAT *v) { *v = 1.0f; return S_OK; }
static HRESULT WINAPI visrc2_get_SV(IVisualInteractionSource2 *i, FLOAT *v) { *v = 0.0f; return S_OK; }
static HRESULT WINAPI visrc2_CfgCPX(IVisualInteractionSource2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static HRESULT WINAPI visrc2_CfgCPY(IVisualInteractionSource2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static HRESULT WINAPI visrc2_CfgDPX(IVisualInteractionSource2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static HRESULT WINAPI visrc2_CfgDPY(IVisualInteractionSource2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static HRESULT WINAPI visrc2_CfgDS(IVisualInteractionSource2 *i, IIterable_CompositionConditionalValue *v) { return S_OK; }
static const IVisualInteractionSource2Vtbl visrc2_vtbl = { visrc2_QI, visrc2_AddRef, visrc2_Release, visrc2_GetIids, visrc2_GetRuntimeClassName, visrc2_GetTrustLevel, visrc2_get_DP, visrc2_get_DS, visrc2_get_Pos, visrc2_get_PV, visrc2_get_Sc, visrc2_get_SV, visrc2_CfgCPX, visrc2_CfgCPY, visrc2_CfgDPX, visrc2_CfgDPY, visrc2_CfgDS };

static HRESULT WINAPI visrc3_QI(IVisualInteractionSource3 *i, REFIID iid, void **o) { return comp_object_qi(&visrc_from_3(i)->base, iid, o); }
static ULONG WINAPI visrc3_AddRef(IVisualInteractionSource3 *i) { return comp_object_addref(&visrc_from_3(i)->base); }
static ULONG WINAPI visrc3_Release(IVisualInteractionSource3 *i) { return comp_object_release(&visrc_from_3(i)->base); }
static HRESULT WINAPI visrc3_GetIids(IVisualInteractionSource3 *i, ULONG *c, IID **ids) { return visrc_GetIids(&visrc_from_3(i)->ISrc_iface, c, ids); }
static HRESULT WINAPI visrc3_GetRuntimeClassName(IVisualInteractionSource3 *i, HSTRING *n) { return comp_object_get_runtime_class_name(&visrc_from_3(i)->base, n); }
static HRESULT WINAPI visrc3_GetTrustLevel(IVisualInteractionSource3 *i, TrustLevel *t) { return comp_object_get_trust_level(&visrc_from_3(i)->base, t); }
static HRESULT WINAPI visrc3_get_WheelCfg(IVisualInteractionSource3 *i, IInteractionSourceConfiguration **v)
{
    struct comp_visual_interaction_source *s = visrc_from_3(i);
    if (!s->wheel_config) comp_isrc_config_create(s->base.compositor, &s->wheel_config);
    *v = s->wheel_config;
    if (*v) IInteractionSourceConfiguration_AddRef(*v);
    return *v ? S_OK : E_OUTOFMEMORY;
}
static const IVisualInteractionSource3Vtbl visrc3_vtbl = { visrc3_QI, visrc3_AddRef, visrc3_Release, visrc3_GetIids, visrc3_GetRuntimeClassName, visrc3_GetTrustLevel, visrc3_get_WheelCfg };

static HRESULT WINAPI visrc_cs_QI(ICompositionInteractionSource *i, REFIID iid, void **o) { return comp_object_qi(&visrc_from_cs(i)->base, iid, o); }
static ULONG WINAPI visrc_cs_AddRef(ICompositionInteractionSource *i) { return comp_object_addref(&visrc_from_cs(i)->base); }
static ULONG WINAPI visrc_cs_Release(ICompositionInteractionSource *i) { return comp_object_release(&visrc_from_cs(i)->base); }
static HRESULT WINAPI visrc_cs_GetIids(ICompositionInteractionSource *i, ULONG *c, IID **ids) { return visrc_GetIids(&visrc_from_cs(i)->ISrc_iface, c, ids); }
static HRESULT WINAPI visrc_cs_GetRuntimeClassName(ICompositionInteractionSource *i, HSTRING *n) { return comp_object_get_runtime_class_name(&visrc_from_cs(i)->base, n); }
static HRESULT WINAPI visrc_cs_GetTrustLevel(ICompositionInteractionSource *i, TrustLevel *t) { return comp_object_get_trust_level(&visrc_from_cs(i)->base, t); }
static const ICompositionInteractionSourceVtbl visrc_cs_vtbl = { visrc_cs_QI, visrc_cs_AddRef, visrc_cs_Release, visrc_cs_GetIids, visrc_cs_GetRuntimeClassName, visrc_cs_GetTrustLevel };

static HRESULT visrc_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_visual_interaction_source *s = CONTAINING_RECORD(obj, struct comp_visual_interaction_source, base);
    if (IsEqualGUID(iid, &IID_IVisualInteractionSource)) { *out = &s->ISrc_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IVisualInteractionSource2)) { *out = &s->ISrc2_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IVisualInteractionSource3)) { *out = &s->ISrc3_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionInteractionSource)) { *out = &s->ICompSrc_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void visrc_destroy(struct comp_object *obj)
{
    struct comp_visual_interaction_source *s = CONTAINING_RECORD(obj, struct comp_visual_interaction_source, base);
    if (s->source) IVisual_Release(s->source);
    if (s->wheel_config) IInteractionSourceConfiguration_Release(s->wheel_config);
}

static HRESULT comp_visual_interaction_source_create(IVisual *source, IVisualInteractionSource **out)
{
    struct comp_visual_interaction_source *s;
    ICompositionObject *cobj = NULL;
    ICompositor *comp_iface = NULL;
    struct comp_compositor *c = NULL;

    if (!out) return E_POINTER;
    if (!source) return E_INVALIDARG;

    if (SUCCEEDED(IVisual_QueryInterface(source, &IID_ICompositionObject, (void **)&cobj)))
    {
        if (SUCCEEDED(ICompositionObject_get_Compositor(cobj, &comp_iface)) && comp_iface)
        {
            c = comp_compositor_from_iface(comp_iface);
            ICompositor_Release(comp_iface);
        }
        ICompositionObject_Release(cobj);
    }

    s = calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    comp_object_init(&s->base, c, RuntimeClass_Windows_UI_Composition_Interactions_VisualInteractionSource,
            visrc_qi, NULL, visrc_destroy);
    s->ISrc_iface.lpVtbl = &visrc_vtbl;
    s->ISrc2_iface.lpVtbl = &visrc2_vtbl;
    s->ISrc3_iface.lpVtbl = &visrc3_vtbl;
    s->ICompSrc_iface.lpVtbl = &visrc_cs_vtbl;
    s->source = source;
    IVisual_AddRef(source);
    *out = &s->ISrc_iface;
    return S_OK;
}

/* =========================================================================
 * InteractionTrackerInertiaRestingValue & CompositionConditionalValue
 * ========================================================================= */

struct comp_resting_value
{
    struct comp_object base;
    IInteractionTrackerInertiaModifier IMod_iface;
    IInteractionTrackerInertiaRestingValue IRest_iface;
    IExpressionAnimation *condition;
    IExpressionAnimation *resting_value;
};
static inline struct comp_resting_value *rv_from_m(IInteractionTrackerInertiaModifier *i) { return CONTAINING_RECORD(i, struct comp_resting_value, IMod_iface); }
static inline struct comp_resting_value *rv_from_r(IInteractionTrackerInertiaRestingValue *i) { return CONTAINING_RECORD(i, struct comp_resting_value, IRest_iface); }

static HRESULT WINAPI rvm_QI(IInteractionTrackerInertiaModifier *i, REFIID iid, void **o) { return comp_object_qi(&rv_from_m(i)->base, iid, o); }
static ULONG WINAPI rvm_AddRef(IInteractionTrackerInertiaModifier *i) { return comp_object_addref(&rv_from_m(i)->base); }
static ULONG WINAPI rvm_Release(IInteractionTrackerInertiaModifier *i) { return comp_object_release(&rv_from_m(i)->base); }
static HRESULT WINAPI rvm_GetIids(IInteractionTrackerInertiaModifier *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IInteractionTrackerInertiaRestingValue, &IID_IInteractionTrackerInertiaModifier }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI rvm_GetRuntimeClassName(IInteractionTrackerInertiaModifier *i, HSTRING *n) { return comp_object_get_runtime_class_name(&rv_from_m(i)->base, n); }
static HRESULT WINAPI rvm_GetTrustLevel(IInteractionTrackerInertiaModifier *i, TrustLevel *t) { return comp_object_get_trust_level(&rv_from_m(i)->base, t); }
static const IInteractionTrackerInertiaModifierVtbl rvm_vtbl = { rvm_QI, rvm_AddRef, rvm_Release, rvm_GetIids, rvm_GetRuntimeClassName, rvm_GetTrustLevel };

static HRESULT WINAPI rvr_QI(IInteractionTrackerInertiaRestingValue *i, REFIID iid, void **o) { return comp_object_qi(&rv_from_r(i)->base, iid, o); }
static ULONG WINAPI rvr_AddRef(IInteractionTrackerInertiaRestingValue *i) { return comp_object_addref(&rv_from_r(i)->base); }
static ULONG WINAPI rvr_Release(IInteractionTrackerInertiaRestingValue *i) { return comp_object_release(&rv_from_r(i)->base); }
static HRESULT WINAPI rvr_GetIids(IInteractionTrackerInertiaRestingValue *i, ULONG *c, IID **ids) { return rvm_GetIids(&rv_from_r(i)->IMod_iface, c, ids); }
static HRESULT WINAPI rvr_GetRuntimeClassName(IInteractionTrackerInertiaRestingValue *i, HSTRING *n) { return comp_object_get_runtime_class_name(&rv_from_r(i)->base, n); }
static HRESULT WINAPI rvr_GetTrustLevel(IInteractionTrackerInertiaRestingValue *i, TrustLevel *t) { return comp_object_get_trust_level(&rv_from_r(i)->base, t); }
static HRESULT WINAPI rvr_get_Cond(IInteractionTrackerInertiaRestingValue *i, IExpressionAnimation **v) { struct comp_resting_value *r = rv_from_r(i); *v = r->condition; if (*v) IExpressionAnimation_AddRef(*v); return S_OK; }
static HRESULT WINAPI rvr_put_Cond(IInteractionTrackerInertiaRestingValue *i, IExpressionAnimation *v) { struct comp_resting_value *r = rv_from_r(i); if (r->condition) IExpressionAnimation_Release(r->condition); r->condition = v; if (v) IExpressionAnimation_AddRef(v); return S_OK; }
static HRESULT WINAPI rvr_get_Val(IInteractionTrackerInertiaRestingValue *i, IExpressionAnimation **v) { struct comp_resting_value *r = rv_from_r(i); *v = r->resting_value; if (*v) IExpressionAnimation_AddRef(*v); return S_OK; }
static HRESULT WINAPI rvr_put_Val(IInteractionTrackerInertiaRestingValue *i, IExpressionAnimation *v) { struct comp_resting_value *r = rv_from_r(i); if (r->resting_value) IExpressionAnimation_Release(r->resting_value); r->resting_value = v; if (v) IExpressionAnimation_AddRef(v); return S_OK; }
static const IInteractionTrackerInertiaRestingValueVtbl rvr_vtbl = { rvr_QI, rvr_AddRef, rvr_Release, rvr_GetIids, rvr_GetRuntimeClassName, rvr_GetTrustLevel, rvr_get_Cond, rvr_put_Cond, rvr_get_Val, rvr_put_Val };

static HRESULT rv_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_resting_value *r = CONTAINING_RECORD(obj, struct comp_resting_value, base);
    if (IsEqualGUID(iid, &IID_IInteractionTrackerInertiaModifier)) { *out = &r->IMod_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IInteractionTrackerInertiaRestingValue)) { *out = &r->IRest_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void rv_destroy(struct comp_object *obj)
{
    struct comp_resting_value *r = CONTAINING_RECORD(obj, struct comp_resting_value, base);
    if (r->condition) IExpressionAnimation_Release(r->condition);
    if (r->resting_value) IExpressionAnimation_Release(r->resting_value);
}

struct comp_cond_value
{
    struct comp_object base;
    ICompositionConditionalValue IVal_iface;
    IExpressionAnimation *condition;
    IExpressionAnimation *value;
};
static inline struct comp_cond_value *cv_from_i(ICompositionConditionalValue *i) { return CONTAINING_RECORD(i, struct comp_cond_value, IVal_iface); }
static HRESULT WINAPI cv_QI(ICompositionConditionalValue *i, REFIID iid, void **o) { return comp_object_qi(&cv_from_i(i)->base, iid, o); }
static ULONG WINAPI cv_AddRef(ICompositionConditionalValue *i) { return comp_object_addref(&cv_from_i(i)->base); }
static ULONG WINAPI cv_Release(ICompositionConditionalValue *i) { return comp_object_release(&cv_from_i(i)->base); }
static HRESULT WINAPI cv_GetIids(ICompositionConditionalValue *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_ICompositionConditionalValue }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI cv_GetRuntimeClassName(ICompositionConditionalValue *i, HSTRING *n) { return comp_object_get_runtime_class_name(&cv_from_i(i)->base, n); }
static HRESULT WINAPI cv_GetTrustLevel(ICompositionConditionalValue *i, TrustLevel *t) { return comp_object_get_trust_level(&cv_from_i(i)->base, t); }
static HRESULT WINAPI cv_get_Cond(ICompositionConditionalValue *i, IExpressionAnimation **v) { struct comp_cond_value *c = cv_from_i(i); *v = c->condition; if (*v) IExpressionAnimation_AddRef(*v); return S_OK; }
static HRESULT WINAPI cv_put_Cond(ICompositionConditionalValue *i, IExpressionAnimation *v) { struct comp_cond_value *c = cv_from_i(i); if (c->condition) IExpressionAnimation_Release(c->condition); c->condition = v; if (v) IExpressionAnimation_AddRef(v); return S_OK; }
static HRESULT WINAPI cv_get_Val(ICompositionConditionalValue *i, IExpressionAnimation **v) { struct comp_cond_value *c = cv_from_i(i); *v = c->value; if (*v) IExpressionAnimation_AddRef(*v); return S_OK; }
static HRESULT WINAPI cv_put_Val(ICompositionConditionalValue *i, IExpressionAnimation *v) { struct comp_cond_value *c = cv_from_i(i); if (c->value) IExpressionAnimation_Release(c->value); c->value = v; if (v) IExpressionAnimation_AddRef(v); return S_OK; }
static const ICompositionConditionalValueVtbl cv_vtbl = { cv_QI, cv_AddRef, cv_Release, cv_GetIids, cv_GetRuntimeClassName, cv_GetTrustLevel, cv_get_Cond, cv_put_Cond, cv_get_Val, cv_put_Val };

static HRESULT cv_qi(struct comp_object *obj, REFIID iid, void **out)
{
    struct comp_cond_value *c = CONTAINING_RECORD(obj, struct comp_cond_value, base);
    if (IsEqualGUID(iid, &IID_ICompositionConditionalValue)) { *out = &c->IVal_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void cv_destroy(struct comp_object *obj)
{
    struct comp_cond_value *c = CONTAINING_RECORD(obj, struct comp_cond_value, base);
    if (c->condition) IExpressionAnimation_Release(c->condition);
    if (c->value) IExpressionAnimation_Release(c->value);
}

/* =========================================================================
 * Activation Factories for Interactions Classes
 * ========================================================================= */

/* InteractionTracker factory */
struct tracker_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IInteractionTrackerStatics IStatics_iface;
};
static struct tracker_factory_impl tracker_factory_obj;

static HRESULT WINAPI tf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &tracker_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IInteractionTrackerStatics))
    { *o = &tracker_factory_obj.IStatics_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI tf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI tf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI tf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_IInteractionTrackerStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI tf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Interactions_InteractionTracker, n); }
static HRESULT WINAPI tf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl tf_vtbl = { tf_QI, tf_AddRef, tf_Release, tf_GetIids, tf_GetRuntimeClassName, tf_GetTrustLevel, tf_Activate };

static HRESULT WINAPI tfs_QI(IInteractionTrackerStatics *i, REFIID iid, void **o) { return tf_QI(&tracker_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI tfs_AddRef(IInteractionTrackerStatics *i) { return 2; }
static ULONG WINAPI tfs_Release(IInteractionTrackerStatics *i) { return 1; }
static HRESULT WINAPI tfs_GetIids(IInteractionTrackerStatics *i, ULONG *c, IID **ids) { return tf_GetIids(&tracker_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI tfs_GetRuntimeClassName(IInteractionTrackerStatics *i, HSTRING *n) { return tf_GetRuntimeClassName(&tracker_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI tfs_GetTrustLevel(IInteractionTrackerStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tfs_Create(IInteractionTrackerStatics *i, ICompositor *c, IInteractionTracker **res) { return comp_interaction_tracker_create(c, NULL, res); }
static HRESULT WINAPI tfs_CreateWithOwner(IInteractionTrackerStatics *i, ICompositor *c, IInteractionTrackerOwner *owner, IInteractionTracker **res) { return comp_interaction_tracker_create(c, owner, res); }
static const IInteractionTrackerStaticsVtbl tfs_vtbl = { tfs_QI, tfs_AddRef, tfs_Release, tfs_GetIids, tfs_GetRuntimeClassName, tfs_GetTrustLevel, tfs_Create, tfs_CreateWithOwner };

static struct tracker_factory_impl tracker_factory_obj = { { &tf_vtbl }, { &tfs_vtbl } };
IActivationFactory *interaction_tracker_factory = &tracker_factory_obj.IActivationFactory_iface;

/* VisualInteractionSource factory */
struct visrc_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IVisualInteractionSourceStatics IStatics_iface;
    IVisualInteractionSourceStatics2 IStatics2_iface;
};
static struct visrc_factory_impl visrc_factory_obj;

static HRESULT WINAPI vsf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &visrc_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IVisualInteractionSourceStatics))
    { *o = &visrc_factory_obj.IStatics_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IVisualInteractionSourceStatics2))
    { *o = &visrc_factory_obj.IStatics2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI vsf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI vsf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI vsf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_IVisualInteractionSourceStatics, &IID_IVisualInteractionSourceStatics2 }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI vsf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Interactions_VisualInteractionSource, n); }
static HRESULT WINAPI vsf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI vsf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl vsf_vtbl = { vsf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, vsf_Activate };

static HRESULT WINAPI vsfs_QI(IVisualInteractionSourceStatics *i, REFIID iid, void **o) { return vsf_QI(&visrc_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI vsfs_AddRef(IVisualInteractionSourceStatics *i) { return 2; }
static ULONG WINAPI vsfs_Release(IVisualInteractionSourceStatics *i) { return 1; }
static HRESULT WINAPI vsfs_GetIids(IVisualInteractionSourceStatics *i, ULONG *c, IID **ids) { return vsf_GetIids(&visrc_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI vsfs_GetRuntimeClassName(IVisualInteractionSourceStatics *i, HSTRING *n) { return vsf_GetRuntimeClassName(&visrc_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI vsfs_GetTrustLevel(IVisualInteractionSourceStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI vsfs_Create(IVisualInteractionSourceStatics *i, IVisual *src, IVisualInteractionSource **res) { return comp_visual_interaction_source_create(src, res); }
static const IVisualInteractionSourceStaticsVtbl vsfs_vtbl = { vsfs_QI, vsfs_AddRef, vsfs_Release, vsfs_GetIids, vsfs_GetRuntimeClassName, vsfs_GetTrustLevel, vsfs_Create };

static HRESULT WINAPI vsfs2_QI(IVisualInteractionSourceStatics2 *i, REFIID iid, void **o) { return vsf_QI(&visrc_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI vsfs2_AddRef(IVisualInteractionSourceStatics2 *i) { return 2; }
static ULONG WINAPI vsfs2_Release(IVisualInteractionSourceStatics2 *i) { return 1; }
static HRESULT WINAPI vsfs2_GetIids(IVisualInteractionSourceStatics2 *i, ULONG *c, IID **ids) { return vsf_GetIids(&visrc_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI vsfs2_GetRuntimeClassName(IVisualInteractionSourceStatics2 *i, HSTRING *n) { return vsf_GetRuntimeClassName(&visrc_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI vsfs2_GetTrustLevel(IVisualInteractionSourceStatics2 *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI vsfs2_CreateFromElem(IVisualInteractionSourceStatics2 *i, IVisualElement *elem, IVisualInteractionSource **res)
{
    IVisual *vis = NULL;
    HRESULT hr;
    if (!elem || !res) return E_INVALIDARG;
    hr = IVisualElement_QueryInterface(elem, &IID_IVisual, (void **)&vis);
    if (FAILED(hr))
    {
        ICompositor *comp = NULL;
        IContainerVisual *cv = NULL;
        if (SUCCEEDED(comp_compositor_create(&comp)) && comp)
        {
            if (SUCCEEDED(ICompositor_CreateContainerVisual(comp, &cv)) && cv)
            {
                IContainerVisual_QueryInterface(cv, &IID_IVisual, (void **)&vis);
                IContainerVisual_Release(cv);
            }
            ICompositor_Release(comp);
        }
        if (!vis) return E_OUTOFMEMORY;
    }
    hr = comp_visual_interaction_source_create(vis, res);
    IVisual_Release(vis);
    return hr;
}
static const IVisualInteractionSourceStatics2Vtbl vsfs2_vtbl = { vsfs2_QI, vsfs2_AddRef, vsfs2_Release, vsfs2_GetIids, vsfs2_GetRuntimeClassName, vsfs2_GetTrustLevel, vsfs2_CreateFromElem };

static struct visrc_factory_impl visrc_factory_obj = { { &vsf_vtbl }, { &vsfs_vtbl }, { &vsfs2_vtbl } };
IActivationFactory *visual_interaction_source_factory = &visrc_factory_obj.IActivationFactory_iface;

/* InteractionTrackerInertiaRestingValue factory */
struct rv_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IInteractionTrackerInertiaRestingValueStatics IStatics_iface;
};
static struct rv_factory_impl rv_factory_obj;

static HRESULT WINAPI rvf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &rv_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_IInteractionTrackerInertiaRestingValueStatics))
    { *o = &rv_factory_obj.IStatics_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI rvf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI rvf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI rvf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_IInteractionTrackerInertiaRestingValueStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI rvf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Interactions_InteractionTrackerInertiaRestingValue, n); }
static HRESULT WINAPI rvf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rvf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl rvf_vtbl = { rvf_QI, rvf_AddRef, rvf_Release, rvf_GetIids, rvf_GetRuntimeClassName, rvf_GetTrustLevel, rvf_Activate };

static HRESULT WINAPI rvfs_QI(IInteractionTrackerInertiaRestingValueStatics *i, REFIID iid, void **o) { return rvf_QI(&rv_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI rvfs_AddRef(IInteractionTrackerInertiaRestingValueStatics *i) { return 2; }
static ULONG WINAPI rvfs_Release(IInteractionTrackerInertiaRestingValueStatics *i) { return 1; }
static HRESULT WINAPI rvfs_GetIids(IInteractionTrackerInertiaRestingValueStatics *i, ULONG *c, IID **ids) { return rvf_GetIids(&rv_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI rvfs_GetRuntimeClassName(IInteractionTrackerInertiaRestingValueStatics *i, HSTRING *n) { return rvf_GetRuntimeClassName(&rv_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI rvfs_GetTrustLevel(IInteractionTrackerInertiaRestingValueStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rvfs_Create(IInteractionTrackerInertiaRestingValueStatics *i, ICompositor *comp, IInteractionTrackerInertiaRestingValue **res)
{
    struct comp_resting_value *r;
    if (!res) return E_POINTER;
    if (!comp) return E_INVALIDARG;
    r = calloc(1, sizeof(*r));
    if (!r) return E_OUTOFMEMORY;
    comp_object_init(&r->base, comp_compositor_from_iface(comp),
            RuntimeClass_Windows_UI_Composition_Interactions_InteractionTrackerInertiaRestingValue,
            rv_qi, NULL, rv_destroy);
    r->IMod_iface.lpVtbl = &rvm_vtbl;
    r->IRest_iface.lpVtbl = &rvr_vtbl;
    *res = &r->IRest_iface;
    return S_OK;
}
static const IInteractionTrackerInertiaRestingValueStaticsVtbl rvfs_vtbl = { rvfs_QI, rvfs_AddRef, rvfs_Release, rvfs_GetIids, rvfs_GetRuntimeClassName, rvfs_GetTrustLevel, rvfs_Create };

static struct rv_factory_impl rv_factory_obj = { { &rvf_vtbl }, { &rvfs_vtbl } };
IActivationFactory *interaction_tracker_inertia_resting_value_factory = &rv_factory_obj.IActivationFactory_iface;

/* CompositionConditionalValue factory */
struct cv_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    ICompositionConditionalValueStatics IStatics_iface;
};
static struct cv_factory_impl cv_factory_obj;

static HRESULT WINAPI cvf_QI(IActivationFactory *i, REFIID iid, void **o)
{
    if (!o) return E_POINTER;
    *o = NULL;
    if (IsEqualGUID(iid, &IID_IReferenceTracker_dcomp)) return E_NOINTERFACE;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || IsEqualGUID(iid, &IID_IActivationFactory))
    { *o = &cv_factory_obj.IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID(iid, &IID_ICompositionConditionalValueStatics))
    { *o = &cv_factory_obj.IStatics_iface; return S_OK; }
    return E_NOINTERFACE;
}
static ULONG WINAPI cvf_AddRef(IActivationFactory *i) { return 2; }
static ULONG WINAPI cvf_Release(IActivationFactory *i) { return 1; }
static HRESULT WINAPI cvf_GetIids(IActivationFactory *i, ULONG *c, IID **ids) { static const IID *const l[] = { &IID_IActivationFactory, &IID_ICompositionConditionalValueStatics }; return comp_get_iids_helper(ARRAY_SIZE(l), l, c, ids); }
static HRESULT WINAPI cvf_GetRuntimeClassName(IActivationFactory *i, HSTRING *n) { return comp_hstring_create(RuntimeClass_Windows_UI_Composition_Interactions_CompositionConditionalValue, n); }
static HRESULT WINAPI cvf_GetTrustLevel(IActivationFactory *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cvf_Activate(IActivationFactory *i, IInspectable **o) { *o = NULL; return E_NOTIMPL; }
static const IActivationFactoryVtbl cvf_vtbl = { cvf_QI, cvf_AddRef, cvf_Release, cvf_GetIids, cvf_GetRuntimeClassName, cvf_GetTrustLevel, cvf_Activate };

static HRESULT WINAPI cvfs_QI(ICompositionConditionalValueStatics *i, REFIID iid, void **o) { return cvf_QI(&cv_factory_obj.IActivationFactory_iface, iid, o); }
static ULONG WINAPI cvfs_AddRef(ICompositionConditionalValueStatics *i) { return 2; }
static ULONG WINAPI cvfs_Release(ICompositionConditionalValueStatics *i) { return 1; }
static HRESULT WINAPI cvfs_GetIids(ICompositionConditionalValueStatics *i, ULONG *c, IID **ids) { return cvf_GetIids(&cv_factory_obj.IActivationFactory_iface, c, ids); }
static HRESULT WINAPI cvfs_GetRuntimeClassName(ICompositionConditionalValueStatics *i, HSTRING *n) { return cvf_GetRuntimeClassName(&cv_factory_obj.IActivationFactory_iface, n); }
static HRESULT WINAPI cvfs_GetTrustLevel(ICompositionConditionalValueStatics *i, TrustLevel *t) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cvfs_Create(ICompositionConditionalValueStatics *i, ICompositor *comp, ICompositionConditionalValue **res)
{
    struct comp_cond_value *c;
    if (!res) return E_POINTER;
    if (!comp) return E_INVALIDARG;
    c = calloc(1, sizeof(*c));
    if (!c) return E_OUTOFMEMORY;
    comp_object_init(&c->base, comp_compositor_from_iface(comp),
            RuntimeClass_Windows_UI_Composition_Interactions_CompositionConditionalValue,
            cv_qi, NULL, cv_destroy);
    c->IVal_iface.lpVtbl = &cv_vtbl;
    *res = &c->IVal_iface;
    return S_OK;
}
static const ICompositionConditionalValueStaticsVtbl cvfs_vtbl = { cvfs_QI, cvfs_AddRef, cvfs_Release, cvfs_GetIids, cvfs_GetRuntimeClassName, cvfs_GetTrustLevel, cvfs_Create };

static struct cv_factory_impl cv_factory_obj = { { &cvf_vtbl }, { &cvfs_vtbl } };
IActivationFactory *composition_conditional_value_factory = &cv_factory_obj.IActivationFactory_iface;
