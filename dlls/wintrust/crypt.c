/*
 * WinTrust Cryptography functions
 *
 * Copyright 2006 James Hawkins
 * Copyright 2000-2002 Stuart Caie
 * Copyright 2002 Patrik Stridvall
 * Copyright 2003 Greg Turner
 * Copyright 2008 Juan Lang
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
#include "windef.h"
#include "winbase.h"
#include "wintrust.h"
#include "winver.h"
#include "mscat.h"
#include "mssip.h"
#include "imagehlp.h"
#include "winternl.h"
#include "wintrust_priv.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintrust);

#define CATADMIN_MAGIC 0x43415441 /* 'CATA' */
#define CRYPTCAT_MAGIC 0x43415443 /* 'CATC' */
#define CATINFO_MAGIC  0x43415449 /* 'CATI' */
#define CATADMIN_HASH_BUF_SIZE (128 * 1024)

struct cryptcat
{
    DWORD     magic;
    HCRYPTMSG msg;
    DWORD     encoding;
    CTL_INFO *inner;
    DWORD     inner_len;
    GUID      subject;
    DWORD     attr_count;
    CRYPTCATATTRIBUTE *attr;
};

struct catadmin
{
    DWORD magic;
    WCHAR path[MAX_PATH];
    HANDLE find;
    ALG_ID alg;
    const WCHAR *providerName;
    DWORD providerType;
};

struct catinfo
{
    DWORD magic;
    WCHAR file[MAX_PATH];
    DWORD enum_index;
};

struct cat_file_hash
{
    BYTE hash[32];
    BYTE hash_len;
};

struct cat_file_entry
{
    WCHAR *name;
    WCHAR *full_path;
    FILETIME mtime;
    DWORD size_low;
    DWORD size_high;
    BOOL seen;
    BOOL indexed;
    struct cat_file_hash *hashes;
    DWORD hash_count;
    DWORD hash_cap;
};

struct cat_hash_entry
{
    BYTE  hash[32];
    BYTE  hash_len;
    DWORD cat_idx;
    int   next;
};

struct catroot_cache
{
    struct catroot_cache *next;
    WCHAR path[MAX_PATH];
    BOOL valid;
    struct cat_file_entry *files;
    DWORD file_count;
    DWORD file_cap;
    int *buckets;
    DWORD bucket_count;
    struct cat_hash_entry *entries;
    DWORD entry_count;
    DWORD entry_cap;
};

static CRITICAL_SECTION catroot_cache_cs;
static CRITICAL_SECTION_DEBUG catroot_cache_cs_debug =
{
    0, 0, &catroot_cache_cs,
    { &catroot_cache_cs_debug.ProcessLocksList, &catroot_cache_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": catroot_cache_cs") }
};
static CRITICAL_SECTION catroot_cache_cs = { &catroot_cache_cs_debug, -1, 0, 0, 0, 0 };
static struct catroot_cache *catroot_caches;

static DWORD cat_hash_bucket(const BYTE *hash, BYTE hash_len, DWORD bucket_count)
{
    DWORD h;

    memcpy(&h, hash, sizeof(h));
    h ^= (DWORD)hash_len * 0x9e3779b9u;
    return h & (bucket_count - 1);
}

static void cat_file_entry_free(struct cat_file_entry *entry)
{
    free(entry->name);
    free(entry->full_path);
    free(entry->hashes);
    memset(entry, 0, sizeof(*entry));
}

static void catroot_cache_free_index(struct catroot_cache *cache)
{
    free(cache->buckets);
    cache->buckets = NULL;
    cache->bucket_count = 0;

    free(cache->entries);
    cache->entries = NULL;
    cache->entry_count = 0;
    cache->entry_cap = 0;
}

static void catroot_cache_clear(struct catroot_cache *cache)
{
    DWORD i;

    for (i = 0; i < cache->file_count; i++)
        cat_file_entry_free(&cache->files[i]);
    free(cache->files);
    cache->files = NULL;
    cache->file_count = 0;
    cache->file_cap = 0;

    catroot_cache_free_index(cache);
    cache->valid = FALSE;
}

static void catroot_cache_invalidate(const WCHAR *path)
{
    struct catroot_cache *cache;

    EnterCriticalSection(&catroot_cache_cs);
    for (cache = catroot_caches; cache; cache = cache->next)
    {
        if (!wcsicmp(cache->path, path))
        {
            DWORD i;
            for (i = 0; i < cache->file_count; i++)
                cache->files[i].indexed = FALSE;
            cache->valid = FALSE;
            break;
        }
    }
    LeaveCriticalSection(&catroot_cache_cs);
}

static BOOL catroot_cache_rehash(struct catroot_cache *cache, DWORD new_bucket_count)
{
    int *new_buckets;
    DWORD i;

    if (!(new_buckets = malloc(new_bucket_count * sizeof(*new_buckets))))
        return FALSE;

    for (i = 0; i < new_bucket_count; i++)
        new_buckets[i] = -1;

    for (i = 0; i < cache->entry_count; i++)
    {
        DWORD idx = cat_hash_bucket(cache->entries[i].hash, cache->entries[i].hash_len, new_bucket_count);
        cache->entries[i].next = new_buckets[idx];
        new_buckets[idx] = (int)i;
    }

    free(cache->buckets);
    cache->buckets = new_buckets;
    cache->bucket_count = new_bucket_count;
    return TRUE;
}

static BOOL catroot_cache_add_hash(struct catroot_cache *cache, const BYTE *hash,
                                   DWORD hash_len, DWORD cat_idx)
{
    DWORD idx;
    int cur;
    struct cat_hash_entry *entry;

    if (hash_len != 20 && hash_len != 32)
        return FALSE;

    if (!cache->bucket_count || cache->entry_count >= cache->bucket_count)
    {
        DWORD new_count = cache->bucket_count ? cache->bucket_count * 2 : 256;
        if (!catroot_cache_rehash(cache, new_count))
            return FALSE;
    }

    idx = cat_hash_bucket(hash, (BYTE)hash_len, cache->bucket_count);
    for (cur = cache->buckets[idx]; cur != -1; cur = cache->entries[cur].next)
    {
        entry = &cache->entries[cur];
        if (entry->cat_idx == cat_idx && entry->hash_len == hash_len &&
            !memcmp(entry->hash, hash, hash_len))
            return TRUE;
    }

    if (cache->entry_count == cache->entry_cap)
    {
        DWORD new_cap = cache->entry_cap ? cache->entry_cap * 2 : 256;
        struct cat_hash_entry *new_entries = realloc(cache->entries, new_cap * sizeof(*new_entries));
        if (!new_entries)
            return FALSE;
        cache->entries = new_entries;
        cache->entry_cap = new_cap;
    }

    entry = &cache->entries[cache->entry_count];
    memcpy(entry->hash, hash, hash_len);
    entry->hash_len = (BYTE)hash_len;
    entry->cat_idx = cat_idx;
    entry->next = cache->buckets[idx];
    cache->buckets[idx] = (int)cache->entry_count;
    cache->entry_count++;
    return TRUE;
}

static BOOL catroot_file_add_hash(struct cat_file_entry *file_entry, const BYTE *hash, DWORD hash_len)
{
    if (hash_len != 20 && hash_len != 32)
        return TRUE;

    if (file_entry->hash_count == file_entry->hash_cap)
    {
        DWORD new_cap = file_entry->hash_cap ? file_entry->hash_cap * 2 : 32;
        struct cat_file_hash *new_hashes = realloc(file_entry->hashes, new_cap * sizeof(*new_hashes));
        if (!new_hashes)
            return FALSE;
        file_entry->hashes = new_hashes;
        file_entry->hash_cap = new_cap;
    }

    memcpy(file_entry->hashes[file_entry->hash_count].hash, hash, hash_len);
    file_entry->hashes[file_entry->hash_count].hash_len = (BYTE)hash_len;
    file_entry->hash_count++;
    return TRUE;
}

static BOOL catroot_index_file(struct cat_file_entry *file_entry, const WIN32_FIND_DATAW *find_data,
                               HCRYPTPROV prov)
{
    static const DWORD encoding = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
    BY_HANDLE_FILE_INFORMATION bhfi_before, bhfi_after;
    HANDLE file;
    HCRYPTMSG hmsg = NULL;
    BYTE *buffer = NULL, *content = NULL;
    CTL_INFO *ctl = NULL;
    DWORD size, bytes_read, oid_size, content_size, ctl_size, i, j;
    BOOL ok = TRUE;
    char oid_buf[64];

    file_entry->hash_count = 0;
    file_entry->indexed = FALSE;

    file = CreateFileW(file_entry->full_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    if (!GetFileInformationByHandle(file, &bhfi_before) ||
        bhfi_before.nFileSizeHigh || !bhfi_before.nFileSizeLow)
    {
        CloseHandle(file);
        return FALSE;
    }
    size = bhfi_before.nFileSizeLow;
    if (!(buffer = malloc(size)))
    {
        CloseHandle(file);
        return FALSE;
    }
    if (!ReadFile(file, buffer, size, &bytes_read, NULL) || bytes_read != size ||
        !GetFileInformationByHandle(file, &bhfi_after) ||
        bhfi_after.ftLastWriteTime.dwLowDateTime != find_data->ftLastWriteTime.dwLowDateTime ||
        bhfi_after.ftLastWriteTime.dwHighDateTime != find_data->ftLastWriteTime.dwHighDateTime ||
        bhfi_after.nFileSizeLow != find_data->nFileSizeLow ||
        bhfi_after.nFileSizeHigh != find_data->nFileSizeHigh)
    {
        free(buffer);
        CloseHandle(file);
        return FALSE;
    }
    CloseHandle(file);

    if (!(hmsg = CryptMsgOpenToDecode(encoding, 0, 0, prov, NULL, NULL)))
    {
        free(buffer);
        return FALSE;
    }
    if (!CryptMsgUpdate(hmsg, buffer, bytes_read, TRUE))
    {
        free(buffer);
        CryptMsgClose(hmsg);
        return FALSE;
    }
    free(buffer);

    oid_size = sizeof(oid_buf);
    if (!CryptMsgGetParam(hmsg, CMSG_INNER_CONTENT_TYPE_PARAM, 0, oid_buf, &oid_size) ||
        strcmp(oid_buf, szOID_CTL))
        goto done;

    if (!CryptMsgGetParam(hmsg, CMSG_CONTENT_PARAM, 0, NULL, &content_size) || !content_size)
        goto done;
    if (!(content = malloc(content_size)))
    {
        ok = FALSE;
        goto done;
    }
    if (!CryptMsgGetParam(hmsg, CMSG_CONTENT_PARAM, 0, content, &content_size))
    {
        ok = FALSE;
        goto done;
    }

    ctl_size = 0;
    if (!CryptDecodeObjectEx(encoding, szOID_CTL, content, content_size,
                             CRYPT_DECODE_ALLOC_FLAG | CRYPT_DECODE_NOCOPY_FLAG,
                             NULL, &ctl, &ctl_size) || !ctl)
    {
        DWORD err = GetLastError();
        if (err == ERROR_OUTOFMEMORY || err == ERROR_NOT_ENOUGH_MEMORY)
            ok = FALSE;
        goto done;
    }

    for (i = 0; ok && i < ctl->cCTLEntry; i++)
    {
        CTL_ENTRY *entry = &ctl->rgCTLEntry[i];

        for (j = 0; ok && j < entry->cAttribute; j++)
        {
            CRYPT_ATTRIBUTE *attr = &entry->rgAttribute[j];

            if (attr->cValue == 1 && attr->pszObjId &&
                !strcmp(attr->pszObjId, SPC_INDIRECT_DATA_OBJID))
            {
                BYTE stack_buf[512];
                SPC_INDIRECT_DATA_CONTENT *indirect = (SPC_INDIRECT_DATA_CONTENT *)stack_buf;
                DWORD ind_size = sizeof(stack_buf);
                BOOL allocated = FALSE;
                BOOL decoded;

                decoded = CryptDecodeObjectEx(encoding, SPC_INDIRECT_DATA_OBJID,
                                              attr->rgValue->pbData, attr->rgValue->cbData,
                                              CRYPT_DECODE_NOCOPY_FLAG, NULL, indirect, &ind_size);
                if (!decoded && GetLastError() == ERROR_MORE_DATA)
                {
                    indirect = NULL;
                    ind_size = 0;
                    decoded = CryptDecodeObjectEx(encoding, SPC_INDIRECT_DATA_OBJID,
                                                  attr->rgValue->pbData, attr->rgValue->cbData,
                                                  CRYPT_DECODE_ALLOC_FLAG | CRYPT_DECODE_NOCOPY_FLAG,
                                                  NULL, &indirect, &ind_size);
                    allocated = decoded;
                    if (!decoded)
                    {
                        DWORD err = GetLastError();
                        if (err == ERROR_OUTOFMEMORY || err == ERROR_NOT_ENOUGH_MEMORY)
                            ok = FALSE;
                    }
                }
                if (decoded && indirect && indirect->Digest.pbData &&
                    (indirect->Digest.cbData == 20 || indirect->Digest.cbData == 32))
                {
                    if (!catroot_file_add_hash(file_entry, indirect->Digest.pbData,
                                               indirect->Digest.cbData))
                        ok = FALSE;
                }
                if (allocated)
                    LocalFree(indirect);
            }
        }
    }

done:
    LocalFree(ctl);
    free(content);
    CryptMsgClose(hmsg);
    if (!ok)
    {
        file_entry->hash_count = 0;
        return FALSE;
    }
    file_entry->mtime = find_data->ftLastWriteTime;
    file_entry->size_low = find_data->nFileSizeLow;
    file_entry->size_high = find_data->nFileSizeHigh;
    file_entry->indexed = TRUE;
    return TRUE;
}

static BOOL catroot_cache_rebuild_index(struct catroot_cache *cache)
{
    DWORD i, j;

    catroot_cache_free_index(cache);
    for (i = 0; i < cache->file_count; i++)
    {
        const struct cat_file_entry *file_entry = &cache->files[i];
        for (j = 0; j < file_entry->hash_count; j++)
        {
            if (!catroot_cache_add_hash(cache, file_entry->hashes[j].hash,
                                        file_entry->hashes[j].hash_len, i))
                return FALSE;
        }
    }
    return TRUE;
}

static struct catroot_cache *catroot_cache_get_or_build(const WCHAR *catroot_path)
{
    static const WCHAR slashW[] = {'\\',0};
    static const WCHAR globW[]  = {'\\','*','.','c','a','t',0};
    WIN32_FILE_ATTRIBUTE_DATA fad;
    WIN32_FIND_DATAW data;
    struct catroot_cache *cache;
    HANDLE find;
    HCRYPTPROV prov;
    WCHAR *pattern;
    DWORD path_len, i;
    BOOL dirty = FALSE, had_error = FALSE, enum_complete = TRUE;

    for (cache = catroot_caches; cache; cache = cache->next)
    {
        if (!wcsicmp(cache->path, catroot_path))
            break;
    }

    if (!GetFileAttributesExW(catroot_path, GetFileExInfoStandard, &fad))
    {
        if (cache)
            catroot_cache_clear(cache);
        return NULL;
    }

    if (!cache)
    {
        if (!(cache = calloc(1, sizeof(*cache))))
            return NULL;
        lstrcpynW(cache->path, catroot_path, ARRAY_SIZE(cache->path));
        cache->next = catroot_caches;
        catroot_caches = cache;
    }

    path_len = lstrlenW(catroot_path);
    if (!(pattern = malloc(path_len * sizeof(WCHAR) + sizeof(globW))))
    {
        cache->valid = FALSE;
        return NULL;
    }
    lstrcpyW(pattern, catroot_path);
    lstrcatW(pattern, globW);

    for (i = 0; i < cache->file_count; i++)
        cache->files[i].seen = FALSE;

    prov = WINTRUST_GetDefaultProv(PROV_RSA_FULL);
    find = FindFirstFileW(pattern, &data);
    free(pattern);

    if (find == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
        {
            cache->valid = FALSE;
            return NULL;
        }
    }
    else
    {
        do
        {
            struct cat_file_entry *entry = NULL;

            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                continue;

            for (i = 0; i < cache->file_count; i++)
            {
                if (!wcsicmp(cache->files[i].name, data.cFileName))
                {
                    entry = &cache->files[i];
                    break;
                }
            }

            if (entry)
            {
                entry->seen = TRUE;
                if (entry->indexed &&
                    entry->mtime.dwLowDateTime == data.ftLastWriteTime.dwLowDateTime &&
                    entry->mtime.dwHighDateTime == data.ftLastWriteTime.dwHighDateTime &&
                    entry->size_low == data.nFileSizeLow &&
                    entry->size_high == data.nFileSizeHigh)
                    continue;

                dirty = TRUE;
                if (!catroot_index_file(entry, &data, prov))
                    had_error = TRUE;
            }
            else
            {
                WCHAR *name, *full_path;
                DWORD name_len = lstrlenW(data.cFileName);
                DWORD full_len = path_len + name_len + 2;

                dirty = TRUE;
                if (cache->file_count == cache->file_cap)
                {
                    DWORD new_cap = cache->file_cap ? cache->file_cap * 2 : 32;
                    struct cat_file_entry *new_files = realloc(cache->files, new_cap * sizeof(*new_files));
                    if (!new_files)
                    {
                        had_error = TRUE;
                        continue;
                    }
                    cache->files = new_files;
                    cache->file_cap = new_cap;
                }

                name = malloc((name_len + 1) * sizeof(WCHAR));
                full_path = malloc(full_len * sizeof(WCHAR));
                if (!name || !full_path)
                {
                    free(name);
                    free(full_path);
                    had_error = TRUE;
                    continue;
                }
                lstrcpyW(name, data.cFileName);
                lstrcpyW(full_path, catroot_path);
                lstrcatW(full_path, slashW);
                lstrcatW(full_path, data.cFileName);

                entry = &cache->files[cache->file_count++];
                memset(entry, 0, sizeof(*entry));
                entry->name = name;
                entry->full_path = full_path;
                entry->seen = TRUE;

                if (!catroot_index_file(entry, &data, prov))
                    had_error = TRUE;
            }
        } while (FindNextFileW(find, &data));
        if (GetLastError() != ERROR_NO_MORE_FILES)
        {
            enum_complete = FALSE;
            had_error = TRUE;
        }
        FindClose(find);
    }

    if (enum_complete)
    {
        for (i = 0; i < cache->file_count; )
        {
            if (!cache->files[i].seen)
            {
                cat_file_entry_free(&cache->files[i]);
                if (i + 1 < cache->file_count)
                    memmove(&cache->files[i], &cache->files[i + 1],
                            (cache->file_count - i - 1) * sizeof(*cache->files));
                cache->file_count--;
                dirty = TRUE;
            }
            else
                i++;
        }
    }

    if (dirty || !cache->valid)
    {
        if (!catroot_cache_rebuild_index(cache))
            had_error = TRUE;
    }

    cache->valid = !had_error;
    return cache;
}

static HCATINFO create_catinfo(const WCHAR *filename, DWORD enum_index)
{
    struct catinfo *ci;

    if (!(ci = malloc(sizeof(*ci))))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    lstrcpynW(ci->file, filename, ARRAY_SIZE(ci->file));
    ci->magic = CATINFO_MAGIC;
    ci->enum_index = enum_index;
    return ci;
}

/***********************************************************************
 *      CryptCATAdminAcquireContext (WINTRUST.@)
 *
 * Get a catalog administrator context handle.
 *
 * PARAMS
 *   catAdmin  [O] Pointer to the context handle.
 *   sys       [I] Pointer to a GUID for the needed subsystem.
 *   dwFlags   [I] Reserved.
 *
 * RETURNS
 *   Success: TRUE. catAdmin contains the context handle.
 *   Failure: FALSE.
 *
 */
BOOL WINAPI CryptCATAdminAcquireContext(HCATADMIN *catAdmin,
                                        const GUID *sys, DWORD dwFlags)
{
    TRACE("%p %s %lx\n", catAdmin, debugstr_guid(sys), dwFlags);
    return CryptCATAdminAcquireContext2(catAdmin, sys, NULL, NULL, dwFlags);
}

/***********************************************************************
 *             CryptCATAdminAcquireContext2 (WINTRUST.@)
 * Get a catalog administrator context handle.
 *
 * PARAMS
 *   catAdmin  [O] Pointer to the context handle.
 *   sys       [I] Pointer to a GUID for the needed subsystem.
 *   algorithm [I] String of hashing algorithm to use for catalog (SHA1/SHA256).
 *   policy    [I] Pointer to policy structure for checking strong signatures.
 *   dwFlags   [I] Reserved.
 *
 * RETURNS
 *   Success: TRUE. catAdmin contains the context handle.
 *   Failure: FALSE.
 *
 */
BOOL WINAPI CryptCATAdminAcquireContext2(HCATADMIN *catAdmin, const GUID *sys, const WCHAR *algorithm,
                                         const CERT_STRONG_SIGN_PARA *policy, DWORD dwFlags)
{
    static const WCHAR catroot[] =
        {'\\','c','a','t','r','o','o','t',0};
    static const WCHAR fmt[] =
        {'%','s','\\','{','%','0','8','x','-','%','0','4','x','-','%','0',
         '4','x','-','%','0','2','x','%','0','2','x','-','%','0','2','x',
         '%','0','2','x','%','0','2','x','%','0','2','x','%','0','2','x',
         '%','0','2','x','}',0};
    static const GUID defsys =
        {0x127d0a1d,0x4ef2,0x11d1,{0x86,0x08,0x00,0xc0,0x4f,0xc2,0x95,0xee}};

    WCHAR catroot_dir[MAX_PATH];
    struct catadmin *ca;
    ALG_ID alg;
    const WCHAR *providerName;
    DWORD providerType;

    TRACE("%p %s %s %p %lx\n", catAdmin, debugstr_guid(sys), debugstr_w(algorithm), policy, dwFlags);

    if (!catAdmin || dwFlags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (policy != NULL)
        FIXME("strong policy parameter is unimplemented\n");

    if (algorithm == NULL || wcscmp(algorithm, BCRYPT_SHA1_ALGORITHM) == 0)
    {
        alg = CALG_SHA1;
        providerName = MS_DEF_PROV_W;
        providerType = PROV_RSA_FULL;
    }
    else if (wcscmp(algorithm, BCRYPT_SHA256_ALGORITHM) == 0)
    {
        alg = CALG_SHA_256;
        providerName = MS_ENH_RSA_AES_PROV_W;
        providerType = PROV_RSA_AES;
    }
    else
    {
        SetLastError(NTE_BAD_ALGID);
        return FALSE;
    }

    if (!(ca = malloc(sizeof(*ca))))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    ca->alg = alg;
    ca->providerName = providerName;
    ca->providerType = providerType;

    GetSystemDirectoryW(catroot_dir, MAX_PATH);
    lstrcatW(catroot_dir, catroot);

    /* create the directory if it doesn't exist */
    CreateDirectoryW(catroot_dir, NULL);

    if (!sys) sys = &defsys;
    swprintf(ca->path, ARRAY_SIZE(ca->path), fmt, catroot_dir, sys->Data1, sys->Data2,
             sys->Data3, sys->Data4[0], sys->Data4[1], sys->Data4[2],
             sys->Data4[3], sys->Data4[4], sys->Data4[5], sys->Data4[6],
             sys->Data4[7]);

    /* create the directory if it doesn't exist */
    CreateDirectoryW(ca->path, NULL);

    ca->magic = CATADMIN_MAGIC;
    ca->find = INVALID_HANDLE_VALUE;

    *catAdmin = ca;
    return TRUE;
}

/***********************************************************************
 *             CryptCATAdminAddCatalog (WINTRUST.@)
 */
HCATINFO WINAPI CryptCATAdminAddCatalog(HCATADMIN catAdmin, PWSTR catalogFile,
                                        PWSTR selectBaseName, DWORD flags)
{
    static const WCHAR slashW[] = {'\\',0};
    struct catadmin *ca = catAdmin;
    struct catinfo *ci;
    WCHAR *target;
    DWORD len;

    TRACE("%p %s %s %ld\n", catAdmin, debugstr_w(catalogFile),
          debugstr_w(selectBaseName), flags);

    if (!selectBaseName)
    {
        FIXME("NULL basename not handled\n");
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (!ca || ca->magic != CATADMIN_MAGIC || !catalogFile || flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    len = lstrlenW(ca->path) + lstrlenW(selectBaseName) + 2;
    if (!(target = malloc(len * sizeof(WCHAR))))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    lstrcpyW(target, ca->path);
    lstrcatW(target, slashW);
    lstrcatW(target, selectBaseName);

    {
        DWORD old_attr = GetFileAttributesW(target);
        BOOL cleared = FALSE;

        if (old_attr != INVALID_FILE_ATTRIBUTES &&
            (old_attr & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)))
        {
            SetFileAttributesW(target, FILE_ATTRIBUTE_NORMAL);
            cleared = TRUE;
        }
        if (!CopyFileW(catalogFile, target, FALSE))
        {
            DWORD err = GetLastError();
            if (cleared) SetFileAttributesW(target, old_attr);
            SetLastError(err);
            free(target);
            return NULL;
        }
    }
    SetFileAttributesW(target, FILE_ATTRIBUTE_SYSTEM);
    catroot_cache_invalidate(ca->path);

    if (!(ci = create_catinfo(target, 0)))
    {
        free(target);
        return NULL;
    }

    free(target);
    return ci;
}

static BOOL pe_image_hash( HANDLE file, HCRYPTHASH hash )
{
    UINT32 size, offset, file_size, sig_pos;
    HANDLE mapping;
    BYTE *view = NULL;
    IMAGE_NT_HEADERS *nt;
    BOOL ret = FALSE;

    if ((file_size = GetFileSize( file, NULL )) == INVALID_FILE_SIZE) return FALSE;

    if (!(mapping = CreateFileMappingW( file, NULL, PAGE_READONLY, 0, 0, NULL )))
        return FALSE;

    if (!(view = MapViewOfFile( mapping, FILE_MAP_READ, 0, 0, 0 )) || !(nt = ImageNtHeader( view ))) goto done;

    if (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        const IMAGE_NT_HEADERS64 *nt64 = (const IMAGE_NT_HEADERS64 *)nt;

        /* offset from start of file to checksum */
        offset = (BYTE *)&nt64->OptionalHeader.CheckSum - view;

        /* area between checksum and security directory entry */
        size = FIELD_OFFSET( IMAGE_OPTIONAL_HEADER64, DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY] ) -
               FIELD_OFFSET( IMAGE_OPTIONAL_HEADER64, Subsystem );

        if (nt64->OptionalHeader.NumberOfRvaAndSizes < IMAGE_FILE_SECURITY_DIRECTORY + 1) goto done;
        sig_pos = nt64->OptionalHeader.DataDirectory[IMAGE_FILE_SECURITY_DIRECTORY].VirtualAddress;
    }
    else if (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        const IMAGE_NT_HEADERS32 *nt32 = (const IMAGE_NT_HEADERS32 *)nt;

        /* offset from start of file to checksum */
        offset = (BYTE *)&nt32->OptionalHeader.CheckSum - view;

        /* area between checksum and security directory entry */
        size = FIELD_OFFSET( IMAGE_OPTIONAL_HEADER32, DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY] ) -
               FIELD_OFFSET( IMAGE_OPTIONAL_HEADER32, Subsystem );

        if (nt32->OptionalHeader.NumberOfRvaAndSizes < IMAGE_FILE_SECURITY_DIRECTORY + 1) goto done;
        sig_pos = nt32->OptionalHeader.DataDirectory[IMAGE_FILE_SECURITY_DIRECTORY].VirtualAddress;
    }
    else goto done;

    if (!CryptHashData( hash, view, offset, 0 )) goto done;
    offset += sizeof(DWORD); /* skip checksum */
    if (!CryptHashData( hash, view + offset, size, 0 )) goto done;

    offset += size + sizeof(IMAGE_DATA_DIRECTORY); /* skip security entry */
    if (offset > file_size) goto done;
    if (sig_pos)
    {
        if (sig_pos < offset) goto done;
        if (sig_pos > file_size) goto done;
        size = sig_pos - offset; /* exclude signature */
    }
    else size = file_size - offset;

    if (!CryptHashData( hash, view + offset, size, 0 )) goto done;
    ret = TRUE;

    if (!sig_pos && (size = file_size % 8))
    {
        static const BYTE pad[7];
        ret = CryptHashData( hash, pad, 8 - size, 0 );
    }

done:
    if (view) UnmapViewOfFile( view );
    CloseHandle( mapping );
    return ret;
}

static BOOL catadmin_calc_hash_from_filehandle(HCATADMIN catAdmin, HANDLE hFile, DWORD *pcbHash,
                                               BYTE *pbHash, DWORD dwFlags)
{
    BOOL ret = FALSE;
    struct catadmin *ca = catAdmin;
    ALG_ID alg = CALG_SHA1;
    const WCHAR *providerName = MS_DEF_PROV_W;
    DWORD providerType = PROV_RSA_FULL;
    DWORD hashLength;

    if (!hFile || !pcbHash || dwFlags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (ca)
    {
        alg = ca->alg;
        providerName = ca->providerName;
        providerType = ca->providerType;
    }

    switch (alg)
    {
        case CALG_SHA1:
            hashLength = 20;
            break;
        case CALG_SHA_256:
            hashLength = 32;
            break;
        default:
            FIXME("unsupported algorithm %x\n", alg);
            return FALSE;
    }

    if (*pcbHash < hashLength)
    {
        *pcbHash = hashLength;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return TRUE;
    }

    *pcbHash = hashLength;
    if (pbHash)
    {
        HCRYPTPROV prov;
        HCRYPTHASH hash;
        BOOL release_prov = FALSE;

        prov = WINTRUST_GetDefaultProv(providerType);
        if (!prov)
        {
            ret = CryptAcquireContextW(&prov, NULL, providerName, providerType, CRYPT_VERIFYCONTEXT);
            if (!ret)
                return FALSE;
            release_prov = TRUE;
        }
        ret = CryptCreateHash(prov, alg, 0, 0, &hash);
        if (!ret)
        {
            if (release_prov) CryptReleaseContext(prov, 0);
            return FALSE;
        }

        if (!(ret = pe_image_hash(hFile, hash)))
        {
            DWORD bytes_read;
            BYTE *buffer;

            if (!(buffer = malloc(CATADMIN_HASH_BUF_SIZE)))
            {
                CryptDestroyHash(hash);
                if (release_prov) CryptReleaseContext(prov, 0);
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            while ((ret = ReadFile(hFile, buffer, CATADMIN_HASH_BUF_SIZE, &bytes_read, NULL)) && bytes_read)
            {
                if (!CryptHashData(hash, buffer, bytes_read, 0))
                {
                    ret = FALSE;
                    break;
                }
            }
            free(buffer);
        }
        if (ret) ret = CryptGetHashParam(hash, HP_HASHVAL, pbHash, pcbHash, 0);

        CryptDestroyHash(hash);
        if (release_prov) CryptReleaseContext(prov, 0);
    }
    return ret;
}

/***********************************************************************
 *             CryptCATAdminCalcHashFromFileHandle (WINTRUST.@)
 */
BOOL WINAPI CryptCATAdminCalcHashFromFileHandle(HANDLE hFile, DWORD *pcbHash, BYTE *pbHash, DWORD dwFlags)
{
    TRACE("%p %p %p %lx\n", hFile, pcbHash, pbHash, dwFlags);
    return catadmin_calc_hash_from_filehandle(NULL, hFile, pcbHash, pbHash, dwFlags);
}

/***********************************************************************
 *    CryptCATAdminCalcHashFromFileHandle2 (WINTRUST.@)
 *
 * Calculate hash for a specific file using a catalog administrator context.
 *
 * PARAMS
 *   catAdmin  [I] Catalog administrator context handle.
 *   hFile     [I] Handle for the file to hash.
 *   pcbHash   [I] Pointer to the length of the hash.
 *   pbHash    [O] Pointer to the buffer that will store that hash
 *   dwFlags   [I] Reserved.
 *
 * RETURNS
 *   Success: TRUE. If pcbHash is too small, LastError will be set to ERROR_INSUFFICIENT_BUFFER.
 *                  pbHash contains the computed hash, if supplied.
 *   Failure: FALSE.
 *
 */
BOOL WINAPI CryptCATAdminCalcHashFromFileHandle2(HCATADMIN catAdmin, HANDLE hFile,  DWORD *pcbHash,
                                                 BYTE *pbHash, DWORD dwFlags)
{
    TRACE("%p %p %p %p %lx\n", catAdmin, hFile, pcbHash, pbHash, dwFlags);

    if (!catAdmin || ((struct catadmin *)catAdmin)->magic != CATADMIN_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return catadmin_calc_hash_from_filehandle(catAdmin, hFile, pcbHash, pbHash, dwFlags);
}


/***********************************************************************
 *             CryptCATAdminEnumCatalogFromHash (WINTRUST.@)
 */
HCATINFO WINAPI CryptCATAdminEnumCatalogFromHash(HCATADMIN hCatAdmin, BYTE* pbHash,
                                                 DWORD cbHash, DWORD dwFlags,
                                                 HCATINFO* phPrevCatInfo )
{
    struct catadmin *ca = hCatAdmin;
    struct catinfo *prev = NULL;
    struct catroot_cache *cache;
    WCHAR matched_file[MAX_PATH];
    DWORD target_idx = 0;
    BOOL found = FALSE;

    TRACE("%p %p %ld %lx %p\n", hCatAdmin, pbHash, cbHash, dwFlags, phPrevCatInfo);

    if (!ca || ca->magic != CATADMIN_MAGIC || !pbHash || (cbHash != 20 && cbHash != 32) || dwFlags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (phPrevCatInfo) prev = *phPrevCatInfo;
    if (prev)
    {
        if (prev->magic != CATINFO_MAGIC)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return NULL;
        }
        target_idx = prev->enum_index + 1;
        CryptCATAdminReleaseCatalogContext(hCatAdmin, prev, 0);
    }

    EnterCriticalSection(&catroot_cache_cs);
    cache = catroot_cache_get_or_build(ca->path);
    if (cache && cache->bucket_count)
    {
        DWORD idx = cat_hash_bucket(pbHash, (BYTE)cbHash, cache->bucket_count);
        DWORD match_num = 0;
        int cur;

        for (cur = cache->buckets[idx]; cur != -1; cur = cache->entries[cur].next)
        {
            const struct cat_hash_entry *entry = &cache->entries[cur];

            if (entry->hash_len == cbHash && !memcmp(entry->hash, pbHash, cbHash))
            {
                if (match_num == target_idx)
                {
                    lstrcpynW(matched_file, cache->files[entry->cat_idx].full_path, ARRAY_SIZE(matched_file));
                    found = TRUE;
                    break;
                }
                match_num++;
            }
        }
    }
    LeaveCriticalSection(&catroot_cache_cs);

    if (!found)
    {
        SetLastError(ERROR_NOT_FOUND);
        return NULL;
    }
    TRACE("file %s matches\n", debugstr_w(matched_file));
    return create_catinfo(matched_file, target_idx);
}

/***********************************************************************
 *      CryptCATAdminReleaseCatalogContext (WINTRUST.@)
 *
 * Release a catalog context handle.
 *
 * PARAMS
 *   hCatAdmin [I] Context handle.
 *   hCatInfo  [I] Catalog handle.
 *   dwFlags   [I] Reserved.
 *
 * RETURNS
 *   Success: TRUE.
 *   Failure: FALSE.
 *
 */
BOOL WINAPI CryptCATAdminReleaseCatalogContext(HCATADMIN hCatAdmin,
                                               HCATINFO hCatInfo,
                                               DWORD dwFlags)
{
    struct catinfo *ci = hCatInfo;
    struct catadmin *ca = hCatAdmin;

    TRACE("%p %p %lx\n", hCatAdmin, hCatInfo, dwFlags);

    if (!ca || ca->magic != CATADMIN_MAGIC || !ci || ci->magic != CATINFO_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    /* Ensure compiler doesn't optimize out the assignment with 0. */
    SecureZeroMemory(&ci->magic, sizeof(ci->magic));
    free(ci);
    return TRUE;
}

/***********************************************************************
 *      CryptCATAdminReleaseContext (WINTRUST.@)
 *
 * Release a catalog administrator context handle.
 *
 * PARAMS
 *   catAdmin  [I] Context handle.
 *   dwFlags   [I] Reserved.
 *
 * RETURNS
 *   Success: TRUE.
 *   Failure: FALSE.
 *
 */
BOOL WINAPI CryptCATAdminReleaseContext(HCATADMIN hCatAdmin, DWORD dwFlags )
{
    struct catadmin *ca = hCatAdmin;

    TRACE("%p %lx\n", hCatAdmin, dwFlags);

    if (!ca || ca->magic != CATADMIN_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (ca->find != INVALID_HANDLE_VALUE) FindClose(ca->find);
    /* Ensure compiler doesn't optimize out the assignment with 0. */
    SecureZeroMemory(&ca->magic, sizeof(ca->magic));
    free(ca);
    return TRUE;
}

/***********************************************************************
 *      CryptCATAdminRemoveCatalog (WINTRUST.@)
 *
 * Remove a catalog file.
 *
 * PARAMS
 *   catAdmin         [I] Context handle.
 *   pwszCatalogFile  [I] Catalog file.
 *   dwFlags          [I] Reserved.
 *
 * RETURNS
 *   Success: TRUE.
 *   Failure: FALSE.
 *
 */
BOOL WINAPI CryptCATAdminRemoveCatalog(HCATADMIN hCatAdmin, LPCWSTR pwszCatalogFile, DWORD dwFlags)
{
    struct catadmin *ca = hCatAdmin;

    TRACE("%p %s %lx\n", hCatAdmin, debugstr_w(pwszCatalogFile), dwFlags);

    if (!ca || ca->magic != CATADMIN_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    /* Only delete when there is a filename and no path */
    if (pwszCatalogFile && pwszCatalogFile[0] != 0 &&
        !wcschr(pwszCatalogFile, '\\') && !wcschr(pwszCatalogFile, '/') &&
        !wcschr(pwszCatalogFile, ':'))
    {
        static const WCHAR slashW[] = {'\\',0};
        WCHAR *target;
        DWORD len;

        len = lstrlenW(ca->path) + lstrlenW(pwszCatalogFile) + 2;
        if (!(target = malloc(len * sizeof(WCHAR))))
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return FALSE;
        }
        lstrcpyW(target, ca->path);
        lstrcatW(target, slashW);
        lstrcatW(target, pwszCatalogFile);

        DeleteFileW(target);
        catroot_cache_invalidate(ca->path);

        free(target);
    }

    return TRUE;
}

/***********************************************************************
 *      CryptCATAdminResolveCatalogPath  (WINTRUST.@)
 */
BOOL WINAPI CryptCATAdminResolveCatalogPath(HCATADMIN hcatadmin, WCHAR *catalog_file,
                                            CATALOG_INFO *info, DWORD flags)
{
    static const WCHAR slashW[] = {'\\',0};
    struct catadmin *ca = hcatadmin;

    TRACE("%p %s %p %lx\n", hcatadmin, debugstr_w(catalog_file), info, flags);

    if (!ca || ca->magic != CATADMIN_MAGIC || !info || info->cbStruct != sizeof(*info) || flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    lstrcpyW(info->wszCatalogFile, ca->path);
    lstrcatW(info->wszCatalogFile, slashW);
    lstrcatW(info->wszCatalogFile, catalog_file);

    return TRUE;
}

/***********************************************************************
 *      CryptCATClose  (WINTRUST.@)
 */
BOOL WINAPI CryptCATClose(HANDLE hCatalog)
{
    struct cryptcat *cc = hCatalog;

    TRACE("(%p)\n", hCatalog);

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    free(cc->attr);
    free(cc->inner);
    CryptMsgClose(cc->msg);

    /* Ensure compiler doesn't optimize out the assignment with 0. */
    SecureZeroMemory(&cc->magic, sizeof(cc->magic));
    free(cc);
    return TRUE;
}

/***********************************************************************
 *      CryptCATGetAttrInfo  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATGetAttrInfo(HANDLE hCatalog, CRYPTCATMEMBER *member, LPWSTR tag)
{
    struct cryptcat *cc = hCatalog;

    FIXME("%p, %p, %s\n", hCatalog, member, debugstr_w(tag));

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(CRYPT_E_NOT_FOUND);
    return NULL;
}

/***********************************************************************
 *      CryptCATGetCatAttrInfo  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATGetCatAttrInfo(HANDLE hCatalog, LPWSTR tag)
{
    struct cryptcat *cc = hCatalog;

    FIXME("%p, %s\n", hCatalog, debugstr_w(tag));

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(CRYPT_E_NOT_FOUND);
    return NULL;
}

CRYPTCATMEMBER * WINAPI CryptCATGetMemberInfo(HANDLE hCatalog, LPWSTR tag)
{
    struct cryptcat *cc = hCatalog;

    FIXME("%p, %s\n", hCatalog, debugstr_w(tag));

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(CRYPT_E_NOT_FOUND);
    return NULL;
}

/***********************************************************************
 *      CryptCATEnumerateAttr  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATEnumerateAttr(HANDLE hCatalog, CRYPTCATMEMBER *member, CRYPTCATATTRIBUTE *prev)
{
    struct cryptcat *cc = hCatalog;

    FIXME("%p, %p, %p\n", hCatalog, member, prev);

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(CRYPT_E_NOT_FOUND);
    return NULL;
}

/***********************************************************************
 *      CryptCATEnumerateCatAttr  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATEnumerateCatAttr(HANDLE hCatalog, CRYPTCATATTRIBUTE *prev)
{
    struct cryptcat *cc = hCatalog;

    FIXME("%p, %p\n", hCatalog, prev);

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(CRYPT_E_NOT_FOUND);
    return NULL;
}

/***********************************************************************
 *      CryptCATEnumerateMember  (WINTRUST.@)
 */
CRYPTCATMEMBER * WINAPI CryptCATEnumerateMember(HANDLE hCatalog, CRYPTCATMEMBER *prev)
{
    struct cryptcat *cc = hCatalog;
    CRYPTCATMEMBER *member = prev;
    CTL_ENTRY *entry;
    DWORD size, i;

    TRACE("%p, %p\n", hCatalog, prev);

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    /* dumping the contents makes me think that dwReserved is the iteration number */
    if (!member)
    {
        if (!(member = malloc(sizeof(*member))))
        {
            SetLastError(ERROR_OUTOFMEMORY);
            return NULL;
        }
        member->cbStruct = sizeof(*member);
        member->pwszFileName = member->pwszReferenceTag = NULL;
        member->dwReserved = 0;
        member->hReserved = NULL;
        member->gSubjectType = cc->subject;
        member->fdwMemberFlags = 0;
        member->pIndirectData = NULL;
        member->dwCertVersion = cc->inner->dwVersion;
    }
    else member->dwReserved++;

    if (member->dwReserved >= cc->inner->cCTLEntry)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        goto error;
    }

    /* list them backwards, like native */
    entry = &cc->inner->rgCTLEntry[cc->inner->cCTLEntry - member->dwReserved - 1];

    member->sEncodedIndirectData.cbData = member->sEncodedMemberInfo.cbData = 0;
    member->sEncodedIndirectData.pbData = member->sEncodedMemberInfo.pbData = NULL;
    free(member->pIndirectData);
    member->pIndirectData = NULL;

    for (i = 0; i < entry->cAttribute; i++)
    {
        CRYPT_ATTRIBUTE *attr = entry->rgAttribute + i;

        if (attr->cValue != 1)
        {
            ERR("Can't handle attr->cValue of %lu\n", attr->cValue);
            continue;
        }
        if (!strcmp(attr->pszObjId, CAT_MEMBERINFO_OBJID))
        {
            CAT_MEMBERINFO *mi;
            BOOL ret;

            member->sEncodedMemberInfo.cbData = attr->rgValue->cbData;
            member->sEncodedMemberInfo.pbData = attr->rgValue->pbData;

            CryptDecodeObject(cc->encoding, CAT_MEMBERINFO_OBJID, attr->rgValue->pbData, attr->rgValue->cbData, 0, NULL, &size);

            if (!(mi = malloc(size)))
            {
                SetLastError(ERROR_OUTOFMEMORY);
                goto error;
            }
            ret = CryptDecodeObject(cc->encoding, CAT_MEMBERINFO_OBJID, attr->rgValue->pbData, attr->rgValue->cbData, 0, mi, &size);
            if (ret)
            {
                UNICODE_STRING guid;

                member->dwCertVersion = mi->dwCertVersion;
                RtlInitUnicodeString(&guid, mi->pwszSubjGuid);
                if (RtlGUIDFromString(&guid, &member->gSubjectType))
                {
                    free(mi);
                    goto error;
                }
            }
            free(mi);
            if (!ret) goto error;
        }
        else if (!strcmp(attr->pszObjId, SPC_INDIRECT_DATA_OBJID))
        {
            /* SPC_INDIRECT_DATA_CONTENT is equal to SIP_INDIRECT_DATA */

            member->sEncodedIndirectData.cbData = attr->rgValue->cbData;
            member->sEncodedIndirectData.pbData = attr->rgValue->pbData;

            CryptDecodeObject(cc->encoding, SPC_INDIRECT_DATA_OBJID, attr->rgValue->pbData, attr->rgValue->cbData, 0, NULL, &size);

            if (!(member->pIndirectData = malloc(size)))
            {
                SetLastError(ERROR_OUTOFMEMORY);
                goto error;
            }
            CryptDecodeObject(cc->encoding, SPC_INDIRECT_DATA_OBJID, attr->rgValue->pbData, attr->rgValue->cbData, 0, member->pIndirectData, &size);
        }
        else
            /* this object id should probably be handled in CryptCATEnumerateAttr */
            FIXME("unhandled object id \"%s\"\n", attr->pszObjId);
    }

    if (!member->sEncodedMemberInfo.cbData || !member->sEncodedIndirectData.cbData)
    {
        ERR("Corrupted catalog entry?\n");
        SetLastError(CRYPT_E_ATTRIBUTES_MISSING);
        goto error;
    }
    size = (2 * member->pIndirectData->Digest.cbData + 1) * sizeof(WCHAR);
    member->pwszReferenceTag = realloc(member->pwszReferenceTag, size);

    if (!member->pwszReferenceTag)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        goto error;
    }
    /* FIXME: reference tag is usually the file hash but doesn't have to be */
    for (i = 0; i < member->pIndirectData->Digest.cbData; i++)
    {
        DWORD sub;

        sub = member->pIndirectData->Digest.pbData[i] >> 4;
        member->pwszReferenceTag[i * 2] = (sub < 10 ? '0' + sub : 'A' + sub - 10);
        sub = member->pIndirectData->Digest.pbData[i] & 0xf;
        member->pwszReferenceTag[i * 2 + 1] = (sub < 10 ? '0' + sub : 'A' + sub - 10);
    }
    member->pwszReferenceTag[i * 2] = 0;
    return member;

error:
    free(member->pIndirectData);
    free(member->pwszReferenceTag);
    free(member);
    return NULL;
}

static CTL_INFO *decode_inner_content(HANDLE hmsg, DWORD encoding, DWORD *len)
{
    DWORD size;
    LPSTR oid = NULL;
    BYTE *buffer = NULL;
    CTL_INFO *inner = NULL;

    if (!CryptMsgGetParam(hmsg, CMSG_INNER_CONTENT_TYPE_PARAM, 0, NULL, &size)) return NULL;
    if (!(oid = malloc(size)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }
    if (!CryptMsgGetParam(hmsg, CMSG_INNER_CONTENT_TYPE_PARAM, 0, oid, &size)) goto out;
    if (!CryptMsgGetParam(hmsg, CMSG_CONTENT_PARAM, 0, NULL, &size)) goto out;
    if (!(buffer = malloc(size)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        goto out;
    }
    if (!CryptMsgGetParam(hmsg, CMSG_CONTENT_PARAM, 0, buffer, &size)) goto out;
    if (!CryptDecodeObject(encoding, oid, buffer, size, 0, NULL, &size)) goto out;
    if (!(inner = malloc(size)))
    {
        SetLastError(ERROR_OUTOFMEMORY);
        goto out;
    }
    if (!CryptDecodeObject(encoding, oid, buffer, size, 0, inner, &size)) goto out;
    *len = size;

out:
    free(oid);
    free(buffer);
    return inner;
}

/***********************************************************************
 *      CryptCATCatalogInfoFromContext  (WINTRUST.@)
 */
BOOL WINAPI CryptCATCatalogInfoFromContext(HCATINFO hcatinfo, CATALOG_INFO *info, DWORD flags)
{
    struct catinfo *ci = hcatinfo;

    TRACE("%p, %p, %lx\n", hcatinfo, info, flags);

    if (!hcatinfo || hcatinfo == INVALID_HANDLE_VALUE || ci->magic != CATINFO_MAGIC ||
        flags || !info || info->cbStruct != sizeof(*info))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    lstrcpyW(info->wszCatalogFile, ci->file);
    return TRUE;
}

/***********************************************************************
 *      CryptCATPutAttrInfo  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATPutAttrInfo(HANDLE catalog, CRYPTCATMEMBER *member,
        WCHAR *name, DWORD flags, DWORD size, BYTE *data)
{
    FIXME("catalog %p, member %p, name %s, flags %#lx, size %lu, data %p, stub!\n",
            catalog, member, debugstr_w(name), flags, size, data);

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/***********************************************************************
 *      CryptCATPutCatAttrInfo  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATPutCatAttrInfo(HANDLE catalog,
        WCHAR *name, DWORD flags, DWORD size, BYTE *data)
{
    FIXME("catalog %p, name %s, flags %#lx, size %lu, data %p, stub!\n",
            catalog, debugstr_w(name), flags, size, data);

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/***********************************************************************
 *      CryptCATPutMemberInfo  (WINTRUST.@)
 */
CRYPTCATMEMBER * WINAPI CryptCATPutMemberInfo(HANDLE catalog, WCHAR *filename,
        WCHAR *member, GUID *subject, DWORD version, DWORD size, BYTE *data)
{
    FIXME("catalog %p, filename %s, member %s, subject %s, version %lu, size %lu, data %p, stub!\n",
            catalog, debugstr_w(filename), debugstr_w(member), debugstr_guid(subject), version, size, data);

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

/***********************************************************************
 *      CryptCATPersistStore  (WINTRUST.@)
 */
BOOL WINAPI CryptCATPersistStore(HANDLE catalog)
{
    FIXME("catalog %p, stub!\n", catalog);

    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

/***********************************************************************
 *      CryptCATOpen  (WINTRUST.@)
 */
HANDLE WINAPI CryptCATOpen(WCHAR *filename, DWORD flags, HCRYPTPROV hProv,
                           DWORD dwPublicVersion, DWORD dwEncodingType)
{
    HANDLE file, hmsg;
    BYTE *buffer = NULL;
    DWORD size, open_mode = OPEN_ALWAYS;
    struct cryptcat *cc;
    BOOL valid;

    TRACE("filename %s, flags %#lx, provider %#Ix, version %#lx, type %#lx\n",
          debugstr_w(filename), flags, hProv, dwPublicVersion, dwEncodingType);

    if (!filename)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (!dwEncodingType)  dwEncodingType  = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;

    if (flags == CRYPTCAT_OPEN_EXISTING)
        open_mode = OPEN_EXISTING;
    if (flags & CRYPTCAT_OPEN_CREATENEW)
        open_mode = CREATE_ALWAYS;

    file = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, NULL, open_mode, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

    size = GetFileSize(file, NULL);
    if (!(buffer = malloc(size)))
    {
        CloseHandle(file);
        SetLastError(ERROR_OUTOFMEMORY);
        return INVALID_HANDLE_VALUE;
    }
    if (!(hmsg = CryptMsgOpenToDecode(dwEncodingType, 0, 0, hProv, NULL, NULL)))
    {
        CloseHandle(file);
        free(buffer);
        return INVALID_HANDLE_VALUE;
    }
    if (!size) valid = FALSE;
    else if (!ReadFile(file, buffer, size, &size, NULL))
    {
        CloseHandle(file);
        free(buffer);
        CryptMsgClose(hmsg);
        return INVALID_HANDLE_VALUE;
    }
    else valid = CryptMsgUpdate(hmsg, buffer, size, TRUE);
    free(buffer);
    CloseHandle(file);

    size = sizeof(DWORD);
    if (!(cc = calloc(1, sizeof(*cc))))
    {
        CryptMsgClose(hmsg);
        SetLastError(ERROR_OUTOFMEMORY);
        return INVALID_HANDLE_VALUE;
    }

    cc->msg = hmsg;
    cc->encoding = dwEncodingType;
    if (!valid)
    {
        cc->magic = CRYPTCAT_MAGIC;
        SetLastError(ERROR_SUCCESS);
        return cc;
    }
    else if (CryptMsgGetParam(hmsg, CMSG_ATTR_CERT_COUNT_PARAM, 0, &cc->attr_count, &size))
    {
        DWORD i, sum = 0;
        BYTE *p;

        for (i = 0; i < cc->attr_count; i++)
        {
            if (!CryptMsgGetParam(hmsg, CMSG_ATTR_CERT_PARAM, i, NULL, &size))
            {
                CryptMsgClose(hmsg);
                free(cc);
                return INVALID_HANDLE_VALUE;
            }
            sum += size;
        }
        if (!(cc->attr = malloc(sizeof(*cc->attr) * cc->attr_count + sum)))
        {
            CryptMsgClose(hmsg);
            free(cc);
            SetLastError(ERROR_OUTOFMEMORY);
            return INVALID_HANDLE_VALUE;
        }
        p = (BYTE *)(cc->attr + cc->attr_count);
        for (i = 0; i < cc->attr_count; i++)
        {
            if (!CryptMsgGetParam(hmsg, CMSG_ATTR_CERT_PARAM, i, NULL, &size))
            {
                CryptMsgClose(hmsg);
                free(cc->attr);
                free(cc);
                return INVALID_HANDLE_VALUE;
            }
            if (!CryptMsgGetParam(hmsg, CMSG_ATTR_CERT_PARAM, i, p, &size))
            {
                CryptMsgClose(hmsg);
                free(cc->attr);
                free(cc);
                return INVALID_HANDLE_VALUE;
            }
            p += size;
        }
        cc->inner = decode_inner_content(hmsg, dwEncodingType, &cc->inner_len);
        if (!cc->inner || !CryptSIPRetrieveSubjectGuid(filename, NULL, &cc->subject))
        {
            CryptMsgClose(hmsg);
            free(cc->attr);
            free(cc->inner);
            free(cc);
            return INVALID_HANDLE_VALUE;
        }
        cc->magic = CRYPTCAT_MAGIC;
        SetLastError(ERROR_SUCCESS);
        return cc;
    }
    free(cc);
    return INVALID_HANDLE_VALUE;
}

/***********************************************************************
 *      CryptSIPCreateIndirectData  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPCreateIndirectData(SIP_SUBJECTINFO* pSubjectInfo, DWORD* pcbIndirectData,
                                       SIP_INDIRECT_DATA* pIndirectData)
{
    FIXME("(%p %p %p) stub\n", pSubjectInfo, pcbIndirectData, pIndirectData);
 
    return FALSE;
}


/***********************************************************************
 *      CryptCATCDFClose  (WINTRUST.@)
 */
BOOL WINAPI CryptCATCDFClose(CRYPTCATCDF *pCDF)
{
    FIXME("(%p) stub\n", pCDF);

    return FALSE;
}

/***********************************************************************
 *      CryptCATCDFEnumCatAttributes  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATCDFEnumCatAttributes(CRYPTCATCDF *pCDF,
                                                        CRYPTCATATTRIBUTE *pPrevAttr,
                                                        PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError)
{
    FIXME("(%p %p %p) stub\n", pCDF, pPrevAttr, pfnParseError);

    return NULL;
}

/***********************************************************************
 *      CryptCATCDFEnumMembersByCDFTagEx  (WINTRUST.@)
 */
LPWSTR WINAPI CryptCATCDFEnumMembersByCDFTagEx(CRYPTCATCDF *pCDF, LPWSTR pwszPrevCDFTag,
                                               PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError,
                                               CRYPTCATMEMBER **ppMember, BOOL fContinueOnError,
                                               LPVOID pvReserved)
{
    FIXME("(%p %s %p %p %d %p) stub\n", pCDF, debugstr_w(pwszPrevCDFTag), pfnParseError,
          ppMember, fContinueOnError, pvReserved);

    return NULL;
}

/***********************************************************************
 *      CryptCATCDFOpen  (WINTRUST.@)
 */
CRYPTCATCDF * WINAPI CryptCATCDFOpen(LPWSTR pwszFilePath,
                                     PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError)
{
    FIXME("(%s %p) stub\n", debugstr_w(pwszFilePath), pfnParseError);

    return NULL;
}

static BOOL WINTRUST_GetSignedMsgFromPEFile(SIP_SUBJECTINFO *pSubjectInfo,
 DWORD *pdwEncodingType, DWORD dwIndex, DWORD *pcbSignedDataMsg,
 BYTE *pbSignedDataMsg)
{
    BOOL ret;
    WIN_CERTIFICATE *pCert = NULL;
    HANDLE file;

    TRACE("(%p %p %ld %p %p)\n", pSubjectInfo, pdwEncodingType, dwIndex,
          pcbSignedDataMsg, pbSignedDataMsg);

    if(pSubjectInfo->hFile && pSubjectInfo->hFile!=INVALID_HANDLE_VALUE)
        file = pSubjectInfo->hFile;
    else
    {
        file = CreateFileW(pSubjectInfo->pwsFileName, GENERIC_READ,
                FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if(file == INVALID_HANDLE_VALUE)
            return FALSE;
    }
 
    if (!pbSignedDataMsg)
    {
        WIN_CERTIFICATE cert;

        /* app hasn't passed buffer, just get the length */
        ret = ImageGetCertificateHeader(file, dwIndex, &cert);
        if (ret)
        {
            switch (cert.wCertificateType)
            {
            case WIN_CERT_TYPE_X509:
            case WIN_CERT_TYPE_PKCS_SIGNED_DATA:
                *pcbSignedDataMsg = cert.dwLength;
                break;
            default:
                WARN("unknown certificate type %d\n", cert.wCertificateType);
                ret = FALSE;
            }
        }
    }
    else
    {
        DWORD len = 0;

        ret = ImageGetCertificateData(file, dwIndex, NULL, &len);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            goto error;
        pCert = malloc(len);
        if (!pCert)
        {
            ret = FALSE;
            goto error;
        }
        ret = ImageGetCertificateData(file, dwIndex, pCert, &len);
        if (!ret)
            goto error;
        pCert->dwLength -= FIELD_OFFSET(WIN_CERTIFICATE, bCertificate);
        if (*pcbSignedDataMsg < pCert->dwLength)
        {
            *pcbSignedDataMsg = pCert->dwLength;
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            ret = FALSE;
        }
        else
        {
            memcpy(pbSignedDataMsg, pCert->bCertificate, pCert->dwLength);
            *pcbSignedDataMsg = pCert->dwLength;
            switch (pCert->wCertificateType)
            {
            case WIN_CERT_TYPE_X509:
                *pdwEncodingType = X509_ASN_ENCODING;
                break;
            case WIN_CERT_TYPE_PKCS_SIGNED_DATA:
                *pdwEncodingType = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
                break;
            default:
                WARN("don't know what to do for encoding type %d\n",
                 pCert->wCertificateType);
                *pdwEncodingType = 0;
                ret = FALSE;
            }
        }
    }
error:
    if(pSubjectInfo->hFile != file)
        CloseHandle(file);
    free(pCert);
    return ret;
}

static BOOL WINTRUST_PutSignedMsgToPEFile(SIP_SUBJECTINFO* pSubjectInfo, DWORD pdwEncodingType,
        DWORD* pdwIndex, DWORD cbSignedDataMsg, BYTE* pbSignedDataMsg)
{
    WIN_CERTIFICATE *cert;
    HANDLE file;
    DWORD size;
    BOOL ret;

    if(pSubjectInfo->hFile && pSubjectInfo->hFile!=INVALID_HANDLE_VALUE)
        file = pSubjectInfo->hFile;
    else
    {
        file = CreateFileW(pSubjectInfo->pwsFileName, GENERIC_READ|GENERIC_WRITE,
                FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if(file == INVALID_HANDLE_VALUE)
            return FALSE;
    }

    /* int aligned WIN_CERTIFICATE structure with cbSignedDataMsg+1 bytes of data */
    size = FIELD_OFFSET(WIN_CERTIFICATE, bCertificate[cbSignedDataMsg+4]) & (~3);
    cert = calloc(1, size);
    if(!cert)
        return FALSE;

    cert->dwLength = size;
    cert->wRevision = WIN_CERT_REVISION_2_0;
    cert->wCertificateType = WIN_CERT_TYPE_PKCS_SIGNED_DATA;
    memcpy(cert->bCertificate, pbSignedDataMsg, cbSignedDataMsg);
    ret = ImageAddCertificate(file, cert, pdwIndex);

    free(cert);
    if(file != pSubjectInfo->hFile)
        CloseHandle(file);
    return ret;
}

/* structure offsets */
#define cfhead_Signature         (0x00)
#define cfhead_CabinetSize       (0x08)
#define cfhead_MinorVersion      (0x18)
#define cfhead_MajorVersion      (0x19)
#define cfhead_Flags             (0x1E)
#define cfhead_SIZEOF            (0x24)
#define cfheadext_HeaderReserved (0x00)
#define cfheadext_SIZEOF         (0x04)
#define cfsigninfo_CertOffset    (0x04)
#define cfsigninfo_CertSize      (0x08)
#define cfsigninfo_SIZEOF        (0x0C)

/* flags */
#define cfheadRESERVE_PRESENT          (0x0004)

/* endian-neutral reading of little-endian data */
#define EndGetI32(a)  ((((a)[3])<<24)|(((a)[2])<<16)|(((a)[1])<<8)|((a)[0]))
#define EndGetI16(a)  ((((a)[1])<<8)|((a)[0]))

/* For documentation purposes only:  this is the structure in the reserved
 * area of a signed cabinet file.  The cert offset indicates where in the
 * cabinet file the signature resides, and the count indicates its size.
 */
typedef struct _CAB_SIGNINFO
{
    WORD unk0; /* always 0? */
    WORD unk1; /* always 0x0010? */
    DWORD dwCertOffset;
    DWORD cbCertBlock;
} CAB_SIGNINFO, *PCAB_SIGNINFO;

static BOOL WINTRUST_GetSignedMsgFromCabFile(SIP_SUBJECTINFO *pSubjectInfo,
 DWORD *pdwEncodingType, DWORD dwIndex, DWORD *pcbSignedDataMsg,
 BYTE *pbSignedDataMsg)
{
    int header_resv;
    LONG base_offset, cabsize;
    USHORT flags;
    BYTE buf[64];
    DWORD cert_offset, cert_size, dwRead;

    TRACE("(%p %p %ld %p %p)\n", pSubjectInfo, pdwEncodingType, dwIndex,
          pcbSignedDataMsg, pbSignedDataMsg);

    /* get basic offset & size info */
    base_offset = SetFilePointer(pSubjectInfo->hFile, 0L, NULL, FILE_CURRENT);

    if (SetFilePointer(pSubjectInfo->hFile, 0, NULL, FILE_END) == INVALID_SET_FILE_POINTER)
    {
        TRACE("seek error\n");
        return FALSE;
    }

    cabsize = SetFilePointer(pSubjectInfo->hFile, 0L, NULL, FILE_CURRENT);
    if ((cabsize == -1) || (base_offset == -1) ||
     (SetFilePointer(pSubjectInfo->hFile, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER))
    {
        TRACE("seek error\n");
        return FALSE;
    }

    /* read in the CFHEADER */
    if (!ReadFile(pSubjectInfo->hFile, buf, cfhead_SIZEOF, &dwRead, NULL) ||
     dwRead != cfhead_SIZEOF)
    {
        TRACE("reading header failed\n");
        return FALSE;
    }

    /* check basic MSCF signature */
    if (EndGetI32(buf+cfhead_Signature) != 0x4643534d)
    {
        WARN("cabinet signature not present\n");
        return FALSE;
    }

    /* Ignore the number of folders and files and the set and cabinet IDs */

    /* check the header revision */
    if ((buf[cfhead_MajorVersion] > 1) ||
        (buf[cfhead_MajorVersion] == 1 && buf[cfhead_MinorVersion] > 3))
    {
        WARN("cabinet format version > 1.3\n");
        return FALSE;
    }

    /* pull the flags out */
    flags = EndGetI16(buf+cfhead_Flags);

    if (!(flags & cfheadRESERVE_PRESENT))
    {
        TRACE("no header present, not signed\n");
        return FALSE;
    }

    if (!ReadFile(pSubjectInfo->hFile, buf, cfheadext_SIZEOF, &dwRead, NULL) ||
     dwRead != cfheadext_SIZEOF)
    {
        ERR("bunk reserve-sizes?\n");
        return FALSE;
    }

    header_resv = EndGetI16(buf+cfheadext_HeaderReserved);
    if (!header_resv)
    {
        TRACE("no header_resv, not signed\n");
        return FALSE;
    }
    else if (header_resv < cfsigninfo_SIZEOF)
    {
        TRACE("header_resv too small, not signed\n");
        return FALSE;
    }

    if (header_resv > 60000)
    {
        WARN("WARNING; header reserved space > 60000\n");
    }

    if (!ReadFile(pSubjectInfo->hFile, buf, cfsigninfo_SIZEOF, &dwRead, NULL) ||
     dwRead != cfsigninfo_SIZEOF)
    {
        ERR("couldn't read reserve\n");
        return FALSE;
    }

    cert_offset = EndGetI32(buf+cfsigninfo_CertOffset);
    TRACE("cert_offset: %ld\n", cert_offset);
    cert_size = EndGetI32(buf+cfsigninfo_CertSize);
    TRACE("cert_size: %ld\n", cert_size);

    /* The redundant checks are to avoid wraparound */
    if (cert_offset > cabsize || cert_size > cabsize ||
     cert_offset + cert_size > cabsize)
    {
        WARN("offset beyond file, not attempting to read\n");
        return FALSE;
    }

    SetFilePointer(pSubjectInfo->hFile, base_offset, NULL, FILE_BEGIN);
    if (!pbSignedDataMsg)
    {
        *pcbSignedDataMsg = cert_size;
        return TRUE;
    }
    if (*pcbSignedDataMsg < cert_size)
    {
        *pcbSignedDataMsg = cert_size;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    if (SetFilePointer(pSubjectInfo->hFile, cert_offset, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
    {
        ERR("couldn't seek to cert location\n");
        return FALSE;
    }
    if (!ReadFile(pSubjectInfo->hFile, pbSignedDataMsg, cert_size, &dwRead,
     NULL) || dwRead != cert_size)
    {
        ERR("couldn't read cert\n");
        SetFilePointer(pSubjectInfo->hFile, base_offset, NULL, FILE_BEGIN);
        return FALSE;
    }
    /* The encoding of the files I've seen appears to be in ASN.1
     * format, and there isn't a field indicating the type, so assume it
     * always is.
     */
    *pdwEncodingType = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
    /* Restore base offset */
    SetFilePointer(pSubjectInfo->hFile, base_offset, NULL, FILE_BEGIN);
    return TRUE;
}

static BOOL WINTRUST_GetSignedMsgFromCatFile(SIP_SUBJECTINFO *pSubjectInfo,
 DWORD *pdwEncodingType, DWORD dwIndex, DWORD *pcbSignedDataMsg,
 BYTE *pbSignedDataMsg)
{
    BOOL ret;

    TRACE("(%p %p %ld %p %p)\n", pSubjectInfo, pdwEncodingType, dwIndex,
          pcbSignedDataMsg, pbSignedDataMsg);

    if (!pbSignedDataMsg)
    {
        *pcbSignedDataMsg = GetFileSize(pSubjectInfo->hFile, NULL);
         ret = TRUE;
    }
    else
    {
        DWORD len = GetFileSize(pSubjectInfo->hFile, NULL);

        if (*pcbSignedDataMsg < len)
        {
            *pcbSignedDataMsg = len;
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            ret = FALSE;
        }
        else
        {
            ret = ReadFile(pSubjectInfo->hFile, pbSignedDataMsg, len,
             pcbSignedDataMsg, NULL);
            if (ret)
                *pdwEncodingType = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
        }
    }
    return ret;
}

/* GUIDs used by CryptSIPGetSignedDataMsg and CryptSIPPutSignedDataMsg */
static const GUID unknown = { 0xC689AAB8, 0x8E78, 0x11D0, { 0x8C,0x47,
    0x00,0xC0,0x4F,0xC2,0x95,0xEE } };
static const GUID cabGUID = { 0xC689AABA, 0x8E78, 0x11D0, { 0x8C,0x47,
    0x00,0xC0,0x4F,0xC2,0x95,0xEE } };
static const GUID catGUID = { 0xDE351A43, 0x8E59, 0x11D0, { 0x8C,0x47,
     0x00,0xC0,0x4F,0xC2,0x95,0xEE }};

/***********************************************************************
 *      CryptSIPGetSignedDataMsg  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPGetSignedDataMsg(SIP_SUBJECTINFO* pSubjectInfo, DWORD* pdwEncodingType,
                                       DWORD dwIndex, DWORD* pcbSignedDataMsg, BYTE* pbSignedDataMsg)
{
    BOOL ret;

    TRACE("(%p %p %ld %p %p)\n", pSubjectInfo, pdwEncodingType, dwIndex,
          pcbSignedDataMsg, pbSignedDataMsg);

    if(!pSubjectInfo)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!memcmp(pSubjectInfo->pgSubjectType, &unknown, sizeof(unknown)))
        ret = WINTRUST_GetSignedMsgFromPEFile(pSubjectInfo, pdwEncodingType,
         dwIndex, pcbSignedDataMsg, pbSignedDataMsg);
    else if (!memcmp(pSubjectInfo->pgSubjectType, &cabGUID, sizeof(cabGUID)))
        ret = WINTRUST_GetSignedMsgFromCabFile(pSubjectInfo, pdwEncodingType,
         dwIndex, pcbSignedDataMsg, pbSignedDataMsg);
    else if (!memcmp(pSubjectInfo->pgSubjectType, &catGUID, sizeof(catGUID)))
        ret = WINTRUST_GetSignedMsgFromCatFile(pSubjectInfo, pdwEncodingType,
         dwIndex, pcbSignedDataMsg, pbSignedDataMsg);
    else
    {
        FIXME("unimplemented for subject type %s\n",
         debugstr_guid(pSubjectInfo->pgSubjectType));
        ret = FALSE;
    }

    TRACE("returning %d\n", ret);
    return ret;
}

/***********************************************************************
 *      CryptSIPPutSignedDataMsg  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPPutSignedDataMsg(SIP_SUBJECTINFO* pSubjectInfo, DWORD pdwEncodingType,
        DWORD* pdwIndex, DWORD cbSignedDataMsg, BYTE* pbSignedDataMsg)
{
    TRACE("(%p %ld %p %ld %p)\n", pSubjectInfo, pdwEncodingType, pdwIndex,
          cbSignedDataMsg, pbSignedDataMsg);

    if(!pSubjectInfo) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if(!memcmp(pSubjectInfo->pgSubjectType, &unknown, sizeof(unknown)))
        return WINTRUST_PutSignedMsgToPEFile(pSubjectInfo, pdwEncodingType,
                pdwIndex, cbSignedDataMsg, pbSignedDataMsg);
    else
        FIXME("unimplemented for subject type %s\n",
                debugstr_guid(pSubjectInfo->pgSubjectType));

    return FALSE;
}

/***********************************************************************
 *      CryptSIPRemoveSignedDataMsg  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPRemoveSignedDataMsg(SIP_SUBJECTINFO* pSubjectInfo,
                                       DWORD dwIndex)
{
    FIXME("(%p %ld) stub\n", pSubjectInfo, dwIndex);
 
    return FALSE;
}

/***********************************************************************
 *      CryptSIPVerifyIndirectData  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPVerifyIndirectData(SIP_SUBJECTINFO* pSubjectInfo,
                                       SIP_INDIRECT_DATA* pIndirectData)
{
    FIXME("(%p %p) stub\n", pSubjectInfo, pIndirectData);
 
    return FALSE;
}

struct sip_cap_set_v2
{
    DWORD cbSize;
    DWORD dwVersion;
    BOOL  isMultiSign;
    DWORD dwReserved;
};

/***********************************************************************
 *      CryptSIPGetCaps  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPGetCaps(SIP_SUBJECTINFO *subj_info, void *caps_ptr)
{
    struct sip_cap_set_v2 *caps = caps_ptr;

    TRACE("(%p, %p)\n", subj_info, caps);

    if (!subj_info || !caps || caps->cbSize < sizeof(*caps) || caps->dwReserved ||
            subj_info->cbSize < sizeof(SIP_SUBJECTINFO))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    caps->dwVersion = 2;
    caps->isMultiSign = FALSE;
    return TRUE;
}

/***********************************************************************
 *      CryptCATHandleFromStore  (WINTRUST.@)
 */
HANDLE WINAPI CryptCATHandleFromStore(void *store)
{
    TRACE("(%p)\n", store);
    return (HANDLE)store;
}

/***********************************************************************
 *      CryptCATStoreFromHandle  (WINTRUST.@)
 */
void * WINAPI CryptCATStoreFromHandle(HANDLE store)
{
    TRACE("(%p)\n", store);
    return store;
}

/***********************************************************************
 *      MsCatConstructHashTag  (WINTRUST.@)
 */
BOOL WINAPI MsCatConstructHashTag(DWORD hash_len, BYTE *hash, LPWSTR *tag)
{
    static const WCHAR hex_digits[] = L"0123456789ABCDEF";
    WCHAR *buf;
    DWORD i;

    TRACE("(%lu, %p, %p)\n", hash_len, hash, tag);

    if (!tag || (hash_len && !hash))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!(buf = LocalAlloc(LPTR, (hash_len * 2 + 1) * sizeof(WCHAR))))
    {
        SetLastError(E_OUTOFMEMORY);
        return FALSE;
    }

    for (i = 0; i < hash_len; i++)
    {
        buf[i * 2]     = hex_digits[hash[i] >> 4];
        buf[i * 2 + 1] = hex_digits[hash[i] & 0xf];
    }
    buf[hash_len * 2] = 0;

    *tag = buf;
    return TRUE;
}

/***********************************************************************
 *      MsCatFreeHashTag  (WINTRUST.@)
 */
void WINAPI MsCatFreeHashTag(LPWSTR tag)
{
    TRACE("(%s)\n", debugstr_w(tag));
    LocalFree(tag);
}

/***********************************************************************
 *      CatalogCompactHashDatabase  (WINTRUST.@)
 */
BOOL WINAPI CatalogCompactHashDatabase(LPCWSTR db_path, LPCWSTR db_name,
                                       LPCWSTR backup_path, DWORD flags)
{
    TRACE("(%s, %s, %s, %#lx)\n", debugstr_w(db_path), debugstr_w(db_name),
          debugstr_w(backup_path), flags);
    return TRUE;
}

/***********************************************************************
 *      CryptCATAdminPauseServiceForBackup  (WINTRUST.@)
 */
BOOL WINAPI CryptCATAdminPauseServiceForBackup(DWORD flags, BOOL resume)
{
    TRACE("(%#lx, %d)\n", flags, resume);
    if (flags)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

static BOOL flat_file_hash(HANDLE hFile, ALG_ID alg, const WCHAR *providerName,
                           DWORD providerType, DWORD *pcbHash, BYTE *pbHash)
{
    HCRYPTPROV prov;
    HCRYPTHASH hash;
    DWORD hash_len = 0, len_size = sizeof(hash_len), bytes_read;
    LARGE_INTEGER pos, zero = {{0}};
    BYTE *buf;
    BOOL ret = FALSE;

    if (!CryptAcquireContextW(&prov, NULL, providerName, providerType, CRYPT_VERIFYCONTEXT))
        return FALSE;
    if (!CryptCreateHash(prov, alg, 0, 0, &hash))
    {
        CryptReleaseContext(prov, 0);
        return FALSE;
    }
    if (!CryptGetHashParam(hash, HP_HASHSIZE, (BYTE *)&hash_len, &len_size, 0))
        goto done;

    if (!pbHash)
    {
        *pcbHash = hash_len;
        ret = TRUE;
        goto done;
    }
    if (*pcbHash < hash_len)
    {
        *pcbHash = hash_len;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        goto done;
    }

    if (!SetFilePointerEx(hFile, zero, &pos, FILE_CURRENT))
        goto done;
    if (!SetFilePointerEx(hFile, zero, NULL, FILE_BEGIN))
        goto done;

    if (!(buf = malloc(CATADMIN_HASH_BUF_SIZE)))
    {
        SetFilePointerEx(hFile, pos, NULL, FILE_BEGIN);
        SetLastError(ERROR_OUTOFMEMORY);
        goto done;
    }

    ret = TRUE;
    while (ReadFile(hFile, buf, CATADMIN_HASH_BUF_SIZE, &bytes_read, NULL) && bytes_read)
    {
        if (!CryptHashData(hash, buf, bytes_read, 0))
        {
            ret = FALSE;
            break;
        }
    }
    free(buf);
    SetFilePointerEx(hFile, pos, NULL, FILE_BEGIN);

    if (ret)
        ret = CryptGetHashParam(hash, HP_HASHVAL, pbHash, pcbHash, 0);

done:
    CryptDestroyHash(hash);
    CryptReleaseContext(prov, 0);
    return ret;
}

/***********************************************************************
 *      CryptCATAdminCalcHashFromFileHandle3  (WINTRUST.@)
 */
BOOL WINAPI CryptCATAdminCalcHashFromFileHandle3(HCATADMIN hCatAdmin, HANDLE hFile,
                                                 DWORD *pcbHash, BYTE *pbHash, DWORD dwFlags)
{
    struct catadmin *ca = hCatAdmin;

    TRACE("(%p, %p, %p, %p, %#lx)\n", hCatAdmin, hFile, pcbHash, pbHash, dwFlags);

    if (!hFile || hFile == INVALID_HANDLE_VALUE || !pcbHash || (dwFlags & ~1u))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (ca && ca->magic != CATADMIN_MAGIC)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (dwFlags & 1u)
    {
        ALG_ID alg = ca ? ca->alg : CALG_SHA1;
        const WCHAR *provider = ca ? ca->providerName : MS_DEF_PROV_W;
        DWORD prov_type = ca ? ca->providerType : PROV_RSA_FULL;
        return flat_file_hash(hFile, alg, provider, prov_type, pcbHash, pbHash);
    }

    return catadmin_calc_hash_from_filehandle(hCatAdmin, hFile, pcbHash, pbHash, 0);
}

#define CRYPTCAT_SORTED_MEMBER_FLAG 0x40000000

/***********************************************************************
 *      CryptCATAllocSortedMemberInfo  (WINTRUST.@)
 */
CRYPTCATMEMBER * WINAPI CryptCATAllocSortedMemberInfo(HANDLE hCatalog, WCHAR *pwszReferenceTag)
{
    CRYPTCATMEMBER *src, *dst;

    TRACE("(%p, %s)\n", hCatalog, debugstr_w(pwszReferenceTag));

    if (!hCatalog || hCatalog == INVALID_HANDLE_VALUE || !pwszReferenceTag)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    src = CryptCATGetMemberInfo(hCatalog, pwszReferenceTag);
    if (!src)
        return NULL;

    dst = calloc(1, sizeof(*dst));
    if (!dst)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        return NULL;
    }

    *dst = *src;
    dst->cbStruct = sizeof(*dst);
    dst->fdwMemberFlags |= CRYPTCAT_SORTED_MEMBER_FLAG;
    if (src->pwszReferenceTag)
        dst->pwszReferenceTag = wcsdup(src->pwszReferenceTag);
    if (src->pwszFileName)
        dst->pwszFileName = wcsdup(src->pwszFileName);
    if (src->sEncodedIndirectData.cbData && src->sEncodedIndirectData.pbData)
    {
        dst->sEncodedIndirectData.pbData = malloc(src->sEncodedIndirectData.cbData);
        if (dst->sEncodedIndirectData.pbData)
            memcpy(dst->sEncodedIndirectData.pbData, src->sEncodedIndirectData.pbData,
                   src->sEncodedIndirectData.cbData);
        else
            dst->sEncodedIndirectData.cbData = 0;
    }
    if (src->sEncodedMemberInfo.cbData && src->sEncodedMemberInfo.pbData)
    {
        dst->sEncodedMemberInfo.pbData = malloc(src->sEncodedMemberInfo.cbData);
        if (dst->sEncodedMemberInfo.pbData)
            memcpy(dst->sEncodedMemberInfo.pbData, src->sEncodedMemberInfo.pbData,
                   src->sEncodedMemberInfo.cbData);
        else
            dst->sEncodedMemberInfo.cbData = 0;
    }
    dst->pIndirectData = NULL;
    if (src->pIndirectData)
    {
        dst->pIndirectData = calloc(1, sizeof(*dst->pIndirectData));
        if (dst->pIndirectData)
        {
            *dst->pIndirectData = *src->pIndirectData;
            if (src->pIndirectData->Digest.cbData && src->pIndirectData->Digest.pbData)
            {
                dst->pIndirectData->Digest.pbData = malloc(src->pIndirectData->Digest.cbData);
                if (dst->pIndirectData->Digest.pbData)
                    memcpy(dst->pIndirectData->Digest.pbData, src->pIndirectData->Digest.pbData,
                           src->pIndirectData->Digest.cbData);
                else
                    dst->pIndirectData->Digest.cbData = 0;
            }
            dst->pIndirectData->Data.pszObjId = src->pIndirectData->Data.pszObjId ?
                strdup(src->pIndirectData->Data.pszObjId) : NULL;
            dst->pIndirectData->Data.Value.pbData = NULL;
            dst->pIndirectData->Data.Value.cbData = 0;
            dst->pIndirectData->DigestAlgorithm.pszObjId = src->pIndirectData->DigestAlgorithm.pszObjId ?
                strdup(src->pIndirectData->DigestAlgorithm.pszObjId) : NULL;
            dst->pIndirectData->DigestAlgorithm.Parameters.pbData = NULL;
            dst->pIndirectData->DigestAlgorithm.Parameters.cbData = 0;
        }
    }
    return dst;
}

/***********************************************************************
 *      CryptCATFreeSortedMemberInfo  (WINTRUST.@)
 */
void WINAPI CryptCATFreeSortedMemberInfo(HANDLE hCatalog, CRYPTCATMEMBER *pCatMember)
{
    TRACE("(%p, %p)\n", hCatalog, pCatMember);

    if (!pCatMember)
        return;

    if (pCatMember->fdwMemberFlags & CRYPTCAT_SORTED_MEMBER_FLAG)
    {
        free(pCatMember->pwszReferenceTag);
        free(pCatMember->pwszFileName);
        free(pCatMember->sEncodedIndirectData.pbData);
        free(pCatMember->sEncodedMemberInfo.pbData);
        if (pCatMember->pIndirectData)
        {
            free(pCatMember->pIndirectData->Digest.pbData);
            free(pCatMember->pIndirectData->Data.pszObjId);
            free(pCatMember->pIndirectData->DigestAlgorithm.pszObjId);
            free(pCatMember->pIndirectData);
        }
        pCatMember->fdwMemberFlags = 0;
        free(pCatMember);
    }
}

/***********************************************************************
 *      CryptCATCDFEnumAttributesWithCDFTag  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATCDFEnumAttributesWithCDFTag(
    CRYPTCATCDF *pCDF, LPWSTR pwszMemberTag, CRYPTCATMEMBER *pMember,
    CRYPTCATATTRIBUTE *pPrevAttr, PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError)
{
    TRACE("(%p, %s, %p, %p, %p)\n", pCDF, debugstr_w(pwszMemberTag),
          pMember, pPrevAttr, pfnParseError);

    if (!pCDF || !pwszMemberTag || !pMember)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    if (pCDF->hCATStore && pCDF->hCATStore != INVALID_HANDLE_VALUE)
        return CryptCATEnumerateAttr(pCDF->hCATStore, pMember, pPrevAttr);

    return NULL;
}

/***********************************************************************
 *      CryptCATCDFEnumAttributes  (WINTRUST.@)
 */
CRYPTCATATTRIBUTE * WINAPI CryptCATCDFEnumAttributes(
    CRYPTCATCDF *pCDF, CRYPTCATMEMBER *pMember, CRYPTCATATTRIBUTE *pPrevAttr,
    PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError)
{
    TRACE("(%p, %p, %p, %p)\n", pCDF, pMember, pPrevAttr, pfnParseError);

    if (!pCDF || !pMember)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    return CryptCATCDFEnumAttributesWithCDFTag(pCDF, pMember->pwszReferenceTag,
                                               pMember, pPrevAttr, pfnParseError);
}

/***********************************************************************
 *      CryptCATCDFEnumMembersByCDFTag  (WINTRUST.@)
 */
LPWSTR WINAPI CryptCATCDFEnumMembersByCDFTag(
    CRYPTCATCDF *pCDF, LPWSTR pwszPrevCDFTag,
    PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError, CRYPTCATMEMBER **ppMember)
{
    TRACE("(%p, %s, %p, %p)\n", pCDF, debugstr_w(pwszPrevCDFTag), pfnParseError, ppMember);
    return CryptCATCDFEnumMembersByCDFTagEx(pCDF, pwszPrevCDFTag, pfnParseError,
                                            ppMember, FALSE, NULL);
}

/***********************************************************************
 *      CryptCATCDFEnumMembers  (WINTRUST.@)
 */
CRYPTCATMEMBER * WINAPI CryptCATCDFEnumMembers(
    CRYPTCATCDF *pCDF, CRYPTCATMEMBER *pPrevMember,
    PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError)
{
    TRACE("(%p, %p, %p)\n", pCDF, pPrevMember, pfnParseError);

    if (!pCDF)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    if (pCDF->hCATStore && pCDF->hCATStore != INVALID_HANDLE_VALUE)
        return CryptCATEnumerateMember(pCDF->hCATStore, pPrevMember);

    return NULL;
}

/***********************************************************************
 *      CryptCATVerifyMember  (WINTRUST.@)
 */
BOOL WINAPI CryptCATVerifyMember(HANDLE hCatalog, CRYPTCATMEMBER *pCatMember,
                                 HANDLE hFileOrMemory)
{
    struct cryptcat *cc = hCatalog;
    ALG_ID alg = CALG_SHA1;
    const WCHAR *provider = MS_DEF_PROV_W;
    DWORD prov_type = PROV_RSA_FULL;
    BYTE hash[64];
    DWORD hash_len = sizeof(hash);
    BOOL ret;

    TRACE("(%p, %p, %p)\n", hCatalog, pCatMember, hFileOrMemory);

    if (!cc || cc == INVALID_HANDLE_VALUE || cc->magic != CRYPTCAT_MAGIC ||
        !pCatMember || !hFileOrMemory || hFileOrMemory == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!pCatMember->pIndirectData || !pCatMember->pIndirectData->Digest.pbData ||
        !pCatMember->pIndirectData->Digest.cbData)
    {
        SetLastError(TRUST_E_NOSIGNATURE);
        return FALSE;
    }

    if (pCatMember->pIndirectData->DigestAlgorithm.pszObjId)
    {
        if (!strcmp(pCatMember->pIndirectData->DigestAlgorithm.pszObjId, szOID_NIST_sha256))
        {
            alg = CALG_SHA_256;
            provider = MS_ENH_RSA_AES_PROV_W;
            prov_type = PROV_RSA_AES;
        }
        else if (!strcmp(pCatMember->pIndirectData->DigestAlgorithm.pszObjId, szOID_NIST_sha384))
        {
            alg = CALG_SHA_384;
            provider = MS_ENH_RSA_AES_PROV_W;
            prov_type = PROV_RSA_AES;
        }
        else if (!strcmp(pCatMember->pIndirectData->DigestAlgorithm.pszObjId, szOID_NIST_sha512))
        {
            alg = CALG_SHA_512;
            provider = MS_ENH_RSA_AES_PROV_W;
            prov_type = PROV_RSA_AES;
        }
        else if (!strcmp(pCatMember->pIndirectData->DigestAlgorithm.pszObjId, szOID_RSA_MD5))
        {
            alg = CALG_MD5;
        }
    }

    {
        struct catadmin ca;
        memset(&ca, 0, sizeof(ca));
        ca.magic = CATADMIN_MAGIC;
        ca.alg = alg;
        ca.providerName = provider;
        ca.providerType = prov_type;
        ret = catadmin_calc_hash_from_filehandle(&ca, hFileOrMemory, &hash_len, hash, 0);
    }
    if (!ret)
        return FALSE;

    if (hash_len != pCatMember->pIndirectData->Digest.cbData ||
        memcmp(hash, pCatMember->pIndirectData->Digest.pbData, hash_len))
    {
        SetLastError(TRUST_E_BAD_DIGEST);
        return FALSE;
    }

    return TRUE;
}

struct sip_info_data
{
    DWORD cbStruct;
    DWORD cSips;
    const GUID *prgSips;
};

static const GUID builtin_sip_guids[] = {
    { 0xc689aab8, 0x8e78, 0x11d0, { 0x8c, 0x47, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } },
    { 0xc689aaba, 0x8e78, 0x11d0, { 0x8c, 0x47, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } },
    { 0xde351a42, 0x8e59, 0x11d0, { 0x8c, 0x47, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } },
    { 0xde351a43, 0x8e59, 0x11d0, { 0x8c, 0x47, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } },
    { 0x9ba61d3f, 0xe73a, 0x11d0, { 0x8c, 0xd2, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } },
};

/***********************************************************************
 *      CryptSIPGetInfo  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPGetInfo(void *pSipInfo)
{
    struct sip_info_data *info = pSipInfo;

    TRACE("(%p)\n", pSipInfo);

    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    info->cbStruct = sizeof(*info);
    info->cSips = ARRAY_SIZE(builtin_sip_guids);
    info->prgSips = builtin_sip_guids;
    return TRUE;
}

/***********************************************************************
 *      CryptSIPGetRegWorkingFlags  (WINTRUST.@)
 */
void WINAPI CryptSIPGetRegWorkingFlags(DWORD *pdwPolicyFlags)
{
    TRACE("(%p)\n", pdwPolicyFlags);
    WintrustGetRegPolicyFlags(pdwPolicyFlags);
}

/***********************************************************************
 *      CryptSIPGetSealedDigest  (WINTRUST.@)
 */
BOOL WINAPI CryptSIPGetSealedDigest(SIP_SUBJECTINFO *pSubjectInfo, const BYTE *pSig,
                                    DWORD dwSig, BYTE *pbDigest, DWORD *pcbDigest)
{
    HCRYPTPROV prov;
    HCRYPTHASH hash;
    ALG_ID alg = CALG_SHA_256;
    DWORD hash_len = 0, len_size = sizeof(hash_len);
    HANDLE file;
    BOOL opened = FALSE, ret = FALSE;

    TRACE("(%p, %p, %lu, %p, %p)\n", pSubjectInfo, pSig, dwSig, pbDigest, pcbDigest);

    if (!pSubjectInfo || !pcbDigest || pSubjectInfo->cbSize < sizeof(SIP_SUBJECTINFO))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (pSubjectInfo->DigestAlgorithm.pszObjId)
    {
        if (!strcmp(pSubjectInfo->DigestAlgorithm.pszObjId, szOID_OIWSEC_sha1))
            alg = CALG_SHA1;
        else if (!strcmp(pSubjectInfo->DigestAlgorithm.pszObjId, szOID_NIST_sha384))
            alg = CALG_SHA_384;
        else if (!strcmp(pSubjectInfo->DigestAlgorithm.pszObjId, szOID_NIST_sha512))
            alg = CALG_SHA_512;
    }

    if (pSubjectInfo->hFile && pSubjectInfo->hFile != INVALID_HANDLE_VALUE)
        file = pSubjectInfo->hFile;
    else if (pSubjectInfo->pwsFileName)
    {
        file = CreateFileW(pSubjectInfo->pwsFileName, GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return FALSE;
        opened = TRUE;
    }
    else
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!CryptAcquireContextW(&prov, NULL, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
    {
        if (opened) CloseHandle(file);
        return FALSE;
    }
    if (!CryptCreateHash(prov, alg, 0, 0, &hash))
    {
        CryptReleaseContext(prov, 0);
        if (opened) CloseHandle(file);
        return FALSE;
    }

    if (!CryptGetHashParam(hash, HP_HASHSIZE, (BYTE *)&hash_len, &len_size, 0))
        goto done;

    if (!pbDigest)
    {
        *pcbDigest = hash_len;
        ret = TRUE;
        goto done;
    }
    if (*pcbDigest < hash_len)
    {
        *pcbDigest = hash_len;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        goto done;
    }

    if (!pe_image_hash(file, hash))
    {
        CryptDestroyHash(hash);
        if (!CryptCreateHash(prov, alg, 0, 0, &hash))
        {
            hash = 0;
            goto done;
        }
        {
            LARGE_INTEGER pos, zero = {{0}};
            BYTE *buf = malloc(CATADMIN_HASH_BUF_SIZE);
            DWORD bytes_read;
            if (!buf)
            {
                SetLastError(ERROR_OUTOFMEMORY);
                goto done;
            }
            SetFilePointerEx(file, zero, &pos, FILE_CURRENT);
            SetFilePointerEx(file, zero, NULL, FILE_BEGIN);
            while (ReadFile(file, buf, CATADMIN_HASH_BUF_SIZE, &bytes_read, NULL) && bytes_read)
                CryptHashData(hash, buf, bytes_read, 0);
            SetFilePointerEx(file, pos, NULL, FILE_BEGIN);
            free(buf);
        }
    }
    if (pSig && dwSig)
        CryptHashData(hash, pSig, dwSig, 0);

    ret = CryptGetHashParam(hash, HP_HASHVAL, pbDigest, pcbDigest, 0);

done:
    if (hash) CryptDestroyHash(hash);
    CryptReleaseContext(prov, 0);
    if (opened) CloseHandle(file);
    return ret;
}

/***********************************************************************
 *      ComputeFirstPageHash  (WINTRUST.@)
 */
BOOL WINAPI ComputeFirstPageHash(LPCWSTR pwszHashAlgorithm, LPCWSTR pwszFilePath,
                                 BYTE *pbHash, DWORD cbHash)
{
    ALG_ID alg;
    DWORD expected_len, file_size, header_len;
    HANDLE file, mapping = NULL;
    BYTE *view = NULL, *page = NULL;
    IMAGE_NT_HEADERS *nt;
    HCRYPTPROV prov = 0;
    HCRYPTHASH hash = 0;
    BOOL ret = FALSE;

    TRACE("(%s, %s, %p, %lu)\n", debugstr_w(pwszHashAlgorithm),
          debugstr_w(pwszFilePath), pbHash, cbHash);

    if (!pwszHashAlgorithm || !pwszFilePath)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!wcscmp(pwszHashAlgorithm, L"SHA1"))
    {
        alg = CALG_SHA1;
        expected_len = 20;
    }
    else if (!wcscmp(pwszHashAlgorithm, L"SHA256"))
    {
        alg = CALG_SHA_256;
        expected_len = 32;
    }
    else
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!pbHash || cbHash != expected_len)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    file = CreateFileW(pwszFilePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    file_size = GetFileSize(file, NULL);
    if (file_size == INVALID_FILE_SIZE || !file_size)
        goto done;

    mapping = CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL);
    if (!mapping)
        goto done;

    view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    if (!view)
        goto done;

    nt = ImageNtHeader(view);
    if (!nt)
    {
        SetLastError(ERROR_BAD_FORMAT);
        goto done;
    }

    header_len = (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) ?
        ((const IMAGE_NT_HEADERS64 *)nt)->OptionalHeader.SizeOfHeaders :
        ((const IMAGE_NT_HEADERS32 *)nt)->OptionalHeader.SizeOfHeaders;
    if (!header_len || header_len > file_size)
        header_len = min(file_size, 4096u);

    page = malloc(header_len);
    if (!page)
    {
        SetLastError(ERROR_OUTOFMEMORY);
        goto done;
    }
    memcpy(page, view, header_len);

    if (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        const IMAGE_NT_HEADERS64 *nt64 = (const IMAGE_NT_HEADERS64 *)nt;
        DWORD csum_off = (DWORD)((const BYTE *)&nt64->OptionalHeader.CheckSum - view);
        DWORD sec_off = (DWORD)((const BYTE *)&nt64->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY] - view);
        if (csum_off + sizeof(DWORD) <= header_len)
            memset(page + csum_off, 0, sizeof(DWORD));
        if (nt64->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_SECURITY &&
            sec_off + sizeof(IMAGE_DATA_DIRECTORY) <= header_len)
            memset(page + sec_off, 0, sizeof(IMAGE_DATA_DIRECTORY));
    }
    else if (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        const IMAGE_NT_HEADERS32 *nt32 = (const IMAGE_NT_HEADERS32 *)nt;
        DWORD csum_off = (DWORD)((const BYTE *)&nt32->OptionalHeader.CheckSum - view);
        DWORD sec_off = (DWORD)((const BYTE *)&nt32->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY] - view);
        if (csum_off + sizeof(DWORD) <= header_len)
            memset(page + csum_off, 0, sizeof(DWORD));
        if (nt32->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_SECURITY &&
            sec_off + sizeof(IMAGE_DATA_DIRECTORY) <= header_len)
            memset(page + sec_off, 0, sizeof(IMAGE_DATA_DIRECTORY));
    }

    if (!CryptAcquireContextW(&prov, NULL, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
        goto done;
    if (!CryptCreateHash(prov, alg, 0, 0, &hash))
        goto done;
    if (!CryptHashData(hash, page, header_len, 0))
        goto done;

    {
        DWORD out_len = cbHash;
        ret = CryptGetHashParam(hash, HP_HASHVAL, pbHash, &out_len, 0);
    }

done:
    free(page);
    if (hash) CryptDestroyHash(hash);
    if (prov) CryptReleaseContext(prov, 0);
    if (view) UnmapViewOfFile(view);
    if (mapping) CloseHandle(mapping);
    CloseHandle(file);
    return ret;
}

/***********************************************************************
 *      GetAuthenticodeSha256Hash  (WINTRUST.@)
 */
HRESULT WINAPI GetAuthenticodeSha256Hash(LPCWSTR pwszFileName, HANDLE hFile, BYTE *pbHash)
{
    HCATADMIN admin = NULL;
    HANDLE file = hFile;
    BOOL opened = FALSE;
    DWORD hash_len = 32;
    HRESULT hr = S_OK;

    TRACE("(%s, %p, %p)\n", debugstr_w(pwszFileName), hFile, pbHash);

    if (!pbHash || (!pwszFileName && (!hFile || hFile == INVALID_HANDLE_VALUE)))
        return E_INVALIDARG;

    if (!file || file == INVALID_HANDLE_VALUE)
    {
        file = CreateFileW(pwszFileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return HRESULT_FROM_WIN32(GetLastError());
        opened = TRUE;
    }

    if (!CryptCATAdminAcquireContext2(&admin, NULL, L"SHA256", NULL, 0))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    if (!CryptCATAdminCalcHashFromFileHandle2(admin, file, &hash_len, pbHash, 0))
        hr = HRESULT_FROM_WIN32(GetLastError());

    CryptCATAdminReleaseContext(admin, 0);

done:
    if (opened) CloseHandle(file);
    return hr;
}

/***********************************************************************
 *      WintrustGetHash  (WINTRUST.@)
 */
HRESULT WINAPI WintrustGetHash(HANDLE hFile, LPCWSTR pwszHashAlgorithm,
                               DWORD cbHash, BYTE *pbHash)
{
    HCATADMIN admin = NULL;
    DWORD hash_len = cbHash;
    HRESULT hr = S_OK;

    TRACE("(%p, %s, %lu, %p)\n", hFile, debugstr_w(pwszHashAlgorithm), cbHash, pbHash);

    if (!CryptCATAdminAcquireContext2(&admin, NULL, pwszHashAlgorithm, NULL, 0))
        return HRESULT_FROM_WIN32(GetLastError());

    if (!CryptCATAdminCalcHashFromFileHandle3(admin, hFile, &hash_len, pbHash, 1))
        hr = HRESULT_FROM_WIN32(GetLastError());

    CryptCATAdminReleaseContext(admin, 0);
    return hr;
}
