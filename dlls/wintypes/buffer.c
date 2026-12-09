/* WinRT Windows.Storage.Streams.Buffer Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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
#include "initguid.h"
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintypes);

DEFINE_GUID(CLSID_BufferMarshaler, 0x2f92b529, 0x119b, 0x4750, 0xa4, 0x19, 0x74, 0xa1, 0x54, 0x03, 0x3c, 0x23);

struct buffer_factory_statics
{
    IActivationFactory IActivationFactory_iface;
    IBufferFactory IBufferFactory_iface;
    IBufferStatics IBufferStatics_iface;
    LONG ref;
};

static inline struct buffer_factory_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct buffer_factory_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct buffer_factory_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IBufferFactory ))
    {
        *out = &impl->IBufferFactory_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IBufferStatics ))
    {
        *out = &impl->IBufferStatics_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct buffer_factory_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct buffer_factory_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    FIXME( "iface %p, instance %p stub!\n", iface, instance );
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl factory_vtbl =
{
    factory_QueryInterface,
    factory_AddRef,
    factory_Release,
    /* IInspectable methods */
    factory_GetIids,
    factory_GetRuntimeClassName,
    factory_GetTrustLevel,
    /* IActivationFactory methods */
    factory_ActivateInstance,
};

struct buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG ref;

    UINT32 capacity;
    UINT32 length;
    BYTE data[];
};

C_ASSERT( offsetof( struct buffer, data ) <= sizeof( struct buffer ) );

static inline struct buffer *impl_from_IBuffer( IBuffer *iface )
{
    return CONTAINING_RECORD( iface, struct buffer, IBuffer_iface );
}

static HRESULT WINAPI buffer_QueryInterface( IBuffer *iface, REFIID iid, void **out )
{
    struct buffer *impl = impl_from_IBuffer( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IBuffer ))
    {
        *out = &impl->IBuffer_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    if (IsEqualGUID( iid, &IID_IBufferByteAccess ))
    {
        *out = &impl->IBufferByteAccess_iface;
        IInspectable_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI buffer_AddRef( IBuffer *iface )
{
    struct buffer *impl = impl_from_IBuffer( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p increasing refcount to %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI buffer_Release( IBuffer *iface )
{
    struct buffer *impl = impl_from_IBuffer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p decreasing refcount to %lu.\n", iface, ref );

    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI buffer_GetIids( IBuffer *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI buffer_GetRuntimeClassName( IBuffer *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI buffer_GetTrustLevel( IBuffer *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI buffer_get_Capacity( IBuffer *iface, UINT32 *value )
{
    struct buffer *impl = impl_from_IBuffer( iface );

    TRACE( "iface %p, value %p\n", iface, value );

    *value = impl->capacity;
    return S_OK;
}

static HRESULT WINAPI buffer_get_Length( IBuffer *iface, UINT32 *value )
{
    struct buffer *impl = impl_from_IBuffer( iface );

    TRACE( "iface %p, value %p\n", iface, value );

    *value = impl->length;
    return S_OK;
}

static HRESULT WINAPI buffer_put_Length( IBuffer *iface, UINT32 value )
{
    struct buffer *impl = impl_from_IBuffer( iface );

    TRACE( "iface %p, value %u\n", iface, value );

    if (value > impl->capacity) return E_INVALIDARG;

    impl->length = value;
    return S_OK;
}

static const struct IBufferVtbl buffer_vtbl =
{
    buffer_QueryInterface,
    buffer_AddRef,
    buffer_Release,
    /* IInspectable methods */
    buffer_GetIids,
    buffer_GetRuntimeClassName,
    buffer_GetTrustLevel,
    /* IBuffer methods */
    buffer_get_Capacity,
    buffer_get_Length,
    buffer_put_Length,
};

static inline struct buffer *impl_from_IBufferByteAccess( IBufferByteAccess *iface )
{
    return CONTAINING_RECORD( iface, struct buffer, IBufferByteAccess_iface );
}

static HRESULT WINAPI buffer_byte_access_QueryInterface( IBufferByteAccess *iface, REFIID iid, void **out )
{
    struct buffer *impl = impl_from_IBufferByteAccess( iface );
    return IBuffer_QueryInterface( &impl->IBuffer_iface, iid, out );
}

static ULONG WINAPI buffer_byte_access_AddRef( IBufferByteAccess *iface )
{
    struct buffer *impl = impl_from_IBufferByteAccess( iface );
    return IBuffer_AddRef( &impl->IBuffer_iface );
}

static ULONG WINAPI buffer_byte_access_Release( IBufferByteAccess *iface )
{
    struct buffer *impl = impl_from_IBufferByteAccess( iface );
    return IBuffer_Release( &impl->IBuffer_iface );
}

static HRESULT WINAPI buffer_byte_access_Buffer( IBufferByteAccess *iface, byte **value )
{
    struct buffer *impl = impl_from_IBufferByteAccess( iface );

    TRACE( "iface %p, value %p\n", iface, value );

    *value = impl->data;
    return S_OK;
}

static const struct IBufferByteAccessVtbl buffer_byte_access_vtbl =
{
    buffer_byte_access_QueryInterface,
    buffer_byte_access_AddRef,
    buffer_byte_access_Release,
    /* IBufferByteAccess methods */
    buffer_byte_access_Buffer,
};

DEFINE_IINSPECTABLE( buffer_factory_statics, IBufferFactory, struct buffer_factory_statics, IActivationFactory_iface )

HRESULT buffer_create_with_capacity( UINT32 capacity, IBuffer **value )
{
    struct buffer *impl;

    if (!value) return E_POINTER;
    *value = NULL;

    if (capacity > 0x7fffffffu) return E_INVALIDARG;
    if (!(impl = calloc( 1, offsetof( struct buffer, data[capacity] ) ))) return E_OUTOFMEMORY;

    impl->IBuffer_iface.lpVtbl = &buffer_vtbl;
    impl->IBufferByteAccess_iface.lpVtbl = &buffer_byte_access_vtbl;
    impl->ref = 1;
    impl->capacity = capacity;
    impl->length = 0;

    *value = &impl->IBuffer_iface;
    TRACE( "created IBuffer %p.\n", *value );
    return S_OK;
}

static HRESULT WINAPI buffer_factory_statics_Create( IBufferFactory *iface, UINT32 capacity, IBuffer **value )
{
    TRACE( "iface %p, capacity %u, value %p\n", iface, capacity, value );
    return buffer_create_with_capacity( capacity, value );
}

static const struct IBufferFactoryVtbl buffer_factory_statics_vtbl =
{
    buffer_factory_statics_QueryInterface,
    buffer_factory_statics_AddRef,
    buffer_factory_statics_Release,
    /* IInspectable methods */
    buffer_factory_statics_GetIids,
    buffer_factory_statics_GetRuntimeClassName,
    buffer_factory_statics_GetTrustLevel,
    /* IBufferFactory methods */
    buffer_factory_statics_Create,
};

DEFINE_IINSPECTABLE( buffer_statics, IBufferStatics, struct buffer_factory_statics, IActivationFactory_iface )

static HRESULT WINAPI buffer_statics_CreateCopyFromMemoryBuffer( IBufferStatics *iface,
        IMemoryBuffer *input, IBuffer **value )
{
    IMemoryBufferReference *ref = NULL;
    IMemoryBufferByteAccess *access = NULL;
    IBufferByteAccess *dst_access = NULL;
    IBuffer *buf = NULL;
    BYTE *src = NULL, *dst = NULL;
    UINT32 cap = 0;
    HRESULT hr;

    TRACE( "iface %p, input %p, value %p.\n", iface, input, value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!input) return E_INVALIDARG;

    if (FAILED(hr = IMemoryBuffer_CreateReference( input, &ref )))
        return hr;
    hr = IMemoryBufferReference_QueryInterface( ref, &IID_IMemoryBufferByteAccess, (void **)&access );
    if (SUCCEEDED(hr))
    {
        hr = IMemoryBufferByteAccess_GetBuffer( access, &src, &cap );
        IMemoryBufferByteAccess_Release( access );
    }
    if (SUCCEEDED(hr))
        hr = buffer_create_with_capacity( cap, &buf );
    if (SUCCEEDED(hr) && cap > 0 && src)
    {
        hr = IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&dst_access );
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer( dst_access, &dst );
            if (SUCCEEDED(hr))
            {
                memcpy( dst, src, cap );
                hr = IBuffer_put_Length( buf, cap );
            }
            IBufferByteAccess_Release( dst_access );
        }
    }
    IMemoryBufferReference_Release( ref );

    if (FAILED(hr))
    {
        if (buf) IBuffer_Release( buf );
        return hr;
    }

    *value = buf;
    return S_OK;
}

static HRESULT WINAPI buffer_statics_CreateMemoryBufferOverIBuffer( IBufferStatics *iface,
        IBuffer *input, IMemoryBuffer **value )
{
    TRACE( "iface %p, input %p, value %p.\n", iface, input, value );

    if (!value) return E_POINTER;
    *value = NULL;
    if (!input) return E_INVALIDARG;

    return memory_buffer_create_over_ibuffer( input, value );
}

static const struct IBufferStaticsVtbl buffer_statics_vtbl =
{
    buffer_statics_QueryInterface,
    buffer_statics_AddRef,
    buffer_statics_Release,
    buffer_statics_GetIids,
    buffer_statics_GetRuntimeClassName,
    buffer_statics_GetTrustLevel,
    buffer_statics_CreateCopyFromMemoryBuffer,
    buffer_statics_CreateMemoryBufferOverIBuffer,
};

static struct buffer_factory_statics buffer_factory_statics =
{
    {&factory_vtbl},
    {&buffer_factory_statics_vtbl},
    {&buffer_statics_vtbl},
    1,
};

IActivationFactory *buffer_activation_factory = &buffer_factory_statics.IActivationFactory_iface;

/***********************************************************************
 *      RoGetBufferMarshaler (wintypes.@)
 */
static HRESULT WINAPI buffer_marshaler_QueryInterface( IMarshal *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualIID( riid, &IID_IUnknown ) ||
        IsEqualIID( riid, &IID_IAgileObject ) ||
        IsEqualIID( riid, &IID_IMarshal ))
    {
        *out = iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI buffer_marshaler_AddRef( IMarshal *iface )
{
    return 2;
}

static ULONG WINAPI buffer_marshaler_Release( IMarshal *iface )
{
    return 1;
}

static HRESULT WINAPI buffer_marshaler_GetUnmarshalClass( IMarshal *iface, REFIID riid, void *pv,
        DWORD dest_context, void *dest_context_data, DWORD mshlflags, CLSID *cid )
{
    if (!cid) return E_POINTER;
    *cid = CLSID_BufferMarshaler;
    return S_OK;
}

static HRESULT WINAPI buffer_marshaler_GetMarshalSizeMax( IMarshal *iface, REFIID riid, void *pv,
        DWORD dest_context, void *dest_context_data, DWORD mshlflags, DWORD *size )
{
    IBuffer *buf = NULL;
    UINT32 len = 0;
    HRESULT hr;

    if (!size) return E_POINTER;
    if (!pv) return E_INVALIDARG;

    hr = IUnknown_QueryInterface( (IUnknown *)pv, &IID_IBuffer, (void **)&buf );
    if (FAILED(hr)) return hr;
    hr = IBuffer_get_Length( buf, &len );
    IBuffer_Release( buf );
    if (FAILED(hr)) return hr;
    if (len > 0x7fffffffu) return E_OUTOFMEMORY;

    *size = sizeof(UINT32) * 2 + len;
    return S_OK;
}

static HRESULT WINAPI buffer_marshaler_MarshalInterface( IMarshal *iface, IStream *stm, REFIID riid,
        void *pv, DWORD dest_context, void *dest_context_data, DWORD mshlflags )
{
    IBuffer *buf = NULL;
    IBufferByteAccess *access = NULL;
    UINT32 hdr[2];
    BYTE *ptr = NULL;
    ULONG written = 0;
    HRESULT hr;

    if (!stm || !pv) return E_INVALIDARG;

    if (FAILED(hr = IUnknown_QueryInterface( (IUnknown *)pv, &IID_IBuffer, (void **)&buf )))
        return hr;
    if (FAILED(hr = IBuffer_get_Capacity( buf, &hdr[0] )) ||
        FAILED(hr = IBuffer_get_Length( buf, &hdr[1] )))
    {
        IBuffer_Release( buf );
        return hr;
    }
    if (hdr[0] > 0x7fffffffu)
    {
        IBuffer_Release( buf );
        return E_OUTOFMEMORY;
    }
    if (hdr[1] > hdr[0])
    {
        IBuffer_Release( buf );
        return E_UNEXPECTED;
    }

    hr = IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&access );
    if (SUCCEEDED(hr))
    {
        hr = IBufferByteAccess_Buffer( access, &ptr );
        IBufferByteAccess_Release( access );
    }
    if (SUCCEEDED(hr) && hdr[1] > 0 && !ptr)
        hr = E_UNEXPECTED;
    if (SUCCEEDED(hr))
        hr = IStream_Write( stm, hdr, sizeof(hdr), &written );
    if (SUCCEEDED(hr) && written != sizeof(hdr))
        hr = E_FAIL;
    if (SUCCEEDED(hr) && hdr[1] > 0)
    {
        written = 0;
        hr = IStream_Write( stm, ptr, hdr[1], &written );
        if (SUCCEEDED(hr) && written != hdr[1])
            hr = E_FAIL;
    }

    IBuffer_Release( buf );
    return hr;
}

static HRESULT stream_read_exact( IStream *stm, void *dst, ULONG len )
{
    BYTE *out = dst;
    ULONG rem = len;

    while (rem > 0)
    {
        ULONG got = 0;
        HRESULT hr = IStream_Read( stm, out, rem, &got );
        if (FAILED(hr)) return hr;
        if (!got) return E_FAIL;
        out += got;
        rem -= got;
    }
    return S_OK;
}

static HRESULT WINAPI buffer_marshaler_UnmarshalInterface( IMarshal *iface, IStream *stm, REFIID riid, void **ppv )
{
    IBuffer *buf = NULL;
    IBufferByteAccess *access = NULL;
    UINT32 hdr[2];
    BYTE *ptr = NULL, *staged = NULL;
    STATSTG stat;
    ULARGE_INTEGER cur_pos;
    LARGE_INTEGER zero;
    BOOL stat_verified = FALSE;
    HRESULT hr;

    if (!ppv) return E_POINTER;
    *ppv = NULL;
    if (!stm || !riid) return E_INVALIDARG;

    if (FAILED(hr = stream_read_exact( stm, hdr, sizeof(hdr) )))
        return hr;
    if (hdr[1] > hdr[0] || hdr[0] > 0x7fffffffu)
        return E_FAIL;

    /* Validate stream has at least hdr[1] bytes available before allocating a large IBuffer. */
    zero.QuadPart = 0;
    cur_pos.QuadPart = 0;
    memset( &stat, 0, sizeof(stat) );
    if (SUCCEEDED(IStream_Stat( stm, &stat, STATFLAG_NONAME )) &&
        SUCCEEDED(IStream_Seek( stm, zero, STREAM_SEEK_CUR, &cur_pos )))
    {
        if (stat.cbSize.QuadPart < cur_pos.QuadPart ||
            stat.cbSize.QuadPart - cur_pos.QuadPart < hdr[1])
            return E_FAIL;
        stat_verified = TRUE;
    }

    /* For non-seekable streams with large payloads, read in bounded chunks first so a
     * short stream with a spoofed header cannot trigger a huge upfront allocation. */
    if (!stat_verified && hdr[1] > 65536)
    {
        ULONG cap = 65536, read_total = 0;
        if (!(staged = malloc( cap ))) return E_OUTOFMEMORY;
        while (read_total < hdr[1])
        {
            ULONG chunk = min( hdr[1] - read_total, 65536u ), got = 0;
            if (read_total + chunk > cap)
            {
                ULONG new_cap = (cap <= hdr[1] / 2) ? cap * 2 : hdr[1];
                BYTE *tmp = realloc( staged, new_cap );
                if (!tmp) { free( staged ); return E_OUTOFMEMORY; }
                staged = tmp;
                cap = new_cap;
            }
            hr = IStream_Read( stm, staged + read_total, chunk, &got );
            if (FAILED(hr) || !got)
            {
                free( staged );
                return FAILED(hr) ? hr : E_FAIL;
            }
            read_total += got;
        }
    }

    if (FAILED(hr = buffer_create_with_capacity( hdr[0], &buf )))
    {
        free( staged );
        return hr;
    }

    if (hdr[1] > 0)
    {
        hr = IBuffer_QueryInterface( buf, &IID_IBufferByteAccess, (void **)&access );
        if (SUCCEEDED(hr))
        {
            hr = IBufferByteAccess_Buffer( access, &ptr );
            IBufferByteAccess_Release( access );
        }
        if (SUCCEEDED(hr) && !ptr)
            hr = E_UNEXPECTED;
        if (SUCCEEDED(hr))
        {
            if (staged)
                memcpy( ptr, staged, hdr[1] );
            else
                hr = stream_read_exact( stm, ptr, hdr[1] );
        }
        if (SUCCEEDED(hr))
            hr = IBuffer_put_Length( buf, hdr[1] );
    }

    free( staged );
    if (SUCCEEDED(hr))
        hr = IBuffer_QueryInterface( buf, riid, ppv );
    IBuffer_Release( buf );
    return hr;
}

static HRESULT WINAPI buffer_marshaler_ReleaseMarshalData( IMarshal *iface, IStream *stm )
{
    return S_OK;
}

static HRESULT WINAPI buffer_marshaler_DisconnectObject( IMarshal *iface, DWORD reserved )
{
    return S_OK;
}

static const IMarshalVtbl buffer_marshaler_vtbl =
{
    buffer_marshaler_QueryInterface,
    buffer_marshaler_AddRef,
    buffer_marshaler_Release,
    buffer_marshaler_GetUnmarshalClass,
    buffer_marshaler_GetMarshalSizeMax,
    buffer_marshaler_MarshalInterface,
    buffer_marshaler_UnmarshalInterface,
    buffer_marshaler_ReleaseMarshalData,
    buffer_marshaler_DisconnectObject,
};

static IMarshal buffer_marshaler_instance = { &buffer_marshaler_vtbl };

static HRESULT WINAPI buffer_marshaler_cf_QueryInterface( IClassFactory *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualIID( riid, &IID_IUnknown ) || IsEqualIID( riid, &IID_IClassFactory ))
    {
        *out = iface;
        return S_OK;
    }
    if (IsEqualIID( riid, &IID_IMarshal ))
    {
        *out = &buffer_marshaler_instance;
        return S_OK;
    }
    return E_NOINTERFACE;
}

static ULONG WINAPI buffer_marshaler_cf_AddRef( IClassFactory *iface ) { return 2; }
static ULONG WINAPI buffer_marshaler_cf_Release( IClassFactory *iface ) { return 1; }

static HRESULT WINAPI buffer_marshaler_cf_CreateInstance( IClassFactory *iface, IUnknown *outer,
        REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    return IMarshal_QueryInterface( &buffer_marshaler_instance, riid, out );
}

static HRESULT WINAPI buffer_marshaler_cf_LockServer( IClassFactory *iface, BOOL lock )
{
    return S_OK;
}

static const IClassFactoryVtbl buffer_marshaler_cf_vtbl =
{
    buffer_marshaler_cf_QueryInterface,
    buffer_marshaler_cf_AddRef,
    buffer_marshaler_cf_Release,
    buffer_marshaler_cf_CreateInstance,
    buffer_marshaler_cf_LockServer,
};

static IClassFactory buffer_marshaler_cf = { &buffer_marshaler_cf_vtbl };

HRESULT buffer_marshaler_get_class_object( REFCLSID clsid, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualCLSID( clsid, &CLSID_BufferMarshaler ))
        return IClassFactory_QueryInterface( &buffer_marshaler_cf, riid, out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI RoGetBufferMarshaler( IMarshal **buffer_marshaler )
{
    TRACE( "(%p)\n", buffer_marshaler );

    if (!buffer_marshaler) return E_POINTER;
    *buffer_marshaler = &buffer_marshaler_instance;
    IMarshal_AddRef( *buffer_marshaler );
    return S_OK;
}
