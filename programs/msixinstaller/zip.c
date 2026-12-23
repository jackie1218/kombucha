/*
 * ZIP / ZIP64 archive reader for msixinstaller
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
#include <zlib.h>

#include "zip.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msixinstaller);

#define ZIP_SIG_LOCAL_HEADER  0x04034b50u
#define ZIP_SIG_CENTRAL_DIR   0x02014b50u
#define ZIP_SIG_EOCD          0x06054b50u
#define ZIP_SIG_EOCD64        0x06064b50u
#define ZIP_SIG_EOCD64_LOC    0x07064b50u

#define ZIP_METHOD_STORE      0
#define ZIP_METHOD_DEFLATE    8

#define ZIP_IO_CHUNK_SIZE     65536

static inline uint16_t read_le16(const BYTE *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t read_le32(const BYTE *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline uint64_t read_le64(const BYTE *p)
{
    return (uint64_t)read_le32(p) | ((uint64_t)read_le32(p + 4) << 32);
}

static BOOL read_exact_at(HANDLE file, uint64_t offset, void *buf, size_t size)
{
    LARGE_INTEGER li;
    BYTE *dst = buf;
    size_t remaining = size;

    li.QuadPart = (LONGLONG)offset;
    if (!SetFilePointerEx(file, li, NULL, FILE_BEGIN))
        return FALSE;

    while (remaining > 0)
    {
        DWORD to_read = remaining > 0x1000000 ? 0x1000000 : (DWORD)remaining;
        DWORD got = 0;
        if (!ReadFile(file, dst, to_read, &got, NULL) || got == 0)
            return FALSE;
        dst += got;
        remaining -= got;
    }
    return TRUE;
}

static HRESULT parse_central_directory(struct zip_reader *zr)
{
    uint64_t tail_size, tail_offset;
    BYTE *tail = NULL;
    int64_t eocd_pos = -1;
    uint64_t eocd_abs_offset;
    uint64_t cd_offset, cd_size, total_entries;
    BYTE *cd_buf = NULL;
    size_t pos, idx;

    if (zr->archive_size < 22)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    tail_size = zr->archive_size < (65535 + 22) ? zr->archive_size : (65535 + 22);
    tail_offset = zr->archive_size - tail_size;

    tail = malloc((size_t)tail_size);
    if (!tail) return E_OUTOFMEMORY;

    if (!read_exact_at(zr->file, zr->base_offset + tail_offset, tail, (size_t)tail_size))
    {
        free(tail);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    for (int64_t i = (int64_t)tail_size - 22; i >= 0; i--)
    {
        if (read_le32(tail + i) == ZIP_SIG_EOCD)
        {
            uint16_t comment_len = read_le16(tail + i + 20);
            if ((uint64_t)(i + 22 + comment_len) == tail_size)
            {
                eocd_pos = i;
                break;
            }
        }
    }

    if (eocd_pos < 0)
    {
        free(tail);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    eocd_abs_offset = tail_offset + (uint64_t)eocd_pos;
    total_entries = read_le16(tail + eocd_pos + 10);
    cd_size       = read_le32(tail + eocd_pos + 12);
    cd_offset     = read_le32(tail + eocd_pos + 16);

    /* Check for ZIP64 EOCD Locator immediately before EOCD */
    if (eocd_abs_offset >= 20)
    {
        BYTE loc[20];
        if (read_exact_at(zr->file, zr->base_offset + eocd_abs_offset - 20, loc, sizeof(loc)) &&
            read_le32(loc) == ZIP_SIG_EOCD64_LOC)
        {
            uint64_t eocd64_off = read_le64(loc + 8);
            BYTE eocd64[56];
            if (eocd64_off + 56 <= zr->archive_size &&
                read_exact_at(zr->file, zr->base_offset + eocd64_off, eocd64, sizeof(eocd64)) &&
                read_le32(eocd64) == ZIP_SIG_EOCD64)
            {
                total_entries = read_le64(eocd64 + 32);
                cd_size       = read_le64(eocd64 + 40);
                cd_offset     = read_le64(eocd64 + 48);
            }
        }
    }

    free(tail);

    if (cd_offset > zr->archive_size || cd_size > zr->archive_size - cd_offset ||
        cd_size > 128 * 1024 * 1024 || total_entries > 1000000)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    if (total_entries == 0)
        return S_OK;

    cd_buf = malloc((size_t)cd_size);
    if (!cd_buf) return E_OUTOFMEMORY;

    if (!read_exact_at(zr->file, zr->base_offset + cd_offset, cd_buf, (size_t)cd_size))
    {
        free(cd_buf);
        return HRESULT_FROM_WIN32(GetLastError());
    }

    zr->entries = calloc((size_t)total_entries, sizeof(*zr->entries));
    if (!zr->entries)
    {
        free(cd_buf);
        return E_OUTOFMEMORY;
    }

    pos = 0;
    idx = 0;
    while (idx < (size_t)total_entries && pos + 46 <= (size_t)cd_size)
    {
        const BYTE *hdr = cd_buf + pos;
        uint16_t name_len, extra_len, comment_len;
        struct zip_entry *ent = &zr->entries[idx];

        if (read_le32(hdr) != ZIP_SIG_CENTRAL_DIR)
            break;

        ent->flags               = read_le16(hdr + 8);
        ent->method              = read_le16(hdr + 10);
        ent->crc32               = read_le32(hdr + 16);
        ent->compressed_size     = read_le32(hdr + 20);
        ent->uncompressed_size   = read_le32(hdr + 24);
        name_len                 = read_le16(hdr + 28);
        extra_len                = read_le16(hdr + 30);
        comment_len              = read_le16(hdr + 32);
        ent->local_header_offset = read_le32(hdr + 42);

        if (pos + 46 + name_len + extra_len + comment_len > (size_t)cd_size)
        {
            free(cd_buf);
            return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
        }

        ent->name = malloc(name_len + 1);
        if (!ent->name)
        {
            free(cd_buf);
            return E_OUTOFMEMORY;
        }
        memcpy(ent->name, hdr + 46, name_len);
        ent->name[name_len] = '\0';
        ent->is_dir = (name_len > 0 && (ent->name[name_len - 1] == '/' || ent->name[name_len - 1] == '\\'));

        /* Parse ZIP64 extra field (header ID 0x0001) if needed */
        if (extra_len >= 4)
        {
            const BYTE *ex = hdr + 46 + name_len;
            size_t epos = 0;
            while (epos + 4 <= extra_len)
            {
                uint16_t id = read_le16(ex + epos);
                uint16_t sz = read_le16(ex + epos + 2);
                epos += 4;
                if (epos + sz > extra_len) break;
                if (id == 0x0001)
                {
                    const BYTE *z64 = ex + epos;
                    size_t zoff = 0;
                    if (ent->uncompressed_size == 0xFFFFFFFFu && zoff + 8 <= sz)
                    {
                        ent->uncompressed_size = read_le64(z64 + zoff);
                        zoff += 8;
                    }
                    if (ent->compressed_size == 0xFFFFFFFFu && zoff + 8 <= sz)
                    {
                        ent->compressed_size = read_le64(z64 + zoff);
                        zoff += 8;
                    }
                    if (ent->local_header_offset == 0xFFFFFFFFu && zoff + 8 <= sz)
                    {
                        ent->local_header_offset = read_le64(z64 + zoff);
                        zoff += 8;
                    }
                    break;
                }
                epos += sz;
            }
        }

        pos += 46 + name_len + extra_len + comment_len;
        idx++;
        zr->entry_count = idx;
    }

    free(cd_buf);
    return S_OK;
}

HRESULT zip_open_subrange(HANDLE file, uint64_t base_offset, uint64_t size, struct zip_reader *zr)
{
    HRESULT hr;

    memset(zr, 0, sizeof(*zr));
    zr->file = file;
    zr->owns_handle = FALSE;
    zr->base_offset = base_offset;
    zr->archive_size = size;

    hr = parse_central_directory(zr);
    if (FAILED(hr))
        zip_close(zr);
    return hr;
}

HRESULT zip_open_file(const WCHAR *path, struct zip_reader *zr)
{
    HANDLE file;
    LARGE_INTEGER fsize;
    HRESULT hr;

    memset(zr, 0, sizeof(*zr));
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    if (!GetFileSizeEx(file, &fsize) || fsize.QuadPart < 22)
    {
        CloseHandle(file);
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
    }

    zr->file = file;
    zr->owns_handle = TRUE;
    zr->base_offset = 0;
    zr->archive_size = (uint64_t)fsize.QuadPart;

    hr = parse_central_directory(zr);
    if (FAILED(hr))
        zip_close(zr);
    return hr;
}

void zip_close(struct zip_reader *zr)
{
    size_t i;

    if (!zr) return;
    if (zr->entries)
    {
        for (i = 0; i < zr->entry_count; i++)
            free(zr->entries[i].name);
        free(zr->entries);
    }
    if (zr->owns_handle && zr->file && zr->file != INVALID_HANDLE_VALUE)
        CloseHandle(zr->file);
    memset(zr, 0, sizeof(*zr));
}

static BOOL entry_name_eq_ci(const char *a, const char *b)
{
    while (*a && *b)
    {
        char ca = (*a == '\\') ? '/' : *a;
        char cb = (*b == '\\') ? '/' : *b;
        if (ca >= 'A' && ca <= 'Z') ca += 'a' - 'A';
        if (cb >= 'A' && cb <= 'Z') cb += 'a' - 'A';
        if (ca != cb) return FALSE;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

const struct zip_entry *zip_find_entry(const struct zip_reader *zr, const char *name)
{
    size_t i;

    if (!zr || !name) return NULL;
    for (i = 0; i < zr->entry_count; i++)
    {
        if (entry_name_eq_ci(zr->entries[i].name, name))
            return &zr->entries[i];
    }
    return NULL;
}

HRESULT zip_get_data_offset(const struct zip_reader *zr, const struct zip_entry *entry, uint64_t *offset_out)
{
    BYTE lfh[30];
    uint16_t name_len, extra_len;
    uint64_t data_rel;

    if (!zr || !entry || !offset_out) return E_INVALIDARG;
    if (entry->local_header_offset + 30 > zr->archive_size)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    if (!read_exact_at(zr->file, zr->base_offset + entry->local_header_offset, lfh, sizeof(lfh)))
        return HRESULT_FROM_WIN32(GetLastError());

    if (read_le32(lfh) != ZIP_SIG_LOCAL_HEADER)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    name_len  = read_le16(lfh + 26);
    extra_len = read_le16(lfh + 28);
    data_rel  = entry->local_header_offset + 30 + name_len + extra_len;
    if (data_rel > zr->archive_size || entry->compressed_size > zr->archive_size - data_rel)
        return HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);

    *offset_out = zr->base_offset + data_rel;
    return S_OK;
}

typedef HRESULT (*zip_sink_fn)(void *ctx, const BYTE *data, size_t len);

static voidpf zip_zalloc(voidpf opaque, uInt items, uInt size)
{
    return calloc(items, size);
}

static void zip_zfree(voidpf opaque, voidpf address)
{
    free(address);
}

static HRESULT zip_stream_entry(const struct zip_reader *zr, const struct zip_entry *entry,
                                zip_sink_fn sink, void *sink_ctx)
{
    uint64_t data_offset = 0;
    HRESULT hr;
    uint32_t running_crc;
    uint64_t remaining_in;
    BYTE *in_buf = NULL, *out_buf = NULL;
    LARGE_INTEGER li;

    hr = zip_get_data_offset(zr, entry, &data_offset);
    if (FAILED(hr)) return hr;

    if (entry->method != ZIP_METHOD_STORE && entry->method != ZIP_METHOD_DEFLATE)
    {
        WINE_ERR("Unsupported ZIP compression method %u for %s\n", entry->method, debugstr_a(entry->name));
        return HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
    }

    li.QuadPart = (LONGLONG)data_offset;
    if (!SetFilePointerEx(zr->file, li, NULL, FILE_BEGIN))
        return HRESULT_FROM_WIN32(GetLastError());

    in_buf = malloc(ZIP_IO_CHUNK_SIZE);
    if (!in_buf) return E_OUTOFMEMORY;

    running_crc = crc32(0, Z_NULL, 0);
    remaining_in = entry->compressed_size;

    if (entry->method == ZIP_METHOD_STORE)
    {
        while (remaining_in > 0)
        {
            DWORD to_read = remaining_in > ZIP_IO_CHUNK_SIZE ? ZIP_IO_CHUNK_SIZE : (DWORD)remaining_in;
            DWORD got = 0;
            if (!ReadFile(zr->file, in_buf, to_read, &got, NULL) || got == 0)
            {
                hr = HRESULT_FROM_WIN32(GetLastError());
                if (SUCCEEDED(hr)) hr = HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
                goto done;
            }
            running_crc = crc32(running_crc, in_buf, got);
            hr = sink(sink_ctx, in_buf, got);
            if (FAILED(hr)) goto done;
            remaining_in -= got;
        }
        hr = S_OK;
    }
    else
    {
        z_stream zs;
        int zret = Z_OK;

        out_buf = malloc(ZIP_IO_CHUNK_SIZE);
        if (!out_buf) { hr = E_OUTOFMEMORY; goto done; }

        memset(&zs, 0, sizeof(zs));
        zs.zalloc = zip_zalloc;
        zs.zfree = zip_zfree;
        if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
        {
            hr = E_FAIL;
            goto done;
        }

        while (zret != Z_STREAM_END)
        {
            if (zs.avail_in == 0)
            {
                DWORD to_read, got = 0;
                if (remaining_in == 0)
                {
                    /* Feed empty input once more if stream hasn't ended yet */
                    zret = inflate(&zs, Z_FINISH);
                    if (zret != Z_STREAM_END && zret != Z_OK && zret != Z_BUF_ERROR)
                    {
                        inflateEnd(&zs);
                        hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
                        goto done;
                    }
                    if (zs.avail_out < ZIP_IO_CHUNK_SIZE)
                    {
                        size_t produced = ZIP_IO_CHUNK_SIZE - zs.avail_out;
                        running_crc = crc32(running_crc, out_buf, (uInt)produced);
                        hr = sink(sink_ctx, out_buf, produced);
                        if (FAILED(hr)) { inflateEnd(&zs); goto done; }
                    }
                    if (zret != Z_STREAM_END)
                    {
                        inflateEnd(&zs);
                        hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
                        goto done;
                    }
                    break;
                }
                to_read = remaining_in > ZIP_IO_CHUNK_SIZE ? ZIP_IO_CHUNK_SIZE : (DWORD)remaining_in;
                if (!ReadFile(zr->file, in_buf, to_read, &got, NULL) || got == 0)
                {
                    inflateEnd(&zs);
                    hr = HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
                    goto done;
                }
                remaining_in -= got;
                zs.next_in = in_buf;
                zs.avail_in = got;
            }

            zs.next_out = out_buf;
            zs.avail_out = ZIP_IO_CHUNK_SIZE;
            zret = inflate(&zs, Z_NO_FLUSH);
            if (zret != Z_OK && zret != Z_STREAM_END)
            {
                inflateEnd(&zs);
                hr = HRESULT_FROM_WIN32(ERROR_BAD_FORMAT);
                goto done;
            }

            if (zs.avail_out < ZIP_IO_CHUNK_SIZE)
            {
                size_t produced = ZIP_IO_CHUNK_SIZE - zs.avail_out;
                running_crc = crc32(running_crc, out_buf, (uInt)produced);
                hr = sink(sink_ctx, out_buf, produced);
                if (FAILED(hr))
                {
                    inflateEnd(&zs);
                    goto done;
                }
            }
        }

        inflateEnd(&zs);
        hr = S_OK;
    }

    if (SUCCEEDED(hr) && entry->crc32 != 0 && running_crc != entry->crc32)
    {
        WINE_ERR("CRC mismatch for %s (got %08x, expected %08x)\n",
                 debugstr_a(entry->name), running_crc, entry->crc32);
        hr = HRESULT_FROM_WIN32(ERROR_CRC);
    }

done:
    free(out_buf);
    free(in_buf);
    return hr;
}

struct mem_sink_ctx
{
    BYTE  *buf;
    size_t len;
    size_t cap;
    size_t max_bytes;
};

static HRESULT mem_sink_write(void *vctx, const BYTE *data, size_t len)
{
    struct mem_sink_ctx *ctx = vctx;

    if (ctx->len + len > ctx->max_bytes)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);

    if (ctx->len + len > ctx->cap)
    {
        size_t new_cap = ctx->cap ? ctx->cap * 2 : 4096;
        BYTE *nbuf;
        while (new_cap < ctx->len + len) new_cap *= 2;
        if (new_cap > ctx->max_bytes + 1) new_cap = ctx->max_bytes + 1;
        nbuf = realloc(ctx->buf, new_cap);
        if (!nbuf) return E_OUTOFMEMORY;
        ctx->buf = nbuf;
        ctx->cap = new_cap;
    }

    memcpy(ctx->buf + ctx->len, data, len);
    ctx->len += len;
    return S_OK;
}

HRESULT zip_read_entry_alloc(const struct zip_reader *zr, const struct zip_entry *entry,
                             size_t max_bytes, BYTE **data_out, size_t *size_out)
{
    struct mem_sink_ctx ctx;
    HRESULT hr;

    *data_out = NULL;
    if (size_out) *size_out = 0;

    if (!zr || !entry) return E_INVALIDARG;
    if (entry->uncompressed_size > max_bytes)
        return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);

    memset(&ctx, 0, sizeof(ctx));
    ctx.max_bytes = max_bytes;
    ctx.cap = (size_t)entry->uncompressed_size + 2;
    ctx.buf = malloc(ctx.cap);
    if (!ctx.buf) return E_OUTOFMEMORY;

    hr = zip_stream_entry(zr, entry, mem_sink_write, &ctx);
    if (FAILED(hr))
    {
        free(ctx.buf);
        return hr;
    }

    ctx.buf[ctx.len] = 0;
    *data_out = ctx.buf;
    if (size_out) *size_out = ctx.len;
    return S_OK;
}

static HRESULT file_sink_write(void *vctx, const BYTE *data, size_t len)
{
    HANDLE h = (HANDLE)vctx;
    size_t off = 0;

    while (off < len)
    {
        DWORD to_write = (len - off) > 0x1000000 ? 0x1000000 : (DWORD)(len - off);
        DWORD written = 0;
        if (!WriteFile(h, data + off, to_write, &written, NULL) || written == 0)
            return HRESULT_FROM_WIN32(GetLastError());
        off += written;
    }
    return S_OK;
}

HRESULT zip_extract_entry_to_file(const struct zip_reader *zr, const struct zip_entry *entry,
                                  const WCHAR *dest_path)
{
    HANDLE out;
    HRESULT hr;

    out = CreateFileW(dest_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32(GetLastError());

    hr = zip_stream_entry(zr, entry, file_sink_write, (void *)out);
    CloseHandle(out);
    if (FAILED(hr))
        DeleteFileW(dest_path);
    return hr;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

BOOL zip_entry_to_safe_relpath(const char *raw_name, WCHAR **rel_out)
{
    size_t raw_len, i, dec_len = 0;
    char *dec;
    int wlen;
    WCHAR *wide, *p;

    *rel_out = NULL;
    if (!raw_name || !raw_name[0]) return FALSE;
    raw_len = strlen(raw_name);
    dec = malloc(raw_len + 1);
    if (!dec) return FALSE;

    /* OPC percent-decode (%XX) */
    for (i = 0; i < raw_len; )
    {
        if (raw_name[i] == '%' && i + 2 < raw_len)
        {
            int hi = hex_val(raw_name[i + 1]);
            int lo = hex_val(raw_name[i + 2]);
            if (hi >= 0 && lo >= 0)
            {
                char ch = (char)((hi << 4) | lo);
                if (ch == '\0') { free(dec); return FALSE; }
                dec[dec_len++] = ch;
                i += 3;
                continue;
            }
        }
        dec[dec_len++] = raw_name[i++];
    }
    dec[dec_len] = '\0';

    /* Reject absolute paths or drive prefixes */
    if (dec[0] == '/' || dec[0] == '\\' || (dec_len >= 2 && dec[1] == ':'))
    {
        free(dec);
        return FALSE;
    }

    wlen = MultiByteToWideChar(CP_UTF8, 0, dec, (int)dec_len, NULL, 0);
    if (wlen <= 0)
    {
        free(dec);
        return FALSE;
    }

    wide = malloc(((size_t)wlen + 1) * sizeof(WCHAR));
    if (!wide)
    {
        free(dec);
        return FALSE;
    }
    MultiByteToWideChar(CP_UTF8, 0, dec, (int)dec_len, wide, wlen);
    wide[wlen] = 0;
    free(dec);

    /* Normalize slashes and validate every path segment */
    for (p = wide; *p; p++)
        if (*p == '/') *p = '\\';

    p = wide;
    while (*p)
    {
        WCHAR *sep = wcschr(p, '\\');
        size_t seg_len = sep ? (size_t)(sep - p) : wcslen(p);

        if (seg_len == 0)
        {
            /* Trailing slash for directory is ok if at end; double slash is rejected */
            if (sep && sep[1] != 0) { free(wide); return FALSE; }
            break;
        }
        if ((seg_len == 1 && p[0] == '.') || (seg_len == 2 && p[0] == '.' && p[1] == '.'))
        {
            free(wide);
            return FALSE;
        }
        if (wcschr(p, ':') && (!sep || wcschr(p, ':') < sep))
        {
            free(wide);
            return FALSE;
        }
        if (!sep) break;
        p = sep + 1;
    }

    /* Strip trailing backslash */
    while (wlen > 0 && wide[wlen - 1] == '\\')
        wide[--wlen] = 0;

    if (!wide[0])
    {
        free(wide);
        return FALSE;
    }

    *rel_out = wide;
    return TRUE;
}
