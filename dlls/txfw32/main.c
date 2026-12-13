/*
 * Transactional NTFS (TxF) Win32 API (txfw32.dll)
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

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(txfw32);

#define TXFS_MINIVERSION_DEFAULT_VIEW 0xFFFE

static DWORD tls_miniversion_index = TLS_OUT_OF_INDEXES;

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        tls_miniversion_index = TlsAlloc();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved && tls_miniversion_index != TLS_OUT_OF_INDEXES)
        {
            TlsFree(tls_miniversion_index);
            tls_miniversion_index = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}

/***********************************************************************
 *      TxfSetThreadMiniVersionForCreate (txfw32.@)
 */
void WINAPI TxfSetThreadMiniVersionForCreate(USHORT miniversion)
{
    TRACE("(%#x)\n", miniversion);

    if (tls_miniversion_index != TLS_OUT_OF_INDEXES)
        TlsSetValue(tls_miniversion_index, (void *)(ULONG_PTR)(miniversion ? miniversion : TXFS_MINIVERSION_DEFAULT_VIEW));
}

/***********************************************************************
 *      TxfGetThreadMiniVersionForCreate (txfw32.@)
 */
void WINAPI TxfGetThreadMiniVersionForCreate(USHORT *miniversion)
{
    ULONG_PTR val = 0;

    TRACE("(%p)\n", miniversion);

    if (!miniversion)
        return;

    if (tls_miniversion_index != TLS_OUT_OF_INDEXES)
        val = (ULONG_PTR)TlsGetValue(tls_miniversion_index);

    *miniversion = val ? (USHORT)val : TXFS_MINIVERSION_DEFAULT_VIEW;
}

/***********************************************************************
 *      TxfLogCreateFileReadContext (txfw32.@)
 */
BOOL WINAPI TxfLogCreateFileReadContext(LPCWSTR log_path, ULONGLONG begin_lsn,
                                        ULONGLONG end_lsn, void *txf_file_id,
                                        void **log_context)
{
    FIXME("(%s, %#I64x, %#I64x, %p, %p) stub\n", debugstr_w(log_path),
          begin_lsn, end_lsn, txf_file_id, log_context);

    if (!log_path || !txf_file_id || !log_context)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *log_context = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *      TxfLogCreateRangeReadContext (txfw32.@)
 */
BOOL WINAPI TxfLogCreateRangeReadContext(LPCWSTR log_path, ULONGLONG begin_lsn,
                                         ULONGLONG end_lsn, LARGE_INTEGER *begin_offset,
                                         LARGE_INTEGER *end_offset, ULONG log_mode,
                                         void **log_context)
{
    FIXME("(%s, %#I64x, %#I64x, %p, %p, %#lx, %p) stub\n", debugstr_w(log_path),
          begin_lsn, end_lsn, begin_offset, end_offset, log_mode, log_context);

    if (!log_path || !log_context)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *log_context = NULL;
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *      TxfLogDestroyReadContext (txfw32.@)
 */
BOOL WINAPI TxfLogDestroyReadContext(void *log_context)
{
    FIXME("(%p) stub\n", log_context);

    if (!log_context)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *      TxfLogReadRecords (txfw32.@)
 */
BOOL WINAPI TxfLogReadRecords(void *log_context, ULONG buf_len, void *buf,
                              ULONG *bytes_used, ULONG *record_count)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", log_context, buf_len, buf, bytes_used, record_count);

    if (!log_context || !buf)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (bytes_used) *bytes_used = 0;
    if (record_count) *record_count = 0;
    SetLastError(ERROR_HANDLE_EOF);
    return FALSE;
}

/***********************************************************************
 *      TxfLogRecordGetFileName (txfw32.@)
 */
BOOL WINAPI TxfLogRecordGetFileName(void *record_buf, ULONG record_len, WCHAR *name_buf,
                                    ULONG *name_len, LARGE_INTEGER *file_id)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", record_buf, record_len, name_buf, name_len, file_id);

    if (!record_buf || !name_len)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *      TxfLogRecordGetGenericType (txfw32.@)
 */
BOOL WINAPI TxfLogRecordGetGenericType(void *record_buf, ULONG record_len,
                                       ULONG *generic_type, void **generic_data)
{
    FIXME("(%p, %lu, %p, %p) stub\n", record_buf, record_len, generic_type, generic_data);

    if (!record_buf || !generic_type)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}

/***********************************************************************
 *      TxfReadMetadataInfo (txfw32.@)
 */
BOOL WINAPI TxfReadMetadataInfo(HANDLE file_handle, void *txf_file_id, ULONGLONG *last_lsn,
                                ULONG *tx_state, GUID *locking_tx)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", file_handle, txf_file_id, last_lsn, tx_state, locking_tx);

    if (!file_handle || file_handle == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_NOT_SUPPORTED);
    return FALSE;
}
