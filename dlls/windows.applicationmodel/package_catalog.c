/* WinRT Windows.ApplicationModel.PackageCatalog Implementation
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
#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

static LONG catalog_async_id = 1000;

/* =====================================================================
 * Event listener helpers
 * ===================================================================== */
struct catalog_event_entry
{
    struct list entry;
    INT64 token;
    IUnknown *handler;
};

static HRESULT catalog_event_add(SRWLOCK *lock, struct list *head, LONG64 *next_token,
                                 IUnknown *handler, EventRegistrationToken *token)
{
    struct catalog_event_entry *e;

    if (!token) return E_INVALIDARG;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    if (!(e = calloc(1, sizeof(*e)))) return E_OUTOFMEMORY;
    e->token = InterlockedIncrement64(next_token);
    e->handler = handler;
    IUnknown_AddRef(handler);

    AcquireSRWLockExclusive(lock);
    list_add_tail(head, &e->entry);
    ReleaseSRWLockExclusive(lock);

    token->value = e->token;
    return S_OK;
}

static HRESULT catalog_event_remove(SRWLOCK *lock, struct list *head, EventRegistrationToken token)
{
    struct catalog_event_entry *e, *found = NULL;

    AcquireSRWLockExclusive(lock);
    LIST_FOR_EACH_ENTRY(e, head, struct catalog_event_entry, entry)
    {
        if (e->token == token.value)
        {
            list_remove(&e->entry);
            found = e;
            break;
        }
    }
    ReleaseSRWLockExclusive(lock);

    if (found)
    {
        if (found->handler) IUnknown_Release(found->handler);
        free(found);
    }
    return S_OK;
}

static void catalog_event_free_list(struct list *head)
{
    struct catalog_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE(e, next, head, struct catalog_event_entry, entry)
    {
        list_remove(&e->entry);
        if (e->handler) IUnknown_Release(e->handler);
        free(e);
    }
}

/* =====================================================================
 * PackageCatalogAddOptionalPackageResult
 * ===================================================================== */
struct add_optional_result
{
    IPackageCatalogAddOptionalPackageResult IPackageCatalogAddOptionalPackageResult_iface;
    IUnknown *ftm;
    LONG ref;
    IPackage *package;
    HRESULT extended_error;
};

static inline struct add_optional_result *impl_from_add_optional(IPackageCatalogAddOptionalPackageResult *i)
{
    return CONTAINING_RECORD(i, struct add_optional_result, IPackageCatalogAddOptionalPackageResult_iface);
}

static HRESULT WINAPI add_opt_QI(IPackageCatalogAddOptionalPackageResult *iface, REFIID iid, void **out)
{
    struct add_optional_result *impl = impl_from_add_optional(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageCatalogAddOptionalPackageResult))
    {
        *out = &impl->IPackageCatalogAddOptionalPackageResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI add_opt_AddRef(IPackageCatalogAddOptionalPackageResult *i)
{
    return InterlockedIncrement(&impl_from_add_optional(i)->ref);
}

static ULONG WINAPI add_opt_Release(IPackageCatalogAddOptionalPackageResult *i)
{
    struct add_optional_result *impl = impl_from_add_optional(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->package) IPackage_Release(impl->package);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI add_opt_GetIids(IPackageCatalogAddOptionalPackageResult *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageCatalogAddOptionalPackageResult };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI add_opt_GetRCN(IPackageCatalogAddOptionalPackageResult *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageCatalogAddOptionalPackageResult,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageCatalogAddOptionalPackageResult), n);
}

static HRESULT WINAPI add_opt_GetTL(IPackageCatalogAddOptionalPackageResult *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI add_opt_get_Package(IPackageCatalogAddOptionalPackageResult *i, IPackage **v)
{
    struct add_optional_result *impl = impl_from_add_optional(i);
    if (!v) return E_INVALIDARG;
    *v = impl->package;
    if (*v) IPackage_AddRef(*v);
    return S_OK;
}

static HRESULT WINAPI add_opt_get_ExtendedError(IPackageCatalogAddOptionalPackageResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_add_optional(i)->extended_error;
    return S_OK;
}

static const IPackageCatalogAddOptionalPackageResultVtbl add_opt_vtbl =
{
    add_opt_QI, add_opt_AddRef, add_opt_Release, add_opt_GetIids, add_opt_GetRCN, add_opt_GetTL,
    add_opt_get_Package, add_opt_get_ExtendedError,
};

static HRESULT add_optional_result_create(IPackage *pkg, HRESULT ext_err,
                                          IPackageCatalogAddOptionalPackageResult **out)
{
    struct add_optional_result *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageCatalogAddOptionalPackageResult_iface.lpVtbl = &add_opt_vtbl;
    impl->ref = 1;
    impl->package = pkg;
    if (pkg) IPackage_AddRef(pkg);
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageCatalogAddOptionalPackageResult_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageCatalogAddOptionalPackageResult_iface;
    return S_OK;
}

/* =====================================================================
 * PackageCatalogRemoveOptionalPackagesResult
 * ===================================================================== */
struct remove_optional_result
{
    IPackageCatalogRemoveOptionalPackagesResult IPackageCatalogRemoveOptionalPackagesResult_iface;
    IUnknown *ftm;
    LONG ref;
    HRESULT extended_error;
};

static inline struct remove_optional_result *impl_from_rem_opt(IPackageCatalogRemoveOptionalPackagesResult *i)
{
    return CONTAINING_RECORD(i, struct remove_optional_result, IPackageCatalogRemoveOptionalPackagesResult_iface);
}

static HRESULT WINAPI rem_opt_QI(IPackageCatalogRemoveOptionalPackagesResult *iface, REFIID iid, void **out)
{
    struct remove_optional_result *impl = impl_from_rem_opt(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageCatalogRemoveOptionalPackagesResult))
    {
        *out = &impl->IPackageCatalogRemoveOptionalPackagesResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rem_opt_AddRef(IPackageCatalogRemoveOptionalPackagesResult *i)
{
    return InterlockedIncrement(&impl_from_rem_opt(i)->ref);
}

static ULONG WINAPI rem_opt_Release(IPackageCatalogRemoveOptionalPackagesResult *i)
{
    struct remove_optional_result *impl = impl_from_rem_opt(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rem_opt_GetIids(IPackageCatalogRemoveOptionalPackagesResult *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageCatalogRemoveOptionalPackagesResult };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI rem_opt_GetRCN(IPackageCatalogRemoveOptionalPackagesResult *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageCatalogRemoveOptionalPackagesResult,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageCatalogRemoveOptionalPackagesResult), n);
}

static HRESULT WINAPI rem_opt_GetTL(IPackageCatalogRemoveOptionalPackagesResult *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rem_opt_get_PackagesRemoved(IPackageCatalogRemoveOptionalPackagesResult *i, IVectorView_Package **v)
{
    if (!v) return E_INVALIDARG;
    return appmodel_vec_create(&IID_IVectorView_Package, &IID_IIterable_Package, &IID_IIterator_Package,
                               NULL, 0, (void **)v);
}

static HRESULT WINAPI rem_opt_get_ExtendedError(IPackageCatalogRemoveOptionalPackagesResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_rem_opt(i)->extended_error;
    return S_OK;
}

static const IPackageCatalogRemoveOptionalPackagesResultVtbl rem_opt_vtbl =
{
    rem_opt_QI, rem_opt_AddRef, rem_opt_Release, rem_opt_GetIids, rem_opt_GetRCN, rem_opt_GetTL,
    rem_opt_get_PackagesRemoved, rem_opt_get_ExtendedError,
};

static HRESULT remove_optional_result_create(HRESULT ext_err,
                                             IPackageCatalogRemoveOptionalPackagesResult **out)
{
    struct remove_optional_result *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageCatalogRemoveOptionalPackagesResult_iface.lpVtbl = &rem_opt_vtbl;
    impl->ref = 1;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageCatalogRemoveOptionalPackagesResult_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageCatalogRemoveOptionalPackagesResult_iface;
    return S_OK;
}

/* =====================================================================
 * PackageCatalogAddResourcePackageResult
 * ===================================================================== */
struct add_resource_result
{
    IPackageCatalogAddResourcePackageResult IPackageCatalogAddResourcePackageResult_iface;
    IUnknown *ftm;
    LONG ref;
    IPackage *package;
    boolean is_complete;
    HRESULT extended_error;
};

static inline struct add_resource_result *impl_from_add_res(IPackageCatalogAddResourcePackageResult *i)
{
    return CONTAINING_RECORD(i, struct add_resource_result, IPackageCatalogAddResourcePackageResult_iface);
}

static HRESULT WINAPI add_res_QI(IPackageCatalogAddResourcePackageResult *iface, REFIID iid, void **out)
{
    struct add_resource_result *impl = impl_from_add_res(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageCatalogAddResourcePackageResult))
    {
        *out = &impl->IPackageCatalogAddResourcePackageResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI add_res_AddRef(IPackageCatalogAddResourcePackageResult *i)
{
    return InterlockedIncrement(&impl_from_add_res(i)->ref);
}

static ULONG WINAPI add_res_Release(IPackageCatalogAddResourcePackageResult *i)
{
    struct add_resource_result *impl = impl_from_add_res(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->package) IPackage_Release(impl->package);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI add_res_GetIids(IPackageCatalogAddResourcePackageResult *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageCatalogAddResourcePackageResult };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI add_res_GetRCN(IPackageCatalogAddResourcePackageResult *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageCatalogAddResourcePackageResult,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageCatalogAddResourcePackageResult), n);
}

static HRESULT WINAPI add_res_GetTL(IPackageCatalogAddResourcePackageResult *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI add_res_get_Package(IPackageCatalogAddResourcePackageResult *i, IPackage **v)
{
    struct add_resource_result *impl = impl_from_add_res(i);
    if (!v) return E_INVALIDARG;
    *v = impl->package;
    if (*v) IPackage_AddRef(*v);
    return S_OK;
}

static HRESULT WINAPI add_res_get_IsComplete(IPackageCatalogAddResourcePackageResult *i, boolean *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_add_res(i)->is_complete;
    return S_OK;
}

static HRESULT WINAPI add_res_get_ExtendedError(IPackageCatalogAddResourcePackageResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_add_res(i)->extended_error;
    return S_OK;
}

static const IPackageCatalogAddResourcePackageResultVtbl add_res_vtbl =
{
    add_res_QI, add_res_AddRef, add_res_Release, add_res_GetIids, add_res_GetRCN, add_res_GetTL,
    add_res_get_Package, add_res_get_IsComplete, add_res_get_ExtendedError,
};

static HRESULT add_resource_result_create(IPackage *pkg, boolean is_complete, HRESULT ext_err,
                                          IPackageCatalogAddResourcePackageResult **out)
{
    struct add_resource_result *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageCatalogAddResourcePackageResult_iface.lpVtbl = &add_res_vtbl;
    impl->ref = 1;
    impl->package = pkg;
    if (pkg) IPackage_AddRef(pkg);
    impl->is_complete = is_complete;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageCatalogAddResourcePackageResult_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageCatalogAddResourcePackageResult_iface;
    return S_OK;
}

/* Completed IAsyncOperationWithProgress<PackageCatalogAddResourcePackageResult*, PackageInstallProgress> */
struct add_resource_async
{
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress IAsyncOp_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IPackageCatalogAddResourcePackageResult *result;
    IAsyncOperationProgressHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress *progress_handler;
    IAsyncOperationWithProgressCompletedHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress *completed_handler;
    BOOL completed_set;
};

static inline struct add_resource_async *impl_from_ara(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i)
{
    return CONTAINING_RECORD(i, struct add_resource_async, IAsyncOp_iface);
}

static HRESULT WINAPI ara_QI(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *iface,
    REFIID iid, void **out)
{
    struct add_resource_async *impl = impl_from_ara(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) ||
        IsEqualGUID(iid, &IID_IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress))
    {
        *out = &impl->IAsyncOp_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ara_AddRef(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i)
{
    return InterlockedIncrement(&impl_from_ara(i)->ref);
}

static ULONG WINAPI ara_Release(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i)
{
    struct add_resource_async *impl = impl_from_ara(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->progress_handler)
            IUnknown_Release((IUnknown *)impl->progress_handler);
        if (impl->completed_handler)
            IUnknown_Release((IUnknown *)impl->completed_handler);
        if (impl->result)
            IPackageCatalogAddResourcePackageResult_Release(impl->result);
        if (impl->ftm)
            IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI ara_GetIids(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    ULONG *c, IID **id)
{
    const IID list[] =
    {
        IID_IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress,
        IID_IAsyncInfo,
    };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI ara_GetRCN(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    HSTRING *n)
{
    static const WCHAR name[] = L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.ApplicationModel.PackageCatalogAddResourcePackageResult, Windows.ApplicationModel.PackageInstallProgress>";
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(name, ARRAY_SIZE(name) - 1, n);
}

static HRESULT WINAPI ara_GetTL(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ara_put_Progress(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    IAsyncOperationProgressHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress *handler)
{
    struct add_resource_async *impl = impl_from_ara(i);
    IAsyncOperationProgressHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress *old;
    AcquireSRWLockExclusive(&impl->lock);
    old = impl->progress_handler;
    impl->progress_handler = handler;
    if (handler) IUnknown_AddRef((IUnknown *)handler);
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IUnknown_Release((IUnknown *)old);
    return S_OK;
}

static HRESULT WINAPI ara_get_Progress(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    IAsyncOperationProgressHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress **handler)
{
    struct add_resource_async *impl = impl_from_ara(i);
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->progress_handler;
    if (*handler) IUnknown_AddRef((IUnknown *)*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI ara_put_Completed(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    IAsyncOperationWithProgressCompletedHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress *handler)
{
    struct add_resource_async *impl = impl_from_ara(i);
    AsyncStatus st;
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->completed_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->completed_set = TRUE;
    impl->completed_handler = handler;
    if (handler) IUnknown_AddRef((IUnknown *)handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler)
        handler->lpVtbl->Invoke(handler, i, st);
    return S_OK;
}

static HRESULT WINAPI ara_get_Completed(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    IAsyncOperationWithProgressCompletedHandler_PackageCatalogAddResourcePackageResult_PackageInstallProgress **handler)
{
    struct add_resource_async *impl = impl_from_ara(i);
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->completed_handler;
    if (*handler) IUnknown_AddRef((IUnknown *)*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI ara_GetResults(
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress *i,
    IPackageCatalogAddResourcePackageResult **res)
{
    struct add_resource_async *impl = impl_from_ara(i);
    HRESULT hr;
    if (!res) return E_INVALIDARG;
    *res = NULL;
    AcquireSRWLockShared(&impl->lock);
    hr = impl->error_code;
    if (SUCCEEDED(hr) && impl->result)
    {
        *res = impl->result;
        IPackageCatalogAddResourcePackageResult_AddRef(*res);
    }
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgressVtbl ara_vtbl =
{
    ara_QI, ara_AddRef, ara_Release, ara_GetIids, ara_GetRCN, ara_GetTL,
    ara_put_Progress, ara_get_Progress, ara_put_Completed, ara_get_Completed, ara_GetResults,
};

DEFINE_IINSPECTABLE(arai, IAsyncInfo, struct add_resource_async, IAsyncOp_iface)
static HRESULT WINAPI arai_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = impl_from_IAsyncInfo(i)->id; return S_OK; }
static HRESULT WINAPI arai_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = impl_from_IAsyncInfo(i)->status; return S_OK; }
static HRESULT WINAPI arai_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = impl_from_IAsyncInfo(i)->error_code; return S_OK; }
static HRESULT WINAPI arai_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI arai_Close(IAsyncInfo *i)
{
    struct add_resource_async *impl = impl_from_IAsyncInfo(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->progress_handler) { IUnknown_Release((IUnknown *)impl->progress_handler); impl->progress_handler = NULL; }
    if (impl->completed_handler) { IUnknown_Release((IUnknown *)impl->completed_handler); impl->completed_handler = NULL; }
    if (impl->result) { IPackageCatalogAddResourcePackageResult_Release(impl->result); impl->result = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl arai_vtbl =
{
    arai_QueryInterface, arai_AddRef, arai_Release,
    arai_GetIids, arai_GetRuntimeClassName, arai_GetTrustLevel,
    arai_get_Id, arai_get_Status, arai_get_ErrorCode, arai_Cancel, arai_Close,
};

static HRESULT add_resource_async_create(IPackageCatalogAddResourcePackageResult *res,
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress **out)
{
    struct add_resource_async *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl))))
    {
        if (res) IPackageCatalogAddResourcePackageResult_Release(res);
        return E_OUTOFMEMORY;
    }
    impl->IAsyncOp_iface.lpVtbl = &ara_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &arai_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&catalog_async_id);
    impl->status = Completed;
    impl->error_code = S_OK;
    impl->result = res;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOp_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IAsyncOp_iface;
    return S_OK;
}

/* =====================================================================
 * PackageCatalogRemoveResourcePackagesResult
 * ===================================================================== */
struct remove_resource_result
{
    IPackageCatalogRemoveResourcePackagesResult IPackageCatalogRemoveResourcePackagesResult_iface;
    IUnknown *ftm;
    LONG ref;
    HRESULT extended_error;
};

static inline struct remove_resource_result *impl_from_rem_res(IPackageCatalogRemoveResourcePackagesResult *i)
{
    return CONTAINING_RECORD(i, struct remove_resource_result, IPackageCatalogRemoveResourcePackagesResult_iface);
}

static HRESULT WINAPI rem_res_QI(IPackageCatalogRemoveResourcePackagesResult *iface, REFIID iid, void **out)
{
    struct remove_resource_result *impl = impl_from_rem_res(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageCatalogRemoveResourcePackagesResult))
    {
        *out = &impl->IPackageCatalogRemoveResourcePackagesResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI rem_res_AddRef(IPackageCatalogRemoveResourcePackagesResult *i)
{
    return InterlockedIncrement(&impl_from_rem_res(i)->ref);
}

static ULONG WINAPI rem_res_Release(IPackageCatalogRemoveResourcePackagesResult *i)
{
    struct remove_resource_result *impl = impl_from_rem_res(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI rem_res_GetIids(IPackageCatalogRemoveResourcePackagesResult *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageCatalogRemoveResourcePackagesResult };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI rem_res_GetRCN(IPackageCatalogRemoveResourcePackagesResult *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageCatalogRemoveResourcePackagesResult,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageCatalogRemoveResourcePackagesResult), n);
}

static HRESULT WINAPI rem_res_GetTL(IPackageCatalogRemoveResourcePackagesResult *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI rem_res_get_PackagesRemoved(IPackageCatalogRemoveResourcePackagesResult *i, IVectorView_Package **v)
{
    if (!v) return E_INVALIDARG;
    return appmodel_vec_create(&IID_IVectorView_Package, &IID_IIterable_Package, &IID_IIterator_Package,
                               NULL, 0, (void **)v);
}

static HRESULT WINAPI rem_res_get_ExtendedError(IPackageCatalogRemoveResourcePackagesResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_rem_res(i)->extended_error;
    return S_OK;
}

static const IPackageCatalogRemoveResourcePackagesResultVtbl rem_res_vtbl =
{
    rem_res_QI, rem_res_AddRef, rem_res_Release, rem_res_GetIids, rem_res_GetRCN, rem_res_GetTL,
    rem_res_get_PackagesRemoved, rem_res_get_ExtendedError,
};

static HRESULT remove_resource_result_create(HRESULT ext_err,
                                             IPackageCatalogRemoveResourcePackagesResult **out)
{
    struct remove_resource_result *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageCatalogRemoveResourcePackagesResult_iface.lpVtbl = &rem_res_vtbl;
    impl->ref = 1;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageCatalogRemoveResourcePackagesResult_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageCatalogRemoveResourcePackagesResult_iface;
    return S_OK;
}

/* =====================================================================
 * PackageCatalog (IPackageCatalog through IPackageCatalog4)
 * ===================================================================== */
struct package_catalog
{
    IPackageCatalog IPackageCatalog_iface;
    IPackageCatalog2 IPackageCatalog2_iface;
    IPackageCatalog3 IPackageCatalog3_iface;
    IPackageCatalog4 IPackageCatalog4_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct appmodel_weak_ref *weak_ref;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    LONG64 next_token;
    struct list staging_handlers;
    struct list installing_handlers;
    struct list updating_handlers;
    struct list uninstalling_handlers;
    struct list status_changed_handlers;
    struct list content_group_staging_handlers;
    IPackage *scoped_package;
};

static inline struct package_catalog *impl_from_IPackageCatalog(IPackageCatalog *i)
{
    return CONTAINING_RECORD(i, struct package_catalog, IPackageCatalog_iface);
}

static HRESULT WINAPI catalog_QI(IPackageCatalog *iface, REFIID iid, void **out)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageCatalog))
    {
        *out = &impl->IPackageCatalog_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackageCatalog2)) { *out = &impl->IPackageCatalog2_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackageCatalog3)) { *out = &impl->IPackageCatalog3_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackageCatalog4)) { *out = &impl->IPackageCatalog4_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) { *out = &impl->IWeakReferenceSource_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI catalog_AddRef(IPackageCatalog *i)
{
    return InterlockedIncrement(&impl_from_IPackageCatalog(i)->ref);
}

static ULONG WINAPI catalog_Release(IPackageCatalog *i)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        appmodel_weak_ref_invalidate(&impl->weak_ref);
        catalog_event_free_list(&impl->staging_handlers);
        catalog_event_free_list(&impl->installing_handlers);
        catalog_event_free_list(&impl->updating_handlers);
        catalog_event_free_list(&impl->uninstalling_handlers);
        catalog_event_free_list(&impl->status_changed_handlers);
        catalog_event_free_list(&impl->content_group_staging_handlers);
        if (impl->scoped_package) IPackage_Release(impl->scoped_package);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI catalog_GetIids(IPackageCatalog *i, ULONG *c, IID **id)
{
    const IID list[] =
    {
        IID_IPackageCatalog, IID_IPackageCatalog2, IID_IPackageCatalog3, IID_IPackageCatalog4,
    };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI catalog_GetRCN(IPackageCatalog *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageCatalog,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageCatalog), n);
}

static HRESULT WINAPI catalog_GetTL(IPackageCatalog *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI catalog_add_PackageStaging(IPackageCatalog *i,
    ITypedEventHandler_PackageCatalog_PackageStagingEventArgs *handler, EventRegistrationToken *token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_add(&impl->lock, &impl->staging_handlers, &impl->next_token, (IUnknown *)handler, token);
}
static HRESULT WINAPI catalog_remove_PackageStaging(IPackageCatalog *i, EventRegistrationToken token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_remove(&impl->lock, &impl->staging_handlers, token);
}

static HRESULT WINAPI catalog_add_PackageInstalling(IPackageCatalog *i,
    ITypedEventHandler_PackageCatalog_PackageInstallingEventArgs *handler, EventRegistrationToken *token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_add(&impl->lock, &impl->installing_handlers, &impl->next_token, (IUnknown *)handler, token);
}
static HRESULT WINAPI catalog_remove_PackageInstalling(IPackageCatalog *i, EventRegistrationToken token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_remove(&impl->lock, &impl->installing_handlers, token);
}

static HRESULT WINAPI catalog_add_PackageUpdating(IPackageCatalog *i,
    ITypedEventHandler_PackageCatalog_PackageUpdatingEventArgs *handler, EventRegistrationToken *token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_add(&impl->lock, &impl->updating_handlers, &impl->next_token, (IUnknown *)handler, token);
}
static HRESULT WINAPI catalog_remove_PackageUpdating(IPackageCatalog *i, EventRegistrationToken token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_remove(&impl->lock, &impl->updating_handlers, token);
}

static HRESULT WINAPI catalog_add_PackageUninstalling(IPackageCatalog *i,
    ITypedEventHandler_PackageCatalog_PackageUninstallingEventArgs *handler, EventRegistrationToken *token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_add(&impl->lock, &impl->uninstalling_handlers, &impl->next_token, (IUnknown *)handler, token);
}
static HRESULT WINAPI catalog_remove_PackageUninstalling(IPackageCatalog *i, EventRegistrationToken token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_remove(&impl->lock, &impl->uninstalling_handlers, token);
}

static HRESULT WINAPI catalog_add_PackageStatusChanged(IPackageCatalog *i,
    ITypedEventHandler_PackageCatalog_PackageStatusChangedEventArgs *handler, EventRegistrationToken *token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_add(&impl->lock, &impl->status_changed_handlers, &impl->next_token, (IUnknown *)handler, token);
}
static HRESULT WINAPI catalog_remove_PackageStatusChanged(IPackageCatalog *i, EventRegistrationToken token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog(i);
    return catalog_event_remove(&impl->lock, &impl->status_changed_handlers, token);
}

static const IPackageCatalogVtbl catalog_vtbl =
{
    catalog_QI, catalog_AddRef, catalog_Release, catalog_GetIids, catalog_GetRCN, catalog_GetTL,
    catalog_add_PackageStaging, catalog_remove_PackageStaging,
    catalog_add_PackageInstalling, catalog_remove_PackageInstalling,
    catalog_add_PackageUpdating, catalog_remove_PackageUpdating,
    catalog_add_PackageUninstalling, catalog_remove_PackageUninstalling,
    catalog_add_PackageStatusChanged, catalog_remove_PackageStatusChanged,
};

/* IPackageCatalog2 */
DEFINE_IINSPECTABLE(cat2, IPackageCatalog2, struct package_catalog, IPackageCatalog_iface)
static HRESULT WINAPI cat2_add_PackageContentGroupStaging(IPackageCatalog2 *i,
    ITypedEventHandler_PackageCatalog_PackageContentGroupStagingEventArgs *handler, EventRegistrationToken *token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog2(i);
    return catalog_event_add(&impl->lock, &impl->content_group_staging_handlers, &impl->next_token, (IUnknown *)handler, token);
}
static HRESULT WINAPI cat2_remove_PackageContentGroupStaging(IPackageCatalog2 *i, EventRegistrationToken token)
{
    struct package_catalog *impl = impl_from_IPackageCatalog2(i);
    return catalog_event_remove(&impl->lock, &impl->content_group_staging_handlers, token);
}
static HRESULT WINAPI cat2_AddOptionalPackageAsync(IPackageCatalog2 *i, HSTRING family_name,
    IAsyncOperation_PackageCatalogAddOptionalPackageResult **op)
{
    IPackageCatalogAddOptionalPackageResult *res = NULL;
    HRESULT hr;

    TRACE("iface %p, family_name %s, op %p.\n", i, debugstr_hstring(family_name), op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    hr = add_optional_result_create(NULL, HRESULT_FROM_WIN32(ERROR_NOT_FOUND), &res);
    return appmodel_async_obj_create(&IID_IAsyncOperation_PackageCatalogAddOptionalPackageResult,
                                     hr, (IUnknown *)res, (void **)op);
}

static const IPackageCatalog2Vtbl cat2_vtbl =
{
    cat2_QueryInterface, cat2_AddRef, cat2_Release, cat2_GetIids, cat2_GetRuntimeClassName, cat2_GetTrustLevel,
    cat2_add_PackageContentGroupStaging, cat2_remove_PackageContentGroupStaging,
    cat2_AddOptionalPackageAsync,
};

/* IPackageCatalog3 */
DEFINE_IINSPECTABLE(cat3, IPackageCatalog3, struct package_catalog, IPackageCatalog_iface)
static HRESULT WINAPI cat3_RemoveOptionalPackagesAsync(IPackageCatalog3 *i, IIterable_HSTRING *names,
    IAsyncOperation_PackageCatalogRemoveOptionalPackagesResult **op)
{
    IPackageCatalogRemoveOptionalPackagesResult *res = NULL;
    HRESULT hr;

    TRACE("iface %p, names %p, op %p.\n", i, names, op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    hr = remove_optional_result_create(S_OK, &res);
    return appmodel_async_obj_create(&IID_IAsyncOperation_PackageCatalogRemoveOptionalPackagesResult,
                                     hr, (IUnknown *)res, (void **)op);
}

static const IPackageCatalog3Vtbl cat3_vtbl =
{
    cat3_QueryInterface, cat3_AddRef, cat3_Release, cat3_GetIids, cat3_GetRuntimeClassName, cat3_GetTrustLevel,
    cat3_RemoveOptionalPackagesAsync,
};

/* IPackageCatalog4 */
DEFINE_IINSPECTABLE(cat4, IPackageCatalog4, struct package_catalog, IPackageCatalog_iface)
static HRESULT WINAPI cat4_AddResourcePackageAsync(IPackageCatalog4 *i, HSTRING family_name,
    HSTRING resource_id, AddResourcePackageOptions options,
    IAsyncOperationWithProgress_PackageCatalogAddResourcePackageResult_PackageInstallProgress **op)
{
    IPackageCatalogAddResourcePackageResult *res = NULL;
    HRESULT hr;

    TRACE("iface %p, family_name %s, resource_id %s, options %#x, op %p.\n",
          i, debugstr_hstring(family_name), debugstr_hstring(resource_id), options, op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    if (FAILED(hr = add_resource_result_create(NULL, TRUE, HRESULT_FROM_WIN32(ERROR_NOT_FOUND), &res)))
        return hr;
    return add_resource_async_create(res, op);
}

static HRESULT WINAPI cat4_RemoveResourcePackagesAsync(IPackageCatalog4 *i, IIterable_Package *pkgs,
    IAsyncOperation_PackageCatalogRemoveResourcePackagesResult **op)
{
    IPackageCatalogRemoveResourcePackagesResult *res = NULL;
    HRESULT hr;

    TRACE("iface %p, pkgs %p, op %p.\n", i, pkgs, op);
    if (!op) return E_INVALIDARG;
    *op = NULL;

    hr = remove_resource_result_create(S_OK, &res);
    return appmodel_async_obj_create(&IID_IAsyncOperation_PackageCatalogRemoveResourcePackagesResult,
                                     hr, (IUnknown *)res, (void **)op);
}

static const IPackageCatalog4Vtbl cat4_vtbl =
{
    cat4_QueryInterface, cat4_AddRef, cat4_Release, cat4_GetIids, cat4_GetRuntimeClassName, cat4_GetTrustLevel,
    cat4_AddResourcePackageAsync, cat4_RemoveResourcePackagesAsync,
};

DEFINE_APPMODEL_WEAK_REF_SOURCE(catalog, struct package_catalog, IPackageCatalog_iface)

static HRESULT package_catalog_create(IPackage *scoped_pkg, IPackageCatalog **out)
{
    struct package_catalog *impl;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;

    impl->IPackageCatalog_iface.lpVtbl = &catalog_vtbl;
    impl->IPackageCatalog2_iface.lpVtbl = &cat2_vtbl;
    impl->IPackageCatalog3_iface.lpVtbl = &cat3_vtbl;
    impl->IPackageCatalog4_iface.lpVtbl = &cat4_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &catalog_weak_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    list_init(&impl->staging_handlers);
    list_init(&impl->installing_handlers);
    list_init(&impl->updating_handlers);
    list_init(&impl->uninstalling_handlers);
    list_init(&impl->status_changed_handlers);
    list_init(&impl->content_group_staging_handlers);
    impl->scoped_package = scoped_pkg;
    if (scoped_pkg) IPackage_AddRef(scoped_pkg);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageCatalog_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    *out = &impl->IPackageCatalog_iface;
    return S_OK;
}

/* =====================================================================
 * PackageCatalog Statics & ActivationFactory
 * ===================================================================== */
struct package_catalog_statics
{
    IActivationFactory IActivationFactory_iface;
    IPackageCatalogStatics IPackageCatalogStatics_iface;
    IPackageCatalogStatics2 IPackageCatalogStatics2_iface;
    LONG ref;
};

static inline struct package_catalog_statics *impl_from_cat_factory(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct package_catalog_statics, IActivationFactory_iface);
}

static HRESULT WINAPI cat_factory_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct package_catalog_statics *impl = impl_from_cat_factory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackageCatalogStatics))
    {
        *out = &impl->IPackageCatalogStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackageCatalogStatics2))
    {
        *out = &impl->IPackageCatalogStatics2_iface; IInspectable_AddRef(*out); return S_OK;
    }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cat_factory_AddRef(IActivationFactory *i)
{
    return InterlockedIncrement(&impl_from_cat_factory(i)->ref);
}

static ULONG WINAPI cat_factory_Release(IActivationFactory *i)
{
    return InterlockedDecrement(&impl_from_cat_factory(i)->ref);
}

static HRESULT WINAPI cat_factory_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IPackageCatalogStatics, IID_IPackageCatalogStatics2 };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}

static HRESULT WINAPI cat_factory_GetRCN(IActivationFactory *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageCatalog,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageCatalog), n);
}

static HRESULT WINAPI cat_factory_GetTL(IActivationFactory *i, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cat_factory_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl cat_factory_vtbl =
{
    cat_factory_QI, cat_factory_AddRef, cat_factory_Release,
    cat_factory_GetIids, cat_factory_GetRCN, cat_factory_GetTL,
    cat_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(cat_statics, IPackageCatalogStatics, struct package_catalog_statics, IActivationFactory_iface)
static HRESULT WINAPI cat_statics_OpenForCurrentPackage(IPackageCatalogStatics *i, IPackageCatalog **value)
{
    TRACE("iface %p, value %p.\n", i, value);
    return package_catalog_create(NULL, value);
}

static HRESULT WINAPI cat_statics_OpenForCurrentUser(IPackageCatalogStatics *i, IPackageCatalog **value)
{
    TRACE("iface %p, value %p.\n", i, value);
    return package_catalog_create(NULL, value);
}

static const IPackageCatalogStaticsVtbl cat_statics_vtbl =
{
    cat_statics_QueryInterface, cat_statics_AddRef, cat_statics_Release,
    cat_statics_GetIids, cat_statics_GetRuntimeClassName, cat_statics_GetTrustLevel,
    cat_statics_OpenForCurrentPackage, cat_statics_OpenForCurrentUser,
};

DEFINE_IINSPECTABLE(cat_statics2, IPackageCatalogStatics2, struct package_catalog_statics, IActivationFactory_iface)
static HRESULT WINAPI cat_statics2_OpenForPackage(IPackageCatalogStatics2 *i, IPackage *pkg, IPackageCatalog **value)
{
    TRACE("iface %p, pkg %p, value %p.\n", i, pkg, value);
    if (!pkg) return E_INVALIDARG;
    return package_catalog_create(pkg, value);
}

static const IPackageCatalogStatics2Vtbl cat_statics2_vtbl =
{
    cat_statics2_QueryInterface, cat_statics2_AddRef, cat_statics2_Release,
    cat_statics2_GetIids, cat_statics2_GetRuntimeClassName, cat_statics2_GetTrustLevel,
    cat_statics2_OpenForPackage,
};

static struct package_catalog_statics catalog_statics_singleton =
{
    { &cat_factory_vtbl },
    { &cat_statics_vtbl },
    { &cat_statics2_vtbl },
    1,
};

IActivationFactory *package_catalog_factory = &catalog_statics_singleton.IActivationFactory_iface;

/* =====================================================================
 * Non-default-activatable EventArgs activation factories
 * ===================================================================== */
struct event_args_factory
{
    IActivationFactory IActivationFactory_iface;
    const WCHAR *class_name;
    LONG ref;
};

static inline struct event_args_factory *impl_from_eaf(IActivationFactory *i)
{
    return CONTAINING_RECORD(i, struct event_args_factory, IActivationFactory_iface);
}

static HRESULT WINAPI eaf_QI(IActivationFactory *iface, REFIID iid, void **out)
{
    struct event_args_factory *impl = impl_from_eaf(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI eaf_AddRef(IActivationFactory *i) { return InterlockedIncrement(&impl_from_eaf(i)->ref); }
static ULONG WINAPI eaf_Release(IActivationFactory *i) { return InterlockedDecrement(&impl_from_eaf(i)->ref); }
static HRESULT WINAPI eaf_GetIids(IActivationFactory *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI eaf_GetRCN(IActivationFactory *i, HSTRING *n)
{
    const WCHAR *cn = impl_from_eaf(i)->class_name;
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(cn, (UINT32)wcslen(cn), n);
}
static HRESULT WINAPI eaf_GetTL(IActivationFactory *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI eaf_ActivateInstance(IActivationFactory *i, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl eaf_vtbl =
{
    eaf_QI, eaf_AddRef, eaf_Release, eaf_GetIids, eaf_GetRCN, eaf_GetTL, eaf_ActivateInstance,
};

static struct event_args_factory installing_args_fac =
    { { &eaf_vtbl }, RuntimeClass_Windows_ApplicationModel_PackageInstallingEventArgs, 1 };
static struct event_args_factory updating_args_fac =
    { { &eaf_vtbl }, RuntimeClass_Windows_ApplicationModel_PackageUpdatingEventArgs, 1 };
static struct event_args_factory uninstalling_args_fac =
    { { &eaf_vtbl }, RuntimeClass_Windows_ApplicationModel_PackageUninstallingEventArgs, 1 };
static struct event_args_factory status_changed_args_fac =
    { { &eaf_vtbl }, RuntimeClass_Windows_ApplicationModel_PackageStatusChangedEventArgs, 1 };
static struct event_args_factory staging_args_fac =
    { { &eaf_vtbl }, RuntimeClass_Windows_ApplicationModel_PackageStagingEventArgs, 1 };

IActivationFactory *package_installing_args_factory = &installing_args_fac.IActivationFactory_iface;
IActivationFactory *package_updating_args_factory = &updating_args_fac.IActivationFactory_iface;
IActivationFactory *package_uninstalling_args_factory = &uninstalling_args_fac.IActivationFactory_iface;
IActivationFactory *package_status_changed_args_factory = &status_changed_args_fac.IActivationFactory_iface;
IActivationFactory *package_staging_args_factory = &staging_args_fac.IActivationFactory_iface;
