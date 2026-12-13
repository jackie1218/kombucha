/*
 * Clean-room Win11 inetcomm.dll exports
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "winreg.h"
#include "objbase.h"
#include "mimeole.h"
#include "imnxport.h"
#include "wine/debug.h"
#include "inetcomm_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(inetcomm);

static WCHAR last_open_file_dir[MAX_PATH];

static const struct
{
    const char *mime;
    const char *ext;
} mime_ext_map[] =
{
    { "text/plain",               ".txt"  },
    { "text/html",                ".htm"  },
    { "text/xml",                 ".xml"  },
    { "text/css",                 ".css"  },
    { "image/gif",                ".gif"  },
    { "image/jpeg",               ".jpg"  },
    { "image/png",                ".png"  },
    { "image/bmp",                ".bmp"  },
    { "application/pdf",          ".pdf"  },
    { "application/zip",          ".zip"  },
    { "application/octet-stream", ".bin"  },
    { "message/rfc822",           ".eml"  },
};

/***********************************************************************
 *      GetDllMajorVersion (inetcomm.@)
 */
DWORD WINAPI GetDllMajorVersion(void)
{
    TRACE("()\n");
    return 1;
}

/***********************************************************************
 *      Transport & RangeList creation
 */
HRESULT WINAPI CreateCommunityTransport(void **transport)
{
    FIXME("(%p)\n", transport);
    if (!transport) return E_INVALIDARG;
    *transport = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateIMAPTransport2(void **transport)
{
    TRACE("(%p)\n", transport);
    return CreateIMAPTransport((IIMAPTransport **)transport);
}

HRESULT WINAPI CreateNNTPTransport(void **transport)
{
    FIXME("(%p)\n", transport);
    if (!transport) return E_INVALIDARG;
    *transport = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateRASTransport(void **transport)
{
    FIXME("(%p)\n", transport);
    if (!transport) return E_INVALIDARG;
    *transport = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CreateRangeList(IRangeList **range_list)
{
    FIXME("(%p)\n", range_list);
    if (!range_list) return E_INVALIDARG;
    *range_list = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI RichMimeEdit_CreateInstance(IUnknown *outer, void **out)
{
    FIXME("(%p, %p)\n", outer, out);
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      ESS (Enhanced Security Services) ASN.1 Encode/Decode helpers
 */
static BOOL ess_decode_stub(const char *name, DWORD enc_type, LPCSTR struct_type,
        const BYTE *encoded, DWORD encoded_len, DWORD flags, void *para,
        void *struct_info, DWORD *struct_info_len)
{
    FIXME("%s(%#lx, %p, %p, %lu, %#lx, %p, %p, %p)\n", name, enc_type, struct_type,
            encoded, encoded_len, flags, para, struct_info, struct_info_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

static BOOL ess_encode_stub(const char *name, DWORD enc_type, LPCSTR struct_type,
        const void *struct_info, DWORD flags, void *para,
        void *encoded, DWORD *encoded_len)
{
    FIXME("%s(%#lx, %p, %p, %#lx, %p, %p, %p)\n", name, enc_type, struct_type,
            struct_info, flags, para, encoded, encoded_len);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI EssContentHintDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssContentHintDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssContentHintEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssContentHintEncodeEx", a, b, c, d, e, f, g); }

BOOL WINAPI EssKeyExchPreferenceDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssKeyExchPreferenceDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssKeyExchPreferenceEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssKeyExchPreferenceEncodeEx", a, b, c, d, e, f, g); }

BOOL WINAPI EssMLHistoryDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssMLHistoryDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssMLHistoryEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssMLHistoryEncodeEx", a, b, c, d, e, f, g); }

BOOL WINAPI EssReceiptDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssReceiptDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssReceiptEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssReceiptEncodeEx", a, b, c, d, e, f, g); }

BOOL WINAPI EssReceiptRequestDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssReceiptRequestDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssReceiptRequestEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssReceiptRequestEncodeEx", a, b, c, d, e, f, g); }

BOOL WINAPI EssSecurityLabelDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssSecurityLabelDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssSecurityLabelEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssSecurityLabelEncodeEx", a, b, c, d, e, f, g); }

BOOL WINAPI EssSignCertificateDecodeEx(DWORD a, LPCSTR b, const BYTE *c, DWORD d, DWORD e, void *f, void *g, DWORD *h)
{ return ess_decode_stub("EssSignCertificateDecodeEx", a, b, c, d, e, f, g, h); }

BOOL WINAPI EssSignCertificateEncodeEx(DWORD a, LPCSTR b, const void *c, DWORD d, void *e, void *f, DWORD *g)
{ return ess_encode_stub("EssSignCertificateEncodeEx", a, b, c, d, e, f, g); }

/***********************************************************************
 *      Attachment / File Dialog helpers
 */
HRESULT WINAPI HrAthGetFileName(void *ofn, BOOL save)
{
    FIXME("(%p, %d)\n", ofn, save);
    if (!ofn) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI HrAthGetFileNameW(void *ofn, BOOL save)
{
    FIXME("(%p, %d)\n", ofn, save);
    if (!ofn) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI HrAttachDataFromBodyPart(IMimeMessage *msg, HBODY body, void **attach_data, DWORD flags)
{
    FIXME("(%p, %p, %p, %#lx)\n", msg, body, attach_data, flags);
    if (attach_data) *attach_data = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HrAttachDataFromFile(IStream *stream, LPCWSTR filename, void **attach_data)
{
    FIXME("(%p, %s, %p)\n", stream, debugstr_w(filename), attach_data);
    if (attach_data) *attach_data = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HrDoAttachmentVerb(HWND hwnd, ULONG verb, IMimeMessage *msg, void *attach_data,
        LPCWSTR path, DWORD flags)
{
    FIXME("(%p, %lu, %p, %p, %s, %#lx)\n", hwnd, verb, msg, attach_data, debugstr_w(path), flags);
    return E_NOTIMPL;
}

HRESULT WINAPI HrFreeAttachData(void *attach_data)
{
    TRACE("(%p)\n", attach_data);
    return S_OK;
}

HRESULT WINAPI HrGetAttachIcon(IMimeMessage *msg, HBODY body, BOOL large, HICON *icon)
{
    FIXME("(%p, %p, %d, %p)\n", msg, body, large, icon);
    if (icon) *icon = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HrGetAttachIconByFile(LPCWSTR filename, BOOL large, HICON *icon)
{
    FIXME("(%s, %d, %p)\n", debugstr_w(filename), large, icon);
    if (icon) *icon = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HrCreateDisplayNameWithSizeForFile(LPCWSTR filename, DWORD size_low,
        DWORD size_high, LPWSTR buf, DWORD buf_cch)
{
    ULONGLONG size = ((ULONGLONG)size_high << 32) | size_low;
    int written;

    TRACE("(%s, %lu, %lu, %p, %lu)\n", debugstr_w(filename), size_low, size_high, buf, buf_cch);

    if (!filename || !buf || !buf_cch) return E_INVALIDARG;
    written = swprintf(buf, buf_cch, L"%s (%I64u bytes)", filename, size);
    return (written < 0) ? E_FAIL : S_OK;
}

HRESULT WINAPI HrGetDisplayNameWithSizeForFile(LPCWSTR filename, LPWSTR buf, DWORD buf_cch)
{
    WIN32_FILE_ATTRIBUTE_DATA data;
    DWORD low = 0, high = 0;

    TRACE("(%s, %p, %lu)\n", debugstr_w(filename), buf, buf_cch);

    if (!filename || !buf || !buf_cch) return E_INVALIDARG;
    if (GetFileAttributesExW(filename, GetFileExInfoStandard, &data))
    {
        low = data.nFileSizeLow;
        high = data.nFileSizeHigh;
    }
    return HrCreateDisplayNameWithSizeForFile(filename, low, high, buf, buf_cch);
}

HRESULT WINAPI HrGetLastOpenFileDirectory(DWORD buf_len, LPSTR buf)
{
    TRACE("(%lu, %p)\n", buf_len, buf);
    if (!buf || !buf_len) return E_INVALIDARG;
    WideCharToMultiByte(CP_ACP, 0, last_open_file_dir, -1, buf, (int)buf_len, NULL, NULL);
    return S_OK;
}

HRESULT WINAPI HrGetLastOpenFileDirectoryW(DWORD buf_len, LPWSTR buf)
{
    TRACE("(%lu, %p)\n", buf_len, buf);
    if (!buf || !buf_len) return E_INVALIDARG;
    wcsncpy(buf, last_open_file_dir, buf_len);
    buf[buf_len - 1] = 0;
    return S_OK;
}

HRESULT WINAPI HrSaveAttachToFile(IMimeMessage *msg, void *attach_data, LPWSTR *path_out)
{
    FIXME("(%p, %p, %p)\n", msg, attach_data, path_out);
    if (path_out) *path_out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI HrSaveAttachmentAs(HWND hwnd, IMimeMessage *msg, void *attach_data, DWORD flags)
{
    FIXME("(%p, %p, %p, %#lx)\n", hwnd, msg, attach_data, flags);
    return E_NOTIMPL;
}

/***********************************************************************
 *      MimeEdit exports
 */
HRESULT WINAPI MimeEditCreateMimeDocument(IUnknown *doc, IMimeMessage *src, DWORD flags,
        IMimeMessage **dst)
{
    FIXME("(%p, %p, %#lx, %p)\n", doc, src, flags, dst);
    if (!dst) return E_INVALIDARG;
    *dst = NULL;
    return MimeOleCreateMessage(NULL, dst);
}

HRESULT WINAPI MimeEditDocumentFromStream(IStream *stream, REFIID riid, void **out)
{
    FIXME("(%p, %s, %p)\n", stream, debugstr_guid(riid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    if (!stream) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeEditGetBackgroundImageUrl(IUnknown *doc, BSTR *url)
{
    FIXME("(%p, %p)\n", doc, url);
    if (!url) return E_POINTER;
    *url = NULL;
    if (!doc) return E_INVALIDARG;
    return S_FALSE;
}

HRESULT WINAPI inetcomm_MimeEditIsSafeToRun(HWND hwnd, LPCSTR path, DWORD flags)
{
    FIXME("(%p, %s, %#lx)\n", hwnd, debugstr_a(path), flags);
    if (!path) return E_INVALIDARG;
    return S_FALSE;
}

HRESULT WINAPI MimeEditViewSource(HWND hwnd, IMimeMessage *msg)
{
    FIXME("(%p, %p)\n", hwnd, msg);
    if (!msg) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      MimeOle exports
 */
HRESULT WINAPI MimeOleCreateBody(IMimeBody **body)
{
    TRACE("(%p)\n", body);
    if (!body) return E_INVALIDARG;
    return MimeBody_create(NULL, (void **)body);
}

HRESULT WINAPI MimeOleCreateByteStream(IStream **stream)
{
    TRACE("(%p)\n", stream);
    return MimeOleCreateVirtualStream(stream);
}

HRESULT WINAPI MimeOleCreateHashTable(DWORD size, BOOL dup_keys, IHashTable **table)
{
    FIXME("(%lu, %d, %p)\n", size, dup_keys, table);
    if (!table) return E_INVALIDARG;
    *table = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleCreateHeaderTable(IMimeHeaderTable **table)
{
    FIXME("(%p)\n", table);
    if (!table) return E_INVALIDARG;
    *table = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleCreateMessageParts(IMimeMessageParts **parts)
{
    FIXME("(%p)\n", parts);
    if (!parts) return E_INVALIDARG;
    *parts = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleCreatePropertySet(IUnknown *outer, IMimePropertySet **propset)
{
    IMimeBody *body;
    HRESULT hr;

    TRACE("(%p, %p)\n", outer, propset);
    if (!propset) return E_INVALIDARG;
    *propset = NULL;

    hr = MimeBody_create(outer, (void **)&body);
    if (FAILED(hr)) return hr;
    hr = IMimeBody_QueryInterface(body, &IID_IMimePropertySet, (void **)propset);
    IMimeBody_Release(body);
    return hr;
}

HRESULT WINAPI MimeOleClearDirtyTree(IMimeMessageTree *tree)
{
    FIXME("(%p)\n", tree);
    if (!tree) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI MimeOleConvertEnrichedToHTML(CODEPAGEID codepage, IStream *src, IStream *dst)
{
    FIXME("(%lu, %p, %p)\n", codepage, src, dst);
    if (!src || !dst) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleDecodeHeader(HCHARSET charset, LPCSTR data, LPPROPVARIANT prop,
        LPRFC1522INFO rfc1522)
{
    IMimeInternational *internat;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", charset, debugstr_a(data), prop, rfc1522);
    hr = MimeOleGetInternat(&internat);
    if (FAILED(hr)) return hr;
    hr = IMimeInternational_DecodeHeader(internat, charset, data, prop, rfc1522);
    IMimeInternational_Release(internat);
    return hr;
}

HRESULT WINAPI MimeOleEncodeHeader(HCHARSET charset, LPPROPVARIANT data, LPSTR *out,
        LPRFC1522INFO rfc1522)
{
    IMimeInternational *internat;
    HRESULT hr;

    TRACE("(%p, %p, %p, %p)\n", charset, data, out, rfc1522);
    hr = MimeOleGetInternat(&internat);
    if (FAILED(hr)) return hr;
    hr = IMimeInternational_EncodeHeader(internat, charset, data, out, rfc1522);
    IMimeInternational_Release(internat);
    return hr;
}

HRESULT WINAPI MimeOleGetCodePageCharset(CODEPAGEID codepage, CHARSETTYPE type, LPHCHARSET charset)
{
    IMimeInternational *internat;
    HRESULT hr;

    TRACE("(%lu, %d, %p)\n", codepage, type, charset);
    hr = MimeOleGetInternat(&internat);
    if (FAILED(hr)) return hr;
    hr = IMimeInternational_GetCodePageCharset(internat, codepage, type, charset);
    IMimeInternational_Release(internat);
    return hr;
}

HRESULT WINAPI MimeOleGetCodePageInfo(HCHARSET charset, LPCODEPAGEINFO info)
{
    IMimeInternational *internat;
    INETCSETINFO cset_info;
    CODEPAGEID cp;
    HRESULT hr;

    TRACE("(%p, %p)\n", charset, info);
    hr = MimeOleGetInternat(&internat);
    if (FAILED(hr)) return hr;
    if (SUCCEEDED(IMimeInternational_GetCharsetInfo(internat, charset, &cset_info)))
        cp = cset_info.cpiWindows;
    else
        cp = (CODEPAGEID)(DWORD_PTR)charset;
    hr = IMimeInternational_GetCodePageInfo(internat, cp, info);
    IMimeInternational_Release(internat);
    return hr;
}

HRESULT WINAPI MimeOleSetDefaultCharset(HCHARSET charset)
{
    IMimeInternational *internat;
    HRESULT hr;

    TRACE("(%p)\n", charset);
    hr = MimeOleGetInternat(&internat);
    if (FAILED(hr)) return hr;
    hr = IMimeInternational_SetDefaultCharset(internat, charset);
    IMimeInternational_Release(internat);
    return hr;
}

HRESULT WINAPI MimeOleGenerateCID(LPSTR buf, ULONG buf_len, boolean ignore_cache)
{
    GUID guid;
    int n;

    TRACE("(%p, %lu, %d)\n", buf, buf_len, ignore_cache);
    if (!buf || !buf_len) return E_INVALIDARG;
    CoCreateGuid(&guid);
    n = snprintf(buf, buf_len, "%08lx%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x@wine",
            guid.Data1, guid.Data2, guid.Data3,
            guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
            guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
    return (n < 0 || (ULONG)n >= buf_len) ? MIME_E_BUFFER_TOO_SMALL : S_OK;
}

HRESULT WINAPI MimeOleGenerateMID(LPSTR buf, ULONG buf_len, boolean ignore_cache)
{
    GUID guid;
    int n;

    TRACE("(%p, %lu, %d)\n", buf, buf_len, ignore_cache);
    if (!buf || !buf_len) return E_INVALIDARG;
    CoCreateGuid(&guid);
    n = snprintf(buf, buf_len, "<%08lx%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x@wine>",
            guid.Data1, guid.Data2, guid.Data3,
            guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
            guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
    return (n < 0 || (ULONG)n >= buf_len) ? MIME_E_BUFFER_TOO_SMALL : S_OK;
}

HRESULT WINAPI MimeOleGenerateFileName(LPCSTR content_type, LPCSTR suggest, LPCSTR default_ext,
        LPSTR *out_name)
{
    const char *src = suggest ? suggest : "ATT00001";
    const char *ext = default_ext ? default_ext : ".dat";
    size_t len;
    LPSTR buf;

    TRACE("(%s, %s, %s, %p)\n", debugstr_a(content_type), debugstr_a(suggest),
            debugstr_a(default_ext), out_name);

    if (!out_name) return E_INVALIDARG;
    *out_name = NULL;

    if (suggest)
    {
        len = strlen(suggest) + 1;
        if (!(buf = CoTaskMemAlloc(len))) return E_OUTOFMEMORY;
        memcpy(buf, suggest, len);
    }
    else
    {
        len = strlen(src) + strlen(ext) + 1;
        if (!(buf = CoTaskMemAlloc(len))) return E_OUTOFMEMORY;
        snprintf(buf, len, "%s%s", src, ext);
    }
    *out_name = buf;
    return S_OK;
}

HRESULT WINAPI MimeOleFileTimeToInetDate(LPFILETIME ft, LPSTR buf, ULONG buf_len)
{
    static const char * const days[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char * const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                           "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    SYSTEMTIME st;
    int n;

    TRACE("(%p, %p, %lu)\n", ft, buf, buf_len);

    if (!ft || !buf || !buf_len) return E_INVALIDARG;
    if (!FileTimeToSystemTime(ft, &st) || st.wDayOfWeek > 6 || st.wMonth < 1 || st.wMonth > 12)
        return E_INVALIDARG;

    n = snprintf(buf, buf_len, "%s, %u %s %04u %02u:%02u:%02u -0000",
            days[st.wDayOfWeek], st.wDay, months[st.wMonth - 1], st.wYear,
            st.wHour, st.wMinute, st.wSecond);
    return (n < 0 || (ULONG)n >= buf_len) ? MIME_E_BUFFER_TOO_SMALL : S_OK;
}

HRESULT WINAPI MimeOleInetDateToFileTime(LPCSTR date_str, LPFILETIME ft)
{
    SYSTEMTIME st;

    FIXME("(%s, %p)\n", debugstr_a(date_str), ft);
    if (!date_str || !ft) return E_INVALIDARG;
    GetSystemTime(&st);
    SystemTimeToFileTime(&st, ft);
    return S_OK;
}

HRESULT WINAPI MimeOleGetContentTypeExt(LPCSTR content_type, LPSTR *ext_out)
{
    unsigned int i;
    const char *ext = ".dat";

    TRACE("(%s, %p)\n", debugstr_a(content_type), ext_out);

    if (!content_type || !ext_out) return E_INVALIDARG;
    *ext_out = NULL;

    for (i = 0; i < ARRAY_SIZE(mime_ext_map); i++)
    {
        if (!_stricmp(content_type, mime_ext_map[i].mime))
        {
            ext = mime_ext_map[i].ext;
            break;
        }
    }

    if (!(*ext_out = CoTaskMemAlloc(strlen(ext) + 1)))
        return E_OUTOFMEMORY;
    strcpy(*ext_out, ext);
    return S_OK;
}

HRESULT WINAPI MimeOleGetExtContentType(LPCSTR ext, LPSTR *content_type)
{
    unsigned int i;
    const char *mime = "application/octet-stream";

    TRACE("(%s, %p)\n", debugstr_a(ext), content_type);

    if (!ext || !content_type) return E_INVALIDARG;
    *content_type = NULL;

    for (i = 0; i < ARRAY_SIZE(mime_ext_map); i++)
    {
        if (!_stricmp(ext, mime_ext_map[i].ext) || !_stricmp(ext, mime_ext_map[i].ext + 1))
        {
            mime = mime_ext_map[i].mime;
            break;
        }
    }

    if (!(*content_type = CoTaskMemAlloc(strlen(mime) + 1)))
        return E_OUTOFMEMORY;
    strcpy(*content_type, mime);
    return S_OK;
}

HRESULT WINAPI MimeOleGetFileExtension(LPCSTR path, LPSTR ext_buf, ULONG buf_len)
{
    const char *dot, *slash;
    size_t len;

    TRACE("(%s, %p, %lu)\n", debugstr_a(path), ext_buf, buf_len);

    if (!path || !ext_buf || !buf_len) return E_INVALIDARG;
    ext_buf[0] = '\0';

    dot = strrchr(path, '.');
    slash = strrchr(path, '\\');
    if (!slash) slash = strrchr(path, '/');
    if (!dot || (slash && dot < slash))
        return S_OK;

    len = strlen(dot);
    if (len >= buf_len) return MIME_E_BUFFER_TOO_SMALL;
    memcpy(ext_buf, dot, len + 1);
    return S_OK;
}

HRESULT WINAPI MimeOleGetFileInfo(LPSTR path, LPSTR *attach_name, LPSTR *cnt_type,
        LPSTR *cnt_subtype, LPSTR *ext, LPSTR *descr)
{
    FIXME("(%s, %p, %p, %p, %p, %p)\n", debugstr_a(path), attach_name, cnt_type, cnt_subtype, ext, descr);
    if (attach_name) *attach_name = NULL;
    if (cnt_type) *cnt_type = NULL;
    if (cnt_subtype) *cnt_subtype = NULL;
    if (ext) *ext = NULL;
    if (descr) *descr = NULL;
    if (!path) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleGetFileInfoW(LPWSTR path, LPWSTR *attach_name, LPWSTR *cnt_type,
        LPWSTR *cnt_subtype, LPWSTR *ext, LPWSTR *descr)
{
    FIXME("(%s, %p, %p, %p, %p, %p)\n", debugstr_w(path), attach_name, cnt_type, cnt_subtype, ext, descr);
    if (attach_name) *attach_name = NULL;
    if (cnt_type) *cnt_type = NULL;
    if (cnt_subtype) *cnt_subtype = NULL;
    if (ext) *ext = NULL;
    if (descr) *descr = NULL;
    if (!path) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleGetPropA(IMimePropertySet *propset, LPCSTR name, DWORD flags, LPSTR *val)
{
    PROPVARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %#lx, %p)\n", propset, debugstr_a(name), flags, val);

    if (!propset || !name || !val) return E_INVALIDARG;
    *val = NULL;
    var.vt = VT_LPSTR;
    hr = IMimePropertySet_GetProp(propset, name, flags, &var);
    if (SUCCEEDED(hr))
        *val = var.pszVal;
    return hr;
}

HRESULT WINAPI MimeOleGetPropW(IMimePropertySet *propset, LPCSTR name, DWORD flags, LPWSTR *val)
{
    PROPVARIANT var;
    HRESULT hr;

    TRACE("(%p, %s, %#lx, %p)\n", propset, debugstr_a(name), flags, val);

    if (!propset || !name || !val) return E_INVALIDARG;
    *val = NULL;
    var.vt = VT_LPWSTR;
    hr = IMimePropertySet_GetProp(propset, name, flags, &var);
    if (SUCCEEDED(hr))
        *val = var.pwszVal;
    return hr;
}

HRESULT WINAPI MimeOleSetPropA(IMimePropertySet *propset, LPCSTR name, DWORD flags, LPCSTR val)
{
    PROPVARIANT var;

    TRACE("(%p, %s, %#lx, %s)\n", propset, debugstr_a(name), flags, debugstr_a(val));

    if (!propset || !name) return E_INVALIDARG;
    var.vt = VT_LPSTR;
    var.pszVal = (LPSTR)val;
    return IMimePropertySet_SetProp(propset, name, flags, &var);
}

HRESULT WINAPI MimeOleSetPropW(IMimePropertySet *propset, LPCSTR name, DWORD flags, LPCWSTR val)
{
    PROPVARIANT var;

    TRACE("(%p, %s, %#lx, %s)\n", propset, debugstr_a(name), flags, debugstr_w(val));

    if (!propset || !name) return E_INVALIDARG;
    var.vt = VT_LPWSTR;
    var.pwszVal = (LPWSTR)val;
    return IMimePropertySet_SetProp(propset, name, flags, &var);
}

HRESULT WINAPI MimeOleGetBodyPropA(IMimeMessageTree *tree, HBODY body, LPCSTR name,
        DWORD flags, LPSTR *val)
{
    IMimePropertySet *propset;
    HRESULT hr;

    TRACE("(%p, %p, %s, %#lx, %p)\n", tree, body, debugstr_a(name), flags, val);
    if (!tree || !name || !val) return E_INVALIDARG;
    *val = NULL;
    hr = IMimeMessageTree_BindToObject(tree, body, &IID_IMimePropertySet, (void **)&propset);
    if (FAILED(hr)) return hr;
    hr = MimeOleGetPropA(propset, name, flags, val);
    IMimePropertySet_Release(propset);
    return hr;
}

HRESULT WINAPI MimeOleGetBodyPropW(IMimeMessageTree *tree, HBODY body, LPCSTR name,
        DWORD flags, LPWSTR *val)
{
    IMimePropertySet *propset;
    HRESULT hr;

    TRACE("(%p, %p, %s, %#lx, %p)\n", tree, body, debugstr_a(name), flags, val);
    if (!tree || !name || !val) return E_INVALIDARG;
    *val = NULL;
    hr = IMimeMessageTree_BindToObject(tree, body, &IID_IMimePropertySet, (void **)&propset);
    if (FAILED(hr)) return hr;
    hr = MimeOleGetPropW(propset, name, flags, val);
    IMimePropertySet_Release(propset);
    return hr;
}

HRESULT WINAPI MimeOleSetBodyPropA(IMimeMessageTree *tree, HBODY body, LPCSTR name,
        DWORD flags, LPCSTR val)
{
    IMimePropertySet *propset;
    HRESULT hr;

    TRACE("(%p, %p, %s, %#lx, %s)\n", tree, body, debugstr_a(name), flags, debugstr_a(val));
    if (!tree || !name) return E_INVALIDARG;
    hr = IMimeMessageTree_BindToObject(tree, body, &IID_IMimePropertySet, (void **)&propset);
    if (FAILED(hr)) return hr;
    hr = MimeOleSetPropA(propset, name, flags, val);
    IMimePropertySet_Release(propset);
    return hr;
}

HRESULT WINAPI MimeOleSetBodyPropW(IMimeMessageTree *tree, HBODY body, LPCSTR name,
        DWORD flags, LPCWSTR val)
{
    IMimePropertySet *propset;
    HRESULT hr;

    TRACE("(%p, %p, %s, %#lx, %s)\n", tree, body, debugstr_a(name), flags, debugstr_w(val));
    if (!tree || !name) return E_INVALIDARG;
    hr = IMimeMessageTree_BindToObject(tree, body, &IID_IMimePropertySet, (void **)&propset);
    if (FAILED(hr)) return hr;
    hr = MimeOleSetPropW(propset, name, flags, val);
    IMimePropertySet_Release(propset);
    return hr;
}

HRESULT WINAPI MimeOleGetCertsFromThumbprints(THUMBBLOB *thumbprints, X509CERTRESULT *results,
        const HCERTSTORE *stores, DWORD store_count)
{
    FIXME("(%p, %p, %p, %lu)\n", thumbprints, results, stores, store_count);
    if (!thumbprints || !results) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleGetRelatedSection(IMimeMessageTree *tree, boolean attach,
        LPHBODY related_body, boolean *multiple)
{
    FIXME("(%p, %d, %p, %p)\n", tree, attach, related_body, multiple);
    if (related_body) *related_body = NULL;
    if (multiple) *multiple = FALSE;
    if (!tree) return E_INVALIDARG;
    return MIME_E_NOT_FOUND;
}

HRESULT WINAPI MimeOleOpenFileStream(LPCSTR filename, DWORD access, DWORD share, IStream **stream)
{
    FIXME("(%s, %#lx, %#lx, %p)\n", debugstr_a(filename), access, share, stream);
    if (!filename || !stream) return E_INVALIDARG;
    *stream = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleParseMhtmlUrl(LPSTR url, LPSTR *root_url, LPSTR *body_url)
{
    const char *bang;

    TRACE("(%s, %p, %p)\n", debugstr_a(url), root_url, body_url);

    if (!url || !root_url || !body_url) return E_INVALIDARG;
    *root_url = NULL;
    *body_url = NULL;

    if (_strnicmp(url, "mhtml:", 6))
        return E_INVALIDARG;

    url += 6;
    bang = strchr(url, '!');
    if (bang)
    {
        size_t rlen = (size_t)(bang - url);
        size_t blen = strlen(bang + 1);
        if (!(*root_url = CoTaskMemAlloc(rlen + 1))) return E_OUTOFMEMORY;
        memcpy(*root_url, url, rlen);
        (*root_url)[rlen] = '\0';
        if (!(*body_url = CoTaskMemAlloc(blen + 1)))
        {
            CoTaskMemFree(*root_url);
            *root_url = NULL;
            return E_OUTOFMEMORY;
        }
        memcpy(*body_url, bang + 1, blen + 1);
    }
    else
    {
        size_t rlen = strlen(url);
        if (!(*root_url = CoTaskMemAlloc(rlen + 1))) return E_OUTOFMEMORY;
        memcpy(*root_url, url, rlen + 1);
    }
    return S_OK;
}

HRESULT WINAPI MimeOleParseRfc822Address(DWORD type, ENCODINGTYPE encoding, LPCSTR src,
        LPADDRESSLIST list)
{
    FIXME("(%lu, %d, %s, %p)\n", type, encoding, debugstr_a(src), list);
    if (!src || !list) return E_INVALIDARG;
    list->cAdrs = 0;
    list->prgAdr = NULL;
    return S_OK;
}

HRESULT WINAPI MimeOleParseRfc822AddressW(DWORD type, LPCWSTR src, LPADDRESSLIST list)
{
    FIXME("(%lu, %s, %p)\n", type, debugstr_w(src), list);
    if (!src || !list) return E_INVALIDARG;
    list->cAdrs = 0;
    list->prgAdr = NULL;
    return S_OK;
}

HRESULT WINAPI MimeOleAlgNameFromSMimeCap(LPBYTE cap, DWORD cap_len, LPCSTR *name)
{
    FIXME("(%p, %lu, %p)\n", cap, cap_len, name);
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleAlgStrengthFromSMimeCap(LPBYTE cap, DWORD cap_len, BOOL symmetric, DWORD *bits)
{
    FIXME("(%p, %lu, %d, %p)\n", cap, cap_len, symmetric, bits);
    if (!bits) return E_INVALIDARG;
    *bits = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapInit(LPBYTE encoded, DWORD encoded_len, LPVOID *caps_out)
{
    FIXME("(%p, %lu, %p)\n", encoded, encoded_len, caps_out);
    if (!caps_out) return E_INVALIDARG;
    *caps_out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapRelease(LPVOID caps)
{
    TRACE("(%p)\n", caps);
    return S_OK;
}

HRESULT WINAPI MimeOleSMimeCapAddCert(LPBYTE cert, DWORD cert_len, BOOL default_cert, LPVOID caps)
{
    FIXME("(%p, %lu, %d, %p)\n", cert, cert_len, default_cert, caps);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapAddSMimeCap(LPBYTE cap, DWORD cap_len, LPVOID caps)
{
    FIXME("(%p, %lu, %p)\n", cap, cap_len, caps);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapGetEncAlg(LPVOID caps, LPBYTE alg, DWORD *alg_len, DWORD *bits)
{
    FIXME("(%p, %p, %p, %p)\n", caps, alg, alg_len, bits);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapGetHashAlg(LPVOID caps, LPBYTE alg, DWORD *alg_len, DWORD *bits)
{
    FIXME("(%p, %p, %p, %p)\n", caps, alg, alg_len, bits);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapsFromDlg(HWND hwnd, DWORD id_enc, DWORD id_sign, DWORD id_bits,
        LPBYTE encoded, DWORD *encoded_len)
{
    FIXME("(%p, %lu, %lu, %lu, %p, %p)\n", hwnd, id_enc, id_sign, id_bits, encoded, encoded_len);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapsFull(LPVOID caps, BOOL enc, BOOL sign, LPBYTE encoded, DWORD *encoded_len)
{
    FIXME("(%p, %d, %d, %p, %p)\n", caps, enc, sign, encoded, encoded_len);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleSMimeCapsToDlg(LPBYTE encoded, DWORD encoded_len, DWORD flags,
        PCX509CERT *certs, HWND hwnd, DWORD id_enc, DWORD id_sign, DWORD id_bits)
{
    FIXME("(%p, %lu, %#lx, %p, %p, %lu, %lu, %lu)\n", encoded, encoded_len, flags, certs,
            hwnd, id_enc, id_sign, id_bits);
    return E_NOTIMPL;
}

HRESULT WINAPI MimeOleStripHeaders(IMimeMessage *msg, HBODY body, LPCSTR header,
        LPCSTR unused, IStream **stream)
{
    FIXME("(%p, %p, %s, %s, %p)\n", msg, body, debugstr_a(header), debugstr_a(unused), stream);
    if (stream) *stream = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      MimeOleUnEscapeStringInPlace (inetcomm.@)
 */
HRESULT WINAPI MimeOleUnEscapeStringInPlace(LPSTR str)
{
    char *dst, *src;

    TRACE("(%s)\n", debugstr_a(str));
    if (!str) return E_INVALIDARG;

    src = dst = str;
    while (*src)
    {
        if (*src == '\\' && (src[1] == '\\' || src[1] == '"' || src[1] == '(' || src[1] == ')'))
            src++;
        *dst++ = *src++;
    }
    *dst = '\0';
    return S_OK;
}

/***********************************************************************
 *      MimeOleUnEscapeStringInPlaceW (inetcomm.@)
 */
HRESULT WINAPI MimeOleUnEscapeStringInPlaceW(LPWSTR str)
{
    WCHAR *dst, *src;

    TRACE("(%s)\n", debugstr_w(str));
    if (!str) return E_INVALIDARG;

    src = dst = str;
    while (*src)
    {
        if (*src == '\\' && (src[1] == '\\' || src[1] == '"' || src[1] == '(' || src[1] == ')'))
            src++;
        *dst++ = *src++;
    }
    *dst = 0;
    return S_OK;
}
