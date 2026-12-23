/*
 * Background Copy Job Interface for BITS
 *
 * Copyright 2007 Google (Roy Shea)
 * Copyright 2026 Kombucha Contributors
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

#include "windef.h"
#include "winbase.h"
#include "sddl.h"
#include "qmgr.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(qmgr);

static void update_modification_time(BackgroundCopyJobImpl *job)
{
    GetSystemTimeAsFileTime(&job->times.ModificationTime);
}

static WCHAR *get_current_user_sid(void)
{
    HANDLE token = NULL;
    DWORD size = 0;
    TOKEN_USER *user;
    LPWSTR sid_str = NULL;
    WCHAR *ret = NULL;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return wcsdup(L"S-1-5-18");

    GetTokenInformation(token, TokenUser, NULL, 0, &size);
    if (size && (user = malloc(size)))
    {
        if (GetTokenInformation(token, TokenUser, user, size, &size) &&
            ConvertSidToStringSidW(user->User.Sid, &sid_str))
        {
            ret = wcsdup(sid_str);
            LocalFree(sid_str);
        }
        free(user);
    }
    CloseHandle(token);
    return ret ? ret : wcsdup(L"S-1-5-18");
}

BOOL transitionJobState(BackgroundCopyJobImpl *job, BG_JOB_STATE from, BG_JOB_STATE to)
{
    BOOL ret = FALSE;

    EnterCriticalSection(&globalMgr.cs);
    if (job->state == from)
    {
        job->state = to;
        if (to == BG_JOB_STATE_ERROR || to == BG_JOB_STATE_TRANSIENT_ERROR)
            job->error_count++;
        GetSystemTimeAsFileTime(&job->times.ModificationTime);
        if (to == BG_JOB_STATE_TRANSFERRED)
            job->times.TransferCompletionTime = job->times.ModificationTime;
        ret = TRUE;
    }
    LeaveCriticalSection(&globalMgr.cs);
    return ret;
}

struct copy_error
{
    IBackgroundCopyError  IBackgroundCopyError_iface;
    LONG                  refs;
    BG_ERROR_CONTEXT      context;
    HRESULT               code;
    IBackgroundCopyFile6 *file;
};

static inline struct copy_error *impl_from_IBackgroundCopyError(IBackgroundCopyError *iface)
{
    return CONTAINING_RECORD(iface, struct copy_error, IBackgroundCopyError_iface);
}

static HRESULT WINAPI copy_error_QueryInterface(
    IBackgroundCopyError *iface,
    REFIID riid,
    void **obj)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);

    TRACE("(%p)->(%s %p)\n", error, debugstr_guid(riid), obj);

    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IBackgroundCopyError))
    {
        *obj = &error->IBackgroundCopyError_iface;
    }
    else
    {
        *obj = NULL;
        WARN("interface %s not supported\n", debugstr_guid(riid));
        return E_NOINTERFACE;
    }

    IBackgroundCopyError_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI copy_error_AddRef(
    IBackgroundCopyError *iface)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);
    LONG refs = InterlockedIncrement(&error->refs);
    TRACE("(%p)->(%ld)\n", error, refs);
    return refs;
}

static ULONG WINAPI copy_error_Release(
    IBackgroundCopyError *iface)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);
    LONG refs = InterlockedDecrement(&error->refs);

    TRACE("(%p)->(%ld)\n", error, refs);

    if (!refs)
    {
        if (error->file) IBackgroundCopyFile6_Release(error->file);
        free(error);
    }
    return refs;
}

static HRESULT WINAPI copy_error_GetError(
    IBackgroundCopyError *iface,
    BG_ERROR_CONTEXT *pContext,
    HRESULT *pCode)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);

    TRACE("(%p)->(%p %p)\n", error, pContext, pCode);

    if (!pContext || !pCode) return E_INVALIDARG;

    *pContext = error->context;
    *pCode = error->code;

    TRACE("returning context %u error code 0x%08lx\n", error->context, error->code);
    return S_OK;
}

static HRESULT WINAPI copy_error_GetFile(
    IBackgroundCopyError *iface,
    IBackgroundCopyFile **pVal)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);

    TRACE("(%p)->(%p)\n", error, pVal);

    if (!pVal) return E_INVALIDARG;

    if (error->file)
    {
        IBackgroundCopyFile6_AddRef(error->file);
        *pVal = (IBackgroundCopyFile *)error->file;
        return S_OK;
    }
    *pVal = NULL;
    return BG_E_FILE_NOT_AVAILABLE;
}

static HRESULT WINAPI copy_error_GetErrorDescription(
    IBackgroundCopyError *iface,
    DWORD LanguageId,
    LPWSTR *pErrorDescription)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);
    WCHAR *msg = NULL;
    DWORD len;

    TRACE("(%p)->(0x%lx %p)\n", error, LanguageId, pErrorDescription);

    if (!pErrorDescription) return E_INVALIDARG;

    len = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                         FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error->code, LanguageId,
                         (LPWSTR)&msg, 0, NULL);
    if (len && msg)
    {
        HRESULT hr = return_strval(msg, pErrorDescription);
        LocalFree(msg);
        return hr;
    }
    return return_strval(L"BITS transfer error", pErrorDescription);
}

static HRESULT WINAPI copy_error_GetErrorContextDescription(
    IBackgroundCopyError *iface,
    DWORD LanguageId,
    LPWSTR *pContextDescription)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);
    const WCHAR *desc;

    TRACE("(%p)->(0x%lx %p)\n", error, LanguageId, pContextDescription);

    switch (error->context)
    {
    case BG_ERROR_CONTEXT_LOCAL_FILE:
        desc = L"The error occurred while the local file was being processed.";
        break;
    case BG_ERROR_CONTEXT_REMOTE_FILE:
        desc = L"The error occurred while the remote file was being processed.";
        break;
    case BG_ERROR_CONTEXT_GENERAL_TRANSPORT:
        desc = L"The error occurred in the transport layer.";
        break;
    case BG_ERROR_CONTEXT_REMOTE_APPLICATION:
        desc = L"The error occurred in the remote application.";
        break;
    default:
        desc = L"The error occurred in the Background Intelligent Transfer Service.";
        break;
    }

    return return_strval(desc, pContextDescription);
}

static HRESULT WINAPI copy_error_GetProtocol(
    IBackgroundCopyError *iface,
    LPWSTR *pProtocol)
{
    struct copy_error *error = impl_from_IBackgroundCopyError(iface);
    LPWSTR remote = NULL;
    const WCHAR *proto = L"http";
    HRESULT hr;

    TRACE("(%p)->(%p)\n", error, pProtocol);

    if (!pProtocol) return E_INVALIDARG;

    if (error->file && SUCCEEDED(IBackgroundCopyFile6_GetRemoteName(error->file, &remote)) && remote)
    {
        if (!wcsnicmp(remote, L"https://", 8))
            proto = L"https";
        else if (!wcsnicmp(remote, L"http://", 7))
            proto = L"http";
        else
            proto = L"file";
        CoTaskMemFree(remote);
    }

    hr = return_strval(proto, pProtocol);
    return hr;
}

static const IBackgroundCopyErrorVtbl copy_error_vtbl =
{
    copy_error_QueryInterface,
    copy_error_AddRef,
    copy_error_Release,
    copy_error_GetError,
    copy_error_GetFile,
    copy_error_GetErrorDescription,
    copy_error_GetErrorContextDescription,
    copy_error_GetProtocol
};

static HRESULT create_copy_error(
    BG_ERROR_CONTEXT context,
    HRESULT code,
    IBackgroundCopyFile6 *file,
    IBackgroundCopyError **obj)
{
    struct copy_error *error;

    TRACE("context %u code %08lx file %p\n", context, code, file);

    if (!obj) return E_INVALIDARG;
    if (!(error = malloc(sizeof(*error)))) return E_OUTOFMEMORY;
    error->IBackgroundCopyError_iface.lpVtbl = &copy_error_vtbl;
    error->refs    = 1;
    error->context = context;
    error->code    = code;
    error->file    = file;
    if (error->file) IBackgroundCopyFile6_AddRef(error->file);

    *obj = &error->IBackgroundCopyError_iface;
    TRACE("returning iface %p\n", *obj);
    return S_OK;
}

void notify_job_error(BackgroundCopyJobImpl *job)
{
    IBackgroundCopyCallback3 *callback = NULL;
    IBackgroundCopyError *err = NULL;

    EnterCriticalSection(&job->cs);
    if (job->callback && (job->notify_flags & BG_NOTIFY_JOB_ERROR) &&
        !(job->notify_flags & BG_NOTIFY_DISABLE) && job->error.context)
    {
        callback = job->callback;
        IBackgroundCopyCallback3_AddRef(callback);
        create_copy_error(job->error.context, job->error.code, job->error.file, &err);
    }
    LeaveCriticalSection(&job->cs);

    if (callback && err)
    {
        TRACE("Calling JobError -->\n");
        IBackgroundCopyCallback3_JobError(callback, (IBackgroundCopyJob *)&job->IBackgroundCopyJob5_iface, err);
        TRACE("Called JobError <--\n");
    }
    if (err) IBackgroundCopyError_Release(err);
    if (callback) IBackgroundCopyCallback3_Release(callback);
}

static inline BOOL is_job_done(const BackgroundCopyJobImpl *job)
{
    return job->state == BG_JOB_STATE_CANCELLED || job->state == BG_JOB_STATE_ACKNOWLEDGED;
}

static inline BackgroundCopyJobImpl *impl_from_IBackgroundCopyJob5(IBackgroundCopyJob5 *iface)
{
    return CONTAINING_RECORD(iface, BackgroundCopyJobImpl, IBackgroundCopyJob5_iface);
}

static HRESULT WINAPI BackgroundCopyJob_QueryInterface(IBackgroundCopyJob5 *iface, REFIID riid, void **obj)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %s, %p.\n", iface, debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;

    if (IsEqualGUID(riid, &IID_IUnknown) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyJob) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyJob2) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyJob3) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyJob4) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyJob5))
    {
        *obj = &job->IBackgroundCopyJob5_iface;
    }
    else if (IsEqualGUID(riid, &IID_IBackgroundCopyJobHttpOptions) ||
             IsEqualGUID(riid, &IID_IBackgroundCopyJobHttpOptions2) ||
             IsEqualGUID(riid, &IID_IBackgroundCopyJobHttpOptions3))
    {
        *obj = &job->IBackgroundCopyJobHttpOptions3_iface;
    }
    else if (IsEqualGUID(riid, &IID_IBitsTokenOptions))
    {
        *obj = &job->IBitsTokenOptions_iface;
    }
    else
    {
        WARN("Unsupported interface %s.\n", debugstr_guid(riid));
        *obj = NULL;
        return E_NOINTERFACE;
    }

    IBackgroundCopyJob5_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI BackgroundCopyJob_AddRef(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    ULONG refcount = InterlockedIncrement(&job->ref);
    TRACE("%p, refcount %ld.\n", iface, refcount);
    return refcount;
}

static ULONG WINAPI BackgroundCopyJob_Release(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    ULONG i, j, ref = InterlockedDecrement(&job->ref);

    TRACE("%p, refcount %ld.\n", iface, ref);

    if (!ref)
    {
        job->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&job->cs);
        if (job->callback)
            IBackgroundCopyCallback3_Release(job->callback);
        if (job->error.file)
            IBackgroundCopyFile6_Release(job->error.file);
        if (job->http_options.cert_validation_cb)
            IBackgroundCopyServerCertificateValidationCallback_Release(job->http_options.cert_validation_cb);
        free(job->displayName);
        free(job->description);
        free(job->proxy_list);
        free(job->proxy_bypass_list);
        free(job->notify_cmd_prog);
        free(job->notify_cmd_params);
        free(job->reply_filename);
        free(job->http_options.headers);
        free(job->http_options.http_method);
        free(job->token_options.helper_token_sid);
        for (i = 0; i < BG_AUTH_TARGET_PROXY; i++)
        {
            for (j = 0; j < BG_AUTH_SCHEME_PASSPORT; j++)
            {
                BG_AUTH_CREDENTIALS *cred = &job->http_options.creds[i][j];
                free(cred->Credentials.Basic.UserName);
                free(cred->Credentials.Basic.Password);
            }
        }
        CloseHandle(job->wait);
        CloseHandle(job->cancel);
        CloseHandle(job->done);
        free(job);
    }

    return ref;
}

/*** IBackgroundCopyJob methods ***/

static HRESULT WINAPI BackgroundCopyJob_AddFileSet(IBackgroundCopyJob5 *iface, ULONG cFileCount, BG_FILE_INFO *pFileSet)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;
    ULONG i;

    TRACE("%p, %lu, %p.\n", iface, cFileCount, pFileSet);

    if (cFileCount && !pFileSet) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);

    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }

    for (i = 0; i < cFileCount; ++i)
    {
        BackgroundCopyFileImpl *file;

        if (!pFileSet[i].RemoteName || !pFileSet[i].LocalName)
        {
            hr = E_INVALIDARG;
            break;
        }

        hr = BackgroundCopyFileConstructor(job, pFileSet[i].RemoteName, pFileSet[i].LocalName, &file);
        if (hr != S_OK) break;

        /* Add a reference to the file to file list */
        list_add_head(&job->files, &file->entryFromJob);
        job->jobProgress.BytesTotal = BG_SIZE_UNKNOWN;
        ++job->jobProgress.FilesTotal;
    }

    if (SUCCEEDED(hr))
        update_modification_time(job);

    LeaveCriticalSection(&job->cs);

    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_AddFile(IBackgroundCopyJob5 *iface, LPCWSTR RemoteUrl, LPCWSTR LocalName)
{
    BG_FILE_INFO file;

    TRACE("%p, %s, %s.\n", iface, debugstr_w(RemoteUrl), debugstr_w(LocalName));

    file.RemoteName = (LPWSTR)RemoteUrl;
    file.LocalName = (LPWSTR)LocalName;
    return IBackgroundCopyJob5_AddFileSet(iface, 1, &file);
}

static HRESULT WINAPI BackgroundCopyJob_EnumFiles(IBackgroundCopyJob5 *iface, IEnumBackgroundCopyFiles **enum_files)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    TRACE("%p, %p.\n", iface, enum_files);
    if (!enum_files) return E_INVALIDARG;
    return EnumBackgroundCopyFilesConstructor(job, enum_files);
}

static HRESULT WINAPI BackgroundCopyJob_Suspend(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p.\n", iface);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job) || job->state == BG_JOB_STATE_TRANSFERRED)
    {
        hr = BG_E_INVALID_STATE;
    }
    else if (job->state == BG_JOB_STATE_CONNECTING || job->state == BG_JOB_STATE_TRANSFERRING)
    {
        EnterCriticalSection(&globalMgr.cs);
        job->state = BG_JOB_STATE_SUSPENDED;
        LeaveCriticalSection(&globalMgr.cs);
        SetEvent(job->cancel);

        LeaveCriticalSection(&job->cs);
        WaitForSingleObject(job->done, INFINITE);
        EnterCriticalSection(&job->cs);

        EnterCriticalSection(&globalMgr.cs);
        job->state = BG_JOB_STATE_SUSPENDED;
        LeaveCriticalSection(&globalMgr.cs);
        update_modification_time(job);
    }
    else
    {
        EnterCriticalSection(&globalMgr.cs);
        job->state = BG_JOB_STATE_SUSPENDED;
        LeaveCriticalSection(&globalMgr.cs);
        update_modification_time(job);
    }
    LeaveCriticalSection(&job->cs);

    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_Resume(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p.\n", iface);

    EnterCriticalSection(&globalMgr.cs);
    if (is_job_done(job))
    {
        hr = BG_E_INVALID_STATE;
    }
    else if (job->jobProgress.FilesTransferred == job->jobProgress.FilesTotal)
    {
        hr = BG_E_EMPTY;
    }
    else if (job->state != BG_JOB_STATE_CONNECTING
             && job->state != BG_JOB_STATE_TRANSFERRING)
    {
        job->state = BG_JOB_STATE_QUEUED;
        job->error.context = 0;
        job->error.code = S_OK;
        if (job->error.file)
        {
            IBackgroundCopyFile6_Release(job->error.file);
            job->error.file = NULL;
        }
        ResetEvent(job->cancel);
        update_modification_time(job);
        SetEvent(globalMgr.jobEvent);
    }
    LeaveCriticalSection(&globalMgr.cs);

    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_Cancel(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p.\n", iface);

    EnterCriticalSection(&job->cs);

    if (is_job_done(job))
    {
        hr = BG_E_INVALID_STATE;
    }
    else
    {
        BackgroundCopyFileImpl *file;

        if (job->state == BG_JOB_STATE_CONNECTING || job->state == BG_JOB_STATE_TRANSFERRING)
        {
            job->state = BG_JOB_STATE_CANCELLED;
            SetEvent(job->cancel);

            LeaveCriticalSection(&job->cs);
            WaitForSingleObject(job->done, INFINITE);
            EnterCriticalSection(&job->cs);
        }

        LIST_FOR_EACH_ENTRY(file, &job->files, BackgroundCopyFileImpl, entryFromJob)
        {
            if (file->tempFileName[0] && !DeleteFileW(file->tempFileName))
            {
                WARN("Couldn't delete %s (%lu)\n", debugstr_w(file->tempFileName), GetLastError());
                hr = BG_S_UNABLE_TO_DELETE_FILES;
            }
            if (file->info.LocalName && !DeleteFileW(file->info.LocalName))
            {
                WARN("Couldn't delete %s (%lu)\n", debugstr_w(file->info.LocalName), GetLastError());
                hr = BG_S_UNABLE_TO_DELETE_FILES;
            }
        }
        job->state = BG_JOB_STATE_CANCELLED;
        update_modification_time(job);
    }

    LeaveCriticalSection(&job->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_Complete(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p.\n", iface);

    EnterCriticalSection(&job->cs);

    if (is_job_done(job))
    {
        hr = BG_E_INVALID_STATE;
    }
    else
    {
        BackgroundCopyFileImpl *file;
        LIST_FOR_EACH_ENTRY(file, &job->files, BackgroundCopyFileImpl, entryFromJob)
        {
            if (file->fileProgress.Completed)
            {
                if (!MoveFileExW(file->tempFileName, file->info.LocalName,
                                 (MOVEFILE_COPY_ALLOWED
                                  | MOVEFILE_REPLACE_EXISTING
                                  | MOVEFILE_WRITE_THROUGH)))
                {
                    ERR("Couldn't rename file %s -> %s\n",
                        debugstr_w(file->tempFileName),
                        debugstr_w(file->info.LocalName));
                    hr = BG_S_PARTIAL_COMPLETE;
                }
            }
            else
                hr = BG_S_PARTIAL_COMPLETE;
        }
        job->state = BG_JOB_STATE_ACKNOWLEDGED;
        update_modification_time(job);
    }

    LeaveCriticalSection(&job->cs);

    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_GetId(IBackgroundCopyJob5 *iface, GUID *id)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, id);

    if (!id) return E_INVALIDARG;

    *id = job->jobId;

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetType(IBackgroundCopyJob5 *iface, BG_JOB_TYPE *job_type)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, job_type);

    if (!job_type)
        return E_INVALIDARG;

    *job_type = job->type;
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetProgress(IBackgroundCopyJob5 *iface, BG_JOB_PROGRESS *progress)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, progress);

    if (!progress)
        return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *progress = job->jobProgress;
    LeaveCriticalSection(&job->cs);

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetTimes(IBackgroundCopyJob5 *iface, BG_JOB_TIMES *pVal)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, pVal);

    if (!pVal) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *pVal = job->times;
    LeaveCriticalSection(&job->cs);

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetState(IBackgroundCopyJob5 *iface, BG_JOB_STATE *state)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, state);

    if (!state)
        return E_INVALIDARG;

    *state = job->state;
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetError(IBackgroundCopyJob5 *iface, IBackgroundCopyError **ppError)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, ppError);

    if (!ppError) return E_INVALIDARG;
    if (!job->error.context) return BG_E_ERROR_INFORMATION_UNAVAILABLE;

    return create_copy_error(job->error.context, job->error.code, job->error.file, ppError);
}

static HRESULT WINAPI BackgroundCopyJob_GetOwner(IBackgroundCopyJob5 *iface, LPWSTR *owner)
{
    WCHAR *sid;
    HRESULT hr;

    TRACE("%p, %p.\n", iface, owner);

    if (!owner) return E_INVALIDARG;

    if (!(sid = get_current_user_sid())) return E_OUTOFMEMORY;
    hr = return_strval(sid, owner);
    free(sid);
    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_SetDisplayName(IBackgroundCopyJob5 *iface, LPCWSTR name)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    static const int max_displayname_len = 256;
    HRESULT hr = S_OK;

    TRACE("%p, %s.\n", iface, debugstr_w(name));

    if (!name) return E_INVALIDARG;
    if (lstrlenW(name) > max_displayname_len) return BG_E_STRING_TOO_LONG;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        hr = BG_E_INVALID_STATE;
    }
    else
    {
        WCHAR *dup = wcsdup(name);
        if (!dup)
            hr = E_OUTOFMEMORY;
        else
        {
            free(job->displayName);
            job->displayName = dup;
            update_modification_time(job);
        }
    }
    LeaveCriticalSection(&job->cs);

    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_GetDisplayName(IBackgroundCopyJob5 *iface, LPWSTR *name)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr;

    TRACE("%p, %p.\n", iface, name);

    EnterCriticalSection(&job->cs);
    hr = return_strval(job->displayName, name);
    LeaveCriticalSection(&job->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_SetDescription(IBackgroundCopyJob5 *iface, LPCWSTR desc)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    static const int max_description_len = 1024;
    HRESULT hr = S_OK;
    int len;

    TRACE("%p, %s.\n", iface, debugstr_w(desc));

    if (!desc)
        return E_INVALIDARG;

    len = lstrlenW(desc);
    if (len > max_description_len) return BG_E_STRING_TOO_LONG;

    EnterCriticalSection(&job->cs);

    if (is_job_done(job))
    {
        hr = BG_E_INVALID_STATE;
    }
    else
    {
        WCHAR *dup = wcsdup(desc);
        if (!dup)
            hr = E_OUTOFMEMORY;
        else
        {
            free(job->description);
            job->description = dup;
            update_modification_time(job);
        }
    }

    LeaveCriticalSection(&job->cs);

    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_GetDescription(IBackgroundCopyJob5 *iface, LPWSTR *desc)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr;

    TRACE("%p, %p.\n", iface, desc);

    EnterCriticalSection(&job->cs);
    hr = return_strval(job->description ? job->description : L"", desc);
    LeaveCriticalSection(&job->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_SetPriority(IBackgroundCopyJob5 *iface, BG_JOB_PRIORITY priority)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %d.\n", iface, priority);

    if (priority > BG_JOB_PRIORITY_LOW) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->priority = priority;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetPriority(IBackgroundCopyJob5 *iface, BG_JOB_PRIORITY *priority)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, priority);

    if (!priority) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *priority = job->priority;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetNotifyFlags(IBackgroundCopyJob5 *iface, ULONG flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    static const ULONG valid_flags = BG_NOTIFY_JOB_TRANSFERRED |
                                     BG_NOTIFY_JOB_ERROR |
                                     BG_NOTIFY_DISABLE |
                                     BG_NOTIFY_JOB_MODIFICATION |
                                     BG_NOTIFY_FILE_TRANSFERRED |
                                     BG_NOTIFY_FILE_RANGES_TRANSFERRED;

    TRACE("%p, %#lx.\n", iface, flags);

    if (is_job_done(job)) return BG_E_INVALID_STATE;
    if (flags & ~valid_flags) return E_NOTIMPL;
    EnterCriticalSection(&job->cs);
    job->notify_flags = flags;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetNotifyFlags(IBackgroundCopyJob5 *iface, ULONG *flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, flags);

    if (!flags) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *flags = job->notify_flags;
    LeaveCriticalSection(&job->cs);

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetNotifyInterface(IBackgroundCopyJob5 *iface, IUnknown *callback)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    IBackgroundCopyCallback3 *new_cb = NULL;
    BOOL has_cb2 = FALSE, has_cb3 = FALSE;
    HRESULT hr = S_OK;

    TRACE("%p, %p.\n", iface, callback);

    if (is_job_done(job)) return BG_E_INVALID_STATE;

    if (callback)
    {
        hr = IUnknown_QueryInterface(callback, &IID_IBackgroundCopyCallback3, (void **)&new_cb);
        if (SUCCEEDED(hr))
        {
            has_cb3 = TRUE;
            has_cb2 = TRUE;
        }
        else
        {
            hr = IUnknown_QueryInterface(callback, &IID_IBackgroundCopyCallback2, (void **)&new_cb);
            if (SUCCEEDED(hr))
                has_cb2 = TRUE;
            else
                hr = IUnknown_QueryInterface(callback, &IID_IBackgroundCopyCallback, (void **)&new_cb);
        }
        if (FAILED(hr))
            return hr;
    }

    EnterCriticalSection(&job->cs);
    if (job->callback)
        IBackgroundCopyCallback3_Release(job->callback);
    job->callback = new_cb;
    job->callback2 = has_cb2;
    job->callback3 = has_cb3;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetNotifyInterface(IBackgroundCopyJob5 *iface, IUnknown **callback)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, callback);

    if (!callback) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *callback = (IUnknown *)job->callback;
    if (*callback)
        IUnknown_AddRef(*callback);
    LeaveCriticalSection(&job->cs);

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetMinimumRetryDelay(IBackgroundCopyJob5 *iface, ULONG delay)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %lu.\n", iface, delay);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->min_retry_delay = delay;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetMinimumRetryDelay(IBackgroundCopyJob5 *iface, ULONG *delay)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, delay);

    if (!delay) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *delay = job->min_retry_delay;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetNoProgressTimeout(IBackgroundCopyJob5 *iface, ULONG timeout)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %lu.\n", iface, timeout);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->no_progress_timeout = timeout;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetNoProgressTimeout(IBackgroundCopyJob5 *iface, ULONG *timeout)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, timeout);

    if (!timeout) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *timeout = job->no_progress_timeout;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetErrorCount(IBackgroundCopyJob5 *iface, ULONG *count)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, count);

    if (!count) return E_INVALIDARG;

    EnterCriticalSection(&globalMgr.cs);
    *count = job->error_count;
    LeaveCriticalSection(&globalMgr.cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetProxySettings(IBackgroundCopyJob5 *iface, BG_JOB_PROXY_USAGE proxy_usage,
        const WCHAR *proxy_list, const WCHAR *proxy_bypass_list)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    WCHAR *new_list = NULL, *new_bypass = NULL;

    TRACE("%p, %d, %s, %s.\n", iface, proxy_usage, debugstr_w(proxy_list), debugstr_w(proxy_bypass_list));

    if (proxy_usage > BG_JOB_PROXY_USAGE_AUTODETECT)
        return E_INVALIDARG;

    if (proxy_usage == BG_JOB_PROXY_USAGE_OVERRIDE)
    {
        if (!proxy_list || !proxy_list[0])
            return BG_E_INVALID_PROXY_INFO;
        if (!(new_list = wcsdup(proxy_list)))
            return E_OUTOFMEMORY;
        if (proxy_bypass_list && !(new_bypass = wcsdup(proxy_bypass_list)))
        {
            free(new_list);
            return E_OUTOFMEMORY;
        }
    }
    else if (proxy_list || proxy_bypass_list)
    {
        return E_INVALIDARG;
    }

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        free(new_list);
        free(new_bypass);
        return BG_E_INVALID_STATE;
    }
    job->proxy_usage = proxy_usage;
    free(job->proxy_list);
    free(job->proxy_bypass_list);
    job->proxy_list = new_list;
    job->proxy_bypass_list = new_bypass;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetProxySettings(IBackgroundCopyJob5 *iface, BG_JOB_PROXY_USAGE *proxy_usage,
        LPWSTR *proxy_list, LPWSTR *proxy_bypass_list)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    WCHAR *list_copy = NULL, *bypass_copy = NULL;

    TRACE("%p, %p, %p, %p.\n", iface, proxy_usage, proxy_list, proxy_bypass_list);

    if (!proxy_usage || !proxy_list || !proxy_bypass_list)
        return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (job->proxy_list && !(list_copy = co_strdupW(job->proxy_list)))
    {
        LeaveCriticalSection(&job->cs);
        return E_OUTOFMEMORY;
    }
    if (job->proxy_bypass_list && !(bypass_copy = co_strdupW(job->proxy_bypass_list)))
    {
        CoTaskMemFree(list_copy);
        LeaveCriticalSection(&job->cs);
        return E_OUTOFMEMORY;
    }
    *proxy_usage = job->proxy_usage;
    *proxy_list = list_copy;
    *proxy_bypass_list = bypass_copy;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_TakeOwnership(IBackgroundCopyJob5 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p.\n", iface);

    if (is_job_done(job)) return BG_E_INVALID_STATE;
    return S_OK;
}

/*** IBackgroundCopyJob2 methods ***/

static HRESULT WINAPI BackgroundCopyJob_SetNotifyCmdLine(IBackgroundCopyJob5 *iface, LPCWSTR prog, LPCWSTR params)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    WCHAR *new_prog = NULL, *new_params = NULL;

    TRACE("%p, %s, %s.\n", iface, debugstr_w(prog), debugstr_w(params));

    if (!prog && params) return E_INVALIDARG;

    if (prog && !(new_prog = wcsdup(prog)))
        return E_OUTOFMEMORY;
    if (params && !(new_params = wcsdup(params)))
    {
        free(new_prog);
        return E_OUTOFMEMORY;
    }

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        free(new_prog);
        free(new_params);
        return BG_E_INVALID_STATE;
    }
    free(job->notify_cmd_prog);
    free(job->notify_cmd_params);
    job->notify_cmd_prog = new_prog;
    job->notify_cmd_params = new_params;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetNotifyCmdLine(IBackgroundCopyJob5 *iface, LPWSTR *prog, LPWSTR *params)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    WCHAR *prog_copy = NULL, *params_copy = NULL;

    TRACE("%p, %p, %p.\n", iface, prog, params);

    if (!prog || !params) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (job->notify_cmd_prog && !(prog_copy = co_strdupW(job->notify_cmd_prog)))
    {
        LeaveCriticalSection(&job->cs);
        return E_OUTOFMEMORY;
    }
    if (job->notify_cmd_params && !(params_copy = co_strdupW(job->notify_cmd_params)))
    {
        CoTaskMemFree(prog_copy);
        LeaveCriticalSection(&job->cs);
        return E_OUTOFMEMORY;
    }
    *prog = prog_copy;
    *params = params_copy;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetReplyProgress(IBackgroundCopyJob5 *iface, BG_JOB_REPLY_PROGRESS *progress)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, progress);

    if (!progress) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *progress = job->reply_progress;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetReplyData(IBackgroundCopyJob5 *iface, byte **buffer, UINT64 *length)
{
    TRACE("%p, %p, %p.\n", iface, buffer, length);

    if (!buffer || !length) return E_INVALIDARG;
    *buffer = NULL;
    *length = 0;
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetReplyFileName(IBackgroundCopyJob5 *iface, LPCWSTR filename)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    WCHAR *dup = NULL;

    TRACE("%p, %s.\n", iface, debugstr_w(filename));

    if (filename && !(dup = wcsdup(filename)))
        return E_OUTOFMEMORY;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        free(dup);
        return BG_E_INVALID_STATE;
    }
    free(job->reply_filename);
    job->reply_filename = dup;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetReplyFileName(IBackgroundCopyJob5 *iface, LPWSTR *filename)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p, %p.\n", iface, filename);

    if (!filename) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (job->reply_filename)
        hr = return_strval(job->reply_filename, filename);
    else
        *filename = NULL;
    LeaveCriticalSection(&job->cs);
    return hr;
}

static int index_from_target(BG_AUTH_TARGET target)
{
    if (!target || target > BG_AUTH_TARGET_PROXY) return -1;
    return target - 1;
}

static int index_from_scheme(BG_AUTH_SCHEME scheme)
{
    if (!scheme || scheme > BG_AUTH_SCHEME_PASSPORT) return -1;
    return scheme - 1;
}

static HRESULT WINAPI BackgroundCopyJob_SetCredentials(IBackgroundCopyJob5 *iface, BG_AUTH_CREDENTIALS *cred)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    BG_AUTH_CREDENTIALS *new_cred;
    int idx_target, idx_scheme;

    TRACE("%p, %p.\n", iface, cred);

    if (!cred) return E_INVALIDARG;
    if ((idx_target = index_from_target(cred->Target)) < 0) return BG_E_INVALID_AUTH_TARGET;
    if ((idx_scheme = index_from_scheme(cred->Scheme)) < 0) return BG_E_INVALID_AUTH_SCHEME;
    new_cred = &job->http_options.creds[idx_target][idx_scheme];

    EnterCriticalSection(&job->cs);

    new_cred->Target = cred->Target;
    new_cred->Scheme = cred->Scheme;

    if (cred->Credentials.Basic.UserName)
    {
        free(new_cred->Credentials.Basic.UserName);
        new_cred->Credentials.Basic.UserName = wcsdup(cred->Credentials.Basic.UserName);
    }
    if (cred->Credentials.Basic.Password)
    {
        free(new_cred->Credentials.Basic.Password);
        new_cred->Credentials.Basic.Password = wcsdup(cred->Credentials.Basic.Password);
    }

    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_RemoveCredentials(
    IBackgroundCopyJob5 *iface,
    BG_AUTH_TARGET target,
    BG_AUTH_SCHEME scheme)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    BG_AUTH_CREDENTIALS *new_cred;
    int idx_target, idx_scheme;

    TRACE("%p, %u, %u.\n", iface, target, scheme);

    if ((idx_target = index_from_target(target)) < 0) return BG_E_INVALID_AUTH_TARGET;
    if ((idx_scheme = index_from_scheme(scheme)) < 0) return BG_E_INVALID_AUTH_SCHEME;
    new_cred = &job->http_options.creds[idx_target][idx_scheme];

    EnterCriticalSection(&job->cs);

    new_cred->Target = 0;
    new_cred->Scheme = 0;
    free(new_cred->Credentials.Basic.UserName);
    new_cred->Credentials.Basic.UserName = NULL;
    free(new_cred->Credentials.Basic.Password);
    new_cred->Credentials.Basic.Password = NULL;

    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

/*** IBackgroundCopyJob3 methods ***/

static HRESULT WINAPI BackgroundCopyJob_ReplaceRemotePrefix(
    IBackgroundCopyJob5 *iface,
    LPCWSTR OldPrefix,
    LPCWSTR NewPrefix)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    BackgroundCopyFileImpl *file;
    size_t old_len, new_len;
    BOOL replaced = FALSE;

    TRACE("%p, %s, %s.\n", iface, debugstr_w(OldPrefix), debugstr_w(NewPrefix));

    if (!OldPrefix || !OldPrefix[0] || !NewPrefix || !NewPrefix[0])
        return E_INVALIDARG;

    old_len = lstrlenW(OldPrefix);
    new_len = lstrlenW(NewPrefix);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }

    LIST_FOR_EACH_ENTRY(file, &job->files, BackgroundCopyFileImpl, entryFromJob)
    {
        if (file->info.RemoteName && !wcsnicmp(file->info.RemoteName, OldPrefix, old_len))
        {
            size_t suffix_len = lstrlenW(file->info.RemoteName + old_len);
            WCHAR *updated = malloc((new_len + suffix_len + 1) * sizeof(WCHAR));
            if (!updated)
            {
                LeaveCriticalSection(&job->cs);
                return E_OUTOFMEMORY;
            }
            memcpy(updated, NewPrefix, new_len * sizeof(WCHAR));
            memcpy(updated + new_len, file->info.RemoteName + old_len, (suffix_len + 1) * sizeof(WCHAR));
            free(file->info.RemoteName);
            file->info.RemoteName = updated;
            replaced = TRUE;
        }
    }

    if (replaced)
        update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return replaced ? S_OK : S_FALSE;
}

static HRESULT validate_file_ranges(DWORD count, const BG_FILE_RANGE *ranges)
{
    DWORD i, j;

    for (i = 0; i < count; ++i)
    {
        if (!ranges[i].Length)
            return BG_E_INVALID_RANGE;
        for (j = i + 1; j < count; ++j)
        {
            UINT64 a_start = ranges[i].InitialOffset;
            UINT64 b_start = ranges[j].InitialOffset;
            UINT64 a_end = (ranges[i].Length == BG_LENGTH_TO_EOF) ? ~0ull : (a_start + ranges[i].Length);
            UINT64 b_end = (ranges[j].Length == BG_LENGTH_TO_EOF) ? ~0ull : (b_start + ranges[j].Length);
            if (a_start < b_end && b_start < a_end)
                return BG_E_OVERLAPPING_RANGES;
        }
    }
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_AddFileWithRanges(
    IBackgroundCopyJob5 *iface,
    LPCWSTR RemoteUrl,
    LPCWSTR LocalName,
    DWORD RangeCount,
    BG_FILE_RANGE Ranges[])
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    BackgroundCopyFileImpl *file;
    BG_FILE_RANGE *ranges_copy;
    HRESULT hr;

    TRACE("%p, %s, %s, %lu, %p.\n", iface, debugstr_w(RemoteUrl), debugstr_w(LocalName), RangeCount, Ranges);

    if (!RemoteUrl || !LocalName || !RangeCount || !Ranges)
        return E_INVALIDARG;

    hr = validate_file_ranges(RangeCount, Ranges);
    if (FAILED(hr)) return hr;

    ranges_copy = malloc(RangeCount * sizeof(*ranges_copy));
    if (!ranges_copy) return E_OUTOFMEMORY;
    memcpy(ranges_copy, Ranges, RangeCount * sizeof(*ranges_copy));

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        free(ranges_copy);
        return BG_E_INVALID_STATE;
    }

    hr = BackgroundCopyFileConstructor(job, RemoteUrl, LocalName, &file);
    if (FAILED(hr))
    {
        LeaveCriticalSection(&job->cs);
        free(ranges_copy);
        return hr;
    }

    file->requested_ranges = ranges_copy;
    file->requested_range_count = RangeCount;
    list_add_head(&job->files, &file->entryFromJob);
    job->jobProgress.BytesTotal = BG_SIZE_UNKNOWN;
    ++job->jobProgress.FilesTotal;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);

    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetFileACLFlags(IBackgroundCopyJob5 *iface, DWORD flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %#lx.\n", iface, flags);

    if (flags & ~BG_COPY_FILE_ALL) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->acl_flags = flags;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetFileACLFlags(IBackgroundCopyJob5 *iface, DWORD *flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, flags);

    if (!flags) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *flags = job->acl_flags;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

/*** IBackgroundCopyJob4 methods ***/

static HRESULT WINAPI BackgroundCopyJob_SetPeerCachingFlags(IBackgroundCopyJob5 *iface, DWORD flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %#lx.\n", iface, flags);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->peer_caching_flags = flags;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetPeerCachingFlags(IBackgroundCopyJob5 *iface, DWORD *flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, flags);

    if (!flags) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *flags = job->peer_caching_flags;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetOwnerIntegrityLevel(IBackgroundCopyJob5 *iface, ULONG *level)
{
    TRACE("%p, %p.\n", iface, level);

    if (!level) return E_INVALIDARG;
    *level = SECURITY_MANDATORY_MEDIUM_RID;
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetOwnerElevationState(IBackgroundCopyJob5 *iface, BOOL *elevated)
{
    TRACE("%p, %p.\n", iface, elevated);

    if (!elevated) return E_INVALIDARG;
    *elevated = FALSE;
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_SetMaximumDownloadTime(IBackgroundCopyJob5 *iface, ULONG timeout)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %lu.\n", iface, timeout);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->max_download_time = timeout;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyJob_GetMaximumDownloadTime(IBackgroundCopyJob5 *iface, ULONG *timeout)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);

    TRACE("%p, %p.\n", iface, timeout);

    if (!timeout) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *timeout = job->max_download_time;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

/*** IBackgroundCopyJob5 methods ***/

static HRESULT WINAPI BackgroundCopyJob_SetProperty(IBackgroundCopyJob5 *iface,
        BITS_JOB_PROPERTY_ID id, BITS_JOB_PROPERTY_VALUE value)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p, %u.\n", iface, id);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }

    switch (id)
    {
    case BITS_JOB_PROPERTY_ID_COST_FLAGS:
        job->props.cost_flags = value.Dword;
        break;
    case BITS_JOB_PROPERTY_NOTIFICATION_CLSID:
        job->props.notification_clsid = value.ClsID;
        break;
    case BITS_JOB_PROPERTY_DYNAMIC_CONTENT:
        job->props.dynamic_content = !!value.Enable;
        break;
    case BITS_JOB_PROPERTY_HIGH_PERFORMANCE:
        job->props.high_performance = !!value.Enable;
        break;
    case BITS_JOB_PROPERTY_MAX_DOWNLOAD_SIZE:
        job->props.max_download_size = value.Uint64;
        break;
    case BITS_JOB_PROPERTY_USE_STORED_CREDENTIALS:
        if (value.Target != BG_AUTH_TARGET_SERVER && value.Target != BG_AUTH_TARGET_PROXY)
            hr = BG_E_INVALID_AUTH_TARGET;
        else
            job->props.use_stored_credentials = value.Target;
        break;
    case BITS_JOB_PROPERTY_MINIMUM_NOTIFICATION_INTERVAL_MS:
        job->props.min_notification_interval_ms = value.Dword;
        break;
    case BITS_JOB_PROPERTY_ON_DEMAND_MODE:
        job->props.on_demand_mode = !!value.Enable;
        break;
    default:
        WARN("Unknown BITS_JOB_PROPERTY_ID %u\n", id);
        hr = E_INVALIDARG;
        break;
    }

    if (SUCCEEDED(hr))
        update_modification_time(job);

    LeaveCriticalSection(&job->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyJob_GetProperty(IBackgroundCopyJob5 *iface,
        BITS_JOB_PROPERTY_ID id, BITS_JOB_PROPERTY_VALUE *value)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJob5(iface);
    HRESULT hr = S_OK;

    TRACE("%p, %u, %p.\n", iface, id, value);

    if (!value) return E_INVALIDARG;

    memset(value, 0, sizeof(*value));

    EnterCriticalSection(&job->cs);
    switch (id)
    {
    case BITS_JOB_PROPERTY_ID_COST_FLAGS:
        value->Dword = job->props.cost_flags;
        break;
    case BITS_JOB_PROPERTY_NOTIFICATION_CLSID:
        value->ClsID = job->props.notification_clsid;
        break;
    case BITS_JOB_PROPERTY_DYNAMIC_CONTENT:
        value->Enable = job->props.dynamic_content;
        break;
    case BITS_JOB_PROPERTY_HIGH_PERFORMANCE:
        value->Enable = job->props.high_performance;
        break;
    case BITS_JOB_PROPERTY_MAX_DOWNLOAD_SIZE:
        value->Uint64 = job->props.max_download_size;
        break;
    case BITS_JOB_PROPERTY_USE_STORED_CREDENTIALS:
        value->Target = job->props.use_stored_credentials;
        break;
    case BITS_JOB_PROPERTY_MINIMUM_NOTIFICATION_INTERVAL_MS:
        value->Dword = job->props.min_notification_interval_ms;
        break;
    case BITS_JOB_PROPERTY_ON_DEMAND_MODE:
        value->Enable = job->props.on_demand_mode;
        break;
    default:
        WARN("Unknown BITS_JOB_PROPERTY_ID %u\n", id);
        hr = E_INVALIDARG;
        break;
    }
    LeaveCriticalSection(&job->cs);

    return hr;
}

static const IBackgroundCopyJob5Vtbl BackgroundCopyJobVtbl =
{
    BackgroundCopyJob_QueryInterface,
    BackgroundCopyJob_AddRef,
    BackgroundCopyJob_Release,
    BackgroundCopyJob_AddFileSet,
    BackgroundCopyJob_AddFile,
    BackgroundCopyJob_EnumFiles,
    BackgroundCopyJob_Suspend,
    BackgroundCopyJob_Resume,
    BackgroundCopyJob_Cancel,
    BackgroundCopyJob_Complete,
    BackgroundCopyJob_GetId,
    BackgroundCopyJob_GetType,
    BackgroundCopyJob_GetProgress,
    BackgroundCopyJob_GetTimes,
    BackgroundCopyJob_GetState,
    BackgroundCopyJob_GetError,
    BackgroundCopyJob_GetOwner,
    BackgroundCopyJob_SetDisplayName,
    BackgroundCopyJob_GetDisplayName,
    BackgroundCopyJob_SetDescription,
    BackgroundCopyJob_GetDescription,
    BackgroundCopyJob_SetPriority,
    BackgroundCopyJob_GetPriority,
    BackgroundCopyJob_SetNotifyFlags,
    BackgroundCopyJob_GetNotifyFlags,
    BackgroundCopyJob_SetNotifyInterface,
    BackgroundCopyJob_GetNotifyInterface,
    BackgroundCopyJob_SetMinimumRetryDelay,
    BackgroundCopyJob_GetMinimumRetryDelay,
    BackgroundCopyJob_SetNoProgressTimeout,
    BackgroundCopyJob_GetNoProgressTimeout,
    BackgroundCopyJob_GetErrorCount,
    BackgroundCopyJob_SetProxySettings,
    BackgroundCopyJob_GetProxySettings,
    BackgroundCopyJob_TakeOwnership,
    BackgroundCopyJob_SetNotifyCmdLine,
    BackgroundCopyJob_GetNotifyCmdLine,
    BackgroundCopyJob_GetReplyProgress,
    BackgroundCopyJob_GetReplyData,
    BackgroundCopyJob_SetReplyFileName,
    BackgroundCopyJob_GetReplyFileName,
    BackgroundCopyJob_SetCredentials,
    BackgroundCopyJob_RemoveCredentials,
    BackgroundCopyJob_ReplaceRemotePrefix,
    BackgroundCopyJob_AddFileWithRanges,
    BackgroundCopyJob_SetFileACLFlags,
    BackgroundCopyJob_GetFileACLFlags,
    BackgroundCopyJob_SetPeerCachingFlags,
    BackgroundCopyJob_GetPeerCachingFlags,
    BackgroundCopyJob_GetOwnerIntegrityLevel,
    BackgroundCopyJob_GetOwnerElevationState,
    BackgroundCopyJob_SetMaximumDownloadTime,
    BackgroundCopyJob_GetMaximumDownloadTime,
    BackgroundCopyJob_SetProperty,
    BackgroundCopyJob_GetProperty,
};

/*** IBackgroundCopyJobHttpOptions / 2 / 3 methods ***/

static inline BackgroundCopyJobImpl *impl_from_IBackgroundCopyJobHttpOptions3(
    IBackgroundCopyJobHttpOptions3 *iface)
{
    return CONTAINING_RECORD(iface, BackgroundCopyJobImpl, IBackgroundCopyJobHttpOptions3_iface);
}

static HRESULT WINAPI http_options_QueryInterface(
    IBackgroundCopyJobHttpOptions3 *iface,
    REFIID riid,
    void **ppvObject)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);
    return IBackgroundCopyJob5_QueryInterface(&job->IBackgroundCopyJob5_iface, riid, ppvObject);
}

static ULONG WINAPI http_options_AddRef(
    IBackgroundCopyJobHttpOptions3 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);
    return IBackgroundCopyJob5_AddRef(&job->IBackgroundCopyJob5_iface);
}

static ULONG WINAPI http_options_Release(
    IBackgroundCopyJobHttpOptions3 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);
    return IBackgroundCopyJob5_Release(&job->IBackgroundCopyJob5_iface);
}

static HRESULT WINAPI http_options_SetClientCertificateByID(
    IBackgroundCopyJobHttpOptions3 *iface,
    BG_CERT_STORE_LOCATION StoreLocation,
    LPCWSTR StoreName,
    BYTE *pCertHashBlob)
{
    FIXME("(%p)->(%u, %s, %p): stub\n", iface, StoreLocation, debugstr_w(StoreName), pCertHashBlob);
    return E_NOTIMPL;
}

static HRESULT WINAPI http_options_SetClientCertificateByName(
    IBackgroundCopyJobHttpOptions3 *iface,
    BG_CERT_STORE_LOCATION StoreLocation,
    LPCWSTR StoreName,
    LPCWSTR SubjectName)
{
    FIXME("(%p)->(%u, %s, %s): stub\n", iface, StoreLocation, debugstr_w(StoreName), debugstr_w(SubjectName));
    return E_NOTIMPL;
}

static HRESULT WINAPI http_options_RemoveClientCertificate(
    IBackgroundCopyJobHttpOptions3 *iface)
{
    FIXME("(%p): stub\n", iface);
    return E_NOTIMPL;
}

static HRESULT WINAPI http_options_GetClientCertificate(
    IBackgroundCopyJobHttpOptions3 *iface,
    BG_CERT_STORE_LOCATION *pStoreLocation,
    LPWSTR *pStoreName,
    BYTE **ppCertHashBlob,
    LPWSTR *pSubjectName)
{
    FIXME("(%p)->(%p, %p, %p, %p): stub\n", iface, pStoreLocation, pStoreName, ppCertHashBlob, pSubjectName);
    return E_NOTIMPL;
}

static HRESULT WINAPI http_options_SetCustomHeaders(
    IBackgroundCopyJobHttpOptions3 *iface,
    LPCWSTR RequestHeaders)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);

    TRACE("(%p)->(%s)\n", iface, debugstr_w(RequestHeaders));

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }

    if (RequestHeaders)
    {
        WCHAR *headers = wcsdup(RequestHeaders);
        if (!headers)
        {
            LeaveCriticalSection(&job->cs);
            return E_OUTOFMEMORY;
        }
        free(job->http_options.headers);
        job->http_options.headers = headers;
    }
    else
    {
        free(job->http_options.headers);
        job->http_options.headers = NULL;
    }

    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI http_options_GetCustomHeaders(
    IBackgroundCopyJobHttpOptions3 *iface,
    LPWSTR *pRequestHeaders)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);

    TRACE("(%p)->(%p)\n", iface, pRequestHeaders);

    if (!pRequestHeaders) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);

    if (job->http_options.headers_write_only)
    {
        *pRequestHeaders = NULL;
        LeaveCriticalSection(&job->cs);
        return E_ACCESSDENIED;
    }

    if (job->http_options.headers)
    {
        WCHAR *headers = co_strdupW(job->http_options.headers);
        if (!headers)
        {
            LeaveCriticalSection(&job->cs);
            return E_OUTOFMEMORY;
        }
        *pRequestHeaders = headers;
        LeaveCriticalSection(&job->cs);
        return S_OK;
    }

    *pRequestHeaders = NULL;
    LeaveCriticalSection(&job->cs);
    return S_FALSE;
}

static HRESULT WINAPI http_options_SetSecurityFlags(
    IBackgroundCopyJobHttpOptions3 *iface,
    ULONG Flags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);

    TRACE("(%p)->(0x%08lx)\n", iface, Flags);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->http_options.flags = Flags;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI http_options_GetSecurityFlags(
    IBackgroundCopyJobHttpOptions3 *iface,
    ULONG *pFlags)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);

    TRACE("(%p)->(%p)\n", iface, pFlags);

    if (!pFlags) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *pFlags = job->http_options.flags;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI http_options_SetHttpMethod(
    IBackgroundCopyJobHttpOptions3 *iface,
    LPCWSTR method)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);
    WCHAR *dup;

    TRACE("(%p)->(%s)\n", iface, debugstr_w(method));

    if (!method || !method[0]) return E_INVALIDARG;
    if (!(dup = wcsdup(method))) return E_OUTOFMEMORY;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        free(dup);
        return BG_E_INVALID_STATE;
    }
    free(job->http_options.http_method);
    job->http_options.http_method = dup;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI http_options_GetHttpMethod(
    IBackgroundCopyJobHttpOptions3 *iface,
    LPWSTR *method)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);
    HRESULT hr;

    TRACE("(%p)->(%p)\n", iface, method);

    if (!method) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    hr = return_strval(job->http_options.http_method ? job->http_options.http_method : L"GET", method);
    LeaveCriticalSection(&job->cs);
    return hr;
}

static HRESULT WINAPI http_options_SetServerCertificateValidationInterface(
    IBackgroundCopyJobHttpOptions3 *iface,
    IUnknown *certValidationCallback)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);
    IBackgroundCopyServerCertificateValidationCallback *cb = NULL;
    HRESULT hr = S_OK;

    TRACE("(%p)->(%p)\n", iface, certValidationCallback);

    if (certValidationCallback)
    {
        hr = IUnknown_QueryInterface(certValidationCallback,
                &IID_IBackgroundCopyServerCertificateValidationCallback, (void **)&cb);
        if (FAILED(hr))
            return hr;
    }

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        if (cb) IBackgroundCopyServerCertificateValidationCallback_Release(cb);
        return BG_E_INVALID_STATE;
    }
    if (job->http_options.cert_validation_cb)
        IBackgroundCopyServerCertificateValidationCallback_Release(job->http_options.cert_validation_cb);
    job->http_options.cert_validation_cb = cb;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI http_options_MakeCustomHeadersWriteOnly(
    IBackgroundCopyJobHttpOptions3 *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBackgroundCopyJobHttpOptions3(iface);

    TRACE("(%p)\n", iface);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->http_options.headers_write_only = TRUE;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static const IBackgroundCopyJobHttpOptions3Vtbl http_options_vtbl =
{
    http_options_QueryInterface,
    http_options_AddRef,
    http_options_Release,
    http_options_SetClientCertificateByID,
    http_options_SetClientCertificateByName,
    http_options_RemoveClientCertificate,
    http_options_GetClientCertificate,
    http_options_SetCustomHeaders,
    http_options_GetCustomHeaders,
    http_options_SetSecurityFlags,
    http_options_GetSecurityFlags,
    http_options_SetHttpMethod,
    http_options_GetHttpMethod,
    http_options_SetServerCertificateValidationInterface,
    http_options_MakeCustomHeadersWriteOnly
};

/*** IBitsTokenOptions methods ***/

static inline BackgroundCopyJobImpl *impl_from_IBitsTokenOptions(IBitsTokenOptions *iface)
{
    return CONTAINING_RECORD(iface, BackgroundCopyJobImpl, IBitsTokenOptions_iface);
}

static HRESULT WINAPI token_options_QueryInterface(IBitsTokenOptions *iface, REFIID riid, void **ppv)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);
    return IBackgroundCopyJob5_QueryInterface(&job->IBackgroundCopyJob5_iface, riid, ppv);
}

static ULONG WINAPI token_options_AddRef(IBitsTokenOptions *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);
    return IBackgroundCopyJob5_AddRef(&job->IBackgroundCopyJob5_iface);
}

static ULONG WINAPI token_options_Release(IBitsTokenOptions *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);
    return IBackgroundCopyJob5_Release(&job->IBackgroundCopyJob5_iface);
}

static HRESULT WINAPI token_options_SetHelperTokenFlags(IBitsTokenOptions *iface, DWORD UsageFlags)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);

    TRACE("(%p)->(0x%lx)\n", iface, UsageFlags);

    if (UsageFlags & ~(BG_TOKEN_LOCAL_FILE | BG_TOKEN_NETWORK))
        return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->token_options.usage_flags = UsageFlags;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI token_options_GetHelperTokenFlags(IBitsTokenOptions *iface, DWORD *pFlags)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);

    TRACE("(%p)->(%p)\n", iface, pFlags);

    if (!pFlags) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    *pFlags = job->token_options.usage_flags;
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI token_options_SetHelperToken(IBitsTokenOptions *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);
    WCHAR *sid;

    TRACE("(%p)\n", iface);

    if (!(sid = get_current_user_sid()))
        return E_OUTOFMEMORY;

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        free(sid);
        return BG_E_INVALID_STATE;
    }
    free(job->token_options.helper_token_sid);
    job->token_options.helper_token_sid = sid;
    job->token_options.has_helper_token = TRUE;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI token_options_ClearHelperToken(IBitsTokenOptions *iface)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);

    TRACE("(%p)\n", iface);

    EnterCriticalSection(&job->cs);
    if (is_job_done(job))
    {
        LeaveCriticalSection(&job->cs);
        return BG_E_INVALID_STATE;
    }
    job->token_options.has_helper_token = FALSE;
    free(job->token_options.helper_token_sid);
    job->token_options.helper_token_sid = NULL;
    update_modification_time(job);
    LeaveCriticalSection(&job->cs);
    return S_OK;
}

static HRESULT WINAPI token_options_GetHelperTokenSid(IBitsTokenOptions *iface, LPWSTR *pSid)
{
    BackgroundCopyJobImpl *job = impl_from_IBitsTokenOptions(iface);
    HRESULT hr;

    TRACE("(%p)->(%p)\n", iface, pSid);

    if (!pSid) return E_INVALIDARG;

    EnterCriticalSection(&job->cs);
    if (!job->token_options.has_helper_token || !job->token_options.helper_token_sid)
    {
        *pSid = NULL;
        hr = S_FALSE;
    }
    else
    {
        hr = return_strval(job->token_options.helper_token_sid, pSid);
    }
    LeaveCriticalSection(&job->cs);
    return hr;
}

static const IBitsTokenOptionsVtbl token_options_vtbl =
{
    token_options_QueryInterface,
    token_options_AddRef,
    token_options_Release,
    token_options_SetHelperTokenFlags,
    token_options_GetHelperTokenFlags,
    token_options_SetHelperToken,
    token_options_ClearHelperToken,
    token_options_GetHelperTokenSid
};

HRESULT BackgroundCopyJobConstructor(LPCWSTR displayName, BG_JOB_TYPE type, GUID *job_id, BackgroundCopyJobImpl **job)
{
    HRESULT hr;
    BackgroundCopyJobImpl *This;

    TRACE("(%s,%d,%p)\n", debugstr_w(displayName), type, job);

    This = calloc(1, sizeof(*This));
    if (!This)
        return E_OUTOFMEMORY;

    This->IBackgroundCopyJob5_iface.lpVtbl = &BackgroundCopyJobVtbl;
    This->IBackgroundCopyJobHttpOptions3_iface.lpVtbl = &http_options_vtbl;
    This->IBitsTokenOptions_iface.lpVtbl = &token_options_vtbl;
    InitializeCriticalSectionEx(&This->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO);
    This->cs.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": BackgroundCopyJobImpl.cs");

    This->ref = 1;
    This->type = type;

    This->displayName = wcsdup(displayName);
    if (!This->displayName)
    {
        This->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&This->cs);
        free(This);
        return E_OUTOFMEMORY;
    }

    hr = CoCreateGuid(&This->jobId);
    if (FAILED(hr))
    {
        This->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection(&This->cs);
        free(This->displayName);
        free(This);
        return hr;
    }
    *job_id = This->jobId;

    list_init(&This->files);
    GetSystemTimeAsFileTime(&This->times.CreationTime);
    This->times.ModificationTime = This->times.CreationTime;
    This->priority = BG_JOB_PRIORITY_NORMAL;
    This->state = BG_JOB_STATE_SUSPENDED;
    This->notify_flags = BG_NOTIFY_JOB_ERROR | BG_NOTIFY_JOB_TRANSFERRED;
    This->min_retry_delay = 600;
    This->no_progress_timeout = 1209600;
    This->max_download_time = 7776000;
    This->proxy_usage = BG_JOB_PROXY_USAGE_PRECONFIG;

    This->props.cost_flags = BITS_COST_STATE_TRANSFER_STANDARD;
    This->props.min_notification_interval_ms = 500;

    This->wait   = CreateEventW(NULL, FALSE, FALSE, NULL);
    This->cancel = CreateEventW(NULL, FALSE, FALSE, NULL);
    This->done   = CreateEventW(NULL, FALSE, FALSE, NULL);

    *job = This;

    TRACE("created job %s:%p\n", debugstr_guid(&This->jobId), This);

    return S_OK;
}

void processJob(BackgroundCopyJobImpl *job)
{
    for (;;)
    {
        BackgroundCopyFileImpl *file;
        BOOL done = TRUE;

        EnterCriticalSection(&job->cs);
        LIST_FOR_EACH_ENTRY(file, &job->files, BackgroundCopyFileImpl, entryFromJob)
            if (!file->fileProgress.Completed)
            {
                done = FALSE;
                break;
            }
        LeaveCriticalSection(&job->cs);
        if (done)
        {
            IBackgroundCopyCallback3 *callback = NULL;

            transitionJobState(job, BG_JOB_STATE_QUEUED, BG_JOB_STATE_TRANSFERRED);
            EnterCriticalSection(&job->cs);
            if (job->callback && (job->notify_flags & BG_NOTIFY_JOB_TRANSFERRED) &&
                !(job->notify_flags & BG_NOTIFY_DISABLE))
            {
                callback = job->callback;
                IBackgroundCopyCallback3_AddRef(callback);
            }
            LeaveCriticalSection(&job->cs);

            if (callback)
            {
                TRACE("Calling JobTransferred -->\n");
                IBackgroundCopyCallback3_JobTransferred(callback, (IBackgroundCopyJob *)&job->IBackgroundCopyJob5_iface);
                TRACE("Called JobTransferred <--\n");
                IBackgroundCopyCallback3_Release(callback);
            }
            return;
        }

        if (!processFile(file, job))
            return;
    }
}
