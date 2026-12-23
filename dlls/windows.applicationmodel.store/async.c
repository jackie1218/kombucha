/*
 * WinRT Windows.ApplicationModel.Store Async & Collection Helpers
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

#include "private.h"

static LONG store_async_next_id = 0;

typedef HRESULT (WINAPI *store_async_invoke_fn)(IUnknown *, void *, AsyncStatus);

/* =====================================================================
 * Completed IAsyncAction
 * ===================================================================== */
struct store_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IAsyncActionCompletedHandler *handler;
};

static inline struct store_async_action *saa_from_action(IAsyncAction *i)
{
    return CONTAINING_RECORD(i, struct store_async_action, IAsyncAction_iface);
}

static inline struct store_async_action *saa_from_info(IAsyncInfo *i)
{
    return CONTAINING_RECORD(i, struct store_async_action, IAsyncInfo_iface);
}

static HRESULT WINAPI saa_QI(IAsyncAction *iface, REFIID iid, void **out)
{
    struct store_async_action *impl = saa_from_action(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncAction))
    {
        *out = &impl->IAsyncAction_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI saa_AddRef(IAsyncAction *iface)
{
    return InterlockedIncrement(&saa_from_action(iface)->ref);
}

static ULONG WINAPI saa_Release(IAsyncAction *iface)
{
    struct store_async_action *impl = saa_from_action(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncActionCompletedHandler_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI saa_GetIids(IAsyncAction *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IAsyncAction, IID_IAsyncInfo };
    return store_alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI saa_GetRCN(IAsyncAction *iface, HSTRING *name)
{
    return store_create_hstring_from_wstr(L"Windows.Foundation.IAsyncAction", name);
}

static HRESULT WINAPI saa_GetTL(IAsyncAction *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI saa_put_Completed(IAsyncAction *iface, IAsyncActionCompletedHandler *handler)
{
    struct store_async_action *impl = saa_from_action(iface);
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncActionCompletedHandler_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler)
    {
        IAsyncAction_AddRef(iface);
        IAsyncActionCompletedHandler_AddRef(handler);
        IAsyncActionCompletedHandler_Invoke(handler, iface, st);
        IAsyncActionCompletedHandler_Release(handler);
        IAsyncAction_Release(iface);
    }
    return S_OK;
}

static HRESULT WINAPI saa_get_Completed(IAsyncAction *iface, IAsyncActionCompletedHandler **handler)
{
    struct store_async_action *impl = saa_from_action(iface);

    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI saa_GetResults(IAsyncAction *iface)
{
    struct store_async_action *impl = saa_from_action(iface);
    HRESULT hr;

    AcquireSRWLockShared(&impl->lock);
    hr = impl->closed ? RO_E_CLOSED : impl->error_code;
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IAsyncActionVtbl saa_vtbl =
{
    saa_QI, saa_AddRef, saa_Release, saa_GetIids, saa_GetRCN, saa_GetTL,
    saa_put_Completed, saa_get_Completed, saa_GetResults,
};

static HRESULT WINAPI saai_QI(IAsyncInfo *i, REFIID iid, void **out) { return saa_QI(&saa_from_info(i)->IAsyncAction_iface, iid, out); }
static ULONG WINAPI saai_AddRef(IAsyncInfo *i) { return saa_AddRef(&saa_from_info(i)->IAsyncAction_iface); }
static ULONG WINAPI saai_Release(IAsyncInfo *i) { return saa_Release(&saa_from_info(i)->IAsyncAction_iface); }
static HRESULT WINAPI saai_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return saa_GetIids(&saa_from_info(i)->IAsyncAction_iface, c, id); }
static HRESULT WINAPI saai_GetRCN(IAsyncInfo *i, HSTRING *n) { return saa_GetRCN(&saa_from_info(i)->IAsyncAction_iface, n); }
static HRESULT WINAPI saai_GetTL(IAsyncInfo *i, TrustLevel *l) { return saa_GetTL(&saa_from_info(i)->IAsyncAction_iface, l); }
static HRESULT WINAPI saai_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = saa_from_info(i)->id; return S_OK; }
static HRESULT WINAPI saai_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = saa_from_info(i)->status; return S_OK; }
static HRESULT WINAPI saai_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = saa_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI saai_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI saai_Close(IAsyncInfo *i)
{
    struct store_async_action *impl = saa_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl saai_vtbl =
{
    saai_QI, saai_AddRef, saai_Release, saai_GetIids, saai_GetRCN, saai_GetTL,
    saai_get_Id, saai_get_Status, saai_get_ErrorCode, saai_Cancel, saai_Close,
};

HRESULT store_async_action_create(HRESULT hr_res, IAsyncAction **out)
{
    struct store_async_action *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &saa_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &saai_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&store_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncAction_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<Object*>
 * ===================================================================== */
struct store_async_obj_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *put_Completed)(void *, IUnknown *);
    HRESULT (WINAPI *get_Completed)(void *, IUnknown **);
    HRESULT (WINAPI *GetResults)(void *, IUnknown **);
};

struct store_async_obj
{
    const struct store_async_obj_vtbl *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IID iid_op;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IUnknown *handler;
    IUnknown *result;
};

static HRESULT WINAPI sao_QI(void *iface, REFIID iid, void **out)
{
    struct store_async_obj *impl = iface;

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_op))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sao_AddRef(void *iface)
{
    return InterlockedIncrement(&((struct store_async_obj *)iface)->ref);
}

static ULONG WINAPI sao_Release(void *iface)
{
    struct store_async_obj *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IUnknown_Release(impl->handler);
        if (impl->result) IUnknown_Release(impl->result);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI sao_GetIids(void *iface, ULONG *c, IID **iids)
{
    struct store_async_obj *impl = iface;
    IID list[2] = { impl->iid_op, IID_IAsyncInfo };
    return store_alloc_iids(list, 2, c, iids);
}

static HRESULT WINAPI sao_GetRCN(void *iface, HSTRING *n)
{
    return store_create_hstring_from_wstr(L"Windows.Foundation.IAsyncOperation`1", n);
}

static HRESULT WINAPI sao_GetTL(void *iface, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sao_put_Completed(void *iface, IUnknown *handler)
{
    struct store_async_obj *impl = iface;
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler)
    {
        void **vtbl = *(void ***)handler;
        IUnknown_AddRef((IUnknown *)iface);
        IUnknown_AddRef(handler);
        ((store_async_invoke_fn)vtbl[3])(handler, iface, st);
        IUnknown_Release(handler);
        IUnknown_Release((IUnknown *)iface);
    }
    return S_OK;
}

static HRESULT WINAPI sao_get_Completed(void *iface, IUnknown **handler)
{
    struct store_async_obj *impl = iface;

    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI sao_GetResults(void *iface, IUnknown **results)
{
    struct store_async_obj *impl = iface;
    HRESULT hr;

    if (!results) return E_INVALIDARG;
    *results = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    if (FAILED(impl->error_code)) { hr = impl->error_code; ReleaseSRWLockShared(&impl->lock); return hr; }
    *results = impl->result;
    if (*results) IUnknown_AddRef(*results);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const struct store_async_obj_vtbl sao_vtbl =
{
    sao_QI, sao_AddRef, sao_Release, sao_GetIids, sao_GetRCN, sao_GetTL,
    sao_put_Completed, sao_get_Completed, sao_GetResults,
};

static inline struct store_async_obj *sao_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct store_async_obj, IAsyncInfo_iface); }
static HRESULT WINAPI saoi_QI(IAsyncInfo *i, REFIID iid, void **out) { return sao_QI(sao_from_info(i), iid, out); }
static ULONG WINAPI saoi_AddRef(IAsyncInfo *i) { return sao_AddRef(sao_from_info(i)); }
static ULONG WINAPI saoi_Release(IAsyncInfo *i) { return sao_Release(sao_from_info(i)); }
static HRESULT WINAPI saoi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return sao_GetIids(sao_from_info(i), c, id); }
static HRESULT WINAPI saoi_GetRCN(IAsyncInfo *i, HSTRING *n) { return sao_GetRCN(sao_from_info(i), n); }
static HRESULT WINAPI saoi_GetTL(IAsyncInfo *i, TrustLevel *l) { return sao_GetTL(sao_from_info(i), l); }
static HRESULT WINAPI saoi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = sao_from_info(i)->id; return S_OK; }
static HRESULT WINAPI saoi_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = sao_from_info(i)->status; return S_OK; }
static HRESULT WINAPI saoi_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = sao_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI saoi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI saoi_Close(IAsyncInfo *i)
{
    struct store_async_obj *impl = sao_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    if (impl->result) { IUnknown_Release(impl->result); impl->result = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl saoi_vtbl =
{
    saoi_QI, saoi_AddRef, saoi_Release, saoi_GetIids, saoi_GetRCN, saoi_GetTL,
    saoi_get_Id, saoi_get_Status, saoi_get_ErrorCode, saoi_Cancel, saoi_Close,
};

/* Takes ownership of result reference */
HRESULT store_async_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out)
{
    struct store_async_obj *impl;

    if (!out)
    {
        if (result) IUnknown_Release(result);
        return E_INVALIDARG;
    }
    if (!(impl = calloc(1, sizeof(*impl))))
    {
        if (result) IUnknown_Release(result);
        return E_OUTOFMEMORY;
    }
    impl->vtbl = &sao_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &saoi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&store_async_next_id);
    impl->iid_op = *iid_op;
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IUnknown_Release(result);
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperationWithProgress<Object*, Progress>
 * ===================================================================== */
struct store_async_prog_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *put_Progress)(void *, IUnknown *);
    HRESULT (WINAPI *get_Progress)(void *, IUnknown **);
    HRESULT (WINAPI *put_Completed)(void *, IUnknown *);
    HRESULT (WINAPI *get_Completed)(void *, IUnknown **);
    HRESULT (WINAPI *GetResults)(void *, IUnknown **);
};

struct store_async_prog
{
    const struct store_async_prog_vtbl *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IID iid_op;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IUnknown *progress_handler;
    IUnknown *handler;
    IUnknown *result;
};

static HRESULT WINAPI sap_QI(void *iface, REFIID iid, void **out)
{
    struct store_async_prog *impl = iface;

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_op))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sap_AddRef(void *iface)
{
    return InterlockedIncrement(&((struct store_async_prog *)iface)->ref);
}

static ULONG WINAPI sap_Release(void *iface)
{
    struct store_async_prog *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->progress_handler) IUnknown_Release(impl->progress_handler);
        if (impl->handler) IUnknown_Release(impl->handler);
        if (impl->result) IUnknown_Release(impl->result);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI sap_GetIids(void *iface, ULONG *c, IID **iids)
{
    struct store_async_prog *impl = iface;
    IID list[2] = { impl->iid_op, IID_IAsyncInfo };
    return store_alloc_iids(list, 2, c, iids);
}

static HRESULT WINAPI sap_GetRCN(void *iface, HSTRING *n)
{
    return store_create_hstring_from_wstr(L"Windows.Foundation.IAsyncOperationWithProgress`2", n);
}

static HRESULT WINAPI sap_GetTL(void *iface, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sap_put_Progress(void *iface, IUnknown *handler)
{
    struct store_async_prog *impl = iface;
    IUnknown *old;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    old = impl->progress_handler;
    impl->progress_handler = handler;
    if (handler) IUnknown_AddRef(handler);
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUnknown_Release(old);
    return S_OK;
}

static HRESULT WINAPI sap_get_Progress(void *iface, IUnknown **handler)
{
    struct store_async_prog *impl = iface;

    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *handler = impl->progress_handler;
    if (*handler) IUnknown_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI sap_put_Completed(void *iface, IUnknown *handler)
{
    struct store_async_prog *impl = iface;
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler)
    {
        void **vtbl = *(void ***)handler;
        IUnknown_AddRef((IUnknown *)iface);
        IUnknown_AddRef(handler);
        ((store_async_invoke_fn)vtbl[3])(handler, iface, st);
        IUnknown_Release(handler);
        IUnknown_Release((IUnknown *)iface);
    }
    return S_OK;
}

static HRESULT WINAPI sap_get_Completed(void *iface, IUnknown **handler)
{
    struct store_async_prog *impl = iface;

    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI sap_GetResults(void *iface, IUnknown **results)
{
    struct store_async_prog *impl = iface;
    HRESULT hr;

    if (!results) return E_INVALIDARG;
    *results = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    if (FAILED(impl->error_code)) { hr = impl->error_code; ReleaseSRWLockShared(&impl->lock); return hr; }
    *results = impl->result;
    if (*results) IUnknown_AddRef(*results);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const struct store_async_prog_vtbl sap_vtbl =
{
    sap_QI, sap_AddRef, sap_Release, sap_GetIids, sap_GetRCN, sap_GetTL,
    sap_put_Progress, sap_get_Progress, sap_put_Completed, sap_get_Completed, sap_GetResults,
};

static inline struct store_async_prog *sap_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct store_async_prog, IAsyncInfo_iface); }
static HRESULT WINAPI sapi_QI(IAsyncInfo *i, REFIID iid, void **out) { return sap_QI(sap_from_info(i), iid, out); }
static ULONG WINAPI sapi_AddRef(IAsyncInfo *i) { return sap_AddRef(sap_from_info(i)); }
static ULONG WINAPI sapi_Release(IAsyncInfo *i) { return sap_Release(sap_from_info(i)); }
static HRESULT WINAPI sapi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return sap_GetIids(sap_from_info(i), c, id); }
static HRESULT WINAPI sapi_GetRCN(IAsyncInfo *i, HSTRING *n) { return sap_GetRCN(sap_from_info(i), n); }
static HRESULT WINAPI sapi_GetTL(IAsyncInfo *i, TrustLevel *l) { return sap_GetTL(sap_from_info(i), l); }
static HRESULT WINAPI sapi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = sap_from_info(i)->id; return S_OK; }
static HRESULT WINAPI sapi_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = sap_from_info(i)->status; return S_OK; }
static HRESULT WINAPI sapi_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = sap_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI sapi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI sapi_Close(IAsyncInfo *i)
{
    struct store_async_prog *impl = sap_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    if (impl->result) { IUnknown_Release(impl->result); impl->result = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl sapi_vtbl =
{
    sapi_QI, sapi_AddRef, sapi_Release, sapi_GetIids, sapi_GetRCN, sapi_GetTL,
    sapi_get_Id, sapi_get_Status, sapi_get_ErrorCode, sapi_Cancel, sapi_Close,
};

HRESULT store_async_progress_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out)
{
    struct store_async_prog *impl;

    if (!out)
    {
        if (result) IUnknown_Release(result);
        return E_INVALIDARG;
    }
    if (!(impl = calloc(1, sizeof(*impl))))
    {
        if (result) IUnknown_Release(result);
        return E_OUTOFMEMORY;
    }
    impl->vtbl = &sap_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &sapi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&store_async_next_id);
    impl->iid_op = *iid_op;
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IUnknown_Release(result);
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<HSTRING>
 * ===================================================================== */
struct store_async_hstring
{
    IAsyncOperation_HSTRING IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_HSTRING *handler;
    HSTRING result;
};

static inline struct store_async_hstring *sah_from_op(IAsyncOperation_HSTRING *i) { return CONTAINING_RECORD(i, struct store_async_hstring, IAsyncOperation_iface); }
static inline struct store_async_hstring *sah_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct store_async_hstring, IAsyncInfo_iface); }

static HRESULT WINAPI sah_QI(IAsyncOperation_HSTRING *iface, REFIID iid, void **out)
{
    struct store_async_hstring *impl = sah_from_op(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_HSTRING))
    {
        *out = &impl->IAsyncOperation_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sah_AddRef(IAsyncOperation_HSTRING *i) { return InterlockedIncrement(&sah_from_op(i)->ref); }
static ULONG WINAPI sah_Release(IAsyncOperation_HSTRING *i)
{
    struct store_async_hstring *impl = sah_from_op(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncOperationCompletedHandler_HSTRING_Release(impl->handler);
        WindowsDeleteString(impl->result);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI sah_GetIids(IAsyncOperation_HSTRING *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IAsyncOperation_HSTRING, IID_IAsyncInfo };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sah_GetRCN(IAsyncOperation_HSTRING *i, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.IAsyncOperation`1<String>", n); }
static HRESULT WINAPI sah_GetTL(IAsyncOperation_HSTRING *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sah_put_Completed(IAsyncOperation_HSTRING *i, IAsyncOperationCompletedHandler_HSTRING *h)
{
    struct store_async_hstring *impl = sah_from_op(i);
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = h;
    if (h) IAsyncOperationCompletedHandler_HSTRING_AddRef(h);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (h)
    {
        IAsyncOperation_HSTRING_AddRef(i);
        IAsyncOperationCompletedHandler_HSTRING_AddRef(h);
        IAsyncOperationCompletedHandler_HSTRING_Invoke(h, i, st);
        IAsyncOperationCompletedHandler_HSTRING_Release(h);
        IAsyncOperation_HSTRING_Release(i);
    }
    return S_OK;
}

static HRESULT WINAPI sah_get_Completed(IAsyncOperation_HSTRING *i, IAsyncOperationCompletedHandler_HSTRING **h)
{
    struct store_async_hstring *impl = sah_from_op(i);
    if (!h) return E_INVALIDARG;
    *h = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_HSTRING_AddRef(*h);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI sah_GetResults(IAsyncOperation_HSTRING *i, HSTRING *res)
{
    struct store_async_hstring *impl = sah_from_op(i);
    HRESULT hr;
    if (!res) return E_INVALIDARG;
    *res = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    if (FAILED(impl->error_code)) { hr = impl->error_code; ReleaseSRWLockShared(&impl->lock); return hr; }
    hr = store_dup_hstring(impl->result, res);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IAsyncOperation_HSTRINGVtbl sah_vtbl =
{
    sah_QI, sah_AddRef, sah_Release, sah_GetIids, sah_GetRCN, sah_GetTL,
    sah_put_Completed, sah_get_Completed, sah_GetResults,
};

static HRESULT WINAPI sahi_QI(IAsyncInfo *i, REFIID iid, void **out) { return sah_QI(&sah_from_info(i)->IAsyncOperation_iface, iid, out); }
static ULONG WINAPI sahi_AddRef(IAsyncInfo *i) { return sah_AddRef(&sah_from_info(i)->IAsyncOperation_iface); }
static ULONG WINAPI sahi_Release(IAsyncInfo *i) { return sah_Release(&sah_from_info(i)->IAsyncOperation_iface); }
static HRESULT WINAPI sahi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return sah_GetIids(&sah_from_info(i)->IAsyncOperation_iface, c, id); }
static HRESULT WINAPI sahi_GetRCN(IAsyncInfo *i, HSTRING *n) { return sah_GetRCN(&sah_from_info(i)->IAsyncOperation_iface, n); }
static HRESULT WINAPI sahi_GetTL(IAsyncInfo *i, TrustLevel *l) { return sah_GetTL(&sah_from_info(i)->IAsyncOperation_iface, l); }
static HRESULT WINAPI sahi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = sah_from_info(i)->id; return S_OK; }
static HRESULT WINAPI sahi_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = sah_from_info(i)->status; return S_OK; }
static HRESULT WINAPI sahi_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = sah_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI sahi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI sahi_Close(IAsyncInfo *i)
{
    struct store_async_hstring *impl = sah_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl sahi_vtbl =
{
    sahi_QI, sahi_AddRef, sahi_Release, sahi_GetIids, sahi_GetRCN, sahi_GetTL,
    sahi_get_Id, sahi_get_Status, sahi_get_ErrorCode, sahi_Cancel, sahi_Close,
};

HRESULT store_async_hstring_create(HRESULT hr_res, HSTRING result, IAsyncOperation_HSTRING **out)
{
    struct store_async_hstring *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &sah_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &sahi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&store_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    if (SUCCEEDED(hr_res) && result)
        store_dup_hstring(result, &impl->result);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<boolean>
 * ===================================================================== */
struct store_async_bool
{
    IAsyncOperation_boolean IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_boolean *handler;
    boolean result;
};

static inline struct store_async_bool *sab_from_op(IAsyncOperation_boolean *i) { return CONTAINING_RECORD(i, struct store_async_bool, IAsyncOperation_iface); }
static inline struct store_async_bool *sab_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct store_async_bool, IAsyncInfo_iface); }

static HRESULT WINAPI sab_QI(IAsyncOperation_boolean *iface, REFIID iid, void **out)
{
    struct store_async_bool *impl = sab_from_op(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_boolean))
    {
        *out = &impl->IAsyncOperation_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sab_AddRef(IAsyncOperation_boolean *i) { return InterlockedIncrement(&sab_from_op(i)->ref); }
static ULONG WINAPI sab_Release(IAsyncOperation_boolean *i)
{
    struct store_async_bool *impl = sab_from_op(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI sab_GetIids(IAsyncOperation_boolean *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sab_GetRCN(IAsyncOperation_boolean *i, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.IAsyncOperation`1<Boolean>", n); }
static HRESULT WINAPI sab_GetTL(IAsyncOperation_boolean *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI sab_put_Completed(IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean *h)
{
    struct store_async_bool *impl = sab_from_op(i);
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = h;
    if (h) IAsyncOperationCompletedHandler_boolean_AddRef(h);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (h)
    {
        IAsyncOperation_boolean_AddRef(i);
        IAsyncOperationCompletedHandler_boolean_AddRef(h);
        IAsyncOperationCompletedHandler_boolean_Invoke(h, i, st);
        IAsyncOperationCompletedHandler_boolean_Release(h);
        IAsyncOperation_boolean_Release(i);
    }
    return S_OK;
}

static HRESULT WINAPI sab_get_Completed(IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean **h)
{
    struct store_async_bool *impl = sab_from_op(i);
    if (!h) return E_INVALIDARG;
    *h = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_boolean_AddRef(*h);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI sab_GetResults(IAsyncOperation_boolean *i, boolean *res)
{
    struct store_async_bool *impl = sab_from_op(i);
    HRESULT hr;
    if (!res) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    hr = impl->error_code;
    *res = impl->result;
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IAsyncOperation_booleanVtbl sab_vtbl =
{
    sab_QI, sab_AddRef, sab_Release, sab_GetIids, sab_GetRCN, sab_GetTL,
    sab_put_Completed, sab_get_Completed, sab_GetResults,
};

static HRESULT WINAPI sabi_QI(IAsyncInfo *i, REFIID iid, void **out) { return sab_QI(&sab_from_info(i)->IAsyncOperation_iface, iid, out); }
static ULONG WINAPI sabi_AddRef(IAsyncInfo *i) { return sab_AddRef(&sab_from_info(i)->IAsyncOperation_iface); }
static ULONG WINAPI sabi_Release(IAsyncInfo *i) { return sab_Release(&sab_from_info(i)->IAsyncOperation_iface); }
static HRESULT WINAPI sabi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return sab_GetIids(&sab_from_info(i)->IAsyncOperation_iface, c, id); }
static HRESULT WINAPI sabi_GetRCN(IAsyncInfo *i, HSTRING *n) { return sab_GetRCN(&sab_from_info(i)->IAsyncOperation_iface, n); }
static HRESULT WINAPI sabi_GetTL(IAsyncInfo *i, TrustLevel *l) { return sab_GetTL(&sab_from_info(i)->IAsyncOperation_iface, l); }
static HRESULT WINAPI sabi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = sab_from_info(i)->id; return S_OK; }
static HRESULT WINAPI sabi_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = sab_from_info(i)->status; return S_OK; }
static HRESULT WINAPI sabi_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = sab_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI sabi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI sabi_Close(IAsyncInfo *i)
{
    struct store_async_bool *impl = sab_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl sabi_vtbl =
{
    sabi_QI, sabi_AddRef, sabi_Release, sabi_GetIids, sabi_GetRCN, sabi_GetTL,
    sabi_get_Id, sabi_get_Status, sabi_get_ErrorCode, sabi_Cancel, sabi_Close,
};

HRESULT store_async_bool_create(HRESULT hr_res, boolean result, IAsyncOperation_boolean **out)
{
    struct store_async_bool *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &sab_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &sabi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&store_async_next_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = result;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<UINT32 / Enum>
 * ===================================================================== */
struct store_async_u32_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *put_Completed)(void *, IUnknown *);
    HRESULT (WINAPI *get_Completed)(void *, IUnknown **);
    HRESULT (WINAPI *GetResults)(void *, UINT32 *);
};

struct store_async_u32
{
    const struct store_async_u32_vtbl *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IID iid_op;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IUnknown *handler;
    UINT32 result;
};

static HRESULT WINAPI sau_QI(void *iface, REFIID iid, void **out)
{
    struct store_async_u32 *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_op))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sau_AddRef(void *iface) { return InterlockedIncrement(&((struct store_async_u32 *)iface)->ref); }
static ULONG WINAPI sau_Release(void *iface)
{
    struct store_async_u32 *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IUnknown_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sau_GetIids(void *iface, ULONG *c, IID **id)
{
    struct store_async_u32 *impl = iface;
    IID list[2] = { impl->iid_op, IID_IAsyncInfo };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sau_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.IAsyncOperation`1<UInt32>", n); }
static HRESULT WINAPI sau_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sau_put_Completed(void *iface, IUnknown *h)
{
    struct store_async_u32 *impl = iface;
    AsyncStatus st;

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = h;
    if (h) IUnknown_AddRef(h);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);

    if (h)
    {
        void **vtbl = *(void ***)h;
        IUnknown_AddRef((IUnknown *)iface);
        IUnknown_AddRef(h);
        ((store_async_invoke_fn)vtbl[3])(h, iface, st);
        IUnknown_Release(h);
        IUnknown_Release((IUnknown *)iface);
    }
    return S_OK;
}
static HRESULT WINAPI sau_get_Completed(void *iface, IUnknown **h)
{
    struct store_async_u32 *impl = iface;
    if (!h) return E_INVALIDARG;
    *h = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *h = impl->handler;
    if (*h) IUnknown_AddRef(*h);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI sau_GetResults(void *iface, UINT32 *res)
{
    struct store_async_u32 *impl = iface;
    HRESULT hr;
    if (!res) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    hr = impl->error_code;
    *res = impl->result;
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const struct store_async_u32_vtbl sau_vtbl =
{
    sau_QI, sau_AddRef, sau_Release, sau_GetIids, sau_GetRCN, sau_GetTL,
    sau_put_Completed, sau_get_Completed, sau_GetResults,
};

static inline struct store_async_u32 *sau_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct store_async_u32, IAsyncInfo_iface); }
static HRESULT WINAPI saui_QI(IAsyncInfo *i, REFIID iid, void **out) { return sau_QI(sau_from_info(i), iid, out); }
static ULONG WINAPI saui_AddRef(IAsyncInfo *i) { return sau_AddRef(sau_from_info(i)); }
static ULONG WINAPI saui_Release(IAsyncInfo *i) { return sau_Release(sau_from_info(i)); }
static HRESULT WINAPI saui_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return sau_GetIids(sau_from_info(i), c, id); }
static HRESULT WINAPI saui_GetRCN(IAsyncInfo *i, HSTRING *n) { return sau_GetRCN(sau_from_info(i), n); }
static HRESULT WINAPI saui_GetTL(IAsyncInfo *i, TrustLevel *l) { return sau_GetTL(sau_from_info(i), l); }
static HRESULT WINAPI saui_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = sau_from_info(i)->id; return S_OK; }
static HRESULT WINAPI saui_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = sau_from_info(i)->status; return S_OK; }
static HRESULT WINAPI saui_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = sau_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI saui_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI saui_Close(IAsyncInfo *i)
{
    struct store_async_u32 *impl = sau_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static const IAsyncInfoVtbl saui_vtbl =
{
    saui_QI, saui_AddRef, saui_Release, saui_GetIids, saui_GetRCN, saui_GetTL,
    saui_get_Id, saui_get_Status, saui_get_ErrorCode, saui_Cancel, saui_Close,
};

HRESULT store_async_uint32_create(REFIID iid_op, HRESULT hr_res, UINT32 result, void **out)
{
    struct store_async_u32 *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->vtbl = &sau_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &saui_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&store_async_next_id);
    impl->iid_op = *iid_op;
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = result;
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * IReference<UINT32>
 * ===================================================================== */
struct store_ref_u32
{
    IReference_UINT32 IReference_UINT32_iface;
    IUnknown *ftm;
    LONG ref;
    UINT32 value;
};

static inline struct store_ref_u32 *sru_from_iface(IReference_UINT32 *i)
{
    return CONTAINING_RECORD(i, struct store_ref_u32, IReference_UINT32_iface);
}

static HRESULT WINAPI sru_QI(IReference_UINT32 *iface, REFIID iid, void **out)
{
    struct store_ref_u32 *impl = sru_from_iface(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPropertyValue) ||
        IsEqualGUID(iid, &IID_IReference_UINT32))
    {
        *out = &impl->IReference_UINT32_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI sru_AddRef(IReference_UINT32 *i) { return InterlockedIncrement(&sru_from_iface(i)->ref); }
static ULONG WINAPI sru_Release(IReference_UINT32 *i)
{
    struct store_ref_u32 *impl = sru_from_iface(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}

static HRESULT WINAPI sru_GetIids(IReference_UINT32 *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IReference_UINT32 };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI sru_GetRCN(IReference_UINT32 *i, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.IReference`1<UInt32>", n); }
static HRESULT WINAPI sru_GetTL(IReference_UINT32 *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sru_get_Value(IReference_UINT32 *i, UINT32 *val)
{
    if (!val) return E_INVALIDARG;
    *val = sru_from_iface(i)->value;
    return S_OK;
}

static const IReference_UINT32Vtbl sru_vtbl =
{
    sru_QI, sru_AddRef, sru_Release, sru_GetIids, sru_GetRCN, sru_GetTL,
    sru_get_Value,
};

HRESULT store_ref_uint32_create(UINT32 value, IReference_UINT32 **out)
{
    struct store_ref_u32 *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IReference_UINT32_iface.lpVtbl = &sru_vtbl;
    impl->ref = 1;
    impl->value = value;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IReference_UINT32_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IReference_UINT32_iface;
    return S_OK;
}

/* =====================================================================
 * Generic IVectorView<Object*> + IIterable + IIterator
 * ===================================================================== */
struct obj_vec_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *GetAt)(void *, UINT32, IUnknown **);
    HRESULT (WINAPI *get_Size)(void *, UINT32 *);
    HRESULT (WINAPI *IndexOf)(void *, IUnknown *, UINT32 *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, UINT32, IUnknown **, UINT32 *);
};

struct obj_iterable_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *First)(void *, void **);
};

struct obj_iterator_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Current)(void *, IUnknown **);
    HRESULT (WINAPI *get_HasCurrent)(void *, boolean *);
    HRESULT (WINAPI *MoveNext)(void *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, IUnknown **, UINT32 *);
};

struct store_obj_vec
{
    const struct obj_vec_vtbl *vtbl;
    const struct obj_iterable_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_vec;
    IID iid_iter;
    IID iid_it;
    IUnknown **items;
    UINT32 count;
};

struct store_obj_it
{
    const struct obj_iterator_vtbl *vtbl;
    LONG ref;
    struct store_obj_vec *vec;
    UINT32 pos;
};

static HRESULT WINAPI soit_QI(void *iface, REFIID iid, void **out)
{
    struct store_obj_it *it = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &it->vec->iid_it))
    {
        *out = it;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI soit_AddRef(void *iface) { return InterlockedIncrement(&((struct store_obj_it *)iface)->ref); }
static ULONG WINAPI soit_Release(void *iface)
{
    struct store_obj_it *it = iface;
    ULONG ref = InterlockedDecrement(&it->ref);
    if (!ref)
    {
        it->vec->vtbl->Release(it->vec);
        free(it);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI soit_GetIids(void *iface, ULONG *c, IID **id)
{
    struct store_obj_it *it = iface;
    return store_alloc_iids(&it->vec->iid_it, 1, c, id);
}
static HRESULT WINAPI soit_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1", n); }
static HRESULT WINAPI soit_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI soit_get_Current(void *iface, IUnknown **val)
{
    struct store_obj_it *it = iface;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (it->pos >= it->vec->count) return E_BOUNDS;
    *val = it->vec->items[it->pos];
    if (*val) IUnknown_AddRef(*val);
    return S_OK;
}
static HRESULT WINAPI soit_get_HasCurrent(void *iface, boolean *has)
{
    struct store_obj_it *it = iface;
    if (!has) return E_INVALIDARG;
    *has = it->pos < it->vec->count;
    return S_OK;
}
static HRESULT WINAPI soit_MoveNext(void *iface, boolean *has)
{
    struct store_obj_it *it = iface;
    if (!has) return E_INVALIDARG;
    if (it->pos < it->vec->count) it->pos++;
    *has = it->pos < it->vec->count;
    return S_OK;
}
static HRESULT WINAPI soit_GetMany(void *iface, UINT32 cap, IUnknown **buf, UINT32 *actual)
{
    struct store_obj_it *it = iface;
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && it->pos < it->vec->count)
    {
        buf[n] = it->vec->items[it->pos];
        if (buf[n]) IUnknown_AddRef(buf[n]);
        it->pos++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct obj_iterator_vtbl soit_vtbl =
{
    soit_QI, soit_AddRef, soit_Release, soit_GetIids, soit_GetRCN, soit_GetTL,
    soit_get_Current, soit_get_HasCurrent, soit_MoveNext, soit_GetMany,
};

static HRESULT WINAPI sov_QI(void *iface, REFIID iid, void **out)
{
    struct store_obj_vec *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_vec))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &impl->iid_iter))
    {
        *out = &impl->iter_vtbl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sov_AddRef(void *iface) { return InterlockedIncrement(&((struct store_obj_vec *)iface)->ref); }
static ULONG WINAPI sov_Release(void *iface)
{
    struct store_obj_vec *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 i;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (i = 0; i < impl->count; i++)
            if (impl->items[i]) IUnknown_Release(impl->items[i]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI sov_GetIids(void *iface, ULONG *c, IID **id)
{
    struct store_obj_vec *impl = iface;
    IID list[2] = { impl->iid_vec, impl->iid_iter };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI sov_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1", n); }
static HRESULT WINAPI sov_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sov_GetAt(void *iface, UINT32 idx, IUnknown **val)
{
    struct store_obj_vec *impl = iface;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (idx >= impl->count) return E_BOUNDS;
    *val = impl->items[idx];
    if (*val) IUnknown_AddRef(*val);
    return S_OK;
}
static HRESULT WINAPI sov_get_Size(void *iface, UINT32 *sz)
{
    if (!sz) return E_INVALIDARG;
    *sz = ((struct store_obj_vec *)iface)->count;
    return S_OK;
}
static HRESULT WINAPI sov_IndexOf(void *iface, IUnknown *item, UINT32 *idx, boolean *found)
{
    struct store_obj_vec *impl = iface;
    UINT32 i;
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == item)
        {
            *idx = i;
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}
static HRESULT WINAPI sov_GetMany(void *iface, UINT32 start, UINT32 cap, IUnknown **buf, UINT32 *actual)
{
    struct store_obj_vec *impl = iface;
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        buf[n] = impl->items[start + n];
        if (buf[n]) IUnknown_AddRef(buf[n]);
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct obj_vec_vtbl sov_vtbl =
{
    sov_QI, sov_AddRef, sov_Release, sov_GetIids, sov_GetRCN, sov_GetTL,
    sov_GetAt, sov_get_Size, sov_IndexOf, sov_GetMany,
};

static inline struct store_obj_vec *sov_from_iter(void *i) { return CONTAINING_RECORD(i, struct store_obj_vec, iter_vtbl); }
static HRESULT WINAPI sovi_QI(void *i, REFIID iid, void **out) { return sov_QI(sov_from_iter(i), iid, out); }
static ULONG WINAPI sovi_AddRef(void *i) { return sov_AddRef(sov_from_iter(i)); }
static ULONG WINAPI sovi_Release(void *i) { return sov_Release(sov_from_iter(i)); }
static HRESULT WINAPI sovi_GetIids(void *i, ULONG *c, IID **id) { return sov_GetIids(sov_from_iter(i), c, id); }
static HRESULT WINAPI sovi_GetRCN(void *i, HSTRING *n) { return sov_GetRCN(sov_from_iter(i), n); }
static HRESULT WINAPI sovi_GetTL(void *i, TrustLevel *l) { return sov_GetTL(sov_from_iter(i), l); }
static HRESULT WINAPI sovi_First(void *i, void **out)
{
    struct store_obj_vec *vec = sov_from_iter(i);
    struct store_obj_it *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->vtbl = &soit_vtbl;
    it->ref = 1;
    it->vec = vec;
    sov_AddRef(vec);
    InterlockedIncrement(&store_module_ref);
    *out = it;
    return S_OK;
}

static const struct obj_iterable_vtbl sovi_vtbl =
{
    sovi_QI, sovi_AddRef, sovi_Release, sovi_GetIids, sovi_GetRCN, sovi_GetTL,
    sovi_First,
};

HRESULT store_vector_view_obj_create(REFIID iid_vec, REFIID iid_iter, REFIID iid_it,
        IUnknown * const *items, UINT32 count, void **out)
{
    struct store_obj_vec *impl;
    UINT32 i;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->vtbl = &sov_vtbl;
    impl->iter_vtbl = &sovi_vtbl;
    impl->ref = 1;
    impl->iid_vec = *iid_vec;
    impl->iid_iter = *iid_iter;
    impl->iid_it = *iid_it;
    if (count)
    {
        if (!(impl->items = calloc(count, sizeof(*impl->items))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            impl->items[i] = items[i];
            if (items[i]) IUnknown_AddRef(items[i]);
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Generic IVectorView<UINT32 / Enum> + IIterable + IIterator
 * ===================================================================== */
struct u32_vec_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *GetAt)(void *, UINT32, UINT32 *);
    HRESULT (WINAPI *get_Size)(void *, UINT32 *);
    HRESULT (WINAPI *IndexOf)(void *, UINT32, UINT32 *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, UINT32, UINT32 *, UINT32 *);
};

struct u32_iterator_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Current)(void *, UINT32 *);
    HRESULT (WINAPI *get_HasCurrent)(void *, boolean *);
    HRESULT (WINAPI *MoveNext)(void *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, UINT32 *, UINT32 *);
};

struct store_u32_vec
{
    const struct u32_vec_vtbl *vtbl;
    const struct obj_iterable_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_vec;
    IID iid_iter;
    IID iid_it;
    UINT32 *items;
    UINT32 count;
};

struct store_u32_it
{
    const struct u32_iterator_vtbl *vtbl;
    LONG ref;
    struct store_u32_vec *vec;
    UINT32 pos;
};

static HRESULT WINAPI suit_QI(void *iface, REFIID iid, void **out)
{
    struct store_u32_it *it = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &it->vec->iid_it))
    {
        *out = it;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI suit_AddRef(void *iface) { return InterlockedIncrement(&((struct store_u32_it *)iface)->ref); }
static ULONG WINAPI suit_Release(void *iface)
{
    struct store_u32_it *it = iface;
    ULONG ref = InterlockedDecrement(&it->ref);
    if (!ref)
    {
        it->vec->vtbl->Release(it->vec);
        free(it);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI suit_GetIids(void *iface, ULONG *c, IID **id) { return store_alloc_iids(&((struct store_u32_it *)iface)->vec->iid_it, 1, c, id); }
static HRESULT WINAPI suit_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1", n); }
static HRESULT WINAPI suit_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI suit_get_Current(void *iface, UINT32 *val)
{
    struct store_u32_it *it = iface;
    if (!val) return E_INVALIDARG;
    if (it->pos >= it->vec->count) return E_BOUNDS;
    *val = it->vec->items[it->pos];
    return S_OK;
}
static HRESULT WINAPI suit_get_HasCurrent(void *iface, boolean *has)
{
    struct store_u32_it *it = iface;
    if (!has) return E_INVALIDARG;
    *has = it->pos < it->vec->count;
    return S_OK;
}
static HRESULT WINAPI suit_MoveNext(void *iface, boolean *has)
{
    struct store_u32_it *it = iface;
    if (!has) return E_INVALIDARG;
    if (it->pos < it->vec->count) it->pos++;
    *has = it->pos < it->vec->count;
    return S_OK;
}
static HRESULT WINAPI suit_GetMany(void *iface, UINT32 cap, UINT32 *buf, UINT32 *actual)
{
    struct store_u32_it *it = iface;
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && it->pos < it->vec->count)
        buf[n++] = it->vec->items[it->pos++];
    *actual = n;
    return S_OK;
}

static const struct u32_iterator_vtbl suit_vtbl =
{
    suit_QI, suit_AddRef, suit_Release, suit_GetIids, suit_GetRCN, suit_GetTL,
    suit_get_Current, suit_get_HasCurrent, suit_MoveNext, suit_GetMany,
};

static HRESULT WINAPI suv_QI(void *iface, REFIID iid, void **out)
{
    struct store_u32_vec *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_vec))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &impl->iid_iter))
    {
        *out = &impl->iter_vtbl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI suv_AddRef(void *iface) { return InterlockedIncrement(&((struct store_u32_vec *)iface)->ref); }
static ULONG WINAPI suv_Release(void *iface)
{
    struct store_u32_vec *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI suv_GetIids(void *iface, ULONG *c, IID **id)
{
    struct store_u32_vec *impl = iface;
    IID list[2] = { impl->iid_vec, impl->iid_iter };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI suv_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1", n); }
static HRESULT WINAPI suv_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI suv_GetAt(void *iface, UINT32 idx, UINT32 *val)
{
    struct store_u32_vec *impl = iface;
    if (!val) return E_INVALIDARG;
    if (idx >= impl->count) return E_BOUNDS;
    *val = impl->items[idx];
    return S_OK;
}
static HRESULT WINAPI suv_get_Size(void *iface, UINT32 *sz)
{
    if (!sz) return E_INVALIDARG;
    *sz = ((struct store_u32_vec *)iface)->count;
    return S_OK;
}
static HRESULT WINAPI suv_IndexOf(void *iface, UINT32 item, UINT32 *idx, boolean *found)
{
    struct store_u32_vec *impl = iface;
    UINT32 i;
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0;
    *found = FALSE;
    for (i = 0; i < impl->count; i++)
    {
        if (impl->items[i] == item) { *idx = i; *found = TRUE; break; }
    }
    return S_OK;
}
static HRESULT WINAPI suv_GetMany(void *iface, UINT32 start, UINT32 cap, UINT32 *buf, UINT32 *actual)
{
    struct store_u32_vec *impl = iface;
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        buf[n] = impl->items[start + n];
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct u32_vec_vtbl suv_vtbl =
{
    suv_QI, suv_AddRef, suv_Release, suv_GetIids, suv_GetRCN, suv_GetTL,
    suv_GetAt, suv_get_Size, suv_IndexOf, suv_GetMany,
};

static inline struct store_u32_vec *suv_from_iter(void *i) { return CONTAINING_RECORD(i, struct store_u32_vec, iter_vtbl); }
static HRESULT WINAPI suvi_QI(void *i, REFIID iid, void **out) { return suv_QI(suv_from_iter(i), iid, out); }
static ULONG WINAPI suvi_AddRef(void *i) { return suv_AddRef(suv_from_iter(i)); }
static ULONG WINAPI suvi_Release(void *i) { return suv_Release(suv_from_iter(i)); }
static HRESULT WINAPI suvi_GetIids(void *i, ULONG *c, IID **id) { return suv_GetIids(suv_from_iter(i), c, id); }
static HRESULT WINAPI suvi_GetRCN(void *i, HSTRING *n) { return suv_GetRCN(suv_from_iter(i), n); }
static HRESULT WINAPI suvi_GetTL(void *i, TrustLevel *l) { return suv_GetTL(suv_from_iter(i), l); }
static HRESULT WINAPI suvi_First(void *i, void **out)
{
    struct store_u32_vec *vec = suv_from_iter(i);
    struct store_u32_it *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->vtbl = &suit_vtbl;
    it->ref = 1;
    it->vec = vec;
    suv_AddRef(vec);
    InterlockedIncrement(&store_module_ref);
    *out = it;
    return S_OK;
}
static const struct obj_iterable_vtbl suvi_vtbl =
{
    suvi_QI, suvi_AddRef, suvi_Release, suvi_GetIids, suvi_GetRCN, suvi_GetTL,
    suvi_First,
};

HRESULT store_vector_view_uint32_create(REFIID iid_vec, REFIID iid_iter, REFIID iid_it,
        const UINT32 *items, UINT32 count, void **out)
{
    struct store_u32_vec *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->vtbl = &suv_vtbl;
    impl->iter_vtbl = &suvi_vtbl;
    impl->ref = 1;
    impl->iid_vec = *iid_vec;
    impl->iid_iter = *iid_iter;
    impl->iid_it = *iid_it;
    if (count)
    {
        if (!(impl->items = malloc(count * sizeof(UINT32))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        memcpy(impl->items, items, count * sizeof(UINT32));
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * IVectorView<HSTRING> & IVector<HSTRING>
 * ===================================================================== */
struct store_hstr_vec
{
    IVectorView_HSTRING IVectorView_HSTRING_iface;
    IVector_HSTRING IVector_HSTRING_iface;
    IIterable_HSTRING IIterable_HSTRING_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    BOOL is_mutable;
    HSTRING *items;
    UINT32 count;
    UINT32 cap;
};

struct store_hstr_it
{
    IIterator_HSTRING IIterator_HSTRING_iface;
    LONG ref;
    struct store_hstr_vec *vec;
    UINT32 pos;
};

static inline struct store_hstr_it *shit_from(IIterator_HSTRING *i) { return CONTAINING_RECORD(i, struct store_hstr_it, IIterator_HSTRING_iface); }

static HRESULT WINAPI shit_QI(IIterator_HSTRING *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_HSTRING))
    {
        *out = iface;
        IIterator_HSTRING_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI shit_AddRef(IIterator_HSTRING *i) { return InterlockedIncrement(&shit_from(i)->ref); }
static ULONG WINAPI shit_Release(IIterator_HSTRING *i)
{
    struct store_hstr_it *it = shit_from(i);
    ULONG ref = InterlockedDecrement(&it->ref);
    if (!ref)
    {
        IVectorView_HSTRING_Release(&it->vec->IVectorView_HSTRING_iface);
        free(it);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI shit_GetIids(IIterator_HSTRING *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IIterator_HSTRING };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI shit_GetRCN(IIterator_HSTRING *i, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1<String>", n); }
static HRESULT WINAPI shit_GetTL(IIterator_HSTRING *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI shit_get_Current(IIterator_HSTRING *i, HSTRING *val)
{
    struct store_hstr_it *it = shit_from(i);
    HRESULT hr = E_BOUNDS;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    AcquireSRWLockShared(&it->vec->lock);
    if (it->pos < it->vec->count) hr = store_dup_hstring(it->vec->items[it->pos], val);
    ReleaseSRWLockShared(&it->vec->lock);
    return hr;
}
static HRESULT WINAPI shit_get_HasCurrent(IIterator_HSTRING *i, boolean *has)
{
    struct store_hstr_it *it = shit_from(i);
    if (!has) return E_INVALIDARG;
    AcquireSRWLockShared(&it->vec->lock);
    *has = it->pos < it->vec->count;
    ReleaseSRWLockShared(&it->vec->lock);
    return S_OK;
}
static HRESULT WINAPI shit_MoveNext(IIterator_HSTRING *i, boolean *has)
{
    struct store_hstr_it *it = shit_from(i);
    if (!has) return E_INVALIDARG;
    AcquireSRWLockShared(&it->vec->lock);
    if (it->pos < it->vec->count) it->pos++;
    *has = it->pos < it->vec->count;
    ReleaseSRWLockShared(&it->vec->lock);
    return S_OK;
}
static HRESULT WINAPI shit_GetMany(IIterator_HSTRING *i, UINT32 cap, HSTRING *buf, UINT32 *actual)
{
    struct store_hstr_it *it = shit_from(i);
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    AcquireSRWLockShared(&it->vec->lock);
    while (n < cap && it->pos < it->vec->count)
    {
        store_dup_hstring(it->vec->items[it->pos], &buf[n]);
        it->pos++;
        n++;
    }
    ReleaseSRWLockShared(&it->vec->lock);
    *actual = n;
    return S_OK;
}
static const IIterator_HSTRINGVtbl shit_vtbl =
{
    shit_QI, shit_AddRef, shit_Release, shit_GetIids, shit_GetRCN, shit_GetTL,
    shit_get_Current, shit_get_HasCurrent, shit_MoveNext, shit_GetMany,
};

static inline struct store_hstr_vec *shv_from_view(IVectorView_HSTRING *i) { return CONTAINING_RECORD(i, struct store_hstr_vec, IVectorView_HSTRING_iface); }
static inline struct store_hstr_vec *shv_from_vec(IVector_HSTRING *i) { return CONTAINING_RECORD(i, struct store_hstr_vec, IVector_HSTRING_iface); }
static inline struct store_hstr_vec *shv_from_iter(IIterable_HSTRING *i) { return CONTAINING_RECORD(i, struct store_hstr_vec, IIterable_HSTRING_iface); }

static HRESULT WINAPI shv_QI(IVectorView_HSTRING *iface, REFIID iid, void **out)
{
    struct store_hstr_vec *impl = shv_from_view(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject))
    {
        *out = impl->is_mutable ? (void *)&impl->IVector_HSTRING_iface : (void *)&impl->IVectorView_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IVectorView_HSTRING))
    {
        *out = &impl->IVectorView_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (impl->is_mutable && IsEqualGUID(iid, &IID_IVector_HSTRING))
    {
        *out = &impl->IVector_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_HSTRING))
    {
        *out = &impl->IIterable_HSTRING_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI shv_AddRef(IVectorView_HSTRING *i) { return InterlockedIncrement(&shv_from_view(i)->ref); }
static ULONG WINAPI shv_Release(IVectorView_HSTRING *i)
{
    struct store_hstr_vec *impl = shv_from_view(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++) WindowsDeleteString(impl->items[k]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI shv_GetIids(IVectorView_HSTRING *i, ULONG *c, IID **id)
{
    struct store_hstr_vec *impl = shv_from_view(i);
    const IID list_mut[3] = { IID_IVector_HSTRING, IID_IVectorView_HSTRING, IID_IIterable_HSTRING };
    const IID list_ro[2] = { IID_IVectorView_HSTRING, IID_IIterable_HSTRING };
    return impl->is_mutable ? store_alloc_iids(list_mut, 3, c, id) : store_alloc_iids(list_ro, 2, c, id);
}
static HRESULT WINAPI shv_GetRCN(IVectorView_HSTRING *i, HSTRING *n)
{
    return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1<String>", n);
}
static HRESULT WINAPI shv_GetTL(IVectorView_HSTRING *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI shv_GetAt(IVectorView_HSTRING *i, UINT32 idx, HSTRING *val)
{
    struct store_hstr_vec *impl = shv_from_view(i);
    HRESULT hr = E_BOUNDS;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (idx < impl->count) hr = store_dup_hstring(impl->items[idx], val);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI shv_get_Size(IVectorView_HSTRING *i, UINT32 *sz)
{
    struct store_hstr_vec *impl = shv_from_view(i);
    if (!sz) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *sz = impl->count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shv_IndexOf(IVectorView_HSTRING *i, HSTRING item, UINT32 *idx, boolean *found)
{
    struct store_hstr_vec *impl = shv_from_view(i);
    UINT32 k;
    INT32 cmp;
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0;
    *found = FALSE;
    AcquireSRWLockShared(&impl->lock);
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->items[k], item, &cmp)) && cmp == 0)
        {
            *idx = k;
            *found = TRUE;
            break;
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shv_GetMany(IVectorView_HSTRING *i, UINT32 start, UINT32 cap, HSTRING *buf, UINT32 *actual)
{
    struct store_hstr_vec *impl = shv_from_view(i);
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    while (n < cap && start + n < impl->count)
    {
        store_dup_hstring(impl->items[start + n], &buf[n]);
        n++;
    }
    ReleaseSRWLockShared(&impl->lock);
    *actual = n;
    return S_OK;
}

static const IVectorView_HSTRINGVtbl shv_view_vtbl =
{
    shv_QI, shv_AddRef, shv_Release, shv_GetIids, shv_GetRCN, shv_GetTL,
    shv_GetAt, shv_get_Size, shv_IndexOf, shv_GetMany,
};

static HRESULT WINAPI shvm_QI(IVector_HSTRING *i, REFIID iid, void **out) { return shv_QI(&shv_from_vec(i)->IVectorView_HSTRING_iface, iid, out); }
static ULONG WINAPI shvm_AddRef(IVector_HSTRING *i) { return shv_AddRef(&shv_from_vec(i)->IVectorView_HSTRING_iface); }
static ULONG WINAPI shvm_Release(IVector_HSTRING *i) { return shv_Release(&shv_from_vec(i)->IVectorView_HSTRING_iface); }
static HRESULT WINAPI shvm_GetIids(IVector_HSTRING *i, ULONG *c, IID **id) { return shv_GetIids(&shv_from_vec(i)->IVectorView_HSTRING_iface, c, id); }
static HRESULT WINAPI shvm_GetRCN(IVector_HSTRING *i, HSTRING *n) { return shv_GetRCN(&shv_from_vec(i)->IVectorView_HSTRING_iface, n); }
static HRESULT WINAPI shvm_GetTL(IVector_HSTRING *i, TrustLevel *l) { return shv_GetTL(&shv_from_vec(i)->IVectorView_HSTRING_iface, l); }
static HRESULT WINAPI shvm_GetAt(IVector_HSTRING *i, UINT32 idx, HSTRING *v) { return shv_GetAt(&shv_from_vec(i)->IVectorView_HSTRING_iface, idx, v); }
static HRESULT WINAPI shvm_get_Size(IVector_HSTRING *i, UINT32 *s) { return shv_get_Size(&shv_from_vec(i)->IVectorView_HSTRING_iface, s); }
static HRESULT WINAPI shvm_GetView(IVector_HSTRING *i, IVectorView_HSTRING **view)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    HRESULT hr;
    AcquireSRWLockShared(&impl->lock);
    hr = store_vector_view_hstring_create(impl->items, impl->count, view);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI shvm_IndexOf(IVector_HSTRING *i, HSTRING item, UINT32 *idx, boolean *f) { return shv_IndexOf(&shv_from_vec(i)->IVectorView_HSTRING_iface, item, idx, f); }
static HRESULT WINAPI shvm_SetAt(IVector_HSTRING *i, UINT32 idx, HSTRING val)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    HSTRING dup = NULL;
    if (FAILED(store_dup_hstring(val, &dup))) return E_OUTOFMEMORY;
    AcquireSRWLockExclusive(&impl->lock);
    if (idx >= impl->count) { ReleaseSRWLockExclusive(&impl->lock); WindowsDeleteString(dup); return E_BOUNDS; }
    WindowsDeleteString(impl->items[idx]);
    impl->items[idx] = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shvm_InsertAt(IVector_HSTRING *i, UINT32 idx, HSTRING val)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    HSTRING dup = NULL;
    if (FAILED(store_dup_hstring(val, &dup))) return E_OUTOFMEMORY;
    AcquireSRWLockExclusive(&impl->lock);
    if (idx > impl->count) { ReleaseSRWLockExclusive(&impl->lock); WindowsDeleteString(dup); return E_BOUNDS; }
    if (impl->count == impl->cap)
    {
        UINT32 new_cap = impl->cap ? impl->cap * 2 : 8;
        HSTRING *nitems = realloc(impl->items, new_cap * sizeof(HSTRING));
        if (!nitems) { ReleaseSRWLockExclusive(&impl->lock); WindowsDeleteString(dup); return E_OUTOFMEMORY; }
        impl->items = nitems;
        impl->cap = new_cap;
    }
    if (idx < impl->count)
        memmove(&impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(HSTRING));
    impl->items[idx] = dup;
    impl->count++;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shvm_RemoveAt(IVector_HSTRING *i, UINT32 idx)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (idx >= impl->count) { ReleaseSRWLockExclusive(&impl->lock); return E_BOUNDS; }
    WindowsDeleteString(impl->items[idx]);
    if (idx + 1 < impl->count)
        memmove(&impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(HSTRING));
    impl->count--;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shvm_Append(IVector_HSTRING *i, HSTRING val)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    return shvm_InsertAt(i, impl->count, val);
}
static HRESULT WINAPI shvm_RemoveAtEnd(IVector_HSTRING *i)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->count) { ReleaseSRWLockExclusive(&impl->lock); return E_BOUNDS; }
    WindowsDeleteString(impl->items[--impl->count]);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shvm_Clear(IVector_HSTRING *i)
{
    struct store_hstr_vec *impl = shv_from_vec(i);
    UINT32 k;
    AcquireSRWLockExclusive(&impl->lock);
    for (k = 0; k < impl->count; k++) WindowsDeleteString(impl->items[k]);
    impl->count = 0;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI shvm_GetMany(IVector_HSTRING *i, UINT32 start, UINT32 cap, HSTRING *buf, UINT32 *actual)
{
    return shv_GetMany(&shv_from_vec(i)->IVectorView_HSTRING_iface, start, cap, buf, actual);
}
static HRESULT WINAPI shvm_ReplaceAll(IVector_HSTRING *i, UINT32 count, HSTRING *items)
{
    UINT32 k;
    HRESULT hr = shvm_Clear(i);
    if (FAILED(hr)) return hr;
    for (k = 0; k < count; k++)
    {
        hr = shvm_Append(i, items[k]);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}

static const IVector_HSTRINGVtbl shv_vec_vtbl =
{
    shvm_QI, shvm_AddRef, shvm_Release, shvm_GetIids, shvm_GetRCN, shvm_GetTL,
    shvm_GetAt, shvm_get_Size, shvm_GetView, shvm_IndexOf, shvm_SetAt, shvm_InsertAt,
    shvm_RemoveAt, shvm_Append, shvm_RemoveAtEnd, shvm_Clear, shvm_GetMany, shvm_ReplaceAll,
};

static HRESULT WINAPI shvi_QI(IIterable_HSTRING *i, REFIID iid, void **out) { return shv_QI(&shv_from_iter(i)->IVectorView_HSTRING_iface, iid, out); }
static ULONG WINAPI shvi_AddRef(IIterable_HSTRING *i) { return shv_AddRef(&shv_from_iter(i)->IVectorView_HSTRING_iface); }
static ULONG WINAPI shvi_Release(IIterable_HSTRING *i) { return shv_Release(&shv_from_iter(i)->IVectorView_HSTRING_iface); }
static HRESULT WINAPI shvi_GetIids(IIterable_HSTRING *i, ULONG *c, IID **id) { return shv_GetIids(&shv_from_iter(i)->IVectorView_HSTRING_iface, c, id); }
static HRESULT WINAPI shvi_GetRCN(IIterable_HSTRING *i, HSTRING *n) { return shv_GetRCN(&shv_from_iter(i)->IVectorView_HSTRING_iface, n); }
static HRESULT WINAPI shvi_GetTL(IIterable_HSTRING *i, TrustLevel *l) { return shv_GetTL(&shv_from_iter(i)->IVectorView_HSTRING_iface, l); }
static HRESULT WINAPI shvi_First(IIterable_HSTRING *i, IIterator_HSTRING **out)
{
    struct store_hstr_vec *vec = shv_from_iter(i);
    struct store_hstr_it *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_HSTRING_iface.lpVtbl = &shit_vtbl;
    it->ref = 1;
    it->vec = vec;
    shv_AddRef(&vec->IVectorView_HSTRING_iface);
    InterlockedIncrement(&store_module_ref);
    *out = &it->IIterator_HSTRING_iface;
    return S_OK;
}
static const IIterable_HSTRINGVtbl shv_iter_vtbl =
{
    shvi_QI, shvi_AddRef, shvi_Release, shvi_GetIids, shvi_GetRCN, shvi_GetTL,
    shvi_First,
};

static HRESULT store_hstr_vec_create_internal(const HSTRING *items, UINT32 count, BOOL is_mutable,
        struct store_hstr_vec **out)
{
    struct store_hstr_vec *impl;
    UINT32 k;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVectorView_HSTRING_iface.lpVtbl = &shv_view_vtbl;
    impl->IVector_HSTRING_iface.lpVtbl = &shv_vec_vtbl;
    impl->IIterable_HSTRING_iface.lpVtbl = &shv_iter_vtbl;
    impl->ref = 1;
    impl->is_mutable = is_mutable;
    InitializeSRWLock(&impl->lock);
    if (count)
    {
        if (!(impl->items = calloc(count, sizeof(HSTRING))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        impl->cap = count;
        for (k = 0; k < count; k++)
            store_dup_hstring(items[k], &impl->items[k]);
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_HSTRING_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}

HRESULT store_vector_view_hstring_create(const HSTRING *items, UINT32 count, IVectorView_HSTRING **out)
{
    struct store_hstr_vec *impl;
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    if (FAILED(hr = store_hstr_vec_create_internal(items, count, FALSE, &impl))) return hr;
    *out = &impl->IVectorView_HSTRING_iface;
    return S_OK;
}

HRESULT store_vector_hstring_create(IVector_HSTRING **out)
{
    struct store_hstr_vec *impl;
    HRESULT hr;
    if (!out) return E_INVALIDARG;
    if (FAILED(hr = store_hstr_vec_create_internal(NULL, 0, TRUE, &impl))) return hr;
    *out = &impl->IVector_HSTRING_iface;
    return S_OK;
}

/* =====================================================================
 * IVectorView<StorePackageUpdateStatus>
 * ===================================================================== */
struct store_status_vec
{
    IVectorView_StorePackageUpdateStatus IVectorView_iface;
    IIterable_StorePackageUpdateStatus IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    StorePackageUpdateStatus *items;
    UINT32 count;
};

struct store_status_it
{
    IIterator_StorePackageUpdateStatus IIterator_iface;
    LONG ref;
    struct store_status_vec *vec;
    UINT32 pos;
};

static inline struct store_status_it *ssit_from(IIterator_StorePackageUpdateStatus *i) { return CONTAINING_RECORD(i, struct store_status_it, IIterator_iface); }
static HRESULT WINAPI ssit_QI(IIterator_StorePackageUpdateStatus *iface, REFIID iid, void **out)
{
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_StorePackageUpdateStatus))
    {
        *out = iface;
        IIterator_StorePackageUpdateStatus_AddRef(iface);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ssit_AddRef(IIterator_StorePackageUpdateStatus *i) { return InterlockedIncrement(&ssit_from(i)->ref); }
static ULONG WINAPI ssit_Release(IIterator_StorePackageUpdateStatus *i)
{
    struct store_status_it *it = ssit_from(i);
    ULONG ref = InterlockedDecrement(&it->ref);
    if (!ref)
    {
        IVectorView_StorePackageUpdateStatus_Release(&it->vec->IVectorView_iface);
        free(it);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI ssit_GetIids(IIterator_StorePackageUpdateStatus *i, ULONG *c, IID **id)
{
    const IID list[1] = { IID_IIterator_StorePackageUpdateStatus };
    return store_alloc_iids(list, 1, c, id);
}
static HRESULT WINAPI ssit_GetRCN(IIterator_StorePackageUpdateStatus *i, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1", n); }
static HRESULT WINAPI ssit_GetTL(IIterator_StorePackageUpdateStatus *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ssit_get_Current(IIterator_StorePackageUpdateStatus *i, StorePackageUpdateStatus *val)
{
    struct store_status_it *it = ssit_from(i);
    if (!val) return E_INVALIDARG;
    if (it->pos >= it->vec->count) return E_BOUNDS;
    *val = it->vec->items[it->pos];
    store_dup_hstring(it->vec->items[it->pos].PackageFamilyName, &val->PackageFamilyName);
    return S_OK;
}
static HRESULT WINAPI ssit_get_HasCurrent(IIterator_StorePackageUpdateStatus *i, boolean *has)
{
    struct store_status_it *it = ssit_from(i);
    if (!has) return E_INVALIDARG;
    *has = it->pos < it->vec->count;
    return S_OK;
}
static HRESULT WINAPI ssit_MoveNext(IIterator_StorePackageUpdateStatus *i, boolean *has)
{
    struct store_status_it *it = ssit_from(i);
    if (!has) return E_INVALIDARG;
    if (it->pos < it->vec->count) it->pos++;
    *has = it->pos < it->vec->count;
    return S_OK;
}
static HRESULT WINAPI ssit_GetMany(IIterator_StorePackageUpdateStatus *i, UINT32 cap, StorePackageUpdateStatus *buf, UINT32 *actual)
{
    struct store_status_it *it = ssit_from(i);
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && it->pos < it->vec->count)
    {
        buf[n] = it->vec->items[it->pos];
        store_dup_hstring(it->vec->items[it->pos].PackageFamilyName, &buf[n].PackageFamilyName);
        it->pos++;
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IIterator_StorePackageUpdateStatusVtbl ssit_vtbl =
{
    ssit_QI, ssit_AddRef, ssit_Release, ssit_GetIids, ssit_GetRCN, ssit_GetTL,
    ssit_get_Current, ssit_get_HasCurrent, ssit_MoveNext, ssit_GetMany,
};

static inline struct store_status_vec *ssv_from(IVectorView_StorePackageUpdateStatus *i) { return CONTAINING_RECORD(i, struct store_status_vec, IVectorView_iface); }
static inline struct store_status_vec *ssv_from_iter(IIterable_StorePackageUpdateStatus *i) { return CONTAINING_RECORD(i, struct store_status_vec, IIterable_iface); }

static HRESULT WINAPI ssv_QI(IVectorView_StorePackageUpdateStatus *iface, REFIID iid, void **out)
{
    struct store_status_vec *impl = ssv_from(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_StorePackageUpdateStatus))
    {
        *out = &impl->IVectorView_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_StorePackageUpdateStatus))
    {
        *out = &impl->IIterable_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ssv_AddRef(IVectorView_StorePackageUpdateStatus *i) { return InterlockedIncrement(&ssv_from(i)->ref); }
static ULONG WINAPI ssv_Release(IVectorView_StorePackageUpdateStatus *i)
{
    struct store_status_vec *impl = ssv_from(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++) WindowsDeleteString(impl->items[k].PackageFamilyName);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI ssv_GetIids(IVectorView_StorePackageUpdateStatus *i, ULONG *c, IID **id)
{
    const IID list[2] = { IID_IVectorView_StorePackageUpdateStatus, IID_IIterable_StorePackageUpdateStatus };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI ssv_GetRCN(IVectorView_StorePackageUpdateStatus *i, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IVectorView`1", n); }
static HRESULT WINAPI ssv_GetTL(IVectorView_StorePackageUpdateStatus *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ssv_GetAt(IVectorView_StorePackageUpdateStatus *i, UINT32 idx, StorePackageUpdateStatus *val)
{
    struct store_status_vec *impl = ssv_from(i);
    if (!val) return E_INVALIDARG;
    if (idx >= impl->count) return E_BOUNDS;
    *val = impl->items[idx];
    store_dup_hstring(impl->items[idx].PackageFamilyName, &val->PackageFamilyName);
    return S_OK;
}
static HRESULT WINAPI ssv_get_Size(IVectorView_StorePackageUpdateStatus *i, UINT32 *sz)
{
    if (!sz) return E_INVALIDARG;
    *sz = ssv_from(i)->count;
    return S_OK;
}
static HRESULT WINAPI ssv_IndexOf(IVectorView_StorePackageUpdateStatus *i, StorePackageUpdateStatus item, UINT32 *idx, boolean *found)
{
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0;
    *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI ssv_GetMany(IVectorView_StorePackageUpdateStatus *i, UINT32 start, UINT32 cap, StorePackageUpdateStatus *buf, UINT32 *actual)
{
    struct store_status_vec *impl = ssv_from(i);
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && start + n < impl->count)
    {
        buf[n] = impl->items[start + n];
        store_dup_hstring(impl->items[start + n].PackageFamilyName, &buf[n].PackageFamilyName);
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IVectorView_StorePackageUpdateStatusVtbl ssv_vtbl =
{
    ssv_QI, ssv_AddRef, ssv_Release, ssv_GetIids, ssv_GetRCN, ssv_GetTL,
    ssv_GetAt, ssv_get_Size, ssv_IndexOf, ssv_GetMany,
};

static HRESULT WINAPI ssvi_QI(IIterable_StorePackageUpdateStatus *i, REFIID iid, void **out) { return ssv_QI(&ssv_from_iter(i)->IVectorView_iface, iid, out); }
static ULONG WINAPI ssvi_AddRef(IIterable_StorePackageUpdateStatus *i) { return ssv_AddRef(&ssv_from_iter(i)->IVectorView_iface); }
static ULONG WINAPI ssvi_Release(IIterable_StorePackageUpdateStatus *i) { return ssv_Release(&ssv_from_iter(i)->IVectorView_iface); }
static HRESULT WINAPI ssvi_GetIids(IIterable_StorePackageUpdateStatus *i, ULONG *c, IID **id) { return ssv_GetIids(&ssv_from_iter(i)->IVectorView_iface, c, id); }
static HRESULT WINAPI ssvi_GetRCN(IIterable_StorePackageUpdateStatus *i, HSTRING *n) { return ssv_GetRCN(&ssv_from_iter(i)->IVectorView_iface, n); }
static HRESULT WINAPI ssvi_GetTL(IIterable_StorePackageUpdateStatus *i, TrustLevel *l) { return ssv_GetTL(&ssv_from_iter(i)->IVectorView_iface, l); }
static HRESULT WINAPI ssvi_First(IIterable_StorePackageUpdateStatus *i, IIterator_StorePackageUpdateStatus **out)
{
    struct store_status_vec *vec = ssv_from_iter(i);
    struct store_status_it *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &ssit_vtbl;
    it->ref = 1;
    it->vec = vec;
    ssv_AddRef(&vec->IVectorView_iface);
    InterlockedIncrement(&store_module_ref);
    *out = &it->IIterator_iface;
    return S_OK;
}
static const IIterable_StorePackageUpdateStatusVtbl ssv_iter_vtbl =
{
    ssvi_QI, ssvi_AddRef, ssvi_Release, ssvi_GetIids, ssvi_GetRCN, ssvi_GetTL,
    ssvi_First,
};

HRESULT store_vector_view_update_status_create(const StorePackageUpdateStatus *items, UINT32 count,
        IVectorView_StorePackageUpdateStatus **out)
{
    struct store_status_vec *impl;
    UINT32 k;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVectorView_iface.lpVtbl = &ssv_vtbl;
    impl->IIterable_iface.lpVtbl = &ssv_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->items = calloc(count, sizeof(*impl->items))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (k = 0; k < count; k++)
        {
            impl->items[k] = items[k];
            store_dup_hstring(items[k].PackageFamilyName, &impl->items[k].PackageFamilyName);
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_iface, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = &impl->IVectorView_iface;
    return S_OK;
}

/* =====================================================================
 * Generic IMapView<HSTRING, Object*> + IIterable + IIterator + IKeyValuePair
 * ===================================================================== */
struct obj_map_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *Lookup)(void *, HSTRING, IUnknown **);
    HRESULT (WINAPI *get_Size)(void *, UINT32 *);
    HRESULT (WINAPI *HasKey)(void *, HSTRING, boolean *);
    HRESULT (WINAPI *Split)(void *, void **, void **);
};

struct obj_kvp_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Key)(void *, HSTRING *);
    HRESULT (WINAPI *get_Value)(void *, IUnknown **);
};

struct store_obj_map
{
    const struct obj_map_vtbl *vtbl;
    const struct obj_iterable_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_map;
    IID iid_iter;
    IID iid_it;
    IID iid_kvp;
    struct store_map_entry *entries;
    UINT32 count;
};

struct store_obj_kvp
{
    const struct obj_kvp_vtbl *vtbl;
    LONG ref;
    IID iid_kvp;
    HSTRING key;
    IUnknown *value;
};

struct store_obj_map_it
{
    const struct obj_iterator_vtbl *vtbl;
    LONG ref;
    struct store_obj_map *map;
    UINT32 pos;
};

static HRESULT WINAPI skvp_QI(void *iface, REFIID iid, void **out)
{
    struct store_obj_kvp *kvp = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &kvp->iid_kvp))
    {
        *out = kvp;
        InterlockedIncrement(&kvp->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI skvp_AddRef(void *iface) { return InterlockedIncrement(&((struct store_obj_kvp *)iface)->ref); }
static ULONG WINAPI skvp_Release(void *iface)
{
    struct store_obj_kvp *kvp = iface;
    ULONG ref = InterlockedDecrement(&kvp->ref);
    if (!ref)
    {
        WindowsDeleteString(kvp->key);
        if (kvp->value) IUnknown_Release(kvp->value);
        free(kvp);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI skvp_GetIids(void *iface, ULONG *c, IID **id) { return store_alloc_iids(&((struct store_obj_kvp *)iface)->iid_kvp, 1, c, id); }
static HRESULT WINAPI skvp_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IKeyValuePair`2", n); }
static HRESULT WINAPI skvp_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI skvp_get_Key(void *iface, HSTRING *k) { return store_dup_hstring(((struct store_obj_kvp *)iface)->key, k); }
static HRESULT WINAPI skvp_get_Value(void *iface, IUnknown **v)
{
    struct store_obj_kvp *kvp = iface;
    if (!v) return E_INVALIDARG;
    *v = kvp->value;
    if (*v) IUnknown_AddRef(*v);
    return S_OK;
}
static const struct obj_kvp_vtbl skvp_vtbl =
{
    skvp_QI, skvp_AddRef, skvp_Release, skvp_GetIids, skvp_GetRCN, skvp_GetTL,
    skvp_get_Key, skvp_get_Value,
};

static HRESULT store_obj_kvp_create(REFIID iid_kvp, HSTRING key, IUnknown *val, IUnknown **out)
{
    struct store_obj_kvp *kvp;
    if (!(kvp = calloc(1, sizeof(*kvp)))) return E_OUTOFMEMORY;
    kvp->vtbl = &skvp_vtbl;
    kvp->ref = 1;
    kvp->iid_kvp = *iid_kvp;
    store_dup_hstring(key, &kvp->key);
    kvp->value = val;
    if (val) IUnknown_AddRef(val);
    InterlockedIncrement(&store_module_ref);
    *out = (IUnknown *)kvp;
    return S_OK;
}

static HRESULT WINAPI smit_QI(void *iface, REFIID iid, void **out)
{
    struct store_obj_map_it *it = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &it->map->iid_it))
    {
        *out = it;
        InterlockedIncrement(&it->ref);
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI smit_AddRef(void *iface) { return InterlockedIncrement(&((struct store_obj_map_it *)iface)->ref); }
static ULONG WINAPI smit_Release(void *iface)
{
    struct store_obj_map_it *it = iface;
    ULONG ref = InterlockedDecrement(&it->ref);
    if (!ref)
    {
        it->map->vtbl->Release(it->map);
        free(it);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI smit_GetIids(void *iface, ULONG *c, IID **id) { return store_alloc_iids(&((struct store_obj_map_it *)iface)->map->iid_it, 1, c, id); }
static HRESULT WINAPI smit_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IIterator`1", n); }
static HRESULT WINAPI smit_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI smit_get_Current(void *iface, IUnknown **val)
{
    struct store_obj_map_it *it = iface;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    if (it->pos >= it->map->count) return E_BOUNDS;
    return store_obj_kvp_create(&it->map->iid_kvp, it->map->entries[it->pos].key,
            it->map->entries[it->pos].value, val);
}
static HRESULT WINAPI smit_get_HasCurrent(void *iface, boolean *has)
{
    struct store_obj_map_it *it = iface;
    if (!has) return E_INVALIDARG;
    *has = it->pos < it->map->count;
    return S_OK;
}
static HRESULT WINAPI smit_MoveNext(void *iface, boolean *has)
{
    struct store_obj_map_it *it = iface;
    if (!has) return E_INVALIDARG;
    if (it->pos < it->map->count) it->pos++;
    *has = it->pos < it->map->count;
    return S_OK;
}
static HRESULT WINAPI smit_GetMany(void *iface, UINT32 cap, IUnknown **buf, UINT32 *actual)
{
    struct store_obj_map_it *it = iface;
    UINT32 n = 0;
    if (!actual) return E_INVALIDARG;
    while (n < cap && it->pos < it->map->count)
    {
        store_obj_kvp_create(&it->map->iid_kvp, it->map->entries[it->pos].key,
                it->map->entries[it->pos].value, &buf[n]);
        it->pos++;
        n++;
    }
    *actual = n;
    return S_OK;
}

static const struct obj_iterator_vtbl smit_vtbl =
{
    smit_QI, smit_AddRef, smit_Release, smit_GetIids, smit_GetRCN, smit_GetTL,
    smit_get_Current, smit_get_HasCurrent, smit_MoveNext, smit_GetMany,
};

static HRESULT WINAPI som_QI(void *iface, REFIID iid, void **out)
{
    struct store_obj_map *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_map))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &impl->iid_iter))
    {
        *out = &impl->iter_vtbl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI som_AddRef(void *iface) { return InterlockedIncrement(&((struct store_obj_map *)iface)->ref); }
static ULONG WINAPI som_Release(void *iface)
{
    struct store_obj_map *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++)
        {
            WindowsDeleteString(impl->entries[k].key);
            if (impl->entries[k].value) IUnknown_Release(impl->entries[k].value);
        }
        free(impl->entries);
        free(impl);
        InterlockedDecrement(&store_module_ref);
    }
    return ref;
}
static HRESULT WINAPI som_GetIids(void *iface, ULONG *c, IID **id)
{
    struct store_obj_map *impl = iface;
    IID list[2] = { impl->iid_map, impl->iid_iter };
    return store_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI som_GetRCN(void *iface, HSTRING *n) { return store_create_hstring_from_wstr(L"Windows.Foundation.Collections.IMapView`2", n); }
static HRESULT WINAPI som_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI som_Lookup(void *iface, HSTRING key, IUnknown **val)
{
    struct store_obj_map *impl = iface;
    UINT32 k;
    INT32 cmp;
    if (!val) return E_INVALIDARG;
    *val = NULL;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[k].key, key, &cmp)) && cmp == 0)
        {
            *val = impl->entries[k].value;
            if (*val) IUnknown_AddRef(*val);
            return S_OK;
        }
    }
    return E_BOUNDS;
}
static HRESULT WINAPI som_get_Size(void *iface, UINT32 *sz)
{
    if (!sz) return E_INVALIDARG;
    *sz = ((struct store_obj_map *)iface)->count;
    return S_OK;
}
static HRESULT WINAPI som_HasKey(void *iface, HSTRING key, boolean *found)
{
    struct store_obj_map *impl = iface;
    UINT32 k;
    INT32 cmp;
    if (!found) return E_INVALIDARG;
    *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (SUCCEEDED(WindowsCompareStringOrdinal(impl->entries[k].key, key, &cmp)) && cmp == 0)
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}
static HRESULT WINAPI som_Split(void *iface, void **first, void **second)
{
    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    return S_OK;
}

static const struct obj_map_vtbl som_vtbl =
{
    som_QI, som_AddRef, som_Release, som_GetIids, som_GetRCN, som_GetTL,
    som_Lookup, som_get_Size, som_HasKey, som_Split,
};

static inline struct store_obj_map *som_from_iter(void *i) { return CONTAINING_RECORD(i, struct store_obj_map, iter_vtbl); }
static HRESULT WINAPI somi_QI(void *i, REFIID iid, void **out) { return som_QI(som_from_iter(i), iid, out); }
static ULONG WINAPI somi_AddRef(void *i) { return som_AddRef(som_from_iter(i)); }
static ULONG WINAPI somi_Release(void *i) { return som_Release(som_from_iter(i)); }
static HRESULT WINAPI somi_GetIids(void *i, ULONG *c, IID **id) { return som_GetIids(som_from_iter(i), c, id); }
static HRESULT WINAPI somi_GetRCN(void *i, HSTRING *n) { return som_GetRCN(som_from_iter(i), n); }
static HRESULT WINAPI somi_GetTL(void *i, TrustLevel *l) { return som_GetTL(som_from_iter(i), l); }
static HRESULT WINAPI somi_First(void *i, void **out)
{
    struct store_obj_map *map = som_from_iter(i);
    struct store_obj_map_it *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->vtbl = &smit_vtbl;
    it->ref = 1;
    it->map = map;
    som_AddRef(map);
    InterlockedIncrement(&store_module_ref);
    *out = it;
    return S_OK;
}
static const struct obj_iterable_vtbl somi_vtbl =
{
    somi_QI, somi_AddRef, somi_Release, somi_GetIids, somi_GetRCN, somi_GetTL,
    somi_First,
};

HRESULT store_map_view_obj_create(REFIID iid_map, REFIID iid_iter, REFIID iid_it, REFIID iid_kvp,
        const struct store_map_entry *entries, UINT32 count, void **out)
{
    struct store_obj_map *impl;
    UINT32 k;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->vtbl = &som_vtbl;
    impl->iter_vtbl = &somi_vtbl;
    impl->ref = 1;
    impl->iid_map = *iid_map;
    impl->iid_iter = *iid_iter;
    impl->iid_it = *iid_it;
    impl->iid_kvp = *iid_kvp;
    if (count)
    {
        if (!(impl->entries = calloc(count, sizeof(*impl->entries))))
        {
            free(impl);
            return E_OUTOFMEMORY;
        }
        for (k = 0; k < count; k++)
        {
            store_dup_hstring(entries[k].key, &impl->entries[k].key);
            impl->entries[k].value = entries[k].value;
            if (entries[k].value) IUnknown_AddRef(entries[k].value);
        }
        impl->count = count;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&store_module_ref);
    *out = impl;
    return S_OK;
}
