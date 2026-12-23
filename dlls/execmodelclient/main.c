/*
 * WinRT Windows.ApplicationModel.Background.BackgroundExecutionManager Implementation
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
#define WIDL_using_Windows_ApplicationModel_Background
#include "windows.foundation.h"
#include "windows.applicationmodel.background.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(execmodel);

static LONG module_ref = 0;
static LONG async_next_id = 0;

static HRESULT alloc_iids(const IID *src, ULONG count, ULONG *iid_count, IID **iids)
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = count;
    *iids = CoTaskMemAlloc(count * sizeof(IID));
    if (!*iids) return E_OUTOFMEMORY;
    memcpy(*iids, src, count * sizeof(IID));
    return S_OK;
}

static HRESULT create_hstring(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    if (!str || !str[0])
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

/* =====================================================================
 * Completed IAsyncOperation<BackgroundAccessStatus>
 * ===================================================================== */
struct async_op_status
{
    IAsyncOperation_BackgroundAccessStatus IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    BackgroundAccessStatus result;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_BackgroundAccessStatus *handler;
};

static inline struct async_op_status *status_op_from_op(IAsyncOperation_BackgroundAccessStatus *iface)
{
    return CONTAINING_RECORD(iface, struct async_op_status, IAsyncOperation_iface);
}

static inline struct async_op_status *status_op_from_info(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct async_op_status, IAsyncInfo_iface);
}

static HRESULT WINAPI status_op_QueryInterface(IAsyncOperation_BackgroundAccessStatus *iface,
        REFIID iid, void **out)
{
    struct async_op_status *impl = status_op_from_op(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_BackgroundAccessStatus))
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

static ULONG WINAPI status_op_AddRef(IAsyncOperation_BackgroundAccessStatus *iface)
{
    return InterlockedIncrement(&status_op_from_op(iface)->ref);
}

static ULONG WINAPI status_op_Release(IAsyncOperation_BackgroundAccessStatus *iface)
{
    struct async_op_status *impl = status_op_from_op(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncOperationCompletedHandler_BackgroundAccessStatus_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI status_op_GetIids(IAsyncOperation_BackgroundAccessStatus *iface,
        ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IAsyncOperation_BackgroundAccessStatus, IID_IAsyncInfo };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI status_op_GetRuntimeClassName(IAsyncOperation_BackgroundAccessStatus *iface,
        HSTRING *name)
{
    return create_hstring(L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.Background.BackgroundAccessStatus>", name);
}

static HRESULT WINAPI status_op_GetTrustLevel(IAsyncOperation_BackgroundAccessStatus *iface,
        TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI status_op_put_Completed(IAsyncOperation_BackgroundAccessStatus *iface,
        IAsyncOperationCompletedHandler_BackgroundAccessStatus *handler)
{
    struct async_op_status *impl = status_op_from_op(iface);

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_BackgroundAccessStatus_AddRef(handler);
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler)
    {
        IAsyncOperation_BackgroundAccessStatus_AddRef(iface);
        IAsyncOperationCompletedHandler_BackgroundAccessStatus_AddRef(handler);
        IAsyncOperationCompletedHandler_BackgroundAccessStatus_Invoke(handler, iface, Completed);
        IAsyncOperationCompletedHandler_BackgroundAccessStatus_Release(handler);
        IAsyncOperation_BackgroundAccessStatus_Release(iface);
    }
    return S_OK;
}

static HRESULT WINAPI status_op_get_Completed(IAsyncOperation_BackgroundAccessStatus *iface,
        IAsyncOperationCompletedHandler_BackgroundAccessStatus **handler)
{
    struct async_op_status *impl = status_op_from_op(iface);

    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_BackgroundAccessStatus_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI status_op_GetResults(IAsyncOperation_BackgroundAccessStatus *iface,
        BackgroundAccessStatus *results)
{
    struct async_op_status *impl = status_op_from_op(iface);

    if (!results) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *results = impl->result;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const IAsyncOperation_BackgroundAccessStatusVtbl status_op_vtbl =
{
    status_op_QueryInterface,
    status_op_AddRef,
    status_op_Release,
    status_op_GetIids,
    status_op_GetRuntimeClassName,
    status_op_GetTrustLevel,
    status_op_put_Completed,
    status_op_get_Completed,
    status_op_GetResults,
};

static HRESULT WINAPI status_info_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    return status_op_QueryInterface(&status_op_from_info(iface)->IAsyncOperation_iface, iid, out);
}

static ULONG WINAPI status_info_AddRef(IAsyncInfo *iface)
{
    return status_op_AddRef(&status_op_from_info(iface)->IAsyncOperation_iface);
}

static ULONG WINAPI status_info_Release(IAsyncInfo *iface)
{
    return status_op_Release(&status_op_from_info(iface)->IAsyncOperation_iface);
}

static HRESULT WINAPI status_info_GetIids(IAsyncInfo *iface, ULONG *count, IID **iids)
{
    return status_op_GetIids(&status_op_from_info(iface)->IAsyncOperation_iface, count, iids);
}

static HRESULT WINAPI status_info_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *name)
{
    return status_op_GetRuntimeClassName(&status_op_from_info(iface)->IAsyncOperation_iface, name);
}

static HRESULT WINAPI status_info_GetTrustLevel(IAsyncInfo *iface, TrustLevel *level)
{
    return status_op_GetTrustLevel(&status_op_from_info(iface)->IAsyncOperation_iface, level);
}

static HRESULT WINAPI status_info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct async_op_status *impl = status_op_from_info(iface);

    if (!id) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *id = impl->id;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI status_info_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct async_op_status *impl = status_op_from_info(iface);

    if (!status) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *status = Completed;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI status_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct async_op_status *impl = status_op_from_info(iface);

    if (!error_code) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *error_code = S_OK;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI status_info_Cancel(IAsyncInfo *iface)
{
    struct async_op_status *impl = status_op_from_info(iface);

    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI status_info_Close(IAsyncInfo *iface)
{
    struct async_op_status *impl = status_op_from_info(iface);
    IAsyncOperationCompletedHandler_BackgroundAccessStatus *handler;

    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    handler = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler) IAsyncOperationCompletedHandler_BackgroundAccessStatus_Release(handler);
    return S_OK;
}

static const IAsyncInfoVtbl status_info_vtbl =
{
    status_info_QueryInterface,
    status_info_AddRef,
    status_info_Release,
    status_info_GetIids,
    status_info_GetRuntimeClassName,
    status_info_GetTrustLevel,
    status_info_get_Id,
    status_info_get_Status,
    status_info_get_ErrorCode,
    status_info_Cancel,
    status_info_Close,
};

static HRESULT create_status_async_op(BackgroundAccessStatus value,
        IAsyncOperation_BackgroundAccessStatus **out)
{
    struct async_op_status *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAsyncOperation_iface.lpVtbl = &status_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &status_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&async_next_id);
    impl->result = value;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<boolean>
 * ===================================================================== */
struct async_op_bool
{
    IAsyncOperation_boolean IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    boolean result;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_boolean *handler;
};

static inline struct async_op_bool *bool_op_from_op(IAsyncOperation_boolean *iface)
{
    return CONTAINING_RECORD(iface, struct async_op_bool, IAsyncOperation_iface);
}

static inline struct async_op_bool *bool_op_from_info(IAsyncInfo *iface)
{
    return CONTAINING_RECORD(iface, struct async_op_bool, IAsyncInfo_iface);
}

static HRESULT WINAPI bool_op_QueryInterface(IAsyncOperation_boolean *iface, REFIID iid, void **out)
{
    struct async_op_bool *impl = bool_op_from_op(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_boolean))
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

static ULONG WINAPI bool_op_AddRef(IAsyncOperation_boolean *iface)
{
    return InterlockedIncrement(&bool_op_from_op(iface)->ref);
}

static ULONG WINAPI bool_op_Release(IAsyncOperation_boolean *iface)
{
    struct async_op_bool *impl = bool_op_from_op(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI bool_op_GetIids(IAsyncOperation_boolean *iface, ULONG *count, IID **iids)
{
    const IID list[2] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI bool_op_GetRuntimeClassName(IAsyncOperation_boolean *iface, HSTRING *name)
{
    return create_hstring(L"Windows.Foundation.IAsyncOperation`1<Boolean>", name);
}

static HRESULT WINAPI bool_op_GetTrustLevel(IAsyncOperation_boolean *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI bool_op_put_Completed(IAsyncOperation_boolean *iface,
        IAsyncOperationCompletedHandler_boolean *handler)
{
    struct async_op_bool *impl = bool_op_from_op(iface);

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return RO_E_CLOSED;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_boolean_AddRef(handler);
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler)
    {
        IAsyncOperation_boolean_AddRef(iface);
        IAsyncOperationCompletedHandler_boolean_AddRef(handler);
        IAsyncOperationCompletedHandler_boolean_Invoke(handler, iface, Completed);
        IAsyncOperationCompletedHandler_boolean_Release(handler);
        IAsyncOperation_boolean_Release(iface);
    }
    return S_OK;
}

static HRESULT WINAPI bool_op_get_Completed(IAsyncOperation_boolean *iface,
        IAsyncOperationCompletedHandler_boolean **handler)
{
    struct async_op_bool *impl = bool_op_from_op(iface);

    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_boolean_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bool_op_GetResults(IAsyncOperation_boolean *iface, boolean *results)
{
    struct async_op_bool *impl = bool_op_from_op(iface);

    if (!results) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *results = impl->result;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const IAsyncOperation_booleanVtbl bool_op_vtbl =
{
    bool_op_QueryInterface,
    bool_op_AddRef,
    bool_op_Release,
    bool_op_GetIids,
    bool_op_GetRuntimeClassName,
    bool_op_GetTrustLevel,
    bool_op_put_Completed,
    bool_op_get_Completed,
    bool_op_GetResults,
};

static HRESULT WINAPI bool_info_QueryInterface(IAsyncInfo *iface, REFIID iid, void **out)
{
    return bool_op_QueryInterface(&bool_op_from_info(iface)->IAsyncOperation_iface, iid, out);
}

static ULONG WINAPI bool_info_AddRef(IAsyncInfo *iface)
{
    return bool_op_AddRef(&bool_op_from_info(iface)->IAsyncOperation_iface);
}

static ULONG WINAPI bool_info_Release(IAsyncInfo *iface)
{
    return bool_op_Release(&bool_op_from_info(iface)->IAsyncOperation_iface);
}

static HRESULT WINAPI bool_info_GetIids(IAsyncInfo *iface, ULONG *count, IID **iids)
{
    return bool_op_GetIids(&bool_op_from_info(iface)->IAsyncOperation_iface, count, iids);
}

static HRESULT WINAPI bool_info_GetRuntimeClassName(IAsyncInfo *iface, HSTRING *name)
{
    return bool_op_GetRuntimeClassName(&bool_op_from_info(iface)->IAsyncOperation_iface, name);
}

static HRESULT WINAPI bool_info_GetTrustLevel(IAsyncInfo *iface, TrustLevel *level)
{
    return bool_op_GetTrustLevel(&bool_op_from_info(iface)->IAsyncOperation_iface, level);
}

static HRESULT WINAPI bool_info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct async_op_bool *impl = bool_op_from_info(iface);

    if (!id) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *id = impl->id;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bool_info_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct async_op_bool *impl = bool_op_from_info(iface);

    if (!status) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *status = Completed;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bool_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct async_op_bool *impl = bool_op_from_info(iface);

    if (!error_code) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    *error_code = S_OK;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bool_info_Cancel(IAsyncInfo *iface)
{
    struct async_op_bool *impl = bool_op_from_info(iface);

    AcquireSRWLockShared(&impl->lock);
    if (impl->closed)
    {
        ReleaseSRWLockShared(&impl->lock);
        return RO_E_CLOSED;
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI bool_info_Close(IAsyncInfo *iface)
{
    struct async_op_bool *impl = bool_op_from_info(iface);
    IAsyncOperationCompletedHandler_boolean *handler;

    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    handler = impl->handler;
    impl->handler = NULL;
    ReleaseSRWLockExclusive(&impl->lock);

    if (handler) IAsyncOperationCompletedHandler_boolean_Release(handler);
    return S_OK;
}

static const IAsyncInfoVtbl bool_info_vtbl =
{
    bool_info_QueryInterface,
    bool_info_AddRef,
    bool_info_Release,
    bool_info_GetIids,
    bool_info_GetRuntimeClassName,
    bool_info_GetTrustLevel,
    bool_info_get_Id,
    bool_info_get_Status,
    bool_info_get_ErrorCode,
    bool_info_Cancel,
    bool_info_Close,
};

static HRESULT create_bool_async_op(boolean value, IAsyncOperation_boolean **out)
{
    struct async_op_bool *impl;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAsyncOperation_iface.lpVtbl = &bool_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &bool_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&async_next_id);
    impl->result = !!value;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * BackgroundExecutionManager Statics (1..3)
 * ===================================================================== */
struct execution_manager_statics
{
    IActivationFactory IActivationFactory_iface;
    IBackgroundExecutionManagerStatics IBackgroundExecutionManagerStatics_iface;
    IBackgroundExecutionManagerStatics2 IBackgroundExecutionManagerStatics2_iface;
    IBackgroundExecutionManagerStatics3 IBackgroundExecutionManagerStatics3_iface;
    LONG ref;
};

static inline struct execution_manager_statics *em_from_factory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct execution_manager_statics, IActivationFactory_iface);
}

static inline struct execution_manager_statics *em_from_statics(IBackgroundExecutionManagerStatics *iface)
{
    return CONTAINING_RECORD(iface, struct execution_manager_statics, IBackgroundExecutionManagerStatics_iface);
}

static inline struct execution_manager_statics *em_from_statics2(IBackgroundExecutionManagerStatics2 *iface)
{
    return CONTAINING_RECORD(iface, struct execution_manager_statics, IBackgroundExecutionManagerStatics2_iface);
}

static inline struct execution_manager_statics *em_from_statics3(IBackgroundExecutionManagerStatics3 *iface)
{
    return CONTAINING_RECORD(iface, struct execution_manager_statics, IBackgroundExecutionManagerStatics3_iface);
}

static HRESULT WINAPI em_factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct execution_manager_statics *impl = em_from_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundExecutionManagerStatics))
    {
        *out = &impl->IBackgroundExecutionManagerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundExecutionManagerStatics2))
    {
        *out = &impl->IBackgroundExecutionManagerStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IBackgroundExecutionManagerStatics3))
    {
        *out = &impl->IBackgroundExecutionManagerStatics3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    WARN("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI em_factory_AddRef(IActivationFactory *iface)
{
    return InterlockedIncrement(&em_from_factory(iface)->ref);
}

static ULONG WINAPI em_factory_Release(IActivationFactory *iface)
{
    return InterlockedDecrement(&em_from_factory(iface)->ref);
}

static HRESULT WINAPI em_factory_GetIids(IActivationFactory *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IActivationFactory,
        IID_IBackgroundExecutionManagerStatics,
        IID_IBackgroundExecutionManagerStatics2,
        IID_IBackgroundExecutionManagerStatics3,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI em_factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *name)
{
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI em_factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = PartialTrust;
    return S_OK;
}

static HRESULT WINAPI em_factory_ActivateInstance(IActivationFactory *iface, IInspectable **instance)
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl em_factory_vtbl =
{
    em_factory_QueryInterface,
    em_factory_AddRef,
    em_factory_Release,
    em_factory_GetIids,
    em_factory_GetRuntimeClassName,
    em_factory_GetTrustLevel,
    em_factory_ActivateInstance,
};

/* IBackgroundExecutionManagerStatics */
static HRESULT WINAPI em_statics_QueryInterface(IBackgroundExecutionManagerStatics *iface, REFIID iid, void **out)
{
    return em_factory_QueryInterface(&em_from_statics(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI em_statics_AddRef(IBackgroundExecutionManagerStatics *iface)
{
    return em_factory_AddRef(&em_from_statics(iface)->IActivationFactory_iface);
}

static ULONG WINAPI em_statics_Release(IBackgroundExecutionManagerStatics *iface)
{
    return em_factory_Release(&em_from_statics(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI em_statics_GetIids(IBackgroundExecutionManagerStatics *iface, ULONG *count, IID **iids)
{
    return em_factory_GetIids(&em_from_statics(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI em_statics_GetRuntimeClassName(IBackgroundExecutionManagerStatics *iface, HSTRING *name)
{
    return em_factory_GetRuntimeClassName(&em_from_statics(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI em_statics_GetTrustLevel(IBackgroundExecutionManagerStatics *iface, TrustLevel *level)
{
    return em_factory_GetTrustLevel(&em_from_statics(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI em_statics_RequestAccessAsync(IBackgroundExecutionManagerStatics *iface,
        IAsyncOperation_BackgroundAccessStatus **operation)
{
    TRACE("iface %p, operation %p.\n", iface, operation);
    return create_status_async_op(BackgroundAccessStatus_AlwaysAllowed, operation);
}

static HRESULT WINAPI em_statics_RequestAccessForApplicationAsync(IBackgroundExecutionManagerStatics *iface,
        HSTRING application_id, IAsyncOperation_BackgroundAccessStatus **operation)
{
    TRACE("iface %p, application_id %s, operation %p.\n", iface, debugstr_hstring(application_id), operation);
    return create_status_async_op(BackgroundAccessStatus_AlwaysAllowed, operation);
}

static HRESULT WINAPI em_statics_RemoveAccess(IBackgroundExecutionManagerStatics *iface)
{
    TRACE("iface %p.\n", iface);
    return S_OK;
}

static HRESULT WINAPI em_statics_RemoveAccessForApplication(IBackgroundExecutionManagerStatics *iface,
        HSTRING application_id)
{
    TRACE("iface %p, application_id %s.\n", iface, debugstr_hstring(application_id));
    return S_OK;
}

static HRESULT WINAPI em_statics_GetAccessStatus(IBackgroundExecutionManagerStatics *iface,
        BackgroundAccessStatus *status)
{
    TRACE("iface %p, status %p.\n", iface, status);
    if (!status) return E_INVALIDARG;
    *status = BackgroundAccessStatus_AlwaysAllowed;
    return S_OK;
}

static HRESULT WINAPI em_statics_GetAccessStatusForApplication(IBackgroundExecutionManagerStatics *iface,
        HSTRING application_id, BackgroundAccessStatus *status)
{
    TRACE("iface %p, application_id %s, status %p.\n", iface, debugstr_hstring(application_id), status);
    if (!status) return E_INVALIDARG;
    *status = BackgroundAccessStatus_AlwaysAllowed;
    return S_OK;
}

static const IBackgroundExecutionManagerStaticsVtbl em_statics_vtbl =
{
    em_statics_QueryInterface,
    em_statics_AddRef,
    em_statics_Release,
    em_statics_GetIids,
    em_statics_GetRuntimeClassName,
    em_statics_GetTrustLevel,
    em_statics_RequestAccessAsync,
    em_statics_RequestAccessForApplicationAsync,
    em_statics_RemoveAccess,
    em_statics_RemoveAccessForApplication,
    em_statics_GetAccessStatus,
    em_statics_GetAccessStatusForApplication,
};

/* IBackgroundExecutionManagerStatics2 */
static HRESULT WINAPI em_statics2_QueryInterface(IBackgroundExecutionManagerStatics2 *iface, REFIID iid, void **out)
{
    return em_factory_QueryInterface(&em_from_statics2(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI em_statics2_AddRef(IBackgroundExecutionManagerStatics2 *iface)
{
    return em_factory_AddRef(&em_from_statics2(iface)->IActivationFactory_iface);
}

static ULONG WINAPI em_statics2_Release(IBackgroundExecutionManagerStatics2 *iface)
{
    return em_factory_Release(&em_from_statics2(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI em_statics2_GetIids(IBackgroundExecutionManagerStatics2 *iface, ULONG *count, IID **iids)
{
    return em_factory_GetIids(&em_from_statics2(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI em_statics2_GetRuntimeClassName(IBackgroundExecutionManagerStatics2 *iface, HSTRING *name)
{
    return em_factory_GetRuntimeClassName(&em_from_statics2(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI em_statics2_GetTrustLevel(IBackgroundExecutionManagerStatics2 *iface, TrustLevel *level)
{
    return em_factory_GetTrustLevel(&em_from_statics2(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI em_statics2_RequestAccessKindAsync(IBackgroundExecutionManagerStatics2 *iface,
        BackgroundAccessRequestKind requested_access, HSTRING reason, IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, requested_access %d, reason %s, operation %p.\n",
            iface, requested_access, debugstr_hstring(reason), operation);
    return create_bool_async_op(TRUE, operation);
}

static const IBackgroundExecutionManagerStatics2Vtbl em_statics2_vtbl =
{
    em_statics2_QueryInterface,
    em_statics2_AddRef,
    em_statics2_Release,
    em_statics2_GetIids,
    em_statics2_GetRuntimeClassName,
    em_statics2_GetTrustLevel,
    em_statics2_RequestAccessKindAsync,
};

/* IBackgroundExecutionManagerStatics3 */
static HRESULT WINAPI em_statics3_QueryInterface(IBackgroundExecutionManagerStatics3 *iface, REFIID iid, void **out)
{
    return em_factory_QueryInterface(&em_from_statics3(iface)->IActivationFactory_iface, iid, out);
}

static ULONG WINAPI em_statics3_AddRef(IBackgroundExecutionManagerStatics3 *iface)
{
    return em_factory_AddRef(&em_from_statics3(iface)->IActivationFactory_iface);
}

static ULONG WINAPI em_statics3_Release(IBackgroundExecutionManagerStatics3 *iface)
{
    return em_factory_Release(&em_from_statics3(iface)->IActivationFactory_iface);
}

static HRESULT WINAPI em_statics3_GetIids(IBackgroundExecutionManagerStatics3 *iface, ULONG *count, IID **iids)
{
    return em_factory_GetIids(&em_from_statics3(iface)->IActivationFactory_iface, count, iids);
}

static HRESULT WINAPI em_statics3_GetRuntimeClassName(IBackgroundExecutionManagerStatics3 *iface, HSTRING *name)
{
    return em_factory_GetRuntimeClassName(&em_from_statics3(iface)->IActivationFactory_iface, name);
}

static HRESULT WINAPI em_statics3_GetTrustLevel(IBackgroundExecutionManagerStatics3 *iface, TrustLevel *level)
{
    return em_factory_GetTrustLevel(&em_from_statics3(iface)->IActivationFactory_iface, level);
}

static HRESULT WINAPI em_statics3_RequestAccessKindForModernStandbyAsync(IBackgroundExecutionManagerStatics3 *iface,
        BackgroundAccessRequestKind requested_access, HSTRING reason, IAsyncOperation_boolean **operation)
{
    TRACE("iface %p, requested_access %d, reason %s, operation %p.\n",
            iface, requested_access, debugstr_hstring(reason), operation);
    return create_bool_async_op(TRUE, operation);
}

static HRESULT WINAPI em_statics3_GetAccessStatusForModernStandby(IBackgroundExecutionManagerStatics3 *iface,
        BackgroundAccessStatus *status)
{
    TRACE("iface %p, status %p.\n", iface, status);
    if (!status) return E_INVALIDARG;
    *status = BackgroundAccessStatus_AlwaysAllowed;
    return S_OK;
}

static HRESULT WINAPI em_statics3_GetAccessStatusForModernStandbyForApplication(
        IBackgroundExecutionManagerStatics3 *iface, HSTRING application_id, BackgroundAccessStatus *status)
{
    TRACE("iface %p, application_id %s, status %p.\n", iface, debugstr_hstring(application_id), status);
    if (!status) return E_INVALIDARG;
    *status = BackgroundAccessStatus_AlwaysAllowed;
    return S_OK;
}

static const IBackgroundExecutionManagerStatics3Vtbl em_statics3_vtbl =
{
    em_statics3_QueryInterface,
    em_statics3_AddRef,
    em_statics3_Release,
    em_statics3_GetIids,
    em_statics3_GetRuntimeClassName,
    em_statics3_GetTrustLevel,
    em_statics3_RequestAccessKindForModernStandbyAsync,
    em_statics3_GetAccessStatusForModernStandby,
    em_statics3_GetAccessStatusForModernStandbyForApplication,
};

static struct execution_manager_statics em_statics =
{
    { &em_factory_vtbl },
    { &em_statics_vtbl },
    { &em_statics2_vtbl },
    { &em_statics3_vtbl },
    1,
};

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("module_ref=%ld.\n", module_ref);
    return module_ref ? S_FALSE : S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p) stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv) return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;
    BOOL has_null = FALSE;

    TRACE("class %s, factory %p.\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);

    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_Background_BackgroundExecutionManager))
        return IActivationFactory_QueryInterface(&em_statics.IActivationFactory_iface,
                &IID_IActivationFactory, (void **)factory);

    WARN("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}
