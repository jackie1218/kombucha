/*
 * Microsoft Store Install Service (InstallService.dll) - WinRT IAsyncOperation<T> implementations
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(installservice);

static LONG next_async_id = 0;

/* ============================================================================
 * IAsyncOperation<boolean>
 * ============================================================================ */

struct async_op_boolean
{
    IAsyncOperation_boolean IAsyncOperation_boolean_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;

    CRITICAL_SECTION cs;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    boolean closed;
    boolean result;
    boolean handler_set;
    IAsyncOperationCompletedHandler_boolean *handler;
};

static inline struct async_op_boolean *impl_from_IAsyncOperation_boolean(IAsyncOperation_boolean *iface)
{
    return CONTAINING_RECORD(iface, struct async_op_boolean, IAsyncOperation_boolean_iface);
}

static HRESULT WINAPI async_bool_QueryInterface(IAsyncOperation_boolean *iface, REFIID iid, void **out)
{
    struct async_op_boolean *impl = impl_from_IAsyncOperation_boolean(iface);

    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) ||
        IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperation_boolean))
    {
        *out = &impl->IAsyncOperation_boolean_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI async_bool_AddRef(IAsyncOperation_boolean *iface)
{
    struct async_op_boolean *impl = impl_from_IAsyncOperation_boolean(iface);
    return InterlockedIncrement(&impl->ref);
}

static ULONG WINAPI async_bool_Release(IAsyncOperation_boolean *iface)
{
    struct async_op_boolean *impl = impl_from_IAsyncOperation_boolean(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release(impl->handler);
        DeleteCriticalSection(&impl->cs);
        free(impl);
        installservice_unlock_module();
    }
    return ref;
}

static HRESULT WINAPI async_bool_GetIids(IAsyncOperation_boolean *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI async_bool_GetRuntimeClassName(IAsyncOperation_boolean *iface, HSTRING *class_name)
{
    static const WCHAR name[] = L"Windows.Foundation.IAsyncOperation`1<Boolean>";
    if (!class_name) return E_POINTER;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);
}

static HRESULT WINAPI async_bool_GetTrustLevel(IAsyncOperation_boolean *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI async_bool_put_Completed(IAsyncOperation_boolean *iface,
                                               IAsyncOperationCompletedHandler_boolean *handler)
{
    struct async_op_boolean *impl = impl_from_IAsyncOperation_boolean(iface);
    AsyncStatus status;

    EnterCriticalSection(&impl->cs);
    if (impl->closed)
    {
        LeaveCriticalSection(&impl->cs);
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->handler_set)
    {
        LeaveCriticalSection(&impl->cs);
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_boolean_AddRef(handler);
    status = impl->status;
    LeaveCriticalSection(&impl->cs);

    if (handler)
        IAsyncOperationCompletedHandler_boolean_Invoke(handler, iface, status);

    return S_OK;
}

static HRESULT WINAPI async_bool_get_Completed(IAsyncOperation_boolean *iface,
                                               IAsyncOperationCompletedHandler_boolean **handler)
{
    struct async_op_boolean *impl = impl_from_IAsyncOperation_boolean(iface);

    if (!handler) return E_POINTER;

    EnterCriticalSection(&impl->cs);
    if (impl->closed)
    {
        LeaveCriticalSection(&impl->cs);
        *handler = NULL;
        return E_ILLEGAL_METHOD_CALL;
    }
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_boolean_AddRef(*handler);
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI async_bool_GetResults(IAsyncOperation_boolean *iface, boolean *results)
{
    struct async_op_boolean *impl = impl_from_IAsyncOperation_boolean(iface);
    HRESULT hr;

    if (!results) return E_POINTER;

    EnterCriticalSection(&impl->cs);
    if (impl->closed)
    {
        LeaveCriticalSection(&impl->cs);
        *results = FALSE;
        return E_ILLEGAL_METHOD_CALL;
    }
    hr = impl->error_code;
    *results = SUCCEEDED(hr) ? impl->result : FALSE;
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static const IAsyncOperation_booleanVtbl async_bool_vtbl =
{
    async_bool_QueryInterface,
    async_bool_AddRef,
    async_bool_Release,
    async_bool_GetIids,
    async_bool_GetRuntimeClassName,
    async_bool_GetTrustLevel,
    async_bool_put_Completed,
    async_bool_get_Completed,
    async_bool_GetResults,
};

DEFINE_IINSPECTABLE(async_bool_info, IAsyncInfo, struct async_op_boolean, IAsyncOperation_boolean_iface)

static HRESULT WINAPI async_bool_info_get_Id(IAsyncInfo *iface, UINT32 *id)
{
    struct async_op_boolean *impl = impl_from_IAsyncInfo(iface);
    if (!id) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    if (impl->closed)
    {
        LeaveCriticalSection(&impl->cs);
        return E_ILLEGAL_METHOD_CALL;
    }
    *id = impl->id;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI async_bool_info_get_Status(IAsyncInfo *iface, AsyncStatus *status)
{
    struct async_op_boolean *impl = impl_from_IAsyncInfo(iface);
    if (!status) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    if (impl->closed)
    {
        LeaveCriticalSection(&impl->cs);
        return E_ILLEGAL_METHOD_CALL;
    }
    *status = impl->status;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI async_bool_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)
{
    struct async_op_boolean *impl = impl_from_IAsyncInfo(iface);
    if (!error_code) return E_POINTER;
    EnterCriticalSection(&impl->cs);
    if (impl->closed)
    {
        LeaveCriticalSection(&impl->cs);
        return E_ILLEGAL_METHOD_CALL;
    }
    *error_code = impl->error_code;
    LeaveCriticalSection(&impl->cs);
    return S_OK;
}

static HRESULT WINAPI async_bool_info_Cancel(IAsyncInfo *iface)
{
    struct async_op_boolean *impl = impl_from_IAsyncInfo(iface);
    HRESULT hr = S_OK;
    EnterCriticalSection(&impl->cs);
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;
    LeaveCriticalSection(&impl->cs);
    return hr;
}

static HRESULT WINAPI async_bool_info_Close(IAsyncInfo *iface)
{
    struct async_op_boolean *impl = impl_from_IAsyncInfo(iface);
    IAsyncOperationCompletedHandler_boolean *handler;

    EnterCriticalSection(&impl->cs);
    impl->closed = TRUE;
    handler = impl->handler;
    impl->handler = NULL;
    LeaveCriticalSection(&impl->cs);

    if (handler) IAsyncOperationCompletedHandler_boolean_Release(handler);
    return S_OK;
}

static const IAsyncInfoVtbl async_bool_info_vtbl =
{
    async_bool_info_QueryInterface,
    async_bool_info_AddRef,
    async_bool_info_Release,
    async_bool_info_GetIids,
    async_bool_info_GetRuntimeClassName,
    async_bool_info_GetTrustLevel,
    async_bool_info_get_Id,
    async_bool_info_get_Status,
    async_bool_info_get_ErrorCode,
    async_bool_info_Cancel,
    async_bool_info_Close,
};

HRESULT async_op_boolean_create(boolean value, HRESULT error_code, IAsyncOperation_boolean **out)
{
    struct async_op_boolean *impl;

    TRACE("value %d, error_code %#lx, out %p.\n", value, error_code, out);
    if (!out) return E_POINTER;
    *out = NULL;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IAsyncOperation_boolean_iface.lpVtbl = &async_bool_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &async_bool_info_vtbl;
    impl->ref = 1;
    InitializeCriticalSection(&impl->cs);
    impl->id = (UINT32)InterlockedIncrement(&next_async_id);
    impl->error_code = error_code;
    impl->status = SUCCEEDED(error_code) ? Completed : Error;
    impl->result = value;

    installservice_lock_module();
    *out = &impl->IAsyncOperation_boolean_iface;
    return S_OK;
}

/* ============================================================================
 * Macro for object-returning IAsyncOperation<T*> implementations
 * ============================================================================ */

#define DEFINE_ASYNC_OP_OBJECT(pfx, op_iface, handler_iface, result_iface, class_name_w)           \
struct async_op_##pfx                                                                              \
{                                                                                                  \
    op_iface op_iface##_iface;                                                                     \
    IAsyncInfo IAsyncInfo_iface;                                                                   \
    LONG ref;                                                                                      \
                                                                                                   \
    CRITICAL_SECTION cs;                                                                           \
    UINT32 id;                                                                                     \
    AsyncStatus status;                                                                            \
    HRESULT error_code;                                                                            \
    boolean closed;                                                                                \
    result_iface *result;                                                                          \
    boolean handler_set;                                                                           \
    handler_iface *handler;                                                                        \
};                                                                                                 \
                                                                                                   \
static inline struct async_op_##pfx *impl_from_##pfx(op_iface *iface)                              \
{                                                                                                  \
    return CONTAINING_RECORD(iface, struct async_op_##pfx, op_iface##_iface);                      \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_QueryInterface(op_iface *iface, REFIID iid, void **out)                \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_from_##pfx(iface);                                          \
    if (!out) return E_POINTER;                                                                    \
    if (IsEqualGUID(iid, &IID_IUnknown) ||                                                         \
        IsEqualGUID(iid, &IID_IInspectable) ||                                                     \
        IsEqualGUID(iid, &IID_IAgileObject) ||                                                     \
        IsEqualGUID(iid, &IID_##op_iface))                                                         \
    {                                                                                              \
        *out = &impl->op_iface##_iface;                                                            \
        IInspectable_AddRef(*out);                                                                 \
        return S_OK;                                                                               \
    }                                                                                              \
    if (IsEqualGUID(iid, &IID_IAsyncInfo))                                                         \
    {                                                                                              \
        *out = &impl->IAsyncInfo_iface;                                                            \
        IInspectable_AddRef(*out);                                                                 \
        return S_OK;                                                                               \
    }                                                                                              \
    *out = NULL;                                                                                   \
    return E_NOINTERFACE;                                                                          \
}                                                                                                  \
                                                                                                   \
static ULONG WINAPI pfx##_AddRef(op_iface *iface)                                                  \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_from_##pfx(iface);                                          \
    return InterlockedIncrement(&impl->ref);                                                       \
}                                                                                                  \
                                                                                                   \
static ULONG WINAPI pfx##_Release(op_iface *iface)                                                 \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_from_##pfx(iface);                                          \
    ULONG ref = InterlockedDecrement(&impl->ref);                                                  \
    if (!ref)                                                                                      \
    {                                                                                              \
        if (impl->handler) handler_iface##_Release(impl->handler);                                 \
        if (impl->result) result_iface##_Release(impl->result);                                    \
        DeleteCriticalSection(&impl->cs);                                                          \
        free(impl);                                                                                \
        installservice_unlock_module();                                                            \
    }                                                                                              \
    return ref;                                                                                    \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_GetIids(op_iface *iface, ULONG *iid_count, IID **iids)                 \
{                                                                                                  \
    const IID list[] = { IID_##op_iface, IID_IAsyncInfo };                                         \
    return installservice_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);                     \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_GetRuntimeClassName(op_iface *iface, HSTRING *class_name)              \
{                                                                                                  \
    static const WCHAR name[] = class_name_w;                                                      \
    if (!class_name) return E_POINTER;                                                             \
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, class_name);                            \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_GetTrustLevel(op_iface *iface, TrustLevel *trust_level)                \
{                                                                                                  \
    if (!trust_level) return E_POINTER;                                                            \
    *trust_level = BaseTrust;                                                                      \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_put_Completed(op_iface *iface, handler_iface *handler)                 \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_from_##pfx(iface);                                          \
    AsyncStatus status;                                                                            \
                                                                                                   \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed)                                                                              \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        return E_ILLEGAL_METHOD_CALL;                                                              \
    }                                                                                              \
    if (impl->handler_set)                                                                         \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;                                                      \
    }                                                                                              \
    impl->handler_set = TRUE;                                                                      \
    impl->handler = handler;                                                                       \
    if (handler) handler_iface##_AddRef(handler);                                                  \
    status = impl->status;                                                                         \
    LeaveCriticalSection(&impl->cs);                                                               \
                                                                                                   \
    if (handler)                                                                                   \
        handler_iface##_Invoke(handler, iface, status);                                            \
                                                                                                   \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_get_Completed(op_iface *iface, handler_iface **handler)                \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_from_##pfx(iface);                                          \
    if (!handler) return E_POINTER;                                                                \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed)                                                                              \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        *handler = NULL;                                                                           \
        return E_ILLEGAL_METHOD_CALL;                                                              \
    }                                                                                              \
    *handler = impl->handler;                                                                      \
    if (*handler) handler_iface##_AddRef(*handler);                                                \
    LeaveCriticalSection(&impl->cs);                                                               \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_GetResults(op_iface *iface, result_iface **results)                    \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_from_##pfx(iface);                                          \
    HRESULT hr;                                                                                    \
    if (!results) return E_POINTER;                                                                \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed)                                                                              \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        *results = NULL;                                                                           \
        return E_ILLEGAL_METHOD_CALL;                                                              \
    }                                                                                              \
    hr = impl->error_code;                                                                         \
    if (SUCCEEDED(hr) && impl->result)                                                             \
    {                                                                                              \
        *results = impl->result;                                                                   \
        result_iface##_AddRef(*results);                                                           \
    }                                                                                              \
    else                                                                                           \
    {                                                                                              \
        *results = NULL;                                                                           \
    }                                                                                              \
    LeaveCriticalSection(&impl->cs);                                                               \
    return hr;                                                                                     \
}                                                                                                  \
                                                                                                   \
static const op_iface##Vtbl pfx##_vtbl =                                                           \
{                                                                                                  \
    pfx##_QueryInterface,                                                                          \
    pfx##_AddRef,                                                                                  \
    pfx##_Release,                                                                                 \
    pfx##_GetIids,                                                                                 \
    pfx##_GetRuntimeClassName,                                                                     \
    pfx##_GetTrustLevel,                                                                           \
    pfx##_put_Completed,                                                                           \
    pfx##_get_Completed,                                                                           \
    pfx##_GetResults,                                                                              \
};                                                                                                 \
                                                                                                   \
DEFINE_IINSPECTABLE_(pfx##_info, IAsyncInfo, struct async_op_##pfx,                                \
                     impl_##pfx##_from_IAsyncInfo, IAsyncInfo_iface, &impl->op_iface##_iface)      \
                                                                                                   \
static HRESULT WINAPI pfx##_info_get_Id(IAsyncInfo *iface, UINT32 *id)                             \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_##pfx##_from_IAsyncInfo(iface);                             \
    if (!id) return E_POINTER;                                                                     \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed)                                                                              \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        return E_ILLEGAL_METHOD_CALL;                                                              \
    }                                                                                              \
    *id = impl->id;                                                                                \
    LeaveCriticalSection(&impl->cs);                                                               \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_info_get_Status(IAsyncInfo *iface, AsyncStatus *status)                \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_##pfx##_from_IAsyncInfo(iface);                             \
    if (!status) return E_POINTER;                                                                 \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed)                                                                              \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        return E_ILLEGAL_METHOD_CALL;                                                              \
    }                                                                                              \
    *status = impl->status;                                                                        \
    LeaveCriticalSection(&impl->cs);                                                               \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_info_get_ErrorCode(IAsyncInfo *iface, HRESULT *error_code)             \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_##pfx##_from_IAsyncInfo(iface);                             \
    if (!error_code) return E_POINTER;                                                             \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed)                                                                              \
    {                                                                                              \
        LeaveCriticalSection(&impl->cs);                                                           \
        return E_ILLEGAL_METHOD_CALL;                                                              \
    }                                                                                              \
    *error_code = impl->error_code;                                                                \
    LeaveCriticalSection(&impl->cs);                                                               \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_info_Cancel(IAsyncInfo *iface)                                         \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_##pfx##_from_IAsyncInfo(iface);                             \
    HRESULT hr = S_OK;                                                                             \
    EnterCriticalSection(&impl->cs);                                                               \
    if (impl->closed) hr = E_ILLEGAL_METHOD_CALL;                                                  \
    LeaveCriticalSection(&impl->cs);                                                               \
    return hr;                                                                                     \
}                                                                                                  \
                                                                                                   \
static HRESULT WINAPI pfx##_info_Close(IAsyncInfo *iface)                                          \
{                                                                                                  \
    struct async_op_##pfx *impl = impl_##pfx##_from_IAsyncInfo(iface);                             \
    handler_iface *handler;                                                                        \
    result_iface *result;                                                                          \
                                                                                                   \
    EnterCriticalSection(&impl->cs);                                                               \
    impl->closed = TRUE;                                                                           \
    handler = impl->handler;                                                                       \
    impl->handler = NULL;                                                                          \
    result = impl->result;                                                                         \
    impl->result = NULL;                                                                           \
    LeaveCriticalSection(&impl->cs);                                                               \
                                                                                                   \
    if (handler) handler_iface##_Release(handler);                                                 \
    if (result) result_iface##_Release(result);                                                    \
    return S_OK;                                                                                   \
}                                                                                                  \
                                                                                                   \
static const IAsyncInfoVtbl pfx##_info_vtbl =                                                      \
{                                                                                                  \
    pfx##_info_QueryInterface,                                                                     \
    pfx##_info_AddRef,                                                                             \
    pfx##_info_Release,                                                                            \
    pfx##_info_GetIids,                                                                            \
    pfx##_info_GetRuntimeClassName,                                                                \
    pfx##_info_GetTrustLevel,                                                                      \
    pfx##_info_get_Id,                                                                             \
    pfx##_info_get_Status,                                                                         \
    pfx##_info_get_ErrorCode,                                                                      \
    pfx##_info_Cancel,                                                                             \
    pfx##_info_Close,                                                                              \
};                                                                                                 \
                                                                                                   \
HRESULT async_op_##pfx##_create(result_iface *value, HRESULT error_code, op_iface **out)           \
{                                                                                                  \
    struct async_op_##pfx *impl;                                                                   \
    if (!out) return E_POINTER;                                                                    \
    *out = NULL;                                                                                   \
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;                                  \
    impl->op_iface##_iface.lpVtbl = &pfx##_vtbl;                                                   \
    impl->IAsyncInfo_iface.lpVtbl = &pfx##_info_vtbl;                                              \
    impl->ref = 1;                                                                                 \
    InitializeCriticalSection(&impl->cs);                                                          \
    impl->id = (UINT32)InterlockedIncrement(&next_async_id);                                       \
    impl->error_code = error_code;                                                                 \
    impl->status = SUCCEEDED(error_code) ? Completed : Error;                                      \
    impl->result = value;                                                                          \
    if (value) result_iface##_AddRef(value);                                                       \
    installservice_lock_module();                                                                  \
    *out = &impl->op_iface##_iface;                                                                \
    return S_OK;                                                                                   \
}

DEFINE_ASYNC_OP_OBJECT(item, IAsyncOperation_AppInstallItem, IAsyncOperationCompletedHandler_AppInstallItem,
                       IAppInstallItem,
                       L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.Store.Preview.InstallControl.AppInstallItem>")

DEFINE_ASYNC_OP_OBJECT(items, IAsyncOperation_IVectorView_AppInstallItem,
                       IAsyncOperationCompletedHandler_IVectorView_AppInstallItem,
                       IVectorView_AppInstallItem,
                       L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.Store.Preview.InstallControl.AppInstallItem>>")

DEFINE_ASYNC_OP_OBJECT(entitlement, IAsyncOperation_GetEntitlementResult,
                       IAsyncOperationCompletedHandler_GetEntitlementResult,
                       IGetEntitlementResult,
                       L"Windows.Foundation.IAsyncOperation`1<Windows.ApplicationModel.Store.Preview.InstallControl.GetEntitlementResult>")
