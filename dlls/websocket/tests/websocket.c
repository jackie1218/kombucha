/*
 * Conformance tests for websocket.dll
 *
 * Copyright 2026 Wine contributors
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

#define WIN32_LEAN_AND_MEAN
#include <setjmp.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "websocket.h"
#include "wine/test.h"

static jmp_buf exc_jmpbuf;
static DWORD exc_code;
static DWORD exc_flags;
static DWORD exc_num_params;
static ULONG_PTR exc_params[4];

static LONG CALLBACK invalid_handle_veh(EXCEPTION_POINTERS *ep)
{
    if (ep->ExceptionRecord->ExceptionCode == 0 &&
        (ep->ExceptionRecord->ExceptionFlags & EXCEPTION_NONCONTINUABLE))
    {
        ULONG i;
        exc_code = ep->ExceptionRecord->ExceptionCode;
        exc_flags = ep->ExceptionRecord->ExceptionFlags;
        exc_num_params = ep->ExceptionRecord->NumberParameters;
        for (i = 0; i < exc_num_params && i < ARRAY_SIZE(exc_params); i++)
            exc_params[i] = ep->ExceptionRecord->ExceptionInformation[i];
        longjmp(exc_jmpbuf, 1);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void test_invalid_handle_exceptions(void)
{
    PVOID veh;
    DWORD fake_obj[16];

    memset(fake_obj, 0, sizeof(fake_obj));
    veh = AddVectoredExceptionHandler(TRUE, invalid_handle_veh);
    ok(veh != NULL, "AddVectoredExceptionHandler failed\n");

    exc_code = 0xdeadbeef;
    exc_flags = 0;
    exc_num_params = 0;
    if (!setjmp(exc_jmpbuf))
    {
        WebSocketAbortHandle(NULL);
        ok(0, "expected exception for WebSocketAbortHandle(NULL)\n");
    }
    else
    {
        ok(exc_code == 0, "got code %#lx\n", exc_code);
        ok((exc_flags & EXCEPTION_NONCONTINUABLE) != 0, "got flags %#lx\n", exc_flags);
        ok(exc_num_params == 2, "got params %lu\n", exc_num_params);
        ok(exc_params[0] == 1 && exc_params[1] == 0, "got info %Ix, %Ix\n", exc_params[0], exc_params[1]);
    }

    exc_code = 0xdeadbeef;
    exc_flags = 0;
    exc_num_params = 0;
    if (!setjmp(exc_jmpbuf))
    {
        WebSocketSend(NULL, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, NULL, NULL);
        ok(0, "expected exception for WebSocketSend(NULL)\n");
    }
    else
    {
        ok(exc_code == 0 && (exc_flags & EXCEPTION_NONCONTINUABLE) && exc_num_params == 2 &&
           exc_params[0] == 1 && exc_params[1] == 0, "unexpected send(NULL) exception\n");
    }

    exc_code = 0xdeadbeef;
    exc_flags = 0;
    exc_num_params = 0;
    if (!setjmp(exc_jmpbuf))
    {
        WebSocketDeleteHandle((WEB_SOCKET_HANDLE)fake_obj);
        ok(0, "expected exception for WebSocketDeleteHandle(invalid)\n");
    }
    else
    {
        ok(exc_code == 0 && (exc_flags & EXCEPTION_NONCONTINUABLE) && exc_num_params == 2 &&
           exc_params[0] == 1 && exc_params[1] == (ULONG_PTR)fake_obj,
           "unexpected delete(invalid) exception: %#lx, %#lx, %lu, %Ix, %Ix\n",
           exc_code, exc_flags, exc_num_params, exc_params[0], exc_params[1]);
    }

    RemoveVectoredExceptionHandler(veh);
}

struct wire_buf
{
    BYTE *data;
    ULONG len;
    ULONG cap;
};

static void wire_init(struct wire_buf *w)
{
    w->data = NULL;
    w->len = 0;
    w->cap = 0;
}

static void wire_free(struct wire_buf *w)
{
    free(w->data);
    w->data = NULL;
    w->len = 0;
    w->cap = 0;
}

static void wire_append(struct wire_buf *w, const BYTE *src, ULONG len)
{
    if (len == 0)
        return;
    if (w->len + len > w->cap)
    {
        ULONG new_cap = w->cap ? w->cap * 2 : 256;
        while (new_cap < w->len + len)
            new_cap *= 2;
        w->data = realloc(w->data, new_cap);
        ok(w->data != NULL, "realloc failed\n");
        w->cap = new_cap;
    }
    memcpy(w->data + w->len, src, len);
    w->len += len;
}

static HRESULT create_connected_pair(const PWEB_SOCKET_PROPERTY client_props, ULONG client_prop_count,
                                     const PWEB_SOCKET_PROPERTY server_props, ULONG server_prop_count,
                                     WEB_SOCKET_HANDLE *client_out, WEB_SOCKET_HANDLE *server_out)
{
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    PWEB_SOCKET_HTTP_HEADER client_hdrs = NULL, server_hdrs = NULL;
    ULONG client_hdr_count = 0, server_hdr_count = 0;
    WEB_SOCKET_HTTP_HEADER req_hdrs[8];
    HRESULT hr;
    ULONG i;

    hr = WebSocketCreateClientHandle(client_props, client_prop_count, &client);
    if (FAILED(hr))
        return hr;
    hr = WebSocketCreateServerHandle(server_props, server_prop_count, &server);
    if (FAILED(hr))
    {
        WebSocketDeleteHandle(client);
        return hr;
    }

    hr = WebSocketBeginClientHandshake(client, NULL, 0, NULL, 0, NULL, 0,
                                       &client_hdrs, &client_hdr_count);
    if (FAILED(hr))
        goto fail;

    for (i = 0; i < client_hdr_count; i++)
        req_hdrs[i] = client_hdrs[i];
    req_hdrs[client_hdr_count].pcName = (PCHAR)"Host";
    req_hdrs[client_hdr_count].ulNameLength = 4;
    req_hdrs[client_hdr_count].pcValue = (PCHAR)"localhost";
    req_hdrs[client_hdr_count].ulValueLength = 9;

    hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req_hdrs, client_hdr_count + 1,
                                       &server_hdrs, &server_hdr_count);
    if (FAILED(hr))
        goto fail;

    hr = WebSocketEndClientHandshake(client, server_hdrs, server_hdr_count, NULL, NULL, NULL);
    if (FAILED(hr))
        goto fail;

    hr = WebSocketEndServerHandshake(server);
    if (FAILED(hr))
        goto fail;

    *client_out = client;
    *server_out = server;
    return S_OK;

fail:
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);
    return hr;
}

/* Drain send actions from handle into wire buffer until send complete or NO_ACTION */
static HRESULT pump_send_to_wire(WEB_SOCKET_HANDLE h, struct wire_buf *wire, ULONG max_bufs,
                                 PVOID expected_ctx, ULONG *send_actions_out, ULONG *max_bufs_seen_out)
{
    WEB_SOCKET_BUFFER bufs[4];
    ULONG count, i;
    WEB_SOCKET_ACTION action;
    WEB_SOCKET_BUFFER_TYPE btype;
    PVOID app_ctx, act_ctx;
    ULONG send_actions = 0, max_seen = 0;
    BOOL saw_complete = FALSE;
    HRESULT hr;

    for (;;)
    {
        count = max_bufs;
        app_ctx = (PVOID)0xdeadbeef;
        hr = WebSocketGetAction(h, WEB_SOCKET_SEND_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        if (FAILED(hr))
            return hr;
        if (action == WEB_SOCKET_NO_ACTION)
            break;

        if (action == WEB_SOCKET_SEND_TO_NETWORK_ACTION)
        {
            send_actions++;
            if (count > max_seen)
                max_seen = count;
            ok(count >= 1 && count <= max_bufs, "unexpected buffer count %lu\n", count);
            ok(btype == 0, "unexpected btype %#x\n", btype);
            ok(act_ctx != NULL, "expected non-NULL action context\n");
            if (expected_ctx)
                ok(app_ctx == expected_ctx, "got ctx %p, expected %p\n", app_ctx, expected_ctx);
            for (i = 0; i < count; i++)
                wire_append(wire, bufs[i].Data.pbBuffer, bufs[i].Data.ulBufferLength);
            WebSocketCompleteAction(h, act_ctx, 0);
        }
        else if (action == WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION)
        {
            ok(count == 0, "expected 0 buffers on send complete, got %lu\n", count);
            ok(btype == 0, "expected btype 0, got %#x\n", btype);
            if (expected_ctx)
                ok(app_ctx == expected_ctx, "got ctx %p, expected %p\n", app_ctx, expected_ctx);
            WebSocketCompleteAction(h, act_ctx, 0);
            saw_complete = TRUE;
            break;
        }
        else
        {
            ok(0, "unexpected send queue action %u\n", action);
            break;
        }
    }

    if (send_actions_out)
        *send_actions_out = send_actions;
    if (max_bufs_seen_out)
        *max_bufs_seen_out = max_seen;
    return saw_complete ? S_OK : S_FALSE;
}

/* Feed wire bytes into receiver handle (either all at once or trickle_step bytes at a time)
 * until a complete message/close/ping-pong is assembled or an error occurs. */
static HRESULT pump_recv_from_wire(WEB_SOCKET_HANDLE h, const BYTE *wire, ULONG wire_len,
                                   ULONG trickle_step, WEB_SOCKET_BUFFER *caller_buf,
                                   struct wire_buf *out_payload, WEB_SOCKET_BUFFER_TYPE *final_btype,
                                   USHORT *close_status_out, ULONG *frag_count_out,
                                   struct wire_buf *auto_pong_wire)
{
    ULONG wire_pos = 0, frags = 0;
    HRESULT hr;

    for (;;)
    {
        WEB_SOCKET_BUFFER bufs[2];
        ULONG count;
        WEB_SOCKET_ACTION action;
        WEB_SOCKET_BUFFER_TYPE btype;
        PVOID app_ctx, act_ctx;

        hr = WebSocketReceive(h, caller_buf, (PVOID)0x1234);
        if (FAILED(hr))
            return hr;

        for (;;)
        {
            count = 2;
            app_ctx = (PVOID)0xdeadbeef;
            hr = WebSocketGetAction(h, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &act_ctx);
            if (FAILED(hr))
            {
                ok(action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION,
                   "expected INDICATE_RECEIVE_COMPLETE on error, got %u\n", action);
                ok(count == 0, "expected 0 buffers on error, got %lu\n", count);
                ok(act_ctx == NULL, "expected NULL action context on error, got %p\n", act_ctx);
                ok(app_ctx == (PVOID)0x1234, "unexpected app_ctx %p\n", app_ctx);
                return hr;
            }

            if (action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION)
            {
                ULONG avail = wire_len - wire_pos;
                ULONG take = bufs[0].Data.ulBufferLength;
                ok(count == 1, "expected 1 recv buffer, got %lu\n", count);
                if (trickle_step && take > trickle_step)
                    take = trickle_step;
                if (take > avail)
                    take = avail;
                if (take == 0)
                {
                    WebSocketCompleteAction(h, act_ctx, 0);
                    return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
                }
                memcpy(bufs[0].Data.pbBuffer, wire + wire_pos, take);
                wire_pos += take;
                WebSocketCompleteAction(h, act_ctx, take);
            }
            else if (action == WEB_SOCKET_SEND_TO_NETWORK_ACTION)
            {
                ULONG i;
                ok(app_ctx == NULL, "expected NULL app_ctx for auto-PONG, got %p\n", app_ctx);
                if (auto_pong_wire)
                {
                    for (i = 0; i < count; i++)
                        wire_append(auto_pong_wire, bufs[i].Data.pbBuffer, bufs[i].Data.ulBufferLength);
                }
                WebSocketCompleteAction(h, act_ctx, 0);
            }
            else if (action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION)
            {
                ok(count == 1, "expected 1 buffer on receive complete, got %lu\n", count);
                ok(app_ctx == (PVOID)0x1234, "unexpected app_ctx %p\n", app_ctx);
                if (btype == WEB_SOCKET_CLOSE_BUFFER_TYPE)
                {
                    if (close_status_out)
                        *close_status_out = bufs[0].CloseStatus.usStatus;
                    if (out_payload && bufs[0].CloseStatus.ulReasonLength > 0)
                        wire_append(out_payload, bufs[0].CloseStatus.pbReason,
                                    bufs[0].CloseStatus.ulReasonLength);
                    WebSocketCompleteAction(h, act_ctx, 0);
                    if (final_btype)
                        *final_btype = btype;
                    if (frag_count_out)
                        *frag_count_out = frags + 1;
                    return S_OK;
                }
                else if (btype == WEB_SOCKET_PING_PONG_BUFFER_TYPE)
                {
                    ok(bufs[0].Data.pbBuffer == NULL, "expected NULL pbBuffer for PING_PONG\n");
                    ok(bufs[0].Data.ulBufferLength == 0, "expected 0 length for PING_PONG\n");
                    WebSocketCompleteAction(h, act_ctx, 0);
                    if (final_btype)
                        *final_btype = btype;
                    if (frag_count_out)
                        *frag_count_out = frags + 1;
                    return S_OK;
                }
                else
                {
                    if (out_payload && bufs[0].Data.ulBufferLength > 0)
                        wire_append(out_payload, bufs[0].Data.pbBuffer, bufs[0].Data.ulBufferLength);
                    WebSocketCompleteAction(h, act_ctx, 0);
                    frags++;

                    if (btype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE ||
                        btype == WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE ||
                        (((UINT)btype <= 0x1ffu) && ((UINT)btype & 0x100u)))
                    {
                        if (final_btype)
                            *final_btype = btype;
                        if (frag_count_out)
                            *frag_count_out = frags;
                        return S_OK;
                    }
                    break; /* post next WebSocketReceive for remaining fragments */
                }
            }
            else
            {
                ok(0, "unexpected action %u\n", action);
                return E_UNEXPECTED;
            }
        }
    }
}

static void test_abi_layouts(void)
{
    if (sizeof(void *) == 8)
    {
        ok(sizeof(WEB_SOCKET_PROPERTY) == 24, "unexpected size %u\n", (unsigned)sizeof(WEB_SOCKET_PROPERTY));
        ok(offsetof(WEB_SOCKET_PROPERTY, pvValue) == 8, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_PROPERTY, ulValueSize) == 16, "unexpected offset\n");

        ok(sizeof(WEB_SOCKET_HTTP_HEADER) == 32, "unexpected size %u\n", (unsigned)sizeof(WEB_SOCKET_HTTP_HEADER));
        ok(offsetof(WEB_SOCKET_HTTP_HEADER, ulNameLength) == 8, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_HTTP_HEADER, pcValue) == 16, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_HTTP_HEADER, ulValueLength) == 24, "unexpected offset\n");

        ok(sizeof(WEB_SOCKET_BUFFER) == 16, "unexpected size %u\n", (unsigned)sizeof(WEB_SOCKET_BUFFER));
        ok(offsetof(WEB_SOCKET_BUFFER, CloseStatus.ulReasonLength) == 8, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_BUFFER, CloseStatus.usStatus) == 12, "unexpected offset\n");
    }
    else
    {
        ok(sizeof(WEB_SOCKET_PROPERTY) == 12, "unexpected size %u\n", (unsigned)sizeof(WEB_SOCKET_PROPERTY));
        ok(offsetof(WEB_SOCKET_PROPERTY, pvValue) == 4, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_PROPERTY, ulValueSize) == 8, "unexpected offset\n");

        ok(sizeof(WEB_SOCKET_HTTP_HEADER) == 16, "unexpected size %u\n", (unsigned)sizeof(WEB_SOCKET_HTTP_HEADER));
        ok(offsetof(WEB_SOCKET_HTTP_HEADER, ulNameLength) == 4, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_HTTP_HEADER, pcValue) == 8, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_HTTP_HEADER, ulValueLength) == 12, "unexpected offset\n");

        ok(sizeof(WEB_SOCKET_BUFFER) == 12, "unexpected size %u\n", (unsigned)sizeof(WEB_SOCKET_BUFFER));
        ok(offsetof(WEB_SOCKET_BUFFER, CloseStatus.ulReasonLength) == 4, "unexpected offset\n");
        ok(offsetof(WEB_SOCKET_BUFFER, CloseStatus.usStatus) == 8, "unexpected offset\n");
    }
}

static void test_global_properties(void)
{
    ULONG val, size;
    HRESULT hr;

    hr = WebSocketGetGlobalProperty(WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE, &val, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    size = 4;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE, NULL, &size);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* Size query with NULL value and *size == 0 */
    size = 0;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_KEEPALIVE_INTERVAL_PROPERTY_TYPE, NULL, &size);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), "got %#lx\n", hr);
    ok(size == 4, "got size %lu\n", size);

    size = 0;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE, NULL, &size);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), "got %#lx\n", hr);
    ok(size == 4, "got size %lu\n", size);

    size = 3;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE, &val, &size);
    ok(hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), "got %#lx\n", hr);
    ok(size == 4, "got size %lu\n", size);

    /* Normal queries */
    val = 0;
    size = 4;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE, &val, &size);
    ok(hr == S_OK, "got %#lx\n", hr);
    ok(size == 4, "got size %lu\n", size);
    ok(val == 13, "got version %lu\n", val);

    val = 0;
    size = 16;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE, &val, &size);
    ok(hr == S_OK, "got %#lx\n", hr);
    ok(size == 4, "got size %lu\n", size);
    ok(val == 13, "got version %lu\n", val);

    val = 0;
    size = 4;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_KEEPALIVE_INTERVAL_PROPERTY_TYPE, &val, &size);
    ok(hr == S_OK, "got %#lx\n", hr);
    ok(size == 4, "got size %lu\n", size);
    ok(val >= 15000, "got keepalive %lu\n", val);

    /* Invalid / non-global property types must not touch *ulSize */
    size = 77;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE, &val, &size);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    ok(size == 77, "size modified to %lu\n", size);

    size = 77;
    hr = WebSocketGetGlobalProperty(WEB_SOCKET_DISABLE_UTF8_VERIFICATION_PROPERTY_TYPE, &val, &size);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    ok(size == 77, "size modified to %lu\n", size);

    size = 77;
    hr = WebSocketGetGlobalProperty((WEB_SOCKET_PROPERTY_TYPE)7, &val, &size);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    ok(size == 77, "size modified to %lu\n", size);

    size = 77;
    hr = WebSocketGetGlobalProperty((WEB_SOCKET_PROPERTY_TYPE)0xffffffffu, &val, &size);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    ok(size == 77, "size modified to %lu\n", size);
}

static void test_handle_creation_and_properties(void)
{
    WEB_SOCKET_HANDLE h, h2;
    WEB_SOCKET_PROPERTY props[32];
    ULONG val, val2;
    BOOL bval;
    BYTE *caller_mem;
    PVOID aligned_ptr, misaligned_ptr;
    HRESULT hr;

    /* NULL delete is a safe no-op */
    WebSocketDeleteHandle(NULL);

    /* NULL properties with count == 0 */
    h = NULL;
    hr = WebSocketCreateClientHandle(NULL, 0, &h);
    ok(hr == S_OK && h != NULL, "got %#lx, %p\n", hr, h);
    WebSocketDeleteHandle(h);

    h = NULL;
    hr = WebSocketCreateServerHandle(NULL, 0, &h);
    ok(hr == S_OK && h != NULL, "got %#lx, %p\n", hr, h);
    WebSocketDeleteHandle(h);

    /* NULL properties with count == 1; *phWebSocket untouched */
    h = (WEB_SOCKET_HANDLE)0xdeadbeef;
    hr = WebSocketCreateClientHandle(NULL, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    ok(h == (WEB_SOCKET_HANDLE)0xdeadbeef, "handle written on failure\n");

    /* count == 32 rejected */
    memset(props, 0, sizeof(props));
    hr = WebSocketCreateClientHandle(props, 32, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* Duplicate property rejected */
    val = 512;
    val2 = 1024;
    props[0].Type = WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE;
    props[0].pvValue = &val;
    props[0].ulValueSize = sizeof(val);
    props[1].Type = WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE;
    props[1].pvValue = &val2;
    props[1].ulValueSize = sizeof(val2);
    hr = WebSocketCreateClientHandle(props, 2, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* RECEIVE_BUFFER_SIZE boundaries */
    val = 255;
    props[0].Type = WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE;
    props[0].pvValue = &val;
    props[0].ulValueSize = sizeof(val);
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    val = 256;
    props[0].ulValueSize = 2;
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    props[0].ulValueSize = sizeof(val);
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == S_OK, "got %#lx\n", hr);
    WebSocketDeleteHandle(h);

    /* SEND_BUFFER_SIZE boundaries */
    val = 15;
    props[0].Type = WEB_SOCKET_SEND_BUFFER_SIZE_PROPERTY_TYPE;
    props[0].pvValue = &val;
    props[0].ulValueSize = sizeof(val);
    hr = WebSocketCreateServerHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    val = 16;
    props[0].ulValueSize = 8;
    hr = WebSocketCreateServerHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    props[0].ulValueSize = sizeof(val);
    hr = WebSocketCreateServerHandle(props, 1, &h);
    ok(hr == S_OK, "got %#lx\n", hr);
    WebSocketDeleteHandle(h);

    /* DISABLE_MASKING & DISABLE_UTF8_VERIFICATION */
    bval = 42;
    props[0].Type = WEB_SOCKET_DISABLE_MASKING_PROPERTY_TYPE;
    props[0].pvValue = &bval;
    props[0].ulValueSize = 1;
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    props[0].ulValueSize = sizeof(BOOL);
    props[1].Type = WEB_SOCKET_DISABLE_UTF8_VERIFICATION_PROPERTY_TYPE;
    props[1].pvValue = &bval;
    props[1].ulValueSize = sizeof(BOOL);
    hr = WebSocketCreateClientHandle(props, 2, &h);
    ok(hr == S_OK, "got %#lx\n", hr);
    WebSocketDeleteHandle(h);

    /* Read-only / unknown properties rejected on create */
    val = 30000;
    props[0].Type = WEB_SOCKET_KEEPALIVE_INTERVAL_PROPERTY_TYPE;
    props[0].pvValue = &val;
    props[0].ulValueSize = sizeof(val);
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    val = 13;
    props[0].Type = WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE;
    hr = WebSocketCreateServerHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    props[0].Type = (WEB_SOCKET_PROPERTY_TYPE)7;
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* ALLOCATED_BUFFER alignment & caller-ownership test */
    caller_mem = calloc(1, 1024);
    ok(caller_mem != NULL, "calloc failed\n");
    aligned_ptr = caller_mem;
    misaligned_ptr = caller_mem + 1;

    props[0].Type = WEB_SOCKET_ALLOCATED_BUFFER_PROPERTY_TYPE;
    props[0].pvValue = &misaligned_ptr;
    props[0].ulValueSize = sizeof(PVOID);
    hr = WebSocketCreateClientHandle(props, 1, &h);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* Both ulValueSize == sizeof(PVOID) and ulValueSize == total_size accepted */
    val = 256;
    val2 = 64;
    props[0].Type = WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE;
    props[0].pvValue = &val;
    props[0].ulValueSize = sizeof(val);
    props[1].Type = WEB_SOCKET_SEND_BUFFER_SIZE_PROPERTY_TYPE;
    props[1].pvValue = &val2;
    props[1].ulValueSize = sizeof(val2);
    props[2].Type = WEB_SOCKET_ALLOCATED_BUFFER_PROPERTY_TYPE;
    props[2].pvValue = &aligned_ptr;
    props[2].ulValueSize = sizeof(PVOID);
    hr = WebSocketCreateClientHandle(props, 3, &h);
    ok(hr == S_OK, "got %#lx\n", hr);
    WebSocketDeleteHandle(h);

    /* Full loopback with caller-owned buffer; verify WebSocketDeleteHandle does not free it */
    props[2].ulValueSize = 256 + 64 + 144;
    hr = create_connected_pair(props, 3, NULL, 0, &h, &h2);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        struct wire_buf wire, recv_data;
        WEB_SOCKET_BUFFER sb;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        BYTE msg[] = "caller-owned-buffer-test";

        wire_init(&wire);
        wire_init(&recv_data);
        sb.Data.pbBuffer = msg;
        sb.Data.ulBufferLength = sizeof(msg) - 1;
        hr = WebSocketSend(h, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)1);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(h, &wire, 2, (PVOID)1, NULL, NULL);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_recv_from_wire(h2, wire.data, wire.len, 0, NULL, &recv_data, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK, "got %#lx\n", hr);
        ok(rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, "got %#x\n", rbtype);
        ok(recv_data.len == sizeof(msg) - 1 && !memcmp(recv_data.data, msg, recv_data.len), "payload mismatch\n");
        wire_free(&wire);
        wire_free(&recv_data);
    }
    WebSocketDeleteHandle(h);
    WebSocketDeleteHandle(h2);
    /* Caller memory must still be valid and freeable by caller */
    memset(caller_mem, 0x55, 1024);
    free(caller_mem);

    /* Buffer size arithmetic overflow on WebSocketEndServerHandshake + state reversion */
    val = 0xffffff00u;
    val2 = 0x200u;
    props[0].Type = WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE;
    props[0].pvValue = &val;
    props[0].ulValueSize = sizeof(val);
    props[1].Type = WEB_SOCKET_SEND_BUFFER_SIZE_PROPERTY_TYPE;
    props[1].pvValue = &val2;
    props[1].ulValueSize = sizeof(val2);
    hr = WebSocketCreateServerHandle(props, 2, &h);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_HTTP_HEADER req[] = {
            { (PCHAR)"Host", 4, (PCHAR)"localhost", 9 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
        };
        PWEB_SOCKET_HTTP_HEADER resp = NULL;
        ULONG resp_cnt = 0;

        hr = WebSocketBeginServerHandshake(h, NULL, NULL, 0, req, ARRAY_SIZE(req), &resp, &resp_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);

        hr = WebSocketEndServerHandshake(h);
        ok(hr == HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW), "got %#lx\n", hr);

        /* Must have reverted to SERVER_CREATED */
        hr = WebSocketEndServerHandshake(h);
        ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    }
    WebSocketDeleteHandle(h);
}

static void test_lifecycle_transitions(void)
{
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    PWEB_SOCKET_HTTP_HEADER hdrs = NULL, hdrs2 = NULL;
    ULONG cnt = 0, cnt2 = 0;
    char key1[25];
    WEB_SOCKET_BUFFER bufs[2];
    WEB_SOCKET_ACTION action;
    WEB_SOCKET_BUFFER_TYPE btype;
    PVOID app_ctx, act_ctx;
    ULONG buf_cnt = 2;
    HRESULT hr;

    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* Disallowed calls in CLIENT_CREATED */
    hr = WebSocketEndClientHandshake(client, NULL, 0, NULL, NULL, NULL);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketBeginServerHandshake(client, NULL, NULL, 0, NULL, 0, &hdrs, &cnt);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketEndServerHandshake(client);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, NULL, NULL);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketReceive(client, NULL, NULL);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &buf_cnt,
                            &action, &btype, &app_ctx, &act_ctx);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);

    /* Abort and CompleteAction before READY are silent no-ops */
    WebSocketAbortHandle(client);
    WebSocketCompleteAction(client, (PVOID)0x1234, 0);

    /* Calling BeginClientHandshake twice generates a fresh 24-byte key */
    hr = WebSocketBeginClientHandshake(client, NULL, 0, NULL, 0, NULL, 0, &hdrs, &cnt);
    ok(hr == S_OK && cnt == 4, "got %#lx, %lu\n", hr, cnt);
    ok(hdrs[0].ulValueLength == 24, "got key len %lu\n", hdrs[0].ulValueLength);
    memcpy(key1, hdrs[0].pcValue, 24);
    key1[24] = '\0';

    hr = WebSocketBeginClientHandshake(client, NULL, 0, NULL, 0, NULL, 0, &hdrs2, &cnt2);
    ok(hr == S_OK && cnt2 == 4, "got %#lx, %lu\n", hr, cnt2);
    ok(hdrs2[0].ulValueLength == 24, "got key len %lu\n", hdrs2[0].ulValueLength);
    ok(memcmp(key1, hdrs2[0].pcValue, 24) != 0, "expected fresh random key\n");

    /* Failed EndClientHandshake reverts to CLIENT_CREATED */
    hr = WebSocketEndClientHandshake(client, NULL, 0, NULL, NULL, NULL);
    ok(hr == E_INVALID_PROTOCOL_FORMAT, "got %#lx\n", hr);
    hr = WebSocketEndClientHandshake(client, NULL, 0, NULL, NULL, NULL);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);

    /* Fresh BeginClientHandshake -> EndClientHandshake succeeds */
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* Disallowed calls in SERVER_CREATED */
    hr = WebSocketEndServerHandshake(server);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketBeginClientHandshake(server, NULL, 0, NULL, 0, NULL, 0, &hdrs, &cnt);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, NULL, NULL);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketReceive(server, NULL, NULL);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketGetAction(server, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &buf_cnt,
                            &action, &btype, &app_ctx, &act_ctx);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    WebSocketAbortHandle(server);
    WebSocketCompleteAction(server, NULL, 0);

    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Calling Begin*Handshake in READY returns E_ILLEGAL_METHOD_CALL */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = WebSocketBeginClientHandshake(client, NULL, 0, NULL, 0, NULL, 0, &hdrs, &cnt);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);
    hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, NULL, 0, &hdrs, &cnt);
    ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);

    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);
}

static void test_handshake_rfc_vector_and_headers(void)
{
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    PWEB_SOCKET_HTTP_HEADER resp = NULL, chdrs = NULL;
    ULONG resp_cnt = 0, chdr_cnt = 0;
    HRESULT hr;

    /* RFC 6455 test vector */
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_HTTP_HEADER req[] = {
            { (PCHAR)"Host", 4, (PCHAR)"server.example.com", 18 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
            { (PCHAR)"Origin", 6, (PCHAR)"http://example.com", 18 },
            { (PCHAR)"X-Custom", 8, (PCHAR)"ignored-value", 13 },
        };

        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, ARRAY_SIZE(req), &resp, &resp_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        ok(resp_cnt == 3, "got %lu\n", resp_cnt);
        ok(resp[0].ulNameLength == 20 && !memcmp(resp[0].pcName, "Sec-WebSocket-Accept", 20), "hdr0 name\n");
        ok(resp[0].ulValueLength == 28 && !memcmp(resp[0].pcValue, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", 28),
           "unexpected accept %.*s\n", (int)resp[0].ulValueLength, resp[0].pcValue);
        ok(resp[1].ulNameLength == 10 && !memcmp(resp[1].pcName, "Connection", 10), "hdr1 name\n");
        ok(resp[1].ulValueLength == 7 && !memcmp(resp[1].pcValue, "Upgrade", 7), "hdr1 val\n");
        ok(resp[2].ulNameLength == 7 && !memcmp(resp[2].pcName, "Upgrade", 7), "hdr2 name\n");
        ok(resp[2].ulValueLength == 9 && !memcmp(resp[2].pcValue, "websocket", 9), "hdr2 val\n");
    }

    /* Case-insensitive header names, multi-token Connection, multiple Connection headers */
    {
        WEB_SOCKET_HTTP_HEADER req[] = {
            { (PCHAR)"hOsT", 4, (PCHAR)"", 0 }, /* empty Host value is accepted */
            { (PCHAR)"uPgRaDe", 7, (PCHAR)"WeBsOcKeT", 9 },
            { (PCHAR)"cOnNeCtIoN", 10, (PCHAR)"keep-alive", 10 },
            { (PCHAR)"Connection", 10, (PCHAR)"keep-alive, uPgRaDe", 19 },
            { (PCHAR)"sec-websocket-key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"SEC-WEBSOCKET-VERSION", 21, (PCHAR)"13", 2 },
        };
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, ARRAY_SIZE(req), &resp, &resp_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
    }

    /* Empty header array */
    hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, NULL, 0, &resp, &resp_cnt);
    ok(hr == E_INVALID_PROTOCOL_FORMAT, "got %#lx\n", hr);

    /* Missing each required header on server */
    {
        WEB_SOCKET_HTTP_HEADER full[] = {
            { (PCHAR)"Host", 4, (PCHAR)"localhost", 9 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
        };
        ULONG omit;
        for (omit = 0; omit < ARRAY_SIZE(full); omit++)
        {
            WEB_SOCKET_HTTP_HEADER sub[4];
            ULONG j, k = 0;
            for (j = 0; j < ARRAY_SIZE(full); j++)
                if (j != omit) sub[k++] = full[j];
            hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, sub, 4, &resp, &resp_cnt);
            ok(hr == E_INVALID_PROTOCOL_FORMAT, "omit=%lu got %#lx\n", omit, hr);
        }
    }

    /* Wrong Sec-WebSocket-Version */
    {
        WEB_SOCKET_HTTP_HEADER req[] = {
            { (PCHAR)"Host", 4, (PCHAR)"localhost", 9 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"8", 1 },
        };
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, ARRAY_SIZE(req), &resp, &resp_cnt);
        ok(hr == E_PROTOCOL_VERSION_NOT_SUPPORTED, "got %#lx\n", hr);

        req[4].pcValue = (PCHAR)"13 ";
        req[4].ulValueLength = 3;
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, ARRAY_SIZE(req), &resp, &resp_cnt);
        ok(hr == E_PROTOCOL_VERSION_NOT_SUPPORTED, "got %#lx\n", hr);
    }

    /* Duplicate non-repeatable headers, multi-token Upgrade, trailing comma Connection */
    {
        WEB_SOCKET_HTTP_HEADER dup_host[] = {
            { (PCHAR)"Host", 4, (PCHAR)"a", 1 },
            { (PCHAR)"Host", 4, (PCHAR)"b", 1 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
        };
        WEB_SOCKET_HTTP_HEADER multi_upg[] = {
            { (PCHAR)"Host", 4, (PCHAR)"a", 1 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket, h2c", 14 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
        };
        WEB_SOCKET_HTTP_HEADER trail_comma[] = {
            { (PCHAR)"Host", 4, (PCHAR)"a", 1 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade,", 8 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
        };
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, dup_host, ARRAY_SIZE(dup_host), &resp, &resp_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "dup host got %#lx\n", hr);
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, multi_upg, ARRAY_SIZE(multi_upg), &resp, &resp_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "multi upgrade got %#lx\n", hr);
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, trail_comma, ARRAY_SIZE(trail_comma), &resp, &resp_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "trailing comma got %#lx\n", hr);
    }

    /* Wrong-case Sec-WebSocket-Accept must fail (case-sensitive) */
    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_HTTP_HEADER req[5];
        WEB_SOCKET_HTTP_HEADER bad_resp[3];
        char bad_accept[29];
        ULONG i;

        hr = WebSocketBeginClientHandshake(client, NULL, 0, NULL, 0, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK && chdr_cnt == 4, "got %#lx\n", hr);
        for (i = 0; i < 4; i++)
            req[i] = chdrs[i];
        req[4].pcName = (PCHAR)"Host";
        req[4].ulNameLength = 4;
        req[4].pcValue = (PCHAR)"localhost";
        req[4].ulValueLength = 9;

        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, 5, &resp, &resp_cnt);
        ok(hr == S_OK && resp_cnt == 3, "got %#lx\n", hr);

        memcpy(bad_accept, resp[0].pcValue, 28);
        bad_accept[28] = '\0';
        for (i = 0; i < 28; i++)
        {
            if (bad_accept[i] >= 'A' && bad_accept[i] <= 'Z') { bad_accept[i] += 32; break; }
            if (bad_accept[i] >= 'a' && bad_accept[i] <= 'z') { bad_accept[i] -= 32; break; }
        }
        bad_resp[0] = resp[0];
        bad_resp[0].pcValue = bad_accept;
        bad_resp[1] = resp[1];
        bad_resp[2] = resp[2];

        hr = WebSocketEndClientHandshake(client, bad_resp, 3, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "wrong-case accept got %#lx\n", hr);
    }

    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);
}

static void test_handshake_subprotocols_and_extensions(void)
{
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    PWEB_SOCKET_HTTP_HEADER chdrs = NULL, shdrs = NULL;
    ULONG chdr_cnt = 0, shdr_cnt = 0;
    WEB_SOCKET_HTTP_HEADER req[8];
    HRESULT hr;
    ULONG i;

    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* Client duplicate subprotocol rejected */
    {
        PSTR dups[] = { (PSTR)"chat", (PSTR)"CHAT" };
        hr = WebSocketBeginClientHandshake(client, dups, 2, NULL, 0, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "dup subproto got %#lx\n", hr);
    }

    /* Client invalid token subprotocol rejected */
    {
        PSTR bad[] = { (PSTR)"bad protocol" };
        hr = WebSocketBeginClientHandshake(client, bad, 1, NULL, 0, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "bad subproto got %#lx\n", hr);
    }

    /* Client extension with comma in single string rejected */
    {
        PSTR bad_ext[] = { (PSTR)"ext1, ext2" };
        hr = WebSocketBeginClientHandshake(client, NULL, 0, bad_ext, 1, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "comma ext got %#lx\n", hr);
    }

    /* Subprotocol + extension negotiation (case-insensitive & whitespace-ignoring) */
    {
        PSTR protos[] = { (PSTR)"chat", (PSTR)"superchat" };
        PSTR exts[] = { (PSTR)"extA; p=1", (PSTR)"extB; q=\"hello world\"", (PSTR)"extC; flag" };
        PCSTR srv_exts[] = { "EXTB ; q = \"hello world\"", "extC;FLAG" };
        ULONG sel_sub = 999;
        ULONG sel_exts[4];
        ULONG sel_ext_cnt;

        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 3, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK && chdr_cnt == 6, "got %#lx, %lu\n", hr, chdr_cnt);

        for (i = 0; i < chdr_cnt; i++)
            req[i] = chdrs[i];
        req[chdr_cnt].pcName = (PCHAR)"Host";
        req[chdr_cnt].ulNameLength = 4;
        req[chdr_cnt].pcValue = (PCHAR)"localhost";
        req[chdr_cnt].ulValueLength = 9;

        /* Server selecting unoffered subprotocol -> E_SUBPROTOCOL_NOT_SUPPORTED */
        hr = WebSocketBeginServerHandshake(server, "other", NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == E_SUBPROTOCOL_NOT_SUPPORTED, "got %#lx\n", hr);

        /* Server requiring unoffered extension -> E_PROTOCOL_EXTENSIONS_NOT_SUPPORTED */
        {
            PCSTR bad_srv_exts[] = { "extZ" };
            hr = WebSocketBeginServerHandshake(server, NULL, bad_srv_exts, 1, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
            ok(hr == E_PROTOCOL_EXTENSIONS_NOT_SUPPORTED, "got %#lx\n", hr);
        }

        /* Server passing non-NULL pszExtensions with count == 0 -> E_FAIL */
        hr = WebSocketBeginServerHandshake(server, NULL, srv_exts, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == E_FAIL, "got %#lx\n", hr);

        /* Valid server negotiation */
        hr = WebSocketBeginServerHandshake(server, "SUPERCHAT", srv_exts, 2, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK && shdr_cnt == 5, "got %#lx, %lu\n", hr, shdr_cnt);

        /* Client pulSelectedExtensions == NULL && *count == 1 -> E_INVALIDARG (and reverts state!) */
        sel_ext_cnt = 1;
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, NULL, &sel_ext_cnt, &sel_sub);
        ok(hr == E_INVALIDARG, "got %#lx\n", hr);
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, NULL, NULL, NULL);
        ok(hr == E_ILLEGAL_METHOD_CALL, "state did not revert: %#lx\n", hr);

        /* Re-run handshake and test ERROR_MORE_DATA + state reversion */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 3, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, "SUPERCHAT", srv_exts, 2, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);

        sel_ext_cnt = 1;
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, sel_exts, &sel_ext_cnt, &sel_sub);
        ok(hr == HRESULT_FROM_WIN32(ERROR_MORE_DATA), "got %#lx\n", hr);
        ok(sel_ext_cnt == 1, "count modified on ERROR_MORE_DATA: %lu\n", sel_ext_cnt);

        /* Must have reverted to CLIENT_CREATED */
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, sel_exts, &sel_ext_cnt, &sel_sub);
        ok(hr == E_ILLEGAL_METHOD_CALL, "got %#lx\n", hr);

        /* Re-run handshake and succeed */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 3, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, "SUPERCHAT", srv_exts, 2, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);

        sel_ext_cnt = 4;
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, sel_exts, &sel_ext_cnt, &sel_sub);
        ok(hr == S_OK, "got %#lx\n", hr);
        ok(sel_sub == 1, "got subproto index %lu\n", sel_sub);
        ok(sel_ext_cnt == 2, "got ext count %lu\n", sel_ext_cnt);
        ok(sel_exts[0] == 1 && sel_exts[1] == 2, "got exts %lu, %lu\n", sel_exts[0], sel_exts[1]);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Server omitting Sec-WebSocket-Protocol when client offered one -> 0xFFFFFFFF */
    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        PSTR protos[] = { (PSTR)"chat" };
        ULONG sel_sub = 0;

        hr = WebSocketBeginClientHandshake(client, protos, 1, NULL, 0, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        req[chdr_cnt].pcName = (PCHAR)"Host";
        req[chdr_cnt].ulNameLength = 4;
        req[chdr_cnt].pcValue = (PCHAR)"localhost";
        req[chdr_cnt].ulValueLength = 9;

        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, NULL, NULL, &sel_sub);
        ok(hr == S_OK, "got %#lx\n", hr);
        ok(sel_sub == 0xffffffffu, "got %#lx\n", sel_sub);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Duplicate matching subprotocol in client request -> E_INVALID_PROTOCOL_FORMAT */
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_HTTP_HEADER dup_proto_req[] = {
            { (PCHAR)"Host", 4, (PCHAR)"localhost", 9 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
            { (PCHAR)"Sec-WebSocket-Protocol", 22, (PCHAR)"chat, chat", 10 },
        };
        hr = WebSocketBeginServerHandshake(server, "chat", NULL, 0, dup_proto_req,
                                           ARRAY_SIZE(dup_proto_req), &shdrs, &shdr_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "dup matched subproto got %#lx\n", hr);
    }
    WebSocketDeleteHandle(server);

    /* Server response with unoffered subprotocol, two subprotocols, duplicate subprotocol headers,
     * unoffered extension, and multiple Sec-WebSocket-Extensions headers */
    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        PSTR protos[] = { (PSTR)"chat", (PSTR)"superchat" };
        PSTR exts[] = { (PSTR)"extA", (PSTR)"extB" };
        WEB_SOCKET_HTTP_HEADER bad_resp[6];
        ULONG sel_exts[4], sel_ext_cnt = 4;

        /* Unoffered subprotocol */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        req[chdr_cnt].pcName = (PCHAR)"Host"; req[chdr_cnt].ulNameLength = 4;
        req[chdr_cnt].pcValue = (PCHAR)"localhost"; req[chdr_cnt].ulValueLength = 9;
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < 3; i++) bad_resp[i] = shdrs[i];
        bad_resp[3].pcName = (PCHAR)"Sec-WebSocket-Protocol"; bad_resp[3].ulNameLength = 22;
        bad_resp[3].pcValue = (PCHAR)"other"; bad_resp[3].ulValueLength = 5;
        hr = WebSocketEndClientHandshake(client, bad_resp, 4, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "unoffered subproto got %#lx\n", hr);

        /* Two subprotocols in one header */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        for (i = 0; i < 3; i++) bad_resp[i] = shdrs[i];
        bad_resp[3].pcValue = (PCHAR)"chat, superchat"; bad_resp[3].ulValueLength = 15;
        hr = WebSocketEndClientHandshake(client, bad_resp, 4, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "two subprotos got %#lx\n", hr);

        /* Two Sec-WebSocket-Protocol headers */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        for (i = 0; i < 3; i++) bad_resp[i] = shdrs[i];
        bad_resp[3].pcValue = (PCHAR)"chat"; bad_resp[3].ulValueLength = 4;
        bad_resp[4] = bad_resp[3];
        hr = WebSocketEndClientHandshake(client, bad_resp, 5, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "two subproto hdrs got %#lx\n", hr);

        /* Unoffered extension */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        for (i = 0; i < 3; i++) bad_resp[i] = shdrs[i];
        bad_resp[3].pcName = (PCHAR)"Sec-WebSocket-Extensions"; bad_resp[3].ulNameLength = 24;
        bad_resp[3].pcValue = (PCHAR)"extZ"; bad_resp[3].ulValueLength = 4;
        hr = WebSocketEndClientHandshake(client, bad_resp, 4, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "unoffered ext got %#lx\n", hr);

        /* Multiple Sec-WebSocket-Extensions headers accepted */
        hr = WebSocketBeginClientHandshake(client, protos, 2, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        for (i = 0; i < 3; i++) bad_resp[i] = shdrs[i];
        bad_resp[3].pcName = (PCHAR)"Sec-WebSocket-Extensions"; bad_resp[3].ulNameLength = 24;
        bad_resp[3].pcValue = (PCHAR)"extB"; bad_resp[3].ulValueLength = 4;
        bad_resp[4].pcName = (PCHAR)"Sec-WebSocket-Extensions"; bad_resp[4].ulNameLength = 24;
        bad_resp[4].pcValue = (PCHAR)"extA"; bad_resp[4].ulValueLength = 4;
        sel_ext_cnt = 4;
        hr = WebSocketEndClientHandshake(client, bad_resp, 5, sel_exts, &sel_ext_cnt, NULL);
        ok(hr == S_OK && sel_ext_cnt == 2 && sel_exts[0] == 1 && sel_exts[1] == 0,
           "multi ext hdrs got %#lx, cnt=%lu\n", hr, sel_ext_cnt);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Reserved initial headers, non-NULL zero-count arrays, untouched subprotocol out-param,
     * pulSelectedExtensions==NULL with *count==0, duplicate matched extensions,
     * escaped-quote extension matching, multi-header subprotocol, and server error precedence */
    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_HTTP_HEADER init_hdr = { (PCHAR)"X-Init", 6, (PCHAR)"1", 1 };
        PSTR dummy_arr[] = { (PSTR)"unused" };
        ULONG untouched_sub = 0x12345678u;

        hr = WebSocketBeginClientHandshake(client, dummy_arr, 0, dummy_arr, 0, &init_hdr, 1, &chdrs, &chdr_cnt);
        ok(hr == S_OK && chdr_cnt == 4, "zero-count + init_hdr got %#lx, %lu\n", hr, chdr_cnt);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        req[chdr_cnt].pcName = (PCHAR)"Host"; req[chdr_cnt].ulNameLength = 4;
        req[chdr_cnt].pcValue = (PCHAR)"localhost"; req[chdr_cnt].ulValueLength = 9;
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, NULL, NULL, &untouched_sub);
        ok(hr == S_OK && untouched_sub == 0x12345678u, "subproto modified: %#lx\n", untouched_sub);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    hr = WebSocketCreateClientHandle(NULL, 0, &client);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        PSTR exts[] = { (PSTR)"extA; q=\"a \\\"b\\\"\"", (PSTR)"extB; a=1; flag" };
        PCSTR srv_exts[] = { "EXTA;Q=\"A \\\"B\\\"\"", "extB ; a = 1 ; FLAG" };
        WEB_SOCKET_HTTP_HEADER dup_ext_resp[5];
        ULONG zero_cnt = 0;
        ULONG sel_exts[4], sel_ext_cnt = 4;

        /* pulSelectedExtensions == NULL && *count == 0 succeeds even with matched extensions */
        hr = WebSocketBeginClientHandshake(client, NULL, 0, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        req[chdr_cnt].pcName = (PCHAR)"Host"; req[chdr_cnt].ulNameLength = 4;
        req[chdr_cnt].pcValue = (PCHAR)"localhost"; req[chdr_cnt].ulValueLength = 9;
        hr = WebSocketBeginServerHandshake(server, NULL, srv_exts, 2, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "escaped-quote + valueless trailing param got %#lx\n", hr);
        hr = WebSocketEndClientHandshake(client, shdrs, shdr_cnt, NULL, &zero_cnt, NULL);
        ok(hr == S_OK && zero_cnt == 0, "NULL+0 ext got %#lx, %lu\n", hr, zero_cnt);
        WebSocketDeleteHandle(client);

        /* Duplicate matched extensions in response -> {0, 1, 0} */
        hr = WebSocketCreateClientHandle(NULL, 0, &client);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketBeginClientHandshake(client, NULL, 0, exts, 2, NULL, 0, &chdrs, &chdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < chdr_cnt; i++) req[i] = chdrs[i];
        hr = WebSocketBeginServerHandshake(server, NULL, NULL, 0, req, chdr_cnt + 1, &shdrs, &shdr_cnt);
        ok(hr == S_OK, "got %#lx\n", hr);
        for (i = 0; i < 3; i++) dup_ext_resp[i] = shdrs[i];
        dup_ext_resp[3].pcName = (PCHAR)"Sec-WebSocket-Extensions"; dup_ext_resp[3].ulNameLength = 24;
        dup_ext_resp[3].pcValue = (PCHAR)"extA; q=\"a \\\"b\\\"\", extB; a=1; flag, extA; q=\"a \\\"b\\\"\"";
        dup_ext_resp[3].ulValueLength = strlen(dup_ext_resp[3].pcValue);
        hr = WebSocketEndClientHandshake(client, dup_ext_resp, 4, sel_exts, &sel_ext_cnt, NULL);
        ok(hr == S_OK && sel_ext_cnt == 3 && sel_exts[0] == 0 && sel_exts[1] == 1 && sel_exts[2] == 0,
           "dup matched ext got %#lx, cnt=%lu\n", hr, sel_ext_cnt);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Server multi-header Sec-WebSocket-Protocol & post-scan precedence */
    hr = WebSocketCreateServerHandle(NULL, 0, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        PCSTR req_ext[] = { "missing-ext" };
        WEB_SOCKET_HTTP_HEADER req_multi[] = {
            { (PCHAR)"Host", 4, (PCHAR)"localhost", 9 },
            { (PCHAR)"Upgrade", 7, (PCHAR)"websocket", 9 },
            { (PCHAR)"Connection", 10, (PCHAR)"Upgrade", 7 },
            { (PCHAR)"Sec-WebSocket-Key", 17, (PCHAR)"dGhlIHNhbXBsZSBub25jZQ==", 24 },
            { (PCHAR)"Sec-WebSocket-Version", 21, (PCHAR)"13", 2 },
            { (PCHAR)"Sec-WebSocket-Protocol", 22, (PCHAR)"foo", 3 },
            { (PCHAR)"Sec-WebSocket-Protocol", 22, (PCHAR)"chat", 4 },
        };
        hr = WebSocketBeginServerHandshake(server, "chat", NULL, 0, req_multi, ARRAY_SIZE(req_multi),
                                           &shdrs, &shdr_cnt);
        ok(hr == S_OK, "multi-header subproto got %#lx\n", hr);

        /* Duplicate match across two Sec-WebSocket-Protocol headers -> E_INVALID_PROTOCOL_FORMAT */
        req_multi[5].pcValue = (PCHAR)"CHAT"; req_multi[5].ulValueLength = 4;
        hr = WebSocketBeginServerHandshake(server, "chat", NULL, 0, req_multi, ARRAY_SIZE(req_multi),
                                           &shdrs, &shdr_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "cross-header dup subproto got %#lx\n", hr);

        /* Precedence: subprotocol error before extension error */
        req_multi[5].pcValue = (PCHAR)"foo"; req_multi[5].ulValueLength = 3;
        hr = WebSocketBeginServerHandshake(server, "missing-proto", req_ext, 1, req_multi,
                                           ARRAY_SIZE(req_multi), &shdrs, &shdr_cnt);
        ok(hr == E_SUBPROTOCOL_NOT_SUPPORTED, "precedence proto>ext got %#lx\n", hr);

        /* Precedence: Connection error before subprotocol error */
        req_multi[2].pcValue = (PCHAR)"keep-alive"; req_multi[2].ulValueLength = 10;
        hr = WebSocketBeginServerHandshake(server, "missing-proto", req_ext, 1, req_multi,
                                           ARRAY_SIZE(req_multi), &shdrs, &shdr_cnt);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "precedence conn>proto got %#lx\n", hr);
    }
    WebSocketDeleteHandle(server);
}

static void test_loopback_framing_and_masking(void)
{
    static const ULONG test_sizes[] = { 0, 1, 125, 126, 127, 10000, 65535, 65536 };
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    ULONG idx, i;
    HRESULT hr;

    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);

    for (idx = 0; idx < ARRAY_SIZE(test_sizes); idx++)
    {
        ULONG sz = test_sizes[idx];
        BYTE *payload = sz ? malloc(sz) : NULL;
        struct wire_buf wire, received;
        WEB_SOCKET_BUFFER sb;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        ULONG send_actions = 0, max_bufs_seen = 0;

        for (i = 0; i < sz; i++)
            payload[i] = (BYTE)('A' + (i % 26));

        /* Client -> Server (UTF-8, masked) */
        wire_init(&wire);
        wire_init(&received);
        sb.Data.pbBuffer = payload;
        sb.Data.ulBufferLength = sz;
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, sz ? &sb : NULL, (PVOID)0x10);
        ok(hr == S_OK, "size %lu send got %#lx\n", sz, hr);
        hr = pump_send_to_wire(client, &wire, 2, (PVOID)0x10, &send_actions, &max_bufs_seen);
        ok(hr == S_OK, "size %lu pump got %#lx\n", sz, hr);
        ok(wire.len >= 6 && (wire.data[1] & 0x80) != 0, "size %lu expected MASK=1\n", sz);
        ok(max_bufs_seen == 1, "size %lu masked client expected 1 buffer, got %lu\n", sz, max_bufs_seen);
        if (sz > 4096)
            ok(send_actions > 1, "size %lu expected multi-chunk masked send, got %lu\n", sz, send_actions);

        hr = pump_recv_from_wire(server, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK, "size %lu recv got %#lx\n", sz, hr);
        ok(rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, "size %lu btype %#x\n", sz, rbtype);
        ok(received.len == sz && (sz == 0 || !memcmp(received.data, payload, sz)),
           "size %lu payload mismatch (got %lu)\n", sz, received.len);
        wire_free(&wire);
        wire_free(&received);

        /* Server -> Client (Binary, unmasked, 2-buffer scatter-gather when sz > 0) */
        wire_init(&wire);
        wire_init(&received);
        hr = WebSocketSend(server, WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, sz ? &sb : NULL, (PVOID)0x20);
        ok(hr == S_OK, "size %lu srv send got %#lx\n", sz, hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)0x20, &send_actions, &max_bufs_seen);
        ok(hr == S_OK, "size %lu srv pump got %#lx\n", sz, hr);
        ok((wire.data[1] & 0x80) == 0, "size %lu expected MASK=0\n", sz);
        if (sz > 0)
            ok(max_bufs_seen == 2 && send_actions == 1, "size %lu expected 2-buf scatter-gather (%lu, %lu)\n",
               sz, max_bufs_seen, send_actions);

        hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK, "size %lu cli recv got %#lx\n", sz, hr);
        ok(rbtype == WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, "size %lu btype %#x\n", sz, rbtype);
        ok(received.len == sz && (sz == 0 || !memcmp(received.data, payload, sz)),
           "size %lu binary mismatch\n", sz);
        wire_free(&wire);
        wire_free(&received);

        free(payload);
    }

    /* Server 1-buffer fallback (*pulDataBufferCount == 1 -> header then payload) */
    {
        struct wire_buf wire, received;
        BYTE msg[] = "single-buf-fallback";
        WEB_SOCKET_BUFFER sb = { .Data = { msg, sizeof(msg) - 1 } };
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        ULONG send_actions = 0, max_seen = 0;

        wire_init(&wire);
        wire_init(&received);
        hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0x30);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &wire, 1, (PVOID)0x30, &send_actions, &max_seen);
        ok(hr == S_OK && send_actions == 2 && max_seen == 1, "got %#lx, %lu, %lu\n", hr, send_actions, max_seen);
        hr = pump_recv_from_wire(client, wire.data, wire.len, 1, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, "got %#lx, %#x\n", hr, rbtype);
        ok(received.len == sizeof(msg) - 1 && !memcmp(received.data, msg, received.len), "trickle mismatch\n");
        wire_free(&wire);
        wire_free(&received);
    }

    /* Caller-buffer receive: ulBufferLength < 256 rejected; 256 accepted; splits large frame */
    {
        BYTE user_mem[256];
        WEB_SOCKET_BUFFER bad_rb = { .Data = { user_mem, 255 } };
        WEB_SOCKET_BUFFER good_rb = { .Data = { user_mem, 256 } };
        BYTE big[600];
        WEB_SOCKET_BUFFER sb = { .Data = { big, sizeof(big) } };
        struct wire_buf wire, received;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        ULONG frags = 0;

        hr = WebSocketReceive(client, &bad_rb, NULL);
        ok(hr == E_INVALIDARG, "got %#lx\n", hr);

        memset(big, 'Z', sizeof(big));
        wire_init(&wire);
        wire_init(&received);
        hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0x40);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)0x40, NULL, NULL);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_recv_from_wire(client, wire.data, wire.len, 0, &good_rb, &received, &rbtype, NULL, &frags, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, "got %#lx, %#x\n", hr, rbtype);
        ok(frags == 3, "expected 3 chunks for 600/256, got %lu\n", frags);
        ok(received.len == sizeof(big) && !memcmp(received.data, big, sizeof(big)), "big mismatch\n");
        wire_free(&wire);
        wire_free(&received);
    }

    /* Server rejects unmasked frame from client by default */
    {
        BYTE unmasked_frame[] = { 0x81, 0x02, 'h', 'i' };
        hr = pump_recv_from_wire(server, unmasked_frame, sizeof(unmasked_frame), 0,
                                 NULL, NULL, NULL, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "unmasked on server got %#lx\n", hr);
    }

    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* DISABLE_MASKING tests on both client and server */
    {
        BOOL disable = TRUE;
        WEB_SOCKET_PROPERTY prop = { WEB_SOCKET_DISABLE_MASKING_PROPERTY_TYPE, &disable, sizeof(disable) };
        struct wire_buf wire, received;
        BYTE msg[] = "disable-masking-payload";
        WEB_SOCKET_BUFFER sb = { .Data = { msg, sizeof(msg) - 1 } };
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        ULONG send_actions = 0, max_seen = 0;

        hr = create_connected_pair(&prop, 1, &prop, 1, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);

        /* Client with DISABLE_MASKING still writes MASK=1 + 00 00 00 00 and uses 2-buffer scatter-gather */
        wire_init(&wire);
        wire_init(&received);
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0x50);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(client, &wire, 2, (PVOID)0x50, &send_actions, &max_seen);
        ok(hr == S_OK && send_actions == 1 && max_seen == 2, "got %#lx, %lu, %lu\n", hr, send_actions, max_seen);
        ok((wire.data[1] & 0x80) != 0, "expected MASK=1 even with DISABLE_MASKING\n");
        ok(wire.data[2] == 0 && wire.data[3] == 0 && wire.data[4] == 0 && wire.data[5] == 0,
           "expected zero mask key\n");
        ok(!memcmp(wire.data + 6, msg, sizeof(msg) - 1), "payload should be unXORed\n");

        /* Server with DISABLE_MASKING accepts masked AND unmasked frames */
        hr = pump_recv_from_wire(server, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && received.len == sizeof(msg) - 1 && !memcmp(received.data, msg, received.len),
           "got %#lx\n", hr);
        wire_free(&wire);
        wire_free(&received);

        {
            BYTE unmasked[] = { 0x81, 0x05, 'h', 'e', 'l', 'l', 'o' };
            wire_init(&received);
            hr = pump_recv_from_wire(server, unmasked, sizeof(unmasked), 0, NULL, &received, &rbtype, NULL, NULL, NULL);
            ok(hr == S_OK && received.len == 5 && !memcmp(received.data, "hello", 5), "got %#lx\n", hr);
            wire_free(&received);
        }

        /* Client STILL rejects masked server frame even with DISABLE_MASKING */
        {
            BYTE masked_from_srv[] = { 0x81, 0x82, 0x00, 0x00, 0x00, 0x00, 'h', 'i' };
            hr = pump_recv_from_wire(client, masked_from_srv, sizeof(masked_from_srv), 0,
                                     NULL, NULL, NULL, NULL, NULL, NULL);
            ok(hr == E_INVALID_PROTOCOL_FORMAT, "masked on client got %#lx\n", hr);
        }

        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }

    /* Minimum 16-byte send buffer on masked client with 126-byte payload + 1-byte trickle recv */
    {
        ULONG sbs = 16;
        WEB_SOCKET_PROPERTY prop = { WEB_SOCKET_SEND_BUFFER_SIZE_PROPERTY_TYPE, &sbs, sizeof(sbs) };
        BYTE payload[200];
        WEB_SOCKET_BUFFER sb = { .Data = { payload, sizeof(payload) } };
        struct wire_buf wire, received;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        ULONG send_actions = 0;

        for (i = 0; i < sizeof(payload); i++)
            payload[i] = (BYTE)i;

        hr = create_connected_pair(&prop, 1, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        wire_init(&wire);
        wire_init(&received);
        hr = WebSocketSend(client, WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0x60);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(client, &wire, 2, (PVOID)0x60, &send_actions, NULL);
        ok(hr == S_OK && send_actions > 10, "got %#lx, %lu\n", hr, send_actions);
        hr = pump_recv_from_wire(server, wire.data, wire.len, 1, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, "got %#lx, %#x\n", hr, rbtype);
        ok(received.len == sizeof(payload) && !memcmp(received.data, payload, sizeof(payload)), "mismatch\n");
        wire_free(&wire);
        wire_free(&received);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }

    /* Over-reported ulBytesTransferred poisons receive parser */
    {
        WEB_SOCKET_BUFFER bufs[2];
        ULONG count = 2;
        WEB_SOCKET_ACTION action;
        WEB_SOCKET_BUFFER_TYPE btype;
        PVOID app_ctx, act_ctx;

        hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketReceive(client, NULL, (PVOID)0x77);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
        WebSocketCompleteAction(client, act_ctx, bufs[0].Data.ulBufferLength + 1);

        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "over-reported bytes got %#lx\n", hr);
        ok(action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION && act_ctx == NULL, "got %u, %p\n", action, act_ctx);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }
}

static void test_fragmentation_and_interleaving(void)
{
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    struct wire_buf wire, received, pong_wire;
    WEB_SOCKET_BUFFER sb;
    WEB_SOCKET_BUFFER_TYPE rbtype = 0;
    HRESULT hr;

    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* 3-fragment UTF-8 with 4-byte emoji U+1F600 (F0 9F 98 80) split across fragments 1 and 2,
     * plus an interleaved Ping frame between fragment 1 and fragment 2! */
    {
        BYTE frag1[] = { 'H', 'i', ' ', 0xf0, 0x9f };
        BYTE frag2[] = { 0x98, 0x80, '!' };
        BYTE frag3[] = { ' ', 'O', 'K' };
        BYTE expected[] = { 'H', 'i', ' ', 0xf0, 0x9f, 0x98, 0x80, '!', ' ', 'O', 'K' };
        struct wire_buf f1, f2, f3, ping_f;

        wire_init(&f1); wire_init(&f2); wire_init(&f3); wire_init(&ping_f);
        wire_init(&wire); wire_init(&received); wire_init(&pong_wire);

        sb.Data.pbBuffer = frag1; sb.Data.ulBufferLength = sizeof(frag1);
        hr = WebSocketSend(server, WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE, &sb, (PVOID)1);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &f1, 2, (PVOID)1, NULL, NULL);
        ok(hr == S_OK && f1.data[0] == 0x01, "frag1 byte0=%#x\n", f1.data[0]);

        /* Mixing BINARY while UTF8_FRAGMENT is open must fail */
        hr = WebSocketSend(server, WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, &sb, (PVOID)99);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "mixed binary msg got %#lx\n", hr);
        hr = WebSocketSend(server, WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE, &sb, (PVOID)99);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "mixed binary frag got %#lx\n", hr);

        /* Interleaved Ping is allowed mid-fragment! */
        hr = WebSocketSend(server, WEB_SOCKET_PING_PONG_BUFFER_TYPE, NULL, (PVOID)2);
        ok(hr == S_OK, "ping mid-frag got %#lx\n", hr);
        hr = pump_send_to_wire(server, &ping_f, 2, (PVOID)2, NULL, NULL);
        ok(hr == S_OK && ping_f.data[0] == 0x89, "ping byte0=%#x\n", ping_f.data[0]);

        sb.Data.pbBuffer = frag2; sb.Data.ulBufferLength = sizeof(frag2);
        hr = WebSocketSend(server, WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE, &sb, (PVOID)3);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &f2, 2, (PVOID)3, NULL, NULL);
        ok(hr == S_OK && f2.data[0] == 0x00, "frag2 byte0=%#x\n", f2.data[0]);

        sb.Data.pbBuffer = frag3; sb.Data.ulBufferLength = sizeof(frag3);
        hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)4);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &f3, 2, (PVOID)4, NULL, NULL);
        ok(hr == S_OK && f3.data[0] == 0x80, "frag3 byte0=%#x\n", f3.data[0]);

        wire_append(&wire, f1.data, f1.len);
        wire_append(&wire, ping_f.data, ping_f.len);
        wire_append(&wire, f2.data, f2.len);
        wire_append(&wire, f3.data, f3.len);

        hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, &pong_wire);
        ok(hr == S_OK, "got %#lx\n", hr);
        ok(rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, "got %#x\n", rbtype);
        ok(received.len == sizeof(expected) && !memcmp(received.data, expected, sizeof(expected)),
           "reconstructed UTF-8 mismatch\n");
        /* Client must have emitted auto-PONG with masked "ping" */
        ok(pong_wire.len == 10 && pong_wire.data[0] == 0x8a && pong_wire.data[1] == 0x84,
           "auto-PONG header mismatch (len=%lu, b0=%#x, b1=%#x)\n",
           pong_wire.len, pong_wire.len ? pong_wire.data[0] : 0, pong_wire.len > 1 ? pong_wire.data[1] : 0);

        /* Feed client's auto-PONG back to server -> server completes receive with PING_PONG_BUFFER_TYPE */
        hr = pump_recv_from_wire(server, pong_wire.data, pong_wire.len, 0, NULL, NULL, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_PING_PONG_BUFFER_TYPE, "keepalive pong got %#lx, %#x\n", hr, rbtype);

        wire_free(&f1); wire_free(&f2); wire_free(&f3); wire_free(&ping_f);
        wire_free(&wire); wire_free(&received); wire_free(&pong_wire);
    }

    /* 0-byte UTF8_FRAGMENT + 0-byte UTF8_MESSAGE -> single 0-byte UTF8_MESSAGE */
    {
        ULONG frags = 0;
        wire_init(&wire);
        wire_init(&received);

        hr = WebSocketSend(server, WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE, NULL, (PVOID)10);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)10, NULL, NULL);
        ok(hr == S_OK, "got %#lx\n", hr);

        hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, NULL, (PVOID)11);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)11, NULL, NULL);
        ok(hr == S_OK, "got %#lx\n", hr);

        hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, &frags, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE && received.len == 0 && frags == 1,
           "got %#lx, %#x, len=%lu, frags=%lu\n", hr, rbtype, received.len, frags);

        wire_free(&wire);
        wire_free(&received);
    }

    /* Mixing UTF8 while BINARY_FRAGMENT is open must fail */
    {
        BYTE b = 1;
        WEB_SOCKET_BUFFER s = { .Data = { &b, 1 } };
        hr = WebSocketSend(client, WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE, &s, (PVOID)1);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &s, (PVOID)2);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "got %#lx\n", hr);
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE, &s, (PVOID)3);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "got %#lx\n", hr);
    }

    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);
}

static void test_utf8_validation(void)
{
    static const struct
    {
        const BYTE bytes[8];
        ULONG len;
        const char *desc;
    } invalid_cases[] = {
        { { 0x80 }, 1, "stray continuation" },
        { { 0xc0, 0xaf }, 2, "overlong 2-byte" },
        { { 0xc1, 0xbf }, 2, "overlong 0xc1" },
        { { 0xe0, 0x80, 0xaf }, 3, "overlong 3-byte" },
        { { 0xf0, 0x80, 0x80, 0xaf }, 4, "overlong 4-byte" },
        { { 0xed, 0xa0, 0x80 }, 3, "surrogate U+D800" },
        { { 0xed, 0xbf, 0xbf }, 3, "surrogate U+DFFF" },
        { { 0xf4, 0x90, 0x80, 0x80 }, 4, "out-of-range U+110000" },
        { { 0xf8, 0x88, 0x80, 0x80, 0x80 }, 5, "5-byte lead 0xf8" },
        { { 0xff }, 1, "0xff" },
        { { 0xe2, 0x82 }, 2, "truncated 3-byte at FIN=1" },
    };
    static const BYTE valid_boundaries[] = {
        0x00,                         /* U+0000 */
        0x7f,                         /* U+007F */
        0xc2, 0x80,                   /* U+0080 */
        0xdf, 0xbf,                   /* U+07FF */
        0xe0, 0xa0, 0x80,             /* U+0800 */
        0xed, 0x9f, 0xbf,             /* U+D7FF */
        0xee, 0x80, 0x80,             /* U+E000 */
        0xef, 0xbf, 0xbf,             /* U+FFFF */
        0xf0, 0x90, 0x80, 0x80,       /* U+10000 */
        0xf4, 0x8f, 0xbf, 0xbf,       /* U+10FFFF */
    };
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    ULONG i;
    HRESULT hr;

    /* Valid boundary UTF-8 passes */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        BYTE frame[2 + sizeof(valid_boundaries)];
        struct wire_buf received;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;

        frame[0] = 0x81;
        frame[1] = sizeof(valid_boundaries);
        memcpy(frame + 2, valid_boundaries, sizeof(valid_boundaries));
        wire_init(&received);
        hr = pump_recv_from_wire(client, frame, sizeof(frame), 1, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, "valid UTF-8 got %#lx\n", hr);
        ok(received.len == sizeof(valid_boundaries) && !memcmp(received.data, valid_boundaries, received.len),
           "valid UTF-8 mismatch\n");
        wire_free(&received);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* All invalid UTF-8 cases rejected with default settings, accepted with DISABLE_UTF8_VERIFICATION */
    for (i = 0; i < ARRAY_SIZE(invalid_cases); i++)
    {
        BYTE frame[16];
        BOOL disable_utf8 = TRUE;
        WEB_SOCKET_PROPERTY prop = { WEB_SOCKET_DISABLE_UTF8_VERIFICATION_PROPERTY_TYPE,
                                     &disable_utf8, sizeof(disable_utf8) };
        struct wire_buf received;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;

        frame[0] = 0x81;
        frame[1] = (BYTE)invalid_cases[i].len;
        memcpy(frame + 2, invalid_cases[i].bytes, invalid_cases[i].len);

        hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_recv_from_wire(client, frame, 2 + invalid_cases[i].len, 0, NULL, NULL, NULL, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "%s: got %#lx\n", invalid_cases[i].desc, hr);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);

        hr = create_connected_pair(&prop, 1, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        wire_init(&received);
        hr = pump_recv_from_wire(client, frame, 2 + invalid_cases[i].len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE && received.len == invalid_cases[i].len,
           "%s with DISABLE_UTF8: got %#lx\n", invalid_cases[i].desc, hr);
        wire_free(&received);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }

    /* Invalid UTF-8 in Close reason */
    {
        BYTE bad_close[] = { 0x88, 0x04, 0x03, 0xe8, 0xed, 0xa0 };
        BOOL disable_utf8 = TRUE;
        WEB_SOCKET_PROPERTY prop = { WEB_SOCKET_DISABLE_UTF8_VERIFICATION_PROPERTY_TYPE,
                                     &disable_utf8, sizeof(disable_utf8) };
        USHORT status = 0;

        hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_recv_from_wire(client, bad_close, sizeof(bad_close), 0, NULL, NULL, NULL, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "invalid UTF-8 close reason got %#lx\n", hr);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);

        hr = create_connected_pair(&prop, 1, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_recv_from_wire(client, bad_close, sizeof(bad_close), 0, NULL, NULL, NULL, &status, NULL, NULL);
        ok(hr == S_OK && status == 1000, "DISABLE_UTF8 close got %#lx, %u\n", hr, status);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }
}

static void test_control_frames(void)
{
    static const USHORT valid_send_statuses[] = {
        1000, 1001, 1002, 1003, 1005, 1007, 1008, 1009, 1010, 1011, 3000, 4999, 65535
    };
    static const USHORT invalid_send_statuses[] = {
        0, 999, 1004, 1006, 1012, 1015, 2999
    };
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    ULONG i;
    HRESULT hr;

    /* Valid send close status matrix */
    for (i = 0; i < ARRAY_SIZE(valid_send_statuses); i++)
    {
        WEB_SOCKET_BUFFER cb;
        struct wire_buf wire, received;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;
        USHORT rstatus = 0;

        hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);

        memset(&cb, 0, sizeof(cb));
        cb.CloseStatus.usStatus = valid_send_statuses[i];
        wire_init(&wire);
        wire_init(&received);

        hr = WebSocketSend(server, WEB_SOCKET_CLOSE_BUFFER_TYPE, &cb, (PVOID)1);
        ok(hr == S_OK, "status %u send got %#lx\n", valid_send_statuses[i], hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)1, NULL, NULL);
        ok(hr == S_OK, "status %u pump got %#lx\n", valid_send_statuses[i], hr);

        if (valid_send_statuses[i] == 1005)
            ok(wire.len == 2 && wire.data[0] == 0x88 && wire.data[1] == 0x00,
               "status 1005 expected 0-byte close frame, got len=%lu\n", wire.len);

        hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, &rstatus, NULL, NULL);
        ok(hr == S_OK && rbtype == WEB_SOCKET_CLOSE_BUFFER_TYPE && rstatus == valid_send_statuses[i],
           "status %u recv got %#lx, btype=%#x, rstatus=%u\n",
           valid_send_statuses[i], hr, rbtype, rstatus);

        /* Sending data or second Close after Close queued -> E_INVALID_PROTOCOL_FORMAT */
        hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "data after close send got %#lx\n", hr);
        hr = WebSocketSend(server, WEB_SOCKET_CLOSE_BUFFER_TYPE, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "2nd close send got %#lx\n", hr);

        /* Receiving data or second Close after Close received -> E_INVALID_PROTOCOL_OPERATION */
        {
            BYTE data_after[] = { 0x81, 0x01, 'a' };
            hr = pump_recv_from_wire(client, data_after, sizeof(data_after), 0, NULL, NULL, NULL, NULL, NULL, NULL);
            ok(hr == E_INVALID_PROTOCOL_OPERATION, "data after close recv got %#lx\n", hr);
        }

        wire_free(&wire);
        wire_free(&received);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }

    /* Second Close received -> E_INVALID_PROTOCOL_OPERATION */
    {
        BYTE two_closes[] = { 0x88, 0x00, 0x88, 0x00 };
        USHORT rstatus = 0;

        hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_recv_from_wire(client, two_closes, 2, 0, NULL, NULL, NULL, &rstatus, NULL, NULL);
        ok(hr == S_OK && rstatus == 1005, "1st close got %#lx, %u\n", hr, rstatus);
        hr = pump_recv_from_wire(client, two_closes + 2, 2, 0, NULL, NULL, NULL, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_OPERATION, "2nd close got %#lx\n", hr);
        WebSocketDeleteHandle(client);
        WebSocketDeleteHandle(server);
    }

    /* Invalid send statuses, status 1005 with reason, 123 vs 124 reason length, 1-byte close, 1005 on wire */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        BYTE reason[124];
        WEB_SOCKET_BUFFER cb;

        memset(reason, 'r', sizeof(reason));
        for (i = 0; i < ARRAY_SIZE(invalid_send_statuses); i++)
        {
            memset(&cb, 0, sizeof(cb));
            cb.CloseStatus.usStatus = invalid_send_statuses[i];
            hr = WebSocketSend(client, WEB_SOCKET_CLOSE_BUFFER_TYPE, &cb, NULL);
            ok(hr == E_INVALID_PROTOCOL_FORMAT, "invalid status %u got %#lx\n", invalid_send_statuses[i], hr);
        }

        cb.CloseStatus.usStatus = WEB_SOCKET_EMPTY_CLOSE_STATUS;
        cb.CloseStatus.pbReason = reason;
        cb.CloseStatus.ulReasonLength = 0;
        hr = WebSocketSend(client, WEB_SOCKET_CLOSE_BUFFER_TYPE, &cb, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "1005 with non-NULL pbReason got %#lx\n", hr);

        cb.CloseStatus.usStatus = WEB_SOCKET_SUCCESS_CLOSE_STATUS;
        cb.CloseStatus.pbReason = reason;
        cb.CloseStatus.ulReasonLength = 124;
        hr = WebSocketSend(client, WEB_SOCKET_CLOSE_BUFFER_TYPE, &cb, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "124-byte reason got %#lx\n", hr);

        cb.CloseStatus.ulReasonLength = 123;
        hr = WebSocketSend(client, WEB_SOCKET_CLOSE_BUFFER_TYPE, &cb, (PVOID)1);
        ok(hr == S_OK, "123-byte reason got %#lx\n", hr);
        {
            struct wire_buf wire, received;
            WEB_SOCKET_BUFFER_TYPE rbtype = 0;
            USHORT rstatus = 0;
            wire_init(&wire); wire_init(&received);
            hr = pump_send_to_wire(client, &wire, 2, (PVOID)1, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_recv_from_wire(server, wire.data, wire.len, 0, NULL, &received, &rbtype, &rstatus, NULL, NULL);
            ok(hr == S_OK && rstatus == 1000 && received.len == 123 && !memcmp(received.data, reason, 123),
               "123-byte close loopback got %#lx, %u, %lu\n", hr, rstatus, received.len);
            wire_free(&wire); wire_free(&received);
        }

        /* 1-byte Close frame on wire -> E_INVALID_PROTOCOL_FORMAT */
        {
            BYTE one_byte_close[] = { 0x88, 0x01, 0x00 };
            hr = pump_recv_from_wire(client, one_byte_close, sizeof(one_byte_close), 0,
                                     NULL, NULL, NULL, NULL, NULL, NULL);
            ok(hr == E_INVALID_PROTOCOL_FORMAT, "1-byte close got %#lx\n", hr);
        }
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Status 1005 on wire rejected on receive */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        BYTE close_1005[] = { 0x88, 0x02, 0x03, 0xed }; /* 1005 = 0x03ED */
        hr = pump_recv_from_wire(client, close_1005, sizeof(close_1005), 0, NULL, NULL, NULL, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "1005 on wire got %#lx\n", hr);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* PING_PONG & UNSOLICITED_PONG validation, unsolicited pong ignored, rapid PING coalescing */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_BUFFER dummy = { .Data = { NULL, 0 } };
        struct wire_buf wire, received, pong_wire;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;

        hr = WebSocketSend(client, WEB_SOCKET_PING_PONG_BUFFER_TYPE, &dummy, NULL);
        ok(hr == E_INVALIDARG, "non-NULL PING_PONG got %#lx\n", hr);
        hr = WebSocketSend(client, WEB_SOCKET_UNSOLICITED_PONG_BUFFER_TYPE, &dummy, NULL);
        ok(hr == E_INVALIDARG, "non-NULL UNSOLICITED_PONG got %#lx\n", hr);

        /* Send unsolicited pong followed by text message; peer ignores pong and delivers text */
        wire_init(&wire); wire_init(&received);
        hr = WebSocketSend(server, WEB_SOCKET_UNSOLICITED_PONG_BUFFER_TYPE, NULL, (PVOID)1);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)1, NULL, NULL);
        ok(hr == S_OK && wire.len == 2 && wire.data[0] == 0x8a && wire.data[1] == 0x00, "unsolicited pong wire\n");
        {
            BYTE msg[] = "after-pong";
            WEB_SOCKET_BUFFER sb = { .Data = { msg, sizeof(msg) - 1 } };
            hr = WebSocketSend(server, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)2);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)2, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
            ok(hr == S_OK && rbtype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE &&
               received.len == sizeof(msg) - 1 && !memcmp(received.data, msg, received.len),
               "after-pong recv got %#lx\n", hr);
        }
        wire_free(&wire); wire_free(&received);

        /* Rapid back-to-back PING coalescing while a user send is in-flight! */
        {
            BYTE user_msg[] = "hold-send";
            WEB_SOCKET_BUFFER sb = { .Data = { user_msg, sizeof(user_msg) - 1 } };
            WEB_SOCKET_BUFFER bufs[2];
            ULONG count = 2;
            WEB_SOCKET_ACTION action;
            WEB_SOCKET_BUFFER_TYPE btype;
            PVOID app_ctx, send_act_ctx, recv_act_ctx, pong_act_ctx;
            /* Two pings ("p1" and "p2") followed by a text frame ("ok") */
            BYTE burst[] = {
                0x89, 0x02, 'p', '1',
                0x89, 0x02, 'p', '2',
                0x81, 0x02, 'o', 'k'
            };

            /* Hold send queue busy with an in-flight user send */
            hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0xaa);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = WebSocketGetAction(client, WEB_SOCKET_SEND_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &send_act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_SEND_TO_NETWORK_ACTION, "got %#lx, %u\n", hr, action);

            /* Feed both PINGs + text frame to client while send is in-flight */
            hr = WebSocketReceive(client, NULL, (PVOID)0xbb);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
            memcpy(bufs[0].Data.pbBuffer, burst, sizeof(burst));
            WebSocketCompleteAction(client, recv_act_ctx, sizeof(burst));

            /* Receive parses p1 (queued), p2 (coalesces over p1!), and delivers "ok"! */
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION, "got %#lx, %u\n", hr, action);
            ok(bufs[0].Data.ulBufferLength == 2 && !memcmp(bufs[0].Data.pbBuffer, "ok", 2), "expected ok\n");
            WebSocketCompleteAction(client, recv_act_ctx, 0);

            /* Now complete the in-flight user send */
            WebSocketCompleteAction(client, send_act_ctx, 0);

            /* Next SEND action MUST be the coalesced auto-PONG ("p2") preempting user send complete! */
            wire_init(&pong_wire);
            count = 2;
            app_ctx = (PVOID)0xdeadbeef;
            hr = WebSocketGetAction(client, WEB_SOCKET_SEND_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &pong_act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_SEND_TO_NETWORK_ACTION && app_ctx == NULL,
               "expected coalesced auto-PONG, got %#lx, action=%u, ctx=%p\n", hr, action, app_ctx);
            for (i = 0; i < count; i++)
                wire_append(&pong_wire, bufs[i].Data.pbBuffer, bufs[i].Data.ulBufferLength);
            WebSocketCompleteAction(client, pong_act_ctx, 0);

            /* Verify payload of coalesced PONG is "p2" (masked) */
            ok(pong_wire.len == 8 && pong_wire.data[0] == 0x8a && pong_wire.data[1] == 0x82,
               "unexpected coalesced pong len=%lu\n", pong_wire.len);
            ok((pong_wire.data[6] ^ pong_wire.data[2]) == 'p' &&
               (pong_wire.data[7] ^ pong_wire.data[3]) == '2', "expected coalesced p2\n");
            wire_free(&pong_wire);

            /* Next SEND action must be INDICATE_SEND_COMPLETE for user send (auto-PONG completion was hidden!) */
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_SEND_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &send_act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION && app_ctx == (PVOID)0xaa,
               "expected user send complete, got %#lx, %u, %p\n", hr, action, app_ctx);
            WebSocketCompleteAction(client, send_act_ctx, 0);
        }

        /* Oversized (> 125) and fragmented (FIN=0) control frames rejected */
        {
            BYTE frag_ping[] = { 0x09, 0x00 };
            hr = pump_recv_from_wire(client, frag_ping, sizeof(frag_ping), 0, NULL, NULL, NULL, NULL, NULL, NULL);
            ok(hr == E_INVALID_PROTOCOL_FORMAT, "fragmented ping got %#lx\n", hr);
        }
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        BYTE oversized_ping[] = { 0x89, 126, 0x00, 126 };
        hr = pump_recv_from_wire(client, oversized_ping, sizeof(oversized_ping), 0, NULL, NULL, NULL, NULL, NULL, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "oversized ping got %#lx\n", hr);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Deferred in-flight auto-PONG coalescing, keepalive unconsumed matching, and Ping/Pong after Close */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_BUFFER bufs[2];
        ULONG count;
        WEB_SOCKET_ACTION action;
        WEB_SOCKET_BUFFER_TYPE btype;
        PVOID app_ctx, act1, act2, recv_act;
        struct wire_buf pong1, pong2, wire, received;
        BYTE p1_frame[] = { 0x89, 0x02, 'p', '1' };
        BYTE p2_p3_text[] = {
            0x89, 0x02, 'p', '2',
            0x89, 0x02, 'p', '3',
            0x81, 0x02, 'o', 'k'
        };

        /* Step 1: Receive PING "p1" -> RECEIVE queue immediately dispatches auto-PONG "p1" */
        hr = WebSocketReceive(client, NULL, (PVOID)1);
        ok(hr == S_OK, "got %#lx\n", hr);
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &recv_act);
        ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
        memcpy(bufs[0].Data.pbBuffer, p1_frame, sizeof(p1_frame));
        WebSocketCompleteAction(client, recv_act, sizeof(p1_frame));

        wire_init(&pong1);
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act1);
        ok(hr == S_OK && action == WEB_SOCKET_SEND_TO_NETWORK_ACTION && app_ctx == NULL,
           "expected active auto-PONG p1, got %#lx, %u\n", hr, action);
        for (i = 0; i < count; i++)
            wire_append(&pong1, bufs[i].Data.pbBuffer, bufs[i].Data.ulBufferLength);
        ok(pong1.len == 8 && (pong1.data[6] ^ pong1.data[2]) == 'p' && (pong1.data[7] ^ pong1.data[3]) == '1',
           "expected p1 payload\n");
        wire_free(&pong1);

        /* Step 2: While auto-PONG "p1" is STILL IN-FLIGHT, feed PING "p2", PING "p3", and text "ok" */
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &recv_act);
        ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
        memcpy(bufs[0].Data.pbBuffer, p2_p3_text, sizeof(p2_p3_text));
        WebSocketCompleteAction(client, recv_act, sizeof(p2_p3_text));

        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &recv_act);
        ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
           bufs[0].Data.ulBufferLength == 2 && !memcmp(bufs[0].Data.pbBuffer, "ok", 2),
           "expected ok while p1 in-flight, got %#lx, %u\n", hr, action);
        WebSocketCompleteAction(client, recv_act, 0);

        /* Step 3: Complete auto-PONG "p1" -> deferred "p3" (overwriting "p2") becomes queued */
        WebSocketCompleteAction(client, act1, 0);

        wire_init(&pong2);
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_SEND_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act2);
        ok(hr == S_OK && action == WEB_SOCKET_SEND_TO_NETWORK_ACTION && app_ctx == NULL,
           "expected deferred auto-PONG p3, got %#lx, %u\n", hr, action);
        for (i = 0; i < count; i++)
            wire_append(&pong2, bufs[i].Data.pbBuffer, bufs[i].Data.ulBufferLength);
        WebSocketCompleteAction(client, act2, 0);
        ok(pong2.len == 8 && (pong2.data[6] ^ pong2.data[2]) == 'p' && (pong2.data[7] ^ pong2.data[3]) == '3',
           "expected deferred coalesced p3\n");
        wire_free(&pong2);

        /* No extra auto-PONG and no INDICATE_SEND_COMPLETE exposed */
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act2);
        ok(hr == S_OK && action == WEB_SOCKET_NO_ACTION, "expected NO_ACTION, got %#lx, %u\n", hr, action);

        /* Unsolicited Pong with payload "ping" ignored when no keepalive Ping sent;
         * after 1 keepalive Ping, 1st Pong "ping" delivered and 2nd ignored! */
        {
            BYTE unsolicited_ping_pong_and_msg[] = {
                0x8a, 0x04, 'p', 'i', 'n', 'g',
                0x81, 0x02, 'h', 'i'
            };
            BYTE two_pongs_and_msg[] = {
                0x8a, 0x04, 'p', 'i', 'n', 'g',
                0x8a, 0x04, 'p', 'i', 'n', 'g',
                0x81, 0x02, 'g', 'o'
            };

            wire_init(&received);
            hr = pump_recv_from_wire(client, unsolicited_ping_pong_and_msg,
                                     sizeof(unsolicited_ping_pong_and_msg), 0, NULL, &received, &btype,
                                     NULL, NULL, NULL);
            ok(hr == S_OK && btype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE &&
               received.len == 2 && !memcmp(received.data, "hi", 2),
               "unsolicited ping-payload pong should be ignored: %#lx, %#x\n", hr, btype);
            wire_free(&received);

            wire_init(&wire);
            hr = WebSocketSend(client, WEB_SOCKET_PING_PONG_BUFFER_TYPE, NULL, (PVOID)5);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(client, &wire, 2, (PVOID)5, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            wire_free(&wire);

            /* Feed two "ping" Pongs + "go" -> 1st completes as PING_PONG, 2nd ignored, then "go" delivered */
            hr = WebSocketReceive(client, NULL, (PVOID)6);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act);
            ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
            memcpy(bufs[0].Data.pbBuffer, two_pongs_and_msg, sizeof(two_pongs_and_msg));
            WebSocketCompleteAction(client, recv_act, sizeof(two_pongs_and_msg));

            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               btype == WEB_SOCKET_PING_PONG_BUFFER_TYPE && count == 1 &&
               bufs[0].Data.pbBuffer == NULL && bufs[0].Data.ulBufferLength == 0,
               "1st keepalive pong got %#lx, %u, %#x\n", hr, action, btype);
            WebSocketCompleteAction(client, recv_act, 0);

            hr = WebSocketReceive(client, NULL, (PVOID)7);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               btype == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE && bufs[0].Data.ulBufferLength == 2 &&
               !memcmp(bufs[0].Data.pbBuffer, "go", 2),
               "2nd pong should be ignored -> go, got %#lx, %u, %#x\n", hr, action, btype);
            WebSocketCompleteAction(client, recv_act, 0);
        }

        /* Ping & Pong remain allowed both on Send after Close and on Receive after Close */
        {
            BYTE close_and_ping[] = { 0x88, 0x00, 0x89, 0x01, 'x' };
            USHORT rstatus = 0;

            hr = WebSocketSend(client, WEB_SOCKET_CLOSE_BUFFER_TYPE, NULL, (PVOID)8);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = WebSocketSend(client, WEB_SOCKET_PING_PONG_BUFFER_TYPE, NULL, (PVOID)9);
            ok(hr == S_OK, "ping after close send got %#lx\n", hr);
            hr = WebSocketSend(client, WEB_SOCKET_UNSOLICITED_PONG_BUFFER_TYPE, NULL, (PVOID)10);
            ok(hr == S_OK, "pong after close send got %#lx\n", hr);

            /* Drain sends so send queue is idle */
            wire_init(&wire);
            hr = pump_send_to_wire(client, &wire, 2, (PVOID)8, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(client, &wire, 2, (PVOID)9, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(client, &wire, 2, (PVOID)10, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            wire_free(&wire);

            /* Receive Close, then Receive Ping after Close -> auto-PONG emitted! */
            hr = pump_recv_from_wire(client, close_and_ping, 2, 0, NULL, NULL, &btype, &rstatus, NULL, NULL);
            ok(hr == S_OK && btype == WEB_SOCKET_CLOSE_BUFFER_TYPE && rstatus == 1005, "got %#lx\n", hr);

            hr = WebSocketReceive(client, NULL, (PVOID)11);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act);
            ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
            memcpy(bufs[0].Data.pbBuffer, close_and_ping + 2, 3);
            WebSocketCompleteAction(client, recv_act, 3);

            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &act1);
            ok(hr == S_OK && action == WEB_SOCKET_SEND_TO_NETWORK_ACTION && app_ctx == NULL,
               "ping after close should emit auto-PONG, got %#lx, %u\n", hr, action);
            WebSocketCompleteAction(client, act1, 0);
        }
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);
}

static void test_malformed_raw_error_abort_and_inflight(void)
{
    WEB_SOCKET_HANDLE client = NULL, server = NULL;
    HRESULT hr;

    /* Non-minimal 16-bit length, non-minimal 64-bit length, 64-bit MSB set,
     * unexpected continuation, new data frame mid-fragment */
    {
        static const struct
        {
            BYTE bytes[16];
            ULONG len;
            const char *desc;
        } malformed[] = {
            { { 0x82, 126, 0x00, 125 }, 4, "non-minimal 16-bit" },
            { { 0x82, 127, 0, 0, 0, 0, 0, 0, 0xff, 0xff }, 10, "non-minimal 64-bit" },
            { { 0x82, 127, 0x80, 0, 0, 0, 0, 1, 0, 0 }, 10, "64-bit MSB set" },
            { { 0x80, 0x00 }, 2, "unexpected continuation" },
            { { 0x01, 0x01, 'a', 0x81, 0x01, 'b' }, 6, "new data frame mid-fragment" },
        };
        ULONG i;
        for (i = 0; i < ARRAY_SIZE(malformed); i++)
        {
            hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_recv_from_wire(client, malformed[i].bytes, malformed[i].len, 0,
                                     NULL, NULL, NULL, NULL, NULL, NULL);
            ok(hr == E_INVALID_PROTOCOL_FORMAT, "%s: got %#lx\n", malformed[i].desc, hr);
            WebSocketDeleteHandle(client);
            WebSocketDeleteHandle(server);
        }
    }

    /* Raw / extension 9-bit frames */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        BYTE raw_payload[] = { 0xff, 0xfe, 0x00, 0x01 }; /* invalid UTF-8 allowed on raw! */
        WEB_SOCKET_BUFFER sb = { .Data = { raw_payload, sizeof(raw_payload) } };
        struct wire_buf wire, received;
        WEB_SOCKET_BUFFER_TYPE rbtype = 0;

        /* MASK bit (0x001) rejected with E_INVALIDARG */
        hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x183, &sb, NULL);
        ok(hr == E_INVALIDARG, "raw MASK bit got %#lx\n", hr);
        /* > 0x1ff rejected with E_INVALIDARG */
        hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x200, &sb, NULL);
        ok(hr == E_INVALIDARG, "raw > 0x1ff got %#lx\n", hr);
        /* Unextended standard opcode 0x102 (FIN=1, RSV=0, opcode=1) rejected with E_INVALID_PROTOCOL_FORMAT */
        hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x102, &sb, NULL);
        ok(hr == E_INVALID_PROTOCOL_FORMAT, "raw standard opcode got %#lx\n", hr);

        /* Valid raw single frame: RSV1=1, FIN=1, opcode=1 (0x182) server -> client */
        wire_init(&wire); wire_init(&received);
        hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x182, &sb, (PVOID)1);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = pump_send_to_wire(server, &wire, 2, (PVOID)1, NULL, NULL);
        ok(hr == S_OK && wire.data[0] == 0xc1, "raw byte0=%#x\n", wire.data[0]);
        hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
        ok(hr == S_OK && rbtype == (WEB_SOCKET_BUFFER_TYPE)0x182, "raw recv got %#lx, %#x\n", hr, rbtype);
        ok(received.len == sizeof(raw_payload) && !memcmp(received.data, raw_payload, sizeof(raw_payload)),
           "raw payload mismatch\n");
        wire_free(&wire); wire_free(&received);

        /* Fragmented raw frame: 0x082 (FIN=0, RSV1=1, opcode=1) -> 0x100 (FIN=1, opcode=0) */
        {
            WEB_SOCKET_BUFFER bufs[2];
            ULONG count;
            WEB_SOCKET_ACTION action;
            PVOID app_ctx, act_ctx;

            wire_init(&wire);
            hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x082, &sb, (PVOID)2);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)2, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);

            hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x100, &sb, (PVOID)3);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)3, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);

            /* Feed both frames to client and inspect each chunk's BufferType */
            hr = WebSocketReceive(client, NULL, (PVOID)10);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
            memcpy(bufs[0].Data.pbBuffer, wire.data, wire.len);
            WebSocketCompleteAction(client, act_ctx, wire.len);

            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x082, "frag1 got %#lx, %#x\n", hr, rbtype);
            WebSocketCompleteAction(client, act_ctx, 0);

            hr = WebSocketReceive(client, NULL, (PVOID)11);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x100, "frag2 got %#lx, %#x\n", hr, rbtype);
            WebSocketCompleteAction(client, act_ctx, 0);
            wire_free(&wire);
        }

        /* Single-frame raw 0x182 split across 3 caller receives -> 0x082, 0x000, 0x100;
         * 0-byte raw FIN=0 frame (0x082) delivered; masked client->server raw 0x182 -> 0x183;
         * custom control frame opcode=11 (0x116) roundtrip! */
        {
            BYTE big_raw[600], user_mem[256];
            WEB_SOCKET_BUFFER big_sb = { .Data = { big_raw, sizeof(big_raw) } };
            WEB_SOCKET_BUFFER user_rb = { .Data = { user_mem, sizeof(user_mem) } };
            WEB_SOCKET_BUFFER bufs[2];
            ULONG count;
            WEB_SOCKET_ACTION action;
            PVOID app_ctx, act_ctx;

            memset(big_raw, 0xab, sizeof(big_raw));
            wire_init(&wire);
            hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x182, &big_sb, (PVOID)4);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)4, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);

            hr = WebSocketReceive(client, &user_rb, (PVOID)20);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
            memcpy(bufs[0].Data.pbBuffer, wire.data, wire.len);
            WebSocketCompleteAction(client, act_ctx, wire.len);

            /* Chunk 1 (256B): 0x082 */
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x082 && bufs[0].Data.ulBufferLength == 256,
               "raw split1 got %#lx, %#x, %lu\n", hr, rbtype, bufs[0].Data.ulBufferLength);
            WebSocketCompleteAction(client, act_ctx, 0);

            /* Chunk 2 (256B): 0x000 */
            hr = WebSocketReceive(client, &user_rb, (PVOID)21);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x000 && bufs[0].Data.ulBufferLength == 256,
               "raw split2 got %#lx, %#x, %lu\n", hr, rbtype, bufs[0].Data.ulBufferLength);
            WebSocketCompleteAction(client, act_ctx, 0);

            /* Chunk 3 (88B): 0x100 */
            hr = WebSocketReceive(client, &user_rb, (PVOID)22);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x100 && bufs[0].Data.ulBufferLength == 88,
               "raw split3 got %#lx, %#x, %lu\n", hr, rbtype, bufs[0].Data.ulBufferLength);
            WebSocketCompleteAction(client, act_ctx, 0);
            wire_free(&wire);

            /* 0-byte raw FIN=0 frame (0x082) delivered even though empty & FIN=0 */
            wire_init(&wire);
            hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x082, NULL, (PVOID)5);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)5, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x100, NULL, (PVOID)6);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)6, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);

            hr = WebSocketReceive(client, NULL, (PVOID)23);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx\n", hr);
            memcpy(bufs[0].Data.pbBuffer, wire.data, wire.len);
            WebSocketCompleteAction(client, act_ctx, wire.len);

            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x082 && bufs[0].Data.ulBufferLength == 0,
               "0-byte raw FIN=0 got %#lx, %#x, %lu\n", hr, rbtype, bufs[0].Data.ulBufferLength);
            WebSocketCompleteAction(client, act_ctx, 0);

            hr = WebSocketReceive(client, NULL, (PVOID)24);
            ok(hr == S_OK, "got %#lx\n", hr);
            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                    &action, &rbtype, &app_ctx, &act_ctx);
            ok(hr == S_OK && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
               rbtype == (WEB_SOCKET_BUFFER_TYPE)0x100 && bufs[0].Data.ulBufferLength == 0,
               "0-byte raw FIN=1 got %#lx, %#x, %lu\n", hr, rbtype, bufs[0].Data.ulBufferLength);
            WebSocketCompleteAction(client, act_ctx, 0);
            wire_free(&wire);

            /* Client -> Server masked raw frame 0x182 arrives with bit 0 (MASK=1) -> 0x183 */
            wire_init(&wire); wire_init(&received);
            hr = WebSocketSend(client, (WEB_SOCKET_BUFFER_TYPE)0x182, &sb, (PVOID)7);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(client, &wire, 2, (PVOID)7, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_recv_from_wire(server, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
            ok(hr == S_OK && rbtype == (WEB_SOCKET_BUFFER_TYPE)0x183 &&
               received.len == sizeof(raw_payload) && !memcmp(received.data, raw_payload, received.len),
               "masked raw recv got %#lx, %#x\n", hr, rbtype);
            wire_free(&wire); wire_free(&received);

            /* Custom control opcode=11 (FIN=1, RSV=0, opcode=11 -> 0x116) */
            wire_init(&wire); wire_init(&received);
            hr = WebSocketSend(server, (WEB_SOCKET_BUFFER_TYPE)0x116, &sb, (PVOID)8);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_send_to_wire(server, &wire, 2, (PVOID)8, NULL, NULL);
            ok(hr == S_OK, "got %#lx\n", hr);
            hr = pump_recv_from_wire(client, wire.data, wire.len, 0, NULL, &received, &rbtype, NULL, NULL, NULL);
            ok(hr == S_OK && rbtype == (WEB_SOCKET_BUFFER_TYPE)0x116 &&
               received.len == sizeof(raw_payload) && !memcmp(received.data, raw_payload, received.len),
               "custom ctrl opcode=11 got %#lx, %#x\n", hr, rbtype);
            wire_free(&wire); wire_free(&received);
        }
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* Multiple queued receives when first hits error: 1st -> protocol error, 2nd -> E_ILLEGAL_METHOD_CALL */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_BUFFER bufs[2];
        ULONG count;
        WEB_SOCKET_ACTION action;
        WEB_SOCKET_BUFFER_TYPE btype;
        PVOID app_ctx, act_ctx;
        BYTE bad_frame[] = { 0x80, 0x00 }; /* unexpected continuation */

        hr = WebSocketReceive(client, NULL, (PVOID)0x111);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketReceive(client, NULL, (PVOID)0x222);
        ok(hr == S_OK, "got %#lx\n", hr);

        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION, "got %#lx, %u\n", hr, action);
        memcpy(bufs[0].Data.pbBuffer, bad_frame, sizeof(bad_frame));
        WebSocketCompleteAction(client, act_ctx, sizeof(bad_frame));

        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        ok(hr == E_INVALID_PROTOCOL_FORMAT && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
           act_ctx == NULL && app_ctx == (PVOID)0x111,
           "1st queued recv got %#lx, action=%u, act=%p, app=%p\n", hr, action, act_ctx, app_ctx);

        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        ok(hr == E_ILLEGAL_METHOD_CALL && action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION &&
           act_ctx == NULL && app_ctx == (PVOID)0x222,
           "2nd queued recv got %#lx, action=%u, act=%p, app=%p\n", hr, action, act_ctx, app_ctx);

        /* Queue now empty -> NO_ACTION */
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &act_ctx);
        ok(hr == S_OK && action == WEB_SOCKET_NO_ACTION, "got %#lx, %u\n", hr, action);
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);

    /* WebSocketAbortHandle + in-flight limit + WebSocketGetAction param validation */
    hr = create_connected_pair(NULL, 0, NULL, 0, &client, &server);
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        WEB_SOCKET_BUFFER bufs[2];
        ULONG count;
        WEB_SOCKET_ACTION action;
        WEB_SOCKET_BUFFER_TYPE btype;
        PVOID app_ctx, recv_act, send_act;
        BYTE msg[] = "inflight";
        WEB_SOCKET_BUFFER sb = { .Data = { msg, sizeof(msg) - 1 } };

        /* WebSocketGetAction parameter validation */
        count = 2;
        hr = WebSocketGetAction(client, (WEB_SOCKET_ACTION_QUEUE)0, bufs, &count, &action, &btype, &app_ctx, &recv_act);
        ok(hr == E_INVALIDARG, "queue=0 got %#lx\n", hr);
        hr = WebSocketGetAction(client, (WEB_SOCKET_ACTION_QUEUE)4, bufs, &count, &action, &btype, &app_ctx, &recv_act);
        ok(hr == E_INVALIDARG, "queue=4 got %#lx\n", hr);
        count = 0;
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count, &action, &btype, &app_ctx, &recv_act);
        ok(hr == E_INVALIDARG, "count=0 got %#lx\n", hr);
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, NULL, &count, &action, &btype, &app_ctx, &recv_act);
        ok(hr == E_INVALIDARG, "bufs=NULL got %#lx\n", hr);
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count, NULL, &btype, &app_ctx, &recv_act);
        ok(hr == E_INVALIDARG, "action=NULL got %#lx\n", hr);
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count, &action, NULL, &app_ctx, &recv_act);
        ok(hr == E_INVALIDARG, "btype=NULL got %#lx\n", hr);
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count, &action, &btype, &app_ctx, NULL);
        ok(hr == E_INVALIDARG, "act_ctx=NULL got %#lx\n", hr);

        /* In-flight concurrency: receive in-flight blocks receive, allows send concurrently! */
        hr = WebSocketReceive(client, NULL, (PVOID)0x301);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0x401);
        ok(hr == S_OK, "got %#lx\n", hr);

        /* ALL prioritizes Receive first */
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &recv_act);
        ok(hr == S_OK && action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION && app_ctx == (PVOID)0x301,
           "got %#lx, %u, %p\n", hr, action, app_ctx);

        /* Polling RECEIVE while receive is in-flight -> NO_ACTION */
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_RECEIVE_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &send_act);
        ok(hr == S_OK && action == WEB_SOCKET_NO_ACTION, "got %#lx, %u\n", hr, action);

        /* Polling ALL while receive is in-flight -> falls through to SEND! */
        count = 2;
        hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count,
                                &action, &btype, &app_ctx, &send_act);
        ok(hr == S_OK && action == WEB_SOCKET_SEND_TO_NETWORK_ACTION && app_ctx == (PVOID)0x401,
           "got %#lx, %u, %p\n", hr, action, app_ctx);

        /* Queue one more of each, then Abort! */
        hr = WebSocketReceive(client, NULL, (PVOID)0x302);
        ok(hr == S_OK, "got %#lx\n", hr);
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, (PVOID)0x402);
        ok(hr == S_OK, "got %#lx\n", hr);

        WebSocketAbortHandle(client);

        /* New Send / Receive fail immediately with E_ILLEGAL_METHOD_CALL */
        hr = WebSocketSend(client, WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, &sb, NULL);
        ok(hr == E_ILLEGAL_METHOD_CALL, "send after abort got %#lx\n", hr);
        hr = WebSocketReceive(client, NULL, NULL);
        ok(hr == E_ILLEGAL_METHOD_CALL, "recv after abort got %#lx\n", hr);

        /* Complete the two previously in-flight actions */
        WebSocketCompleteAction(client, recv_act, 0);
        WebSocketCompleteAction(client, send_act, 0);

        /* Drain all queued receives & sends via ALL (receives first, then sends) */
        {
            PVOID expected_apps[] = { (PVOID)0x301, (PVOID)0x302, (PVOID)0x401, (PVOID)0x402 };
            WEB_SOCKET_ACTION expected_acts[] = {
                WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION,
                WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION,
                WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION,
                WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION,
            };
            ULONG i;
            for (i = 0; i < 4; i++)
            {
                count = 2;
                hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count,
                                        &action, &btype, &app_ctx, &recv_act);
                ok(hr == S_OK && action == expected_acts[i] && count == 0 && btype == 0 &&
                   app_ctx == expected_apps[i] && recv_act != NULL,
                   "drain[%lu] got hr=%#lx action=%u count=%lu btype=%#x app=%p act=%p\n",
                   i, hr, action, count, btype, app_ctx, recv_act);
                WebSocketCompleteAction(client, recv_act, 0);
            }

            count = 2;
            hr = WebSocketGetAction(client, WEB_SOCKET_ALL_ACTION_QUEUE, bufs, &count,
                                    &action, &btype, &app_ctx, &recv_act);
            ok(hr == S_OK && action == WEB_SOCKET_NO_ACTION, "post-drain got %#lx, %u\n", hr, action);
        }
    }
    WebSocketDeleteHandle(client);
    WebSocketDeleteHandle(server);
}

START_TEST(websocket)
{
    test_abi_layouts();
    test_invalid_handle_exceptions();
    test_global_properties();
    test_handle_creation_and_properties();
    test_lifecycle_transitions();
    test_handshake_rfc_vector_and_headers();
    test_handshake_subprotocols_and_extensions();
    test_loopback_framing_and_masking();
    test_fragmentation_and_interleaving();
    test_utf8_validation();
    test_control_frames();
    test_malformed_raw_error_abort_and_inflight();
}
