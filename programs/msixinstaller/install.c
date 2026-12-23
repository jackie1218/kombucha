/*
 * AppX / MSIX / MSIXBundle installation engine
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

#define COBJMACROS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <windows.h>
#include <winsvc.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <objbase.h>
#include <wincodec.h>
#include <appmodel.h>

#include "zip.h"
#include "manifest.h"
#include "install.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msixinstaller);

/* Delay-imported from mrmcorer.dll */
HRESULT WINAPI ResourceManagerQueueGetString(PCWSTR resource_ref, PCWSTR package_full_name,
                                             PCWSTR qualifier_overrides, PWSTR out_buf,
                                             SIZE_T out_buf_chars, SIZE_T *out_required_chars);

#define MAX_MANIFEST_BYTES (8 * 1024 * 1024)

static void report_progress(msix_progress_cb cb, void *ctx, const WCHAR *status, int percent)
{
    if (cb) cb(ctx, status, percent);
}

static BOOL is_ms_resource_str(const WCHAR *s)
{
    if (!s || !*s) return TRUE;
    if (!wcsnicmp(s, L"ms-resource:", 12)) return TRUE;
    if (s[0] == '@' && s[1] == '{') return TRUE;
    return FALSE;
}

static BOOL resolve_resource_string(const WCHAR *raw, const WCHAR *pkg_full_name,
                                    WCHAR *out, size_t out_cap)
{
    SIZE_T req = 0;
    HRESULT hr;

    if (!out || out_cap == 0) return FALSE;
    out[0] = 0;
    if (!raw || !*raw) return FALSE;

    if (!is_ms_resource_str(raw))
    {
        lstrcpynW(out, raw, (int)out_cap);
        return out[0] != 0;
    }

    if (!pkg_full_name || !*pkg_full_name)
        return FALSE;

    hr = ResourceManagerQueueGetString(raw, pkg_full_name, NULL, out, out_cap, &req);
    if (hr == HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER) && req > out_cap && req <= 65536)
    {
        WCHAR *tmp = malloc(req * sizeof(WCHAR));
        if (tmp)
        {
            hr = ResourceManagerQueueGetString(raw, pkg_full_name, NULL, tmp, req, &req);
            if (SUCCEEDED(hr) && tmp[0])
                lstrcpynW(out, tmp, (int)out_cap);
            free(tmp);
        }
    }

    if (SUCCEEDED(hr) && out[0] && !is_ms_resource_str(out))
    {
        WINE_TRACE("Resolved %s -> %s\n", debugstr_w(raw), debugstr_w(out));
        return TRUE;
    }

    out[0] = 0;
    return FALSE;
}

static BOOL normalize_guid_braces(const WCHAR *raw, WCHAR out[64])
{
    size_t len;

    out[0] = 0;
    if (!raw || !*raw) return FALSE;
    while (*raw == ' ' || *raw == '\t') raw++;
    len = wcslen(raw);
    while (len > 0 && (raw[len - 1] == ' ' || raw[len - 1] == '\t')) len--;
    if (len < 32 || len > 40) return FALSE;

    if (raw[0] == '{' && raw[len - 1] == '}')
    {
        memcpy(out, raw, len * sizeof(WCHAR));
        out[len] = 0;
    }
    else
    {
        out[0] = '{';
        memcpy(out + 1, raw, len * sizeof(WCHAR));
        out[len + 1] = '}';
        out[len + 2] = 0;
    }
    return TRUE;
}

static BOOL create_dir_recursive(const WCHAR *dir)
{
    WCHAR buf[MAX_PATH * 2];
    WCHAR *p;
    DWORD attrs;

    if (!dir || !*dir) return FALSE;
    attrs = GetFileAttributesW(dir);
    if (attrs != INVALID_FILE_ATTRIBUTES)
        return (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;

    if (wcslen(dir) >= ARRAY_SIZE(buf)) return FALSE;
    wcscpy(buf, dir);

    p = buf;
    if (p[0] && p[1] == ':') p += 2;
    while (*p == '\\' || *p == '/') p++;

    while (*p)
    {
        if (*p == '\\' || *p == '/')
        {
            WCHAR saved = *p;
            *p = 0;
            if (!CreateDirectoryW(buf, NULL))
            {
                DWORD err = GetLastError();
                if (err != ERROR_ALREADY_EXISTS) return FALSE;
            }
            *p = saved;
        }
        p++;
    }

    if (!CreateDirectoryW(buf, NULL))
    {
        DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS) return FALSE;
    }
    return TRUE;
}

static BOOL remove_dir_recursive(const WCHAR *dir)
{
    WCHAR pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hf;

    if (!dir || !*dir) return FALSE;
    if (wcslen(dir) + 4 >= ARRAY_SIZE(pattern)) return FALSE;

    swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\*", dir);
    hf = FindFirstFileW(pattern, &fd);
    if (hf != INVALID_HANDLE_VALUE)
    {
        do
        {
            WCHAR child[MAX_PATH * 2];
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
                continue;
            if (wcslen(dir) + 1 + wcslen(fd.cFileName) + 1 >= ARRAY_SIZE(child))
                continue;
            swprintf(child, ARRAY_SIZE(child), L"%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                remove_dir_recursive(child);
            }
            else
            {
                SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(child);
            }
        }
        while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }

    SetFileAttributesW(dir, FILE_ATTRIBUTE_NORMAL);
    return RemoveDirectoryW(dir);
}

static BOOL get_windowsapps_root(WCHAR out[MAX_PATH])
{
    WCHAR pf[MAX_PATH];
    DWORD len;

    len = GetEnvironmentVariableW(L"ProgramW6432", pf, ARRAY_SIZE(pf));
    if (len > 0 && len < ARRAY_SIZE(pf) && len + 14 < MAX_PATH)
    {
        swprintf(out, MAX_PATH, L"%s\\WindowsApps", pf);
        return TRUE;
    }

    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, pf)) && pf[0])
    {
        if (wcslen(pf) + 14 < MAX_PATH)
        {
            swprintf(out, MAX_PATH, L"%s\\WindowsApps", pf);
            return TRUE;
        }
    }
    wcscpy(out, L"C:\\Program Files\\WindowsApps");
    return TRUE;
}

static BOOL get_local_appdata(WCHAR out[MAX_PATH])
{
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, out)) && out[0])
        return TRUE;
    return FALSE;
}

static BOOL ends_with_ci(const WCHAR *str, const WCHAR *suffix)
{
    size_t slen = wcslen(str), suflen = wcslen(suffix);
    if (slen < suflen) return FALSE;
    return !wcsicmp(str + slen - suflen, suffix);
}

static BOOL is_registered_package(const WCHAR *full_name)
{
    WCHAR key_path[256];
    HKEY hk = NULL;

    if (!full_name || !*full_name) return FALSE;
    swprintf(key_path, ARRAY_SIZE(key_path), L"%s\\%s", APPX_REG_PACKAGES_KEY, full_name);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, key_path, 0, KEY_READ, &hk) == ERROR_SUCCESS)
    {
        RegCloseKey(hk);
        return TRUE;
    }
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path, 0, KEY_READ, &hk) == ERROR_SUCCESS)
    {
        RegCloseKey(hk);
        return TRUE;
    }
    return FALSE;
}

static HRESULT compute_package_identities(const struct appx_manifest *am,
                                          WCHAR full_name[PACKAGE_FULL_NAME_MAX_LENGTH + 1],
                                          WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1],
                                          WCHAR publisher_id[PACKAGE_PUBLISHERID_MAX_LENGTH + 1])
{
    PACKAGE_ID pid;
    UINT32 len;
    LONG rc;

    memset(&pid, 0, sizeof(pid));
    pid.processorArchitecture = am->arch;
    pid.version = am->version;
    pid.name = am->name;
    pid.publisher = am->publisher;
    pid.resourceId = (am->resource_id && am->resource_id[0]) ? am->resource_id : NULL;

    len = PACKAGE_PUBLISHERID_MAX_LENGTH + 1;
    rc = PackagePublisherIdFromPublisher(am->publisher, &len, publisher_id);
    if (rc != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(rc);

    len = PACKAGE_FULL_NAME_MAX_LENGTH + 1;
    rc = PackageFullNameFromId(&pid, &len, full_name);
    if (rc != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(rc);

    len = PACKAGE_FAMILY_NAME_MAX_LENGTH + 1;
    rc = PackageFamilyNameFromFullName(full_name, &len, family_name);
    if (rc != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(rc);

    return S_OK;
}

static void populate_summary_fields(struct msix_package_summary *summary)
{
    WCHAR apps_root[MAX_PATH];
    const WCHAR *disp = NULL;
    size_t i;

    if (get_windowsapps_root(apps_root) &&
        wcslen(apps_root) + 1 + wcslen(summary->full_name) + 1 < MAX_PATH)
    {
        swprintf(summary->install_dir, MAX_PATH, L"%s\\%s", apps_root, summary->full_name);
    }

    if (summary->manifest.display_name && !is_ms_resource_str(summary->manifest.display_name))
        disp = summary->manifest.display_name;

    for (i = 0; i < summary->manifest.app_count; i++)
    {
        const struct appx_application *app = &summary->manifest.apps[i];
        if (!disp && !app->hide_in_app_list && app->display_name && !is_ms_resource_str(app->display_name))
            disp = app->display_name;
        if (!summary->primary_exe[0] && !app->hide_in_app_list && app->executable && app->executable[0])
        {
            lstrcpynW(summary->primary_exe, app->executable, ARRAY_SIZE(summary->primary_exe));
            if (app->id) lstrcpynW(summary->primary_app_id, app->id, ARRAY_SIZE(summary->primary_app_id));
        }
    }

    if (!summary->primary_exe[0] && summary->manifest.app_count > 0 && summary->manifest.apps[0].executable)
    {
        lstrcpynW(summary->primary_exe, summary->manifest.apps[0].executable, ARRAY_SIZE(summary->primary_exe));
        if (summary->manifest.apps[0].id)
            lstrcpynW(summary->primary_app_id, summary->manifest.apps[0].id, ARRAY_SIZE(summary->primary_app_id));
    }
    if (!summary->primary_app_id[0])
        wcscpy(summary->primary_app_id, L"App");

    if (!disp) disp = summary->manifest.name ? summary->manifest.name : L"Unknown App";
    lstrcpynW(summary->display_name, disp, ARRAY_SIZE(summary->display_name));

    if (summary->manifest.publisher_display_name && !is_ms_resource_str(summary->manifest.publisher_display_name))
        lstrcpynW(summary->publisher_display_name, summary->manifest.publisher_display_name,
                  ARRAY_SIZE(summary->publisher_display_name));
    else if (summary->manifest.publisher)
        lstrcpynW(summary->publisher_display_name, summary->manifest.publisher,
                  ARRAY_SIZE(summary->publisher_display_name));

    if (summary->manifest.version_str)
        lstrcpynW(summary->version_str, summary->manifest.version_str, ARRAY_SIZE(summary->version_str));
    lstrcpynW(summary->arch_str, msix_arch_to_string(summary->manifest.arch), ARRAY_SIZE(summary->arch_str));

    summary->already_installed = is_registered_package(summary->full_name);
}

void msix_free_summary(struct msix_package_summary *summary)
{
    if (!summary) return;
    msix_free_bundle_manifest(&summary->bundle);
    msix_free_appx_manifest(&summary->manifest);
    memset(summary, 0, sizeof(*summary));
}

struct inner_pkg_handle
{
    struct zip_reader zr;
    WCHAR             temp_file[MAX_PATH];
    BOOL              has_temp_file;
};

static void close_inner_pkg(struct inner_pkg_handle *iph)
{
    zip_close(&iph->zr);
    if (iph->has_temp_file && iph->temp_file[0])
        DeleteFileW(iph->temp_file);
    memset(iph, 0, sizeof(*iph));
}

static HRESULT open_inner_bundle_package(const struct zip_reader *outer, const WCHAR *inner_filename,
                                         struct inner_pkg_handle *iph)
{
    char *utf8_name;
    int ulen;
    const struct zip_entry *entry;
    HRESULT hr;

    memset(iph, 0, sizeof(*iph));

    ulen = WideCharToMultiByte(CP_UTF8, 0, inner_filename, -1, NULL, 0, NULL, NULL);
    if (ulen <= 0) return E_INVALIDARG;
    utf8_name = malloc((size_t)ulen);
    if (!utf8_name) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, 0, inner_filename, -1, utf8_name, ulen, NULL, NULL);

    entry = zip_find_entry(outer, utf8_name);
    free(utf8_name);
    if (!entry) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    if (entry->method == 0)
    {
        /* Zero-copy subrange view directly inside the outer bundle file */
        uint64_t data_off = 0;
        hr = zip_get_data_offset(outer, entry, &data_off);
        if (FAILED(hr)) return hr;
        return zip_open_subrange(outer->file, data_off, entry->uncompressed_size, &iph->zr);
    }

    /* Deflated inner package: extract to a temp file and open it */
    {
        WCHAR tmp_dir[MAX_PATH];
        if (!GetTempPathW(ARRAY_SIZE(tmp_dir), tmp_dir) ||
            !GetTempFileNameW(tmp_dir, L"msx", 0, iph->temp_file))
            return HRESULT_FROM_WIN32(GetLastError());
        iph->has_temp_file = TRUE;

        hr = zip_extract_entry_to_file(outer, entry, iph->temp_file);
        if (FAILED(hr))
        {
            close_inner_pkg(iph);
            return hr;
        }
        hr = zip_open_file(iph->temp_file, &iph->zr);
        if (FAILED(hr))
            close_inner_pkg(iph);
        return hr;
    }
}

static HRESULT read_loose_file(const WCHAR *path, BYTE **data_out, size_t *size_out)
{
    HANDLE h;
    LARGE_INTEGER li;
    BYTE *buf;
    DWORD got = 0;

    *data_out = NULL;
    *size_out = 0;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());
    if (!GetFileSizeEx(h, &li) || li.QuadPart <= 0 || li.QuadPart > MAX_MANIFEST_BYTES)
    {
        CloseHandle(h);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }
    buf = malloc((size_t)li.QuadPart + 2);
    if (!buf) { CloseHandle(h); return E_OUTOFMEMORY; }
    if (!ReadFile(h, buf, (DWORD)li.QuadPart, &got, NULL))
    {
        DWORD err = GetLastError();
        free(buf);
        CloseHandle(h);
        return HRESULT_FROM_WIN32(err);
    }
    CloseHandle(h);
    buf[got] = 0;
    *data_out = buf;
    *size_out = got;
    return S_OK;
}

HRESULT msix_inspect_package(const WCHAR *path, UINT32 target_arch, BOOL exact_arch,
                             struct msix_package_summary *summary)
{
    struct zip_reader outer;
    const struct zip_entry *bundle_entry, *manifest_entry;
    BYTE *xml_bytes = NULL;
    size_t xml_size = 0;
    HRESULT hr;

    memset(summary, 0, sizeof(*summary));
    if (!path || !*path) return E_INVALIDARG;

    if (!GetFullPathNameW(path, ARRAY_SIZE(summary->source_path), summary->source_path, NULL))
        lstrcpynW(summary->source_path, path, ARRAY_SIZE(summary->source_path));

    if (target_arch == PROCESSOR_ARCHITECTURE_UNKNOWN)
        target_arch = msix_get_native_arch();

    summary->is_msix = ends_with_ci(summary->source_path, L".msix") ||
                       ends_with_ci(summary->source_path, L".msixbundle");

    /* Support inspecting/registering a loose AppxManifest.xml directly */
    if (ends_with_ci(summary->source_path, L"AppxManifest.xml"))
    {
        WCHAR *slash;
        hr = read_loose_file(summary->source_path, &xml_bytes, &xml_size);
        if (FAILED(hr)) return hr;
        hr = msix_parse_appx_manifest(xml_bytes, xml_size, &summary->manifest);
        free(xml_bytes);
        if (FAILED(hr)) return hr;

        hr = compute_package_identities(&summary->manifest, summary->full_name,
                                        summary->family_name, summary->publisher_id);
        if (FAILED(hr)) { msix_free_summary(summary); return hr; }

        summary->is_loose_manifest = TRUE;
        populate_summary_fields(summary);
        lstrcpynW(summary->install_dir, summary->source_path, ARRAY_SIZE(summary->install_dir));
        slash = wcsrchr(summary->install_dir, '\\');
        if (slash) *slash = 0;
        return S_OK;
    }

    hr = zip_open_file(summary->source_path, &outer);
    if (FAILED(hr)) return hr;

    bundle_entry = zip_find_entry(&outer, "AppxMetadata/AppxBundleManifest.xml");
    if (bundle_entry)
    {
        struct inner_pkg_handle inner;
        int sel;

        summary->is_bundle = TRUE;
        hr = zip_read_entry_alloc(&outer, bundle_entry, MAX_MANIFEST_BYTES, &xml_bytes, &xml_size);
        if (FAILED(hr)) { zip_close(&outer); return hr; }

        hr = msix_parse_bundle_manifest(xml_bytes, xml_size, &summary->bundle);
        free(xml_bytes);
        if (FAILED(hr)) { zip_close(&outer); msix_free_summary(summary); return hr; }

        sel = msix_select_bundle_app(&summary->bundle, target_arch, exact_arch);
        if (sel < 0)
        {
            WINE_ERR("No compatible application package found in bundle for arch %u\n", target_arch);
            zip_close(&outer);
            msix_free_summary(summary);
            return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
        }

        lstrcpynW(summary->selected_inner_name, summary->bundle.packages[sel].filename,
                  ARRAY_SIZE(summary->selected_inner_name));
        if (ends_with_ci(summary->selected_inner_name, L".msix"))
            summary->is_msix = TRUE;

        hr = open_inner_bundle_package(&outer, summary->selected_inner_name, &inner);
        if (FAILED(hr)) { zip_close(&outer); msix_free_summary(summary); return hr; }

        manifest_entry = zip_find_entry(&inner.zr, "AppxManifest.xml");
        if (!manifest_entry)
        {
            close_inner_pkg(&inner);
            zip_close(&outer);
            msix_free_summary(summary);
            return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
        }

        hr = zip_read_entry_alloc(&inner.zr, manifest_entry, MAX_MANIFEST_BYTES, &xml_bytes, &xml_size);
        close_inner_pkg(&inner);
        zip_close(&outer);
        if (FAILED(hr)) { msix_free_summary(summary); return hr; }

        hr = msix_parse_appx_manifest(xml_bytes, xml_size, &summary->manifest);
        free(xml_bytes);
        if (FAILED(hr)) { msix_free_summary(summary); return hr; }

        hr = compute_package_identities(&summary->manifest, summary->full_name,
                                        summary->family_name, summary->publisher_id);
        if (FAILED(hr)) { msix_free_summary(summary); return hr; }

        if (summary->bundle.name && summary->bundle.version)
        {
            swprintf(summary->bundle_full_name, ARRAY_SIZE(summary->bundle_full_name),
                     L"%s_%s_neutral_~_%s", summary->bundle.name, summary->bundle.version,
                     summary->publisher_id);
        }
        populate_summary_fields(summary);
        return S_OK;
    }

    manifest_entry = zip_find_entry(&outer, "AppxManifest.xml");
    if (!manifest_entry)
    {
        zip_close(&outer);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    hr = zip_read_entry_alloc(&outer, manifest_entry, MAX_MANIFEST_BYTES, &xml_bytes, &xml_size);
    zip_close(&outer);
    if (FAILED(hr)) return hr;

    hr = msix_parse_appx_manifest(xml_bytes, xml_size, &summary->manifest);
    free(xml_bytes);
    if (FAILED(hr)) { msix_free_summary(summary); return hr; }

    hr = compute_package_identities(&summary->manifest, summary->full_name,
                                    summary->family_name, summary->publisher_id);
    if (FAILED(hr)) { msix_free_summary(summary); return hr; }

    populate_summary_fields(summary);
    return S_OK;
}

static HRESULT extract_zip_to_directory(const struct zip_reader *zr, const WCHAR *dest_dir,
                                        msix_progress_cb progress_cb, void *progress_ctx,
                                        int pct_start, int pct_end)
{
    size_t i;

    if (!create_dir_recursive(dest_dir))
        return HRESULT_FROM_WIN32(GetLastError());

    for (i = 0; i < zr->entry_count; i++)
    {
        const struct zip_entry *ent = &zr->entries[i];
        WCHAR *rel = NULL;
        WCHAR full_path[MAX_PATH * 2];
        WCHAR *last_sep;
        HRESULT hr;

        /* Skip OPC [Content_Types].xml metadata file */
        if (!_stricmp(ent->name, "[Content_Types].xml"))
            continue;

        if (!zip_entry_to_safe_relpath(ent->name, &rel))
        {
            WINE_WARN("Skipping unsafe ZIP entry path: %s\n", debugstr_a(ent->name));
            continue;
        }

        if (wcslen(dest_dir) + 1 + wcslen(rel) + 1 >= ARRAY_SIZE(full_path))
        {
            free(rel);
            return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        }
        swprintf(full_path, ARRAY_SIZE(full_path), L"%s\\%s", dest_dir, rel);
        free(rel);

        if (ent->is_dir)
        {
            if (!create_dir_recursive(full_path))
                return HRESULT_FROM_WIN32(GetLastError());
            continue;
        }

        last_sep = wcsrchr(full_path, '\\');
        if (last_sep)
        {
            *last_sep = 0;
            if (!create_dir_recursive(full_path))
                return HRESULT_FROM_WIN32(GetLastError());
            *last_sep = '\\';
        }

        hr = zip_extract_entry_to_file(zr, ent, full_path);
        if (FAILED(hr))
        {
            WINE_ERR("Failed to extract %s -> %s: %#lx\n",
                     debugstr_a(ent->name), debugstr_w(full_path), hr);
            return hr;
        }

        if (progress_cb && zr->entry_count > 0 && ((i & 7) == 0 || i + 1 == zr->entry_count))
        {
            int pct = pct_start + (int)(((i + 1) * (size_t)(pct_end - pct_start)) / zr->entry_count);
            report_progress(progress_cb, progress_ctx, L"Extracting package files...", pct);
        }
    }

    return S_OK;
}

static void reg_set_sz(HKEY hk, const WCHAR *name, const WCHAR *val)
{
    if (!val) val = L"";
    RegSetValueExW(hk, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen(val) + 1) * sizeof(WCHAR)));
}

static void reg_set_dword(HKEY hk, const WCHAR *name, DWORD val)
{
    RegSetValueExW(hk, name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
}

struct multi_sz_buf
{
    WCHAR *data;
    size_t len;
    size_t cap;
};

static void multi_sz_append(struct multi_sz_buf *b, const WCHAR *str)
{
    size_t slen;
    if (!str || !*str) return;
    slen = wcslen(str);
    if (b->len + slen + 2 > b->cap)
    {
        size_t ncap = b->cap ? b->cap * 2 : 256;
        WCHAR *ndata;
        while (ncap < b->len + slen + 2) ncap *= 2;
        ndata = realloc(b->data, ncap * sizeof(WCHAR));
        if (!ndata) return;
        b->data = ndata;
        b->cap = ncap;
    }
    memcpy(b->data + b->len, str, (slen + 1) * sizeof(WCHAR));
    b->len += slen + 1;
    b->data[b->len] = 0;
}

static void reg_set_multi_sz(HKEY hk, const WCHAR *name, const struct multi_sz_buf *b)
{
    if (b && b->data && b->len > 0)
        RegSetValueExW(hk, name, 0, REG_MULTI_SZ, (const BYTE *)b->data,
                       (DWORD)((b->len + 1) * sizeof(WCHAR)));
}

static void sanitize_filename(const WCHAR *in, WCHAR *out, size_t cap)
{
    size_t o = 0;
    while (*in && o + 1 < cap)
    {
        WCHAR c = *in++;
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|')
            c = '_';
        out[o++] = c;
    }
    out[o] = 0;
}

static BOOL is_reserved_protocol(const WCHAR *proto)
{
    static const WCHAR * const reserved[] =
    {
        L"http", L"https", L"ftp", L"file", L"mailto", L"shell", L"ms-settings"
    };
    size_t i;
    for (i = 0; i < ARRAY_SIZE(reserved); i++)
        if (!wcsicmp(proto, reserved[i])) return TRUE;
    return FALSE;
}

static BOOL file_exists_regular(const WCHAR *path)
{
    DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL wcs_contains_ci(const WCHAR *haystack, const WCHAR *needle)
{
    size_t nlen;
    const WCHAR *p;

    if (!haystack || !needle || !*needle) return FALSE;
    nlen = wcslen(needle);
    for (p = haystack; *p; p++)
        if (!wcsnicmp(p, needle, nlen)) return TRUE;
    return FALSE;
}

static BOOL resolve_manifest_logo_path(const WCHAR *install_dir, const WCHAR *logo_rel,
                                       WCHAR out[MAX_PATH * 2])
{
    static const WCHAR * const qualifiers[] =
    {
        L".targetsize-256_altform-unplated",
        L".targetsize-256",
        L".targetsize-48_altform-unplated",
        L".targetsize-48",
        L".scale-200",
        L".scale-150",
        L".scale-125",
        L".scale-100",
        L".scale-400",
        L".targetsize-32_altform-unplated",
        L".targetsize-32",
        L".targetsize-24_altform-unplated",
        L".targetsize-24",
    };
    WCHAR norm[MAX_PATH];
    WCHAR full[MAX_PATH * 2];
    const WCHAR *p;
    WCHAR *dot, *slash;
    size_t i, o = 0;

    out[0] = 0;
    if (!install_dir || !*install_dir || !logo_rel || !*logo_rel) return FALSE;

    p = logo_rel;
    while (*p == '\\' || *p == '/') p++;
    while (*p && o + 1 < ARRAY_SIZE(norm))
    {
        WCHAR c = *p++;
        norm[o++] = (c == '/') ? '\\' : c;
    }
    norm[o] = 0;
    if (!norm[0]) return FALSE;

    if (wcslen(install_dir) + 1 + wcslen(norm) + 1 >= ARRAY_SIZE(full)) return FALSE;
    swprintf(full, ARRAY_SIZE(full), L"%s\\%s", install_dir, norm);
    if (file_exists_regular(full))
    {
        wcscpy(out, full);
        return TRUE;
    }

    /* Split stem and extension for MRT qualifier probing */
    slash = wcsrchr(full, '\\');
    dot = wcsrchr(slash ? slash + 1 : full, '.');
    if (!dot) return FALSE;

    {
        WCHAR stem[MAX_PATH * 2], ext[32];
        size_t stem_len = (size_t)(dot - full);

        if (stem_len >= ARRAY_SIZE(stem) || wcslen(dot) >= ARRAY_SIZE(ext)) return FALSE;
        memcpy(stem, full, stem_len * sizeof(WCHAR));
        stem[stem_len] = 0;
        wcscpy(ext, dot);

        for (i = 0; i < ARRAY_SIZE(qualifiers); i++)
        {
            WCHAR cand[MAX_PATH * 2];
            if (stem_len + wcslen(qualifiers[i]) + wcslen(ext) + 1 >= ARRAY_SIZE(cand))
                continue;
            swprintf(cand, ARRAY_SIZE(cand), L"%s%s%s", stem, qualifiers[i], ext);
            if (file_exists_regular(cand))
            {
                wcscpy(out, cand);
                return TRUE;
            }
        }

        /* Fallback directory glob: <dir>\<stem_base>.*<ext>, skipping contrast-* if possible */
        {
            WCHAR pattern[MAX_PATH * 2], dir_part[MAX_PATH * 2];
            WCHAR best_normal[MAX_PATH * 2] = {0}, best_contrast[MAX_PATH * 2] = {0};
            ULONGLONG best_normal_sz = 0, best_contrast_sz = 0;
            WIN32_FIND_DATAW fd;
            HANDLE hf;
            const WCHAR *stem_base;

            if (slash)
            {
                size_t dlen = (size_t)(slash - full);
                memcpy(dir_part, full, dlen * sizeof(WCHAR));
                dir_part[dlen] = 0;
                stem_base = stem + dlen + 1;
            }
            else
            {
                wcscpy(dir_part, install_dir);
                stem_base = stem;
            }

            if (wcslen(dir_part) + 1 + wcslen(stem_base) + 2 + wcslen(ext) + 1 < ARRAY_SIZE(pattern))
            {
                swprintf(pattern, ARRAY_SIZE(pattern), L"%s\\%s.*%s", dir_part, stem_base, ext);
                hf = FindFirstFileW(pattern, &fd);
                if (hf != INVALID_HANDLE_VALUE)
                {
                    do
                    {
                        ULONGLONG fsz;
                        WCHAR cand[MAX_PATH * 2];
                        BOOL is_contrast;

                        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                        if (wcslen(dir_part) + 1 + wcslen(fd.cFileName) + 1 >= ARRAY_SIZE(cand)) continue;
                        swprintf(cand, ARRAY_SIZE(cand), L"%s\\%s", dir_part, fd.cFileName);
                        fsz = ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
                        is_contrast = wcs_contains_ci(fd.cFileName, L"contrast-");

                        if (!is_contrast)
                        {
                            if (!best_normal[0] || fsz > best_normal_sz)
                            {
                                wcscpy(best_normal, cand);
                                best_normal_sz = fsz;
                            }
                        }
                        else if (!best_contrast[0] || fsz > best_contrast_sz)
                        {
                            wcscpy(best_contrast, cand);
                            best_contrast_sz = fsz;
                        }
                    }
                    while (FindNextFileW(hf, &fd));
                    FindClose(hf);
                }
            }

            if (best_normal[0])
            {
                wcscpy(out, best_normal);
                return TRUE;
            }
            if (best_contrast[0])
            {
                wcscpy(out, best_contrast);
                return TRUE;
            }
        }
    }
    return FALSE;
}

#include <pshpack1.h>
struct ico_file_header
{
    WORD idReserved;
    WORD idType;
    WORD idCount;
};

struct ico_dir_entry
{
    BYTE  bWidth;
    BYTE  bHeight;
    BYTE  bColorCount;
    BYTE  bReserved;
    WORD  wPlanes;
    WORD  wBitCount;
    DWORD dwBytesInRes;
    DWORD dwImageOffset;
};
#include <poppack.h>

static BOOL encode_scaled_png_frame(IWICImagingFactory *factory, IWICBitmapSource *src,
                                    UINT size, BYTE **png_out, DWORD *len_out)
{
    IWICBitmapScaler *scaler = NULL;
    IWICBitmapEncoder *encoder = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    IPropertyBag2 *props = NULL;
    IStream *mem_stream = NULL;
    HGLOBAL hglob = NULL;
    HRESULT hr;
    BOOL ok = FALSE;

    *png_out = NULL;
    *len_out = 0;

    hr = IWICImagingFactory_CreateBitmapScaler(factory, &scaler);
    if (FAILED(hr)) goto done;
    hr = IWICBitmapScaler_Initialize(scaler, src, size, size, WICBitmapInterpolationModeFant);
    if (FAILED(hr)) goto done;

    hr = CreateStreamOnHGlobal(NULL, TRUE, &mem_stream);
    if (FAILED(hr)) goto done;

    hr = CoCreateInstance(&CLSID_WICPngEncoder, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICBitmapEncoder, (void **)&encoder);
    if (FAILED(hr)) goto done;

    hr = IWICBitmapEncoder_Initialize(encoder, mem_stream, WICBitmapEncoderNoCache);
    if (FAILED(hr)) goto done;

    hr = IWICBitmapEncoder_CreateNewFrame(encoder, &frame, &props);
    if (FAILED(hr)) goto done;

    hr = IWICBitmapFrameEncode_Initialize(frame, props);
    if (FAILED(hr)) goto done;

    hr = IWICBitmapFrameEncode_SetSize(frame, size, size);
    if (FAILED(hr)) goto done;

    {
        WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
        IWICBitmapFrameEncode_SetPixelFormat(frame, &pf);
    }

    hr = IWICBitmapFrameEncode_WriteSource(frame, (IWICBitmapSource *)scaler, NULL);
    if (FAILED(hr)) goto done;

    hr = IWICBitmapFrameEncode_Commit(frame);
    if (FAILED(hr)) goto done;

    hr = IWICBitmapEncoder_Commit(encoder);
    if (FAILED(hr)) goto done;

    if (SUCCEEDED(GetHGlobalFromStream(mem_stream, &hglob)) && hglob)
    {
        STATSTG st;
        if (SUCCEEDED(IStream_Stat(mem_stream, &st, STATFLAG_NONAME)) &&
            st.cbSize.QuadPart > 8 && st.cbSize.QuadPart <= 16 * 1024 * 1024)
        {
            void *locked = GlobalLock(hglob);
            if (locked)
            {
                DWORD bytes = (DWORD)st.cbSize.QuadPart;
                BYTE *copy = malloc(bytes);
                if (copy)
                {
                    memcpy(copy, locked, bytes);
                    *png_out = copy;
                    *len_out = bytes;
                    ok = TRUE;
                }
                GlobalUnlock(hglob);
            }
        }
    }

done:
    if (props) IPropertyBag2_Release(props);
    if (frame) IWICBitmapFrameEncode_Release(frame);
    if (encoder) IWICBitmapEncoder_Release(encoder);
    if (mem_stream) IStream_Release(mem_stream);
    if (scaler) IWICBitmapScaler_Release(scaler);
    return ok;
}

static BOOL generate_app_ico(const WCHAR *src_image, const WCHAR *dest_ico)
{
    static const UINT sizes[4] = { 256, 48, 32, 16 };
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapSource *bgra = NULL;
    BYTE *png_blobs[4] = {0};
    DWORD png_lens[4] = {0};
    UINT valid_sizes[4] = {0};
    UINT valid_count = 0, i;
    HRESULT hr;
    BOOL ok = FALSE;

    if (!src_image || !*src_image || !dest_ico || !*dest_ico) return FALSE;

    if (ends_with_ci(src_image, L".ico"))
        return CopyFileW(src_image, dest_ico, FALSE);

    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory, (void **)&factory);
    if (FAILED(hr))
    {
        WINE_WARN("CoCreateInstance(WICImagingFactory) failed: %#lx\n", hr);
        return FALSE;
    }

    hr = IWICImagingFactory_CreateDecoderFromFilename(factory, src_image, NULL, GENERIC_READ,
                                                      WICDecodeMetadataCacheOnDemand, &decoder);
    if (FAILED(hr))
    {
        WINE_WARN("WIC failed to decode logo %s: %#lx\n", debugstr_w(src_image), hr);
        goto done;
    }

    hr = IWICBitmapDecoder_GetFrame(decoder, 0, &frame);
    if (FAILED(hr)) goto done;

    hr = WICConvertBitmapSource(&GUID_WICPixelFormat32bppBGRA, (IWICBitmapSource *)frame, &bgra);
    if (FAILED(hr)) goto done;

    for (i = 0; i < ARRAY_SIZE(sizes); i++)
    {
        if (encode_scaled_png_frame(factory, bgra, sizes[i],
                                    &png_blobs[valid_count], &png_lens[valid_count]))
        {
            valid_sizes[valid_count] = sizes[i];
            valid_count++;
        }
    }

    if (valid_count > 0)
    {
        HANDLE hf = CreateFileW(dest_ico, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, NULL);
        if (hf != INVALID_HANDLE_VALUE)
        {
            struct ico_file_header hdr;
            struct ico_dir_entry entries[4];
            DWORD offset = (DWORD)(sizeof(hdr) + valid_count * sizeof(entries[0]));
            DWORD written = 0;
            BOOL w_ok = TRUE;

            hdr.idReserved = 0;
            hdr.idType = 1;
            hdr.idCount = (WORD)valid_count;

            for (i = 0; i < valid_count; i++)
            {
                memset(&entries[i], 0, sizeof(entries[i]));
                entries[i].bWidth        = (valid_sizes[i] >= 256) ? 0 : (BYTE)valid_sizes[i];
                entries[i].bHeight       = (valid_sizes[i] >= 256) ? 0 : (BYTE)valid_sizes[i];
                entries[i].wPlanes       = 1;
                entries[i].wBitCount     = 32;
                entries[i].dwBytesInRes  = png_lens[i];
                entries[i].dwImageOffset = offset;
                offset += png_lens[i];
            }

            if (!WriteFile(hf, &hdr, sizeof(hdr), &written, NULL) || written != sizeof(hdr))
                w_ok = FALSE;
            if (w_ok && (!WriteFile(hf, entries, valid_count * sizeof(entries[0]), &written, NULL) ||
                         written != valid_count * sizeof(entries[0])))
                w_ok = FALSE;
            for (i = 0; w_ok && i < valid_count; i++)
            {
                if (!WriteFile(hf, png_blobs[i], png_lens[i], &written, NULL) || written != png_lens[i])
                    w_ok = FALSE;
            }
            CloseHandle(hf);
            if (!w_ok) DeleteFileW(dest_ico);
            else ok = TRUE;
        }
    }

done:
    for (i = 0; i < valid_count; i++) free(png_blobs[i]);
    if (bgra) IWICBitmapSource_Release(bgra);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    if (factory) IWICImagingFactory_Release(factory);
    return ok;
}

static BOOL create_start_menu_shortcut(const WCHAR *name, const WCHAR *exe_path,
                                       const WCHAR *work_dir, const WCHAR *desc,
                                       const WCHAR *icon_path,
                                       WCHAR lnk_path_out[MAX_PATH])
{
    WCHAR start_dir[MAX_PATH];
    WCHAR safe_name[128];
    IShellLinkW *sl = NULL;
    IPersistFile *pf = NULL;
    HRESULT hr;

    lnk_path_out[0] = 0;
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, SHGFP_TYPE_CURRENT, start_dir)) || !start_dir[0])
        return FALSE;

    create_dir_recursive(start_dir);
    sanitize_filename(name, safe_name, ARRAY_SIZE(safe_name));
    if (!safe_name[0]) return FALSE;
    if (wcslen(start_dir) + 1 + wcslen(safe_name) + 5 >= MAX_PATH) return FALSE;
    swprintf(lnk_path_out, MAX_PATH, L"%s\\%s.lnk", start_dir, safe_name);

    hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl);
    if (FAILED(hr)) return FALSE;

    IShellLinkW_SetPath(sl, exe_path);
    IShellLinkW_SetWorkingDirectory(sl, work_dir);
    if (desc && *desc && !is_ms_resource_str(desc))
        IShellLinkW_SetDescription(sl, desc);
    IShellLinkW_SetIconLocation(sl, (icon_path && icon_path[0]) ? icon_path : exe_path, 0);

    hr = IShellLinkW_QueryInterface(sl, &IID_IPersistFile, (void **)&pf);
    if (SUCCEEDED(hr))
    {
        hr = IPersistFile_Save(pf, lnk_path_out, TRUE);
        IPersistFile_Release(pf);
    }
    IShellLinkW_Release(sl);
    return SUCCEEDED(hr);
}

static BOOL reg_query_sz(HKEY hk, const WCHAR *name, WCHAR *out, DWORD out_chars);

static BOOL is_dependency_installed(const struct appx_dependency *dep, UINT32 pkg_arch)
{
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    PACKAGE_VERSION min_ver = {0};
    int r;

    if (!dep || !dep->name || !dep->name[0]) return TRUE;
    if (dep->min_version) msix_parse_version(dep->min_version, &min_ver);

    for (r = 0; r < 2; r++)
    {
        HKEY hroot = NULL;
        DWORD idx;
        if (RegOpenKeyExW(roots[r], APPX_REG_PACKAGES_KEY, 0, KEY_READ, &hroot) != ERROR_SUCCESS)
            continue;
        for (idx = 0; ; idx++)
        {
            WCHAR sub[PACKAGE_FULL_NAME_MAX_LENGTH + 2];
            DWORD sub_len = ARRAY_SIZE(sub);
            HKEY hpkg = NULL;
            WCHAR r_name[256], r_ver_s[64], r_arch_s[32];
            PACKAGE_VERSION r_ver = {0};
            UINT32 r_arch;

            if (RegEnumKeyExW(hroot, idx, sub, &sub_len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;
            if (RegOpenKeyExW(hroot, sub, 0, KEY_READ, &hpkg) != ERROR_SUCCESS)
                continue;

            if (reg_query_sz(hpkg, L"Name", r_name, ARRAY_SIZE(r_name)) &&
                !wcsicmp(r_name, dep->name))
            {
                reg_query_sz(hpkg, L"Version", r_ver_s, ARRAY_SIZE(r_ver_s));
                reg_query_sz(hpkg, L"Architecture", r_arch_s, ARRAY_SIZE(r_arch_s));
                msix_parse_version(r_ver_s, &r_ver);
                r_arch = msix_arch_from_string(r_arch_s);
                if (r_ver.Version >= min_ver.Version &&
                    (pkg_arch == PROCESSOR_ARCHITECTURE_NEUTRAL ||
                     r_arch == PROCESSOR_ARCHITECTURE_NEUTRAL ||
                     r_arch == pkg_arch))
                {
                    RegCloseKey(hpkg);
                    RegCloseKey(hroot);
                    return TRUE;
                }
            }
            RegCloseKey(hpkg);
        }
        RegCloseKey(hroot);
    }
    return FALSE;
}

static void register_protocol_in_root(HKEY root, const WCHAR *proto, const WCHAR *exe_full)
{
    WCHAR key_path[512], proto_desc[300], cmd[MAX_PATH * 2 + 16];
    HKEY h_proto = NULL, h_cmd = NULL;

    swprintf(key_path, ARRAY_SIZE(key_path), L"Software\\Classes\\%s", proto);
    if (RegCreateKeyExW(root, key_path, 0, NULL, 0, KEY_WRITE, NULL, &h_proto, NULL) != ERROR_SUCCESS)
        return;

    swprintf(proto_desc, ARRAY_SIZE(proto_desc), L"URL:%s Protocol", proto);
    reg_set_sz(h_proto, NULL, proto_desc);
    reg_set_sz(h_proto, L"URL Protocol", L"");
    if (RegCreateKeyExW(h_proto, L"shell\\open\\command", 0, NULL, 0, KEY_WRITE,
                        NULL, &h_cmd, NULL) == ERROR_SUCCESS)
    {
        swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\" \"%%1\"", exe_full);
        reg_set_sz(h_cmd, NULL, cmd);
        RegCloseKey(h_cmd);
    }
    RegCloseKey(h_proto);
}

static void register_com_exeserver_in_root(HKEY root, const WCHAR *clsid_braced,
                                           const WCHAR *display_name, const WCHAR *cmd)
{
    WCHAR key_path[512];
    HKEY h_clsid = NULL, h_srv = NULL;

    swprintf(key_path, ARRAY_SIZE(key_path), L"Software\\Classes\\CLSID\\%s", clsid_braced);
    if (RegCreateKeyExW(root, key_path, 0, NULL, 0, KEY_WRITE, NULL, &h_clsid, NULL) != ERROR_SUCCESS)
        return;
    if (display_name && display_name[0])
        reg_set_sz(h_clsid, NULL, display_name);
    if (RegCreateKeyExW(h_clsid, L"LocalServer32", 0, NULL, 0, KEY_WRITE,
                        NULL, &h_srv, NULL) == ERROR_SUCCESS)
    {
        reg_set_sz(h_srv, NULL, cmd);
        RegCloseKey(h_srv);
    }
    RegCloseKey(h_clsid);
}

static void register_proxystub_clsid_in_root(HKEY root, const WCHAR *clsid_braced, const WCHAR *dll_full)
{
    WCHAR key_path[512];
    HKEY h_clsid = NULL, h_inproc = NULL;

    swprintf(key_path, ARRAY_SIZE(key_path), L"Software\\Classes\\CLSID\\%s", clsid_braced);
    if (RegCreateKeyExW(root, key_path, 0, NULL, 0, KEY_WRITE, NULL, &h_clsid, NULL) != ERROR_SUCCESS)
        return;
    if (RegCreateKeyExW(h_clsid, L"InprocServer32", 0, NULL, 0, KEY_WRITE,
                        NULL, &h_inproc, NULL) == ERROR_SUCCESS)
    {
        reg_set_sz(h_inproc, NULL, dll_full);
        reg_set_sz(h_inproc, L"ThreadingModel", L"Both");
        RegCloseKey(h_inproc);
    }
    RegCloseKey(h_clsid);
}

static void register_proxystub_iface_in_root(HKEY root, const WCHAR *iid_braced,
                                             const WCHAR *name, const WCHAR *clsid_braced)
{
    WCHAR key_path[512];
    HKEY h_iface = NULL, h_ps = NULL;

    swprintf(key_path, ARRAY_SIZE(key_path), L"Software\\Classes\\Interface\\%s", iid_braced);
    if (RegCreateKeyExW(root, key_path, 0, NULL, 0, KEY_WRITE, NULL, &h_iface, NULL) != ERROR_SUCCESS)
        return;
    if (name && name[0])
        reg_set_sz(h_iface, NULL, name);
    if (RegCreateKeyExW(h_iface, L"ProxyStubClsid32", 0, NULL, 0, KEY_WRITE,
                        NULL, &h_ps, NULL) == ERROR_SUCCESS)
    {
        reg_set_sz(h_ps, NULL, clsid_braced);
        RegCloseKey(h_ps);
    }
    RegCloseKey(h_iface);
}

static BOOL register_packaged_service(const struct appx_service *svc, const WCHAR *install_dir)
{
    WCHAR exe_full[MAX_PATH * 2];
    WCHAR bin_path[MAX_PATH * 2 + 256];
    const WCHAR *disp;
    const WCHAR *account = NULL;
    DWORD start_type = SERVICE_DEMAND_START;
    SC_HANDLE scm, hsvc = NULL;
    BOOL ok = FALSE;

    if (!svc || !svc->name || !svc->name[0] || !svc->executable || !svc->executable[0])
        return FALSE;

    swprintf(exe_full, ARRAY_SIZE(exe_full), L"%s\\%s", install_dir, svc->executable);
    if (svc->arguments && svc->arguments[0])
        swprintf(bin_path, ARRAY_SIZE(bin_path), L"\"%s\" %s", exe_full, svc->arguments);
    else
        swprintf(bin_path, ARRAY_SIZE(bin_path), L"\"%s\"", exe_full);

    disp = (svc->display_name && svc->display_name[0]) ? svc->display_name : svc->name;

    if (svc->startup_type)
    {
        if (!wcsicmp(svc->startup_type, L"auto"))
            start_type = SERVICE_AUTO_START;
        else if (!wcsicmp(svc->startup_type, L"disabled"))
            start_type = SERVICE_DISABLED;
    }

    if (svc->start_account)
    {
        if (!wcsicmp(svc->start_account, L"localService"))
            account = L"NT AUTHORITY\\LocalService";
        else if (!wcsicmp(svc->start_account, L"networkService"))
            account = L"NT AUTHORITY\\NetworkService";
    }

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CREATE_SERVICE | SC_MANAGER_CONNECT);
    if (!scm)
    {
        WINE_WARN("OpenSCManagerW failed (%lu) while registering service %s\n",
                  GetLastError(), debugstr_w(svc->name));
        return FALSE;
    }

    hsvc = CreateServiceW(scm, svc->name, disp, SERVICE_ALL_ACCESS,
                          SERVICE_WIN32_OWN_PROCESS, start_type, SERVICE_ERROR_NORMAL,
                          bin_path, NULL, NULL, NULL, account, NULL);
    if (hsvc)
    {
        WINE_TRACE("Created packaged service %s -> %s (start=%lu)\n",
                   debugstr_w(svc->name), debugstr_w(bin_path), start_type);
        ok = TRUE;
    }
    else if (GetLastError() == ERROR_SERVICE_EXISTS)
    {
        hsvc = OpenServiceW(scm, svc->name, SERVICE_CHANGE_CONFIG | SERVICE_QUERY_STATUS);
        if (hsvc)
        {
            if (ChangeServiceConfigW(hsvc, SERVICE_WIN32_OWN_PROCESS, start_type, SERVICE_ERROR_NORMAL,
                                     bin_path, NULL, NULL, NULL, account, NULL, disp))
            {
                WINE_TRACE("Updated packaged service %s -> %s (start=%lu)\n",
                           debugstr_w(svc->name), debugstr_w(bin_path), start_type);
                ok = TRUE;
            }
            else
            {
                WINE_WARN("ChangeServiceConfigW failed (%lu) for service %s\n",
                          GetLastError(), debugstr_w(svc->name));
            }
        }
    }
    else
    {
        WINE_WARN("CreateServiceW failed (%lu) for service %s\n",
                  GetLastError(), debugstr_w(svc->name));
    }

    if (hsvc) CloseServiceHandle(hsvc);
    CloseServiceHandle(scm);
    return ok;
}

static void start_packaged_service_if_auto(const struct appx_service *svc, const WCHAR *install_dir)
{
    WCHAR exe_full[MAX_PATH * 2];
    SC_HANDLE scm, hsvc;

    if (!svc || !svc->name || !svc->name[0] || !svc->executable || !svc->executable[0])
        return;
    if (!svc->startup_type || wcsicmp(svc->startup_type, L"auto"))
        return;

    swprintf(exe_full, ARRAY_SIZE(exe_full), L"%s\\%s", install_dir, svc->executable);
    if (GetFileAttributesW(exe_full) == INVALID_FILE_ATTRIBUTES)
        return;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm) return;

    hsvc = OpenServiceW(scm, svc->name, SERVICE_START | SERVICE_QUERY_STATUS);
    if (hsvc)
    {
        if (!StartServiceW(hsvc, 0, NULL))
        {
            DWORD err = GetLastError();
            if (err != ERROR_SERVICE_ALREADY_RUNNING)
                WINE_WARN("StartServiceW failed (%lu) for auto-start packaged service %s\n",
                          err, debugstr_w(svc->name));
        }
        CloseServiceHandle(hsvc);
    }
    CloseServiceHandle(scm);
}

static void unregister_packaged_service(const WCHAR *svc_name, const WCHAR *install_dir)
{
    SC_HANDLE scm, hsvc;
    DWORD needed = 0;
    QUERY_SERVICE_CONFIGW *cfg = NULL;
    BOOL owns_service = TRUE;

    if (!svc_name || !svc_name[0]) return;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!scm) return;

    hsvc = OpenServiceW(scm, svc_name, SERVICE_QUERY_CONFIG | SERVICE_STOP | DELETE);
    if (!hsvc)
    {
        CloseServiceHandle(scm);
        return;
    }

    if (install_dir && install_dir[0])
    {
        QueryServiceConfigW(hsvc, NULL, 0, &needed);
        if (needed > 0 && (cfg = malloc(needed)))
        {
            if (QueryServiceConfigW(hsvc, cfg, needed, &needed) && cfg->lpBinaryPathName)
            {
                const WCHAR *p = cfg->lpBinaryPathName;
                size_t dir_len = wcslen(install_dir);
                if (*p == '"') p++;
                if (wcsnicmp(p, install_dir, dir_len) != 0 ||
                    (p[dir_len] != '\\' && p[dir_len] != '/' && p[dir_len] != '"' && p[dir_len] != 0))
                    owns_service = FALSE;
            }
            free(cfg);
        }
    }

    if (owns_service)
    {
        SERVICE_STATUS st;
        ControlService(hsvc, SERVICE_CONTROL_STOP, &st);
        DeleteService(hsvc);
    }

    CloseServiceHandle(hsvc);
    CloseServiceHandle(scm);
}

static HRESULT register_package_metadata(struct msix_package_summary *summary,
                                         const WCHAR *install_dir)
{
    WCHAR key_path[512];
    HKEY hk = NULL;
    LSTATUS rc;
    WCHAR local_app[MAX_PATH] = {0};
    WCHAR pkg_data_root[MAX_PATH * 2] = {0};
    WCHAR primary_icon[MAX_PATH * 2] = {0};
    struct multi_sz_buf shortcuts = {0}, icon_files = {0}, aliases = {0}, protocols = {0};
    struct multi_sz_buf com_clsids = {0}, proxy_ifaces = {0}, services = {0};
    size_t i, j;

    /* 1. Write HKCU\Software\Wine\AppX\Packages\<PackageFullName> FIRST so
     *    GetPackagePathByFullName / mrmcorer can resolve ms-resource: strings from resources.pri */
    swprintf(key_path, ARRAY_SIZE(key_path), L"%s\\%s", APPX_REG_PACKAGES_KEY, summary->full_name);
    rc = RegCreateKeyExW(HKEY_CURRENT_USER, key_path, 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL);
    if (rc != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(rc);

    reg_set_sz(hk, L"Path", install_dir);
    reg_set_sz(hk, L"InstallLocation", install_dir);
    reg_set_sz(hk, L"PackageFullName", summary->full_name);
    reg_set_sz(hk, L"PackageFamilyName", summary->family_name);
    reg_set_sz(hk, L"Name", summary->manifest.name);
    reg_set_sz(hk, L"Publisher", summary->manifest.publisher);
    reg_set_sz(hk, L"PublisherId", summary->publisher_id);
    reg_set_sz(hk, L"Version", summary->version_str);
    reg_set_sz(hk, L"Architecture", summary->arch_str);
    reg_set_sz(hk, L"Executable", summary->primary_exe);
    reg_set_sz(hk, L"AppId", summary->primary_app_id);
    reg_set_sz(hk, L"SourcePath", summary->source_path);
    reg_set_dword(hk, L"IsMsix", summary->is_msix ? 1 : 0);
    reg_set_dword(hk, L"IsBundle", summary->is_bundle ? 1 : 0);
    reg_set_dword(hk, L"Framework", summary->manifest.is_framework ? 1 : 0);
    reg_set_dword(hk, L"ResourcePackage", summary->manifest.is_resource_package ? 1 : 0);
    if (summary->bundle_full_name[0])
        reg_set_sz(hk, L"BundleFullName", summary->bundle_full_name);

    /* 2. Resolve ms-resource: DisplayName & PublisherDisplayName via mrmcorer */
    {
        WCHAR resolved[256];
        BOOL got_disp = FALSE;

        if (summary->manifest.display_name &&
            resolve_resource_string(summary->manifest.display_name, summary->full_name,
                                    resolved, ARRAY_SIZE(resolved)))
        {
            lstrcpynW(summary->display_name, resolved, ARRAY_SIZE(summary->display_name));
            got_disp = TRUE;
        }
        if (!got_disp)
        {
            for (i = 0; i < summary->manifest.app_count; i++)
            {
                const struct appx_application *app = &summary->manifest.apps[i];
                if (!app->hide_in_app_list && app->display_name &&
                    resolve_resource_string(app->display_name, summary->full_name,
                                            resolved, ARRAY_SIZE(resolved)))
                {
                    lstrcpynW(summary->display_name, resolved, ARRAY_SIZE(summary->display_name));
                    break;
                }
            }
        }
        if (summary->manifest.publisher_display_name &&
            resolve_resource_string(summary->manifest.publisher_display_name, summary->full_name,
                                    resolved, ARRAY_SIZE(resolved)))
        {
            lstrcpynW(summary->publisher_display_name, resolved,
                      ARRAY_SIZE(summary->publisher_display_name));
        }
    }
    reg_set_sz(hk, L"DisplayName", summary->display_name);
    reg_set_sz(hk, L"PublisherDisplayName", summary->publisher_display_name);

    /* 3. Create %LOCALAPPDATA%\Packages\<FamilyName>\{LocalState,RoamingState,TempState,Settings,AC} */
    if (get_local_appdata(local_app))
    {
        WCHAR sub[MAX_PATH * 2];
        static const WCHAR * const dirs[] = { L"LocalState", L"RoamingState", L"TempState", L"Settings", L"AC" };
        swprintf(pkg_data_root, ARRAY_SIZE(pkg_data_root), L"%s\\Packages\\%s",
                 local_app, summary->family_name);
        create_dir_recursive(pkg_data_root);
        for (i = 0; i < ARRAY_SIZE(dirs); i++)
        {
            swprintf(sub, ARRAY_SIZE(sub), L"%s\\%s", pkg_data_root, dirs[i]);
            create_dir_recursive(sub);
        }
    }

    /* 4. Register Start Menu shortcuts (with WIC PNG->ICO), App Execution Aliases, and URL Protocols */
    for (i = 0; i < summary->manifest.app_count; i++)
    {
        const struct appx_application *app = &summary->manifest.apps[i];
        WCHAR exe_full[MAX_PATH * 2];

        exe_full[0] = 0;
        if (app->executable && app->executable[0])
            swprintf(exe_full, ARRAY_SIZE(exe_full), L"%s\\%s", install_dir, app->executable);

        if (!app->hide_in_app_list && exe_full[0] &&
            GetFileAttributesW(exe_full) != INVALID_FILE_ATTRIBUTES)
        {
            WCHAR res_name[256], res_desc[512];
            const WCHAR *lnk_name = summary->display_name;
            const WCHAR *lnk_desc = NULL;
            WCHAR logo_src[MAX_PATH * 2] = {0};
            WCHAR icon_ico[MAX_PATH * 2] = {0};
            WCHAR lnk_path[MAX_PATH];

            if (app->display_name &&
                resolve_resource_string(app->display_name, summary->full_name,
                                        res_name, ARRAY_SIZE(res_name)))
                lnk_name = res_name;
            if (app->description &&
                resolve_resource_string(app->description, summary->full_name,
                                        res_desc, ARRAY_SIZE(res_desc)))
                lnk_desc = res_desc;

            /* Resolve VisualElements logo (fallback <Properties><Logo>) and generate .ico */
            if ((!app->logo || !resolve_manifest_logo_path(install_dir, app->logo, logo_src)) &&
                summary->manifest.logo)
                resolve_manifest_logo_path(install_dir, summary->manifest.logo, logo_src);

            if (logo_src[0])
            {
                WCHAR safe_id[128];
                const WCHAR *ico_dir = pkg_data_root[0] ? pkg_data_root : install_dir;
                sanitize_filename(lnk_name, safe_id, ARRAY_SIZE(safe_id));
                if (!safe_id[0]) wcscpy(safe_id, app->id ? app->id : L"App");
                if (wcslen(ico_dir) + 1 + wcslen(safe_id) + 16 < ARRAY_SIZE(icon_ico))
                {
                    swprintf(icon_ico, ARRAY_SIZE(icon_ico), L"%s\\%s_%u.ico",
                             ico_dir, safe_id, (unsigned)i);
                    if (generate_app_ico(logo_src, icon_ico))
                    {
                        multi_sz_append(&icon_files, icon_ico);
                        if (!primary_icon[0]) wcscpy(primary_icon, icon_ico);
                    }
                    else
                    {
                        icon_ico[0] = 0;
                    }
                }
            }

            if (create_start_menu_shortcut(lnk_name, exe_full, install_dir, lnk_desc,
                                           icon_ico[0] ? icon_ico : exe_full, lnk_path))
                multi_sz_append(&shortcuts, lnk_path);
        }

        if (exe_full[0])
        {
            for (j = 0; j < app->alias_count; j++)
            {
                HKEY h_alias = NULL;
                swprintf(key_path, ARRAY_SIZE(key_path), L"%s\\%s", APP_PATHS_REG_KEY, app->aliases[j]);
                if (RegCreateKeyExW(HKEY_CURRENT_USER, key_path, 0, NULL, 0, KEY_WRITE,
                                    NULL, &h_alias, NULL) == ERROR_SUCCESS)
                {
                    reg_set_sz(h_alias, NULL, exe_full);
                    reg_set_sz(h_alias, L"Path", install_dir);
                    RegCloseKey(h_alias);
                    multi_sz_append(&aliases, app->aliases[j]);
                }
            }

            for (j = 0; j < app->protocol_count; j++)
            {
                const WCHAR *proto = app->protocols[j];

                if (is_reserved_protocol(proto)) continue;
                register_protocol_in_root(HKEY_LOCAL_MACHINE, proto, exe_full);
                register_protocol_in_root(HKEY_CURRENT_USER, proto, exe_full);
                multi_sz_append(&protocols, proto);
            }
        }
    }

    /* 5. Register packaged <com:ExeServer>/<com:Class> and ProxyStub CLSIDs/Interfaces
     *    in BOTH HKLM\Software\Classes and HKCU\Software\Classes */
    for (i = 0; i < summary->manifest.com_class_count; i++)
    {
        const struct appx_com_class *cc = &summary->manifest.com_classes[i];
        WCHAR clsid[64], cmd[MAX_PATH * 2 + 256];

        if (!cc->clsid || !cc->executable || !normalize_guid_braces(cc->clsid, clsid))
            continue;
        if (cc->arguments && cc->arguments[0])
            swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\\%s\" %s", install_dir, cc->executable, cc->arguments);
        else
            swprintf(cmd, ARRAY_SIZE(cmd), L"\"%s\\%s\"", install_dir, cc->executable);

        register_com_exeserver_in_root(HKEY_LOCAL_MACHINE, clsid, cc->display_name, cmd);
        register_com_exeserver_in_root(HKEY_CURRENT_USER, clsid, cc->display_name, cmd);
        multi_sz_append(&com_clsids, clsid);
    }

    for (i = 0; i < summary->manifest.proxy_stub_count; i++)
    {
        const struct appx_proxy_stub *ps = &summary->manifest.proxy_stubs[i];
        WCHAR clsid[64], dll_full[MAX_PATH * 2];

        if (!ps->clsid || !ps->path || !ps->path[0] || !normalize_guid_braces(ps->clsid, clsid))
            continue;
        swprintf(dll_full, ARRAY_SIZE(dll_full), L"%s\\%s", install_dir, ps->path);

        register_proxystub_clsid_in_root(HKEY_LOCAL_MACHINE, clsid, dll_full);
        register_proxystub_clsid_in_root(HKEY_CURRENT_USER, clsid, dll_full);
        multi_sz_append(&com_clsids, clsid);
    }

    for (i = 0; i < summary->manifest.proxy_iface_count; i++)
    {
        const struct appx_proxy_iface *pi = &summary->manifest.proxy_ifaces[i];
        WCHAR iid[64], clsid[64];

        if (!pi->iid || !pi->clsid || !normalize_guid_braces(pi->iid, iid) ||
            !normalize_guid_braces(pi->clsid, clsid))
            continue;

        register_proxystub_iface_in_root(HKEY_LOCAL_MACHINE, iid, pi->name, clsid);
        register_proxystub_iface_in_root(HKEY_CURRENT_USER, iid, pi->name, clsid);
        multi_sz_append(&proxy_ifaces, iid);
    }

    /* 5b. Register all packaged <desktop6:Service> extensions with SCM first,
     *     then start auto-start services so inter-service dependencies exist before startup. */
    for (i = 0; i < summary->manifest.service_count; i++)
    {
        const struct appx_service *svc = &summary->manifest.services[i];
        if (register_packaged_service(svc, install_dir))
            multi_sz_append(&services, svc->name);
    }
    for (i = 0; i < summary->manifest.service_count; i++)
    {
        start_packaged_service_if_auto(&summary->manifest.services[i], install_dir);
    }

    reg_set_multi_sz(hk, L"Shortcuts", &shortcuts);
    reg_set_multi_sz(hk, L"IconFiles", &icon_files);
    reg_set_multi_sz(hk, L"Aliases", &aliases);
    reg_set_multi_sz(hk, L"Protocols", &protocols);
    reg_set_multi_sz(hk, L"ComClsids", &com_clsids);
    reg_set_multi_sz(hk, L"ProxyIfaces", &proxy_ifaces);
    reg_set_multi_sz(hk, L"Services", &services);
    RegCloseKey(hk);

    free(shortcuts.data);
    free(icon_files.data);
    free(aliases.data);
    free(protocols.data);
    free(com_clsids.data);
    free(proxy_ifaces.data);
    free(services.data);

    /* 6. Write Add/Remove Programs Uninstall entry (visible in wine uninstaller & appwiz.cpl) */
    if (!summary->manifest.is_resource_package)
    {
        WCHAR sysdir[MAX_PATH], uninst_cmd[MAX_PATH + 256], quninst_cmd[MAX_PATH + 256];
        if (!GetSystemDirectoryW(sysdir, ARRAY_SIZE(sysdir)))
            wcscpy(sysdir, L"C:\\windows\\system32");

        swprintf(key_path, ARRAY_SIZE(key_path), L"%s\\%s", UNINSTALL_REG_KEY, summary->full_name);
        if (RegCreateKeyExW(HKEY_CURRENT_USER, key_path, 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL) == ERROR_SUCCESS)
        {
            reg_set_sz(hk, L"DisplayName", summary->display_name);
            reg_set_sz(hk, L"Publisher", summary->publisher_display_name);
            reg_set_sz(hk, L"DisplayVersion", summary->version_str);
            reg_set_sz(hk, L"InstallLocation", install_dir);
            swprintf(uninst_cmd, ARRAY_SIZE(uninst_cmd), L"\"%s\\msixinstaller.exe\" /u \"%s\"",
                     sysdir, summary->full_name);
            swprintf(quninst_cmd, ARRAY_SIZE(quninst_cmd), L"\"%s\\msixinstaller.exe\" /q /u \"%s\"",
                     sysdir, summary->full_name);
            reg_set_sz(hk, L"UninstallString", uninst_cmd);
            reg_set_sz(hk, L"QuietUninstallString", quninst_cmd);
            reg_set_dword(hk, L"NoModify", 1);
            reg_set_dword(hk, L"NoRepair", 1);
            if (primary_icon[0])
            {
                reg_set_sz(hk, L"DisplayIcon", primary_icon);
            }
            else if (summary->primary_exe[0])
            {
                WCHAR icon_path[MAX_PATH * 2];
                swprintf(icon_path, ARRAY_SIZE(icon_path), L"%s\\%s", install_dir, summary->primary_exe);
                reg_set_sz(hk, L"DisplayIcon", icon_path);
            }
            RegCloseKey(hk);
        }
    }

    /* 7. Warn on any missing declared <PackageDependency> */
    for (i = 0; i < summary->manifest.dep_count; i++)
    {
        const struct appx_dependency *dep = &summary->manifest.deps[i];
        if (!is_dependency_installed(dep, summary->manifest.arch))
        {
            WINE_WARN("Package %s declares missing dependency %s (MinVersion=%s)\n",
                      debugstr_w(summary->full_name), debugstr_w(dep->name),
                      debugstr_w(dep->min_version));
        }
    }

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return S_OK;
}

static void install_bundle_resources(const struct zip_reader *outer,
                                     const struct bundle_manifest *bm,
                                     const WCHAR *apps_root, BOOL is_msix)
{
    WCHAR user_lang[LOCALE_NAME_MAX_LENGTH];
    size_t i;

    if (!GetUserDefaultLocaleName(user_lang, ARRAY_SIZE(user_lang)))
        wcscpy(user_lang, L"en-US");

    for (i = 0; i < bm->package_count; i++)
    {
        const struct bundle_package_item *item = &bm->packages[i];
        struct inner_pkg_handle inner;
        const struct zip_entry *m_ent;
        BYTE *xml_bytes = NULL;
        size_t xml_size = 0;
        struct msix_package_summary res_sum;
        BOOL want = FALSE;

        if (!item->type || wcsicmp(item->type, L"resource")) continue;
        if (!item->filename || !item->filename[0]) continue;

        if (!item->first_language)
            want = TRUE; /* Scale/DXFL resource package */
        else if (!wcsicmp(item->first_language, user_lang) ||
                 (wcsnicmp(item->first_language, user_lang, 2) == 0 && item->first_language[2] == 0) ||
                 item->has_en_us)
            want = TRUE;

        if (!want) continue;

        if (FAILED(open_inner_bundle_package(outer, item->filename, &inner)))
            continue;

        m_ent = zip_find_entry(&inner.zr, "AppxManifest.xml");
        if (m_ent && SUCCEEDED(zip_read_entry_alloc(&inner.zr, m_ent, MAX_MANIFEST_BYTES, &xml_bytes, &xml_size)))
        {
            memset(&res_sum, 0, sizeof(res_sum));
            res_sum.is_msix = is_msix;
            res_sum.is_bundle = TRUE;
            if (SUCCEEDED(msix_parse_appx_manifest(xml_bytes, xml_size, &res_sum.manifest)) &&
                SUCCEEDED(compute_package_identities(&res_sum.manifest, res_sum.full_name,
                                                     res_sum.family_name, res_sum.publisher_id)))
            {
                res_sum.manifest.is_resource_package = TRUE;
                populate_summary_fields(&res_sum);
                if (wcslen(apps_root) + 1 + wcslen(res_sum.full_name) + 1 < MAX_PATH)
                {
                    swprintf(res_sum.install_dir, MAX_PATH, L"%s\\%s", apps_root, res_sum.full_name);
                    if (SUCCEEDED(extract_zip_to_directory(&inner.zr, res_sum.install_dir, NULL, NULL, 0, 0)))
                        register_package_metadata(&res_sum, res_sum.install_dir);
                }
                msix_free_summary(&res_sum);
            }
            free(xml_bytes);
        }
        close_inner_pkg(&inner);
    }
}

HRESULT msix_install_package(const WCHAR *path, UINT32 target_arch, BOOL exact_arch,
                             msix_progress_cb progress_cb, void *progress_ctx,
                             struct msix_package_summary *summary_out)
{
    struct msix_package_summary summary;
    struct zip_reader outer;
    WCHAR apps_root[MAX_PATH];
    HRESULT hr;

    report_progress(progress_cb, progress_ctx, L"Inspecting package...", 5);
    hr = msix_inspect_package(path, target_arch, exact_arch, &summary);
    if (FAILED(hr)) return hr;

    /* Loose AppxManifest.xml registration (DevelopmentMode / RegisterPackageAsync) */
    if (summary.is_loose_manifest)
    {
        report_progress(progress_cb, progress_ctx, L"Registering package...", 80);
        hr = register_package_metadata(&summary, summary.install_dir);
        if (SUCCEEDED(hr))
        {
            report_progress(progress_cb, progress_ctx, L"Installation complete.", 100);
            if (summary_out) *summary_out = summary;
            else msix_free_summary(&summary);
        }
        else
        {
            msix_free_summary(&summary);
        }
        return hr;
    }

    get_windowsapps_root(apps_root);
    if (!create_dir_recursive(apps_root))
    {
        DWORD err = GetLastError();
        msix_free_summary(&summary);
        return HRESULT_FROM_WIN32(err);
    }

    report_progress(progress_cb, progress_ctx, L"Opening package archive...", 10);
    hr = zip_open_file(summary.source_path, &outer);
    if (FAILED(hr))
    {
        msix_free_summary(&summary);
        return hr;
    }

    if (summary.is_bundle)
    {
        struct inner_pkg_handle inner;

        report_progress(progress_cb, progress_ctx, L"Opening architecture package from bundle...", 15);
        hr = open_inner_bundle_package(&outer, summary.selected_inner_name, &inner);
        if (FAILED(hr))
        {
            zip_close(&outer);
            msix_free_summary(&summary);
            return hr;
        }

        hr = extract_zip_to_directory(&inner.zr, summary.install_dir, progress_cb, progress_ctx, 20, 82);
        close_inner_pkg(&inner);
        if (FAILED(hr))
        {
            zip_close(&outer);
            msix_free_summary(&summary);
            return hr;
        }

        report_progress(progress_cb, progress_ctx, L"Installing resource packages...", 85);
        install_bundle_resources(&outer, &summary.bundle, apps_root, summary.is_msix);
    }
    else
    {
        hr = extract_zip_to_directory(&outer, summary.install_dir, progress_cb, progress_ctx, 15, 85);
        if (FAILED(hr))
        {
            zip_close(&outer);
            msix_free_summary(&summary);
            return hr;
        }
    }

    zip_close(&outer);

    report_progress(progress_cb, progress_ctx, L"Registering package...", 90);
    hr = register_package_metadata(&summary, summary.install_dir);
    if (FAILED(hr))
    {
        msix_free_summary(&summary);
        return hr;
    }

    summary.already_installed = TRUE;
    report_progress(progress_cb, progress_ctx, L"Installation complete.", 100);
    if (summary_out) *summary_out = summary;
    else msix_free_summary(&summary);
    return S_OK;
}

static WCHAR *reg_query_multi_sz(HKEY hk, const WCHAR *name)
{
    DWORD type = 0, cb = 0;
    WCHAR *buf;

    if (RegQueryValueExW(hk, name, NULL, &type, NULL, &cb) != ERROR_SUCCESS ||
        type != REG_MULTI_SZ || cb < sizeof(WCHAR) || cb > 65536)
        return NULL;

    buf = calloc(1, cb + 2 * sizeof(WCHAR));
    if (!buf) return NULL;
    if (RegQueryValueExW(hk, name, NULL, &type, (BYTE *)buf, &cb) != ERROR_SUCCESS)
    {
        free(buf);
        return NULL;
    }
    return buf;
}

static BOOL reg_query_sz(HKEY hk, const WCHAR *name, WCHAR *out, DWORD out_chars)
{
    DWORD type = 0, cb = out_chars * sizeof(WCHAR);
    out[0] = 0;
    if (RegQueryValueExW(hk, name, NULL, &type, (BYTE *)out, &cb) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ))
    {
        out[0] = 0;
        return FALSE;
    }
    out[out_chars - 1] = 0;
    return TRUE;
}

HRESULT msix_uninstall_package(const WCHAR *full_name, BOOL preserve_app_data)
{
    WCHAR key_path[512];
    WCHAR install_dir[MAX_PATH] = {0};
    WCHAR family_name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1] = {0};
    WCHAR apps_root[MAX_PATH];
    HKEY hk = NULL;
    WCHAR *msz;

    if (!full_name || !*full_name) return E_INVALIDARG;

    swprintf(key_path, ARRAY_SIZE(key_path), L"%s\\%s", APPX_REG_PACKAGES_KEY, full_name);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, key_path, 0, KEY_READ, &hk) != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);

    reg_query_sz(hk, L"InstallLocation", install_dir, ARRAY_SIZE(install_dir));
    if (!install_dir[0])
        reg_query_sz(hk, L"Path", install_dir, ARRAY_SIZE(install_dir));
    reg_query_sz(hk, L"PackageFamilyName", family_name, ARRAY_SIZE(family_name));

    /* Clean up Start Menu shortcuts */
    if ((msz = reg_query_multi_sz(hk, L"Shortcuts")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
            DeleteFileW(p);
        free(msz);
    }

    /* Clean up generated .ico files */
    if ((msz = reg_query_multi_sz(hk, L"IconFiles")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
            DeleteFileW(p);
        free(msz);
    }

    /* Clean up App Execution Aliases */
    if ((msz = reg_query_multi_sz(hk, L"Aliases")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
        {
            WCHAR akey[512];
            swprintf(akey, ARRAY_SIZE(akey), L"%s\\%s", APP_PATHS_REG_KEY, p);
            RegDeleteTreeW(HKEY_CURRENT_USER, akey);
        }
        free(msz);
    }

    /* Clean up URL protocols from both HKCU and HKLM */
    if ((msz = reg_query_multi_sz(hk, L"Protocols")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
        {
            WCHAR pkey[512];
            swprintf(pkey, ARRAY_SIZE(pkey), L"Software\\Classes\\%s", p);
            RegDeleteTreeW(HKEY_CURRENT_USER, pkey);
            RegDeleteTreeW(HKEY_LOCAL_MACHINE, pkey);
        }
        free(msz);
    }

    /* Clean up packaged COM CLSIDs from both HKCU and HKLM */
    if ((msz = reg_query_multi_sz(hk, L"ComClsids")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
        {
            WCHAR ckey[512];
            swprintf(ckey, ARRAY_SIZE(ckey), L"Software\\Classes\\CLSID\\%s", p);
            RegDeleteTreeW(HKEY_CURRENT_USER, ckey);
            RegDeleteTreeW(HKEY_LOCAL_MACHINE, ckey);
        }
        free(msz);
    }

    /* Clean up packaged ProxyStub interfaces from both HKCU and HKLM */
    if ((msz = reg_query_multi_sz(hk, L"ProxyIfaces")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
        {
            WCHAR ikey[512];
            swprintf(ikey, ARRAY_SIZE(ikey), L"Software\\Classes\\Interface\\%s", p);
            RegDeleteTreeW(HKEY_CURRENT_USER, ikey);
            RegDeleteTreeW(HKEY_LOCAL_MACHINE, ikey);
        }
        free(msz);
    }

    /* Clean up packaged SCM services still pointing to this package */
    if ((msz = reg_query_multi_sz(hk, L"Services")))
    {
        const WCHAR *p;
        for (p = msz; *p; p += wcslen(p) + 1)
            unregister_packaged_service(p, install_dir);
        free(msz);
    }

    RegCloseKey(hk);

    /* Remove registry entries */
    RegDeleteTreeW(HKEY_CURRENT_USER, key_path);

    swprintf(key_path, ARRAY_SIZE(key_path), L"%s\\%s", UNINSTALL_REG_KEY, full_name);
    RegDeleteTreeW(HKEY_CURRENT_USER, key_path);

    /* Remove installed directory only if it resides safely inside WindowsApps */
    if (install_dir[0] && get_windowsapps_root(apps_root))
    {
        size_t rlen = wcslen(apps_root);
        if (!wcsnicmp(install_dir, apps_root, rlen) &&
            install_dir[rlen] == '\\' && install_dir[rlen + 1] != 0)
        {
            remove_dir_recursive(install_dir);
        }
    }

    /* Optionally clean up LocalAppData package folder */
    if (!preserve_app_data && family_name[0])
    {
        WCHAR local_app[MAX_PATH], pkg_data[MAX_PATH * 2];
        if (get_local_appdata(local_app))
        {
            swprintf(pkg_data, ARRAY_SIZE(pkg_data), L"%s\\Packages\\%s", local_app, family_name);
            remove_dir_recursive(pkg_data);
        }
    }

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return S_OK;
}

HRESULT msix_list_installed_packages(struct msix_installed_entry **entries_out, size_t *count_out)
{
    static const HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    struct msix_installed_entry *list = NULL;
    size_t count = 0;
    int r;

    *entries_out = NULL;
    *count_out = 0;

    for (r = 0; r < 2; r++)
    {
        HKEY hroot = NULL;
        DWORD idx;

        if (RegOpenKeyExW(roots[r], APPX_REG_PACKAGES_KEY, 0, KEY_READ, &hroot) != ERROR_SUCCESS)
            continue;

        for (idx = 0; ; idx++)
        {
            WCHAR sub[PACKAGE_FULL_NAME_MAX_LENGTH + 2];
            DWORD sub_len = ARRAY_SIZE(sub);
            HKEY hpkg = NULL;
            struct msix_installed_entry *arr;
            struct msix_installed_entry *e;
            DWORD dw = 0, cb = sizeof(dw);
            size_t k;
            BOOL dup = FALSE;

            if (RegEnumKeyExW(hroot, idx, sub, &sub_len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
                break;

            for (k = 0; k < count; k++)
            {
                if (!wcsicmp(list[k].full_name, sub)) { dup = TRUE; break; }
            }
            if (dup) continue;

            if (RegOpenKeyExW(hroot, sub, 0, KEY_READ, &hpkg) != ERROR_SUCCESS)
                continue;

            arr = realloc(list, (count + 1) * sizeof(*arr));
            if (!arr)
            {
                RegCloseKey(hpkg);
                RegCloseKey(hroot);
                free(list);
                return E_OUTOFMEMORY;
            }
            list = arr;
            e = &list[count++];
            memset(e, 0, sizeof(*e));

            lstrcpynW(e->full_name, sub, ARRAY_SIZE(e->full_name));
            reg_query_sz(hpkg, L"PackageFamilyName", e->family_name, ARRAY_SIZE(e->family_name));
            reg_query_sz(hpkg, L"DisplayName", e->display_name, ARRAY_SIZE(e->display_name));
            reg_query_sz(hpkg, L"Version", e->version, ARRAY_SIZE(e->version));
            reg_query_sz(hpkg, L"Architecture", e->arch, ARRAY_SIZE(e->arch));
            if (!reg_query_sz(hpkg, L"InstallLocation", e->install_dir, ARRAY_SIZE(e->install_dir)))
                reg_query_sz(hpkg, L"Path", e->install_dir, ARRAY_SIZE(e->install_dir));
            reg_query_sz(hpkg, L"Executable", e->executable, ARRAY_SIZE(e->executable));
            cb = sizeof(dw);
            if (RegQueryValueExW(hpkg, L"IsMsix", NULL, NULL, (BYTE *)&dw, &cb) == ERROR_SUCCESS)
                e->is_msix = (dw != 0);
            cb = sizeof(dw);
            if (RegQueryValueExW(hpkg, L"IsBundle", NULL, NULL, (BYTE *)&dw, &cb) == ERROR_SUCCESS)
                e->is_bundle = (dw != 0);

            RegCloseKey(hpkg);
        }
        RegCloseKey(hroot);
    }

    *entries_out = list;
    *count_out = count;
    return S_OK;
}

HRESULT msix_launch_installed_app(const struct msix_package_summary *summary)
{
    WCHAR exe_path[MAX_PATH * 2];
    HINSTANCE hinst;

    if (!summary || !summary->install_dir[0] || !summary->primary_exe[0])
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    swprintf(exe_path, ARRAY_SIZE(exe_path), L"%s\\%s", summary->install_dir, summary->primary_exe);
    if (GetFileAttributesW(exe_path) == INVALID_FILE_ATTRIBUTES)
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    SetEnvironmentVariableW(L"WINE_PACKAGE_FULL_NAME", summary->full_name);
    SetEnvironmentVariableW(L"WINE_PACKAGE_PATH", summary->install_dir);
    if (summary->primary_app_id[0])
        SetEnvironmentVariableW(L"WINE_APPX_APPID", summary->primary_app_id);

    hinst = ShellExecuteW(NULL, L"open", exe_path, NULL, summary->install_dir, SW_SHOWNORMAL);
    if ((INT_PTR)hinst <= 32)
        return E_FAIL;
    return S_OK;
}
