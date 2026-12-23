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

#ifndef __MSIXINSTALLER_ZIP_H
#define __MSIXINSTALLER_ZIP_H

#include <stdint.h>
#include <windows.h>

struct zip_entry
{
    char     *name;              /* Raw UTF-8 entry name from central directory */
    uint16_t  method;            /* 0 = Store, 8 = Deflate */
    uint16_t  flags;
    uint32_t  crc32;
    uint64_t  compressed_size;
    uint64_t  uncompressed_size;
    uint64_t  local_header_offset;
    BOOL      is_dir;
};

struct zip_reader
{
    HANDLE            file;
    BOOL              owns_handle;
    uint64_t          base_offset;
    uint64_t          archive_size;
    struct zip_entry *entries;
    size_t            entry_count;
};

HRESULT zip_open_file(const WCHAR *path, struct zip_reader *zr);
HRESULT zip_open_subrange(HANDLE file, uint64_t base_offset, uint64_t size, struct zip_reader *zr);
void    zip_close(struct zip_reader *zr);

const struct zip_entry *zip_find_entry(const struct zip_reader *zr, const char *name);
HRESULT zip_get_data_offset(const struct zip_reader *zr, const struct zip_entry *entry, uint64_t *offset_out);
HRESULT zip_read_entry_alloc(const struct zip_reader *zr, const struct zip_entry *entry,
                             size_t max_bytes, BYTE **data_out, size_t *size_out);
HRESULT zip_extract_entry_to_file(const struct zip_reader *zr, const struct zip_entry *entry,
                                  const WCHAR *dest_path);

/* Decode OPC percent-encoded entry name into a safe Windows relative path (rejects traversal). */
BOOL zip_entry_to_safe_relpath(const char *raw_name, WCHAR **rel_out);

#endif /* __MSIXINSTALLER_ZIP_H */
