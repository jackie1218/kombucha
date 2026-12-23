/* WinRT Windows.Web.Http Entry Point & Common Helpers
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
#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winhttp.h"
#include "winstring.h"
#include "objbase.h"
#include "initguid.h"
#include "activation.h"
#include "roapi.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(http);

const GUID IID_IReferenceTracker_http =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

HRESULT http_query_ftm( IUnknown **ftm, IUnknown *outer, REFIID iid, void **out )
{
    if (!*ftm)
    {
        IUnknown *marshaler = NULL;
        HRESULT hr = CoCreateFreeThreadedMarshaler( outer, &marshaler );
        if (FAILED(hr)) return hr;
        if (InterlockedCompareExchangePointer( (void **)ftm, marshaler, NULL ))
            IUnknown_Release( marshaler );
    }
    return IUnknown_QueryInterface( *ftm, iid, out );
}

HRESULT http_make_hstring( const WCHAR *str, HSTRING *out )
{
    if (!out) return E_POINTER;
    if (!str || !*str)
    {
        *out = NULL;
        return S_OK;
    }
    return WindowsCreateString( str, wcslen( str ), out );
}

HRESULT http_copy_iids( const IID *list, ULONG count, ULONG *iid_count, IID **iids )
{
    IID *copy;
    if (!iid_count || !iids) return E_POINTER;
    copy = CoTaskMemAlloc( count * sizeof(*copy) );
    if (!copy) return E_OUTOFMEMORY;
    memcpy( copy, list, count * sizeof(*copy) );
    *iid_count = count;
    *iids = copy;
    return S_OK;
}

HRESULT http_map_winhttp_error( DWORD err )
{
    if (!err) return S_OK;
    if (err == ERROR_OPERATION_ABORTED || err == ERROR_CANCELLED)
        return HRESULT_FROM_WIN32( ERROR_CANCELLED );
    if (err >= 12000 && err < 13000)
        return MAKE_HRESULT( SEVERITY_ERROR, FACILITY_WIN32, err );
    return HRESULT_FROM_WIN32( err );
}

/* Generic IReference<T> implementations */
#define DEFINE_IREFERENCE( suffix, ctype, iface_type, iid_ref, class_str ) \
struct http_iref_##suffix \
{ \
    iface_type iface; \
    IUnknown *ftm; \
    LONG ref; \
    ctype value; \
}; \
static inline struct http_iref_##suffix *impl_from_iref_##suffix( iface_type *iface ) \
{ \
    return CONTAINING_RECORD( iface, struct http_iref_##suffix, iface ); \
} \
static HRESULT WINAPI iref_##suffix##_QueryInterface( iface_type *iface, REFIID iid, void **out ) \
{ \
    struct http_iref_##suffix *impl = impl_from_iref_##suffix( iface ); \
    if (!out) return E_POINTER; \
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || \
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &iid_ref )) \
    { \
        *out = &impl->iface; \
        IUnknown_AddRef( (IUnknown *)*out ); \
        return S_OK; \
    } \
    if (IsEqualGUID( iid, &IID_IMarshal )) \
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out ); \
    *out = NULL; \
    return E_NOINTERFACE; \
} \
static ULONG WINAPI iref_##suffix##_AddRef( iface_type *iface ) \
{ \
    struct http_iref_##suffix *impl = impl_from_iref_##suffix( iface ); \
    return InterlockedIncrement( &impl->ref ); \
} \
static ULONG WINAPI iref_##suffix##_Release( iface_type *iface ) \
{ \
    struct http_iref_##suffix *impl = impl_from_iref_##suffix( iface ); \
    ULONG ref = InterlockedDecrement( &impl->ref ); \
    if (!ref) \
    { \
        if (impl->ftm) IUnknown_Release( impl->ftm ); \
        free( impl ); \
    } \
    return ref; \
} \
static HRESULT WINAPI iref_##suffix##_GetIids( iface_type *iface, ULONG *count, IID **iids ) \
{ \
    const IID list[] = { iid_ref }; \
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); \
} \
static HRESULT WINAPI iref_##suffix##_GetRuntimeClassName( iface_type *iface, HSTRING *name ) \
{ \
    return http_make_hstring( class_str, name ); \
} \
static HRESULT WINAPI iref_##suffix##_GetTrustLevel( iface_type *iface, TrustLevel *level ) \
{ \
    if (!level) return E_POINTER; \
    *level = BaseTrust; \
    return S_OK; \
} \
static HRESULT WINAPI iref_##suffix##_get_Value( iface_type *iface, ctype *value ) \
{ \
    struct http_iref_##suffix *impl = impl_from_iref_##suffix( iface ); \
    if (!value) return E_POINTER; \
    *value = impl->value; \
    return S_OK; \
} \
static const iface_type##Vtbl iref_##suffix##_vtbl = \
{ \
    iref_##suffix##_QueryInterface, \
    iref_##suffix##_AddRef, \
    iref_##suffix##_Release, \
    iref_##suffix##_GetIids, \
    iref_##suffix##_GetRuntimeClassName, \
    iref_##suffix##_GetTrustLevel, \
    iref_##suffix##_get_Value, \
}; \
HRESULT http_iref_##suffix##_create( ctype val, iface_type **out ) \
{ \
    struct http_iref_##suffix *impl; \
    if (!out) return E_POINTER; \
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY; \
    impl->iface.lpVtbl = &iref_##suffix##_vtbl; \
    impl->ref = 1; \
    impl->value = val; \
    *out = &impl->iface; \
    return S_OK; \
}

DEFINE_IREFERENCE( uint64, UINT64, IReference_UINT64, IID_IReference_UINT64, L"Windows.Foundation.IReference`1<UInt64>" )
DEFINE_IREFERENCE( uint32, UINT32, IReference_UINT32, IID_IReference_UINT32, L"Windows.Foundation.IReference`1<UInt32>" )
DEFINE_IREFERENCE( double, DOUBLE, IReference_DOUBLE, IID_IReference_DOUBLE, L"Windows.Foundation.IReference`1<Double>" )
DEFINE_IREFERENCE( datetime, DateTime, IReference_DateTime, IID_IReference_DateTime, L"Windows.Foundation.IReference`1<Windows.Foundation.DateTime>" )
DEFINE_IREFERENCE( timespan, TimeSpan, IReference_TimeSpan, IID_IReference_TimeSpan, L"Windows.Foundation.IReference`1<Windows.Foundation.TimeSpan>" )

BOOL WINAPI DllMain( HINSTANCE hinst, DWORD reason, void *reserved )
{
    TRACE( "hinst %p, reason %lu, reserved %p.\n", hinst, reason, reserved );
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls( hinst );
    return TRUE;
}

HRESULT WINAPI DllCanUnloadNow( void )
{
    return S_FALSE;
}

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    if (out) *out = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    static const struct
    {
        const WCHAR *name;
        IActivationFactory **factory;
    }
    factories[] =
    {
        { RuntimeClass_Windows_Web_Http_HttpClient, &http_client_factory },
        { RuntimeClass_Windows_Web_Http_HttpRequestMessage, &http_request_message_factory },
        { RuntimeClass_Windows_Web_Http_HttpResponseMessage, &http_response_message_factory },
        { RuntimeClass_Windows_Web_Http_HttpMethod, &http_method_factory },
        { RuntimeClass_Windows_Web_Http_HttpCookie, &http_cookie_factory },
        { RuntimeClass_Windows_Web_Http_HttpStringContent, &http_string_content_factory },
        { RuntimeClass_Windows_Web_Http_HttpFormUrlEncodedContent, &http_form_urlencoded_content_factory },
        { RuntimeClass_Windows_Web_Http_HttpBufferContent, &http_buffer_content_factory },
        { RuntimeClass_Windows_Web_Http_HttpStreamContent, &http_stream_content_factory },
        { RuntimeClass_Windows_Web_Http_HttpMultipartContent, &http_multipart_content_factory },
        { RuntimeClass_Windows_Web_Http_HttpMultipartFormDataContent, &http_multipart_form_data_content_factory },
        { RuntimeClass_Windows_Web_Http_Filters_HttpBaseProtocolFilter, &http_base_protocol_filter_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpContentHeaderCollection, &http_content_header_collection_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpNameValueHeaderValue, &http_name_value_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpCredentialsHeaderValue, &http_credentials_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeHeaderValue, &http_media_type_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpMediaTypeWithQualityHeaderValue, &http_media_type_with_quality_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpProductHeaderValue, &http_product_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpProductInfoHeaderValue, &http_product_info_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpChallengeHeaderValue, &http_challenge_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpConnectionOptionHeaderValue, &http_connection_option_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingHeaderValue, &http_content_coding_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpContentCodingWithQualityHeaderValue, &http_content_coding_with_quality_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpContentDispositionHeaderValue, &http_content_disposition_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpContentRangeHeaderValue, &http_content_range_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpCookiePairHeaderValue, &http_cookie_pair_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpDateOrDeltaHeaderValue, &http_date_or_delta_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpExpectationHeaderValue, &http_expectation_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpLanguageRangeWithQualityHeaderValue, &http_language_range_with_quality_header_factory },
        { RuntimeClass_Windows_Web_Http_Headers_HttpTransferCodingHeaderValue, &http_transfer_coding_header_factory },
    };
    const WCHAR *buffer;
    unsigned int i;

    TRACE( "class %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_POINTER;
    *factory = NULL;
    if (!classid) return E_INVALIDARG;

    buffer = WindowsGetStringRawBuffer( classid, NULL );
    for (i = 0; i < ARRAY_SIZE(factories); i++)
    {
        if (!wcscmp( buffer, factories[i].name ))
            return IActivationFactory_QueryInterface( *factories[i].factory, &IID_IActivationFactory, (void **)factory );
    }

    WARN( "class %s not available.\n", debugstr_hstring( classid ) );
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* =========================================================================
 * Thread-safe IWeakReferenceSource / IWeakReference helper
 * ========================================================================= */
static const IID http_IID_IWeakReference = { 0x00000037, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const IID http_IID_IWeakReferenceSource = { 0x00000038, 0x0000, 0x0000, { 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

BOOL http_is_weak_ref_source_iid( REFIID iid )
{
    return IsEqualGUID( iid, &http_IID_IWeakReferenceSource );
}

struct http_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IUnknown *owner;
    LONG *owner_ref;
};

static inline struct http_weak_ref *weak_from_iface( IWeakReference *iface )
{
    return CONTAINING_RECORD( iface, struct http_weak_ref, IWeakReference_iface );
}

static HRESULT WINAPI http_weak_QueryInterface( IWeakReference *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &http_IID_IWeakReference ) ||
        IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI http_weak_AddRef( IWeakReference *iface )
{
    return InterlockedIncrement( &weak_from_iface( iface )->ref );
}

static ULONG WINAPI http_weak_Release( IWeakReference *iface )
{
    struct http_weak_ref *wr = weak_from_iface( iface );
    ULONG ref = InterlockedDecrement( &wr->ref );
    if (!ref) free( wr );
    return ref;
}

static HRESULT WINAPI http_weak_Resolve( IWeakReference *iface, REFIID iid, IInspectable **out )
{
    struct http_weak_ref *wr = weak_from_iface( iface );
    IUnknown *owner = NULL;
    HRESULT hr;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared( &wr->lock );
    if (wr->owner && wr->owner_ref)
    {
        LONG cur;
        while ((cur = *wr->owner_ref) > 0)
        {
            if (InterlockedCompareExchange( wr->owner_ref, cur + 1, cur ) == cur)
            {
                owner = wr->owner;
                break;
            }
        }
    }
    ReleaseSRWLockShared( &wr->lock );

    if (!owner) return S_OK;

    hr = IUnknown_QueryInterface( owner, iid, (void **)out );
    IUnknown_Release( owner );
    return hr;
}

static const IWeakReferenceVtbl http_weak_ref_vtbl =
{
    http_weak_QueryInterface,
    http_weak_AddRef,
    http_weak_Release,
    http_weak_Resolve,
};

static inline struct http_weak_source *weak_src_from_iface( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct http_weak_source, IWeakReferenceSource_iface );
}

static HRESULT WINAPI http_weak_src_QueryInterface( IWeakReferenceSource *iface, REFIID iid, void **out )
{
    return IUnknown_QueryInterface( weak_src_from_iface( iface )->owner, iid, out );
}

static ULONG WINAPI http_weak_src_AddRef( IWeakReferenceSource *iface )
{
    return IUnknown_AddRef( weak_src_from_iface( iface )->owner );
}

static ULONG WINAPI http_weak_src_Release( IWeakReferenceSource *iface )
{
    return IUnknown_Release( weak_src_from_iface( iface )->owner );
}

static HRESULT WINAPI http_weak_src_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **out )
{
    struct http_weak_source *src = weak_src_from_iface( iface );
    struct http_weak_ref *wr;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockExclusive( &src->lock );
    wr = src->weak_ref;
    if (!wr)
    {
        if (!(wr = calloc( 1, sizeof(*wr) )))
        {
            ReleaseSRWLockExclusive( &src->lock );
            return E_OUTOFMEMORY;
        }
        wr->IWeakReference_iface.lpVtbl = &http_weak_ref_vtbl;
        wr->ref = 1;
        InitializeSRWLock( &wr->lock );
        wr->owner = src->owner;
        wr->owner_ref = src->owner_ref;
        src->weak_ref = wr;
    }
    InterlockedIncrement( &wr->ref );
    ReleaseSRWLockExclusive( &src->lock );

    *out = &wr->IWeakReference_iface;
    return S_OK;
}

static const IWeakReferenceSourceVtbl http_weak_src_vtbl =
{
    http_weak_src_QueryInterface,
    http_weak_src_AddRef,
    http_weak_src_Release,
    http_weak_src_GetWeakReference,
};

void http_weak_source_init( struct http_weak_source *src, IUnknown *owner, LONG *owner_ref )
{
    src->IWeakReferenceSource_iface.lpVtbl = &http_weak_src_vtbl;
    src->owner = owner;
    src->owner_ref = owner_ref;
    src->weak_ref = NULL;
    InitializeSRWLock( &src->lock );
}

void http_weak_source_invalidate( struct http_weak_source *src )
{
    struct http_weak_ref *wr = NULL;

    AcquireSRWLockExclusive( &src->lock );
    wr = src->weak_ref;
    src->weak_ref = NULL;
    ReleaseSRWLockExclusive( &src->lock );

    if (wr)
    {
        AcquireSRWLockExclusive( &wr->lock );
        wr->owner = NULL;
        wr->owner_ref = NULL;
        ReleaseSRWLockExclusive( &wr->lock );
        IWeakReference_Release( &wr->IWeakReference_iface );
    }
}
