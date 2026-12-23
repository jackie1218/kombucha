/* WinRT Windows.UI.Xaml DependencyObject, DependencyProperty, Binding & Value Helpers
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

/* Private marker IID for recovering struct xaml_object * across aggregation */
const GUID IID_IXamlInternalObject =
    { 0x8f92c4a1, 0x4b77, 0x4c1d, { 0x91, 0xe4, 0x3b, 0x2f, 0x5c, 0x88, 0x19, 0x01 } };

/* IReferenceTracker {11d3b13a-180e-4789-a8be-7712882893e6} */
const GUID IID_IReferenceTracker =
    { 0x11d3b13a, 0x180e, 0x4789, { 0xa8, 0xbe, 0x77, 0x12, 0x88, 0x28, 0x93, 0xe6 } };

/* Internal IID for struct xaml_dp recovery */
static const GUID IID_IXamlInternalDP =
    { 0x8f92c4a2, 0x4b77, 0x4c1d, { 0x91, 0xe4, 0x3b, 0x2f, 0x5c, 0x88, 0x19, 0x02 } };

/* Internal IID for struct xaml_boxed_value recovery */
static const GUID IID_IXamlBoxedValue =
    { 0x8f92c4a3, 0x4b77, 0x4c1d, { 0x91, 0xe4, 0x3b, 0x2f, 0x5c, 0x88, 0x19, 0x03 } };

/* ============================================================================
 * Generic Event Handler List
 * ============================================================================ */
void xaml_event_list_init( struct xaml_event_list *ev )
{
    list_init( &ev->handlers );
    ev->next_token = 1;
}

void xaml_event_list_destroy( struct xaml_event_list *ev )
{
    struct xaml_event_entry *entry, *next;
    LIST_FOR_EACH_ENTRY_SAFE( entry, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        list_remove( &entry->entry );
        if (entry->handler) IUnknown_Release( entry->handler );
        free( entry );
    }
}

HRESULT xaml_event_list_add( struct xaml_event_list *ev, IUnknown *handler, EventRegistrationToken *token )
{
    struct xaml_event_entry *entry;
    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;
    entry = calloc( 1, sizeof(*entry) );
    if (!entry) return E_OUTOFMEMORY;
    entry->token = ev->next_token++;
    entry->handler = handler;
    IUnknown_AddRef( handler );
    list_add_tail( &ev->handlers, &entry->entry );
    token->value = entry->token;
    return S_OK;
}

HRESULT xaml_event_list_remove( struct xaml_event_list *ev, EventRegistrationToken token )
{
    struct xaml_event_entry *entry;
    LIST_FOR_EACH_ENTRY( entry, &ev->handlers, struct xaml_event_entry, entry )
    {
        if (entry->token == token.value)
        {
            list_remove( &entry->entry );
            if (entry->handler) IUnknown_Release( entry->handler );
            free( entry );
            return S_OK;
        }
    }
    return S_OK;
}

/* ============================================================================
 * Lightweight Boxed Value (IPropertyValue + internal custom XAML value types)
 * ============================================================================ */
enum xaml_box_kind
{
    XAML_BOX_EMPTY = 0,
    XAML_BOX_BOOLEAN,
    XAML_BOX_INT32,
    XAML_BOX_UINT32,
    XAML_BOX_DOUBLE,
    XAML_BOX_FLOAT,
    XAML_BOX_STRING,
    XAML_BOX_COLOR,
    XAML_BOX_THICKNESS,
    XAML_BOX_CORNER_RADIUS,
    XAML_BOX_GRID_LENGTH,
    XAML_BOX_POINT,
    XAML_BOX_SIZE,
    XAML_BOX_RECT,
    XAML_BOX_DURATION,
    XAML_BOX_TIMESPAN,
};

/* Windows.Foundation.IReference<HSTRING> {fd416dfb-2a07-52eb-aae3-dfce14116c05} */
static const GUID IID_IReference_HSTRING_local =
    { 0xfd416dfb, 0x2a07, 0x52eb, { 0xaa, 0xe3, 0xdf, 0xce, 0x14, 0x11, 0x6c, 0x05 } };

typedef struct IReference_HSTRING_local IReference_HSTRING_local;
typedef struct IReference_HSTRING_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IReference_HSTRING_local *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IReference_HSTRING_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IReference_HSTRING_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IReference_HSTRING_local *This, ULONG *iidCount, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IReference_HSTRING_local *This, HSTRING *className );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IReference_HSTRING_local *This, TrustLevel *trustLevel );
    HRESULT (STDMETHODCALLTYPE *get_Value)( IReference_HSTRING_local *This, HSTRING *value );
} IReference_HSTRING_localVtbl;
struct IReference_HSTRING_local { const IReference_HSTRING_localVtbl *lpVtbl; };

/* Windows.Foundation.IReference<Windows.UI.Xaml.Thickness> {a19f7ba8-d8cd-5df2-ab44-fefd26644484} */
static const GUID IID_IReference_Thickness_local =
    { 0xa19f7ba8, 0xd8cd, 0x5df2, { 0xab, 0x44, 0xfe, 0xfd, 0x26, 0x64, 0x44, 0x84 } };

typedef struct IReference_Thickness_local IReference_Thickness_local;
typedef struct IReference_Thickness_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IReference_Thickness_local *This, REFIID riid, void **ppv );
    ULONG   (STDMETHODCALLTYPE *AddRef)( IReference_Thickness_local *This );
    ULONG   (STDMETHODCALLTYPE *Release)( IReference_Thickness_local *This );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IReference_Thickness_local *This, ULONG *iidCount, IID **iids );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IReference_Thickness_local *This, HSTRING *className );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IReference_Thickness_local *This, TrustLevel *trustLevel );
    HRESULT (STDMETHODCALLTYPE *get_Value)( IReference_Thickness_local *This, Thickness *value );
} IReference_Thickness_localVtbl;
struct IReference_Thickness_local { const IReference_Thickness_localVtbl *lpVtbl; };

struct xaml_boxed_value
{
    IPropertyValue IPropertyValue_iface;
    union
    {
        IReference_boolean bool_ref;
        IReference_INT32 i32_ref;
        IReference_UINT32 u32_ref;
        IReference_DOUBLE dbl_ref;
        IReference_FLOAT flt_ref;
        IReference_HSTRING_local str_ref;
        IReference_Point pt_ref;
        IReference_Size sz_ref;
        IReference_Rect rc_ref;
        IReference_Color col_ref;
        IReference_TimeSpan ts_ref;
        IReference_Thickness_local th_ref;
    } iref;
    LONG ref;
    enum xaml_box_kind kind;
    union
    {
        boolean b;
        INT32 i32;
        UINT32 u32;
        DOUBLE dbl;
        FLOAT flt;
        HSTRING str;
        Color color;
        Thickness thickness;
        CornerRadius corner_radius;
        GridLength grid_length;
        Point pt;
        Size sz;
        Rect rc;
        Duration dur;
        TimeSpan ts;
    } u;
};

static inline struct xaml_boxed_value *box_from_IPropertyValue( IPropertyValue *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_boxed_value, IPropertyValue_iface );
}

static HRESULT WINAPI box_QueryInterface( IPropertyValue *iface, REFIID riid, void **out )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IXamlBoxedValue ))
    {
        *out = impl;
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_IReferenceTracker ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( riid, &IID_IUnknown ) ||
        IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) ||
        IsEqualGUID( riid, &IID_IPropertyValue ))
    {
        *out = &impl->IPropertyValue_iface;
        IPropertyValue_AddRef( iface );
        return S_OK;
    }
    if (impl->kind == XAML_BOX_BOOLEAN && IsEqualGUID( riid, &IID_IReference_boolean ))
    { *out = &impl->iref.bool_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_INT32 && IsEqualGUID( riid, &IID_IReference_INT32 ))
    { *out = &impl->iref.i32_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_UINT32 && IsEqualGUID( riid, &IID_IReference_UINT32 ))
    { *out = &impl->iref.u32_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_DOUBLE && IsEqualGUID( riid, &IID_IReference_DOUBLE ))
    { *out = &impl->iref.dbl_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_FLOAT && IsEqualGUID( riid, &IID_IReference_FLOAT ))
    { *out = &impl->iref.flt_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_STRING && IsEqualGUID( riid, &IID_IReference_HSTRING_local ))
    { *out = &impl->iref.str_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_POINT && IsEqualGUID( riid, &IID_IReference_Point ))
    { *out = &impl->iref.pt_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_SIZE && IsEqualGUID( riid, &IID_IReference_Size ))
    { *out = &impl->iref.sz_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_RECT && IsEqualGUID( riid, &IID_IReference_Rect ))
    { *out = &impl->iref.rc_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_COLOR && IsEqualGUID( riid, &IID_IReference_Color ))
    { *out = &impl->iref.col_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_TIMESPAN && IsEqualGUID( riid, &IID_IReference_TimeSpan ))
    { *out = &impl->iref.ts_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    if (impl->kind == XAML_BOX_THICKNESS && IsEqualGUID( riid, &IID_IReference_Thickness_local ))
    { *out = &impl->iref.th_ref; IPropertyValue_AddRef( iface ); return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI box_AddRef( IPropertyValue *iface )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI box_Release( IPropertyValue *iface )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->kind == XAML_BOX_STRING && impl->u.str)
            WindowsDeleteString( impl->u.str );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI box_GetIids( IPropertyValue *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI box_GetRuntimeClassName( IPropertyValue *iface, HSTRING *name )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    const WCHAR *cls = L"Windows.Foundation.IPropertyValue";
    if (!name) return E_POINTER;
    switch (impl->kind)
    {
    case XAML_BOX_BOOLEAN:   cls = L"Windows.Foundation.IReference`1<Boolean>"; break;
    case XAML_BOX_INT32:     cls = L"Windows.Foundation.IReference`1<Int32>"; break;
    case XAML_BOX_UINT32:    cls = L"Windows.Foundation.IReference`1<UInt32>"; break;
    case XAML_BOX_DOUBLE:    cls = L"Windows.Foundation.IReference`1<Double>"; break;
    case XAML_BOX_FLOAT:     cls = L"Windows.Foundation.IReference`1<Single>"; break;
    case XAML_BOX_STRING:    cls = L"Windows.Foundation.IReference`1<String>"; break;
    case XAML_BOX_POINT:     cls = L"Windows.Foundation.IReference`1<Windows.Foundation.Point>"; break;
    case XAML_BOX_SIZE:      cls = L"Windows.Foundation.IReference`1<Windows.Foundation.Size>"; break;
    case XAML_BOX_RECT:      cls = L"Windows.Foundation.IReference`1<Windows.Foundation.Rect>"; break;
    case XAML_BOX_COLOR:     cls = L"Windows.Foundation.IReference`1<Windows.UI.Color>"; break;
    case XAML_BOX_TIMESPAN:  cls = L"Windows.Foundation.IReference`1<Windows.Foundation.TimeSpan>"; break;
    case XAML_BOX_THICKNESS: cls = L"Windows.Foundation.IReference`1<Windows.UI.Xaml.Thickness>"; break;
    default: break;
    }
    return WindowsCreateString( cls, wcslen( cls ), name );
}

static HRESULT WINAPI box_GetTrustLevel( IPropertyValue *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI box_get_Type( IPropertyValue *iface, PropertyType *value )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!value) return E_POINTER;
    switch (impl->kind)
    {
    case XAML_BOX_BOOLEAN: *value = PropertyType_Boolean; break;
    case XAML_BOX_INT32:   *value = PropertyType_Int32; break;
    case XAML_BOX_UINT32:  *value = PropertyType_UInt32; break;
    case XAML_BOX_DOUBLE:  *value = PropertyType_Double; break;
    case XAML_BOX_FLOAT:   *value = PropertyType_Single; break;
    case XAML_BOX_STRING:  *value = PropertyType_String; break;
    case XAML_BOX_POINT:   *value = PropertyType_Point; break;
    case XAML_BOX_SIZE:    *value = PropertyType_Size; break;
    case XAML_BOX_RECT:    *value = PropertyType_Rect; break;
    case XAML_BOX_TIMESPAN: *value = PropertyType_TimeSpan; break;
    default:               *value = PropertyType_OtherType; break;
    }
    return S_OK;
}

static HRESULT WINAPI box_get_IsNumericScalar( IPropertyValue *iface, boolean *value )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!value) return E_POINTER;
    *value = (impl->kind == XAML_BOX_INT32 || impl->kind == XAML_BOX_UINT32 ||
              impl->kind == XAML_BOX_DOUBLE || impl->kind == XAML_BOX_FLOAT);
    return S_OK;
}

static HRESULT WINAPI box_GetUInt8( IPropertyValue *iface, BYTE *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetInt16( IPropertyValue *iface, INT16 *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetUInt16( IPropertyValue *iface, UINT16 *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetInt32( IPropertyValue *iface, INT32 *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_INT32) { *v = impl->u.i32; return S_OK; }
    if (impl->kind == XAML_BOX_UINT32) { *v = (INT32)impl->u.u32; return S_OK; }
    if (impl->kind == XAML_BOX_DOUBLE) { *v = (INT32)impl->u.dbl; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetUInt32( IPropertyValue *iface, UINT32 *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_UINT32) { *v = impl->u.u32; return S_OK; }
    if (impl->kind == XAML_BOX_INT32) { *v = (UINT32)impl->u.i32; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetInt64( IPropertyValue *iface, INT64 *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetUInt64( IPropertyValue *iface, UINT64 *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetSingle( IPropertyValue *iface, FLOAT *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_FLOAT) { *v = impl->u.flt; return S_OK; }
    if (impl->kind == XAML_BOX_DOUBLE) { *v = (FLOAT)impl->u.dbl; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetDouble( IPropertyValue *iface, DOUBLE *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_DOUBLE) { *v = impl->u.dbl; return S_OK; }
    if (impl->kind == XAML_BOX_FLOAT) { *v = (DOUBLE)impl->u.flt; return S_OK; }
    if (impl->kind == XAML_BOX_INT32) { *v = (DOUBLE)impl->u.i32; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetChar16( IPropertyValue *iface, WCHAR *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetBoolean( IPropertyValue *iface, boolean *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_BOOLEAN) { *v = impl->u.b; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetString( IPropertyValue *iface, HSTRING *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_STRING) return WindowsDuplicateString( impl->u.str, v );
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetGuid( IPropertyValue *iface, GUID *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetDateTime( IPropertyValue *iface, DateTime *v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetTimeSpan( IPropertyValue *iface, TimeSpan *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_TIMESPAN) { *v = impl->u.ts; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetPoint( IPropertyValue *iface, Point *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_POINT) { *v = impl->u.pt; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetSize( IPropertyValue *iface, Size *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_SIZE) { *v = impl->u.sz; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetRect( IPropertyValue *iface, Rect *v )
{
    struct xaml_boxed_value *impl = box_from_IPropertyValue( iface );
    if (!v) return E_POINTER;
    if (impl->kind == XAML_BOX_RECT) { *v = impl->u.rc; return S_OK; }
    return TYPE_E_TYPEMISMATCH;
}
static HRESULT WINAPI box_GetUInt8Array( IPropertyValue *i, UINT32 *c, BYTE **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetInt16Array( IPropertyValue *i, UINT32 *c, INT16 **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetUInt16Array( IPropertyValue *i, UINT32 *c, UINT16 **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetInt32Array( IPropertyValue *i, UINT32 *c, INT32 **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetUInt32Array( IPropertyValue *i, UINT32 *c, UINT32 **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetInt64Array( IPropertyValue *i, UINT32 *c, INT64 **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetUInt64Array( IPropertyValue *i, UINT32 *c, UINT64 **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetSingleArray( IPropertyValue *i, UINT32 *c, FLOAT **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetDoubleArray( IPropertyValue *i, UINT32 *c, DOUBLE **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetChar16Array( IPropertyValue *i, UINT32 *c, WCHAR **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetBooleanArray( IPropertyValue *i, UINT32 *c, boolean **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetStringArray( IPropertyValue *i, UINT32 *c, HSTRING **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetInspectableArray( IPropertyValue *i, UINT32 *c, IInspectable ***v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetGuidArray( IPropertyValue *i, UINT32 *c, GUID **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetDateTimeArray( IPropertyValue *i, UINT32 *c, DateTime **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetTimeSpanArray( IPropertyValue *i, UINT32 *c, TimeSpan **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetPointArray( IPropertyValue *i, UINT32 *c, Point **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetSizeArray( IPropertyValue *i, UINT32 *c, Size **v ) { return TYPE_E_TYPEMISMATCH; }
static HRESULT WINAPI box_GetRectArray( IPropertyValue *i, UINT32 *c, Rect **v ) { return TYPE_E_TYPEMISMATCH; }

static const IPropertyValueVtbl box_vtbl =
{
    box_QueryInterface,
    box_AddRef,
    box_Release,
    box_GetIids,
    box_GetRuntimeClassName,
    box_GetTrustLevel,
    box_get_Type,
    box_get_IsNumericScalar,
    box_GetUInt8,
    box_GetInt16,
    box_GetUInt16,
    box_GetInt32,
    box_GetUInt32,
    box_GetInt64,
    box_GetUInt64,
    box_GetSingle,
    box_GetDouble,
    box_GetChar16,
    box_GetBoolean,
    box_GetString,
    box_GetGuid,
    box_GetDateTime,
    box_GetTimeSpan,
    box_GetPoint,
    box_GetSize,
    box_GetRect,
    box_GetUInt8Array,
    box_GetInt16Array,
    box_GetUInt16Array,
    box_GetInt32Array,
    box_GetUInt32Array,
    box_GetInt64Array,
    box_GetUInt64Array,
    box_GetSingleArray,
    box_GetDoubleArray,
    box_GetChar16Array,
    box_GetBooleanArray,
    box_GetStringArray,
    box_GetInspectableArray,
    box_GetGuidArray,
    box_GetDateTimeArray,
    box_GetTimeSpanArray,
    box_GetPointArray,
    box_GetSizeArray,
    box_GetRectArray,
};

#define DEFINE_BOX_IREF( pfx, iface_type, val_type, field, member ) \
    DEFINE_IINSPECTABLE_( pfx, iface_type, struct xaml_boxed_value, pfx##_from, iref.field, &impl->IPropertyValue_iface ) \
    static HRESULT WINAPI pfx##_get_Value( iface_type *iface, val_type *v ) \
    { if (!v) return E_POINTER; *v = pfx##_from( iface )->u.member; return S_OK; } \
    static const iface_type##Vtbl pfx##_vtbl = \
    { pfx##_QueryInterface, pfx##_AddRef, pfx##_Release, pfx##_GetIids, pfx##_GetRuntimeClassName, pfx##_GetTrustLevel, pfx##_get_Value };

DEFINE_BOX_IREF( bref_bool, IReference_boolean, boolean, bool_ref, b )
DEFINE_BOX_IREF( bref_i32,  IReference_INT32,   INT32,   i32_ref,  i32 )
DEFINE_BOX_IREF( bref_u32,  IReference_UINT32,  UINT32,  u32_ref,  u32 )
DEFINE_BOX_IREF( bref_dbl,  IReference_DOUBLE,  DOUBLE,  dbl_ref,  dbl )
DEFINE_BOX_IREF( bref_flt,  IReference_FLOAT,   FLOAT,   flt_ref,  flt )
DEFINE_BOX_IREF( bref_pt,   IReference_Point,   Point,   pt_ref,   pt )
DEFINE_BOX_IREF( bref_sz,   IReference_Size,    Size,    sz_ref,   sz )
DEFINE_BOX_IREF( bref_rc,   IReference_Rect,    Rect,    rc_ref,   rc )
DEFINE_BOX_IREF( bref_col,  IReference_Color,   Color,   col_ref,  color )
DEFINE_BOX_IREF( bref_ts,   IReference_TimeSpan, TimeSpan, ts_ref, ts )
DEFINE_BOX_IREF( bref_th,   IReference_Thickness_local, Thickness, th_ref, thickness )

DEFINE_IINSPECTABLE_( bref_str, IReference_HSTRING_local, struct xaml_boxed_value, bref_str_from, iref.str_ref, &impl->IPropertyValue_iface )
static HRESULT WINAPI bref_str_get_Value( IReference_HSTRING_local *iface, HSTRING *v )
{
    if (!v) return E_POINTER;
    *v = NULL;
    return WindowsDuplicateString( bref_str_from( iface )->u.str, v );
}
static const IReference_HSTRING_localVtbl bref_str_vtbl =
{ bref_str_QueryInterface, bref_str_AddRef, bref_str_Release, bref_str_GetIids, bref_str_GetRuntimeClassName, bref_str_GetTrustLevel, bref_str_get_Value };

static struct xaml_boxed_value *box_alloc( enum xaml_box_kind kind )
{
    struct xaml_boxed_value *b = calloc( 1, sizeof(*b) );
    if (!b) return NULL;
    b->IPropertyValue_iface.lpVtbl = &box_vtbl;
    switch (kind)
    {
    case XAML_BOX_BOOLEAN:   b->iref.bool_ref.lpVtbl = &bref_bool_vtbl; break;
    case XAML_BOX_INT32:     b->iref.i32_ref.lpVtbl  = &bref_i32_vtbl; break;
    case XAML_BOX_UINT32:    b->iref.u32_ref.lpVtbl  = &bref_u32_vtbl; break;
    case XAML_BOX_DOUBLE:    b->iref.dbl_ref.lpVtbl  = &bref_dbl_vtbl; break;
    case XAML_BOX_FLOAT:     b->iref.flt_ref.lpVtbl  = &bref_flt_vtbl; break;
    case XAML_BOX_STRING:    b->iref.str_ref.lpVtbl  = &bref_str_vtbl; break;
    case XAML_BOX_POINT:     b->iref.pt_ref.lpVtbl   = &bref_pt_vtbl; break;
    case XAML_BOX_SIZE:      b->iref.sz_ref.lpVtbl   = &bref_sz_vtbl; break;
    case XAML_BOX_RECT:      b->iref.rc_ref.lpVtbl   = &bref_rc_vtbl; break;
    case XAML_BOX_COLOR:     b->iref.col_ref.lpVtbl  = &bref_col_vtbl; break;
    case XAML_BOX_TIMESPAN:  b->iref.ts_ref.lpVtbl   = &bref_ts_vtbl; break;
    case XAML_BOX_THICKNESS: b->iref.th_ref.lpVtbl   = &bref_th_vtbl; break;
    default: break;
    }
    b->ref = 1;
    b->kind = kind;
    return b;
}

HRESULT xaml_box_boolean( boolean val, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_BOOLEAN );
    if (!b) return E_OUTOFMEMORY;
    b->u.b = val;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_int32( INT32 val, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_INT32 );
    if (!b) return E_OUTOFMEMORY;
    b->u.i32 = val;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_uint32( UINT32 val, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_UINT32 );
    if (!b) return E_OUTOFMEMORY;
    b->u.u32 = val;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_double( DOUBLE val, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_DOUBLE );
    if (!b) return E_OUTOFMEMORY;
    b->u.dbl = val;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_float( FLOAT val, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_FLOAT );
    if (!b) return E_OUTOFMEMORY;
    b->u.flt = val;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_hstring( HSTRING str, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_STRING );
    if (!b) return E_OUTOFMEMORY;
    if (str) WindowsDuplicateString( str, &b->u.str );
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_string( const WCHAR *str, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_STRING );
    if (!b) return E_OUTOFMEMORY;
    if (str) WindowsCreateString( str, wcslen( str ), &b->u.str );
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_color( Color color, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_COLOR );
    if (!b) return E_OUTOFMEMORY;
    b->u.color = color;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_thickness( Thickness t, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_THICKNESS );
    if (!b) return E_OUTOFMEMORY;
    b->u.thickness = t;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_timespan( TimeSpan ts, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_TIMESPAN );
    if (!b) return E_OUTOFMEMORY;
    b->u.ts = ts;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_corner_radius( CornerRadius cr, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_CORNER_RADIUS );
    if (!b) return E_OUTOFMEMORY;
    b->u.corner_radius = cr;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_grid_length( GridLength gl, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_GRID_LENGTH );
    if (!b) return E_OUTOFMEMORY;
    b->u.grid_length = gl;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_point( Point pt, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_POINT );
    if (!b) return E_OUTOFMEMORY;
    b->u.pt = pt;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_size( Size sz, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_SIZE );
    if (!b) return E_OUTOFMEMORY;
    b->u.sz = sz;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_rect( Rect rc, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_RECT );
    if (!b) return E_OUTOFMEMORY;
    b->u.rc = rc;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

HRESULT xaml_box_duration( Duration dur, IInspectable **out )
{
    struct xaml_boxed_value *b = box_alloc( XAML_BOX_DURATION );
    if (!b) return E_OUTOFMEMORY;
    b->u.dur = dur;
    *out = (IInspectable *)&b->IPropertyValue_iface;
    return S_OK;
}

typedef struct xaml_iref_bool xaml_iref_bool;
typedef struct xaml_iref_bool_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( xaml_iref_bool *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( xaml_iref_bool * );
    ULONG (STDMETHODCALLTYPE *Release)( xaml_iref_bool * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( xaml_iref_bool *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( xaml_iref_bool *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( xaml_iref_bool *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_Value)( xaml_iref_bool *, boolean * );
} xaml_iref_bool_vtbl;
struct xaml_iref_bool { const xaml_iref_bool_vtbl *lpVtbl; };

static const GUID IID_IReference_Boolean_local =
    { 0x3c00fd60, 0x2950, 0x5939, { 0xa2, 0x1a, 0x2d, 0x12, 0xc5, 0xa0, 0x1b, 0x8a } };

HRESULT xaml_unbox_boolean( IInspectable *val, boolean *out )
{
    IPropertyValue *pv;
    xaml_iref_bool *iref = NULL;
    HSTRING s;
    HRESULT hr = TYPE_E_TYPEMISMATCH;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )))
    {
        hr = IPropertyValue_GetBoolean( pv, out );
        if (FAILED(hr) && SUCCEEDED(IPropertyValue_GetString( pv, &s )))
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( s, NULL );
            *out = (buf && (!_wcsicmp( buf, L"true" ) || !wcscmp( buf, L"1" )));
            WindowsDeleteString( s );
            hr = S_OK;
        }
        IPropertyValue_Release( pv );
        if (SUCCEEDED(hr)) return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IReference_Boolean_local, (void **)&iref )) && iref)
    {
        hr = iref->lpVtbl->get_Value( iref, out );
        iref->lpVtbl->Release( iref );
        return hr;
    }
    return hr;
}

typedef struct xaml_iref_i32 xaml_iref_i32;
typedef struct xaml_iref_i32_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( xaml_iref_i32 *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( xaml_iref_i32 * );
    ULONG (STDMETHODCALLTYPE *Release)( xaml_iref_i32 * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( xaml_iref_i32 *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( xaml_iref_i32 *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( xaml_iref_i32 *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_Value)( xaml_iref_i32 *, INT32 * );
} xaml_iref_i32_vtbl;
struct xaml_iref_i32 { const xaml_iref_i32_vtbl *lpVtbl; };

static const GUID IID_IReference_Visibility_local =
    { 0xc19bf229, 0x815a, 0x5cbd, { 0xa5, 0x06, 0xe3, 0x1f, 0x9b, 0x67, 0xe3, 0x17 } };
static const GUID IID_IReference_Int32_local =
    { 0x548cefbd, 0xbc8a, 0x5fa0, { 0x8d, 0xf2, 0x95, 0x74, 0x40, 0xfc, 0x8b, 0xf4 } };

HRESULT xaml_unbox_int32( IInspectable *val, INT32 *out )
{
    IPropertyValue *pv;
    xaml_iref_i32 *iref = NULL;
    HSTRING s;
    HRESULT hr = TYPE_E_TYPEMISMATCH;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )))
    {
        hr = IPropertyValue_GetInt32( pv, out );
        if (FAILED(hr) && SUCCEEDED(IPropertyValue_GetString( pv, &s )))
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( s, NULL );
            if (buf && *buf)
            {
                WCHAR *end = NULL;
                long v = wcstol( buf, &end, 10 );
                if (end && end != buf)
                {
                    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
                    if (*end == 0) { *out = (INT32)v; hr = S_OK; }
                }
            }
            WindowsDeleteString( s );
        }
        IPropertyValue_Release( pv );
        if (SUCCEEDED(hr)) return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IReference_Visibility_local, (void **)&iref )) && iref)
    {
        hr = iref->lpVtbl->get_Value( iref, out );
        iref->lpVtbl->Release( iref );
        return hr;
    }
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IReference_Int32_local, (void **)&iref )) && iref)
    {
        hr = iref->lpVtbl->get_Value( iref, out );
        iref->lpVtbl->Release( iref );
        return hr;
    }
    return hr;
}

HRESULT xaml_unbox_double( IInspectable *val, DOUBLE *out )
{
    IPropertyValue *pv;
    HSTRING s;
    HRESULT hr;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )))
    {
        hr = IPropertyValue_GetDouble( pv, out );
        if (FAILED(hr))
        {
            FLOAT f;
            INT32 i32;
            if (SUCCEEDED(IPropertyValue_GetSingle( pv, &f ))) { *out = (DOUBLE)f; hr = S_OK; }
            else if (SUCCEEDED(IPropertyValue_GetInt32( pv, &i32 ))) { *out = (DOUBLE)i32; hr = S_OK; }
            else if (SUCCEEDED(IPropertyValue_GetString( pv, &s )))
            {
                const WCHAR *buf = WindowsGetStringRawBuffer( s, NULL );
                if (buf && !_wcsicmp( buf, L"Auto" )) { *out = NAN; hr = S_OK; }
                else if (buf && *buf)
                {
                    WCHAR *end = NULL;
                    double d = wcstod( buf, &end );
                    if (end && end != buf)
                    {
                        while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
                        if (*end == 0) { *out = d; hr = S_OK; }
                    }
                }
                WindowsDeleteString( s );
            }
        }
        IPropertyValue_Release( pv );
        return hr;
    }
    return TYPE_E_TYPEMISMATCH;
}

HRESULT xaml_unbox_string( IInspectable *val, HSTRING *out )
{
    IPropertyValue *pv;
    HRESULT hr;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )))
    {
        hr = IPropertyValue_GetString( pv, out );
        IPropertyValue_Release( pv );
        return hr;
    }
    return TYPE_E_TYPEMISMATCH;
}

HRESULT xaml_unbox_color( IInspectable *val, Color *out )
{
    struct xaml_boxed_value *b = NULL;
    HSTRING s;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IXamlBoxedValue, (void **)&b )) && b->kind == XAML_BOX_COLOR)
    {
        *out = b->u.color;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )))
    {
        HRESULT hr = xaml_parse_color_string( WindowsGetStringRawBuffer( s, NULL ), out );
        WindowsDeleteString( s );
        return hr;
    }
    return TYPE_E_TYPEMISMATCH;
}

HRESULT xaml_unbox_thickness( IInspectable *val, Thickness *out )
{
    struct xaml_boxed_value *b = NULL;
    HSTRING s;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IXamlBoxedValue, (void **)&b )) && b->kind == XAML_BOX_THICKNESS)
    {
        *out = b->u.thickness;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )))
    {
        HRESULT hr = xaml_parse_thickness_string( WindowsGetStringRawBuffer( s, NULL ), out );
        WindowsDeleteString( s );
        return hr;
    }
    return TYPE_E_TYPEMISMATCH;
}

HRESULT xaml_unbox_corner_radius( IInspectable *val, CornerRadius *out )
{
    struct xaml_boxed_value *b = NULL;
    HSTRING s;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IXamlBoxedValue, (void **)&b )) && b->kind == XAML_BOX_CORNER_RADIUS)
    {
        *out = b->u.corner_radius;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )))
    {
        HRESULT hr = xaml_parse_corner_radius_string( WindowsGetStringRawBuffer( s, NULL ), out );
        WindowsDeleteString( s );
        return hr;
    }
    return TYPE_E_TYPEMISMATCH;
}

HRESULT xaml_unbox_grid_length( IInspectable *val, GridLength *out )
{
    struct xaml_boxed_value *b = NULL;
    HSTRING s;
    if (!val || !out) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IXamlBoxedValue, (void **)&b )) && b->kind == XAML_BOX_GRID_LENGTH)
    {
        *out = b->u.grid_length;
        return S_OK;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )))
    {
        HRESULT hr = xaml_parse_grid_length_string( WindowsGetStringRawBuffer( s, NULL ), out );
        WindowsDeleteString( s );
        return hr;
    }
    return TYPE_E_TYPEMISMATCH;
}

HRESULT xaml_unbox_brush( IInspectable *val, IBrush **out )
{
    Color c;
    ISolidColorBrush *scb = NULL;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL;
    if (!val) return S_OK;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IBrush, (void **)out )) && *out)
        return S_OK;
    if (SUCCEEDED(xaml_unbox_color( val, &c )))
    {
        hr = xaml_media_create_solid_color_brush( c, &scb );
        if (SUCCEEDED(hr) && scb)
        {
            hr = ISolidColorBrush_QueryInterface( scb, &IID_IBrush, (void **)out );
            ISolidColorBrush_Release( scb );
            return hr;
        }
    }
    return TYPE_E_TYPEMISMATCH;
}

/* ============================================================================
 * Named Colors Table (all 141 standard Windows.UI.Colors entries) + Parsers
 * ============================================================================ */
struct named_color_entry
{
    const WCHAR *name;
    UINT32 argb;
};

static const struct named_color_entry named_colors[] =
{
    { L"AliceBlue",            0xFFF0F8FF }, { L"AntiqueWhite",         0xFFFAEBD7 },
    { L"Aqua",                 0xFF00FFFF }, { L"Aquamarine",           0xFF7FFFD4 },
    { L"Azure",                0xFFF0FFFF }, { L"Beige",                0xFFF5F5DC },
    { L"Bisque",               0xFFFFE4C4 }, { L"Black",                0xFF000000 },
    { L"BlanchedAlmond",       0xFFFFEBCD }, { L"Blue",                 0xFF0000FF },
    { L"BlueViolet",           0xFF8A2BE2 }, { L"Brown",                0xFFA52A2A },
    { L"BurlyWood",            0xFFDEB887 }, { L"CadetBlue",            0xFF5F9EA0 },
    { L"Chartreuse",           0xFF7FFF00 }, { L"Chocolate",            0xFFD2691E },
    { L"Coral",                0xFFFF7F50 }, { L"CornflowerBlue",       0xFF6495ED },
    { L"Cornsilk",             0xFFFFF8DC }, { L"Crimson",              0xFFDC143C },
    { L"Cyan",                 0xFF00FFFF }, { L"DarkBlue",             0xFF00008B },
    { L"DarkCyan",             0xFF008B8B }, { L"DarkGoldenrod",        0xFFB8860B },
    { L"DarkGray",             0xFFA9A9A9 }, { L"DarkGreen",            0xFF006400 },
    { L"DarkKhaki",            0xFFBDB76B }, { L"DarkMagenta",          0xFF8B008B },
    { L"DarkOliveGreen",       0xFF556B2F }, { L"DarkOrange",           0xFFFF8C00 },
    { L"DarkOrchid",           0xFF9932CC }, { L"DarkRed",              0xFF8B0000 },
    { L"DarkSalmon",           0xFFE9967A }, { L"DarkSeaGreen",         0xFF8FBC8F },
    { L"DarkSlateBlue",        0xFF483D8B }, { L"DarkSlateGray",        0xFF2F4F4F },
    { L"DarkTurquoise",        0xFF00CED1 }, { L"DarkViolet",           0xFF9400D3 },
    { L"DeepPink",             0xFFFF1493 }, { L"DeepSkyBlue",          0xFF00BFFF },
    { L"DimGray",              0xFF696969 }, { L"DodgerBlue",           0xFF1E90FF },
    { L"Firebrick",            0xFFB22222 }, { L"FloralWhite",          0xFFFFFAF0 },
    { L"ForestGreen",          0xFF228B22 }, { L"Fuchsia",              0xFFFF00FF },
    { L"Gainsboro",            0xFFDCDCDC }, { L"GhostWhite",           0xFFF8F8FF },
    { L"Gold",                 0xFFFFD700 }, { L"Goldenrod",            0xFFDAA520 },
    { L"Gray",                 0xFF808080 }, { L"Green",                0xFF008000 },
    { L"GreenYellow",          0xFFADFF2F }, { L"Honeydew",             0xFFF0FFF0 },
    { L"HotPink",              0xFFFF69B4 }, { L"IndianRed",            0xFFCD5C5C },
    { L"Indigo",               0xFF4B0082 }, { L"Ivory",                0xFFFFFFF0 },
    { L"Khaki",                0xFFF0E68C }, { L"Lavender",             0xFFE6E6FA },
    { L"LavenderBlush",        0xFFFFF0F5 }, { L"LawnGreen",            0xFF7CFC00 },
    { L"LemonChiffon",         0xFFFFFACD }, { L"LightBlue",            0xFFADD8E6 },
    { L"LightCoral",           0xFFF08080 }, { L"LightCyan",            0xFFE0FFFF },
    { L"LightGoldenrodYellow", 0xFFFAFAD2 }, { L"LightGreen",           0xFF90EE90 },
    { L"LightGray",            0xFFD3D3D3 }, { L"LightPink",            0xFFFFB6C1 },
    { L"LightSalmon",          0xFFFFA07A }, { L"LightSeaGreen",        0xFF20B2AA },
    { L"LightSkyBlue",         0xFF87CEFA }, { L"LightSlateGray",       0xFF778899 },
    { L"LightSteelBlue",       0xFFB0C4DE }, { L"LightYellow",          0xFFFFFFE0 },
    { L"Lime",                 0xFF00FF00 }, { L"LimeGreen",            0xFF32CD32 },
    { L"Linen",                0xFFFAF0E6 }, { L"Magenta",              0xFFFF00FF },
    { L"Maroon",               0xFF800000 }, { L"MediumAquamarine",     0xFF66CDAA },
    { L"MediumBlue",           0xFF0000CD }, { L"MediumOrchid",         0xFFBA55D3 },
    { L"MediumPurple",         0xFF9370DB }, { L"MediumSeaGreen",       0xFF3CB371 },
    { L"MediumSlateBlue",      0xFF7B68EE }, { L"MediumSpringGreen",    0xFF00FA9A },
    { L"MediumTurquoise",      0xFF48D1CC }, { L"MediumVioletRed",      0xFFC71585 },
    { L"MidnightBlue",         0xFF191970 }, { L"MintCream",            0xFFF5FFFA },
    { L"MistyRose",            0xFFFFE4E1 }, { L"Moccasin",             0xFFFFE4B5 },
    { L"NavajoWhite",          0xFFFFDEAD }, { L"Navy",                 0xFF000080 },
    { L"OldLace",              0xFFFDF5E6 }, { L"Olive",                0xFF808000 },
    { L"OliveDrab",            0xFF6B8E23 }, { L"Orange",               0xFFFFA500 },
    { L"OrangeRed",            0xFFFF4500 }, { L"Orchid",               0xFFDA70D6 },
    { L"PaleGoldenrod",        0xFFEEE8AA }, { L"PaleGreen",            0xFF98FB98 },
    { L"PaleTurquoise",        0xFFAFEEEE }, { L"PaleVioletRed",        0xFFDB7093 },
    { L"PapayaWhip",           0xFFFFEFD5 }, { L"PeachPuff",            0xFFFFDAB9 },
    { L"Peru",                 0xFFCD853F }, { L"Pink",                 0xFFFFC0CB },
    { L"Plum",                 0xFFDDA0DD }, { L"PowderBlue",           0xFFB0E0E6 },
    { L"Purple",               0xFF800080 }, { L"Red",                  0xFFFF0000 },
    { L"RosyBrown",            0xFFBC8F8F }, { L"RoyalBlue",            0xFF4169E1 },
    { L"SaddleBrown",          0xFF8B4513 }, { L"Salmon",               0xFFFA8072 },
    { L"SandyBrown",           0xFFF4A460 }, { L"SeaGreen",             0xFF2E8B57 },
    { L"SeaShell",             0xFFFFF5EE }, { L"Sienna",               0xFFA0522D },
    { L"Silver",               0xFFC0C0C0 }, { L"SkyBlue",              0xFF87CEEB },
    { L"SlateBlue",            0xFF6A5ACD }, { L"SlateGray",            0xFF708090 },
    { L"Snow",                 0xFFFFFAFA }, { L"SpringGreen",          0xFF00FF7F },
    { L"SteelBlue",            0xFF4682B4 }, { L"Tan",                  0xFFD2B48C },
    { L"Teal",                 0xFF008080 }, { L"Thistle",              0xFFD8BFD8 },
    { L"Tomato",               0xFFFF6347 }, { L"Transparent",          0x00FFFFFF },
    { L"Turquoise",            0xFF40E0D0 }, { L"Violet",               0xFFEE82EE },
    { L"Wheat",                0xFFF5DEB3 }, { L"White",                0xFFFFFFFF },
    { L"WhiteSmoke",           0xFFF5F5F5 }, { L"Yellow",               0xFFFFFF00 },
    { L"YellowGreen",          0xFF9ACD32 },
};

static inline Color color_from_argb( UINT32 argb )
{
    Color c;
    c.A = (BYTE)((argb >> 24) & 0xFF);
    c.R = (BYTE)((argb >> 16) & 0xFF);
    c.G = (BYTE)((argb >> 8) & 0xFF);
    c.B = (BYTE)(argb & 0xFF);
    return c;
}

static int hex_digit( WCHAR ch )
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

HRESULT xaml_parse_color_string( const WCHAR *str, Color *out )
{
    size_t i, len;
    if (!str || !out) return E_INVALIDARG;
    while (*str == ' ' || *str == '\t') str++;
    if (*str == '#')
    {
        const WCHAR *h = str + 1;
        len = wcslen( h );
        while (len > 0 && (h[len - 1] == ' ' || h[len - 1] == '\t')) len--;
        if (len == 8)
        {
            UINT32 v = 0;
            for (i = 0; i < 8; i++)
            {
                int d = hex_digit( h[i] );
                if (d < 0) return E_INVALIDARG;
                v = (v << 4) | (UINT32)d;
            }
            *out = color_from_argb( v );
            return S_OK;
        }
        if (len == 6)
        {
            UINT32 v = 0;
            for (i = 0; i < 6; i++)
            {
                int d = hex_digit( h[i] );
                if (d < 0) return E_INVALIDARG;
                v = (v << 4) | (UINT32)d;
            }
            *out = color_from_argb( 0xFF000000 | v );
            return S_OK;
        }
        if (len == 4 || len == 3)
        {
            int d[4];
            if (len == 3)
            {
                d[0] = 0xF;
                d[1] = hex_digit( h[0] );
                d[2] = hex_digit( h[1] );
                d[3] = hex_digit( h[2] );
            }
            else
            {
                for (i = 0; i < 4; i++) d[i] = hex_digit( h[i] );
            }
            for (i = 0; i < 4; i++) if (d[i] < 0) return E_INVALIDARG;
            out->A = (BYTE)((d[0] << 4) | d[0]);
            out->R = (BYTE)((d[1] << 4) | d[1]);
            out->G = (BYTE)((d[2] << 4) | d[2]);
            out->B = (BYTE)((d[3] << 4) | d[3]);
            return S_OK;
        }
        return E_INVALIDARG;
    }
    for (i = 0; i < ARRAY_SIZE( named_colors ); i++)
    {
        if (!_wcsicmp( str, named_colors[i].name ))
        {
            *out = color_from_argb( named_colors[i].argb );
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

static int parse_doubles( const WCHAR *str, DOUBLE *vals, int max_vals )
{
    int count = 0;
    const WCHAR *p = str;
    while (*p && count < max_vals)
    {
        WCHAR *end = NULL;
        while (*p == ' ' || *p == '\t' || *p == ',') p++;
        if (!*p) break;
        vals[count] = wcstod( p, &end );
        if (end == p) break;
        count++;
        p = end;
    }
    return count;
}

HRESULT xaml_parse_thickness_string( const WCHAR *str, Thickness *out )
{
    DOUBLE v[4];
    int n;
    if (!str || !out) return E_INVALIDARG;
    n = parse_doubles( str, v, 4 );
    if (n == 1)      { out->Left = out->Top = out->Right = out->Bottom = v[0]; return S_OK; }
    else if (n == 2) { out->Left = out->Right = v[0]; out->Top = out->Bottom = v[1]; return S_OK; }
    else if (n == 4) { out->Left = v[0]; out->Top = v[1]; out->Right = v[2]; out->Bottom = v[3]; return S_OK; }
    return E_INVALIDARG;
}

HRESULT xaml_parse_corner_radius_string( const WCHAR *str, CornerRadius *out )
{
    DOUBLE v[4];
    int n;
    if (!str || !out) return E_INVALIDARG;
    n = parse_doubles( str, v, 4 );
    if (n == 1)      { out->TopLeft = out->TopRight = out->BottomRight = out->BottomLeft = v[0]; return S_OK; }
    else if (n == 4) { out->TopLeft = v[0]; out->TopRight = v[1]; out->BottomRight = v[2]; out->BottomLeft = v[3]; return S_OK; }
    return E_INVALIDARG;
}

HRESULT xaml_parse_grid_length_string( const WCHAR *str, GridLength *out )
{
    WCHAR *end = NULL;
    DOUBLE val;
    if (!str || !out) return E_INVALIDARG;
    while (*str == ' ' || *str == '\t') str++;
    if (!_wcsicmp( str, L"Auto" ))
    {
        out->Value = 1.0;
        out->GridUnitType = GridUnitType_Auto;
        return S_OK;
    }
    if (*str == '*')
    {
        out->Value = 1.0;
        out->GridUnitType = GridUnitType_Star;
        return S_OK;
    }
    val = wcstod( str, &end );
    if (end == str) return E_INVALIDARG;
    if (*end == '*')
    {
        out->Value = val;
        out->GridUnitType = GridUnitType_Star;
        return S_OK;
    }
    out->Value = val;
    out->GridUnitType = GridUnitType_Pixel;
    return S_OK;
}

/* ============================================================================
 * DependencyProperty Registry & UnsetValue Sentinel
 * ============================================================================ */
static CRITICAL_SECTION dp_cs;
static BOOL dp_cs_initialized = FALSE;
static struct list dp_list = LIST_INIT( dp_list );
static struct xaml_dp *builtin_dps[XAML_DP_BUILTIN_MAX];
static UINT32 next_dp_id = XAML_DP_BUILTIN_MAX + 1;

/* UnsetValue singleton sentinel */
static HRESULT WINAPI unset_QueryInterface( IInspectable *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ))
    {
        *out = iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI unset_AddRef( IInspectable *iface ) { return 2; }
static ULONG WINAPI unset_Release( IInspectable *iface ) { return 1; }
static HRESULT WINAPI unset_GetIids( IInspectable *iface, ULONG *c, IID **i ) { *c = 0; *i = NULL; return S_OK; }
static HRESULT WINAPI unset_GetRuntimeClassName( IInspectable *iface, HSTRING *n ) { return WindowsCreateString( L"Windows.UI.Xaml.DependencyProperty.UnsetValue", 45, n ); }
static HRESULT WINAPI unset_GetTrustLevel( IInspectable *iface, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const IInspectableVtbl unset_vtbl =
{
    unset_QueryInterface, unset_AddRef, unset_Release,
    unset_GetIids, unset_GetRuntimeClassName, unset_GetTrustLevel,
};
static IInspectable unset_value_singleton = { &unset_vtbl };

IInspectable *xaml_get_unset_value( void )
{
    return &unset_value_singleton;
}

/* DependencyProperty COM implementation */
static inline struct xaml_dp *dp_from_iface( IDependencyProperty *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_dp, IDependencyProperty_iface );
}

static HRESULT WINAPI dp_QueryInterface( IDependencyProperty *iface, REFIID riid, void **out )
{
    struct xaml_dp *impl = dp_from_iface( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IXamlInternalDP ))
    {
        *out = impl;
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_IReferenceTracker ))
    {
        *out = NULL;
        return E_NOINTERFACE;
    }
    if (IsEqualGUID( riid, &IID_IUnknown ) ||
        IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) ||
        IsEqualGUID( riid, &IID_IDependencyProperty ))
    {
        *out = &impl->IDependencyProperty_iface;
        IDependencyProperty_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dp_AddRef( IDependencyProperty *iface )
{
    struct xaml_dp *impl = dp_from_iface( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI dp_Release( IDependencyProperty *iface )
{
    struct xaml_dp *impl = dp_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    /* Built-in and registered DPs live for the lifetime of the DLL */
    if (!ref && !impl->is_builtin)
    {
        if (impl->default_value) IInspectable_Release( impl->default_value );
        if (impl->changed_cb) IPropertyChangedCallback_Release( impl->changed_cb );
        if (impl->property_type.Name) WindowsDeleteString( impl->property_type.Name );
        if (impl->owner_type.Name) WindowsDeleteString( impl->owner_type.Name );
        free( impl->name );
        free( impl->owner_type_name );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI dp_GetIids( IDependencyProperty *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI dp_GetRuntimeClassName( IDependencyProperty *iface, HSTRING *name )
{
    if (!name) return E_POINTER;
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DependencyProperty,
                                wcslen( RuntimeClass_Windows_UI_Xaml_DependencyProperty ), name );
}

static HRESULT WINAPI dp_GetTrustLevel( IDependencyProperty *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}

static HRESULT create_property_metadata( IInspectable *default_val, IPropertyChangedCallback *cb,
                                         IInspectable *outer, IInspectable **inner, IPropertyMetadata **out );

static HRESULT WINAPI dp_GetMetadata( IDependencyProperty *iface, TypeName for_type, IPropertyMetadata **result )
{
    struct xaml_dp *impl = dp_from_iface( iface );
    if (!result) return E_POINTER;
    return create_property_metadata( impl->default_value, impl->changed_cb, NULL, NULL, result );
}

static const IDependencyPropertyVtbl dp_vtbl =
{
    dp_QueryInterface,
    dp_AddRef,
    dp_Release,
    dp_GetIids,
    dp_GetRuntimeClassName,
    dp_GetTrustLevel,
    dp_GetMetadata,
};

#define DP_HASH_BUCKETS 256
static struct xaml_dp *dp_hash_buckets[DP_HASH_BUCKETS];

static UINT32 dp_hash_wstr( const WCHAR *s )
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

static struct xaml_dp *dp_from_inspectable( IDependencyProperty *iface )
{
    struct xaml_dp *dp = NULL;
    if (!iface) return NULL;
    if (SUCCEEDED(IDependencyProperty_QueryInterface( iface, &IID_IXamlInternalDP, (void **)&dp )))
        return dp;
    return NULL;
}

struct xaml_dp *xaml_dp_register_internal( enum xaml_dp_id builtin_id, const WCHAR *name,
                                           const WCHAR *owner_name, TypeName prop_type,
                                           TypeName owner_type, IInspectable *default_value,
                                           IPropertyChangedCallback *cb, BOOL is_attached )
{
    struct xaml_dp *dp;

    if (!dp_cs_initialized) xaml_dp_registry_init();

    EnterCriticalSection( &dp_cs );
    if (builtin_id > XAML_DP_NONE && builtin_id < XAML_DP_BUILTIN_MAX && builtin_dps[builtin_id])
    {
        dp = builtin_dps[builtin_id];
        LeaveCriticalSection( &dp_cs );
        return dp;
    }

    dp = calloc( 1, sizeof(*dp) );
    if (!dp)
    {
        LeaveCriticalSection( &dp_cs );
        return NULL;
    }
    dp->IDependencyProperty_iface.lpVtbl = &dp_vtbl;
    dp->ref = 1;
    dp->id = (builtin_id > XAML_DP_NONE && builtin_id < XAML_DP_BUILTIN_MAX) ? (UINT32)builtin_id : next_dp_id++;
    dp->name = name ? wcsdup( name ) : NULL;
    dp->owner_type_name = owner_name ? wcsdup( owner_name ) : NULL;
    dp->property_type.Kind = prop_type.Kind;
    if (prop_type.Name) WindowsDuplicateString( prop_type.Name, &dp->property_type.Name );
    dp->owner_type.Kind = owner_type.Kind;
    if (owner_type.Name) WindowsDuplicateString( owner_type.Name, &dp->owner_type.Name );
    dp->default_value = default_value;
    if (default_value) IInspectable_AddRef( default_value );
    dp->changed_cb = cb;
    if (cb) IPropertyChangedCallback_AddRef( cb );
    dp->is_attached = is_attached;
    dp->is_builtin = TRUE; /* Keep registered DPs alive until DLL unload */
    list_add_tail( &dp_list, &dp->entry );
    if (dp->name)
    {
        UINT32 bi = dp_hash_wstr( dp->name ) & (DP_HASH_BUCKETS - 1);
        dp->hash_next = dp_hash_buckets[bi];
        dp_hash_buckets[bi] = dp;
    }
    if (builtin_id > XAML_DP_NONE && builtin_id < XAML_DP_BUILTIN_MAX)
        builtin_dps[builtin_id] = dp;
    LeaveCriticalSection( &dp_cs );
    return dp;
}

struct xaml_dp *xaml_dp_get_builtin( enum xaml_dp_id id )
{
    if (!dp_cs_initialized) xaml_dp_registry_init();
    if (id <= XAML_DP_NONE || id >= XAML_DP_BUILTIN_MAX) return NULL;
    return builtin_dps[id];
}

struct xaml_dp *xaml_dp_find_by_name( const WCHAR *owner_name, const WCHAR *prop_name )
{
    struct xaml_dp *dp, *fallback = NULL;
    UINT32 bi;
    if (!prop_name) return NULL;
    if (!dp_cs_initialized) xaml_dp_registry_init();
    bi = dp_hash_wstr( prop_name ) & (DP_HASH_BUCKETS - 1);
    EnterCriticalSection( &dp_cs );
    for (dp = dp_hash_buckets[bi]; dp; dp = dp->hash_next)
    {
        if (dp->name && !wcscmp( dp->name, prop_name ))
        {
            if (!owner_name || (dp->owner_type_name && !wcscmp( dp->owner_type_name, owner_name )))
            {
                LeaveCriticalSection( &dp_cs );
                return dp;
            }
            if (!fallback) fallback = dp;
        }
    }
    LeaveCriticalSection( &dp_cs );
    return fallback;
}

static void register_builtin_dp( enum xaml_dp_id id, const WCHAR *owner, const WCHAR *name,
                                 IInspectable *def_val, BOOL attached )
{
    TypeName pt = { NULL, TypeKind_Primitive };
    TypeName ot = { NULL, TypeKind_Metadata };
    WindowsCreateString( owner, wcslen( owner ), &ot.Name );
    xaml_dp_register_internal( id, name, owner, pt, ot, def_val, NULL, attached );
    if (ot.Name) WindowsDeleteString( ot.Name );
    if (def_val) IInspectable_Release( def_val );
}

void xaml_dp_registry_init( void )
{
    IInspectable *v = NULL;
    Thickness zero_t = { 0, 0, 0, 0 };
    Point zero_pt = { 0.0f, 0.0f };

    if (dp_cs_initialized) return;
    InitializeCriticalSection( &dp_cs );
    dp_cs_initialized = TRUE;

    /* UIElement built-in DPs */
    xaml_box_double( 1.0, &v ); register_builtin_dp( XAML_DP_UIE_OPACITY, L"Windows.UI.Xaml.UIElement", L"Opacity", v, FALSE );
    xaml_box_int32( Visibility_Visible, &v ); register_builtin_dp( XAML_DP_UIE_VISIBILITY, L"Windows.UI.Xaml.UIElement", L"Visibility", v, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_UIE_IS_HIT_TEST_VISIBLE, L"Windows.UI.Xaml.UIElement", L"IsHitTestVisible", v, FALSE );
    register_builtin_dp( XAML_DP_UIE_RENDER_TRANSFORM, L"Windows.UI.Xaml.UIElement", L"RenderTransform", NULL, FALSE );
    xaml_box_point( zero_pt, &v ); register_builtin_dp( XAML_DP_UIE_RENDER_TRANSFORM_ORIGIN, L"Windows.UI.Xaml.UIElement", L"RenderTransformOrigin", v, FALSE );
    register_builtin_dp( XAML_DP_UIE_CLIP, L"Windows.UI.Xaml.UIElement", L"Clip", NULL, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_UIE_USE_LAYOUT_ROUNDING, L"Windows.UI.Xaml.UIElement", L"UseLayoutRounding", v, FALSE );
    xaml_box_boolean( FALSE, &v ); register_builtin_dp( XAML_DP_UIE_ALLOW_DROP, L"Windows.UI.Xaml.UIElement", L"AllowDrop", v, FALSE );
    xaml_box_int32( ManipulationModes_System, &v ); register_builtin_dp( XAML_DP_UIE_MANIPULATION_MODE, L"Windows.UI.Xaml.UIElement", L"ManipulationMode", v, FALSE );
    xaml_box_int32( ElementCompositeMode_Inherit, &v ); register_builtin_dp( XAML_DP_UIE_COMPOSITE_MODE, L"Windows.UI.Xaml.UIElement", L"CompositeMode", v, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_UIE_IS_TAP_ENABLED, L"Windows.UI.Xaml.UIElement", L"IsTapEnabled", v, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_UIE_IS_DOUBLE_TAP_ENABLED, L"Windows.UI.Xaml.UIElement", L"IsDoubleTapEnabled", v, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_UIE_IS_RIGHT_TAP_ENABLED, L"Windows.UI.Xaml.UIElement", L"IsRightTapEnabled", v, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_UIE_IS_HOLDING_ENABLED, L"Windows.UI.Xaml.UIElement", L"IsHoldingEnabled", v, FALSE );
    xaml_box_boolean( FALSE, &v ); register_builtin_dp( XAML_DP_UIE_CAN_DRAG, L"Windows.UI.Xaml.UIElement", L"CanDrag", v, FALSE );
    xaml_box_boolean( FALSE, &v ); register_builtin_dp( XAML_DP_UIE_IS_ACCESS_KEY_SCOPE, L"Windows.UI.Xaml.UIElement", L"IsAccessKeyScope", v, FALSE );
    register_builtin_dp( XAML_DP_UIE_ACCESS_KEY, L"Windows.UI.Xaml.UIElement", L"AccessKey", NULL, FALSE );
    xaml_box_int32( KeyTipPlacementMode_Auto, &v ); register_builtin_dp( XAML_DP_UIE_KEY_TIP_PLACEMENT_MODE, L"Windows.UI.Xaml.UIElement", L"KeyTipPlacementMode", v, FALSE );
    xaml_box_int32( ElementHighContrastAdjustment_Application, &v ); register_builtin_dp( XAML_DP_UIE_HIGH_CONTRAST_ADJUSTMENT, L"Windows.UI.Xaml.UIElement", L"HighContrastAdjustment", v, FALSE );
    xaml_box_int32( KeyboardNavigationMode_Local, &v ); register_builtin_dp( XAML_DP_UIE_TAB_FOCUS_NAVIGATION, L"Windows.UI.Xaml.UIElement", L"TabFocusNavigation", v, FALSE );
    xaml_box_int32( XYFocusKeyboardNavigationMode_Auto, &v ); register_builtin_dp( XAML_DP_UIE_XY_FOCUS_KB_NAV, L"Windows.UI.Xaml.UIElement", L"XYFocusKeyboardNavigation", v, FALSE );
    xaml_box_boolean( FALSE, &v ); register_builtin_dp( XAML_DP_UIE_CAN_BE_SCROLL_ANCHOR, L"Windows.UI.Xaml.UIElement", L"CanBeScrollAnchor", v, FALSE );
    register_builtin_dp( XAML_DP_UIE_TRANSLATION, L"Windows.UI.Xaml.UIElement", L"Translation", NULL, FALSE );
    xaml_box_float( 0.0f, &v ); register_builtin_dp( XAML_DP_UIE_ROTATION, L"Windows.UI.Xaml.UIElement", L"Rotation", v, FALSE );
    register_builtin_dp( XAML_DP_UIE_SCALE, L"Windows.UI.Xaml.UIElement", L"Scale", NULL, FALSE );
    register_builtin_dp( XAML_DP_UIE_CENTER_POINT, L"Windows.UI.Xaml.UIElement", L"CenterPoint", NULL, FALSE );

    /* FrameworkElement built-in DPs */
    xaml_box_double( 0.0, &v ); register_builtin_dp( XAML_DP_FE_ACTUAL_WIDTH, L"Windows.UI.Xaml.FrameworkElement", L"ActualWidth", v, FALSE );
    xaml_box_double( 0.0, &v ); register_builtin_dp( XAML_DP_FE_ACTUAL_HEIGHT, L"Windows.UI.Xaml.FrameworkElement", L"ActualHeight", v, FALSE );
    xaml_box_double( NAN, &v ); register_builtin_dp( XAML_DP_FE_WIDTH, L"Windows.UI.Xaml.FrameworkElement", L"Width", v, FALSE );
    xaml_box_double( NAN, &v ); register_builtin_dp( XAML_DP_FE_HEIGHT, L"Windows.UI.Xaml.FrameworkElement", L"Height", v, FALSE );
    xaml_box_double( 0.0, &v ); register_builtin_dp( XAML_DP_FE_MIN_WIDTH, L"Windows.UI.Xaml.FrameworkElement", L"MinWidth", v, FALSE );
    xaml_box_double( INFINITY, &v ); register_builtin_dp( XAML_DP_FE_MAX_WIDTH, L"Windows.UI.Xaml.FrameworkElement", L"MaxWidth", v, FALSE );
    xaml_box_double( 0.0, &v ); register_builtin_dp( XAML_DP_FE_MIN_HEIGHT, L"Windows.UI.Xaml.FrameworkElement", L"MinHeight", v, FALSE );
    xaml_box_double( INFINITY, &v ); register_builtin_dp( XAML_DP_FE_MAX_HEIGHT, L"Windows.UI.Xaml.FrameworkElement", L"MaxHeight", v, FALSE );
    xaml_box_thickness( zero_t, &v ); register_builtin_dp( XAML_DP_FE_MARGIN, L"Windows.UI.Xaml.FrameworkElement", L"Margin", v, FALSE );
    xaml_box_int32( HorizontalAlignment_Stretch, &v ); register_builtin_dp( XAML_DP_FE_HORIZONTAL_ALIGNMENT, L"Windows.UI.Xaml.FrameworkElement", L"HorizontalAlignment", v, FALSE );
    xaml_box_int32( VerticalAlignment_Stretch, &v ); register_builtin_dp( XAML_DP_FE_VERTICAL_ALIGNMENT, L"Windows.UI.Xaml.FrameworkElement", L"VerticalAlignment", v, FALSE );
    register_builtin_dp( XAML_DP_FE_NAME, L"Windows.UI.Xaml.FrameworkElement", L"Name", NULL, FALSE );
    register_builtin_dp( XAML_DP_FE_TAG, L"Windows.UI.Xaml.FrameworkElement", L"Tag", NULL, FALSE );
    register_builtin_dp( XAML_DP_FE_STYLE, L"Windows.UI.Xaml.FrameworkElement", L"Style", NULL, FALSE );
    register_builtin_dp( XAML_DP_FE_DATA_CONTEXT, L"Windows.UI.Xaml.FrameworkElement", L"DataContext", NULL, FALSE );
    xaml_box_int32( FlowDirection_LeftToRight, &v ); register_builtin_dp( XAML_DP_FE_FLOW_DIRECTION, L"Windows.UI.Xaml.FrameworkElement", L"FlowDirection", v, FALSE );
    xaml_box_int32( ElementTheme_Default, &v ); register_builtin_dp( XAML_DP_FE_REQUESTED_THEME, L"Windows.UI.Xaml.FrameworkElement", L"RequestedTheme", v, FALSE );
    xaml_box_int32( ElementTheme_Light, &v ); register_builtin_dp( XAML_DP_FE_ACTUAL_THEME, L"Windows.UI.Xaml.FrameworkElement", L"ActualTheme", v, FALSE );
    register_builtin_dp( XAML_DP_FE_LANGUAGE, L"Windows.UI.Xaml.FrameworkElement", L"Language", NULL, FALSE );
    xaml_box_boolean( TRUE, &v ); register_builtin_dp( XAML_DP_FE_ALLOW_FOCUS_ON_INTERACTION, L"Windows.UI.Xaml.FrameworkElement", L"AllowFocusOnInteraction", v, FALSE );
    xaml_box_boolean( FALSE, &v ); register_builtin_dp( XAML_DP_FE_ALLOW_FOCUS_WHEN_DISABLED, L"Windows.UI.Xaml.FrameworkElement", L"AllowFocusWhenDisabled", v, FALSE );
    xaml_box_thickness( zero_t, &v ); register_builtin_dp( XAML_DP_FE_FOCUS_VISUAL_MARGIN, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualMargin", v, FALSE );
    xaml_box_thickness( zero_t, &v ); register_builtin_dp( XAML_DP_FE_FOCUS_VISUAL_PRIMARY_THICKNESS, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualPrimaryThickness", v, FALSE );
    xaml_box_thickness( zero_t, &v ); register_builtin_dp( XAML_DP_FE_FOCUS_VISUAL_SECONDARY_THICKNESS, L"Windows.UI.Xaml.FrameworkElement", L"FocusVisualSecondaryThickness", v, FALSE );

    /* Setter / VSM / Trigger / Attached Grid & Canvas DPs */
    register_builtin_dp( XAML_DP_SETTER_PROPERTY, L"Windows.UI.Xaml.Setter", L"Property", NULL, FALSE );
    register_builtin_dp( XAML_DP_SETTER_VALUE, L"Windows.UI.Xaml.Setter", L"Value", NULL, FALSE );
    register_builtin_dp( XAML_DP_VSM_VISUAL_STATE_GROUPS, L"Windows.UI.Xaml.VisualStateManager", L"VisualStateGroups", NULL, TRUE );
    register_builtin_dp( XAML_DP_VSM_CUSTOM_VSM, L"Windows.UI.Xaml.VisualStateManager", L"CustomVisualStateManager", NULL, TRUE );
    xaml_box_boolean( FALSE, &v ); register_builtin_dp( XAML_DP_STATE_TRIGGER_IS_ACTIVE, L"Windows.UI.Xaml.StateTrigger", L"IsActive", v, FALSE );
    xaml_box_double( -1.0, &v ); register_builtin_dp( XAML_DP_ADAPTIVE_TRIGGER_MIN_WIDTH, L"Windows.UI.Xaml.AdaptiveTrigger", L"MinWindowWidth", v, FALSE );
    xaml_box_double( -1.0, &v ); register_builtin_dp( XAML_DP_ADAPTIVE_TRIGGER_MIN_HEIGHT, L"Windows.UI.Xaml.AdaptiveTrigger", L"MinWindowHeight", v, FALSE );
    xaml_box_int32( 0, &v ); register_builtin_dp( XAML_DP_GRID_ROW, L"Windows.UI.Xaml.Controls.Grid", L"Row", v, TRUE );
    xaml_box_int32( 0, &v ); register_builtin_dp( XAML_DP_GRID_COLUMN, L"Windows.UI.Xaml.Controls.Grid", L"Column", v, TRUE );
    xaml_box_int32( 1, &v ); register_builtin_dp( XAML_DP_GRID_ROW_SPAN, L"Windows.UI.Xaml.Controls.Grid", L"RowSpan", v, TRUE );
    xaml_box_int32( 1, &v ); register_builtin_dp( XAML_DP_GRID_COLUMN_SPAN, L"Windows.UI.Xaml.Controls.Grid", L"ColumnSpan", v, TRUE );
    xaml_box_double( 0.0, &v ); register_builtin_dp( XAML_DP_CANVAS_LEFT, L"Windows.UI.Xaml.Controls.Canvas", L"Left", v, TRUE );
    xaml_box_double( 0.0, &v ); register_builtin_dp( XAML_DP_CANVAS_TOP, L"Windows.UI.Xaml.Controls.Canvas", L"Top", v, TRUE );
    xaml_box_int32( 0, &v ); register_builtin_dp( XAML_DP_CANVAS_ZINDEX, L"Windows.UI.Xaml.Controls.Canvas", L"ZIndex", v, TRUE );
}

void xaml_dp_registry_shutdown( void )
{
    struct xaml_dp *dp, *next;
    if (!dp_cs_initialized) return;
    EnterCriticalSection( &dp_cs );
    LIST_FOR_EACH_ENTRY_SAFE( dp, next, &dp_list, struct xaml_dp, entry )
    {
        list_remove( &dp->entry );
        if (dp->default_value) IInspectable_Release( dp->default_value );
        if (dp->create_default_cb) ICreateDefaultValueCallback_Release( dp->create_default_cb );
        if (dp->changed_cb) IPropertyChangedCallback_Release( dp->changed_cb );
        if (dp->property_type.Name) WindowsDeleteString( dp->property_type.Name );
        if (dp->owner_type.Name) WindowsDeleteString( dp->owner_type.Name );
        free( dp->name );
        free( dp->owner_type_name );
        free( dp );
    }
    memset( builtin_dps, 0, sizeof(builtin_dps) );
    memset( dp_hash_buckets, 0, sizeof(dp_hash_buckets) );
    LeaveCriticalSection( &dp_cs );
    DeleteCriticalSection( &dp_cs );
    dp_cs_initialized = FALSE;
}

/* ============================================================================
 * DependencyPropertyChangedEventArgs
 * ============================================================================ */
struct dp_changed_args
{
    IDependencyPropertyChangedEventArgs IDependencyPropertyChangedEventArgs_iface;
    LONG ref;
    IDependencyProperty *dp;
    IInspectable *old_val;
    IInspectable *new_val;
};

static inline struct dp_changed_args *dp_args_from_iface( IDependencyPropertyChangedEventArgs *iface )
{
    return CONTAINING_RECORD( iface, struct dp_changed_args, IDependencyPropertyChangedEventArgs_iface );
}

static HRESULT WINAPI dp_args_QueryInterface( IDependencyPropertyChangedEventArgs *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IDependencyPropertyChangedEventArgs ))
    {
        *out = iface;
        IDependencyPropertyChangedEventArgs_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dp_args_AddRef( IDependencyPropertyChangedEventArgs *iface )
{
    return InterlockedIncrement( &dp_args_from_iface( iface )->ref );
}
static ULONG WINAPI dp_args_Release( IDependencyPropertyChangedEventArgs *iface )
{
    struct dp_changed_args *impl = dp_args_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->dp) IDependencyProperty_Release( impl->dp );
        if (impl->old_val) IInspectable_Release( impl->old_val );
        if (impl->new_val) IInspectable_Release( impl->new_val );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI dp_args_GetIids( IDependencyPropertyChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dp_args_GetRuntimeClassName( IDependencyPropertyChangedEventArgs *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_DependencyPropertyChangedEventArgs,
                                wcslen( RuntimeClass_Windows_UI_Xaml_DependencyPropertyChangedEventArgs ), n );
}
static HRESULT WINAPI dp_args_GetTrustLevel( IDependencyPropertyChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dp_args_get_Property( IDependencyPropertyChangedEventArgs *iface, IDependencyProperty **val )
{
    struct dp_changed_args *impl = dp_args_from_iface( iface );
    if (!val) return E_POINTER;
    *val = impl->dp;
    if (*val) IDependencyProperty_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI dp_args_get_OldValue( IDependencyPropertyChangedEventArgs *iface, IInspectable **val )
{
    struct dp_changed_args *impl = dp_args_from_iface( iface );
    if (!val) return E_POINTER;
    *val = impl->old_val;
    if (*val) IInspectable_AddRef( *val );
    return S_OK;
}
static HRESULT WINAPI dp_args_get_NewValue( IDependencyPropertyChangedEventArgs *iface, IInspectable **val )
{
    struct dp_changed_args *impl = dp_args_from_iface( iface );
    if (!val) return E_POINTER;
    *val = impl->new_val;
    if (*val) IInspectable_AddRef( *val );
    return S_OK;
}

static const IDependencyPropertyChangedEventArgsVtbl dp_args_vtbl =
{
    dp_args_QueryInterface, dp_args_AddRef, dp_args_Release,
    dp_args_GetIids, dp_args_GetRuntimeClassName, dp_args_GetTrustLevel,
    dp_args_get_Property, dp_args_get_OldValue, dp_args_get_NewValue,
};

static IDependencyPropertyChangedEventArgs *create_dp_changed_args( IDependencyProperty *dp,
                                                                     IInspectable *old_val, IInspectable *new_val )
{
    struct dp_changed_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IDependencyPropertyChangedEventArgs_iface.lpVtbl = &dp_args_vtbl;
    a->ref = 1;
    a->dp = dp;
    if (dp) IDependencyProperty_AddRef( dp );
    a->old_val = old_val;
    if (old_val) IInspectable_AddRef( old_val );
    a->new_val = new_val;
    if (new_val) IInspectable_AddRef( new_val );
    return &a->IDependencyPropertyChangedEventArgs_iface;
}

/* ============================================================================
 * Composable Base Object (struct xaml_object / DependencyObject)
 * ============================================================================ */
static inline struct xaml_object *obj_from_inner( IInspectable *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_object, inner_inspectable );
}

/* Non-delegating inner IInspectable (CRITICAL WinRT composable aggregation rules):
 * 1. IID_IReferenceTracker -> ALWAYS E_NOINTERFACE!
 * 2. IID_IUnknown / IID_IInspectable -> returns &obj->inner_inspectable, AddRefs obj->ref directly!
 * 3. Supported interface -> returns delegating vtable, AddRefs obj->outer!
 * 4. Unknown interface -> returns E_NOINTERFACE (NEVER delegates back to outer!)
 */
static HRESULT WINAPI inner_QueryInterface( IInspectable *iface, REFIID riid, void **out )
{
    struct xaml_object *obj = obj_from_inner( iface );
    const struct xaml_vtable_hooks *h;

    if (!out) return E_POINTER;
    *out = NULL;

    if (IsEqualGUID( riid, &IID_IXamlInternalObject ))
    {
        *out = obj;
        return S_OK;
    }

    /* NativeAOT / C#/WinRT stability invariant: IReferenceTracker MUST return E_NOINTERFACE */
    if (IsEqualGUID( riid, &IID_IReferenceTracker ))
        return E_NOINTERFACE;

    if (IsEqualGUID( riid, &IID_IUnknown ) ||
        IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ))
    {
        *out = &obj->inner_inspectable;
        InterlockedIncrement( &obj->ref );
        return S_OK;
    }

    if (IsEqualGUID( riid, &IID_IDependencyObject ))
    {
        *out = &obj->IDependencyObject_iface;
        IInspectable_AddRef( obj->outer );
        return S_OK;
    }

    if (IsEqualGUID( riid, &IID_IDependencyObject2 ))
    {
        *out = &obj->IDependencyObject2_iface;
        IInspectable_AddRef( obj->outer );
        return S_OK;
    }

    if (IsEqualGUID( riid, &IID_IWeakReferenceSource ))
    {
        *out = &obj->IWeakReferenceSource_iface;
        IInspectable_AddRef( obj->outer );
        return S_OK;
    }

    /* Walk hook chain from most-derived subclass up to base */
    for (h = obj->hooks; h; h = h->base)
    {
        if (h->query_interface && SUCCEEDED(h->query_interface( obj, riid, out )))
        {
            IInspectable_AddRef( obj->outer );
            return S_OK;
        }
    }

    TRACE( "inner_QueryInterface: %s (%p) missing IID %s\n", debugstr_w( obj->runtime_class_name ), obj, debugstr_guid( riid ) );
    return E_NOINTERFACE;
}

static ULONG WINAPI inner_AddRef( IInspectable *iface )
{
    struct xaml_object *obj = obj_from_inner( iface );
    return InterlockedIncrement( &obj->ref );
}

static ULONG WINAPI inner_Release( IInspectable *iface )
{
    struct xaml_object *obj = obj_from_inner( iface );
    ULONG ref = InterlockedDecrement( &obj->ref );
    if (!ref)
    {
        const struct xaml_vtable_hooks *h;
        for (h = obj->hooks; h; h = h->base)
        {
            if (h->destroy) h->destroy( obj );
        }
        xaml_object_destroy( obj );
        free( obj );
    }
    return ref;
}

static HRESULT WINAPI inner_GetIids( IInspectable *iface, ULONG *count, IID **iids )
{
    if (!count || !iids) return E_POINTER;
    *count = 0;
    *iids = NULL;
    return S_OK;
}

static HRESULT WINAPI inner_GetRuntimeClassName( IInspectable *iface, HSTRING *class_name )
{
    struct xaml_object *obj = obj_from_inner( iface );
    const WCHAR *name = obj->runtime_class_name ? obj->runtime_class_name : RuntimeClass_Windows_UI_Xaml_DependencyObject;
    if (!class_name) return E_POINTER;
    return WindowsCreateString( name, wcslen( name ), class_name );
}

static HRESULT WINAPI inner_GetTrustLevel( IInspectable *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_POINTER;
    *trust_level = BaseTrust;
    return S_OK;
}

static const IInspectableVtbl inner_inspectable_vtbl =
{
    inner_QueryInterface,
    inner_AddRef,
    inner_Release,
    inner_GetIids,
    inner_GetRuntimeClassName,
    inner_GetTrustLevel,
};

/* Delegating IDependencyObject & IDependencyObject2 */
DEFINE_XAML_IINSPECTABLE( depobj, IDependencyObject, struct xaml_object, impl )
DEFINE_XAML_IINSPECTABLE( depobj2, IDependencyObject2, struct xaml_object, impl )

HRESULT xaml_object_get_value( struct xaml_object *obj, IDependencyProperty *dp_iface, IInspectable **out )
{
    struct xaml_dp *dp;
    struct xaml_dp_value_entry *e;

    if (!out) return E_POINTER;
    *out = NULL;
    dp = dp_from_inspectable( dp_iface );
    if (!dp) return E_INVALIDARG;

    LIST_FOR_EACH_ENTRY( e, &obj->dp_values, struct xaml_dp_value_entry, entry )
    {
        if (e->dp == dp)
        {
            *out = e->value;
            if (*out) IInspectable_AddRef( *out );
            return S_OK;
        }
    }

    if (!dp->is_attached && dp->name && !obj->dp_sync_depth &&
        dp->owner_type_name && !wcsncmp( dp->owner_type_name, L"Windows.UI.Xaml.", 16 ))
    {
        const struct xaml_vtable_hooks *h;
        obj->dp_sync_depth++;
        for (h = obj->hooks; h; h = h->base)
        {
            if (h->get_property_by_name)
            {
                IInspectable *prop_val = NULL;
                if (SUCCEEDED(h->get_property_by_name( obj, dp->name, &prop_val )) && prop_val)
                {
                    obj->dp_sync_depth--;
                    *out = prop_val;
                    return S_OK;
                }
            }
        }
        obj->dp_sync_depth--;
    }

    if (dp->create_default_cb)
    {
        IInspectable *created = NULL;
        if (SUCCEEDED(ICreateDefaultValueCallback_Invoke( dp->create_default_cb, &created )) && created)
        {
            struct xaml_dp_value_entry *ne = calloc( 1, sizeof(*ne) );
            if (ne)
            {
                ne->dp = dp;
                ne->value = created;
                IInspectable_AddRef( created );
                list_add_tail( &obj->dp_values, &ne->entry );
            }
            *out = created;
            return S_OK;
        }
    }

    if (dp->default_value)
    {
        *out = dp->default_value;
        IInspectable_AddRef( *out );
    }
    return S_OK;
}

static void notify_dp_changed( struct xaml_object *obj, struct xaml_dp *dp,
                               IInspectable *old_val, IInspectable *new_val )
{
    const struct xaml_vtable_hooks *h;
    struct xaml_dp_callback_entry *cb, *next;

    for (h = obj->hooks; h; h = h->base)
    {
        if (h->on_dp_changed)
            h->on_dp_changed( obj, dp, old_val, new_val );
    }

    if (dp->changed_cb)
    {
        IDependencyPropertyChangedEventArgs *args = create_dp_changed_args( &dp->IDependencyProperty_iface, old_val, new_val );
        if (args)
        {
            IPropertyChangedCallback_Invoke( dp->changed_cb, &obj->IDependencyObject_iface, args );
            IDependencyPropertyChangedEventArgs_Release( args );
        }
    }

    LIST_FOR_EACH_ENTRY_SAFE( cb, next, &obj->dp_callbacks, struct xaml_dp_callback_entry, entry )
    {
        if (cb->dp == dp && cb->callback)
            IDependencyPropertyChangedCallback_Invoke( cb->callback, &obj->IDependencyObject_iface, &dp->IDependencyProperty_iface );
    }
}

void xaml_object_notify_property_changed( struct xaml_object *obj, const WCHAR *prop_name )
{
    struct xaml_dp_callback_entry *cb;
    IDependencyPropertyChangedCallback **cbs = NULL;
    IDependencyProperty **dps = NULL;
    UINT32 n = 0, cap = 0, i;

    if (!obj || !prop_name || !*prop_name || list_empty( &obj->dp_callbacks )) return;

    LIST_FOR_EACH_ENTRY( cb, &obj->dp_callbacks, struct xaml_dp_callback_entry, entry )
    {
        if (cb->dp && cb->dp->name && !wcscmp( cb->dp->name, prop_name ) && cb->callback)
        {
            if (n >= cap)
            {
                UINT32 nc = cap ? cap * 2 : 4;
                IDependencyPropertyChangedCallback **tc = realloc( cbs, nc * sizeof(*tc) );
                IDependencyProperty **td = realloc( dps, nc * sizeof(*td) );
                if (!tc || !td)
                {
                    if (tc) cbs = tc;
                    if (td) dps = td;
                    break;
                }
                cbs = tc;
                dps = td;
                cap = nc;
            }
            cbs[n] = cb->callback;
            IDependencyPropertyChangedCallback_AddRef( cbs[n] );
            dps[n] = &cb->dp->IDependencyProperty_iface;
            IDependencyProperty_AddRef( dps[n] );
            n++;
        }
    }

    if (n && obj->outer) IInspectable_AddRef( obj->outer );
    for (i = 0; i < n; i++)
    {
        IDependencyPropertyChangedCallback_Invoke( cbs[i], &obj->IDependencyObject_iface, dps[i] );
        IDependencyPropertyChangedCallback_Release( cbs[i] );
        IDependencyProperty_Release( dps[i] );
    }
    if (n && obj->outer) IInspectable_Release( obj->outer );
    free( cbs );
    free( dps );
}

static BOOL xaml_dp_values_equal( IInspectable *a, IInspectable *b )
{
    IPropertyValue *pva = NULL, *pvb = NULL;
    PropertyType ta, tb;
    BOOL eq = FALSE;

    if (a == b) return TRUE;
    if (!a || !b) return FALSE;
    if (FAILED(IInspectable_QueryInterface( a, &IID_IPropertyValue, (void **)&pva )) || !pva)
        return FALSE;
    if (FAILED(IInspectable_QueryInterface( b, &IID_IPropertyValue, (void **)&pvb )) || !pvb)
    {
        IPropertyValue_Release( pva );
        return FALSE;
    }
    if (SUCCEEDED(IPropertyValue_get_Type( pva, &ta )) && SUCCEEDED(IPropertyValue_get_Type( pvb, &tb )) && ta == tb)
    {
        switch (ta)
        {
        case PropertyType_Empty: eq = TRUE; break;
        case PropertyType_Boolean: { boolean x, y; if (SUCCEEDED(IPropertyValue_GetBoolean( pva, &x )) && SUCCEEDED(IPropertyValue_GetBoolean( pvb, &y ))) eq = (x == y); break; }
        case PropertyType_Int32: { INT32 x, y; if (SUCCEEDED(IPropertyValue_GetInt32( pva, &x )) && SUCCEEDED(IPropertyValue_GetInt32( pvb, &y ))) eq = (x == y); break; }
        case PropertyType_UInt32: { UINT32 x, y; if (SUCCEEDED(IPropertyValue_GetUInt32( pva, &x )) && SUCCEEDED(IPropertyValue_GetUInt32( pvb, &y ))) eq = (x == y); break; }
        case PropertyType_Int64: { INT64 x, y; if (SUCCEEDED(IPropertyValue_GetInt64( pva, &x )) && SUCCEEDED(IPropertyValue_GetInt64( pvb, &y ))) eq = (x == y); break; }
        case PropertyType_UInt64: { UINT64 x, y; if (SUCCEEDED(IPropertyValue_GetUInt64( pva, &x )) && SUCCEEDED(IPropertyValue_GetUInt64( pvb, &y ))) eq = (x == y); break; }
        case PropertyType_Single: { FLOAT x, y; if (SUCCEEDED(IPropertyValue_GetSingle( pva, &x )) && SUCCEEDED(IPropertyValue_GetSingle( pvb, &y ))) eq = (x == y || (isnan( x ) && isnan( y ))); break; }
        case PropertyType_Double: { DOUBLE x, y; if (SUCCEEDED(IPropertyValue_GetDouble( pva, &x )) && SUCCEEDED(IPropertyValue_GetDouble( pvb, &y ))) eq = (x == y || (isnan( x ) && isnan( y ))); break; }
        case PropertyType_String:
        {
            HSTRING x = NULL, y = NULL;
            if (SUCCEEDED(IPropertyValue_GetString( pva, &x )) && SUCCEEDED(IPropertyValue_GetString( pvb, &y )))
            {
                INT32 cmp = 1;
                if (SUCCEEDED(WindowsCompareStringOrdinal( x, y, &cmp ))) eq = (cmp == 0);
            }
            if (x) WindowsDeleteString( x );
            if (y) WindowsDeleteString( y );
            break;
        }
        default: break;
        }
    }
    IPropertyValue_Release( pva );
    IPropertyValue_Release( pvb );
    return eq;
}

HRESULT xaml_object_set_value( struct xaml_object *obj, IDependencyProperty *dp_iface, IInspectable *val )
{
    struct xaml_dp *dp;
    struct xaml_dp_value_entry *e = NULL, *cur;
    IInspectable *old_val = NULL;
    BOOL unchanged;

    dp = dp_from_inspectable( dp_iface );
    if (!dp) return E_INVALIDARG;

    if (val == xaml_get_unset_value())
        return xaml_object_clear_value( obj, dp_iface );

    LIST_FOR_EACH_ENTRY( cur, &obj->dp_values, struct xaml_dp_value_entry, entry )
    {
        if (cur->dp == dp)
        {
            e = cur;
            break;
        }
    }

    if (e)
    {
        old_val = e->value;
        unchanged = xaml_dp_values_equal( old_val, val );
        e->value = val;
        if (val) IInspectable_AddRef( val );
    }
    else
    {
        old_val = dp->default_value;
        if (old_val) IInspectable_AddRef( old_val );
        unchanged = xaml_dp_values_equal( old_val, val );
        e = calloc( 1, sizeof(*e) );
        if (!e)
        {
            if (old_val) IInspectable_Release( old_val );
            return E_OUTOFMEMORY;
        }
        e->dp = dp;
        e->value = val;
        if (val) IInspectable_AddRef( val );
        list_add_tail( &obj->dp_values, &e->entry );
    }

    if (!dp->is_attached && dp->name && !obj->dp_sync_depth &&
        dp->owner_type_name && !wcsncmp( dp->owner_type_name, L"Windows.UI.Xaml.", 16 ))
    {
        const struct xaml_vtable_hooks *h;
        obj->dp_sync_depth++;
        for (h = obj->hooks; h; h = h->base)
        {
            if (h->set_property_by_name && SUCCEEDED(h->set_property_by_name( obj, dp->name, val )))
                break;
        }
        obj->dp_sync_depth--;
    }

    if (dp->id == XAML_DP_CANVAS_ZINDEX && obj->is_uielement)
    {
        struct xaml_uielement *ui = (struct xaml_uielement *)obj;
        INT32 z = 0;
        if (val) xaml_unbox_int32( val, &z );
        ui->canvas_zindex = z;
    }

    if (!unchanged)
        notify_dp_changed( obj, dp, old_val, val );
    if (old_val) IInspectable_Release( old_val );
    return S_OK;
}

HRESULT xaml_object_clear_value( struct xaml_object *obj, IDependencyProperty *dp_iface )
{
    struct xaml_dp *dp = dp_from_inspectable( dp_iface );
    struct xaml_dp_value_entry *cur;

    if (!dp) return E_INVALIDARG;

    if (dp->id == XAML_DP_CANVAS_ZINDEX && obj->is_uielement)
        ((struct xaml_uielement *)obj)->canvas_zindex = 0;

    LIST_FOR_EACH_ENTRY( cur, &obj->dp_values, struct xaml_dp_value_entry, entry )
    {
        if (cur->dp == dp)
        {
            IInspectable *old_val = cur->value;
            list_remove( &cur->entry );
            free( cur );
            notify_dp_changed( obj, dp, old_val, dp->default_value );
            if (old_val) IInspectable_Release( old_val );
            return S_OK;
        }
    }
    return S_OK;
}

static HRESULT WINAPI depobj_GetValue( IDependencyObject *iface, IDependencyProperty *dp, IInspectable **result )
{
    return xaml_object_get_value( impl_from_IDependencyObject( iface ), dp, result );
}

static HRESULT WINAPI depobj_SetValue( IDependencyObject *iface, IDependencyProperty *dp, IInspectable *value )
{
    return xaml_object_set_value( impl_from_IDependencyObject( iface ), dp, value );
}

static HRESULT WINAPI depobj_ClearValue( IDependencyObject *iface, IDependencyProperty *dp )
{
    return xaml_object_clear_value( impl_from_IDependencyObject( iface ), dp );
}

static HRESULT WINAPI depobj_ReadLocalValue( IDependencyObject *iface, IDependencyProperty *dp_iface, IInspectable **result )
{
    struct xaml_object *obj = impl_from_IDependencyObject( iface );
    struct xaml_dp *dp = dp_from_inspectable( dp_iface );
    struct xaml_dp_value_entry *e;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!dp) return E_INVALIDARG;

    LIST_FOR_EACH_ENTRY( e, &obj->dp_values, struct xaml_dp_value_entry, entry )
    {
        if (e->dp == dp)
        {
            *result = e->value;
            if (*result) IInspectable_AddRef( *result );
            return S_OK;
        }
    }

    *result = xaml_get_unset_value();
    IInspectable_AddRef( *result );
    return S_OK;
}

static HRESULT WINAPI depobj_GetAnimationBaseValue( IDependencyObject *iface, IDependencyProperty *dp, IInspectable **result )
{
    return xaml_object_get_value( impl_from_IDependencyObject( iface ), dp, result );
}

static HRESULT WINAPI depobj_get_Dispatcher( IDependencyObject *iface, ICoreDispatcher **value )
{
    struct xaml_window *win = xaml_get_current_window();
    if (!value) return E_POINTER;
    *value = NULL;
    if (win && win->dispatcher)
    {
        *value = win->dispatcher;
        ICoreDispatcher_AddRef( *value );
    }
    return S_OK;
}

static const IDependencyObjectVtbl depobj_vtbl =
{
    depobj_QueryInterface, depobj_AddRef, depobj_Release,
    depobj_GetIids, depobj_GetRuntimeClassName, depobj_GetTrustLevel,
    depobj_GetValue,
    depobj_SetValue,
    depobj_ClearValue,
    depobj_ReadLocalValue,
    depobj_GetAnimationBaseValue,
    depobj_get_Dispatcher,
};

static HRESULT WINAPI depobj2_RegisterPropertyChangedCallback( IDependencyObject2 *iface, IDependencyProperty *dp_iface,
                                                               IDependencyPropertyChangedCallback *callback, INT64 *token )
{
    struct xaml_object *obj = impl_from_IDependencyObject2( iface );
    struct xaml_dp *dp = dp_from_inspectable( dp_iface );
    struct xaml_dp_callback_entry *entry;

    if (!token) return E_POINTER;
    *token = 0;
    if (!dp || !callback) return E_INVALIDARG;

    entry = calloc( 1, sizeof(*entry) );
    if (!entry) return E_OUTOFMEMORY;
    entry->token = ++obj->next_dp_cb_token;
    entry->dp = dp;
    entry->callback = callback;
    IDependencyPropertyChangedCallback_AddRef( callback );
    list_add_tail( &obj->dp_callbacks, &entry->entry );
    *token = entry->token;
    return S_OK;
}

static HRESULT WINAPI depobj2_UnregisterPropertyChangedCallback( IDependencyObject2 *iface, IDependencyProperty *dp_iface, INT64 token )
{
    struct xaml_object *obj = impl_from_IDependencyObject2( iface );
    struct xaml_dp_callback_entry *entry;

    LIST_FOR_EACH_ENTRY( entry, &obj->dp_callbacks, struct xaml_dp_callback_entry, entry )
    {
        if (entry->token == token)
        {
            list_remove( &entry->entry );
            if (entry->callback) IDependencyPropertyChangedCallback_Release( entry->callback );
            free( entry );
            return S_OK;
        }
    }
    return S_OK;
}

static const IDependencyObject2Vtbl depobj2_vtbl =
{
    depobj2_QueryInterface, depobj2_AddRef, depobj2_Release,
    depobj2_GetIids, depobj2_GetRuntimeClassName, depobj2_GetTrustLevel,
    depobj2_RegisterPropertyChangedCallback,
    depobj2_UnregisterPropertyChangedCallback,
};

/* ============================================================================
 * IWeakReference & IWeakReferenceSource (required by C++/WinRT / WinUI 2.8)
 * ============================================================================ */
struct xaml_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    struct xaml_object *target;
};

static inline struct xaml_weak_ref *weak_from_iface( IWeakReference *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_weak_ref, IWeakReference_iface );
}

static HRESULT WINAPI xaml_weak_QueryInterface( IWeakReference *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IWeakReference ) ||
        IsEqualGUID( riid, &IID_IAgileObject ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI xaml_weak_AddRef( IWeakReference *iface )
{
    struct xaml_weak_ref *impl = weak_from_iface( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI xaml_weak_Release( IWeakReference *iface )
{
    struct xaml_weak_ref *impl = weak_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI xaml_weak_Resolve( IWeakReference *iface, REFIID riid, IInspectable **out )
{
    struct xaml_weak_ref *impl = weak_from_iface( iface );
    HRESULT hr = S_OK;

    if (!out) return E_POINTER;
    *out = NULL;

    AcquireSRWLockShared( &impl->lock );
    if (impl->target && impl->target->ref > 0)
    {
        hr = IInspectable_QueryInterface( impl->target->outer, riid, (void **)out );
        if (hr == E_NOINTERFACE) hr = S_OK;
    }
    ReleaseSRWLockShared( &impl->lock );
    return hr;
}

static const IWeakReferenceVtbl xaml_weak_ref_vtbl =
{
    xaml_weak_QueryInterface,
    xaml_weak_AddRef,
    xaml_weak_Release,
    xaml_weak_Resolve,
};

static inline struct xaml_object *obj_from_IWeakReferenceSource( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_object, IWeakReferenceSource_iface );
}

static HRESULT WINAPI xaml_weak_src_QueryInterface( IWeakReferenceSource *iface, REFIID riid, void **out )
{
    struct xaml_object *obj = obj_from_IWeakReferenceSource( iface );
    return IInspectable_QueryInterface( obj->outer, riid, out );
}

static ULONG WINAPI xaml_weak_src_AddRef( IWeakReferenceSource *iface )
{
    struct xaml_object *obj = obj_from_IWeakReferenceSource( iface );
    return IInspectable_AddRef( obj->outer );
}

static ULONG WINAPI xaml_weak_src_Release( IWeakReferenceSource *iface )
{
    struct xaml_object *obj = obj_from_IWeakReferenceSource( iface );
    return IInspectable_Release( obj->outer );
}

static HRESULT WINAPI xaml_weak_src_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **weak_ref )
{
    struct xaml_object *obj = obj_from_IWeakReferenceSource( iface );
    struct xaml_weak_ref *w;

    if (!weak_ref) return E_POINTER;
    *weak_ref = NULL;

    w = obj->weak_ref;
    if (!w)
    {
        struct xaml_weak_ref *nw = calloc( 1, sizeof(*nw) );
        if (!nw) return E_OUTOFMEMORY;
        nw->IWeakReference_iface.lpVtbl = &xaml_weak_ref_vtbl;
        nw->ref = 1; /* Owned by obj->weak_ref */
        InitializeSRWLock( &nw->lock );
        nw->target = obj;
        w = InterlockedCompareExchangePointer( (void **)&obj->weak_ref, nw, NULL );
        if (w) free( nw );
        else w = nw;
    }

    *weak_ref = &w->IWeakReference_iface;
    IWeakReference_AddRef( *weak_ref );
    return S_OK;
}

static const IWeakReferenceSourceVtbl xaml_weak_src_vtbl =
{
    xaml_weak_src_QueryInterface,
    xaml_weak_src_AddRef,
    xaml_weak_src_Release,
    xaml_weak_src_GetWeakReference,
};

struct xaml_generic_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    SRWLOCK lock;
    IUnknown *target;
};

static inline struct xaml_generic_weak_ref *gweak_from_iface( IWeakReference *i )
{ return CONTAINING_RECORD( i, struct xaml_generic_weak_ref, IWeakReference_iface ); }

static HRESULT WINAPI gweak_QI( IWeakReference *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IWeakReference ) ||
        IsEqualGUID( riid, &IID_IAgileObject ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI gweak_AddRef( IWeakReference *iface )
{ return InterlockedIncrement( &gweak_from_iface( iface )->ref ); }
static ULONG WINAPI gweak_Release( IWeakReference *iface )
{
    struct xaml_generic_weak_ref *w = gweak_from_iface( iface );
    ULONG ref = InterlockedDecrement( &w->ref );
    if (!ref) free( w );
    return ref;
}
static HRESULT WINAPI gweak_Resolve( IWeakReference *iface, REFIID riid, IInspectable **out )
{
    struct xaml_generic_weak_ref *w = gweak_from_iface( iface );
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    AcquireSRWLockShared( &w->lock );
    if (w->target)
    {
        hr = IUnknown_QueryInterface( w->target, riid, (void **)out );
        if (hr == E_NOINTERFACE) hr = S_OK;
    }
    ReleaseSRWLockShared( &w->lock );
    return hr;
}
static const IWeakReferenceVtbl gweak_vtbl = { gweak_QI, gweak_AddRef, gweak_Release, gweak_Resolve };

HRESULT xaml_generic_weak_ref_get( struct xaml_generic_weak_ref **slot, IUnknown *target, IWeakReference **out )
{
    struct xaml_generic_weak_ref *w;
    if (!slot || !out) return E_POINTER;
    *out = NULL;
    w = *slot;
    if (!w)
    {
        struct xaml_generic_weak_ref *nw = calloc( 1, sizeof(*nw) );
        if (!nw) return E_OUTOFMEMORY;
        nw->IWeakReference_iface.lpVtbl = &gweak_vtbl;
        nw->ref = 1;
        InitializeSRWLock( &nw->lock );
        nw->target = target;
        w = InterlockedCompareExchangePointer( (void **)slot, nw, NULL );
        if (w) free( nw );
        else w = nw;
    }
    *out = &w->IWeakReference_iface;
    IWeakReference_AddRef( *out );
    return S_OK;
}

void xaml_generic_weak_ref_invalidate( struct xaml_generic_weak_ref **slot )
{
    struct xaml_generic_weak_ref *w;
    if (!slot || !*slot) return;
    w = *slot;
    *slot = NULL;
    AcquireSRWLockExclusive( &w->lock );
    w->target = NULL;
    ReleaseSRWLockExclusive( &w->lock );
    IWeakReference_Release( &w->IWeakReference_iface );
}

const struct xaml_vtable_hooks xaml_dependency_object_hooks = { 0 };

void xaml_object_init( struct xaml_object *obj, enum xaml_class_id class_id,
                       const WCHAR *runtime_class_name,
                       const struct xaml_vtable_hooks *hooks, IInspectable *outer )
{
    obj->inner_inspectable.lpVtbl = &inner_inspectable_vtbl;
    obj->IDependencyObject_iface.lpVtbl = &depobj_vtbl;
    obj->IDependencyObject2_iface.lpVtbl = &depobj2_vtbl;
    obj->IWeakReferenceSource_iface.lpVtbl = &xaml_weak_src_vtbl;
    obj->outer = outer ? outer : &obj->inner_inspectable;
    obj->ref = 1;
    obj->weak_ref = NULL;
    obj->class_id = class_id;
    obj->runtime_class_name = runtime_class_name;
    obj->xaml_type_name = NULL;
    obj->hooks = hooks ? hooks : &xaml_dependency_object_hooks;
    list_init( &obj->dp_values );
    list_init( &obj->dp_callbacks );
    list_init( &obj->bindings );
    obj->next_dp_cb_token = 0;
    obj->ext_data = NULL;
    TRACE( "init %p class %d (%s) outer %p\n", obj, class_id, debugstr_w( runtime_class_name ), outer );
}

static void xaml_object_free_bindings( struct xaml_object *obj );

void xaml_object_destroy( struct xaml_object *obj )
{
    struct xaml_dp_value_entry *ve, *vnext;
    struct xaml_dp_callback_entry *ce, *cnext;

    free( obj->xaml_type_name );
    obj->xaml_type_name = NULL;
    if (obj->weak_ref)
    {
        struct xaml_weak_ref *w = obj->weak_ref;
        obj->weak_ref = NULL;
        AcquireSRWLockExclusive( &w->lock );
        w->target = NULL;
        ReleaseSRWLockExclusive( &w->lock );
        IWeakReference_Release( &w->IWeakReference_iface );
    }

    LIST_FOR_EACH_ENTRY_SAFE( ve, vnext, &obj->dp_values, struct xaml_dp_value_entry, entry )
    {
        list_remove( &ve->entry );
        if (ve->value) IInspectable_Release( ve->value );
        free( ve );
    }
    LIST_FOR_EACH_ENTRY_SAFE( ce, cnext, &obj->dp_callbacks, struct xaml_dp_callback_entry, entry )
    {
        list_remove( &ce->entry );
        if (ce->callback) IDependencyPropertyChangedCallback_Release( ce->callback );
        free( ce );
    }
    xaml_object_free_bindings( obj );
    if (obj->data_template_component) { IDataTemplateComponent_Release( obj->data_template_component ); obj->data_template_component = NULL; }
    if (obj->data_template_extension) { IDataTemplateExtension_Release( obj->data_template_extension ); obj->data_template_extension = NULL; }
}

HRESULT xaml_object_qi_outer( struct xaml_object *obj, REFIID riid, void **out )
{
    if (!obj || !out) return E_INVALIDARG;
    *out = NULL;
    return IInspectable_QueryInterface( obj->outer, riid, out );
}

struct xaml_object *xaml_object_from_inspectable( IInspectable *iface )
{
    struct xaml_object *obj = NULL;
    if (!iface) return NULL;
    if (SUCCEEDED(IInspectable_QueryInterface( iface, &IID_IXamlInternalObject, (void **)&obj )))
        return obj;
    return NULL;
}

/* ============================================================================
 * DependencyObject & DependencyProperty Factories
 * ============================================================================ */
struct depobj_factory
{
    IActivationFactory IActivationFactory_iface;
    IDependencyObjectFactory IDependencyObjectFactory_iface;
    LONG ref;
};

static inline struct depobj_factory *depobj_factory_from_IActivationFactory( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct depobj_factory, IActivationFactory_iface );
}
static HRESULT WINAPI depobj_factory_QueryInterface( IActivationFactory *iface, REFIID riid, void **out )
{
    struct depobj_factory *impl = depobj_factory_from_IActivationFactory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_IDependencyObjectFactory ))
    {
        *out = &impl->IDependencyObjectFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI depobj_factory_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI depobj_factory_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI depobj_factory_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI depobj_factory_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI depobj_factory_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI depobj_factory_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }

static const IActivationFactoryVtbl depobj_factory_vtbl =
{
    depobj_factory_QueryInterface, depobj_factory_AddRef, depobj_factory_Release,
    depobj_factory_GetIids, depobj_factory_GetRuntimeClassName, depobj_factory_GetTrustLevel,
    depobj_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( depobj_cf, IDependencyObjectFactory, struct depobj_factory, IActivationFactory_iface )

static HRESULT WINAPI depobj_cf_CreateInstance( IDependencyObjectFactory *iface, IInspectable *outer,
                                                IInspectable **inner, IDependencyObject **out )
{
    struct xaml_object *obj;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;

    obj = calloc( 1, sizeof(*obj) );
    if (!obj) return E_OUTOFMEMORY;
    xaml_object_init( obj, XAML_CLASS_DEPENDENCY_OBJECT, RuntimeClass_Windows_UI_Xaml_DependencyObject,
                      &xaml_dependency_object_hooks, outer );

    if (inner)
    {
        *inner = &obj->inner_inspectable;
        *out = &obj->IDependencyObject_iface;
        IInspectable_AddRef( obj->outer );
    }
    else
    {
        *out = &obj->IDependencyObject_iface;
    }
    return S_OK;
}

static const IDependencyObjectFactoryVtbl depobj_cf_vtbl =
{
    depobj_cf_QueryInterface, depobj_cf_AddRef, depobj_cf_Release,
    depobj_cf_GetIids, depobj_cf_GetRuntimeClassName, depobj_cf_GetTrustLevel,
    depobj_cf_CreateInstance,
};

static struct depobj_factory depobj_factory_inst =
{
    { &depobj_factory_vtbl },
    { &depobj_cf_vtbl },
    1
};
IActivationFactory *dependency_object_factory = &depobj_factory_inst.IActivationFactory_iface;

/* DependencyProperty Statics Factory */
struct dp_statics_factory
{
    IActivationFactory IActivationFactory_iface;
    IDependencyPropertyStatics IDependencyPropertyStatics_iface;
};

static inline struct dp_statics_factory *dp_sf_from_IActivationFactory( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct dp_statics_factory, IActivationFactory_iface );
}
static HRESULT WINAPI dp_sf_QueryInterface( IActivationFactory *iface, REFIID riid, void **out )
{
    struct dp_statics_factory *impl = dp_sf_from_IActivationFactory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_IDependencyPropertyStatics ))
    {
        *out = &impl->IDependencyPropertyStatics_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dp_sf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI dp_sf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI dp_sf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI dp_sf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI dp_sf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI dp_sf_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl dp_sf_vtbl =
{
    dp_sf_QueryInterface, dp_sf_AddRef, dp_sf_Release,
    dp_sf_GetIids, dp_sf_GetRuntimeClassName, dp_sf_GetTrustLevel, dp_sf_ActivateInstance,
};

DEFINE_IINSPECTABLE( dp_statics, IDependencyPropertyStatics, struct dp_statics_factory, IActivationFactory_iface )

static HRESULT WINAPI dp_statics_get_UnsetValue( IDependencyPropertyStatics *iface, IInspectable **value )
{
    if (!value) return E_POINTER;
    *value = xaml_get_unset_value();
    IInspectable_AddRef( *value );
    return S_OK;
}

static void dp_synthesize_default_for_type( TypeName prop_type, IInspectable **out )
{
    const WCHAR *tname = prop_type.Name ? WindowsGetStringRawBuffer( prop_type.Name, NULL ) : NULL;
    if (!tname || !*tname || !out) return;

    if (!wcscmp( tname, L"Boolean" ) || !wcscmp( tname, L"System.Boolean" ))
        xaml_box_boolean( FALSE, out );
    else if (!wcscmp( tname, L"Int32" ) || !wcscmp( tname, L"System.Int32" ) ||
             !wcscmp( tname, L"Int16" ) || !wcscmp( tname, L"System.Int16" ) ||
             !wcscmp( tname, L"UInt16" ) || !wcscmp( tname, L"System.UInt16" ) ||
             !wcscmp( tname, L"Byte" ) || !wcscmp( tname, L"System.Byte" ) ||
             !wcscmp( tname, L"Int64" ) || !wcscmp( tname, L"System.Int64" ) ||
             !wcscmp( tname, L"UInt64" ) || !wcscmp( tname, L"System.UInt64" ) ||
             !wcscmp( tname, L"Char16" ) || !wcscmp( tname, L"System.Char" ))
        xaml_box_int32( 0, out );
    else if (!wcscmp( tname, L"UInt32" ) || !wcscmp( tname, L"System.UInt32" ))
        xaml_box_uint32( 0, out );
    else if (!wcscmp( tname, L"Double" ) || !wcscmp( tname, L"System.Double" ))
        xaml_box_double( 0.0, out );
    else if (!wcscmp( tname, L"Single" ) || !wcscmp( tname, L"System.Single" ))
        xaml_box_float( 0.0f, out );
    else if (!wcscmp( tname, L"Windows.UI.Xaml.Thickness" ))
    {
        Thickness z = { 0, 0, 0, 0 };
        xaml_box_thickness( z, out );
    }
    else if (!wcscmp( tname, L"Windows.UI.Xaml.CornerRadius" ))
    {
        CornerRadius z = { 0, 0, 0, 0 };
        xaml_box_corner_radius( z, out );
    }
    else if (!wcscmp( tname, L"Windows.UI.Xaml.GridLength" ))
    {
        GridLength z = { 0.0, GridUnitType_Auto };
        xaml_box_grid_length( z, out );
    }
    else if (!wcscmp( tname, L"Windows.UI.Color" ))
    {
        Color z = { 0, 0, 0, 0 };
        xaml_box_color( z, out );
    }
    else if (!wcscmp( tname, L"Windows.Foundation.Point" ))
    {
        Point z = { 0.0f, 0.0f };
        xaml_box_point( z, out );
    }
    else if (!wcscmp( tname, L"Windows.Foundation.Size" ))
    {
        Size z = { 0.0f, 0.0f };
        xaml_box_size( z, out );
    }
    else if (!wcscmp( tname, L"Windows.Foundation.Rect" ))
    {
        Rect z = { 0.0f, 0.0f, 0.0f, 0.0f };
        xaml_box_rect( z, out );
    }
    else if (!wcscmp( tname, L"Windows.Foundation.TimeSpan" ))
    {
        TimeSpan z = { 0 };
        xaml_box_timespan( z, out );
    }
    else if (!wcscmp( tname, L"Windows.UI.Xaml.Duration" ))
    {
        Duration z = { { 0 }, DurationType_Automatic };
        xaml_box_duration( z, out );
    }
    else if (!wcscmp( tname, L"Windows.UI.Xaml.Visibility" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.HorizontalAlignment" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.VerticalAlignment" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.ElementTheme" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.FlowDirection" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.TextAlignment" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.TextWrapping" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.Orientation" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.ScrollMode" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.ScrollBarVisibility" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.SplitViewDisplayMode" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.SplitViewPanePlacement" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.ClickMode" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Controls.ListViewSelectionMode" ) ||
             !wcscmp( tname, L"Windows.UI.Xaml.Media.Stretch" ))
    {
        xaml_box_int32( 0, out );
    }
    else if (wcscmp( tname, L"String" ) && wcscmp( tname, L"System.String" ) &&
             wcscmp( tname, L"Object" ) && wcscmp( tname, L"System.Object" ))
    {
        IXamlMetadataProvider *prov = xaml_get_global_metadata_provider();
        if (prov)
        {
            IXamlType *xt = NULL;
            if (SUCCEEDED(IXamlMetadataProvider_GetXamlType( prov, prop_type, &xt )) && xt)
            {
                IXamlType *base = NULL;
                if (SUCCEEDED(IXamlType_get_BaseType( xt, &base )) && base)
                {
                    HSTRING bname = NULL;
                    if (SUCCEEDED(IXamlType_get_FullName( base, &bname )) && bname)
                    {
                        const WCHAR *bs = WindowsGetStringRawBuffer( bname, NULL );
                        if (bs && !wcscmp( bs, L"System.Enum" ))
                        {
                            HSTRING hzero = NULL;
                            WindowsCreateString( L"0", 1, &hzero );
                            if (FAILED(IXamlType_CreateFromString( xt, hzero, out )) || !*out)
                                xaml_box_int32( 0, out );
                            WindowsDeleteString( hzero );
                        }
                        WindowsDeleteString( bname );
                    }
                    IXamlType_Release( base );
                }
                IXamlType_Release( xt );
            }
        }
    }
}

static HRESULT register_dp_common( HSTRING name, TypeName prop_type, TypeName owner_type,
                                   IPropertyMetadata *meta, BOOL attached, IDependencyProperty **result )
{
    const WCHAR *name_buf = WindowsGetStringRawBuffer( name, NULL );
    const WCHAR *owner_buf = owner_type.Name ? WindowsGetStringRawBuffer( owner_type.Name, NULL ) : L"";
    IInspectable *def_val = NULL;
    ICreateDefaultValueCallback *create_cb = NULL;
    struct xaml_dp *dp;

    if (!result) return E_POINTER;
    *result = NULL;
    if (!name_buf || !*name_buf) return E_INVALIDARG;

    if (meta)
    {
        IPropertyMetadata_get_DefaultValue( meta, &def_val );
        IPropertyMetadata_get_CreateDefaultValueCallback( meta, &create_cb );
    }
    if (!def_val && !create_cb)
        dp_synthesize_default_for_type( prop_type, &def_val );

    /* Extract optional PropertyChangedCallback from our internal metadata struct if present */
    dp = xaml_dp_register_internal( XAML_DP_NONE, name_buf, owner_buf, prop_type, owner_type,
                                    def_val, NULL, attached );
    if (def_val) IInspectable_Release( def_val );
    if (!dp)
    {
        if (create_cb) ICreateDefaultValueCallback_Release( create_cb );
        return E_OUTOFMEMORY;
    }
    if (create_cb)
        dp->create_default_cb = create_cb; /* takes ownership */

    if (meta)
    {
        /* Forward callback pointer if this is our PropertyMetadata implementation */
        IPropertyChangedCallback *cb = NULL;
        static const GUID IID_IXamlInternalMetaCB =
            { 0x8f92c4a4, 0x4b77, 0x4c1d, { 0x91, 0xe4, 0x3b, 0x2f, 0x5c, 0x88, 0x19, 0x04 } };
        if (SUCCEEDED(IPropertyMetadata_QueryInterface( meta, &IID_IXamlInternalMetaCB, (void **)&cb )) && cb)
        {
            dp->changed_cb = cb; /* already AddRef'd */
        }
    }

    *result = &dp->IDependencyProperty_iface;
    IDependencyProperty_AddRef( *result );
    return S_OK;
}

static HRESULT WINAPI dp_statics_Register( IDependencyPropertyStatics *iface, HSTRING name, TypeName prop_type,
                                           TypeName owner_type, IPropertyMetadata *meta, IDependencyProperty **result )
{
    return register_dp_common( name, prop_type, owner_type, meta, FALSE, result );
}

static HRESULT WINAPI dp_statics_RegisterAttached( IDependencyPropertyStatics *iface, HSTRING name, TypeName prop_type,
                                                   TypeName owner_type, IPropertyMetadata *meta, IDependencyProperty **result )
{
    return register_dp_common( name, prop_type, owner_type, meta, TRUE, result );
}

static const IDependencyPropertyStaticsVtbl dp_statics_vtbl =
{
    dp_statics_QueryInterface, dp_statics_AddRef, dp_statics_Release,
    dp_statics_GetIids, dp_statics_GetRuntimeClassName, dp_statics_GetTrustLevel,
    dp_statics_get_UnsetValue,
    dp_statics_Register,
    dp_statics_RegisterAttached,
};

static struct dp_statics_factory dp_sf_inst = { { &dp_sf_vtbl }, { &dp_statics_vtbl } };
IActivationFactory *dependency_property_factory = &dp_sf_inst.IActivationFactory_iface;

/* ============================================================================
 * PropertyMetadata
 * ============================================================================ */
static const GUID IID_IXamlInternalMetaCB =
    { 0x8f92c4a4, 0x4b77, 0x4c1d, { 0x91, 0xe4, 0x3b, 0x2f, 0x5c, 0x88, 0x19, 0x04 } };

struct xaml_property_metadata
{
    IInspectable inner_inspectable;
    IPropertyMetadata IPropertyMetadata_iface;
    IInspectable *outer;
    LONG ref;
    IInspectable *default_value;
    ICreateDefaultValueCallback *create_default_cb;
    IPropertyChangedCallback *changed_cb;
};

static inline struct xaml_property_metadata *pmeta_from_inner( IInspectable *i )
{
    return CONTAINING_RECORD( i, struct xaml_property_metadata, inner_inspectable );
}

static HRESULT WINAPI pmeta_inner_QI( IInspectable *iface, REFIID riid, void **out )
{
    struct xaml_property_metadata *impl = pmeta_from_inner( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IXamlInternalMetaCB ))
    {
        *out = impl->changed_cb;
        if (impl->changed_cb) IPropertyChangedCallback_AddRef( impl->changed_cb );
        return impl->changed_cb ? S_OK : E_NOINTERFACE;
    }
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ))
    {
        *out = &impl->inner_inspectable;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_IPropertyMetadata ))
    {
        *out = &impl->IPropertyMetadata_iface;
        IInspectable_AddRef( impl->outer );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pmeta_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &pmeta_from_inner( i )->ref ); }
static ULONG WINAPI pmeta_inner_Release( IInspectable *i )
{
    struct xaml_property_metadata *impl = pmeta_from_inner( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->default_value) IInspectable_Release( impl->default_value );
        if (impl->create_default_cb) ICreateDefaultValueCallback_Release( impl->create_default_cb );
        if (impl->changed_cb) IPropertyChangedCallback_Release( impl->changed_cb );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI pmeta_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI pmeta_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_PropertyMetadata,
                                wcslen( RuntimeClass_Windows_UI_Xaml_PropertyMetadata ), n );
}
static HRESULT WINAPI pmeta_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const IInspectableVtbl pmeta_inner_vtbl =
{
    pmeta_inner_QI, pmeta_inner_AddRef, pmeta_inner_Release,
    pmeta_inner_GetIids, pmeta_inner_GetRuntimeClassName, pmeta_inner_GetTrustLevel,
};

DEFINE_XAML_IINSPECTABLE( pmeta, IPropertyMetadata, struct xaml_property_metadata, impl )

static HRESULT WINAPI pmeta_get_DefaultValue( IPropertyMetadata *iface, IInspectable **val )
{
    struct xaml_property_metadata *impl = impl_from_IPropertyMetadata( iface );
    if (!val) return E_POINTER;
    *val = impl->default_value;
    if (*val) IInspectable_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI pmeta_get_CreateDefaultValueCallback( IPropertyMetadata *iface, ICreateDefaultValueCallback **val )
{
    struct xaml_property_metadata *impl = impl_from_IPropertyMetadata( iface );
    if (!val) return E_POINTER;
    *val = impl->create_default_cb;
    if (*val) ICreateDefaultValueCallback_AddRef( *val );
    return S_OK;
}

static const IPropertyMetadataVtbl pmeta_vtbl =
{
    pmeta_QueryInterface, pmeta_AddRef, pmeta_Release,
    pmeta_GetIids, pmeta_GetRuntimeClassName, pmeta_GetTrustLevel,
    pmeta_get_DefaultValue,
    pmeta_get_CreateDefaultValueCallback,
};

static HRESULT create_property_metadata( IInspectable *default_val, IPropertyChangedCallback *cb,
                                         IInspectable *outer, IInspectable **inner, IPropertyMetadata **out )
{
    struct xaml_property_metadata *m = calloc( 1, sizeof(*m) );
    if (!m) return E_OUTOFMEMORY;
    m->inner_inspectable.lpVtbl = &pmeta_inner_vtbl;
    m->IPropertyMetadata_iface.lpVtbl = &pmeta_vtbl;
    m->outer = outer ? outer : &m->inner_inspectable;
    m->ref = 1;
    m->default_value = default_val;
    if (default_val) IInspectable_AddRef( default_val );
    m->changed_cb = cb;
    if (cb) IPropertyChangedCallback_AddRef( cb );
    if (inner)
    {
        *inner = &m->inner_inspectable;
        *out = &m->IPropertyMetadata_iface;
        IInspectable_AddRef( m->outer );
    }
    else
    {
        *out = &m->IPropertyMetadata_iface;
    }
    return S_OK;
}

struct pmeta_factory
{
    IActivationFactory IActivationFactory_iface;
    IPropertyMetadataFactory IPropertyMetadataFactory_iface;
    IPropertyMetadataStatics IPropertyMetadataStatics_iface;
};

static inline struct pmeta_factory *pmeta_f_from_af( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct pmeta_factory, IActivationFactory_iface );
}
static HRESULT WINAPI pmeta_f_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    struct pmeta_factory *impl = pmeta_f_from_af( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IPropertyMetadataFactory ))
    { *out = &impl->IPropertyMetadataFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IPropertyMetadataStatics ))
    { *out = &impl->IPropertyMetadataStatics_iface; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI pmeta_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI pmeta_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI pmeta_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI pmeta_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI pmeta_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pmeta_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl pmeta_f_vtbl =
{
    pmeta_f_QI, pmeta_f_AddRef, pmeta_f_Release,
    pmeta_f_GetIids, pmeta_f_GetRuntimeClassName, pmeta_f_GetTrustLevel, pmeta_f_ActivateInstance,
};

DEFINE_IINSPECTABLE( pmeta_cf, IPropertyMetadataFactory, struct pmeta_factory, IActivationFactory_iface )
static HRESULT WINAPI pmeta_cf_CreateWithDefault( IPropertyMetadataFactory *iface, IInspectable *def,
                                                  IInspectable *outer, IInspectable **inner, IPropertyMetadata **out )
{
    return create_property_metadata( def, NULL, outer, inner, out );
}
static HRESULT WINAPI pmeta_cf_CreateWithDefaultAndCallback( IPropertyMetadataFactory *iface, IInspectable *def,
                                                             IPropertyChangedCallback *cb,
                                                             IInspectable *outer, IInspectable **inner, IPropertyMetadata **out )
{
    return create_property_metadata( def, cb, outer, inner, out );
}
static const IPropertyMetadataFactoryVtbl pmeta_cf_vtbl =
{
    pmeta_cf_QueryInterface, pmeta_cf_AddRef, pmeta_cf_Release,
    pmeta_cf_GetIids, pmeta_cf_GetRuntimeClassName, pmeta_cf_GetTrustLevel,
    pmeta_cf_CreateWithDefault,
    pmeta_cf_CreateWithDefaultAndCallback,
};

DEFINE_IINSPECTABLE( pmeta_st, IPropertyMetadataStatics, struct pmeta_factory, IActivationFactory_iface )
static HRESULT WINAPI pmeta_st_CreateDef( IPropertyMetadataStatics *i, IInspectable *d, IPropertyMetadata **o )
{ return create_property_metadata( d, NULL, NULL, NULL, o ); }
static HRESULT WINAPI pmeta_st_CreateDefCb( IPropertyMetadataStatics *i, IInspectable *d, IPropertyChangedCallback *cb, IPropertyMetadata **o )
{ return create_property_metadata( d, cb, NULL, NULL, o ); }
static HRESULT WINAPI pmeta_st_CreateCb( IPropertyMetadataStatics *i, ICreateDefaultValueCallback *cdb, IPropertyMetadata **o )
{
    HRESULT hr = create_property_metadata( NULL, NULL, NULL, NULL, o );
    if (SUCCEEDED(hr) && *o && cdb)
    {
        struct xaml_property_metadata *m = impl_from_IPropertyMetadata( *o );
        m->create_default_cb = cdb;
        ICreateDefaultValueCallback_AddRef( cdb );
    }
    return hr;
}
static HRESULT WINAPI pmeta_st_CreateCbAndChanged( IPropertyMetadataStatics *i, ICreateDefaultValueCallback *cdb, IPropertyChangedCallback *cb, IPropertyMetadata **o )
{
    HRESULT hr = create_property_metadata( NULL, cb, NULL, NULL, o );
    if (SUCCEEDED(hr) && *o && cdb)
    {
        struct xaml_property_metadata *m = impl_from_IPropertyMetadata( *o );
        m->create_default_cb = cdb;
        ICreateDefaultValueCallback_AddRef( cdb );
    }
    return hr;
}
static const IPropertyMetadataStaticsVtbl pmeta_st_vtbl =
{
    pmeta_st_QueryInterface, pmeta_st_AddRef, pmeta_st_Release,
    pmeta_st_GetIids, pmeta_st_GetRuntimeClassName, pmeta_st_GetTrustLevel,
    pmeta_st_CreateDef, pmeta_st_CreateDefCb, pmeta_st_CreateCb, pmeta_st_CreateCbAndChanged,
};

static struct pmeta_factory pmeta_f_inst = { { &pmeta_f_vtbl }, { &pmeta_cf_vtbl }, { &pmeta_st_vtbl } };
IActivationFactory *property_metadata_factory = &pmeta_f_inst.IActivationFactory_iface;

/* ============================================================================
 * PropertyPath, TargetPropertyPath, BindingBase, Binding, BindingOperations,
 * RelativeSource, CollectionViewSource, PropertyChangedEventArgs
 * ============================================================================ */
struct xaml_property_path
{
    struct xaml_object obj;
    IPropertyPath IPropertyPath_iface;
    HSTRING path;
};

static HRESULT ppath_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_property_path *impl = CONTAINING_RECORD( obj, struct xaml_property_path, obj );
    if (IsEqualGUID( riid, &IID_IPropertyPath )) { *out = &impl->IPropertyPath_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void ppath_destroy( struct xaml_object *obj )
{
    struct xaml_property_path *impl = CONTAINING_RECORD( obj, struct xaml_property_path, obj );
    if (impl->path) WindowsDeleteString( impl->path );
}
static const struct xaml_vtable_hooks ppath_hooks = { &xaml_dependency_object_hooks, ppath_qi, ppath_destroy };

DEFINE_XAML_IINSPECTABLE( ppath, IPropertyPath, struct xaml_property_path, &impl->obj )
static HRESULT WINAPI ppath_get_Path( IPropertyPath *iface, HSTRING *val )
{
    struct xaml_property_path *impl = impl_from_IPropertyPath( iface );
    if (!val) return E_POINTER;
    return WindowsDuplicateString( impl->path, val );
}
static const IPropertyPathVtbl ppath_vtbl =
{
    ppath_QueryInterface, ppath_AddRef, ppath_Release,
    ppath_GetIids, ppath_GetRuntimeClassName, ppath_GetTrustLevel,
    ppath_get_Path,
};

struct ppath_factory
{
    IActivationFactory IActivationFactory_iface;
    IPropertyPathFactory IPropertyPathFactory_iface;
};
static inline struct ppath_factory *ppath_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ppath_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ppath_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct ppath_factory *impl = ppath_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IPropertyPathFactory )) { *out = &impl->IPropertyPathFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ppath_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI ppath_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI ppath_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ppath_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI ppath_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ppath_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl ppath_f_vtbl =
{
    ppath_f_QI, ppath_f_AddRef, ppath_f_Release, ppath_f_GetIids, ppath_f_GetRuntimeClassName, ppath_f_GetTrustLevel, ppath_f_ActivateInstance,
};
DEFINE_IINSPECTABLE( ppath_cf, IPropertyPathFactory, struct ppath_factory, IActivationFactory_iface )
static HRESULT WINAPI ppath_cf_CreateInstance( IPropertyPathFactory *iface, HSTRING path, IPropertyPath **out )
{
    struct xaml_property_path *p;
    if (!out) return E_POINTER;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    xaml_object_init( &p->obj, XAML_CLASS_DEPENDENCY_OBJECT, RuntimeClass_Windows_UI_Xaml_PropertyPath, &ppath_hooks, NULL );
    p->IPropertyPath_iface.lpVtbl = &ppath_vtbl;
    if (path) WindowsDuplicateString( path, &p->path );
    *out = &p->IPropertyPath_iface;
    return S_OK;
}
static const IPropertyPathFactoryVtbl ppath_cf_vtbl =
{
    ppath_cf_QueryInterface, ppath_cf_AddRef, ppath_cf_Release,
    ppath_cf_GetIids, ppath_cf_GetRuntimeClassName, ppath_cf_GetTrustLevel,
    ppath_cf_CreateInstance,
};
static struct ppath_factory ppath_f_inst = { { &ppath_f_vtbl }, { &ppath_cf_vtbl } };
IActivationFactory *property_path_factory = &ppath_f_inst.IActivationFactory_iface;

/* TargetPropertyPath */
struct xaml_target_property_path
{
    IInspectable IInspectable_iface;
    ITargetPropertyPath ITargetPropertyPath_iface;
    LONG ref;
    IPropertyPath *path;
    IInspectable *target;
};
static inline struct xaml_target_property_path *tpp_from_insp( IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_target_property_path, IInspectable_iface ); }
static HRESULT WINAPI tpp_insp_QI( IInspectable *i, REFIID riid, void **out )
{
    struct xaml_target_property_path *impl = tpp_from_insp( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ))
    { *out = &impl->IInspectable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( riid, &IID_ITargetPropertyPath ))
    { *out = &impl->ITargetPropertyPath_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tpp_insp_AddRef( IInspectable *i ) { return InterlockedIncrement( &tpp_from_insp( i )->ref ); }
static ULONG WINAPI tpp_insp_Release( IInspectable *i )
{
    struct xaml_target_property_path *impl = tpp_from_insp( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->path) IPropertyPath_Release( impl->path );
        if (impl->target) IInspectable_Release( impl->target );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI tpp_insp_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tpp_insp_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_TargetPropertyPath, wcslen( RuntimeClass_Windows_UI_Xaml_TargetPropertyPath ), n ); }
static HRESULT WINAPI tpp_insp_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl tpp_insp_vtbl = { tpp_insp_QI, tpp_insp_AddRef, tpp_insp_Release, tpp_insp_GetIids, tpp_insp_GetRuntimeClassName, tpp_insp_GetTrustLevel };

DEFINE_IINSPECTABLE( tpp, ITargetPropertyPath, struct xaml_target_property_path, IInspectable_iface )
static HRESULT WINAPI tpp_get_Path( ITargetPropertyPath *i, IPropertyPath **v )
{
    struct xaml_target_property_path *impl = impl_from_ITargetPropertyPath( i );
    *v = impl->path; if (*v) IPropertyPath_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI tpp_put_Path( ITargetPropertyPath *i, IPropertyPath *v )
{
    struct xaml_target_property_path *impl = impl_from_ITargetPropertyPath( i );
    if (impl->path) IPropertyPath_Release( impl->path );
    impl->path = v; if (v) IPropertyPath_AddRef( v ); return S_OK;
}
static HRESULT WINAPI tpp_get_Target( ITargetPropertyPath *i, IInspectable **v )
{
    struct xaml_target_property_path *impl = impl_from_ITargetPropertyPath( i );
    *v = impl->target; if (*v) IInspectable_AddRef( *v ); return S_OK;
}
static HRESULT WINAPI tpp_put_Target( ITargetPropertyPath *i, IInspectable *v )
{
    struct xaml_target_property_path *impl = impl_from_ITargetPropertyPath( i );
    if (impl->target) IInspectable_Release( impl->target );
    impl->target = v; if (v) IInspectable_AddRef( v ); return S_OK;
}
static const ITargetPropertyPathVtbl tpp_vtbl =
{
    tpp_QueryInterface, tpp_AddRef, tpp_Release, tpp_GetIids, tpp_GetRuntimeClassName, tpp_GetTrustLevel,
    tpp_get_Path, tpp_put_Path, tpp_get_Target, tpp_put_Target,
};

struct tpp_factory
{
    IActivationFactory IActivationFactory_iface;
    ITargetPropertyPathFactory ITargetPropertyPathFactory_iface;
};
static inline struct tpp_factory *tpp_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tpp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tpp_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct tpp_factory *impl = tpp_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_ITargetPropertyPathFactory )) { *out = &impl->ITargetPropertyPathFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tpp_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI tpp_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI tpp_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tpp_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI tpp_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tpp_f_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    struct xaml_target_property_path *p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->IInspectable_iface.lpVtbl = &tpp_insp_vtbl;
    p->ITargetPropertyPath_iface.lpVtbl = &tpp_vtbl;
    p->ref = 1;
    *out = (IInspectable *)&p->ITargetPropertyPath_iface;
    return S_OK;
}
static const IActivationFactoryVtbl tpp_f_vtbl =
{
    tpp_f_QI, tpp_f_AddRef, tpp_f_Release, tpp_f_GetIids, tpp_f_GetRuntimeClassName, tpp_f_GetTrustLevel, tpp_f_ActivateInstance,
};
DEFINE_IINSPECTABLE( tpp_cf, ITargetPropertyPathFactory, struct tpp_factory, IActivationFactory_iface )
static HRESULT WINAPI tpp_cf_CreateInstance( ITargetPropertyPathFactory *iface, IDependencyProperty *target_prop, ITargetPropertyPath **out )
{
    IInspectable *insp = NULL;
    HRESULT hr = tpp_f_ActivateInstance( NULL, &insp );
    if (SUCCEEDED(hr)) *out = (ITargetPropertyPath *)insp;
    return hr;
}
static const ITargetPropertyPathFactoryVtbl tpp_cf_vtbl =
{
    tpp_cf_QueryInterface, tpp_cf_AddRef, tpp_cf_Release, tpp_cf_GetIids, tpp_cf_GetRuntimeClassName, tpp_cf_GetTrustLevel, tpp_cf_CreateInstance,
};
static struct tpp_factory tpp_f_inst = { { &tpp_f_vtbl }, { &tpp_cf_vtbl } };
IActivationFactory *target_property_path_factory = &tpp_f_inst.IActivationFactory_iface;

/* BindingBase & Binding */
struct xaml_binding
{
    struct xaml_object obj;
    IBindingBase IBindingBase_iface;
    IBinding IBinding_iface;
    IBinding2 IBinding2_iface;

    IPropertyPath *path;
    BindingMode mode;
    IInspectable *source;
    IRelativeSource *relative_source;
    HSTRING element_name;
    IValueConverter *converter;
    IInspectable *converter_parameter;
    HSTRING converter_language;
    IInspectable *fallback_value;
    IInspectable *target_null_value;
    UpdateSourceTrigger update_source_trigger;
};

static HRESULT binding_qi( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_binding *impl = CONTAINING_RECORD( obj, struct xaml_binding, obj );
    if (IsEqualGUID( riid, &IID_IBindingBase )) { *out = &impl->IBindingBase_iface; return S_OK; }
    if (obj->class_id == XAML_CLASS_BINDING)
    {
        if (IsEqualGUID( riid, &IID_IBinding ))  { *out = &impl->IBinding_iface; return S_OK; }
        if (IsEqualGUID( riid, &IID_IBinding2 )) { *out = &impl->IBinding2_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}

static void binding_destroy( struct xaml_object *obj )
{
    struct xaml_binding *impl = CONTAINING_RECORD( obj, struct xaml_binding, obj );
    if (impl->path) IPropertyPath_Release( impl->path );
    if (impl->source) IInspectable_Release( impl->source );
    if (impl->relative_source) IRelativeSource_Release( impl->relative_source );
    if (impl->element_name) WindowsDeleteString( impl->element_name );
    if (impl->converter) IValueConverter_Release( impl->converter );
    if (impl->converter_parameter) IInspectable_Release( impl->converter_parameter );
    if (impl->converter_language) WindowsDeleteString( impl->converter_language );
    if (impl->fallback_value) IInspectable_Release( impl->fallback_value );
    if (impl->target_null_value) IInspectable_Release( impl->target_null_value );
}

static HRESULT binding_set_prop( struct xaml_object *obj, const WCHAR *name, IInspectable *val )
{
    struct xaml_binding *b = CONTAINING_RECORD( obj, struct xaml_binding, obj );
    if ((!wcscmp( name, L"Path" ) || !wcscmp( name, L"Property" )) && val)
    {
        IPropertyPath *pp = NULL;
        IDependencyProperty *dp_iface = NULL;
        HSTRING s = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyPath, (void **)&pp )))
        {
            if (b->path) IPropertyPath_Release( b->path );
            b->path = pp;
            return S_OK;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IDependencyProperty, (void **)&dp_iface )) && dp_iface)
        {
            struct xaml_dp *dp = dp_from_iface( dp_iface );
            if (dp && dp->name)
                WindowsCreateString( dp->name, wcslen( dp->name ), &s );
            IDependencyProperty_Release( dp_iface );
        }
        if (s || (SUCCEEDED(xaml_unbox_string( val, &s )) && s))
        {
            IPropertyPathFactory *ppf = NULL;
            if (SUCCEEDED(IActivationFactory_QueryInterface( property_path_factory, &IID_IPropertyPathFactory, (void **)&ppf )))
            {
                if (SUCCEEDED(IPropertyPathFactory_CreateInstance( ppf, s, &pp )) && pp)
                {
                    if (b->path) IPropertyPath_Release( b->path );
                    b->path = pp;
                }
                IPropertyPathFactory_Release( ppf );
            }
            WindowsDeleteString( s );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Mode" ) && val)
    {
        INT32 m = 0;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &m ))) { b->mode = (BindingMode)m; return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( s, NULL );
            if (buf && !_wcsicmp( buf, L"TwoWay" )) b->mode = BindingMode_TwoWay;
            else if (buf && !_wcsicmp( buf, L"OneTime" )) b->mode = BindingMode_OneTime;
            else b->mode = BindingMode_OneWay;
            WindowsDeleteString( s );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"ElementName" ) && val)
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            if (b->element_name) WindowsDeleteString( b->element_name );
            b->element_name = s;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Source" ))
    {
        if (b->source) IInspectable_Release( b->source );
        b->source = val; if (val) IInspectable_AddRef( val );
        return S_OK;
    }
    if (!wcscmp( name, L"RelativeSource" ))
    {
        IRelativeSource *rs = NULL;
        if (!val)
        {
            if (b->relative_source) IRelativeSource_Release( b->relative_source );
            b->relative_source = NULL;
            return S_OK;
        }
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IRelativeSource, (void **)&rs )) && rs)
        {
            if (b->relative_source) IRelativeSource_Release( b->relative_source );
            b->relative_source = rs;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Converter" ) && val)
    {
        IValueConverter *vc = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IValueConverter, (void **)&vc )))
        {
            if (b->converter) IValueConverter_Release( b->converter );
            b->converter = vc;
            return S_OK;
        }
    }
    if (!wcscmp( name, L"ConverterParameter" ))
    {
        if (b->converter_parameter) IInspectable_Release( b->converter_parameter );
        b->converter_parameter = val; if (val) IInspectable_AddRef( val );
        return S_OK;
    }
    if (!wcscmp( name, L"FallbackValue" ))
    {
        if (b->fallback_value) IInspectable_Release( b->fallback_value );
        b->fallback_value = val; if (val) IInspectable_AddRef( val );
        return S_OK;
    }
    if (!wcscmp( name, L"TargetNullValue" ))
    {
        if (b->target_null_value) IInspectable_Release( b->target_null_value );
        b->target_null_value = val; if (val) IInspectable_AddRef( val );
        return S_OK;
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks binding_hooks =
{ &xaml_dependency_object_hooks, binding_qi, binding_destroy, NULL, NULL, NULL, NULL, NULL, NULL, binding_set_prop };

DEFINE_XAML_IINSPECTABLE( bbase, IBindingBase, struct xaml_binding, &impl->obj )
static const IBindingBaseVtbl bbase_vtbl =
{
    bbase_QueryInterface, bbase_AddRef, bbase_Release,
    bbase_GetIids, bbase_GetRuntimeClassName, bbase_GetTrustLevel,
};

DEFINE_XAML_IINSPECTABLE( binding, IBinding, struct xaml_binding, &impl->obj )
static HRESULT WINAPI binding_get_Path( IBinding *i, IPropertyPath **v )
{ struct xaml_binding *b = impl_from_IBinding( i ); *v = b->path; if (*v) IPropertyPath_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding_put_Path( IBinding *i, IPropertyPath *v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->path) IPropertyPath_Release( b->path ); b->path = v; if (v) IPropertyPath_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding_get_Mode( IBinding *i, BindingMode *v ) { *v = impl_from_IBinding( i )->mode; return S_OK; }
static HRESULT WINAPI binding_put_Mode( IBinding *i, BindingMode v ) { impl_from_IBinding( i )->mode = v; return S_OK; }
static HRESULT WINAPI binding_get_Source( IBinding *i, IInspectable **v )
{ struct xaml_binding *b = impl_from_IBinding( i ); *v = b->source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding_put_Source( IBinding *i, IInspectable *v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->source) IInspectable_Release( b->source ); b->source = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding_get_RelativeSource( IBinding *i, IRelativeSource **v )
{ struct xaml_binding *b = impl_from_IBinding( i ); *v = b->relative_source; if (*v) IRelativeSource_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding_put_RelativeSource( IBinding *i, IRelativeSource *v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->relative_source) IRelativeSource_Release( b->relative_source ); b->relative_source = v; if (v) IRelativeSource_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding_get_ElementName( IBinding *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IBinding( i )->element_name, v ); }
static HRESULT WINAPI binding_put_ElementName( IBinding *i, HSTRING v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->element_name) WindowsDeleteString( b->element_name ); b->element_name = NULL; return v ? WindowsDuplicateString( v, &b->element_name ) : S_OK; }
static HRESULT WINAPI binding_get_Converter( IBinding *i, IValueConverter **v )
{ struct xaml_binding *b = impl_from_IBinding( i ); *v = b->converter; if (*v) IValueConverter_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding_put_Converter( IBinding *i, IValueConverter *v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->converter) IValueConverter_Release( b->converter ); b->converter = v; if (v) IValueConverter_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding_get_ConverterParameter( IBinding *i, IInspectable **v )
{ struct xaml_binding *b = impl_from_IBinding( i ); *v = b->converter_parameter; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding_put_ConverterParameter( IBinding *i, IInspectable *v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->converter_parameter) IInspectable_Release( b->converter_parameter ); b->converter_parameter = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding_get_ConverterLanguage( IBinding *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IBinding( i )->converter_language, v ); }
static HRESULT WINAPI binding_put_ConverterLanguage( IBinding *i, HSTRING v )
{ struct xaml_binding *b = impl_from_IBinding( i ); if (b->converter_language) WindowsDeleteString( b->converter_language ); b->converter_language = NULL; return v ? WindowsDuplicateString( v, &b->converter_language ) : S_OK; }

static const IBindingVtbl binding_vtbl =
{
    binding_QueryInterface, binding_AddRef, binding_Release,
    binding_GetIids, binding_GetRuntimeClassName, binding_GetTrustLevel,
    binding_get_Path, binding_put_Path,
    binding_get_Mode, binding_put_Mode,
    binding_get_Source, binding_put_Source,
    binding_get_RelativeSource, binding_put_RelativeSource,
    binding_get_ElementName, binding_put_ElementName,
    binding_get_Converter, binding_put_Converter,
    binding_get_ConverterParameter, binding_put_ConverterParameter,
    binding_get_ConverterLanguage, binding_put_ConverterLanguage,
};

DEFINE_XAML_IINSPECTABLE( binding2, IBinding2, struct xaml_binding, &impl->obj )
static HRESULT WINAPI binding2_get_FallbackValue( IBinding2 *i, IInspectable **v )
{ struct xaml_binding *b = impl_from_IBinding2( i ); *v = b->fallback_value; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding2_put_FallbackValue( IBinding2 *i, IInspectable *v )
{ struct xaml_binding *b = impl_from_IBinding2( i ); if (b->fallback_value) IInspectable_Release( b->fallback_value ); b->fallback_value = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding2_get_TargetNullValue( IBinding2 *i, IInspectable **v )
{ struct xaml_binding *b = impl_from_IBinding2( i ); *v = b->target_null_value; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI binding2_put_TargetNullValue( IBinding2 *i, IInspectable *v )
{ struct xaml_binding *b = impl_from_IBinding2( i ); if (b->target_null_value) IInspectable_Release( b->target_null_value ); b->target_null_value = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI binding2_get_UpdateSourceTrigger( IBinding2 *i, UpdateSourceTrigger *v ) { *v = impl_from_IBinding2( i )->update_source_trigger; return S_OK; }
static HRESULT WINAPI binding2_put_UpdateSourceTrigger( IBinding2 *i, UpdateSourceTrigger v ) { impl_from_IBinding2( i )->update_source_trigger = v; return S_OK; }

static const IBinding2Vtbl binding2_vtbl =
{
    binding2_QueryInterface, binding2_AddRef, binding2_Release,
    binding2_GetIids, binding2_GetRuntimeClassName, binding2_GetTrustLevel,
    binding2_get_FallbackValue, binding2_put_FallbackValue,
    binding2_get_TargetNullValue, binding2_put_TargetNullValue,
    binding2_get_UpdateSourceTrigger, binding2_put_UpdateSourceTrigger,
};

static struct xaml_binding *create_binding_obj( enum xaml_class_id cid, const WCHAR *cls_name, IInspectable *outer )
{
    struct xaml_binding *b = calloc( 1, sizeof(*b) );
    if (!b) return NULL;
    xaml_object_init( &b->obj, cid, cls_name, &binding_hooks, outer );
    b->IBindingBase_iface.lpVtbl = &bbase_vtbl;
    b->IBinding_iface.lpVtbl = &binding_vtbl;
    b->IBinding2_iface.lpVtbl = &binding2_vtbl;
    b->mode = BindingMode_OneWay;
    return b;
}

/* BindingBase Factory */
struct bbase_factory { IActivationFactory IActivationFactory_iface; IBindingBaseFactory IBindingBaseFactory_iface; };
static inline struct bbase_factory *bbase_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bbase_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bbase_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct bbase_factory *impl = bbase_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IBindingBaseFactory )) { *out = &impl->IBindingBaseFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bbase_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI bbase_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI bbase_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI bbase_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI bbase_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI bbase_f_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    struct xaml_binding *b = create_binding_obj( XAML_CLASS_BINDING_BASE, RuntimeClass_Windows_UI_Xaml_Data_BindingBase, NULL );
    if (!b) return E_OUTOFMEMORY;
    *out = (IInspectable *)&b->IBindingBase_iface;
    return S_OK;
}
static const IActivationFactoryVtbl bbase_f_vtbl = { bbase_f_QI, bbase_f_AddRef, bbase_f_Release, bbase_f_GetIids, bbase_f_GetRuntimeClassName, bbase_f_GetTrustLevel, bbase_f_ActivateInstance };
DEFINE_IINSPECTABLE( bbase_cf, IBindingBaseFactory, struct bbase_factory, IActivationFactory_iface )
static HRESULT WINAPI bbase_cf_CreateInstance( IBindingBaseFactory *i, IInspectable *outer, IInspectable **inner, IBindingBase **out )
{
    struct xaml_binding *b = create_binding_obj( XAML_CLASS_BINDING_BASE, RuntimeClass_Windows_UI_Xaml_Data_BindingBase, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->IBindingBase_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->IBindingBase_iface;
    return S_OK;
}
static const IBindingBaseFactoryVtbl bbase_cf_vtbl = { bbase_cf_QueryInterface, bbase_cf_AddRef, bbase_cf_Release, bbase_cf_GetIids, bbase_cf_GetRuntimeClassName, bbase_cf_GetTrustLevel, bbase_cf_CreateInstance };
static struct bbase_factory bbase_f_inst = { { &bbase_f_vtbl }, { &bbase_cf_vtbl } };
IActivationFactory *binding_base_factory = &bbase_f_inst.IActivationFactory_iface;

/* Binding Factory */
struct binding_factory { IActivationFactory IActivationFactory_iface; IBindingFactory IBindingFactory_iface; };
static inline struct binding_factory *binding_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct binding_factory, IActivationFactory_iface ); }
static HRESULT WINAPI binding_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct binding_factory *impl = binding_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IBindingFactory )) { *out = &impl->IBindingFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI binding_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI binding_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI binding_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI binding_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI binding_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI binding_f_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    struct xaml_binding *b = create_binding_obj( XAML_CLASS_BINDING, RuntimeClass_Windows_UI_Xaml_Data_Binding, NULL );
    if (!b) return E_OUTOFMEMORY;
    *out = (IInspectable *)&b->IBinding_iface;
    return S_OK;
}
static const IActivationFactoryVtbl binding_f_vtbl = { binding_f_QI, binding_f_AddRef, binding_f_Release, binding_f_GetIids, binding_f_GetRuntimeClassName, binding_f_GetTrustLevel, binding_f_ActivateInstance };
DEFINE_IINSPECTABLE( binding_cf, IBindingFactory, struct binding_factory, IActivationFactory_iface )
static HRESULT WINAPI binding_cf_CreateInstance( IBindingFactory *i, IInspectable *outer, IInspectable **inner, IBinding **out )
{
    struct xaml_binding *b = create_binding_obj( XAML_CLASS_BINDING, RuntimeClass_Windows_UI_Xaml_Data_Binding, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->IBinding_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->IBinding_iface;
    return S_OK;
}
static const IBindingFactoryVtbl binding_cf_vtbl = { binding_cf_QueryInterface, binding_cf_AddRef, binding_cf_Release, binding_cf_GetIids, binding_cf_GetRuntimeClassName, binding_cf_GetTrustLevel, binding_cf_CreateInstance };
static struct binding_factory binding_f_inst = { { &binding_f_vtbl }, { &binding_cf_vtbl } };
IActivationFactory *binding_factory = &binding_f_inst.IActivationFactory_iface;

/* BindingOperations Statics */
struct bindops_factory { IActivationFactory IActivationFactory_iface; IBindingOperationsStatics IBindingOperationsStatics_iface; };
static inline struct bindops_factory *bindops_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bindops_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bindops_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct bindops_factory *impl = bindops_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IBindingOperationsStatics )) { *out = &impl->IBindingOperationsStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bindops_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI bindops_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI bindops_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI bindops_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI bindops_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI bindops_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl bindops_f_vtbl = { bindops_f_QI, bindops_f_AddRef, bindops_f_Release, bindops_f_GetIids, bindops_f_GetRuntimeClassName, bindops_f_GetTrustLevel, bindops_f_ActivateInstance };
DEFINE_IINSPECTABLE( bindops_st, IBindingOperationsStatics, struct bindops_factory, IActivationFactory_iface )
struct xaml_binding_entry;

struct xaml_binding_npc_listener
{
    IPropertyChangedEventHandler IPropertyChangedEventHandler_iface;
    LONG ref;
    struct xaml_object *target_obj;
    struct xaml_binding_entry *entry;
};

struct xaml_binding_dp_listener
{
    IDependencyPropertyChangedCallback IDependencyPropertyChangedCallback_iface;
    LONG ref;
    struct xaml_object *target_obj;
    struct xaml_binding_entry *entry;
};

struct xaml_binding_entry
{
    struct list entry;
    IDependencyProperty *dp;
    WCHAR *target_owner;
    WCHAR *prop_name;
    IBinding *binding;
    IInspectable *templated_parent;
    BOOL is_template_binding;
    WCHAR *src_owner;
    WCHAR *src_prop;
    BOOL evaluating;

    INotifyPropertyChanged *npc_source;
    EventRegistrationToken npc_token;
    struct xaml_binding_npc_listener *npc_listener;
    WCHAR *npc_prop_filter;

    IDependencyObject2 *dp_source;
    BOOL dp_source_is_self;
    IDependencyProperty *dp_sub_dp;
    INT64 dp_token;
    struct xaml_binding_dp_listener *dp_listener;
};

static void xaml_eval_single_binding( struct xaml_object *obj, struct xaml_binding_entry *be, IInspectable *dc_override );

static inline struct xaml_binding_npc_listener *npc_listener_from_iface( IPropertyChangedEventHandler *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_binding_npc_listener, IPropertyChangedEventHandler_iface );
}

static HRESULT WINAPI npc_listener_QI( IPropertyChangedEventHandler *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IAgileObject ) ||
        IsEqualGUID( riid, &IID_IPropertyChangedEventHandler ))
    {
        *out = iface;
        IPropertyChangedEventHandler_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI npc_listener_AddRef( IPropertyChangedEventHandler *iface )
{
    return InterlockedIncrement( &npc_listener_from_iface( iface )->ref );
}
static ULONG WINAPI npc_listener_Release( IPropertyChangedEventHandler *iface )
{
    struct xaml_binding_npc_listener *impl = npc_listener_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI npc_listener_Invoke( IPropertyChangedEventHandler *iface, IInspectable *sender,
                                           IPropertyChangedEventArgs *e )
{
    struct xaml_binding_npc_listener *impl = npc_listener_from_iface( iface );
    struct xaml_object *target = impl->target_obj;
    struct xaml_binding_entry *be = impl->entry;
    BOOL match = TRUE;

    if (!target || !be || be->evaluating) return S_OK;

    if (e && be->npc_prop_filter && be->npc_prop_filter[0])
    {
        HSTRING changed = NULL;
        if (SUCCEEDED(IPropertyChangedEventArgs_get_PropertyName( e, &changed )) && changed)
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( changed, NULL );
            if (buf && buf[0] && wcscmp( buf, be->npc_prop_filter ))
                match = FALSE;
            WindowsDeleteString( changed );
        }
    }
    if (!match) return S_OK;

    if (target->outer) IInspectable_AddRef( target->outer );
    xaml_eval_single_binding( target, be, NULL );
    if (target->outer) IInspectable_Release( target->outer );
    return S_OK;
}
static const IPropertyChangedEventHandlerVtbl npc_listener_vtbl =
{
    npc_listener_QI,
    npc_listener_AddRef,
    npc_listener_Release,
    npc_listener_Invoke,
};

static inline struct xaml_binding_dp_listener *dp_listener_from_iface( IDependencyPropertyChangedCallback *iface )
{
    return CONTAINING_RECORD( iface, struct xaml_binding_dp_listener, IDependencyPropertyChangedCallback_iface );
}

static HRESULT WINAPI dp_listener_QI( IDependencyPropertyChangedCallback *iface, REFIID riid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IAgileObject ) ||
        IsEqualGUID( riid, &IID_IDependencyPropertyChangedCallback ))
    {
        *out = iface;
        IDependencyPropertyChangedCallback_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI dp_listener_AddRef( IDependencyPropertyChangedCallback *iface )
{
    return InterlockedIncrement( &dp_listener_from_iface( iface )->ref );
}
static ULONG WINAPI dp_listener_Release( IDependencyPropertyChangedCallback *iface )
{
    struct xaml_binding_dp_listener *impl = dp_listener_from_iface( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI dp_listener_Invoke( IDependencyPropertyChangedCallback *iface, IDependencyObject *sender,
                                          IDependencyProperty *dp )
{
    struct xaml_binding_dp_listener *impl = dp_listener_from_iface( iface );
    struct xaml_object *target = impl->target_obj;
    struct xaml_binding_entry *be = impl->entry;

    if (!target || !be || be->evaluating) return S_OK;
    if (target->outer) IInspectable_AddRef( target->outer );
    xaml_eval_single_binding( target, be, NULL );
    if (target->outer) IInspectable_Release( target->outer );
    return S_OK;
}
static const IDependencyPropertyChangedCallbackVtbl dp_listener_vtbl =
{
    dp_listener_QI,
    dp_listener_AddRef,
    dp_listener_Release,
    dp_listener_Invoke,
};

static void xaml_binding_unsubscribe( struct xaml_binding_entry *be )
{
    if (be->npc_listener)
    {
        be->npc_listener->target_obj = NULL;
        be->npc_listener->entry = NULL;
    }
    if (be->npc_source)
    {
        INotifyPropertyChanged_remove_PropertyChanged( be->npc_source, be->npc_token );
        INotifyPropertyChanged_Release( be->npc_source );
        be->npc_source = NULL;
    }
    if (be->npc_listener)
    {
        IPropertyChangedEventHandler_Release( &be->npc_listener->IPropertyChangedEventHandler_iface );
        be->npc_listener = NULL;
    }
    free( be->npc_prop_filter );
    be->npc_prop_filter = NULL;

    if (be->dp_listener)
    {
        be->dp_listener->target_obj = NULL;
        be->dp_listener->entry = NULL;
    }
    if (be->dp_source && be->dp_sub_dp)
    {
        IDependencyObject2_UnregisterPropertyChangedCallback( be->dp_source, be->dp_sub_dp, be->dp_token );
    }
    if (be->dp_source && !be->dp_source_is_self)
        IDependencyObject2_Release( be->dp_source );
    be->dp_source = NULL;
    be->dp_source_is_self = FALSE;
    if (be->dp_sub_dp)
    {
        IDependencyProperty_Release( be->dp_sub_dp );
        be->dp_sub_dp = NULL;
    }
    if (be->dp_listener)
    {
        IDependencyPropertyChangedCallback_Release( &be->dp_listener->IDependencyPropertyChangedCallback_iface );
        be->dp_listener = NULL;
    }
    be->dp_token = 0;
}

static void xaml_binding_subscribe_source( struct xaml_object *obj, struct xaml_binding_entry *be,
                                           IInspectable *src, const WCHAR *first_seg, const WCHAR *src_owner )
{
    INotifyPropertyChanged *npc = NULL;
    IDependencyObject2 *do2 = NULL;
    BOOL is_self = (src == obj->outer);

    if (!obj || !be || !src) return;

    /* Subscribe to INotifyPropertyChanged if supported and not already subscribed to this source */
    if (!be->is_template_binding &&
        SUCCEEDED(IInspectable_QueryInterface( src, &IID_INotifyPropertyChanged, (void **)&npc )) && npc)
    {
        if (be->npc_source != npc)
        {
            struct xaml_binding_npc_listener *l = calloc( 1, sizeof(*l) );
            if (be->npc_listener)
            {
                be->npc_listener->target_obj = NULL;
                be->npc_listener->entry = NULL;
                if (be->npc_source)
                {
                    INotifyPropertyChanged_remove_PropertyChanged( be->npc_source, be->npc_token );
                    INotifyPropertyChanged_Release( be->npc_source );
                    be->npc_source = NULL;
                }
                IPropertyChangedEventHandler_Release( &be->npc_listener->IPropertyChangedEventHandler_iface );
                be->npc_listener = NULL;
            }
            if (l)
            {
                l->IPropertyChangedEventHandler_iface.lpVtbl = &npc_listener_vtbl;
                l->ref = 1;
                l->target_obj = obj;
                l->entry = be;
                if (SUCCEEDED(INotifyPropertyChanged_add_PropertyChanged( npc, &l->IPropertyChangedEventHandler_iface, &be->npc_token )))
                {
                    be->npc_source = npc;
                    be->npc_listener = l;
                    free( be->npc_prop_filter );
                    be->npc_prop_filter = (first_seg && *first_seg) ? wcsdup( first_seg ) : NULL;
                    npc = NULL;
                }
                else
                {
                    l->target_obj = NULL;
                    l->entry = NULL;
                    IPropertyChangedEventHandler_Release( &l->IPropertyChangedEventHandler_iface );
                }
            }
        }
        if (npc) INotifyPropertyChanged_Release( npc );
    }

    /* Subscribe to IDependencyObject2::RegisterPropertyChangedCallback when binding to a DependencyObject property */
    if (first_seg && *first_seg &&
        SUCCEEDED(IInspectable_QueryInterface( src, &IID_IDependencyObject2, (void **)&do2 )) && do2)
    {
        struct xaml_dp *sub_dp = NULL;
        HSTRING rcn = NULL;
        const WCHAR *rcn_buf = NULL;

        if (src_owner && *src_owner)
            sub_dp = xaml_dp_find_by_name( src_owner, first_seg );
        if (!sub_dp && SUCCEEDED(IInspectable_GetRuntimeClassName( src, &rcn )) && rcn && WindowsGetStringLen( rcn ) > 0)
        {
            rcn_buf = WindowsGetStringRawBuffer( rcn, NULL );
            sub_dp = xaml_dp_find_by_name( rcn_buf, first_seg );
        }
        if (!sub_dp)
        {
            struct xaml_object *src_xo = xaml_object_from_inspectable( src );
            const WCHAR *owner = (src_owner && *src_owner) ? src_owner :
                                 (rcn_buf && *rcn_buf) ? rcn_buf :
                                 (src_xo && src_xo->runtime_class_name) ? src_xo->runtime_class_name :
                                 L"Windows.UI.Xaml.DependencyObject";
            TypeName pt = { NULL, TypeKind_Primitive }, ot = { NULL, TypeKind_Metadata };
            WindowsCreateString( owner, wcslen( owner ), &ot.Name );
            sub_dp = xaml_dp_register_internal( XAML_DP_NONE, first_seg, owner, pt, ot, NULL, NULL, FALSE );
            if (ot.Name) WindowsDeleteString( ot.Name );
        }
        if (rcn) WindowsDeleteString( rcn );

        if (sub_dp)
        {
            IDependencyProperty *dp_iface = &sub_dp->IDependencyProperty_iface;
            if (be->dp_source != do2 || be->dp_sub_dp != dp_iface)
            {
                struct xaml_binding_dp_listener *dl = calloc( 1, sizeof(*dl) );
                if (be->dp_listener)
                {
                    be->dp_listener->target_obj = NULL;
                    be->dp_listener->entry = NULL;
                    if (be->dp_source && be->dp_sub_dp)
                        IDependencyObject2_UnregisterPropertyChangedCallback( be->dp_source, be->dp_sub_dp, be->dp_token );
                    if (be->dp_source && !be->dp_source_is_self)
                        IDependencyObject2_Release( be->dp_source );
                    be->dp_source = NULL;
                    be->dp_source_is_self = FALSE;
                    if (be->dp_sub_dp) { IDependencyProperty_Release( be->dp_sub_dp ); be->dp_sub_dp = NULL; }
                    IDependencyPropertyChangedCallback_Release( &be->dp_listener->IDependencyPropertyChangedCallback_iface );
                    be->dp_listener = NULL;
                }
                if (dl)
                {
                    dl->IDependencyPropertyChangedCallback_iface.lpVtbl = &dp_listener_vtbl;
                    dl->ref = 1;
                    dl->target_obj = obj;
                    dl->entry = be;
                    if (SUCCEEDED(IDependencyObject2_RegisterPropertyChangedCallback( do2, dp_iface,
                            &dl->IDependencyPropertyChangedCallback_iface, &be->dp_token )))
                    {
                        be->dp_source = do2;
                        be->dp_source_is_self = is_self;
                        if (is_self)
                        {
                            /* Drop the extra ref from QI so Self bindings do not create a ref cycle */
                            IDependencyObject2_Release( do2 );
                        }
                        do2 = NULL;
                        be->dp_sub_dp = dp_iface;
                        IDependencyProperty_AddRef( dp_iface );
                        be->dp_listener = dl;
                    }
                    else
                    {
                        dl->target_obj = NULL;
                        dl->entry = NULL;
                        IDependencyPropertyChangedCallback_Release( &dl->IDependencyPropertyChangedCallback_iface );
                    }
                }
            }
        }
        if (do2) IDependencyObject2_Release( do2 );
    }
}

static void xaml_object_free_bindings( struct xaml_object *obj )
{
    struct xaml_binding_entry *be, *bnext;
    LIST_FOR_EACH_ENTRY_SAFE( be, bnext, &obj->bindings, struct xaml_binding_entry, entry )
    {
        list_remove( &be->entry );
        xaml_binding_unsubscribe( be );
        if (be->dp) IDependencyProperty_Release( be->dp );
        if (be->binding) IBinding_Release( be->binding );
        if (be->templated_parent) IInspectable_Release( be->templated_parent );
        free( be->target_owner );
        free( be->prop_name );
        free( be->src_owner );
        free( be->src_prop );
        free( be );
    }
}

static HRESULT xaml_resolve_binding_segment( IInspectable *cur, const WCHAR *seg, IInspectable **out )
{
    struct xaml_object *xo;
    ICustomPropertyProvider *cpp = NULL;
    struct xaml_application *app;

    if (!cur || !seg || !*seg || !out) return E_INVALIDARG;
    *out = NULL;

    /* 1. Try XAML object property hook or registered DependencyProperty */
    xo = xaml_object_from_inspectable( cur );
    if (xo)
    {
        const struct xaml_vtable_hooks *h;
        struct xaml_dp *dp;
        HSTRING rcn = NULL;
        for (h = xo->hooks; h; h = h->base)
        {
            if (h->get_property_by_name && SUCCEEDED(h->get_property_by_name( xo, seg, out )))
                return S_OK;
        }
        if (SUCCEEDED(IInspectable_GetRuntimeClassName( cur, &rcn )) && rcn && WindowsGetStringLen( rcn ) > 0)
        {
            dp = xaml_dp_find_by_name( WindowsGetStringRawBuffer( rcn, NULL ), seg );
            WindowsDeleteString( rcn );
            if (dp && SUCCEEDED(xaml_object_get_value( xo, &dp->IDependencyProperty_iface, out )))
                return S_OK;
        }
        dp = xaml_dp_find_by_name( xo->runtime_class_name, seg );
        if (dp && SUCCEEDED(xaml_object_get_value( xo, &dp->IDependencyProperty_iface, out )))
            return S_OK;
    }

    /* 2. Try ICustomPropertyProvider (standard UWP C# / .NET Native ViewModel binding) */
    if (SUCCEEDED(IInspectable_QueryInterface( cur, &IID_ICustomPropertyProvider, (void **)&cpp )) && cpp)
    {
        HSTRING hseg = NULL;
        ICustomProperty *cp = NULL;
        HRESULT hr = E_FAIL;
        if (SUCCEEDED(WindowsCreateString( seg, wcslen( seg ), &hseg )))
        {
            if (SUCCEEDED(ICustomPropertyProvider_GetCustomProperty( cpp, hseg, &cp )) && cp)
            {
                hr = ICustomProperty_GetValue( cp, cur, out );
                ICustomProperty_Release( cp );
            }
            WindowsDeleteString( hseg );
        }
        ICustomPropertyProvider_Release( cpp );
        if (SUCCEEDED(hr)) return S_OK;
    }

    /* 3. Try app IXamlMetadataProvider (covers generated IXamlType/IXamlMember ViewModels & Controls) */
    {
        IXamlMetadataProvider *prov = xaml_get_global_metadata_provider();
        BOOL rel_prov = FALSE;
        if (!prov)
        {
            app = xaml_get_current_application();
            if (app && SUCCEEDED(xaml_object_qi_outer( &app->obj, &IID_IXamlMetadataProvider, (void **)&prov )) && prov)
                rel_prov = TRUE;
        }
        if (prov)
        {
            HSTRING rcn = NULL;
            const WCHAR *lookup_name = NULL;
            if (SUCCEEDED(IInspectable_GetRuntimeClassName( cur, &rcn )) && rcn && WindowsGetStringLen( rcn ) > 0)
                lookup_name = WindowsGetStringRawBuffer( rcn, NULL );
            if (xo && xo->xaml_type_name && (!lookup_name || !wcsncmp( lookup_name, L"Windows.UI.Xaml.", 16 )))
                lookup_name = xo->xaml_type_name;
            if (lookup_name && lookup_name[0])
            {
                HSTRING hlookup = NULL;
                IXamlType *xt = NULL;
                if (SUCCEEDED(WindowsCreateString( lookup_name, wcslen( lookup_name ), &hlookup )) && hlookup)
                {
                    if (SUCCEEDED(IXamlMetadataProvider_GetXamlTypeByFullName( prov, hlookup, &xt )) && xt)
                    {
                        HSTRING hseg = NULL;
                        IXamlMember *xm = NULL;
                        HRESULT hr = E_FAIL;
                        if (SUCCEEDED(WindowsCreateString( seg, wcslen( seg ), &hseg )))
                        {
                            if (SUCCEEDED(IXamlType_GetMember( xt, hseg, &xm )) && xm)
                            {
                                hr = IXamlMember_GetValue( xm, cur, out );
                                IXamlMember_Release( xm );
                            }
                            WindowsDeleteString( hseg );
                        }
                        IXamlType_Release( xt );
                        if (SUCCEEDED(hr))
                        {
                            WindowsDeleteString( hlookup );
                            if (rcn) WindowsDeleteString( rcn );
                            if (rel_prov) IXamlMetadataProvider_Release( prov );
                            return S_OK;
                        }
                    }
                    WindowsDeleteString( hlookup );
                }
            }
            if (rcn) WindowsDeleteString( rcn );
            if (rel_prov) IXamlMetadataProvider_Release( prov );
        }
    }

    return E_FAIL;
}

static struct xaml_dp *xaml_dp_find_by_owner_suffix( const WCHAR *owner_suffix, const WCHAR *prop_name )
{
    struct xaml_dp *dp, *fallback = NULL;
    size_t slen;
    if (!prop_name || !*prop_name) return NULL;
    if (!owner_suffix || !*owner_suffix) return xaml_dp_find_by_name( NULL, prop_name );
    if (!dp_cs_initialized) xaml_dp_registry_init();
    slen = wcslen( owner_suffix );
    EnterCriticalSection( &dp_cs );
    for (dp = dp_hash_buckets[dp_hash_wstr( prop_name ) & (DP_HASH_BUCKETS - 1)]; dp; dp = dp->hash_next)
    {
        if (dp->name && !wcscmp( dp->name, prop_name ))
        {
            if (dp->owner_type_name)
            {
                size_t olen = wcslen( dp->owner_type_name );
                if (!wcscmp( dp->owner_type_name, owner_suffix ) ||
                    (olen > slen && dp->owner_type_name[olen - slen - 1] == '.' &&
                     !wcscmp( dp->owner_type_name + olen - slen, owner_suffix )))
                {
                    LeaveCriticalSection( &dp_cs );
                    return dp;
                }
            }
            if (!fallback) fallback = dp;
        }
    }
    LeaveCriticalSection( &dp_cs );
    return fallback;
}

static HRESULT xaml_resolve_attached_segment( IInspectable *cur, const WCHAR *paren_seg, IInspectable **out )
{
    /* paren_seg is "prefix:Owner.Prop" or "Owner.Prop" (parens already stripped) */
    const WCHAR *dot = wcsrchr( paren_seg, '.' );
    const WCHAR *owner_start = paren_seg;
    const WCHAR *colon;
    WCHAR owner_short[128];
    const WCHAR *prop_name;
    struct xaml_object *xo;

    if (!cur || !dot || !dot[1] || !out) return E_FAIL;
    *out = NULL;
    colon = wcschr( paren_seg, ':' );
    if (colon && colon < dot) owner_start = colon + 1;
    {
        size_t olen = (size_t)(dot - owner_start);
        if (olen >= ARRAY_SIZE( owner_short )) olen = ARRAY_SIZE( owner_short ) - 1;
        memcpy( owner_short, owner_start, olen * sizeof(WCHAR) );
        owner_short[olen] = 0;
    }
    prop_name = dot + 1;

    xo = xaml_object_from_inspectable( cur );
    if (xo)
    {
        struct xaml_dp *dp = xaml_dp_find_by_owner_suffix( owner_short, prop_name );
        if (dp && SUCCEEDED(xaml_object_get_value( xo, &dp->IDependencyProperty_iface, out )))
            return S_OK;
    }
    if (SUCCEEDED(xaml_xbf_try_metadata_get( owner_short, prop_name, cur, out )))
        return S_OK;
    return xaml_resolve_binding_segment( cur, prop_name, out );
}

static HRESULT xaml_resolve_binding_path( IInspectable *src, const WCHAR *path, IInspectable **out )
{
    const WCHAR *p = path;
    IInspectable *cur;

    if (!src || !out) return E_INVALIDARG;
    *out = NULL;
    if (!p || !*p || !wcscmp( p, L"." ))
    {
        *out = src;
        IInspectable_AddRef( src );
        return S_OK;
    }

    cur = src;
    IInspectable_AddRef( cur );
    while (*p && cur)
    {
        WCHAR seg[256];
        UINT32 n = 0;
        IInspectable *next = NULL;
        HRESULT hr;
        BOOL is_attached = FALSE;

        while (*p == '.') p++;
        if (!*p) break;
        if (*p == '(')
        {
            p++;
            is_attached = TRUE;
            while (*p && *p != ')' && n + 1 < ARRAY_SIZE( seg ))
                seg[n++] = *p++;
            if (*p == ')') p++;
        }
        else
        {
            /* Detect unparenthesized attached-DP path from TemplateBinding, e.g. "ui:NavItemIconHelper.UnselectedIcon" */
            const WCHAR *colon = wcschr( p, ':' );
            const WCHAR *dot = wcschr( p, '.' );
            if (colon && dot && colon < dot)
            {
                is_attached = TRUE;
                while (*p && *p != '.' && n + 1 < ARRAY_SIZE( seg ))
                    seg[n++] = *p++;
                if (*p == '.' && n + 1 < ARRAY_SIZE( seg ))
                    seg[n++] = *p++;
                while (*p && *p != '.' && n + 1 < ARRAY_SIZE( seg ))
                    seg[n++] = *p++;
            }
            else
            {
                while (*p && *p != '.' && n + 1 < ARRAY_SIZE( seg ))
                    seg[n++] = *p++;
            }
        }
        seg[n] = 0;

        hr = is_attached ? xaml_resolve_attached_segment( cur, seg, &next )
                         : xaml_resolve_binding_segment( cur, seg, &next );
        IInspectable_Release( cur );
        if (FAILED(hr)) return hr;
        cur = next;
    }
    *out = cur;
    return S_OK;
}

static void xaml_binding_apply_value( struct xaml_object *obj, struct xaml_binding_entry *be, IInspectable *val )
{
    if (be->dp)
    {
        struct xaml_dp *dp_impl = dp_from_iface( be->dp );
        const WCHAR *pname = be->prop_name ? be->prop_name : (dp_impl ? dp_impl->name : NULL);
        xaml_object_set_value( obj, be->dp, val );
        if (pname && (!dp_impl || !dp_impl->is_attached))
        {
            if (FAILED(xaml_set_property_generic( obj->outer, pname, val )))
                xaml_xbf_try_metadata_set( be->target_owner, pname, obj->outer, val );
        }
    }
    else if (be->prop_name)
    {
        if (FAILED(xaml_set_property_generic( obj->outer, be->prop_name, val )))
        {
            if (FAILED(xaml_xbf_try_metadata_set( be->target_owner, be->prop_name, obj->outer, val )))
            {
                struct xaml_dp *dp = xaml_dp_find_by_owner_suffix( be->target_owner, be->prop_name );
                if (dp) xaml_object_set_value( obj, &dp->IDependencyProperty_iface, val );
            }
        }
    }
}

static void xaml_eval_single_binding( struct xaml_object *obj, struct xaml_binding_entry *be, IInspectable *dc_override )
{
    IInspectable *src = NULL;
    HSTRING elem_name = NULL;
    IRelativeSource *rel_src = NULL;
    IPropertyPath *pp = NULL;
    HSTRING path_hs = NULL;
    const WCHAR *path_str = NULL;
    WCHAR first_seg[128];
    IInspectable *val = NULL;
    IValueConverter *conv = NULL;
    BindingMode mode = BindingMode_OneWay;
    HRESULT resolve_hr = E_FAIL;

    if (!obj || !be || be->evaluating) return;
    if (!be->binding && !be->is_template_binding) return;
    be->evaluating = TRUE;

    first_seg[0] = 0;

    if (be->is_template_binding)
    {
        if (!be->templated_parent || !be->src_prop) { be->evaluating = FALSE; return; }
        src = be->templated_parent;
        IInspectable_AddRef( src );
        path_str = be->src_prop;
        lstrcpynW( first_seg, be->src_prop, ARRAY_SIZE( first_seg ) );

        xaml_binding_subscribe_source( obj, be, src, first_seg, be->src_owner );

        if (be->src_owner && be->src_owner[0])
        {
            struct xaml_object *src_xo = xaml_object_from_inspectable( src );
            struct xaml_dp *src_dp = src_xo ? xaml_dp_find_by_owner_suffix( be->src_owner, be->src_prop ) : NULL;
            if (src_dp)
                resolve_hr = xaml_object_get_value( src_xo, &src_dp->IDependencyProperty_iface, &val );
        }
        if (FAILED(resolve_hr))
            resolve_hr = xaml_resolve_binding_segment( src, be->src_prop, &val );
        if (FAILED(resolve_hr))
            resolve_hr = xaml_xbf_try_metadata_get( be->src_owner, be->src_prop, src, &val );
        if (SUCCEEDED(resolve_hr))
        {
            xaml_binding_apply_value( obj, be, val );
            if (val) IInspectable_Release( val );
        }
        IInspectable_Release( src );
        be->evaluating = FALSE;
        return;
    }

    IBinding_get_Mode( be->binding, &mode );
    IBinding_get_Source( be->binding, &src );
    if (!src)
    {
        IBinding_get_ElementName( be->binding, &elem_name );
        if (elem_name && WindowsGetStringLen( elem_name ) > 0)
        {
            struct xaml_uielement *u = xaml_uielement_from_inspectable( obj->outer );
            if (u)
            {
                struct xaml_uielement *root = u;
                while (root->parent) root = root->parent;
                xaml_frameworkelement_find_name_walk( root, WindowsGetStringRawBuffer( elem_name, NULL ), &src );
            }
        }
        if (elem_name) WindowsDeleteString( elem_name );
    }
    if (!src)
    {
        IBinding_get_RelativeSource( be->binding, &rel_src );
        if (rel_src)
        {
            RelativeSourceMode rmode = RelativeSourceMode_None;
            IRelativeSource_get_Mode( rel_src, &rmode );
            if (rmode == RelativeSourceMode_Self)
            {
                src = obj->outer;
                if (src) IInspectable_AddRef( src );
            }
            else if (rmode == RelativeSourceMode_TemplatedParent && be->templated_parent)
            {
                src = be->templated_parent;
                IInspectable_AddRef( src );
            }
            IRelativeSource_Release( rel_src );
        }
    }
    if (!src)
    {
        if (dc_override)
        {
            src = dc_override;
            IInspectable_AddRef( src );
        }
        else
        {
            struct xaml_uielement *cur = xaml_uielement_from_inspectable( obj->outer );
            while (cur)
            {
                struct xaml_frameworkelement *fe = xaml_frameworkelement_from_inspectable( cur->obj.outer );
                if (fe && fe->data_context)
                {
                    src = fe->data_context;
                    IInspectable_AddRef( src );
                    break;
                }
                cur = cur->parent;
            }
        }
    }
    if (!src) { be->evaluating = FALSE; return; }

    IBinding_get_Path( be->binding, &pp );
    if (pp)
    {
        IPropertyPath_get_Path( pp, &path_hs );
        if (path_hs) path_str = WindowsGetStringRawBuffer( path_hs, NULL );
        IPropertyPath_Release( pp );
    }

    if (path_str && *path_str && wcscmp( path_str, L"." ))
    {
        const WCHAR *p = path_str;
        UINT32 n = 0;
        while (*p == '.') p++;
        if (*p == '(')
        {
            const WCHAR *close = wcschr( p + 1, ')' );
            const WCHAR *dot = wcschr( p + 1, '.' );
            if (dot && (!close || dot < close))
            {
                p = dot + 1;
                while (*p && *p != ')' && *p != '.' && n + 1 < ARRAY_SIZE( first_seg ))
                    first_seg[n++] = *p++;
            }
        }
        else
        {
            const WCHAR *colon = wcschr( p, ':' );
            const WCHAR *dot = wcschr( p, '.' );
            if (colon && dot && colon < dot)
                p = dot + 1;
            while (*p && *p != '.' && *p != '[' && n + 1 < ARRAY_SIZE( first_seg ))
                first_seg[n++] = *p++;
        }
        first_seg[n] = 0;
    }

    resolve_hr = xaml_resolve_binding_path( src, path_str, &val );

    if (mode != BindingMode_OneTime)
        xaml_binding_subscribe_source( obj, be, src, first_seg, NULL );

    if (SUCCEEDED(resolve_hr))
    {
        if (SUCCEEDED(IBinding_get_Converter( be->binding, &conv )) && conv)
        {
            IInspectable *param = NULL, *converted = NULL;
            HSTRING lang = NULL;
            TypeName tn = { NULL, TypeKind_Primitive };
            BOOL free_tn = FALSE;
            HRESULT chr;
            if (be->dp)
            {
                struct xaml_dp *tdp = dp_from_iface( be->dp );
                if (tdp && tdp->property_type.Name) tn = tdp->property_type;
                else if (tdp && tdp->id == XAML_DP_UIE_VISIBILITY)
                {
                    if (SUCCEEDED(WindowsCreateString( L"Windows.UI.Xaml.Visibility", 26, &tn.Name )))
                    { tn.Kind = TypeKind_Metadata; free_tn = TRUE; }
                }
            }
            if (!tn.Name && be->prop_name && !wcscmp( be->prop_name, L"Visibility" ))
            {
                if (SUCCEEDED(WindowsCreateString( L"Windows.UI.Xaml.Visibility", 26, &tn.Name )))
                { tn.Kind = TypeKind_Metadata; free_tn = TRUE; }
            }
            IBinding_get_ConverterParameter( be->binding, &param );
            IBinding_get_ConverterLanguage( be->binding, &lang );
            chr = IValueConverter_Convert( conv, val, tn, param, lang, &converted );
            if (SUCCEEDED(chr))
            {
                if (val) IInspectable_Release( val );
                val = converted;
            }
            if (free_tn && tn.Name) WindowsDeleteString( tn.Name );
            if (param) IInspectable_Release( param );
            if (lang) WindowsDeleteString( lang );
            IValueConverter_Release( conv );
        }

        if (!val)
        {
            IBinding2 *b2 = NULL;
            if (SUCCEEDED(IBinding_QueryInterface( be->binding, &IID_IBinding2, (void **)&b2 )) && b2)
            {
                IBinding2_get_TargetNullValue( b2, &val );
                IBinding2_Release( b2 );
            }
        }

        xaml_binding_apply_value( obj, be, val );
        if (val) IInspectable_Release( val );
    }
    else
    {
        IBinding2 *b2 = NULL;
        if (SUCCEEDED(IBinding_QueryInterface( be->binding, &IID_IBinding2, (void **)&b2 )) && b2)
        {
            IInspectable *fb = NULL;
            if (SUCCEEDED(IBinding2_get_FallbackValue( b2, &fb )) && fb)
            {
                xaml_binding_apply_value( obj, be, fb );
                IInspectable_Release( fb );
            }
            IBinding2_Release( b2 );
        }
    }

    if (path_hs) WindowsDeleteString( path_hs );
    IInspectable_Release( src );
    be->evaluating = FALSE;
}

HRESULT xaml_object_add_template_binding( struct xaml_object *target_obj, IDependencyProperty *target_dp,
                                          const WCHAR *target_owner, const WCHAR *target_prop,
                                          IInspectable *templated_parent, const WCHAR *src_owner, const WCHAR *src_prop )
{
    struct xaml_binding_entry *be, *cur;

    if (!target_obj || !templated_parent || !src_prop || !*src_prop || (!target_dp && !target_prop))
        return E_INVALIDARG;

    LIST_FOR_EACH_ENTRY( cur, &target_obj->bindings, struct xaml_binding_entry, entry )
    {
        if ((target_dp && cur->dp == target_dp) ||
            (!target_dp && target_prop && cur->prop_name && !wcscmp( cur->prop_name, target_prop )))
        {
            xaml_binding_unsubscribe( cur );
            if (cur->binding) { IBinding_Release( cur->binding ); cur->binding = NULL; }
            if (cur->templated_parent) IInspectable_Release( cur->templated_parent );
            cur->templated_parent = templated_parent;
            IInspectable_AddRef( templated_parent );
            cur->is_template_binding = TRUE;
            free( cur->target_owner );
            cur->target_owner = target_owner ? wcsdup( target_owner ) : NULL;
            free( cur->src_owner );
            cur->src_owner = src_owner ? wcsdup( src_owner ) : NULL;
            free( cur->src_prop );
            cur->src_prop = wcsdup( src_prop );
            xaml_eval_single_binding( target_obj, cur, NULL );
            return S_OK;
        }
    }

    be = calloc( 1, sizeof(*be) );
    if (!be) return E_OUTOFMEMORY;
    be->dp = target_dp;
    if (target_dp) IDependencyProperty_AddRef( target_dp );
    if (target_owner) be->target_owner = wcsdup( target_owner );
    if (target_prop) be->prop_name = wcsdup( target_prop );
    be->templated_parent = templated_parent;
    IInspectable_AddRef( templated_parent );
    be->is_template_binding = TRUE;
    if (src_owner) be->src_owner = wcsdup( src_owner );
    be->src_prop = wcsdup( src_prop );
    list_add_tail( &target_obj->bindings, &be->entry );
    xaml_eval_single_binding( target_obj, be, NULL );
    return S_OK;
}

HRESULT xaml_object_add_binding( struct xaml_object *obj, IDependencyProperty *dp, const WCHAR *prop_name,
                                 IBindingBase *binding_base, IInspectable *templated_parent )
{
    IBinding *binding = NULL;
    struct xaml_binding_entry *be, *cur;

    if (!obj || !binding_base || (!dp && !prop_name)) return E_INVALIDARG;
    if (FAILED(IBindingBase_QueryInterface( binding_base, &IID_IBinding, (void **)&binding )) || !binding)
        return S_OK;

    /* Replace any existing binding on the same dp / prop_name */
    LIST_FOR_EACH_ENTRY( cur, &obj->bindings, struct xaml_binding_entry, entry )
    {
        if ((dp && cur->dp == dp) || (!dp && prop_name && cur->prop_name && !wcscmp( cur->prop_name, prop_name )))
        {
            xaml_binding_unsubscribe( cur );
            cur->is_template_binding = FALSE;
            if (cur->binding) IBinding_Release( cur->binding );
            cur->binding = binding;
            if (cur->templated_parent) IInspectable_Release( cur->templated_parent );
            cur->templated_parent = templated_parent;
            if (templated_parent) IInspectable_AddRef( templated_parent );
            xaml_eval_single_binding( obj, cur, NULL );
            return S_OK;
        }
    }

    be = calloc( 1, sizeof(*be) );
    if (!be) { IBinding_Release( binding ); return E_OUTOFMEMORY; }
    be->dp = dp;
    if (dp) IDependencyProperty_AddRef( dp );
    if (prop_name) be->prop_name = wcsdup( prop_name );
    be->binding = binding;
    be->templated_parent = templated_parent;
    if (templated_parent) IInspectable_AddRef( templated_parent );
    list_add_tail( &obj->bindings, &be->entry );
    xaml_eval_single_binding( obj, be, NULL );
    return S_OK;
}

void xaml_object_evaluate_bindings( struct xaml_object *obj, IInspectable *dc_override )
{
    struct xaml_binding_entry *be;
    if (!obj || list_empty( &obj->bindings )) return;
    LIST_FOR_EACH_ENTRY( be, &obj->bindings, struct xaml_binding_entry, entry )
        xaml_eval_single_binding( obj, be, dc_override );
}

static HRESULT WINAPI bindops_SetBinding( IBindingOperationsStatics *iface, IDependencyObject *target,
                                          IDependencyProperty *dp, IBindingBase *binding_base )
{
    struct xaml_object *obj;
    if (!target || !dp || !binding_base) return E_INVALIDARG;
    obj = xaml_object_from_inspectable( (IInspectable *)target );
    if (obj)
        return xaml_object_add_binding( obj, dp, NULL, binding_base, NULL );
    return S_OK;
}
static const IBindingOperationsStaticsVtbl bindops_st_vtbl = { bindops_st_QueryInterface, bindops_st_AddRef, bindops_st_Release, bindops_st_GetIids, bindops_st_GetRuntimeClassName, bindops_st_GetTrustLevel, bindops_SetBinding };
static struct bindops_factory bindops_f_inst = { { &bindops_f_vtbl }, { &bindops_st_vtbl } };
IActivationFactory *binding_operations_factory = &bindops_f_inst.IActivationFactory_iface;

/* RelativeSource */
struct xaml_rel_source { struct xaml_object obj; IRelativeSource IRelativeSource_iface; RelativeSourceMode mode; };
static HRESULT relsrc_qi( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_IRelativeSource )) { *out = &CONTAINING_RECORD( o, struct xaml_rel_source, obj )->IRelativeSource_iface; return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT relsrc_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_rel_source *rs = CONTAINING_RECORD( o, struct xaml_rel_source, obj );
    if (!wcscmp( name, L"Mode" ) && val)
    {
        INT32 m = 0;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &m ))) { rs->mode = (RelativeSourceMode)m; return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            const WCHAR *buf = WindowsGetStringRawBuffer( s, NULL );
            if (buf && !_wcsicmp( buf, L"TemplatedParent" )) rs->mode = RelativeSourceMode_TemplatedParent;
            else if (buf && !_wcsicmp( buf, L"Self" )) rs->mode = RelativeSourceMode_Self;
            else rs->mode = RelativeSourceMode_None;
            WindowsDeleteString( s );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks relsrc_hooks =
{ &xaml_dependency_object_hooks, relsrc_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, relsrc_set_prop };
DEFINE_XAML_IINSPECTABLE( relsrc, IRelativeSource, struct xaml_rel_source, &impl->obj )
static HRESULT WINAPI relsrc_get_Mode( IRelativeSource *i, RelativeSourceMode *v ) { *v = impl_from_IRelativeSource( i )->mode; return S_OK; }
static HRESULT WINAPI relsrc_put_Mode( IRelativeSource *i, RelativeSourceMode v ) { impl_from_IRelativeSource( i )->mode = v; return S_OK; }
static const IRelativeSourceVtbl relsrc_vtbl = { relsrc_QueryInterface, relsrc_AddRef, relsrc_Release, relsrc_GetIids, relsrc_GetRuntimeClassName, relsrc_GetTrustLevel, relsrc_get_Mode, relsrc_put_Mode };

struct relsrc_factory { IActivationFactory IActivationFactory_iface; IRelativeSourceFactory IRelativeSourceFactory_iface; };
static inline struct relsrc_factory *relsrc_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct relsrc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI relsrc_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct relsrc_factory *impl = relsrc_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IRelativeSourceFactory )) { *out = &impl->IRelativeSourceFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI relsrc_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI relsrc_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI relsrc_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI relsrc_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI relsrc_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI relsrc_f_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    struct xaml_rel_source *r = calloc( 1, sizeof(*r) );
    if (!r) return E_OUTOFMEMORY;
    xaml_object_init( &r->obj, XAML_CLASS_RELATIVE_SOURCE, RuntimeClass_Windows_UI_Xaml_Data_RelativeSource, &relsrc_hooks, NULL );
    r->IRelativeSource_iface.lpVtbl = &relsrc_vtbl;
    *out = (IInspectable *)&r->IRelativeSource_iface;
    return S_OK;
}
static const IActivationFactoryVtbl relsrc_f_vtbl = { relsrc_f_QI, relsrc_f_AddRef, relsrc_f_Release, relsrc_f_GetIids, relsrc_f_GetRuntimeClassName, relsrc_f_GetTrustLevel, relsrc_f_ActivateInstance };
DEFINE_IINSPECTABLE( relsrc_cf, IRelativeSourceFactory, struct relsrc_factory, IActivationFactory_iface )
static HRESULT WINAPI relsrc_cf_CreateInstance( IRelativeSourceFactory *i, IInspectable *outer, IInspectable **inner, IRelativeSource **out )
{
    struct xaml_rel_source *r = calloc( 1, sizeof(*r) );
    if (!r) return E_OUTOFMEMORY;
    xaml_object_init( &r->obj, XAML_CLASS_RELATIVE_SOURCE, RuntimeClass_Windows_UI_Xaml_Data_RelativeSource, &relsrc_hooks, outer );
    r->IRelativeSource_iface.lpVtbl = &relsrc_vtbl;
    if (inner) { *inner = &r->obj.inner_inspectable; *out = &r->IRelativeSource_iface; IInspectable_AddRef( r->obj.outer ); }
    else *out = &r->IRelativeSource_iface;
    return S_OK;
}
static const IRelativeSourceFactoryVtbl relsrc_cf_vtbl = { relsrc_cf_QueryInterface, relsrc_cf_AddRef, relsrc_cf_Release, relsrc_cf_GetIids, relsrc_cf_GetRuntimeClassName, relsrc_cf_GetTrustLevel, relsrc_cf_CreateInstance };
static struct relsrc_factory relsrc_f_inst = { { &relsrc_f_vtbl }, { &relsrc_cf_vtbl } };
IActivationFactory *relative_source_factory = &relsrc_f_inst.IActivationFactory_iface;

/* CollectionViewSource */
struct xaml_cvs
{
    struct xaml_object obj;
    ICollectionViewSource ICollectionViewSource_iface;
    IInspectable *source;
    ICollectionView *view;
    boolean is_source_grouped;
    IPropertyPath *items_path;
};
static HRESULT cvs_qi( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_ICollectionViewSource )) { *out = &CONTAINING_RECORD( o, struct xaml_cvs, obj )->ICollectionViewSource_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void cvs_destroy( struct xaml_object *o )
{
    struct xaml_cvs *c = CONTAINING_RECORD( o, struct xaml_cvs, obj );
    if (c->source) IInspectable_Release( c->source );
    if (c->view) ICollectionView_Release( c->view );
    if (c->items_path) IPropertyPath_Release( c->items_path );
}
static const struct xaml_vtable_hooks cvs_hooks = { &xaml_dependency_object_hooks, cvs_qi, cvs_destroy };
DEFINE_XAML_IINSPECTABLE( cvs, ICollectionViewSource, struct xaml_cvs, &impl->obj )
static HRESULT WINAPI cvs_get_Source( ICollectionViewSource *i, IInspectable **v )
{ struct xaml_cvs *c = impl_from_ICollectionViewSource( i ); *v = c->source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI cvs_put_Source( ICollectionViewSource *i, IInspectable *v )
{ struct xaml_cvs *c = impl_from_ICollectionViewSource( i ); if (c->source) IInspectable_Release( c->source ); c->source = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static HRESULT WINAPI cvs_get_View( ICollectionViewSource *i, ICollectionView **v )
{ struct xaml_cvs *c = impl_from_ICollectionViewSource( i ); *v = c->view; if (*v) ICollectionView_AddRef( *v ); return S_OK; }
static HRESULT WINAPI cvs_get_IsSourceGrouped( ICollectionViewSource *i, boolean *v ) { *v = impl_from_ICollectionViewSource( i )->is_source_grouped; return S_OK; }
static HRESULT WINAPI cvs_put_IsSourceGrouped( ICollectionViewSource *i, boolean v ) { impl_from_ICollectionViewSource( i )->is_source_grouped = v; return S_OK; }
static HRESULT WINAPI cvs_get_ItemsPath( ICollectionViewSource *i, IPropertyPath **v )
{ struct xaml_cvs *c = impl_from_ICollectionViewSource( i ); *v = c->items_path; if (*v) IPropertyPath_AddRef( *v ); return S_OK; }
static HRESULT WINAPI cvs_put_ItemsPath( ICollectionViewSource *i, IPropertyPath *v )
{ struct xaml_cvs *c = impl_from_ICollectionViewSource( i ); if (c->items_path) IPropertyPath_Release( c->items_path ); c->items_path = v; if (v) IPropertyPath_AddRef( v ); return S_OK; }
static const ICollectionViewSourceVtbl cvs_vtbl =
{
    cvs_QueryInterface, cvs_AddRef, cvs_Release, cvs_GetIids, cvs_GetRuntimeClassName, cvs_GetTrustLevel,
    cvs_get_Source, cvs_put_Source, cvs_get_View, cvs_get_IsSourceGrouped, cvs_put_IsSourceGrouped, cvs_get_ItemsPath, cvs_put_ItemsPath,
};

struct cvs_factory { IActivationFactory IActivationFactory_iface; ICollectionViewSourceStatics ICollectionViewSourceStatics_iface; };
static inline struct cvs_factory *cvs_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct cvs_factory, IActivationFactory_iface ); }
static HRESULT WINAPI cvs_f_QI( IActivationFactory *i, REFIID riid, void **out )
{
    struct cvs_factory *impl = cvs_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_ICollectionViewSourceStatics )) { *out = &impl->ICollectionViewSourceStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI cvs_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI cvs_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI cvs_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI cvs_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI cvs_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI cvs_f_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    struct xaml_cvs *c = calloc( 1, sizeof(*c) );
    if (!c) return E_OUTOFMEMORY;
    xaml_object_init( &c->obj, XAML_CLASS_COLLECTION_VIEW_SOURCE, RuntimeClass_Windows_UI_Xaml_Data_CollectionViewSource, &cvs_hooks, NULL );
    c->ICollectionViewSource_iface.lpVtbl = &cvs_vtbl;
    *out = (IInspectable *)&c->ICollectionViewSource_iface;
    return S_OK;
}
static const IActivationFactoryVtbl cvs_f_vtbl = { cvs_f_QI, cvs_f_AddRef, cvs_f_Release, cvs_f_GetIids, cvs_f_GetRuntimeClassName, cvs_f_GetTrustLevel, cvs_f_ActivateInstance };
DEFINE_IINSPECTABLE( cvs_st, ICollectionViewSourceStatics, struct cvs_factory, IActivationFactory_iface )
static HRESULT WINAPI cvs_st_get_SourceProperty( ICollectionViewSourceStatics *i, IDependencyProperty **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI cvs_st_get_ViewProperty( ICollectionViewSourceStatics *i, IDependencyProperty **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI cvs_st_get_IsSourceGroupedProperty( ICollectionViewSourceStatics *i, IDependencyProperty **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI cvs_st_get_ItemsPathProperty( ICollectionViewSourceStatics *i, IDependencyProperty **v ) { *v = NULL; return S_OK; }
static const ICollectionViewSourceStaticsVtbl cvs_st_vtbl = { cvs_st_QueryInterface, cvs_st_AddRef, cvs_st_Release, cvs_st_GetIids, cvs_st_GetRuntimeClassName, cvs_st_GetTrustLevel, cvs_st_get_SourceProperty, cvs_st_get_ViewProperty, cvs_st_get_IsSourceGroupedProperty, cvs_st_get_ItemsPathProperty };
static struct cvs_factory cvs_f_inst = { { &cvs_f_vtbl }, { &cvs_st_vtbl } };
IActivationFactory *collection_view_source_factory = &cvs_f_inst.IActivationFactory_iface;

/* PropertyChangedEventArgs */
struct xaml_pcea
{
    IInspectable inner;
    IPropertyChangedEventArgs IPropertyChangedEventArgs_iface;
    IInspectable *outer;
    LONG ref;
    HSTRING prop_name;
};
static inline struct xaml_pcea *pcea_from_inner( IInspectable *i ) { return CONTAINING_RECORD( i, struct xaml_pcea, inner ); }
static HRESULT WINAPI pcea_inner_QI( IInspectable *i, REFIID r, void **out )
{
    struct xaml_pcea *impl = pcea_from_inner( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *out = &impl->inner; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IPropertyChangedEventArgs ))
    { *out = &impl->IPropertyChangedEventArgs_iface; IInspectable_AddRef( impl->outer ); return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pcea_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &pcea_from_inner( i )->ref ); }
static ULONG WINAPI pcea_inner_Release( IInspectable *i )
{
    struct xaml_pcea *impl = pcea_from_inner( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->prop_name) WindowsDeleteString( impl->prop_name ); free( impl ); }
    return ref;
}
static HRESULT WINAPI pcea_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI pcea_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Data_PropertyChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Data_PropertyChangedEventArgs ), n ); }
static HRESULT WINAPI pcea_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl pcea_inner_vtbl = { pcea_inner_QI, pcea_inner_AddRef, pcea_inner_Release, pcea_inner_GetIids, pcea_inner_GetRuntimeClassName, pcea_inner_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( pcea, IPropertyChangedEventArgs, struct xaml_pcea, impl )
static HRESULT WINAPI pcea_get_PropertyName( IPropertyChangedEventArgs *i, HSTRING *v )
{ return WindowsDuplicateString( impl_from_IPropertyChangedEventArgs( i )->prop_name, v ); }
static const IPropertyChangedEventArgsVtbl pcea_vtbl = { pcea_QueryInterface, pcea_AddRef, pcea_Release, pcea_GetIids, pcea_GetRuntimeClassName, pcea_GetTrustLevel, pcea_get_PropertyName };

struct pcea_factory { IActivationFactory IActivationFactory_iface; IPropertyChangedEventArgsFactory IPropertyChangedEventArgsFactory_iface; };
static inline struct pcea_factory *pcea_f_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pcea_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pcea_f_QI( IActivationFactory *i, REFIID r, void **out )
{
    struct pcea_factory *impl = pcea_f_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPropertyChangedEventArgsFactory )) { *out = &impl->IPropertyChangedEventArgsFactory_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pcea_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI pcea_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI pcea_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI pcea_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI pcea_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pcea_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl pcea_f_vtbl = { pcea_f_QI, pcea_f_AddRef, pcea_f_Release, pcea_f_GetIids, pcea_f_GetRuntimeClassName, pcea_f_GetTrustLevel, pcea_f_ActivateInstance };
DEFINE_IINSPECTABLE( pcea_cf, IPropertyChangedEventArgsFactory, struct pcea_factory, IActivationFactory_iface )
static HRESULT WINAPI pcea_cf_CreateInstance( IPropertyChangedEventArgsFactory *i, HSTRING name, IInspectable *outer, IInspectable **inner, IPropertyChangedEventArgs **out )
{
    struct xaml_pcea *p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->inner.lpVtbl = &pcea_inner_vtbl;
    p->IPropertyChangedEventArgs_iface.lpVtbl = &pcea_vtbl;
    p->outer = outer ? outer : &p->inner;
    p->ref = 1;
    if (name) WindowsDuplicateString( name, &p->prop_name );
    if (inner) { *inner = &p->inner; *out = &p->IPropertyChangedEventArgs_iface; IInspectable_AddRef( p->outer ); }
    else *out = &p->IPropertyChangedEventArgs_iface;
    return S_OK;
}
static const IPropertyChangedEventArgsFactoryVtbl pcea_cf_vtbl = { pcea_cf_QueryInterface, pcea_cf_AddRef, pcea_cf_Release, pcea_cf_GetIids, pcea_cf_GetRuntimeClassName, pcea_cf_GetTrustLevel, pcea_cf_CreateInstance };
static struct pcea_factory pcea_f_inst = { { &pcea_f_vtbl }, { &pcea_cf_vtbl } };
IActivationFactory *property_changed_event_args_factory = &pcea_f_inst.IActivationFactory_iface;

/* ============================================================================
 * Windows.UI.Colors Statics (all 141 named colors!)
 * ============================================================================ */
struct colors_statics_impl
{
    IActivationFactory IActivationFactory_iface;
    IColorsStatics IColorsStatics_iface;
};
static inline struct colors_statics_impl *colors_from_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct colors_statics_impl, IActivationFactory_iface ); }
static HRESULT WINAPI colors_f_QI( IActivationFactory *i, REFIID r, void **out )
{
    struct colors_statics_impl *impl = colors_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IColorsStatics )) { *out = &impl->IColorsStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI colors_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI colors_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI colors_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI colors_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI colors_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI colors_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl colors_f_vtbl = { colors_f_QI, colors_f_AddRef, colors_f_Release, colors_f_GetIids, colors_f_GetRuntimeClassName, colors_f_GetTrustLevel, colors_f_ActivateInstance };

DEFINE_IINSPECTABLE( colors_st, IColorsStatics, struct colors_statics_impl, IActivationFactory_iface )

#define DEFINE_COLOR_GETTER( name, argb ) \
    static HRESULT WINAPI colors_get_##name( IColorsStatics *iface, Color *val ) \
    { if (!val) return E_POINTER; *val = color_from_argb( argb ); return S_OK; }

DEFINE_COLOR_GETTER( AliceBlue, 0xFFF0F8FF )
DEFINE_COLOR_GETTER( AntiqueWhite, 0xFFFAEBD7 )
DEFINE_COLOR_GETTER( Aqua, 0xFF00FFFF )
DEFINE_COLOR_GETTER( Aquamarine, 0xFF7FFFD4 )
DEFINE_COLOR_GETTER( Azure, 0xFFF0FFFF )
DEFINE_COLOR_GETTER( Beige, 0xFFF5F5DC )
DEFINE_COLOR_GETTER( Bisque, 0xFFFFE4C4 )
DEFINE_COLOR_GETTER( Black, 0xFF000000 )
DEFINE_COLOR_GETTER( BlanchedAlmond, 0xFFFFEBCD )
DEFINE_COLOR_GETTER( Blue, 0xFF0000FF )
DEFINE_COLOR_GETTER( BlueViolet, 0xFF8A2BE2 )
DEFINE_COLOR_GETTER( Brown, 0xFFA52A2A )
DEFINE_COLOR_GETTER( BurlyWood, 0xFFDEB887 )
DEFINE_COLOR_GETTER( CadetBlue, 0xFF5F9EA0 )
DEFINE_COLOR_GETTER( Chartreuse, 0xFF7FFF00 )
DEFINE_COLOR_GETTER( Chocolate, 0xFFD2691E )
DEFINE_COLOR_GETTER( Coral, 0xFFFF7F50 )
DEFINE_COLOR_GETTER( CornflowerBlue, 0xFF6495ED )
DEFINE_COLOR_GETTER( Cornsilk, 0xFFFFF8DC )
DEFINE_COLOR_GETTER( Crimson, 0xFFDC143C )
DEFINE_COLOR_GETTER( Cyan, 0xFF00FFFF )
DEFINE_COLOR_GETTER( DarkBlue, 0xFF00008B )
DEFINE_COLOR_GETTER( DarkCyan, 0xFF008B8B )
DEFINE_COLOR_GETTER( DarkGoldenrod, 0xFFB8860B )
DEFINE_COLOR_GETTER( DarkGray, 0xFFA9A9A9 )
DEFINE_COLOR_GETTER( DarkGreen, 0xFF006400 )
DEFINE_COLOR_GETTER( DarkKhaki, 0xFFBDB76B )
DEFINE_COLOR_GETTER( DarkMagenta, 0xFF8B008B )
DEFINE_COLOR_GETTER( DarkOliveGreen, 0xFF556B2F )
DEFINE_COLOR_GETTER( DarkOrange, 0xFFFF8C00 )
DEFINE_COLOR_GETTER( DarkOrchid, 0xFF9932CC )
DEFINE_COLOR_GETTER( DarkRed, 0xFF8B0000 )
DEFINE_COLOR_GETTER( DarkSalmon, 0xFFE9967A )
DEFINE_COLOR_GETTER( DarkSeaGreen, 0xFF8FBC8F )
DEFINE_COLOR_GETTER( DarkSlateBlue, 0xFF483D8B )
DEFINE_COLOR_GETTER( DarkSlateGray, 0xFF2F4F4F )
DEFINE_COLOR_GETTER( DarkTurquoise, 0xFF00CED1 )
DEFINE_COLOR_GETTER( DarkViolet, 0xFF9400D3 )
DEFINE_COLOR_GETTER( DeepPink, 0xFFFF1493 )
DEFINE_COLOR_GETTER( DeepSkyBlue, 0xFF00BFFF )
DEFINE_COLOR_GETTER( DimGray, 0xFF696969 )
DEFINE_COLOR_GETTER( DodgerBlue, 0xFF1E90FF )
DEFINE_COLOR_GETTER( Firebrick, 0xFFB22222 )
DEFINE_COLOR_GETTER( FloralWhite, 0xFFFFFAF0 )
DEFINE_COLOR_GETTER( ForestGreen, 0xFF228B22 )
DEFINE_COLOR_GETTER( Fuchsia, 0xFFFF00FF )
DEFINE_COLOR_GETTER( Gainsboro, 0xFFDCDCDC )
DEFINE_COLOR_GETTER( GhostWhite, 0xFFF8F8FF )
DEFINE_COLOR_GETTER( Gold, 0xFFFFD700 )
DEFINE_COLOR_GETTER( Goldenrod, 0xFFDAA520 )
DEFINE_COLOR_GETTER( Gray, 0xFF808080 )
DEFINE_COLOR_GETTER( Green, 0xFF008000 )
DEFINE_COLOR_GETTER( GreenYellow, 0xFFADFF2F )
DEFINE_COLOR_GETTER( Honeydew, 0xFFF0FFF0 )
DEFINE_COLOR_GETTER( HotPink, 0xFFFF69B4 )
DEFINE_COLOR_GETTER( IndianRed, 0xFFCD5C5C )
DEFINE_COLOR_GETTER( Indigo, 0xFF4B0082 )
DEFINE_COLOR_GETTER( Ivory, 0xFFFFFFF0 )
DEFINE_COLOR_GETTER( Khaki, 0xFFF0E68C )
DEFINE_COLOR_GETTER( Lavender, 0xFFE6E6FA )
DEFINE_COLOR_GETTER( LavenderBlush, 0xFFFFF0F5 )
DEFINE_COLOR_GETTER( LawnGreen, 0xFF7CFC00 )
DEFINE_COLOR_GETTER( LemonChiffon, 0xFFFFFACD )
DEFINE_COLOR_GETTER( LightBlue, 0xFFADD8E6 )
DEFINE_COLOR_GETTER( LightCoral, 0xFFF08080 )
DEFINE_COLOR_GETTER( LightCyan, 0xFFE0FFFF )
DEFINE_COLOR_GETTER( LightGoldenrodYellow, 0xFFFAFAD2 )
DEFINE_COLOR_GETTER( LightGreen, 0xFF90EE90 )
DEFINE_COLOR_GETTER( LightGray, 0xFFD3D3D3 )
DEFINE_COLOR_GETTER( LightPink, 0xFFFFB6C1 )
DEFINE_COLOR_GETTER( LightSalmon, 0xFFFFA07A )
DEFINE_COLOR_GETTER( LightSeaGreen, 0xFF20B2AA )
DEFINE_COLOR_GETTER( LightSkyBlue, 0xFF87CEFA )
DEFINE_COLOR_GETTER( LightSlateGray, 0xFF778899 )
DEFINE_COLOR_GETTER( LightSteelBlue, 0xFFB0C4DE )
DEFINE_COLOR_GETTER( LightYellow, 0xFFFFFFE0 )
DEFINE_COLOR_GETTER( Lime, 0xFF00FF00 )
DEFINE_COLOR_GETTER( LimeGreen, 0xFF32CD32 )
DEFINE_COLOR_GETTER( Linen, 0xFFFAF0E6 )
DEFINE_COLOR_GETTER( Magenta, 0xFFFF00FF )
DEFINE_COLOR_GETTER( Maroon, 0xFF800000 )
DEFINE_COLOR_GETTER( MediumAquamarine, 0xFF66CDAA )
DEFINE_COLOR_GETTER( MediumBlue, 0xFF0000CD )
DEFINE_COLOR_GETTER( MediumOrchid, 0xFFBA55D3 )
DEFINE_COLOR_GETTER( MediumPurple, 0xFF9370DB )
DEFINE_COLOR_GETTER( MediumSeaGreen, 0xFF3CB371 )
DEFINE_COLOR_GETTER( MediumSlateBlue, 0xFF7B68EE )
DEFINE_COLOR_GETTER( MediumSpringGreen, 0xFF00FA9A )
DEFINE_COLOR_GETTER( MediumTurquoise, 0xFF48D1CC )
DEFINE_COLOR_GETTER( MediumVioletRed, 0xFFC71585 )
DEFINE_COLOR_GETTER( MidnightBlue, 0xFF191970 )
DEFINE_COLOR_GETTER( MintCream, 0xFFF5FFFA )
DEFINE_COLOR_GETTER( MistyRose, 0xFFFFE4E1 )
DEFINE_COLOR_GETTER( Moccasin, 0xFFFFE4B5 )
DEFINE_COLOR_GETTER( NavajoWhite, 0xFFFFDEAD )
DEFINE_COLOR_GETTER( Navy, 0xFF000080 )
DEFINE_COLOR_GETTER( OldLace, 0xFFFDF5E6 )
DEFINE_COLOR_GETTER( Olive, 0xFF808000 )
DEFINE_COLOR_GETTER( OliveDrab, 0xFF6B8E23 )
DEFINE_COLOR_GETTER( Orange, 0xFFFFA500 )
DEFINE_COLOR_GETTER( OrangeRed, 0xFFFF4500 )
DEFINE_COLOR_GETTER( Orchid, 0xFFDA70D6 )
DEFINE_COLOR_GETTER( PaleGoldenrod, 0xFFEEE8AA )
DEFINE_COLOR_GETTER( PaleGreen, 0xFF98FB98 )
DEFINE_COLOR_GETTER( PaleTurquoise, 0xFFAFEEEE )
DEFINE_COLOR_GETTER( PaleVioletRed, 0xFFDB7093 )
DEFINE_COLOR_GETTER( PapayaWhip, 0xFFFFEFD5 )
DEFINE_COLOR_GETTER( PeachPuff, 0xFFFFDAB9 )
DEFINE_COLOR_GETTER( Peru, 0xFFCD853F )
DEFINE_COLOR_GETTER( Pink, 0xFFFFC0CB )
DEFINE_COLOR_GETTER( Plum, 0xFFDDA0DD )
DEFINE_COLOR_GETTER( PowderBlue, 0xFFB0E0E6 )
DEFINE_COLOR_GETTER( Purple, 0xFF800080 )
DEFINE_COLOR_GETTER( Red, 0xFFFF0000 )
DEFINE_COLOR_GETTER( RosyBrown, 0xFFBC8F8F )
DEFINE_COLOR_GETTER( RoyalBlue, 0xFF4169E1 )
DEFINE_COLOR_GETTER( SaddleBrown, 0xFF8B4513 )
DEFINE_COLOR_GETTER( Salmon, 0xFFFA8072 )
DEFINE_COLOR_GETTER( SandyBrown, 0xFFF4A460 )
DEFINE_COLOR_GETTER( SeaGreen, 0xFF2E8B57 )
DEFINE_COLOR_GETTER( SeaShell, 0xFFFFF5EE )
DEFINE_COLOR_GETTER( Sienna, 0xFFA0522D )
DEFINE_COLOR_GETTER( Silver, 0xFFC0C0C0 )
DEFINE_COLOR_GETTER( SkyBlue, 0xFF87CEEB )
DEFINE_COLOR_GETTER( SlateBlue, 0xFF6A5ACD )
DEFINE_COLOR_GETTER( SlateGray, 0xFF708090 )
DEFINE_COLOR_GETTER( Snow, 0xFFFFFAFA )
DEFINE_COLOR_GETTER( SpringGreen, 0xFF00FF7F )
DEFINE_COLOR_GETTER( SteelBlue, 0xFF4682B4 )
DEFINE_COLOR_GETTER( Tan, 0xFFD2B48C )
DEFINE_COLOR_GETTER( Teal, 0xFF008080 )
DEFINE_COLOR_GETTER( Thistle, 0xFFD8BFD8 )
DEFINE_COLOR_GETTER( Tomato, 0xFFFF6347 )
DEFINE_COLOR_GETTER( Transparent, 0x00FFFFFF )
DEFINE_COLOR_GETTER( Turquoise, 0xFF40E0D0 )
DEFINE_COLOR_GETTER( Violet, 0xFFEE82EE )
DEFINE_COLOR_GETTER( Wheat, 0xFFF5DEB3 )
DEFINE_COLOR_GETTER( White, 0xFFFFFFFF )
DEFINE_COLOR_GETTER( WhiteSmoke, 0xFFF5F5F5 )
DEFINE_COLOR_GETTER( Yellow, 0xFFFFFF00 )
DEFINE_COLOR_GETTER( YellowGreen, 0xFF9ACD32 )

static const IColorsStaticsVtbl colors_st_vtbl =
{
    colors_st_QueryInterface, colors_st_AddRef, colors_st_Release,
    colors_st_GetIids, colors_st_GetRuntimeClassName, colors_st_GetTrustLevel,
    colors_get_AliceBlue, colors_get_AntiqueWhite, colors_get_Aqua, colors_get_Aquamarine,
    colors_get_Azure, colors_get_Beige, colors_get_Bisque, colors_get_Black,
    colors_get_BlanchedAlmond, colors_get_Blue, colors_get_BlueViolet, colors_get_Brown,
    colors_get_BurlyWood, colors_get_CadetBlue, colors_get_Chartreuse, colors_get_Chocolate,
    colors_get_Coral, colors_get_CornflowerBlue, colors_get_Cornsilk, colors_get_Crimson,
    colors_get_Cyan, colors_get_DarkBlue, colors_get_DarkCyan, colors_get_DarkGoldenrod,
    colors_get_DarkGray, colors_get_DarkGreen, colors_get_DarkKhaki, colors_get_DarkMagenta,
    colors_get_DarkOliveGreen, colors_get_DarkOrange, colors_get_DarkOrchid, colors_get_DarkRed,
    colors_get_DarkSalmon, colors_get_DarkSeaGreen, colors_get_DarkSlateBlue, colors_get_DarkSlateGray,
    colors_get_DarkTurquoise, colors_get_DarkViolet, colors_get_DeepPink, colors_get_DeepSkyBlue,
    colors_get_DimGray, colors_get_DodgerBlue, colors_get_Firebrick, colors_get_FloralWhite,
    colors_get_ForestGreen, colors_get_Fuchsia, colors_get_Gainsboro, colors_get_GhostWhite,
    colors_get_Gold, colors_get_Goldenrod, colors_get_Gray, colors_get_Green,
    colors_get_GreenYellow, colors_get_Honeydew, colors_get_HotPink, colors_get_IndianRed,
    colors_get_Indigo, colors_get_Ivory, colors_get_Khaki, colors_get_Lavender,
    colors_get_LavenderBlush, colors_get_LawnGreen, colors_get_LemonChiffon, colors_get_LightBlue,
    colors_get_LightCoral, colors_get_LightCyan, colors_get_LightGoldenrodYellow, colors_get_LightGreen,
    colors_get_LightGray, colors_get_LightPink, colors_get_LightSalmon, colors_get_LightSeaGreen,
    colors_get_LightSkyBlue, colors_get_LightSlateGray, colors_get_LightSteelBlue, colors_get_LightYellow,
    colors_get_Lime, colors_get_LimeGreen, colors_get_Linen, colors_get_Magenta,
    colors_get_Maroon, colors_get_MediumAquamarine, colors_get_MediumBlue, colors_get_MediumOrchid,
    colors_get_MediumPurple, colors_get_MediumSeaGreen, colors_get_MediumSlateBlue, colors_get_MediumSpringGreen,
    colors_get_MediumTurquoise, colors_get_MediumVioletRed, colors_get_MidnightBlue, colors_get_MintCream,
    colors_get_MistyRose, colors_get_Moccasin, colors_get_NavajoWhite, colors_get_Navy,
    colors_get_OldLace, colors_get_Olive, colors_get_OliveDrab, colors_get_Orange,
    colors_get_OrangeRed, colors_get_Orchid, colors_get_PaleGoldenrod, colors_get_PaleGreen,
    colors_get_PaleTurquoise, colors_get_PaleVioletRed, colors_get_PapayaWhip, colors_get_PeachPuff,
    colors_get_Peru, colors_get_Pink, colors_get_Plum, colors_get_PowderBlue,
    colors_get_Purple, colors_get_Red, colors_get_RosyBrown, colors_get_RoyalBlue,
    colors_get_SaddleBrown, colors_get_Salmon, colors_get_SandyBrown, colors_get_SeaGreen,
    colors_get_SeaShell, colors_get_Sienna, colors_get_Silver, colors_get_SkyBlue,
    colors_get_SlateBlue, colors_get_SlateGray, colors_get_Snow, colors_get_SpringGreen,
    colors_get_SteelBlue, colors_get_Tan, colors_get_Teal, colors_get_Thistle,
    colors_get_Tomato, colors_get_Transparent, colors_get_Turquoise, colors_get_Violet,
    colors_get_Wheat, colors_get_White, colors_get_WhiteSmoke, colors_get_Yellow,
    colors_get_YellowGreen,
};
static struct colors_statics_impl colors_f_inst = { { &colors_f_vtbl }, { &colors_st_vtbl } };
IActivationFactory *colors_factory = &colors_f_inst.IActivationFactory_iface;

/* ============================================================================
 * Windows.UI.Text.FontWeights Statics
 * ============================================================================ */
struct font_weights_impl { IActivationFactory IActivationFactory_iface; IFontWeightsStatics IFontWeightsStatics_iface; };
static inline struct font_weights_impl *fw_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct font_weights_impl, IActivationFactory_iface ); }
static HRESULT WINAPI fw_f_QI( IActivationFactory *i, REFIID r, void **out )
{
    struct font_weights_impl *impl = fw_from_af( i );
    if (!out) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *out = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontWeightsStatics )) { *out = &impl->IFontWeightsStatics_iface; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fw_f_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI fw_f_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI fw_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fw_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI fw_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fw_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }
static const IActivationFactoryVtbl fw_f_vtbl = { fw_f_QI, fw_f_AddRef, fw_f_Release, fw_f_GetIids, fw_f_GetRuntimeClassName, fw_f_GetTrustLevel, fw_f_ActivateInstance };

DEFINE_IINSPECTABLE( fw_st, IFontWeightsStatics, struct font_weights_impl, IActivationFactory_iface )
#define DEFINE_FW_GETTER( n, w ) static HRESULT WINAPI fw_get_##n( IFontWeightsStatics *i, FontWeight *v ) { if (!v) return E_POINTER; v->Weight = w; return S_OK; }
DEFINE_FW_GETTER( Black, 900 )
DEFINE_FW_GETTER( Bold, 700 )
DEFINE_FW_GETTER( ExtraBlack, 950 )
DEFINE_FW_GETTER( ExtraBold, 800 )
DEFINE_FW_GETTER( ExtraLight, 200 )
DEFINE_FW_GETTER( Light, 300 )
DEFINE_FW_GETTER( Medium, 500 )
DEFINE_FW_GETTER( Normal, 400 )
DEFINE_FW_GETTER( SemiBold, 600 )
DEFINE_FW_GETTER( SemiLight, 350 )
DEFINE_FW_GETTER( Thin, 100 )
static const IFontWeightsStaticsVtbl fw_st_vtbl =
{
    fw_st_QueryInterface, fw_st_AddRef, fw_st_Release, fw_st_GetIids, fw_st_GetRuntimeClassName, fw_st_GetTrustLevel,
    fw_get_Black, fw_get_Bold, fw_get_ExtraBlack, fw_get_ExtraBold, fw_get_ExtraLight,
    fw_get_Light, fw_get_Medium, fw_get_Normal, fw_get_SemiBold, fw_get_SemiLight, fw_get_Thin,
};
static struct font_weights_impl fw_f_inst = { { &fw_f_vtbl }, { &fw_st_vtbl } };
IActivationFactory *font_weights_factory = &fw_f_inst.IActivationFactory_iface;

/* ============================================================================
 * Value Type Helpers: CornerRadiusHelper, ThicknessHelper, GridLengthHelper,
 * DurationHelper, RectHelper, PointHelper, SizeHelper
 * ============================================================================ */
#define DEFINE_STATICS_ONLY_FACTORY( pfx, statics_iface, iid_statics )                             \
    struct pfx##_factory { IActivationFactory IActivationFactory_iface; statics_iface statics_member; }; \
    static inline struct pfx##_factory *pfx##_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pfx##_factory, IActivationFactory_iface ); } \
    static HRESULT WINAPI pfx##_f_QI( IActivationFactory *i, REFIID r, void **out ) {              \
        struct pfx##_factory *impl = pfx##_from_af( i );                                           \
        if (!out) return E_POINTER;                                                                \
        if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) \
        { *out = &impl->IActivationFactory_iface; return S_OK; }                                   \
        if (IsEqualGUID( r, &iid_statics )) { *out = &impl->statics_member; return S_OK; }         \
        *out = NULL; return E_NOINTERFACE;                                                         \
    }                                                                                              \
    static ULONG WINAPI pfx##_f_AddRef( IActivationFactory *i ) { return 2; }                      \
    static ULONG WINAPI pfx##_f_Release( IActivationFactory *i ) { return 1; }                     \
    static HRESULT WINAPI pfx##_f_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; } \
    static HRESULT WINAPI pfx##_f_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; } \
    static HRESULT WINAPI pfx##_f_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; } \
    static HRESULT WINAPI pfx##_f_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; } \
    static const IActivationFactoryVtbl pfx##_f_vtbl = { pfx##_f_QI, pfx##_f_AddRef, pfx##_f_Release, pfx##_f_GetIids, pfx##_f_GetRuntimeClassName, pfx##_f_GetTrustLevel, pfx##_f_ActivateInstance }; \
    DEFINE_IINSPECTABLE_( pfx##_st, statics_iface, struct pfx##_factory, pfx##_st_impl, statics_member, &impl->IActivationFactory_iface )

/* CornerRadiusHelper */
DEFINE_STATICS_ONLY_FACTORY( crh, ICornerRadiusHelperStatics, IID_ICornerRadiusHelperStatics )
static HRESULT WINAPI crh_FromRadii( ICornerRadiusHelperStatics *i, DOUBLE tl, DOUBLE tr, DOUBLE br, DOUBLE bl, CornerRadius *r )
{ if (!r) return E_POINTER; r->TopLeft = tl; r->TopRight = tr; r->BottomRight = br; r->BottomLeft = bl; return S_OK; }
static HRESULT WINAPI crh_FromUniformRadius( ICornerRadiusHelperStatics *i, DOUBLE u, CornerRadius *r )
{ if (!r) return E_POINTER; r->TopLeft = r->TopRight = r->BottomRight = r->BottomLeft = u; return S_OK; }
static const ICornerRadiusHelperStaticsVtbl crh_st_vtbl =
{ crh_st_QueryInterface, crh_st_AddRef, crh_st_Release, crh_st_GetIids, crh_st_GetRuntimeClassName, crh_st_GetTrustLevel, crh_FromRadii, crh_FromUniformRadius };
static struct crh_factory crh_f_inst = { { &crh_f_vtbl }, { &crh_st_vtbl } };
IActivationFactory *corner_radius_helper_factory = &crh_f_inst.IActivationFactory_iface;

/* ThicknessHelper */
DEFINE_STATICS_ONLY_FACTORY( thh, IThicknessHelperStatics, IID_IThicknessHelperStatics )
static HRESULT WINAPI thh_FromLengths( IThicknessHelperStatics *i, DOUBLE l, DOUBLE t, DOUBLE ri, DOUBLE b, Thickness *r )
{ if (!r) return E_POINTER; r->Left = l; r->Top = t; r->Right = ri; r->Bottom = b; return S_OK; }
static HRESULT WINAPI thh_FromUniformLength( IThicknessHelperStatics *i, DOUBLE u, Thickness *r )
{ if (!r) return E_POINTER; r->Left = r->Top = r->Right = r->Bottom = u; return S_OK; }
static const IThicknessHelperStaticsVtbl thh_st_vtbl =
{ thh_st_QueryInterface, thh_st_AddRef, thh_st_Release, thh_st_GetIids, thh_st_GetRuntimeClassName, thh_st_GetTrustLevel, thh_FromLengths, thh_FromUniformLength };
static struct thh_factory thh_f_inst = { { &thh_f_vtbl }, { &thh_st_vtbl } };
IActivationFactory *thickness_helper_factory = &thh_f_inst.IActivationFactory_iface;

/* GridLengthHelper */
DEFINE_STATICS_ONLY_FACTORY( glh, IGridLengthHelperStatics, IID_IGridLengthHelperStatics )
static HRESULT WINAPI glh_get_Auto( IGridLengthHelperStatics *i, GridLength *r ) { r->Value = 1.0; r->GridUnitType = GridUnitType_Auto; return S_OK; }
static HRESULT WINAPI glh_FromPixels( IGridLengthHelperStatics *i, DOUBLE p, GridLength *r ) { r->Value = p; r->GridUnitType = GridUnitType_Pixel; return S_OK; }
static HRESULT WINAPI glh_FromValueAndType( IGridLengthHelperStatics *i, DOUBLE v, GridUnitType t, GridLength *r ) { r->Value = v; r->GridUnitType = t; return S_OK; }
static HRESULT WINAPI glh_GetIsAbsolute( IGridLengthHelperStatics *i, GridLength t, boolean *r ) { *r = (t.GridUnitType == GridUnitType_Pixel); return S_OK; }
static HRESULT WINAPI glh_GetIsAuto( IGridLengthHelperStatics *i, GridLength t, boolean *r ) { *r = (t.GridUnitType == GridUnitType_Auto); return S_OK; }
static HRESULT WINAPI glh_GetIsStar( IGridLengthHelperStatics *i, GridLength t, boolean *r ) { *r = (t.GridUnitType == GridUnitType_Star); return S_OK; }
static HRESULT WINAPI glh_Equals( IGridLengthHelperStatics *i, GridLength a, GridLength b, boolean *r ) { *r = (a.GridUnitType == b.GridUnitType && a.Value == b.Value); return S_OK; }
static const IGridLengthHelperStaticsVtbl glh_st_vtbl =
{ glh_st_QueryInterface, glh_st_AddRef, glh_st_Release, glh_st_GetIids, glh_st_GetRuntimeClassName, glh_st_GetTrustLevel, glh_get_Auto, glh_FromPixels, glh_FromValueAndType, glh_GetIsAbsolute, glh_GetIsAuto, glh_GetIsStar, glh_Equals };
static struct glh_factory glh_f_inst = { { &glh_f_vtbl }, { &glh_st_vtbl } };
IActivationFactory *grid_length_helper_factory = &glh_f_inst.IActivationFactory_iface;

/* DurationHelper */
DEFINE_STATICS_ONLY_FACTORY( durh, IDurationHelperStatics, IID_IDurationHelperStatics )
static HRESULT WINAPI durh_get_Automatic( IDurationHelperStatics *i, Duration *r ) { r->TimeSpan = xaml_timespan_from_ticks( 0 ); r->Type = DurationType_Automatic; return S_OK; }
static HRESULT WINAPI durh_get_Forever( IDurationHelperStatics *i, Duration *r ) { r->TimeSpan = xaml_timespan_from_ticks( 0 ); r->Type = DurationType_Forever; return S_OK; }
static HRESULT WINAPI durh_Compare( IDurationHelperStatics *i, Duration a, Duration b, INT32 *r )
{
    INT64 ta = xaml_timespan_ticks( a.TimeSpan ), tb = xaml_timespan_ticks( b.TimeSpan );
    if (a.Type != b.Type) { *r = (a.Type < b.Type) ? -1 : 1; return S_OK; }
    *r = (ta < tb) ? -1 : (ta > tb ? 1 : 0);
    return S_OK;
}
static HRESULT WINAPI durh_FromTimeSpan( IDurationHelperStatics *i, TimeSpan ts, Duration *r ) { r->TimeSpan = ts; r->Type = DurationType_TimeSpan; return S_OK; }
static HRESULT WINAPI durh_GetHasTimeSpan( IDurationHelperStatics *i, Duration t, boolean *r ) { *r = (t.Type == DurationType_TimeSpan); return S_OK; }
static HRESULT WINAPI durh_Add( IDurationHelperStatics *i, Duration a, Duration b, Duration *r )
{ r->Type = DurationType_TimeSpan; r->TimeSpan = xaml_timespan_from_ticks( xaml_timespan_ticks( a.TimeSpan ) + xaml_timespan_ticks( b.TimeSpan ) ); return S_OK; }
static HRESULT WINAPI durh_Equals( IDurationHelperStatics *i, Duration a, Duration b, boolean *r )
{ *r = (a.Type == b.Type && xaml_timespan_ticks( a.TimeSpan ) == xaml_timespan_ticks( b.TimeSpan )); return S_OK; }
static HRESULT WINAPI durh_Subtract( IDurationHelperStatics *i, Duration a, Duration b, Duration *r )
{ r->Type = DurationType_TimeSpan; r->TimeSpan = xaml_timespan_from_ticks( xaml_timespan_ticks( a.TimeSpan ) - xaml_timespan_ticks( b.TimeSpan ) ); return S_OK; }
static const IDurationHelperStaticsVtbl durh_st_vtbl =
{ durh_st_QueryInterface, durh_st_AddRef, durh_st_Release, durh_st_GetIids, durh_st_GetRuntimeClassName, durh_st_GetTrustLevel, durh_get_Automatic, durh_get_Forever, durh_Compare, durh_FromTimeSpan, durh_GetHasTimeSpan, durh_Add, durh_Equals, durh_Subtract };
static struct durh_factory durh_f_inst = { { &durh_f_vtbl }, { &durh_st_vtbl } };
IActivationFactory *duration_helper_factory = &durh_f_inst.IActivationFactory_iface;

/* RectHelper */
DEFINE_STATICS_ONLY_FACTORY( rch, IRectHelperStatics, IID_IRectHelperStatics )
static HRESULT WINAPI rch_get_Empty( IRectHelperStatics *i, Rect *r ) { r->X = INFINITY; r->Y = INFINITY; r->Width = -INFINITY; r->Height = -INFINITY; return S_OK; }
static HRESULT WINAPI rch_FromCoordinatesAndDimensions( IRectHelperStatics *i, FLOAT x, FLOAT y, FLOAT w, FLOAT h, Rect *r ) { r->X = x; r->Y = y; r->Width = w; r->Height = h; return S_OK; }
static HRESULT WINAPI rch_FromPoints( IRectHelperStatics *i, Point p1, Point p2, Rect *r )
{ r->X = p1.X < p2.X ? p1.X : p2.X; r->Y = p1.Y < p2.Y ? p1.Y : p2.Y; r->Width = fabsf( p2.X - p1.X ); r->Height = fabsf( p2.Y - p1.Y ); return S_OK; }
static HRESULT WINAPI rch_FromLocationAndSize( IRectHelperStatics *i, Point l, Size s, Rect *r ) { r->X = l.X; r->Y = l.Y; r->Width = s.Width; r->Height = s.Height; return S_OK; }
static HRESULT WINAPI rch_GetIsEmpty( IRectHelperStatics *i, Rect t, boolean *r ) { *r = (t.Width < 0 || t.Height < 0); return S_OK; }
static HRESULT WINAPI rch_GetBottom( IRectHelperStatics *i, Rect t, FLOAT *r ) { *r = t.Y + t.Height; return S_OK; }
static HRESULT WINAPI rch_GetLeft( IRectHelperStatics *i, Rect t, FLOAT *r ) { *r = t.X; return S_OK; }
static HRESULT WINAPI rch_GetRight( IRectHelperStatics *i, Rect t, FLOAT *r ) { *r = t.X + t.Width; return S_OK; }
static HRESULT WINAPI rch_GetTop( IRectHelperStatics *i, Rect t, FLOAT *r ) { *r = t.Y; return S_OK; }
static HRESULT WINAPI rch_Contains( IRectHelperStatics *i, Rect t, Point p, boolean *r )
{ *r = (t.Width >= 0 && t.Height >= 0 && p.X >= t.X && p.X <= t.X + t.Width && p.Y >= t.Y && p.Y <= t.Y + t.Height); return S_OK; }
static HRESULT WINAPI rch_Equals( IRectHelperStatics *i, Rect a, Rect b, boolean *r )
{ *r = (a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height); return S_OK; }
static HRESULT WINAPI rch_Intersect( IRectHelperStatics *i, Rect a, Rect b, Rect *r )
{
    FLOAT l = a.X > b.X ? a.X : b.X;
    FLOAT t = a.Y > b.Y ? a.Y : b.Y;
    FLOAT ri = (a.X + a.Width) < (b.X + b.Width) ? (a.X + a.Width) : (b.X + b.Width);
    FLOAT bo = (a.Y + a.Height) < (b.Y + b.Height) ? (a.Y + a.Height) : (b.Y + b.Height);
    if (ri < l || bo < t) return rch_get_Empty( i, r );
    r->X = l; r->Y = t; r->Width = ri - l; r->Height = bo - t;
    return S_OK;
}
static HRESULT WINAPI rch_UnionWithPoint( IRectHelperStatics *i, Rect a, Point p, Rect *r )
{
    FLOAT l = a.X < p.X ? a.X : p.X;
    FLOAT t = a.Y < p.Y ? a.Y : p.Y;
    FLOAT ri = (a.X + a.Width) > p.X ? (a.X + a.Width) : p.X;
    FLOAT bo = (a.Y + a.Height) > p.Y ? (a.Y + a.Height) : p.Y;
    r->X = l; r->Y = t; r->Width = ri - l; r->Height = bo - t;
    return S_OK;
}
static HRESULT WINAPI rch_UnionWithRect( IRectHelperStatics *i, Rect a, Rect b, Rect *r )
{
    FLOAT l = a.X < b.X ? a.X : b.X;
    FLOAT t = a.Y < b.Y ? a.Y : b.Y;
    FLOAT ri = (a.X + a.Width) > (b.X + b.Width) ? (a.X + a.Width) : (b.X + b.Width);
    FLOAT bo = (a.Y + a.Height) > (b.Y + b.Height) ? (a.Y + a.Height) : (b.Y + b.Height);
    r->X = l; r->Y = t; r->Width = ri - l; r->Height = bo - t;
    return S_OK;
}
static const IRectHelperStaticsVtbl rch_st_vtbl =
{ rch_st_QueryInterface, rch_st_AddRef, rch_st_Release, rch_st_GetIids, rch_st_GetRuntimeClassName, rch_st_GetTrustLevel, rch_get_Empty, rch_FromCoordinatesAndDimensions, rch_FromPoints, rch_FromLocationAndSize, rch_GetIsEmpty, rch_GetBottom, rch_GetLeft, rch_GetRight, rch_GetTop, rch_Contains, rch_Equals, rch_Intersect, rch_UnionWithPoint, rch_UnionWithRect };
static struct rch_factory rch_f_inst = { { &rch_f_vtbl }, { &rch_st_vtbl } };
IActivationFactory *rect_helper_factory = &rch_f_inst.IActivationFactory_iface;

/* PointHelper */
DEFINE_STATICS_ONLY_FACTORY( pth, IPointHelperStatics, IID_IPointHelperStatics )
static HRESULT WINAPI pth_FromCoordinates( IPointHelperStatics *i, FLOAT x, FLOAT y, Point *r ) { r->X = x; r->Y = y; return S_OK; }
static const IPointHelperStaticsVtbl pth_st_vtbl =
{ pth_st_QueryInterface, pth_st_AddRef, pth_st_Release, pth_st_GetIids, pth_st_GetRuntimeClassName, pth_st_GetTrustLevel, pth_FromCoordinates };
static struct pth_factory pth_f_inst = { { &pth_f_vtbl }, { &pth_st_vtbl } };
IActivationFactory *point_helper_factory = &pth_f_inst.IActivationFactory_iface;

/* SizeHelper */
DEFINE_STATICS_ONLY_FACTORY( szh, ISizeHelperStatics, IID_ISizeHelperStatics )
static HRESULT WINAPI szh_get_Empty( ISizeHelperStatics *i, Size *r ) { r->Width = -INFINITY; r->Height = -INFINITY; return S_OK; }
static HRESULT WINAPI szh_FromDimensions( ISizeHelperStatics *i, FLOAT w, FLOAT h, Size *r ) { r->Width = w; r->Height = h; return S_OK; }
static HRESULT WINAPI szh_GetIsEmpty( ISizeHelperStatics *i, Size t, boolean *r ) { *r = (t.Width < 0 || t.Height < 0); return S_OK; }
static HRESULT WINAPI szh_Equals( ISizeHelperStatics *i, Size a, Size b, boolean *r ) { *r = (a.Width == b.Width && a.Height == b.Height); return S_OK; }
static const ISizeHelperStaticsVtbl szh_st_vtbl =
{ szh_st_QueryInterface, szh_st_AddRef, szh_st_Release, szh_st_GetIids, szh_st_GetRuntimeClassName, szh_st_GetTrustLevel, szh_get_Empty, szh_FromDimensions, szh_GetIsEmpty, szh_Equals };
static struct szh_factory szh_f_inst = { { &szh_f_vtbl }, { &szh_st_vtbl } };
IActivationFactory *size_helper_factory = &szh_f_inst.IActivationFactory_iface;

/* ============================================================================
 * DependencyObjectCollection (Composable DependencyObject + IObservableVector<DependencyObject*>)
 * ============================================================================ */
struct doc_vcea
{
    IVectorChangedEventArgs IVectorChangedEventArgs_iface;
    LONG ref;
    CollectionChange change;
    UINT32 index;
};

static inline struct doc_vcea *doc_vcea_from_iface( IVectorChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct doc_vcea, IVectorChangedEventArgs_iface ); }

static HRESULT WINAPI doc_vcea_QI( IVectorChangedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVectorChangedEventArgs ))
    { *o = i; InterlockedIncrement( &doc_vcea_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI doc_vcea_AddRef( IVectorChangedEventArgs *i ) { return InterlockedIncrement( &doc_vcea_from_iface( i )->ref ); }
static ULONG WINAPI doc_vcea_Release( IVectorChangedEventArgs *i )
{
    struct doc_vcea *impl = doc_vcea_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI doc_vcea_GetIids( IVectorChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI doc_vcea_GetRuntimeClassName( IVectorChangedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Foundation.Collections.IVectorChangedEventArgs", 54, n ); }
static HRESULT WINAPI doc_vcea_GetTrustLevel( IVectorChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI doc_vcea_get_CollectionChange( IVectorChangedEventArgs *i, CollectionChange *v )
{ if (!v) return E_POINTER; *v = doc_vcea_from_iface( i )->change; return S_OK; }
static HRESULT WINAPI doc_vcea_get_Index( IVectorChangedEventArgs *i, UINT32 *v )
{ if (!v) return E_POINTER; *v = doc_vcea_from_iface( i )->index; return S_OK; }

static const IVectorChangedEventArgsVtbl doc_vcea_vtbl =
{
    doc_vcea_QI, doc_vcea_AddRef, doc_vcea_Release,
    doc_vcea_GetIids, doc_vcea_GetRuntimeClassName, doc_vcea_GetTrustLevel,
    doc_vcea_get_CollectionChange, doc_vcea_get_Index,
};

struct xaml_doc_collection
{
    struct xaml_object obj;
    IObservableVector_DependencyObject IObservableVector_iface;
    IVector_DependencyObject IVector_iface;
    IIterable_DependencyObject IIterable_iface;
    IDependencyObject **items;
    UINT32 count;
    UINT32 cap;
    struct xaml_event_list ev_changed;
};

static void doc_notify_changed( struct xaml_doc_collection *c, CollectionChange change, UINT32 index )
{
    struct doc_vcea *args;
    struct xaml_event_entry *e, *next;

    if (list_empty( &c->ev_changed.handlers )) return;
    args = calloc( 1, sizeof(*args) );
    if (!args) return;
    args->IVectorChangedEventArgs_iface.lpVtbl = &doc_vcea_vtbl;
    args->ref = 1;
    args->change = change;
    args->index = index;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &c->ev_changed.handlers, struct xaml_event_entry, entry )
    {
        IVectorChangedEventHandler_DependencyObject *h = (IVectorChangedEventHandler_DependencyObject *)e->handler;
        if (h) IVectorChangedEventHandler_DependencyObject_Invoke( h, &c->IObservableVector_iface, &args->IVectorChangedEventArgs_iface );
    }
    IVectorChangedEventArgs_Release( &args->IVectorChangedEventArgs_iface );
}

/* Iterator for DependencyObjectCollection */
struct doc_iter
{
    IIterator_DependencyObject IIterator_iface;
    LONG ref;
    IDependencyObject **items;
    UINT32 count;
    UINT32 pos;
};

static inline struct doc_iter *doci_from_iface( IIterator_DependencyObject *i )
{ return CONTAINING_RECORD( i, struct doc_iter, IIterator_iface ); }
static HRESULT WINAPI doci_QI( IIterator_DependencyObject *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IIterator_DependencyObject ))
    { *o = i; InterlockedIncrement( &doci_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI doci_AddRef( IIterator_DependencyObject *i ) { return InterlockedIncrement( &doci_from_iface( i )->ref ); }
static ULONG WINAPI doci_Release( IIterator_DependencyObject *i )
{
    struct doc_iter *impl = doci_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IDependencyObject_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI doci_GetIids( IIterator_DependencyObject *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI doci_GetRuntimeClassName( IIterator_DependencyObject *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI doci_GetTrustLevel( IIterator_DependencyObject *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI doci_get_Current( IIterator_DependencyObject *i, IDependencyObject **v )
{
    struct doc_iter *impl = doci_from_iface( i );
    if (!v) return E_POINTER;
    if (impl->pos >= impl->count) return E_BOUNDS;
    *v = impl->items[impl->pos];
    if (*v) IDependencyObject_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI doci_get_HasCurrent( IIterator_DependencyObject *i, boolean *v )
{ if (!v) return E_POINTER; *v = (doci_from_iface( i )->pos < doci_from_iface( i )->count); return S_OK; }
static HRESULT WINAPI doci_MoveNext( IIterator_DependencyObject *i, boolean *v )
{
    struct doc_iter *impl = doci_from_iface( i );
    if (!v) return E_POINTER;
    if (impl->pos < impl->count) impl->pos++;
    *v = (impl->pos < impl->count);
    return S_OK;
}
static HRESULT WINAPI doci_GetMany( IIterator_DependencyObject *i, UINT32 cap, IDependencyObject **out, UINT32 *actual )
{
    struct doc_iter *impl = doci_from_iface( i );
    UINT32 k = 0;
    if (!actual) return E_POINTER;
    while (impl->pos < impl->count && k < cap)
    {
        out[k] = impl->items[impl->pos++];
        if (out[k]) IDependencyObject_AddRef( out[k] );
        k++;
    }
    *actual = k;
    return S_OK;
}
static const IIterator_DependencyObjectVtbl doci_vtbl =
{
    doci_QI, doci_AddRef, doci_Release, doci_GetIids, doci_GetRuntimeClassName, doci_GetTrustLevel,
    doci_get_Current, doci_get_HasCurrent, doci_MoveNext, doci_GetMany,
};

static HRESULT create_doc_iterator( IDependencyObject **src, UINT32 count, IIterator_DependencyObject **out )
{
    struct doc_iter *it;
    UINT32 k;
    if (!out) return E_POINTER;
    it = calloc( 1, sizeof(*it) );
    if (!it) return E_OUTOFMEMORY;
    it->IIterator_iface.lpVtbl = &doci_vtbl;
    it->ref = 1;
    if (count)
    {
        it->items = calloc( count, sizeof(*it->items) );
        if (!it->items) { free( it ); return E_OUTOFMEMORY; }
        for (k = 0; k < count; k++)
        {
            it->items[k] = src[k];
            if (src[k]) IDependencyObject_AddRef( src[k] );
        }
        it->count = count;
    }
    *out = &it->IIterator_iface;
    return S_OK;
}

/* VectorView snapshot for DependencyObjectCollection::GetView */
struct doc_view
{
    IVectorView_DependencyObject IVectorView_iface;
    IIterable_DependencyObject IIterable_iface;
    LONG ref;
    IDependencyObject **items;
    UINT32 count;
};
static inline struct doc_view *docview_from_iface( IVectorView_DependencyObject *i )
{ return CONTAINING_RECORD( i, struct doc_view, IVectorView_iface ); }
static HRESULT WINAPI docview_QI( IVectorView_DependencyObject *i, REFIID r, void **o )
{
    struct doc_view *impl = docview_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IVectorView_DependencyObject ))
    { *o = &impl->IVectorView_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_DependencyObject ))
    { *o = &impl->IIterable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI docview_AddRef( IVectorView_DependencyObject *i ) { return InterlockedIncrement( &docview_from_iface( i )->ref ); }
static ULONG WINAPI docview_Release( IVectorView_DependencyObject *i )
{
    struct doc_view *impl = docview_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        UINT32 k;
        for (k = 0; k < impl->count; k++) if (impl->items[k]) IDependencyObject_Release( impl->items[k] );
        free( impl->items );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI docview_GetIids( IVectorView_DependencyObject *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI docview_GetRuntimeClassName( IVectorView_DependencyObject *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI docview_GetTrustLevel( IVectorView_DependencyObject *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI docview_GetAt( IVectorView_DependencyObject *i, UINT32 idx, IDependencyObject **v )
{
    struct doc_view *impl = docview_from_iface( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) return E_BOUNDS;
    *v = impl->items[idx];
    if (*v) IDependencyObject_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI docview_get_Size( IVectorView_DependencyObject *i, UINT32 *sz )
{ if (!sz) return E_POINTER; *sz = docview_from_iface( i )->count; return S_OK; }
static HRESULT WINAPI docview_IndexOf( IVectorView_DependencyObject *i, IDependencyObject *val, UINT32 *idx, boolean *found )
{
    struct doc_view *impl = docview_from_iface( i );
    UINT32 k;
    *idx = 0; *found = FALSE;
    for (k = 0; k < impl->count; k++) if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; }
    return S_OK;
}
static HRESULT WINAPI docview_GetMany( IVectorView_DependencyObject *i, UINT32 start, UINT32 cap, IDependencyObject **out, UINT32 *actual )
{
    struct doc_view *impl = docview_from_iface( i );
    UINT32 k = 0;
    while (start + k < impl->count && k < cap) { out[k] = impl->items[start + k]; if (out[k]) IDependencyObject_AddRef( out[k] ); k++; }
    *actual = k;
    return S_OK;
}
static const IVectorView_DependencyObjectVtbl docview_vtbl =
{
    docview_QI, docview_AddRef, docview_Release, docview_GetIids, docview_GetRuntimeClassName, docview_GetTrustLevel,
    docview_GetAt, docview_get_Size, docview_IndexOf, docview_GetMany,
};

DEFINE_IINSPECTABLE_( docview_it, IIterable_DependencyObject, struct doc_view, docview_from_iter, IIterable_iface, &impl->IVectorView_iface )
static HRESULT WINAPI docview_First( IIterable_DependencyObject *i, IIterator_DependencyObject **out )
{
    struct doc_view *v = docview_from_iter( i );
    return create_doc_iterator( v->items, v->count, out );
}
static const IIterable_DependencyObjectVtbl docview_iter_vtbl =
{ docview_it_QueryInterface, docview_it_AddRef, docview_it_Release, docview_it_GetIids, docview_it_GetRuntimeClassName, docview_it_GetTrustLevel, docview_First };

/* IObservableVector<DependencyObject*> */
DEFINE_IINSPECTABLE_( doc_obs, IObservableVector_DependencyObject, struct xaml_doc_collection, doc_from_obs, IObservableVector_iface, impl->obj.outer )
static HRESULT WINAPI doc_obs_add_VectorChanged( IObservableVector_DependencyObject *i, IVectorChangedEventHandler_DependencyObject *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &doc_from_obs( i )->ev_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI doc_obs_remove_VectorChanged( IObservableVector_DependencyObject *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &doc_from_obs( i )->ev_changed, t ); }
static const IObservableVector_DependencyObjectVtbl doc_obs_vtbl =
{
    doc_obs_QueryInterface, doc_obs_AddRef, doc_obs_Release,
    doc_obs_GetIids, doc_obs_GetRuntimeClassName, doc_obs_GetTrustLevel,
    doc_obs_add_VectorChanged, doc_obs_remove_VectorChanged,
};

/* IVector<DependencyObject*> */
DEFINE_IINSPECTABLE_( doc_vec, IVector_DependencyObject, struct xaml_doc_collection, doc_from_vec, IVector_iface, impl->obj.outer )
static HRESULT WINAPI doc_vec_GetAt( IVector_DependencyObject *i, UINT32 idx, IDependencyObject **v )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    if (!v) return E_POINTER;
    if (idx >= impl->count) return E_BOUNDS;
    *v = impl->items[idx];
    if (*v) IDependencyObject_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI doc_vec_get_Size( IVector_DependencyObject *i, UINT32 *sz )
{ if (!sz) return E_POINTER; *sz = doc_from_vec( i )->count; return S_OK; }
static HRESULT WINAPI doc_vec_GetView( IVector_DependencyObject *i, IVectorView_DependencyObject **out )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    struct doc_view *v;
    UINT32 k;
    if (!out) return E_POINTER;
    v = calloc( 1, sizeof(*v) );
    if (!v) return E_OUTOFMEMORY;
    v->IVectorView_iface.lpVtbl = &docview_vtbl;
    v->IIterable_iface.lpVtbl = &docview_iter_vtbl;
    v->ref = 1;
    if (impl->count)
    {
        v->items = calloc( impl->count, sizeof(*v->items) );
        if (!v->items) { free( v ); return E_OUTOFMEMORY; }
        for (k = 0; k < impl->count; k++)
        {
            v->items[k] = impl->items[k];
            if (v->items[k]) IDependencyObject_AddRef( v->items[k] );
        }
        v->count = impl->count;
    }
    *out = &v->IVectorView_iface;
    return S_OK;
}
static HRESULT WINAPI doc_vec_IndexOf( IVector_DependencyObject *i, IDependencyObject *val, UINT32 *idx, boolean *found )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    UINT32 k;
    *idx = 0; *found = FALSE;
    for (k = 0; k < impl->count; k++) if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; }
    return S_OK;
}
static HRESULT WINAPI doc_vec_SetAt( IVector_DependencyObject *i, UINT32 idx, IDependencyObject *val )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) IDependencyObject_Release( impl->items[idx] );
    impl->items[idx] = val;
    if (val) IDependencyObject_AddRef( val );
    doc_notify_changed( impl, CollectionChange_ItemChanged, idx );
    return S_OK;
}
static HRESULT WINAPI doc_vec_InsertAt( IVector_DependencyObject *i, UINT32 idx, IDependencyObject *val )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    if (idx > impl->count) return E_BOUNDS;
    if (impl->count >= impl->cap)
    {
        UINT32 nc = impl->cap ? impl->cap * 2 : 8;
        IDependencyObject **ni = realloc( impl->items, nc * sizeof(*ni) );
        if (!ni) return E_OUTOFMEMORY;
        impl->items = ni; impl->cap = nc;
    }
    if (idx < impl->count)
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );
    impl->items[idx] = val;
    if (val) IDependencyObject_AddRef( val );
    impl->count++;
    doc_notify_changed( impl, CollectionChange_ItemInserted, idx );
    return S_OK;
}
static HRESULT WINAPI doc_vec_RemoveAt( IVector_DependencyObject *i, UINT32 idx )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    if (idx >= impl->count) return E_BOUNDS;
    if (impl->items[idx]) IDependencyObject_Release( impl->items[idx] );
    if (idx + 1 < impl->count)
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) );
    impl->count--;
    doc_notify_changed( impl, CollectionChange_ItemRemoved, idx );
    return S_OK;
}
static HRESULT WINAPI doc_vec_Append( IVector_DependencyObject *i, IDependencyObject *val )
{ return doc_vec_InsertAt( i, doc_from_vec( i )->count, val ); }
static HRESULT WINAPI doc_vec_RemoveAtEnd( IVector_DependencyObject *i )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    if (!impl->count) return E_BOUNDS;
    return doc_vec_RemoveAt( i, impl->count - 1 );
}
static HRESULT WINAPI doc_vec_Clear( IVector_DependencyObject *i )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++) if (impl->items[k]) IDependencyObject_Release( impl->items[k] );
    impl->count = 0;
    doc_notify_changed( impl, CollectionChange_Reset, 0 );
    return S_OK;
}
static HRESULT WINAPI doc_vec_GetMany( IVector_DependencyObject *i, UINT32 start, UINT32 cap, IDependencyObject **out, UINT32 *actual )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    UINT32 k = 0;
    while (start + k < impl->count && k < cap) { out[k] = impl->items[start + k]; if (out[k]) IDependencyObject_AddRef( out[k] ); k++; }
    *actual = k;
    return S_OK;
}
static HRESULT WINAPI doc_vec_ReplaceAll( IVector_DependencyObject *i, UINT32 count, IDependencyObject **vals )
{
    struct xaml_doc_collection *impl = doc_from_vec( i );
    UINT32 k;
    for (k = 0; k < impl->count; k++) if (impl->items[k]) IDependencyObject_Release( impl->items[k] );
    impl->count = 0;
    if (count > impl->cap)
    {
        IDependencyObject **ni = realloc( impl->items, count * sizeof(*ni) );
        if (!ni) return E_OUTOFMEMORY;
        impl->items = ni; impl->cap = count;
    }
    for (k = 0; k < count; k++)
    {
        impl->items[k] = vals[k];
        if (vals[k]) IDependencyObject_AddRef( vals[k] );
    }
    impl->count = count;
    doc_notify_changed( impl, CollectionChange_Reset, 0 );
    return S_OK;
}
static const IVector_DependencyObjectVtbl doc_vec_vtbl =
{
    doc_vec_QueryInterface, doc_vec_AddRef, doc_vec_Release,
    doc_vec_GetIids, doc_vec_GetRuntimeClassName, doc_vec_GetTrustLevel,
    doc_vec_GetAt, doc_vec_get_Size, doc_vec_GetView, doc_vec_IndexOf,
    doc_vec_SetAt, doc_vec_InsertAt, doc_vec_RemoveAt, doc_vec_Append,
    doc_vec_RemoveAtEnd, doc_vec_Clear, doc_vec_GetMany, doc_vec_ReplaceAll,
};

/* IIterable<DependencyObject*> */
DEFINE_IINSPECTABLE_( doc_iter, IIterable_DependencyObject, struct xaml_doc_collection, doc_from_iter, IIterable_iface, impl->obj.outer )
static HRESULT WINAPI doc_iter_First( IIterable_DependencyObject *i, IIterator_DependencyObject **out )
{
    struct xaml_doc_collection *impl = doc_from_iter( i );
    return create_doc_iterator( impl->items, impl->count, out );
}
static const IIterable_DependencyObjectVtbl doc_iter_vtbl =
{
    doc_iter_QueryInterface, doc_iter_AddRef, doc_iter_Release,
    doc_iter_GetIids, doc_iter_GetRuntimeClassName, doc_iter_GetTrustLevel,
    doc_iter_First,
};

static HRESULT doc_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_doc_collection *c = CONTAINING_RECORD( o, struct xaml_doc_collection, obj );
    if (IsEqualGUID( r, &IID_IObservableVector_DependencyObject )) { *out = &c->IObservableVector_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVector_DependencyObject ))           { *out = &c->IVector_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IIterable_DependencyObject ))         { *out = &c->IIterable_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void doc_destroy( struct xaml_object *o )
{
    struct xaml_doc_collection *c = CONTAINING_RECORD( o, struct xaml_doc_collection, obj );
    UINT32 k;
    for (k = 0; k < c->count; k++) if (c->items[k]) IDependencyObject_Release( c->items[k] );
    free( c->items );
    xaml_event_list_destroy( &c->ev_changed );
}

static HRESULT doc_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_doc_collection *c = CONTAINING_RECORD( o, struct xaml_doc_collection, obj );
    IDependencyObject *dep = NULL;
    if (child && SUCCEEDED(IInspectable_QueryInterface( child, &IID_IDependencyObject, (void **)&dep )))
    {
        HRESULT hr = doc_vec_Append( &c->IVector_iface, dep );
        IDependencyObject_Release( dep );
        return hr;
    }
    return E_INVALIDARG;
}

static const struct xaml_vtable_hooks doc_hooks =
{
    &xaml_dependency_object_hooks,
    doc_qi, doc_destroy,
    NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, doc_add_child, NULL,
};

static struct xaml_doc_collection *create_doc_collection( IInspectable *outer )
{
    struct xaml_doc_collection *c = calloc( 1, sizeof(*c) );
    if (!c) return NULL;
    xaml_object_init( &c->obj, XAML_CLASS_DEPENDENCY_OBJECT_COLLECTION,
                      RuntimeClass_Windows_UI_Xaml_DependencyObjectCollection, &doc_hooks, outer );
    c->IObservableVector_iface.lpVtbl = &doc_obs_vtbl;
    c->IVector_iface.lpVtbl = &doc_vec_vtbl;
    c->IIterable_iface.lpVtbl = &doc_iter_vtbl;
    xaml_event_list_init( &c->ev_changed );
    return c;
}

struct doc_factory
{
    IActivationFactory IActivationFactory_iface;
    IDependencyObjectCollectionFactory IDependencyObjectCollectionFactory_iface;
};

static inline struct doc_factory *docf_from_af( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct doc_factory, IActivationFactory_iface ); }

static HRESULT WINAPI docf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct doc_factory *impl = docf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &impl->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IDependencyObjectCollectionFactory ))
    { *o = &impl->IDependencyObjectCollectionFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI docf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI docf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI docf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI docf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI docf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI docf_ActivateInstance( IActivationFactory *i, IInspectable **out )
{
    struct xaml_doc_collection *c;
    if (!out) return E_POINTER;
    c = create_doc_collection( NULL );
    if (!c) return E_OUTOFMEMORY;
    *out = (IInspectable *)&c->IObservableVector_iface;
    return S_OK;
}
static const IActivationFactoryVtbl docf_vtbl =
{ docf_QI, docf_AddRef, docf_Release, docf_GetIids, docf_GetRuntimeClassName, docf_GetTrustLevel, docf_ActivateInstance };

DEFINE_IINSPECTABLE( docf_cf, IDependencyObjectCollectionFactory, struct doc_factory, IActivationFactory_iface )
static HRESULT WINAPI docf_cf_CreateInstance( IDependencyObjectCollectionFactory *iface, IInspectable *outer,
                                              IInspectable **inner, IObservableVector_DependencyObject **out )
{
    struct xaml_doc_collection *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;

    c = create_doc_collection( outer );
    if (!c) return E_OUTOFMEMORY;
    if (inner)
    {
        *inner = &c->obj.inner_inspectable;
        *out = &c->IObservableVector_iface;
        IInspectable_AddRef( c->obj.outer );
    }
    else
    {
        *out = &c->IObservableVector_iface;
    }
    return S_OK;
}
static const IDependencyObjectCollectionFactoryVtbl docf_cf_vtbl =
{
    docf_cf_QueryInterface, docf_cf_AddRef, docf_cf_Release,
    docf_cf_GetIids, docf_cf_GetRuntimeClassName, docf_cf_GetTrustLevel,
    docf_cf_CreateInstance,
};

static struct doc_factory docf_inst = { { &docf_vtbl }, { &docf_cf_vtbl } };
IActivationFactory *dependency_object_collection_factory = &docf_inst.IActivationFactory_iface;

/* ============================================================================
 * Windows.UI.Xaml.Interop.NotifyCollectionChangedEventArgs
 * ============================================================================ */
struct xaml_ncc_args
{
    IInspectable inner_inspectable;
    INotifyCollectionChangedEventArgs INotifyCollectionChangedEventArgs_iface;
    IInspectable *outer;
    LONG ref;
    NotifyCollectionChangedAction action;
    IBindableVector *new_items;
    IBindableVector *old_items;
    INT32 new_index;
    INT32 old_index;
};

static inline struct xaml_ncc_args *ncc_from_inner( IInspectable *i )
{
    return CONTAINING_RECORD( i, struct xaml_ncc_args, inner_inspectable );
}

static HRESULT WINAPI ncc_inner_QI( IInspectable *iface, REFIID riid, void **out )
{
    struct xaml_ncc_args *impl = ncc_from_inner( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) || IsEqualGUID( riid, &IID_IAgileObject ))
    {
        *out = &impl->inner_inspectable;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_INotifyCollectionChangedEventArgs ))
    {
        *out = &impl->INotifyCollectionChangedEventArgs_iface;
        IInspectable_AddRef( impl->outer );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI ncc_inner_AddRef( IInspectable *i )
{
    return InterlockedIncrement( &ncc_from_inner( i )->ref );
}

static ULONG WINAPI ncc_inner_Release( IInspectable *i )
{
    struct xaml_ncc_args *impl = ncc_from_inner( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->new_items) IBindableVector_Release( impl->new_items );
        if (impl->old_items) IBindableVector_Release( impl->old_items );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI ncc_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ncc_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{
    return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Interop_NotifyCollectionChangedEventArgs,
                                wcslen( RuntimeClass_Windows_UI_Xaml_Interop_NotifyCollectionChangedEventArgs ), n );
}
static HRESULT WINAPI ncc_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }

static const IInspectableVtbl ncc_inner_vtbl =
{
    ncc_inner_QI, ncc_inner_AddRef, ncc_inner_Release,
    ncc_inner_GetIids, ncc_inner_GetRuntimeClassName, ncc_inner_GetTrustLevel,
};

DEFINE_XAML_IINSPECTABLE( ncc, INotifyCollectionChangedEventArgs, struct xaml_ncc_args, impl )

static HRESULT WINAPI ncc_get_Action( INotifyCollectionChangedEventArgs *iface, NotifyCollectionChangedAction *val )
{
    struct xaml_ncc_args *impl = impl_from_INotifyCollectionChangedEventArgs( iface );
    if (!val) return E_POINTER;
    *val = impl->action;
    return S_OK;
}

static HRESULT WINAPI ncc_get_NewItems( INotifyCollectionChangedEventArgs *iface, IBindableVector **val )
{
    struct xaml_ncc_args *impl = impl_from_INotifyCollectionChangedEventArgs( iface );
    if (!val) return E_POINTER;
    *val = impl->new_items;
    if (*val) IBindableVector_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ncc_get_OldItems( INotifyCollectionChangedEventArgs *iface, IBindableVector **val )
{
    struct xaml_ncc_args *impl = impl_from_INotifyCollectionChangedEventArgs( iface );
    if (!val) return E_POINTER;
    *val = impl->old_items;
    if (*val) IBindableVector_AddRef( *val );
    return S_OK;
}

static HRESULT WINAPI ncc_get_NewStartingIndex( INotifyCollectionChangedEventArgs *iface, INT32 *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_INotifyCollectionChangedEventArgs( iface )->new_index;
    return S_OK;
}

static HRESULT WINAPI ncc_get_OldStartingIndex( INotifyCollectionChangedEventArgs *iface, INT32 *val )
{
    if (!val) return E_POINTER;
    *val = impl_from_INotifyCollectionChangedEventArgs( iface )->old_index;
    return S_OK;
}

static const INotifyCollectionChangedEventArgsVtbl ncc_vtbl =
{
    ncc_QueryInterface, ncc_AddRef, ncc_Release,
    ncc_GetIids, ncc_GetRuntimeClassName, ncc_GetTrustLevel,
    ncc_get_Action, ncc_get_NewItems, ncc_get_OldItems,
    ncc_get_NewStartingIndex, ncc_get_OldStartingIndex,
};

struct ncc_factory
{
    IActivationFactory IActivationFactory_iface;
    INotifyCollectionChangedEventArgsFactory INotifyCollectionChangedEventArgsFactory_iface;
};

static inline struct ncc_factory *nccf_from_IActivationFactory( IActivationFactory *i )
{
    return CONTAINING_RECORD( i, struct ncc_factory, IActivationFactory_iface );
}

static HRESULT WINAPI nccf_QI( IActivationFactory *iface, REFIID riid, void **out )
{
    struct ncc_factory *impl = nccf_from_IActivationFactory( iface );
    if (!out) return E_POINTER;
    if (IsEqualGUID( riid, &IID_IReferenceTracker )) { *out = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( riid, &IID_IUnknown ) || IsEqualGUID( riid, &IID_IInspectable ) ||
        IsEqualGUID( riid, &IID_IAgileObject ) || IsEqualGUID( riid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        return S_OK;
    }
    if (IsEqualGUID( riid, &IID_INotifyCollectionChangedEventArgsFactory ))
    {
        *out = &impl->INotifyCollectionChangedEventArgsFactory_iface;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI nccf_AddRef( IActivationFactory *i ) { return 2; }
static ULONG WINAPI nccf_Release( IActivationFactory *i ) { return 1; }
static HRESULT WINAPI nccf_GetIids( IActivationFactory *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI nccf_GetRuntimeClassName( IActivationFactory *i, HSTRING *n ) { return E_NOTIMPL; }
static HRESULT WINAPI nccf_GetTrustLevel( IActivationFactory *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI nccf_ActivateInstance( IActivationFactory *i, IInspectable **out ) { return E_NOTIMPL; }

static const IActivationFactoryVtbl nccf_vtbl =
{ nccf_QI, nccf_AddRef, nccf_Release, nccf_GetIids, nccf_GetRuntimeClassName, nccf_GetTrustLevel, nccf_ActivateInstance };

DEFINE_IINSPECTABLE( nccf_cf, INotifyCollectionChangedEventArgsFactory, struct ncc_factory, IActivationFactory_iface )

static HRESULT WINAPI nccf_cf_CreateInstanceWithAllParameters(
        INotifyCollectionChangedEventArgsFactory *iface, NotifyCollectionChangedAction action,
        IBindableVector *new_items, IBindableVector *old_items, INT32 new_index, INT32 old_index,
        IInspectable *outer, IInspectable **inner, INotifyCollectionChangedEventArgs **out )
{
    struct xaml_ncc_args *impl;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;

    impl = calloc( 1, sizeof(*impl) );
    if (!impl) return E_OUTOFMEMORY;
    impl->inner_inspectable.lpVtbl = &ncc_inner_vtbl;
    impl->INotifyCollectionChangedEventArgs_iface.lpVtbl = &ncc_vtbl;
    impl->outer = outer ? outer : &impl->inner_inspectable;
    impl->ref = 1;
    impl->action = action;
    impl->new_items = new_items;
    if (new_items) IBindableVector_AddRef( new_items );
    impl->old_items = old_items;
    if (old_items) IBindableVector_AddRef( old_items );
    impl->new_index = new_index;
    impl->old_index = old_index;

    if (inner)
    {
        *inner = &impl->inner_inspectable;
        *out = &impl->INotifyCollectionChangedEventArgs_iface;
        IInspectable_AddRef( impl->outer );
    }
    else
    {
        *out = &impl->INotifyCollectionChangedEventArgs_iface;
    }
    return S_OK;
}

static const INotifyCollectionChangedEventArgsFactoryVtbl nccf_cf_vtbl =
{
    nccf_cf_QueryInterface, nccf_cf_AddRef, nccf_cf_Release,
    nccf_cf_GetIids, nccf_cf_GetRuntimeClassName, nccf_cf_GetTrustLevel,
    nccf_cf_CreateInstanceWithAllParameters,
};

static struct ncc_factory nccf_inst = { { &nccf_vtbl }, { &nccf_cf_vtbl } };
IActivationFactory *notify_collection_changed_event_args_factory = &nccf_inst.IActivationFactory_iface;
