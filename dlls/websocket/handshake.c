/*
 * WebSocket Protocol Component - HTTP/1.1 Upgrade Handshake (RFC 6455)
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

static const char ws_guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

static const char base64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static const char hdr_sec_ws_key[]        = "Sec-WebSocket-Key";
static const char hdr_sec_ws_accept[]     = "Sec-WebSocket-Accept";
static const char hdr_connection[]        = "Connection";
static const char hdr_upgrade[]           = "Upgrade";
static const char hdr_sec_ws_version[]    = "Sec-WebSocket-Version";
static const char hdr_sec_ws_protocol[]   = "Sec-WebSocket-Protocol";
static const char hdr_sec_ws_extensions[] = "Sec-WebSocket-Extensions";
static const char hdr_host[]              = "Host";

static const char val_upgrade[]           = "Upgrade";
static const char val_websocket[]         = "websocket";
static const char val_version_13[]        = "13";

static unsigned char ascii_tolower(unsigned char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 'a';
    return c;
}

static BOOL ascii_iequal(const char *a, ULONG alen, const char *b, ULONG blen)
{
    ULONG i;

    if (alen != blen)
        return FALSE;
    for (i = 0; i < alen; i++)
    {
        if (ascii_tolower((unsigned char)a[i]) != ascii_tolower((unsigned char)b[i]))
            return FALSE;
    }
    return TRUE;
}

static BOOL is_http_ws(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/* RFC 7230 Section 3.2.6 tchar */
static BOOL is_tchar(unsigned char c)
{
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
        return TRUE;
    switch (c)
    {
    case '!': case '#': case '$': case '%': case '&':
    case '\'': case '*': case '+': case '-': case '.':
    case '^': case '_': case '`': case '|': case '~':
        return TRUE;
    default:
        return FALSE;
    }
}

/* HTTP LWS: optional CRLF followed by one or more SP/HTAB */
static void skip_lws(const char **pp, const char *end)
{
    const char *p = *pp;

    for (;;)
    {
        while (p < end && (*p == ' ' || *p == '\t'))
            p++;
        if (end - p >= 3 && p[0] == '\r' && p[1] == '\n' && (p[2] == ' ' || p[2] == '\t'))
        {
            p += 3;
            continue;
        }
        break;
    }

    *pp = p;
}

static BOOL parse_token(const char **pp, const char *end)
{
    const char *start = *pp;
    const char *p = start;

    while (p < end && is_tchar((unsigned char)*p))
        p++;

    if (p == start)
        return FALSE;

    *pp = p;
    return TRUE;
}

static BOOL parse_quoted_string(const char **pp, const char *end)
{
    const char *p = *pp;

    if (p >= end || *p != '"')
        return FALSE;
    p++;

    while (p < end)
    {
        unsigned char c = (unsigned char)*p;
        if (c == '"')
        {
            *pp = p + 1;
            return TRUE;
        }
        if (c == '\\')
        {
            p++;
            if (p >= end)
                return FALSE;
            p++;
            continue;
        }
        if (end - p >= 3 && p[0] == '\r' && p[1] == '\n' && (p[2] == ' ' || p[2] == '\t'))
        {
            skip_lws(&p, end);
            continue;
        }
        if ((c >= 0x20 && c <= 0x7e) || c == '\t')
        {
            p++;
            continue;
        }
        return FALSE;
    }

    return FALSE;
}

/* RFC 6455 Section 9.1:
 * extension = extension-token *( *LWS ";" *LWS param-token [ *LWS "=" *LWS ( token | quoted-string ) ] *LWS )
 */
static BOOL parse_extension_element(const char **pp, const char *end)
{
    const char *p = *pp;
    const char *elem_end;

    if (!parse_token(&p, end))
        return FALSE;
    elem_end = p;

    for (;;)
    {
        const char *q = p;
        skip_lws(&q, end);
        if (q >= end || *q != ';')
            break;

        q++;
        skip_lws(&q, end);
        if (!parse_token(&q, end))
            return FALSE;
        elem_end = q;

        p = q;
        skip_lws(&q, end);
        if (q < end && *q == '=')
        {
            q++;
            skip_lws(&q, end);
            if (q < end && *q == '"')
            {
                if (!parse_quoted_string(&q, end))
                    return FALSE;
            }
            else
            {
                if (!parse_token(&q, end))
                    return FALSE;
            }
            elem_end = q;
            p = q;
        }
        else
        {
            p = elem_end;
        }
    }

    *pp = elem_end;
    return TRUE;
}

typedef BOOL (*elem_parse_fn)(const char **pp, const char *end);
typedef HRESULT (*elem_cb_fn)(const char *elem, ULONG elem_len, void *ctx);

static HRESULT parse_comma_list(const char *str, ULONG len, ULONG max_elements,
                                elem_parse_fn elem_parser, elem_cb_fn cb, void *ctx)
{
    const char *p, *end;
    ULONG count = 0;
    BOOL saw_any = FALSE;

    if (len == 0 || !str)
        return E_INVALID_PROTOCOL_FORMAT;

    p = str;
    end = str + len;

    for (;;)
    {
        const char *elem_start;
        HRESULT hr;

        skip_lws(&p, end);
        if (p == end)
        {
            if (!saw_any)
                return E_INVALID_PROTOCOL_FORMAT;
            break;
        }

        if (*p == ',')
        {
            /* Empty element before comma: skip callback, still counts toward max_elements */
            count++;
            if (max_elements && count > max_elements)
                return E_INVALID_PROTOCOL_FORMAT;
            p++;
            skip_lws(&p, end);
            if (p == end)
                return E_INVALID_PROTOCOL_FORMAT; /* trailing comma */
            continue;
        }

        elem_start = p;
        if (!elem_parser(&p, end))
            return E_INVALID_PROTOCOL_FORMAT;

        count++;
        if (max_elements && count > max_elements)
            return E_INVALID_PROTOCOL_FORMAT;

        saw_any = TRUE;
        if (cb)
        {
            hr = cb(elem_start, (ULONG)(p - elem_start), ctx);
            if (FAILED(hr))
                return hr;
        }

        skip_lws(&p, end);
        if (p == end)
            break;

        if (*p == ',')
        {
            p++;
            skip_lws(&p, end);
            if (p == end)
                return E_INVALID_PROTOCOL_FORMAT; /* trailing comma */
            continue;
        }

        return E_INVALID_PROTOCOL_FORMAT;
    }

    return S_OK;
}

/* Extension equality: ASCII case-insensitive, ignores HTTP whitespace outside quotes,
 * unescapes backslash escapes inside quotes. */
static BOOL ext_next_char(const char **pp, const char *end, BOOL *in_quote, unsigned char *out)
{
    const char *p = *pp;

    while (p < end)
    {
        unsigned char c = (unsigned char)*p;
        if (!*in_quote)
        {
            if (is_http_ws(c))
            {
                p++;
                continue;
            }
            if (c == '"')
            {
                *in_quote = TRUE;
                *out = '"';
                *pp = p + 1;
                return TRUE;
            }
            *out = ascii_tolower(c);
            *pp = p + 1;
            return TRUE;
        }
        else
        {
            if (c == '"')
            {
                *in_quote = FALSE;
                *out = '"';
                *pp = p + 1;
                return TRUE;
            }
            if (c == '\\' && p + 1 < end)
            {
                p++;
                *out = ascii_tolower((unsigned char)*p);
                *pp = p + 1;
                return TRUE;
            }
            *out = ascii_tolower(c);
            *pp = p + 1;
            return TRUE;
        }
    }

    *pp = p;
    return FALSE;
}

static BOOL extension_equal(const char *a, ULONG alen, const char *b, ULONG blen)
{
    const char *pa = a, *enda = a + alen;
    const char *pb = b, *endb = b + blen;
    BOOL qa = FALSE, qb = FALSE;

    for (;;)
    {
        unsigned char ca = 0, cb = 0;
        BOOL ha = ext_next_char(&pa, enda, &qa, &ca);
        BOOL hb = ext_next_char(&pb, endb, &qb, &cb);

        if (ha != hb)
            return FALSE;
        if (!ha)
            return TRUE;
        if (ca != cb || qa != qb)
            return FALSE;
    }
}

static void base64_encode(const BYTE *in, ULONG in_len, char *out)
{
    ULONG i = 0, j = 0;

    while (i + 3 <= in_len)
    {
        UINT v = ((UINT)in[i] << 16) | ((UINT)in[i + 1] << 8) | in[i + 2];
        out[j++] = base64_alphabet[(v >> 18) & 0x3f];
        out[j++] = base64_alphabet[(v >> 12) & 0x3f];
        out[j++] = base64_alphabet[(v >> 6) & 0x3f];
        out[j++] = base64_alphabet[v & 0x3f];
        i += 3;
    }

    if (i + 1 == in_len)
    {
        UINT v = (UINT)in[i] << 16;
        out[j++] = base64_alphabet[(v >> 18) & 0x3f];
        out[j++] = base64_alphabet[(v >> 12) & 0x3f];
        out[j++] = '=';
        out[j++] = '=';
    }
    else if (i + 2 == in_len)
    {
        UINT v = ((UINT)in[i] << 16) | ((UINT)in[i + 1] << 8);
        out[j++] = base64_alphabet[(v >> 18) & 0x3f];
        out[j++] = base64_alphabet[(v >> 12) & 0x3f];
        out[j++] = base64_alphabet[(v >> 6) & 0x3f];
        out[j++] = '=';
    }

    out[j] = '\0';
}

static HRESULT generate_client_key(char out_key[WEBSOCKET_KEY_LEN + 1])
{
    BYTE rnd[16];
    NTSTATUS status;

    status = BCryptGenRandom(NULL, rnd, sizeof(rnd), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status))
        return HRESULT_FROM_NT(status);

    base64_encode(rnd, sizeof(rnd), out_key);
    return S_OK;
}

static HRESULT compute_accept_value(const char *key, ULONG key_len,
                                    char out_accept[WEBSOCKET_ACCEPT_LEN + 1])
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE digest[20];
    NTSTATUS status;

    status = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, NULL, 0);
    if (!BCRYPT_SUCCESS(status))
        return HRESULT_FROM_NT(status);

    status = BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0);
    if (!BCRYPT_SUCCESS(status))
        goto done;

    if (key_len > 0)
    {
        status = BCryptHashData(hash, (PUCHAR)key, key_len, 0);
        if (!BCRYPT_SUCCESS(status))
            goto done;
    }

    status = BCryptHashData(hash, (PUCHAR)ws_guid, sizeof(ws_guid) - 1, 0);
    if (!BCRYPT_SUCCESS(status))
        goto done;

    status = BCryptFinishHash(hash, digest, sizeof(digest), 0);
    if (!BCRYPT_SUCCESS(status))
        goto done;

    base64_encode(digest, sizeof(digest), out_accept);

done:
    if (hash)
        BCryptDestroyHash(hash);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    return BCRYPT_SUCCESS(status) ? S_OK : HRESULT_FROM_NT(status);
}

static ULONG trim_trailing_ws_len(const char *s, ULONG len)
{
    while (len > 0 && is_http_ws((unsigned char)s[len - 1]))
        len--;
    return len;
}

static HRESULT join_header_values(const char * const *items, ULONG count,
                                  char **out_buf, ULONG *out_len)
{
    ULONG total = 0, i;
    char *buf, *p;

    if (count == 0)
        return E_FAIL;

    for (i = 0; i < count; i++)
    {
        size_t slen;
        if (!items[i])
            return E_INVALIDARG;
        slen = strlen(items[i]);
        if (slen > UINT_MAX)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        if (i > 0)
        {
            if (total > UINT_MAX - 2)
                return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
            total += 2;
        }
        if (total > UINT_MAX - (ULONG)slen)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        total += (ULONG)slen;
    }

    if (total == UINT_MAX)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);

    buf = malloc(total + 1);
    if (!buf)
        return E_OUTOFMEMORY;

    p = buf;
    for (i = 0; i < count; i++)
    {
        size_t slen = strlen(items[i]);
        if (i > 0)
        {
            *p++ = ',';
            *p++ = ' ';
        }
        memcpy(p, items[i], slen);
        p += slen;
    }
    *p = '\0';

    *out_buf = buf;
    *out_len = trim_trailing_ws_len(buf, total);
    return S_OK;
}

static void free_string_array(struct ws_string *arr, ULONG count)
{
    ULONG i;
    if (!arr)
        return;
    for (i = 0; i < count; i++)
        free(arr[i].ptr);
    free(arr);
}

void ws_handshake_free(struct websocket_handshake *hs)
{
    if (!hs)
        return;
    free(hs->headers);
    free_string_array(hs->offered_subprotocols, hs->offered_subprotocol_count);
    free_string_array(hs->offered_extensions, hs->offered_extension_count);
    free(hs->joined_subprotocols);
    free(hs->joined_extensions);
    free(hs->server_subprotocol);
    free(hs);
}

/* Generic header table scanner */
struct header_spec
{
    const char *name;
    ULONG name_len;
    BOOL required;
    BOOL allow_multiple;
    HRESULT (*callback)(const char *val, ULONG val_len, void *ctx);
};

static HRESULT scan_headers(const WEB_SOCKET_HTTP_HEADER *headers, ULONG header_count,
                            const struct header_spec *table, ULONG table_count, void *ctx)
{
    BOOL seen[8];
    ULONG i, k;

    if (header_count == 0)
        return E_INVALID_PROTOCOL_FORMAT;
    if (!headers)
        return E_INVALIDARG;

    memset(seen, 0, sizeof(seen));

    for (i = 0; i < header_count; i++)
    {
        const WEB_SOCKET_HTTP_HEADER *h = &headers[i];

        if (!h->pcName && h->ulNameLength != 0)
            return E_INVALID_PROTOCOL_FORMAT;

        for (k = 0; k < table_count; k++)
        {
            if (ascii_iequal(h->pcName ? h->pcName : "", h->ulNameLength,
                             table[k].name, table[k].name_len))
            {
                HRESULT hr;
                if (seen[k] && !table[k].allow_multiple)
                    return E_INVALID_PROTOCOL_FORMAT;
                seen[k] = TRUE;
                if (table[k].callback)
                {
                    hr = table[k].callback(h->pcValue, h->ulValueLength, ctx);
                    if (FAILED(hr))
                        return hr;
                }
                break;
            }
        }
    }

    for (k = 0; k < table_count; k++)
    {
        if (table[k].required && !seen[k])
            return E_INVALID_PROTOCOL_FORMAT;
    }

    return S_OK;
}

/* ===== Client Handshake ===== */

struct client_subproto_collect
{
    struct ws_string *items;
    ULONG count;
    ULONG capacity;
};

static HRESULT collect_client_subproto_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct client_subproto_collect *ctx = vctx;
    ULONG i;
    char *copy;

    for (i = 0; i < ctx->count; i++)
    {
        if (ascii_iequal(ctx->items[i].ptr, ctx->items[i].len, elem, elem_len))
            return E_INVALID_PROTOCOL_FORMAT;
    }

    if (ctx->count == ctx->capacity)
    {
        ULONG new_cap = ctx->capacity ? ctx->capacity * 2 : 4;
        struct ws_string *new_items;
        if (new_cap < ctx->capacity || new_cap > UINT_MAX / sizeof(*new_items))
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        new_items = realloc(ctx->items, new_cap * sizeof(*new_items));
        if (!new_items)
            return E_OUTOFMEMORY;
        ctx->items = new_items;
        ctx->capacity = new_cap;
    }

    copy = malloc(elem_len + 1);
    if (!copy)
        return E_OUTOFMEMORY;
    memcpy(copy, elem, elem_len);
    copy[elem_len] = '\0';

    ctx->items[ctx->count].ptr = copy;
    ctx->items[ctx->count].len = elem_len;
    ctx->count++;
    return S_OK;
}

struct single_ext_capture
{
    const char *ptr;
    ULONG len;
    BOOL found;
};

static HRESULT capture_single_ext_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct single_ext_capture *ctx = vctx;
    ctx->ptr = elem;
    ctx->len = elem_len;
    ctx->found = TRUE;
    return S_OK;
}

static void set_header(WEB_SOCKET_HTTP_HEADER *h, const char *name, ULONG name_len,
                       const char *val, ULONG val_len)
{
    h->pcName = (PCHAR)name;
    h->ulNameLength = name_len;
    h->pcValue = (PCHAR)val;
    h->ulValueLength = val_len;
}

HRESULT ws_begin_client_handshake(struct websocket_handle *handle,
                                  const PSTR *subprotocols, ULONG subprotocol_count,
                                  const PSTR *extensions, ULONG extension_count,
                                  const PWEB_SOCKET_HTTP_HEADER initial_headers,
                                  ULONG initial_header_count,
                                  PWEB_SOCKET_HTTP_HEADER *additional_headers,
                                  ULONG *additional_header_count)
{
    struct websocket_handshake *hs;
    ULONG hdr_count = 4, idx = 0;
    ULONG joined_subproto_len = 0, joined_ext_len = 0;
    HRESULT hr;

    if (handle->state != WS_STATE_CLIENT_CREATED &&
        handle->state != WS_STATE_CLIENT_HANDSHAKE_BEGUN)
        return E_ILLEGAL_METHOD_CALL;

    if ((subprotocol_count != 0 && !subprotocols) ||
        (extension_count != 0 && !extensions) ||
        !additional_headers || !additional_header_count)
        return E_INVALIDARG;

    /* Free any prior handshake headers/state */
    if (handle->handshake)
    {
        ws_handshake_free(handle->handshake);
        handle->handshake = NULL;
    }
    handle->state = WS_STATE_CLIENT_CREATED;

    hs = calloc(1, sizeof(*hs));
    if (!hs)
        return E_OUTOFMEMORY;

    hr = generate_client_key(hs->client_key);
    if (FAILED(hr))
        goto fail;

    if (subprotocol_count != 0)
    {
        struct client_subproto_collect col = { NULL, 0, 0 };

        hr = join_header_values((const char * const *)subprotocols, subprotocol_count,
                                &hs->joined_subprotocols, &joined_subproto_len);
        if (FAILED(hr))
            goto fail;

        hr = parse_comma_list(hs->joined_subprotocols, joined_subproto_len, 0,
                              parse_token, collect_client_subproto_cb, &col);
        if (FAILED(hr))
        {
            free_string_array(col.items, col.count);
            goto fail;
        }
        hs->offered_subprotocols = col.items;
        hs->offered_subprotocol_count = col.count;
        hdr_count++;
    }

    if (extension_count != 0)
    {
        ULONG i;

        hs->offered_extensions = calloc(extension_count, sizeof(*hs->offered_extensions));
        if (!hs->offered_extensions)
        {
            hr = E_OUTOFMEMORY;
            goto fail;
        }

        for (i = 0; i < extension_count; i++)
        {
            struct single_ext_capture cap = { NULL, 0, FALSE };
            size_t slen;
            char *copy;

            if (!extensions[i])
            {
                hr = E_INVALIDARG;
                goto fail;
            }
            slen = strlen(extensions[i]);
            if (slen > UINT_MAX)
            {
                hr = HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
                goto fail;
            }
            hr = parse_comma_list(extensions[i], (ULONG)slen, 1,
                                  parse_extension_element, capture_single_ext_cb, &cap);
            if (FAILED(hr) || !cap.found)
            {
                hr = FAILED(hr) ? hr : E_INVALID_PROTOCOL_FORMAT;
                goto fail;
            }

            copy = malloc(cap.len + 1);
            if (!copy)
            {
                hr = E_OUTOFMEMORY;
                goto fail;
            }
            memcpy(copy, cap.ptr, cap.len);
            copy[cap.len] = '\0';
            hs->offered_extensions[i].ptr = copy;
            hs->offered_extensions[i].len = cap.len;
            hs->offered_extension_count = i + 1;
        }

        hr = join_header_values((const char * const *)extensions, extension_count,
                                &hs->joined_extensions, &joined_ext_len);
        if (FAILED(hr))
            goto fail;
        hdr_count++;
    }

    hs->headers = calloc(hdr_count, sizeof(*hs->headers));
    if (!hs->headers)
    {
        hr = E_OUTOFMEMORY;
        goto fail;
    }
    hs->header_count = hdr_count;

    set_header(&hs->headers[idx++], hdr_sec_ws_key, sizeof(hdr_sec_ws_key) - 1,
               hs->client_key, WEBSOCKET_KEY_LEN);
    set_header(&hs->headers[idx++], hdr_connection, sizeof(hdr_connection) - 1,
               val_upgrade, sizeof(val_upgrade) - 1);
    set_header(&hs->headers[idx++], hdr_upgrade, sizeof(hdr_upgrade) - 1,
               val_websocket, sizeof(val_websocket) - 1);
    set_header(&hs->headers[idx++], hdr_sec_ws_version, sizeof(hdr_sec_ws_version) - 1,
               val_version_13, sizeof(val_version_13) - 1);

    if (subprotocol_count != 0)
        set_header(&hs->headers[idx++], hdr_sec_ws_protocol, sizeof(hdr_sec_ws_protocol) - 1,
                   hs->joined_subprotocols, joined_subproto_len);
    if (extension_count != 0)
        set_header(&hs->headers[idx++], hdr_sec_ws_extensions, sizeof(hdr_sec_ws_extensions) - 1,
                   hs->joined_extensions, joined_ext_len);

    handle->handshake = hs;
    handle->state = WS_STATE_CLIENT_HANDSHAKE_BEGUN;

    *additional_headers = hs->headers;
    *additional_header_count = hs->header_count;
    return S_OK;

fail:
    ws_handshake_free(hs);
    return hr;
}

struct client_end_ctx
{
    struct websocket_handshake *hs;
    char expected_accept[WEBSOCKET_ACCEPT_LEN + 1];
    BOOL has_connection_upgrade;
    BOOL has_upgrade_websocket;
    BOOL has_selected_subprotocol;
    ULONG selected_subprotocol;
    ULONG *matched_extensions;
    ULONG matched_extension_count;
    ULONG matched_extension_cap;
};

static HRESULT client_connection_token_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct client_end_ctx *ctx = vctx;
    if (ascii_iequal(elem, elem_len, val_upgrade, sizeof(val_upgrade) - 1))
        ctx->has_connection_upgrade = TRUE;
    return S_OK;
}

static HRESULT client_connection_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 0, parse_token, client_connection_token_cb, vctx);
}

static HRESULT client_upgrade_token_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct client_end_ctx *ctx = vctx;
    if (ascii_iequal(elem, elem_len, val_websocket, sizeof(val_websocket) - 1))
        ctx->has_upgrade_websocket = TRUE;
    return S_OK;
}

static HRESULT client_upgrade_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 1, parse_token, client_upgrade_token_cb, vctx);
}

static HRESULT client_accept_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    struct client_end_ctx *ctx = vctx;
    if (!val || val_len != WEBSOCKET_ACCEPT_LEN)
        return E_INVALID_PROTOCOL_FORMAT;
    if (memcmp(val, ctx->expected_accept, WEBSOCKET_ACCEPT_LEN) != 0)
        return E_INVALID_PROTOCOL_FORMAT;
    return S_OK;
}

static HRESULT client_subproto_token_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct client_end_ctx *ctx = vctx;
    ULONG i;

    for (i = 0; i < ctx->hs->offered_subprotocol_count; i++)
    {
        if (ascii_iequal(elem, elem_len,
                         ctx->hs->offered_subprotocols[i].ptr,
                         ctx->hs->offered_subprotocols[i].len))
        {
            ctx->has_selected_subprotocol = TRUE;
            ctx->selected_subprotocol = i;
            return S_OK;
        }
    }
    return E_INVALID_PROTOCOL_FORMAT;
}

static HRESULT client_subproto_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 1, parse_token, client_subproto_token_cb, vctx);
}

static HRESULT client_ext_elem_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct client_end_ctx *ctx = vctx;
    ULONG i;

    for (i = 0; i < ctx->hs->offered_extension_count; i++)
    {
        if (extension_equal(elem, elem_len,
                            ctx->hs->offered_extensions[i].ptr,
                            ctx->hs->offered_extensions[i].len))
        {
            if (ctx->matched_extension_count == ctx->matched_extension_cap)
            {
                ULONG new_cap = ctx->matched_extension_cap ? ctx->matched_extension_cap * 2 : 4;
                ULONG *new_arr;
                if (new_cap < ctx->matched_extension_cap || new_cap > UINT_MAX / sizeof(*new_arr))
                    return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
                new_arr = realloc(ctx->matched_extensions, new_cap * sizeof(*new_arr));
                if (!new_arr)
                    return E_OUTOFMEMORY;
                ctx->matched_extensions = new_arr;
                ctx->matched_extension_cap = new_cap;
            }
            ctx->matched_extensions[ctx->matched_extension_count++] = i;
            return S_OK;
        }
    }
    return E_INVALID_PROTOCOL_FORMAT;
}

static HRESULT client_ext_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 0, parse_extension_element, client_ext_elem_cb, vctx);
}

static const struct header_spec client_response_table[] =
{
    { hdr_connection,        sizeof(hdr_connection) - 1,        TRUE,  TRUE,  client_connection_hdr_cb },
    { hdr_sec_ws_accept,     sizeof(hdr_sec_ws_accept) - 1,     TRUE,  FALSE, client_accept_hdr_cb },
    { hdr_sec_ws_extensions, sizeof(hdr_sec_ws_extensions) - 1, FALSE, TRUE,  client_ext_hdr_cb },
    { hdr_sec_ws_protocol,   sizeof(hdr_sec_ws_protocol) - 1,   FALSE, FALSE, client_subproto_hdr_cb },
    { hdr_upgrade,           sizeof(hdr_upgrade) - 1,           TRUE,  FALSE, client_upgrade_hdr_cb },
};

HRESULT ws_end_client_handshake(struct websocket_handle *handle,
                                const PWEB_SOCKET_HTTP_HEADER response_headers,
                                ULONG response_header_count,
                                ULONG *selected_extensions,
                                ULONG *selected_extension_count,
                                ULONG *selected_subprotocol)
{
    struct client_end_ctx ctx;
    HRESULT hr;

    if (handle->state != WS_STATE_CLIENT_HANDSHAKE_BEGUN || !handle->handshake)
        return E_ILLEGAL_METHOD_CALL;

    memset(&ctx, 0, sizeof(ctx));
    ctx.hs = handle->handshake;

    if (!selected_extensions && selected_extension_count && *selected_extension_count != 0)
    {
        hr = E_INVALIDARG;
        goto fail;
    }

    hr = compute_accept_value(ctx.hs->client_key, WEBSOCKET_KEY_LEN, ctx.expected_accept);
    if (FAILED(hr))
        goto fail;

    hr = scan_headers(response_headers, response_header_count,
                      client_response_table, ARRAY_SIZE(client_response_table), &ctx);
    if (FAILED(hr))
        goto fail;

    if (!ctx.has_upgrade_websocket || !ctx.has_connection_upgrade)
    {
        hr = E_INVALID_PROTOCOL_FORMAT;
        goto fail;
    }

    if (selected_extensions && selected_extension_count)
    {
        if (*selected_extension_count < ctx.matched_extension_count)
        {
            hr = HRESULT_FROM_WIN32(ERROR_MORE_DATA);
            goto fail;
        }
    }

    hr = ws_session_create(handle);
    if (FAILED(hr))
        goto fail;

    /* Commit outputs only after everything has succeeded */
    if (ctx.hs->offered_subprotocol_count > 0 && selected_subprotocol)
        *selected_subprotocol = ctx.has_selected_subprotocol ? ctx.selected_subprotocol : 0xffffffffu;

    if (selected_extensions && selected_extension_count)
    {
        if (ctx.matched_extension_count > 0)
            memcpy(selected_extensions, ctx.matched_extensions,
                   ctx.matched_extension_count * sizeof(ULONG));
        *selected_extension_count = ctx.matched_extension_count;
    }

    free(ctx.matched_extensions);
    ws_handshake_free(handle->handshake);
    handle->handshake = NULL;
    handle->state = WS_STATE_READY;
    return S_OK;

fail:
    free(ctx.matched_extensions);
    ws_handshake_free(handle->handshake);
    handle->handshake = NULL;
    handle->state = WS_STATE_CLIENT_CREATED;
    return hr;
}

/* ===== Server Handshake ===== */

struct server_begin_ctx
{
    const char *req_subprotocol;
    ULONG req_subprotocol_len;
    const PCSTR *req_extensions;
    ULONG *req_extension_lens;
    BOOL *req_extension_matched;
    ULONG req_extension_count;

    BOOL has_connection_upgrade;
    BOOL has_upgrade_websocket;
    BOOL subprotocol_matched;
    char accept_value[WEBSOCKET_ACCEPT_LEN + 1];
};

static HRESULT server_connection_token_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct server_begin_ctx *ctx = vctx;
    if (ascii_iequal(elem, elem_len, val_upgrade, sizeof(val_upgrade) - 1))
        ctx->has_connection_upgrade = TRUE;
    return S_OK;
}

static HRESULT server_connection_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 0, parse_token, server_connection_token_cb, vctx);
}

static HRESULT server_host_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    /* Presence only; value is not validated */
    return S_OK;
}

static HRESULT server_key_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    struct server_begin_ctx *ctx = vctx;
    if (!val && val_len != 0)
        return E_INVALID_PROTOCOL_FORMAT;
    return compute_accept_value(val ? val : "", val_len, ctx->accept_value);
}

static HRESULT server_version_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    if (!val || !ascii_iequal(val, val_len, val_version_13, sizeof(val_version_13) - 1))
        return E_PROTOCOL_VERSION_NOT_SUPPORTED;
    return S_OK;
}

static HRESULT server_upgrade_token_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct server_begin_ctx *ctx = vctx;
    if (ascii_iequal(elem, elem_len, val_websocket, sizeof(val_websocket) - 1))
        ctx->has_upgrade_websocket = TRUE;
    return S_OK;
}

static HRESULT server_upgrade_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 1, parse_token, server_upgrade_token_cb, vctx);
}

static HRESULT server_subproto_token_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct server_begin_ctx *ctx = vctx;
    if (ctx->req_subprotocol &&
        ascii_iequal(elem, elem_len, ctx->req_subprotocol, ctx->req_subprotocol_len))
    {
        if (ctx->subprotocol_matched)
            return E_INVALID_PROTOCOL_FORMAT;
        ctx->subprotocol_matched = TRUE;
    }
    return S_OK;
}

static HRESULT server_subproto_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 0, parse_token, server_subproto_token_cb, vctx);
}

static HRESULT server_ext_elem_cb(const char *elem, ULONG elem_len, void *vctx)
{
    struct server_begin_ctx *ctx = vctx;
    ULONG i;

    for (i = 0; i < ctx->req_extension_count; i++)
    {
        if (extension_equal(elem, elem_len, ctx->req_extensions[i], ctx->req_extension_lens[i]))
            ctx->req_extension_matched[i] = TRUE;
    }
    return S_OK;
}

static HRESULT server_ext_hdr_cb(const char *val, ULONG val_len, void *vctx)
{
    return parse_comma_list(val, val_len, 0, parse_extension_element, server_ext_elem_cb, vctx);
}

static const struct header_spec server_request_table[] =
{
    { hdr_connection,        sizeof(hdr_connection) - 1,        TRUE,  TRUE,  server_connection_hdr_cb },
    { hdr_host,              sizeof(hdr_host) - 1,              TRUE,  FALSE, server_host_hdr_cb },
    { hdr_sec_ws_extensions, sizeof(hdr_sec_ws_extensions) - 1, FALSE, TRUE,  server_ext_hdr_cb },
    { hdr_sec_ws_key,        sizeof(hdr_sec_ws_key) - 1,        TRUE,  FALSE, server_key_hdr_cb },
    { hdr_sec_ws_protocol,   sizeof(hdr_sec_ws_protocol) - 1,   FALSE, TRUE,  server_subproto_hdr_cb },
    { hdr_sec_ws_version,    sizeof(hdr_sec_ws_version) - 1,    TRUE,  FALSE, server_version_hdr_cb },
    { hdr_upgrade,           sizeof(hdr_upgrade) - 1,           TRUE,  FALSE, server_upgrade_hdr_cb },
};

HRESULT ws_begin_server_handshake(struct websocket_handle *handle,
                                  PCSTR subprotocol,
                                  const PCSTR *extensions, ULONG extension_count,
                                  const PWEB_SOCKET_HTTP_HEADER request_headers,
                                  ULONG request_header_count,
                                  PWEB_SOCKET_HTTP_HEADER *response_headers,
                                  ULONG *response_header_count)
{
    struct server_begin_ctx ctx;
    struct websocket_handshake *hs = NULL;
    ULONG i, hdr_count = 3, idx = 0;
    ULONG subproto_trimmed_len = 0, joined_ext_len = 0;
    HRESULT hr;

    if (handle->state != WS_STATE_SERVER_CREATED &&
        handle->state != WS_STATE_SERVER_HANDSHAKE_BEGUN)
        return E_ILLEGAL_METHOD_CALL;

    if ((!extensions && extension_count != 0) ||
        !response_headers || !response_header_count ||
        (!request_headers && request_header_count != 0))
        return E_INVALIDARG;

    memset(&ctx, 0, sizeof(ctx));

    if (subprotocol)
    {
        size_t slen = strlen(subprotocol);
        if (slen > UINT_MAX)
            return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
        ctx.req_subprotocol = subprotocol;
        ctx.req_subprotocol_len = (ULONG)slen;
    }

    if (extensions && extension_count != 0)
    {
        ctx.req_extensions = extensions;
        ctx.req_extension_count = extension_count;
        ctx.req_extension_lens = calloc(extension_count, sizeof(*ctx.req_extension_lens));
        ctx.req_extension_matched = calloc(extension_count, sizeof(*ctx.req_extension_matched));
        if (!ctx.req_extension_lens || !ctx.req_extension_matched)
        {
            hr = E_OUTOFMEMORY;
            goto done;
        }
        for (i = 0; i < extension_count; i++)
        {
            size_t slen;
            if (!extensions[i])
            {
                hr = E_INVALIDARG;
                goto done;
            }
            slen = strlen(extensions[i]);
            if (slen > UINT_MAX)
            {
                hr = HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
                goto done;
            }
            ctx.req_extension_lens[i] = (ULONG)slen;
        }
    }

    /* Free any prior server handshake state before scanning */
    if (handle->handshake)
    {
        ws_handshake_free(handle->handshake);
        handle->handshake = NULL;
    }
    handle->state = WS_STATE_SERVER_CREATED;

    hr = scan_headers(request_headers, request_header_count,
                      server_request_table, ARRAY_SIZE(server_request_table), &ctx);
    if (FAILED(hr))
        goto done;

    /* Post-scan checks in exact precedence order */
    if (!ctx.has_upgrade_websocket)
    {
        hr = E_INVALID_PROTOCOL_FORMAT;
        goto done;
    }
    if (!ctx.has_connection_upgrade)
    {
        hr = E_INVALID_PROTOCOL_FORMAT;
        goto done;
    }
    if (subprotocol && !ctx.subprotocol_matched)
    {
        hr = E_SUBPROTOCOL_NOT_SUPPORTED;
        goto done;
    }
    if (extensions && extension_count != 0)
    {
        for (i = 0; i < extension_count; i++)
        {
            if (!ctx.req_extension_matched[i])
            {
                hr = E_PROTOCOL_EXTENSIONS_NOT_SUPPORTED;
                goto done;
            }
        }
    }

    /* Synthesize response headers */
    hs = calloc(1, sizeof(*hs));
    if (!hs)
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    memcpy(hs->server_accept, ctx.accept_value, WEBSOCKET_ACCEPT_LEN + 1);

    if (subprotocol)
    {
        hs->server_subprotocol = malloc(ctx.req_subprotocol_len + 1);
        if (!hs->server_subprotocol)
        {
            hr = E_OUTOFMEMORY;
            goto done;
        }
        memcpy(hs->server_subprotocol, subprotocol, ctx.req_subprotocol_len + 1);
        subproto_trimmed_len = trim_trailing_ws_len(hs->server_subprotocol, ctx.req_subprotocol_len);
        hdr_count++;
    }

    if (extensions)
    {
        for (i = 0; i < extension_count; i++)
        {
            struct single_ext_capture cap = { NULL, 0, FALSE };
            hr = parse_comma_list(extensions[i], ctx.req_extension_lens[i], 1,
                                  parse_extension_element, capture_single_ext_cb, &cap);
            if (FAILED(hr) || !cap.found)
            {
                hr = FAILED(hr) ? hr : E_INVALID_PROTOCOL_FORMAT;
                goto done;
            }
        }

        /* Note: if extension_count == 0 (with extensions != NULL), join returns E_FAIL */
        hr = join_header_values(extensions, extension_count,
                                &hs->joined_extensions, &joined_ext_len);
        if (FAILED(hr))
            goto done;
        hdr_count++;
    }

    hs->headers = calloc(hdr_count, sizeof(*hs->headers));
    if (!hs->headers)
    {
        hr = E_OUTOFMEMORY;
        goto done;
    }
    hs->header_count = hdr_count;

    set_header(&hs->headers[idx++], hdr_sec_ws_accept, sizeof(hdr_sec_ws_accept) - 1,
               hs->server_accept, WEBSOCKET_ACCEPT_LEN);
    set_header(&hs->headers[idx++], hdr_connection, sizeof(hdr_connection) - 1,
               val_upgrade, sizeof(val_upgrade) - 1);
    set_header(&hs->headers[idx++], hdr_upgrade, sizeof(hdr_upgrade) - 1,
               val_websocket, sizeof(val_websocket) - 1);

    if (subprotocol)
        set_header(&hs->headers[idx++], hdr_sec_ws_protocol, sizeof(hdr_sec_ws_protocol) - 1,
                   hs->server_subprotocol, subproto_trimmed_len);
    if (extensions)
        set_header(&hs->headers[idx++], hdr_sec_ws_extensions, sizeof(hdr_sec_ws_extensions) - 1,
                   hs->joined_extensions, joined_ext_len);

    handle->handshake = hs;
    hs = NULL;
    handle->state = WS_STATE_SERVER_HANDSHAKE_BEGUN;

    *response_headers = handle->handshake->headers;
    *response_header_count = handle->handshake->header_count;
    hr = S_OK;

done:
    free(ctx.req_extension_lens);
    free(ctx.req_extension_matched);
    if (hs)
        ws_handshake_free(hs);
    return hr;
}

HRESULT ws_end_server_handshake(struct websocket_handle *handle)
{
    HRESULT hr;

    if (handle->state != WS_STATE_SERVER_HANDSHAKE_BEGUN)
        return E_ILLEGAL_METHOD_CALL;

    ws_handshake_free(handle->handshake);
    handle->handshake = NULL;

    hr = ws_session_create(handle);
    if (FAILED(hr))
    {
        handle->state = WS_STATE_SERVER_CREATED;
        return hr;
    }

    handle->state = WS_STATE_READY;
    return S_OK;
}
