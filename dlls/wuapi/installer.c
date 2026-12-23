/*
 * IUpdateInstaller implementation
 *
 * Copyright 2008 Hans Leidekker
 * Copyright 2026 Kombucha contributors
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

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "ole2.h"
#include "wuapi.h"
#include "wuapi_private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wuapi);

/* ---- IUpdateInstallationResult ---- */

struct update_install_result
{
    IUpdateInstallationResult IUpdateInstallationResult_iface;
    LONG refs;
    OperationResultCode result_code;
};

static inline struct update_install_result *impl_from_IUpdateInstallationResult( IUpdateInstallationResult *iface )
{
    return CONTAINING_RECORD(iface, struct update_install_result, IUpdateInstallationResult_iface);
}

static HRESULT WINAPI upd_inst_res_QI( IUpdateInstallationResult *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IUpdateInstallationResult) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IUpdateInstallationResult_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI upd_inst_res_AddRef( IUpdateInstallationResult *iface ) { return InterlockedIncrement(&impl_from_IUpdateInstallationResult(iface)->refs); }
static ULONG WINAPI upd_inst_res_Release( IUpdateInstallationResult *iface )
{
    struct update_install_result *impl = impl_from_IUpdateInstallationResult(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI upd_inst_res_GetTypeInfoCount( IUpdateInstallationResult *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_inst_res_GetTypeInfo( IUpdateInstallationResult *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_inst_res_GetIDsOfNames( IUpdateInstallationResult *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_inst_res_Invoke( IUpdateInstallationResult *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_inst_res_get_HResult( IUpdateInstallationResult *iface, LONG *retval ) { if (!retval) return E_POINTER; *retval = S_OK; return S_OK; }
static HRESULT WINAPI upd_inst_res_get_RebootRequired( IUpdateInstallationResult *iface, VARIANT_BOOL *retval ) { if (!retval) return E_POINTER; *retval = VARIANT_FALSE; return S_OK; }
static HRESULT WINAPI upd_inst_res_get_ResultCode( IUpdateInstallationResult *iface, OperationResultCode *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateInstallationResult(iface)->result_code;
    return S_OK;
}

static const struct IUpdateInstallationResultVtbl upd_inst_res_vtbl =
{
    upd_inst_res_QI, upd_inst_res_AddRef, upd_inst_res_Release,
    upd_inst_res_GetTypeInfoCount, upd_inst_res_GetTypeInfo, upd_inst_res_GetIDsOfNames, upd_inst_res_Invoke,
    upd_inst_res_get_HResult, upd_inst_res_get_RebootRequired, upd_inst_res_get_ResultCode
};

static HRESULT create_update_install_result( OperationResultCode code, IUpdateInstallationResult **out )
{
    struct update_install_result *impl;
    if (!out) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IUpdateInstallationResult_iface.lpVtbl = &upd_inst_res_vtbl;
    impl->refs = 1;
    impl->result_code = code;
    *out = &impl->IUpdateInstallationResult_iface;
    return S_OK;
}

/* ---- IInstallationResult ---- */

struct install_result
{
    IInstallationResult IInstallationResult_iface;
    LONG refs;
    OperationResultCode result_code;
};

static inline struct install_result *impl_from_IInstallationResult( IInstallationResult *iface )
{
    return CONTAINING_RECORD(iface, struct install_result, IInstallationResult_iface);
}

static HRESULT WINAPI inst_res_QI( IInstallationResult *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IInstallationResult) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IInstallationResult_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI inst_res_AddRef( IInstallationResult *iface ) { return InterlockedIncrement(&impl_from_IInstallationResult(iface)->refs); }
static ULONG WINAPI inst_res_Release( IInstallationResult *iface )
{
    struct install_result *impl = impl_from_IInstallationResult(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI inst_res_GetTypeInfoCount( IInstallationResult *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_res_GetTypeInfo( IInstallationResult *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_res_GetIDsOfNames( IInstallationResult *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_res_Invoke( IInstallationResult *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_res_get_HResult( IInstallationResult *iface, LONG *retval ) { if (!retval) return E_POINTER; *retval = S_OK; return S_OK; }
static HRESULT WINAPI inst_res_get_RebootRequired( IInstallationResult *iface, VARIANT_BOOL *retval ) { if (!retval) return E_POINTER; *retval = VARIANT_FALSE; return S_OK; }
static HRESULT WINAPI inst_res_get_ResultCode( IInstallationResult *iface, OperationResultCode *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IInstallationResult(iface)->result_code;
    return S_OK;
}
static HRESULT WINAPI inst_res_GetUpdateResult( IInstallationResult *iface, LONG updateIndex, IUpdateInstallationResult **retval )
{
    if (updateIndex < 0) return E_INVALIDARG;
    return create_update_install_result(impl_from_IInstallationResult(iface)->result_code, retval);
}

static const struct IInstallationResultVtbl inst_res_vtbl =
{
    inst_res_QI, inst_res_AddRef, inst_res_Release,
    inst_res_GetTypeInfoCount, inst_res_GetTypeInfo, inst_res_GetIDsOfNames, inst_res_Invoke,
    inst_res_get_HResult, inst_res_get_RebootRequired, inst_res_get_ResultCode, inst_res_GetUpdateResult
};

static HRESULT create_install_result( OperationResultCode code, IInstallationResult **out )
{
    struct install_result *impl;
    if (!out) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IInstallationResult_iface.lpVtbl = &inst_res_vtbl;
    impl->refs = 1;
    impl->result_code = code;
    *out = &impl->IInstallationResult_iface;
    return S_OK;
}

/* ---- IInstallationProgress & Callback Args ---- */

struct install_progress
{
    IInstallationProgress IInstallationProgress_iface;
    LONG refs;
    LONG percent;
};

static inline struct install_progress *impl_from_IInstallationProgress( IInstallationProgress *iface )
{
    return CONTAINING_RECORD(iface, struct install_progress, IInstallationProgress_iface);
}

static HRESULT WINAPI inst_prog_QI( IInstallationProgress *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IInstallationProgress) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IInstallationProgress_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI inst_prog_AddRef( IInstallationProgress *iface ) { return InterlockedIncrement(&impl_from_IInstallationProgress(iface)->refs); }
static ULONG WINAPI inst_prog_Release( IInstallationProgress *iface )
{
    struct install_progress *impl = impl_from_IInstallationProgress(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI inst_prog_GetTypeInfoCount( IInstallationProgress *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_GetTypeInfo( IInstallationProgress *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_GetIDsOfNames( IInstallationProgress *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_Invoke( IInstallationProgress *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_get_CurrentUpdateIndex( IInstallationProgress *iface, LONG *retval ) { if (!retval) return E_POINTER; *retval = 0; return S_OK; }
static HRESULT WINAPI inst_prog_get_CurrentUpdatePercentComplete( IInstallationProgress *iface, LONG *retval ) { if (!retval) return E_POINTER; *retval = impl_from_IInstallationProgress(iface)->percent; return S_OK; }
static HRESULT WINAPI inst_prog_get_PercentComplete( IInstallationProgress *iface, LONG *retval ) { if (!retval) return E_POINTER; *retval = impl_from_IInstallationProgress(iface)->percent; return S_OK; }
static HRESULT WINAPI inst_prog_GetUpdateResult( IInstallationProgress *iface, LONG updateIndex, IUpdateInstallationResult **retval )
{
    if (updateIndex < 0) return E_INVALIDARG;
    return create_update_install_result(orcSucceeded, retval);
}

static const struct IInstallationProgressVtbl inst_prog_vtbl =
{
    inst_prog_QI, inst_prog_AddRef, inst_prog_Release,
    inst_prog_GetTypeInfoCount, inst_prog_GetTypeInfo, inst_prog_GetIDsOfNames, inst_prog_Invoke,
    inst_prog_get_CurrentUpdateIndex, inst_prog_get_CurrentUpdatePercentComplete,
    inst_prog_get_PercentComplete, inst_prog_GetUpdateResult
};

static HRESULT create_install_progress( LONG percent, IInstallationProgress **out )
{
    struct install_progress *impl;
    if (!out) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IInstallationProgress_iface.lpVtbl = &inst_prog_vtbl;
    impl->refs = 1;
    impl->percent = percent;
    *out = &impl->IInstallationProgress_iface;
    return S_OK;
}

struct inst_progress_args
{
    IInstallationProgressChangedCallbackArgs IInstallationProgressChangedCallbackArgs_iface;
    LONG refs;
    IInstallationProgress *progress;
};

static inline struct inst_progress_args *impl_from_inst_progress_args( IInstallationProgressChangedCallbackArgs *iface )
{
    return CONTAINING_RECORD(iface, struct inst_progress_args, IInstallationProgressChangedCallbackArgs_iface);
}

static HRESULT WINAPI inst_prog_args_QI( IInstallationProgressChangedCallbackArgs *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IInstallationProgressChangedCallbackArgs) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IInstallationProgressChangedCallbackArgs_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI inst_prog_args_AddRef( IInstallationProgressChangedCallbackArgs *iface ) { return InterlockedIncrement(&impl_from_inst_progress_args(iface)->refs); }
static ULONG WINAPI inst_prog_args_Release( IInstallationProgressChangedCallbackArgs *iface )
{
    struct inst_progress_args *impl = impl_from_inst_progress_args(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        if (impl->progress) IInstallationProgress_Release(impl->progress);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}
static HRESULT WINAPI inst_prog_args_GetTypeInfoCount( IInstallationProgressChangedCallbackArgs *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_args_GetTypeInfo( IInstallationProgressChangedCallbackArgs *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_args_GetIDsOfNames( IInstallationProgressChangedCallbackArgs *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_args_Invoke( IInstallationProgressChangedCallbackArgs *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_prog_args_get_Progress( IInstallationProgressChangedCallbackArgs *iface, IInstallationProgress **retval )
{
    struct inst_progress_args *impl = impl_from_inst_progress_args(iface);
    if (!retval) return E_POINTER;
    *retval = impl->progress;
    if (*retval) IInstallationProgress_AddRef(*retval);
    return S_OK;
}

static const struct IInstallationProgressChangedCallbackArgsVtbl inst_prog_args_vtbl =
{
    inst_prog_args_QI, inst_prog_args_AddRef, inst_prog_args_Release,
    inst_prog_args_GetTypeInfoCount, inst_prog_args_GetTypeInfo, inst_prog_args_GetIDsOfNames, inst_prog_args_Invoke,
    inst_prog_args_get_Progress
};

struct inst_completed_args
{
    IInstallationCompletedCallbackArgs IInstallationCompletedCallbackArgs_iface;
    LONG refs;
};

static inline struct inst_completed_args *impl_from_inst_completed_args( IInstallationCompletedCallbackArgs *iface )
{
    return CONTAINING_RECORD(iface, struct inst_completed_args, IInstallationCompletedCallbackArgs_iface);
}
static HRESULT WINAPI inst_comp_args_QI( IInstallationCompletedCallbackArgs *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IInstallationCompletedCallbackArgs) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IInstallationCompletedCallbackArgs_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI inst_comp_args_AddRef( IInstallationCompletedCallbackArgs *iface ) { return InterlockedIncrement(&impl_from_inst_completed_args(iface)->refs); }
static ULONG WINAPI inst_comp_args_Release( IInstallationCompletedCallbackArgs *iface )
{
    struct inst_completed_args *impl = impl_from_inst_completed_args(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI inst_comp_args_GetTypeInfoCount( IInstallationCompletedCallbackArgs *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_comp_args_GetTypeInfo( IInstallationCompletedCallbackArgs *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_comp_args_GetIDsOfNames( IInstallationCompletedCallbackArgs *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_comp_args_Invoke( IInstallationCompletedCallbackArgs *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static const struct IInstallationCompletedCallbackArgsVtbl inst_comp_args_vtbl =
{
    inst_comp_args_QI, inst_comp_args_AddRef, inst_comp_args_Release,
    inst_comp_args_GetTypeInfoCount, inst_comp_args_GetTypeInfo, inst_comp_args_GetIDsOfNames, inst_comp_args_Invoke
};

/* ---- IInstallationJob ---- */

struct install_job
{
    IInstallationJob IInstallationJob_iface;
    LONG refs;
    VARIANT state;
    IUpdateCollection *updates;
    BOOL aborted;
};

static inline struct install_job *impl_from_IInstallationJob( IInstallationJob *iface )
{
    return CONTAINING_RECORD(iface, struct install_job, IInstallationJob_iface);
}

static HRESULT WINAPI inst_job_QI( IInstallationJob *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IInstallationJob) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IInstallationJob_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI inst_job_AddRef( IInstallationJob *iface ) { return InterlockedIncrement(&impl_from_IInstallationJob(iface)->refs); }
static ULONG WINAPI inst_job_Release( IInstallationJob *iface )
{
    struct install_job *impl = impl_from_IInstallationJob(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        VariantClear(&impl->state);
        if (impl->updates) IUpdateCollection_Release(impl->updates);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}
static HRESULT WINAPI inst_job_GetTypeInfoCount( IInstallationJob *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_job_GetTypeInfo( IInstallationJob *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_job_GetIDsOfNames( IInstallationJob *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI inst_job_Invoke( IInstallationJob *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI inst_job_get_AsyncState( IInstallationJob *iface, VARIANT *retval )
{
    if (!retval) return E_POINTER;
    VariantInit(retval);
    return VariantCopy(retval, &impl_from_IInstallationJob(iface)->state);
}

static HRESULT WINAPI inst_job_get_IsCompleted( IInstallationJob *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_TRUE;
    return S_OK;
}

static HRESULT WINAPI inst_job_get_Updates( IInstallationJob *iface, IUpdateCollection **retval )
{
    struct install_job *impl = impl_from_IInstallationJob(iface);
    if (!retval) return E_POINTER;
    if (impl->updates)
    {
        *retval = impl->updates;
        IUpdateCollection_AddRef(*retval);
        return S_OK;
    }
    return UpdateCollection_create((LPVOID *)retval);
}

static HRESULT WINAPI inst_job_CleanUp( IInstallationJob *iface ) { return S_OK; }

static HRESULT WINAPI inst_job_GetProgress( IInstallationJob *iface, IInstallationProgress **retval )
{
    return create_install_progress(100, retval);
}

static HRESULT WINAPI inst_job_RequestAbort( IInstallationJob *iface )
{
    impl_from_IInstallationJob(iface)->aborted = TRUE;
    return S_OK;
}

static const struct IInstallationJobVtbl inst_job_vtbl =
{
    inst_job_QI, inst_job_AddRef, inst_job_Release,
    inst_job_GetTypeInfoCount, inst_job_GetTypeInfo, inst_job_GetIDsOfNames, inst_job_Invoke,
    inst_job_get_AsyncState, inst_job_get_IsCompleted, inst_job_get_Updates,
    inst_job_CleanUp, inst_job_GetProgress, inst_job_RequestAbort
};

/* ---- IUpdateInstaller ---- */

typedef struct _update_installer
{
    IUpdateInstaller IUpdateInstaller_iface;
    LONG refs;
    BSTR client_app_id;
    VARIANT_BOOL is_forced;
    VARIANT_BOOL allow_source_prompts;
    HWND parent_hwnd;
    IUnknown *parent_window;
    IUpdateCollection *updates;
} update_installer;

static inline update_installer *impl_from_IUpdateInstaller( IUpdateInstaller *iface )
{
    return CONTAINING_RECORD(iface, update_installer, IUpdateInstaller_iface);
}

static ULONG WINAPI update_installer_AddRef( IUpdateInstaller *iface )
{
    update_installer *This = impl_from_IUpdateInstaller( iface );
    return InterlockedIncrement( &This->refs );
}

static ULONG WINAPI update_installer_Release( IUpdateInstaller *iface )
{
    update_installer *This = impl_from_IUpdateInstaller( iface );
    LONG refs = InterlockedDecrement( &This->refs );
    if (!refs)
    {
        TRACE("destroying %p\n", This);
        SysFreeString( This->client_app_id );
        if (This->parent_window) IUnknown_Release( This->parent_window );
        if (This->updates) IUpdateCollection_Release( This->updates );
        HeapFree( GetProcessHeap(), 0, This );
    }
    return refs;
}

static HRESULT WINAPI update_installer_QueryInterface( IUpdateInstaller *iface, REFIID riid, void **ppvObject )
{
    update_installer *This = impl_from_IUpdateInstaller( iface );

    TRACE("%p %s %p\n", This, debugstr_guid( riid ), ppvObject );

    if (!ppvObject) return E_POINTER;

    if ( IsEqualGUID( riid, &IID_IUpdateInstaller ) ||
         IsEqualGUID( riid, &IID_IDispatch ) ||
         IsEqualGUID( riid, &IID_IUnknown ) )
    {
        *ppvObject = iface;
    }
    else
    {
        FIXME("interface %s not implemented\n", debugstr_guid(riid));
        *ppvObject = NULL;
        return E_NOINTERFACE;
    }
    IUpdateInstaller_AddRef( iface );
    return S_OK;
}

static HRESULT WINAPI update_installer_GetTypeInfoCount( IUpdateInstaller *iface, UINT *pctinfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_installer_GetTypeInfo( IUpdateInstaller *iface, UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_installer_GetIDsOfNames( IUpdateInstaller *iface, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId ) { return E_NOTIMPL; }
static HRESULT WINAPI update_installer_Invoke( IUpdateInstaller *iface, DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr ) { return E_NOTIMPL; }

static HRESULT WINAPI update_installer_get_ClientApplicationID( IUpdateInstaller *iface, BSTR *retval )
{
    update_installer *This = impl_from_IUpdateInstaller(iface);
    if (!retval) return E_POINTER;
    *retval = SysAllocString(This->client_app_id ? This->client_app_id : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_installer_put_ClientApplicationID( IUpdateInstaller *iface, BSTR value )
{
    update_installer *This = impl_from_IUpdateInstaller(iface);
    BSTR copy = value ? SysAllocString(value) : NULL;
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString(This->client_app_id);
    This->client_app_id = copy;
    return S_OK;
}

static HRESULT WINAPI update_installer_get_IsForced( IUpdateInstaller *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateInstaller(iface)->is_forced;
    return S_OK;
}

static HRESULT WINAPI update_installer_put_IsForced( IUpdateInstaller *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateInstaller(iface)->is_forced = value;
    return S_OK;
}

static HRESULT WINAPI update_installer_get_ParentHwnd( IUpdateInstaller *iface, HWND *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateInstaller(iface)->parent_hwnd;
    return S_OK;
}

static HRESULT WINAPI update_installer_put_ParentHwnd( IUpdateInstaller *iface, HWND value )
{
    impl_from_IUpdateInstaller(iface)->parent_hwnd = value;
    return S_OK;
}

static HRESULT WINAPI update_installer_put_ParentWindow( IUpdateInstaller *iface, IUnknown *value )
{
    update_installer *This = impl_from_IUpdateInstaller(iface);
    if (value) IUnknown_AddRef(value);
    if (This->parent_window) IUnknown_Release(This->parent_window);
    This->parent_window = value;
    return S_OK;
}

static HRESULT WINAPI update_installer_get_ParentWindow( IUpdateInstaller *iface, IUnknown **retval )
{
    update_installer *This = impl_from_IUpdateInstaller(iface);
    if (!retval) return E_POINTER;
    *retval = This->parent_window;
    if (*retval) IUnknown_AddRef(*retval);
    return S_OK;
}

static HRESULT WINAPI update_installer_get_Updates( IUpdateInstaller *iface, IUpdateCollection **retval )
{
    update_installer *This = impl_from_IUpdateInstaller(iface);
    if (!retval) return E_POINTER;
    if (!This->updates)
    {
        HRESULT hr = UpdateCollection_create((LPVOID *)&This->updates);
        if (FAILED(hr)) return hr;
    }
    *retval = This->updates;
    IUpdateCollection_AddRef(*retval);
    return S_OK;
}

static HRESULT WINAPI update_installer_put_Updates( IUpdateInstaller *iface, IUpdateCollection *value )
{
    update_installer *This = impl_from_IUpdateInstaller(iface);
    if (value) IUpdateCollection_AddRef(value);
    if (This->updates) IUpdateCollection_Release(This->updates);
    This->updates = value;
    return S_OK;
}

static HRESULT start_install_job( update_installer *This, IUnknown *onProgressChanged,
        IUnknown *onCompleted, VARIANT state, IInstallationJob **retval )
{
    struct install_job *job;

    if (!retval) return E_POINTER;
    *retval = NULL;

    job = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*job));
    if (!job) return E_OUTOFMEMORY;
    job->IInstallationJob_iface.lpVtbl = &inst_job_vtbl;
    job->refs = 1;
    VariantInit(&job->state);
    VariantCopy(&job->state, &state);
    if (This->updates)
    {
        job->updates = This->updates;
        IUpdateCollection_AddRef(job->updates);
    }

    if (onProgressChanged)
    {
        IInstallationProgressChangedCallback *cb = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(onProgressChanged, &IID_IInstallationProgressChangedCallback, (void **)&cb)))
        {
            struct inst_progress_args *args = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*args));
            if (args)
            {
                args->IInstallationProgressChangedCallbackArgs_iface.lpVtbl = &inst_prog_args_vtbl;
                args->refs = 1;
                create_install_progress(100, &args->progress);
                IInstallationProgressChangedCallback_Invoke(cb, &job->IInstallationJob_iface,
                        &args->IInstallationProgressChangedCallbackArgs_iface);
                IInstallationProgressChangedCallbackArgs_Release(&args->IInstallationProgressChangedCallbackArgs_iface);
            }
            IInstallationProgressChangedCallback_Release(cb);
        }
    }

    if (onCompleted)
    {
        IInstallationCompletedCallback *cb = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(onCompleted, &IID_IInstallationCompletedCallback, (void **)&cb)))
        {
            struct inst_completed_args *args = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*args));
            if (args)
            {
                args->IInstallationCompletedCallbackArgs_iface.lpVtbl = &inst_comp_args_vtbl;
                args->refs = 1;
                IInstallationCompletedCallback_Invoke(cb, &job->IInstallationJob_iface,
                        &args->IInstallationCompletedCallbackArgs_iface);
                IInstallationCompletedCallbackArgs_Release(&args->IInstallationCompletedCallbackArgs_iface);
            }
            IInstallationCompletedCallback_Release(cb);
        }
    }

    *retval = &job->IInstallationJob_iface;
    return S_OK;
}

static HRESULT WINAPI update_installer_BeginInstall( IUpdateInstaller *iface, IUnknown *onProgressChanged,
        IUnknown *onCompleted, VARIANT state, IInstallationJob **retval )
{
    TRACE("(%p, %p, %p, %p)\n", iface, onProgressChanged, onCompleted, retval);
    return start_install_job(impl_from_IUpdateInstaller(iface), onProgressChanged, onCompleted, state, retval);
}

static HRESULT WINAPI update_installer_BeginUninstall( IUpdateInstaller *iface, IUnknown *onProgressChanged,
        IUnknown *onCompleted, VARIANT state, IInstallationJob **retval )
{
    TRACE("(%p, %p, %p, %p)\n", iface, onProgressChanged, onCompleted, retval);
    return start_install_job(impl_from_IUpdateInstaller(iface), onProgressChanged, onCompleted, state, retval);
}

static HRESULT WINAPI update_installer_EndInstall( IUpdateInstaller *iface, IInstallationJob *value,
        IInstallationResult **retval )
{
    OperationResultCode code = orcSucceeded;
    TRACE("(%p, %p, %p)\n", iface, value, retval);
    if (!value) return E_INVALIDARG;
    if (value->lpVtbl == &inst_job_vtbl && impl_from_IInstallationJob(value)->aborted)
        code = orcAborted;
    return create_install_result(code, retval);
}

static HRESULT WINAPI update_installer_EndUninstall( IUpdateInstaller *iface, IInstallationJob *value,
        IInstallationResult **retval )
{
    OperationResultCode code = orcSucceeded;
    TRACE("(%p, %p, %p)\n", iface, value, retval);
    if (!value) return E_INVALIDARG;
    if (value->lpVtbl == &inst_job_vtbl && impl_from_IInstallationJob(value)->aborted)
        code = orcAborted;
    return create_install_result(code, retval);
}

static HRESULT WINAPI update_installer_Install( IUpdateInstaller *iface, IInstallationResult **retval )
{
    TRACE("(%p, %p)\n", iface, retval);
    return create_install_result(orcSucceeded, retval);
}

static HRESULT WINAPI update_installer_RunWizard( IUpdateInstaller *iface, BSTR dialogTitle,
        IInstallationResult **retval )
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_w(dialogTitle), retval);
    return create_install_result(orcSucceeded, retval);
}

static HRESULT WINAPI update_installer_get_IsBusy( IUpdateInstaller *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_FALSE;
    return S_OK;
}

static HRESULT WINAPI update_installer_Uninstall( IUpdateInstaller *iface, IInstallationResult **retval )
{
    TRACE("(%p, %p)\n", iface, retval);
    return create_install_result(orcSucceeded, retval);
}

static HRESULT WINAPI update_installer_get_AllowSourcePrompts( IUpdateInstaller *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateInstaller(iface)->allow_source_prompts;
    return S_OK;
}

static HRESULT WINAPI update_installer_put_AllowSourcePrompts( IUpdateInstaller *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateInstaller(iface)->allow_source_prompts = value;
    return S_OK;
}

static HRESULT WINAPI update_installer_get_RebootRequiredBeforeInstallation( IUpdateInstaller *iface,
        VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_FALSE;
    return S_OK;
}

static const struct IUpdateInstallerVtbl update_installer_vtbl =
{
    update_installer_QueryInterface,
    update_installer_AddRef,
    update_installer_Release,
    update_installer_GetTypeInfoCount,
    update_installer_GetTypeInfo,
    update_installer_GetIDsOfNames,
    update_installer_Invoke,
    update_installer_get_ClientApplicationID,
    update_installer_put_ClientApplicationID,
    update_installer_get_IsForced,
    update_installer_put_IsForced,
    update_installer_get_ParentHwnd,
    update_installer_put_ParentHwnd,
    update_installer_put_ParentWindow,
    update_installer_get_ParentWindow,
    update_installer_get_Updates,
    update_installer_put_Updates,
    update_installer_BeginInstall,
    update_installer_BeginUninstall,
    update_installer_EndInstall,
    update_installer_EndUninstall,
    update_installer_Install,
    update_installer_RunWizard,
    update_installer_get_IsBusy,
    update_installer_Uninstall,
    update_installer_get_AllowSourcePrompts,
    update_installer_put_AllowSourcePrompts,
    update_installer_get_RebootRequiredBeforeInstallation
};

HRESULT UpdateInstaller_create( LPVOID *ppObj )
{
    update_installer *installer;

    TRACE("(%p)\n", ppObj);

    installer = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*installer) );
    if (!installer) return E_OUTOFMEMORY;

    installer->IUpdateInstaller_iface.lpVtbl = &update_installer_vtbl;
    installer->refs = 1;
    installer->allow_source_prompts = VARIANT_TRUE;

    *ppObj = &installer->IUpdateInstaller_iface;

    TRACE("returning iface %p\n", *ppObj);
    return S_OK;
}
