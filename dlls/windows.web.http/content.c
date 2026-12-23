/* WinRT Windows.Web.Http IHttpContent & IBuffer / IInputStream Implementations
 *
 * Copyright 2026 Kombucha contributors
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

/* ======================== In-proc IBuffer + IBufferByteAccess ======================== */

struct http_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    IUnknown *ftm;
    LONG ref;
    BYTE *data;
    UINT32 capacity;
    UINT32 length;
};

static inline struct http_buffer *impl_from_IBuffer( IBuffer *iface )
{
    return CONTAINING_RECORD( iface, struct http_buffer, IBuffer_iface );
}

static HRESULT WINAPI http_buf_QueryInterface( IBuffer *iface, REFIID iid, void **out )
{
    struct http_buffer *impl = impl_from_IBuffer( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IBuffer ))
    {
        *out = &impl->IBuffer_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBufferByteAccess ))
    {
        *out = &impl->IBufferByteAccess_iface;
        IBufferByteAccess_AddRef( &impl->IBufferByteAccess_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IBuffer_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_buf_AddRef( IBuffer *iface )
{
    return InterlockedIncrement( &impl_from_IBuffer( iface )->ref );
}

static ULONG WINAPI http_buf_Release( IBuffer *iface )
{
    struct http_buffer *impl = impl_from_IBuffer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->data );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI http_buf_GetIids( IBuffer *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IBuffer };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI http_buf_GetRuntimeClassName( IBuffer *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Storage_Streams_Buffer, name );
}

static HRESULT WINAPI http_buf_GetTrustLevel( IBuffer *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI http_buf_get_Capacity( IBuffer *iface, UINT32 *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IBuffer( iface )->capacity;
    return S_OK;
}

static HRESULT WINAPI http_buf_get_Length( IBuffer *iface, UINT32 *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IBuffer( iface )->length;
    return S_OK;
}

static HRESULT WINAPI http_buf_put_Length( IBuffer *iface, UINT32 val )
{
    struct http_buffer *impl = impl_from_IBuffer( iface );
    if (val > impl->capacity) return E_INVALIDARG;
    impl->length = val;
    return S_OK;
}

static const IBufferVtbl http_buf_vtbl =
{
    http_buf_QueryInterface,
    http_buf_AddRef,
    http_buf_Release,
    http_buf_GetIids,
    http_buf_GetRuntimeClassName,
    http_buf_GetTrustLevel,
    http_buf_get_Capacity,
    http_buf_get_Length,
    http_buf_put_Length,
};

static inline struct http_buffer *impl_from_IBufferByteAccess( IBufferByteAccess *iface )
{
    return CONTAINING_RECORD( iface, struct http_buffer, IBufferByteAccess_iface );
}

static HRESULT WINAPI http_buf_ba_QueryInterface( IBufferByteAccess *iface, REFIID iid, void **out )
{
    return http_buf_QueryInterface( &impl_from_IBufferByteAccess( iface )->IBuffer_iface, iid, out );
}
static ULONG WINAPI http_buf_ba_AddRef( IBufferByteAccess *iface )
{
    return http_buf_AddRef( &impl_from_IBufferByteAccess( iface )->IBuffer_iface );
}
static ULONG WINAPI http_buf_ba_Release( IBufferByteAccess *iface )
{
    return http_buf_Release( &impl_from_IBufferByteAccess( iface )->IBuffer_iface );
}
static HRESULT WINAPI http_buf_ba_Buffer( IBufferByteAccess *iface, byte **val )
{
    if (!val) return E_POINTER;
    *val = impl_from_IBufferByteAccess( iface )->data;
    return S_OK;
}

static const IBufferByteAccessVtbl http_buf_ba_vtbl =
{
    http_buf_ba_QueryInterface,
    http_buf_ba_AddRef,
    http_buf_ba_Release,
    http_buf_ba_Buffer,
};

HRESULT http_buffer_create( const BYTE *data, UINT32 len, IBuffer **out )
{
    struct http_buffer *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IBuffer_iface.lpVtbl = &http_buf_vtbl;
    impl->IBufferByteAccess_iface.lpVtbl = &http_buf_ba_vtbl;
    impl->ref = 1;
    impl->data = malloc( len ? len : 1 );
    if (!impl->data) { free( impl ); return E_OUTOFMEMORY; }
    if (data && len) memcpy( impl->data, data, len );
    impl->capacity = len;
    impl->length = len;
    *out = &impl->IBuffer_iface;
    return S_OK;
}

HRESULT http_buffer_get_bytes( IBuffer *buf, const BYTE **data, UINT32 *len )
{
    IBufferByteAccess *ba = NULL;
    BYTE *ptr = NULL;
    UINT32 length = 0;
    HRESULT hr;

    if (!buf || !data || !len) return E_INVALIDARG;
    *data = NULL;
    *len = 0;

    if (FAILED(hr = IBuffer_get_Length( buf, &length ))) return hr;
    if (FAILED(hr = IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&ba ))) return hr;
    hr = IBufferByteAccess_Buffer( ba, &ptr );
    IBufferByteAccess_Release( ba );
    if (SUCCEEDED(hr))
    {
        *data = ptr;
        *len = length;
    }
    return hr;
}

/* ======================== In-proc Memory IInputStream ======================== */

struct http_input_stream
{
    IInputStream IInputStream_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    BYTE *data;
    UINT32 len;
    UINT32 pos;
    BOOL closed;
};

static inline struct http_input_stream *impl_from_IInputStream( IInputStream *iface )
{
    return CONTAINING_RECORD( iface, struct http_input_stream, IInputStream_iface );
}

static HRESULT WINAPI http_istream_QueryInterface( IInputStream *iface, REFIID iid, void **out )
{
    struct http_input_stream *impl = impl_from_IInputStream( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IInputStream ))
    {
        *out = &impl->IInputStream_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( &impl->IClosable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IInputStream_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_istream_AddRef( IInputStream *iface )
{
    return InterlockedIncrement( &impl_from_IInputStream( iface )->ref );
}

static ULONG WINAPI http_istream_Release( IInputStream *iface )
{
    struct http_input_stream *impl = impl_from_IInputStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->data );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI http_istream_GetIids( IInputStream *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IInputStream, IID_IClosable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI http_istream_GetRuntimeClassName( IInputStream *iface, HSTRING *name )
{
    return http_make_hstring( L"Windows.Web.Http.HttpInputStream", name );
}

static HRESULT WINAPI http_istream_GetTrustLevel( IInputStream *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI http_istream_ReadAsync( IInputStream *iface, IBuffer *buffer, UINT32 count,
        InputStreamOptions options, IAsyncOperationWithProgress_IBuffer_UINT32 **operation )
{
    struct http_input_stream *impl = impl_from_IInputStream( iface );
    IBufferByteAccess *ba = NULL;
    BYTE *dst = NULL;
    UINT32 cap = 0, avail, to_read;
    HRESULT hr;

    if (!buffer || !operation) return E_INVALIDARG;
    *operation = NULL;

    EnterCriticalSection( &impl->cs );
    if (impl->closed)
    {
        LeaveCriticalSection( &impl->cs );
        return RO_E_CLOSED;
    }
    if (FAILED(hr = IBuffer_get_Capacity( buffer, &cap )))
    {
        LeaveCriticalSection( &impl->cs );
        return hr;
    }
    avail = impl->len - impl->pos;
    to_read = count;
    if (to_read > cap) to_read = cap;
    if (to_read > avail) to_read = avail;

    if (to_read > 0)
    {
        if (SUCCEEDED(hr = IBuffer_QueryInterface( buffer, &IID_IBufferByteAccess, (void **)&ba )))
        {
            if (SUCCEEDED(hr = IBufferByteAccess_Buffer( ba, &dst )))
            {
                memcpy( dst, impl->data + impl->pos, to_read );
                impl->pos += to_read;
            }
            IBufferByteAccess_Release( ba );
        }
    }
    else hr = S_OK;

    if (SUCCEEDED(hr)) IBuffer_put_Length( buffer, to_read );
    LeaveCriticalSection( &impl->cs );

    return http_async_create_completed_iface( &IID_IAsyncOperationWithProgress_IBuffer_UINT32,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer, UInt32>",
            HTTP_ASYNC_PROG_UINT64, hr, (IUnknown *)buffer, (void **)operation );
}

static const IInputStreamVtbl http_istream_vtbl =
{
    http_istream_QueryInterface,
    http_istream_AddRef,
    http_istream_Release,
    http_istream_GetIids,
    http_istream_GetRuntimeClassName,
    http_istream_GetTrustLevel,
    http_istream_ReadAsync,
};

DEFINE_IINSPECTABLE( http_istream_closable, IClosable, struct http_input_stream, IInputStream_iface )

static HRESULT WINAPI http_istream_closable_Close( IClosable *iface )
{
    struct http_input_stream *impl = impl_from_IClosable( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IClosableVtbl http_istream_closable_vtbl =
{
    http_istream_closable_QueryInterface,
    http_istream_closable_AddRef,
    http_istream_closable_Release,
    http_istream_closable_GetIids,
    http_istream_closable_GetRuntimeClassName,
    http_istream_closable_GetTrustLevel,
    http_istream_closable_Close,
};

HRESULT http_input_stream_create( const BYTE *data, UINT32 len, IInputStream **out )
{
    struct http_input_stream *impl;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IInputStream_iface.lpVtbl = &http_istream_vtbl;
    impl->IClosable_iface.lpVtbl = &http_istream_closable_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    if (len)
    {
        impl->data = malloc( len );
        if (!impl->data) { DeleteCriticalSection( &impl->cs ); free( impl ); return E_OUTOFMEMORY; }
        if (data) memcpy( impl->data, data, len );
        impl->len = len;
    }
    *out = &impl->IInputStream_iface;
    return S_OK;
}

/* ======================== String/Charset Conversion Helper ======================== */

HRESULT http_bytes_to_hstring( const BYTE *data, UINT32 len, const WCHAR *charset, HSTRING *out )
{
    UINT cp = CP_UTF8;
    int wlen;
    WCHAR *wbuf;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!data || !len) return S_OK;

    if (charset && (!_wcsicmp( charset, L"utf-16" ) || !_wcsicmp( charset, L"utf-16le" )))
    {
        const WCHAR *src = (const WCHAR *)data;
        UINT32 chars = len / 2;
        if (chars > 0 && src[0] == 0xFEFF) { src++; chars--; }
        return WindowsCreateString( src, chars, out );
    }
    if (charset && !_wcsicmp( charset, L"utf-16be" ))
    {
        UINT32 chars = len / 2, i;
        wbuf = malloc( (chars + 1) * sizeof(WCHAR) );
        if (!wbuf) return E_OUTOFMEMORY;
        for (i = 0; i < chars; i++)
            wbuf[i] = (WCHAR)((data[i * 2] << 8) | data[i * 2 + 1]);
        wbuf[chars] = 0;
        if (chars > 0 && wbuf[0] == 0xFEFF)
            hr = WindowsCreateString( wbuf + 1, chars - 1, out );
        else
            hr = WindowsCreateString( wbuf, chars, out );
        free( wbuf );
        return hr;
    }

    /* Strip UTF-8 BOM if present */
    if (len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
    {
        data += 3;
        len -= 3;
        if (!len) return S_OK;
    }

    if (charset && (!_wcsicmp( charset, L"iso-8859-1" ) || !_wcsicmp( charset, L"latin1" )))
        cp = 28591;

    wlen = MultiByteToWideChar( cp, 0, (const char *)data, (int)len, NULL, 0 );
    if (wlen <= 0) return S_OK;
    wbuf = malloc( (size_t)wlen * sizeof(WCHAR) );
    if (!wbuf) return E_OUTOFMEMORY;
    MultiByteToWideChar( cp, 0, (const char *)data, (int)len, wbuf, wlen );
    hr = WindowsCreateString( wbuf, (UINT32)wlen, out );
    free( wbuf );
    return hr;
}

/* ======================== Generic Byte-Backed IHttpContent ======================== */

enum http_content_kind
{
    CONTENT_KIND_BYTES,
    CONTENT_KIND_STRING,
    CONTENT_KIND_FORM,
    CONTENT_KIND_BUFFER,
    CONTENT_KIND_STREAM,
    CONTENT_KIND_MULTIPART,
    CONTENT_KIND_MULTIPART_FORM,
};

struct multipart_part
{
    struct list entry;
    IHttpContent *content;
};

struct http_content
{
    IHttpContent IHttpContent_iface;
    IClosable IClosable_iface;
    IStringable IStringable_iface;
    IHttpMultipartContent IHttpMultipartContent_iface;
    IHttpMultipartFormDataContent IHttpMultipartFormDataContent_iface;
    IIterable_IHttpContent IIterable_IHttpContent_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;

    enum http_content_kind kind;
    const WCHAR *class_name;
    BOOL closed;
    IHttpContentHeaderCollection *headers;

    /* Buffered payload */
    BYTE *data;
    UINT32 len;
    BOOL buffered;

    /* For stream content */
    IInputStream *stream;

    /* For multipart content */
    WCHAR *boundary;
    struct list parts;
};

static inline struct http_content *impl_from_IHttpContent( IHttpContent *iface )
{
    return CONTAINING_RECORD( iface, struct http_content, IHttpContent_iface );
}

/* Helper to read an entire IInputStream synchronously into a malloc'd byte array */
static HRESULT read_input_stream_sync( IInputStream *stream, BYTE **out_data, UINT32 *out_len )
{
    BYTE *buf = NULL;
    UINT32 total = 0, cap = 0;
    IBuffer *chunk = NULL;
    HRESULT hr;

    *out_data = NULL;
    *out_len = 0;
    if (FAILED(hr = http_buffer_create( NULL, 16384, &chunk ))) return hr;

    for (;;)
    {
        IAsyncOperationWithProgress_IBuffer_UINT32 *op = NULL;
        IAsyncInfo *info = NULL;
        IBuffer *res = NULL;
        AsyncStatus st = Started;
        const BYTE *ptr = NULL;
        UINT32 got = 0;

        IBuffer_put_Length( chunk, 0 );
        hr = IInputStream_ReadAsync( stream, chunk, 16384, InputStreamOptions_Partial, &op );
        if (FAILED(hr)) break;

        if (SUCCEEDED(IAsyncOperationWithProgress_IBuffer_UINT32_QueryInterface( op, &IID_IAsyncInfo, (void **)&info )))
        {
            while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started)
                Sleep( 1 );
            IAsyncInfo_Release( info );
        }

        hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults( op, &res );
        IAsyncOperationWithProgress_IBuffer_UINT32_Release( op );
        if (FAILED(hr)) break;

        if (res)
        {
            http_buffer_get_bytes( res, &ptr, &got );
            if (got > 0)
            {
                if (total + got > cap)
                {
                    UINT32 new_cap = (total + got) * 2;
                    BYTE *nb = realloc( buf, new_cap );
                    if (!nb) { IBuffer_Release( res ); hr = E_OUTOFMEMORY; break; }
                    buf = nb;
                    cap = new_cap;
                }
                memcpy( buf + total, ptr, got );
                total += got;
            }
            IBuffer_Release( res );
        }
        if (got == 0) break;
    }

    IBuffer_Release( chunk );
    if (FAILED(hr))
    {
        free( buf );
        return hr;
    }
    *out_data = buf;
    *out_len = total;
    return S_OK;
}

static HRESULT append_bytes( BYTE **buf, UINT32 *len, UINT32 *cap, const void *src, UINT32 slen )
{
    if (!slen) return S_OK;
    if (*len + slen > *cap)
    {
        UINT32 new_cap = (*len + slen) * 2;
        BYTE *nb = realloc( *buf, new_cap );
        if (!nb) return E_OUTOFMEMORY;
        *buf = nb;
        *cap = new_cap;
    }
    memcpy( *buf + *len, src, slen );
    *len += slen;
    return S_OK;
}

static HRESULT content_ensure_buffered_locked( struct http_content *impl )
{
    if (impl->buffered) return S_OK;

    if (impl->kind == CONTENT_KIND_STREAM && impl->stream)
    {
        HRESULT hr = read_input_stream_sync( impl->stream, &impl->data, &impl->len );
        if (SUCCEEDED(hr)) impl->buffered = TRUE;
        return hr;
    }

    if (impl->kind == CONTENT_KIND_MULTIPART || impl->kind == CONTENT_KIND_MULTIPART_FORM)
    {
        BYTE *out = NULL;
        UINT32 len = 0, cap = 0;
        char b_utf8[256];
        int blen;
        struct multipart_part *p;
        HRESULT hr = S_OK;

        blen = WideCharToMultiByte( CP_UTF8, 0, impl->boundary, -1, b_utf8, sizeof(b_utf8) - 1, NULL, NULL );
        if (blen <= 0) return E_FAIL;
        blen--; /* strip NUL */

        LIST_FOR_EACH_ENTRY( p, &impl->parts, struct multipart_part, entry )
        {
            IHttpContentHeaderCollection *ph = NULL;
            WCHAR *raw_h = NULL;
            BYTE *pdata = NULL;
            UINT32 plen = 0;

            if (FAILED(hr = append_bytes( &out, &len, &cap, "--", 2 )) ||
                FAILED(hr = append_bytes( &out, &len, &cap, b_utf8, (UINT32)blen )) ||
                FAILED(hr = append_bytes( &out, &len, &cap, "\r\n", 2 )))
                break;

            if (SUCCEEDED(IHttpContent_get_Headers( p->content, &ph )) && ph)
            {
                if (SUCCEEDED(http_headers_serialize_raw( (IInspectable *)ph, &raw_h )) && raw_h && *raw_h)
                {
                    int hlen = WideCharToMultiByte( CP_UTF8, 0, raw_h, -1, NULL, 0, NULL, NULL );
                    if (hlen > 1)
                    {
                        char *hutf8 = malloc( (size_t)hlen );
                        if (hutf8)
                        {
                            WideCharToMultiByte( CP_UTF8, 0, raw_h, -1, hutf8, hlen, NULL, NULL );
                            hr = append_bytes( &out, &len, &cap, hutf8, (UINT32)(hlen - 1) );
                            free( hutf8 );
                        }
                    }
                    free( raw_h );
                }
                IHttpContentHeaderCollection_Release( ph );
                if (FAILED(hr)) break;
            }

            if (FAILED(hr = append_bytes( &out, &len, &cap, "\r\n", 2 ))) break;
            if (SUCCEEDED(http_content_read_all_bytes( p->content, &pdata, &plen )))
            {
                hr = append_bytes( &out, &len, &cap, pdata, plen );
                free( pdata );
                if (FAILED(hr)) break;
            }
            if (FAILED(hr = append_bytes( &out, &len, &cap, "\r\n", 2 ))) break;
        }

        if (SUCCEEDED(hr))
        {
            hr = append_bytes( &out, &len, &cap, "--", 2 );
            if (SUCCEEDED(hr)) hr = append_bytes( &out, &len, &cap, b_utf8, (UINT32)blen );
            if (SUCCEEDED(hr)) hr = append_bytes( &out, &len, &cap, "--\r\n", 4 );
        }

        if (FAILED(hr)) { free( out ); return hr; }
        free( impl->data );
        impl->data = out;
        impl->len = len;
        impl->buffered = TRUE;
        return S_OK;
    }

    impl->buffered = TRUE;
    return S_OK;
}

static HRESULT WINAPI http_content_QueryInterface( IHttpContent *iface, REFIID iid, void **out )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpContent ))
    {
        *out = &impl->IHttpContent_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        IClosable_AddRef( &impl->IClosable_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IStringable ))
    {
        *out = &impl->IStringable_iface;
        IStringable_AddRef( &impl->IStringable_iface );
        return S_OK;
    }
    if (impl->kind == CONTENT_KIND_MULTIPART && IsEqualGUID( iid, &IID_IHttpMultipartContent ))
    {
        *out = &impl->IHttpMultipartContent_iface;
        IHttpMultipartContent_AddRef( &impl->IHttpMultipartContent_iface );
        return S_OK;
    }
    if (impl->kind == CONTENT_KIND_MULTIPART_FORM && IsEqualGUID( iid, &IID_IHttpMultipartFormDataContent ))
    {
        *out = &impl->IHttpMultipartFormDataContent_iface;
        IHttpMultipartFormDataContent_AddRef( &impl->IHttpMultipartFormDataContent_iface );
        return S_OK;
    }
    if ((impl->kind == CONTENT_KIND_MULTIPART || impl->kind == CONTENT_KIND_MULTIPART_FORM) &&
        IsEqualGUID( iid, &IID_IIterable_IHttpContent ))
    {
        *out = &impl->IIterable_IHttpContent_iface;
        IIterable_IHttpContent_AddRef( &impl->IIterable_IHttpContent_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpContent_iface, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_content_AddRef( IHttpContent *iface )
{
    return InterlockedIncrement( &impl_from_IHttpContent( iface )->ref );
}

static ULONG WINAPI http_content_Release( IHttpContent *iface )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct multipart_part *p, *next;
        LIST_FOR_EACH_ENTRY_SAFE( p, next, &impl->parts, struct multipart_part, entry )
        {
            list_remove( &p->entry );
            IHttpContent_Release( p->content );
            free( p );
        }
        if (impl->headers) IHttpContentHeaderCollection_Release( impl->headers );
        if (impl->stream) IInputStream_Release( impl->stream );
        free( impl->data );
        free( impl->boundary );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI http_content_GetIids( IHttpContent *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpContent, IID_IClosable, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI http_content_GetRuntimeClassName( IHttpContent *iface, HSTRING *name )
{
    return http_make_hstring( impl_from_IHttpContent( iface )->class_name, name );
}

static HRESULT WINAPI http_content_GetTrustLevel( IHttpContent *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI http_content_get_Headers( IHttpContent *iface, IHttpContentHeaderCollection **val )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    if (!val) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *val = NULL; return RO_E_CLOSED; }
    *val = impl->headers;
    IHttpContentHeaderCollection_AddRef( *val );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_content_BufferAllAsync( IHttpContent *iface,
        IAsyncOperationWithProgress_UINT64_UINT64 **op )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    UINT64 len = 0;
    HRESULT hr;

    if (!op) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else
    {
        hr = content_ensure_buffered_locked( impl );
        if (SUCCEEDED(hr)) len = impl->len;
    }
    LeaveCriticalSection( &impl->cs );
    return http_async_create_completed_uint64( &IID_IAsyncOperationWithProgress_UINT64_UINT64,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt64, UInt64>",
            HTTP_ASYNC_PROG_UINT64, hr, len, (void **)op );
}

static HRESULT WINAPI http_content_ReadAsBufferAsync( IHttpContent *iface,
        IAsyncOperationWithProgress_IBuffer_UINT64 **op )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    IBuffer *buf = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else
    {
        hr = content_ensure_buffered_locked( impl );
        if (SUCCEEDED(hr))
            hr = http_buffer_create( impl->data, impl->len, &buf );
    }
    LeaveCriticalSection( &impl->cs );

    hr = http_async_create_completed_iface( &IID_IAsyncOperationWithProgress_IBuffer_UINT64,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IBuffer, UInt64>",
            HTTP_ASYNC_PROG_UINT64, hr, (IUnknown *)buf, (void **)op );
    if (buf) IBuffer_Release( buf );
    return hr;
}

static HRESULT WINAPI http_content_ReadAsInputStreamAsync( IHttpContent *iface,
        IAsyncOperationWithProgress_IInputStream_UINT64 **op )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    IInputStream *stream = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else
    {
        hr = content_ensure_buffered_locked( impl );
        if (SUCCEEDED(hr))
            hr = http_input_stream_create( impl->data, impl->len, &stream );
    }
    LeaveCriticalSection( &impl->cs );

    hr = http_async_create_completed_iface( &IID_IAsyncOperationWithProgress_IInputStream_UINT64,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<Windows.Storage.Streams.IInputStream, UInt64>",
            HTTP_ASYNC_PROG_UINT64, hr, (IUnknown *)stream, (void **)op );
    if (stream) IInputStream_Release( stream );
    return hr;
}

static HRESULT WINAPI http_content_ReadAsStringAsync( IHttpContent *iface,
        IAsyncOperationWithProgress_HSTRING_UINT64 **op )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    HSTRING str = NULL, hcharset = NULL;
    IHttpMediaTypeHeaderValue *ct = NULL;
    const WCHAR *charset = NULL;
    HRESULT hr;

    if (!op) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else
    {
        hr = content_ensure_buffered_locked( impl );
        if (SUCCEEDED(hr))
        {
            if (SUCCEEDED(IHttpContentHeaderCollection_get_ContentType( impl->headers, &ct )) && ct)
            {
                if (SUCCEEDED(IHttpMediaTypeHeaderValue_get_CharSet( ct, &hcharset )) && hcharset)
                    charset = WindowsGetStringRawBuffer( hcharset, NULL );
                IHttpMediaTypeHeaderValue_Release( ct );
            }
            hr = http_bytes_to_hstring( impl->data, impl->len, charset, &str );
            WindowsDeleteString( hcharset );
        }
    }
    LeaveCriticalSection( &impl->cs );

    hr = http_async_create_completed_hstring( &IID_IAsyncOperationWithProgress_HSTRING_UINT64,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<String, UInt64>",
            HTTP_ASYNC_PROG_UINT64, hr, str, (void **)op );
    WindowsDeleteString( str );
    return hr;
}

static HRESULT WINAPI http_content_TryComputeLength( IHttpContent *iface, UINT64 *length, boolean *succeeded )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    if (!length || !succeeded) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return RO_E_CLOSED; }
    if (impl->kind == CONTENT_KIND_STREAM && !impl->buffered)
    {
        *length = 0;
        *succeeded = FALSE;
    }
    else if (impl->kind == CONTENT_KIND_MULTIPART || impl->kind == CONTENT_KIND_MULTIPART_FORM)
    {
        if (SUCCEEDED(content_ensure_buffered_locked( impl )))
        {
            *length = impl->len;
            *succeeded = TRUE;
        }
        else { *length = 0; *succeeded = FALSE; }
    }
    else
    {
        *length = impl->len;
        *succeeded = TRUE;
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI http_content_WriteToStreamAsync( IHttpContent *iface, IOutputStream *output,
        IAsyncOperationWithProgress_UINT64_UINT64 **op )
{
    struct http_content *impl = impl_from_IHttpContent( iface );
    IBuffer *buf = NULL;
    UINT64 written = 0;
    HRESULT hr;

    if (!output || !op) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) hr = RO_E_CLOSED;
    else
    {
        hr = content_ensure_buffered_locked( impl );
        if (SUCCEEDED(hr))
            hr = http_buffer_create( impl->data, impl->len, &buf );
    }
    LeaveCriticalSection( &impl->cs );

    if (SUCCEEDED(hr) && buf)
    {
        IAsyncOperationWithProgress_UINT32_UINT32 *wop = NULL;
        hr = IOutputStream_WriteAsync( output, buf, &wop );
        if (SUCCEEDED(hr) && wop)
        {
            IAsyncInfo *info = NULL;
            UINT32 w = 0;
            if (SUCCEEDED(IAsyncOperationWithProgress_UINT32_UINT32_QueryInterface( wop, &IID_IAsyncInfo, (void **)&info )))
            {
                AsyncStatus st = Started;
                while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started) Sleep( 1 );
                IAsyncInfo_Release( info );
            }
            if (SUCCEEDED(hr = IAsyncOperationWithProgress_UINT32_UINT32_GetResults( wop, &w )))
                written = w;
            IAsyncOperationWithProgress_UINT32_UINT32_Release( wop );
        }
        IBuffer_Release( buf );
    }

    return http_async_create_completed_uint64( &IID_IAsyncOperationWithProgress_UINT64_UINT64,
            L"Windows.Foundation.IAsyncOperationWithProgress`2<UInt64, UInt64>",
            HTTP_ASYNC_PROG_UINT64, hr, written, (void **)op );
}

static const IHttpContentVtbl http_content_vtbl =
{
    http_content_QueryInterface,
    http_content_AddRef,
    http_content_Release,
    http_content_GetIids,
    http_content_GetRuntimeClassName,
    http_content_GetTrustLevel,
    http_content_get_Headers,
    http_content_BufferAllAsync,
    http_content_ReadAsBufferAsync,
    http_content_ReadAsInputStreamAsync,
    http_content_ReadAsStringAsync,
    http_content_TryComputeLength,
    http_content_WriteToStreamAsync,
};

DEFINE_IINSPECTABLE_( http_content_closable, IClosable, struct http_content,
        impl_from_content_closable, IClosable_iface, &impl->IHttpContent_iface )

static HRESULT WINAPI http_content_closable_Close( IClosable *iface )
{
    struct http_content *impl = impl_from_content_closable( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IClosableVtbl http_content_closable_vtbl =
{
    http_content_closable_QueryInterface,
    http_content_closable_AddRef,
    http_content_closable_Release,
    http_content_closable_GetIids,
    http_content_closable_GetRuntimeClassName,
    http_content_closable_GetTrustLevel,
    http_content_closable_Close,
};

DEFINE_IINSPECTABLE( http_content_str, IStringable, struct http_content, IHttpContent_iface )

static HRESULT WINAPI http_content_str_ToString( IStringable *iface, HSTRING *out )
{
    struct http_content *impl = impl_from_IStringable( iface );
    return http_make_hstring( impl->class_name, out );
}

static const IStringableVtbl http_content_str_vtbl =
{
    http_content_str_QueryInterface,
    http_content_str_AddRef,
    http_content_str_Release,
    http_content_str_GetIids,
    http_content_str_GetRuntimeClassName,
    http_content_str_GetTrustLevel,
    http_content_str_ToString,
};

/* Multipart interfaces on http_content */
DEFINE_IINSPECTABLE( http_mp, IHttpMultipartContent, struct http_content, IHttpContent_iface )

static HRESULT WINAPI http_mp_Add( IHttpMultipartContent *iface, IHttpContent *content )
{
    struct http_content *impl = impl_from_IHttpMultipartContent( iface );
    struct multipart_part *p;
    if (!content) return E_INVALIDARG;
    if (!(p = malloc( sizeof(*p) ))) return E_OUTOFMEMORY;
    p->content = content;
    IHttpContent_AddRef( content );
    EnterCriticalSection( &impl->cs );
    list_add_tail( &impl->parts, &p->entry );
    impl->buffered = FALSE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IHttpMultipartContentVtbl http_mp_vtbl =
{
    http_mp_QueryInterface,
    http_mp_AddRef,
    http_mp_Release,
    http_mp_GetIids,
    http_mp_GetRuntimeClassName,
    http_mp_GetTrustLevel,
    http_mp_Add,
};

DEFINE_IINSPECTABLE( http_mp_form, IHttpMultipartFormDataContent, struct http_content, IHttpContent_iface )

static HRESULT WINAPI http_mp_form_Add( IHttpMultipartFormDataContent *iface, IHttpContent *content )
{
    return http_mp_Add( &impl_from_IHttpMultipartFormDataContent( iface )->IHttpMultipartContent_iface, content );
}

static HRESULT WINAPI http_mp_form_AddWithNameAndFileName( IHttpMultipartFormDataContent *iface,
        IHttpContent *content, HSTRING name, HSTRING filename )
{
    IHttpContentHeaderCollection *hdrs = NULL;
    IHttpContentDispositionHeaderValue *disp = NULL;
    IHttpContentDispositionHeaderValueFactory *df = NULL;
    HSTRING h_fd = NULL;

    if (!content) return E_INVALIDARG;
    if (SUCCEEDED(IHttpContent_get_Headers( content, &hdrs )) && hdrs)
    {
        if (SUCCEEDED(IActivationFactory_QueryInterface( http_content_disposition_header_factory,
                &IID_IHttpContentDispositionHeaderValueFactory, (void **)&df )))
        {
            http_make_hstring( L"form-data", &h_fd );
            if (SUCCEEDED(IHttpContentDispositionHeaderValueFactory_Create( df, h_fd, &disp )))
            {
                if (name) IHttpContentDispositionHeaderValue_put_Name( disp, name );
                if (filename) IHttpContentDispositionHeaderValue_put_FileName( disp, filename );
                IHttpContentHeaderCollection_put_ContentDisposition( hdrs, disp );
                IHttpContentDispositionHeaderValue_Release( disp );
            }
            WindowsDeleteString( h_fd );
            IHttpContentDispositionHeaderValueFactory_Release( df );
        }
        IHttpContentHeaderCollection_Release( hdrs );
    }
    return http_mp_Add( &impl_from_IHttpMultipartFormDataContent( iface )->IHttpMultipartContent_iface, content );
}

static HRESULT WINAPI http_mp_form_AddWithName( IHttpMultipartFormDataContent *iface,
        IHttpContent *content, HSTRING name )
{
    return http_mp_form_AddWithNameAndFileName( iface, content, name, NULL );
}

static const IHttpMultipartFormDataContentVtbl http_mp_form_vtbl =
{
    http_mp_form_QueryInterface,
    http_mp_form_AddRef,
    http_mp_form_Release,
    http_mp_form_GetIids,
    http_mp_form_GetRuntimeClassName,
    http_mp_form_GetTrustLevel,
    http_mp_form_Add,
    http_mp_form_AddWithName,
    http_mp_form_AddWithNameAndFileName,
};

/* IIterator<IHttpContent*> for multipart */
struct mp_iterator
{
    IIterator_IHttpContent IIterator_iface;
    IUnknown *ftm;
    LONG ref;
    IHttpContent **items;
    UINT32 count;
    UINT32 index;
};

static inline struct mp_iterator *impl_from_mp_iter( IIterator_IHttpContent *iface )
{
    return CONTAINING_RECORD( iface, struct mp_iterator, IIterator_iface );
}

static HRESULT WINAPI mp_iter_QueryInterface( IIterator_IHttpContent *iface, REFIID iid, void **out )
{
    struct mp_iterator *impl = impl_from_mp_iter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_IHttpContent ))
    {
        *out = &impl->IIterator_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IIterator_iface, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI mp_iter_AddRef( IIterator_IHttpContent *iface ) { return InterlockedIncrement( &impl_from_mp_iter( iface )->ref ); }
static ULONG WINAPI mp_iter_Release( IIterator_IHttpContent *iface )
{
    struct mp_iterator *impl = impl_from_mp_iter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IHttpContent_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI mp_iter_GetIids( IIterator_IHttpContent *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IIterator_IHttpContent };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI mp_iter_GetRuntimeClassName( IIterator_IHttpContent *iface, HSTRING *name )
{
    return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<Windows.Web.Http.IHttpContent>", name );
}
static HRESULT WINAPI mp_iter_GetTrustLevel( IIterator_IHttpContent *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI mp_iter_get_Current( IIterator_IHttpContent *iface, IHttpContent **val )
{
    struct mp_iterator *impl = impl_from_mp_iter( iface );
    if (!val) return E_POINTER;
    if (impl->index >= impl->count) { *val = NULL; return E_BOUNDS; }
    *val = impl->items[impl->index];
    IHttpContent_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI mp_iter_get_HasCurrent( IIterator_IHttpContent *iface, boolean *val )
{
    struct mp_iterator *impl = impl_from_mp_iter( iface );
    if (!val) return E_POINTER;
    *val = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI mp_iter_MoveNext( IIterator_IHttpContent *iface, boolean *val )
{
    struct mp_iterator *impl = impl_from_mp_iter( iface );
    if (!val) return E_POINTER;
    if (impl->index < impl->count) impl->index++;
    *val = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI mp_iter_GetMany( IIterator_IHttpContent *iface, UINT32 cap, IHttpContent **items, UINT32 *actual )
{
    struct mp_iterator *impl = impl_from_mp_iter( iface );
    UINT32 n = 0;
    if (!actual) return E_POINTER;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        IHttpContent_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}

static const IIterator_IHttpContentVtbl mp_iter_vtbl =
{
    mp_iter_QueryInterface,
    mp_iter_AddRef,
    mp_iter_Release,
    mp_iter_GetIids,
    mp_iter_GetRuntimeClassName,
    mp_iter_GetTrustLevel,
    mp_iter_get_Current,
    mp_iter_get_HasCurrent,
    mp_iter_MoveNext,
    mp_iter_GetMany,
};

DEFINE_IINSPECTABLE( http_mp_iter, IIterable_IHttpContent, struct http_content, IHttpContent_iface )

static HRESULT WINAPI http_mp_iter_First( IIterable_IHttpContent *iface, IIterator_IHttpContent **first )
{
    struct http_content *impl = impl_from_IIterable_IHttpContent( iface );
    struct mp_iterator *it;
    struct multipart_part *p;
    UINT32 count = 0;

    if (!first) return E_POINTER;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &mp_iter_vtbl;
    it->ref = 1;

    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( p, &impl->parts, struct multipart_part, entry ) count++;
    if (count)
    {
        it->items = malloc( count * sizeof(*it->items) );
        if (it->items)
        {
            LIST_FOR_EACH_ENTRY( p, &impl->parts, struct multipart_part, entry )
            {
                it->items[it->count++] = p->content;
                IHttpContent_AddRef( p->content );
            }
        }
    }
    LeaveCriticalSection( &impl->cs );

    *first = &it->IIterator_iface;
    return S_OK;
}

static const IIterable_IHttpContentVtbl http_mp_iter_vtbl =
{
    http_mp_iter_QueryInterface,
    http_mp_iter_AddRef,
    http_mp_iter_Release,
    http_mp_iter_GetIids,
    http_mp_iter_GetRuntimeClassName,
    http_mp_iter_GetTrustLevel,
    http_mp_iter_First,
};

static HRESULT http_content_alloc( enum http_content_kind kind, const WCHAR *class_name, struct http_content **out )
{
    struct http_content *impl;
    HRESULT hr;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpContent_iface.lpVtbl = &http_content_vtbl;
    impl->IClosable_iface.lpVtbl = &http_content_closable_vtbl;
    impl->IStringable_iface.lpVtbl = &http_content_str_vtbl;
    impl->IHttpMultipartContent_iface.lpVtbl = &http_mp_vtbl;
    impl->IHttpMultipartFormDataContent_iface.lpVtbl = &http_mp_form_vtbl;
    impl->IIterable_IHttpContent_iface.lpVtbl = &http_mp_iter_vtbl;
    impl->ref = 1;
    impl->kind = kind;
    impl->class_name = class_name;
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->parts );

    if (FAILED(hr = http_content_headers_create( &impl->headers )))
    {
        DeleteCriticalSection( &impl->cs );
        free( impl );
        return hr;
    }
    *out = impl;
    return S_OK;
}

HRESULT http_bytes_content_create( const BYTE *data, UINT32 len, IHttpContent **out )
{
    struct http_content *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (FAILED(hr = http_content_alloc( CONTENT_KIND_BYTES, RuntimeClass_Windows_Web_Http_HttpBufferContent, &impl )))
        return hr;
    if (len)
    {
        impl->data = malloc( len );
        if (!impl->data) { IHttpContent_Release( &impl->IHttpContent_iface ); return E_OUTOFMEMORY; }
        if (data) memcpy( impl->data, data, len );
        impl->len = len;
    }
    impl->buffered = TRUE;
    *out = &impl->IHttpContent_iface;
    return S_OK;
}

HRESULT http_content_read_all_bytes( IHttpContent *content, BYTE **data, UINT32 *len )
{
    IAsyncOperationWithProgress_IBuffer_UINT64 *op = NULL;
    IAsyncInfo *info = NULL;
    IBuffer *buf = NULL;
    const BYTE *ptr = NULL;
    UINT32 blen = 0;
    HRESULT hr;

    if (!content || !data || !len) return E_INVALIDARG;
    *data = NULL;
    *len = 0;

    if (FAILED(hr = IHttpContent_ReadAsBufferAsync( content, &op ))) return hr;
    if (SUCCEEDED(IAsyncOperationWithProgress_IBuffer_UINT64_QueryInterface( op, &IID_IAsyncInfo, (void **)&info )))
    {
        AsyncStatus st = Started;
        while (SUCCEEDED(IAsyncInfo_get_Status( info, &st )) && st == Started)
            Sleep( 1 );
        IAsyncInfo_Release( info );
    }
    hr = IAsyncOperationWithProgress_IBuffer_UINT64_GetResults( op, &buf );
    IAsyncOperationWithProgress_IBuffer_UINT64_Release( op );
    if (FAILED(hr)) return hr;

    if (buf)
    {
        if (SUCCEEDED(hr = http_buffer_get_bytes( buf, &ptr, &blen )) && blen > 0)
        {
            *data = malloc( blen );
            if (!*data) hr = E_OUTOFMEMORY;
            else { memcpy( *data, ptr, blen ); *len = blen; }
        }
        IBuffer_Release( buf );
    }
    return hr;
}

/* ======================== HttpStringContent ======================== */

static HRESULT set_content_type_header( IHttpContentHeaderCollection *hdrs, const WCHAR *media_type, const WCHAR *charset )
{
    IHttpMediaTypeHeaderValueFactory *mtf = NULL;
    IHttpMediaTypeHeaderValue *mt = NULL;
    HSTRING h_mt = NULL, h_cs = NULL;
    HRESULT hr;

    if (FAILED(hr = IActivationFactory_QueryInterface( http_media_type_header_factory,
            &IID_IHttpMediaTypeHeaderValueFactory, (void **)&mtf )))
        return hr;
    http_make_hstring( media_type, &h_mt );
    hr = IHttpMediaTypeHeaderValueFactory_Create( mtf, h_mt, &mt );
    WindowsDeleteString( h_mt );
    IHttpMediaTypeHeaderValueFactory_Release( mtf );
    if (FAILED(hr)) return hr;

    if (charset && *charset)
    {
        http_make_hstring( charset, &h_cs );
        IHttpMediaTypeHeaderValue_put_CharSet( mt, h_cs );
        WindowsDeleteString( h_cs );
    }
    hr = IHttpContentHeaderCollection_put_ContentType( hdrs, mt );
    IHttpMediaTypeHeaderValue_Release( mt );
    return hr;
}

struct string_content_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpStringContentFactory IHttpStringContentFactory_iface;
};

static inline struct string_content_factory_impl *impl_from_sc_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct string_content_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI sc_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct string_content_factory_impl *impl = impl_from_sc_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpStringContentFactory ))
    { *out = &impl->IHttpStringContentFactory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI sc_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI sc_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI sc_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpStringContentFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI sc_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpStringContent, name );
}
static HRESULT WINAPI sc_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI sc_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl sc_af_vtbl =
{
    sc_af_QueryInterface, sc_af_AddRef, sc_af_Release, sc_af_GetIids,
    sc_af_GetRuntimeClassName, sc_af_GetTrustLevel, sc_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( sc_factory, IHttpStringContentFactory, struct string_content_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI sc_factory_CreateFromStringWithEncodingAndMediaType(
        IHttpStringContentFactory *iface, HSTRING content, UnicodeEncoding encoding,
        HSTRING media_type, IHttpContent **out )
{
    struct http_content *impl;
    UINT32 slen = 0;
    const WCHAR *str;
    const WCHAR *mt, *charset;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (FAILED(hr = http_content_alloc( CONTENT_KIND_STRING, RuntimeClass_Windows_Web_Http_HttpStringContent, &impl )))
        return hr;

    str = WindowsGetStringRawBuffer( content, &slen );
    if (encoding == UnicodeEncoding_Utf16LE)
    {
        charset = L"utf-16";
        if (slen)
        {
            impl->len = slen * sizeof(WCHAR);
            impl->data = malloc( impl->len );
            if (!impl->data) { IHttpContent_Release( &impl->IHttpContent_iface ); return E_OUTOFMEMORY; }
            memcpy( impl->data, str, impl->len );
        }
    }
    else if (encoding == UnicodeEncoding_Utf16BE)
    {
        UINT32 i;
        charset = L"utf-16be";
        if (slen)
        {
            impl->len = slen * 2;
            impl->data = malloc( impl->len );
            if (!impl->data) { IHttpContent_Release( &impl->IHttpContent_iface ); return E_OUTOFMEMORY; }
            for (i = 0; i < slen; i++)
            {
                impl->data[i * 2] = (BYTE)(str[i] >> 8);
                impl->data[i * 2 + 1] = (BYTE)(str[i] & 0xFF);
            }
        }
    }
    else
    {
        charset = L"utf-8";
        if (slen)
        {
            int blen = WideCharToMultiByte( CP_UTF8, 0, str, (int)slen, NULL, 0, NULL, NULL );
            if (blen > 0)
            {
                impl->data = malloc( (size_t)blen );
                if (!impl->data) { IHttpContent_Release( &impl->IHttpContent_iface ); return E_OUTOFMEMORY; }
                WideCharToMultiByte( CP_UTF8, 0, str, (int)slen, (char *)impl->data, blen, NULL, NULL );
                impl->len = (UINT32)blen;
            }
        }
    }

    impl->buffered = TRUE;
    mt = (media_type && WindowsGetStringLen( media_type )) ? WindowsGetStringRawBuffer( media_type, NULL ) : L"text/plain";
    set_content_type_header( impl->headers, mt, charset );
    *out = &impl->IHttpContent_iface;
    return S_OK;
}

static HRESULT WINAPI sc_factory_CreateFromStringWithEncoding( IHttpStringContentFactory *iface,
        HSTRING content, UnicodeEncoding encoding, IHttpContent **out )
{
    return sc_factory_CreateFromStringWithEncodingAndMediaType( iface, content, encoding, NULL, out );
}

static HRESULT WINAPI sc_factory_CreateFromString( IHttpStringContentFactory *iface,
        HSTRING content, IHttpContent **out )
{
    return sc_factory_CreateFromStringWithEncodingAndMediaType( iface, content, UnicodeEncoding_Utf8, NULL, out );
}

static const IHttpStringContentFactoryVtbl sc_factory_vtbl =
{
    sc_factory_QueryInterface,
    sc_factory_AddRef,
    sc_factory_Release,
    sc_factory_GetIids,
    sc_factory_GetRuntimeClassName,
    sc_factory_GetTrustLevel,
    sc_factory_CreateFromString,
    sc_factory_CreateFromStringWithEncoding,
    sc_factory_CreateFromStringWithEncodingAndMediaType,
};

static struct string_content_factory_impl sc_factory_singleton =
{
    { &sc_af_vtbl },
    { &sc_factory_vtbl },
};
IActivationFactory *http_string_content_factory = &sc_factory_singleton.IActivationFactory_iface;

/* ======================== HttpFormUrlEncodedContent ======================== */

static HRESULT url_encode_append( BYTE **out, UINT32 *len, UINT32 *cap, HSTRING hstr )
{
    static const char hex[] = "0123456789ABCDEF";
    UINT32 slen = 0;
    const WCHAR *wstr = WindowsGetStringRawBuffer( hstr, &slen );
    int ulen, i;
    char *utf8;
    HRESULT hr = S_OK;

    if (!slen) return S_OK;
    ulen = WideCharToMultiByte( CP_UTF8, 0, wstr, (int)slen, NULL, 0, NULL, NULL );
    if (ulen <= 0) return S_OK;
    utf8 = malloc( (size_t)ulen );
    if (!utf8) return E_OUTOFMEMORY;
    WideCharToMultiByte( CP_UTF8, 0, wstr, (int)slen, utf8, ulen, NULL, NULL );

    for (i = 0; i < ulen && SUCCEEDED(hr); i++)
    {
        unsigned char c = (unsigned char)utf8[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '*')
        {
            hr = append_bytes( out, len, cap, &c, 1 );
        }
        else if (c == ' ')
        {
            char plus = '+';
            hr = append_bytes( out, len, cap, &plus, 1 );
        }
        else
        {
            char enc[3];
            enc[0] = '%';
            enc[1] = hex[c >> 4];
            enc[2] = hex[c & 0xF];
            hr = append_bytes( out, len, cap, enc, 3 );
        }
    }
    free( utf8 );
    return hr;
}

struct form_content_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpFormUrlEncodedContentFactory IHttpFormUrlEncodedContentFactory_iface;
};

static inline struct form_content_factory_impl *impl_from_fc_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct form_content_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI fc_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct form_content_factory_impl *impl = impl_from_fc_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpFormUrlEncodedContentFactory ))
    { *out = &impl->IHttpFormUrlEncodedContentFactory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI fc_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI fc_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI fc_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpFormUrlEncodedContentFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI fc_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpFormUrlEncodedContent, name );
}
static HRESULT WINAPI fc_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI fc_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl fc_af_vtbl =
{
    fc_af_QueryInterface, fc_af_AddRef, fc_af_Release, fc_af_GetIids,
    fc_af_GetRuntimeClassName, fc_af_GetTrustLevel, fc_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( fc_factory, IHttpFormUrlEncodedContentFactory, struct form_content_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI fc_factory_Create( IHttpFormUrlEncodedContentFactory *iface,
        IIterable_IKeyValuePair_HSTRING_HSTRING *content, IHttpContent **out )
{
    struct http_content *impl;
    IIterator_IKeyValuePair_HSTRING_HSTRING *it = NULL;
    boolean has = FALSE;
    BYTE *data = NULL;
    UINT32 len = 0, cap = 0;
    BOOL first = TRUE;
    HRESULT hr;

    if (!content || !out) return E_INVALIDARG;
    *out = NULL;

    if (FAILED(hr = IIterable_IKeyValuePair_HSTRING_HSTRING_First( content, &it ))) return hr;
    while (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_HasCurrent( it, &has )) && has)
    {
        IKeyValuePair_HSTRING_HSTRING *kvp = NULL;
        if (SUCCEEDED(IIterator_IKeyValuePair_HSTRING_HSTRING_get_Current( it, &kvp )) && kvp)
        {
            HSTRING k = NULL, v = NULL;
            IKeyValuePair_HSTRING_HSTRING_get_Key( kvp, &k );
            IKeyValuePair_HSTRING_HSTRING_get_Value( kvp, &v );
            if (!first) hr = append_bytes( &data, &len, &cap, "&", 1 );
            first = FALSE;
            if (SUCCEEDED(hr)) hr = url_encode_append( &data, &len, &cap, k );
            if (SUCCEEDED(hr)) hr = append_bytes( &data, &len, &cap, "=", 1 );
            if (SUCCEEDED(hr)) hr = url_encode_append( &data, &len, &cap, v );
            WindowsDeleteString( k );
            WindowsDeleteString( v );
            IKeyValuePair_HSTRING_HSTRING_Release( kvp );
        }
        if (FAILED(hr)) break;
        IIterator_IKeyValuePair_HSTRING_HSTRING_MoveNext( it, &has );
    }
    IIterator_IKeyValuePair_HSTRING_HSTRING_Release( it );
    if (FAILED(hr)) { free( data ); return hr; }

    if (FAILED(hr = http_content_alloc( CONTENT_KIND_FORM, RuntimeClass_Windows_Web_Http_HttpFormUrlEncodedContent, &impl )))
    {
        free( data );
        return hr;
    }
    impl->data = data;
    impl->len = len;
    impl->buffered = TRUE;
    set_content_type_header( impl->headers, L"application/x-www-form-urlencoded", NULL );
    *out = &impl->IHttpContent_iface;
    return S_OK;
}

static const IHttpFormUrlEncodedContentFactoryVtbl fc_factory_vtbl =
{
    fc_factory_QueryInterface, fc_factory_AddRef, fc_factory_Release,
    fc_factory_GetIids, fc_factory_GetRuntimeClassName, fc_factory_GetTrustLevel,
    fc_factory_Create,
};

static struct form_content_factory_impl fc_factory_singleton =
{
    { &fc_af_vtbl },
    { &fc_factory_vtbl },
};
IActivationFactory *http_form_urlencoded_content_factory = &fc_factory_singleton.IActivationFactory_iface;

/* ======================== HttpBufferContent ======================== */

struct buffer_content_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpBufferContentFactory IHttpBufferContentFactory_iface;
};

static inline struct buffer_content_factory_impl *impl_from_bc_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct buffer_content_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI bc_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct buffer_content_factory_impl *impl = impl_from_bc_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpBufferContentFactory ))
    { *out = &impl->IHttpBufferContentFactory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI bc_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI bc_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI bc_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpBufferContentFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI bc_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpBufferContent, name );
}
static HRESULT WINAPI bc_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI bc_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl bc_af_vtbl =
{
    bc_af_QueryInterface, bc_af_AddRef, bc_af_Release, bc_af_GetIids,
    bc_af_GetRuntimeClassName, bc_af_GetTrustLevel, bc_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( bc_factory, IHttpBufferContentFactory, struct buffer_content_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI bc_factory_CreateFromBufferWithOffset( IHttpBufferContentFactory *iface,
        IBuffer *content, UINT32 offset, UINT32 count, IHttpContent **out )
{
    const BYTE *ptr = NULL;
    UINT32 len = 0;
    HRESULT hr;

    if (!content || !out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = http_buffer_get_bytes( content, &ptr, &len ))) return hr;
    if (offset > len || count > len - offset) return E_BOUNDS;
    return http_bytes_content_create( ptr + offset, count, out );
}

static HRESULT WINAPI bc_factory_CreateFromBuffer( IHttpBufferContentFactory *iface,
        IBuffer *content, IHttpContent **out )
{
    UINT32 len = 0;
    if (!content || !out) return E_INVALIDARG;
    IBuffer_get_Length( content, &len );
    return bc_factory_CreateFromBufferWithOffset( iface, content, 0, len, out );
}

static const IHttpBufferContentFactoryVtbl bc_factory_vtbl =
{
    bc_factory_QueryInterface, bc_factory_AddRef, bc_factory_Release,
    bc_factory_GetIids, bc_factory_GetRuntimeClassName, bc_factory_GetTrustLevel,
    bc_factory_CreateFromBuffer,
    bc_factory_CreateFromBufferWithOffset,
};

static struct buffer_content_factory_impl bc_factory_singleton =
{
    { &bc_af_vtbl },
    { &bc_factory_vtbl },
};
IActivationFactory *http_buffer_content_factory = &bc_factory_singleton.IActivationFactory_iface;

/* ======================== HttpStreamContent ======================== */

struct stream_content_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpStreamContentFactory IHttpStreamContentFactory_iface;
};

static inline struct stream_content_factory_impl *impl_from_stc_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct stream_content_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI stc_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct stream_content_factory_impl *impl = impl_from_stc_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpStreamContentFactory ))
    { *out = &impl->IHttpStreamContentFactory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI stc_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI stc_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI stc_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpStreamContentFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI stc_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpStreamContent, name );
}
static HRESULT WINAPI stc_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI stc_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    if (inst) *inst = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl stc_af_vtbl =
{
    stc_af_QueryInterface, stc_af_AddRef, stc_af_Release, stc_af_GetIids,
    stc_af_GetRuntimeClassName, stc_af_GetTrustLevel, stc_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( stc_factory, IHttpStreamContentFactory, struct stream_content_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI stc_factory_CreateFromInputStream( IHttpStreamContentFactory *iface,
        IInputStream *content, IHttpContent **out )
{
    struct http_content *impl;
    HRESULT hr;
    if (!content || !out) return E_INVALIDARG;
    *out = NULL;
    if (FAILED(hr = http_content_alloc( CONTENT_KIND_STREAM, RuntimeClass_Windows_Web_Http_HttpStreamContent, &impl )))
        return hr;
    impl->stream = content;
    IInputStream_AddRef( content );
    impl->buffered = FALSE;
    *out = &impl->IHttpContent_iface;
    return S_OK;
}

static const IHttpStreamContentFactoryVtbl stc_factory_vtbl =
{
    stc_factory_QueryInterface, stc_factory_AddRef, stc_factory_Release,
    stc_factory_GetIids, stc_factory_GetRuntimeClassName, stc_factory_GetTrustLevel,
    stc_factory_CreateFromInputStream,
};

static struct stream_content_factory_impl stc_factory_singleton =
{
    { &stc_af_vtbl },
    { &stc_factory_vtbl },
};
IActivationFactory *http_stream_content_factory = &stc_factory_singleton.IActivationFactory_iface;

/* ======================== HttpMultipartContent & HttpMultipartFormDataContent ======================== */

static HRESULT create_multipart_content( enum http_content_kind kind, const WCHAR *class_name,
        const WCHAR *subtype, const WCHAR *boundary, IHttpContent **out )
{
    struct http_content *impl;
    WCHAR default_boundary[64];
    WCHAR mt_buf[128];
    GUID g;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    if (FAILED(hr = http_content_alloc( kind, class_name, &impl ))) return hr;
    if (!boundary || !*boundary)
    {
        CoCreateGuid( &g );
        swprintf( default_boundary, ARRAY_SIZE(default_boundary),
                L"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1],
                g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7] );
        boundary = default_boundary;
    }
    impl->boundary = _wcsdup( boundary );
    swprintf( mt_buf, ARRAY_SIZE(mt_buf), L"multipart/%s", (subtype && *subtype) ? subtype : L"mixed" );
    set_content_type_header( impl->headers, mt_buf, NULL );
    *out = &impl->IHttpContent_iface;
    return S_OK;
}

struct mp_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpMultipartContentFactory IHttpMultipartContentFactory_iface;
};

static inline struct mp_factory_impl *impl_from_mp_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct mp_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI mp_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct mp_factory_impl *impl = impl_from_mp_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpMultipartContentFactory ))
    { *out = &impl->IHttpMultipartContentFactory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI mp_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI mp_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI mp_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpMultipartContentFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI mp_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpMultipartContent, name );
}
static HRESULT WINAPI mp_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI mp_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    IHttpContent *c = NULL;
    HRESULT hr = create_multipart_content( CONTENT_KIND_MULTIPART,
            RuntimeClass_Windows_Web_Http_HttpMultipartContent, L"mixed", NULL, &c );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)c;
    return hr;
}

static const IActivationFactoryVtbl mp_af_vtbl =
{
    mp_af_QueryInterface, mp_af_AddRef, mp_af_Release, mp_af_GetIids,
    mp_af_GetRuntimeClassName, mp_af_GetTrustLevel, mp_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( mp_factory, IHttpMultipartContentFactory, struct mp_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI mp_factory_CreateWithSubtype( IHttpMultipartContentFactory *iface,
        HSTRING subtype, IHttpContent **out )
{
    return create_multipart_content( CONTENT_KIND_MULTIPART,
            RuntimeClass_Windows_Web_Http_HttpMultipartContent,
            WindowsGetStringRawBuffer( subtype, NULL ), NULL, out );
}

static HRESULT WINAPI mp_factory_CreateWithSubtypeAndBoundary( IHttpMultipartContentFactory *iface,
        HSTRING subtype, HSTRING boundary, IHttpContent **out )
{
    return create_multipart_content( CONTENT_KIND_MULTIPART,
            RuntimeClass_Windows_Web_Http_HttpMultipartContent,
            WindowsGetStringRawBuffer( subtype, NULL ),
            WindowsGetStringRawBuffer( boundary, NULL ), out );
}

static const IHttpMultipartContentFactoryVtbl mp_factory_vtbl =
{
    mp_factory_QueryInterface, mp_factory_AddRef, mp_factory_Release,
    mp_factory_GetIids, mp_factory_GetRuntimeClassName, mp_factory_GetTrustLevel,
    mp_factory_CreateWithSubtype, mp_factory_CreateWithSubtypeAndBoundary,
};

static struct mp_factory_impl mp_factory_singleton = { { &mp_af_vtbl }, { &mp_factory_vtbl } };
IActivationFactory *http_multipart_content_factory = &mp_factory_singleton.IActivationFactory_iface;

struct mpf_factory_impl
{
    IActivationFactory IActivationFactory_iface;
    IHttpMultipartFormDataContentFactory IHttpMultipartFormDataContentFactory_iface;
};

static inline struct mpf_factory_impl *impl_from_mpf_af( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct mpf_factory_impl, IActivationFactory_iface );
}

static HRESULT WINAPI mpf_af_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct mpf_factory_impl *impl = impl_from_mpf_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpMultipartFormDataContentFactory ))
    { *out = &impl->IHttpMultipartFormDataContentFactory_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI mpf_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI mpf_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI mpf_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_IHttpMultipartFormDataContentFactory };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI mpf_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpMultipartFormDataContent, name );
}
static HRESULT WINAPI mpf_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI mpf_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    IHttpContent *c = NULL;
    HRESULT hr = create_multipart_content( CONTENT_KIND_MULTIPART_FORM,
            RuntimeClass_Windows_Web_Http_HttpMultipartFormDataContent, L"form-data", NULL, &c );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)c;
    return hr;
}

static const IActivationFactoryVtbl mpf_af_vtbl =
{
    mpf_af_QueryInterface, mpf_af_AddRef, mpf_af_Release, mpf_af_GetIids,
    mpf_af_GetRuntimeClassName, mpf_af_GetTrustLevel, mpf_af_ActivateInstance,
};

DEFINE_IINSPECTABLE( mpf_factory, IHttpMultipartFormDataContentFactory, struct mpf_factory_impl, IActivationFactory_iface )

static HRESULT WINAPI mpf_factory_CreateWithBoundary( IHttpMultipartFormDataContentFactory *iface,
        HSTRING boundary, IHttpContent **out )
{
    return create_multipart_content( CONTENT_KIND_MULTIPART_FORM,
            RuntimeClass_Windows_Web_Http_HttpMultipartFormDataContent,
            L"form-data", WindowsGetStringRawBuffer( boundary, NULL ), out );
}

static const IHttpMultipartFormDataContentFactoryVtbl mpf_factory_vtbl =
{
    mpf_factory_QueryInterface, mpf_factory_AddRef, mpf_factory_Release,
    mpf_factory_GetIids, mpf_factory_GetRuntimeClassName, mpf_factory_GetTrustLevel,
    mpf_factory_CreateWithBoundary,
};

static struct mpf_factory_impl mpf_factory_singleton = { { &mpf_af_vtbl }, { &mpf_factory_vtbl } };
IActivationFactory *http_multipart_form_data_content_factory = &mpf_factory_singleton.IActivationFactory_iface;
