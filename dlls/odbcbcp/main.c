/*
 * ODBC Bulk Copy Program (BCP) Library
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
#include "windef.h"
#include "winbase.h"
#include "sql.h"
#include "sqlext.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(odbcbcp);

#define BCP_FAIL 0

BOOL WINAPI LibMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}

LONG WINAPI bcp_batch(HDBC hdbc)
{
    FIXME("(%p): stub\n", hdbc);
    return -1;
}

INT WINAPI bcp_bind(HDBC hdbc, const BYTE * data, INT prefix_len, LONG data_len,
                    const BYTE * term, INT term_len, INT data_type, INT table_col)
{
    FIXME("(%p, %p, %d, %ld, %p, %d, %d, %d): stub\n",
          hdbc, data, prefix_len, data_len, term, term_len, data_type, table_col);
    return BCP_FAIL;
}

INT WINAPI bcp_colfmt(HDBC hdbc, INT host_col, BYTE host_type, INT host_prefix_len,
                      LONG host_col_len, const BYTE * host_term, INT host_term_len, INT server_col)
{
    FIXME("(%p, %d, %u, %d, %ld, %p, %d, %d): stub\n",
          hdbc, host_col, host_type, host_prefix_len, host_col_len, host_term, host_term_len, server_col);
    return BCP_FAIL;
}

INT WINAPI bcp_collen(HDBC hdbc, LONG var_len, INT table_col)
{
    FIXME("(%p, %ld, %d): stub\n", hdbc, var_len, table_col);
    return BCP_FAIL;
}

INT WINAPI bcp_colptr(HDBC hdbc, const BYTE * data, INT table_col)
{
    FIXME("(%p, %p, %d): stub\n", hdbc, data, table_col);
    return BCP_FAIL;
}

INT WINAPI bcp_columns(HDBC hdbc, INT col_count)
{
    FIXME("(%p, %d): stub\n", hdbc, col_count);
    return BCP_FAIL;
}

INT WINAPI bcp_control(HDBC hdbc, INT field, void *value)
{
    FIXME("(%p, %d, %p): stub\n", hdbc, field, value);
    return BCP_FAIL;
}

LONG WINAPI bcp_done(HDBC hdbc)
{
    FIXME("(%p): stub\n", hdbc);
    return -1;
}

INT WINAPI bcp_exec(HDBC hdbc, LONG *rows_copied)
{
    FIXME("(%p, %p): stub\n", hdbc, rows_copied);
    if (rows_copied) *rows_copied = 0;
    return BCP_FAIL;
}

INT WINAPI bcp_getcolfmt(HDBC hdbc, INT field, INT property, void *value, INT value_len, INT *out_len)
{
    FIXME("(%p, %d, %d, %p, %d, %p): stub\n", hdbc, field, property, value, value_len, out_len);
    if (out_len) *out_len = 0;
    return BCP_FAIL;
}

INT WINAPI bcp_initA(HDBC hdbc, LPCSTR table, LPCSTR data_file, LPCSTR error_file, INT direction)
{
    FIXME("(%p, %s, %s, %s, %d): stub\n",
          hdbc, debugstr_a(table), debugstr_a(data_file), debugstr_a(error_file), direction);
    return BCP_FAIL;
}

INT WINAPI bcp_initW(HDBC hdbc, LPCWSTR table, LPCWSTR data_file, LPCWSTR error_file, INT direction)
{
    FIXME("(%p, %s, %s, %s, %d): stub\n",
          hdbc, debugstr_w(table), debugstr_w(data_file), debugstr_w(error_file), direction);
    return BCP_FAIL;
}

INT WINAPI bcp_moretext(HDBC hdbc, LONG size, const BYTE * data)
{
    FIXME("(%p, %ld, %p): stub\n", hdbc, size, data);
    return BCP_FAIL;
}

INT WINAPI bcp_readfmtA(HDBC hdbc, LPCSTR format_file)
{
    FIXME("(%p, %s): stub\n", hdbc, debugstr_a(format_file));
    return BCP_FAIL;
}

INT WINAPI bcp_readfmtW(HDBC hdbc, LPCWSTR format_file)
{
    FIXME("(%p, %s): stub\n", hdbc, debugstr_w(format_file));
    return BCP_FAIL;
}

INT WINAPI bcp_sendrow(HDBC hdbc)
{
    FIXME("(%p): stub\n", hdbc);
    return BCP_FAIL;
}

INT WINAPI bcp_setcolfmt(HDBC hdbc, INT field, INT property, void *value, INT value_len)
{
    FIXME("(%p, %d, %d, %p, %d): stub\n", hdbc, field, property, value, value_len);
    return BCP_FAIL;
}

INT WINAPI bcp_writefmtA(HDBC hdbc, LPCSTR format_file)
{
    FIXME("(%p, %s): stub\n", hdbc, debugstr_a(format_file));
    return BCP_FAIL;
}

INT WINAPI bcp_writefmtW(HDBC hdbc, LPCWSTR format_file)
{
    FIXME("(%p, %s): stub\n", hdbc, debugstr_w(format_file));
    return BCP_FAIL;
}

LPCSTR WINAPI dbprtypeA(INT token)
{
    TRACE("(%d)\n", token);
    switch (token)
    {
    case 47: return "char";
    case 39: return "varchar";
    case 45: return "binary";
    case 37: return "varbinary";
    case 35: return "text";
    case 34: return "image";
    case 48: return "tinyint";
    case 52: return "smallint";
    case 56: return "int";
    case 62: return "float";
    case 59: return "real";
    case 61: return "datetime";
    case 58: return "smalldatetime";
    case 60: return "money";
    case 122: return "smallmoney";
    case 50: return "bit";
    case 106: return "decimal";
    case 108: return "numeric";
    default: return "";
    }
}

LPCWSTR WINAPI dbprtypeW(INT token)
{
    TRACE("(%d)\n", token);
    switch (token)
    {
    case 47: return L"char";
    case 39: return L"varchar";
    case 45: return L"binary";
    case 37: return L"varbinary";
    case 35: return L"text";
    case 34: return L"image";
    case 48: return L"tinyint";
    case 52: return L"smallint";
    case 56: return L"int";
    case 62: return L"float";
    case 59: return L"real";
    case 61: return L"datetime";
    case 58: return L"smalldatetime";
    case 60: return L"money";
    case 122: return L"smallmoney";
    case 50: return L"bit";
    case 106: return L"decimal";
    case 108: return L"numeric";
    default: return L"";
    }
}

SQLRETURN WINAPI SQLInitEnumServers(HANDLE *handle, void *arg2)
{
    FIXME("(%p, %p): stub\n", handle, arg2);
    if (!handle) return SQL_ERROR;
    *handle = NULL;
    return SQL_ERROR;
}

SQLRETURN WINAPI SQLGetNextEnumeration(HANDLE handle, BYTE *buf, INT *len)
{
    FIXME("(%p, %p, %p): stub\n", handle, buf, len);
    if (len) *len = 0;
    return SQL_NO_DATA;
}

SQLRETURN WINAPI SQLCloseEnumServers(HANDLE handle)
{
    FIXME("(%p): stub\n", handle);
    return SQL_SUCCESS;
}

SQLRETURN WINAPI SQLLinkedServers(SQLHSTMT hstmt)
{
    FIXME("(%p): stub\n", hstmt);
    return hstmt ? SQL_ERROR : SQL_INVALID_HANDLE;
}

SQLRETURN WINAPI SQLLinkedCatalogsA(SQLHSTMT hstmt, LPCSTR server_name, SWORD server_len)
{
    FIXME("(%p, %s, %d): stub\n", hstmt, debugstr_a(server_name), server_len);
    return hstmt ? SQL_ERROR : SQL_INVALID_HANDLE;
}

SQLRETURN WINAPI SQLLinkedCatalogsW(SQLHSTMT hstmt, LPCWSTR server_name, SWORD server_len)
{
    FIXME("(%p, %s, %d): stub\n", hstmt, debugstr_w(server_name), server_len);
    return hstmt ? SQL_ERROR : SQL_INVALID_HANDLE;
}
