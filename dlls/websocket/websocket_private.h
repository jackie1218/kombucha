/*
 * WebSocket Protocol Component - internal definitions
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

#ifndef __WINE_WEBSOCKET_PRIVATE_H
#define __WINE_WEBSOCKET_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "bcrypt.h"
#include "websocket.h"
#include "wine/debug.h"
#include "wine/list.h"

#define WEBSOCKET_HANDLE_SIGNATURE 0x57534844 /* 'WSHD' */

#define WEBSOCKET_MIN_RECV_BUF_SIZE  256
#define WEBSOCKET_MIN_SEND_BUF_SIZE  16
#define WEBSOCKET_DEFAULT_BUF_SIZE   4096
#define WEBSOCKET_PING_BUF_SIZE      16
#define WEBSOCKET_PONG_BUF_SIZE      128

#define WEBSOCKET_KEY_LEN            24
#define WEBSOCKET_ACCEPT_LEN         28

enum websocket_state
{
    WS_STATE_CLIENT_CREATED = 0,
    WS_STATE_CLIENT_HANDSHAKE_BEGUN,
    WS_STATE_SERVER_CREATED,
    WS_STATE_SERVER_HANDSHAKE_BEGUN,
    WS_STATE_READY,
};

struct ws_string
{
    char *ptr;
    ULONG len;
};

struct websocket_handshake
{
    WEB_SOCKET_HTTP_HEADER *headers;
    ULONG header_count;

    /* Client handshake state */
    char client_key[WEBSOCKET_KEY_LEN + 1];
    struct ws_string *offered_subprotocols;
    ULONG offered_subprotocol_count;
    struct ws_string *offered_extensions;
    ULONG offered_extension_count;

    /* Owned dynamic value buffers for synthesized headers */
    char *joined_subprotocols;
    char *joined_extensions;

    /* Server handshake state */
    char server_accept[WEBSOCKET_ACCEPT_LEN + 1];
    char *server_subprotocol;
};

struct utf8_state
{
    unsigned char remaining;
    unsigned char min_cont;
    unsigned char max_cont;
};

enum ws_frag_state
{
    WS_FRAG_NONE = 0,
    WS_FRAG_UTF8,
    WS_FRAG_BINARY,
    WS_FRAG_RAW,
};

enum ws_send_op_state
{
    WS_SEND_OP_QUEUED = 0,
    WS_SEND_OP_FRAMING,
    WS_SEND_OP_READY_TO_COMPLETE,
};

struct ws_send_op
{
    struct list entry;
    PVOID context;
    enum ws_send_op_state state;
    BYTE fin;
    BYTE rsv;
    BYTE opcode;
    BOOL has_close_status;
    BOOL close_status_sent;
    USHORT close_status;
    BOOL is_keepalive_ping;
    BYTE *payload_ptr;
    ULONG payload_len;
    ULONG payload_offset;
    ULONG mask_offset;
    BYTE mask_key[4];
    BOOL header_sent;
    BOOL fully_framed;
};

struct ws_recv_op
{
    struct list entry;
    PVOID context;
    BOOL has_buffer;
    WEB_SOCKET_BUFFER user_buf;
};

enum ws_parse_phase
{
    WS_PARSE_HEADER = 0,
    WS_PARSE_PAYLOAD,
};

struct websocket_session
{
    BOOL is_client;
    BOOL disable_masking;
    BOOL disable_utf8_verification;

    BYTE *buffer;
    BOOL owns_buffer;

    BYTE *recv_buf;
    ULONG recv_buf_size;
    BYTE *send_buf;
    ULONG send_buf_size;
    BYTE *pong_buf;
    BYTE *ping_buf;

    /* Action context tokens passed back to WebSocketCompleteAction */
    int send_action_token;
    int recv_action_token;

    /* Lock order (strict DAG): recv_lock -> send_lock */
    CRITICAL_SECTION recv_lock;
    CRITICAL_SECTION send_lock;

    BOOL aborted;

    /* Send queue state (protected by send_lock) */
    struct list app_send_queue;
    BOOL send_in_flight;
    WEB_SOCKET_ACTION send_in_flight_action;
    BOOL send_in_flight_is_pong;
    BOOL send_closed;
    enum ws_frag_state send_frag_state;

    /* Automatic PONG preemption & coalescing state (protected by send_lock) */
    BOOL pong_queued;
    ULONG pong_queued_len;
    BOOL pong_active;
    struct ws_send_op pong_op;
    BOOL pong_deferred;
    BYTE deferred_pong_data[WEBSOCKET_PONG_BUF_SIZE];
    ULONG deferred_pong_len;

    /* Keepalive ping counter (atomic across send/recv locks) */
    LONG pending_keepalive_pings;

    /* Receive queue & frame parser state (protected by recv_lock) */
    struct list app_recv_queue;
    BOOL recv_in_flight;
    WEB_SOCKET_ACTION recv_in_flight_action;
    BOOL recv_error;
    BOOL recv_poisoned;
    BOOL recv_closed;

    ULONG recv_start;
    ULONG recv_end;
    ULONG recv_offered_space;
    ULONG pending_recv_consume;

    enum ws_parse_phase parse_phase;
    BYTE cur_fin;
    BYTE cur_rsv;
    BYTE cur_opcode;
    BYTE cur_masked;
    BYTE cur_mask_key[4];
    ULONGLONG cur_payload_len;
    ULONGLONG cur_payload_pos;
    BOOL cur_is_raw;
    UINT cur_raw_type;
    BOOL cur_delivered_first_chunk;

    enum ws_frag_state recv_msg_type;
    struct utf8_state recv_utf8;
};

struct websocket_handle
{
    DWORD signature;
    BOOL is_client;
    enum websocket_state state;

    /* Configured properties (kept until READY) */
    ULONG recv_buf_size;
    ULONG send_buf_size;
    BOOL disable_masking;
    BOOL disable_utf8_verification;
    PVOID allocated_buffer;

    struct websocket_handshake *handshake;
    struct websocket_session *session;
};

struct websocket_handle *ws_validate_handle(WEB_SOCKET_HANDLE h);

void ws_handshake_free(struct websocket_handshake *hs);
HRESULT ws_begin_client_handshake(struct websocket_handle *handle,
    const PSTR *subprotocols, ULONG subprotocol_count,
    const PSTR *extensions, ULONG extension_count,
    const PWEB_SOCKET_HTTP_HEADER initial_headers, ULONG initial_header_count,
    PWEB_SOCKET_HTTP_HEADER *additional_headers, ULONG *additional_header_count);
HRESULT ws_end_client_handshake(struct websocket_handle *handle,
    const PWEB_SOCKET_HTTP_HEADER response_headers, ULONG response_header_count,
    ULONG *selected_extensions, ULONG *selected_extension_count,
    ULONG *selected_subprotocol);
HRESULT ws_begin_server_handshake(struct websocket_handle *handle,
    PCSTR subprotocol, const PCSTR *extensions, ULONG extension_count,
    const PWEB_SOCKET_HTTP_HEADER request_headers, ULONG request_header_count,
    PWEB_SOCKET_HTTP_HEADER *response_headers, ULONG *response_header_count);
HRESULT ws_end_server_handshake(struct websocket_handle *handle);

HRESULT ws_session_create(struct websocket_handle *handle);
void ws_session_destroy(struct websocket_session *session);
void ws_session_abort(struct websocket_session *session);
HRESULT ws_session_send(struct websocket_session *session,
    WEB_SOCKET_BUFFER_TYPE buffer_type, WEB_SOCKET_BUFFER *buffer, PVOID context);
HRESULT ws_session_receive(struct websocket_session *session,
    WEB_SOCKET_BUFFER *buffer, PVOID context);
HRESULT ws_session_get_action(struct websocket_session *session,
    WEB_SOCKET_ACTION_QUEUE action_queue,
    WEB_SOCKET_BUFFER *data_buffers, ULONG *data_buffer_count,
    WEB_SOCKET_ACTION *action, WEB_SOCKET_BUFFER_TYPE *buffer_type,
    PVOID *app_context, PVOID *action_context);
void ws_session_complete_action(struct websocket_session *session,
    PVOID action_context, ULONG bytes_transferred);

#endif /* __WINE_WEBSOCKET_PRIVATE_H */
