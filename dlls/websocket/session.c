/*
 * WebSocket Protocol Component - RFC 6455 Framing, UTF-8 & Action State Machine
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

#include "websocket_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(websocket);

static BOOL is_valid_wire_close_status(USHORT status)
{
    if (status >= 1000 && status <= 1003)
        return TRUE;
    if (status >= 1007 && status <= 1011)
        return TRUE;
    if (status >= 3000)
        return TRUE;
    return FALSE;
}

/* Incremental RFC 3629 UTF-8 validator */
static void utf8_reset(struct utf8_state *st)
{
    st->remaining = 0;
    st->min_cont = 0x80;
    st->max_cont = 0xbf;
}

static BOOL utf8_validate(struct utf8_state *st, const BYTE *data, ULONG len)
{
    ULONG i;

    for (i = 0; i < len; i++)
    {
        BYTE b = data[i];

        if (st->remaining == 0)
        {
            if (b <= 0x7f)
            {
                continue;
            }
            else if (b >= 0xc2 && b <= 0xdf)
            {
                st->remaining = 1;
                st->min_cont = 0x80;
                st->max_cont = 0xbf;
            }
            else if (b == 0xe0)
            {
                st->remaining = 2;
                st->min_cont = 0xa0;
                st->max_cont = 0xbf;
            }
            else if ((b >= 0xe1 && b <= 0xec) || b == 0xee || b == 0xef)
            {
                st->remaining = 2;
                st->min_cont = 0x80;
                st->max_cont = 0xbf;
            }
            else if (b == 0xed)
            {
                st->remaining = 2;
                st->min_cont = 0x80;
                st->max_cont = 0x9f;
            }
            else if (b == 0xf0)
            {
                st->remaining = 3;
                st->min_cont = 0x90;
                st->max_cont = 0xbf;
            }
            else if (b >= 0xf1 && b <= 0xf3)
            {
                st->remaining = 3;
                st->min_cont = 0x80;
                st->max_cont = 0xbf;
            }
            else if (b == 0xf4)
            {
                st->remaining = 3;
                st->min_cont = 0x80;
                st->max_cont = 0x8f;
            }
            else
            {
                return FALSE;
            }
        }
        else
        {
            if (b < st->min_cont || b > st->max_cont)
                return FALSE;
            st->remaining--;
            st->min_cont = 0x80;
            st->max_cont = 0xbf;
        }
    }

    return TRUE;
}

HRESULT ws_session_create(struct websocket_handle *handle)
{
    struct websocket_session *session;
    ULONG sum1, sum2, sum3, total;
    ULONG align = sizeof(void *) - 1;
    BYTE *buf;
    BOOL owns_buffer;

    if (handle->recv_buf_size > UINT_MAX - handle->send_buf_size)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    sum1 = handle->recv_buf_size + handle->send_buf_size;

    if (sum1 > UINT_MAX - WEBSOCKET_PING_BUF_SIZE)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    sum2 = sum1 + WEBSOCKET_PING_BUF_SIZE;

    if (sum2 > UINT_MAX - WEBSOCKET_PONG_BUF_SIZE)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    sum3 = sum2 + WEBSOCKET_PONG_BUF_SIZE;

    if (!handle->allocated_buffer)
    {
        if (sum3 > UINT_MAX - align)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        total = (sum3 + align) & ~align;

        buf = malloc(total);
        if (!buf)
            return E_OUTOFMEMORY;
        owns_buffer = TRUE;
    }
    else
    {
        buf = handle->allocated_buffer;
        owns_buffer = FALSE;
    }

    session = calloc(1, sizeof(*session));
    if (!session)
    {
        if (owns_buffer)
            free(buf);
        return E_OUTOFMEMORY;
    }

    session->is_client = handle->is_client;
    session->disable_masking = handle->disable_masking;
    session->disable_utf8_verification = handle->disable_utf8_verification;

    session->buffer = buf;
    session->owns_buffer = owns_buffer;
    session->recv_buf = buf;
    session->recv_buf_size = handle->recv_buf_size;
    session->send_buf = buf + handle->recv_buf_size;
    session->send_buf_size = handle->send_buf_size;
    session->pong_buf = buf + handle->recv_buf_size + handle->send_buf_size;
    session->ping_buf = session->pong_buf + WEBSOCKET_PONG_BUF_SIZE;
    memcpy(session->ping_buf, "ping", 4);

    InitializeCriticalSection(&session->recv_lock);
    InitializeCriticalSection(&session->send_lock);
    list_init(&session->app_send_queue);
    list_init(&session->app_recv_queue);
    utf8_reset(&session->recv_utf8);

    handle->session = session;
    return S_OK;
}

void ws_session_destroy(struct websocket_session *session)
{
    struct ws_send_op *sop, *sop_next;
    struct ws_recv_op *rop, *rop_next;

    if (!session)
        return;

    LIST_FOR_EACH_ENTRY_SAFE(sop, sop_next, &session->app_send_queue, struct ws_send_op, entry)
    {
        list_remove(&sop->entry);
        free(sop);
    }

    LIST_FOR_EACH_ENTRY_SAFE(rop, rop_next, &session->app_recv_queue, struct ws_recv_op, entry)
    {
        list_remove(&rop->entry);
        free(rop);
    }

    DeleteCriticalSection(&session->send_lock);
    DeleteCriticalSection(&session->recv_lock);

    if (session->owns_buffer)
        free(session->buffer);

    free(session);
}

void ws_session_abort(struct websocket_session *session)
{
    EnterCriticalSection(&session->recv_lock);
    EnterCriticalSection(&session->send_lock);

    session->aborted = TRUE;
    session->pong_queued = FALSE;
    session->pong_deferred = FALSE;
    if (session->pong_active && !session->send_in_flight)
        session->pong_active = FALSE;

    LeaveCriticalSection(&session->send_lock);
    LeaveCriticalSection(&session->recv_lock);
}

HRESULT ws_session_send(struct websocket_session *session,
                        WEB_SOCKET_BUFFER_TYPE buffer_type,
                        WEB_SOCKET_BUFFER *buffer, PVOID context)
{
    UINT bt = (UINT)buffer_type;
    struct ws_send_op *op;
    BYTE fin = 0, rsv = 0, opcode = 0;
    BOOL has_close_status = FALSE;
    USHORT close_status = 0;
    BOOL is_keepalive_ping = FALSE;
    BYTE *payload_ptr = NULL;
    ULONG payload_len = 0;
    BOOL update_send_closed = FALSE;
    BOOL update_frag_state = FALSE;
    enum ws_frag_state next_frag_state = WS_FRAG_NONE;
    HRESULT hr = S_OK;

    EnterCriticalSection(&session->send_lock);

    if (session->aborted)
    {
        hr = E_ILLEGAL_METHOD_CALL;
        goto done;
    }

    if (bt >= 0x80000000u && bt <= 0x80000006u)
    {
        switch (buffer_type)
        {
        case WEB_SOCKET_PING_PONG_BUFFER_TYPE:
            if (buffer)
            {
                hr = E_INVALIDARG;
                goto done;
            }
            fin = 1;
            opcode = 9;
            is_keepalive_ping = TRUE;
            payload_ptr = session->ping_buf;
            payload_len = 4;
            break;

        case WEB_SOCKET_UNSOLICITED_PONG_BUFFER_TYPE:
            if (buffer)
            {
                hr = E_INVALIDARG;
                goto done;
            }
            fin = 1;
            opcode = 10;
            payload_ptr = NULL;
            payload_len = 0;
            break;

        case WEB_SOCKET_CLOSE_BUFFER_TYPE:
            if (session->send_closed)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            fin = 1;
            opcode = 8;
            if (buffer)
            {
                if (!buffer->CloseStatus.pbReason && buffer->CloseStatus.ulReasonLength != 0)
                {
                    hr = E_INVALID_PROTOCOL_FORMAT;
                    goto done;
                }
                if (buffer->CloseStatus.ulReasonLength > WEB_SOCKET_MAX_CLOSE_REASON_LENGTH)
                {
                    hr = E_INVALID_PROTOCOL_FORMAT;
                    goto done;
                }
                if (buffer->CloseStatus.usStatus == WEB_SOCKET_EMPTY_CLOSE_STATUS)
                {
                    if (buffer->CloseStatus.pbReason || buffer->CloseStatus.ulReasonLength != 0)
                    {
                        hr = E_INVALID_PROTOCOL_FORMAT;
                        goto done;
                    }
                }
                else
                {
                    if (!is_valid_wire_close_status(buffer->CloseStatus.usStatus))
                    {
                        hr = E_INVALID_PROTOCOL_FORMAT;
                        goto done;
                    }
                    has_close_status = TRUE;
                    close_status = buffer->CloseStatus.usStatus;
                    payload_ptr = buffer->CloseStatus.pbReason;
                    payload_len = buffer->CloseStatus.ulReasonLength;
                }
            }
            update_send_closed = TRUE;
            break;

        case WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE:
        case WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE:
            if (session->send_closed)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            if (buffer && !buffer->Data.pbBuffer && buffer->Data.ulBufferLength != 0)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            if (session->send_frag_state == WS_FRAG_BINARY || session->send_frag_state == WS_FRAG_RAW)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            opcode = (session->send_frag_state == WS_FRAG_UTF8) ? 0 : 1;
            fin = (buffer_type == WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) ? 1 : 0;
            if (buffer)
            {
                payload_ptr = buffer->Data.pbBuffer;
                payload_len = buffer->Data.ulBufferLength;
            }
            update_frag_state = TRUE;
            next_frag_state = fin ? WS_FRAG_NONE : WS_FRAG_UTF8;
            break;

        case WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE:
        case WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE:
            if (session->send_closed)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            if (buffer && !buffer->Data.pbBuffer && buffer->Data.ulBufferLength != 0)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            if (session->send_frag_state == WS_FRAG_UTF8 || session->send_frag_state == WS_FRAG_RAW)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            opcode = (session->send_frag_state == WS_FRAG_BINARY) ? 0 : 2;
            fin = (buffer_type == WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) ? 1 : 0;
            if (buffer)
            {
                payload_ptr = buffer->Data.pbBuffer;
                payload_len = buffer->Data.ulBufferLength;
            }
            update_frag_state = TRUE;
            next_frag_state = fin ? WS_FRAG_NONE : WS_FRAG_BINARY;
            break;

        default:
            hr = E_INVALIDARG;
            goto done;
        }
    }
    else if (bt <= 0x1ffu)
    {
        /* Raw / extension 9-bit buffer type: FIN(8) RSV(7..5) OPCODE(4..1) MASK(0) */
        if (bt & 0x001u)
        {
            hr = E_INVALIDARG;
            goto done;
        }
        fin = (bt >> 8) & 1;
        rsv = (bt >> 5) & 7;
        opcode = (bt >> 1) & 0xf;

        if (rsv == 0 && (opcode == 1 || opcode == 2 || opcode == 8 || opcode == 9 || opcode == 10))
        {
            hr = E_INVALID_PROTOCOL_FORMAT;
            goto done;
        }

        if (buffer && !buffer->Data.pbBuffer && buffer->Data.ulBufferLength != 0)
        {
            hr = E_INVALID_PROTOCOL_FORMAT;
            goto done;
        }
        if (buffer)
        {
            payload_ptr = buffer->Data.pbBuffer;
            payload_len = buffer->Data.ulBufferLength;
        }

        if (opcode & 0x8)
        {
            if (!fin || payload_len > 125)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            if (opcode == 8)
            {
                if (session->send_closed)
                {
                    hr = E_INVALID_PROTOCOL_FORMAT;
                    goto done;
                }
                update_send_closed = TRUE;
            }
        }
        else
        {
            if (session->send_closed)
            {
                hr = E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
            if (opcode == 0)
            {
                if (session->send_frag_state == WS_FRAG_NONE)
                {
                    hr = E_INVALID_PROTOCOL_FORMAT;
                    goto done;
                }
                if (fin)
                {
                    update_frag_state = TRUE;
                    next_frag_state = WS_FRAG_NONE;
                }
            }
            else
            {
                if (session->send_frag_state != WS_FRAG_NONE)
                {
                    hr = E_INVALID_PROTOCOL_FORMAT;
                    goto done;
                }
                if (!fin)
                {
                    update_frag_state = TRUE;
                    next_frag_state = WS_FRAG_RAW;
                }
            }
        }
    }
    else
    {
        hr = E_INVALIDARG;
        goto done;
    }

    op = calloc(1, sizeof(*op));
    if (!op)
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }

    op->context = context;
    op->state = WS_SEND_OP_QUEUED;
    op->fin = fin;
    op->rsv = rsv;
    op->opcode = opcode;
    op->has_close_status = has_close_status;
    op->close_status = close_status;
    op->is_keepalive_ping = is_keepalive_ping;
    op->payload_ptr = payload_ptr;
    op->payload_len = payload_len;

    if (update_send_closed)
        session->send_closed = TRUE;
    if (update_frag_state)
        session->send_frag_state = next_frag_state;

    list_add_tail(&session->app_send_queue, &op->entry);

done:
    LeaveCriticalSection(&session->send_lock);
    return hr;
}

HRESULT ws_session_receive(struct websocket_session *session,
                           WEB_SOCKET_BUFFER *buffer, PVOID context)
{
    struct ws_recv_op *op;
    HRESULT hr = S_OK;

    EnterCriticalSection(&session->recv_lock);

    if (session->aborted)
    {
        hr = E_ILLEGAL_METHOD_CALL;
        goto done;
    }

    if (buffer)
    {
        if (!buffer->Data.pbBuffer || buffer->Data.ulBufferLength < WEBSOCKET_MIN_RECV_BUF_SIZE)
        {
            hr = E_INVALIDARG;
            goto done;
        }
    }

    op = calloc(1, sizeof(*op));
    if (!op)
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }

    op->context = context;
    if (buffer)
    {
        op->has_buffer = TRUE;
        op->user_buf = *buffer;
    }

    list_add_tail(&session->app_recv_queue, &op->entry);

done:
    LeaveCriticalSection(&session->recv_lock);
    return hr;
}

/* Write RFC 6455 frame header into dst; returns number of header bytes written (2..14). */
static HRESULT write_frame_header(struct websocket_session *session, struct ws_send_op *op,
                                  BYTE *dst, ULONG *out_hdr_len)
{
    ULONGLONG wire_len = (ULONGLONG)op->payload_len + (op->has_close_status ? 2 : 0);
    ULONG pos = 0;

    dst[pos++] = (BYTE)((op->fin << 7) | (op->rsv << 4) | (op->opcode & 0x0f));

    if (wire_len <= 125)
    {
        dst[pos++] = (BYTE)((session->is_client ? 0x80 : 0x00) | (BYTE)wire_len);
    }
    else if (wire_len <= 0xffff)
    {
        dst[pos++] = (BYTE)((session->is_client ? 0x80 : 0x00) | 126);
        dst[pos++] = (BYTE)(wire_len >> 8);
        dst[pos++] = (BYTE)(wire_len & 0xff);
    }
    else
    {
        dst[pos++] = (BYTE)((session->is_client ? 0x80 : 0x00) | 127);
        dst[pos++] = (BYTE)(wire_len >> 56);
        dst[pos++] = (BYTE)(wire_len >> 48);
        dst[pos++] = (BYTE)(wire_len >> 40);
        dst[pos++] = (BYTE)(wire_len >> 32);
        dst[pos++] = (BYTE)(wire_len >> 24);
        dst[pos++] = (BYTE)(wire_len >> 16);
        dst[pos++] = (BYTE)(wire_len >> 8);
        dst[pos++] = (BYTE)(wire_len & 0xff);
    }

    if (session->is_client)
    {
        if (session->disable_masking)
        {
            memset(op->mask_key, 0, 4);
        }
        else
        {
            NTSTATUS status = BCryptGenRandom(NULL, op->mask_key, 4, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
            if (!BCRYPT_SUCCESS(status))
                return HRESULT_FROM_NT(status);
        }
        memcpy(dst + pos, op->mask_key, 4);
        pos += 4;
    }

    *out_hdr_len = pos;
    return S_OK;
}

/* Frame next SEND_TO_NETWORK chunk for op (caller holds send_lock). */
static HRESULT frame_send_op_locked(struct websocket_session *session, struct ws_send_op *op,
                                    ULONG max_buffers, WEB_SOCKET_BUFFER *data_buffers,
                                    ULONG *data_buffer_count)
{
    HRESULT hr;

    if (session->is_client && !session->disable_masking)
    {
        ULONG pos = 0;
        ULONG avail, chunk, i;

        if (!op->header_sent)
        {
            hr = write_frame_header(session, op, session->send_buf, &pos);
            if (FAILED(hr))
                return hr;
            op->header_sent = TRUE;
            if (op->is_keepalive_ping)
                InterlockedIncrement(&session->pending_keepalive_pings);
        }

        if (op->has_close_status && !op->close_status_sent)
        {
            session->send_buf[pos++] = (BYTE)(op->close_status >> 8) ^ op->mask_key[op->mask_offset & 3];
            op->mask_offset++;
            session->send_buf[pos++] = (BYTE)(op->close_status & 0xff) ^ op->mask_key[op->mask_offset & 3];
            op->mask_offset++;
            op->close_status_sent = TRUE;
        }

        avail = session->send_buf_size - pos;
        chunk = op->payload_len - op->payload_offset;
        if (chunk > avail)
            chunk = avail;

        for (i = 0; i < chunk; i++)
        {
            session->send_buf[pos + i] =
                op->payload_ptr[op->payload_offset + i] ^ op->mask_key[(op->mask_offset + i) & 3];
        }
        pos += chunk;
        op->payload_offset += chunk;
        op->mask_offset += chunk;

        data_buffers[0].Data.pbBuffer = session->send_buf;
        data_buffers[0].Data.ulBufferLength = pos;
        *data_buffer_count = 1;

        if (op->payload_offset == op->payload_len && (!op->has_close_status || op->close_status_sent))
            op->fully_framed = TRUE;
    }
    else
    {
        /* Zero-copy scatter-gather mode (server or client with DISABLE_MASKING) */
        if (!op->header_sent)
        {
            ULONG hdr_bytes = 0;

            hr = write_frame_header(session, op, session->send_buf, &hdr_bytes);
            if (FAILED(hr))
                return hr;
            op->header_sent = TRUE;
            if (op->is_keepalive_ping)
                InterlockedIncrement(&session->pending_keepalive_pings);

            if (op->has_close_status)
            {
                session->send_buf[hdr_bytes++] = (BYTE)(op->close_status >> 8);
                session->send_buf[hdr_bytes++] = (BYTE)(op->close_status & 0xff);
                op->close_status_sent = TRUE;
            }

            data_buffers[0].Data.pbBuffer = session->send_buf;
            data_buffers[0].Data.ulBufferLength = hdr_bytes;

            if (op->payload_len == 0)
            {
                *data_buffer_count = 1;
                op->fully_framed = TRUE;
            }
            else if (max_buffers >= 2)
            {
                data_buffers[1].Data.pbBuffer = op->payload_ptr;
                data_buffers[1].Data.ulBufferLength = op->payload_len;
                *data_buffer_count = 2;
                op->payload_offset = op->payload_len;
                op->fully_framed = TRUE;
            }
            else
            {
                *data_buffer_count = 1;
                op->fully_framed = FALSE;
            }
        }
        else
        {
            data_buffers[0].Data.pbBuffer = op->payload_ptr + op->payload_offset;
            data_buffers[0].Data.ulBufferLength = op->payload_len - op->payload_offset;
            *data_buffer_count = 1;
            op->payload_offset = op->payload_len;
            op->fully_framed = TRUE;
        }
    }

    op->state = WS_SEND_OP_FRAMING;
    return S_OK;
}

/* Dispatch an automatic PONG if one is queued or active and send_in_flight == 0 (caller holds send_lock). */
static HRESULT try_dispatch_internal_pong_locked(struct websocket_session *session,
                                                 ULONG max_buffers,
                                                 WEB_SOCKET_BUFFER *data_buffers,
                                                 ULONG *data_buffer_count,
                                                 WEB_SOCKET_ACTION *action,
                                                 WEB_SOCKET_BUFFER_TYPE *buffer_type,
                                                 PVOID *app_context,
                                                 PVOID *action_context,
                                                 BOOL *dispatched)
{
    HRESULT hr;

    *dispatched = FALSE;
    if (session->aborted || session->send_in_flight)
        return S_OK;

    if (!session->pong_active)
    {
        if (!session->pong_queued)
            return S_OK;

        memset(&session->pong_op, 0, sizeof(session->pong_op));
        session->pong_op.fin = 1;
        session->pong_op.opcode = 10;
        session->pong_op.payload_ptr = session->pong_buf;
        session->pong_op.payload_len = session->pong_queued_len;
        session->pong_queued = FALSE;
        session->pong_active = TRUE;
    }

    hr = frame_send_op_locked(session, &session->pong_op, max_buffers,
                              data_buffers, data_buffer_count);
    if (FAILED(hr))
    {
        session->pong_active = FALSE;
        *dispatched = TRUE;
        return hr;
    }

    session->send_in_flight = TRUE;
    session->send_in_flight_action = WEB_SOCKET_SEND_TO_NETWORK_ACTION;
    session->send_in_flight_is_pong = TRUE;

    *action = WEB_SOCKET_SEND_TO_NETWORK_ACTION;
    *buffer_type = 0;
    if (app_context)
        *app_context = NULL;
    *action_context = &session->send_action_token;
    *dispatched = TRUE;
    return S_OK;
}

static HRESULT pump_send(struct websocket_session *session, ULONG max_buffers,
                         WEB_SOCKET_BUFFER *data_buffers, ULONG *data_buffer_count,
                         WEB_SOCKET_ACTION *action, WEB_SOCKET_BUFFER_TYPE *buffer_type,
                         PVOID *app_context, PVOID *action_context)
{
    struct list *head;
    struct ws_send_op *op;
    BOOL dispatched = FALSE;
    HRESULT hr = S_OK;

    EnterCriticalSection(&session->send_lock);

    if (session->send_in_flight)
        goto done;

    if (session->aborted)
    {
        head = list_head(&session->app_send_queue);
        if (!head)
            goto done;

        op = LIST_ENTRY(head, struct ws_send_op, entry);
        session->send_in_flight = TRUE;
        session->send_in_flight_action = WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION;
        session->send_in_flight_is_pong = FALSE;

        *action = WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION;
        *data_buffer_count = 0;
        *buffer_type = 0;
        if (app_context)
            *app_context = op->context;
        *action_context = &session->send_action_token;
        goto done;
    }

    /* High-priority internal PONG always preempts application sends */
    hr = try_dispatch_internal_pong_locked(session, max_buffers, data_buffers, data_buffer_count,
                                           action, buffer_type, app_context, action_context,
                                           &dispatched);
    if (dispatched)
        goto done;

    head = list_head(&session->app_send_queue);
    if (!head)
        goto done;

    op = LIST_ENTRY(head, struct ws_send_op, entry);

    if (op->state == WS_SEND_OP_READY_TO_COMPLETE)
    {
        session->send_in_flight = TRUE;
        session->send_in_flight_action = WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION;
        session->send_in_flight_is_pong = FALSE;

        *action = WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION;
        *data_buffer_count = 0;
        *buffer_type = 0;
        if (app_context)
            *app_context = op->context;
        *action_context = &session->send_action_token;
        goto done;
    }

    hr = frame_send_op_locked(session, op, max_buffers, data_buffers, data_buffer_count);
    if (FAILED(hr))
    {
        PVOID ctx = op->context;
        list_remove(&op->entry);
        free(op);

        *action = WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION;
        *data_buffer_count = 0;
        *buffer_type = 0;
        if (app_context)
            *app_context = ctx;
        *action_context = NULL;
        goto done;
    }

    session->send_in_flight = TRUE;
    session->send_in_flight_action = WEB_SOCKET_SEND_TO_NETWORK_ACTION;
    session->send_in_flight_is_pong = FALSE;

    *action = WEB_SOCKET_SEND_TO_NETWORK_ACTION;
    *buffer_type = 0;
    if (app_context)
        *app_context = op->context;
    *action_context = &session->send_action_token;

done:
    LeaveCriticalSection(&session->send_lock);
    return hr;
}

static void enqueue_auto_pong_locked(struct websocket_session *session,
                                     const BYTE *payload, ULONG len)
{
    if (session->aborted)
        return;

    if (session->pong_active)
    {
        if (len > 0)
            memcpy(session->deferred_pong_data, payload, len);
        session->deferred_pong_len = len;
        session->pong_deferred = TRUE;
    }
    else
    {
        if (len > 0)
            memcpy(session->pong_buf, payload, len);
        session->pong_queued_len = len;
        session->pong_queued = TRUE;
    }
}

static HRESULT fail_recv_op_locked(struct websocket_session *session, struct ws_recv_op *op,
                                   HRESULT hr, WEB_SOCKET_ACTION *action,
                                   ULONG *data_buffer_count, WEB_SOCKET_BUFFER_TYPE *buffer_type,
                                   PVOID *app_context, PVOID *action_context)
{
    PVOID ctx = op->context;

    session->recv_error = TRUE;
    list_remove(&op->entry);
    free(op);

    *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
    *data_buffer_count = 0;
    *buffer_type = 0;
    if (app_context)
        *app_context = ctx;
    *action_context = NULL;
    return hr;
}

static void request_network_recv_locked(struct websocket_session *session, struct ws_recv_op *op,
                                        WEB_SOCKET_BUFFER *data_buffers, ULONG *data_buffer_count,
                                        WEB_SOCKET_ACTION *action,
                                        WEB_SOCKET_BUFFER_TYPE *buffer_type,
                                        PVOID *app_context, PVOID *action_context)
{
    ULONG unparsed = session->recv_end - session->recv_start;
    ULONG space;

    if (session->recv_start > 0)
    {
        if (unparsed > 0)
            memmove(session->recv_buf, session->recv_buf + session->recv_start, unparsed);
        session->recv_start = 0;
        session->recv_end = unparsed;
    }

    space = session->recv_buf_size - session->recv_end;
    session->recv_offered_space = space;
    session->recv_in_flight = TRUE;
    session->recv_in_flight_action = WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION;

    data_buffers[0].Data.pbBuffer = session->recv_buf + session->recv_end;
    data_buffers[0].Data.ulBufferLength = space;
    *data_buffer_count = 1;
    *action = WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION;
    *buffer_type = 0;
    if (app_context)
        *app_context = op->context;
    *action_context = &session->recv_action_token;
}

static void consume_recv_bytes_locked(struct websocket_session *session, ULONG n)
{
    session->recv_start += n;
    if (session->recv_start == session->recv_end)
    {
        session->recv_start = 0;
        session->recv_end = 0;
    }
}

static HRESULT pump_receive(struct websocket_session *session, ULONG max_buffers,
                            WEB_SOCKET_BUFFER *data_buffers, ULONG *data_buffer_count,
                            WEB_SOCKET_ACTION *action, WEB_SOCKET_BUFFER_TYPE *buffer_type,
                            PVOID *app_context, PVOID *action_context)
{
    struct list *head;
    struct ws_recv_op *op;
    HRESULT hr = S_OK;

    EnterCriticalSection(&session->recv_lock);

    if (session->recv_in_flight)
        goto done;

    if (session->aborted)
    {
        head = list_head(&session->app_recv_queue);
        if (!head)
            goto done;

        op = LIST_ENTRY(head, struct ws_recv_op, entry);
        session->recv_in_flight = TRUE;
        session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
        session->pending_recv_consume = 0;

        *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
        *data_buffer_count = 0;
        *buffer_type = 0;
        if (app_context)
            *app_context = op->context;
        *action_context = &session->recv_action_token;
        goto done;
    }

    /* If an automatic PONG is pending and send queue is idle, dispatch it immediately */
    {
        BOOL dispatched = FALSE;
        EnterCriticalSection(&session->send_lock);
        hr = try_dispatch_internal_pong_locked(session, max_buffers, data_buffers, data_buffer_count,
                                               action, buffer_type, app_context, action_context,
                                               &dispatched);
        LeaveCriticalSection(&session->send_lock);
        if (dispatched)
            goto done;
    }

    head = list_head(&session->app_recv_queue);
    if (!head)
        goto done;

    op = LIST_ENTRY(head, struct ws_recv_op, entry);

    if (session->recv_error)
    {
        hr = fail_recv_op_locked(session, op, E_ILLEGAL_METHOD_CALL, action,
                                 data_buffer_count, buffer_type, app_context, action_context);
        goto done;
    }

    if (session->recv_poisoned)
    {
        session->recv_poisoned = FALSE;
        hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                 data_buffer_count, buffer_type, app_context, action_context);
        goto done;
    }

    for (;;)
    {
        ULONG avail = session->recv_end - session->recv_start;

        if (session->parse_phase == WS_PARSE_HEADER)
        {
            const BYTE *p;
            BYTE b0, b1, fin, rsv, opcode, masked, len7;
            ULONG hdr_len;
            ULONGLONG payload_len;
            BYTE mask_key[4] = { 0, 0, 0, 0 };

            if (avail < 2)
            {
                request_network_recv_locked(session, op, data_buffers, data_buffer_count,
                                            action, buffer_type, app_context, action_context);
                goto done;
            }

            p = session->recv_buf + session->recv_start;
            b0 = p[0];
            b1 = p[1];
            fin = (b0 >> 7) & 1;
            rsv = (b0 >> 4) & 7;
            opcode = b0 & 0x0f;
            masked = (b1 >> 7) & 1;
            len7 = b1 & 0x7f;

            hdr_len = 2 + (len7 == 126 ? 2 : len7 == 127 ? 8 : 0) + (masked ? 4 : 0);
            if (avail < hdr_len)
            {
                request_network_recv_locked(session, op, data_buffers, data_buffer_count,
                                            action, buffer_type, app_context, action_context);
                goto done;
            }

            /* Masking enforcement */
            if (session->is_client)
            {
                if (masked)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
            }
            else if (!session->disable_masking)
            {
                if (!masked)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
            }

            /* Decode & validate minimal payload length */
            p += 2;
            if (len7 <= 125)
            {
                payload_len = len7;
            }
            else if (len7 == 126)
            {
                payload_len = ((ULONGLONG)p[0] << 8) | p[1];
                if (payload_len < 126)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
                p += 2;
            }
            else
            {
                if (p[0] & 0x80)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
                payload_len = ((ULONGLONG)p[0] << 56) | ((ULONGLONG)p[1] << 48) |
                              ((ULONGLONG)p[2] << 40) | ((ULONGLONG)p[3] << 32) |
                              ((ULONGLONG)p[4] << 24) | ((ULONGLONG)p[5] << 16) |
                              ((ULONGLONG)p[6] << 8)  | p[7];
                if (payload_len < 65536)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
                p += 8;
            }

            if (masked)
                memcpy(mask_key, p, 4);

            /* Control frames (opcodes 8..15) */
            if (opcode & 0x8)
            {
                ULONG plen, i;
                BYTE *ctrl_payload;

                if (!fin || payload_len > 125)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }

                if (opcode == 8 && session->recv_closed)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_OPERATION, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }

                plen = (ULONG)payload_len;
                if (avail < hdr_len + plen)
                {
                    request_network_recv_locked(session, op, data_buffers, data_buffer_count,
                                                action, buffer_type, app_context, action_context);
                    goto done;
                }

                consume_recv_bytes_locked(session, hdr_len);
                ctrl_payload = session->recv_buf + session->recv_start;
                if (masked)
                {
                    for (i = 0; i < plen; i++)
                        ctrl_payload[i] ^= mask_key[i & 3];
                }

                /* Raw/extension control frames (any RSV bit set or opcodes 11..15) */
                if (rsv != 0 || opcode >= 11)
                {
                    UINT raw_type = ((UINT)b0 << 1) | (b1 >> 7);

                    if (plen == 0)
                    {
                        data_buffers[0].Data.pbBuffer = op->has_buffer ? op->user_buf.Data.pbBuffer : NULL;
                        data_buffers[0].Data.ulBufferLength = 0;
                        session->pending_recv_consume = 0;
                    }
                    else if (op->has_buffer)
                    {
                        memcpy(op->user_buf.Data.pbBuffer, ctrl_payload, plen);
                        data_buffers[0].Data.pbBuffer = op->user_buf.Data.pbBuffer;
                        data_buffers[0].Data.ulBufferLength = plen;
                        consume_recv_bytes_locked(session, plen);
                        session->pending_recv_consume = 0;
                    }
                    else
                    {
                        data_buffers[0].Data.pbBuffer = ctrl_payload;
                        data_buffers[0].Data.ulBufferLength = plen;
                        session->pending_recv_consume = plen;
                    }

                    session->recv_in_flight = TRUE;
                    session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                    *data_buffer_count = 1;
                    *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                    *buffer_type = (WEB_SOCKET_BUFFER_TYPE)raw_type;
                    if (app_context)
                        *app_context = op->context;
                    *action_context = &session->recv_action_token;
                    goto done;
                }

                if (opcode == 8) /* Close */
                {
                    session->recv_closed = TRUE;

                    if (plen == 1)
                    {
                        hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                                 data_buffer_count, buffer_type, app_context, action_context);
                        goto done;
                    }

                    if (plen == 0)
                    {
                        data_buffers[0].CloseStatus.pbReason = NULL;
                        data_buffers[0].CloseStatus.ulReasonLength = 0;
                        data_buffers[0].CloseStatus.usStatus = WEB_SOCKET_EMPTY_CLOSE_STATUS;
                        session->pending_recv_consume = 0;
                    }
                    else
                    {
                        USHORT status = ((USHORT)ctrl_payload[0] << 8) | ctrl_payload[1];
                        ULONG reason_len = plen - 2;

                        if (!is_valid_wire_close_status(status))
                        {
                            hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                                     data_buffer_count, buffer_type, app_context, action_context);
                            goto done;
                        }

                        if (!session->disable_utf8_verification && reason_len > 0)
                        {
                            struct utf8_state utf8;
                            utf8_reset(&utf8);
                            if (!utf8_validate(&utf8, ctrl_payload + 2, reason_len) || utf8.remaining != 0)
                            {
                                hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                                         data_buffer_count, buffer_type, app_context, action_context);
                                goto done;
                            }
                        }

                        data_buffers[0].CloseStatus.usStatus = status;
                        data_buffers[0].CloseStatus.ulReasonLength = reason_len;

                        if (reason_len == 0)
                        {
                            data_buffers[0].CloseStatus.pbReason = NULL;
                            consume_recv_bytes_locked(session, plen);
                            session->pending_recv_consume = 0;
                        }
                        else if (op->has_buffer)
                        {
                            memcpy(op->user_buf.Data.pbBuffer, ctrl_payload + 2, reason_len);
                            data_buffers[0].CloseStatus.pbReason = op->user_buf.Data.pbBuffer;
                            consume_recv_bytes_locked(session, plen);
                            session->pending_recv_consume = 0;
                        }
                        else
                        {
                            data_buffers[0].CloseStatus.pbReason = ctrl_payload + 2;
                            session->pending_recv_consume = plen;
                        }
                    }

                    session->recv_in_flight = TRUE;
                    session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                    *data_buffer_count = 1;
                    *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                    *buffer_type = WEB_SOCKET_CLOSE_BUFFER_TYPE;
                    if (app_context)
                        *app_context = op->context;
                    *action_context = &session->recv_action_token;
                    goto done;
                }

                if (opcode == 9) /* Ping */
                {
                    BOOL dispatched = FALSE;

                    EnterCriticalSection(&session->send_lock);
                    enqueue_auto_pong_locked(session, ctrl_payload, plen);
                    consume_recv_bytes_locked(session, plen);
                    hr = try_dispatch_internal_pong_locked(session, max_buffers, data_buffers,
                                                           data_buffer_count, action, buffer_type,
                                                           app_context, action_context, &dispatched);
                    LeaveCriticalSection(&session->send_lock);

                    if (dispatched)
                        goto done;
                    continue;
                }

                if (opcode == 10) /* Pong */
                {
                    BOOL matched = FALSE;

                    if (plen == 4 && memcmp(ctrl_payload, session->ping_buf, 4) == 0)
                    {
                        LONG cur;
                        for (;;)
                        {
                            cur = InterlockedCompareExchange(&session->pending_keepalive_pings, 0, 0);
                            if (cur <= 0)
                                break;
                            if (InterlockedCompareExchange(&session->pending_keepalive_pings, cur - 1, cur) == cur)
                            {
                                matched = TRUE;
                                break;
                            }
                        }
                    }

                    consume_recv_bytes_locked(session, plen);

                    if (matched)
                    {
                        session->recv_in_flight = TRUE;
                        session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                        session->pending_recv_consume = 0;

                        data_buffers[0].Data.pbBuffer = NULL;
                        data_buffers[0].Data.ulBufferLength = 0;
                        *data_buffer_count = 1;
                        *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                        *buffer_type = WEB_SOCKET_PING_PONG_BUFFER_TYPE;
                        if (app_context)
                            *app_context = op->context;
                        *action_context = &session->recv_action_token;
                        goto done;
                    }
                    continue;
                }
            }

            /* Data frames (opcodes 0..7) */
            if (session->recv_closed)
            {
                hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_OPERATION, action,
                                         data_buffer_count, buffer_type, app_context, action_context);
                goto done;
            }

            if (opcode == 0)
            {
                if (session->recv_msg_type == WS_FRAG_NONE)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
                if (session->recv_msg_type == WS_FRAG_RAW)
                {
                    session->cur_is_raw = TRUE;
                    session->cur_raw_type = ((UINT)b0 << 1) | (b1 >> 7);
                    session->cur_delivered_first_chunk = TRUE;
                }
                else if (rsv != 0)
                {
                    session->cur_is_raw = TRUE;
                    session->cur_raw_type = ((UINT)b0 << 1) | (b1 >> 7);
                    session->cur_delivered_first_chunk = FALSE;
                }
                else
                {
                    session->cur_is_raw = FALSE;
                }
            }
            else
            {
                if (session->recv_msg_type != WS_FRAG_NONE)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
                if (rsv == 0 && opcode == 1)
                {
                    session->cur_is_raw = FALSE;
                    session->recv_msg_type = WS_FRAG_UTF8;
                    utf8_reset(&session->recv_utf8);
                }
                else if (rsv == 0 && opcode == 2)
                {
                    session->cur_is_raw = FALSE;
                    session->recv_msg_type = WS_FRAG_BINARY;
                }
                else
                {
                    session->cur_is_raw = TRUE;
                    session->cur_raw_type = ((UINT)b0 << 1) | (b1 >> 7);
                    session->cur_delivered_first_chunk = FALSE;
                    session->recv_msg_type = WS_FRAG_RAW;
                }
            }

            consume_recv_bytes_locked(session, hdr_len);
            session->cur_fin = fin;
            session->cur_rsv = rsv;
            session->cur_opcode = opcode;
            session->cur_masked = masked;
            memcpy(session->cur_mask_key, mask_key, 4);
            session->cur_payload_len = payload_len;
            session->cur_payload_pos = 0;
            session->parse_phase = WS_PARSE_PAYLOAD;
            avail = session->recv_end - session->recv_start;
        }

        /* WS_PARSE_PAYLOAD */
        if (session->cur_payload_len == 0)
        {
            WEB_SOCKET_BUFFER_TYPE out_btype;

            session->parse_phase = WS_PARSE_HEADER;

            if (session->cur_is_raw)
            {
                if (!session->cur_delivered_first_chunk)
                {
                    out_btype = (WEB_SOCKET_BUFFER_TYPE)(session->cur_fin ? session->cur_raw_type
                                                         : (session->cur_raw_type & ~0x100u));
                    session->cur_delivered_first_chunk = TRUE;
                }
                else
                {
                    out_btype = (WEB_SOCKET_BUFFER_TYPE)(session->cur_fin ? 0x100u : 0x000u);
                }

                if (session->cur_fin)
                    session->recv_msg_type = WS_FRAG_NONE;

                session->recv_in_flight = TRUE;
                session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                session->pending_recv_consume = 0;

                data_buffers[0].Data.pbBuffer = op->has_buffer ? op->user_buf.Data.pbBuffer : NULL;
                data_buffers[0].Data.ulBufferLength = 0;
                *data_buffer_count = 1;
                *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
                *buffer_type = out_btype;
                if (app_context)
                    *app_context = op->context;
                *action_context = &session->recv_action_token;
                goto done;
            }

            /* Standard 0-byte non-final fragment: consume and keep parsing */
            if (!session->cur_fin)
                continue;

            /* Standard 0-byte final frame: finish UTF-8 check & deliver 0-byte message */
            if (session->recv_msg_type == WS_FRAG_UTF8 && !session->disable_utf8_verification)
            {
                if (session->recv_utf8.remaining != 0)
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
            }

            out_btype = (session->recv_msg_type == WS_FRAG_UTF8)
                        ? WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE
                        : WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
            session->recv_msg_type = WS_FRAG_NONE;

            session->recv_in_flight = TRUE;
            session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
            session->pending_recv_consume = 0;

            data_buffers[0].Data.pbBuffer = op->has_buffer ? op->user_buf.Data.pbBuffer : NULL;
            data_buffers[0].Data.ulBufferLength = 0;
            *data_buffer_count = 1;
            *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
            *buffer_type = out_btype;
            if (app_context)
                *app_context = op->context;
            *action_context = &session->recv_action_token;
            goto done;
        }

        if (avail == 0)
        {
            request_network_recv_locked(session, op, data_buffers, data_buffer_count,
                                        action, buffer_type, app_context, action_context);
            goto done;
        }

        {
            ULONGLONG rem = session->cur_payload_len - session->cur_payload_pos;
            ULONG chunk = (avail < rem) ? avail : (ULONG)rem;
            BYTE *src = session->recv_buf + session->recv_start;
            BYTE *out_ptr;
            ULONG i;
            BOOL frame_done, msg_done;
            WEB_SOCKET_BUFFER_TYPE out_btype;

            if (op->has_buffer && chunk > op->user_buf.Data.ulBufferLength)
                chunk = op->user_buf.Data.ulBufferLength;

            if (op->has_buffer)
            {
                out_ptr = op->user_buf.Data.pbBuffer;
                if (session->cur_masked)
                {
                    for (i = 0; i < chunk; i++)
                        out_ptr[i] = src[i] ^ session->cur_mask_key[(session->cur_payload_pos + i) & 3];
                }
                else
                {
                    memcpy(out_ptr, src, chunk);
                }
            }
            else
            {
                out_ptr = src;
                if (session->cur_masked)
                {
                    for (i = 0; i < chunk; i++)
                        out_ptr[i] ^= session->cur_mask_key[(session->cur_payload_pos + i) & 3];
                }
            }

            session->cur_payload_pos += chunk;
            frame_done = (session->cur_payload_pos == session->cur_payload_len);
            msg_done = (frame_done && session->cur_fin);

            if (!session->cur_is_raw && session->recv_msg_type == WS_FRAG_UTF8 &&
                !session->disable_utf8_verification)
            {
                if (!utf8_validate(&session->recv_utf8, out_ptr, chunk) ||
                    (msg_done && session->recv_utf8.remaining != 0))
                {
                    hr = fail_recv_op_locked(session, op, E_INVALID_PROTOCOL_FORMAT, action,
                                             data_buffer_count, buffer_type, app_context, action_context);
                    goto done;
                }
            }

            if (session->cur_is_raw)
            {
                if (!session->cur_delivered_first_chunk)
                {
                    out_btype = (WEB_SOCKET_BUFFER_TYPE)(msg_done ? session->cur_raw_type
                                                         : (session->cur_raw_type & ~0x100u));
                    session->cur_delivered_first_chunk = TRUE;
                }
                else
                {
                    out_btype = (WEB_SOCKET_BUFFER_TYPE)(msg_done ? 0x100u : 0x000u);
                }
            }
            else if (session->recv_msg_type == WS_FRAG_UTF8)
            {
                out_btype = msg_done ? WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE
                                     : WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE;
            }
            else
            {
                out_btype = msg_done ? WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE
                                     : WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE;
            }

            if (frame_done)
                session->parse_phase = WS_PARSE_HEADER;
            if (msg_done)
                session->recv_msg_type = WS_FRAG_NONE;

            if (op->has_buffer)
            {
                consume_recv_bytes_locked(session, chunk);
                session->pending_recv_consume = 0;
            }
            else
            {
                session->pending_recv_consume = chunk;
            }

            session->recv_in_flight = TRUE;
            session->recv_in_flight_action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;

            data_buffers[0].Data.pbBuffer = out_ptr;
            data_buffers[0].Data.ulBufferLength = chunk;
            *data_buffer_count = 1;
            *action = WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION;
            *buffer_type = out_btype;
            if (app_context)
                *app_context = op->context;
            *action_context = &session->recv_action_token;
            goto done;
        }
    }

done:
    LeaveCriticalSection(&session->recv_lock);
    return hr;
}

HRESULT ws_session_get_action(struct websocket_session *session,
                              WEB_SOCKET_ACTION_QUEUE action_queue,
                              WEB_SOCKET_BUFFER *data_buffers, ULONG *data_buffer_count,
                              WEB_SOCKET_ACTION *action, WEB_SOCKET_BUFFER_TYPE *buffer_type,
                              PVOID *app_context, PVOID *action_context)
{
    ULONG max_buffers;
    HRESULT hr = S_OK;

    if (action_queue == 0 || (action_queue & ~WEB_SOCKET_ALL_ACTION_QUEUE) != 0)
        return E_INVALIDARG;
    if (!data_buffers || !data_buffer_count || *data_buffer_count == 0 ||
        !action || !buffer_type || !action_context)
        return E_INVALIDARG;

    max_buffers = *data_buffer_count;
    *data_buffer_count = 0;
    *action = WEB_SOCKET_NO_ACTION;
    *buffer_type = 0;
    *action_context = NULL;

    /* Receive queue is always serviced before Send queue when ALL is requested */
    if (action_queue & WEB_SOCKET_RECEIVE_ACTION_QUEUE)
    {
        hr = pump_receive(session, max_buffers, data_buffers, data_buffer_count,
                          action, buffer_type, app_context, action_context);
        if (FAILED(hr) || *action != WEB_SOCKET_NO_ACTION)
            return hr;
    }

    if (action_queue & WEB_SOCKET_SEND_ACTION_QUEUE)
    {
        hr = pump_send(session, max_buffers, data_buffers, data_buffer_count,
                       action, buffer_type, app_context, action_context);
    }

    return hr;
}

void ws_session_complete_action(struct websocket_session *session,
                                PVOID action_context, ULONG bytes_transferred)
{
    if (action_context == &session->send_action_token)
    {
        EnterCriticalSection(&session->send_lock);

        if (session->send_in_flight)
        {
            if (session->send_in_flight_action == WEB_SOCKET_SEND_TO_NETWORK_ACTION)
            {
                if (session->send_in_flight_is_pong)
                {
                    if (session->pong_op.fully_framed || session->aborted)
                    {
                        session->pong_active = FALSE;
                        if (session->pong_deferred && !session->aborted)
                        {
                            if (session->deferred_pong_len > 0)
                                memcpy(session->pong_buf, session->deferred_pong_data,
                                       session->deferred_pong_len);
                            session->pong_queued_len = session->deferred_pong_len;
                            session->pong_queued = TRUE;
                            session->pong_deferred = FALSE;
                        }
                    }
                }
                else
                {
                    struct list *head = list_head(&session->app_send_queue);
                    if (head)
                    {
                        struct ws_send_op *op = LIST_ENTRY(head, struct ws_send_op, entry);
                        if (op->fully_framed)
                            op->state = WS_SEND_OP_READY_TO_COMPLETE;
                    }
                }
            }
            else if (session->send_in_flight_action == WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION)
            {
                struct list *head = list_head(&session->app_send_queue);
                if (head)
                {
                    struct ws_send_op *op = LIST_ENTRY(head, struct ws_send_op, entry);
                    list_remove(&op->entry);
                    free(op);
                }
            }

            session->send_in_flight = FALSE;
            session->send_in_flight_action = WEB_SOCKET_NO_ACTION;
            session->send_in_flight_is_pong = FALSE;
        }

        LeaveCriticalSection(&session->send_lock);
    }
    else if (action_context == &session->recv_action_token)
    {
        EnterCriticalSection(&session->recv_lock);

        if (session->recv_in_flight)
        {
            if (session->recv_in_flight_action == WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION)
            {
                if (bytes_transferred > session->recv_offered_space)
                    session->recv_poisoned = TRUE;
                else
                    session->recv_end += bytes_transferred;
                session->recv_offered_space = 0;
            }
            else if (session->recv_in_flight_action == WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION)
            {
                struct list *head = list_head(&session->app_recv_queue);
                if (session->pending_recv_consume > 0)
                {
                    consume_recv_bytes_locked(session, session->pending_recv_consume);
                    session->pending_recv_consume = 0;
                }
                if (head)
                {
                    struct ws_recv_op *op = LIST_ENTRY(head, struct ws_recv_op, entry);
                    list_remove(&op->entry);
                    free(op);
                }
            }

            session->recv_in_flight = FALSE;
            session->recv_in_flight_action = WEB_SOCKET_NO_ACTION;
        }

        LeaveCriticalSection(&session->recv_lock);
    }
    else
    {
        WARN("unknown action context %p\n", action_context);
    }
}
