/*
 * Component-Based Servicing Core Engine - CAB/MUM Parser & Registry Store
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

#include "cbscore_private.h"

#include <wchar.h>
#include <fcntl.h>
#include <fdi.h>
#include <shlobj.h>

static WCHAR *join_path(const WCHAR *dir, const WCHAR *name)
{
    SIZE_T dlen = wcslen(dir), nlen = wcslen(name);
    WCHAR *res = malloc((dlen + nlen + 2) * sizeof(WCHAR));
    if (!res) return NULL;
    memcpy(res, dir, dlen * sizeof(WCHAR));
    if (dlen && res[dlen - 1] != '\\') res[dlen++] = '\\';
    memcpy(res + dlen, name, (nlen + 1) * sizeof(WCHAR));
    return res;
}

static BOOL ensure_parent_dirs(const WCHAR *filepath, WCHAR **last_dir_cache)
{
    const WCHAR *slash = wcsrchr(filepath, '\\');
    SIZE_T dir_len;
    WCHAR *copy, *p;
    BOOL ret = TRUE;

    if (!slash) return TRUE;
    dir_len = (SIZE_T)(slash - filepath);
    if (last_dir_cache && *last_dir_cache &&
        !wcsnicmp(*last_dir_cache, filepath, dir_len) && !(*last_dir_cache)[dir_len])
        return TRUE;

    if (!(copy = malloc((dir_len + 1) * sizeof(WCHAR)))) return FALSE;
    memcpy(copy, filepath, dir_len * sizeof(WCHAR));
    copy[dir_len] = 0;

    for (p = copy; *p; p++)
    {
        if (*p == '\\')
        {
            *p = 0;
            if (copy[0] && !(wcslen(copy) == 2 && copy[1] == ':'))
            {
                DWORD attrs = GetFileAttributesW(copy);
                if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
                {
                    ret = FALSE;
                    break;
                }
                if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
                    CreateDirectoryW(copy, NULL);
            }
            *p = '\\';
        }
    }
    if (ret)
    {
        DWORD attrs = GetFileAttributesW(copy);
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
            ret = FALSE;
        else if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
            CreateDirectoryW(copy, NULL);
    }

    if (ret && last_dir_cache)
    {
        free(*last_dir_cache);
        *last_dir_cache = copy;
    }
    else
        free(copy);
    return ret;
}

static void delete_dir_recursive(const WCHAR *path)
{
    WIN32_FIND_DATAW fd;
    WCHAR *pattern, *child;
    HANDLE h;

    if (!(pattern = join_path(path, L"*"))) return;
    h = FindFirstFileW(pattern, &fd);
    free(pattern);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            if (!(child = join_path(path, fd.cFileName))) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
                    RemoveDirectoryW(child);
                else
                    delete_dir_recursive(child);
            }
            else
                DeleteFileW(child);
            free(child);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(path);
}

static void * CDECL cab_alloc(ULONG cb) { return malloc(cb); }
static void CDECL cab_free(void *pv) { free(pv); }

static INT_PTR CDECL cab_open(char *file, int oflag, int pmode)
{
    DWORD access = GENERIC_READ, share = FILE_SHARE_READ | FILE_SHARE_DELETE, disp = OPEN_EXISTING;
    switch (oflag & _O_ACCMODE)
    {
    case _O_WRONLY: access = GENERIC_WRITE; share = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
    case _O_RDWR:   access = GENERIC_READ | GENERIC_WRITE; share = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
    default: break;
    }
    if ((oflag & (_O_CREAT | _O_EXCL)) == (_O_CREAT | _O_EXCL)) disp = CREATE_NEW;
    else if (oflag & _O_CREAT) disp = CREATE_ALWAYS;
    return (INT_PTR)CreateFileA(file, access, share, NULL, disp, 0, NULL);
}

static UINT CDECL cab_read(INT_PTR hf, void *pv, UINT cb)
{
    DWORD n = 0;
    return ReadFile((HANDLE)hf, pv, cb, &n, NULL) ? n : (UINT)-1;
}

static UINT CDECL cab_write(INT_PTR hf, void *pv, UINT cb)
{
    DWORD n = 0;
    return WriteFile((HANDLE)hf, pv, cb, &n, NULL) ? n : (UINT)-1;
}

static int CDECL cab_close(INT_PTR hf)
{
    return CloseHandle((HANDLE)hf) ? 0 : -1;
}

static LONG CDECL cab_seek(INT_PTR hf, LONG dist, int seektype)
{
    return SetFilePointer((HANDLE)hf, dist, NULL, seektype);
}

static BOOL is_safe_relative_cab_entry(WCHAR *name)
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

struct cab_extract_ctx
{
    const WCHAR *dest_dir;
    WCHAR *final_root;
    WCHAR *last_parent_dir;
};

static WCHAR *get_final_path_dup(HANDLE h)
{
    DWORD needed = GetFinalPathNameByHandleW(h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    WCHAR *buf;
    DWORD got;

    if (!needed) return NULL;
    if (!(buf = malloc((needed + 1) * sizeof(WCHAR)))) return NULL;
    got = GetFinalPathNameByHandleW(h, buf, needed + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (!got || got >= needed + 1)
    {
        free(buf);
        return NULL;
    }
    return buf;
}

static BOOL is_final_path_within_root(const WCHAR *root, const WCHAR *target)
{
    SIZE_T rlen;
    if (!root || !target) return FALSE;
    rlen = wcslen(root);
    while (rlen > 0 && root[rlen - 1] == '\\') rlen--;
    if (!rlen) return FALSE;
    if (wcsnicmp(target, root, rlen)) return FALSE;
    return target[rlen] == '\\';
}

static INT_PTR CDECL cab_notify(FDINOTIFICATIONTYPE fdint, PFDINOTIFICATION pfdin)
{
    if (fdint == fdintNEXT_CABINET || fdint == fdintPARTIAL_FILE)
        return -1;

    if (fdint == fdintCOPY_FILE)
    {
        struct cab_extract_ctx *ctx = pfdin->pv;
        int len = MultiByteToWideChar(CP_ACP, 0, pfdin->psz1, -1, NULL, 0);
        WCHAR *rel, *full;
        HANDLE h = INVALID_HANDLE_VALUE;

        if (len <= 0 || !(rel = malloc(len * sizeof(WCHAR)))) return -1;
        MultiByteToWideChar(CP_ACP, 0, pfdin->psz1, -1, rel, len);
        if (is_safe_relative_cab_entry(rel) && (full = join_path(ctx->dest_dir, rel)))
        {
            if (ensure_parent_dirs(full, &ctx->last_parent_dir))
            {
                DWORD existing = GetFileAttributesW(full);
                if (existing == INVALID_FILE_ATTRIBUTES || !(existing & FILE_ATTRIBUTE_REPARSE_POINT))
                {
                    h = CreateFileW(full, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
                    if (h != INVALID_HANDLE_VALUE)
                    {
                        BY_HANDLE_FILE_INFORMATION info;
                        BOOL bad = (!GetFileInformationByHandle(h, &info) ||
                                    (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT));
                        if (!bad && ctx->final_root)
                        {
                            WCHAR stack_buf[MAX_PATH * 2];
                            WCHAR *heap_buf = NULL;
                            const WCHAR *final_file = NULL;
                            DWORD got = GetFinalPathNameByHandleW(h, stack_buf, ARRAY_SIZE(stack_buf),
                                                                  FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
                            if (got > 0 && got < ARRAY_SIZE(stack_buf))
                                final_file = stack_buf;
                            else if (got >= ARRAY_SIZE(stack_buf))
                            {
                                if ((heap_buf = malloc((got + 1) * sizeof(WCHAR))))
                                {
                                    DWORD got2 = GetFinalPathNameByHandleW(h, heap_buf, got + 1,
                                                                           FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
                                    if (got2 > 0 && got2 < got + 1)
                                        final_file = heap_buf;
                                }
                            }
                            if (final_file && !is_final_path_within_root(ctx->final_root, final_file))
                                bad = TRUE;
                            free(heap_buf);
                        }
                        if (bad)
                        {
                            CloseHandle(h);
                            h = INVALID_HANDLE_VALUE;
                        }
                    }
                }
            }
            free(full);
        }
        free(rel);
        return h != INVALID_HANDLE_VALUE ? (INT_PTR)h : -1;
    }
    if (fdint == fdintCLOSE_FILE_INFO)
    {
        CloseHandle((HANDLE)pfdin->hf);
        return 1;
    }
    return 0;
}

static BOOL extract_cab_file(const WCHAR *cab_path, const WCHAR *dest_dir)
{
    int len = WideCharToMultiByte(CP_ACP, 0, cab_path, -1, NULL, 0, NULL, NULL);
    struct cab_extract_ctx ctx;
    HANDLE hdir;
    char *pathA;
    HFDI hfdi;
    ERF erf;
    BOOL ok;

    if (len <= 0 || !(pathA = malloc(len))) return FALSE;
    WideCharToMultiByte(CP_ACP, 0, cab_path, -1, pathA, len, NULL, NULL);

    ctx.dest_dir = dest_dir;
    ctx.final_root = NULL;
    ctx.last_parent_dir = NULL;
    hdir = CreateFileW(dest_dir, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (hdir != INVALID_HANDLE_VALUE)
    {
        ctx.final_root = get_final_path_dup(hdir);
        CloseHandle(hdir);
    }

    hfdi = FDICreate(cab_alloc, cab_free, cab_open, cab_read, cab_write, cab_close, cab_seek, 0, &erf);
    if (!hfdi)
    {
        free(ctx.final_root);
        free(pathA);
        return FALSE;
    }
    ok = FDICopy(hfdi, pathA, (char *)"", 0, cab_notify, NULL, &ctx);
    FDIDestroy(hfdi);
    free(ctx.last_parent_dir);
    free(ctx.final_root);
    free(pathA);
    return ok;
}

static WCHAR *create_sandbox_dir(void)
{
    static LONG seq;
    WCHAR tmp[MAX_PATH], *dir;
    DWORD tlen, n;

    tlen = GetTempPathW(ARRAY_SIZE(tmp), tmp);
    if (!tlen || tlen >= ARRAY_SIZE(tmp)) return NULL;
    if (!(dir = malloc((MAX_PATH + 40) * sizeof(WCHAR)))) return NULL;
    for (n = 0; n < 256; n++)
    {
        swprintf(dir, MAX_PATH + 40, L"%scbs_%lu_%ld", tmp, GetCurrentProcessId(), InterlockedIncrement(&seq));
        if (CreateDirectoryW(dir, NULL)) return dir;
    }
    free(dir);
    return NULL;
}

void cbs_package_data_addref(struct cbs_package_data *data)
{
    if (data) InterlockedIncrement(&data->ref);
}

void cbs_package_data_free(struct cbs_package_data *data)
{
    struct cbs_update_data *u, *u2;
    struct cbs_file_op *f, *f2;
    struct cbs_reg_op *r, *r2;

    if (!data) return;
    if (InterlockedDecrement(&data->ref) > 0) return;
    if (data->own_sandbox && data->sandbox_dir)
        delete_dir_recursive(data->sandbox_dir);

    free(data->identity_str);
    free(data->name);
    free(data->pubkey);
    free(data->arch);
    free(data->lang);
    free(data->version);
    free(data->display_name);
    free(data->description);
    free(data->release_type);
    free(data->restart);
    free(data->permanence);
    free(data->company);
    free(data->copyright);
    free(data->product_name);
    free(data->product_version);
    free(data->support_info);
    free(data->install_name);
    free(data->install_location);
    free(data->install_client);
    free(data->install_user);
    free(data->capability_id);
    free(data->sandbox_dir);

    LIST_FOR_EACH_ENTRY_SAFE(u, u2, &data->updates, struct cbs_update_data, entry)
    {
        list_remove(&u->entry);
        free(u->name);
        free(u->display_name);
        free(u->description);
        free(u->display_file);
        free(u->restart);
        free(u->parent);
        free(u->parent_set);
        free(u);
    }
    LIST_FOR_EACH_ENTRY_SAFE(f, f2, &data->file_ops, struct cbs_file_op, entry)
    {
        struct cbs_link_op *l, *l2;
        list_remove(&f->entry);
        LIST_FOR_EACH_ENTRY_SAFE(l, l2, &f->links, struct cbs_link_op, entry)
        {
            list_remove(&l->entry);
            free(l->destination);
            free(l);
        }
        free(f->component_dir);
        free(f->arch);
        free(f->asm_name);
        free(f->asm_lang);
        free(f->asm_pubkey);
        free(f->name);
        free(f->source_name);
        free(f->dest_path);
        free(f->gac_clrarch);
        free(f->gac_clrversion);
        free(f->gac_managedver);
        free(f);
    }
    LIST_FOR_EACH_ENTRY_SAFE(r, r2, &data->reg_ops, struct cbs_reg_op, entry)
    {
        list_remove(&r->entry);
        free(r->arch);
        free(r->key_name);
        free(r->value_name);
        free(r->value_type);
        free(r->value_data);
        free(r);
    }
    free(data);
}

/* ======================== Lightweight Bounded XML Scanner ======================== */

struct xml_cursor
{
    const WCHAR *ptr;
    const WCHAR *end;
};

static WCHAR *read_text_file_wide(const WCHAR *path)
{
    HANDLE h;
    LARGE_INTEGER sz;
    BYTE *raw;
    DWORD got = 0;
    WCHAR *out = NULL;

    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle(h);
        return NULL;
    }
    if (!(raw = malloc((SIZE_T)sz.QuadPart + 2)))
    {
        CloseHandle(h);
        return NULL;
    }
    if (ReadFile(h, raw, (DWORD)sz.QuadPart, &got, NULL) && got == (DWORD)sz.QuadPart)
    {
        raw[got] = 0;
        raw[got + 1] = 0;
        if (got >= 2 && raw[0] == 0xff && raw[1] == 0xfe)
        {
            DWORD chars = (got - 2) / sizeof(WCHAR);
            out = malloc((chars + 1) * sizeof(WCHAR));
            if (out)
            {
                memcpy(out, raw + 2, chars * sizeof(WCHAR));
                out[chars] = 0;
            }
        }
        else
        {
            const char *src = (const char *)raw;
            DWORD len = got;
            int wlen;
            if (len >= 3 && raw[0] == 0xef && raw[1] == 0xbb && raw[2] == 0xbf)
            {
                src += 3;
                len -= 3;
            }
            wlen = MultiByteToWideChar(CP_UTF8, 0, src, len, NULL, 0);
            if (wlen > 0 && (out = malloc((wlen + 1) * sizeof(WCHAR))))
            {
                MultiByteToWideChar(CP_UTF8, 0, src, len, out, wlen);
                out[wlen] = 0;
            }
        }
    }
    free(raw);
    CloseHandle(h);
    return out;
}

static BOOL xml_is_space(WCHAR c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static WCHAR *xml_unescape_dup(const WCHAR *s, SIZE_T len)
{
    WCHAR *out = malloc((len + 1) * sizeof(WCHAR));
    SIZE_T i = 0, o = 0;
    if (!out) return NULL;
    while (i < len)
    {
        if (s[i] == '&')
        {
            if (i + 4 <= len && !wcsncmp(s + i, L"&lt;", 4)) { out[o++] = '<'; i += 4; continue; }
            if (i + 4 <= len && !wcsncmp(s + i, L"&gt;", 4)) { out[o++] = '>'; i += 4; continue; }
            if (i + 5 <= len && !wcsncmp(s + i, L"&amp;", 5)) { out[o++] = '&'; i += 5; continue; }
            if (i + 6 <= len && !wcsncmp(s + i, L"&quot;", 6)) { out[o++] = '"'; i += 6; continue; }
            if (i + 6 <= len && !wcsncmp(s + i, L"&apos;", 6)) { out[o++] = '\''; i += 6; continue; }
        }
        out[o++] = s[i++];
    }
    out[o] = 0;
    return out;
}

static BOOL xml_next_tag(struct xml_cursor *cur, const WCHAR **tag, SIZE_T *tag_len,
                         BOOL *is_close, BOOL *parse_err)
{
    if (parse_err) *parse_err = FALSE;
    while (cur->ptr < cur->end)
    {
        const WCHAR *lt = wmemchr(cur->ptr, '<', cur->end - cur->ptr);
        if (!lt) { cur->ptr = cur->end; return FALSE; }
        cur->ptr = lt + 1;
        if (cur->ptr >= cur->end)
        {
            if (parse_err) *parse_err = TRUE;
            return FALSE;
        }
        if (*cur->ptr == '?')
        {
            while (cur->ptr + 1 < cur->end && !(cur->ptr[0] == '?' && cur->ptr[1] == '>')) cur->ptr++;
            if (cur->ptr + 1 >= cur->end)
            {
                if (parse_err) *parse_err = TRUE;
                return FALSE;
            }
            cur->ptr += 2;
            continue;
        }
        if (cur->ptr + 2 < cur->end && cur->ptr[0] == '!' && cur->ptr[1] == '-' && cur->ptr[2] == '-')
        {
            cur->ptr += 3;
            while (cur->ptr + 2 < cur->end && !(cur->ptr[0] == '-' && cur->ptr[1] == '-' && cur->ptr[2] == '>')) cur->ptr++;
            if (cur->ptr + 2 >= cur->end)
            {
                if (parse_err) *parse_err = TRUE;
                return FALSE;
            }
            cur->ptr += 3;
            continue;
        }
        *is_close = FALSE;
        if (*cur->ptr == '/')
        {
            *is_close = TRUE;
            cur->ptr++;
        }
        *tag = cur->ptr;
        while (cur->ptr < cur->end && !xml_is_space(*cur->ptr) && *cur->ptr != '>' && *cur->ptr != '/')
            cur->ptr++;
        *tag_len = cur->ptr - *tag;
        if (*tag_len == 0)
        {
            if (parse_err) *parse_err = TRUE;
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

static BOOL xml_next_attr(struct xml_cursor *cur, const WCHAR **name, SIZE_T *nlen,
                          const WCHAR **val, SIZE_T *vlen, BOOL *self_close, BOOL *err)
{
    WCHAR quote;
    *err = FALSE;
    *self_close = FALSE;

    while (cur->ptr < cur->end && xml_is_space(*cur->ptr)) cur->ptr++;
    if (cur->ptr >= cur->end) { *err = TRUE; return FALSE; }
    if (*cur->ptr == '/')
    {
        cur->ptr++;
        if (cur->ptr >= cur->end || *cur->ptr != '>') { *err = TRUE; return FALSE; }
        cur->ptr++;
        *self_close = TRUE;
        return FALSE;
    }
    if (*cur->ptr == '>')
    {
        cur->ptr++;
        return FALSE;
    }

    *name = cur->ptr;
    while (cur->ptr < cur->end && !xml_is_space(*cur->ptr) && *cur->ptr != '=' && *cur->ptr != '>')
        cur->ptr++;
    *nlen = cur->ptr - *name;
    while (cur->ptr < cur->end && xml_is_space(*cur->ptr)) cur->ptr++;
    if (cur->ptr >= cur->end || *cur->ptr != '=') { *err = TRUE; return FALSE; }
    cur->ptr++;
    while (cur->ptr < cur->end && xml_is_space(*cur->ptr)) cur->ptr++;
    if (cur->ptr >= cur->end || (*cur->ptr != '"' && *cur->ptr != '\'')) { *err = TRUE; return FALSE; }
    quote = *cur->ptr++;
    *val = cur->ptr;
    while (cur->ptr < cur->end && *cur->ptr != quote) cur->ptr++;
    if (cur->ptr >= cur->end) { *err = TRUE; return FALSE; }
    *vlen = cur->ptr - *val;
    cur->ptr++;
    return TRUE;
}

static BOOL wtok_eq(const WCHAR *tok, SIZE_T len, const WCHAR *lit)
{
    SIZE_T llen = wcslen(lit);
    return len == llen && !wcsnicmp(tok, lit, len);
}

static WCHAR *manifest_component_dir(const WCHAR *manifest_path)
{
    const WCHAR *fname = PathFindFileNameW(manifest_path);
    SIZE_T len;
    WCHAR *dir;

    if (!fname || !fname[0]) return NULL;
    len = wcslen(fname);
    if (len > 9 && !wcsicmp(fname + len - 9, L".manifest"))
        len -= 9;
    else
        return NULL;
    if (!(dir = malloc((len + 1) * sizeof(WCHAR)))) return NULL;
    memcpy(dir, fname, len * sizeof(WCHAR));
    dir[len] = 0;
    return dir;
}

static HRESULT parse_component_manifest(const WCHAR *manifest_path, struct cbs_package_data *pkg)
{
    WCHAR *xml = read_text_file_wide(manifest_path);
    WCHAR *comp_dir = manifest_component_dir(manifest_path);
    struct xml_cursor cur;
    const WCHAR *tag, *aname, *aval;
    SIZE_T tlen, nlen, vlen;
    BOOL is_close, self_close, err;
    BOOL seen_identity = FALSE, reg_key_had_values = FALSE;
    WCHAR *comp_arch = NULL, *comp_name = NULL, *comp_lang = NULL, *comp_pubkey = NULL;
    WCHAR *current_reg_key = NULL;
    struct cbs_file_op *current_file_op = NULL;
    HRESULT hr = S_OK;

    if (!xml)
    {
        free(comp_dir);
        return S_OK;
    }
    cur.ptr = xml;
    cur.end = xml + wcslen(xml);

    while (xml_next_tag(&cur, &tag, &tlen, &is_close, NULL))
    {
        if (is_close)
        {
            if (wtok_eq(tag, tlen, L"registryKey"))
            {
                if (current_reg_key && !reg_key_had_values)
                {
                    struct cbs_reg_op *op = calloc(1, sizeof(*op));
                    if (op)
                    {
                        op->arch = comp_arch ? wcsdup(comp_arch) : NULL;
                        op->key_name = current_reg_key;
                        current_reg_key = NULL;
                        list_add_tail(&pkg->reg_ops, &op->entry);
                    }
                }
                free(current_reg_key);
                current_reg_key = NULL;
                reg_key_had_values = FALSE;
            }
            else if (wtok_eq(tag, tlen, L"file"))
            {
                current_file_op = NULL;
            }
            while (cur.ptr < cur.end && *cur.ptr != '>') cur.ptr++;
            if (cur.ptr < cur.end) cur.ptr++;
            continue;
        }
        if (wtok_eq(tag, tlen, L"assemblyIdentity") && !seen_identity)
        {
            seen_identity = TRUE;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"name")) { free(comp_name); comp_name = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"processorArchitecture")) { free(comp_arch); comp_arch = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"language")) { free(comp_lang); comp_lang = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"publicKeyToken")) { free(comp_pubkey); comp_pubkey = xml_unescape_dup(aval, vlen); }
            }
        }
        else if (wtok_eq(tag, tlen, L"file"))
        {
            WCHAR *fname = NULL, *src = NULL, *dst = NULL;
            current_file_op = NULL;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"name")) { free(fname); fname = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"sourceName")) { free(src); src = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"destinationPath")) { free(dst); dst = xml_unescape_dup(aval, vlen); }
            }
            if (!err && dst && (fname || src))
            {
                if ((src && !is_safe_relative_cab_entry(src)) ||
                    (fname && !is_safe_relative_cab_entry(fname)))
                {
                    free(fname);
                    free(src);
                    free(dst);
                    hr = CBS_E_INVALID_PACKAGE;
                    break;
                }
                {
                    struct cbs_file_op *op = calloc(1, sizeof(*op));
                    if (op)
                    {
                        list_init(&op->links);
                        op->component_dir = comp_dir ? wcsdup(comp_dir) : NULL;
                        op->arch = comp_arch ? wcsdup(comp_arch) : NULL;
                        op->asm_name = comp_name ? wcsdup(comp_name) : NULL;
                        op->asm_lang = comp_lang ? wcsdup(comp_lang) : NULL;
                        op->asm_pubkey = comp_pubkey ? wcsdup(comp_pubkey) : NULL;
                        op->name = fname;
                        op->source_name = src;
                        op->dest_path = dst;
                        list_add_tail(&pkg->file_ops, &op->entry);
                        if (!self_close) current_file_op = op;
                        fname = src = dst = NULL;
                    }
                }
            }
            free(fname);
            free(src);
            free(dst);
        }
        else if (wtok_eq(tag, tlen, L"link") && current_file_op)
        {
            WCHAR *link_dst = NULL;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"destination")) { free(link_dst); link_dst = xml_unescape_dup(aval, vlen); }
            }
            if (!err && link_dst && link_dst[0])
            {
                struct cbs_link_op *lop = calloc(1, sizeof(*lop));
                if (lop)
                {
                    lop->destination = link_dst;
                    list_add_tail(&current_file_op->links, &lop->entry);
                    link_dst = NULL;
                }
            }
            free(link_dst);
        }
        else if (wtok_eq(tag, tlen, L"gac") && current_file_op)
        {
            WCHAR *clrarch = NULL, *clrver = NULL, *mver = NULL, *fcopy = NULL;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"clrarch")) { free(clrarch); clrarch = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"clrversion")) { free(clrver); clrver = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"managedversion")) { free(mver); mver = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"fileCopy")) { free(fcopy); fcopy = xml_unescape_dup(aval, vlen); }
            }
            if (!err && (!fcopy || wcsicmp(fcopy, L"false")))
            {
                free(current_file_op->gac_clrarch);
                free(current_file_op->gac_clrversion);
                free(current_file_op->gac_managedver);
                current_file_op->has_gac = TRUE;
                current_file_op->gac_clrarch = clrarch;
                current_file_op->gac_clrversion = clrver;
                current_file_op->gac_managedver = mver;
                clrarch = clrver = mver = NULL;
            }
            free(clrarch); free(clrver); free(mver); free(fcopy);
        }
        else if (wtok_eq(tag, tlen, L"registryKey"))
        {
            free(current_reg_key);
            current_reg_key = NULL;
            reg_key_had_values = FALSE;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"keyName"))
                {
                    free(current_reg_key);
                    current_reg_key = xml_unescape_dup(aval, vlen);
                }
            }
            if (self_close)
            {
                if (current_reg_key)
                {
                    struct cbs_reg_op *op = calloc(1, sizeof(*op));
                    if (op)
                    {
                        op->arch = comp_arch ? wcsdup(comp_arch) : NULL;
                        op->key_name = current_reg_key;
                        current_reg_key = NULL;
                        list_add_tail(&pkg->reg_ops, &op->entry);
                    }
                }
                free(current_reg_key);
                current_reg_key = NULL;
            }
        }
        else if (wtok_eq(tag, tlen, L"registryValue") && current_reg_key)
        {
            WCHAR *vname = NULL, *vtype = NULL, *vdata = NULL;
            reg_key_had_values = TRUE;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"name")) { free(vname); vname = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"valueType")) { free(vtype); vtype = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"value")) { free(vdata); vdata = xml_unescape_dup(aval, vlen); }
            }
            if (!err && vtype)
            {
                struct cbs_reg_op *op = calloc(1, sizeof(*op));
                if (op)
                {
                    op->arch = comp_arch ? wcsdup(comp_arch) : NULL;
                    op->key_name = wcsdup(current_reg_key);
                    op->value_name = vname ? vname : wcsdup(L"");
                    op->value_type = vtype;
                    op->value_data = vdata ? vdata : wcsdup(L"");
                    if (op->key_name && op->value_name && op->value_data)
                    {
                        list_add_tail(&pkg->reg_ops, &op->entry);
                        vname = vtype = vdata = NULL;
                    }
                    else
                    {
                        free(op->arch);
                        free(op->key_name);
                        if (!vname) free(op->value_name);
                        if (!vdata) free(op->value_data);
                        free(op);
                    }
                }
            }
            free(vname); free(vtype); free(vdata);
        }
        else
        {
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err)) {}
        }
    }
    free(current_reg_key);
    free(comp_arch);
    free(comp_name);
    free(comp_lang);
    free(comp_pubkey);
    free(comp_dir);
    free(xml);
    return hr;
}

static BOOL is_valid_identity_component(const WCHAR *s, BOOL allow_empty)
{
    const WCHAR *p;
    if (!s) return allow_empty;
    if (!s[0]) return allow_empty;
    for (p = s; *p; p++)
    {
        if (*p < 0x20 || *p == '~' || *p == '\\' || *p == '/')
            return FALSE;
    }
    return TRUE;
}

static HRESULT parse_mum_xml(const WCHAR *xml, struct cbs_package_data *pkg)
{
    struct xml_cursor cur;
    const WCHAR *tag, *aname, *aval;
    SIZE_T tlen, nlen, vlen;
    BOOL is_close, self_close, err, tag_err = FALSE;
    BOOL saw_assembly = FALSE, saw_package = FALSE, in_parent = FALSE, in_detect_update = FALSE;
    struct cbs_update_data *cur_upd = NULL;

    cur.ptr = xml;
    cur.end = xml + wcslen(xml);

    while (xml_next_tag(&cur, &tag, &tlen, &is_close, &tag_err))
    {
        if (is_close)
        {
            if (wtok_eq(tag, tlen, L"parent")) in_parent = FALSE;
            else if (wtok_eq(tag, tlen, L"detectUpdate")) in_detect_update = FALSE;
            else if (wtok_eq(tag, tlen, L"update") && !in_detect_update) cur_upd = NULL;
            while (cur.ptr < cur.end && *cur.ptr != '>') cur.ptr++;
            if (cur.ptr >= cur.end) return CBS_E_XML_PARSER_FAILURE;
            cur.ptr++;
            continue;
        }

        if (wtok_eq(tag, tlen, L"assembly"))
        {
            saw_assembly = TRUE;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"displayName")) { free(pkg->display_name); pkg->display_name = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"description")) { free(pkg->description); pkg->description = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"company")) { free(pkg->company); pkg->company = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"copyright")) { free(pkg->copyright); pkg->copyright = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"supportInformation")) { free(pkg->support_info); pkg->support_info = xml_unescape_dup(aval, vlen); }
            }
            if (err) return CBS_E_XML_PARSER_FAILURE;
        }
        else if (wtok_eq(tag, tlen, L"assemblyIdentity") && !saw_package && !in_parent && !pkg->name)
        {
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"name")) { free(pkg->name); pkg->name = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"publicKeyToken")) { free(pkg->pubkey); pkg->pubkey = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"processorArchitecture")) { free(pkg->arch); pkg->arch = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"language"))
                {
                    WCHAR *l = xml_unescape_dup(aval, vlen);
                    free(pkg->lang);
                    if (l && !wcsicmp(l, L"neutral")) { free(l); pkg->lang = wcsdup(L""); }
                    else pkg->lang = l;
                }
                else if (wtok_eq(aname, nlen, L"version")) { free(pkg->version); pkg->version = xml_unescape_dup(aval, vlen); }
            }
            if (err) return CBS_E_XML_PARSER_FAILURE;
        }
        else if (wtok_eq(tag, tlen, L"package"))
        {
            saw_package = TRUE;
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"identifier"))
                {
                    if (!pkg->display_name) pkg->display_name = xml_unescape_dup(aval, vlen);
                }
                else if (wtok_eq(aname, nlen, L"releaseType")) { free(pkg->release_type); pkg->release_type = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"restart")) { free(pkg->restart); pkg->restart = xml_unescape_dup(aval, vlen); }
                else if (wtok_eq(aname, nlen, L"permanence")) { free(pkg->permanence); pkg->permanence = xml_unescape_dup(aval, vlen); }
            }
            if (err) return CBS_E_XML_PARSER_FAILURE;
        }
        else if (wtok_eq(tag, tlen, L"parent"))
        {
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err)) {}
            if (err) return CBS_E_XML_PARSER_FAILURE;
            if (!self_close) in_parent = TRUE;
        }
        else if (wtok_eq(tag, tlen, L"detectUpdate"))
        {
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err)) {}
            if (err) return CBS_E_XML_PARSER_FAILURE;
            if (!self_close) in_detect_update = TRUE;
        }
        else if (wtok_eq(tag, tlen, L"update"))
        {
            if (in_detect_update && cur_upd)
            {
                while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
                {
                    if (wtok_eq(aname, nlen, L"name") && !cur_upd->parent)
                        cur_upd->parent = xml_unescape_dup(aval, vlen);
                }
                if (err) return CBS_E_XML_PARSER_FAILURE;
            }
            else
            {
                struct cbs_update_data *u = calloc(1, sizeof(*u));
                if (!u) return E_OUTOFMEMORY;
                u->applicability = CbsApplicabilityApplicable;
                u->selectability = CbsSelectabilityAllClass;
                u->current_state = CbsInstallStateStaged;
                u->requested_state = CbsInstallStateStaged;
                while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
                {
                    if (wtok_eq(aname, nlen, L"name")) { free(u->name); u->name = xml_unescape_dup(aval, vlen); }
                    else if (wtok_eq(aname, nlen, L"displayName")) { free(u->display_name); u->display_name = xml_unescape_dup(aval, vlen); }
                    else if (wtok_eq(aname, nlen, L"description")) { free(u->description); u->description = xml_unescape_dup(aval, vlen); }
                    else if (wtok_eq(aname, nlen, L"restart")) { free(u->restart); u->restart = xml_unescape_dup(aval, vlen); }
                }
                if (err || !u->name)
                {
                    free(u->name); free(u->display_name); free(u->description); free(u->restart);
                    free(u);
                    if (err) return CBS_E_XML_PARSER_FAILURE;
                }
                else
                {
                    list_add_tail(&pkg->updates, &u->entry);
                    if (!self_close) cur_upd = u;
                }
            }
        }
        else if (wtok_eq(tag, tlen, L"detectNone") && cur_upd)
        {
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err))
            {
                if (wtok_eq(aname, nlen, L"default") && wtok_eq(aval, vlen, L"true"))
                    cur_upd->current_state = CbsInstallStateInstalled;
            }
            if (err) return CBS_E_XML_PARSER_FAILURE;
        }
        else
        {
            while (xml_next_attr(&cur, &aname, &nlen, &aval, &vlen, &self_close, &err)) {}
            if (err) return CBS_E_XML_PARSER_FAILURE;
        }
    }

    if (tag_err || !saw_assembly || !is_valid_identity_component(pkg->name, FALSE) ||
        !is_valid_identity_component(pkg->pubkey, TRUE) ||
        !is_valid_identity_component(pkg->arch, TRUE) ||
        !is_valid_identity_component(pkg->lang, TRUE) ||
        !is_valid_identity_component(pkg->version, TRUE))
        return CBS_E_XML_PARSER_FAILURE;

    if (!pkg->pubkey && !(pkg->pubkey = wcsdup(L""))) return E_OUTOFMEMORY;
    if (!pkg->arch && !(pkg->arch = wcsdup(L""))) return E_OUTOFMEMORY;
    if (!pkg->lang && !(pkg->lang = wcsdup(L""))) return E_OUTOFMEMORY;
    if (!pkg->version && !(pkg->version = wcsdup(L""))) return E_OUTOFMEMORY;
    if (!pkg->release_type && !(pkg->release_type = wcsdup(L"Update"))) return E_OUTOFMEMORY;
    if (!pkg->restart && !(pkg->restart = wcsdup(L"Possible"))) return E_OUTOFMEMORY;
    if (!pkg->permanence && !(pkg->permanence = wcsdup(L"removable"))) return E_OUTOFMEMORY;

    {
        SIZE_T len = wcslen(pkg->name) + wcslen(pkg->pubkey) + wcslen(pkg->arch) +
                     wcslen(pkg->lang) + wcslen(pkg->version) + 5;
        if (!(pkg->identity_str = malloc(len * sizeof(WCHAR)))) return E_OUTOFMEMORY;
        swprintf(pkg->identity_str, len, L"%s~%s~%s~%s~%s",
                 pkg->name, pkg->pubkey, pkg->arch, pkg->lang, pkg->version);
    }

    return S_OK;
}

static WCHAR *find_mum_in_dir(const WCHAR *dir)
{
    WCHAR *cand = join_path(dir, L"update.mum");
    WIN32_FIND_DATAW fd;
    HANDLE h;

    if (cand && GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES)
        return cand;
    free(cand);

    if (!(cand = join_path(dir, L"*.mum"))) return NULL;
    h = FindFirstFileW(cand, &fd);
    free(cand);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    cand = join_path(dir, fd.cFileName);
    FindClose(h);
    return cand;
}

static HRESULT scan_manifests_in_dir(const WCHAR *dir, struct cbs_package_data *pkg)
{
    WCHAR *pat = join_path(dir, L"*.manifest");
    WIN32_FIND_DATAW fd;
    HANDLE h;
    HRESULT hr = S_OK;

    if (!pat) return E_OUTOFMEMORY;
    h = FindFirstFileW(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return S_OK;
    do
    {
        WCHAR *full;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if ((full = join_path(dir, fd.cFileName)))
        {
            hr = parse_component_manifest(full, pkg);
            free(full);
            if (FAILED(hr)) break;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return hr;
}

static DWORD read_reg_dword(HKEY hkey, const WCHAR *name, DWORD def_val)
{
    DWORD val = def_val, type = 0, sz = sizeof(val);
    if (!RegQueryValueExW(hkey, name, NULL, &type, (BYTE *)&val, &sz) &&
        type == REG_DWORD && sz == sizeof(val))
        return val;
    return def_val;
}

static WCHAR *read_reg_str(HKEY hkey, const WCHAR *name)
{
    DWORD type = 0, sz = 0, alloc_sz;
    WCHAR *buf;
    if (RegQueryValueExW(hkey, name, NULL, &type, NULL, &sz) ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || !sz)
        return NULL;
    alloc_sz = sz;
    if (!(buf = malloc(alloc_sz + sizeof(WCHAR)))) return NULL;
    if (RegQueryValueExW(hkey, name, NULL, &type, (BYTE *)buf, &sz) ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || sz > alloc_sz)
    {
        free(buf);
        return NULL;
    }
    buf[sz / sizeof(WCHAR)] = 0;
    return buf;
}

HRESULT cbs_load_package_from_source(CbsPackageType pkg_type, const WCHAR *source_path,
                                     const WCHAR *sandbox_path, struct cbs_package_data **out)
{
    struct cbs_package_data *pkg;
    WCHAR *xml = NULL, *mum_path = NULL;
    HRESULT hr;
    HKEY hpkg;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!source_path || !source_path[0]) return E_INVALIDARG;

    if (!(pkg = calloc(1, sizeof(*pkg)))) return E_OUTOFMEMORY;
    pkg->ref = 1;
    list_init(&pkg->updates);
    list_init(&pkg->file_ops);
    list_init(&pkg->reg_ops);
    pkg->package_type = pkg_type;
    pkg->visibility = 1;
    pkg->current_state = CbsInstallStateAbsent;

    if (pkg_type == CbsPackageTypeXmlString)
    {
        pkg->manifest_only = TRUE;
        hr = parse_mum_xml(source_path, pkg);
        if (FAILED(hr)) { cbs_package_data_free(pkg); return hr; }
    }
    else if (pkg_type == CbsPackageTypeManifest)
    {
        pkg->manifest_only = TRUE;
        if (!(xml = read_text_file_wide(source_path)))
        {
            cbs_package_data_free(pkg);
            return CBS_E_OPEN_FAILED;
        }
        hr = parse_mum_xml(xml, pkg);
        free(xml);
        if (FAILED(hr)) { cbs_package_data_free(pkg); return hr; }
        pkg->install_name = wcsdup(PathFindFileNameW(source_path));
        pkg->install_location = wcsdup(source_path);
    }
    else if (pkg_type == CbsPackageTypeCabinet)
    {
        DWORD attrs = GetFileAttributesW(source_path);
        if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY))
        {
            cbs_package_data_free(pkg);
            return CBS_E_OPEN_FAILED;
        }
        if (sandbox_path && sandbox_path[0])
        {
            CreateDirectoryW(sandbox_path, NULL);
            pkg->sandbox_dir = wcsdup(sandbox_path);
            pkg->own_sandbox = FALSE;
        }
        else
        {
            pkg->sandbox_dir = create_sandbox_dir();
            pkg->own_sandbox = TRUE;
        }
        if (!pkg->sandbox_dir || !extract_cab_file(source_path, pkg->sandbox_dir))
        {
            cbs_package_data_free(pkg);
            return CBS_E_OPEN_FAILED;
        }
        if (!(mum_path = find_mum_in_dir(pkg->sandbox_dir)) || !(xml = read_text_file_wide(mum_path)))
        {
            free(mum_path);
            cbs_package_data_free(pkg);
            return CBS_E_INVALID_PACKAGE;
        }
        hr = parse_mum_xml(xml, pkg);
        free(xml);
        if (FAILED(hr)) { free(mum_path); cbs_package_data_free(pkg); return hr; }
        pkg->install_name = wcsdup(PathFindFileNameW(mum_path));
        pkg->install_location = wcsdup(source_path);
        free(mum_path);
        hr = scan_manifests_in_dir(pkg->sandbox_dir, pkg);
        if (FAILED(hr)) { cbs_package_data_free(pkg); return hr; }
    }
    else if (pkg_type == CbsPackageTypeExpanded || pkg_type == CbsPackageTypeExpandedWithMum)
    {
        DWORD attrs = GetFileAttributesW(source_path);
        if (attrs == INVALID_FILE_ATTRIBUTES)
        {
            cbs_package_data_free(pkg);
            return CBS_E_OPEN_FAILED;
        }
        if (attrs & FILE_ATTRIBUTE_DIRECTORY)
        {
            pkg->sandbox_dir = wcsdup(source_path);
            pkg->own_sandbox = FALSE;
            mum_path = find_mum_in_dir(source_path);
        }
        else
        {
            WCHAR *dir = wcsdup(source_path), *slash;
            if (dir)
            {
                slash = wcsrchr(dir, '\\');
                if (!slash) slash = wcsrchr(dir, '/');
                if (slash) *slash = 0;
                else { free(dir); dir = wcsdup(L"."); }
            }
            pkg->sandbox_dir = dir;
            pkg->own_sandbox = FALSE;
            mum_path = wcsdup(source_path);
        }
        if (!mum_path || !(xml = read_text_file_wide(mum_path)))
        {
            free(mum_path);
            cbs_package_data_free(pkg);
            return CBS_E_OPEN_FAILED;
        }
        hr = parse_mum_xml(xml, pkg);
        free(xml);
        if (FAILED(hr)) { free(mum_path); cbs_package_data_free(pkg); return hr; }
        pkg->install_name = wcsdup(PathFindFileNameW(mum_path));
        pkg->install_location = wcsdup(source_path);
        free(mum_path);
        if (pkg->sandbox_dir)
        {
            hr = scan_manifests_in_dir(pkg->sandbox_dir, pkg);
            if (FAILED(hr)) { cbs_package_data_free(pkg); return hr; }
        }
    }
    else
    {
        cbs_package_data_free(pkg);
        return E_INVALIDARG;
    }

    /* Check if this package is already registered in CBS\Packages */
    if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_READ, &hpkg))
    {
        HKEY hsub;
        if (!RegOpenKeyExW(hpkg, pkg->identity_str, 0, KEY_READ, &hsub))
        {
            DWORD st = read_reg_dword(hsub, L"CurrentState", CbsStateAbsent);
            pkg->current_state = cbs_state_to_install_state((CbsState)st);
            RegCloseKey(hsub);
        }
        RegCloseKey(hpkg);
    }

    *out = pkg;
    return S_OK;
}

static BOOL split_identity_into_pkg(const WCHAR *id_str, struct cbs_package_data *pkg)
{
    const WCHAR *p = id_str, *parts[5];
    SIZE_T lens[5];
    int i;
    WCHAR *vals[5] = { NULL };

    for (i = 0; i < 4; i++)
    {
        const WCHAR *t = wcschr(p, '~');
        if (!t) break;
        parts[i] = p;
        lens[i] = t - p;
        p = t + 1;
    }
    if (i == 4)
    {
        parts[4] = p;
        lens[4] = wcslen(p);
        for (i = 0; i < 5; i++)
        {
            vals[i] = malloc((lens[i] + 1) * sizeof(WCHAR));
            if (!vals[i]) { while (i--) free(vals[i]); return FALSE; }
            memcpy(vals[i], parts[i], lens[i] * sizeof(WCHAR));
            vals[i][lens[i]] = 0;
        }
        pkg->name = vals[0];
        pkg->pubkey = vals[1];
        pkg->arch = vals[2];
        pkg->lang = vals[3];
        pkg->version = vals[4];
        return TRUE;
    }
    pkg->name = wcsdup(id_str);
    pkg->pubkey = wcsdup(L"");
    pkg->arch = wcsdup(L"");
    pkg->lang = wcsdup(L"");
    pkg->version = wcsdup(L"");
    return TRUE;
}

HRESULT cbs_load_package_from_registry(const WCHAR *identity_str, struct cbs_package_data **out)
{
    struct cbs_package_data *pkg;
    HKEY hroot, hpkg, hupd;
    DWORD st, hi, lo;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!identity_str || !identity_str[0]) return E_INVALIDARG;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_READ, &hroot))
        return CBS_E_OPEN_FAILED;

    if (RegOpenKeyExW(hroot, identity_str, 0, KEY_READ, &hpkg))
    {
        RegCloseKey(hroot);
        return CBS_E_OPEN_FAILED;
    }
    RegCloseKey(hroot);

    if (!(pkg = calloc(1, sizeof(*pkg))))
    {
        RegCloseKey(hpkg);
        return E_OUTOFMEMORY;
    }
    pkg->ref = 1;
    list_init(&pkg->updates);
    list_init(&pkg->file_ops);
    list_init(&pkg->reg_ops);

    if (!(pkg->identity_str = wcsdup(identity_str)) || !split_identity_into_pkg(identity_str, pkg))
    {
        RegCloseKey(hpkg);
        cbs_package_data_free(pkg);
        return E_OUTOFMEMORY;
    }
    pkg->is_foundation = !wcsnicmp(identity_str, L"Microsoft-Windows-Foundation-Package~", 37);

    st = read_reg_dword(hpkg, L"CurrentState", CbsStateInstalled);
    pkg->current_state = cbs_state_to_install_state((CbsState)st);
    pkg->visibility = read_reg_dword(hpkg, L"Visibility", 1);
    pkg->display_name = read_reg_str(hpkg, L"DisplayName");
    pkg->description = read_reg_str(hpkg, L"Description");
    pkg->release_type = read_reg_str(hpkg, L"ReleaseType");
    pkg->restart = read_reg_str(hpkg, L"Restart");
    pkg->permanence = read_reg_str(hpkg, L"Permanence");
    pkg->company = read_reg_str(hpkg, L"Company");
    pkg->copyright = read_reg_str(hpkg, L"Copyright");
    pkg->product_name = read_reg_str(hpkg, L"ProductName");
    pkg->product_version = read_reg_str(hpkg, L"ProductVersion");
    pkg->support_info = read_reg_str(hpkg, L"SupportInformation");
    pkg->install_name = read_reg_str(hpkg, L"InstallName");
    pkg->install_location = read_reg_str(hpkg, L"InstallLocation");
    pkg->install_client = read_reg_str(hpkg, L"InstallClient");
    pkg->install_user = read_reg_str(hpkg, L"InstallUser");
    pkg->capability_id = read_reg_str(hpkg, L"CapabilityIdentity");

    hi = read_reg_dword(hpkg, L"InstallTimeHigh", 0);
    lo = read_reg_dword(hpkg, L"InstallTimeLow", 0);
    pkg->install_time = ((UINT64)hi << 32) | lo;

    if (!pkg->release_type)
        pkg->release_type = wcsdup(pkg->is_foundation ? L"Foundation" : L"Update");
    if (!pkg->restart)
        pkg->restart = wcsdup(L"Possible");
    if (!pkg->permanence)
        pkg->permanence = wcsdup(pkg->current_state == CbsInstallStatePermanent ? L"permanent" : L"removable");

    /* Load updates from Updates subkey */
    if (!RegOpenKeyExW(hpkg, L"Updates", 0, KEY_READ, &hupd))
    {
        WCHAR val_name[256];
        DWORD idx = 0;

        for (;;)
        {
            DWORD nlen = ARRAY_SIZE(val_name), type = 0, uval = 0, dsz = sizeof(uval);
            LONG r = RegEnumValueW(hupd, idx++, val_name, &nlen, NULL, &type, (BYTE *)&uval, &dsz);
            const struct cbs_feature_def *def;
            struct cbs_update_data *u;

            if (r == ERROR_NO_MORE_ITEMS) break;
            if (r != ERROR_SUCCESS || type != REG_DWORD || dsz != sizeof(uval)) continue;

            if (!(u = calloc(1, sizeof(*u)))) continue;
            def = cbs_find_builtin_feature(val_name);
            u->name = wcsdup(val_name);
            u->display_name = wcsdup(def ? def->display_name : val_name);
            u->description = wcsdup(def ? def->description : val_name);
            u->restart = wcsdup(L"Possible");
            u->parent = (def && def->parent) ? wcsdup(def->parent) : NULL;
            if (!u->name || !u->display_name || !u->description || !u->restart ||
                (def && def->parent && !u->parent))
            {
                free(u->name); free(u->display_name); free(u->description);
                free(u->restart); free(u->parent); free(u);
                continue;
            }
            u->applicability = CbsApplicabilityApplicable;
            u->selectability = (def && !def->parent) ? CbsSelectabilityRootClass : CbsSelectabilityAllClass;
            u->current_state = cbs_state_to_install_state((CbsState)uval);
            u->requested_state = u->current_state;
            list_add_tail(&pkg->updates, &u->entry);
        }
        RegCloseKey(hupd);
    }

    /* Ensure all built-in .NET features exist on the foundation package */
    if (pkg->is_foundation)
    {
        UINT count = 0, i;
        const struct cbs_feature_def *defs = cbs_get_builtin_features(&count);

        for (i = 0; i < count; i++)
        {
            struct cbs_update_data *u;
            BOOL found = FALSE;

            LIST_FOR_EACH_ENTRY(u, &pkg->updates, struct cbs_update_data, entry)
            {
                if (!wcsicmp(u->name, defs[i].name)) { found = TRUE; break; }
            }
            if (!found && (u = calloc(1, sizeof(*u))))
            {
                u->name = wcsdup(defs[i].name);
                u->display_name = wcsdup(defs[i].display_name);
                u->description = wcsdup(defs[i].description);
                u->restart = wcsdup(L"Possible");
                u->parent = defs[i].parent ? wcsdup(defs[i].parent) : NULL;
                if (!u->name || !u->display_name || !u->description || !u->restart ||
                    (defs[i].parent && !u->parent))
                {
                    free(u->name); free(u->display_name); free(u->description);
                    free(u->restart); free(u->parent); free(u);
                    continue;
                }
                u->applicability = CbsApplicabilityApplicable;
                u->selectability = defs[i].parent ? CbsSelectabilityAllClass : CbsSelectabilityRootClass;
                u->current_state = cbs_state_to_install_state(defs[i].default_state);
                u->requested_state = u->current_state;
                list_add_tail(&pkg->updates, &u->entry);
            }
        }
    }

    RegCloseKey(hpkg);
    *out = pkg;
    return S_OK;
}

static void write_reg_str(HKEY hkey, const WCHAR *name, const WCHAR *val)
{
    if (val)
        RegSetValueExW(hkey, name, 0, REG_SZ, (const BYTE *)val, (DWORD)((wcslen(val) + 1) * sizeof(WCHAR)));
}

static void write_reg_dword(HKEY hkey, const WCHAR *name, DWORD val)
{
    RegSetValueExW(hkey, name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
}

HRESULT cbs_save_package_to_registry(const struct cbs_package_data *data, const WCHAR *client_id)
{
    HKEY hroot, hpkg, hupd;
    FILETIME ft;
    DWORD st;
    struct cbs_update_data *u;

    if (!data || !data->identity_str) return E_INVALIDARG;

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hroot, NULL))
        return E_ACCESSDENIED;

    if (RegCreateKeyExW(hroot, data->identity_str, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hpkg, NULL))
    {
        RegCloseKey(hroot);
        return E_ACCESSDENIED;
    }
    RegCloseKey(hroot);

    st = (DWORD)cbs_install_state_to_state(data->current_state);
    write_reg_dword(hpkg, L"CurrentState", st);
    write_reg_dword(hpkg, L"Visibility", data->visibility ? data->visibility : 1);
    write_reg_dword(hpkg, L"SelfUpdate", 0);
    write_reg_str(hpkg, L"InstallClient", client_id ? client_id : (data->install_client ? data->install_client : L"Wine"));
    write_reg_str(hpkg, L"InstallName", data->install_name ? data->install_name : L"update.mum");
    write_reg_str(hpkg, L"InstallLocation", data->install_location ? data->install_location : L"");
    write_reg_str(hpkg, L"InstallUser", data->install_user ? data->install_user : L"S-1-5-18");
    write_reg_str(hpkg, L"DisplayName", data->display_name);
    write_reg_str(hpkg, L"Description", data->description);
    write_reg_str(hpkg, L"ReleaseType", data->release_type);
    write_reg_str(hpkg, L"Restart", data->restart);
    write_reg_str(hpkg, L"Permanence", data->permanence);
    write_reg_str(hpkg, L"Company", data->company);
    write_reg_str(hpkg, L"Copyright", data->copyright);
    write_reg_str(hpkg, L"ProductName", data->product_name);
    write_reg_str(hpkg, L"ProductVersion", data->product_version);
    write_reg_str(hpkg, L"SupportInformation", data->support_info);
    write_reg_str(hpkg, L"CapabilityIdentity", data->capability_id);

    GetSystemTimeAsFileTime(&ft);
    write_reg_dword(hpkg, L"InstallTimeHigh", ft.dwHighDateTime);
    write_reg_dword(hpkg, L"InstallTimeLow", ft.dwLowDateTime);

    if (!list_empty(&data->updates))
    {
        if (!RegCreateKeyExW(hpkg, L"Updates", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &hupd, NULL))
        {
            LIST_FOR_EACH_ENTRY(u, &data->updates, struct cbs_update_data, entry)
            {
                DWORD ust = (DWORD)cbs_install_state_to_state(u->current_state);
                write_reg_dword(hupd, u->name, ust);
            }
            RegCloseKey(hupd);
        }
    }

    RegCloseKey(hpkg);
    return S_OK;
}

HRESULT cbs_delete_package_from_registry(const WCHAR *identity_str)
{
    HKEY hroot;
    if (!identity_str) return E_INVALIDARG;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, CBS_REG_PACKAGES, 0, KEY_ALL_ACCESS, &hroot))
        return CBS_E_OPEN_FAILED;
    RegDeleteTreeW(hroot, identity_str);
    RegCloseKey(hroot);
    return S_OK;
}

static HKEY parse_root_hkey(const WCHAR *key_name, const WCHAR **subkey)
{
    const WCHAR *bs = wcschr(key_name, '\\');
    SIZE_T len;
    if (!bs) return NULL;
    len = bs - key_name;
    *subkey = bs + 1;
    if (len == 18 && !wcsnicmp(key_name, L"HKEY_LOCAL_MACHINE", 18)) return HKEY_LOCAL_MACHINE;
    if (len == 17 && !wcsnicmp(key_name, L"HKEY_CURRENT_USER", 17)) return HKEY_CURRENT_USER;
    if (len == 17 && !wcsnicmp(key_name, L"HKEY_CLASSES_ROOT", 17)) return HKEY_CLASSES_ROOT;
    if (len == 10 && !wcsnicmp(key_name, L"HKEY_USERS", 10)) return HKEY_USERS;
    return NULL;
}

static BOOL arch_is_wow64(const WCHAR *arch)
{
#ifdef __x86_64__
    return arch && (!wcsicmp(arch, L"x86") || !wcsicmp(arch, L"wow64"));
#else
    return FALSE;
#endif
}

static BOOL get_reg_cv_path(const WCHAR *val_name, WCHAR *buf, DWORD cch)
{
    HKEY hkey;
    DWORD type = 0, sz = cch * sizeof(WCHAR);
    REGSAM sam = KEY_READ;
#ifdef __x86_64__
    sam |= KEY_WOW64_64KEY;
#endif
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion",
                      0, sam, &hkey))
        return FALSE;
    if (RegQueryValueExW(hkey, val_name, NULL, &type, (BYTE *)buf, &sz) ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || sz < sizeof(WCHAR))
    {
        RegCloseKey(hkey);
        return FALSE;
    }
    RegCloseKey(hkey);
    buf[min(cch - 1, sz / sizeof(WCHAR))] = 0;
    return buf[0] != 0;
}

static BOOL resolve_cbs_variable(const WCHAR *arch, const WCHAR *var, SIZE_T var_len,
                                 WCHAR *out, DWORD cch_out)
{
    WCHAR win_dir[MAX_PATH], sys_dir[MAX_PATH];
    BOOL wow64 = arch_is_wow64(arch);

    if (wtok_eq(var, var_len, L"assembly.empty"))
    {
        out[0] = 0;
        return TRUE;
    }

    if (!GetWindowsDirectoryW(win_dir, ARRAY_SIZE(win_dir)))
        return FALSE;

    if (wtok_eq(var, var_len, L"runtime.windows"))
    {
        wcsncpy(out, win_dir, cch_out - 1);
        out[cch_out - 1] = 0;
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.bootdrive"))
    {
        if (wcslen(win_dir) >= 2 && win_dir[1] == ':' && cch_out >= 3)
        {
            out[0] = win_dir[0];
            out[1] = ':';
            out[2] = 0;
            return TRUE;
        }
        return FALSE;
    }
    if (wtok_eq(var, var_len, L"runtime.inf"))
    {
        swprintf(out, cch_out, L"%s\\inf", win_dir);
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.fonts"))
    {
        swprintf(out, cch_out, L"%s\\Fonts", win_dir);
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.system32") ||
        wtok_eq(var, var_len, L"runtime.drivers") ||
        wtok_eq(var, var_len, L"runtime.wbem"))
    {
        DWORD n = 0;
        if (wow64) n = GetSystemWow64DirectoryW(sys_dir, ARRAY_SIZE(sys_dir));
        if (!n || n >= ARRAY_SIZE(sys_dir))
            n = GetSystemDirectoryW(sys_dir, ARRAY_SIZE(sys_dir));
        if (!n || n >= ARRAY_SIZE(sys_dir)) return FALSE;
        if (wtok_eq(var, var_len, L"runtime.drivers"))
            swprintf(out, cch_out, L"%s\\drivers", sys_dir);
        else if (wtok_eq(var, var_len, L"runtime.wbem"))
            swprintf(out, cch_out, L"%s\\wbem", sys_dir);
        else
        {
            wcsncpy(out, sys_dir, cch_out - 1);
            out[cch_out - 1] = 0;
        }
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.syswow64"))
    {
        DWORD n = GetSystemWow64DirectoryW(sys_dir, ARRAY_SIZE(sys_dir));
        if (!n || n >= ARRAY_SIZE(sys_dir))
            n = GetSystemDirectoryW(sys_dir, ARRAY_SIZE(sys_dir));
        if (!n || n >= ARRAY_SIZE(sys_dir)) return FALSE;
        wcsncpy(out, sys_dir, cch_out - 1);
        out[cch_out - 1] = 0;
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.programfiles") ||
        wtok_eq(var, var_len, L"runtime.programfilesx86"))
    {
        BOOL x86 = wow64 || wtok_eq(var, var_len, L"runtime.programfilesx86");
        if (x86 && get_reg_cv_path(L"ProgramFilesDir (x86)", out, cch_out)) return TRUE;
        if (!x86 && get_reg_cv_path(L"ProgramFilesDir", out, cch_out)) return TRUE;
        swprintf(out, cch_out, L"%c%c\\%s", win_dir[0], win_dir[1],
                 x86 ? L"Program Files (x86)" : L"Program Files");
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.commonfiles") ||
        wtok_eq(var, var_len, L"runtime.commonfilesx86"))
    {
        BOOL x86 = wow64 || wtok_eq(var, var_len, L"runtime.commonfilesx86");
        if (x86 && get_reg_cv_path(L"CommonFilesDir (x86)", out, cch_out)) return TRUE;
        if (!x86 && get_reg_cv_path(L"CommonFilesDir", out, cch_out)) return TRUE;
        swprintf(out, cch_out, L"%c%c\\%s\\Common Files", win_dir[0], win_dir[1],
                 x86 ? L"Program Files (x86)" : L"Program Files");
        return TRUE;
    }
    if (wtok_eq(var, var_len, L"runtime.programdata"))
    {
        DWORD n = ExpandEnvironmentStringsW(L"%ProgramData%", out, cch_out);
        if (n > 0 && n < cch_out && out[0] != '%') return TRUE;
        swprintf(out, cch_out, L"%c%c\\ProgramData", win_dir[0], win_dir[1]);
        return TRUE;
    }
    return FALSE;
}

static BOOL append_wstr(WCHAR **buf, SIZE_T *len, SIZE_T *cap, const WCHAR *src, SIZE_T slen)
{
    if (*len + slen + 1 > *cap)
    {
        SIZE_T ncap = max(*cap ? *cap * 2 : 128, *len + slen + 1);
        WCHAR *nbuf = realloc(*buf, ncap * sizeof(WCHAR));
        if (!nbuf) return FALSE;
        *buf = nbuf;
        *cap = ncap;
    }
    if (slen) memcpy(*buf + *len, src, slen * sizeof(WCHAR));
    *len += slen;
    (*buf)[*len] = 0;
    return TRUE;
}

static WCHAR *expand_cbs_string(const WCHAR *arch, const WCHAR *input, BOOL expand_env)
{
    WCHAR *out = NULL;
    SIZE_T len = 0, cap = 0;
    const WCHAR *p = input;

    if (!input) return NULL;
    if (!append_wstr(&out, &len, &cap, L"", 0)) return NULL;

    while (*p)
    {
        const WCHAR *tok = wcsstr(p, L"$(");
        const WCHAR *end;
        WCHAR val[MAX_PATH + 32];

        if (!tok)
        {
            if (!append_wstr(&out, &len, &cap, p, wcslen(p))) { free(out); return NULL; }
            break;
        }
        if (tok > p)
        {
            if (!append_wstr(&out, &len, &cap, p, (SIZE_T)(tok - p))) { free(out); return NULL; }
        }
        end = wcschr(tok + 2, ')');
        if (!end)
        {
            if (!append_wstr(&out, &len, &cap, tok, wcslen(tok))) { free(out); return NULL; }
            break;
        }
        if (resolve_cbs_variable(arch, tok + 2, (SIZE_T)(end - (tok + 2)), val, ARRAY_SIZE(val)))
        {
            if (!append_wstr(&out, &len, &cap, val, wcslen(val))) { free(out); return NULL; }
        }
        else
        {
            if (!append_wstr(&out, &len, &cap, tok, (SIZE_T)(end - tok + 1))) { free(out); return NULL; }
        }
        p = end + 1;
    }

    if (expand_env && wcschr(out, '%'))
    {
        DWORD need = ExpandEnvironmentStringsW(out, NULL, 0);
        if (need > 0)
        {
            WCHAR *env_out = malloc((need + 1) * sizeof(WCHAR));
            if (env_out)
            {
                DWORD got = ExpandEnvironmentStringsW(out, env_out, need + 1);
                if (got > 0 && got <= need + 1)
                {
                    free(out);
                    out = env_out;
                }
                else
                    free(env_out);
            }
        }
    }

    return out;
}

static WCHAR *find_file_op_source(const WCHAR *sandbox_dir, const struct cbs_file_op *f)
{
    WCHAR *comp_path = NULL, *cand;
    const WCHAR *names[2] = { f->name, f->source_name };
    int i;

    if (f->component_dir && f->component_dir[0])
        comp_path = join_path(sandbox_dir, f->component_dir);

    for (i = 0; i < 2; i++)
    {
        DWORD attrs;
        if (!names[i] || !names[i][0]) continue;
        if (comp_path && (cand = join_path(comp_path, names[i])))
        {
            attrs = GetFileAttributesW(cand);
            if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
            {
                free(comp_path);
                return cand;
            }
            free(cand);
        }
    }
    free(comp_path);

    for (i = 0; i < 2; i++)
    {
        DWORD attrs;
        if (!names[i] || !names[i][0]) continue;
        if ((cand = join_path(sandbox_dir, names[i])))
        {
            attrs = GetFileAttributesW(cand);
            if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
                return cand;
            free(cand);
        }
    }
    return NULL;
}

static const WCHAR *file_basename(const WCHAR *path)
{
    const WCHAR *p, *last = path;
    if (!path) return NULL;
    for (p = path; *p; p++)
    {
        if (*p == '\\' || *p == '/') last = p + 1;
    }
    return last;
}

static UINT64 parse_cbs_uint64(const WCHAR *s)
{
    const WCHAR *p;
    int base = 10;

    if (!s) return 0;
    while (*s == ' ' || *s == '\t') s++;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        return wcstoull(s, NULL, 16);
    for (p = s; *p; p++)
    {
        if ((*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F'))
        {
            base = 16;
            break;
        }
    }
    return wcstoull(s, NULL, base);
}

static WCHAR *parse_cbs_multisz(const WCHAR *arch, const WCHAR *input, DWORD *out_bytes)
{
    WCHAR *expanded = expand_cbs_string(arch, input, FALSE);
    const WCHAR *p;
    WCHAR *out = NULL;
    SIZE_T len = 0, cap = 0;

    *out_bytes = 0;
    if (!expanded || !expanded[0])
    {
        free(expanded);
        return NULL;
    }

    p = expanded;
    while (*p == '"')
    {
        const WCHAR *start = ++p;
        const WCHAR *end = wcschr(start, '"');
        if (!end) { free(out); free(expanded); return NULL; }
        if (!append_wstr(&out, &len, &cap, start, (SIZE_T)(end - start)) ||
            !append_wstr(&out, &len, &cap, L"", 1))
        {
            free(out);
            free(expanded);
            return NULL;
        }
        p = end + 1;
        if (!*p) break;
        if (*p != ',') { free(out); free(expanded); return NULL; }
        p++;
    }
    free(expanded);
    if (!out || !append_wstr(&out, &len, &cap, L"", 1))
    {
        free(out);
        return NULL;
    }
    *out_bytes = (DWORD)(len * sizeof(WCHAR));
    return out;
}

static BYTE *parse_cbs_hex(const WCHAR *input, DWORD *out_bytes)
{
    SIZE_T slen, blen, i;
    BYTE *out;

    *out_bytes = 0;
    if (!input) return NULL;
    slen = wcslen(input);
    if (!slen || (slen & 1)) return NULL;
    blen = slen / 2;
    if (!(out = malloc(blen))) return NULL;
    for (i = 0; i < blen; i++)
    {
        WCHAR hex[3] = { input[i * 2], input[i * 2 + 1], 0 };
        out[i] = (BYTE)wcstoul(hex, NULL, 16);
    }
    *out_bytes = (DWORD)blen;
    return out;
}

static void ensure_dotnet_install_root(BOOL have_x64, BOOL have_x86)
{
    WCHAR win_dir[MAX_PATH], root_path[MAX_PATH + 64];
    HKEY hkey;
    DWORD type = 0, sz = 0;

    if (!GetWindowsDirectoryW(win_dir, ARRAY_SIZE(win_dir))) return;

    if (have_x64)
    {
        REGSAM sam = KEY_ALL_ACCESS;
#ifdef __x86_64__
        sam |= KEY_WOW64_64KEY;
#endif
        if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\.NETFramework",
                             0, NULL, 0, sam, NULL, &hkey, NULL))
        {
            if (RegQueryValueExW(hkey, L"InstallRoot", NULL, &type, NULL, &sz))
            {
                swprintf(root_path, ARRAY_SIZE(root_path), L"%s\\Microsoft.NET\\Framework64\\", win_dir);
                write_reg_str(hkey, L"InstallRoot", root_path);
            }
            if (RegQueryValueExW(hkey, L"Enable64Bit", NULL, &type, NULL, &sz))
                write_reg_dword(hkey, L"Enable64Bit", 1);
            RegCloseKey(hkey);
        }
    }

    if (have_x86)
    {
        REGSAM sam = KEY_ALL_ACCESS;
#ifdef __x86_64__
        sam |= KEY_WOW64_32KEY;
#endif
        if (!RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\.NETFramework",
                             0, NULL, 0, sam, NULL, &hkey, NULL))
        {
            if (RegQueryValueExW(hkey, L"InstallRoot", NULL, &type, NULL, &sz))
            {
                swprintf(root_path, ARRAY_SIZE(root_path), L"%s\\Microsoft.NET\\Framework\\", win_dir);
                write_reg_str(hkey, L"InstallRoot", root_path);
            }
            RegCloseKey(hkey);
        }
    }
}

HRESULT cbs_apply_package_payload(const struct cbs_package_data *data)
{
    struct cbs_file_op *f;
    struct cbs_reg_op *r;
    BOOL installed_dotnet_x64 = FALSE, installed_dotnet_x86 = FALSE;

    if (!data) return S_OK;

    if (data->sandbox_dir)
    {
        WCHAR win_dir[MAX_PATH];
        WCHAR *last_dir = NULL;
        BOOL have_win_dir = GetWindowsDirectoryW(win_dir, ARRAY_SIZE(win_dir)) != 0;

        LIST_FOR_EACH_ENTRY(f, &data->file_ops, struct cbs_file_op, entry)
        {
            const WCHAR *dest_fname;
            WCHAR *src, *expanded_dest, *dst;
            struct cbs_link_op *lop;

            if (!f->dest_path || (!f->name && !f->source_name)) continue;
            if (f->source_name)
            {
                WCHAR *check = wcsdup(f->source_name);
                BOOL ok = check && is_safe_relative_cab_entry(check);
                free(check);
                if (!ok) { free(last_dir); return CBS_E_INVALID_PACKAGE; }
            }
            if (f->name)
            {
                WCHAR *check = wcsdup(f->name);
                BOOL ok = check && is_safe_relative_cab_entry(check);
                free(check);
                if (!ok) { free(last_dir); return CBS_E_INVALID_PACKAGE; }
            }

            if (!(src = find_file_op_source(data->sandbox_dir, f))) continue;
            if (!(expanded_dest = expand_cbs_string(f->arch, f->dest_path, TRUE)))
            {
                free(src);
                continue;
            }
            dest_fname = file_basename(f->name ? f->name : f->source_name);
            dst = dest_fname ? join_path(expanded_dest, dest_fname) : NULL;
            free(expanded_dest);
            if (dst)
            {
                if (ensure_parent_dirs(dst, &last_dir))
                {
                    CopyFileW(src, dst, FALSE);
                    if (wcsstr(dst, L"\\Microsoft.NET\\Framework64\\"))
                        installed_dotnet_x64 = TRUE;
                    else if (wcsstr(dst, L"\\Microsoft.NET\\Framework\\"))
                        installed_dotnet_x86 = TRUE;
                }
                free(dst);
            }

            LIST_FOR_EACH_ENTRY(lop, &f->links, struct cbs_link_op, entry)
            {
                WCHAR *link_dst = expand_cbs_string(f->arch, lop->destination, TRUE);
                if (link_dst)
                {
                    if (ensure_parent_dirs(link_dst, &last_dir))
                        CopyFileW(src, link_dst, FALSE);
                    free(link_dst);
                }
            }

            if (f->has_gac && have_win_dir && dest_fname && f->gac_clrarch &&
                f->gac_managedver && f->asm_name && f->asm_pubkey)
            {
                const WCHAR *gac_arch = NULL;
                const WCHAR *culture = (!f->asm_lang || !f->asm_lang[0] || !wcsicmp(f->asm_lang, L"neutral"))
                                           ? L"" : f->asm_lang;
                const WCHAR *ver_prefix = (f->gac_clrversion && f->gac_clrversion[0] == '4') ? L"v4.0_" : L"";
                if (!wcsicmp(f->gac_clrarch, L"amd64")) gac_arch = L"GAC_64";
                else if (!wcsicmp(f->gac_clrarch, L"x86")) gac_arch = L"GAC_32";
                else if (!wcsicmp(f->gac_clrarch, L"msil")) gac_arch = L"GAC_MSIL";
                if (gac_arch)
                {
                    SIZE_T need = wcslen(win_dir) + wcslen(gac_arch) + wcslen(f->asm_name) +
                                  wcslen(ver_prefix) + wcslen(f->gac_managedver) +
                                  wcslen(culture) + wcslen(f->asm_pubkey) + wcslen(dest_fname) + 48;
                    WCHAR *gac_dst = malloc(need * sizeof(WCHAR));
                    if (gac_dst)
                    {
                        swprintf(gac_dst, need,
                                 L"%s\\Microsoft.NET\\assembly\\%s\\%s\\%s%s_%s_%s\\%s",
                                 win_dir, gac_arch, f->asm_name, ver_prefix,
                                 f->gac_managedver, culture, f->asm_pubkey, dest_fname);
                        if (ensure_parent_dirs(gac_dst, &last_dir))
                            CopyFileW(src, gac_dst, FALSE);
                        free(gac_dst);
                    }
                }
            }

            free(src);
        }
        free(last_dir);
    }

    if (installed_dotnet_x64 || installed_dotnet_x86)
        ensure_dotnet_install_root(installed_dotnet_x64, installed_dotnet_x86);

    LIST_FOR_EACH_ENTRY(r, &data->reg_ops, struct cbs_reg_op, entry)
    {
        WCHAR *exp_key = expand_cbs_string(r->arch, r->key_name, FALSE);
        WCHAR *exp_vname = r->value_name ? expand_cbs_string(r->arch, r->value_name, FALSE) : NULL;
        const WCHAR *key_str = exp_key ? exp_key : r->key_name;
        const WCHAR *vname = exp_vname ? exp_vname : r->value_name;
        const WCHAR *sub = NULL;
        HKEY root = parse_root_hkey(key_str, &sub), hkey;
        REGSAM sam = KEY_ALL_ACCESS;
        if (!root || !sub) { free(exp_key); free(exp_vname); continue; }
#ifdef __x86_64__
        if (arch_is_wow64(r->arch)) sam |= KEY_WOW64_32KEY;
#endif
        if (!RegCreateKeyExW(root, sub, 0, NULL, 0, sam, NULL, &hkey, NULL))
        {
            if (!r->value_type)
            {
                /* empty key creation only */
            }
            else if (!wcsicmp(r->value_type, L"REG_SZ"))
            {
                WCHAR *val = expand_cbs_string(r->arch, r->value_data, FALSE);
                write_reg_str(hkey, vname, val ? val : r->value_data);
                free(val);
            }
            else if (!wcsicmp(r->value_type, L"REG_EXPAND_SZ"))
            {
                WCHAR *val = expand_cbs_string(r->arch, r->value_data, FALSE);
                const WCHAR *s = val ? val : r->value_data;
                RegSetValueExW(hkey, vname, 0, REG_EXPAND_SZ, (const BYTE *)s,
                               (DWORD)((wcslen(s) + 1) * sizeof(WCHAR)));
                free(val);
            }
            else if (!wcsicmp(r->value_type, L"REG_DWORD"))
            {
                write_reg_dword(hkey, vname, (DWORD)parse_cbs_uint64(r->value_data));
            }
            else if (!wcsicmp(r->value_type, L"REG_QWORD"))
            {
                UINT64 qv = parse_cbs_uint64(r->value_data);
                RegSetValueExW(hkey, vname, 0, REG_QWORD, (const BYTE *)&qv, sizeof(qv));
            }
            else if (!wcsicmp(r->value_type, L"REG_MULTI_SZ"))
            {
                DWORD bytes = 0;
                WCHAR *msz = parse_cbs_multisz(r->arch, r->value_data, &bytes);
                if (msz)
                {
                    RegSetValueExW(hkey, vname, 0, REG_MULTI_SZ, (const BYTE *)msz, bytes);
                    free(msz);
                }
            }
            else if (!wcsicmp(r->value_type, L"REG_BINARY"))
            {
                DWORD bytes = 0;
                BYTE *bin = parse_cbs_hex(r->value_data, &bytes);
                if (bin)
                {
                    RegSetValueExW(hkey, vname, 0, REG_BINARY, bin, bytes);
                    free(bin);
                }
            }
            RegCloseKey(hkey);
        }
        free(exp_key);
        free(exp_vname);
    }

    return S_OK;
}
