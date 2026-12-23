/*
 * WinRT Windows.Foundation.Diagnostics FileLoggingSession, LoggingSession,
 * and LogFileGeneratedEventArgs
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

#include <stdio.h>

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(winrttracing);

static LONG next_async_id = 0;
static LONG next_file_seq = 0;

/***********************************************************************
 *      Completed IAsyncOperation<StorageFile *> helper
 */
struct completed_sf_op
{
    IAsyncOperation_StorageFile IAsyncOperation_StorageFile_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    UINT32 id;
    AsyncStatus status;
    HRESULT error_hr;
    BOOL closed;
    BOOL handler_set;
    IStorageFile *result;
};

static inline struct completed_sf_op *impl_from_sf_op( IAsyncOperation_StorageFile *iface )
{
    return CONTAINING_RECORD( iface, struct completed_sf_op, IAsyncOperation_StorageFile_iface );
}
static inline struct completed_sf_op *impl_from_sf_info( IAsyncInfo *iface )
{
    return CONTAINING_RECORD( iface, struct completed_sf_op, IAsyncInfo_iface );
}

static HRESULT WINAPI sf_op_QueryInterface( IAsyncOperation_StorageFile *iface, REFIID iid, void **out )
{
    struct completed_sf_op *impl = impl_from_sf_op( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IAsyncOperation_StorageFile ))
    {
        *out = &impl->IAsyncOperation_StorageFile_iface;
        IAsyncOperation_StorageFile_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncOperation_StorageFile_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI sf_op_AddRef( IAsyncOperation_StorageFile *iface )
{
    struct completed_sf_op *impl = impl_from_sf_op( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI sf_op_Release( IAsyncOperation_StorageFile *iface )
{
    struct completed_sf_op *impl = impl_from_sf_op( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->result) IStorageFile_Release( impl->result );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI sf_op_GetIids( IAsyncOperation_StorageFile *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IAsyncOperation_StorageFile, IID_IAsyncInfo };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}

static HRESULT WINAPI sf_op_GetRuntimeClassName( IAsyncOperation_StorageFile *iface, HSTRING *n )
{
    return tracing_make_hstring( L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageFile>", n );
}

static HRESULT WINAPI sf_op_GetTrustLevel( IAsyncOperation_StorageFile *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI sf_op_put_Completed( IAsyncOperation_StorageFile *iface,
                                           IAsyncOperationCompletedHandler_StorageFile *handler )
{
    struct completed_sf_op *impl = impl_from_sf_op( iface );
    AsyncStatus status;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    if (impl->handler_set)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    status = impl->status;
    ReleaseSRWLockExclusive( &impl->lock );

    if (handler)
    {
        IAsyncOperationCompletedHandler_StorageFile_AddRef( handler );
        IAsyncOperation_StorageFile_AddRef( iface );
        IAsyncOperationCompletedHandler_StorageFile_Invoke( handler, iface, status );
        IAsyncOperationCompletedHandler_StorageFile_Release( handler );
        IAsyncOperation_StorageFile_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI sf_op_get_Completed( IAsyncOperation_StorageFile *iface,
                                           IAsyncOperationCompletedHandler_StorageFile **handler )
{
    struct completed_sf_op *impl = impl_from_sf_op( iface );
    if (!handler) return E_POINTER;
    *handler = NULL;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI sf_op_GetResults( IAsyncOperation_StorageFile *iface, IStorageFile **results )
{
    struct completed_sf_op *impl = impl_from_sf_op( iface );
    HRESULT hr;

    if (!results) return E_POINTER;
    *results = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
        hr = E_ILLEGAL_METHOD_CALL;
    else if (impl->status == Error)
        hr = impl->error_hr;
    else
    {
        *results = impl->result;
        if (*results) IStorageFile_AddRef( *results );
        hr = S_OK;
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IAsyncOperation_StorageFileVtbl sf_op_vtbl =
{
    sf_op_QueryInterface,
    sf_op_AddRef,
    sf_op_Release,
    sf_op_GetIids,
    sf_op_GetRuntimeClassName,
    sf_op_GetTrustLevel,
    sf_op_put_Completed,
    sf_op_get_Completed,
    sf_op_GetResults,
};

static HRESULT WINAPI sf_info_QueryInterface( IAsyncInfo *iface, REFIID iid, void **out )
{
    return sf_op_QueryInterface( &impl_from_sf_info( iface )->IAsyncOperation_StorageFile_iface, iid, out );
}
static ULONG WINAPI sf_info_AddRef( IAsyncInfo *iface )
{
    return sf_op_AddRef( &impl_from_sf_info( iface )->IAsyncOperation_StorageFile_iface );
}
static ULONG WINAPI sf_info_Release( IAsyncInfo *iface )
{
    return sf_op_Release( &impl_from_sf_info( iface )->IAsyncOperation_StorageFile_iface );
}
static HRESULT WINAPI sf_info_GetIids( IAsyncInfo *iface, ULONG *c, IID **i )
{
    return sf_op_GetIids( &impl_from_sf_info( iface )->IAsyncOperation_StorageFile_iface, c, i );
}
static HRESULT WINAPI sf_info_GetRuntimeClassName( IAsyncInfo *iface, HSTRING *n )
{
    return sf_op_GetRuntimeClassName( &impl_from_sf_info( iface )->IAsyncOperation_StorageFile_iface, n );
}
static HRESULT WINAPI sf_info_GetTrustLevel( IAsyncInfo *iface, TrustLevel *t )
{
    return sf_op_GetTrustLevel( &impl_from_sf_info( iface )->IAsyncOperation_StorageFile_iface, t );
}
static HRESULT WINAPI sf_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct completed_sf_op *impl = impl_from_sf_info( iface );
    if (!id) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    *id = impl->id;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI sf_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    struct completed_sf_op *impl = impl_from_sf_info( iface );
    if (!status) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    *status = impl->status;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI sf_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    struct completed_sf_op *impl = impl_from_sf_info( iface );
    if (!error_code) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    *error_code = impl->error_hr;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI sf_info_Cancel( IAsyncInfo *iface )
{
    struct completed_sf_op *impl = impl_from_sf_info( iface );
    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return E_ILLEGAL_METHOD_CALL;
    }
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}
static HRESULT WINAPI sf_info_Close( IAsyncInfo *iface )
{
    struct completed_sf_op *impl = impl_from_sf_info( iface );
    IStorageFile *old = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    old = impl->result;
    impl->result = NULL;
    ReleaseSRWLockExclusive( &impl->lock );

    if (old) IStorageFile_Release( old );
    return S_OK;
}

static const IAsyncInfoVtbl sf_info_vtbl =
{
    sf_info_QueryInterface,
    sf_info_AddRef,
    sf_info_Release,
    sf_info_GetIids,
    sf_info_GetRuntimeClassName,
    sf_info_GetTrustLevel,
    sf_info_get_Id,
    sf_info_get_Status,
    sf_info_get_ErrorCode,
    sf_info_Cancel,
    sf_info_Close,
};

HRESULT tracing_completed_storage_file_op_create( IStorageFile *file, HRESULT error_hr,
                                                  IAsyncOperation_StorageFile **out )
{
    struct completed_sf_op *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IAsyncOperation_StorageFile_iface.lpVtbl = &sf_op_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &sf_info_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->id = (UINT32)InterlockedIncrement( &next_async_id );
    impl->status = FAILED(error_hr) ? Error : Completed;
    impl->error_hr = error_hr;
    impl->result = file;
    if (file) IStorageFile_AddRef( file );
    *out = &impl->IAsyncOperation_StorageFile_iface;
    return S_OK;
}

static HRESULT open_storage_file_from_path_async( const WCHAR *path, IAsyncOperation_StorageFile **op )
{
    IStorageFileStatics *statics = NULL;
    HSTRING class_name = NULL, hpath = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    *op = NULL;

    if (FAILED(hr = tracing_make_hstring( RuntimeClass_Windows_Storage_StorageFile, &class_name )))
        return hr;
    hr = RoGetActivationFactory( class_name, &IID_IStorageFileStatics, (void **)&statics );
    WindowsDeleteString( class_name );
    if (FAILED(hr))
        return tracing_completed_storage_file_op_create( NULL, S_OK, op );

    hr = tracing_make_hstring( path, &hpath );
    if (SUCCEEDED(hr))
    {
        hr = IStorageFileStatics_GetFileFromPathAsync( statics, hpath, op );
        WindowsDeleteString( hpath );
    }
    IStorageFileStatics_Release( statics );
    if (FAILED(hr))
        return tracing_completed_storage_file_op_create( NULL, hr, op );
    return S_OK;
}

static void sanitize_filename_component( const WCHAR *src, WCHAR *dst, size_t dst_len )
{
    size_t i = 0;
    if (!dst_len) return;
    while (src && *src && i + 1 < dst_len)
    {
        WCHAR ch = *src++;
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.')
            dst[i++] = ch;
        else
            dst[i++] = '_';
    }
    if (!i && dst_len > 3)
    {
        wcscpy( dst, L"log" );
        return;
    }
    dst[i] = 0;
}

static int format_log_line_utf8( char *out, size_t out_size, LoggingLevel level,
                                 const WCHAR *channel_name, const WCHAR *event_name,
                                 const WCHAR *details )
{
    static const char *const level_names[] = { "VERBOSE", "INFO", "WARN", "ERROR", "CRITICAL" };
    SYSTEMTIME st;
    WCHAR wline[1024];
    const char *lvl = (level >= LoggingLevel_Verbose && level <= LoggingLevel_Critical) ? level_names[level] : "INFO";
    int n;

    GetSystemTime( &st );
    swprintf( wline, ARRAY_SIZE(wline), L"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ [%S] [%s] %s: %s\r\n",
              st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
              lvl, channel_name ? channel_name : L"", event_name ? event_name : L"",
              details ? details : L"" );
    n = WideCharToMultiByte( CP_UTF8, 0, wline, -1, out, (int)out_size, NULL, NULL );
    return n > 1 ? n - 1 : 0;
}

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LogFileGeneratedEventArgs
 */
struct log_file_generated_args
{
    ILogFileGeneratedEventArgs ILogFileGeneratedEventArgs_iface;
    LONG ref;
    IUnknown *ftm;
    IStorageFile *file;
};

static inline struct log_file_generated_args *impl_from_ILogFileGeneratedEventArgs( ILogFileGeneratedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct log_file_generated_args, ILogFileGeneratedEventArgs_iface );
}

static HRESULT WINAPI lfga_QueryInterface( ILogFileGeneratedEventArgs *iface, REFIID iid, void **out )
{
    struct log_file_generated_args *impl = impl_from_ILogFileGeneratedEventArgs( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILogFileGeneratedEventArgs ))
    {
        *out = iface;
        ILogFileGeneratedEventArgs_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lfga_AddRef( ILogFileGeneratedEventArgs *iface )
{
    struct log_file_generated_args *impl = impl_from_ILogFileGeneratedEventArgs( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI lfga_Release( ILogFileGeneratedEventArgs *iface )
{
    struct log_file_generated_args *impl = impl_from_ILogFileGeneratedEventArgs( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->file) IStorageFile_Release( impl->file );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI lfga_GetIids( ILogFileGeneratedEventArgs *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_ILogFileGeneratedEventArgs };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}

static HRESULT WINAPI lfga_GetRuntimeClassName( ILogFileGeneratedEventArgs *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LogFileGeneratedEventArgs, n );
}

static HRESULT WINAPI lfga_GetTrustLevel( ILogFileGeneratedEventArgs *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lfga_get_File( ILogFileGeneratedEventArgs *iface, IStorageFile **value )
{
    struct log_file_generated_args *impl = impl_from_ILogFileGeneratedEventArgs( iface );
    if (!value) return E_POINTER;
    *value = impl->file;
    if (*value) IStorageFile_AddRef( *value );
    return S_OK;
}

static const ILogFileGeneratedEventArgsVtbl lfga_vtbl =
{
    lfga_QueryInterface,
    lfga_AddRef,
    lfga_Release,
    lfga_GetIids,
    lfga_GetRuntimeClassName,
    lfga_GetTrustLevel,
    lfga_get_File,
};

static HRESULT log_file_generated_args_create( IStorageFile *file, ILogFileGeneratedEventArgs **out )
{
    struct log_file_generated_args *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->ILogFileGeneratedEventArgs_iface.lpVtbl = &lfga_vtbl;
    impl->ref = 1;
    impl->file = file;
    if (file) IStorageFile_AddRef( file );
    *out = &impl->ILogFileGeneratedEventArgs_iface;
    return S_OK;
}

/***********************************************************************
 *      Windows.Foundation.Diagnostics.FileLoggingSession
 */
struct session_channel_entry
{
    struct list entry;
    ILoggingChannel *channel;
};

struct fls_handler_entry
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs *handler;
};

struct file_logging_session
{
    IFileLoggingSession IFileLoggingSession_iface;
    IClosable IClosable_iface;
    LONG ref;
    IUnknown *ftm;

    SRWLOCK lock;
    HSTRING name;
    BOOL closed;
    HANDLE file_handle;
    WCHAR file_path[MAX_PATH];
    UINT64 event_count;
    UINT64 bytes_written;
    struct list channels;
    struct list handlers;
    INT64 next_token;
};

#define FLS_ROLLOVER_BYTES (256u * 1024u)

static void fls_fire_log_file_generated( struct file_logging_session *impl, const WCHAR *path )
{
    ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs **snap = NULL;
    struct fls_handler_entry *entry;
    IAsyncOperation_StorageFile *op = NULL;
    IStorageFile *file = NULL;
    ILogFileGeneratedEventArgs *args = NULL;
    size_t count = 0, i = 0, j;

    AcquireSRWLockShared( &impl->lock );
    count = list_count( &impl->handlers );
    if (count)
    {
        snap = malloc( count * sizeof(*snap) );
        if (snap)
        {
            LIST_FOR_EACH_ENTRY( entry, &impl->handlers, struct fls_handler_entry, entry )
            {
                ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs_AddRef( entry->handler );
                snap[i++] = entry->handler;
            }
        }
    }
    ReleaseSRWLockShared( &impl->lock );

    if (!snap || !i)
    {
        free( snap );
        return;
    }

    if (SUCCEEDED(open_storage_file_from_path_async( path, &op )) && op)
    {
        IAsyncOperation_StorageFile_GetResults( op, &file );
        IAsyncOperation_StorageFile_Release( op );
    }

    if (SUCCEEDED(log_file_generated_args_create( file, &args )))
    {
        IFileLoggingSession_AddRef( &impl->IFileLoggingSession_iface );
        for (j = 0; j < i; j++)
            ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs_Invoke(
                snap[j], &impl->IFileLoggingSession_iface, args );
        IFileLoggingSession_Release( &impl->IFileLoggingSession_iface );
        ILogFileGeneratedEventArgs_Release( args );
    }

    if (file) IStorageFile_Release( file );
    for (j = 0; j < i; j++)
        ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs_Release( snap[j] );
    free( snap );
}

static inline struct file_logging_session *impl_from_IFileLoggingSession( IFileLoggingSession *iface )
{
    return CONTAINING_RECORD( iface, struct file_logging_session, IFileLoggingSession_iface );
}
static inline struct file_logging_session *impl_from_fls_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct file_logging_session, IClosable_iface );
}

static void fls_write_record( void *ctx, LoggingLevel level, const WCHAR *channel_name,
                              const WCHAR *event_name, const WCHAR *details )
{
    struct file_logging_session *impl = ctx;
    char utf8[2048];
    WCHAR rolled_path[MAX_PATH] = { 0 };
    BOOL rolled = FALSE;
    int len;
    DWORD written = 0;

    len = format_log_line_utf8( utf8, sizeof(utf8), level, channel_name, event_name, details );
    if (len <= 0) return;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->closed)
    {
        if (impl->file_handle == INVALID_HANDLE_VALUE)
        {
            WCHAR temp_dir[MAX_PATH], safe_name[64];
            DWORD tlen = GetTempPathW( ARRAY_SIZE(temp_dir), temp_dir );
            if (tlen && tlen < MAX_PATH - 96)
            {
                sanitize_filename_component( WindowsGetStringRawBuffer( impl->name, NULL ),
                                             safe_name, ARRAY_SIZE(safe_name) );
                swprintf( impl->file_path, ARRAY_SIZE(impl->file_path), L"%s%s_%lu_%ld.log",
                          temp_dir, safe_name, GetCurrentProcessId(),
                          InterlockedIncrement( &next_file_seq ) );
                impl->file_handle = CreateFileW( impl->file_path, GENERIC_WRITE,
                                                 FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
                impl->bytes_written = 0;
            }
        }
        if (impl->file_handle != INVALID_HANDLE_VALUE)
        {
            WriteFile( impl->file_handle, utf8, (DWORD)len, &written, NULL );
            impl->event_count++;
            impl->bytes_written += written;
            if (impl->bytes_written >= FLS_ROLLOVER_BYTES)
            {
                FlushFileBuffers( impl->file_handle );
                CloseHandle( impl->file_handle );
                impl->file_handle = INVALID_HANDLE_VALUE;
                impl->bytes_written = 0;
                wcscpy( rolled_path, impl->file_path );
                impl->file_path[0] = 0;
                rolled = TRUE;
            }
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (rolled)
        fls_fire_log_file_generated( impl, rolled_path );
}

static void fls_detach_all_channels( struct file_logging_session *impl )
{
    struct list detached;
    struct session_channel_entry *entry, *next;

    list_init( &detached );
    AcquireSRWLockExclusive( &impl->lock );
    list_move_tail( &detached, &impl->channels );
    ReleaseSRWLockExclusive( &impl->lock );

    LIST_FOR_EACH_ENTRY_SAFE( entry, next, &detached, struct session_channel_entry, entry )
    {
        list_remove( &entry->entry );
        logging_channel_detach_session( entry->channel, impl );
        ILoggingChannel_Release( entry->channel );
        free( entry );
    }
}

static HRESULT WINAPI fls_QueryInterface( IFileLoggingSession *iface, REFIID iid, void **out )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IFileLoggingSession ))
    {
        *out = &impl->IFileLoggingSession_iface;
        IFileLoggingSession_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IFileLoggingSession_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI fls_AddRef( IFileLoggingSession *iface )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI fls_Release( IFileLoggingSession *iface )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct fls_handler_entry *h, *h_next;

        fls_detach_all_channels( impl );
        if (impl->file_handle != INVALID_HANDLE_VALUE)
        {
            CloseHandle( impl->file_handle );
            impl->file_handle = INVALID_HANDLE_VALUE;
        }
        LIST_FOR_EACH_ENTRY_SAFE( h, h_next, &impl->handlers, struct fls_handler_entry, entry )
        {
            list_remove( &h->entry );
            ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs_Release( h->handler );
            free( h );
        }
        WindowsDeleteString( impl->name );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI fls_GetIids( IFileLoggingSession *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IFileLoggingSession, IID_IClosable };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}

static HRESULT WINAPI fls_GetRuntimeClassName( IFileLoggingSession *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_FileLoggingSession, n );
}

static HRESULT WINAPI fls_GetTrustLevel( IFileLoggingSession *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI fls_get_Name( IFileLoggingSession *iface, HSTRING *value )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->name, value );
}

static HRESULT WINAPI fls_AddLoggingChannelWithLevel( IFileLoggingSession *iface,
                                                      ILoggingChannel *logging_channel,
                                                      LoggingLevel max_level )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    struct session_channel_entry *entry;
    BOOL found = FALSE;
    HRESULT hr;

    TRACE( "(%p, %p, %d)\n", iface, logging_channel, max_level );

    if (!logging_channel) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return RO_E_CLOSED;
    }
    LIST_FOR_EACH_ENTRY( entry, &impl->channels, struct session_channel_entry, entry )
    {
        if (entry->channel == logging_channel)
        {
            found = TRUE;
            break;
        }
    }
    if (!found)
    {
        entry = calloc( 1, sizeof(*entry) );
        if (!entry)
        {
            ReleaseSRWLockExclusive( &impl->lock );
            return E_OUTOFMEMORY;
        }
        entry->channel = logging_channel;
        ILoggingChannel_AddRef( logging_channel );
        list_add_tail( &impl->channels, &entry->entry );
    }
    ReleaseSRWLockExclusive( &impl->lock );

    hr = logging_channel_attach_session( logging_channel, impl, fls_write_record, max_level );
    return hr;
}

static HRESULT WINAPI fls_AddLoggingChannel( IFileLoggingSession *iface, ILoggingChannel *logging_channel )
{
    return fls_AddLoggingChannelWithLevel( iface, logging_channel, LoggingLevel_Verbose );
}

static HRESULT WINAPI fls_RemoveLoggingChannel( IFileLoggingSession *iface, ILoggingChannel *logging_channel )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    struct session_channel_entry *entry, *found = NULL;

    TRACE( "(%p, %p)\n", iface, logging_channel );
    if (!logging_channel) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( entry, &impl->channels, struct session_channel_entry, entry )
    {
        if (entry->channel == logging_channel)
        {
            list_remove( &entry->entry );
            found = entry;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    logging_channel_detach_session( logging_channel, impl );
    if (found)
    {
        ILoggingChannel_Release( found->channel );
        free( found );
    }
    return S_OK;
}

static HRESULT WINAPI fls_CloseAndSaveToFileAsync( IFileLoggingSession *iface,
                                                   IAsyncOperation_StorageFile **operation )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    WCHAR path_copy[MAX_PATH] = { 0 };
    BOOL has_file = FALSE;

    TRACE( "(%p, %p)\n", iface, operation );
    if (!operation) return E_POINTER;
    *operation = NULL;

    fls_detach_all_channels( impl );

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    if (impl->file_handle != INVALID_HANDLE_VALUE)
    {
        FlushFileBuffers( impl->file_handle );
        CloseHandle( impl->file_handle );
        impl->file_handle = INVALID_HANDLE_VALUE;
        if (impl->event_count > 0 && impl->file_path[0])
        {
            wcscpy( path_copy, impl->file_path );
            has_file = TRUE;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (!has_file)
        return tracing_completed_storage_file_op_create( NULL, S_OK, operation );

    return open_storage_file_from_path_async( path_copy, operation );
}

static HRESULT WINAPI fls_add_LogFileGenerated( IFileLoggingSession *iface,
                                                ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs *handler,
                                                EventRegistrationToken *token )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    struct fls_handler_entry *entry;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    entry = calloc( 1, sizeof(*entry) );
    if (!entry) return E_OUTOFMEMORY;
    ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs_AddRef( handler );
    entry->handler = handler;

    AcquireSRWLockExclusive( &impl->lock );
    entry->token = ++impl->next_token;
    list_add_tail( &impl->handlers, &entry->entry );
    ReleaseSRWLockExclusive( &impl->lock );

    token->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI fls_remove_LogFileGenerated( IFileLoggingSession *iface, EventRegistrationToken token )
{
    struct file_logging_session *impl = impl_from_IFileLoggingSession( iface );
    struct fls_handler_entry *entry, *found = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( entry, &impl->handlers, struct fls_handler_entry, entry )
    {
        if (entry->token == token.value)
        {
            list_remove( &entry->entry );
            found = entry;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (found)
    {
        ITypedEventHandler_IFileLoggingSession_LogFileGeneratedEventArgs_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static const IFileLoggingSessionVtbl fls_vtbl =
{
    fls_QueryInterface,
    fls_AddRef,
    fls_Release,
    fls_GetIids,
    fls_GetRuntimeClassName,
    fls_GetTrustLevel,
    fls_get_Name,
    fls_AddLoggingChannel,
    fls_AddLoggingChannelWithLevel,
    fls_RemoveLoggingChannel,
    fls_CloseAndSaveToFileAsync,
    fls_add_LogFileGenerated,
    fls_remove_LogFileGenerated,
};

static HRESULT WINAPI fls_close_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    return fls_QueryInterface( &impl_from_fls_IClosable( iface )->IFileLoggingSession_iface, iid, out );
}
static ULONG WINAPI fls_close_AddRef( IClosable *iface )
{
    return fls_AddRef( &impl_from_fls_IClosable( iface )->IFileLoggingSession_iface );
}
static ULONG WINAPI fls_close_Release( IClosable *iface )
{
    return fls_Release( &impl_from_fls_IClosable( iface )->IFileLoggingSession_iface );
}
static HRESULT WINAPI fls_close_GetIids( IClosable *iface, ULONG *c, IID **i )
{
    return fls_GetIids( &impl_from_fls_IClosable( iface )->IFileLoggingSession_iface, c, i );
}
static HRESULT WINAPI fls_close_GetRuntimeClassName( IClosable *iface, HSTRING *n )
{
    return fls_GetRuntimeClassName( &impl_from_fls_IClosable( iface )->IFileLoggingSession_iface, n );
}
static HRESULT WINAPI fls_close_GetTrustLevel( IClosable *iface, TrustLevel *t )
{
    return fls_GetTrustLevel( &impl_from_fls_IClosable( iface )->IFileLoggingSession_iface, t );
}
static HRESULT WINAPI fls_close_Close( IClosable *iface )
{
    struct file_logging_session *impl = impl_from_fls_IClosable( iface );

    fls_detach_all_channels( impl );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    if (impl->file_handle != INVALID_HANDLE_VALUE)
    {
        FlushFileBuffers( impl->file_handle );
        CloseHandle( impl->file_handle );
        impl->file_handle = INVALID_HANDLE_VALUE;
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IClosableVtbl fls_close_vtbl =
{
    fls_close_QueryInterface,
    fls_close_AddRef,
    fls_close_Release,
    fls_close_GetIids,
    fls_close_GetRuntimeClassName,
    fls_close_GetTrustLevel,
    fls_close_Close,
};

struct fls_factory
{
    IActivationFactory IActivationFactory_iface;
    IFileLoggingSessionFactory IFileLoggingSessionFactory_iface;
    IUnknown *ftm;
};

static struct fls_factory fls_factory_obj;

static HRESULT WINAPI fls_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &fls_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IFileLoggingSessionFactory ))
    {
        *out = &fls_factory_obj.IFileLoggingSessionFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &fls_factory_obj.ftm, (IUnknown *)&fls_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI fls_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI fls_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI fls_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory, IID_IFileLoggingSessionFactory };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI fls_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_FileLoggingSession, n );
}
static HRESULT WINAPI fls_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI fls_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl fls_activation_factory_vtbl =
{
    fls_factory_QueryInterface,
    fls_factory_AddRef,
    fls_factory_Release,
    fls_factory_GetIids,
    fls_factory_GetRuntimeClassName,
    fls_factory_GetTrustLevel,
    fls_factory_ActivateInstance,
};

static HRESULT WINAPI flsf_QueryInterface( IFileLoggingSessionFactory *iface, REFIID iid, void **out )
{
    return fls_factory_QueryInterface( &fls_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI flsf_AddRef( IFileLoggingSessionFactory *iface ) { return 2; }
static ULONG WINAPI flsf_Release( IFileLoggingSessionFactory *iface ) { return 1; }
static HRESULT WINAPI flsf_GetIids( IFileLoggingSessionFactory *iface, ULONG *c, IID **i )
{
    return fls_factory_GetIids( &fls_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI flsf_GetRuntimeClassName( IFileLoggingSessionFactory *iface, HSTRING *n )
{
    return fls_factory_GetRuntimeClassName( &fls_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI flsf_GetTrustLevel( IFileLoggingSessionFactory *iface, TrustLevel *t )
{
    return fls_factory_GetTrustLevel( &fls_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI flsf_Create( IFileLoggingSessionFactory *iface, HSTRING name, IFileLoggingSession **value )
{
    struct file_logging_session *impl;
    UINT32 name_len = 0;
    HRESULT hr;

    TRACE( "(%p, %s, %p)\n", iface, debugstr_hstring( name ), value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!name || !WindowsGetStringRawBuffer( name, &name_len ) || !name_len)
        return E_INVALIDARG;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->IFileLoggingSession_iface.lpVtbl = &fls_vtbl;
    impl->IClosable_iface.lpVtbl = &fls_close_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->file_handle = INVALID_HANDLE_VALUE;
    list_init( &impl->channels );
    list_init( &impl->handlers );

    if (FAILED(hr = WindowsDuplicateString( name, &impl->name )))
    {
        free( impl );
        return hr;
    }

    *value = &impl->IFileLoggingSession_iface;
    return S_OK;
}

static const IFileLoggingSessionFactoryVtbl flsf_vtbl =
{
    flsf_QueryInterface,
    flsf_AddRef,
    flsf_Release,
    flsf_GetIids,
    flsf_GetRuntimeClassName,
    flsf_GetTrustLevel,
    flsf_Create,
};

static struct fls_factory fls_factory_obj =
{
    { &fls_activation_factory_vtbl },
    { &flsf_vtbl },
    NULL,
};

IActivationFactory *file_logging_session_factory = &fls_factory_obj.IActivationFactory_iface;

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LoggingSession
 */
#define LOGGING_SESSION_MAX_BUF (1024u * 1024u)

struct logging_session
{
    ILoggingSession ILoggingSession_iface;
    IClosable IClosable_iface;
    LONG ref;
    IUnknown *ftm;

    SRWLOCK lock;
    HSTRING name;
    BOOL closed;
    char *buf;
    size_t len;
    size_t cap;
    struct list channels;
};

static inline struct logging_session *impl_from_ILoggingSession( ILoggingSession *iface )
{
    return CONTAINING_RECORD( iface, struct logging_session, ILoggingSession_iface );
}
static inline struct logging_session *impl_from_ls_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct logging_session, IClosable_iface );
}

static void ls_write_record( void *ctx, LoggingLevel level, const WCHAR *channel_name,
                             const WCHAR *event_name, const WCHAR *details )
{
    struct logging_session *impl = ctx;
    char utf8[2048];
    int n;

    n = format_log_line_utf8( utf8, sizeof(utf8), level, channel_name, event_name, details );
    if (n <= 0) return;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->closed && impl->len + (size_t)n <= LOGGING_SESSION_MAX_BUF)
    {
        if (impl->len + (size_t)n > impl->cap)
        {
            size_t new_cap = impl->cap ? impl->cap * 2 : 4096;
            char *tmp;
            while (new_cap < impl->len + (size_t)n) new_cap *= 2;
            if (new_cap > LOGGING_SESSION_MAX_BUF) new_cap = LOGGING_SESSION_MAX_BUF;
            tmp = realloc( impl->buf, new_cap );
            if (tmp)
            {
                impl->buf = tmp;
                impl->cap = new_cap;
            }
        }
        if (impl->len + (size_t)n <= impl->cap)
        {
            memcpy( impl->buf + impl->len, utf8, (size_t)n );
            impl->len += (size_t)n;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );
}

static void ls_detach_all_channels( struct logging_session *impl )
{
    struct list detached;
    struct session_channel_entry *entry, *next;

    list_init( &detached );
    AcquireSRWLockExclusive( &impl->lock );
    list_move_tail( &detached, &impl->channels );
    ReleaseSRWLockExclusive( &impl->lock );

    LIST_FOR_EACH_ENTRY_SAFE( entry, next, &detached, struct session_channel_entry, entry )
    {
        list_remove( &entry->entry );
        logging_channel_detach_session( entry->channel, impl );
        ILoggingChannel_Release( entry->channel );
        free( entry );
    }
}

static HRESULT WINAPI ls_QueryInterface( ILoggingSession *iface, REFIID iid, void **out )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILoggingSession ))
    {
        *out = &impl->ILoggingSession_iface;
        ILoggingSession_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        ILoggingSession_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI ls_AddRef( ILoggingSession *iface )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ls_Release( ILoggingSession *iface )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        ls_detach_all_channels( impl );
        free( impl->buf );
        WindowsDeleteString( impl->name );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ls_GetIids( ILoggingSession *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_ILoggingSession, IID_IClosable };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}

static HRESULT WINAPI ls_GetRuntimeClassName( ILoggingSession *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingSession, n );
}

static HRESULT WINAPI ls_GetTrustLevel( ILoggingSession *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ls_get_Name( ILoggingSession *iface, HSTRING *value )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->name, value );
}

static HRESULT WINAPI ls_SaveToFileAsync( ILoggingSession *iface, IStorageFolder *folder,
                                          HSTRING file_name, IAsyncOperation_StorageFile **operation )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    IStorageItem *item = NULL;
    HSTRING folder_path = NULL;
    WCHAR full_path[MAX_PATH];
    HANDLE hfile;
    char *data_copy = NULL;
    size_t data_len = 0;
    DWORD written = 0;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!folder || !file_name) return E_INVALIDARG;

    hr = IStorageFolder_QueryInterface( folder, &IID_IStorageItem, (void **)&item );
    if (FAILED(hr)) return hr;
    hr = IStorageItem_get_Path( item, &folder_path );
    IStorageItem_Release( item );
    if (FAILED(hr)) return hr;

    swprintf( full_path, ARRAY_SIZE(full_path), L"%s\\%s",
              WindowsGetStringRawBuffer( folder_path, NULL ),
              WindowsGetStringRawBuffer( file_name, NULL ) );
    WindowsDeleteString( folder_path );

    AcquireSRWLockShared( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockShared( &impl->lock );
        return RO_E_CLOSED;
    }
    if (impl->len)
    {
        data_copy = malloc( impl->len );
        if (data_copy)
        {
            memcpy( data_copy, impl->buf, impl->len );
            data_len = impl->len;
        }
    }
    ReleaseSRWLockShared( &impl->lock );

    hfile = CreateFileW( full_path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hfile == INVALID_HANDLE_VALUE)
    {
        free( data_copy );
        return HRESULT_FROM_WIN32( GetLastError() );
    }
    if (data_copy && data_len)
        WriteFile( hfile, data_copy, (DWORD)data_len, &written, NULL );
    CloseHandle( hfile );
    free( data_copy );

    return open_storage_file_from_path_async( full_path, operation );
}

static HRESULT WINAPI ls_AddLoggingChannelWithLevel( ILoggingSession *iface,
                                                     ILoggingChannel *logging_channel,
                                                     LoggingLevel max_level )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    struct session_channel_entry *entry;
    BOOL found = FALSE;

    if (!logging_channel) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return RO_E_CLOSED;
    }
    LIST_FOR_EACH_ENTRY( entry, &impl->channels, struct session_channel_entry, entry )
    {
        if (entry->channel == logging_channel)
        {
            found = TRUE;
            break;
        }
    }
    if (!found)
    {
        entry = calloc( 1, sizeof(*entry) );
        if (!entry)
        {
            ReleaseSRWLockExclusive( &impl->lock );
            return E_OUTOFMEMORY;
        }
        entry->channel = logging_channel;
        ILoggingChannel_AddRef( logging_channel );
        list_add_tail( &impl->channels, &entry->entry );
    }
    ReleaseSRWLockExclusive( &impl->lock );

    return logging_channel_attach_session( logging_channel, impl, ls_write_record, max_level );
}

static HRESULT WINAPI ls_AddLoggingChannel( ILoggingSession *iface, ILoggingChannel *logging_channel )
{
    return ls_AddLoggingChannelWithLevel( iface, logging_channel, LoggingLevel_Verbose );
}

static HRESULT WINAPI ls_RemoveLoggingChannel( ILoggingSession *iface, ILoggingChannel *logging_channel )
{
    struct logging_session *impl = impl_from_ILoggingSession( iface );
    struct session_channel_entry *entry, *found = NULL;

    if (!logging_channel) return E_INVALIDARG;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( entry, &impl->channels, struct session_channel_entry, entry )
    {
        if (entry->channel == logging_channel)
        {
            list_remove( &entry->entry );
            found = entry;
            break;
        }
    }
    ReleaseSRWLockExclusive( &impl->lock );

    logging_channel_detach_session( logging_channel, impl );
    if (found)
    {
        ILoggingChannel_Release( found->channel );
        free( found );
    }
    return S_OK;
}

static const ILoggingSessionVtbl ls_vtbl =
{
    ls_QueryInterface,
    ls_AddRef,
    ls_Release,
    ls_GetIids,
    ls_GetRuntimeClassName,
    ls_GetTrustLevel,
    ls_get_Name,
    ls_SaveToFileAsync,
    ls_AddLoggingChannel,
    ls_AddLoggingChannelWithLevel,
    ls_RemoveLoggingChannel,
};

static HRESULT WINAPI ls_close_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    return ls_QueryInterface( &impl_from_ls_IClosable( iface )->ILoggingSession_iface, iid, out );
}
static ULONG WINAPI ls_close_AddRef( IClosable *iface )
{
    return ls_AddRef( &impl_from_ls_IClosable( iface )->ILoggingSession_iface );
}
static ULONG WINAPI ls_close_Release( IClosable *iface )
{
    return ls_Release( &impl_from_ls_IClosable( iface )->ILoggingSession_iface );
}
static HRESULT WINAPI ls_close_GetIids( IClosable *iface, ULONG *c, IID **i )
{
    return ls_GetIids( &impl_from_ls_IClosable( iface )->ILoggingSession_iface, c, i );
}
static HRESULT WINAPI ls_close_GetRuntimeClassName( IClosable *iface, HSTRING *n )
{
    return ls_GetRuntimeClassName( &impl_from_ls_IClosable( iface )->ILoggingSession_iface, n );
}
static HRESULT WINAPI ls_close_GetTrustLevel( IClosable *iface, TrustLevel *t )
{
    return ls_GetTrustLevel( &impl_from_ls_IClosable( iface )->ILoggingSession_iface, t );
}
static HRESULT WINAPI ls_close_Close( IClosable *iface )
{
    struct logging_session *impl = impl_from_ls_IClosable( iface );
    ls_detach_all_channels( impl );
    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IClosableVtbl ls_close_vtbl =
{
    ls_close_QueryInterface,
    ls_close_AddRef,
    ls_close_Release,
    ls_close_GetIids,
    ls_close_GetRuntimeClassName,
    ls_close_GetTrustLevel,
    ls_close_Close,
};

struct ls_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingSessionFactory ILoggingSessionFactory_iface;
    IUnknown *ftm;
};

static struct ls_factory ls_factory_obj;

static HRESULT WINAPI ls_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &ls_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingSessionFactory ))
    {
        *out = &ls_factory_obj.ILoggingSessionFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &ls_factory_obj.ftm, (IUnknown *)&ls_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI ls_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI ls_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI ls_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory, IID_ILoggingSessionFactory };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI ls_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingSession, n );
}
static HRESULT WINAPI ls_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI ls_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl ls_activation_factory_vtbl =
{
    ls_factory_QueryInterface,
    ls_factory_AddRef,
    ls_factory_Release,
    ls_factory_GetIids,
    ls_factory_GetRuntimeClassName,
    ls_factory_GetTrustLevel,
    ls_factory_ActivateInstance,
};

static HRESULT WINAPI lsf_QueryInterface( ILoggingSessionFactory *iface, REFIID iid, void **out )
{
    return ls_factory_QueryInterface( &ls_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI lsf_AddRef( ILoggingSessionFactory *iface ) { return 2; }
static ULONG WINAPI lsf_Release( ILoggingSessionFactory *iface ) { return 1; }
static HRESULT WINAPI lsf_GetIids( ILoggingSessionFactory *iface, ULONG *c, IID **i )
{
    return ls_factory_GetIids( &ls_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI lsf_GetRuntimeClassName( ILoggingSessionFactory *iface, HSTRING *n )
{
    return ls_factory_GetRuntimeClassName( &ls_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI lsf_GetTrustLevel( ILoggingSessionFactory *iface, TrustLevel *t )
{
    return ls_factory_GetTrustLevel( &ls_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI lsf_Create( ILoggingSessionFactory *iface, HSTRING name, ILoggingSession **value )
{
    struct logging_session *impl;
    UINT32 name_len = 0;
    HRESULT hr;

    if (!value) return E_POINTER;
    *value = NULL;
    if (!name || !WindowsGetStringRawBuffer( name, &name_len ) || !name_len)
        return E_INVALIDARG;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->ILoggingSession_iface.lpVtbl = &ls_vtbl;
    impl->IClosable_iface.lpVtbl = &ls_close_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    list_init( &impl->channels );

    if (FAILED(hr = WindowsDuplicateString( name, &impl->name )))
    {
        free( impl );
        return hr;
    }

    *value = &impl->ILoggingSession_iface;
    return S_OK;
}

static const ILoggingSessionFactoryVtbl lsf_vtbl =
{
    lsf_QueryInterface,
    lsf_AddRef,
    lsf_Release,
    lsf_GetIids,
    lsf_GetRuntimeClassName,
    lsf_GetTrustLevel,
    lsf_Create,
};

static struct ls_factory ls_factory_obj =
{
    { &ls_activation_factory_vtbl },
    { &lsf_vtbl },
    NULL,
};

IActivationFactory *logging_session_factory = &ls_factory_obj.IActivationFactory_iface;
