/* WinRT Windows.UI.Xaml ResourceDictionary, Style, Setter, Templates & VisualStateManager
 *
 * Copyright (C) 2026 Kombucha contributors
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

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * Helper: Generic IKeyValuePair<IInspectable*, IInspectable*> & IIterator
 * ============================================================================ */
struct xaml_kvp
{
    IKeyValuePair_IInspectable_IInspectable IKeyValuePair_iface;
    LONG ref;
    IInspectable *key;
    IInspectable *val;
};

static inline struct xaml_kvp *kvp_from_iface( IKeyValuePair_IInspectable_IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_kvp, IKeyValuePair_iface ); }

static HRESULT WINAPI kvp_QI( IKeyValuePair_IInspectable_IInspectable *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IKeyValuePair_IInspectable_IInspectable ))
    { *o = i; InterlockedIncrement( &kvp_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI kvp_AddRef( IKeyValuePair_IInspectable_IInspectable *i ) { return InterlockedIncrement( &kvp_from_iface( i )->ref ); }
static ULONG WINAPI kvp_Release( IKeyValuePair_IInspectable_IInspectable *i )
{
    struct xaml_kvp *impl = kvp_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->key) IInspectable_Release( impl->key );
        if (impl->val) IInspectable_Release( impl->val );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI kvp_GetIids( IKeyValuePair_IInspectable_IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI kvp_GetRuntimeClassName( IKeyValuePair_IInspectable_IInspectable *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Foundation.Collections.IKeyValuePair`2<Object, Object>", 62, n ); }
static HRESULT WINAPI kvp_GetTrustLevel( IKeyValuePair_IInspectable_IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI kvp_get_Key( IKeyValuePair_IInspectable_IInspectable *i, IInspectable **v )
{ struct xaml_kvp *impl = kvp_from_iface( i ); *v = impl->key; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI kvp_get_Value( IKeyValuePair_IInspectable_IInspectable *i, IInspectable **v )
{ struct xaml_kvp *impl = kvp_from_iface( i ); *v = impl->val; if (*v) IInspectable_AddRef( *v ); return S_OK; }

static const IKeyValuePair_IInspectable_IInspectableVtbl kvp_vtbl =
{ kvp_QI, kvp_AddRef, kvp_Release, kvp_GetIids, kvp_GetRuntimeClassName, kvp_GetTrustLevel, kvp_get_Key, kvp_get_Value };

static IKeyValuePair_IInspectable_IInspectable *create_kvp( IInspectable *k, IInspectable *v )
{
    struct xaml_kvp *p = calloc( 1, sizeof(*p) );
    if (!p) return NULL;
    p->IKeyValuePair_iface.lpVtbl = &kvp_vtbl;
    p->ref = 1;
    p->key = k; if (k) IInspectable_AddRef( k );
    p->val = v; if (v) IInspectable_AddRef( v );
    return &p->IKeyValuePair_iface;
}

/* ============================================================================
 * Key Comparison Helper (strings compare case-sensitively by value)
 * ============================================================================ */
static BOOL xaml_keys_equal( IInspectable *a, IInspectable *b )
{
    HSTRING sa = NULL, sb = NULL;
    BOOL eq = FALSE;
    if (a == b) return TRUE;
    if (!a || !b) return FALSE;
    if (SUCCEEDED(xaml_unbox_string( a, &sa )) && SUCCEEDED(xaml_unbox_string( b, &sb )))
    {
        const WCHAR *ba = WindowsGetStringRawBuffer( sa, NULL );
        const WCHAR *bb = WindowsGetStringRawBuffer( sb, NULL );
        eq = (ba && bb && !wcscmp( ba, bb ));
    }
    if (sa) WindowsDeleteString( sa );
    if (sb) WindowsDeleteString( sb );
    return eq;
}

/* ============================================================================
 * ResourceDictionary Map Store + Vector of MergedDictionaries (O(1) Hash Map)
 * ============================================================================ */
static UINT32 rd_hash_wstr( const WCHAR *s )
{
    UINT32 h = 2166136261u;
    if (!s) return h;
    while (*s)
    {
        h ^= (UINT32)*s++;
        h *= 16777619u;
    }
    return h;
}

static UINT32 rd_hash_ptr( const void *p )
{
    UINT_PTR v = (UINT_PTR)p;
    UINT32 h = (UINT32)(v ^ (v >> 32));
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    return h;
}

struct rd_entry
{
    struct list entry;
    struct rd_entry *hash_next;
    IInspectable *key;
    IInspectable *val;
    WCHAR *key_str;
    UINT32 key_hash;
};

struct rd_vector
{
    IVector_ResourceDictionary IVector_iface;
    IIterable_ResourceDictionary IIterable_iface;
    LONG ref;
    IResourceDictionary **items;
    UINT32 count;
    UINT32 cap;
};

static inline struct rd_vector *rdv_from_vec( IVector_ResourceDictionary *i )
{ return CONTAINING_RECORD( i, struct rd_vector, IVector_iface ); }

static HRESULT WINAPI rdv_QI( IVector_ResourceDictionary *i, REFIID r, void **o )
{
    struct rd_vector *impl = rdv_from_vec( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IVector_ResourceDictionary ))
    { *o = &impl->IVector_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_ResourceDictionary ))
    { *o = &impl->IIterable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rdv_AddRef( IVector_ResourceDictionary *i ) { return InterlockedIncrement( &rdv_from_vec( i )->ref ); }
static ULONG WINAPI rdv_Release( IVector_ResourceDictionary *i )
{
    struct rd_vector *impl = rdv_from_vec( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++)
            if (impl->items[k]) IResourceDictionary_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI rdv_GetIids( IVector_ResourceDictionary *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rdv_GetRuntimeClassName( IVector_ResourceDictionary *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.ResourceDictionary>", 78, n ); }
static HRESULT WINAPI rdv_GetTrustLevel( IVector_ResourceDictionary *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rdv_GetAt( IVector_ResourceDictionary *i, UINT32 idx, IResourceDictionary **v )
{
    struct rd_vector *impl = rdv_from_vec( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) return E_BOUNDS;
    *v = impl->items[idx];
    if (*v) IResourceDictionary_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI rdv_get_Size( IVector_ResourceDictionary *i, UINT32 *sz )
{ *sz = rdv_from_vec( i )->count; return S_OK; }
static HRESULT WINAPI rdv_GetView( IVector_ResourceDictionary *i, IVectorView_ResourceDictionary **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI rdv_IndexOf( IVector_ResourceDictionary *i, IResourceDictionary *val, UINT32 *idx, boolean *found )
{
    struct rd_vector *impl = rdv_from_vec( i );
    UINT32 k;
    *idx = 0; *found = FALSE;
    for (k = 0; k < impl->count; k++)
    {
        if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; }
    }
    return S_OK;
}
static HRESULT WINAPI rdv_SetAt( IVector_ResourceDictionary *i, UINT32 idx, IResourceDictionary *val )
{
    struct rd_vector *impl = rdv_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) IResourceDictionary_Release( impl->items[idx] );
    impl->items[idx] = val;
    if (val) IResourceDictionary_AddRef( val );
    return S_OK;
}
static HRESULT WINAPI rdv_InsertAt( IVector_ResourceDictionary *i, UINT32 idx, IResourceDictionary *val )
{
    struct rd_vector *impl = rdv_from_vec( i );
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count >= impl->cap)
    {
        UINT32 nc = impl->cap ? impl->cap * 2 : 8;
        IResourceDictionary **ni = realloc( impl->items, nc * sizeof(*ni) );
        if (!ni) return E_OUTOFMEMORY;
        impl->items = ni; impl->cap = nc;
    }
    if (idx < impl->count)
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val;
    if (val) IResourceDictionary_AddRef( val );
    impl->count++;
    return S_OK;
}
static HRESULT WINAPI rdv_RemoveAt( IVector_ResourceDictionary *i, UINT32 idx )
{
    struct rd_vector *impl = rdv_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) IResourceDictionary_Release( impl->items[idx] );
    if (idx + 1 < impl->count)
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    return S_OK;
}
static HRESULT WINAPI rdv_Append( IVector_ResourceDictionary *i, IResourceDictionary *val )
{ return rdv_InsertAt( i, rdv_from_vec( i )->count, val ); }
static HRESULT WINAPI rdv_RemoveAtEnd( IVector_ResourceDictionary *i )
{
    struct rd_vector *impl = rdv_from_vec( i );
    if (!impl->count) return E_BOUNDS;
    return rdv_RemoveAt( i, impl->count - 1 );
}
static HRESULT WINAPI rdv_Clear( IVector_ResourceDictionary *i )
{
    struct rd_vector *impl = rdv_from_vec( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++)
        if (impl->items[k]) IResourceDictionary_Release( impl->items[k] );
    impl->count = 0;
    return S_OK;
}
static HRESULT WINAPI rdv_GetMany( IVector_ResourceDictionary *i, UINT32 start, UINT32 cap, IResourceDictionary **out, UINT32 *actual )
{
    struct rd_vector *impl = rdv_from_vec( i );
    UINT32 k = 0;
    while (start + k < impl->count && k < cap)
    {
        out[k] = impl->items[start + k];
        if (out[k]) IResourceDictionary_AddRef( out[k] );
        k++;
    }
    *actual = k;
    return S_OK;
}
static HRESULT WINAPI rdv_ReplaceAll( IVector_ResourceDictionary *i, UINT32 count, IResourceDictionary **vals )
{
    UINT32 k;
    rdv_Clear( i );
    for (k = 0; k < count; k++) rdv_Append( i, vals[k] );
    return S_OK;
}

static const IVector_ResourceDictionaryVtbl rdv_vtbl =
{
    rdv_QI, rdv_AddRef, rdv_Release, rdv_GetIids, rdv_GetRuntimeClassName, rdv_GetTrustLevel,
    rdv_GetAt, rdv_get_Size, rdv_GetView, rdv_IndexOf, rdv_SetAt, rdv_InsertAt, rdv_RemoveAt,
    rdv_Append, rdv_RemoveAtEnd, rdv_Clear, rdv_GetMany, rdv_ReplaceAll,
};

/* Iterator for rd_vector */
struct rdv_iter
{
    IIterator_ResourceDictionary IIterator_iface;
    LONG ref;
    struct rd_vector *vec;
    UINT32 pos;
};
static inline struct rdv_iter *rdvi_from_iface( IIterator_ResourceDictionary *i ) { return CONTAINING_RECORD( i, struct rdv_iter, IIterator_iface ); }
static HRESULT WINAPI rdvi_QI( IIterator_ResourceDictionary *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IIterator_ResourceDictionary ))
    { *o = i; InterlockedIncrement( &rdvi_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rdvi_AddRef( IIterator_ResourceDictionary *i ) { return InterlockedIncrement( &rdvi_from_iface( i )->ref ); }
static ULONG WINAPI rdvi_Release( IIterator_ResourceDictionary *i )
{
    struct rdv_iter *impl = rdvi_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { IVector_ResourceDictionary_Release( &impl->vec->IVector_iface ); free( impl ); }
    return ref;
}
static HRESULT WINAPI rdvi_GetIids( IIterator_ResourceDictionary *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rdvi_GetRuntimeClassName( IIterator_ResourceDictionary *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI rdvi_GetTrustLevel( IIterator_ResourceDictionary *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rdvi_get_Current( IIterator_ResourceDictionary *i, IResourceDictionary **v )
{
    struct rdv_iter *impl = rdvi_from_iface( i );
    if (impl->pos >= impl->vec->count) return E_BOUNDS;
    *v = impl->vec->items[impl->pos];
    if (*v) IResourceDictionary_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI rdvi_get_HasCurrent( IIterator_ResourceDictionary *i, boolean *v )
{ struct rdv_iter *impl = rdvi_from_iface( i ); *v = (impl->pos < impl->vec->count); return S_OK; }
static HRESULT WINAPI rdvi_MoveNext( IIterator_ResourceDictionary *i, boolean *v )
{
    struct rdv_iter *impl = rdvi_from_iface( i );
    if (impl->pos < impl->vec->count) impl->pos++;
    *v = (impl->pos < impl->vec->count);
    return S_OK;
}
static HRESULT WINAPI rdvi_GetMany( IIterator_ResourceDictionary *i, UINT32 cap, IResourceDictionary **out, UINT32 *actual )
{
    struct rdv_iter *impl = rdvi_from_iface( i );
    UINT32 k = 0;
    while (impl->pos < impl->vec->count && k < cap)
    {
        out[k] = impl->vec->items[impl->pos++];
        if (out[k]) IResourceDictionary_AddRef( out[k] );
        k++;
    }
    *actual = k;
    return S_OK;
}
static const IIterator_ResourceDictionaryVtbl rdvi_vtbl =
{ rdvi_QI, rdvi_AddRef, rdvi_Release, rdvi_GetIids, rdvi_GetRuntimeClassName, rdvi_GetTrustLevel, rdvi_get_Current, rdvi_get_HasCurrent, rdvi_MoveNext, rdvi_GetMany };

DEFINE_IINSPECTABLE_( rdvi_iter, IIterable_ResourceDictionary, struct rd_vector, rdv_from_iter, IIterable_iface, &impl->IVector_iface )
static HRESULT WINAPI rdv_First( IIterable_ResourceDictionary *i, IIterator_ResourceDictionary **out )
{
    struct rd_vector *vec = rdv_from_iter( i );
    struct rdv_iter *it = calloc( 1, sizeof(*it) );
    if (!it) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &rdvi_vtbl;
    it->ref = 1;
    it->vec = vec;
    IVector_ResourceDictionary_AddRef( &vec->IVector_iface );
    *out = &it->IIterator_iface;
    return S_OK;
}
static const IIterable_ResourceDictionaryVtbl rdv_iter_vtbl =
{ rdvi_iter_QueryInterface, rdvi_iter_AddRef, rdvi_iter_Release, rdvi_iter_GetIids, rdvi_iter_GetRuntimeClassName, rdvi_iter_GetTrustLevel, rdv_First };

static struct rd_vector *create_rd_vector( void )
{
    struct rd_vector *v = calloc( 1, sizeof(*v) );
    if (!v) return NULL;
    v->IVector_iface.lpVtbl = &rdv_vtbl;
    v->IIterable_iface.lpVtbl = &rdv_iter_vtbl;
    v->ref = 1;
    return v;
}

/* ============================================================================
 * ResourceDictionary (Composable DependencyObject + IResourceDictionary + IMap)
 * ============================================================================ */
struct xaml_resource_dictionary
{
    struct xaml_object obj;
    IResourceDictionary IResourceDictionary_iface;
    IMap_IInspectable_IInspectable IMap_iface;
    IIterable_IKeyValuePair_IInspectable_IInspectable IIterable_iface;

    IUriRuntimeClass *source;
    struct rd_vector *merged;
    struct xaml_resource_dictionary *theme_dicts; /* standalone inner map for ThemeDictionaries */
    struct list entries;
    struct rd_entry **buckets;
    UINT32 bucket_count;
    UINT32 count;
    BOOL is_theme_container;
};

static void rd_rehash( struct xaml_resource_dictionary *rd, UINT32 new_cap )
{
    struct rd_entry **nb, *e;
    if (!rd || new_cap < 16) new_cap = 16;
    nb = calloc( new_cap, sizeof(*nb) );
    if (!nb) return;
    LIST_FOR_EACH_ENTRY( e, &rd->entries, struct rd_entry, entry )
    {
        UINT32 bi = e->key_hash & (new_cap - 1);
        e->hash_next = nb[bi];
        nb[bi] = e;
    }
    free( rd->buckets );
    rd->buckets = nb;
    rd->bucket_count = new_cap;
}

static HRESULT rd_lookup_local_str( struct xaml_resource_dictionary *rd, const WCHAR *str, UINT32 hash, IInspectable **out )
{
    struct rd_entry *e;
    if (!rd || !str || !rd->count || !rd->buckets || !rd->bucket_count) return E_BOUNDS;
    for (e = rd->buckets[hash & (rd->bucket_count - 1)]; e; e = e->hash_next)
    {
        if (e->key_hash == hash && e->key_str && !wcscmp( e->key_str, str ))
        {
            if (out)
            {
                *out = e->val;
                if (*out) IInspectable_AddRef( *out );
            }
            return S_OK;
        }
    }
    return E_BOUNDS;
}

static HRESULT rd_lookup_local( struct xaml_resource_dictionary *rd, IInspectable *key, IInspectable **out )
{
    HSTRING ks = NULL;
    struct rd_entry *e;
    if (!rd || !key || !rd->count) return E_BOUNDS;
    if (SUCCEEDED(xaml_unbox_string( key, &ks )) && ks)
    {
        const WCHAR *s = WindowsGetStringRawBuffer( ks, NULL );
        HRESULT hr = s ? rd_lookup_local_str( rd, s, rd_hash_wstr( s ), out ) : E_BOUNDS;
        WindowsDeleteString( ks );
        return hr;
    }
    if (rd->buckets && rd->bucket_count)
    {
        UINT32 h = rd_hash_ptr( key );
        for (e = rd->buckets[h & (rd->bucket_count - 1)]; e; e = e->hash_next)
        {
            if (e->key == key || (!e->key_str && xaml_keys_equal( e->key, key )))
            {
                if (out)
                {
                    *out = e->val;
                    if (*out) IInspectable_AddRef( *out );
                }
                return S_OK;
            }
        }
    }
    return E_BOUNDS;
}

static HRESULT lookup_system_theme_fallback( const WCHAR *key, BOOL dark, IInspectable **out );

static const WCHAR *resolve_default_theme_name( void )
{
    struct xaml_application *app = xaml_get_current_application();
    ApplicationTheme th = app ? app->requested_theme : xaml_get_system_application_theme();
    return (th == ApplicationTheme_Dark) ? L"Dark" : L"Light";
}

static HRESULT rd_lookup_full_str( struct xaml_resource_dictionary *rd, const WCHAR *str, UINT32 hash,
                                   const WCHAR *theme_name, UINT32 theme_hash, UINT32 default_hash,
                                   BOOL skip_theme_dicts, IInspectable **out, int depth )
{
    UINT32 i;
    if (!rd || !str || depth > 16) return E_BOUNDS;

    /* 1. Local entries (O(1) hash lookup) */
    if (SUCCEEDED(rd_lookup_local_str( rd, str, hash, out )))
        return S_OK;

    /* 2. ThemeDictionaries ("Light"/"Dark" based on effective theme, then "Default") */
    if (!skip_theme_dicts && rd->theme_dicts && rd->theme_dicts->count > 0)
    {
        const WCHAR *try_themes[2] = { theme_name, L"Default" };
        UINT32 try_hashes[2] = { theme_hash, default_hash };
        int t;
        for (t = 0; t < 2; t++)
        {
            IInspectable *td_obj = NULL;
            if (SUCCEEDED(rd_lookup_local_str( rd->theme_dicts, try_themes[t], try_hashes[t], &td_obj )) && td_obj)
            {
                struct xaml_object *o = xaml_object_from_inspectable( td_obj );
                if (o && o->class_id == XAML_CLASS_RESOURCE_DICTIONARY)
                {
                    struct xaml_resource_dictionary *td = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
                    if (SUCCEEDED(rd_lookup_full_str( td, str, hash, theme_name, theme_hash, default_hash, FALSE, out, depth + 1 )))
                    {
                        IInspectable_Release( td_obj );
                        return S_OK;
                    }
                }
                IInspectable_Release( td_obj );
            }
        }
    }

    /* 3. MergedDictionaries in REVERSE order (last merged overrides earlier) */
    if (rd->merged)
    {
        for (i = rd->merged->count; i > 0; i--)
        {
            struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)rd->merged->items[i - 1] );
            if (o && o->class_id == XAML_CLASS_RESOURCE_DICTIONARY)
            {
                struct xaml_resource_dictionary *md = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
                if (SUCCEEDED(rd_lookup_full_str( md, str, hash, theme_name, theme_hash, default_hash, FALSE, out, depth + 1 )))
                    return S_OK;
            }
        }
    }

    /* 4. Built-in UWP System Theme Resources on Application.Current.Resources */
    if (depth == 0)
    {
        struct xaml_application *app = xaml_get_current_application();
        if (app && app->resources == &rd->IResourceDictionary_iface)
        {
            HRESULT fhr = xaml_lookup_default_style_resource( str, out );
            if (FAILED(fhr))
                fhr = lookup_system_theme_fallback( str, !wcscmp( theme_name, L"Dark" ), out );
            if (SUCCEEDED(fhr)) return S_OK;
        }
    }

    return E_BOUNDS;
}

static HRESULT rd_lookup_full( struct xaml_resource_dictionary *rd, IInspectable *key, IInspectable **out, int depth )
{
    UINT32 i;
    if (!rd || !key || depth > 16) return E_BOUNDS;

    if (depth == 0)
    {
        HSTRING ks = NULL;
        if (SUCCEEDED(xaml_unbox_string( key, &ks )) && ks)
        {
            const WCHAR *s = WindowsGetStringRawBuffer( ks, NULL );
            const WCHAR *theme_name = resolve_default_theme_name();
            HRESULT hr = s ? rd_lookup_full_str( rd, s, rd_hash_wstr( s ), theme_name,
                                                 rd_hash_wstr( theme_name ), rd_hash_wstr( L"Default" ), FALSE, out, 0 ) : E_BOUNDS;
            WindowsDeleteString( ks );
            return hr;
        }
    }

    /* Non-string key fallback */
    if (SUCCEEDED(rd_lookup_local( rd, key, out )))
        return S_OK;

    if (rd->theme_dicts && rd->theme_dicts->count > 0)
    {
        const WCHAR *theme_name = resolve_default_theme_name();
        const WCHAR *try_themes[2] = { theme_name, L"Default" };
        int t;
        for (t = 0; t < 2; t++)
        {
            IInspectable *td_obj = NULL;
            if (SUCCEEDED(rd_lookup_local_str( rd->theme_dicts, try_themes[t], rd_hash_wstr( try_themes[t] ), &td_obj )) && td_obj)
            {
                struct xaml_object *o = xaml_object_from_inspectable( td_obj );
                if (o && o->class_id == XAML_CLASS_RESOURCE_DICTIONARY)
                {
                    struct xaml_resource_dictionary *td = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
                    if (SUCCEEDED(rd_lookup_full( td, key, out, depth + 1 )))
                    {
                        IInspectable_Release( td_obj );
                        return S_OK;
                    }
                }
                IInspectable_Release( td_obj );
            }
        }
    }

    if (rd->merged)
    {
        for (i = rd->merged->count; i > 0; i--)
        {
            struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)rd->merged->items[i - 1] );
            if (o && o->class_id == XAML_CLASS_RESOURCE_DICTIONARY)
            {
                struct xaml_resource_dictionary *md = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
                if (SUCCEEDED(rd_lookup_full( md, key, out, depth + 1 )))
                    return S_OK;
            }
        }
    }

    return E_BOUNDS;
}

static HRESULT rd_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_resource_dictionary *impl = CONTAINING_RECORD( obj, struct xaml_resource_dictionary, obj );
    if (IsEqualGUID( riid, &IID_IResourceDictionary )) { *out = &impl->IResourceDictionary_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IMap_IInspectable_IInspectable )) { *out = &impl->IMap_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IIterable_IKeyValuePair_IInspectable_IInspectable )) { *out = &impl->IIterable_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void rd_destroy( struct xaml_object *obj )
{
    struct xaml_resource_dictionary *impl = CONTAINING_RECORD( obj, struct xaml_resource_dictionary, obj );
    struct rd_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct rd_entry, entry )
    {
        list_remove( &e->entry );
        if (e->key) IInspectable_Release( e->key );
        if (e->val) IInspectable_Release( e->val );
        free( e->key_str );
        free( e );
    }
    free( impl->buckets );
    impl->buckets = NULL;
    impl->bucket_count = 0;
    if (impl->source) IUriRuntimeClass_Release( impl->source );
    if (impl->merged) IVector_ResourceDictionary_Release( &impl->merged->IVector_iface );
    if (impl->theme_dicts) IResourceDictionary_Release( &impl->theme_dicts->IResourceDictionary_iface );
}

static HRESULT rd_set_prop( struct xaml_object *obj, const WCHAR *name, IInspectable *val )
{
    struct xaml_resource_dictionary *impl = CONTAINING_RECORD( obj, struct xaml_resource_dictionary, obj );
    if (!wcscmp( name, L"Source" ) && val)
    {
        IUriRuntimeClass *uri = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUriRuntimeClass, (void **)&uri )))
        {
            HRESULT hr = IResourceDictionary_put_Source( &impl->IResourceDictionary_iface, uri );
            IUriRuntimeClass_Release( uri );
            return hr;
        }
        else
        {
            HSTRING s = NULL;
            if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
            {
                const WCHAR *raw = WindowsGetStringRawBuffer( s, NULL );
                HSTRING uri_cls = NULL, full_s = NULL;
                IUriRuntimeClassFactory *uf = NULL;
                if (raw && !wcsstr( raw, L"://" ))
                {
                    WCHAR buf[640];
                    if (raw[0] == '/' || raw[0] == '\\')
                    {
                        while (*raw == '/' || *raw == '\\') raw++;
                        swprintf( buf, ARRAY_SIZE( buf ), L"ms-appx:///%ls", raw );
                    }
                    else
                    {
                        const WCHAR *base_dir = xaml_xbf_get_current_base_dir();
                        if (base_dir && *base_dir)
                            swprintf( buf, ARRAY_SIZE( buf ), L"%ls%ls", base_dir, raw );
                        else
                            swprintf( buf, ARRAY_SIZE( buf ), L"ms-appx:///%ls", raw );
                    }
                    WindowsCreateString( buf, wcslen( buf ), &full_s );
                }
                WindowsCreateString( L"Windows.Foundation.Uri", 22, &uri_cls );
                if (uri_cls && SUCCEEDED(RoGetActivationFactory( uri_cls, &IID_IUriRuntimeClassFactory, (void **)&uf )) && uf)
                {
                    if (SUCCEEDED(IUriRuntimeClassFactory_CreateUri( uf, full_s ? full_s : s, &uri )) && uri)
                    {
                        IResourceDictionary_put_Source( &impl->IResourceDictionary_iface, uri );
                        IUriRuntimeClass_Release( uri );
                    }
                    IUriRuntimeClassFactory_Release( uf );
                }
                if (uri_cls) WindowsDeleteString( uri_cls );
                if (full_s) WindowsDeleteString( full_s );
                WindowsDeleteString( s );
                return S_OK;
            }
        }
    }
    return E_NOTIMPL;
}

static HRESULT rd_get_prop( struct xaml_object *obj, const WCHAR *name, IInspectable **val )
{
    struct xaml_resource_dictionary *impl = CONTAINING_RECORD( obj, struct xaml_resource_dictionary, obj );
    if (!wcscmp( name, L"MergedDictionaries" ) && impl->merged)
    {
        *val = (IInspectable *)&impl->merged->IVector_iface;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"ThemeDictionaries" ) && impl->theme_dicts)
    {
        *val = (IInspectable *)&impl->theme_dicts->IMap_iface;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks rd_hooks =
{
    &xaml_dependency_object_hooks,
    rd_qi, rd_destroy,
    NULL, NULL, NULL, NULL, NULL, NULL,
    rd_set_prop, rd_get_prop, NULL, NULL,
};

DEFINE_XAML_IINSPECTABLE( rd, IResourceDictionary, struct xaml_resource_dictionary, &impl->obj )

static HRESULT WINAPI rd_get_Source( IResourceDictionary *iface, IUriRuntimeClass **val )
{
    struct xaml_resource_dictionary *impl = impl_from_IResourceDictionary( iface );
    if (!val) return E_POINTER;
    *val = impl->source;
    if (*val) IUriRuntimeClass_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI rd_put_Source( IResourceDictionary *iface, IUriRuntimeClass *val )
{
    struct xaml_resource_dictionary *impl = impl_from_IResourceDictionary( iface );
    if (impl->source) IUriRuntimeClass_Release( impl->source );
    impl->source = val;
    if (val)
    {
        IUriRuntimeClass_AddRef( val );
        TRACE( "ResourceDictionary %p loading Source URI\n", impl );
        xaml_load_component( impl->obj.outer, val, ComponentResourceLocation_Application );
    }
    return S_OK;
}

static HRESULT WINAPI rd_get_MergedDictionaries( IResourceDictionary *iface, IVector_ResourceDictionary **val )
{
    struct xaml_resource_dictionary *impl = impl_from_IResourceDictionary( iface );
    if (!val) return E_POINTER;
    *val = impl->merged ? &impl->merged->IVector_iface : NULL;
    if (*val) IVector_ResourceDictionary_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI rd_get_ThemeDictionaries( IResourceDictionary *iface, IMap_IInspectable_IInspectable **val )
{
    struct xaml_resource_dictionary *impl = impl_from_IResourceDictionary( iface );
    if (!val) return E_POINTER;
    *val = impl->theme_dicts ? &impl->theme_dicts->IMap_iface : NULL;
    if (*val) IMap_IInspectable_IInspectable_AddRef( *val );
    return S_OK;
}

static const IResourceDictionaryVtbl rd_vtbl =
{
    rd_QueryInterface, rd_AddRef, rd_Release, rd_GetIids, rd_GetRuntimeClassName, rd_GetTrustLevel,
    rd_get_Source, rd_put_Source, rd_get_MergedDictionaries, rd_get_ThemeDictionaries,
};

/* IMap<IInspectable*, IInspectable*> on ResourceDictionary */
DEFINE_IINSPECTABLE_( rd_map, IMap_IInspectable_IInspectable, struct xaml_resource_dictionary, rd_from_map, IMap_iface, impl->obj.outer )

static HRESULT WINAPI rd_map_Lookup( IMap_IInspectable_IInspectable *iface, IInspectable *key, IInspectable **out )
{
    struct xaml_resource_dictionary *impl = rd_from_map( iface );
    if (!out) return E_POINTER;
    *out = NULL;
    return rd_lookup_full( impl, key, out, 0 );
}

static HRESULT WINAPI rd_map_get_Size( IMap_IInspectable_IInspectable *iface, UINT32 *size )
{
    if (!size) return E_POINTER;
    *size = rd_from_map( iface )->count;
    return S_OK;
}

static HRESULT WINAPI rd_map_HasKey( IMap_IInspectable_IInspectable *iface, IInspectable *key, boolean *found )
{
    struct xaml_resource_dictionary *impl = rd_from_map( iface );
    if (!found) return E_POINTER;
    *found = SUCCEEDED(rd_lookup_full( impl, key, NULL, 0 ));
    return S_OK;
}

static HRESULT WINAPI rd_map_GetView( IMap_IInspectable_IInspectable *iface, IMapView_IInspectable_IInspectable **view )
{
    if (!view) return E_POINTER;
    *view = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI rd_map_Insert( IMap_IInspectable_IInspectable *iface, IInspectable *key, IInspectable *val, boolean *replaced )
{
    struct xaml_resource_dictionary *impl = rd_from_map( iface );
    struct rd_entry *e;
    HSTRING ks = NULL;
    const WCHAR *kstr = NULL;
    UINT32 hash;
    if (replaced) *replaced = FALSE;
    if (!key) return E_INVALIDARG;

    if (SUCCEEDED(xaml_unbox_string( key, &ks )) && ks)
    {
        kstr = WindowsGetStringRawBuffer( ks, NULL );
        hash = rd_hash_wstr( kstr );
    }
    else
    {
        hash = rd_hash_ptr( key );
    }

    if (impl->buckets && impl->bucket_count)
    {
        for (e = impl->buckets[hash & (impl->bucket_count - 1)]; e; e = e->hash_next)
        {
            BOOL match = kstr ? (e->key_hash == hash && e->key_str && !wcscmp( e->key_str, kstr ))
                              : (e->key == key || (!e->key_str && xaml_keys_equal( e->key, key )));
            if (match)
            {
                if (e->val) IInspectable_Release( e->val );
                e->val = val;
                if (val) IInspectable_AddRef( val );
                if (replaced) *replaced = TRUE;
                if (ks) WindowsDeleteString( ks );
                return S_OK;
            }
        }
    }

    e = calloc( 1, sizeof(*e) );
    if (!e) { if (ks) WindowsDeleteString( ks ); return E_OUTOFMEMORY; }
    e->key = key; IInspectable_AddRef( key );
    e->val = val; if (val) IInspectable_AddRef( val );
    e->key_str = kstr ? wcsdup( kstr ) : NULL;
    e->key_hash = hash;
    if (ks) WindowsDeleteString( ks );

    list_add_tail( &impl->entries, &e->entry );
    impl->count++;
    if (!impl->bucket_count || impl->count * 4 >= impl->bucket_count * 3)
        rd_rehash( impl, impl->bucket_count ? impl->bucket_count * 2 : 16 );
    else
    {
        UINT32 bi = hash & (impl->bucket_count - 1);
        e->hash_next = impl->buckets[bi];
        impl->buckets[bi] = e;
    }
    return S_OK;
}

static HRESULT WINAPI rd_map_Remove( IMap_IInspectable_IInspectable *iface, IInspectable *key )
{
    struct xaml_resource_dictionary *impl = rd_from_map( iface );
    struct rd_entry **pp, *e;
    HSTRING ks = NULL;
    const WCHAR *kstr = NULL;
    UINT32 hash;
    if (!key || !impl->buckets || !impl->bucket_count) return E_BOUNDS;

    if (SUCCEEDED(xaml_unbox_string( key, &ks )) && ks)
    {
        kstr = WindowsGetStringRawBuffer( ks, NULL );
        hash = rd_hash_wstr( kstr );
    }
    else
    {
        hash = rd_hash_ptr( key );
    }

    pp = &impl->buckets[hash & (impl->bucket_count - 1)];
    while (*pp)
    {
        BOOL match;
        e = *pp;
        match = kstr ? (e->key_hash == hash && e->key_str && !wcscmp( e->key_str, kstr ))
                     : (e->key == key || (!e->key_str && xaml_keys_equal( e->key, key )));
        if (match)
        {
            *pp = e->hash_next;
            list_remove( &e->entry );
            if (e->key) IInspectable_Release( e->key );
            if (e->val) IInspectable_Release( e->val );
            free( e->key_str );
            free( e );
            impl->count--;
            if (ks) WindowsDeleteString( ks );
            return S_OK;
        }
        pp = &e->hash_next;
    }
    if (ks) WindowsDeleteString( ks );
    return E_BOUNDS;
}

static HRESULT WINAPI rd_map_Clear( IMap_IInspectable_IInspectable *iface )
{
    struct xaml_resource_dictionary *impl = rd_from_map( iface );
    struct rd_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &impl->entries, struct rd_entry, entry )
    {
        list_remove( &e->entry );
        if (e->key) IInspectable_Release( e->key );
        if (e->val) IInspectable_Release( e->val );
        free( e->key_str );
        free( e );
    }
    if (impl->buckets && impl->bucket_count)
        memset( impl->buckets, 0, impl->bucket_count * sizeof(*impl->buckets) );
    impl->count = 0;
    return S_OK;
}

static const IMap_IInspectable_IInspectableVtbl rd_map_vtbl =
{
    rd_map_QueryInterface, rd_map_AddRef, rd_map_Release, rd_map_GetIids, rd_map_GetRuntimeClassName, rd_map_GetTrustLevel,
    rd_map_Lookup, rd_map_get_Size, rd_map_HasKey, rd_map_GetView, rd_map_Insert, rd_map_Remove, rd_map_Clear,
};

/* IIterator & IIterable for ResourceDictionary */
struct rd_map_iter
{
    IIterator_IKeyValuePair_IInspectable_IInspectable IIterator_iface;
    LONG ref;
    IKeyValuePair_IInspectable_IInspectable **items;
    UINT32 count;
    UINT32 pos;
};
static inline struct rd_map_iter *rdmi_from_iface( IIterator_IKeyValuePair_IInspectable_IInspectable *i )
{ return CONTAINING_RECORD( i, struct rd_map_iter, IIterator_iface ); }
static HRESULT WINAPI rdmi_QI( IIterator_IKeyValuePair_IInspectable_IInspectable *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IIterator_IKeyValuePair_IInspectable_IInspectable ))
    { *o = i; InterlockedIncrement( &rdmi_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rdmi_AddRef( IIterator_IKeyValuePair_IInspectable_IInspectable *i ) { return InterlockedIncrement( &rdmi_from_iface( i )->ref ); }
static ULONG WINAPI rdmi_Release( IIterator_IKeyValuePair_IInspectable_IInspectable *i )
{
    struct rd_map_iter *impl = rdmi_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) IKeyValuePair_IInspectable_IInspectable_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI rdmi_GetIids( IIterator_IKeyValuePair_IInspectable_IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rdmi_GetRuntimeClassName( IIterator_IKeyValuePair_IInspectable_IInspectable *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI rdmi_GetTrustLevel( IIterator_IKeyValuePair_IInspectable_IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rdmi_get_Current( IIterator_IKeyValuePair_IInspectable_IInspectable *i, IKeyValuePair_IInspectable_IInspectable **v )
{
    struct rd_map_iter *impl = rdmi_from_iface( i );
    if (impl->pos >= impl->count) return E_BOUNDS;
    *v = impl->items[impl->pos];
    IKeyValuePair_IInspectable_IInspectable_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI rdmi_get_HasCurrent( IIterator_IKeyValuePair_IInspectable_IInspectable *i, boolean *v )
{ struct rd_map_iter *impl = rdmi_from_iface( i ); *v = (impl->pos < impl->count); return S_OK; }
static HRESULT WINAPI rdmi_MoveNext( IIterator_IKeyValuePair_IInspectable_IInspectable *i, boolean *v )
{
    struct rd_map_iter *impl = rdmi_from_iface( i );
    if (impl->pos < impl->count) impl->pos++;
    *v = (impl->pos < impl->count);
    return S_OK;
}
static HRESULT WINAPI rdmi_GetMany( IIterator_IKeyValuePair_IInspectable_IInspectable *i, UINT32 cap, IKeyValuePair_IInspectable_IInspectable **out, UINT32 *actual )
{
    struct rd_map_iter *impl = rdmi_from_iface( i );
    UINT32 k = 0;
    while (impl->pos < impl->count && k < cap)
    {
        out[k] = impl->items[impl->pos++];
        IKeyValuePair_IInspectable_IInspectable_AddRef( out[k] );
        k++;
    }
    *actual = k;
    return S_OK;
}
static const IIterator_IKeyValuePair_IInspectable_IInspectableVtbl rdmi_vtbl =
{ rdmi_QI, rdmi_AddRef, rdmi_Release, rdmi_GetIids, rdmi_GetRuntimeClassName, rdmi_GetTrustLevel, rdmi_get_Current, rdmi_get_HasCurrent, rdmi_MoveNext, rdmi_GetMany };

DEFINE_IINSPECTABLE_( rd_iter, IIterable_IKeyValuePair_IInspectable_IInspectable, struct xaml_resource_dictionary, rd_from_iter, IIterable_iface, impl->obj.outer )
static HRESULT WINAPI rd_iter_First( IIterable_IKeyValuePair_IInspectable_IInspectable *i, IIterator_IKeyValuePair_IInspectable_IInspectable **out )
{
    struct xaml_resource_dictionary *impl = rd_from_iter( i );
    struct rd_map_iter *it = calloc( 1, sizeof(*it) );
    struct rd_entry *e;
    UINT32 idx = 0;
    if (!it) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &rdmi_vtbl;
    it->ref = 1;
    if (impl->count)
    {
        it->items = calloc( impl->count, sizeof(*it->items) );
        if (!it->items) { free( it ); return E_OUTOFMEMORY; }
        LIST_FOR_EACH_ENTRY( e, &impl->entries, struct rd_entry, entry )
        {
            it->items[idx++] = create_kvp( e->key, e->val );
        }
        it->count = idx;
    }
    *out = &it->IIterator_iface;
    return S_OK;
}
static const IIterable_IKeyValuePair_IInspectable_IInspectableVtbl rd_iter_vtbl =
{ rd_iter_QueryInterface, rd_iter_AddRef, rd_iter_Release, rd_iter_GetIids, rd_iter_GetRuntimeClassName, rd_iter_GetTrustLevel, rd_iter_First };

static struct xaml_resource_dictionary *rd_alloc( IInspectable *outer, BOOL is_theme_container )
{
    struct xaml_resource_dictionary *rd = calloc( 1, sizeof(*rd) );
    if (!rd) return NULL;
    xaml_object_init( &rd->obj, XAML_CLASS_RESOURCE_DICTIONARY, RuntimeClass_Windows_UI_Xaml_ResourceDictionary, &rd_hooks, outer );
    rd->IResourceDictionary_iface.lpVtbl = &rd_vtbl;
    rd->IMap_iface.lpVtbl = &rd_map_vtbl;
    rd->IIterable_iface.lpVtbl = &rd_iter_vtbl;
    list_init( &rd->entries );
    rd->is_theme_container = is_theme_container;
    if (!is_theme_container)
    {
        rd->merged = create_rd_vector();
        rd->theme_dicts = rd_alloc( NULL, TRUE );
    }
    return rd;
}

HRESULT xaml_resource_dictionary_create( IInspectable *outer, IInspectable **inner, IResourceDictionary **out )
{
    struct xaml_resource_dictionary *rd;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    rd = rd_alloc( outer, FALSE );
    if (!rd) return E_OUTOFMEMORY;
    if (inner)
    {
        *inner = &rd->obj.inner_inspectable;
        *out = &rd->IResourceDictionary_iface;
        IInspectable_AddRef( rd->obj.outer );
    }
    else
    {
        *out = &rd->IResourceDictionary_iface;
    }
    return S_OK;
}

HRESULT xaml_resource_dictionary_lookup_recursive( IResourceDictionary *dict, IInspectable *key, IInspectable **out )
{
    struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)dict );
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY) return E_INVALIDARG;
    return rd_lookup_full( CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj ), key, out, 0 );
}

BOOL xaml_resource_dictionary_is_theme_container( IResourceDictionary *dict )
{
    struct xaml_object *o;
    if (!dict) return FALSE;
    o = xaml_object_from_inspectable( (IInspectable *)dict );
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY) return FALSE;
    return CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj )->is_theme_container;
}

HRESULT xaml_resource_dictionary_lookup_by_name_themed( IResourceDictionary *dict, const WCHAR *key_name,
                                                        const WCHAR *theme_name, BOOL skip_theme_dicts,
                                                        IInspectable **out )
{
    struct xaml_object *o;
    if (!dict || !key_name) return E_INVALIDARG;
    o = xaml_object_from_inspectable( (IInspectable *)dict );
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY) return E_INVALIDARG;
    if (!theme_name || !*theme_name) theme_name = resolve_default_theme_name();
    return rd_lookup_full_str( CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj ),
                               key_name, rd_hash_wstr( key_name ),
                               theme_name, rd_hash_wstr( theme_name ), rd_hash_wstr( L"Default" ),
                               skip_theme_dicts, out, 0 );
}

HRESULT xaml_resource_dictionary_lookup_by_name( IResourceDictionary *dict, const WCHAR *key_name, IInspectable **out )
{
    return xaml_resource_dictionary_lookup_by_name_themed( dict, key_name, NULL, FALSE, out );
}

HRESULT xaml_resource_dictionary_insert_by_name( IResourceDictionary *dict, const WCHAR *key_name, IInspectable *value )
{
    struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)dict );
    IInspectable *k = NULL;
    boolean rep = FALSE;
    HRESULT hr;
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY || !key_name) return E_INVALIDARG;
    hr = xaml_box_string( key_name, &k );
    if (FAILED(hr)) return hr;
    hr = rd_map_Insert( &CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj )->IMap_iface, k, value, &rep );
    IInspectable_Release( k );
    return hr;
}

HRESULT xaml_resource_dictionary_get_merged_count( IResourceDictionary *dict, UINT32 *count )
{
    struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)dict );
    struct xaml_resource_dictionary *rd;
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY || !count) return E_INVALIDARG;
    rd = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
    *count = rd->merged ? rd->merged->count : 0;
    return S_OK;
}

HRESULT xaml_resource_dictionary_add_merged( IResourceDictionary *dict, IResourceDictionary *merged )
{
    struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)dict );
    struct xaml_resource_dictionary *rd;
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY || !merged) return E_INVALIDARG;
    rd = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
    return rd->merged ? rdv_Append( &rd->merged->IVector_iface, merged ) : E_FAIL;
}

HRESULT xaml_resource_dictionary_set_theme_dict( IResourceDictionary *dict, const WCHAR *theme_key, IResourceDictionary *theme_dict )
{
    struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)dict );
    struct xaml_resource_dictionary *rd;
    if (!o || o->class_id != XAML_CLASS_RESOURCE_DICTIONARY || !theme_key || !theme_dict) return E_INVALIDARG;
    rd = CONTAINING_RECORD( o, struct xaml_resource_dictionary, obj );
    if (!rd->theme_dicts) return E_FAIL;
    return xaml_resource_dictionary_insert_by_name( &rd->theme_dicts->IResourceDictionary_iface, theme_key, (IInspectable *)theme_dict );
}

static HRESULT lookup_system_theme_fallback( const WCHAR *key, BOOL dark, IInspectable **out )
{
    Color c;
    BOOL is_brush = FALSE, is_color = FALSE;
    DOUBLE dval = 0.0;
    BOOL is_double = FALSE;

    if (!key || !*key) return E_BOUNDS;

    if (!wcscmp( key, L"ApplicationPageBackgroundThemeBrush" ) ||
        !wcscmp( key, L"SolidBackgroundFillColorBaseBrush" ) ||
        !wcscmp( key, L"SystemControlPageBackgroundAltHighBrush" ) ||
        !wcscmp( key, L"SystemControlBackgroundAltHighBrush" ))
    { c = dark ? (Color){ 255, 32, 32, 32 } : (Color){ 255, 243, 243, 243 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"AutoSuggestBoxSuggestionsListBackground" ) ||
             !wcscmp( key, L"FlyoutPresenterBackground" ) ||
             !wcscmp( key, L"MenuFlyoutPresenterBackground" ) ||
             !wcscmp( key, L"AcrylicBackgroundFillColorDefaultBrush" ) ||
             !wcscmp( key, L"AcrylicInAppFillColorDefaultBrush" ))
    { c = dark ? (Color){ 255, 44, 44, 44 } : (Color){ 255, 249, 249, 249 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"LayerFillColorDefaultBrush" ) ||
             !wcscmp( key, L"NavigationViewContentBackground" ) ||
             !wcscmp( key, L"CardBackgroundFillColorDefaultBrush" ))
    { c = dark ? (Color){ 255, 44, 44, 44 } : (Color){ 255, 251, 251, 251 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"LayerFillColorAltBrush" ) ||
             !wcscmp( key, L"NavigationViewDefaultPaneBackground" ) ||
             !wcscmp( key, L"NavigationViewTopPaneBackground" ) ||
             !wcscmp( key, L"SystemControlPageBackgroundChromeLowBrush" ) ||
             !wcscmp( key, L"SystemControlBackgroundChromeMediumLowBrush" ))
    { c = dark ? (Color){ 255, 39, 39, 39 } : (Color){ 255, 243, 243, 243 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"TextFillColorPrimaryBrush" ) ||
             !wcscmp( key, L"DefaultTextForegroundThemeBrush" ) ||
             !wcscmp( key, L"TextControlForeground" ) ||
             !wcscmp( key, L"SystemControlForegroundBaseHighBrush" ) ||
             !wcscmp( key, L"SystemControlPageTextBaseHighBrush" ))
    { c = dark ? (Color){ 255, 255, 255, 255 } : (Color){ 255, 26, 26, 26 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"TextFillColorSecondaryBrush" ) ||
             !wcscmp( key, L"SystemControlForegroundBaseMediumBrush" ))
    { c = dark ? (Color){ 200, 255, 255, 255 } : (Color){ 160, 0, 0, 0 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"TextFillColorTertiaryBrush" ))
    { c = dark ? (Color){ 140, 255, 255, 255 } : (Color){ 114, 0, 0, 0 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"ControlFillColorDefaultBrush" ) ||
             !wcscmp( key, L"TextControlBackground" ))
    { c = dark ? (Color){ 255, 52, 52, 52 } : (Color){ 255, 255, 255, 255 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"ControlFillColorSecondaryBrush" ) ||
             !wcscmp( key, L"SubtleFillColorSecondaryBrush" ))
    { c = dark ? (Color){ 255, 62, 62, 62 } : (Color){ 255, 236, 236, 236 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"ControlStrokeColorDefaultBrush" ) ||
             !wcscmp( key, L"CardStrokeColorDefaultBrush" ) ||
             !wcscmp( key, L"DividerStrokeColorDefaultBrush" ) ||
             !wcscmp( key, L"SurfaceStrokeColorFlyoutBrush" ) ||
             !wcscmp( key, L"AutoSuggestBoxSuggestionsListBorderBrush" ) ||
             !wcscmp( key, L"TextControlBorderBrush" ))
    { c = dark ? (Color){ 255, 68, 68, 68 } : (Color){ 255, 224, 224, 224 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"AccentFillColorDefaultBrush" ) ||
             !wcscmp( key, L"SystemControlHighlightAccentBrush" ) ||
             !wcscmp( key, L"AccentTextFillColorPrimaryBrush" ))
    { c = (Color){ 255, 0, 103, 192 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"TextOnAccentFillColorPrimaryBrush" ))
    { c = (Color){ 255, 255, 255, 255 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"SubtleFillColorTransparentBrush" ) ||
             !wcscmp( key, L"SystemControlTransparentBrush" ))
    { c = (Color){ 0, 0, 0, 0 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"SystemControlBackgroundBaseLowBrush" ) ||
             !wcscmp( key, L"SystemControlForegroundBaseLowBrush" ) ||
             !wcscmp( key, L"SystemControlBackgroundListLowBrush" ))
    { c = dark ? (Color){ 51, 255, 255, 255 } : (Color){ 51, 0, 0, 0 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"SystemControlBackgroundBaseMediumLowBrush" ) ||
             !wcscmp( key, L"SystemControlBackgroundListMediumBrush" ))
    { c = dark ? (Color){ 102, 255, 255, 255 } : (Color){ 102, 0, 0, 0 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"SystemControlBackgroundBaseMediumBrush" ))
    { c = dark ? (Color){ 153, 255, 255, 255 } : (Color){ 153, 0, 0, 0 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColor" ))
    { c = (Color){ 255, 0, 120, 212 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColorDark1" ))
    { c = (Color){ 255, 0, 103, 192 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColorDark2" ))
    { c = (Color){ 255, 0, 62, 146 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColorDark3" ))
    { c = (Color){ 255, 0, 26, 104 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColorLight1" ))
    { c = (Color){ 255, 76, 194, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColorLight2" ))
    { c = (Color){ 255, 153, 235, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAccentColorLight3" ))
    { c = (Color){ 255, 194, 244, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemBaseHighColor" ))
    { c = dark ? (Color){ 255, 255, 255, 255 } : (Color){ 255, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemBaseMediumHighColor" ))
    { c = dark ? (Color){ 204, 255, 255, 255 } : (Color){ 204, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemBaseMediumColor" ))
    { c = dark ? (Color){ 153, 255, 255, 255 } : (Color){ 153, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemBaseMediumLowColor" ))
    { c = dark ? (Color){ 102, 255, 255, 255 } : (Color){ 102, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemBaseLowColor" ))
    { c = dark ? (Color){ 51, 255, 255, 255 } : (Color){ 51, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAltHighColor" ))
    { c = dark ? (Color){ 255, 0, 0, 0 } : (Color){ 255, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAltMediumHighColor" ))
    { c = dark ? (Color){ 204, 0, 0, 0 } : (Color){ 204, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAltMediumColor" ))
    { c = dark ? (Color){ 153, 0, 0, 0 } : (Color){ 153, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAltMediumLowColor" ))
    { c = dark ? (Color){ 102, 0, 0, 0 } : (Color){ 102, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemAltLowColor" ))
    { c = dark ? (Color){ 51, 0, 0, 0 } : (Color){ 51, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemChromeLowColor" ))
    { c = dark ? (Color){ 255, 23, 23, 23 } : (Color){ 255, 242, 242, 242 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemChromeMediumLowColor" ))
    { c = dark ? (Color){ 255, 43, 43, 43 } : (Color){ 255, 242, 242, 242 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemChromeMediumColor" ))
    { c = dark ? (Color){ 255, 31, 31, 31 } : (Color){ 255, 230, 230, 230 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemChromeHighColor" ))
    { c = dark ? (Color){ 255, 118, 118, 118 } : (Color){ 255, 204, 204, 204 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemListLowColor" ))
    { c = dark ? (Color){ 25, 255, 255, 255 } : (Color){ 25, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemListMediumColor" ))
    { c = dark ? (Color){ 51, 255, 255, 255 } : (Color){ 51, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemColorWindowColor" ))
    { c = dark ? (Color){ 255, 32, 32, 32 } : (Color){ 255, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemColorWindowTextColor" ))
    { c = dark ? (Color){ 255, 255, 255, 255 } : (Color){ 255, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemColorHighlightColor" ))
    { c = (Color){ 255, 0, 103, 192 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemColorHighlightTextColor" ))
    { c = (Color){ 255, 255, 255, 255 }; is_color = TRUE; }
    else if (!wcscmp( key, L"SystemColorGrayTextColor" ))
    { c = dark ? (Color){ 153, 255, 255, 255 } : (Color){ 153, 0, 0, 0 }; is_color = TRUE; }
    else if (!wcscmp( key, L"NavigationControlWideHeight" ))
    { dval = 48.0; is_double = TRUE; }
    else if (!wcscmp( key, L"NavigationControlNarrowHeight" ))
    { dval = 48.0; is_double = TRUE; }
    else if (!wcscmp( key, L"WideMinWidth" ) || !wcscmp( key, L"LargeWindowMinWidth" ))
    { dval = 1008.0; is_double = TRUE; }
    else if (!wcscmp( key, L"MediumMinWidth" ) || !wcscmp( key, L"MediumWindowMinWidth" ))
    { dval = 641.0; is_double = TRUE; }
    else if (!wcscmp( key, L"SmallWindowMinWidth" ))
    { dval = 500.0; is_double = TRUE; }
    else if (!wcsncmp( key, L"SystemControl", 13 ) && wcsstr( key, L"Brush" ))
    { c = dark ? (Color){ 255, 200, 200, 200 } : (Color){ 255, 60, 60, 60 }; is_brush = TRUE; }
    else if (!wcscmp( key, L"SymbolThemeFontFamily" ) || !wcscmp( key, L"ContentControlThemeFontFamily" ))
    {
        const WCHAR *fname = !wcscmp( key, L"SymbolThemeFontFamily" )
                             ? L"Segoe Fluent Icons, Segoe MDL2 Assets" : L"Segoe UI";
        HSTRING hs = NULL;
        IFontFamily *ff = NULL;
        if (!out) return S_OK;
        if (SUCCEEDED(WindowsCreateString( fname, wcslen( fname ), &hs )) && hs)
        {
            if (SUCCEEDED(xaml_media_create_font_family( hs, NULL, NULL, &ff )) && ff)
            {
                WindowsDeleteString( hs );
                *out = (IInspectable *)ff;
                return S_OK;
            }
            WindowsDeleteString( hs );
        }
    }

    if (is_brush)
    {
        ISolidColorBrush *scb = NULL;
        if (!out) return S_OK;
        if (SUCCEEDED(xaml_media_create_solid_color_brush( c, &scb )) && scb)
        {
            *out = (IInspectable *)scb;
            return S_OK;
        }
    }
    if (is_color) return out ? xaml_box_color( c, out ) : S_OK;
    if (is_double) return out ? xaml_box_double( dval, out ) : S_OK;
    return E_BOUNDS;
}

HRESULT xaml_lookup_resource_in_tree_themed( struct xaml_uielement *elem, const WCHAR *key_name,
                                             const WCHAR *theme_name, IInspectable **out )
{
    struct xaml_uielement *cur = elem;
    struct xaml_application *app;
    const WCHAR *eff_theme = theme_name;
    BOOL dark;

    if (!key_name || !out) return E_INVALIDARG;
    *out = NULL;
    if (!eff_theme || !*eff_theme)
    {
        struct xaml_frameworkelement *fe = elem ? xaml_frameworkelement_from_inspectable( elem->obj.outer ) : NULL;
        ElementTheme eth = xaml_frameworkelement_get_actual_theme( fe );
        eff_theme = (eth == ElementTheme_Dark) ? L"Dark" : L"Light";
    }
    dark = !wcscmp( eff_theme, L"Dark" );

    while (cur)
    {
        struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( cur->obj.outer );
        if (fe && fe->resources)
        {
            if (SUCCEEDED(xaml_resource_dictionary_lookup_by_name_themed( fe->resources, key_name, eff_theme, FALSE, out )))
                return S_OK;
        }
        cur = cur->parent;
    }
    app = xaml_get_current_application();
    if (app && app->resources)
    {
        if (SUCCEEDED(xaml_resource_dictionary_lookup_by_name_themed( app->resources, key_name, eff_theme, FALSE, out )))
            return S_OK;
    }
    if (SUCCEEDED(xaml_lookup_default_style_resource( key_name, out )) && *out)
        return S_OK;
    return lookup_system_theme_fallback( key_name, dark, out );
}

HRESULT xaml_lookup_resource_in_tree( struct xaml_uielement *elem, const WCHAR *key_name, IInspectable **out )
{
    return xaml_lookup_resource_in_tree_themed( elem, key_name, NULL, out );
}

/* ResourceDictionary Factory */
struct rd_factory { IActivationFactory IActivationFactory_iface; IResourceDictionaryFactory IResourceDictionaryFactory_iface; };
static inline struct rd_factory *rd_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rd_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rd_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rd_factory *impl = rd_f_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IResourceDictionaryFactory )) { *o = &impl->IResourceDictionaryFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rd_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI rd_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI rd_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rd_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI rd_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rd_f_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IResourceDictionary *rd = NULL;
    HRESULT hr = xaml_resource_dictionary_create( NULL, NULL, &rd );
    if (SUCCEEDED(hr)) *o = (IInspectable *)rd;
    return hr;
}
static const IActivationFactoryVtbl rd_f_vtbl = { rd_f_QI, rd_f_AddRef, rd_f_Release, rd_f_GetIids, rd_f_GetRuntimeClassName, rd_f_GetTrustLevel, rd_f_ActivateInstance };
DEFINE_IINSPECTABLE( rd_cf, IResourceDictionaryFactory, struct rd_factory, IActivationFactory_iface )
static HRESULT WINAPI rd_cf_CreateInstance( IResourceDictionaryFactory *i, IInspectable *outer, IInspectable **inner, IResourceDictionary **out )
{ return xaml_resource_dictionary_create( outer, inner, out ); }
static const IResourceDictionaryFactoryVtbl rd_cf_vtbl = { rd_cf_QueryInterface, rd_cf_AddRef, rd_cf_Release, rd_cf_GetIids, rd_cf_GetRuntimeClassName, rd_cf_GetTrustLevel, rd_cf_CreateInstance };
static struct rd_factory rd_f_inst = { { &rd_f_vtbl }, { &rd_cf_vtbl } };
IActivationFactory *resource_dictionary_factory = &rd_f_inst.IActivationFactory_iface;

/* ============================================================================
 * SetterBase, Setter, SetterBaseCollection & Style
 * ============================================================================ */
struct xaml_setter
{
    struct xaml_object obj;
    ISetterBase ISetterBase_iface;
    ISetter ISetter_iface;
    ISetter2 ISetter2_iface;
    boolean is_sealed;
    IDependencyProperty *property;
    IInspectable *value;
    ITargetPropertyPath *target;
    WCHAR *owner_type_hint;    /* Owner type name from XBF Style setter */
    WCHAR *property_name_hint; /* Used when XBF/XML specifies property by name */
    WCHAR *target_path_hint;   /* Used when VisualState Setter.Target is set from string */
};

static HRESULT setter_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_setter *s = CONTAINING_RECORD( o, struct xaml_setter, obj );
    if (IsEqualGUID( r, &IID_ISetterBase )) { *out = &s->ISetterBase_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_SETTER)
    {
        if (IsEqualGUID( r, &IID_ISetter ))  { *out = &s->ISetter_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_ISetter2 )) { *out = &s->ISetter2_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}
static void setter_destroy( struct xaml_object *o )
{
    struct xaml_setter *s = CONTAINING_RECORD( o, struct xaml_setter, obj );
    if (s->property) IDependencyProperty_Release( s->property );
    if (s->value) IInspectable_Release( s->value );
    if (s->target) ITargetPropertyPath_Release( s->target );
    free( s->owner_type_hint );
    free( s->property_name_hint );
    free( s->target_path_hint );
}

void xaml_setter_set_owner_hint( IInspectable *setter_obj, const WCHAR *owner )
{
    struct xaml_object *o;
    struct xaml_setter *s;
    if (!setter_obj || !owner || !*owner) return;
    o = xaml_object_from_inspectable( setter_obj );
    if (!o || o->class_id != XAML_CLASS_SETTER) return;
    s = CONTAINING_RECORD( o, struct xaml_setter, obj );
    free( s->owner_type_hint );
    s->owner_type_hint = wcsdup( owner );
}
static HRESULT setter_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_setter *s = CONTAINING_RECORD( o, struct xaml_setter, obj );
    if (!wcscmp( name, L"Property" ) && val)
    {
        IDependencyProperty *dp = NULL;
        HSTRING str = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDependencyProperty, (void **)&dp )))
        {
            if (s->property) IDependencyProperty_Release( s->property );
            s->property = dp;
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_string( val, &str )) && str)
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( str, NULL );
            free( s->property_name_hint );
            s->property_name_hint = buf ? wcsdup( buf ) : NULL;
            if (s->owner_type_hint && *s->owner_type_hint && buf)
            {
                struct xaml_dp *found = xaml_dp_find_by_name( s->owner_type_hint, buf );
                if (found)
                {
                    if (s->property) IDependencyProperty_Release( s->property );
                    s->property = &found->IDependencyProperty_iface;
                    IDependencyProperty_AddRef( s->property );
                }
            }
            WindowsDeleteString( str );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Value" ))
    {
        if (s->value) IInspectable_Release( s->value );
        s->value = val;
        if (val) IInspectable_AddRef( val );
        return S_OK;
    }
    if (!wcscmp( name, L"Target" ) && val)
    {
        ITargetPropertyPath *tpp = NULL;
        HSTRING str = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_ITargetPropertyPath, (void **)&tpp )))
        {
            if (s->target) ITargetPropertyPath_Release( s->target );
            s->target = tpp;
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_string( val, &str )) && str)
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( str, NULL );
            free( s->target_path_hint );
            s->target_path_hint = buf ? wcsdup( buf ) : NULL;
            WindowsDeleteString( str );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks setter_hooks = { &xaml_dependency_object_hooks, setter_qi, setter_destroy, NULL, NULL, NULL, NULL, NULL, NULL, setter_set_prop };

DEFINE_XAML_IINSPECTABLE( sbase, ISetterBase, struct xaml_setter, &impl->obj )
static HRESULT WINAPI sbase_get_IsSealed( ISetterBase *i, boolean *v ) { *v = impl_from_ISetterBase( i )->is_sealed; return S_OK; }
static const ISetterBaseVtbl sbase_vtbl = { sbase_QueryInterface, sbase_AddRef, sbase_Release, sbase_GetIids, sbase_GetRuntimeClassName, sbase_GetTrustLevel, sbase_get_IsSealed };

DEFINE_XAML_IINSPECTABLE( setter, ISetter, struct xaml_setter, &impl->obj )
static HRESULT WINAPI setter_get_Property( ISetter *i, IDependencyProperty **v )
{ struct xaml_setter *s = impl_from_ISetter( i ); *v = s->property; if (*v) IDependencyProperty_AddRef( *v ); return S_OK; }
static HRESULT WINAPI setter_put_Property( ISetter *i, IDependencyProperty *v )
{ struct xaml_setter *s = impl_from_ISetter( i ); if (s->property) IDependencyProperty_Release( s->property ); s->property = v; if (v) IDependencyProperty_AddRef( v ); return S_OK; }
static HRESULT WINAPI setter_get_Value( ISetter *i, IInspectable **v )
{ struct xaml_setter *s = impl_from_ISetter( i ); *v = s->value; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI setter_put_Value( ISetter *i, IInspectable *v )
{ struct xaml_setter *s = impl_from_ISetter( i ); if (s->value) IInspectable_Release( s->value ); s->value = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static const ISetterVtbl setter_vtbl = { setter_QueryInterface, setter_AddRef, setter_Release, setter_GetIids, setter_GetRuntimeClassName, setter_GetTrustLevel, setter_get_Property, setter_put_Property, setter_get_Value, setter_put_Value };

DEFINE_XAML_IINSPECTABLE( setter2, ISetter2, struct xaml_setter, &impl->obj )
static HRESULT WINAPI setter2_get_Target( ISetter2 *i, ITargetPropertyPath **v )
{ struct xaml_setter *s = impl_from_ISetter2( i ); *v = s->target; if (*v) ITargetPropertyPath_AddRef( *v ); return S_OK; }
static HRESULT WINAPI setter2_put_Target( ISetter2 *i, ITargetPropertyPath *v )
{ struct xaml_setter *s = impl_from_ISetter2( i ); if (s->target) ITargetPropertyPath_Release( s->target ); s->target = v; if (v) ITargetPropertyPath_AddRef( v ); return S_OK; }
static const ISetter2Vtbl setter2_vtbl = { setter2_QueryInterface, setter2_AddRef, setter2_Release, setter2_GetIids, setter2_GetRuntimeClassName, setter2_GetTrustLevel, setter2_get_Target, setter2_put_Target };

static struct xaml_setter *create_setter_obj( enum xaml_class_id cid, const WCHAR *cls, IDependencyProperty *dp, IInspectable *val, IInspectable *outer )
{
    struct xaml_setter *s = calloc( 1, sizeof(*s) );
    if (!s) return NULL;
    xaml_object_init( &s->obj, cid, cls, &setter_hooks, outer );
    s->ISetterBase_iface.lpVtbl = &sbase_vtbl;
    s->ISetter_iface.lpVtbl = &setter_vtbl;
    s->ISetter2_iface.lpVtbl = &setter2_vtbl;
    if (dp) { s->property = dp; IDependencyProperty_AddRef( dp ); }
    if (val) { s->value = val; IInspectable_AddRef( val ); }
    return s;
}

/* SetterBase Factory */
struct sbase_factory { IActivationFactory IActivationFactory_iface; ISetterBaseFactory ISetterBaseFactory_iface; };
static inline struct sbase_factory *sbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sbase_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct sbase_factory *impl = sbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISetterBaseFactory )) { *o = &impl->ISetterBaseFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI sbf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI sbf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI sbf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI sbf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI sbf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sbf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl sbf_vtbl = { sbf_QI, sbf_AddRef, sbf_Release, sbf_GetIids, sbf_GetRuntimeClassName, sbf_GetTrustLevel, sbf_ActivateInstance };
DEFINE_IINSPECTABLE( sbf_cf, ISetterBaseFactory, struct sbase_factory, IActivationFactory_iface )
static const ISetterBaseFactoryVtbl sbf_cf_vtbl = { sbf_cf_QueryInterface, sbf_cf_AddRef, sbf_cf_Release, sbf_cf_GetIids, sbf_cf_GetRuntimeClassName, sbf_cf_GetTrustLevel };
static struct sbase_factory sbf_inst = { { &sbf_vtbl }, { &sbf_cf_vtbl } };
IActivationFactory *setter_base_factory = &sbf_inst.IActivationFactory_iface;

/* Setter Factory */
struct setter_factory { IActivationFactory IActivationFactory_iface; ISetterFactory ISetterFactory_iface; };
static inline struct setter_factory *sf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct setter_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct setter_factory *impl = sf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISetterFactory )) { *o = &impl->ISetterFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI sf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI sf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI sf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI sf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI sf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_setter *s = create_setter_obj( XAML_CLASS_SETTER, RuntimeClass_Windows_UI_Xaml_Setter, NULL, NULL, NULL );
    if (!s) return E_OUTOFMEMORY;
    *o = (IInspectable *)&s->ISetter_iface;
    return S_OK;
}
static const IActivationFactoryVtbl sf_vtbl = { sf_QI, sf_AddRef, sf_Release, sf_GetIids, sf_GetRuntimeClassName, sf_GetTrustLevel, sf_ActivateInstance };
DEFINE_IINSPECTABLE( sf_cf, ISetterFactory, struct setter_factory, IActivationFactory_iface )
static HRESULT WINAPI sf_cf_CreateInstance( ISetterFactory *i, IDependencyProperty *dp, IInspectable *val, ISetter **out )
{
    struct xaml_setter *s = create_setter_obj( XAML_CLASS_SETTER, RuntimeClass_Windows_UI_Xaml_Setter, dp, val, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = &s->ISetter_iface;
    return S_OK;
}
static const ISetterFactoryVtbl sf_cf_vtbl = { sf_cf_QueryInterface, sf_cf_AddRef, sf_cf_Release, sf_cf_GetIids, sf_cf_GetRuntimeClassName, sf_cf_GetTrustLevel, sf_cf_CreateInstance };
static struct setter_factory sf_inst = { { &sf_vtbl }, { &sf_cf_vtbl } };
IActivationFactory *setter_factory = &sf_inst.IActivationFactory_iface;

/* SetterBaseCollection */
struct xaml_setter_collection
{
    ISetterBaseCollection ISetterBaseCollection_iface;
    IVector_SetterBase IVector_iface;
    IIterable_SetterBase IIterable_iface;
    LONG ref;
    boolean is_sealed;
    ISetterBase **items;
    UINT32 count;
    UINT32 cap;
};
static inline struct xaml_setter_collection *sbc_from_iface( ISetterBaseCollection *i )
{ return CONTAINING_RECORD( i, struct xaml_setter_collection, ISetterBaseCollection_iface ); }
static HRESULT WINAPI sbc_QI( ISetterBaseCollection *i, REFIID r, void **o )
{
    struct xaml_setter_collection *impl = sbc_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ISetterBaseCollection ))
    { *o = &impl->ISetterBaseCollection_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IVector_SetterBase )) { *o = &impl->IVector_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_SetterBase )) { *o = &impl->IIterable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI sbc_AddRef( ISetterBaseCollection *i ) { return InterlockedIncrement( &sbc_from_iface( i )->ref ); }
static ULONG WINAPI sbc_Release( ISetterBaseCollection *i )
{
    struct xaml_setter_collection *impl = sbc_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) ISetterBase_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI sbc_GetIids( ISetterBaseCollection *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI sbc_GetRuntimeClassName( ISetterBaseCollection *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_SetterBaseCollection, wcslen( RuntimeClass_Windows_UI_Xaml_SetterBaseCollection ), n ); }
static HRESULT WINAPI sbc_GetTrustLevel( ISetterBaseCollection *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sbc_get_IsSealed( ISetterBaseCollection *i, boolean *v ) { *v = sbc_from_iface( i )->is_sealed; return S_OK; }
static const ISetterBaseCollectionVtbl sbc_vtbl = { sbc_QI, sbc_AddRef, sbc_Release, sbc_GetIids, sbc_GetRuntimeClassName, sbc_GetTrustLevel, sbc_get_IsSealed };

DEFINE_IINSPECTABLE_( sbcv, IVector_SetterBase, struct xaml_setter_collection, sbc_from_vec, IVector_iface, &impl->ISetterBaseCollection_iface )
static HRESULT WINAPI sbcv_GetAt( IVector_SetterBase *i, UINT32 idx, ISetterBase **v )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    *v = impl->items[idx]; if (*v) ISetterBase_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI sbcv_get_Size( IVector_SetterBase *i, UINT32 *sz ) { *sz = sbc_from_vec( i )->count; return S_OK; }
static HRESULT WINAPI sbcv_GetView( IVector_SetterBase *i, IVectorView_SetterBase **v ) { *v = NULL; return E_NOTIMPL; }
static HRESULT WINAPI sbcv_IndexOf( IVector_SetterBase *i, ISetterBase *val, UINT32 *idx, boolean *found )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    UINT32 k; *idx = 0; *found = FALSE;
    for (k = 0; k < impl->count; k++) if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; }
    return S_OK;
}
static HRESULT WINAPI sbcv_SetAt( IVector_SetterBase *i, UINT32 idx, ISetterBase *val )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) ISetterBase_Release( impl->items[idx] );
    impl->items[idx] = val; if (val) ISetterBase_AddRef( val ); return S_OK;
}
static HRESULT WINAPI sbcv_InsertAt( IVector_SetterBase *i, UINT32 idx, ISetterBase *val )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count >= impl->cap)
    {
        UINT32 nc = impl->cap ? impl->cap * 2 : 8;
        ISetterBase **ni = realloc( impl->items, nc * sizeof(*ni) );
        if (!ni) return E_OUTOFMEMORY;
        impl->items = ni; impl->cap = nc;
    }
    if (idx < impl->count) memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val; if (val) ISetterBase_AddRef( val ); impl->count++;
    return S_OK;
}
static HRESULT WINAPI sbcv_RemoveAt( IVector_SetterBase *i, UINT32 idx )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) ISetterBase_Release( impl->items[idx] );
    if (idx + 1 < impl->count) memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--; return S_OK;
}
static HRESULT WINAPI sbcv_Append( IVector_SetterBase *i, ISetterBase *val ) { return sbcv_InsertAt( i, sbc_from_vec( i )->count, val ); }
static HRESULT WINAPI sbcv_RemoveAtEnd( IVector_SetterBase *i ) { struct xaml_setter_collection *impl = sbc_from_vec( i ); return impl->count ? sbcv_RemoveAt( i, impl->count - 1 ) : E_BOUNDS; }
static HRESULT WINAPI sbcv_Clear( IVector_SetterBase *i )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    UINT32 k; for (k = 0; k < impl->count; k++) if (impl->items[k]) ISetterBase_Release( impl->items[k] );
    impl->count = 0; return S_OK;
}
static HRESULT WINAPI sbcv_GetMany( IVector_SetterBase *i, UINT32 start, UINT32 cap, ISetterBase **out, UINT32 *actual )
{
    struct xaml_setter_collection *impl = sbc_from_vec( i );
    UINT32 k = 0;
    while (start + k < impl->count && k < cap) { out[k] = impl->items[start + k]; if (out[k]) ISetterBase_AddRef( out[k] ); k++; }
    *actual = k; return S_OK;
}
static HRESULT WINAPI sbcv_ReplaceAll( IVector_SetterBase *i, UINT32 c, ISetterBase **v ) { UINT32 k; sbcv_Clear( i ); for (k = 0; k < c; k++) sbcv_Append( i, v[k] ); return S_OK; }
static const IVector_SetterBaseVtbl sbcv_vtbl =
{ sbcv_QueryInterface, sbcv_AddRef, sbcv_Release, sbcv_GetIids, sbcv_GetRuntimeClassName, sbcv_GetTrustLevel, sbcv_GetAt, sbcv_get_Size, sbcv_GetView, sbcv_IndexOf, sbcv_SetAt, sbcv_InsertAt, sbcv_RemoveAt, sbcv_Append, sbcv_RemoveAtEnd, sbcv_Clear, sbcv_GetMany, sbcv_ReplaceAll };

DEFINE_IINSPECTABLE_( sbci, IIterable_SetterBase, struct xaml_setter_collection, sbc_from_iter, IIterable_iface, &impl->ISetterBaseCollection_iface )
static HRESULT WINAPI sbci_First( IIterable_SetterBase *i, IIterator_SetterBase **out ) { *out = NULL; return E_NOTIMPL; }
static const IIterable_SetterBaseVtbl sbci_vtbl = { sbci_QueryInterface, sbci_AddRef, sbci_Release, sbci_GetIids, sbci_GetRuntimeClassName, sbci_GetTrustLevel, sbci_First };

static struct xaml_setter_collection *create_setter_collection( void )
{
    struct xaml_setter_collection *c = calloc( 1, sizeof(*c) );
    if (!c) return NULL;
    c->ISetterBaseCollection_iface.lpVtbl = &sbc_vtbl;
    c->IVector_iface.lpVtbl = &sbcv_vtbl;
    c->IIterable_iface.lpVtbl = &sbci_vtbl;
    c->ref = 1;
    return c;
}

static HRESULT WINAPI sbc_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI sbc_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI sbc_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI sbc_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI sbc_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI sbc_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI sbc_f_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_setter_collection *c = create_setter_collection();
    if (!c) return E_OUTOFMEMORY;
    *o = (IInspectable *)&c->ISetterBaseCollection_iface;
    return S_OK;
}
static const IActivationFactoryVtbl sbc_f_vtbl = { sbc_f_QI, sbc_f_AddRef, sbc_f_Release, sbc_f_GetIids, sbc_f_GetRuntimeClassName, sbc_f_GetTrustLevel, sbc_f_ActivateInstance };
static IActivationFactory sbc_f_inst = { &sbc_f_vtbl };
IActivationFactory *setter_base_collection_factory = &sbc_f_inst;

/* Style */
struct xaml_style
{
    struct xaml_object obj;
    IStyle IStyle_iface;
    TypeName target_type;
    IStyle *based_on;
    struct xaml_setter_collection *setters;
    boolean is_sealed;
};

static HRESULT style_qi( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_IStyle )) { *out = &CONTAINING_RECORD( o, struct xaml_style, obj )->IStyle_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void style_destroy( struct xaml_object *o )
{
    struct xaml_style *s = CONTAINING_RECORD( o, struct xaml_style, obj );
    if (s->target_type.Name) WindowsDeleteString( s->target_type.Name );
    if (s->based_on) IStyle_Release( s->based_on );
    if (s->setters) ISetterBaseCollection_Release( &s->setters->ISetterBaseCollection_iface );
}
static HRESULT style_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_style *s = CONTAINING_RECORD( o, struct xaml_style, obj );
    ISetterBase *sb = NULL;
    if (child && SUCCEEDED(IInspectable_QueryInterface( child, &IID_ISetterBase, (void **)&sb )))
    {
        HRESULT hr = sbcv_Append( &s->setters->IVector_iface, sb );
        ISetterBase_Release( sb );
        return hr;
    }
    return E_INVALIDARG;
}
static HRESULT style_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_style *s = CONTAINING_RECORD( o, struct xaml_style, obj );
    if (!wcscmp( name, L"TargetType" ) && val)
    {
        HSTRING str = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &str )) && str)
        {
            if (s->target_type.Name) WindowsDeleteString( s->target_type.Name );
            s->target_type.Name = str;
            s->target_type.Kind = TypeKind_Metadata;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"BasedOn" ) && val)
    {
        IStyle *bo = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyle, (void **)&bo )))
        {
            if (s->based_on) IStyle_Release( s->based_on );
            s->based_on = bo;
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks style_hooks = { &xaml_dependency_object_hooks, style_qi, style_destroy, NULL, NULL, NULL, NULL, NULL, NULL, style_set_prop, NULL, style_add_child };

DEFINE_XAML_IINSPECTABLE( style, IStyle, struct xaml_style, &impl->obj )
static HRESULT WINAPI style_get_IsSealed( IStyle *i, boolean *v ) { *v = impl_from_IStyle( i )->is_sealed; return S_OK; }
static HRESULT WINAPI style_get_Setters( IStyle *i, ISetterBaseCollection **v )
{
    struct xaml_style *s = impl_from_IStyle( i );
    *v = &s->setters->ISetterBaseCollection_iface;
    ISetterBaseCollection_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI style_get_TargetType( IStyle *i, TypeName *v )
{
    struct xaml_style *s = impl_from_IStyle( i );
    v->Kind = s->target_type.Kind;
    v->Name = NULL;
    if (s->target_type.Name) WindowsDuplicateString( s->target_type.Name, &v->Name );
    return S_OK;
}
static HRESULT WINAPI style_put_TargetType( IStyle *i, TypeName v )
{
    struct xaml_style *s = impl_from_IStyle( i );
    if (s->target_type.Name) WindowsDeleteString( s->target_type.Name );
    s->target_type.Name = NULL;
    s->target_type.Kind = v.Kind;
    if (v.Name) WindowsDuplicateString( v.Name, &s->target_type.Name );
    return S_OK;
}
static HRESULT WINAPI style_get_BasedOn( IStyle *i, IStyle **v )
{ struct xaml_style *s = impl_from_IStyle( i ); *v = s->based_on; if (*v) IStyle_AddRef( *v ); return S_OK; }
static HRESULT WINAPI style_put_BasedOn( IStyle *i, IStyle *v )
{ struct xaml_style *s = impl_from_IStyle( i ); if (s->based_on) IStyle_Release( s->based_on ); s->based_on = v; if (v) IStyle_AddRef( v ); return S_OK; }
static HRESULT WINAPI style_Seal( IStyle *i )
{
    struct xaml_style *s = impl_from_IStyle( i );
    s->is_sealed = TRUE;
    if (s->setters) s->setters->is_sealed = TRUE;
    return S_OK;
}
static const IStyleVtbl style_vtbl =
{ style_QueryInterface, style_AddRef, style_Release, style_GetIids, style_GetRuntimeClassName, style_GetTrustLevel, style_get_IsSealed, style_get_Setters, style_get_TargetType, style_put_TargetType, style_get_BasedOn, style_put_BasedOn, style_Seal };

static struct xaml_dp_value_entry *find_dp_value_entry( struct xaml_object *obj, struct xaml_dp *dp )
{
    struct xaml_dp_value_entry *de;
    if (!obj || !dp) return NULL;
    LIST_FOR_EACH_ENTRY( de, &obj->dp_values, struct xaml_dp_value_entry, entry )
    {
        if (de->dp == dp) return de;
    }
    return NULL;
}

void xaml_frameworkelement_apply_style_ex( struct xaml_frameworkelement *fe, IStyle *style_iface, BOOL is_implicit )
{
    struct xaml_object *so;
    struct xaml_style *st;
    const WCHAR *style_target = NULL;
    BOOL prev_in_style, prev_in_implicit;
    UINT32 k;
    if (!fe || !style_iface) return;
    so = xaml_object_from_inspectable( (IInspectable *)style_iface );
    if (!so || so->class_id != XAML_CLASS_STYLE) return;
    st = CONTAINING_RECORD( so, struct xaml_style, obj );
    if (st->based_on) xaml_frameworkelement_apply_style_ex( fe, st->based_on, is_implicit );
    if (!st->setters) return;
    if (st->target_type.Name)
        style_target = WindowsGetStringRawBuffer( st->target_type.Name, NULL );

    prev_in_style = fe->in_style_apply;
    prev_in_implicit = fe->in_implicit_style_apply;
    fe->in_style_apply = TRUE;
    fe->in_implicit_style_apply = is_implicit;

    for (k = 0; k < st->setters->count; k++)
    {
        struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)st->setters->items[k] );
        if (o && o->class_id == XAML_CLASS_SETTER)
        {
            struct xaml_setter *s = CONTAINING_RECORD( o, struct xaml_setter, obj );
            const WCHAR *owner = (s->owner_type_hint && *s->owner_type_hint) ? s->owner_type_hint : style_target;
            const WCHAR *pname = s->property_name_hint;
            UINT64 pbit;
            BOOL applied = FALSE;

            if (!pname && s->property)
            {
                struct xaml_dp *dp = CONTAINING_RECORD( s->property, struct xaml_dp, IDependencyProperty_iface );
                if (dp && dp->name && *dp->name) pname = dp->name;
            }
            pbit = xaml_prop_bit_from_name( pname );
            if (pbit)
            {
                if (fe->local_prop_mask & pbit) continue;
                if (is_implicit && (fe->explicit_style_prop_mask & pbit)) continue;
            }

            if (s->property)
            {
                struct xaml_dp *dp = CONTAINING_RECORD( s->property, struct xaml_dp, IDependencyProperty_iface );
                struct xaml_dp_value_entry *existing = find_dp_value_entry( &fe->ui.obj, dp );
                if (existing)
                {
                    if (existing->origin == 0) continue; /* local value wins */
                    if (is_implicit && existing->origin == 1) continue; /* explicit style wins over implicit */
                }
                xaml_object_set_value( &fe->ui.obj, s->property, s->value );
                existing = find_dp_value_entry( &fe->ui.obj, dp );
                if (existing) existing->origin = is_implicit ? 2 : 1;
                if (!is_implicit && pbit) fe->explicit_style_prop_mask |= pbit;
                applied = TRUE;
                if (s->property_name_hint && s->value)
                {
                    if (!owner || !wcsncmp( owner, L"Windows.UI.Xaml.", 16 ))
                        xaml_set_property_generic( fe->ui.obj.outer, s->property_name_hint, s->value );
                }
                else if (s->value)
                {
                    if (dp && dp->name && *dp->name &&
                        (!dp->owner_type_name || !wcsncmp( dp->owner_type_name, L"Windows.UI.Xaml.", 16 )))
                        xaml_set_property_generic( fe->ui.obj.outer, dp->name, s->value );
                }
            }
            else if (s->property_name_hint && s->value)
            {
                if (owner && *owner && wcsncmp( owner, L"Windows.UI.Xaml.", 16 ))
                {
                    struct xaml_dp *dp = xaml_dp_find_by_name( owner, s->property_name_hint );
                    struct xaml_dp_value_entry *existing = find_dp_value_entry( &fe->ui.obj, dp );
                    if (existing)
                    {
                        if (existing->origin == 0) continue;
                        if (is_implicit && existing->origin == 1) continue;
                    }
                    if (SUCCEEDED(xaml_xbf_try_metadata_set( owner, s->property_name_hint, fe->ui.obj.outer, s->value )))
                    {
                        existing = find_dp_value_entry( &fe->ui.obj, dp );
                        if (existing) existing->origin = is_implicit ? 2 : 1;
                        if (!is_implicit && pbit) fe->explicit_style_prop_mask |= pbit;
                        applied = TRUE;
                    }
                    else if (dp)
                    {
                        xaml_object_set_value( &fe->ui.obj, &dp->IDependencyProperty_iface, s->value );
                        existing = find_dp_value_entry( &fe->ui.obj, dp );
                        if (existing) existing->origin = is_implicit ? 2 : 1;
                        if (!is_implicit && pbit) fe->explicit_style_prop_mask |= pbit;
                        TRACE( "StyleSetter dp %s.%s on %p\n",
                               debugstr_w( owner ), debugstr_w( s->property_name_hint ), fe->ui.obj.outer );
                        applied = TRUE;
                    }
                }
                if (!applied)
                {
                    if (SUCCEEDED(xaml_set_property_generic( fe->ui.obj.outer, s->property_name_hint, s->value )) &&
                        !is_implicit && pbit)
                        fe->explicit_style_prop_mask |= pbit;
                }
            }
        }
    }

    fe->in_style_apply = prev_in_style;
    fe->in_implicit_style_apply = prev_in_implicit;
}

void xaml_frameworkelement_apply_style( struct xaml_frameworkelement *fe, IStyle *style_iface )
{
    xaml_frameworkelement_apply_style_ex( fe, style_iface, FALSE );
}

struct style_factory { IActivationFactory IActivationFactory_iface; IStyleFactory IStyleFactory_iface; };
static inline struct style_factory *stf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct style_factory, IActivationFactory_iface ); }
static HRESULT WINAPI stf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct style_factory *impl = stf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStyleFactory )) { *o = &impl->IStyleFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI stf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI stf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI stf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI stf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI stf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI stf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_style *s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_object_init( &s->obj, XAML_CLASS_STYLE, RuntimeClass_Windows_UI_Xaml_Style, &style_hooks, NULL );
    s->IStyle_iface.lpVtbl = &style_vtbl;
    s->setters = create_setter_collection();
    *o = (IInspectable *)&s->IStyle_iface;
    return S_OK;
}
static const IActivationFactoryVtbl stf_vtbl = { stf_QI, stf_AddRef, stf_Release, stf_GetIids, stf_GetRuntimeClassName, stf_GetTrustLevel, stf_ActivateInstance };
DEFINE_IINSPECTABLE( stf_cf, IStyleFactory, struct style_factory, IActivationFactory_iface )
static HRESULT WINAPI stf_cf_CreateInstance( IStyleFactory *i, TypeName target_type, IStyle **out )
{
    IInspectable *insp = NULL;
    HRESULT hr = stf_ActivateInstance( NULL, &insp );
    if (SUCCEEDED(hr))
    {
        IStyle *st = (IStyle *)insp;
        IStyle_put_TargetType( st, target_type );
        *out = st;
    }
    return hr;
}
static const IStyleFactoryVtbl stf_cf_vtbl = { stf_cf_QueryInterface, stf_cf_AddRef, stf_cf_Release, stf_cf_GetIids, stf_cf_GetRuntimeClassName, stf_cf_GetTrustLevel, stf_cf_CreateInstance };
static struct style_factory stf_inst = { { &stf_vtbl }, { &stf_cf_vtbl } };
IActivationFactory *style_factory = &stf_inst.IActivationFactory_iface;

/* ============================================================================
 * FrameworkTemplate, DataTemplate, ControlTemplate, DataTemplateKey
 * ============================================================================ */
struct xaml_template
{
    struct xaml_object obj;
    IFrameworkTemplate IFrameworkTemplate_iface;
    IDataTemplate IDataTemplate_iface;
    IElementFactory IElementFactory_iface;
    IControlTemplate IControlTemplate_iface;
    TypeName target_type;
    WCHAR *template_xml;
    struct xbf_shared_blob *xbf_blob;
    UINT32 xbf_stream_idx;
    IComponentConnector *connector;
    IResourceDictionary *defining_rd;
    BOOL has_xbf;
};

static HRESULT tmpl_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_template *t = CONTAINING_RECORD( o, struct xaml_template, obj );
    if (IsEqualGUID( r, &IID_IFrameworkTemplate )) { *out = &t->IFrameworkTemplate_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DATA_TEMPLATE && IsEqualGUID( r, &IID_IDataTemplate ))
    { *out = &t->IDataTemplate_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_DATA_TEMPLATE && IsEqualGUID( r, &IID_IElementFactory ))
    { *out = &t->IElementFactory_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_CONTROL_TEMPLATE && IsEqualGUID( r, &IID_IControlTemplate ))
    { *out = &t->IControlTemplate_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void tmpl_destroy( struct xaml_object *o )
{
    struct xaml_template *t = CONTAINING_RECORD( o, struct xaml_template, obj );
    if (t->target_type.Name) WindowsDeleteString( t->target_type.Name );
    if (t->xbf_blob) xbf_shared_blob_release( t->xbf_blob );
    if (t->connector) IComponentConnector_Release( t->connector );
    if (t->defining_rd) IResourceDictionary_Release( t->defining_rd );
    free( t->template_xml );
}
static HRESULT tmpl_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_template *t = CONTAINING_RECORD( o, struct xaml_template, obj );
    if (!wcscmp( name, L"TargetType" ) && val)
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            if (t->target_type.Name) WindowsDeleteString( t->target_type.Name );
            t->target_type.Name = s;
            t->target_type.Kind = TypeKind_Metadata;
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks tmpl_hooks = { &xaml_dependency_object_hooks, tmpl_qi, tmpl_destroy, NULL, NULL, NULL, NULL, NULL, NULL, tmpl_set_prop };

DEFINE_XAML_IINSPECTABLE( ftmpl, IFrameworkTemplate, struct xaml_template, &impl->obj )
static const IFrameworkTemplateVtbl ftmpl_vtbl = { ftmpl_QueryInterface, ftmpl_AddRef, ftmpl_Release, ftmpl_GetIids, ftmpl_GetRuntimeClassName, ftmpl_GetTrustLevel };

HRESULT xaml_template_set_xbf( IInspectable *tmpl, struct xbf_shared_blob *blob, UINT32 stream_idx,
                               IComponentConnector *connector, IResourceDictionary *defining_rd )
{
    struct xaml_object *o = xaml_object_from_inspectable( tmpl );
    struct xaml_template *t;
    if (!o || (o->class_id != XAML_CLASS_DATA_TEMPLATE &&
               o->class_id != XAML_CLASS_CONTROL_TEMPLATE &&
               o->class_id != XAML_CLASS_FRAMEWORK_TEMPLATE))
        return E_INVALIDARG;
    t = CONTAINING_RECORD( o, struct xaml_template, obj );
    if (t->xbf_blob) xbf_shared_blob_release( t->xbf_blob );
    t->xbf_blob = blob;
    if (blob) xbf_shared_blob_addref( blob );
    if (t->connector) IComponentConnector_Release( t->connector );
    t->connector = connector;
    if (connector) IComponentConnector_AddRef( connector );
    if (t->defining_rd) IResourceDictionary_Release( t->defining_rd );
    t->defining_rd = defining_rd;
    if (defining_rd) IResourceDictionary_AddRef( defining_rd );
    t->xbf_stream_idx = stream_idx;
    t->has_xbf = (blob != NULL);
    return S_OK;
}

HRESULT xaml_template_load_content( IInspectable *tmpl, IInspectable *templated_parent, IInspectable **out_root )
{
    struct xaml_object *o;
    struct xaml_template *t;
    if (!out_root) return E_POINTER;
    *out_root = NULL;
    if (!tmpl) return E_INVALIDARG;
    o = xaml_object_from_inspectable( tmpl );
    if (!o || (o->class_id != XAML_CLASS_DATA_TEMPLATE &&
               o->class_id != XAML_CLASS_CONTROL_TEMPLATE &&
               o->class_id != XAML_CLASS_FRAMEWORK_TEMPLATE))
        return E_INVALIDARG;
    t = CONTAINING_RECORD( o, struct xaml_template, obj );
    if (t->has_xbf && t->xbf_blob)
        return xbf_instantiate_deferred_stream( t->xbf_blob, t->xbf_stream_idx, templated_parent,
                                                t->connector, t->defining_rd, out_root );
    if (t->template_xml)
        return xaml_parse_xml( t->template_xml, wcslen( t->template_xml ), NULL, out_root );
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( dtmpl, IDataTemplate, struct xaml_template, &impl->obj )
static HRESULT WINAPI dtmpl_LoadContent( IDataTemplate *i, IDependencyObject **result )
{
    struct xaml_template *t = impl_from_IDataTemplate( i );
    IInspectable *root = NULL;
    if (!result) return E_POINTER;
    *result = NULL;
    if (SUCCEEDED(xaml_template_load_content( t->obj.outer, NULL, &root )) && root)
    {
        IInspectable_QueryInterface( root, &IID_IDependencyObject, (void **)result );
        IInspectable_Release( root );
    }
    return S_OK;
}
static const IDataTemplateVtbl dtmpl_vtbl = { dtmpl_QueryInterface, dtmpl_AddRef, dtmpl_Release, dtmpl_GetIids, dtmpl_GetRuntimeClassName, dtmpl_GetTrustLevel, dtmpl_LoadContent };

DEFINE_XAML_IINSPECTABLE( dtmpl_ef, IElementFactory, struct xaml_template, &impl->obj )
static HRESULT WINAPI dtmpl_ef_GetElement( IElementFactory *i, IElementFactoryGetArgs *args, IUIElement **result )
{
    struct xaml_template *t = impl_from_IElementFactory( i );
    IDependencyObject *dep = NULL;
    HRESULT hr;
    if (!result) return E_POINTER;
    *result = NULL;
    hr = dtmpl_LoadContent( &t->IDataTemplate_iface, &dep );
    if (SUCCEEDED(hr) && dep)
    {
        hr = IDependencyObject_QueryInterface( dep, &IID_IUIElement, (void **)result );
        IDependencyObject_Release( dep );
    }
    return hr;
}
static HRESULT WINAPI dtmpl_ef_RecycleElement( IElementFactory *i, IElementFactoryRecycleArgs *args )
{
    return S_OK;
}
static const IElementFactoryVtbl dtmpl_ef_vtbl =
{
    dtmpl_ef_QueryInterface, dtmpl_ef_AddRef, dtmpl_ef_Release,
    dtmpl_ef_GetIids, dtmpl_ef_GetRuntimeClassName, dtmpl_ef_GetTrustLevel,
    dtmpl_ef_GetElement, dtmpl_ef_RecycleElement,
};

DEFINE_XAML_IINSPECTABLE( ctmpl, IControlTemplate, struct xaml_template, &impl->obj )
static HRESULT WINAPI ctmpl_get_TargetType( IControlTemplate *i, TypeName *v )
{
    struct xaml_template *t = impl_from_IControlTemplate( i );
    v->Kind = t->target_type.Kind;
    v->Name = NULL;
    if (t->target_type.Name) WindowsDuplicateString( t->target_type.Name, &v->Name );
    return S_OK;
}
static HRESULT WINAPI ctmpl_put_TargetType( IControlTemplate *i, TypeName v )
{
    struct xaml_template *t = impl_from_IControlTemplate( i );
    if (t->target_type.Name) WindowsDeleteString( t->target_type.Name );
    t->target_type.Name = NULL;
    t->target_type.Kind = v.Kind;
    if (v.Name) WindowsDuplicateString( v.Name, &t->target_type.Name );
    return S_OK;
}
static const IControlTemplateVtbl ctmpl_vtbl = { ctmpl_QueryInterface, ctmpl_AddRef, ctmpl_Release, ctmpl_GetIids, ctmpl_GetRuntimeClassName, ctmpl_GetTrustLevel, ctmpl_get_TargetType, ctmpl_put_TargetType };

static struct xaml_template *create_template_obj( enum xaml_class_id cid, const WCHAR *cls, IInspectable *outer )
{
    struct xaml_template *t = calloc( 1, sizeof(*t) );
    if (!t) return NULL;
    xaml_object_init( &t->obj, cid, cls, &tmpl_hooks, outer );
    t->IFrameworkTemplate_iface.lpVtbl = &ftmpl_vtbl;
    t->IDataTemplate_iface.lpVtbl = &dtmpl_vtbl;
    t->IElementFactory_iface.lpVtbl = &dtmpl_ef_vtbl;
    t->IControlTemplate_iface.lpVtbl = &ctmpl_vtbl;
    return t;
}

/* FrameworkTemplate Factory */
struct ft_factory { IActivationFactory IActivationFactory_iface; IFrameworkTemplateFactory IFrameworkTemplateFactory_iface; };
static inline struct ft_factory *ftf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ft_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ftf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ft_factory *impl = ftf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFrameworkTemplateFactory )) { *o = &impl->IFrameworkTemplateFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ftf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI ftf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI ftf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ftf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI ftf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ftf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl ftf_vtbl = { ftf_QI, ftf_AddRef, ftf_Release, ftf_GetIids, ftf_GetRuntimeClassName, ftf_GetTrustLevel, ftf_ActivateInstance };
DEFINE_IINSPECTABLE( ftf_cf, IFrameworkTemplateFactory, struct ft_factory, IActivationFactory_iface )
static HRESULT WINAPI ftf_cf_CreateInstance( IFrameworkTemplateFactory *i, IInspectable *outer, IInspectable **inner, IFrameworkTemplate **out )
{
    struct xaml_template *t = create_template_obj( XAML_CLASS_FRAMEWORK_TEMPLATE, RuntimeClass_Windows_UI_Xaml_FrameworkTemplate, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->IFrameworkTemplate_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IFrameworkTemplate_iface;
    return S_OK;
}
static const IFrameworkTemplateFactoryVtbl ftf_cf_vtbl = { ftf_cf_QueryInterface, ftf_cf_AddRef, ftf_cf_Release, ftf_cf_GetIids, ftf_cf_GetRuntimeClassName, ftf_cf_GetTrustLevel, ftf_cf_CreateInstance };
static struct ft_factory ftf_inst = { { &ftf_vtbl }, { &ftf_cf_vtbl } };
IActivationFactory *framework_template_factory = &ftf_inst.IActivationFactory_iface;

/* DataTemplate Factory */
struct dt_tmpl_factory
{
    IActivationFactory IActivationFactory_iface;
    IDataTemplateFactory IDataTemplateFactory_iface;
    IDataTemplateStatics2 IDataTemplateStatics2_iface;
};
static inline struct dt_tmpl_factory *dtf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dt_tmpl_factory, IActivationFactory_iface ); }
static HRESULT WINAPI dtf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct dt_tmpl_factory *impl = dtf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateFactory )) { *o = &impl->IDataTemplateFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateStatics2 )) { *o = &impl->IDataTemplateStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dtf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI dtf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI dtf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dtf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI dtf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dtf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_template *t = create_template_obj( XAML_CLASS_DATA_TEMPLATE, RuntimeClass_Windows_UI_Xaml_DataTemplate, NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->IDataTemplate_iface;
    return S_OK;
}
static const IActivationFactoryVtbl dtf_vtbl = { dtf_QI, dtf_AddRef, dtf_Release, dtf_GetIids, dtf_GetRuntimeClassName, dtf_GetTrustLevel, dtf_ActivateInstance };
DEFINE_IINSPECTABLE( dtf_cf, IDataTemplateFactory, struct dt_tmpl_factory, IActivationFactory_iface )
static HRESULT WINAPI dtf_cf_CreateInstance( IDataTemplateFactory *i, IInspectable *outer, IInspectable **inner, IDataTemplate **out )
{
    struct xaml_template *t = create_template_obj( XAML_CLASS_DATA_TEMPLATE, RuntimeClass_Windows_UI_Xaml_DataTemplate, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->IDataTemplate_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IDataTemplate_iface;
    return S_OK;
}
static const IDataTemplateFactoryVtbl dtf_cf_vtbl = { dtf_cf_QueryInterface, dtf_cf_AddRef, dtf_cf_Release, dtf_cf_GetIids, dtf_cf_GetRuntimeClassName, dtf_cf_GetTrustLevel, dtf_cf_CreateInstance };

DEFINE_IINSPECTABLE( dtf_st2, IDataTemplateStatics2, struct dt_tmpl_factory, IActivationFactory_iface )
static HRESULT WINAPI dtf_st2_get_ExtensionInstanceProperty( IDataTemplateStatics2 *i, IDependencyProperty **v )
{
    struct xaml_dp *dp = xaml_dp_find_by_name( L"Windows.UI.Xaml.DataTemplate", L"ExtensionInstance" );
    if (!v) return E_POINTER;
    if (!dp)
    {
        TypeName pt = { NULL, TypeKind_Metadata }, ot = { NULL, TypeKind_Metadata };
        WindowsCreateString( L"Windows.UI.Xaml.DataTemplate", 28, &ot.Name );
        dp = xaml_dp_register_internal( XAML_DP_NONE, L"ExtensionInstance",
                                        L"Windows.UI.Xaml.DataTemplate", pt, ot, NULL, NULL, TRUE );
        if (ot.Name) WindowsDeleteString( ot.Name );
    }
    *v = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*v) IDependencyProperty_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI dtf_st2_GetExtensionInstance( IDataTemplateStatics2 *i, IFrameworkElement *elem, IDataTemplateExtension **res )
{
    struct xaml_object *o;
    if (!res) return E_POINTER;
    *res = NULL;
    if (!elem) return S_OK;
    o = xaml_object_from_inspectable( (IInspectable *)elem );
    if (o && o->data_template_extension)
    {
        *res = o->data_template_extension;
        IDataTemplateExtension_AddRef( *res );
    }
    return S_OK;
}
static HRESULT WINAPI dtf_st2_SetExtensionInstance( IDataTemplateStatics2 *i, IFrameworkElement *elem, IDataTemplateExtension *val )
{
    struct xaml_object *o;
    if (!elem) return S_OK;
    o = xaml_object_from_inspectable( (IInspectable *)elem );
    if (o)
    {
        if (o->data_template_extension) IDataTemplateExtension_Release( o->data_template_extension );
        o->data_template_extension = val;
        if (val) IDataTemplateExtension_AddRef( val );
    }
    return S_OK;
}
static const IDataTemplateStatics2Vtbl dtf_st2_vtbl =
{
    dtf_st2_QueryInterface, dtf_st2_AddRef, dtf_st2_Release,
    dtf_st2_GetIids, dtf_st2_GetRuntimeClassName, dtf_st2_GetTrustLevel,
    dtf_st2_get_ExtensionInstanceProperty, dtf_st2_GetExtensionInstance, dtf_st2_SetExtensionInstance
};
static struct dt_tmpl_factory dtf_inst = { { &dtf_vtbl }, { &dtf_cf_vtbl }, { &dtf_st2_vtbl } };
IActivationFactory *data_template_factory = &dtf_inst.IActivationFactory_iface;

/* ControlTemplate Factory */
static HRESULT WINAPI ctf_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ctf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI ctf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI ctf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ctf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI ctf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ctf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_template *t = create_template_obj( XAML_CLASS_CONTROL_TEMPLATE, RuntimeClass_Windows_UI_Xaml_Controls_ControlTemplate, NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->IControlTemplate_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ctf_vtbl = { ctf_QI, ctf_AddRef, ctf_Release, ctf_GetIids, ctf_GetRuntimeClassName, ctf_GetTrustLevel, ctf_ActivateInstance };
static IActivationFactory ctf_inst = { &ctf_vtbl };
IActivationFactory *control_template_factory = &ctf_inst;

/* DataTemplateKey */
struct xaml_dtk { IInspectable inner; IDataTemplateKey IDataTemplateKey_iface; IInspectable *outer; LONG ref; IInspectable *data_type; };
static inline struct xaml_dtk *dtk_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_dtk, inner ); }
static HRESULT WINAPI dtk_in_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_dtk *impl = dtk_from_inner( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &impl->inner; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateKey )) { *o = &impl->IDataTemplateKey_iface; IInspectable_AddRef( impl->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dtk_in_AddRef( IInspectable *i ) { return InterlockedIncrement( &dtk_from_inner( i )->ref ); }
static ULONG WINAPI dtk_in_Release( IInspectable *i )
{
    struct xaml_dtk *impl = dtk_from_inner( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->data_type) IInspectable_Release( impl->data_type ); free( impl ); }
    return ref;
}
static HRESULT WINAPI dtk_in_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dtk_in_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DataTemplateKey, wcslen( RuntimeClass_Windows_UI_Xaml_DataTemplateKey ), n ); }
static HRESULT WINAPI dtk_in_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl dtk_in_vtbl = { dtk_in_QI, dtk_in_AddRef, dtk_in_Release, dtk_in_GetIids, dtk_in_GetRuntimeClassName, dtk_in_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( dtk, IDataTemplateKey, struct xaml_dtk, impl )
static HRESULT WINAPI dtk_get_DataType( IDataTemplateKey *i, IInspectable **v )
{ struct xaml_dtk *impl = impl_from_IDataTemplateKey( i ); *v = impl->data_type; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI dtk_put_DataType( IDataTemplateKey *i, IInspectable *v )
{ struct xaml_dtk *impl = impl_from_IDataTemplateKey( i ); if (impl->data_type) IInspectable_Release( impl->data_type ); impl->data_type = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static const IDataTemplateKeyVtbl dtk_vtbl = { dtk_QueryInterface, dtk_AddRef, dtk_Release, dtk_GetIids, dtk_GetRuntimeClassName, dtk_GetTrustLevel, dtk_get_DataType, dtk_put_DataType };

struct dtk_factory { IActivationFactory IActivationFactory_iface; IDataTemplateKeyFactory IDataTemplateKeyFactory_iface; };
static inline struct dtk_factory *dtkf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct dtk_factory, IActivationFactory_iface ); }
static HRESULT WINAPI dtkf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct dtk_factory *impl = dtkf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDataTemplateKeyFactory )) { *o = &impl->IDataTemplateKeyFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI dtkf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI dtkf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI dtkf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dtkf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI dtkf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dtkf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IDataTemplateKey *k = NULL;
    HRESULT hr = IDataTemplateKeyFactory_CreateInstance( &dtkf_from_af( i )->IDataTemplateKeyFactory_iface, NULL, NULL, &k );
    if (SUCCEEDED(hr)) *o = (IInspectable *)k;
    return hr;
}
static const IActivationFactoryVtbl dtkf_vtbl = { dtkf_QI, dtkf_AddRef, dtkf_Release, dtkf_GetIids, dtkf_GetRuntimeClassName, dtkf_GetTrustLevel, dtkf_ActivateInstance };
DEFINE_IINSPECTABLE( dtkf_cf, IDataTemplateKeyFactory, struct dtk_factory, IActivationFactory_iface )
static HRESULT dtk_create( IInspectable *dt, IInspectable *outer, IInspectable **inner, IDataTemplateKey **out )
{
    struct xaml_dtk *k = calloc( 1, sizeof(*k) );
    if (!k) return E_OUTOFMEMORY;
    k->inner.lpVtbl = &dtk_in_vtbl;
    k->IDataTemplateKey_iface.lpVtbl = &dtk_vtbl;
    k->outer = outer ? outer : &k->inner;
    k->ref = 1;
    if (dt) { k->data_type = dt; IInspectable_AddRef( dt ); }
    if (inner) { *inner = &k->inner; *out = &k->IDataTemplateKey_iface; IInspectable_AddRef( k->outer ); }
    else *out = &k->IDataTemplateKey_iface;
    return S_OK;
}
static HRESULT WINAPI dtkf_CreateInstance( IDataTemplateKeyFactory *i, IInspectable *o, IInspectable **in, IDataTemplateKey **out )
{ return dtk_create( NULL, o, in, out ); }
static HRESULT WINAPI dtkf_CreateWithType( IDataTemplateKeyFactory *i, IInspectable *dt, IInspectable *o, IInspectable **in, IDataTemplateKey **out )
{ return dtk_create( dt, o, in, out ); }
static const IDataTemplateKeyFactoryVtbl dtkf_cf_vtbl = { dtkf_cf_QueryInterface, dtkf_cf_AddRef, dtkf_cf_Release, dtkf_cf_GetIids, dtkf_cf_GetRuntimeClassName, dtkf_cf_GetTrustLevel, dtkf_CreateInstance, dtkf_CreateWithType };
static struct dtk_factory dtkf_inst = { { &dtkf_vtbl }, { &dtkf_cf_vtbl } };
IActivationFactory *data_template_key_factory = &dtkf_inst.IActivationFactory_iface;

/* ============================================================================
 * VisualState, VisualStateGroup, VisualTransition, VisualStateManager,
 * StateTriggerBase, StateTrigger, AdaptiveTrigger, MarkupExtension,
 * ColorPaletteResources
 * ============================================================================ */
#define DEFINE_RES_COM_VECTOR( pfx, item_iface, vec_iface, vv_iface, iter_iface, itor_iface, cls_str ) \
struct pfx##_vec { vec_iface IVector_iface; iter_iface IIterable_iface; LONG ref; item_iface **items; UINT32 count; UINT32 cap; }; \
struct pfx##_itor { itor_iface IIterator_iface; LONG ref; struct pfx##_vec *vec; UINT32 pos; }; \
static inline struct pfx##_vec *pfx##_from_v( vec_iface *i ) { return CONTAINING_RECORD( i, struct pfx##_vec, IVector_iface ); } \
static inline struct pfx##_itor *pfx##_from_itor( itor_iface *i ) { return CONTAINING_RECORD( i, struct pfx##_itor, IIterator_iface ); } \
static HRESULT WINAPI pfx##_itor_QI( itor_iface *i, REFIID r, void **o ) { \
    if (!o) return E_POINTER; \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##itor_iface )) \
    { *o = i; InterlockedIncrement( &pfx##_from_itor( i )->ref ); return S_OK; } \
    *o = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_itor_AddRef( itor_iface *i ) { return InterlockedIncrement( &pfx##_from_itor( i )->ref ); } \
static ULONG WINAPI pfx##_itor_Release( itor_iface *i ) { \
    struct pfx##_itor *it = pfx##_from_itor( i ); ULONG ref = InterlockedDecrement( &it->ref ); \
    if (!ref) { vec_iface##_Release( &it->vec->IVector_iface ); free( it ); } return ref; \
} \
static HRESULT WINAPI pfx##_itor_GetIids( itor_iface *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; } \
static HRESULT WINAPI pfx##_itor_GetRCN( itor_iface *i, HSTRING *n ) { *n = NULL; return E_NOTIMPL; } \
static HRESULT WINAPI pfx##_itor_GetTL( itor_iface *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_itor_get_Current( itor_iface *i, item_iface **v ) { \
    struct pfx##_itor *it = pfx##_from_itor( i ); if (!v) return E_POINTER; \
    if (it->pos >= it->vec->count) return E_BOUNDS; \
    *v = it->vec->items[it->pos]; if (*v) item_iface##_AddRef( *v ); return S_OK; \
} \
static HRESULT WINAPI pfx##_itor_get_HasCurrent( itor_iface *i, boolean *v ) { \
    struct pfx##_itor *it = pfx##_from_itor( i ); if (!v) return E_POINTER; \
    *v = (it->pos < it->vec->count); return S_OK; \
} \
static HRESULT WINAPI pfx##_itor_MoveNext( itor_iface *i, boolean *v ) { \
    struct pfx##_itor *it = pfx##_from_itor( i ); \
    if (it->pos < it->vec->count) it->pos++; \
    if (v) *v = (it->pos < it->vec->count); return S_OK; \
} \
static HRESULT WINAPI pfx##_itor_GetMany( itor_iface *i, UINT32 cap, item_iface **out, UINT32 *actual ) { \
    struct pfx##_itor *it = pfx##_from_itor( i ); UINT32 k = 0; \
    while (it->pos < it->vec->count && k < cap) { out[k] = it->vec->items[it->pos++]; if (out[k]) item_iface##_AddRef( out[k] ); k++; } \
    *actual = k; return S_OK; \
} \
static const itor_iface##Vtbl pfx##_itor_vtbl = { \
    pfx##_itor_QI, pfx##_itor_AddRef, pfx##_itor_Release, pfx##_itor_GetIids, pfx##_itor_GetRCN, pfx##_itor_GetTL, \
    pfx##_itor_get_Current, pfx##_itor_get_HasCurrent, pfx##_itor_MoveNext, pfx##_itor_GetMany }; \
static HRESULT WINAPI pfx##_QI( vec_iface *i, REFIID r, void **o ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); if (!o) return E_POINTER; \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; } \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##vec_iface )) \
    { *o = &impl->IVector_iface; InterlockedIncrement( &impl->ref ); return S_OK; } \
    if (IsEqualGUID( r, &IID_##iter_iface )) \
    { *o = &impl->IIterable_iface; InterlockedIncrement( &impl->ref ); return S_OK; } \
    *o = NULL; return E_NOINTERFACE; \
} \
static ULONG WINAPI pfx##_AddRef( vec_iface *i ) { return InterlockedIncrement( &pfx##_from_v( i )->ref ); } \
static ULONG WINAPI pfx##_Release( vec_iface *i ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); ULONG ref = InterlockedDecrement( &impl->ref ); \
    if (!ref) { UINT32 k; for (k = 0; k < impl->count; k++) if (impl->items[k]) item_iface##_Release( impl->items[k] ); free( impl->items ); free( impl ); } \
    return ref; \
} \
static HRESULT WINAPI pfx##_GetIids( vec_iface *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; } \
static HRESULT WINAPI pfx##_GetRCN( vec_iface *i, HSTRING *n ) { return WindowsCreateString( cls_str, wcslen( cls_str ), n ); } \
static HRESULT WINAPI pfx##_GetTL( vec_iface *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; } \
static HRESULT WINAPI pfx##_GetAt( vec_iface *i, UINT32 idx, item_iface **v ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); if (!v) return E_POINTER; \
    if (idx >= impl->count) return E_BOUNDS; \
    *v = impl->items[idx]; if (*v) item_iface##_AddRef( *v ); return S_OK; \
} \
static HRESULT WINAPI pfx##_get_Size( vec_iface *i, UINT32 *sz ) { *sz = pfx##_from_v( i )->count; return S_OK; } \
static HRESULT WINAPI pfx##_GetView( vec_iface *i, vv_iface **v ) { if (v) *v = NULL; return E_NOTIMPL; } \
static HRESULT WINAPI pfx##_IndexOf( vec_iface *i, item_iface *val, UINT32 *idx, boolean *found ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); UINT32 k; *idx = 0; *found = FALSE; \
    for (k = 0; k < impl->count; k++) if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; } \
    return S_OK; \
} \
static HRESULT WINAPI pfx##_SetAt( vec_iface *i, UINT32 idx, item_iface *val ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); if (idx >= impl->count) return E_BOUNDS; \
    if (impl->items[idx]) item_iface##_Release( impl->items[idx] ); \
    impl->items[idx] = val; if (val) item_iface##_AddRef( val ); return S_OK; \
} \
static HRESULT WINAPI pfx##_InsertAt( vec_iface *i, UINT32 idx, item_iface *val ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); if (idx > impl->count) return E_BOUNDS; \
    if (impl->count >= impl->cap) { \
        UINT32 nc = impl->cap ? impl->cap * 2 : 8; \
        item_iface **ni = realloc( impl->items, nc * sizeof(*ni) ); \
        if (!ni) return E_OUTOFMEMORY; impl->items = ni; impl->cap = nc; \
    } \
    if (idx < impl->count) memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) ); \
    impl->items[idx] = val; if (val) item_iface##_AddRef( val ); impl->count++; return S_OK; \
} \
static HRESULT WINAPI pfx##_RemoveAt( vec_iface *i, UINT32 idx ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); if (idx >= impl->count) return E_BOUNDS; \
    if (impl->items[idx]) item_iface##_Release( impl->items[idx] ); \
    if (idx + 1 < impl->count) memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) ); \
    impl->count--; return S_OK; \
} \
static HRESULT WINAPI pfx##_Append( vec_iface *i, item_iface *val ) { return pfx##_InsertAt( i, pfx##_from_v( i )->count, val ); } \
static HRESULT WINAPI pfx##_RemoveAtEnd( vec_iface *i ) { struct pfx##_vec *impl = pfx##_from_v( i ); return impl->count ? pfx##_RemoveAt( i, impl->count - 1 ) : E_BOUNDS; } \
static HRESULT WINAPI pfx##_Clear( vec_iface *i ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); UINT32 k; \
    for (k = 0; k < impl->count; k++) if (impl->items[k]) item_iface##_Release( impl->items[k] ); \
    impl->count = 0; return S_OK; \
} \
static HRESULT WINAPI pfx##_GetMany( vec_iface *i, UINT32 start, UINT32 cap, item_iface **out, UINT32 *actual ) { \
    struct pfx##_vec *impl = pfx##_from_v( i ); UINT32 k = 0; \
    while (start + k < impl->count && k < cap) { out[k] = impl->items[start + k]; if (out[k]) item_iface##_AddRef( out[k] ); k++; } \
    *actual = k; return S_OK; \
} \
static HRESULT WINAPI pfx##_ReplaceAll( vec_iface *i, UINT32 c, item_iface **vals ) { \
    UINT32 k; pfx##_Clear( i ); for (k = 0; k < c; k++) pfx##_Append( i, vals[k] ); return S_OK; \
} \
static const vec_iface##Vtbl pfx##_vtbl = { \
    pfx##_QI, pfx##_AddRef, pfx##_Release, pfx##_GetIids, pfx##_GetRCN, pfx##_GetTL, \
    pfx##_GetAt, pfx##_get_Size, pfx##_GetView, pfx##_IndexOf, pfx##_SetAt, pfx##_InsertAt, pfx##_RemoveAt, \
    pfx##_Append, pfx##_RemoveAtEnd, pfx##_Clear, pfx##_GetMany, pfx##_ReplaceAll }; \
DEFINE_IINSPECTABLE_( pfx##_it, iter_iface, struct pfx##_vec, pfx##_it_from, IIterable_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_it_First( iter_iface *i, itor_iface **out ) { \
    struct pfx##_vec *vec = pfx##_it_from( i ); struct pfx##_itor *it = calloc( 1, sizeof(*it) ); \
    if (!it) return E_OUTOFMEMORY; it->IIterator_iface.lpVtbl = &pfx##_itor_vtbl; it->ref = 1; \
    it->vec = vec; InterlockedIncrement( &vec->ref ); *out = &it->IIterator_iface; return S_OK; \
} \
static const iter_iface##Vtbl pfx##_it_vtbl = { \
    pfx##_it_QueryInterface, pfx##_it_AddRef, pfx##_it_Release, pfx##_it_GetIids, pfx##_it_GetRuntimeClassName, pfx##_it_GetTrustLevel, pfx##_it_First }; \
static HRESULT pfx##_create( vec_iface **out ) { \
    struct pfx##_vec *v = calloc( 1, sizeof(*v) ); if (!v) return E_OUTOFMEMORY; \
    v->IVector_iface.lpVtbl = &pfx##_vtbl; v->IIterable_iface.lpVtbl = &pfx##_it_vtbl; v->ref = 1; \
    *out = &v->IVector_iface; return S_OK; \
}

DEFINE_RES_COM_VECTOR( vsgvec, IVisualStateGroup, IVector_VisualStateGroup, IVectorView_VisualStateGroup,
                       IIterable_VisualStateGroup, IIterator_VisualStateGroup,
                       L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.VisualStateGroup>" )
DEFINE_RES_COM_VECTOR( vsvec, IVisualState, IVector_VisualState, IVectorView_VisualState,
                       IIterable_VisualState, IIterator_VisualState,
                       L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.VisualState>" )
DEFINE_RES_COM_VECTOR( stvec, IStateTriggerBase, IVector_StateTriggerBase, IVectorView_StateTriggerBase,
                       IIterable_StateTriggerBase, IIterator_StateTriggerBase,
                       L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.StateTriggerBase>" )
DEFINE_RES_COM_VECTOR( vtvec, IVisualTransition, IVector_VisualTransition, IVectorView_VisualTransition,
                       IIterable_VisualTransition, IIterator_VisualTransition,
                       L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.VisualTransition>" )

HRESULT xaml_vsg_vector_create( IVector_VisualStateGroup **out )
{
    return vsgvec_create( out );
}

struct xaml_visual_state
{
    struct xaml_object obj;
    IVisualState IVisualState_iface;
    IVisualState2 IVisualState2_iface;
    HSTRING name;
    IStoryboard *storyboard;
    struct xaml_setter_collection *setters;
    IVector_StateTriggerBase *triggers;
};
static HRESULT vs_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_visual_state *v = CONTAINING_RECORD( o, struct xaml_visual_state, obj );
    if (IsEqualGUID( r, &IID_IVisualState ))  { *out = &v->IVisualState_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualState2 )) { *out = &v->IVisualState2_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void vs_destroy( struct xaml_object *o )
{
    struct xaml_visual_state *v = CONTAINING_RECORD( o, struct xaml_visual_state, obj );
    if (v->name) WindowsDeleteString( v->name );
    if (v->storyboard) IStoryboard_Release( v->storyboard );
    if (v->setters) ISetterBaseCollection_Release( &v->setters->ISetterBaseCollection_iface );
    if (v->triggers) IVector_StateTriggerBase_Release( v->triggers );
}
static HRESULT vs_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_visual_state *v = CONTAINING_RECORD( o, struct xaml_visual_state, obj );
    if (!wcscmp( name, L"Name" ) && val)
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            if (v->name) WindowsDeleteString( v->name );
            v->name = s;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Storyboard" ) && val)
    {
        IStoryboard *sb = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStoryboard, (void **)&sb )))
        {
            if (v->storyboard) IStoryboard_Release( v->storyboard );
            v->storyboard = sb;
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT vs_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_visual_state *v = CONTAINING_RECORD( o, struct xaml_visual_state, obj );
    if (!wcscmp( name, L"Setters" ) && v->setters)
    {
        *val = (IInspectable *)&v->setters->ISetterBaseCollection_iface;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"StateTriggers" ) && v->triggers)
    {
        *val = (IInspectable *)v->triggers;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"Storyboard" ))
    {
        *val = (IInspectable *)v->storyboard;
        if (*val) IInspectable_AddRef( *val );
        return S_OK;
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks vs_hooks = { &xaml_dependency_object_hooks, vs_qi, vs_destroy, NULL, NULL, NULL, NULL, NULL, NULL, vs_set_prop, vs_get_prop };
DEFINE_XAML_IINSPECTABLE( vs, IVisualState, struct xaml_visual_state, &impl->obj )
static HRESULT WINAPI vs_get_Name( IVisualState *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IVisualState( i )->name, v ); }
static HRESULT WINAPI vs_get_Storyboard( IVisualState *i, IStoryboard **v )
{ struct xaml_visual_state *s = impl_from_IVisualState( i ); *v = s->storyboard; if (*v) IStoryboard_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vs_put_Storyboard( IVisualState *i, IStoryboard *v )
{ struct xaml_visual_state *s = impl_from_IVisualState( i ); if (s->storyboard) IStoryboard_Release( s->storyboard ); s->storyboard = v; if (v) IStoryboard_AddRef( v ); return S_OK; }
static const IVisualStateVtbl vs_vtbl = { vs_QueryInterface, vs_AddRef, vs_Release, vs_GetIids, vs_GetRuntimeClassName, vs_GetTrustLevel, vs_get_Name, vs_get_Storyboard, vs_put_Storyboard };

DEFINE_XAML_IINSPECTABLE( vs2, IVisualState2, struct xaml_visual_state, &impl->obj )
static HRESULT WINAPI vs2_get_Setters( IVisualState2 *i, ISetterBaseCollection **v )
{ struct xaml_visual_state *s = impl_from_IVisualState2( i ); *v = &s->setters->ISetterBaseCollection_iface; ISetterBaseCollection_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vs2_get_StateTriggers( IVisualState2 *i, IVector_StateTriggerBase **v )
{ struct xaml_visual_state *s = impl_from_IVisualState2( i ); *v = s->triggers; if (*v) IVector_StateTriggerBase_AddRef( *v ); return S_OK; }
static const IVisualState2Vtbl vs2_vtbl = { vs2_QueryInterface, vs2_AddRef, vs2_Release, vs2_GetIids, vs2_GetRuntimeClassName, vs2_GetTrustLevel, vs2_get_Setters, vs2_get_StateTriggers };

static HRESULT WINAPI vsf_QI( IActivationFactory *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI vsf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI vsf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI vsf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI vsf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI vsf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI vsf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_visual_state *v = calloc( 1, sizeof(*v) );
    if (!v) return E_OUTOFMEMORY;
    xaml_object_init( &v->obj, XAML_CLASS_VISUAL_STATE, RuntimeClass_Windows_UI_Xaml_VisualState, &vs_hooks, NULL );
    v->IVisualState_iface.lpVtbl = &vs_vtbl;
    v->IVisualState2_iface.lpVtbl = &vs2_vtbl;
    v->setters = create_setter_collection();
    stvec_create( &v->triggers );
    *o = (IInspectable *)&v->IVisualState_iface;
    return S_OK;
}
static const IActivationFactoryVtbl vsf_vtbl = { vsf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, vsf_ActivateInstance };
static IActivationFactory vsf_inst = { &vsf_vtbl };
IActivationFactory *visual_state_factory = &vsf_inst;

struct xaml_vsg_saved_prop
{
    IInspectable *target;
    WCHAR *owner_type; /* NULL for non-attached */
    WCHAR *prop_name;
    IInspectable *prev_val;
    BOOL had_prev;
};

/* VisualStateGroup */
struct xaml_vsg
{
    struct xaml_object obj;
    IVisualStateGroup IVisualStateGroup_iface;
    HSTRING name;
    IVisualState *current_state;
    IVector_VisualState *states;
    IVector_VisualTransition *transitions;
    struct xaml_event_list ev_changed;
    struct xaml_event_list ev_changing;
    struct xaml_vsg_saved_prop *saved_props;
    UINT32 saved_count;
    UINT32 saved_cap;
};
static void vsg_clear_saved_props( struct xaml_vsg *g )
{
    UINT32 i;
    for (i = 0; i < g->saved_count; i++)
    {
        if (g->saved_props[i].target) IInspectable_Release( g->saved_props[i].target );
        if (g->saved_props[i].prev_val) IInspectable_Release( g->saved_props[i].prev_val );
        free( g->saved_props[i].owner_type );
        free( g->saved_props[i].prop_name );
    }
    free( g->saved_props );
    g->saved_props = NULL;
    g->saved_count = 0;
    g->saved_cap = 0;
}
static HRESULT vsg_qi( struct xaml_object *o, REFIID r, void **out )
{ if (IsEqualGUID( r, &IID_IVisualStateGroup )) { *out = &CONTAINING_RECORD( o, struct xaml_vsg, obj )->IVisualStateGroup_iface; return S_OK; } return E_NOINTERFACE; }
static void vsg_destroy( struct xaml_object *o )
{
    struct xaml_vsg *g = CONTAINING_RECORD( o, struct xaml_vsg, obj );
    vsg_clear_saved_props( g );
    if (g->name) WindowsDeleteString( g->name );
    if (g->current_state) IVisualState_Release( g->current_state );
    if (g->states) IVector_VisualState_Release( g->states );
    if (g->transitions) IVector_VisualTransition_Release( g->transitions );
    xaml_event_list_destroy( &g->ev_changed );
    xaml_event_list_destroy( &g->ev_changing );
}
static HRESULT vsg_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_vsg *g = CONTAINING_RECORD( o, struct xaml_vsg, obj );
    if (!wcscmp( name, L"Name" ) && val)
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            if (g->name) WindowsDeleteString( g->name );
            g->name = s;
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT vsg_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_vsg *g = CONTAINING_RECORD( o, struct xaml_vsg, obj );
    if (!wcscmp( name, L"States" ) && g->states)
    {
        *val = (IInspectable *)g->states;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"Transitions" ) && g->transitions)
    {
        *val = (IInspectable *)g->transitions;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks vsg_hooks = { &xaml_dependency_object_hooks, vsg_qi, vsg_destroy, NULL, NULL, NULL, NULL, NULL, NULL, vsg_set_prop, vsg_get_prop };
DEFINE_XAML_IINSPECTABLE( vsg, IVisualStateGroup, struct xaml_vsg, &impl->obj )
static HRESULT WINAPI vsg_get_Name( IVisualStateGroup *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IVisualStateGroup( i )->name, v ); }
static HRESULT WINAPI vsg_get_Transitions( IVisualStateGroup *i, IVector_VisualTransition **v )
{ struct xaml_vsg *g = impl_from_IVisualStateGroup( i ); *v = g->transitions; if (*v) IVector_VisualTransition_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vsg_get_States( IVisualStateGroup *i, IVector_VisualState **v )
{ struct xaml_vsg *g = impl_from_IVisualStateGroup( i ); *v = g->states; if (*v) IVector_VisualState_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vsg_get_CurrentState( IVisualStateGroup *i, IVisualState **v )
{ struct xaml_vsg *g = impl_from_IVisualStateGroup( i ); *v = g->current_state; if (*v) IVisualState_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vsg_add_CurrentStateChanged( IVisualStateGroup *i, IVisualStateChangedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IVisualStateGroup( i )->ev_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI vsg_remove_CurrentStateChanged( IVisualStateGroup *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IVisualStateGroup( i )->ev_changed, t ); }
static HRESULT WINAPI vsg_add_CurrentStateChanging( IVisualStateGroup *i, IVisualStateChangedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IVisualStateGroup( i )->ev_changing, (IUnknown *)h, t ); }
static HRESULT WINAPI vsg_remove_CurrentStateChanging( IVisualStateGroup *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IVisualStateGroup( i )->ev_changing, t ); }
static const IVisualStateGroupVtbl vsg_vtbl =
{ vsg_QueryInterface, vsg_AddRef, vsg_Release, vsg_GetIids, vsg_GetRuntimeClassName, vsg_GetTrustLevel, vsg_get_Name, vsg_get_Transitions, vsg_get_States, vsg_get_CurrentState, vsg_add_CurrentStateChanged, vsg_remove_CurrentStateChanged, vsg_add_CurrentStateChanging, vsg_remove_CurrentStateChanging };

static HRESULT WINAPI vsgf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_vsg *g = calloc( 1, sizeof(*g) );
    if (!g) return E_OUTOFMEMORY;
    xaml_object_init( &g->obj, XAML_CLASS_VISUAL_STATE_GROUP, RuntimeClass_Windows_UI_Xaml_VisualStateGroup, &vsg_hooks, NULL );
    g->IVisualStateGroup_iface.lpVtbl = &vsg_vtbl;
    vsvec_create( &g->states );
    vtvec_create( &g->transitions );
    xaml_event_list_init( &g->ev_changed );
    xaml_event_list_init( &g->ev_changing );
    *o = (IInspectable *)&g->IVisualStateGroup_iface;
    return S_OK;
}
static const IActivationFactoryVtbl vsgf_vtbl = { vsf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, vsgf_ActivateInstance };
static IActivationFactory vsgf_inst = { &vsgf_vtbl };
IActivationFactory *visual_state_group_factory = &vsgf_inst;

/* VisualTransition */
struct xaml_vt
{
    struct xaml_object obj;
    IVisualTransition IVisualTransition_iface;
    Duration gen_duration;
    IEasingFunctionBase *easing;
    HSTRING to;
    HSTRING from;
    IStoryboard *storyboard;
};
static HRESULT vt_qi( struct xaml_object *o, REFIID r, void **out )
{ if (IsEqualGUID( r, &IID_IVisualTransition )) { *out = &CONTAINING_RECORD( o, struct xaml_vt, obj )->IVisualTransition_iface; return S_OK; } return E_NOINTERFACE; }
static void vt_destroy( struct xaml_object *o )
{
    struct xaml_vt *t = CONTAINING_RECORD( o, struct xaml_vt, obj );
    if (t->easing) IEasingFunctionBase_Release( t->easing );
    if (t->to) WindowsDeleteString( t->to );
    if (t->from) WindowsDeleteString( t->from );
    if (t->storyboard) IStoryboard_Release( t->storyboard );
}
static const struct xaml_vtable_hooks vt_hooks = { &xaml_dependency_object_hooks, vt_qi, vt_destroy };
DEFINE_XAML_IINSPECTABLE( vt, IVisualTransition, struct xaml_vt, &impl->obj )
static HRESULT WINAPI vt_get_GenDur( IVisualTransition *i, Duration *v ) { *v = impl_from_IVisualTransition( i )->gen_duration; return S_OK; }
static HRESULT WINAPI vt_put_GenDur( IVisualTransition *i, Duration v ) { impl_from_IVisualTransition( i )->gen_duration = v; return S_OK; }
static HRESULT WINAPI vt_get_Easing( IVisualTransition *i, IEasingFunctionBase **v ) { struct xaml_vt *t = impl_from_IVisualTransition( i ); *v = t->easing; if (*v) IEasingFunctionBase_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vt_put_Easing( IVisualTransition *i, IEasingFunctionBase *v ) { struct xaml_vt *t = impl_from_IVisualTransition( i ); if (t->easing) IEasingFunctionBase_Release( t->easing ); t->easing = v; if (v) IEasingFunctionBase_AddRef( v ); return S_OK; }
static HRESULT WINAPI vt_get_To( IVisualTransition *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IVisualTransition( i )->to, v ); }
static HRESULT WINAPI vt_put_To( IVisualTransition *i, HSTRING v ) { struct xaml_vt *t = impl_from_IVisualTransition( i ); if (t->to) WindowsDeleteString( t->to ); t->to = NULL; return v ? WindowsDuplicateString( v, &t->to ) : S_OK; }
static HRESULT WINAPI vt_get_From( IVisualTransition *i, HSTRING *v ) { return WindowsDuplicateString( impl_from_IVisualTransition( i )->from, v ); }
static HRESULT WINAPI vt_put_From( IVisualTransition *i, HSTRING v ) { struct xaml_vt *t = impl_from_IVisualTransition( i ); if (t->from) WindowsDeleteString( t->from ); t->from = NULL; return v ? WindowsDuplicateString( v, &t->from ) : S_OK; }
static HRESULT WINAPI vt_get_Storyboard( IVisualTransition *i, IStoryboard **v ) { struct xaml_vt *t = impl_from_IVisualTransition( i ); *v = t->storyboard; if (*v) IStoryboard_AddRef( *v ); return S_OK; }
static HRESULT WINAPI vt_put_Storyboard( IVisualTransition *i, IStoryboard *v ) { struct xaml_vt *t = impl_from_IVisualTransition( i ); if (t->storyboard) IStoryboard_Release( t->storyboard ); t->storyboard = v; if (v) IStoryboard_AddRef( v ); return S_OK; }
static const IVisualTransitionVtbl vt_vtbl = { vt_QueryInterface, vt_AddRef, vt_Release, vt_GetIids, vt_GetRuntimeClassName, vt_GetTrustLevel, vt_get_GenDur, vt_put_GenDur, vt_get_Easing, vt_put_Easing, vt_get_To, vt_put_To, vt_get_From, vt_put_From, vt_get_Storyboard, vt_put_Storyboard };

struct vt_factory { IActivationFactory IActivationFactory_iface; IVisualTransitionFactory IVisualTransitionFactory_iface; };
static inline struct vt_factory *vtf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct vt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI vtf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct vt_factory *impl = vtf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualTransitionFactory )) { *o = &impl->IVisualTransitionFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI vtf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_vt *t = calloc( 1, sizeof(*t) );
    if (!t) return E_OUTOFMEMORY;
    xaml_object_init( &t->obj, XAML_CLASS_VISUAL_TRANSITION, RuntimeClass_Windows_UI_Xaml_VisualTransition, &vt_hooks, NULL );
    t->IVisualTransition_iface.lpVtbl = &vt_vtbl;
    *o = (IInspectable *)&t->IVisualTransition_iface;
    return S_OK;
}
static const IActivationFactoryVtbl vtf_vtbl = { vtf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, vtf_ActivateInstance };
DEFINE_IINSPECTABLE( vtf_cf, IVisualTransitionFactory, struct vt_factory, IActivationFactory_iface )
static HRESULT WINAPI vtf_cf_CreateInstance( IVisualTransitionFactory *i, IInspectable *outer, IInspectable **inner, IVisualTransition **out )
{
    struct xaml_vt *t = calloc( 1, sizeof(*t) );
    if (!t) return E_OUTOFMEMORY;
    xaml_object_init( &t->obj, XAML_CLASS_VISUAL_TRANSITION, RuntimeClass_Windows_UI_Xaml_VisualTransition, &vt_hooks, outer );
    t->IVisualTransition_iface.lpVtbl = &vt_vtbl;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->IVisualTransition_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IVisualTransition_iface;
    return S_OK;
}
static const IVisualTransitionFactoryVtbl vtf_cf_vtbl = { vtf_cf_QueryInterface, vtf_cf_AddRef, vtf_cf_Release, vtf_cf_GetIids, vtf_cf_GetRuntimeClassName, vtf_cf_GetTrustLevel, vtf_cf_CreateInstance };
static struct vt_factory vtf_inst = { { &vtf_vtbl }, { &vtf_cf_vtbl } };
IActivationFactory *visual_transition_factory = &vtf_inst.IActivationFactory_iface;

/* VisualStateManager */
struct xaml_vsm
{
    struct xaml_object obj;
    IVisualStateManager IVisualStateManager_iface;
    IVisualStateManagerOverrides IVisualStateManagerOverrides_iface;
    IVisualStateManagerProtected IVisualStateManagerProtected_iface;
};
static HRESULT vsm_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_vsm *v = CONTAINING_RECORD( o, struct xaml_vsm, obj );
    if (IsEqualGUID( r, &IID_IVisualStateManager ))          { *out = &v->IVisualStateManager_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualStateManagerOverrides )) { *out = &v->IVisualStateManagerOverrides_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualStateManagerProtected )) { *out = &v->IVisualStateManagerProtected_iface; return S_OK; }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks vsm_hooks = { &xaml_dependency_object_hooks, vsm_qi };
DEFINE_XAML_IINSPECTABLE( vsm, IVisualStateManager, struct xaml_vsm, &impl->obj )
static const IVisualStateManagerVtbl vsm_vtbl = { vsm_QueryInterface, vsm_AddRef, vsm_Release, vsm_GetIids, vsm_GetRuntimeClassName, vsm_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( vsm_ov, IVisualStateManagerOverrides, struct xaml_vsm, &impl->obj )
static const WCHAR *vsm_resolve_attached_owner( const WCHAR *short_owner )
{
    if (!short_owner || !*short_owner) return NULL;
    if (wcschr( short_owner, '.' )) return short_owner;
    if (!wcscmp( short_owner, L"Grid" )) return RuntimeClass_Windows_UI_Xaml_Controls_Grid;
    if (!wcscmp( short_owner, L"Canvas" )) return RuntimeClass_Windows_UI_Xaml_Controls_Canvas;
    if (!wcscmp( short_owner, L"RelativePanel" )) return RuntimeClass_Windows_UI_Xaml_Controls_RelativePanel;
    if (!wcscmp( short_owner, L"ScrollViewer" )) return RuntimeClass_Windows_UI_Xaml_Controls_ScrollViewer;
    if (!wcscmp( short_owner, L"ToolTipService" )) return RuntimeClass_Windows_UI_Xaml_Controls_ToolTipService;
    return short_owner;
}

static void vsm_record_prev_value( struct xaml_vsg *vsg, IInspectable *target,
                                   const WCHAR *owner_type, const WCHAR *prop_name )
{
    struct xaml_vsg_saved_prop *sp;
    IInspectable *prev = NULL;
    BOOL had_prev = FALSE;
    UINT32 i;

    if (!vsg || !target || !prop_name || !*prop_name) return;
    /* Avoid duplicate save for the same target+prop within one state */
    for (i = 0; i < vsg->saved_count; i++)
    {
        if (vsg->saved_props[i].target == target && !wcscmp( vsg->saved_props[i].prop_name, prop_name ))
            return;
    }

    if (owner_type && *owner_type)
    {
        struct xaml_dp *dp = xaml_dp_find_by_name( owner_type, prop_name );
        if (dp)
        {
            struct xaml_object *tobj = xaml_object_from_inspectable( target );
            if (tobj)
            {
                struct xaml_dp_value_entry *de = find_dp_value_entry( tobj, dp );
                if (de && de->value)
                {
                    prev = de->value;
                    IInspectable_AddRef( prev );
                    had_prev = TRUE;
                }
            }
        }
    }
    else
    {
        if (SUCCEEDED(xaml_get_property_generic( target, prop_name, &prev )) && prev)
            had_prev = TRUE;
    }

    if (vsg->saved_count >= vsg->saved_cap)
    {
        UINT32 nc = vsg->saved_cap ? vsg->saved_cap * 2 : 8;
        struct xaml_vsg_saved_prop *na = realloc( vsg->saved_props, nc * sizeof(*na) );
        if (!na) { if (prev) IInspectable_Release( prev ); return; }
        vsg->saved_props = na;
        vsg->saved_cap = nc;
    }
    sp = &vsg->saved_props[vsg->saved_count++];
    sp->target = target;
    IInspectable_AddRef( target );
    sp->owner_type = owner_type ? wcsdup( owner_type ) : NULL;
    sp->prop_name = wcsdup( prop_name );
    sp->prev_val = prev;
    sp->had_prev = had_prev;
}

static void vsm_restore_saved_props( struct xaml_vsg *vsg )
{
    UINT32 i;
    if (!vsg || !vsg->saved_count) return;
    for (i = 0; i < vsg->saved_count; i++)
    {
        struct xaml_vsg_saved_prop *sp = &vsg->saved_props[i];
        if (!sp->target || !sp->prop_name) continue;
        if (sp->owner_type)
        {
            struct xaml_dp *dp = xaml_dp_find_by_name( sp->owner_type, sp->prop_name );
            struct xaml_object *tobj = xaml_object_from_inspectable( sp->target );
            if (dp && tobj)
            {
                if (sp->had_prev && sp->prev_val)
                    xaml_object_set_value( tobj, &dp->IDependencyProperty_iface, sp->prev_val );
                else
                    xaml_object_clear_value( tobj, &dp->IDependencyProperty_iface );
            }
        }
        else if (sp->had_prev && sp->prev_val)
        {
            xaml_set_property_generic( sp->target, sp->prop_name, sp->prev_val );
        }
    }
    vsg_clear_saved_props( vsg );
}

static void vsm_apply_setter_target( struct xaml_vsg *vsg, struct xaml_uielement *scope_root,
                                     const WCHAR *target_path, IInspectable *val )
{
    const WCHAR *dot;
    WCHAR elem_name[128], prop_name[128], owner_buf[128];
    const WCHAR *attached_owner = NULL;
    IInspectable *target = NULL;
    size_t elen;

    if (!scope_root || !target_path || !*target_path || !val) return;
    dot = wcschr( target_path, '.' );
    if (!dot || dot == target_path || !dot[1]) return;

    elen = (size_t)(dot - target_path);
    if (elen >= ARRAY_SIZE( elem_name )) elen = ARRAY_SIZE( elem_name ) - 1;
    memcpy( elem_name, target_path, elen * sizeof(WCHAR) );
    elem_name[elen] = 0;

    owner_buf[0] = 0;
    if (dot[1] == '(')
    {
        /* Attached property syntax: Element.(Grid.Row) or Element.(Owner.Prop) */
        const WCHAR *inner = dot + 2;
        const WCHAR *close = wcschr( inner, ')' );
        const WCHAR *pdot = wcschr( inner, '.' );
        if (pdot && (!close || pdot < close))
        {
            size_t olen = (size_t)(pdot - inner);
            size_t plen = close ? (size_t)(close - (pdot + 1)) : wcslen( pdot + 1 );
            if (olen >= ARRAY_SIZE( owner_buf )) olen = ARRAY_SIZE( owner_buf ) - 1;
            memcpy( owner_buf, inner, olen * sizeof(WCHAR) );
            owner_buf[olen] = 0;
            if (plen >= ARRAY_SIZE( prop_name )) plen = ARRAY_SIZE( prop_name ) - 1;
            memcpy( prop_name, pdot + 1, plen * sizeof(WCHAR) );
            prop_name[plen] = 0;
            attached_owner = vsm_resolve_attached_owner( owner_buf );
        }
        else
            lstrcpynW( prop_name, dot + 1, ARRAY_SIZE( prop_name ) );
    }
    else
    {
        lstrcpynW( prop_name, dot + 1, ARRAY_SIZE( prop_name ) );
    }

    if (SUCCEEDED(xaml_frameworkelement_find_name_walk( scope_root, elem_name, &target )) && target)
    {
        TRACE( "VSM applying %s.%s (owner=%s)\n", debugstr_w( elem_name ), debugstr_w( prop_name ), debugstr_w( attached_owner ) );
        if (attached_owner)
        {
            struct xaml_dp *dp = xaml_dp_find_by_name( attached_owner, prop_name );
            vsm_record_prev_value( vsg, target, attached_owner, prop_name );
            if (dp)
            {
                struct xaml_object *tobj = xaml_object_from_inspectable( target );
                if (tobj) xaml_object_set_value( tobj, &dp->IDependencyProperty_iface, val );
            }
            else
            {
                xaml_xbf_try_metadata_set( attached_owner, prop_name, target, val );
            }
        }
        else
        {
            vsm_record_prev_value( vsg, target, NULL, prop_name );
            if (FAILED(xaml_set_property_generic( target, prop_name, val )))
                xaml_xbf_try_metadata_set( NULL, prop_name, target, val );
        }
        IInspectable_Release( target );
    }
}

static void vsm_apply_visual_state( struct xaml_vsg *vsg, struct xaml_uielement *scope_root, IVisualState *state_iface )
{
    struct xaml_object *o;
    struct xaml_visual_state *vs;
    UINT32 k;

    if (!scope_root || !state_iface) return;
    o = xaml_object_from_inspectable( (IInspectable *)state_iface );
    if (!o || o->class_id != XAML_CLASS_VISUAL_STATE) return;
    vs = CONTAINING_RECORD( o, struct xaml_visual_state, obj );

    if (vsg) vsm_restore_saved_props( vsg );

    if (vs->setters)
    {
        for (k = 0; k < vs->setters->count; k++)
        {
            struct xaml_object *so = xaml_object_from_inspectable( (IInspectable *)vs->setters->items[k] );
            if (so && so->class_id == XAML_CLASS_SETTER)
            {
                struct xaml_setter *s = CONTAINING_RECORD( so, struct xaml_setter, obj );
                if (s->target_path_hint && s->value)
                {
                    vsm_apply_setter_target( vsg, scope_root, s->target_path_hint, s->value );
                }
                else if (s->target && s->value)
                {
                    IInspectable *tgt = NULL;
                    IPropertyPath *pp = NULL;
                    HSTRING pstr = NULL;
                    ITargetPropertyPath_get_Target( s->target, &tgt );
                    ITargetPropertyPath_get_Path( s->target, &pp );
                    if (pp) { IPropertyPath_get_Path( pp, &pstr ); IPropertyPath_Release( pp ); }
                    if (tgt && pstr)
                    {
                        const WCHAR *pn = WindowsGetStringRawBuffer( pstr, NULL );
                        vsm_record_prev_value( vsg, tgt, NULL, pn );
                        xaml_set_property_generic( tgt, pn, s->value );
                    }
                    else if (pstr)
                        vsm_apply_setter_target( vsg, scope_root, WindowsGetStringRawBuffer( pstr, NULL ), s->value );
                    if (pstr) WindowsDeleteString( pstr );
                    if (tgt) IInspectable_Release( tgt );
                }
            }
        }
    }

    if (vs->storyboard)
        xaml_storyboard_begin_in_scope( vs->storyboard, scope_root );

    xaml_uielement_invalidate_measure( scope_root );
}

static BOOL vsm_try_goto_on_fe( struct xaml_uielement *scope_root, struct xaml_frameworkelement *fe,
                                const WCHAR *state_name )
{
    UINT32 g_cnt = 0, gi;
    if (!fe || !fe->visual_state_groups || !state_name) return FALSE;
    IVector_VisualStateGroup_get_Size( fe->visual_state_groups, &g_cnt );
    for (gi = 0; gi < g_cnt; gi++)
    {
        IVisualStateGroup *vsg = NULL;
        if (SUCCEEDED(IVector_VisualStateGroup_GetAt( fe->visual_state_groups, gi, &vsg )) && vsg)
        {
            IVector_VisualState *states = NULL;
            if (SUCCEEDED(IVisualStateGroup_get_States( vsg, &states )) && states)
            {
                UINT32 s_cnt = 0, si;
                IVector_VisualState_get_Size( states, &s_cnt );
                for (si = 0; si < s_cnt; si++)
                {
                    IVisualState *vs = NULL;
                    if (SUCCEEDED(IVector_VisualState_GetAt( states, si, &vs )) && vs)
                    {
                        HSTRING vn = NULL;
                        IVisualState_get_Name( vs, &vn );
                        if (vn && !wcscmp( WindowsGetStringRawBuffer( vn, NULL ), state_name ))
                        {
                            struct xaml_object *go = xaml_object_from_inspectable( (IInspectable *)vsg );
                            struct xaml_vsg *g = (go && go->class_id == XAML_CLASS_VISUAL_STATE_GROUP)
                                                 ? CONTAINING_RECORD( go, struct xaml_vsg, obj ) : NULL;
                            if (g)
                            {
                                if (g->current_state == vs)
                                {
                                    WindowsDeleteString( vn );
                                    IVisualState_Release( vs );
                                    IVector_VisualState_Release( states );
                                    IVisualStateGroup_Release( vsg );
                                    return TRUE;
                                }
                                if (g->current_state) IVisualState_Release( g->current_state );
                                g->current_state = vs;
                                IVisualState_AddRef( vs );
                            }
                            vsm_apply_visual_state( g, scope_root, vs );
                            WindowsDeleteString( vn );
                            IVisualState_Release( vs );
                            IVector_VisualState_Release( states );
                            IVisualStateGroup_Release( vsg );
                            return TRUE;
                        }
                        if (vn) WindowsDeleteString( vn );
                        IVisualState_Release( vs );
                    }
                }
                IVector_VisualState_Release( states );
            }
            IVisualStateGroup_Release( vsg );
        }
    }
    return FALSE;
}

static HRESULT WINAPI vsm_ov_GoToStateCore( IVisualStateManagerOverrides *i, IControl *c, IFrameworkElement *tr, HSTRING sn, IVisualStateGroup *g, IVisualState *s, boolean ut, boolean *res )
{
    struct xaml_uielement *scope = tr ? xaml_uielement_from_inspectable( (IInspectable *)tr )
                                      : (c ? xaml_uielement_from_inspectable( (IInspectable *)c ) : NULL);
    struct xaml_vsg *vsg = NULL;
    if (g && s)
    {
        struct xaml_object *go = xaml_object_from_inspectable( (IInspectable *)g );
        if (go && go->class_id == XAML_CLASS_VISUAL_STATE_GROUP)
        {
            vsg = CONTAINING_RECORD( go, struct xaml_vsg, obj );
            if (vsg->current_state == s)
            {
                if (res) *res = TRUE;
                return S_OK;
            }
            if (vsg->current_state) IVisualState_Release( vsg->current_state );
            vsg->current_state = s;
            IVisualState_AddRef( s );
        }
    }
    if (scope && s)
        vsm_apply_visual_state( vsg, scope, s );
    if (res) *res = (scope && s) ? TRUE : FALSE;
    return S_OK;
}
static const IVisualStateManagerOverridesVtbl vsm_ov_vtbl = { vsm_ov_QueryInterface, vsm_ov_AddRef, vsm_ov_Release, vsm_ov_GetIids, vsm_ov_GetRuntimeClassName, vsm_ov_GetTrustLevel, vsm_ov_GoToStateCore };
DEFINE_XAML_IINSPECTABLE( vsm_pr, IVisualStateManagerProtected, struct xaml_vsm, &impl->obj )
static HRESULT WINAPI vsm_pr_RaiseCurrentStateChanging( IVisualStateManagerProtected *i, IVisualStateGroup *g, IVisualState *os, IVisualState *ns, IControl *c ) { return S_OK; }
static HRESULT WINAPI vsm_pr_RaiseCurrentStateChanged( IVisualStateManagerProtected *i, IVisualStateGroup *g, IVisualState *os, IVisualState *ns, IControl *c ) { return S_OK; }
static const IVisualStateManagerProtectedVtbl vsm_pr_vtbl = { vsm_pr_QueryInterface, vsm_pr_AddRef, vsm_pr_Release, vsm_pr_GetIids, vsm_pr_GetRuntimeClassName, vsm_pr_GetTrustLevel, vsm_pr_RaiseCurrentStateChanging, vsm_pr_RaiseCurrentStateChanged };

struct vsm_factory { IActivationFactory IActivationFactory_iface; IVisualStateManagerFactory IVisualStateManagerFactory_iface; IVisualStateManagerStatics IVisualStateManagerStatics_iface; };
static inline struct vsm_factory *vsmf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct vsm_factory, IActivationFactory_iface ); }
static HRESULT WINAPI vsmf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct vsm_factory *impl = vsmf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualStateManagerFactory )) { *o = &impl->IVisualStateManagerFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualStateManagerStatics )) { *o = &impl->IVisualStateManagerStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI vsmf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IVisualStateManager *m = NULL;
    HRESULT hr = IVisualStateManagerFactory_CreateInstance( &vsmf_from_af( i )->IVisualStateManagerFactory_iface, NULL, NULL, &m );
    if (SUCCEEDED(hr)) *o = (IInspectable *)m;
    return hr;
}
static const IActivationFactoryVtbl vsmf_vtbl = { vsmf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, vsmf_ActivateInstance };
DEFINE_IINSPECTABLE( vsmf_cf, IVisualStateManagerFactory, struct vsm_factory, IActivationFactory_iface )
static HRESULT WINAPI vsmf_cf_CreateInstance( IVisualStateManagerFactory *i, IInspectable *outer, IInspectable **inner, IVisualStateManager **out )
{
    struct xaml_vsm *m = calloc( 1, sizeof(*m) );
    if (!m) return E_OUTOFMEMORY;
    xaml_object_init( &m->obj, XAML_CLASS_VISUAL_STATE_MANAGER, RuntimeClass_Windows_UI_Xaml_VisualStateManager, &vsm_hooks, outer );
    m->IVisualStateManager_iface.lpVtbl = &vsm_vtbl;
    m->IVisualStateManagerOverrides_iface.lpVtbl = &vsm_ov_vtbl;
    m->IVisualStateManagerProtected_iface.lpVtbl = &vsm_pr_vtbl;
    if (inner) { *inner = &m->obj.inner_inspectable; *out = &m->IVisualStateManager_iface; IInspectable_AddRef( m->obj.outer ); }
    else *out = &m->IVisualStateManager_iface;
    return S_OK;
}
static const IVisualStateManagerFactoryVtbl vsmf_cf_vtbl = { vsmf_cf_QueryInterface, vsmf_cf_AddRef, vsmf_cf_Release, vsmf_cf_GetIids, vsmf_cf_GetRuntimeClassName, vsmf_cf_GetTrustLevel, vsmf_cf_CreateInstance };

DEFINE_IINSPECTABLE( vsmf_st, IVisualStateManagerStatics, struct vsm_factory, IActivationFactory_iface )
static HRESULT WINAPI vsm_GetVisualStateGroups( IVisualStateManagerStatics *i, IFrameworkElement *obj, IVector_VisualStateGroup **res )
{
    struct xaml_frameworkelement *fe;
    if (!res) return E_POINTER;
    *res = NULL;
    if (!obj) return E_INVALIDARG;
    fe = xaml_frameworkelement_from_inspectable( (IInspectable *)obj );
    if (!fe)
        return vsgvec_create( res );
    if (!fe->visual_state_groups)
        vsgvec_create( &fe->visual_state_groups );
    *res = fe->visual_state_groups;
    if (*res) IVector_VisualStateGroup_AddRef( *res );
    return S_OK;
}
static HRESULT WINAPI vsm_get_CustomVSMProp( IVisualStateManagerStatics *i, IDependencyProperty **val )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_VSM_CUSTOM_VSM ); *val = dp ? &dp->IDependencyProperty_iface : NULL; if (*val) IDependencyProperty_AddRef( *val ); return S_OK; }
static HRESULT WINAPI vsm_GetCustomVSM( IVisualStateManagerStatics *i, IFrameworkElement *obj, IVisualStateManager **res )
{
    struct xaml_dp *dp;
    IDependencyObject *dep = NULL;
    if (!res) return E_POINTER;
    *res = NULL;
    dp = xaml_dp_get_builtin( XAML_DP_VSM_CUSTOM_VSM );
    if (obj && dp && SUCCEEDED(IFrameworkElement_QueryInterface( obj, &IID_IDependencyObject, (void **)&dep )))
    {
        IInspectable *val = NULL;
        if (SUCCEEDED(IDependencyObject_GetValue( dep, &dp->IDependencyProperty_iface, &val )) && val)
        {
            IInspectable_QueryInterface( val, &IID_IVisualStateManager, (void **)res );
            IInspectable_Release( val );
        }
        IDependencyObject_Release( dep );
    }
    return S_OK;
}
static HRESULT WINAPI vsm_SetCustomVSM( IVisualStateManagerStatics *i, IFrameworkElement *obj, IVisualStateManager *val )
{
    struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_VSM_CUSTOM_VSM );
    IDependencyObject *dep = NULL;
    if (obj && dp && SUCCEEDED(IFrameworkElement_QueryInterface( obj, &IID_IDependencyObject, (void **)&dep )))
    {
        IDependencyObject_SetValue( dep, &dp->IDependencyProperty_iface, (IInspectable *)val );
        IDependencyObject_Release( dep );
    }
    return S_OK;
}
static UINT32 res_chain_get_children_count( struct xaml_uielement *elem )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return 0;
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (h->get_children_count) return h->get_children_count( elem );
    }
    return elem->children_count;
}
static struct xaml_uielement *res_chain_get_child( struct xaml_uielement *elem, UINT32 idx )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return NULL;
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (h->get_child) return h->get_child( elem, idx );
    }
    return idx < elem->children_count ? elem->children[idx] : NULL;
}
static BOOL vsm_try_goto_recursive( struct xaml_uielement *scope_root, struct xaml_uielement *cur,
                                    const WCHAR *state_name, UINT32 depth )
{
    struct xaml_frameworkelement *fe;
    UINT32 cc, ci;

    if (!cur || depth > 3) return FALSE;
    fe = xaml_frameworkelement_from_inspectable( cur->obj.outer );
    if (vsm_try_goto_on_fe( scope_root, fe, state_name ))
        return TRUE;

    cc = res_chain_get_children_count( cur );
    for (ci = 0; ci < cc; ci++)
    {
        struct xaml_uielement *ch = res_chain_get_child( cur, ci );
        if (ch && vsm_try_goto_recursive( scope_root, ch, state_name, depth + 1 ))
            return TRUE;
    }
    return FALSE;
}

static HRESULT WINAPI vsm_GoToState( IVisualStateManagerStatics *i, IControl *control, HSTRING state_name, boolean use_transitions, boolean *res )
{
    const WCHAR *sname = state_name ? WindowsGetStringRawBuffer( state_name, NULL ) : NULL;
    struct xaml_uielement *ctrl_u;
    BOOL found = FALSE;

    TRACE( "VisualStateManager::GoToState(%p, %s, %d)\n", control, debugstr_hstring( state_name ), use_transitions );
    if (res) *res = FALSE;
    if (!control || !sname || !*sname) return S_OK;

    ctrl_u = xaml_uielement_from_inspectable( (IInspectable *)control );
    if (ctrl_u)
        found = vsm_try_goto_recursive( ctrl_u, ctrl_u, sname, 0 );
    if (res) *res = found ? TRUE : FALSE;
    return S_OK;
}
static const IVisualStateManagerStaticsVtbl vsmf_st_vtbl =
{ vsmf_st_QueryInterface, vsmf_st_AddRef, vsmf_st_Release, vsmf_st_GetIids, vsmf_st_GetRuntimeClassName, vsmf_st_GetTrustLevel, vsm_GetVisualStateGroups, vsm_get_CustomVSMProp, vsm_GetCustomVSM, vsm_SetCustomVSM, vsm_GoToState };
static struct vsm_factory vsmf_inst = { { &vsmf_vtbl }, { &vsmf_cf_vtbl }, { &vsmf_st_vtbl } };
IActivationFactory *visual_state_manager_factory = &vsmf_inst.IActivationFactory_iface;

/* StateTriggerBase, StateTrigger, AdaptiveTrigger */
struct xaml_trigger
{
    struct xaml_object obj;
    IStateTriggerBase IStateTriggerBase_iface;
    IStateTriggerBaseProtected IStateTriggerBaseProtected_iface;
    IStateTrigger IStateTrigger_iface;
    IAdaptiveTrigger IAdaptiveTrigger_iface;
    boolean is_active;
    DOUBLE min_width;
    DOUBLE min_height;
};
static HRESULT trig_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_trigger *t = CONTAINING_RECORD( o, struct xaml_trigger, obj );
    if (IsEqualGUID( r, &IID_IStateTriggerBase ))          { *out = &t->IStateTriggerBase_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStateTriggerBaseProtected )) { *out = &t->IStateTriggerBaseProtected_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_STATE_TRIGGER && IsEqualGUID( r, &IID_IStateTrigger ))
    { *out = &t->IStateTrigger_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_ADAPTIVE_TRIGGER && IsEqualGUID( r, &IID_IAdaptiveTrigger ))
    { *out = &t->IAdaptiveTrigger_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void trig_invalidate_window( void )
{
    struct xaml_window *w = xaml_get_current_window();
    if (w)
    {
        const struct xaml_render_backend *rb = xaml_get_render_backend();
        w->layout_dirty = TRUE;
        if (rb && rb->invalidate_window) rb->invalidate_window( w );
    }
}

static HRESULT trig_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_trigger *t = CONTAINING_RECORD( o, struct xaml_trigger, obj );
    DOUBLE d;
    boolean b;
    if (!wcscmp( name, L"MinWindowWidth" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { t->min_width = d; trig_invalidate_window(); return S_OK; }
    if (!wcscmp( name, L"MinWindowHeight" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { t->min_height = d; trig_invalidate_window(); return S_OK; }
    if (!wcscmp( name, L"IsActive" ) && SUCCEEDED(xaml_unbox_boolean( val, &b )))
    {
        if (t->is_active != b) { t->is_active = b; trig_invalidate_window(); }
        return S_OK;
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks trig_hooks = { &xaml_dependency_object_hooks, trig_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, trig_set_prop };

void xaml_vsm_evaluate_adaptive_triggers( struct xaml_uielement *root, DOUBLE width, DOUBLE height )
{
    struct xaml_frameworkelement *fe;
    UINT32 i, cc;

    if (!root) return;
    fe = xaml_frameworkelement_from_inspectable( root->obj.outer );
    if (fe && fe->visual_state_groups)
    {
        UINT32 g_cnt = 0, gi;
        IVector_VisualStateGroup_get_Size( fe->visual_state_groups, &g_cnt );
        for (gi = 0; gi < g_cnt; gi++)
        {
            IVisualStateGroup *vsg = NULL;
            if (SUCCEEDED(IVector_VisualStateGroup_GetAt( fe->visual_state_groups, gi, &vsg )) && vsg)
            {
                IVector_VisualState *states = NULL;
                IVisualState *best_state = NULL;
                BOOL has_triggers = FALSE;
                DOUBLE best_min_w = -2.0;
                if (SUCCEEDED(IVisualStateGroup_get_States( vsg, &states )) && states)
                {
                    UINT32 s_cnt = 0, si;
                    IVector_VisualState_get_Size( states, &s_cnt );
                    for (si = 0; si < s_cnt; si++)
                    {
                        IVisualState *vs = NULL;
                        if (SUCCEEDED(IVector_VisualState_GetAt( states, si, &vs )) && vs)
                        {
                            IVisualState2 *vs2 = NULL;
                            if (SUCCEEDED(IVisualState_QueryInterface( vs, &IID_IVisualState2, (void **)&vs2 )) && vs2)
                            {
                                IVector_StateTriggerBase *trigs = NULL;
                                if (SUCCEEDED(IVisualState2_get_StateTriggers( vs2, &trigs )) && trigs)
                                {
                                    UINT32 t_cnt = 0, ti;
                                    IVector_StateTriggerBase_get_Size( trigs, &t_cnt );
                                    if (t_cnt > 0) has_triggers = TRUE;
                                    for (ti = 0; ti < t_cnt; ti++)
                                    {
                                        IStateTriggerBase *stb = NULL;
                                        if (SUCCEEDED(IVector_StateTriggerBase_GetAt( trigs, ti, &stb )) && stb)
                                        {
                                            IAdaptiveTrigger *at = NULL;
                                            if (SUCCEEDED(IStateTriggerBase_QueryInterface( stb, &IID_IAdaptiveTrigger, (void **)&at )) && at)
                                            {
                                                DOUBLE mw = -1.0, mh = -1.0;
                                                IAdaptiveTrigger_get_MinWindowWidth( at, &mw );
                                                IAdaptiveTrigger_get_MinWindowHeight( at, &mh );
                                                if ((mw < 0.0 || width >= mw) && (mh < 0.0 || height >= mh) && mw >= best_min_w)
                                                {
                                                    best_min_w = mw;
                                                    if (best_state) IVisualState_Release( best_state );
                                                    best_state = vs;
                                                    IVisualState_AddRef( best_state );
                                                }
                                                IAdaptiveTrigger_Release( at );
                                            }
                                            else
                                            {
                                                struct xaml_object *to = xaml_object_from_inspectable( (IInspectable *)stb );
                                                if (to && (to->class_id == XAML_CLASS_STATE_TRIGGER_BASE ||
                                                           to->class_id == XAML_CLASS_STATE_TRIGGER))
                                                {
                                                    struct xaml_trigger *tr = CONTAINING_RECORD( to, struct xaml_trigger, obj );
                                                    if (tr->is_active && best_min_w < 1e9)
                                                    {
                                                        best_min_w = 1e9;
                                                        if (best_state) IVisualState_Release( best_state );
                                                        best_state = vs;
                                                        IVisualState_AddRef( best_state );
                                                    }
                                                }
                                            }
                                            IStateTriggerBase_Release( stb );
                                        }
                                    }
                                    IVector_StateTriggerBase_Release( trigs );
                                }
                                IVisualState2_Release( vs2 );
                            }
                            IVisualState_Release( vs );
                        }
                    }
                    IVector_VisualState_Release( states );
                }
                if (best_state)
                {
                    struct xaml_object *go = xaml_object_from_inspectable( (IInspectable *)vsg );
                    struct xaml_vsg *g = (go && go->class_id == XAML_CLASS_VISUAL_STATE_GROUP)
                                       ? CONTAINING_RECORD( go, struct xaml_vsg, obj ) : NULL;
                    if (g && g->current_state != best_state)
                    {
                        struct xaml_uielement *scope = root->parent ? root->parent : root;
                        if (g->current_state) IVisualState_Release( g->current_state );
                        g->current_state = best_state;
                        IVisualState_AddRef( best_state );
                        vsm_apply_visual_state( g, scope, best_state );
                    }
                    IVisualState_Release( best_state );
                }
                else if (has_triggers)
                {
                    struct xaml_object *go = xaml_object_from_inspectable( (IInspectable *)vsg );
                    struct xaml_vsg *g = (go && go->class_id == XAML_CLASS_VISUAL_STATE_GROUP)
                                       ? CONTAINING_RECORD( go, struct xaml_vsg, obj ) : NULL;
                    if (g && g->current_state)
                    {
                        struct xaml_uielement *scope = root->parent ? root->parent : root;
                        vsm_restore_saved_props( g );
                        IVisualState_Release( g->current_state );
                        g->current_state = NULL;
                        xaml_uielement_invalidate_measure( scope );
                    }
                }
                IVisualStateGroup_Release( vsg );
            }
        }
    }

    cc = res_chain_get_children_count( root );
    for (i = 0; i < cc; i++)
    {
        struct xaml_uielement *ch = res_chain_get_child( root, i );
        if (ch) xaml_vsm_evaluate_adaptive_triggers( ch, width, height );
    }
}
DEFINE_XAML_IINSPECTABLE( stb, IStateTriggerBase, struct xaml_trigger, &impl->obj )
static const IStateTriggerBaseVtbl stb_vtbl = { stb_QueryInterface, stb_AddRef, stb_Release, stb_GetIids, stb_GetRuntimeClassName, stb_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( stbp, IStateTriggerBaseProtected, struct xaml_trigger, &impl->obj )
static HRESULT WINAPI stbp_SetActive( IStateTriggerBaseProtected *i, boolean a )
{
    struct xaml_trigger *t = impl_from_IStateTriggerBaseProtected( i );
    if (t->is_active != a)
    {
        struct xaml_window *w = xaml_get_current_window();
        t->is_active = a;
        if (w)
        {
            const struct xaml_render_backend *rb = xaml_get_render_backend();
            w->layout_dirty = TRUE;
            if (rb && rb->invalidate_window) rb->invalidate_window( w );
        }
    }
    return S_OK;
}
static const IStateTriggerBaseProtectedVtbl stbp_vtbl = { stbp_QueryInterface, stbp_AddRef, stbp_Release, stbp_GetIids, stbp_GetRuntimeClassName, stbp_GetTrustLevel, stbp_SetActive };
DEFINE_XAML_IINSPECTABLE( st, IStateTrigger, struct xaml_trigger, &impl->obj )
static HRESULT WINAPI st_get_IsActive( IStateTrigger *i, boolean *v ) { *v = impl_from_IStateTrigger( i )->is_active; return S_OK; }
static HRESULT WINAPI st_put_IsActive( IStateTrigger *i, boolean v )
{
    struct xaml_trigger *t = impl_from_IStateTrigger( i );
    if (t->is_active != v)
    {
        struct xaml_window *w = xaml_get_current_window();
        t->is_active = v;
        if (w)
        {
            const struct xaml_render_backend *rb = xaml_get_render_backend();
            w->layout_dirty = TRUE;
            if (rb && rb->invalidate_window) rb->invalidate_window( w );
        }
    }
    return S_OK;
}
static const IStateTriggerVtbl st_vtbl = { st_QueryInterface, st_AddRef, st_Release, st_GetIids, st_GetRuntimeClassName, st_GetTrustLevel, st_get_IsActive, st_put_IsActive };
DEFINE_XAML_IINSPECTABLE( at, IAdaptiveTrigger, struct xaml_trigger, &impl->obj )
static HRESULT WINAPI at_get_MinW( IAdaptiveTrigger *i, DOUBLE *v ) { *v = impl_from_IAdaptiveTrigger( i )->min_width; return S_OK; }
static HRESULT WINAPI at_put_MinW( IAdaptiveTrigger *i, DOUBLE v ) { impl_from_IAdaptiveTrigger( i )->min_width = v; return S_OK; }
static HRESULT WINAPI at_get_MinH( IAdaptiveTrigger *i, DOUBLE *v ) { *v = impl_from_IAdaptiveTrigger( i )->min_height; return S_OK; }
static HRESULT WINAPI at_put_MinH( IAdaptiveTrigger *i, DOUBLE v ) { impl_from_IAdaptiveTrigger( i )->min_height = v; return S_OK; }
static const IAdaptiveTriggerVtbl at_vtbl = { at_QueryInterface, at_AddRef, at_Release, at_GetIids, at_GetRuntimeClassName, at_GetTrustLevel, at_get_MinW, at_put_MinW, at_get_MinH, at_put_MinH };

static struct xaml_trigger *create_trigger( enum xaml_class_id cid, const WCHAR *cls, IInspectable *outer )
{
    struct xaml_trigger *t = calloc( 1, sizeof(*t) );
    if (!t) return NULL;
    xaml_object_init( &t->obj, cid, cls, &trig_hooks, outer );
    t->IStateTriggerBase_iface.lpVtbl = &stb_vtbl;
    t->IStateTriggerBaseProtected_iface.lpVtbl = &stbp_vtbl;
    t->IStateTrigger_iface.lpVtbl = &st_vtbl;
    t->IAdaptiveTrigger_iface.lpVtbl = &at_vtbl;
    t->min_width = -1.0; t->min_height = -1.0;
    return t;
}

struct stb_factory { IActivationFactory IActivationFactory_iface; IStateTriggerBaseFactory IStateTriggerBaseFactory_iface; };
static inline struct stb_factory *stbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct stb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI stbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct stb_factory *impl = stbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStateTriggerBaseFactory )) { *o = &impl->IStateTriggerBaseFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl stbf_vtbl = { stbf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, sbf_ActivateInstance };
DEFINE_IINSPECTABLE( stbf_cf, IStateTriggerBaseFactory, struct stb_factory, IActivationFactory_iface )
static HRESULT WINAPI stbf_cf_CreateInstance( IStateTriggerBaseFactory *i, IInspectable *o, IInspectable **in, IStateTriggerBase **out )
{
    struct xaml_trigger *t = create_trigger( XAML_CLASS_STATE_TRIGGER_BASE, RuntimeClass_Windows_UI_Xaml_StateTriggerBase, o );
    if (!t) return E_OUTOFMEMORY;
    if (in) { *in = &t->obj.inner_inspectable; *out = &t->IStateTriggerBase_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IStateTriggerBase_iface;
    return S_OK;
}
static const IStateTriggerBaseFactoryVtbl stbf_cf_vtbl = { stbf_cf_QueryInterface, stbf_cf_AddRef, stbf_cf_Release, stbf_cf_GetIids, stbf_cf_GetRuntimeClassName, stbf_cf_GetTrustLevel, stbf_cf_CreateInstance };
static struct stb_factory stbf_inst = { { &stbf_vtbl }, { &stbf_cf_vtbl } };
IActivationFactory *state_trigger_base_factory = &stbf_inst.IActivationFactory_iface;

struct st_factory { IActivationFactory IActivationFactory_iface; IStateTriggerStatics IStateTriggerStatics_iface; };
static inline struct st_factory *st_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct st_factory, IActivationFactory_iface ); }
static HRESULT WINAPI st_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct st_factory *impl = st_f_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStateTriggerStatics )) { *o = &impl->IStateTriggerStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI st_f_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_trigger *t = create_trigger( XAML_CLASS_STATE_TRIGGER, RuntimeClass_Windows_UI_Xaml_StateTrigger, NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->IStateTrigger_iface;
    return S_OK;
}
static const IActivationFactoryVtbl st_f_vtbl = { st_f_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, st_f_ActivateInstance };
DEFINE_IINSPECTABLE( st_f_st, IStateTriggerStatics, struct st_factory, IActivationFactory_iface )
static HRESULT WINAPI st_f_get_IsActiveProp( IStateTriggerStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_STATE_TRIGGER_IS_ACTIVE ); *v = dp ? &dp->IDependencyProperty_iface : NULL; if (*v) IDependencyProperty_AddRef( *v ); return S_OK; }
static const IStateTriggerStaticsVtbl st_f_st_vtbl = { st_f_st_QueryInterface, st_f_st_AddRef, st_f_st_Release, st_f_st_GetIids, st_f_st_GetRuntimeClassName, st_f_st_GetTrustLevel, st_f_get_IsActiveProp };
static struct st_factory st_f_inst = { { &st_f_vtbl }, { &st_f_st_vtbl } };
IActivationFactory *state_trigger_factory = &st_f_inst.IActivationFactory_iface;

struct at_factory { IActivationFactory IActivationFactory_iface; IAdaptiveTriggerFactory IAdaptiveTriggerFactory_iface; IAdaptiveTriggerStatics IAdaptiveTriggerStatics_iface; };
static inline struct at_factory *at_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct at_factory, IActivationFactory_iface ); }
static HRESULT WINAPI at_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct at_factory *impl = at_f_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAdaptiveTriggerFactory )) { *o = &impl->IAdaptiveTriggerFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAdaptiveTriggerStatics )) { *o = &impl->IAdaptiveTriggerStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI at_f_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_trigger *t = create_trigger( XAML_CLASS_ADAPTIVE_TRIGGER, RuntimeClass_Windows_UI_Xaml_AdaptiveTrigger, NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->IAdaptiveTrigger_iface;
    return S_OK;
}
static const IActivationFactoryVtbl at_f_vtbl = { at_f_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, at_f_ActivateInstance };
DEFINE_IINSPECTABLE( at_f_cf, IAdaptiveTriggerFactory, struct at_factory, IActivationFactory_iface )
static HRESULT WINAPI at_f_cf_CreateInstance( IAdaptiveTriggerFactory *i, IInspectable *o, IInspectable **in, IAdaptiveTrigger **out )
{
    struct xaml_trigger *t = create_trigger( XAML_CLASS_ADAPTIVE_TRIGGER, RuntimeClass_Windows_UI_Xaml_AdaptiveTrigger, o );
    if (!t) return E_OUTOFMEMORY;
    if (in) { *in = &t->obj.inner_inspectable; *out = &t->IAdaptiveTrigger_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IAdaptiveTrigger_iface;
    return S_OK;
}
static const IAdaptiveTriggerFactoryVtbl at_f_cf_vtbl = { at_f_cf_QueryInterface, at_f_cf_AddRef, at_f_cf_Release, at_f_cf_GetIids, at_f_cf_GetRuntimeClassName, at_f_cf_GetTrustLevel, at_f_cf_CreateInstance };
DEFINE_IINSPECTABLE( at_f_st, IAdaptiveTriggerStatics, struct at_factory, IActivationFactory_iface )
static HRESULT WINAPI at_f_MinWProp( IAdaptiveTriggerStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_ADAPTIVE_TRIGGER_MIN_WIDTH ); *v = dp ? &dp->IDependencyProperty_iface : NULL; if (*v) IDependencyProperty_AddRef( *v ); return S_OK; }
static HRESULT WINAPI at_f_MinHProp( IAdaptiveTriggerStatics *i, IDependencyProperty **v )
{ struct xaml_dp *dp = xaml_dp_get_builtin( XAML_DP_ADAPTIVE_TRIGGER_MIN_HEIGHT ); *v = dp ? &dp->IDependencyProperty_iface : NULL; if (*v) IDependencyProperty_AddRef( *v ); return S_OK; }
static const IAdaptiveTriggerStaticsVtbl at_f_st_vtbl = { at_f_st_QueryInterface, at_f_st_AddRef, at_f_st_Release, at_f_st_GetIids, at_f_st_GetRuntimeClassName, at_f_st_GetTrustLevel, at_f_MinWProp, at_f_MinHProp };
static struct at_factory at_f_inst = { { &at_f_vtbl }, { &at_f_cf_vtbl }, { &at_f_st_vtbl } };
IActivationFactory *adaptive_trigger_factory = &at_f_inst.IActivationFactory_iface;

/* MarkupExtension */
struct xaml_markup_ext
{
    struct xaml_object obj;
    IMarkupExtension IMarkupExtension_iface;
    IMarkupExtensionOverrides IMarkupExtensionOverrides_iface;
};
static HRESULT mext_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_markup_ext *m = CONTAINING_RECORD( o, struct xaml_markup_ext, obj );
    if (IsEqualGUID( r, &IID_IMarkupExtension ))          { *out = &m->IMarkupExtension_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMarkupExtensionOverrides )) { *out = &m->IMarkupExtensionOverrides_iface; return S_OK; }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks mext_hooks = { &xaml_dependency_object_hooks, mext_qi };
DEFINE_XAML_IINSPECTABLE( mext, IMarkupExtension, struct xaml_markup_ext, &impl->obj )
static const IMarkupExtensionVtbl mext_vtbl = { mext_QueryInterface, mext_AddRef, mext_Release, mext_GetIids, mext_GetRuntimeClassName, mext_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( mext_ov, IMarkupExtensionOverrides, struct xaml_markup_ext, &impl->obj )
static HRESULT WINAPI mext_ov_ProvideValue( IMarkupExtensionOverrides *i, IInspectable **res ) { *res = NULL; return S_OK; }
static const IMarkupExtensionOverridesVtbl mext_ov_vtbl = { mext_ov_QueryInterface, mext_ov_AddRef, mext_ov_Release, mext_ov_GetIids, mext_ov_GetRuntimeClassName, mext_ov_GetTrustLevel, mext_ov_ProvideValue };

struct mext_factory { IActivationFactory IActivationFactory_iface; IMarkupExtensionFactory IMarkupExtensionFactory_iface; };
static inline struct mext_factory *mextf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct mext_factory, IActivationFactory_iface ); }
static HRESULT WINAPI mextf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct mext_factory *impl = mextf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMarkupExtensionFactory )) { *o = &impl->IMarkupExtensionFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI mextf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IMarkupExtension *m = NULL;
    HRESULT hr = IMarkupExtensionFactory_CreateInstance( &mextf_from_af( i )->IMarkupExtensionFactory_iface, NULL, NULL, &m );
    if (SUCCEEDED(hr)) *o = (IInspectable *)m;
    return hr;
}
static const IActivationFactoryVtbl mextf_vtbl = { mextf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, mextf_ActivateInstance };
DEFINE_IINSPECTABLE( mextf_cf, IMarkupExtensionFactory, struct mext_factory, IActivationFactory_iface )
static HRESULT WINAPI mextf_cf_CreateInstance( IMarkupExtensionFactory *i, IInspectable *o, IInspectable **in, IMarkupExtension **out )
{
    struct xaml_markup_ext *m = calloc( 1, sizeof(*m) );
    if (!m) return E_OUTOFMEMORY;
    xaml_object_init( &m->obj, XAML_CLASS_MARKUP_EXTENSION, RuntimeClass_Windows_UI_Xaml_Markup_MarkupExtension, &mext_hooks, o );
    m->IMarkupExtension_iface.lpVtbl = &mext_vtbl;
    m->IMarkupExtensionOverrides_iface.lpVtbl = &mext_ov_vtbl;
    if (in) { *in = &m->obj.inner_inspectable; *out = &m->IMarkupExtension_iface; IInspectable_AddRef( m->obj.outer ); }
    else *out = &m->IMarkupExtension_iface;
    return S_OK;
}
static const IMarkupExtensionFactoryVtbl mextf_cf_vtbl = { mextf_cf_QueryInterface, mextf_cf_AddRef, mextf_cf_Release, mextf_cf_GetIids, mextf_cf_GetRuntimeClassName, mextf_cf_GetTrustLevel, mextf_cf_CreateInstance };
static struct mext_factory mextf_inst = { { &mextf_vtbl }, { &mextf_cf_vtbl } };
IActivationFactory *markup_extension_factory = &mextf_inst.IActivationFactory_iface;

/* ColorPaletteResources (composable ResourceDictionary subclass) */
struct cpr_factory { IActivationFactory IActivationFactory_iface; IColorPaletteResourcesFactory IColorPaletteResourcesFactory_iface; };
static inline struct cpr_factory *cprf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cpr_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cprf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct cpr_factory *impl = cprf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IColorPaletteResourcesFactory )) { *o = &impl->IColorPaletteResourcesFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI cprf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    IResourceDictionary *rd = NULL;
    HRESULT hr = xaml_resource_dictionary_create( NULL, NULL, &rd );
    if (SUCCEEDED(hr)) *o = (IInspectable *)rd;
    return hr;
}
static const IActivationFactoryVtbl cprf_vtbl = { cprf_QI, vsf_AddRef, vsf_Release, vsf_GetIids, vsf_GetRuntimeClassName, vsf_GetTrustLevel, cprf_ActivateInstance };
DEFINE_IINSPECTABLE( cprf_cf, IColorPaletteResourcesFactory, struct cpr_factory, IActivationFactory_iface )
static HRESULT WINAPI cprf_cf_CreateInstance( IColorPaletteResourcesFactory *i, IInspectable *outer, IInspectable **inner, IColorPaletteResources **out )
{
    IResourceDictionary *rd = NULL;
    HRESULT hr = xaml_resource_dictionary_create( outer, inner, &rd );
    if (SUCCEEDED(hr)) *out = (IColorPaletteResources *)rd;
    return hr;
}
static const IColorPaletteResourcesFactoryVtbl cprf_cf_vtbl = { cprf_cf_QueryInterface, cprf_cf_AddRef, cprf_cf_Release, cprf_cf_GetIids, cprf_cf_GetRuntimeClassName, cprf_cf_GetTrustLevel, cprf_cf_CreateInstance };
static struct cpr_factory cprf_inst = { { &cprf_vtbl }, { &cprf_cf_vtbl } };
IActivationFactory *color_palette_resources_factory = &cprf_inst.IActivationFactory_iface;
