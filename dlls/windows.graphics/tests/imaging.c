/*
 * Unit tests for Windows.Graphics.Imaging in windows.graphics.dll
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

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "winstring.h"
#include "roapi.h"
#include "asyncinfo.h"
#include "wine/test.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Graphics_Imaging
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "initguid.h"
#include "wincodec.h"
#include "robuffer.h"
#include "windows.graphics.imaging.h"

DEFINE_GUID( IID_IReferenceTracker_test, 0x11d3b13a, 0x180e, 0x4789, 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 );

/* Minimal in-memory IRandomAccessStream for testing BitmapEncoder + BitmapDecoder */
struct mem_ras
{
    IRandomAccessStream IRandomAccessStream_iface;
    IInputStream IInputStream_iface;
    IOutputStream IOutputStream_iface;
    LONG ref;
    BYTE *data;
    UINT64 size;
    UINT64 cap;
    UINT64 pos;
};

struct mem_read_op
{
    __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 iface;
    IAsyncInfo info;
    LONG ref;
    IBuffer *res;
};

struct mem_write_op
{
    __FIAsyncOperationWithProgress_2_UINT32_UINT32 iface;
    IAsyncInfo info;
    LONG ref;
    UINT32 written;
};

struct mem_flush_op
{
    __FIAsyncOperation_1_boolean iface;
    IAsyncInfo info;
    LONG ref;
};

static HRESULT WINAPI mro_QI( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, REFIID iid, void **o )
{
    struct mem_read_op *m = CONTAINING_RECORD( i, struct mem_read_op, iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 ))
    { *o = &m->iface; i->lpVtbl->AddRef( i ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo )) { *o = &m->info; IAsyncInfo_AddRef( *o ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mro_AddRef( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i )
{ return InterlockedIncrement( &CONTAINING_RECORD( i, struct mem_read_op, iface )->ref ); }
static ULONG WINAPI mro_Release( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i )
{
    struct mem_read_op *m = CONTAINING_RECORD( i, struct mem_read_op, iface );
    ULONG r = InterlockedDecrement( &m->ref );
    if (!r) { if (m->res) IBuffer_Release( m->res ); free( m ); }
    return r;
}
static HRESULT WINAPI mro_GetIids( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mro_GetRcn( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mro_GetTl( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mro_put_P( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, __FIAsyncOperationProgressHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *h ) { return S_OK; }
static HRESULT WINAPI mro_get_P( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, __FIAsyncOperationProgressHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 **h ) { *h = NULL; return S_OK; }
static HRESULT WINAPI mro_put_C( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *h ) { if (h) h->lpVtbl->Invoke( h, i, Completed ); return S_OK; }
static HRESULT WINAPI mro_get_C( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, __FIAsyncOperationWithProgressCompletedHandler_2_Windows__CStorage__CStreams__CIBuffer_UINT32 **h ) { *h = NULL; return S_OK; }
static HRESULT WINAPI mro_GetResults( __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 *i, IBuffer **r )
{
    struct mem_read_op *m = CONTAINING_RECORD( i, struct mem_read_op, iface );
    *r = m->res; if (*r) IBuffer_AddRef( *r ); return S_OK;
}
static const __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32Vtbl mro_vtbl =
{ mro_QI, mro_AddRef, mro_Release, mro_GetIids, mro_GetRcn, mro_GetTl, mro_put_P, mro_get_P, mro_put_C, mro_get_C, mro_GetResults };

static HRESULT WINAPI mro_info_QI( IAsyncInfo *i, REFIID iid, void **o ) { return mro_QI( &CONTAINING_RECORD( i, struct mem_read_op, info )->iface, iid, o ); }
static ULONG WINAPI mro_info_AddRef( IAsyncInfo *i ) { return mro_AddRef( &CONTAINING_RECORD( i, struct mem_read_op, info )->iface ); }
static ULONG WINAPI mro_info_Release( IAsyncInfo *i ) { return mro_Release( &CONTAINING_RECORD( i, struct mem_read_op, info )->iface ); }
static HRESULT WINAPI mro_info_GetIids( IAsyncInfo *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mro_info_GetRcn( IAsyncInfo *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mro_info_GetTl( IAsyncInfo *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mro_info_Id( IAsyncInfo *i, UINT32 *v ) { *v = 1; return S_OK; }
static HRESULT WINAPI mro_info_Status( IAsyncInfo *i, AsyncStatus *v ) { *v = Completed; return S_OK; }
static HRESULT WINAPI mro_info_Err( IAsyncInfo *i, HRESULT *v ) { *v = S_OK; return S_OK; }
static HRESULT WINAPI mro_info_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI mro_info_Close( IAsyncInfo *i ) { return S_OK; }
static const struct IAsyncInfoVtbl mro_info_vtbl =
{ mro_info_QI, mro_info_AddRef, mro_info_Release, mro_info_GetIids, mro_info_GetRcn, mro_info_GetTl, mro_info_Id, mro_info_Status, mro_info_Err, mro_info_Cancel, mro_info_Close };

static HRESULT WINAPI mwo_QI( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, REFIID iid, void **o )
{
    struct mem_write_op *m = CONTAINING_RECORD( i, struct mem_write_op, iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperationWithProgress_2_UINT32_UINT32 ))
    { *o = &m->iface; i->lpVtbl->AddRef( i ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo )) { *o = &m->info; IAsyncInfo_AddRef( *o ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mwo_AddRef( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i )
{ return InterlockedIncrement( &CONTAINING_RECORD( i, struct mem_write_op, iface )->ref ); }
static ULONG WINAPI mwo_Release( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i )
{
    struct mem_write_op *m = CONTAINING_RECORD( i, struct mem_write_op, iface );
    ULONG r = InterlockedDecrement( &m->ref );
    if (!r) free( m );
    return r;
}
static HRESULT WINAPI mwo_GetIids( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mwo_GetRcn( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mwo_GetTl( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mwo_put_P( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, __FIAsyncOperationProgressHandler_2_UINT32_UINT32 *h ) { return S_OK; }
static HRESULT WINAPI mwo_get_P( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, __FIAsyncOperationProgressHandler_2_UINT32_UINT32 **h ) { *h = NULL; return S_OK; }
static HRESULT WINAPI mwo_put_C( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 *h ) { if (h) h->lpVtbl->Invoke( h, i, Completed ); return S_OK; }
static HRESULT WINAPI mwo_get_C( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, __FIAsyncOperationWithProgressCompletedHandler_2_UINT32_UINT32 **h ) { *h = NULL; return S_OK; }
static HRESULT WINAPI mwo_GetResults( __FIAsyncOperationWithProgress_2_UINT32_UINT32 *i, UINT32 *r )
{ *r = CONTAINING_RECORD( i, struct mem_write_op, iface )->written; return S_OK; }
static const __FIAsyncOperationWithProgress_2_UINT32_UINT32Vtbl mwo_vtbl =
{ mwo_QI, mwo_AddRef, mwo_Release, mwo_GetIids, mwo_GetRcn, mwo_GetTl, mwo_put_P, mwo_get_P, mwo_put_C, mwo_get_C, mwo_GetResults };

static HRESULT WINAPI mwo_info_QI( IAsyncInfo *i, REFIID iid, void **o ) { return mwo_QI( &CONTAINING_RECORD( i, struct mem_write_op, info )->iface, iid, o ); }
static ULONG WINAPI mwo_info_AddRef( IAsyncInfo *i ) { return mwo_AddRef( &CONTAINING_RECORD( i, struct mem_write_op, info )->iface ); }
static ULONG WINAPI mwo_info_Release( IAsyncInfo *i ) { return mwo_Release( &CONTAINING_RECORD( i, struct mem_write_op, info )->iface ); }
static const struct IAsyncInfoVtbl mwo_info_vtbl =
{ mwo_info_QI, mwo_info_AddRef, mwo_info_Release, mro_info_GetIids, mro_info_GetRcn, mro_info_GetTl, mro_info_Id, mro_info_Status, mro_info_Err, mro_info_Cancel, mro_info_Close };

static HRESULT WINAPI mfo_QI( __FIAsyncOperation_1_boolean *i, REFIID iid, void **o )
{
    struct mem_flush_op *m = CONTAINING_RECORD( i, struct mem_flush_op, iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID___FIAsyncOperation_1_boolean ))
    { *o = &m->iface; i->lpVtbl->AddRef( i ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IAsyncInfo )) { *o = &m->info; IAsyncInfo_AddRef( *o ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mfo_AddRef( __FIAsyncOperation_1_boolean *i )
{ return InterlockedIncrement( &CONTAINING_RECORD( i, struct mem_flush_op, iface )->ref ); }
static ULONG WINAPI mfo_Release( __FIAsyncOperation_1_boolean *i )
{
    struct mem_flush_op *m = CONTAINING_RECORD( i, struct mem_flush_op, iface );
    ULONG r = InterlockedDecrement( &m->ref );
    if (!r) free( m );
    return r;
}
static HRESULT WINAPI mfo_GetIids( __FIAsyncOperation_1_boolean *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mfo_GetRcn( __FIAsyncOperation_1_boolean *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mfo_GetTl( __FIAsyncOperation_1_boolean *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mfo_put_C( __FIAsyncOperation_1_boolean *i, __FIAsyncOperationCompletedHandler_1_boolean *h ) { if (h) h->lpVtbl->Invoke( h, i, Completed ); return S_OK; }
static HRESULT WINAPI mfo_get_C( __FIAsyncOperation_1_boolean *i, __FIAsyncOperationCompletedHandler_1_boolean **h ) { *h = NULL; return S_OK; }
static HRESULT WINAPI mfo_GetResults( __FIAsyncOperation_1_boolean *i, boolean *r ) { *r = TRUE; return S_OK; }
static const __FIAsyncOperation_1_booleanVtbl mfo_vtbl =
{ mfo_QI, mfo_AddRef, mfo_Release, mfo_GetIids, mfo_GetRcn, mfo_GetTl, mfo_put_C, mfo_get_C, mfo_GetResults };
static HRESULT WINAPI mfo_info_QI( IAsyncInfo *i, REFIID iid, void **o ) { return mfo_QI( &CONTAINING_RECORD( i, struct mem_flush_op, info )->iface, iid, o ); }
static ULONG WINAPI mfo_info_AddRef( IAsyncInfo *i ) { return mfo_AddRef( &CONTAINING_RECORD( i, struct mem_flush_op, info )->iface ); }
static ULONG WINAPI mfo_info_Release( IAsyncInfo *i ) { return mfo_Release( &CONTAINING_RECORD( i, struct mem_flush_op, info )->iface ); }
static const struct IAsyncInfoVtbl mfo_info_vtbl =
{ mfo_info_QI, mfo_info_AddRef, mfo_info_Release, mro_info_GetIids, mro_info_GetRcn, mro_info_GetTl, mro_info_Id, mro_info_Status, mro_info_Err, mro_info_Cancel, mro_info_Close };

static inline struct mem_ras *mras_from_ras( IRandomAccessStream *i ) { return CONTAINING_RECORD( i, struct mem_ras, IRandomAccessStream_iface ); }
static inline struct mem_ras *mras_from_in( IInputStream *i ) { return CONTAINING_RECORD( i, struct mem_ras, IInputStream_iface ); }
static inline struct mem_ras *mras_from_out( IOutputStream *i ) { return CONTAINING_RECORD( i, struct mem_ras, IOutputStream_iface ); }

static HRESULT WINAPI mras_QI( IRandomAccessStream *i, REFIID iid, void **o )
{
    struct mem_ras *m = mras_from_ras( i );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || IsEqualGUID( iid, &IID_IRandomAccessStream ))
    { *o = &m->IRandomAccessStream_iface; IRandomAccessStream_AddRef( *o ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IInputStream )) { *o = &m->IInputStream_iface; IInputStream_AddRef( *o ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IOutputStream )) { *o = &m->IOutputStream_iface; IOutputStream_AddRef( *o ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI mras_AddRef( IRandomAccessStream *i ) { return InterlockedIncrement( &mras_from_ras( i )->ref ); }
static ULONG WINAPI mras_Release( IRandomAccessStream *i )
{
    struct mem_ras *m = mras_from_ras( i );
    ULONG r = InterlockedDecrement( &m->ref );
    if (!r) { free( m->data ); free( m ); }
    return r;
}
static HRESULT WINAPI mras_GetIids( IRandomAccessStream *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mras_GetRcn( IRandomAccessStream *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mras_GetTl( IRandomAccessStream *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mras_get_Size( IRandomAccessStream *i, UINT64 *v ) { *v = mras_from_ras( i )->size; return S_OK; }
static HRESULT WINAPI mras_put_Size( IRandomAccessStream *i, UINT64 v )
{
    struct mem_ras *m = mras_from_ras( i );
    if (v > m->cap)
    {
        BYTE *nd = realloc( m->data, (size_t)v );
        if (!nd) return E_OUTOFMEMORY;
        memset( nd + m->cap, 0, (size_t)(v - m->cap) );
        m->data = nd; m->cap = v;
    }
    m->size = v;
    return S_OK;
}
static HRESULT WINAPI mras_GetInAt( IRandomAccessStream *i, UINT64 p, IInputStream **s ) { *s = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mras_GetOutAt( IRandomAccessStream *i, UINT64 p, IOutputStream **s ) { *s = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mras_get_Pos( IRandomAccessStream *i, UINT64 *v ) { *v = mras_from_ras( i )->pos; return S_OK; }
static HRESULT WINAPI mras_Seek( IRandomAccessStream *i, UINT64 p ) { mras_from_ras( i )->pos = p; return S_OK; }
static HRESULT WINAPI mras_Clone( IRandomAccessStream *i, IRandomAccessStream **s ) { *s = NULL; return E_NOTIMPL; }
static HRESULT WINAPI mras_CanRead( IRandomAccessStream *i, boolean *v ) { *v = TRUE; return S_OK; }
static HRESULT WINAPI mras_CanWrite( IRandomAccessStream *i, boolean *v ) { *v = TRUE; return S_OK; }
static const struct IRandomAccessStreamVtbl mras_vtbl =
{
    mras_QI, mras_AddRef, mras_Release, mras_GetIids, mras_GetRcn, mras_GetTl,
    mras_get_Size, mras_put_Size, mras_GetInAt, mras_GetOutAt,
    mras_get_Pos, mras_Seek, mras_Clone, mras_CanRead, mras_CanWrite,
};

static HRESULT WINAPI mras_in_QI( IInputStream *i, REFIID iid, void **o ) { return mras_QI( &mras_from_in( i )->IRandomAccessStream_iface, iid, o ); }
static ULONG WINAPI mras_in_AddRef( IInputStream *i ) { return mras_AddRef( &mras_from_in( i )->IRandomAccessStream_iface ); }
static ULONG WINAPI mras_in_Release( IInputStream *i ) { return mras_Release( &mras_from_in( i )->IRandomAccessStream_iface ); }
static HRESULT WINAPI mras_in_GetIids( IInputStream *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mras_in_GetRcn( IInputStream *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mras_in_GetTl( IInputStream *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mras_in_ReadAsync( IInputStream *i, IBuffer *buf, UINT32 count, InputStreamOptions opt,
        __FIAsyncOperationWithProgress_2_Windows__CStorage__CStreams__CIBuffer_UINT32 **op_out )
{
    struct mem_ras *m = mras_from_in( i );
    IBufferByteAccess *ba = NULL;
    BYTE *dst = NULL;
    UINT32 cap = 0, n = 0;
    struct mem_read_op *op = calloc( 1, sizeof(*op) );

    IBuffer_get_Capacity( buf, &cap );
    if (count > cap) count = cap;
    IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&ba );
    IBufferByteAccess_Buffer( ba, &dst );
    IBufferByteAccess_Release( ba );

    if (m->pos < m->size)
    {
        UINT64 avail = m->size - m->pos;
        n = avail < count ? (UINT32)avail : count;
        memcpy( dst, m->data + m->pos, n );
        m->pos += n;
    }
    IBuffer_put_Length( buf, n );

    op->iface.lpVtbl = &mro_vtbl;
    op->info.lpVtbl = &mro_info_vtbl;
    op->ref = 1;
    op->res = buf;
    IBuffer_AddRef( buf );
    *op_out = &op->iface;
    return S_OK;
}
static const struct IInputStreamVtbl mras_in_vtbl =
{ mras_in_QI, mras_in_AddRef, mras_in_Release, mras_in_GetIids, mras_in_GetRcn, mras_in_GetTl, mras_in_ReadAsync };

static HRESULT WINAPI mras_out_QI( IOutputStream *i, REFIID iid, void **o ) { return mras_QI( &mras_from_out( i )->IRandomAccessStream_iface, iid, o ); }
static ULONG WINAPI mras_out_AddRef( IOutputStream *i ) { return mras_AddRef( &mras_from_out( i )->IRandomAccessStream_iface ); }
static ULONG WINAPI mras_out_Release( IOutputStream *i ) { return mras_Release( &mras_from_out( i )->IRandomAccessStream_iface ); }
static HRESULT WINAPI mras_out_GetIids( IOutputStream *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI mras_out_GetRcn( IOutputStream *i, HSTRING *s ) { *s = NULL; return S_OK; }
static HRESULT WINAPI mras_out_GetTl( IOutputStream *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI mras_out_WriteAsync( IOutputStream *i, IBuffer *buf,
        __FIAsyncOperationWithProgress_2_UINT32_UINT32 **op_out )
{
    struct mem_ras *m = mras_from_out( i );
    IBufferByteAccess *ba = NULL;
    BYTE *src = NULL;
    UINT32 len = 0;
    struct mem_write_op *op = calloc( 1, sizeof(*op) );

    IBuffer_get_Length( buf, &len );
    IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&ba );
    IBufferByteAccess_Buffer( ba, &src );
    IBufferByteAccess_Release( ba );

    if (m->pos + len > m->cap)
    {
        UINT64 nc = (m->pos + len) * 2 + 256;
        BYTE *nd = realloc( m->data, (size_t)nc );
        m->data = nd; m->cap = nc;
    }
    memcpy( m->data + m->pos, src, len );
    m->pos += len;
    if (m->pos > m->size) m->size = m->pos;

    op->iface.lpVtbl = &mwo_vtbl;
    op->info.lpVtbl = &mwo_info_vtbl;
    op->ref = 1;
    op->written = len;
    *op_out = &op->iface;
    return S_OK;
}
static HRESULT WINAPI mras_out_FlushAsync( IOutputStream *i, __FIAsyncOperation_1_boolean **op_out )
{
    struct mem_flush_op *op = calloc( 1, sizeof(*op) );
    op->iface.lpVtbl = &mfo_vtbl;
    op->info.lpVtbl = &mfo_info_vtbl;
    op->ref = 1;
    *op_out = &op->iface;
    return S_OK;
}
static const struct IOutputStreamVtbl mras_out_vtbl =
{ mras_out_QI, mras_out_AddRef, mras_out_Release, mras_out_GetIids, mras_out_GetRcn, mras_out_GetTl, mras_out_WriteAsync, mras_out_FlushAsync };

static IRandomAccessStream *create_mem_ras( void )
{
    struct mem_ras *m = calloc( 1, sizeof(*m) );
    m->IRandomAccessStream_iface.lpVtbl = &mras_vtbl;
    m->IInputStream_iface.lpVtbl = &mras_in_vtbl;
    m->IOutputStream_iface.lpVtbl = &mras_out_vtbl;
    m->ref = 1;
    return &m->IRandomAccessStream_iface;
}

static void test_bitmap_transform_and_props( void )
{
    HSTRING classid, key;
    IInspectable *inst = NULL;
    IBitmapTransform *bt = NULL;
    IActivationFactory *factory = NULL;
    IBitmapTypedValueFactory *btv_factory = NULL;
    IBitmapTypedValue *btv = NULL, *looked_up = NULL;
    __FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue *pset = NULL;
    IUnknown *unk = NULL;
    UINT32 u32 = 99;
    unsigned int map_size = 0;
    BitmapInterpolationMode interp;
    BitmapFlip flip;
    BitmapRotation rot;
    BitmapBounds bounds;
    PropertyType ptype;
    boolean replaced = FALSE, found = FALSE;
    HRESULT hr;

    /* BitmapTransform */
    WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapTransform,
                         wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapTransform ), &classid );
    hr = RoActivateInstance( classid, &inst );
    WindowsDeleteString( classid );
    ok( hr == S_OK, "RoActivateInstance BitmapTransform failed %#lx.\n", hr );
    if (FAILED( hr )) return;

    hr = IInspectable_QueryInterface( inst, &IID_IReferenceTracker_test, (void **)&unk );
    ok( hr == E_NOINTERFACE, "Expected E_NOINTERFACE for IReferenceTracker, got %#lx.\n", hr );

    hr = IInspectable_QueryInterface( inst, &IID_IBitmapTransform, (void **)&bt );
    ok( hr == S_OK, "QI IBitmapTransform failed %#lx.\n", hr );
    IInspectable_Release( inst );

    hr = IBitmapTransform_get_ScaledWidth( bt, &u32 );
    ok( hr == S_OK && u32 == 0, "Expected default ScaledWidth 0, got %u.\n", u32 );
    hr = IBitmapTransform_get_InterpolationMode( bt, &interp );
    ok( hr == S_OK && interp == BitmapInterpolationMode_Fant, "Expected default Fant, got %d.\n", interp );
    hr = IBitmapTransform_get_Flip( bt, &flip );
    ok( hr == S_OK && flip == BitmapFlip_None, "Expected default Flip None, got %d.\n", flip );
    hr = IBitmapTransform_get_Rotation( bt, &rot );
    ok( hr == S_OK && rot == BitmapRotation_None, "Expected default Rotation None, got %d.\n", rot );
    hr = IBitmapTransform_get_Bounds( bt, &bounds );
    ok( hr == S_OK && !bounds.X && !bounds.Y && !bounds.Width && !bounds.Height, "Expected zero Bounds.\n" );

    hr = IBitmapTransform_put_ScaledWidth( bt, 128 );
    ok( hr == S_OK, "put_ScaledWidth failed %#lx.\n", hr );
    hr = IBitmapTransform_get_ScaledWidth( bt, &u32 );
    ok( hr == S_OK && u32 == 128, "Got ScaledWidth %u.\n", u32 );

    /* BitmapTypedValue + BitmapPropertySet */
    WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapTypedValue,
                         wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapTypedValue ), &classid );
    hr = RoGetActivationFactory( classid, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( classid );
    ok( hr == S_OK, "RoGetActivationFactory BitmapTypedValue failed %#lx.\n", hr );
    hr = IActivationFactory_QueryInterface( factory, &IID_IBitmapTypedValueFactory, (void **)&btv_factory );
    ok( hr == S_OK, "QI IBitmapTypedValueFactory failed %#lx.\n", hr );
    hr = IBitmapTypedValueFactory_Create( btv_factory, (IInspectable *)bt, PropertyType_Inspectable, &btv );
    ok( hr == S_OK, "BitmapTypedValueFactory::Create failed %#lx.\n", hr );
    hr = IBitmapTypedValue_get_Type( btv, &ptype );
    ok( hr == S_OK && ptype == PropertyType_Inspectable, "Got PropertyType %d.\n", ptype );

    WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapPropertySet,
                         wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapPropertySet ), &classid );
    hr = RoActivateInstance( classid, &inst );
    WindowsDeleteString( classid );
    ok( hr == S_OK, "RoActivateInstance BitmapPropertySet failed %#lx.\n", hr );
    hr = IInspectable_QueryInterface( inst, &IID___FIMap_2_HSTRING_Windows__CGraphics__CImaging__CBitmapTypedValue,
                                      (void **)&pset );
    ok( hr == S_OK, "QI IMap failed %#lx.\n", hr );
    IInspectable_Release( inst );

    WindowsCreateString( L"ImageQuality", 12, &key );
    hr = pset->lpVtbl->Insert( pset, key, btv, &replaced );
    ok( hr == S_OK && !replaced, "Insert failed %#lx.\n", hr );
    hr = pset->lpVtbl->get_Size( pset, &map_size );
    ok( hr == S_OK && map_size == 1, "Expected size 1, got %u.\n", map_size );
    hr = pset->lpVtbl->HasKey( pset, key, &found );
    ok( hr == S_OK && found, "HasKey expected TRUE.\n" );
    hr = pset->lpVtbl->Lookup( pset, key, &looked_up );
    ok( hr == S_OK && looked_up == btv, "Lookup failed %#lx.\n", hr );
    if (looked_up) IBitmapTypedValue_Release( looked_up );
    WindowsDeleteString( key );

    pset->lpVtbl->Release( pset );
    IBitmapTypedValue_Release( btv );
    IBitmapTypedValueFactory_Release( btv_factory );
    IActivationFactory_Release( factory );
    IBitmapTransform_Release( bt );
}

static void test_encoder_decoder_roundtrip( void )
{
    HSTRING classid;
    IBitmapEncoderStatics *enc_statics = NULL;
    IBitmapDecoderStatics *dec_statics = NULL;
    IBitmapDecoderStatics2 *dec_statics2 = NULL;
    __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapEncoder *enc_op = NULL;
    __FIAsyncOperation_1_Windows__CGraphics__CImaging__CBitmapDecoder *dec_op = NULL;
    __FIAsyncOperation_1_Windows__CGraphics__CImaging__CPixelDataProvider *pdp_op = NULL;
    IAsyncAction *flush_act = NULL;
    IBitmapEncoder *enc = NULL;
    IBitmapDecoder *dec = NULL;
    IBitmapFrame *frame = NULL;
    IPixelDataProvider *pdp = NULL;
    IRandomAccessStream *stream = NULL;
    GUID png_enc_id, png_dec_id, webp_dec_id;
    BYTE src_pixels[4 * 2 * 4];
    BYTE *decoded = NULL;
    UINT32 decoded_size = 0, w = 0, h = 0, frames = 0;
    UINT32 i;
    HRESULT hr;

    WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapEncoder,
                         wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapEncoder ), &classid );
    hr = RoGetActivationFactory( classid, &IID_IBitmapEncoderStatics, (void **)&enc_statics );
    WindowsDeleteString( classid );
    ok( hr == S_OK, "RoGetActivationFactory BitmapEncoder failed %#lx.\n", hr );
    if (FAILED( hr )) return;

    WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_BitmapDecoder,
                         wcslen( RuntimeClass_Windows_Graphics_Imaging_BitmapDecoder ), &classid );
    hr = RoGetActivationFactory( classid, &IID_IBitmapDecoderStatics, (void **)&dec_statics );
    WindowsDeleteString( classid );
    ok( hr == S_OK, "RoGetActivationFactory BitmapDecoder failed %#lx.\n", hr );
    if (FAILED( hr )) { IBitmapEncoderStatics_Release( enc_statics ); return; }

    hr = IBitmapDecoderStatics_QueryInterface( dec_statics, &IID_IBitmapDecoderStatics2, (void **)&dec_statics2 );
    ok( hr == S_OK, "QI IBitmapDecoderStatics2 failed %#lx.\n", hr );
    hr = IBitmapDecoderStatics2_get_WebpDecoderId( dec_statics2, &webp_dec_id );
    ok( hr == S_OK && IsEqualGUID( &webp_dec_id, &CLSID_WICWebpDecoder ), "Unexpected WebpDecoderId.\n" );
    IBitmapDecoderStatics2_Release( dec_statics2 );

    hr = IBitmapEncoderStatics_get_PngEncoderId( enc_statics, &png_enc_id );
    ok( hr == S_OK && IsEqualGUID( &png_enc_id, &CLSID_WICPngEncoder ), "Unexpected PngEncoderId.\n" );
    hr = IBitmapDecoderStatics_get_PngDecoderId( dec_statics, &png_dec_id );
    ok( hr == S_OK && IsEqualGUID( &png_dec_id, &CLSID_WICPngDecoder ), "Unexpected PngDecoderId.\n" );

    /* Fill 4x2 BGRA8 opaque test image */
    for (i = 0; i < 8; i++)
    {
        src_pixels[i * 4 + 0] = (BYTE)(10 + i * 20); /* B */
        src_pixels[i * 4 + 1] = (BYTE)(30 + i * 15); /* G */
        src_pixels[i * 4 + 2] = (BYTE)(50 + i * 10); /* R */
        src_pixels[i * 4 + 3] = 255;                 /* A */
    }

    stream = create_mem_ras();
    hr = IBitmapEncoderStatics_CreateAsync( enc_statics, png_enc_id, stream, &enc_op );
    ok( hr == S_OK, "BitmapEncoder::CreateAsync failed %#lx.\n", hr );
    hr = enc_op->lpVtbl->GetResults( enc_op, &enc );
    ok( hr == S_OK && enc != NULL, "BitmapEncoder GetResults failed %#lx.\n", hr );
    enc_op->lpVtbl->Release( enc_op );

    if (enc)
    {
        hr = IBitmapEncoder_SetPixelData( enc, BitmapPixelFormat_Bgra8, BitmapAlphaMode_Straight,
                                          4, 2, 96.0, 96.0, sizeof(src_pixels), src_pixels );
        ok( hr == S_OK, "SetPixelData failed %#lx.\n", hr );
        hr = IBitmapEncoder_FlushAsync( enc, &flush_act );
        ok( hr == S_OK, "FlushAsync failed %#lx.\n", hr );
        hr = IAsyncAction_GetResults( flush_act );
        ok( hr == S_OK, "FlushAsync GetResults failed %#lx.\n", hr );
        IAsyncAction_Release( flush_act );
        IBitmapEncoder_Release( enc );
    }

    /* Decode PNG back */
    hr = IBitmapDecoderStatics_CreateAsync( dec_statics, stream, &dec_op );
    ok( hr == S_OK, "BitmapDecoder::CreateAsync failed %#lx.\n", hr );
    hr = dec_op->lpVtbl->GetResults( dec_op, &dec );
    ok( hr == S_OK && dec != NULL, "BitmapDecoder GetResults failed %#lx.\n", hr );
    dec_op->lpVtbl->Release( dec_op );

    if (dec)
    {
        hr = IBitmapDecoder_get_FrameCount( dec, &frames );
        ok( hr == S_OK && frames == 1, "Expected FrameCount 1, got %u (%#lx).\n", frames, hr );

        /* BitmapDecoder must implement IBitmapFrame delegating to frame 0 */
        hr = IBitmapDecoder_QueryInterface( dec, &IID_IBitmapFrame, (void **)&frame );
        ok( hr == S_OK, "QI IBitmapFrame on BitmapDecoder failed %#lx.\n", hr );

        hr = IBitmapFrame_get_PixelWidth( frame, &w );
        ok( hr == S_OK && w == 4, "Expected width 4, got %u.\n", w );
        hr = IBitmapFrame_get_PixelHeight( frame, &h );
        ok( hr == S_OK && h == 2, "Expected height 2, got %u.\n", h );

        hr = IBitmapFrame_GetPixelDataTransformedAsync( frame, BitmapPixelFormat_Bgra8,
                                                        BitmapAlphaMode_Straight, NULL,
                                                        ExifOrientationMode_IgnoreExifOrientation,
                                                        ColorManagementMode_DoNotColorManage,
                                                        &pdp_op );
        ok( hr == S_OK, "GetPixelDataTransformedAsync failed %#lx.\n", hr );
        hr = pdp_op->lpVtbl->GetResults( pdp_op, &pdp );
        ok( hr == S_OK && pdp != NULL, "PixelDataProvider GetResults failed %#lx.\n", hr );
        pdp_op->lpVtbl->Release( pdp_op );

        if (pdp)
        {
            hr = IPixelDataProvider_DetachPixelData( pdp, &decoded_size, &decoded );
            ok( hr == S_OK && decoded_size == sizeof(src_pixels) && decoded != NULL,
                "DetachPixelData got size %u (%#lx).\n", decoded_size, hr );
            if (decoded)
            {
                ok( memcmp( decoded, src_pixels, sizeof(src_pixels) ) == 0,
                    "Decoded PNG pixels do not match encoded pixels!\n" );
                CoTaskMemFree( decoded );
            }
            /* Second DetachPixelData must fail with RO_E_CLOSED */
            hr = IPixelDataProvider_DetachPixelData( pdp, &decoded_size, &decoded );
            ok( hr == RO_E_CLOSED, "Expected RO_E_CLOSED on 2nd DetachPixelData, got %#lx.\n", hr );
            IPixelDataProvider_Release( pdp );
        }

        IBitmapFrame_Release( frame );
        IBitmapDecoder_Release( dec );
    }

    IRandomAccessStream_Release( stream );
    IBitmapDecoderStatics_Release( dec_statics );
    IBitmapEncoderStatics_Release( enc_statics );
}

START_TEST(imaging)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed %#lx.\n", hr );

    test_bitmap_transform_and_props();
    test_encoder_decoder_roundtrip();

    RoUninitialize();
}
