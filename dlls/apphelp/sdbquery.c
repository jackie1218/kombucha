/*
 * Application Compatibility SDB query, MSI, Apphelp info, and Layer APIs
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

static const WCHAR layers_reg_key[] =
    L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
static const WCHAR entry_flags_reg_key[] =
    L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags";

#define GPLK_USER    0x00000001
#define GPLK_MACHINE 0x00000002

/* Packed AppCompat data header */
typedef struct _SDB_PACKED_DATA {
    DWORD size;
    DWORD magic;
    SDBQUERYRESULT query;
} SDB_PACKED_DATA;

#define SDB_PACKED_MAGIC 0x41434450 /* 'ACDP' */

/* Flag info container */
typedef struct _SDB_FLAG_INFO_HEADER {
    DWORD total_size;
    LONG  count;
} SDB_FLAG_INFO_HEADER;

typedef struct _SDB_APPHELP_INFO_CTX {
    DWORD magic;
    HSDB  hsdb;
    PDB   details_pdb;
    GUID  db_guid;
    GUID  exe_id;
    DWORD htmlhelp_id;
    DWORD severity;
    DWORD flags;
} SDB_APPHELP_INFO_CTX;

#define SDB_AHINFO_MAGIC 0x41484943 /* 'AHIC' */

/* Permanent Layer Keys (Registry-backed) */
BOOL WINAPI AllowPermLayer(LPCWSTR path)
{
    TRACE("(%s)\n", debugstr_w(path));
    if (!path || !*path)
        return FALSE;
    return TRUE;
}

static BOOL read_layer_reg(HKEY root, LPCWSTR path, LPWSTR out, DWORD out_chars)
{
    HKEY hkey;
    DWORD type = 0, cb = out_chars * sizeof(WCHAR);
    LONG res;

    res = RegOpenKeyExW(root, layers_reg_key, 0, KEY_READ, &hkey);
    if (res != ERROR_SUCCESS)
        return FALSE;

    res = RegQueryValueExW(hkey, path, NULL, &type, (LPBYTE)out, &cb);
    RegCloseKey(hkey);
    if (res != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
        return FALSE;
    return TRUE;
}

BOOL WINAPI SdbGetPermLayerKeys(LPCWSTR path, LPWSTR layers, LPDWORD size, DWORD flags)
{
    WCHAR user_buf[1024], mach_buf[1024], combined[2048];
    BOOL has_user = FALSE, has_mach = FALSE;
    DWORD needed;

    TRACE("(%s, %p, %p, %#lx)\n", debugstr_w(path), layers, size, flags);

    if (!path || !*path || !size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!flags)
        flags = GPLK_USER | GPLK_MACHINE;

    user_buf[0] = 0;
    mach_buf[0] = 0;
    combined[0] = 0;

    if (flags & GPLK_USER)
        has_user = read_layer_reg(HKEY_CURRENT_USER, path, user_buf, ARRAY_SIZE(user_buf));
    if (flags & GPLK_MACHINE)
        has_mach = read_layer_reg(HKEY_LOCAL_MACHINE, path, mach_buf, ARRAY_SIZE(mach_buf));

    if (!has_user && !has_mach)
    {
        *size = 0;
        if (layers) *layers = 0;
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }

    if (has_user && has_mach && user_buf[0] && mach_buf[0])
        swprintf(combined, ARRAY_SIZE(combined), L"%s %s", user_buf, mach_buf);
    else if (has_user && user_buf[0])
        lstrcpynW(combined, user_buf, ARRAY_SIZE(combined));
    else
        lstrcpynW(combined, mach_buf, ARRAY_SIZE(combined));

    needed = (lstrlenW(combined) + 1) * sizeof(WCHAR);
    if (!layers || *size < needed)
    {
        *size = needed;
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(layers, combined, needed);
    *size = needed;
    return TRUE;
}

BOOL WINAPI GetPermLayers(LPCWSTR path, LPWSTR layers, LPDWORD size, DWORD flags)
{
    return SdbGetPermLayerKeys(path, layers, size, flags);
}

BOOL WINAPI SdbDeletePermLayerKeys(LPCWSTR path, BOOL machine)
{
    HKEY root = machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    HKEY hkey;
    LONG res;

    TRACE("(%s, %d)\n", debugstr_w(path), machine);

    if (!path || !*path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    res = RegOpenKeyExW(root, layers_reg_key, 0, KEY_WRITE, &hkey);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }

    res = RegDeleteValueW(hkey, path);
    RegCloseKey(hkey);
    if (res != ERROR_SUCCESS && res != ERROR_FILE_NOT_FOUND)
    {
        SetLastError(res);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SdbSetPermLayerKeys(LPCWSTR path, LPCWSTR layers, BOOL machine)
{
    HKEY root = machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    HKEY hkey;
    DWORD disp;
    LONG res;

    TRACE("(%s, %s, %d)\n", debugstr_w(path), debugstr_w(layers), machine);

    if (!path || !*path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!layers || !*layers)
        return SdbDeletePermLayerKeys(path, machine);

    res = RegCreateKeyExW(root, layers_reg_key, 0, NULL, 0, KEY_WRITE, NULL, &hkey, &disp);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }

    res = RegSetValueExW(hkey, path, 0, REG_SZ, (const BYTE *)layers,
                         (lstrlenW(layers) + 1) * sizeof(WCHAR));
    RegCloseKey(hkey);
    if (res != ERROR_SUCCESS)
    {
        SetLastError(res);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI SetPermLayers(LPCWSTR path, LPCWSTR layers, BOOL machine)
{
    return SdbSetPermLayerKeys(path, layers, machine);
}

BOOL WINAPI SetPermLayerStateEx(LPCWSTR path, LPCWSTR layer, DWORD flags, BOOL machine,
                                BOOL enable, DWORD reserved)
{
    WCHAR existing[1024], updated[1024];
    DWORD sz = sizeof(existing);
    BOOL found = FALSE;
    WCHAR *tok, *ctx = NULL;

    TRACE("(%s, %s, %#lx, %d, %d, %#lx)\n", debugstr_w(path), debugstr_w(layer),
          flags, machine, enable, reserved);

    if (!path || !*path || !layer || !*layer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    existing[0] = 0;
    updated[0] = 0;
    SdbGetPermLayerKeys(path, existing, &sz, machine ? GPLK_MACHINE : GPLK_USER);

    tok = wcstok(existing, L" \t", &ctx);
    while (tok)
    {
        if (!wcsicmp(tok, layer))
        {
            found = TRUE;
            if (!enable)
            {
                tok = wcstok(NULL, L" \t", &ctx);
                continue;
            }
        }
        if (updated[0])
            lstrcatW(updated, L" ");
        lstrcatW(updated, tok);
        tok = wcstok(NULL, L" \t", &ctx);
    }

    if (enable && !found)
    {
        if (updated[0])
            lstrcatW(updated, L" ");
        lstrcatW(updated, layer);
    }

    return SdbSetPermLayerKeys(path, updated, machine);
}

BOOL WINAPI SetPermLayerState(LPCWSTR path, LPCWSTR layer, DWORD flags, BOOL machine, BOOL enable)
{
    return SetPermLayerStateEx(path, layer, flags, machine, enable, 0);
}

/* Layer & Matching Engine APIs */
TAGREF WINAPI SdbGetNamedLayer(HSDB hsdb, LPCWSTR name)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    TAGID ti_db, ti_layer;
    TAGREF tr = TAGREF_NULL;

    if (!ctx || !name || !*name)
        return TAGREF_NULL;

    if (ctx->main_db)
    {
        ti_db = SdbFindFirstTag((PDB)ctx->main_db, TAGID_ROOT, TAG_DATABASE);
        if (ti_db != TAGID_NULL)
        {
            ti_layer = SdbFindFirstNamedTag((PDB)ctx->main_db, ti_db, TAG_LAYER, TAG_NAME, name);
            if (ti_layer != TAGID_NULL &&
                SdbTagIDToTagRef(hsdb, (PDB)ctx->main_db, ti_layer, &tr))
                return tr;
        }
    }
    if (ctx->local_db)
    {
        ti_db = SdbFindFirstTag((PDB)ctx->local_db, TAGID_ROOT, TAG_DATABASE);
        if (ti_db != TAGID_NULL)
        {
            ti_layer = SdbFindFirstNamedTag((PDB)ctx->local_db, ti_db, TAG_LAYER, TAG_NAME, name);
            if (ti_layer != TAGID_NULL &&
                SdbTagIDToTagRef(hsdb, (PDB)ctx->local_db, ti_layer, &tr))
                return tr;
        }
    }
    return TAGREF_NULL;
}

TAGREF WINAPI SdbGetLayerTagRef(HSDB hsdb, LPCWSTR name)
{
    return SdbGetNamedLayer(hsdb, name);
}

LPCWSTR WINAPI SdbGetLayerName(HSDB hsdb, TAGREF tr_layer)
{
    PDB pdb;
    TAGID ti, ti_name;

    if (!SdbTagRefToTagID(hsdb, tr_layer, &pdb, &ti))
        return NULL;

    ti_name = SdbFindFirstTag(pdb, ti, TAG_NAME);
    if (ti_name == TAGID_NULL)
        return NULL;
    return SdbGetStringTagPtr(pdb, ti_name);
}

BOOL WINAPI SdbAddLayerTagRefToQuery(PSDBQUERYRESULT query, TAGREF tr_layer, DWORD flags)
{
    DWORD i;

    if (!query || tr_layer == TAGREF_NULL)
        return FALSE;

    for (i = 0; i < query->layer_count && i < SDB_MAX_LAYERS; i++)
    {
        if (query->tr_layers[i] == tr_layer)
            return TRUE;
    }

    if (query->layer_count >= SDB_MAX_LAYERS)
        return FALSE;

    query->tr_layers[query->layer_count++] = tr_layer;
    query->layer_flags |= flags;
    return TRUE;
}

BOOL WINAPI SdbGetMatchingExe(HSDB hsdb, LPCWSTR path, LPCWSTR module_name, LPCWSTR env,
                              DWORD flags, PSDBQUERYRESULT result)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    LPCWSTR exe_name;
    TAGID ti_db, ti_exe;
    TAGREF tr;

    TRACE("(%p, %s, %s, %p, %#lx, %p)\n", hsdb, debugstr_w(path), debugstr_w(module_name),
          env, flags, result);

    if (!ctx || !path || !result)
        return FALSE;

    memset(result, 0, sizeof(*result));
    exe_name = wcsrchr(path, '\\');
    exe_name = exe_name ? exe_name + 1 : path;

    if (ctx->main_db)
    {
        ti_db = SdbFindFirstTag((PDB)ctx->main_db, TAGID_ROOT, TAG_DATABASE);
        if (ti_db != TAGID_NULL)
        {
            ti_exe = SdbFindFirstNamedTag((PDB)ctx->main_db, ti_db, TAG_EXE, TAG_NAME, exe_name);
            while (ti_exe != TAGID_NULL && result->exe_count < SDB_MAX_EXES)
            {
                if (SdbTagIDToTagRef(hsdb, (PDB)ctx->main_db, ti_exe, &tr))
                    result->tr_exes[result->exe_count++] = tr;
                ti_exe = SdbFindNextTag((PDB)ctx->main_db, ti_db, ti_exe);
                while (ti_exe != TAGID_NULL)
                {
                    TAGID tn = SdbFindFirstTag((PDB)ctx->main_db, ti_exe, TAG_NAME);
                    LPCWSTR s = (tn != TAGID_NULL) ? SdbGetStringTagPtr((PDB)ctx->main_db, tn) : NULL;
                    if (s && !wcsicmp(s, exe_name))
                        break;
                    ti_exe = SdbFindNextTag((PDB)ctx->main_db, ti_db, ti_exe);
                }
            }
        }
    }

    return result->exe_count > 0 || result->layer_count > 0;
}

void WINAPI SdbReleaseMatchingExe(HSDB hsdb, TAGREF tr)
{
    TRACE("(%p, %#lx)\n", hsdb, tr);
}

BOOL WINAPI SdbGetDatabaseMatch(HSDB hsdb, LPCWSTR path, HANDLE hfile, PVOID reserved, DWORD flags)
{
    SDBQUERYRESULT qr;

    TRACE("(%p, %s, %p, %p, %#lx)\n", hsdb, debugstr_w(path), hfile, reserved, flags);
    if (!hsdb || !path)
        return FALSE;
    return SdbGetMatchingExe(hsdb, path, NULL, NULL, flags, &qr);
}

BOOL WINAPI SdbGetItemFromItemRef(HSDB hsdb, TAGREF tr_item_ref, TAG tag_id_ref,
                                  PDB *pdb_out, TAGID *ti_out)
{
    PDB pdb = NULL;
    TAGID ti = TAGID_NULL, ti_ref;
    DWORD target_ti;

    if (!SdbTagRefToTagID(hsdb, tr_item_ref, &pdb, &ti))
        return FALSE;

    ti_ref = SdbFindFirstTag(pdb, ti, tag_id_ref);
    if (ti_ref == TAGID_NULL)
        return FALSE;

    target_ti = SdbReadDWORDTag(pdb, ti_ref, TAGID_NULL);
    if (target_ti == TAGID_NULL)
        return FALSE;

    if (pdb_out) *pdb_out = pdb;
    if (ti_out) *ti_out = target_ti;
    return TRUE;
}

BOOL WINAPI SdbGetDllPath(HSDB hsdb, TAGREF tr_dll, LPWSTR path, DWORD path_len)
{
    PDB pdb;
    TAGID ti, ti_name;
    LPCWSTR dll_name;
    WCHAR app_patch[MAX_PATH];

    if (!path || !path_len)
        return FALSE;
    if (!SdbTagRefToTagID(hsdb, tr_dll, &pdb, &ti))
        return FALSE;

    ti_name = SdbFindFirstTag(pdb, ti, TAG_DLLFILE);
    if (ti_name == TAGID_NULL)
        ti_name = SdbFindFirstTag(pdb, ti, TAG_NAME);
    if (ti_name == TAGID_NULL)
        return FALSE;

    dll_name = SdbGetStringTagPtr(pdb, ti_name);
    if (!dll_name)
        return FALSE;

    SdbGetAppPatchDir(hsdb, app_patch, ARRAY_SIZE(app_patch));
    if ((DWORD)(lstrlenW(app_patch) + 1 + lstrlenW(dll_name) + 1) > path_len)
        return FALSE;

    swprintf(path, path_len, L"%s\\%s", app_patch, dll_name);
    return TRUE;
}

BOOL WINAPI SdbBuildCompatEnvVariables(HSDB hsdb, PSDBQUERYRESULT query, LPCWSTR exe_path,
                                       LPCWSTR env_in, LPWSTR *env_out, LPDWORD env_size, DWORD flags)
{
    TRACE("(%p, %p, %s, %p, %p, %p, %#lx)\n", hsdb, query, debugstr_w(exe_path),
          env_in, env_out, env_size, flags);
    if (env_out) *env_out = NULL;
    if (env_size) *env_size = 0;
    return TRUE;
}

void WINAPI SdbDumpSearchPathPartCaches(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
}

/* AppCompat Data Pack / Unpack */
BOOL WINAPI SdbPackAppCompatData(HSDB hsdb, PSDBQUERYRESULT query, PVOID *data, DWORD *size)
{
    SDB_PACKED_DATA *packed;

    TRACE("(%p, %p, %p, %p)\n", hsdb, query, data, size);

    if (!query || !data || !size)
        return FALSE;

    packed = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*packed));
    if (!packed)
        return FALSE;

    packed->size = sizeof(*packed);
    packed->magic = SDB_PACKED_MAGIC;
    packed->query = *query;

    *data = packed;
    *size = sizeof(*packed);
    return TRUE;
}

BOOL WINAPI SdbUnpackAppCompatData(HSDB hsdb, LPCWSTR exe_path, PVOID data, PSDBQUERYRESULT query)
{
    SDB_PACKED_DATA *packed = (SDB_PACKED_DATA *)data;

    TRACE("(%p, %s, %p, %p)\n", hsdb, debugstr_w(exe_path), data, query);

    if (!packed || !query)
        return FALSE;

    if (packed->magic == SDB_PACKED_MAGIC && packed->size >= sizeof(*packed))
    {
        *query = packed->query;
        return TRUE;
    }

    memset(query, 0, sizeof(*query));
    return FALSE;
}

DWORD WINAPI SdbGetAppCompatDataSize(PVOID data)
{
    SDB_PACKED_DATA *packed = (SDB_PACKED_DATA *)data;
    if (!packed)
        return 0;
    return packed->size;
}

BOOL WINAPI SdbUnpackQueryResult(PVOID data, PSDBQUERYRESULT query)
{
    return SdbUnpackAppCompatData(NULL, NULL, data, query);
}

/* Data / Flag / Entry / Patch / Upgrade Queries */
DWORD WINAPI SdbQueryDataExTagID(PDB pdb, TAGID ti_exe, LPCWSTR data_name, LPDWORD data_type,
                                 PVOID buffer, LPDWORD buffer_size, TAGID *ti_data_out)
{
    TAGID ti_data, ti_val, ti_vt;
    DWORD vtype = 0, needed = 0;

    if (!sdb_validate_pdb(pdb) || ti_exe == TAGID_NULL)
        return ERROR_INVALID_PARAMETER;

    if (data_name)
        ti_data = SdbFindFirstNamedTag(pdb, ti_exe, TAG_DATA, TAG_NAME, data_name);
    else
        ti_data = SdbFindFirstTag(pdb, ti_exe, TAG_DATA);

    if (ti_data == TAGID_NULL)
        return ERROR_NOT_FOUND;

    if (ti_data_out)
        *ti_data_out = ti_data;

    ti_vt = SdbFindFirstTag(pdb, ti_data, TAG_DATA_VALUETYPE);
    if (ti_vt != TAGID_NULL)
        vtype = SdbReadDWORDTag(pdb, ti_vt, REG_NONE);

    if ((ti_val = SdbFindFirstTag(pdb, ti_data, TAG_DATA_DWORD)) != TAGID_NULL)
    {
        DWORD val = SdbReadDWORDTag(pdb, ti_val, 0);
        if (!vtype) vtype = REG_DWORD;
        needed = sizeof(DWORD);
        if (data_type) *data_type = vtype;
        if (buffer_size)
        {
            if (!buffer || *buffer_size < needed)
            {
                *buffer_size = needed;
                return ERROR_INSUFFICIENT_BUFFER;
            }
            memcpy(buffer, &val, needed);
            *buffer_size = needed;
        }
        return ERROR_SUCCESS;
    }

    if ((ti_val = SdbFindFirstTag(pdb, ti_data, TAG_DATA_QWORD)) != TAGID_NULL)
    {
        ULONGLONG val = SdbReadQWORDTag(pdb, ti_val, 0);
        if (!vtype) vtype = REG_QWORD;
        needed = sizeof(ULONGLONG);
        if (data_type) *data_type = vtype;
        if (buffer_size)
        {
            if (!buffer || *buffer_size < needed)
            {
                *buffer_size = needed;
                return ERROR_INSUFFICIENT_BUFFER;
            }
            memcpy(buffer, &val, needed);
            *buffer_size = needed;
        }
        return ERROR_SUCCESS;
    }

    if ((ti_val = SdbFindFirstTag(pdb, ti_data, TAG_DATA_STRING)) != TAGID_NULL)
    {
        LPCWSTR str = SdbGetStringTagPtr(pdb, ti_val);
        if (!vtype) vtype = REG_SZ;
        needed = str ? (lstrlenW(str) + 1) * sizeof(WCHAR) : sizeof(WCHAR);
        if (data_type) *data_type = vtype;
        if (buffer_size)
        {
            if (!buffer || *buffer_size < needed)
            {
                *buffer_size = needed;
                return ERROR_INSUFFICIENT_BUFFER;
            }
            if (str)
                memcpy(buffer, str, needed);
            else
                *(WCHAR *)buffer = 0;
            *buffer_size = needed;
        }
        return ERROR_SUCCESS;
    }

    if ((ti_val = SdbFindFirstTag(pdb, ti_data, TAG_DATA_BITS)) != TAGID_NULL)
    {
        PVOID bits = SdbGetBinaryTagData(pdb, ti_val);
        if (!vtype) vtype = REG_BINARY;
        needed = SdbGetTagDataSize(pdb, ti_val);
        if (data_type) *data_type = vtype;
        if (buffer_size)
        {
            if (!buffer || *buffer_size < needed)
            {
                *buffer_size = needed;
                return ERROR_INSUFFICIENT_BUFFER;
            }
            if (bits && needed)
                memcpy(buffer, bits, needed);
            *buffer_size = needed;
        }
        return ERROR_SUCCESS;
    }

    return ERROR_NOT_FOUND;
}

DWORD WINAPI SdbQueryDataEx(HSDB hsdb, TAGREF tr_exe, LPCWSTR data_name, LPDWORD data_type,
                            PVOID buffer, LPDWORD buffer_size, TAGREF *tr_data_out)
{
    PDB pdb = NULL;
    TAGID ti = TAGID_NULL, ti_data = TAGID_NULL;
    DWORD err;

    if (!SdbTagRefToTagID(hsdb, tr_exe, &pdb, &ti))
        return ERROR_INVALID_PARAMETER;

    err = SdbQueryDataExTagID(pdb, ti, data_name, data_type, buffer, buffer_size, &ti_data);
    if (err == ERROR_SUCCESS && tr_data_out && ti_data != TAGID_NULL)
        SdbTagIDToTagRef(hsdb, pdb, ti_data, tr_data_out);
    return err;
}

DWORD WINAPI SdbQueryData(HSDB hsdb, TAGREF tr_exe, LPCWSTR data_name, LPDWORD data_type,
                          PVOID buffer, LPDWORD buffer_size)
{
    return SdbQueryDataEx(hsdb, tr_exe, data_name, data_type, buffer, buffer_size, NULL);
}

BOOL WINAPI SdbQueryContext(HSDB hsdb, PSDBQUERYRESULT query, LPCWSTR path, DWORD flags, PVOID out)
{
    TRACE("(%p, %p, %s, %#lx, %p)\n", hsdb, query, debugstr_w(path), flags, out);
    if (!sdb_validate_hsdb(hsdb) || !query)
        return FALSE;
    return TRUE;
}

BOOL WINAPI SdbQueryName(HSDB hsdb, LPCWSTR name, PVOID result)
{
    TRACE("(%p, %s, %p)\n", hsdb, debugstr_w(name), result);
    if (!sdb_validate_hsdb(hsdb) || !name)
        return FALSE;
    return FALSE;
}

BOOL WINAPI SdbQueryFlagMask(HSDB hsdb, PSDBQUERYRESULT query, TAG flag_tag,
                             ULONGLONG *mask_out, PVOID *flag_info_out)
{
    ULONGLONG mask = 0;
    DWORD i;

    TRACE("(%p, %p, %#x, %p, %p)\n", hsdb, query, flag_tag, mask_out, flag_info_out);

    if (!mask_out)
        return FALSE;
    *mask_out = 0;
    if (flag_info_out)
        *flag_info_out = NULL;

    if (!sdb_validate_hsdb(hsdb) || !query)
        return FALSE;

    for (i = 0; i < query->exe_count && i < SDB_MAX_EXES; i++)
    {
        PDB pdb;
        TAGID ti, ti_f;
        if (!SdbTagRefToTagID(hsdb, query->tr_exes[i], &pdb, &ti))
            continue;
        ti_f = SdbFindFirstTag(pdb, ti, flag_tag);
        if (ti_f != TAGID_NULL)
            mask |= SdbReadQWORDTag(pdb, ti_f, 0);
    }

    *mask_out = mask;
    return TRUE;
}

BOOL WINAPI SdbQueryFlagInfo(PVOID flag_info, TAG flag_tag, ULONGLONG flag_mask, PVOID *info_out)
{
    SDB_FLAG_INFO_HEADER *hdr = (SDB_FLAG_INFO_HEADER *)flag_info;

    TRACE("(%p, %#x, %#I64x, %p)\n", flag_info, flag_tag, flag_mask, info_out);

    if (info_out)
        *info_out = NULL;
    if (!hdr || hdr->count <= 0)
        return FALSE;
    return FALSE;
}

void WINAPI SdbFreeFlagInfo(PVOID flag_info)
{
    HeapFree(GetProcessHeap(), 0, flag_info);
}

BOOL WINAPI SdbQueryBlockUpgrade(HSDB hsdb, TAGREF tr_exe, BOOL *block_out)
{
    PDB pdb;
    TAGID ti;

    if (!block_out)
        return FALSE;
    *block_out = FALSE;

    if (!SdbTagRefToTagID(hsdb, tr_exe, &pdb, &ti))
        return FALSE;

    if (SdbFindFirstTag(pdb, ti, TAG_BLOCK_UPGRADE) != TAGID_NULL)
        *block_out = TRUE;
    return TRUE;
}

BOOL WINAPI SdbQueryReinstallUpgrade(HSDB hsdb, TAGREF tr_exe, BOOL *reinstall_out)
{
    PDB pdb;
    TAGID ti;

    if (!reinstall_out)
        return FALSE;
    *reinstall_out = FALSE;

    if (!SdbTagRefToTagID(hsdb, tr_exe, &pdb, &ti))
        return FALSE;

    if (SdbFindFirstTag(pdb, ti, TAG_REINSTALL_UPGRADE) != TAGID_NULL)
        *reinstall_out = TRUE;
    return TRUE;
}

BOOL WINAPI SdbReadEntryInformation(HSDB hsdb, TAGREF tr_exe, PVOID entry_info)
{
    PDB pdb;
    TAGID ti, ti_id;

    TRACE("(%p, %#lx, %p)\n", hsdb, tr_exe, entry_info);

    if (!entry_info || !SdbTagRefToTagID(hsdb, tr_exe, &pdb, &ti))
        return FALSE;

    ti_id = SdbFindFirstTag(pdb, ti, TAG_EXE_ID);
    if (ti_id != TAGID_NULL)
        SdbReadBinaryTag(pdb, ti_id, (PBYTE)entry_info, sizeof(GUID));
    return TRUE;
}

BOOL WINAPI SdbGetEntryFlags(const GUID *guid, LPDWORD flags)
{
    WCHAR guid_str[64];
    HKEY hkey;
    DWORD type = 0, val = 0, cb = sizeof(val);
    LONG res;

    if (!flags)
        return FALSE;
    *flags = 0;

    if (!guid || !SdbGUIDToString(guid, guid_str, ARRAY_SIZE(guid_str)))
        return FALSE;

    res = RegOpenKeyExW(HKEY_CURRENT_USER, entry_flags_reg_key, 0, KEY_READ, &hkey);
    if (res != ERROR_SUCCESS)
        return FALSE;

    res = RegQueryValueExW(hkey, guid_str, NULL, &type, (LPBYTE)&val, &cb);
    RegCloseKey(hkey);
    if (res == ERROR_SUCCESS && type == REG_DWORD)
    {
        *flags = val;
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI SdbSetEntryFlags(const GUID *guid, DWORD flags)
{
    WCHAR guid_str[64];
    HKEY hkey;
    DWORD disp;
    LONG res;

    if (!guid || !SdbGUIDToString(guid, guid_str, ARRAY_SIZE(guid_str)))
        return FALSE;

    res = RegCreateKeyExW(HKEY_CURRENT_USER, entry_flags_reg_key, 0, NULL, 0,
                          KEY_WRITE, NULL, &hkey, &disp);
    if (res != ERROR_SUCCESS)
        return FALSE;

    res = RegSetValueExW(hkey, guid_str, 0, REG_DWORD, (const BYTE *)&flags, sizeof(flags));
    RegCloseKey(hkey);
    return res == ERROR_SUCCESS;
}

BOOL WINAPI SdbReadPatchBits(HSDB hsdb, TAGREF tr_patch, PVOID buffer, LPDWORD buffer_size)
{
    PDB pdb;
    TAGID ti, ti_bits;
    DWORD sz;

    if (!buffer_size || !SdbTagRefToTagID(hsdb, tr_patch, &pdb, &ti))
        return FALSE;

    ti_bits = SdbFindFirstTag(pdb, ti, TAG_PATCH_BITS);
    if (ti_bits == TAGID_NULL)
        return FALSE;

    sz = SdbGetTagDataSize(pdb, ti_bits);
    if (!buffer || *buffer_size < sz)
    {
        *buffer_size = sz;
        return FALSE;
    }

    *buffer_size = sz;
    return SdbReadBinaryTag(pdb, ti_bits, (PBYTE)buffer, sz);
}

BOOL WINAPI SdbLoadString(HINSTANCE hinst, UINT id, LPWSTR buf, int buf_len)
{
    HRSRC hrsrc;
    HGLOBAL hglob;
    const WORD *p;
    UINT idx, i;

    if (!buf || buf_len <= 0)
        return FALSE;
    buf[0] = 0;
    if (!hinst)
        return FALSE;

    hrsrc = FindResourceW(hinst, (LPCWSTR)(ULONG_PTR)((id >> 4) + 1), (LPCWSTR)(ULONG_PTR)6 /* RT_STRING */);
    if (!hrsrc)
        return FALSE;
    hglob = LoadResource(hinst, hrsrc);
    if (!hglob)
        return FALSE;
    p = LockResource(hglob);
    if (!p)
        return FALSE;

    idx = id & 0x0F;
    for (i = 0; i < idx; i++)
        p += 1 + *p;

    if (*p)
    {
        int copy_len = *p;
        if (copy_len >= buf_len)
            copy_len = buf_len - 1;
        memcpy(buf, p + 1, copy_len * sizeof(WCHAR));
        buf[copy_len] = 0;
        return TRUE;
    }
    return FALSE;
}

/* MSI Package & Transform APIs */
TAGREF WINAPI SdbFindFirstMsiPackage(HSDB hsdb, const GUID *package_id, const GUID *unused,
                                     PFIND_INFO find_info)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    TAGID ti;
    TAGREF tr = TAGREF_NULL;

    if (!ctx || !package_id || !find_info || !ctx->main_db)
        return TAGREF_NULL;

    ti = SdbFindFirstGUIDIndexedTag((PDB)ctx->main_db, TAG_MSI_PACKAGE, TAG_MSI_PACKAGE_ID,
                                    package_id, find_info);
    if (ti == TAGID_NULL)
        return TAGREF_NULL;

    SdbTagIDToTagRef(hsdb, (PDB)ctx->main_db, ti, &tr);
    return tr;
}

TAGREF WINAPI SdbFindFirstMsiPackage_Str(HSDB hsdb, LPCWSTR package_id_str, LPCWSTR unused,
                                         PFIND_INFO find_info)
{
    GUID guid;

    if (!package_id_str || !SdbGUIDFromString(package_id_str, &guid))
        return TAGREF_NULL;

    return SdbFindFirstMsiPackage(hsdb, &guid, NULL, find_info);
}

TAGREF WINAPI SdbFindNextMsiPackage(HSDB hsdb, PFIND_INFO find_info)
{
    struct sdb_ctx *ctx = sdb_validate_hsdb(hsdb);
    TAGID ti;
    TAGREF tr = TAGREF_NULL;

    if (!ctx || !find_info || !ctx->main_db)
        return TAGREF_NULL;

    ti = SdbFindNextGUIDIndexedTag((PDB)ctx->main_db, find_info);
    if (ti == TAGID_NULL)
        return TAGREF_NULL;

    SdbTagIDToTagRef(hsdb, (PDB)ctx->main_db, ti, &tr);
    return tr;
}

TAGID WINAPI SdbFindMsiPackageByID(PDB pdb, const GUID *package_id)
{
    FIND_INFO fi;

    if (!sdb_validate_pdb(pdb) || !package_id)
        return TAGID_NULL;

    return SdbFindFirstGUIDIndexedTag(pdb, TAG_MSI_PACKAGE, TAG_MSI_PACKAGE_ID, package_id, &fi);
}

TAGREF WINAPI SdbFindCustomActionForPackage(HSDB hsdb, TAGREF tr_pkg, LPCWSTR action_name)
{
    PDB pdb;
    TAGID ti, ti_ca;
    TAGREF tr = TAGREF_NULL;

    if (!action_name || !SdbTagRefToTagID(hsdb, tr_pkg, &pdb, &ti))
        return TAGREF_NULL;

    ti_ca = SdbFindFirstNamedTag(pdb, ti, TAG_MSI_CUSTOM_ACTION, TAG_NAME, action_name);
    if (ti_ca == TAGID_NULL)
        return TAGREF_NULL;

    SdbTagIDToTagRef(hsdb, pdb, ti_ca, &tr);
    return tr;
}

BOOL WINAPI SdbGetMsiPackageInformation(HSDB hsdb, TAGREF tr_pkg, PVOID info)
{
    PDB pdb;
    TAGID ti;

    TRACE("(%p, %#lx, %p)\n", hsdb, tr_pkg, info);
    if (!info || !SdbTagRefToTagID(hsdb, tr_pkg, &pdb, &ti))
        return FALSE;
    return TRUE;
}

BOOL WINAPI SdbEnumMsiTransforms(HSDB hsdb, TAGREF tr_pkg, TAGREF *tr_transforms, LPDWORD count)
{
    PDB pdb;
    TAGID ti, ti_ref;
    DWORD found = 0, max_count;

    if (!count || !SdbTagRefToTagID(hsdb, tr_pkg, &pdb, &ti))
        return FALSE;

    max_count = *count;
    ti_ref = SdbFindFirstTag(pdb, ti, TAG_MSI_TRANSFORM_REF);
    while (ti_ref != TAGID_NULL)
    {
        if (tr_transforms && found < max_count)
            SdbTagIDToTagRef(hsdb, pdb, ti_ref, &tr_transforms[found]);
        found++;
        ti_ref = SdbFindNextTag(pdb, ti, ti_ref);
    }

    *count = found;
    return found > 0;
}

BOOL WINAPI SdbReadMsiTransformInfo(HSDB hsdb, TAGREF tr_transform, PVOID info)
{
    PDB pdb;
    TAGID ti;

    TRACE("(%p, %#lx, %p)\n", hsdb, tr_transform, info);
    if (!info || !SdbTagRefToTagID(hsdb, tr_transform, &pdb, &ti))
        return FALSE;
    return TRUE;
}

BOOL WINAPI SdbCreateMsiTransformFile(HSDB hsdb, LPCWSTR dest_path, PVOID transform_info)
{
    TRACE("(%p, %s, %p)\n", hsdb, debugstr_w(dest_path), transform_info);
    if (!sdb_validate_hsdb(hsdb) || !dest_path)
        return FALSE;
    return FALSE;
}

/* Apphelp Details / Info / URL / Dialog / Notify / Debug APIs */
PDB WINAPI SdbOpenApphelpDetailsDatabase(LPCWSTR path)
{
    WCHAR default_path[MAX_PATH];

    if (path && *path)
        return SdbOpenDatabase(path, DOS_PATH);

    if (SdbGetPathSystemSdb(default_path, ARRAY_SIZE(default_path), L"apphelp.sdb", NULL))
        return SdbOpenDatabase(default_path, DOS_PATH);
    return NULL;
}

PDB WINAPI SdbOpenApphelpDetailsDatabaseSP(void)
{
    return SdbOpenApphelpDetailsDatabase(NULL);
}

HMODULE WINAPI SdbOpenApphelpResourceFile(LPCWSTR path)
{
    if (!path || !*path)
        return NULL;
    return LoadLibraryExW(path, NULL, LOAD_LIBRARY_AS_DATAFILE);
}

HAPPHELPINFOCONTEXT WINAPI SdbOpenApphelpInformationByID(HSDB hsdb, const GUID *db_guid,
                                                         DWORD htmlhelp_id)
{
    SDB_APPHELP_INFO_CTX *ctx;

    TRACE("(%p, %s, %lu)\n", hsdb, debugstr_guid(db_guid), htmlhelp_id);

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
        return NULL;

    ctx->magic = SDB_AHINFO_MAGIC;
    ctx->hsdb = hsdb;
    if (db_guid)
        ctx->db_guid = *db_guid;
    ctx->htmlhelp_id = htmlhelp_id;
    return (HAPPHELPINFOCONTEXT)ctx;
}

HAPPHELPINFOCONTEXT WINAPI SdbOpenApphelpInformation(const GUID *db_guid, const GUID *exe_id)
{
    SDB_APPHELP_INFO_CTX *ctx;

    TRACE("(%s, %s)\n", debugstr_guid(db_guid), debugstr_guid(exe_id));

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
        return NULL;

    ctx->magic = SDB_AHINFO_MAGIC;
    if (db_guid) ctx->db_guid = *db_guid;
    if (exe_id) ctx->exe_id = *exe_id;
    return (HAPPHELPINFOCONTEXT)ctx;
}

BOOL WINAPI SdbCloseApphelpInformation(HAPPHELPINFOCONTEXT info_ctx)
{
    SDB_APPHELP_INFO_CTX *ctx = (SDB_APPHELP_INFO_CTX *)info_ctx;

    if (!ctx || ctx->magic != SDB_AHINFO_MAGIC)
        return FALSE;

    if (ctx->details_pdb)
        SdbCloseDatabase(ctx->details_pdb);
    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
    return TRUE;
}

DWORD WINAPI SdbQueryApphelpInformation(HAPPHELPINFOCONTEXT info_ctx, DWORD info_class,
                                        PVOID buffer, DWORD buffer_size)
{
    SDB_APPHELP_INFO_CTX *ctx = (SDB_APPHELP_INFO_CTX *)info_ctx;

    TRACE("(%p, %lu, %p, %lu)\n", info_ctx, info_class, buffer, buffer_size);

    if (!ctx || ctx->magic != SDB_AHINFO_MAGIC)
        return 0;

    if (buffer && buffer_size)
        memset(buffer, 0, buffer_size);
    return 0;
}

BOOL WINAPI SdbReadApphelpData(HSDB hsdb, TAGREF tr_exe, PAPPHELP_DATA data)
{
    PDB pdb;
    TAGID ti, ti_ah, ti_val;

    if (!data || !SdbTagRefToTagID(hsdb, tr_exe, &pdb, &ti))
        return FALSE;

    ti_ah = SdbFindFirstTag(pdb, ti, TAG_APPHELP);
    if (ti_ah == TAGID_NULL)
        return FALSE;

    memset(data, 0, sizeof(*data));
    data->size = sizeof(*data);

    ti_val = SdbFindFirstTag(pdb, ti_ah, TAG_HTMLHELPID);
    if (ti_val != TAGID_NULL)
        data->htmlhelp_id = SdbReadDWORDTag(pdb, ti_val, 0);

    ti_val = SdbFindFirstTag(pdb, ti_ah, TAG_PROBLEMSEVERITY);
    if (ti_val != TAGID_NULL)
        data->severity = SdbReadDWORDTag(pdb, ti_val, 0);

    ti_val = SdbFindFirstTag(pdb, ti_ah, TAG_FLAGS);
    if (ti_val != TAGID_NULL)
        data->flags = SdbReadDWORDTag(pdb, ti_val, 0);

    return TRUE;
}

TAGID WINAPI SdbReadApphelpDetailsData(PDB pdb, PAPPHELP_DATA data)
{
    FIND_INFO fi;

    if (!sdb_validate_pdb(pdb) || !data || !data->htmlhelp_id)
        return TAGID_NULL;

    return SdbFindFirstDWORDIndexedTag(pdb, TAG_APPHELP, TAG_HTMLHELPID, data->htmlhelp_id, &fi);
}

BOOL WINAPI SdbEscapeApphelpURL(LPCWSTR src, LPWSTR dst, DWORD dst_len)
{
    DWORD pos = 0;

    if (!src || !dst || !dst_len)
        return FALSE;

    while (*src && pos + 1 < dst_len)
    {
        WCHAR ch = *src++;
        if (iswalnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~')
        {
            dst[pos++] = ch;
        }
        else if (pos + 3 < dst_len)
        {
            static const WCHAR hex[] = L"0123456789ABCDEF";
            dst[pos++] = '%';
            dst[pos++] = hex[(ch >> 4) & 0xF];
            dst[pos++] = hex[ch & 0xF];
        }
        else
        {
            dst[pos] = 0;
            return FALSE;
        }
    }
    dst[pos] = 0;
    return *src == 0;
}

BOOL WINAPI SdbCreateHelpCenterURL(LPCWSTR base_url, LPWSTR out_url, DWORD out_len,
                                   LPCWSTR param1, LPCWSTR param2, DWORD flags)
{
    if (!out_url || !out_len)
        return FALSE;

    if (!base_url || !*base_url)
    {
        out_url[0] = 0;
        return FALSE;
    }

    lstrcpynW(out_url, base_url, out_len);
    return TRUE;
}

BOOL WINAPI SdbShowApphelpDialog(PAPPHELP_DATA data, LPCWSTR exe_path, HWND hwnd, BOOL no_ui)
{
    TRACE("(%p, %s, %p, %d)\n", data, debugstr_w(exe_path), hwnd, no_ui);
    return TRUE;
}

BOOL WINAPI SdbShowApphelpFromQuery(HSDB hsdb, PSDBQUERYRESULT query, LPCWSTR exe_path,
                                    HWND hwnd, DWORD flags)
{
    TRACE("(%p, %p, %s, %p, %#lx)\n", hsdb, query, debugstr_w(exe_path), hwnd, flags);
    return TRUE;
}

BOOL WINAPI SdbApphelpNotify(HSDB hsdb, PVOID data, DWORD flags, PVOID reserved)
{
    TRACE("(%p, %p, %#lx, %p)\n", hsdb, data, flags, reserved);
    return TRUE;
}

BOOL WINAPI SdbApphelpNotifyEx(HSDB hsdb, PVOID data, DWORD flags, PVOID reserved1, PVOID reserved2)
{
    TRACE("(%p, %p, %#lx, %p, %p)\n", hsdb, data, flags, reserved1, reserved2);
    return TRUE;
}

BOOL WINAPI SdbApphelpNotifyEx2(HSDB hsdb, PVOID data, DWORD flags, PVOID reserved)
{
    TRACE("(%p, %p, %#lx, %p)\n", hsdb, data, flags, reserved);
    return TRUE;
}

BOOL WINAPI SdbGetShowDebugInfoOption(void)
{
    return FALSE;
}

DWORD WINAPI SdbGetShowDebugInfoOptionValue(void)
{
    return 0;
}

BOOL WINAPI SdbSetApphelpDebugParameters(DWORD p1, DWORD p2, DWORD p3, DWORD p4, DWORD p5)
{
    TRACE("(%#lx, %#lx, %#lx, %#lx, %#lx)\n", p1, p2, p3, p4, p5);
    return TRUE;
}
