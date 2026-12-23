/*
 * Unit tests for Delivery Optimization (dosvc.dll)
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

#define COBJMACROS

#include <stdio.h>
#include <string.h>

#include "winsock2.h"
#include "ws2tcpip.h"
#include "windows.h"
#include "ole2.h"
#include "ocidl.h"
#include "initguid.h"
#include "deliveryoptimization.h"
#include "wine/test.h"

struct test_callback
{
    IDODownloadStatusCallback IDODownloadStatusCallback_iface;
    LONG refs;
    HANDLE done_event;
    DWORD call_count;
    DODownloadState last_state;
    HRESULT last_error;
    UINT64 last_bytes_transferred;
};

static inline struct test_callback *impl_from_callback(IDODownloadStatusCallback *iface)
{
    return CONTAINING_RECORD(iface, struct test_callback, IDODownloadStatusCallback_iface);
}

static HRESULT WINAPI test_cb_QueryInterface(IDODownloadStatusCallback *iface, REFIID riid, void **ppv)
{
    if (IsEqualGUID(riid, &IID_IUnknown) || IsEqualGUID(riid, &IID_IDODownloadStatusCallback))
    {
        *ppv = iface;
        IDODownloadStatusCallback_AddRef(iface);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI test_cb_AddRef(IDODownloadStatusCallback *iface)
{
    struct test_callback *cb = impl_from_callback(iface);
    return InterlockedIncrement(&cb->refs);
}

static ULONG WINAPI test_cb_Release(IDODownloadStatusCallback *iface)
{
    struct test_callback *cb = impl_from_callback(iface);
    return InterlockedDecrement(&cb->refs);
}

static HRESULT WINAPI test_cb_OnStatusChange(IDODownloadStatusCallback *iface,
        IDODownload *download, const DO_DOWNLOAD_STATUS *status)
{
    struct test_callback *cb = impl_from_callback(iface);

    cb->call_count++;
    cb->last_state = status->State;
    cb->last_error = status->Error;
    cb->last_bytes_transferred = status->BytesTransferred;

    if (status->State == DODownloadState_Transferred ||
        status->State == DODownloadState_Paused ||
        status->State == DODownloadState_Aborted ||
        status->State == DODownloadState_Finalized)
    {
        SetEvent(cb->done_event);
    }
    return S_OK;
}

static const IDODownloadStatusCallbackVtbl test_cb_vtbl =
{
    test_cb_QueryInterface,
    test_cb_AddRef,
    test_cb_Release,
    test_cb_OnStatusChange
};

struct http_server_ctx
{
    SOCKET listen_sock;
    unsigned short port;
    HANDLE thread;
    volatile LONG stop;
    const char *payload;
    size_t payload_len;
};

static DWORD WINAPI http_server_thread(void *arg)
{
    struct http_server_ctx *ctx = arg;

    while (!ctx->stop)
    {
        fd_set rfds;
        struct timeval tv;
        SOCKET client;
        char req[2048];
        int n;

        FD_ZERO(&rfds);
        FD_SET(ctx->listen_sock, &rfds);
        tv.tv_sec = 0;
        tv.tv_usec = 100000;

        if (select(0, &rfds, NULL, NULL, &tv) <= 0)
            continue;

        client = accept(ctx->listen_sock, NULL, NULL);
        if (client == INVALID_SOCKET)
            continue;

        n = recv(client, req, sizeof(req) - 1, 0);
        if (n > 0)
        {
            char resp[512];
            req[n] = 0;

            if (strstr(req, "GET /missing "))
            {
                int len = sprintf(resp,
                        "HTTP/1.1 404 Not Found\r\n"
                        "Content-Length: 0\r\n"
                        "Connection: close\r\n\r\n");
                send(client, resp, len, 0);
            }
            else
            {
                const char *range = strstr(req, "Range: bytes=");
                if (range)
                {
                    unsigned long long start = 0, end = ctx->payload_len - 1;
                    int parsed = sscanf(range + 13, "%llu-%llu", &start, &end);
                    if (parsed == 1)
                        end = ctx->payload_len - 1;
                    if (start < ctx->payload_len && end >= start)
                    {
                        size_t slice_len;
                        int hdr_len;
                        if (end >= ctx->payload_len)
                            end = ctx->payload_len - 1;
                        slice_len = (size_t)(end - start + 1);
                        hdr_len = sprintf(resp,
                                "HTTP/1.1 206 Partial Content\r\n"
                                "Content-Range: bytes %llu-%llu/%lu\r\n"
                                "Content-Length: %lu\r\n"
                                "Connection: close\r\n\r\n",
                                start, end, (unsigned long)ctx->payload_len,
                                (unsigned long)slice_len);
                        send(client, resp, hdr_len, 0);
                        send(client, ctx->payload + start, (int)slice_len, 0);
                    }
                }
                else
                {
                    int hdr_len = sprintf(resp,
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Length: %lu\r\n"
                            "Connection: close\r\n\r\n",
                            (unsigned long)ctx->payload_len);
                    send(client, resp, hdr_len, 0);
                    send(client, ctx->payload, (int)ctx->payload_len, 0);
                }
            }
        }

        closesocket(client);
    }

    return 0;
}

static BOOL start_http_server(struct http_server_ctx *ctx, const char *payload)
{
    struct sockaddr_in addr;
    int addrlen = sizeof(addr);

    memset(ctx, 0, sizeof(*ctx));
    ctx->payload = payload;
    ctx->payload_len = strlen(payload);
    ctx->listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ctx->listen_sock == INVALID_SOCKET)
        return FALSE;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;

    if (bind(ctx->listen_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0 ||
        listen(ctx->listen_sock, 4) != 0 ||
        getsockname(ctx->listen_sock, (struct sockaddr *)&addr, &addrlen) != 0)
    {
        closesocket(ctx->listen_sock);
        ctx->listen_sock = INVALID_SOCKET;
        return FALSE;
    }

    ctx->port = ntohs(addr.sin_port);
    ctx->thread = CreateThread(NULL, 0, http_server_thread, ctx, 0, NULL);
    return ctx->thread != NULL;
}

static void stop_http_server(struct http_server_ctx *ctx)
{
    ctx->stop = 1;
    if (ctx->thread)
    {
        WaitForSingleObject(ctx->thread, 5000);
        CloseHandle(ctx->thread);
    }
    if (ctx->listen_sock != INVALID_SOCKET)
        closesocket(ctx->listen_sock);
}

static HRESULT create_do_manager(IDOManager **mgr, HMODULE *hmod_out)
{
    HRESULT hr;
    HMODULE hmod;
    HRESULT (WINAPI *pDllGetClassObject)(REFCLSID, REFIID, void **);
    IClassFactory *cf = NULL;

    *mgr = NULL;
    *hmod_out = NULL;

    hr = CoCreateInstance(&CLSID_DeliveryOptimization, NULL, CLSCTX_LOCAL_SERVER,
            &IID_IDOManager, (void **)mgr);
    if (SUCCEEDED(hr))
        return hr;

    hmod = LoadLibraryW(L"dosvc.dll");
    if (!hmod)
        return hr;

    pDllGetClassObject = (void *)GetProcAddress(hmod, "DllGetClassObject");
    if (!pDllGetClassObject)
    {
        FreeLibrary(hmod);
        return E_FAIL;
    }

    hr = pDllGetClassObject(&CLSID_DeliveryOptimization, &IID_IClassFactory, (void **)&cf);
    if (SUCCEEDED(hr))
    {
        hr = IClassFactory_CreateInstance(cf, NULL, &IID_IDOManager, (void **)mgr);
        IClassFactory_Release(cf);
    }
    if (SUCCEEDED(hr))
        *hmod_out = hmod;
    else
        FreeLibrary(hmod);
    return hr;
}

static void set_bstr_prop(IDODownload *dl, DODownloadProperty prop, const WCHAR *val)
{
    VARIANT v;
    HRESULT hr;

    VariantInit(&v);
    V_VT(&v) = VT_BSTR;
    V_BSTR(&v) = SysAllocString(val);
    hr = IDODownload_SetProperty(dl, prop, &v);
    ok(hr == S_OK, "SetProperty(%d) failed: %#lx\n", prop, hr);
    VariantClear(&v);
}

static void test_properties_and_enum(IDOManager *mgr)
{
    IDODownload *dl = NULL;
    IEnumUnknown *enum_unk = NULL;
    DO_DOWNLOAD_STATUS status;
    DO_DOWNLOAD_ENUM_CATEGORY cat;
    VARIANT v;
    IUnknown *unk = NULL;
    ULONG fetched = 0;
    HRESULT hr;

    hr = IDOManager_CreateDownload(mgr, &dl);
    ok(hr == S_OK && dl != NULL, "CreateDownload failed: %#lx\n", hr);

    hr = IDODownload_GetStatus(dl, &status);
    ok(hr == S_OK, "GetStatus failed: %#lx\n", hr);
    ok(status.State == DODownloadState_Created, "unexpected initial state %d\n", status.State);

    VariantInit(&v);
    hr = IDODownload_GetProperty(dl, DODownloadProperty_Id, &v);
    ok(hr == S_OK && V_VT(&v) == VT_BSTR && SysStringLen(V_BSTR(&v)) > 10,
            "unexpected Id property: hr=%#lx vt=%d\n", hr, V_VT(&v));
    hr = IDODownload_SetProperty(dl, DODownloadProperty_Id, &v);
    ok(hr == DO_E_READ_ONLY_PROPERTY, "expected DO_E_READ_ONLY_PROPERTY, got %#lx\n", hr);
    VariantClear(&v);

    hr = IDODownload_GetProperty(dl, (DODownloadProperty)999, &v);
    ok(hr == DO_E_UNKNOWN_PROPERTY_ID, "expected DO_E_UNKNOWN_PROPERTY_ID, got %#lx\n", hr);

    set_bstr_prop(dl, DODownloadProperty_ContentId, L"TestContent-123");
    set_bstr_prop(dl, DODownloadProperty_DisplayName, L"Test Download");
    set_bstr_prop(dl, DODownloadProperty_HttpCustomAuthHeaders, L"Authorization: Bearer test\r\n");

    VariantInit(&v);
    hr = IDODownload_GetProperty(dl, DODownloadProperty_HttpCustomAuthHeaders, &v);
    ok(hr == E_ACCESSDENIED, "expected E_ACCESSDENIED for write-only auth headers, got %#lx\n", hr);

    cat.Property = DODownloadProperty_ContentId;
    cat.Value = L"testcontent-123";
    hr = IDOManager_EnumDownloads(mgr, &cat, &enum_unk);
    ok(hr == S_OK && enum_unk != NULL, "EnumDownloads failed: %#lx\n", hr);

    hr = IEnumUnknown_Next(enum_unk, 1, &unk, &fetched);
    ok(hr == S_OK && fetched == 1 && unk != NULL, "Next failed: %#lx fetched=%lu\n", hr, fetched);
    if (unk) IUnknown_Release(unk);
    IEnumUnknown_Release(enum_unk);

    /* Finalize from Created must fail */
    hr = IDODownload_Finalize(dl);
    ok(hr == DO_E_INVALID_STATE, "expected DO_E_INVALID_STATE, got %#lx\n", hr);

    /* Abort removes download from EnumDownloads */
    hr = IDODownload_Abort(dl);
    ok(hr == S_OK, "Abort failed: %#lx\n", hr);

    hr = IDODownload_GetStatus(dl, &status);
    ok(hr == S_OK && status.State == DODownloadState_Aborted, "expected Aborted, got %d\n", status.State);

    hr = IDOManager_EnumDownloads(mgr, &cat, &enum_unk);
    ok(hr == S_OK, "EnumDownloads after Abort failed: %#lx\n", hr);
    hr = IEnumUnknown_Next(enum_unk, 1, &unk, &fetched);
    ok(hr == S_FALSE && fetched == 0, "expected 0 results after Abort, got hr=%#lx fetched=%lu\n", hr, fetched);
    IEnumUnknown_Release(enum_unk);

    IDODownload_Release(dl);
}

static void test_http_downloads(IDOManager *mgr)
{
    static const char payload[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    struct http_server_ctx srv;
    IDODownload *dl = NULL;
    IStream *stream = NULL;
    struct test_callback cb;
    WCHAR url[128], tmp_dir[MAX_PATH], local_path[MAX_PATH];
    DO_DOWNLOAD_STATUS status;
    VARIANT v;
    HRESULT hr;

    if (!start_http_server(&srv, payload))
    {
        skip("Could not start local HTTP test server\n");
        return;
    }

    /* 1. Full file download (blocking mode + callback + Finalize) */
    GetTempPathW(ARRAY_SIZE(tmp_dir), tmp_dir);
    swprintf(local_path, ARRAY_SIZE(local_path), L"%sdosvc_test_%lu.bin", tmp_dir, GetCurrentProcessId());
    DeleteFileW(local_path);
    swprintf(url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/test.bin", srv.port);

    memset(&cb, 0, sizeof(cb));
    cb.IDODownloadStatusCallback_iface.lpVtbl = &test_cb_vtbl;
    cb.refs = 1;
    cb.done_event = CreateEventW(NULL, TRUE, FALSE, NULL);

    hr = IDOManager_CreateDownload(mgr, &dl);
    ok(hr == S_OK, "CreateDownload failed: %#lx\n", hr);
    set_bstr_prop(dl, DODownloadProperty_Uri, url);
    set_bstr_prop(dl, DODownloadProperty_LocalPath, local_path);

    VariantInit(&v);
    V_VT(&v) = VT_BOOL;
    V_BOOL(&v) = VARIANT_TRUE;
    hr = IDODownload_SetProperty(dl, DODownloadProperty_BlockingMode, &v);
    ok(hr == S_OK, "SetProperty(BlockingMode) failed: %#lx\n", hr);

    VariantInit(&v);
    V_VT(&v) = VT_UNKNOWN;
    V_UNKNOWN(&v) = (IUnknown *)&cb.IDODownloadStatusCallback_iface;
    hr = IDODownload_SetProperty(dl, DODownloadProperty_CallbackInterface, &v);
    ok(hr == S_OK, "SetProperty(CallbackInterface) failed: %#lx\n", hr);

    hr = IDODownload_Start(dl, NULL);
    ok(hr == S_OK, "Start failed: %#lx\n", hr);

    hr = IDODownload_GetStatus(dl, &status);
    ok(hr == S_OK, "GetStatus failed: %#lx\n", hr);
    ok(status.State == DODownloadState_Transferred, "expected Transferred, got %d\n", status.State);
    ok(status.BytesTransferred == strlen(payload), "expected %lu bytes, got %I64u\n",
            (unsigned long)strlen(payload), status.BytesTransferred);
    ok(cb.call_count >= 2, "expected callback calls, got %lu\n", cb.call_count);

    VariantInit(&v);
    hr = IDODownload_GetProperty(dl, DODownloadProperty_HttpStatusCode, &v);
    ok(hr == S_OK && V_VT(&v) == VT_UI4 && V_UI4(&v) == 200,
            "expected HTTP 200, got hr=%#lx code=%lu\n", hr, V_UI4(&v));

    hr = IDODownload_Finalize(dl);
    ok(hr == S_OK, "Finalize failed: %#lx\n", hr);

    {
        HANDLE hf = CreateFileW(local_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        char read_buf[128] = {0};
        DWORD read_len = 0;
        ok(hf != INVALID_HANDLE_VALUE, "finalized file missing: %lu\n", GetLastError());
        if (hf != INVALID_HANDLE_VALUE)
        {
            ok(ReadFile(hf, read_buf, sizeof(read_buf) - 1, &read_len, NULL), "ReadFile failed\n");
            ok(read_len == strlen(payload) && !memcmp(read_buf, payload, read_len),
                    "file content mismatch: len=%lu\n", read_len);
            CloseHandle(hf);
        }
    }

    DeleteFileW(local_path);
    IDODownload_Release(dl);

    /* 2. Ranged download into IStream */
    hr = CreateStreamOnHGlobal(NULL, TRUE, &stream);
    ok(hr == S_OK, "CreateStreamOnHGlobal failed: %#lx\n", hr);

    hr = IDOManager_CreateDownload(mgr, &dl);
    ok(hr == S_OK, "CreateDownload failed: %#lx\n", hr);
    set_bstr_prop(dl, DODownloadProperty_Uri, url);

    VariantInit(&v);
    V_VT(&v) = VT_BOOL;
    V_BOOL(&v) = VARIANT_TRUE;
    IDODownload_SetProperty(dl, DODownloadProperty_BlockingMode, &v);

    VariantInit(&v);
    V_VT(&v) = VT_UNKNOWN;
    V_UNKNOWN(&v) = (IUnknown *)stream;
    hr = IDODownload_SetProperty(dl, DODownloadProperty_StreamInterface, &v);
    ok(hr == S_OK, "SetProperty(StreamInterface) failed: %#lx\n", hr);

    {
        BYTE range_mem[sizeof(DO_DOWNLOAD_RANGES_INFO) + sizeof(DO_DOWNLOAD_RANGE)];
        DO_DOWNLOAD_RANGES_INFO *rinfo = (DO_DOWNLOAD_RANGES_INFO *)range_mem;
        LARGE_INTEGER pos;
        char read_buf[32] = {0};
        ULONG got = 0;

        rinfo->RangeCount = 1;
        rinfo->Ranges[0].Offset = 10;
        rinfo->Ranges[0].Length = 16;

        hr = IDODownload_Start(dl, rinfo);
        ok(hr == S_OK, "Ranged Start failed: %#lx\n", hr);

        pos.QuadPart = 10;
        IStream_Seek(stream, pos, STREAM_SEEK_SET, NULL);
        hr = IStream_Read(stream, read_buf, 16, &got);
        ok(hr == S_OK && got == 16 && !memcmp(read_buf, payload + 10, 16),
                "range stream content mismatch: hr=%#lx got=%lu buf=%.16s\n", hr, got, read_buf);
    }

    IDODownload_Finalize(dl);
    IDODownload_Release(dl);
    IStream_Release(stream);

    /* 3. HTTP 404 error handling */
    swprintf(url, ARRAY_SIZE(url), L"http://127.0.0.1:%u/missing", srv.port);
    hr = IDOManager_CreateDownload(mgr, &dl);
    ok(hr == S_OK, "CreateDownload failed: %#lx\n", hr);
    set_bstr_prop(dl, DODownloadProperty_Uri, url);
    set_bstr_prop(dl, DODownloadProperty_LocalPath, local_path);

    VariantInit(&v);
    V_VT(&v) = VT_BOOL;
    V_BOOL(&v) = VARIANT_TRUE;
    IDODownload_SetProperty(dl, DODownloadProperty_BlockingMode, &v);

    hr = IDODownload_Start(dl, NULL);
    ok(hr == DO_E_HTTP_STATUS_404, "expected DO_E_HTTP_STATUS_404, got %#lx\n", hr);
    hr = IDODownload_GetStatus(dl, &status);
    ok(hr == S_OK && status.State == DODownloadState_Paused && status.Error == DO_E_HTTP_STATUS_404,
            "unexpected 404 status: state=%d err=%#lx\n", status.State, status.Error);

    IDODownload_Abort(dl);
    IDODownload_Release(dl);
    CloseHandle(cb.done_event);
    stop_http_server(&srv);
}

START_TEST(dosvc)
{
    WSADATA wsa;
    IDOManager *mgr = NULL;
    HMODULE hmod = NULL;
    HRESULT hr;

    WSAStartup(MAKEWORD(2, 2), &wsa);
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    hr = create_do_manager(&mgr, &hmod);
    if (FAILED(hr))
    {
        win_skip("Delivery Optimization unavailable (%#lx), skipping tests\n", hr);
        goto done;
    }

    test_properties_and_enum(mgr);
    test_http_downloads(mgr);

    IDOManager_Release(mgr);
    if (hmod) FreeLibrary(hmod);

done:
    CoUninitialize();
    WSACleanup();
}
