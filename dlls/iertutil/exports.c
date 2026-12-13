/*
 * Clean-room Win11 iertutil.dll exports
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

#include <stdlib.h>
#include <string.h>
#include "private.h"
#include "urlmon.h"
#include "shlwapi.h"
#include "wininet.h"

WINE_DEFAULT_DEBUG_CHANNEL(iertutil);

static const WCHAR * const uri_property_names[] =
{
    L"Uri_PROPERTY_ABSOLUTE_URI",
    L"Uri_PROPERTY_AUTHORITY",
    L"Uri_PROPERTY_DISPLAY_URI",
    L"Uri_PROPERTY_DOMAIN",
    L"Uri_PROPERTY_EXTENSION",
    L"Uri_PROPERTY_FRAGMENT",
    L"Uri_PROPERTY_HOST",
    L"Uri_PROPERTY_PASSWORD",
    L"Uri_PROPERTY_PATH",
    L"Uri_PROPERTY_PATH_AND_QUERY",
    L"Uri_PROPERTY_QUERY",
    L"Uri_PROPERTY_RAW_URI",
    L"Uri_PROPERTY_SCHEME_NAME",
    L"Uri_PROPERTY_USER_INFO",
    L"Uri_PROPERTY_USER_NAME",
    L"Uri_PROPERTY_HOST_TYPE",
    L"Uri_PROPERTY_PORT",
    L"Uri_PROPERTY_SCHEME",
    L"Uri_PROPERTY_ZONE",
};

static const struct
{
    const WCHAR *mime;
    const char *mime_a;
    const WCHAR *ext;
} fast_mime_table[] =
{
    { L"text/html",                   "text/html",                   L".htm" },
    { L"text/plain",                  "text/plain",                  L".txt" },
    { L"text/richtext",               "text/richtext",               L".rtx" },
    { L"image/gif",                   "image/gif",                   L".gif" },
    { L"image/jpeg",                  "image/jpeg",                  L".jpg" },
    { L"image/pjpeg",                 "image/pjpeg",                 L".jpg" },
    { L"image/png",                   "image/png",                   L".png" },
    { L"image/x-png",                 "image/x-png",                 L".png" },
    { L"image/bmp",                   "image/bmp",                   L".bmp" },
    { L"image/tiff",                  "image/tiff",                  L".tif" },
    { L"image/x-icon",                "image/x-icon",                L".ico" },
    { L"application/octet-stream",    "application/octet-stream",    L".bin" },
    { L"application/x-javascript",    "application/x-javascript",    L".js"  },
    { L"application/javascript",      "application/javascript",      L".js"  },
    { L"text/css",                    "text/css",                    L".css" },
    { L"text/xml",                    "text/xml",                    L".xml" },
    { L"application/xml",             "application/xml",             L".xml" },
    { L"application/pdf",             "application/pdf",             L".pdf" },
    { L"application/json",            "application/json",            L".json" },
    { L"audio/mpeg",                  "audio/mpeg",                  L".mp3" },
    { L"video/mp4",                   "video/mp4",                   L".mp4" },
    { L"image/svg+xml",               "image/svg+xml",               L".svg" },
    { L"image/webp",                  "image/webp",                  L".webp" },
};

static BOOL fast_mime_filter_disabled[ARRAY_SIZE(fast_mime_table)];
static DWORD idn_settings = 0;

/***********************************************************************
 *      IsStringProperty (iertutil.@)
 */
BOOL WINAPI IsStringProperty(Uri_PROPERTY prop)
{
    TRACE("(%d)\n", prop);
    return (DWORD)prop <= Uri_PROPERTY_STRING_LAST;
}

/***********************************************************************
 *      IsDWORDProperty (iertutil.@)
 */
BOOL WINAPI IsDWORDProperty(Uri_PROPERTY prop)
{
    TRACE("(%d)\n", prop);
    return (DWORD)(prop - Uri_PROPERTY_DWORD_START) <= (Uri_PROPERTY_DWORD_LAST - Uri_PROPERTY_DWORD_START);
}

/***********************************************************************
 *      GetPropertyName (iertutil.@)
 */
LPCWSTR WINAPI GetPropertyName(Uri_PROPERTY prop)
{
    TRACE("(%d)\n", prop);
    if ((DWORD)prop >= ARRAY_SIZE(uri_property_names))
        return NULL;
    return uri_property_names[prop];
}

/***********************************************************************
 *      GetPropertyFromName (iertutil.@)
 */
BOOL WINAPI GetPropertyFromName(LPCWSTR name, Uri_PROPERTY *prop)
{
    unsigned int i;

    TRACE("(%s, %p)\n", debugstr_w(name), prop);

    if (!prop) return FALSE;
    *prop = 0;
    if (!name) return FALSE;

    for (i = 0; i < ARRAY_SIZE(uri_property_names); i++)
    {
        if (!lstrcmpW(name, uri_property_names[i]))
        {
            *prop = (Uri_PROPERTY)i;
            return TRUE;
        }
    }
    return FALSE;
}

/***********************************************************************
 *      GetPortFromUrlScheme (iertutil.@)
 */
BOOL WINAPI GetPortFromUrlScheme(URL_SCHEME scheme, DWORD *port)
{
    TRACE("(%d, %p)\n", scheme, port);

    if (!port) return FALSE;
    *port = 0;

    switch (scheme)
    {
    case URL_SCHEME_FTP:    *port = INTERNET_DEFAULT_FTP_PORT;    return TRUE;
    case URL_SCHEME_HTTP:   *port = INTERNET_DEFAULT_HTTP_PORT;   return TRUE;
    case URL_SCHEME_GOPHER: *port = INTERNET_DEFAULT_GOPHER_PORT; return TRUE;
    case URL_SCHEME_NNTP:   *port = 119;                          return TRUE;
    case URL_SCHEME_TELNET: *port = 23;                           return TRUE;
    case URL_SCHEME_WAIS:   *port = 210;                          return TRUE;
    case URL_SCHEME_HTTPS:  *port = INTERNET_DEFAULT_HTTPS_PORT;  return TRUE;
    default:                return FALSE;
    }
}

/***********************************************************************
 *      CreateUriFromMultiByteString (iertutil.@)
 */
HRESULT WINAPI CreateUriFromMultiByteString(LPCSTR uri, DWORD encoding_flags, DWORD codepage,
        DWORD create_flags, DWORD_PTR reserved, IUri **out)
{
    UINT cp = codepage ? codepage : CP_ACP;
    WCHAR *uri_w;
    int len;
    HRESULT hr;

    TRACE("(%s, %#lx, %lu, %#lx, %Ix, %p)\n", debugstr_a(uri), encoding_flags, codepage,
            create_flags, reserved, out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri) return E_INVALIDARG;

    if (encoding_flags & 0x00000001)
        cp = CP_UTF8;

    len = MultiByteToWideChar(cp, 0, uri, -1, NULL, 0);
    if (len <= 0)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!(uri_w = malloc((size_t)len * sizeof(WCHAR))))
        return E_OUTOFMEMORY;

    MultiByteToWideChar(cp, 0, uri, -1, uri_w, len);
    hr = CreateUri(uri_w, create_flags, reserved, out);
    free(uri_w);
    return hr;
}

/***********************************************************************
 *      CreateUriPriv (iertutil.@)
 */
HRESULT WINAPI CreateUriPriv(LPCWSTR uri, LPCWSTR fragment, DWORD flags, DWORD_PTR reserved,
        LPCWSTR scheme, DWORD codepage, DWORD extra_flags, IUri **out)
{
    TRACE("(%s, %s, %#lx, %Ix, %s, %lu, %#lx, %p)\n", debugstr_w(uri), debugstr_w(fragment),
            flags, reserved, debugstr_w(scheme), codepage, extra_flags, out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri) return E_INVALIDARG;

    if (fragment)
        return CreateUriWithFragment(uri, fragment, flags, reserved, out);
    return CreateUri(uri, flags, reserved, out);
}

/***********************************************************************
 *      GetIUriPriv (iertutil.@)
 */
HRESULT WINAPI GetIUriPriv(IUri *uri, void **out)
{
    FIXME("(%p, %p)\n", uri, out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri) return E_INVALIDARG;

    return E_NOINTERFACE;
}

/***********************************************************************
 *      GetIUriPriv2 (iertutil.@)
 */
HRESULT WINAPI GetIUriPriv2(IUri *uri, void **out)
{
    FIXME("(%p, %p)\n", uri, out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri) return E_INVALIDARG;

    return E_NOINTERFACE;
}

/***********************************************************************
 *      PrivateCoInternetCanonicalizeIUri (iertutil.@)
 */
HRESULT WINAPI PrivateCoInternetCanonicalizeIUri(IUri *uri, DWORD flags, IUri **out,
        DWORD_PTR reserved, IUnknown *protocol_info)
{
    BSTR raw = NULL;
    HRESULT hr;

    TRACE("(%p, %#lx, %p, %Ix, %p)\n", uri, flags, out, reserved, protocol_info);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!uri) return E_INVALIDARG;

    hr = IUri_GetAbsoluteUri(uri, &raw);
    if (FAILED(hr) || !raw)
        hr = IUri_GetRawUri(uri, &raw);
    if (SUCCEEDED(hr) && raw)
    {
        hr = CreateUri(raw, flags ? flags : Uri_CREATE_CANONICALIZE, reserved, out);
        SysFreeString(raw);
        if (SUCCEEDED(hr))
            return hr;
    }

    IUri_AddRef(uri);
    *out = uri;
    return S_OK;
}

/***********************************************************************
 *      IntlPercentEncodeNormalize (iertutil.@)
 */
HRESULT WINAPI IntlPercentEncodeNormalize(LPCWSTR src, DWORD src_len, LPWSTR dst, DWORD *dst_len)
{
    DWORD copy_len;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_wn(src, src_len), src_len, dst, dst_len);

    if (!dst_len) return E_POINTER;
    if (!src)
    {
        *dst_len = 0;
        return E_INVALIDARG;
    }

    copy_len = src_len;
    if (!dst || *dst_len < copy_len + 1)
    {
        *dst_len = copy_len + 1;
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    if (copy_len)
        memcpy(dst, src, copy_len * sizeof(WCHAR));
    dst[copy_len] = 0;
    *dst_len = copy_len;
    return S_OK;
}

/***********************************************************************
 *      IsDriveAndNotIPv6 (iertutil.@)
 */
BOOL WINAPI IsDriveAndNotIPv6(LPCWSTR str)
{
    WCHAR ch;

    TRACE("(%s)\n", debugstr_w(str));

    if (!str || !str[0]) return FALSE;
    if (str[0] == '/' || str[0] == '\\')
        str++;
    ch = str[0];
    if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')))
        return FALSE;
    if (str[1] != ':' && str[1] != '|')
        return FALSE;
    return str[2] == 0 || str[2] == '/' || str[2] == '\\';
}

/***********************************************************************
 *      CreateStringHashN (iertutil.@)
 */
DWORD WINAPI CreateStringHashN(const BYTE *data, DWORD len)
{
    DWORD hash = 2166136261u;
    DWORD i;

    TRACE("(%p, %lu)\n", data, len);

    if (!data || !len) return 0;

    for (i = 0; i < len; i++)
    {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

/***********************************************************************
 *      FastMimeLookupKnownType (iertutil.@)
 */
LPCWSTR WINAPI FastMimeLookupKnownType(LPCWSTR mime)
{
    unsigned int i;

    TRACE("(%s)\n", debugstr_w(mime));

    if (!mime) return NULL;
    for (i = 0; i < ARRAY_SIZE(fast_mime_table); i++)
    {
        if (!wcsicmp(mime, fast_mime_table[i].mime))
            return fast_mime_table[i].mime;
    }
    return NULL;
}

/***********************************************************************
 *      FastMimeGetFileExtension (iertutil.@)
 */
HRESULT WINAPI FastMimeGetFileExtension(LPCSTR mime, DWORD mime_len, LPWSTR ext_buf,
        DWORD ext_buf_len, DWORD *out_len)
{
    unsigned int i;
    DWORD len = 0;

    TRACE("(%s, %lu, %p, %lu, %p)\n", debugstr_an(mime, mime_len), mime_len, ext_buf,
            ext_buf_len, out_len);

    if (out_len) *out_len = 0;
    if (!mime || !mime_len) return E_INVALIDARG;

    while (len < mime_len && mime[len] != ';')
        len++;

    for (i = 0; i < ARRAY_SIZE(fast_mime_table); i++)
    {
        if (strlen(fast_mime_table[i].mime_a) == len && !_strnicmp(mime, fast_mime_table[i].mime_a, len))
        {
            DWORD elen = (DWORD)wcslen(fast_mime_table[i].ext);
            if (out_len) *out_len = elen;
            if (!ext_buf || ext_buf_len <= elen)
                return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
            memcpy(ext_buf, fast_mime_table[i].ext, (elen + 1) * sizeof(WCHAR));
            return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

/***********************************************************************
 *      FastMimeGetIsMimeFilterEnabled (iertutil.@)
 */
BOOL WINAPI FastMimeGetIsMimeFilterEnabled(LPCWSTR mime)
{
    unsigned int i;

    TRACE("(%s)\n", debugstr_w(mime));

    if (!mime) return TRUE;
    for (i = 0; i < ARRAY_SIZE(fast_mime_table); i++)
    {
        if (mime == fast_mime_table[i].mime || !wcsicmp(mime, fast_mime_table[i].mime))
            return !fast_mime_filter_disabled[i];
    }
    return TRUE;
}

/***********************************************************************
 *      FastMimeSetIsMimeFilterEnabled (iertutil.@)
 */
void WINAPI FastMimeSetIsMimeFilterEnabled(LPCWSTR mime, BOOL enabled)
{
    unsigned int i;

    TRACE("(%s, %d)\n", debugstr_w(mime), enabled);

    if (!mime) return;
    for (i = 0; i < ARRAY_SIZE(fast_mime_table); i++)
    {
        if (mime == fast_mime_table[i].mime || !wcsicmp(mime, fast_mime_table[i].mime))
        {
            fast_mime_filter_disabled[i] = !enabled;
            return;
        }
    }
}

/***********************************************************************
 *      GetIDNSettingsForIE (iertutil.@)
 */
DWORD WINAPI GetIDNSettingsForIE(void)
{
    TRACE("()\n");
    return idn_settings;
}

/***********************************************************************
 *      ResetIDNLanguageData (iertutil.@)
 */
void WINAPI ResetIDNLanguageData(void)
{
    TRACE("()\n");
}

/***********************************************************************
 *      IEGetFrameUtilExports (iertutil.@)
 */
void * WINAPI IEGetFrameUtilExports(void)
{
    TRACE("()\n");
    return NULL;
}

/***********************************************************************
 *      IEGetProcessModule (iertutil.@)
 */
void * WINAPI IEGetProcessModule(void)
{
    TRACE("()\n");
    return NULL;
}

/***********************************************************************
 *      IEGetTabWindowExports (iertutil.@)
 */
void * WINAPI IEGetTabWindowExports(void)
{
    TRACE("()\n");
    return NULL;
}

/***********************************************************************
 *      IUriBuilderInternalCreateDomain (iertutil.@)
 */
HRESULT WINAPI IUriBuilderInternalCreateDomain(DWORD reserved, LPCWSTR host, DWORD host_len,
        DWORD host_type, DWORD flags, LPWSTR *domain_out, DWORD *domain_len_out)
{
    const WCHAR *last_dot = NULL, *prev_dot = NULL, *start;
    DWORD i, len;
    LPWSTR buf;

    TRACE("(%#lx, %s, %lu, %lu, %#lx, %p, %p)\n", reserved, debugstr_wn(host, host_len),
            host_len, host_type, flags, domain_out, domain_len_out);

    if (!domain_out || !domain_len_out) return E_POINTER;
    *domain_out = NULL;
    *domain_len_out = 0;
    if (!host || !host_len || host_type != Uri_HOST_DNS)
        return S_FALSE;

    for (i = 0; i < host_len; i++)
    {
        if (host[i] == '.')
        {
            prev_dot = last_dot;
            last_dot = host + i;
        }
    }
    if (!last_dot)
        return S_FALSE;

    start = prev_dot ? prev_dot + 1 : host;
    len = (DWORD)((host + host_len) - start);
    if (!(buf = CoTaskMemAlloc((len + 1) * sizeof(WCHAR))))
        return E_OUTOFMEMORY;
    memcpy(buf, start, len * sizeof(WCHAR));
    buf[len] = 0;
    *domain_out = buf;
    *domain_len_out = len;
    return S_OK;
}

/***********************************************************************
 *      UriFromHostAndScheme (iertutil.@)
 */
HRESULT WINAPI UriFromHostAndScheme(DWORD host_type, LPCWSTR host, DWORD host_len,
        URL_SCHEME scheme, LPCWSTR scheme_name, DWORD scheme_len, DWORD flags, IUri **out)
{
    const WCHAR *sname = scheme_name;
    DWORD slen = scheme_len;
    WCHAR *buf;
    size_t total;
    HRESULT hr;

    TRACE("(%lu, %s, %lu, %d, %s, %lu, %#lx, %p)\n", host_type, debugstr_wn(host, host_len),
            host_len, scheme, debugstr_wn(scheme_name, scheme_len), scheme_len, flags, out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!host || !host_len) return E_INVALIDARG;

    if (!sname || !slen)
    {
        switch (scheme)
        {
        case URL_SCHEME_HTTP:  sname = L"http";  slen = 4; break;
        case URL_SCHEME_HTTPS: sname = L"https"; slen = 5; break;
        case URL_SCHEME_FTP:   sname = L"ftp";   slen = 3; break;
        case URL_SCHEME_FILE:  sname = L"file";  slen = 4; break;
        default:               return E_INVALIDARG;
        }
    }

    total = (size_t)slen + 3 + (size_t)host_len + 2;
    if (!(buf = malloc(total * sizeof(WCHAR))))
        return E_OUTOFMEMORY;

    memcpy(buf, sname, slen * sizeof(WCHAR));
    buf[slen] = ':';
    buf[slen + 1] = '/';
    buf[slen + 2] = '/';
    memcpy(buf + slen + 3, host, host_len * sizeof(WCHAR));
    buf[slen + 3 + host_len] = '/';
    buf[slen + 4 + host_len] = 0;

    hr = CreateUri(buf, flags, 0, out);
    free(buf);
    return hr;
}

/***********************************************************************
 *      ImpersonateUser (iertutil.@)
 */
HRESULT WINAPI ImpersonateUser(HANDLE token)
{
    FIXME("(%p): stub\n", token);
    if (!token) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 *      RevertImpersonate (iertutil.@)
 */
void WINAPI RevertImpersonate(void)
{
    TRACE("()\n");
}

/***********************************************************************
 *      OutOfProcessExceptionEventCallback (iertutil.@)
 */
HRESULT WINAPI OutOfProcessExceptionEventCallback(void *context, const void *exception_info,
        BOOL *claimed, WCHAR *event_name, DWORD *name_size, DWORD *sig_count)
{
    FIXME("(%p, %p, %p, %p, %p, %p)\n", context, exception_info, claimed, event_name, name_size, sig_count);
    if (claimed) *claimed = FALSE;
    return S_OK;
}

/***********************************************************************
 *      OutOfProcessExceptionEventDebuggerLaunchCallback (iertutil.@)
 */
HRESULT WINAPI OutOfProcessExceptionEventDebuggerLaunchCallback(void *context, const void *exception_info,
        BOOL *custom_debugger, WCHAR *debugger_launch, DWORD *launch_size, BOOL *auto_launch)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", context, exception_info, custom_debugger,
            debugger_launch, launch_size, auto_launch);
    if (custom_debugger) *custom_debugger = FALSE;
    if (auto_launch) *auto_launch = FALSE;
    return S_OK;
}

/***********************************************************************
 *      OutOfProcessExceptionEventSignatureCallback (iertutil.@)
 */
HRESULT WINAPI OutOfProcessExceptionEventSignatureCallback(void *context, const void *exception_info,
        DWORD index, WCHAR *name, DWORD *name_size, WCHAR *value, DWORD *value_size)
{
    FIXME("(%p, %p, %lu, %p, %p, %p, %p)\n", context, exception_info, index, name, name_size,
            value, value_size);
    return E_INVALIDARG;
}

/***********************************************************************
 *      ResetIEExtensibility (iertutil.@)
 */
HRESULT WINAPI ResetIEExtensibility(void)
{
    FIXME("()\n");
    return S_OK;
}

/***********************************************************************
 *      ResetIERegistrySettings (iertutil.@)
 */
HRESULT WINAPI ResetIERegistrySettings(HWND hwnd, LPCWSTR reserved, DWORD flags,
        DWORD arg4, DWORD arg5)
{
    FIXME("(%p, %s, %#lx, %#lx, %#lx)\n", hwnd, debugstr_w(reserved), flags, arg4, arg5);
    return S_OK;
}

/***********************************************************************
 *      RetiredOrdinal (iertutil.@)
 */
void WINAPI RetiredOrdinal(void)
{
    TRACE("()\n");
}
