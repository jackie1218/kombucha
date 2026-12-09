/*
 * Copyright 2023 Vijay Kiran Kamuju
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

#include "websocket_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(websocket);

static INIT_ONCE keepalive_once = INIT_ONCE_STATIC_INIT;
static ULONG cached_keepalive_interval = 30000;

static BOOL CALLBACK init_keepalive_interval(INIT_ONCE *once, void *param, void **ctx)
{
    HKEY hkey;
    DWORD type = 0, val = 0, size = sizeof(val);

    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\WebSocket", 0,
                       KEY_READ | KEY_WOW64_64KEY, &hkey))
    {
        if (!RegQueryValueExW(hkey, L"KeepaliveInterval", NULL, &type, (BYTE *)&val, &size)
            && type == REG_DWORD && size == sizeof(DWORD))
        {
            cached_keepalive_interval = (val < 15000) ? 15000 : val;
        }
        RegCloseKey(hkey);
    }
    return TRUE;
}

static ULONG get_keepalive_interval(void)
{
    InitOnceExecuteOnce(&keepalive_once, init_keepalive_interval, NULL, NULL);
    return cached_keepalive_interval;
}

struct websocket_handle *ws_validate_handle(WEB_SOCKET_HANDLE h)
{
    struct websocket_handle *handle = (struct websocket_handle *)h;

    if (!handle || handle->signature != WEBSOCKET_HANDLE_SIGNATURE)
    {
        ULONG_PTR params[2];

        WARN("invalid handle %p\n", h);
        if (IsDebuggerPresent())
            DebugBreak();

        params[0] = 1;
        params[1] = (ULONG_PTR)h;
        RaiseException(0, EXCEPTION_NONCONTINUABLE, 2, params);
    }

    return handle;
}

static HRESULT create_handle(BOOL is_client, const PWEB_SOCKET_PROPERTY properties,
                             ULONG count, WEB_SOCKET_HANDLE *ph_websocket)
{
    ULONG recv_buf_size = WEBSOCKET_DEFAULT_BUF_SIZE;
    ULONG send_buf_size = is_client ? WEBSOCKET_DEFAULT_BUF_SIZE : WEBSOCKET_MIN_SEND_BUF_SIZE;
    BOOL disable_masking = FALSE;
    BOOL disable_utf8 = FALSE;
    PVOID allocated_buffer = NULL;
    struct websocket_handle *handle;
    DWORD seen_mask = 0;
    ULONG i;

    if ((!properties && count != 0) || count > 31)
        return E_INVALIDARG;

    for (i = 0; i < count; i++)
    {
        const WEB_SOCKET_PROPERTY *prop = &properties[i];
        UINT type = (UINT)prop->Type;
        DWORD bit;

        if (type > WEB_SOCKET_DISABLE_UTF8_VERIFICATION_PROPERTY_TYPE)
            return E_INVALIDARG;

        bit = 1u << (type & 31);
        if (seen_mask & bit)
            return E_INVALIDARG;
        seen_mask |= bit;

        if (!prop->pvValue)
            return E_INVALIDARG;

        switch (prop->Type)
        {
        case WEB_SOCKET_RECEIVE_BUFFER_SIZE_PROPERTY_TYPE:
        {
            ULONG val;
            if (prop->ulValueSize != sizeof(ULONG))
                return E_INVALIDARG;
            val = *(const ULONG *)prop->pvValue;
            if (val < WEBSOCKET_MIN_RECV_BUF_SIZE)
                return E_INVALIDARG;
            recv_buf_size = val;
            break;
        }
        case WEB_SOCKET_SEND_BUFFER_SIZE_PROPERTY_TYPE:
        {
            ULONG val;
            if (prop->ulValueSize != sizeof(ULONG))
                return E_INVALIDARG;
            val = *(const ULONG *)prop->pvValue;
            if (val < WEBSOCKET_MIN_SEND_BUF_SIZE)
                return E_INVALIDARG;
            send_buf_size = val;
            break;
        }
        case WEB_SOCKET_DISABLE_MASKING_PROPERTY_TYPE:
            if (prop->ulValueSize != sizeof(BOOL))
                return E_INVALIDARG;
            disable_masking = (*(const BOOL *)prop->pvValue != 0);
            break;
        case WEB_SOCKET_ALLOCATED_BUFFER_PROPERTY_TYPE:
        {
            PVOID buf = *(void * const *)prop->pvValue;
            if (((ULONG_PTR)buf & (sizeof(void *) - 1)) != 0)
                return E_INVALIDARG;
            allocated_buffer = buf;
            break;
        }
        case WEB_SOCKET_DISABLE_UTF8_VERIFICATION_PROPERTY_TYPE:
            if (prop->ulValueSize != sizeof(BOOL))
                return E_INVALIDARG;
            disable_utf8 = (*(const BOOL *)prop->pvValue != 0);
            break;
        default:
            return E_INVALIDARG;
        }
    }

    if (!ph_websocket)
        return E_INVALIDARG;

    handle = calloc(1, sizeof(*handle));
    if (!handle)
        return E_OUTOFMEMORY;

    handle->signature = WEBSOCKET_HANDLE_SIGNATURE;
    handle->is_client = is_client;
    handle->state = is_client ? WS_STATE_CLIENT_CREATED : WS_STATE_SERVER_CREATED;
    handle->recv_buf_size = recv_buf_size;
    handle->send_buf_size = send_buf_size;
    handle->disable_masking = disable_masking;
    handle->disable_utf8_verification = disable_utf8;
    handle->allocated_buffer = allocated_buffer;

    *ph_websocket = (WEB_SOCKET_HANDLE)handle;
    return S_OK;
}

HRESULT WINAPI WebSocketCreateClientHandle(const PWEB_SOCKET_PROPERTY properties,
                                           ULONG count, WEB_SOCKET_HANDLE *handle)
{
    TRACE("(%p, %lu, %p)\n", properties, count, handle);
    return create_handle(TRUE, properties, count, handle);
}

HRESULT WINAPI WebSocketCreateServerHandle(const PWEB_SOCKET_PROPERTY properties,
                                           ULONG count, WEB_SOCKET_HANDLE *handle)
{
    TRACE("(%p, %lu, %p)\n", properties, count, handle);
    return create_handle(FALSE, properties, count, handle);
}

VOID WINAPI WebSocketDeleteHandle(WEB_SOCKET_HANDLE h_websocket)
{
    struct websocket_handle *handle;

    TRACE("(%p)\n", h_websocket);

    if (!h_websocket)
        return;

    handle = ws_validate_handle(h_websocket);
    handle->signature = 0;

    if (handle->handshake)
    {
        ws_handshake_free(handle->handshake);
        handle->handshake = NULL;
    }
    if (handle->session)
    {
        ws_session_destroy(handle->session);
        handle->session = NULL;
    }

    free(handle);
}

VOID WINAPI WebSocketAbortHandle(WEB_SOCKET_HANDLE h_websocket)
{
    struct websocket_handle *handle;

    TRACE("(%p)\n", h_websocket);

    handle = ws_validate_handle(h_websocket);
    if (handle->state == WS_STATE_READY && handle->session)
        ws_session_abort(handle->session);
}

HRESULT WINAPI WebSocketBeginClientHandshake(WEB_SOCKET_HANDLE h_websocket,
                                             const PSTR *subprotocols, ULONG subprotocol_count,
                                             const PSTR *extensions, ULONG extension_count,
                                             const PWEB_SOCKET_HTTP_HEADER initial_headers,
                                             ULONG initial_header_count,
                                             PWEB_SOCKET_HTTP_HEADER *additional_headers,
                                             ULONG *additional_header_count)
{
    struct websocket_handle *handle;

    TRACE("(%p, %p, %lu, %p, %lu, %p, %lu, %p, %p)\n", h_websocket,
          subprotocols, subprotocol_count, extensions, extension_count,
          initial_headers, initial_header_count, additional_headers, additional_header_count);

    handle = ws_validate_handle(h_websocket);
    return ws_begin_client_handshake(handle, subprotocols, subprotocol_count,
                                     extensions, extension_count,
                                     initial_headers, initial_header_count,
                                     additional_headers, additional_header_count);
}

HRESULT WINAPI WebSocketEndClientHandshake(WEB_SOCKET_HANDLE h_websocket,
                                           const PWEB_SOCKET_HTTP_HEADER response_headers,
                                           ULONG response_header_count,
                                           ULONG *selected_extensions,
                                           ULONG *selected_extension_count,
                                           ULONG *selected_subprotocol)
{
    struct websocket_handle *handle;

    TRACE("(%p, %p, %lu, %p, %p, %p)\n", h_websocket, response_headers, response_header_count,
          selected_extensions, selected_extension_count, selected_subprotocol);

    handle = ws_validate_handle(h_websocket);
    return ws_end_client_handshake(handle, response_headers, response_header_count,
                                   selected_extensions, selected_extension_count,
                                   selected_subprotocol);
}

HRESULT WINAPI WebSocketBeginServerHandshake(WEB_SOCKET_HANDLE h_websocket,
                                             PCSTR subprotocol,
                                             const PCSTR *extensions, ULONG extension_count,
                                             const PWEB_SOCKET_HTTP_HEADER request_headers,
                                             ULONG request_header_count,
                                             PWEB_SOCKET_HTTP_HEADER *response_headers,
                                             ULONG *response_header_count)
{
    struct websocket_handle *handle;

    TRACE("(%p, %s, %p, %lu, %p, %lu, %p, %p)\n", h_websocket, debugstr_a(subprotocol),
          extensions, extension_count, request_headers, request_header_count,
          response_headers, response_header_count);

    handle = ws_validate_handle(h_websocket);
    return ws_begin_server_handshake(handle, subprotocol, extensions, extension_count,
                                     request_headers, request_header_count,
                                     response_headers, response_header_count);
}

HRESULT WINAPI WebSocketEndServerHandshake(WEB_SOCKET_HANDLE h_websocket)
{
    struct websocket_handle *handle;

    TRACE("(%p)\n", h_websocket);

    handle = ws_validate_handle(h_websocket);
    return ws_end_server_handshake(handle);
}

HRESULT WINAPI WebSocketSend(WEB_SOCKET_HANDLE h_websocket, WEB_SOCKET_BUFFER_TYPE buffer_type,
                             WEB_SOCKET_BUFFER *buffer, PVOID context)
{
    struct websocket_handle *handle;

    TRACE("(%p, %#x, %p, %p)\n", h_websocket, buffer_type, buffer, context);

    handle = ws_validate_handle(h_websocket);
    if (handle->state != WS_STATE_READY || !handle->session)
        return E_ILLEGAL_METHOD_CALL;

    return ws_session_send(handle->session, buffer_type, buffer, context);
}

HRESULT WINAPI WebSocketReceive(WEB_SOCKET_HANDLE h_websocket, WEB_SOCKET_BUFFER *buffer,
                                PVOID context)
{
    struct websocket_handle *handle;

    TRACE("(%p, %p, %p)\n", h_websocket, buffer, context);

    handle = ws_validate_handle(h_websocket);
    if (handle->state != WS_STATE_READY || !handle->session)
        return E_ILLEGAL_METHOD_CALL;

    return ws_session_receive(handle->session, buffer, context);
}

HRESULT WINAPI WebSocketGetAction(WEB_SOCKET_HANDLE h_websocket,
                                  WEB_SOCKET_ACTION_QUEUE action_queue,
                                  WEB_SOCKET_BUFFER *data_buffers, ULONG *data_buffer_count,
                                  WEB_SOCKET_ACTION *action, WEB_SOCKET_BUFFER_TYPE *buffer_type,
                                  PVOID *app_context, PVOID *action_context)
{
    struct websocket_handle *handle;

    TRACE("(%p, %#x, %p, %p, %p, %p, %p, %p)\n", h_websocket, action_queue,
          data_buffers, data_buffer_count, action, buffer_type, app_context, action_context);

    handle = ws_validate_handle(h_websocket);
    if (handle->state != WS_STATE_READY || !handle->session)
        return E_ILLEGAL_METHOD_CALL;

    return ws_session_get_action(handle->session, action_queue, data_buffers, data_buffer_count,
                                 action, buffer_type, app_context, action_context);
}

VOID WINAPI WebSocketCompleteAction(WEB_SOCKET_HANDLE h_websocket, PVOID action_context,
                                    ULONG bytes_transferred)
{
    struct websocket_handle *handle;

    TRACE("(%p, %p, %lu)\n", h_websocket, action_context, bytes_transferred);

    handle = ws_validate_handle(h_websocket);
    if (handle->state != WS_STATE_READY || !handle->session || !action_context)
        return;

    ws_session_complete_action(handle->session, action_context, bytes_transferred);
}

HRESULT WINAPI WebSocketGetGlobalProperty(WEB_SOCKET_PROPERTY_TYPE type, PVOID value, ULONG *size)
{
    ULONG orig_size;

    TRACE("(%u, %p, %p)\n", type, value, size);

    if (!size || (!value && *size != 0))
        return E_INVALIDARG;

    switch (type)
    {
    case WEB_SOCKET_KEEPALIVE_INTERVAL_PROPERTY_TYPE:
        orig_size = *size;
        *size = sizeof(ULONG);
        if (orig_size < sizeof(ULONG))
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        *(ULONG *)value = get_keepalive_interval();
        return S_OK;

    case WEB_SOCKET_SUPPORTED_VERSIONS_PROPERTY_TYPE:
        orig_size = *size;
        *size = sizeof(ULONG);
        if (orig_size < sizeof(ULONG))
            return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        *(ULONG *)value = 13;
        return S_OK;

    default:
        return E_INVALIDARG;
    }
}
