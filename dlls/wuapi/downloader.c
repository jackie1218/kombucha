/*
 * IUpdateDownloader implementation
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
#include "initguid.h"
#include "wuapi.h"
#include "wuapi_private.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wuapi);

/* ---- IUpdateDownloadResult ---- */

struct update_download_result
{
    IUpdateDownloadResult IUpdateDownloadResult_iface;
    LONG refs;
    HRESULT hresult;
    OperationResultCode result_code;
};

static inline struct update_download_result *impl_from_IUpdateDownloadResult( IUpdateDownloadResult *iface )
{
    return CONTAINING_RECORD(iface, struct update_download_result, IUpdateDownloadResult_iface);
}

static HRESULT WINAPI upd_dl_res_QI( IUpdateDownloadResult *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IUpdateDownloadResult) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IUpdateDownloadResult_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI upd_dl_res_AddRef( IUpdateDownloadResult *iface ) { return InterlockedIncrement(&impl_from_IUpdateDownloadResult(iface)->refs); }
static ULONG WINAPI upd_dl_res_Release( IUpdateDownloadResult *iface )
{
    struct update_download_result *impl = impl_from_IUpdateDownloadResult(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI upd_dl_res_GetTypeInfoCount( IUpdateDownloadResult *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_dl_res_GetTypeInfo( IUpdateDownloadResult *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_dl_res_GetIDsOfNames( IUpdateDownloadResult *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI upd_dl_res_Invoke( IUpdateDownloadResult *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI upd_dl_res_get_HResult( IUpdateDownloadResult *iface, LONG *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateDownloadResult(iface)->hresult;
    return S_OK;
}

static HRESULT WINAPI upd_dl_res_get_ResultCode( IUpdateDownloadResult *iface, OperationResultCode *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateDownloadResult(iface)->result_code;
    return S_OK;
}

static const struct IUpdateDownloadResultVtbl upd_dl_res_vtbl =
{
    upd_dl_res_QI, upd_dl_res_AddRef, upd_dl_res_Release,
    upd_dl_res_GetTypeInfoCount, upd_dl_res_GetTypeInfo, upd_dl_res_GetIDsOfNames, upd_dl_res_Invoke,
    upd_dl_res_get_HResult, upd_dl_res_get_ResultCode
};

static HRESULT create_update_download_result( OperationResultCode code, IUpdateDownloadResult **out )
{
    struct update_download_result *impl;
    if (!out) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IUpdateDownloadResult_iface.lpVtbl = &upd_dl_res_vtbl;
    impl->refs = 1;
    impl->hresult = S_OK;
    impl->result_code = code;
    *out = &impl->IUpdateDownloadResult_iface;
    return S_OK;
}

/* ---- IDownloadResult ---- */

struct download_result
{
    IDownloadResult IDownloadResult_iface;
    LONG refs;
    OperationResultCode result_code;
};

static inline struct download_result *impl_from_IDownloadResult( IDownloadResult *iface )
{
    return CONTAINING_RECORD(iface, struct download_result, IDownloadResult_iface);
}

static HRESULT WINAPI dl_res_QI( IDownloadResult *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IDownloadResult) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IDownloadResult_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dl_res_AddRef( IDownloadResult *iface ) { return InterlockedIncrement(&impl_from_IDownloadResult(iface)->refs); }
static ULONG WINAPI dl_res_Release( IDownloadResult *iface )
{
    struct download_result *impl = impl_from_IDownloadResult(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI dl_res_GetTypeInfoCount( IDownloadResult *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_res_GetTypeInfo( IDownloadResult *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_res_GetIDsOfNames( IDownloadResult *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_res_Invoke( IDownloadResult *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI dl_res_get_HResult( IDownloadResult *iface, LONG *retval )
{
    if (!retval) return E_POINTER;
    *retval = S_OK;
    return S_OK;
}

static HRESULT WINAPI dl_res_get_ResultCode( IDownloadResult *iface, OperationResultCode *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IDownloadResult(iface)->result_code;
    return S_OK;
}

static HRESULT WINAPI dl_res_GetUpdateResult( IDownloadResult *iface, LONG updateIndex, IUpdateDownloadResult **retval )
{
    if (updateIndex < 0) return E_INVALIDARG;
    return create_update_download_result(impl_from_IDownloadResult(iface)->result_code, retval);
}

static const struct IDownloadResultVtbl dl_res_vtbl =
{
    dl_res_QI, dl_res_AddRef, dl_res_Release,
    dl_res_GetTypeInfoCount, dl_res_GetTypeInfo, dl_res_GetIDsOfNames, dl_res_Invoke,
    dl_res_get_HResult, dl_res_get_ResultCode, dl_res_GetUpdateResult
};

static HRESULT create_download_result( OperationResultCode code, IDownloadResult **out )
{
    struct download_result *impl;
    if (!out) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IDownloadResult_iface.lpVtbl = &dl_res_vtbl;
    impl->refs = 1;
    impl->result_code = code;
    *out = &impl->IDownloadResult_iface;
    return S_OK;
}

/* ---- IDownloadProgress & Callback Args ---- */

struct download_progress
{
    IDownloadProgress IDownloadProgress_iface;
    LONG refs;
    LONG percent;
};

static inline struct download_progress *impl_from_IDownloadProgress( IDownloadProgress *iface )
{
    return CONTAINING_RECORD(iface, struct download_progress, IDownloadProgress_iface);
}

static HRESULT WINAPI dl_prog_QI( IDownloadProgress *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IDownloadProgress) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IDownloadProgress_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dl_prog_AddRef( IDownloadProgress *iface ) { return InterlockedIncrement(&impl_from_IDownloadProgress(iface)->refs); }
static ULONG WINAPI dl_prog_Release( IDownloadProgress *iface )
{
    struct download_progress *impl = impl_from_IDownloadProgress(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI dl_prog_GetTypeInfoCount( IDownloadProgress *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_GetTypeInfo( IDownloadProgress *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_GetIDsOfNames( IDownloadProgress *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_Invoke( IDownloadProgress *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI dl_prog_get_CurrentUpdateBytesDownloaded( IDownloadProgress *iface, DECIMAL *retval )
{
    if (!retval) return E_POINTER;
    memset(retval, 0, sizeof(*retval));
    return S_OK;
}

static HRESULT WINAPI dl_prog_get_CurrentUpdateBytesToDownload( IDownloadProgress *iface, DECIMAL *retval )
{
    if (!retval) return E_POINTER;
    memset(retval, 0, sizeof(*retval));
    return S_OK;
}

static HRESULT WINAPI dl_prog_get_CurrentUpdateIndex( IDownloadProgress *iface, LONG *retval )
{
    if (!retval) return E_POINTER;
    *retval = 0;
    return S_OK;
}

static HRESULT WINAPI dl_prog_get_PercentComplete( IDownloadProgress *iface, LONG *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IDownloadProgress(iface)->percent;
    return S_OK;
}

static HRESULT WINAPI dl_prog_get_TotalBytesDownloaded( IDownloadProgress *iface, DECIMAL *retval )
{
    if (!retval) return E_POINTER;
    memset(retval, 0, sizeof(*retval));
    return S_OK;
}

static HRESULT WINAPI dl_prog_get_TotalBytesToDownload( IDownloadProgress *iface, DECIMAL *retval )
{
    if (!retval) return E_POINTER;
    memset(retval, 0, sizeof(*retval));
    return S_OK;
}

static HRESULT WINAPI dl_prog_GetUpdateResult( IDownloadProgress *iface, LONG updateIndex, IUpdateDownloadResult **retval )
{
    if (updateIndex < 0) return E_INVALIDARG;
    return create_update_download_result(orcSucceeded, retval);
}

static HRESULT WINAPI dl_prog_get_CurrentUpdateDownloadPhase( IDownloadProgress *iface, DownloadPhase *retval )
{
    if (!retval) return E_POINTER;
    *retval = dphVerifying;
    return S_OK;
}

static HRESULT WINAPI dl_prog_get_CurrentUpdatePercentComplete( IDownloadProgress *iface, LONG *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IDownloadProgress(iface)->percent;
    return S_OK;
}

static const struct IDownloadProgressVtbl dl_prog_vtbl =
{
    dl_prog_QI, dl_prog_AddRef, dl_prog_Release,
    dl_prog_GetTypeInfoCount, dl_prog_GetTypeInfo, dl_prog_GetIDsOfNames, dl_prog_Invoke,
    dl_prog_get_CurrentUpdateBytesDownloaded,
    dl_prog_get_CurrentUpdateBytesToDownload,
    dl_prog_get_CurrentUpdateIndex,
    dl_prog_get_PercentComplete,
    dl_prog_get_TotalBytesDownloaded,
    dl_prog_get_TotalBytesToDownload,
    dl_prog_GetUpdateResult,
    dl_prog_get_CurrentUpdateDownloadPhase,
    dl_prog_get_CurrentUpdatePercentComplete
};

static HRESULT create_download_progress( LONG percent, IDownloadProgress **out )
{
    struct download_progress *impl;
    if (!out) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IDownloadProgress_iface.lpVtbl = &dl_prog_vtbl;
    impl->refs = 1;
    impl->percent = percent;
    *out = &impl->IDownloadProgress_iface;
    return S_OK;
}

struct dl_progress_args
{
    IDownloadProgressChangedCallbackArgs IDownloadProgressChangedCallbackArgs_iface;
    LONG refs;
    IDownloadProgress *progress;
};

static inline struct dl_progress_args *impl_from_dl_progress_args( IDownloadProgressChangedCallbackArgs *iface )
{
    return CONTAINING_RECORD(iface, struct dl_progress_args, IDownloadProgressChangedCallbackArgs_iface);
}

static HRESULT WINAPI dl_prog_args_QI( IDownloadProgressChangedCallbackArgs *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IDownloadProgressChangedCallbackArgs) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IDownloadProgressChangedCallbackArgs_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dl_prog_args_AddRef( IDownloadProgressChangedCallbackArgs *iface ) { return InterlockedIncrement(&impl_from_dl_progress_args(iface)->refs); }
static ULONG WINAPI dl_prog_args_Release( IDownloadProgressChangedCallbackArgs *iface )
{
    struct dl_progress_args *impl = impl_from_dl_progress_args(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        if (impl->progress) IDownloadProgress_Release(impl->progress);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}
static HRESULT WINAPI dl_prog_args_GetTypeInfoCount( IDownloadProgressChangedCallbackArgs *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_args_GetTypeInfo( IDownloadProgressChangedCallbackArgs *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_args_GetIDsOfNames( IDownloadProgressChangedCallbackArgs *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_args_Invoke( IDownloadProgressChangedCallbackArgs *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_prog_args_get_Progress( IDownloadProgressChangedCallbackArgs *iface, IDownloadProgress **retval )
{
    struct dl_progress_args *impl = impl_from_dl_progress_args(iface);
    if (!retval) return E_POINTER;
    *retval = impl->progress;
    if (*retval) IDownloadProgress_AddRef(*retval);
    return S_OK;
}

static const struct IDownloadProgressChangedCallbackArgsVtbl dl_prog_args_vtbl =
{
    dl_prog_args_QI, dl_prog_args_AddRef, dl_prog_args_Release,
    dl_prog_args_GetTypeInfoCount, dl_prog_args_GetTypeInfo, dl_prog_args_GetIDsOfNames, dl_prog_args_Invoke,
    dl_prog_args_get_Progress
};

struct dl_completed_args
{
    IDownloadCompletedCallbackArgs IDownloadCompletedCallbackArgs_iface;
    LONG refs;
};

static inline struct dl_completed_args *impl_from_dl_completed_args( IDownloadCompletedCallbackArgs *iface )
{
    return CONTAINING_RECORD(iface, struct dl_completed_args, IDownloadCompletedCallbackArgs_iface);
}
static HRESULT WINAPI dl_comp_args_QI( IDownloadCompletedCallbackArgs *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IDownloadCompletedCallbackArgs) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IDownloadCompletedCallbackArgs_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dl_comp_args_AddRef( IDownloadCompletedCallbackArgs *iface ) { return InterlockedIncrement(&impl_from_dl_completed_args(iface)->refs); }
static ULONG WINAPI dl_comp_args_Release( IDownloadCompletedCallbackArgs *iface )
{
    struct dl_completed_args *impl = impl_from_dl_completed_args(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}
static HRESULT WINAPI dl_comp_args_GetTypeInfoCount( IDownloadCompletedCallbackArgs *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_comp_args_GetTypeInfo( IDownloadCompletedCallbackArgs *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_comp_args_GetIDsOfNames( IDownloadCompletedCallbackArgs *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_comp_args_Invoke( IDownloadCompletedCallbackArgs *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static const struct IDownloadCompletedCallbackArgsVtbl dl_comp_args_vtbl =
{
    dl_comp_args_QI, dl_comp_args_AddRef, dl_comp_args_Release,
    dl_comp_args_GetTypeInfoCount, dl_comp_args_GetTypeInfo, dl_comp_args_GetIDsOfNames, dl_comp_args_Invoke
};

/* ---- IDownloadJob ---- */

struct download_job
{
    IDownloadJob IDownloadJob_iface;
    LONG refs;
    VARIANT state;
    IUpdateCollection *updates;
    BOOL aborted;
};

static inline struct download_job *impl_from_IDownloadJob( IDownloadJob *iface )
{
    return CONTAINING_RECORD(iface, struct download_job, IDownloadJob_iface);
}

static HRESULT WINAPI dl_job_QI( IDownloadJob *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_IDownloadJob) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        IDownloadJob_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dl_job_AddRef( IDownloadJob *iface ) { return InterlockedIncrement(&impl_from_IDownloadJob(iface)->refs); }
static ULONG WINAPI dl_job_Release( IDownloadJob *iface )
{
    struct download_job *impl = impl_from_IDownloadJob(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        VariantClear(&impl->state);
        if (impl->updates) IUpdateCollection_Release(impl->updates);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}
static HRESULT WINAPI dl_job_GetTypeInfoCount( IDownloadJob *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_job_GetTypeInfo( IDownloadJob *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_job_GetIDsOfNames( IDownloadJob *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI dl_job_Invoke( IDownloadJob *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI dl_job_get_AsyncState( IDownloadJob *iface, VARIANT *retval )
{
    if (!retval) return E_POINTER;
    VariantInit(retval);
    return VariantCopy(retval, &impl_from_IDownloadJob(iface)->state);
}

static HRESULT WINAPI dl_job_get_IsCompleted( IDownloadJob *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_TRUE;
    return S_OK;
}

static HRESULT WINAPI dl_job_get_Updates( IDownloadJob *iface, IUpdateCollection **retval )
{
    struct download_job *impl = impl_from_IDownloadJob(iface);
    if (!retval) return E_POINTER;
    if (impl->updates)
    {
        *retval = impl->updates;
        IUpdateCollection_AddRef(*retval);
        return S_OK;
    }
    return UpdateCollection_create((LPVOID *)retval);
}

static HRESULT WINAPI dl_job_CleanUp( IDownloadJob *iface ) { return S_OK; }

static HRESULT WINAPI dl_job_GetProgress( IDownloadJob *iface, IDownloadProgress **retval )
{
    return create_download_progress(100, retval);
}

static HRESULT WINAPI dl_job_RequestAbort( IDownloadJob *iface )
{
    impl_from_IDownloadJob(iface)->aborted = TRUE;
    return S_OK;
}

static const struct IDownloadJobVtbl dl_job_vtbl =
{
    dl_job_QI, dl_job_AddRef, dl_job_Release,
    dl_job_GetTypeInfoCount, dl_job_GetTypeInfo, dl_job_GetIDsOfNames, dl_job_Invoke,
    dl_job_get_AsyncState, dl_job_get_IsCompleted, dl_job_get_Updates,
    dl_job_CleanUp, dl_job_GetProgress, dl_job_RequestAbort
};

/* ---- IUpdateDownloader ---- */

typedef struct _update_downloader
{
    IUpdateDownloader IUpdateDownloader_iface;
    LONG refs;
    BSTR client_app_id;
    VARIANT_BOOL is_forced;
    DownloadPriority priority;
    IUpdateCollection *updates;
} update_downloader;

static inline update_downloader *impl_from_IUpdateDownloader( IUpdateDownloader *iface )
{
    return CONTAINING_RECORD(iface, update_downloader, IUpdateDownloader_iface);
}

static ULONG WINAPI update_downloader_AddRef( IUpdateDownloader *iface )
{
    update_downloader *This = impl_from_IUpdateDownloader( iface );
    return InterlockedIncrement( &This->refs );
}

static ULONG WINAPI update_downloader_Release( IUpdateDownloader *iface )
{
    update_downloader *This = impl_from_IUpdateDownloader( iface );
    LONG refs = InterlockedDecrement( &This->refs );
    if (!refs)
    {
        TRACE("destroying %p\n", This);
        SysFreeString( This->client_app_id );
        if (This->updates) IUpdateCollection_Release( This->updates );
        HeapFree( GetProcessHeap(), 0, This );
    }
    return refs;
}

static HRESULT WINAPI update_downloader_QueryInterface( IUpdateDownloader *iface, REFIID riid, void **ppvObject )
{
    update_downloader *This = impl_from_IUpdateDownloader( iface );

    TRACE("%p %s %p\n", This, debugstr_guid( riid ), ppvObject );

    if (!ppvObject) return E_POINTER;

    if ( IsEqualGUID( riid, &IID_IUpdateDownloader ) ||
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
    IUpdateDownloader_AddRef( iface );
    return S_OK;
}

static HRESULT WINAPI update_downloader_GetTypeInfoCount( IUpdateDownloader *iface, UINT *pctinfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_downloader_GetTypeInfo( IUpdateDownloader *iface, UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_downloader_GetIDsOfNames( IUpdateDownloader *iface, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId ) { return E_NOTIMPL; }
static HRESULT WINAPI update_downloader_Invoke( IUpdateDownloader *iface, DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr ) { return E_NOTIMPL; }

static HRESULT WINAPI update_downloader_get_IsForced( IUpdateDownloader *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateDownloader(iface)->is_forced;
    return S_OK;
}

static HRESULT WINAPI update_downloader_put_IsForced( IUpdateDownloader *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateDownloader(iface)->is_forced = value;
    return S_OK;
}

static HRESULT WINAPI update_downloader_get_ClientApplicationID( IUpdateDownloader *iface, BSTR *retval )
{
    update_downloader *This = impl_from_IUpdateDownloader(iface);
    if (!retval) return E_POINTER;
    *retval = SysAllocString(This->client_app_id ? This->client_app_id : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_downloader_put_ClientApplicationID( IUpdateDownloader *iface, BSTR value )
{
    update_downloader *This = impl_from_IUpdateDownloader(iface);
    BSTR copy = value ? SysAllocString(value) : NULL;
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString(This->client_app_id);
    This->client_app_id = copy;
    return S_OK;
}

static HRESULT WINAPI update_downloader_get_Priority( IUpdateDownloader *iface, DownloadPriority *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateDownloader(iface)->priority;
    return S_OK;
}

static HRESULT WINAPI update_downloader_put_Priority( IUpdateDownloader *iface, DownloadPriority value )
{
    impl_from_IUpdateDownloader(iface)->priority = value;
    return S_OK;
}

static HRESULT WINAPI update_downloader_get_Updates( IUpdateDownloader *iface, IUpdateCollection **retval )
{
    update_downloader *This = impl_from_IUpdateDownloader(iface);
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

static HRESULT WINAPI update_downloader_put_Updates( IUpdateDownloader *iface, IUpdateCollection *value )
{
    update_downloader *This = impl_from_IUpdateDownloader(iface);
    if (value) IUpdateCollection_AddRef(value);
    if (This->updates) IUpdateCollection_Release(This->updates);
    This->updates = value;
    return S_OK;
}

static HRESULT WINAPI update_downloader_BeginDownload( IUpdateDownloader *iface,
        IUnknown *onProgressChanged, IUnknown *onCompleted, VARIANT state, IDownloadJob **retval )
{
    update_downloader *This = impl_from_IUpdateDownloader(iface);
    struct download_job *job;

    TRACE("(%p, %p, %p, %p)\n", iface, onProgressChanged, onCompleted, retval);

    if (!retval) return E_POINTER;
    *retval = NULL;

    job = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*job));
    if (!job) return E_OUTOFMEMORY;
    job->IDownloadJob_iface.lpVtbl = &dl_job_vtbl;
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
        IDownloadProgressChangedCallback *cb = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(onProgressChanged, &IID_IDownloadProgressChangedCallback, (void **)&cb)))
        {
            struct dl_progress_args *args = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*args));
            if (args)
            {
                args->IDownloadProgressChangedCallbackArgs_iface.lpVtbl = &dl_prog_args_vtbl;
                args->refs = 1;
                create_download_progress(100, &args->progress);
                IDownloadProgressChangedCallback_Invoke(cb, &job->IDownloadJob_iface,
                        &args->IDownloadProgressChangedCallbackArgs_iface);
                IDownloadProgressChangedCallbackArgs_Release(&args->IDownloadProgressChangedCallbackArgs_iface);
            }
            IDownloadProgressChangedCallback_Release(cb);
        }
    }

    if (onCompleted)
    {
        IDownloadCompletedCallback *cb = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(onCompleted, &IID_IDownloadCompletedCallback, (void **)&cb)))
        {
            struct dl_completed_args *args = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*args));
            if (args)
            {
                args->IDownloadCompletedCallbackArgs_iface.lpVtbl = &dl_comp_args_vtbl;
                args->refs = 1;
                IDownloadCompletedCallback_Invoke(cb, &job->IDownloadJob_iface,
                        &args->IDownloadCompletedCallbackArgs_iface);
                IDownloadCompletedCallbackArgs_Release(&args->IDownloadCompletedCallbackArgs_iface);
            }
            IDownloadCompletedCallback_Release(cb);
        }
    }

    *retval = &job->IDownloadJob_iface;
    return S_OK;
}

static HRESULT WINAPI update_downloader_Download( IUpdateDownloader *iface, IDownloadResult **retval )
{
    TRACE("(%p, %p)\n", iface, retval);
    return create_download_result(orcSucceeded, retval);
}

static HRESULT WINAPI update_downloader_EndDownload( IUpdateDownloader *iface,
        IDownloadJob *value, IDownloadResult **retval )
{
    OperationResultCode code = orcSucceeded;

    TRACE("(%p, %p, %p)\n", iface, value, retval);
    if (!value) return E_INVALIDARG;
    if (value->lpVtbl == &dl_job_vtbl && impl_from_IDownloadJob(value)->aborted)
        code = orcAborted;
    return create_download_result(code, retval);
}

static const struct IUpdateDownloaderVtbl update_downloader_vtbl =
{
    update_downloader_QueryInterface,
    update_downloader_AddRef,
    update_downloader_Release,
    update_downloader_GetTypeInfoCount,
    update_downloader_GetTypeInfo,
    update_downloader_GetIDsOfNames,
    update_downloader_Invoke,
    update_downloader_get_ClientApplicationID,
    update_downloader_put_ClientApplicationID,
    update_downloader_get_IsForced,
    update_downloader_put_IsForced,
    update_downloader_get_Priority,
    update_downloader_put_Priority,
    update_downloader_get_Updates,
    update_downloader_put_Updates,
    update_downloader_BeginDownload,
    update_downloader_Download,
    update_downloader_EndDownload
};

HRESULT UpdateDownloader_create( LPVOID *ppObj )
{
    update_downloader *downloader;

    TRACE("(%p)\n", ppObj);

    downloader = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*downloader) );
    if (!downloader) return E_OUTOFMEMORY;

    downloader->IUpdateDownloader_iface.lpVtbl = &update_downloader_vtbl;
    downloader->refs = 1;
    downloader->priority = dpNormal;

    *ppObj = &downloader->IUpdateDownloader_iface;

    TRACE("returning iface %p\n", *ppObj);
    return S_OK;
}
