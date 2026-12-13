/*
 * Windows Error Reporting internal definitions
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

#ifndef __WINE_WER_PRIVATE_H
#define __WINE_WER_PRIVATE_H

#include "windef.h"
#include "winbase.h"
#include "werapi.h"
#include "wine/list.h"

#define WER_MAX_FILES 64

struct wer_file_entry
{
    WCHAR *path;
    WER_FILE_TYPE type;
    DWORD flags;
};

typedef struct
{
    struct list entry;
    WER_REPORT_INFORMATION info;
    WER_REPORT_TYPE reporttype;
    DWORD flags;
    WER_CONSENT consent;
    WER_CONSENT final_consent;
    FILETIME report_time;
    FILETIME upload_time;
    GUID report_id;
    GUID bucket_id;
    GUID integrator_id;
    ULONGLONG legacy_bucket_id;
    ULONGLONG upload_ctx_token;
    BOOL is_fatal;
    BOOL cancelled;
    DWORD max_hold_ms;
    DWORD quick_dump_type;
    WCHAR *param_names[WER_MAX_PARAM_COUNT];
    WCHAR *param_values[WER_MAX_PARAM_COUNT];
    WCHAR *ui_options[WerUIMax];
    struct wer_file_entry files[WER_MAX_FILES];
    DWORD file_count;
    WCHAR *event_name;
    WCHAR *app_identity;
    WCHAR *aux_archive_path;
    WCHAR eventtype[1];
} report_t;

extern CRITICAL_SECTION report_table_cs;
extern struct list report_table;

report_t *wer_find_report_locked( HREPORT hreport );
WCHAR *wer_strdup( const WCHAR *s );

#endif /* __WINE_WER_PRIVATE_H */
