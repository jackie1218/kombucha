/* WinRT Windows.Storage.ApplicationData Containers, Settings & CompositeValue
 *
 * Copyright 2026 Wine Project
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
#include "roapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(data);

#define STORE_MAGIC   0x53444157u /* "WADS" */
#define STORE_VERSION 1u
#define MAX_KEY_CHARS 255u
#define MAX_DEPTH     32u
#define MAX_VALUE_BYTES     8192u
#define MAX_STRING_CHARS    4095u
#define MAX_COMPOSITE_BYTES 65536u

/* Private internal interface to identify ApplicationDataCompositeValue */
static const IID IID_IApplicationDataCompositeInternal =
    { 0x8d4c17a9, 0x3b21, 0x4f08, { 0xa5, 0x1e, 0x7c, 0x22, 0x90, 0x4b, 0x6f, 0x31 } };

struct stored_entry;

typedef struct IApplicationDataCompositeInternal IApplicationDataCompositeInternal;
typedef struct IApplicationDataCompositeInternalVtbl
{
    HRESULT (WINAPI *QueryInterface)( IApplicationDataCompositeInternal *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( IApplicationDataCompositeInternal *iface );
    ULONG (WINAPI *Release)( IApplicationDataCompositeInternal *iface );
    HRESULT (WINAPI *ExportEntries)( IApplicationDataCompositeInternal *iface, struct stored_entry **entries, UINT32 *count );
} IApplicationDataCompositeInternalVtbl;

struct IApplicationDataCompositeInternal
{
    const IApplicationDataCompositeInternalVtbl *lpVtbl;
};

/* =========================================================================
 * Stored Entry / Tree Data Model & Binary Serialization
 * ========================================================================= */

enum stored_kind
{
    STORED_KIND_PROP = 0,
    STORED_KIND_COMPOSITE = 1,
};

struct stored_entry
{
    WCHAR *key;
    UINT32 kind;
    PropertyType prop_type;
    BYTE *payload;
    UINT32 payload_len;
    /* For STORED_KIND_COMPOSITE */
    struct stored_entry *sub_entries;
    UINT32 sub_count;
};

struct container_node
{
    WCHAR *name;
    struct stored_entry *values;
    UINT32 value_count;
    struct container_node **children;
    UINT32 child_count;
};

static void stored_entry_clear( struct stored_entry *e )
{
    UINT32 i;
    free( e->key );
    free( e->payload );
    if (e->sub_entries)
    {
        for (i = 0; i < e->sub_count; i++)
            stored_entry_clear( &e->sub_entries[i] );
        free( e->sub_entries );
    }
    memset( e, 0, sizeof(*e) );
}

static HRESULT stored_entry_clone( const struct stored_entry *src, struct stored_entry *dst )
{
    UINT32 i;

    memset( dst, 0, sizeof(*dst) );
    if (src->key && !(dst->key = wcsdup( src->key ))) return E_OUTOFMEMORY;
    dst->kind = src->kind;
    dst->prop_type = src->prop_type;
    if (src->payload_len)
    {
        if (!(dst->payload = malloc( src->payload_len )))
        {
            stored_entry_clear( dst );
            return E_OUTOFMEMORY;
        }
        memcpy( dst->payload, src->payload, src->payload_len );
        dst->payload_len = src->payload_len;
    }
    if (src->sub_count)
    {
        if (!(dst->sub_entries = calloc( src->sub_count, sizeof(*dst->sub_entries) )))
        {
            stored_entry_clear( dst );
            return E_OUTOFMEMORY;
        }
        dst->sub_count = src->sub_count;
        for (i = 0; i < src->sub_count; i++)
        {
            HRESULT hr = stored_entry_clone( &src->sub_entries[i], &dst->sub_entries[i] );
            if (FAILED(hr))
            {
                stored_entry_clear( dst );
                return hr;
            }
        }
    }
    return S_OK;
}

static void container_node_free( struct container_node *node )
{
    UINT32 i;
    if (!node) return;
    free( node->name );
    if (node->values)
    {
        for (i = 0; i < node->value_count; i++)
            stored_entry_clear( &node->values[i] );
        free( node->values );
    }
    if (node->children)
    {
        for (i = 0; i < node->child_count; i++)
            container_node_free( node->children[i] );
        free( node->children );
    }
    free( node );
}

static struct container_node *container_node_new( const WCHAR *name )
{
    struct container_node *node = calloc( 1, sizeof(*node) );
    if (!node) return NULL;
    if (!(node->name = wcsdup( name ? name : L"" )))
    {
        free( node );
        return NULL;
    }
    return node;
}

static BOOL keys_equal_ci( const WCHAR *a, const WCHAR *b )
{
    return CompareStringOrdinal( a, -1, b, -1, TRUE ) == CSTR_EQUAL;
}

static BOOL validate_key( HSTRING hkey, const WCHAR **out_str )
{
    const WCHAR *s;
    UINT32 len = 0;
    BOOL has_null = FALSE;

    if (!hkey) return FALSE;
    if (FAILED(WindowsStringHasEmbeddedNull( hkey, &has_null )) || has_null) return FALSE;
    s = WindowsGetStringRawBuffer( hkey, &len );
    if (!s || !len || len > MAX_KEY_CHARS) return FALSE;
    *out_str = s;
    return TRUE;
}

static BOOL validate_container_path( HSTRING hpath, const WCHAR **out_str, UINT32 base_depth )
{
    const WCHAR *s, *seg;
    UINT32 len = 0, depth = base_depth;
    BOOL has_null = FALSE;

    if (!hpath) return FALSE;
    if (FAILED(WindowsStringHasEmbeddedNull( hpath, &has_null )) || has_null) return FALSE;
    s = WindowsGetStringRawBuffer( hpath, &len );
    if (!s || !len) return FALSE;
    if (s[0] == '\\' || s[len - 1] == '\\') return FALSE;

    seg = s;
    for (;;)
    {
        const WCHAR *sep = wcschr( seg, '\\' );
        size_t slen = sep ? (size_t)(sep - seg) : wcslen( seg );
        if (!slen || slen > MAX_KEY_CHARS) return FALSE;
        depth++;
        if (depth > MAX_DEPTH) return FALSE;
        if (!sep) break;
        seg = sep + 1;
    }

    *out_str = s;
    return TRUE;
}

static UINT32 compute_rel_depth( const WCHAR *rel_path )
{
    UINT32 depth = 0;
    const WCHAR *p;

    if (!rel_path || !rel_path[0]) return 0;
    depth = 1;
    for (p = rel_path; *p; p++)
        if (*p == '\\') depth++;
    return depth;
}

static BOOL is_allowed_property_type( PropertyType type )
{
    if (type >= PropertyType_UInt8 && type <= PropertyType_Rect && type != PropertyType_Inspectable)
        return TRUE;
    if (type >= PropertyType_UInt8Array && type <= PropertyType_RectArray && type != PropertyType_InspectableArray)
        return TRUE;
    return FALSE;
}

/* Growable byte buffer for serialization */
struct byte_buf
{
    BYTE *data;
    size_t len;
    size_t cap;
};

static BOOL bb_append( struct byte_buf *bb, const void *src, size_t n )
{
    if (!n) return TRUE;
    if (n > ~(size_t)0 - bb->len) return FALSE;
    if (bb->len + n > bb->cap)
    {
        size_t needed = bb->len + n;
        size_t new_cap = bb->cap ? bb->cap : 256;
        BYTE *nb;
        while (new_cap < needed)
        {
            if (new_cap > (~(size_t)0) / 2)
            {
                new_cap = needed;
                break;
            }
            new_cap *= 2;
        }
        if (!(nb = realloc( bb->data, new_cap ))) return FALSE;
        bb->data = nb;
        bb->cap = new_cap;
    }
    memcpy( bb->data + bb->len, src, n );
    bb->len += n;
    return TRUE;
}

static BOOL bb_append_u32( struct byte_buf *bb, UINT32 v )
{
    return bb_append( bb, &v, sizeof(v) );
}

static BOOL bb_append_wstr( struct byte_buf *bb, const WCHAR *s )
{
    UINT32 chars = s ? (UINT32)wcslen( s ) : 0;
    if (!bb_append_u32( bb, chars )) return FALSE;
    return bb_append( bb, s, chars * sizeof(WCHAR) );
}

struct byte_reader
{
    const BYTE *data;
    size_t len;
    size_t pos;
};

static BOOL br_read( struct byte_reader *br, void *dst, size_t n )
{
    if (n > br->len - br->pos) return FALSE;
    if (n) memcpy( dst, br->data + br->pos, n );
    br->pos += n;
    return TRUE;
}

static BOOL br_read_u32( struct byte_reader *br, UINT32 *out )
{
    return br_read( br, out, sizeof(*out) );
}

static BOOL br_read_wstr_len( struct byte_reader *br, WCHAR **out, UINT32 *out_len )
{
    UINT32 chars = 0;
    WCHAR *s;

    *out = NULL;
    if (out_len) *out_len = 0;
    if (!br_read_u32( br, &chars )) return FALSE;
    if (chars > 65536 || chars > (br->len - br->pos) / sizeof(WCHAR)) return FALSE;
    if (!(s = malloc( ((size_t)chars + 1) * sizeof(WCHAR) ))) return FALSE;
    if (chars && !br_read( br, s, (size_t)chars * sizeof(WCHAR) ))
    {
        free( s );
        return FALSE;
    }
    s[chars] = 0;
    *out = s;
    if (out_len) *out_len = chars;
    return TRUE;
}

static BOOL br_read_wstr( struct byte_reader *br, WCHAR **out )
{
    return br_read_wstr_len( br, out, NULL );
}

/* =========================================================================
 * IPropertyValue <-> Binary Payload Conversion
 * ========================================================================= */

static HRESULT get_property_value_statics( IPropertyValueStatics **out )
{
    HSTRING cls;
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = WindowsCreateString( RuntimeClass_Windows_Foundation_PropertyValue,
                                         wcslen( RuntimeClass_Windows_Foundation_PropertyValue ), &cls )))
        return hr;
    hr = RoGetActivationFactory( cls, &IID_IPropertyValueStatics, (void **)out );
    WindowsDeleteString( cls );
    return hr;
}

static HRESULT serialize_property_value( IPropertyValue *pv, PropertyType *out_type, BYTE **out_data, UINT32 *out_len )
{
    struct byte_buf bb = {0};
    PropertyType type = PropertyType_Empty;
    HRESULT hr;

    *out_type = PropertyType_Empty;
    *out_data = NULL;
    *out_len = 0;

    if (FAILED(hr = IPropertyValue_get_Type( pv, &type ))) return hr;
    if (!is_allowed_property_type( type ))
        return HRESULT_FROM_WIN32( ERROR_UNSUPPORTED_TYPE );

    switch (type)
    {
    case PropertyType_UInt8:
    {
        BYTE v;
        if (FAILED(hr = IPropertyValue_GetUInt8( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Int16:
    {
        INT16 v;
        if (FAILED(hr = IPropertyValue_GetInt16( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_UInt16:
    {
        UINT16 v;
        if (FAILED(hr = IPropertyValue_GetUInt16( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Int32:
    {
        INT32 v;
        if (FAILED(hr = IPropertyValue_GetInt32( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_UInt32:
    {
        UINT32 v;
        if (FAILED(hr = IPropertyValue_GetUInt32( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Int64:
    {
        INT64 v;
        if (FAILED(hr = IPropertyValue_GetInt64( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_UInt64:
    {
        UINT64 v;
        if (FAILED(hr = IPropertyValue_GetUInt64( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Single:
    {
        FLOAT v;
        if (FAILED(hr = IPropertyValue_GetSingle( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Double:
    {
        DOUBLE v;
        if (FAILED(hr = IPropertyValue_GetDouble( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Char16:
    {
        WCHAR v;
        if (FAILED(hr = IPropertyValue_GetChar16( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Boolean:
    {
        boolean v;
        if (FAILED(hr = IPropertyValue_GetBoolean( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_String:
    {
        HSTRING s = NULL;
        UINT32 len = 0;
        const WCHAR *raw;
        if (FAILED(hr = IPropertyValue_GetString( pv, &s ))) return hr;
        raw = WindowsGetStringRawBuffer( s, &len );
        if (len > MAX_STRING_CHARS)
        {
            WindowsDeleteString( s );
            return HRESULT_FROM_WIN32( ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED );
        }
        if (!bb_append_u32( &bb, len ) || !bb_append( &bb, raw, (size_t)len * sizeof(WCHAR) ))
        {
            WindowsDeleteString( s );
            free( bb.data );
            return E_OUTOFMEMORY;
        }
        WindowsDeleteString( s );
        break;
    }
    case PropertyType_DateTime:
    {
        DateTime v;
        if (FAILED(hr = IPropertyValue_GetDateTime( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_TimeSpan:
    {
        TimeSpan v;
        if (FAILED(hr = IPropertyValue_GetTimeSpan( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Guid:
    {
        GUID v;
        if (FAILED(hr = IPropertyValue_GetGuid( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Point:
    {
        Point v;
        if (FAILED(hr = IPropertyValue_GetPoint( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Size:
    {
        Size v;
        if (FAILED(hr = IPropertyValue_GetSize( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }
    case PropertyType_Rect:
    {
        Rect v;
        if (FAILED(hr = IPropertyValue_GetRect( pv, &v ))) return hr;
        if (!bb_append( &bb, &v, sizeof(v) )) return E_OUTOFMEMORY;
        break;
    }

#define SER_FIXED_ARRAY( ptype, elem_type, getter ) \
    case ptype: \
    { \
        UINT32 count = 0; \
        elem_type *arr = NULL; \
        if (FAILED(hr = getter( pv, &count, &arr ))) return hr; \
        if (count > MAX_VALUE_BYTES / sizeof(elem_type)) \
        { \
            CoTaskMemFree( arr ); \
            return HRESULT_FROM_WIN32( ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED ); \
        } \
        if (count && !arr) \
            return E_INVALIDARG; \
        if (!bb_append_u32( &bb, count ) || (count && !bb_append( &bb, arr, (size_t)count * sizeof(elem_type) ))) \
        { \
            CoTaskMemFree( arr ); \
            free( bb.data ); \
            return E_OUTOFMEMORY; \
        } \
        CoTaskMemFree( arr ); \
        break; \
    }

    SER_FIXED_ARRAY( PropertyType_UInt8Array, BYTE, IPropertyValue_GetUInt8Array )
    SER_FIXED_ARRAY( PropertyType_Int16Array, INT16, IPropertyValue_GetInt16Array )
    SER_FIXED_ARRAY( PropertyType_UInt16Array, UINT16, IPropertyValue_GetUInt16Array )
    SER_FIXED_ARRAY( PropertyType_Int32Array, INT32, IPropertyValue_GetInt32Array )
    SER_FIXED_ARRAY( PropertyType_UInt32Array, UINT32, IPropertyValue_GetUInt32Array )
    SER_FIXED_ARRAY( PropertyType_Int64Array, INT64, IPropertyValue_GetInt64Array )
    SER_FIXED_ARRAY( PropertyType_UInt64Array, UINT64, IPropertyValue_GetUInt64Array )
    SER_FIXED_ARRAY( PropertyType_SingleArray, FLOAT, IPropertyValue_GetSingleArray )
    SER_FIXED_ARRAY( PropertyType_DoubleArray, DOUBLE, IPropertyValue_GetDoubleArray )
    SER_FIXED_ARRAY( PropertyType_Char16Array, WCHAR, IPropertyValue_GetChar16Array )
    SER_FIXED_ARRAY( PropertyType_BooleanArray, boolean, IPropertyValue_GetBooleanArray )
    SER_FIXED_ARRAY( PropertyType_DateTimeArray, DateTime, IPropertyValue_GetDateTimeArray )
    SER_FIXED_ARRAY( PropertyType_TimeSpanArray, TimeSpan, IPropertyValue_GetTimeSpanArray )
    SER_FIXED_ARRAY( PropertyType_GuidArray, GUID, IPropertyValue_GetGuidArray )
    SER_FIXED_ARRAY( PropertyType_PointArray, Point, IPropertyValue_GetPointArray )
    SER_FIXED_ARRAY( PropertyType_SizeArray, Size, IPropertyValue_GetSizeArray )
    SER_FIXED_ARRAY( PropertyType_RectArray, Rect, IPropertyValue_GetRectArray )
#undef SER_FIXED_ARRAY

    case PropertyType_StringArray:
    {
        UINT32 count = 0, i;
        HSTRING *arr = NULL;
        if (FAILED(hr = IPropertyValue_GetStringArray( pv, &count, &arr ))) return hr;
        if (count > MAX_VALUE_BYTES / sizeof(UINT32))
        {
            for (i = 0; i < count; i++) WindowsDeleteString( arr[i] );
            CoTaskMemFree( arr );
            return HRESULT_FROM_WIN32( ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED );
        }
        if (count && !arr) return E_INVALIDARG;
        if (!bb_append_u32( &bb, count ))
        {
            for (i = 0; i < count; i++) WindowsDeleteString( arr[i] );
            CoTaskMemFree( arr );
            free( bb.data );
            return E_OUTOFMEMORY;
        }
        for (i = 0; i < count; i++)
        {
            UINT32 slen = 0;
            const WCHAR *raw = WindowsGetStringRawBuffer( arr[i], &slen );
            if (slen > MAX_VALUE_BYTES / sizeof(WCHAR) ||
                bb.len > MAX_VALUE_BYTES + sizeof(UINT32) ||
                sizeof(UINT32) + (size_t)slen * sizeof(WCHAR) > (MAX_VALUE_BYTES + sizeof(UINT32)) - bb.len)
            {
                UINT32 j;
                for (j = 0; j < count; j++) WindowsDeleteString( arr[j] );
                CoTaskMemFree( arr );
                free( bb.data );
                return HRESULT_FROM_WIN32( ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED );
            }
            if (!bb_append_u32( &bb, slen ) || (slen && !bb_append( &bb, raw, (size_t)slen * sizeof(WCHAR) )))
            {
                UINT32 j;
                for (j = 0; j < count; j++) WindowsDeleteString( arr[j] );
                CoTaskMemFree( arr );
                free( bb.data );
                return E_OUTOFMEMORY;
            }
        }
        for (i = 0; i < count; i++) WindowsDeleteString( arr[i] );
        CoTaskMemFree( arr );
        break;
    }
    default:
        free( bb.data );
        return HRESULT_FROM_WIN32( ERROR_UNSUPPORTED_TYPE );
    }

    if (bb.len > MAX_VALUE_BYTES + sizeof(UINT32))
    {
        free( bb.data );
        return HRESULT_FROM_WIN32( ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED );
    }

    *out_type = type;
    *out_data = bb.data;
    *out_len = (UINT32)bb.len;
    return S_OK;
}

static HRESULT deserialize_property_value( PropertyType type, const BYTE *data, UINT32 len, IInspectable **out )
{
    IPropertyValueStatics *statics = NULL;
    struct byte_reader br = { data, len, 0 };
    HRESULT hr;

    *out = NULL;
    if (FAILED(hr = get_property_value_statics( &statics ))) return hr;

    switch (type)
    {
    case PropertyType_UInt8:
    {
        BYTE v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateUInt8( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Int16:
    {
        INT16 v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateInt16( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_UInt16:
    {
        UINT16 v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateUInt16( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Int32:
    {
        INT32 v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateInt32( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_UInt32:
    {
        UINT32 v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateUInt32( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Int64:
    {
        INT64 v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateInt64( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_UInt64:
    {
        UINT64 v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateUInt64( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Single:
    {
        FLOAT v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateSingle( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Double:
    {
        DOUBLE v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateDouble( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Char16:
    {
        WCHAR v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateChar16( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Boolean:
    {
        boolean v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateBoolean( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_String:
    {
        WCHAR *s = NULL;
        UINT32 slen = 0;
        HSTRING h = NULL;
        if (!br_read_wstr_len( &br, &s, &slen )) { hr = E_FAIL; break; }
        hr = WindowsCreateString( s, slen, &h );
        free( s );
        if (SUCCEEDED(hr))
        {
            hr = IPropertyValueStatics_CreateString( statics, h, out );
            WindowsDeleteString( h );
        }
        break;
    }
    case PropertyType_DateTime:
    {
        DateTime v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateDateTime( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_TimeSpan:
    {
        TimeSpan v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateTimeSpan( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Guid:
    {
        GUID v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateGuid( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Point:
    {
        Point v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreatePoint( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Size:
    {
        Size v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateSize( statics, v, out ) : E_FAIL;
        break;
    }
    case PropertyType_Rect:
    {
        Rect v;
        hr = br_read( &br, &v, sizeof(v) ) ? IPropertyValueStatics_CreateRect( statics, v, out ) : E_FAIL;
        break;
    }

#define DESER_FIXED_ARRAY( ptype, elem_type, creator ) \
    case ptype: \
    { \
        UINT32 count = 0; \
        elem_type dummy; \
        elem_type *arr = NULL; \
        memset( &dummy, 0, sizeof(dummy) ); \
        if (!br_read_u32( &br, &count ) || \
            count > MAX_VALUE_BYTES / sizeof(elem_type) || \
            count > (br.len - br.pos) / sizeof(elem_type)) { hr = E_FAIL; break; } \
        if (count) \
        { \
            if (!(arr = malloc( (size_t)count * sizeof(elem_type) ))) { hr = E_OUTOFMEMORY; break; } \
            br_read( &br, arr, (size_t)count * sizeof(elem_type) ); \
        } \
        hr = creator( statics, count, arr ? arr : &dummy, out ); \
        free( arr ); \
        break; \
    }

    DESER_FIXED_ARRAY( PropertyType_UInt8Array, BYTE, IPropertyValueStatics_CreateUInt8Array )
    DESER_FIXED_ARRAY( PropertyType_Int16Array, INT16, IPropertyValueStatics_CreateInt16Array )
    DESER_FIXED_ARRAY( PropertyType_UInt16Array, UINT16, IPropertyValueStatics_CreateUInt16Array )
    DESER_FIXED_ARRAY( PropertyType_Int32Array, INT32, IPropertyValueStatics_CreateInt32Array )
    DESER_FIXED_ARRAY( PropertyType_UInt32Array, UINT32, IPropertyValueStatics_CreateUInt32Array )
    DESER_FIXED_ARRAY( PropertyType_Int64Array, INT64, IPropertyValueStatics_CreateInt64Array )
    DESER_FIXED_ARRAY( PropertyType_UInt64Array, UINT64, IPropertyValueStatics_CreateUInt64Array )
    DESER_FIXED_ARRAY( PropertyType_SingleArray, FLOAT, IPropertyValueStatics_CreateSingleArray )
    DESER_FIXED_ARRAY( PropertyType_DoubleArray, DOUBLE, IPropertyValueStatics_CreateDoubleArray )
    DESER_FIXED_ARRAY( PropertyType_Char16Array, WCHAR, IPropertyValueStatics_CreateChar16Array )
    DESER_FIXED_ARRAY( PropertyType_BooleanArray, boolean, IPropertyValueStatics_CreateBooleanArray )
    DESER_FIXED_ARRAY( PropertyType_DateTimeArray, DateTime, IPropertyValueStatics_CreateDateTimeArray )
    DESER_FIXED_ARRAY( PropertyType_TimeSpanArray, TimeSpan, IPropertyValueStatics_CreateTimeSpanArray )
    DESER_FIXED_ARRAY( PropertyType_GuidArray, GUID, IPropertyValueStatics_CreateGuidArray )
    DESER_FIXED_ARRAY( PropertyType_PointArray, Point, IPropertyValueStatics_CreatePointArray )
    DESER_FIXED_ARRAY( PropertyType_SizeArray, Size, IPropertyValueStatics_CreateSizeArray )
    DESER_FIXED_ARRAY( PropertyType_RectArray, Rect, IPropertyValueStatics_CreateRectArray )
#undef DESER_FIXED_ARRAY

    case PropertyType_StringArray:
    {
        UINT32 count = 0, i;
        HSTRING dummy = NULL;
        HSTRING *arr = NULL;
        if (!br_read_u32( &br, &count ) || count > MAX_VALUE_BYTES / sizeof(UINT32)) { hr = E_FAIL; break; }
        if (count && !(arr = calloc( count, sizeof(HSTRING) ))) { hr = E_OUTOFMEMORY; break; }
        hr = S_OK;
        for (i = 0; i < count; i++)
        {
            WCHAR *s = NULL;
            UINT32 slen = 0;
            if (!br_read_wstr_len( &br, &s, &slen )) { hr = E_FAIL; break; }
            hr = WindowsCreateString( s, slen, &arr[i] );
            free( s );
            if (FAILED(hr)) break;
        }
        if (SUCCEEDED(hr)) hr = IPropertyValueStatics_CreateStringArray( statics, count, arr ? arr : &dummy, out );
        for (i = 0; i < count; i++) WindowsDeleteString( arr[i] );
        free( arr );
        break;
    }
    default:
        hr = HRESULT_FROM_WIN32( ERROR_UNSUPPORTED_TYPE );
        break;
    }

    IPropertyValueStatics_Release( statics );
    return hr;
}

static HRESULT composite_value_create_from_entries( const struct stored_entry *entries, UINT32 count, IInspectable **out );

static HRESULT serialize_inspectable_entry( const WCHAR *key, IInspectable *value, BOOL allow_composite, struct stored_entry *out )
{
    IApplicationDataCompositeInternal *comp = NULL;
    IPropertyValue *pv = NULL;
    HRESULT hr;

    memset( out, 0, sizeof(*out) );
    if (!(out->key = wcsdup( key ))) return E_OUTOFMEMORY;

    if (SUCCEEDED(IInspectable_QueryInterface( value, &IID_IApplicationDataCompositeInternal, (void **)&comp )))
    {
        if (!allow_composite)
        {
            comp->lpVtbl->Release( comp );
            stored_entry_clear( out );
            return HRESULT_FROM_WIN32( ERROR_UNSUPPORTED_TYPE );
        }
        out->kind = STORED_KIND_COMPOSITE;
        hr = comp->lpVtbl->ExportEntries( comp, &out->sub_entries, &out->sub_count );
        comp->lpVtbl->Release( comp );
        if (FAILED(hr))
        {
            stored_entry_clear( out );
            return hr;
        }
        /* Validate total composite size <= 64 KB */
        {
            size_t total = 0;
            UINT32 i;
            for (i = 0; i < out->sub_count; i++)
            {
                size_t key_bytes = (wcslen( out->sub_entries[i].key ) + 1) * sizeof(WCHAR) + 16;
                if (out->sub_entries[i].payload_len > MAX_COMPOSITE_BYTES ||
                    key_bytes > MAX_COMPOSITE_BYTES - out->sub_entries[i].payload_len ||
                    key_bytes + out->sub_entries[i].payload_len > MAX_COMPOSITE_BYTES - total)
                {
                    stored_entry_clear( out );
                    return HRESULT_FROM_WIN32( ERROR_STATE_SETTING_VALUE_SIZE_LIMIT_EXCEEDED );
                }
                total += key_bytes + out->sub_entries[i].payload_len;
            }
        }
        return S_OK;
    }

    if (FAILED(IInspectable_QueryInterface( value, &IID_IPropertyValue, (void **)&pv )))
    {
        stored_entry_clear( out );
        return HRESULT_FROM_WIN32( ERROR_UNSUPPORTED_TYPE );
    }

    out->kind = STORED_KIND_PROP;
    hr = serialize_property_value( pv, &out->prop_type, &out->payload, &out->payload_len );
    IPropertyValue_Release( pv );
    if (FAILED(hr))
    {
        stored_entry_clear( out );
        return hr;
    }
    return S_OK;
}

static HRESULT deserialize_stored_entry( const struct stored_entry *e, IInspectable **out )
{
    if (e->kind == STORED_KIND_COMPOSITE)
        return composite_value_create_from_entries( e->sub_entries, e->sub_count, out );
    return deserialize_property_value( e->prop_type, e->payload, e->payload_len, out );
}

/* =========================================================================
 * Store File Serialization (local.dat / roaming.dat)
 * ========================================================================= */

static BOOL serialize_entry( struct byte_buf *bb, const struct stored_entry *e )
{
    UINT32 i;

    if (!bb_append_wstr( bb, e->key )) return FALSE;
    if (!bb_append_u32( bb, e->kind )) return FALSE;
    if (e->kind == STORED_KIND_PROP)
    {
        if (!bb_append_u32( bb, (UINT32)e->prop_type )) return FALSE;
        if (!bb_append_u32( bb, e->payload_len )) return FALSE;
        if (!bb_append( bb, e->payload, e->payload_len )) return FALSE;
    }
    else
    {
        if (!bb_append_u32( bb, e->sub_count )) return FALSE;
        for (i = 0; i < e->sub_count; i++)
            if (!serialize_entry( bb, &e->sub_entries[i] )) return FALSE;
    }
    return TRUE;
}

static BOOL deserialize_entry( struct byte_reader *br, struct stored_entry *e, UINT32 depth )
{
    UINT32 i;

    memset( e, 0, sizeof(*e) );
    if (depth > 2) return FALSE;
    if (!br_read_wstr( br, &e->key )) return FALSE;
    if (!br_read_u32( br, &e->kind )) goto fail;
    if (e->kind == STORED_KIND_PROP)
    {
        UINT32 pt = 0;
        if (!br_read_u32( br, &pt )) goto fail;
        e->prop_type = (PropertyType)pt;
        if (!br_read_u32( br, &e->payload_len )) goto fail;
        if (e->payload_len > MAX_COMPOSITE_BYTES || e->payload_len > br->len - br->pos) goto fail;
        if (e->payload_len)
        {
            if (!(e->payload = malloc( e->payload_len ))) goto fail;
            if (!br_read( br, e->payload, e->payload_len )) goto fail;
        }
    }
    else if (e->kind == STORED_KIND_COMPOSITE && depth == 0)
    {
        UINT32 sub_count = 0;
        if (!br_read_u32( br, &sub_count )) goto fail;
        if (sub_count > 4096) goto fail;
        if (sub_count)
        {
            if (!(e->sub_entries = calloc( sub_count, sizeof(*e->sub_entries) ))) goto fail;
            for (i = 0; i < sub_count; i++)
            {
                if (!deserialize_entry( br, &e->sub_entries[i], depth + 1 )) goto fail;
                e->sub_count = i + 1;
            }
        }
    }
    else goto fail;

    return TRUE;
fail:
    stored_entry_clear( e );
    return FALSE;
}

static BOOL serialize_node( struct byte_buf *bb, const struct container_node *node )
{
    UINT32 i;

    if (!bb_append_wstr( bb, node->name )) return FALSE;
    if (!bb_append_u32( bb, node->value_count )) return FALSE;
    for (i = 0; i < node->value_count; i++)
        if (!serialize_entry( bb, &node->values[i] )) return FALSE;
    if (!bb_append_u32( bb, node->child_count )) return FALSE;
    for (i = 0; i < node->child_count; i++)
        if (!serialize_node( bb, node->children[i] )) return FALSE;
    return TRUE;
}

static struct container_node *deserialize_node( struct byte_reader *br, UINT32 depth )
{
    struct container_node *node;
    UINT32 i, vcount = 0, ccount = 0;

    if (depth > MAX_DEPTH + 1) return NULL;
    if (!(node = calloc( 1, sizeof(*node) ))) return NULL;
    if (!br_read_wstr( br, &node->name )) goto fail;
    if (!br_read_u32( br, &vcount ) || vcount > 16384) goto fail;
    if (vcount)
    {
        if (!(node->values = calloc( vcount, sizeof(*node->values) ))) goto fail;
        for (i = 0; i < vcount; i++)
        {
            if (!deserialize_entry( br, &node->values[i], 0 )) goto fail;
            node->value_count = i + 1;
        }
    }
    if (!br_read_u32( br, &ccount ) || ccount > 4096) goto fail;
    if (ccount)
    {
        if (!(node->children = calloc( ccount, sizeof(*node->children) ))) goto fail;
        for (i = 0; i < ccount; i++)
        {
            if (!(node->children[i] = deserialize_node( br, depth + 1 ))) goto fail;
            node->child_count = i + 1;
        }
    }
    return node;
fail:
    container_node_free( node );
    return NULL;
}

static WCHAR *store_file_path( const WCHAR *settings_dir, ApplicationDataLocality locality )
{
    const WCHAR *fname = (locality == ApplicationDataLocality_Roaming) ? L"roaming.dat" : L"local.dat";
    size_t len = wcslen( settings_dir ) + wcslen( fname ) + 4;
    WCHAR *path = malloc( len * sizeof(WCHAR) );
    if (!path) return NULL;
    swprintf( path, len, L"%s\\%s", settings_dir, fname );
    return path;
}

static HRESULT lock_settings_mutex( const WCHAR *pfn, HANDLE *out_mutex )
{
    WCHAR name[256];
    HANDLE mutex;
    DWORD wait;

    *out_mutex = NULL;
    swprintf( name, ARRAY_SIZE(name), L"Local\\WineAppData_%s", pfn );
    mutex = CreateMutexW( NULL, FALSE, name );
    if (!mutex) return HRESULT_FROM_WIN32( GetLastError() );
    wait = WaitForSingleObject( mutex, INFINITE );
    if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED)
    {
        DWORD err = GetLastError();
        CloseHandle( mutex );
        return err ? HRESULT_FROM_WIN32( err ) : E_FAIL;
    }
    *out_mutex = mutex;
    return S_OK;
}

static void unlock_settings_mutex( HANDLE mutex )
{
    if (mutex)
    {
        ReleaseMutex( mutex );
        CloseHandle( mutex );
    }
}

static HRESULT store_load_locked( const WCHAR *settings_dir, ApplicationDataLocality locality,
        struct container_node **out_root )
{
    WCHAR *path = store_file_path( settings_dir, locality );
    HANDLE hfile;
    LARGE_INTEGER sz;
    BYTE *buf = NULL;
    DWORD read_bytes = 0;
    struct container_node *root = NULL;
    HRESULT hr = S_OK;

    *out_root = NULL;
    if (!path) return E_OUTOFMEMORY;
    hfile = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
    free( path );
    if (hfile == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
        {
            *out_root = container_node_new( L"" );
            return *out_root ? S_OK : E_OUTOFMEMORY;
        }
        return HRESULT_FROM_WIN32( err );
    }

    if (!GetFileSizeEx( hfile, &sz ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        CloseHandle( hfile );
        return hr;
    }
    if (sz.QuadPart == 0)
    {
        CloseHandle( hfile );
        *out_root = container_node_new( L"" );
        return *out_root ? S_OK : E_OUTOFMEMORY;
    }
    if (sz.QuadPart < 8 || sz.QuadPart > 16 * 1024 * 1024)
    {
        CloseHandle( hfile );
        return HRESULT_FROM_WIN32( ERROR_FILE_CORRUPT );
    }
    if (!(buf = malloc( (size_t)sz.QuadPart )))
    {
        CloseHandle( hfile );
        return E_OUTOFMEMORY;
    }
    if (!ReadFile( hfile, buf, (DWORD)sz.QuadPart, &read_bytes, NULL ))
    {
        hr = HRESULT_FROM_WIN32( GetLastError() );
        free( buf );
        CloseHandle( hfile );
        return hr;
    }
    CloseHandle( hfile );
    if (read_bytes != (DWORD)sz.QuadPart)
    {
        free( buf );
        return E_FAIL;
    }

    {
        struct byte_reader br = { buf, read_bytes, 0 };
        UINT32 magic = 0, ver = 0;
        if (br_read_u32( &br, &magic ) && br_read_u32( &br, &ver ) &&
            magic == STORE_MAGIC && ver == STORE_VERSION)
        {
            root = deserialize_node( &br, 0 );
        }
    }
    free( buf );
    if (!root) return HRESULT_FROM_WIN32( ERROR_FILE_CORRUPT );
    *out_root = root;
    return S_OK;
}

static LONG settings_tmp_seq = 0;

static HRESULT store_save_locked( const WCHAR *settings_dir, ApplicationDataLocality locality, const struct container_node *root )
{
    struct byte_buf bb = {0};
    WCHAR *path, *tmp;
    HANDLE hfile = INVALID_HANDLE_VALUE;
    HRESULT hr = S_OK;
    int attempt;

    if (!bb_append_u32( &bb, STORE_MAGIC ) || !bb_append_u32( &bb, STORE_VERSION ) || !serialize_node( &bb, root ))
    {
        free( bb.data );
        return E_OUTOFMEMORY;
    }
    if (bb.len > MAXDWORD)
    {
        free( bb.data );
        return E_OUTOFMEMORY;
    }

    if (!(path = store_file_path( settings_dir, locality )))
    {
        free( bb.data );
        return E_OUTOFMEMORY;
    }
    if (!(tmp = malloc( (wcslen( path ) + 48) * sizeof(WCHAR) )))
    {
        free( path );
        free( bb.data );
        return E_OUTOFMEMORY;
    }

    CreateDirectoryW( settings_dir, NULL );
    for (attempt = 0; attempt < 16; attempt++)
    {
        LONG seq = InterlockedIncrement( &settings_tmp_seq );
        swprintf( tmp, wcslen( path ) + 48, L"%s.tmp.%lu.%lu.%ld", path,
                  GetCurrentProcessId(), GetCurrentThreadId(), seq );
        hfile = CreateFileW( tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL );
        if (hfile != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_FILE_EXISTS)
        {
            hr = HRESULT_FROM_WIN32( GetLastError() );
            break;
        }
    }
    if (hfile == INVALID_HANDLE_VALUE)
    {
        if (SUCCEEDED(hr)) hr = HRESULT_FROM_WIN32( ERROR_FILE_EXISTS );
    }
    else
    {
        size_t off = 0;
        while (off < bb.len)
        {
            DWORD chunk = (DWORD)(bb.len - off);
            DWORD written = 0;
            if (!WriteFile( hfile, bb.data + off, chunk, &written, NULL ))
            {
                DWORD err = GetLastError();
                hr = err ? HRESULT_FROM_WIN32( err ) : E_FAIL;
                break;
            }
            if (!written)
            {
                hr = E_FAIL;
                break;
            }
            off += written;
        }
        if (SUCCEEDED(hr) && !FlushFileBuffers( hfile ))
        {
            DWORD err = GetLastError();
            hr = err ? HRESULT_FROM_WIN32( err ) : E_FAIL;
        }
        CloseHandle( hfile );
        if (SUCCEEDED(hr) && !MoveFileExW( tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ))
            hr = HRESULT_FROM_WIN32( GetLastError() );
        if (FAILED(hr)) DeleteFileW( tmp );
    }

    free( tmp );
    free( path );
    free( bb.data );
    return hr;
}

static struct container_node *node_find_or_create_path( struct container_node *root, const WCHAR *rel_path, BOOL create )
{
    struct container_node *cur = root;
    const WCHAR *seg = rel_path;

    if (!rel_path || !rel_path[0]) return root;

    for (;;)
    {
        const WCHAR *sep = wcschr( seg, '\\' );
        size_t slen = sep ? (size_t)(sep - seg) : wcslen( seg );
        WCHAR seg_name[MAX_KEY_CHARS + 2];
        UINT32 i;
        struct container_node *found = NULL;

        if (!slen || slen > MAX_KEY_CHARS) return NULL;
        memcpy( seg_name, seg, slen * sizeof(WCHAR) );
        seg_name[slen] = 0;

        for (i = 0; i < cur->child_count; i++)
        {
            if (keys_equal_ci( cur->children[i]->name, seg_name ))
            {
                found = cur->children[i];
                break;
            }
        }
        if (!found)
        {
            struct container_node **arr;
            if (!create) return NULL;
            if (!(found = container_node_new( seg_name ))) return NULL;
            if (!(arr = realloc( cur->children, (cur->child_count + 1) * sizeof(*arr) )))
            {
                container_node_free( found );
                return NULL;
            }
            cur->children = arr;
            cur->children[cur->child_count++] = found;
        }
        cur = found;
        if (!sep) break;
        seg = sep + 1;
    }
    return cur;
}

static BOOL node_delete_child_path( struct container_node *base, const WCHAR *rel_path )
{
    const WCHAR *last_sep = wcsrchr( rel_path, '\\' );
    struct container_node *parent = base;
    const WCHAR *leaf = rel_path;
    UINT32 i;

    if (last_sep)
    {
        size_t plen = last_sep - rel_path;
        WCHAR *parent_rel = malloc( (plen + 1) * sizeof(WCHAR) );
        if (!parent_rel) return FALSE;
        memcpy( parent_rel, rel_path, plen * sizeof(WCHAR) );
        parent_rel[plen] = 0;
        parent = node_find_or_create_path( base, parent_rel, FALSE );
        free( parent_rel );
        if (!parent) return FALSE;
        leaf = last_sep + 1;
    }

    for (i = 0; i < parent->child_count; i++)
    {
        if (keys_equal_ci( parent->children[i]->name, leaf ))
        {
            container_node_free( parent->children[i] );
            memmove( &parent->children[i], &parent->children[i + 1],
                     (parent->child_count - i - 1) * sizeof(*parent->children) );
            parent->child_count--;
            return TRUE;
        }
    }
    return FALSE;
}

HRESULT appdata_settings_clear_locality( const WCHAR *settings_dir, const WCHAR *pfn, ApplicationDataLocality locality )
{
    HANDLE mutex = NULL;
    struct container_node *empty;
    HRESULT hr;

    if (FAILED(hr = lock_settings_mutex( pfn, &mutex ))) return hr;
    if (!(empty = container_node_new( L"" )))
    {
        unlock_settings_mutex( mutex );
        return E_OUTOFMEMORY;
    }
    hr = store_save_locked( settings_dir, locality, empty );
    container_node_free( empty );
    unlock_settings_mutex( mutex );
    return hr;
}

/* =========================================================================
 * IMapChangedEventArgs<HSTRING>
 * ========================================================================= */

struct map_changed_args
{
    IMapChangedEventArgs_HSTRING iface;
    IUnknown *ftm;
    LONG ref;
    CollectionChange change;
    HSTRING key;
};

static inline struct map_changed_args *impl_from_mca( IMapChangedEventArgs_HSTRING *iface )
{
    return CONTAINING_RECORD( iface, struct map_changed_args, iface );
}

static HRESULT WINAPI mca_QueryInterface( IMapChangedEventArgs_HSTRING *iface, REFIID iid, void **out )
{
    struct map_changed_args *impl = impl_from_mca( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IMapChangedEventArgs_HSTRING ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mca_AddRef( IMapChangedEventArgs_HSTRING *iface )
{
    struct map_changed_args *impl = impl_from_mca( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI mca_Release( IMapChangedEventArgs_HSTRING *iface )
{
    struct map_changed_args *impl = impl_from_mca( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->key );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI mca_GetIids( IMapChangedEventArgs_HSTRING *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IMapChangedEventArgs_HSTRING };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI mca_GetRuntimeClassName( IMapChangedEventArgs_HSTRING *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IMapChangedEventArgs`1<String>", name );
}

static HRESULT WINAPI mca_GetTrustLevel( IMapChangedEventArgs_HSTRING *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI mca_get_CollectionChanged( IMapChangedEventArgs_HSTRING *iface, CollectionChange *value )
{
    struct map_changed_args *impl = impl_from_mca( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->change;
    return S_OK;
}

static HRESULT WINAPI mca_get_Key( IMapChangedEventArgs_HSTRING *iface, HSTRING *key )
{
    struct map_changed_args *impl = impl_from_mca( iface );
    if (!key) return E_INVALIDARG;
    return WindowsDuplicateString( impl->key, key );
}

static const IMapChangedEventArgs_HSTRINGVtbl mca_vtbl =
{
    mca_QueryInterface, mca_AddRef, mca_Release,
    mca_GetIids, mca_GetRuntimeClassName, mca_GetTrustLevel,
    mca_get_CollectionChanged, mca_get_Key,
};

static IMapChangedEventArgs_HSTRING *map_changed_args_create( CollectionChange change, HSTRING key )
{
    struct map_changed_args *impl = calloc( 1, sizeof(*impl) );
    if (!impl) return NULL;
    impl->iface.lpVtbl = &mca_vtbl;
    impl->ref = 1;
    impl->change = change;
    if (key) WindowsDuplicateString( key, &impl->key );
    appdata_module_lock();
    return &impl->iface;
}

/* =========================================================================
 * IKeyValuePair<HSTRING, IInspectable*> & IIterator & IMapView
 * ========================================================================= */

struct prop_kvp
{
    IKeyValuePair_HSTRING_IInspectable iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    IInspectable *value;
};

static inline struct prop_kvp *impl_from_pkvp( IKeyValuePair_HSTRING_IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct prop_kvp, iface );
}

static HRESULT WINAPI pkvp_QueryInterface( IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    struct prop_kvp *impl = impl_from_pkvp( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IKeyValuePair_HSTRING_IInspectable ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pkvp_AddRef( IKeyValuePair_HSTRING_IInspectable *iface )
{
    struct prop_kvp *impl = impl_from_pkvp( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI pkvp_Release( IKeyValuePair_HSTRING_IInspectable *iface )
{
    struct prop_kvp *impl = impl_from_pkvp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->key );
        if (impl->value) IInspectable_Release( impl->value );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI pkvp_GetIids( IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IKeyValuePair_HSTRING_IInspectable };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI pkvp_GetRuntimeClassName( IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IKeyValuePair`2<String, Object>", name );
}

static HRESULT WINAPI pkvp_GetTrustLevel( IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pkvp_get_Key( IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *key )
{
    struct prop_kvp *impl = impl_from_pkvp( iface );
    if (!key) return E_INVALIDARG;
    return WindowsDuplicateString( impl->key, key );
}

static HRESULT WINAPI pkvp_get_Value( IKeyValuePair_HSTRING_IInspectable *iface, IInspectable **value )
{
    struct prop_kvp *impl = impl_from_pkvp( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->value;
    if (*value) IInspectable_AddRef( *value );
    return S_OK;
}

static const IKeyValuePair_HSTRING_IInspectableVtbl pkvp_vtbl =
{
    pkvp_QueryInterface, pkvp_AddRef, pkvp_Release,
    pkvp_GetIids, pkvp_GetRuntimeClassName, pkvp_GetTrustLevel,
    pkvp_get_Key, pkvp_get_Value,
};

static HRESULT prop_kvp_create( const WCHAR *key, IInspectable *val, IKeyValuePair_HSTRING_IInspectable **out )
{
    struct prop_kvp *impl;
    HRESULT hr;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &pkvp_vtbl;
    impl->ref = 1;
    if (FAILED(hr = WindowsCreateString( key, wcslen( key ), &impl->key )))
    {
        free( impl );
        return hr;
    }
    impl->value = val;
    if (val) IInspectable_AddRef( val );
    appdata_module_lock();
    *out = &impl->iface;
    return S_OK;
}

struct prop_iter
{
    IIterator_IKeyValuePair_HSTRING_IInspectable iface;
    IUnknown *ftm;
    LONG ref;
    struct stored_entry *entries;
    UINT32 count;
    UINT32 index;
};

static inline struct prop_iter *impl_from_piter( IIterator_IKeyValuePair_HSTRING_IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct prop_iter, iface );
}

static HRESULT WINAPI piter_QueryInterface( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    struct prop_iter *impl = impl_from_piter( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IIterator_IKeyValuePair_HSTRING_IInspectable ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI piter_AddRef( IIterator_IKeyValuePair_HSTRING_IInspectable *iface )
{
    struct prop_iter *impl = impl_from_piter( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI piter_Release( IIterator_IKeyValuePair_HSTRING_IInspectable *iface )
{
    struct prop_iter *impl = impl_from_piter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++) stored_entry_clear( &impl->entries[i] );
        free( impl->entries );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI piter_GetIids( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_IInspectable };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI piter_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Object>>", name );
}

static HRESULT WINAPI piter_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI piter_get_Current( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, IKeyValuePair_HSTRING_IInspectable **value )
{
    struct prop_iter *impl = impl_from_piter( iface );
    IInspectable *val = NULL;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    if (FAILED(hr = deserialize_stored_entry( &impl->entries[impl->index], &val ))) return hr;
    hr = prop_kvp_create( impl->entries[impl->index].key, val, value );
    if (val) IInspectable_Release( val );
    return hr;
}

static HRESULT WINAPI piter_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, boolean *value )
{
    struct prop_iter *impl = impl_from_piter( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI piter_MoveNext( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, boolean *value )
{
    struct prop_iter *impl = impl_from_piter( iface );
    if (!value) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI piter_GetMany( IIterator_IKeyValuePair_HSTRING_IInspectable *iface, UINT32 items_size,
        IKeyValuePair_HSTRING_IInspectable **items, UINT32 *value )
{
    struct prop_iter *impl = impl_from_piter( iface );
    UINT32 n = 0;

    if (!value) return E_INVALIDARG;
    *value = 0;
    if (items_size && !items) return E_INVALIDARG;
    while (n < items_size && impl->index < impl->count)
    {
        HRESULT hr = piter_get_Current( iface, &items[n] );
        if (FAILED(hr))
        {
            UINT32 j;
            for (j = 0; j < n; j++) IKeyValuePair_HSTRING_IInspectable_Release( items[j] );
            return hr;
        }
        impl->index++;
        n++;
    }
    *value = n;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_IInspectableVtbl piter_vtbl =
{
    piter_QueryInterface, piter_AddRef, piter_Release,
    piter_GetIids, piter_GetRuntimeClassName, piter_GetTrustLevel,
    piter_get_Current, piter_get_HasCurrent, piter_MoveNext, piter_GetMany,
};

static HRESULT prop_iter_create( const struct stored_entry *entries, UINT32 count,
        IIterator_IKeyValuePair_HSTRING_IInspectable **out )
{
    struct prop_iter *impl;
    UINT32 i;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->iface.lpVtbl = &piter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->entries = calloc( count, sizeof(*impl->entries) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        impl->count = count;
        for (i = 0; i < count; i++)
        {
            HRESULT hr = stored_entry_clone( &entries[i], &impl->entries[i] );
            if (FAILED(hr))
            {
                UINT32 j;
                for (j = 0; j < i; j++) stored_entry_clear( &impl->entries[j] );
                free( impl->entries );
                free( impl );
                return hr;
            }
        }
    }
    appdata_module_lock();
    *out = &impl->iface;
    return S_OK;
}

struct prop_map_view
{
    IMapView_HSTRING_IInspectable IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    struct stored_entry *entries;
    UINT32 count;
};

static inline struct prop_map_view *impl_from_pmv( IMapView_HSTRING_IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct prop_map_view, IMapView_iface );
}

static HRESULT prop_map_view_create( const struct stored_entry *entries, UINT32 count, IMapView_HSTRING_IInspectable **out );

static HRESULT WINAPI pmv_QueryInterface( IMapView_HSTRING_IInspectable *iface, REFIID iid, void **out )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IMapView_HSTRING_IInspectable ))
    {
        *out = &impl->IMapView_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable ))
    {
        *out = &impl->IIterable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI pmv_AddRef( IMapView_HSTRING_IInspectable *iface )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI pmv_Release( IMapView_HSTRING_IInspectable *iface )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++) stored_entry_clear( &impl->entries[i] );
        free( impl->entries );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI pmv_GetIids( IMapView_HSTRING_IInspectable *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IMapView_HSTRING_IInspectable, IID_IIterable_IKeyValuePair_HSTRING_IInspectable };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI pmv_GetRuntimeClassName( IMapView_HSTRING_IInspectable *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IMapView`2<String, Object>", name );
}

static HRESULT WINAPI pmv_GetTrustLevel( IMapView_HSTRING_IInspectable *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI pmv_Lookup( IMapView_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    const WCHAR *k = NULL;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!validate_key( key, &k )) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->entries[i].key, k ))
            return deserialize_stored_entry( &impl->entries[i], value );
    }
    return S_OK; /* storage settings view: missing key -> S_OK + NULL */
}

static HRESULT WINAPI pmv_get_Size( IMapView_HSTRING_IInspectable *iface, unsigned int *size )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    if (!size) return E_INVALIDARG;
    *size = impl->count;
    return S_OK;
}

static HRESULT WINAPI pmv_HasKey( IMapView_HSTRING_IInspectable *iface, HSTRING key, boolean *found )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    const WCHAR *k = NULL;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    if (!validate_key( key, &k )) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->entries[i].key, k ))
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI pmv_Split( IMapView_HSTRING_IInspectable *iface,
        IMapView_HSTRING_IInspectable **first, IMapView_HSTRING_IInspectable **second )
{
    struct prop_map_view *impl = impl_from_pmv( iface );
    UINT32 mid;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    if (impl->count < 2) return S_OK;
    mid = impl->count / 2;
    if (FAILED(hr = prop_map_view_create( impl->entries, mid, first ))) return hr;
    if (FAILED(hr = prop_map_view_create( impl->entries + mid, impl->count - mid, second )))
    {
        IMapView_HSTRING_IInspectable_Release( *first );
        *first = NULL;
    }
    return hr;
}

static const IMapView_HSTRING_IInspectableVtbl pmv_vtbl =
{
    pmv_QueryInterface, pmv_AddRef, pmv_Release,
    pmv_GetIids, pmv_GetRuntimeClassName, pmv_GetTrustLevel,
    pmv_Lookup, pmv_get_Size, pmv_HasKey, pmv_Split,
};

DEFINE_IINSPECTABLE_( pmv_iter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct prop_map_view, impl_from_pmv_iter, IIterable_iface, &impl->IMapView_iface )

static HRESULT WINAPI pmv_iter_First( IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        IIterator_IKeyValuePair_HSTRING_IInspectable **value )
{
    struct prop_map_view *impl = impl_from_pmv_iter( iface );
    if (!value) return E_INVALIDARG;
    return prop_iter_create( impl->entries, impl->count, value );
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl pmv_iter_vtbl =
{
    pmv_iter_QueryInterface, pmv_iter_AddRef, pmv_iter_Release,
    pmv_iter_GetIids, pmv_iter_GetRuntimeClassName, pmv_iter_GetTrustLevel,
    pmv_iter_First,
};

static HRESULT prop_map_view_create( const struct stored_entry *entries, UINT32 count, IMapView_HSTRING_IInspectable **out )
{
    struct prop_map_view *impl;
    UINT32 i;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMapView_iface.lpVtbl = &pmv_vtbl;
    impl->IIterable_iface.lpVtbl = &pmv_iter_vtbl;
    impl->ref = 1;
    if (count)
    {
        if (!(impl->entries = calloc( count, sizeof(*impl->entries) )))
        {
            free( impl );
            return E_OUTOFMEMORY;
        }
        impl->count = count;
        for (i = 0; i < count; i++)
        {
            HRESULT hr = stored_entry_clone( &entries[i], &impl->entries[i] );
            if (FAILED(hr))
            {
                UINT32 j;
                for (j = 0; j < i; j++) stored_entry_clear( &impl->entries[j] );
                free( impl->entries );
                free( impl );
                return hr;
            }
        }
    }
    appdata_module_lock();
    *out = &impl->IMapView_iface;
    return S_OK;
}

/* =========================================================================
 * Shared Observable Map Event List Helper
 * ========================================================================= */

struct map_event_entry
{
    INT64 token;
    IMapChangedEventHandler_HSTRING_IInspectable *handler;
};

struct map_events
{
    INT64 next_token;
    struct map_event_entry *items;
    size_t count;
    size_t cap;
};

static void map_events_free( struct map_events *ev )
{
    size_t i;
    for (i = 0; i < ev->count; i++)
        IMapChangedEventHandler_HSTRING_IInspectable_Release( ev->items[i].handler );
    free( ev->items );
    memset( ev, 0, sizeof(*ev) );
}

static HRESULT map_events_add( struct map_events *ev, IMapChangedEventHandler_HSTRING_IInspectable *handler, EventRegistrationToken *token )
{
    if (!handler || !token) return E_INVALIDARG;
    if (ev->count == ev->cap)
    {
        size_t new_cap = ev->cap ? ev->cap * 2 : 4;
        struct map_event_entry *arr = realloc( ev->items, new_cap * sizeof(*arr) );
        if (!arr) return E_OUTOFMEMORY;
        ev->items = arr;
        ev->cap = new_cap;
    }
    ev->items[ev->count].token = ++ev->next_token;
    ev->items[ev->count].handler = handler;
    IMapChangedEventHandler_HSTRING_IInspectable_AddRef( handler );
    token->value = ev->items[ev->count].token;
    ev->count++;
    return S_OK;
}

static IMapChangedEventHandler_HSTRING_IInspectable *map_events_remove( struct map_events *ev, EventRegistrationToken token )
{
    size_t i;
    for (i = 0; i < ev->count; i++)
    {
        if (ev->items[i].token == token.value)
        {
            IMapChangedEventHandler_HSTRING_IInspectable *h = ev->items[i].handler;
            memmove( &ev->items[i], &ev->items[i + 1], (ev->count - i - 1) * sizeof(*ev->items) );
            ev->count--;
            return h;
        }
    }
    return NULL;
}

static void map_events_fire( CRITICAL_SECTION *cs, struct map_events *ev,
        IObservableMap_HSTRING_IInspectable *sender, CollectionChange change, HSTRING key )
{
    IMapChangedEventHandler_HSTRING_IInspectable **snap = NULL;
    IMapChangedEventArgs_HSTRING *args;
    size_t i, count = 0;

    EnterCriticalSection( cs );
    count = ev->count;
    if (count && (snap = malloc( count * sizeof(*snap) )))
    {
        for (i = 0; i < count; i++)
        {
            snap[i] = ev->items[i].handler;
            IMapChangedEventHandler_HSTRING_IInspectable_AddRef( snap[i] );
        }
    }
    LeaveCriticalSection( cs );

    if (!snap) return;
    args = map_changed_args_create( change, key );
    if (args)
    {
        IObservableMap_HSTRING_IInspectable_AddRef( sender );
        for (i = 0; i < count; i++)
            IMapChangedEventHandler_HSTRING_IInspectable_Invoke( snap[i], sender, args );
        IObservableMap_HSTRING_IInspectable_Release( sender );
        IMapChangedEventArgs_HSTRING_Release( args );
    }
    for (i = 0; i < count; i++)
        IMapChangedEventHandler_HSTRING_IInspectable_Release( snap[i] );
    free( snap );
}

/* =========================================================================
 * ApplicationDataCompositeValue (in-memory IPropertySet, rejects nested composites)
 * ========================================================================= */

struct composite_value
{
    IPropertySet IPropertySet_iface;
    IObservableMap_HSTRING_IInspectable IObservableMap_iface;
    IMap_HSTRING_IInspectable IMap_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IApplicationDataCompositeInternal IInternal_iface;
    IUnknown *ftm;
    LONG ref;

    CRITICAL_SECTION cs;
    struct stored_entry *entries;
    UINT32 count;
    struct map_events events;
};

static inline struct composite_value *impl_from_comp_ps( IPropertySet *iface )
{
    return CONTAINING_RECORD( iface, struct composite_value, IPropertySet_iface );
}

static HRESULT WINAPI comp_QueryInterface( IPropertySet *iface, REFIID iid, void **out )
{
    struct composite_value *impl = impl_from_comp_ps( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IPropertySet ))
    {
        *out = &impl->IPropertySet_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IObservableMap_HSTRING_IInspectable ))
    {
        *out = &impl->IObservableMap_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMap_HSTRING_IInspectable ))
    {
        *out = &impl->IMap_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable ))
    {
        *out = &impl->IIterable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IApplicationDataCompositeInternal ))
    {
        *out = &impl->IInternal_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI comp_AddRef( IPropertySet *iface )
{
    struct composite_value *impl = impl_from_comp_ps( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI comp_Release( IPropertySet *iface )
{
    struct composite_value *impl = impl_from_comp_ps( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        InterlockedIncrement( &impl->ref );
        map_events_free( &impl->events );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++) stored_entry_clear( &impl->entries[i] );
        free( impl->entries );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI comp_GetIids( IPropertySet *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IPropertySet,
        IID_IObservableMap_HSTRING_IInspectable,
        IID_IMap_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI comp_GetRuntimeClassName( IPropertySet *iface, HSTRING *name )
{
    return appdata_make_hstring( RuntimeClass_Windows_Storage_ApplicationDataCompositeValue, name );
}

static HRESULT WINAPI comp_GetTrustLevel( IPropertySet *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static const IPropertySetVtbl comp_ps_vtbl =
{
    comp_QueryInterface, comp_AddRef, comp_Release,
    comp_GetIids, comp_GetRuntimeClassName, comp_GetTrustLevel,
};

DEFINE_IINSPECTABLE_( comp_obs, IObservableMap_HSTRING_IInspectable, struct composite_value, impl_from_comp_obs, IObservableMap_iface, &impl->IPropertySet_iface )

static HRESULT WINAPI comp_obs_add_MapChanged( IObservableMap_HSTRING_IInspectable *iface,
        IMapChangedEventHandler_HSTRING_IInspectable *handler, EventRegistrationToken *token )
{
    struct composite_value *impl = impl_from_comp_obs( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = map_events_add( &impl->events, handler, token );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI comp_obs_remove_MapChanged( IObservableMap_HSTRING_IInspectable *iface, EventRegistrationToken token )
{
    struct composite_value *impl = impl_from_comp_obs( iface );
    IMapChangedEventHandler_HSTRING_IInspectable *removed;
    EnterCriticalSection( &impl->cs );
    removed = map_events_remove( &impl->events, token );
    LeaveCriticalSection( &impl->cs );
    if (removed) IMapChangedEventHandler_HSTRING_IInspectable_Release( removed );
    return S_OK;
}

static const IObservableMap_HSTRING_IInspectableVtbl comp_obs_vtbl =
{
    comp_obs_QueryInterface, comp_obs_AddRef, comp_obs_Release,
    comp_obs_GetIids, comp_obs_GetRuntimeClassName, comp_obs_GetTrustLevel,
    comp_obs_add_MapChanged, comp_obs_remove_MapChanged,
};

DEFINE_IINSPECTABLE_( comp_map, IMap_HSTRING_IInspectable, struct composite_value, impl_from_comp_map, IMap_iface, &impl->IPropertySet_iface )

static HRESULT WINAPI comp_map_Lookup( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    const WCHAR *k = NULL;
    struct stored_entry copy = {0};
    BOOL found = FALSE;
    UINT32 i;
    HRESULT hr = S_OK;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!validate_key( key, &k )) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->entries[i].key, k ))
        {
            hr = stored_entry_clone( &impl->entries[i], &copy );
            found = TRUE;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (!found) return S_OK; /* missing key -> S_OK + NULL */
    if (SUCCEEDED(hr)) hr = deserialize_stored_entry( &copy, value );
    stored_entry_clear( &copy );
    return hr;
}

static HRESULT WINAPI comp_map_get_Size( IMap_HSTRING_IInspectable *iface, unsigned int *size )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    if (!size) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    *size = impl->count;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI comp_map_HasKey( IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    const WCHAR *k = NULL;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    if (!validate_key( key, &k )) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->entries[i].key, k ))
        {
            *found = TRUE;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static HRESULT WINAPI comp_map_GetView( IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    HRESULT hr;
    if (!view) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    hr = prop_map_view_create( impl->entries, impl->count, view );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI comp_map_Insert( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable *value, boolean *replaced )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    const WCHAR *k = NULL;
    struct stored_entry entry = {0};
    UINT32 i;
    HRESULT hr;

    if (!replaced) return E_INVALIDARG;
    *replaced = FALSE;
    if (!validate_key( key, &k )) return E_INVALIDARG;

    if (!value)
    {
        /* Insert(key, NULL) removes key if present, sets *replaced = FALSE */
        BOOL removed = FALSE;
        EnterCriticalSection( &impl->cs );
        for (i = 0; i < impl->count; i++)
        {
            if (keys_equal_ci( impl->entries[i].key, k ))
            {
                stored_entry_clear( &impl->entries[i] );
                memmove( &impl->entries[i], &impl->entries[i + 1], (impl->count - i - 1) * sizeof(*impl->entries) );
                impl->count--;
                removed = TRUE;
                break;
            }
        }
        LeaveCriticalSection( &impl->cs );
        if (removed) map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface, CollectionChange_ItemRemoved, key );
        return S_OK;
    }

    /* Nested composite values are strictly rejected with 0x8007065E */
    if (FAILED(hr = serialize_inspectable_entry( k, value, FALSE, &entry )))
        return hr;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->entries[i].key, k ))
        {
            stored_entry_clear( &impl->entries[i] );
            impl->entries[i] = entry;
            *replaced = TRUE;
            break;
        }
    }
    if (!*replaced)
    {
        struct stored_entry *arr = realloc( impl->entries, (impl->count + 1) * sizeof(*arr) );
        if (!arr)
        {
            LeaveCriticalSection( &impl->cs );
            stored_entry_clear( &entry );
            return E_OUTOFMEMORY;
        }
        impl->entries = arr;
        impl->entries[impl->count++] = entry;
    }
    LeaveCriticalSection( &impl->cs );

    map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface,
                     *replaced ? CollectionChange_ItemChanged : CollectionChange_ItemInserted, key );
    return S_OK;
}

static HRESULT WINAPI comp_map_Remove( IMap_HSTRING_IInspectable *iface, HSTRING key )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    const WCHAR *k = NULL;
    BOOL removed = FALSE;
    UINT32 i;

    if (!validate_key( key, &k )) return E_INVALIDARG;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->entries[i].key, k ))
        {
            stored_entry_clear( &impl->entries[i] );
            memmove( &impl->entries[i], &impl->entries[i + 1], (impl->count - i - 1) * sizeof(*impl->entries) );
            impl->count--;
            removed = TRUE;
            break;
        }
    }
    LeaveCriticalSection( &impl->cs );

    if (removed) map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface, CollectionChange_ItemRemoved, key );
    return S_OK; /* idempotent when key absent */
}

static HRESULT WINAPI comp_map_Clear( IMap_HSTRING_IInspectable *iface )
{
    struct composite_value *impl = impl_from_comp_map( iface );
    UINT32 i;

    EnterCriticalSection( &impl->cs );
    for (i = 0; i < impl->count; i++) stored_entry_clear( &impl->entries[i] );
    free( impl->entries );
    impl->entries = NULL;
    impl->count = 0;
    LeaveCriticalSection( &impl->cs );

    map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface, CollectionChange_Reset, NULL );
    return S_OK;
}

static const IMap_HSTRING_IInspectableVtbl comp_map_vtbl =
{
    comp_map_QueryInterface, comp_map_AddRef, comp_map_Release,
    comp_map_GetIids, comp_map_GetRuntimeClassName, comp_map_GetTrustLevel,
    comp_map_Lookup, comp_map_get_Size, comp_map_HasKey, comp_map_GetView,
    comp_map_Insert, comp_map_Remove, comp_map_Clear,
};

DEFINE_IINSPECTABLE_( comp_iter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct composite_value, impl_from_comp_iter, IIterable_iface, &impl->IPropertySet_iface )

static HRESULT WINAPI comp_iter_First( IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        IIterator_IKeyValuePair_HSTRING_IInspectable **value )
{
    struct composite_value *impl = impl_from_comp_iter( iface );
    HRESULT hr;
    if (!value) return E_INVALIDARG;
    EnterCriticalSection( &impl->cs );
    hr = prop_iter_create( impl->entries, impl->count, value );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl comp_iter_vtbl =
{
    comp_iter_QueryInterface, comp_iter_AddRef, comp_iter_Release,
    comp_iter_GetIids, comp_iter_GetRuntimeClassName, comp_iter_GetTrustLevel,
    comp_iter_First,
};

static HRESULT WINAPI comp_int_QueryInterface( IApplicationDataCompositeInternal *iface, REFIID iid, void **out )
{
    struct composite_value *impl = CONTAINING_RECORD( iface, struct composite_value, IInternal_iface );
    return IPropertySet_QueryInterface( &impl->IPropertySet_iface, iid, out );
}

static ULONG WINAPI comp_int_AddRef( IApplicationDataCompositeInternal *iface )
{
    struct composite_value *impl = CONTAINING_RECORD( iface, struct composite_value, IInternal_iface );
    return IPropertySet_AddRef( &impl->IPropertySet_iface );
}

static ULONG WINAPI comp_int_Release( IApplicationDataCompositeInternal *iface )
{
    struct composite_value *impl = CONTAINING_RECORD( iface, struct composite_value, IInternal_iface );
    return IPropertySet_Release( &impl->IPropertySet_iface );
}

static HRESULT WINAPI comp_int_ExportEntries( IApplicationDataCompositeInternal *iface, struct stored_entry **entries, UINT32 *count )
{
    struct composite_value *impl = CONTAINING_RECORD( iface, struct composite_value, IInternal_iface );
    struct stored_entry *copy = NULL;
    UINT32 i;
    HRESULT hr = S_OK;

    *entries = NULL;
    *count = 0;
    EnterCriticalSection( &impl->cs );
    if (impl->count)
    {
        if (!(copy = calloc( impl->count, sizeof(*copy) )))
            hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < impl->count; i++)
            {
                if (FAILED(hr = stored_entry_clone( &impl->entries[i], &copy[i] )))
                {
                    UINT32 j;
                    for (j = 0; j < i; j++) stored_entry_clear( &copy[j] );
                    free( copy );
                    copy = NULL;
                    break;
                }
            }
        }
    }
    if (SUCCEEDED(hr))
    {
        *entries = copy;
        *count = impl->count;
    }
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static const IApplicationDataCompositeInternalVtbl comp_int_vtbl =
{
    comp_int_QueryInterface, comp_int_AddRef, comp_int_Release, comp_int_ExportEntries,
};

static HRESULT composite_value_create_from_entries( const struct stored_entry *entries, UINT32 count, IInspectable **out )
{
    struct composite_value *impl;
    UINT32 i;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IPropertySet_iface.lpVtbl = &comp_ps_vtbl;
    impl->IObservableMap_iface.lpVtbl = &comp_obs_vtbl;
    impl->IMap_iface.lpVtbl = &comp_map_vtbl;
    impl->IIterable_iface.lpVtbl = &comp_iter_vtbl;
    impl->IInternal_iface.lpVtbl = &comp_int_vtbl;
    impl->ref = 1;
    InitializeCriticalSection( &impl->cs );
    if (count)
    {
        if (!(impl->entries = calloc( count, sizeof(*impl->entries) )))
        {
            DeleteCriticalSection( &impl->cs );
            free( impl );
            return E_OUTOFMEMORY;
        }
        impl->count = count;
        for (i = 0; i < count; i++)
        {
            HRESULT hr = stored_entry_clone( &entries[i], &impl->entries[i] );
            if (FAILED(hr))
            {
                UINT32 j;
                for (j = 0; j < i; j++) stored_entry_clear( &impl->entries[j] );
                free( impl->entries );
                DeleteCriticalSection( &impl->cs );
                free( impl );
                return hr;
            }
        }
    }
    appdata_module_lock();
    *out = (IInspectable *)&impl->IPropertySet_iface;
    return S_OK;
}

/* Activation factory for ApplicationDataCompositeValue */
struct composite_factory
{
    IActivationFactory IActivationFactory_iface;
    IUnknown *ftm;
    LONG ref;
};

static HRESULT WINAPI comp_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct composite_factory *impl = CONTAINING_RECORD( iface, struct composite_factory, IActivationFactory_iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IActivationFactory ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI comp_factory_AddRef( IActivationFactory *iface )
{
    struct composite_factory *impl = CONTAINING_RECORD( iface, struct composite_factory, IActivationFactory_iface );
    appdata_module_lock();
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI comp_factory_Release( IActivationFactory *iface )
{
    struct composite_factory *impl = CONTAINING_RECORD( iface, struct composite_factory, IActivationFactory_iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    appdata_module_unlock();
    return ref;
}

static HRESULT WINAPI comp_factory_GetIids( IActivationFactory *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IActivationFactory };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI comp_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    if (!name) return E_INVALIDARG;
    *name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI comp_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI comp_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (!instance) return E_POINTER;
    return composite_value_create_from_entries( NULL, 0, instance );
}

static const IActivationFactoryVtbl comp_factory_vtbl =
{
    comp_factory_QueryInterface, comp_factory_AddRef, comp_factory_Release,
    comp_factory_GetIids, comp_factory_GetRuntimeClassName, comp_factory_GetTrustLevel,
    comp_factory_ActivateInstance,
};

static struct composite_factory composite_factory =
{
    { &comp_factory_vtbl },
    NULL,
    1,
};

IActivationFactory *composite_value_factory = &composite_factory.IActivationFactory_iface;

/* =========================================================================
 * ApplicationDataContainerSettings (persisted IPropertySet for a container)
 * ========================================================================= */

struct container_settings
{
    IPropertySet IPropertySet_iface;
    IObservableMap_HSTRING_IInspectable IObservableMap_iface;
    IMap_HSTRING_IInspectable IMap_iface;
    IIterable_IKeyValuePair_HSTRING_IInspectable IIterable_iface;
    IUnknown *ftm;
    LONG ref;

    WCHAR *settings_dir;
    WCHAR *pfn;
    ApplicationDataLocality locality;
    WCHAR *rel_path;

    CRITICAL_SECTION cs;
    struct map_events events;
};

static inline struct container_settings *impl_from_cs_ps( IPropertySet *iface )
{
    return CONTAINING_RECORD( iface, struct container_settings, IPropertySet_iface );
}

static HRESULT WINAPI cs_QueryInterface( IPropertySet *iface, REFIID iid, void **out )
{
    struct container_settings *impl = impl_from_cs_ps( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IPropertySet ))
    {
        *out = &impl->IPropertySet_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IObservableMap_HSTRING_IInspectable ))
    {
        *out = &impl->IObservableMap_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMap_HSTRING_IInspectable ))
    {
        *out = &impl->IMap_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IIterable_IKeyValuePair_HSTRING_IInspectable ))
    {
        *out = &impl->IIterable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cs_AddRef( IPropertySet *iface )
{
    struct container_settings *impl = impl_from_cs_ps( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI cs_Release( IPropertySet *iface )
{
    struct container_settings *impl = impl_from_cs_ps( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        map_events_free( &impl->events );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl->settings_dir );
        free( impl->pfn );
        free( impl->rel_path );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI cs_GetIids( IPropertySet *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IPropertySet,
        IID_IObservableMap_HSTRING_IInspectable,
        IID_IMap_HSTRING_IInspectable,
        IID_IIterable_IKeyValuePair_HSTRING_IInspectable,
    };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI cs_GetRuntimeClassName( IPropertySet *iface, HSTRING *name )
{
    return appdata_make_hstring( RuntimeClass_Windows_Storage_ApplicationDataContainerSettings, name );
}

static HRESULT WINAPI cs_GetTrustLevel( IPropertySet *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static const IPropertySetVtbl cs_ps_vtbl =
{
    cs_QueryInterface, cs_AddRef, cs_Release,
    cs_GetIids, cs_GetRuntimeClassName, cs_GetTrustLevel,
};

DEFINE_IINSPECTABLE_( cs_obs, IObservableMap_HSTRING_IInspectable, struct container_settings, impl_from_cs_obs, IObservableMap_iface, &impl->IPropertySet_iface )

static HRESULT WINAPI cs_obs_add_MapChanged( IObservableMap_HSTRING_IInspectable *iface,
        IMapChangedEventHandler_HSTRING_IInspectable *handler, EventRegistrationToken *token )
{
    struct container_settings *impl = impl_from_cs_obs( iface );
    HRESULT hr;
    EnterCriticalSection( &impl->cs );
    hr = map_events_add( &impl->events, handler, token );
    LeaveCriticalSection( &impl->cs );
    return hr;
}

static HRESULT WINAPI cs_obs_remove_MapChanged( IObservableMap_HSTRING_IInspectable *iface, EventRegistrationToken token )
{
    struct container_settings *impl = impl_from_cs_obs( iface );
    IMapChangedEventHandler_HSTRING_IInspectable *removed;
    EnterCriticalSection( &impl->cs );
    removed = map_events_remove( &impl->events, token );
    LeaveCriticalSection( &impl->cs );
    if (removed) IMapChangedEventHandler_HSTRING_IInspectable_Release( removed );
    return S_OK;
}

static const IObservableMap_HSTRING_IInspectableVtbl cs_obs_vtbl =
{
    cs_obs_QueryInterface, cs_obs_AddRef, cs_obs_Release,
    cs_obs_GetIids, cs_obs_GetRuntimeClassName, cs_obs_GetTrustLevel,
    cs_obs_add_MapChanged, cs_obs_remove_MapChanged,
};

DEFINE_IINSPECTABLE_( cs_map, IMap_HSTRING_IInspectable, struct container_settings, impl_from_cs_map, IMap_iface, &impl->IPropertySet_iface )

static HRESULT WINAPI cs_map_Lookup( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable **value )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    const WCHAR *k = NULL;
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    struct stored_entry copy = {0};
    BOOL found = FALSE;
    UINT32 i;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!validate_key( key, &k )) return E_INVALIDARG;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )))
    {
        for (i = 0; i < node->value_count; i++)
        {
            if (keys_equal_ci( node->values[i].key, k ))
            {
                hr = stored_entry_clone( &node->values[i], &copy );
                found = TRUE;
                break;
            }
        }
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );

    if (FAILED(hr)) return hr;
    if (!found) return S_OK; /* critical quirk: missing key -> S_OK + NULL */
    hr = deserialize_stored_entry( &copy, value );
    stored_entry_clear( &copy );
    return hr;
}

static HRESULT WINAPI cs_map_get_Size( IMap_HSTRING_IInspectable *iface, unsigned int *size )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    HRESULT hr;

    if (!size) return E_INVALIDARG;
    *size = 0;
    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )))
        *size = node->value_count;
    container_node_free( root );
    unlock_settings_mutex( mutex );
    return hr;
}

static HRESULT WINAPI cs_map_HasKey( IMap_HSTRING_IInspectable *iface, HSTRING key, boolean *found )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    const WCHAR *k = NULL;
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    UINT32 i;
    HRESULT hr;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    if (!validate_key( key, &k )) return E_INVALIDARG;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )))
    {
        for (i = 0; i < node->value_count; i++)
        {
            if (keys_equal_ci( node->values[i].key, k ))
            {
                *found = TRUE;
                break;
            }
        }
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );
    return hr;
}

static HRESULT WINAPI cs_map_GetView( IMap_HSTRING_IInspectable *iface, IMapView_HSTRING_IInspectable **view )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    HRESULT hr;

    if (!view) return E_INVALIDARG;
    *view = NULL;
    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr))
    {
        node = root ? node_find_or_create_path( root, impl->rel_path, FALSE ) : NULL;
        hr = prop_map_view_create( node ? node->values : NULL, node ? node->value_count : 0, view );
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );
    return hr;
}

static HRESULT WINAPI cs_map_Insert( IMap_HSTRING_IInspectable *iface, HSTRING key, IInspectable *value, boolean *replaced )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    const WCHAR *k = NULL;
    struct stored_entry entry = {0};
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    UINT32 i;
    HRESULT hr;

    if (!replaced) return E_INVALIDARG;
    *replaced = FALSE;
    if (!validate_key( key, &k )) return E_INVALIDARG;

    if (!value)
    {
        /* Insert(key, NULL) deletes key if present, sets *replaced = FALSE */
        BOOL removed = FALSE;
        if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
        hr = store_load_locked( impl->settings_dir, impl->locality, &root );
        if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )))
        {
            for (i = 0; i < node->value_count; i++)
            {
                if (keys_equal_ci( node->values[i].key, k ))
                {
                    stored_entry_clear( &node->values[i] );
                    memmove( &node->values[i], &node->values[i + 1], (node->value_count - i - 1) * sizeof(*node->values) );
                    node->value_count--;
                    removed = TRUE;
                    break;
                }
            }
            if (removed) hr = store_save_locked( impl->settings_dir, impl->locality, root );
        }
        container_node_free( root );
        unlock_settings_mutex( mutex );
        if (SUCCEEDED(hr) && removed)
            map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface, CollectionChange_ItemRemoved, key );
        return hr;
    }

    if (FAILED(hr = serialize_inspectable_entry( k, value, TRUE, &entry )))
        return hr;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex )))
    {
        stored_entry_clear( &entry );
        return hr;
    }
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (FAILED(hr))
    {
        unlock_settings_mutex( mutex );
        stored_entry_clear( &entry );
        return hr;
    }
    node = node_find_or_create_path( root, impl->rel_path, TRUE );
    if (!node)
    {
        container_node_free( root );
        unlock_settings_mutex( mutex );
        stored_entry_clear( &entry );
        return E_OUTOFMEMORY;
    }

    for (i = 0; i < node->value_count; i++)
    {
        if (keys_equal_ci( node->values[i].key, k ))
        {
            stored_entry_clear( &node->values[i] );
            node->values[i] = entry;
            *replaced = TRUE;
            break;
        }
    }
    if (!*replaced)
    {
        struct stored_entry *arr = realloc( node->values, (node->value_count + 1) * sizeof(*arr) );
        if (!arr)
        {
            container_node_free( root );
            unlock_settings_mutex( mutex );
            stored_entry_clear( &entry );
            return E_OUTOFMEMORY;
        }
        node->values = arr;
        node->values[node->value_count++] = entry;
    }

    hr = store_save_locked( impl->settings_dir, impl->locality, root );
    container_node_free( root );
    unlock_settings_mutex( mutex );

    if (SUCCEEDED(hr))
        map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface,
                         *replaced ? CollectionChange_ItemChanged : CollectionChange_ItemInserted, key );
    return hr;
}

static HRESULT WINAPI cs_map_Remove( IMap_HSTRING_IInspectable *iface, HSTRING key )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    const WCHAR *k = NULL;
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    BOOL removed = FALSE;
    UINT32 i;
    HRESULT hr;

    if (!validate_key( key, &k )) return E_INVALIDARG;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )))
    {
        for (i = 0; i < node->value_count; i++)
        {
            if (keys_equal_ci( node->values[i].key, k ))
            {
                stored_entry_clear( &node->values[i] );
                memmove( &node->values[i], &node->values[i + 1], (node->value_count - i - 1) * sizeof(*node->values) );
                node->value_count--;
                removed = TRUE;
                break;
            }
        }
        if (removed) hr = store_save_locked( impl->settings_dir, impl->locality, root );
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );

    if (SUCCEEDED(hr) && removed)
        map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface, CollectionChange_ItemRemoved, key );
    return hr; /* idempotent if key missing */
}

static HRESULT WINAPI cs_map_Clear( IMap_HSTRING_IInspectable *iface )
{
    struct container_settings *impl = impl_from_cs_map( iface );
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    UINT32 i;
    HRESULT hr;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )))
    {
        for (i = 0; i < node->value_count; i++) stored_entry_clear( &node->values[i] );
        free( node->values );
        node->values = NULL;
        node->value_count = 0;
        hr = store_save_locked( impl->settings_dir, impl->locality, root );
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );

    if (SUCCEEDED(hr))
        map_events_fire( &impl->cs, &impl->events, &impl->IObservableMap_iface, CollectionChange_Reset, NULL );
    return hr;
}

static const IMap_HSTRING_IInspectableVtbl cs_map_vtbl =
{
    cs_map_QueryInterface, cs_map_AddRef, cs_map_Release,
    cs_map_GetIids, cs_map_GetRuntimeClassName, cs_map_GetTrustLevel,
    cs_map_Lookup, cs_map_get_Size, cs_map_HasKey, cs_map_GetView,
    cs_map_Insert, cs_map_Remove, cs_map_Clear,
};

DEFINE_IINSPECTABLE_( cs_iter, IIterable_IKeyValuePair_HSTRING_IInspectable, struct container_settings, impl_from_cs_iter, IIterable_iface, &impl->IPropertySet_iface )

static HRESULT WINAPI cs_iter_First( IIterable_IKeyValuePair_HSTRING_IInspectable *iface,
        IIterator_IKeyValuePair_HSTRING_IInspectable **value )
{
    struct container_settings *impl = impl_from_cs_iter( iface );
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr))
    {
        node = root ? node_find_or_create_path( root, impl->rel_path, FALSE ) : NULL;
        hr = prop_iter_create( node ? node->values : NULL, node ? node->value_count : 0, value );
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );
    return hr;
}

static const IIterable_IKeyValuePair_HSTRING_IInspectableVtbl cs_iter_vtbl =
{
    cs_iter_QueryInterface, cs_iter_AddRef, cs_iter_Release,
    cs_iter_GetIids, cs_iter_GetRuntimeClassName, cs_iter_GetTrustLevel,
    cs_iter_First,
};

static HRESULT container_settings_create( const WCHAR *settings_dir, const WCHAR *pfn,
        ApplicationDataLocality locality, const WCHAR *rel_path, IPropertySet **out )
{
    struct container_settings *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IPropertySet_iface.lpVtbl = &cs_ps_vtbl;
    impl->IObservableMap_iface.lpVtbl = &cs_obs_vtbl;
    impl->IMap_iface.lpVtbl = &cs_map_vtbl;
    impl->IIterable_iface.lpVtbl = &cs_iter_vtbl;
    impl->ref = 1;
    impl->locality = locality;
    impl->settings_dir = wcsdup( settings_dir );
    impl->pfn = wcsdup( pfn );
    impl->rel_path = wcsdup( rel_path ? rel_path : L"" );
    InitializeCriticalSection( &impl->cs );
    appdata_module_lock();
    if (!impl->settings_dir || !impl->pfn || !impl->rel_path)
    {
        IPropertySet_Release( &impl->IPropertySet_iface );
        return E_OUTOFMEMORY;
    }
    *out = &impl->IPropertySet_iface;
    return S_OK;
}

/* =========================================================================
 * IMapView<HSTRING, ApplicationDataContainer*> & KVP & IIterator
 * ========================================================================= */

struct child_ref
{
    WCHAR *name;
    WCHAR *full_rel_path;
};

struct container_kvp
{
    IKeyValuePair_HSTRING_ApplicationDataContainer iface;
    IUnknown *ftm;
    LONG ref;
    HSTRING key;
    IApplicationDataContainer *value;
};

static inline struct container_kvp *impl_from_ckvp( IKeyValuePair_HSTRING_ApplicationDataContainer *iface )
{
    return CONTAINING_RECORD( iface, struct container_kvp, iface );
}

static HRESULT WINAPI ckvp_QueryInterface( IKeyValuePair_HSTRING_ApplicationDataContainer *iface, REFIID iid, void **out )
{
    struct container_kvp *impl = impl_from_ckvp( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IKeyValuePair_HSTRING_ApplicationDataContainer ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ckvp_AddRef( IKeyValuePair_HSTRING_ApplicationDataContainer *iface )
{
    struct container_kvp *impl = impl_from_ckvp( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI ckvp_Release( IKeyValuePair_HSTRING_ApplicationDataContainer *iface )
{
    struct container_kvp *impl = impl_from_ckvp( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        WindowsDeleteString( impl->key );
        if (impl->value) IApplicationDataContainer_Release( impl->value );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI ckvp_GetIids( IKeyValuePair_HSTRING_ApplicationDataContainer *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IKeyValuePair_HSTRING_ApplicationDataContainer };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI ckvp_GetRuntimeClassName( IKeyValuePair_HSTRING_ApplicationDataContainer *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IKeyValuePair`2<String, Windows.Storage.ApplicationDataContainer>", name );
}

static HRESULT WINAPI ckvp_GetTrustLevel( IKeyValuePair_HSTRING_ApplicationDataContainer *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI ckvp_get_Key( IKeyValuePair_HSTRING_ApplicationDataContainer *iface, HSTRING *key )
{
    struct container_kvp *impl = impl_from_ckvp( iface );
    if (!key) return E_INVALIDARG;
    return WindowsDuplicateString( impl->key, key );
}

static HRESULT WINAPI ckvp_get_Value( IKeyValuePair_HSTRING_ApplicationDataContainer *iface, IApplicationDataContainer **value )
{
    struct container_kvp *impl = impl_from_ckvp( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->value;
    if (*value) IApplicationDataContainer_AddRef( *value );
    return S_OK;
}

static const IKeyValuePair_HSTRING_ApplicationDataContainerVtbl ckvp_vtbl =
{
    ckvp_QueryInterface, ckvp_AddRef, ckvp_Release,
    ckvp_GetIids, ckvp_GetRuntimeClassName, ckvp_GetTrustLevel,
    ckvp_get_Key, ckvp_get_Value,
};

struct container_iter
{
    IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *settings_dir;
    WCHAR *pfn;
    ApplicationDataLocality locality;
    struct child_ref *items;
    UINT32 count;
    UINT32 index;
};

static inline struct container_iter *impl_from_citer( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface )
{
    return CONTAINING_RECORD( iface, struct container_iter, iface );
}

static HRESULT WINAPI citer_QueryInterface( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, REFIID iid, void **out )
{
    struct container_iter *impl = impl_from_citer( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer ))
    {
        *out = iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI citer_AddRef( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface )
{
    struct container_iter *impl = impl_from_citer( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI citer_Release( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface )
{
    struct container_iter *impl = impl_from_citer( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++)
        {
            free( impl->items[i].name );
            free( impl->items[i].full_rel_path );
        }
        free( impl->items );
        free( impl->settings_dir );
        free( impl->pfn );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI citer_GetIids( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI citer_GetRuntimeClassName( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IIterator`1<Windows.Foundation.Collections.IKeyValuePair`2<String, Windows.Storage.ApplicationDataContainer>>", name );
}

static HRESULT WINAPI citer_GetTrustLevel( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI citer_get_Current( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        IKeyValuePair_HSTRING_ApplicationDataContainer **value )
{
    struct container_iter *impl = impl_from_citer( iface );
    IApplicationDataContainer *c = NULL;
    struct container_kvp *kvp;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (impl->index >= impl->count) return E_BOUNDS;
    if (FAILED(hr = appdata_container_create( impl->settings_dir, impl->pfn, impl->locality,
                                              impl->items[impl->index].full_rel_path, &c )))
        return hr;
    if (!(kvp = calloc( 1, sizeof(*kvp) )))
    {
        IApplicationDataContainer_Release( c );
        return E_OUTOFMEMORY;
    }
    kvp->iface.lpVtbl = &ckvp_vtbl;
    kvp->ref = 1;
    if (FAILED(hr = WindowsCreateString( impl->items[impl->index].name, wcslen( impl->items[impl->index].name ), &kvp->key )))
    {
        IApplicationDataContainer_Release( c );
        free( kvp );
        return hr;
    }
    kvp->value = c;
    appdata_module_lock();
    *value = &kvp->iface;
    return S_OK;
}

static HRESULT WINAPI citer_get_HasCurrent( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, boolean *value )
{
    struct container_iter *impl = impl_from_citer( iface );
    if (!value) return E_INVALIDARG;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI citer_MoveNext( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, boolean *value )
{
    struct container_iter *impl = impl_from_citer( iface );
    if (!value) return E_INVALIDARG;
    if (impl->index < impl->count) impl->index++;
    *value = impl->index < impl->count;
    return S_OK;
}

static HRESULT WINAPI citer_GetMany( IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer *iface, UINT32 items_size,
        IKeyValuePair_HSTRING_ApplicationDataContainer **items, UINT32 *value )
{
    struct container_iter *impl = impl_from_citer( iface );
    UINT32 n = 0;

    if (!value) return E_INVALIDARG;
    *value = 0;
    if (items_size && !items) return E_INVALIDARG;
    while (n < items_size && impl->index < impl->count)
    {
        HRESULT hr = citer_get_Current( iface, &items[n] );
        if (FAILED(hr))
        {
            UINT32 j;
            for (j = 0; j < n; j++) IKeyValuePair_HSTRING_ApplicationDataContainer_Release( items[j] );
            return hr;
        }
        impl->index++;
        n++;
    }
    *value = n;
    return S_OK;
}

static const IIterator_IKeyValuePair_HSTRING_ApplicationDataContainerVtbl citer_vtbl =
{
    citer_QueryInterface, citer_AddRef, citer_Release,
    citer_GetIids, citer_GetRuntimeClassName, citer_GetTrustLevel,
    citer_get_Current, citer_get_HasCurrent, citer_MoveNext, citer_GetMany,
};

struct container_map_view
{
    IMapView_HSTRING_ApplicationDataContainer IMapView_iface;
    IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer IIterable_iface;
    IUnknown *ftm;
    LONG ref;
    WCHAR *settings_dir;
    WCHAR *pfn;
    ApplicationDataLocality locality;
    struct child_ref *items;
    UINT32 count;
};

static inline struct container_map_view *impl_from_cmv( IMapView_HSTRING_ApplicationDataContainer *iface )
{
    return CONTAINING_RECORD( iface, struct container_map_view, IMapView_iface );
}

static HRESULT container_map_view_create( const WCHAR *settings_dir, const WCHAR *pfn, ApplicationDataLocality locality,
        const struct child_ref *items, UINT32 count, IMapView_HSTRING_ApplicationDataContainer **out );

static HRESULT WINAPI cmv_QueryInterface( IMapView_HSTRING_ApplicationDataContainer *iface, REFIID iid, void **out )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IMapView_HSTRING_ApplicationDataContainer ))
    {
        *out = &impl->IMapView_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer ))
    {
        *out = &impl->IIterable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI cmv_AddRef( IMapView_HSTRING_ApplicationDataContainer *iface )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI cmv_Release( IMapView_HSTRING_ApplicationDataContainer *iface )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 i;
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        for (i = 0; i < impl->count; i++)
        {
            free( impl->items[i].name );
            free( impl->items[i].full_rel_path );
        }
        free( impl->items );
        free( impl->settings_dir );
        free( impl->pfn );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI cmv_GetIids( IMapView_HSTRING_ApplicationDataContainer *iface, ULONG *count, IID **iids )
{
    const IID list[] =
    {
        IID_IMapView_HSTRING_ApplicationDataContainer,
        IID_IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer,
    };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI cmv_GetRuntimeClassName( IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING *name )
{
    return appdata_make_hstring( L"Windows.Foundation.Collections.IMapView`2<String, Windows.Storage.ApplicationDataContainer>", name );
}

static HRESULT WINAPI cmv_GetTrustLevel( IMapView_HSTRING_ApplicationDataContainer *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI cmv_Lookup( IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING key, IApplicationDataContainer **value )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    const WCHAR *k = NULL;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!validate_key( key, &k )) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->items[i].name, k ))
            return appdata_container_create( impl->settings_dir, impl->pfn, impl->locality,
                                             impl->items[i].full_rel_path, value );
    }
    return E_BOUNDS;
}

static HRESULT WINAPI cmv_get_Size( IMapView_HSTRING_ApplicationDataContainer *iface, unsigned int *size )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    if (!size) return E_INVALIDARG;
    *size = impl->count;
    return S_OK;
}

static HRESULT WINAPI cmv_HasKey( IMapView_HSTRING_ApplicationDataContainer *iface, HSTRING key, boolean *found )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    const WCHAR *k = NULL;
    UINT32 i;

    if (!found) return E_INVALIDARG;
    *found = FALSE;
    if (!validate_key( key, &k )) return E_INVALIDARG;
    for (i = 0; i < impl->count; i++)
    {
        if (keys_equal_ci( impl->items[i].name, k ))
        {
            *found = TRUE;
            break;
        }
    }
    return S_OK;
}

static HRESULT WINAPI cmv_Split( IMapView_HSTRING_ApplicationDataContainer *iface,
        IMapView_HSTRING_ApplicationDataContainer **first, IMapView_HSTRING_ApplicationDataContainer **second )
{
    struct container_map_view *impl = impl_from_cmv( iface );
    UINT32 mid;
    HRESULT hr;

    if (!first || !second) return E_INVALIDARG;
    *first = NULL;
    *second = NULL;
    if (impl->count < 2) return S_OK;
    mid = impl->count / 2;
    if (FAILED(hr = container_map_view_create( impl->settings_dir, impl->pfn, impl->locality, impl->items, mid, first )))
        return hr;
    if (FAILED(hr = container_map_view_create( impl->settings_dir, impl->pfn, impl->locality, impl->items + mid, impl->count - mid, second )))
    {
        IMapView_HSTRING_ApplicationDataContainer_Release( *first );
        *first = NULL;
    }
    return hr;
}

static const IMapView_HSTRING_ApplicationDataContainerVtbl cmv_vtbl =
{
    cmv_QueryInterface, cmv_AddRef, cmv_Release,
    cmv_GetIids, cmv_GetRuntimeClassName, cmv_GetTrustLevel,
    cmv_Lookup, cmv_get_Size, cmv_HasKey, cmv_Split,
};

DEFINE_IINSPECTABLE_( cmv_iter, IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer, struct container_map_view, impl_from_cmv_iter, IIterable_iface, &impl->IMapView_iface )

static HRESULT WINAPI cmv_iter_First( IIterable_IKeyValuePair_HSTRING_ApplicationDataContainer *iface,
        IIterator_IKeyValuePair_HSTRING_ApplicationDataContainer **value )
{
    struct container_map_view *impl = impl_from_cmv_iter( iface );
    struct container_iter *it;
    UINT32 i;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (!(it = calloc( 1, sizeof(*it) ))) return E_OUTOFMEMORY;
    it->iface.lpVtbl = &citer_vtbl;
    it->ref = 1;
    it->settings_dir = wcsdup( impl->settings_dir );
    it->pfn = wcsdup( impl->pfn );
    it->locality = impl->locality;
    if (!it->settings_dir || !it->pfn) goto oom;
    if (impl->count)
    {
        if (!(it->items = calloc( impl->count, sizeof(*it->items) ))) goto oom;
        for (i = 0; i < impl->count; i++)
        {
            it->items[i].name = wcsdup( impl->items[i].name );
            it->items[i].full_rel_path = wcsdup( impl->items[i].full_rel_path );
            it->count = i + 1;
            if (!it->items[i].name || !it->items[i].full_rel_path) goto oom;
        }
    }
    appdata_module_lock();
    *value = &it->iface;
    return S_OK;
oom:
    if (it->items)
    {
        for (i = 0; i < it->count; i++)
        {
            free( it->items[i].name );
            free( it->items[i].full_rel_path );
        }
        free( it->items );
    }
    free( it->settings_dir );
    free( it->pfn );
    free( it );
    return E_OUTOFMEMORY;
}

static const IIterable_IKeyValuePair_HSTRING_ApplicationDataContainerVtbl cmv_iter_vtbl =
{
    cmv_iter_QueryInterface, cmv_iter_AddRef, cmv_iter_Release,
    cmv_iter_GetIids, cmv_iter_GetRuntimeClassName, cmv_iter_GetTrustLevel,
    cmv_iter_First,
};

static HRESULT container_map_view_create( const WCHAR *settings_dir, const WCHAR *pfn, ApplicationDataLocality locality,
        const struct child_ref *items, UINT32 count, IMapView_HSTRING_ApplicationDataContainer **out )
{
    struct container_map_view *impl;
    UINT32 i;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IMapView_iface.lpVtbl = &cmv_vtbl;
    impl->IIterable_iface.lpVtbl = &cmv_iter_vtbl;
    impl->ref = 1;
    impl->settings_dir = wcsdup( settings_dir );
    impl->pfn = wcsdup( pfn );
    impl->locality = locality;
    if (!impl->settings_dir || !impl->pfn) goto oom;
    if (count)
    {
        if (!(impl->items = calloc( count, sizeof(*impl->items) ))) goto oom;
        for (i = 0; i < count; i++)
        {
            impl->items[i].name = wcsdup( items[i].name );
            impl->items[i].full_rel_path = wcsdup( items[i].full_rel_path );
            impl->count = i + 1;
            if (!impl->items[i].name || !impl->items[i].full_rel_path) goto oom;
        }
    }
    appdata_module_lock();
    *out = &impl->IMapView_iface;
    return S_OK;
oom:
    if (impl->items)
    {
        for (i = 0; i < impl->count; i++)
        {
            free( impl->items[i].name );
            free( impl->items[i].full_rel_path );
        }
        free( impl->items );
    }
    free( impl->settings_dir );
    free( impl->pfn );
    free( impl );
    return E_OUTOFMEMORY;
}

/* =========================================================================
 * ApplicationDataContainer (IApplicationDataContainer + IClosable)
 * ========================================================================= */

struct appdata_container
{
    IApplicationDataContainer IApplicationDataContainer_iface;
    IClosable IClosable_iface;
    IUnknown *ftm;
    LONG ref;

    WCHAR *settings_dir;
    WCHAR *pfn;
    ApplicationDataLocality locality;
    WCHAR *rel_path;
    CRITICAL_SECTION cs;
    BOOL closed;
};

static inline struct appdata_container *impl_from_container( IApplicationDataContainer *iface )
{
    return CONTAINING_RECORD( iface, struct appdata_container, IApplicationDataContainer_iface );
}

static BOOL container_is_closed( struct appdata_container *impl )
{
    BOOL c;
    EnterCriticalSection( &impl->cs );
    c = impl->closed;
    LeaveCriticalSection( &impl->cs );
    return c;
}

static HRESULT WINAPI container_QueryInterface( IApplicationDataContainer *iface, REFIID iid, void **out )
{
    struct appdata_container *impl = impl_from_container( iface );
    if (!out) return E_POINTER;
    if (IsEqualIID( iid, &IID_IUnknown ) || IsEqualIID( iid, &IID_IInspectable ) ||
        IsEqualIID( iid, &IID_IAgileObject ) || IsEqualIID( iid, &IID_IApplicationDataContainer ))
    {
        *out = &impl->IApplicationDataContainer_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IClosable ))
    {
        *out = &impl->IClosable_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualIID( iid, &IID_IMarshal ))
        return appdata_query_ftm( (IUnknown *)iface, &impl->ftm, iid, out );

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI container_AddRef( IApplicationDataContainer *iface )
{
    struct appdata_container *impl = impl_from_container( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI container_Release( IApplicationDataContainer *iface )
{
    struct appdata_container *impl = impl_from_container( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        InterlockedIncrement( &impl->ref );
        if (impl->ftm) IUnknown_Release( impl->ftm );
        free( impl->settings_dir );
        free( impl->pfn );
        free( impl->rel_path );
        DeleteCriticalSection( &impl->cs );
        free( impl );
        appdata_module_unlock();
    }
    return ref;
}

static HRESULT WINAPI container_GetIids( IApplicationDataContainer *iface, ULONG *count, IID **iids )
{
    const IID list[] = { IID_IApplicationDataContainer, IID_IClosable };
    return appdata_copy_iids( list, ARRAY_SIZE(list), count, iids );
}

static HRESULT WINAPI container_GetRuntimeClassName( IApplicationDataContainer *iface, HSTRING *name )
{
    return appdata_make_hstring( RuntimeClass_Windows_Storage_ApplicationDataContainer, name );
}

static HRESULT WINAPI container_GetTrustLevel( IApplicationDataContainer *iface, TrustLevel *level )
{
    if (!level) return E_INVALIDARG;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI container_get_Name( IApplicationDataContainer *iface, HSTRING *value )
{
    struct appdata_container *impl = impl_from_container( iface );
    const WCHAR *leaf;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (container_is_closed( impl )) return RO_E_CLOSED;
    if (!impl->rel_path[0]) return S_OK;
    leaf = wcsrchr( impl->rel_path, '\\' );
    return appdata_make_hstring( leaf ? leaf + 1 : impl->rel_path, value );
}

static HRESULT WINAPI container_get_Locality( IApplicationDataContainer *iface, ApplicationDataLocality *value )
{
    struct appdata_container *impl = impl_from_container( iface );
    if (!value) return E_INVALIDARG;
    if (container_is_closed( impl )) return RO_E_CLOSED;
    *value = impl->locality;
    return S_OK;
}

static HRESULT WINAPI container_get_Values( IApplicationDataContainer *iface, IPropertySet **value )
{
    struct appdata_container *impl = impl_from_container( iface );
    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (container_is_closed( impl )) return RO_E_CLOSED;
    return container_settings_create( impl->settings_dir, impl->pfn, impl->locality, impl->rel_path, value );
}

static HRESULT WINAPI container_get_Containers( IApplicationDataContainer *iface,
        IMapView_HSTRING_ApplicationDataContainer **value )
{
    struct appdata_container *impl = impl_from_container( iface );
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    struct child_ref *refs = NULL;
    UINT32 count = 0, i;
    HRESULT hr;

    if (!value) return E_INVALIDARG;
    *value = NULL;
    if (container_is_closed( impl )) return RO_E_CLOSED;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (node = node_find_or_create_path( root, impl->rel_path, FALSE )) && node->child_count)
    {
        if (!(refs = calloc( node->child_count, sizeof(*refs) )))
            hr = E_OUTOFMEMORY;
        else
        {
            for (i = 0; i < node->child_count; i++)
            {
                const WCHAR *cname = node->children[i]->name;
                size_t rlen = wcslen( impl->rel_path ) + wcslen( cname ) + 2;
                refs[i].name = wcsdup( cname );
                refs[i].full_rel_path = malloc( rlen * sizeof(WCHAR) );
                count = i + 1;
                if (!refs[i].name || !refs[i].full_rel_path)
                {
                    hr = E_OUTOFMEMORY;
                    break;
                }
                if (impl->rel_path[0])
                    swprintf( refs[i].full_rel_path, rlen, L"%s\\%s", impl->rel_path, cname );
                else
                    wcscpy( refs[i].full_rel_path, cname );
            }
        }
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );

    if (SUCCEEDED(hr))
        hr = container_map_view_create( impl->settings_dir, impl->pfn, impl->locality, refs, count, value );
    if (refs)
    {
        for (i = 0; i < count; i++)
        {
            free( refs[i].name );
            free( refs[i].full_rel_path );
        }
        free( refs );
    }
    return hr;
}

static HRESULT WINAPI container_CreateContainer( IApplicationDataContainer *iface, HSTRING name,
        ApplicationDataCreateDisposition disposition, IApplicationDataContainer **container )
{
    struct appdata_container *impl = impl_from_container( iface );
    const WCHAR *sub = NULL;
    WCHAR *full_rel;
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *node;
    size_t flen;
    HRESULT hr;

    if (!container) return E_INVALIDARG;
    *container = NULL;
    if (container_is_closed( impl )) return RO_E_CLOSED;
    if (disposition != ApplicationDataCreateDisposition_Always &&
        disposition != ApplicationDataCreateDisposition_Existing)
        return E_INVALIDARG;
    if (!validate_container_path( name, &sub, compute_rel_depth( impl->rel_path ) ))
        return E_INVALIDARG;

    flen = wcslen( impl->rel_path ) + wcslen( sub ) + 2;
    if (!(full_rel = malloc( flen * sizeof(WCHAR) ))) return E_OUTOFMEMORY;
    if (impl->rel_path[0])
        swprintf( full_rel, flen, L"%s\\%s", impl->rel_path, sub );
    else
        wcscpy( full_rel, sub );

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex )))
    {
        free( full_rel );
        return hr;
    }
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr))
    {
        if (disposition == ApplicationDataCreateDisposition_Existing)
        {
            node = node_find_or_create_path( root, full_rel, FALSE );
            if (!node) hr = HRESULT_FROM_WIN32( ERROR_OBJECT_NOT_FOUND );
        }
        else
        {
            node = node_find_or_create_path( root, full_rel, TRUE );
            if (!node) hr = E_OUTOFMEMORY;
            else hr = store_save_locked( impl->settings_dir, impl->locality, root );
        }
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );

    if (SUCCEEDED(hr))
        hr = appdata_container_create( impl->settings_dir, impl->pfn, impl->locality, full_rel, container );
    free( full_rel );
    return hr;
}

static HRESULT WINAPI container_DeleteContainer( IApplicationDataContainer *iface, HSTRING name )
{
    struct appdata_container *impl = impl_from_container( iface );
    const WCHAR *sub = NULL;
    HANDLE mutex = NULL;
    struct container_node *root = NULL, *base;
    HRESULT hr;

    if (container_is_closed( impl )) return RO_E_CLOSED;
    if (!validate_container_path( name, &sub, compute_rel_depth( impl->rel_path ) ))
        return E_INVALIDARG;

    if (FAILED(hr = lock_settings_mutex( impl->pfn, &mutex ))) return hr;
    hr = store_load_locked( impl->settings_dir, impl->locality, &root );
    if (SUCCEEDED(hr) && root && (base = node_find_or_create_path( root, impl->rel_path, FALSE )))
    {
        if (node_delete_child_path( base, sub ))
            hr = store_save_locked( impl->settings_dir, impl->locality, root );
    }
    container_node_free( root );
    unlock_settings_mutex( mutex );
    return hr; /* idempotent when container absent */
}

static const IApplicationDataContainerVtbl container_vtbl =
{
    container_QueryInterface, container_AddRef, container_Release,
    container_GetIids, container_GetRuntimeClassName, container_GetTrustLevel,
    container_get_Name, container_get_Locality, container_get_Values,
    container_get_Containers, container_CreateContainer, container_DeleteContainer,
};

DEFINE_IINSPECTABLE( container_closable, IClosable, struct appdata_container, IApplicationDataContainer_iface )

static HRESULT WINAPI container_closable_Close( IClosable *iface )
{
    struct appdata_container *impl = impl_from_IClosable( iface );
    EnterCriticalSection( &impl->cs );
    impl->closed = TRUE;
    LeaveCriticalSection( &impl->cs );
    return S_OK;
}

static const IClosableVtbl container_closable_vtbl =
{
    container_closable_QueryInterface, container_closable_AddRef, container_closable_Release,
    container_closable_GetIids, container_closable_GetRuntimeClassName, container_closable_GetTrustLevel,
    container_closable_Close,
};

HRESULT appdata_container_create( const WCHAR *settings_dir, const WCHAR *pfn,
        ApplicationDataLocality locality, const WCHAR *rel_path, IApplicationDataContainer **out )
{
    struct appdata_container *impl;

    TRACE( "(%s, %d, %s, %p)\n", debugstr_w( pfn ), locality, debugstr_w( rel_path ), out );

    *out = NULL;
    if (locality != ApplicationDataLocality_Local && locality != ApplicationDataLocality_Roaming)
        return E_INVALIDARG;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IApplicationDataContainer_iface.lpVtbl = &container_vtbl;
    impl->IClosable_iface.lpVtbl = &container_closable_vtbl;
    impl->ref = 1;
    impl->locality = locality;
    impl->settings_dir = wcsdup( settings_dir );
    impl->pfn = wcsdup( pfn );
    impl->rel_path = wcsdup( rel_path ? rel_path : L"" );
    InitializeCriticalSection( &impl->cs );
    appdata_module_lock();
    if (!impl->settings_dir || !impl->pfn || !impl->rel_path)
    {
        IApplicationDataContainer_Release( &impl->IApplicationDataContainer_iface );
        return E_OUTOFMEMORY;
    }
    *out = &impl->IApplicationDataContainer_iface;
    return S_OK;
}
