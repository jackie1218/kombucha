/*
 * Copyright 2010 Louis Lenders
 * Copyright 2010 Detlef Riekenberg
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
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "werapi.h"
#include "wer_private.h"
#include "wine/list.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wer);

CRITICAL_SECTION report_table_cs;
static CRITICAL_SECTION_DEBUG report_table_cs_debug =
{
    0, 0, &report_table_cs,
    { &report_table_cs_debug.ProcessLocksList, &report_table_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": report_table_cs") }
};
CRITICAL_SECTION report_table_cs = { &report_table_cs_debug, -1, 0, 0, 0, 0 };

struct list report_table = LIST_INIT(report_table);

static const WCHAR regpath_exclude[] = L"Software\\Microsoft\\Windows Error Reporting\\ExcludedApplications";

WCHAR *wer_strdup( const WCHAR *s )
{
    SIZE_T len;
    WCHAR *copy;

    if (!s) return NULL;
    len = wcslen( s ) + 1;
    copy = HeapAlloc( GetProcessHeap(), 0, len * sizeof(WCHAR) );
    if (copy) memcpy( copy, s, len * sizeof(WCHAR) );
    return copy;
}

report_t *wer_find_report_locked( HREPORT hreport )
{
    report_t *report = (report_t *)hreport;
    report_t *cursor;

    if (!report) return NULL;
    LIST_FOR_EACH_ENTRY( cursor, &report_table, report_t, entry )
    {
        if (cursor == report)
            return report;
    }
    return NULL;
}

HRESULT WINAPI WerAddExcludedApplication( PCWSTR exeName, BOOL allUsers )
{
    HKEY hkey;
    DWORD value = 1;
    LPWSTR bs;

    TRACE( "(%s, %d)\n", debugstr_w(exeName), allUsers );
    if (!exeName || !exeName[0])
        return E_INVALIDARG;

    bs = wcsrchr( exeName, '\\' );
    if (bs)
    {
        bs++;
        if (!bs[0])
            return E_INVALIDARG;
    }
    else
    {
        bs = (LPWSTR)exeName;
    }

    if (!RegCreateKeyW( allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, regpath_exclude, &hkey ))
    {
        RegSetValueExW( hkey, bs, 0, REG_DWORD, (LPBYTE)&value, sizeof(DWORD) );
        RegCloseKey( hkey );
        return S_OK;
    }
    return E_ACCESSDENIED;
}

HRESULT WINAPI WerRemoveExcludedApplication( PCWSTR exeName, BOOL allUsers )
{
    HKEY hkey;
    LPWSTR bs;
    LONG lres;

    TRACE( "(%s, %d)\n", debugstr_w(exeName), allUsers );
    if (!exeName || !exeName[0])
        return E_INVALIDARG;

    bs = wcsrchr( exeName, '\\' );
    if (bs)
    {
        bs++;
        if (!bs[0])
            return E_INVALIDARG;
    }
    else
    {
        bs = (LPWSTR)exeName;
    }

    if (!RegCreateKeyW( allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, regpath_exclude, &hkey ))
    {
        lres = RegDeleteValueW( hkey, bs );
        RegCloseKey( hkey );
        return lres ? __HRESULT_FROM_WIN32(ERROR_ENVVAR_NOT_FOUND) : S_OK;
    }
    return E_ACCESSDENIED;
}

HRESULT WINAPI WerReportAddDump( HREPORT hReportHandle, HANDLE hProcess, HANDLE hThread,
                                 WER_DUMP_TYPE dumpType, PWER_EXCEPTION_INFORMATION pExceptionParam,
                                 PWER_DUMP_CUSTOM_OPTIONS pDumpCustomOptions, DWORD dwFlags )
{
    report_t *report;

    TRACE( "(%p, %p, %p, %d, %p, %p, %#lx)\n", hReportHandle, hProcess, hThread, dumpType,
           pExceptionParam, pDumpCustomOptions, dwFlags );

    if (!hReportHandle || dumpType < WerDumpTypeMicroDump || dumpType >= WerDumpTypeMax)
        return E_INVALIDARG;

    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hReportHandle );
    LeaveCriticalSection( &report_table_cs );
    if (!report) return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WerReportAddFile( HREPORT hreport, PCWSTR path, WER_FILE_TYPE type, DWORD flags )
{
    report_t *report;
    HRESULT hr = S_OK;

    TRACE( "(%p, %s, %d, %#lx)\n", hreport, debugstr_w(path), type, flags );

    if (!hreport || !path || !path[0] || type < WerFileTypeMicrodump || type >= WerFileTypeMax)
        return E_INVALIDARG;

    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report)
    {
        hr = E_INVALIDARG;
    }
    else if (report->file_count < WER_MAX_FILES)
    {
        WCHAR *copy = wer_strdup( path );
        if (!copy)
        {
            hr = E_OUTOFMEMORY;
        }
        else
        {
            report->files[report->file_count].path = copy;
            report->files[report->file_count].type = type;
            report->files[report->file_count].flags = flags;
            report->file_count++;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    return hr;
}

HRESULT WINAPI WerReportCloseHandle( HREPORT hreport )
{
    report_t *report = (report_t *)hreport;
    report_t *found;
    DWORD i;

    TRACE( "(%p)\n", hreport );
    EnterCriticalSection( &report_table_cs );
    found = wer_find_report_locked( hreport );
    if (found)
        list_remove( &found->entry );
    LeaveCriticalSection( &report_table_cs );

    if (!found)
        return E_INVALIDARG;

    for (i = 0; i < WER_MAX_PARAM_COUNT; i++)
    {
        HeapFree( GetProcessHeap(), 0, report->param_names[i] );
        HeapFree( GetProcessHeap(), 0, report->param_values[i] );
    }
    for (i = 0; i < WerUIMax; i++)
        HeapFree( GetProcessHeap(), 0, report->ui_options[i] );
    for (i = 0; i < report->file_count; i++)
        HeapFree( GetProcessHeap(), 0, report->files[i].path );
    HeapFree( GetProcessHeap(), 0, report->event_name );
    HeapFree( GetProcessHeap(), 0, report->app_identity );
    HeapFree( GetProcessHeap(), 0, report->aux_archive_path );

    free( report );
    return S_OK;
}

HRESULT WINAPI WerReportCreate( PCWSTR eventtype, WER_REPORT_TYPE reporttype,
                                PWER_REPORT_INFORMATION reportinfo, HREPORT *phandle )
{
    report_t *report;

    TRACE( "(%s, %d, %p, %p)\n", debugstr_w(eventtype), reporttype, reportinfo, phandle );

    if (phandle) *phandle = NULL;
    if (!eventtype || !eventtype[0] || !phandle || reporttype >= WerReportInvalid)
        return E_INVALIDARG;

    report = calloc( 1, FIELD_OFFSET(report_t, eventtype[lstrlenW(eventtype) + 1]) );
    if (!report)
        return __HRESULT_FROM_WIN32(ERROR_OUTOFMEMORY);

    lstrcpyW( report->eventtype, eventtype );
    report->reporttype = reporttype;
    report->consent = WerConsentNotAsked;
    report->final_consent = WerConsentNotAsked;
    GetSystemTimeAsFileTime( &report->report_time );

    if (reportinfo)
    {
        report->info = *reportinfo;
    }
    else
    {
        report->info.dwSize = sizeof(report->info);
        report->info.hProcess = GetCurrentProcess();
        GetModuleFileNameW( NULL, report->info.wzApplicationPath, ARRAY_SIZE(report->info.wzApplicationPath) );
    }

    EnterCriticalSection( &report_table_cs );
    list_add_head( &report_table, &report->entry );
    LeaveCriticalSection( &report_table_cs );

    *phandle = report;
    return S_OK;
}

HRESULT WINAPI WerReportSetParameter( HREPORT hreport, DWORD id, PCWSTR name, PCWSTR value )
{
    report_t *report;
    HRESULT hr = S_OK;

    TRACE( "(%p, %lu, %s, %s)\n", hreport, id, debugstr_w(name), debugstr_w(value) );

    if (!hreport || id >= WER_MAX_PARAM_COUNT || !value)
        return E_INVALIDARG;

    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report)
    {
        hr = E_INVALIDARG;
    }
    else
    {
        WCHAR *val_copy = wer_strdup( value );
        WCHAR *name_copy = name ? wer_strdup( name ) : NULL;
        if (!val_copy || (name && !name_copy))
        {
            HeapFree( GetProcessHeap(), 0, val_copy );
            HeapFree( GetProcessHeap(), 0, name_copy );
            hr = E_OUTOFMEMORY;
        }
        else
        {
            HeapFree( GetProcessHeap(), 0, report->param_names[id] );
            HeapFree( GetProcessHeap(), 0, report->param_values[id] );
            report->param_names[id] = name_copy;
            report->param_values[id] = val_copy;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    return hr;
}

HRESULT WINAPI WerReportSubmit( HREPORT hreport, WER_CONSENT consent, DWORD flags, PWER_SUBMIT_RESULT presult )
{
    report_t *report;

    TRACE( "(%p, %d, %#lx, %p)\n", hreport, consent, flags, presult );

    if (!presult)
        return E_INVALIDARG;

    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (report)
    {
        report->consent = consent;
        report->final_consent = consent;
        GetSystemTimeAsFileTime( &report->upload_time );
    }
    LeaveCriticalSection( &report_table_cs );

    *presult = WerDisabled;
    return S_OK;
}

HRESULT WINAPI WerReportSetUIOption( HREPORT hreport, WER_REPORT_UI uitype, PCWSTR value )
{
    report_t *report;
    HRESULT hr = S_OK;

    TRACE( "(%p, %d, %s)\n", hreport, uitype, debugstr_w(value) );

    if (!hreport || uitype < WerUIAdditionalDataDlgHeader || uitype >= WerUIMax)
        return E_INVALIDARG;

    EnterCriticalSection( &report_table_cs );
    report = wer_find_report_locked( hreport );
    if (!report)
    {
        hr = E_INVALIDARG;
    }
    else
    {
        WCHAR *copy = value ? wer_strdup( value ) : NULL;
        if (value && !copy)
        {
            hr = E_OUTOFMEMORY;
        }
        else
        {
            HeapFree( GetProcessHeap(), 0, report->ui_options[uitype] );
            report->ui_options[uitype] = copy;
        }
    }
    LeaveCriticalSection( &report_table_cs );
    return hr;
}
