/*
 * Delivery Optimization IDODownload implementation (WinHTTP-backed)
 *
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

#include <stdio.h>
#include <stdlib.h>

#include "dosvc_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dosvc);

#define DO_READ_CHUNK_SIZE (64 * 1024)

struct do_download
{
    IDODownload IDODownload_iface;
    LONG refs;
    struct do_manager *mgr;
    struct list entry;
    BOOL in_manager_list;
    CRITICAL_SECTION cs;

    DO_DOWNLOAD_STATUS status;
    BOOL pause_requested;
    BOOL abort_requested;
    BOOL staged_file_written;
    HANDLE worker_thread;
    DWORD worker_thread_id;

    HINTERNET hsession;
    HINTERNET hconnect;
    HINTERNET hrequest;

    WCHAR id[40];
    WCHAR *uri;
    WCHAR *content_id;
    WCHAR *display_name;
    WCHAR *local_path;
    WCHAR *temp_path;
    WCHAR *custom_headers;
    WCHAR *custom_auth_headers;
    WCHAR *correlation_vector;
    WCHAR *decryption_info;
    WCHAR *integrity_check_info;
    WCHAR *redirection_target;
    WCHAR *response_headers;
    WCHAR *server_ip;

    BYTE *security_context;
    ULONG security_context_len;

    UINT32 cost_policy;
    UINT32 security_flags;
    UINT32 callback_freq_percent;
    UINT32 callback_freq_seconds;
    UINT32 no_progress_timeout_seconds;
    UINT32 http_status_code;
    UINT64 total_size_bytes;

    VARIANT_BOOL use_foreground_priority;
    VARIANT_BOOL blocking_mode;
    VARIANT_BOOL network_token;
    VARIANT_BOOL integrity_check_mandatory;
    VARIANT_BOOL disallow_on_cellular;
    VARIANT_BOOL allow_secure_to_nonsecure_redirect;
    VARIANT_BOOL non_volatile;

    IDODownloadStatusCallback *callback;
    DWORD callback_git_cookie;
    IStream *stream;
    DWORD stream_git_cookie;

    UINT range_count;
    DO_DOWNLOAD_RANGE *ranges;
};

static inline struct do_download *impl_from_IDODownload(IDODownload *iface)
{
    return CONTAINING_RECORD(iface, struct do_download, IDODownload_iface);
}

struct do_download *do_download_from_entry(struct list *entry)
{
    return LIST_ENTRY(entry, struct do_download, entry);
}

IDODownload *do_download_iface(struct do_download *dl)
{
    return &dl->IDODownload_iface;
}

BOOL do_download_try_addref(struct do_download *dl)
{
    for (;;)
    {
        LONG old = InterlockedCompareExchange(&dl->refs, 0, 0);
        if (old == 0)
            return FALSE;
        if (InterlockedCompareExchange(&dl->refs, old + 1, old) == old)
            return TRUE;
    }
}

static WCHAR *dup_wstr(const WCHAR *src)
{
    SIZE_T len;
    WCHAR *dst;

    if (!src) return NULL;
    len = (wcslen(src) + 1) * sizeof(WCHAR);
    dst = HeapAlloc(GetProcessHeap(), 0, len);
    if (dst)
        memcpy(dst, src, len);
    return dst;
}

static WCHAR *make_temp_path(const WCHAR *local_path)
{
    static const WCHAR suffix[] = L".dotmp";
    SIZE_T len;
    WCHAR *out;

    if (!local_path || !local_path[0])
        return NULL;

    len = wcslen(local_path) + ARRAY_SIZE(suffix);
    out = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
    if (!out)
        return NULL;

    wcscpy(out, local_path);
    wcscat(out, suffix);
    return out;
}

static HRESULT ensure_parent_directories(const WCHAR *path)
{
    WCHAR *copy, *p;
    DWORD err;

    copy = dup_wstr(path);
    if (!copy) return E_OUTOFMEMORY;

    for (p = copy; *p; p++)
    {
        if (*p == '\\' || *p == '/')
        {
            WCHAR saved = *p;
            if (p == copy || (p == copy + 2 && copy[1] == ':'))
                continue;
            *p = 0;
            if (!CreateDirectoryW(copy, NULL))
            {
                err = GetLastError();
                if (err != ERROR_ALREADY_EXISTS && err != ERROR_ACCESS_DENIED)
                {
                    HeapFree(GetProcessHeap(), 0, copy);
                    return HRESULT_FROM_WIN32(err);
                }
            }
            *p = saved;
        }
    }

    HeapFree(GetProcessHeap(), 0, copy);
    return S_OK;
}

static HRESULT register_git_interface(IUnknown *unk, REFIID riid, DWORD *cookie)
{
    IGlobalInterfaceTable *git = NULL;
    HRESULT hr;

    *cookie = 0;
    if (!unk) return S_OK;

    hr = CoCreateInstance(&CLSID_StdGlobalInterfaceTable, NULL, CLSCTX_INPROC_SERVER,
            &IID_IGlobalInterfaceTable, (void **)&git);
    if (FAILED(hr))
        return hr;

    hr = IGlobalInterfaceTable_RegisterInterfaceInGlobal(git, unk, riid, cookie);
    IGlobalInterfaceTable_Release(git);
    return hr;
}

static void revoke_git_interface(DWORD *cookie)
{
    IGlobalInterfaceTable *git = NULL;

    if (!*cookie) return;

    if (SUCCEEDED(CoCreateInstance(&CLSID_StdGlobalInterfaceTable, NULL, CLSCTX_INPROC_SERVER,
            &IID_IGlobalInterfaceTable, (void **)&git)))
    {
        IGlobalInterfaceTable_RevokeInterfaceFromGlobal(git, *cookie);
        IGlobalInterfaceTable_Release(git);
    }
    *cookie = 0;
}

static HRESULT get_git_interface(DWORD cookie, REFIID riid, void **out)
{
    IGlobalInterfaceTable *git = NULL;
    HRESULT hr;

    *out = NULL;
    if (!cookie) return E_FAIL;

    hr = CoCreateInstance(&CLSID_StdGlobalInterfaceTable, NULL, CLSCTX_INPROC_SERVER,
            &IID_IGlobalInterfaceTable, (void **)&git);
    if (FAILED(hr))
        return hr;

    hr = IGlobalInterfaceTable_GetInterfaceFromGlobal(git, cookie, riid, out);
    IGlobalInterfaceTable_Release(git);
    return hr;
}

static void remove_from_manager_list(struct do_download *dl)
{
    if (!dl->mgr) return;

    EnterCriticalSection(&dl->mgr->cs);
    if (dl->in_manager_list)
    {
        list_remove(&dl->entry);
        dl->in_manager_list = FALSE;
    }
    LeaveCriticalSection(&dl->mgr->cs);
}

static void clear_callback_and_stream_locked(struct do_download *dl,
        IDODownloadStatusCallback **old_cb, DWORD *old_cb_cookie,
        IStream **old_stream, DWORD *old_stream_cookie)
{
    *old_cb = dl->callback;
    *old_cb_cookie = dl->callback_git_cookie;
    dl->callback = NULL;
    dl->callback_git_cookie = 0;

    *old_stream = dl->stream;
    *old_stream_cookie = dl->stream_git_cookie;
    dl->stream = NULL;
    dl->stream_git_cookie = 0;
}

static void release_cleared_interfaces(IDODownloadStatusCallback *old_cb, DWORD old_cb_cookie,
        IStream *old_stream, DWORD old_stream_cookie)
{
    if (old_cb_cookie) revoke_git_interface(&old_cb_cookie);
    if (old_cb) IDODownloadStatusCallback_Release(old_cb);
    if (old_stream_cookie) revoke_git_interface(&old_stream_cookie);
    if (old_stream) IStream_Release(old_stream);
}

static void notify_status_change(struct do_download *dl, BOOL on_worker_thread)
{
    IDODownloadStatusCallback *cb = NULL;
    DO_DOWNLOAD_STATUS snap;
    DWORD cb_cookie = 0;
    BOOL from_git = FALSE;

    EnterCriticalSection(&dl->cs);
    snap = dl->status;
    if (on_worker_thread && dl->callback_git_cookie)
        cb_cookie = dl->callback_git_cookie;
    else if (dl->callback)
    {
        cb = dl->callback;
        IDODownloadStatusCallback_AddRef(cb);
    }
    LeaveCriticalSection(&dl->cs);

    if (cb_cookie)
    {
        if (SUCCEEDED(get_git_interface(cb_cookie, &IID_IDODownloadStatusCallback, (void **)&cb)))
            from_git = TRUE;
        else
        {
            EnterCriticalSection(&dl->cs);
            if (dl->callback)
            {
                cb = dl->callback;
                IDODownloadStatusCallback_AddRef(cb);
            }
            LeaveCriticalSection(&dl->cs);
        }
    }

    if (cb)
    {
        IDODownloadStatusCallback_OnStatusChange(cb, &dl->IDODownload_iface, &snap);
        IDODownloadStatusCallback_Release(cb);
        (void)from_git;
    }
}

static void close_active_http_handles_locked(struct do_download *dl,
        HINTERNET *hreq, HINTERNET *hconn, HINTERNET *hsess)
{
    *hreq = dl->hrequest;
    *hconn = dl->hconnect;
    *hsess = dl->hsession;
    dl->hrequest = NULL;
    dl->hconnect = NULL;
    dl->hsession = NULL;
}

static void close_http_handles(HINTERNET hreq, HINTERNET hconn, HINTERNET hsess)
{
    if (hreq) WinHttpCloseHandle(hreq);
    if (hconn) WinHttpCloseHandle(hconn);
    if (hsess) WinHttpCloseHandle(hsess);
}

static void cancel_and_join_worker(struct do_download *dl, BOOL set_pause, BOOL set_abort)
{
    HINTERNET hreq = NULL, hconn = NULL, hsess = NULL;
    HANDLE thread = NULL;
    DWORD tid = 0;

    EnterCriticalSection(&dl->cs);
    if (set_pause) dl->pause_requested = TRUE;
    if (set_abort) dl->abort_requested = TRUE;
    close_active_http_handles_locked(dl, &hreq, &hconn, &hsess);
    thread = dl->worker_thread;
    tid = dl->worker_thread_id;
    if (thread && tid != GetCurrentThreadId())
    {
        dl->worker_thread = NULL;
        dl->worker_thread_id = 0;
    }
    else
    {
        thread = NULL;
    }
    LeaveCriticalSection(&dl->cs);

    close_http_handles(hreq, hconn, hsess);

    if (thread)
    {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }
}

static void CALLBACK winhttp_status_callback(HINTERNET hInternet, DWORD_PTR context,
        DWORD status, void *status_info, DWORD status_info_len)
{
    struct do_download *dl = (struct do_download *)context;

    if (!dl) return;

    if (status == WINHTTP_CALLBACK_STATUS_REDIRECT && status_info && status_info_len)
    {
        WCHAR *target = HeapAlloc(GetProcessHeap(), 0, (status_info_len + 1) * sizeof(WCHAR));
        if (target)
        {
            memcpy(target, status_info, status_info_len * sizeof(WCHAR));
            target[status_info_len] = 0;

            EnterCriticalSection(&dl->cs);
            HeapFree(GetProcessHeap(), 0, dl->redirection_target);
            dl->redirection_target = target;
            LeaveCriticalSection(&dl->cs);
        }
    }
}

static BOOL parse_content_range_total(const WCHAR *header, UINT64 *total_out)
{
    const WCHAR *slash;
    WCHAR *end = NULL;
    UINT64 val;

    if (!header) return FALSE;
    slash = wcschr(header, '/');
    if (!slash || slash[1] == '*' || !slash[1])
        return FALSE;

    val = _wcstoui64(slash + 1, &end, 10);
    if (!end || end == slash + 1)
        return FALSE;

    *total_out = val;
    return TRUE;
}

static HRESULT execute_single_http_transfer(struct do_download *dl, BOOL on_worker_thread,
        HANDLE hfile, IStream *stream, BOOL is_range, UINT64 range_offset, UINT64 range_length,
        BOOL is_resume)
{
    URL_COMPONENTSW uc;
    WCHAR host[256];
    WCHAR *path_buf = NULL;
    WCHAR *uri_copy = NULL;
    WCHAR *custom_headers = NULL;
    WCHAR *custom_auth = NULL;
    UINT32 sec_flags = 0;
    UINT32 cb_freq_pct = 1, cb_freq_sec = 1, timeout_sec = 300;
    VARIANT_BOOL allow_downgrade = VARIANT_FALSE;
    HINTERNET hsession = NULL, hconnect = NULL, hrequest = NULL;
    DWORD flags = 0;
    DWORD status_code = 0, status_size = sizeof(status_code);
    DWORD hdr_len = 0;
    WCHAR *raw_headers = NULL;
    WCHAR content_len_buf[64];
    WCHAR content_range_buf[128];
    UINT64 expected_total = 0;
    UINT64 skip_bytes = 0;
    UINT64 remaining_range = range_length;
    BYTE *buf = NULL;
    ULONGLONG last_cb_tick;
    UINT64 last_cb_bytes;
    HRESULT hr = S_OK;

    EnterCriticalSection(&dl->cs);
    if (dl->pause_requested || dl->abort_requested)
    {
        LeaveCriticalSection(&dl->cs);
        return S_OK;
    }
    uri_copy = dup_wstr(dl->uri);
    custom_headers = dup_wstr(dl->custom_headers);
    custom_auth = dup_wstr(dl->custom_auth_headers);
    sec_flags = dl->security_flags;
    cb_freq_pct = dl->callback_freq_percent;
    cb_freq_sec = dl->callback_freq_seconds;
    timeout_sec = dl->no_progress_timeout_seconds;
    allow_downgrade = dl->allow_secure_to_nonsecure_redirect;
    last_cb_bytes = dl->status.BytesTransferred;
    LeaveCriticalSection(&dl->cs);

    if (!uri_copy || !uri_copy[0])
    {
        hr = DO_E_FILE_NOT_AVAILABLE;
        goto cleanup;
    }

    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = ARRAY_SIZE(host);
    path_buf = HeapAlloc(GetProcessHeap(), 0, (wcslen(uri_copy) + 2) * sizeof(WCHAR));
    if (!path_buf)
    {
        hr = E_OUTOFMEMORY;
        goto cleanup;
    }
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = (DWORD)wcslen(uri_copy) + 2;

    if (!WinHttpCrackUrl(uri_copy, 0, 0, &uc))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto cleanup;
    }

    if (uc.nScheme == INTERNET_SCHEME_HTTPS)
        flags |= WINHTTP_FLAG_SECURE;
    else if (uc.nScheme != INTERNET_SCHEME_HTTP)
    {
        hr = E_INVALIDARG;
        goto cleanup;
    }

    if (!path_buf[0])
    {
        path_buf[0] = '/';
        path_buf[1] = 0;
    }

    hsession = WinHttpOpen(L"Microsoft-Delivery-Optimization/10.0",
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hsession)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto cleanup;
    }

    if (timeout_sec > 0)
    {
        int ms = (timeout_sec > 3600) ? 3600000 : (int)(timeout_sec * 1000);
        WinHttpSetTimeouts(hsession, ms, ms, ms, ms);
    }

    hconnect = WinHttpConnect(hsession, host, uc.nPort, 0);
    if (!hconnect)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto cleanup;
    }

    hrequest = WinHttpOpenRequest(hconnect, L"GET", path_buf, NULL,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hrequest)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto cleanup;
    }

    EnterCriticalSection(&dl->cs);
    if (dl->pause_requested || dl->abort_requested)
    {
        LeaveCriticalSection(&dl->cs);
        hr = S_OK;
        goto cleanup;
    }
    dl->hsession = hsession;
    dl->hconnect = hconnect;
    dl->hrequest = hrequest;
    HeapFree(GetProcessHeap(), 0, dl->server_ip);
    dl->server_ip = dup_wstr(host);
    LeaveCriticalSection(&dl->cs);

    WinHttpSetStatusCallback(hrequest, winhttp_status_callback,
            WINHTTP_CALLBACK_FLAG_REDIRECT, 0);

    if (allow_downgrade == VARIANT_TRUE)
    {
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(hrequest, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
    }

    if (sec_flags != 0)
    {
        DWORD sf = sec_flags;
        WinHttpSetOption(hrequest, WINHTTP_OPTION_SECURITY_FLAGS, &sf, sizeof(sf));
    }

    if (custom_headers && custom_headers[0])
    {
        WinHttpAddRequestHeaders(hrequest, custom_headers, (DWORD)-1,
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }
    if (custom_auth && custom_auth[0])
    {
        WinHttpAddRequestHeaders(hrequest, custom_auth, (DWORD)-1,
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    if (is_range || is_resume)
    {
        WCHAR range_hdr[128];
        if (is_range && range_length != DO_LENGTH_TO_EOF && range_length > 0)
        {
            swprintf(range_hdr, ARRAY_SIZE(range_hdr), L"Range: bytes=%I64u-%I64u\r\n",
                    range_offset, range_offset + range_length - 1);
        }
        else
        {
            swprintf(range_hdr, ARRAY_SIZE(range_hdr), L"Range: bytes=%I64u-\r\n", range_offset);
        }
        WinHttpAddRequestHeaders(hrequest, range_hdr, (DWORD)-1,
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    if (!WinHttpSendRequest(hrequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            WINHTTP_NO_REQUEST_DATA, 0, 0, (DWORD_PTR)dl) ||
        !WinHttpReceiveResponse(hrequest, NULL))
    {
        DWORD err = GetLastError();
        EnterCriticalSection(&dl->cs);
        if (dl->pause_requested || dl->abort_requested)
            hr = S_OK;
        else
            hr = HRESULT_FROM_WIN32(err);
        LeaveCriticalSection(&dl->cs);
        goto cleanup;
    }

    if (WinHttpQueryHeaders(hrequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &status_size, WINHTTP_NO_HEADER_INDEX))
    {
        EnterCriticalSection(&dl->cs);
        dl->http_status_code = status_code;
        LeaveCriticalSection(&dl->cs);
    }

    hdr_len = 0;
    WinHttpQueryHeaders(hrequest, WINHTTP_QUERY_RAW_HEADERS_CRLF,
            WINHTTP_HEADER_NAME_BY_INDEX, NULL, &hdr_len, WINHTTP_NO_HEADER_INDEX);
    if (hdr_len > 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
    {
        raw_headers = HeapAlloc(GetProcessHeap(), 0, hdr_len + sizeof(WCHAR));
        if (raw_headers)
        {
            if (WinHttpQueryHeaders(hrequest, WINHTTP_QUERY_RAW_HEADERS_CRLF,
                    WINHTTP_HEADER_NAME_BY_INDEX, raw_headers, &hdr_len, WINHTTP_NO_HEADER_INDEX))
            {
                raw_headers[hdr_len / sizeof(WCHAR)] = 0;
                EnterCriticalSection(&dl->cs);
                HeapFree(GetProcessHeap(), 0, dl->response_headers);
                dl->response_headers = raw_headers;
                raw_headers = NULL;
                LeaveCriticalSection(&dl->cs);
            }
            HeapFree(GetProcessHeap(), 0, raw_headers);
            raw_headers = NULL;
        }
    }

    if (status_code >= 400)
    {
        hr = (HRESULT)(DO_E_HTTP_STATUS_FIRST | (status_code & 0xFFF));
        goto cleanup;
    }

    hdr_len = sizeof(content_range_buf);
    if (status_code == 206 &&
        WinHttpQueryHeaders(hrequest, WINHTTP_QUERY_CONTENT_RANGE,
            WINHTTP_HEADER_NAME_BY_INDEX, content_range_buf, &hdr_len, WINHTTP_NO_HEADER_INDEX))
    {
        parse_content_range_total(content_range_buf, &expected_total);
    }

    hdr_len = sizeof(content_len_buf);
    if (!expected_total &&
        WinHttpQueryHeaders(hrequest, WINHTTP_QUERY_CONTENT_LENGTH,
            WINHTTP_HEADER_NAME_BY_INDEX, content_len_buf, &hdr_len, WINHTTP_NO_HEADER_INDEX))
    {
        expected_total = _wcstoui64(content_len_buf, NULL, 10);
        if (is_resume && status_code == 206)
            expected_total += range_offset;
    }

    if (is_range && status_code == 200)
    {
        /* Server ignored Range header; skip up to range_offset and clamp length */
        skip_bytes = range_offset;
    }
    else if (is_resume && status_code == 200)
    {
        /* Server does not support resume; restart from offset 0 */
        range_offset = 0;
        if (hfile != INVALID_HANDLE_VALUE)
        {
            LARGE_INTEGER zero;
            zero.QuadPart = 0;
            SetFilePointerEx(hfile, zero, NULL, FILE_BEGIN);
            SetEndOfFile(hfile);
        }
        else if (stream)
        {
            LARGE_INTEGER zero;
            zero.QuadPart = 0;
            IStream_Seek(stream, zero, STREAM_SEEK_SET, NULL);
        }
        EnterCriticalSection(&dl->cs);
        dl->status.BytesTransferred = 0;
        LeaveCriticalSection(&dl->cs);
    }
    else
    {
        if (hfile != INVALID_HANDLE_VALUE)
        {
            LARGE_INTEGER pos;
            pos.QuadPart = (LONGLONG)range_offset;
            SetFilePointerEx(hfile, pos, NULL, FILE_BEGIN);
        }
        else if (stream && (is_range || is_resume))
        {
            LARGE_INTEGER pos;
            pos.QuadPart = (LONGLONG)range_offset;
            IStream_Seek(stream, pos, STREAM_SEEK_SET, NULL);
        }
    }

    EnterCriticalSection(&dl->cs);
    if (is_range)
    {
        if (range_length != DO_LENGTH_TO_EOF)
            dl->status.BytesTotal = range_length;
        else if (expected_total > range_offset)
            dl->status.BytesTotal = expected_total - range_offset;
        else if (dl->total_size_bytes)
            dl->status.BytesTotal = dl->total_size_bytes;
    }
    else
    {
        if (expected_total)
            dl->status.BytesTotal = expected_total;
        else if (dl->total_size_bytes)
            dl->status.BytesTotal = dl->total_size_bytes;
    }
    LeaveCriticalSection(&dl->cs);

    buf = HeapAlloc(GetProcessHeap(), 0, DO_READ_CHUNK_SIZE);
    if (!buf)
    {
        hr = E_OUTOFMEMORY;
        goto cleanup;
    }

    last_cb_tick = GetTickCount64();

    for (;;)
    {
        DWORD bytes_read = 0;
        BYTE *write_ptr;
        DWORD write_len;

        EnterCriticalSection(&dl->cs);
        if (dl->pause_requested || dl->abort_requested)
        {
            LeaveCriticalSection(&dl->cs);
            hr = S_OK;
            break;
        }
        LeaveCriticalSection(&dl->cs);

        if (!WinHttpReadData(hrequest, buf, DO_READ_CHUNK_SIZE, &bytes_read))
        {
            DWORD err = GetLastError();
            EnterCriticalSection(&dl->cs);
            if (dl->pause_requested || dl->abort_requested)
                hr = S_OK;
            else
                hr = HRESULT_FROM_WIN32(err);
            LeaveCriticalSection(&dl->cs);
            break;
        }

        if (bytes_read == 0)
            break;

        write_ptr = buf;
        write_len = bytes_read;

        if (skip_bytes > 0)
        {
            if (skip_bytes >= write_len)
            {
                skip_bytes -= write_len;
                continue;
            }
            write_ptr += (SIZE_T)skip_bytes;
            write_len -= (DWORD)skip_bytes;
            skip_bytes = 0;
        }

        if (is_range && remaining_range != DO_LENGTH_TO_EOF)
        {
            if (remaining_range == 0)
                break;
            if ((UINT64)write_len > remaining_range)
                write_len = (DWORD)remaining_range;
        }

        if (hfile != INVALID_HANDLE_VALUE)
        {
            DWORD written = 0;
            if (!WriteFile(hfile, write_ptr, write_len, &written, NULL) || written != write_len)
            {
                hr = HRESULT_FROM_WIN32(GetLastError());
                break;
            }
            EnterCriticalSection(&dl->cs);
            dl->staged_file_written = TRUE;
            LeaveCriticalSection(&dl->cs);
        }
        else if (stream)
        {
            ULONG written = 0;
            hr = IStream_Write(stream, write_ptr, write_len, &written);
            if (FAILED(hr))
                break;
        }

        if (is_range && remaining_range != DO_LENGTH_TO_EOF)
            remaining_range -= write_len;

        {
            BOOL should_notify = FALSE;
            ULONGLONG now = GetTickCount64();

            EnterCriticalSection(&dl->cs);
            dl->status.BytesTransferred += write_len;
            if (cb_freq_sec == 0 && cb_freq_pct == 0)
                should_notify = TRUE;
            else if (cb_freq_sec > 0 && now - last_cb_tick >= (ULONGLONG)cb_freq_sec * 1000ULL)
                should_notify = TRUE;
            else if (cb_freq_pct > 0 && dl->status.BytesTotal > 0 &&
                     ((dl->status.BytesTransferred - last_cb_bytes) * 100ULL) / dl->status.BytesTotal >= cb_freq_pct)
                should_notify = TRUE;

            if (should_notify)
            {
                last_cb_tick = now;
                last_cb_bytes = dl->status.BytesTransferred;
            }
            LeaveCriticalSection(&dl->cs);

            if (should_notify)
                notify_status_change(dl, on_worker_thread);
        }

        if (is_range && remaining_range == 0)
            break;
    }

cleanup:
    EnterCriticalSection(&dl->cs);
    if (dl->hrequest == hrequest) dl->hrequest = NULL;
    if (dl->hconnect == hconnect) dl->hconnect = NULL;
    if (dl->hsession == hsession) dl->hsession = NULL;
    LeaveCriticalSection(&dl->cs);

    close_http_handles(hrequest, hconnect, hsession);
    HeapFree(GetProcessHeap(), 0, buf);
    HeapFree(GetProcessHeap(), 0, path_buf);
    HeapFree(GetProcessHeap(), 0, uri_copy);
    HeapFree(GetProcessHeap(), 0, custom_headers);
    HeapFree(GetProcessHeap(), 0, custom_auth);
    return hr;
}

static HRESULT run_download_transfer(struct do_download *dl, BOOL on_worker_thread)
{
    HANDLE hfile = INVALID_HANDLE_VALUE;
    IStream *stream = NULL;
    WCHAR *local_path = NULL;
    WCHAR *temp_path = NULL;
    DWORD stream_cookie = 0;
    UINT range_count = 0;
    DO_DOWNLOAD_RANGE *ranges = NULL;
    UINT64 resume_offset = 0;
    BOOL is_resume = FALSE;
    HRESULT hr = S_OK;

    EnterCriticalSection(&dl->cs);
    local_path = dup_wstr(dl->local_path);
    temp_path = dup_wstr(dl->temp_path);
    if (on_worker_thread && dl->stream_git_cookie)
        stream_cookie = dl->stream_git_cookie;
    else if (dl->stream)
    {
        stream = dl->stream;
        IStream_AddRef(stream);
    }
    range_count = dl->range_count;
    if (range_count && dl->ranges)
    {
        ranges = HeapAlloc(GetProcessHeap(), 0, range_count * sizeof(*ranges));
        if (ranges)
            memcpy(ranges, dl->ranges, range_count * sizeof(*ranges));
    }
    resume_offset = dl->status.BytesTransferred;
    LeaveCriticalSection(&dl->cs);

    if (stream_cookie)
    {
        if (FAILED(get_git_interface(stream_cookie, &IID_IStream, (void **)&stream)))
        {
            EnterCriticalSection(&dl->cs);
            if (dl->stream)
            {
                stream = dl->stream;
                IStream_AddRef(stream);
            }
            LeaveCriticalSection(&dl->cs);
        }
    }

    if (local_path && local_path[0])
    {
        hr = ensure_parent_directories(local_path);
        if (SUCCEEDED(hr))
        {
            const WCHAR *target = (temp_path && temp_path[0]) ? temp_path : local_path;
            hfile = CreateFileW(target, GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hfile == INVALID_HANDLE_VALUE)
                hr = HRESULT_FROM_WIN32(GetLastError());
            else if (!range_count && resume_offset > 0)
            {
                LARGE_INTEGER fsize;
                if (GetFileSizeEx(hfile, &fsize) && (UINT64)fsize.QuadPart >= resume_offset)
                    is_resume = TRUE;
                else
                {
                    resume_offset = 0;
                    EnterCriticalSection(&dl->cs);
                    dl->status.BytesTransferred = 0;
                    LeaveCriticalSection(&dl->cs);
                }
            }
        }
    }
    else if (!stream)
    {
        hr = DO_E_LOCAL_PATH_NOT_SET;
    }

    if (SUCCEEDED(hr))
    {
        if (range_count > 0 && ranges)
        {
            UINT i;
            for (i = 0; i < range_count; i++)
            {
                hr = execute_single_http_transfer(dl, on_worker_thread, hfile, stream,
                        TRUE, ranges[i].Offset, ranges[i].Length, FALSE);
                if (FAILED(hr))
                    break;

                EnterCriticalSection(&dl->cs);
                if (dl->pause_requested || dl->abort_requested)
                {
                    LeaveCriticalSection(&dl->cs);
                    break;
                }
                LeaveCriticalSection(&dl->cs);
            }
        }
        else
        {
            hr = execute_single_http_transfer(dl, on_worker_thread, hfile, stream,
                    FALSE, resume_offset, DO_LENGTH_TO_EOF, is_resume);
        }
    }

    if (hfile != INVALID_HANDLE_VALUE)
        CloseHandle(hfile);
    if (stream)
        IStream_Release(stream);
    HeapFree(GetProcessHeap(), 0, ranges);
    HeapFree(GetProcessHeap(), 0, temp_path);
    HeapFree(GetProcessHeap(), 0, local_path);

    EnterCriticalSection(&dl->cs);
    if (dl->abort_requested)
    {
        LeaveCriticalSection(&dl->cs);
        return S_OK;
    }
    if (dl->pause_requested)
    {
        dl->status.State = DODownloadState_Paused;
        dl->status.Error = S_OK;
        dl->status.ExtendedError = S_OK;
        LeaveCriticalSection(&dl->cs);
        notify_status_change(dl, on_worker_thread);
        return S_OK;
    }
    if (FAILED(hr))
    {
        dl->status.State = DODownloadState_Paused;
        dl->status.Error = hr;
        dl->status.ExtendedError = hr;
        LeaveCriticalSection(&dl->cs);
        notify_status_change(dl, on_worker_thread);
        return hr;
    }

    dl->status.State = DODownloadState_Transferred;
    dl->status.Error = S_OK;
    dl->status.ExtendedError = S_OK;
    if (dl->status.BytesTotal == 0)
        dl->status.BytesTotal = dl->status.BytesTransferred;
    LeaveCriticalSection(&dl->cs);

    notify_status_change(dl, on_worker_thread);
    return S_OK;
}

static DWORD WINAPI download_worker_proc(void *param)
{
    struct do_download *dl = param;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);

    run_download_transfer(dl, TRUE);

    if (SUCCEEDED(co_hr))
        CoUninitialize();

    IDODownload_Release(&dl->IDODownload_iface);
    return 0;
}

static HRESULT WINAPI do_download_QueryInterface(IDODownload *iface, REFIID riid, void **ppv)
{
    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(riid), ppv);

    if (!ppv) return E_POINTER;

    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IDODownload))
    {
        *ppv = iface;
        IDODownload_AddRef(iface);
        return S_OK;
    }

    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI do_download_AddRef(IDODownload *iface)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    return InterlockedIncrement(&dl->refs);
}

static ULONG WINAPI do_download_Release(IDODownload *iface)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    LONG refs = InterlockedDecrement(&dl->refs);

    if (!refs)
    {
        IDODownloadStatusCallback *old_cb = NULL;
        IStream *old_stream = NULL;
        DWORD old_cb_cookie = 0, old_stream_cookie = 0;

        remove_from_manager_list(dl);

        if (dl->worker_thread)
        {
            CloseHandle(dl->worker_thread);
            dl->worker_thread = NULL;
        }

        clear_callback_and_stream_locked(dl, &old_cb, &old_cb_cookie, &old_stream, &old_stream_cookie);
        release_cleared_interfaces(old_cb, old_cb_cookie, old_stream, old_stream_cookie);

        HeapFree(GetProcessHeap(), 0, dl->uri);
        HeapFree(GetProcessHeap(), 0, dl->content_id);
        HeapFree(GetProcessHeap(), 0, dl->display_name);
        HeapFree(GetProcessHeap(), 0, dl->local_path);
        HeapFree(GetProcessHeap(), 0, dl->temp_path);
        HeapFree(GetProcessHeap(), 0, dl->custom_headers);
        HeapFree(GetProcessHeap(), 0, dl->custom_auth_headers);
        HeapFree(GetProcessHeap(), 0, dl->correlation_vector);
        HeapFree(GetProcessHeap(), 0, dl->decryption_info);
        HeapFree(GetProcessHeap(), 0, dl->integrity_check_info);
        HeapFree(GetProcessHeap(), 0, dl->redirection_target);
        HeapFree(GetProcessHeap(), 0, dl->response_headers);
        HeapFree(GetProcessHeap(), 0, dl->server_ip);
        HeapFree(GetProcessHeap(), 0, dl->security_context);
        HeapFree(GetProcessHeap(), 0, dl->ranges);
        DeleteCriticalSection(&dl->cs);
        HeapFree(GetProcessHeap(), 0, dl);
        InterlockedDecrement(&dosvc_module_ref);
    }

    return refs;
}

static HRESULT WINAPI do_download_Start(IDODownload *iface, const DO_DOWNLOAD_RANGES_INFO *ranges)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    HANDLE old_thread = NULL;
    VARIANT_BOOL blocking;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, ranges);

    EnterCriticalSection(&dl->cs);

    if (dl->status.State != DODownloadState_Created &&
        dl->status.State != DODownloadState_Paused &&
        dl->status.State != DODownloadState_Transferred)
    {
        LeaveCriticalSection(&dl->cs);
        return DO_E_INVALID_STATE;
    }

    if ((!dl->uri || !dl->uri[0]) && (!dl->content_id || !dl->content_id[0]))
    {
        LeaveCriticalSection(&dl->cs);
        return DO_E_NO_DOWNLOAD_EXTINFO;
    }

    if ((!dl->local_path || !dl->local_path[0]) && !dl->stream)
    {
        LeaveCriticalSection(&dl->cs);
        return DO_E_LOCAL_PATH_NOT_SET;
    }

    old_thread = dl->worker_thread;
    dl->worker_thread = NULL;
    dl->worker_thread_id = 0;

    HeapFree(GetProcessHeap(), 0, dl->ranges);
    dl->ranges = NULL;
    dl->range_count = 0;

    if (ranges && ranges->RangeCount > 0)
    {
        dl->ranges = HeapAlloc(GetProcessHeap(), 0, ranges->RangeCount * sizeof(DO_DOWNLOAD_RANGE));
        if (!dl->ranges)
        {
            LeaveCriticalSection(&dl->cs);
            if (old_thread) CloseHandle(old_thread);
            return E_OUTOFMEMORY;
        }
        memcpy(dl->ranges, ranges->Ranges, ranges->RangeCount * sizeof(DO_DOWNLOAD_RANGE));
        dl->range_count = ranges->RangeCount;
        if (dl->status.State == DODownloadState_Transferred)
            dl->status.BytesTransferred = 0;
    }

    dl->pause_requested = FALSE;
    dl->abort_requested = FALSE;
    dl->status.State = DODownloadState_Transferring;
    dl->status.Error = S_OK;
    dl->status.ExtendedError = S_OK;
    blocking = dl->blocking_mode;
    LeaveCriticalSection(&dl->cs);

    if (old_thread)
    {
        WaitForSingleObject(old_thread, INFINITE);
        CloseHandle(old_thread);
    }

    notify_status_change(dl, FALSE);

    if (blocking == VARIANT_TRUE)
        return run_download_transfer(dl, FALSE);

    IDODownload_AddRef(iface);
    EnterCriticalSection(&dl->cs);
    dl->worker_thread = CreateThread(NULL, 0, download_worker_proc, dl, 0, &dl->worker_thread_id);
    if (!dl->worker_thread)
    {
        DWORD err = GetLastError();
        dl->status.State = DODownloadState_Paused;
        dl->status.Error = HRESULT_FROM_WIN32(err);
        dl->status.ExtendedError = dl->status.Error;
        LeaveCriticalSection(&dl->cs);
        IDODownload_Release(iface);
        hr = HRESULT_FROM_WIN32(err);
        notify_status_change(dl, FALSE);
        return hr;
    }
    LeaveCriticalSection(&dl->cs);

    return S_OK;
}

static HRESULT WINAPI do_download_Pause(IDODownload *iface)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    DODownloadState prev;

    TRACE("(%p)\n", iface);

    EnterCriticalSection(&dl->cs);
    prev = dl->status.State;
    if (prev != DODownloadState_Created &&
        prev != DODownloadState_Transferring &&
        prev != DODownloadState_Paused)
    {
        LeaveCriticalSection(&dl->cs);
        return DO_E_INVALID_STATE;
    }
    LeaveCriticalSection(&dl->cs);

    cancel_and_join_worker(dl, TRUE, FALSE);

    EnterCriticalSection(&dl->cs);
    if (dl->status.State != DODownloadState_Aborted &&
        dl->status.State != DODownloadState_Finalized)
    {
        dl->status.State = DODownloadState_Paused;
        dl->status.Error = S_OK;
        dl->status.ExtendedError = S_OK;
    }
    LeaveCriticalSection(&dl->cs);

    notify_status_change(dl, FALSE);
    return S_OK;
}

static HRESULT WINAPI do_download_Abort(IDODownload *iface)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    WCHAR *temp_path = NULL;
    IDODownloadStatusCallback *old_cb = NULL;
    IStream *old_stream = NULL;
    DWORD old_cb_cookie = 0, old_stream_cookie = 0;

    TRACE("(%p)\n", iface);

    EnterCriticalSection(&dl->cs);
    if (dl->status.State == DODownloadState_Finalized)
    {
        LeaveCriticalSection(&dl->cs);
        return DO_E_INVALID_STATE;
    }
    if (dl->status.State == DODownloadState_Aborted)
    {
        LeaveCriticalSection(&dl->cs);
        return S_OK;
    }
    LeaveCriticalSection(&dl->cs);

    cancel_and_join_worker(dl, FALSE, TRUE);

    EnterCriticalSection(&dl->cs);
    dl->status.State = DODownloadState_Aborted;
    dl->status.Error = S_OK;
    dl->status.ExtendedError = S_OK;
    temp_path = dup_wstr(dl->temp_path);
    dl->staged_file_written = FALSE;
    LeaveCriticalSection(&dl->cs);

    if (temp_path && temp_path[0])
        DeleteFileW(temp_path);
    HeapFree(GetProcessHeap(), 0, temp_path);

    remove_from_manager_list(dl);
    notify_status_change(dl, FALSE);

    EnterCriticalSection(&dl->cs);
    clear_callback_and_stream_locked(dl, &old_cb, &old_cb_cookie, &old_stream, &old_stream_cookie);
    LeaveCriticalSection(&dl->cs);
    release_cleared_interfaces(old_cb, old_cb_cookie, old_stream, old_stream_cookie);

    return S_OK;
}

static HRESULT WINAPI do_download_Finalize(IDODownload *iface)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    WCHAR *local_path = NULL;
    WCHAR *temp_path = NULL;
    BOOL commit_staged = FALSE;
    IDODownloadStatusCallback *old_cb = NULL;
    IStream *old_stream = NULL;
    DWORD old_cb_cookie = 0, old_stream_cookie = 0;

    TRACE("(%p)\n", iface);

    EnterCriticalSection(&dl->cs);
    if (dl->status.State == DODownloadState_Finalized)
    {
        LeaveCriticalSection(&dl->cs);
        return S_OK;
    }
    if (dl->status.State != DODownloadState_Transferred)
    {
        LeaveCriticalSection(&dl->cs);
        return DO_E_INVALID_STATE;
    }
    commit_staged = dl->staged_file_written;
    local_path = dup_wstr(dl->local_path);
    temp_path = dup_wstr(dl->temp_path);
    LeaveCriticalSection(&dl->cs);

    if (commit_staged && local_path && local_path[0] && temp_path && temp_path[0])
    {
        if (!MoveFileExW(temp_path, local_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED))
        {
            DWORD err = GetLastError();
            if (err != ERROR_FILE_NOT_FOUND)
            {
                HeapFree(GetProcessHeap(), 0, local_path);
                HeapFree(GetProcessHeap(), 0, temp_path);
                return HRESULT_FROM_WIN32(err);
            }
        }
    }

    HeapFree(GetProcessHeap(), 0, local_path);
    HeapFree(GetProcessHeap(), 0, temp_path);

    EnterCriticalSection(&dl->cs);
    dl->staged_file_written = FALSE;
    dl->status.State = DODownloadState_Finalized;
    dl->status.Error = S_OK;
    dl->status.ExtendedError = S_OK;
    LeaveCriticalSection(&dl->cs);

    remove_from_manager_list(dl);
    notify_status_change(dl, FALSE);

    EnterCriticalSection(&dl->cs);
    clear_callback_and_stream_locked(dl, &old_cb, &old_cb_cookie, &old_stream, &old_stream_cookie);
    LeaveCriticalSection(&dl->cs);
    release_cleared_interfaces(old_cb, old_cb_cookie, old_stream, old_stream_cookie);

    return S_OK;
}

static HRESULT WINAPI do_download_GetStatus(IDODownload *iface, DO_DOWNLOAD_STATUS *status)
{
    struct do_download *dl = impl_from_IDODownload(iface);

    if (!status) return E_POINTER;

    EnterCriticalSection(&dl->cs);
    *status = dl->status;
    LeaveCriticalSection(&dl->cs);

    return S_OK;
}

static HRESULT set_variant_bstr(VARIANT *val, const WCHAR *str)
{
    BSTR bstr = SysAllocString(str ? str : L"");
    if (!bstr) return E_OUTOFMEMORY;
    V_VT(val) = VT_BSTR;
    V_BSTR(val) = bstr;
    return S_OK;
}

static HRESULT extract_variant_bstr(const VARIANT *val, WCHAR **dst)
{
    WCHAR *copy = NULL;

    if (V_VT(val) == VT_EMPTY || V_VT(val) == VT_NULL)
    {
        HeapFree(GetProcessHeap(), 0, *dst);
        *dst = NULL;
        return S_OK;
    }
    if (V_VT(val) != VT_BSTR)
        return E_INVALIDARG;

    if (V_BSTR(val))
    {
        copy = dup_wstr(V_BSTR(val));
        if (!copy) return E_OUTOFMEMORY;
    }

    HeapFree(GetProcessHeap(), 0, *dst);
    *dst = copy;
    return S_OK;
}

static HRESULT extract_variant_u32(const VARIANT *val, UINT32 *out)
{
    switch (V_VT(val))
    {
    case VT_UI4: *out = V_UI4(val); return S_OK;
    case VT_I4:  if (V_I4(val) < 0) return E_INVALIDARG; *out = (UINT32)V_I4(val); return S_OK;
    case VT_UINT: *out = V_UINT(val); return S_OK;
    case VT_INT: if (V_INT(val) < 0) return E_INVALIDARG; *out = (UINT32)V_INT(val); return S_OK;
    default: return E_INVALIDARG;
    }
}

static HRESULT extract_variant_u64(const VARIANT *val, UINT64 *out)
{
    switch (V_VT(val))
    {
    case VT_UI8: *out = V_UI8(val); return S_OK;
    case VT_I8:  if (V_I8(val) < 0) return E_INVALIDARG; *out = (UINT64)V_I8(val); return S_OK;
    case VT_UI4: *out = V_UI4(val); return S_OK;
    case VT_I4:  if (V_I4(val) < 0) return E_INVALIDARG; *out = (UINT64)V_I4(val); return S_OK;
    default: return E_INVALIDARG;
    }
}

static HRESULT extract_variant_bool(const VARIANT *val, VARIANT_BOOL *out)
{
    if (V_VT(val) != VT_BOOL)
        return E_INVALIDARG;
    *out = V_BOOL(val) ? VARIANT_TRUE : VARIANT_FALSE;
    return S_OK;
}

static HRESULT WINAPI do_download_GetProperty(IDODownload *iface, DODownloadProperty propId,
        VARIANT *propVal)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    HRESULT hr = S_OK;

    TRACE("(%p, %d, %p)\n", iface, propId, propVal);

    if (!propVal) return E_POINTER;
    VariantInit(propVal);

    EnterCriticalSection(&dl->cs);

    switch (propId)
    {
    case DODownloadProperty_Id:
        hr = set_variant_bstr(propVal, dl->id);
        break;
    case DODownloadProperty_Uri:
        hr = set_variant_bstr(propVal, dl->uri);
        break;
    case DODownloadProperty_ContentId:
        hr = set_variant_bstr(propVal, dl->content_id);
        break;
    case DODownloadProperty_DisplayName:
        hr = set_variant_bstr(propVal, dl->display_name);
        break;
    case DODownloadProperty_LocalPath:
        hr = set_variant_bstr(propVal, dl->local_path);
        break;
    case DODownloadProperty_HttpCustomHeaders:
        hr = set_variant_bstr(propVal, dl->custom_headers);
        break;
    case DODownloadProperty_CostPolicy:
        V_VT(propVal) = VT_UI4;
        V_UI4(propVal) = dl->cost_policy;
        break;
    case DODownloadProperty_SecurityFlags:
        V_VT(propVal) = VT_UI4;
        V_UI4(propVal) = dl->security_flags;
        break;
    case DODownloadProperty_CallbackFreqPercent:
        V_VT(propVal) = VT_UI4;
        V_UI4(propVal) = dl->callback_freq_percent;
        break;
    case DODownloadProperty_CallbackFreqSeconds:
        V_VT(propVal) = VT_UI4;
        V_UI4(propVal) = dl->callback_freq_seconds;
        break;
    case DODownloadProperty_NoProgressTimeoutSeconds:
        V_VT(propVal) = VT_UI4;
        V_UI4(propVal) = dl->no_progress_timeout_seconds;
        break;
    case DODownloadProperty_UseForegroundPriority:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->use_foreground_priority;
        break;
    case DODownloadProperty_BlockingMode:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->blocking_mode;
        break;
    case DODownloadProperty_CallbackInterface:
        if (dl->callback)
        {
            V_VT(propVal) = VT_UNKNOWN;
            V_UNKNOWN(propVal) = (IUnknown *)dl->callback;
            IUnknown_AddRef(V_UNKNOWN(propVal));
        }
        break;
    case DODownloadProperty_StreamInterface:
        if (dl->stream)
        {
            V_VT(propVal) = VT_UNKNOWN;
            V_UNKNOWN(propVal) = (IUnknown *)dl->stream;
            IUnknown_AddRef(V_UNKNOWN(propVal));
        }
        break;
    case DODownloadProperty_SecurityContext:
        if (dl->security_context && dl->security_context_len)
        {
            SAFEARRAY *sa = SafeArrayCreateVector(VT_UI1, 0, dl->security_context_len);
            if (!sa)
                hr = E_OUTOFMEMORY;
            else
            {
                void *data = NULL;
                if (SUCCEEDED(SafeArrayAccessData(sa, &data)))
                {
                    memcpy(data, dl->security_context, dl->security_context_len);
                    SafeArrayUnaccessData(sa);
                    V_VT(propVal) = VT_ARRAY | VT_UI1;
                    V_ARRAY(propVal) = sa;
                }
                else
                {
                    SafeArrayDestroy(sa);
                    hr = E_FAIL;
                }
            }
        }
        break;
    case DODownloadProperty_NetworkToken:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->network_token;
        break;
    case DODownloadProperty_CorrelationVector:
        hr = set_variant_bstr(propVal, dl->correlation_vector);
        break;
    case DODownloadProperty_DecryptionInfo:
        hr = set_variant_bstr(propVal, dl->decryption_info);
        break;
    case DODownloadProperty_IntegrityCheckInfo:
        hr = set_variant_bstr(propVal, dl->integrity_check_info);
        break;
    case DODownloadProperty_IntegrityCheckMandatory:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->integrity_check_mandatory;
        break;
    case DODownloadProperty_TotalSizeBytes:
        V_VT(propVal) = VT_UI8;
        V_UI8(propVal) = dl->total_size_bytes ? dl->total_size_bytes : dl->status.BytesTotal;
        break;
    case DODownloadProperty_DisallowOnCellular:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->disallow_on_cellular;
        break;
    case DODownloadProperty_HttpCustomAuthHeaders:
        hr = E_ACCESSDENIED;
        break;
    case DODownloadProperty_HttpAllowSecureToNonSecureRedirect:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->allow_secure_to_nonsecure_redirect;
        break;
    case DODownloadProperty_NonVolatile:
        V_VT(propVal) = VT_BOOL;
        V_BOOL(propVal) = dl->non_volatile;
        break;
    case DODownloadProperty_HttpRedirectionTarget:
        hr = set_variant_bstr(propVal, dl->redirection_target);
        break;
    case DODownloadProperty_HttpResponseHeaders:
        hr = set_variant_bstr(propVal, dl->response_headers);
        break;
    case DODownloadProperty_HttpServerIP:
        hr = set_variant_bstr(propVal, dl->server_ip);
        break;
    case DODownloadProperty_HttpStatusCode:
        V_VT(propVal) = VT_UI4;
        V_UI4(propVal) = dl->http_status_code;
        break;
    default:
        hr = DO_E_UNKNOWN_PROPERTY_ID;
        break;
    }

    LeaveCriticalSection(&dl->cs);
    return hr;
}

static HRESULT WINAPI do_download_SetProperty(IDODownload *iface, DODownloadProperty propId,
        const VARIANT *propVal)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    IDODownloadStatusCallback *old_cb = NULL, *new_cb = NULL;
    IStream *old_stream = NULL, *new_stream = NULL;
    DWORD old_cb_cookie = 0, new_cb_cookie = 0;
    DWORD old_stream_cookie = 0, new_stream_cookie = 0;
    HRESULT hr = S_OK;

    TRACE("(%p, %d, %p)\n", iface, propId, propVal);

    if (!propVal) return E_POINTER;

    if (propId == DODownloadProperty_CallbackInterface)
    {
        if (V_VT(propVal) == VT_UNKNOWN && V_UNKNOWN(propVal))
        {
            hr = IUnknown_QueryInterface(V_UNKNOWN(propVal), &IID_IDODownloadStatusCallback,
                    (void **)&new_cb);
            if (FAILED(hr)) return hr;
            register_git_interface((IUnknown *)new_cb, &IID_IDODownloadStatusCallback, &new_cb_cookie);
        }
        else if (V_VT(propVal) != VT_EMPTY && V_VT(propVal) != VT_NULL &&
                 !(V_VT(propVal) == VT_UNKNOWN && !V_UNKNOWN(propVal)))
        {
            return E_INVALIDARG;
        }

        EnterCriticalSection(&dl->cs);
        old_cb = dl->callback;
        old_cb_cookie = dl->callback_git_cookie;
        dl->callback = new_cb;
        dl->callback_git_cookie = new_cb_cookie;
        LeaveCriticalSection(&dl->cs);

        release_cleared_interfaces(old_cb, old_cb_cookie, NULL, 0);
        return S_OK;
    }

    if (propId == DODownloadProperty_StreamInterface)
    {
        if (V_VT(propVal) == VT_UNKNOWN && V_UNKNOWN(propVal))
        {
            hr = IUnknown_QueryInterface(V_UNKNOWN(propVal), &IID_IStream, (void **)&new_stream);
            if (FAILED(hr)) return hr;
            register_git_interface((IUnknown *)new_stream, &IID_IStream, &new_stream_cookie);
        }
        else if (V_VT(propVal) != VT_EMPTY && V_VT(propVal) != VT_NULL &&
                 !(V_VT(propVal) == VT_UNKNOWN && !V_UNKNOWN(propVal)))
        {
            return E_INVALIDARG;
        }

        EnterCriticalSection(&dl->cs);
        old_stream = dl->stream;
        old_stream_cookie = dl->stream_git_cookie;
        dl->stream = new_stream;
        dl->stream_git_cookie = new_stream_cookie;
        LeaveCriticalSection(&dl->cs);

        release_cleared_interfaces(NULL, 0, old_stream, old_stream_cookie);
        return S_OK;
    }

    EnterCriticalSection(&dl->cs);

    switch (propId)
    {
    case DODownloadProperty_Id:
    case DODownloadProperty_HttpRedirectionTarget:
    case DODownloadProperty_HttpResponseHeaders:
    case DODownloadProperty_HttpServerIP:
    case DODownloadProperty_HttpStatusCode:
        hr = DO_E_READ_ONLY_PROPERTY;
        break;

    case DODownloadProperty_Uri:
        hr = extract_variant_bstr(propVal, &dl->uri);
        break;
    case DODownloadProperty_ContentId:
        hr = extract_variant_bstr(propVal, &dl->content_id);
        break;
    case DODownloadProperty_DisplayName:
        hr = extract_variant_bstr(propVal, &dl->display_name);
        break;
    case DODownloadProperty_LocalPath:
        hr = extract_variant_bstr(propVal, &dl->local_path);
        if (SUCCEEDED(hr))
        {
            HeapFree(GetProcessHeap(), 0, dl->temp_path);
            dl->temp_path = make_temp_path(dl->local_path);
        }
        break;
    case DODownloadProperty_HttpCustomHeaders:
        hr = extract_variant_bstr(propVal, &dl->custom_headers);
        break;
    case DODownloadProperty_CostPolicy:
        hr = extract_variant_u32(propVal, &dl->cost_policy);
        break;
    case DODownloadProperty_SecurityFlags:
        hr = extract_variant_u32(propVal, &dl->security_flags);
        break;
    case DODownloadProperty_CallbackFreqPercent:
        {
            UINT32 pct = 0;
            hr = extract_variant_u32(propVal, &pct);
            if (SUCCEEDED(hr))
            {
                if (pct > 100) hr = E_INVALIDARG;
                else dl->callback_freq_percent = pct;
            }
        }
        break;
    case DODownloadProperty_CallbackFreqSeconds:
        hr = extract_variant_u32(propVal, &dl->callback_freq_seconds);
        break;
    case DODownloadProperty_NoProgressTimeoutSeconds:
        hr = extract_variant_u32(propVal, &dl->no_progress_timeout_seconds);
        break;
    case DODownloadProperty_UseForegroundPriority:
        hr = extract_variant_bool(propVal, &dl->use_foreground_priority);
        break;
    case DODownloadProperty_BlockingMode:
        hr = extract_variant_bool(propVal, &dl->blocking_mode);
        break;
    case DODownloadProperty_SecurityContext:
        if (V_VT(propVal) == VT_EMPTY || V_VT(propVal) == VT_NULL)
        {
            HeapFree(GetProcessHeap(), 0, dl->security_context);
            dl->security_context = NULL;
            dl->security_context_len = 0;
        }
        else if (V_VT(propVal) == (VT_ARRAY | VT_UI1) && V_ARRAY(propVal))
        {
            SAFEARRAY *sa = V_ARRAY(propVal);
            LONG lbound = 0, ubound = -1;
            if (SUCCEEDED(SafeArrayGetLBound(sa, 1, &lbound)) &&
                SUCCEEDED(SafeArrayGetUBound(sa, 1, &ubound)) && ubound >= lbound)
            {
                ULONG len = (ULONG)(ubound - lbound + 1);
                void *data = NULL;
                if (SUCCEEDED(SafeArrayAccessData(sa, &data)))
                {
                    BYTE *copy = HeapAlloc(GetProcessHeap(), 0, len);
                    if (copy)
                    {
                        memcpy(copy, data, len);
                        HeapFree(GetProcessHeap(), 0, dl->security_context);
                        dl->security_context = copy;
                        dl->security_context_len = len;
                    }
                    else
                        hr = E_OUTOFMEMORY;
                    SafeArrayUnaccessData(sa);
                }
                else
                    hr = E_INVALIDARG;
            }
            else
                hr = E_INVALIDARG;
        }
        else
            hr = E_INVALIDARG;
        break;
    case DODownloadProperty_NetworkToken:
        hr = extract_variant_bool(propVal, &dl->network_token);
        break;
    case DODownloadProperty_CorrelationVector:
        hr = extract_variant_bstr(propVal, &dl->correlation_vector);
        break;
    case DODownloadProperty_DecryptionInfo:
        hr = extract_variant_bstr(propVal, &dl->decryption_info);
        break;
    case DODownloadProperty_IntegrityCheckInfo:
        hr = extract_variant_bstr(propVal, &dl->integrity_check_info);
        break;
    case DODownloadProperty_IntegrityCheckMandatory:
        hr = extract_variant_bool(propVal, &dl->integrity_check_mandatory);
        break;
    case DODownloadProperty_TotalSizeBytes:
        hr = extract_variant_u64(propVal, &dl->total_size_bytes);
        if (SUCCEEDED(hr) && dl->status.BytesTotal == 0)
            dl->status.BytesTotal = dl->total_size_bytes;
        break;
    case DODownloadProperty_DisallowOnCellular:
        hr = extract_variant_bool(propVal, &dl->disallow_on_cellular);
        break;
    case DODownloadProperty_HttpCustomAuthHeaders:
        hr = extract_variant_bstr(propVal, &dl->custom_auth_headers);
        break;
    case DODownloadProperty_HttpAllowSecureToNonSecureRedirect:
        hr = extract_variant_bool(propVal, &dl->allow_secure_to_nonsecure_redirect);
        break;
    case DODownloadProperty_NonVolatile:
        hr = extract_variant_bool(propVal, &dl->non_volatile);
        break;
    default:
        hr = DO_E_UNKNOWN_PROPERTY_ID;
        break;
    }

    LeaveCriticalSection(&dl->cs);
    return hr;
}

static const IDODownloadVtbl do_download_vtbl =
{
    do_download_QueryInterface,
    do_download_AddRef,
    do_download_Release,
    do_download_Start,
    do_download_Pause,
    do_download_Abort,
    do_download_Finalize,
    do_download_GetStatus,
    do_download_GetProperty,
    do_download_SetProperty
};

BOOL do_download_matches_category(struct do_download *dl, const DO_DOWNLOAD_ENUM_CATEGORY *category)
{
    const WCHAR *val = NULL;
    BOOL match = FALSE;

    EnterCriticalSection(&dl->cs);
    switch (category->Property)
    {
    case DODownloadProperty_Id:          val = dl->id; break;
    case DODownloadProperty_Uri:         val = dl->uri; break;
    case DODownloadProperty_ContentId:   val = dl->content_id; break;
    case DODownloadProperty_DisplayName: val = dl->display_name; break;
    case DODownloadProperty_LocalPath:   val = dl->local_path; break;
    default: break;
    }
    if (val && !_wcsicmp(val, category->Value))
        match = TRUE;
    LeaveCriticalSection(&dl->cs);

    return match;
}

void do_download_pause_for_shutdown(IDODownload *iface)
{
    struct do_download *dl = impl_from_IDODownload(iface);
    cancel_and_join_worker(dl, TRUE, FALSE);
}

HRESULT do_download_create(struct do_manager *mgr, IDODownload **out)
{
    struct do_download *dl;
    GUID guid;
    HRESULT hr;

    dl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*dl));
    if (!dl) return E_OUTOFMEMORY;

    hr = CoCreateGuid(&guid);
    if (FAILED(hr))
    {
        HeapFree(GetProcessHeap(), 0, dl);
        return hr;
    }

    StringFromGUID2(&guid, dl->id, ARRAY_SIZE(dl->id));

    dl->IDODownload_iface.lpVtbl = &do_download_vtbl;
    dl->refs = 1;
    dl->mgr = mgr;
    dl->status.State = DODownloadState_Created;
    dl->cost_policy = DODownloadCostPolicy_Standard;
    dl->callback_freq_percent = 1;
    dl->callback_freq_seconds = 1;
    dl->no_progress_timeout_seconds = 300;
    InitializeCriticalSection(&dl->cs);

    EnterCriticalSection(&mgr->cs);
    list_add_tail(&mgr->downloads, &dl->entry);
    dl->in_manager_list = TRUE;
    LeaveCriticalSection(&mgr->cs);

    InterlockedIncrement(&dosvc_module_ref);

    *out = &dl->IDODownload_iface;
    return S_OK;
}
