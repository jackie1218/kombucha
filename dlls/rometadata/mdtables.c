/*
 * IMetaDataTables, IMetaDataImport2, IMetaDataAssemblyImport implementation
 *
 * Copyright 2025-2026 Vibhav Pant
 * Copyright 2026 Vibhav Pant for CodeWeavers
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

#include <assert.h>
#include <stdarg.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "objbase.h"
#include "cor.h"
#include "rometadataapi.h"
#include "wine/debug.h"

#include "rometadatapriv.h"

WINE_DEFAULT_DEBUG_CHANNEL(rometadata);

struct metadata_tables
{
    IMetaDataTables IMetaDataTables_iface;
    IMetaDataImport2 IMetaDataImport2_iface;
    IMetaDataAssemblyImport IMetaDataAssemblyImport_iface;
    LONG ref;

    assembly_t *assembly;
};

static inline struct metadata_tables *impl_from_IMetaDataTables(IMetaDataTables *iface)
{
    return CONTAINING_RECORD(iface, struct metadata_tables, IMetaDataTables_iface);
}

static HRESULT WINAPI tables_QueryInterface(IMetaDataTables *iface, REFIID iid, void **out)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_guid(iid), out);

    if (!out) return E_POINTER;
    *out = NULL;
    if (!iid) return E_INVALIDARG;

    if (IsEqualGUID(&IID_IUnknown, iid) || IsEqualGUID(&IID_IMetaDataTables, iid))
    {
        IMetaDataTables_AddRef((*out = iface));
        return S_OK;
    }
    if (IsEqualGUID(&IID_IMetaDataImport, iid) || IsEqualGUID(&IID_IMetaDataImport2, iid))
    {
        IMetaDataImport2_AddRef((*out = &impl->IMetaDataImport2_iface));
        return S_OK;
    }
    if (IsEqualGUID(&IID_IMetaDataAssemblyImport, iid))
    {
        IMetaDataAssemblyImport_AddRef((*out = &impl->IMetaDataAssemblyImport_iface));
        return S_OK;
    }

    *out = NULL;
    FIXME("%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid(iid));
    return E_NOINTERFACE;
}

static ULONG WINAPI tables_AddRef(IMetaDataTables *iface)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    ULONG ref = InterlockedIncrement(&impl->ref);

    TRACE("(%p)\n", impl);

    return ref;
}

static ULONG WINAPI tables_Release(IMetaDataTables *iface)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    ULONG ref = InterlockedDecrement(&impl->ref);

    TRACE("(%p)\n", iface);

    if (!ref)
    {
        assembly_free(impl->assembly);
        free(impl);
    }
    return ref;
}

static HRESULT get_heap_size(IMetaDataTables *iface, enum heap_type type, ULONG *size)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    *size = assembly_get_heap_size(impl->assembly, type);
    return S_OK;
}

static HRESULT WINAPI tables_GetStringHeapSize(IMetaDataTables *iface, ULONG *size)
{
    TRACE("(%p, %p)\n", iface, size);
    return get_heap_size(iface, HEAP_STRING, size);
}

static HRESULT WINAPI tables_GetBlobHeapSize(IMetaDataTables *iface, ULONG *size)
{
    TRACE("(%p, %p)\n", iface, size);
    return get_heap_size(iface, HEAP_BLOB, size);
}

static HRESULT WINAPI tables_GetGuidHeapSize(IMetaDataTables *iface, ULONG *size)
{
    TRACE("(%p, %p)\n", iface, size);
    return get_heap_size(iface, HEAP_GUID, size);
}

static HRESULT WINAPI tables_GetUserStringHeapSize(IMetaDataTables *iface, ULONG *size)
{
    TRACE("(%p, %p)\n", iface, size);
    return get_heap_size(iface, HEAP_USER_STRING, size);
}

static HRESULT WINAPI tables_GetNumTables(IMetaDataTables *iface, ULONG *size)
{
    TRACE("(%p, %p)\n", iface, size);

    /* This returns the number of tables known to the metadata parser, not the number of tables that exist in this
     * assembly. */
    *size = 45;
    return S_OK;
}

static HRESULT WINAPI tables_GetTableIndex(IMetaDataTables *iface, ULONG token, ULONG *idx)
{
    ULONG table_idx;

    TRACE("(%p, %#lx, %p)\n", iface, token, idx);

    if (!idx) return E_INVALIDARG;
    table_idx = TypeFromToken(token) >> 24;
    if (table_idx >= TABLE_MAX) return E_INVALIDARG;
    *idx = table_idx;
    return S_OK;
}

static HRESULT WINAPI tables_GetTableInfo(IMetaDataTables *iface, ULONG idx_tbl, ULONG *row_size, ULONG *num_rows,
                                          ULONG *num_cols, ULONG *idx_key, const char **name)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    struct metadata_table_info table;
    HRESULT hr;

    TRACE("(%p, %lu, %p, %p, %p, %p, %p)\n", iface, idx_tbl, row_size, num_rows, num_cols, idx_key, name);

    if (FAILED(hr = assembly_get_table(impl->assembly, idx_tbl, &table))) return hr;

    *row_size = table.row_size;
    *num_rows = table.num_rows;
    *num_cols = table.num_columns;
    *idx_key = table.key_idx;
    *name = table.name;
    return S_OK;
}

static HRESULT WINAPI tables_GetColumnInfo(IMetaDataTables *iface, ULONG idx_tbl, ULONG idx_col, ULONG *offset,
                                           ULONG *col_size, ULONG *type, const char **name)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    struct metadata_column_info column;
    HRESULT hr;

    TRACE("(%p, %lu, %lu, %p, %p, %p, %p)\n", iface, idx_tbl, idx_col, offset, col_size, type, name);

    if (FAILED(hr = assembly_get_column(impl->assembly, idx_tbl, idx_col, &column))) return hr;

    *offset = column.offset;
    *col_size = column.size;
    *type = column.type;
    *name = column.name;
    return S_OK;
}

static HRESULT WINAPI tables_GetCodedTokenInfo(IMetaDataTables *iface, ULONG type, ULONG *tokens_len,
                                               const ULONG **tokens, const char **name)
{
    FIXME("(%p, %lu, %p, %p, %p) stub!\n", iface, type, tokens_len, tokens, name);
    return E_NOTIMPL;
}

static HRESULT WINAPI tables_GetRow(IMetaDataTables *iface, ULONG idx_tbl, ULONG idx_row, const BYTE *row)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    struct metadata_table_info table;
    HRESULT hr;

    TRACE("(%p, %lu, %lu, %p)\n", iface, idx_tbl, idx_row, row);

    if (FAILED(hr = assembly_get_table(impl->assembly, idx_tbl, &table))) return hr;

    if (!table.start || !idx_row || idx_row > table.num_rows) return E_INVALIDARG;
    idx_row--; /* Row indices are 1-based. */
    *(const BYTE **)row = table.start + (size_t)table.row_size * idx_row;
    return S_OK;
}

static HRESULT WINAPI tables_GetColumn(IMetaDataTables *iface, ULONG idx_tbl, ULONG idx_col, ULONG idx_row, ULONG *val)
{
    ULONG raw_val = 0, offset, size, type;
    const BYTE *row = NULL;
    const char *name;
    HRESULT hr;

    TRACE("(%p, %lu, %lu, %lu, %p)\n", iface, idx_tbl, idx_col, idx_row, val);

    if (FAILED(hr = IMetaDataTables_GetRow(iface, idx_tbl, idx_row, (BYTE *)&row))) return hr;
    if (FAILED(hr = IMetaDataTables_GetColumnInfo(iface, idx_tbl, idx_col, &offset, &size, &type, &name))) return hr;

    memcpy(&raw_val, row + offset, size);
    if (type >= 64 && type <= 95) /* IsCodedTokenType */
    {
        if (FAILED(hr = metadata_coded_value_as_token(idx_tbl, idx_col, raw_val, &raw_val)))
            return hr;
    }
    *val = raw_val;
    return S_OK;
}

static HRESULT WINAPI tables_GetString(IMetaDataTables *iface, ULONG idx, const char **str)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    TRACE("(%p, %lu, %p)\n", iface, idx, str);
    return (*str = assembly_get_string(impl->assembly, idx)) ? S_OK : E_INVALIDARG;
}

static HRESULT WINAPI tables_GetBlob(IMetaDataTables *iface, ULONG idx, ULONG *size, const BYTE **blob)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    TRACE("(%p, %lu, %p, %p)\n", iface, idx, size, blob);
    return assembly_get_blob(impl->assembly, idx, blob, size);
}

static HRESULT WINAPI tables_GetGuid(IMetaDataTables *iface, ULONG idx, const GUID **guid)
{
    struct metadata_tables *impl = impl_from_IMetaDataTables(iface);
    TRACE("(%p, %lu, %p)!\n", iface, idx, guid);
    return (*guid = assembly_get_guid(impl->assembly, idx)) ? S_OK : E_INVALIDARG;
}

static HRESULT WINAPI tables_GetUserString(IMetaDataTables *iface, ULONG idx, ULONG *size, const BYTE **string)
{
    FIXME("%p %lu %p %p stub!\n", iface, idx, size, string);
    return E_NOTIMPL;
}

static HRESULT WINAPI tables_GetNextString(IMetaDataTables *iface, ULONG idx, ULONG *next)
{
    FIXME("(%p, %lu, %p): stub!\n", iface, idx, next);
    return E_NOTIMPL;
}

static HRESULT WINAPI tables_GetNextBlob(IMetaDataTables *iface, ULONG idx, ULONG *next)
{
    FIXME("(%p, %lu, %p): stub!\n", iface, idx, next);
    return E_NOTIMPL;
}

static HRESULT WINAPI tables_GetNextGuid(IMetaDataTables *iface, ULONG idx, ULONG *next)
{
    FIXME("(%p, %lu, %p): stub!\n", iface, idx, next);
    return E_NOTIMPL;
}

static HRESULT WINAPI tables_GetNextUserString(IMetaDataTables *iface, ULONG idx, ULONG *next)
{
    FIXME("(%p, %lu, %p): stub!\n", iface, idx, next);
    return E_NOTIMPL;
}

static const struct IMetaDataTablesVtbl tables_vtbl =
{
    tables_QueryInterface,
    tables_AddRef,
    tables_Release,
    tables_GetStringHeapSize,
    tables_GetBlobHeapSize,
    tables_GetGuidHeapSize,
    tables_GetUserStringHeapSize,
    tables_GetNumTables,
    tables_GetTableIndex,
    tables_GetTableInfo,
    tables_GetColumnInfo,
    tables_GetCodedTokenInfo,
    tables_GetRow,
    tables_GetColumn,
    tables_GetString,
    tables_GetBlob,
    tables_GetGuid,
    tables_GetUserString,
    tables_GetNextString,
    tables_GetNextBlob,
    tables_GetNextGuid,
    tables_GetNextUserString,
};

static inline struct metadata_tables *impl_from_IMetaDataImport2(IMetaDataImport2 *iface)
{
    return CONTAINING_RECORD(iface, struct metadata_tables, IMetaDataImport2_iface);
}

static HRESULT WINAPI import_QueryInterface(IMetaDataImport2 *iface, REFIID iid, void **out)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    return IMetaDataTables_QueryInterface(&impl->IMetaDataTables_iface, iid, out);
}

static ULONG WINAPI import_AddRef(IMetaDataImport2 *iface)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    return IMetaDataTables_AddRef(&impl->IMetaDataTables_iface);
}

static ULONG WINAPI import_Release(IMetaDataImport2 *iface)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    return IMetaDataTables_Release(&impl->IMetaDataTables_iface);
}

enum token_enum_type
{
    TOKEN_ENUM_RANGE,
    TOKEN_ENUM_LIST
};
struct token_enum
{
    enum token_enum_type type;
    ULONG pos;

    union
    {
        struct
        {
            CorTokenType token_type;
            ULONG start;
            ULONG end;
        } range;
        struct
        {
            ULONG count;
            mdToken tokens[1];
        } list;
    } data;
};

static HRESULT token_enum_range_create(HCORENUM *out, CorTokenType type, ULONG row_start, ULONG row_end)
{
    struct token_enum *md_enum;

    assert(row_start <= row_end);
    if (!(md_enum = calloc(1, sizeof(*md_enum)))) return E_OUTOFMEMORY;
    md_enum->type = TOKEN_ENUM_RANGE;
    md_enum->data.range.token_type = type;
    md_enum->pos = md_enum->data.range.start = row_start;
    md_enum->data.range.end = row_end;
    *out = md_enum;
    return S_OK;
}

static HRESULT token_enum_list_create(HCORENUM *out, ULONG count, const mdToken *tokens)
{
    struct token_enum *md_enum;

    assert(tokens && count);
    if (!(md_enum = calloc(1, offsetof(struct token_enum, data.list.tokens[count])))) return E_OUTOFMEMORY;
    md_enum->type = TOKEN_ENUM_LIST;
    md_enum->pos = 0;
    md_enum->data.list.count = count;
    memcpy(md_enum->data.list.tokens, tokens, count * sizeof(*tokens));
    *out = md_enum;
    return S_OK;
}

static HRESULT token_enum_get_entries(struct token_enum *henum, mdToken *buf, ULONG buf_len, ULONG *buf_written)
{
    ULONG n = 0;

    if (buf_len && !buf) return E_INVALIDARG;

    switch (henum->type)
    {
    case TOKEN_ENUM_RANGE:
        while (henum->pos <= henum->data.range.end && n < buf_len)
            buf[n++] = TokenFromRid(henum->pos++, henum->data.range.token_type);
        break;
    case TOKEN_ENUM_LIST:
        if (henum->pos < henum->data.list.count)
        {
            n = min(buf_len, henum->data.list.count - henum->pos);
            if (n)
            {
                memcpy(buf, &henum->data.list.tokens[henum->pos], n * sizeof(*buf));
                henum->pos += n;
            }
        }
        break;
    }

    if (buf_written)
        *buf_written = n;
    return !!n ? S_OK : S_FALSE;
}

struct token_array
{
    ULONG count;
    ULONG size;
    mdToken *buf;
};

static HRESULT token_array_init(struct token_array *arr)
{
    if (!((arr->buf = malloc(8 * sizeof(*arr->buf))))) return E_OUTOFMEMORY;
    arr->count = 0;
    arr->size = 8;
    return S_OK;
}

static void token_array_free(struct token_array arr)
{
    free(arr.buf);
}

static HRESULT token_array_append(struct token_array *arr, mdToken token)
{
    if (arr->count == arr->size)
    {
        ULONG size = arr->size * 2;
        void *tmp;

        if (!((tmp = realloc(arr->buf, size * sizeof(*arr->buf))))) return E_OUTOFMEMORY;
        arr->size = size;
        arr->buf = tmp;
    }

    arr->buf[arr->count++] = token;
    return S_OK;
}

static HRESULT token_array_to_enum(const struct token_array *arr, HCORENUM *out)
{
    HRESULT hr;

    if (arr->count && FAILED((hr = token_enum_list_create(out, arr->count, arr->buf)))) return hr;
    return arr->count ? S_OK : S_FALSE;
}


static void WINAPI import_CloseEnum(IMetaDataImport2 *iface, HCORENUM henum)
{
    TRACE("(%p, %p)\n", iface, henum);
    free(henum);
}

static HRESULT WINAPI import_CountEnum(IMetaDataImport2 *iface, HCORENUM henum, ULONG *count)
{
    const struct token_enum *md_enum = henum;

    TRACE("(%p, %p, %p)\n", iface, henum, count);

    if (!henum)
    {
        *count = 0;
        return S_OK;
    }
    switch (md_enum->type)
    {
    case TOKEN_ENUM_RANGE:
        assert(md_enum->data.range.start && md_enum->data.range.start <= md_enum->data.range.end);
        *count = md_enum->data.range.end - md_enum->data.range.start + 1;
        break;
    case TOKEN_ENUM_LIST:
        *count = md_enum->data.list.count;
        break;
    DEFAULT_UNREACHABLE;
    }

    return S_OK;
}

static HRESULT WINAPI import_ResetEnum(IMetaDataImport2 *iface, HCORENUM henum, ULONG idx)
{
    struct token_enum *md_enum = henum;

    TRACE("(%p, %p, %lu)\n", iface, henum, idx);

    if (!henum) return S_OK;
    switch (md_enum->type)
    {
    case TOKEN_ENUM_RANGE:
    {
        ULONG range_len = md_enum->data.range.end - md_enum->data.range.start + 1;
        md_enum->pos = (idx >= range_len) ? (md_enum->data.range.end + 1) : (md_enum->data.range.start + idx);
        break;
    }
    case TOKEN_ENUM_LIST:
        md_enum->pos = idx;
        break;
    DEFAULT_UNREACHABLE;
    }
    return S_OK;
}

static const char *debugstr_mdToken(mdToken token)
{
#define TYPE(t) { t, #t }
    static const struct type_str
    {
        CorTokenType type;
        const char *str;
    } types[] = {
        TYPE(mdtModule),
        TYPE(mdtTypeRef),
        TYPE(mdtTypeDef),
        TYPE(mdtFieldDef),
        TYPE(mdtMethodDef),
        TYPE(mdtParamDef),
        TYPE(mdtInterfaceImpl),
        TYPE(mdtMemberRef),
        TYPE(mdtCustomAttribute),
        TYPE(mdtPermission),
        TYPE(mdtSignature),
        TYPE(mdtEvent),
        TYPE(mdtProperty),
        TYPE(mdtModuleRef),
        TYPE(mdtTypeSpec),
        TYPE(mdtAssembly),
        TYPE(mdtAssemblyRef),
        TYPE(mdtFile),
        TYPE(mdtExportedType),
        TYPE(mdtManifestResource),
        TYPE(mdtGenericParam),
        TYPE(mdtMethodSpec),
        TYPE(mdtGenericParamConstraint),
        TYPE(mdtString),
        TYPE(mdtName),
        TYPE(mdtBaseType)
    };
#undef TYPE
    const CorTokenType type = TypeFromToken(token);
    const UINT rid = RidFromToken(token);
    int i;

    if (!token) return "(mdTokenNil)";
    for (i = 0; i < ARRAY_SIZE(types); i++)
    {
        if (type == types[i].type)
            return rid ? wine_dbg_sprintf("(%s|%#x)", types[i].str, rid)
                       : wine_dbg_sprintf("(md%sNil)", &types[i].str[3]);
    }
    return wine_dbg_sprintf("(%#x|%#x)", type, rid);
}

static HRESULT copy_string_to_wbuf(const char *strA, WCHAR *buf, ULONG buf_len, ULONG *written)
{
    ULONG needed;

    if (!strA) strA = "";
    needed = MultiByteToWideChar(CP_UTF8, 0, strA, -1, NULL, 0);
    if (written) *written = needed;
    if (buf)
    {
        if (needed <= buf_len)
        {
            if (buf_len)
                MultiByteToWideChar(CP_UTF8, 0, strA, -1, buf, buf_len);
        }
        else
        {
            if (buf_len)
            {
                WCHAR *tmp = malloc(needed * sizeof(WCHAR));
                if (!tmp) return E_OUTOFMEMORY;
                MultiByteToWideChar(CP_UTF8, 0, strA, -1, tmp, needed);
                memcpy(buf, tmp, (buf_len - 1) * sizeof(WCHAR));
                buf[buf_len - 1] = L'\0';
                free(tmp);
            }
            return CLDB_S_TRUNCATION;
        }
    }
    return S_OK;
}

static HRESULT table_get_num_rows(IMetaDataTables *iface, enum table table, ULONG *rows)
{
    ULONG row_size, cols, key_idx;
    const char *name;

    return IMetaDataTables_GetTableInfo(iface, table, &row_size, rows, &cols, &key_idx, &name);
}

static HRESULT enum_table_range(IMetaDataTables *tables, enum table table, CorTokenType token_type,
                                HCORENUM *ret_henum, mdToken *tokens, ULONG len, ULONG *count)
{
    ULONG rows;
    HRESULT hr;

    if (count) *count = 0;
    if (!ret_henum) return E_INVALIDARG;

    if (!*ret_henum)
    {
        if (FAILED((hr = table_get_num_rows(tables, table, &rows)))) return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_enum_range_create(ret_henum, token_type, 1, rows)))) return hr;
    }

    return token_enum_get_entries(*ret_henum, tokens, len, count);
}

enum column_value_type
{
    VAL_RAW, /* ULONG * */
    VAL_STRING, /* const char ** */
    VAL_BLOB /* ULONG *, const BYTE ** */
};

/* Get multiple columns from a table row, arguments should be in the order <column>, <column_value_type>, <ptr>. The last
 * argument should be -1 to mark the end of the argument list. */
static HRESULT WINAPIV table_get_columns(IMetaDataTables *iface, enum table table, ULONG row, ULONG col_first, ...)
{
    ULONG col = col_first;
    HRESULT hr = S_OK;
    va_list args;

    va_start(args, col_first);
    while (col != -1)
    {
        enum column_value_type type;
        ULONG val;

        hr = IMetaDataTables_GetColumn(iface, table, col, row, &val);
        if (FAILED(hr)) break;

        type = va_arg(args, enum column_value_type);
        switch (type)
        {
        case VAL_RAW:
        {
            ULONG *raw = va_arg(args, ULONG *);

            *raw = val;
            break;
        }
        case VAL_STRING:
        {
            const char **str = va_arg(args, const char **);

            hr = IMetaDataTables_GetString(iface, val, str);
            break;
        }
        case VAL_BLOB:
        {
            ULONG *size = va_arg(args, ULONG *);
            const BYTE **blob = va_arg(args, const BYTE **);

            hr = IMetaDataTables_GetBlob(iface, val, size, blob);
            break;
        }
        DEFAULT_UNREACHABLE;
        }
        if (FAILED(hr)) break;

        col = va_arg(args, ULONG);
    }
    va_end(args);

    return hr;
}

static HRESULT WINAPI import_EnumTypeDefs(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef *typedefs, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows;
    HRESULT hr;

    TRACE("(%p, %p, %p, %lu, %p)\n", iface, ret_henum, typedefs, len, count);

    if (count)
        *count = 0;

    if (!*ret_henum)
    {
        hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_TYPEDEF, &rows);
        if (FAILED(hr)) return hr;
        /* Skip the <Module> row. */
        if (rows < 2) return S_FALSE;
        if (FAILED((hr = token_enum_range_create(ret_henum, mdtTypeDef, 2, rows)))) return hr;
    }

    return token_enum_get_entries(*ret_henum, typedefs, len, count);
}

static HRESULT WINAPI import_EnumInterfaceImpls(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef type_def,
                                                mdInterfaceImpl *ret_impls, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG typedef_row = RidFromToken(type_def);

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(type_def), ret_impls, len, count);

    if (count) *count = 0;

    if (!*ret_henum)
    {
        struct token_array impls;
        ULONG rows, row;
        HRESULT hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_INTERFACEIMPL, &rows)))) return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_array_init(&impls)))) return hr;

        for (row = 1; row <= rows; row++)
        {
            mdTypeDef cur_class;

            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_INTERFACEIMPL, row, 0, VAL_RAW, &cur_class, -1);
            if (FAILED(hr)) break;
            if (cur_class == typedef_row &&
                FAILED((hr = token_array_append(&impls, TokenFromRid(row, mdtInterfaceImpl)))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&impls, ret_henum);
        token_array_free(impls);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, ret_impls, len, count);
}

static HRESULT WINAPI import_EnumTypeRefs(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeRef *typerefs, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows;
    HRESULT hr;

    TRACE("(%p, %p, %p, %lu, %p)\n", iface, ret_henum, typerefs, len, count);

    if (count)
        *count = 0;

    if (!*ret_henum)
    {
        hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_TYPEREF, &rows);
        if (FAILED(hr)) return hr;
        /* Skip the <Module> row. */
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_enum_range_create(ret_henum, mdtTypeRef, 1, rows)))) return hr;
    }

    return token_enum_get_entries(*ret_henum, typerefs, len, count);
}

struct clr_type_path
{
    const char *namespace;
    size_t ns_len;
    const char *type_name;
};

static struct clr_type_path type_split_name(const char *nameA)
{
    struct clr_type_path path;
    const char *sep;

    if ((sep = strrchr(nameA, '.')) && sep > nameA)
    {
        path.namespace = nameA;
        path.ns_len = sep - nameA;
        path.type_name = &sep[1];
    }
    else
    {
        path.namespace = "";
        path.ns_len = 0;
        path.type_name = nameA;
    }

    return path;
}

static BOOL clr_type_path_equals(const struct clr_type_path *path1, const struct clr_type_path *path2)
{
    return path1->ns_len == path2->ns_len &&
           (!path1->ns_len || !strncmp(path1->namespace, path2->namespace, path1->ns_len)) &&
           !strcmp(path1->type_name, path2->type_name);
}

static BOOL clr_type_path_join(const struct clr_type_path *path, WCHAR *out, ULONG out_len, ULONG *needed)
{
    ULONG full_name_len;
    char *full_name;

    full_name_len = path->ns_len + strlen(path->type_name) + 1;
    if (path->ns_len)
        full_name_len++; /* For the dot separator */
    if (!(full_name = malloc(full_name_len))) return FALSE;
    if (path->ns_len && path->type_name[0])
        snprintf(full_name, full_name_len, "%.*s.%s", (int)path->ns_len, path->namespace, path->type_name);
    else if (path->ns_len)
        snprintf(full_name, full_name_len, "%.*s", (int)path->ns_len, path->namespace);
    else
        strcpy(full_name, path->type_name);
    *needed = MultiByteToWideChar(CP_ACP, 0, full_name, -1, NULL, 0);
    if (out && out_len)
    {
        ULONG n = MultiByteToWideChar(CP_ACP, 0, full_name, min(full_name_len, out_len) - 1, out, out_len - 1);
        out[n] = L'\0';
    }
    free(full_name);
    return TRUE;
}

static HRESULT token_typedeforref_get_type_path(IMetaDataTables *iface, mdToken token, struct clr_type_path *type_path)
{
    const ULONG row = RidFromToken(token);
    const ULONG type = TypeFromToken(token);
    const enum table table = type >> 24;
    const char *name, *namespace;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_mdToken(token), type_path);

    assert(type == mdtTypeDef || type == mdtTypeRef);

    /* The TypeDef and TypeRef use the same column indices for the name and namespace. */
    if (FAILED((hr = table_get_columns(iface, table, row, 1, VAL_STRING, &name, 2, VAL_STRING, &namespace, -1))))
        return hr;

    type_path->namespace = namespace;
    type_path->ns_len = strlen(namespace);
    type_path->type_name = name;
    return S_OK;
}

static HRESULT WINAPI import_FindTypeDefByName(IMetaDataImport2 *iface, const WCHAR *name, mdToken enclosing_class,
                                               mdTypeDef *type_def)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    struct clr_type_path type_path;
    HCORENUM henum = NULL;
    mdTypeDef cur_typedef;
    BOOL found = FALSE;
    char *nameA;
    size_t len;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p)\n", iface, debugstr_w(name), debugstr_mdToken(enclosing_class), type_def);

    if (!name) return E_INVALIDARG;
    if (!IsNilToken(enclosing_class) && enclosing_class != TokenFromRid(1, mdtModule))
    {
        CorTokenType type = TypeFromToken(enclosing_class);

        if (type == mdtTypeDef || type == mdtTypeRef)
            FIXME("unsupported enclosing_class: %s\n", debugstr_mdToken(enclosing_class));
        return CLDB_E_RECORD_NOTFOUND;
    }

    len = WideCharToMultiByte(CP_ACP, 0, name, -1, NULL, 0, NULL, NULL);
    if (!(nameA = malloc(len))) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_ACP, 0, name, -1, nameA, len, NULL, NULL);
    type_path = type_split_name(nameA);

    hr = IMetaDataImport2_EnumTypeDefs(&impl->IMetaDataImport2_iface, &henum, NULL, 0, NULL);
    if (FAILED(hr))
    {
        free(nameA);
        return hr;
    }
    hr = IMetaDataImport2_EnumTypeDefs(&impl->IMetaDataImport2_iface, &henum, &cur_typedef, 1, NULL);
    while (hr == S_OK)
    {
        struct clr_type_path cur_type_path;

        if (FAILED((hr = token_typedeforref_get_type_path(&impl->IMetaDataTables_iface, cur_typedef, &cur_type_path))))
            break;
        if (clr_type_path_equals(&type_path, &cur_type_path))
        {
            found = TRUE;
            *type_def = cur_typedef;
            break;
        }
        hr = IMetaDataImport2_EnumTypeDefs(&impl->IMetaDataImport2_iface, &henum, &cur_typedef, 1, NULL);
    }
    IMetaDataImport2_CloseEnum(&impl->IMetaDataImport2_iface, henum);
    free(nameA);

    if (found)
        hr = S_OK;
    else if (SUCCEEDED(hr))
        hr = CLDB_E_RECORD_NOTFOUND;
    return hr;
}

static HRESULT WINAPI import_GetScopeProps(IMetaDataImport2 *iface, WCHAR *name, ULONG len, ULONG *written, GUID *mvid)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const char *nameA = NULL;
    ULONG rows = 0, mvid_idx = 0;
    HRESULT hr;

    TRACE("(%p, %p, %lu, %p, %p)\n", iface, name, len, written, mvid);

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_MODULE, &rows))))
        return hr;
    if (!rows) return CLDB_E_RECORD_NOTFOUND;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_MODULE, 1,
                           1, VAL_STRING, &nameA,
                           2, VAL_RAW, &mvid_idx,
                           -1);
    if (FAILED(hr)) return hr;

    if (mvid)
    {
        const GUID *guid = NULL;
        if (mvid_idx && SUCCEEDED(IMetaDataTables_GetGuid(&impl->IMetaDataTables_iface, mvid_idx, &guid)) && guid)
            *mvid = *guid;
        else
            memset(mvid, 0, sizeof(*mvid));
    }

    return copy_string_to_wbuf(nameA, name, len, written);
}

static HRESULT WINAPI import_GetModuleFromScope(IMetaDataImport2 *iface, mdModule *module)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows = 0;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, module);

    if (!module) return E_INVALIDARG;
    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_MODULE, &rows))))
        return hr;
    if (!rows) return CLDB_E_RECORD_NOTFOUND;

    *module = TokenFromRid(1, mdtModule);
    return S_OK;
}

static HRESULT WINAPI import_GetTypeDefProps(IMetaDataImport2 *iface, mdTypeDef type_def, WCHAR *name, ULONG len,
                                             ULONG *written, ULONG *ret_flags, mdToken *base)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG needed = 0, flags = 0, extends = 0;

    TRACE("(%p, %s, %p, %lu, %p, %p, %p)\n", iface, debugstr_mdToken(type_def), name, len, written, ret_flags, base);

    if (TypeFromToken(type_def) != mdtTypeDef) return S_FALSE;

    if (name && len)
        name[0] = L'\0';
    if (type_def != mdTypeDefNil)
    {
        const ULONG row = RidFromToken(type_def);
        struct clr_type_path type_path;
        HRESULT hr;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_TYPEDEF, row, 0, VAL_RAW, &flags, 3, VAL_RAW,
                               &extends, -1);
        if (FAILED(hr)) return hr;
        hr = token_typedeforref_get_type_path(&impl->IMetaDataTables_iface, type_def, &type_path);
        if (FAILED(hr)) return hr;
        if (!clr_type_path_join(&type_path, name, len, &needed)) return E_OUTOFMEMORY;
        /* Native replaces tokens with rid 0 with mdTypeRefNil. */
        if (IsNilToken(extends))
            extends = mdTypeRefNil;
    }

    if (written)
        *written = needed;
    if (ret_flags)
        *ret_flags = flags;
    if (base)
        *base = extends;

    return (name && needed > len) ? CLDB_S_TRUNCATION : S_OK;
}

static HRESULT WINAPI import_GetInterfaceImplProps(IMetaDataImport2 *iface, mdInterfaceImpl iface_impl,
                                                   mdTypeDef *class_token, mdToken *iface_token)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG impl_typedef;
    mdToken impl_iface;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(iface_impl), class_token, iface_token);

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_INTERFACEIMPL, RidFromToken(iface_impl), 0, VAL_RAW,
                           &impl_typedef, 1, VAL_RAW, &impl_iface, -1);
    if (FAILED(hr)) return hr;

    if (class_token) *class_token = TokenFromRid(impl_typedef, mdtTypeDef);
    if (iface_token) *iface_token = impl_iface;

    return S_OK;
}

static HRESULT WINAPI import_GetTypeRefProps(IMetaDataImport2 *iface, mdTypeRef typeref, mdToken *ret_scope,
                                             WCHAR *name, ULONG len, ULONG *written)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG needed = 0, scope = 0;

    TRACE("(%p, %s, %p, %p, %lu, %p)\n", iface, debugstr_mdToken(typeref), ret_scope, name, len, written);

    if (TypeFromToken(typeref) != mdtTypeRef) return S_FALSE;

    if (name && len)
        name[0] = L'\0';
    if (!IsNilToken(typeref))
    {
        const ULONG row = RidFromToken(typeref);
        struct clr_type_path type_path;
        HRESULT hr;

        hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_TYPEREF, 0, row, &scope);
        if (FAILED(hr)) return hr;
        hr = token_typedeforref_get_type_path(&impl->IMetaDataTables_iface, typeref, &type_path);
        if (FAILED(hr)) return hr;
        if (!clr_type_path_join(&type_path, name, len, &needed)) return E_OUTOFMEMORY;
    }

    if (written)
        *written = needed;
    if (ret_scope)
        *ret_scope = scope;

    return S_OK;
}

static HRESULT WINAPI import_ResolveTypeRef(IMetaDataImport2 *iface, mdTypeRef typeref, const GUID *iid,
                                            IUnknown **scope, mdTypeDef *type_def)
{
    FIXME("(%p, %#x, %s, %p, %p): stub!\n", iface, typeref, debugstr_guid(iid), scope, type_def);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_EnumMembers(IMetaDataImport2 *iface, HCORENUM *henum, mdTypeDef type_def,
                                         mdToken *member_defs, ULONG len, ULONG *count)
{
    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, henum, debugstr_mdToken(type_def), member_defs, len, count);
    return IMetaDataImport2_EnumMembersWithName(iface, henum, type_def, NULL, member_defs, len, count);
}

static HRESULT WINAPI import_EnumMembersWithName(IMetaDataImport2 *iface, HCORENUM *henum, mdTypeDef token,
                                                 const WCHAR *name, mdToken *member_defs, ULONG len, ULONG *count)
{
    TRACE("(%p, %p, %s, %s, %p, %lu, %p)\n", iface, henum, debugstr_mdToken(token), debugstr_w(name), member_defs, len,
          count);

    if (!*henum)
    {
        HCORENUM methods_enum = NULL, fields_enum = NULL;
        ULONG methods_len, fields_len;
        mdToken *tokens = NULL;
        HRESULT hr;

        if (FAILED((hr = IMetaDataImport2_EnumMethodsWithName(iface, &methods_enum, token, name, NULL, 0, NULL))))
            return hr;
        if (FAILED((hr = IMetaDataImport2_CountEnum(iface, methods_enum, &methods_len)))) goto done;

        if (FAILED((hr = IMetaDataImport2_EnumFieldsWithName(iface, &fields_enum, token, name, NULL, 0, NULL))))
            goto done;
        if (FAILED((hr = IMetaDataImport2_CountEnum(iface, fields_enum, &fields_len)))) goto done;

        if (!methods_len && !fields_len)
        {
            hr = S_FALSE;
            goto done;
        }
        if (!(tokens = calloc(methods_len + fields_len, sizeof(*tokens))))
        {
            hr = E_OUTOFMEMORY;
            goto done;
        }
        if (methods_len)
        {
            hr = IMetaDataImport2_EnumMethodsWithName(iface, &methods_enum, token, name, tokens, methods_len, NULL);
            if (FAILED(hr)) goto done;
        }
        if (fields_len)
        {
            hr = IMetaDataImport2_EnumFieldsWithName(iface, &fields_enum, token, name, &tokens[methods_len], fields_len,
                                                     NULL);
            if (FAILED(hr)) goto done;
        }
    done:
        IMetaDataImport2_CloseEnum(iface, methods_enum);
        IMetaDataImport2_CloseEnum(iface, fields_enum);
        if (hr == S_OK)
            hr = token_enum_list_create(henum, methods_len + fields_len, tokens);
        free(tokens);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*henum, member_defs, len, count);
}

static HRESULT table_create_enum_from_token_list(IMetaDataTables *iface, enum table table, enum table list_table,
                                                 ULONG row, ULONG col, HCORENUM *ret_henum)
{
    ULONG num_rows, list_rows, row_start, row_end;
    struct token_enum *henum;
    HRESULT hr;

    if (FAILED((hr = table_get_num_rows(iface, table, &num_rows)))) return hr;
    if (FAILED((hr = table_get_num_rows(iface, list_table, &list_rows)))) return hr;
    if (!row || row > num_rows || !list_rows) return S_FALSE;
    if (FAILED((hr = IMetaDataTables_GetColumn(iface, table, col, row, &row_start)))) return hr;
    if (IsNilToken(row_start)) return S_FALSE;
    row_start = RidFromToken(row_start);
    if (row_start > list_rows) return S_FALSE;

    if (row != num_rows)
    {
        /* Use the next row to get the last token. */
        if (FAILED((hr = IMetaDataTables_GetColumn(iface, table, col, row + 1, &row_end)))) return hr;
        row_end = RidFromToken(row_end);
        if (!row_end || row_end > list_rows + 1) row_end = list_rows + 1;
        row_end--;
    }
    /* This is the last row, so the final token can be derived from the number of rows in list_table. */
    else
        row_end = list_rows;

    if (row_end < row_start) return S_FALSE;
    if (FAILED((hr = token_enum_range_create((HCORENUM *)&henum, list_table << 24, row_start, row_end)))) return hr;
    *ret_henum = henum;
    return S_OK;
}

static HRESULT WINAPI import_EnumMethods(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef type_def,
                                         mdMethodDef *method_defs, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    struct token_enum *henum = *ret_henum;
    HRESULT hr;

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(type_def), method_defs, len, count);

    if (count) *count = 0;
    if (TypeFromToken(type_def) != mdtTypeDef || IsNilToken(type_def)) return S_FALSE;
    if (!henum)
    {
        /* From Partition II.22.37, "TypeDef":
        *
        * The (MethodList) run continues to the smaller of:
        *  the last row of the MethodDef table
        *  the next run of Methods, found by inspecting the MethodList of the next row in this TypeDef table
        */
        hr = table_create_enum_from_token_list(&impl->IMetaDataTables_iface, TABLE_TYPEDEF, TABLE_METHODDEF,
                                               RidFromToken(type_def), 5, ret_henum);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, method_defs, len, count);
}

static HRESULT WINAPI import_EnumMethodsWithName(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef type_def,
                                                 const WCHAR *name, mdMethodDef *method_defs, ULONG len, ULONG *ret_count)
{
    TRACE("(%p, %p, %s, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(type_def), debugstr_w(name),
          method_defs, len, ret_count);

    if (!name) return IMetaDataImport2_EnumMethods(iface, ret_henum, type_def, method_defs, len, ret_count);
    if (ret_count) *ret_count = 0;
    if (TypeFromToken(type_def) != mdtTypeDef || IsNilToken(type_def)) return S_FALSE;

    if (!*ret_henum)
    {
        HCORENUM all_methods = NULL;
        struct token_array methods;
        ULONG cur_name_len = 80;
        mdMethodDef cur_method;
        WCHAR *cur_name, *tmp;
        HRESULT hr;

        if (FAILED((hr = token_array_init(&methods)))) return hr;
        if (!(cur_name = malloc(sizeof(WCHAR) * cur_name_len)))
        {
            token_array_free(methods);
            return E_OUTOFMEMORY;
        }
        hr = IMetaDataImport2_EnumMethods(iface, &all_methods, type_def, &cur_method, 1, NULL);
        if (hr != S_OK)
        {
            token_array_free(methods);
            free(cur_name);
            return hr;
        }
        while (hr == S_OK)
        {
            ULONG reqd;

            hr = IMetaDataImport2_GetMethodProps(iface, cur_method, NULL, cur_name, cur_name_len, &reqd, NULL, NULL,
                                                 NULL, NULL, NULL);
            if (hr == CLDB_S_TRUNCATION || hr == CLDB_E_TRUNCATION)
            {
                cur_name_len = reqd;
                if (!(tmp = realloc(cur_name, sizeof(WCHAR) * cur_name_len)))
                {
                    hr = E_OUTOFMEMORY;
                    break;
                }
                cur_name = tmp;
                hr = S_OK;
                continue; /* Try again */
            }
            else if (FAILED(hr))
                break;
            if (!wcsncmp(cur_name, name, reqd) && FAILED((hr = token_array_append(&methods, cur_method))))
                break;
            hr = IMetaDataImport2_EnumMethods(iface, &all_methods, type_def, &cur_method, 1, NULL);
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&methods, ret_henum);
        token_array_free(methods);
        free(cur_name);
        IMetaDataImport2_CloseEnum(iface, all_methods);
        if (hr != S_OK) return hr;
    }
    return token_enum_get_entries(*ret_henum, method_defs, len, ret_count);
}

static HRESULT WINAPI import_EnumFields(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef token,
                                        mdFieldDef *field_defs, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    struct token_enum *henum = *ret_henum;
    HRESULT hr;

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(token), field_defs, len, count);

    if (count) *count = 0;
    if (TypeFromToken(token) != mdtTypeDef || IsNilToken(token)) return S_FALSE;
    if (!henum)
    {
        /* From Partition II.22.37, "TypeDef":
        *
        * The (FieldList) run continues to the smaller of:
        *  the last row of the Field table
        *  the next run of Fields, found by inspecting the FieldList of the next row in this TypeDef table
        */
        hr = table_create_enum_from_token_list(&impl->IMetaDataTables_iface, TABLE_TYPEDEF, TABLE_FIELD,
                                               RidFromToken(token), 4, ret_henum);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, field_defs, len, count);
}

static HRESULT WINAPI import_EnumFieldsWithName(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef token,
                                                const WCHAR *name, mdFieldDef *field_defs, ULONG len, ULONG *ret_count)
{
    TRACE("(%p, %p, %s, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(token), debugstr_w(name), field_defs,
          len, ret_count);

    if (!name) return IMetaDataImport2_EnumFields(iface, ret_henum, token, field_defs, len, ret_count);
    if (ret_count) *ret_count = 0;
    if (TypeFromToken(token) != mdtTypeDef || IsNilToken(token)) return S_FALSE;

    if (!*ret_henum)
    {
        HCORENUM all_fields = NULL;
        struct token_array fields;
        ULONG cur_name_len = 80;
        WCHAR *cur_name, *tmp;
        mdFieldDef cur_field;
        HRESULT hr;

        if ((FAILED(hr = token_array_init(&fields)))) return hr;
        if (!(cur_name = malloc(sizeof(WCHAR) * cur_name_len)))
        {
            token_array_free(fields);
            return E_OUTOFMEMORY;
        }
        hr = IMetaDataImport2_EnumFields(iface, &all_fields, token, &cur_field, 1, NULL);
        if (hr != S_OK)
        {
            token_array_free(fields);
            free(cur_name);
            return hr;
        }
        while (hr == S_OK)
        {
            ULONG reqd;

            hr = IMetaDataImport2_GetFieldProps(iface, cur_field, NULL, cur_name, cur_name_len, &reqd, NULL, NULL, NULL,
                                                NULL, NULL, NULL);
            if (hr == CLDB_S_TRUNCATION || hr == CLDB_E_TRUNCATION)
            {
                cur_name_len = reqd;
                if (!(tmp = realloc(cur_name, sizeof(WCHAR) * cur_name_len)))
                {
                    hr = E_OUTOFMEMORY;
                    break;
                }
                cur_name = tmp;
                hr = S_OK;
                continue;
            }
            else if (FAILED(hr))
                break;
            if (!wcsncmp(cur_name, name, reqd) && FAILED((hr = token_array_append(&fields, cur_field)))) break;
            hr = IMetaDataImport2_EnumFields(iface, &all_fields, token, &cur_field, 1, NULL);
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&fields, ret_henum);
        token_array_free(fields);
        free(cur_name);
        IMetaDataImport2_CloseEnum(iface, all_fields);
        if (hr != S_OK) return hr;
    }
    return token_enum_get_entries(*ret_henum, field_defs, len, ret_count);
}

static HRESULT WINAPI import_EnumParams(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdMethodDef method_def,
                                        mdParamDef *params, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    HRESULT hr;

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(method_def), params, len, count);

    if (count) *count = 0;
    if (!ret_henum) return E_INVALIDARG;
    if (TypeFromToken(method_def) != mdtMethodDef || IsNilToken(method_def)) return S_FALSE;

    if (!*ret_henum)
    {
        hr = table_create_enum_from_token_list(&impl->IMetaDataTables_iface, TABLE_METHODDEF, TABLE_PARAM,
                                               RidFromToken(method_def), 5, ret_henum);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, params, len, count);
}

static HRESULT WINAPI import_EnumMemberRefs(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdToken parent,
                                            mdMemberRef *members, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(parent), members, len, count);

    if (count) *count = 0;
    if (!ret_henum) return E_INVALIDARG;

    if (!*ret_henum)
    {
        struct token_array arr;
        ULONG rows, row;
        HRESULT hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_MEMBERREF, &rows)))) return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_array_init(&arr)))) return hr;

        for (row = 1; row <= rows; row++)
        {
            ULONG cur_parent = mdTokenNil;

            hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_MEMBERREF, 0, row, &cur_parent);
            if (FAILED(hr)) break;
            if ((IsNilToken(parent) || cur_parent == parent) &&
                FAILED((hr = token_array_append(&arr, TokenFromRid(row, mdtMemberRef)))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&arr, ret_henum);
        token_array_free(arr);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, members, len, count);
}

static HRESULT WINAPI import_EnumMethodImpls(IMetaDataImport2 *iface, HCORENUM *henum, mdTypeDef token,
                                             mdToken *body_tokens, mdToken *decl_tokens, ULONG len, ULONG *count)
{
    FIXME("(%p, %p, %#x, %p, %p, %lu, %p): stub!\n", iface, henum, token, body_tokens, decl_tokens, len, count);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_EnumPermissionSets(IMetaDataImport2 *iface, HCORENUM *henum, mdToken token, ULONG actions,
                                                mdPermission *perms, ULONG len, ULONG *count)
{
    FIXME("(%p, %p, %#x, %#lx, %p, %lu, %p): stub!\n", iface, henum, token, actions, perms, len, count);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_FindMember(IMetaDataImport2 *iface, mdTypeDef type_def, const WCHAR *name,
                                        const COR_SIGNATURE *sig_blob, ULONG len, mdToken *member_ref)
{
    HRESULT hr;

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", iface, debugstr_mdToken(type_def), debugstr_w(name), sig_blob, len,
          member_ref);

    if (!name) return E_INVALIDARG;
    if (IsNilToken(type_def) || TypeFromToken(type_def) != mdtTypeDef) return S_FALSE;

    /* If a method and a field have the same name, native returns the method. */
    hr = IMetaDataImport2_FindMethod(iface, type_def, name, sig_blob, len, member_ref);
    if (hr == CLDB_E_RECORD_NOTFOUND)
        hr = IMetaDataImport2_FindField(iface, type_def, name, sig_blob, len, member_ref);
    return hr;
}

static HRESULT WINAPI import_FindMethod(IMetaDataImport2 *iface, mdTypeDef type_def, const WCHAR *name,
                                        const COR_SIGNATURE *sig_blob, ULONG len, mdMethodDef *method_def)
{
    mdMethodDef cur_method;
    HCORENUM henum = NULL;
    BOOL found = FALSE;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p, %lu, %p):\n", iface, debugstr_mdToken(type_def), debugstr_w(name), sig_blob, len,
          method_def);

    if (!name) return E_INVALIDARG;
    if (IsNilToken(type_def) || TypeFromToken(type_def) != mdtTypeDef) return CLDB_E_RECORD_NOTFOUND;

    if (FAILED((hr = IMetaDataImport2_EnumMethodsWithName(iface, &henum, type_def, name, &cur_method, 1, NULL)))) return hr;
    while (hr == S_OK)
    {
        const COR_SIGNATURE *cur_sig;
        ULONG cur_sig_len;

        hr = IMetaDataImport2_GetMethodProps(iface, cur_method, NULL, NULL, 0, NULL, NULL, &cur_sig, &cur_sig_len, NULL,
                                             NULL);
        if (FAILED(hr)) break;
        if (!(len && sig_blob) || (len == cur_sig_len && !memcmp(cur_sig, sig_blob, len)))
        {
            found = TRUE;
            break;
        }
        hr = IMetaDataImport2_EnumMethodsWithName(iface, &henum, type_def, name, &cur_method, 1, NULL);
    }
    IMetaDataImport2_CloseEnum(iface, henum);

    *method_def = found ? cur_method : mdMethodDefNil;
    return FAILED(hr) ? hr : (found ? S_OK : CLDB_E_RECORD_NOTFOUND);
}

static HRESULT WINAPI import_FindField(IMetaDataImport2 *iface, mdTypeDef type_def, const WCHAR *name,
                                       const COR_SIGNATURE *sig_blob, ULONG len, mdFieldDef *field_def)
{
    HCORENUM henum = NULL;
    mdFieldDef cur_field;
    BOOL found = FALSE;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", iface, debugstr_mdToken(type_def), debugstr_w(name), sig_blob, len, field_def);

    if (!name) return E_INVALIDARG;
    if (IsNilToken(type_def) || TypeFromToken(type_def) != mdtTypeDef) return CLDB_E_RECORD_NOTFOUND;

    if (FAILED((hr = IMetaDataImport2_EnumFieldsWithName(iface, &henum, type_def, name, &cur_field, 1, NULL))))
        return hr;
    while (hr == S_OK)
    {
        const COR_SIGNATURE *cur_sig;
        ULONG cur_sig_len;

        hr = IMetaDataImport2_GetFieldProps(iface, cur_field, NULL, NULL, 0, NULL, NULL, &cur_sig, &cur_sig_len, NULL,
                                            NULL, NULL);
        if (FAILED(hr)) break;
        if (!(len && sig_blob) || (len && sig_blob && len == cur_sig_len && !memcmp(cur_sig, sig_blob, len)))
        {
            found = TRUE;
            break;
        }
        hr = IMetaDataImport2_EnumFieldsWithName(iface, &henum, type_def, name, &cur_field, 1, NULL);
    }
    IMetaDataImport2_CloseEnum(iface, henum);

    *field_def = found ? cur_field : mdFieldDefNil;
    return FAILED(hr) ? hr : (found ? S_OK : CLDB_E_RECORD_NOTFOUND);
}

static HRESULT WINAPI import_FindMemberRef(IMetaDataImport2 *iface, mdTypeRef typeref, const WCHAR *name,
                                           const COR_SIGNATURE *sig_blob, ULONG len, mdMemberRef *member_ref)
{
    ULONG cur_name_len = 80;
    mdMemberRef cur_ref = mdMemberRefNil;
    HCORENUM henum = NULL;
    BOOL found = FALSE;
    WCHAR *cur_name;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", iface, debugstr_mdToken(typeref), debugstr_w(name), sig_blob, len, member_ref);

    if (!name || !member_ref) return E_INVALIDARG;
    *member_ref = mdMemberRefNil;

    if (!(cur_name = malloc(cur_name_len * sizeof(WCHAR)))) return E_OUTOFMEMORY;

    hr = IMetaDataImport2_EnumMemberRefs(iface, &henum, typeref, &cur_ref, 1, NULL);
    while (hr == S_OK)
    {
        const COR_SIGNATURE *cur_sig = NULL;
        ULONG reqd = 0, cur_sig_len = 0;

        hr = IMetaDataImport2_GetMemberRefProps(iface, cur_ref, NULL, cur_name, cur_name_len, &reqd,
                                                &cur_sig, &cur_sig_len);
        if (hr == CLDB_S_TRUNCATION)
        {
            WCHAR *tmp = realloc(cur_name, reqd * sizeof(WCHAR));
            if (!tmp) { hr = E_OUTOFMEMORY; break; }
            cur_name = tmp;
            cur_name_len = reqd;
            hr = S_OK;
            continue;
        }
        if (FAILED(hr)) break;

        if (!wcscmp(cur_name, name) &&
            (!(len && sig_blob) || (len == cur_sig_len && cur_sig && !memcmp(cur_sig, sig_blob, len))))
        {
            found = TRUE;
            break;
        }
        hr = IMetaDataImport2_EnumMemberRefs(iface, &henum, typeref, &cur_ref, 1, NULL);
    }

    free(cur_name);
    IMetaDataImport2_CloseEnum(iface, henum);
    if (FAILED(hr)) return hr;
    if (!found) return CLDB_E_RECORD_NOTFOUND;
    *member_ref = cur_ref;
    return S_OK;
}


typedef HRESULT (WINAPI *token_enum_func)(IMetaDataImport2 *, HCORENUM *, mdTypeDef, mdToken *, ULONG, ULONG *);
static HRESULT token_get_parent_typedef(IMetaDataImport2 *iface, mdToken token, token_enum_func enum_func, mdTypeDef *parent)
{
    CorTokenType type = TypeFromToken(token);
    mdTypeDef cur_typedef = mdTypeDefNil;
    HCORENUM typedef_enum = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(token), enum_func, parent);

    assert(type == mdtMethodDef || type == mdtFieldDef || type == mdtProperty || type == mdtEvent);

    *parent = mdTypeDefNil;
    hr = IMetaDataImport2_EnumTypeDefs(iface, &typedef_enum, &cur_typedef, 1, NULL);
    while (hr == S_OK)
    {
        HCORENUM token_enum = NULL;
        mdMethodDef first, last;
        ULONG count;

        hr = enum_func(iface, &token_enum, cur_typedef, &first, 1, NULL);
        if (FAILED(hr)) break;
        hr = IMetaDataImport2_CountEnum(iface, token_enum, &count);
        IMetaDataImport2_CloseEnum(iface, token_enum);
        if (FAILED(hr)) break;
        if (count)
        {
            /* Token lists/runs are strictly sequential */
            last = TokenFromRid(RidFromToken(first) + count - 1, type);
            if (token >= first && token <= last)
            {
                *parent = cur_typedef;
                break;
            }
        }
        hr = IMetaDataImport2_EnumTypeDefs(iface, &typedef_enum, &cur_typedef, 1, NULL);
    }
    IMetaDataImport2_CloseEnum(iface, typedef_enum);
    return hr;
}

static HRESULT methoddef_get_parent_typedef(IMetaDataImport2 *iface, mdMethodDef method, mdTypeDef *parent)
{
    return token_get_parent_typedef(iface, method, iface->lpVtbl->EnumMethods, parent);
}

static HRESULT WINAPI import_GetMethodProps(IMetaDataImport2 *iface, mdMethodDef method_def, mdTypeDef *ret_parent,
                                            WCHAR *method_name, ULONG name_len, ULONG *written, ULONG *method_flags,
                                            const COR_SIGNATURE **ret_sig_blob, ULONG *ret_sig_len, ULONG *rva,
                                            ULONG *ret_impl_flags)
{
    ULONG attrs = 0, impl_flags = 0, addr = 0, sig_len = 0, name_needed = 0;
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    mdToken parent = mdTypeDefNil;
    const BYTE *sig_blob = NULL;

    TRACE("(%p, %s, %p, %p, %lu, %p, %p, %p, %p, %p, %p)\n", iface, debugstr_mdToken(method_def), ret_parent,
          method_name, name_len, written, method_flags, ret_sig_blob, ret_sig_len, rva, ret_impl_flags);

    if (TypeFromToken(method_def) != mdtMethodDef) return S_FALSE;

    if (method_name && name_len)
        method_name[0] = L'\0';
    if (method_def != mdMethodDefNil)
    {
        const ULONG row = RidFromToken(method_def);
        const char *nameA = NULL;
        HRESULT hr;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODDEF, row, 0, VAL_RAW, &addr, 1, VAL_RAW,
                               &impl_flags, 2, VAL_RAW, &attrs, 3, VAL_STRING, &nameA, 4, VAL_BLOB, &sig_len, &sig_blob, -1);
        if (FAILED((hr))) return hr;

        if (FAILED((hr = methoddef_get_parent_typedef(iface, method_def, &parent))))
            return hr;

        name_needed = MultiByteToWideChar(CP_ACP, 0, nameA, -1, NULL, 0);
        if (method_name && name_len)
        {
            ULONG n = MultiByteToWideChar(CP_ACP, 0, nameA, min(strlen(nameA), name_len - 1), method_name, name_len - 1);
            method_name[n] = L'\0';
        }
    }
    if (ret_parent)
        *ret_parent = parent;
    if (method_flags)
        *method_flags = attrs;
    if (ret_sig_blob)
        *ret_sig_blob = sig_blob;
    if (ret_sig_len)
        *ret_sig_len = sig_len;
    if (rva)
        *rva = addr;
    if (ret_impl_flags)
        *ret_impl_flags = impl_flags;
    if (written)
        *written = name_needed;

    return (method_name && name_needed > name_len) ? CLDB_S_TRUNCATION : S_OK;
}

static HRESULT WINAPI import_GetMemberRefProps(IMetaDataImport2 *iface, mdMemberRef member_ref, mdToken *ret_token,
                                               WCHAR *member_name, ULONG name_len, ULONG *written,
                                               const COR_SIGNATURE **ret_sig_blob, ULONG *ret_sig_len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const BYTE *sig_blob = NULL;
    ULONG sig_len = 0, name_needed = 0, parent = mdTokenNil;
    HRESULT str_hr = S_OK;

    TRACE("(%p, %s, %p, %p, %lu, %p, %p, %p)\n", iface, debugstr_mdToken(member_ref), ret_token,
          member_name, name_len, written, ret_sig_blob, ret_sig_len);

    if (TypeFromToken(member_ref) != mdtMemberRef) return S_FALSE;
    if (member_name && name_len) member_name[0] = L'\0';

    if (!IsNilToken(member_ref))
    {
        const char *nameA = NULL;
        HRESULT hr;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_MEMBERREF, RidFromToken(member_ref),
                               0, VAL_RAW, &parent,
                               1, VAL_STRING, &nameA,
                               2, VAL_BLOB, &sig_len, &sig_blob,
                               -1);
        if (FAILED(hr)) return hr;
        str_hr = copy_string_to_wbuf(nameA, member_name, name_len, &name_needed);
        if (FAILED(str_hr)) return str_hr;
    }

    if (ret_token) *ret_token = parent;
    if (written) *written = name_needed;
    if (ret_sig_blob) *ret_sig_blob = sig_blob;
    if (ret_sig_len) *ret_sig_len = sig_len;

    return str_hr;
}

static HRESULT WINAPI import_EnumProperties(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef type_def,
                                            mdProperty *props, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG num_propertymap_rows, i;
    HRESULT hr;

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(type_def), props, len, count);

    if (count) *count = 0;
    if (TypeFromToken(type_def) != mdtTypeDef || IsNilToken(type_def)) return S_FALSE;

    if (!*ret_henum)
    {
        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_PROPERTYMAP, &num_propertymap_rows))))
            return hr;
        for (i = 1; i <= num_propertymap_rows; i++)
        {
            ULONG parent;

            hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_PROPERTYMAP, 0, i, &parent);
            if (FAILED(hr)) return hr;

            if (parent == RidFromToken(type_def))
            {
                hr = table_create_enum_from_token_list(&impl->IMetaDataTables_iface, TABLE_PROPERTYMAP, TABLE_PROPERTY,
                                                       i, 1, ret_henum);
                if (hr != S_OK) return hr;
                break;
            }
        }
        if (!*ret_henum) return S_FALSE;
    }

    return token_enum_get_entries(*ret_henum, props, len, count);
}

static HRESULT WINAPI import_EnumEvents(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdTypeDef type_def,
                                        mdEvent *events, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG num_eventmap_rows, i;
    HRESULT hr;

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(type_def), events, len, count);

    if (count) *count = 0;
    if (!ret_henum) return E_INVALIDARG;
    if (TypeFromToken(type_def) != mdtTypeDef || IsNilToken(type_def)) return S_FALSE;

    if (!*ret_henum)
    {
        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_EVENTMAP, &num_eventmap_rows))))
            return hr;
        for (i = 1; i <= num_eventmap_rows; i++)
        {
            ULONG parent;

            hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_EVENTMAP, 0, i, &parent);
            if (FAILED(hr)) return hr;

            if (parent == RidFromToken(type_def))
            {
                hr = table_create_enum_from_token_list(&impl->IMetaDataTables_iface, TABLE_EVENTMAP, TABLE_EVENT,
                                                       i, 1, ret_henum);
                if (hr != S_OK) return hr;
                break;
            }
        }
        if (!*ret_henum) return S_FALSE;
    }

    return token_enum_get_entries(*ret_henum, events, len, count);
}

static HRESULT event_get_parent_typedef(IMetaDataImport2 *iface, mdEvent event, mdTypeDef *parent)
{
    return token_get_parent_typedef(iface, event, iface->lpVtbl->EnumEvents, parent);
}

static HRESULT WINAPI import_GetEventProps(IMetaDataImport2 *iface, mdEvent event, mdTypeDef *class_typedef, WCHAR *name,
                                           ULONG name_len, ULONG *written, ULONG *event_flags, mdToken *event_type,
                                           mdMethodDef *ret_add_method, mdMethodDef *ret_remove_method,
                                           mdMethodDef *ret_fire_method, mdMethodDef *other_methods, ULONG other_len,
                                           ULONG *ret_other_count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG flags = 0, name_needed = 0, other_count = 0, ev_type = mdTokenNil;
    mdToken parent = mdTypeDefNil;
    mdMethodDef add_method = mdMethodDefNil, remove_method = mdMethodDefNil, fire_method = mdMethodDefNil;
    HRESULT str_hr = S_OK;

    TRACE("(%p, %s, %p, %p, %lu, %p, %p, %p, %p, %p, %p, %p, %lu, %p)\n", iface, debugstr_mdToken(event),
          class_typedef, name, name_len, written, event_flags, event_type, ret_add_method, ret_remove_method,
          ret_fire_method, other_methods, other_len, ret_other_count);

    if (TypeFromToken(event) != mdtEvent) return S_FALSE;
    if (name && name_len) name[0] = L'\0';

    if (!IsNilToken(event))
    {
        ULONG num_methodsemantics, semantic_row;
        const char *nameA = NULL;
        HRESULT hr;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_EVENT, RidFromToken(event),
                               0, VAL_RAW, &flags,
                               1, VAL_STRING, &nameA,
                               2, VAL_RAW, &ev_type,
                               -1);
        if (FAILED(hr)) return hr;
        if (class_typedef && FAILED((hr = event_get_parent_typedef(iface, event, &parent))))
            return hr;
        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, &num_methodsemantics))))
            return hr;

        for (semantic_row = 1; semantic_row <= num_methodsemantics; semantic_row++)
        {
            ULONG assoc_token, semantic, method;

            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, semantic_row,
                                   0, VAL_RAW, &semantic,
                                   1, VAL_RAW, &method,
                                   2, VAL_RAW, &assoc_token,
                                   -1);
            if (FAILED(hr)) return hr;
            if (assoc_token != event) continue;
            if (IsNilToken(add_method) && (semantic & msAddOn))
                add_method = TokenFromRid(method, mdtMethodDef);
            else if (IsNilToken(remove_method) && (semantic & msRemoveOn))
                remove_method = TokenFromRid(method, mdtMethodDef);
            else if (IsNilToken(fire_method) && (semantic & msFire))
                fire_method = TokenFromRid(method, mdtMethodDef);
            else if (other_methods && other_count < other_len && (semantic & msOther))
                other_methods[other_count++] = TokenFromRid(method, mdtMethodDef);
        }

        str_hr = copy_string_to_wbuf(nameA, name, name_len, &name_needed);
        if (FAILED(str_hr)) return str_hr;
    }

    if (class_typedef) *class_typedef = parent;
    if (written) *written = name_needed;
    if (event_flags) *event_flags = flags;
    if (event_type) *event_type = ev_type;
    if (ret_add_method) *ret_add_method = add_method;
    if (ret_remove_method) *ret_remove_method = remove_method;
    if (ret_fire_method) *ret_fire_method = fire_method;
    if (ret_other_count) *ret_other_count = other_count;
    return str_hr;
}

static HRESULT WINAPI import_EnumMethodSemantics(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdMethodDef method_def,
                                                 mdToken *event_props, ULONG len, ULONG *written)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(method_def), event_props, len, written);

    if (written) *written = 0;
    if (!ret_henum) return E_INVALIDARG;
    if (TypeFromToken(method_def) != mdtMethodDef || IsNilToken(method_def)) return S_FALSE;

    if (!*ret_henum)
    {
        struct token_array arr;
        ULONG rows, row;
        HRESULT hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, &rows)))) return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_array_init(&arr)))) return hr;

        for (row = 1; row <= rows; row++)
        {
            ULONG method = 0, assoc = 0;
            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, row,
                                   1, VAL_RAW, &method, 2, VAL_RAW, &assoc, -1);
            if (FAILED(hr)) break;
            if (method == RidFromToken(method_def) && FAILED((hr = token_array_append(&arr, assoc))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&arr, ret_henum);
        token_array_free(arr);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, event_props, len, written);
}

static HRESULT WINAPI import_GetMethodSemantics(IMetaDataImport2 *iface, mdMethodDef method_def, mdToken event_prop,
                                                ULONG *semantics)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows, row;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p)\n", iface, debugstr_mdToken(method_def), debugstr_mdToken(event_prop), semantics);

    if (!semantics) return E_INVALIDARG;
    *semantics = 0;
    if (TypeFromToken(method_def) != mdtMethodDef || IsNilToken(method_def)) return CLDB_E_RECORD_NOTFOUND;

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, &rows)))) return hr;
    for (row = 1; row <= rows; row++)
    {
        ULONG sem = 0, method = 0, assoc = 0;
        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, row,
                               0, VAL_RAW, &sem, 1, VAL_RAW, &method, 2, VAL_RAW, &assoc, -1);
        if (FAILED(hr)) return hr;
        if (method == RidFromToken(method_def) && assoc == event_prop)
        {
            *semantics = sem;
            return S_OK;
        }
    }
    return CLDB_E_RECORD_NOTFOUND;
}

static HRESULT WINAPI import_GetClassLayout(IMetaDataImport2 *iface, mdTypeDef type_def, ULONG *pack_size,
                                            COR_FIELD_OFFSET *offsets, ULONG len, ULONG *count, ULONG *class_size)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows, row, packing = 0, size = 0;
    BOOL found = FALSE;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p, %lu, %p, %p)\n", iface, debugstr_mdToken(type_def), pack_size, offsets, len, count, class_size);

    if (TypeFromToken(type_def) != mdtTypeDef || IsNilToken(type_def)) return CLDB_E_RECORD_NOTFOUND;

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_CLASSLAYOUT, &rows)))) return hr;
    for (row = 1; row <= rows; row++)
    {
        ULONG parent = 0;
        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_CLASSLAYOUT, row,
                               0, VAL_RAW, &packing, 1, VAL_RAW, &size, 2, VAL_RAW, &parent, -1);
        if (FAILED(hr)) return hr;
        if (parent == RidFromToken(type_def))
        {
            found = TRUE;
            break;
        }
    }

    if (!found) return CLDB_E_RECORD_NOTFOUND;
    if (pack_size) *pack_size = packing;
    if (class_size) *class_size = size;
    if (count) *count = 0;
    return S_OK;
}

static HRESULT WINAPI import_GetFieldMarshal(IMetaDataImport2 *iface, mdToken token,
                                             const COR_SIGNATURE **native_type_blob, ULONG *len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows, row;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(token), native_type_blob, len);

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_FIELDMARSHAL, &rows)))) return hr;
    for (row = 1; row <= rows; row++)
    {
        ULONG parent = 0, blob_len = 0;
        const BYTE *blob = NULL;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_FIELDMARSHAL, row,
                               0, VAL_RAW, &parent, 1, VAL_BLOB, &blob_len, &blob, -1);
        if (FAILED(hr)) return hr;
        if (parent == token)
        {
            if (native_type_blob) *native_type_blob = blob;
            if (len) *len = blob_len;
            return S_OK;
        }
    }
    return CLDB_E_RECORD_NOTFOUND;
}

static HRESULT WINAPI import_GetRVA(IMetaDataImport2 *iface, mdToken token, ULONG *rva, ULONG *impl_flags)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG addr = 0, flags = 0;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(token), rva, impl_flags);

    if (IsNilToken(token)) return E_INVALIDARG;

    if (TypeFromToken(token) == mdtMethodDef)
    {
        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODDEF, RidFromToken(token),
                               0, VAL_RAW, &addr, 1, VAL_RAW, &flags, -1);
        if (FAILED(hr)) return hr;
    }
    else if (TypeFromToken(token) == mdtFieldDef)
    {
        ULONG rows, row;
        BOOL found = FALSE;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_FIELDRVA, &rows)))) return hr;
        for (row = 1; row <= rows; row++)
        {
            ULONG field = 0;
            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_FIELDRVA, row,
                                   0, VAL_RAW, &addr, 1, VAL_RAW, &field, -1);
            if (FAILED(hr)) return hr;
            if (field == RidFromToken(token))
            {
                found = TRUE;
                break;
            }
        }
        if (!found) return CLDB_E_RECORD_NOTFOUND;
    }
    else
        return E_INVALIDARG;

    if (rva) *rva = addr;
    if (impl_flags) *impl_flags = flags;
    return S_OK;
}

static HRESULT WINAPI import_GetPermissionSetProps(IMetaDataImport2 *iface, mdPermission perm, ULONG *decl_sec,
                                                   const BYTE **perm_blob, ULONG *len)
{
    FIXME("(%p, %#x, %p, %p, %p): stub!\n", iface, perm, decl_sec, perm_blob, len);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_GetSigFromToken(IMetaDataImport2 *iface, mdSignature signature,
                                             const COR_SIGNATURE **sig_blob, ULONG *len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const BYTE *blob = NULL;
    ULONG blob_len = 0;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(signature), sig_blob, len);

    if (TypeFromToken(signature) != mdtSignature || IsNilToken(signature)) return E_INVALIDARG;
    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_STANDALONESIG, RidFromToken(signature),
                           0, VAL_BLOB, &blob_len, &blob, -1);
    if (FAILED(hr)) return hr;
    if (sig_blob) *sig_blob = blob;
    if (len) *len = blob_len;
    return S_OK;
}

static HRESULT WINAPI import_GetModuleRefProps(IMetaDataImport2 *iface, mdModuleRef module_ref, WCHAR *name, ULONG len,
                                               ULONG *written)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const char *nameA = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %lu, %p)\n", iface, debugstr_mdToken(module_ref), name, len, written);

    if (TypeFromToken(module_ref) != mdtModuleRef || IsNilToken(module_ref)) return E_INVALIDARG;
    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_MODULEREF, RidFromToken(module_ref),
                           0, VAL_STRING, &nameA, -1);
    if (FAILED(hr)) return hr;
    return copy_string_to_wbuf(nameA, name, len, written);
}

static HRESULT WINAPI import_EnumModuleRefs(IMetaDataImport2 *iface, HCORENUM *henum, mdModuleRef *module_refs, ULONG len,
                                            ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, module_refs, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_MODULEREF, mdtModuleRef, henum, module_refs, len, count);
}

static HRESULT WINAPI import_GetTypeSpecFromToken(IMetaDataImport2 *iface, mdTypeSpec typespec,
                                                  const COR_SIGNATURE **sig_blob, ULONG *len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const BYTE *blob = NULL;
    ULONG blob_len = 0;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(typespec), sig_blob, len);

    if (TypeFromToken(typespec) != mdtTypeSpec || IsNilToken(typespec)) return E_INVALIDARG;
    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_TYPESPEC, RidFromToken(typespec),
                           0, VAL_BLOB, &blob_len, &blob, -1);
    if (FAILED(hr)) return hr;
    if (sig_blob) *sig_blob = blob;
    if (len) *len = blob_len;
    return S_OK;
}

static HRESULT WINAPI import_GetNameFromToken(IMetaDataImport2 *iface, mdToken token, const char **name)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    enum table table;
    ULONG col;

    TRACE("(%p, %s, %p)\n", iface, debugstr_mdToken(token), name);

    if (!name) return E_INVALIDARG;
    *name = NULL;
    if (IsNilToken(token)) return E_INVALIDARG;

    switch (TypeFromToken(token))
    {
    case mdtModule:           table = TABLE_MODULE;           col = 1; break;
    case mdtTypeRef:          table = TABLE_TYPEREF;          col = 1; break;
    case mdtTypeDef:          table = TABLE_TYPEDEF;          col = 1; break;
    case mdtFieldDef:         table = TABLE_FIELD;            col = 1; break;
    case mdtMethodDef:        table = TABLE_METHODDEF;        col = 3; break;
    case mdtParamDef:         table = TABLE_PARAM;            col = 2; break;
    case mdtMemberRef:        table = TABLE_MEMBERREF;        col = 1; break;
    case mdtEvent:            table = TABLE_EVENT;            col = 1; break;
    case mdtProperty:         table = TABLE_PROPERTY;         col = 1; break;
    case mdtModuleRef:        table = TABLE_MODULEREF;        col = 0; break;
    case mdtAssembly:         table = TABLE_ASSEMBLY;         col = 7; break;
    case mdtAssemblyRef:      table = TABLE_ASSEMBLYREF;      col = 6; break;
    case mdtFile:             table = TABLE_FILE;             col = 1; break;
    case mdtExportedType:     table = TABLE_EXPORTEDTYPE;     col = 2; break;
    case mdtManifestResource: table = TABLE_MANIFESTRESOURCE; col = 2; break;
    case mdtGenericParam:     table = TABLE_GENERICPARAM;     col = 3; break;
    default:
        return E_INVALIDARG;
    }

    return table_get_columns(&impl->IMetaDataTables_iface, table, RidFromToken(token), col, VAL_STRING, name, -1);
}

static HRESULT WINAPI import_EnumUnresolvedMethods(IMetaDataImport2 *iface, HCORENUM *henum, mdToken *method_defs,
                                                   ULONG len, ULONG *count)
{
    FIXME("(%p, %p, %p, %lu, %p): stub!\n", iface, henum, method_defs, len, count);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_GetUserString(IMetaDataImport2 *iface, mdString string_token, WCHAR *str, ULONG len,
                                           ULONG *written)
{
    FIXME("(%p, %#x, %p, %lu, %p): stub!\n", iface, string_token, str, len, written);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_GetPinvokeMap(IMetaDataImport2 *iface, mdToken field_method_def, ULONG *map_flags,
                                           WCHAR *import_name, ULONG len, ULONG *written, mdModuleRef *target)
{
    FIXME("(%p, %#x, %p, %p, %lu, %p, %p): stub!\n", iface, field_method_def, map_flags, import_name, len, written, target);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_EnumSignatures(IMetaDataImport2 *iface, HCORENUM *henum, mdSignature *sigs, ULONG len,
                                            ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, sigs, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_STANDALONESIG, mdtSignature, henum, sigs, len, count);
}

static HRESULT WINAPI import_EnumTypeSpecs(IMetaDataImport2 *iface, HCORENUM *henum, mdTypeSpec *typespecs, ULONG len,
                                           ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, typespecs, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_TYPESPEC, mdtTypeSpec, henum, typespecs, len, count);
}

static HRESULT WINAPI import_EnumUserStrings(IMetaDataImport2 *iface, HCORENUM *henum, mdString *strings, ULONG len,
                                             ULONG *count)
{
    FIXME("(%p, %p, %p, %lu, %p): stub!\n", iface, henum, strings, len, count);
    return E_NOTIMPL;
}

static HRESULT WINAPI import_GetParamForMethodIndex(IMetaDataImport2 *iface, mdMethodDef token, ULONG param_seq,
                                                    mdParamDef *param_def)
{
    HCORENUM henum = NULL;
    mdParamDef cur_param = mdParamDefNil;
    BOOL found = FALSE;
    HRESULT hr;

    TRACE("(%p, %s, %lu, %p)\n", iface, debugstr_mdToken(token), param_seq, param_def);

    if (!param_def) return E_INVALIDARG;
    *param_def = mdParamDefNil;
    if (TypeFromToken(token) != mdtMethodDef || IsNilToken(token)) return CLDB_E_RECORD_NOTFOUND;

    hr = IMetaDataImport2_EnumParams(iface, &henum, token, &cur_param, 1, NULL);
    while (hr == S_OK)
    {
        ULONG cur_seq = 0;

        hr = IMetaDataImport2_GetParamProps(iface, cur_param, NULL, &cur_seq, NULL, 0, NULL, NULL, NULL, NULL, NULL);
        if (FAILED(hr)) break;
        if (cur_seq == param_seq)
        {
            *param_def = cur_param;
            found = TRUE;
            break;
        }
        hr = IMetaDataImport2_EnumParams(iface, &henum, token, &cur_param, 1, NULL);
    }
    IMetaDataImport2_CloseEnum(iface, henum);
    if (FAILED(hr)) return hr;
    return found ? S_OK : CLDB_E_RECORD_NOTFOUND;
}

static HRESULT WINAPI import_EnumCustomAttributes(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdToken parent,
                                                  mdToken token_type, mdCustomAttribute *ret_attrs, ULONG len,
                                                  ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    HRESULT hr;

    TRACE("(%p, %p, %s, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(parent), debugstr_mdToken(token_type),
          ret_attrs, len, count);

    if (IsNilToken(parent) || TypeFromToken(parent) == mdtCustomAttribute) return S_FALSE;
    if (token_type != mdTokenNil && token_type != mdtMethodDef && token_type != mdtMemberRef) return S_FALSE;

    if (!*ret_henum)
    {
        struct token_array attrs;
        ULONG rows, row;

        if (FAILED((hr = token_array_init(&attrs)))) return hr;
        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_CUSTOMATTRIBUTE, &rows))))
        {
            token_array_free(attrs);
            return hr;
        }

        for (row = 1; row <= rows; row++)
        {
            mdToken cur_parent, ctor;

            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_CUSTOMATTRIBUTE, row, 0, VAL_RAW, &cur_parent, 1,
                                   VAL_RAW, &ctor, -1);
            if (FAILED(hr)) break;
            if (parent == cur_parent && (token_type == mdTokenNil || TypeFromToken(ctor) == token_type) &&
                FAILED((hr = token_array_append(&attrs, TokenFromRid(row, mdtCustomAttribute)))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&attrs, ret_henum);
        token_array_free(attrs);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, ret_attrs, len, count);
}

static HRESULT WINAPI import_GetCustomAttributeProps(IMetaDataImport2 *iface, mdCustomAttribute custom_attr, mdToken *ret_parent,
                                                     mdToken *ret_type, const BYTE **ret_blob, ULONG *ret_len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    mdToken parent, ctor;
    const BYTE *val;
    ULONG val_len;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p, %p, %p)\n", iface, debugstr_mdToken(custom_attr), ret_parent, ret_type, ret_blob, ret_len);

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_CUSTOMATTRIBUTE, RidFromToken(custom_attr), 0, VAL_RAW,
                           &parent, 1, VAL_RAW, &ctor, 2, VAL_BLOB, &val_len, &val, -1);
    if (FAILED(hr)) return hr;

    if (ret_parent) *ret_parent = parent;
    if (ret_type) *ret_type = ctor;
    if (ret_blob) *ret_blob = val;
    if (ret_len) *ret_len = val_len;

    return S_OK;
}

static HRESULT WINAPI import_FindTypeRef(IMetaDataImport2 *iface, mdToken resolution_scope, const WCHAR *name,
                                         mdTypeRef *typeref)
{
    CorTokenType scope_type = TypeFromToken(resolution_scope);
    ULONG cur_name_len = 80;
    HCORENUM henum = NULL;
    mdTypeRef cur_typeref;
    BOOL found = FALSE;
    WCHAR *cur_name;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p)\n", iface, debugstr_mdToken(resolution_scope), debugstr_w(name), typeref);

    if (resolution_scope != mdTokenNil)
    {
        switch (scope_type)
        {
        case mdtTypeRef:
        case mdtModuleRef:
        case mdtModule:
        case mdtAssemblyRef:
            break;
        default:
            return CLDB_E_RECORD_NOTFOUND;
        }
    }

    if (FAILED((hr = IMetaDataImport2_EnumTypeRefs(iface, &henum, &cur_typeref, 1, NULL)))) return hr;
    if (!((cur_name = malloc(sizeof(WCHAR) * cur_name_len))))
    {
        IMetaDataImport2_CloseEnum(iface, henum);
        return E_OUTOFMEMORY;
    }
    while (hr == S_OK)
    {
        mdToken cur_scope;
        ULONG reqd;

        hr = IMetaDataImport2_GetTypeRefProps(iface, cur_typeref, &cur_scope, cur_name, cur_name_len, &reqd);
        if (hr == CLDB_S_TRUNCATION)
        {
            void *tmp;

            if (!((tmp = realloc(cur_name, sizeof(WCHAR) * reqd))))
            {
                hr = E_OUTOFMEMORY;
                break;
            }
            cur_name = tmp;
            cur_name_len = reqd;
            continue;
        }
        else if (FAILED(hr)) break;
        if (!wcsncmp(name, cur_name, cur_name_len) && resolution_scope == cur_scope)
        {
            found = TRUE;
            break;
        }

        hr = IMetaDataImport2_EnumTypeRefs(iface, &henum, &cur_typeref, 1, NULL);
    }

    free(cur_name);
    IMetaDataImport2_CloseEnum(iface, henum);

    if (FAILED(hr)) return hr;
    if (!found) return CLDB_E_RECORD_NOTFOUND;

    *typeref = cur_typeref;
    return S_OK;
}

static HRESULT WINAPI import_GetMemberProps(IMetaDataImport2 *iface, mdToken member, mdTypeDef *type_def, WCHAR *name,
                                            ULONG member_len, ULONG *member_written, ULONG *flags,
                                            const COR_SIGNATURE **sig_blob, ULONG *blob_len, ULONG *rva,
                                            ULONG *impl_flags, ULONG *value_type_flag, UVCP_CONSTANT *value,
                                            ULONG *value_len)
{
    TRACE("(%p, %s, %p, %p, %lu, %p, %p, %p, %p, %p, %p, %p, %p, %p)\n", iface, debugstr_mdToken(member), type_def,
          name, member_len, member_written, flags, sig_blob, blob_len, rva, impl_flags, value_type_flag, value, value_len);

    if (TypeFromToken(member) == mdtMethodDef)
    {
        if (value_type_flag) *value_type_flag = ELEMENT_TYPE_VOID;
        if (value) *value = NULL;
        if (value_len) *value_len = 0;
        return IMetaDataImport2_GetMethodProps(iface, member, type_def, name, member_len, member_written,
                                               flags, sig_blob, blob_len, rva, impl_flags);
    }
    if (TypeFromToken(member) == mdtFieldDef)
    {
        if (rva) *rva = 0;
        if (impl_flags) *impl_flags = 0;
        return IMetaDataImport2_GetFieldProps(iface, member, type_def, name, member_len, member_written,
                                              flags, sig_blob, blob_len, value_type_flag, value, value_len);
    }
    return E_INVALIDARG;
}

static HRESULT token_get_constant_value(IMetaDataImport2 *iface, mdToken token, ULONG *value_type, const BYTE **value,
                                        ULONG *value_len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG type = TypeFromToken(token), row, num_constant;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p, %p)\n", iface, debugstr_mdToken(token), value_type, value, value_len);
    assert(type == mdtFieldDef || type == mdtParamDef || type == mdtProperty);

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_CONSTANT, &num_constant)))) return hr;

    *value_type = ELEMENT_TYPE_VOID;
    *value = NULL;
    *value_len = 0;
    if (!num_constant) return S_OK;

    for (row = 1; row <= num_constant; row++)
    {
        ULONG parent, len;

        if (FAILED((hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_CONSTANT, 1, row, &parent))))
            break;
        if (parent == token)
        {
            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_CONSTANT, row, 0, VAL_RAW, value_type, 2,
                                   VAL_BLOB, &len, value, -1);
            if (FAILED(hr)) break;

            if (*value_type == ELEMENT_TYPE_STRING)
                *value_len = len / sizeof(WCHAR);
            else
                *value_len = 0; /* For non-strings, native sets len to 0. */
            break;
        }
    }
    return hr;
}

static HRESULT fielddef_get_parent_typedef(IMetaDataImport2 *iface, mdFieldDef field, mdTypeDef *parent)
{
    return token_get_parent_typedef(iface, field, iface->lpVtbl->EnumFields, parent);
}

static HRESULT WINAPI import_GetFieldProps(IMetaDataImport2 *iface, mdFieldDef fielddef, mdTypeDef *type_def,
                                           WCHAR *field_name, ULONG name_len, ULONG *name_written, ULONG *flags,
                                           const COR_SIGNATURE **ret_sig_blob, ULONG *ret_sig_len, ULONG *value_type_flag,
                                           UVCP_CONSTANT *value, ULONG *value_len)
{
    ULONG attrs = 0, sig_len = 0, name_needed = 0, val_len = 0, val_type = ELEMENT_TYPE_VOID;
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const BYTE *sig_blob = NULL, *val_blob = NULL;
    mdToken parent = mdTypeDefNil;

    TRACE("(%p, %s, %p, %p, %lu, %p, %p, %p, %p, %p, %p, %p)\n", iface, debugstr_mdToken(fielddef), type_def,
          field_name, name_len, name_written, flags, ret_sig_blob, ret_sig_len, value_type_flag, value, value_len);

    if (TypeFromToken(fielddef) != mdtFieldDef) return S_FALSE;

    if (field_name && name_len)
        field_name[0] = L'\0';
    if (!IsNilToken(fielddef))
    {
        const ULONG row = RidFromToken(fielddef);
        const char *nameA;
        HRESULT hr;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_FIELD, row, 0, VAL_RAW, &attrs, 1, VAL_STRING,
                               &nameA, 2, VAL_BLOB, &sig_len, &sig_blob, -1);
        if (FAILED((hr))) return hr;
        if (FAILED((hr = fielddef_get_parent_typedef(iface, fielddef, &parent))))
            return hr;
        if (FAILED((hr = token_get_constant_value(iface, fielddef, &val_type, &val_blob, &val_len))))
            return hr;

        name_needed = MultiByteToWideChar(CP_ACP, 0, nameA, -1, NULL, 0);
        if (field_name && name_len)
        {
            ULONG n = MultiByteToWideChar(CP_ACP, 0, nameA, min(strlen(nameA), name_len - 1), field_name, name_len - 1);
            field_name[n] = L'\0';
        }
    }
    if (type_def)
        *type_def = parent;
    if (name_written)
        *name_written = name_needed;
    if (flags)
        *flags = attrs;
    if (ret_sig_blob)
        *ret_sig_blob = sig_blob;
    if (ret_sig_len)
        *ret_sig_len = sig_len;
    if (value_type_flag)
        *value_type_flag = val_type;
    if (value)
        *value = (UVCP_CONSTANT)val_blob;
    if (value_len)
        *value_len = val_len;

    return (field_name && name_needed > name_len) ? CLDB_S_TRUNCATION : S_OK;
}

static HRESULT property_get_parent_typedef(IMetaDataImport2 *iface, mdProperty property, mdTypeDef *parent)
{
    return token_get_parent_typedef(iface, property, iface->lpVtbl->EnumProperties, parent);
}

static HRESULT WINAPI import_GetPropertyProps(IMetaDataImport2 *iface, mdProperty prop, mdTypeDef *type_def, WCHAR *name,
                                              ULONG name_len, ULONG *name_written, ULONG *prop_flags,
                                              const COR_SIGNATURE **ret_sig_blob, ULONG *ret_sig_len,
                                              ULONG *value_type_flag, UVCP_CONSTANT *default_value, ULONG *value_len,
                                              mdMethodDef *ret_set_method, mdMethodDef *ret_get_method,
                                              mdMethodDef *other_methods, ULONG other_len, ULONG *ret_other_count)
{
    ULONG flags = 0, sig_len = 0, name_needed = 0, val_len = 0, val_type = ELEMENT_TYPE_VOID, other_count = 0;
    mdToken parent = mdTypeDefNil, get_method = mdMethodDefNil, set_method = mdMethodDefNil;
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const BYTE *sig_blob = NULL, *val_blob = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p, %lu, %p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %lu, %p)\n", iface, debugstr_mdToken(prop),
          type_def, name, name_len, name_written, prop_flags, ret_sig_blob, ret_sig_len, value_type_flag, default_value,
          value_len, ret_set_method, ret_get_method, other_methods, other_len, ret_other_count);

    if (TypeFromToken(prop) != mdtProperty) return S_FALSE;

    if (name && name_len)
        name[0] = L'\0';
    if (!IsNilToken(prop))
    {
        ULONG num_methodsemantics, semantic_row;
        const ULONG row = RidFromToken(prop);
        const char *nameA;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_PROPERTY, row, 0, VAL_RAW, &flags, 1, VAL_STRING,
                               &nameA, 2, VAL_BLOB, &sig_len, &sig_blob, -1);
        if (FAILED(hr)) return hr;
        if (FAILED((hr = property_get_parent_typedef(&impl->IMetaDataImport2_iface, prop, &parent))))
            return hr;
        if (FAILED((hr = token_get_constant_value(&impl->IMetaDataImport2_iface, prop, &val_type, &val_blob, &val_len))))
            return hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, &num_methodsemantics))))
            return hr;

        for (semantic_row = 1; semantic_row <= num_methodsemantics; semantic_row++)
        {
            ULONG assoc_token, semantic, method;

            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODSEMANTICS, semantic_row, 0, VAL_RAW,
                &semantic, 1, VAL_RAW, &method, 2, VAL_RAW, &assoc_token, -1);
            if (FAILED(hr)) return hr;
            if (assoc_token != prop) continue;
            if (IsNilToken(get_method) && semantic & msGetter)
                get_method = TokenFromRid(method, mdtMethodDef);
            else if (IsNilToken(set_method) && semantic & msSetter)
                set_method = TokenFromRid(method, mdtMethodDef);
            else if (other_methods && other_count < other_len && semantic & msOther)
                other_methods[other_count++] = TokenFromRid(method, mdtMethodDef);
        }

        name_needed = MultiByteToWideChar(CP_ACP, 0, nameA, -1, NULL, 0);
        if (name && name_len)
        {
            ULONG n = MultiByteToWideChar(CP_ACP, 0, nameA, min(strlen(nameA), name_len - 1), name, name_len - 1);
            name[n] = L'\0';
        }
    }
    if (type_def)
        *type_def = parent;
    if (name_written)
        *name_written = name_needed;
    if (prop_flags)
        *prop_flags = flags;
    if (ret_sig_blob)
        *ret_sig_blob = sig_blob;
    if (ret_sig_len)
        *ret_sig_len = sig_len;
    if (value_type_flag)
        *value_type_flag = val_type;
    if (default_value)
        *default_value = (UVCP_CONSTANT)val_blob;
    if (value_len)
        *value_len = val_len;
    if (ret_get_method)
        *ret_get_method = get_method;
    if (ret_set_method)
        *ret_set_method = set_method;
    if (ret_other_count)
        *ret_other_count = other_count;
    return S_OK;
}

static HRESULT paramdef_get_parent_methoddef(IMetaDataTables *tables, mdParamDef param_def, mdMethodDef *parent)
{
    ULONG num_methods = 0, num_params = 0, row;
    ULONG target = RidFromToken(param_def);
    HRESULT hr;

    *parent = mdMethodDefNil;
    if (FAILED((hr = table_get_num_rows(tables, TABLE_METHODDEF, &num_methods)))) return hr;
    if (FAILED((hr = table_get_num_rows(tables, TABLE_PARAM, &num_params)))) return hr;
    if (!target || target > num_params) return S_OK;

    for (row = 1; row <= num_methods; row++)
    {
        ULONG start = 0, end = 0;

        if (FAILED((hr = IMetaDataTables_GetColumn(tables, TABLE_METHODDEF, 5, row, &start)))) return hr;
        start = RidFromToken(start);
        if (!start || start > num_params) continue;
        if (row < num_methods)
        {
            if (FAILED((hr = IMetaDataTables_GetColumn(tables, TABLE_METHODDEF, 5, row + 1, &end)))) return hr;
            end = RidFromToken(end);
            if (!end || end > num_params + 1) end = num_params + 1;
            end--;
        }
        else
            end = num_params;

        if (target >= start && target <= end)
        {
            *parent = TokenFromRid(row, mdtMethodDef);
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI import_GetParamProps(IMetaDataImport2 *iface, mdParamDef param_def, mdMethodDef *method_def,
                                           ULONG *param_seq, WCHAR *name, ULONG name_len, ULONG *name_written,
                                           ULONG *ret_flags, ULONG *value_type_flag, UVCP_CONSTANT *value,
                                           ULONG *value_len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG flags = 0, seq = 0, name_needed = 0, val_len = 0, val_type = ELEMENT_TYPE_VOID;
    mdMethodDef parent = mdMethodDefNil;
    const BYTE *val_blob = NULL;
    HRESULT str_hr = S_OK;

    TRACE("(%p, %s, %p, %p, %p, %lu, %p, %p, %p, %p, %p)\n", iface, debugstr_mdToken(param_def), method_def,
          param_seq, name, name_len, name_written, ret_flags, value_type_flag, value, value_len);

    if (TypeFromToken(param_def) != mdtParamDef) return S_FALSE;
    if (name && name_len) name[0] = L'\0';

    if (!IsNilToken(param_def))
    {
        const char *nameA = NULL;
        HRESULT hr;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_PARAM, RidFromToken(param_def),
                               0, VAL_RAW, &flags,
                               1, VAL_RAW, &seq,
                               2, VAL_STRING, &nameA,
                               -1);
        if (FAILED(hr)) return hr;
        if (method_def && FAILED((hr = paramdef_get_parent_methoddef(&impl->IMetaDataTables_iface, param_def, &parent))))
            return hr;
        if ((value_type_flag || value || value_len) &&
            FAILED((hr = token_get_constant_value(iface, param_def, &val_type, &val_blob, &val_len))))
            return hr;

        str_hr = copy_string_to_wbuf(nameA, name, name_len, &name_needed);
        if (FAILED(str_hr)) return str_hr;
    }

    if (method_def) *method_def = parent;
    if (param_seq) *param_seq = seq;
    if (name_written) *name_written = name_needed;
    if (ret_flags) *ret_flags = flags;
    if (value_type_flag) *value_type_flag = val_type;
    if (value) *value = (UVCP_CONSTANT)val_blob;
    if (value_len) *value_len = val_len;

    return str_hr;
}

static HRESULT token_memberrefparent_get_type_path(IMetaDataImport2 *iface, mdToken token, struct clr_type_path *path)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const CorTokenType type = TypeFromToken(token);

    switch (type)
    {
    case mdtTypeDef:
    case mdtTypeRef:
        return token_typedeforref_get_type_path(&impl->IMetaDataTables_iface, token, path);
    case mdtMethodDef:
    {
        mdTypeDef parent;
        HRESULT hr;

        if (FAILED((hr = methoddef_get_parent_typedef(&impl->IMetaDataImport2_iface, token, &parent))))
            return hr;
        return token_memberrefparent_get_type_path(&impl->IMetaDataImport2_iface, parent, path);
    }
    case mdtModuleRef:
    case mdtTypeSpec:
        FIXME("Unsupported token: %s\n", debugstr_mdToken(token));
        return S_FALSE;
    default:
        ERR("Unexpected MemberRefParent token: %s\n", debugstr_mdToken(token));
        return S_FALSE;
    }
}

/* The token should be of type HasCustomAttribute, i.e a MethodDef/MemberRef row pointing to the custom attribute
 * constructor. */
static HRESULT token_hascustomattribute_get_name(IMetaDataImport2 *iface, mdToken token, const char **ctor_name,
                                                 struct clr_type_path *attr_type_path)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const CorTokenType type = TypeFromToken(token);
    const ULONG row = RidFromToken(token);
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(token), ctor_name, attr_type_path);

    assert(type == mdtMemberRef || type == mdtMethodDef);

    if (type == mdtMemberRef)
    {
        ULONG parent_class;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_MEMBERREF, row, 0, VAL_RAW, &parent_class, 1,
                               VAL_STRING, ctor_name, -1);
        if (FAILED(hr)) return hr;
        if (FAILED((hr = token_memberrefparent_get_type_path(iface, parent_class, attr_type_path)))) return hr;
    }
    else /* mdtMethodDef */
    {
        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODDEF, row, 3, VAL_STRING, ctor_name, -1);
        if (FAILED(hr)) return hr;
        hr = token_memberrefparent_get_type_path(iface, token, attr_type_path);
    }

    return hr;
}

static HRESULT WINAPI import_GetCustomAttributeByName(IMetaDataImport2 *iface, mdToken obj, const WCHAR *name,
                                                      const BYTE **data, ULONG *len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    struct clr_type_path attr_type_path;
    ULONG row, num_rows, data_len = 0;
    const BYTE *data_blob = NULL;
    BOOL found = FALSE;
    size_t lenA;
    char *nameA;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p, %p)\n", iface, debugstr_mdToken(obj), debugstr_w(name), data, len);

    /* From Partition II.22.10, "CustomAttribute": "Parent can be an index into any metadata table, except the
     * CustomAttribute table itself." */
    if (!name || IsNilToken(obj) || TypeFromToken(obj) == mdtCustomAttribute) return S_FALSE;

    lenA = WideCharToMultiByte(0, 0, name, -1, NULL, 0, NULL, NULL);
    if (!(nameA = calloc(lenA, sizeof(*nameA)))) return E_OUTOFMEMORY;
    WideCharToMultiByte(0, 0, name, -1, nameA, lenA, NULL, NULL);
    attr_type_path = type_split_name(nameA);

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_CUSTOMATTRIBUTE, &num_rows)))) goto done;
    for (row = 1; row <= num_rows; row++)
    {
        ULONG parent = 0, type;

        hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_CUSTOMATTRIBUTE, 0, row, &parent);
        if (FAILED(hr)) goto done;
        if (parent == obj)
        {
            struct clr_type_path cur_type_path = { "", 0, "" };
            const char *cur_ctor_name = NULL;

            hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_CUSTOMATTRIBUTE, row, 1, VAL_RAW, &type, 2,
                                   VAL_BLOB, &data_len, &data_blob, -1);
            if (FAILED(hr)) goto done;
            hr = token_hascustomattribute_get_name(&impl->IMetaDataImport2_iface, type, &cur_ctor_name, &cur_type_path);
            if (FAILED(hr)) goto done;
            if (hr != S_OK || !cur_ctor_name) continue;

            if (strcmp(COR_CTOR_METHOD_NAME, cur_ctor_name))
            {
                ERR("Unexpected constructor name for CustomAttribute %#lx: %s\n", row, debugstr_a(cur_ctor_name));
                continue;
            }
            if (!clr_type_path_equals(&attr_type_path, &cur_type_path)) continue;
            found = TRUE;
            break;
        }
    }
    if (found)
    {
        if (data) *data = data_blob;
        if (len) *len = data_len;
    }

done:
    free(nameA);
    if (FAILED(hr))
        return hr;
    return found ? S_OK : S_FALSE;
}

static BOOL WINAPI import_IsValidToken(IMetaDataImport2 *iface, mdToken token)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rid = RidFromToken(token), rows = 0;

    TRACE("(%p, %s)\n", iface, debugstr_mdToken(token));

    if (!rid) return FALSE;

    switch (TypeFromToken(token))
    {
    case mdtString:
        return rid < assembly_get_heap_size(impl->assembly, HEAP_USER_STRING);
    case mdtModule:
    case mdtTypeRef:
    case mdtTypeDef:
    case mdtFieldDef:
    case mdtMethodDef:
    case mdtParamDef:
    case mdtInterfaceImpl:
    case mdtMemberRef:
    case mdtCustomAttribute:
    case mdtPermission:
    case mdtSignature:
    case mdtEvent:
    case mdtProperty:
    case mdtModuleRef:
    case mdtTypeSpec:
    case mdtAssembly:
    case mdtAssemblyRef:
    case mdtFile:
    case mdtExportedType:
    case mdtManifestResource:
    case mdtGenericParam:
    case mdtMethodSpec:
    case mdtGenericParamConstraint:
        if (FAILED(table_get_num_rows(&impl->IMetaDataTables_iface, TypeFromToken(token) >> 24, &rows)))
            return FALSE;
        return rid <= rows;
    default:
        return FALSE;
    }
}

static HRESULT WINAPI import_GetNestedClassProps(IMetaDataImport2 *iface, mdTypeDef nested_class,
                                                 mdTypeDef *enclosing_class)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG rows = 0, row;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_mdToken(nested_class), enclosing_class);

    if (TypeFromToken(nested_class) != mdtTypeDef || IsNilToken(nested_class))
        return CLDB_E_RECORD_NOTFOUND;

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_NESTEDCLASS, &rows))))
        return hr;

    for (row = 1; row <= rows; row++)
    {
        ULONG nested_rid = 0, enclosing_rid = 0;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_NESTEDCLASS, row,
                               0, VAL_RAW, &nested_rid,
                               1, VAL_RAW, &enclosing_rid,
                               -1);
        if (FAILED(hr)) return hr;
        if (nested_rid == RidFromToken(nested_class))
        {
            if (enclosing_class) *enclosing_class = TokenFromRid(enclosing_rid, mdtTypeDef);
            return S_OK;
        }
    }

    return CLDB_E_RECORD_NOTFOUND;
}

#ifndef IMAGE_CEE_CS_CALLCONV_MASK
#define IMAGE_CEE_CS_CALLCONV_DEFAULT  0x00
#define IMAGE_CEE_CS_CALLCONV_C        0x01
#define IMAGE_CEE_CS_CALLCONV_STDCALL  0x02
#define IMAGE_CEE_CS_CALLCONV_THISCALL 0x03
#define IMAGE_CEE_CS_CALLCONV_FASTCALL 0x04
#define IMAGE_CEE_CS_CALLCONV_MASK     0x0f
#endif

static HRESULT WINAPI import_GetNativeCallConvFromSig(IMetaDataImport2 *iface, const BYTE *sig_blob, ULONG len,
                                                      ULONG *call_conv)
{
    TRACE("(%p, %p, %lu, %p)\n", iface, sig_blob, len, call_conv);

    if (!sig_blob || !len || !call_conv) return E_INVALIDARG;

    switch (sig_blob[0] & IMAGE_CEE_CS_CALLCONV_MASK)
    {
    case IMAGE_CEE_CS_CALLCONV_DEFAULT:
        *call_conv = pmCallConvWinapi;
        return S_OK;
    case IMAGE_CEE_CS_CALLCONV_C:
        *call_conv = pmCallConvCdecl;
        return S_OK;
    case IMAGE_CEE_CS_CALLCONV_STDCALL:
        *call_conv = pmCallConvStdcall;
        return S_OK;
    case IMAGE_CEE_CS_CALLCONV_THISCALL:
        *call_conv = pmCallConvThiscall;
        return S_OK;
    case IMAGE_CEE_CS_CALLCONV_FASTCALL:
        *call_conv = pmCallConvFastcall;
        return S_OK;
    default:
        return META_E_BAD_SIGNATURE;
    }
}

static HRESULT is_token_in_typedef1(IMetaDataTables *tables, enum table list_table, ULONG col,
                                    ULONG target_rid, int *is_global)
{
    ULONG td_rows = 0, list_rows = 0, start = 0, end = 0;
    HRESULT hr;

    *is_global = FALSE;
    if (FAILED((hr = table_get_num_rows(tables, TABLE_TYPEDEF, &td_rows)))) return hr;
    if (FAILED((hr = table_get_num_rows(tables, list_table, &list_rows)))) return hr;
    if (!td_rows || !target_rid || target_rid > list_rows) return S_OK;

    if (FAILED((hr = IMetaDataTables_GetColumn(tables, TABLE_TYPEDEF, col, 1, &start)))) return hr;
    start = RidFromToken(start);
    if (!start || start > list_rows) return S_OK;

    if (td_rows > 1)
    {
        if (FAILED((hr = IMetaDataTables_GetColumn(tables, TABLE_TYPEDEF, col, 2, &end)))) return hr;
        end = RidFromToken(end);
        if (!end || end > list_rows + 1) end = list_rows + 1;
        end--;
    }
    else
        end = list_rows;

    if (start <= end && target_rid >= start && target_rid <= end)
        *is_global = TRUE;
    return S_OK;
}

static HRESULT WINAPI import_IsGlobal(IMetaDataImport2 *iface, mdToken token, int *is_global)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %s, %p)\n", iface, debugstr_mdToken(token), is_global);

    if (!is_global) return E_INVALIDARG;
    *is_global = FALSE;

    switch (TypeFromToken(token))
    {
    case mdtTypeDef:
        *is_global = (RidFromToken(token) == 1);
        return S_OK;
    case mdtMethodDef:
        return is_token_in_typedef1(&impl->IMetaDataTables_iface, TABLE_METHODDEF, 5,
                                    RidFromToken(token), is_global);
    case mdtFieldDef:
        return is_token_in_typedef1(&impl->IMetaDataTables_iface, TABLE_FIELD, 4,
                                    RidFromToken(token), is_global);
    default:
        return E_INVALIDARG;
    }
}

/* IMetaDataImport2 methods */

static HRESULT WINAPI import2_EnumGenericParams(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdToken token,
                                                mdGenericParam *params, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(token), params, len, count);

    if (count) *count = 0;
    if (!ret_henum) return E_INVALIDARG;

    if (!*ret_henum)
    {
        struct token_array arr;
        ULONG rows = 0, row;
        HRESULT hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_GENERICPARAM, &rows)))) return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_array_init(&arr)))) return hr;

        for (row = 1; row <= rows; row++)
        {
            ULONG owner = mdTokenNil;

            hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_GENERICPARAM, 2, row, &owner);
            if (FAILED(hr)) break;
            if ((IsNilToken(token) || owner == token) &&
                FAILED((hr = token_array_append(&arr, TokenFromRid(row, mdtGenericParam)))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&arr, ret_henum);
        token_array_free(arr);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, params, len, count);
}

static HRESULT WINAPI import2_GetGenericParamProps(IMetaDataImport2 *iface, mdGenericParam param, ULONG *idx,
                                                   ULONG *ret_flags, mdToken *parent, DWORD *reserved,
                                                   WCHAR *name, ULONG len, ULONG *reqd)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG number = 0, flags = 0, owner = mdTokenNil;
    const char *nameA = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p, %p, %p, %p, %lu, %p)\n", iface, debugstr_mdToken(param), idx, ret_flags, parent,
          reserved, name, len, reqd);

    if (TypeFromToken(param) != mdtGenericParam || IsNilToken(param))
        return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_GENERICPARAM, RidFromToken(param),
                           0, VAL_RAW, &number,
                           1, VAL_RAW, &flags,
                           2, VAL_RAW, &owner,
                           3, VAL_STRING, &nameA,
                           -1);
    if (FAILED(hr)) return hr;

    if (idx) *idx = number;
    if (ret_flags) *ret_flags = flags;
    if (parent) *parent = owner;
    /* Native leaves *reserved untouched. */

    return copy_string_to_wbuf(nameA, name, len, reqd);
}

static HRESULT WINAPI import2_GetMethodSpecProps(IMetaDataImport2 *iface, mdMethodSpec method, mdToken *parent,
                                                 const COR_SIGNATURE **sig_blob, ULONG *sig_len)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG method_tok = mdTokenNil, blob_len = 0;
    const BYTE *blob = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p, %p)\n", iface, debugstr_mdToken(method), parent, sig_blob, sig_len);

    if (TypeFromToken(method) != mdtMethodSpec || IsNilToken(method))
        return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_METHODSPEC, RidFromToken(method),
                           0, VAL_RAW, &method_tok,
                           1, VAL_BLOB, &blob_len, &blob,
                           -1);
    if (FAILED(hr)) return hr;

    if (parent) *parent = method_tok;
    if (sig_blob) *sig_blob = blob;
    if (sig_len) *sig_len = blob_len;
    return S_OK;
}

static HRESULT WINAPI import2_EnumGenericParamConstraints(IMetaDataImport2 *iface, HCORENUM *ret_henum,
                                                          mdGenericParam param, mdGenericParamConstraint *constraints,
                                                          ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(param), constraints, len, count);

    if (count) *count = 0;
    if (!ret_henum) return E_INVALIDARG;
    if (!IsNilToken(param) && TypeFromToken(param) != mdtGenericParam) return S_FALSE;

    if (!*ret_henum)
    {
        struct token_array arr;
        ULONG rows = 0, row;
        HRESULT hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_GENERICPARAMCONSTRAINT, &rows))))
            return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_array_init(&arr)))) return hr;

        for (row = 1; row <= rows; row++)
        {
            ULONG owner_rid = 0;

            hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_GENERICPARAMCONSTRAINT, 0, row, &owner_rid);
            if (FAILED(hr)) break;
            if ((IsNilToken(param) || owner_rid == RidFromToken(param)) &&
                FAILED((hr = token_array_append(&arr, TokenFromRid(row, mdtGenericParamConstraint)))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&arr, ret_henum);
        token_array_free(arr);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, constraints, len, count);
}

static HRESULT WINAPI import2_GetGenericParamConstraintProps(IMetaDataImport2 *iface, mdGenericParamConstraint constraint,
                                                             mdGenericParam *param, mdToken *type)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    ULONG owner_rid = 0, constraint_tok = mdTokenNil;
    HRESULT hr;

    TRACE("(%p, %s, %p, %p)\n", iface, debugstr_mdToken(constraint), param, type);

    if (TypeFromToken(constraint) != mdtGenericParamConstraint || IsNilToken(constraint))
        return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_GENERICPARAMCONSTRAINT, RidFromToken(constraint),
                           0, VAL_RAW, &owner_rid,
                           1, VAL_RAW, &constraint_tok,
                           -1);
    if (FAILED(hr)) return hr;

    if (param) *param = TokenFromRid(owner_rid, mdtGenericParam);
    if (type) *type = constraint_tok;
    return S_OK;
}

static HRESULT WINAPI import2_GetPEKind(IMetaDataImport2 *iface, DWORD *kind, DWORD *machine)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %p, %p)\n", iface, kind, machine);

    assembly_get_pe_kind(impl->assembly, kind, machine);
    return S_OK;
}

static HRESULT WINAPI import2_GetVersionString(IMetaDataImport2 *iface, WCHAR *version, DWORD len, DWORD *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);
    const char *ver = assembly_get_version(impl->assembly);
    ULONG written = 0;
    HRESULT hr;

    TRACE("(%p, %p, %lu, %p)\n", iface, version, len, count);

    hr = copy_string_to_wbuf(ver, version, len, &written);
    if (count) *count = written;
    return hr;
}

static HRESULT WINAPI import2_EnumMethodSpecs(IMetaDataImport2 *iface, HCORENUM *ret_henum, mdToken token,
                                              mdMethodSpec *specs, ULONG len, ULONG *reqd)
{
    struct metadata_tables *impl = impl_from_IMetaDataImport2(iface);

    TRACE("(%p, %p, %s, %p, %lu, %p)\n", iface, ret_henum, debugstr_mdToken(token), specs, len, reqd);

    if (reqd) *reqd = 0;
    if (!ret_henum) return E_INVALIDARG;

    if (!*ret_henum)
    {
        struct token_array arr;
        ULONG rows = 0, row;
        HRESULT hr;

        if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_METHODSPEC, &rows)))) return hr;
        if (!rows) return S_FALSE;
        if (FAILED((hr = token_array_init(&arr)))) return hr;

        for (row = 1; row <= rows; row++)
        {
            ULONG method_tok = mdTokenNil;

            hr = IMetaDataTables_GetColumn(&impl->IMetaDataTables_iface, TABLE_METHODSPEC, 0, row, &method_tok);
            if (FAILED(hr)) break;
            if ((IsNilToken(token) || method_tok == token) &&
                FAILED((hr = token_array_append(&arr, TokenFromRid(row, mdtMethodSpec)))))
                break;
        }

        if (SUCCEEDED(hr))
            hr = token_array_to_enum(&arr, ret_henum);
        token_array_free(arr);
        if (hr != S_OK) return hr;
    }

    return token_enum_get_entries(*ret_henum, specs, len, reqd);
}

static const IMetaDataImport2Vtbl import2_vtbl = {
    import_QueryInterface,
    import_AddRef,
    import_Release,
    import_CloseEnum,
    import_CountEnum,
    import_ResetEnum,
    import_EnumTypeDefs,
    import_EnumInterfaceImpls,
    import_EnumTypeRefs,
    import_FindTypeDefByName,
    import_GetScopeProps,
    import_GetModuleFromScope,
    import_GetTypeDefProps,
    import_GetInterfaceImplProps,
    import_GetTypeRefProps,
    import_ResolveTypeRef,
    import_EnumMembers,
    import_EnumMembersWithName,
    import_EnumMethods,
    import_EnumMethodsWithName,
    import_EnumFields,
    import_EnumFieldsWithName,
    import_EnumParams,
    import_EnumMemberRefs,
    import_EnumMethodImpls,
    import_EnumPermissionSets,
    import_FindMember,
    import_FindMethod,
    import_FindField,
    import_FindMemberRef,
    import_GetMethodProps,
    import_GetMemberRefProps,
    import_EnumProperties,
    import_EnumEvents,
    import_GetEventProps,
    import_EnumMethodSemantics,
    import_GetMethodSemantics,
    import_GetClassLayout,
    import_GetFieldMarshal,
    import_GetRVA,
    import_GetPermissionSetProps,
    import_GetSigFromToken,
    import_GetModuleRefProps,
    import_EnumModuleRefs,
    import_GetTypeSpecFromToken,
    import_GetNameFromToken,
    import_EnumUnresolvedMethods,
    import_GetUserString,
    import_GetPinvokeMap,
    import_EnumSignatures,
    import_EnumTypeSpecs,
    import_EnumUserStrings,
    import_GetParamForMethodIndex,
    import_EnumCustomAttributes,
    import_GetCustomAttributeProps,
    import_FindTypeRef,
    import_GetMemberProps,
    import_GetFieldProps,
    import_GetPropertyProps,
    import_GetParamProps,
    import_GetCustomAttributeByName,
    import_IsValidToken,
    import_GetNestedClassProps,
    import_GetNativeCallConvFromSig,
    import_IsGlobal,
    import2_EnumGenericParams,
    import2_GetGenericParamProps,
    import2_GetMethodSpecProps,
    import2_EnumGenericParamConstraints,
    import2_GetGenericParamConstraintProps,
    import2_GetPEKind,
    import2_GetVersionString,
    import2_EnumMethodSpecs
};

/* IMetaDataAssemblyImport implementation */

static inline struct metadata_tables *impl_from_IMetaDataAssemblyImport(IMetaDataAssemblyImport *iface)
{
    return CONTAINING_RECORD(iface, struct metadata_tables, IMetaDataAssemblyImport_iface);
}

static HRESULT WINAPI asm_QueryInterface(IMetaDataAssemblyImport *iface, REFIID iid, void **out)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    return IMetaDataTables_QueryInterface(&impl->IMetaDataTables_iface, iid, out);
}

static ULONG WINAPI asm_AddRef(IMetaDataAssemblyImport *iface)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    return IMetaDataTables_AddRef(&impl->IMetaDataTables_iface);
}

static ULONG WINAPI asm_Release(IMetaDataAssemblyImport *iface)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    return IMetaDataTables_Release(&impl->IMetaDataTables_iface);
}

static HRESULT populate_assembly_metadata(ASSEMBLYMETADATA *metadata, ULONG major, ULONG minor,
                                          ULONG build, ULONG rev, const char *localeA)
{
    HRESULT hr = S_OK;

    if (!metadata) return S_OK;

    metadata->usMajorVersion = (USHORT)major;
    metadata->usMinorVersion = (USHORT)minor;
    metadata->usBuildNumber = (USHORT)build;
    metadata->usRevisionNumber = (USHORT)rev;

    if (localeA && localeA[0])
    {
        ULONG needed = 0;
        if (metadata->szLocale && metadata->cbLocale)
        {
            hr = copy_string_to_wbuf(localeA, metadata->szLocale, metadata->cbLocale, &needed);
            metadata->cbLocale = needed;
        }
        else
            metadata->cbLocale = MultiByteToWideChar(CP_UTF8, 0, localeA, -1, NULL, 0);
    }
    else
        metadata->cbLocale = 0;

    metadata->ulProcessor = 0;
    metadata->ulOS = 0;
    return hr;
}

static HRESULT WINAPI asm_GetAssemblyProps(IMetaDataAssemblyImport *iface, mdAssembly assembly,
                                           const BYTE **pub_key, ULONG *key_len, ULONG *hash_alg,
                                           WCHAR *name, ULONG name_len, ULONG *name_count,
                                           ASSEMBLYMETADATA *metadata, ULONG *ret_flags)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG alg = 0, major = 0, minor = 0, build = 0, rev = 0, flags = 0, pk_len = 0;
    const BYTE *pk_blob = NULL;
    const char *nameA = NULL, *localeA = NULL;
    HRESULT hr, str_hr, meta_hr;

    TRACE("(%p, %s, %p, %p, %p, %p, %lu, %p, %p, %p)\n", iface, debugstr_mdToken(assembly), pub_key, key_len,
          hash_alg, name, name_len, name_count, metadata, ret_flags);

    if (TypeFromToken(assembly) != mdtAssembly || IsNilToken(assembly))
        return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_ASSEMBLY, RidFromToken(assembly),
                           0, VAL_RAW, &alg,
                           1, VAL_RAW, &major,
                           2, VAL_RAW, &minor,
                           3, VAL_RAW, &build,
                           4, VAL_RAW, &rev,
                           5, VAL_RAW, &flags,
                           6, VAL_BLOB, &pk_len, &pk_blob,
                           7, VAL_STRING, &nameA,
                           8, VAL_STRING, &localeA,
                           -1);
    if (FAILED(hr)) return hr;

    if (pub_key) *pub_key = pk_blob;
    if (key_len) *key_len = pk_len;
    if (hash_alg) *hash_alg = alg;
    if (ret_flags) *ret_flags = flags;

    meta_hr = populate_assembly_metadata(metadata, major, minor, build, rev, localeA);
    if (FAILED(meta_hr)) return meta_hr;

    str_hr = copy_string_to_wbuf(nameA, name, name_len, name_count);
    if (FAILED(str_hr)) return str_hr;

    return (str_hr == CLDB_S_TRUNCATION || meta_hr == CLDB_S_TRUNCATION) ? CLDB_S_TRUNCATION : S_OK;
}

static HRESULT WINAPI asm_GetAssemblyRefProps(IMetaDataAssemblyImport *iface, mdAssemblyRef assembly,
                                              const BYTE **key_or_token, ULONG *key_or_token_len,
                                              WCHAR *name, ULONG name_len, ULONG *name_count,
                                              ASSEMBLYMETADATA *metadata, const BYTE **hash_blob,
                                              ULONG *hash_len, ULONG *ret_flags)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG major = 0, minor = 0, build = 0, rev = 0, flags = 0, pkt_len = 0, hv_len = 0;
    const BYTE *pkt_blob = NULL, *hv_blob = NULL;
    const char *nameA = NULL, *localeA = NULL;
    HRESULT hr, str_hr, meta_hr;

    TRACE("(%p, %s, %p, %p, %p, %lu, %p, %p, %p, %p, %p)\n", iface, debugstr_mdToken(assembly), key_or_token,
          key_or_token_len, name, name_len, name_count, metadata, hash_blob, hash_len, ret_flags);

    if (TypeFromToken(assembly) != mdtAssemblyRef || IsNilToken(assembly))
        return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_ASSEMBLYREF, RidFromToken(assembly),
                           0, VAL_RAW, &major,
                           1, VAL_RAW, &minor,
                           2, VAL_RAW, &build,
                           3, VAL_RAW, &rev,
                           4, VAL_RAW, &flags,
                           5, VAL_BLOB, &pkt_len, &pkt_blob,
                           6, VAL_STRING, &nameA,
                           7, VAL_STRING, &localeA,
                           8, VAL_BLOB, &hv_len, &hv_blob,
                           -1);
    if (FAILED(hr)) return hr;

    if (key_or_token) *key_or_token = pkt_blob;
    if (key_or_token_len) *key_or_token_len = pkt_len;
    if (hash_blob) *hash_blob = hv_blob;
    if (hash_len) *hash_len = hv_len;
    if (ret_flags) *ret_flags = flags;

    meta_hr = populate_assembly_metadata(metadata, major, minor, build, rev, localeA);
    if (FAILED(meta_hr)) return meta_hr;

    str_hr = copy_string_to_wbuf(nameA, name, name_len, name_count);
    if (FAILED(str_hr)) return str_hr;

    return (str_hr == CLDB_S_TRUNCATION || meta_hr == CLDB_S_TRUNCATION) ? CLDB_S_TRUNCATION : S_OK;
}

static HRESULT WINAPI asm_GetFileProps(IMetaDataAssemblyImport *iface, mdFile file, WCHAR *name, ULONG name_len,
                                       ULONG *name_count, const BYTE **hash, ULONG *hash_len, ULONG *ret_flags)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG flags = 0, hv_len = 0;
    const BYTE *hv_blob = NULL;
    const char *nameA = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %lu, %p, %p, %p, %p)\n", iface, debugstr_mdToken(file), name, name_len,
          name_count, hash, hash_len, ret_flags);

    if (TypeFromToken(file) != mdtFile || IsNilToken(file)) return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_FILE, RidFromToken(file),
                           0, VAL_RAW, &flags,
                           1, VAL_STRING, &nameA,
                           2, VAL_BLOB, &hv_len, &hv_blob,
                           -1);
    if (FAILED(hr)) return hr;

    if (hash) *hash = hv_blob;
    if (hash_len) *hash_len = hv_len;
    if (ret_flags) *ret_flags = flags;
    return copy_string_to_wbuf(nameA, name, name_len, name_count);
}

static HRESULT WINAPI asm_GetExportedTypeProps(IMetaDataAssemblyImport *iface, mdExportedType type, WCHAR *name,
                                               ULONG name_len, ULONG *name_count, mdToken *impl_tok,
                                               mdTypeDef *type_def, ULONG *ret_flags)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG flags = 0, td_id = 0, needed = 0, impl_ref = mdTokenNil;
    const char *type_name = NULL, *type_ns = NULL;
    struct clr_type_path path;
    HRESULT hr;

    TRACE("(%p, %s, %p, %lu, %p, %p, %p, %p)\n", iface, debugstr_mdToken(type), name, name_len,
          name_count, impl_tok, type_def, ret_flags);

    if (TypeFromToken(type) != mdtExportedType || IsNilToken(type)) return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_EXPORTEDTYPE, RidFromToken(type),
                           0, VAL_RAW, &flags,
                           1, VAL_RAW, &td_id,
                           2, VAL_STRING, &type_name,
                           3, VAL_STRING, &type_ns,
                           4, VAL_RAW, &impl_ref,
                           -1);
    if (FAILED(hr)) return hr;

    path.namespace = type_ns ? type_ns : "";
    path.ns_len = strlen(path.namespace);
    path.type_name = type_name ? type_name : "";
    if (!clr_type_path_join(&path, name, name_len, &needed)) return E_OUTOFMEMORY;

    if (name_count) *name_count = needed;
    if (impl_tok) *impl_tok = impl_ref;
    if (type_def) *type_def = td_id;
    if (ret_flags) *ret_flags = flags;
    return (name && needed > name_len) ? CLDB_S_TRUNCATION : S_OK;
}

static HRESULT WINAPI asm_GetManifestResourceProps(IMetaDataAssemblyImport *iface, mdManifestResource rsrc,
                                                   WCHAR *name, ULONG name_len, ULONG *name_count,
                                                   mdToken *impl_tok, ULONG *ret_offset, ULONG *ret_flags)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG offset = 0, flags = 0, impl_ref = mdTokenNil;
    const char *nameA = NULL;
    HRESULT hr;

    TRACE("(%p, %s, %p, %lu, %p, %p, %p, %p)\n", iface, debugstr_mdToken(rsrc), name, name_len,
          name_count, impl_tok, ret_offset, ret_flags);

    if (TypeFromToken(rsrc) != mdtManifestResource || IsNilToken(rsrc)) return E_INVALIDARG;

    hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_MANIFESTRESOURCE, RidFromToken(rsrc),
                           0, VAL_RAW, &offset,
                           1, VAL_RAW, &flags,
                           2, VAL_STRING, &nameA,
                           3, VAL_RAW, &impl_ref,
                           -1);
    if (FAILED(hr)) return hr;

    if (impl_tok) *impl_tok = impl_ref;
    if (ret_offset) *ret_offset = offset;
    if (ret_flags) *ret_flags = flags;
    return copy_string_to_wbuf(nameA, name, name_len, name_count);
}

static HRESULT WINAPI asm_EnumAssemblyRefs(IMetaDataAssemblyImport *iface, HCORENUM *henum,
                                           mdAssemblyRef *refs, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, refs, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_ASSEMBLYREF, mdtAssemblyRef, henum, refs, len, count);
}

static HRESULT WINAPI asm_EnumFiles(IMetaDataAssemblyImport *iface, HCORENUM *henum,
                                    mdFile *files, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, files, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_FILE, mdtFile, henum, files, len, count);
}

static HRESULT WINAPI asm_EnumExportedTypes(IMetaDataAssemblyImport *iface, HCORENUM *henum,
                                            mdExportedType *types, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, types, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_EXPORTEDTYPE, mdtExportedType, henum, types, len, count);
}

static HRESULT WINAPI asm_EnumManifestResources(IMetaDataAssemblyImport *iface, HCORENUM *henum,
                                                mdManifestResource *rsrcs, ULONG len, ULONG *count)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    TRACE("(%p, %p, %p, %lu, %p)\n", iface, henum, rsrcs, len, count);
    return enum_table_range(&impl->IMetaDataTables_iface, TABLE_MANIFESTRESOURCE, mdtManifestResource, henum, rsrcs, len, count);
}

static HRESULT WINAPI asm_GetAssemblyFromScope(IMetaDataAssemblyImport *iface, mdAssembly *assembly)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG rows = 0;
    HRESULT hr;

    TRACE("(%p, %p)\n", iface, assembly);

    if (!assembly) return E_INVALIDARG;
    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_ASSEMBLY, &rows)))) return hr;
    if (!rows) return CLDB_E_RECORD_NOTFOUND;

    *assembly = TokenFromRid(1, mdtAssembly);
    return S_OK;
}

static HRESULT WINAPI asm_FindExportedTypeByName(IMetaDataAssemblyImport *iface, const WCHAR *name,
                                                 mdToken enclosing_class, mdExportedType *type)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    struct clr_type_path target;
    ULONG rows = 0, row;
    char *nameA;
    size_t len;
    HRESULT hr;

    TRACE("(%p, %s, %s, %p)\n", iface, debugstr_w(name), debugstr_mdToken(enclosing_class), type);

    if (!name || !type) return E_INVALIDARG;
    *type = mdExportedTypeNil;

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_EXPORTEDTYPE, &rows)))) return hr;
    if (!rows) return CLDB_E_RECORD_NOTFOUND;

    len = WideCharToMultiByte(CP_UTF8, 0, name, -1, NULL, 0, NULL, NULL);
    if (!(nameA = malloc(len))) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, 0, name, -1, nameA, len, NULL, NULL);
    target = type_split_name(nameA);

    for (row = 1; row <= rows; row++)
    {
        const char *type_name = NULL, *type_ns = NULL;
        ULONG impl_ref = mdTokenNil;
        struct clr_type_path cur;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_EXPORTEDTYPE, row,
                               2, VAL_STRING, &type_name,
                               3, VAL_STRING, &type_ns,
                               4, VAL_RAW, &impl_ref,
                               -1);
        if (FAILED(hr)) break;
        if (!IsNilToken(enclosing_class) && impl_ref != enclosing_class) continue;
        cur.namespace = type_ns ? type_ns : "";
        cur.ns_len = strlen(cur.namespace);
        cur.type_name = type_name ? type_name : "";
        if (clr_type_path_equals(&target, &cur))
        {
            *type = TokenFromRid(row, mdtExportedType);
            free(nameA);
            return S_OK;
        }
    }

    free(nameA);
    return FAILED(hr) ? hr : CLDB_E_RECORD_NOTFOUND;
}

static HRESULT WINAPI asm_FindManifestResourceByName(IMetaDataAssemblyImport *iface, const WCHAR *name,
                                                     mdManifestResource *rsrc)
{
    struct metadata_tables *impl = impl_from_IMetaDataAssemblyImport(iface);
    ULONG rows = 0, row;
    char *nameA;
    size_t len;
    HRESULT hr;

    TRACE("(%p, %s, %p)\n", iface, debugstr_w(name), rsrc);

    if (!name || !rsrc) return E_INVALIDARG;
    *rsrc = mdManifestResourceNil;

    if (FAILED((hr = table_get_num_rows(&impl->IMetaDataTables_iface, TABLE_MANIFESTRESOURCE, &rows)))) return hr;
    if (!rows) return CLDB_E_RECORD_NOTFOUND;

    len = WideCharToMultiByte(CP_UTF8, 0, name, -1, NULL, 0, NULL, NULL);
    if (!(nameA = malloc(len))) return E_OUTOFMEMORY;
    WideCharToMultiByte(CP_UTF8, 0, name, -1, nameA, len, NULL, NULL);

    for (row = 1; row <= rows; row++)
    {
        const char *cur_name = NULL;

        hr = table_get_columns(&impl->IMetaDataTables_iface, TABLE_MANIFESTRESOURCE, row,
                               2, VAL_STRING, &cur_name, -1);
        if (FAILED(hr)) break;
        if (cur_name && !strcmp(cur_name, nameA))
        {
            *rsrc = TokenFromRid(row, mdtManifestResource);
            free(nameA);
            return S_OK;
        }
    }

    free(nameA);
    return FAILED(hr) ? hr : CLDB_E_RECORD_NOTFOUND;
}

static HRESULT WINAPI asm_CloseEnum(IMetaDataAssemblyImport *iface, HCORENUM henum)
{
    TRACE("(%p, %p)\n", iface, henum);
    free(henum);
    return S_OK;
}

static HRESULT WINAPI asm_FindAssembliesByName(IMetaDataAssemblyImport *iface, const WCHAR *root, const WCHAR *subdirs,
                                               const WCHAR *name, IUnknown **assemblies, ULONG len, ULONG *count)
{
    FIXME("(%p, %s, %s, %s, %p, %lu, %p): stub!\n", iface, debugstr_w(root), debugstr_w(subdirs),
          debugstr_w(name), assemblies, len, count);
    return E_NOTIMPL;
}

static const IMetaDataAssemblyImportVtbl asm_import_vtbl = {
    asm_QueryInterface,
    asm_AddRef,
    asm_Release,
    asm_GetAssemblyProps,
    asm_GetAssemblyRefProps,
    asm_GetFileProps,
    asm_GetExportedTypeProps,
    asm_GetManifestResourceProps,
    asm_EnumAssemblyRefs,
    asm_EnumFiles,
    asm_EnumExportedTypes,
    asm_EnumManifestResources,
    asm_GetAssemblyFromScope,
    asm_FindExportedTypeByName,
    asm_FindManifestResourceByName,
    asm_CloseEnum,
    asm_FindAssembliesByName
};

HRESULT IMetaDataTables_create_from_file(const WCHAR *path, IMetaDataTables **iface)
{
    struct metadata_tables *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    if (FAILED(hr = assembly_open_from_file(path, &impl->assembly)))
    {
        free( impl );
        return hr;
    }

    impl->IMetaDataTables_iface.lpVtbl = &tables_vtbl;
    impl->IMetaDataImport2_iface.lpVtbl = &import2_vtbl;
    impl->IMetaDataAssemblyImport_iface.lpVtbl = &asm_import_vtbl;
    impl->ref = 1;
    *iface = &impl->IMetaDataTables_iface;
    return S_OK;
}

HRESULT IMetaDataTables_create_from_data(const BYTE *data, ULONG data_size, IMetaDataTables **iface)
{
    struct metadata_tables *impl;
    HRESULT hr;

    if (!(impl = calloc(1, sizeof(*impl)))) return E_OUTOFMEMORY;
    if (FAILED((hr = assembly_open_from_data(data, data_size, &impl->assembly))))
    {
        free(impl);
        return hr;
    }

    impl->IMetaDataTables_iface.lpVtbl = &tables_vtbl;
    impl->IMetaDataImport2_iface.lpVtbl = &import2_vtbl;
    impl->IMetaDataAssemblyImport_iface.lpVtbl = &asm_import_vtbl;
    impl->ref = 1;
    *iface = &impl->IMetaDataTables_iface;
    return S_OK;
}
