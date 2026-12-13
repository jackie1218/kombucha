/*
 * Application Compatibility Shim Database (SDB) core APIs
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

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <wctype.h>
#include "apphelp_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(apphelp);

/* Standard Windows SDB GUIDs (publicly documented standard database IDs) */
static const GUID GUID_SYSMAIN_SDB =
    { 0x11111111, 0x1111, 0x1111, { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11 } };
static const GUID GUID_APPHELP_SDB =
    { 0x22222222, 0x2222, 0x2222, { 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22 } };
static const GUID GUID_DRVMAIN_SDB =
    { 0xf9ab2228, 0x3312, 0x4a73, { 0xb6, 0xf9, 0x93, 0x6d, 0x70, 0xe1, 0x12, 0xef } };
static const GUID GUID_MSIMAIN_SDB =
    { 0xd8ff6d16, 0x6a3a, 0x468a, { 0x8b, 0x44, 0x01, 0x71, 0x4d, 0xdc, 0x49, 0xea } };
static const GUID GUID_TEST_SDB =
    { 0x33333333, 0x3333, 0x3333, { 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33 } };

static const WCHAR custom_sdb_reg_key[] =
    L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Custom";
static const WCHAR installed_sdb_reg_key[] =
    L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\InstalledSDB";

struct sdb_db *sdb_validate_pdb(PDB pdb)
{
    struct sdb_db *db = (struct sdb_db *)pdb;
    if (!db || db->magic != SDB_DB_MAGIC)
        return NULL;
    return db;
}

struct sdb_ctx *sdb_validate_hsdb(HSDB hsdb)
{
    struct sdb_ctx *ctx = (struct sdb_ctx *)hsdb;
    if (!ctx || ctx->magic != SDB_CTX_MAGIC)
        return NULL;
    return ctx;
}

BOOL sdb_ensure_capacity(struct sdb_db *db, DWORD extra)
{
    DWORD needed, new_cap;
    BYTE *new_buf;

    if (!db)
        return FALSE;
    if (db->size > 0x7FFFFFFF - extra)
        return FALSE;
    needed = db->size + extra;
    if (needed <= db->capacity)
        return TRUE;

    new_cap = db->capacity ? db->capacity : 4096;
    while (new_cap < needed)
    {
        if (new_cap > 0x3FFFFFFF)
        {
            new_cap = needed;
            break;
        }
        new_cap *= 2;
    }

    if (db->data)
        new_buf = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, db->data, new_cap);
    else
        new_buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, new_cap);
    if (!new_buf)
        return FALSE;

    db->data = new_buf;
    db->capacity = new_cap;
    return TRUE;
}

DWORD sdb_get_tag_header_size(TAG tag)
{
    switch (GETTAGTYPE(tag))
    {
    case TAG_TYPE_NULL:
    case TAG_TYPE_BYTE:
    case TAG_TYPE_WORD:
    case TAG_TYPE_DWORD:
    case TAG_TYPE_QWORD:
    case TAG_TYPE_STRINGREF:
        return sizeof(TAG);
    case TAG_TYPE_LIST:
    case TAG_TYPE_STRING:
    case TAG_TYPE_BINARY:
        return sizeof(TAG) + sizeof(DWORD);
    default:
        return 0;
    }
}

DWORD sdb_get_tag_total_size(struct sdb_db *db, TAGID ti)
{
    TAG tag;
    DWORD data_size;

    if (!db || ti < SDB_HEADER_SIZE || ti + sizeof(TAG) > db->size)
        return 0;

    memcpy(&tag, db->data + ti, sizeof(TAG));
    switch (GETTAGTYPE(tag))
    {
    case TAG_TYPE_NULL:
        return sizeof(TAG);
    case TAG_TYPE_BYTE:
        return sizeof(TAG) + 1;
    case TAG_TYPE_WORD:
        return sizeof(TAG) + 2;
    case TAG_TYPE_DWORD:
    case TAG_TYPE_STRINGREF:
        return sizeof(TAG) + 4;
    case TAG_TYPE_QWORD:
        return sizeof(TAG) + 8;
    case TAG_TYPE_LIST:
    case TAG_TYPE_STRING:
    case TAG_TYPE_BINARY:
        if (ti + sizeof(TAG) + sizeof(DWORD) > db->size)
            return 0;
        memcpy(&data_size, db->data + ti + sizeof(TAG), sizeof(DWORD));
        if (data_size > db->size - (ti + sizeof(TAG) + sizeof(DWORD)))
            return 0;
        return sizeof(TAG) + sizeof(DWORD) + data_size;
    default:
        return 0;
    }
}

static LPCWSTR strip_nt_prefix(LPCWSTR path, PATH_TYPE type)
{
    if (!path)
        return NULL;
    if (type == NT_PATH && !wcsncmp(path, L"\\??\\", 4))
        return path + 4;
    if (type == NT_PATH && !wcsncmp(path, L"\\SystemRoot\\", 12))
        return path;
    return path;
}

static void sdb_locate_stringtable(struct sdb_db *db)
{
    TAGID ti;

    if (!db)
        return;
    db->ti_stringtable = TAGID_NULL;
    ti = SdbFindFirstTag((PDB)db, TAGID_ROOT, TAG_STRINGTABLE);
    if (ti != TAGID_NULL)
        db->ti_stringtable = ti;
}

static void sdb_free_db_struct(struct sdb_db *db)
{
    DWORD i;

    if (!db)
        return;
    if (db->file_handle && db->file_handle != INVALID_HANDLE_VALUE)
        CloseHandle(db->file_handle);
    if (db->strings)
    {
        for (i = 0; i < db->string_count; i++)
            HeapFree(GetProcessHeap(), 0, db->strings[i].str);
        HeapFree(GetProcessHeap(), 0, db->strings);
    }
    HeapFree(GetProcessHeap(), 0, db->indexes);
    HeapFree(GetProcessHeap(), 0, db->data);
    db->magic = 0;
    HeapFree(GetProcessHeap(), 0, db);
}

static struct sdb_db *sdb_create_memory_db(BOOL write_mode)
{
    struct sdb_db *db;
    SDB_HEADER hdr;

    db = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*db));
    if (!db)
        return NULL;

    db->magic = SDB_DB_MAGIC;
    db->write_mode = write_mode;
    db->major = 2;
    db->minor = 1;
    db->file_handle = INVALID_HANDLE_VALUE;

    if (!sdb_ensure_capacity(db, SDB_HEADER_SIZE))
    {
        HeapFree(GetProcessHeap(), 0, db);
        return NULL;
    }

    hdr.major = db->major;
    hdr.minor = db->minor;
    hdr.magic = SDB_MAGIC;
    memcpy(db->data, &hdr, sizeof(hdr));
    db->size = SDB_HEADER_SIZE;
    return db;
}

PDB WINAPI SdbOpenDatabase(LPCWSTR path, PATH_TYPE type)
{
    LPCWSTR dos_path;
    HANDLE hfile;
    LARGE_INTEGER file_size;
    struct sdb_db *db;
    SDB_HEADER hdr;
    DWORD bytes_read = 0;

    TRACE("(%s, %d)\n", debugstr_w(path), type);

    if (!path || !*path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    dos_path = strip_nt_prefix(path, type);
    hfile = CreateFileW(dos_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return NULL;

    if (!GetFileSizeEx(hfile, &file_size) || file_size.QuadPart < SDB_HEADER_SIZE ||
        file_size.QuadPart > 64 * 1024 * 1024)
    {
        CloseHandle(hfile);
        SetLastError(ERROR_BAD_FORMAT);
        return NULL;
    }

    db = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*db));
    if (!db)
    {
        CloseHandle(hfile);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    db->magic = SDB_DB_MAGIC;
    db->write_mode = FALSE;
    db->file_handle = INVALID_HANDLE_VALUE;
    db->size = (DWORD)file_size.QuadPart;
    db->capacity = db->size;
    db->data = HeapAlloc(GetProcessHeap(), 0, db->size);
    if (!db->data)
    {
        CloseHandle(hfile);
        sdb_free_db_struct(db);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    if (!ReadFile(hfile, db->data, db->size, &bytes_read, NULL) || bytes_read != db->size)
    {
        CloseHandle(hfile);
        sdb_free_db_struct(db);
        SetLastError(ERROR_READ_FAULT);
        return NULL;
    }
    CloseHandle(hfile);

    memcpy(&hdr, db->data, sizeof(hdr));
    if (hdr.magic != SDB_MAGIC)
    {
        sdb_free_db_struct(db);
        SetLastError(ERROR_BAD_FORMAT);
        return NULL;
    }

    db->major = hdr.major;
    db->minor = hdr.minor;
    lstrcpynW(db->path, dos_path, ARRAY_SIZE(db->path));
    sdb_locate_stringtable(db);
    return (PDB)db;
}

PDB WINAPI SdbCreateDatabase(LPCWSTR path, PATH_TYPE type)
{
    LPCWSTR dos_path;
    HANDLE hfile;
    struct sdb_db *db;

    TRACE("(%s, %d)\n", debugstr_w(path), type);

    if (!path || !*path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    dos_path = strip_nt_prefix(path, type);
    hfile = CreateFileW(dos_path, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return NULL;

    db = sdb_create_memory_db(TRUE);
    if (!db)
    {
        CloseHandle(hfile);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    db->file_handle = hfile;
    lstrcpynW(db->path, dos_path, ARRAY_SIZE(db->path));
    return (PDB)db;
}

void WINAPI SdbCloseDatabase(PDB pdb)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    TRACE("(%p)\n", pdb);
    if (!db)
        return;
    sdb_free_db_struct(db);
}

static BOOL sdb_write_stringtable(struct sdb_db *db)
{
    TAG list_tag = TAG_STRINGTABLE;
    TAG item_tag = TAG_STRINGTABLE_ITEM;
    DWORD i, table_start, data_start, table_size;

    if (!db || !db->string_count)
        return TRUE;

    table_start = db->size;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD)))
        return FALSE;

    memcpy(db->data + db->size, &list_tag, sizeof(TAG));
    db->size += sizeof(TAG);
    data_start = db->size + sizeof(DWORD);
    memset(db->data + db->size, 0, sizeof(DWORD));
    db->size += sizeof(DWORD);

    for (i = 0; i < db->string_count; i++)
    {
        DWORD str_bytes = (lstrlenW(db->strings[i].str) + 1) * sizeof(WCHAR);
        if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD) + str_bytes))
            return FALSE;
        memcpy(db->data + db->size, &item_tag, sizeof(TAG));
        db->size += sizeof(TAG);
        memcpy(db->data + db->size, &str_bytes, sizeof(DWORD));
        db->size += sizeof(DWORD);
        memcpy(db->data + db->size, db->strings[i].str, str_bytes);
        db->size += str_bytes;
    }

    table_size = db->size - data_start;
    memcpy(db->data + table_start + sizeof(TAG), &table_size, sizeof(DWORD));
    db->ti_stringtable = table_start;
    return TRUE;
}

void WINAPI SdbCloseDatabaseWrite(PDB pdb)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    DWORD written = 0;

    TRACE("(%p)\n", pdb);
    if (!db)
        return;

    if (db->write_mode)
    {
        sdb_write_stringtable(db);
        if (db->file_handle != INVALID_HANDLE_VALUE)
        {
            SetFilePointer(db->file_handle, 0, NULL, FILE_BEGIN);
            WriteFile(db->file_handle, db->data, db->size, &written, NULL);
            SetEndOfFile(db->file_handle);
        }
    }
    sdb_free_db_struct(db);
}

TAG WINAPI SdbGetTagFromTagID(PDB pdb, TAGID ti)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;

    if (!db || ti < SDB_HEADER_SIZE || ti + sizeof(TAG) > db->size)
        return TAG_NULL;

    memcpy(&tag, db->data + ti, sizeof(TAG));
    return tag;
}

DWORD WINAPI SdbGetTagDataSize(PDB pdb, TAGID ti)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    DWORD sz;

    if (!db || ti < SDB_HEADER_SIZE || ti + sizeof(TAG) > db->size)
        return 0;

    memcpy(&tag, db->data + ti, sizeof(TAG));
    switch (GETTAGTYPE(tag))
    {
    case TAG_TYPE_NULL:
        return 0;
    case TAG_TYPE_BYTE:
        return 1;
    case TAG_TYPE_WORD:
        return 2;
    case TAG_TYPE_DWORD:
    case TAG_TYPE_STRINGREF:
        return 4;
    case TAG_TYPE_QWORD:
        return 8;
    case TAG_TYPE_LIST:
    case TAG_TYPE_STRING:
    case TAG_TYPE_BINARY:
        if (ti + sizeof(TAG) + sizeof(DWORD) > db->size)
            return 0;
        memcpy(&sz, db->data + ti + sizeof(TAG), sizeof(DWORD));
        if (sz > db->size - (ti + sizeof(TAG) + sizeof(DWORD)))
            return 0;
        return sz;
    default:
        return 0;
    }
}

TAGID WINAPI SdbGetFirstChild(PDB pdb, TAGID parent)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    DWORD data_size;

    if (!db)
        return TAGID_NULL;

    if (parent == TAGID_ROOT)
    {
        if (db->size <= SDB_HEADER_SIZE)
            return TAGID_NULL;
        return SDB_HEADER_SIZE;
    }

    tag = SdbGetTagFromTagID(pdb, parent);
    if (GETTAGTYPE(tag) != TAG_TYPE_LIST)
        return TAGID_NULL;

    data_size = SdbGetTagDataSize(pdb, parent);
    if (!data_size)
        return TAGID_NULL;

    return parent + sizeof(TAG) + sizeof(DWORD);
}

TAGID WINAPI SdbGetNextChild(PDB pdb, TAGID parent, TAGID prev)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    DWORD parent_end, prev_size, next_ti;

    if (!db || prev < SDB_HEADER_SIZE || prev >= db->size)
        return TAGID_NULL;

    if (parent == TAGID_ROOT)
    {
        parent_end = db->size;
    }
    else
    {
        TAG ptag = SdbGetTagFromTagID(pdb, parent);
        DWORD psize;
        if (GETTAGTYPE(ptag) != TAG_TYPE_LIST)
            return TAGID_NULL;
        psize = SdbGetTagDataSize(pdb, parent);
        parent_end = parent + sizeof(TAG) + sizeof(DWORD) + psize;
        if (parent_end > db->size)
            parent_end = db->size;
    }

    prev_size = sdb_get_tag_total_size(db, prev);
    if (!prev_size)
        return TAGID_NULL;

    next_ti = prev + prev_size;
    if (next_ti >= parent_end || next_ti + sizeof(TAG) > db->size)
        return TAGID_NULL;

    return next_ti;
}

TAGID WINAPI SdbFindFirstTag(PDB pdb, TAGID parent, TAG tag)
{
    TAGID child;

    if (!sdb_validate_pdb(pdb))
        return TAGID_NULL;

    child = SdbGetFirstChild(pdb, parent);
    while (child != TAGID_NULL)
    {
        if (SdbGetTagFromTagID(pdb, child) == tag)
            return child;
        child = SdbGetNextChild(pdb, parent, child);
    }
    return TAGID_NULL;
}

TAGID WINAPI SdbFindNextTag(PDB pdb, TAGID parent, TAGID prev)
{
    TAG target;
    TAGID child;

    if (!sdb_validate_pdb(pdb) || prev == TAGID_NULL)
        return TAGID_NULL;

    target = SdbGetTagFromTagID(pdb, prev);
    if (target == TAG_NULL)
        return TAGID_NULL;

    child = SdbGetNextChild(pdb, parent, prev);
    while (child != TAGID_NULL)
    {
        if (SdbGetTagFromTagID(pdb, child) == target)
            return child;
        child = SdbGetNextChild(pdb, parent, child);
    }
    return TAGID_NULL;
}

TAGID WINAPI SdbFindFirstNamedTag(PDB pdb, TAGID parent, TAG list_tag, TAG name_tag, LPCWSTR name)
{
    TAGID ti, ti_name;
    LPCWSTR val;

    if (!sdb_validate_pdb(pdb) || !name)
        return TAGID_NULL;

    ti = SdbFindFirstTag(pdb, parent, list_tag);
    while (ti != TAGID_NULL)
    {
        ti_name = SdbFindFirstTag(pdb, ti, name_tag);
        if (ti_name != TAGID_NULL)
        {
            val = SdbGetStringTagPtr(pdb, ti_name);
            if (val && !wcsicmp(val, name))
                return ti;
        }
        ti = SdbFindNextTag(pdb, parent, ti);
    }
    return TAGID_NULL;
}

LPWSTR WINAPI SdbGetStringTagPtr(PDB pdb, TAGID ti)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    TAGID str_ti;
    DWORD offset, sz;

    if (!db)
        return NULL;

    tag = SdbGetTagFromTagID(pdb, ti);
    if (GETTAGTYPE(tag) == TAG_TYPE_STRING)
    {
        sz = SdbGetTagDataSize(pdb, ti);
        if (sz < sizeof(WCHAR))
            return NULL;
        return (LPWSTR)(db->data + ti + sizeof(TAG) + sizeof(DWORD));
    }

    if (GETTAGTYPE(tag) == TAG_TYPE_STRINGREF)
    {
        if (ti + sizeof(TAG) + sizeof(DWORD) > db->size)
            return NULL;
        memcpy(&offset, db->data + ti + sizeof(TAG), sizeof(DWORD));

        if (db->ti_stringtable != TAGID_NULL)
        {
            str_ti = db->ti_stringtable + sizeof(TAG) + sizeof(DWORD) + offset;
            if (GETTAGTYPE(SdbGetTagFromTagID(pdb, str_ti)) == TAG_TYPE_STRING)
            {
                sz = SdbGetTagDataSize(pdb, str_ti);
                if (sz >= sizeof(WCHAR))
                    return (LPWSTR)(db->data + str_ti + sizeof(TAG) + sizeof(DWORD));
            }
        }
        else if (db->write_mode)
        {
            DWORD i;
            for (i = 0; i < db->string_count; i++)
            {
                if (db->strings[i].offset == offset)
                    return db->strings[i].str;
            }
        }
    }

    return NULL;
}

PVOID WINAPI SdbGetBinaryTagData(PDB pdb, TAGID ti)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    DWORD sz;

    if (!db)
        return NULL;

    tag = SdbGetTagFromTagID(pdb, ti);
    if (GETTAGTYPE(tag) != TAG_TYPE_BINARY)
        return NULL;

    sz = SdbGetTagDataSize(pdb, ti);
    if (!sz)
        return NULL;

    return db->data + ti + sizeof(TAG) + sizeof(DWORD);
}

BYTE WINAPI SdbReadBYTETag(PDB pdb, TAGID ti, BYTE def)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;

    if (!db)
        return def;
    tag = SdbGetTagFromTagID(pdb, ti);
    if (GETTAGTYPE(tag) != TAG_TYPE_BYTE || ti + sizeof(TAG) + 1 > db->size)
        return def;
    return db->data[ti + sizeof(TAG)];
}

WORD WINAPI SdbReadWORDTag(PDB pdb, TAGID ti, WORD def)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    WORD val;

    if (!db)
        return def;
    tag = SdbGetTagFromTagID(pdb, ti);
    if (GETTAGTYPE(tag) != TAG_TYPE_WORD || ti + sizeof(TAG) + sizeof(WORD) > db->size)
        return def;
    memcpy(&val, db->data + ti + sizeof(TAG), sizeof(WORD));
    return val;
}

DWORD WINAPI SdbReadDWORDTag(PDB pdb, TAGID ti, DWORD def)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    DWORD val;

    if (!db)
        return def;
    tag = SdbGetTagFromTagID(pdb, ti);
    if (GETTAGTYPE(tag) != TAG_TYPE_DWORD || ti + sizeof(TAG) + sizeof(DWORD) > db->size)
        return def;
    memcpy(&val, db->data + ti + sizeof(TAG), sizeof(DWORD));
    return val;
}

ULONGLONG WINAPI SdbReadQWORDTag(PDB pdb, TAGID ti, ULONGLONG def)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAG tag;
    ULONGLONG val;

    if (!db)
        return def;
    tag = SdbGetTagFromTagID(pdb, ti);
    if (GETTAGTYPE(tag) != TAG_TYPE_QWORD || ti + sizeof(TAG) + sizeof(ULONGLONG) > db->size)
        return def;
    memcpy(&val, db->data + ti + sizeof(TAG), sizeof(ULONGLONG));
    return val;
}

BOOL WINAPI SdbReadStringTag(PDB pdb, TAGID ti, LPWSTR buf, DWORD len)
{
    LPCWSTR str;
    DWORD slen;

    if (!buf || !len)
        return FALSE;

    str = SdbGetStringTagPtr(pdb, ti);
    if (!str)
        return FALSE;

    slen = lstrlenW(str);
    if (slen >= len)
    {
        memcpy(buf, str, (len - 1) * sizeof(WCHAR));
        buf[len - 1] = 0;
        return FALSE;
    }

    memcpy(buf, str, (slen + 1) * sizeof(WCHAR));
    return TRUE;
}

BOOL WINAPI SdbReadBinaryTag(PDB pdb, TAGID ti, PBYTE buf, DWORD len)
{
    PVOID data;
    DWORD sz;

    if (!buf)
        return FALSE;

    data = SdbGetBinaryTagData(pdb, ti);
    if (!data)
        return FALSE;

    sz = SdbGetTagDataSize(pdb, ti);
    if (len < sz)
        return FALSE;

    memcpy(buf, data, sz);
    return TRUE;
}

/* SDB Write APIs */
TAGID WINAPI SdbBeginWriteListTag(PDB pdb, TAG tag)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAGID pos;

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_LIST)
        return TAGID_NULL;

    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD)))
        return TAGID_NULL;

    pos = db->size;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    db->size += sizeof(TAG);
    memset(db->data + db->size, 0, sizeof(DWORD));
    db->size += sizeof(DWORD);
    return pos;
}

BOOL WINAPI SdbEndWriteListTag(PDB pdb, TAGID ti_list)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    DWORD data_size;

    if (!db || !db->write_mode || ti_list < SDB_HEADER_SIZE ||
        ti_list + sizeof(TAG) + sizeof(DWORD) > db->size)
        return FALSE;

    data_size = db->size - (ti_list + sizeof(TAG) + sizeof(DWORD));
    memcpy(db->data + ti_list + sizeof(TAG), &data_size, sizeof(DWORD));
    return TRUE;
}

BOOL WINAPI SdbWriteNULLTag(PDB pdb, TAG tag)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_NULL)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG)))
        return FALSE;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    db->size += sizeof(TAG);
    return TRUE;
}

BOOL WINAPI SdbWriteBYTETag(PDB pdb, TAG tag, BYTE data)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_BYTE)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + 1))
        return FALSE;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    db->data[db->size + sizeof(TAG)] = data;
    db->size += sizeof(TAG) + 1;
    return TRUE;
}

BOOL WINAPI SdbWriteWORDTag(PDB pdb, TAG tag, WORD data)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_WORD)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(WORD)))
        return FALSE;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    memcpy(db->data + db->size + sizeof(TAG), &data, sizeof(WORD));
    db->size += sizeof(TAG) + sizeof(WORD);
    return TRUE;
}

BOOL WINAPI SdbWriteDWORDTag(PDB pdb, TAG tag, DWORD data)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_DWORD)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD)))
        return FALSE;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    memcpy(db->data + db->size + sizeof(TAG), &data, sizeof(DWORD));
    db->size += sizeof(TAG) + sizeof(DWORD);
    return TRUE;
}

BOOL WINAPI SdbWriteQWORDTag(PDB pdb, TAG tag, ULONGLONG data)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_QWORD)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(ULONGLONG)))
        return FALSE;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    memcpy(db->data + db->size + sizeof(TAG), &data, sizeof(ULONGLONG));
    db->size += sizeof(TAG) + sizeof(ULONGLONG);
    return TRUE;
}

BOOL WINAPI SdbWriteStringRefTag(PDB pdb, TAG tag, TAGID ti_string)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_STRINGREF)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD)))
        return FALSE;
    memcpy(db->data + db->size, &tag, sizeof(TAG));
    memcpy(db->data + db->size + sizeof(TAG), &ti_string, sizeof(DWORD));
    db->size += sizeof(TAG) + sizeof(DWORD);
    return TRUE;
}

BOOL WINAPI SdbWriteStringTagDirect(PDB pdb, TAG tag, LPCWSTR data)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    DWORD bytes;

    if (!db || !db->write_mode || !data || GETTAGTYPE(tag) != TAG_TYPE_STRING)
        return FALSE;

    bytes = (lstrlenW(data) + 1) * sizeof(WCHAR);
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD) + bytes))
        return FALSE;

    memcpy(db->data + db->size, &tag, sizeof(TAG));
    db->size += sizeof(TAG);
    memcpy(db->data + db->size, &bytes, sizeof(DWORD));
    db->size += sizeof(DWORD);
    memcpy(db->data + db->size, data, bytes);
    db->size += bytes;
    return TRUE;
}

static TAGID sdb_add_string_to_table(struct sdb_db *db, LPCWSTR str)
{
    DWORD i, offset = 0, new_cap;
    SDB_STRINGTABLE_ENTRY *new_arr;
    WCHAR *dup;
    DWORD len;

    for (i = 0; i < db->string_count; i++)
    {
        if (!wcscmp(db->strings[i].str, str))
            return db->strings[i].offset;
        offset += sizeof(TAG) + sizeof(DWORD) + (lstrlenW(db->strings[i].str) + 1) * sizeof(WCHAR);
    }

    if (db->string_count >= db->string_cap)
    {
        new_cap = db->string_cap ? db->string_cap * 2 : 32;
        if (db->strings)
            new_arr = HeapReAlloc(GetProcessHeap(), 0, db->strings, new_cap * sizeof(*new_arr));
        else
            new_arr = HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(*new_arr));
        if (!new_arr)
            return 0xFFFFFFFF;
        db->strings = new_arr;
        db->string_cap = new_cap;
    }

    len = (lstrlenW(str) + 1) * sizeof(WCHAR);
    dup = HeapAlloc(GetProcessHeap(), 0, len);
    if (!dup)
        return 0xFFFFFFFF;
    memcpy(dup, str, len);

    db->strings[db->string_count].str = dup;
    db->strings[db->string_count].offset = offset;
    db->string_count++;
    return offset;
}

BOOL WINAPI SdbWriteStringTag(PDB pdb, TAG tag, LPCWSTR data)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    TAGID offset;

    if (!db || !db->write_mode || !data)
        return FALSE;

    if (GETTAGTYPE(tag) == TAG_TYPE_STRING)
        return SdbWriteStringTagDirect(pdb, tag, data);

    if (GETTAGTYPE(tag) != TAG_TYPE_STRINGREF)
        return FALSE;

    offset = sdb_add_string_to_table(db, data);
    if (offset == 0xFFFFFFFF)
        return FALSE;

    return SdbWriteStringRefTag(pdb, tag, offset);
}

BOOL WINAPI SdbWriteBinaryTag(PDB pdb, TAG tag, const BYTE *data, DWORD size)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);

    if (!db || !db->write_mode || GETTAGTYPE(tag) != TAG_TYPE_BINARY)
        return FALSE;
    if (size && !data)
        return FALSE;
    if (!sdb_ensure_capacity(db, sizeof(TAG) + sizeof(DWORD) + size))
        return FALSE;

    memcpy(db->data + db->size, &tag, sizeof(TAG));
    db->size += sizeof(TAG);
    memcpy(db->data + db->size, &size, sizeof(DWORD));
    db->size += sizeof(DWORD);
    if (size)
    {
        memcpy(db->data + db->size, data, size);
        db->size += size;
    }
    return TRUE;
}

BOOL WINAPI SdbWriteBinaryTagFromFile(PDB pdb, TAG tag, LPCWSTR path)
{
    HANDLE hfile;
    LARGE_INTEGER fsize;
    BYTE *buf;
    DWORD read_bytes = 0;
    BOOL ret;

    if (!sdb_validate_pdb(pdb) || !path || !*path)
        return FALSE;

    hfile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (hfile == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!GetFileSizeEx(hfile, &fsize) || fsize.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle(hfile);
        return FALSE;
    }

    buf = HeapAlloc(GetProcessHeap(), 0, (DWORD)fsize.QuadPart + 1);
    if (!buf)
    {
        CloseHandle(hfile);
        return FALSE;
    }

    ret = ReadFile(hfile, buf, (DWORD)fsize.QuadPart, &read_bytes, NULL) &&
          read_bytes == (DWORD)fsize.QuadPart;
    CloseHandle(hfile);

    if (ret)
        ret = SdbWriteBinaryTag(pdb, tag, buf, read_bytes);

    HeapFree(GetProcessHeap(), 0, buf);
    return ret;
}

/* Indexing APIs */
ULONGLONG WINAPI SdbMakeIndexKeyFromString(LPCWSTR str)
{
    ULONGLONG key = 0;
    int i;

    if (!str)
        return 0;

    for (i = 0; i < 8 && str[i]; i++)
    {
        WCHAR ch = towupper(str[i]);
        key = (key << 8) | (BYTE)(ch & 0xFF);
    }
    return key;
}

INDEXID WINAPI SdbDeclareIndex(PDB pdb, TAG which, TAG key, DWORD entries, BOOL unique, INDEXID *idx_id)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    SDB_INDEX_DECL *new_arr;
    DWORD new_cap;
    INDEXID id;

    if (!db || !db->write_mode)
        return TAGID_NULL;

    if (db->index_count >= db->index_cap)
    {
        new_cap = db->index_cap ? db->index_cap * 2 : 8;
        if (db->indexes)
            new_arr = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, db->indexes, new_cap * sizeof(*new_arr));
        else
            new_arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, new_cap * sizeof(*new_arr));
        if (!new_arr)
            return TAGID_NULL;
        db->indexes = new_arr;
        db->index_cap = new_cap;
    }

    id = db->index_count + 1;
    db->indexes[db->index_count].which = which;
    db->indexes[db->index_count].key = key;
    db->indexes[db->index_count].entries = entries;
    db->indexes[db->index_count].unique = unique;
    db->indexes[db->index_count].active = FALSE;
    db->indexes[db->index_count].ti_index = id;
    db->index_count++;

    if (idx_id)
        *idx_id = id;
    return id;
}

BOOL WINAPI SdbStartIndexing(PDB pdb, INDEXID idx_id)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    if (!db || !idx_id || idx_id > db->index_count)
        return FALSE;
    db->indexes[idx_id - 1].active = TRUE;
    return TRUE;
}

BOOL WINAPI SdbStopIndexing(PDB pdb, INDEXID idx_id)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    if (!db || !idx_id || idx_id > db->index_count)
        return FALSE;
    db->indexes[idx_id - 1].active = FALSE;
    return TRUE;
}

BOOL WINAPI SdbCommitIndexes(PDB pdb)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    if (!db || !db->write_mode)
        return FALSE;
    return TRUE;
}

INDEXID WINAPI SdbGetIndex(PDB pdb, TAG which, TAG key, LPDWORD flags)
{
    TAGID ti_indexes, ti_index;

    if (!sdb_validate_pdb(pdb))
        return TAGID_NULL;

    ti_indexes = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_INDEXES);
    if (ti_indexes == TAGID_NULL)
        return TAGID_NULL;

    ti_index = SdbFindFirstTag(pdb, ti_indexes, TAG_INDEX);
    while (ti_index != TAGID_NULL)
    {
        TAGID ti_w = SdbFindFirstTag(pdb, ti_index, TAG_INDEX_TAG);
        TAGID ti_k = SdbFindFirstTag(pdb, ti_index, TAG_INDEX_KEY);
        if (ti_w != TAGID_NULL && ti_k != TAGID_NULL &&
            SdbReadWORDTag(pdb, ti_w, TAG_NULL) == which &&
            SdbReadWORDTag(pdb, ti_k, TAG_NULL) == key)
        {
            if (flags)
            {
                TAGID ti_f = SdbFindFirstTag(pdb, ti_index, TAG_INDEX_FLAGS);
                *flags = (ti_f != TAGID_NULL) ? SdbReadDWORDTag(pdb, ti_f, 0) : 0;
            }
            return SdbFindFirstTag(pdb, ti_index, TAG_INDEX_BITS);
        }
        ti_index = SdbFindNextTag(pdb, ti_indexes, ti_index);
    }
    return TAGID_NULL;
}

static TAGID sdb_scan_tag_by_dword(PDB pdb, TAGID start, TAG list_tag, TAG key_tag, DWORD val)
{
    TAGID db_root = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_DATABASE);
    TAGID ti;

    if (db_root == TAGID_NULL)
        return TAGID_NULL;

    ti = (start == TAGID_NULL) ? SdbFindFirstTag(pdb, db_root, list_tag)
                               : SdbFindNextTag(pdb, db_root, start);
    while (ti != TAGID_NULL)
    {
        TAGID k = SdbFindFirstTag(pdb, ti, key_tag);
        if (k != TAGID_NULL && SdbReadDWORDTag(pdb, k, ~val) == val)
            return ti;
        ti = SdbFindNextTag(pdb, db_root, ti);
    }
    return TAGID_NULL;
}

static TAGID sdb_scan_tag_by_str(PDB pdb, TAGID start, TAG list_tag, TAG key_tag, ULONGLONG key)
{
    TAGID db_root = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_DATABASE);
    TAGID ti;

    if (db_root == TAGID_NULL)
        return TAGID_NULL;

    ti = (start == TAGID_NULL) ? SdbFindFirstTag(pdb, db_root, list_tag)
                               : SdbFindNextTag(pdb, db_root, start);
    while (ti != TAGID_NULL)
    {
        TAGID k = SdbFindFirstTag(pdb, ti, key_tag);
        if (k != TAGID_NULL)
        {
            LPCWSTR s = SdbGetStringTagPtr(pdb, k);
            if (s && SdbMakeIndexKeyFromString(s) == key)
                return ti;
        }
        ti = SdbFindNextTag(pdb, db_root, ti);
    }
    return TAGID_NULL;
}

static TAGID sdb_scan_tag_by_guid(PDB pdb, TAGID start, TAG list_tag, TAG key_tag, const GUID *guid)
{
    TAGID db_root = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_DATABASE);
    TAGID ti;

    if (db_root == TAGID_NULL || !guid)
        return TAGID_NULL;

    ti = (start == TAGID_NULL) ? SdbFindFirstTag(pdb, db_root, list_tag)
                               : SdbFindNextTag(pdb, db_root, start);
    while (ti != TAGID_NULL)
    {
        TAGID k = SdbFindFirstTag(pdb, ti, key_tag);
        if (k != TAGID_NULL && SdbGetTagDataSize(pdb, k) == sizeof(GUID))
        {
            PVOID p = SdbGetBinaryTagData(pdb, k);
            if (p && !memcmp(p, guid, sizeof(GUID)))
                return ti;
        }
        ti = SdbFindNextTag(pdb, db_root, ti);
    }
    return TAGID_NULL;
}

TAGID WINAPI SdbFindFirstDWORDIndexedTag(PDB pdb, TAG which, TAG key, DWORD find_key, PFIND_INFO info)
{
    TAGID found;

    if (!sdb_validate_pdb(pdb) || !info)
        return TAGID_NULL;

    memset(info, 0, sizeof(*info));
    info->tag_list = which;
    info->tag_key = key;
    info->key = find_key;
    found = sdb_scan_tag_by_dword(pdb, TAGID_NULL, which, key, find_key);
    info->ti_current = found;
    return found;
}

TAGID WINAPI SdbFindNextDWORDIndexedTag(PDB pdb, PFIND_INFO info)
{
    TAGID found;

    if (!sdb_validate_pdb(pdb) || !info || info->ti_current == TAGID_NULL)
        return TAGID_NULL;

    found = sdb_scan_tag_by_dword(pdb, info->ti_current, info->tag_list, info->tag_key, (DWORD)info->key);
    info->ti_current = found;
    return found;
}

TAGID WINAPI SdbFindFirstStringIndexedTag(PDB pdb, TAG which, TAG key, LPCWSTR find_key, PFIND_INFO info)
{
    TAGID found;

    if (!sdb_validate_pdb(pdb) || !find_key || !info)
        return TAGID_NULL;

    memset(info, 0, sizeof(*info));
    info->tag_list = which;
    info->tag_key = key;
    info->key = SdbMakeIndexKeyFromString(find_key);
    found = sdb_scan_tag_by_str(pdb, TAGID_NULL, which, key, info->key);
    info->ti_current = found;
    return found;
}

TAGID WINAPI SdbFindNextStringIndexedTag(PDB pdb, PFIND_INFO info)
{
    TAGID found;

    if (!sdb_validate_pdb(pdb) || !info || info->ti_current == TAGID_NULL)
        return TAGID_NULL;

    found = sdb_scan_tag_by_str(pdb, info->ti_current, info->tag_list, info->tag_key, info->key);
    info->ti_current = found;
    return found;
}

TAGID WINAPI SdbFindFirstGUIDIndexedTag(PDB pdb, TAG which, TAG key, const GUID *find_key, PFIND_INFO info)
{
    TAGID found;

    if (!sdb_validate_pdb(pdb) || !find_key || !info)
        return TAGID_NULL;

    memset(info, 0, sizeof(*info));
    info->tag_list = which;
    info->tag_key = key;
    info->guid_key = *find_key;
    found = sdb_scan_tag_by_guid(pdb, TAGID_NULL, which, key, find_key);
    info->ti_current = found;
    return found;
}

TAGID WINAPI SdbFindNextGUIDIndexedTag(PDB pdb, PFIND_INFO info)
{
    TAGID found;

    if (!sdb_validate_pdb(pdb) || !info || info->ti_current == TAGID_NULL)
        return TAGID_NULL;

    found = sdb_scan_tag_by_guid(pdb, info->ti_current, info->tag_list, info->tag_key, &info->guid_key);
    info->ti_current = found;
    return found;
}

/* HSDB context and TAGREF management */
void WINAPI SdbGetAppPatchDir(HSDB hsdb, LPWSTR path, DWORD size)
{
    WCHAR win_dir[MAX_PATH];
    DWORD len;

    TRACE("(%p, %p, %lu)\n", hsdb, path, size);

    if (!path || !size)
        return;

    len = GetSystemWindowsDirectoryW(win_dir, ARRAY_SIZE(win_dir));
    if (!len || len + 10 >= size)
    {
        *path = 0;
        return;
    }

    if (win_dir[len - 1] == '\\')
        swprintf(path, size, L"%sAppPatch", win_dir);
    else
        swprintf(path, size, L"%s\\AppPatch", win_dir);
}

BOOL WINAPI SdbGetPathSystemSdb(LPWSTR path, DWORD size, LPCWSTR name, HSDB hsdb)
{
    WCHAR app_patch[MAX_PATH];
    LPCWSTR db_name = name ? name : L"sysmain.sdb";

    if (!path || !size)
        return FALSE;

    SdbGetAppPatchDir(hsdb, app_patch, ARRAY_SIZE(app_patch));
    if (!app_patch[0])
        return FALSE;

    if ((DWORD)(lstrlenW(app_patch) + 1 + lstrlenW(db_name) + 1) > size)
        return FALSE;

    swprintf(path, size, L"%s\\%s", app_patch, db_name);
    return TRUE;
}

BOOL WINAPI SdbGetPathCustomSdb(LPWSTR path, DWORD size, const GUID *guid, BOOL machine)
{
    WCHAR app_patch[MAX_PATH];
    WCHAR guid_str[64];

    if (!path || !size || !guid)
        return FALSE;

    SdbGetAppPatchDir(NULL, app_patch, ARRAY_SIZE(app_patch));
    if (!app_patch[0] || !SdbGUIDToString(guid, guid_str, ARRAY_SIZE(guid_str)))
        return FALSE;

    if ((DWORD)(lstrlenW(app_patch) + 8 + lstrlenW(guid_str) + 5) > size)
        return FALSE;

    swprintf(path, size, L"%s\\Custom\\%s.sdb", app_patch, guid_str);
    return TRUE;
}

HSDB WINAPI SdbInitDatabaseEx(DWORD flags, LPCWSTR path, WORD image_type)
{
    struct sdb_ctx *ctx;
    WCHAR resolved[MAX_PATH];
    PATH_TYPE ptype = (flags & HID_DOS_PATHS) ? DOS_PATH : NT_PATH;

    TRACE("(%#lx, %s, %u)\n", flags, debugstr_w(path), image_type);

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    ctx->magic = SDB_CTX_MAGIC;
    ctx->flags = flags;

    if (!(flags & HID_NO_DATABASE))
    {
        if (path && *path)
        {
            ctx->main_db = (struct sdb_db *)SdbOpenDatabase(path, ptype);
        }
        else
        {
            LPCWSTR name = L"sysmain.sdb";
            if ((flags & SDB_DATABASE_MAIN_MASK) == (SDB_DATABASE_MAIN_MSI & SDB_DATABASE_MAIN_MASK))
                name = L"msimain.sdb";
            else if ((flags & SDB_DATABASE_MAIN_MASK) == (SDB_DATABASE_MAIN_DRIVERS & SDB_DATABASE_MAIN_MASK))
                name = L"drvmain.sdb";
            if (SdbGetPathSystemSdb(resolved, ARRAY_SIZE(resolved), name, (HSDB)ctx))
                ctx->main_db = (struct sdb_db *)SdbOpenDatabase(resolved, DOS_PATH);
        }
        /* Keep an empty in-memory database when no on-disk sysmain.sdb is installed */
        if (!ctx->main_db)
            ctx->main_db = sdb_create_memory_db(FALSE);
    }

    return (HSDB)ctx;
}

HSDB WINAPI SdbInitDatabase(DWORD flags, LPCWSTR path)
{
    return SdbInitDatabaseEx(flags, path, 0);
}

void WINAPI SdbReleaseDatabase(HSDB hsdb)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    DWORD i;

    TRACE("(%p)\n", hsdb);
    if (!ctx)
        return;

    if (ctx->main_db)
        SdbCloseDatabase((PDB)ctx->main_db);
    if (ctx->local_db)
        SdbCloseDatabase((PDB)ctx->local_db);
    for (i = 0; i < ctx->custom_count; i++)
    {
        if (ctx->custom_dbs[i])
            SdbCloseDatabase((PDB)ctx->custom_dbs[i]);
    }
    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
}

BOOL WINAPI SdbOpenLocalDatabase(HSDB hsdb, LPCWSTR path)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    PDB pdb;

    if (!ctx || !path)
        return FALSE;

    pdb = SdbOpenDatabase(path, DOS_PATH);
    if (!pdb)
        return FALSE;

    if (ctx->local_db)
        SdbCloseDatabase((PDB)ctx->local_db);
    ctx->local_db = (struct sdb_db *)pdb;
    return TRUE;
}

void WINAPI SdbCloseLocalDatabase(HSDB hsdb)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);

    if (!ctx || !ctx->local_db)
        return;
    SdbCloseDatabase((PDB)ctx->local_db);
    ctx->local_db = NULL;
}

PDB WINAPI SdbGetLocalPDB(HSDB hsdb)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    return ctx ? (PDB)ctx->local_db : NULL;
}

PDB WINAPI SdbGetPDBFromGUID(HSDB hsdb, const GUID *guid)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    GUID db_guid;
    DWORD i;

    if (!ctx || !guid)
        return NULL;

    if (ctx->main_db && SdbGetDatabaseID((PDB)ctx->main_db, &db_guid) &&
        IsEqualGUID(&db_guid, guid))
        return (PDB)ctx->main_db;

    if (ctx->local_db && SdbGetDatabaseID((PDB)ctx->local_db, &db_guid) &&
        IsEqualGUID(&db_guid, guid))
        return (PDB)ctx->local_db;

    for (i = 0; i < ctx->custom_count; i++)
    {
        if (ctx->custom_dbs[i] && IsEqualGUID(&ctx->custom_guids[i], guid))
            return (PDB)ctx->custom_dbs[i];
    }

    return NULL;
}

BOOL WINAPI SdbTagRefToTagID(HSDB hsdb, TAGREF tr, PDB *pdb, TAGID *ti)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    DWORD sel = tr & PDB_CUSTOM_MASK;
    TAGID tag_id = tr & PDB_TAGID_MASK;
    PDB target = NULL;

    if (!ctx || tr == TAGREF_NULL)
        return FALSE;

    if (sel == PDB_MAIN)
    {
        target = (PDB)ctx->main_db;
    }
    else if (sel == PDB_LOCAL)
    {
        target = (PDB)ctx->local_db;
    }
    else
    {
        DWORD idx = (sel >> 28) - 1;
        if (idx < ctx->custom_count)
            target = (PDB)ctx->custom_dbs[idx];
    }

    if (!target)
        return FALSE;

    if (pdb) *pdb = target;
    if (ti) *ti = tag_id;
    return TRUE;
}

BOOL WINAPI SdbTagIDToTagRef(HSDB hsdb, PDB pdb, TAGID ti, TAGREF *tr)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    DWORD i;

    if (!ctx || !pdb || !tr || (ti & PDB_CUSTOM_MASK))
        return FALSE;

    if ((PDB)ctx->main_db == pdb)
    {
        *tr = PDB_MAIN | ti;
        return TRUE;
    }
    if ((PDB)ctx->local_db == pdb)
    {
        *tr = PDB_LOCAL | ti;
        return TRUE;
    }
    for (i = 0; i < ctx->custom_count; i++)
    {
        if ((PDB)ctx->custom_dbs[i] == pdb)
        {
            *tr = ((i + 1) << 28) | ti;
            return TRUE;
        }
    }
    return FALSE;
}

BOOL WINAPI SdbIsTagrefFromMainDB(TAGREF tr)
{
    return (tr != TAGREF_NULL) && ((tr & PDB_CUSTOM_MASK) == PDB_MAIN);
}

BOOL WINAPI SdbIsTagrefFromLocalDB(TAGREF tr)
{
    return (tr != TAGREF_NULL) && ((tr & PDB_CUSTOM_MASK) == PDB_LOCAL);
}

BOOL WINAPI SdbIsTagrefFromMergeStubDB(TAGREF tr)
{
    return FALSE;
}

TAGREF WINAPI SdbFindFirstTagRef(HSDB hsdb, TAGREF parent, TAG tag)
{
    PDB pdb = NULL;
    TAGID parent_ti = TAGID_ROOT, child_ti;
    TAGREF res = TAGREF_NULL;

    if (!sdb_validate_hsdb(hsdb))
        return TAGREF_NULL;

    if (parent == TAGREF_ROOT)
    {
        struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
        pdb = (PDB)ctx->main_db;
    }
    else if (!SdbTagRefToTagID(hsdb, parent, &pdb, &parent_ti))
    {
        return TAGREF_NULL;
    }

    child_ti = SdbFindFirstTag(pdb, parent_ti, tag);
    if (child_ti == TAGID_NULL)
        return TAGREF_NULL;

    SdbTagIDToTagRef(hsdb, pdb, child_ti, &res);
    return res;
}

TAGREF WINAPI SdbFindNextTagRef(HSDB hsdb, TAGREF parent, TAGREF prev)
{
    PDB pdb_p = NULL, pdb_c = NULL;
    TAGID parent_ti = TAGID_ROOT, prev_ti = TAGID_NULL, next_ti;
    TAGREF res = TAGREF_NULL;

    if (!sdb_validate_hsdb(hsdb) || prev == TAGREF_NULL)
        return TAGREF_NULL;

    if (!SdbTagRefToTagID(hsdb, prev, &pdb_c, &prev_ti))
        return TAGREF_NULL;

    if (parent != TAGREF_ROOT)
    {
        if (!SdbTagRefToTagID(hsdb, parent, &pdb_p, &parent_ti) || pdb_p != pdb_c)
            return TAGREF_NULL;
    }

    next_ti = SdbFindNextTag(pdb_c, parent_ti, prev_ti);
    if (next_ti == TAGID_NULL)
        return TAGREF_NULL;

    SdbTagIDToTagRef(hsdb, pdb_c, next_ti, &res);
    return res;
}

BYTE WINAPI SdbReadBYTETagRef(HSDB hsdb, TAGREF tr, BYTE def)
{
    PDB pdb;
    TAGID ti;
    if (!SdbTagRefToTagID(hsdb, tr, &pdb, &ti))
        return def;
    return SdbReadBYTETag(pdb, ti, def);
}

WORD WINAPI SdbReadWORDTagRef(HSDB hsdb, TAGREF tr, WORD def)
{
    PDB pdb;
    TAGID ti;
    if (!SdbTagRefToTagID(hsdb, tr, &pdb, &ti))
        return def;
    return SdbReadWORDTag(pdb, ti, def);
}

DWORD WINAPI SdbReadDWORDTagRef(HSDB hsdb, TAGREF tr, DWORD def)
{
    PDB pdb;
    TAGID ti;
    if (!SdbTagRefToTagID(hsdb, tr, &pdb, &ti))
        return def;
    return SdbReadDWORDTag(pdb, ti, def);
}

ULONGLONG WINAPI SdbReadQWORDTagRef(HSDB hsdb, TAGREF tr, ULONGLONG def)
{
    PDB pdb;
    TAGID ti;
    if (!SdbTagRefToTagID(hsdb, tr, &pdb, &ti))
        return def;
    return SdbReadQWORDTag(pdb, ti, def);
}

BOOL WINAPI SdbReadStringTagRef(HSDB hsdb, TAGREF tr, LPWSTR buf, DWORD len)
{
    PDB pdb;
    TAGID ti;
    if (!SdbTagRefToTagID(hsdb, tr, &pdb, &ti))
        return FALSE;
    return SdbReadStringTag(pdb, ti, buf, len);
}

/* GUID & String & Tag utilities */
BOOL WINAPI SdbIsNullGUID(const GUID *guid)
{
    static const GUID zero_guid = { 0 };
    if (!guid)
        return TRUE;
    return !memcmp(guid, &zero_guid, sizeof(GUID));
}

BOOL WINAPI SdbGUIDToString(const GUID *guid, LPWSTR buf, DWORD len)
{
    if (!guid || !buf || len < 39)
        return FALSE;

    swprintf(buf, len, L"{%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
             guid->Data1, guid->Data2, guid->Data3,
             guid->Data4[0], guid->Data4[1], guid->Data4[2], guid->Data4[3],
             guid->Data4[4], guid->Data4[5], guid->Data4[6], guid->Data4[7]);
    return TRUE;
}

BOOL WINAPI SdbGUIDFromString(LPCWSTR str, GUID *guid)
{
    UNICODE_STRING us;
    NTSTATUS status;

    if (!str || !guid)
        return FALSE;

    RtlInitUnicodeString(&us, str);
    status = RtlGUIDFromString(&us, guid);
    return NT_SUCCESS(status);
}

BOOL WINAPI SdbGetStandardDatabaseGUID(DWORD db_type, GUID *guid)
{
    if (!guid)
        return FALSE;

    switch (db_type & SDB_DATABASE_MAIN_MASK)
    {
    case (SDB_DATABASE_MAIN_SHIM & SDB_DATABASE_MAIN_MASK):
        *guid = GUID_SYSMAIN_SDB;
        return TRUE;
    case (SDB_DATABASE_MAIN_MSI & SDB_DATABASE_MAIN_MASK):
        *guid = GUID_MSIMAIN_SDB;
        return TRUE;
    case (SDB_DATABASE_MAIN_DRIVERS & SDB_DATABASE_MAIN_MASK):
        *guid = GUID_DRVMAIN_SDB;
        return TRUE;
    case (SDB_DATABASE_MAIN_TEST & SDB_DATABASE_MAIN_MASK):
        *guid = GUID_TEST_SDB;
        return TRUE;
    default:
        *guid = GUID_APPHELP_SDB;
        return FALSE;
    }
}

BOOL WINAPI SdbIsStandardDatabase(const GUID *guid, LPDWORD db_type, LPWSTR path, DWORD path_len)
{
    LPCWSTR name = NULL;
    DWORD type = 0;

    if (!guid)
        return FALSE;

    if (IsEqualGUID(guid, &GUID_SYSMAIN_SDB))
    {
        type = SDB_DATABASE_MAIN_SHIM;
        name = L"sysmain.sdb";
    }
    else if (IsEqualGUID(guid, &GUID_MSIMAIN_SDB))
    {
        type = SDB_DATABASE_MAIN_MSI;
        name = L"msimain.sdb";
    }
    else if (IsEqualGUID(guid, &GUID_DRVMAIN_SDB))
    {
        type = SDB_DATABASE_MAIN_DRIVERS;
        name = L"drvmain.sdb";
    }
    else if (IsEqualGUID(guid, &GUID_TEST_SDB))
    {
        type = SDB_DATABASE_MAIN_TEST;
        name = L"systest.sdb";
    }
    else
    {
        return FALSE;
    }

    if (db_type)
        *db_type = type;
    if (path && path_len)
        SdbGetPathSystemSdb(path, path_len, name, NULL);
    return TRUE;
}

BOOL WINAPI SdbGetDatabaseID(PDB pdb, GUID *guid)
{
    TAGID ti_db, ti_id;

    if (!sdb_validate_pdb(pdb) || !guid)
        return FALSE;

    ti_db = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_DATABASE);
    if (ti_db == TAGID_NULL)
        return FALSE;

    ti_id = SdbFindFirstTag(pdb, ti_db, TAG_DATABASE_ID);
    if (ti_id == TAGID_NULL)
        return FALSE;

    return SdbReadBinaryTag(pdb, ti_id, (PBYTE)guid, sizeof(GUID));
}

BOOL WINAPI SdbGetDatabaseGUID(HSDB hsdb, PDB pdb, GUID *guid)
{
    return SdbGetDatabaseID(pdb, guid);
}

BOOL WINAPI SdbGetDatabaseVersion(LPCWSTR path, LPDWORD major, LPDWORD minor)
{
    PDB pdb;
    struct sdb_db *db;

    if (!path || (!major && !minor))
        return FALSE;

    pdb = SdbOpenDatabase(path, DOS_PATH);
    if (!pdb)
        return FALSE;

    db = sdb_validate_pdb(pdb);
    if (major) *major = db->major;
    if (minor) *minor = db->minor;
    SdbCloseDatabase(pdb);
    return TRUE;
}

BOOL WINAPI SdbGetDatabaseInformation(PDB pdb, PDB_INFORMATION *info_out)
{
    struct sdb_db *db = sdb_validate_pdb(pdb);
    PDB_INFORMATION info;
    TAGID ti_db, ti_name, ti_plat;
    LPCWSTR name;

    if (!db || !info_out)
        return FALSE;

    info = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*info));
    if (!info)
        return FALSE;

    info->major = db->major;
    info->minor = db->minor;
    SdbGetDatabaseID(pdb, &info->id);

    ti_db = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_DATABASE);
    if (ti_db != TAGID_NULL)
    {
        ti_name = SdbFindFirstTag(pdb, ti_db, TAG_NAME);
        if (ti_name != TAGID_NULL)
        {
            name = SdbGetStringTagPtr(pdb, ti_name);
            if (name)
            {
                DWORD bytes = (lstrlenW(name) + 1) * sizeof(WCHAR);
                info->description = HeapAlloc(GetProcessHeap(), 0, bytes);
                if (info->description)
                    memcpy(info->description, name, bytes);
            }
        }
        ti_plat = SdbFindFirstTag(pdb, ti_db, TAG_RUNTIME_PLATFORM);
        if (ti_plat != TAGID_NULL)
            info->runtime_platform = SdbReadDWORDTag(pdb, ti_plat, 0);
    }

    *info_out = info;
    return TRUE;
}

BOOL WINAPI SdbGetDatabaseInformationByName(LPCWSTR path, PDB_INFORMATION *info_out)
{
    PDB pdb;
    BOOL ret;

    if (!path || !info_out)
        return FALSE;

    pdb = SdbOpenDatabase(path, DOS_PATH);
    if (!pdb)
        return FALSE;

    ret = SdbGetDatabaseInformation(pdb, info_out);
    SdbCloseDatabase(pdb);
    return ret;
}

void WINAPI SdbFreeDatabaseInformation(PDB_INFORMATION info)
{
    if (!info)
        return;
    HeapFree(GetProcessHeap(), 0, info->description);
    HeapFree(GetProcessHeap(), 0, info);
}

BOOL WINAPI SdbIsDbRuntimePlatformSupportedOnHost(PDB pdb, DWORD flags)
{
    TAGID ti_db, ti_plat;
    DWORD plat;

    if (!sdb_validate_pdb(pdb))
        return FALSE;

    ti_db = SdbFindFirstTag(pdb, TAGID_ROOT, TAG_DATABASE);
    if (ti_db == TAGID_NULL)
        return TRUE;

    ti_plat = SdbFindFirstTag(pdb, ti_db, TAG_RUNTIME_PLATFORM);
    if (ti_plat == TAGID_NULL)
        return TRUE;

    plat = SdbReadDWORDTag(pdb, ti_plat, 0);
    if (!plat)
        return TRUE;

#ifdef _WIN64
    return (plat & (0x01 | 0x04 | 0x08)) != 0; /* X86 / AMD64 / ANY */
#else
    return (plat & (0x01 | 0x08)) != 0;
#endif
}

LPCWSTR WINAPI SdbTagToString(TAG tag)
{
    switch (tag)
    {
    case TAG_INCLUDE:                   return L"INCLUDE";
    case TAG_GENERAL:                   return L"GENERAL";
    case TAG_MATCH_LOGIC_NOT:           return L"MATCH_LOGIC_NOT";
    case TAG_APPLY_ALL_SHIMS:           return L"APPLY_ALL_SHIMS";
    case TAG_USE_SERVICE_PACK_FILES:    return L"USE_SERVICE_PACK_FILES";
    case TAG_MITIGATION_OS:             return L"MITIGATION_OS";
    case TAG_BLOCK_UPGRADE:             return L"BLOCK_UPGRADE";
    case TAG_INCLUDEEXE:                return L"INCLUDEEXE";
    case TAG_REINSTALL_UPGRADE:         return L"REINSTALL_UPGRADE";
    case TAG_MATCH_MODE:                return L"MATCH_MODE";
    case TAG_TAG:                       return L"TAG";
    case TAG_INDEX_TAG:                 return L"INDEX_TAG";
    case TAG_INDEX_KEY:                 return L"INDEX_KEY";
    case TAG_SIZE:                      return L"SIZE";
    case TAG_OFFSET:                    return L"OFFSET";
    case TAG_CHECKSUM:                  return L"CHECKSUM";
    case TAG_SHIM_TAGID:                return L"SHIM_TAGID";
    case TAG_PATCH_TAGID:               return L"PATCH_TAGID";
    case TAG_MODULE_TYPE:               return L"MODULE_TYPE";
    case TAG_VERDATEHI:                 return L"VERDATEHI";
    case TAG_VERDATELO:                 return L"VERDATELO";
    case TAG_VERFILEOS:                 return L"VERFILEOS";
    case TAG_VERFILETYPE:               return L"VERFILETYPE";
    case TAG_PE_CHECKSUM:               return L"PE_CHECKSUM";
    case TAG_PROBLEMSEVERITY:           return L"PROBLEMSEVERITY";
    case TAG_HTMLHELPID:                return L"HTMLHELPID";
    case TAG_INDEX_FLAGS:               return L"INDEX_FLAGS";
    case TAG_FLAGS:                     return L"FLAGS";
    case TAG_DATA_VALUETYPE:            return L"DATA_VALUETYPE";
    case TAG_DATA_DWORD:                return L"DATA_DWORD";
    case TAG_LAYER_TAGID:               return L"LAYER_TAGID";
    case TAG_MSI_TRANSFORM_TAGID:       return L"MSI_TRANSFORM_TAGID";
    case TAG_LINKER_VERSION:            return L"LINKER_VERSION";
    case TAG_LINK_DATE:                 return L"LINK_DATE";
    case TAG_UPTO_LINK_DATE:            return L"UPTO_LINK_DATE";
    case TAG_OS_SERVICE_PACK:           return L"OS_SERVICE_PACK";
    case TAG_FLAG_TAGID:                return L"FLAG_TAGID";
    case TAG_RUNTIME_PLATFORM:          return L"RUNTIME_PLATFORM";
    case TAG_TIME:                      return L"TIME";
    case TAG_BIN_FILE_VERSION:          return L"BIN_FILE_VERSION";
    case TAG_BIN_PRODUCT_VERSION:       return L"BIN_PRODUCT_VERSION";
    case TAG_MODTIME:                   return L"MODTIME";
    case TAG_FLAG_MASK_KERNEL:          return L"FLAG_MASK_KERNEL";
    case TAG_DATA_QWORD:                return L"DATA_QWORD";
    case TAG_FLAG_MASK_USER:            return L"FLAG_MASK_USER";
    case TAG_FLAG_MASK_SHELL:           return L"FLAG_MASK_SHELL";
    case TAG_FLAG_MASK_FUSION:          return L"FLAG_MASK_FUSION";
    case TAG_NAME:                      return L"NAME";
    case TAG_DESCRIPTION:               return L"DESCRIPTION";
    case TAG_MODULE:                    return L"MODULE";
    case TAG_API:                       return L"API";
    case TAG_VENDOR:                    return L"VENDOR";
    case TAG_APP_NAME:                  return L"APP_NAME";
    case TAG_COMMAND_LINE:              return L"COMMAND_LINE";
    case TAG_COMPANY_NAME:              return L"COMPANY_NAME";
    case TAG_DLLFILE:                   return L"DLLFILE";
    case TAG_WILDCARD_NAME:             return L"WILDCARD_NAME";
    case TAG_PRODUCT_NAME:              return L"PRODUCT_NAME";
    case TAG_PRODUCT_VERSION:           return L"PRODUCT_VERSION";
    case TAG_FILE_DESCRIPTION:          return L"FILE_DESCRIPTION";
    case TAG_FILE_VERSION:              return L"FILE_VERSION";
    case TAG_ORIGINAL_FILENAME:         return L"ORIGINAL_FILENAME";
    case TAG_INTERNAL_NAME:             return L"INTERNAL_NAME";
    case TAG_LEGAL_COPYRIGHT:           return L"LEGAL_COPYRIGHT";
    case TAG_DATA_STRING:               return L"DATA_STRING";
    case TAG_MSI_TRANSFORM_FILE:        return L"MSI_TRANSFORM_FILE";
    case TAG_DATABASE:                  return L"DATABASE";
    case TAG_LIBRARY:                   return L"LIBRARY";
    case TAG_INEXCLUDE:                 return L"INEXCLUDE";
    case TAG_SHIM:                      return L"SHIM";
    case TAG_PATCH:                     return L"PATCH";
    case TAG_APP:                       return L"APP";
    case TAG_EXE:                       return L"EXE";
    case TAG_MATCHING_FILE:             return L"MATCHING_FILE";
    case TAG_SHIM_REF:                  return L"SHIM_REF";
    case TAG_PATCH_REF:                 return L"PATCH_REF";
    case TAG_LAYER:                     return L"LAYER";
    case TAG_FILE:                      return L"FILE";
    case TAG_APPHELP:                   return L"APPHELP";
    case TAG_LINK:                      return L"LINK";
    case TAG_DATA:                      return L"DATA";
    case TAG_MSI_TRANSFORM:             return L"MSI_TRANSFORM";
    case TAG_MSI_TRANSFORM_REF:         return L"MSI_TRANSFORM_REF";
    case TAG_MSI_PACKAGE:               return L"MSI_PACKAGE";
    case TAG_FLAG:                      return L"FLAG";
    case TAG_MSI_CUSTOM_ACTION:         return L"MSI_CUSTOM_ACTION";
    case TAG_FLAG_REF:                  return L"FLAG_REF";
    case TAG_ACTION:                    return L"ACTION";
    case TAG_LOOKUP:                    return L"LOOKUP";
    case TAG_STRINGTABLE:               return L"STRINGTABLE";
    case TAG_INDEXES:                   return L"INDEXES";
    case TAG_INDEX:                     return L"INDEX";
    case TAG_STRINGTABLE_ITEM:          return L"STRINGTABLE_ITEM";
    case TAG_PATCH_BITS:                return L"PATCH_BITS";
    case TAG_FILE_BITS:                 return L"FILE_BITS";
    case TAG_EXE_ID:                    return L"EXE_ID";
    case TAG_DATA_BITS:                 return L"DATA_BITS";
    case TAG_MSI_PACKAGE_ID:            return L"MSI_PACKAGE_ID";
    case TAG_DATABASE_ID:               return L"DATABASE_ID";
    case TAG_INDEX_BITS:                return L"INDEX_BITS";
    default:                            return L"InvalidTag";
    }
}

LPWSTR WINAPI SdbStringDuplicate(LPCWSTR str)
{
    DWORD bytes;
    LPWSTR copy;

    if (!str)
        return NULL;

    bytes = (lstrlenW(str) + 1) * sizeof(WCHAR);
    copy = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (copy)
        memcpy(copy, str, bytes);
    return copy;
}

BOOL WINAPI SdbStringReplace(LPWSTR dest, DWORD dest_len, LPCWSTR src)
{
    DWORD len;

    if (!dest || !dest_len || !src)
        return FALSE;

    len = lstrlenW(src);
    if (len >= dest_len)
        return FALSE;

    memcpy(dest, src, (len + 1) * sizeof(WCHAR));
    return TRUE;
}

BOOL WINAPI SdbStringReplaceArray(LPWSTR dest, DWORD dest_len, LPCWSTR *src_array, DWORD count)
{
    DWORD i, pos = 0;

    if (!dest || !dest_len)
        return FALSE;
    dest[0] = 0;
    if (!src_array || !count)
        return TRUE;

    for (i = 0; i < count; i++)
    {
        DWORD slen;
        if (!src_array[i])
            continue;
        slen = lstrlenW(src_array[i]);
        if (pos + slen >= dest_len)
            return FALSE;
        memcpy(dest + pos, src_array[i], slen * sizeof(WCHAR));
        pos += slen;
    }
    dest[pos] = 0;
    return TRUE;
}

/* Database registration and lookup */
BOOL WINAPI SdbRegisterDatabaseEx(LPCWSTR path, DWORD db_type, const ULONGLONG *timestamp)
{
    PDB pdb;
    GUID guid;
    WCHAR guid_str[64];
    HKEY hroot, hkey;
    LONG res;
    DWORD disp;
    ULONGLONG ts = 0;

    TRACE("(%s, %#lx, %p)\n", debugstr_w(path), db_type, timestamp);

    if (!path || !*path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    pdb = SdbOpenDatabase(path, DOS_PATH);
    if (!pdb)
        return FALSE;

    if (!SdbGetDatabaseID(pdb, &guid))
    {
        SdbCloseDatabase(pdb);
        SetLastError(ERROR_BAD_FORMAT);
        return FALSE;
    }
    SdbCloseDatabase(pdb);

    if (!SdbGUIDToString(&guid, guid_str, ARRAY_SIZE(guid_str)))
        return FALSE;

    res = RegCreateKeyExW(HKEY_LOCAL_MACHINE, installed_sdb_reg_key, 0, NULL, 0,
                          KEY_WRITE, NULL, &hroot, &disp);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }

    res = RegCreateKeyExW(hroot, guid_str, 0, NULL, 0, KEY_WRITE, NULL, &hkey, &disp);
    RegCloseKey(hroot);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }

    RegSetValueExW(hkey, L"DatabasePath", 0, REG_SZ, (const BYTE *)path,
                   (lstrlenW(path) + 1) * sizeof(WCHAR));
    RegSetValueExW(hkey, L"DatabaseType", 0, REG_DWORD, (const BYTE *)&db_type, sizeof(db_type));
    if (timestamp)
        ts = *timestamp;
    RegSetValueExW(hkey, L"DatabaseInstallTimeStamp", 0, REG_QWORD, (const BYTE *)&ts, sizeof(ts));
    RegCloseKey(hkey);
    return TRUE;
}

BOOL WINAPI SdbRegisterDatabase(LPCWSTR path, DWORD db_type)
{
    return SdbRegisterDatabaseEx(path, db_type, NULL);
}

BOOL WINAPI SdbUnregisterDatabase(const GUID *guid)
{
    WCHAR guid_str[64];
    HKEY hroot;
    LONG res;

    TRACE("(%s)\n", debugstr_guid(guid));

    if (!guid || !SdbGUIDToString(guid, guid_str, ARRAY_SIZE(guid_str)))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    res = RegOpenKeyExW(HKEY_LOCAL_MACHINE, installed_sdb_reg_key, 0, KEY_WRITE, &hroot);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }

    res = RegDeleteKeyW(hroot, guid_str);
    RegCloseKey(hroot);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SdbResolveDatabase(HSDB hsdb, const GUID *guid, LPDWORD db_type, LPWSTR path, DWORD path_len)
{
    WCHAR guid_str[64];
    HKEY hroot, hkey;
    DWORD type = 0, cb;
    LONG res;

    if (!guid || !path || !path_len)
        return FALSE;

    if (SdbIsStandardDatabase(guid, db_type, path, path_len))
        return TRUE;

    if (!SdbGUIDToString(guid, guid_str, ARRAY_SIZE(guid_str)))
        return FALSE;

    res = RegOpenKeyExW(HKEY_LOCAL_MACHINE, installed_sdb_reg_key, 0, KEY_READ, &hroot);
    if (res != ERROR_SUCCESS)
        return FALSE;

    res = RegOpenKeyExW(hroot, guid_str, 0, KEY_READ, &hkey);
    RegCloseKey(hroot);
    if (res != ERROR_SUCCESS)
        return FALSE;

    cb = path_len * sizeof(WCHAR);
    res = RegQueryValueExW(hkey, L"DatabasePath", NULL, &type, (LPBYTE)path, &cb);
    if (res == ERROR_SUCCESS && db_type)
    {
        DWORD val = 0, vcb = sizeof(val);
        if (RegQueryValueExW(hkey, L"DatabaseType", NULL, NULL, (LPBYTE)&val, &vcb) == ERROR_SUCCESS)
            *db_type = val;
    }
    RegCloseKey(hkey);
    return res == ERROR_SUCCESS;
}

PDB WINAPI SdbOpenDbFromGuid(HSDB hsdb, const GUID *guid, DWORD flags, LPDWORD db_type)
{
    WCHAR path[MAX_PATH];

    if (!guid)
        return NULL;

    if (!SdbResolveDatabase(hsdb, guid, db_type, path, ARRAY_SIZE(path)))
        return NULL;

    return SdbOpenDatabase(path, DOS_PATH);
}

BOOL WINAPI SdbGetNthUserSdb(HSDB hsdb, LPCWSTR exe_path, BOOL machine, DWORD index, GUID *guid)
{
    HKEY hroot = machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    HKEY hkey;
    WCHAR val_name[64];
    DWORD name_len = ARRAY_SIZE(val_name);
    LONG res;

    if (!guid)
        return FALSE;

    res = RegOpenKeyExW(hroot, custom_sdb_reg_key, 0, KEY_READ, &hkey);
    if (res != ERROR_SUCCESS)
        return FALSE;

    res = RegEnumValueW(hkey, index, val_name, &name_len, NULL, NULL, NULL, NULL);
    RegCloseKey(hkey);
    if (res != ERROR_SUCCESS)
        return FALSE;

    return SdbGUIDFromString(val_name, guid);
}

/* File image type and file attributes */
DWORD WINAPI SdbGetFileImageTypeEx(HANDLE hfile, LPCWSTR path, DWORD flags, PVOID reserved)
{
    HANDLE f = hfile;
    BOOL own = FALSE;
    BYTE hdr[512];
    DWORD read_bytes = 0;
    IMAGE_DOS_HEADER *dos;
    DWORD pe_sig = 0;
    IMAGE_FILE_HEADER coff;
    LARGE_INTEGER pos;

    if (f == INVALID_HANDLE_VALUE || !f)
    {
        if (!path || !*path)
            return IMAGE_TYPE_NONE;
        f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f == INVALID_HANDLE_VALUE)
            return IMAGE_TYPE_NONE;
        own = TRUE;
    }

    pos.QuadPart = 0;
    SetFilePointerEx(f, pos, NULL, FILE_BEGIN);
    if (!ReadFile(f, hdr, sizeof(hdr), &read_bytes, NULL) || read_bytes < sizeof(IMAGE_DOS_HEADER))
    {
        if (own) CloseHandle(f);
        return IMAGE_TYPE_NONE;
    }

    dos = (IMAGE_DOS_HEADER *)hdr;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
    {
        if (own) CloseHandle(f);
        return IMAGE_TYPE_NONE;
    }

    pos.QuadPart = dos->e_lfanew;
    if (SetFilePointerEx(f, pos, NULL, FILE_BEGIN) &&
        ReadFile(f, &pe_sig, sizeof(pe_sig), &read_bytes, NULL) && read_bytes == sizeof(pe_sig))
    {
        if (pe_sig == IMAGE_NT_SIGNATURE &&
            ReadFile(f, &coff, sizeof(coff), &read_bytes, NULL) && read_bytes == sizeof(coff))
        {
            if (own) CloseHandle(f);
            if (coff.Machine == IMAGE_FILE_MACHINE_AMD64 || coff.Machine == IMAGE_FILE_MACHINE_ARM64)
                return IMAGE_TYPE_WIN64;
            return IMAGE_TYPE_WIN32;
        }
        if ((pe_sig & 0xFFFF) == IMAGE_OS2_SIGNATURE)
        {
            if (own) CloseHandle(f);
            return IMAGE_TYPE_WIN16;
        }
    }

    if (own) CloseHandle(f);
    return IMAGE_TYPE_DOS;
}

DWORD WINAPI SdbGetFileImageType(LPCWSTR path, DWORD flags)
{
    return SdbGetFileImageTypeEx(INVALID_HANDLE_VALUE, path, flags, NULL);
}

DWORD WINAPI SdbGetImageType(PVOID file_info)
{
    if (!file_info)
        return IMAGE_TYPE_NONE;
    return *(DWORD *)file_info;
}

BOOL WINAPI SdbSetImageType(PVOID file_info, DWORD image_type)
{
    if (!file_info)
        return FALSE;
    *(DWORD *)file_info = image_type;
    return TRUE;
}

BOOL WINAPI SdbGetFileAttributes(LPCWSTR path, PATTRINFO *attr_info, LPDWORD attr_count)
{
    WIN32_FILE_ATTRIBUTE_DATA fad;
    PATTRINFO attrs;
    DWORD img_type;

    TRACE("(%s, %p, %p)\n", debugstr_w(path), attr_info, attr_count);

    if (!path || !attr_info || !attr_count)
        return FALSE;

    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad))
        return FALSE;

    attrs = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 4 * sizeof(ATTRINFO));
    if (!attrs)
        return FALSE;

    /* 0: TAG_SIZE */
    attrs[0].type = TAG_SIZE;
    attrs[0].flags = ATTRIBUTE_AVAILABLE;
    attrs[0].u.dw_val = fad.nFileSizeLow;

    /* 1: TAG_MODTIME */
    attrs[1].type = TAG_MODTIME;
    attrs[1].flags = ATTRIBUTE_AVAILABLE;
    attrs[1].u.qw_val = ((ULONGLONG)fad.ftLastWriteTime.dwHighDateTime << 32) |
                         fad.ftLastWriteTime.dwLowDateTime;

    /* 2: TAG_MODULE_TYPE */
    img_type = SdbGetFileImageType(path, 0);
    attrs[2].type = TAG_MODULE_TYPE;
    attrs[2].flags = ATTRIBUTE_AVAILABLE;
    attrs[2].u.dw_val = img_type;

    /* 3: TAG_NAME (basename) */
    {
        LPCWSTR base = wcsrchr(path, '\\');
        base = base ? base + 1 : path;
        attrs[3].type = TAG_NAME;
        attrs[3].flags = ATTRIBUTE_AVAILABLE;
        attrs[3].u.str_val = SdbStringDuplicate(base);
    }

    *attr_info = attrs;
    *attr_count = 4;
    return TRUE;
}

BOOL WINAPI SdbFreeFileAttributes(PATTRINFO attr_info)
{
    if (!attr_info)
        return FALSE;
    /* Free any allocated string attribute (index 3 in our structure) */
    if (GETTAGTYPE(attr_info[3].type) == TAG_TYPE_STRINGREF ||
        GETTAGTYPE(attr_info[3].type) == TAG_TYPE_STRING)
        HeapFree(GetProcessHeap(), 0, attr_info[3].u.str_val);
    HeapFree(GetProcessHeap(), 0, attr_info);
    return TRUE;
}

BOOL WINAPI SdbFormatAttribute(PATTRINFO attr, LPWSTR buf, DWORD buf_len)
{
    LPCWSTR tag_name;

    if (!attr || !buf || !buf_len)
        return FALSE;

    tag_name = SdbTagToString(attr->type);
    switch (GETTAGTYPE(attr->type))
    {
    case TAG_TYPE_DWORD:
        swprintf(buf, buf_len, L"%s=\"0x%lx\"", tag_name, attr->u.dw_val);
        return TRUE;
    case TAG_TYPE_QWORD:
        swprintf(buf, buf_len, L"%s=\"0x%I64x\"", tag_name, attr->u.qw_val);
        return TRUE;
    case TAG_TYPE_STRINGREF:
    case TAG_TYPE_STRING:
        swprintf(buf, buf_len, L"%s=\"%s\"", tag_name, attr->u.str_val ? attr->u.str_val : L"");
        return TRUE;
    default:
        swprintf(buf, buf_len, L"%s=\"\"", tag_name);
        return TRUE;
    }
}

PVOID WINAPI SdbGetFileInfo(HSDB hsdb, LPCWSTR path, HANDLE hfile, PVOID reserved1,
                            DWORD reserved2, DWORD flags, PVOID reserved3,
                            PVOID reserved4, PVOID reserved5)
{
    DWORD *info;

    TRACE("(%p, %s, %p, %#lx)\n", hsdb, debugstr_w(path), hfile, flags);

    info = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(DWORD) * 4);
    if (!info)
        return NULL;

    info[0] = SdbGetFileImageTypeEx(hfile, path, flags, NULL);
    return info;
}

void WINAPI SdbFreeFileInfo(PVOID file_info)
{
    HeapFree(GetProcessHeap(), 0, file_info);
}

BOOL WINAPI SdbGrabMatchingInfo(LPCWSTR path, DWORD flags, LPCWSTR xml_file)
{
    TRACE("(%s, %#lx, %s)\n", debugstr_w(path), flags, debugstr_w(xml_file));
    if (!path || !xml_file)
        return FALSE;
    return TRUE;
}

BOOL WINAPI SdbGrabMatchingInfoEx(LPCWSTR path, DWORD flags, LPCWSTR xml_file,
                                  PVOID callback, PVOID context)
{
    TRACE("(%s, %#lx, %s, %p, %p)\n", debugstr_w(path), flags, debugstr_w(xml_file), callback, context);
    if (!path || !xml_file)
        return FALSE;
    return TRUE;
}
