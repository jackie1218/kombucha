/* WinRT Windows.Graphics Implementation
 *
 * Copyright 2026 Zhiyi Zhang for CodeWeavers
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
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "objbase.h"
#include "winstring.h"
#include "activation.h"
#include "roapi.h"
#include "asyncinfo.h"
#include "corewindow.h"
#include "wincodec.h"
#include "wine/debug.h"
#include "wine/list.h"

#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_Storage_Streams
#define WIDL_using_Windows_Graphics_Display
#define WIDL_using_Windows_Graphics_Imaging
#include "robuffer.h"
#include "windows.foundation.h"
#include "windows.ui.core.h"
#include "windows.storage.streams.h"
#include "windows.graphics.display.h"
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

#define IMemoryBufferByteAccess_Release( This ) ((IMemoryBufferByteAccess *)(This))->lpVtbl->Release( (IMemoryBufferByteAccess *)(This) )
#define IMemoryBufferByteAccess_GetBuffer( This, val, cap ) ((IMemoryBufferByteAccess *)(This))->lpVtbl->GetBuffer( (IMemoryBufferByteAccess *)(This), val, cap )

extern IActivationFactory *bitmap_decoder_factory;
extern IActivationFactory *bitmap_encoder_factory;
extern IActivationFactory *bitmap_transform_factory;
extern IActivationFactory *bitmap_property_set_factory;
extern IActivationFactory *bitmap_typed_value_factory;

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
