/*
 * WebDAV Helper Library (davhlpr.dll)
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

#include <stdarg.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnls.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(davhlpr);

static int hex_val(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

DWORD WINAPI DavAddConnection(HANDLE *conn_handle, const WCHAR *remote_name,
        const WCHAR *user_name, const WCHAR *password, BYTE *client_cert, DWORD cert_size)
{
    FIXME("(%p, %s, %s, %p, %p, %lu) stub\n", conn_handle, debugstr_w(remote_name),
          debugstr_w(user_name), password, client_cert, cert_size);
    if (!conn_handle || !remote_name) return ERROR_INVALID_PARAMETER;
    *conn_handle = INVALID_HANDLE_VALUE;
    return ERROR_NO_NET_OR_BAD_PATH;
}

DWORD WINAPI DavDeleteConnection(HANDLE conn_handle)
{
    FIXME("(%p) stub\n", conn_handle);
    if (!conn_handle || conn_handle == INVALID_HANDLE_VALUE)
        return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI DavFlushFile(HANDLE file_handle)
{
    TRACE("(%p)\n", file_handle);
    if (!file_handle || file_handle == INVALID_HANDLE_VALUE)
        return ERROR_INVALID_HANDLE;
    return FlushFileBuffers(file_handle) ? ERROR_SUCCESS : GetLastError();
}

DWORD WINAPI DavGetExtendedError(HANDLE file_handle, DWORD *ext_error, WCHAR *ext_error_str,
        DWORD *char_count)
{
    FIXME("(%p, %p, %p, %p) stub\n", file_handle, ext_error, ext_error_str, char_count);
    if (!ext_error || !char_count) return ERROR_INVALID_PARAMETER;
    *ext_error = ERROR_SUCCESS;
    if (ext_error_str && *char_count > 0) ext_error_str[0] = 0;
    *char_count = 0;
    return ERROR_SUCCESS;
}

DWORD WINAPI DavGetUNCFromHTTPPath(const WCHAR *http_path, WCHAR *unc_path, DWORD *size)
{
    const WCHAR *p, *host_end, *port_pos = NULL, *path_part;
    BOOL is_ssl = FALSE;
    WCHAR host[256];
    WCHAR port[16];
    size_t host_len, port_len = 0, path_len, total_len, i;
    WCHAR *dst;

    TRACE("(%s, %p, %p)\n", debugstr_w(http_path), unc_path, size);
    if (!http_path || !size) return ERROR_INVALID_PARAMETER;

    if (!wcsnicmp(http_path, L"http://", 7))
    {
        p = http_path + 7;
    }
    else if (!wcsnicmp(http_path, L"https://", 8))
    {
        is_ssl = TRUE;
        p = http_path + 8;
    }
    else
    {
        return ERROR_INVALID_PARAMETER;
    }

    host_end = p;
    while (*host_end && *host_end != '/' && *host_end != '\\')
    {
        if (*host_end == ':' && !port_pos)
            port_pos = host_end;
        host_end++;
    }

    host_len = port_pos ? (size_t)(port_pos - p) : (size_t)(host_end - p);
    if (host_len == 0 || host_len >= ARRAY_SIZE(host))
        return ERROR_INVALID_PARAMETER;
    memcpy(host, p, host_len * sizeof(WCHAR));
    host[host_len] = 0;

    if (port_pos)
    {
        port_len = (size_t)(host_end - port_pos - 1);
        if (port_len == 0 || port_len >= ARRAY_SIZE(port))
            return ERROR_INVALID_PARAMETER;
        memcpy(port, port_pos + 1, port_len * sizeof(WCHAR));
        port[port_len] = 0;
    }

    path_part = host_end;
    path_len = lstrlenW(path_part);

    /* \\host[@SSL][@port]\DavWWWRoot[path] */
    total_len = 2 + host_len + (is_ssl ? 4 : 0) + (port_len ? 1 + port_len : 0) + 11 + path_len + 1;
    if (!unc_path || *size < total_len)
    {
        *size = (DWORD)total_len;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    dst = unc_path;
    *dst++ = '\\';
    *dst++ = '\\';
    memcpy(dst, host, host_len * sizeof(WCHAR));
    dst += host_len;
    if (is_ssl)
    {
        memcpy(dst, L"@SSL", 4 * sizeof(WCHAR));
        dst += 4;
    }
    if (port_len)
    {
        *dst++ = '@';
        memcpy(dst, port, port_len * sizeof(WCHAR));
        dst += port_len;
    }
    memcpy(dst, L"\\DavWWWRoot", 11 * sizeof(WCHAR));
    dst += 11;
    for (i = 0; i < path_len; i++)
        *dst++ = (path_part[i] == '/') ? '\\' : path_part[i];
    *dst = 0;
    *size = (DWORD)total_len;
    return ERROR_SUCCESS;
}

DWORD WINAPI DavGetHTTPFromUNCPath(const WCHAR *unc_path, WCHAR *http_path, DWORD *size)
{
    const WCHAR *p, *server_end, *path_part, *at;
    BOOL is_ssl = FALSE;
    WCHAR host[256];
    WCHAR port[16];
    size_t host_len = 0, port_len = 0, path_len, scheme_len, total_len, i;
    WCHAR *dst;

    TRACE("(%s, %p, %p)\n", debugstr_w(unc_path), http_path, size);
    if (!unc_path || !size) return ERROR_INVALID_PARAMETER;
    if (unc_path[0] != '\\' || unc_path[1] != '\\')
        return ERROR_INVALID_PARAMETER;

    p = unc_path + 2;
    server_end = p;
    while (*server_end && *server_end != '\\')
        server_end++;
    if (server_end == p) return ERROR_INVALID_PARAMETER;

    /* Parse host[@SSL][@port] */
    at = p;
    while (at < server_end && *at != '@') at++;
    host_len = (size_t)(at - p);
    if (host_len == 0 || host_len >= ARRAY_SIZE(host))
        return ERROR_INVALID_PARAMETER;
    memcpy(host, p, host_len * sizeof(WCHAR));
    host[host_len] = 0;

    while (at < server_end && *at == '@')
    {
        const WCHAR *tok = at + 1;
        const WCHAR *next = tok;
        while (next < server_end && *next != '@') next++;
        if (next - tok == 3 && !wcsnicmp(tok, L"SSL", 3))
        {
            is_ssl = TRUE;
        }
        else if (next > tok && (size_t)(next - tok) < ARRAY_SIZE(port))
        {
            port_len = (size_t)(next - tok);
            memcpy(port, tok, port_len * sizeof(WCHAR));
            port[port_len] = 0;
        }
        at = next;
    }

    path_part = server_end;
    if (!wcsnicmp(path_part, L"\\DavWWWRoot", 11) &&
        (path_part[11] == 0 || path_part[11] == '\\'))
        path_part += 11;

    scheme_len = is_ssl ? 8 : 7;
    path_len = lstrlenW(path_part);
    total_len = scheme_len + host_len + (port_len ? 1 + port_len : 0) + path_len + 1;
    if (!http_path || *size < total_len)
    {
        *size = (DWORD)total_len;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    dst = http_path;
    memcpy(dst, is_ssl ? L"https://" : L"http://", scheme_len * sizeof(WCHAR));
    dst += scheme_len;
    memcpy(dst, host, host_len * sizeof(WCHAR));
    dst += host_len;
    if (port_len)
    {
        *dst++ = ':';
        memcpy(dst, port, port_len * sizeof(WCHAR));
        dst += port_len;
    }
    for (i = 0; i < path_len; i++)
        *dst++ = (path_part[i] == '\\') ? '/' : path_part[i];
    *dst = 0;
    *size = (DWORD)total_len;
    return ERROR_SUCCESS;
}

DWORD WINAPI DavCheckAndConvertHttpUrlToUncName(const WCHAR *url, WCHAR *unc_buf,
        DWORD *buf_size, const WCHAR *dummy_share, DWORD flags)
{
    TRACE("(%s, %p, %p, %s, %#lx)\n", debugstr_w(url), unc_buf, buf_size,
          debugstr_w(dummy_share), flags);
    return DavGetUNCFromHTTPPath(url, unc_buf, buf_size);
}

DWORD WINAPI DavParseUncServerName(const WCHAR *unc_path, WCHAR *server, DWORD *server_len,
        DWORD *port)
{
    const WCHAR *p, *end;
    size_t len;

    TRACE("(%s, %p, %p, %p)\n", debugstr_w(unc_path), server, server_len, port);
    if (!unc_path || !server_len) return ERROR_INVALID_PARAMETER;
    if (unc_path[0] != '\\' || unc_path[1] != '\\')
        return ERROR_INVALID_PARAMETER;

    p = unc_path + 2;
    end = p;
    while (*end && *end != '\\' && *end != '@')
        end++;
    len = (size_t)(end - p);
    if (!server || *server_len < len + 1)
    {
        *server_len = (DWORD)(len + 1);
        return ERROR_INSUFFICIENT_BUFFER;
    }
    memcpy(server, p, len * sizeof(WCHAR));
    server[len] = 0;
    *server_len = (DWORD)(len + 1);
    if (port) *port = 80;
    return ERROR_SUCCESS;
}

DWORD WINAPI DavRemoveDummyShareFromFileNameEx(WCHAR *file_name, DWORD flags)
{
    WCHAR *p;

    TRACE("(%s, %#lx)\n", debugstr_w(file_name), flags);
    if (!file_name) return ERROR_INVALID_PARAMETER;

    p = file_name;
    while (*p)
    {
        if (!wcsnicmp(p, L"\\DavWWWRoot", 11) && (p[11] == 0 || p[11] == '\\'))
        {
            memmove(p, p + 11, (lstrlenW(p + 11) + 1) * sizeof(WCHAR));
            break;
        }
        p++;
    }
    return ERROR_SUCCESS;
}

DWORD WINAPI DavRemoveDummyShareFromFileName(WCHAR *file_name)
{
    return DavRemoveDummyShareFromFileNameEx(file_name, 0);
}

DWORD WINAPI DavUrlDecodeUtf8(const char *src, char *dst, DWORD *dst_len, DWORD flags)
{
    size_t out_idx = 0;
    const char *p;

    TRACE("(%s, %p, %p, %#lx)\n", debugstr_a(src), dst, dst_len, flags);
    if (!src || !dst_len) return ERROR_INVALID_PARAMETER;

    for (p = src; *p; p++)
    {
        char ch = *p;
        if (ch == '%' && p[1] && p[2])
        {
            int hi = hex_val((unsigned char)p[1]);
            int lo = hex_val((unsigned char)p[2]);
            if (hi >= 0 && lo >= 0)
            {
                ch = (char)((hi << 4) | lo);
                p += 2;
            }
        }
        if (dst && out_idx + 1 < *dst_len)
            dst[out_idx] = ch;
        out_idx++;
    }
    if (!dst || *dst_len < out_idx + 1)
    {
        *dst_len = (DWORD)(out_idx + 1);
        return ERROR_INSUFFICIENT_BUFFER;
    }
    dst[out_idx] = 0;
    *dst_len = (DWORD)(out_idx + 1);
    return ERROR_SUCCESS;
}

DWORD WINAPI DavUrlDecodeToNtPath(const WCHAR *src, WCHAR *dst, DWORD *dst_len, DWORD flags)
{
    size_t out_idx = 0;
    const WCHAR *p;

    TRACE("(%s, %p, %p, %#lx)\n", debugstr_w(src), dst, dst_len, flags);
    if (!src || !dst_len) return ERROR_INVALID_PARAMETER;

    for (p = src; *p; p++)
    {
        WCHAR ch = *p;
        if (ch == '%' && p[1] && p[2])
        {
            int hi = hex_val(p[1]);
            int lo = hex_val(p[2]);
            if (hi >= 0 && lo >= 0)
            {
                ch = (WCHAR)((hi << 4) | lo);
                p += 2;
            }
        }
        else if (ch == '/')
        {
            ch = '\\';
        }
        if (dst && out_idx + 1 < *dst_len)
            dst[out_idx] = ch;
        out_idx++;
    }
    if (!dst || *dst_len < out_idx + 1)
    {
        *dst_len = (DWORD)(out_idx + 1);
        return ERROR_INSUFFICIENT_BUFFER;
    }
    dst[out_idx] = 0;
    *dst_len = (DWORD)(out_idx + 1);
    return ERROR_SUCCESS;
}

DWORD WINAPI DavUrlEncodeNtPath(const WCHAR *src, WCHAR *dst, DWORD *dst_len, DWORD flags)
{
    static const WCHAR hex_chars[] = L"0123456789ABCDEF";
    size_t out_idx = 0;
    const WCHAR *p;

    TRACE("(%s, %p, %p, %#lx)\n", debugstr_w(src), dst, dst_len, flags);
    if (!src || !dst_len) return ERROR_INVALID_PARAMETER;

    for (p = src; *p; p++)
    {
        WCHAR ch = *p;
        if (ch == '\\') ch = '/';
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' ||
            ch == '.' || ch == '~' || ch == '/')
        {
            if (dst && out_idx + 1 < *dst_len)
                dst[out_idx] = ch;
            out_idx++;
        }
        else if (ch < 0x80)
        {
            if (dst && out_idx + 3 < *dst_len)
            {
                dst[out_idx] = '%';
                dst[out_idx + 1] = hex_chars[(ch >> 4) & 0xF];
                dst[out_idx + 2] = hex_chars[ch & 0xF];
            }
            out_idx += 3;
        }
        else
        {
            char utf8[4];
            int n = WideCharToMultiByte(CP_UTF8, 0, &ch, 1, utf8, sizeof(utf8), NULL, NULL);
            int i;
            for (i = 0; i < n; i++)
            {
                unsigned char b = (unsigned char)utf8[i];
                if (dst && out_idx + 3 < *dst_len)
                {
                    dst[out_idx] = '%';
                    dst[out_idx + 1] = hex_chars[(b >> 4) & 0xF];
                    dst[out_idx + 2] = hex_chars[b & 0xF];
                }
                out_idx += 3;
            }
        }
    }
    if (!dst || *dst_len < out_idx + 1)
    {
        *dst_len = (DWORD)(out_idx + 1);
        return ERROR_INSUFFICIENT_BUFFER;
    }
    dst[out_idx] = 0;
    *dst_len = (DWORD)(out_idx + 1);
    return ERROR_SUCCESS;
}
