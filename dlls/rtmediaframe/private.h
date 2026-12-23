/*
 * WinRT RTMediaFrame (Windows.Graphics.Imaging.SoftwareBitmap) Implementation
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

#ifndef __RTMEDIAFRAME_PRIVATE_H__
#define __RTMEDIAFRAME_PRIVATE_H__

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "asyncinfo.h"
#include "wincodec.h"
#include "wine/debug.h"
#include "wine/list.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Graphics_DirectX_Direct3D11
#define WIDL_using_Windows_Graphics_Imaging
#include "robuffer.h"
#include "windows.foundation.h"
#include "windows.storage.streams.h"
#include "windows.graphics.directx.direct3d11.h"
#include "windows.graphics.imaging.h"

HRESULT WINAPI WICCreateImagingFactory_Proxy( UINT sdk_version, IWICImagingFactory **factory );

/* NativeAOT / XAML IReferenceTracker IID - must return E_NOINTERFACE */
DEFINE_GUID( IID_IReferenceTracker, 0x11d3b13a, 0x180e, 0x4789, 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 );

/* Windows.Foundation.IMemoryBufferByteAccess {5b0d3235-4dba-4d44-865e-8f1d0e4fd04d} */
DEFINE_GUID( IID_IMemoryBufferByteAccess, 0x5b0d3235, 0x4dba, 0x4d44, 0x86, 0x5e, 0x8f, 0x1d, 0x0e, 0x4f, 0xd0, 0x4d );

typedef struct IMemoryBufferByteAccess IMemoryBufferByteAccess;
typedef struct IMemoryBufferByteAccessVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IMemoryBufferByteAccess *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IMemoryBufferByteAccess *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IMemoryBufferByteAccess *This );
    HRESULT (STDMETHODCALLTYPE *GetBuffer)( IMemoryBufferByteAccess *This, BYTE **value, UINT32 *capacity );
} IMemoryBufferByteAccessVtbl;

struct IMemoryBufferByteAccess
{
    const IMemoryBufferByteAccessVtbl *lpVtbl;
};

#define IMemoryBufferByteAccess_QueryInterface( This, riid, ppv ) ((IMemoryBufferByteAccess *)(This))->lpVtbl->QueryInterface( (IMemoryBufferByteAccess *)(This), riid, ppv )
#define IMemoryBufferByteAccess_AddRef( This ) ((IMemoryBufferByteAccess *)(This))->lpVtbl->AddRef( (IMemoryBufferByteAccess *)(This) )
#define IMemoryBufferByteAccess_Release( This ) ((IMemoryBufferByteAccess *)(This))->lpVtbl->Release( (IMemoryBufferByteAccess *)(This) )
#define IMemoryBufferByteAccess_GetBuffer( This, val, cap ) ((IMemoryBufferByteAccess *)(This))->lpVtbl->GetBuffer( (IMemoryBufferByteAccess *)(This), val, cap )

/* ISoftwareBitmapNative {94bc8415-04ea-4b2e-af13-4de95aa898eb} */
DEFINE_GUID( IID_ISoftwareBitmapNative, 0x94bc8415, 0x04ea, 0x4b2e, 0xaf, 0x13, 0x4d, 0xe9, 0x5a, 0xa8, 0x98, 0xeb );

typedef struct ISoftwareBitmapNative ISoftwareBitmapNative;
typedef struct ISoftwareBitmapNativeVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ISoftwareBitmapNative *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( ISoftwareBitmapNative *This );
    ULONG   (STDMETHODCALLTYPE *Release)( ISoftwareBitmapNative *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ISoftwareBitmapNative *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ISoftwareBitmapNative *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ISoftwareBitmapNative *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *GetData)( ISoftwareBitmapNative *This, REFIID riid, void **ppv );
} ISoftwareBitmapNativeVtbl;

struct ISoftwareBitmapNative
{
    const ISoftwareBitmapNativeVtbl *lpVtbl;
};

#define ISoftwareBitmapNative_QueryInterface( This, riid, ppv ) ((ISoftwareBitmapNative *)(This))->lpVtbl->QueryInterface( (ISoftwareBitmapNative *)(This), riid, ppv )
#define ISoftwareBitmapNative_AddRef( This ) ((ISoftwareBitmapNative *)(This))->lpVtbl->AddRef( (ISoftwareBitmapNative *)(This) )
#define ISoftwareBitmapNative_Release( This ) ((ISoftwareBitmapNative *)(This))->lpVtbl->Release( (ISoftwareBitmapNative *)(This) )
#define ISoftwareBitmapNative_GetData( This, riid, ppv ) ((ISoftwareBitmapNative *)(This))->lpVtbl->GetData( (ISoftwareBitmapNative *)(This), riid, ppv )

/* ISoftwareBitmapNativeFactory {c3c181ec-2914-4791-af02-02d224a10b43} */
DEFINE_GUID( IID_ISoftwareBitmapNativeFactory, 0xc3c181ec, 0x2914, 0x4791, 0xaf, 0x02, 0x02, 0xd2, 0x24, 0xa1, 0x0b, 0x43 );

typedef struct ISoftwareBitmapNativeFactory ISoftwareBitmapNativeFactory;
typedef struct ISoftwareBitmapNativeFactoryVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ISoftwareBitmapNativeFactory *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( ISoftwareBitmapNativeFactory *This );
    ULONG   (STDMETHODCALLTYPE *Release)( ISoftwareBitmapNativeFactory *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ISoftwareBitmapNativeFactory *This, ULONG *iid_count, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ISoftwareBitmapNativeFactory *This, HSTRING *class_name );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ISoftwareBitmapNativeFactory *This, TrustLevel *trust_level );
    HRESULT (STDMETHODCALLTYPE *CreateFromWICBitmap)( ISoftwareBitmapNativeFactory *This, IWICBitmap *data,
            BOOL force_read_only, REFIID riid, void **ppv );
    HRESULT (STDMETHODCALLTYPE *CreateFromMF2DBuffer2)( ISoftwareBitmapNativeFactory *This, void *data,
            REFGUID subtype, UINT32 width, UINT32 height, BOOL force_read_only,
            const void *min_display_aperture, REFIID riid, void **ppv );
} ISoftwareBitmapNativeFactoryVtbl;

struct ISoftwareBitmapNativeFactory
{
    const ISoftwareBitmapNativeFactoryVtbl *lpVtbl;
};

#define ISoftwareBitmapNativeFactory_CreateFromWICBitmap( This, data, ro, riid, ppv ) \
    (This)->lpVtbl->CreateFromWICBitmap( This, data, ro, riid, ppv )
#define ISoftwareBitmapNativeFactory_CreateFromMF2DBuffer2( This, data, subtype, w, h, ro, ap, riid, ppv ) \
    (This)->lpVtbl->CreateFromMF2DBuffer2( This, data, subtype, w, h, ro, ap, riid, ppv )

#define DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from, iface_mem, expr )             \
    static inline impl_type *impl_from( iface_type *iface )                                        \
    {                                                                                              \
        return CONTAINING_RECORD( iface, impl_type, iface_mem );                                   \
    }                                                                                              \
    static HRESULT WINAPI pfx##_QueryInterface( iface_type *iface, REFIID iid, void **out )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_QueryInterface( (IInspectable *)(expr), iid, out );                    \
    }                                                                                              \
    static ULONG WINAPI pfx##_AddRef( iface_type *iface )                                          \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_AddRef( (IInspectable *)(expr) );                                      \
    }                                                                                              \
    static ULONG WINAPI pfx##_Release( iface_type *iface )                                         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_Release( (IInspectable *)(expr) );                                     \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetIids( iface_type *iface, ULONG *iid_count, IID **iids )         \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetIids( (IInspectable *)(expr), iid_count, iids );                    \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetRuntimeClassName( iface_type *iface, HSTRING *class_name )      \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetRuntimeClassName( (IInspectable *)(expr), class_name );             \
    }                                                                                              \
    static HRESULT WINAPI pfx##_GetTrustLevel( iface_type *iface, TrustLevel *trust_level )        \
    {                                                                                              \
        impl_type *impl = impl_from( iface );                                                      \
        return IInspectable_GetTrustLevel( (IInspectable *)(expr), trust_level );                  \
    }

#define DEFINE_IINSPECTABLE( pfx, iface_type, impl_type, base_iface )                              \
    DEFINE_IINSPECTABLE_( pfx, iface_type, impl_type, impl_from_##iface_type, iface_type##_iface, &impl->base_iface )

#endif /* __RTMEDIAFRAME_PRIVATE_H__ */
