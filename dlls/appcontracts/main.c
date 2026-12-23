/* WinRT Windows.ApplicationModel.AppService Implementation (appcontracts.dll)
 *
 * Copyright (C) 2026 Wine contributors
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
#include <wchar.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winstring.h"
#include "objbase.h"
#include "roapi.h"
#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_AppService
#define WIDL_using_Windows_System
#include "windows.applicationmodel.appservice.h"

#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appcontracts);

static LONG module_ref = 0;
static LONG next_async_id = 0;

static BOOL is_reference_tracker(REFIID iid)
{
    static const IID iid_ref_tracker = {0x11d3b13a, 0x180e, 0x4789, {0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6}};
    return IsEqualGUID(iid, &iid_ref_tracker);
}

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

static IPropertySet *try_create_empty_valueset(void)
{
    HSTRING cls = NULL;
    IInspectable *inst = NULL;
    IPropertySet *ps = NULL;

    if (SUCCEEDED(WindowsCreateString(L"Windows.Foundation.Collections.ValueSet", 39, &cls)))
    {
        if (SUCCEEDED(RoActivateInstance(cls, &inst)) && inst)
        {
            IInspectable_QueryInterface(inst, &IID_IPropertySet, (void **)&ps);
            IInspectable_Release(inst);
        }
        WindowsDeleteString(cls);
    }
    return ps;
}

/* =====================================================================
 * Generic completed IAsyncOperation<IUnknown*> helper
 * ===================================================================== */
typedef HRESULT (WINAPI *async_invoke_fn)(IUnknown *, void *, AsyncStatus);

struct generic_async_obj
{
    const void *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    IID iid_op;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IUnknown *result;
    IUnknown *handler;
    BOOL handler_set;
};

static inline struct generic_async_obj *gao_from_info(IAsyncInfo *i)
{
    return CONTAINING_RECORD(i, struct generic_async_obj, IAsyncInfo_iface);
}

static HRESULT WINAPI gao_QI(void *iface, REFIID iid, void **out)
{
    struct generic_async_obj *impl = iface;
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_op))
    {
        *out = impl; InterlockedIncrement(&impl->ref); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface; InterlockedIncrement(&impl->ref); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI gao_AddRef(void *iface) { return InterlockedIncrement(&((struct generic_async_obj *)iface)->ref); }
static ULONG WINAPI gao_Release(void *iface)
{
    struct generic_async_obj *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->handler) IUnknown_Release(impl->handler);
        if (impl->result) IUnknown_Release(impl->result);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI gao_GetIids(void *iface, ULONG *c, IID **id)
{
    struct generic_async_obj *impl = iface;
    IID list[2];
    list[0] = impl->iid_op;
    list[1] = IID_IAsyncInfo;
    return alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI gao_GetRCN(void *iface, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.IAsyncOperation`1", 36, n);
}
static HRESULT WINAPI gao_GetTL(void *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI gao_put_Completed(void *iface, IUnknown *handler)
{
    struct generic_async_obj *impl = iface;
    AsyncStatus st;
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler)
    {
        void **vtbl = *(void ***)handler;
        ((async_invoke_fn)vtbl[3])(handler, iface, st);
    }
    return S_OK;
}
static HRESULT WINAPI gao_get_Completed(void *iface, IUnknown **handler)
{
    struct generic_async_obj *impl = iface;
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI gao_GetResults(void *iface, void **res)
{
    struct generic_async_obj *impl = iface;
    HRESULT hr;
    if (!res) return E_INVALIDARG;
    *res = NULL;
    AcquireSRWLockShared(&impl->lock);
    hr = impl->error_code;
    if (SUCCEEDED(hr) && impl->result)
    {
        *res = impl->result;
        IUnknown_AddRef(impl->result);
    }
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const struct
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *put_Completed)(void *, IUnknown *);
    HRESULT (WINAPI *get_Completed)(void *, IUnknown **);
    HRESULT (WINAPI *GetResults)(void *, void **);
} gao_vtbl =
{
    gao_QI, gao_AddRef, gao_Release, gao_GetIids, gao_GetRCN, gao_GetTL,
    gao_put_Completed, gao_get_Completed, gao_GetResults,
};

static HRESULT WINAPI gaoi_QI(IAsyncInfo *i, REFIID iid, void **out) { return gao_QI(gao_from_info(i), iid, out); }
static ULONG WINAPI gaoi_AddRef(IAsyncInfo *i) { return gao_AddRef(gao_from_info(i)); }
static ULONG WINAPI gaoi_Release(IAsyncInfo *i) { return gao_Release(gao_from_info(i)); }
static HRESULT WINAPI gaoi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return gao_GetIids(gao_from_info(i), c, id); }
static HRESULT WINAPI gaoi_GetRCN(IAsyncInfo *i, HSTRING *n) { return gao_GetRCN(gao_from_info(i), n); }
static HRESULT WINAPI gaoi_GetTL(IAsyncInfo *i, TrustLevel *l) { return gao_GetTL(gao_from_info(i), l); }
static HRESULT WINAPI gaoi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = gao_from_info(i)->id; return S_OK; }
static HRESULT WINAPI gaoi_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = gao_from_info(i)->status; return S_OK; }
static HRESULT WINAPI gaoi_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = gao_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI gaoi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI gaoi_Close(IAsyncInfo *i)
{
    struct generic_async_obj *impl = gao_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler) { IUnknown_Release(impl->handler); impl->handler = NULL; }
    if (impl->result) { IUnknown_Release(impl->result); impl->result = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl gaoi_vtbl =
{
    gaoi_QI, gaoi_AddRef, gaoi_Release, gaoi_GetIids, gaoi_GetRCN, gaoi_GetTL,
    gaoi_get_Id, gaoi_get_Status, gaoi_get_ErrorCode, gaoi_Cancel, gaoi_Close,
};

static HRESULT generic_async_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out)
{
    struct generic_async_obj *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) { if (result) IUnknown_Release(result); return E_OUTOFMEMORY; }
    impl->vtbl = &gao_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &gaoi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->iid_op = *iid_op;
    impl->id = (UINT32)InterlockedIncrement(&next_async_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IUnknown_Release(result);
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<AppServiceConnectionStatus>
 * ===================================================================== */
struct async_conn_status
{
    IAsyncOperation_AppServiceConnectionStatus IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AppServiceConnectionStatus value;
    IAsyncOperationCompletedHandler_AppServiceConnectionStatus *handler;
    BOOL handler_set;
};

static inline struct async_conn_status *impl_from_acs(IAsyncOperation_AppServiceConnectionStatus *i)
{
    return CONTAINING_RECORD(i, struct async_conn_status, IAsyncOp_iface);
}
static inline struct async_conn_status *impl_from_acs_info(IAsyncInfo *i)
{
    return CONTAINING_RECORD(i, struct async_conn_status, IAsyncInfo_iface);
}

static HRESULT WINAPI acs_QI(IAsyncOperation_AppServiceConnectionStatus *iface, REFIID iid, void **out)
{
    struct async_conn_status *impl = impl_from_acs(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_AppServiceConnectionStatus))
    {
        *out = &impl->IAsyncOp_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI acs_AddRef(IAsyncOperation_AppServiceConnectionStatus *i) { return InterlockedIncrement(&impl_from_acs(i)->ref); }
static ULONG WINAPI acs_Release(IAsyncOperation_AppServiceConnectionStatus *i)
{
    struct async_conn_status *impl = impl_from_acs(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->handler) IUnknown_Release((IUnknown *)impl->handler);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI acs_GetIids(IAsyncOperation_AppServiceConnectionStatus *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAsyncOperation_AppServiceConnectionStatus, IID_IAsyncInfo };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI acs_GetRCN(IAsyncOperation_AppServiceConnectionStatus *i, HSTRING *n)
{
    static const WCHAR s[] = L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.AppService.AppServiceConnectionStatus>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, n);
}
static HRESULT WINAPI acs_GetTL(IAsyncOperation_AppServiceConnectionStatus *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI acs_put_Completed(IAsyncOperation_AppServiceConnectionStatus *i,
    IAsyncOperationCompletedHandler_AppServiceConnectionStatus *handler)
{
    struct async_conn_status *impl = impl_from_acs(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef((IUnknown *)handler);
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler) handler->lpVtbl->Invoke(handler, i, Completed);
    return S_OK;
}
static HRESULT WINAPI acs_get_Completed(IAsyncOperation_AppServiceConnectionStatus *i,
    IAsyncOperationCompletedHandler_AppServiceConnectionStatus **handler)
{
    struct async_conn_status *impl = impl_from_acs(i);
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef((IUnknown *)*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI acs_GetResults(IAsyncOperation_AppServiceConnectionStatus *i, AppServiceConnectionStatus *res)
{
    if (!res) return E_INVALIDARG;
    *res = impl_from_acs(i)->value;
    return S_OK;
}

static const IAsyncOperation_AppServiceConnectionStatusVtbl acs_vtbl =
{
    acs_QI, acs_AddRef, acs_Release, acs_GetIids, acs_GetRCN, acs_GetTL,
    acs_put_Completed, acs_get_Completed, acs_GetResults,
};

static HRESULT WINAPI acsi_QI(IAsyncInfo *i, REFIID iid, void **out) { return acs_QI(&impl_from_acs_info(i)->IAsyncOp_iface, iid, out); }
static ULONG WINAPI acsi_AddRef(IAsyncInfo *i) { return acs_AddRef(&impl_from_acs_info(i)->IAsyncOp_iface); }
static ULONG WINAPI acsi_Release(IAsyncInfo *i) { return acs_Release(&impl_from_acs_info(i)->IAsyncOp_iface); }
static HRESULT WINAPI acsi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return acs_GetIids(&impl_from_acs_info(i)->IAsyncOp_iface, c, id); }
static HRESULT WINAPI acsi_GetRCN(IAsyncInfo *i, HSTRING *n) { return acs_GetRCN(&impl_from_acs_info(i)->IAsyncOp_iface, n); }
static HRESULT WINAPI acsi_GetTL(IAsyncInfo *i, TrustLevel *l) { return acs_GetTL(&impl_from_acs_info(i)->IAsyncOp_iface, l); }
static HRESULT WINAPI acsi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = impl_from_acs_info(i)->id; return S_OK; }
static HRESULT WINAPI acsi_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = Completed; return S_OK; }
static HRESULT WINAPI acsi_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = S_OK; return S_OK; }
static HRESULT WINAPI acsi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI acsi_Close(IAsyncInfo *i)
{
    struct async_conn_status *impl = impl_from_acs_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler) { IUnknown_Release((IUnknown *)impl->handler); impl->handler = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl acsi_vtbl =
{
    acsi_QI, acsi_AddRef, acsi_Release, acsi_GetIids, acsi_GetRCN, acsi_GetTL,
    acsi_get_Id, acsi_get_Status, acsi_get_ErrorCode, acsi_Cancel, acsi_Close,
};

static HRESULT async_conn_status_create(AppServiceConnectionStatus status,
                                        IAsyncOperation_AppServiceConnectionStatus **out)
{
    struct async_conn_status *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncOp_iface.lpVtbl = &acs_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &acsi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&next_async_id);
    impl->value = status;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOp_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IAsyncOp_iface;
    return S_OK;
}

/* =====================================================================
 * AppServiceResponse & StatelessAppServiceResponse & AppServiceClosedEventArgs
 * ===================================================================== */
struct appservice_response
{
    IAppServiceResponse IAppServiceResponse_iface;
    IUnknown *ftm;
    LONG ref;
    IPropertySet *message;
    AppServiceResponseStatus status;
};

static inline struct appservice_response *impl_from_resp(IAppServiceResponse *i)
{
    return CONTAINING_RECORD(i, struct appservice_response, IAppServiceResponse_iface);
}

static HRESULT WINAPI resp_QI(IAppServiceResponse *iface, REFIID iid, void **out)
{
    struct appservice_response *impl = impl_from_resp(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAppServiceResponse))
    {
        *out = &impl->IAppServiceResponse_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI resp_AddRef(IAppServiceResponse *i) { return InterlockedIncrement(&impl_from_resp(i)->ref); }
static ULONG WINAPI resp_Release(IAppServiceResponse *i)
{
    struct appservice_response *impl = impl_from_resp(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->message) IPropertySet_Release(impl->message);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI resp_GetIids(IAppServiceResponse *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAppServiceResponse };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI resp_GetRCN(IAppServiceResponse *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceResponse,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceResponse), n);
}
static HRESULT WINAPI resp_GetTL(IAppServiceResponse *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI resp_get_Message(IAppServiceResponse *i, IPropertySet **v)
{
    struct appservice_response *impl = impl_from_resp(i);
    if (!v) return E_INVALIDARG;
    *v = impl->message;
    if (*v) IPropertySet_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI resp_get_Status(IAppServiceResponse *i, AppServiceResponseStatus *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_resp(i)->status;
    return S_OK;
}

static const IAppServiceResponseVtbl resp_vtbl =
{
    resp_QI, resp_AddRef, resp_Release, resp_GetIids, resp_GetRCN, resp_GetTL,
    resp_get_Message, resp_get_Status,
};

static HRESULT appservice_response_create(AppServiceResponseStatus status, IPropertySet *msg, IAppServiceResponse **out)
{
    struct appservice_response *impl = calloc(1, sizeof(*impl));
    if (!impl) { if (msg) IPropertySet_Release(msg); return E_OUTOFMEMORY; }
    impl->IAppServiceResponse_iface.lpVtbl = &resp_vtbl;
    impl->ref = 1;
    impl->status = status;
    impl->message = msg;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppServiceResponse_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IAppServiceResponse_iface;
    return S_OK;
}

struct stateless_response
{
    IStatelessAppServiceResponse IStatelessAppServiceResponse_iface;
    IUnknown *ftm;
    LONG ref;
    IPropertySet *message;
    StatelessAppServiceResponseStatus status;
};

static inline struct stateless_response *impl_from_sresp(IStatelessAppServiceResponse *i)
{
    return CONTAINING_RECORD(i, struct stateless_response, IStatelessAppServiceResponse_iface);
}

static HRESULT WINAPI sresp_QI(IStatelessAppServiceResponse *iface, REFIID iid, void **out)
{
    struct stateless_response *impl = impl_from_sresp(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStatelessAppServiceResponse))
    {
        *out = &impl->IStatelessAppServiceResponse_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sresp_AddRef(IStatelessAppServiceResponse *i) { return InterlockedIncrement(&impl_from_sresp(i)->ref); }
static ULONG WINAPI sresp_Release(IStatelessAppServiceResponse *i)
{
    struct stateless_response *impl = impl_from_sresp(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->message) IPropertySet_Release(impl->message);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI sresp_GetIids(IStatelessAppServiceResponse *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IStatelessAppServiceResponse };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI sresp_GetRCN(IStatelessAppServiceResponse *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppService_StatelessAppServiceResponse,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppService_StatelessAppServiceResponse), n);
}
static HRESULT WINAPI sresp_GetTL(IStatelessAppServiceResponse *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI sresp_get_Message(IStatelessAppServiceResponse *i, IPropertySet **v)
{
    struct stateless_response *impl = impl_from_sresp(i);
    if (!v) return E_INVALIDARG;
    *v = impl->message;
    if (*v) IPropertySet_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI sresp_get_Status(IStatelessAppServiceResponse *i, StatelessAppServiceResponseStatus *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_sresp(i)->status;
    return S_OK;
}

static const IStatelessAppServiceResponseVtbl sresp_vtbl =
{
    sresp_QI, sresp_AddRef, sresp_Release, sresp_GetIids, sresp_GetRCN, sresp_GetTL,
    sresp_get_Message, sresp_get_Status,
};

struct closed_args
{
    IAppServiceClosedEventArgs IAppServiceClosedEventArgs_iface;
    IUnknown *ftm;
    LONG ref;
    AppServiceClosedStatus status;
};

static inline struct closed_args *impl_from_cargs(IAppServiceClosedEventArgs *i)
{
    return CONTAINING_RECORD(i, struct closed_args, IAppServiceClosedEventArgs_iface);
}

static HRESULT WINAPI cargs_QI(IAppServiceClosedEventArgs *iface, REFIID iid, void **out)
{
    struct closed_args *impl = impl_from_cargs(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAppServiceClosedEventArgs))
    {
        *out = &impl->IAppServiceClosedEventArgs_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cargs_AddRef(IAppServiceClosedEventArgs *i) { return InterlockedIncrement(&impl_from_cargs(i)->ref); }
static ULONG WINAPI cargs_Release(IAppServiceClosedEventArgs *i)
{
    struct closed_args *impl = impl_from_cargs(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI cargs_GetIids(IAppServiceClosedEventArgs *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAppServiceClosedEventArgs };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI cargs_GetRCN(IAppServiceClosedEventArgs *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceClosedEventArgs,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceClosedEventArgs), n);
}
static HRESULT WINAPI cargs_GetTL(IAppServiceClosedEventArgs *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cargs_get_Status(IAppServiceClosedEventArgs *i, AppServiceClosedStatus *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_cargs(i)->status;
    return S_OK;
}

static const IAppServiceClosedEventArgsVtbl cargs_vtbl =
{
    cargs_QI, cargs_AddRef, cargs_Release, cargs_GetIids, cargs_GetRCN, cargs_GetTL,
    cargs_get_Status,
};

/* =====================================================================
 * AppServiceConnection
 * ===================================================================== */
struct conn_event_entry
{
    struct list entry;
    INT64 token;
    IUnknown *handler;
};

struct appservice_conn
{
    IAppServiceConnection IAppServiceConnection_iface;
    IAppServiceConnection2 IAppServiceConnection2_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING app_service_name;
    HSTRING package_family_name;
    IUser *user;
    BOOL closed;
    LONG64 next_token;
    struct list request_handlers;
    struct list closed_handlers;
};

static inline struct appservice_conn *impl_from_conn(IAppServiceConnection *i)
{
    return CONTAINING_RECORD(i, struct appservice_conn, IAppServiceConnection_iface);
}
static inline struct appservice_conn *impl_from_conn2(IAppServiceConnection2 *i)
{
    return CONTAINING_RECORD(i, struct appservice_conn, IAppServiceConnection2_iface);
}
static inline struct appservice_conn *impl_from_closable(IClosable *i)
{
    return CONTAINING_RECORD(i, struct appservice_conn, IClosable_iface);
}

static void conn_event_free_list(struct list *head)
{
    struct conn_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE(e, next, head, struct conn_event_entry, entry)
    {
        list_remove(&e->entry);
        if (e->handler) IUnknown_Release(e->handler);
        free(e);
    }
}

static HRESULT WINAPI conn_QI(IAppServiceConnection *iface, REFIID iid, void **out)
{
    struct appservice_conn *impl = impl_from_conn(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAppServiceConnection))
    {
        *out = &impl->IAppServiceConnection_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppServiceConnection2))
    {
        *out = &impl->IAppServiceConnection2_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClosable))
    {
        *out = &impl->IClosable_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI conn_AddRef(IAppServiceConnection *i) { return InterlockedIncrement(&impl_from_conn(i)->ref); }
static ULONG WINAPI conn_Release(IAppServiceConnection *i)
{
    struct appservice_conn *impl = impl_from_conn(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        conn_event_free_list(&impl->request_handlers);
        conn_event_free_list(&impl->closed_handlers);
        WindowsDeleteString(impl->app_service_name);
        WindowsDeleteString(impl->package_family_name);
        if (impl->user) IUser_Release(impl->user);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI conn_GetIids(IAppServiceConnection *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAppServiceConnection, IID_IAppServiceConnection2, IID_IClosable };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI conn_GetRCN(IAppServiceConnection *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceConnection,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceConnection), n);
}
static HRESULT WINAPI conn_GetTL(IAppServiceConnection *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI conn_get_AppServiceName(IAppServiceConnection *i, HSTRING *v)
{
    struct appservice_conn *impl = impl_from_conn(i);
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = WindowsDuplicateString(impl->app_service_name, v);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI conn_put_AppServiceName(IAppServiceConnection *i, HSTRING v)
{
    struct appservice_conn *impl = impl_from_conn(i);
    HSTRING dup = NULL, old;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(v, &dup))) return hr;
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->app_service_name;
    impl->app_service_name = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    WindowsDeleteString(old);
    return S_OK;
}
static HRESULT WINAPI conn_get_PackageFamilyName(IAppServiceConnection *i, HSTRING *v)
{
    struct appservice_conn *impl = impl_from_conn(i);
    HRESULT hr;
    if (!v) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    hr = WindowsDuplicateString(impl->package_family_name, v);
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}
static HRESULT WINAPI conn_put_PackageFamilyName(IAppServiceConnection *i, HSTRING v)
{
    struct appservice_conn *impl = impl_from_conn(i);
    HSTRING dup = NULL, old;
    HRESULT hr;
    if (FAILED(hr = WindowsDuplicateString(v, &dup))) return hr;
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->package_family_name;
    impl->package_family_name = dup;
    ReleaseSRWLockExclusive(&impl->lock);
    WindowsDeleteString(old);
    return S_OK;
}
static HRESULT WINAPI conn_OpenAsync(IAppServiceConnection *i, IAsyncOperation_AppServiceConnectionStatus **op)
{
    struct appservice_conn *impl = impl_from_conn(i);
    TRACE("iface %p, service %s, pfn %s, op %p.\n", i,
          debugstr_hstring(impl->app_service_name), debugstr_hstring(impl->package_family_name), op);
    if (!op) return E_INVALIDARG;
    if (impl->closed) return RO_E_CLOSED;
    return async_conn_status_create(AppServiceConnectionStatus_AppNotInstalled, op);
}
static HRESULT WINAPI conn_SendMessageAsync(IAppServiceConnection *i, IPropertySet *message,
                                            IAsyncOperation_AppServiceResponse **op)
{
    struct appservice_conn *impl = impl_from_conn(i);
    IAppServiceResponse *resp = NULL;
    HRESULT hr;

    TRACE("iface %p, message %p, op %p.\n", i, message, op);
    if (!op) return E_INVALIDARG;
    *op = NULL;
    if (impl->closed) return RO_E_CLOSED;

    hr = appservice_response_create(AppServiceResponseStatus_AppUnavailable, try_create_empty_valueset(), &resp);
    return generic_async_obj_create(&IID_IAsyncOperation_AppServiceResponse, hr, (IUnknown *)resp, (void **)op);
}
static HRESULT WINAPI conn_add_RequestReceived(IAppServiceConnection *i,
    ITypedEventHandler_AppServiceConnection_AppServiceRequestReceivedEventArgs *handler, EventRegistrationToken *token)
{
    struct appservice_conn *impl = impl_from_conn(i);
    struct conn_event_entry *e;
    if (!token) return E_INVALIDARG;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token = InterlockedIncrement64(&impl->next_token);
    e->handler = (IUnknown *)handler;
    IUnknown_AddRef(e->handler);
    AcquireSRWLockExclusive(&impl->lock);
    list_add_tail(&impl->request_handlers, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);
    token->value = e->token;
    return S_OK;
}
static HRESULT WINAPI conn_remove_RequestReceived(IAppServiceConnection *i, EventRegistrationToken token)
{
    struct appservice_conn *impl = impl_from_conn(i);
    struct conn_event_entry *e, *found = NULL;
    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, &impl->request_handlers, struct conn_event_entry, entry)
    {
        if (e->token == token.value) { list_remove(&e->entry); found = e; break; }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    if (found) { if (found->handler) IUnknown_Release(found->handler); free(found); }
    return S_OK;
}
static HRESULT WINAPI conn_add_ServiceClosed(IAppServiceConnection *i,
    ITypedEventHandler_AppServiceConnection_AppServiceClosedEventArgs *handler, EventRegistrationToken *token)
{
    struct appservice_conn *impl = impl_from_conn(i);
    struct conn_event_entry *e;
    if (!token) return E_INVALIDARG;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token = InterlockedIncrement64(&impl->next_token);
    e->handler = (IUnknown *)handler;
    IUnknown_AddRef(e->handler);
    AcquireSRWLockExclusive(&impl->lock);
    list_add_tail(&impl->closed_handlers, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);
    token->value = e->token;
    return S_OK;
}
static HRESULT WINAPI conn_remove_ServiceClosed(IAppServiceConnection *i, EventRegistrationToken token)
{
    struct appservice_conn *impl = impl_from_conn(i);
    struct conn_event_entry *e, *found = NULL;
    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, &impl->closed_handlers, struct conn_event_entry, entry)
    {
        if (e->token == token.value) { list_remove(&e->entry); found = e; break; }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    if (found) { if (found->handler) IUnknown_Release(found->handler); free(found); }
    return S_OK;
}

static const IAppServiceConnectionVtbl conn_vtbl =
{
    conn_QI, conn_AddRef, conn_Release, conn_GetIids, conn_GetRCN, conn_GetTL,
    conn_get_AppServiceName, conn_put_AppServiceName,
    conn_get_PackageFamilyName, conn_put_PackageFamilyName,
    conn_OpenAsync, conn_SendMessageAsync,
    conn_add_RequestReceived, conn_remove_RequestReceived,
    conn_add_ServiceClosed, conn_remove_ServiceClosed,
};

/* IAppServiceConnection2 */
static HRESULT WINAPI conn2_QI(IAppServiceConnection2 *i, REFIID iid, void **out) { return conn_QI(&impl_from_conn2(i)->IAppServiceConnection_iface, iid, out); }
static ULONG WINAPI conn2_AddRef(IAppServiceConnection2 *i) { return conn_AddRef(&impl_from_conn2(i)->IAppServiceConnection_iface); }
static ULONG WINAPI conn2_Release(IAppServiceConnection2 *i) { return conn_Release(&impl_from_conn2(i)->IAppServiceConnection_iface); }
static HRESULT WINAPI conn2_GetIids(IAppServiceConnection2 *i, ULONG *c, IID **id) { return conn_GetIids(&impl_from_conn2(i)->IAppServiceConnection_iface, c, id); }
static HRESULT WINAPI conn2_GetRCN(IAppServiceConnection2 *i, HSTRING *n) { return conn_GetRCN(&impl_from_conn2(i)->IAppServiceConnection_iface, n); }
static HRESULT WINAPI conn2_GetTL(IAppServiceConnection2 *i, TrustLevel *l) { return conn_GetTL(&impl_from_conn2(i)->IAppServiceConnection_iface, l); }
static HRESULT WINAPI conn2_OpenRemoteAsync(IAppServiceConnection2 *i, IInspectable *req,
                                            IAsyncOperation_AppServiceConnectionStatus **op)
{
    struct appservice_conn *impl = impl_from_conn2(i);
    if (!op) return E_INVALIDARG;
    if (impl->closed) return RO_E_CLOSED;
    return async_conn_status_create(AppServiceConnectionStatus_RemoteSystemUnavailable, op);
}
static HRESULT WINAPI conn2_get_User(IAppServiceConnection2 *i, IUser **v)
{
    struct appservice_conn *impl = impl_from_conn2(i);
    if (!v) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *v = impl->user;
    if (*v) IUser_AddRef(*v);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI conn2_put_User(IAppServiceConnection2 *i, IUser *v)
{
    struct appservice_conn *impl = impl_from_conn2(i);
    IUser *old;
    if (v) IUser_AddRef(v);
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->user;
    impl->user = v;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUser_Release(old);
    return S_OK;
}

static const IAppServiceConnection2Vtbl conn2_vtbl =
{
    conn2_QI, conn2_AddRef, conn2_Release, conn2_GetIids, conn2_GetRCN, conn2_GetTL,
    conn2_OpenRemoteAsync, conn2_get_User, conn2_put_User,
};

/* IClosable */
static HRESULT WINAPI closable_QI(IClosable *i, REFIID iid, void **out) { return conn_QI(&impl_from_closable(i)->IAppServiceConnection_iface, iid, out); }
static ULONG WINAPI closable_AddRef(IClosable *i) { return conn_AddRef(&impl_from_closable(i)->IAppServiceConnection_iface); }
static ULONG WINAPI closable_Release(IClosable *i) { return conn_Release(&impl_from_closable(i)->IAppServiceConnection_iface); }
static HRESULT WINAPI closable_GetIids(IClosable *i, ULONG *c, IID **id) { return conn_GetIids(&impl_from_closable(i)->IAppServiceConnection_iface, c, id); }
static HRESULT WINAPI closable_GetRCN(IClosable *i, HSTRING *n) { return conn_GetRCN(&impl_from_closable(i)->IAppServiceConnection_iface, n); }
static HRESULT WINAPI closable_GetTL(IClosable *i, TrustLevel *l) { return conn_GetTL(&impl_from_closable(i)->IAppServiceConnection_iface, l); }
static HRESULT WINAPI closable_Close(IClosable *i)
{
    struct appservice_conn *impl = impl_from_closable(i);
    struct conn_event_entry *e;
    IUnknown **handlers = NULL;
    UINT32 count = 0, k;
    BOOL was_closed;

    AcquireSRWLockExclusive(&impl->lock);
    was_closed = impl->closed;
    impl->closed = TRUE;
    if (!was_closed)
    {
        LIST_FOR_EACH_ENTRY(e, &impl->closed_handlers, struct conn_event_entry, entry) count++;
        if (count && (handlers = calloc(count, sizeof(*handlers))))
        {
            k = 0;
            LIST_FOR_EACH_ENTRY(e, &impl->closed_handlers, struct conn_event_entry, entry)
            {
                handlers[k] = e->handler;
                if (handlers[k]) IUnknown_AddRef(handlers[k]);
                k++;
            }
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (handlers)
    {
        struct closed_args *args = calloc(1, sizeof(*args));
        if (args)
        {
            args->IAppServiceClosedEventArgs_iface.lpVtbl = &cargs_vtbl;
            args->ref = 1;
            args->status = AppServiceClosedStatus_Completed;
            CoCreateFreeThreadedMarshaler((IUnknown *)&args->IAppServiceClosedEventArgs_iface, &args->ftm);
            InterlockedIncrement(&module_ref);
            for (k = 0; k < count; k++)
            {
                if (handlers[k])
                {
                    ITypedEventHandler_AppServiceConnection_AppServiceClosedEventArgs *h =
                        (ITypedEventHandler_AppServiceConnection_AppServiceClosedEventArgs *)handlers[k];
                    h->lpVtbl->Invoke(h, &impl->IAppServiceConnection_iface, &args->IAppServiceClosedEventArgs_iface);
                }
            }
            IAppServiceClosedEventArgs_Release(&args->IAppServiceClosedEventArgs_iface);
        }
        for (k = 0; k < count; k++) if (handlers[k]) IUnknown_Release(handlers[k]);
        free(handlers);
    }
    return S_OK;
}

static const IClosableVtbl closable_vtbl =
{
    closable_QI, closable_AddRef, closable_Release,
    closable_GetIids, closable_GetRCN, closable_GetTL,
    closable_Close,
};

/* =====================================================================
 * AppServiceConnection Factory & Statics
 * ===================================================================== */
struct conn_factory
{
    IActivationFactory IActivationFactory_iface;
    IAppServiceConnectionStatics IAppServiceConnectionStatics_iface;
    LONG ref;
};

static inline struct conn_factory *impl_from_cfac(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct conn_factory, IActivationFactory_iface);
}
static inline struct conn_factory *impl_from_cstat(IAppServiceConnectionStatics *i)
{
    return CONTAINING_RECORD(i, struct conn_factory, IAppServiceConnectionStatics_iface);
}

static HRESULT WINAPI cfac_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct conn_factory *impl = impl_from_cfac(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppServiceConnectionStatics))
    {
        *out = &impl->IAppServiceConnectionStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cfac_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_cfac(i)->ref); }
static ULONG WINAPI cfac_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_cfac(i)->ref); }
static HRESULT WINAPI cfac_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IAppServiceConnectionStatics };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI cfac_GetRCN(IActivationFactory *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceConnection,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceConnection), n);
}
static HRESULT WINAPI cfac_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI cfac_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    struct appservice_conn *impl;
    if (!inst) return E_INVALIDARG;
    *inst = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAppServiceConnection_iface.lpVtbl = &conn_vtbl;
    impl->IAppServiceConnection2_iface.lpVtbl = &conn2_vtbl;
    impl->IClosable_iface.lpVtbl = &closable_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    list_init(&impl->request_handlers);
    list_init(&impl->closed_handlers);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppServiceConnection_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *inst = (IInspectable *)&impl->IAppServiceConnection_iface;
    return S_OK;
}

static const IActivationFactoryVtbl cfac_vtbl =
{
    cfac_QI, cfac_AddRef, cfac_Release, cfac_GetIids, cfac_GetRCN, cfac_GetTL, cfac_ActivateInstance,
};

static HRESULT WINAPI cstat_QI(IAppServiceConnectionStatics *i, REFIID iid, void **out) { return cfac_QI(&impl_from_cstat(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI cstat_AddRef(IAppServiceConnectionStatics *i) { return cfac_AddRef(&impl_from_cstat(i)->IActivationFactory_iface); }
static ULONG WINAPI cstat_Release(IAppServiceConnectionStatics *i) { return cfac_Release(&impl_from_cstat(i)->IActivationFactory_iface); }
static HRESULT WINAPI cstat_GetIids(IAppServiceConnectionStatics *i, ULONG *c, IID **id) { return cfac_GetIids(&impl_from_cstat(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI cstat_GetRCN(IAppServiceConnectionStatics *i, HSTRING *n) { return cfac_GetRCN(&impl_from_cstat(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI cstat_GetTL(IAppServiceConnectionStatics *i, TrustLevel *l) { return cfac_GetTL(&impl_from_cstat(i)->IActivationFactory_iface, l); }
static HRESULT WINAPI cstat_SendStatelessMessageAsync(IAppServiceConnectionStatics *i,
    IAppServiceConnection *connection, IInspectable *req, IPropertySet *message,
    IAsyncOperation_StatelessAppServiceResponse **op)
{
    struct stateless_response *sr;
    if (!op) return E_INVALIDARG;
    *op = NULL;
    if (!(sr = calloc(1, sizeof(*sr)))) return E_OUTOFMEMORY;
    sr->IStatelessAppServiceResponse_iface.lpVtbl = &sresp_vtbl;
    sr->ref = 1;
    sr->status = StatelessAppServiceResponseStatus_AppNotInstalled;
    CoCreateFreeThreadedMarshaler((IUnknown *)&sr->IStatelessAppServiceResponse_iface, &sr->ftm);
    InterlockedIncrement(&module_ref);
    return generic_async_obj_create(&IID_IAsyncOperation_StatelessAppServiceResponse,
                                    S_OK, (IUnknown *)&sr->IStatelessAppServiceResponse_iface, (void **)op);
}

static const IAppServiceConnectionStaticsVtbl cstat_vtbl =
{
    cstat_QI, cstat_AddRef, cstat_Release, cstat_GetIids, cstat_GetRCN, cstat_GetTL,
    cstat_SendStatelessMessageAsync,
};

static struct conn_factory conn_factory_singleton =
{
    { &cfac_vtbl },
    { &cstat_vtbl },
    1,
};

/* =====================================================================
 * Empty IVectorView<AppInfo*> + AppServiceCatalog
 * ===================================================================== */
struct empty_appinfo_iter
{
    IIterator_AppInfo IIterator_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_appinfo_iter *impl_from_ai_iter(IIterator_AppInfo *i)
{
    return CONTAINING_RECORD(i, struct empty_appinfo_iter, IIterator_iface);
}

static HRESULT WINAPI ai_iter_QI(IIterator_AppInfo *iface, REFIID iid, void **out)
{
    struct empty_appinfo_iter *impl = impl_from_ai_iter(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_AppInfo))
    {
        *out = &impl->IIterator_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ai_iter_AddRef(IIterator_AppInfo *i) { return InterlockedIncrement(&impl_from_ai_iter(i)->ref); }
static ULONG WINAPI ai_iter_Release(IIterator_AppInfo *i)
{
    struct empty_appinfo_iter *impl = impl_from_ai_iter(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI ai_iter_GetIids(IIterator_AppInfo *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IIterator_AppInfo };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ai_iter_GetRCN(IIterator_AppInfo *i, HSTRING *n)
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.AppInfo>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, n);
}
static HRESULT WINAPI ai_iter_GetTL(IIterator_AppInfo *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ai_iter_get_Current(IIterator_AppInfo *i, IAppInfo **v) { if (v) *v = NULL; return E_BOUNDS; }
static HRESULT WINAPI ai_iter_get_HasCurrent(IIterator_AppInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI ai_iter_MoveNext(IIterator_AppInfo *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI ai_iter_GetMany(IIterator_AppInfo *i, UINT32 cap, IAppInfo **items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IIterator_AppInfoVtbl ai_iter_vtbl =
{
    ai_iter_QI, ai_iter_AddRef, ai_iter_Release, ai_iter_GetIids, ai_iter_GetRCN, ai_iter_GetTL,
    ai_iter_get_Current, ai_iter_get_HasCurrent, ai_iter_MoveNext, ai_iter_GetMany,
};

struct empty_appinfo_vec
{
    IVectorView_AppInfo IVectorView_iface;
    IIterable_AppInfo IIterable_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_appinfo_vec *impl_from_ai_vec(IVectorView_AppInfo *i)
{
    return CONTAINING_RECORD(i, struct empty_appinfo_vec, IVectorView_iface);
}
static inline struct empty_appinfo_vec *impl_from_ai_able(IIterable_AppInfo *i)
{
    return CONTAINING_RECORD(i, struct empty_appinfo_vec, IIterable_iface);
}

static HRESULT WINAPI ai_vec_QI(IVectorView_AppInfo *iface, REFIID iid, void **out)
{
    struct empty_appinfo_vec *impl = impl_from_ai_vec(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_AppInfo))
    {
        *out = &impl->IVectorView_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_AppInfo))
    {
        *out = &impl->IIterable_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ai_vec_AddRef(IVectorView_AppInfo *i) { return InterlockedIncrement(&impl_from_ai_vec(i)->ref); }
static ULONG WINAPI ai_vec_Release(IVectorView_AppInfo *i)
{
    struct empty_appinfo_vec *impl = impl_from_ai_vec(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI ai_vec_GetIids(IVectorView_AppInfo *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IVectorView_AppInfo, IID_IIterable_AppInfo };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ai_vec_GetRCN(IVectorView_AppInfo *i, HSTRING *n)
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.AppInfo>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, n);
}
static HRESULT WINAPI ai_vec_GetTL(IVectorView_AppInfo *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ai_vec_GetAt(IVectorView_AppInfo *i, UINT32 idx, IAppInfo **v) { if (v) *v = NULL; return E_BOUNDS; }
static HRESULT WINAPI ai_vec_get_Size(IVectorView_AppInfo *i, UINT32 *size) { if (!size) return E_INVALIDARG; *size = 0; return S_OK; }
static HRESULT WINAPI ai_vec_IndexOf(IVectorView_AppInfo *i, IAppInfo *v, UINT32 *idx, boolean *found)
{
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0; *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI ai_vec_GetMany(IVectorView_AppInfo *i, UINT32 start, UINT32 cap, IAppInfo **items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IVectorView_AppInfoVtbl ai_vec_vtbl =
{
    ai_vec_QI, ai_vec_AddRef, ai_vec_Release, ai_vec_GetIids, ai_vec_GetRCN, ai_vec_GetTL,
    ai_vec_GetAt, ai_vec_get_Size, ai_vec_IndexOf, ai_vec_GetMany,
};

static HRESULT WINAPI ai_able_QI(IIterable_AppInfo *i, REFIID iid, void **out) { return ai_vec_QI(&impl_from_ai_able(i)->IVectorView_iface, iid, out); }
static ULONG WINAPI ai_able_AddRef(IIterable_AppInfo *i) { return ai_vec_AddRef(&impl_from_ai_able(i)->IVectorView_iface); }
static ULONG WINAPI ai_able_Release(IIterable_AppInfo *i) { return ai_vec_Release(&impl_from_ai_able(i)->IVectorView_iface); }
static HRESULT WINAPI ai_able_GetIids(IIterable_AppInfo *i, ULONG *c, IID **id) { return ai_vec_GetIids(&impl_from_ai_able(i)->IVectorView_iface, c, id); }
static HRESULT WINAPI ai_able_GetRCN(IIterable_AppInfo *i, HSTRING *n) { return ai_vec_GetRCN(&impl_from_ai_able(i)->IVectorView_iface, n); }
static HRESULT WINAPI ai_able_GetTL(IIterable_AppInfo *i, TrustLevel *l) { return ai_vec_GetTL(&impl_from_ai_able(i)->IVectorView_iface, l); }
static HRESULT WINAPI ai_able_First(IIterable_AppInfo *i, IIterator_AppInfo **out)
{
    struct empty_appinfo_iter *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &ai_iter_vtbl;
    it->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&it->IIterator_iface, &it->ftm);
    InterlockedIncrement(&module_ref);
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_AppInfoVtbl ai_able_vtbl =
{
    ai_able_QI, ai_able_AddRef, ai_able_Release, ai_able_GetIids, ai_able_GetRCN, ai_able_GetTL,
    ai_able_First,
};

struct catalog_factory
{
    IActivationFactory IActivationFactory_iface;
    IAppServiceCatalogStatics IAppServiceCatalogStatics_iface;
    LONG ref;
};

static inline struct catalog_factory *impl_from_catfac(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct catalog_factory, IActivationFactory_iface);
}
static inline struct catalog_factory *impl_from_catstat(IAppServiceCatalogStatics *i)
{
    return CONTAINING_RECORD(i, struct catalog_factory, IAppServiceCatalogStatics_iface);
}

static HRESULT WINAPI catfac_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct catalog_factory *impl = impl_from_catfac(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppServiceCatalogStatics))
    {
        *out = &impl->IAppServiceCatalogStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI catfac_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_catfac(i)->ref); }
static ULONG WINAPI catfac_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_catfac(i)->ref); }
static HRESULT WINAPI catfac_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IAppServiceCatalogStatics };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI catfac_GetRCN(IActivationFactory *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceCatalog,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppService_AppServiceCatalog), n);
}
static HRESULT WINAPI catfac_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI catfac_ActivateInstance(IActivationFactory *i, IInspectable **inst) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl catfac_vtbl =
{
    catfac_QI, catfac_AddRef, catfac_Release, catfac_GetIids, catfac_GetRCN, catfac_GetTL, catfac_ActivateInstance,
};

static HRESULT WINAPI catstat_QI(IAppServiceCatalogStatics *i, REFIID iid, void **out) { return catfac_QI(&impl_from_catstat(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI catstat_AddRef(IAppServiceCatalogStatics *i) { return catfac_AddRef(&impl_from_catstat(i)->IActivationFactory_iface); }
static ULONG WINAPI catstat_Release(IAppServiceCatalogStatics *i) { return catfac_Release(&impl_from_catstat(i)->IActivationFactory_iface); }
static HRESULT WINAPI catstat_GetIids(IAppServiceCatalogStatics *i, ULONG *c, IID **id) { return catfac_GetIids(&impl_from_catstat(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI catstat_GetRCN(IAppServiceCatalogStatics *i, HSTRING *n) { return catfac_GetRCN(&impl_from_catstat(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI catstat_GetTL(IAppServiceCatalogStatics *i, TrustLevel *l) { return catfac_GetTL(&impl_from_catstat(i)->IActivationFactory_iface, l); }
static HRESULT WINAPI catstat_FindAppServiceProvidersAsync(IAppServiceCatalogStatics *i, HSTRING name,
    IAsyncOperation_IVectorView_AppInfo **op)
{
    struct empty_appinfo_vec *vec;

    TRACE("iface %p, name %s, op %p.\n", i, debugstr_hstring(name), op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    if (!(vec = calloc(1, sizeof(*vec)))) return E_OUTOFMEMORY;
    vec->IVectorView_iface.lpVtbl = &ai_vec_vtbl;
    vec->IIterable_iface.lpVtbl = &ai_able_vtbl;
    vec->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&vec->IVectorView_iface, &vec->ftm);
    InterlockedIncrement(&module_ref);

    return generic_async_obj_create(&IID_IAsyncOperation_IVectorView_AppInfo,
                                    S_OK, (IUnknown *)&vec->IVectorView_iface, (void **)op);
}

static const IAppServiceCatalogStaticsVtbl catstat_vtbl =
{
    catstat_QI, catstat_AddRef, catstat_Release, catstat_GetIids, catstat_GetRCN, catstat_GetTL,
    catstat_FindAppServiceProvidersAsync,
};

static struct catalog_factory catalog_factory_singleton =
{
    { &catfac_vtbl },
    { &catstat_vtbl },
    1,
};

HRESULT WINAPI DllCanUnloadNow(void)
{
    return module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);
    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_AppService_AppServiceConnection))
        return IActivationFactory_QueryInterface(&conn_factory_singleton.IActivationFactory_iface,
                                                 &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_AppService_AppServiceCatalog))
        return IActivationFactory_QueryInterface(&catalog_factory_singleton.IActivationFactory_iface,
                                                 &IID_IActivationFactory, (void **)factory);

    return CLASS_E_CLASSNOTAVAILABLE;
}
