/*
 * Copyright 2012 Austin English
 * Copyright 2015 Michael Müller
 * Copyright 2015 Sebastian Lackner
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

#include <windows.h>
#include <fcntl.h>
#include <fdi.h>
#include <shlwapi.h>
#include <wctype.h>

#include "shlobj.h"
#include "wine/debug.h"
#include "wine/list.h"
#include "wusa.h"

WINE_DEFAULT_DEBUG_CHANNEL(wusa);

struct strbuf
{
    WCHAR *buf;
    DWORD pos;
    DWORD len;
};

struct installer_tempdir
{
    struct list entry;
    WCHAR *path;
};

#define WU_S_ALREADY_INSTALLED    0x00240006u
#define WU_S_ALREADY_UNINSTALLED  0x00240007u
#define WU_E_NOT_APPLICABLE       0x80240017u
#define CBS_REG_PACKAGES          L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\Packages"

enum restart_mode
{
    RESTART_MODE_DEFAULT = 0,
    RESTART_MODE_NORESTART,
    RESTART_MODE_FORCERESTART,
    RESTART_MODE_WARNRESTART,
    RESTART_MODE_PROMPTRESTART,
};

struct installer_state
{
    BOOL norestart;
    BOOL quiet;
    BOOL uninstall;
    enum restart_mode restart;
    DWORD warn_seconds;
    const WCHAR *extract_dir;
    const WCHAR *kb_id;
    const WCHAR *log_path;
    struct list tempdirs;
    struct list assemblies;
    struct assembly_entry **assembly_buckets;
    DWORD assembly_bucket_count;
    DWORD assembly_count;
    struct list updates;
};

static void * CDECL cabinet_alloc(ULONG cb)
{
    return malloc(cb);
}

static void CDECL cabinet_free(void *pv)
{
    free(pv);
}

static INT_PTR CDECL cabinet_open(char *pszFile, int oflag, int pmode)
{
    DWORD dwAccess = 0;
    DWORD dwShareMode = 0;
    DWORD dwCreateDisposition = OPEN_EXISTING;

    switch (oflag & _O_ACCMODE)
    {
    case _O_RDONLY:
        dwAccess = GENERIC_READ;
        dwShareMode = FILE_SHARE_READ | FILE_SHARE_DELETE;
        break;
    case _O_WRONLY:
        dwAccess = GENERIC_WRITE;
        dwShareMode = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        break;
    case _O_RDWR:
        dwAccess = GENERIC_READ | GENERIC_WRITE;
        dwShareMode = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        break;
    }

    if ((oflag & (_O_CREAT | _O_EXCL)) == (_O_CREAT | _O_EXCL))
        dwCreateDisposition = CREATE_NEW;
    else if (oflag & _O_CREAT)
        dwCreateDisposition = CREATE_ALWAYS;

    return (INT_PTR)CreateFileA(pszFile, dwAccess, dwShareMode, NULL, dwCreateDisposition, 0, NULL);
}

static UINT CDECL cabinet_read(INT_PTR hf, void *pv, UINT cb)
{
    HANDLE handle = (HANDLE)hf;
    DWORD read;

    if (ReadFile(handle, pv, cb, &read, NULL))
        return read;

    return (UINT)-1;
}

static UINT CDECL cabinet_write(INT_PTR hf, void *pv, UINT cb)
{
    HANDLE handle = (HANDLE)hf;
    DWORD written;

    if (WriteFile(handle, pv, cb, &written, NULL))
        return written;

    return (UINT)-1;
}

static int CDECL cabinet_close(INT_PTR hf)
{
    HANDLE handle = (HANDLE)hf;
    return CloseHandle(handle) ? 0 : -1;
}

static LONG CDECL cabinet_seek(INT_PTR hf, LONG dist, int seektype)
{
    HANDLE handle = (HANDLE)hf;
    /* flags are compatible and so are passed straight through */
    return SetFilePointer(handle, dist, NULL, seektype);
}

static WCHAR *path_combine(const WCHAR *path, const WCHAR *filename)
{
    WCHAR *result;
    DWORD length;

    if (!path || !filename) return NULL;
    length = lstrlenW(path) + lstrlenW(filename) + 2;
    if (!(result = malloc(length * sizeof(WCHAR)))) return NULL;

    lstrcpyW(result, path);
    if (result[0] && result[lstrlenW(result) - 1] != '\\') lstrcatW(result, L"\\");
    lstrcatW(result, filename);
    return result;
}

static BOOL is_safe_relative_cab_path(WCHAR *name)
{
    WCHAR *p;

    if (!name || !name[0]) return FALSE;
    if (name[0] == '\\' || name[0] == '/') return FALSE;
    for (p = name; *p; p++)
    {
        if (*p < 0x20 || *p == ':') return FALSE;
        if (*p == '/') *p = '\\';
    }
    p = name;
    while (*p)
    {
        WCHAR *seg = p, *end;
        while (*p && *p != '\\') p++;
        end = p;
        while (end > seg && (end[-1] == ' ' || end[-1] == '.')) end--;
        if (end == seg && (p - seg) >= 2 && seg[0] == '.' && seg[1] == '.')
            return FALSE;
        if ((end - seg) == 2 && seg[0] == '.' && seg[1] == '.')
            return FALSE;
        while (*p == '\\') p++;
    }
    return TRUE;
}

static WCHAR *get_uncompressed_path(PFDINOTIFICATION pfdin)
{
    WCHAR *file = strdupAtoW(pfdin->psz1);
    WCHAR *path = NULL;
    if (file && is_safe_relative_cab_path(file))
        path = path_combine(pfdin->pv, file);
    free(file);
    return path;
}

static BOOL is_directory(const WCHAR *path)
{
    DWORD attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return FALSE;
    return (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

static BOOL create_directory(const WCHAR *path)
{
    if (is_directory(path)) return TRUE;
    if (CreateDirectoryW(path, NULL)) return TRUE;
    return (GetLastError() == ERROR_ALREADY_EXISTS);
}

static BOOL create_parent_directory(const WCHAR *filename)
{
    WCHAR *p, *path = wcsdup(filename);
    BOOL ret = FALSE;

    if (!path) return FALSE;
    if (!PathRemoveFileSpecW(path)) goto done;
    if (is_directory(path))
    {
        ret = TRUE;
        goto done;
    }

    for (p = path; *p; p++)
    {
        if (*p != '\\') continue;
        *p = 0;
        if (!create_directory(path)) goto done;
        *p = '\\';
    }
    ret = create_directory(path);

done:
    free(path);
    return ret;
}

static INT_PTR cabinet_copy_file(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    HANDLE handle = INVALID_HANDLE_VALUE;
    WCHAR *file;
    DWORD attrs;

    if (!(file = get_uncompressed_path(pfdin)))
        return -1;

    TRACE("Extracting %s -> %s\n", debugstr_a(pfdin->psz1), debugstr_w(file));

    if (create_parent_directory(file))
    {
        attrs = pfdin->attribs;
        if (!attrs) attrs = FILE_ATTRIBUTE_NORMAL;
        handle = CreateFileW(file, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, attrs, NULL);
    }

    free(file);
    return (handle != INVALID_HANDLE_VALUE) ? (INT_PTR)handle : -1;
}

static INT_PTR cabinet_close_file_info(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    HANDLE handle = (HANDLE)pfdin->hf;
    CloseHandle(handle);
    return 1;
}

static INT_PTR CDECL cabinet_notify(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    switch (fdint)
    {
    case fdintPARTIAL_FILE:
        FIXME("fdintPARTIAL_FILE not implemented\n");
        return -1;

    case fdintNEXT_CABINET:
        FIXME("fdintNEXT_CABINET not implemented\n");
        return -1;

    case fdintCOPY_FILE:
        return cabinet_copy_file(fdint, pfdin);

    case fdintCLOSE_FILE_INFO:
        return cabinet_close_file_info(fdint, pfdin);

    default:
        return 0;
    }
}

static BOOL extract_cabinet(const WCHAR *filename, const WCHAR *destination)
{
    char *filenameA = NULL;
    BOOL ret = FALSE;
    HFDI hfdi;
    ERF erf;

    hfdi = FDICreate(cabinet_alloc, cabinet_free, cabinet_open, cabinet_read,
                     cabinet_write, cabinet_close, cabinet_seek, 0, &erf);
    if (!hfdi) return FALSE;

    if ((filenameA = strdupWtoA(filename)))
    {
        ret = FDICopy(hfdi, filenameA, (char *)"", 0, cabinet_notify, NULL, (void *)destination);
        free(filenameA);
    }

    FDIDestroy(hfdi);
    return ret;
}

static const WCHAR *create_temp_directory(struct installer_state *state)
{
    static UINT id;
    struct installer_tempdir *entry;
    WCHAR tmp[MAX_PATH];
    DWORD tlen;

    tlen = GetTempPathW(ARRAY_SIZE(tmp), tmp);
    if (!tlen || tlen >= ARRAY_SIZE(tmp)) return NULL;
    if (!(entry = malloc(sizeof(*entry)))) return NULL;
    if (!(entry->path = malloc((MAX_PATH + 20) * sizeof(WCHAR))))
    {
        free(entry);
        return NULL;
    }
    for (;;)
    {
        if (!GetTempFileNameW(tmp, L"msu", ++id, entry->path))
        {
            free(entry->path);
            free(entry);
            return NULL;
        }
        if (CreateDirectoryW(entry->path, NULL)) break;
    }

    list_add_tail(&state->tempdirs, &entry->entry);
    return entry->path;
}

static BOOL delete_directory(const WCHAR *path)
{
    WIN32_FIND_DATAW data;
    WCHAR *full_path;
    HANDLE search;

    if (!(full_path = path_combine(path, L"*"))) return FALSE;
    search = FindFirstFileW(full_path, &data);
    free(full_path);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcscmp(data.cFileName, L".")) continue;
            if (!wcscmp(data.cFileName, L"..")) continue;
            if (!(full_path = path_combine(path, data.cFileName))) continue;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                    RemoveDirectoryW(full_path);
                else
                    delete_directory(full_path);
            }
            else
                DeleteFileW(full_path);
            free(full_path);
        }
        while (FindNextFileW(search, &data));
        FindClose(search);
    }

    return RemoveDirectoryW(path);
}

static void installer_cleanup(struct installer_state *state)
{
    struct installer_tempdir *tempdir, *tempdir2;
    struct assembly_entry *assembly, *assembly2;
    struct dependency_entry *dependency, *dependency2;

    free(state->assembly_buckets);
    state->assembly_buckets = NULL;
    state->assembly_bucket_count = 0;
    state->assembly_count = 0;

    LIST_FOR_EACH_ENTRY_SAFE(tempdir, tempdir2, &state->tempdirs, struct installer_tempdir, entry)
    {
        list_remove(&tempdir->entry);
        delete_directory(tempdir->path);
        free(tempdir->path);
        free(tempdir);
    }
    LIST_FOR_EACH_ENTRY_SAFE(assembly, assembly2, &state->assemblies, struct assembly_entry, entry)
    {
        list_remove(&assembly->entry);
        free_assembly(assembly);
    }
    LIST_FOR_EACH_ENTRY_SAFE(dependency, dependency2, &state->updates, struct dependency_entry, entry)
    {
        list_remove(&dependency->entry);
        free_dependency(dependency);
    }
}

static DWORD hash_wstr_ci(const WCHAR *s)
{
    DWORD h = 2166136261u;
    for (; *s; s++)
    {
        WCHAR c = *s;
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
        else if (c >= 0x80) c = towlower(c);
        h ^= (DWORD)c;
        h *= 16777619u;
    }
    return h;
}

static void assembly_hash_add(struct installer_state *state, struct assembly_entry *assembly)
{
    DWORD mask, slot;

    if (!assembly->identity.name) return;
    state->assembly_count++;

    if (!state->assembly_bucket_count ||
        (ULONGLONG)state->assembly_count * 10 >= (ULONGLONG)state->assembly_bucket_count * 7)
    {
        DWORD new_cap = state->assembly_bucket_count ? state->assembly_bucket_count * 2 : 64;
        struct assembly_entry **new_buckets;
        struct assembly_entry *cur;

        if (state->assembly_count > 1 && !state->assembly_buckets) return;
        if (!(new_buckets = calloc(new_cap, sizeof(*new_buckets))))
        {
            free(state->assembly_buckets);
            state->assembly_buckets = NULL;
            state->assembly_bucket_count = 0;
            return;
        }
        mask = new_cap - 1;
        LIST_FOR_EACH_ENTRY(cur, &state->assemblies, struct assembly_entry, entry)
        {
            if (!cur->identity.name) continue;
            slot = hash_wstr_ci(cur->identity.name) & mask;
            while (new_buckets[slot]) slot = (slot + 1) & mask;
            new_buckets[slot] = cur;
        }
        free(state->assembly_buckets);
        state->assembly_buckets = new_buckets;
        state->assembly_bucket_count = new_cap;
        return;
    }

    mask = state->assembly_bucket_count - 1;
    slot = hash_wstr_ci(assembly->identity.name) & mask;
    while (state->assembly_buckets[slot]) slot = (slot + 1) & mask;
    state->assembly_buckets[slot] = assembly;
}

static BOOL str_ends_with(const WCHAR *str, const WCHAR *suffix)
{
    DWORD str_len = lstrlenW(str), suffix_len = lstrlenW(suffix);
    if (suffix_len > str_len) return FALSE;
    return !wcsicmp(str + str_len - suffix_len, suffix);
}

static BOOL load_assemblies_from_cab(const WCHAR *filename, struct installer_state *state)
{
    struct assembly_entry *assembly;
    const WCHAR *temp_path;
    WIN32_FIND_DATAW data;
    HANDLE search;
    WCHAR *path;

    TRACE("Processing cab file %s\n", debugstr_w(filename));

    if (!(temp_path = create_temp_directory(state))) return FALSE;
    if (!extract_cabinet(filename, temp_path))
    {
        ERR("Failed to extract %s\n", debugstr_w(filename));
        return FALSE;
    }

    if (!(path = path_combine(temp_path, L"_manifest_.cix.xml"))) return FALSE;
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
    {
        FIXME("Cabinet uses proprietary msdelta file compression which is not (yet) supported\n");
        FIXME("Installation of msu file will most likely fail\n");
    }
    free(path);

    if (!(path = path_combine(temp_path, L"*"))) return FALSE;
    search = FindFirstFileW(path, &data);
    free(path);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!str_ends_with(data.cFileName, L".manifest") &&
                !str_ends_with(data.cFileName, L".mum")) continue;
            if (!(path = path_combine(temp_path, data.cFileName))) continue;
            if ((assembly = load_manifest(path)))
            {
                list_add_tail(&state->assemblies, &assembly->entry);
                assembly_hash_add(state, assembly);
            }
            free(path);
        }
        while (FindNextFileW(search, &data));
        FindClose(search);
    }

    return TRUE;
}

static BOOL compare_assembly_string(const WCHAR *str1, const WCHAR *str2)
{
    return !wcscmp(str1, str2) || !wcscmp(str1, L"*") || !wcscmp(str2, L"*");
}

static struct assembly_entry *lookup_assembly(struct installer_state *state, struct assembly_identity *identity)
{
    struct assembly_entry *assembly;

    if (state->assembly_buckets && state->assembly_bucket_count && identity->name)
    {
        DWORD mask = state->assembly_bucket_count - 1;
        DWORD slot = hash_wstr_ci(identity->name) & mask;

        while ((assembly = state->assembly_buckets[slot]))
        {
            if (!wcsicmp(assembly->identity.name, identity->name) &&
                compare_assembly_string(assembly->identity.architecture, identity->architecture) &&
                compare_assembly_string(assembly->identity.language, identity->language) &&
                compare_assembly_string(assembly->identity.pubkey_token, identity->pubkey_token))
            {
                if (!compare_assembly_string(assembly->identity.version, identity->version))
                {
                    WARN("Ignoring version difference for %s (expected %s, found %s)\n",
                         debugstr_w(identity->name), debugstr_w(identity->version), debugstr_w(assembly->identity.version));
                }
                return assembly;
            }
            slot = (slot + 1) & mask;
        }
        return NULL;
    }

    LIST_FOR_EACH_ENTRY(assembly, &state->assemblies, struct assembly_entry, entry)
    {
        if (wcsicmp(assembly->identity.name, identity->name)) continue;
        if (!compare_assembly_string(assembly->identity.architecture, identity->architecture)) continue;
        if (!compare_assembly_string(assembly->identity.language, identity->language)) continue;
        if (!compare_assembly_string(assembly->identity.pubkey_token, identity->pubkey_token)) continue;
        if (!compare_assembly_string(assembly->identity.version, identity->version))
        {
            WARN("Ignoring version difference for %s (expected %s, found %s)\n",
                 debugstr_w(identity->name), debugstr_w(identity->version), debugstr_w(assembly->identity.version));
        }
        return assembly;
    }

    return NULL;
}

static WCHAR *get_assembly_source(struct assembly_entry *assembly)
{
    WCHAR *p, *path = wcsdup(assembly->filename);
    if (path && (p = wcsrchr(path, '.'))) *p = 0;
    return path;
}

static BOOL strbuf_init(struct strbuf *buf)
{
    buf->pos = 0;
    buf->len = 64;
    buf->buf = malloc(buf->len * sizeof(WCHAR));
    return buf->buf != NULL;
}

static void strbuf_free(struct strbuf *buf)
{
    free(buf->buf);
    buf->buf = NULL;
}

static BOOL strbuf_append(struct strbuf *buf, const WCHAR *str, DWORD len)
{
    DWORD new_len;
    WCHAR *new_buf;

    if (!buf->buf) return FALSE;
    if (!str) return TRUE;

    if (len == ~0U) len = lstrlenW(str);
    if (buf->pos + len + 1 > buf->len)
    {
        new_len = max(buf->pos + len + 1, buf->len * 2);
        new_buf = realloc(buf->buf, new_len * sizeof(WCHAR));
        if (!new_buf)
        {
            strbuf_free(buf);
            return FALSE;
        }
        buf->buf = new_buf;
        buf->len = new_len;
    }

    memcpy(&buf->buf[buf->pos], str, len * sizeof(WCHAR));
    buf->buf[buf->pos + len] = 0;
    buf->pos += len;
    return TRUE;
}

static BOOL assembly_is_wow64(const struct assembly_entry *assembly)
{
#ifdef __x86_64__
    return !wcsicmp(assembly->identity.architecture, L"x86") || !wcsicmp(assembly->identity.architecture, L"wow64");
#endif
    return FALSE;
}

static BOOL get_cached_csidl_path(int csidl, WCHAR *out_path)
{
    static struct
    {
        int csidl;
        WCHAR path[MAX_PATH];
    } cache[16];
    static DWORD cache_count;
    DWORD i;

    for (i = 0; i < cache_count; i++)
    {
        if (cache[i].csidl == csidl)
        {
            wcscpy(out_path, cache[i].path);
            return TRUE;
        }
    }

    if (!SHGetSpecialFolderPathW(NULL, out_path, csidl, TRUE))
        return FALSE;

    if (cache_count < ARRAY_SIZE(cache))
    {
        cache[cache_count].csidl = csidl;
        wcscpy(cache[cache_count].path, out_path);
        cache_count++;
    }
    return TRUE;
}

static WCHAR *lookup_expression(struct assembly_entry *assembly, const WCHAR *key)
{
    WCHAR path[MAX_PATH + 16];
    const WCHAR *suffix = NULL;
    int csidl = 0;

    if (!wcsicmp(key, L"runtime.system32"))
    {
        csidl = assembly_is_wow64(assembly) ? CSIDL_SYSTEMX86 : CSIDL_SYSTEM;
    }
    else if (!wcsicmp(key, L"runtime.drivers"))
    {
        csidl = assembly_is_wow64(assembly) ? CSIDL_SYSTEMX86 : CSIDL_SYSTEM;
        suffix = L"\\drivers";
    }
    else if (!wcsicmp(key, L"runtime.wbem"))
    {
        csidl = assembly_is_wow64(assembly) ? CSIDL_SYSTEMX86 : CSIDL_SYSTEM;
        suffix = L"\\wbem";
    }
    else if (!wcsicmp(key, L"runtime.windows")) csidl = CSIDL_WINDOWS;
    else if (!wcsicmp(key, L"runtime.inf")) { csidl = CSIDL_WINDOWS; suffix = L"\\inf"; }
    else if (!wcsicmp(key, L"runtime.programfiles"))
    {
        if (assembly_is_wow64(assembly)) csidl = CSIDL_PROGRAM_FILESX86;
        else csidl = CSIDL_PROGRAM_FILES;
    }
    else if (!wcsicmp(key, L"runtime.commonfiles"))
    {
        if (assembly_is_wow64(assembly)) csidl = CSIDL_PROGRAM_FILES_COMMONX86;
        else csidl = CSIDL_PROGRAM_FILES_COMMON;
    }
#ifdef __x86_64__
    else if (!wcsicmp(key, L"runtime.syswow64")) csidl = CSIDL_SYSTEMX86;
    else if (!wcsicmp(key, L"runtime.programfilesx86")) csidl = CSIDL_PROGRAM_FILESX86;
    else if (!wcsicmp(key, L"runtime.commonfilesx86")) csidl = CSIDL_PROGRAM_FILES_COMMONX86;
#endif
    else if (!wcsicmp(key, L"runtime.programdata")) csidl = CSIDL_COMMON_APPDATA;
    else if (!wcsicmp(key, L"runtime.fonts")) csidl = CSIDL_FONTS;

    if (!csidl)
    {
        FIXME("Unknown expression %s\n", debugstr_w(key));
        return NULL;
    }
    if (!get_cached_csidl_path(csidl, path))
    {
        ERR("Failed to get folder path for %s\n", debugstr_w(key));
        return NULL;
    }

    if (suffix) wcscat(path, suffix);
    return wcsdup(path);
}

static WCHAR *expand_expression(struct assembly_entry *assembly, const WCHAR *expression)
{
    const WCHAR *pos, *next;
    WCHAR *key, *value;
    struct strbuf buf;

    if (!expression || !strbuf_init(&buf)) return NULL;

    for (pos = expression; (next = wcsstr(pos, L"$(")); pos = next + 1)
    {
        strbuf_append(&buf, pos, next - pos);
        pos = next + 2;
        if (!(next = wcschr(pos, ')')))
        {
            strbuf_append(&buf, L"$(", 2);
            break;
        }

        if (!(key = strdupWn(pos, next - pos))) goto error;
        value = lookup_expression(assembly, key);
        free(key);
        if (!value) goto error;
        strbuf_append(&buf, value, ~0U);
        free(value);
    }

    strbuf_append(&buf, pos, ~0U);
    return buf.buf;

error:
    FIXME("Couldn't resolve expression %s\n", debugstr_w(expression));
    strbuf_free(&buf);
    return NULL;
}

static BOOL install_files_copy(struct assembly_entry *assembly, const WCHAR *source_path, struct fileop_entry *fileop, BOOL dryrun)
{
    WCHAR *target_path, *target, *source = NULL;
    BOOL ret = FALSE;

    if (!(target_path = expand_expression(assembly, fileop->target))) return FALSE;
    if (!(target = path_combine(target_path, fileop->source))) goto error;
    if (!(source = path_combine(source_path, fileop->source))) goto error;

    if (dryrun)
    {
        if (!(ret = PathFileExistsW(source)))
        {
            ERR("Required file %s not found\n", debugstr_w(source));
            goto error;
        }
    }
    else
    {
        TRACE("Copying %s -> %s\n", debugstr_w(source), debugstr_w(target));

        if (!create_parent_directory(target))
        {
            ERR("Failed to create parent directory for %s\n", debugstr_w(target));
            goto error;
        }
        if (!(ret = CopyFileExW(source, target, NULL, NULL, NULL, 0)))
        {
            ERR("Failed to copy %s to %s\n", debugstr_w(source), debugstr_w(target));
            goto error;
        }
    }

error:
    free(target_path);
    free(target);
    free(source);
    return ret;
}

static BOOL install_files(struct assembly_entry *assembly, BOOL dryrun)
{
    struct fileop_entry *fileop;
    WCHAR *source_path;
    BOOL ret = TRUE;

    if (!(source_path = get_assembly_source(assembly)))
    {
        ERR("Failed to get assembly source directory\n");
        return FALSE;
    }

    LIST_FOR_EACH_ENTRY(fileop, &assembly->fileops, struct fileop_entry, entry)
    {
        if (!(ret = install_files_copy(assembly, source_path, fileop, dryrun))) break;
    }

    free(source_path);
    return ret;
}

static WCHAR *split_registry_key(WCHAR *key, HKEY *root)
{
    DWORD size;
    WCHAR *p;

    if (!(p = wcschr(key, '\\'))) return NULL;
    size = p - key;

    if (lstrlenW(L"HKEY_CLASSES_ROOT") == size && !wcsncmp(key, L"HKEY_CLASSES_ROOT", size))
        *root = HKEY_CLASSES_ROOT;
    else if (lstrlenW(L"HKEY_CURRENT_CONFIG") == size && !wcsncmp(key, L"HKEY_CURRENT_CONFIG", size))
        *root = HKEY_CURRENT_CONFIG;
    else if (lstrlenW(L"HKEY_CURRENT_USER") == size && !wcsncmp(key, L"HKEY_CURRENT_USER", size))
        *root = HKEY_CURRENT_USER;
    else if (lstrlenW(L"HKEY_LOCAL_MACHINE") == size && !wcsncmp(key, L"HKEY_LOCAL_MACHINE", size))
        *root = HKEY_LOCAL_MACHINE;
    else if (lstrlenW(L"HKEY_USERS") == size && !wcsncmp(key, L"HKEY_USERS", size))
        *root = HKEY_USERS;
    else
    {
        FIXME("Unknown root key %s\n", debugstr_wn(key, size));
        return NULL;
    }

    return p + 1;
}

static BOOL install_registry_string(struct assembly_entry *assembly, HKEY key, struct registrykv_entry *registrykv, DWORD type, BOOL dryrun)
{
    DWORD value_size;
    WCHAR *value = expand_expression(assembly, registrykv->value);
    BOOL ret = TRUE;

    if (registrykv->value && !value)
        return FALSE;

    value_size = value ? (lstrlenW(value) + 1) * sizeof(WCHAR) : 0;
    if (!dryrun && RegSetValueExW(key, registrykv->name, 0, type, (void *)value, value_size))
    {
        ERR("Failed to set registry key %s\n", debugstr_w(registrykv->name));
        ret = FALSE;
    }

    free(value);
    return ret;
}

static WCHAR *parse_multisz(const WCHAR *input, DWORD *size)
{
    const WCHAR *pos, *next;
    struct strbuf buf;

    *size = 0;
    if (!input || !input[0] || !strbuf_init(&buf)) return NULL;

    for (pos = input; pos[0] == '"'; pos++)
    {
        pos++;
        if (!(next = wcschr(pos, '"'))) goto error;
        strbuf_append(&buf, pos, next - pos);
        strbuf_append(&buf, L"", ARRAY_SIZE(L""));

        pos = next + 1;
        if (!pos[0]) break;
        if (pos[0] != ',')
        {
            FIXME("Error while parsing REG_MULTI_SZ string: Expected comma but got '%c'\n", pos[0]);
            goto error;
        }
    }

    if (pos[0])
    {
        FIXME("Error while parsing REG_MULTI_SZ string: Garbage at end of string\n");
        goto error;
    }

    strbuf_append(&buf, L"", ARRAY_SIZE(L""));
    *size = buf.pos * sizeof(WCHAR);
    return buf.buf;

error:
    strbuf_free(&buf);
    return NULL;
}

static BOOL install_registry_multisz(struct assembly_entry *assembly, HKEY key, struct registrykv_entry *registrykv, BOOL dryrun)
{
    DWORD value_size;
    WCHAR *value = parse_multisz(registrykv->value, &value_size);
    BOOL ret = TRUE;

    if (registrykv->value && registrykv->value[0] && !value)
        return FALSE;

    if (!dryrun && RegSetValueExW(key, registrykv->name, 0, REG_MULTI_SZ, (void *)value, value_size))
    {
        ERR("Failed to set registry key %s\n", debugstr_w(registrykv->name));
        ret = FALSE;
    }

    free(value);
    return ret;
}

static BOOL install_registry_dword(struct assembly_entry *assembly, HKEY key, struct registrykv_entry *registrykv, BOOL dryrun)
{
    DWORD value = registrykv->value ? wcstoul(registrykv->value, NULL, 16) : 0;
    BOOL ret = TRUE;

    if (!dryrun && RegSetValueExW(key, registrykv->name, 0, REG_DWORD, (void *)&value, sizeof(value)))
    {
        ERR("Failed to set registry key %s\n", debugstr_w(registrykv->name));
        ret = FALSE;
    }

    return ret;
}

static BYTE *parse_hex(const WCHAR *input, DWORD *size)
{
    WCHAR number[3] = {0, 0, 0};
    BYTE *output, *p;
    int length;

    *size = 0;
    if (!input) return NULL;
    length = lstrlenW(input);
    if (length & 1) return NULL;
    length >>= 1;

    if (!(output = malloc(length))) return NULL;
    for (p = output; *input; input += 2)
    {
        number[0] = input[0];
        number[1] = input[1];
        *p++ = wcstoul(number, 0, 16);
    }
    *size = length;
    return output;
}

static BOOL install_registry_binary(struct assembly_entry *assembly, HKEY key, struct registrykv_entry *registrykv, BOOL dryrun)
{
    DWORD value_size;
    BYTE *value = parse_hex(registrykv->value, &value_size);
    BOOL ret = TRUE;

    if (registrykv->value && !value)
        return FALSE;

    if (!dryrun && RegSetValueExW(key, registrykv->name, 0, REG_BINARY, value, value_size))
    {
        ERR("Failed to set registry key %s\n", debugstr_w(registrykv->name));
        ret = FALSE;
    }

    free(value);
    return ret;
}

static BOOL install_registry_value(struct assembly_entry *assembly, HKEY key, struct registrykv_entry *registrykv, BOOL dryrun)
{
    TRACE("Setting registry key %s = %s\n", debugstr_w(registrykv->name), debugstr_w(registrykv->value));

    if (!wcscmp(registrykv->value_type, L"REG_SZ"))
        return install_registry_string(assembly, key, registrykv, REG_SZ, dryrun);
    if (!wcscmp(registrykv->value_type, L"REG_EXPAND_SZ"))
        return install_registry_string(assembly, key, registrykv, REG_EXPAND_SZ, dryrun);
    if (!wcscmp(registrykv->value_type, L"REG_MULTI_SZ"))
        return install_registry_multisz(assembly, key, registrykv, dryrun);
    if (!wcscmp(registrykv->value_type, L"REG_DWORD"))
        return install_registry_dword(assembly, key, registrykv, dryrun);
    if (!wcscmp(registrykv->value_type, L"REG_BINARY"))
        return install_registry_binary(assembly, key, registrykv, dryrun);

    FIXME("Unsupported registry value type %s\n", debugstr_w(registrykv->value_type));
    return FALSE;
}

static BOOL install_registry(struct assembly_entry *assembly, BOOL dryrun)
{
    struct registryop_entry *registryop;
    struct registrykv_entry *registrykv;
    HKEY root, subkey;
    WCHAR *path;
    REGSAM sam = KEY_ALL_ACCESS;
    BOOL ret = TRUE;

#ifdef __x86_64__
    if (assembly_is_wow64(assembly)) sam |= KEY_WOW64_32KEY;
#endif

    LIST_FOR_EACH_ENTRY(registryop, &assembly->registryops, struct registryop_entry, entry)
    {
        if (!(path = split_registry_key(registryop->key, &root)))
        {
            ret = FALSE;
            break;
        }

        TRACE("Processing registry key %s\n", debugstr_w(registryop->key));

        if (!dryrun && RegCreateKeyExW(root, path, 0, NULL, 0, sam, NULL, &subkey, NULL))
        {
            ERR("Failed to open registry key %s\n", debugstr_w(registryop->key));
            ret = FALSE;
            break;
        }

        LIST_FOR_EACH_ENTRY(registrykv, &registryop->keyvalues, struct registrykv_entry, entry)
        {
            if (!(ret = install_registry_value(assembly, subkey, registrykv, dryrun))) break;
        }

        if (!dryrun) RegCloseKey(subkey);
        if (!ret) break;
    }

    return ret;
}

static BOOL install_assembly(struct installer_state *state, struct assembly_identity *identity, BOOL dryrun)
{
    struct dependency_entry *dependency;
    struct assembly_entry *assembly;
    const WCHAR *name;

    if (!(assembly = lookup_assembly(state, identity)))
    {
        FIXME("Assembly %s not found\n", debugstr_w(identity->name));
        return FALSE;
    }

    name = assembly->identity.name;

    if (assembly->status == ASSEMBLY_STATUS_INSTALLED)
    {
        TRACE("Assembly %s already installed\n", debugstr_w(name));
        return TRUE;
    }
    if (assembly->status == ASSEMBLY_STATUS_IN_PROGRESS)
    {
        ERR("Assembly %s caused circular dependency\n", debugstr_w(name));
        return FALSE;
    }

#ifdef __i386__
    if (!wcscmp(assembly->identity.architecture, L"amd64"))
    {
        ERR("Cannot install amd64 assembly in 32-bit prefix\n");
        return FALSE;
    }
#endif

    assembly->status = ASSEMBLY_STATUS_IN_PROGRESS;

    LIST_FOR_EACH_ENTRY(dependency, &assembly->dependencies, struct dependency_entry, entry)
    {
        if (!install_assembly(state, &dependency->identity, dryrun)) return FALSE;
    }

    TRACE("Installing assembly %s%s\n", debugstr_w(name), dryrun ? " (dryrun)" : "");

    if (!install_files(assembly, dryrun))
    {
        ERR("Failed to install all files for %s\n", debugstr_w(name));
        return FALSE;
    }

    if (!install_registry(assembly, dryrun))
    {
        ERR("Failed to install registry keys for %s\n", debugstr_w(name));
        return FALSE;
    }

    TRACE("Installation of %s finished\n", debugstr_w(name));

    assembly->status = ASSEMBLY_STATUS_INSTALLED;
    return TRUE;
}

static BOOL install_updates(struct installer_state *state, BOOL dryrun)
{
    struct dependency_entry *dependency;
    LIST_FOR_EACH_ENTRY(dependency, &state->updates, struct dependency_entry, entry)
    {
        if (!install_assembly(state, &dependency->identity, dryrun))
        {
            ERR("Failed to install update %s\n", debugstr_w(dependency->identity.name));
            return FALSE;
        }
    }
    return TRUE;
}

static void set_assembly_status(struct list *manifest_list, DWORD status)
{
    struct assembly_entry *assembly;
    LIST_FOR_EACH_ENTRY(assembly, manifest_list, struct assembly_entry, entry)
    {
        assembly->status = status;
    }
}

static WCHAR *format_cbs_identity(const struct assembly_identity *id)
{
    const WCHAR *name = id->name ? id->name : L"";
    const WCHAR *pk = id->pubkey_token ? id->pubkey_token : L"";
    const WCHAR *arch = id->architecture ? id->architecture : L"";
    const WCHAR *lang = (id->language && wcsicmp(id->language, L"neutral")) ? id->language : L"";
    const WCHAR *ver = id->version ? id->version : L"";
    SIZE_T len = wcslen(name) + wcslen(pk) + wcslen(arch) + wcslen(lang) + wcslen(ver) + 5;
    WCHAR *buf = malloc(len * sizeof(WCHAR));
    if (buf) swprintf(buf, len, L"%s~%s~%s~%s~%s", name, pk, arch, lang, ver);
    return buf;
}

static void extract_kb_digits(const WCHAR *str, WCHAR *out, SIZE_T cch)
{
    const WCHAR *p = str;
    SIZE_T i = 0;

    out[0] = 0;
    if (!str) return;
    while (*p)
    {
        if ((p[0] == 'K' || p[0] == 'k') && (p[1] == 'B' || p[1] == 'b') && iswdigit(p[2]))
        {
            p += 2;
            while (iswdigit(*p) && i + 1 < cch) out[i++] = *p++;
            out[i] = 0;
            return;
        }
        p++;
    }
}

static BOOL is_cbs_package_installed(const WCHAR *id_str)
{
    HKEY hroot, hpkg;
    DWORD st = 0, type = 0, sz = sizeof(st);
    BOOL installed = FALSE;

    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_READ, &hroot))
    {
        if (!RegOpenKeyExW(hroot, id_str, 0, KEY_READ, &hpkg))
        {
            if (!RegQueryValueExW(hpkg, L"CurrentState", NULL, &type, (BYTE *)&st, &sz) &&
                type == REG_DWORD && (st == 0x70 || st == 0x80))
                installed = TRUE;
            RegCloseKey(hpkg);
        }
        RegCloseKey(hroot);
    }
    return installed;
}

static void record_cbs_package_installed(const WCHAR *id_str, const WCHAR *filename)
{
    HKEY hroot, hpkg;
    DWORD st = 0x70, vis = 1, self_upd = 0;
    FILETIME ft;
    WCHAR kb[32];

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hroot, NULL))
        return;
    if (!RegCreateKeyExW(hroot, id_str, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hpkg, NULL))
    {
        const WCHAR *base = PathFindFileNameW(filename);
        RegSetValueExW(hpkg, L"CurrentState", 0, REG_DWORD, (const BYTE *)&st, sizeof(st));
        RegSetValueExW(hpkg, L"Visibility", 0, REG_DWORD, (const BYTE *)&vis, sizeof(vis));
        RegSetValueExW(hpkg, L"SelfUpdate", 0, REG_DWORD, (const BYTE *)&self_upd, sizeof(self_upd));
        RegSetValueExW(hpkg, L"InstallClient", 0, REG_SZ, (const BYTE *)L"WindowsUpdateAgent", sizeof(L"WindowsUpdateAgent"));
        RegSetValueExW(hpkg, L"InstallName", 0, REG_SZ, (const BYTE *)base, (DWORD)((wcslen(base) + 1) * sizeof(WCHAR)));
        RegSetValueExW(hpkg, L"InstallLocation", 0, REG_SZ, (const BYTE *)filename, (DWORD)((wcslen(filename) + 1) * sizeof(WCHAR)));
        RegSetValueExW(hpkg, L"InstallUser", 0, REG_SZ, (const BYTE *)L"S-1-5-18", sizeof(L"S-1-5-18"));
        RegSetValueExW(hpkg, L"ReleaseType", 0, REG_SZ, (const BYTE *)L"Update", sizeof(L"Update"));
        GetSystemTimeAsFileTime(&ft);
        RegSetValueExW(hpkg, L"InstallTimeHigh", 0, REG_DWORD, (const BYTE *)&ft.dwHighDateTime, sizeof(DWORD));
        RegSetValueExW(hpkg, L"InstallTimeLow", 0, REG_DWORD, (const BYTE *)&ft.dwLowDateTime, sizeof(DWORD));

        extract_kb_digits(id_str, kb, ARRAY_SIZE(kb));
        if (!kb[0]) extract_kb_digits(base, kb, ARRAY_SIZE(kb));
        if (kb[0])
            RegSetValueExW(hpkg, L"KBNumber", 0, REG_SZ, (const BYTE *)kb, (DWORD)((wcslen(kb) + 1) * sizeof(WCHAR)));
        RegCloseKey(hpkg);
    }
    RegCloseKey(hroot);
}

static BOOL delete_cbs_package(const WCHAR *id_str)
{
    HKEY hroot;
    BOOL deleted = FALSE;

    if (!is_cbs_package_installed(id_str))
        return FALSE;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_ALL_ACCESS, &hroot))
    {
        if (!RegDeleteTreeW(hroot, id_str))
            deleted = TRUE;
        RegCloseKey(hroot);
    }
    return deleted;
}

static void write_wusa_log(const WCHAR *log_path, const WCHAR *msg)
{
    HANDLE h;
    DWORD written;
    if (!log_path || !log_path[0]) return;
    h = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        WriteFile(h, msg, (DWORD)(wcslen(msg) * sizeof(WCHAR)), &written, NULL);
        WriteFile(h, L"\r\n", 2 * sizeof(WCHAR), &written, NULL);
        CloseHandle(h);
    }
}

static DWORD uninstall_by_kb(const WCHAR *kb_digits, struct installer_state *state)
{
    HKEY hroot;
    WCHAR subkey[260], kb_pattern[40];
    DWORD idx = 0, removed = 0;

    swprintf(kb_pattern, ARRAY_SIZE(kb_pattern), L"KB%s", kb_digits);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_ALL_ACCESS, &hroot))
        return WU_S_ALREADY_UNINSTALLED;

    for (;;)
    {
        DWORD len = ARRAY_SIZE(subkey);
        LONG r = RegEnumKeyExW(hroot, idx, subkey, &len, NULL, NULL, NULL, NULL);
        BOOL match = FALSE;
        HKEY hpkg;

        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) { idx++; continue; }

        if (StrStrIW(subkey, kb_pattern))
            match = TRUE;
        else if (!RegOpenKeyExW(hroot, subkey, 0, KEY_READ, &hpkg))
        {
            WCHAR val[64];
            DWORD type = 0, sz = sizeof(val) - sizeof(WCHAR);
            if (!RegQueryValueExW(hpkg, L"KBNumber", NULL, &type, (BYTE *)val, &sz) &&
                type == REG_SZ && sz >= sizeof(WCHAR))
            {
                DWORD chars = min(sz / sizeof(WCHAR), (DWORD)(ARRAY_SIZE(val) - 1));
                val[chars] = 0;
                if (!wcsicmp(val, kb_digits))
                    match = TRUE;
            }
            RegCloseKey(hpkg);
        }

        if (match)
        {
            RegDeleteTreeW(hroot, subkey);
            removed++;
            continue;
        }
        idx++;
    }
    RegCloseKey(hroot);

    write_wusa_log(state->log_path, removed ? L"Uninstall by KB succeeded" : L"KB already uninstalled");
    return removed ? ERROR_SUCCESS : WU_S_ALREADY_UNINSTALLED;
}

static DWORD extract_msu(const WCHAR *filename, const WCHAR *dest_dir)
{
    if (GetFileAttributesW(filename) == INVALID_FILE_ATTRIBUTES)
        return (DWORD)HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    if (!create_directory(dest_dir))
    {
        WCHAR *probe = path_combine(dest_dir, L"x");
        if (probe) { create_parent_directory(probe); free(probe); }
        if (!is_directory(dest_dir))
            return (DWORD)HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND);
    }
    return extract_cabinet(filename, dest_dir) ? ERROR_SUCCESS : (DWORD)E_FAIL;
}

static DWORD install_or_uninstall_msu(const WCHAR *filename, struct installer_state *state)
{
    const WCHAR *temp_path;
    WIN32_FIND_DATAW data;
    HANDLE search;
    WCHAR *path;
    DWORD ret = (DWORD)E_FAIL;
    struct dependency_entry *dep;
    BOOL all_installed = TRUE, any_applicable = FALSE;

    if (GetFileAttributesW(filename) == INVALID_FILE_ATTRIBUTES)
        return (DWORD)HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    list_init(&state->tempdirs);
    list_init(&state->assemblies);
    list_init(&state->updates);
    CoInitialize(NULL);

    TRACE("Processing msu file %s (uninstall=%d)\n", debugstr_w(filename), state->uninstall);

    if (!(temp_path = create_temp_directory(state))) goto done;
    if (!extract_cabinet(filename, temp_path))
    {
        ERR("Failed to extract %s\n", debugstr_w(filename));
        goto done;
    }

    /* load all manifests from contained cabinet archives */
    if (!(path = path_combine(temp_path, L"*.cab"))) goto done;
    search = FindFirstFileW(path, &data);
    free(path);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!wcsicmp(data.cFileName, L"WSUSSCAN.cab")) continue;
            if (!(path = path_combine(temp_path, data.cFileName))) continue;
            if (!load_assemblies_from_cab(path, state))
                ERR("Failed to load all manifests from %s, ignoring\n", debugstr_w(path));
            free(path);
        }
        while (FindNextFileW(search, &data));
        FindClose(search);
    }

    /* load all update descriptions */
    if (!(path = path_combine(temp_path, L"*.xml"))) goto done;
    search = FindFirstFileW(path, &data);
    free(path);

    if (search != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!(path = path_combine(temp_path, data.cFileName))) continue;
            if (!load_update(path, &state->updates))
                ERR("Failed to load all updates from %s, ignoring\n", debugstr_w(path));
            free(path);
        }
        while (FindNextFileW(search, &data));
        FindClose(search);
    }

    if (list_empty(&state->updates))
    {
        ERR("No updates found, probably incompatible MSU file format?\n");
        ret = WU_E_NOT_APPLICABLE;
        goto done;
    }

    if (state->uninstall)
    {
        BOOL removed_any = FALSE;
        LIST_FOR_EACH_ENTRY(dep, &state->updates, struct dependency_entry, entry)
        {
            WCHAR *id_str = format_cbs_identity(&dep->identity);
            if (id_str)
            {
                if (delete_cbs_package(id_str)) removed_any = TRUE;
                free(id_str);
            }
        }
        ret = removed_any ? ERROR_SUCCESS : WU_S_ALREADY_UNINSTALLED;
        write_wusa_log(state->log_path, removed_any ? L"MSU uninstalled" : L"MSU already uninstalled");
        goto done;
    }

    /* Check architecture applicability and CBS idempotency */
    LIST_FOR_EACH_ENTRY(dep, &state->updates, struct dependency_entry, entry)
    {
        WCHAR *id_str;
#ifdef __i386__
        if (dep->identity.architecture && !wcsicmp(dep->identity.architecture, L"amd64"))
            continue;
#endif
        any_applicable = TRUE;
        if ((id_str = format_cbs_identity(&dep->identity)))
        {
            if (!is_cbs_package_installed(id_str))
                all_installed = FALSE;
            free(id_str);
        }
        else all_installed = FALSE;
    }

    if (!any_applicable)
    {
        ret = WU_E_NOT_APPLICABLE;
        goto done;
    }

    if (all_installed)
    {
        TRACE("All updates in %s are already installed\n", debugstr_w(filename));
        write_wusa_log(state->log_path, L"Already installed");
        ret = WU_S_ALREADY_INSTALLED;
        goto done;
    }

    /* perform dry run */
    set_assembly_status(&state->assemblies, ASSEMBLY_STATUS_NONE);
    if (!install_updates(state, TRUE))
    {
        ERR("Dry run failed, aborting installation\n");
        goto done;
    }

    /* installation */
    set_assembly_status(&state->assemblies, ASSEMBLY_STATUS_NONE);
    if (!install_updates(state, FALSE))
    {
        ERR("Installation failed\n");
        goto done;
    }

    LIST_FOR_EACH_ENTRY(dep, &state->updates, struct dependency_entry, entry)
    {
        WCHAR *id_str = format_cbs_identity(&dep->identity);
        if (id_str)
        {
            record_cbs_package_installed(id_str, filename);
            free(id_str);
        }
    }

    TRACE("Installation finished\n");
    write_wusa_log(state->log_path, L"Installation finished");
    ret = ERROR_SUCCESS;

done:
    installer_cleanup(state);
    return ret;
}

static BOOL is_ignored_wusa_switch(const WCHAR *sw)
{
    HKEY hkey;
    BOOL ignored = FALSE;
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                       L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WUSA\\WUSACommandLine",
                       0, KEY_READ, &hkey))
    {
        if (!RegQueryValueExW(hkey, sw, NULL, NULL, NULL, NULL))
            ignored = TRUE;
        RegCloseKey(hkey);
    }
    return ignored;
}

static BOOL is_digits_only(const WCHAR *s)
{
    if (!s || !s[0]) return FALSE;
    while (*s)
    {
        if (!iswdigit(*s)) return FALSE;
        s++;
    }
    return TRUE;
}

static void restart_as_x86_64(void)
{
    WCHAR filename[MAX_PATH];
    PROCESS_INFORMATION pi;
    STARTUPINFOW si;
    DWORD exit_code = 1;
    void *redir;

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    GetSystemDirectoryW( filename, MAX_PATH );
    wcscat( filename, L"\\wusa.exe" );

    Wow64DisableWow64FsRedirection(&redir);
    if (CreateProcessW(filename, GetCommandLineW(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
    {
        TRACE("Restarting %s\n", wine_dbgstr_w(filename));
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &exit_code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    else ERR("Failed to restart 64-bit %s, err %lu\n", wine_dbgstr_w(filename), GetLastError());
    Wow64RevertWow64FsRedirection(redir);

    ExitProcess(exit_code);
}

int __cdecl wmain(int argc, WCHAR *argv[])
{
    struct installer_state state;
    const WCHAR *filename = NULL;
    BOOL is_wow64, show_help = FALSE;
    int i, restart_count = 0;

    if (IsWow64Process( GetCurrentProcess(), &is_wow64 ) && is_wow64) restart_as_x86_64();

    memset(&state, 0, sizeof(state));
    state.warn_seconds = 60;

    if (argc <= 1)
        return (int)E_INVALIDARG;

    for (i = 1; i < argc; i++)
    {
        const WCHAR *arg = argv[i];

        if (arg[0] == '/' || arg[0] == '-')
        {
            const WCHAR *sw = arg + 1;

            if (!wcscmp(sw, L"?") || !wcsicmp(sw, L"h") || !wcsicmp(sw, L"help"))
            {
                show_help = TRUE;
            }
            else if (!wcsicmp(sw, L"quiet"))
            {
                state.quiet = TRUE;
            }
            else if (!wcsicmp(sw, L"norestart"))
            {
                restart_count++;
                state.restart = RESTART_MODE_NORESTART;
                state.norestart = TRUE;
            }
            else if (!wcsicmp(sw, L"forcerestart"))
            {
                restart_count++;
                state.restart = RESTART_MODE_FORCERESTART;
            }
            else if (!wcsicmp(sw, L"promptrestart"))
            {
                restart_count++;
                state.restart = RESTART_MODE_PROMPTRESTART;
            }
            else if (!wcsicmp(sw, L"warnrestart") || !wcsnicmp(sw, L"warnrestart:", 12))
            {
                restart_count++;
                state.restart = RESTART_MODE_WARNRESTART;
                if (sw[11] == ':')
                {
                    if (!is_digits_only(sw + 12)) return (int)E_INVALIDARG;
                    state.warn_seconds = wcstoul(sw + 12, NULL, 10);
                }
            }
            else if (!wcsicmp(sw, L"uninstall"))
            {
                state.uninstall = TRUE;
            }
            else if (!wcsnicmp(sw, L"kb:", 3))
            {
                const WCHAR *val = sw + 3;
                if (!wcsnicmp(val, L"kb", 2)) val += 2;
                if (!is_digits_only(val) || state.kb_id) return (int)E_INVALIDARG;
                state.kb_id = val;
            }
            else if (!wcsicmp(sw, L"log") || !wcsnicmp(sw, L"log:", 4))
            {
                if (sw[3] == ':') state.log_path = sw + 4;
            }
            else if (!wcsnicmp(sw, L"extract:", 8))
            {
                if (!sw[8] || state.extract_dir) return (int)E_INVALIDARG;
                state.extract_dir = sw + 8;
            }
            else if (!wcsnicmp(sw, L"gpmode:", 7))
            {
                if (!sw[7]) return (int)E_INVALIDARG;
            }
            else if (!is_ignored_wusa_switch(sw))
            {
                FIXME("Unknown option: %s\n", wine_dbgstr_w(arg));
                return (int)E_INVALIDARG;
            }
        }
        else if (!filename)
        {
            filename = arg;
        }
        else
        {
            FIXME("Unexpected extra file argument: %s\n", wine_dbgstr_w(arg));
            return (int)E_INVALIDARG;
        }
    }

    if (show_help)
        return S_FALSE;

    /* Validate switch mutual-exclusion rules */
    if (restart_count > 1)
        return (int)E_INVALIDARG;
    if ((state.restart == RESTART_MODE_FORCERESTART || state.restart == RESTART_MODE_WARNRESTART) && !state.quiet)
        return (int)E_INVALIDARG;
    if (state.restart == RESTART_MODE_PROMPTRESTART && state.quiet)
        return (int)E_INVALIDARG;
    if (state.kb_id && !state.uninstall)
        return (int)E_INVALIDARG;
    if (state.extract_dir && (state.uninstall || state.kb_id))
        return (int)E_INVALIDARG;
    if (filename && state.kb_id)
        return (int)E_INVALIDARG;
    if (!filename && !state.kb_id)
        return (int)E_INVALIDARG;

    if (state.extract_dir)
        return (int)extract_msu(filename, state.extract_dir);

    if (state.kb_id)
        return (int)uninstall_by_kb(state.kb_id, &state);

    return (int)install_or_uninstall_msu(filename, &state);
}
