/* WinRT Windows.Storage.Streams Implementation (FileRandomAccessStream & RandomAccessStreamReference)
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
 * Copyright 2026 Conor McCarthy for CodeWeavers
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

#include "private.h"
#include "urlmon.h"
#include "shcore.h"

WINE_DEFAULT_DEBUG_CHANNEL(storage);

/* ---- Shared File Backing for FileRandomAccessStream & Substreams ---- */

struct file_stream_backing
{
    LONG ref;
    LONG open_count;
    CRITICAL_SECTION cs;
    HANDLE hfile;
    BOOL writable;
    WCHAR *content_type;
};

static void file_backing_addref( struct file_stream_backing *b )
{
    InterlockedIncrement( &b->ref );
}

static void file_backing_release( struct file_stream_backing *b )
{
    if (!InterlockedDecrement( &b->ref ))
    {
        if (b->hfile != INVALID_HANDLE_VALUE) CloseHandle( b->hfile );
        free( b->content_type );
        b->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &b->cs );
        free( b );
    }
}

static void file_backing_open_view( struct file_stream_backing *b )
{
    file_backing_addref( b );
    InterlockedIncrement( &b->open_count );
}

static void file_backing_close_view( struct file_stream_backing *b )
{
    EnterCriticalSection( &b->cs );
    if (!InterlockedDecrement( &b->open_count ) && b->hfile != INVALID_HANDLE_VALUE)
    {
        CloseHandle( b->hfile );
        b->hfile = INVALID_HANDLE_VALUE;
    }
    LeaveCriticalSection( &b->cs );
}

static HRESULT buffer_get_bytes( IBuffer *buffer, BYTE **out_ptr, UINT32 *out_cap, UINT32 *out_len )
{
    IBufferByteAccess *access;
    UINT32 cap = 0, len = 0;
    BYTE *ptr = NULL;
    HRESULT hr;

    *out_ptr = NULL;
    if (out_cap) *out_cap = 0;
    if (out_len) *out_len = 0;
    if (FAILED(hr = IBuffer_get_Capacity( buffer, &cap )))
        return hr;
    if (out_len)
    {
        if (FAILED(hr = IBuffer_get_Length( buffer, &len )))
            return hr;
        if (len > cap)
            return E_INVALIDARG;
    }
    if (FAILED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&access )))
        return hr;
    hr = IBufferByteAccess_Buffer( access, &ptr );
    IBufferByteAccess_Release( access );
    if (FAILED(hr)) return hr;
    if (out_len && len && !ptr) return E_POINTER;
    *out_ptr = ptr;
    if (out_cap) *out_cap = cap;
    if (out_len) *out_len = len;
    return S_OK;
}

static HRESULT file_backing_read_at( struct file_stream_backing *b, UINT64 *pos, IBuffer *buffer, UINT32 count )
{
    UINT32 cap = 0;
    BYTE *data = NULL;
    LARGE_INTEGER li;
    DWORD got = 0;
    HRESULT hr;

    if (FAILED(hr = buffer_get_bytes( buffer, &data, &cap, NULL )))
        return hr;
    if (count > cap)
        return E_INVALIDARG;
    if (count && !data)
        return E_POINTER;
    if (*pos > (UINT64)MAXLONGLONG)
        return E_INVALIDARG;
    if (!count)
    {
        IBuffer_put_Length( buffer, 0 );
        return S_OK;
    }

    EnterCriticalSection( &b->cs );
    if (b->hfile == INVALID_HANDLE_VALUE)
    {
        LeaveCriticalSection( &b->cs );
        return RO_E_CLOSED;
    }

    li.QuadPart = (LONGLONG)*pos;
    if (!SetFilePointerEx( b->hfile, li, NULL, FILE_BEGIN ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        LeaveCriticalSection( &b->cs );
        return hr;
    }

    if (!ReadFile( b->hfile, data, count, &got, NULL ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        LeaveCriticalSection( &b->cs );
        return hr;
    }
    LeaveCriticalSection( &b->cs );

    *pos += got;
    IBuffer_put_Length( buffer, got );
    return S_OK;
}

static HRESULT file_backing_write_at( struct file_stream_backing *b, UINT64 *pos, IBuffer *buffer, UINT32 *written )
{
    UINT32 len = 0;
    BYTE *data = NULL;
    LARGE_INTEGER li;
    DWORD done = 0;
    HRESULT hr;

    *written = 0;
    if (!b->writable) return E_ACCESSDENIED;
    if (FAILED(hr = buffer_get_bytes( buffer, &data, NULL, &len )))
        return hr;
    if (*pos > (UINT64)MAXLONGLONG)
        return E_INVALIDARG;
    if (!len) return S_OK;

    EnterCriticalSection( &b->cs );
    if (b->hfile == INVALID_HANDLE_VALUE)
    {
        LeaveCriticalSection( &b->cs );
        return RO_E_CLOSED;
    }

    li.QuadPart = (LONGLONG)*pos;
    if (!SetFilePointerEx( b->hfile, li, NULL, FILE_BEGIN ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        LeaveCriticalSection( &b->cs );
        return hr;
    }

    if (!WriteFile( b->hfile, data, len, &done, NULL ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        LeaveCriticalSection( &b->cs );
        return hr;
    }
    LeaveCriticalSection( &b->cs );

    *pos += done;
    *written = done;
    return S_OK;
}

static HRESULT file_backing_flush( struct file_stream_backing *b )
{
    HRESULT hr = S_OK;

    EnterCriticalSection( &b->cs );
    if (b->hfile == INVALID_HANDLE_VALUE)
        hr = RO_E_CLOSED;
    else if (b->writable && !FlushFileBuffers( b->hfile ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    LeaveCriticalSection( &b->cs );
    return hr;
}

/* ---- File Substream (GetInputStreamAt / GetOutputStreamAt) ---- */

struct file_substream
{
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    BOOL is_output;

    CRITICAL_SECTION cs;
    struct file_stream_backing *backing;
    UINT64 pos;
    BOOL closed;
};

static inline struct file_substream *substream_from_IInputStream( IInputStream *iface )
{
    return CONTAINING_RECORD( iface, struct file_substream, IInputStream_iface );
}

static HRESULT WINAPI file_substream_QueryInterface( IInputStream *iface, REFIID iid, void **out )
{
    struct file_substream *impl = substream_from_IInputStream( iface );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = impl->is_output ? (void *)&impl->IOutputStream_iface : (void *)&impl->IInputStream_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (!impl->is_output && IsEqualGUID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
        IInputStream_AddRef( &impl->IInputStream_iface );
        return S_OK;
    }
    if (impl->is_output && IsEqualGUID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
        IOutputStream_AddRef( &impl->IOutputStream_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( &impl->IClosable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
    {
        IUnknown *ctrl = impl->is_output ? (IUnknown *)&impl->IOutputStream_iface : (IUnknown *)&impl->IInputStream_iface;
        return storage_query_ftm( &impl->ftm, ctrl, iid, out );
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI file_substream_AddRef( IInputStream *iface )
{
    struct file_substream *impl = substream_from_IInputStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI file_substream_Release( IInputStream *iface )
{
    struct file_substream *impl = substream_from_IInputStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (!impl->closed)
            file_backing_close_view( impl->backing );
        file_backing_release( impl->backing );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI file_substream_GetIids( IInputStream *iface, ULONG *count, IID **iids )
{
    struct file_substream *impl = substream_from_IInputStream( iface );
    const IID list_in[] = { IID_IInputStream, IID_IClosable };
    const IID list_out[] = { IID_IOutputStream, IID_IClosable };
    return impl->is_output
        ? storage_copy_iids( list_out, ARRAY_SIZE(list_out), count, iids )
        : storage_copy_iids( list_in, ARRAY_SIZE(list_in), count, iids );
}

static HRESULT WINAPI file_substream_GetRuntimeClassName( IInputStream *iface, HSTRING *name )
{
    struct file_substream *impl = substream_from_IInputStream( iface );
    return storage_make_hstring( impl->is_output
        ? L"Windows.Storage.Streams.FileOutputStream"
        : L"Windows.Storage.Streams.FileInputStream", name );
}

static HRESULT WINAPI file_substream_GetTrustLevel( IInputStream *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI file_substream_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct file_substream *impl = substream_from_IInputStream( iface );
    UINT64 pos;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    pos = impl->pos;
    hr = file_backing_read_at( impl->backing, &pos, buffer, count );
    if (SUCCEEDED(hr)) impl->pos = pos;
    LeaveCriticalSection( &impl->cs );

    return storage_async_progress_iface_create( &IID_IAsyncOperationWithProgress_IBuffer_UINT32,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer,UInt32>",
            hr, SUCCEEDED(hr) ? (IUnknown *)buffer : NULL, (void **)operation );
}

static const struct IInputStreamVtbl file_substream_in_vtbl =
{
    file_substream_QueryInterface,
    file_substream_AddRef,
    file_substream_Release,
    file_substream_GetIids,
    file_substream_GetRuntimeClassName,
    file_substream_GetTrustLevel,
    file_substream_ReadAsync,
};

DEFINE_IINSPECTABLE( file_substream_out, IOutputStream, struct file_substream, IInputStream_iface )

static HRESULT WINAPI file_substream_out_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct file_substream *impl = file_substream_out_impl_from( iface );
    UINT64 pos;
    UINT32 written = 0;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (!impl->backing->writable)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ACCESSDENIED;
    }
    pos = impl->pos;
    hr = file_backing_write_at( impl->backing, &pos, buffer, &written );
    if (SUCCEEDED(hr)) impl->pos = pos;
    LeaveCriticalSection( &impl->cs );

    return storage_async_progress_uint32_create( &IID_IAsyncOperationWithProgress_UINT32_UINT32,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt32,UInt32>",
            hr, written, (void **)operation );
}

static HRESULT WINAPI file_substream_out_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct file_substream *impl = file_substream_out_impl_from( iface );
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    hr = file_backing_flush( impl->backing );
    LeaveCriticalSection( &impl->cs );

    return storage_async_op_bool_create( &IID_IAsyncOperation_boolean,
            L"Windows.Foundation.IAsyncOperation`1<Boolean>", hr, SUCCEEDED(hr), (void **)operation );
}

static const struct IOutputStreamVtbl file_substream_out_vtbl =
{
    file_substream_out_QueryInterface,
    file_substream_out_AddRef,
    file_substream_out_Release,
    file_substream_out_GetIids,
    file_substream_out_GetRuntimeClassName,
    file_substream_out_GetTrustLevel,
    file_substream_out_WriteAsync,
    file_substream_out_FlushAsync,
};

DEFINE_IINSPECTABLE( file_substream_closable, IClosable, struct file_substream, IInputStream_iface )

static HRESULT WINAPI file_substream_closable_Close( IClosable *iface )
{
    struct file_substream *impl = file_substream_closable_impl_from( iface );
    BOOL need_close = FALSE;

    EnterCriticalSection( &impl->cs );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        need_close = TRUE;
    }
    LeaveCriticalSection( &impl->cs );

    if (need_close) file_backing_close_view( impl->backing );
    return S_OK;
}

static const struct IClosableVtbl file_substream_closable_vtbl =
{
    file_substream_closable_QueryInterface,
    file_substream_closable_AddRef,
    file_substream_closable_Release,
    file_substream_closable_GetIids,
    file_substream_closable_GetRuntimeClassName,
    file_substream_closable_GetTrustLevel,
    file_substream_closable_Close,
};

static HRESULT file_substream_create( struct file_stream_backing *backing, UINT64 pos, BOOL is_output, void **out )
{
    struct file_substream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IInputStream_iface.lpVtbl = &file_substream_in_vtbl;
    impl->IOutputStream_iface.lpVtbl = &file_substream_out_vtbl;
    impl->IClosable_iface.lpVtbl = &file_substream_closable_vtbl;
    impl->ref = 1;
    impl->is_output = is_output;
    impl->backing = backing;
    impl->pos = pos;
    file_backing_open_view( backing );

    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": file_substream.cs" );

    *out = is_output ? (void *)&impl->IOutputStream_iface : (void *)&impl->IInputStream_iface;
    return S_OK;
}

/* ---- FileRandomAccessStream (optionally implementing IRandomAccessStreamWithContentType) ---- */

struct file_stream
{
    IRandomAccessStream IRandomAccessStream_iface;
    IRandomAccessStreamWithContentType IRandomAccessStreamWithContentType_iface;
    IContentTypeProvider IContentTypeProvider_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;

    BOOL with_content_type;
    CRITICAL_SECTION cs;
    struct file_stream_backing *backing;
    UINT64 pos;
    BOOL closed;
};

static HRESULT file_stream_create_from_backing( struct file_stream_backing *backing, BOOL with_content_type,
        IRandomAccessStream **out );

static inline struct file_stream *file_stream_from_IRandomAccessStream( IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct file_stream, IRandomAccessStream_iface );
}

static HRESULT WINAPI file_stream_QueryInterface( IRandomAccessStream *iface, REFIID iid, void **out )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IRandomAccessStream ))
    {
        *out = &impl->IRandomAccessStream_iface;
    }
    else if (impl->with_content_type && IsEqualGUID( iid, &IID_IRandomAccessStreamWithContentType ))
    {
        *out = &impl->IRandomAccessStreamWithContentType_iface;
    }
    else if (impl->with_content_type && IsEqualGUID( iid, &IID_IContentTypeProvider ))
    {
        *out = &impl->IContentTypeProvider_iface;
    }
    else if (IsEqualGUID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
    }
    else if (IsEqualGUID( iid, &IID_IOutputStream ))
    {
        *out = &impl->IOutputStream_iface;
    }
    else if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
    }
    else if (IsEqualGUID( iid, &IID_IMarshal ))
    {
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IRandomAccessStream_iface, iid, out );
    }
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    IRandomAccessStream_AddRef( &impl->IRandomAccessStream_iface );
    return S_OK;
}

static ULONG WINAPI file_stream_AddRef( IRandomAccessStream *iface )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI file_stream_Release( IRandomAccessStream *iface )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (!impl->closed)
            file_backing_close_view( impl->backing );
        file_backing_release( impl->backing );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        impl->cs.DebugInfo->Spare[0] = 0;
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI file_stream_GetIids( IRandomAccessStream *iface, ULONG *count, IID **iids )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    const IID list_plain[] = { IID_IRandomAccessStream, IID_IOutputStream, IID_IClosable, IID_IInputStream };
    const IID list_ct[] = { IID_IRandomAccessStreamWithContentType, IID_IContentTypeProvider,
                            IID_IRandomAccessStream, IID_IOutputStream, IID_IClosable, IID_IInputStream };
    return impl->with_content_type
        ? storage_copy_iids( list_ct, ARRAY_SIZE(list_ct), count, iids )
        : storage_copy_iids( list_plain, ARRAY_SIZE(list_plain), count, iids );
}

static HRESULT WINAPI file_stream_GetRuntimeClassName( IRandomAccessStream *iface, HSTRING *name )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_Streams_FileRandomAccessStream, name );
}

static HRESULT WINAPI file_stream_GetTrustLevel( IRandomAccessStream *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI file_stream_get_Size( IRandomAccessStream *iface, UINT64 *value )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    LARGE_INTEGER li;
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = 0;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }

    EnterCriticalSection( &impl->backing->cs );
    if (impl->backing->hfile == INVALID_HANDLE_VALUE)
        hr = RO_E_CLOSED;
    else if (!GetFileSizeEx( impl->backing->hfile, &li ))
        hr = HRESULT_FROM_WIN32( GetLastError() );
    else
        *value = (UINT64)li.QuadPart;
    LeaveCriticalSection( &impl->backing->cs );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI file_stream_put_Size( IRandomAccessStream *iface, UINT64 value )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    LARGE_INTEGER li;
    HRESULT hr = S_OK;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (!impl->backing->writable)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ACCESSDENIED;
    }
    if (value > (UINT64)MAXLONGLONG)
    {
        LeaveCriticalSection( &impl->cs );
        return E_INVALIDARG;
    }

    EnterCriticalSection( &impl->backing->cs );
    if (impl->backing->hfile == INVALID_HANDLE_VALUE)
        hr = RO_E_CLOSED;
    else
    {
        li.QuadPart = (LONGLONG)value;
        if (!SetFilePointerEx( impl->backing->hfile, li, NULL, FILE_BEGIN ) ||
            !SetEndOfFile( impl->backing->hfile ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
    }
    LeaveCriticalSection( &impl->backing->cs );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI file_stream_GetInputStreamAt( IRandomAccessStream *iface, UINT64 position, IInputStream **stream )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    hr = file_substream_create( impl->backing, position, FALSE, (void **)stream );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI file_stream_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 position, IOutputStream **stream )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (!impl->backing->writable)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ACCESSDENIED;
    }
    hr = file_substream_create( impl->backing, position, TRUE, (void **)stream );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI file_stream_get_Position( IRandomAccessStream *iface, UINT64 *value )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    HRESULT hr;

    if (!value) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    *value = impl->pos;
    hr = impl->closed ? RO_E_CLOSED : S_OK;
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI file_stream_Seek( IRandomAccessStream *iface, UINT64 position )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    impl->pos = position;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI file_stream_CloneStream( IRandomAccessStream *iface, IRandomAccessStream **stream )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    HRESULT hr;

    if (!stream) return E_POINTER;
    *stream = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    hr = file_stream_create_from_backing( impl->backing, impl->with_content_type, stream );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI file_stream_get_CanRead( IRandomAccessStream *iface, boolean *value )
{
    if (!value) return E_INVALIDARG;
    *value = TRUE;
    return S_OK;
}

static HRESULT WINAPI file_stream_get_CanWrite( IRandomAccessStream *iface, boolean *value )
{
    struct file_stream *impl = file_stream_from_IRandomAccessStream( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->backing->writable;
    return S_OK;
}

static const struct IRandomAccessStreamVtbl file_stream_vtbl =
{
    file_stream_QueryInterface,
    file_stream_AddRef,
    file_stream_Release,
    file_stream_GetIids,
    file_stream_GetRuntimeClassName,
    file_stream_GetTrustLevel,
    file_stream_get_Size,
    file_stream_put_Size,
    file_stream_GetInputStreamAt,
    file_stream_GetOutputStreamAt,
    file_stream_get_Position,
    file_stream_Seek,
    file_stream_CloneStream,
    file_stream_get_CanRead,
    file_stream_get_CanWrite,
};

DEFINE_IINSPECTABLE( file_stream_with_ct, IRandomAccessStreamWithContentType, struct file_stream, IRandomAccessStream_iface )

static const struct IRandomAccessStreamWithContentTypeVtbl file_stream_with_ct_vtbl =
{
    file_stream_with_ct_QueryInterface,
    file_stream_with_ct_AddRef,
    file_stream_with_ct_Release,
    file_stream_with_ct_GetIids,
    file_stream_with_ct_GetRuntimeClassName,
    file_stream_with_ct_GetTrustLevel,
};

DEFINE_IINSPECTABLE( file_stream_ct, IContentTypeProvider, struct file_stream, IRandomAccessStream_iface )

static HRESULT WINAPI file_stream_ct_get_ContentType( IContentTypeProvider *iface, HSTRING *value )
{
    struct file_stream *impl = file_stream_ct_impl_from( iface );
    return storage_make_hstring( impl->backing->content_type, value );
}

static const struct IContentTypeProviderVtbl file_stream_ct_vtbl =
{
    file_stream_ct_QueryInterface,
    file_stream_ct_AddRef,
    file_stream_ct_Release,
    file_stream_ct_GetIids,
    file_stream_ct_GetRuntimeClassName,
    file_stream_ct_GetTrustLevel,
    file_stream_ct_get_ContentType,
};

DEFINE_IINSPECTABLE( file_stream_in, IInputStream, struct file_stream, IRandomAccessStream_iface )

static HRESULT WINAPI file_stream_in_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct file_stream *impl = file_stream_in_impl_from( iface );
    UINT64 pos;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    pos = impl->pos;
    hr = file_backing_read_at( impl->backing, &pos, buffer, count );
    if (SUCCEEDED(hr)) impl->pos = pos;
    LeaveCriticalSection( &impl->cs );

    return storage_async_progress_iface_create( &IID_IAsyncOperationWithProgress_IBuffer_UINT32,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer,UInt32>",
            hr, SUCCEEDED(hr) ? (IUnknown *)buffer : NULL, (void **)operation );
}

static const struct IInputStreamVtbl file_stream_in_vtbl =
{
    file_stream_in_QueryInterface,
    file_stream_in_AddRef,
    file_stream_in_Release,
    file_stream_in_GetIids,
    file_stream_in_GetRuntimeClassName,
    file_stream_in_GetTrustLevel,
    file_stream_in_ReadAsync,
};

DEFINE_IINSPECTABLE( file_stream_out, IOutputStream, struct file_stream, IRandomAccessStream_iface )

static HRESULT WINAPI file_stream_out_WriteAsync( IOutputStream *iface, IBuffer *buffer,
        IAsyncOperationWithProgress_UINT32_UINT32 **operation )
{
    struct file_stream *impl = file_stream_out_impl_from( iface );
    UINT64 pos;
    UINT32 written = 0;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;
    if (!buffer) return E_POINTER;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (!impl->backing->writable)
    {
        LeaveCriticalSection( &impl->cs );
        return E_ACCESSDENIED;
    }
    pos = impl->pos;
    hr = file_backing_write_at( impl->backing, &pos, buffer, &written );
    if (SUCCEEDED(hr)) impl->pos = pos;
    LeaveCriticalSection( &impl->cs );

    return storage_async_progress_uint32_create( &IID_IAsyncOperationWithProgress_UINT32_UINT32,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt32,UInt32>",
            hr, written, (void **)operation );
}

static HRESULT WINAPI file_stream_out_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **operation )
{
    struct file_stream *impl = file_stream_out_impl_from( iface );
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    hr = file_backing_flush( impl->backing );
    LeaveCriticalSection( &impl->cs );

    return storage_async_op_bool_create( &IID_IAsyncOperation_boolean,
            L"Windows.Foundation.IAsyncOperation`1<Boolean>", hr, SUCCEEDED(hr), (void **)operation );
}

static const struct IOutputStreamVtbl file_stream_out_vtbl =
{
    file_stream_out_QueryInterface,
    file_stream_out_AddRef,
    file_stream_out_Release,
    file_stream_out_GetIids,
    file_stream_out_GetRuntimeClassName,
    file_stream_out_GetTrustLevel,
    file_stream_out_WriteAsync,
    file_stream_out_FlushAsync,
};

DEFINE_IINSPECTABLE( file_stream_closable, IClosable, struct file_stream, IRandomAccessStream_iface )

static HRESULT WINAPI file_stream_closable_Close( IClosable *iface )
{
    struct file_stream *impl = file_stream_closable_impl_from( iface );
    BOOL need_close = FALSE;

    EnterCriticalSection( &impl->cs );
    if (!impl->closed)
    {
        impl->closed = TRUE;
        need_close = TRUE;
    }
    LeaveCriticalSection( &impl->cs );

    if (need_close) file_backing_close_view( impl->backing );
    return S_OK;
}

static const struct IClosableVtbl file_stream_closable_vtbl =
{
    file_stream_closable_QueryInterface,
    file_stream_closable_AddRef,
    file_stream_closable_Release,
    file_stream_closable_GetIids,
    file_stream_closable_GetRuntimeClassName,
    file_stream_closable_GetTrustLevel,
    file_stream_closable_Close,
};

static HRESULT file_stream_create_from_backing( struct file_stream_backing *backing, BOOL with_content_type,
        IRandomAccessStream **out )
{
    struct file_stream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IRandomAccessStream_iface.lpVtbl = &file_stream_vtbl;
    impl->IRandomAccessStreamWithContentType_iface.lpVtbl = &file_stream_with_ct_vtbl;
    impl->IContentTypeProvider_iface.lpVtbl = &file_stream_ct_vtbl;
    impl->IInputStream_iface.lpVtbl = &file_stream_in_vtbl;
    impl->IOutputStream_iface.lpVtbl = &file_stream_out_vtbl;
    impl->IClosable_iface.lpVtbl = &file_stream_closable_vtbl;
    impl->ref = 1;
    impl->with_content_type = with_content_type;
    impl->backing = backing;
    file_backing_open_view( backing );

    InitializeCriticalSectionEx( &impl->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    impl->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": file_stream.cs" );

    *out = &impl->IRandomAccessStream_iface;
    return S_OK;
}

HRESULT file_stream_open( const WCHAR *path, FileAccessMode access_mode, StorageOpenOptions sharing_options,
        FileOpenDisposition open_disposition, BOOL with_content_type, const WCHAR *content_type,
        IRandomAccessStream **out )
{
    DWORD desired_access, share_mode, disp;
    HANDLE hfile;
    struct file_stream_backing *backing;
    HRESULT hr;

    *out = NULL;
    if (!path || !path[0]) return E_INVALIDARG;
    if (access_mode != FileAccessMode_Read && access_mode != FileAccessMode_ReadWrite)
        return E_INVALIDARG;
    if (sharing_options & ~(StorageOpenOptions_AllowOnlyReaders | StorageOpenOptions_AllowReadersAndWriters))
        return E_INVALIDARG;

    switch (open_disposition)
    {
    case FileOpenDisposition_OpenExisting:     disp = OPEN_EXISTING; break;
    case FileOpenDisposition_OpenAlways:       disp = OPEN_ALWAYS; break;
    case FileOpenDisposition_CreateNew:        disp = CREATE_NEW; break;
    case FileOpenDisposition_CreateAlways:     disp = CREATE_ALWAYS; break;
    case FileOpenDisposition_TruncateExisting:
        if (access_mode != FileAccessMode_ReadWrite) return E_INVALIDARG;
        disp = TRUNCATE_EXISTING;
        break;
    default:
        return E_INVALIDARG;
    }

    desired_access = (access_mode == FileAccessMode_ReadWrite) ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ;

    if (sharing_options & StorageOpenOptions_AllowReadersAndWriters)
        share_mode = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    else if (sharing_options & StorageOpenOptions_AllowOnlyReaders)
        share_mode = FILE_SHARE_READ | FILE_SHARE_DELETE;
    else
        share_mode = (access_mode == FileAccessMode_ReadWrite) ? FILE_SHARE_READ : (FILE_SHARE_READ | FILE_SHARE_DELETE);

    hfile = CreateFileW( path, desired_access, share_mode, NULL, disp, FILE_ATTRIBUTE_NORMAL, NULL );
    if (hfile == INVALID_HANDLE_VALUE)
        return HRESULT_FROM_WIN32( GetLastError() );

    if (!(backing = calloc( 1, sizeof(*backing) )))
    {
        CloseHandle( hfile );
        return E_OUTOFMEMORY;
    }
    backing->ref = 1;
    backing->open_count = 0;
    backing->hfile = hfile;
    backing->writable = (access_mode == FileAccessMode_ReadWrite);
    backing->content_type = storage_strdup( content_type ? content_type : L"" );
    InitializeCriticalSectionEx( &backing->cs, 0, RTL_CRITICAL_SECTION_FLAG_FORCE_DEBUG_INFO );
    backing->cs.DebugInfo->Spare[0] = (DWORD_PTR)( __FILE__ ": file_stream_backing.cs" );

    hr = file_stream_create_from_backing( backing, with_content_type, out );
    file_backing_release( backing );
    return hr;
}

/* ---- Generic IRandomAccessStreamWithContentType Wrapper ---- */

struct wrapped_ct_stream
{
    IRandomAccessStreamWithContentType IRandomAccessStreamWithContentType_iface;
    IRandomAccessStream IRandomAccessStream_iface;
    IContentTypeProvider IContentTypeProvider_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;

    IRandomAccessStream *inner;
    WCHAR *content_type;
};

static inline struct wrapped_ct_stream *wrapped_ct_from_main( IRandomAccessStreamWithContentType *iface )
{
    return CONTAINING_RECORD( iface, struct wrapped_ct_stream, IRandomAccessStreamWithContentType_iface );
}

static HRESULT WINAPI wrapped_ct_QueryInterface( IRandomAccessStreamWithContentType *iface, REFIID iid, void **out )
{
    struct wrapped_ct_stream *impl = wrapped_ct_from_main( iface );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IRandomAccessStreamWithContentType ))
        *out = &impl->IRandomAccessStreamWithContentType_iface;
    else if (IsEqualGUID( iid, &IID_IRandomAccessStream ))
        *out = &impl->IRandomAccessStream_iface;
    else if (IsEqualGUID( iid, &IID_IContentTypeProvider ))
        *out = &impl->IContentTypeProvider_iface;
    else if (IsEqualGUID( iid, &IID_IInputStream ))
        *out = &impl->IInputStream_iface;
    else if (IsEqualGUID( iid, &IID_IOutputStream ))
        *out = &impl->IOutputStream_iface;
    else if (IsEqualGUID( iid, &IID_IClosable ))
        *out = &impl->IClosable_iface;
    else if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IRandomAccessStreamWithContentType_iface, iid, out );
    else
    {
        *out = NULL;
        return E_NOINTERFACE;
    }

    IRandomAccessStreamWithContentType_AddRef( &impl->IRandomAccessStreamWithContentType_iface );
    return S_OK;
}

static ULONG WINAPI wrapped_ct_AddRef( IRandomAccessStreamWithContentType *iface )
{
    struct wrapped_ct_stream *impl = wrapped_ct_from_main( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI wrapped_ct_Release( IRandomAccessStreamWithContentType *iface )
{
    struct wrapped_ct_stream *impl = wrapped_ct_from_main( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->inner) IRandomAccessStream_Release( impl->inner );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl->content_type );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI wrapped_ct_GetIids( IRandomAccessStreamWithContentType *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IRandomAccessStreamWithContentType, IID_IContentTypeProvider,
                         IID_IRandomAccessStream, IID_IOutputStream, IID_IClosable, IID_IInputStream };
    return storage_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI wrapped_ct_GetRuntimeClassName( IRandomAccessStreamWithContentType *iface, HSTRING *name )
{
    return storage_make_hstring( L"Windows.Storage.Streams.RandomAccessStreamWithContentType", name );
}

static HRESULT WINAPI wrapped_ct_GetTrustLevel( IRandomAccessStreamWithContentType *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static const struct IRandomAccessStreamWithContentTypeVtbl wrapped_ct_main_vtbl =
{
    wrapped_ct_QueryInterface,
    wrapped_ct_AddRef,
    wrapped_ct_Release,
    wrapped_ct_GetIids,
    wrapped_ct_GetRuntimeClassName,
    wrapped_ct_GetTrustLevel,
};

DEFINE_IINSPECTABLE( wrapped_ct_ras, IRandomAccessStream, struct wrapped_ct_stream, IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI wrapped_ct_ras_get_Size( IRandomAccessStream *iface, UINT64 *v )
{
    return IRandomAccessStream_get_Size( wrapped_ct_ras_impl_from( iface )->inner, v );
}
static HRESULT WINAPI wrapped_ct_ras_put_Size( IRandomAccessStream *iface, UINT64 v )
{
    return IRandomAccessStream_put_Size( wrapped_ct_ras_impl_from( iface )->inner, v );
}
static HRESULT WINAPI wrapped_ct_ras_GetInputStreamAt( IRandomAccessStream *iface, UINT64 p, IInputStream **s )
{
    return IRandomAccessStream_GetInputStreamAt( wrapped_ct_ras_impl_from( iface )->inner, p, s );
}
static HRESULT WINAPI wrapped_ct_ras_GetOutputStreamAt( IRandomAccessStream *iface, UINT64 p, IOutputStream **s )
{
    return IRandomAccessStream_GetOutputStreamAt( wrapped_ct_ras_impl_from( iface )->inner, p, s );
}
static HRESULT WINAPI wrapped_ct_ras_get_Position( IRandomAccessStream *iface, UINT64 *v )
{
    return IRandomAccessStream_get_Position( wrapped_ct_ras_impl_from( iface )->inner, v );
}
static HRESULT WINAPI wrapped_ct_ras_Seek( IRandomAccessStream *iface, UINT64 p )
{
    return IRandomAccessStream_Seek( wrapped_ct_ras_impl_from( iface )->inner, p );
}
static HRESULT WINAPI wrapped_ct_ras_CloneStream( IRandomAccessStream *iface, IRandomAccessStream **s )
{
    return IRandomAccessStream_CloneStream( wrapped_ct_ras_impl_from( iface )->inner, s );
}
static HRESULT WINAPI wrapped_ct_ras_get_CanRead( IRandomAccessStream *iface, boolean *v )
{
    return IRandomAccessStream_get_CanRead( wrapped_ct_ras_impl_from( iface )->inner, v );
}
static HRESULT WINAPI wrapped_ct_ras_get_CanWrite( IRandomAccessStream *iface, boolean *v )
{
    return IRandomAccessStream_get_CanWrite( wrapped_ct_ras_impl_from( iface )->inner, v );
}

static const struct IRandomAccessStreamVtbl wrapped_ct_ras_vtbl =
{
    wrapped_ct_ras_QueryInterface,
    wrapped_ct_ras_AddRef,
    wrapped_ct_ras_Release,
    wrapped_ct_ras_GetIids,
    wrapped_ct_ras_GetRuntimeClassName,
    wrapped_ct_ras_GetTrustLevel,
    wrapped_ct_ras_get_Size,
    wrapped_ct_ras_put_Size,
    wrapped_ct_ras_GetInputStreamAt,
    wrapped_ct_ras_GetOutputStreamAt,
    wrapped_ct_ras_get_Position,
    wrapped_ct_ras_Seek,
    wrapped_ct_ras_CloneStream,
    wrapped_ct_ras_get_CanRead,
    wrapped_ct_ras_get_CanWrite,
};

DEFINE_IINSPECTABLE( wrapped_ct_ctp, IContentTypeProvider, struct wrapped_ct_stream, IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI wrapped_ct_ctp_get_ContentType( IContentTypeProvider *iface, HSTRING *value )
{
    struct wrapped_ct_stream *impl = wrapped_ct_ctp_impl_from( iface );
    return storage_make_hstring( impl->content_type, value );
}

static const struct IContentTypeProviderVtbl wrapped_ct_ctp_vtbl =
{
    wrapped_ct_ctp_QueryInterface,
    wrapped_ct_ctp_AddRef,
    wrapped_ct_ctp_Release,
    wrapped_ct_ctp_GetIids,
    wrapped_ct_ctp_GetRuntimeClassName,
    wrapped_ct_ctp_GetTrustLevel,
    wrapped_ct_ctp_get_ContentType,
};

DEFINE_IINSPECTABLE( wrapped_ct_in, IInputStream, struct wrapped_ct_stream, IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI wrapped_ct_in_ReadAsync( IInputStream *iface, IBuffer *buf, UINT32 count,
        InputStreamOptions opts, IAsyncOperationWithProgress_IBuffer_UINT32 **op )
{
    struct wrapped_ct_stream *impl = wrapped_ct_in_impl_from( iface );
    IInputStream *in;
    HRESULT hr;

    if (FAILED(hr = IRandomAccessStream_QueryInterface( impl->inner, &IID_IInputStream, (void **)&in )))
        return hr;
    hr = IInputStream_ReadAsync( in, buf, count, opts, op );
    IInputStream_Release( in );
    return hr;
}

static const struct IInputStreamVtbl wrapped_ct_in_vtbl =
{
    wrapped_ct_in_QueryInterface,
    wrapped_ct_in_AddRef,
    wrapped_ct_in_Release,
    wrapped_ct_in_GetIids,
    wrapped_ct_in_GetRuntimeClassName,
    wrapped_ct_in_GetTrustLevel,
    wrapped_ct_in_ReadAsync,
};

DEFINE_IINSPECTABLE( wrapped_ct_out, IOutputStream, struct wrapped_ct_stream, IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI wrapped_ct_out_WriteAsync( IOutputStream *iface, IBuffer *buf,
        IAsyncOperationWithProgress_UINT32_UINT32 **op )
{
    struct wrapped_ct_stream *impl = wrapped_ct_out_impl_from( iface );
    IOutputStream *out_s;
    HRESULT hr;

    if (FAILED(hr = IRandomAccessStream_QueryInterface( impl->inner, &IID_IOutputStream, (void **)&out_s )))
        return hr;
    hr = IOutputStream_WriteAsync( out_s, buf, op );
    IOutputStream_Release( out_s );
    return hr;
}

static HRESULT WINAPI wrapped_ct_out_FlushAsync( IOutputStream *iface, IAsyncOperation_boolean **op )
{
    struct wrapped_ct_stream *impl = wrapped_ct_out_impl_from( iface );
    IOutputStream *out_s;
    HRESULT hr;

    if (FAILED(hr = IRandomAccessStream_QueryInterface( impl->inner, &IID_IOutputStream, (void **)&out_s )))
        return hr;
    hr = IOutputStream_FlushAsync( out_s, op );
    IOutputStream_Release( out_s );
    return hr;
}

static const struct IOutputStreamVtbl wrapped_ct_out_vtbl =
{
    wrapped_ct_out_QueryInterface,
    wrapped_ct_out_AddRef,
    wrapped_ct_out_Release,
    wrapped_ct_out_GetIids,
    wrapped_ct_out_GetRuntimeClassName,
    wrapped_ct_out_GetTrustLevel,
    wrapped_ct_out_WriteAsync,
    wrapped_ct_out_FlushAsync,
};

DEFINE_IINSPECTABLE( wrapped_ct_closable, IClosable, struct wrapped_ct_stream, IRandomAccessStreamWithContentType_iface )

static HRESULT WINAPI wrapped_ct_closable_Close( IClosable *iface )
{
    struct wrapped_ct_stream *impl = wrapped_ct_closable_impl_from( iface );
    IClosable *cl;
    HRESULT hr;

    if (FAILED(hr = IRandomAccessStream_QueryInterface( impl->inner, &IID_IClosable, (void **)&cl )))
        return S_OK;
    hr = IClosable_Close( cl );
    IClosable_Release( cl );
    return hr;
}

static const struct IClosableVtbl wrapped_ct_closable_vtbl =
{
    wrapped_ct_closable_QueryInterface,
    wrapped_ct_closable_AddRef,
    wrapped_ct_closable_Release,
    wrapped_ct_closable_GetIids,
    wrapped_ct_closable_GetRuntimeClassName,
    wrapped_ct_closable_GetTrustLevel,
    wrapped_ct_closable_Close,
};

HRESULT stream_with_content_type_wrap( IRandomAccessStream *inner, const WCHAR *content_type,
        IRandomAccessStreamWithContentType **out )
{
    struct wrapped_ct_stream *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IRandomAccessStreamWithContentType_iface.lpVtbl = &wrapped_ct_main_vtbl;
    impl->IRandomAccessStream_iface.lpVtbl = &wrapped_ct_ras_vtbl;
    impl->IContentTypeProvider_iface.lpVtbl = &wrapped_ct_ctp_vtbl;
    impl->IInputStream_iface.lpVtbl = &wrapped_ct_in_vtbl;
    impl->IOutputStream_iface.lpVtbl = &wrapped_ct_out_vtbl;
    impl->IClosable_iface.lpVtbl = &wrapped_ct_closable_vtbl;
    impl->ref = 1;
    impl->inner = inner;
    IRandomAccessStream_AddRef( inner );
    impl->content_type = storage_strdup( content_type ? content_type : L"" );

    *out = &impl->IRandomAccessStreamWithContentType_iface;
    return S_OK;
}

/* ---- FileRandomAccessStream Activation Factory & Statics ---- */

struct file_ras_statics
{
    IActivationFactory IActivationFactory_iface;
    IFileRandomAccessStreamStatics IFileRandomAccessStreamStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct file_ras_statics *file_ras_statics_from_factory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct file_ras_statics, IActivationFactory_iface );
}

static HRESULT WINAPI file_ras_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct file_ras_statics *impl = file_ras_statics_from_factory( iface );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IFileRandomAccessStreamStatics ))
    {
        *out = &impl->IFileRandomAccessStreamStatics_iface;
        IActivationFactory_AddRef( &impl->IActivationFactory_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI file_ras_factory_AddRef( IActivationFactory *iface )
{
    struct file_ras_statics *impl = file_ras_statics_from_factory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI file_ras_factory_Release( IActivationFactory *iface )
{
    struct file_ras_statics *impl = file_ras_statics_from_factory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI file_ras_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IFileRandomAccessStreamStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI file_ras_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (name) *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI file_ras_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI file_ras_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl file_ras_factory_vtbl =
{
    file_ras_factory_QueryInterface,
    file_ras_factory_AddRef,
    file_ras_factory_Release,
    file_ras_factory_GetIids,
    file_ras_factory_GetRuntimeClassName,
    file_ras_factory_GetTrustLevel,
    file_ras_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( file_ras_statics, IFileRandomAccessStreamStatics, struct file_ras_statics, IActivationFactory_iface )

static HRESULT WINAPI file_ras_statics_OpenWithOptionsAsync( IFileRandomAccessStreamStatics *iface,
        HSTRING file_path, FileAccessMode access_mode, StorageOpenOptions sharing_options,
        FileOpenDisposition open_disposition, IAsyncOperation_IRandomAccessStream **operation )
{
    WCHAR *canon = NULL;
    IRandomAccessStream *stream = NULL;
    HRESULT hr;

    TRACE( "iface %p, path %s, mode %u, share %u, disp %u, op %p.\n",
            iface, debugstr_hstring( file_path ), access_mode, sharing_options, open_disposition, operation );

    if (!operation) return E_POINTER;
    *operation = NULL;

    if (access_mode != FileAccessMode_Read && access_mode != FileAccessMode_ReadWrite)
        return E_INVALIDARG;
    if (sharing_options & ~(StorageOpenOptions_AllowOnlyReaders | StorageOpenOptions_AllowReadersAndWriters))
        return E_INVALIDARG;
    if ((UINT32)open_disposition > FileOpenDisposition_TruncateExisting)
        return E_INVALIDARG;
    if (open_disposition == FileOpenDisposition_TruncateExisting && access_mode != FileAccessMode_ReadWrite)
        return E_INVALIDARG;

    if (FAILED(hr = storage_validate_absolute_path( file_path, &canon )))
        return hr;

    hr = file_stream_open( canon, access_mode, sharing_options, open_disposition, FALSE, NULL, &stream );
    free( canon );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStream,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStream>",
            hr, (IUnknown *)stream, (void **)operation );
    if (stream) IRandomAccessStream_Release( stream );
    return hr;
}

static HRESULT WINAPI file_ras_statics_OpenAsync( IFileRandomAccessStreamStatics *iface,
        HSTRING file_path, FileAccessMode access_mode, IAsyncOperation_IRandomAccessStream **operation )
{
    return file_ras_statics_OpenWithOptionsAsync( iface, file_path, access_mode, StorageOpenOptions_None,
            FileOpenDisposition_OpenExisting, operation );
}

static HRESULT WINAPI file_ras_statics_OpenTransactedWriteWithOptionsAsync( IFileRandomAccessStreamStatics *iface,
        HSTRING file_path, StorageOpenOptions open_options, FileOpenDisposition open_disposition,
        IAsyncOperation_StorageStreamTransaction **operation )
{
    WCHAR *canon = NULL;
    IStorageStreamTransaction *tx = NULL;
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;

    if (open_options & ~(StorageOpenOptions_AllowOnlyReaders | StorageOpenOptions_AllowReadersAndWriters))
        return E_INVALIDARG;
    if ((UINT32)open_disposition > FileOpenDisposition_TruncateExisting)
        return E_INVALIDARG;
    if (FAILED(hr = storage_validate_absolute_path( file_path, &canon )))
        return hr;

    hr = storage_stream_transaction_create( canon, open_options, open_disposition, &tx );
    free( canon );

    hr = storage_async_op_iface_create( &IID_IAsyncOperation_StorageStreamTransaction,
            L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.StorageStreamTransaction>",
            hr, (IUnknown *)tx, (void **)operation );
    if (tx) IStorageStreamTransaction_Release( tx );
    return hr;
}

static HRESULT WINAPI file_ras_statics_OpenTransactedWriteAsync( IFileRandomAccessStreamStatics *iface,
        HSTRING file_path, IAsyncOperation_StorageStreamTransaction **operation )
{
    return file_ras_statics_OpenTransactedWriteWithOptionsAsync( iface, file_path, StorageOpenOptions_None,
            FileOpenDisposition_OpenExisting, operation );
}

static HRESULT WINAPI file_ras_statics_OpenForUserAsync( IFileRandomAccessStreamStatics *iface,
        IUser *user, HSTRING file_path, FileAccessMode access_mode, IAsyncOperation_IRandomAccessStream **operation )
{
    return file_ras_statics_OpenAsync( iface, file_path, access_mode, operation );
}

static HRESULT WINAPI file_ras_statics_OpenForUserWithOptionsAsync( IFileRandomAccessStreamStatics *iface,
        IUser *user, HSTRING file_path, FileAccessMode access_mode, StorageOpenOptions sharing_options,
        FileOpenDisposition open_disposition, IAsyncOperation_IRandomAccessStream **operation )
{
    return file_ras_statics_OpenWithOptionsAsync( iface, file_path, access_mode, sharing_options,
            open_disposition, operation );
}

static HRESULT WINAPI file_ras_statics_OpenTransactedWriteForUserAsync( IFileRandomAccessStreamStatics *iface,
        IUser *user, HSTRING file_path, IAsyncOperation_StorageStreamTransaction **operation )
{
    return file_ras_statics_OpenTransactedWriteAsync( iface, file_path, operation );
}

static HRESULT WINAPI file_ras_statics_OpenTransactedWriteForUserWithOptionsAsync( IFileRandomAccessStreamStatics *iface,
        IUser *user, HSTRING file_path, StorageOpenOptions open_options, FileOpenDisposition open_disposition,
        IAsyncOperation_StorageStreamTransaction **operation )
{
    return file_ras_statics_OpenTransactedWriteWithOptionsAsync( iface, file_path, open_options,
            open_disposition, operation );
}

static const struct IFileRandomAccessStreamStaticsVtbl file_ras_statics_vtbl =
{
    file_ras_statics_QueryInterface,
    file_ras_statics_AddRef,
    file_ras_statics_Release,
    file_ras_statics_GetIids,
    file_ras_statics_GetRuntimeClassName,
    file_ras_statics_GetTrustLevel,
    file_ras_statics_OpenAsync,
    file_ras_statics_OpenWithOptionsAsync,
    file_ras_statics_OpenTransactedWriteAsync,
    file_ras_statics_OpenTransactedWriteWithOptionsAsync,
    file_ras_statics_OpenForUserAsync,
    file_ras_statics_OpenForUserWithOptionsAsync,
    file_ras_statics_OpenTransactedWriteForUserAsync,
    file_ras_statics_OpenTransactedWriteForUserWithOptionsAsync,
};

static struct file_ras_statics file_ras_statics_inst =
{
    { &file_ras_factory_vtbl },
    { &file_ras_statics_vtbl },
    NULL,
    1,
};

IActivationFactory *file_random_access_stream_factory = &file_ras_statics_inst.IActivationFactory_iface;

/* ---- RandomAccessStreamReference ---- */

enum ras_ref_kind
{
    RAS_REF_FILE,
    RAS_REF_STREAM,
    RAS_REF_URI,
};

struct ras_ref_instance
{
    IRandomAccessStreamReference IRandomAccessStreamReference_iface;
    IUnknown *ftm;
    LONG ref;
    enum ras_ref_kind kind;
    IStorageFile *file;
    IRandomAccessStream *stream;
    IUriRuntimeClass *uri;
};

static inline struct ras_ref_instance *ras_ref_from_iface( IRandomAccessStreamReference *iface )
{
    return CONTAINING_RECORD( iface, struct ras_ref_instance, IRandomAccessStreamReference_iface );
}

static HRESULT WINAPI ras_ref_QueryInterface( IRandomAccessStreamReference *iface, REFIID iid, void **out )
{
    struct ras_ref_instance *impl = ras_ref_from_iface( iface );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IRandomAccessStreamReference ))
    {
        *out = &impl->IRandomAccessStreamReference_iface;
        IRandomAccessStreamReference_AddRef( &impl->IRandomAccessStreamReference_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IRandomAccessStreamReference_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ras_ref_AddRef( IRandomAccessStreamReference *iface )
{
    struct ras_ref_instance *impl = ras_ref_from_iface( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ras_ref_Release( IRandomAccessStreamReference *iface )
{
    struct ras_ref_instance *impl = ras_ref_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->file) IStorageFile_Release( impl->file );
        if (impl->stream) IRandomAccessStream_Release( impl->stream );
        if (impl->uri) IUriRuntimeClass_Release( impl->uri );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ras_ref_GetIids( IRandomAccessStreamReference *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IRandomAccessStreamReference };
    return storage_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ras_ref_GetRuntimeClassName( IRandomAccessStreamReference *iface, HSTRING *name )
{
    return storage_make_hstring( RuntimeClass_Windows_Storage_Streams_RandomAccessStreamReference, name );
}

static HRESULT WINAPI ras_ref_GetTrustLevel( IRandomAccessStreamReference *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ras_ref_OpenReadAsync( IRandomAccessStreamReference *iface,
        IAsyncOperation_IRandomAccessStreamWithContentType **operation )
{
    struct ras_ref_instance *impl = ras_ref_from_iface( iface );
    HRESULT hr;

    if (!operation) return E_POINTER;
    *operation = NULL;

    if (impl->kind == RAS_REF_FILE)
    {
        IRandomAccessStreamReference *file_ref;
        if (FAILED(hr = IStorageFile_QueryInterface( impl->file, &IID_IRandomAccessStreamReference, (void **)&file_ref )))
            return hr;
        hr = IRandomAccessStreamReference_OpenReadAsync( file_ref, operation );
        IRandomAccessStreamReference_Release( file_ref );
        return hr;
    }

    if (impl->kind == RAS_REF_STREAM)
    {
        IRandomAccessStream *cloned = NULL;
        IRandomAccessStreamWithContentType *wrapped = NULL;

        hr = IRandomAccessStream_CloneStream( impl->stream, &cloned );
        if (SUCCEEDED(hr))
        {
            hr = stream_with_content_type_wrap( cloned, L"", &wrapped );
            IRandomAccessStream_Release( cloned );
        }
        hr = storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStreamWithContentType,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamWithContentType>",
                hr, (IUnknown *)wrapped, (void **)operation );
        if (wrapped) IRandomAccessStreamWithContentType_Release( wrapped );
        return hr;
    }

    /* RAS_REF_URI */
    {
        HSTRING hscheme = NULL;
        const WCHAR *scheme;
        UINT32 slen = 0;

        if (FAILED(hr = IUriRuntimeClass_get_SchemeName( impl->uri, &hscheme )))
            return hr;
        if (FAILED(storage_hstring_get_buf( hscheme, &scheme, &slen )))
        {
            WindowsDeleteString( hscheme );
            return E_INVALIDARG;
        }

        if (CompareStringOrdinal( scheme, (int)slen, L"ms-appx", 7, TRUE ) == CSTR_EQUAL ||
            CompareStringOrdinal( scheme, (int)slen, L"ms-appdata", 10, TRUE ) == CSTR_EQUAL)
        {
            WCHAR *path = NULL;
            BOOL readonly = FALSE;
            IRandomAccessStream *fstr = NULL;
            IRandomAccessStreamWithContentType *ct = NULL;

            WindowsDeleteString( hscheme );
            hr = storage_resolve_application_uri( impl->uri, &path, &readonly );
            if (SUCCEEDED(hr))
            {
                WCHAR *ftype = storage_get_file_type_alloc( storage_path_leaf( path ) );
                WCHAR *mime = storage_get_content_type_alloc( ftype );
                hr = file_stream_open( path, FileAccessMode_Read, StorageOpenOptions_AllowOnlyReaders,
                        FileOpenDisposition_OpenExisting, TRUE, mime, &fstr );
                free( mime );
                free( ftype );
                free( path );
            }
            if (SUCCEEDED(hr))
            {
                hr = IRandomAccessStream_QueryInterface( fstr, &IID_IRandomAccessStreamWithContentType, (void **)&ct );
                IRandomAccessStream_Release( fstr );
            }
            hr = storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStreamWithContentType,
                    L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamWithContentType>",
                    hr, (IUnknown *)ct, (void **)operation );
            if (ct) IRandomAccessStreamWithContentType_Release( ct );
            return hr;
        }

        if (CompareStringOrdinal( scheme, (int)slen, L"http", 4, TRUE ) == CSTR_EQUAL ||
            CompareStringOrdinal( scheme, (int)slen, L"https", 5, TRUE ) == CSTR_EQUAL)
        {
            HSTRING habs = NULL;
            const WCHAR *abs_uri;
            IStream *com_stream = NULL;
            IRandomAccessStream *ras = NULL;
            IRandomAccessStreamWithContentType *wrapped = NULL;

            WindowsDeleteString( hscheme );
            hr = IUriRuntimeClass_get_AbsoluteUri( impl->uri, &habs );
            if (SUCCEEDED(hr))
            {
                abs_uri = WindowsGetStringRawBuffer( habs, NULL );
                hr = URLOpenBlockingStreamW( NULL, abs_uri, &com_stream, 0, NULL );
                WindowsDeleteString( habs );
            }
            if (SUCCEEDED(hr))
            {
                hr = CreateRandomAccessStreamOverStream( com_stream, BSOS_DEFAULT, &IID_IRandomAccessStream, (void **)&ras );
                IStream_Release( com_stream );
            }
            if (SUCCEEDED(hr))
            {
                hr = stream_with_content_type_wrap( ras, L"", &wrapped );
                IRandomAccessStream_Release( ras );
            }
            hr = storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStreamWithContentType,
                    L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamWithContentType>",
                    hr, (IUnknown *)wrapped, (void **)operation );
            if (wrapped) IRandomAccessStreamWithContentType_Release( wrapped );
            return hr;
        }

        WindowsDeleteString( hscheme );
        return storage_async_op_iface_create( &IID_IAsyncOperation_IRandomAccessStreamWithContentType,
                L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStreamWithContentType>",
                E_NOTIMPL, NULL, (void **)operation );
    }
}

static const struct IRandomAccessStreamReferenceVtbl ras_ref_vtbl =
{
    ras_ref_QueryInterface,
    ras_ref_AddRef,
    ras_ref_Release,
    ras_ref_GetIids,
    ras_ref_GetRuntimeClassName,
    ras_ref_GetTrustLevel,
    ras_ref_OpenReadAsync,
};

static HRESULT ras_ref_create( enum ras_ref_kind kind, IStorageFile *file, IRandomAccessStream *stream,
        IUriRuntimeClass *uri, IRandomAccessStreamReference **out )
{
    struct ras_ref_instance *impl;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IRandomAccessStreamReference_iface.lpVtbl = &ras_ref_vtbl;
    impl->ref = 1;
    impl->kind = kind;
    if ((impl->file = file)) IStorageFile_AddRef( file );
    if ((impl->stream = stream)) IRandomAccessStream_AddRef( stream );
    if ((impl->uri = uri)) IUriRuntimeClass_AddRef( uri );

    *out = &impl->IRandomAccessStreamReference_iface;
    return S_OK;
}

/* ---- RandomAccessStreamReference Statics (preserve initial ref = 0 for storage.c test!) ---- */

struct random_access_stream_reference_statics
{
    IActivationFactory IActivationFactory_iface;
    IRandomAccessStreamReferenceStatics IRandomAccessStreamReferenceStatics_iface;
    IUnknown *ftm;
    LONG ref;
};

static inline struct random_access_stream_reference_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct random_access_stream_reference_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct random_access_stream_reference_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_INVALIDARG;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IRandomAccessStreamReferenceStatics ))
    {
        *out = &impl->IRandomAccessStreamReferenceStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IMarshal ))
        return storage_query_ftm( &impl->ftm, (IUnknown *)&impl->IActivationFactory_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct random_access_stream_reference_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct random_access_stream_reference_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IRandomAccessStreamReferenceStatics };
    return storage_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (class_name) *class_name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( random_access_stream_reference_statics, IRandomAccessStreamReferenceStatics,
        struct random_access_stream_reference_statics, IActivationFactory_iface )

static HRESULT WINAPI random_access_stream_reference_statics_CreateFromFile(
        IRandomAccessStreamReferenceStatics *iface, IStorageFile *file,
        IRandomAccessStreamReference **stream_reference )
{
    TRACE( "iface %p, file %p, stream_reference %p.\n", iface, file, stream_reference );
    if (!stream_reference) return E_POINTER;
    *stream_reference = NULL;
    if (!file) return E_POINTER;
    return ras_ref_create( RAS_REF_FILE, file, NULL, NULL, stream_reference );
}

static HRESULT WINAPI random_access_stream_reference_statics_CreateFromUri(
        IRandomAccessStreamReferenceStatics *iface, IUriRuntimeClass *uri,
        IRandomAccessStreamReference **stream_reference )
{
    TRACE( "iface %p, uri %p, stream_reference %p.\n", iface, uri, stream_reference );
    if (!stream_reference) return E_POINTER;
    *stream_reference = NULL;
    if (!uri) return E_POINTER;
    return ras_ref_create( RAS_REF_URI, NULL, NULL, uri, stream_reference );
}

static HRESULT WINAPI random_access_stream_reference_statics_CreateFromStream(
        IRandomAccessStreamReferenceStatics *iface, IRandomAccessStream *stream,
        IRandomAccessStreamReference **stream_reference )
{
    TRACE( "iface %p, stream %p, stream_reference %p.\n", iface, stream, stream_reference );
    if (!stream_reference) return E_POINTER;
    *stream_reference = NULL;
    if (!stream) return E_POINTER;
    return ras_ref_create( RAS_REF_STREAM, NULL, stream, NULL, stream_reference );
}

static const struct IRandomAccessStreamReferenceStaticsVtbl random_access_stream_reference_statics_vtbl =
{
    random_access_stream_reference_statics_QueryInterface,
    random_access_stream_reference_statics_AddRef,
    random_access_stream_reference_statics_Release,
    random_access_stream_reference_statics_GetIids,
    random_access_stream_reference_statics_GetRuntimeClassName,
    random_access_stream_reference_statics_GetTrustLevel,
    random_access_stream_reference_statics_CreateFromFile,
    random_access_stream_reference_statics_CreateFromUri,
    random_access_stream_reference_statics_CreateFromStream,
};

static struct random_access_stream_reference_statics random_access_stream_reference_statics =
{
    { &factory_vtbl },
    { &random_access_stream_reference_statics_vtbl },
    NULL,
    0,
};

IActivationFactory *random_access_stream_reference_factory = &random_access_stream_reference_statics.IActivationFactory_iface;
