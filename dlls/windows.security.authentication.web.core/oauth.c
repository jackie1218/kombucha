/*
 * WinRT Windows.Security.Authentication.Web.Core - Live OAuth2 & Account Store
 *
 * Copyright (C) 2026 Kombucha Contributors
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
#include "private.h"
#include "winreg.h"
#include "winhttp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(webcore);

#define WEBCORE_REG_ACCOUNTS_KEY L"Software\\Wine\\WebAccountManager\\Accounts"
#define WEBCORE_DEFAULT_MSA_CLIENT_ID "0000000048093EE3"
#define WEBCORE_DEFAULT_MSA_SCOPE     "service::www.microsoft.com::MBI_SSL"

static ULONGLONG current_unix_seconds( void )
{
    FILETIME ft;
    ULARGE_INTEGER ui;
    GetSystemTimeAsFileTime( &ft );
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    if (ui.QuadPart < 116444736000000000ULL) return 0;
    return (ui.QuadPart - 116444736000000000ULL) / 10000000ULL;
}

static char *wide_to_utf8( const WCHAR *wstr )
{
    int len;
    char *out;
    if (!wstr) wstr = L"";
    len = WideCharToMultiByte( CP_UTF8, 0, wstr, -1, NULL, 0, NULL, NULL );
    if (len <= 0) return NULL;
    if (!(out = malloc( len ))) return NULL;
    WideCharToMultiByte( CP_UTF8, 0, wstr, -1, out, len, NULL, NULL );
    return out;
}

static WCHAR *utf8_to_wide( const char *str )
{
    int len;
    WCHAR *out;
    if (!str) str = "";
    len = MultiByteToWideChar( CP_UTF8, 0, str, -1, NULL, 0 );
    if (len <= 0) return NULL;
    if (!(out = malloc( len * sizeof(WCHAR) ))) return NULL;
    MultiByteToWideChar( CP_UTF8, 0, str, -1, out, len );
    return out;
}

static void utf8_to_wide_buf( const char *str, WCHAR *buf, SIZE_T buf_len )
{
    if (!buf || !buf_len) return;
    if (!str || !str[0]) { buf[0] = 0; return; }
    MultiByteToWideChar( CP_UTF8, 0, str, -1, buf, (int)buf_len );
    buf[buf_len - 1] = 0;
}

static BOOL is_msa_hex_client_id( const char *s )
{
    SIZE_T i, len;
    if (!s) return FALSE;
    len = strlen( s );
    if (len != 16) return FALSE;
    for (i = 0; i < len; i++)
    {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return FALSE;
    }
    return TRUE;
}

static void strip_braces( const char *src, char *dst, SIZE_T dst_len )
{
    SIZE_T len;
    if (!dst || !dst_len) return;
    if (!src) { dst[0] = 0; return; }
    if (src[0] == '{') src++;
    len = strlen( src );
    if (len > 0 && src[len - 1] == '}') len--;
    if (len >= dst_len) len = dst_len - 1;
    memcpy( dst, src, len );
    dst[len] = 0;
}

struct strbuf
{
    char *data;
    SIZE_T len;
    SIZE_T cap;
};

static BOOL strbuf_reserve( struct strbuf *sb, SIZE_T add )
{
    SIZE_T need = sb->len + add + 1;
    SIZE_T ncap;
    char *p;
    if (need <= sb->cap) return TRUE;
    ncap = sb->cap ? sb->cap * 2 : 256;
    while (ncap < need) ncap *= 2;
    p = realloc( sb->data, ncap );
    if (!p) return FALSE;
    sb->data = p;
    sb->cap = ncap;
    return TRUE;
}

static BOOL strbuf_append_n( struct strbuf *sb, const char *s, SIZE_T n )
{
    if (!strbuf_reserve( sb, n )) return FALSE;
    memcpy( sb->data + sb->len, s, n );
    sb->len += n;
    sb->data[sb->len] = 0;
    return TRUE;
}

static BOOL strbuf_append_ch( struct strbuf *sb, char c )
{
    return strbuf_append_n( sb, &c, 1 );
}

static BOOL strbuf_append_form_param( struct strbuf *sb, const char *key, const char *val )
{
    static const char hex[] = "0123456789ABCDEF";
    const unsigned char *p = (const unsigned char *)(val ? val : "");
    if (sb->len > 0 && !strbuf_append_ch( sb, '&' )) return FALSE;
    if (!strbuf_append_n( sb, key, strlen( key ) )) return FALSE;
    if (!strbuf_append_ch( sb, '=' )) return FALSE;
    while (*p)
    {
        unsigned char c = *p++;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
        {
            if (!strbuf_append_ch( sb, (char)c )) return FALSE;
        }
        else
        {
            char esc[3] = { '%', hex[c >> 4], hex[c & 0x0f] };
            if (!strbuf_append_n( sb, esc, 3 )) return FALSE;
        }
    }
    return TRUE;
}

/* =====================================================================
 * Minimal clean-room JSON string & integer extractor
 * ===================================================================== */
static const char *json_find_key_value( const char *json, const char *key )
{
    SIZE_T key_len = strlen( key );
    const char *p = json;
    BOOL in_str = FALSE;

    if (!json || !key) return NULL;
    while (*p)
    {
        if (!in_str)
        {
            if (*p == '"')
            {
                const char *start = p + 1;
                const char *q = start;
                while (*q && *q != '"')
                {
                    if (*q == '\\' && q[1]) q += 2;
                    else q++;
                }
                if (*q == '"')
                {
                    const char *after = q + 1;
                    while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
                    if (*after == ':' && (SIZE_T)(q - start) == key_len && !memcmp( start, key, key_len ))
                    {
                        after++;
                        while (*after == ' ' || *after == '\t' || *after == '\r' || *after == '\n') after++;
                        return after;
                    }
                    p = q + 1;
                    continue;
                }
                in_str = TRUE;
            }
            p++;
        }
        else
        {
            if (*p == '\\' && p[1]) p += 2;
            else if (*p == '"') { in_str = FALSE; p++; }
            else p++;
        }
    }
    return NULL;
}

static char *json_extract_string_alloc( const char *json, const char *key )
{
    const char *v = json_find_key_value( json, key );
    struct strbuf sb = { NULL, 0, 0 };

    if (!v || *v != '"') return NULL;
    v++;
    while (*v && *v != '"')
    {
        if (*v == '\\' && v[1])
        {
            v++;
            switch (*v)
            {
            case '"':  strbuf_append_ch( &sb, '"' ); break;
            case '\\': strbuf_append_ch( &sb, '\\' ); break;
            case '/':  strbuf_append_ch( &sb, '/' ); break;
            case 'n':  strbuf_append_ch( &sb, '\n' ); break;
            case 'r':  strbuf_append_ch( &sb, '\r' ); break;
            case 't':  strbuf_append_ch( &sb, '\t' ); break;
            case 'u':
                if (v[1] && v[2] && v[3] && v[4])
                {
                    char hex4[5] = { v[1], v[2], v[3], v[4], 0 };
                    unsigned int cp = (unsigned int)strtoul( hex4, NULL, 16 );
                    if (cp < 0x80)
                        strbuf_append_ch( &sb, (char)cp );
                    else if (cp < 0x800)
                    {
                        strbuf_append_ch( &sb, (char)(0xc0 | (cp >> 6)) );
                        strbuf_append_ch( &sb, (char)(0x80 | (cp & 0x3f)) );
                    }
                    else
                    {
                        strbuf_append_ch( &sb, (char)(0xe0 | (cp >> 12)) );
                        strbuf_append_ch( &sb, (char)(0x80 | ((cp >> 6) & 0x3f)) );
                        strbuf_append_ch( &sb, (char)(0x80 | (cp & 0x3f)) );
                    }
                    v += 4;
                }
                break;
            default:
                strbuf_append_ch( &sb, *v );
                break;
            }
            v++;
        }
        else
        {
            strbuf_append_ch( &sb, *v++ );
        }
    }
    if (!sb.data)
    {
        sb.data = calloc( 1, 1 );
    }
    return sb.data;
}

static BOOL json_extract_dword( const char *json, const char *key, DWORD *out )
{
    const char *v = json_find_key_value( json, key );
    char *end = NULL;
    unsigned long val;
    if (!v || !out) return FALSE;
    if (*v == '"') v++;
    if (*v < '0' || *v > '9') return FALSE;
    val = strtoul( v, &end, 10 );
    if (end == v) return FALSE;
    *out = (DWORD)val;
    return TRUE;
}

/* Base64URL decode for JWT id_token payload */
static int b64url_val( unsigned char c )
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-' || c == '+') return 62;
    if (c == '_' || c == '/') return 63;
    return -1;
}

static void extract_jwt_claims( const char *jwt, struct webcore_oauth_token *tok )
{
    const char *dot1, *dot2, *p;
    SIZE_T enc_len, out_len = 0;
    char *dec, *s;
    int vals[4];
    int n = 0;

    if (!jwt || !tok) return;
    dot1 = strchr( jwt, '.' );
    if (!dot1) return;
    dot1++;
    dot2 = strchr( dot1, '.' );
    if (!dot2 || dot2 <= dot1) return;
    enc_len = (SIZE_T)(dot2 - dot1);
    dec = malloc( enc_len + 4 );
    if (!dec) return;

    for (p = dot1; p < dot2; p++)
    {
        int v = b64url_val( (unsigned char)*p );
        if (v < 0) continue;
        vals[n++] = v;
        if (n == 4)
        {
            dec[out_len++] = (char)((vals[0] << 2) | (vals[1] >> 4));
            dec[out_len++] = (char)(((vals[1] & 0xf) << 4) | (vals[2] >> 2));
            dec[out_len++] = (char)(((vals[2] & 0x3) << 6) | vals[3]);
            n = 0;
        }
    }
    if (n == 2)
    {
        dec[out_len++] = (char)((vals[0] << 2) | (vals[1] >> 4));
    }
    else if (n == 3)
    {
        dec[out_len++] = (char)((vals[0] << 2) | (vals[1] >> 4));
        dec[out_len++] = (char)(((vals[1] & 0xf) << 4) | (vals[2] >> 2));
    }
    dec[out_len] = 0;

    if (!tok->user_name[0])
    {
        s = json_extract_string_alloc( dec, "preferred_username" );
        if (!s) s = json_extract_string_alloc( dec, "email" );
        if (!s) s = json_extract_string_alloc( dec, "upn" );
        if (s) { utf8_to_wide_buf( s, tok->user_name, ARRAY_SIZE( tok->user_name ) ); free( s ); }
    }
    if (!tok->display_name[0])
    {
        s = json_extract_string_alloc( dec, "name" );
        if (s) { utf8_to_wide_buf( s, tok->display_name, ARRAY_SIZE( tok->display_name ) ); free( s ); }
    }
    if (!tok->account_id[0])
    {
        s = json_extract_string_alloc( dec, "oid" );
        if (!s) s = json_extract_string_alloc( dec, "sub" );
        if (s) { utf8_to_wide_buf( s, tok->account_id, ARRAY_SIZE( tok->account_id ) ); free( s ); }
    }
    free( dec );
}

/* =====================================================================
 * WinHTTP HTTPS POST helper
 * ===================================================================== */
static HRESULT http_post_form( const WCHAR *host, const WCHAR *path, const char *body,
                               DWORD *out_status, char **out_body )
{
    static const WCHAR headers[] = L"Content-Type: application/x-www-form-urlencoded\r\nAccept: application/json\r\n";
    HINTERNET hsession = NULL, hconn = NULL, hreq = NULL;
    DWORD status = 0, status_sz = sizeof(status), body_len = body ? (DWORD)strlen( body ) : 0;
    struct strbuf resp = { NULL, 0, 0 };
    HRESULT hr = E_FAIL;

    if (out_status) *out_status = 0;
    if (out_body) *out_body = NULL;

    hsession = WinHttpOpen( L"MicrosoftAccountTokenBroker/1.0",
                            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 );
    if (!hsession) return HRESULT_FROM_WIN32( GetLastError() );

    WinHttpSetTimeouts( hsession, 15000, 15000, 15000, 30000 );

    hconn = WinHttpConnect( hsession, host, INTERNET_DEFAULT_HTTPS_PORT, 0 );
    if (!hconn) { hr = HRESULT_FROM_WIN32( GetLastError() ); goto done; }

    hreq = WinHttpOpenRequest( hconn, L"POST", path, NULL, WINHTTP_NO_REFERER,
                               WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE );
    if (!hreq) { hr = HRESULT_FROM_WIN32( GetLastError() ); goto done; }

    if (!WinHttpSendRequest( hreq, headers, (DWORD)-1, (void *)body, body_len, body_len, 0 ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        goto done;
    }
    if (!WinHttpReceiveResponse( hreq, NULL ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        goto done;
    }

    WinHttpQueryHeaders( hreq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                         WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz, WINHTTP_NO_HEADER_INDEX );

    for (;;)
    {
        char chunk[4096];
        DWORD avail = 0, read = 0;
        if (!WinHttpQueryDataAvailable( hreq, &avail ) || !avail) break;
        if (avail > sizeof(chunk)) avail = sizeof(chunk);
        if (!WinHttpReadData( hreq, chunk, avail, &read ) || !read) break;
        if (resp.len + read > 1024 * 1024) break;
        if (!strbuf_append_n( &resp, chunk, read )) { hr = E_OUTOFMEMORY; goto done; }
    }

    if (!resp.data) resp.data = calloc( 1, 1 );
    if (out_status) *out_status = status;
    if (out_body) { *out_body = resp.data; resp.data = NULL; }
    hr = S_OK;

done:
    free( resp.data );
    if (hreq) WinHttpCloseHandle( hreq );
    if (hconn) WinHttpCloseHandle( hconn );
    if (hsession) WinHttpCloseHandle( hsession );
    return hr;
}

void webcore_oauth_token_free( struct webcore_oauth_token *tok )
{
    if (!tok) return;
    free( tok->access_token );
    free( tok->refresh_token );
    free( tok->id_token );
    memset( tok, 0, sizeof(*tok) );
}

void webcore_stored_account_free( struct webcore_stored_account *acct )
{
    if (!acct) return;
    free( acct->refresh_token );
    free( acct->cached_scope );
    free( acct->cached_token );
    memset( acct, 0, sizeof(*acct) );
}

static BOOL is_msa_flow( const WCHAR *provider_id, const WCHAR *authority, const WCHAR *scope )
{
    if (scope && !wcsnicmp( scope, L"service::", 9 )) return TRUE;
    if (provider_id && !wcsicmp( provider_id, L"https://login.live.com" )) return TRUE;
    if (!authority || !authority[0] || !wcsicmp( authority, L"consumers" ) ||
        !wcsicmp( authority, L"https://login.microsoftonline.com/consumers" ))
        return TRUE;
    return FALSE;
}

static void build_effective_scope( const WCHAR *scope_w, BOOL is_msa, BOOL add_offline, char *out, SIZE_T out_len )
{
    char *s = wide_to_utf8( scope_w );
    const char *base = (s && s[0]) ? s : (is_msa ? WEBCORE_DEFAULT_MSA_SCOPE : "openid profile email");
    SIZE_T len = strlen( base );

    if (len >= out_len) len = out_len - 1;
    memcpy( out, base, len );
    out[len] = 0;

    if (is_msa && !strnicmp( out, "service::", 9 ))
    {
        /* login.live.com RPS service:: scopes are single-scope requests:
         * combining them with OAuth2 scopes such as offline_access causes
         * oauth20_token.srf to fail after sign-in with "one or more scopes
         * requested are unauthorized or expired", whereas a pure service::
         * scope returns both access_token and refresh_token automatically. */
        char *sp = strchr( out, ' ' );
        if (sp) *sp = 0;
    }
    else if (add_offline && !strstr( out, "offline_access" ))
    {
        const char *suf = " offline_access";
        SIZE_T slen = strlen( suf );
        if (len + slen < out_len)
        {
            memcpy( out + len, suf, slen );
            out[len + slen] = 0;
        }
    }
    free( s );
}

static HRESULT start_device_code_once( BOOL is_msa, const char *authority, const char *client_id,
                                       const char *scope, struct webcore_device_code *out,
                                       char *oauth_err, SIZE_T oauth_err_len,
                                       WCHAR *err_buf, SIZE_T err_len )
{
    struct strbuf form = { NULL, 0, 0 };
    WCHAR host[128], path[256];
    DWORD status = 0;
    char *resp = NULL;
    char *uc = NULL, *dc = NULL, *vu = NULL, *err = NULL, *desc = NULL;
    HRESULT hr;

    if (oauth_err && oauth_err_len) oauth_err[0] = 0;
    if (err_buf && err_len) err_buf[0] = 0;

    if (is_msa)
    {
        lstrcpynW( host, L"login.live.com", ARRAY_SIZE( host ) );
        lstrcpynW( path, L"/oauth20_connect.srf", ARRAY_SIZE( path ) );
        strbuf_append_form_param( &form, "client_id", client_id );
        strbuf_append_form_param( &form, "scope", scope );
        strbuf_append_form_param( &form, "response_type", "device_code" );
    }
    else
    {
        WCHAR auth_w[128];
        lstrcpynW( host, L"login.microsoftonline.com", ARRAY_SIZE( host ) );
        utf8_to_wide_buf( authority && authority[0] ? authority : "organizations", auth_w, ARRAY_SIZE( auth_w ) );
        swprintf( path, ARRAY_SIZE( path ), L"/%s/oauth2/v2.0/devicecode", auth_w );
        strbuf_append_form_param( &form, "client_id", client_id );
        strbuf_append_form_param( &form, "scope", scope );
    }

    TRACE( "start_device_code_once: is_msa=%d host=%s path=%s client_id=%s scope=%s\n",
           is_msa, debugstr_w( host ), debugstr_w( path ), debugstr_a( client_id ), debugstr_a( scope ) );

    hr = http_post_form( host, path, form.data ? form.data : "", &status, &resp );
    free( form.data );
    if (FAILED(hr))
    {
        if (err_buf && err_len)
            swprintf( err_buf, err_len, L"Network error connecting to Microsoft (0x%08lx).", hr );
        return hr;
    }

    uc = json_extract_string_alloc( resp, "user_code" );
    dc = json_extract_string_alloc( resp, "device_code" );
    vu = json_extract_string_alloc( resp, "verification_uri" );
    if (!vu) vu = json_extract_string_alloc( resp, "verification_url" );

    if (status == 200 && uc && uc[0] && dc && dc[0])
    {
        DWORD iv = 5, exp = 900;
        memset( out, 0, sizeof(*out) );
        utf8_to_wide_buf( uc, out->user_code, ARRAY_SIZE( out->user_code ) );
        lstrcpynA( out->device_code, dc, ARRAY_SIZE( out->device_code ) );
        utf8_to_wide_buf( (vu && vu[0]) ? vu : "https://www.microsoft.com/link",
                          out->verification_uri, ARRAY_SIZE( out->verification_uri ) );
        lstrcpynA( out->client_id, client_id, ARRAY_SIZE( out->client_id ) );
        lstrcpynA( out->authority, authority ? authority : "", ARRAY_SIZE( out->authority ) );
        out->is_msa = is_msa;
        json_extract_dword( resp, "interval", &iv );
        json_extract_dword( resp, "expires_in", &exp );
        out->interval_sec = iv ? iv : 5;
        out->expires_in = exp ? exp : 900;
        hr = S_OK;
    }
    else
    {
        err = json_extract_string_alloc( resp, "error" );
        desc = json_extract_string_alloc( resp, "error_description" );
        if (oauth_err && oauth_err_len && err)
            lstrcpynA( oauth_err, err, (int)oauth_err_len );
        if (err_buf && err_len)
        {
            if (desc && desc[0]) utf8_to_wide_buf( desc, err_buf, err_len );
            else if (err && err[0]) utf8_to_wide_buf( err, err_buf, err_len );
            else swprintf( err_buf, err_len, L"Microsoft sign-in service returned HTTP %lu.", status );
        }
        WARN( "device code request failed HTTP %lu: err=%s desc=%s\n",
              status, debugstr_a( err ), debugstr_a( desc ) );
        hr = E_FAIL;
    }

    free( uc );
    free( dc );
    free( vu );
    free( err );
    free( desc );
    free( resp );
    return hr;
}

HRESULT webcore_oauth_start_device_code( const WCHAR *provider_id, const WCHAR *authority_w,
                                         const WCHAR *client_id_w, const WCHAR *scope_w,
                                         struct webcore_device_code *out,
                                         WCHAR *err_buf, SIZE_T err_len )
{
    BOOL is_msa = is_msa_flow( provider_id, authority_w, scope_w );
    char *auth_u8 = wide_to_utf8( authority_w );
    char *cid_raw = wide_to_utf8( client_id_w );
    char cid[128], scope[512], oauth_err[64];
    HRESULT hr;

    strip_braces( cid_raw, cid, sizeof(cid) );
    build_effective_scope( scope_w, is_msa, TRUE, scope, sizeof(scope) );

    if (is_msa)
    {
        const char *try_cid = is_msa_hex_client_id( cid ) ? cid : WEBCORE_DEFAULT_MSA_CLIENT_ID;
        hr = start_device_code_once( TRUE, auth_u8 ? auth_u8 : "consumers", try_cid, scope,
                                     out, oauth_err, sizeof(oauth_err), err_buf, err_len );
        if (FAILED(hr) && strcmp( try_cid, WEBCORE_DEFAULT_MSA_CLIENT_ID ) != 0)
        {
            hr = start_device_code_once( TRUE, auth_u8 ? auth_u8 : "consumers",
                                         WEBCORE_DEFAULT_MSA_CLIENT_ID, scope,
                                         out, oauth_err, sizeof(oauth_err), err_buf, err_len );
        }
        if (FAILED(hr) && !strcmp( oauth_err, "invalid_scope" ) && strcmp( scope, WEBCORE_DEFAULT_MSA_SCOPE ) != 0)
        {
            hr = start_device_code_once( TRUE, auth_u8 ? auth_u8 : "consumers",
                                         WEBCORE_DEFAULT_MSA_CLIENT_ID, WEBCORE_DEFAULT_MSA_SCOPE,
                                         out, oauth_err, sizeof(oauth_err), err_buf, err_len );
        }
    }
    else
    {
        hr = start_device_code_once( FALSE, (auth_u8 && auth_u8[0]) ? auth_u8 : "organizations",
                                     cid[0] ? cid : "d3590ed6-52b3-4102-aeff-aad2292ab01c",
                                     scope, out, oauth_err, sizeof(oauth_err), err_buf, err_len );
    }

    free( auth_u8 );
    free( cid_raw );
    return hr;
}

static HRESULT parse_token_response( const char *resp, DWORD status, struct webcore_oauth_token *tok,
                                     char *oauth_err, SIZE_T oauth_err_len,
                                     WCHAR *err_desc, SIZE_T err_desc_len )
{
    char *at = NULL, *rt = NULL, *uid = NULL, *idt = NULL, *err = NULL, *desc = NULL;
    DWORD exp = 3600;

    memset( tok, 0, sizeof(*tok) );
    if (oauth_err && oauth_err_len) oauth_err[0] = 0;
    if (err_desc && err_desc_len) err_desc[0] = 0;

    at = json_extract_string_alloc( resp, "access_token" );
    if (status == 200 && at && at[0])
    {
        rt = json_extract_string_alloc( resp, "refresh_token" );
        uid = json_extract_string_alloc( resp, "user_id" );
        idt = json_extract_string_alloc( resp, "id_token" );
        json_extract_dword( resp, "expires_in", &exp );

        tok->access_token = utf8_to_wide( at );
        if (rt && rt[0]) tok->refresh_token = utf8_to_wide( rt );
        if (uid && uid[0]) utf8_to_wide_buf( uid, tok->account_id, ARRAY_SIZE( tok->account_id ) );
        if (idt && idt[0])
        {
            tok->id_token = utf8_to_wide( idt );
            extract_jwt_claims( idt, tok );
        }
        if (!tok->account_id[0]) lstrcpynW( tok->account_id, L"msa-user", ARRAY_SIZE( tok->account_id ) );
        if (!tok->user_name[0]) lstrcpynW( tok->user_name, tok->account_id, ARRAY_SIZE( tok->user_name ) );
        if (!tok->display_name[0]) lstrcpynW( tok->display_name, tok->user_name, ARRAY_SIZE( tok->display_name ) );
        tok->expires_in = exp ? exp : 3600;

        free( at );
        free( rt );
        free( uid );
        free( idt );
        return tok->access_token ? S_OK : E_OUTOFMEMORY;
    }

    err = json_extract_string_alloc( resp, "error" );
    desc = json_extract_string_alloc( resp, "error_description" );
    if (oauth_err && oauth_err_len && err) lstrcpynA( oauth_err, err, (int)oauth_err_len );
    if (err_desc && err_desc_len && desc) utf8_to_wide_buf( desc, err_desc, err_desc_len );

    free( at );
    free( err );
    free( desc );
    return E_FAIL;
}

HRESULT webcore_oauth_poll_device_code( const struct webcore_device_code *dc,
                                        struct webcore_oauth_token *tok,
                                        char *oauth_err, SIZE_T oauth_err_len,
                                        WCHAR *err_desc, SIZE_T err_desc_len )
{
    struct strbuf form = { NULL, 0, 0 };
    WCHAR host[128], path[256];
    DWORD status = 0;
    char *resp = NULL;
    HRESULT hr;

    if (!dc || !tok) return E_INVALIDARG;

    if (dc->is_msa)
    {
        lstrcpynW( host, L"login.live.com", ARRAY_SIZE( host ) );
        lstrcpynW( path, L"/oauth20_token.srf", ARRAY_SIZE( path ) );
    }
    else
    {
        WCHAR auth_w[128];
        lstrcpynW( host, L"login.microsoftonline.com", ARRAY_SIZE( host ) );
        utf8_to_wide_buf( dc->authority[0] ? dc->authority : "organizations", auth_w, ARRAY_SIZE( auth_w ) );
        swprintf( path, ARRAY_SIZE( path ), L"/%s/oauth2/v2.0/token", auth_w );
    }

    strbuf_append_form_param( &form, "grant_type", "urn:ietf:params:oauth:grant-type:device_code" );
    strbuf_append_form_param( &form, "client_id", dc->client_id );
    strbuf_append_form_param( &form, "device_code", dc->device_code );

    hr = http_post_form( host, path, form.data ? form.data : "", &status, &resp );
    free( form.data );
    if (FAILED(hr)) return hr;

    hr = parse_token_response( resp, status, tok, oauth_err, oauth_err_len, err_desc, err_desc_len );
    if (FAILED(hr) && oauth_err && oauth_err[0] &&
        strcmp( oauth_err, "authorization_pending" ) != 0 &&
        strcmp( oauth_err, "slow_down" ) != 0)
    {
        WARN( "device_code poll failed HTTP %lu: client_id=%s err=%s desc=%s\n",
              status, debugstr_a( dc->client_id ), debugstr_a( oauth_err ),
              debugstr_w( err_desc ) );
    }
    free( resp );
    return hr;
}

HRESULT webcore_oauth_refresh_token( const WCHAR *authority_w, const WCHAR *client_id_w,
                                     const WCHAR *refresh_token_w, const WCHAR *scope_w,
                                     struct webcore_oauth_token *tok )
{
    BOOL is_msa = is_msa_flow( NULL, authority_w, scope_w );
    char *cid_u8 = wide_to_utf8( client_id_w );
    char *rt_u8 = wide_to_utf8( refresh_token_w );
    char scope[512], oauth_err[64];
    struct strbuf form = { NULL, 0, 0 };
    WCHAR host[128], path[256];
    DWORD status = 0;
    char *resp = NULL;
    HRESULT hr;

    if (!rt_u8 || !rt_u8[0] || !tok)
    {
        free( cid_u8 );
        free( rt_u8 );
        return E_INVALIDARG;
    }

    build_effective_scope( scope_w, is_msa, FALSE, scope, sizeof(scope) );

    if (is_msa)
    {
        lstrcpynW( host, L"login.live.com", ARRAY_SIZE( host ) );
        lstrcpynW( path, L"/oauth20_token.srf", ARRAY_SIZE( path ) );
    }
    else
    {
        lstrcpynW( host, L"login.microsoftonline.com", ARRAY_SIZE( host ) );
        swprintf( path, ARRAY_SIZE( path ), L"/%s/oauth2/v2.0/token",
                  (authority_w && authority_w[0]) ? authority_w : L"organizations" );
    }

    strbuf_append_form_param( &form, "grant_type", "refresh_token" );
    strbuf_append_form_param( &form, "client_id", (cid_u8 && cid_u8[0]) ? cid_u8 : WEBCORE_DEFAULT_MSA_CLIENT_ID );
    strbuf_append_form_param( &form, "refresh_token", rt_u8 );
    if (scope[0]) strbuf_append_form_param( &form, "scope", scope );

    TRACE( "refresh_token: is_msa=%d host=%s path=%s client_id=%s scope=%s\n",
           is_msa, debugstr_w( host ), debugstr_w( path ),
           debugstr_a( (cid_u8 && cid_u8[0]) ? cid_u8 : WEBCORE_DEFAULT_MSA_CLIENT_ID ),
           debugstr_a( scope ) );

    hr = http_post_form( host, path, form.data ? form.data : "", &status, &resp );
    free( form.data );
    free( cid_u8 );
    free( rt_u8 );
    if (FAILED(hr)) return hr;

    hr = parse_token_response( resp, status, tok, oauth_err, sizeof(oauth_err), NULL, 0 );
    if (FAILED(hr))
        WARN( "refresh_token failed HTTP %lu: err=%s\n", status, debugstr_a( oauth_err ) );
    free( resp );
    return hr;
}

/* =====================================================================
 * Persistent Account & Token Registry Store
 * HKCU\Software\Wine\WebAccountManager\Accounts\<account_id>
 * ===================================================================== */
static void reg_set_wstr( HKEY hkey, const WCHAR *name, const WCHAR *val )
{
    if (!val) val = L"";
    RegSetValueExW( hkey, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen( val ) + 1) * sizeof(WCHAR)) );
}

static BOOL reg_get_wstr_buf( HKEY hkey, const WCHAR *name, WCHAR *buf, SIZE_T buf_len )
{
    DWORD type = 0, sz = (DWORD)(buf_len * sizeof(WCHAR));
    if (!buf || !buf_len) return FALSE;
    buf[0] = 0;
    if (RegQueryValueExW( hkey, name, NULL, &type, (BYTE *)buf, &sz ) != ERROR_SUCCESS || type != REG_SZ)
    {
        buf[0] = 0;
        return FALSE;
    }
    buf[buf_len - 1] = 0;
    return buf[0] != 0;
}

static WCHAR *reg_get_wstr_alloc( HKEY hkey, const WCHAR *name )
{
    DWORD type = 0, sz = 0;
    WCHAR *buf;
    if (RegQueryValueExW( hkey, name, NULL, &type, NULL, &sz ) != ERROR_SUCCESS || type != REG_SZ || sz < sizeof(WCHAR))
        return NULL;
    buf = malloc( sz + sizeof(WCHAR) );
    if (!buf) return NULL;
    if (RegQueryValueExW( hkey, name, NULL, &type, (BYTE *)buf, &sz ) != ERROR_SUCCESS)
    {
        free( buf );
        return NULL;
    }
    buf[sz / sizeof(WCHAR)] = 0;
    return buf;
}

HRESULT webcore_store_save_account( const WCHAR *provider_id, const WCHAR *authority,
                                    const WCHAR *client_id, const WCHAR *scope,
                                    const struct webcore_oauth_token *tok )
{
    WCHAR key_path[512];
    HKEY hkey = NULL;
    ULONGLONG expires_at;
    LSTATUS st;

    if (!tok || !tok->account_id[0]) return E_INVALIDARG;

    swprintf( key_path, ARRAY_SIZE( key_path ), L"%s\\%s", WEBCORE_REG_ACCOUNTS_KEY, tok->account_id );
    st = RegCreateKeyExW( HKEY_CURRENT_USER, key_path, 0, NULL, 0, KEY_WRITE, NULL, &hkey, NULL );
    if (st != ERROR_SUCCESS) return HRESULT_FROM_WIN32( st );

    reg_set_wstr( hkey, L"ProviderId", (provider_id && provider_id[0]) ? provider_id : L"https://login.microsoft.com" );
    reg_set_wstr( hkey, L"Authority", (authority && authority[0]) ? authority : L"consumers" );
    reg_set_wstr( hkey, L"AccountId", tok->account_id );
    reg_set_wstr( hkey, L"UserName", tok->user_name[0] ? tok->user_name : tok->account_id );
    reg_set_wstr( hkey, L"DisplayName", tok->display_name[0] ? tok->display_name : tok->user_name );
    if (client_id && client_id[0]) reg_set_wstr( hkey, L"ClientId", client_id );
    if (tok->refresh_token && tok->refresh_token[0]) reg_set_wstr( hkey, L"RefreshToken", tok->refresh_token );
    if (scope && scope[0] && tok->access_token && tok->access_token[0])
    {
        expires_at = current_unix_seconds() + (tok->expires_in > 120 ? tok->expires_in - 60 : tok->expires_in);
        reg_set_wstr( hkey, L"CachedScope", scope );
        reg_set_wstr( hkey, L"CachedToken", tok->access_token );
        RegSetValueExW( hkey, L"CachedExpiresAt", 0, REG_QWORD, (const BYTE *)&expires_at, sizeof(expires_at) );
    }

    RegCloseKey( hkey );
    return S_OK;
}

static BOOL load_account_from_hkey( HKEY hkey, const WCHAR *subkey_name,
                                    const WCHAR *filter_provider, const WCHAR *filter_authority,
                                    struct webcore_stored_account *out )
{
    DWORD type = 0, qsz = sizeof(ULONGLONG);

    memset( out, 0, sizeof(*out) );
    reg_get_wstr_buf( hkey, L"ProviderId", out->provider_id, ARRAY_SIZE( out->provider_id ) );
    reg_get_wstr_buf( hkey, L"Authority", out->authority, ARRAY_SIZE( out->authority ) );
    if (!reg_get_wstr_buf( hkey, L"AccountId", out->account_id, ARRAY_SIZE( out->account_id ) ))
        lstrcpynW( out->account_id, subkey_name, ARRAY_SIZE( out->account_id ) );
    reg_get_wstr_buf( hkey, L"UserName", out->user_name, ARRAY_SIZE( out->user_name ) );
    reg_get_wstr_buf( hkey, L"DisplayName", out->display_name, ARRAY_SIZE( out->display_name ) );
    reg_get_wstr_buf( hkey, L"ClientId", out->client_id, ARRAY_SIZE( out->client_id ) );

    if (filter_provider && filter_provider[0] && out->provider_id[0] &&
        wcsicmp( filter_provider, out->provider_id ) != 0)
        return FALSE;
    if (filter_authority && filter_authority[0] && out->authority[0] &&
        wcsicmp( filter_authority, out->authority ) != 0)
        return FALSE;

    out->refresh_token = reg_get_wstr_alloc( hkey, L"RefreshToken" );
    out->cached_scope = reg_get_wstr_alloc( hkey, L"CachedScope" );
    out->cached_token = reg_get_wstr_alloc( hkey, L"CachedToken" );
    if (RegQueryValueExW( hkey, L"CachedExpiresAt", NULL, &type,
                          (BYTE *)&out->cached_expires_at, &qsz ) != ERROR_SUCCESS || type != REG_QWORD)
        out->cached_expires_at = 0;

    if (!out->refresh_token && !out->cached_token)
    {
        webcore_stored_account_free( out );
        return FALSE;
    }
    return TRUE;
}

BOOL webcore_store_load_account( const WCHAR *provider_id, const WCHAR *authority,
                                 const WCHAR *account_id, struct webcore_stored_account *out )
{
    HKEY root = NULL;
    DWORD idx = 0;

    if (!out) return FALSE;
    memset( out, 0, sizeof(*out) );

    if (account_id && account_id[0])
    {
        WCHAR key_path[512];
        HKEY hkey = NULL;
        BOOL ok;
        swprintf( key_path, ARRAY_SIZE( key_path ), L"%s\\%s", WEBCORE_REG_ACCOUNTS_KEY, account_id );
        if (RegOpenKeyExW( HKEY_CURRENT_USER, key_path, 0, KEY_READ, &hkey ) != ERROR_SUCCESS)
            return FALSE;
        ok = load_account_from_hkey( hkey, account_id, provider_id, authority, out );
        RegCloseKey( hkey );
        return ok;
    }

    if (RegOpenKeyExW( HKEY_CURRENT_USER, WEBCORE_REG_ACCOUNTS_KEY, 0, KEY_READ, &root ) != ERROR_SUCCESS)
        return FALSE;

    for (;;)
    {
        WCHAR name[256];
        DWORD name_len = ARRAY_SIZE( name );
        HKEY sub = NULL;
        if (RegEnumKeyExW( root, idx++, name, &name_len, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS)
            break;
        if (RegOpenKeyExW( root, name, 0, KEY_READ, &sub ) == ERROR_SUCCESS)
        {
            BOOL ok = load_account_from_hkey( sub, name, provider_id, authority, out );
            RegCloseKey( sub );
            if (ok) { RegCloseKey( root ); return TRUE; }
        }
    }

    RegCloseKey( root );
    return FALSE;
}

UINT32 webcore_store_list_accounts( const WCHAR *provider_id, const WCHAR *authority,
                                    struct webcore_stored_account **out_list )
{
    HKEY root = NULL;
    DWORD idx = 0;
    UINT32 count = 0, cap = 0;
    struct webcore_stored_account *list = NULL;

    if (out_list) *out_list = NULL;
    if (RegOpenKeyExW( HKEY_CURRENT_USER, WEBCORE_REG_ACCOUNTS_KEY, 0, KEY_READ, &root ) != ERROR_SUCCESS)
        return 0;

    for (;;)
    {
        WCHAR name[256];
        DWORD name_len = ARRAY_SIZE( name );
        HKEY sub = NULL;
        struct webcore_stored_account acct;

        if (RegEnumKeyExW( root, idx++, name, &name_len, NULL, NULL, NULL, NULL ) != ERROR_SUCCESS)
            break;
        if (RegOpenKeyExW( root, name, 0, KEY_READ, &sub ) == ERROR_SUCCESS)
        {
            if (load_account_from_hkey( sub, name, provider_id, authority, &acct ))
            {
                if (count == cap)
                {
                    UINT32 ncap = cap ? cap * 2 : 4;
                    struct webcore_stored_account *p = realloc( list, ncap * sizeof(*p) );
                    if (!p) { webcore_stored_account_free( &acct ); RegCloseKey( sub ); break; }
                    list = p;
                    cap = ncap;
                }
                list[count++] = acct;
            }
            RegCloseKey( sub );
        }
    }

    RegCloseKey( root );
    if (out_list) *out_list = list;
    else
    {
        for (idx = 0; idx < count; idx++) webcore_stored_account_free( &list[idx] );
        free( list );
    }
    return count;
}

void webcore_store_delete_account( const WCHAR *account_id )
{
    WCHAR key_path[512];
    if (!account_id || !account_id[0]) return;
    swprintf( key_path, ARRAY_SIZE( key_path ), L"%s\\%s", WEBCORE_REG_ACCOUNTS_KEY, account_id );
    RegDeleteKeyW( HKEY_CURRENT_USER, key_path );
}
