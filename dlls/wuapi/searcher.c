/*
 * IUpdateSearcher / IUpdateSearcher2 / IUpdateSearcher3 implementation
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

/* ---- ISearchResult ---- */

struct search_result
{
    ISearchResult ISearchResult_iface;
    LONG refs;
    OperationResultCode result_code;
};

static inline struct search_result *impl_from_ISearchResult( ISearchResult *iface )
{
    return CONTAINING_RECORD(iface, struct search_result, ISearchResult_iface);
}

static HRESULT WINAPI search_result_QueryInterface( ISearchResult *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_ISearchResult) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        ISearchResult_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI search_result_AddRef( ISearchResult *iface )
{
    return InterlockedIncrement(&impl_from_ISearchResult(iface)->refs);
}

static ULONG WINAPI search_result_Release( ISearchResult *iface )
{
    struct search_result *impl = impl_from_ISearchResult(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}

static HRESULT WINAPI search_result_GetTypeInfoCount( ISearchResult *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI search_result_GetTypeInfo( ISearchResult *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI search_result_GetIDsOfNames( ISearchResult *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI search_result_Invoke( ISearchResult *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI search_result_get_ResultCode( ISearchResult *iface, OperationResultCode *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_ISearchResult(iface)->result_code;
    return S_OK;
}

static HRESULT WINAPI search_result_get_RootCategories( ISearchResult *iface, ICategoryCollection **retval )
{
    return CategoryCollection_create((LPVOID *)retval);
}

static HRESULT WINAPI search_result_get_Updates( ISearchResult *iface, IUpdateCollection **retval )
{
    return UpdateCollection_create((LPVOID *)retval);
}

static HRESULT WINAPI search_result_get_Warnings( ISearchResult *iface, IUpdateExceptionCollection **retval )
{
    return UpdateExceptionCollection_create((LPVOID *)retval);
}

static const struct ISearchResultVtbl search_result_vtbl =
{
    search_result_QueryInterface,
    search_result_AddRef,
    search_result_Release,
    search_result_GetTypeInfoCount,
    search_result_GetTypeInfo,
    search_result_GetIDsOfNames,
    search_result_Invoke,
    search_result_get_ResultCode,
    search_result_get_RootCategories,
    search_result_get_Updates,
    search_result_get_Warnings
};

HRESULT SearchResult_create( ISearchResult **ppObj )
{
    struct search_result *impl;
    if (!ppObj) return E_POINTER;
    impl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->ISearchResult_iface.lpVtbl = &search_result_vtbl;
    impl->refs = 1;
    impl->result_code = orcSucceeded;
    *ppObj = &impl->ISearchResult_iface;
    return S_OK;
}

/* ---- ISearchCompletedCallbackArgs ---- */

struct search_completed_args
{
    ISearchCompletedCallbackArgs ISearchCompletedCallbackArgs_iface;
    LONG refs;
};

static inline struct search_completed_args *impl_from_ISearchCompletedCallbackArgs( ISearchCompletedCallbackArgs *iface )
{
    return CONTAINING_RECORD(iface, struct search_completed_args, ISearchCompletedCallbackArgs_iface);
}

static HRESULT WINAPI search_cb_args_QI( ISearchCompletedCallbackArgs *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_ISearchCompletedCallbackArgs) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        ISearchCompletedCallbackArgs_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI search_cb_args_AddRef( ISearchCompletedCallbackArgs *iface )
{
    return InterlockedIncrement(&impl_from_ISearchCompletedCallbackArgs(iface)->refs);
}

static ULONG WINAPI search_cb_args_Release( ISearchCompletedCallbackArgs *iface )
{
    struct search_completed_args *impl = impl_from_ISearchCompletedCallbackArgs(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs) HeapFree(GetProcessHeap(), 0, impl);
    return refs;
}

static HRESULT WINAPI search_cb_args_GetTypeInfoCount( ISearchCompletedCallbackArgs *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI search_cb_args_GetTypeInfo( ISearchCompletedCallbackArgs *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI search_cb_args_GetIDsOfNames( ISearchCompletedCallbackArgs *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI search_cb_args_Invoke( ISearchCompletedCallbackArgs *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static const struct ISearchCompletedCallbackArgsVtbl search_cb_args_vtbl =
{
    search_cb_args_QI,
    search_cb_args_AddRef,
    search_cb_args_Release,
    search_cb_args_GetTypeInfoCount,
    search_cb_args_GetTypeInfo,
    search_cb_args_GetIDsOfNames,
    search_cb_args_Invoke
};

/* ---- ISearchJob ---- */

struct search_job
{
    ISearchJob ISearchJob_iface;
    LONG refs;
    VARIANT state;
    BOOL aborted;
};

static inline struct search_job *impl_from_ISearchJob( ISearchJob *iface )
{
    return CONTAINING_RECORD(iface, struct search_job, ISearchJob_iface);
}

static HRESULT WINAPI search_job_QI( ISearchJob *iface, REFIID riid, void **ppv )
{
    if (!ppv) return E_POINTER;
    if (IsEqualGUID(riid, &IID_ISearchJob) || IsEqualGUID(riid, &IID_IDispatch) || IsEqualGUID(riid, &IID_IUnknown))
    {
        *ppv = iface;
        ISearchJob_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI search_job_AddRef( ISearchJob *iface )
{
    return InterlockedIncrement(&impl_from_ISearchJob(iface)->refs);
}

static ULONG WINAPI search_job_Release( ISearchJob *iface )
{
    struct search_job *impl = impl_from_ISearchJob(iface);
    LONG refs = InterlockedDecrement(&impl->refs);
    if (!refs)
    {
        VariantClear(&impl->state);
        HeapFree(GetProcessHeap(), 0, impl);
    }
    return refs;
}

static HRESULT WINAPI search_job_GetTypeInfoCount( ISearchJob *iface, UINT *p ) { return E_NOTIMPL; }
static HRESULT WINAPI search_job_GetTypeInfo( ISearchJob *iface, UINT t, LCID l, ITypeInfo **p ) { return E_NOTIMPL; }
static HRESULT WINAPI search_job_GetIDsOfNames( ISearchJob *iface, REFIID r, LPOLESTR *n, UINT c, LCID l, DISPID *d ) { return E_NOTIMPL; }
static HRESULT WINAPI search_job_Invoke( ISearchJob *iface, DISPID d, REFIID r, LCID l, WORD f, DISPPARAMS *p, VARIANT *v, EXCEPINFO *e, UINT *a ) { return E_NOTIMPL; }

static HRESULT WINAPI search_job_get_AsyncState( ISearchJob *iface, VARIANT *retval )
{
    struct search_job *impl = impl_from_ISearchJob(iface);
    if (!retval) return E_POINTER;
    VariantInit(retval);
    return VariantCopy(retval, &impl->state);
}

static HRESULT WINAPI search_job_get_IsCompleted( ISearchJob *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = VARIANT_TRUE;
    return S_OK;
}

static HRESULT WINAPI search_job_CleanUp( ISearchJob *iface )
{
    return S_OK;
}

static HRESULT WINAPI search_job_RequestAbort( ISearchJob *iface )
{
    impl_from_ISearchJob(iface)->aborted = TRUE;
    return S_OK;
}

static const struct ISearchJobVtbl search_job_vtbl =
{
    search_job_QI,
    search_job_AddRef,
    search_job_Release,
    search_job_GetTypeInfoCount,
    search_job_GetTypeInfo,
    search_job_GetIDsOfNames,
    search_job_Invoke,
    search_job_get_AsyncState,
    search_job_get_IsCompleted,
    search_job_CleanUp,
    search_job_RequestAbort
};

/* ---- IUpdateSearcher3 ---- */

typedef struct _update_searcher
{
    IUpdateSearcher3 IUpdateSearcher3_iface;
    LONG refs;
    VARIANT_BOOL can_auto_upgrade;
    VARIANT_BOOL include_superseded;
    VARIANT_BOOL online;
    VARIANT_BOOL ignore_download_priority;
    ServerSelection server_selection;
    SearchScope search_scope;
    BSTR client_app_id;
    BSTR service_id;
} update_searcher;

static inline update_searcher *impl_from_IUpdateSearcher3( IUpdateSearcher3 *iface )
{
    return CONTAINING_RECORD(iface, update_searcher, IUpdateSearcher3_iface);
}

static ULONG WINAPI update_searcher_AddRef( IUpdateSearcher3 *iface )
{
    update_searcher *This = impl_from_IUpdateSearcher3( iface );
    return InterlockedIncrement( &This->refs );
}

static ULONG WINAPI update_searcher_Release( IUpdateSearcher3 *iface )
{
    update_searcher *This = impl_from_IUpdateSearcher3( iface );
    LONG refs = InterlockedDecrement( &This->refs );
    if (!refs)
    {
        TRACE("destroying %p\n", This);
        SysFreeString( This->client_app_id );
        SysFreeString( This->service_id );
        HeapFree( GetProcessHeap(), 0, This );
    }
    return refs;
}

static HRESULT WINAPI update_searcher_QueryInterface( IUpdateSearcher3 *iface, REFIID riid, void **ppvObject )
{
    update_searcher *This = impl_from_IUpdateSearcher3( iface );

    TRACE("%p %s %p\n", This, debugstr_guid( riid ), ppvObject );

    if (!ppvObject) return E_POINTER;

    if ( IsEqualGUID( riid, &IID_IUpdateSearcher3 ) ||
         IsEqualGUID( riid, &IID_IUpdateSearcher2 ) ||
         IsEqualGUID( riid, &IID_IUpdateSearcher ) ||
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
    IUpdateSearcher3_AddRef( iface );
    return S_OK;
}

static HRESULT WINAPI update_searcher_GetTypeInfoCount( IUpdateSearcher3 *iface, UINT *pctinfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_searcher_GetTypeInfo( IUpdateSearcher3 *iface, UINT iTInfo, LCID lcid, ITypeInfo **ppTInfo ) { return E_NOTIMPL; }
static HRESULT WINAPI update_searcher_GetIDsOfNames( IUpdateSearcher3 *iface, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId ) { return E_NOTIMPL; }
static HRESULT WINAPI update_searcher_Invoke( IUpdateSearcher3 *iface, DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr ) { return E_NOTIMPL; }

static HRESULT WINAPI update_searcher_get_CanAutomaticallyUpgradeService( IUpdateSearcher3 *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateSearcher3(iface)->can_auto_upgrade;
    return S_OK;
}

static HRESULT WINAPI update_searcher_put_CanAutomaticallyUpgradeService( IUpdateSearcher3 *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateSearcher3(iface)->can_auto_upgrade = value;
    return S_OK;
}

static HRESULT WINAPI update_searcher_get_ClientApplicationID( IUpdateSearcher3 *iface, BSTR *retval )
{
    update_searcher *This = impl_from_IUpdateSearcher3(iface);
    if (!retval) return E_POINTER;
    *retval = SysAllocString(This->client_app_id ? This->client_app_id : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_searcher_put_ClientApplicationID( IUpdateSearcher3 *iface, BSTR value )
{
    update_searcher *This = impl_from_IUpdateSearcher3(iface);
    BSTR copy = value ? SysAllocString(value) : NULL;
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString(This->client_app_id);
    This->client_app_id = copy;
    return S_OK;
}

static HRESULT WINAPI update_searcher_get_IncludePotentiallySupersededUpdates( IUpdateSearcher3 *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateSearcher3(iface)->include_superseded;
    return S_OK;
}

static HRESULT WINAPI update_searcher_put_IncludePotentiallySupersededUpdates( IUpdateSearcher3 *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateSearcher3(iface)->include_superseded = value;
    return S_OK;
}

static HRESULT WINAPI update_searcher_get_ServerSelection( IUpdateSearcher3 *iface, ServerSelection *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateSearcher3(iface)->server_selection;
    return S_OK;
}

static HRESULT WINAPI update_searcher_put_ServerSelection( IUpdateSearcher3 *iface, ServerSelection value )
{
    impl_from_IUpdateSearcher3(iface)->server_selection = value;
    return S_OK;
}

static HRESULT WINAPI update_searcher_BeginSearch( IUpdateSearcher3 *iface, BSTR criteria,
                                                   IUnknown *onCompleted, VARIANT state, ISearchJob **retval )
{
    struct search_job *job;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_w(criteria), onCompleted, retval);

    if (!retval) return E_POINTER;
    *retval = NULL;

    job = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*job));
    if (!job) return E_OUTOFMEMORY;
    job->ISearchJob_iface.lpVtbl = &search_job_vtbl;
    job->refs = 1;
    VariantInit(&job->state);
    VariantCopy(&job->state, &state);

    if (onCompleted)
    {
        ISearchCompletedCallback *cb = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface(onCompleted, &IID_ISearchCompletedCallback, (void **)&cb)))
        {
            struct search_completed_args *args = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*args));
            if (args)
            {
                args->ISearchCompletedCallbackArgs_iface.lpVtbl = &search_cb_args_vtbl;
                args->refs = 1;
                ISearchCompletedCallback_Invoke(cb, &job->ISearchJob_iface, &args->ISearchCompletedCallbackArgs_iface);
                ISearchCompletedCallbackArgs_Release(&args->ISearchCompletedCallbackArgs_iface);
            }
            ISearchCompletedCallback_Release(cb);
        }
    }

    *retval = &job->ISearchJob_iface;
    return S_OK;
}

static HRESULT WINAPI update_searcher_EndSearch( IUpdateSearcher3 *iface, ISearchJob *searchJob,
                                                 ISearchResult **retval )
{
    TRACE("(%p, %p, %p)\n", iface, searchJob, retval);
    if (!searchJob) return E_INVALIDARG;
    return SearchResult_create(retval);
}

static HRESULT WINAPI update_searcher_EscapeString( IUpdateSearcher3 *iface, BSTR unescaped, BSTR *retval )
{
    UINT len, i, quotes = 0;
    WCHAR *buf, *p;

    if (!retval) return E_POINTER;
    *retval = NULL;
    if (!unescaped) return E_INVALIDARG;

    len = SysStringLen(unescaped);
    for (i = 0; i < len; i++)
        if (unescaped[i] == '\'') quotes++;

    buf = HeapAlloc(GetProcessHeap(), 0, (len + quotes + 1) * sizeof(WCHAR));
    if (!buf) return E_OUTOFMEMORY;

    for (i = 0, p = buf; i < len; i++)
    {
        *p++ = unescaped[i];
        if (unescaped[i] == '\'')
            *p++ = '\'';
    }
    *p = 0;

    *retval = SysAllocStringLen(buf, len + quotes);
    HeapFree(GetProcessHeap(), 0, buf);
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_searcher_QueryHistory( IUpdateSearcher3 *iface, LONG startIndex, LONG count,
                                                    IUpdateHistoryEntryCollection **retval )
{
    TRACE("(%p, %ld, %ld, %p)\n", iface, startIndex, count, retval);
    if (startIndex < 0 || count < 0) return E_INVALIDARG;
    return UpdateHistoryEntryCollection_create((LPVOID *)retval);
}

static HRESULT WINAPI update_searcher_Search( IUpdateSearcher3 *iface, BSTR criteria, ISearchResult **retval )
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_w(criteria), retval);
    return SearchResult_create(retval);
}

static HRESULT WINAPI update_searcher_get_Online( IUpdateSearcher3 *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateSearcher3(iface)->online;
    return S_OK;
}

static HRESULT WINAPI update_searcher_put_Online( IUpdateSearcher3 *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateSearcher3(iface)->online = value;
    return S_OK;
}

static HRESULT WINAPI update_searcher_GetTotalHistoryCount( IUpdateSearcher3 *iface, LONG *retval )
{
    if (!retval) return E_POINTER;
    *retval = 0;
    return S_OK;
}

static HRESULT WINAPI update_searcher_get_ServiceID( IUpdateSearcher3 *iface, BSTR *retval )
{
    update_searcher *This = impl_from_IUpdateSearcher3(iface);
    if (!retval) return E_POINTER;
    *retval = SysAllocString(This->service_id ? This->service_id : L"");
    return *retval ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI update_searcher_put_ServiceID( IUpdateSearcher3 *iface, BSTR value )
{
    update_searcher *This = impl_from_IUpdateSearcher3(iface);
    BSTR copy = value ? SysAllocString(value) : NULL;
    if (value && !copy) return E_OUTOFMEMORY;
    SysFreeString(This->service_id);
    This->service_id = copy;
    return S_OK;
}

static HRESULT WINAPI update_searcher_get_IgnoreDownloadPriority( IUpdateSearcher3 *iface, VARIANT_BOOL *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateSearcher3(iface)->ignore_download_priority;
    return S_OK;
}

static HRESULT WINAPI update_searcher_put_IgnoreDownloadPriority( IUpdateSearcher3 *iface, VARIANT_BOOL value )
{
    impl_from_IUpdateSearcher3(iface)->ignore_download_priority = value;
    return S_OK;
}

static HRESULT WINAPI update_searcher_get_SearchScope( IUpdateSearcher3 *iface, SearchScope *retval )
{
    if (!retval) return E_POINTER;
    *retval = impl_from_IUpdateSearcher3(iface)->search_scope;
    return S_OK;
}

static HRESULT WINAPI update_searcher_put_SearchScope( IUpdateSearcher3 *iface, SearchScope value )
{
    impl_from_IUpdateSearcher3(iface)->search_scope = value;
    return S_OK;
}

static const struct IUpdateSearcher3Vtbl update_searcher_vtbl =
{
    update_searcher_QueryInterface,
    update_searcher_AddRef,
    update_searcher_Release,
    update_searcher_GetTypeInfoCount,
    update_searcher_GetTypeInfo,
    update_searcher_GetIDsOfNames,
    update_searcher_Invoke,
    update_searcher_get_CanAutomaticallyUpgradeService,
    update_searcher_put_CanAutomaticallyUpgradeService,
    update_searcher_get_ClientApplicationID,
    update_searcher_put_ClientApplicationID,
    update_searcher_get_IncludePotentiallySupersededUpdates,
    update_searcher_put_IncludePotentiallySupersededUpdates,
    update_searcher_get_ServerSelection,
    update_searcher_put_ServerSelection,
    update_searcher_BeginSearch,
    update_searcher_EndSearch,
    update_searcher_EscapeString,
    update_searcher_QueryHistory,
    update_searcher_Search,
    update_searcher_get_Online,
    update_searcher_put_Online,
    update_searcher_GetTotalHistoryCount,
    update_searcher_get_ServiceID,
    update_searcher_put_ServiceID,
    update_searcher_get_IgnoreDownloadPriority,
    update_searcher_put_IgnoreDownloadPriority,
    update_searcher_get_SearchScope,
    update_searcher_put_SearchScope
};

HRESULT UpdateSearcher_create( LPVOID *ppObj )
{
    update_searcher *searcher;

    TRACE("(%p)\n", ppObj);

    searcher = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*searcher) );
    if (!searcher) return E_OUTOFMEMORY;

    searcher->IUpdateSearcher3_iface.lpVtbl = &update_searcher_vtbl;
    searcher->refs = 1;
    searcher->online = VARIANT_TRUE;
    searcher->server_selection = ssDefault;
    searcher->search_scope = searchScopeDefault;

    *ppObj = &searcher->IUpdateSearcher3_iface;

    TRACE("returning iface %p\n", *ppObj);
    return S_OK;
}
