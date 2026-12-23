/*
 * Queue Manager (BITS) File
 *
 * Copyright 2007, 2008 Google (Roy Shea, Dan Hipschman)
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
#include <stdio.h>

#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winreg.h"
#include "winhttp.h"
#define COBJMACROS
#include "qmgr.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(qmgr);

static inline BackgroundCopyFileImpl *impl_from_IBackgroundCopyFile6(
    IBackgroundCopyFile6 *iface)
{
    return CONTAINING_RECORD(iface, BackgroundCopyFileImpl, IBackgroundCopyFile6_iface);
}

static HRESULT WINAPI BackgroundCopyFile_QueryInterface(
    IBackgroundCopyFile6 *iface,
    REFIID riid,
    void **obj)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%s %p)\n", file, debugstr_guid(riid), obj);

    if (!obj) return E_POINTER;

    if (IsEqualGUID(riid, &IID_IUnknown) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyFile) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyFile2) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyFile3) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyFile4) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyFile5) ||
        IsEqualGUID(riid, &IID_IBackgroundCopyFile6))
    {
        *obj = iface;
    }
    else
    {
        *obj = NULL;
        return E_NOINTERFACE;
    }

    IBackgroundCopyFile6_AddRef(iface);
    return S_OK;
}

static ULONG WINAPI BackgroundCopyFile_AddRef(
    IBackgroundCopyFile6 *iface)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    ULONG ref = InterlockedIncrement(&file->ref);
    TRACE("(%p)->(%ld)\n", file, ref);
    return ref;
}

static ULONG WINAPI BackgroundCopyFile_Release(
    IBackgroundCopyFile6 *iface)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    ULONG ref = InterlockedDecrement(&file->ref);

    TRACE("(%p)->(%ld)\n", file, ref);

    if (ref == 0)
    {
        IBackgroundCopyJob5_Release(&file->owner->IBackgroundCopyJob5_iface);
        free(file->info.LocalName);
        free(file->info.RemoteName);
        free(file->http_response_headers);
        free(file->requested_ranges);
        free(file->filled_ranges);
        free(file);
    }

    return ref;
}

/* Get the remote name of a background copy file */
static HRESULT WINAPI BackgroundCopyFile_GetRemoteName(
    IBackgroundCopyFile6 *iface,
    LPWSTR *pVal)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    HRESULT hr;

    TRACE("(%p)->(%p)\n", file, pVal);

    EnterCriticalSection(&file->owner->cs);
    hr = return_strval(file->info.RemoteName, pVal);
    LeaveCriticalSection(&file->owner->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyFile_GetLocalName(
    IBackgroundCopyFile6 *iface,
    LPWSTR *pVal)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    HRESULT hr;

    TRACE("(%p)->(%p)\n", file, pVal);

    EnterCriticalSection(&file->owner->cs);
    hr = return_strval(file->info.LocalName, pVal);
    LeaveCriticalSection(&file->owner->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyFile_GetProgress(
    IBackgroundCopyFile6 *iface,
    BG_FILE_PROGRESS *pVal)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%p)\n", file, pVal);

    if (!pVal) return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    *pVal = file->fileProgress;
    LeaveCriticalSection(&file->owner->cs);

    return S_OK;
}

/*** IBackgroundCopyFile2 methods ***/

static HRESULT WINAPI BackgroundCopyFile_GetFileRanges(
    IBackgroundCopyFile6 *iface,
    DWORD *RangeCount,
    BG_FILE_RANGE **Ranges)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    BG_FILE_RANGE *out;
    DWORD count;

    TRACE("(%p)->(%p %p)\n", file, RangeCount, Ranges);

    if (!Ranges) return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    if (file->requested_range_count > 0)
    {
        count = file->requested_range_count;
        out = CoTaskMemAlloc(count * sizeof(*out));
        if (out)
            memcpy(out, file->requested_ranges, count * sizeof(*out));
    }
    else
    {
        count = 1;
        out = CoTaskMemAlloc(sizeof(*out));
        if (out)
        {
            out[0].InitialOffset = 0;
            out[0].Length = BG_LENGTH_TO_EOF;
        }
    }
    LeaveCriticalSection(&file->owner->cs);

    if (!out) return E_OUTOFMEMORY;
    if (RangeCount) *RangeCount = count;
    *Ranges = out;
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyFile_SetRemoteName(
    IBackgroundCopyFile6 *iface,
    LPCWSTR Val)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    WCHAR *dup;

    TRACE("(%p)->(%s)\n", file, debugstr_w(Val));

    if (!Val || !Val[0]) return E_INVALIDARG;
    if (!(dup = wcsdup(Val))) return E_OUTOFMEMORY;

    EnterCriticalSection(&file->owner->cs);
    if (file->owner->state == BG_JOB_STATE_CANCELLED ||
        file->owner->state == BG_JOB_STATE_ACKNOWLEDGED)
    {
        LeaveCriticalSection(&file->owner->cs);
        free(dup);
        return BG_E_INVALID_STATE;
    }
    free(file->info.RemoteName);
    file->info.RemoteName = dup;
    LeaveCriticalSection(&file->owner->cs);
    return S_OK;
}

/*** IBackgroundCopyFile3 methods ***/

static HRESULT WINAPI BackgroundCopyFile_GetTemporaryName(
    IBackgroundCopyFile6 *iface,
    LPWSTR *pFilename)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    HRESULT hr;

    TRACE("(%p)->(%p)\n", file, pFilename);

    if (!pFilename) return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    hr = return_strval(file->tempFileName, pFilename);
    LeaveCriticalSection(&file->owner->cs);
    return hr;
}

static HRESULT WINAPI BackgroundCopyFile_SetValidationState(
    IBackgroundCopyFile6 *iface,
    BOOL state)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%d)\n", file, state);

    EnterCriticalSection(&file->owner->cs);
    file->validation_state = !!state;
    LeaveCriticalSection(&file->owner->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyFile_GetValidationState(
    IBackgroundCopyFile6 *iface,
    BOOL *pState)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%p)\n", file, pState);

    if (!pState) return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    *pState = file->validation_state;
    LeaveCriticalSection(&file->owner->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyFile_IsDownloadedFromPeer(
    IBackgroundCopyFile6 *iface,
    BOOL *pVal)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%p)\n", file, pVal);

    if (!pVal) return E_INVALIDARG;
    *pVal = FALSE;
    return S_OK;
}

/*** IBackgroundCopyFile4 methods ***/

static HRESULT WINAPI BackgroundCopyFile_GetPeerDownloadStats(
    IBackgroundCopyFile6 *iface,
    UINT64 *pFromOrigin,
    UINT64 *pFromPeers)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%p %p)\n", file, pFromOrigin, pFromPeers);

    if (!pFromOrigin || !pFromPeers) return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    *pFromOrigin = file->fileProgress.BytesTransferred;
    *pFromPeers = 0;
    LeaveCriticalSection(&file->owner->cs);
    return S_OK;
}

/*** IBackgroundCopyFile5 methods ***/

static HRESULT WINAPI BackgroundCopyFile_SetProperty(
    IBackgroundCopyFile6 *iface,
    BITS_FILE_PROPERTY_ID id,
    BITS_FILE_PROPERTY_VALUE value)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%u)\n", file, id);

    if (id == BITS_FILE_PROPERTY_ID_HTTP_RESPONSE_HEADERS)
        return E_ACCESSDENIED;
    return E_INVALIDARG;
}

static HRESULT WINAPI BackgroundCopyFile_GetProperty(
    IBackgroundCopyFile6 *iface,
    BITS_FILE_PROPERTY_ID id,
    BITS_FILE_PROPERTY_VALUE *value)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    HRESULT hr;

    TRACE("(%p)->(%u %p)\n", file, id, value);

    if (!value) return E_INVALIDARG;
    memset(value, 0, sizeof(*value));

    if (id != BITS_FILE_PROPERTY_ID_HTTP_RESPONSE_HEADERS)
        return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    hr = return_strval(file->http_response_headers ? file->http_response_headers : L"", &value->String);
    LeaveCriticalSection(&file->owner->cs);
    return hr;
}

/*** IBackgroundCopyFile6 methods ***/

static HRESULT WINAPI BackgroundCopyFile_UpdateDownloadPosition(
    IBackgroundCopyFile6 *iface,
    UINT64 offset)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);

    TRACE("(%p)->(%s)\n", file, wine_dbgstr_longlong(offset));

    EnterCriticalSection(&file->owner->cs);
    file->download_position = offset;
    LeaveCriticalSection(&file->owner->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyFile_RequestFileRanges(
    IBackgroundCopyFile6 *iface,
    DWORD rangeCount,
    const BG_FILE_RANGE ranges[])
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    BG_FILE_RANGE *new_ranges;
    DWORD i;

    TRACE("(%p)->(%lu %p)\n", file, rangeCount, ranges);

    if (!rangeCount || !ranges) return E_INVALIDARG;
    for (i = 0; i < rangeCount; ++i)
    {
        if (!ranges[i].Length)
            return BG_E_INVALID_RANGE;
    }

    EnterCriticalSection(&file->owner->cs);
    new_ranges = realloc(file->requested_ranges,
            (file->requested_range_count + rangeCount) * sizeof(*new_ranges));
    if (!new_ranges)
    {
        LeaveCriticalSection(&file->owner->cs);
        return E_OUTOFMEMORY;
    }
    memcpy(new_ranges + file->requested_range_count, ranges, rangeCount * sizeof(*new_ranges));
    file->requested_ranges = new_ranges;
    file->requested_range_count += rangeCount;
    LeaveCriticalSection(&file->owner->cs);
    return S_OK;
}

static HRESULT WINAPI BackgroundCopyFile_GetFilledFileRanges(
    IBackgroundCopyFile6 *iface,
    DWORD *rangeCount,
    BG_FILE_RANGE **ranges)
{
    BackgroundCopyFileImpl *file = impl_from_IBackgroundCopyFile6(iface);
    BG_FILE_RANGE *out = NULL;
    DWORD count = 0;

    TRACE("(%p)->(%p %p)\n", file, rangeCount, ranges);

    if (!rangeCount || !ranges) return E_INVALIDARG;

    EnterCriticalSection(&file->owner->cs);
    if (file->filled_range_count > 0)
    {
        count = file->filled_range_count;
        out = CoTaskMemAlloc(count * sizeof(*out));
        if (!out)
        {
            LeaveCriticalSection(&file->owner->cs);
            return E_OUTOFMEMORY;
        }
        memcpy(out, file->filled_ranges, count * sizeof(*out));
    }
    else if (file->fileProgress.Completed && file->fileProgress.BytesTransferred > 0)
    {
        count = 1;
        out = CoTaskMemAlloc(sizeof(*out));
        if (!out)
        {
            LeaveCriticalSection(&file->owner->cs);
            return E_OUTOFMEMORY;
        }
        out[0].InitialOffset = 0;
        out[0].Length = file->fileProgress.BytesTransferred;
    }
    LeaveCriticalSection(&file->owner->cs);

    *rangeCount = count;
    *ranges = out;
    return S_OK;
}

static const IBackgroundCopyFile6Vtbl BackgroundCopyFile6Vtbl =
{
    BackgroundCopyFile_QueryInterface,
    BackgroundCopyFile_AddRef,
    BackgroundCopyFile_Release,
    BackgroundCopyFile_GetRemoteName,
    BackgroundCopyFile_GetLocalName,
    BackgroundCopyFile_GetProgress,
    BackgroundCopyFile_GetFileRanges,
    BackgroundCopyFile_SetRemoteName,
    BackgroundCopyFile_GetTemporaryName,
    BackgroundCopyFile_SetValidationState,
    BackgroundCopyFile_GetValidationState,
    BackgroundCopyFile_IsDownloadedFromPeer,
    BackgroundCopyFile_GetPeerDownloadStats,
    BackgroundCopyFile_SetProperty,
    BackgroundCopyFile_GetProperty,
    BackgroundCopyFile_UpdateDownloadPosition,
    BackgroundCopyFile_RequestFileRanges,
    BackgroundCopyFile_GetFilledFileRanges
};

HRESULT BackgroundCopyFileConstructor(BackgroundCopyJobImpl *owner,
                                      LPCWSTR remoteName, LPCWSTR localName,
                                      BackgroundCopyFileImpl **file)
{
    BackgroundCopyFileImpl *This;

    TRACE("(%s, %s, %p)\n", debugstr_w(remoteName), debugstr_w(localName), file);

    This = calloc(1, sizeof(*This));
    if (!This)
        return E_OUTOFMEMORY;

    This->info.RemoteName = wcsdup(remoteName);
    if (!This->info.RemoteName)
    {
        free(This);
        return E_OUTOFMEMORY;
    }

    This->info.LocalName = wcsdup(localName);
    if (!This->info.LocalName)
    {
        free(This->info.RemoteName);
        free(This);
        return E_OUTOFMEMORY;
    }

    This->IBackgroundCopyFile6_iface.lpVtbl = &BackgroundCopyFile6Vtbl;
    This->ref = 1;
    This->fileProgress.BytesTotal = BG_SIZE_UNKNOWN;
    This->owner = owner;
    IBackgroundCopyJob5_AddRef(&owner->IBackgroundCopyJob5_iface);

    *file = This;
    return S_OK;
}

static HRESULT hresult_from_http_response(DWORD code)
{
    if (code >= 200 && code < 300)
        return S_OK;
    if (code >= 400 && code < 600)
        return (HRESULT)(0x80190000u | code);

    FIXME("unhandled response code %lu\n", code);
    return S_OK;
}

static void capture_response_headers(HINTERNET handle, BackgroundCopyFileImpl *file)
{
    DWORD size = 0;

    if (!WinHttpQueryHeaders(handle, WINHTTP_QUERY_RAW_HEADERS_CRLF, NULL, NULL, &size, NULL) &&
        GetLastError() == ERROR_INSUFFICIENT_BUFFER && size)
    {
        WCHAR *buf = malloc(size);
        if (buf && WinHttpQueryHeaders(handle, WINHTTP_QUERY_RAW_HEADERS_CRLF, NULL, buf, &size, NULL))
        {
            EnterCriticalSection(&file->owner->cs);
            free(file->http_response_headers);
            file->http_response_headers = buf;
            LeaveCriticalSection(&file->owner->cs);
            return;
        }
        free(buf);
    }
}

static void CALLBACK progress_callback_http(HINTERNET handle, DWORD_PTR context, DWORD status,
                                            LPVOID buf, DWORD buflen)
{
    BackgroundCopyFileImpl *file = (BackgroundCopyFileImpl *)context;
    BackgroundCopyJobImpl *job = file->owner;

    TRACE("%p, %p, %lx, %p, %lu\n", handle, file, status, buf, buflen);

    switch (status)
    {
    case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
    {
        DWORD code, len, size;

        capture_response_headers(handle, file);

        size = sizeof(code);
        if (WinHttpQueryHeaders(handle, WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                                NULL, &code, &size, NULL))
        {
            if ((job->error.code = hresult_from_http_response(code)))
            {
                EnterCriticalSection(&job->cs);

                job->error.context = BG_ERROR_CONTEXT_REMOTE_FILE;
                if (job->error.file) IBackgroundCopyFile6_Release(job->error.file);
                job->error.file = &file->IBackgroundCopyFile6_iface;
                IBackgroundCopyFile6_AddRef(job->error.file);

                LeaveCriticalSection(&job->cs);
                transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_ERROR);
            }
            else
            {
                EnterCriticalSection(&job->cs);

                job->error.context = 0;
                if (job->error.file)
                {
                    IBackgroundCopyFile6_Release(job->error.file);
                    job->error.file = NULL;
                }

                LeaveCriticalSection(&job->cs);
            }
        }
        size = sizeof(len);
        if (WinHttpQueryHeaders(handle, WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,
                                NULL, &len, &size, NULL))
        {
            EnterCriticalSection(&job->cs);
            if (file->fileProgress.BytesTotal == BG_SIZE_UNKNOWN)
                file->fileProgress.BytesTotal = len;
            LeaveCriticalSection(&job->cs);
        }
        break;
    }
    case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
    {
        file->read_size = buflen;
        break;
    }
    case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
    {
        WINHTTP_ASYNC_RESULT *result = (WINHTTP_ASYNC_RESULT *)buf;
        EnterCriticalSection(&job->cs);
        job->error.context = BG_ERROR_CONTEXT_GENERAL_TRANSPORT;
        job->error.code = HRESULT_FROM_WIN32(result->dwError);
        if (job->error.file) IBackgroundCopyFile6_Release(job->error.file);
        job->error.file = &file->IBackgroundCopyFile6_iface;
        IBackgroundCopyFile6_AddRef(job->error.file);
        LeaveCriticalSection(&job->cs);
        transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_ERROR);
        break;
    }
    default: break;
    }

    SetEvent(job->wait);
}

static DWORD wait_for_completion(BackgroundCopyJobImpl *job)
{
    HANDLE handles[2] = {job->wait, job->cancel};
    DWORD error = ERROR_SUCCESS;

    switch (WaitForMultipleObjects(2, handles, FALSE, INFINITE))
    {
    case WAIT_OBJECT_0:
        break;

    case WAIT_OBJECT_0 + 1:
        error = ERROR_CANCELLED;
        if (job->state != BG_JOB_STATE_SUSPENDED)
            transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_CANCELLED);
        break;

    default:
        error = GetLastError();
        transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_ERROR);
        break;
    }

    return error;
}

static UINT target_from_index(UINT index)
{
    switch (index)
    {
    case 0: return WINHTTP_AUTH_TARGET_SERVER;
    case 1: return WINHTTP_AUTH_TARGET_PROXY;
    default:
        ERR("unhandled index %u\n", index);
        break;
    }
    return 0;
}

static UINT scheme_from_index(UINT index)
{
    switch (index)
    {
    case 0: return WINHTTP_AUTH_SCHEME_BASIC;
    case 1: return WINHTTP_AUTH_SCHEME_DIGEST;
    case 2: return WINHTTP_AUTH_SCHEME_NTLM;
    case 3: return WINHTTP_AUTH_SCHEME_NEGOTIATE;
    case 4: return WINHTTP_AUTH_SCHEME_PASSPORT;
    default:
        ERR("unhandled index %u\n", index);
        break;
    }
    return 0;
}

static BOOL set_request_credentials(HINTERNET req, BackgroundCopyJobImpl *job)
{
    UINT i, j;

    for (i = 0; i < BG_AUTH_TARGET_PROXY; i++)
    {
        UINT target = target_from_index(i);
        for (j = 0; j < BG_AUTH_SCHEME_PASSPORT; j++)
        {
            UINT scheme = scheme_from_index(j);
            const WCHAR *username = job->http_options.creds[i][j].Credentials.Basic.UserName;
            const WCHAR *password = job->http_options.creds[i][j].Credentials.Basic.Password;

            if (!username) continue;
            if (!WinHttpSetCredentials(req, target, scheme, username, password, NULL)) return FALSE;
        }
    }
    return TRUE;
}

static void apply_security_flags(HINTERNET req, ULONG bits_flags)
{
    DWORD winhttp_flags = 0;

    if (bits_flags & BG_SSL_IGNORE_CERT_CN_INVALID)
        winhttp_flags |= SECURITY_FLAG_IGNORE_CERT_CN_INVALID;
    if (bits_flags & BG_SSL_IGNORE_CERT_DATE_INVALID)
        winhttp_flags |= SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
    if (bits_flags & BG_SSL_IGNORE_UNKNOWN_CA)
        winhttp_flags |= SECURITY_FLAG_IGNORE_UNKNOWN_CA;
    if (bits_flags & BG_SSL_IGNORE_CERT_WRONG_USAGE)
        winhttp_flags |= SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;

    if (winhttp_flags)
        WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &winhttp_flags, sizeof(winhttp_flags));
}

static BOOL record_filled_range(BackgroundCopyFileImpl *file, UINT64 offset, UINT64 length)
{
    BG_FILE_RANGE *updated;

    if (!length) return TRUE;

    EnterCriticalSection(&file->owner->cs);
    updated = realloc(file->filled_ranges, (file->filled_range_count + 1) * sizeof(*updated));
    if (!updated)
    {
        LeaveCriticalSection(&file->owner->cs);
        return FALSE;
    }
    updated[file->filled_range_count].InitialOffset = offset;
    updated[file->filled_range_count].Length = length;
    file->filled_ranges = updated;
    file->filled_range_count++;
    LeaveCriticalSection(&file->owner->cs);
    return TRUE;
}

static BOOL transfer_http_range(HINTERNET con, BackgroundCopyFileImpl *file,
                                URL_COMPONENTSW *uc, HANDLE handle,
                                const BG_FILE_RANGE *range)
{
    BackgroundCopyJobImpl *job = file->owner;
    DWORD flags = (uc->nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET req = NULL;
    char buf[4096];
    BOOL ret = FALSE;
    DWORD written;
    UINT64 range_bytes = 0;

    req = WinHttpOpenRequest(con, job->http_options.http_method, uc->lpszUrlPath,
                             NULL, NULL, NULL, flags);
    if (!req) return FALSE;

    if (uc->nScheme == INTERNET_SCHEME_HTTPS && job->http_options.flags)
        apply_security_flags(req, job->http_options.flags);

    if (!set_request_credentials(req, job)) goto done;

    if (range)
    {
        WCHAR range_hdr[128];
        if (range->Length == BG_LENGTH_TO_EOF)
            swprintf(range_hdr, ARRAY_SIZE(range_hdr), L"Range: bytes=%I64u-\r\n", range->InitialOffset);
        else
            swprintf(range_hdr, ARRAY_SIZE(range_hdr), L"Range: bytes=%I64u-%I64u\r\n",
                     range->InitialOffset, range->InitialOffset + range->Length - 1);
        WinHttpAddRequestHeaders(req, range_hdr, ~0u, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    if (!WinHttpSendRequest(req, job->http_options.headers, ~0u, NULL, 0, 0, (DWORD_PTR)file)) goto done;
    if (wait_for_completion(job) || FAILED(job->error.code)) goto done;

    if (!WinHttpReceiveResponse(req, NULL)) goto done;
    if (wait_for_completion(job) || FAILED(job->error.code)) goto done;

    transitionJobState(job, BG_JOB_STATE_CONNECTING, BG_JOB_STATE_TRANSFERRING);

    for (;;)
    {
        file->read_size = 0;
        if (!(ret = WinHttpReadData(req, buf, sizeof(buf), NULL))) break;
        if (wait_for_completion(job) || FAILED(job->error.code))
        {
            ret = FALSE;
            break;
        }
        if (!file->read_size) break;
        if (!(ret = WriteFile(handle, buf, file->read_size, &written, NULL))) break;

        range_bytes += file->read_size;
        EnterCriticalSection(&job->cs);
        file->fileProgress.BytesTransferred += file->read_size;
        job->jobProgress.BytesTransferred += file->read_size;
        LeaveCriticalSection(&job->cs);
    }

    if (ret && range)
    {
        BG_FILE_RANGE filled = { range->InitialOffset, range_bytes };
        IBackgroundCopyCallback3 *callback = NULL;

        record_filled_range(file, filled.InitialOffset, filled.Length);
        EnterCriticalSection(&job->cs);
        if (job->callback && job->callback3 &&
            (job->notify_flags & BG_NOTIFY_FILE_RANGES_TRANSFERRED) &&
            !(job->notify_flags & BG_NOTIFY_DISABLE))
        {
            callback = job->callback;
            IBackgroundCopyCallback3_AddRef(callback);
        }
        LeaveCriticalSection(&job->cs);

        if (callback)
        {
            IBackgroundCopyCallback3_FileRangesTransferred(callback,
                    (IBackgroundCopyJob *)&job->IBackgroundCopyJob5_iface,
                    (IBackgroundCopyFile *)&file->IBackgroundCopyFile6_iface,
                    1, &filled);
            IBackgroundCopyCallback3_Release(callback);
        }
    }

done:
    WinHttpCloseHandle(req);
    return ret;
}

static BOOL transfer_file_http(BackgroundCopyFileImpl *file, URL_COMPONENTSW *uc,
                               const WCHAR *tmpfile)
{
    BackgroundCopyJobImpl *job = file->owner;
    HANDLE handle = INVALID_HANDLE_VALUE;
    HINTERNET ses = NULL, con = NULL;
    DWORD access_type = WINHTTP_ACCESS_TYPE_DEFAULT_PROXY;
    const WCHAR *proxy_name = WINHTTP_NO_PROXY_NAME;
    const WCHAR *proxy_bypass = WINHTTP_NO_PROXY_BYPASS;
    BOOL ret = FALSE;
    DWORD i;

    transitionJobState(job, BG_JOB_STATE_QUEUED, BG_JOB_STATE_CONNECTING);

    EnterCriticalSection(&job->cs);
    if (job->proxy_usage == BG_JOB_PROXY_USAGE_NO_PROXY)
        access_type = WINHTTP_ACCESS_TYPE_NO_PROXY;
    else if (job->proxy_usage == BG_JOB_PROXY_USAGE_OVERRIDE && job->proxy_list)
    {
        access_type = WINHTTP_ACCESS_TYPE_NAMED_PROXY;
        proxy_name = job->proxy_list;
        proxy_bypass = job->proxy_bypass_list ? job->proxy_bypass_list : WINHTTP_NO_PROXY_BYPASS;
    }
    LeaveCriticalSection(&job->cs);

    if (!(ses = WinHttpOpen(NULL, access_type, proxy_name, proxy_bypass, WINHTTP_FLAG_ASYNC)))
        goto done;
    WinHttpSetStatusCallback(ses, progress_callback_http, WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS, 0);
    if (!WinHttpSetOption(ses, WINHTTP_OPTION_CONTEXT_VALUE, &file, sizeof(file))) goto done;

    if (!(con = WinHttpConnect(ses, uc->lpszHostName, uc->nPort, 0))) goto done;

    handle = CreateFileW(tmpfile, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (handle == INVALID_HANDLE_VALUE) goto done;

    if (file->requested_range_count > 0)
    {
        ret = TRUE;
        for (i = 0; i < file->requested_range_count; ++i)
        {
            if (!transfer_http_range(con, file, uc, handle, &file->requested_ranges[i]))
            {
                ret = FALSE;
                break;
            }
        }
    }
    else
    {
        ret = transfer_http_range(con, file, uc, handle, NULL);
    }

done:
    if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    if (!ret && job->state != BG_JOB_STATE_SUSPENDED && job->state != BG_JOB_STATE_CANCELLED)
    {
        if (!transitionJobState(job, BG_JOB_STATE_CONNECTING, BG_JOB_STATE_ERROR))
            transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_ERROR);
        notify_job_error(job);
    }

    SetEvent(job->done);
    return ret;
}

static DWORD CALLBACK progress_callback_local(LARGE_INTEGER totalSize, LARGE_INTEGER totalTransferred,
                                              LARGE_INTEGER streamSize, LARGE_INTEGER streamTransferred,
                                              DWORD streamNum, DWORD reason, HANDLE srcFile,
                                              HANDLE dstFile, LPVOID obj)
{
    BackgroundCopyFileImpl *file = obj;
    BackgroundCopyJobImpl *job = file->owner;
    ULONG64 diff;

    EnterCriticalSection(&job->cs);
    diff = (file->fileProgress.BytesTotal == BG_SIZE_UNKNOWN
            ? totalTransferred.QuadPart
            : totalTransferred.QuadPart - file->fileProgress.BytesTransferred);
    file->fileProgress.BytesTotal = totalSize.QuadPart;
    file->fileProgress.BytesTransferred = totalTransferred.QuadPart;
    job->jobProgress.BytesTransferred += diff;
    LeaveCriticalSection(&job->cs);

    return (job->state == BG_JOB_STATE_TRANSFERRING
            ? PROGRESS_CONTINUE
            : PROGRESS_CANCEL);
}

static BOOL transfer_file_local(BackgroundCopyFileImpl *file, const WCHAR *tmpname)
{
    BackgroundCopyJobImpl *job = file->owner;
    const WCHAR *ptr;
    BOOL ret;

    transitionJobState(job, BG_JOB_STATE_QUEUED, BG_JOB_STATE_TRANSFERRING);

    if (lstrlenW(file->info.RemoteName) > 7 && !wcsnicmp(file->info.RemoteName, L"file://", 7))
        ptr = file->info.RemoteName + 7;
    else
        ptr = file->info.RemoteName;

    if (!(ret = CopyFileExW(ptr, tmpname, progress_callback_local, file, NULL, 0)))
    {
        DWORD err = GetLastError();
        WARN("Local file copy failed: error %lu\n", err);
        EnterCriticalSection(&job->cs);
        job->error.context = BG_ERROR_CONTEXT_LOCAL_FILE;
        job->error.code = HRESULT_FROM_WIN32(err);
        if (job->error.file) IBackgroundCopyFile6_Release(job->error.file);
        job->error.file = &file->IBackgroundCopyFile6_iface;
        IBackgroundCopyFile6_AddRef(job->error.file);
        LeaveCriticalSection(&job->cs);
        transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_ERROR);
        notify_job_error(job);
    }

    SetEvent(job->done);
    return ret;
}

BOOL processFile(BackgroundCopyFileImpl *file, BackgroundCopyJobImpl *job)
{
    WCHAR tmpDir[MAX_PATH], tmpName[MAX_PATH];
    WCHAR host[MAX_PATH];
    URL_COMPONENTSW uc;
    BOOL ret;

    if (!GetTempPathW(MAX_PATH, tmpDir))
    {
        ERR("Couldn't create temp file name: %ld\n", GetLastError());
        transitionJobState(job, BG_JOB_STATE_QUEUED, BG_JOB_STATE_TRANSIENT_ERROR);
        return FALSE;
    }

    if (!GetTempFileNameW(tmpDir, L"BIT", 0, tmpName))
    {
        ERR("Couldn't create temp file: %ld\n", GetLastError());
        transitionJobState(job, BG_JOB_STATE_QUEUED, BG_JOB_STATE_TRANSIENT_ERROR);
        return FALSE;
    }

    EnterCriticalSection(&job->cs);
    file->fileProgress.BytesTotal = BG_SIZE_UNKNOWN;
    file->fileProgress.BytesTransferred = 0;
    file->fileProgress.Completed = FALSE;
    LeaveCriticalSection(&job->cs);

    TRACE("Transferring: %s -> %s -> %s\n",
          debugstr_w(file->info.RemoteName),
          debugstr_w(tmpName),
          debugstr_w(file->info.LocalName));

    uc.dwStructSize      = sizeof(uc);
    uc.nScheme           = 0;
    uc.lpszScheme        = NULL;
    uc.dwSchemeLength    = 0;
    uc.lpszUserName      = NULL;
    uc.dwUserNameLength  = 0;
    uc.lpszPassword      = NULL;
    uc.dwPasswordLength  = 0;
    uc.lpszHostName      = host;
    uc.dwHostNameLength  = ARRAY_SIZE(host);
    uc.nPort             = 0;
    uc.lpszUrlPath       = NULL;
    uc.dwUrlPathLength   = ~0u;
    uc.lpszExtraInfo     = NULL;
    uc.dwExtraInfoLength = 0;
    ret = WinHttpCrackUrl(file->info.RemoteName, 0, 0, &uc);
    if (!ret)
    {
        TRACE("WinHttpCrackUrl failed, trying local file copy\n");
        if (!transfer_file_local(file, tmpName)) WARN("local transfer failed\n");
    }
    else if (!transfer_file_http(file, &uc, tmpName)) WARN("HTTP transfer failed\n");

    if (transitionJobState(job, BG_JOB_STATE_CONNECTING, BG_JOB_STATE_QUEUED) ||
        transitionJobState(job, BG_JOB_STATE_TRANSFERRING, BG_JOB_STATE_QUEUED))
    {
        IBackgroundCopyCallback3 *callback = NULL;

        EnterCriticalSection(&job->cs);
        lstrcpyW(file->tempFileName, tmpName);
        file->fileProgress.Completed = TRUE;
        job->jobProgress.FilesTransferred++;
        if (job->callback && job->callback2 &&
            (job->notify_flags & BG_NOTIFY_FILE_TRANSFERRED) &&
            !(job->notify_flags & BG_NOTIFY_DISABLE))
        {
            callback = job->callback;
            IBackgroundCopyCallback3_AddRef(callback);
        }
        LeaveCriticalSection(&job->cs);

        if (callback)
        {
            TRACE("Calling FileTransferred -->\n");
            IBackgroundCopyCallback3_FileTransferred(callback,
                    (IBackgroundCopyJob *)&job->IBackgroundCopyJob5_iface,
                    (IBackgroundCopyFile *)&file->IBackgroundCopyFile6_iface);
            TRACE("Called FileTransferred <--\n");
            IBackgroundCopyCallback3_Release(callback);
        }

        return TRUE;
    }
    else
    {
        DeleteFileW(tmpName);
        return FALSE;
    }
}
