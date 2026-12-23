/*
 * WinRT Windows.System.User, UserWatcher, KnownUserProperties & UserPicker
 * Implementation (usermgrproxy.dll)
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
#include "sddl.h"
#include "objbase.h"
#include "activation.h"
#include "roapi.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Storage_Streams
#include "windows.storage.streams.h"
#define WIDL_using_Windows_System
#include "windows.system.h"

#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(usermgrproxy);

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

static HRESULT create_hstring_const(const WCHAR *str, HSTRING *out)
{
    if (!out) return E_INVALIDARG;
    return WindowsCreateString(str, (UINT32)wcslen(str), out);
}

/* Desktop IInitializeWithWindow {3e68d4bd-7135-4d10-8018-9fb6d9f33fa1} */
DEFINE_GUID(IID_IInitializeWithWindow_local, 0x3e68d4bd, 0x7135, 0x4d10, 0x80,0x18, 0x9f,0xb6,0xd9,0xf3,0x3f,0xa1);

typedef struct IInitializeWithWindow_local IInitializeWithWindow_local;

typedef struct IInitializeWithWindow_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(IInitializeWithWindow_local *This, REFIID riid, void **ppvObject);
    ULONG   (STDMETHODCALLTYPE *AddRef)(IInitializeWithWindow_local *This);
    ULONG   (STDMETHODCALLTYPE *Release)(IInitializeWithWindow_local *This);
    HRESULT (STDMETHODCALLTYPE *Initialize)(IInitializeWithWindow_local *This, HWND hwnd);
} IInitializeWithWindow_localVtbl;

struct IInitializeWithWindow_local
{
    const IInitializeWithWindow_localVtbl *lpVtbl;
};

/* =====================================================================
 * Local IPropertyValue fallback (PropertyType_String)
 * ===================================================================== */
struct string_prop_val
{
    IPropertyValue IPropertyValue_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING value;
};

static inline struct string_prop_val *impl_from_spv(IPropertyValue *iface)
{
    return CONTAINING_RECORD(iface, struct string_prop_val, IPropertyValue_iface);
}

static HRESULT WINAPI spv_QueryInterface(IPropertyValue *iface, REFIID iid, void **out)
{
    struct string_prop_val *impl = impl_from_spv(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPropertyValue))
    {
        *out = &impl->IPropertyValue_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI spv_AddRef(IPropertyValue *iface)
{
    return InterlockedIncrement(&impl_from_spv(iface)->ref);
}

static ULONG WINAPI spv_Release(IPropertyValue *iface)
{
    struct string_prop_val *impl = impl_from_spv(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        WindowsDeleteString(impl->value);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI spv_GetIids(IPropertyValue *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IPropertyValue };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI spv_GetRuntimeClassName(IPropertyValue *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.Foundation.IPropertyValue", name);
}

static HRESULT WINAPI spv_GetTrustLevel(IPropertyValue *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI spv_get_Type(IPropertyValue *iface, PropertyType *value)
{
    if (!value) return E_INVALIDARG;
    *value = PropertyType_String;
    return S_OK;
}

static HRESULT WINAPI spv_get_IsNumericScalar(IPropertyValue *iface, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI spv_GetUInt8(IPropertyValue *iface, BYTE *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInt16(IPropertyValue *iface, INT16 *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt16(IPropertyValue *iface, UINT16 *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInt32(IPropertyValue *iface, INT32 *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt32(IPropertyValue *iface, UINT32 *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInt64(IPropertyValue *iface, INT64 *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt64(IPropertyValue *iface, UINT64 *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetSingle(IPropertyValue *iface, FLOAT *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetDouble(IPropertyValue *iface, DOUBLE *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetChar16(IPropertyValue *iface, WCHAR *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetBoolean(IPropertyValue *iface, boolean *v) { return TYPE_E_TYPEMISMATCH; }

static HRESULT WINAPI spv_GetString(IPropertyValue *iface, HSTRING *value)
{
    struct string_prop_val *impl = impl_from_spv(iface);
    if (!value) return E_INVALIDARG;
    return WindowsDuplicateString(impl->value, value);
}

static HRESULT WINAPI spv_GetGuid(IPropertyValue *iface, GUID *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetDateTime(IPropertyValue *iface, DateTime *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetTimeSpan(IPropertyValue *iface, TimeSpan *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetPoint(IPropertyValue *iface, Point *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetSize(IPropertyValue *iface, Size *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetRect(IPropertyValue *iface, Rect *v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt8Array(IPropertyValue *iface, UINT32 *s, BYTE **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInt16Array(IPropertyValue *iface, UINT32 *s, INT16 **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt16Array(IPropertyValue *iface, UINT32 *s, UINT16 **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInt32Array(IPropertyValue *iface, UINT32 *s, INT32 **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt32Array(IPropertyValue *iface, UINT32 *s, UINT32 **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInt64Array(IPropertyValue *iface, UINT32 *s, INT64 **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetUInt64Array(IPropertyValue *iface, UINT32 *s, UINT64 **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetSingleArray(IPropertyValue *iface, UINT32 *s, FLOAT **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetDoubleArray(IPropertyValue *iface, UINT32 *s, DOUBLE **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetChar16Array(IPropertyValue *iface, UINT32 *s, WCHAR **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetBooleanArray(IPropertyValue *iface, UINT32 *s, boolean **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetStringArray(IPropertyValue *iface, UINT32 *s, HSTRING **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetInspectableArray(IPropertyValue *iface, UINT32 *s, IInspectable ***v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetGuidArray(IPropertyValue *iface, UINT32 *s, GUID **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetDateTimeArray(IPropertyValue *iface, UINT32 *s, DateTime **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetTimeSpanArray(IPropertyValue *iface, UINT32 *s, TimeSpan **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetPointArray(IPropertyValue *iface, UINT32 *s, Point **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetSizeArray(IPropertyValue *iface, UINT32 *s, Size **v) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI spv_GetRectArray(IPropertyValue *iface, UINT32 *s, Rect **v) { return TYPE_E_TYPEMISMATCH; }

static const IPropertyValueVtbl spv_vtbl =
{
    spv_QueryInterface,
    spv_AddRef,
    spv_Release,
    spv_GetIids,
    spv_GetRuntimeClassName,
    spv_GetTrustLevel,
    spv_get_Type,
    spv_get_IsNumericScalar,
    spv_GetUInt8,
    spv_GetInt16,
    spv_GetUInt16,
    spv_GetInt32,
    spv_GetUInt32,
    spv_GetInt64,
    spv_GetUInt64,
    spv_GetSingle,
    spv_GetDouble,
    spv_GetChar16,
    spv_GetBoolean,
    spv_GetString,
    spv_GetGuid,
    spv_GetDateTime,
    spv_GetTimeSpan,
    spv_GetPoint,
    spv_GetSize,
    spv_GetRect,
    spv_GetUInt8Array,
    spv_GetInt16Array,
    spv_GetUInt16Array,
    spv_GetInt32Array,
    spv_GetUInt32Array,
    spv_GetInt64Array,
    spv_GetUInt64Array,
    spv_GetSingleArray,
    spv_GetDoubleArray,
    spv_GetChar16Array,
    spv_GetBooleanArray,
    spv_GetStringArray,
    spv_GetInspectableArray,
    spv_GetGuidArray,
    spv_GetDateTimeArray,
    spv_GetTimeSpanArray,
    spv_GetPointArray,
    spv_GetSizeArray,
    spv_GetRectArray,
};

static HRESULT box_string_value(const WCHAR *str, IInspectable **out)
{
    static const WCHAR pv_class[] = L"Windows.Foundation.PropertyValue";
    IPropertyValueStatics *pvs = NULL;
    HSTRING pv_name = NULL, val_hstr = NULL;
    struct string_prop_val *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;

    hr = WindowsCreateString(str ? str : L"", str ? (UINT32)wcslen(str) : 0, &val_hstr);
    if (FAILED(hr)) return hr;

    if (SUCCEEDED(WindowsCreateString(pv_class, ARRAY_SIZE(pv_class) - 1, &pv_name)))
    {
        if (SUCCEEDED(RoGetActivationFactory(pv_name, &IID_IPropertyValueStatics, (void **)&pvs)) && pvs)
        {
            hr = IPropertyValueStatics_CreateString(pvs, val_hstr, out);
            IPropertyValueStatics_Release(pvs);
            if (SUCCEEDED(hr) && *out)
            {
                WindowsDeleteString(pv_name);
                WindowsDeleteString(val_hstr);
                return S_OK;
            }
        }
        WindowsDeleteString(pv_name);
    }

    if (!(impl = calloc(1, sizeof(*impl))))
    {
        WindowsDeleteString(val_hstr);
        return E_OUTOFMEMORY;
    }
    impl->IPropertyValue_iface.lpVtbl = &spv_vtbl;
    impl->ref = 1;
    impl->value = val_hstr;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPropertyValue_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *out = (IInspectable *)&impl->IPropertyValue_iface;
    return S_OK;
}

/* =====================================================================
 * Generic Completed IAsyncOperation<T> Helpers
 * ===================================================================== */
#define DEFINE_ASYNC_OP_IFACE(PREFIX, OP_IFACE, HANDLER_IFACE, RESULT_TYPE, RCN_LITERAL, IID_OP) \
struct PREFIX##_async_op \
{ \
    OP_IFACE IAsyncOp_iface; \
    IAsyncInfo IAsyncInfo_iface; \
    IUnknown *ftm; \
    LONG ref; \
    SRWLOCK lock; \
    UINT32 id; \
    RESULT_TYPE *result; \
    HANDLER_IFACE *handler; \
    BOOL handler_set; \
}; \
static inline struct PREFIX##_async_op *PREFIX##_from_op(OP_IFACE *i) \
{ \
    return CONTAINING_RECORD(i, struct PREFIX##_async_op, IAsyncOp_iface); \
} \
static inline struct PREFIX##_async_op *PREFIX##_from_info(IAsyncInfo *i) \
{ \
    return CONTAINING_RECORD(i, struct PREFIX##_async_op, IAsyncInfo_iface); \
} \
static HRESULT WINAPI PREFIX##_QI(OP_IFACE *iface, REFIID iid, void **out) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    if (!out) return E_POINTER; \
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; } \
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || \
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &(IID_OP))) \
    { \
        *out = &impl->IAsyncOp_iface; \
        IInspectable_AddRef(*out); \
        return S_OK; \
    } \
    if (IsEqualGUID(iid, &IID_IAsyncInfo)) \
    { \
        *out = &impl->IAsyncInfo_iface; \
        IInspectable_AddRef(*out); \
        return S_OK; \
    } \
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) \
        return IUnknown_QueryInterface(impl->ftm, iid, out); \
    *out = NULL; \
    return E_NOINTERFACE; \
} \
static ULONG WINAPI PREFIX##_AddRef(OP_IFACE *iface) \
{ \
    return InterlockedIncrement(&PREFIX##_from_op(iface)->ref); \
} \
static ULONG WINAPI PREFIX##_Release(OP_IFACE *iface) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    ULONG ref = InterlockedDecrement(&impl->ref); \
    if (!ref) \
    { \
        if (impl->handler) IUnknown_Release((IUnknown *)impl->handler); \
        if (impl->result) IUnknown_Release((IUnknown *)impl->result); \
        if (impl->ftm) IUnknown_Release(impl->ftm); \
        free(impl); \
        InterlockedDecrement(&module_ref); \
    } \
    return ref; \
} \
static HRESULT WINAPI PREFIX##_GetIids(OP_IFACE *iface, ULONG *count, IID **iids) \
{ \
    const IID list[] = { IID_OP, IID_IAsyncInfo }; \
    return alloc_iids(list, ARRAY_SIZE(list), count, iids); \
} \
static HRESULT WINAPI PREFIX##_GetRCN(OP_IFACE *iface, HSTRING *name) \
{ \
    return create_hstring_const(RCN_LITERAL, name); \
} \
static HRESULT WINAPI PREFIX##_GetTL(OP_IFACE *iface, TrustLevel *level) \
{ \
    if (!level) return E_INVALIDARG; \
    *level = BaseTrust; \
    return S_OK; \
} \
static HRESULT WINAPI PREFIX##_put_Completed(OP_IFACE *iface, HANDLER_IFACE *handler) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    AcquireSRWLockExclusive(&impl->lock); \
    if (impl->handler_set) \
    { \
        ReleaseSRWLockExclusive(&impl->lock); \
        return E_ILLEGAL_DELEGATE_ASSIGNMENT; \
    } \
    impl->handler_set = TRUE; \
    impl->handler = handler; \
    if (handler) IUnknown_AddRef((IUnknown *)handler); \
    ReleaseSRWLockExclusive(&impl->lock); \
    if (handler) handler->lpVtbl->Invoke(handler, iface, Completed); \
    return S_OK; \
} \
static HRESULT WINAPI PREFIX##_get_Completed(OP_IFACE *iface, HANDLER_IFACE **handler) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    if (!handler) return E_INVALIDARG; \
    AcquireSRWLockShared(&impl->lock); \
    *handler = impl->handler; \
    if (*handler) IUnknown_AddRef((IUnknown *)*handler); \
    ReleaseSRWLockShared(&impl->lock); \
    return S_OK; \
} \
static HRESULT WINAPI PREFIX##_GetResults(OP_IFACE *iface, RESULT_TYPE **res) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    if (!res) return E_INVALIDARG; \
    *res = NULL; \
    AcquireSRWLockShared(&impl->lock); \
    if (impl->result) \
    { \
        *res = impl->result; \
        IUnknown_AddRef((IUnknown *)*res); \
    } \
    ReleaseSRWLockShared(&impl->lock); \
    return S_OK; \
} \
static const OP_IFACE##Vtbl PREFIX##_vtbl = \
{ \
    PREFIX##_QI, PREFIX##_AddRef, PREFIX##_Release, \
    PREFIX##_GetIids, PREFIX##_GetRCN, PREFIX##_GetTL, \
    PREFIX##_put_Completed, PREFIX##_get_Completed, PREFIX##_GetResults, \
}; \
static HRESULT WINAPI PREFIX##_info_QI(IAsyncInfo *i, REFIID iid, void **out) { return PREFIX##_QI(&PREFIX##_from_info(i)->IAsyncOp_iface, iid, out); } \
static ULONG WINAPI PREFIX##_info_AddRef(IAsyncInfo *i) { return PREFIX##_AddRef(&PREFIX##_from_info(i)->IAsyncOp_iface); } \
static ULONG WINAPI PREFIX##_info_Release(IAsyncInfo *i) { return PREFIX##_Release(&PREFIX##_from_info(i)->IAsyncOp_iface); } \
static HRESULT WINAPI PREFIX##_info_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return PREFIX##_GetIids(&PREFIX##_from_info(i)->IAsyncOp_iface, c, id); } \
static HRESULT WINAPI PREFIX##_info_GetRCN(IAsyncInfo *i, HSTRING *n) { return PREFIX##_GetRCN(&PREFIX##_from_info(i)->IAsyncOp_iface, n); } \
static HRESULT WINAPI PREFIX##_info_GetTL(IAsyncInfo *i, TrustLevel *l) { return PREFIX##_GetTL(&PREFIX##_from_info(i)->IAsyncOp_iface, l); } \
static HRESULT WINAPI PREFIX##_info_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = PREFIX##_from_info(i)->id; return S_OK; } \
static HRESULT WINAPI PREFIX##_info_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = Completed; return S_OK; } \
static HRESULT WINAPI PREFIX##_info_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = S_OK; return S_OK; } \
static HRESULT WINAPI PREFIX##_info_Cancel(IAsyncInfo *i) { return S_OK; } \
static HRESULT WINAPI PREFIX##_info_Close(IAsyncInfo *i) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_info(i); \
    AcquireSRWLockExclusive(&impl->lock); \
    if (impl->handler) { IUnknown_Release((IUnknown *)impl->handler); impl->handler = NULL; } \
    if (impl->result) { IUnknown_Release((IUnknown *)impl->result); impl->result = NULL; } \
    ReleaseSRWLockExclusive(&impl->lock); \
    return S_OK; \
} \
static const IAsyncInfoVtbl PREFIX##_info_vtbl = \
{ \
    PREFIX##_info_QI, PREFIX##_info_AddRef, PREFIX##_info_Release, \
    PREFIX##_info_GetIids, PREFIX##_info_GetRCN, PREFIX##_info_GetTL, \
    PREFIX##_info_get_Id, PREFIX##_info_get_Status, PREFIX##_info_get_ErrorCode, \
    PREFIX##_info_Cancel, PREFIX##_info_Close, \
}; \
static HRESULT PREFIX##_async_create(RESULT_TYPE *result, OP_IFACE **out) \
{ \
    struct PREFIX##_async_op *impl; \
    if (!out) return E_INVALIDARG; \
    *out = NULL; \
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY; \
    impl->IAsyncOp_iface.lpVtbl = &PREFIX##_vtbl; \
    impl->IAsyncInfo_iface.lpVtbl = &PREFIX##_info_vtbl; \
    impl->ref = 1; \
    InitializeSRWLock(&impl->lock); \
    impl->id = (UINT32)InterlockedIncrement(&next_async_id); \
    impl->result = result; \
    if (result) IUnknown_AddRef((IUnknown *)result); \
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOp_iface, &impl->ftm); \
    InterlockedIncrement(&module_ref); \
    *out = &impl->IAsyncOp_iface; \
    return S_OK; \
}

#define DEFINE_ASYNC_OP_VALUE(PREFIX, OP_IFACE, HANDLER_IFACE, VALUE_TYPE, RCN_LITERAL, IID_OP) \
struct PREFIX##_async_op \
{ \
    OP_IFACE IAsyncOp_iface; \
    IAsyncInfo IAsyncInfo_iface; \
    IUnknown *ftm; \
    LONG ref; \
    SRWLOCK lock; \
    UINT32 id; \
    VALUE_TYPE result; \
    HANDLER_IFACE *handler; \
    BOOL handler_set; \
}; \
static inline struct PREFIX##_async_op *PREFIX##_from_op(OP_IFACE *i) \
{ \
    return CONTAINING_RECORD(i, struct PREFIX##_async_op, IAsyncOp_iface); \
} \
static inline struct PREFIX##_async_op *PREFIX##_from_info(IAsyncInfo *i) \
{ \
    return CONTAINING_RECORD(i, struct PREFIX##_async_op, IAsyncInfo_iface); \
} \
static HRESULT WINAPI PREFIX##_QI(OP_IFACE *iface, REFIID iid, void **out) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    if (!out) return E_POINTER; \
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; } \
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) || \
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &(IID_OP))) \
    { \
        *out = &impl->IAsyncOp_iface; \
        IInspectable_AddRef(*out); \
        return S_OK; \
    } \
    if (IsEqualGUID(iid, &IID_IAsyncInfo)) \
    { \
        *out = &impl->IAsyncInfo_iface; \
        IInspectable_AddRef(*out); \
        return S_OK; \
    } \
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) \
        return IUnknown_QueryInterface(impl->ftm, iid, out); \
    *out = NULL; \
    return E_NOINTERFACE; \
} \
static ULONG WINAPI PREFIX##_AddRef(OP_IFACE *iface) \
{ \
    return InterlockedIncrement(&PREFIX##_from_op(iface)->ref); \
} \
static ULONG WINAPI PREFIX##_Release(OP_IFACE *iface) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    ULONG ref = InterlockedDecrement(&impl->ref); \
    if (!ref) \
    { \
        if (impl->handler) IUnknown_Release((IUnknown *)impl->handler); \
        if (impl->ftm) IUnknown_Release(impl->ftm); \
        free(impl); \
        InterlockedDecrement(&module_ref); \
    } \
    return ref; \
} \
static HRESULT WINAPI PREFIX##_GetIids(OP_IFACE *iface, ULONG *count, IID **iids) \
{ \
    const IID list[] = { IID_OP, IID_IAsyncInfo }; \
    return alloc_iids(list, ARRAY_SIZE(list), count, iids); \
} \
static HRESULT WINAPI PREFIX##_GetRCN(OP_IFACE *iface, HSTRING *name) \
{ \
    return create_hstring_const(RCN_LITERAL, name); \
} \
static HRESULT WINAPI PREFIX##_GetTL(OP_IFACE *iface, TrustLevel *level) \
{ \
    if (!level) return E_INVALIDARG; \
    *level = BaseTrust; \
    return S_OK; \
} \
static HRESULT WINAPI PREFIX##_put_Completed(OP_IFACE *iface, HANDLER_IFACE *handler) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    AcquireSRWLockExclusive(&impl->lock); \
    if (impl->handler_set) \
    { \
        ReleaseSRWLockExclusive(&impl->lock); \
        return E_ILLEGAL_DELEGATE_ASSIGNMENT; \
    } \
    impl->handler_set = TRUE; \
    impl->handler = handler; \
    if (handler) IUnknown_AddRef((IUnknown *)handler); \
    ReleaseSRWLockExclusive(&impl->lock); \
    if (handler) handler->lpVtbl->Invoke(handler, iface, Completed); \
    return S_OK; \
} \
static HRESULT WINAPI PREFIX##_get_Completed(OP_IFACE *iface, HANDLER_IFACE **handler) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_op(iface); \
    if (!handler) return E_INVALIDARG; \
    AcquireSRWLockShared(&impl->lock); \
    *handler = impl->handler; \
    if (*handler) IUnknown_AddRef((IUnknown *)*handler); \
    ReleaseSRWLockShared(&impl->lock); \
    return S_OK; \
} \
static HRESULT WINAPI PREFIX##_GetResults(OP_IFACE *iface, VALUE_TYPE *res) \
{ \
    if (!res) return E_INVALIDARG; \
    *res = PREFIX##_from_op(iface)->result; \
    return S_OK; \
} \
static const OP_IFACE##Vtbl PREFIX##_vtbl = \
{ \
    PREFIX##_QI, PREFIX##_AddRef, PREFIX##_Release, \
    PREFIX##_GetIids, PREFIX##_GetRCN, PREFIX##_GetTL, \
    PREFIX##_put_Completed, PREFIX##_get_Completed, PREFIX##_GetResults, \
}; \
static HRESULT WINAPI PREFIX##_info_QI(IAsyncInfo *i, REFIID iid, void **out) { return PREFIX##_QI(&PREFIX##_from_info(i)->IAsyncOp_iface, iid, out); } \
static ULONG WINAPI PREFIX##_info_AddRef(IAsyncInfo *i) { return PREFIX##_AddRef(&PREFIX##_from_info(i)->IAsyncOp_iface); } \
static ULONG WINAPI PREFIX##_info_Release(IAsyncInfo *i) { return PREFIX##_Release(&PREFIX##_from_info(i)->IAsyncOp_iface); } \
static HRESULT WINAPI PREFIX##_info_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return PREFIX##_GetIids(&PREFIX##_from_info(i)->IAsyncOp_iface, c, id); } \
static HRESULT WINAPI PREFIX##_info_GetRCN(IAsyncInfo *i, HSTRING *n) { return PREFIX##_GetRCN(&PREFIX##_from_info(i)->IAsyncOp_iface, n); } \
static HRESULT WINAPI PREFIX##_info_GetTL(IAsyncInfo *i, TrustLevel *l) { return PREFIX##_GetTL(&PREFIX##_from_info(i)->IAsyncOp_iface, l); } \
static HRESULT WINAPI PREFIX##_info_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = PREFIX##_from_info(i)->id; return S_OK; } \
static HRESULT WINAPI PREFIX##_info_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = Completed; return S_OK; } \
static HRESULT WINAPI PREFIX##_info_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = S_OK; return S_OK; } \
static HRESULT WINAPI PREFIX##_info_Cancel(IAsyncInfo *i) { return S_OK; } \
static HRESULT WINAPI PREFIX##_info_Close(IAsyncInfo *i) \
{ \
    struct PREFIX##_async_op *impl = PREFIX##_from_info(i); \
    AcquireSRWLockExclusive(&impl->lock); \
    if (impl->handler) { IUnknown_Release((IUnknown *)impl->handler); impl->handler = NULL; } \
    ReleaseSRWLockExclusive(&impl->lock); \
    return S_OK; \
} \
static const IAsyncInfoVtbl PREFIX##_info_vtbl = \
{ \
    PREFIX##_info_QI, PREFIX##_info_AddRef, PREFIX##_info_Release, \
    PREFIX##_info_GetIids, PREFIX##_info_GetRCN, PREFIX##_info_GetTL, \
    PREFIX##_info_get_Id, PREFIX##_info_get_Status, PREFIX##_info_get_ErrorCode, \
    PREFIX##_info_Cancel, PREFIX##_info_Close, \
}; \
static HRESULT PREFIX##_async_create(VALUE_TYPE result, OP_IFACE **out) \
{ \
    struct PREFIX##_async_op *impl; \
    if (!out) return E_INVALIDARG; \
    *out = NULL; \
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY; \
    impl->IAsyncOp_iface.lpVtbl = &PREFIX##_vtbl; \
    impl->IAsyncInfo_iface.lpVtbl = &PREFIX##_info_vtbl; \
    impl->ref = 1; \
    InitializeSRWLock(&impl->lock); \
    impl->id = (UINT32)InterlockedIncrement(&next_async_id); \
    impl->result = result; \
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOp_iface, &impl->ftm); \
    InterlockedIncrement(&module_ref); \
    *out = &impl->IAsyncOp_iface; \
    return S_OK; \
}

DEFINE_ASYNC_OP_IFACE(insp, IAsyncOperation_IInspectable, IAsyncOperationCompletedHandler_IInspectable,
        IInspectable, L"Windows.Foundation.IAsyncOperation`1<Object>", IID_IAsyncOperation_IInspectable)
DEFINE_ASYNC_OP_IFACE(propset, IAsyncOperation_IPropertySet, IAsyncOperationCompletedHandler_IPropertySet,
        IPropertySet, L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IPropertySet>", IID_IAsyncOperation_IPropertySet)
DEFINE_ASYNC_OP_IFACE(streamref, IAsyncOperation_IRandomAccessStreamReference, IAsyncOperationCompletedHandler_IRandomAccessStreamReference,
        IRandomAccessStreamReference, L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamReference>", IID_IAsyncOperation_IRandomAccessStreamReference)
DEFINE_ASYNC_OP_IFACE(userlist, IAsyncOperation_IVectorView_User, IAsyncOperationCompletedHandler_IVectorView_User,
        IVectorView_User, L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.System.User>>", IID_IAsyncOperation_IVectorView_User)
DEFINE_ASYNC_OP_IFACE(userop, IAsyncOperation_User, IAsyncOperationCompletedHandler_User,
        IUser, L"Windows.Foundation.IAsyncOperation`1<Windows.System.User>", IID_IAsyncOperation_User)
DEFINE_ASYNC_OP_IFACE(agerange, IAsyncOperation_UserAgeRange, IAsyncOperationCompletedHandler_UserAgeRange,
        IUserAgeRange, L"Windows.Foundation.IAsyncOperation`1<Windows.System.UserAgeRange>", IID_IAsyncOperation_UserAgeRange)
DEFINE_ASYNC_OP_VALUE(ageconsent, IAsyncOperation_UserAgeConsentResult, IAsyncOperationCompletedHandler_UserAgeConsentResult,
        UserAgeConsentResult, L"Windows.Foundation.IAsyncOperation`1<Windows.System.UserAgeConsentResult>", IID_IAsyncOperation_UserAgeConsentResult)
DEFINE_ASYNC_OP_VALUE(ageverify, IAsyncOperation_UserAgeVerificationStatus, IAsyncOperationCompletedHandler_UserAgeVerificationStatus,
        UserAgeVerificationStatus, L"Windows.Foundation.IAsyncOperation`1<Windows.System.UserAgeVerificationStatus>", IID_IAsyncOperation_UserAgeVerificationStatus)

/* =====================================================================
 * IPropertySet / IMap<HSTRING, IInspectable*> / IMapView / IIterator
 * ===================================================================== */
struct kv_pair_obj
{
    IKeyValuePair_HSTRING_IInspectable IKeyValuePair_iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    IInspectable *value;
};

static inline struct kv_pair_obj *impl_from_kvp(IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct kv_pair_obj, IKeyValuePair_iface);
}

static HRESULT WINAPI kvp_QI(IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out)
{
    struct kv_pair_obj *impl = impl_from_kvp(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IKeyValuePair_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI kvp_AddRef(IKeyValuePair_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&impl_from_kvp(iface)->ref);
}

static ULONG WINAPI kvp_Release(IKeyValuePair_HSTRING_IInspectable *iface)
{
    struct kv_pair_obj *impl = impl_from_kvp(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        WindowsDeleteString(impl->key);
        if (impl->value) IInspectable_Release(impl->value);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI kvp_GetIids(IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IKeyValuePair_HSTRING_IInspectable };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI kvp_GetRCN(IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IKeyValuePair`2<String, Object>", name);
}

static HRESULT WINAPI kvp_GetTL(IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI kvp_get_Key(IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *key)
{
    if (!key) return E_INVALIDARG;
    return WindowsDuplicateString(impl_from_kvp(iface)->key, key);
}

static HRESULT WINAPI kvp_get_Value(IKeyValuePair_HSTRING_IInspectable *iface, IInspectable **value)
{
    struct kv_pair_obj *impl = impl_from_kvp(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->value;
    if (*value) IInspectable_AddRef(*value);
    return S_OK;
}

static const IKeyValuePair_HSTRING_IInspectableVtbl kvp_vtbl =
{
    kvp_QI, kvp_AddRef, kvp_Release, kvp_GetIids, kvp_GetRCN, kvp_GetTL,
    kvp_get_Key, kvp_get_Value,
};

static HRESULT kv_pair_create(HSTRING key, IInspectable *value, IKeyValuePair_HSTRING_IInspectable **out)
{
    struct kv_pair_obj *impl;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    if (FAILED(hr = WindowsDuplicateString(key, &impl->key)))
    {
        free(impl);
        return hr;
    }
    impl->IKeyValuePair_iface.lpVtbl = &kvp_vtbl;
    impl->ref = 1;
    impl->value = value;
    if (value) IInspectable_AddRef(value);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IKeyValuePair_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IKeyValuePair_iface;
    return S_OK;
}

struct prop_entry
{
    struct list entry;
    HSTRING key;
    IInspectable *value;
};

struct propset_iter
{
    IIterator_IKeyValuePair_HSTRING_IInspectable IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    IKeyValuePair_HSTRING_IInspectable **items;
    UINT32 count;
    UINT32 index;
};

static inline struct propset_iter *impl_from_ps_iter(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct propset_iter, IIterator_iface);
}

static HRESULT WINAPI ps_iter_QI(IIterator_IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out)
{
    struct propset_iter *impl = impl_from_ps_iter(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ps_iter_AddRef(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return InterlockedIncrement(&impl_from_ps_iter(iface)->ref);
}

static ULONG WINAPI ps_iter_Release(IIterator_IKeyValuePair_HSTRING_IInspectable *iface)
{
    struct propset_iter *impl = impl_from_ps_iter(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    UINT32 i;

    if (!ref)
    {
        for (i = 0; i < impl->count; i++)
            IKeyValuePair_HSTRING_IInspectable_Release(impl->items[i]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI ps_iter_GetIids(IIterator_IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_IInspectable };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ps_iter_GetRCN(IIterator_IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Object>>", name);
}

static HRESULT WINAPI ps_iter_GetTL(IIterator_IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ps_iter_get_Current(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        IKeyValuePair_HSTRING_IInspectable **value)
{
    struct propset_iter *impl = impl_from_ps_iter(iface);
    if (!value) return E_INVALIDARG;
    if (impl->index >= impl->count) { *value = NULL; return E_BOUNDS; }
    *value = impl->items[impl->index];
    IKeyValuePair_HSTRING_IInspectable_AddRef(*value);
    return S_OK;
}

static HRESULT WINAPI ps_iter_get_HasCurrent(IIterator_IKeyValuePair_HSTRING_IInspectable *iface, boolean *value)
{
    struct propset_iter *impl = impl_from_ps_iter(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI ps_iter_MoveNext(IIterator_IKeyValuePair_HSTRING_IInspectable *iface, boolean *value)
{
    struct propset_iter *impl = impl_from_ps_iter(iface);
    if (!value) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI ps_iter_GetMany(IIterator_IKeyValuePair_HSTRING_IInspectable *iface,
        UINT32 capacity, IKeyValuePair_HSTRING_IInspectable **items, UINT32 *actual)
{
    struct propset_iter *impl = impl_from_ps_iter(iface);
    UINT32 n = 0;

    if (!actual) return E_INVALIDARG;
    while (n < capacity && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        IKeyValuePair_HSTRING_IInspectable_AddRef(items[n]);
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_IInspectableVtbl ps_iter_vtbl =
{
    ps_iter_QI, ps_iter_AddRef, ps_iter_Release, ps_iter_GetIids, ps_iter_GetRCN, ps_iter_GetTL,
    ps_iter_get_Current, ps_iter_get_HasCurrent, ps_iter_MoveNext, ps_iter_GetMany,
};

struct propset_obj
{
    IPropertySet IPropertySet_iface;
    IMap_HSTRING_IInspectable IMap_iface;
    IObservableMap_HSTRING_IInspectable IObservableMap_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    struct list entries;
    UINT32 count;
    INT64 next_token;
};

static inline struct propset_obj *impl_from_ps(IPropertySet *iface)
{
    return CONTAINING_RECORD(iface, struct propset_obj, IPropertySet_iface);
}
static inline struct propset_obj *impl_from_ps_map(IMap_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct propset_obj, IMap_iface);
}
static inline struct propset_obj *impl_from_ps_obs(IObservableMap_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct propset_obj, IObservableMap_iface);
}
static inline struct propset_obj *impl_from_ps_iter_able(IIterable_IKeyValuePair_HSTRING_IInspectable *iface)
{
    return CONTAINING_RECORD(iface, struct propset_obj, IIterable_iface);
}

static HRESULT WINAPI ps_QI(IPropertySet *iface, REFIID iid, void **out)
{
    struct propset_obj *impl = impl_from_ps(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPropertySet))
    {
        *out = &impl->IPropertySet_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMap_HSTRING_IInspectable))
    {
        *out = &impl->IMap_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IObservableMap_HSTRING_IInspectable))
    {
        *out = &impl->IObservableMap_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ps_AddRef(IPropertySet *iface)
{
    return InterlockedIncrement(&impl_from_ps(iface)->ref);
}

static ULONG WINAPI ps_Release(IPropertySet *iface)
{
    struct propset_obj *impl = impl_from_ps(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        struct prop_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE(e, next, &impl->entries, struct prop_entry, entry)
        {
            list_remove(&e->entry);
            WindowsDeleteString(e->key);
            if (e->value) IInspectable_Release(e->value);
            free(e);
        }
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI ps_GetIids(IPropertySet *iface, ULONG *count, IID **iids)
{
    const IID list[] =
    {
        IID_IPropertySet,
        IID_IMap_HSTRING_IInspectable,
        IID_IObservableMap_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI ps_GetRCN(IPropertySet *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.Foundation.Collections.PropertySet", name);
}

static HRESULT WINAPI ps_GetTL(IPropertySet *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static const IPropertySetVtbl ps_vtbl =
{
    ps_QI, ps_AddRef, ps_Release, ps_GetIids, ps_GetRCN, ps_GetTL,
};

static struct prop_entry *ps_find_locked(struct propset_obj *impl, HSTRING key)
{
    const WCHAR *key_buf = WindowsGetStringRawBuffer(key, NULL);
    struct prop_entry *e;

    if (!key_buf) key_buf = L"";
    LIST_FOR_EACH_ENTRY(e, &impl->entries, struct prop_entry, entry)
    {
        const WCHAR *ebuf = WindowsGetStringRawBuffer(e->key, NULL);
        if (!ebuf) ebuf = L"";
        if (!wcscmp(ebuf, key_buf)) return e;
    }
    return NULL;
}

static HRESULT WINAPI ps_map_QI(IMap_HSTRING_IInspectable *i, REFIID iid, void **out) { return ps_QI(&impl_from_ps_map(i)->IPropertySet_iface, iid, out); }
static ULONG WINAPI ps_map_AddRef(IMap_HSTRING_IInspectable *i) { return ps_AddRef(&impl_from_ps_map(i)->IPropertySet_iface); }
static ULONG WINAPI ps_map_Release(IMap_HSTRING_IInspectable *i) { return ps_Release(&impl_from_ps_map(i)->IPropertySet_iface); }
static HRESULT WINAPI ps_map_GetIids(IMap_HSTRING_IInspectable *i, ULONG *c, IID **id) { return ps_GetIids(&impl_from_ps_map(i)->IPropertySet_iface, c, id); }
static HRESULT WINAPI ps_map_GetRCN(IMap_HSTRING_IInspectable *i, HSTRING *n) { return ps_GetRCN(&impl_from_ps_map(i)->IPropertySet_iface, n); }
static HRESULT WINAPI ps_map_GetTL(IMap_HSTRING_IInspectable *i, TrustLevel *l) { return ps_GetTL(&impl_from_ps_map(i)->IPropertySet_iface, l); }

static HRESULT WINAPI ps_map_Lookup(IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value)
{
    struct propset_obj *impl = impl_from_ps_map(iface);
    struct prop_entry *e;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    AcquireSRWLockShared(&impl->lock);
    e = ps_find_locked(impl, key);
    if (e)
    {
        *value = e->value;
        if (*value) IInspectable_AddRef(*value);
    }
    ReleaseSRWLockShared(&impl->lock);
    return e ? S_OK : E_BOUNDS;
}

static HRESULT WINAPI ps_map_get_Size(IMap_HSTRING_IInspectable *iface, unsigned int *size)
{
    struct propset_obj *impl = impl_from_ps_map(iface);
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *size = impl->count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI ps_map_HasKey(IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found)
{
    struct propset_obj *impl = impl_from_ps_map(iface);
    if (!found) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *found = ps_find_locked(impl, key) != NULL;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

/* Snapshot IMapView for PropertySet::GetView */
struct ps_map_view
{
    IMapView_HSTRING_IInspectable IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct propset_obj *owner;
};

static inline struct ps_map_view *impl_from_psmv(IMapView_HSTRING_IInspectable *i)
{
    return CONTAINING_RECORD(i, struct ps_map_view, IMapView_iface);
}
static inline struct ps_map_view *impl_from_psmv_it(IIterable_IKeyValuePair_HSTRING_IInspectable *i)
{
    return CONTAINING_RECORD(i, struct ps_map_view, IIterable_iface);
}

static HRESULT ps_create_iterator(struct propset_obj *impl, IIterator_IKeyValuePair_HSTRING_IInspectable **out);

static HRESULT WINAPI psmv_QI(IMapView_HSTRING_IInspectable *iface, REFIID iid, void **out)
{
    struct ps_map_view *impl = impl_from_psmv(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IMapView_HSTRING_IInspectable))
    {
        *out = &impl->IMapView_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI psmv_AddRef(IMapView_HSTRING_IInspectable *i) { return InterlockedIncrement(&impl_from_psmv(i)->ref); }
static ULONG WINAPI psmv_Release(IMapView_HSTRING_IInspectable *i)
{
    struct ps_map_view *impl = impl_from_psmv(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        IPropertySet_Release(&impl->owner->IPropertySet_iface);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI psmv_GetIids(IMapView_HSTRING_IInspectable *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IMapView_HSTRING_IInspectable, IID_IIterable_IKeyValuePair_HSTRING_IInspectable };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI psmv_GetRCN(IMapView_HSTRING_IInspectable *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IMapView`2<String, Object>", n);
}
static HRESULT WINAPI psmv_GetTL(IMapView_HSTRING_IInspectable *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI psmv_Lookup(IMapView_HSTRING_IInspectable *i, HSTRING key, IInspectable **val)
{
    return ps_map_Lookup(&impl_from_psmv(i)->owner->IMap_iface, key, val);
}
static HRESULT WINAPI psmv_get_Size(IMapView_HSTRING_IInspectable *i, unsigned int *size)
{
    return ps_map_get_Size(&impl_from_psmv(i)->owner->IMap_iface, size);
}
static HRESULT WINAPI psmv_HasKey(IMapView_HSTRING_IInspectable *i, HSTRING key, boolean *found)
{
    return ps_map_HasKey(&impl_from_psmv(i)->owner->IMap_iface, key, found);
}
static HRESULT WINAPI psmv_Split(IMapView_HSTRING_IInspectable *i,
        IMapView_HSTRING_IInspectable **first, IMapView_HSTRING_IInspectable **second)
{
    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    return S_OK;
}
static const IMapView_HSTRING_IInspectableVtbl psmv_vtbl =
{
    psmv_QI, psmv_AddRef, psmv_Release, psmv_GetIids, psmv_GetRCN, psmv_GetTL,
    psmv_Lookup, psmv_get_Size, psmv_HasKey, psmv_Split,
};
static HRESULT WINAPI psmv_it_QI(IIterable_IKeyValuePair_HSTRING_IInspectable *i, REFIID iid, void **out) { return psmv_QI(&impl_from_psmv_it(i)->IMapView_iface, iid, out); }
static ULONG WINAPI psmv_it_AddRef(IIterable_IKeyValuePair_HSTRING_IInspectable *i) { return psmv_AddRef(&impl_from_psmv_it(i)->IMapView_iface); }
static ULONG WINAPI psmv_it_Release(IIterable_IKeyValuePair_HSTRING_IInspectable *i) { return psmv_Release(&impl_from_psmv_it(i)->IMapView_iface); }
static HRESULT WINAPI psmv_it_GetIids(IIterable_IKeyValuePair_HSTRING_IInspectable *i, ULONG *c, IID **id) { return psmv_GetIids(&impl_from_psmv_it(i)->IMapView_iface, c, id); }
static HRESULT WINAPI psmv_it_GetRCN(IIterable_IKeyValuePair_HSTRING_IInspectable *i, HSTRING *n) { return psmv_GetRCN(&impl_from_psmv_it(i)->IMapView_iface, n); }
static HRESULT WINAPI psmv_it_GetTL(IIterable_IKeyValuePair_HSTRING_IInspectable *i, TrustLevel *l) { return psmv_GetTL(&impl_from_psmv_it(i)->IMapView_iface, l); }
static HRESULT WINAPI psmv_it_First(IIterable_IKeyValuePair_HSTRING_IInspectable *i, IIterator_IKeyValuePair_HSTRING_IInspectable **out)
{
    return ps_create_iterator(impl_from_psmv_it(i)->owner, out);
}
static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl psmv_it_vtbl =
{
    psmv_it_QI, psmv_it_AddRef, psmv_it_Release, psmv_it_GetIids, psmv_it_GetRCN, psmv_it_GetTL,
    psmv_it_First,
};

static HRESULT WINAPI ps_map_GetView(IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view)
{
    struct propset_obj *owner = impl_from_ps_map(iface);
    struct ps_map_view *mv;

    if (!view) return E_INVALIDARG;
    if (!(mv = calloc(1, sizeof(*mv)))) return E_OUTOFMEMORY;
    mv->IMapView_iface.lpVtbl = &psmv_vtbl;
    mv->IIterable_iface.lpVtbl = &psmv_it_vtbl;
    mv->ref = 1;
    mv->owner = owner;
    IPropertySet_AddRef(&owner->IPropertySet_iface);
    CoCreateFreeThreadedMarshaler((IUnknown *)&mv->IMapView_iface, &mv->ftm);
    InterlockedIncrement(&module_ref);
    *view = &mv->IMapView_iface;
    return S_OK;
}

static HRESULT WINAPI ps_map_Insert(IMap_HSTRING_IInspectable *iface, HSTRING key,
        IInspectable *value, boolean *replaced)
{
    struct propset_obj *impl = impl_from_ps_map(iface);
    struct prop_entry *e;
    IInspectable *old_val = NULL;
    HRESULT hr = S_OK;

    if (!replaced) return E_INVALIDARG;
    AcquireSRWLockExclusive(&impl->lock);
    e = ps_find_locked(impl, key);
    if (e)
    {
        old_val = e->value;
        e->value = value;
        if (value) IInspectable_AddRef(value);
        *replaced = TRUE;
    }
    else
    {
        if (!(e = calloc(1, sizeof(*e))))
        {
            hr = E_OUTOFMEMORY;
        }
        else if (FAILED(hr = WindowsDuplicateString(key, &e->key)))
        {
            free(e);
        }
        else
        {
            e->value = value;
            if (value) IInspectable_AddRef(value);
            list_add_tail(&impl->entries, &e->entry);
            impl->count++;
            *replaced = FALSE;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    if (old_val) IInspectable_Release(old_val);
    return hr;
}

static HRESULT WINAPI ps_map_Remove(IMap_HSTRING_IInspectable *iface, HSTRING key)
{
    struct propset_obj *impl = impl_from_ps_map(iface);
    struct prop_entry *e;
    HSTRING old_key = NULL;
    IInspectable *old_val = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    e = ps_find_locked(impl, key);
    if (e)
    {
        list_remove(&e->entry);
        impl->count--;
        old_key = e->key;
        old_val = e->value;
        free(e);
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (!e) return E_BOUNDS;
    WindowsDeleteString(old_key);
    if (old_val) IInspectable_Release(old_val);
    return S_OK;
}

static HRESULT WINAPI ps_map_Clear(IMap_HSTRING_IInspectable *iface)
{
    struct propset_obj *impl = impl_from_ps_map(iface);
    struct list removed = LIST_INIT(removed);
    struct prop_entry *e, *next;

    AcquireSRWLockExclusive(&impl->lock);
    list_move_tail(&removed, &impl->entries);
    impl->count = 0;
    ReleaseSRWLockExclusive(&impl->lock);

    LIST_FOR_EACH_ENTRY_SAFE(e, next, &removed, struct prop_entry, entry)
    {
        list_remove(&e->entry);
        WindowsDeleteString(e->key);
        if (e->value) IInspectable_Release(e->value);
        free(e);
    }
    return S_OK;
}

static const IMap_HSTRING_IInspectableVtbl ps_map_vtbl =
{
    ps_map_QI, ps_map_AddRef, ps_map_Release, ps_map_GetIids, ps_map_GetRCN, ps_map_GetTL,
    ps_map_Lookup, ps_map_get_Size, ps_map_HasKey, ps_map_GetView,
    ps_map_Insert, ps_map_Remove, ps_map_Clear,
};

static HRESULT WINAPI ps_obs_QI(IObservableMap_HSTRING_IInspectable *i, REFIID iid, void **out) { return ps_QI(&impl_from_ps_obs(i)->IPropertySet_iface, iid, out); }
static ULONG WINAPI ps_obs_AddRef(IObservableMap_HSTRING_IInspectable *i) { return ps_AddRef(&impl_from_ps_obs(i)->IPropertySet_iface); }
static ULONG WINAPI ps_obs_Release(IObservableMap_HSTRING_IInspectable *i) { return ps_Release(&impl_from_ps_obs(i)->IPropertySet_iface); }
static HRESULT WINAPI ps_obs_GetIids(IObservableMap_HSTRING_IInspectable *i, ULONG *c, IID **id) { return ps_GetIids(&impl_from_ps_obs(i)->IPropertySet_iface, c, id); }
static HRESULT WINAPI ps_obs_GetRCN(IObservableMap_HSTRING_IInspectable *i, HSTRING *n) { return ps_GetRCN(&impl_from_ps_obs(i)->IPropertySet_iface, n); }
static HRESULT WINAPI ps_obs_GetTL(IObservableMap_HSTRING_IInspectable *i, TrustLevel *l) { return ps_GetTL(&impl_from_ps_obs(i)->IPropertySet_iface, l); }
static HRESULT WINAPI ps_obs_add_MapChanged(IObservableMap_HSTRING_IInspectable *iface,
        IMapChangedEventHandler_HSTRING_IInspectable *handler, EventRegistrationToken *token)
{
    struct propset_obj *impl = impl_from_ps_obs(iface);
    if (!handler || !token) return E_INVALIDARG;
    AcquireSRWLockExclusive(&impl->lock);
    token->value = ++impl->next_token;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI ps_obs_remove_MapChanged(IObservableMap_HSTRING_IInspectable *iface,
        EventRegistrationToken token)
{
    return S_OK;
}

static const IObservableMap_HSTRING_IInspectableVtbl ps_obs_vtbl =
{
    ps_obs_QI, ps_obs_AddRef, ps_obs_Release, ps_obs_GetIids, ps_obs_GetRCN, ps_obs_GetTL,
    ps_obs_add_MapChanged, ps_obs_remove_MapChanged,
};

static HRESULT ps_create_iterator(struct propset_obj *impl, IIterator_IKeyValuePair_HSTRING_IInspectable **out)
{
    struct propset_iter *it;
    struct prop_entry *e;
    UINT32 i = 0;

    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &ps_iter_vtbl;
    it->ref = 1;

    AcquireSRWLockShared(&impl->lock);
    if (impl->count > 0)
    {
        it->items = calloc(impl->count, sizeof(*it->items));
        if (it->items)
        {
            LIST_FOR_EACH_ENTRY(e, &impl->entries, struct prop_entry, entry)
            {
                if (i < impl->count && SUCCEEDED(kv_pair_create(e->key, e->value, &it->items[i])))
                    i++;
            }
            it->count = i;
        }
    }
    ReleaseSRWLockShared(&impl->lock);

    CoCreateFreeThreadedMarshaler((IUnknown *)&it->IIterator_iface, &it->ftm);
    InterlockedIncrement(&module_ref);
    *out = &it->IIterator_iface;
    return S_OK;
}

static HRESULT WINAPI ps_it_QI(IIterable_IKeyValuePair_HSTRING_IInspectable *i, REFIID iid, void **out) { return ps_QI(&impl_from_ps_iter_able(i)->IPropertySet_iface, iid, out); }
static ULONG WINAPI ps_it_AddRef(IIterable_IKeyValuePair_HSTRING_IInspectable *i) { return ps_AddRef(&impl_from_ps_iter_able(i)->IPropertySet_iface); }
static ULONG WINAPI ps_it_Release(IIterable_IKeyValuePair_HSTRING_IInspectable *i) { return ps_Release(&impl_from_ps_iter_able(i)->IPropertySet_iface); }
static HRESULT WINAPI ps_it_GetIids(IIterable_IKeyValuePair_HSTRING_IInspectable *i, ULONG *c, IID **id) { return ps_GetIids(&impl_from_ps_iter_able(i)->IPropertySet_iface, c, id); }
static HRESULT WINAPI ps_it_GetRCN(IIterable_IKeyValuePair_HSTRING_IInspectable *i, HSTRING *n) { return ps_GetRCN(&impl_from_ps_iter_able(i)->IPropertySet_iface, n); }
static HRESULT WINAPI ps_it_GetTL(IIterable_IKeyValuePair_HSTRING_IInspectable *i, TrustLevel *l) { return ps_GetTL(&impl_from_ps_iter_able(i)->IPropertySet_iface, l); }
static HRESULT WINAPI ps_it_First(IIterable_IKeyValuePair_HSTRING_IInspectable *i, IIterator_IKeyValuePair_HSTRING_IInspectable **out)
{
    return ps_create_iterator(impl_from_ps_iter_able(i), out);
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl ps_it_vtbl =
{
    ps_it_QI, ps_it_AddRef, ps_it_Release, ps_it_GetIids, ps_it_GetRCN, ps_it_GetTL,
    ps_it_First,
};

static HRESULT propset_create(struct propset_obj **out)
{
    struct propset_obj *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IPropertySet_iface.lpVtbl = &ps_vtbl;
    impl->IMap_iface.lpVtbl = &ps_map_vtbl;
    impl->IObservableMap_iface.lpVtbl = &ps_obs_vtbl;
    impl->IIterable_iface.lpVtbl = &ps_it_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    list_init(&impl->entries);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPropertySet_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = impl;
    return S_OK;
}

/* =====================================================================
 * Windows.System.UserAgeRange
 * ===================================================================== */
struct user_age_range
{
    IUserAgeRange IUserAgeRange_iface;
    IUnknown *ftm;
    LONG ref;
    INT32 lower;
    INT32 upper;
};

static inline struct user_age_range *impl_from_age_range(IUserAgeRange *iface)
{
    return CONTAINING_RECORD(iface, struct user_age_range, IUserAgeRange_iface);
}

static HRESULT WINAPI age_range_QI(IUserAgeRange *iface, REFIID iid, void **out)
{
    struct user_age_range *impl = impl_from_age_range(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUserAgeRange))
    {
        *out = &impl->IUserAgeRange_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI age_range_AddRef(IUserAgeRange *iface)
{
    return InterlockedIncrement(&impl_from_age_range(iface)->ref);
}

static ULONG WINAPI age_range_Release(IUserAgeRange *iface)
{
    struct user_age_range *impl = impl_from_age_range(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI age_range_GetIids(IUserAgeRange *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IUserAgeRange };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI age_range_GetRCN(IUserAgeRange *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.System.UserAgeRange", name);
}

static HRESULT WINAPI age_range_GetTL(IUserAgeRange *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI age_range_get_Lower(IUserAgeRange *iface, INT32 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_age_range(iface)->lower;
    return S_OK;
}

static HRESULT WINAPI age_range_get_Upper(IUserAgeRange *iface, INT32 *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_age_range(iface)->upper;
    return S_OK;
}

static const IUserAgeRangeVtbl age_range_vtbl =
{
    age_range_QI, age_range_AddRef, age_range_Release,
    age_range_GetIids, age_range_GetRCN, age_range_GetTL,
    age_range_get_Lower, age_range_get_Upper,
};

static HRESULT user_age_range_create(INT32 lower, INT32 upper, IUserAgeRange **out)
{
    struct user_age_range *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IUserAgeRange_iface.lpVtbl = &age_range_vtbl;
    impl->ref = 1;
    impl->lower = lower;
    impl->upper = upper;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IUserAgeRange_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IUserAgeRange_iface;
    return S_OK;
}

/* =====================================================================
 * Current User SID & Property Helpers
 * ===================================================================== */
static void query_current_user_sid(WCHAR *buf, size_t buf_len)
{
    HANDLE token = NULL;
    DWORD needed = 0;
    TOKEN_USER *tu = NULL;
    LPWSTR sid_str = NULL;

    wcscpy(buf, L"S-1-5-21-0-0-0-1000");

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return;

    GetTokenInformation(token, TokenUser, NULL, 0, &needed);
    if (needed > 0 && (tu = malloc(needed)))
    {
        if (GetTokenInformation(token, TokenUser, tu, needed, &needed) &&
            tu->User.Sid && ConvertSidToStringSidW(tu->User.Sid, &sid_str) && sid_str)
        {
            if (wcslen(sid_str) < buf_len)
                wcscpy(buf, sid_str);
            LocalFree(sid_str);
        }
        free(tu);
    }
    CloseHandle(token);
}

static void lookup_user_property(const WCHAR *key, WCHAR *buf, DWORD buf_len)
{
    DWORD len = buf_len;

    buf[0] = 0;
    if (!key) return;

    if (!wcscmp(key, L"DisplayName") || !wcscmp(key, L"AccountName"))
    {
        if (!GetUserNameW(buf, &len))
            wcscpy(buf, L"User");
    }
    else if (!wcscmp(key, L"DomainName"))
    {
        if (!GetComputerNameW(buf, &len))
            wcscpy(buf, L"localhost");
    }
    else if (!wcscmp(key, L"ProviderName"))
    {
        wcscpy(buf, L"Local");
    }
}

/* =====================================================================
 * Windows.System.User (IUser, IUser2, IUser3, IUser4)
 * ===================================================================== */
struct user_obj
{
    IUser IUser_iface;
    IUser2 IUser2_iface;
    IUser3 IUser3_iface;
    IUser4 IUser4_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR sid[128];
};

static inline struct user_obj *impl_from_IUser(IUser *i) { return CONTAINING_RECORD(i, struct user_obj, IUser_iface); }
static inline struct user_obj *impl_from_IUser2(IUser2 *i) { return CONTAINING_RECORD(i, struct user_obj, IUser2_iface); }
static inline struct user_obj *impl_from_IUser3(IUser3 *i) { return CONTAINING_RECORD(i, struct user_obj, IUser3_iface); }
static inline struct user_obj *impl_from_IUser4(IUser4 *i) { return CONTAINING_RECORD(i, struct user_obj, IUser4_iface); }

static HRESULT WINAPI user_QI(IUser *iface, REFIID iid, void **out)
{
    struct user_obj *impl = impl_from_IUser(iface);

    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUser))
    {
        *out = &impl->IUser_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUser2))
    {
        *out = &impl->IUser2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUser3))
    {
        *out = &impl->IUser3_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUser4))
    {
        *out = &impl->IUser4_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI user_AddRef(IUser *iface)
{
    return InterlockedIncrement(&impl_from_IUser(iface)->ref);
}

static ULONG WINAPI user_Release(IUser *iface)
{
    struct user_obj *impl = impl_from_IUser(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI user_GetIids(IUser *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IUser, IID_IUser2, IID_IUser3, IID_IUser4 };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI user_GetRCN(IUser *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.System.User", name);
}

static HRESULT WINAPI user_GetTL(IUser *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI user_get_NonRoamableId(IUser *iface, HSTRING *value)
{
    struct user_obj *impl = impl_from_IUser(iface);
    TRACE("(%p, %p)\n", iface, value);
    return create_hstring_const(impl->sid, value);
}

static HRESULT WINAPI user_get_AuthenticationStatus(IUser *iface, UserAuthenticationStatus *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = UserAuthenticationStatus_LocallyAuthenticated;
    return S_OK;
}

static HRESULT WINAPI user_get_Type(IUser *iface, UserType *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = UserType_LocalUser;
    return S_OK;
}

static HRESULT WINAPI user_GetPropertyAsync(IUser *iface, HSTRING value,
        IAsyncOperation_IInspectable **operation)
{
    const WCHAR *key = WindowsGetStringRawBuffer(value, NULL);
    WCHAR prop_buf[256];
    IInspectable *boxed = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_hstring(value), operation);
    if (!operation) return E_INVALIDARG;

    lookup_user_property(key, prop_buf, ARRAY_SIZE(prop_buf));
    hr = box_string_value(prop_buf, &boxed);
    if (FAILED(hr)) return hr;

    hr = insp_async_create(boxed, operation);
    IInspectable_Release(boxed);
    return hr;
}

static HRESULT WINAPI user_GetPropertiesAsync(IUser *iface, IVectorView_HSTRING *values,
        IAsyncOperation_IPropertySet **operation)
{
    struct propset_obj *ps = NULL;
    UINT32 i, count = 0;
    HRESULT hr;

    TRACE("(%p, %p, %p)\n", iface, values, operation);
    if (!operation) return E_INVALIDARG;

    hr = propset_create(&ps);
    if (FAILED(hr)) return hr;

    if (values && SUCCEEDED(IVectorView_HSTRING_get_Size(values, &count)))
    {
        for (i = 0; i < count; i++)
        {
            HSTRING key = NULL;
            if (SUCCEEDED(IVectorView_HSTRING_GetAt(values, i, &key)) && key)
            {
                const WCHAR *key_buf = WindowsGetStringRawBuffer(key, NULL);
                WCHAR prop_buf[256];
                IInspectable *boxed = NULL;
                boolean replaced = FALSE;

                lookup_user_property(key_buf, prop_buf, ARRAY_SIZE(prop_buf));
                if (SUCCEEDED(box_string_value(prop_buf, &boxed)))
                {
                    IMap_HSTRING_IInspectable_Insert(&ps->IMap_iface, key, boxed, &replaced);
                    IInspectable_Release(boxed);
                }
                WindowsDeleteString(key);
            }
        }
    }

    hr = propset_async_create(&ps->IPropertySet_iface, operation);
    IPropertySet_Release(&ps->IPropertySet_iface);
    return hr;
}

static HRESULT WINAPI user_GetPictureAsync(IUser *iface, UserPictureSize desired_size,
        IAsyncOperation_IRandomAccessStreamReference **operation)
{
    TRACE("(%p, %d, %p)\n", iface, desired_size, operation);
    return streamref_async_create(NULL, operation);
}

static const IUserVtbl user_vtbl =
{
    user_QI, user_AddRef, user_Release, user_GetIids, user_GetRCN, user_GetTL,
    user_get_NonRoamableId, user_get_AuthenticationStatus, user_get_Type,
    user_GetPropertyAsync, user_GetPropertiesAsync, user_GetPictureAsync,
};

/* IUser2 */
static HRESULT WINAPI user2_QI(IUser2 *i, REFIID iid, void **out) { return user_QI(&impl_from_IUser2(i)->IUser_iface, iid, out); }
static ULONG WINAPI user2_AddRef(IUser2 *i) { return user_AddRef(&impl_from_IUser2(i)->IUser_iface); }
static ULONG WINAPI user2_Release(IUser2 *i) { return user_Release(&impl_from_IUser2(i)->IUser_iface); }
static HRESULT WINAPI user2_GetIids(IUser2 *i, ULONG *c, IID **id) { return user_GetIids(&impl_from_IUser2(i)->IUser_iface, c, id); }
static HRESULT WINAPI user2_GetRCN(IUser2 *i, HSTRING *n) { return user_GetRCN(&impl_from_IUser2(i)->IUser_iface, n); }
static HRESULT WINAPI user2_GetTL(IUser2 *i, TrustLevel *l) { return user_GetTL(&impl_from_IUser2(i)->IUser_iface, l); }
static HRESULT WINAPI user2_CheckUserAgeConsentGroupAsync(IUser2 *iface, UserAgeConsentGroup group,
        IAsyncOperation_UserAgeConsentResult **operation)
{
    TRACE("(%p, %d, %p)\n", iface, group, operation);
    return ageconsent_async_create(UserAgeConsentResult_NotEnforced, operation);
}

static const IUser2Vtbl user2_vtbl =
{
    user2_QI, user2_AddRef, user2_Release, user2_GetIids, user2_GetRCN, user2_GetTL,
    user2_CheckUserAgeConsentGroupAsync,
};

/* IUser3 */
static HRESULT WINAPI user3_QI(IUser3 *i, REFIID iid, void **out) { return user_QI(&impl_from_IUser3(i)->IUser_iface, iid, out); }
static ULONG WINAPI user3_AddRef(IUser3 *i) { return user_AddRef(&impl_from_IUser3(i)->IUser_iface); }
static ULONG WINAPI user3_Release(IUser3 *i) { return user_Release(&impl_from_IUser3(i)->IUser_iface); }
static HRESULT WINAPI user3_GetIids(IUser3 *i, ULONG *c, IID **id) { return user_GetIids(&impl_from_IUser3(i)->IUser_iface, c, id); }
static HRESULT WINAPI user3_GetRCN(IUser3 *i, HSTRING *n) { return user_GetRCN(&impl_from_IUser3(i)->IUser_iface, n); }
static HRESULT WINAPI user3_GetTL(IUser3 *i, TrustLevel *l) { return user_GetTL(&impl_from_IUser3(i)->IUser_iface, l); }
static HRESULT WINAPI user3_GetUserAgeRangeAsync(IUser3 *iface, IAsyncOperation_UserAgeRange **operation)
{
    IUserAgeRange *range = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, operation);
    if (!operation) return E_INVALIDARG;
    hr = user_age_range_create(18, 120, &range);
    if (FAILED(hr)) return hr;
    hr = agerange_async_create(range, operation);
    IUserAgeRange_Release(range);
    return hr;
}
static HRESULT WINAPI user3_GetAgeVerificationStatusAsync(IUser3 *iface,
        IAsyncOperation_UserAgeVerificationStatus **operation)
{
    TRACE("(%p, %p)\n", iface, operation);
    return ageverify_async_create(UserAgeVerificationStatus_NotApplicable, operation);
}

static const IUser3Vtbl user3_vtbl =
{
    user3_QI, user3_AddRef, user3_Release, user3_GetIids, user3_GetRCN, user3_GetTL,
    user3_GetUserAgeRangeAsync, user3_GetAgeVerificationStatusAsync,
};

/* IUser4 */
static HRESULT WINAPI user4_QI(IUser4 *i, REFIID iid, void **out) { return user_QI(&impl_from_IUser4(i)->IUser_iface, iid, out); }
static ULONG WINAPI user4_AddRef(IUser4 *i) { return user_AddRef(&impl_from_IUser4(i)->IUser_iface); }
static ULONG WINAPI user4_Release(IUser4 *i) { return user_Release(&impl_from_IUser4(i)->IUser_iface); }
static HRESULT WINAPI user4_GetIids(IUser4 *i, ULONG *c, IID **id) { return user_GetIids(&impl_from_IUser4(i)->IUser_iface, c, id); }
static HRESULT WINAPI user4_GetRCN(IUser4 *i, HSTRING *n) { return user_GetRCN(&impl_from_IUser4(i)->IUser_iface, n); }
static HRESULT WINAPI user4_GetTL(IUser4 *i, TrustLevel *l) { return user_GetTL(&impl_from_IUser4(i)->IUser_iface, l); }
static HRESULT WINAPI user4_CheckAgeStatusAsync(IUser4 *iface, UserAgeConsentGroup group,
        IAsyncOperation_UserAgeConsentResult **operation)
{
    TRACE("(%p, %d, %p)\n", iface, group, operation);
    return ageconsent_async_create(UserAgeConsentResult_NotEnforced, operation);
}

static const IUser4Vtbl user4_vtbl =
{
    user4_QI, user4_AddRef, user4_Release, user4_GetIids, user4_GetRCN, user4_GetTL,
    user4_CheckAgeStatusAsync,
};

static HRESULT default_user_create(IUser **out)
{
    struct user_obj *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IUser_iface.lpVtbl = &user_vtbl;
    impl->IUser2_iface.lpVtbl = &user2_vtbl;
    impl->IUser3_iface.lpVtbl = &user3_vtbl;
    impl->IUser4_iface.lpVtbl = &user4_vtbl;
    impl->ref = 1;
    query_current_user_sid(impl->sid, ARRAY_SIZE(impl->sid));
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IUser_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *out = &impl->IUser_iface;
    return S_OK;
}

/* =====================================================================
 * IVectorView<User*> + IIterable<User*> + IIterator<User*>
 * ===================================================================== */
struct user_iter
{
    IIterator_User IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    IUser *item;
    UINT32 count;
    UINT32 index;
};

static inline struct user_iter *impl_from_user_iter(IIterator_User *i)
{
    return CONTAINING_RECORD(i, struct user_iter, IIterator_iface);
}

static HRESULT WINAPI user_iter_QI(IIterator_User *iface, REFIID iid, void **out)
{
    struct user_iter *impl = impl_from_user_iter(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_User))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI user_iter_AddRef(IIterator_User *i) { return InterlockedIncrement(&impl_from_user_iter(i)->ref); }
static ULONG WINAPI user_iter_Release(IIterator_User *i)
{
    struct user_iter *impl = impl_from_user_iter(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->item) IUser_Release(impl->item);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI user_iter_GetIids(IIterator_User *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IIterator_User };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI user_iter_GetRCN(IIterator_User *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IIterator`1<Windows.System.User>", n);
}
static HRESULT WINAPI user_iter_GetTL(IIterator_User *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI user_iter_get_Current(IIterator_User *i, IUser **val)
{
    struct user_iter *impl = impl_from_user_iter(i);
    if (!val) return E_INVALIDARG;
    if (impl->index >= impl->count || !impl->item) { *val = NULL; return E_BOUNDS; }
    *val = impl->item;
    IUser_AddRef(*val);
    return S_OK;
}
static HRESULT WINAPI user_iter_get_HasCurrent(IIterator_User *i, boolean *val)
{
    struct user_iter *impl = impl_from_user_iter(i);
    if (!val) return E_INVALIDARG;
    *val = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI user_iter_MoveNext(IIterator_User *i, boolean *val)
{
    struct user_iter *impl = impl_from_user_iter(i);
    if (!val) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *val = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI user_iter_GetMany(IIterator_User *i, UINT32 cap, IUser **items, UINT32 *actual)
{
    struct user_iter *impl = impl_from_user_iter(i);
    if (!actual) return E_INVALIDARG;
    if (cap > 0 && impl->index < impl->count && impl->item)
    {
        items[0] = impl->item;
        IUser_AddRef(items[0]);
        impl->index++;
        *actual = 1;
    }
    else
    {
        *actual = 0;
    }
    return S_OK;
}

static const IIterator_UserVtbl user_iter_vtbl =
{
    user_iter_QI, user_iter_AddRef, user_iter_Release,
    user_iter_GetIids, user_iter_GetRCN, user_iter_GetTL,
    user_iter_get_Current, user_iter_get_HasCurrent, user_iter_MoveNext, user_iter_GetMany,
};

struct user_vec_view
{
    IVectorView_User IVectorView_iface;
    IIterable_User IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    IUser *item;
    UINT32 count;
};

static inline struct user_vec_view *impl_from_uvec(IVectorView_User *i) { return CONTAINING_RECORD(i, struct user_vec_view, IVectorView_iface); }
static inline struct user_vec_view *impl_from_uvec_it(IIterable_User *i) { return CONTAINING_RECORD(i, struct user_vec_view, IIterable_iface); }

static HRESULT WINAPI uvec_QI(IVectorView_User *iface, REFIID iid, void **out)
{
    struct user_vec_view *impl = impl_from_uvec(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_User))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_User))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI uvec_AddRef(IVectorView_User *i) { return InterlockedIncrement(&impl_from_uvec(i)->ref); }
static ULONG WINAPI uvec_Release(IVectorView_User *i)
{
    struct user_vec_view *impl = impl_from_uvec(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->item) IUser_Release(impl->item);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI uvec_GetIids(IVectorView_User *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IVectorView_User, IID_IIterable_User };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI uvec_GetRCN(IVectorView_User *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IVectorView`1<Windows.System.User>", n);
}
static HRESULT WINAPI uvec_GetTL(IVectorView_User *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI uvec_GetAt(IVectorView_User *i, UINT32 idx, IUser **out)
{
    struct user_vec_view *impl = impl_from_uvec(i);
    if (!out) return E_INVALIDARG;
    if (idx >= impl->count || !impl->item) { *out = NULL; return E_BOUNDS; }
    *out = impl->item;
    IUser_AddRef(*out);
    return S_OK;
}
static HRESULT WINAPI uvec_get_Size(IVectorView_User *i, UINT32 *size)
{
    if (!size) return E_INVALIDARG;
    *size = impl_from_uvec(i)->count;
    return S_OK;
}
static HRESULT WINAPI uvec_IndexOf(IVectorView_User *i, IUser *val, UINT32 *idx, boolean *found)
{
    struct user_vec_view *impl = impl_from_uvec(i);
    if (!idx || !found) return E_INVALIDARG;
    if (impl->count > 0 && impl->item == val)
    {
        *idx = 0;
        *found = TRUE;
    }
    else
    {
        *idx = 0;
        *found = FALSE;
    }
    return S_OK;
}
static HRESULT WINAPI uvec_GetMany(IVectorView_User *i, UINT32 start, UINT32 cap, IUser **items, UINT32 *actual)
{
    struct user_vec_view *impl = impl_from_uvec(i);
    if (!actual) return E_INVALIDARG;
    if (start == 0 && cap > 0 && impl->count > 0 && impl->item)
    {
        items[0] = impl->item;
        IUser_AddRef(items[0]);
        *actual = 1;
    }
    else
    {
        *actual = 0;
    }
    return S_OK;
}

static const IVectorView_UserVtbl uvec_vtbl =
{
    uvec_QI, uvec_AddRef, uvec_Release, uvec_GetIids, uvec_GetRCN, uvec_GetTL,
    uvec_GetAt, uvec_get_Size, uvec_IndexOf, uvec_GetMany,
};

static HRESULT WINAPI uvec_it_QI(IIterable_User *i, REFIID iid, void **out) { return uvec_QI(&impl_from_uvec_it(i)->IVectorView_iface, iid, out); }
static ULONG WINAPI uvec_it_AddRef(IIterable_User *i) { return uvec_AddRef(&impl_from_uvec_it(i)->IVectorView_iface); }
static ULONG WINAPI uvec_it_Release(IIterable_User *i) { return uvec_Release(&impl_from_uvec_it(i)->IVectorView_iface); }
static HRESULT WINAPI uvec_it_GetIids(IIterable_User *i, ULONG *c, IID **id) { return uvec_GetIids(&impl_from_uvec_it(i)->IVectorView_iface, c, id); }
static HRESULT WINAPI uvec_it_GetRCN(IIterable_User *i, HSTRING *n) { return uvec_GetRCN(&impl_from_uvec_it(i)->IVectorView_iface, n); }
static HRESULT WINAPI uvec_it_GetTL(IIterable_User *i, TrustLevel *l) { return uvec_GetTL(&impl_from_uvec_it(i)->IVectorView_iface, l); }
static HRESULT WINAPI uvec_it_First(IIterable_User *i, IIterator_User **out)
{
    struct user_vec_view *vec = impl_from_uvec_it(i);
    struct user_iter *it;

    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &user_iter_vtbl;
    it->ref = 1;
    it->count = vec->count;
    it->item = vec->item;
    if (it->item) IUser_AddRef(it->item);
    CoCreateFreeThreadedMarshaler((IUnknown *)&it->IIterator_iface, &it->ftm);
    InterlockedIncrement(&module_ref);
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_UserVtbl uvec_it_vtbl =
{
    uvec_it_QI, uvec_it_AddRef, uvec_it_Release, uvec_it_GetIids, uvec_it_GetRCN, uvec_it_GetTL,
    uvec_it_First,
};

static HRESULT user_vec_view_create(IUser *single_user, IVectorView_User **out)
{
    struct user_vec_view *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVectorView_iface.lpVtbl = &uvec_vtbl;
    impl->IIterable_iface.lpVtbl = &uvec_it_vtbl;
    impl->ref = 1;
    if (single_user)
    {
        impl->item = single_user;
        IUser_AddRef(single_user);
        impl->count = 1;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IVectorView_iface;
    return S_OK;
}

/* =====================================================================
 * Empty IVectorView<UserWatcherUpdateKind> + IIterable + IIterator
 * ===================================================================== */
struct empty_ukind_iter
{
    IIterator_UserWatcherUpdateKind IIterator_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_ukind_iter *impl_from_uki(IIterator_UserWatcherUpdateKind *i)
{
    return CONTAINING_RECORD(i, struct empty_ukind_iter, IIterator_iface);
}

static HRESULT WINAPI uki_QI(IIterator_UserWatcherUpdateKind *iface, REFIID iid, void **out)
{
    struct empty_ukind_iter *impl = impl_from_uki(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_UserWatcherUpdateKind))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI uki_AddRef(IIterator_UserWatcherUpdateKind *i) { return InterlockedIncrement(&impl_from_uki(i)->ref); }
static ULONG WINAPI uki_Release(IIterator_UserWatcherUpdateKind *i)
{
    struct empty_ukind_iter *impl = impl_from_uki(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI uki_GetIids(IIterator_UserWatcherUpdateKind *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IIterator_UserWatcherUpdateKind };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI uki_GetRCN(IIterator_UserWatcherUpdateKind *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IIterator`1<Windows.System.UserWatcherUpdateKind>", n);
}
static HRESULT WINAPI uki_GetTL(IIterator_UserWatcherUpdateKind *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI uki_get_Current(IIterator_UserWatcherUpdateKind *i, UserWatcherUpdateKind *v) { return E_BOUNDS; }
static HRESULT WINAPI uki_get_HasCurrent(IIterator_UserWatcherUpdateKind *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI uki_MoveNext(IIterator_UserWatcherUpdateKind *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI uki_GetMany(IIterator_UserWatcherUpdateKind *i, UINT32 cap, UserWatcherUpdateKind *items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}
static const IIterator_UserWatcherUpdateKindVtbl uki_vtbl =
{
    uki_QI, uki_AddRef, uki_Release, uki_GetIids, uki_GetRCN, uki_GetTL,
    uki_get_Current, uki_get_HasCurrent, uki_MoveNext, uki_GetMany,
};

struct empty_ukind_vec
{
    IVectorView_UserWatcherUpdateKind IVectorView_iface;
    IIterable_UserWatcherUpdateKind IIterable_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_ukind_vec *impl_from_ukv(IVectorView_UserWatcherUpdateKind *i) { return CONTAINING_RECORD(i, struct empty_ukind_vec, IVectorView_iface); }
static inline struct empty_ukind_vec *impl_from_ukv_it(IIterable_UserWatcherUpdateKind *i) { return CONTAINING_RECORD(i, struct empty_ukind_vec, IIterable_iface); }

static HRESULT WINAPI ukv_QI(IVectorView_UserWatcherUpdateKind *iface, REFIID iid, void **out)
{
    struct empty_ukind_vec *impl = impl_from_ukv(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_UserWatcherUpdateKind))
    {
        *out = &impl->IVectorView_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_UserWatcherUpdateKind))
    {
        *out = &impl->IIterable_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ukv_AddRef(IVectorView_UserWatcherUpdateKind *i) { return InterlockedIncrement(&impl_from_ukv(i)->ref); }
static ULONG WINAPI ukv_Release(IVectorView_UserWatcherUpdateKind *i)
{
    struct empty_ukind_vec *impl = impl_from_ukv(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI ukv_GetIids(IVectorView_UserWatcherUpdateKind *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IVectorView_UserWatcherUpdateKind, IID_IIterable_UserWatcherUpdateKind };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ukv_GetRCN(IVectorView_UserWatcherUpdateKind *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.Foundation.Collections.IVectorView`1<Windows.System.UserWatcherUpdateKind>", n);
}
static HRESULT WINAPI ukv_GetTL(IVectorView_UserWatcherUpdateKind *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ukv_GetAt(IVectorView_UserWatcherUpdateKind *i, UINT32 idx, UserWatcherUpdateKind *v) { return E_BOUNDS; }
static HRESULT WINAPI ukv_get_Size(IVectorView_UserWatcherUpdateKind *i, UINT32 *size) { if (!size) return E_INVALIDARG; *size = 0; return S_OK; }
static HRESULT WINAPI ukv_IndexOf(IVectorView_UserWatcherUpdateKind *i, UserWatcherUpdateKind v, UINT32 *idx, boolean *found)
{
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0;
    *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI ukv_GetMany(IVectorView_UserWatcherUpdateKind *i, UINT32 start, UINT32 cap, UserWatcherUpdateKind *items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}
static const IVectorView_UserWatcherUpdateKindVtbl ukv_vtbl =
{
    ukv_QI, ukv_AddRef, ukv_Release, ukv_GetIids, ukv_GetRCN, ukv_GetTL,
    ukv_GetAt, ukv_get_Size, ukv_IndexOf, ukv_GetMany,
};

static HRESULT WINAPI ukv_it_QI(IIterable_UserWatcherUpdateKind *i, REFIID iid, void **out) { return ukv_QI(&impl_from_ukv_it(i)->IVectorView_iface, iid, out); }
static ULONG WINAPI ukv_it_AddRef(IIterable_UserWatcherUpdateKind *i) { return ukv_AddRef(&impl_from_ukv_it(i)->IVectorView_iface); }
static ULONG WINAPI ukv_it_Release(IIterable_UserWatcherUpdateKind *i) { return ukv_Release(&impl_from_ukv_it(i)->IVectorView_iface); }
static HRESULT WINAPI ukv_it_GetIids(IIterable_UserWatcherUpdateKind *i, ULONG *c, IID **id) { return ukv_GetIids(&impl_from_ukv_it(i)->IVectorView_iface, c, id); }
static HRESULT WINAPI ukv_it_GetRCN(IIterable_UserWatcherUpdateKind *i, HSTRING *n) { return ukv_GetRCN(&impl_from_ukv_it(i)->IVectorView_iface, n); }
static HRESULT WINAPI ukv_it_GetTL(IIterable_UserWatcherUpdateKind *i, TrustLevel *l) { return ukv_GetTL(&impl_from_ukv_it(i)->IVectorView_iface, l); }
static HRESULT WINAPI ukv_it_First(IIterable_UserWatcherUpdateKind *i, IIterator_UserWatcherUpdateKind **out)
{
    struct empty_ukind_iter *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &uki_vtbl;
    it->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&it->IIterator_iface, &it->ftm);
    InterlockedIncrement(&module_ref);
    *out = &it->IIterator_iface;
    return S_OK;
}
static const IIterable_UserWatcherUpdateKindVtbl ukv_it_vtbl =
{
    ukv_it_QI, ukv_it_AddRef, ukv_it_Release, ukv_it_GetIids, ukv_it_GetRCN, ukv_it_GetTL,
    ukv_it_First,
};

static HRESULT empty_ukind_vec_create(IVectorView_UserWatcherUpdateKind **out)
{
    struct empty_ukind_vec *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVectorView_iface.lpVtbl = &ukv_vtbl;
    impl->IIterable_iface.lpVtbl = &ukv_it_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IVectorView_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.UserChangedEventArgs (IUserChangedEventArgs & 2)
 * ===================================================================== */
struct user_changed_args
{
    IUserChangedEventArgs IArgs_iface;
    IUserChangedEventArgs2 IArgs2_iface;
    IUnknown *ftm;
    LONG ref;
    IUser *user;
};

static inline struct user_changed_args *impl_from_ucargs(IUserChangedEventArgs *i) { return CONTAINING_RECORD(i, struct user_changed_args, IArgs_iface); }
static inline struct user_changed_args *impl_from_ucargs2(IUserChangedEventArgs2 *i) { return CONTAINING_RECORD(i, struct user_changed_args, IArgs2_iface); }

static HRESULT WINAPI ucargs_QI(IUserChangedEventArgs *iface, REFIID iid, void **out)
{
    struct user_changed_args *impl = impl_from_ucargs(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUserChangedEventArgs))
    {
        *out = &impl->IArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUserChangedEventArgs2))
    {
        *out = &impl->IArgs2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ucargs_AddRef(IUserChangedEventArgs *i) { return InterlockedIncrement(&impl_from_ucargs(i)->ref); }
static ULONG WINAPI ucargs_Release(IUserChangedEventArgs *i)
{
    struct user_changed_args *impl = impl_from_ucargs(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->user) IUser_Release(impl->user);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI ucargs_GetIids(IUserChangedEventArgs *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IUserChangedEventArgs, IID_IUserChangedEventArgs2 };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ucargs_GetRCN(IUserChangedEventArgs *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.System.UserChangedEventArgs", n);
}
static HRESULT WINAPI ucargs_GetTL(IUserChangedEventArgs *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ucargs_get_User(IUserChangedEventArgs *iface, IUser **value)
{
    struct user_changed_args *impl = impl_from_ucargs(iface);
    if (!value) return E_INVALIDARG;
    *value = impl->user;
    if (*value) IUser_AddRef(*value);
    return S_OK;
}
static const IUserChangedEventArgsVtbl ucargs_vtbl =
{
    ucargs_QI, ucargs_AddRef, ucargs_Release, ucargs_GetIids, ucargs_GetRCN, ucargs_GetTL,
    ucargs_get_User,
};

static HRESULT WINAPI ucargs2_QI(IUserChangedEventArgs2 *i, REFIID iid, void **out) { return ucargs_QI(&impl_from_ucargs2(i)->IArgs_iface, iid, out); }
static ULONG WINAPI ucargs2_AddRef(IUserChangedEventArgs2 *i) { return ucargs_AddRef(&impl_from_ucargs2(i)->IArgs_iface); }
static ULONG WINAPI ucargs2_Release(IUserChangedEventArgs2 *i) { return ucargs_Release(&impl_from_ucargs2(i)->IArgs_iface); }
static HRESULT WINAPI ucargs2_GetIids(IUserChangedEventArgs2 *i, ULONG *c, IID **id) { return ucargs_GetIids(&impl_from_ucargs2(i)->IArgs_iface, c, id); }
static HRESULT WINAPI ucargs2_GetRCN(IUserChangedEventArgs2 *i, HSTRING *n) { return ucargs_GetRCN(&impl_from_ucargs2(i)->IArgs_iface, n); }
static HRESULT WINAPI ucargs2_GetTL(IUserChangedEventArgs2 *i, TrustLevel *l) { return ucargs_GetTL(&impl_from_ucargs2(i)->IArgs_iface, l); }
static HRESULT WINAPI ucargs2_get_ChangedPropertyKinds(IUserChangedEventArgs2 *i,
        IVectorView_UserWatcherUpdateKind **value)
{
    return empty_ukind_vec_create(value);
}
static const IUserChangedEventArgs2Vtbl ucargs2_vtbl =
{
    ucargs2_QI, ucargs2_AddRef, ucargs2_Release, ucargs2_GetIids, ucargs2_GetRCN, ucargs2_GetTL,
    ucargs2_get_ChangedPropertyKinds,
};

static HRESULT user_changed_args_create(IUser *user, IUserChangedEventArgs **out)
{
    struct user_changed_args *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IArgs_iface.lpVtbl = &ucargs_vtbl;
    impl->IArgs2_iface.lpVtbl = &ucargs2_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef(user);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IArgs_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IArgs_iface;
    return S_OK;
}

/* =====================================================================
 * UserAuthenticationStatusChangeDeferral & ChangingEventArgs
 * ===================================================================== */
struct auth_deferral
{
    IUserAuthenticationStatusChangeDeferral IDeferral_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct auth_deferral *impl_from_adef(IUserAuthenticationStatusChangeDeferral *i)
{
    return CONTAINING_RECORD(i, struct auth_deferral, IDeferral_iface);
}

static HRESULT WINAPI adef_QI(IUserAuthenticationStatusChangeDeferral *iface, REFIID iid, void **out)
{
    struct auth_deferral *impl = impl_from_adef(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUserAuthenticationStatusChangeDeferral))
    {
        *out = &impl->IDeferral_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI adef_AddRef(IUserAuthenticationStatusChangeDeferral *i) { return InterlockedIncrement(&impl_from_adef(i)->ref); }
static ULONG WINAPI adef_Release(IUserAuthenticationStatusChangeDeferral *i)
{
    struct auth_deferral *impl = impl_from_adef(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI adef_GetIids(IUserAuthenticationStatusChangeDeferral *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IUserAuthenticationStatusChangeDeferral };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI adef_GetRCN(IUserAuthenticationStatusChangeDeferral *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.System.UserAuthenticationStatusChangeDeferral", n);
}
static HRESULT WINAPI adef_GetTL(IUserAuthenticationStatusChangeDeferral *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI adef_Complete(IUserAuthenticationStatusChangeDeferral *i) { return S_OK; }

static const IUserAuthenticationStatusChangeDeferralVtbl adef_vtbl =
{
    adef_QI, adef_AddRef, adef_Release, adef_GetIids, adef_GetRCN, adef_GetTL,
    adef_Complete,
};

struct auth_changing_args
{
    IUserAuthenticationStatusChangingEventArgs IArgs_iface;
    IUnknown *ftm;
    LONG ref;
    IUser *user;
    UserAuthenticationStatus current_status;
    UserAuthenticationStatus new_status;
};

static inline struct auth_changing_args *impl_from_acargs(IUserAuthenticationStatusChangingEventArgs *i)
{
    return CONTAINING_RECORD(i, struct auth_changing_args, IArgs_iface);
}

static HRESULT WINAPI acargs_QI(IUserAuthenticationStatusChangingEventArgs *iface, REFIID iid, void **out)
{
    struct auth_changing_args *impl = impl_from_acargs(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUserAuthenticationStatusChangingEventArgs))
    {
        *out = &impl->IArgs_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI acargs_AddRef(IUserAuthenticationStatusChangingEventArgs *i) { return InterlockedIncrement(&impl_from_acargs(i)->ref); }
static ULONG WINAPI acargs_Release(IUserAuthenticationStatusChangingEventArgs *i)
{
    struct auth_changing_args *impl = impl_from_acargs(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->user) IUser_Release(impl->user);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI acargs_GetIids(IUserAuthenticationStatusChangingEventArgs *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IUserAuthenticationStatusChangingEventArgs };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI acargs_GetRCN(IUserAuthenticationStatusChangingEventArgs *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.System.UserAuthenticationStatusChangingEventArgs", n);
}
static HRESULT WINAPI acargs_GetTL(IUserAuthenticationStatusChangingEventArgs *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI acargs_GetDeferral(IUserAuthenticationStatusChangingEventArgs *i,
        IUserAuthenticationStatusChangeDeferral **out)
{
    struct auth_deferral *def;
    if (!out) return E_INVALIDARG;
    if (!(def = calloc(1, sizeof(*def)))) return E_OUTOFMEMORY;
    def->IDeferral_iface.lpVtbl = &adef_vtbl;
    def->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&def->IDeferral_iface, &def->ftm);
    InterlockedIncrement(&module_ref);
    *out = &def->IDeferral_iface;
    return S_OK;
}
static HRESULT WINAPI acargs_get_User(IUserAuthenticationStatusChangingEventArgs *i, IUser **value)
{
    struct auth_changing_args *impl = impl_from_acargs(i);
    if (!value) return E_INVALIDARG;
    *value = impl->user;
    if (*value) IUser_AddRef(*value);
    return S_OK;
}
static HRESULT WINAPI acargs_get_NewStatus(IUserAuthenticationStatusChangingEventArgs *i, UserAuthenticationStatus *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_acargs(i)->new_status;
    return S_OK;
}
static HRESULT WINAPI acargs_get_CurrentStatus(IUserAuthenticationStatusChangingEventArgs *i, UserAuthenticationStatus *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_acargs(i)->current_status;
    return S_OK;
}

static const IUserAuthenticationStatusChangingEventArgsVtbl acargs_vtbl =
{
    acargs_QI, acargs_AddRef, acargs_Release, acargs_GetIids, acargs_GetRCN, acargs_GetTL,
    acargs_GetDeferral, acargs_get_User, acargs_get_NewStatus, acargs_get_CurrentStatus,
};

HRESULT user_auth_changing_args_create(IUser *user, UserAuthenticationStatus current_status,
        UserAuthenticationStatus new_status, IUserAuthenticationStatusChangingEventArgs **out)
{
    struct auth_changing_args *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IArgs_iface.lpVtbl = &acargs_vtbl;
    impl->ref = 1;
    impl->user = user;
    if (user) IUser_AddRef(user);
    impl->current_status = current_status;
    impl->new_status = new_status;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IArgs_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IArgs_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.UserWatcher
 * ===================================================================== */
struct watcher_handler_entry
{
    struct list entry;
    INT64 token;
    IUnknown *handler;
};

struct user_watcher
{
    IUserWatcher IUserWatcher_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UserWatcherStatus status;
    INT64 next_token;
    struct list added_handlers;
    struct list removed_handlers;
    struct list updated_handlers;
    struct list auth_changed_handlers;
    struct list auth_changing_handlers;
    struct list enum_completed_handlers;
    struct list stopped_handlers;
};

static inline struct user_watcher *impl_from_watcher(IUserWatcher *i)
{
    return CONTAINING_RECORD(i, struct user_watcher, IUserWatcher_iface);
}

static void free_watcher_handlers(struct list *head)
{
    struct watcher_handler_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE(e, next, head, struct watcher_handler_entry, entry)
    {
        list_remove(&e->entry);
        if (e->handler) IUnknown_Release(e->handler);
        free(e);
    }
}

static HRESULT watcher_add_handler(struct user_watcher *impl, struct list *head,
        IUnknown *handler, EventRegistrationToken *token)
{
    struct watcher_handler_entry *e;

    if (!handler || !token) return E_INVALIDARG;
    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->handler = handler;
    IUnknown_AddRef(handler);

    AcquireSRWLockExclusive(&impl->lock);
    e->token = ++impl->next_token;
    list_add_tail(head, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);

    token->value = e->token;
    return S_OK;
}

static HRESULT watcher_remove_handler(struct user_watcher *impl, struct list *head,
        EventRegistrationToken token)
{
    struct watcher_handler_entry *e, *next;
    IUnknown *to_release = NULL;

    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY_SAFE(e, next, head, struct watcher_handler_entry, entry)
    {
        if (e->token == token.value)
        {
            list_remove(&e->entry);
            to_release = e->handler;
            free(e);
            break;
        }
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (to_release) IUnknown_Release(to_release);
    return S_OK;
}

static IUnknown **watcher_snapshot_handlers(struct user_watcher *impl, struct list *head, size_t *out_count)
{
    struct watcher_handler_entry *e;
    IUnknown **arr = NULL;
    size_t count = 0, i = 0;

    AcquireSRWLockShared(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, head, struct watcher_handler_entry, entry)
        count++;
    if (count > 0 && (arr = malloc(count * sizeof(*arr))))
    {
        LIST_FOR_EACH_ENTRY(e, head, struct watcher_handler_entry, entry)
        {
            arr[i] = e->handler;
            IUnknown_AddRef(arr[i]);
            i++;
        }
    }
    else
    {
        count = 0;
    }
    ReleaseSRWLockShared(&impl->lock);

    *out_count = count;
    return arr;
}

static HRESULT WINAPI watcher_QI(IUserWatcher *iface, REFIID iid, void **out)
{
    struct user_watcher *impl = impl_from_watcher(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUserWatcher))
    {
        *out = &impl->IUserWatcher_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI watcher_AddRef(IUserWatcher *iface)
{
    return InterlockedIncrement(&impl_from_watcher(iface)->ref);
}

static ULONG WINAPI watcher_Release(IUserWatcher *iface)
{
    struct user_watcher *impl = impl_from_watcher(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        free_watcher_handlers(&impl->added_handlers);
        free_watcher_handlers(&impl->removed_handlers);
        free_watcher_handlers(&impl->updated_handlers);
        free_watcher_handlers(&impl->auth_changed_handlers);
        free_watcher_handlers(&impl->auth_changing_handlers);
        free_watcher_handlers(&impl->enum_completed_handlers);
        free_watcher_handlers(&impl->stopped_handlers);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI watcher_GetIids(IUserWatcher *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IUserWatcher };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI watcher_GetRCN(IUserWatcher *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.System.UserWatcher", name);
}

static HRESULT WINAPI watcher_GetTL(IUserWatcher *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI watcher_get_Status(IUserWatcher *iface, UserWatcherStatus *value)
{
    struct user_watcher *impl = impl_from_watcher(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->status;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI watcher_Start(IUserWatcher *iface)
{
    struct user_watcher *impl = impl_from_watcher(iface);
    IUnknown **added = NULL, **enum_done = NULL;
    size_t added_count = 0, enum_count = 0, i;
    IUser *user = NULL;
    IUserChangedEventArgs *args = NULL;

    TRACE("(%p)\n", iface);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->status != UserWatcherStatus_Created &&
        impl->status != UserWatcherStatus_Stopped &&
        impl->status != UserWatcherStatus_Aborted)
    {
        ReleaseSRWLockExclusive(&impl->lock);
        return E_ILLEGAL_METHOD_CALL;
    }
    impl->status = UserWatcherStatus_Started;
    ReleaseSRWLockExclusive(&impl->lock);

    added = watcher_snapshot_handlers(impl, &impl->added_handlers, &added_count);
    if (added && added_count > 0)
    {
        if (SUCCEEDED(default_user_create(&user)))
        {
            if (SUCCEEDED(user_changed_args_create(user, &args)))
            {
                for (i = 0; i < added_count; i++)
                {
                    ITypedEventHandler_UserWatcher_UserChangedEventArgs *h =
                        (ITypedEventHandler_UserWatcher_UserChangedEventArgs *)added[i];
                    ITypedEventHandler_UserWatcher_UserChangedEventArgs_Invoke(h, iface, args);
                }
                IUserChangedEventArgs_Release(args);
            }
            IUser_Release(user);
        }
    }
    for (i = 0; i < added_count; i++) IUnknown_Release(added[i]);
    free(added);

    AcquireSRWLockExclusive(&impl->lock);
    if (impl->status == UserWatcherStatus_Started)
        impl->status = UserWatcherStatus_EnumerationCompleted;
    ReleaseSRWLockExclusive(&impl->lock);

    enum_done = watcher_snapshot_handlers(impl, &impl->enum_completed_handlers, &enum_count);
    for (i = 0; i < enum_count; i++)
    {
        ITypedEventHandler_UserWatcher_IInspectable *h =
            (ITypedEventHandler_UserWatcher_IInspectable *)enum_done[i];
        ITypedEventHandler_UserWatcher_IInspectable_Invoke(h, iface, NULL);
        IUnknown_Release(enum_done[i]);
    }
    free(enum_done);
    return S_OK;
}

static HRESULT WINAPI watcher_Stop(IUserWatcher *iface)
{
    struct user_watcher *impl = impl_from_watcher(iface);
    IUnknown **stopped = NULL;
    size_t stopped_count = 0, i;
    BOOL fire = FALSE;

    TRACE("(%p)\n", iface);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->status == UserWatcherStatus_Started ||
        impl->status == UserWatcherStatus_EnumerationCompleted)
    {
        impl->status = UserWatcherStatus_Stopped;
        fire = TRUE;
    }
    ReleaseSRWLockExclusive(&impl->lock);

    if (fire)
    {
        stopped = watcher_snapshot_handlers(impl, &impl->stopped_handlers, &stopped_count);
        for (i = 0; i < stopped_count; i++)
        {
            ITypedEventHandler_UserWatcher_IInspectable *h =
                (ITypedEventHandler_UserWatcher_IInspectable *)stopped[i];
            ITypedEventHandler_UserWatcher_IInspectable_Invoke(h, iface, NULL);
            IUnknown_Release(stopped[i]);
        }
        free(stopped);
    }
    return S_OK;
}

static HRESULT WINAPI watcher_add_Added(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *handler, EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->added_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_Added(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->added_handlers, token);
}
static HRESULT WINAPI watcher_add_Removed(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *handler, EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->removed_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_Removed(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->removed_handlers, token);
}
static HRESULT WINAPI watcher_add_Updated(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *handler, EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->updated_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_Updated(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->updated_handlers, token);
}
static HRESULT WINAPI watcher_add_AuthenticationStatusChanged(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_UserChangedEventArgs *handler, EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->auth_changed_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_AuthenticationStatusChanged(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->auth_changed_handlers, token);
}
static HRESULT WINAPI watcher_add_AuthenticationStatusChanging(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_UserAuthenticationStatusChangingEventArgs *handler,
        EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->auth_changing_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_AuthenticationStatusChanging(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->auth_changing_handlers, token);
}
static HRESULT WINAPI watcher_add_EnumerationCompleted(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_IInspectable *handler, EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->enum_completed_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_EnumerationCompleted(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->enum_completed_handlers, token);
}
static HRESULT WINAPI watcher_add_Stopped(IUserWatcher *iface,
        ITypedEventHandler_UserWatcher_IInspectable *handler, EventRegistrationToken *token)
{
    return watcher_add_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->stopped_handlers,
            (IUnknown *)handler, token);
}
static HRESULT WINAPI watcher_remove_Stopped(IUserWatcher *iface, EventRegistrationToken token)
{
    return watcher_remove_handler(impl_from_watcher(iface), &impl_from_watcher(iface)->stopped_handlers, token);
}

static const IUserWatcherVtbl watcher_vtbl =
{
    watcher_QI, watcher_AddRef, watcher_Release,
    watcher_GetIids, watcher_GetRCN, watcher_GetTL,
    watcher_get_Status, watcher_Start, watcher_Stop,
    watcher_add_Added, watcher_remove_Added,
    watcher_add_Removed, watcher_remove_Removed,
    watcher_add_Updated, watcher_remove_Updated,
    watcher_add_AuthenticationStatusChanged, watcher_remove_AuthenticationStatusChanged,
    watcher_add_AuthenticationStatusChanging, watcher_remove_AuthenticationStatusChanging,
    watcher_add_EnumerationCompleted, watcher_remove_EnumerationCompleted,
    watcher_add_Stopped, watcher_remove_Stopped,
};

static HRESULT user_watcher_create(IUserWatcher **out)
{
    struct user_watcher *impl;

    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IUserWatcher_iface.lpVtbl = &watcher_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->status = UserWatcherStatus_Created;
    list_init(&impl->added_handlers);
    list_init(&impl->removed_handlers);
    list_init(&impl->updated_handlers);
    list_init(&impl->auth_changed_handlers);
    list_init(&impl->auth_changing_handlers);
    list_init(&impl->enum_completed_handlers);
    list_init(&impl->stopped_handlers);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IUserWatcher_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *out = &impl->IUserWatcher_iface;
    return S_OK;
}

/* =====================================================================
 * Windows.System.User Factory (IUserStatics & IUserStatics2)
 * ===================================================================== */
struct user_statics_obj
{
    IActivationFactory IActivationFactory_iface;
    IUserStatics IUserStatics_iface;
    IUserStatics2 IUserStatics2_iface;
    IClientSecurity IClientSecurity_iface;
    LONG ref;
};

static inline struct user_statics_obj *impl_from_uf(IActivationFactory *i) { return CONTAINING_RECORD(i, struct user_statics_obj, IActivationFactory_iface); }
static inline struct user_statics_obj *impl_from_us(IUserStatics *i) { return CONTAINING_RECORD(i, struct user_statics_obj, IUserStatics_iface); }
static inline struct user_statics_obj *impl_from_us2(IUserStatics2 *i) { return CONTAINING_RECORD(i, struct user_statics_obj, IUserStatics2_iface); }
static inline struct user_statics_obj *impl_from_cs(IClientSecurity *i) { return CONTAINING_RECORD(i, struct user_statics_obj, IClientSecurity_iface); }

static HRESULT WINAPI user_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct user_statics_obj *impl = impl_from_uf(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUserStatics))
    {
        *out = &impl->IUserStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUserStatics2))
    {
        *out = &impl->IUserStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IClientSecurity))
    {
        *out = &impl->IClientSecurity_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI user_factory_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_uf(i)->ref); }
static ULONG WINAPI user_factory_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_uf(i)->ref); }
static HRESULT WINAPI user_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IUserStatics, IID_IUserStatics2 };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI user_factory_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.System.User", n);
}
static HRESULT WINAPI user_factory_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI user_factory_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl user_factory_vtbl =
{
    user_factory_QI, user_factory_AddRef, user_factory_Release,
    user_factory_GetIids, user_factory_GetRCN, user_factory_GetTL,
    user_factory_ActivateInstance,
};

static HRESULT WINAPI us_QI(IUserStatics *i, REFIID iid, void **out) { return user_factory_QI(&impl_from_us(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI us_AddRef(IUserStatics *i) { return user_factory_AddRef(&impl_from_us(i)->IActivationFactory_iface); }
static ULONG WINAPI us_Release(IUserStatics *i) { return user_factory_Release(&impl_from_us(i)->IActivationFactory_iface); }
static HRESULT WINAPI us_GetIids(IUserStatics *i, ULONG *c, IID **id) { return user_factory_GetIids(&impl_from_us(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI us_GetRCN(IUserStatics *i, HSTRING *n) { return user_factory_GetRCN(&impl_from_us(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI us_GetTL(IUserStatics *i, TrustLevel *l) { return user_factory_GetTL(&impl_from_us(i)->IActivationFactory_iface, l); }

static HRESULT WINAPI us_CreateWatcher(IUserStatics *iface, IUserWatcher **value)
{
    TRACE("(%p, %p)\n", iface, value);
    return user_watcher_create(value);
}

static HRESULT find_users_async_helper(BOOL include_default, IAsyncOperation_IVectorView_User **operation)
{
    IUser *user = NULL;
    IVectorView_User *vec = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    if (include_default)
    {
        hr = default_user_create(&user);
        if (FAILED(hr)) return hr;
    }
    hr = user_vec_view_create(user, &vec);
    if (user) IUser_Release(user);
    if (FAILED(hr)) return hr;

    hr = userlist_async_create(vec, operation);
    IVectorView_User_Release(vec);
    return hr;
}

static HRESULT WINAPI us_FindAllAsync(IUserStatics *iface, IAsyncOperation_IVectorView_User **operation)
{
    TRACE("(%p, %p)\n", iface, operation);
    return find_users_async_helper(TRUE, operation);
}

static HRESULT WINAPI us_FindAllAsyncByType(IUserStatics *iface, UserType type,
        IAsyncOperation_IVectorView_User **operation)
{
    TRACE("(%p, %d, %p)\n", iface, type, operation);
    return find_users_async_helper(type == UserType_LocalUser, operation);
}

static HRESULT WINAPI us_FindAllAsyncByTypeAndStatus(IUserStatics *iface, UserType type,
        UserAuthenticationStatus status, IAsyncOperation_IVectorView_User **operation)
{
    TRACE("(%p, %d, %d, %p)\n", iface, type, status, operation);
    return find_users_async_helper(type == UserType_LocalUser &&
            status == UserAuthenticationStatus_LocallyAuthenticated, operation);
}

static HRESULT WINAPI us_GetFromId(IUserStatics *iface, HSTRING non_roamable_id, IUser **value)
{
    const WCHAR *id_buf;
    WCHAR sid[128];

    TRACE("(%p, %s, %p)\n", iface, debugstr_hstring(non_roamable_id), value);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!non_roamable_id) return E_INVALIDARG;

    id_buf = WindowsGetStringRawBuffer(non_roamable_id, NULL);
    if (!id_buf || !*id_buf) return E_INVALIDARG;

    query_current_user_sid(sid, ARRAY_SIZE(sid));
    if (wcsicmp(id_buf, sid) != 0)
        return E_INVALIDARG;

    return default_user_create(value);
}

static const IUserStaticsVtbl us_vtbl =
{
    us_QI, us_AddRef, us_Release, us_GetIids, us_GetRCN, us_GetTL,
    us_CreateWatcher, us_FindAllAsync, us_FindAllAsyncByType,
    us_FindAllAsyncByTypeAndStatus, us_GetFromId,
};

static HRESULT WINAPI us2_QI(IUserStatics2 *i, REFIID iid, void **out) { return user_factory_QI(&impl_from_us2(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI us2_AddRef(IUserStatics2 *i) { return user_factory_AddRef(&impl_from_us2(i)->IActivationFactory_iface); }
static ULONG WINAPI us2_Release(IUserStatics2 *i) { return user_factory_Release(&impl_from_us2(i)->IActivationFactory_iface); }
static HRESULT WINAPI us2_GetIids(IUserStatics2 *i, ULONG *c, IID **id) { return user_factory_GetIids(&impl_from_us2(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI us2_GetRCN(IUserStatics2 *i, HSTRING *n) { return user_factory_GetRCN(&impl_from_us2(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI us2_GetTL(IUserStatics2 *i, TrustLevel *l) { return user_factory_GetTL(&impl_from_us2(i)->IActivationFactory_iface, l); }
static HRESULT WINAPI us2_GetDefault(IUserStatics2 *iface, IUser **value)
{
    TRACE("(%p, %p)\n", iface, value);
    return default_user_create(value);
}

static const IUserStatics2Vtbl us2_vtbl =
{
    us2_QI, us2_AddRef, us2_Release, us2_GetIids, us2_GetRCN, us2_GetTL,
    us2_GetDefault,
};

static HRESULT WINAPI uf_cs_QI(IClientSecurity *i, REFIID iid, void **out) { return user_factory_QI(&impl_from_cs(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI uf_cs_AddRef(IClientSecurity *i) { return user_factory_AddRef(&impl_from_cs(i)->IActivationFactory_iface); }
static ULONG WINAPI uf_cs_Release(IClientSecurity *i) { return user_factory_Release(&impl_from_cs(i)->IActivationFactory_iface); }

static HRESULT WINAPI uf_cs_QueryBlanket(IClientSecurity *iface, IUnknown *proxy,
        DWORD *authn_svc, DWORD *authz_svc, OLECHAR **server_princ, DWORD *authn_level,
        DWORD *imp_level, void **auth_info, DWORD *capabilities)
{
    TRACE("(%p, %p)\n", iface, proxy);
    if (authn_svc) *authn_svc = RPC_C_AUTHN_WINNT;
    if (authz_svc) *authz_svc = RPC_C_AUTHZ_NONE;
    if (server_princ) *server_princ = NULL;
    if (authn_level) *authn_level = RPC_C_AUTHN_LEVEL_PKT_PRIVACY;
    if (imp_level) *imp_level = RPC_C_IMP_LEVEL_IMPERSONATE;
    if (auth_info) *auth_info = NULL;
    if (capabilities) *capabilities = EOAC_DYNAMIC_CLOAKING;
    return S_OK;
}

static HRESULT WINAPI uf_cs_SetBlanket(IClientSecurity *iface, IUnknown *proxy,
        DWORD authn_svc, DWORD authz_svc, OLECHAR *server_princ, DWORD authn_level,
        DWORD imp_level, void *auth_info, DWORD capabilities)
{
    TRACE("(%p, %p, %lu, %lu, %lu, %lu, %#lx)\n", iface, proxy, authn_svc, authz_svc,
          authn_level, imp_level, capabilities);
    return S_OK;
}

static HRESULT WINAPI uf_cs_CopyProxy(IClientSecurity *iface, IUnknown *proxy, IUnknown **copy)
{
    TRACE("(%p, %p, %p)\n", iface, proxy, copy);
    if (!proxy || !copy) return E_INVALIDARG;
    return IUnknown_QueryInterface(proxy, &IID_IUnknown, (void **)copy);
}

static const IClientSecurityVtbl uf_cs_vtbl =
{
    uf_cs_QI, uf_cs_AddRef, uf_cs_Release,
    uf_cs_QueryBlanket, uf_cs_SetBlanket, uf_cs_CopyProxy,
};

static struct user_statics_obj user_factory =
{
    { &user_factory_vtbl },
    { &us_vtbl },
    { &us2_vtbl },
    { &uf_cs_vtbl },
    1,
};

/* =====================================================================
 * Windows.System.KnownUserProperties (Statics 1 & 2)
 * ===================================================================== */
struct known_user_props_obj
{
    IActivationFactory IActivationFactory_iface;
    IKnownUserPropertiesStatics IStatics_iface;
    IKnownUserPropertiesStatics2 IStatics2_iface;
    LONG ref;
};

static inline struct known_user_props_obj *impl_from_kupf(IActivationFactory *i) { return CONTAINING_RECORD(i, struct known_user_props_obj, IActivationFactory_iface); }
static inline struct known_user_props_obj *impl_from_kups(IKnownUserPropertiesStatics *i) { return CONTAINING_RECORD(i, struct known_user_props_obj, IStatics_iface); }
static inline struct known_user_props_obj *impl_from_kups2(IKnownUserPropertiesStatics2 *i) { return CONTAINING_RECORD(i, struct known_user_props_obj, IStatics2_iface); }

static HRESULT WINAPI kupf_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct known_user_props_obj *impl = impl_from_kupf(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IKnownUserPropertiesStatics))
    {
        *out = &impl->IStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IKnownUserPropertiesStatics2))
    {
        *out = &impl->IStatics2_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI kupf_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_kupf(i)->ref); }
static ULONG WINAPI kupf_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_kupf(i)->ref); }
static HRESULT WINAPI kupf_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IKnownUserPropertiesStatics, IID_IKnownUserPropertiesStatics2 };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI kupf_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.System.KnownUserProperties", n);
}
static HRESULT WINAPI kupf_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI kupf_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}
static const IActivationFactoryVtbl kupf_vtbl =
{
    kupf_QI, kupf_AddRef, kupf_Release, kupf_GetIids, kupf_GetRCN, kupf_GetTL, kupf_ActivateInstance,
};

static HRESULT WINAPI kups_QI(IKnownUserPropertiesStatics *i, REFIID iid, void **out) { return kupf_QI(&impl_from_kups(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI kups_AddRef(IKnownUserPropertiesStatics *i) { return kupf_AddRef(&impl_from_kups(i)->IActivationFactory_iface); }
static ULONG WINAPI kups_Release(IKnownUserPropertiesStatics *i) { return kupf_Release(&impl_from_kups(i)->IActivationFactory_iface); }
static HRESULT WINAPI kups_GetIids(IKnownUserPropertiesStatics *i, ULONG *c, IID **id) { return kupf_GetIids(&impl_from_kups(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI kups_GetRCN(IKnownUserPropertiesStatics *i, HSTRING *n) { return kupf_GetRCN(&impl_from_kups(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI kups_GetTL(IKnownUserPropertiesStatics *i, TrustLevel *l) { return kupf_GetTL(&impl_from_kups(i)->IActivationFactory_iface, l); }

static HRESULT WINAPI kups_get_DisplayName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"DisplayName", v); }
static HRESULT WINAPI kups_get_FirstName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"FirstName", v); }
static HRESULT WINAPI kups_get_LastName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"LastName", v); }
static HRESULT WINAPI kups_get_ProviderName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"ProviderName", v); }
static HRESULT WINAPI kups_get_AccountName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"AccountName", v); }
static HRESULT WINAPI kups_get_GuestHost(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"GuestHost", v); }
static HRESULT WINAPI kups_get_PrincipalName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"PrincipalName", v); }
static HRESULT WINAPI kups_get_DomainName(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"DomainName", v); }
static HRESULT WINAPI kups_get_SessionInitiationProtocolUri(IKnownUserPropertiesStatics *i, HSTRING *v) { return create_hstring_const(L"SessionInitiationProtocolUri", v); }

static const IKnownUserPropertiesStaticsVtbl kups_vtbl =
{
    kups_QI, kups_AddRef, kups_Release, kups_GetIids, kups_GetRCN, kups_GetTL,
    kups_get_DisplayName, kups_get_FirstName, kups_get_LastName,
    kups_get_ProviderName, kups_get_AccountName, kups_get_GuestHost,
    kups_get_PrincipalName, kups_get_DomainName, kups_get_SessionInitiationProtocolUri,
};

static HRESULT WINAPI kups2_QI(IKnownUserPropertiesStatics2 *i, REFIID iid, void **out) { return kupf_QI(&impl_from_kups2(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI kups2_AddRef(IKnownUserPropertiesStatics2 *i) { return kupf_AddRef(&impl_from_kups2(i)->IActivationFactory_iface); }
static ULONG WINAPI kups2_Release(IKnownUserPropertiesStatics2 *i) { return kupf_Release(&impl_from_kups2(i)->IActivationFactory_iface); }
static HRESULT WINAPI kups2_GetIids(IKnownUserPropertiesStatics2 *i, ULONG *c, IID **id) { return kupf_GetIids(&impl_from_kups2(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI kups2_GetRCN(IKnownUserPropertiesStatics2 *i, HSTRING *n) { return kupf_GetRCN(&impl_from_kups2(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI kups2_GetTL(IKnownUserPropertiesStatics2 *i, TrustLevel *l) { return kupf_GetTL(&impl_from_kups2(i)->IActivationFactory_iface, l); }
static HRESULT WINAPI kups2_get_AgeEnforcementRegion(IKnownUserPropertiesStatics2 *i, HSTRING *v) { return create_hstring_const(L"AgeEnforcementRegion", v); }

static const IKnownUserPropertiesStatics2Vtbl kups2_vtbl =
{
    kups2_QI, kups2_AddRef, kups2_Release, kups2_GetIids, kups2_GetRCN, kups2_GetTL,
    kups2_get_AgeEnforcementRegion,
};

static struct known_user_props_obj known_user_props_factory =
{
    { &kupf_vtbl },
    { &kups_vtbl },
    { &kups2_vtbl },
    1,
};

/* =====================================================================
 * Windows.System.UserPicker (IUserPicker + IInitializeWithWindow + Statics)
 * ===================================================================== */
struct user_picker_obj
{
    IUserPicker IUserPicker_iface;
    IInitializeWithWindow_local IInitWindow_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    boolean allow_guest;
    IUser *suggested_user;
    HWND hwnd;
};

static inline struct user_picker_obj *impl_from_picker(IUserPicker *i) { return CONTAINING_RECORD(i, struct user_picker_obj, IUserPicker_iface); }
static inline struct user_picker_obj *impl_from_picker_init(IInitializeWithWindow_local *i) { return CONTAINING_RECORD(i, struct user_picker_obj, IInitWindow_iface); }

static HRESULT WINAPI picker_QI(IUserPicker *iface, REFIID iid, void **out)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IUserPicker))
    {
        *out = &impl->IUserPicker_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IInitializeWithWindow_local))
    {
        *out = &impl->IInitWindow_iface;
        IUnknown_AddRef((IUnknown *)*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI picker_AddRef(IUserPicker *iface)
{
    return InterlockedIncrement(&impl_from_picker(iface)->ref);
}

static ULONG WINAPI picker_Release(IUserPicker *iface)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->suggested_user) IUser_Release(impl->suggested_user);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}

static HRESULT WINAPI picker_GetIids(IUserPicker *iface, ULONG *count, IID **iids)
{
    const IID list[] = { IID_IUserPicker };
    return alloc_iids(list, ARRAY_SIZE(list), count, iids);
}

static HRESULT WINAPI picker_GetRCN(IUserPicker *iface, HSTRING *name)
{
    return create_hstring_const(L"Windows.System.UserPicker", name);
}

static HRESULT WINAPI picker_GetTL(IUserPicker *iface, TrustLevel *level)
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI picker_get_AllowGuestAccounts(IUserPicker *iface, boolean *value)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->allow_guest;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI picker_put_AllowGuestAccounts(IUserPicker *iface, boolean value)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    AcquireSRWLockExclusive(&impl->lock);
    impl->allow_guest = value;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI picker_get_SuggestedSelectedUser(IUserPicker *iface, IUser **value)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    if (!value) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *value = impl->suggested_user;
    if (*value) IUser_AddRef(*value);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI picker_put_SuggestedSelectedUser(IUserPicker *iface, IUser *value)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    IUser *old_user;

    AcquireSRWLockExclusive(&impl->lock);
    old_user = impl->suggested_user;
    impl->suggested_user = value;
    if (value) IUser_AddRef(value);
    ReleaseSRWLockExclusive(&impl->lock);

    if (old_user) IUser_Release(old_user);
    return S_OK;
}

static HRESULT WINAPI picker_PickSingleUserAsync(IUserPicker *iface, IAsyncOperation_User **operation)
{
    struct user_picker_obj *impl = impl_from_picker(iface);
    IUser *selected = NULL;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, operation);
    if (!operation) return E_INVALIDARG;

    AcquireSRWLockShared(&impl->lock);
    if (impl->suggested_user)
    {
        selected = impl->suggested_user;
        IUser_AddRef(selected);
    }
    ReleaseSRWLockShared(&impl->lock);

    if (!selected)
    {
        hr = default_user_create(&selected);
        if (FAILED(hr)) return hr;
    }

    hr = userop_async_create(selected, operation);
    IUser_Release(selected);
    return hr;
}

static const IUserPickerVtbl picker_vtbl =
{
    picker_QI, picker_AddRef, picker_Release, picker_GetIids, picker_GetRCN, picker_GetTL,
    picker_get_AllowGuestAccounts, picker_put_AllowGuestAccounts,
    picker_get_SuggestedSelectedUser, picker_put_SuggestedSelectedUser,
    picker_PickSingleUserAsync,
};

static HRESULT WINAPI picker_init_QI(IInitializeWithWindow_local *i, REFIID iid, void **out)
{
    return picker_QI(&impl_from_picker_init(i)->IUserPicker_iface, iid, out);
}
static ULONG WINAPI picker_init_AddRef(IInitializeWithWindow_local *i)
{
    return picker_AddRef(&impl_from_picker_init(i)->IUserPicker_iface);
}
static ULONG WINAPI picker_init_Release(IInitializeWithWindow_local *i)
{
    return picker_Release(&impl_from_picker_init(i)->IUserPicker_iface);
}
static HRESULT WINAPI picker_init_Initialize(IInitializeWithWindow_local *i, HWND hwnd)
{
    struct user_picker_obj *impl = impl_from_picker_init(i);
    TRACE("(%p, %p)\n", i, hwnd);
    AcquireSRWLockExclusive(&impl->lock);
    impl->hwnd = hwnd;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IInitializeWithWindow_localVtbl picker_init_vtbl =
{
    picker_init_QI, picker_init_AddRef, picker_init_Release, picker_init_Initialize,
};

static HRESULT user_picker_create(IInspectable **out)
{
    struct user_picker_obj *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IUserPicker_iface.lpVtbl = &picker_vtbl;
    impl->IInitWindow_iface.lpVtbl = &picker_init_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IUserPicker_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = (IInspectable *)&impl->IUserPicker_iface;
    return S_OK;
}

struct user_picker_statics_obj
{
    IActivationFactory IActivationFactory_iface;
    IUserPickerStatics IUserPickerStatics_iface;
    LONG ref;
};

static inline struct user_picker_statics_obj *impl_from_upf(IActivationFactory *i) { return CONTAINING_RECORD(i, struct user_picker_statics_obj, IActivationFactory_iface); }
static inline struct user_picker_statics_obj *impl_from_ups(IUserPickerStatics *i) { return CONTAINING_RECORD(i, struct user_picker_statics_obj, IUserPickerStatics_iface); }

static HRESULT WINAPI upf_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct user_picker_statics_obj *impl = impl_from_upf(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IUserPickerStatics))
    {
        *out = &impl->IUserPickerStatics_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    FIXME("iface %p, iid %s not implemented.\n", iface, debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI upf_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_upf(i)->ref); }
static ULONG WINAPI upf_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_upf(i)->ref); }
static HRESULT WINAPI upf_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IUserPickerStatics };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI upf_GetRCN(IActivationFactory *i, HSTRING *n)
{
    return create_hstring_const(L"Windows.System.UserPicker", n);
}
static HRESULT WINAPI upf_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI upf_ActivateInstance(IActivationFactory *i, IInspectable **instance)
{
    TRACE("(%p, %p)\n", i, instance);
    return user_picker_create(instance);
}
static const IActivationFactoryVtbl upf_vtbl =
{
    upf_QI, upf_AddRef, upf_Release, upf_GetIids, upf_GetRCN, upf_GetTL, upf_ActivateInstance,
};

static HRESULT WINAPI ups_QI(IUserPickerStatics *i, REFIID iid, void **out) { return upf_QI(&impl_from_ups(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI ups_AddRef(IUserPickerStatics *i) { return upf_AddRef(&impl_from_ups(i)->IActivationFactory_iface); }
static ULONG WINAPI ups_Release(IUserPickerStatics *i) { return upf_Release(&impl_from_ups(i)->IActivationFactory_iface); }
static HRESULT WINAPI ups_GetIids(IUserPickerStatics *i, ULONG *c, IID **id) { return upf_GetIids(&impl_from_ups(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI ups_GetRCN(IUserPickerStatics *i, HSTRING *n) { return upf_GetRCN(&impl_from_ups(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI ups_GetTL(IUserPickerStatics *i, TrustLevel *l) { return upf_GetTL(&impl_from_ups(i)->IActivationFactory_iface, l); }
static HRESULT WINAPI ups_IsSupported(IUserPickerStatics *iface, boolean *value)
{
    TRACE("(%p, %p)\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = FALSE;
    return S_OK;
}
static const IUserPickerStaticsVtbl ups_vtbl =
{
    ups_QI, ups_AddRef, ups_Release, ups_GetIids, ups_GetRCN, ups_GetTL,
    ups_IsSupported,
};

static struct user_picker_statics_obj user_picker_factory =
{
    { &upf_vtbl },
    { &ups_vtbl },
    1,
};

/* =====================================================================
 * DLL Exports
 * ===================================================================== */
HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *buffer;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer(classid, NULL);
    if (!buffer) return CLASS_E_CLASSNOTAVAILABLE;

    if (!wcscmp(buffer, RuntimeClass_Windows_System_User))
    {
        *factory = &user_factory.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }
    if (!wcscmp(buffer, RuntimeClass_Windows_System_KnownUserProperties))
    {
        *factory = &known_user_props_factory.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }
    if (!wcscmp(buffer, RuntimeClass_Windows_System_UserPicker))
    {
        *factory = &user_picker_factory.IActivationFactory_iface;
        IActivationFactory_AddRef(*factory);
        return S_OK;
    }

    FIXME("Unknown class %s.\n", debugstr_w(buffer));
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **out)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), out);
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    return module_ref ? S_FALSE : S_OK;
}
