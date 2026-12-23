/*
 * AppX / MSIX / Bundle XML manifest parser for msixinstaller
 *
 * Copyright 2026 Kombucha Project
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
#include <wchar.h>

#include "manifest.h"

#define MAX_XML_DEPTH 64

UINT32 msix_arch_from_string(const WCHAR *str)
{
    if (!str || !*str) return PROCESSOR_ARCHITECTURE_NEUTRAL;
    if (!wcsicmp(str, L"x86"))     return PROCESSOR_ARCHITECTURE_INTEL;
    if (!wcsicmp(str, L"x64"))     return PROCESSOR_ARCHITECTURE_AMD64;
    if (!wcsicmp(str, L"amd64"))   return PROCESSOR_ARCHITECTURE_AMD64;
    if (!wcsicmp(str, L"arm"))     return PROCESSOR_ARCHITECTURE_ARM;
    if (!wcsicmp(str, L"arm64"))   return PROCESSOR_ARCHITECTURE_ARM64;
    if (!wcsicmp(str, L"neutral")) return PROCESSOR_ARCHITECTURE_NEUTRAL;
    return PROCESSOR_ARCHITECTURE_UNKNOWN;
}

const WCHAR *msix_arch_to_string(UINT32 arch)
{
    switch (arch)
    {
    case PROCESSOR_ARCHITECTURE_INTEL:   return L"x86";
    case PROCESSOR_ARCHITECTURE_AMD64:   return L"x64";
    case PROCESSOR_ARCHITECTURE_ARM:     return L"arm";
    case PROCESSOR_ARCHITECTURE_ARM64:   return L"arm64";
    case PROCESSOR_ARCHITECTURE_NEUTRAL: return L"neutral";
    default:                             return L"unknown";
    }
}

UINT32 msix_get_native_arch(void)
{
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);
    return si.wProcessorArchitecture;
}

BOOL msix_parse_version(const WCHAR *str, PACKAGE_VERSION *ver)
{
    unsigned int parts[4] = {0, 0, 0, 0};
    const WCHAR *p = str;
    int idx;

    if (!str || !*str || !ver) return FALSE;
    for (idx = 0; idx < 4; idx++)
    {
        unsigned int val = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9')
        {
            if (++digits > 5) return FALSE;
            val = val * 10 + (unsigned int)(*p - '0');
            if (val > 65535) return FALSE;
            p++;
        }
        if (digits == 0) return FALSE;
        parts[idx] = val;
        if (idx < 3)
        {
            if (*p != '.') return FALSE;
            p++;
        }
    }
    if (*p != 0) return FALSE;
    ver->Major    = (USHORT)parts[0];
    ver->Minor    = (USHORT)parts[1];
    ver->Build    = (USHORT)parts[2];
    ver->Revision = (USHORT)parts[3];
    return TRUE;
}

static WCHAR *bytes_to_wide_xml(const BYTE *raw, size_t raw_size, size_t *chars_out)
{
    WCHAR *wide = NULL;
    size_t chars = 0;

    *chars_out = 0;
    if (!raw || raw_size == 0) return NULL;

    if (raw_size >= 2 && raw[0] == 0xFF && raw[1] == 0xFE)
    {
        if (raw_size <= 2 || ((raw_size - 2) & 1)) return NULL;
        chars = (raw_size - 2) / sizeof(WCHAR);
        wide = malloc((chars + 1) * sizeof(WCHAR));
        if (!wide) return NULL;
        memcpy(wide, raw + 2, chars * sizeof(WCHAR));
        wide[chars] = 0;
    }
    else if (raw_size >= 2 && raw[0] == 0xFE && raw[1] == 0xFF)
    {
        size_t i;
        if (raw_size <= 2 || ((raw_size - 2) & 1)) return NULL;
        chars = (raw_size - 2) / sizeof(WCHAR);
        wide = malloc((chars + 1) * sizeof(WCHAR));
        if (!wide) return NULL;
        for (i = 0; i < chars; i++)
            wide[i] = ((WCHAR)raw[2 + i * 2] << 8) | (WCHAR)raw[2 + i * 2 + 1];
        wide[chars] = 0;
    }
    else
    {
        const char *src = (const char *)raw;
        size_t src_len = raw_size;
        int needed;

        if (src_len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF)
        {
            src += 3;
            src_len -= 3;
        }
        needed = MultiByteToWideChar(CP_UTF8, 0, src, (int)src_len, NULL, 0);
        if (needed <= 0) return NULL;
        wide = malloc(((size_t)needed + 1) * sizeof(WCHAR));
        if (!wide) return NULL;
        chars = (size_t)MultiByteToWideChar(CP_UTF8, 0, src, (int)src_len, wide, needed);
        wide[chars] = 0;
    }

    *chars_out = chars;
    return wide;
}

static inline BOOL is_xml_ws(WCHAR c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static void xml_local_name(const WCHAR *raw, size_t raw_len, const WCHAR **local, size_t *local_len)
{
    size_t i, colon = raw_len;
    for (i = 0; i < raw_len; i++)
        if (raw[i] == ':') colon = i;
    if (colon < raw_len)
    {
        *local = raw + colon + 1;
        *local_len = raw_len - colon - 1;
    }
    else
    {
        *local = raw;
        *local_len = raw_len;
    }
}

static BOOL xml_eq(const WCHAR *a, size_t alen, const WCHAR *b)
{
    size_t blen = wcslen(b);
    return alen == blen && !wcsncmp(a, b, alen);
}

static WCHAR *xml_unescape_dup(const WCHAR *src, size_t len)
{
    WCHAR *out = malloc((len + 1) * sizeof(WCHAR));
    size_t i = 0, o = 0;

    if (!out) return NULL;
    while (i < len)
    {
        if (src[i] == '&')
        {
            size_t semi = i + 1;
            while (semi < len && src[semi] != ';' && semi - i <= 12) semi++;
            if (semi < len && src[semi] == ';')
            {
                const WCHAR *ent = src + i + 1;
                size_t elen = semi - (i + 1);
                if (elen == 3 && !wcsncmp(ent, L"amp", 3))  { out[o++] = '&';  i = semi + 1; continue; }
                if (elen == 2 && !wcsncmp(ent, L"lt", 2))   { out[o++] = '<';  i = semi + 1; continue; }
                if (elen == 2 && !wcsncmp(ent, L"gt", 2))   { out[o++] = '>';  i = semi + 1; continue; }
                if (elen == 4 && !wcsncmp(ent, L"quot", 4)) { out[o++] = '"';  i = semi + 1; continue; }
                if (elen == 4 && !wcsncmp(ent, L"apos", 4)) { out[o++] = '\''; i = semi + 1; continue; }
                if (elen >= 2 && ent[0] == '#')
                {
                    UINT32 cp = 0;
                    size_t k;
                    BOOL ok = TRUE;
                    if (ent[1] == 'x' || ent[1] == 'X')
                    {
                        if (elen < 3) ok = FALSE;
                        for (k = 2; ok && k < elen; k++)
                        {
                            WCHAR ch = ent[k];
                            cp <<= 4;
                            if (ch >= '0' && ch <= '9') cp |= ch - '0';
                            else if (ch >= 'a' && ch <= 'f') cp |= ch - 'a' + 10;
                            else if (ch >= 'A' && ch <= 'F') cp |= ch - 'A' + 10;
                            else ok = FALSE;
                            if (cp > 0x10FFFF) ok = FALSE;
                        }
                    }
                    else
                    {
                        for (k = 1; ok && k < elen; k++)
                        {
                            if (ent[k] < '0' || ent[k] > '9') { ok = FALSE; break; }
                            cp = cp * 10 + (ent[k] - '0');
                            if (cp > 0x10FFFF) ok = FALSE;
                        }
                    }
                    if (ok && cp > 0 && cp <= 0xFFFF)
                    {
                        out[o++] = (WCHAR)cp;
                        i = semi + 1;
                        continue;
                    }
                }
            }
        }
        out[o++] = src[i++];
    }
    out[o] = 0;
    return out;
}

static WCHAR *xml_unescape_trimmed_dup(const WCHAR *src, size_t len)
{
    while (len > 0 && is_xml_ws(*src)) { src++; len--; }
    while (len > 0 && is_xml_ws(src[len - 1])) len--;
    return xml_unescape_dup(src, len);
}

struct xml_attr
{
    const WCHAR *local_name;
    size_t       local_len;
    const WCHAR *value;
    size_t       value_len;
};

#define MAX_TAG_ATTRS 32

static WCHAR *find_attr_dup(const struct xml_attr *attrs, size_t count, const WCHAR *name)
{
    size_t i;
    for (i = 0; i < count; i++)
    {
        if (xml_eq(attrs[i].local_name, attrs[i].local_len, name))
            return xml_unescape_dup(attrs[i].value, attrs[i].value_len);
    }
    return NULL;
}

static BOOL parse_open_tag(const WCHAR **pp, const WCHAR *end,
                           const WCHAR **local_out, size_t *local_len_out,
                           struct xml_attr *attrs, size_t *attr_count_out,
                           BOOL *self_closing_out)
{
    const WCHAR *p = *pp;
    const WCHAR *tag_start = p;
    size_t tag_len, acount = 0;
    BOOL self_closing = FALSE;

    while (p < end && !is_xml_ws(*p) && *p != '>' && *p != '/') p++;
    tag_len = (size_t)(p - tag_start);
    if (tag_len == 0) return FALSE;
    xml_local_name(tag_start, tag_len, local_out, local_len_out);

    while (p < end)
    {
        const WCHAR *aname, *aloc, *vstart;
        size_t alen, alloc_len;
        WCHAR q;

        while (p < end && is_xml_ws(*p)) p++;
        if (p >= end) return FALSE;
        if (*p == '/')
        {
            self_closing = TRUE;
            p++;
            while (p < end && *p != '>') p++;
            if (p >= end) return FALSE;
            p++;
            break;
        }
        if (*p == '>')
        {
            p++;
            break;
        }

        aname = p;
        while (p < end && !is_xml_ws(*p) && *p != '=' && *p != '>' && *p != '/') p++;
        alen = (size_t)(p - aname);
        while (p < end && is_xml_ws(*p)) p++;
        if (p >= end || *p != '=')
        {
            if (p < end && (*p == '>' || *p == '/')) continue;
            return FALSE;
        }
        p++;
        while (p < end && is_xml_ws(*p)) p++;
        if (p >= end || (*p != '"' && *p != '\'')) return FALSE;
        q = *p++;
        vstart = p;
        while (p < end && *p != q) p++;
        if (p >= end) return FALSE;

        xml_local_name(aname, alen, &aloc, &alloc_len);
        if (acount < MAX_TAG_ATTRS)
        {
            attrs[acount].local_name = aloc;
            attrs[acount].local_len = alloc_len;
            attrs[acount].value = vstart;
            attrs[acount].value_len = (size_t)(p - vstart);
            acount++;
        }
        p++; /* skip closing quote */
    }

    *pp = p;
    *attr_count_out = acount;
    *self_closing_out = self_closing;
    return TRUE;
}

static BOOL skip_special_tag(const WCHAR **pp, const WCHAR *end)
{
    const WCHAR *p = *pp;
    if (*p == '!')
    {
        if (end - p >= 3 && p[1] == '-' && p[2] == '-')
        {
            p += 3;
            while (end - p >= 3 && !(p[0] == '-' && p[1] == '-' && p[2] == '>')) p++;
            if (end - p < 3) return FALSE;
            *pp = p + 3;
            return TRUE;
        }
        if (end - p >= 8 && !wcsncmp(p + 1, L"[CDATA[", 7))
        {
            p += 8;
            while (end - p >= 3 && !(p[0] == ']' && p[1] == ']' && p[2] == '>')) p++;
            if (end - p < 3) return FALSE;
            *pp = p + 3;
            return TRUE;
        }
        while (p < end && *p != '>') p++;
        if (p >= end) return FALSE;
        *pp = p + 1;
        return TRUE;
    }
    if (*p == '?')
    {
        p++;
        while (end - p >= 2 && !(p[0] == '?' && p[1] == '>')) p++;
        if (end - p < 2) return FALSE;
        *pp = p + 2;
        return TRUE;
    }
    return FALSE;
}

void msix_free_bundle_manifest(struct bundle_manifest *bm)
{
    size_t i;
    if (!bm) return;
    free(bm->name);
    free(bm->publisher);
    free(bm->version);
    for (i = 0; i < bm->package_count; i++)
    {
        free(bm->packages[i].type);
        free(bm->packages[i].version);
        free(bm->packages[i].arch_str);
        free(bm->packages[i].filename);
        free(bm->packages[i].resource_id);
        free(bm->packages[i].first_language);
    }
    free(bm->packages);
    memset(bm, 0, sizeof(*bm));
}

HRESULT msix_parse_bundle_manifest(const BYTE *raw, size_t raw_size, struct bundle_manifest *out)
{
    size_t xml_len = 0;
    WCHAR *xml;
    const WCHAR *p, *end;
    const WCHAR *stack_name[MAX_XML_DEPTH];
    size_t stack_len[MAX_XML_DEPTH];
    int depth = 0;
    int cur_pkg_idx = -1;

    memset(out, 0, sizeof(*out));
    xml = bytes_to_wide_xml(raw, raw_size, &xml_len);
    if (!xml) return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    p = xml;
    end = xml + xml_len;

    while (p < end)
    {
        while (p < end && *p != '<') p++;
        if (p >= end) break;
        p++;
        if (p >= end) break;

        if (*p == '!' || *p == '?')
        {
            if (!skip_special_tag(&p, end)) goto bad;
            continue;
        }
        if (*p == '/')
        {
            p++;
            while (p < end && *p != '>') p++;
            if (p >= end) goto bad;
            p++;
            if (depth > 0)
            {
                if (depth == 3 && xml_eq(stack_name[2], stack_len[2], L"Package"))
                    cur_pkg_idx = -1;
                depth--;
            }
            continue;
        }

        {
            const WCHAR *local = NULL;
            size_t local_len = 0, acount = 0;
            struct xml_attr attrs[MAX_TAG_ATTRS];
            BOOL self_closing = FALSE;

            if (!parse_open_tag(&p, end, &local, &local_len, attrs, &acount, &self_closing))
                goto bad;

            if (depth == 1 && xml_eq(stack_name[0], stack_len[0], L"Bundle") &&
                xml_eq(local, local_len, L"Identity"))
            {
                free(out->name);      out->name      = find_attr_dup(attrs, acount, L"Name");
                free(out->publisher); out->publisher = find_attr_dup(attrs, acount, L"Publisher");
                free(out->version);   out->version   = find_attr_dup(attrs, acount, L"Version");
            }
            else if (depth == 2 && xml_eq(stack_name[0], stack_len[0], L"Bundle") &&
                     xml_eq(stack_name[1], stack_len[1], L"Packages") &&
                     xml_eq(local, local_len, L"Package") &&
                     out->package_count < MSIX_MAX_BUNDLE_PACKAGES)
            {
                struct bundle_package_item *arr = realloc(out->packages,
                    (out->package_count + 1) * sizeof(*arr));
                if (!arr) { free(xml); msix_free_bundle_manifest(out); return E_OUTOFMEMORY; }
                out->packages = arr;
                {
                    struct bundle_package_item *item = &out->packages[out->package_count];
                    WCHAR *off_s, *sz_s;
                    memset(item, 0, sizeof(*item));
                    item->type        = find_attr_dup(attrs, acount, L"Type");
                    item->version     = find_attr_dup(attrs, acount, L"Version");
                    item->arch_str    = find_attr_dup(attrs, acount, L"Architecture");
                    item->arch        = msix_arch_from_string(item->arch_str);
                    item->filename    = find_attr_dup(attrs, acount, L"FileName");
                    item->resource_id = find_attr_dup(attrs, acount, L"ResourceId");
                    if ((off_s = find_attr_dup(attrs, acount, L"Offset")))
                    {
                        item->offset = wcstoull(off_s, NULL, 10);
                        free(off_s);
                    }
                    if ((sz_s = find_attr_dup(attrs, acount, L"Size")))
                    {
                        item->size = wcstoull(sz_s, NULL, 10);
                        free(sz_s);
                    }
                    cur_pkg_idx = self_closing ? -1 : (int)out->package_count;
                    out->package_count++;
                }
            }
            else if (cur_pkg_idx >= 0 && depth == 4 &&
                     xml_eq(stack_name[3], stack_len[3], L"Resources") &&
                     xml_eq(local, local_len, L"Resource"))
            {
                struct bundle_package_item *item = &out->packages[cur_pkg_idx];
                WCHAR *lang = find_attr_dup(attrs, acount, L"Language");
                WCHAR *scale = find_attr_dup(attrs, acount, L"Scale");
                if (lang)
                {
                    if (!item->first_language)
                        item->first_language = wcsdup(lang);
                    if (!wcsicmp(lang, L"en-US") || !wcsicmp(lang, L"en"))
                        item->has_en_us = TRUE;
                    free(lang);
                }
                if (scale)
                {
                    item->has_scale = TRUE;
                    free(scale);
                }
            }

            if (!self_closing && depth < MAX_XML_DEPTH)
            {
                stack_name[depth] = local;
                stack_len[depth]  = local_len;
                depth++;
            }
        }
    }

    free(xml);
    if (!out->name || out->package_count == 0)
    {
        msix_free_bundle_manifest(out);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }
    return S_OK;

bad:
    free(xml);
    msix_free_bundle_manifest(out);
    return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
}

void msix_free_appx_manifest(struct appx_manifest *am)
{
    size_t i, j;
    if (!am) return;
    free(am->name);
    free(am->publisher);
    free(am->version_str);
    free(am->arch_str);
    free(am->resource_id);
    free(am->display_name);
    free(am->publisher_display_name);
    free(am->description);
    free(am->logo);

    for (i = 0; i < am->app_count; i++)
    {
        free(am->apps[i].id);
        free(am->apps[i].executable);
        free(am->apps[i].entry_point);
        free(am->apps[i].display_name);
        free(am->apps[i].description);
        free(am->apps[i].logo);
        for (j = 0; j < am->apps[i].protocol_count; j++)
            free(am->apps[i].protocols[j]);
        for (j = 0; j < am->apps[i].file_type_count; j++)
            free(am->apps[i].file_types[j]);
        for (j = 0; j < am->apps[i].alias_count; j++)
            free(am->apps[i].aliases[j]);
    }
    for (i = 0; i < am->dep_count; i++)
    {
        free(am->deps[i].name);
        free(am->deps[i].min_version);
        free(am->deps[i].publisher);
    }
    for (i = 0; i < am->com_class_count; i++)
    {
        free(am->com_classes[i].clsid);
        free(am->com_classes[i].executable);
        free(am->com_classes[i].arguments);
        free(am->com_classes[i].display_name);
    }
    for (i = 0; i < am->proxy_stub_count; i++)
    {
        free(am->proxy_stubs[i].clsid);
        free(am->proxy_stubs[i].path);
    }
    for (i = 0; i < am->proxy_iface_count; i++)
    {
        free(am->proxy_ifaces[i].iid);
        free(am->proxy_ifaces[i].clsid);
        free(am->proxy_ifaces[i].name);
    }
    for (i = 0; i < am->service_count; i++)
    {
        free(am->services[i].name);
        free(am->services[i].executable);
        free(am->services[i].arguments);
        free(am->services[i].startup_type);
        free(am->services[i].start_account);
        free(am->services[i].display_name);
    }
    memset(am, 0, sizeof(*am));
}

HRESULT msix_parse_appx_manifest(const BYTE *raw, size_t raw_size, struct appx_manifest *out)
{
    size_t xml_len = 0;
    WCHAR *xml;
    const WCHAR *p, *end;
    const WCHAR *stack_name[MAX_XML_DEPTH];
    size_t stack_len[MAX_XML_DEPTH];
    int depth = 0;
    int cur_app = -1;
    int cur_proxy_stub = -1;
    WCHAR *cur_exe_server = NULL;
    WCHAR *cur_exe_server_args = NULL;
    WCHAR *cur_service_exe = NULL;
    const WCHAR *text_start = NULL;

    memset(out, 0, sizeof(*out));
    out->arch = PROCESSOR_ARCHITECTURE_NEUTRAL;

    xml = bytes_to_wide_xml(raw, raw_size, &xml_len);
    if (!xml) return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    p = xml;
    end = xml + xml_len;

    while (p < end)
    {
        const WCHAR *lt = p;
        while (lt < end && *lt != '<') lt++;

        if (lt >= end) break;
        p = lt + 1;
        if (p >= end) break;

        if (*p == '!' || *p == '?')
        {
            if (!skip_special_tag(&p, end)) goto bad;
            continue;
        }

        if (*p == '/')
        {
            /* Capture text content of leaf elements before popping */
            if (text_start && lt >= text_start && depth >= 2)
            {
                size_t tlen = (size_t)(lt - text_start);
                if (depth == 3 && xml_eq(stack_name[0], stack_len[0], L"Package") &&
                    xml_eq(stack_name[1], stack_len[1], L"Properties"))
                {
                    if (xml_eq(stack_name[2], stack_len[2], L"DisplayName"))
                    {
                        free(out->display_name);
                        out->display_name = xml_unescape_trimmed_dup(text_start, tlen);
                    }
                    else if (xml_eq(stack_name[2], stack_len[2], L"PublisherDisplayName"))
                    {
                        free(out->publisher_display_name);
                        out->publisher_display_name = xml_unescape_trimmed_dup(text_start, tlen);
                    }
                    else if (xml_eq(stack_name[2], stack_len[2], L"Description"))
                    {
                        free(out->description);
                        out->description = xml_unescape_trimmed_dup(text_start, tlen);
                    }
                    else if (xml_eq(stack_name[2], stack_len[2], L"Logo"))
                    {
                        free(out->logo);
                        out->logo = xml_unescape_trimmed_dup(text_start, tlen);
                    }
                    else if (xml_eq(stack_name[2], stack_len[2], L"Framework"))
                    {
                        WCHAR *v = xml_unescape_trimmed_dup(text_start, tlen);
                        out->is_framework = (v && !wcsicmp(v, L"true"));
                        free(v);
                    }
                    else if (xml_eq(stack_name[2], stack_len[2], L"ResourcePackage"))
                    {
                        WCHAR *v = xml_unescape_trimmed_dup(text_start, tlen);
                        out->is_resource_package = (v && !wcsicmp(v, L"true"));
                        free(v);
                    }
                }
                else if (cur_app >= 0 && xml_eq(stack_name[depth - 1], stack_len[depth - 1], L"FileType"))
                {
                    struct appx_application *app = &out->apps[cur_app];
                    if (app->file_type_count < MSIX_MAX_FILE_TYPES)
                    {
                        WCHAR *ft = xml_unescape_trimmed_dup(text_start, tlen);
                        if (ft && ft[0] == '.')
                            app->file_types[app->file_type_count++] = ft;
                        else
                            free(ft);
                    }
                }
                else if (cur_proxy_stub >= 0 && xml_eq(stack_name[depth - 1], stack_len[depth - 1], L"Path"))
                {
                    WCHAR *ps_path = xml_unescape_trimmed_dup(text_start, tlen);
                    if (ps_path && ps_path[0])
                    {
                        free(out->proxy_stubs[cur_proxy_stub].path);
                        out->proxy_stubs[cur_proxy_stub].path = ps_path;
                    }
                    else
                    {
                        free(ps_path);
                    }
                }
            }
            text_start = NULL;

            p++;
            while (p < end && *p != '>') p++;
            if (p >= end) goto bad;
            p++;
            if (depth > 0)
            {
                if (depth == 3 && xml_eq(stack_name[2], stack_len[2], L"Application"))
                    cur_app = -1;
                if (xml_eq(stack_name[depth - 1], stack_len[depth - 1], L"ExeServer"))
                {
                    free(cur_exe_server);
                    free(cur_exe_server_args);
                    cur_exe_server = NULL;
                    cur_exe_server_args = NULL;
                }
                if (xml_eq(stack_name[depth - 1], stack_len[depth - 1], L"ProxyStub"))
                    cur_proxy_stub = -1;
                if (xml_eq(stack_name[depth - 1], stack_len[depth - 1], L"Extension"))
                {
                    free(cur_service_exe);
                    cur_service_exe = NULL;
                }
                depth--;
            }
            continue;
        }

        {
            const WCHAR *local = NULL;
            size_t local_len = 0, acount = 0;
            struct xml_attr attrs[MAX_TAG_ATTRS];
            BOOL self_closing = FALSE;

            if (!parse_open_tag(&p, end, &local, &local_len, attrs, &acount, &self_closing))
                goto bad;

            if (depth == 1 && xml_eq(stack_name[0], stack_len[0], L"Package") &&
                xml_eq(local, local_len, L"Identity"))
            {
                free(out->name);        out->name        = find_attr_dup(attrs, acount, L"Name");
                free(out->publisher);   out->publisher   = find_attr_dup(attrs, acount, L"Publisher");
                free(out->version_str); out->version_str = find_attr_dup(attrs, acount, L"Version");
                free(out->arch_str);    out->arch_str    = find_attr_dup(attrs, acount, L"ProcessorArchitecture");
                free(out->resource_id); out->resource_id = find_attr_dup(attrs, acount, L"ResourceId");
                out->arch = msix_arch_from_string(out->arch_str);
                if (out->version_str)
                    msix_parse_version(out->version_str, &out->version);
            }
            else if (depth == 2 && xml_eq(stack_name[0], stack_len[0], L"Package") &&
                     xml_eq(stack_name[1], stack_len[1], L"Dependencies") &&
                     xml_eq(local, local_len, L"PackageDependency") &&
                     out->dep_count < MSIX_MAX_DEPENDENCIES)
            {
                struct appx_dependency *dep = &out->deps[out->dep_count++];
                dep->name        = find_attr_dup(attrs, acount, L"Name");
                dep->min_version = find_attr_dup(attrs, acount, L"MinVersion");
                dep->publisher   = find_attr_dup(attrs, acount, L"Publisher");
            }
            else if (depth == 2 && xml_eq(stack_name[0], stack_len[0], L"Package") &&
                     xml_eq(stack_name[1], stack_len[1], L"Applications") &&
                     xml_eq(local, local_len, L"Application") &&
                     out->app_count < MSIX_MAX_APPLICATIONS)
            {
                struct appx_application *app = &out->apps[out->app_count];
                memset(app, 0, sizeof(*app));
                app->id          = find_attr_dup(attrs, acount, L"Id");
                app->executable  = find_attr_dup(attrs, acount, L"Executable");
                app->entry_point = find_attr_dup(attrs, acount, L"EntryPoint");
                cur_app = self_closing ? -1 : (int)out->app_count;
                out->app_count++;
            }
            else if (xml_eq(local, local_len, L"ExeServer"))
            {
                free(cur_exe_server);
                free(cur_exe_server_args);
                cur_exe_server = find_attr_dup(attrs, acount, L"Executable");
                cur_exe_server_args = find_attr_dup(attrs, acount, L"Arguments");
                if (!cur_exe_server && cur_app >= 0 && out->apps[cur_app].executable)
                    cur_exe_server = wcsdup(out->apps[cur_app].executable);
                if (self_closing)
                {
                    free(cur_exe_server);
                    free(cur_exe_server_args);
                    cur_exe_server = NULL;
                    cur_exe_server_args = NULL;
                }
            }
            else if (cur_exe_server && xml_eq(local, local_len, L"Class") &&
                     out->com_class_count < MSIX_MAX_COM_CLASSES)
            {
                WCHAR *cid = find_attr_dup(attrs, acount, L"Id");
                if (!cid) cid = find_attr_dup(attrs, acount, L"ClassId");
                if (cid && cid[0])
                {
                    struct appx_com_class *cc = &out->com_classes[out->com_class_count++];
                    cc->clsid        = cid;
                    cc->executable   = wcsdup(cur_exe_server);
                    cc->arguments    = cur_exe_server_args ? wcsdup(cur_exe_server_args) : NULL;
                    cc->display_name = find_attr_dup(attrs, acount, L"DisplayName");
                }
                else
                {
                    free(cid);
                }
            }
            else if (xml_eq(local, local_len, L"ProxyStub") &&
                     out->proxy_stub_count < MSIX_MAX_PROXY_STUBS)
            {
                WCHAR *cid = find_attr_dup(attrs, acount, L"ClassId");
                if (!cid) cid = find_attr_dup(attrs, acount, L"Id");
                if (cid && cid[0])
                {
                    struct appx_proxy_stub *ps = &out->proxy_stubs[out->proxy_stub_count];
                    ps->clsid = cid;
                    ps->path  = find_attr_dup(attrs, acount, L"Path");
                    cur_proxy_stub = self_closing ? -1 : (int)out->proxy_stub_count;
                    out->proxy_stub_count++;
                }
                else
                {
                    free(cid);
                }
            }
            else if (cur_proxy_stub >= 0 && xml_eq(local, local_len, L"Interface") &&
                     out->proxy_iface_count < MSIX_MAX_PROXY_IFACES)
            {
                WCHAR *iid = find_attr_dup(attrs, acount, L"InterfaceId");
                if (!iid) iid = find_attr_dup(attrs, acount, L"Id");
                if (iid && iid[0] && out->proxy_stubs[cur_proxy_stub].clsid)
                {
                    struct appx_proxy_iface *pi = &out->proxy_ifaces[out->proxy_iface_count++];
                    pi->iid   = iid;
                    pi->clsid = wcsdup(out->proxy_stubs[cur_proxy_stub].clsid);
                    pi->name  = find_attr_dup(attrs, acount, L"Name");
                }
                else
                {
                    free(iid);
                }
            }
            else if (xml_eq(local, local_len, L"Extension"))
            {
                WCHAR *cat = find_attr_dup(attrs, acount, L"Category");
                if (cat && !wcsicmp(cat, L"windows.service"))
                {
                    free(cur_service_exe);
                    cur_service_exe = find_attr_dup(attrs, acount, L"Executable");
                    if (!cur_service_exe && cur_app >= 0 && out->apps[cur_app].executable)
                        cur_service_exe = wcsdup(out->apps[cur_app].executable);
                    if (self_closing)
                    {
                        free(cur_service_exe);
                        cur_service_exe = NULL;
                    }
                }
                free(cat);
            }
            else if (cur_service_exe && xml_eq(local, local_len, L"Service") &&
                     out->service_count < MSIX_MAX_SERVICES)
            {
                WCHAR *sname = find_attr_dup(attrs, acount, L"Name");
                if (sname && sname[0])
                {
                    struct appx_service *svc = &out->services[out->service_count++];
                    svc->name          = sname;
                    svc->executable    = wcsdup(cur_service_exe);
                    svc->arguments     = find_attr_dup(attrs, acount, L"Arguments");
                    svc->startup_type  = find_attr_dup(attrs, acount, L"StartupType");
                    svc->start_account = find_attr_dup(attrs, acount, L"StartAccount");
                    svc->display_name  = find_attr_dup(attrs, acount, L"DisplayName");
                }
                else
                {
                    free(sname);
                }
            }
            else if (cur_app >= 0)
            {
                struct appx_application *app = &out->apps[cur_app];
                if (xml_eq(local, local_len, L"VisualElements"))
                {
                    WCHAR *ale;
                    if (!app->display_name) app->display_name = find_attr_dup(attrs, acount, L"DisplayName");
                    if (!app->description)  app->description  = find_attr_dup(attrs, acount, L"Description");
                    if (!app->logo)         app->logo         = find_attr_dup(attrs, acount, L"Square44x44Logo");
                    if (!app->logo)         app->logo         = find_attr_dup(attrs, acount, L"Square150x150Logo");
                    if (!app->logo)         app->logo         = find_attr_dup(attrs, acount, L"Square30x30Logo");
                    if (!app->logo)         app->logo         = find_attr_dup(attrs, acount, L"Logo");
                    if (!app->logo)         app->logo         = find_attr_dup(attrs, acount, L"SmallLogo");
                    if ((ale = find_attr_dup(attrs, acount, L"AppListEntry")))
                    {
                        if (!wcsicmp(ale, L"none"))
                            app->hide_in_app_list = TRUE;
                        free(ale);
                    }
                }
                else if (xml_eq(local, local_len, L"Protocol") && app->protocol_count < MSIX_MAX_PROTOCOLS)
                {
                    WCHAR *pname = find_attr_dup(attrs, acount, L"Name");
                    if (pname && pname[0])
                        app->protocols[app->protocol_count++] = pname;
                    else
                        free(pname);
                }
                else if (xml_eq(local, local_len, L"ExecutionAlias") && app->alias_count < MSIX_MAX_ALIASES)
                {
                    WCHAR *alias = find_attr_dup(attrs, acount, L"Alias");
                    if (alias && alias[0])
                        app->aliases[app->alias_count++] = alias;
                    else
                        free(alias);
                }
            }

            if (!self_closing && depth < MAX_XML_DEPTH)
            {
                stack_name[depth] = local;
                stack_len[depth]  = local_len;
                depth++;
                text_start = p;
            }
            else
            {
                text_start = NULL;
            }
        }
    }

    free(cur_exe_server);
    free(cur_exe_server_args);
    free(cur_service_exe);
    free(xml);
    if (!out->name || !out->publisher || !out->version_str)
    {
        msix_free_appx_manifest(out);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }
    return S_OK;

bad:
    free(cur_exe_server);
    free(cur_exe_server_args);
    free(cur_service_exe);
    free(xml);
    msix_free_appx_manifest(out);
    return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
}

static int arch_priority(UINT32 pkg_arch, UINT32 target_arch, BOOL exact_arch)
{
    if (pkg_arch == target_arch) return 100;
    if (exact_arch) return -1;

    switch (target_arch)
    {
    case PROCESSOR_ARCHITECTURE_AMD64:
        if (pkg_arch == PROCESSOR_ARCHITECTURE_INTEL)   return 80;
        if (pkg_arch == PROCESSOR_ARCHITECTURE_NEUTRAL) return 50;
        return -1;
    case PROCESSOR_ARCHITECTURE_INTEL:
        if (pkg_arch == PROCESSOR_ARCHITECTURE_NEUTRAL) return 50;
        return -1;
    case PROCESSOR_ARCHITECTURE_ARM64:
        if (pkg_arch == PROCESSOR_ARCHITECTURE_AMD64)   return 85;
        if (pkg_arch == PROCESSOR_ARCHITECTURE_INTEL)   return 75;
        if (pkg_arch == PROCESSOR_ARCHITECTURE_ARM)     return 70;
        if (pkg_arch == PROCESSOR_ARCHITECTURE_NEUTRAL) return 50;
        return -1;
    case PROCESSOR_ARCHITECTURE_ARM:
        if (pkg_arch == PROCESSOR_ARCHITECTURE_NEUTRAL) return 50;
        return -1;
    default:
        if (pkg_arch == PROCESSOR_ARCHITECTURE_NEUTRAL) return 50;
        return -1;
    }
}

int msix_select_bundle_app(const struct bundle_manifest *bm, UINT32 target_arch, BOOL exact_arch)
{
    int best_idx = -1;
    int best_prio = -1;
    size_t i;

    if (!bm) return -1;
    for (i = 0; i < bm->package_count; i++)
    {
        const struct bundle_package_item *item = &bm->packages[i];
        int prio;

        if (!item->type || wcsicmp(item->type, L"application")) continue;
        if (!item->filename || !item->filename[0]) continue;

        prio = arch_priority(item->arch, target_arch, exact_arch);
        if (prio > best_prio)
        {
            best_prio = prio;
            best_idx = (int)i;
        }
    }
    return best_idx;
}
