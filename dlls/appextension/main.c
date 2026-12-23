/* WinRT Windows.ApplicationModel.AppExtensions Implementation (appextension.dll)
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
#include "activation.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_ApplicationModel
#define WIDL_using_Windows_ApplicationModel_AppExtensions
#define WIDL_using_Windows_Storage
#include "windows.applicationmodel.appextensions.h"

#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(appextension);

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

/* =====================================================================
 * Empty IVectorView<AppExtension*> + IIterable + IIterator
 * ===================================================================== */
struct empty_ext_iter
{
    IIterator_AppExtension IIterator_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_ext_iter *impl_from_iter(IIterator_AppExtension *i)
{
    return CONTAINING_RECORD(i, struct empty_ext_iter, IIterator_iface);
}

static HRESULT WINAPI eiter_QI(IIterator_AppExtension *iface, REFIID iid, void **out)
{
    struct empty_ext_iter *impl = impl_from_iter(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IIterator_AppExtension))
    {
        *out = &impl->IIterator_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI eiter_AddRef(IIterator_AppExtension *i) { return InterlockedIncrement(&impl_from_iter(i)->ref); }
static ULONG WINAPI eiter_Release(IIterator_AppExtension *i)
{
    struct empty_ext_iter *impl = impl_from_iter(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI eiter_GetIids(IIterator_AppExtension *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IIterator_AppExtension };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI eiter_GetRCN(IIterator_AppExtension *i, HSTRING *n)
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IIterator`1<Windows.ApplicationModel.AppExtensions.AppExtension>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, n);
}
static HRESULT WINAPI eiter_GetTL(IIterator_AppExtension *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI eiter_get_Current(IIterator_AppExtension *i, IAppExtension **v) { if (v) *v = NULL; return E_BOUNDS; }
static HRESULT WINAPI eiter_get_HasCurrent(IIterator_AppExtension *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI eiter_MoveNext(IIterator_AppExtension *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI eiter_GetMany(IIterator_AppExtension *i, UINT32 cap, IAppExtension **items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IIterator_AppExtensionVtbl eiter_vtbl =
{
    eiter_QI, eiter_AddRef, eiter_Release, eiter_GetIids, eiter_GetRCN, eiter_GetTL,
    eiter_get_Current, eiter_get_HasCurrent, eiter_MoveNext, eiter_GetMany,
};

struct empty_ext_vec
{
    IVectorView_AppExtension IVectorView_iface;
    IIterable_AppExtension IIterable_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct empty_ext_vec *impl_from_vec(IVectorView_AppExtension *i)
{
    return CONTAINING_RECORD(i, struct empty_ext_vec, IVectorView_iface);
}

static inline struct empty_ext_vec *impl_from_iterable(IIterable_AppExtension *i)
{
    return CONTAINING_RECORD(i, struct empty_ext_vec, IIterable_iface);
}

static HRESULT WINAPI evec_QI(IVectorView_AppExtension *iface, REFIID iid, void **out)
{
    struct empty_ext_vec *impl = impl_from_vec(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVectorView_AppExtension))
    {
        *out = &impl->IVectorView_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_AppExtension))
    {
        *out = &impl->IIterable_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI evec_AddRef(IVectorView_AppExtension *i) { return InterlockedIncrement(&impl_from_vec(i)->ref); }
static ULONG WINAPI evec_Release(IVectorView_AppExtension *i)
{
    struct empty_ext_vec *impl = impl_from_vec(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&module_ref); }
    return ref;
}
static HRESULT WINAPI evec_GetIids(IVectorView_AppExtension *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IVectorView_AppExtension, IID_IIterable_AppExtension };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI evec_GetRCN(IVectorView_AppExtension *i, HSTRING *n)
{
    static const WCHAR s[] = L"Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.AppExtensions.AppExtension>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, n);
}
static HRESULT WINAPI evec_GetTL(IVectorView_AppExtension *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI evec_GetAt(IVectorView_AppExtension *i, UINT32 idx, IAppExtension **out) { if (out) *out = NULL; return E_BOUNDS; }
static HRESULT WINAPI evec_get_Size(IVectorView_AppExtension *i, UINT32 *size) { if (!size) return E_INVALIDARG; *size = 0; return S_OK; }
static HRESULT WINAPI evec_IndexOf(IVectorView_AppExtension *i, IAppExtension *val, UINT32 *idx, boolean *found)
{
    if (!idx || !found) return E_INVALIDARG;
    *idx = 0; *found = FALSE;
    return S_OK;
}
static HRESULT WINAPI evec_GetMany(IVectorView_AppExtension *i, UINT32 start, UINT32 cap, IAppExtension **items, UINT32 *actual)
{
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    return S_OK;
}

static const IVectorView_AppExtensionVtbl evec_vtbl =
{
    evec_QI, evec_AddRef, evec_Release, evec_GetIids, evec_GetRCN, evec_GetTL,
    evec_GetAt, evec_get_Size, evec_IndexOf, evec_GetMany,
};

static HRESULT WINAPI eiter_able_QI(IIterable_AppExtension *i, REFIID iid, void **out)
{
    return evec_QI(&impl_from_iterable(i)->IVectorView_iface, iid, out);
}
static ULONG WINAPI eiter_able_AddRef(IIterable_AppExtension *i) { return evec_AddRef(&impl_from_iterable(i)->IVectorView_iface); }
static ULONG WINAPI eiter_able_Release(IIterable_AppExtension *i) { return evec_Release(&impl_from_iterable(i)->IVectorView_iface); }
static HRESULT WINAPI eiter_able_GetIids(IIterable_AppExtension *i, ULONG *c, IID **id) { return evec_GetIids(&impl_from_iterable(i)->IVectorView_iface, c, id); }
static HRESULT WINAPI eiter_able_GetRCN(IIterable_AppExtension *i, HSTRING *n) { return evec_GetRCN(&impl_from_iterable(i)->IVectorView_iface, n); }
static HRESULT WINAPI eiter_able_GetTL(IIterable_AppExtension *i, TrustLevel *l) { return evec_GetTL(&impl_from_iterable(i)->IVectorView_iface, l); }
static HRESULT WINAPI eiter_able_First(IIterable_AppExtension *i, IIterator_AppExtension **out)
{
    struct empty_ext_iter *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &eiter_vtbl;
    it->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&it->IIterator_iface, &it->ftm);
    InterlockedIncrement(&module_ref);
    *out = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_AppExtensionVtbl eiter_able_vtbl =
{
    eiter_able_QI, eiter_able_AddRef, eiter_able_Release,
    eiter_able_GetIids, eiter_able_GetRCN, eiter_able_GetTL,
    eiter_able_First,
};

static HRESULT empty_ext_vec_create(IVectorView_AppExtension **out)
{
    struct empty_ext_vec *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IVectorView_iface.lpVtbl = &evec_vtbl;
    impl->IIterable_iface.lpVtbl = &eiter_able_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVectorView_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IVectorView_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<IVectorView<AppExtension*>*>
 * ===================================================================== */
struct async_ext_list
{
    IAsyncOperation_IVectorView_AppExtension IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IVectorView_AppExtension *result;
    IAsyncOperationCompletedHandler_IVectorView_AppExtension *handler;
    BOOL handler_set;
};

static inline struct async_ext_list *impl_from_ael(IAsyncOperation_IVectorView_AppExtension *i)
{
    return CONTAINING_RECORD(i, struct async_ext_list, IAsyncOp_iface);
}

static inline struct async_ext_list *impl_from_ael_info(IAsyncInfo *i)
{
    return CONTAINING_RECORD(i, struct async_ext_list, IAsyncInfo_iface);
}

static HRESULT WINAPI ael_QI(IAsyncOperation_IVectorView_AppExtension *iface, REFIID iid, void **out)
{
    struct async_ext_list *impl = impl_from_ael(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_IVectorView_AppExtension))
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
static ULONG WINAPI ael_AddRef(IAsyncOperation_IVectorView_AppExtension *i) { return InterlockedIncrement(&impl_from_ael(i)->ref); }
static ULONG WINAPI ael_Release(IAsyncOperation_IVectorView_AppExtension *i)
{
    struct async_ext_list *impl = impl_from_ael(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->handler) IUnknown_Release((IUnknown *)impl->handler);
        if (impl->result) IVectorView_AppExtension_Release(impl->result);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI ael_GetIids(IAsyncOperation_IVectorView_AppExtension *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAsyncOperation_IVectorView_AppExtension, IID_IAsyncInfo };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ael_GetRCN(IAsyncOperation_IVectorView_AppExtension *i, HSTRING *n)
{
    static const WCHAR s[] = L"Windows.Foundation.IAsyncOperation`1<Windows.Foundation.Collections.IVectorView`1<Windows.ApplicationModel.AppExtensions.AppExtension>>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(s, ARRAY_SIZE(s) - 1, n);
}
static HRESULT WINAPI ael_GetTL(IAsyncOperation_IVectorView_AppExtension *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ael_put_Completed(IAsyncOperation_IVectorView_AppExtension *i,
    IAsyncOperationCompletedHandler_IVectorView_AppExtension *handler)
{
    struct async_ext_list *impl = impl_from_ael(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef((IUnknown *)handler);
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler) handler->lpVtbl->Invoke(handler, i, Completed);
    return S_OK;
}
static HRESULT WINAPI ael_get_Completed(IAsyncOperation_IVectorView_AppExtension *i,
    IAsyncOperationCompletedHandler_IVectorView_AppExtension **handler)
{
    struct async_ext_list *impl = impl_from_ael(i);
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef((IUnknown *)*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI ael_GetResults(IAsyncOperation_IVectorView_AppExtension *i, IVectorView_AppExtension **res)
{
    struct async_ext_list *impl = impl_from_ael(i);
    if (!res) return E_INVALIDARG;
    *res = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->result) { *res = impl->result; IVectorView_AppExtension_AddRef(*res); }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const IAsyncOperation_IVectorView_AppExtensionVtbl ael_vtbl =
{
    ael_QI, ael_AddRef, ael_Release, ael_GetIids, ael_GetRCN, ael_GetTL,
    ael_put_Completed, ael_get_Completed, ael_GetResults,
};

static HRESULT WINAPI aeli_QI(IAsyncInfo *i, REFIID iid, void **out) { return ael_QI(&impl_from_ael_info(i)->IAsyncOp_iface, iid, out); }
static ULONG WINAPI aeli_AddRef(IAsyncInfo *i) { return ael_AddRef(&impl_from_ael_info(i)->IAsyncOp_iface); }
static ULONG WINAPI aeli_Release(IAsyncInfo *i) { return ael_Release(&impl_from_ael_info(i)->IAsyncOp_iface); }
static HRESULT WINAPI aeli_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return ael_GetIids(&impl_from_ael_info(i)->IAsyncOp_iface, c, id); }
static HRESULT WINAPI aeli_GetRCN(IAsyncInfo *i, HSTRING *n) { return ael_GetRCN(&impl_from_ael_info(i)->IAsyncOp_iface, n); }
static HRESULT WINAPI aeli_GetTL(IAsyncInfo *i, TrustLevel *l) { return ael_GetTL(&impl_from_ael_info(i)->IAsyncOp_iface, l); }
static HRESULT WINAPI aeli_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = impl_from_ael_info(i)->id; return S_OK; }
static HRESULT WINAPI aeli_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = Completed; return S_OK; }
static HRESULT WINAPI aeli_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = S_OK; return S_OK; }
static HRESULT WINAPI aeli_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI aeli_Close(IAsyncInfo *i)
{
    struct async_ext_list *impl = impl_from_ael_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler) { IUnknown_Release((IUnknown *)impl->handler); impl->handler = NULL; }
    if (impl->result) { IVectorView_AppExtension_Release(impl->result); impl->result = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl aeli_vtbl =
{
    aeli_QI, aeli_AddRef, aeli_Release, aeli_GetIids, aeli_GetRCN, aeli_GetTL,
    aeli_get_Id, aeli_get_Status, aeli_get_ErrorCode, aeli_Cancel, aeli_Close,
};

static HRESULT async_ext_list_create(IAsyncOperation_IVectorView_AppExtension **out)
{
    struct async_ext_list *impl;
    IVectorView_AppExtension *vec = NULL;
    HRESULT hr;

    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = empty_ext_vec_create(&vec))) return hr;
    if (!(impl = calloc(1, sizeof(*impl)))) { IVectorView_AppExtension_Release(vec); return E_OUTOFMEMORY; }
    impl->IAsyncOp_iface.lpVtbl = &ael_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &aeli_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&next_async_id);
    impl->result = vec;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOp_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IAsyncOp_iface;
    return S_OK;
}

/* =====================================================================
 * Completed IAsyncOperation<boolean>
 * ===================================================================== */
struct async_bool
{
    IAsyncOperation_boolean IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    boolean value;
    IAsyncOperationCompletedHandler_boolean *handler;
    BOOL handler_set;
};

static inline struct async_bool *impl_from_ab(IAsyncOperation_boolean *i)
{
    return CONTAINING_RECORD(i, struct async_bool, IAsyncOp_iface);
}
static inline struct async_bool *impl_from_ab_info(IAsyncInfo *i)
{
    return CONTAINING_RECORD(i, struct async_bool, IAsyncInfo_iface);
}

static HRESULT WINAPI ab_QI(IAsyncOperation_boolean *iface, REFIID iid, void **out)
{
    struct async_bool *impl = impl_from_ab(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_boolean))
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
static ULONG WINAPI ab_AddRef(IAsyncOperation_boolean *i) { return InterlockedIncrement(&impl_from_ab(i)->ref); }
static ULONG WINAPI ab_Release(IAsyncOperation_boolean *i)
{
    struct async_bool *impl = impl_from_ab(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release(impl->handler);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI ab_GetIids(IAsyncOperation_boolean *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI ab_GetRCN(IAsyncOperation_boolean *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.IAsyncOperation`1<Boolean>", 45, n);
}
static HRESULT WINAPI ab_GetTL(IAsyncOperation_boolean *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI ab_put_Completed(IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean *handler)
{
    struct async_bool *impl = impl_from_ab(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncOperationCompletedHandler_boolean_AddRef(handler);
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler) IAsyncOperationCompletedHandler_boolean_Invoke(handler, i, Completed);
    return S_OK;
}
static HRESULT WINAPI ab_get_Completed(IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean **handler)
{
    struct async_bool *impl = impl_from_ab(i);
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_boolean_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI ab_GetResults(IAsyncOperation_boolean *i, boolean *res)
{
    if (!res) return E_INVALIDARG;
    *res = impl_from_ab(i)->value;
    return S_OK;
}

static const IAsyncOperation_booleanVtbl ab_vtbl =
{
    ab_QI, ab_AddRef, ab_Release, ab_GetIids, ab_GetRCN, ab_GetTL,
    ab_put_Completed, ab_get_Completed, ab_GetResults,
};

static HRESULT WINAPI abi_QI(IAsyncInfo *i, REFIID iid, void **out) { return ab_QI(&impl_from_ab_info(i)->IAsyncOp_iface, iid, out); }
static ULONG WINAPI abi_AddRef(IAsyncInfo *i) { return ab_AddRef(&impl_from_ab_info(i)->IAsyncOp_iface); }
static ULONG WINAPI abi_Release(IAsyncInfo *i) { return ab_Release(&impl_from_ab_info(i)->IAsyncOp_iface); }
static HRESULT WINAPI abi_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return ab_GetIids(&impl_from_ab_info(i)->IAsyncOp_iface, c, id); }
static HRESULT WINAPI abi_GetRCN(IAsyncInfo *i, HSTRING *n) { return ab_GetRCN(&impl_from_ab_info(i)->IAsyncOp_iface, n); }
static HRESULT WINAPI abi_GetTL(IAsyncInfo *i, TrustLevel *l) { return ab_GetTL(&impl_from_ab_info(i)->IAsyncOp_iface, l); }
static HRESULT WINAPI abi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = impl_from_ab_info(i)->id; return S_OK; }
static HRESULT WINAPI abi_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = Completed; return S_OK; }
static HRESULT WINAPI abi_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = S_OK; return S_OK; }
static HRESULT WINAPI abi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI abi_Close(IAsyncInfo *i)
{
    struct async_bool *impl = impl_from_ab_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler) { IAsyncOperationCompletedHandler_boolean_Release(impl->handler); impl->handler = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl abi_vtbl =
{
    abi_QI, abi_AddRef, abi_Release, abi_GetIids, abi_GetRCN, abi_GetTL,
    abi_get_Id, abi_get_Status, abi_get_ErrorCode, abi_Cancel, abi_Close,
};

static HRESULT async_bool_create(boolean val, IAsyncOperation_boolean **out)
{
    struct async_bool *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncOp_iface.lpVtbl = &ab_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &abi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&next_async_id);
    impl->value = val;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOp_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);
    *out = &impl->IAsyncOp_iface;
    return S_OK;
}

/* =====================================================================
 * AppExtensionCatalog
 * ===================================================================== */
struct ext_event_entry
{
    struct list entry;
    INT64 token;
    IUnknown *handler;
};

struct app_ext_catalog
{
    IAppExtensionCatalog IAppExtensionCatalog_iface;
    IAppExtensionCatalog2 IAppExtensionCatalog2_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    HSTRING name;
    LONG64 next_token;
    struct list installed_handlers;
    struct list updating_handlers;
    struct list updated_handlers;
    struct list uninstalling_handlers;
    struct list status_changed_handlers;
};

static inline struct app_ext_catalog *impl_from_cat(IAppExtensionCatalog *i)
{
    return CONTAINING_RECORD(i, struct app_ext_catalog, IAppExtensionCatalog_iface);
}

static inline struct app_ext_catalog *impl_from_cat2(IAppExtensionCatalog2 *i)
{
    return CONTAINING_RECORD(i, struct app_ext_catalog, IAppExtensionCatalog2_iface);
}

static HRESULT ext_event_add(struct app_ext_catalog *impl, struct list *head, IUnknown *handler,
                             EventRegistrationToken *token)
{
    struct ext_event_entry *e;
    if (!token) return E_INVALIDARG;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token = InterlockedIncrement64(&impl->next_token);
    e->handler = handler;
    IUnknown_AddRef(handler);
    AcquireSRWLockExclusive(&impl->lock);
    list_add_tail(head, &e->entry);
    ReleaseSRWLockExclusive(&impl->lock);
    token->value = e->token;
    return S_OK;
}

static HRESULT ext_event_remove(struct app_ext_catalog *impl, struct list *head, EventRegistrationToken token)
{
    struct ext_event_entry *e, *found = NULL;
    AcquireSRWLockExclusive(&impl->lock);
    LIST_FOR_EACH_ENTRY(e, head, struct ext_event_entry, entry)
    {
        if (e->token == token.value) { list_remove(&e->entry); found = e; break; }
    }
    ReleaseSRWLockExclusive(&impl->lock);
    if (found) { if (found->handler) IUnknown_Release(found->handler); free(found); }
    return S_OK;
}

static void ext_event_free_list(struct list *head)
{
    struct ext_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE(e, next, head, struct ext_event_entry, entry)
    {
        list_remove(&e->entry);
        if (e->handler) IUnknown_Release(e->handler);
        free(e);
    }
}

static HRESULT WINAPI cat_QI(IAppExtensionCatalog *iface, REFIID iid, void **out)
{
    struct app_ext_catalog *impl = impl_from_cat(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAppExtensionCatalog))
    {
        *out = &impl->IAppExtensionCatalog_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppExtensionCatalog2))
    {
        *out = &impl->IAppExtensionCatalog2_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI cat_AddRef(IAppExtensionCatalog *i) { return InterlockedIncrement(&impl_from_cat(i)->ref); }
static ULONG WINAPI cat_Release(IAppExtensionCatalog *i)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        ext_event_free_list(&impl->installed_handlers);
        ext_event_free_list(&impl->updating_handlers);
        ext_event_free_list(&impl->updated_handlers);
        ext_event_free_list(&impl->uninstalling_handlers);
        ext_event_free_list(&impl->status_changed_handlers);
        WindowsDeleteString(impl->name);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&module_ref);
    }
    return ref;
}
static HRESULT WINAPI cat_GetIids(IAppExtensionCatalog *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAppExtensionCatalog, IID_IAppExtensionCatalog2 };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI cat_GetRCN(IAppExtensionCatalog *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppExtensions_AppExtensionCatalog,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppExtensions_AppExtensionCatalog), n);
}
static HRESULT WINAPI cat_GetTL(IAppExtensionCatalog *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = PartialTrust; return S_OK; }

static HRESULT WINAPI cat_FindAllAsync(IAppExtensionCatalog *i, IAsyncOperation_IVectorView_AppExtension **op)
{
    TRACE("iface %p, name %s, op %p.\n", i, debugstr_hstring(impl_from_cat(i)->name), op);
    return async_ext_list_create(op);
}
static HRESULT WINAPI cat_RequestRemovePackageAsync(IAppExtensionCatalog *i, HSTRING pkg_full_name,
                                                    IAsyncOperation_boolean **op)
{
    TRACE("iface %p, pkg %s, op %p.\n", i, debugstr_hstring(pkg_full_name), op);
    return async_bool_create(FALSE, op);
}
static HRESULT WINAPI cat_add_PackageInstalled(IAppExtensionCatalog *i,
    ITypedEventHandler_AppExtensionCatalog_AppExtensionPackageInstalledEventArgs *h, EventRegistrationToken *t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_add(impl, &impl->installed_handlers, (IUnknown *)h, t);
}
static HRESULT WINAPI cat_remove_PackageInstalled(IAppExtensionCatalog *i, EventRegistrationToken t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_remove(impl, &impl->installed_handlers, t);
}
static HRESULT WINAPI cat_add_PackageUpdating(IAppExtensionCatalog *i,
    ITypedEventHandler_AppExtensionCatalog_AppExtensionPackageUpdatingEventArgs *h, EventRegistrationToken *t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_add(impl, &impl->updating_handlers, (IUnknown *)h, t);
}
static HRESULT WINAPI cat_remove_PackageUpdating(IAppExtensionCatalog *i, EventRegistrationToken t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_remove(impl, &impl->updating_handlers, t);
}
static HRESULT WINAPI cat_add_PackageUpdated(IAppExtensionCatalog *i,
    ITypedEventHandler_AppExtensionCatalog_AppExtensionPackageUpdatedEventArgs *h, EventRegistrationToken *t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_add(impl, &impl->updated_handlers, (IUnknown *)h, t);
}
static HRESULT WINAPI cat_remove_PackageUpdated(IAppExtensionCatalog *i, EventRegistrationToken t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_remove(impl, &impl->updated_handlers, t);
}
static HRESULT WINAPI cat_add_PackageUninstalling(IAppExtensionCatalog *i,
    ITypedEventHandler_AppExtensionCatalog_AppExtensionPackageUninstallingEventArgs *h, EventRegistrationToken *t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_add(impl, &impl->uninstalling_handlers, (IUnknown *)h, t);
}
static HRESULT WINAPI cat_remove_PackageUninstalling(IAppExtensionCatalog *i, EventRegistrationToken t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_remove(impl, &impl->uninstalling_handlers, t);
}
static HRESULT WINAPI cat_add_PackageStatusChanged(IAppExtensionCatalog *i,
    ITypedEventHandler_AppExtensionCatalog_AppExtensionPackageStatusChangedEventArgs *h, EventRegistrationToken *t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_add(impl, &impl->status_changed_handlers, (IUnknown *)h, t);
}
static HRESULT WINAPI cat_remove_PackageStatusChanged(IAppExtensionCatalog *i, EventRegistrationToken t)
{
    struct app_ext_catalog *impl = impl_from_cat(i);
    return ext_event_remove(impl, &impl->status_changed_handlers, t);
}

static const IAppExtensionCatalogVtbl cat_vtbl =
{
    cat_QI, cat_AddRef, cat_Release, cat_GetIids, cat_GetRCN, cat_GetTL,
    cat_FindAllAsync, cat_RequestRemovePackageAsync,
    cat_add_PackageInstalled, cat_remove_PackageInstalled,
    cat_add_PackageUpdating, cat_remove_PackageUpdating,
    cat_add_PackageUpdated, cat_remove_PackageUpdated,
    cat_add_PackageUninstalling, cat_remove_PackageUninstalling,
    cat_add_PackageStatusChanged, cat_remove_PackageStatusChanged,
};

static HRESULT WINAPI cat2_QI(IAppExtensionCatalog2 *i, REFIID iid, void **out) { return cat_QI(&impl_from_cat2(i)->IAppExtensionCatalog_iface, iid, out); }
static ULONG WINAPI cat2_AddRef(IAppExtensionCatalog2 *i) { return cat_AddRef(&impl_from_cat2(i)->IAppExtensionCatalog_iface); }
static ULONG WINAPI cat2_Release(IAppExtensionCatalog2 *i) { return cat_Release(&impl_from_cat2(i)->IAppExtensionCatalog_iface); }
static HRESULT WINAPI cat2_GetIids(IAppExtensionCatalog2 *i, ULONG *c, IID **id) { return cat_GetIids(&impl_from_cat2(i)->IAppExtensionCatalog_iface, c, id); }
static HRESULT WINAPI cat2_GetRCN(IAppExtensionCatalog2 *i, HSTRING *n) { return cat_GetRCN(&impl_from_cat2(i)->IAppExtensionCatalog_iface, n); }
static HRESULT WINAPI cat2_GetTL(IAppExtensionCatalog2 *i, TrustLevel *l) { return cat_GetTL(&impl_from_cat2(i)->IAppExtensionCatalog_iface, l); }
static HRESULT WINAPI cat2_FindAll(IAppExtensionCatalog2 *i, IVectorView_AppExtension **result)
{
    return empty_ext_vec_create(result);
}

static const IAppExtensionCatalog2Vtbl cat2_vtbl =
{
    cat2_QI, cat2_AddRef, cat2_Release, cat2_GetIids, cat2_GetRCN, cat2_GetTL,
    cat2_FindAll,
};

/* =====================================================================
 * AppExtensionCatalog Statics & Factory
 * ===================================================================== */
struct app_ext_catalog_statics
{
    IActivationFactory IActivationFactory_iface;
    IAppExtensionCatalogStatics IAppExtensionCatalogStatics_iface;
    LONG ref;
};

static inline struct app_ext_catalog_statics *impl_from_fac(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct app_ext_catalog_statics, IActivationFactory_iface);
}

static inline struct app_ext_catalog_statics *impl_from_statics(IAppExtensionCatalogStatics *i)
{
    return CONTAINING_RECORD(i, struct app_ext_catalog_statics, IAppExtensionCatalogStatics_iface);
}

static HRESULT WINAPI fac_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct app_ext_catalog_statics *impl = impl_from_fac(iface);
    if (!out) return E_POINTER;
    if (is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAppExtensionCatalogStatics))
    {
        *out = &impl->IAppExtensionCatalogStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI fac_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_fac(i)->ref); }
static ULONG WINAPI fac_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_fac(i)->ref); }
static HRESULT WINAPI fac_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IAppExtensionCatalogStatics };
    return alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI fac_GetRCN(IActivationFactory *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_AppExtensions_AppExtensionCatalog,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_AppExtensions_AppExtensionCatalog), n);
}
static HRESULT WINAPI fac_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = PartialTrust; return S_OK; }
static HRESULT WINAPI fac_ActivateInstance(IActivationFactory *i, IInspectable **inst) { if (inst) *inst = NULL; return E_NOTIMPL; }

static const IActivationFactoryVtbl fac_vtbl =
{
    fac_QI, fac_AddRef, fac_Release, fac_GetIids, fac_GetRCN, fac_GetTL, fac_ActivateInstance,
};

static HRESULT WINAPI statics_QI(IAppExtensionCatalogStatics *i, REFIID iid, void **out) { return fac_QI(&impl_from_statics(i)->IActivationFactory_iface, iid, out); }
static ULONG WINAPI statics_AddRef(IAppExtensionCatalogStatics *i) { return fac_AddRef(&impl_from_statics(i)->IActivationFactory_iface); }
static ULONG WINAPI statics_Release(IAppExtensionCatalogStatics *i) { return fac_Release(&impl_from_statics(i)->IActivationFactory_iface); }
static HRESULT WINAPI statics_GetIids(IAppExtensionCatalogStatics *i, ULONG *c, IID **id) { return fac_GetIids(&impl_from_statics(i)->IActivationFactory_iface, c, id); }
static HRESULT WINAPI statics_GetRCN(IAppExtensionCatalogStatics *i, HSTRING *n) { return fac_GetRCN(&impl_from_statics(i)->IActivationFactory_iface, n); }
static HRESULT WINAPI statics_GetTL(IAppExtensionCatalogStatics *i, TrustLevel *l) { return fac_GetTL(&impl_from_statics(i)->IActivationFactory_iface, l); }
static HRESULT WINAPI statics_Open(IAppExtensionCatalogStatics *i, HSTRING name, IAppExtensionCatalog **value)
{
    struct app_ext_catalog *impl;
    HRESULT hr;

    TRACE("iface %p, name %s, value %p.\n", i, debugstr_hstring(name), value);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!name || WindowsIsStringEmpty(name)) return E_INVALIDARG;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAppExtensionCatalog_iface.lpVtbl = &cat_vtbl;
    impl->IAppExtensionCatalog2_iface.lpVtbl = &cat2_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    list_init(&impl->installed_handlers);
    list_init(&impl->updating_handlers);
    list_init(&impl->updated_handlers);
    list_init(&impl->uninstalling_handlers);
    list_init(&impl->status_changed_handlers);
    if (FAILED(hr = WindowsDuplicateString(name, &impl->name)))
    {
        free(impl);
        return hr;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAppExtensionCatalog_iface, &impl->ftm);
    InterlockedIncrement(&module_ref);

    *value = &impl->IAppExtensionCatalog_iface;
    return S_OK;
}

static const IAppExtensionCatalogStaticsVtbl statics_vtbl =
{
    statics_QI, statics_AddRef, statics_Release, statics_GetIids, statics_GetRCN, statics_GetTL,
    statics_Open,
};

static struct app_ext_catalog_statics catalog_statics =
{
    { &fac_vtbl },
    { &statics_vtbl },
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
    if (!wcscmp(buffer, RuntimeClass_Windows_ApplicationModel_AppExtensions_AppExtensionCatalog))
        return IActivationFactory_QueryInterface(&catalog_statics.IActivationFactory_iface,
                                                 &IID_IActivationFactory, (void **)factory);

    return CLASS_E_CLASSNOTAVAILABLE;
}
