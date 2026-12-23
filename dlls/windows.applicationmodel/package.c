/* WinRT Windows.ApplicationModel Package, PackageId & PackageStatus Implementation
 *
 * Copyright (C) 2023 Mohamad Al-Jaf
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

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(model);

#ifndef PACKAGE_FILTER_DIRECT
#define PACKAGE_FILTER_DIRECT 0x00000020
#endif

/* Local private StorageFolderStatics definition (avoids header conflict with windows.storage.idl) */
static const IID local_IID_IStorageFolderStatics =
    {0x08f327ff, 0x85d5, 0x48b9, {0xae, 0xe9, 0x28, 0x51, 0x1e, 0x33, 0x9f, 0x9f}};
static const IID local_IID_IStorageFileStatics =
    {0x5984c710, 0xdaf2, 0x43c8, {0x8b, 0xb4, 0xa4, 0xd3, 0xea, 0xcf, 0xd0, 0x3f}};

typedef struct local_IStorageFolderStatics local_IStorageFolderStatics;
struct local_IStorageFolderStaticsVtbl
{
    HRESULT (WINAPI *QueryInterface)(local_IStorageFolderStatics *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(local_IStorageFolderStatics *);
    ULONG   (WINAPI *Release)(local_IStorageFolderStatics *);
    HRESULT (WINAPI *GetIids)(local_IStorageFolderStatics *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(local_IStorageFolderStatics *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(local_IStorageFolderStatics *, TrustLevel *);
    HRESULT (WINAPI *GetFolderFromPathAsync)(local_IStorageFolderStatics *, HSTRING,
                                             IAsyncOperation_StorageFolder **);
};
struct local_IStorageFolderStatics { const struct local_IStorageFolderStaticsVtbl *lpVtbl; };

typedef struct local_IStorageFileStatics local_IStorageFileStatics;
struct local_IStorageFileStaticsVtbl
{
    HRESULT (WINAPI *QueryInterface)(local_IStorageFileStatics *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(local_IStorageFileStatics *);
    ULONG   (WINAPI *Release)(local_IStorageFileStatics *);
    HRESULT (WINAPI *GetIids)(local_IStorageFileStatics *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(local_IStorageFileStatics *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(local_IStorageFileStatics *, TrustLevel *);
    HRESULT (WINAPI *GetFileFromPathAsync)(local_IStorageFileStatics *, HSTRING,
                                           IAsyncOperation_StorageFile **);
};
struct local_IStorageFileStatics { const struct local_IStorageFileStaticsVtbl *lpVtbl; };

static BOOL build_safe_child_path(const WCHAR *base, const WCHAR *rel, WCHAR *out, UINT32 cap);

/* =====================================================================
 * Minimal bounded XML parser for AppxManifest.xml
 * ===================================================================== */
static char *read_utf8_file(const WCHAR *path, DWORD *out_size)
{
    HANDLE hf;
    LARGE_INTEGER li;
    DWORD rd = 0;
    char *buf;

    hf = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(hf, &li) || li.QuadPart <= 0 || li.QuadPart > 4 * 1024 * 1024)
    {
        CloseHandle(hf);
        return NULL;
    }
    if (!(buf = malloc((size_t)li.QuadPart + 1)))
    {
        CloseHandle(hf);
        return NULL;
    }
    if (!ReadFile(hf, buf, (DWORD)li.QuadPart, &rd, NULL))
    {
        free(buf);
        CloseHandle(hf);
        return NULL;
    }
    CloseHandle(hf);
    buf[rd] = '\0';
    if (out_size) *out_size = rd;
    return buf;
}

static BOOL xml_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static BOOL xml_namech(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':';
}

static const char *xml_local(const char *s, size_t len, size_t *out_len)
{
    const char *c = memchr(s, ':', len);
    if (c) { *out_len = len - (size_t)(c - s) - 1; return c + 1; }
    *out_len = len;
    return s;
}

static WCHAR *xml_decode_dup(const char *src, size_t src_len)
{
    char *tmp;
    size_t i = 0, o = 0;
    int wlen;
    WCHAR *w;

    if (!src || !src_len) return wcsdup(L"");
    if (!(tmp = malloc(src_len + 1))) return NULL;
    while (i < src_len)
    {
        if (src[i] == '&')
        {
            if (src_len - i >= 4 && !memcmp(src + i, "&lt;", 4)) { tmp[o++] = '<'; i += 4; continue; }
            if (src_len - i >= 4 && !memcmp(src + i, "&gt;", 4)) { tmp[o++] = '>'; i += 4; continue; }
            if (src_len - i >= 5 && !memcmp(src + i, "&amp;", 5)) { tmp[o++] = '&'; i += 5; continue; }
            if (src_len - i >= 6 && !memcmp(src + i, "&quot;", 6)) { tmp[o++] = '"'; i += 6; continue; }
            if (src_len - i >= 6 && !memcmp(src + i, "&apos;", 6)) { tmp[o++] = '\''; i += 6; continue; }
        }
        tmp[o++] = src[i++];
    }
    tmp[o] = '\0';
    wlen = MultiByteToWideChar(CP_UTF8, 0, tmp, (int)o, NULL, 0);
    if (wlen <= 0) { free(tmp); return wcsdup(L""); }
    if (!(w = malloc(((size_t)wlen + 1) * sizeof(WCHAR)))) { free(tmp); return NULL; }
    MultiByteToWideChar(CP_UTF8, 0, tmp, (int)o, w, wlen);
    w[wlen] = 0;
    free(tmp);
    return w;
}

static WCHAR *xml_attr_dup(const char *tag_s, const char *tag_e, const char *attr)
{
    size_t alen = strlen(attr);
    const char *p = tag_s;

    while (p < tag_e && !xml_space(*p)) p++;
    while (p < tag_e)
    {
        const char *ns, *vs, *ve, *loc;
        size_t nl, ll;
        char q;
        while (p < tag_e && xml_space(*p)) p++;
        if (p >= tag_e || *p == '/' || *p == '>') break;
        ns = p;
        while (p < tag_e && xml_namech(*p)) p++;
        nl = (size_t)(p - ns);
        while (p < tag_e && xml_space(*p)) p++;
        if (p >= tag_e || *p != '=') continue;
        p++;
        while (p < tag_e && xml_space(*p)) p++;
        if (p >= tag_e || (*p != '"' && *p != '\'')) break;
        q = *p++;
        vs = p;
        while (p < tag_e && *p != q) p++;
        ve = p;
        if (p < tag_e) p++;
        loc = xml_local(ns, nl, &ll);
        if (ll == alen && !memcmp(loc, attr, alen))
            return xml_decode_dup(vs, (size_t)(ve - vs));
    }
    return NULL;
}

static BOOL xml_find_tag_from(const char *start, const char *end, const char *tag,
                              const char **out_os, const char **out_oe,
                              const char **out_is, const char **out_ie,
                              const char **out_next)
{
    size_t tlen = strlen(tag);
    const char *p = start;

    while (p < end)
    {
        const char *lt = memchr(p, '<', (size_t)(end - p));
        const char *gt, *ns, *loc;
        size_t nl, ll;
        BOOL self_close = FALSE;

        if (!lt) return FALSE;
        p = lt + 1;
        if (p >= end) return FALSE;
        if (end - p >= 3 && !memcmp(p, "!--", 3))
        {
            const char *ce = strstr(p + 3, "-->");
            if (!ce || ce >= end) return FALSE;
            p = ce + 3;
            continue;
        }
        if (*p == '?' || *p == '!' || *p == '/')
        {
            gt = memchr(p, '>', (size_t)(end - p));
            if (!gt) return FALSE;
            p = gt + 1;
            continue;
        }
        ns = p;
        while (p < end && xml_namech(*p)) p++;
        nl = (size_t)(p - ns);
        gt = p;
        while (gt < end && *gt != '>')
        {
            if (*gt == '"' || *gt == '\'')
            {
                char q = *gt++;
                while (gt < end && *gt != q) gt++;
            }
            if (gt < end) gt++;
        }
        if (gt >= end) return FALSE;
        if (gt > ns && *(gt - 1) == '/') self_close = TRUE;

        loc = xml_local(ns, nl, &ll);
        if (ll == tlen && !memcmp(loc, tag, tlen))
        {
            const char *in_s = self_close ? gt : gt + 1;
            const char *in_e = in_s;
            const char *after = gt + 1;
            if (!self_close)
            {
                const char *q = gt + 1;
                while (q < end)
                {
                    const char *clt = memchr(q, '<', (size_t)(end - q));
                    if (!clt) break;
                    if (clt + 1 < end && clt[1] == '/')
                    {
                        const char *cn = clt + 2, *ce = cn, *cloc;
                        size_t cll;
                        while (ce < end && xml_namech(*ce)) ce++;
                        cloc = xml_local(cn, (size_t)(ce - cn), &cll);
                        if (cll == tlen && !memcmp(cloc, tag, tlen))
                        {
                            const char *cgt = memchr(ce, '>', (size_t)(end - ce));
                            in_e = clt;
                            after = cgt ? cgt + 1 : ce;
                            break;
                        }
                    }
                    q = clt + 1;
                }
            }
            if (out_os) *out_os = ns;
            if (out_oe) *out_oe = gt;
            if (out_is) *out_is = in_s;
            if (out_ie) *out_ie = in_e;
            if (out_next) *out_next = after;
            return TRUE;
        }
        p = gt + 1;
    }
    return FALSE;
}

/* =====================================================================
 * Package metadata helpers & ms-resource: resolution
 * ===================================================================== */
void appmodel_package_data_free(struct appmodel_package_data *d)
{
    UINT32 i;
    if (!d) return;
    free(d->name);
    free(d->publisher);
    free(d->publisher_id);
    free(d->resource_id);
    free(d->full_name);
    free(d->family_name);
    free(d->installed_path);
    free(d->display_name);
    free(d->publisher_display_name);
    free(d->description);
    free(d->logo_rel);
    free(d->app_id);
    free(d->aumid);
    free(d->app_display_name);
    free(d->app_description);
    free(d->app_logo_rel);
    for (i = 0; i < d->num_file_exts; i++) free(d->file_exts[i]);
    free(d->file_exts);
    memset(d, 0, sizeof(*d));
}

static HRESULT appmodel_package_data_clone(const struct appmodel_package_data *src,
                                           struct appmodel_package_data *dst)
{
    UINT32 i;
    memset(dst, 0, sizeof(*dst));
    dst->version = src->version;
    dst->arch = src->arch;
    dst->is_framework = src->is_framework;
    dst->is_resource_pkg = src->is_resource_pkg;
    dst->is_bundle = src->is_bundle;
    dst->is_dev_mode = src->is_dev_mode;

    if (src->name && !(dst->name = wcsdup(src->name))) goto oom;
    if (src->publisher && !(dst->publisher = wcsdup(src->publisher))) goto oom;
    if (src->publisher_id && !(dst->publisher_id = wcsdup(src->publisher_id))) goto oom;
    if (src->resource_id && !(dst->resource_id = wcsdup(src->resource_id))) goto oom;
    if (src->full_name && !(dst->full_name = wcsdup(src->full_name))) goto oom;
    if (src->family_name && !(dst->family_name = wcsdup(src->family_name))) goto oom;
    if (src->installed_path && !(dst->installed_path = wcsdup(src->installed_path))) goto oom;
    if (src->display_name && !(dst->display_name = wcsdup(src->display_name))) goto oom;
    if (src->publisher_display_name && !(dst->publisher_display_name = wcsdup(src->publisher_display_name))) goto oom;
    if (src->description && !(dst->description = wcsdup(src->description))) goto oom;
    if (src->logo_rel && !(dst->logo_rel = wcsdup(src->logo_rel))) goto oom;
    if (src->app_id && !(dst->app_id = wcsdup(src->app_id))) goto oom;
    if (src->aumid && !(dst->aumid = wcsdup(src->aumid))) goto oom;
    if (src->app_display_name && !(dst->app_display_name = wcsdup(src->app_display_name))) goto oom;
    if (src->app_description && !(dst->app_description = wcsdup(src->app_description))) goto oom;
    if (src->app_logo_rel && !(dst->app_logo_rel = wcsdup(src->app_logo_rel))) goto oom;
    if (src->num_file_exts)
    {
        if (!(dst->file_exts = calloc(src->num_file_exts, sizeof(*dst->file_exts)))) goto oom;
        dst->num_file_exts = src->num_file_exts;
        for (i = 0; i < src->num_file_exts; i++)
            if (src->file_exts[i] && !(dst->file_exts[i] = wcsdup(src->file_exts[i]))) goto oom;
    }
    return S_OK;

oom:
    appmodel_package_data_free(dst);
    return E_OUTOFMEMORY;
}

HRESULT appmodel_resolve_ms_resource(const WCHAR *raw, const WCHAR *pkg_full_name, WCHAR **out)
{
    WCHAR buf[1024];
    SIZE_T req = 0;

    *out = NULL;
    if (!raw) { *out = wcsdup(L""); return *out ? S_OK : E_OUTOFMEMORY; }

    if (!_wcsnicmp(raw, L"ms-resource:", 12) || (raw[0] == L'@' && raw[1] == L'{'))
    {
        HRESULT hr = ResourceManagerQueueGetString(raw, pkg_full_name, NULL, buf, ARRAY_SIZE(buf), &req);
        if (hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) && req > ARRAY_SIZE(buf) && req <= 65536)
        {
            WCHAR *dyn = malloc(req * sizeof(WCHAR));
            if (!dyn) return E_OUTOFMEMORY;
            hr = ResourceManagerQueueGetString(raw, pkg_full_name, NULL, dyn, req, &req);
            if (SUCCEEDED(hr) && dyn[0])
            {
                *out = dyn;
                return S_OK;
            }
            free(dyn);
        }
        else if (SUCCEEDED(hr) && buf[0])
        {
            *out = wcsdup(buf);
            return *out ? S_OK : E_OUTOFMEMORY;
        }
    }
    *out = wcsdup(raw);
    return *out ? S_OK : E_OUTOFMEMORY;
}

static void re_resolve_manifest_field(WCHAR **field, const WCHAR *pkg_full_name)
{
    if (!field || !*field) return;
    if (!_wcsnicmp(*field, L"ms-resource:", 12) || ((*field)[0] == L'@' && (*field)[1] == L'{'))
    {
        WCHAR *res = NULL;
        if (SUCCEEDED(appmodel_resolve_ms_resource(*field, pkg_full_name, &res)) && res)
        {
            free(*field);
            *field = res;
        }
    }
}

static void populate_manifest_metadata(const WCHAR *manifest_path, struct appmodel_package_data *d)
{
    DWORD size = 0;
    char *xml = read_utf8_file(manifest_path, &size);
    const char *os, *oe, *is, *ie, *next;

    if (!xml) return;

    /* <Identity> fallback fields if not already set by kernelbase */
    if (xml_find_tag_from(xml, xml + size, "Identity", &os, &oe, NULL, NULL, NULL))
    {
        if (!d->name) d->name = xml_attr_dup(os, oe, "Name");
        if (!d->publisher) d->publisher = xml_attr_dup(os, oe, "Publisher");
        if (!d->resource_id)
        {
            WCHAR *rid = xml_attr_dup(os, oe, "ResourceId");
            d->resource_id = rid ? rid : wcsdup(L"");
        }
        if (!d->version.Major && !d->version.Minor && !d->version.Build && !d->version.Revision)
        {
            WCHAR *ver = xml_attr_dup(os, oe, "Version");
            if (ver)
            {
                UINT32 maj = 0, min = 0, bld = 0, rev = 0;
                swscanf(ver, L"%u.%u.%u.%u", &maj, &min, &bld, &rev);
                d->version.Major = (UINT16)maj;
                d->version.Minor = (UINT16)min;
                d->version.Build = (UINT16)bld;
                d->version.Revision = (UINT16)rev;
                free(ver);
            }
        }
        {
            WCHAR *arch_s = xml_attr_dup(os, oe, "ProcessorArchitecture");
            if (arch_s)
            {
                if (!_wcsicmp(arch_s, L"x86")) d->arch = ProcessorArchitecture_X86;
                else if (!_wcsicmp(arch_s, L"x64")) d->arch = ProcessorArchitecture_X64;
                else if (!_wcsicmp(arch_s, L"arm")) d->arch = ProcessorArchitecture_Arm;
                else if (!_wcsicmp(arch_s, L"arm64")) d->arch = ProcessorArchitecture_Arm64;
                else if (!_wcsicmp(arch_s, L"neutral")) d->arch = ProcessorArchitecture_Neutral;
                else d->arch = ProcessorArchitecture_Unknown;
                free(arch_s);
            }
        }
    }

    /* <Properties> */
    if (xml_find_tag_from(xml, xml + size, "Properties", NULL, NULL, &is, &ie, NULL))
    {
        const char *ts, *te;
        if (xml_find_tag_from(is, ie, "DisplayName", NULL, NULL, &ts, &te, NULL))
        {
            WCHAR *raw = xml_decode_dup(ts, (size_t)(te - ts));
            appmodel_resolve_ms_resource(raw, d->full_name, &d->display_name);
            free(raw);
        }
        if (xml_find_tag_from(is, ie, "PublisherDisplayName", NULL, NULL, &ts, &te, NULL))
        {
            WCHAR *raw = xml_decode_dup(ts, (size_t)(te - ts));
            appmodel_resolve_ms_resource(raw, d->full_name, &d->publisher_display_name);
            free(raw);
        }
        if (xml_find_tag_from(is, ie, "Description", NULL, NULL, &ts, &te, NULL))
        {
            WCHAR *raw = xml_decode_dup(ts, (size_t)(te - ts));
            appmodel_resolve_ms_resource(raw, d->full_name, &d->description);
            free(raw);
        }
        if (xml_find_tag_from(is, ie, "Logo", NULL, NULL, &ts, &te, NULL))
            d->logo_rel = xml_decode_dup(ts, (size_t)(te - ts));
        if (xml_find_tag_from(is, ie, "Framework", NULL, NULL, &ts, &te, NULL))
        {
            WCHAR *fw = xml_decode_dup(ts, (size_t)(te - ts));
            d->is_framework = (fw && !_wcsicmp(fw, L"true")) ? TRUE : FALSE;
            free(fw);
        }
        if (xml_find_tag_from(is, ie, "ResourcePackage", NULL, NULL, &ts, &te, NULL))
        {
            WCHAR *rp = xml_decode_dup(ts, (size_t)(te - ts));
            d->is_resource_pkg = (rp && !_wcsicmp(rp, L"true")) ? TRUE : FALSE;
            free(rp);
        }
    }

    /* <Applications><Application> */
    if (xml_find_tag_from(xml, xml + size, "Applications", NULL, NULL, &is, &ie, NULL))
    {
        const char *app_os = NULL, *app_oe = NULL, *app_is = NULL, *app_ie = NULL;
        const char *cur_is = NULL, *cur_ie = NULL;
        WCHAR want_appid[128] = {0};
        const char *cur = is;

        GetEnvironmentVariableW(L"WINE_APPX_APPID", want_appid, ARRAY_SIZE(want_appid));
        while (xml_find_tag_from(cur, ie, "Application", &os, &oe, &cur_is, &cur_ie, &next))
        {
            WCHAR *id = xml_attr_dup(os, oe, "Id");
            if (!app_os) { app_os = os; app_oe = oe; app_is = cur_is; app_ie = cur_ie; }
            if (want_appid[0] && id && !_wcsicmp(id, want_appid))
            {
                app_os = os; app_oe = oe; app_is = cur_is; app_ie = cur_ie;
                free(id);
                break;
            }
            free(id);
            cur = next;
        }
        if (app_os)
        {
            const char *vos, *voe;
            d->app_id = xml_attr_dup(app_os, app_oe, "Id");
            if (xml_find_tag_from(app_is, app_ie, "VisualElements", &vos, &voe, NULL, NULL, NULL))
            {
                WCHAR *raw_dn = xml_attr_dup(vos, voe, "DisplayName");
                WCHAR *raw_desc = xml_attr_dup(vos, voe, "Description");
                if (raw_dn) { appmodel_resolve_ms_resource(raw_dn, d->full_name, &d->app_display_name); free(raw_dn); }
                if (raw_desc) { appmodel_resolve_ms_resource(raw_desc, d->full_name, &d->app_description); free(raw_desc); }
                d->app_logo_rel = xml_attr_dup(vos, voe, "Square150x150Logo");
                if (!d->app_logo_rel) d->app_logo_rel = xml_attr_dup(vos, voe, "Logo");
                if (!d->app_logo_rel) d->app_logo_rel = xml_attr_dup(vos, voe, "Square44x44Logo");
                if (!d->app_logo_rel) d->app_logo_rel = xml_attr_dup(vos, voe, "Square30x30Logo");
                if (!d->app_logo_rel) d->app_logo_rel = xml_attr_dup(vos, voe, "SmallLogo");
            }
            /* Parse <FileType> elements inside <FileTypeAssociation> */
            {
                const char *ft_cur = app_is;
                const char *ft_is, *ft_ie, *ft_next;
                while (xml_find_tag_from(ft_cur, app_ie, "FileType", NULL, NULL, &ft_is, &ft_ie, &ft_next))
                {
                    WCHAR *ext = xml_decode_dup(ft_is, (size_t)(ft_ie - ft_is));
                    if (ext && ext[0])
                    {
                        WCHAR **narr = realloc(d->file_exts, (d->num_file_exts + 1) * sizeof(*narr));
                        if (narr)
                        {
                            d->file_exts = narr;
                            d->file_exts[d->num_file_exts++] = ext;
                        }
                        else free(ext);
                    }
                    else free(ext);
                    ft_cur = ft_next;
                }
            }
        }
    }

    free(xml);
}

static BOOL discover_loose_manifest(WCHAR *manifest_path, UINT32 cap, WCHAR *pkg_root, UINT32 root_cap)
{
    WCHAR buf[MAX_PATH];
    DWORD len;
    WCHAR *slash;

    len = GetEnvironmentVariableW(L"WINE_APPX_MANIFEST", buf, ARRAY_SIZE(buf));
    if (len > 0 && len < ARRAY_SIZE(buf) && GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES)
    {
        lstrcpynW(manifest_path, buf, cap);
        slash = wcsrchr(buf, L'\\');
        if (!slash) slash = wcsrchr(buf, L'/');
        if (slash)
        {
            size_t rlen = (size_t)(slash - buf);
            if (rlen == 2 && buf[1] == L':') rlen = 3;
            if (rlen < root_cap)
            {
                memcpy(pkg_root, buf, rlen * sizeof(WCHAR));
                pkg_root[rlen] = 0;
                return TRUE;
            }
        }
        return FALSE;
    }

    len = GetModuleFileNameW(NULL, buf, ARRAY_SIZE(buf));
    if (!len || len >= ARRAY_SIZE(buf)) return FALSE;
    slash = wcsrchr(buf, L'\\');
    if (!slash) return FALSE;
    *slash = 0;

    if (wcslen(buf) + 18 < ARRAY_SIZE(buf))
    {
        WCHAR cand[MAX_PATH];
        swprintf(cand, ARRAY_SIZE(cand), L"%s\\AppxManifest.xml", buf);
        if (GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES)
        {
            lstrcpynW(manifest_path, cand, cap);
            lstrcpynW(pkg_root, buf, root_cap);
            return TRUE;
        }
    }
    return FALSE;
}

HRESULT appmodel_load_current_package(struct appmodel_package_data *out)
{
    WCHAR full_buf[PACKAGE_FULL_NAME_MAX_LENGTH + 1] = {0};
    WCHAR fam_buf[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1] = {0};
    WCHAR path_buf[MAX_PATH] = {0};
    WCHAR manifest_path[MAX_PATH] = {0};
    UINT32 len = ARRAY_SIZE(full_buf);
    LONG ret;

    memset(out, 0, sizeof(*out));
    out->arch = ProcessorArchitecture_Neutral;

    ret = GetCurrentPackageFullName(&len, full_buf);
    if (ret == ERROR_SUCCESS)
    {
        BYTE id_buf[2048];
        UINT32 id_len = sizeof(id_buf);
        UINT32 fam_len = ARRAY_SIZE(fam_buf);
        UINT32 path_len = ARRAY_SIZE(path_buf);
        WCHAR aumid_buf[APPLICATION_USER_MODEL_ID_MAX_LENGTH + 1] = {0};
        UINT32 aumid_len = ARRAY_SIZE(aumid_buf);

        out->full_name = wcsdup(full_buf);
        if (GetCurrentPackageFamilyName(&fam_len, fam_buf) == ERROR_SUCCESS)
            out->family_name = wcsdup(fam_buf);
        if (GetCurrentPackagePath(&path_len, path_buf) == ERROR_SUCCESS)
            out->installed_path = wcsdup(path_buf);
        if (GetCurrentPackageId(&id_len, id_buf) == ERROR_SUCCESS)
        {
            const PACKAGE_ID *pid = (const PACKAGE_ID *)id_buf;
            out->name = wcsdup(pid->name ? pid->name : L"");
            out->publisher = wcsdup(pid->publisher ? pid->publisher : L"");
            out->publisher_id = wcsdup(pid->publisherId ? pid->publisherId : L"");
            out->resource_id = wcsdup(pid->resourceId ? pid->resourceId : L"");
            out->version.Major = pid->version.Major;
            out->version.Minor = pid->version.Minor;
            out->version.Build = pid->version.Build;
            out->version.Revision = pid->version.Revision;
            out->arch = (ProcessorArchitecture)pid->processorArchitecture;
        }
        if (GetCurrentApplicationUserModelId(&aumid_len, aumid_buf) == ERROR_SUCCESS)
            out->aumid = wcsdup(aumid_buf);

        if (out->installed_path && wcslen(out->installed_path) + 20 < ARRAY_SIZE(manifest_path))
        {
            swprintf(manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", out->installed_path);
            if (GetFileAttributesW(manifest_path) != INVALID_FILE_ATTRIBUTES)
            {
                WCHAR sig_path[MAX_PATH];
                swprintf(sig_path, ARRAY_SIZE(sig_path), L"%s\\AppxSignature.p7x", out->installed_path);
                out->is_dev_mode = (GetFileAttributesW(sig_path) == INVALID_FILE_ATTRIBUTES) ? TRUE : FALSE;
                populate_manifest_metadata(manifest_path, out);
            }
        }
    }
    else if (discover_loose_manifest(manifest_path, ARRAY_SIZE(manifest_path),
                                     path_buf, ARRAY_SIZE(path_buf)))
    {
        PACKAGE_ID pid;
        UINT32 flen = ARRAY_SIZE(full_buf);
        UINT32 famlen = ARRAY_SIZE(fam_buf);

        out->installed_path = wcsdup(path_buf);
        out->is_dev_mode = TRUE;
        populate_manifest_metadata(manifest_path, out);
        if (!out->name || !out->name[0])
        {
            appmodel_package_data_free(out);
            return HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);
        }

        {
            static WCHAR unknown_pub[] = L"CN=Unknown";
            memset(&pid, 0, sizeof(pid));
            pid.name = out->name;
            pid.publisher = out->publisher ? out->publisher : unknown_pub;
        }
        pid.resourceId = (out->resource_id && out->resource_id[0]) ? out->resource_id : NULL;
        pid.version.Major = out->version.Major;
        pid.version.Minor = out->version.Minor;
        pid.version.Build = out->version.Build;
        pid.version.Revision = out->version.Revision;
        pid.processorArchitecture = (UINT32)out->arch;

        if (PackageFullNameFromId(&pid, &flen, full_buf) == ERROR_SUCCESS)
        {
            out->full_name = wcsdup(full_buf);
            if (PackageFamilyNameFromFullName(full_buf, &famlen, fam_buf) == ERROR_SUCCESS)
                out->family_name = wcsdup(fam_buf);
            /* Extract canonical publisherId from computed full_name */
            {
                BYTE parsed[1024];
                UINT32 plen = sizeof(parsed);
                if (PackageIdFromFullName(full_buf, PACKAGE_INFORMATION_BASIC, &plen, parsed) == ERROR_SUCCESS)
                {
                    const PACKAGE_ID *pp = (const PACKAGE_ID *)parsed;
                    if (pp->publisherId) out->publisher_id = wcsdup(pp->publisherId);
                }
            }
        }
        /* Re-resolve ms-resource: and @{...} indirect references now that full_name is populated */
        re_resolve_manifest_field(&out->display_name, out->full_name);
        re_resolve_manifest_field(&out->publisher_display_name, out->full_name);
        re_resolve_manifest_field(&out->description, out->full_name);
        re_resolve_manifest_field(&out->app_display_name, out->full_name);
        re_resolve_manifest_field(&out->app_description, out->full_name);
    }
    else
    {
        return HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);
    }

    /* Strip trailing backslash unless drive root */
    if (out->installed_path)
    {
        size_t l = wcslen(out->installed_path);
        while (l > 3 && out->installed_path[l - 1] == L'\\')
            out->installed_path[--l] = 0;
    }

    if (!out->app_id || !out->app_id[0])
    {
        free(out->app_id);
        out->app_id = wcsdup(L"App");
    }
    if (!out->aumid && out->family_name)
    {
        size_t alen = wcslen(out->family_name) + 1 + wcslen(out->app_id) + 1;
        if ((out->aumid = malloc(alen * sizeof(WCHAR))))
            swprintf(out->aumid, alen, L"%s!%s", out->family_name, out->app_id);
    }
    return S_OK;
}

static HRESULT create_uri_from_string(const WCHAR *uri_str, IUriRuntimeClass **out)
{
    IActivationFactory *af = NULL;
    IUriRuntimeClassFactory *uf = NULL;
    HSTRING cls = NULL, huri = NULL;
    HRESULT hr;

    *out = NULL;
    hr = WindowsCreateString(RuntimeClass_Windows_Foundation_Uri,
                             (UINT32)wcslen(RuntimeClass_Windows_Foundation_Uri), &cls);
    if (FAILED(hr)) return hr;
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(cls);
    if (FAILED(hr)) return hr;
    hr = IActivationFactory_QueryInterface(af, &IID_IUriRuntimeClassFactory, (void **)&uf);
    IActivationFactory_Release(af);
    if (FAILED(hr)) return hr;

    hr = WindowsCreateString(uri_str, (UINT32)wcslen(uri_str), &huri);
    if (SUCCEEDED(hr))
    {
        hr = IUriRuntimeClassFactory_CreateUri(uf, huri, out);
        WindowsDeleteString(huri);
    }
    IUriRuntimeClassFactory_Release(uf);
    return hr;
}

HRESULT appmodel_create_uri_for_file(const WCHAR *pkg_root, const WCHAR *rel_path,
                                     IUriRuntimeClass **out)
{
    WCHAR uri_buf[MAX_PATH * 2];
    WCHAR *p;

    *out = NULL;
    if (!pkg_root || !pkg_root[0] || !rel_path || !rel_path[0]) return S_OK;

    swprintf(uri_buf, ARRAY_SIZE(uri_buf), L"file:///%s/%s", pkg_root, rel_path);
    for (p = uri_buf; *p; p++)
        if (*p == L'\\') *p = L'/';

    return create_uri_from_string(uri_buf, out);
}

static HRESULT try_get_storage_file(const WCHAR *full_path, IStorageFile **out)
{
    HSTRING cls = NULL, hpath = NULL;
    IActivationFactory *af = NULL;
    local_IStorageFileStatics *sfs = NULL;
    IAsyncOperation_StorageFile *op = NULL;
    HRESULT hr;

    *out = NULL;
    hr = WindowsCreateString(L"Windows.Storage.StorageFile", 27, &cls);
    if (FAILED(hr)) return hr;
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(cls);
    if (FAILED(hr) || !af) return FAILED(hr) ? hr : E_FAIL;

    hr = IActivationFactory_QueryInterface(af, &local_IID_IStorageFileStatics, (void **)&sfs);
    IActivationFactory_Release(af);
    if (FAILED(hr) || !sfs) return FAILED(hr) ? hr : E_NOINTERFACE;

    hr = WindowsCreateString(full_path, (UINT32)wcslen(full_path), &hpath);
    if (SUCCEEDED(hr))
    {
        hr = sfs->lpVtbl->GetFileFromPathAsync(sfs, hpath, &op);
        WindowsDeleteString(hpath);
    }
    sfs->lpVtbl->Release(sfs);
    if (FAILED(hr) || !op) return FAILED(hr) ? hr : E_FAIL;

    {
        IAsyncInfo *ai = NULL;
        if (SUCCEEDED(IAsyncOperation_StorageFile_QueryInterface(op, &IID_IAsyncInfo, (void **)&ai)))
        {
            AsyncStatus st = Started;
            DWORD tries = 0;
            while (SUCCEEDED(IAsyncInfo_get_Status(ai, &st)) && st == Started && tries++ < 500)
                Sleep(1);
            IAsyncInfo_Release(ai);
        }
    }
    hr = IAsyncOperation_StorageFile_GetResults(op, out);
    IAsyncOperation_StorageFile_Release(op);
    return hr;
}

HRESULT appmodel_create_logo_stream_ref(const WCHAR *pkg_root, const WCHAR *rel_path,
                                        IRandomAccessStreamReference **out)
{
    IActivationFactory *af = NULL;
    IRandomAccessStreamReferenceStatics *stat = NULL;
    IStorageFile *sf = NULL;
    IUriRuntimeClass *uri = NULL;
    HSTRING cls = NULL;
    WCHAR full_path[MAX_PATH];
    WCHAR uri_buf[MAX_PATH * 2];
    const WCHAR *clean_rel;
    WCHAR *p;
    HRESULT hr;

    *out = NULL;
    if (!pkg_root || !pkg_root[0] || !rel_path || !rel_path[0])
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    hr = WindowsCreateString(RuntimeClass_Windows_Storage_Streams_RandomAccessStreamReference,
                             (UINT32)wcslen(RuntimeClass_Windows_Storage_Streams_RandomAccessStreamReference),
                             &cls);
    if (FAILED(hr)) return hr;
    hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
    WindowsDeleteString(cls);
    if (FAILED(hr) || !af) return FAILED(hr) ? hr : E_FAIL;

    hr = IActivationFactory_QueryInterface(af, &IID_IRandomAccessStreamReferenceStatics, (void **)&stat);
    IActivationFactory_Release(af);
    if (FAILED(hr) || !stat) return FAILED(hr) ? hr : E_NOINTERFACE;

    clean_rel = rel_path;
    while (*clean_rel == L'\\' || *clean_rel == L'/') clean_rel++;

    /* Prefer CreateFromFile with a canonical StorageFile for <PackageRoot>\<Logo> */
    if (build_safe_child_path(pkg_root, clean_rel, full_path, ARRAY_SIZE(full_path)) &&
        SUCCEEDED(try_get_storage_file(full_path, &sf)) && sf)
    {
        hr = IRandomAccessStreamReferenceStatics_CreateFromFile(stat, sf, out);
        IStorageFile_Release(sf);
        if (SUCCEEDED(hr) && *out)
        {
            IRandomAccessStreamReferenceStatics_Release(stat);
            return S_OK;
        }
    }

    /* Fall back to ms-appx:/// URI (supported by RandomAccessStreamReference::CreateFromUri) */
    swprintf(uri_buf, ARRAY_SIZE(uri_buf), L"ms-appx:///%s", clean_rel);
    for (p = uri_buf; *p; p++)
        if (*p == L'\\') *p = L'/';

    hr = create_uri_from_string(uri_buf, &uri);
    if (SUCCEEDED(hr) && uri)
    {
        hr = IRandomAccessStreamReferenceStatics_CreateFromUri(stat, uri, out);
        IUriRuntimeClass_Release(uri);
    }
    IRandomAccessStreamReferenceStatics_Release(stat);
    return hr;
}

/* =====================================================================
 * Completed IAsyncOperation helpers (object or boolean result)
 * ===================================================================== */
static LONG model_async_id = 0;

struct async_obj_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *put_Completed)(void *, IUnknown *);
    HRESULT (WINAPI *get_Completed)(void *, IUnknown **);
    HRESULT (WINAPI *GetResults)(void *, IUnknown **);
};

typedef HRESULT (WINAPI *model_async_invoke_fn)(IUnknown *, void *, AsyncStatus);

struct model_async_obj
{
    const struct async_obj_vtbl *vtbl;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    IID iid_op;
    HRESULT error_code;
    AsyncStatus status;
    BOOL closed;
    BOOL handler_set;
    IUnknown *handler;
    IUnknown *result;
};

static HRESULT WINAPI ma_QI(void *iface, REFIID iid, void **out)
{
    struct model_async_obj *impl = iface;
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_op))
    {
        *out = impl;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        InterlockedIncrement(&impl->ref);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ma_AddRef(void *iface) { return InterlockedIncrement(&((struct model_async_obj *)iface)->ref); }
static ULONG WINAPI ma_Release(void *iface)
{
    struct model_async_obj *impl = iface;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IUnknown_Release(impl->handler);
        if (impl->result) IUnknown_Release(impl->result);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}
static HRESULT WINAPI ma_GetIids(void *iface, ULONG *c, IID **iids)
{
    struct model_async_obj *impl = iface;
    IID list[2] = { impl->iid_op, IID_IAsyncInfo };
    return appmodel_alloc_iids(list, 2, c, iids);
}
static HRESULT WINAPI ma_GetRCN(void *iface, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.IAsyncOperation`1", 36, n);
}
static HRESULT WINAPI ma_GetTL(void *iface, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ma_put_Completed(void *iface, IUnknown *handler)
{
    struct model_async_obj *impl = iface;
    AsyncStatus st;
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IUnknown_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler)
    {
        void **vtbl = *(void ***)handler;
        IUnknown_AddRef((IUnknown *)iface);
        IUnknown_AddRef(handler);
        ((model_async_invoke_fn)vtbl[3])(handler, iface, st);
        IUnknown_Release(handler);
        IUnknown_Release((IUnknown *)iface);
    }
    return S_OK;
}
static HRESULT WINAPI ma_get_Completed(void *iface, IUnknown **handler)
{
    struct model_async_obj *impl = iface;
    if (!handler) return E_INVALIDARG;
    *handler = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *handler = impl->handler;
    if (*handler) IUnknown_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI ma_GetResults(void *iface, IUnknown **results)
{
    struct model_async_obj *impl = iface;
    HRESULT hr;
    if (!results) return E_INVALIDARG;
    *results = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    if (FAILED(impl->error_code)) { hr = impl->error_code; ReleaseSRWLockShared(&impl->lock); return hr; }
    *results = impl->result;
    if (*results) IUnknown_AddRef(*results);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static const struct async_obj_vtbl ma_vtbl =
{
    ma_QI, ma_AddRef, ma_Release, ma_GetIids, ma_GetRCN, ma_GetTL,
    ma_put_Completed, ma_get_Completed, ma_GetResults,
};

static inline struct model_async_obj *ma_from_info(IAsyncInfo *i) { return CONTAINING_RECORD(i, struct model_async_obj, IAsyncInfo_iface); }
static HRESULT WINAPI mai_QI(IAsyncInfo *i, REFIID iid, void **out) { return ma_QI(ma_from_info(i), iid, out); }
static ULONG WINAPI mai_AddRef(IAsyncInfo *i) { return ma_AddRef(ma_from_info(i)); }
static ULONG WINAPI mai_Release(IAsyncInfo *i) { return ma_Release(ma_from_info(i)); }
static HRESULT WINAPI mai_GetIids(IAsyncInfo *i, ULONG *c, IID **id) { return ma_GetIids(ma_from_info(i), c, id); }
static HRESULT WINAPI mai_GetRCN(IAsyncInfo *i, HSTRING *n) { return ma_GetRCN(ma_from_info(i), n); }
static HRESULT WINAPI mai_GetTL(IAsyncInfo *i, TrustLevel *l) { return ma_GetTL(ma_from_info(i), l); }
static HRESULT WINAPI mai_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = ma_from_info(i)->id; return S_OK; }
static HRESULT WINAPI mai_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = ma_from_info(i)->status; return S_OK; }
static HRESULT WINAPI mai_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = ma_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI mai_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI mai_Close(IAsyncInfo *i)
{
    struct model_async_obj *impl = ma_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    if (impl->result) { IUnknown_Release(impl->result); impl->result = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static const IAsyncInfoVtbl mai_vtbl =
{
    mai_QI, mai_AddRef, mai_Release, mai_GetIids, mai_GetRCN, mai_GetTL,
    mai_get_Id, mai_get_Status, mai_get_ErrorCode, mai_Cancel, mai_Close,
};

HRESULT appmodel_async_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out)
{
    struct model_async_obj *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) { if (result) IUnknown_Release(result); return E_OUTOFMEMORY; }
    impl->vtbl = &ma_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &mai_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&model_async_id);
    impl->iid_op = *iid_op;
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    impl->result = SUCCEEDED(hr_res) ? result : NULL;
    if (FAILED(hr_res) && result) IUnknown_Release(result);
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = impl;
    return S_OK;
}

static HRESULT model_async_obj_create(REFIID iid_op, HRESULT hr_res, IUnknown *result, void **out)
{
    return appmodel_async_obj_create(iid_op, hr_res, result, out);
}

/* Completed IAsyncAction */
struct model_async_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_code;
    IAsyncActionCompletedHandler *handler;
    BOOL handler_set;
};

static inline struct model_async_action *maa_from_act(IAsyncAction *i)
{
    return CONTAINING_RECORD(i, struct model_async_action, IAsyncAction_iface);
}

static HRESULT WINAPI maa_QI(IAsyncAction *iface, REFIID iid, void **out)
{
    struct model_async_action *impl = maa_from_act(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncAction))
    {
        *out = &impl->IAsyncAction_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI maa_AddRef(IAsyncAction *i) { return InterlockedIncrement(&maa_from_act(i)->ref); }
static ULONG WINAPI maa_Release(IAsyncAction *i)
{
    struct model_async_action *impl = maa_from_act(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->handler) IAsyncActionCompletedHandler_Release(impl->handler);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI maa_GetIids(IAsyncAction *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAsyncAction, IID_IAsyncInfo };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI maa_GetRCN(IAsyncAction *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.IAsyncAction", 31, n);
}
static HRESULT WINAPI maa_GetTL(IAsyncAction *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI maa_put_Completed(IAsyncAction *i, IAsyncActionCompletedHandler *handler)
{
    struct model_async_action *impl = maa_from_act(i);
    AsyncStatus st;
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = handler;
    if (handler) IAsyncActionCompletedHandler_AddRef(handler);
    st = impl->status;
    ReleaseSRWLockExclusive(&impl->lock);
    if (handler) IAsyncActionCompletedHandler_Invoke(handler, i, st);
    return S_OK;
}

static HRESULT WINAPI maa_get_Completed(IAsyncAction *i, IAsyncActionCompletedHandler **handler)
{
    struct model_async_action *impl = maa_from_act(i);
    if (!handler) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *handler = impl->handler;
    if (*handler) IAsyncActionCompletedHandler_AddRef(*handler);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}

static HRESULT WINAPI maa_GetResults(IAsyncAction *i)
{
    struct model_async_action *impl = maa_from_act(i);
    HRESULT hr;
    AcquireSRWLockShared(&impl->lock);
    hr = impl->error_code;
    ReleaseSRWLockShared(&impl->lock);
    return hr;
}

static const IAsyncActionVtbl maa_vtbl =
{
    maa_QI, maa_AddRef, maa_Release, maa_GetIids, maa_GetRCN, maa_GetTL,
    maa_put_Completed, maa_get_Completed, maa_GetResults,
};

DEFINE_IINSPECTABLE_(maai, IAsyncInfo, struct model_async_action, maai_from_info, IAsyncInfo_iface, &impl->IAsyncAction_iface)
static HRESULT WINAPI maai_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = maai_from_info(i)->id; return S_OK; }
static HRESULT WINAPI maai_get_Status(IAsyncInfo *i, AsyncStatus *st) { if (!st) return E_INVALIDARG; *st = maai_from_info(i)->status; return S_OK; }
static HRESULT WINAPI maai_get_ErrorCode(IAsyncInfo *i, HRESULT *hr) { if (!hr) return E_INVALIDARG; *hr = maai_from_info(i)->error_code; return S_OK; }
static HRESULT WINAPI maai_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI maai_Close(IAsyncInfo *i)
{
    struct model_async_action *impl = maai_from_info(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->handler) { IAsyncActionCompletedHandler_Release(impl->handler); impl->handler = NULL; }
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}

static const IAsyncInfoVtbl maai_vtbl =
{
    maai_QueryInterface, maai_AddRef, maai_Release,
    maai_GetIids, maai_GetRuntimeClassName, maai_GetTrustLevel,
    maai_get_Id, maai_get_Status, maai_get_ErrorCode, maai_Cancel, maai_Close,
};

HRESULT appmodel_async_action_create(HRESULT hr_res, IAsyncAction **out)
{
    struct model_async_action *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncAction_iface.lpVtbl = &maa_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &maai_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&model_async_id);
    impl->error_code = hr_res;
    impl->status = SUCCEEDED(hr_res) ? Completed : Error;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncAction_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IAsyncAction_iface;
    return S_OK;
}

/* Completed IAsyncOperation<boolean> */
struct model_async_bool
{
    IAsyncOperation_boolean IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    UINT32 id;
    boolean value;
    BOOL closed;
    BOOL handler_set;
    IAsyncOperationCompletedHandler_boolean *handler;
};

static inline struct model_async_bool *mab_from_op(IAsyncOperation_boolean *i)
{
    return CONTAINING_RECORD(i, struct model_async_bool, IAsyncOperation_iface);
}

static HRESULT WINAPI mab_QI(IAsyncOperation_boolean *iface, REFIID iid, void **out)
{
    struct model_async_bool *impl = mab_from_op(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IAsyncOperation_boolean))
    {
        *out = &impl->IAsyncOperation_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IAsyncInfo))
    {
        *out = &impl->IAsyncInfo_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm)
        return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI mab_AddRef(IAsyncOperation_boolean *i) { return InterlockedIncrement(&mab_from_op(i)->ref); }
static ULONG WINAPI mab_Release(IAsyncOperation_boolean *i)
{
    struct model_async_bool *impl = mab_from_op(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        if (impl->handler) IAsyncOperationCompletedHandler_boolean_Release(impl->handler);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}
static HRESULT WINAPI mab_GetIids(IAsyncOperation_boolean *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IAsyncOperation_boolean, IID_IAsyncInfo };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI mab_GetRCN(IAsyncOperation_boolean *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.IAsyncOperation`1<Boolean>", 45, n);
}
static HRESULT WINAPI mab_GetTL(IAsyncOperation_boolean *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI mab_put_Completed(IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean *h)
{
    struct model_async_bool *impl = mab_from_op(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->closed) { ReleaseSRWLockExclusive(&impl->lock); return RO_E_CLOSED; }
    if (impl->handler_set) { ReleaseSRWLockExclusive(&impl->lock); return E_ILLEGAL_DELEGATE_ASSIGNMENT; }
    impl->handler_set = TRUE;
    impl->handler = h;
    if (h) IAsyncOperationCompletedHandler_boolean_AddRef(h);
    ReleaseSRWLockExclusive(&impl->lock);
    if (h)
    {
        IAsyncOperation_boolean_AddRef(i);
        IAsyncOperationCompletedHandler_boolean_AddRef(h);
        IAsyncOperationCompletedHandler_boolean_Invoke(h, i, Completed);
        IAsyncOperationCompletedHandler_boolean_Release(h);
        IAsyncOperation_boolean_Release(i);
    }
    return S_OK;
}
static HRESULT WINAPI mab_get_Completed(IAsyncOperation_boolean *i, IAsyncOperationCompletedHandler_boolean **h)
{
    struct model_async_bool *impl = mab_from_op(i);
    if (!h) return E_INVALIDARG;
    *h = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_boolean_AddRef(*h);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI mab_GetResults(IAsyncOperation_boolean *i, boolean *val)
{
    struct model_async_bool *impl = mab_from_op(i);
    if (!val) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    if (impl->closed) { ReleaseSRWLockShared(&impl->lock); return RO_E_CLOSED; }
    *val = impl->value;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static const IAsyncOperation_booleanVtbl mab_vtbl =
{
    mab_QI, mab_AddRef, mab_Release, mab_GetIids, mab_GetRCN, mab_GetTL,
    mab_put_Completed, mab_get_Completed, mab_GetResults,
};
DEFINE_IINSPECTABLE(mabi, IAsyncInfo, struct model_async_bool, IAsyncOperation_iface)
static HRESULT WINAPI mabi_get_Id(IAsyncInfo *i, UINT32 *id) { if (!id) return E_INVALIDARG; *id = impl_from_IAsyncInfo(i)->id; return S_OK; }
static HRESULT WINAPI mabi_get_Status(IAsyncInfo *i, AsyncStatus *s) { if (!s) return E_INVALIDARG; *s = Completed; return S_OK; }
static HRESULT WINAPI mabi_get_ErrorCode(IAsyncInfo *i, HRESULT *e) { if (!e) return E_INVALIDARG; *e = S_OK; return S_OK; }
static HRESULT WINAPI mabi_Cancel(IAsyncInfo *i) { return S_OK; }
static HRESULT WINAPI mabi_Close(IAsyncInfo *i)
{
    struct model_async_bool *impl = impl_from_IAsyncInfo(i);
    AcquireSRWLockExclusive(&impl->lock);
    impl->closed = TRUE;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static const IAsyncInfoVtbl mabi_vtbl =
{
    mabi_QueryInterface, mabi_AddRef, mabi_Release, mabi_GetIids, mabi_GetRuntimeClassName, mabi_GetTrustLevel,
    mabi_get_Id, mabi_get_Status, mabi_get_ErrorCode, mabi_Cancel, mabi_Close,
};

static HRESULT model_async_bool_create(boolean val, IAsyncOperation_boolean **out)
{
    struct model_async_bool *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &mab_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &mabi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    impl->id = (UINT32)InterlockedIncrement(&model_async_id);
    impl->value = val;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IAsyncOperation_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* =====================================================================
 * Generic IVectorView<T*> + IIterable<T*> + IIterator<T*>
 * ===================================================================== */
struct mvec_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *GetAt)(void *, UINT32, IUnknown **);
    HRESULT (WINAPI *get_Size)(void *, UINT32 *);
    HRESULT (WINAPI *IndexOf)(void *, IUnknown *, UINT32 *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, UINT32, IUnknown **, UINT32 *);
};
struct miter_able_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *First)(void *, void **);
};
struct miter_vtbl
{
    HRESULT (WINAPI *QueryInterface)(void *, REFIID, void **);
    ULONG   (WINAPI *AddRef)(void *);
    ULONG   (WINAPI *Release)(void *);
    HRESULT (WINAPI *GetIids)(void *, ULONG *, IID **);
    HRESULT (WINAPI *GetRuntimeClassName)(void *, HSTRING *);
    HRESULT (WINAPI *GetTrustLevel)(void *, TrustLevel *);
    HRESULT (WINAPI *get_Current)(void *, IUnknown **);
    HRESULT (WINAPI *get_HasCurrent)(void *, boolean *);
    HRESULT (WINAPI *MoveNext)(void *, boolean *);
    HRESULT (WINAPI *GetMany)(void *, UINT32, IUnknown **, UINT32 *);
};

struct model_vec
{
    const struct mvec_vtbl *vec_vtbl;
    const struct miter_able_vtbl *iter_vtbl;
    IUnknown *ftm;
    LONG ref;
    IID iid_vec, iid_iterable, iid_iterator;
    UINT32 count;
    IUnknown **items;
};

struct model_vec_iter
{
    const struct miter_vtbl *vtbl;
    IUnknown *ftm;
    LONG ref;
    struct model_vec *vec;
    UINT32 idx;
};

static HRESULT WINAPI mvi_QI(void *iface, REFIID iid, void **out)
{
    struct model_vec_iter *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->vec->iid_iterator))
    {
        *out = impl; InterlockedIncrement(&impl->ref); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mvi_AddRef(void *i) { return InterlockedIncrement(&((struct model_vec_iter *)i)->ref); }
static ULONG WINAPI mvi_Release(void *i)
{
    struct model_vec_iter *impl = i;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); impl->vec->vec_vtbl->Release(impl->vec); free(impl); InterlockedDecrement(&model_module_ref); }
    return ref;
}
static HRESULT WINAPI mvi_GetIids(void *i, ULONG *c, IID **id) { return appmodel_alloc_iids(&((struct model_vec_iter *)i)->vec->iid_iterator, 1, c, id); }
static HRESULT WINAPI mvi_GetRCN(void *i, HSTRING *n) { if (!n) return E_INVALIDARG; return WindowsCreateString(L"Windows.Foundation.Collections.IIterator`1", 42, n); }
static HRESULT WINAPI mvi_GetTL(void *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI mvi_Current(void *i, IUnknown **v)
{
    struct model_vec_iter *impl = i;
    if (!v) return E_INVALIDARG;
    *v = NULL;
    if (impl->idx >= impl->vec->count) return E_BOUNDS;
    *v = impl->vec->items[impl->idx];
    if (*v) IUnknown_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI mvi_HasCurrent(void *i, boolean *v) { if (!v) return E_INVALIDARG; *v = ((struct model_vec_iter *)i)->idx < ((struct model_vec_iter *)i)->vec->count; return S_OK; }
static HRESULT WINAPI mvi_MoveNext(void *i, boolean *v)
{
    struct model_vec_iter *impl = i;
    if (!v) return E_INVALIDARG;
    if (impl->idx < impl->vec->count) impl->idx++;
    *v = impl->idx < impl->vec->count;
    return S_OK;
}
static HRESULT WINAPI mvi_GetMany(void *i, UINT32 cap, IUnknown **arr, UINT32 *act)
{
    struct model_vec_iter *impl = i;
    UINT32 n = 0;
    if (!act || (cap && !arr)) return E_INVALIDARG;
    while (n < cap && impl->idx < impl->vec->count)
    {
        arr[n] = impl->vec->items[impl->idx++];
        if (arr[n]) IUnknown_AddRef(arr[n]);
        n++;
    }
    *act = n;
    return S_OK;
}
static const struct miter_vtbl mvi_vtbl =
{
    mvi_QI, mvi_AddRef, mvi_Release, mvi_GetIids, mvi_GetRCN, mvi_GetTL,
    mvi_Current, mvi_HasCurrent, mvi_MoveNext, mvi_GetMany,
};

static HRESULT WINAPI mv_QI(void *iface, REFIID iid, void **out)
{
    struct model_vec *impl = iface;
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &impl->iid_vec))
    {
        *out = &impl->vec_vtbl; InterlockedIncrement(&impl->ref); return S_OK;
    }
    if (IsEqualGUID(iid, &impl->iid_iterable))
    {
        *out = &impl->iter_vtbl; InterlockedIncrement(&impl->ref); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mv_AddRef(void *i) { return InterlockedIncrement(&((struct model_vec *)i)->ref); }
static ULONG WINAPI mv_Release(void *i)
{
    struct model_vec *impl = i;
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 k;
        if (impl->ftm) IUnknown_Release(impl->ftm);
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IUnknown_Release(impl->items[k]);
        free(impl->items);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}
static HRESULT WINAPI mv_GetIids(void *i, ULONG *c, IID **id)
{
    struct model_vec *impl = i;
    IID list[2] = { impl->iid_vec, impl->iid_iterable };
    return appmodel_alloc_iids(list, 2, c, id);
}
static HRESULT WINAPI mv_GetRCN(void *i, HSTRING *n) { if (!n) return E_INVALIDARG; return WindowsCreateString(L"Windows.Foundation.Collections.IVectorView`1", 44, n); }
static HRESULT WINAPI mv_GetTL(void *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI mv_GetAt(void *i, UINT32 idx, IUnknown **v)
{
    struct model_vec *impl = i;
    if (!v) return E_INVALIDARG;
    *v = NULL;
    if (idx >= impl->count) return E_BOUNDS;
    *v = impl->items[idx];
    if (*v) IUnknown_AddRef(*v);
    return S_OK;
}
static HRESULT WINAPI mv_Size(void *i, UINT32 *v) { if (!v) return E_INVALIDARG; *v = ((struct model_vec *)i)->count; return S_OK; }
static HRESULT WINAPI mv_IndexOf(void *i, IUnknown *el, UINT32 *idx, boolean *found)
{
    struct model_vec *impl = i;
    UINT32 k;
    if (!idx || !found) return E_INVALIDARG;
    for (k = 0; k < impl->count; k++) if (impl->items[k] == el) { *idx = k; *found = TRUE; return S_OK; }
    *idx = 0; *found = FALSE; return S_OK;
}
static HRESULT WINAPI mv_GetMany(void *i, UINT32 start, UINT32 cap, IUnknown **arr, UINT32 *act)
{
    struct model_vec *impl = i;
    UINT32 n = 0;
    if (!act || (cap && !arr)) return E_INVALIDARG;
    while (n < cap && start + n < impl->count) { arr[n] = impl->items[start + n]; if (arr[n]) IUnknown_AddRef(arr[n]); n++; }
    *act = n; return S_OK;
}
static const struct mvec_vtbl mv_vtbl =
{
    mv_QI, mv_AddRef, mv_Release, mv_GetIids, mv_GetRCN, mv_GetTL,
    mv_GetAt, mv_Size, mv_IndexOf, mv_GetMany,
};

static inline struct model_vec *mv_from_iter(void *i) { return CONTAINING_RECORD(i, struct model_vec, iter_vtbl); }
static HRESULT WINAPI mva_QI(void *i, REFIID iid, void **o) { return mv_QI(mv_from_iter(i), iid, o); }
static ULONG WINAPI mva_AddRef(void *i) { return mv_AddRef(mv_from_iter(i)); }
static ULONG WINAPI mva_Release(void *i) { return mv_Release(mv_from_iter(i)); }
static HRESULT WINAPI mva_GetIids(void *i, ULONG *c, IID **id) { return mv_GetIids(mv_from_iter(i), c, id); }
static HRESULT WINAPI mva_GetRCN(void *i, HSTRING *n) { return mv_GetRCN(mv_from_iter(i), n); }
static HRESULT WINAPI mva_GetTL(void *i, TrustLevel *l) { return mv_GetTL(mv_from_iter(i), l); }
static HRESULT WINAPI mva_First(void *i, void **out)
{
    struct model_vec *vec = mv_from_iter(i);
    struct model_vec_iter *it;
    if (!out) return E_INVALIDARG;
    if (!(it = calloc(1, sizeof(*it)))) return E_OUTOFMEMORY;
    it->vtbl = &mvi_vtbl;
    it->ref = 1;
    it->vec = vec;
    mv_AddRef(vec);
    CoCreateFreeThreadedMarshaler((IUnknown *)it, &it->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = it;
    return S_OK;
}
static const struct miter_able_vtbl mva_vtbl =
{
    mva_QI, mva_AddRef, mva_Release, mva_GetIids, mva_GetRCN, mva_GetTL, mva_First,
};

HRESULT appmodel_vec_create(REFIID iid_vec, REFIID iid_iterable, REFIID iid_iterator,
                            IUnknown **items, UINT32 count, void **out)
{
    struct model_vec *impl;
    if (!out) return E_INVALIDARG;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    impl->vec_vtbl = &mv_vtbl;
    impl->iter_vtbl = &mva_vtbl;
    impl->ref = 1;
    impl->iid_vec = *iid_vec;
    impl->iid_iterable = *iid_iterable;
    impl->iid_iterator = *iid_iterator;
    impl->count = count;
    if (count)
    {
        if (!(impl->items = malloc(count * sizeof(IUnknown *)))) { free(impl); return E_OUTOFMEMORY; }
        memcpy(impl->items, items, count * sizeof(IUnknown *));
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)impl, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = impl;
    return S_OK;
}

static HRESULT model_vec_create(REFIID iid_vec, REFIID iid_iterable, REFIID iid_iterator,
                                IUnknown **items, UINT32 count, void **out)
{
    return appmodel_vec_create(iid_vec, iid_iterable, iid_iterator, items, count, out);
}

/* =====================================================================
 * Local functional StorageFolder / StorageFile fallback (used only when
 * Windows.Storage.StorageFolder is not yet registered in windows.storage)
 * ===================================================================== */
static BOOL build_safe_child_path(const WCHAR *base, const WCHAR *rel, WCHAR *out, UINT32 cap)
{
    const WCHAR *p;
    size_t blen, rlen, i;

    if (!base || !base[0] || !rel || !rel[0]) return FALSE;
    if (rel[0] == L'\\' || rel[0] == L'/' || (rel[0] && rel[1] == L':')) return FALSE;

    for (p = rel; *p; p++)
    {
        if (*p == L'*' || *p == L'?' || *p == L'"' || *p == L'<' || *p == L'>' || *p == L'|' || *p == L':')
            return FALSE;
        if (*p == L'.' && p[1] == L'.' &&
            (p == rel || p[-1] == L'\\' || p[-1] == L'/') &&
            (!p[2] || p[2] == L'\\' || p[2] == L'/'))
            return FALSE;
    }

    blen = wcslen(base);
    while (blen > 3 && base[blen - 1] == L'\\') blen--;
    rlen = wcslen(rel);
    if (blen + 1 + rlen >= cap) return FALSE;

    memcpy(out, base, blen * sizeof(WCHAR));
    if (out[blen - 1] != L'\\') out[blen++] = L'\\';
    for (i = 0; i < rlen; i++)
        out[blen + i] = (rel[i] == L'/') ? L'\\' : rel[i];
    out[blen + rlen] = 0;
    return TRUE;
}

static void ensure_parent_dirs(const WCHAR *full_path)
{
    WCHAR tmp[MAX_PATH];
    WCHAR *p;
    lstrcpynW(tmp, full_path, ARRAY_SIZE(tmp));
    p = wcsrchr(tmp, L'\\');
    if (!p) return;
    *p = 0;
    for (p = tmp; *p; p++)
    {
        if (*p == L'\\' && p > tmp + 2)
        {
            *p = 0;
            CreateDirectoryW(tmp, NULL);
            *p = L'\\';
        }
    }
    CreateDirectoryW(tmp, NULL);
}

struct local_storage_file
{
    IStorageFile IStorageFile_iface;
    IStorageItem IStorageItem_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *path;
};

static inline struct local_storage_file *lsf_from_sf(IStorageFile *i) { return CONTAINING_RECORD(i, struct local_storage_file, IStorageFile_iface); }

static HRESULT WINAPI lsf_QI(IStorageFile *iface, REFIID iid, void **out)
{
    struct local_storage_file *impl = lsf_from_sf(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorageFile))
    {
        *out = &impl->IStorageFile_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorageItem))
    {
        *out = &impl->IStorageItem_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI lsf_AddRef(IStorageFile *i) { return InterlockedIncrement(&lsf_from_sf(i)->ref); }
static ULONG WINAPI lsf_Release(IStorageFile *i)
{
    struct local_storage_file *impl = lsf_from_sf(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl->path); free(impl); InterlockedDecrement(&model_module_ref); }
    return ref;
}
static HRESULT WINAPI lsf_GetIids(IStorageFile *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IStorageFile, IID_IStorageItem };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI lsf_GetRCN(IStorageFile *i, HSTRING *n) { if (!n) return E_INVALIDARG; return WindowsCreateString(L"Windows.Storage.StorageFile", 27, n); }
static HRESULT WINAPI lsf_GetTL(IStorageFile *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI lsf_FileType(IStorageFile *i, HSTRING *v)
{
    const WCHAR *dot = wcsrchr(lsf_from_sf(i)->path, L'.');
    if (!v) return E_INVALIDARG;
    return dot ? WindowsCreateString(dot, (UINT32)wcslen(dot), v) : WindowsCreateString(L"", 0, v);
}
static HRESULT WINAPI lsf_ContentType(IStorageFile *i, HSTRING *v) { if (!v) return E_INVALIDARG; return WindowsCreateString(L"application/octet-stream", 24, v); }
static HRESULT WINAPI lsf_Open(IStorageFile *i, FileAccessMode m, IAsyncOperation_IRandomAccessStream **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_OpenTW(IStorageFile *i, IAsyncOperation_StorageStreamTransaction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_C1(IStorageFile *i, IStorageFolder *f, IAsyncOperation_StorageFile **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_C2(IStorageFile *i, IStorageFolder *f, HSTRING n, IAsyncOperation_StorageFile **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_C3(IStorageFile *i, IStorageFolder *f, HSTRING n, NameCollisionOption op, IAsyncOperation_StorageFile **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_CR(IStorageFile *i, IStorageFile *f, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_M1(IStorageFile *i, IStorageFolder *f, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_M2(IStorageFile *i, IStorageFolder *f, HSTRING n, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_M3(IStorageFile *i, IStorageFolder *f, HSTRING n, NameCollisionOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsf_MR(IStorageFile *i, IStorageFile *f, IAsyncAction **o) { return E_NOTIMPL; }
static const IStorageFileVtbl lsf_vtbl =
{
    lsf_QI, lsf_AddRef, lsf_Release, lsf_GetIids, lsf_GetRCN, lsf_GetTL,
    lsf_FileType, lsf_ContentType, lsf_Open, lsf_OpenTW,
    lsf_C1, lsf_C2, lsf_C3, lsf_CR, lsf_M1, lsf_M2, lsf_M3, lsf_MR,
};

DEFINE_IINSPECTABLE(lsfi, IStorageItem, struct local_storage_file, IStorageFile_iface)
static HRESULT WINAPI lsfi_R1(IStorageItem *i, HSTRING n, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsfi_R2(IStorageItem *i, HSTRING n, NameCollisionOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsfi_D1(IStorageItem *i, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsfi_D2(IStorageItem *i, StorageDeleteOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsfi_BP(IStorageItem *i, IAsyncOperation_BasicProperties **o) { return E_NOTIMPL; }
static HRESULT WINAPI lsfi_Name(IStorageItem *i, HSTRING *v)
{
    const WCHAR *p = impl_from_IStorageItem(i)->path;
    const WCHAR *s = wcsrchr(p, L'\\');
    if (!v) return E_INVALIDARG;
    s = s ? s + 1 : p;
    return WindowsCreateString(s, (UINT32)wcslen(s), v);
}
static HRESULT WINAPI lsfi_Path(IStorageItem *i, HSTRING *v)
{
    const WCHAR *p = impl_from_IStorageItem(i)->path;
    if (!v) return E_INVALIDARG;
    return WindowsCreateString(p, (UINT32)wcslen(p), v);
}
static HRESULT WINAPI lsfi_Attr(IStorageItem *i, FileAttributes *v)
{
    DWORD a = GetFileAttributesW(impl_from_IStorageItem(i)->path);
    if (!v) return E_INVALIDARG;
    if (a == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32(GetLastError());
    *v = (FileAttributes)(a & (FileAttributes_ReadOnly | FileAttributes_Directory |
                               FileAttributes_Archive | FileAttributes_Temporary |
                               FileAttributes_LocallyIncomplete));
    return S_OK;
}
static HRESULT WINAPI lsfi_Date(IStorageItem *i, DateTime *v)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!v) return E_INVALIDARG;
    if (!GetFileAttributesExW(impl_from_IStorageItem(i)->path, GetFileExInfoStandard, &d))
        return HRESULT_FROM_WIN32(GetLastError());
    v->UniversalTime = ((INT64)d.ftCreationTime.dwHighDateTime << 32) | d.ftCreationTime.dwLowDateTime;
    return S_OK;
}
static HRESULT WINAPI lsfi_IsOfType(IStorageItem *i, StorageItemTypes t, boolean *v)
{
    if (!v) return E_INVALIDARG;
    *v = (t & StorageItemTypes_File) != 0;
    return S_OK;
}
static const IStorageItemVtbl lsfi_vtbl =
{
    lsfi_QueryInterface, lsfi_AddRef, lsfi_Release, lsfi_GetIids, lsfi_GetRuntimeClassName, lsfi_GetTrustLevel,
    lsfi_R1, lsfi_R2, lsfi_D1, lsfi_D2, lsfi_BP, lsfi_Name, lsfi_Path, lsfi_Attr, lsfi_Date, lsfi_IsOfType,
};

static HRESULT local_storage_file_create(const WCHAR *path, IStorageFile **out)
{
    struct local_storage_file *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IStorageFile_iface.lpVtbl = &lsf_vtbl;
    impl->IStorageItem_iface.lpVtbl = &lsfi_vtbl;
    impl->ref = 1;
    if (!(impl->path = wcsdup(path))) { free(impl); return E_OUTOFMEMORY; }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorageFile_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IStorageFile_iface;
    return S_OK;
}

struct local_storage_folder
{
    IStorageFolder IStorageFolder_iface;
    IStorageItem IStorageItem_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *path;
};

static HRESULT local_storage_folder_create(const WCHAR *path, IStorageFolder **out);

static inline struct local_storage_folder *impl_from_IStorageFolder(IStorageFolder *iface)
{
    return CONTAINING_RECORD(iface, struct local_storage_folder, IStorageFolder_iface);
}

static HRESULT WINAPI storage_folder_QueryInterface(IStorageFolder *iface, REFIID iid, void **out)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);

    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IStorageFolder))
    {
        *out = &impl->IStorageFolder_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IStorageItem))
    {
        *out = &impl->IStorageItem_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL; return E_NOINTERFACE;
}

static ULONG WINAPI storage_folder_AddRef(IStorageFolder *iface)
{
    return InterlockedIncrement(&impl_from_IStorageFolder(iface)->ref);
}

static ULONG WINAPI storage_folder_Release(IStorageFolder *iface)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->path);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI storage_folder_GetIids(IStorageFolder *iface, ULONG *c, IID **id)
{
    const IID list[] = { IID_IStorageFolder, IID_IStorageItem };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI storage_folder_GetRuntimeClassName(IStorageFolder *iface, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Storage.StorageFolder", 29, n);
}
static HRESULT WINAPI storage_folder_GetTrustLevel(IStorageFolder *iface, TrustLevel *l)
{
    if (!l) return E_INVALIDARG;
    *l = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI storage_folder_CreateFileAsync(IStorageFolder *iface, HSTRING name,
                                                     CreationCollisionOption options,
                                                     IAsyncOperation_StorageFile **operation)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);
    WCHAR full[MAX_PATH];
    DWORD disp;
    HANDLE hf;
    IStorageFile *sf = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!name || WindowsIsStringEmpty(name) ||
        !build_safe_child_path(impl->path, WindowsGetStringRawBuffer(name, NULL), full, ARRAY_SIZE(full)))
        return E_INVALIDARG;

    ensure_parent_dirs(full);
    switch (options)
    {
    case CreationCollisionOption_ReplaceExisting: disp = CREATE_ALWAYS; break;
    case CreationCollisionOption_OpenIfExists:    disp = OPEN_ALWAYS; break;
    case CreationCollisionOption_FailIfExists:    disp = CREATE_NEW; break;
    case CreationCollisionOption_GenerateUniqueName: disp = CREATE_NEW; break;
    default: return E_INVALIDARG;
    }

    hf = CreateFileW(full, GENERIC_WRITE, FILE_SHARE_READ, NULL, disp, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_EXISTS) err = ERROR_ALREADY_EXISTS;
        return model_async_obj_create(&IID_IAsyncOperation_StorageFile,
                                      HRESULT_FROM_WIN32(err), NULL, (void **)operation);
    }
    CloseHandle(hf);
    hr = local_storage_file_create(full, &sf);
    return model_async_obj_create(&IID_IAsyncOperation_StorageFile, hr, (IUnknown *)sf, (void **)operation);
}

static HRESULT WINAPI storage_folder_CreateFileAsyncDefault(IStorageFolder *iface, HSTRING name,
                                                            IAsyncOperation_StorageFile **operation)
{
    return storage_folder_CreateFileAsync(iface, name, CreationCollisionOption_FailIfExists, operation);
}

static HRESULT WINAPI storage_folder_CreateFolderAsync(IStorageFolder *iface, HSTRING name,
                                                       CreationCollisionOption options,
                                                       IAsyncOperation_StorageFolder **operation)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);
    WCHAR full[MAX_PATH];
    IStorageFolder *sub = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!name || WindowsIsStringEmpty(name) ||
        !build_safe_child_path(impl->path, WindowsGetStringRawBuffer(name, NULL), full, ARRAY_SIZE(full)))
        return E_INVALIDARG;

    ensure_parent_dirs(full);
    if (!CreateDirectoryW(full, NULL))
    {
        DWORD err = GetLastError();
        if (!(err == ERROR_ALREADY_EXISTS && options == CreationCollisionOption_OpenIfExists))
            return model_async_obj_create(&IID_IAsyncOperation_StorageFolder,
                                          HRESULT_FROM_WIN32(err), NULL, (void **)operation);
    }
    hr = local_storage_folder_create(full, &sub);
    return model_async_obj_create(&IID_IAsyncOperation_StorageFolder, hr, (IUnknown *)sub, (void **)operation);
}

static HRESULT WINAPI storage_folder_CreateFolderAsyncDefault(IStorageFolder *iface, HSTRING name,
                                                              IAsyncOperation_StorageFolder **operation)
{
    return storage_folder_CreateFolderAsync(iface, name, CreationCollisionOption_FailIfExists, operation);
}

static HRESULT WINAPI storage_folder_GetFileAsync(IStorageFolder *iface, HSTRING name,
                                                  IAsyncOperation_StorageFile **operation)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);
    WCHAR full[MAX_PATH];
    DWORD attr;
    IStorageFile *sf = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!name || WindowsIsStringEmpty(name) ||
        !build_safe_child_path(impl->path, WindowsGetStringRawBuffer(name, NULL), full, ARRAY_SIZE(full)))
        return E_INVALIDARG;

    attr = GetFileAttributesW(full);
    if (attr == INVALID_FILE_ATTRIBUTES)
        return model_async_obj_create(&IID_IAsyncOperation_StorageFile,
                                      HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), NULL, (void **)operation);
    if (attr & FILE_ATTRIBUTE_DIRECTORY)
        return model_async_obj_create(&IID_IAsyncOperation_StorageFile,
                                      E_INVALIDARG, NULL, (void **)operation);

    hr = local_storage_file_create(full, &sf);
    return model_async_obj_create(&IID_IAsyncOperation_StorageFile, hr, (IUnknown *)sf, (void **)operation);
}

static HRESULT WINAPI storage_folder_GetFolderAsync(IStorageFolder *iface, HSTRING name,
                                                    IAsyncOperation_StorageFolder **operation)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);
    WCHAR full[MAX_PATH];
    DWORD attr;
    IStorageFolder *sub = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!name || WindowsIsStringEmpty(name) ||
        !build_safe_child_path(impl->path, WindowsGetStringRawBuffer(name, NULL), full, ARRAY_SIZE(full)))
        return E_INVALIDARG;

    attr = GetFileAttributesW(full);
    if (attr == INVALID_FILE_ATTRIBUTES)
        return model_async_obj_create(&IID_IAsyncOperation_StorageFolder,
                                      HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), NULL, (void **)operation);
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY))
        return model_async_obj_create(&IID_IAsyncOperation_StorageFolder,
                                      E_INVALIDARG, NULL, (void **)operation);

    hr = local_storage_folder_create(full, &sub);
    return model_async_obj_create(&IID_IAsyncOperation_StorageFolder, hr, (IUnknown *)sub, (void **)operation);
}

static HRESULT WINAPI storage_folder_GetItemAsync(IStorageFolder *iface, HSTRING name,
                                                  IAsyncOperation_IStorageItem **operation)
{
    struct local_storage_folder *impl = impl_from_IStorageFolder(iface);
    WCHAR full[MAX_PATH];
    DWORD attr;
    IStorageItem *si = NULL;
    HRESULT hr;

    if (!operation) return E_INVALIDARG;
    *operation = NULL;
    if (!name || WindowsIsStringEmpty(name) ||
        !build_safe_child_path(impl->path, WindowsGetStringRawBuffer(name, NULL), full, ARRAY_SIZE(full)))
        return E_INVALIDARG;

    attr = GetFileAttributesW(full);
    if (attr == INVALID_FILE_ATTRIBUTES)
        return model_async_obj_create(&IID_IAsyncOperation_IStorageItem,
                                      HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), NULL, (void **)operation);
    if (attr & FILE_ATTRIBUTE_DIRECTORY)
    {
        IStorageFolder *sub = NULL;
        hr = local_storage_folder_create(full, &sub);
        if (SUCCEEDED(hr)) { IStorageFolder_QueryInterface(sub, &IID_IStorageItem, (void **)&si); IStorageFolder_Release(sub); }
    }
    else
    {
        IStorageFile *sf = NULL;
        hr = local_storage_file_create(full, &sf);
        if (SUCCEEDED(hr)) { IStorageFile_QueryInterface(sf, &IID_IStorageItem, (void **)&si); IStorageFile_Release(sf); }
    }
    return model_async_obj_create(&IID_IAsyncOperation_IStorageItem, hr, (IUnknown *)si, (void **)operation);
}

static HRESULT WINAPI storage_folder_GetFilesAsync(IStorageFolder *iface,
                                                   IAsyncOperation_IVectorView_StorageFile **operation)
{
    void *vec = NULL;
    HRESULT hr;
    if (!operation) return E_INVALIDARG;
    hr = model_vec_create(&IID_IVectorView_StorageFile, &IID_IUnknown, &IID_IUnknown, NULL, 0, &vec);
    return model_async_obj_create(&IID_IAsyncOperation_IVectorView_StorageFile, hr, (IUnknown *)vec, (void **)operation);
}
static HRESULT WINAPI storage_folder_GetFoldersAsync(IStorageFolder *iface,
                                                     IAsyncOperation_IVectorView_StorageFolder **operation)
{
    void *vec = NULL;
    HRESULT hr;
    if (!operation) return E_INVALIDARG;
    hr = model_vec_create(&IID_IVectorView_StorageFolder, &IID_IUnknown, &IID_IUnknown, NULL, 0, &vec);
    return model_async_obj_create(&IID_IAsyncOperation_IVectorView_StorageFolder, hr, (IUnknown *)vec, (void **)operation);
}
static HRESULT WINAPI storage_folder_GetItemsAsync(IStorageFolder *iface,
                                                   IAsyncOperation_IVectorView_IStorageItem **operation)
{
    void *vec = NULL;
    HRESULT hr;
    if (!operation) return E_INVALIDARG;
    hr = model_vec_create(&IID_IVectorView_IStorageItem, &IID_IIterable_IStorageItem, &IID_IIterator_IStorageItem, NULL, 0, &vec);
    return model_async_obj_create(&IID_IAsyncOperation_IVectorView_IStorageItem, hr, (IUnknown *)vec, (void **)operation);
}

static const struct IStorageFolderVtbl storage_folder_vtbl =
{
    storage_folder_QueryInterface, storage_folder_AddRef, storage_folder_Release,
    storage_folder_GetIids, storage_folder_GetRuntimeClassName, storage_folder_GetTrustLevel,
    storage_folder_CreateFileAsyncDefault, storage_folder_CreateFileAsync,
    storage_folder_CreateFolderAsyncDefault, storage_folder_CreateFolderAsync,
    storage_folder_GetFileAsync, storage_folder_GetFolderAsync, storage_folder_GetItemAsync,
    storage_folder_GetFilesAsync, storage_folder_GetFoldersAsync, storage_folder_GetItemsAsync,
};

DEFINE_IINSPECTABLE_(storage_item, IStorageItem, struct local_storage_folder,
                     impl_folder_from_IStorageItem, IStorageItem_iface, &impl->IStorageFolder_iface)

static HRESULT WINAPI storage_item_R1(IStorageItem *i, HSTRING n, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI storage_item_R2(IStorageItem *i, HSTRING n, NameCollisionOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI storage_item_D1(IStorageItem *i, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI storage_item_D2(IStorageItem *i, StorageDeleteOption op, IAsyncAction **o) { return E_NOTIMPL; }
static HRESULT WINAPI storage_item_BP(IStorageItem *i, IAsyncOperation_BasicProperties **o) { return E_NOTIMPL; }
static HRESULT WINAPI storage_item_get_Name(IStorageItem *iface, HSTRING *value)
{
    const WCHAR *p = impl_folder_from_IStorageItem(iface)->path;
    const WCHAR *s;
    if (!value) return E_INVALIDARG;
    if (wcslen(p) == 3 && p[1] == L':' && p[2] == L'\\')
        return WindowsCreateString(p, 3, value);
    s = wcsrchr(p, L'\\');
    s = s ? s + 1 : p;
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}
static HRESULT WINAPI storage_item_get_Path(IStorageItem *iface, HSTRING *value)
{
    const WCHAR *p = impl_folder_from_IStorageItem(iface)->path;
    if (!value) return E_INVALIDARG;
    return WindowsCreateString(p, (UINT32)wcslen(p), value);
}
static HRESULT WINAPI storage_item_get_Attributes(IStorageItem *iface, FileAttributes *value)
{
    DWORD a = GetFileAttributesW(impl_folder_from_IStorageItem(iface)->path);
    if (!value) return E_INVALIDARG;
    if (a == INVALID_FILE_ATTRIBUTES) return HRESULT_FROM_WIN32(GetLastError());
    *value = (FileAttributes)(a & (FileAttributes_ReadOnly | FileAttributes_Directory |
                                   FileAttributes_Archive | FileAttributes_Temporary |
                                   FileAttributes_LocallyIncomplete));
    return S_OK;
}
static HRESULT WINAPI storage_item_get_DateCreated(IStorageItem *iface, DateTime *value)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!value) return E_INVALIDARG;
    if (!GetFileAttributesExW(impl_folder_from_IStorageItem(iface)->path, GetFileExInfoStandard, &d))
        return HRESULT_FROM_WIN32(GetLastError());
    value->UniversalTime = ((INT64)d.ftCreationTime.dwHighDateTime << 32) | d.ftCreationTime.dwLowDateTime;
    return S_OK;
}
static HRESULT WINAPI storage_item_IsOfType(IStorageItem *iface, StorageItemTypes type, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = (type & StorageItemTypes_Folder) != 0;
    return S_OK;
}

static const struct IStorageItemVtbl storage_item_vtbl =
{
    storage_item_QueryInterface, storage_item_AddRef, storage_item_Release,
    storage_item_GetIids, storage_item_GetRuntimeClassName, storage_item_GetTrustLevel,
    storage_item_R1, storage_item_R2, storage_item_D1, storage_item_D2, storage_item_BP,
    storage_item_get_Name, storage_item_get_Path, storage_item_get_Attributes,
    storage_item_get_DateCreated, storage_item_IsOfType,
};

static HRESULT local_storage_folder_create(const WCHAR *path, IStorageFolder **out)
{
    struct local_storage_folder *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IStorageFolder_iface.lpVtbl = &storage_folder_vtbl;
    impl->IStorageItem_iface.lpVtbl = &storage_item_vtbl;
    impl->ref = 1;
    if (!(impl->path = wcsdup(path ? path : L""))) { free(impl); return E_OUTOFMEMORY; }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IStorageFolder_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IStorageFolder_iface;
    return S_OK;
}

HRESULT appmodel_create_storage_folder_for_path(const WCHAR *path, IStorageFolder **out)
{
    HSTRING cls = NULL, hpath = NULL;
    IActivationFactory *af = NULL;
    local_IStorageFolderStatics *sfs = NULL;
    IAsyncOperation_StorageFolder *op = NULL;
    HRESULT hr;

    *out = NULL;
    if (!path || !path[0]) return HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);

    /* Prefer canonical Windows.Storage.StorageFolder activation when registered */
    hr = WindowsCreateString(L"Windows.Storage.StorageFolder", 29, &cls);
    if (SUCCEEDED(hr))
    {
        hr = RoGetActivationFactory(cls, &IID_IActivationFactory, (void **)&af);
        WindowsDeleteString(cls);
    }
    if (SUCCEEDED(hr) && af)
    {
        hr = IActivationFactory_QueryInterface(af, &local_IID_IStorageFolderStatics, (void **)&sfs);
        IActivationFactory_Release(af);
        if (SUCCEEDED(hr) && sfs)
        {
            hr = WindowsCreateString(path, (UINT32)wcslen(path), &hpath);
            if (SUCCEEDED(hr))
            {
                hr = sfs->lpVtbl->GetFolderFromPathAsync(sfs, hpath, &op);
                WindowsDeleteString(hpath);
            }
            sfs->lpVtbl->Release(sfs);
            if (SUCCEEDED(hr) && op)
            {
                IAsyncInfo *ai = NULL;
                if (SUCCEEDED(IAsyncOperation_StorageFolder_QueryInterface(op, &IID_IAsyncInfo, (void **)&ai)))
                {
                    AsyncStatus st = Started;
                    DWORD tries = 0;
                    while (SUCCEEDED(IAsyncInfo_get_Status(ai, &st)) && st == Started && tries++ < 500)
                        Sleep(1);
                    IAsyncInfo_Release(ai);
                }
                hr = IAsyncOperation_StorageFolder_GetResults(op, out);
                IAsyncOperation_StorageFolder_Release(op);
                if (SUCCEEDED(hr) && *out) return S_OK;
            }
        }
    }

    return local_storage_folder_create(path, out);
}

/* =====================================================================
 * PackageId (IPackageId + IPackageIdWithMetadata)
 * ===================================================================== */
struct package_id
{
    IPackageId IPackageId_iface;
    IPackageIdWithMetadata IPackageIdWithMetadata_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *name;
    WCHAR *publisher;
    WCHAR *publisher_id;
    WCHAR *resource_id;
    WCHAR *full_name;
    WCHAR *family_name;
    PackageVersion version;
    ProcessorArchitecture arch;
};

static inline struct package_id *impl_from_IPackageId(IPackageId *iface)
{
    return CONTAINING_RECORD(iface, struct package_id, IPackageId_iface);
}

static HRESULT WINAPI pkgid_QI(IPackageId *iface, REFIID iid, void **out)
{
    struct package_id *impl = impl_from_IPackageId(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageId))
    {
        *out = &impl->IPackageId_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackageIdWithMetadata))
    {
        *out = &impl->IPackageIdWithMetadata_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pkgid_AddRef(IPackageId *i) { return InterlockedIncrement(&impl_from_IPackageId(i)->ref); }
static ULONG WINAPI pkgid_Release(IPackageId *i)
{
    struct package_id *impl = impl_from_IPackageId(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl->name); free(impl->publisher); free(impl->publisher_id);
        free(impl->resource_id); free(impl->full_name); free(impl->family_name);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}
static HRESULT WINAPI pkgid_GetIids(IPackageId *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageId, IID_IPackageIdWithMetadata };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI pkgid_GetRCN(IPackageId *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageId,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageId), n);
}
static HRESULT WINAPI pkgid_GetTL(IPackageId *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT dup_hstr_field(const WCHAR *s, HSTRING *value)
{
    if (!value) return E_INVALIDARG;
    if (!s) s = L"";
    return WindowsCreateString(s, (UINT32)wcslen(s), value);
}

static HRESULT WINAPI pkgid_get_Name(IPackageId *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackageId(i)->name, v); }
static HRESULT WINAPI pkgid_get_Version(IPackageId *i, PackageVersion *v) { if (!v) return E_INVALIDARG; *v = impl_from_IPackageId(i)->version; return S_OK; }
static HRESULT WINAPI pkgid_get_Architecture(IPackageId *i, ProcessorArchitecture *v) { if (!v) return E_INVALIDARG; *v = impl_from_IPackageId(i)->arch; return S_OK; }
static HRESULT WINAPI pkgid_get_ResourceId(IPackageId *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackageId(i)->resource_id, v); }
static HRESULT WINAPI pkgid_get_Publisher(IPackageId *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackageId(i)->publisher, v); }
static HRESULT WINAPI pkgid_get_PublisherId(IPackageId *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackageId(i)->publisher_id, v); }
static HRESULT WINAPI pkgid_get_FullName(IPackageId *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackageId(i)->full_name, v); }
static HRESULT WINAPI pkgid_get_FamilyName(IPackageId *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackageId(i)->family_name, v); }

static const IPackageIdVtbl pkgid_vtbl =
{
    pkgid_QI, pkgid_AddRef, pkgid_Release, pkgid_GetIids, pkgid_GetRCN, pkgid_GetTL,
    pkgid_get_Name, pkgid_get_Version, pkgid_get_Architecture, pkgid_get_ResourceId,
    pkgid_get_Publisher, pkgid_get_PublisherId, pkgid_get_FullName, pkgid_get_FamilyName,
};

DEFINE_IINSPECTABLE(pkgid_meta, IPackageIdWithMetadata, struct package_id, IPackageId_iface)
static HRESULT WINAPI pkgid_meta_get_ProductId(IPackageIdWithMetadata *i, HSTRING *v) { return dup_hstr_field(L"", v); }
static HRESULT WINAPI pkgid_meta_get_Author(IPackageIdWithMetadata *i, HSTRING *v) { return dup_hstr_field(L"", v); }
static const IPackageIdWithMetadataVtbl pkgid_meta_vtbl =
{
    pkgid_meta_QueryInterface, pkgid_meta_AddRef, pkgid_meta_Release,
    pkgid_meta_GetIids, pkgid_meta_GetRuntimeClassName, pkgid_meta_GetTrustLevel,
    pkgid_meta_get_ProductId, pkgid_meta_get_Author,
};

static HRESULT package_id_create(const struct appmodel_package_data *d, IPackageId **out)
{
    struct package_id *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageId_iface.lpVtbl = &pkgid_vtbl;
    impl->IPackageIdWithMetadata_iface.lpVtbl = &pkgid_meta_vtbl;
    impl->ref = 1;
    impl->version = d->version;
    impl->arch = d->arch;
    impl->name = wcsdup(d->name ? d->name : L"");
    impl->publisher = wcsdup(d->publisher ? d->publisher : L"");
    impl->publisher_id = wcsdup(d->publisher_id ? d->publisher_id : L"");
    impl->resource_id = wcsdup(d->resource_id ? d->resource_id : L"");
    impl->full_name = wcsdup(d->full_name ? d->full_name : L"");
    impl->family_name = wcsdup(d->family_name ? d->family_name : L"");
    if (!impl->name || !impl->publisher || !impl->publisher_id || !impl->resource_id ||
        !impl->full_name || !impl->family_name)
    {
        free(impl->name); free(impl->publisher); free(impl->publisher_id);
        free(impl->resource_id); free(impl->full_name); free(impl->family_name);
        free(impl);
        return E_OUTOFMEMORY;
    }
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageId_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageId_iface;
    return S_OK;
}

/* =====================================================================
 * PackageStatus (IPackageStatus + IPackageStatus2)
 * ===================================================================== */
struct package_status
{
    IPackageStatus IPackageStatus_iface;
    IPackageStatus2 IPackageStatus2_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct package_status *impl_from_IPackageStatus(IPackageStatus *i)
{
    return CONTAINING_RECORD(i, struct package_status, IPackageStatus_iface);
}

static HRESULT WINAPI pkgst_QI(IPackageStatus *iface, REFIID iid, void **out)
{
    struct package_status *impl = impl_from_IPackageStatus(iface);
    if (!out) return E_POINTER;
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageStatus))
    {
        *out = &impl->IPackageStatus_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackageStatus2))
    {
        *out = &impl->IPackageStatus2_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pkgst_AddRef(IPackageStatus *i) { return InterlockedIncrement(&impl_from_IPackageStatus(i)->ref); }
static ULONG WINAPI pkgst_Release(IPackageStatus *i)
{
    struct package_status *impl = impl_from_IPackageStatus(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref) { if (impl->ftm) IUnknown_Release(impl->ftm); free(impl); InterlockedDecrement(&model_module_ref); }
    return ref;
}
static HRESULT WINAPI pkgst_GetIids(IPackageStatus *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageStatus, IID_IPackageStatus2 };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI pkgst_GetRCN(IPackageStatus *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageStatus,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageStatus), n);
}
static HRESULT WINAPI pkgst_GetTL(IPackageStatus *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI pkgst_VerifyIsOK(IPackageStatus *i, boolean *v) { if (!v) return E_INVALIDARG; *v = TRUE; return S_OK; }
static HRESULT WINAPI pkgst_False(IPackageStatus *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }

static const IPackageStatusVtbl pkgst_vtbl =
{
    pkgst_QI, pkgst_AddRef, pkgst_Release, pkgst_GetIids, pkgst_GetRCN, pkgst_GetTL,
    pkgst_VerifyIsOK, pkgst_False, pkgst_False, pkgst_False, pkgst_False, pkgst_False,
    pkgst_False, pkgst_False, pkgst_False, pkgst_False, pkgst_False, pkgst_False,
};

DEFINE_IINSPECTABLE(pkgst2, IPackageStatus2, struct package_status, IPackageStatus_iface)
static HRESULT WINAPI pkgst2_IsPartiallyStaged(IPackageStatus2 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static const IPackageStatus2Vtbl pkgst2_vtbl =
{
    pkgst2_QueryInterface, pkgst2_AddRef, pkgst2_Release,
    pkgst2_GetIids, pkgst2_GetRuntimeClassName, pkgst2_GetTrustLevel,
    pkgst2_IsPartiallyStaged,
};

static HRESULT package_status_create(IPackageStatus **out)
{
    struct package_status *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageStatus_iface.lpVtbl = &pkgst_vtbl;
    impl->IPackageStatus2_iface.lpVtbl = &pkgst2_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageStatus_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageStatus_iface;
    return S_OK;
}

/* =====================================================================
 * Package (IPackage through IPackage9)
 * ===================================================================== */
struct package
{
    IPackage IPackage_iface;
    IPackage2 IPackage2_iface;
    IPackage3 IPackage3_iface;
    IPackage4 IPackage4_iface;
    IPackage5 IPackage5_iface;
    IPackage6 IPackage6_iface;
    IPackage7 IPackage7_iface;
    IPackage8 IPackage8_iface;
    IPackage9 IPackage9_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    struct appmodel_weak_ref *weak_ref;
    IUnknown *ftm;
    LONG ref;
    struct appmodel_package_data data;
};

static inline struct package *impl_from_IPackage(IPackage *iface)
{
    return CONTAINING_RECORD(iface, struct package, IPackage_iface);
}

static HRESULT WINAPI package_QueryInterface(IPackage *iface, REFIID iid, void **out)
{
    struct package *impl = impl_from_IPackage(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackage))
    {
        *out = &impl->IPackage_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackage2)) { *out = &impl->IPackage2_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage3)) { *out = &impl->IPackage3_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage4)) { *out = &impl->IPackage4_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage5)) { *out = &impl->IPackage5_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage6)) { *out = &impl->IPackage6_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage7)) { *out = &impl->IPackage7_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage8)) { *out = &impl->IPackage8_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IPackage9)) { *out = &impl->IPackage9_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IWeakReferenceSource)) { *out = &impl->IWeakReferenceSource_iface; IInspectable_AddRef(*out); return S_OK; }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI package_AddRef(IPackage *iface)
{
    return InterlockedIncrement(&impl_from_IPackage(iface)->ref);
}

static ULONG WINAPI package_Release(IPackage *iface)
{
    struct package *impl = impl_from_IPackage(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    if (!ref)
    {
        appmodel_weak_ref_invalidate(&impl->weak_ref);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        appmodel_package_data_free(&impl->data);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}

static HRESULT WINAPI package_GetIids(IPackage *iface, ULONG *iid_count, IID **iids)
{
    const IID list[] =
    {
        IID_IPackage, IID_IPackage2, IID_IPackage3, IID_IPackage4,
        IID_IPackage5, IID_IPackage6, IID_IPackage7, IID_IPackage8, IID_IPackage9,
    };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), iid_count, iids);
}

static HRESULT WINAPI package_GetRuntimeClassName(IPackage *iface, HSTRING *class_name)
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_Package,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_Package),
                               class_name);
}

static HRESULT WINAPI package_GetTrustLevel(IPackage *iface, TrustLevel *trust_level)
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI package_get_Id(IPackage *iface, IPackageId **value)
{
    struct package *impl = impl_from_IPackage(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return package_id_create(&impl->data, value);
}

static HRESULT WINAPI package_get_InstalledLocation(IPackage *iface, IStorageFolder **value)
{
    struct package *impl = impl_from_IPackage(iface);
    if (!value) return E_INVALIDARG;
    *value = NULL;
    return appmodel_create_storage_folder_for_path(impl->data.installed_path, value);
}

static HRESULT WINAPI package_get_IsFramework(IPackage *iface, boolean *value)
{
    if (!value) return E_INVALIDARG;
    *value = impl_from_IPackage(iface)->data.is_framework;
    return S_OK;
}

static HRESULT WINAPI package_get_Dependencies(IPackage *iface, IVectorView_Package **value)
{
    struct package *impl = impl_from_IPackage(iface);
    UINT32 buf_size = 0, count = 0, i;
    IUnknown **items = NULL;
    UINT32 item_count = 0;
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = NULL;

    if (GetCurrentPackageInfo(PACKAGE_FILTER_DIRECT, &buf_size, NULL, &count) == ERROR_INSUFFICIENT_BUFFER &&
        buf_size > 0)
    {
        BYTE *buf = malloc(buf_size);
        if (buf)
        {
            if (GetCurrentPackageInfo(PACKAGE_FILTER_DIRECT, &buf_size, buf, &count) == ERROR_SUCCESS && count > 1)
            {
                const PACKAGE_INFO *infos = (const PACKAGE_INFO *)buf;
                if (impl->data.full_name && infos[0].packageFullName &&
                    !_wcsicmp(impl->data.full_name, infos[0].packageFullName))
                {
                    items = calloc(count - 1, sizeof(*items));
                    if (items)
                    {
                        for (i = 1; i < count; i++)
                        {
                            struct appmodel_package_data dep = {0};
                            IPackage *dp = NULL;
                            dep.name = wcsdup(infos[i].packageId.name ? infos[i].packageId.name : L"");
                            dep.publisher = wcsdup(infos[i].packageId.publisher ? infos[i].packageId.publisher : L"");
                            dep.publisher_id = wcsdup(infos[i].packageId.publisherId ? infos[i].packageId.publisherId : L"");
                            dep.resource_id = wcsdup(infos[i].packageId.resourceId ? infos[i].packageId.resourceId : L"");
                            dep.full_name = wcsdup(infos[i].packageFullName ? infos[i].packageFullName : L"");
                            dep.family_name = wcsdup(infos[i].packageFamilyName ? infos[i].packageFamilyName : L"");
                            dep.installed_path = wcsdup(infos[i].path ? infos[i].path : L"");
                            dep.version.Major = infos[i].packageId.version.Major;
                            dep.version.Minor = infos[i].packageId.version.Minor;
                            dep.version.Build = infos[i].packageId.version.Build;
                            dep.version.Revision = infos[i].packageId.version.Revision;
                            dep.arch = (ProcessorArchitecture)infos[i].packageId.processorArchitecture;
                            if (SUCCEEDED(appmodel_create_package_from_data(&dep, &dp)) && dp)
                                items[item_count++] = (IUnknown *)dp;
                            appmodel_package_data_free(&dep);
                        }
                    }
                }
            }
            free(buf);
        }
    }

    hr = model_vec_create(&IID_IVectorView_Package, &IID_IIterable_Package, &IID_IIterator_Package,
                          items, item_count, (void **)value);
    if (FAILED(hr) && items)
        for (i = 0; i < item_count; i++) IUnknown_Release(items[i]);
    free(items);
    return hr;
}

static const struct IPackageVtbl package_vtbl =
{
    package_QueryInterface, package_AddRef, package_Release,
    package_GetIids, package_GetRuntimeClassName, package_GetTrustLevel,
    package_get_Id, package_get_InstalledLocation, package_get_IsFramework, package_get_Dependencies,
};

/* IPackage2 */
DEFINE_IINSPECTABLE(pkg2, IPackage2, struct package, IPackage_iface)
static HRESULT WINAPI pkg2_get_DisplayName(IPackage2 *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackage2(i)->data.display_name, v); }
static HRESULT WINAPI pkg2_get_PublisherDisplayName(IPackage2 *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackage2(i)->data.publisher_display_name, v); }
static HRESULT WINAPI pkg2_get_Description(IPackage2 *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackage2(i)->data.description, v); }
static HRESULT WINAPI pkg2_get_Logo(IPackage2 *i, IUriRuntimeClass **v)
{
    struct package *impl = impl_from_IPackage2(i);
    if (!v) return E_INVALIDARG;
    *v = NULL;
    return appmodel_create_uri_for_file(impl->data.installed_path, impl->data.logo_rel, v);
}
static HRESULT WINAPI pkg2_get_IsResourcePackage(IPackage2 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = impl_from_IPackage2(i)->data.is_resource_pkg; return S_OK; }
static HRESULT WINAPI pkg2_get_IsBundle(IPackage2 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = impl_from_IPackage2(i)->data.is_bundle; return S_OK; }
static HRESULT WINAPI pkg2_get_IsDevelopmentMode(IPackage2 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = impl_from_IPackage2(i)->data.is_dev_mode; return S_OK; }

static const IPackage2Vtbl pkg2_vtbl =
{
    pkg2_QueryInterface, pkg2_AddRef, pkg2_Release, pkg2_GetIids, pkg2_GetRuntimeClassName, pkg2_GetTrustLevel,
    pkg2_get_DisplayName, pkg2_get_PublisherDisplayName, pkg2_get_Description, pkg2_get_Logo,
    pkg2_get_IsResourcePackage, pkg2_get_IsBundle, pkg2_get_IsDevelopmentMode,
};

/* IPackage3 */
DEFINE_IINSPECTABLE(pkg3, IPackage3, struct package, IPackage_iface)
static HRESULT WINAPI pkg3_get_Status(IPackage3 *i, IPackageStatus **v)
{
    if (!v) return E_INVALIDARG;
    *v = NULL;
    return package_status_create(v);
}
static HRESULT WINAPI pkg3_get_InstalledDate(IPackage3 *i, DateTime *v)
{
    struct package *impl = impl_from_IPackage3(i);
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!v) return E_INVALIDARG;
    v->UniversalTime = 0;
    if (impl->data.installed_path &&
        GetFileAttributesExW(impl->data.installed_path, GetFileExInfoStandard, &fad))
    {
        v->UniversalTime = ((INT64)fad.ftCreationTime.dwHighDateTime << 32) |
                           fad.ftCreationTime.dwLowDateTime;
    }
    return S_OK;
}
static HRESULT WINAPI pkg3_GetAppListEntriesAsync(IPackage3 *i,
                                                  IAsyncOperation_IVectorView_AppListEntry **op)
{
    void *vec = NULL;
    HRESULT hr;
    if (!op) return E_INVALIDARG;
    hr = model_vec_create(&IID_IVectorView_AppListEntry, &IID_IUnknown, &IID_IUnknown, NULL, 0, &vec);
    return model_async_obj_create(&IID_IAsyncOperation_IVectorView_AppListEntry, hr, (IUnknown *)vec, (void **)op);
}
static const IPackage3Vtbl pkg3_vtbl =
{
    pkg3_QueryInterface, pkg3_AddRef, pkg3_Release, pkg3_GetIids, pkg3_GetRuntimeClassName, pkg3_GetTrustLevel,
    pkg3_get_Status, pkg3_get_InstalledDate, pkg3_GetAppListEntriesAsync,
};

/* IPackage4 */
DEFINE_IINSPECTABLE(pkg4, IPackage4, struct package, IPackage_iface)
static HRESULT WINAPI pkg4_get_SignatureKind(IPackage4 *i, PackageSignatureKind *v)
{
    if (!v) return E_INVALIDARG;
    *v = PackageSignatureKind_Developer;
    return S_OK;
}
static HRESULT WINAPI pkg4_get_IsOptional(IPackage4 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static HRESULT WINAPI pkg4_VerifyContentIntegrityAsync(IPackage4 *i, IAsyncOperation_boolean **op)
{
    return model_async_bool_create(TRUE, op);
}
static const IPackage4Vtbl pkg4_vtbl =
{
    pkg4_QueryInterface, pkg4_AddRef, pkg4_Release, pkg4_GetIids, pkg4_GetRuntimeClassName, pkg4_GetTrustLevel,
    pkg4_get_SignatureKind, pkg4_get_IsOptional, pkg4_VerifyContentIntegrityAsync,
};

/* IPackage5 */
DEFINE_IINSPECTABLE(pkg5, IPackage5, struct package, IPackage_iface)
static HRESULT WINAPI pkg5_GetContentGroupsAsync(IPackage5 *i, IAsyncOperation_IVector_PackageContentGroup **op) { return E_NOTIMPL; }
static HRESULT WINAPI pkg5_GetContentGroupAsync(IPackage5 *i, HSTRING n, IAsyncOperation_PackageContentGroup **op) { return E_NOTIMPL; }
static HRESULT WINAPI pkg5_StageContentGroupsAsync(IPackage5 *i, IIterable_HSTRING *n, IAsyncOperation_IVector_PackageContentGroup **op) { return E_NOTIMPL; }
static HRESULT WINAPI pkg5_StageContentGroupsWithPriorityAsync(IPackage5 *i, IIterable_HSTRING *n, boolean m, IAsyncOperation_IVector_PackageContentGroup **op) { return E_NOTIMPL; }
static HRESULT WINAPI pkg5_SetInUseAsync(IPackage5 *i, boolean in_use, IAsyncOperation_boolean **op)
{
    return model_async_bool_create(TRUE, op);
}
static const IPackage5Vtbl pkg5_vtbl =
{
    pkg5_QueryInterface, pkg5_AddRef, pkg5_Release, pkg5_GetIids, pkg5_GetRuntimeClassName, pkg5_GetTrustLevel,
    pkg5_GetContentGroupsAsync, pkg5_GetContentGroupAsync, pkg5_StageContentGroupsAsync,
    pkg5_StageContentGroupsWithPriorityAsync, pkg5_SetInUseAsync,
};

/* PackageUpdateAvailabilityResult */
struct pkg_update_avail_result
{
    IPackageUpdateAvailabilityResult IPackageUpdateAvailabilityResult_iface;
    IUnknown *ftm;
    LONG ref;
    PackageUpdateAvailability availability;
    HRESULT extended_error;
};

static inline struct pkg_update_avail_result *impl_from_IPackageUpdateAvailabilityResult(IPackageUpdateAvailabilityResult *i)
{
    return CONTAINING_RECORD(i, struct pkg_update_avail_result, IPackageUpdateAvailabilityResult_iface);
}

static HRESULT WINAPI pua_QI(IPackageUpdateAvailabilityResult *iface, REFIID iid, void **out)
{
    struct pkg_update_avail_result *impl = impl_from_IPackageUpdateAvailabilityResult(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IPackageUpdateAvailabilityResult))
    {
        *out = &impl->IPackageUpdateAvailabilityResult_iface;
        IInspectable_AddRef(*out);
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pua_AddRef(IPackageUpdateAvailabilityResult *i)
{
    return InterlockedIncrement(&impl_from_IPackageUpdateAvailabilityResult(i)->ref);
}
static ULONG WINAPI pua_Release(IPackageUpdateAvailabilityResult *i)
{
    struct pkg_update_avail_result *impl = impl_from_IPackageUpdateAvailabilityResult(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}
static HRESULT WINAPI pua_GetIids(IPackageUpdateAvailabilityResult *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IPackageUpdateAvailabilityResult };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI pua_GetRCN(IPackageUpdateAvailabilityResult *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(RuntimeClass_Windows_ApplicationModel_PackageUpdateAvailabilityResult,
                               (UINT32)wcslen(RuntimeClass_Windows_ApplicationModel_PackageUpdateAvailabilityResult), n);
}
static HRESULT WINAPI pua_GetTL(IPackageUpdateAvailabilityResult *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI pua_get_Availability(IPackageUpdateAvailabilityResult *i, PackageUpdateAvailability *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_IPackageUpdateAvailabilityResult(i)->availability;
    return S_OK;
}
static HRESULT WINAPI pua_get_ExtendedError(IPackageUpdateAvailabilityResult *i, HRESULT *v)
{
    if (!v) return E_INVALIDARG;
    *v = impl_from_IPackageUpdateAvailabilityResult(i)->extended_error;
    return S_OK;
}

static const IPackageUpdateAvailabilityResultVtbl pua_vtbl =
{
    pua_QI, pua_AddRef, pua_Release, pua_GetIids, pua_GetRCN, pua_GetTL,
    pua_get_Availability, pua_get_ExtendedError,
};

static HRESULT pkg_update_avail_result_create(PackageUpdateAvailability avail, HRESULT ext_err,
                                              IPackageUpdateAvailabilityResult **out)
{
    struct pkg_update_avail_result *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IPackageUpdateAvailabilityResult_iface.lpVtbl = &pua_vtbl;
    impl->ref = 1;
    impl->availability = avail;
    impl->extended_error = ext_err;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackageUpdateAvailabilityResult_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IPackageUpdateAvailabilityResult_iface;
    return S_OK;
}

/* Mutable IVector<Package*> */
struct pkg_mutable_vec
{
    IVector_Package IVector_Package_iface;
    IIterable_Package IIterable_Package_iface;
    IUnknown *ftm;
    LONG ref;
    SRWLOCK lock;
    IPackage **items;
    UINT32 count;
    UINT32 capacity;
};

static inline struct pkg_mutable_vec *impl_from_IVector_Package(IVector_Package *i)
{
    return CONTAINING_RECORD(i, struct pkg_mutable_vec, IVector_Package_iface);
}

static HRESULT WINAPI pmv_QI(IVector_Package *iface, REFIID iid, void **out)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(iface);
    if (!out) return E_POINTER;
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IVector_Package))
    {
        *out = &impl->IVector_Package_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IIterable_Package))
    {
        *out = &impl->IIterable_Package_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IMarshal) && impl->ftm) return IUnknown_QueryInterface(impl->ftm, iid, out);
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pmv_AddRef(IVector_Package *i) { return InterlockedIncrement(&impl_from_IVector_Package(i)->ref); }
static ULONG WINAPI pmv_Release(IVector_Package *i)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    ULONG ref = InterlockedDecrement(&impl->ref);
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IPackage_Release(impl->items[k]);
        free(impl->items);
        if (impl->ftm) IUnknown_Release(impl->ftm);
        free(impl);
        InterlockedDecrement(&model_module_ref);
    }
    return ref;
}
static HRESULT WINAPI pmv_GetIids(IVector_Package *i, ULONG *c, IID **id)
{
    const IID list[] = { IID_IVector_Package, IID_IIterable_Package };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI pmv_GetRCN(IVector_Package *i, HSTRING *n)
{
    if (!n) return E_INVALIDARG;
    return WindowsCreateString(L"Windows.Foundation.Collections.IVector`1<Windows.ApplicationModel.Package>", 74, n);
}
static HRESULT WINAPI pmv_GetTL(IVector_Package *i, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }

static HRESULT WINAPI pmv_GetAt(IVector_Package *i, UINT32 index, IPackage **out)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    if (!out) return E_INVALIDARG;
    *out = NULL;
    AcquireSRWLockShared(&impl->lock);
    if (index >= impl->count) { ReleaseSRWLockShared(&impl->lock); return E_BOUNDS; }
    *out = impl->items[index];
    if (*out) IPackage_AddRef(*out);
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pmv_get_Size(IVector_Package *i, UINT32 *size)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    if (!size) return E_INVALIDARG;
    AcquireSRWLockShared(&impl->lock);
    *size = impl->count;
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pmv_GetView(IVector_Package *i, IVectorView_Package **view)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    IUnknown **copy = NULL;
    UINT32 count, k;
    HRESULT hr;
    if (!view) return E_INVALIDARG;
    *view = NULL;
    AcquireSRWLockShared(&impl->lock);
    count = impl->count;
    if (count)
    {
        if (!(copy = calloc(count, sizeof(*copy)))) { ReleaseSRWLockShared(&impl->lock); return E_OUTOFMEMORY; }
        for (k = 0; k < count; k++)
        {
            copy[k] = (IUnknown *)impl->items[k];
            if (copy[k]) IUnknown_AddRef(copy[k]);
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    hr = model_vec_create(&IID_IVectorView_Package, &IID_IIterable_Package, &IID_IIterator_Package,
                          copy, count, (void **)view);
    if (FAILED(hr) && copy)
        for (k = 0; k < count; k++) if (copy[k]) IUnknown_Release(copy[k]);
    free(copy);
    return hr;
}
static HRESULT WINAPI pmv_IndexOf(IVector_Package *i, IPackage *val, UINT32 *index, boolean *found)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    UINT32 k;
    if (!index || !found) return E_INVALIDARG;
    *index = 0;
    *found = FALSE;
    AcquireSRWLockShared(&impl->lock);
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k] == val) { *index = k; *found = TRUE; break; }
    }
    ReleaseSRWLockShared(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pmv_SetAt(IVector_Package *i, UINT32 index, IPackage *val)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    IPackage *old;
    AcquireSRWLockExclusive(&impl->lock);
    if (index >= impl->count) { ReleaseSRWLockExclusive(&impl->lock); return E_BOUNDS; }
    old = impl->items[index];
    impl->items[index] = val;
    if (val) IPackage_AddRef(val);
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IPackage_Release(old);
    return S_OK;
}
static HRESULT WINAPI pmv_InsertAt(IVector_Package *i, UINT32 index, IPackage *val)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (index > impl->count) { ReleaseSRWLockExclusive(&impl->lock); return E_BOUNDS; }
    if (impl->count == impl->capacity)
    {
        UINT32 nc = impl->capacity ? impl->capacity * 2 : 4;
        IPackage **ni = realloc(impl->items, nc * sizeof(*ni));
        if (!ni) { ReleaseSRWLockExclusive(&impl->lock); return E_OUTOFMEMORY; }
        impl->items = ni;
        impl->capacity = nc;
    }
    if (index < impl->count)
        memmove(&impl->items[index + 1], &impl->items[index], (impl->count - index) * sizeof(*impl->items));
    impl->items[index] = val;
    if (val) IPackage_AddRef(val);
    impl->count++;
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pmv_RemoveAt(IVector_Package *i, UINT32 index)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    IPackage *old;
    AcquireSRWLockExclusive(&impl->lock);
    if (index >= impl->count) { ReleaseSRWLockExclusive(&impl->lock); return E_BOUNDS; }
    old = impl->items[index];
    if (index + 1 < impl->count)
        memmove(&impl->items[index], &impl->items[index + 1], (impl->count - index - 1) * sizeof(*impl->items));
    impl->count--;
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IPackage_Release(old);
    return S_OK;
}
static HRESULT WINAPI pmv_Append(IVector_Package *i, IPackage *val)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    AcquireSRWLockExclusive(&impl->lock);
    if (impl->count == impl->capacity)
    {
        UINT32 nc = impl->capacity ? impl->capacity * 2 : 4;
        IPackage **ni = realloc(impl->items, nc * sizeof(*ni));
        if (!ni) { ReleaseSRWLockExclusive(&impl->lock); return E_OUTOFMEMORY; }
        impl->items = ni;
        impl->capacity = nc;
    }
    impl->items[impl->count++] = val;
    if (val) IPackage_AddRef(val);
    ReleaseSRWLockExclusive(&impl->lock);
    return S_OK;
}
static HRESULT WINAPI pmv_RemoveAtEnd(IVector_Package *i)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    IPackage *old;
    AcquireSRWLockExclusive(&impl->lock);
    if (!impl->count) { ReleaseSRWLockExclusive(&impl->lock); return E_BOUNDS; }
    old = impl->items[--impl->count];
    ReleaseSRWLockExclusive(&impl->lock);
    if (old) IPackage_Release(old);
    return S_OK;
}
static HRESULT WINAPI pmv_Clear(IVector_Package *i)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    IPackage **old_items;
    UINT32 old_count, k;
    AcquireSRWLockExclusive(&impl->lock);
    old_items = impl->items;
    old_count = impl->count;
    impl->items = NULL;
    impl->count = 0;
    impl->capacity = 0;
    ReleaseSRWLockExclusive(&impl->lock);
    for (k = 0; k < old_count; k++) if (old_items[k]) IPackage_Release(old_items[k]);
    free(old_items);
    return S_OK;
}
static HRESULT WINAPI pmv_GetMany(IVector_Package *i, UINT32 start, UINT32 cap, IPackage **out, UINT32 *actual)
{
    struct pkg_mutable_vec *impl = impl_from_IVector_Package(i);
    UINT32 k, n = 0;
    if (!actual) return E_INVALIDARG;
    *actual = 0;
    AcquireSRWLockShared(&impl->lock);
    if (start < impl->count)
    {
        n = impl->count - start;
        if (n > cap) n = cap;
        for (k = 0; k < n; k++)
        {
            out[k] = impl->items[start + k];
            if (out[k]) IPackage_AddRef(out[k]);
        }
    }
    ReleaseSRWLockShared(&impl->lock);
    *actual = n;
    return S_OK;
}
static HRESULT WINAPI pmv_ReplaceAll(IVector_Package *i, UINT32 count, IPackage **items)
{
    UINT32 k;
    HRESULT hr = pmv_Clear(i);
    if (FAILED(hr)) return hr;
    for (k = 0; k < count; k++)
        if (FAILED(hr = pmv_Append(i, items[k]))) return hr;
    return S_OK;
}

static const IVector_PackageVtbl pmv_vtbl =
{
    pmv_QI, pmv_AddRef, pmv_Release, pmv_GetIids, pmv_GetRCN, pmv_GetTL,
    pmv_GetAt, pmv_get_Size, pmv_GetView, pmv_IndexOf, pmv_SetAt, pmv_InsertAt,
    pmv_RemoveAt, pmv_Append, pmv_RemoveAtEnd, pmv_Clear, pmv_GetMany, pmv_ReplaceAll,
};

DEFINE_IINSPECTABLE(pmvi, IIterable_Package, struct pkg_mutable_vec, IVector_Package_iface)
static HRESULT WINAPI pmvi_First(IIterable_Package *i, IIterator_Package **iter)
{
    struct pkg_mutable_vec *impl = impl_from_IIterable_Package(i);
    IVectorView_Package *view = NULL;
    IIterable_Package *view_iter = NULL;
    HRESULT hr;
    if (!iter) return E_INVALIDARG;
    *iter = NULL;
    if (FAILED(hr = pmv_GetView(&impl->IVector_Package_iface, &view))) return hr;
    hr = IVectorView_Package_QueryInterface(view, &IID_IIterable_Package, (void **)&view_iter);
    IVectorView_Package_Release(view);
    if (FAILED(hr)) return hr;
    hr = IIterable_Package_First(view_iter, iter);
    IIterable_Package_Release(view_iter);
    return hr;
}

static const IIterable_PackageVtbl pmvi_vtbl =
{
    pmvi_QueryInterface, pmvi_AddRef, pmvi_Release,
    pmvi_GetIids, pmvi_GetRuntimeClassName, pmvi_GetTrustLevel,
    pmvi_First,
};

static HRESULT pkg_mutable_vec_create(IVector_Package **out)
{
    struct pkg_mutable_vec *impl = calloc(1, sizeof(*impl));
    if (!impl) return E_OUTOFMEMORY;
    impl->IVector_Package_iface.lpVtbl = &pmv_vtbl;
    impl->IIterable_Package_iface.lpVtbl = &pmvi_vtbl;
    impl->ref = 1;
    InitializeSRWLock(&impl->lock);
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IVector_Package_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);
    *out = &impl->IVector_Package_iface;
    return S_OK;
}

/* IPackage6 */
DEFINE_IINSPECTABLE(pkg6, IPackage6, struct package, IPackage_iface)
static HRESULT WINAPI pkg6_GetAppInstallerInfo(IPackage6 *i, IAppInstallerInfo **res)
{
    if (!res) return E_INVALIDARG;
    *res = NULL;
    return S_OK;
}
static HRESULT WINAPI pkg6_CheckUpdateAvailabilityAsync(IPackage6 *i, IAsyncOperation_PackageUpdateAvailabilityResult **op)
{
    IPackageUpdateAvailabilityResult *res = NULL;
    HRESULT hr;
    if (!op) return E_INVALIDARG;
    *op = NULL;
    hr = pkg_update_avail_result_create(PackageUpdateAvailability_NoUpdates, S_OK, &res);
    return model_async_obj_create(&IID_IAsyncOperation_PackageUpdateAvailabilityResult, hr, (IUnknown *)res, (void **)op);
}
static const IPackage6Vtbl pkg6_vtbl =
{
    pkg6_QueryInterface, pkg6_AddRef, pkg6_Release, pkg6_GetIids, pkg6_GetRuntimeClassName, pkg6_GetTrustLevel,
    pkg6_GetAppInstallerInfo, pkg6_CheckUpdateAvailabilityAsync,
};

/* IPackage7 */
DEFINE_IINSPECTABLE(pkg7, IPackage7, struct package, IPackage_iface)
static HRESULT WINAPI pkg7_get_MutableLocation(IPackage7 *i, IStorageFolder **v)
{
    if (!v) return E_INVALIDARG;
    *v = NULL;
    return S_OK;
}
static HRESULT WINAPI pkg7_get_EffectiveLocation(IPackage7 *i, IStorageFolder **v)
{
    return package_get_InstalledLocation(&impl_from_IPackage7(i)->IPackage_iface, v);
}
static const IPackage7Vtbl pkg7_vtbl =
{
    pkg7_QueryInterface, pkg7_AddRef, pkg7_Release, pkg7_GetIids, pkg7_GetRuntimeClassName, pkg7_GetTrustLevel,
    pkg7_get_MutableLocation, pkg7_get_EffectiveLocation,
};

/* IPackage8 */
DEFINE_IINSPECTABLE(pkg8, IPackage8, struct package, IPackage_iface)
static HRESULT WINAPI pkg8_NullFolder(IPackage8 *i, IStorageFolder **v) { if (!v) return E_INVALIDARG; *v = NULL; return S_OK; }
static HRESULT WINAPI pkg8_get_InstalledPath(IPackage8 *i, HSTRING *v) { return dup_hstr_field(impl_from_IPackage8(i)->data.installed_path, v); }
static HRESULT WINAPI pkg8_EmptyPath(IPackage8 *i, HSTRING *v) { return dup_hstr_field(L"", v); }
static HRESULT WINAPI pkg8_GetLogoAsRandomAccessStreamReference(IPackage8 *i, Size sz,
                                                                IRandomAccessStreamReference **res)
{
    struct package *impl = impl_from_IPackage8(i);
    if (!res) return E_INVALIDARG;
    *res = NULL;
    return appmodel_create_logo_stream_ref(impl->data.installed_path, impl->data.logo_rel, res);
}
static HRESULT WINAPI pkg8_GetAppListEntries(IPackage8 *i, IVectorView_AppListEntry **res)
{
    if (!res) return E_INVALIDARG;
    return model_vec_create(&IID_IVectorView_AppListEntry, &IID_IUnknown, &IID_IUnknown, NULL, 0, (void **)res);
}
static HRESULT WINAPI pkg8_get_IsStub(IPackage8 *i, boolean *v) { if (!v) return E_INVALIDARG; *v = FALSE; return S_OK; }
static const IPackage8Vtbl pkg8_vtbl =
{
    pkg8_QueryInterface, pkg8_AddRef, pkg8_Release, pkg8_GetIids, pkg8_GetRuntimeClassName, pkg8_GetTrustLevel,
    pkg8_NullFolder, pkg8_NullFolder, pkg8_NullFolder,
    pkg8_get_InstalledPath, pkg8_EmptyPath, pkg8_get_InstalledPath,
    pkg8_EmptyPath, pkg8_EmptyPath, pkg8_EmptyPath,
    pkg8_GetLogoAsRandomAccessStreamReference, pkg8_GetAppListEntries, pkg8_get_IsStub,
};

/* IPackage9 */
DEFINE_IINSPECTABLE(pkg9, IPackage9, struct package, IPackage_iface)
static HRESULT WINAPI pkg9_FindRelatedPackages(IPackage9 *i, IVector_Package **res)
{
    if (!res) return E_INVALIDARG;
    *res = NULL;
    return pkg_mutable_vec_create(res);
}
static HRESULT WINAPI pkg9_get_SourceUriSchemeName(IPackage9 *i, HSTRING *v) { return dup_hstr_field(L"", v); }
static const IPackage9Vtbl pkg9_vtbl =
{
    pkg9_QueryInterface, pkg9_AddRef, pkg9_Release, pkg9_GetIids, pkg9_GetRuntimeClassName, pkg9_GetTrustLevel,
    pkg9_FindRelatedPackages, pkg9_get_SourceUriSchemeName,
};

DEFINE_APPMODEL_WEAK_REF_SOURCE(package, struct package, IPackage_iface)

HRESULT appmodel_create_package_from_data(const struct appmodel_package_data *data, IPackage **out)
{
    struct package *impl;
    HRESULT hr;

    *out = NULL;
    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    if (FAILED(hr = appmodel_package_data_clone(data, &impl->data)))
    {
        free(impl);
        return hr;
    }

    impl->IPackage_iface.lpVtbl = &package_vtbl;
    impl->IPackage2_iface.lpVtbl = &pkg2_vtbl;
    impl->IPackage3_iface.lpVtbl = &pkg3_vtbl;
    impl->IPackage4_iface.lpVtbl = &pkg4_vtbl;
    impl->IPackage5_iface.lpVtbl = &pkg5_vtbl;
    impl->IPackage6_iface.lpVtbl = &pkg6_vtbl;
    impl->IPackage7_iface.lpVtbl = &pkg7_vtbl;
    impl->IPackage8_iface.lpVtbl = &pkg8_vtbl;
    impl->IPackage9_iface.lpVtbl = &pkg9_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &package_weak_vtbl;
    impl->ref = 1;
    CoCreateFreeThreadedMarshaler((IUnknown *)&impl->IPackage_iface, &impl->ftm);
    InterlockedIncrement(&model_module_ref);

    *out = &impl->IPackage_iface;
    return S_OK;
}

/* =====================================================================
 * Package Statics & ActivationFactory
 * ===================================================================== */
struct package_statics
{
    IActivationFactory IActivationFactory_iface;
    IPackageStatics IPackageStatics_iface;
    LONG ref;
};

static inline struct package_statics *impl_from_IActivationFactory(IActivationFactory *iface)
{
    return CONTAINING_RECORD(iface, struct package_statics, IActivationFactory_iface);
}

static HRESULT WINAPI factory_QueryInterface(IActivationFactory *iface, REFIID iid, void **out)
{
    struct package_statics *impl = impl_from_IActivationFactory(iface);

    TRACE("iface %p, iid %s, out %p.\n", iface, debugstr_guid(iid), out);
    if (!out) return E_POINTER;

    if (IsEqualGUID(iid, &IID_IUnknown) || IsEqualGUID(iid, &IID_IInspectable) ||
        IsEqualGUID(iid, &IID_IAgileObject) || IsEqualGUID(iid, &IID_IActivationFactory))
    {
        *out = &impl->IActivationFactory_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IPackageStatics))
    {
        *out = &impl->IPackageStatics_iface; IInspectable_AddRef(*out); return S_OK;
    }
    if (appmodel_is_reference_tracker(iid)) { *out = NULL; return E_NOINTERFACE; }

    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef(IActivationFactory *iface) { return InterlockedIncrement(&impl_from_IActivationFactory(iface)->ref); }
static ULONG WINAPI factory_Release(IActivationFactory *iface) { return InterlockedDecrement(&impl_from_IActivationFactory(iface)->ref); }
static HRESULT WINAPI factory_GetIids(IActivationFactory *iface, ULONG *c, IID **id)
{
    const IID list[] = { IID_IActivationFactory, IID_IPackageStatics };
    return appmodel_alloc_iids(list, ARRAY_SIZE(list), c, id);
}
static HRESULT WINAPI factory_GetRuntimeClassName(IActivationFactory *iface, HSTRING *n) { return E_ILLEGAL_METHOD_CALL; }
static HRESULT WINAPI factory_GetTrustLevel(IActivationFactory *iface, TrustLevel *l) { if (!l) return E_INVALIDARG; *l = BaseTrust; return S_OK; }
static HRESULT WINAPI factory_ActivateInstance(IActivationFactory *iface, IInspectable **inst)
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface, factory_AddRef, factory_Release,
    factory_GetIids, factory_GetRuntimeClassName, factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE(package_statics, IPackageStatics, struct package_statics, IActivationFactory_iface)

static HRESULT WINAPI package_statics_get_Current(IPackageStatics *iface, IPackage **value)
{
    struct appmodel_package_data data;
    HRESULT hr;

    TRACE("iface %p, value %p\n", iface, value);
    if (!value) return E_INVALIDARG;
    *value = NULL;

    hr = appmodel_load_current_package(&data);
    if (FAILED(hr)) return hr;

    hr = appmodel_create_package_from_data(&data, value);
    appmodel_package_data_free(&data);
    return hr;
}

static const struct IPackageStaticsVtbl package_statics_vtbl =
{
    package_statics_QueryInterface, package_statics_AddRef, package_statics_Release,
    package_statics_GetIids, package_statics_GetRuntimeClassName, package_statics_GetTrustLevel,
    package_statics_get_Current,
};

static struct package_statics package_statics =
{
    { &factory_vtbl },
    { &package_statics_vtbl },
    1,
};

IActivationFactory *package_factory = &package_statics.IActivationFactory_iface;
