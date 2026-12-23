/* WinRT Windows.Web.Http Message, Transport & Result Types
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(http);

/* ======================== IMap<HSTRING, IInspectable*> (Request Properties) ======================== */

struct insp_kv_entry
{
    struct list entry;
    WCHAR *key;
    IInspectable *val;
};

struct insp_kvp
{
    IKeyValuePair_HSTRING_IInspectable iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    IInspectable *val;
};
static inline struct insp_kvp *impl_from_ikvp( IKeyValuePair_HSTRING_IInspectable *iface )
{ return CONTAINING_RECORD( iface, struct insp_kvp, iface ); }
static HRESULT WINAPI ikvp_QI( IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    struct insp_kvp *impl = impl_from_ikvp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IKeyValuePair_HSTRING_IInspectable ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ikvp_AddRef( IKeyValuePair_HSTRING_IInspectable *iface ) { return InterlockedIncrement( &impl_from_ikvp( iface )->ref ); }
static ULONG WINAPI ikvp_Release( IKeyValuePair_HSTRING_IInspectable *iface )
{
    struct insp_kvp *impl = impl_from_ikvp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { WindowsDeleteString( impl->key ); if (impl->val) IInspectable_Release( impl->val ); if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI ikvp_GetIids( IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IKeyValuePair_HSTRING_IInspectable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI ikvp_GetRuntimeClassName( IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name )
{ return http_make_hstring( L"Windows.Foundation.Collections.IKeyValuePair`2<String, Object>", name ); }
static HRESULT WINAPI ikvp_GetTrustLevel( IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI ikvp_get_Key( IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *v ) { return WindowsDuplicateString( impl_from_ikvp( iface )->key, v ); }
static HRESULT WINAPI ikvp_get_Value( IKeyValuePair_HSTRING_IInspectable *iface, IInspectable **v )
{ *v = impl_from_ikvp( iface )->val; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IKeyValuePair_HSTRING_IInspectableVtbl ikvp_vtbl =
{ ikvp_QI, ikvp_AddRef, ikvp_Release, ikvp_GetIids, ikvp_GetRuntimeClassName, ikvp_GetTrustLevel, ikvp_get_Key, ikvp_get_Value };

struct insp_map_iter
{
    IIterator_IKeyValuePair_HSTRING_IInspectable iface;
    IUnknown *ftm;
    LONG ref;
    IKeyValuePair_HSTRING_IInspectable **items;
    UINT32 count;
    UINT32 index;
};
static inline struct insp_map_iter *impl_from_imiter( IIterator_IKeyValuePair_HSTRING_IInspectable *iface )
{ return CONTAINING_RECORD( iface, struct insp_map_iter, iface ); }
static HRESULT WINAPI imiter_QI( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    struct insp_map_iter *impl = impl_from_imiter( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IIterator_IKeyValuePair_HSTRING_IInspectable ))
    { *out = &impl->iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI imiter_AddRef( IIterator_IKeyValuePair_HSTRING_IInspectable *iface ) { return InterlockedIncrement( &impl_from_imiter( iface )->ref ); }
static ULONG WINAPI imiter_Release( IIterator_IKeyValuePair_HSTRING_IInspectable *iface )
{
    struct insp_map_iter *impl = impl_from_imiter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        for (i = 0; i < impl->count; i++) IKeyValuePair_HSTRING_IInspectable_Release( impl->items[i] );
        free( impl->items );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI imiter_GetIids( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_IInspectable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI imiter_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name )
{ return http_make_hstring( L"Windows.Foundation.Collections.IIterator`1<IKeyValuePair`2<String, Object>>", name ); }
static HRESULT WINAPI imiter_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI imiter_get_Current( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, IKeyValuePair_HSTRING_IInspectable **v )
{
    struct insp_map_iter *impl = impl_from_imiter( iface );
    if (impl->index >= impl->count) { *v = NULL; return E_BOUNDS; }
    *v = impl->items[impl->index];
    IKeyValuePair_HSTRING_IInspectable_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI imiter_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, boolean *v )
{ *v = impl_from_imiter( iface )->index < impl_from_imiter( iface )->count; return S_OK; }
static HRESULT WINAPI imiter_MoveNext( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, boolean *v )
{
    struct insp_map_iter *impl = impl_from_imiter( iface );
    if (impl->index < impl->count) impl->index++;
    *v = impl->index < impl->count;
    return S_OK;
}
static HRESULT WINAPI imiter_GetMany( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, UINT32 cap,
        IKeyValuePair_HSTRING_IInspectable **items, UINT32 *actual )
{
    struct insp_map_iter *impl = impl_from_imiter( iface );
    UINT32 n = 0;
    while (n < cap && impl->index < impl->count)
    {
        items[n] = impl->items[impl->index++];
        IKeyValuePair_HSTRING_IInspectable_AddRef( items[n] );
        n++;
    }
    *actual = n;
    return S_OK;
}
static const IIterator_IKeyValuePair_HSTRING_IInspectableVtbl imiter_vtbl =
{ imiter_QI, imiter_AddRef, imiter_Release, imiter_GetIids, imiter_GetRuntimeClassName, imiter_GetTrustLevel, imiter_get_Current, imiter_get_HasCurrent, imiter_MoveNext, imiter_GetMany };

struct insp_map
{
    IMap_HSTRING_IInspectable IMap_iface;
    IMapView_HSTRING_IInspectable IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    struct list entries;
};
static inline struct insp_map *impl_from_imap( IMap_HSTRING_IInspectable *iface )
{ return CONTAINING_RECORD( iface, struct insp_map, IMap_iface ); }
static struct insp_kv_entry *imap_find_locked( struct insp_map *impl, const WCHAR *k )
{
    struct insp_kv_entry *e;
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct insp_kv_entry, entry )
        if (!wcscmp( e->key, k )) return e;
    return NULL;
}
static HRESULT WINAPI imap_QI( IMap_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    struct insp_map *impl = impl_from_imap( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IMap_HSTRING_IInspectable ))
    { *out = &impl->IMap_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMapView_HSTRING_IInspectable ))
    { *out = &impl->IMapView_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable ))
    { *out = &impl->IIterable_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IMap_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI imap_AddRef( IMap_HSTRING_IInspectable *iface ) { return InterlockedIncrement( &impl_from_imap( iface )->ref ); }
static ULONG WINAPI imap_Release( IMap_HSTRING_IInspectable *iface )
{
    struct insp_map *impl = impl_from_imap( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        struct insp_kv_entry *e, *next;
        LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct insp_kv_entry, entry )
        {
            list_remove( &e->entry );
            free( e->key );
            if (e->val) IInspectable_Release( e->val );
            free( e );
        }
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI imap_GetIids( IMap_HSTRING_IInspectable *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IMap_HSTRING_IInspectable, IID_IIterable_IKeyValuePair_HSTRING_IInspectable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI imap_GetRuntimeClassName( IMap_HSTRING_IInspectable *iface, HSTRING *name )
{ return http_make_hstring( L"Windows.Foundation.Collections.IMap`2<String, Object>", name ); }
static HRESULT WINAPI imap_GetTrustLevel( IMap_HSTRING_IInspectable *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI imap_Lookup( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **val )
{
    struct insp_map *impl = impl_from_imap( iface );
    struct insp_kv_entry *e;
    if (!val) return E_POINTER;
    *val = NULL;
    EnterCriticalSection( &impl->cs );
    e = imap_find_locked( impl, WindowsGetStringRawBuffer( key, NULL ) );
    if (e) { *val = e->val; if (*val) IInspectable_AddRef( *val ); }
    LeaveCriticalSection( &impl->cs );
    return e ? S_OK : E_BOUNDS;
}
static HRESULT WINAPI imap_get_Size( IMap_HSTRING_IInspectable *iface, unsigned int *size )
{
    struct insp_map *impl = impl_from_imap( iface );
    struct insp_kv_entry *e;
    unsigned int n = 0;
    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct insp_kv_entry, entry ) n++;
    LeaveCriticalSection( &impl->cs );
    *size = n;
    return S_OK;
}
static HRESULT WINAPI imap_HasKey( IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found )
{
    struct insp_map *impl = impl_from_imap( iface );
    EnterCriticalSection( &impl->cs );
    *found = imap_find_locked( impl, WindowsGetStringRawBuffer( key, NULL ) ) != NULL;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI imap_GetView( IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view )
{
    struct insp_map *impl = impl_from_imap( iface );
    *view = &impl->IMapView_iface;
    IMapView_HSTRING_IInspectable_AddRef( *view );
    return S_OK;
}
static HRESULT WINAPI imap_Insert( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable *val, boolean *replaced )
{
    struct insp_map *impl = impl_from_imap( iface );
    const WCHAR *k = WindowsGetStringRawBuffer( key, NULL );
    struct insp_kv_entry *e;
    IInspectable *old = NULL;
    boolean rep = FALSE;

    EnterCriticalSection( &impl->cs );
    e = imap_find_locked( impl, k );
    if (e)
    {
        old = e->val;
        e->val = val;
        if (val) IInspectable_AddRef( val );
        rep = TRUE;
    }
    else
    {
        e = calloc( 1, sizeof(*e) );
        if (!e) { LeaveCriticalSection( &impl->cs ); return E_OUTOFMEMORY; }
        e->key = _wcsdup( k );
        e->val = val;
        if (val) IInspectable_AddRef( val );
        list_add_tail( &impl->entries, &e->entry );
    }
    LeaveCriticalSection( &impl->cs );
    if (old) IInspectable_Release( old );
    if (replaced) *replaced = rep;
    return S_OK;
}
static HRESULT WINAPI imap_Remove( IMap_HSTRING_IInspectable *iface, HSTRING key )
{
    struct insp_map *impl = impl_from_imap( iface );
    struct insp_kv_entry *e;
    IInspectable *old = NULL;
    EnterCriticalSection( &impl->cs );
    e = imap_find_locked( impl, WindowsGetStringRawBuffer( key, NULL ) );
    if (!e) { LeaveCriticalSection( &impl->cs ); return E_BOUNDS; }
    list_remove( &e->entry );
    old = e->val;
    free( e->key ); free( e );
    LeaveCriticalSection( &impl->cs );
    if (old) IInspectable_Release( old );
    return S_OK;
}
static HRESULT WINAPI imap_Clear( IMap_HSTRING_IInspectable *iface )
{
    struct insp_map *impl = impl_from_imap( iface );
    struct insp_kv_entry *e, *next;
    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct insp_kv_entry, entry )
    {
        list_remove( &e->entry );
        free( e->key );
        if (e->val) IInspectable_Release( e->val );
        free( e );
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IMap_HSTRING_IInspectableVtbl imap_vtbl =
{ imap_QI, imap_AddRef, imap_Release, imap_GetIids, imap_GetRuntimeClassName, imap_GetTrustLevel, imap_Lookup, imap_get_Size, imap_HasKey, imap_GetView, imap_Insert, imap_Remove, imap_Clear };

DEFINE_IINSPECTABLE_( imview, IMapView_HSTRING_IInspectable, struct insp_map, impl_from_imview, IMapView_iface, &impl->IMap_iface )
static HRESULT WINAPI imview_Lookup( IMapView_HSTRING_IInspectable *iface, HSTRING k, IInspectable **v )
{ return imap_Lookup( &impl_from_imview( iface )->IMap_iface, k, v ); }
static HRESULT WINAPI imview_get_Size( IMapView_HSTRING_IInspectable *iface, unsigned int *s )
{ return imap_get_Size( &impl_from_imview( iface )->IMap_iface, s ); }
static HRESULT WINAPI imview_HasKey( IMapView_HSTRING_IInspectable *iface, HSTRING k, boolean *f )
{ return imap_HasKey( &impl_from_imview( iface )->IMap_iface, k, f ); }
static HRESULT WINAPI imview_Split( IMapView_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **a, IMapView_HSTRING_IInspectable **b )
{ *a = NULL; *b = NULL; return S_OK; }
static const IMapView_HSTRING_IInspectableVtbl imview_vtbl =
{ imview_QueryInterface, imview_AddRef, imview_Release, imview_GetIids, imview_GetRuntimeClassName, imview_GetTrustLevel, imview_Lookup, imview_get_Size, imview_HasKey, imview_Split };

DEFINE_IINSPECTABLE_( iiter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct insp_map, impl_from_iiter, IIterable_iface, &impl->IMap_iface )
static HRESULT WINAPI iiter_First( IIterable_IKeyValuePair_HSTRING_IInspectable *iface, IIterator_IKeyValuePair_HSTRING_IInspectable **first )
{
    struct insp_map *impl = impl_from_iiter( iface );
    struct insp_map_iter *it;
    struct insp_kv_entry *e;
    UINT32 count = 0;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &imiter_vtbl;
    it->ref = 1;
    EnterCriticalSection( &impl->cs );
    LIST_FOR_EACH_ENTRY( e, &impl->entries, struct insp_kv_entry, entry ) count++;
    if (count)
    {
        it->items = malloc( count * sizeof(*it->items) );
        if (it->items)
        {
            LIST_FOR_EACH_ENTRY( e, &impl->entries, struct insp_kv_entry, entry )
            {
                struct insp_kvp *kv = calloc( 1, sizeof(*kv) );
                if (kv)
                {
                    kv->iface.lpVtbl = &ikvp_vtbl;
                    kv->ref = 1;
                    http_make_hstring( e->key, &kv->key );
                    kv->val = e->val;
                    if (kv->val) IInspectable_AddRef( kv->val );
                    it->items[it->count++] = &kv->iface;
                }
            }
        }
    }
    LeaveCriticalSection( &impl->cs );
    *first = &it->iface;
    return S_OK;
}
static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl iiter_vtbl =
{ iiter_QueryInterface, iiter_AddRef, iiter_Release, iiter_GetIids, iiter_GetRuntimeClassName, iiter_GetTrustLevel, iiter_First };

HRESULT http_inspectable_map_create( IMap_HSTRING_IInspectable **out )
{
    struct insp_map *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IMap_iface.lpVtbl = &imap_vtbl;
    impl->IMapView_iface.lpVtbl = &imview_vtbl;
    impl->IIterable_iface.lpVtbl = &iiter_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    list_init( &impl->entries );
    *out = &impl->IMap_iface;
    return S_OK;
}

/* ======================== HttpTransportInformation ======================== */

struct http_transport_info
{
    IHttpTransportInformation IHttpTransportInformation_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;
    SocketSslErrorSeverity severity;
};

static inline struct http_transport_info *impl_from_tinfo( IHttpTransportInformation *iface )
{ return CONTAINING_RECORD( iface, struct http_transport_info, IHttpTransportInformation_iface ); }
static HRESULT WINAPI tinfo_QI( IHttpTransportInformation *iface, REFIID iid, void **out )
{
    struct http_transport_info *impl = impl_from_tinfo( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpTransportInformation ))
    { *out = &impl->IHttpTransportInformation_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpTransportInformation_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tinfo_AddRef( IHttpTransportInformation *iface ) { return InterlockedIncrement( &impl_from_tinfo( iface )->ref ); }
static ULONG WINAPI tinfo_Release( IHttpTransportInformation *iface )
{
    struct http_transport_info *impl = impl_from_tinfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->ftm) IUnknown_Release( impl->ftm ); free( impl ); }
    return ref;
}
static HRESULT WINAPI tinfo_GetIids( IHttpTransportInformation *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpTransportInformation, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI tinfo_GetRuntimeClassName( IHttpTransportInformation *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpTransportInformation, name ); }
static HRESULT WINAPI tinfo_GetTrustLevel( IHttpTransportInformation *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI tinfo_get_ServerCertificate( IHttpTransportInformation *iface, ICertificate **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static HRESULT WINAPI tinfo_get_ServerCertificateErrorSeverity( IHttpTransportInformation *iface, SocketSslErrorSeverity *v )
{ if (!v) return E_POINTER; *v = impl_from_tinfo( iface )->severity; return S_OK; }
static HRESULT WINAPI tinfo_get_ServerCertificateErrors( IHttpTransportInformation *iface, IVectorView_ChainValidationResult **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static HRESULT WINAPI tinfo_get_ServerIntermediateCertificates( IHttpTransportInformation *iface, IVectorView_Certificate **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const IHttpTransportInformationVtbl tinfo_vtbl =
{
    tinfo_QI, tinfo_AddRef, tinfo_Release, tinfo_GetIids, tinfo_GetRuntimeClassName, tinfo_GetTrustLevel,
    tinfo_get_ServerCertificate, tinfo_get_ServerCertificateErrorSeverity,
    tinfo_get_ServerCertificateErrors, tinfo_get_ServerIntermediateCertificates,
};
DEFINE_IINSPECTABLE( tinfo_str, IStringable, struct http_transport_info, IHttpTransportInformation_iface )
static HRESULT WINAPI tinfo_str_ToString( IStringable *iface, HSTRING *out )
{ return http_make_hstring( L"HttpTransportInformation", out ); }
static const IStringableVtbl tinfo_str_vtbl =
{ tinfo_str_QueryInterface, tinfo_str_AddRef, tinfo_str_Release, tinfo_str_GetIids, tinfo_str_GetRuntimeClassName, tinfo_str_GetTrustLevel, tinfo_str_ToString };

HRESULT http_transport_info_create( IHttpTransportInformation **out )
{
    struct http_transport_info *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->IHttpTransportInformation_iface.lpVtbl = &tinfo_vtbl;
    impl->IStringable_iface.lpVtbl = &tinfo_str_vtbl;
    impl->ref = 1;
    *out = &impl->IHttpTransportInformation_iface;
    return S_OK;
}

/* ======================== HttpRequestMessage ======================== */

struct http_request_message
{
    IHttpRequestMessage IHttpRequestMessage_iface;
    IHttpRequestMessage2 IHttpRequestMessage2_iface;
    IClosable IClosable_iface;
    IStringable IStringable_iface;
    struct http_weak_source weak_src;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    BOOL closed;

    IHttpContent *content;
    IHttpRequestHeaderCollection *headers;
    IHttpMethod *method;
    IMap_HSTRING_IInspectable *properties;
    IUriRuntimeClass *uri;
    IHttpTransportInformation *transport_info;
    HSTRING privacy_annotation;
};

static inline struct http_request_message *impl_from_req( IHttpRequestMessage *iface )
{ return CONTAINING_RECORD( iface, struct http_request_message, IHttpRequestMessage_iface ); }

static HRESULT WINAPI req_QI( IHttpRequestMessage *iface, REFIID iid, void **out )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpRequestMessage ))
    { *out = &impl->IHttpRequestMessage_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpRequestMessage2 ))
    { *out = &impl->IHttpRequestMessage2_iface; IHttpRequestMessage2_AddRef( &impl->IHttpRequestMessage2_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClosable ))
    { *out = &impl->IClosable_iface; IClosable_AddRef( &impl->IClosable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (http_is_weak_ref_source_iid( iid ))
    { *out = &impl->weak_src.IWeakReferenceSource_iface; IHttpRequestMessage_AddRef( iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpRequestMessage_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI req_AddRef( IHttpRequestMessage *iface ) { return InterlockedIncrement( &impl_from_req( iface )->ref ); }
static ULONG WINAPI req_Release( IHttpRequestMessage *iface )
{
    struct http_request_message *impl = impl_from_req( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        http_weak_source_invalidate( &impl->weak_src );
        if (impl->content) IHttpContent_Release( impl->content );
        if (impl->headers) IHttpRequestHeaderCollection_Release( impl->headers );
        if (impl->method) IHttpMethod_Release( impl->method );
        if (impl->properties) IMap_HSTRING_IInspectable_Release( impl->properties );
        if (impl->uri) IUriRuntimeClass_Release( impl->uri );
        if (impl->transport_info) IHttpTransportInformation_Release( impl->transport_info );
        WindowsDeleteString( impl->privacy_annotation );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI req_GetIids( IHttpRequestMessage *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IHttpRequestMessage, IID_IHttpRequestMessage2, IID_IClosable, IID_IStringable };
    return http_copy_iids( list, ARRAY_SIZE(list), count, iids );
}
static HRESULT WINAPI req_GetRuntimeClassName( IHttpRequestMessage *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpRequestMessage, name ); }
static HRESULT WINAPI req_GetTrustLevel( IHttpRequestMessage *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI req_get_Content( IHttpRequestMessage *iface, IHttpContent **v )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->content; if (*v) IHttpContent_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_put_Content( IHttpRequestMessage *iface, IHttpContent *v )
{
    struct http_request_message *impl = impl_from_req( iface );
    IHttpContent *old;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return RO_E_CLOSED; }
    old = impl->content; impl->content = v; if (v) IHttpContent_AddRef( v );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpContent_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_get_Headers( IHttpRequestMessage *iface, IHttpRequestHeaderCollection **v )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->headers; IHttpRequestHeaderCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_get_Method( IHttpRequestMessage *iface, IHttpMethod **v )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->method; if (*v) IHttpMethod_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_put_Method( IHttpRequestMessage *iface, IHttpMethod *v )
{
    struct http_request_message *impl = impl_from_req( iface );
    IHttpMethod *old;
    if (!v) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return RO_E_CLOSED; }
    old = impl->method; impl->method = v; IHttpMethod_AddRef( v );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpMethod_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_get_Properties( IHttpRequestMessage *iface, IMap_HSTRING_IInspectable **v )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->properties; IMap_HSTRING_IInspectable_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_get_RequestUri( IHttpRequestMessage *iface, IUriRuntimeClass **v )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->uri; if (*v) IUriRuntimeClass_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI req_put_RequestUri( IHttpRequestMessage *iface, IUriRuntimeClass *v )
{
    struct http_request_message *impl = impl_from_req( iface );
    IUriRuntimeClass *old;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return RO_E_CLOSED; }
    old = impl->uri; impl->uri = v; if (v) IUriRuntimeClass_AddRef( v );
    LeaveCriticalSection( &impl->cs );
    if (old) IUriRuntimeClass_Release( old );
    return S_OK;
}
static HRESULT WINAPI req_get_TransportInformation( IHttpRequestMessage *iface, IHttpTransportInformation **v )
{
    struct http_request_message *impl = impl_from_req( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->transport_info; IHttpTransportInformation_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IHttpRequestMessageVtbl req_vtbl =
{
    req_QI, req_AddRef, req_Release, req_GetIids, req_GetRuntimeClassName, req_GetTrustLevel,
    req_get_Content, req_put_Content, req_get_Headers, req_get_Method, req_put_Method,
    req_get_Properties, req_get_RequestUri, req_put_RequestUri, req_get_TransportInformation,
};

DEFINE_IINSPECTABLE( req2, IHttpRequestMessage2, struct http_request_message, IHttpRequestMessage_iface )
static HRESULT WINAPI req2_get_PrivacyAnnotation( IHttpRequestMessage2 *iface, HSTRING *v )
{
    struct http_request_message *impl = impl_from_IHttpRequestMessage2( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->privacy_annotation, v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI req2_put_PrivacyAnnotation( IHttpRequestMessage2 *iface, HSTRING v )
{
    struct http_request_message *impl = impl_from_IHttpRequestMessage2( iface );
    HSTRING dup = NULL, old;
    if (v) WindowsDuplicateString( v, &dup );
    EnterCriticalSection( &impl->cs );
    old = impl->privacy_annotation; impl->privacy_annotation = dup;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static const IHttpRequestMessage2Vtbl req2_vtbl =
{ req2_QueryInterface, req2_AddRef, req2_Release, req2_GetIids, req2_GetRuntimeClassName, req2_GetTrustLevel, req2_get_PrivacyAnnotation, req2_put_PrivacyAnnotation };

DEFINE_IINSPECTABLE_( req_closable, IClosable, struct http_request_message, impl_from_req_close, IClosable_iface, &impl->IHttpRequestMessage_iface )
static HRESULT WINAPI req_closable_Close( IClosable *iface )
{
    struct http_request_message *impl = impl_from_req_close( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IClosableVtbl req_closable_vtbl =
{ req_closable_QueryInterface, req_closable_AddRef, req_closable_Release, req_closable_GetIids, req_closable_GetRuntimeClassName, req_closable_GetTrustLevel, req_closable_Close };

DEFINE_IINSPECTABLE_( req_str, IStringable, struct http_request_message, impl_from_req_str, IStringable_iface, &impl->IHttpRequestMessage_iface )
static HRESULT WINAPI req_str_ToString( IStringable *iface, HSTRING *out )
{
    struct http_request_message *impl = impl_from_req_str( iface );
    HSTRING hm = NULL, hu = NULL;
    WCHAR buf[512];
    EnterCriticalSection( &impl->cs );
    if (impl->method) IHttpMethod_get_Method( impl->method, &hm );
    if (impl->uri) IUriRuntimeClass_get_AbsoluteUri( impl->uri, &hu );
    LeaveCriticalSection( &impl->cs );
    swprintf( buf, ARRAY_SIZE(buf), L"Method: %s, RequestUri: %s",
            hm ? WindowsGetStringRawBuffer( hm, NULL ) : L"(null)",
            hu ? WindowsGetStringRawBuffer( hu, NULL ) : L"(null)" );
    WindowsDeleteString( hm ); WindowsDeleteString( hu );
    return http_make_hstring( buf, out );
}
static const IStringableVtbl req_str_vtbl =
{ req_str_QueryInterface, req_str_AddRef, req_str_Release, req_str_GetIids, req_str_GetRuntimeClassName, req_str_GetTrustLevel, req_str_ToString };

HRESULT http_request_message_create( IHttpMethod *method, IUriRuntimeClass *uri, IHttpRequestMessage **out )
{
    struct http_request_message *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpRequestMessage_iface.lpVtbl = &req_vtbl;
    impl->IHttpRequestMessage2_iface.lpVtbl = &req2_vtbl;
    impl->IClosable_iface.lpVtbl = &req_closable_vtbl;
    impl->IStringable_iface.lpVtbl = &req_str_vtbl;
    impl->ref = 1;
    http_weak_source_init( &impl->weak_src, (IUnknown *)&impl->IHttpRequestMessage_iface, &impl->ref );
    InitializeCriticalSection( &impl->cs );

    if (FAILED(hr = http_request_headers_create( &impl->headers )) ||
        FAILED(hr = http_inspectable_map_create( &impl->properties )) ||
        FAILED(hr = http_transport_info_create( &impl->transport_info )))
    {
        IHttpRequestMessage_Release( &impl->IHttpRequestMessage_iface );
        return hr;
    }

    if (method) { impl->method = method; IHttpMethod_AddRef( method ); }
    else if (FAILED(hr = http_method_create( L"GET", &impl->method )))
    {
        IHttpRequestMessage_Release( &impl->IHttpRequestMessage_iface );
        return hr;
    }

    if (uri) { impl->uri = uri; IUriRuntimeClass_AddRef( uri ); }
    *out = &impl->IHttpRequestMessage_iface;
    return S_OK;
}

/* HttpRequestMessage factory */
struct req_af
{
    IActivationFactory IActivationFactory_iface;
    IHttpRequestMessageFactory IHttpRequestMessageFactory_iface;
};
static inline struct req_af *impl_from_req_af( IActivationFactory *iface )
{ return CONTAINING_RECORD( iface, struct req_af, IActivationFactory_iface ); }
static HRESULT WINAPI req_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct req_af *impl = impl_from_req_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpRequestMessageFactory ))
    { *out = &impl->IHttpRequestMessageFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI req_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI req_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI req_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IActivationFactory, IID_IHttpRequestMessageFactory }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI req_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpRequestMessage, name ); }
static HRESULT WINAPI req_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI req_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    IHttpRequestMessage *m = NULL;
    HRESULT hr = http_request_message_create( NULL, NULL, &m );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)m;
    return hr;
}
static const IActivationFactoryVtbl req_af_vtbl =
{ req_af_QI, req_af_AddRef, req_af_Release, req_af_GetIids, req_af_GetRuntimeClassName, req_af_GetTrustLevel, req_af_ActivateInstance };

DEFINE_IINSPECTABLE( req_fac, IHttpRequestMessageFactory, struct req_af, IActivationFactory_iface )
static HRESULT WINAPI req_fac_Create( IHttpRequestMessageFactory *iface, IHttpMethod *method, IUriRuntimeClass *uri, IHttpRequestMessage **out )
{
    if (!method) return E_INVALIDARG;
    return http_request_message_create( method, uri, out );
}
static const IHttpRequestMessageFactoryVtbl req_fac_vtbl =
{ req_fac_QueryInterface, req_fac_AddRef, req_fac_Release, req_fac_GetIids, req_fac_GetRuntimeClassName, req_fac_GetTrustLevel, req_fac_Create };

static struct req_af req_af_singleton = { { &req_af_vtbl }, { &req_fac_vtbl } };
IActivationFactory *http_request_message_factory = &req_af_singleton.IActivationFactory_iface;

/* ======================== HttpResponseMessage ======================== */

static const WCHAR *default_reason_phrase( HttpStatusCode code )
{
    switch (code)
    {
    case HttpStatusCode_Continue: return L"Continue";
    case HttpStatusCode_SwitchingProtocols: return L"Switching Protocols";
    case HttpStatusCode_Ok: return L"OK";
    case HttpStatusCode_Created: return L"Created";
    case HttpStatusCode_Accepted: return L"Accepted";
    case HttpStatusCode_NoContent: return L"No Content";
    case HttpStatusCode_PartialContent: return L"Partial Content";
    case HttpStatusCode_MovedPermanently: return L"Moved Permanently";
    case HttpStatusCode_Found: return L"Found";
    case HttpStatusCode_NotModified: return L"Not Modified";
    case HttpStatusCode_TemporaryRedirect: return L"Temporary Redirect";
    case HttpStatusCode_BadRequest: return L"Bad Request";
    case HttpStatusCode_Unauthorized: return L"Unauthorized";
    case HttpStatusCode_Forbidden: return L"Forbidden";
    case HttpStatusCode_NotFound: return L"Not Found";
    case HttpStatusCode_MethodNotAllowed: return L"Method Not Allowed";
    case HttpStatusCode_RequestTimeout: return L"Request Timeout";
    case HttpStatusCode_Conflict: return L"Conflict";
    case HttpStatusCode_Gone: return L"Gone";
    case HttpStatusCode_TooManyRequests: return L"Too Many Requests";
    case HttpStatusCode_InternalServerError: return L"Internal Server Error";
    case HttpStatusCode_NotImplemented: return L"Not Implemented";
    case HttpStatusCode_BadGateway: return L"Bad Gateway";
    case HttpStatusCode_ServiceUnavailable: return L"Service Unavailable";
    case HttpStatusCode_GatewayTimeout: return L"Gateway Timeout";
    default: return L"";
    }
}

struct http_response_message
{
    IHttpResponseMessage IHttpResponseMessage_iface;
    IClosable IClosable_iface;
    IStringable IStringable_iface;
    struct http_weak_source weak_src;
    IUnknown *ftm;
    LONG ref;
    CRITICAL_SECTION cs;
    BOOL closed;

    IHttpContent *content;
    IHttpResponseHeaderCollection *headers;
    HSTRING reason_phrase;
    IHttpRequestMessage *request_msg;
    HttpResponseMessageSource source;
    HttpStatusCode status_code;
    HttpVersion version;
};

static inline struct http_response_message *impl_from_resp( IHttpResponseMessage *iface )
{ return CONTAINING_RECORD( iface, struct http_response_message, IHttpResponseMessage_iface ); }

static HRESULT WINAPI resp_QI( IHttpResponseMessage *iface, REFIID iid, void **out )
{
    struct http_response_message *impl = impl_from_resp( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IHttpResponseMessage ))
    { *out = &impl->IHttpResponseMessage_iface; IInspectable_AddRef( (IInspectable *)*out ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IClosable ))
    { *out = &impl->IClosable_iface; IClosable_AddRef( &impl->IClosable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable ))
    { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (http_is_weak_ref_source_iid( iid ))
    { *out = &impl->weak_src.IWeakReferenceSource_iface; IHttpResponseMessage_AddRef( iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->IHttpResponseMessage_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI resp_AddRef( IHttpResponseMessage *iface ) { return InterlockedIncrement( &impl_from_resp( iface )->ref ); }
static ULONG WINAPI resp_Release( IHttpResponseMessage *iface )
{
    struct http_response_message *impl = impl_from_resp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        http_weak_source_invalidate( &impl->weak_src );
        if (impl->content) IHttpContent_Release( impl->content );
        if (impl->headers) IHttpResponseHeaderCollection_Release( impl->headers );
        WindowsDeleteString( impl->reason_phrase );
        if (impl->request_msg) IHttpRequestMessage_Release( impl->request_msg );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        DeleteCriticalSection( &impl->cs );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI resp_GetIids( IHttpResponseMessage *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IHttpResponseMessage, IID_IClosable, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI resp_GetRuntimeClassName( IHttpResponseMessage *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpResponseMessage, name ); }
static HRESULT WINAPI resp_GetTrustLevel( IHttpResponseMessage *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI resp_get_Content( IHttpResponseMessage *iface, IHttpContent **v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->content; if (*v) IHttpContent_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_put_Content( IHttpResponseMessage *iface, IHttpContent *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    IHttpContent *old;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); return RO_E_CLOSED; }
    old = impl->content; impl->content = v; if (v) IHttpContent_AddRef( v );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpContent_Release( old );
    return S_OK;
}
static HRESULT WINAPI resp_get_Headers( IHttpResponseMessage *iface, IHttpResponseHeaderCollection **v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    if (impl->closed) { LeaveCriticalSection( &impl->cs ); *v = NULL; return RO_E_CLOSED; }
    *v = impl->headers; IHttpResponseHeaderCollection_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_get_IsSuccessStatusCode( IHttpResponseMessage *iface, boolean *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    if (!v) return E_POINTER;
    EnterCriticalSection( &impl->cs );
    *v = (impl->status_code >= 200 && impl->status_code <= 299);
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_get_ReasonPhrase( IHttpResponseMessage *iface, HSTRING *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = WindowsDuplicateString( impl->reason_phrase, v );
    LeaveCriticalSection( &impl->cs );
    return hr;
}
static HRESULT WINAPI resp_put_ReasonPhrase( IHttpResponseMessage *iface, HSTRING v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    HSTRING dup = NULL, old;
    if (v) WindowsDuplicateString( v, &dup );
    EnterCriticalSection( &impl->cs );
    old = impl->reason_phrase; impl->reason_phrase = dup;
    LeaveCriticalSection( &impl->cs );
    WindowsDeleteString( old );
    return S_OK;
}
static HRESULT WINAPI resp_get_RequestMessage( IHttpResponseMessage *iface, IHttpRequestMessage **v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs );
    *v = impl->request_msg; if (*v) IHttpRequestMessage_AddRef( *v );
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_put_RequestMessage( IHttpResponseMessage *iface, IHttpRequestMessage *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    IHttpRequestMessage *old;
    EnterCriticalSection( &impl->cs );
    old = impl->request_msg; impl->request_msg = v; if (v) IHttpRequestMessage_AddRef( v );
    LeaveCriticalSection( &impl->cs );
    if (old) IHttpRequestMessage_Release( old );
    return S_OK;
}
static HRESULT WINAPI resp_get_Source( IHttpResponseMessage *iface, HttpResponseMessageSource *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->source; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_put_Source( IHttpResponseMessage *iface, HttpResponseMessageSource v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs ); impl->source = v; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_get_StatusCode( IHttpResponseMessage *iface, HttpStatusCode *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->status_code; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_put_StatusCode( IHttpResponseMessage *iface, HttpStatusCode v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs ); impl->status_code = v; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_get_Version( IHttpResponseMessage *iface, HttpVersion *v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs ); *v = impl->version; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_put_Version( IHttpResponseMessage *iface, HttpVersion v )
{
    struct http_response_message *impl = impl_from_resp( iface );
    EnterCriticalSection( &impl->cs ); impl->version = v; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static HRESULT WINAPI resp_EnsureSuccessStatusCode( IHttpResponseMessage *iface, IHttpResponseMessage **out )
{
    struct http_response_message *impl = impl_from_resp( iface );
    HttpStatusCode sc;
    if (!out) return E_POINTER;
    *out = NULL;
    EnterCriticalSection( &impl->cs );
    sc = impl->status_code;
    LeaveCriticalSection( &impl->cs );
    if (sc >= 200 && sc <= 299)
    {
        *out = iface;
        IHttpResponseMessage_AddRef( iface );
        return S_OK;
    }
    return (HRESULT)(0x80190000 | ((DWORD)sc & 0xFFFF));
}
static const IHttpResponseMessageVtbl resp_vtbl =
{
    resp_QI, resp_AddRef, resp_Release, resp_GetIids, resp_GetRuntimeClassName, resp_GetTrustLevel,
    resp_get_Content, resp_put_Content, resp_get_Headers, resp_get_IsSuccessStatusCode,
    resp_get_ReasonPhrase, resp_put_ReasonPhrase, resp_get_RequestMessage, resp_put_RequestMessage,
    resp_get_Source, resp_put_Source, resp_get_StatusCode, resp_put_StatusCode,
    resp_get_Version, resp_put_Version, resp_EnsureSuccessStatusCode,
};

DEFINE_IINSPECTABLE_( resp_closable, IClosable, struct http_response_message, impl_from_resp_close, IClosable_iface, &impl->IHttpResponseMessage_iface )
static HRESULT WINAPI resp_closable_Close( IClosable *iface )
{
    struct http_response_message *impl = impl_from_resp_close( iface );
    EnterCriticalSection( &impl->cs ); impl->closed = TRUE; LeaveCriticalSection( &impl->cs );
    return S_OK;
}
static const IClosableVtbl resp_closable_vtbl =
{ resp_closable_QueryInterface, resp_closable_AddRef, resp_closable_Release, resp_closable_GetIids, resp_closable_GetRuntimeClassName, resp_closable_GetTrustLevel, resp_closable_Close };

DEFINE_IINSPECTABLE_( resp_str, IStringable, struct http_response_message, impl_from_resp_str, IStringable_iface, &impl->IHttpResponseMessage_iface )
static HRESULT WINAPI resp_str_ToString( IStringable *iface, HSTRING *out )
{
    struct http_response_message *impl = impl_from_resp_str( iface );
    WCHAR buf[256];
    EnterCriticalSection( &impl->cs );
    swprintf( buf, ARRAY_SIZE(buf), L"StatusCode: %d, ReasonPhrase: '%s'",
            (int)impl->status_code, WindowsGetStringRawBuffer( impl->reason_phrase, NULL ) );
    LeaveCriticalSection( &impl->cs );
    return http_make_hstring( buf, out );
}
static const IStringableVtbl resp_str_vtbl =
{ resp_str_QueryInterface, resp_str_AddRef, resp_str_Release, resp_str_GetIids, resp_str_GetRuntimeClassName, resp_str_GetTrustLevel, resp_str_ToString };

HRESULT http_response_message_create( HttpStatusCode status, IHttpResponseMessage **out )
{
    struct http_response_message *impl;
    HRESULT hr;
    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IHttpResponseMessage_iface.lpVtbl = &resp_vtbl;
    impl->IClosable_iface.lpVtbl = &resp_closable_vtbl;
    impl->IStringable_iface.lpVtbl = &resp_str_vtbl;
    impl->ref = 1;
    http_weak_source_init( &impl->weak_src, (IUnknown *)&impl->IHttpResponseMessage_iface, &impl->ref );
    impl->status_code = status;
    impl->version = HttpVersion_Http11;
    impl->source = HttpResponseMessageSource_None;
    InitializeCriticalSection( &impl->cs );

    if (FAILED(hr = http_response_headers_create( &impl->headers )))
    {
        IHttpResponseMessage_Release( &impl->IHttpResponseMessage_iface );
        return hr;
    }
    http_make_hstring( default_reason_phrase( status ), &impl->reason_phrase );
    *out = &impl->IHttpResponseMessage_iface;
    return S_OK;
}

struct resp_af
{
    IActivationFactory IActivationFactory_iface;
    IHttpResponseMessageFactory IHttpResponseMessageFactory_iface;
};
static inline struct resp_af *impl_from_resp_af( IActivationFactory *iface )
{ return CONTAINING_RECORD( iface, struct resp_af, IActivationFactory_iface ); }
static HRESULT WINAPI resp_af_QI( IActivationFactory *iface, REFIID iid, void **out )
{
    struct resp_af *impl = impl_from_resp_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) || IsEqualGUID( iid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( iid, &IID_IHttpResponseMessageFactory ))
    { *out = &impl->IHttpResponseMessageFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI resp_af_AddRef( IActivationFactory *iface ) { return 2; }
static ULONG WINAPI resp_af_Release( IActivationFactory *iface ) { return 1; }
static HRESULT WINAPI resp_af_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{ const IID list[] = { IID_IActivationFactory, IID_IHttpResponseMessageFactory }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI resp_af_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{ return http_make_hstring( RuntimeClass_Windows_Web_Http_HttpResponseMessage, name ); }
static HRESULT WINAPI resp_af_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI resp_af_ActivateInstance( IActivationFactory *iface, IInspectable **inst )
{
    IHttpResponseMessage *m = NULL;
    HRESULT hr = http_response_message_create( HttpStatusCode_Ok, &m );
    if (SUCCEEDED(hr)) *inst = (IInspectable *)m;
    return hr;
}
static const IActivationFactoryVtbl resp_af_vtbl =
{ resp_af_QI, resp_af_AddRef, resp_af_Release, resp_af_GetIids, resp_af_GetRuntimeClassName, resp_af_GetTrustLevel, resp_af_ActivateInstance };

DEFINE_IINSPECTABLE( resp_fac, IHttpResponseMessageFactory, struct resp_af, IActivationFactory_iface )
static HRESULT WINAPI resp_fac_Create( IHttpResponseMessageFactory *iface, HttpStatusCode sc, IHttpResponseMessage **out )
{ return http_response_message_create( sc, out ); }
static const IHttpResponseMessageFactoryVtbl resp_fac_vtbl =
{ resp_fac_QueryInterface, resp_fac_AddRef, resp_fac_Release, resp_fac_GetIids, resp_fac_GetRuntimeClassName, resp_fac_GetTrustLevel, resp_fac_Create };

static struct resp_af resp_af_singleton = { { &resp_af_vtbl }, { &resp_fac_vtbl } };
IActivationFactory *http_response_message_factory = &resp_af_singleton.IActivationFactory_iface;

/* ======================== IHttpClient2 Try* Result Objects ======================== */

struct http_try_result
{
    IHttpRequestResult req_iface;
    IHttpGetStringResult str_res_iface;
    IHttpGetBufferResult buf_res_iface;
    IHttpGetInputStreamResult istream_res_iface;
    IClosable IClosable_iface;
    IStringable IStringable_iface;
    IUnknown *ftm;
    LONG ref;

    IID primary_iid;
    const WCHAR *class_name;
    HRESULT extended_error;
    IHttpRequestMessage *req;
    IHttpResponseMessage *resp;
    boolean succeeded;
    HSTRING val_str;
    IBuffer *val_buf;
    IInputStream *val_istream;
};

static inline struct http_try_result *impl_from_tryres( IHttpRequestResult *iface )
{ return CONTAINING_RECORD( iface, struct http_try_result, req_iface ); }
static HRESULT WINAPI tryres_QI( IHttpRequestResult *iface, REFIID iid, void **out )
{
    struct http_try_result *impl = impl_from_tryres( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) || IsEqualGUID( iid, &IID_IAgileObject ))
    {
        if (IsEqualGUID( &impl->primary_iid, &IID_IHttpRequestResult )) *out = &impl->req_iface;
        else if (IsEqualGUID( &impl->primary_iid, &IID_IHttpGetStringResult )) *out = &impl->str_res_iface;
        else if (IsEqualGUID( &impl->primary_iid, &IID_IHttpGetBufferResult )) *out = &impl->buf_res_iface;
        else *out = &impl->istream_res_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &impl->primary_iid ))
    {
        if (IsEqualGUID( iid, &IID_IHttpRequestResult )) *out = &impl->req_iface;
        else if (IsEqualGUID( iid, &IID_IHttpGetStringResult )) *out = &impl->str_res_iface;
        else if (IsEqualGUID( iid, &IID_IHttpGetBufferResult )) *out = &impl->buf_res_iface;
        else *out = &impl->istream_res_iface;
        IInspectable_AddRef( (IInspectable *)*out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IClosable )) { *out = &impl->IClosable_iface; IClosable_AddRef( &impl->IClosable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IStringable )) { *out = &impl->IStringable_iface; IStringable_AddRef( &impl->IStringable_iface ); return S_OK; }
    if (IsEqualGUID( iid, &IID_IMarshal ))
        return http_query_ftm( &impl->ftm, (IUnknown *)&impl->req_iface, iid, out );
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tryres_AddRef( IHttpRequestResult *iface ) { return InterlockedIncrement( &impl_from_tryres( iface )->ref ); }
static ULONG WINAPI tryres_Release( IHttpRequestResult *iface )
{
    struct http_try_result *impl = impl_from_tryres( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->req) IHttpRequestMessage_Release( impl->req );
        if (impl->resp) IHttpResponseMessage_Release( impl->resp );
        WindowsDeleteString( impl->val_str );
        if (impl->val_buf) IBuffer_Release( impl->val_buf );
        if (impl->val_istream) IInputStream_Release( impl->val_istream );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tryres_GetIids( IHttpRequestResult *iface, ULONG *count, IID **iids )
{ const IID list[] = { impl_from_tryres( iface )->primary_iid, IID_IClosable, IID_IStringable }; return http_copy_iids( list, ARRAY_SIZE(list), count, iids ); }
static HRESULT WINAPI tryres_GetRuntimeClassName( IHttpRequestResult *iface, HSTRING *name )
{ return http_make_hstring( impl_from_tryres( iface )->class_name, name ); }
static HRESULT WINAPI tryres_GetTrustLevel( IHttpRequestResult *iface, TrustLevel *level )
{ if (!level) return E_POINTER; *level = BaseTrust; return S_OK; }
static HRESULT WINAPI tryres_get_ExtendedError( IHttpRequestResult *iface, HRESULT *v )
{ *v = impl_from_tryres( iface )->extended_error; return S_OK; }
static HRESULT WINAPI tryres_get_RequestMessage( IHttpRequestResult *iface, IHttpRequestMessage **v )
{ *v = impl_from_tryres( iface )->req; if (*v) IHttpRequestMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_get_ResponseMessage( IHttpRequestResult *iface, IHttpResponseMessage **v )
{ *v = impl_from_tryres( iface )->resp; if (*v) IHttpResponseMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_get_Succeeded( IHttpRequestResult *iface, boolean *v )
{ *v = impl_from_tryres( iface )->succeeded; return S_OK; }
static const IHttpRequestResultVtbl tryres_req_vtbl =
{ tryres_QI, tryres_AddRef, tryres_Release, tryres_GetIids, tryres_GetRuntimeClassName, tryres_GetTrustLevel, tryres_get_ExtendedError, tryres_get_RequestMessage, tryres_get_ResponseMessage, tryres_get_Succeeded };

DEFINE_IINSPECTABLE_( tryres_str_res, IHttpGetStringResult, struct http_try_result, impl_from_tr_str, str_res_iface, &impl->req_iface )
static HRESULT WINAPI tryres_str_res_ExtErr( IHttpGetStringResult *i, HRESULT *v ) { *v = impl_from_tr_str( i )->extended_error; return S_OK; }
static HRESULT WINAPI tryres_str_res_Req( IHttpGetStringResult *i, IHttpRequestMessage **v ) { *v = impl_from_tr_str( i )->req; if (*v) IHttpRequestMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_str_res_Resp( IHttpGetStringResult *i, IHttpResponseMessage **v ) { *v = impl_from_tr_str( i )->resp; if (*v) IHttpResponseMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_str_res_Succ( IHttpGetStringResult *i, boolean *v ) { *v = impl_from_tr_str( i )->succeeded; return S_OK; }
static HRESULT WINAPI tryres_str_res_Val( IHttpGetStringResult *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_tr_str( i )->val_str, v ); }
static const IHttpGetStringResultVtbl tryres_str_vtbl =
{ tryres_str_res_QueryInterface, tryres_str_res_AddRef, tryres_str_res_Release, tryres_str_res_GetIids, tryres_str_res_GetRuntimeClassName, tryres_str_res_GetTrustLevel, tryres_str_res_ExtErr, tryres_str_res_Req, tryres_str_res_Resp, tryres_str_res_Succ, tryres_str_res_Val };

DEFINE_IINSPECTABLE_( tryres_buf_res, IHttpGetBufferResult, struct http_try_result, impl_from_tr_buf, buf_res_iface, &impl->req_iface )
static HRESULT WINAPI tryres_buf_res_ExtErr( IHttpGetBufferResult *i, HRESULT *v ) { *v = impl_from_tr_buf( i )->extended_error; return S_OK; }
static HRESULT WINAPI tryres_buf_res_Req( IHttpGetBufferResult *i, IHttpRequestMessage **v ) { *v = impl_from_tr_buf( i )->req; if (*v) IHttpRequestMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_buf_res_Resp( IHttpGetBufferResult *i, IHttpResponseMessage **v ) { *v = impl_from_tr_buf( i )->resp; if (*v) IHttpResponseMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_buf_res_Succ( IHttpGetBufferResult *i, boolean *v ) { *v = impl_from_tr_buf( i )->succeeded; return S_OK; }
static HRESULT WINAPI tryres_buf_res_Val( IHttpGetBufferResult *i, IBuffer **v ) { *v = impl_from_tr_buf( i )->val_buf; if (*v) IBuffer_AddRef( *v ); return S_OK; }
static const IHttpGetBufferResultVtbl tryres_buf_vtbl =
{ tryres_buf_res_QueryInterface, tryres_buf_res_AddRef, tryres_buf_res_Release, tryres_buf_res_GetIids, tryres_buf_res_GetRuntimeClassName, tryres_buf_res_GetTrustLevel, tryres_buf_res_ExtErr, tryres_buf_res_Req, tryres_buf_res_Resp, tryres_buf_res_Succ, tryres_buf_res_Val };

DEFINE_IINSPECTABLE_( tryres_is_res, IHttpGetInputStreamResult, struct http_try_result, impl_from_tr_is, istream_res_iface, &impl->req_iface )
static HRESULT WINAPI tryres_is_res_ExtErr( IHttpGetInputStreamResult *i, HRESULT *v ) { *v = impl_from_tr_is( i )->extended_error; return S_OK; }
static HRESULT WINAPI tryres_is_res_Req( IHttpGetInputStreamResult *i, IHttpRequestMessage **v ) { *v = impl_from_tr_is( i )->req; if (*v) IHttpRequestMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_is_res_Resp( IHttpGetInputStreamResult *i, IHttpResponseMessage **v ) { *v = impl_from_tr_is( i )->resp; if (*v) IHttpResponseMessage_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tryres_is_res_Succ( IHttpGetInputStreamResult *i, boolean *v ) { *v = impl_from_tr_is( i )->succeeded; return S_OK; }
static HRESULT WINAPI tryres_is_res_Val( IHttpGetInputStreamResult *i, IInputStream **v ) { *v = impl_from_tr_is( i )->val_istream; if (*v) IInputStream_AddRef( *v ); return S_OK; }
static const IHttpGetInputStreamResultVtbl tryres_is_vtbl =
{ tryres_is_res_QueryInterface, tryres_is_res_AddRef, tryres_is_res_Release, tryres_is_res_GetIids, tryres_is_res_GetRuntimeClassName, tryres_is_res_GetTrustLevel, tryres_is_res_ExtErr, tryres_is_res_Req, tryres_is_res_Resp, tryres_is_res_Succ, tryres_is_res_Val };

DEFINE_IINSPECTABLE_( tryres_close, IClosable, struct http_try_result, impl_from_tryres_close, IClosable_iface, &impl->req_iface )
static HRESULT WINAPI tryres_close_Close( IClosable *iface ) { return S_OK; }
static const IClosableVtbl tryres_close_vtbl =
{ tryres_close_QueryInterface, tryres_close_AddRef, tryres_close_Release, tryres_close_GetIids, tryres_close_GetRuntimeClassName, tryres_close_GetTrustLevel, tryres_close_Close };

DEFINE_IINSPECTABLE_( tryres_str, IStringable, struct http_try_result, impl_from_tryres_str, IStringable_iface, &impl->req_iface )
static HRESULT WINAPI tryres_str_ToString( IStringable *iface, HSTRING *out )
{ return http_make_hstring( impl_from_tryres_str( iface )->class_name, out ); }
static const IStringableVtbl tryres_stringable_vtbl =
{ tryres_str_QueryInterface, tryres_str_AddRef, tryres_str_Release, tryres_str_GetIids, tryres_str_GetRuntimeClassName, tryres_str_GetTrustLevel, tryres_str_ToString };

static struct http_try_result *tryres_alloc( REFIID iid, const WCHAR *cls, HRESULT err,
        IHttpRequestMessage *req, IHttpResponseMessage *resp, boolean succ )
{
    struct http_try_result *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return NULL;
    impl->req_iface.lpVtbl = &tryres_req_vtbl;
    impl->str_res_iface.lpVtbl = &tryres_str_vtbl;
    impl->buf_res_iface.lpVtbl = &tryres_buf_vtbl;
    impl->istream_res_iface.lpVtbl = &tryres_is_vtbl;
    impl->IClosable_iface.lpVtbl = &tryres_close_vtbl;
    impl->IStringable_iface.lpVtbl = &tryres_stringable_vtbl;
    impl->ref = 1;
    impl->primary_iid = *iid;
    impl->class_name = cls;
    impl->extended_error = err;
    impl->succeeded = succ;
    if (req) { impl->req = req; IHttpRequestMessage_AddRef( req ); }
    if (resp) { impl->resp = resp; IHttpResponseMessage_AddRef( resp ); }
    return impl;
}

HRESULT http_request_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, IHttpRequestResult **out )
{
    struct http_try_result *impl = tryres_alloc( &IID_IHttpRequestResult,
            RuntimeClass_Windows_Web_Http_HttpRequestResult, err, req, resp, succeeded );
    if (!impl) return E_OUTOFMEMORY;
    *out = &impl->req_iface;
    return S_OK;
}

HRESULT http_get_string_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, HSTRING val, IHttpGetStringResult **out )
{
    struct http_try_result *impl = tryres_alloc( &IID_IHttpGetStringResult,
            RuntimeClass_Windows_Web_Http_HttpGetStringResult, err, req, resp, succeeded );
    if (!impl) return E_OUTOFMEMORY;
    if (val) WindowsDuplicateString( val, &impl->val_str );
    *out = &impl->str_res_iface;
    return S_OK;
}

HRESULT http_get_buffer_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, IBuffer *val, IHttpGetBufferResult **out )
{
    struct http_try_result *impl = tryres_alloc( &IID_IHttpGetBufferResult,
            RuntimeClass_Windows_Web_Http_HttpGetBufferResult, err, req, resp, succeeded );
    if (!impl) return E_OUTOFMEMORY;
    if (val) { impl->val_buf = val; IBuffer_AddRef( val ); }
    *out = &impl->buf_res_iface;
    return S_OK;
}

HRESULT http_get_input_stream_result_create( HRESULT err, IHttpRequestMessage *req, IHttpResponseMessage *resp,
        boolean succeeded, IInputStream *val, IHttpGetInputStreamResult **out )
{
    struct http_try_result *impl = tryres_alloc( &IID_IHttpGetInputStreamResult,
            RuntimeClass_Windows_Web_Http_HttpGetInputStreamResult, err, req, resp, succeeded );
    if (!impl) return E_OUTOFMEMORY;
    if (val) { impl->val_istream = val; IInputStream_AddRef( val ); }
    *out = &impl->istream_res_iface;
    return S_OK;
}
