/*
 * Unit tests for rtmediaframe.dll (Windows.Graphics.Imaging.SoftwareBitmap)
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
#include <string.h>
#include <stdlib.h>

#define COBJMACROS
#include "initguid.h"
#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "winstring.h"
#include "roapi.h"
#include "wincodec.h"
#include "wine/test.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Graphics_Imaging
#include "robuffer.h"
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "windows.graphics.imaging.h"

DEFINE_GUID( IID_IReferenceTracker_test, 0x11d3b13a, 0x180e, 0x4789, 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 );
DEFINE_GUID( IID_IMemoryBufferByteAccess_test, 0x5b0d3235, 0x4dba, 0x4d44, 0x86, 0x5e, 0x8f, 0x1d, 0x0e, 0x4f, 0xd0, 0x4d );
DEFINE_GUID( IID_ISoftwareBitmapNative_test, 0x94bc8415, 0x04ea, 0x4b2e, 0xaf, 0x13, 0x4d, 0xe9, 0x5a, 0xa8, 0x98, 0xeb );
DEFINE_GUID( IID_ISoftwareBitmapNativeFactory_test, 0xc3c181ec, 0x2914, 0x4791, 0xaf, 0x02, 0x02, 0xd2, 0x24, 0xa1, 0x0b, 0x43 );

typedef struct test_IMemoryBufferByteAccess test_IMemoryBufferByteAccess;
typedef struct test_IMemoryBufferByteAccessVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_IMemoryBufferByteAccess *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( test_IMemoryBufferByteAccess *This );
    ULONG   (STDMETHODCALLTYPE *Release)( test_IMemoryBufferByteAccess *This );
    HRESULT (STDMETHODCALLTYPE *GetBuffer)( test_IMemoryBufferByteAccess *This, BYTE **value, UINT32 *capacity );
} test_IMemoryBufferByteAccessVtbl;
struct test_IMemoryBufferByteAccess { const test_IMemoryBufferByteAccessVtbl *lpVtbl; };

typedef struct test_ISoftwareBitmapNative test_ISoftwareBitmapNative;
typedef struct test_ISoftwareBitmapNativeVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_ISoftwareBitmapNative *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( test_ISoftwareBitmapNative *This );
    ULONG   (STDMETHODCALLTYPE *Release)( test_ISoftwareBitmapNative *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( test_ISoftwareBitmapNative *This, ULONG *count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( test_ISoftwareBitmapNative *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( test_ISoftwareBitmapNative *This, TrustLevel *level );
    HRESULT (STDMETHODCALLTYPE *GetData)( test_ISoftwareBitmapNative *This, REFIID riid, void **ppv );
} test_ISoftwareBitmapNativeVtbl;
struct test_ISoftwareBitmapNative { const test_ISoftwareBitmapNativeVtbl *lpVtbl; };

typedef struct test_ISoftwareBitmapNativeFactory test_ISoftwareBitmapNativeFactory;
typedef struct test_ISoftwareBitmapNativeFactoryVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( test_ISoftwareBitmapNativeFactory *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( test_ISoftwareBitmapNativeFactory *This );
    ULONG   (STDMETHODCALLTYPE *Release)( test_ISoftwareBitmapNativeFactory *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( test_ISoftwareBitmapNativeFactory *This, ULONG *count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( test_ISoftwareBitmapNativeFactory *This, HSTRING *name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( test_ISoftwareBitmapNativeFactory *This, TrustLevel *level );
    HRESULT (STDMETHODCALLTYPE *CreateFromWICBitmap)( test_ISoftwareBitmapNativeFactory *This, IWICBitmap *data,
            BOOL force_read_only, REFIID riid, void **ppv );
    HRESULT (STDMETHODCALLTYPE *CreateFromMF2DBuffer2)( test_ISoftwareBitmapNativeFactory *This, void *data,
            REFGUID subtype, UINT32 width, UINT32 height, BOOL force_read_only,
            const void *min_display_aperture, REFIID riid, void **ppv );
} test_ISoftwareBitmapNativeFactoryVtbl;
struct test_ISoftwareBitmapNativeFactory { const test_ISoftwareBitmapNativeFactoryVtbl *lpVtbl; };

/* Simple test IBuffer + IBufferByteAccess */
struct test_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG ref;
    UINT32 capacity;
    UINT32 length;
    BYTE *data;
};

static inline struct test_buffer *tbuf_from_IBuffer( IBuffer *iface )
{
    return CONTAINING_RECORD( iface, struct test_buffer, IBuffer_iface );
}

static inline struct test_buffer *tbuf_from_access( IBufferByteAccess *iface )
{
    return CONTAINING_RECORD( iface, struct test_buffer, IBufferByteAccess_iface );
}

static HRESULT WINAPI tbuf_QueryInterface( IBuffer *iface, REFIID iid, void **out )
{
    struct test_buffer *impl = tbuf_from_IBuffer( iface );
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || IsEqualGUID( iid, &IID_IBuffer ))
    {
        *out = &impl->IBuffer_iface;
        IBuffer_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IBufferByteAccess ))
    {
        *out = &impl->IBufferByteAccess_iface;
        IBufferByteAccess_AddRef( *out );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI tbuf_AddRef( IBuffer *iface )
{
    return InterlockedIncrement( &tbuf_from_IBuffer( iface )->ref );
}

static ULONG WINAPI tbuf_Release( IBuffer *iface )
{
    struct test_buffer *impl = tbuf_from_IBuffer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->data );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI tbuf_GetIids( IBuffer *iface, ULONG *count, IID **iids )
{
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI tbuf_GetRuntimeClassName( IBuffer *iface, HSTRING *name )
{
    *name = NULL;
    return S_OK;
}

static HRESULT WINAPI tbuf_GetTrustLevel( IBuffer *iface, TrustLevel *level )
{
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI tbuf_get_Capacity( IBuffer *iface, UINT32 *value )
{
    *value = tbuf_from_IBuffer( iface )->capacity;
    return S_OK;
}

static HRESULT WINAPI tbuf_get_Length( IBuffer *iface, UINT32 *value )
{
    *value = tbuf_from_IBuffer( iface )->length;
    return S_OK;
}

static HRESULT WINAPI tbuf_put_Length( IBuffer *iface, UINT32 value )
{
    struct test_buffer *impl = tbuf_from_IBuffer( iface );
    if (value > impl->capacity) return E_INVALIDARG;
    impl->length = value;
    return S_OK;
}

static const struct IBufferVtbl tbuf_vtbl =
{
    tbuf_QueryInterface, tbuf_AddRef, tbuf_Release,
    tbuf_GetIids, tbuf_GetRuntimeClassName, tbuf_GetTrustLevel,
    tbuf_get_Capacity, tbuf_get_Length, tbuf_put_Length,
};

static HRESULT WINAPI tbuf_access_QueryInterface( IBufferByteAccess *iface, REFIID iid, void **out )
{
    return IBuffer_QueryInterface( &tbuf_from_access( iface )->IBuffer_iface, iid, out );
}

static ULONG WINAPI tbuf_access_AddRef( IBufferByteAccess *iface )
{
    return IBuffer_AddRef( &tbuf_from_access( iface )->IBuffer_iface );
}

static ULONG WINAPI tbuf_access_Release( IBufferByteAccess *iface )
{
    return IBuffer_Release( &tbuf_from_access( iface )->IBuffer_iface );
}

static HRESULT WINAPI tbuf_access_Buffer( IBufferByteAccess *iface, BYTE **value )
{
    *value = tbuf_from_access( iface )->data;
    return S_OK;
}

static const struct IBufferByteAccessVtbl tbuf_access_vtbl =
{
    tbuf_access_QueryInterface, tbuf_access_AddRef, tbuf_access_Release, tbuf_access_Buffer,
};

static IBuffer *create_test_buffer( UINT32 capacity, UINT32 length )
{
    struct test_buffer *impl = calloc( 1, sizeof(*impl) );
    impl->IBuffer_iface.lpVtbl = &tbuf_vtbl;
    impl->IBufferByteAccess_iface.lpVtbl = &tbuf_access_vtbl;
    impl->ref = 1;
    impl->capacity = capacity;
    impl->length = length;
    impl->data = calloc( 1, capacity ? capacity : 1 );
    return &impl->IBuffer_iface;
}

static void test_software_bitmap( void )
{
    HSTRING classid;
    IActivationFactory *factory = NULL;
    ISoftwareBitmapFactory *sb_factory = NULL;
    ISoftwareBitmapStatics *sb_statics = NULL;
    test_ISoftwareBitmapNativeFactory *native_factory = NULL;
    ISoftwareBitmap *sb = NULL, *ro_sb = NULL, *conv = NULL, *copied = NULL;
    IBitmapBuffer *buf = NULL;
    IMemoryBuffer *membuf = NULL;
    IMemoryBufferReference *memref = NULL;
    test_IMemoryBufferByteAccess *byte_access = NULL;
    test_ISoftwareBitmapNative *sb_native = NULL;
    IWICBitmap *wic_bmp = NULL;
    IClosable *closable = NULL;
    IUnknown *unk = NULL;
    BitmapPixelFormat fmt;
    BitmapAlphaMode alpha;
    INT32 w, h, planes;
    DOUBLE dpi_x, dpi_y;
    boolean is_ro;
    BitmapPlaneDescription desc;
    BYTE *ptr = NULL;
    UINT32 cap = 0;
    IBuffer *tbuf = NULL;
    HRESULT hr;

    hr = WindowsCreateString( RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap,
                              wcslen( RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap ), &classid );
    ok( hr == S_OK, "WindowsCreateString failed %#lx.\n", hr );

    hr = RoGetActivationFactory( classid, &IID_IActivationFactory, (void **)&factory );
    WindowsDeleteString( classid );
    ok( hr == S_OK, "RoGetActivationFactory failed %#lx.\n", hr );
    if (FAILED( hr )) return;

    hr = IActivationFactory_QueryInterface( factory, &IID_IReferenceTracker_test, (void **)&unk );
    ok( hr == E_NOINTERFACE, "Expected E_NOINTERFACE for IReferenceTracker on factory, got %#lx.\n", hr );

    hr = IActivationFactory_QueryInterface( factory, &IID_ISoftwareBitmapFactory, (void **)&sb_factory );
    ok( hr == S_OK, "QI ISoftwareBitmapFactory failed %#lx.\n", hr );

    hr = IActivationFactory_QueryInterface( factory, &IID_ISoftwareBitmapStatics, (void **)&sb_statics );
    ok( hr == S_OK, "QI ISoftwareBitmapStatics failed %#lx.\n", hr );

    hr = IActivationFactory_QueryInterface( factory, &IID_ISoftwareBitmapNativeFactory_test, (void **)&native_factory );
    ok( hr == S_OK, "QI ISoftwareBitmapNativeFactory failed %#lx.\n", hr );

    /* Default Create Bgra8 -> Premultiplied */
    hr = ISoftwareBitmapFactory_Create( sb_factory, BitmapPixelFormat_Bgra8, 4, 2, &sb );
    ok( hr == S_OK, "Create Bgra8 failed %#lx.\n", hr );

    hr = ISoftwareBitmap_QueryInterface( sb, &IID_IReferenceTracker_test, (void **)&unk );
    ok( hr == E_NOINTERFACE, "Expected E_NOINTERFACE for IReferenceTracker on SoftwareBitmap, got %#lx.\n", hr );

    hr = ISoftwareBitmap_get_BitmapPixelFormat( sb, &fmt );
    ok( hr == S_OK && fmt == BitmapPixelFormat_Bgra8, "Got fmt %d (%#lx).\n", fmt, hr );
    hr = ISoftwareBitmap_get_BitmapAlphaMode( sb, &alpha );
    ok( hr == S_OK && alpha == BitmapAlphaMode_Premultiplied, "Got alpha %d (%#lx).\n", alpha, hr );
    hr = ISoftwareBitmap_get_PixelWidth( sb, &w );
    ok( hr == S_OK && w == 4, "Got width %d (%#lx).\n", w, hr );
    hr = ISoftwareBitmap_get_PixelHeight( sb, &h );
    ok( hr == S_OK && h == 2, "Got height %d (%#lx).\n", h, hr );
    hr = ISoftwareBitmap_get_IsReadOnly( sb, &is_ro );
    ok( hr == S_OK && !is_ro, "Got is_ro %d (%#lx).\n", is_ro, hr );
    hr = ISoftwareBitmap_get_DpiX( sb, &dpi_x );
    ok( hr == S_OK && dpi_x == 96.0, "Got dpi_x %f (%#lx).\n", dpi_x, hr );
    hr = ISoftwareBitmap_get_DpiY( sb, &dpi_y );
    ok( hr == S_OK && dpi_y == 96.0, "Got dpi_y %f (%#lx).\n", dpi_y, hr );

    hr = ISoftwareBitmap_put_DpiX( sb, 144.0 );
    ok( hr == S_OK, "put_DpiX failed %#lx.\n", hr );
    hr = ISoftwareBitmap_get_DpiX( sb, &dpi_x );
    ok( hr == S_OK && dpi_x == 144.0, "Got dpi_x %f.\n", dpi_x );

    /* LockBuffer + IMemoryBufferByteAccess */
    hr = ISoftwareBitmap_LockBuffer( sb, BitmapBufferAccessMode_ReadWrite, &buf );
    ok( hr == S_OK, "LockBuffer failed %#lx.\n", hr );
    hr = IBitmapBuffer_GetPlaneCount( buf, &planes );
    ok( hr == S_OK && planes == 1, "Got planes %d (%#lx).\n", planes, hr );
    hr = IBitmapBuffer_GetPlaneDescription( buf, 0, &desc );
    ok( hr == S_OK && desc.StartIndex == 0 && desc.Width == 4 && desc.Height == 2 && desc.Stride == 16,
        "Got plane desc (%d,%d,%d,%d) hr %#lx.\n", desc.StartIndex, desc.Width, desc.Height, desc.Stride, hr );

    hr = IBitmapBuffer_QueryInterface( buf, &IID_IMemoryBuffer, (void **)&membuf );
    ok( hr == S_OK, "QI IMemoryBuffer failed %#lx.\n", hr );
    hr = IMemoryBuffer_CreateReference( membuf, &memref );
    ok( hr == S_OK, "CreateReference failed %#lx.\n", hr );
    hr = IMemoryBufferReference_get_Capacity( memref, &cap );
    ok( hr == S_OK && cap == 32, "Got cap %u (%#lx).\n", cap, hr );

    hr = IMemoryBufferReference_QueryInterface( memref, &IID_IMemoryBufferByteAccess_test, (void **)&byte_access );
    ok( hr == S_OK, "QI IMemoryBufferByteAccess failed %#lx.\n", hr );
    hr = byte_access->lpVtbl->GetBuffer( byte_access, &ptr, &cap );
    ok( hr == S_OK && ptr != NULL && cap == 32, "GetBuffer got ptr %p cap %u (%#lx).\n", ptr, cap, hr );

    /* Write pixel 0: BGRA premultiplied (B=50, G=100, R=128, A=128) -> ~50% alpha */
    ptr[0] = 50; ptr[1] = 100; ptr[2] = 128; ptr[3] = 128;
    byte_access->lpVtbl->Release( byte_access );
    IMemoryBufferReference_Release( memref );
    IMemoryBuffer_Release( membuf );
    IBitmapBuffer_Release( buf );

    /* Convert Bgra8 Premultiplied -> Rgba8 Straight */
    hr = ISoftwareBitmapStatics_ConvertWithAlpha( sb_statics, sb, BitmapPixelFormat_Rgba8,
                                                  BitmapAlphaMode_Straight, &conv );
    ok( hr == S_OK, "ConvertWithAlpha failed %#lx.\n", hr );
    tbuf = create_test_buffer( 32, 0 );
    hr = ISoftwareBitmap_CopyToBuffer( conv, tbuf );
    ok( hr == S_OK, "CopyToBuffer failed %#lx.\n", hr );
    {
        IBufferByteAccess *ba = NULL;
        BYTE *p = NULL;
        IBuffer_QueryInterface( tbuf, &IID_IBufferByteAccess, (void **)&ba );
        IBufferByteAccess_Buffer( ba, &p );
        /* Unpremultiplied: R=255, G=199, B=100, A=128 */
        ok( p[0] == 255 && p[1] >= 198 && p[1] <= 200 && p[2] >= 99 && p[2] <= 101 && p[3] == 128,
            "Unexpected RGBA straight pixel: %u,%u,%u,%u.\n", p[0], p[1], p[2], p[3] );
        IBufferByteAccess_Release( ba );
    }
    IBuffer_Release( tbuf );
    ISoftwareBitmap_Release( conv );

    /* Read-only view */
    hr = ISoftwareBitmap_GetReadOnlyView( sb, &ro_sb );
    ok( hr == S_OK, "GetReadOnlyView failed %#lx.\n", hr );
    hr = ISoftwareBitmap_get_IsReadOnly( ro_sb, &is_ro );
    ok( hr == S_OK && is_ro, "Expected IsReadOnly == TRUE.\n" );
    hr = ISoftwareBitmap_LockBuffer( ro_sb, BitmapBufferAccessMode_Write, &buf );
    ok( hr == E_ACCESSDENIED, "Expected E_ACCESSDENIED on Write lock of RO view, got %#lx.\n", hr );
    ISoftwareBitmap_Release( ro_sb );

    /* Native interop: GetData(IWICBitmap) and CreateFromWICBitmap */
    hr = ISoftwareBitmap_QueryInterface( sb, &IID_ISoftwareBitmapNative_test, (void **)&sb_native );
    ok( hr == S_OK, "QI ISoftwareBitmapNative failed %#lx.\n", hr );
    hr = sb_native->lpVtbl->GetData( sb_native, &IID_IWICBitmap, (void **)&wic_bmp );
    ok( hr == S_OK && wic_bmp != NULL, "GetData(IWICBitmap) failed %#lx.\n", hr );
    if (wic_bmp)
    {
        hr = native_factory->lpVtbl->CreateFromWICBitmap( native_factory, wic_bmp, TRUE,
                                                          &IID_ISoftwareBitmap, (void **)&copied );
        ok( hr == S_OK && copied != NULL, "CreateFromWICBitmap failed %#lx.\n", hr );
        if (copied)
        {
            hr = ISoftwareBitmap_get_IsReadOnly( copied, &is_ro );
            ok( hr == S_OK && is_ro, "Expected forceReadOnly TRUE.\n" );
            ISoftwareBitmap_Release( copied );
        }
        IWICBitmap_Release( wic_bmp );
    }
    sb_native->lpVtbl->Release( sb_native );

    /* Close -> RO_E_CLOSED */
    hr = ISoftwareBitmap_QueryInterface( sb, &IID_IClosable, (void **)&closable );
    ok( hr == S_OK, "QI IClosable failed %#lx.\n", hr );
    hr = IClosable_Close( closable );
    ok( hr == S_OK, "Close failed %#lx.\n", hr );
    IClosable_Release( closable );

    hr = ISoftwareBitmap_get_PixelWidth( sb, &w );
    ok( hr == RO_E_CLOSED, "Expected RO_E_CLOSED after Close, got %#lx.\n", hr );
    ISoftwareBitmap_Release( sb );

    /* Gray8 default alpha is Ignore; Straight is rejected */
    hr = ISoftwareBitmapFactory_Create( sb_factory, BitmapPixelFormat_Gray8, 4, 4, &sb );
    ok( hr == S_OK, "Create Gray8 failed %#lx.\n", hr );
    hr = ISoftwareBitmap_get_BitmapAlphaMode( sb, &alpha );
    ok( hr == S_OK && alpha == BitmapAlphaMode_Ignore, "Expected Gray8 alpha Ignore, got %d.\n", alpha );
    ISoftwareBitmap_Release( sb );

    hr = ISoftwareBitmapFactory_CreateWithAlpha( sb_factory, BitmapPixelFormat_Gray8, 4, 4,
                                                 BitmapAlphaMode_Straight, &sb );
    ok( hr == E_INVALIDARG, "Expected E_INVALIDARG for Gray8+Straight, got %#lx.\n", hr );

    /* Nv12 2-plane layout */
    hr = ISoftwareBitmapFactory_Create( sb_factory, BitmapPixelFormat_Nv12, 8, 4, &sb );
    ok( hr == S_OK, "Create Nv12 failed %#lx.\n", hr );
    hr = ISoftwareBitmap_LockBuffer( sb, BitmapBufferAccessMode_Read, &buf );
    ok( hr == S_OK, "LockBuffer Nv12 failed %#lx.\n", hr );
    hr = IBitmapBuffer_GetPlaneCount( buf, &planes );
    ok( hr == S_OK && planes == 2, "Expected 2 planes for Nv12, got %d.\n", planes );
    IBitmapBuffer_Release( buf );
    ISoftwareBitmap_Release( sb );

    native_factory->lpVtbl->Release( native_factory );
    ISoftwareBitmapStatics_Release( sb_statics );
    ISoftwareBitmapFactory_Release( sb_factory );
    IActivationFactory_Release( factory );
}

START_TEST(rtmediaframe)
{
    HRESULT hr = RoInitialize( RO_INIT_MULTITHREADED );
    ok( hr == S_OK, "RoInitialize failed %#lx.\n", hr );

    test_software_bitmap();

    RoUninitialize();
}
