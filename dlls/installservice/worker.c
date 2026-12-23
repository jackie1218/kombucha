/*
 * Microsoft Store Install Service (InstallService.dll) - Background Download & MSIX Install Worker
 *
 * Resolves Microsoft Store product BigIds via DisplayCatalog + Windows Update FE3 SOAP,
 * downloads the package and any missing framework dependencies with progress/pause/cancel
 * reporting, and installs them via msixinstaller.exe.
 *
 * Copyright (C) 2026 Wine contributors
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
#include <ctype.h>
#include "private.h"
#include "winhttp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(installservice);

#define MAX_HTTP_RESPONSE_BYTES (8 * 1024 * 1024)
#define MAX_FE3_PACKAGES        64
#define MAX_INSTALL_QUEUE       8

struct byte_buf
{
    char *data;
    size_t len;
    size_t cap;
};

static BOOL buf_append(struct byte_buf *b, const void *src, size_t n)
{
    if (b->len + n + 1 > MAX_HTTP_RESPONSE_BYTES) return FALSE;
    if (b->len + n + 1 > b->cap)
    {
        size_t ncap = b->cap ? b->cap * 2 : 16384;
        char *ndata;
        while (ncap < b->len + n + 1) ncap *= 2;
        ndata = realloc(b->data, ncap);
        if (!ndata) return FALSE;
        b->data = ndata;
        b->cap = ncap;
    }
    memcpy(b->data + b->len, src, n);
    b->len += n;
    b->data[b->len] = '\0';
    return TRUE;
}

static void buf_free(struct byte_buf *b)
{
    free(b->data);
    b->data = NULL;
    b->len = b->cap = 0;
}

static BOOL is_store_big_id(const WCHAR *id)
{
    size_t i, len;

    if (!id) return FALSE;
    len = wcslen(id);
    if (len != 12) return FALSE;
    for (i = 0; i < len; i++)
    {
        if (!iswalnum(id[i])) return FALSE;
    }
    return TRUE;
}

static void make_guid_string_a(char out[40])
{
    GUID g;
    if (FAILED(CoCreateGuid(&g)))
    {
        memset(&g, 0, sizeof(g));
        g.Data1 = GetTickCount();
    }
    snprintf(out, 40, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             (unsigned long)g.Data1, g.Data2, g.Data3,
             g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
             g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
}

static void format_utc_time_a(int offset_minutes, char out[32])
{
    FILETIME ft;
    ULARGE_INTEGER uli;
    SYSTEMTIME st;

    GetSystemTimeAsFileTime(&ft);
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    uli.QuadPart += (LONGLONG)offset_minutes * 60 * 10000000LL;
    ft.dwLowDateTime = uli.LowPart;
    ft.dwHighDateTime = uli.HighPart;
    FileTimeToSystemTime(&ft, &st);
    snprintf(out, 32, "%04u-%02u-%02uT%02u:%02u:%02uZ",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

static BOOL parse_url_w(const WCHAR *url, WCHAR *host, DWORD host_cap,
                        WCHAR *path, DWORD path_cap, INTERNET_PORT *port, BOOL *is_https)
{
    URL_COMPONENTSW uc;

    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = host_cap;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = path_cap;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) return FALSE;
    *port = uc.nPort;
    *is_https = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    return TRUE;
}

static BOOL send_request_with_tls_fallback(HINTERNET req, const WCHAR *headers,
                                           const void *body, DWORD body_len, BOOL is_https)
{
    if (WinHttpSendRequest(req, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS,
                           headers ? (DWORD)-1 : 0,
                           (LPVOID)(body ? body : WINHTTP_NO_REQUEST_DATA),
                           body_len, body_len, 0))
        return TRUE;

    if (is_https && GetLastError() == ERROR_WINHTTP_SECURE_FAILURE)
    {
        DWORD flags = SECURITY_FLAG_IGNORE_UNKNOWN_CA |
                      SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
                      SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
        WinHttpSetOption(req, WINHTTP_OPTION_SECURITY_FLAGS, &flags, sizeof(flags));
        return WinHttpSendRequest(req, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS,
                                  headers ? (DWORD)-1 : 0,
                                  (LPVOID)(body ? body : WINHTTP_NO_REQUEST_DATA),
                                  body_len, body_len, 0);
    }
    return FALSE;
}

static HRESULT http_request_mem(IAppInstallItem *item, HINTERNET session,
                                const WCHAR *method, const WCHAR *url,
                                const WCHAR *headers, const void *body, DWORD body_len,
                                struct byte_buf *out, DWORD *status_out)
{
    WCHAR host[256], path[2048];
    INTERNET_PORT port = 0;
    BOOL is_https = FALSE;
    HINTERNET conn = NULL, req = NULL;
    DWORD status = 0, status_sz = sizeof(status);
    char chunk[16384];
    DWORD avail = 0, read = 0;
    HRESULT hr = E_FAIL;

    if (!parse_url_w(url, host, ARRAY_SIZE(host), path, ARRAY_SIZE(path), &port, &is_https))
        return E_INVALIDARG;

    conn = WinHttpConnect(session, host, port, 0);
    if (!conn) return HRESULT_FROM_WIN32(GetLastError());

    req = WinHttpOpenRequest(conn, method, path, NULL, WINHTTP_NO_REFERER,
                             WINHTTP_DEFAULT_ACCEPT_TYPES,
                             is_https ? WINHTTP_FLAG_SECURE : 0);
    if (!req)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        WinHttpCloseHandle(conn);
        return hr;
    }

    app_install_item_set_abort_handle(item, req);

    if (!send_request_with_tls_fallback(req, headers, body, body_len, is_https) ||
        !WinHttpReceiveResponse(req, NULL))
    {
        DWORD err = GetLastError();
        hr = (app_install_item_get_state(item) == AppInstallState_Canceled)
             ? HRESULT_FROM_WIN32(ERROR_CANCELLED)
             : HRESULT_FROM_WIN32(err);
        goto done;
    }

    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz, WINHTTP_NO_HEADER_INDEX);
    if (status_out) *status_out = status;

    if (out)
    {
        while (WinHttpQueryDataAvailable(req, &avail) && avail > 0)
        {
            DWORD to_read = avail < sizeof(chunk) ? avail : sizeof(chunk);
            if (!WinHttpReadData(req, chunk, to_read, &read) || read == 0)
                break;
            if (!buf_append(out, chunk, read))
            {
                hr = E_OUTOFMEMORY;
                goto done;
            }
            if (app_install_item_get_state(item) == AppInstallState_Canceled)
            {
                hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
                goto done;
            }
        }
    }

    hr = (status >= 200 && status < 300) ? S_OK : E_FAIL;

done:
    if (app_install_item_take_abort_handle(item, req))
        WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    return hr;
}

/* Extract a JSON string value for key, supporting both "key":"val" and \"key\":\"val\" */
static BOOL json_extract_string(const char *json, const char *key, char *out, size_t cap)
{
    const char *p = json;
    size_t klen = strlen(key);

    if (!json || !key || !out || !cap) return FALSE;
    out[0] = '\0';

    while ((p = strstr(p, key)) != NULL)
    {
        const char *q = p + klen;
        BOOL escaped = (p > json && p[-1] == '"' && p - json >= 2 && p[-2] == '\\');

        if (p == json || p[-1] != '"')
        {
            p += klen;
            continue;
        }

        if (escaped)
        {
            if (q[0] != '\\' || q[1] != '"') { p += klen; continue; }
            q += 2;
        }
        else
        {
            if (q[0] != '"') { p += klen; continue; }
            q += 1;
        }

        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') q++;
        if (*q != ':') { p += klen; continue; }
        q++;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') q++;

        if (escaped)
        {
            if (q[0] != '\\' || q[1] != '"') { p += klen; continue; }
            q += 2;
        }
        else
        {
            if (*q != '"') { p += klen; continue; }
            q += 1;
        }

        {
            size_t o = 0;
            while (*q && o + 1 < cap)
            {
                if (escaped && q[0] == '\\' && q[1] == '"') break;
                if (!escaped && *q == '"') break;
                if (!escaped && *q == '\\' && q[1])
                {
                    q++;
                    out[o++] = *q++;
                    continue;
                }
                out[o++] = *q++;
            }
            out[o] = '\0';
            if (out[0]) return TRUE;
        }
        p += klen;
    }
    return FALSE;
}

static BOOL xml_extract_tag(const char *xml, const char *open_tag, const char *close_tag,
                            char *out, size_t cap)
{
    const char *s = strstr(xml, open_tag);
    const char *e;
    size_t len;

    if (!s || !out || !cap) return FALSE;
    s += strlen(open_tag);
    e = strstr(s, close_tag);
    if (!e) return FALSE;
    len = (size_t)(e - s);
    if (len >= cap) len = cap - 1;
    memcpy(out, s, len);
    out[len] = '\0';
    return len > 0;
}

static void xml_unescape_inplace(char *s)
{
    char *r = s, *w = s;
    while (*r)
    {
        if (*r == '&')
        {
            if (!strncmp(r, "&lt;", 4)) { *w++ = '<'; r += 4; continue; }
            if (!strncmp(r, "&gt;", 4)) { *w++ = '>'; r += 4; continue; }
            if (!strncmp(r, "&amp;", 5)) { *w++ = '&'; r += 5; continue; }
            if (!strncmp(r, "&quot;", 6)) { *w++ = '"'; r += 6; continue; }
            if (!strncmp(r, "&apos;", 6)) { *w++ = '\''; r += 6; continue; }
        }
        *w++ = *r++;
    }
    *w = '\0';
}

static BOOL xml_extract_attr(const char *xml, const char *attr_eq_quote, char *out, size_t cap)
{
    const char *s = strstr(xml, attr_eq_quote);
    const char *e;
    size_t len;

    if (!s || !out || !cap) return FALSE;
    s += strlen(attr_eq_quote);
    e = strchr(s, '"');
    if (!e) return FALSE;
    len = (size_t)(e - s);
    if (len >= cap) len = cap - 1;
    memcpy(out, s, len);
    out[len] = '\0';
    return len > 0;
}

struct fe3_pkg
{
    char update_id[64];
    char revision[16];
    char moniker[256];
    char name[128];
    char pfn[192];
    char arch[16];
    char res_id[64];
    char pub_id[32];
    UINT64 ver[4];
    BOOL is_bundle;
};

static BOOL parse_package_moniker(const char *moniker, struct fe3_pkg *pkg)
{
    const char *p1, *p2, *p3, *p4;
    char ver_str[64];
    unsigned long long v0 = 0, v1 = 0, v2 = 0, v3 = 0;

    p1 = strchr(moniker, '_');
    if (!p1) return FALSE;
    p2 = strchr(p1 + 1, '_');
    if (!p2) return FALSE;
    p3 = strchr(p2 + 1, '_');
    if (!p3) return FALSE;
    p4 = strchr(p3 + 1, '_');
    if (!p4) return FALSE;

    if ((size_t)(p1 - moniker) >= sizeof(pkg->name)) return FALSE;
    memcpy(pkg->name, moniker, (size_t)(p1 - moniker));
    pkg->name[p1 - moniker] = '\0';

    if ((size_t)(p2 - (p1 + 1)) >= sizeof(ver_str)) return FALSE;
    memcpy(ver_str, p1 + 1, (size_t)(p2 - (p1 + 1)));
    ver_str[p2 - (p1 + 1)] = '\0';
    sscanf(ver_str, "%llu.%llu.%llu.%llu", &v0, &v1, &v2, &v3);
    pkg->ver[0] = v0;
    pkg->ver[1] = v1;
    pkg->ver[2] = v2;
    pkg->ver[3] = v3;

    if ((size_t)(p3 - (p2 + 1)) >= sizeof(pkg->arch)) return FALSE;
    memcpy(pkg->arch, p2 + 1, (size_t)(p3 - (p2 + 1)));
    pkg->arch[p3 - (p2 + 1)] = '\0';

    if ((size_t)(p4 - (p3 + 1)) >= sizeof(pkg->res_id)) return FALSE;
    memcpy(pkg->res_id, p3 + 1, (size_t)(p4 - (p3 + 1)));
    pkg->res_id[p4 - (p3 + 1)] = '\0';

    snprintf(pkg->pub_id, sizeof(pkg->pub_id), "%s", p4 + 1);
    snprintf(pkg->pfn, sizeof(pkg->pfn), "%s_%s", pkg->name, pkg->pub_id);
    pkg->is_bundle = (strcmp(pkg->res_id, "~") == 0);
    return TRUE;
}

static int compare_pkg_ver(const struct fe3_pkg *a, const struct fe3_pkg *b)
{
    int i;
    for (i = 0; i < 4; i++)
    {
        if (a->ver[i] < b->ver[i]) return -1;
        if (a->ver[i] > b->ver[i]) return 1;
    }
    return 0;
}

static int score_pkg_arch(const struct fe3_pkg *pkg)
{
    /* Reject resource split packages */
    if (pkg->res_id[0] && !pkg->is_bundle) return 0;

    if (!_stricmp(pkg->arch, "x64")) return 5;
    if (!_stricmp(pkg->arch, "neutral") && pkg->is_bundle) return 4;
    if (!_stricmp(pkg->arch, "neutral")) return 3;
    if (!_stricmp(pkg->arch, "x86")) return 2;
    return 0;
}

static BOOL is_framework_installed(const struct fe3_pkg *pkg)
{
    WCHAR pattern[512];
    WCHAR name_w[128], arch_w[16], pub_w[32];
    WIN32_FIND_DATAW fd;
    HANDLE h;

    MultiByteToWideChar(CP_UTF8, 0, pkg->name, -1, name_w, ARRAY_SIZE(name_w));
    MultiByteToWideChar(CP_UTF8, 0, pkg->arch, -1, arch_w, ARRAY_SIZE(arch_w));
    MultiByteToWideChar(CP_UTF8, 0, pkg->pub_id, -1, pub_w, ARRAY_SIZE(pub_w));

    swprintf(pattern, ARRAY_SIZE(pattern),
             L"C:\\Program Files\\WindowsApps\\%s_*_%s_*_%s", name_w, arch_w, pub_w);
    h = FindFirstFileW(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        FindClose(h);
        return TRUE;
    }
    return FALSE;
}

static BOOL ends_with_ci(const char *s, const char *suffix)
{
    size_t slen = strlen(s), suflen = strlen(suffix);
    if (slen < suflen) return FALSE;
    return !_stricmp(s + slen - suflen, suffix);
}

static BOOL is_encrypted_or_blockmap_name(const char *fname)
{
    return ends_with_ci(fname, ".BlockMap") ||
           ends_with_ci(fname, ".eappx") ||
           ends_with_ci(fname, ".emsix") ||
           ends_with_ci(fname, ".eappxbundle") ||
           ends_with_ci(fname, ".emsixbundle");
}

static BOOL is_installable_pkg_name(const char *fname)
{
    return ends_with_ci(fname, ".appx") ||
           ends_with_ci(fname, ".msix") ||
           ends_with_ci(fname, ".appxbundle") ||
           ends_with_ci(fname, ".msixbundle");
}

static void extract_filename_from_disposition(const WCHAR *disp, char *out, size_t cap)
{
    const WCHAR *p;
    char tmp[256];
    int n;

    out[0] = '\0';
    if (!disp || !disp[0]) return;
    p = wcsstr(disp, L"filename=");
    if (!p) p = wcsstr(disp, L"FILENAME=");
    if (!p) return;
    p += 9;
    if (*p == '"') p++;
    n = WideCharToMultiByte(CP_UTF8, 0, p, -1, tmp, sizeof(tmp), NULL, NULL);
    if (n <= 0) return;
    {
        char *end = tmp;
        while (*end && *end != ';' && *end != '"' && *end != '\r' && *end != '\n') end++;
        *end = '\0';
    }
    snprintf(out, cap, "%s", tmp);
}

static BOOL probe_download_url(IAppInstallItem *item, HINTERNET session, const char *url_a,
                               char *filename_out, size_t fname_cap, UINT64 *size_out)
{
    WCHAR url_w[2048], host[256], path[2048];
    INTERNET_PORT port = 0;
    BOOL is_https = FALSE;
    HINTERNET conn = NULL, req = NULL;
    DWORD status = 0, sz = sizeof(status);
    WCHAR disp[512] = { 0 };
    DWORD disp_sz = sizeof(disp);
    WCHAR clen[64] = { 0 };
    DWORD clen_sz = sizeof(clen);
    BOOL ok = FALSE;

    filename_out[0] = '\0';
    *size_out = 0;

    MultiByteToWideChar(CP_UTF8, 0, url_a, -1, url_w, ARRAY_SIZE(url_w));
    if (!parse_url_w(url_w, host, ARRAY_SIZE(host), path, ARRAY_SIZE(path), &port, &is_https))
        return FALSE;

    conn = WinHttpConnect(session, host, port, 0);
    if (!conn) return FALSE;
    req = WinHttpOpenRequest(conn, L"HEAD", path, NULL, WINHTTP_NO_REFERER,
                             WINHTTP_DEFAULT_ACCEPT_TYPES,
                             is_https ? WINHTTP_FLAG_SECURE : 0);
    if (!req)
    {
        WinHttpCloseHandle(conn);
        return FALSE;
    }

    app_install_item_set_abort_handle(item, req);

    if (send_request_with_tls_fallback(req, NULL, NULL, 0, is_https) &&
        WinHttpReceiveResponse(req, NULL))
    {
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
        if (status >= 200 && status < 300)
        {
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_DISPOSITION,
                                    WINHTTP_HEADER_NAME_BY_INDEX, disp, &disp_sz, WINHTTP_NO_HEADER_INDEX))
                extract_filename_from_disposition(disp, filename_out, fname_cap);
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH,
                                    WINHTTP_HEADER_NAME_BY_INDEX, clen, &clen_sz, WINHTTP_NO_HEADER_INDEX))
                *size_out = _wcstoui64(clen, NULL, 10);
            ok = TRUE;
        }
    }

    if (app_install_item_take_abort_handle(item, req))
        WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    return ok;
}

static HRESULT fe3_resolve_download_url(IAppInstallItem *item, HINTERNET session,
                                        const struct fe3_pkg *pkg,
                                        char *best_url, size_t url_cap,
                                        char *best_filename, size_t fname_cap,
                                        UINT64 *best_size)
{
    char created[32], expires[32], msgid[40];
    char req_xml[4096];
    struct byte_buf resp = { 0 };
    HRESULT hr;
    const char *p;
    UINT64 chosen_size = 0;
    BOOL found_named_pkg = FALSE;

    best_url[0] = '\0';
    best_filename[0] = '\0';
    *best_size = 0;

    format_utc_time_a(0, created);
    format_utc_time_a(5, expires);
    make_guid_string_a(msgid);

    snprintf(req_xml, sizeof(req_xml),
        "<s:Envelope xmlns:a=\"http://www.w3.org/2005/08/addressing\" xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\">"
        "<s:Header>"
        "<a:Action s:mustUnderstand=\"1\">http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService/GetExtendedUpdateInfo2</a:Action>"
        "<a:MessageID>urn:uuid:%s</a:MessageID>"
        "<a:To s:mustUnderstand=\"1\">https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx/secured</a:To>"
        "<o:Security s:mustUnderstand=\"1\" xmlns:o=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\">"
        "<Timestamp xmlns=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\">"
        "<Created>%s</Created><Expires>%s</Expires></Timestamp>"
        "<wuws:WindowsUpdateTicketsToken wsu:id=\"ClientMSA\" "
        "xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\" "
        "xmlns:wuws=\"http://schemas.microsoft.com/msus/2014/10/WindowsUpdateAuthorization\">"
        "<TicketType Name=\"MSA\" Version=\"1.0\" Policy=\"MBI_SSL\"><User/></TicketType>"
        "</wuws:WindowsUpdateTicketsToken></o:Security></s:Header>"
        "<s:Body><GetExtendedUpdateInfo2 xmlns=\"http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService\">"
        "<updateIDs><UpdateIdentity><UpdateID>%s</UpdateID><RevisionNumber>%s</RevisionNumber></UpdateIdentity></updateIDs>"
        "<infoTypes><XmlUpdateFragmentType>FileUrl</XmlUpdateFragmentType></infoTypes>"
        "<deviceAttributes>E:BranchReadinessLevel=CBB&amp;FlightRing=Retail&amp;InstallLanguage=en-US&amp;"
        "OSUILocale=en-US&amp;InstallationType=Client&amp;OSSkuId=48&amp;App=WU&amp;"
        "OSArchitecture=AMD64&amp;OSVersion=10.0.22621.2428&amp;DeviceFamily=Windows.Desktop</deviceAttributes>"
        "</GetExtendedUpdateInfo2></s:Body></s:Envelope>",
        msgid, created, expires, pkg->update_id, pkg->revision);

    hr = http_request_mem(item, session, L"POST",
                          L"https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx/secured",
                          L"Content-Type: application/soap+xml; charset=utf-8\r\n",
                          req_xml, (DWORD)strlen(req_xml), &resp, NULL);
    if (FAILED(hr) || !resp.data)
    {
        buf_free(&resp);
        return FAILED(hr) ? hr : E_FAIL;
    }

    p = resp.data;
    while ((p = strstr(p, "<Url>")) != NULL)
    {
        const char *e = strstr(p + 5, "</Url>");
        char url[2048], fname[256];
        UINT64 fsize = 0;
        size_t len;

        if (!e) break;
        len = (size_t)(e - (p + 5));
        if (len < sizeof(url))
        {
            memcpy(url, p + 5, len);
            url[len] = '\0';
            xml_unescape_inplace(url);

            if (probe_download_url(item, session, url, fname, sizeof(fname), &fsize))
            {
                TRACE("FE3 candidate for %s: %s (%llu bytes)\n", pkg->moniker, fname, (unsigned long long)fsize);
                if (fname[0] && is_encrypted_or_blockmap_name(fname))
                {
                    /* Skip blockmaps and encrypted packages */
                }
                else if (is_installable_pkg_name(fname))
                {
                    if (!found_named_pkg || fsize > chosen_size)
                    {
                        snprintf(best_url, url_cap, "%s", url);
                        snprintf(best_filename, fname_cap, "%s", fname);
                        chosen_size = fsize;
                        found_named_pkg = TRUE;
                    }
                }
                else if (!found_named_pkg && (!best_url[0] || fsize > chosen_size))
                {
                    snprintf(best_url, url_cap, "%s", url);
                    snprintf(best_filename, fname_cap, "%s", fname[0] ? fname : "");
                    chosen_size = fsize;
                }
            }
        }
        p = e + 6;
    }

    buf_free(&resp);
    if (!best_url[0]) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    if (!best_filename[0])
        snprintf(best_filename, fname_cap, "%s.%s", pkg->moniker, pkg->is_bundle ? "msixbundle" : "msix");
    *best_size = chosen_size;
    return S_OK;
}

static HRESULT download_file_with_progress(IAppInstallItem *item, HINTERNET session,
                                           const char *url_a, const WCHAR *dest_path,
                                           UINT64 total_expected, UINT64 *global_downloaded)
{
    WCHAR url_w[2048], host[256], path[2048];
    INTERNET_PORT port = 0;
    BOOL is_https = FALSE;
    HINTERNET conn = NULL, req = NULL;
    HANDLE file = INVALID_HANDLE_VALUE;
    DWORD status = 0, sz = sizeof(status);
    char chunk[65536];
    DWORD avail = 0, read = 0, written = 0;
    DWORD last_tick = GetTickCount();
    UINT64 last_reported = *global_downloaded;
    HRESULT hr = E_FAIL;

    MultiByteToWideChar(CP_UTF8, 0, url_a, -1, url_w, ARRAY_SIZE(url_w));
    if (!parse_url_w(url_w, host, ARRAY_SIZE(host), path, ARRAY_SIZE(path), &port, &is_https))
        return E_INVALIDARG;

    conn = WinHttpConnect(session, host, port, 0);
    if (!conn) return HRESULT_FROM_WIN32(GetLastError());

    req = WinHttpOpenRequest(conn, L"GET", path, NULL, WINHTTP_NO_REFERER,
                             WINHTTP_DEFAULT_ACCEPT_TYPES,
                             is_https ? WINHTTP_FLAG_SECURE : 0);
    if (!req)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        WinHttpCloseHandle(conn);
        return hr;
    }

    app_install_item_set_abort_handle(item, req);

    if (!send_request_with_tls_fallback(req, NULL, NULL, 0, is_https) ||
        !WinHttpReceiveResponse(req, NULL))
    {
        DWORD err = GetLastError();
        hr = (app_install_item_get_state(item) == AppInstallState_Canceled)
             ? HRESULT_FROM_WIN32(ERROR_CANCELLED)
             : HRESULT_FROM_WIN32(err);
        goto done;
    }

    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
    if (status < 200 || status >= 300)
    {
        hr = E_FAIL;
        goto done;
    }

    file = CreateFileW(dest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    for (;;)
    {
        if (!app_install_item_wait_if_paused(item, 0))
        {
            hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
            goto done;
        }
        if (!WinHttpQueryDataAvailable(req, &avail))
        {
            DWORD err = GetLastError();
            hr = (app_install_item_get_state(item) == AppInstallState_Canceled)
                 ? HRESULT_FROM_WIN32(ERROR_CANCELLED)
                 : HRESULT_FROM_WIN32(err);
            goto done;
        }
        if (avail == 0) break;

        while (avail > 0)
        {
            DWORD to_read = avail < sizeof(chunk) ? avail : sizeof(chunk);
            DWORD now;

            if (!app_install_item_wait_if_paused(item, 0))
            {
                hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
                goto done;
            }
            if (!WinHttpReadData(req, chunk, to_read, &read) || read == 0)
            {
                if (app_install_item_get_state(item) == AppInstallState_Canceled)
                {
                    hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
                    goto done;
                }
                break;
            }
            if (!WriteFile(file, chunk, read, &written, NULL) || written != read)
            {
                hr = HRESULT_FROM_WIN32(GetLastError());
                goto done;
            }
            avail -= read;
            *global_downloaded += read;

            now = GetTickCount();
            if ((*global_downloaded - last_reported >= 512 * 1024) || (now - last_tick >= 300))
            {
                DOUBLE pct = 10.0;
                if (total_expected > 0)
                {
                    DOUBLE frac = (DOUBLE)(*global_downloaded) / (DOUBLE)total_expected;
                    if (frac > 1.0) frac = 1.0;
                    pct = 10.0 + frac * 80.0;
                }
                last_reported = *global_downloaded;
                last_tick = now;
                if (!app_install_item_update_progress(item, AppInstallState_Downloading,
                                                      total_expected, *global_downloaded,
                                                      pct, S_OK, FALSE, FALSE))
                {
                    hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
                    goto done;
                }
            }
        }
    }

    hr = S_OK;

done:
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    if (FAILED(hr)) DeleteFileW(dest_path);
    if (app_install_item_take_abort_handle(item, req))
        WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    return hr;
}

static HRESULT run_msixinstaller_pkg(IAppInstallItem *item, const WCHAR *pkg_path)
{
    WCHAR sysdir[MAX_PATH], cmd[MAX_PATH + 1024];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD exit_code = 1;
    DWORD wait_rc;

    if (!GetSystemDirectoryW(sysdir, ARRAY_SIZE(sysdir)))
        wcscpy(sysdir, L"C:\\windows\\system32");

    swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\\msixinstaller.exe\" /q /i \"%s\"", sysdir, pkg_path);
    TRACE("Launching %s\n", debugstr_w(cmd));

    if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
        return HRESULT_FROM_WIN32(GetLastError());

    for (;;)
    {
        wait_rc = WaitForSingleObject(pi.hProcess, 200);
        if (wait_rc == WAIT_OBJECT_0) break;
        if (app_install_item_get_state(item) == AppInstallState_Canceled)
        {
            TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
    }

    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    TRACE("msixinstaller exited with %lu for %s\n", exit_code, debugstr_w(pkg_path));
    return exit_code == 0 ? S_OK : E_FAIL;
}

struct queued_pkg
{
    struct fe3_pkg info;
    BOOL is_main;
    char url[2048];
    char filename[256];
    WCHAR local_path[MAX_PATH * 2];
    UINT64 size;
};

static DWORD WINAPI install_worker_proc(void *param)
{
    IAppInstallItem *item = (IAppInstallItem *)param;
    DWORD tid = GetCurrentThreadId();
    WCHAR product_id[128] = { 0 };
    WCHAR catalog_url[512];
    WCHAR temp_root[MAX_PATH], temp_dir[MAX_PATH];
    HINTERNET session = NULL;
    struct byte_buf cat_resp = { 0 }, cookie_resp = { 0 }, sync_resp = { 0 };
    char pfn_a[192] = { 0 }, wu_cat_id[64] = { 0 };
    char enc_cookie[2048] = { 0 }, exp_cookie[64] = { 0 };
    struct fe3_pkg *pkgs = NULL;
    int pkg_count = 0;
    struct queued_pkg *queue = NULL;
    int queue_count = 0, i;
    int main_idx = -1;
    UINT64 total_bytes = 0, downloaded_bytes = 0;
    HRESULT hr = S_OK;
    BOOL created_temp_dir = FALSE;

    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    /* Wait briefly so synchronous callers/tests can inspect Pending or Cancel without network I/O */
    if (!app_install_item_wait_if_paused(item, 250))
        goto cleanup;

    app_install_item_get_product_id_copy(item, product_id, ARRAY_SIZE(product_id));
    if (!is_store_big_id(product_id))
    {
        TRACE("Skipping Store network install for non-BigId product %s\n", debugstr_w(product_id));
        goto cleanup;
    }

    TRACE("Starting Store install worker for product %s\n", debugstr_w(product_id));

    if (!app_install_item_update_progress(item, AppInstallState_Starting, 0, 0, 2.0, S_OK, FALSE, FALSE))
        goto cleanup;

    session = WinHttpOpen(L"Microsoft-Delivery-Optimization/10.0",
                          WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto fail;
    }
    WinHttpSetTimeouts(session, 15000, 15000, 30000, 60000);

    /* Step 1: DisplayCatalog lookup */
    swprintf(catalog_url, ARRAY_SIZE(catalog_url),
             L"https://displaycatalog.mp.microsoft.com/v7.0/products?bigIds=%s&market=US&languages=en-us&MS-CV=DGU1mcuYo0WMMp+F.1",
             product_id);
    hr = http_request_mem(item, session, L"GET", catalog_url, NULL, NULL, 0, &cat_resp, NULL);
    if (FAILED(hr) || !cat_resp.data)
    {
        WARN("DisplayCatalog lookup failed for %s: %#lx\n", debugstr_w(product_id), hr);
        goto fail;
    }

    json_extract_string(cat_resp.data, "PackageFamilyName", pfn_a, sizeof(pfn_a));
    json_extract_string(cat_resp.data, "WuCategoryId", wu_cat_id, sizeof(wu_cat_id));
    buf_free(&cat_resp);

    TRACE("DisplayCatalog for %s: PFN=%s WuCategoryId=%s\n",
          debugstr_w(product_id), debugstr_a(pfn_a), debugstr_a(wu_cat_id));

    if (pfn_a[0])
    {
        WCHAR pfn_w[192];
        MultiByteToWideChar(CP_UTF8, 0, pfn_a, -1, pfn_w, ARRAY_SIZE(pfn_w));
        app_install_item_set_package_family_name(item, pfn_w);
    }

    if (!wu_cat_id[0])
    {
        WARN("No WuCategoryId in DisplayCatalog for %s\n", debugstr_w(product_id));
        hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        goto fail;
    }

    if (!app_install_item_update_progress(item, AppInstallState_AcquiringLicense, 0, 0, 5.0, S_OK, FALSE, FALSE))
        goto cleanup;

    /* Step 2: FE3 GetCookie */
    {
        char created[32], expires[32], msgid[40];
        char body[2048];
        format_utc_time_a(0, created);
        format_utc_time_a(5, expires);
        make_guid_string_a(msgid);

        snprintf(body, sizeof(body),
            "<s:Envelope xmlns:a=\"http://www.w3.org/2005/08/addressing\" xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\">"
            "<s:Header>"
            "<a:Action s:mustUnderstand=\"1\">http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService/GetCookie</a:Action>"
            "<a:MessageID>urn:uuid:%s</a:MessageID>"
            "<a:To s:mustUnderstand=\"1\">https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx</a:To>"
            "<o:Security s:mustUnderstand=\"1\" xmlns:o=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\">"
            "<Timestamp xmlns=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\">"
            "<Created>%s</Created><Expires>%s</Expires></Timestamp>"
            "<wuws:WindowsUpdateTicketsToken wsu:id=\"ClientMSA\" "
            "xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\" "
            "xmlns:wuws=\"http://schemas.microsoft.com/msus/2014/10/WindowsUpdateAuthorization\">"
            "<TicketType Name=\"MSA\" Version=\"1.0\" Policy=\"MBI_SSL\"><User/></TicketType>"
            "</wuws:WindowsUpdateTicketsToken></o:Security></s:Header>"
            "<s:Body><GetCookie xmlns=\"http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService\">"
            "<lastChange>%s</lastChange><currentTime>%s</currentTime><protocolVersion>1.81</protocolVersion>"
            "</GetCookie></s:Body></s:Envelope>",
            msgid, created, expires, created, created);

        hr = http_request_mem(item, session, L"POST",
                              L"https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx",
                              L"Content-Type: application/soap+xml; charset=utf-8\r\n",
                              body, (DWORD)strlen(body), &cookie_resp, NULL);
        if (FAILED(hr) || !cookie_resp.data ||
            !xml_extract_tag(cookie_resp.data, "<EncryptedData>", "</EncryptedData>", enc_cookie, sizeof(enc_cookie)) ||
            !xml_extract_tag(cookie_resp.data, "<Expiration>", "</Expiration>", exp_cookie, sizeof(exp_cookie)))
        {
            WARN("FE3 GetCookie failed for %s: %#lx\n", debugstr_w(product_id), hr);
            hr = FAILED(hr) ? hr : E_FAIL;
            goto fail;
        }
        buf_free(&cookie_resp);
    }

    /* Step 3: FE3 SyncUpdates */
    {
        char created[32], expires[32], msgid[40];
        char *body = malloc(8192);
        if (!body) { hr = E_OUTOFMEMORY; goto fail; }
        format_utc_time_a(0, created);
        format_utc_time_a(5, expires);
        make_guid_string_a(msgid);

        snprintf(body, 8192,
            "<s:Envelope xmlns:a=\"http://www.w3.org/2005/08/addressing\" xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\">"
            "<s:Header>"
            "<a:Action s:mustUnderstand=\"1\">http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService/SyncUpdates</a:Action>"
            "<a:MessageID>urn:uuid:%s</a:MessageID>"
            "<a:To s:mustUnderstand=\"1\">https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx</a:To>"
            "<o:Security s:mustUnderstand=\"1\" xmlns:o=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\">"
            "<Timestamp xmlns=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\">"
            "<Created>%s</Created><Expires>%s</Expires></Timestamp>"
            "<wuws:WindowsUpdateTicketsToken wsu:id=\"ClientMSA\" "
            "xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\" "
            "xmlns:wuws=\"http://schemas.microsoft.com/msus/2014/10/WindowsUpdateAuthorization\">"
            "<TicketType Name=\"MSA\" Version=\"1.0\" Policy=\"MBI_SSL\"><User/></TicketType>"
            "</wuws:WindowsUpdateTicketsToken></o:Security></s:Header>"
            "<s:Body><SyncUpdates xmlns=\"http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService\">"
            "<cookie><Expiration>%s</Expiration><EncryptedData>%s</EncryptedData></cookie>"
            "<parameters><ExpressQuery>false</ExpressQuery>"
            "<InstalledNonLeafUpdateIDs><int>1</int><int>2</int><int>3</int><int>11</int><int>19</int>"
            "<int>2359974</int><int>5169044</int><int>8788830</int><int>23110993</int><int>23110994</int>"
            "<int>59830006</int><int>59830007</int><int>59830008</int><int>60484010</int>"
            "<int>62450018</int><int>62450019</int><int>62450020</int><int>98959022</int>"
            "<int>98959023</int><int>98959024</int><int>98959025</int><int>98959026</int>"
            "<int>129905029</int><int>130040030</int><int>130040031</int><int>130040032</int>"
            "<int>130040033</int><int>138372035</int><int>138372036</int><int>139536037</int>"
            "<int>158941041</int><int>158941042</int><int>158941043</int><int>158941044</int></InstalledNonLeafUpdateIDs>"
            "<SkipSoftwareSync>false</SkipSoftwareSync>"
            "<NeedTwoGroupOutOfSyncUpdates>true</NeedTwoGroupOutOfSyncUpdates>"
            "<FilterAppCategoryIds><CategoryIdentifier><Id>%s</Id></CategoryIdentifier></FilterAppCategoryIds>"
            "<TreatAppCategoryIdsAsInstalled>true</TreatAppCategoryIdsAsInstalled>"
            "<AlsoPerformSync>false</AlsoPerformSync>"
            "<RevertToDefaultRequestAllUpdates>false</RevertToDefaultRequestAllUpdates>"
            "<IncludeHiddenUpdates>true</IncludeHiddenUpdates>"
            "<SyncCurrentVersionOnly>false</SyncCurrentVersionOnly>"
            "<DeviceAttributes>E:BranchReadinessLevel=CBB&amp;FlightRing=Retail&amp;InstallLanguage=en-US&amp;"
            "OSUILocale=en-US&amp;InstallationType=Client&amp;OSSkuId=48&amp;App=WU&amp;"
            "OSArchitecture=AMD64&amp;OSVersion=10.0.22621.2428&amp;DeviceFamily=Windows.Desktop</DeviceAttributes>"
            "</parameters></SyncUpdates></s:Body></s:Envelope>",
            msgid, created, expires, exp_cookie, enc_cookie, wu_cat_id);

        hr = http_request_mem(item, session, L"POST",
                              L"https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx",
                              L"Content-Type: application/soap+xml; charset=utf-8\r\n",
                              body, (DWORD)strlen(body), &sync_resp, NULL);
        free(body);
        if (FAILED(hr) || !sync_resp.data)
        {
            WARN("FE3 SyncUpdates failed for %s: %#lx\n", debugstr_w(product_id), hr);
            hr = FAILED(hr) ? hr : E_FAIL;
            goto fail;
        }
    }

    /* Parse all UpdateInfo entries with PackageMoniker */
    pkgs = calloc(MAX_FE3_PACKAGES, sizeof(*pkgs));
    queue = calloc(MAX_INSTALL_QUEUE, sizeof(*queue));
    if (!pkgs || !queue) { hr = E_OUTOFMEMORY; goto fail; }

    {
        const char *p = sync_resp.data;
        while (pkg_count < MAX_FE3_PACKAGES && (p = strstr(p, "<UpdateInfo>")) != NULL)
        {
            const char *e = strstr(p, "</UpdateInfo>");
            const char *xs, *xe;
            char *inner;
            struct fe3_pkg cand;

            if (!e) break;
            xs = strstr(p, "<Xml>");
            xe = xs ? strstr(xs, "</Xml>") : NULL;
            if (xs && xe && xe < e)
            {
                size_t len = (size_t)(xe - (xs + 5));
                inner = malloc(len + 1);
                if (inner)
                {
                    memcpy(inner, xs + 5, len);
                    inner[len] = '\0';
                    xml_unescape_inplace(inner);
                    memset(&cand, 0, sizeof(cand));
                    if (xml_extract_attr(inner, "UpdateID=\"", cand.update_id, sizeof(cand.update_id)) &&
                        xml_extract_attr(inner, "RevisionNumber=\"", cand.revision, sizeof(cand.revision)) &&
                        xml_extract_attr(inner, "PackageMoniker=\"", cand.moniker, sizeof(cand.moniker)) &&
                        parse_package_moniker(cand.moniker, &cand))
                    {
                        pkgs[pkg_count++] = cand;
                    }
                    free(inner);
                }
            }
            p = e + 13;
        }
    }
    buf_free(&sync_resp);

    TRACE("Parsed %d FE3 packages for %s (PFN=%s)\n", pkg_count, debugstr_w(product_id), debugstr_a(pfn_a));

    /* Select best main package */
    {
        int best_score = 0;
        for (i = 0; i < pkg_count; i++)
        {
            int sc = score_pkg_arch(&pkgs[i]);
            if (sc == 0) continue;
            if (pfn_a[0] && _stricmp(pkgs[i].pfn, pfn_a) != 0) continue;
            if (main_idx < 0 || sc > best_score ||
                (sc == best_score && compare_pkg_ver(&pkgs[i], &pkgs[main_idx]) > 0))
            {
                main_idx = i;
                best_score = sc;
            }
        }
        /* Fallback if PFN didn't match exactly: pick non-Microsoft-framework highest score */
        if (main_idx < 0)
        {
            for (i = 0; i < pkg_count; i++)
            {
                int sc = score_pkg_arch(&pkgs[i]);
                if (sc == 0) continue;
                if (!_strnicmp(pkgs[i].name, "Microsoft.VCLibs.", 17) ||
                    !_strnicmp(pkgs[i].name, "Microsoft.UI.Xaml.", 18) ||
                    !_strnicmp(pkgs[i].name, "Microsoft.NET.Native.", 21) ||
                    !_strnicmp(pkgs[i].name, "Microsoft.WindowsAppRuntime.", 28))
                    continue;
                if (main_idx < 0 || sc > best_score ||
                    (sc == best_score && compare_pkg_ver(&pkgs[i], &pkgs[main_idx]) > 0))
                {
                    main_idx = i;
                    best_score = sc;
                }
            }
        }
    }

    if (main_idx < 0)
    {
        WARN("No suitable x64/neutral/x86 FE3 package found for %s\n", debugstr_w(product_id));
        hr = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        goto fail;
    }

    /* Queue missing framework dependencies matching target arch first */
    for (i = 0; i < pkg_count && queue_count < MAX_INSTALL_QUEUE - 1; i++)
    {
        int sc, j, dup_idx = -1;
        if (i == main_idx) continue;
        if (!_stricmp(pkgs[i].pfn, pkgs[main_idx].pfn)) continue;
        sc = score_pkg_arch(&pkgs[i]);
        /* Match main package arch (x64/neutral for x64/bundle, x86/neutral for x86) */
        if (!_stricmp(pkgs[main_idx].arch, "x86"))
        {
            if (_stricmp(pkgs[i].arch, "x86") && _stricmp(pkgs[i].arch, "neutral")) continue;
        }
        else
        {
            if (_stricmp(pkgs[i].arch, "x64") && _stricmp(pkgs[i].arch, "neutral")) continue;
        }
        if (sc == 0) continue;
        if (is_framework_installed(&pkgs[i])) continue;

        for (j = 0; j < queue_count; j++)
        {
            if (!_stricmp(queue[j].info.pfn, pkgs[i].pfn))
            {
                dup_idx = j;
                break;
            }
        }
        if (dup_idx >= 0)
        {
            if (compare_pkg_ver(&pkgs[i], &queue[dup_idx].info) > 0)
                queue[dup_idx].info = pkgs[i];
        }
        else
        {
            queue[queue_count].info = pkgs[i];
            queue[queue_count].is_main = FALSE;
            queue_count++;
        }
    }

    /* Queue main package last */
    queue[queue_count].info = pkgs[main_idx];
    queue[queue_count].is_main = TRUE;
    queue_count++;

    /* Step 4: Resolve download URLs for queued packages */
    for (i = 0; i < queue_count; i++)
    {
        hr = fe3_resolve_download_url(item, session, &queue[i].info,
                                      queue[i].url, sizeof(queue[i].url),
                                      queue[i].filename, sizeof(queue[i].filename),
                                      &queue[i].size);
        if (FAILED(hr))
        {
            if (queue[i].is_main)
            {
                WARN("Failed to resolve download URL for main package %s: %#lx\n",
                     queue[i].info.moniker, hr);
                goto fail;
            }
            WARN("Skipping dependency %s (URL resolve failed: %#lx)\n", queue[i].info.moniker, hr);
            queue[i].url[0] = '\0';
        }
        else
        {
            total_bytes += queue[i].size;
        }
    }

    if (!app_install_item_update_progress(item, AppInstallState_Downloading,
                                          total_bytes, 0, 10.0, S_OK, FALSE, FALSE))
        goto cleanup;

    /* Create temporary download folder */
    if (!GetTempPathW(ARRAY_SIZE(temp_root), temp_root))
        wcscpy(temp_root, L"C:\\windows\\temp\\");
    swprintf(temp_dir, ARRAY_SIZE(temp_dir), L"%sWinStoreInstall", temp_root);
    CreateDirectoryW(temp_dir, NULL);
    swprintf(temp_dir, ARRAY_SIZE(temp_dir), L"%sWinStoreInstall\\%s", temp_root, product_id);
    CreateDirectoryW(temp_dir, NULL);
    created_temp_dir = TRUE;

    /* Step 5: Download packages */
    for (i = 0; i < queue_count; i++)
    {
        WCHAR fname_w[256];
        if (!queue[i].url[0]) continue;
        MultiByteToWideChar(CP_UTF8, 0, queue[i].filename, -1, fname_w, ARRAY_SIZE(fname_w));
        swprintf(queue[i].local_path, ARRAY_SIZE(queue[i].local_path), L"%s\\%s", temp_dir, fname_w);

        TRACE("Downloading %s -> %s (%llu bytes)\n",
              queue[i].info.moniker, debugstr_w(queue[i].local_path), (unsigned long long)queue[i].size);

        hr = download_file_with_progress(item, session, queue[i].url, queue[i].local_path,
                                         total_bytes, &downloaded_bytes);
        if (FAILED(hr))
        {
            if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) goto cleanup;
            if (queue[i].is_main)
            {
                WARN("Download failed for main package %s: %#lx\n", queue[i].info.moniker, hr);
                goto fail;
            }
            WARN("Skipping dependency download %s: %#lx\n", queue[i].info.moniker, hr);
            queue[i].local_path[0] = 0;
        }
    }

    /* Step 6: Install downloaded packages via msixinstaller.exe */
    if (!app_install_item_update_progress(item, AppInstallState_Installing,
                                          total_bytes, downloaded_bytes, 92.0, S_OK, FALSE, FALSE))
        goto cleanup;

    for (i = 0; i < queue_count; i++)
    {
        if (!queue[i].local_path[0]) continue;
        hr = run_msixinstaller_pkg(item, queue[i].local_path);
        if (FAILED(hr))
        {
            if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) goto cleanup;
            if (queue[i].is_main)
            {
                WARN("msixinstaller failed for main package %s: %#lx\n", queue[i].info.moniker, hr);
                goto fail;
            }
            WARN("Dependency %s install returned %#lx; continuing\n", queue[i].info.moniker, hr);
        }
        else if (!queue[i].is_main)
        {
            app_install_item_update_progress(item, AppInstallState_Installing,
                                             total_bytes, downloaded_bytes, 95.0, S_OK, FALSE, FALSE);
        }
    }

    /* Success! */
    TRACE("Successfully installed %s (%s)\n", debugstr_w(product_id), debugstr_a(pfn_a));
    app_install_item_update_progress(item, AppInstallState_Completed,
                                     total_bytes, downloaded_bytes, 100.0, S_OK, TRUE, TRUE);
    goto cleanup;

fail:
    if (app_install_item_get_state(item) != AppInstallState_Canceled)
        app_install_item_update_progress(item, AppInstallState_Error,
                                         total_bytes, downloaded_bytes, 0.0,
                                         FAILED(hr) ? hr : E_FAIL, FALSE, TRUE);

cleanup:
    if (queue)
    {
        for (i = 0; i < queue_count; i++)
        {
            if (queue[i].local_path[0])
                DeleteFileW(queue[i].local_path);
        }
        free(queue);
    }
    if (created_temp_dir)
        RemoveDirectoryW(temp_dir);
    free(pkgs);
    buf_free(&cat_resp);
    buf_free(&cookie_resp);
    buf_free(&sync_resp);
    if (session) WinHttpCloseHandle(session);
    CoUninitialize();

    app_install_item_clear_worker(item, tid);
    IAppInstallItem_Release(item);
    return 0;
}

void app_install_item_start_worker(IAppInstallItem *item)
{
    HANDLE thread;
    DWORD tid = 0;

    if (!item) return;
    IAppInstallItem_AddRef(item);
    thread = CreateThread(NULL, 0, install_worker_proc, item, CREATE_SUSPENDED, &tid);
    if (!thread)
    {
        IAppInstallItem_Release(item);
        return;
    }
    app_install_item_attach_worker(item, thread, tid);
    ResumeThread(thread);
}
