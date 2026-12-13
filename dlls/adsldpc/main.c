/*
 * Active Directory Service Interfaces LDAP C Client (adsldpc.dll)
 *
 * Copyright 2026 Wine Contributors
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "adserr.h"
#include "wine/asm.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(adsldpc);

/* Value-passed credential and search preference structs matching Windows ABI */
struct ads_creds_val
{
    DWORD data[4];
};

struct ads_search_pref_val
{
    DWORD data[23];
};

struct ads_last_error
{
    DWORD code;
    WCHAR *error_str;
    WCHAR *provider_str;
};

struct CLexer
{
    WCHAR *ptr;
    WCHAR *buffer;
    DWORD last_token_len;
    DWORD last_token;
    DWORD end_of_string;
    BOOL at_disabler;
    BOOL excl_disabler;
    BOOL fslash_disabler;
};

static DWORD ads_err_tls = TLS_OUT_OF_INDEXES;

LPVOID WINAPI AllocADsMem(DWORD cb);
BOOL WINAPI FreeADsMem(LPVOID mem);

static void free_tls_error(struct ads_last_error *err)
{
    if (!err) return;
    FreeADsMem(err->error_str);
    FreeADsMem(err->provider_str);
    FreeADsMem(err);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        ads_err_tls = TlsAlloc();
        break;
    case DLL_THREAD_DETACH:
        if (ads_err_tls != TLS_OUT_OF_INDEXES)
        {
            free_tls_error(TlsGetValue(ads_err_tls));
            TlsSetValue(ads_err_tls, NULL);
        }
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved && ads_err_tls != TLS_OUT_OF_INDEXES)
        {
            free_tls_error(TlsGetValue(ads_err_tls));
            TlsFree(ads_err_tls);
            ads_err_tls = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}

/***********************************************************************
 * Memory & String Helpers
 */
LPVOID WINAPI AllocADsMem(DWORD cb)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, cb ? cb : 1);
}

BOOL WINAPI FreeADsMem(LPVOID mem)
{
    if (!mem) return TRUE;
    return HeapFree(GetProcessHeap(), 0, mem);
}

LPVOID WINAPI ReallocADsMem(LPVOID old_mem, DWORD old_cb, DWORD new_cb)
{
    LPVOID p;
    if (!old_mem) return AllocADsMem(new_cb);
    if (!new_cb)
    {
        FreeADsMem(old_mem);
        return NULL;
    }
    p = AllocADsMem(new_cb);
    if (!p) return NULL;
    if (old_cb)
        memcpy(p, old_mem, old_cb < new_cb ? old_cb : new_cb);
    FreeADsMem(old_mem);
    return p;
}

LPWSTR WINAPI AllocADsStr(LPCWSTR str)
{
    SIZE_T bytes;
    LPWSTR dst;
    if (!str) return NULL;
    bytes = (lstrlenW(str) + 1) * sizeof(WCHAR);
    dst = AllocADsMem((DWORD)bytes);
    if (dst) memcpy(dst, str, bytes);
    return dst;
}

BOOL WINAPI FreeADsStr(LPWSTR str)
{
    return FreeADsMem(str);
}

BOOL WINAPI ReallocADsStr(LPWSTR *pstr, LPCWSTR str)
{
    LPWSTR copy;
    if (!pstr) return FALSE;
    copy = str ? AllocADsStr(str) : NULL;
    if (str && !copy) return FALSE;
    FreeADsStr(*pstr);
    *pstr = copy;
    return TRUE;
}

/***********************************************************************
 * ADsEncodeBinaryData / ADsDecodeBinaryData
 */
HRESULT WINAPI ADsEncodeBinaryData(const BYTE *src, DWORD src_len, LPWSTR *dest)
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    LPWSTR out;
    DWORD i;

    TRACE("(%p, %lu, %p)\n", src, src_len, dest);
    if (!dest) return E_ADS_BAD_PARAMETER;
    if (src_len && !src) return E_ADS_BAD_PARAMETER;

    out = AllocADsMem((src_len * 3 + 1) * sizeof(WCHAR));
    if (!out) return E_OUTOFMEMORY;

    for (i = 0; i < src_len; i++)
    {
        out[i * 3]     = '\\';
        out[i * 3 + 1] = hex[(src[i] >> 4) & 0xf];
        out[i * 3 + 2] = hex[src[i] & 0xf];
    }
    out[src_len * 3] = 0;
    *dest = out;
    return S_OK;
}

static int hex_nibble(WCHAR c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

HRESULT WINAPI ADsDecodeBinaryData(LPCWSTR src, BYTE **dest, ULONG *dest_len)
{
    DWORD len, out_len = 0, i = 0;
    BYTE *buf;

    TRACE("(%s, %p, %p)\n", debugstr_w(src), dest, dest_len);
    if (!src || !dest || !dest_len) return E_ADS_BAD_PARAMETER;
    *dest = NULL;
    *dest_len = 0;

    len = lstrlenW(src);
    buf = AllocADsMem(len + 1);
    if (!buf) return E_OUTOFMEMORY;

    while (i < len)
    {
        if (src[i] == '\\' && i + 2 < len)
        {
            int hi = hex_nibble(src[i + 1]);
            int lo = hex_nibble(src[i + 2]);
            if (hi >= 0 && lo >= 0)
            {
                buf[out_len++] = (BYTE)((hi << 4) | lo);
                i += 3;
                continue;
            }
        }
        buf[out_len++] = (BYTE)src[i++];
    }
    *dest = buf;
    *dest_len = out_len;
    return S_OK;
}

/***********************************************************************
 * ADsGetLastError / ADsSetLastError
 */
VOID WINAPI ADsSetLastError(DWORD err_code, LPCWSTR error_str, LPCWSTR provider_str)
{
    struct ads_last_error *err;
    TRACE("(%lu, %s, %s)\n", err_code, debugstr_w(error_str), debugstr_w(provider_str));
    if (ads_err_tls == TLS_OUT_OF_INDEXES) return;
    err = TlsGetValue(ads_err_tls);
    if (!err)
    {
        err = AllocADsMem(sizeof(*err));
        if (!err) return;
        TlsSetValue(ads_err_tls, err);
    }
    err->code = err_code;
    FreeADsStr(err->error_str);
    FreeADsStr(err->provider_str);
    err->error_str = AllocADsStr(error_str);
    err->provider_str = AllocADsStr(provider_str);
}

HRESULT WINAPI ADsGetLastError(LPDWORD error, LPWSTR error_buf, DWORD error_buf_len,
                               LPWSTR name_buf, DWORD name_buf_len)
{
    struct ads_last_error *err;
    TRACE("(%p, %p, %lu, %p, %lu)\n", error, error_buf, error_buf_len, name_buf, name_buf_len);
    if (!error) return E_ADS_BAD_PARAMETER;

    err = (ads_err_tls != TLS_OUT_OF_INDEXES) ? TlsGetValue(ads_err_tls) : NULL;
    *error = err ? err->code : 0;
    if (error_buf && error_buf_len)
        lstrcpynW(error_buf, (err && err->error_str) ? err->error_str : L"", error_buf_len);
    if (name_buf && name_buf_len)
        lstrcpynW(name_buf, (err && err->provider_str) ? err->provider_str : L"", name_buf_len);
    return S_OK;
}

/***********************************************************************
 * ADSIPrint (varargs) & intcmp (cdecl)
 */
void WINAPIV ADSIPrint(DWORD flags, DWORD level, const char *fmt, ...)
{
    va_list ap;
    char buf[512];
    if (!fmt) return;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    TRACE("(%#lx, %#lx): %s\n", flags, level, buf);
}

int __cdecl intcmp(const void *a, const void *b)
{
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

/***********************************************************************
 * CLexer C++ class (__thiscall on i386)
 */
DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_ctor, 4)
struct CLexer * __thiscall ADSLDPC_CLexer_ctor(struct CLexer *this)
{
    TRACE("(%p)\n", this);
    memset(this, 0, sizeof(*this));
    return this;
}

DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_dtor, 4)
void __thiscall ADSLDPC_CLexer_dtor(struct CLexer *this)
{
    TRACE("(%p)\n", this);
    if (this && this->buffer)
    {
        FreeADsMem(this->buffer);
        this->buffer = NULL;
        this->ptr = NULL;
    }
}

DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_InitializePath, 8)
HRESULT __thiscall ADSLDPC_CLexer_InitializePath(struct CLexer *this, LPWSTR path)
{
    TRACE("(%p, %s)\n", this, debugstr_w(path));
    if (!this || !path) return E_INVALIDARG;
    if (this->buffer)
    {
        FreeADsMem(this->buffer);
        this->buffer = NULL;
    }
    this->buffer = AllocADsStr(path);
    if (!this->buffer) return E_OUTOFMEMORY;
    this->ptr = this->buffer;
    this->end_of_string = 0;
    this->last_token = 0;
    this->last_token_len = 0;
    return S_OK;
}

DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_GetNextToken, 12)
HRESULT __thiscall ADSLDPC_CLexer_GetNextToken(struct CLexer *this, LPWSTR token, DWORD *token_type)
{
    WCHAR *p, *out;
    TRACE("(%p, %p, %p)\n", this, token, token_type);
    if (!this || !token || !token_type) return E_INVALIDARG;
    if (!this->ptr || !*this->ptr)
    {
        token[0] = 0;
        *token_type = 0; /* TOKEN_END */
        this->end_of_string = 1;
        return S_OK;
    }

    p = this->ptr;
    out = token;
    if (*p == ',' || *p == '=' || *p == ':' || *p == ';' ||
        (*p == '/' && !this->fslash_disabler) ||
        (*p == '@' && !this->at_disabler) ||
        (*p == '!' && !this->excl_disabler))
    {
        *out++ = *p++;
        *out = 0;
        this->ptr = p;
        *token_type = 1;
        this->last_token = 1;
        this->last_token_len = 1;
        return S_OK;
    }

    while (*p)
    {
        if (*p == '\\' && p[1])
        {
            *out++ = *p++;
            *out++ = *p++;
            continue;
        }
        if (*p == ',' || *p == '=' || *p == ':' || *p == ';' ||
            (*p == '/' && !this->fslash_disabler) ||
            (*p == '@' && !this->at_disabler) ||
            (*p == '!' && !this->excl_disabler))
            break;
        *out++ = *p++;
    }
    *out = 0;
    this->last_token_len = (DWORD)(out - token);
    this->ptr = p;
    *token_type = 2; /* TOKEN_IDENTIFIER */
    this->last_token = 2;
    return S_OK;
}

DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_SetAtDisabler, 8)
void __thiscall ADSLDPC_CLexer_SetAtDisabler(struct CLexer *this, BOOL flag)
{
    TRACE("(%p, %d)\n", this, flag);
    if (this) this->at_disabler = flag;
}

DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_SetExclaimnationDisabler, 8)
void __thiscall ADSLDPC_CLexer_SetExclaimnationDisabler(struct CLexer *this, BOOL flag)
{
    TRACE("(%p, %d)\n", this, flag);
    if (this) this->excl_disabler = flag;
}

DEFINE_THISCALL_WRAPPER(ADSLDPC_CLexer_SetFSlashDisabler, 8)
void __thiscall ADSLDPC_CLexer_SetFSlashDisabler(struct CLexer *this, BOOL flag)
{
    TRACE("(%p, %d)\n", this, flag);
    if (this) this->fslash_disabler = flag;
}

/***********************************************************************
 * Path / ObjectInfo / Type Mapping / Utility Helpers
 */
BOOL WINAPI IsGCNamespace(LPCWSTR path)
{
    TRACE("(%s)\n", debugstr_w(path));
    if (!path) return FALSE;
    return (path[0] == 'G' || path[0] == 'g') &&
           (path[1] == 'C' || path[1] == 'c') &&
           path[2] == ':';
}

HRESULT WINAPI ChangeSeparator(LPWSTR path)
{
    WCHAR *p;
    TRACE("(%s)\n", debugstr_w(path));
    if (!path) return E_INVALIDARG;
    for (p = path; *p; p++)
    {
        if (*p == '\\') *p = '/';
    }
    return S_OK;
}

DWORD WINAPI MapADSTypeToLDAPType(DWORD ads_type)
{
    TRACE("(%lu)\n", ads_type);
    return ads_type;
}

DWORD WINAPI MapLDAPTypeToADSType(DWORD ldap_type)
{
    TRACE("(%lu)\n", ldap_type);
    return ldap_type;
}

HRESULT WINAPI GetDisplayName(LPCWSTR name, LPWSTR *display_name)
{
    TRACE("(%s, %p)\n", debugstr_w(name), display_name);
    if (!name || !display_name) return E_INVALIDARG;
    *display_name = AllocADsStr(name);
    return *display_name ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI GetLDAPTypeName(DWORD syntax_id, LPWSTR *type_name)
{
    static const WCHAR *const names[] =
    {
        L"Invalid", L"DN", L"CaseExactString", L"CaseIgnoreString",
        L"PrintableString", L"NumericString", L"Boolean", L"Integer",
        L"OctetString", L"UTCTime", L"LargeInteger", L"SecurityDescriptor"
    };
    TRACE("(%lu, %p)\n", syntax_id, type_name);
    if (!type_name) return E_INVALIDARG;
    *type_name = AllocADsStr(syntax_id < ARRAY_SIZE(names) ? names[syntax_id] : L"OctetString");
    return *type_name ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI GetServerAndPort(LPCWSTR server_port, LPWSTR *server, DWORD *port)
{
    const WCHAR *colon;
    TRACE("(%s, %p, %p)\n", debugstr_w(server_port), server, port);
    if (!server_port || !server || !port) return E_INVALIDARG;
    *server = NULL;
    *port = 389;

    colon = wcschr(server_port, ':');
    if (colon)
    {
        SIZE_T len = (SIZE_T)(colon - server_port);
        *server = AllocADsMem((DWORD)((len + 1) * sizeof(WCHAR)));
        if (!*server) return E_OUTOFMEMORY;
        memcpy(*server, server_port, len * sizeof(WCHAR));
        (*server)[len] = 0;
        *port = (DWORD)wcstoul(colon + 1, NULL, 10);
    }
    else
    {
        *server = AllocADsStr(server_port);
        if (!*server) return E_OUTOFMEMORY;
    }
    return S_OK;
}

HRESULT WINAPI GetSyntaxOfAttribute(LPCWSTR attr, DWORD *syntax_id)
{
    TRACE("(%s, %p)\n", debugstr_w(attr), syntax_id);
    if (!attr || !syntax_id) return E_INVALIDARG;
    *syntax_id = 3; /* ADSTYPE_CASE_IGNORE_STRING */
    return S_OK;
}

HRESULT WINAPI InitObjectInfo(LPCWSTR ads_path, void *object_info)
{
    FIXME("(%s, %p): stub\n", debugstr_w(ads_path), object_info);
    if (!ads_path || !object_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

void WINAPI FreeObjectInfo(void *object_info)
{
    TRACE("(%p)\n", object_info);
}

HRESULT WINAPI ADsObject(void *lexer, void *object_info)
{
    FIXME("(%p, %p): stub\n", lexer, object_info);
    if (!lexer || !object_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI Component(void *lexer, void *component)
{
    FIXME("(%p, %p): stub\n", lexer, component);
    if (!lexer || !component) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI PathName(void *lexer, void *object_info)
{
    FIXME("(%p, %p): stub\n", lexer, object_info);
    if (!lexer || !object_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI BuildADsParentPath(LPCWSTR path, LPWSTR parent, LPWSTR common_name)
{
    const WCHAR *slash;
    TRACE("(%s, %p, %p)\n", debugstr_w(path), parent, common_name);
    if (!path || !parent || !common_name) return E_INVALIDARG;
    slash = wcsrchr(path, '/');
    if (!slash)
    {
        parent[0] = 0;
        lstrcpyW(common_name, path);
        return S_OK;
    }
    memcpy(parent, path, (SIZE_T)(slash - path) * sizeof(WCHAR));
    parent[slash - path] = 0;
    lstrcpyW(common_name, slash + 1);
    return S_OK;
}

HRESULT WINAPI BuildADsParentPathFromObjectInfo(void *object_info, LPWSTR parent, LPWSTR common_name,
                                                void *unused, DWORD flags)
{
    FIXME("(%p, %p, %p, %p, %#lx): stub\n", object_info, parent, common_name, unused, flags);
    if (!object_info) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI BuildADsParentPathFromObjectInfo2(void *object_info, LPWSTR *parent, LPWSTR *common_name)
{
    FIXME("(%p, %p, %p): stub\n", object_info, parent, common_name);
    if (!object_info) return E_INVALIDARG;
    if (parent) *parent = NULL;
    if (common_name) *common_name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI BuildADsPathFromParent(LPCWSTR parent, LPCWSTR name, LPWSTR *out_path)
{
    SIZE_T plen, nlen;
    LPWSTR res;
    TRACE("(%s, %s, %p)\n", debugstr_w(parent), debugstr_w(name), out_path);
    if (!parent || !name || !out_path) return E_INVALIDARG;
    plen = lstrlenW(parent);
    nlen = lstrlenW(name);
    res = AllocADsMem((DWORD)((plen + nlen + 2) * sizeof(WCHAR)));
    if (!res) return E_OUTOFMEMORY;
    memcpy(res, parent, plen * sizeof(WCHAR));
    res[plen] = '/';
    memcpy(res + plen + 1, name, (nlen + 1) * sizeof(WCHAR));
    *out_path = res;
    return S_OK;
}

HRESULT WINAPI BuildADsPathFromLDAPPath(LPCWSTR server, LPCWSTR dn, LPWSTR *ads_path)
{
    SIZE_T slen, dlen, total;
    LPWSTR res;
    TRACE("(%s, %s, %p)\n", debugstr_w(server), debugstr_w(dn), ads_path);
    if (!ads_path) return E_INVALIDARG;
    *ads_path = NULL;
    slen = server ? lstrlenW(server) : 0;
    dlen = dn ? lstrlenW(dn) : 0;
    total = 7 + slen + (slen && dlen ? 1 : 0) + dlen + 1;
    res = AllocADsMem((DWORD)(total * sizeof(WCHAR)));
    if (!res) return E_OUTOFMEMORY;
    lstrcpyW(res, L"LDAP://");
    if (slen) lstrcatW(res, server);
    if (slen && dlen) lstrcatW(res, L"/");
    if (dlen) lstrcatW(res, dn);
    *ads_path = res;
    return S_OK;
}

HRESULT WINAPI BuildADsPathFromLDAPPath2(DWORD server_present, LPCWSTR server, DWORD port,
                                         LPCWSTR dn, DWORD flags, LPWSTR *ads_path)
{
    TRACE("(%lu, %s, %lu, %s, %#lx, %p)\n", server_present, debugstr_w(server), port,
          debugstr_w(dn), flags, ads_path);
    return BuildADsPathFromLDAPPath(server_present ? server : NULL, dn, ads_path);
}

HRESULT WINAPI BuildLDAPPathFromADsPath(LPCWSTR ads_path, LPWSTR *ldap_path)
{
    const WCHAR *p;
    TRACE("(%s, %p)\n", debugstr_w(ads_path), ldap_path);
    if (!ads_path || !ldap_path) return E_INVALIDARG;
    p = wcsstr(ads_path, L"://");
    p = p ? p + 3 : ads_path;
    *ldap_path = AllocADsStr(p);
    return *ldap_path ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI BuildLDAPPathFromADsPath2(LPCWSTR ads_path, LPWSTR *server, LPWSTR *dn, DWORD *port)
{
    const WCHAR *p, *slash;
    TRACE("(%s, %p, %p, %p)\n", debugstr_w(ads_path), server, dn, port);
    if (!ads_path) return E_INVALIDARG;
    if (server) *server = NULL;
    if (dn) *dn = NULL;
    if (port) *port = 389;
    p = wcsstr(ads_path, L"://");
    p = p ? p + 3 : ads_path;
    slash = wcschr(p, '/');
    if (slash)
    {
        if (server)
        {
            SIZE_T len = (SIZE_T)(slash - p);
            *server = AllocADsMem((DWORD)((len + 1) * sizeof(WCHAR)));
            if (!*server) return E_OUTOFMEMORY;
            memcpy(*server, p, len * sizeof(WCHAR));
            (*server)[len] = 0;
        }
        if (dn) *dn = AllocADsStr(slash + 1);
    }
    else if (dn)
    {
        *dn = AllocADsStr(p);
    }
    return S_OK;
}

HRESULT WINAPI ConvertSidToString(const BYTE *sid, LPWSTR out_buf, DWORD *out_len)
{
    FIXME("(%p, %p, %p): stub\n", sid, out_buf, out_len);
    if (!sid || !out_len) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertSidToU2Trustee(LPCWSTR server, void *creds, const BYTE *sid,
                                     LPWSTR *trustee, DWORD flags)
{
    FIXME("(%s, %p, %p, %p, %#lx): stub\n", debugstr_w(server), creds, sid, trustee, flags);
    if (trustee) *trustee = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ConvertU2TrusteeToSid(LPCWSTR server, void *creds, LPCWSTR trustee,
                                     BYTE **sid, DWORD flags)
{
    FIXME("(%s, %p, %s, %p, %#lx): stub\n", debugstr_w(server), creds, debugstr_w(trustee), sid, flags);
    if (sid) *sid = NULL;
    return E_NOTIMPL;
}

void * WINAPI FindEntryInSearchTable(LPCWSTR name, void *table, DWORD count)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(name), table, count);
    return NULL;
}

DWORD WINAPI FindSearchTableIndex(LPCWSTR name, void *table, DWORD count)
{
    TRACE("(%s, %p, %lu)\n", debugstr_w(name), table, count);
    return (DWORD)-1;
}

HRESULT WINAPI SortAndRemoveDuplicateOIDs(LPWSTR *oids, DWORD *count)
{
    TRACE("(%p, %p)\n", oids, count);
    if (!count) return E_INVALIDARG;
    return S_OK;
}

/***********************************************************************
 * ADs* and ADSI* Directory Operations
 */
HRESULT WINAPI ADSIOpenDSObject(LPCWSTR dn, LPCWSTR user, LPCWSTR pass, DWORD flags, HANDLE *obj)
{
    FIXME("(%s, %s, %p, %#lx, %p): stub\n", debugstr_w(dn), debugstr_w(user), pass, flags, obj);
    if (!dn || !obj) return E_INVALIDARG;
    *obj = NULL;
    return HRESULT_FROM_WIN32(ERROR_DS_SERVER_DOWN);
}

HRESULT WINAPI ADSICloseDSObject(HANDLE obj)
{
    TRACE("(%p)\n", obj);
    return S_OK;
}

HRESULT WINAPI ADSICreateDSObject(HANDLE parent, LPCWSTR rdn, void *attrs, DWORD num_attrs)
{
    FIXME("(%p, %s, %p, %lu): stub\n", parent, debugstr_w(rdn), attrs, num_attrs);
    return E_NOTIMPL;
}

HRESULT WINAPI ADSIDeleteDSObject(HANDLE parent, LPCWSTR rdn)
{
    FIXME("(%p, %s): stub\n", parent, debugstr_w(rdn));
    return E_NOTIMPL;
}

HRESULT WINAPI ADSIModifyRdn(HANDLE parent, LPCWSTR old_rdn, LPCWSTR new_rdn)
{
    FIXME("(%p, %s, %s): stub\n", parent, debugstr_w(old_rdn), debugstr_w(new_rdn));
    return E_NOTIMPL;
}

HRESULT WINAPI ADSIGetObjectAttributes(HANDLE obj, LPWSTR *attr_names, DWORD num_attrs,
                                       void **attrs_out, DWORD *num_returned)
{
    FIXME("(%p, %p, %lu, %p, %p): stub\n", obj, attr_names, num_attrs, attrs_out, num_returned);
    if (attrs_out) *attrs_out = NULL;
    if (num_returned) *num_returned = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ADSISetObjectAttributes(HANDLE obj, void *attrs, DWORD num_attrs, DWORD *num_modified)
{
    FIXME("(%p, %p, %lu, %p): stub\n", obj, attrs, num_attrs, num_modified);
    if (num_modified) *num_modified = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ADSISetSearchPreference(HANDLE obj, void *prefs, DWORD num_prefs)
{
    FIXME("(%p, %p, %lu): stub\n", obj, prefs, num_prefs);
    return E_NOTIMPL;
}

HRESULT WINAPI ADSIExecuteSearch(HANDLE obj, LPCWSTR filter, LPWSTR *attr_names, DWORD num_attrs, HANDLE *search)
{
    FIXME("(%p, %s, %p, %lu, %p): stub\n", obj, debugstr_w(filter), attr_names, num_attrs, search);
    if (search) *search = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ADSIAbandonSearch(HANDLE obj, HANDLE search)
{
    TRACE("(%p, %p)\n", obj, search);
    return S_OK;
}

HRESULT WINAPI ADSICloseSearchHandle(HANDLE obj, HANDLE search)
{
    TRACE("(%p, %p)\n", obj, search);
    return S_OK;
}

HRESULT WINAPI ADSIGetFirstRow(HANDLE obj, HANDLE search)
{
    FIXME("(%p, %p): stub\n", obj, search);
    return S_ADS_NOMORE_ROWS;
}

HRESULT WINAPI ADSIGetNextRow(HANDLE obj, HANDLE search)
{
    FIXME("(%p, %p): stub\n", obj, search);
    return S_ADS_NOMORE_ROWS;
}

HRESULT WINAPI ADSIGetPreviousRow(HANDLE obj, HANDLE search)
{
    FIXME("(%p, %p): stub\n", obj, search);
    return S_ADS_NOMORE_ROWS;
}

HRESULT WINAPI ADSIGetNextColumnName(HANDLE obj, HANDLE search, LPWSTR *col_name)
{
    FIXME("(%p, %p, %p): stub\n", obj, search, col_name);
    if (col_name) *col_name = NULL;
    return S_ADS_NOMORE_COLUMNS;
}

HRESULT WINAPI ADSIGetColumn(HANDLE obj, HANDLE search, LPCWSTR col_name, void *col)
{
    FIXME("(%p, %p, %s, %p): stub\n", obj, search, debugstr_w(col_name), col);
    return E_ADS_COLUMN_NOT_SET;
}

HRESULT WINAPI ADSIFreeColumn(HANDLE obj, void *col)
{
    TRACE("(%p, %p)\n", obj, col);
    return S_OK;
}

HRESULT WINAPI ADsAbandonSearch(HANDLE search)
{
    TRACE("(%p)\n", search);
    return S_OK;
}

HRESULT WINAPI ADsCloseSearchHandle(HANDLE search)
{
    TRACE("(%p)\n", search);
    return S_OK;
}

HRESULT WINAPI ADsCreateAttributeDefinition(LPCWSTR name, void *attr_def)
{
    FIXME("(%s, %p): stub\n", debugstr_w(name), attr_def);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsCreateClassDefinition(LPCWSTR name, void *class_def)
{
    FIXME("(%s, %p): stub\n", debugstr_w(name), class_def);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsWriteAttributeDefinition(LPCWSTR name, void *attr_def)
{
    FIXME("(%s, %p): stub\n", debugstr_w(name), attr_def);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsWriteClassDefinition(LPCWSTR name, void *class_def)
{
    FIXME("(%s, %p): stub\n", debugstr_w(name), class_def);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsDeleteAttributeDefinition(LPCWSTR name)
{
    FIXME("(%s): stub\n", debugstr_w(name));
    return E_NOTIMPL;
}

HRESULT WINAPI ADsDeleteClassDefinition(LPCWSTR name)
{
    FIXME("(%s): stub\n", debugstr_w(name));
    return E_NOTIMPL;
}

HRESULT WINAPI ADsCreateDSObject(void *ldp, LPCWSTR dn, void *attrs, DWORD num_attrs, void *controls)
{
    FIXME("(%p, %s, %p, %lu, %p): stub\n", ldp, debugstr_w(dn), attrs, num_attrs, controls);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsCreateDSObjectExt(void *ldp, LPCWSTR dn, void *attrs, DWORD num_attrs,
                                    void *server_ctrl, DWORD flags, void *client_ctrl)
{
    FIXME("(%p, %s, %p, %lu, %p, %#lx, %p): stub\n", ldp, debugstr_w(dn), attrs, num_attrs,
          server_ctrl, flags, client_ctrl);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsDeleteDSObject(void *ldp, LPCWSTR dn, void *controls)
{
    FIXME("(%p, %s, %p): stub\n", ldp, debugstr_w(dn), controls);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsEnumAttributes(LPCWSTR server, LPCWSTR dn, struct ads_creds_val creds,
                                 LPWSTR *attr_names, DWORD num_attrs, void **attrs_out,
                                 DWORD *num_returned, DWORD *port)
{
    FIXME("(%s, %s, ..., %p, %lu, %p, %p, %p): stub\n", debugstr_w(server), debugstr_w(dn),
          attr_names, num_attrs, attrs_out, num_returned, port);
    if (attrs_out) *attrs_out = NULL;
    if (num_returned) *num_returned = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ADsEnumClasses(void *a, DWORD b, void *c, void *d)
{
    FIXME("(%p, %lu, %p, %p): stub\n", a, b, c, d);
    return E_NOTIMPL;
}

HRESULT WINAPI ADsExecuteSearch(void *ldp, struct ads_search_pref_val pref, LPCWSTR base_dn,
                                LPCWSTR filter, LPWSTR *attr_names, DWORD num_attrs,
                                void *server_ctrl, void *client_ctrl, HANDLE *search)
{
    FIXME("(%p, ..., %s, %s, %p, %lu, %p, %p, %p): stub\n", ldp, debugstr_w(base_dn),
          debugstr_w(filter), attr_names, num_attrs, server_ctrl, client_ctrl, search);
    if (search) *search = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ADsFreeColumn(void *col)
{
    TRACE("(%p)\n", col);
    return S_OK;
}

HRESULT WINAPI ADsGetColumn(HANDLE search, LPCWSTR col_name, void *creds, DWORD port, void *col)
{
    FIXME("(%p, %s, %p, %lu, %p): stub\n", search, debugstr_w(col_name), creds, port, col);
    return E_ADS_COLUMN_NOT_SET;
}

HRESULT WINAPI ADsGetFirstRow(HANDLE search, void *creds)
{
    FIXME("(%p, %p): stub\n", search, creds);
    return S_ADS_NOMORE_ROWS;
}

HRESULT WINAPI ADsGetNextRow(HANDLE search, void *creds)
{
    FIXME("(%p, %p): stub\n", search, creds);
    return S_ADS_NOMORE_ROWS;
}

HRESULT WINAPI ADsGetPreviousRow(HANDLE search, void *creds)
{
    FIXME("(%p, %p): stub\n", search, creds);
    return S_ADS_NOMORE_ROWS;
}

HRESULT WINAPI ADsGetNextColumnName(HANDLE search, LPWSTR *col_name)
{
    FIXME("(%p, %p): stub\n", search, col_name);
    if (col_name) *col_name = NULL;
    return S_ADS_NOMORE_COLUMNS;
}

HRESULT WINAPI ADsHelperGetCurrentRowMessage(HANDLE search, void **ldp, void **msg)
{
    FIXME("(%p, %p, %p): stub\n", search, ldp, msg);
    if (ldp) *ldp = NULL;
    if (msg) *msg = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI ADsGetObjectAttributes(void *ldp, LPCWSTR server, LPCWSTR dn,
                                      struct ads_creds_val creds, DWORD port, BOOL flags,
                                      LPWSTR *attr_names, DWORD num_attrs,
                                      void **attrs_out, DWORD *num_returned)
{
    FIXME("(%p, %s, %s, ..., %lu, %d, %p, %lu, %p, %p): stub\n", ldp, debugstr_w(server),
          debugstr_w(dn), port, flags, attr_names, num_attrs, attrs_out, num_returned);
    if (attrs_out) *attrs_out = NULL;
    if (num_returned) *num_returned = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ADsSetObjectAttributes(void *ldp, LPCWSTR server, LPCWSTR dn,
                                      struct ads_creds_val creds, DWORD port, BOOL flags,
                                      void *attrs, DWORD num_attrs, DWORD *num_modified)
{
    FIXME("(%p, %s, %s, ..., %lu, %d, %p, %lu, %p): stub\n", ldp, debugstr_w(server),
          debugstr_w(dn), port, flags, attrs, num_attrs, num_modified);
    if (num_modified) *num_modified = 0;
    return E_NOTIMPL;
}

HRESULT WINAPI ADsSetSearchPreference(void *prefs, DWORD num_prefs, void *ldap_pref,
                                      LPCWSTR server, LPCWSTR dn, void *creds, DWORD port)
{
    FIXME("(%p, %lu, %p, %s, %s, %p, %lu): stub\n", prefs, num_prefs, ldap_pref,
          debugstr_w(server), debugstr_w(dn), creds, port);
    return S_OK;
}
