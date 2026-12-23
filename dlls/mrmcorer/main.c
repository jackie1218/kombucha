/*
 * WinRT Modern Resource Technology (mrmcorer.dll) entry points and C exports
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

#include "initguid.h"
#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mrmcorer);

LONG mrm_module_ref = 0;

struct queue_entry
{
    LONG ref;
    WCHAR *package_full_name;
    struct mrm_store store;
};

static void queue_entry_release(struct queue_entry *entry)
{
    if (!entry) return;
    if (InterlockedDecrement(&entry->ref) == 0)
    {
        mrm_store_destroy(&entry->store);
        free(entry->package_full_name);
        free(entry);
    }
}

static SRWLOCK queue_lock = SRWLOCK_INIT;
static struct queue_entry **queue_entries = NULL;
static UINT32 queue_count = 0;
static UINT32 queue_cap = 0;
static UINT32 queue_global_flags = 0;

static INIT_ONCE process_store_once = INIT_ONCE_STATIC_INIT;
static struct mrm_store process_store;

/* Minimal bounded XML attribute / element text extractor for AppxManifest.xml */
static char *read_file_utf8(const WCHAR *path, DWORD *out_size)
{
    HANDLE file;
    LARGE_INTEGER li;
    DWORD read = 0;
    char *buf;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return NULL;

    if (!GetFileSizeEx(file, &li) || li.QuadPart <= 0 || li.QuadPart > 4 * 1024 * 1024)
    {
        CloseHandle(file);
        return NULL;
    }

    buf = malloc((size_t)li.QuadPart + 1);
    if (!buf)
    {
        CloseHandle(file);
        return NULL;
    }

    if (!ReadFile(file, buf, (DWORD)li.QuadPart, &read, NULL))
    {
        free(buf);
        CloseHandle(file);
        return NULL;
    }
    CloseHandle(file);

    buf[read] = '\0';
    if (out_size) *out_size = read;
    return buf;
}

static BOOL xml_is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static BOOL xml_is_name_char(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':';
}

/* Strip namespace prefix (e.g. "uap:VisualElements" -> "VisualElements") */
static const char *xml_local_name(const char *name, size_t len, size_t *out_len)
{
    const char *colon = memchr(name, ':', len);
    if (colon)
    {
        *out_len = len - (size_t)(colon - name) - 1;
        return colon + 1;
    }
    *out_len = len;
    return name;
}

static BOOL xml_decode_to_wide(const char *src, size_t src_len, WCHAR *dst, UINT32 dst_cap)
{
    char *tmp;
    size_t i = 0, o = 0;
    int wlen;

    if (!dst || !dst_cap) return FALSE;
    dst[0] = 0;
    if (!src || !src_len) return TRUE;

    tmp = malloc(src_len + 1);
    if (!tmp) return FALSE;

    while (i < src_len)
    {
        if (src[i] == '&')
        {
            if (src_len - i >= 4 && !memcmp(src + i, "&lt;", 4))
            {
                tmp[o++] = '<';
                i += 4;
                continue;
            }
            if (src_len - i >= 4 && !memcmp(src + i, "&gt;", 4))
            {
                tmp[o++] = '>';
                i += 4;
                continue;
            }
            if (src_len - i >= 5 && !memcmp(src + i, "&amp;", 5))
            {
                tmp[o++] = '&';
                i += 5;
                continue;
            }
            if (src_len - i >= 6 && !memcmp(src + i, "&quot;", 6))
            {
                tmp[o++] = '"';
                i += 6;
                continue;
            }
            if (src_len - i >= 6 && !memcmp(src + i, "&apos;", 6))
            {
                tmp[o++] = '\'';
                i += 6;
                continue;
            }
        }
        tmp[o++] = src[i++];
    }
    tmp[o] = '\0';

    wlen = MultiByteToWideChar(CP_UTF8, 0, tmp, (int)o, dst, (int)(dst_cap - 1));
    free(tmp);
    if (wlen < 0 || (o > 0 && wlen == 0)) return FALSE;
    dst[wlen] = 0;
    return TRUE;
}

static BOOL xml_extract_attr(const char *tag_start, const char *tag_end,
                             const char *attr_name, WCHAR *out_buf, UINT32 out_cap)
{
    size_t attr_len = strlen(attr_name);
    const char *p = tag_start;

    while (p < tag_end && !xml_is_space(*p)) p++;

    while (p < tag_end)
    {
        const char *name_s, *val_s, *val_e, *local;
        size_t name_l, local_l;
        char quote;

        while (p < tag_end && xml_is_space(*p)) p++;
        if (p >= tag_end || *p == '/' || *p == '>') break;

        name_s = p;
        while (p < tag_end && xml_is_name_char(*p)) p++;
        name_l = (size_t)(p - name_s);
        while (p < tag_end && xml_is_space(*p)) p++;
        if (p >= tag_end || *p != '=') continue;
        p++;
        while (p < tag_end && xml_is_space(*p)) p++;
        if (p >= tag_end || (*p != '"' && *p != '\'')) break;
        quote = *p++;
        val_s = p;
        while (p < tag_end && *p != quote) p++;
        val_e = p;
        if (p < tag_end) p++;

        local = xml_local_name(name_s, name_l, &local_l);
        if (local_l == attr_len && !memcmp(local, attr_name, attr_len))
            return xml_decode_to_wide(val_s, (size_t)(val_e - val_s), out_buf, out_cap);
    }
    return FALSE;
}

static BOOL xml_find_tag(const char *xml, const char *end, const char *tag_name,
                         const char **out_open_s, const char **out_open_e,
                         const char **out_inner_s, const char **out_inner_e)
{
    size_t target_len = strlen(tag_name);
    const char *p = xml;

    while (p < end)
    {
        const char *lt = memchr(p, '<', (size_t)(end - p));
        const char *gt, *name_s, *local;
        size_t name_l, local_l;
        BOOL self_closing = FALSE;

        if (!lt) return FALSE;
        p = lt + 1;
        if (p >= end) return FALSE;

        /* Skip comments and processing instructions */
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

        name_s = p;
        while (p < end && xml_is_name_char(*p)) p++;
        name_l = (size_t)(p - name_s);

        /* Find closing '>' respecting quoted attributes */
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
        if (gt > name_s && *(gt - 1) == '/') self_closing = TRUE;

        local = xml_local_name(name_s, name_l, &local_l);
        if (local_l == target_len && !memcmp(local, tag_name, target_len))
        {
            if (out_open_s) *out_open_s = name_s;
            if (out_open_e) *out_open_e = gt;
            if (out_inner_s && out_inner_e)
            {
                if (self_closing)
                {
                    *out_inner_s = gt;
                    *out_inner_e = gt;
                }
                else
                {
                    const char *q = gt + 1;
                    *out_inner_s = q;
                    *out_inner_e = gt + 1;
                    while (q < end)
                    {
                        const char *clt = memchr(q, '<', (size_t)(end - q));
                        if (!clt) break;
                        if (clt + 1 < end && clt[1] == '/')
                        {
                            const char *cn = clt + 2;
                            const char *ce = cn;
                            const char *cloc;
                            size_t cloc_l;
                            while (ce < end && xml_is_name_char(*ce)) ce++;
                            cloc = xml_local_name(cn, (size_t)(ce - cn), &cloc_l);
                            if (cloc_l == target_len && !memcmp(cloc, tag_name, target_len))
                            {
                                *out_inner_e = clt;
                                break;
                            }
                        }
                        q = clt + 1;
                    }
                }
            }
            return TRUE;
        }
        p = gt + 1;
    }
    return FALSE;
}

static BOOL discover_manifest_path(WCHAR *manifest_path, UINT32 cap, WCHAR *pkg_root, UINT32 root_cap)
{
    WCHAR buf[MAX_PATH];
    DWORD len;
    WCHAR *slash;

    len = GetEnvironmentVariableW(L"WINE_APPX_MANIFEST", buf, ARRAY_SIZE(buf));
    if (len > 0 && len < ARRAY_SIZE(buf) && GetFileAttributesW(buf) != INVALID_FILE_ATTRIBUTES)
    {
        if (manifest_path && cap > len) wcscpy(manifest_path, buf);
        if (pkg_root && root_cap)
        {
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
        }
        return TRUE;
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
            if (manifest_path && wcslen(cand) < cap) wcscpy(manifest_path, cand);
            if (pkg_root && wcslen(buf) < root_cap) wcscpy(pkg_root, buf);
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL parse_identity_from_manifest(const WCHAR *manifest_path,
                                         WCHAR *pkg_full_name, UINT32 full_cap,
                                         WCHAR *pkg_name, UINT32 name_cap)
{
    DWORD size = 0;
    char *xml = read_file_utf8(manifest_path, &size);
    const char *open_s, *open_e;
    WCHAR name[64] = {0}, publisher[256] = {0}, version_s[64] = {0}, arch_s[32] = {0}, res_id[64] = {0};
    PACKAGE_ID pid;
    UINT32 maj = 0, min = 0, bld = 0, rev = 0;
    UINT32 full_len;

    if (!xml) return FALSE;

    if (!xml_find_tag(xml, xml + size, "Identity", &open_s, &open_e, NULL, NULL))
    {
        free(xml);
        return FALSE;
    }

    xml_extract_attr(open_s, open_e, "Name", name, ARRAY_SIZE(name));
    xml_extract_attr(open_s, open_e, "Publisher", publisher, ARRAY_SIZE(publisher));
    xml_extract_attr(open_s, open_e, "Version", version_s, ARRAY_SIZE(version_s));
    xml_extract_attr(open_s, open_e, "ProcessorArchitecture", arch_s, ARRAY_SIZE(arch_s));
    xml_extract_attr(open_s, open_e, "ResourceId", res_id, ARRAY_SIZE(res_id));
    free(xml);

    if (!name[0] || !publisher[0]) return FALSE;
    if (pkg_name && name_cap)
        lstrcpynW(pkg_name, name, name_cap);

    swscanf(version_s, L"%u.%u.%u.%u", &maj, &min, &bld, &rev);
    memset(&pid, 0, sizeof(pid));
    pid.name = name;
    pid.publisher = publisher;
    pid.resourceId = res_id[0] ? res_id : NULL;
    pid.version.Major = (UINT16)maj;
    pid.version.Minor = (UINT16)min;
    pid.version.Build = (UINT16)bld;
    pid.version.Revision = (UINT16)rev;

    if (!_wcsicmp(arch_s, L"x86")) pid.processorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
    else if (!_wcsicmp(arch_s, L"x64")) pid.processorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
    else if (!_wcsicmp(arch_s, L"arm")) pid.processorArchitecture = PROCESSOR_ARCHITECTURE_ARM;
    else if (!_wcsicmp(arch_s, L"arm64")) pid.processorArchitecture = PROCESSOR_ARCHITECTURE_ARM64;
    else pid.processorArchitecture = PROCESSOR_ARCHITECTURE_NEUTRAL;

    if (pkg_full_name && full_cap)
    {
        full_len = full_cap;
        if (PackageFullNameFromId(&pid, &full_len, pkg_full_name) != ERROR_SUCCESS)
            pkg_full_name[0] = 0;
    }
    return TRUE;
}

BOOL mrm_get_current_package_info_helper(WCHAR *pkg_root, UINT32 pkg_root_cap,
                                         WCHAR *pkg_full_name, UINT32 full_cap,
                                         WCHAR *pkg_name, UINT32 name_cap)
{
    UINT32 len;
    LONG ret;

    if (pkg_root && pkg_root_cap) pkg_root[0] = 0;
    if (pkg_full_name && full_cap) pkg_full_name[0] = 0;
    if (pkg_name && name_cap) pkg_name[0] = 0;

    len = full_cap ? full_cap : 1;
    if (pkg_full_name && full_cap)
        ret = GetCurrentPackageFullName(&len, pkg_full_name);
    else
    {
        WCHAR tmp[PACKAGE_FULL_NAME_MAX_LENGTH + 1];
        len = ARRAY_SIZE(tmp);
        ret = GetCurrentPackageFullName(&len, tmp);
    }

    if (ret == ERROR_SUCCESS)
    {
        if (pkg_root && pkg_root_cap)
        {
            UINT32 rlen = pkg_root_cap;
            GetCurrentPackagePath(&rlen, pkg_root);
        }
        if (pkg_name && name_cap)
        {
            BYTE buf[1024];
            UINT32 blen = sizeof(buf);
            if (GetCurrentPackageId(&blen, buf) == ERROR_SUCCESS)
            {
                const PACKAGE_ID *pid = (const PACKAGE_ID *)buf;
                if (pid->name)
                    lstrcpynW(pkg_name, pid->name, name_cap);
            }
        }
        return TRUE;
    }

    /* Clean fallback: WINE_APPX_MANIFEST or adjacent AppxManifest.xml */
    {
        WCHAR manifest_path[MAX_PATH] = {0};
        WCHAR root_tmp[MAX_PATH] = {0};
        if (discover_manifest_path(manifest_path, ARRAY_SIZE(manifest_path),
                                   root_tmp, ARRAY_SIZE(root_tmp)))
        {
            if (pkg_root && pkg_root_cap)
                lstrcpynW(pkg_root, root_tmp, pkg_root_cap);
            parse_identity_from_manifest(manifest_path, pkg_full_name, full_cap, pkg_name, name_cap);
            return TRUE;
        }
    }
    return FALSE;
}

BOOL mrm_read_manifest_field(const WCHAR *pkg_root, INT32 scope, UINT32 property_id,
                             WCHAR *out_buf, UINT32 out_cap)
{
    WCHAR manifest_path[MAX_PATH];
    DWORD size = 0;
    char *xml;
    const char *sec_s, *sec_e, *open_s, *open_e, *in_s, *in_e;
    BOOL ok = FALSE;

    if (!pkg_root || !pkg_root[0] || !out_buf || !out_cap) return FALSE;
    out_buf[0] = 0;

    if (wcslen(pkg_root) + 20 >= ARRAY_SIZE(manifest_path)) return FALSE;
    swprintf(manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", pkg_root);

    xml = read_file_utf8(manifest_path, &size);
    if (!xml) return FALSE;

    if (scope == 1)
    {
        /* Package <Properties> element: 1=DisplayName, 2=PublisherDisplayName, 3=Description, 4=Logo */
        if (xml_find_tag(xml, xml + size, "Properties", NULL, NULL, &sec_s, &sec_e))
        {
            const char *tag = NULL;
            switch (property_id)
            {
            case 1: tag = "DisplayName"; break;
            case 2: tag = "PublisherDisplayName"; break;
            case 3: tag = "Description"; break;
            case 4: tag = "Logo"; break;
            default: break;
            }
            if (tag && xml_find_tag(sec_s, sec_e, tag, NULL, NULL, &in_s, &in_e))
                ok = xml_decode_to_wide(in_s, (size_t)(in_e - in_s), out_buf, out_cap);
        }
    }
    else
    {
        /* Application <VisualElements>: 1=DisplayName, 2=Description, 3=DefaultTile/@ShortName, 4=Square150x150Logo */
        if (property_id == 3)
        {
            if (xml_find_tag(xml, xml + size, "DefaultTile", &open_s, &open_e, NULL, NULL))
                ok = xml_extract_attr(open_s, open_e, "ShortName", out_buf, out_cap);
        }
        else
        {
            const char *attr = NULL;
            switch (property_id)
            {
            case 1: attr = "DisplayName"; break;
            case 2: attr = "Description"; break;
            case 4: attr = "Square150x150Logo"; break;
            default: break;
            }
            if (attr && xml_find_tag(xml, xml + size, "VisualElements", &open_s, &open_e, NULL, NULL))
                ok = xml_extract_attr(open_s, open_e, attr, out_buf, out_cap);
        }
    }

    free(xml);
    return ok && out_buf[0] != 0;
}

static void auto_load_package_pris(struct mrm_store *store, const WCHAR *pkg_root)
{
    WCHAR pattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE hfind;

    if (!pkg_root || !pkg_root[0]) return;
    if (wcslen(pkg_root) + 20 >= ARRAY_SIZE(pattern)) return;

    swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\resources.pri", pkg_root);
    if (GetFileAttributesW(pattern) != INVALID_FILE_ATTRIBUTES)
        mrm_store_load_file(store, pattern);

    /* Also load resource packs resources.*.pri if present */
    swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\resources.*.pri", pkg_root);
    hfind = FindFirstFileW(pattern, &fd);
    if (hfind != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            {
                WCHAR full[MAX_PATH];
                if (wcslen(pkg_root) + 1 + wcslen(fd.cFileName) < ARRAY_SIZE(full))
                {
                    swprintf(full, ARRAY_SIZE(full), L"%s\\%s", pkg_root, fd.cFileName);
                    mrm_store_load_file(store, full);
                }
            }
        } while (FindNextFileW(hfind, &fd));
        FindClose(hfind);
    }
}

static void auto_load_manifest_sibling_deps(struct mrm_store *store, const WCHAR *pkg_root)
{
    WCHAR manifest_path[MAX_PATH];
    WCHAR parent_dir[MAX_PATH];
    const WCHAR *slash;
    DWORD size = 0;
    char *xml;
    const char *deps_s, *deps_e, *cur;

    if (!pkg_root || !pkg_root[0]) return;
    if (wcslen(pkg_root) + 20 >= ARRAY_SIZE(manifest_path)) return;

    slash = wcsrchr(pkg_root, L'\\');
    if (!slash) slash = wcsrchr(pkg_root, L'/');
    if (!slash || slash == pkg_root) return;
    if ((size_t)(slash - pkg_root) >= ARRAY_SIZE(parent_dir)) return;
    memcpy(parent_dir, pkg_root, (size_t)(slash - pkg_root) * sizeof(WCHAR));
    parent_dir[slash - pkg_root] = 0;

    swprintf(manifest_path, ARRAY_SIZE(manifest_path), L"%s\\AppxManifest.xml", pkg_root);
    xml = read_file_utf8(manifest_path, &size);
    if (!xml) return;

    if (xml_find_tag(xml, xml + size, "Dependencies", NULL, NULL, &deps_s, &deps_e))
    {
        cur = deps_s;
        while (cur < deps_e)
        {
            const char *open_s, *open_e;
            WCHAR dep_name[128] = {0};
            WCHAR pattern[MAX_PATH];
            WIN32_FIND_DATAW fd;
            HANDLE hfind;

            if (!xml_find_tag(cur, deps_e, "PackageDependency", &open_s, &open_e, NULL, NULL))
                break;
            cur = open_e + 1;

            if (!xml_extract_attr(open_s, open_e, "Name", dep_name, ARRAY_SIZE(dep_name)) || !dep_name[0])
                continue;

            if (wcslen(parent_dir) + 1 + wcslen(dep_name) + 3 >= ARRAY_SIZE(pattern))
                continue;
            swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\%s_*", parent_dir, dep_name);
            hfind = FindFirstFileW(pattern, &fd);
            if (hfind != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    {
                        WCHAR dep_dir[MAX_PATH];
                        if (wcslen(parent_dir) + 1 + wcslen(fd.cFileName) < ARRAY_SIZE(dep_dir))
                        {
                            swprintf(dep_dir, ARRAY_SIZE(dep_dir), L"%s\\%s", parent_dir, fd.cFileName);
                            if (_wcsicmp(dep_dir, pkg_root))
                            {
                                mrm_store_register_package_root(store, dep_name, fd.cFileName, dep_dir);
                                auto_load_package_pris(store, dep_dir);
                            }
                        }
                    }
                } while (FindNextFileW(hfind, &fd));
                FindClose(hfind);
            }
        }
    }

    free(xml);
}

static void auto_load_dependency_pris(struct mrm_store *store, const WCHAR *main_pkg_root)
{
    UINT32 buf_len = 0, pkg_count = 0, i;
    DWORD flags = PACKAGE_FILTER_STATIC | PACKAGE_FILTER_DYNAMIC;
    LONG ret;
    BOOL loaded_from_graph = FALSE;

    ret = GetCurrentPackageInfo(flags, &buf_len, NULL, &pkg_count);
    if (ret == ERROR_INSUFFICIENT_BUFFER && buf_len > 0)
    {
        BYTE *buf = malloc(buf_len);
        if (buf)
        {
            if (GetCurrentPackageInfo(flags, &buf_len, buf, &pkg_count) == ERROR_SUCCESS && pkg_count > 0)
            {
                const PACKAGE_INFO *infos = (const PACKAGE_INFO *)buf;
                loaded_from_graph = TRUE;
                for (i = 0; i < pkg_count; i++)
                {
                    const WCHAR *dep_path = infos[i].path;
                    const WCHAR *dep_name = infos[i].packageId.name;
                    const WCHAR *dep_full = infos[i].packageFullName;
                    if (!dep_path || !dep_path[0]) continue;
                    mrm_store_register_package_root(store, dep_name, dep_full, dep_path);
                    if (!main_pkg_root || !main_pkg_root[0] || _wcsicmp(dep_path, main_pkg_root))
                        auto_load_package_pris(store, dep_path);
                }
            }
            free(buf);
        }
    }

    if (!loaded_from_graph && main_pkg_root && main_pkg_root[0])
        auto_load_manifest_sibling_deps(store, main_pkg_root);
}

static BOOL CALLBACK init_process_store(INIT_ONCE *once, void *param, void **ctx)
{
    WCHAR pkg_root[MAX_PATH] = {0};
    WCHAR pkg_full[PACKAGE_FULL_NAME_MAX_LENGTH + 1] = {0};
    WCHAR pkg_name[64] = {0};

    mrm_store_init(&process_store);
    if (mrm_get_current_package_info_helper(pkg_root, ARRAY_SIZE(pkg_root),
                                            pkg_full, ARRAY_SIZE(pkg_full),
                                            pkg_name, ARRAY_SIZE(pkg_name)))
    {
        if (pkg_name[0] && !process_store.primary_map_name)
            process_store.primary_map_name = wcsdup(pkg_name);
        if (pkg_root[0])
            mrm_store_register_package_root(&process_store, pkg_name, pkg_full, pkg_root);
        auto_load_package_pris(&process_store, pkg_root);
        auto_load_dependency_pris(&process_store, pkg_root);
    }
    return TRUE;
}

struct mrm_store *mrm_get_process_store(void)
{
    InitOnceExecuteOnce(&process_store_once, init_process_store, NULL, NULL);
    return &process_store;
}

/* Returns an AddRef'd queue_entry in *out_entry (NULL if using process store),
 * or returns NULL store pointer on OOM. Caller must call queue_entry_release(*out_entry). */
static struct mrm_store *queue_get_or_load_package(const WCHAR *pkg_full_name,
                                                   struct queue_entry **out_entry)
{
    UINT32 i;
    WCHAR cur_root[MAX_PATH] = {0};
    WCHAR cur_full[PACKAGE_FULL_NAME_MAX_LENGTH + 1] = {0};
    WCHAR cur_name[64] = {0};
    WCHAR target_root[MAX_PATH] = {0};
    const WCHAR *key;

    *out_entry = NULL;
    if (!pkg_full_name || !pkg_full_name[0])
        return mrm_get_process_store();

    AcquireSRWLockShared(&queue_lock);
    for (i = 0; i < queue_count; i++)
    {
        if (!_wcsicmp(queue_entries[i]->package_full_name, pkg_full_name))
        {
            struct queue_entry *e = queue_entries[i];
            InterlockedIncrement(&e->ref);
            ReleaseSRWLockShared(&queue_lock);
            *out_entry = e;
            return &e->store;
        }
    }
    ReleaseSRWLockShared(&queue_lock);

    /* Try to resolve package root for pkg_full_name */
    {
        UINT32 plen = ARRAY_SIZE(target_root);
        if (GetPackagePathByFullName(pkg_full_name, &plen, target_root) != ERROR_SUCCESS)
        {
            target_root[0] = 0;
            if (mrm_get_current_package_info_helper(cur_root, ARRAY_SIZE(cur_root),
                                                    cur_full, ARRAY_SIZE(cur_full),
                                                    cur_name, ARRAY_SIZE(cur_name)))
            {
                if (!cur_full[0] || !_wcsicmp(cur_full, pkg_full_name) ||
                    (cur_name[0] && !_wcsicmp(cur_name, pkg_full_name)))
                {
                    wcscpy(target_root, cur_root);
                }
            }
        }
    }

    if (!target_root[0])
        return mrm_get_process_store();

    key = pkg_full_name;
    AcquireSRWLockExclusive(&queue_lock);
    for (i = 0; i < queue_count; i++)
    {
        if (!_wcsicmp(queue_entries[i]->package_full_name, key))
        {
            struct queue_entry *e = queue_entries[i];
            InterlockedIncrement(&e->ref);
            ReleaseSRWLockExclusive(&queue_lock);
            *out_entry = e;
            return &e->store;
        }
    }

    if (queue_count == queue_cap)
    {
        UINT32 new_cap = queue_cap ? queue_cap * 2 : 8;
        struct queue_entry **new_arr = realloc(queue_entries, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            ReleaseSRWLockExclusive(&queue_lock);
            return NULL;
        }
        queue_entries = new_arr;
        queue_cap = new_cap;
    }

    {
        struct queue_entry *entry = calloc(1, sizeof(*entry));
        if (!entry)
        {
            ReleaseSRWLockExclusive(&queue_lock);
            return NULL;
        }
        entry->ref = 2; /* 1 for queue_entries[], 1 for caller */
        entry->package_full_name = wcsdup(key);
        if (!entry->package_full_name)
        {
            free(entry);
            ReleaseSRWLockExclusive(&queue_lock);
            return NULL;
        }
        mrm_store_init(&entry->store);
        auto_load_package_pris(&entry->store, target_root);
        queue_entries[queue_count++] = entry;
        ReleaseSRWLockExclusive(&queue_lock);
        *out_entry = entry;
        return &entry->store;
    }
}

static void apply_qualifier_overrides(struct mrm_context_snapshot *snap, const WCHAR *overrides)
{
    const WCHAR *p;

    if (!overrides || !overrides[0]) return;
    p = overrides;
    while (*p)
    {
        const WCHAR *semi = wcschr(p, L';');
        const WCHAR *end = semi ? semi : p + wcslen(p);
        const WCHAR *eq = wmemchr(p, L'=', (size_t)(end - p));
        if (eq && eq > p)
        {
            size_t klen = (size_t)(eq - p);
            size_t vlen = (size_t)(end - (eq + 1));
            WCHAR *k = malloc((klen + 1) * sizeof(WCHAR));
            WCHAR *v = malloc((vlen + 1) * sizeof(WCHAR));
            if (k && v)
            {
                memcpy(k, p, klen * sizeof(WCHAR));
                k[klen] = 0;
                memcpy(v, eq + 1, vlen * sizeof(WCHAR));
                v[vlen] = 0;
                mrm_context_snapshot_set(snap, k, v);
            }
            free(k);
            free(v);
        }
        else if (end > p)
        {
            /* Treat bare value as Language override */
            size_t vlen = (size_t)(end - p);
            WCHAR *v = malloc((vlen + 1) * sizeof(WCHAR));
            if (v)
            {
                memcpy(v, p, vlen * sizeof(WCHAR));
                v[vlen] = 0;
                mrm_context_snapshot_set(snap, L"Language", v);
                free(v);
            }
        }
        p = semi ? semi + 1 : end;
    }
}

static HRESULT queue_get_string_common(PCWSTR resource_ref, PCWSTR package_full_name,
                                       PCWSTR qualifier_overrides, PWSTR out_buf,
                                       SIZE_T out_buf_chars, SIZE_T *out_required_chars,
                                       BOOL allow_indirect)
{
    WCHAR *parsed_pkg = NULL, *parsed_map = NULL, *parsed_path = NULL;
    struct mrm_context_snapshot snap;
    struct mrm_store *store;
    WCHAR *resolved = NULL;
    SIZE_T needed;
    HRESULT hr;

    if (out_required_chars) *out_required_chars = 0;
    if (!resource_ref || !out_buf) return E_INVALIDARG;
    if (out_buf_chars > 0) out_buf[0] = 0;
    if (!resource_ref[0]) return E_INVALIDARG;

    if (!allow_indirect && resource_ref[0] == L'@' && resource_ref[1] == L'{')
        return E_INVALIDARG;

    if (!mrm_parse_resource_uri(resource_ref, &parsed_pkg, &parsed_map, &parsed_path))
        return HRESULT_FROM_WIN32(ERROR_MRM_INVALID_RESOURCE_IDENTIFIER);

    {
        struct queue_entry *qentry = NULL;

        store = queue_get_or_load_package(parsed_pkg ? parsed_pkg : package_full_name, &qentry);
        if (!store)
        {
            free(parsed_pkg);
            free(parsed_map);
            free(parsed_path);
            return E_OUTOFMEMORY;
        }

        mrm_context_snapshot_init(&snap);
        mrm_context_snapshot_populate_defaults(&snap);
        mrm_global_qualifiers_apply(&snap);
        apply_qualifier_overrides(&snap, qualifier_overrides);

        hr = mrm_store_resolve_string(store, parsed_map, parsed_path, &snap, &resolved);
        if (FAILED(hr) && store != mrm_get_process_store())
            hr = mrm_store_resolve_string(mrm_get_process_store(), parsed_map, parsed_path, &snap, &resolved);

        queue_entry_release(qentry);
    }

    mrm_context_snapshot_free(&snap);
    free(parsed_pkg);
    free(parsed_map);
    free(parsed_path);

    if (FAILED(hr)) return hr;

    needed = wcslen(resolved) + 1;
    if (out_required_chars) *out_required_chars = needed;
    if (out_buf_chars < needed)
    {
        free(resolved);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    memcpy(out_buf, resolved, needed * sizeof(WCHAR));
    free(resolved);
    return S_OK;
}

/* ==== Export 1: DllCanUnloadNow ==== */
HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("() module_ref=%ld\n", mrm_module_ref);
    return mrm_module_ref ? S_FALSE : S_OK;
}

/* ==== Export 2: DllGetActivationFactory ==== */
HRESULT WINAPI DllGetActivationFactory(HSTRING classid, IActivationFactory **factory)
{
    const WCHAR *name;
    BOOL has_null = FALSE;

    TRACE("(%s, %p)\n", debugstr_hstring(classid), factory);

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!classid || WindowsIsStringEmpty(classid)) return E_INVALIDARG;
    if (FAILED(WindowsStringHasEmbeddedNull(classid, &has_null)) || has_null)
        return E_INVALIDARG;

    name = WindowsGetStringRawBuffer(classid, NULL);
    if (!wcscmp(name, RuntimeClass_Windows_ApplicationModel_Resources_ResourceLoader))
        return IActivationFactory_QueryInterface(resource_loader_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(name, RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceManager))
        return IActivationFactory_QueryInterface(resource_manager_factory, &IID_IActivationFactory, (void **)factory);
    if (!wcscmp(name, RuntimeClass_Windows_ApplicationModel_Resources_Core_ResourceContext))
        return IActivationFactory_QueryInterface(resource_context_factory, &IID_IActivationFactory, (void **)factory);

    return CLASS_E_CLASSNOTAVAILABLE;
}

/* ==== Export 3: DllGetClassObject ==== */
HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* ==== Export 4: GetInternalReferenceBlobForManifestValue ==== */
HRESULT WINAPI GetInternalReferenceBlobForManifestValue(UINT32 scope, PCWSTR package_full_name,
                                                        PCWSTR manifest_value, UINT32 flags,
                                                        SIZE_T blob_cap, BYTE *blob_out,
                                                        SIZE_T *blob_len_out)
{
    SIZE_T pkg_bytes, val_bytes, required;
    struct
    {
        UINT32 magic;
        UINT32 scope;
        UINT32 flags;
        UINT32 pkg_bytes;
        UINT32 val_bytes;
    } hdr;

    TRACE("(%u, %s, %s, %#x, %Iu, %p, %p)\n", scope, debugstr_w(package_full_name),
          debugstr_w(manifest_value), flags, blob_cap, blob_out, blob_len_out);

    if (!manifest_value || !manifest_value[0] || !blob_len_out)
        return E_INVALIDARG;

    *blob_len_out = 0;

    pkg_bytes = package_full_name ? (wcslen(package_full_name) + 1) * sizeof(WCHAR) : 0;
    val_bytes = (wcslen(manifest_value) + 1) * sizeof(WCHAR);
    if (pkg_bytes > 0x10000 || val_bytes > 0x10000) return E_INVALIDARG;

    required = sizeof(hdr) + pkg_bytes + val_bytes;
    *blob_len_out = required;
    if (!blob_out || blob_cap < required)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    hdr.magic = 0x4D524D42; /* 'MRMB' */
    hdr.scope = scope;
    hdr.flags = flags;
    hdr.pkg_bytes = (UINT32)pkg_bytes;
    hdr.val_bytes = (UINT32)val_bytes;

    memcpy(blob_out, &hdr, sizeof(hdr));
    if (pkg_bytes) memcpy(blob_out + sizeof(hdr), package_full_name, pkg_bytes);
    memcpy(blob_out + sizeof(hdr) + pkg_bytes, manifest_value, val_bytes);
    return S_OK;
}

/* ==== Export 5: GetMergedSystemPri ==== */
HRESULT WINAPI GetMergedSystemPriEx(UINT32 flags, PCWSTR pri_path, void *context,
                                    PWSTR out_buf, SIZE_T *out_buf_len);

HRESULT WINAPI GetMergedSystemPri(PCWSTR pri_path, void *context, PWSTR out_buf, SIZE_T *out_buf_len)
{
    TRACE("(%s, %p, %p, %p)\n", debugstr_w(pri_path), context, out_buf, out_buf_len);
    return GetMergedSystemPriEx(0, pri_path, context, out_buf, out_buf_len);
}

/* ==== Export 6: GetMergedSystemPriEx ==== */
HRESULT WINAPI GetMergedSystemPriEx(UINT32 flags, PCWSTR pri_path, void *context,
                                    PWSTR out_buf, SIZE_T *out_buf_len)
{
    TRACE("(%#x, %s, %p, %p, %p)\n", flags, debugstr_w(pri_path), context, out_buf, out_buf_len);
    if (!pri_path || !pri_path[0] || !out_buf_len) return E_INVALIDARG;
    if (out_buf && *out_buf_len > 0) out_buf[0] = 0;
    *out_buf_len = 0;
    return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

/* ==== Export 7: GetStringValueForManifestField ==== */
HRESULT WINAPI GetStringValueForManifestField(INT32 scope, UINT32 property_id,
                                              SIZE_T buf_len, PWSTR buf, SIZE_T *out_len)
{
    WCHAR pkg_root[MAX_PATH] = {0};
    WCHAR pkg_full[PACKAGE_FULL_NAME_MAX_LENGTH + 1] = {0};
    WCHAR pkg_name[64] = {0};
    WCHAR raw_val[1024] = {0};
    WCHAR *resolved = NULL;
    const WCHAR *result_str;
    SIZE_T needed;

    TRACE("(%d, %u, %Iu, %p, %p)\n", scope, property_id, buf_len, buf, out_len);

    if (!out_len || (buf_len && !buf)) return E_INVALIDARG;
    *out_len = 0;
    if (buf && buf_len) buf[0] = 0;

    if (!mrm_get_current_package_info_helper(pkg_root, ARRAY_SIZE(pkg_root),
                                             pkg_full, ARRAY_SIZE(pkg_full),
                                             pkg_name, ARRAY_SIZE(pkg_name)))
    {
        return HRESULT_FROM_WIN32(scope == 1 ? APPMODEL_ERROR_NO_PACKAGE : APPMODEL_ERROR_NO_APPLICATION);
    }

    if (!mrm_read_manifest_field(pkg_root, scope, property_id, raw_val, ARRAY_SIZE(raw_val)))
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    result_str = raw_val;
    if (!_wcsnicmp(raw_val, L"ms-resource:", 12) || (raw_val[0] == L'@' && raw_val[1] == L'{'))
    {
        WCHAR *p_pkg = NULL, *p_map = NULL, *p_path = NULL;
        if (mrm_parse_resource_uri(raw_val, &p_pkg, &p_map, &p_path))
        {
            struct mrm_context_snapshot snap;
            mrm_context_snapshot_init(&snap);
            mrm_context_snapshot_populate_defaults(&snap);
            mrm_global_qualifiers_apply(&snap);
            if (SUCCEEDED(mrm_store_resolve_string(mrm_get_process_store(), p_map, p_path, &snap, &resolved)) && resolved)
                result_str = resolved;
            mrm_context_snapshot_free(&snap);
            free(p_pkg);
            free(p_map);
            free(p_path);
        }
    }

    needed = wcslen(result_str) + 1;
    *out_len = needed;
    if (!buf || buf_len < needed)
    {
        free(resolved);
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }

    memcpy(buf, result_str, needed * sizeof(WCHAR));
    free(resolved);
    return S_OK;
}

/* ==== Export 8: MergeResourcePackPri ==== */
HRESULT WINAPI MergeResourcePackPri(UINT32 flags, void *p2, UINT32 p3, void *p4, void *p5, void *p6)
{
    FIXME("(%#x, %p, %#x, %p, %p, %p) stub\n", flags, p2, p3, p4, p5, p6);
    return E_NOTIMPL;
}

/* ==== Export 9: MergeSystemPriFiles ==== */
HRESULT WINAPI MergeSystemPriFiles(void)
{
    TRACE("()\n");
    return S_OK;
}

/* ==== Export 10: ResourceManagerQueueGetCurrentDepth ==== */
HRESULT WINAPI ResourceManagerQueueGetCurrentDepth(UINT32 *depth)
{
    TRACE("(%p)\n", depth);
    if (!depth) return E_INVALIDARG;
    AcquireSRWLockShared(&queue_lock);
    *depth = queue_count;
    ReleaseSRWLockShared(&queue_lock);
    return S_OK;
}

/* ==== Export 11: ResourceManagerQueueGetGlobalFlags ==== */
HRESULT WINAPI ResourceManagerQueueGetGlobalFlags(UINT32 *flags)
{
    TRACE("(%p)\n", flags);
    if (!flags) return E_INVALIDARG;
    AcquireSRWLockShared(&queue_lock);
    *flags = queue_global_flags;
    ReleaseSRWLockShared(&queue_lock);
    return S_OK;
}

/* ==== Export 12: ResourceManagerQueueGetMrtCachePathForPackage ==== */
HRESULT WINAPI ResourceManagerQueueGetMrtCachePathForPackage(SIZE_T cap, PWSTR path_buf,
                                                             PCWSTR package_full_name)
{
    WCHAR pkg_root[MAX_PATH] = {0};
    WCHAR full_pri[MAX_PATH];
    SIZE_T needed;

    TRACE("(%Iu, %p, %s)\n", cap, path_buf, debugstr_w(package_full_name));

    if (!cap || !path_buf) return E_INVALIDARG;
    path_buf[0] = 0;

    if (package_full_name && package_full_name[0])
    {
        UINT32 rlen = ARRAY_SIZE(pkg_root);
        if (GetPackagePathByFullName(package_full_name, &rlen, pkg_root) != ERROR_SUCCESS)
        {
            WCHAR cur_root[MAX_PATH] = {0};
            WCHAR cur_full[PACKAGE_FULL_NAME_MAX_LENGTH + 1] = {0};
            if (!mrm_get_current_package_info_helper(cur_root, ARRAY_SIZE(cur_root),
                                                     cur_full, ARRAY_SIZE(cur_full), NULL, 0) ||
                _wcsicmp(cur_full, package_full_name))
            {
                return HRESULT_FROM_WIN32(ERROR_MRM_PACKAGE_NOT_FOUND);
            }
            wcscpy(pkg_root, cur_root);
        }
    }
    else
    {
        if (!mrm_get_current_package_info_helper(pkg_root, ARRAY_SIZE(pkg_root), NULL, 0, NULL, 0))
            return HRESULT_FROM_WIN32(APPMODEL_ERROR_NO_PACKAGE);
    }

    if (wcslen(pkg_root) + 15 >= ARRAY_SIZE(full_pri))
        return HRESULT_FROM_WIN32(ERROR_MRM_FILEPATH_TOO_LONG);

    swprintf(full_pri, ARRAY_SIZE(full_pri), L"%s\\resources.pri", pkg_root);
    needed = wcslen(full_pri) + 1;
    if (cap < needed)
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);

    memcpy(path_buf, full_pri, needed * sizeof(WCHAR));
    return S_OK;
}

/* ==== Export 13: ResourceManagerQueueGetString ==== */
HRESULT WINAPI ResourceManagerQueueGetString(PCWSTR resource_ref, PCWSTR package_full_name,
                                             PCWSTR qualifier_overrides, PWSTR out_buf,
                                             SIZE_T out_buf_chars, SIZE_T *out_required_chars)
{
    TRACE("(%s, %s, %s, %p, %Iu, %p)\n", debugstr_w(resource_ref), debugstr_w(package_full_name),
          debugstr_w(qualifier_overrides), out_buf, out_buf_chars, out_required_chars);
    return queue_get_string_common(resource_ref, package_full_name, qualifier_overrides,
                                   out_buf, out_buf_chars, out_required_chars, TRUE);
}

/* ==== Export 14: ResourceManagerQueueGetStringDirect ==== */
HRESULT WINAPI ResourceManagerQueueGetStringDirect(PCWSTR resource_ref, PCWSTR package_full_name,
                                                   PCWSTR qualifier_overrides, PWSTR out_buf,
                                                   SIZE_T out_buf_chars, SIZE_T *out_required_chars)
{
    TRACE("(%s, %s, %s, %p, %Iu, %p)\n", debugstr_w(resource_ref), debugstr_w(package_full_name),
          debugstr_w(qualifier_overrides), out_buf, out_buf_chars, out_required_chars);
    return queue_get_string_common(resource_ref, package_full_name, qualifier_overrides,
                                   out_buf, out_buf_chars, out_required_chars, FALSE);
}

/* ==== Export 15: ResourceManagerQueueIsResourceReference ==== */
HRESULT WINAPI ResourceManagerQueueIsResourceReference(PCWSTR ref)
{
    TRACE("(%s)\n", debugstr_w(ref));
    return mrm_is_resource_reference_str(ref) ? S_OK : E_FAIL;
}

/* ==== Export 16: ResourceManagerQueueReset ==== */
HRESULT WINAPI ResourceManagerQueueReset(UINT32 mode)
{
    UINT32 i;

    TRACE("(%u)\n", mode);
    if (mode > 2) mode = 2;

    AcquireSRWLockExclusive(&queue_lock);
    for (i = 0; i < queue_count; i++)
        queue_entry_release(queue_entries[i]);
    queue_count = 0;
    ReleaseSRWLockExclusive(&queue_lock);
    return S_OK;
}

/* ==== Export 17: ResourceManagerQueueSetGlobalFlags ==== */
HRESULT WINAPI ResourceManagerQueueSetGlobalFlags(UINT32 flags)
{
    TRACE("(%#x)\n", flags);
    if (flags & ~1u) return E_INVALIDARG;
    AcquireSRWLockExclusive(&queue_lock);
    queue_global_flags = flags;
    ReleaseSRWLockExclusive(&queue_lock);
    return S_OK;
}

/* ==== Export 18: ShouldMergeInproc ==== */
BOOL WINAPI ShouldMergeInproc(void)
{
    DWORD val = 0, type = 0, size = sizeof(val);
    LONG res;

    res = RegGetValueW(HKEY_LOCAL_MACHINE,
                       L"Software\\Microsoft\\Windows\\CurrentVersion\\Mrt\\_Merged",
                       L"ShouldMergeInProc", RRF_RT_REG_DWORD | RRF_RT_REG_BINARY,
                       &type, &val, &size);
    TRACE("() -> res=%ld val=%#lx\n", res, val);
    return (res == ERROR_SUCCESS && val != 0) ? TRUE : FALSE;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    else if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        ResourceManagerQueueReset(0);
        free(queue_entries);
        queue_entries = NULL;
        queue_cap = 0;
    }
    return TRUE;
}
