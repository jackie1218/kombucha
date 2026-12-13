/*
 * Windows Error Reporting Store & Internal APIs (wer.dll)
 *
 * Copyright 2026 Kombucha Contributors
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
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "werapi.h"
#include "wer_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wer);

#define WER_STORE_MAGIC  0x57455253u
#define WER_STRING_MAGIC 0x57455254u

struct wer_store
{
    DWORD magic;
    REPORT_STORE_TYPES type;
    DWORD enum_index;
    WCHAR path[MAX_PATH];
};

struct wer_string
{
    DWORD magic;
    WCHAR *data;
};

static struct wer_store *validate_store( HREPORTSTORE hstore )
{
    struct wer_store *s = (struct wer_store *)hstore;
    if (!s || s->magic != WER_STORE_MAGIC)
        return NULL;
    return s;
}

/* =========================================================================
 * Public WerStore* & String APIs
 * ========================================================================= */

void WINAPI WerpFreeString( PCWSTR str )
{
    TRACE( "(%p)\n", str );
    if (str)
        HeapFree( GetProcessHeap(), 0, (void *)str );
}

void WINAPI WerFreeString( PCWSTR str )
{
    WerpFreeString( str );
}

HRESULT WINAPI WerStoreOpen( REPORT_STORE_TYPES store_type, PHREPORTSTORE store )
{
    struct wer_store *s;
    WCHAR tmp[MAX_PATH];

    TRACE( "(%u, %p)\n", store_type, store );
    if (!store) return E_POINTER;
    *store = NULL;
    if (store_type >= E_STORE_INVALID)
        return E_INVALIDARG;

    s = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;

    s->magic = WER_STORE_MAGIC;
    s->type = store_type;
    s->enum_index = 0;
    if (GetTempPathW( ARRAY_SIZE(tmp), tmp ))
        lstrcpynW( s->path, tmp, ARRAY_SIZE(s->path) );

    *store = (HREPORTSTORE)s;
    return S_OK;
}

void WINAPI WerStoreClose( HREPORTSTORE store )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p)\n", store );
    if (!s) return;
    s->magic = 0;
    HeapFree( GetProcessHeap(), 0, s );
}

HRESULT WINAPI WerStoreGetFirstReportKey( HREPORTSTORE store, PCWSTR *report_key )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %p)\n", store, report_key );
    if (!s || !report_key) return E_INVALIDARG;
    *report_key = NULL;
    s->enum_index = 0;
    return __HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
}

HRESULT WINAPI WerStoreGetNextReportKey( HREPORTSTORE store, PCWSTR *report_key )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %p)\n", store, report_key );
    if (!s || !report_key) return E_INVALIDARG;
    *report_key = NULL;
    return __HRESULT_FROM_WIN32(ERROR_NO_MORE_FILES);
}

HRESULT WINAPI WerStoreGetReportCount( HREPORTSTORE store, DWORD *count )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %p)\n", store, count );
    if (!s || !count) return E_INVALIDARG;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI WerStoreGetSizeOnDisk( HREPORTSTORE store, ULONGLONG *size )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %p)\n", store, size );
    if (!s || !size) return E_INVALIDARG;
    *size = 0;
    return S_OK;
}

HRESULT WINAPI WerStorePurge( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WerStoreQueryReportMetadataV1( HREPORTSTORE store, PCWSTR key, PWER_REPORT_METADATA_V1 meta )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %s, %p)\n", store, debugstr_w(key), meta );
    if (!s || !key || !key[0] || !meta) return E_INVALIDARG;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI WerStoreQueryReportMetadataV2( HREPORTSTORE store, PCWSTR key, PWER_REPORT_METADATA_V2 meta )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %s, %p)\n", store, debugstr_w(key), meta );
    if (!s || !key || !key[0] || !meta) return E_INVALIDARG;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI WerStoreQueryReportMetadataV3( HREPORTSTORE store, PCWSTR key, PWER_REPORT_METADATA_V3 meta )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %s, %p)\n", store, debugstr_w(key), meta );
    if (!s || !key || !key[0] || !meta) return E_INVALIDARG;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI WerStoreUploadReport( HREPORTSTORE store, PCWSTR key, DWORD flags, PWER_SUBMIT_RESULT result )
{
    struct wer_store *s = validate_store( store );

    TRACE( "(%p, %s, %#lx, %p)\n", store, debugstr_w(key), flags, result );
    if (!s || !key || !key[0]) return E_INVALIDARG;
    if (result) *result = WerDisabled;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

/* =========================================================================
 * Sysprep / Setup APIs
 * ========================================================================= */

HRESULT WINAPI WerSysprepCleanup( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WerSysprepGeneralize( void )
{
    TRACE( "()\n" );
    return S_OK;
}

HRESULT WINAPI WerUnattendedSetup( void )
{
    TRACE( "()\n" );
    return S_OK;
}

/* =========================================================================
 * Internal Werp* Report & Store APIs
 * ========================================================================= */

HRESULT WINAPI WerpOpenMachineArchive( PHREPORTSTORE store )
{
    return WerStoreOpen( E_STORE_MACHINE_ARCHIVE, store );
}

HRESULT WINAPI WerpOpenMachineQueue( PHREPORTSTORE store )
{
    return WerStoreOpen( E_STORE_MACHINE_QUEUE, store );
}

HRESULT WINAPI WerpCreateMachineStore( DWORD flags )
{
    TRACE( "(%#lx)\n", flags );
    return S_OK;
}

HRESULT WINAPI WerpCloseStore( HREPORTSTORE store )
{
    if (!validate_store( store )) return E_INVALIDARG;
    WerStoreClose( store );
    return S_OK;
}

HRESULT WINAPI WerpEnumerateStoreStart( HREPORTSTORE store )
{
    struct wer_store *s = validate_store( store );
    if (!s) return E_INVALIDARG;
    s->enum_index = 0;
    return S_OK;
}

HRESULT WINAPI WerpEnumerateStoreNext( HREPORTSTORE store, void **report_id )
{
    struct wer_store *s = validate_store( store );
    if (!s || !report_id) return E_INVALIDARG;
    *report_id = NULL;
    return S_FALSE;
}

HRESULT WINAPI WerpGetStoreType( HREPORTSTORE store, REPORT_STORE_TYPES *type )
{
    struct wer_store *s = validate_store( store );
    if (!s || !type) return E_INVALIDARG;
    *type = s->type;
    return S_OK;
}

HRESULT WINAPI WerpGetStoreLocation( HREPORTSTORE store, PWSTR buf, DWORD *cch )
{
    struct wer_store *s = validate_store( store );
    DWORD needed;

    if (!s || !cch) return E_INVALIDARG;
    needed = lstrlenW( s->path ) + 1;
    if (!buf || *cch < needed)
    {
        *cch = needed;
        return __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    memcpy( buf, s->path, needed * sizeof(WCHAR) );
    *cch = needed;
    return S_OK;
}

HRESULT WINAPI WerpGetStorePath( REPORT_STORE_TYPES type, PWSTR buf, DWORD *cch )
{
    WCHAR tmp[MAX_PATH];
    DWORD needed;

    if (type >= E_STORE_INVALID || !cch) return E_INVALIDARG;
    if (!GetTempPathW( ARRAY_SIZE(tmp), tmp ))
        lstrcpyW( tmp, L"C:\\Windows\\Temp\\" );
    needed = lstrlenW( tmp ) + 1;
    if (!buf || *cch < needed)
    {
        *cch = needed;
        return __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    memcpy( buf, tmp, needed * sizeof(WCHAR) );
    *cch = needed;
    return S_OK;
}

HRESULT WINAPI WerpGetReportCount( HREPORTSTORE store, DWORD *count )
{
    return WerStoreGetReportCount( store, count );
}

HRESULT WINAPI WerpPruneStore( HREPORTSTORE store )
{
    if (!validate_store( store )) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpDeleteReport( HREPORTSTORE store, PCWSTR key )
{
    if (!validate_store( store ) || !key) return E_INVALIDARG;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI WerpLoadReport( HREPORTSTORE store, PCWSTR key, DWORD flags, HREPORT *report, void *reserved )
{
    TRACE( "(%p, %s, %#lx, %p, %p)\n", store, debugstr_w(key), flags, report, reserved );
    if (!validate_store( store ) || !key || !report) return E_INVALIDARG;
    *report = NULL;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

HRESULT WINAPI WerpLoadReportFromBuffer( const void *buf, DWORD size, DWORD flags, HREPORT *report )
{
    TRACE( "(%p, %lu, %#lx, %p)\n", buf, size, flags, report );
    if (!buf || !size || !report) return E_INVALIDARG;
    *report = NULL;
    return E_FAIL;
}

HRESULT WINAPI WerpValidateReportKey( PCWSTR key )
{
    if (!key || !key[0]) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpDestroyWerString( void *wer_str )
{
    struct wer_string *ws = (struct wer_string *)wer_str;
    if (!ws || ws->magic != WER_STRING_MAGIC) return E_INVALIDARG;
    ws->magic = 0;
    HeapFree( GetProcessHeap(), 0, ws->data );
    HeapFree( GetProcessHeap(), 0, ws );
    return S_OK;
}

PCWSTR WINAPI WerpGetWerStringData( void *wer_str )
{
    struct wer_string *ws = (struct wer_string *)wer_str;
    if (!ws || ws->magic != WER_STRING_MAGIC) return NULL;
    return ws->data;
}

HRESULT WINAPI WerpAddAppCompatData( HREPORT hreport, PCWSTR key, PCWSTR value )
{
    if (!hreport || !key || !value) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddFile( HREPORT hreport, PCWSTR path, WER_FILE_TYPE type, DWORD flags,
                            PCWSTR display_name, DWORD extra )
{
    return WerReportAddFile( hreport, path, type, flags );
}

HRESULT WINAPI WerpAddFileBuffer( HREPORT hreport, const void *buf, DWORD size, PCWSTR name,
                                  WER_FILE_TYPE type, DWORD flags, DWORD extra )
{
    if (!hreport || !buf || !name) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddFileCallback( HREPORT hreport, void *cb, void *ctx, PCWSTR name,
                                    WER_FILE_TYPE type, DWORD flags, DWORD extra )
{
    if (!hreport || !cb || !name) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddIfRegisteredForAppLocalDump( HREPORT hreport, HANDLE process, DWORD flags )
{
    if (!hreport) return E_INVALIDARG;
    return S_FALSE;
}

HRESULT WINAPI WerpAddMemoryBlock( HREPORT hreport, void *addr, DWORD size, DWORD flags, DWORD extra )
{
    if (!hreport || !addr || !size) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddRegisteredDataToReport( HREPORT hreport, HANDLE process )
{
    if (!hreport) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddRegisteredDumpsToReport( HREPORT hreport, HANDLE process )
{
    if (!hreport) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddRegisteredMetadataToReport( HREPORT hreport, HANDLE process )
{
    if (!hreport) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpAddTerminationReason( HREPORT hreport, DWORD reason, PCWSTR desc, DWORD flags )
{
    if (!hreport) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpArchiveReport( HREPORT hreport, DWORD flags, PWSTR path, DWORD *cch, void *reserved )
{
    if (!hreport) return E_INVALIDARG;
    if (cch) *cch = 0;
    return S_OK;
}

HRESULT WINAPI WerpCancelUpload( HREPORT hreport )
{
    if (!hreport) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpReportCancel( HREPORT hreport )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->cancelled = TRUE;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpExtractReportFiles( HREPORT hreport, PCWSTR dest_dir, DWORD flags )
{
    if (!hreport || !dest_dir) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpGetBucketId( HREPORT hreport, GUID *bucket_id )
{
    report_t *report;
    if (!bucket_id) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *bucket_id = report->bucket_id;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetLegacyBucketId( HREPORT hreport, ULONGLONG *bucket_id )
{
    report_t *report;
    if (!bucket_id) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *bucket_id = report->legacy_bucket_id;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetDynamicParameter( HREPORT hreport, PCWSTR name, PWSTR buf, DWORD *cch )
{
    if (!hreport || !name || !cch) return E_INVALIDARG;
    return __HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WerpSetDynamicParameter( HREPORT hreport, PCWSTR name, PCWSTR value, DWORD flags )
{
    if (!hreport || !name) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpGetEventType( HREPORT hreport, void **wer_str )
{
    report_t *report;
    struct wer_string *ws;

    if (!wer_str) return E_INVALIDARG;
    *wer_str = NULL;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report)
    {
        LeaveCriticalSection( &report_table_cs );
        return E_INVALIDARG;
    }
    ws = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ws) );
    if (ws)
    {
        ws->magic = WER_STRING_MAGIC;
        ws->data = wer_strdup( report->eventtype );
    }
    LeaveCriticalSection( &report_table_cs );
    if (!ws || !ws->data)
    {
        if (ws) HeapFree( GetProcessHeap(), 0, ws );
        return E_OUTOFMEMORY;
    }
    *wer_str = ws;
    return S_OK;
}

HRESULT WINAPI WerpGetExtendedDiagData( HREPORT hreport, void *buf, DWORD *size )
{
    if (!hreport || !size) return E_INVALIDARG;
    *size = 0;
    return S_OK;
}

HRESULT WINAPI WerpGetNumFiles( HREPORT hreport, DWORD *count )
{
    report_t *report;
    if (!count) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *count = report->file_count;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetFileByIndex( HREPORT hreport, DWORD index, PWSTR path, DWORD *path_cch,
                                   WER_FILE_TYPE *type, DWORD *flags, void *extra )
{
    report_t *report;
    HRESULT hr = S_OK;

    if (!path_cch) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report || index >= report->file_count)
    {
        hr = E_INVALIDARG;
    }
    else
    {
        DWORD needed = lstrlenW( report->files[index].path ) + 1;
        if (type) *type = report->files[index].type;
        if (flags) *flags = report->files[index].flags;
        if (!path || *path_cch < needed)
        {
            *path_cch = needed;
            hr = __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
        }
        else
        {
            memcpy( path, report->files[index].path, needed * sizeof(WCHAR) );
            *path_cch = needed;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    return hr;
}

HRESULT WINAPI WerpGetFilePathByIndex( HREPORT hreport, DWORD index, void **wer_str )
{
    report_t *report;
    struct wer_string *ws = NULL;
    HRESULT hr = S_OK;

    if (!wer_str) return E_INVALIDARG;
    *wer_str = NULL;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report || index >= report->file_count)
    {
        hr = E_INVALIDARG;
    }
    else
    {
        ws = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ws) );
        if (!ws || !(ws->data = wer_strdup( report->files[index].path )))
        {
            HeapFree( GetProcessHeap(), 0, ws );
            ws = NULL;
            hr = E_OUTOFMEMORY;
        }
        else
        {
            ws->magic = WER_STRING_MAGIC;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    *wer_str = ws;
    return hr;
}

HRESULT WINAPI WerpGetNumSigParams( HREPORT hreport, DWORD *count )
{
    report_t *report;
    DWORD n = 0, i;

    if (!count) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report)
    {
        for (i = 0; i < WER_MAX_PARAM_COUNT; i++)
            if (report->param_values[i]) n++;
        *count = n;
    }
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetSigParamByIndex( HREPORT hreport, DWORD index, void **name_str, void **val_str )
{
    report_t *report;
    HRESULT hr = S_OK;

    if (!name_str || !val_str || index >= WER_MAX_PARAM_COUNT) return E_INVALIDARG;
    *name_str = NULL;
    *val_str = NULL;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report || !report->param_values[index])
    {
        hr = __HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }
    else
    {
        struct wer_string *ns = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ns) );
        struct wer_string *vs = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*vs) );
        if (!ns || !vs)
        {
            HeapFree( GetProcessHeap(), 0, ns );
            HeapFree( GetProcessHeap(), 0, vs );
            hr = E_OUTOFMEMORY;
        }
        else
        {
            ns->magic = WER_STRING_MAGIC;
            ns->data = wer_strdup( report->param_names[index] ? report->param_names[index] : L"" );
            vs->magic = WER_STRING_MAGIC;
            vs->data = wer_strdup( report->param_values[index] );
            *name_str = ns;
            *val_str = vs;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    return hr;
}

HRESULT WINAPI WerpGetUIParamByIndex( HREPORT hreport, DWORD index, void **val_str )
{
    report_t *report;
    HRESULT hr = S_OK;

    if (!val_str || index >= WerUIMax) return E_INVALIDARG;
    *val_str = NULL;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report || !report->ui_options[index])
    {
        hr = __HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }
    else
    {
        struct wer_string *vs = HeapAlloc( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*vs) );
        if (!vs || !(vs->data = wer_strdup( report->ui_options[index] )))
        {
            HeapFree( GetProcessHeap(), 0, vs );
            hr = E_OUTOFMEMORY;
        }
        else
        {
            vs->magic = WER_STRING_MAGIC;
            *val_str = vs;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    return hr;
}

HRESULT WINAPI WerpGetReportConsent( HREPORT hreport, DWORD flags, WER_CONSENT *consent )
{
    report_t *report;
    if (!consent) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *consent = report->consent;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetReportFinalConsent( HREPORT hreport, WER_CONSENT *consent )
{
    report_t *report;
    if (!consent) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *consent = report->final_consent;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetReportFlags( HREPORT hreport, DWORD *flags )
{
    report_t *report;
    if (!flags) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *flags = report->flags;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportFlags( HREPORT hreport, DWORD flags )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->flags = flags;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetReportInformation( HREPORT hreport, PWER_REPORT_INFORMATION info )
{
    report_t *report;
    if (!info) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *info = report->info;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportInformation( HREPORT hreport, PWER_REPORT_INFORMATION info )
{
    report_t *report;
    if (!info) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->info = *info;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetReportTime( HREPORT hreport, FILETIME *time )
{
    report_t *report;
    if (!time) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *time = report->report_time;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportTime( HREPORT hreport, const FILETIME *time )
{
    report_t *report;
    if (!time) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->report_time = *time;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetUploadTime( HREPORT hreport, FILETIME *time )
{
    report_t *report;
    if (!time) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *time = report->upload_time;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetReportType( HREPORT hreport, WER_REPORT_TYPE *type )
{
    report_t *report;
    if (!type) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *type = report->reporttype;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpGetReportId( HREPORT hreport, PWSTR buf, DWORD *cch )
{
    if (!hreport || !cch) return E_INVALIDARG;
    if (!buf || *cch < 39)
    {
        *cch = 39;
        return __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    lstrcpyW( buf, L"{00000000-0000-0000-0000-000000000000}" );
    *cch = 39;
    return S_OK;
}

HRESULT WINAPI WerpGetResponseId( HREPORT hreport, PWSTR buf, DWORD *cch )
{
    if (!hreport || !cch) return E_INVALIDARG;
    *cch = 0;
    return __HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

HRESULT WINAPI WerpGetIntegratorReportId( HREPORT hreport, GUID *id )
{
    report_t *report;
    if (!id) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) *id = report->integrator_id;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetIntegratorReportId( HREPORT hreport, const GUID *id )
{
    report_t *report;
    if (!id) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->integrator_id = *id;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpCreateIntegratorReportId( GUID *id )
{
    if (!id) return E_INVALIDARG;
    memset( id, 0, sizeof(*id) );
    id->Data1 = GetTickCount();
    return S_OK;
}

HRESULT WINAPI WerpGetNumLoadedModules( HREPORT hreport, DWORD *count )
{
    if (!hreport || !count) return E_INVALIDARG;
    *count = 0;
    return S_OK;
}

HRESULT WINAPI WerpGetLoadedModuleByIndex( HREPORT hreport, DWORD index, void *info )
{
    if (!hreport || !info) return E_INVALIDARG;
    return __HRESULT_FROM_WIN32(ERROR_NO_MORE_ITEMS);
}

HRESULT WINAPI WerpGetPathOfWERTempDirectory( PWSTR buf, DWORD *cch )
{
    WCHAR tmp[MAX_PATH];
    DWORD needed;

    if (!cch) return E_INVALIDARG;
    if (!GetTempPathW( ARRAY_SIZE(tmp), tmp ))
        lstrcpyW( tmp, L"C:\\Windows\\Temp\\" );
    needed = lstrlenW( tmp ) + 1;
    if (!buf || *cch < needed)
    {
        *cch = needed;
        return __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    memcpy( buf, tmp, needed * sizeof(WCHAR) );
    *cch = needed;
    return S_OK;
}

HRESULT WINAPI WerpGetReportSettings( HREPORT hreport, void *settings )
{
    if (!hreport || !settings) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpGetTextFromReport( HREPORT hreport, PWSTR buf, DWORD *cch )
{
    if (!hreport || !cch) return E_INVALIDARG;
    if (!buf || *cch < 1)
    {
        *cch = 1;
        return __HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    }
    buf[0] = 0;
    *cch = 1;
    return S_OK;
}

HRESULT WINAPI WerpGetWow64Process( HANDLE process, BOOL *is_wow64, DWORD *arch )
{
    if (!is_wow64) return E_INVALIDARG;
    *is_wow64 = FALSE;
    if (arch) *arch = 0;
    return S_OK;
}

HRESULT WINAPI WerpHasOobeCompleted( BOOL *completed )
{
    if (!completed) return E_INVALIDARG;
    *completed = TRUE;
    return S_OK;
}

HRESULT WINAPI WerpHashApplicationParameters( PCWSTR app, PCWSTR ver, void *p3, void *p4, void *hash )
{
    if (!app || !hash) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpIsDisabled( BOOL *disabled, DWORD *reason )
{
    if (!disabled) return E_INVALIDARG;
    *disabled = TRUE;
    if (reason) *reason = 0;
    return S_OK;
}

BOOL WINAPI WerpIsOnBattery( void )
{
    SYSTEM_POWER_STATUS sps;
    if (GetSystemPowerStatus( &sps ))
        return sps.ACLineStatus != 1;
    return FALSE;
}

HRESULT WINAPI WerpIsTransportAvailable( DWORD transport, BOOL *available )
{
    if (!available) return E_INVALIDARG;
    *available = FALSE;
    return S_OK;
}

HRESULT WINAPI WerpPromptUser( HREPORT hreport, DWORD p2, DWORD p3, DWORD *result )
{
    if (!hreport) return E_INVALIDARG;
    if (result) *result = 0;
    return S_OK;
}

HRESULT WINAPI WerpReportSetMaxProcessHoldMilliseconds( HREPORT hreport, DWORD ms )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->max_hold_ms = ms;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT CDECL WerpReportSprintfParameter( HREPORT hreport, DWORD id, PCWSTR name, PCWSTR fmt, ... )
{
    WCHAR buf[260];
    va_list args;

    if (!hreport || !fmt) return E_INVALIDARG;
    va_start( args, fmt );
    _vsnwprintf( buf, ARRAY_SIZE(buf) - 1, fmt, args );
    va_end( args );
    buf[ARRAY_SIZE(buf) - 1] = 0;
    return WerReportSetParameter( hreport, id, name, buf );
}

HRESULT WINAPI WerpReserveMachineQueueReportDir( PCWSTR name, PWSTR buf, DWORD *cch )
{
    if (!name || !cch) return E_INVALIDARG;
    return E_ACCESSDENIED;
}

HRESULT WINAPI WerpRestartApplication( HANDLE process, DWORD flags, DWORD p3, void *p4, void *p5 )
{
    return S_FALSE;
}

HRESULT WINAPI WerpSetAuxiliaryArchivePath( HREPORT hreport, PCWSTR path )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report)
    {
        HeapFree( GetProcessHeap(), 0, report->aux_archive_path );
        report->aux_archive_path = path ? wer_strdup( path ) : NULL;
    }
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetCallBack( HREPORT hreport, void *cb, void *ctx )
{
    if (!hreport) return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI WerpSetDefaultUserConsent( WER_CONSENT consent, BOOL all_users )
{
    return S_OK;
}

HRESULT WINAPI WerpSetEventName( HREPORT hreport, PCWSTR name )
{
    report_t *report;
    if (!name) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report)
    {
        HeapFree( GetProcessHeap(), 0, report->event_name );
        report->event_name = wer_strdup( name );
    }
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

void WINAPI WerpSetExitListeners( void )
{
    TRACE( "()\n" );
}

HRESULT WINAPI WerpSetIptEnabled( HREPORT hreport, BOOL enabled )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetProcessTimelines( HREPORT hreport, void *p2, DWORD p3 )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetQuickDumpType( HREPORT hreport, DWORD type )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->quick_dump_type = type;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportApplicationIdentity( HREPORT hreport, PCWSTR identity )
{
    report_t *report;
    if (!identity) return E_INVALIDARG;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report)
    {
        HeapFree( GetProcessHeap(), 0, report->app_identity );
        report->app_identity = wer_strdup( identity );
    }
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportIsFatal( HREPORT hreport, BOOL is_fatal )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->is_fatal = is_fatal;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportNamespaceParameter( HREPORT hreport, DWORD id, PCWSTR name, PCWSTR value )
{
    return WerReportSetParameter( hreport, id, name, value );
}

HRESULT WINAPI WerpSetReportOption( HREPORT hreport, DWORD option, DWORD value )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetReportUploadContextToken( HREPORT hreport, ULONG_PTR token )
{
    report_t *report;
    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report) report->upload_ctx_token = token;
    LeaveCriticalSection( &report_table_cs );
    return report ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetTelemetryAppParams( HREPORT hreport, void *params )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetTelemetryKernelParams( HREPORT hreport, void *params )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetTelemetryServiceParams( HREPORT hreport, void *p2, void *p3, DWORD p4 )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetTtdStatus( HREPORT hreport, DWORD status )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSetVelocityInformation( HREPORT hreport, void *info )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpShowUpsellUI( HREPORT hreport, DWORD flags )
{
    return hreport ? S_OK : E_INVALIDARG;
}

HRESULT WINAPI WerpSubmitReportFromStore( HREPORTSTORE store, PCWSTR key, DWORD p3, DWORD p4,
                                          DWORD flags, PWER_SUBMIT_RESULT result, void *p7 )
{
    if (!validate_store( store ) || !key) return E_INVALIDARG;
    if (result) *result = WerDisabled;
    return __HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

/* =========================================================================
 * AuxMD, Image Cache, Stitched Minidump, and Tracing Helpers
 * ========================================================================= */

HRESULT WINAPI WerpCleanWer( void )
{
    return S_OK;
}

HRESULT WINAPI WerpAuxmdInitialize( HANDLE process, DWORD p2, void *p3, void **ctx )
{
    if (!ctx) return E_INVALIDARG;
    *ctx = NULL;
    return E_NOTIMPL;
}

void WINAPI WerpAuxmdFree( void *ctx )
{
    TRACE( "(%p)\n", ctx );
}

void WINAPI WerpAuxmdFreeCopyBuffer( void *buf )
{
    if (buf) HeapFree( GetProcessHeap(), 0, buf );
}

HRESULT WINAPI WerpAuxmdDumpProcessImages( void *ctx, void *p2 )
{
    return ctx ? E_NOTIMPL : E_INVALIDARG;
}

HRESULT WINAPI WerpAuxmdDumpRegisteredBlocks( void *ctx )
{
    return ctx ? E_NOTIMPL : E_INVALIDARG;
}

HRESULT WINAPI WerpAuxmdHashVaRanges( void *ctx, void *p2 )
{
    return ctx ? E_NOTIMPL : E_INVALIDARG;
}

HRESULT WINAPI WerpAuxmdMapFile( void *ctx )
{
    return ctx ? E_NOTIMPL : E_INVALIDARG;
}

HRESULT WINAPI WerpInitializeImageCache( void *p1, void **cache )
{
    if (!cache) return E_INVALIDARG;
    *cache = NULL;
    return S_OK;
}

HRESULT WINAPI WerpFlushImageCache( void *cache, DWORD flags )
{
    return S_OK;
}

HRESULT WINAPI WerpResetTransientImageCacheStatistics( void *cache )
{
    return S_OK;
}

HRESULT WINAPI WerpForceDeferredCollection( HREPORT hreport, DWORD p2, DWORD p3 )
{
    return hreport ? S_OK : E_INVALIDARG;
}

void WINAPI WerpFreeUnmappedVaRanges( void *ranges )
{
    if (ranges) HeapFree( GetProcessHeap(), 0, ranges );
}

HRESULT WINAPI WerpUnmapProcessViews( HANDLE process, void *p2, DWORD p3 )
{
    return S_OK;
}

HRESULT WINAPI WerpWalkGatherBlocks( void *p1, void *p2, void *p3, void *p4 )
{
    return S_OK;
}

BOOL WINAPI WerpStitchedMinidumpVmQueryCallback( void *p1, void *p2, void *p3, void *p4 )
{
    return FALSE;
}

BOOL WINAPI WerpStitchedMinidumpVmPreReadCallback( void *p1, void *p2, void *p3, void *p4, void *p5, void *p6 )
{
    return FALSE;
}

BOOL WINAPI WerpStitchedMinidumpVmPostReadCallback( void *p1, void *p2, void *p3, void *p4,
                                                    void *p5, void *p6, void *p7, void *p8 )
{
    return FALSE;
}

void WINAPI WerpTraceAuxMemDumpStatistics( void *p1, void *p2, void *p3, void *p4, void *p5 )
{
    TRACE( "(%p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5 );
}

void WINAPI WerpTraceDuration( void *p1, void *p2, void *p3, void *p4, void *p5, void *p6 )
{
    TRACE( "(%p, %p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5, p6 );
}

void WINAPI WerpTraceImageCacheStatistics( void *p1, void *p2, void *p3, void *p4 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
}

void WINAPI WerpTraceSnapshotStatistics( void *p1, void *p2, void *p3 )
{
    TRACE( "(%p, %p, %p)\n", p1, p2, p3 );
}

void WINAPI WerpTraceStitchedDumpWriterStatistics( void *p1, void *p2, void *p3, void *p4 )
{
    TRACE( "(%p, %p, %p, %p)\n", p1, p2, p3, p4 );
}

void WINAPI WerpTraceUnmappedVaRangesStatistics( void *p1, void *p2, void *p3, void *p4, void *p5 )
{
    TRACE( "(%p, %p, %p, %p, %p)\n", p1, p2, p3, p4, p5 );
}
