/*
 * WinRT Windows.Foundation.Diagnostics LoggingChannel, LoggingActivity,
 * LoggingChannelOptions, LoggingOptions, and LoggingFields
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
#include <wctype.h>

#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(winrttracing);

/***********************************************************************
 *      RFC 3174 SHA-1 & RFC 4122 UUID v5 (TraceLogging provider ID)
 */
struct sha1_ctx
{
    UINT32 state[5];
    UINT64 count;
    BYTE buf[64];
};

static UINT32 sha1_rol( UINT32 v, unsigned int bits )
{
    return (v << bits) | (v >> (32 - bits));
}

static void sha1_transform( UINT32 state[5], const BYTE block[64] )
{
    UINT32 w[80], a, b, c, d, e, f, k, tmp;
    int i;

    for (i = 0; i < 16; i++)
    {
        w[i] = ((UINT32)block[i * 4] << 24) |
               ((UINT32)block[i * 4 + 1] << 16) |
               ((UINT32)block[i * 4 + 2] << 8) |
               ((UINT32)block[i * 4 + 3]);
    }
    for (i = 16; i < 80; i++)
        w[i] = sha1_rol( w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1 );

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];

    for (i = 0; i < 80; i++)
    {
        if (i < 20)      { f = (b & c) | ((~b) & d); k = 0x5a827999u; }
        else if (i < 40) { f = b ^ c ^ d;            k = 0x6ed9eba1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdcu; }
        else             { f = b ^ c ^ d;            k = 0xca62c1d6u; }
        tmp = sha1_rol( a, 5 ) + f + e + k + w[i];
        e = d; d = c; c = sha1_rol( b, 30 ); b = a; a = tmp;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

static void sha1_init( struct sha1_ctx *ctx )
{
    ctx->state[0] = 0x67452301u;
    ctx->state[1] = 0xefcdab89u;
    ctx->state[2] = 0x98badcfeu;
    ctx->state[3] = 0x10325476u;
    ctx->state[4] = 0xc3d2e1f0u;
    ctx->count = 0;
}

static void sha1_update( struct sha1_ctx *ctx, const BYTE *data, size_t len )
{
    size_t idx = (size_t)(ctx->count & 63);
    ctx->count += len;
    while (len)
    {
        size_t chunk = min( len, 64 - idx );
        memcpy( ctx->buf + idx, data, chunk );
        idx += chunk;
        data += chunk;
        len -= chunk;
        if (idx == 64)
        {
            sha1_transform( ctx->state, ctx->buf );
            idx = 0;
        }
    }
}

static void sha1_final( struct sha1_ctx *ctx, BYTE digest[20] )
{
    UINT64 bits = ctx->count * 8;
    BYTE pad = 0x80, zero = 0, len_be[8];
    int i;

    for (i = 0; i < 8; i++)
        len_be[i] = (BYTE)((bits >> ((7 - i) * 8)) & 0xff);

    sha1_update( ctx, &pad, 1 );
    while ((ctx->count & 63) != 56)
        sha1_update( ctx, &zero, 1 );
    sha1_update( ctx, len_be, 8 );

    for (i = 0; i < 5; i++)
    {
        digest[i * 4]     = (BYTE)((ctx->state[i] >> 24) & 0xff);
        digest[i * 4 + 1] = (BYTE)((ctx->state[i] >> 16) & 0xff);
        digest[i * 4 + 2] = (BYTE)((ctx->state[i] >> 8) & 0xff);
        digest[i * 4 + 3] = (BYTE)(ctx->state[i] & 0xff);
    }
}

static void derive_provider_id_from_name( HSTRING name, GUID *out )
{
    /* Microsoft TraceLogging / EventSource namespace {482c2db2-c390-47c8-87f8-1a15bfc130fb} */
    static const BYTE ns_bytes[16] =
    {
        0x48, 0x2c, 0x2d, 0xb2, 0xc3, 0x90, 0x47, 0xc8,
        0x87, 0xf8, 0x1a, 0x15, 0xbf, 0xc1, 0x30, 0xfb
    };
    struct sha1_ctx ctx;
    BYTE digest[20];
    UINT32 len = 0, i;
    const WCHAR *buf = WindowsGetStringRawBuffer( name, &len );

    sha1_init( &ctx );
    sha1_update( &ctx, ns_bytes, sizeof(ns_bytes) );
    for (i = 0; i < len; i++)
    {
        WCHAR ch = towupper( buf[i] );
        BYTE be[2] = { (BYTE)(ch >> 8), (BYTE)(ch & 0xff) };
        sha1_update( &ctx, be, 2 );
    }
    sha1_final( &ctx, digest );

    /* RFC 4122 v5 UUID */
    out->Data1 = ((UINT32)digest[0] << 24) | ((UINT32)digest[1] << 16) |
                 ((UINT32)digest[2] << 8)  | (UINT32)digest[3];
    out->Data2 = (UINT16)(((UINT16)digest[4] << 8) | digest[5]);
    out->Data3 = (UINT16)(((((UINT16)digest[6] << 8) | digest[7]) & 0x0fff) | 0x5000);
    digest[8] = (digest[8] & 0x3f) | 0x80;
    memcpy( out->Data4, digest + 8, 8 );
}

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LoggingChannelOptions
 */
struct logging_channel_options
{
    ILoggingChannelOptions ILoggingChannelOptions_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    GUID group;
};

static inline struct logging_channel_options *impl_from_ILoggingChannelOptions( ILoggingChannelOptions *iface )
{
    return CONTAINING_RECORD( iface, struct logging_channel_options, ILoggingChannelOptions_iface );
}

static HRESULT WINAPI lco_QueryInterface( ILoggingChannelOptions *iface, REFIID iid, void **out )
{
    struct logging_channel_options *impl = impl_from_ILoggingChannelOptions( iface );
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILoggingChannelOptions ))
    {
        *out = iface;
        ILoggingChannelOptions_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lco_AddRef( ILoggingChannelOptions *iface )
{
    struct logging_channel_options *impl = impl_from_ILoggingChannelOptions( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI lco_Release( ILoggingChannelOptions *iface )
{
    struct logging_channel_options *impl = impl_from_ILoggingChannelOptions( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI lco_GetIids( ILoggingChannelOptions *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_ILoggingChannelOptions };
    return tracing_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI lco_GetRuntimeClassName( ILoggingChannelOptions *iface, HSTRING *class_name )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannelOptions, class_name );
}

static HRESULT WINAPI lco_GetTrustLevel( ILoggingChannelOptions *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lco_get_Group( ILoggingChannelOptions *iface, GUID *value )
{
    struct logging_channel_options *impl = impl_from_ILoggingChannelOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->group;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lco_put_Group( ILoggingChannelOptions *iface, GUID value )
{
    struct logging_channel_options *impl = impl_from_ILoggingChannelOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->group = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILoggingChannelOptionsVtbl lco_vtbl =
{
    lco_QueryInterface,
    lco_AddRef,
    lco_Release,
    lco_GetIids,
    lco_GetRuntimeClassName,
    lco_GetTrustLevel,
    lco_get_Group,
    lco_put_Group,
};

static HRESULT logging_channel_options_create( GUID group, ILoggingChannelOptions **out )
{
    struct logging_channel_options *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->ILoggingChannelOptions_iface.lpVtbl = &lco_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->group = group;
    *out = &impl->ILoggingChannelOptions_iface;
    return S_OK;
}

struct lco_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingChannelOptionsFactory ILoggingChannelOptionsFactory_iface;
    IUnknown *ftm;
};

static struct lco_factory lco_factory_obj;

static HRESULT WINAPI lco_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &lco_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingChannelOptionsFactory ))
    {
        *out = &lco_factory_obj.ILoggingChannelOptionsFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &lco_factory_obj.ftm, (IUnknown *)&lco_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lco_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI lco_factory_Release( IActivationFactory *iface ) { return 1; }

static HRESULT WINAPI lco_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory, IID_ILoggingChannelOptionsFactory };
    return tracing_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI lco_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannelOptions, class_name );
}

static HRESULT WINAPI lco_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lco_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    ILoggingChannelOptions *opts = NULL;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    hr = logging_channel_options_create( GUID_NULL, &opts );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)opts;
    return hr;
}

static const IActivationFactoryVtbl lco_activation_factory_vtbl =
{
    lco_factory_QueryInterface,
    lco_factory_AddRef,
    lco_factory_Release,
    lco_factory_GetIids,
    lco_factory_GetRuntimeClassName,
    lco_factory_GetTrustLevel,
    lco_factory_ActivateInstance,
};

static HRESULT WINAPI lco_cf_QueryInterface( ILoggingChannelOptionsFactory *iface, REFIID iid, void **out )
{
    return lco_factory_QueryInterface( &lco_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI lco_cf_AddRef( ILoggingChannelOptionsFactory *iface ) { return 2; }
static ULONG WINAPI lco_cf_Release( ILoggingChannelOptionsFactory *iface ) { return 1; }
static HRESULT WINAPI lco_cf_GetIids( ILoggingChannelOptionsFactory *iface, ULONG *c, IID **i )
{
    return lco_factory_GetIids( &lco_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI lco_cf_GetRuntimeClassName( ILoggingChannelOptionsFactory *iface, HSTRING *n )
{
    return lco_factory_GetRuntimeClassName( &lco_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI lco_cf_GetTrustLevel( ILoggingChannelOptionsFactory *iface, TrustLevel *t )
{
    return lco_factory_GetTrustLevel( &lco_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI lco_cf_Create( ILoggingChannelOptionsFactory *iface, GUID group, ILoggingChannelOptions **value )
{
    TRACE( "(%p, %s, %p)\n", iface, debugstr_guid( &group ), value );
    return logging_channel_options_create( group, value );
}

static const ILoggingChannelOptionsFactoryVtbl lco_cf_vtbl =
{
    lco_cf_QueryInterface,
    lco_cf_AddRef,
    lco_cf_Release,
    lco_cf_GetIids,
    lco_cf_GetRuntimeClassName,
    lco_cf_GetTrustLevel,
    lco_cf_Create,
};

static struct lco_factory lco_factory_obj =
{
    { &lco_activation_factory_vtbl },
    { &lco_cf_vtbl },
    NULL,
};

IActivationFactory *logging_channel_options_factory = &lco_factory_obj.IActivationFactory_iface;

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LoggingOptions
 */
struct logging_options
{
    ILoggingOptions ILoggingOptions_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    INT64 keywords;
    INT32 tags;
    INT16 task;
    LoggingOpcode opcode;
    GUID activity_id;
    GUID related_activity_id;
};

static inline struct logging_options *impl_from_ILoggingOptions( ILoggingOptions *iface )
{
    return CONTAINING_RECORD( iface, struct logging_options, ILoggingOptions_iface );
}

static HRESULT WINAPI lo_QueryInterface( ILoggingOptions *iface, REFIID iid, void **out )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILoggingOptions ))
    {
        *out = iface;
        ILoggingOptions_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lo_AddRef( ILoggingOptions *iface )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI lo_Release( ILoggingOptions *iface )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI lo_GetIids( ILoggingOptions *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_ILoggingOptions };
    return tracing_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI lo_GetRuntimeClassName( ILoggingOptions *iface, HSTRING *class_name )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingOptions, class_name );
}

static HRESULT WINAPI lo_GetTrustLevel( ILoggingOptions *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lo_get_Keywords( ILoggingOptions *iface, INT64 *value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->keywords;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_Keywords( ILoggingOptions *iface, INT64 value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->keywords = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_Tags( ILoggingOptions *iface, INT32 *value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->tags;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_Tags( ILoggingOptions *iface, INT32 value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->tags = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_Task( ILoggingOptions *iface, INT16 *value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->task;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_Task( ILoggingOptions *iface, INT16 value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->task = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_Opcode( ILoggingOptions *iface, LoggingOpcode *value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->opcode;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_Opcode( ILoggingOptions *iface, LoggingOpcode value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->opcode = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_ActivityId( ILoggingOptions *iface, GUID *value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->activity_id;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_ActivityId( ILoggingOptions *iface, GUID value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->activity_id = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_get_RelatedActivityId( ILoggingOptions *iface, GUID *value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->related_activity_id;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lo_put_RelatedActivityId( ILoggingOptions *iface, GUID value )
{
    struct logging_options *impl = impl_from_ILoggingOptions( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->related_activity_id = value;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const ILoggingOptionsVtbl lo_vtbl =
{
    lo_QueryInterface,
    lo_AddRef,
    lo_Release,
    lo_GetIids,
    lo_GetRuntimeClassName,
    lo_GetTrustLevel,
    lo_get_Keywords,
    lo_put_Keywords,
    lo_get_Tags,
    lo_put_Tags,
    lo_get_Task,
    lo_put_Task,
    lo_get_Opcode,
    lo_put_Opcode,
    lo_get_ActivityId,
    lo_put_ActivityId,
    lo_get_RelatedActivityId,
    lo_put_RelatedActivityId,
};

static HRESULT logging_options_create( INT64 keywords, ILoggingOptions **out )
{
    struct logging_options *impl;
    if (!out) return E_POINTER;
    *out = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->ILoggingOptions_iface.lpVtbl = &lo_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->keywords = keywords;
    *out = &impl->ILoggingOptions_iface;
    return S_OK;
}

struct lo_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingOptionsFactory ILoggingOptionsFactory_iface;
    IUnknown *ftm;
};

static struct lo_factory lo_factory_obj;

static HRESULT WINAPI lo_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &lo_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingOptionsFactory ))
    {
        *out = &lo_factory_obj.ILoggingOptionsFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &lo_factory_obj.ftm, (IUnknown *)&lo_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lo_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI lo_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI lo_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory, IID_ILoggingOptionsFactory };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI lo_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingOptions, n );
}
static HRESULT WINAPI lo_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI lo_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    ILoggingOptions *opts = NULL;
    HRESULT hr;
    if (!instance) return E_POINTER;
    *instance = NULL;
    hr = logging_options_create( 0, &opts );
    if (SUCCEEDED(hr)) *instance = (IInspectable *)opts;
    return hr;
}

static const IActivationFactoryVtbl lo_activation_factory_vtbl =
{
    lo_factory_QueryInterface,
    lo_factory_AddRef,
    lo_factory_Release,
    lo_factory_GetIids,
    lo_factory_GetRuntimeClassName,
    lo_factory_GetTrustLevel,
    lo_factory_ActivateInstance,
};

static HRESULT WINAPI lo_cf_QueryInterface( ILoggingOptionsFactory *iface, REFIID iid, void **out )
{
    return lo_factory_QueryInterface( &lo_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI lo_cf_AddRef( ILoggingOptionsFactory *iface ) { return 2; }
static ULONG WINAPI lo_cf_Release( ILoggingOptionsFactory *iface ) { return 1; }
static HRESULT WINAPI lo_cf_GetIids( ILoggingOptionsFactory *iface, ULONG *c, IID **i )
{
    return lo_factory_GetIids( &lo_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI lo_cf_GetRuntimeClassName( ILoggingOptionsFactory *iface, HSTRING *n )
{
    return lo_factory_GetRuntimeClassName( &lo_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI lo_cf_GetTrustLevel( ILoggingOptionsFactory *iface, TrustLevel *t )
{
    return lo_factory_GetTrustLevel( &lo_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI lo_cf_CreateWithKeywords( ILoggingOptionsFactory *iface, INT64 keywords, ILoggingOptions **value )
{
    return logging_options_create( keywords, value );
}

static const ILoggingOptionsFactoryVtbl lo_cf_vtbl =
{
    lo_cf_QueryInterface,
    lo_cf_AddRef,
    lo_cf_Release,
    lo_cf_GetIids,
    lo_cf_GetRuntimeClassName,
    lo_cf_GetTrustLevel,
    lo_cf_CreateWithKeywords,
};

static struct lo_factory lo_factory_obj =
{
    { &lo_activation_factory_vtbl },
    { &lo_cf_vtbl },
    NULL,
};

IActivationFactory *logging_options_factory = &lo_factory_obj.IActivationFactory_iface;

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LoggingFields
 */
struct logging_fields
{
    ILoggingFields ILoggingFields_iface;
    LONG ref;
    IUnknown *ftm;
    SRWLOCK lock;
    UINT32 struct_depth;
    WCHAR *summary;
    size_t len;
    size_t cap;
};

static inline struct logging_fields *impl_from_ILoggingFields( ILoggingFields *iface )
{
    return CONTAINING_RECORD( iface, struct logging_fields, ILoggingFields_iface );
}

static HRESULT lf_append_text_locked( struct logging_fields *impl, const WCHAR *text )
{
    size_t add_len = wcslen( text );
    size_t need = impl->len + add_len + 2;
    if (need > impl->cap)
    {
        size_t new_cap = impl->cap ? impl->cap * 2 : 256;
        WCHAR *tmp;
        while (new_cap < need) new_cap *= 2;
        tmp = realloc( impl->summary, new_cap * sizeof(WCHAR) );
        if (!tmp) return E_OUTOFMEMORY;
        impl->summary = tmp;
        impl->cap = new_cap;
    }
    if (impl->len) impl->summary[impl->len++] = ';';
    memcpy( impl->summary + impl->len, text, (add_len + 1) * sizeof(WCHAR) );
    impl->len += add_len;
    return S_OK;
}

static HRESULT lf_record_field( struct logging_fields *impl, HSTRING name, const WCHAR *val_str )
{
    WCHAR buf[256];
    const WCHAR *name_w = name ? WindowsGetStringRawBuffer( name, NULL ) : L"";
    HRESULT hr;

    swprintf( buf, ARRAY_SIZE(buf), L"%s=%s", name_w, val_str ? val_str : L"" );
    AcquireSRWLockExclusive( &impl->lock );
    hr = lf_append_text_locked( impl, buf );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static const ILoggingFieldsVtbl lf_vtbl;

const WCHAR *logging_fields_get_summary( ILoggingFields *fields )
{
    struct logging_fields *impl;
    if (!fields || fields->lpVtbl != &lf_vtbl) return L"";
    impl = impl_from_ILoggingFields( fields );
    return impl->summary ? impl->summary : L"";
}

static HRESULT WINAPI lf_QueryInterface( ILoggingFields *iface, REFIID iid, void **out )
{
    struct logging_fields *impl = impl_from_ILoggingFields( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILoggingFields ))
    {
        *out = iface;
        ILoggingFields_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lf_AddRef( ILoggingFields *iface )
{
    struct logging_fields *impl = impl_from_ILoggingFields( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI lf_Release( ILoggingFields *iface )
{
    struct logging_fields *impl = impl_from_ILoggingFields( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        free( impl->summary );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI lf_GetIids( ILoggingFields *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_ILoggingFields };
    return tracing_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI lf_GetRuntimeClassName( ILoggingFields *iface, HSTRING *class_name )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingFields, class_name );
}

static HRESULT WINAPI lf_GetTrustLevel( ILoggingFields *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lf_Clear( ILoggingFields *iface )
{
    struct logging_fields *impl = impl_from_ILoggingFields( iface );
    AcquireSRWLockExclusive( &impl->lock );
    impl->len = 0;
    impl->struct_depth = 0;
    if (impl->summary) impl->summary[0] = 0;
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lf_BeginStructWithTags( ILoggingFields *iface, HSTRING name, INT32 tags )
{
    struct logging_fields *impl = impl_from_ILoggingFields( iface );
    WCHAR buf[128];
    const WCHAR *name_w = name ? WindowsGetStringRawBuffer( name, NULL ) : L"";
    HRESULT hr;

    swprintf( buf, ARRAY_SIZE(buf), L"%s{", name_w );
    AcquireSRWLockExclusive( &impl->lock );
    impl->struct_depth++;
    hr = lf_append_text_locked( impl, buf );
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI lf_BeginStruct( ILoggingFields *iface, HSTRING name )
{
    return lf_BeginStructWithTags( iface, name, 0 );
}

static HRESULT WINAPI lf_EndStruct( ILoggingFields *iface )
{
    struct logging_fields *impl = impl_from_ILoggingFields( iface );
    HRESULT hr = S_OK;
    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->struct_depth)
        hr = E_ILLEGAL_METHOD_CALL;
    else
    {
        impl->struct_depth--;
        hr = lf_append_text_locked( impl, L"}" );
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return hr;
}

static HRESULT WINAPI lf_AddEmptyWithFormatAndTags( ILoggingFields *iface, HSTRING name, LoggingFieldFormat format, INT32 tags )
{
    return lf_record_field( impl_from_ILoggingFields( iface ), name, L"(empty)" );
}
static HRESULT WINAPI lf_AddEmptyWithFormat( ILoggingFields *iface, HSTRING name, LoggingFieldFormat format )
{
    return lf_AddEmptyWithFormatAndTags( iface, name, format, 0 );
}
static HRESULT WINAPI lf_AddEmpty( ILoggingFields *iface, HSTRING name )
{
    return lf_AddEmptyWithFormatAndTags( iface, name, LoggingFieldFormat_Default, 0 );
}

#define DEFINE_LF_SCALAR( TName, CType, FmtExpr ) \
static HRESULT WINAPI lf_Add##TName##WithFormatAndTags( ILoggingFields *iface, HSTRING name, CType value, LoggingFieldFormat format, INT32 tags ) \
{ \
    WCHAR vbuf[128]; \
    FmtExpr; \
    return lf_record_field( impl_from_ILoggingFields( iface ), name, vbuf ); \
} \
static HRESULT WINAPI lf_Add##TName##WithFormat( ILoggingFields *iface, HSTRING name, CType value, LoggingFieldFormat format ) \
{ \
    return lf_Add##TName##WithFormatAndTags( iface, name, value, format, 0 ); \
} \
static HRESULT WINAPI lf_Add##TName( ILoggingFields *iface, HSTRING name, CType value ) \
{ \
    return lf_Add##TName##WithFormatAndTags( iface, name, value, LoggingFieldFormat_Default, 0 ); \
}

#define DEFINE_LF_ARRAY( TName, CType ) \
static HRESULT WINAPI lf_Add##TName##ArrayWithFormatAndTags( ILoggingFields *iface, HSTRING name, UINT32 size, CType *value, LoggingFieldFormat format, INT32 tags ) \
{ \
    WCHAR vbuf[64]; \
    if (size && !value) return E_INVALIDARG; \
    swprintf( vbuf, ARRAY_SIZE(vbuf), L"[%u]", size ); \
    return lf_record_field( impl_from_ILoggingFields( iface ), name, vbuf ); \
} \
static HRESULT WINAPI lf_Add##TName##ArrayWithFormat( ILoggingFields *iface, HSTRING name, UINT32 size, CType *value, LoggingFieldFormat format ) \
{ \
    return lf_Add##TName##ArrayWithFormatAndTags( iface, name, size, value, format, 0 ); \
} \
static HRESULT WINAPI lf_Add##TName##Array( ILoggingFields *iface, HSTRING name, UINT32 size, CType *value ) \
{ \
    return lf_Add##TName##ArrayWithFormatAndTags( iface, name, size, value, LoggingFieldFormat_Default, 0 ); \
}

DEFINE_LF_SCALAR( UInt8, BYTE, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%u", (unsigned)value ) )
DEFINE_LF_ARRAY( UInt8, BYTE )
DEFINE_LF_SCALAR( Int16, INT16, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%d", (int)value ) )
DEFINE_LF_ARRAY( Int16, INT16 )
DEFINE_LF_SCALAR( UInt16, UINT16, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%u", (unsigned)value ) )
DEFINE_LF_ARRAY( UInt16, UINT16 )
DEFINE_LF_SCALAR( Int32, INT32, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%d", (int)value ) )
DEFINE_LF_ARRAY( Int32, INT32 )
DEFINE_LF_SCALAR( UInt32, UINT32, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%u", (unsigned)value ) )
DEFINE_LF_ARRAY( UInt32, UINT32 )
DEFINE_LF_SCALAR( Int64, INT64, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%I64d", value ) )
DEFINE_LF_ARRAY( Int64, INT64 )
DEFINE_LF_SCALAR( UInt64, UINT64, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%I64u", value ) )
DEFINE_LF_ARRAY( UInt64, UINT64 )
DEFINE_LF_SCALAR( Single, FLOAT, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%g", (double)value ) )
DEFINE_LF_ARRAY( Single, FLOAT )
DEFINE_LF_SCALAR( Double, DOUBLE, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%g", value ) )
DEFINE_LF_ARRAY( Double, DOUBLE )
DEFINE_LF_SCALAR( Char16, WCHAR, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%c", value ) )
DEFINE_LF_ARRAY( Char16, WCHAR )
DEFINE_LF_SCALAR( Boolean, boolean, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%s", value ? L"true" : L"false" ) )
DEFINE_LF_ARRAY( Boolean, boolean )
DEFINE_LF_SCALAR( String, HSTRING, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%.120s", value ? WindowsGetStringRawBuffer( value, NULL ) : L"" ) )
DEFINE_LF_ARRAY( String, HSTRING )
DEFINE_LF_SCALAR( Guid, GUID, swprintf( vbuf, ARRAY_SIZE(vbuf), L"{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}",
    (unsigned)value.Data1, (unsigned)value.Data2, (unsigned)value.Data3,
    value.Data4[0], value.Data4[1], value.Data4[2], value.Data4[3],
    value.Data4[4], value.Data4[5], value.Data4[6], value.Data4[7] ) )
DEFINE_LF_ARRAY( Guid, GUID )
DEFINE_LF_SCALAR( DateTime, DateTime, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%I64d", value.UniversalTime ) )
DEFINE_LF_ARRAY( DateTime, DateTime )
DEFINE_LF_SCALAR( TimeSpan, TimeSpan, swprintf( vbuf, ARRAY_SIZE(vbuf), L"%I64d", value.Duration ) )
DEFINE_LF_ARRAY( TimeSpan, TimeSpan )
DEFINE_LF_SCALAR( Point, Point, swprintf( vbuf, ARRAY_SIZE(vbuf), L"(%g,%g)", (double)value.X, (double)value.Y ) )
DEFINE_LF_ARRAY( Point, Point )
DEFINE_LF_SCALAR( Size, Size, swprintf( vbuf, ARRAY_SIZE(vbuf), L"(%g,%g)", (double)value.Width, (double)value.Height ) )
DEFINE_LF_ARRAY( Size, Size )
DEFINE_LF_SCALAR( Rect, Rect, swprintf( vbuf, ARRAY_SIZE(vbuf), L"(%g,%g,%g,%g)", (double)value.X, (double)value.Y, (double)value.Width, (double)value.Height ) )
DEFINE_LF_ARRAY( Rect, Rect )

#define LF_VTBL_TYPE( TName ) \
    lf_Add##TName, \
    lf_Add##TName##WithFormat, \
    lf_Add##TName##WithFormatAndTags, \
    lf_Add##TName##Array, \
    lf_Add##TName##ArrayWithFormat, \
    lf_Add##TName##ArrayWithFormatAndTags

static const ILoggingFieldsVtbl lf_vtbl =
{
    lf_QueryInterface,
    lf_AddRef,
    lf_Release,
    lf_GetIids,
    lf_GetRuntimeClassName,
    lf_GetTrustLevel,
    lf_Clear,
    lf_BeginStruct,
    lf_BeginStructWithTags,
    lf_EndStruct,
    lf_AddEmpty,
    lf_AddEmptyWithFormat,
    lf_AddEmptyWithFormatAndTags,
    LF_VTBL_TYPE( UInt8 ),
    LF_VTBL_TYPE( Int16 ),
    LF_VTBL_TYPE( UInt16 ),
    LF_VTBL_TYPE( Int32 ),
    LF_VTBL_TYPE( UInt32 ),
    LF_VTBL_TYPE( Int64 ),
    LF_VTBL_TYPE( UInt64 ),
    LF_VTBL_TYPE( Single ),
    LF_VTBL_TYPE( Double ),
    LF_VTBL_TYPE( Char16 ),
    LF_VTBL_TYPE( Boolean ),
    LF_VTBL_TYPE( String ),
    LF_VTBL_TYPE( Guid ),
    LF_VTBL_TYPE( DateTime ),
    LF_VTBL_TYPE( TimeSpan ),
    LF_VTBL_TYPE( Point ),
    LF_VTBL_TYPE( Size ),
    LF_VTBL_TYPE( Rect ),
};

static HRESULT WINAPI lf_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = iface;
        return S_OK;
    }
    return E_NOINTERFACE;
}
static ULONG WINAPI lf_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI lf_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI lf_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI lf_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingFields, n );
}
static HRESULT WINAPI lf_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI lf_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct logging_fields *impl;
    if (!instance) return E_POINTER;
    *instance = NULL;
    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->ILoggingFields_iface.lpVtbl = &lf_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    *instance = (IInspectable *)&impl->ILoggingFields_iface;
    return S_OK;
}

static const IActivationFactoryVtbl lf_factory_vtbl =
{
    lf_factory_QueryInterface,
    lf_factory_AddRef,
    lf_factory_Release,
    lf_factory_GetIids,
    lf_factory_GetRuntimeClassName,
    lf_factory_GetTrustLevel,
    lf_factory_ActivateInstance,
};

static IActivationFactory lf_factory_obj = { &lf_factory_vtbl };
IActivationFactory *logging_fields_factory = &lf_factory_obj;

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LoggingChannel
 */
struct lc_enabled_handler
{
    struct list entry;
    INT64 token;
    ITypedEventHandler_ILoggingChannel_IInspectable *handler;
};

struct lc_session_attachment
{
    struct list entry;
    void *session_ctx;
    tracing_session_record_fn record_fn;
    LoggingLevel max_level;
};

struct logging_channel
{
    ILoggingChannel ILoggingChannel_iface;
    ILoggingChannel2 ILoggingChannel2_iface;
    ILoggingTarget ILoggingTarget_iface;
    IClosable IClosable_iface;
    LONG ref;
    IUnknown *ftm;

    SRWLOCK lock;
    HSTRING name;
    GUID id;
    GUID group_id;
    BOOL closed;
    BOOL enabled;
    LoggingLevel level;
    struct list enabled_handlers;
    INT64 next_token;
    struct list sessions;
};

static const ILoggingChannelVtbl lc_vtbl;

static inline struct logging_channel *impl_from_ILoggingChannel( ILoggingChannel *iface )
{
    return CONTAINING_RECORD( iface, struct logging_channel, ILoggingChannel_iface );
}
static inline struct logging_channel *impl_from_ILoggingChannel2( ILoggingChannel2 *iface )
{
    return CONTAINING_RECORD( iface, struct logging_channel, ILoggingChannel2_iface );
}
static inline struct logging_channel *impl_from_ILoggingTarget( ILoggingTarget *iface )
{
    return CONTAINING_RECORD( iface, struct logging_channel, ILoggingTarget_iface );
}
static inline struct logging_channel *impl_from_lc_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct logging_channel, IClosable_iface );
}

static void lc_fire_logging_enabled( struct logging_channel *impl )
{
    ITypedEventHandler_ILoggingChannel_IInspectable **snap = NULL;
    struct lc_enabled_handler *entry;
    size_t count = 0, i = 0, j;

    AcquireSRWLockShared( &impl->lock );
    count = list_count( &impl->enabled_handlers );
    if (count)
    {
        snap = malloc( count * sizeof(*snap) );
        if (snap)
        {
            LIST_FOR_EACH_ENTRY( entry, &impl->enabled_handlers, struct lc_enabled_handler, entry )
            {
                ITypedEventHandler_ILoggingChannel_IInspectable_AddRef( entry->handler );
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

    ILoggingChannel_AddRef( &impl->ILoggingChannel_iface );
    for (j = 0; j < i; j++)
    {
        ITypedEventHandler_ILoggingChannel_IInspectable_Invoke( snap[j], &impl->ILoggingChannel_iface, NULL );
        ITypedEventHandler_ILoggingChannel_IInspectable_Release( snap[j] );
    }
    ILoggingChannel_Release( &impl->ILoggingChannel_iface );
    free( snap );
}

static void lc_recompute_enabled_locked( struct logging_channel *impl )
{
    struct lc_session_attachment *att;
    BOOL any = FALSE;
    LoggingLevel min_level = LoggingLevel_Critical;

    LIST_FOR_EACH_ENTRY( att, &impl->sessions, struct lc_session_attachment, entry )
    {
        any = TRUE;
        if (att->max_level < min_level)
            min_level = att->max_level;
    }
    impl->enabled = any && !impl->closed;
    impl->level = any ? min_level : LoggingLevel_Verbose;
}

static void lc_dispatch_record( struct logging_channel *impl, LoggingLevel level,
                                const WCHAR *event_name, const WCHAR *details )
{
    struct lc_session_attachment *att;
    const WCHAR *chan_name;

    AcquireSRWLockShared( &impl->lock );
    chan_name = impl->name ? WindowsGetStringRawBuffer( impl->name, NULL ) : L"";
    TRACE( "[%s] level=%d event=%s details=%s\n", debugstr_w( chan_name ), level,
           debugstr_w( event_name ), debugstr_w( details ) );
    LIST_FOR_EACH_ENTRY( att, &impl->sessions, struct lc_session_attachment, entry )
    {
        if (level >= att->max_level && att->record_fn)
            att->record_fn( att->session_ctx, level, chan_name, event_name, details );
    }
    ReleaseSRWLockShared( &impl->lock );
}

HRESULT logging_channel_attach_session( ILoggingChannel *channel, void *session_ctx,
                                        tracing_session_record_fn record_fn, LoggingLevel max_level )
{
    struct logging_channel *impl;
    struct lc_session_attachment *att;
    BOOL found = FALSE;

    if (!channel) return E_INVALIDARG;
    if (channel->lpVtbl != &lc_vtbl) return S_OK;

    impl = impl_from_ILoggingChannel( channel );
    AcquireSRWLockExclusive( &impl->lock );
    if (impl->closed)
    {
        ReleaseSRWLockExclusive( &impl->lock );
        return RO_E_CLOSED;
    }
    LIST_FOR_EACH_ENTRY( att, &impl->sessions, struct lc_session_attachment, entry )
    {
        if (att->session_ctx == session_ctx)
        {
            att->max_level = max_level;
            att->record_fn = record_fn;
            found = TRUE;
            break;
        }
    }
    if (!found)
    {
        att = calloc( 1, sizeof(*att) );
        if (!att)
        {
            ReleaseSRWLockExclusive( &impl->lock );
            return E_OUTOFMEMORY;
        }
        att->session_ctx = session_ctx;
        att->record_fn = record_fn;
        att->max_level = max_level;
        list_add_tail( &impl->sessions, &att->entry );
    }
    lc_recompute_enabled_locked( impl );
    ReleaseSRWLockExclusive( &impl->lock );

    lc_fire_logging_enabled( impl );
    return S_OK;
}

HRESULT logging_channel_detach_session( ILoggingChannel *channel, void *session_ctx )
{
    struct logging_channel *impl;
    struct lc_session_attachment *att, *found = NULL;

    if (!channel) return E_INVALIDARG;
    if (channel->lpVtbl != &lc_vtbl) return S_OK;

    impl = impl_from_ILoggingChannel( channel );
    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( att, &impl->sessions, struct lc_session_attachment, entry )
    {
        if (att->session_ctx == session_ctx)
        {
            list_remove( &att->entry );
            found = att;
            break;
        }
    }
    lc_recompute_enabled_locked( impl );
    ReleaseSRWLockExclusive( &impl->lock );

    if (found)
    {
        free( found );
        lc_fire_logging_enabled( impl );
    }
    return S_OK;
}

static HRESULT WINAPI lc_QueryInterface( ILoggingChannel *iface, REFIID iid, void **out )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILoggingChannel ))
    {
        *out = &impl->ILoggingChannel_iface;
        ILoggingChannel_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingChannel2 ))
    {
        *out = &impl->ILoggingChannel2_iface;
        ILoggingChannel_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingTarget ))
    {
        *out = &impl->ILoggingTarget_iface;
        ILoggingChannel_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        ILoggingChannel_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );

    WARN( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI lc_AddRef( ILoggingChannel *iface )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI lc_Release( ILoggingChannel *iface )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct lc_enabled_handler *h, *h_next;
        struct lc_session_attachment *s, *s_next;

        LIST_FOR_EACH_ENTRY_SAFE( h, h_next, &impl->enabled_handlers, struct lc_enabled_handler, entry )
        {
            list_remove( &h->entry );
            ITypedEventHandler_ILoggingChannel_IInspectable_Release( h->handler );
            free( h );
        }
        LIST_FOR_EACH_ENTRY_SAFE( s, s_next, &impl->sessions, struct lc_session_attachment, entry )
        {
            list_remove( &s->entry );
            free( s );
        }
        WindowsDeleteString( impl->name );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI lc_GetIids( ILoggingChannel *iface, ULONG *iid_count, IID **iids )
{
    const IID list[] = { IID_ILoggingChannel, IID_IClosable, IID_ILoggingChannel2, IID_ILoggingTarget };
    return tracing_copy_iids( list, ARRAY_SIZE(list), iid_count, iids );
}

static HRESULT WINAPI lc_GetRuntimeClassName( ILoggingChannel *iface, HSTRING *class_name )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannel, class_name );
}

static HRESULT WINAPI lc_GetTrustLevel( ILoggingChannel *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI lc_get_Name( ILoggingChannel *iface, HSTRING *value )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->name, value );
}

static HRESULT WINAPI lc_get_Enabled( ILoggingChannel *iface, boolean *value )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->enabled ? TRUE : FALSE;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lc_get_Level( ILoggingChannel *iface, LoggingLevel *value )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    if (!value) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *value = impl->level;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lc_LogMessageWithLevel( ILoggingChannel *iface, HSTRING event_string, LoggingLevel level )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    const WCHAR *msg = event_string ? WindowsGetStringRawBuffer( event_string, NULL ) : L"";
    if (impl->closed) return RO_E_CLOSED;
    lc_dispatch_record( impl, level, L"Message", msg );
    return S_OK;
}

static HRESULT WINAPI lc_LogMessage( ILoggingChannel *iface, HSTRING event_string )
{
    return lc_LogMessageWithLevel( iface, event_string, LoggingLevel_Verbose );
}

static HRESULT WINAPI lc_LogValuePairWithLevel( ILoggingChannel *iface, HSTRING value1, INT32 value2, LoggingLevel level )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    WCHAR buf[256];
    const WCHAR *s = value1 ? WindowsGetStringRawBuffer( value1, NULL ) : L"";
    if (impl->closed) return RO_E_CLOSED;
    swprintf( buf, ARRAY_SIZE(buf), L"%.200s=%d", s, (int)value2 );
    lc_dispatch_record( impl, level, L"ValuePair", buf );
    return S_OK;
}

static HRESULT WINAPI lc_LogValuePair( ILoggingChannel *iface, HSTRING value1, INT32 value2 )
{
    return lc_LogValuePairWithLevel( iface, value1, value2, LoggingLevel_Verbose );
}

static HRESULT WINAPI lc_add_LoggingEnabled( ILoggingChannel *iface,
                                             ITypedEventHandler_ILoggingChannel_IInspectable *handler,
                                             EventRegistrationToken *token )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    struct lc_enabled_handler *entry;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    entry = calloc( 1, sizeof(*entry) );
    if (!entry) return E_OUTOFMEMORY;
    ITypedEventHandler_ILoggingChannel_IInspectable_AddRef( handler );
    entry->handler = handler;

    AcquireSRWLockExclusive( &impl->lock );
    entry->token = ++impl->next_token;
    list_add_tail( &impl->enabled_handlers, &entry->entry );
    ReleaseSRWLockExclusive( &impl->lock );

    token->value = entry->token;
    return S_OK;
}

static HRESULT WINAPI lc_remove_LoggingEnabled( ILoggingChannel *iface, EventRegistrationToken token )
{
    struct logging_channel *impl = impl_from_ILoggingChannel( iface );
    struct lc_enabled_handler *entry, *found = NULL;

    AcquireSRWLockExclusive( &impl->lock );
    LIST_FOR_EACH_ENTRY( entry, &impl->enabled_handlers, struct lc_enabled_handler, entry )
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
        ITypedEventHandler_ILoggingChannel_IInspectable_Release( found->handler );
        free( found );
    }
    return S_OK;
}

static const ILoggingChannelVtbl lc_vtbl =
{
    lc_QueryInterface,
    lc_AddRef,
    lc_Release,
    lc_GetIids,
    lc_GetRuntimeClassName,
    lc_GetTrustLevel,
    lc_get_Name,
    lc_get_Enabled,
    lc_get_Level,
    lc_LogMessage,
    lc_LogMessageWithLevel,
    lc_LogValuePair,
    lc_LogValuePairWithLevel,
    lc_add_LoggingEnabled,
    lc_remove_LoggingEnabled,
};

static HRESULT WINAPI lc2_QueryInterface( ILoggingChannel2 *iface, REFIID iid, void **out )
{
    return lc_QueryInterface( &impl_from_ILoggingChannel2( iface )->ILoggingChannel_iface, iid, out );
}
static ULONG WINAPI lc2_AddRef( ILoggingChannel2 *iface )
{
    return lc_AddRef( &impl_from_ILoggingChannel2( iface )->ILoggingChannel_iface );
}
static ULONG WINAPI lc2_Release( ILoggingChannel2 *iface )
{
    return lc_Release( &impl_from_ILoggingChannel2( iface )->ILoggingChannel_iface );
}
static HRESULT WINAPI lc2_GetIids( ILoggingChannel2 *iface, ULONG *c, IID **i )
{
    return lc_GetIids( &impl_from_ILoggingChannel2( iface )->ILoggingChannel_iface, c, i );
}
static HRESULT WINAPI lc2_GetRuntimeClassName( ILoggingChannel2 *iface, HSTRING *n )
{
    return lc_GetRuntimeClassName( &impl_from_ILoggingChannel2( iface )->ILoggingChannel_iface, n );
}
static HRESULT WINAPI lc2_GetTrustLevel( ILoggingChannel2 *iface, TrustLevel *t )
{
    return lc_GetTrustLevel( &impl_from_ILoggingChannel2( iface )->ILoggingChannel_iface, t );
}
static HRESULT WINAPI lc2_get_Id( ILoggingChannel2 *iface, GUID *value )
{
    struct logging_channel *impl = impl_from_ILoggingChannel2( iface );
    if (!value) return E_POINTER;
    *value = impl->id;
    return S_OK;
}

static const ILoggingChannel2Vtbl lc2_vtbl =
{
    lc2_QueryInterface,
    lc2_AddRef,
    lc2_Release,
    lc2_GetIids,
    lc2_GetRuntimeClassName,
    lc2_GetTrustLevel,
    lc2_get_Id,
};

static HRESULT WINAPI lct_QueryInterface( ILoggingTarget *iface, REFIID iid, void **out )
{
    return lc_QueryInterface( &impl_from_ILoggingTarget( iface )->ILoggingChannel_iface, iid, out );
}
static ULONG WINAPI lct_AddRef( ILoggingTarget *iface )
{
    return lc_AddRef( &impl_from_ILoggingTarget( iface )->ILoggingChannel_iface );
}
static ULONG WINAPI lct_Release( ILoggingTarget *iface )
{
    return lc_Release( &impl_from_ILoggingTarget( iface )->ILoggingChannel_iface );
}
static HRESULT WINAPI lct_GetIids( ILoggingTarget *iface, ULONG *c, IID **i )
{
    return lc_GetIids( &impl_from_ILoggingTarget( iface )->ILoggingChannel_iface, c, i );
}
static HRESULT WINAPI lct_GetRuntimeClassName( ILoggingTarget *iface, HSTRING *n )
{
    return lc_GetRuntimeClassName( &impl_from_ILoggingTarget( iface )->ILoggingChannel_iface, n );
}
static HRESULT WINAPI lct_GetTrustLevel( ILoggingTarget *iface, TrustLevel *t )
{
    return lc_GetTrustLevel( &impl_from_ILoggingTarget( iface )->ILoggingChannel_iface, t );
}

static HRESULT WINAPI lct_IsEnabled( ILoggingTarget *iface, boolean *result )
{
    struct logging_channel *impl = impl_from_ILoggingTarget( iface );
    if (!result) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *result = impl->enabled ? TRUE : FALSE;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lct_IsEnabledWithLevel( ILoggingTarget *iface, LoggingLevel level, boolean *result )
{
    struct logging_channel *impl = impl_from_ILoggingTarget( iface );
    if (!result) return E_POINTER;
    AcquireSRWLockShared( &impl->lock );
    *result = (impl->enabled && level >= impl->level) ? TRUE : FALSE;
    ReleaseSRWLockShared( &impl->lock );
    return S_OK;
}

static HRESULT WINAPI lct_IsEnabledWithLevelAndKeywords( ILoggingTarget *iface, LoggingLevel level, INT64 keywords, boolean *result )
{
    return lct_IsEnabledWithLevel( iface, level, result );
}

static HRESULT WINAPI lct_LogEventWithFieldsAndOptions( ILoggingTarget *iface, HSTRING event_name,
                                                        ILoggingFields *fields, LoggingLevel level,
                                                        ILoggingOptions *options )
{
    struct logging_channel *impl = impl_from_ILoggingTarget( iface );
    const WCHAR *ev = event_name ? WindowsGetStringRawBuffer( event_name, NULL ) : L"";
    const WCHAR *details = logging_fields_get_summary( fields );
    if (impl->closed) return RO_E_CLOSED;
    lc_dispatch_record( impl, level, ev, details );
    return S_OK;
}

static HRESULT WINAPI lct_LogEventWithFieldsAndLevel( ILoggingTarget *iface, HSTRING event_name,
                                                      ILoggingFields *fields, LoggingLevel level )
{
    return lct_LogEventWithFieldsAndOptions( iface, event_name, fields, level, NULL );
}

static HRESULT WINAPI lct_LogEventWithFields( ILoggingTarget *iface, HSTRING event_name, ILoggingFields *fields )
{
    return lct_LogEventWithFieldsAndOptions( iface, event_name, fields, LoggingLevel_Verbose, NULL );
}

static HRESULT WINAPI lct_LogEvent( ILoggingTarget *iface, HSTRING event_name )
{
    return lct_LogEventWithFieldsAndOptions( iface, event_name, NULL, LoggingLevel_Verbose, NULL );
}

static HRESULT WINAPI lct_StartActivityWithFieldsAndOptions( ILoggingTarget *iface, HSTRING start_event_name,
                                                             ILoggingFields *fields, LoggingLevel level,
                                                             ILoggingOptions *options, ILoggingActivity **activity )
{
    struct logging_channel *impl = impl_from_ILoggingTarget( iface );
    if (!activity) return E_POINTER;
    *activity = NULL;
    if (impl->closed) return RO_E_CLOSED;
    lct_LogEventWithFieldsAndOptions( iface, start_event_name, fields, level, options );
    return logging_activity_create_internal( start_event_name, &impl->ILoggingChannel_iface, level, activity );
}

static HRESULT WINAPI lct_StartActivityWithFieldsAndLevel( ILoggingTarget *iface, HSTRING start_event_name,
                                                           ILoggingFields *fields, LoggingLevel level,
                                                           ILoggingActivity **activity )
{
    return lct_StartActivityWithFieldsAndOptions( iface, start_event_name, fields, level, NULL, activity );
}

static HRESULT WINAPI lct_StartActivityWithFields( ILoggingTarget *iface, HSTRING start_event_name,
                                                   ILoggingFields *fields, ILoggingActivity **activity )
{
    return lct_StartActivityWithFieldsAndOptions( iface, start_event_name, fields, LoggingLevel_Verbose, NULL, activity );
}

static HRESULT WINAPI lct_StartActivity( ILoggingTarget *iface, HSTRING start_event_name, ILoggingActivity **activity )
{
    return lct_StartActivityWithFieldsAndOptions( iface, start_event_name, NULL, LoggingLevel_Verbose, NULL, activity );
}

static const ILoggingTargetVtbl lct_vtbl =
{
    lct_QueryInterface,
    lct_AddRef,
    lct_Release,
    lct_GetIids,
    lct_GetRuntimeClassName,
    lct_GetTrustLevel,
    lct_IsEnabled,
    lct_IsEnabledWithLevel,
    lct_IsEnabledWithLevelAndKeywords,
    lct_LogEvent,
    lct_LogEventWithFields,
    lct_LogEventWithFieldsAndLevel,
    lct_LogEventWithFieldsAndOptions,
    lct_StartActivity,
    lct_StartActivityWithFields,
    lct_StartActivityWithFieldsAndLevel,
    lct_StartActivityWithFieldsAndOptions,
};

static HRESULT WINAPI lc_close_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    return lc_QueryInterface( &impl_from_lc_IClosable( iface )->ILoggingChannel_iface, iid, out );
}
static ULONG WINAPI lc_close_AddRef( IClosable *iface )
{
    return lc_AddRef( &impl_from_lc_IClosable( iface )->ILoggingChannel_iface );
}
static ULONG WINAPI lc_close_Release( IClosable *iface )
{
    return lc_Release( &impl_from_lc_IClosable( iface )->ILoggingChannel_iface );
}
static HRESULT WINAPI lc_close_GetIids( IClosable *iface, ULONG *c, IID **i )
{
    return lc_GetIids( &impl_from_lc_IClosable( iface )->ILoggingChannel_iface, c, i );
}
static HRESULT WINAPI lc_close_GetRuntimeClassName( IClosable *iface, HSTRING *n )
{
    return lc_GetRuntimeClassName( &impl_from_lc_IClosable( iface )->ILoggingChannel_iface, n );
}
static HRESULT WINAPI lc_close_GetTrustLevel( IClosable *iface, TrustLevel *t )
{
    return lc_GetTrustLevel( &impl_from_lc_IClosable( iface )->ILoggingChannel_iface, t );
}
static HRESULT WINAPI lc_close_Close( IClosable *iface )
{
    struct logging_channel *impl = impl_from_lc_IClosable( iface );
    struct lc_session_attachment *s, *s_next;

    AcquireSRWLockExclusive( &impl->lock );
    impl->closed = TRUE;
    impl->enabled = FALSE;
    LIST_FOR_EACH_ENTRY_SAFE( s, s_next, &impl->sessions, struct lc_session_attachment, entry )
    {
        list_remove( &s->entry );
        free( s );
    }
    ReleaseSRWLockExclusive( &impl->lock );
    return S_OK;
}

static const IClosableVtbl lc_close_vtbl =
{
    lc_close_QueryInterface,
    lc_close_AddRef,
    lc_close_Release,
    lc_close_GetIids,
    lc_close_GetRuntimeClassName,
    lc_close_GetTrustLevel,
    lc_close_Close,
};

static HRESULT logging_channel_create( HSTRING name, ILoggingChannelOptions *options,
                                       const GUID *explicit_id, ILoggingChannel **out )
{
    struct logging_channel *impl;
    UINT32 name_len = 0;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!name || !WindowsGetStringRawBuffer( name, &name_len ) || !name_len)
        return E_INVALIDARG;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->ILoggingChannel_iface.lpVtbl = &lc_vtbl;
    impl->ILoggingChannel2_iface.lpVtbl = &lc2_vtbl;
    impl->ILoggingTarget_iface.lpVtbl = &lct_vtbl;
    impl->IClosable_iface.lpVtbl = &lc_close_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    list_init( &impl->enabled_handlers );
    list_init( &impl->sessions );
    impl->level = LoggingLevel_Verbose;

    if (FAILED(hr = WindowsDuplicateString( name, &impl->name )))
    {
        free( impl );
        return hr;
    }

    if (options)
        ILoggingChannelOptions_get_Group( options, &impl->group_id );

    if (explicit_id)
        impl->id = *explicit_id;
    else
        derive_provider_id_from_name( name, &impl->id );

    *out = &impl->ILoggingChannel_iface;
    return S_OK;
}

struct lc_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingChannelFactory ILoggingChannelFactory_iface;
    ILoggingChannelFactory2 ILoggingChannelFactory2_iface;
    IUnknown *ftm;
};

static struct lc_factory lc_factory_obj;

static HRESULT WINAPI lc_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &lc_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingChannelFactory ))
    {
        *out = &lc_factory_obj.ILoggingChannelFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingChannelFactory2 ))
    {
        *out = &lc_factory_obj.ILoggingChannelFactory2_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &lc_factory_obj.ftm, (IUnknown *)&lc_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI lc_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI lc_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI lc_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory, IID_ILoggingChannelFactory, IID_ILoggingChannelFactory2 };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI lc_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingChannel, n );
}
static HRESULT WINAPI lc_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI lc_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl lc_activation_factory_vtbl =
{
    lc_factory_QueryInterface,
    lc_factory_AddRef,
    lc_factory_Release,
    lc_factory_GetIids,
    lc_factory_GetRuntimeClassName,
    lc_factory_GetTrustLevel,
    lc_factory_ActivateInstance,
};

static HRESULT WINAPI lcf1_QueryInterface( ILoggingChannelFactory *iface, REFIID iid, void **out )
{
    return lc_factory_QueryInterface( &lc_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI lcf1_AddRef( ILoggingChannelFactory *iface ) { return 2; }
static ULONG WINAPI lcf1_Release( ILoggingChannelFactory *iface ) { return 1; }
static HRESULT WINAPI lcf1_GetIids( ILoggingChannelFactory *iface, ULONG *c, IID **i )
{
    return lc_factory_GetIids( &lc_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI lcf1_GetRuntimeClassName( ILoggingChannelFactory *iface, HSTRING *n )
{
    return lc_factory_GetRuntimeClassName( &lc_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI lcf1_GetTrustLevel( ILoggingChannelFactory *iface, TrustLevel *t )
{
    return lc_factory_GetTrustLevel( &lc_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI lcf1_Create( ILoggingChannelFactory *iface, HSTRING name, ILoggingChannel **value )
{
    TRACE( "(%p, %s, %p)\n", iface, debugstr_hstring( name ), value );
    return logging_channel_create( name, NULL, NULL, value );
}

static const ILoggingChannelFactoryVtbl lcf1_vtbl =
{
    lcf1_QueryInterface,
    lcf1_AddRef,
    lcf1_Release,
    lcf1_GetIids,
    lcf1_GetRuntimeClassName,
    lcf1_GetTrustLevel,
    lcf1_Create,
};

static HRESULT WINAPI lcf2_QueryInterface( ILoggingChannelFactory2 *iface, REFIID iid, void **out )
{
    return lc_factory_QueryInterface( &lc_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI lcf2_AddRef( ILoggingChannelFactory2 *iface ) { return 2; }
static ULONG WINAPI lcf2_Release( ILoggingChannelFactory2 *iface ) { return 1; }
static HRESULT WINAPI lcf2_GetIids( ILoggingChannelFactory2 *iface, ULONG *c, IID **i )
{
    return lc_factory_GetIids( &lc_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI lcf2_GetRuntimeClassName( ILoggingChannelFactory2 *iface, HSTRING *n )
{
    return lc_factory_GetRuntimeClassName( &lc_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI lcf2_GetTrustLevel( ILoggingChannelFactory2 *iface, TrustLevel *t )
{
    return lc_factory_GetTrustLevel( &lc_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI lcf2_CreateWithOptions( ILoggingChannelFactory2 *iface, HSTRING name,
                                              ILoggingChannelOptions *options, ILoggingChannel **value )
{
    TRACE( "(%p, %s, %p, %p)\n", iface, debugstr_hstring( name ), options, value );
    return logging_channel_create( name, options, NULL, value );
}
static HRESULT WINAPI lcf2_CreateWithOptionsAndId( ILoggingChannelFactory2 *iface, HSTRING name,
                                                   ILoggingChannelOptions *options, GUID id, ILoggingChannel **value )
{
    TRACE( "(%p, %s, %p, %s, %p)\n", iface, debugstr_hstring( name ), options, debugstr_guid( &id ), value );
    return logging_channel_create( name, options, &id, value );
}

static const ILoggingChannelFactory2Vtbl lcf2_vtbl =
{
    lcf2_QueryInterface,
    lcf2_AddRef,
    lcf2_Release,
    lcf2_GetIids,
    lcf2_GetRuntimeClassName,
    lcf2_GetTrustLevel,
    lcf2_CreateWithOptions,
    lcf2_CreateWithOptionsAndId,
};

static struct lc_factory lc_factory_obj =
{
    { &lc_activation_factory_vtbl },
    { &lcf1_vtbl },
    { &lcf2_vtbl },
    NULL,
};

IActivationFactory *logging_channel_factory = &lc_factory_obj.IActivationFactory_iface;

/***********************************************************************
 *      Windows.Foundation.Diagnostics.LoggingActivity
 */
struct logging_activity
{
    ILoggingActivity ILoggingActivity_iface;
    ILoggingActivity2 ILoggingActivity2_iface;
    ILoggingTarget ILoggingTarget_iface;
    IClosable IClosable_iface;
    LONG ref;
    IUnknown *ftm;

    SRWLOCK lock;
    HSTRING name;
    GUID id;
    ILoggingChannel *channel;
    LoggingLevel level;
    BOOL stopped;
};

static inline struct logging_activity *impl_from_ILoggingActivity( ILoggingActivity *iface )
{
    return CONTAINING_RECORD( iface, struct logging_activity, ILoggingActivity_iface );
}
static inline struct logging_activity *impl_from_ILoggingActivity2( ILoggingActivity2 *iface )
{
    return CONTAINING_RECORD( iface, struct logging_activity, ILoggingActivity2_iface );
}
static inline struct logging_activity *impl_from_la_ILoggingTarget( ILoggingTarget *iface )
{
    return CONTAINING_RECORD( iface, struct logging_activity, ILoggingTarget_iface );
}
static inline struct logging_activity *impl_from_la_IClosable( IClosable *iface )
{
    return CONTAINING_RECORD( iface, struct logging_activity, IClosable_iface );
}

static HRESULT WINAPI la_QueryInterface( ILoggingActivity *iface, REFIID iid, void **out )
{
    struct logging_activity *impl = impl_from_ILoggingActivity( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_ILoggingActivity ))
    {
        *out = &impl->ILoggingActivity_iface;
        ILoggingActivity_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingActivity2 ))
    {
        *out = &impl->ILoggingActivity2_iface;
        ILoggingActivity_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingTarget ))
    {
        *out = &impl->ILoggingTarget_iface;
        ILoggingActivity_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        ILoggingActivity_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &impl->ftm, (IUnknown *)iface, iid, out );
    return E_NOINTERFACE;
}

static ULONG WINAPI la_AddRef( ILoggingActivity *iface )
{
    struct logging_activity *impl = impl_from_ILoggingActivity( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI la_Release( ILoggingActivity *iface )
{
    struct logging_activity *impl = impl_from_ILoggingActivity( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        WindowsDeleteString( impl->name );
        if (impl->channel) ILoggingChannel_Release( impl->channel );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI la_GetIids( ILoggingActivity *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_ILoggingActivity, IID_IClosable, IID_ILoggingActivity2, IID_ILoggingTarget };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI la_GetRuntimeClassName( ILoggingActivity *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingActivity, n );
}
static HRESULT WINAPI la_GetTrustLevel( ILoggingActivity *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI la_get_Name( ILoggingActivity *iface, HSTRING *value )
{
    struct logging_activity *impl = impl_from_ILoggingActivity( iface );
    if (!value) return E_POINTER;
    return WindowsDuplicateString( impl->name, value );
}
static HRESULT WINAPI la_get_Id( ILoggingActivity *iface, GUID *value )
{
    struct logging_activity *impl = impl_from_ILoggingActivity( iface );
    if (!value) return E_POINTER;
    *value = impl->id;
    return S_OK;
}

static const ILoggingActivityVtbl la_vtbl =
{
    la_QueryInterface,
    la_AddRef,
    la_Release,
    la_GetIids,
    la_GetRuntimeClassName,
    la_GetTrustLevel,
    la_get_Name,
    la_get_Id,
};

static HRESULT WINAPI la2_QueryInterface( ILoggingActivity2 *iface, REFIID iid, void **out )
{
    return la_QueryInterface( &impl_from_ILoggingActivity2( iface )->ILoggingActivity_iface, iid, out );
}
static ULONG WINAPI la2_AddRef( ILoggingActivity2 *iface )
{
    return la_AddRef( &impl_from_ILoggingActivity2( iface )->ILoggingActivity_iface );
}
static ULONG WINAPI la2_Release( ILoggingActivity2 *iface )
{
    return la_Release( &impl_from_ILoggingActivity2( iface )->ILoggingActivity_iface );
}
static HRESULT WINAPI la2_GetIids( ILoggingActivity2 *iface, ULONG *c, IID **i )
{
    return la_GetIids( &impl_from_ILoggingActivity2( iface )->ILoggingActivity_iface, c, i );
}
static HRESULT WINAPI la2_GetRuntimeClassName( ILoggingActivity2 *iface, HSTRING *n )
{
    return la_GetRuntimeClassName( &impl_from_ILoggingActivity2( iface )->ILoggingActivity_iface, n );
}
static HRESULT WINAPI la2_GetTrustLevel( ILoggingActivity2 *iface, TrustLevel *t )
{
    return la_GetTrustLevel( &impl_from_ILoggingActivity2( iface )->ILoggingActivity_iface, t );
}
static HRESULT WINAPI la2_get_Channel( ILoggingActivity2 *iface, ILoggingChannel **value )
{
    struct logging_activity *impl = impl_from_ILoggingActivity2( iface );
    if (!value) return E_POINTER;
    *value = impl->channel;
    if (*value) ILoggingChannel_AddRef( *value );
    return S_OK;
}
static HRESULT WINAPI la2_StopActivityWithFieldsAndOptions( ILoggingActivity2 *iface, HSTRING stop_event_name,
                                                            ILoggingFields *fields, ILoggingOptions *options )
{
    struct logging_activity *impl = impl_from_ILoggingActivity2( iface );
    ILoggingTarget *target = NULL;
    BOOL do_stop = FALSE;

    AcquireSRWLockExclusive( &impl->lock );
    if (!impl->stopped)
    {
        impl->stopped = TRUE;
        do_stop = TRUE;
    }
    ReleaseSRWLockExclusive( &impl->lock );

    if (do_stop && impl->channel &&
        SUCCEEDED(ILoggingChannel_QueryInterface( impl->channel, &IID_ILoggingTarget, (void **)&target )))
    {
        ILoggingTarget_LogEventWithFieldsAndOptions( target, stop_event_name ? stop_event_name : impl->name,
                                                     fields, impl->level, options );
        ILoggingTarget_Release( target );
    }
    return S_OK;
}
static HRESULT WINAPI la2_StopActivityWithFields( ILoggingActivity2 *iface, HSTRING stop_event_name, ILoggingFields *fields )
{
    return la2_StopActivityWithFieldsAndOptions( iface, stop_event_name, fields, NULL );
}
static HRESULT WINAPI la2_StopActivity( ILoggingActivity2 *iface, HSTRING stop_event_name )
{
    return la2_StopActivityWithFieldsAndOptions( iface, stop_event_name, NULL, NULL );
}

static const ILoggingActivity2Vtbl la2_vtbl =
{
    la2_QueryInterface,
    la2_AddRef,
    la2_Release,
    la2_GetIids,
    la2_GetRuntimeClassName,
    la2_GetTrustLevel,
    la2_get_Channel,
    la2_StopActivity,
    la2_StopActivityWithFields,
    la2_StopActivityWithFieldsAndOptions,
};

static HRESULT WINAPI lat_QueryInterface( ILoggingTarget *iface, REFIID iid, void **out )
{
    return la_QueryInterface( &impl_from_la_ILoggingTarget( iface )->ILoggingActivity_iface, iid, out );
}
static ULONG WINAPI lat_AddRef( ILoggingTarget *iface )
{
    return la_AddRef( &impl_from_la_ILoggingTarget( iface )->ILoggingActivity_iface );
}
static ULONG WINAPI lat_Release( ILoggingTarget *iface )
{
    return la_Release( &impl_from_la_ILoggingTarget( iface )->ILoggingActivity_iface );
}
static HRESULT WINAPI lat_GetIids( ILoggingTarget *iface, ULONG *c, IID **i )
{
    return la_GetIids( &impl_from_la_ILoggingTarget( iface )->ILoggingActivity_iface, c, i );
}
static HRESULT WINAPI lat_GetRuntimeClassName( ILoggingTarget *iface, HSTRING *n )
{
    return la_GetRuntimeClassName( &impl_from_la_ILoggingTarget( iface )->ILoggingActivity_iface, n );
}
static HRESULT WINAPI lat_GetTrustLevel( ILoggingTarget *iface, TrustLevel *t )
{
    return la_GetTrustLevel( &impl_from_la_ILoggingTarget( iface )->ILoggingActivity_iface, t );
}
static HRESULT WINAPI lat_IsEnabled( ILoggingTarget *iface, boolean *result )
{
    struct logging_activity *impl = impl_from_la_ILoggingTarget( iface );
    ILoggingTarget *target = NULL;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = FALSE;
    if (!impl->channel) return S_OK;
    if (FAILED(hr = ILoggingChannel_QueryInterface( impl->channel, &IID_ILoggingTarget, (void **)&target ))) return S_OK;
    hr = ILoggingTarget_IsEnabled( target, result );
    ILoggingTarget_Release( target );
    return hr;
}
static HRESULT WINAPI lat_IsEnabledWithLevel( ILoggingTarget *iface, LoggingLevel level, boolean *result )
{
    struct logging_activity *impl = impl_from_la_ILoggingTarget( iface );
    ILoggingTarget *target = NULL;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = FALSE;
    if (!impl->channel) return S_OK;
    if (FAILED(hr = ILoggingChannel_QueryInterface( impl->channel, &IID_ILoggingTarget, (void **)&target ))) return S_OK;
    hr = ILoggingTarget_IsEnabledWithLevel( target, level, result );
    ILoggingTarget_Release( target );
    return hr;
}
static HRESULT WINAPI lat_IsEnabledWithLevelAndKeywords( ILoggingTarget *iface, LoggingLevel level, INT64 keywords, boolean *result )
{
    return lat_IsEnabledWithLevel( iface, level, result );
}
static HRESULT WINAPI lat_LogEventWithFieldsAndOptions( ILoggingTarget *iface, HSTRING event_name,
                                                        ILoggingFields *fields, LoggingLevel level,
                                                        ILoggingOptions *options )
{
    struct logging_activity *impl = impl_from_la_ILoggingTarget( iface );
    ILoggingTarget *target = NULL;
    HRESULT hr;
    if (impl->stopped) return RO_E_CLOSED;
    if (!impl->channel) return S_OK;
    if (FAILED(hr = ILoggingChannel_QueryInterface( impl->channel, &IID_ILoggingTarget, (void **)&target ))) return hr;
    hr = ILoggingTarget_LogEventWithFieldsAndOptions( target, event_name, fields, level, options );
    ILoggingTarget_Release( target );
    return hr;
}
static HRESULT WINAPI lat_LogEventWithFieldsAndLevel( ILoggingTarget *iface, HSTRING event_name,
                                                      ILoggingFields *fields, LoggingLevel level )
{
    return lat_LogEventWithFieldsAndOptions( iface, event_name, fields, level, NULL );
}
static HRESULT WINAPI lat_LogEventWithFields( ILoggingTarget *iface, HSTRING event_name, ILoggingFields *fields )
{
    return lat_LogEventWithFieldsAndOptions( iface, event_name, fields, LoggingLevel_Verbose, NULL );
}
static HRESULT WINAPI lat_LogEvent( ILoggingTarget *iface, HSTRING event_name )
{
    return lat_LogEventWithFieldsAndOptions( iface, event_name, NULL, LoggingLevel_Verbose, NULL );
}
static HRESULT WINAPI lat_StartActivityWithFieldsAndOptions( ILoggingTarget *iface, HSTRING start_event_name,
                                                             ILoggingFields *fields, LoggingLevel level,
                                                             ILoggingOptions *options, ILoggingActivity **activity )
{
    struct logging_activity *impl = impl_from_la_ILoggingTarget( iface );
    if (!activity) return E_POINTER;
    *activity = NULL;
    if (impl->stopped) return RO_E_CLOSED;
    lat_LogEventWithFieldsAndOptions( iface, start_event_name, fields, level, options );
    return logging_activity_create_internal( start_event_name, impl->channel, level, activity );
}
static HRESULT WINAPI lat_StartActivityWithFieldsAndLevel( ILoggingTarget *iface, HSTRING start_event_name,
                                                           ILoggingFields *fields, LoggingLevel level,
                                                           ILoggingActivity **activity )
{
    return lat_StartActivityWithFieldsAndOptions( iface, start_event_name, fields, level, NULL, activity );
}
static HRESULT WINAPI lat_StartActivityWithFields( ILoggingTarget *iface, HSTRING start_event_name,
                                                   ILoggingFields *fields, ILoggingActivity **activity )
{
    return lat_StartActivityWithFieldsAndOptions( iface, start_event_name, fields, LoggingLevel_Verbose, NULL, activity );
}
static HRESULT WINAPI lat_StartActivity( ILoggingTarget *iface, HSTRING start_event_name, ILoggingActivity **activity )
{
    return lat_StartActivityWithFieldsAndOptions( iface, start_event_name, NULL, LoggingLevel_Verbose, NULL, activity );
}

static const ILoggingTargetVtbl lat_vtbl =
{
    lat_QueryInterface,
    lat_AddRef,
    lat_Release,
    lat_GetIids,
    lat_GetRuntimeClassName,
    lat_GetTrustLevel,
    lat_IsEnabled,
    lat_IsEnabledWithLevel,
    lat_IsEnabledWithLevelAndKeywords,
    lat_LogEvent,
    lat_LogEventWithFields,
    lat_LogEventWithFieldsAndLevel,
    lat_LogEventWithFieldsAndOptions,
    lat_StartActivity,
    lat_StartActivityWithFields,
    lat_StartActivityWithFieldsAndLevel,
    lat_StartActivityWithFieldsAndOptions,
};

static HRESULT WINAPI la_close_QueryInterface( IClosable *iface, REFIID iid, void **out )
{
    return la_QueryInterface( &impl_from_la_IClosable( iface )->ILoggingActivity_iface, iid, out );
}
static ULONG WINAPI la_close_AddRef( IClosable *iface )
{
    return la_AddRef( &impl_from_la_IClosable( iface )->ILoggingActivity_iface );
}
static ULONG WINAPI la_close_Release( IClosable *iface )
{
    return la_Release( &impl_from_la_IClosable( iface )->ILoggingActivity_iface );
}
static HRESULT WINAPI la_close_GetIids( IClosable *iface, ULONG *c, IID **i )
{
    return la_GetIids( &impl_from_la_IClosable( iface )->ILoggingActivity_iface, c, i );
}
static HRESULT WINAPI la_close_GetRuntimeClassName( IClosable *iface, HSTRING *n )
{
    return la_GetRuntimeClassName( &impl_from_la_IClosable( iface )->ILoggingActivity_iface, n );
}
static HRESULT WINAPI la_close_GetTrustLevel( IClosable *iface, TrustLevel *t )
{
    return la_GetTrustLevel( &impl_from_la_IClosable( iface )->ILoggingActivity_iface, t );
}
static HRESULT WINAPI la_close_Close( IClosable *iface )
{
    struct logging_activity *impl = impl_from_la_IClosable( iface );
    return la2_StopActivityWithFieldsAndOptions( &impl->ILoggingActivity2_iface, impl->name, NULL, NULL );
}

static const IClosableVtbl la_close_vtbl =
{
    la_close_QueryInterface,
    la_close_AddRef,
    la_close_Release,
    la_close_GetIids,
    la_close_GetRuntimeClassName,
    la_close_GetTrustLevel,
    la_close_Close,
};

HRESULT logging_activity_create_internal( HSTRING name, ILoggingChannel *channel, LoggingLevel level,
                                          ILoggingActivity **out )
{
    struct logging_activity *impl;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;
    if (!channel) return E_INVALIDARG;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;

    impl->ILoggingActivity_iface.lpVtbl = &la_vtbl;
    impl->ILoggingActivity2_iface.lpVtbl = &la2_vtbl;
    impl->ILoggingTarget_iface.lpVtbl = &lat_vtbl;
    impl->IClosable_iface.lpVtbl = &la_close_vtbl;
    impl->ref = 1;
    InitializeSRWLock( &impl->lock );
    impl->level = level;
    CoCreateGuid( &impl->id );

    if (FAILED(hr = WindowsDuplicateString( name, &impl->name )))
    {
        free( impl );
        return hr;
    }

    impl->channel = channel;
    ILoggingChannel_AddRef( channel );

    *out = &impl->ILoggingActivity_iface;
    return S_OK;
}

struct la_factory
{
    IActivationFactory IActivationFactory_iface;
    ILoggingActivityFactory ILoggingActivityFactory_iface;
    IUnknown *ftm;
};

static struct la_factory la_factory_obj;

static HRESULT WINAPI la_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &la_factory_obj.IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_ILoggingActivityFactory ))
    {
        *out = &la_factory_obj.ILoggingActivityFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return tracing_query_ftm( &la_factory_obj.ftm, (IUnknown *)&la_factory_obj.IActivationFactory_iface, iid, out );
    return E_NOINTERFACE;
}
static ULONG WINAPI la_factory_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI la_factory_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI la_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **i )
{
    const IID list[] = { IID_IActivationFactory, IID_ILoggingActivityFactory };
    return tracing_copy_iids( list, ARRAY_SIZE(list), c, i );
}
static HRESULT WINAPI la_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *n )
{
    return tracing_make_hstring( RuntimeClass_Windows_Foundation_Diagnostics_LoggingActivity, n );
}
static HRESULT WINAPI la_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *t )
{
    if (!t) return E_POINTER;
    *t = BaseTrust;
    return S_OK;
}
static HRESULT WINAPI la_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (instance) *instance = NULL;
    return E_NOTIMPL;
}

static const IActivationFactoryVtbl la_activation_factory_vtbl =
{
    la_factory_QueryInterface,
    la_factory_AddRef,
    la_factory_Release,
    la_factory_GetIids,
    la_factory_GetRuntimeClassName,
    la_factory_GetTrustLevel,
    la_factory_ActivateInstance,
};

static HRESULT WINAPI laf_QueryInterface( ILoggingActivityFactory *iface, REFIID iid, void **out )
{
    return la_factory_QueryInterface( &la_factory_obj.IActivationFactory_iface, iid, out );
}
static ULONG WINAPI laf_AddRef( ILoggingActivityFactory *iface ) { return 2; }
static ULONG WINAPI laf_Release( ILoggingActivityFactory *iface ) { return 1; }
static HRESULT WINAPI laf_GetIids( ILoggingActivityFactory *iface, ULONG *c, IID **i )
{
    return la_factory_GetIids( &la_factory_obj.IActivationFactory_iface, c, i );
}
static HRESULT WINAPI laf_GetRuntimeClassName( ILoggingActivityFactory *iface, HSTRING *n )
{
    return la_factory_GetRuntimeClassName( &la_factory_obj.IActivationFactory_iface, n );
}
static HRESULT WINAPI laf_GetTrustLevel( ILoggingActivityFactory *iface, TrustLevel *t )
{
    return la_factory_GetTrustLevel( &la_factory_obj.IActivationFactory_iface, t );
}
static HRESULT WINAPI laf_CreateLoggingActivity( ILoggingActivityFactory *iface, HSTRING activity_name,
                                                 ILoggingChannel *logging_channel, ILoggingActivity **value )
{
    return logging_activity_create_internal( activity_name, logging_channel, LoggingLevel_Verbose, value );
}
static HRESULT WINAPI laf_CreateLoggingActivityWithLevel( ILoggingActivityFactory *iface, HSTRING activity_name,
                                                          ILoggingChannel *logging_channel, LoggingLevel level,
                                                          ILoggingActivity **value )
{
    return logging_activity_create_internal( activity_name, logging_channel, level, value );
}

static const ILoggingActivityFactoryVtbl laf_vtbl =
{
    laf_QueryInterface,
    laf_AddRef,
    laf_Release,
    laf_GetIids,
    laf_GetRuntimeClassName,
    laf_GetTrustLevel,
    laf_CreateLoggingActivity,
    laf_CreateLoggingActivityWithLevel,
};

static struct la_factory la_factory_obj =
{
    { &la_activation_factory_vtbl },
    { &laf_vtbl },
    NULL,
};

IActivationFactory *logging_activity_factory = &la_factory_obj.IActivationFactory_iface;
