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

#include "initguid.h"
#include "private.h"
#include "weakreference.h"

WINE_DEFAULT_DEBUG_CHANNEL(display);

static CRITICAL_SECTION display_info_cs;
static CRITICAL_SECTION_DEBUG display_info_cs_debug =
{
    0, 0, &display_info_cs,
    { &display_info_cs_debug.ProcessLocksList, &display_info_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": display_info_cs") }
};
static CRITICAL_SECTION display_info_cs = { &display_info_cs_debug, -1, 0, 0, 0, 0 };

static const WCHAR prop_display_info_obj[] = L"WineDisplayInfoObj";
static const WCHAR prop_display_info_orig_proc[] = L"WineDisplayInfoOrigProc";

static LONG next_event_token;
static LONG next_async_id;
static DisplayOrientations auto_rotation_preferences = DisplayOrientations_None;
static struct list contents_invalidated_handlers = LIST_INIT( contents_invalidated_handlers );

struct display_handler_entry
{
    struct list entry;
    EventRegistrationToken token;
    ITypedEventHandler_DisplayInformation_IInspectable *handler;
};

static HRESULT add_display_handler( struct list *head,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_handler_entry *node;

    if (!token) return E_POINTER;
    token->value = 0;
    if (!handler) return E_INVALIDARG;

    if (!(node = calloc( 1, sizeof(*node) ))) return E_OUTOFMEMORY;
    node->token.value = InterlockedIncrement( &next_event_token );
    ITypedEventHandler_DisplayInformation_IInspectable_AddRef( handler );
    node->handler = handler;

    EnterCriticalSection( &display_info_cs );
    list_add_tail( head, &node->entry );
    LeaveCriticalSection( &display_info_cs );

    *token = node->token;
    return S_OK;
}

static HRESULT remove_display_handler( struct list *head, EventRegistrationToken token )
{
    struct display_handler_entry *node, *next;
    ITypedEventHandler_DisplayInformation_IInspectable *removed = NULL;

    EnterCriticalSection( &display_info_cs );
    LIST_FOR_EACH_ENTRY_SAFE( node, next, head, struct display_handler_entry, entry )
    {
        if (node->token.value == token.value)
        {
            list_remove( &node->entry );
            removed = node->handler;
            free( node );
            break;
        }
    }
    LeaveCriticalSection( &display_info_cs );

    if (removed) ITypedEventHandler_DisplayInformation_IInspectable_Release( removed );
    return S_OK;
}

static void clear_display_handlers( struct list *head )
{
    struct display_handler_entry *node, *next;
    struct list local = LIST_INIT( local );

    EnterCriticalSection( &display_info_cs );
    list_move_tail( &local, head );
    LeaveCriticalSection( &display_info_cs );

    LIST_FOR_EACH_ENTRY_SAFE( node, next, &local, struct display_handler_entry, entry )
    {
        list_remove( &node->entry );
        if (node->handler)
            ITypedEventHandler_DisplayInformation_IInspectable_Release( node->handler );
        free( node );
    }
}

static void invoke_display_handlers( struct list *head, IDisplayInformation *sender )
{
    struct display_handler_entry *node;
    ITypedEventHandler_DisplayInformation_IInspectable **snapshot = NULL;
    size_t count = 0, i = 0;

    EnterCriticalSection( &display_info_cs );
    count = list_count( head );
    if (count && (snapshot = calloc( count, sizeof(*snapshot) )))
    {
        LIST_FOR_EACH_ENTRY( node, head, struct display_handler_entry, entry )
        {
            ITypedEventHandler_DisplayInformation_IInspectable_AddRef( node->handler );
            snapshot[i++] = node->handler;
        }
    }
    LeaveCriticalSection( &display_info_cs );

    for (i = 0; i < count && snapshot; i++)
    {
        ITypedEventHandler_DisplayInformation_IInspectable_Invoke( snapshot[i], sender, NULL );
        ITypedEventHandler_DisplayInformation_IInspectable_Release( snapshot[i] );
    }
    free( snapshot );
}

/* ============================================================================
 * IReference<DOUBLE> helper for DiagonalSizeInInches
 * ============================================================================ */

struct double_reference
{
    IReference_DOUBLE IReference_DOUBLE_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    DOUBLE value;
};

static inline struct double_reference *impl_from_IReference_DOUBLE( IReference_DOUBLE *iface )
{
    return CONTAINING_RECORD( iface, struct double_reference, IReference_DOUBLE_iface );
}

static HRESULT WINAPI double_ref_QueryInterface( IReference_DOUBLE *iface, REFIID iid, void **out )
{
    struct double_reference *impl = impl_from_IReference_DOUBLE( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown )
        || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IReference_DOUBLE ))
    {
        *out = &impl->IReference_DOUBLE_iface;
        IReference_DOUBLE_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI double_ref_AddRef( IReference_DOUBLE *iface )
{
    struct double_reference *impl = impl_from_IReference_DOUBLE( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI double_ref_Release( IReference_DOUBLE *iface )
{
    struct double_reference *impl = impl_from_IReference_DOUBLE( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI double_ref_GetIids( IReference_DOUBLE *iface, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IReference_DOUBLE;
    return S_OK;
}

static HRESULT WINAPI double_ref_GetRuntimeClassName( IReference_DOUBLE *iface, HSTRING *class_name )
{
    static const WCHAR name[] = L"Windows.Foundation.IReference`1<Double>";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI double_ref_GetTrustLevel( IReference_DOUBLE *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI double_ref_get_Value( IReference_DOUBLE *iface, DOUBLE *value )
{
    struct double_reference *impl = impl_from_IReference_DOUBLE( iface );
    if (!value) return E_POINTER;
    *value = impl->value;
    return S_OK;
}

static const struct IReference_DOUBLEVtbl double_ref_vtbl =
{
    double_ref_QueryInterface,
    double_ref_AddRef,
    double_ref_Release,
    double_ref_GetIids,
    double_ref_GetRuntimeClassName,
    double_ref_GetTrustLevel,
    double_ref_get_Value,
};

static inline struct double_reference *double_ref_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct double_reference, IAgileObject_iface );
}

static HRESULT WINAPI double_ref_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct double_reference *impl = double_ref_from_IAgileObject( iface );
    return IReference_DOUBLE_QueryInterface( &impl->IReference_DOUBLE_iface, iid, out );
}

static ULONG WINAPI double_ref_agile_AddRef( IAgileObject *iface )
{
    struct double_reference *impl = double_ref_from_IAgileObject( iface );
    return IReference_DOUBLE_AddRef( &impl->IReference_DOUBLE_iface );
}

static ULONG WINAPI double_ref_agile_Release( IAgileObject *iface )
{
    struct double_reference *impl = double_ref_from_IAgileObject( iface );
    return IReference_DOUBLE_Release( &impl->IReference_DOUBLE_iface );
}

static const struct IAgileObjectVtbl double_ref_agile_vtbl =
{
    double_ref_agile_QueryInterface,
    double_ref_agile_AddRef,
    double_ref_agile_Release,
};

static HRESULT create_double_reference( DOUBLE value, IReference_DOUBLE **out )
{
    struct double_reference *impl;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IReference_DOUBLE_iface.lpVtbl = &double_ref_vtbl;
    impl->IAgileObject_iface.lpVtbl = &double_ref_agile_vtbl;
    impl->ref = 1;
    impl->value = value;
    *out = &impl->IReference_DOUBLE_iface;
    return S_OK;
}

/* ============================================================================
 * Completed IAsyncOperation<IRandomAccessStream *> for GetColorProfileAsync
 * ============================================================================ */

struct color_profile_async
{
    IAsyncOperation_IRandomAccessStream IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    UINT32 id;
    IAsyncOperationCompletedHandler_IRandomAccessStream *handler;
    BOOL handler_set;
};

static inline struct color_profile_async *impl_from_IAsyncOperation_IRandomAccessStream(
        IAsyncOperation_IRandomAccessStream *iface )
{
    return CONTAINING_RECORD( iface, struct color_profile_async, IAsyncOperation_iface );
}

static HRESULT WINAPI color_async_QueryInterface( IAsyncOperation_IRandomAccessStream *iface,
        REFIID iid, void **out )
{
    struct color_profile_async *impl = impl_from_IAsyncOperation_IRandomAccessStream( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown )
        || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IAsyncOperation_IRandomAccessStream ))
    {
        *out = &impl->IAsyncOperation_iface;
        IAsyncOperation_IRandomAccessStream_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAsyncInfo ))
    {
        *out = &impl->IAsyncInfo_iface;
        IAsyncInfo_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI color_async_AddRef( IAsyncOperation_IRandomAccessStream *iface )
{
    struct color_profile_async *impl = impl_from_IAsyncOperation_IRandomAccessStream( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI color_async_Release( IAsyncOperation_IRandomAccessStream *iface )
{
    struct color_profile_async *impl = impl_from_IAsyncOperation_IRandomAccessStream( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    if (!ref)
    {
        if (impl->handler)
            IAsyncOperationCompletedHandler_IRandomAccessStream_Release( impl->handler );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI color_async_GetIids( IAsyncOperation_IRandomAccessStream *iface,
        ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 2;
    if (!(*iids = CoTaskMemAlloc( 2 * sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IAsyncOperation_IRandomAccessStream;
    (*iids)[1] = IID_IAsyncInfo;
    return S_OK;
}

static HRESULT WINAPI color_async_GetRuntimeClassName( IAsyncOperation_IRandomAccessStream *iface,
        HSTRING *class_name )
{
    static const WCHAR name[] =
        L"Windows.Foundation.IAsyncOperation`1<Windows.Storage.Streams.IRandomAccessStream>";
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( name, ARRAY_SIZE(name) - 1, class_name );
}

static HRESULT WINAPI color_async_GetTrustLevel( IAsyncOperation_IRandomAccessStream *iface,
        TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI color_async_put_Completed( IAsyncOperation_IRandomAccessStream *iface,
        IAsyncOperationCompletedHandler_IRandomAccessStream *handler )
{
    struct color_profile_async *impl = impl_from_IAsyncOperation_IRandomAccessStream( iface );

    EnterCriticalSection( &display_info_cs );
    if (impl->handler_set)
    {
        LeaveCriticalSection( &display_info_cs );
        return E_ILLEGAL_DELEGATE_ASSIGNMENT;
    }
    impl->handler_set = TRUE;
    if (handler)
    {
        IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( handler );
        impl->handler = handler;
    }
    LeaveCriticalSection( &display_info_cs );

    if (handler)
    {
        IAsyncOperation_IRandomAccessStream_AddRef( iface );
        IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( handler );
        IAsyncOperationCompletedHandler_IRandomAccessStream_Invoke( handler, iface, Completed );
        IAsyncOperationCompletedHandler_IRandomAccessStream_Release( handler );
        IAsyncOperation_IRandomAccessStream_Release( iface );
    }
    return S_OK;
}

static HRESULT WINAPI color_async_get_Completed( IAsyncOperation_IRandomAccessStream *iface,
        IAsyncOperationCompletedHandler_IRandomAccessStream **handler )
{
    struct color_profile_async *impl = impl_from_IAsyncOperation_IRandomAccessStream( iface );

    if (!handler) return E_POINTER;
    EnterCriticalSection( &display_info_cs );
    *handler = impl->handler;
    if (*handler) IAsyncOperationCompletedHandler_IRandomAccessStream_AddRef( *handler );
    LeaveCriticalSection( &display_info_cs );
    return S_OK;
}

static HRESULT WINAPI color_async_GetResults( IAsyncOperation_IRandomAccessStream *iface,
        IRandomAccessStream **results )
{
    if (!results) return E_POINTER;
    *results = NULL;
    return S_OK;
}

static const struct IAsyncOperation_IRandomAccessStreamVtbl color_async_vtbl =
{
    color_async_QueryInterface,
    color_async_AddRef,
    color_async_Release,
    color_async_GetIids,
    color_async_GetRuntimeClassName,
    color_async_GetTrustLevel,
    color_async_put_Completed,
    color_async_get_Completed,
    color_async_GetResults,
};

DEFINE_IINSPECTABLE( color_async_info, IAsyncInfo, struct color_profile_async, IAsyncOperation_iface )

static HRESULT WINAPI color_async_info_get_Id( IAsyncInfo *iface, UINT32 *id )
{
    struct color_profile_async *impl = impl_from_IAsyncInfo( iface );
    if (!id) return E_POINTER;
    *id = impl->id;
    return S_OK;
}

static HRESULT WINAPI color_async_info_get_Status( IAsyncInfo *iface, AsyncStatus *status )
{
    if (!status) return E_POINTER;
    *status = Completed;
    return S_OK;
}

static HRESULT WINAPI color_async_info_get_ErrorCode( IAsyncInfo *iface, HRESULT *error_code )
{
    if (!error_code) return E_POINTER;
    *error_code = S_OK;
    return S_OK;
}

static HRESULT WINAPI color_async_info_Cancel( IAsyncInfo *iface )
{
    return S_OK;
}

static HRESULT WINAPI color_async_info_Close( IAsyncInfo *iface )
{
    return S_OK;
}

static const struct IAsyncInfoVtbl color_async_info_vtbl =
{
    color_async_info_QueryInterface,
    color_async_info_AddRef,
    color_async_info_Release,
    color_async_info_GetIids,
    color_async_info_GetRuntimeClassName,
    color_async_info_GetTrustLevel,
    color_async_info_get_Id,
    color_async_info_get_Status,
    color_async_info_get_ErrorCode,
    color_async_info_Cancel,
    color_async_info_Close,
};

static inline struct color_profile_async *color_async_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct color_profile_async, IAgileObject_iface );
}

static HRESULT WINAPI color_async_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct color_profile_async *impl = color_async_from_IAgileObject( iface );
    return IAsyncOperation_IRandomAccessStream_QueryInterface( &impl->IAsyncOperation_iface, iid, out );
}

static ULONG WINAPI color_async_agile_AddRef( IAgileObject *iface )
{
    struct color_profile_async *impl = color_async_from_IAgileObject( iface );
    return IAsyncOperation_IRandomAccessStream_AddRef( &impl->IAsyncOperation_iface );
}

static ULONG WINAPI color_async_agile_Release( IAgileObject *iface )
{
    struct color_profile_async *impl = color_async_from_IAgileObject( iface );
    return IAsyncOperation_IRandomAccessStream_Release( &impl->IAsyncOperation_iface );
}

static const struct IAgileObjectVtbl color_async_agile_vtbl =
{
    color_async_agile_QueryInterface,
    color_async_agile_AddRef,
    color_async_agile_Release,
};

static HRESULT create_completed_color_profile_async( IAsyncOperation_IRandomAccessStream **out )
{
    struct color_profile_async *impl;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAsyncOperation_iface.lpVtbl = &color_async_vtbl;
    impl->IAsyncInfo_iface.lpVtbl = &color_async_info_vtbl;
    impl->IAgileObject_iface.lpVtbl = &color_async_agile_vtbl;
    impl->ref = 1;
    impl->id = InterlockedIncrement( &next_async_id );
    *out = &impl->IAsyncOperation_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Display.AdvancedColorInfo
 * ============================================================================ */

struct advanced_color_info
{
    IAdvancedColorInfo IAdvancedColorInfo_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static inline struct advanced_color_info *impl_from_IAdvancedColorInfo( IAdvancedColorInfo *iface )
{
    return CONTAINING_RECORD( iface, struct advanced_color_info, IAdvancedColorInfo_iface );
}

static HRESULT WINAPI advanced_color_QueryInterface( IAdvancedColorInfo *iface, REFIID iid, void **out )
{
    struct advanced_color_info *impl = impl_from_IAdvancedColorInfo( iface );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown )
        || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IAdvancedColorInfo ))
    {
        *out = &impl->IAdvancedColorInfo_iface;
        IAdvancedColorInfo_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI advanced_color_AddRef( IAdvancedColorInfo *iface )
{
    struct advanced_color_info *impl = impl_from_IAdvancedColorInfo( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI advanced_color_Release( IAdvancedColorInfo *iface )
{
    struct advanced_color_info *impl = impl_from_IAdvancedColorInfo( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI advanced_color_GetIids( IAdvancedColorInfo *iface, ULONG *iid_count, IID **iids )
{
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = 1;
    if (!(*iids = CoTaskMemAlloc( sizeof(IID) ))) return E_OUTOFMEMORY;
    (*iids)[0] = IID_IAdvancedColorInfo;
    return S_OK;
}

static HRESULT WINAPI advanced_color_GetRuntimeClassName( IAdvancedColorInfo *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Display_AdvancedColorInfo,
                                wcslen( RuntimeClass_Windows_Graphics_Display_AdvancedColorInfo ),
                                class_name );
}

static HRESULT WINAPI advanced_color_GetTrustLevel( IAdvancedColorInfo *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_CurrentAdvancedColorKind( IAdvancedColorInfo *iface,
        AdvancedColorKind *value )
{
    if (!value) return E_POINTER;
    *value = AdvancedColorKind_StandardDynamicRange;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_RedPrimary( IAdvancedColorInfo *iface, Point *value )
{
    if (!value) return E_POINTER;
    value->X = 0.64f;
    value->Y = 0.33f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_GreenPrimary( IAdvancedColorInfo *iface, Point *value )
{
    if (!value) return E_POINTER;
    value->X = 0.30f;
    value->Y = 0.60f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_BluePrimary( IAdvancedColorInfo *iface, Point *value )
{
    if (!value) return E_POINTER;
    value->X = 0.15f;
    value->Y = 0.06f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_WhitePoint( IAdvancedColorInfo *iface, Point *value )
{
    if (!value) return E_POINTER;
    value->X = 0.3127f;
    value->Y = 0.3290f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_MaxLuminanceInNits( IAdvancedColorInfo *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 270.0f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_MinLuminanceInNits( IAdvancedColorInfo *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 0.0f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_MaxAverageFullFrameLuminanceInNits( IAdvancedColorInfo *iface,
        FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 270.0f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_get_SdrWhiteLevelInNits( IAdvancedColorInfo *iface, FLOAT *value )
{
    if (!value) return E_POINTER;
    *value = 80.0f;
    return S_OK;
}

static HRESULT WINAPI advanced_color_IsHdrMetadataFormatCurrentlySupported( IAdvancedColorInfo *iface,
        HdrMetadataFormat format, boolean *result )
{
    if (!result) return E_POINTER;
    *result = FALSE;
    return S_OK;
}

static HRESULT WINAPI advanced_color_IsAdvancedColorKindAvailable( IAdvancedColorInfo *iface,
        AdvancedColorKind kind, boolean *result )
{
    if (!result) return E_POINTER;
    *result = (kind == AdvancedColorKind_StandardDynamicRange);
    return S_OK;
}

static const struct IAdvancedColorInfoVtbl advanced_color_vtbl =
{
    advanced_color_QueryInterface,
    advanced_color_AddRef,
    advanced_color_Release,
    advanced_color_GetIids,
    advanced_color_GetRuntimeClassName,
    advanced_color_GetTrustLevel,
    advanced_color_get_CurrentAdvancedColorKind,
    advanced_color_get_RedPrimary,
    advanced_color_get_GreenPrimary,
    advanced_color_get_BluePrimary,
    advanced_color_get_WhitePoint,
    advanced_color_get_MaxLuminanceInNits,
    advanced_color_get_MinLuminanceInNits,
    advanced_color_get_MaxAverageFullFrameLuminanceInNits,
    advanced_color_get_SdrWhiteLevelInNits,
    advanced_color_IsHdrMetadataFormatCurrentlySupported,
    advanced_color_IsAdvancedColorKindAvailable,
};

static inline struct advanced_color_info *advanced_color_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct advanced_color_info, IAgileObject_iface );
}

static HRESULT WINAPI advanced_color_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct advanced_color_info *impl = advanced_color_from_IAgileObject( iface );
    return IAdvancedColorInfo_QueryInterface( &impl->IAdvancedColorInfo_iface, iid, out );
}

static ULONG WINAPI advanced_color_agile_AddRef( IAgileObject *iface )
{
    struct advanced_color_info *impl = advanced_color_from_IAgileObject( iface );
    return IAdvancedColorInfo_AddRef( &impl->IAdvancedColorInfo_iface );
}

static ULONG WINAPI advanced_color_agile_Release( IAgileObject *iface )
{
    struct advanced_color_info *impl = advanced_color_from_IAgileObject( iface );
    return IAdvancedColorInfo_Release( &impl->IAdvancedColorInfo_iface );
}

static const struct IAgileObjectVtbl advanced_color_agile_vtbl =
{
    advanced_color_agile_QueryInterface,
    advanced_color_agile_AddRef,
    advanced_color_agile_Release,
};

static HRESULT create_advanced_color_info( IAdvancedColorInfo **out )
{
    struct advanced_color_info *impl;

    if (!out) return E_POINTER;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;
    impl->IAdvancedColorInfo_iface.lpVtbl = &advanced_color_vtbl;
    impl->IAgileObject_iface.lpVtbl = &advanced_color_agile_vtbl;
    impl->ref = 1;
    *out = &impl->IAdvancedColorInfo_iface;
    return S_OK;
}

/* ============================================================================
 * Windows.Graphics.Display.DisplayInformation Instance
 * ============================================================================ */

struct display_info_weak_ref;

struct display_info
{
    IDisplayInformation IDisplayInformation_iface;
    IDisplayInformation2 IDisplayInformation2_iface;
    IDisplayInformation3 IDisplayInformation3_iface;
    IDisplayInformation4 IDisplayInformation4_iface;
    IDisplayInformation5 IDisplayInformation5_iface;
    IAgileObject IAgileObject_iface;
    IWeakReferenceSource IWeakReferenceSource_iface;
    LONG ref;
    struct display_info_weak_ref *weak_ref;
    HWND hwnd;
    HMONITOR monitor;
    DisplayOrientations last_orientation;
    struct list orientation_handlers;
    struct list dpi_handlers;
    struct list stereo_handlers;
    struct list color_profile_handlers;
    struct list advanced_color_handlers;
};

static inline struct display_info *impl_from_IDisplayInformation( IDisplayInformation *iface )
{
    return CONTAINING_RECORD( iface, struct display_info, IDisplayInformation_iface );
}

static HMONITOR display_info_get_monitor( struct display_info *impl )
{
    HWND hwnd;
    HMONITOR mon;
    POINT pt = { 0, 0 };

    EnterCriticalSection( &display_info_cs );
    hwnd = impl->hwnd;
    mon = impl->monitor;
    LeaveCriticalSection( &display_info_cs );

    if (hwnd && IsWindow( hwnd ))
    {
        HMONITOR h = MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST );
        if (h) return h;
    }
    if (mon) return mon;
    return MonitorFromPoint( pt, MONITOR_DEFAULTTOPRIMARY );
}

static UINT display_info_get_dpi( struct display_info *impl )
{
    HWND hwnd;
    UINT dpi = 0;

    EnterCriticalSection( &display_info_cs );
    hwnd = impl->hwnd;
    LeaveCriticalSection( &display_info_cs );

    if (hwnd && IsWindow( hwnd ))
        dpi = GetDpiForWindow( hwnd );
    if (!dpi)
        dpi = GetDpiForSystem();
    return dpi ? dpi : 96;
}

static void display_info_get_screen_metrics( struct display_info *impl, UINT32 *width,
        UINT32 *height, DWORD *dm_orient, WCHAR *device_name, size_t device_name_len )
{
    HMONITOR hmon = display_info_get_monitor( impl );
    MONITORINFOEXW mi;
    DEVMODEW dm;

    if (device_name && device_name_len) device_name[0] = 0;
    *width = 0;
    *height = 0;
    *dm_orient = DMDO_DEFAULT;

    memset( &mi, 0, sizeof(mi) );
    mi.cbSize = sizeof(mi);
    if (hmon && GetMonitorInfoW( hmon, (MONITORINFO *)&mi ))
    {
        if (device_name && device_name_len)
        {
            wcsncpy( device_name, mi.szDevice, device_name_len - 1 );
            device_name[device_name_len - 1] = 0;
        }
        memset( &dm, 0, sizeof(dm) );
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW( mi.szDevice, ENUM_CURRENT_SETTINGS, &dm )
            && dm.dmPelsWidth > 0 && dm.dmPelsHeight > 0)
        {
            *width = dm.dmPelsWidth;
            *height = dm.dmPelsHeight;
            if (dm.dmFields & DM_DISPLAYORIENTATION)
                *dm_orient = dm.dmDisplayOrientation;
            return;
        }
        if (mi.rcMonitor.right > mi.rcMonitor.left && mi.rcMonitor.bottom > mi.rcMonitor.top)
        {
            *width = (UINT32)(mi.rcMonitor.right - mi.rcMonitor.left);
            *height = (UINT32)(mi.rcMonitor.bottom - mi.rcMonitor.top);
            return;
        }
    }

    *width = (UINT32)GetSystemMetrics( SM_CXSCREEN );
    *height = (UINT32)GetSystemMetrics( SM_CYSCREEN );
}

static void display_info_get_physical_mm( struct display_info *impl, int *horz_mm, int *vert_mm )
{
    WCHAR device[CCHDEVICENAME];
    UINT32 w, h;
    DWORD orient;
    HDC hdc = NULL;
    BOOL created = FALSE;

    *horz_mm = 0;
    *vert_mm = 0;

    display_info_get_screen_metrics( impl, &w, &h, &orient, device, ARRAY_SIZE(device) );
    if (device[0])
    {
        hdc = CreateDCW( L"DISPLAY", device, NULL, NULL );
        created = (hdc != NULL);
    }
    if (!hdc)
        hdc = GetDC( NULL );

    if (hdc)
    {
        *horz_mm = GetDeviceCaps( hdc, HORZSIZE );
        *vert_mm = GetDeviceCaps( hdc, VERTSIZE );
        if (created) DeleteDC( hdc );
        else ReleaseDC( NULL, hdc );
    }
}

static DisplayOrientations compute_current_orientation( UINT32 width, UINT32 height, DWORD dm_orient )
{
    switch (dm_orient)
    {
    case DMDO_90:  return DisplayOrientations_Portrait;
    case DMDO_180: return DisplayOrientations_LandscapeFlipped;
    case DMDO_270: return DisplayOrientations_PortraitFlipped;
    case DMDO_DEFAULT:
    default:
        return (height > width) ? DisplayOrientations_Portrait : DisplayOrientations_Landscape;
    }
}

static ResolutionScale dpi_to_resolution_scale( UINT dpi )
{
    static const ResolutionScale scales[] =
    {
        ResolutionScale_Scale100Percent,
        ResolutionScale_Scale120Percent,
        ResolutionScale_Scale125Percent,
        ResolutionScale_Scale140Percent,
        ResolutionScale_Scale150Percent,
        ResolutionScale_Scale160Percent,
        ResolutionScale_Scale175Percent,
        ResolutionScale_Scale180Percent,
        ResolutionScale_Scale200Percent,
        ResolutionScale_Scale225Percent,
        ResolutionScale_Scale250Percent,
        ResolutionScale_Scale300Percent,
        ResolutionScale_Scale350Percent,
        ResolutionScale_Scale400Percent,
        ResolutionScale_Scale450Percent,
        ResolutionScale_Scale500Percent,
    };
    int pct = MulDiv( dpi, 100, 96 );
    ResolutionScale best = scales[0];
    int best_diff = abs( pct - (int)scales[0] );
    size_t i;

    for (i = 1; i < ARRAY_SIZE(scales); i++)
    {
        int diff = abs( pct - (int)scales[i] );
        if (diff < best_diff)
        {
            best_diff = diff;
            best = scales[i];
        }
    }
    return best;
}

static HRESULT WINAPI display_info_QueryInterface( IDisplayInformation *iface, REFIID iid, void **out )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown )
        || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IDisplayInformation ))
    {
        *out = &impl->IDisplayInformation_iface;
        IDisplayInformation_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayInformation2 ))
    {
        *out = &impl->IDisplayInformation2_iface;
        IDisplayInformation2_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayInformation3 ))
    {
        *out = &impl->IDisplayInformation3_iface;
        IDisplayInformation3_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayInformation4 ))
    {
        *out = &impl->IDisplayInformation4_iface;
        IDisplayInformation4_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayInformation5 ))
    {
        *out = &impl->IDisplayInformation5_iface;
        IDisplayInformation5_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IWeakReferenceSource ))
    {
        *out = &impl->IWeakReferenceSource_iface;
        IWeakReferenceSource_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI display_info_AddRef( IDisplayInformation *iface )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

struct display_info_weak_ref
{
    IWeakReference IWeakReference_iface;
    LONG ref;
    struct display_info *target;
};

static inline struct display_info_weak_ref *impl_from_IWeakReference( IWeakReference *iface )
{
    return CONTAINING_RECORD( iface, struct display_info_weak_ref, IWeakReference_iface );
}

static HRESULT WINAPI display_info_wr_QueryInterface( IWeakReference *iface, REFIID iid, void **out )
{
    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IWeakReference ) || IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = iface;
        IWeakReference_AddRef( iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI display_info_wr_AddRef( IWeakReference *iface )
{
    return InterlockedIncrement( &impl_from_IWeakReference( iface )->ref );
}

static ULONG WINAPI display_info_wr_Release( IWeakReference *iface )
{
    struct display_info_weak_ref *wr = impl_from_IWeakReference( iface );
    ULONG ref = InterlockedDecrement( &wr->ref );
    if (!ref) free( wr );
    return ref;
}

static HRESULT WINAPI display_info_wr_Resolve( IWeakReference *iface, REFIID iid, IInspectable **out )
{
    struct display_info_weak_ref *wr = impl_from_IWeakReference( iface );
    struct display_info *target;
    HRESULT hr = S_OK;
    if (!out) return E_POINTER;
    *out = NULL;
    EnterCriticalSection( &display_info_cs );
    target = wr->target;
    if (target && InterlockedIncrement( &target->ref ) > 1)
    {
        LeaveCriticalSection( &display_info_cs );
        hr = IDisplayInformation_QueryInterface( &target->IDisplayInformation_iface, iid, (void **)out );
        IDisplayInformation_Release( &target->IDisplayInformation_iface );
        return hr;
    }
    if (target) InterlockedDecrement( &target->ref );
    LeaveCriticalSection( &display_info_cs );
    return S_OK;
}

static const IWeakReferenceVtbl display_info_wr_vtbl =
{
    display_info_wr_QueryInterface,
    display_info_wr_AddRef,
    display_info_wr_Release,
    display_info_wr_Resolve,
};

static inline struct display_info *impl_from_IWeakReferenceSource( IWeakReferenceSource *iface )
{
    return CONTAINING_RECORD( iface, struct display_info, IWeakReferenceSource_iface );
}

static ULONG WINAPI display_info_Release( IDisplayInformation *iface );

static HRESULT WINAPI display_info_wrs_QueryInterface( IWeakReferenceSource *iface, REFIID iid, void **out )
{
    return display_info_QueryInterface( &impl_from_IWeakReferenceSource( iface )->IDisplayInformation_iface, iid, out );
}

static ULONG WINAPI display_info_wrs_AddRef( IWeakReferenceSource *iface )
{
    return display_info_AddRef( &impl_from_IWeakReferenceSource( iface )->IDisplayInformation_iface );
}

static ULONG WINAPI display_info_wrs_Release( IWeakReferenceSource *iface )
{
    return display_info_Release( &impl_from_IWeakReferenceSource( iface )->IDisplayInformation_iface );
}

static HRESULT WINAPI display_info_wrs_GetWeakReference( IWeakReferenceSource *iface, IWeakReference **out )
{
    struct display_info *impl = impl_from_IWeakReferenceSource( iface );
    struct display_info_weak_ref *wr;
    if (!out) return E_POINTER;
    EnterCriticalSection( &display_info_cs );
    if (!impl->weak_ref)
    {
        wr = calloc( 1, sizeof(*wr) );
        if (!wr)
        {
            LeaveCriticalSection( &display_info_cs );
            *out = NULL;
            return E_OUTOFMEMORY;
        }
        wr->IWeakReference_iface.lpVtbl = &display_info_wr_vtbl;
        wr->ref = 1;
        wr->target = impl;
        impl->weak_ref = wr;
    }
    *out = &impl->weak_ref->IWeakReference_iface;
    IWeakReference_AddRef( *out );
    LeaveCriticalSection( &display_info_cs );
    return S_OK;
}

static const IWeakReferenceSourceVtbl display_info_wrs_vtbl =
{
    display_info_wrs_QueryInterface,
    display_info_wrs_AddRef,
    display_info_wrs_Release,
    display_info_wrs_GetWeakReference,
};

static ULONG WINAPI display_info_Release( IDisplayInformation *iface )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        struct display_info_weak_ref *wr;
        EnterCriticalSection( &display_info_cs );
        wr = impl->weak_ref;
        impl->weak_ref = NULL;
        if (wr) wr->target = NULL;
        LeaveCriticalSection( &display_info_cs );
        if (wr) IWeakReference_Release( &wr->IWeakReference_iface );

        clear_display_handlers( &impl->orientation_handlers );
        clear_display_handlers( &impl->dpi_handlers );
        clear_display_handlers( &impl->stereo_handlers );
        clear_display_handlers( &impl->color_profile_handlers );
        clear_display_handlers( &impl->advanced_color_handlers );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI display_info_GetIids( IDisplayInformation *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_IDisplayInformation,
        IID_IDisplayInformation2,
        IID_IDisplayInformation3,
        IID_IDisplayInformation4,
        IID_IDisplayInformation5,
    };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI display_info_GetRuntimeClassName( IDisplayInformation *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    return WindowsCreateString( RuntimeClass_Windows_Graphics_Display_DisplayInformation,
                                wcslen( RuntimeClass_Windows_Graphics_Display_DisplayInformation ),
                                class_name );
}

static HRESULT WINAPI display_info_GetTrustLevel( IDisplayInformation *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI display_info_get_CurrentOrientation( IDisplayInformation *iface,
        DisplayOrientations *value )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    UINT32 w, h;
    DWORD orient;

    if (!value) return E_POINTER;
    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    *value = compute_current_orientation( w, h, orient );
    return S_OK;
}

static HRESULT WINAPI display_info_get_NativeOrientation( IDisplayInformation *iface,
        DisplayOrientations *value )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    UINT32 w, h, nat_w, nat_h;
    DWORD orient;

    if (!value) return E_POINTER;
    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    if (orient == DMDO_90 || orient == DMDO_270)
    {
        nat_w = h;
        nat_h = w;
    }
    else
    {
        nat_w = w;
        nat_h = h;
    }
    *value = (nat_w >= nat_h) ? DisplayOrientations_Landscape : DisplayOrientations_Portrait;
    return S_OK;
}

static HRESULT WINAPI display_info_add_OrientationChanged( IDisplayInformation *iface,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return add_display_handler( &impl->orientation_handlers, handler, token );
}

static HRESULT WINAPI display_info_remove_OrientationChanged( IDisplayInformation *iface,
        EventRegistrationToken token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return remove_display_handler( &impl->orientation_handlers, token );
}

static HRESULT WINAPI display_info_get_ResolutionScale( IDisplayInformation *iface,
        ResolutionScale *value )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    if (!value) return E_POINTER;
    *value = dpi_to_resolution_scale( display_info_get_dpi( impl ) );
    return S_OK;
}

static HRESULT WINAPI display_info_get_LogicalDpi( IDisplayInformation *iface, FLOAT *value )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    if (!value) return E_POINTER;
    *value = (FLOAT)display_info_get_dpi( impl );
    return S_OK;
}

static HRESULT WINAPI display_info_get_RawDpiX( IDisplayInformation *iface, FLOAT *value )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    UINT32 w, h;
    DWORD orient;
    int horz_mm, vert_mm;

    if (!value) return E_POINTER;
    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    display_info_get_physical_mm( impl, &horz_mm, &vert_mm );
    if (horz_mm > 0 && w > 0)
        *value = (FLOAT)w / ((FLOAT)horz_mm / 25.4f);
    else
        *value = 0.0f;
    return S_OK;
}

static HRESULT WINAPI display_info_get_RawDpiY( IDisplayInformation *iface, FLOAT *value )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    UINT32 w, h;
    DWORD orient;
    int horz_mm, vert_mm;

    if (!value) return E_POINTER;
    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    display_info_get_physical_mm( impl, &horz_mm, &vert_mm );
    if (vert_mm > 0 && h > 0)
        *value = (FLOAT)h / ((FLOAT)vert_mm / 25.4f);
    else
        *value = 0.0f;
    return S_OK;
}

static HRESULT WINAPI display_info_add_DpiChanged( IDisplayInformation *iface,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return add_display_handler( &impl->dpi_handlers, handler, token );
}

static HRESULT WINAPI display_info_remove_DpiChanged( IDisplayInformation *iface,
        EventRegistrationToken token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return remove_display_handler( &impl->dpi_handlers, token );
}

static HRESULT WINAPI display_info_get_StereoEnabled( IDisplayInformation *iface, boolean *value )
{
    if (!value) return E_POINTER;
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI display_info_add_StereoEnabledChanged( IDisplayInformation *iface,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return add_display_handler( &impl->stereo_handlers, handler, token );
}

static HRESULT WINAPI display_info_remove_StereoEnabledChanged( IDisplayInformation *iface,
        EventRegistrationToken token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return remove_display_handler( &impl->stereo_handlers, token );
}

static HRESULT WINAPI display_info_GetColorProfileAsync( IDisplayInformation *iface,
        IAsyncOperation_IRandomAccessStream **async_info )
{
    return create_completed_color_profile_async( async_info );
}

static HRESULT WINAPI display_info_add_ColorProfileChanged( IDisplayInformation *iface,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return add_display_handler( &impl->color_profile_handlers, handler, token );
}

static HRESULT WINAPI display_info_remove_ColorProfileChanged( IDisplayInformation *iface,
        EventRegistrationToken token )
{
    struct display_info *impl = impl_from_IDisplayInformation( iface );
    return remove_display_handler( &impl->color_profile_handlers, token );
}

static const struct IDisplayInformationVtbl display_info_vtbl =
{
    display_info_QueryInterface,
    display_info_AddRef,
    display_info_Release,
    display_info_GetIids,
    display_info_GetRuntimeClassName,
    display_info_GetTrustLevel,
    display_info_get_CurrentOrientation,
    display_info_get_NativeOrientation,
    display_info_add_OrientationChanged,
    display_info_remove_OrientationChanged,
    display_info_get_ResolutionScale,
    display_info_get_LogicalDpi,
    display_info_get_RawDpiX,
    display_info_get_RawDpiY,
    display_info_add_DpiChanged,
    display_info_remove_DpiChanged,
    display_info_get_StereoEnabled,
    display_info_add_StereoEnabledChanged,
    display_info_remove_StereoEnabledChanged,
    display_info_GetColorProfileAsync,
    display_info_add_ColorProfileChanged,
    display_info_remove_ColorProfileChanged,
};

DEFINE_IINSPECTABLE( display_info2, IDisplayInformation2, struct display_info, IDisplayInformation_iface )

static HRESULT WINAPI display_info2_get_RawPixelsPerViewPixel( IDisplayInformation2 *iface, DOUBLE *value )
{
    struct display_info *impl = impl_from_IDisplayInformation2( iface );
    if (!value) return E_POINTER;
    *value = (DOUBLE)display_info_get_dpi( impl ) / 96.0;
    return S_OK;
}

static const struct IDisplayInformation2Vtbl display_info2_vtbl =
{
    display_info2_QueryInterface,
    display_info2_AddRef,
    display_info2_Release,
    display_info2_GetIids,
    display_info2_GetRuntimeClassName,
    display_info2_GetTrustLevel,
    display_info2_get_RawPixelsPerViewPixel,
};

DEFINE_IINSPECTABLE( display_info3, IDisplayInformation3, struct display_info, IDisplayInformation_iface )

static HRESULT WINAPI display_info3_get_DiagonalSizeInInches( IDisplayInformation3 *iface,
        IReference_DOUBLE **value )
{
    struct display_info *impl = impl_from_IDisplayInformation3( iface );
    int horz_mm, vert_mm;

    if (!value) return E_POINTER;
    *value = NULL;

    display_info_get_physical_mm( impl, &horz_mm, &vert_mm );
    if (horz_mm > 0 && vert_mm > 0)
    {
        double diag = sqrt( (double)horz_mm * horz_mm + (double)vert_mm * vert_mm ) / 25.4;
        return create_double_reference( diag, value );
    }
    return S_OK;
}

static const struct IDisplayInformation3Vtbl display_info3_vtbl =
{
    display_info3_QueryInterface,
    display_info3_AddRef,
    display_info3_Release,
    display_info3_GetIids,
    display_info3_GetRuntimeClassName,
    display_info3_GetTrustLevel,
    display_info3_get_DiagonalSizeInInches,
};

DEFINE_IINSPECTABLE( display_info4, IDisplayInformation4, struct display_info, IDisplayInformation_iface )

static HRESULT WINAPI display_info4_get_ScreenWidthInRawPixels( IDisplayInformation4 *iface, UINT32 *value )
{
    struct display_info *impl = impl_from_IDisplayInformation4( iface );
    UINT32 w, h;
    DWORD orient;

    if (!value) return E_POINTER;
    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    *value = w;
    return S_OK;
}

static HRESULT WINAPI display_info4_get_ScreenHeightInRawPixels( IDisplayInformation4 *iface, UINT32 *value )
{
    struct display_info *impl = impl_from_IDisplayInformation4( iface );
    UINT32 w, h;
    DWORD orient;

    if (!value) return E_POINTER;
    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    *value = h;
    return S_OK;
}

static const struct IDisplayInformation4Vtbl display_info4_vtbl =
{
    display_info4_QueryInterface,
    display_info4_AddRef,
    display_info4_Release,
    display_info4_GetIids,
    display_info4_GetRuntimeClassName,
    display_info4_GetTrustLevel,
    display_info4_get_ScreenWidthInRawPixels,
    display_info4_get_ScreenHeightInRawPixels,
};

DEFINE_IINSPECTABLE( display_info5, IDisplayInformation5, struct display_info, IDisplayInformation_iface )

static HRESULT WINAPI display_info5_GetAdvancedColorInfo( IDisplayInformation5 *iface,
        IAdvancedColorInfo **value )
{
    return create_advanced_color_info( value );
}

static HRESULT WINAPI display_info5_add_AdvancedColorInfoChanged( IDisplayInformation5 *iface,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    struct display_info *impl = impl_from_IDisplayInformation5( iface );
    return add_display_handler( &impl->advanced_color_handlers, handler, token );
}

static HRESULT WINAPI display_info5_remove_AdvancedColorInfoChanged( IDisplayInformation5 *iface,
        EventRegistrationToken token )
{
    struct display_info *impl = impl_from_IDisplayInformation5( iface );
    return remove_display_handler( &impl->advanced_color_handlers, token );
}

static const struct IDisplayInformation5Vtbl display_info5_vtbl =
{
    display_info5_QueryInterface,
    display_info5_AddRef,
    display_info5_Release,
    display_info5_GetIids,
    display_info5_GetRuntimeClassName,
    display_info5_GetTrustLevel,
    display_info5_GetAdvancedColorInfo,
    display_info5_add_AdvancedColorInfoChanged,
    display_info5_remove_AdvancedColorInfoChanged,
};

static inline struct display_info *display_info_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct display_info, IAgileObject_iface );
}

static HRESULT WINAPI display_info_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct display_info *impl = display_info_from_IAgileObject( iface );
    return IDisplayInformation_QueryInterface( &impl->IDisplayInformation_iface, iid, out );
}

static ULONG WINAPI display_info_agile_AddRef( IAgileObject *iface )
{
    struct display_info *impl = display_info_from_IAgileObject( iface );
    return IDisplayInformation_AddRef( &impl->IDisplayInformation_iface );
}

static ULONG WINAPI display_info_agile_Release( IAgileObject *iface )
{
    struct display_info *impl = display_info_from_IAgileObject( iface );
    return IDisplayInformation_Release( &impl->IDisplayInformation_iface );
}

static const struct IAgileObjectVtbl display_info_agile_vtbl =
{
    display_info_agile_QueryInterface,
    display_info_agile_AddRef,
    display_info_agile_Release,
};

static LRESULT CALLBACK display_info_subclass_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    struct display_info *impl = NULL;
    WNDPROC orig = NULL;
    LRESULT res;

    EnterCriticalSection( &display_info_cs );
    impl = (struct display_info *)GetPropW( hwnd, prop_display_info_obj );
    orig = (WNDPROC)GetPropW( hwnd, prop_display_info_orig_proc );
    if (msg == WM_NCDESTROY)
    {
        RemovePropW( hwnd, prop_display_info_obj );
        RemovePropW( hwnd, prop_display_info_orig_proc );
        if (impl) impl->hwnd = NULL;
    }
    else if (impl)
    {
        IDisplayInformation_AddRef( &impl->IDisplayInformation_iface );
    }
    LeaveCriticalSection( &display_info_cs );

    res = orig ? CallWindowProcW( orig, hwnd, msg, wparam, lparam )
               : DefWindowProcW( hwnd, msg, wparam, lparam );

    if (msg == WM_DPICHANGED && impl)
    {
        invoke_display_handlers( &impl->dpi_handlers, &impl->IDisplayInformation_iface );
    }
    else if (msg == WM_DISPLAYCHANGE && impl)
    {
        DisplayOrientations cur = DisplayOrientations_None;
        if (SUCCEEDED( display_info_get_CurrentOrientation( &impl->IDisplayInformation_iface, &cur ) ))
        {
            BOOL orient_changed = FALSE;
            EnterCriticalSection( &display_info_cs );
            if (cur != impl->last_orientation)
            {
                impl->last_orientation = cur;
                orient_changed = TRUE;
            }
            LeaveCriticalSection( &display_info_cs );
            if (orient_changed)
                invoke_display_handlers( &impl->orientation_handlers, &impl->IDisplayInformation_iface );
        }
        invoke_display_handlers( &contents_invalidated_handlers, NULL );
    }

    if (impl)
        IDisplayInformation_Release( &impl->IDisplayInformation_iface );

    return res;
}

static struct display_info *create_display_info_obj( HWND hwnd, HMONITOR monitor )
{
    struct display_info *impl;
    UINT32 w, h;
    DWORD orient;

    if (!(impl = calloc( 1, sizeof(*impl) ))) return NULL;
    impl->IDisplayInformation_iface.lpVtbl = &display_info_vtbl;
    impl->IDisplayInformation2_iface.lpVtbl = &display_info2_vtbl;
    impl->IDisplayInformation3_iface.lpVtbl = &display_info3_vtbl;
    impl->IDisplayInformation4_iface.lpVtbl = &display_info4_vtbl;
    impl->IDisplayInformation5_iface.lpVtbl = &display_info5_vtbl;
    impl->IAgileObject_iface.lpVtbl = &display_info_agile_vtbl;
    impl->IWeakReferenceSource_iface.lpVtbl = &display_info_wrs_vtbl;
    impl->ref = 1;
    impl->hwnd = hwnd;
    impl->monitor = monitor;
    list_init( &impl->orientation_handlers );
    list_init( &impl->dpi_handlers );
    list_init( &impl->stereo_handlers );
    list_init( &impl->color_profile_handlers );
    list_init( &impl->advanced_color_handlers );

    display_info_get_screen_metrics( impl, &w, &h, &orient, NULL, 0 );
    impl->last_orientation = compute_current_orientation( w, h, orient );
    return impl;
}

static HRESULT display_info_get_for_window( HWND window, REFIID riid, void **display_info )
{
    struct display_info *impl = NULL;
    HRESULT hr;

    if (!display_info) return E_POINTER;
    *display_info = NULL;
    if (!window || !IsWindow( window ) || !riid) return E_INVALIDARG;

    EnterCriticalSection( &display_info_cs );
    impl = (struct display_info *)GetPropW( window, prop_display_info_obj );
    if (impl)
    {
        IDisplayInformation_AddRef( &impl->IDisplayInformation_iface );
        LeaveCriticalSection( &display_info_cs );
    }
    else
    {
        WNDPROC orig;
        impl = create_display_info_obj( window, NULL );
        if (!impl)
        {
            LeaveCriticalSection( &display_info_cs );
            return E_OUTOFMEMORY;
        }
        /* Window property holds 1 ref released in WM_NCDESTROY; caller gets 1 ref. */
        IDisplayInformation_AddRef( &impl->IDisplayInformation_iface );
        SetPropW( window, prop_display_info_obj, (HANDLE)impl );
        if (!GetPropW( window, prop_display_info_orig_proc ))
        {
            orig = (WNDPROC)SetWindowLongPtrW( window, GWLP_WNDPROC,
                                               (LONG_PTR)display_info_subclass_proc );
            if (!orig)
            {
                RemovePropW( window, prop_display_info_obj );
                LeaveCriticalSection( &display_info_cs );
                IDisplayInformation_Release( &impl->IDisplayInformation_iface );
                IDisplayInformation_Release( &impl->IDisplayInformation_iface );
                return E_FAIL;
            }
            SetPropW( window, prop_display_info_orig_proc, (HANDLE)orig );
        }
        LeaveCriticalSection( &display_info_cs );
    }

    hr = IDisplayInformation_QueryInterface( &impl->IDisplayInformation_iface, riid, display_info );
    IDisplayInformation_Release( &impl->IDisplayInformation_iface );
    return hr;
}

/* ============================================================================
 * Windows.Graphics.Display.DisplayInformation Activation Factory
 * ============================================================================ */

struct display_info_statics
{
    IActivationFactory IActivationFactory_iface;
    IDisplayInformationStatics IDisplayInformationStatics_iface;
    IDisplayInformationStaticsInterop IDisplayInformationStaticsInterop_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
};

static inline struct display_info_statics *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct display_info_statics, IActivationFactory_iface );
}

static HRESULT WINAPI factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct display_info_statics *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (!out) return E_POINTER;

    if (IsEqualGUID( iid, &IID_IUnknown )
        || IsEqualGUID( iid, &IID_IInspectable )
        || IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayInformationStatics ))
    {
        *out = &impl->IDisplayInformationStatics_iface;
        IDisplayInformationStatics_AddRef( *out );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayInformationStaticsInterop ))
    {
        *out = &impl->IDisplayInformationStaticsInterop_iface;
        IDisplayInformationStaticsInterop_AddRef( &impl->IDisplayInformationStaticsInterop_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( *out );
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI factory_AddRef( IActivationFactory *iface )
{
    struct display_info_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI factory_Release( IActivationFactory *iface )
{
    struct display_info_statics *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] =
    {
        IID_IActivationFactory,
        IID_IDisplayInformationStatics,
        IID_IDisplayInformationStaticsInterop,
    };

    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    *class_name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (!instance) return E_POINTER;
    *instance = NULL;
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

DEFINE_IINSPECTABLE( display_info_statics, IDisplayInformationStatics, struct display_info_statics,
                     IActivationFactory_iface )

static HRESULT WINAPI display_info_statics_GetForCurrentView( IDisplayInformationStatics *iface,
        IDisplayInformation **current )
{
    HSTRING cw_class = NULL;
    ICoreWindowStatic *cw_static = NULL;
    ICoreWindow *cw = NULL;
    ICoreWindowInterop *interop = NULL;
    HWND hwnd = NULL;
    HRESULT hr;

    TRACE( "iface %p, current %p.\n", iface, current );

    if (!current) return E_POINTER;
    *current = NULL;

    hr = WindowsCreateString( RuntimeClass_Windows_UI_Core_CoreWindow,
                              wcslen( RuntimeClass_Windows_UI_Core_CoreWindow ), &cw_class );
    if (FAILED( hr )) return hr;

    hr = RoGetActivationFactory( cw_class, &IID_ICoreWindowStatic, (void **)&cw_static );
    WindowsDeleteString( cw_class );
    if (FAILED( hr )) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    hr = ICoreWindowStatic_GetForCurrentThread( cw_static, &cw );
    ICoreWindowStatic_Release( cw_static );
    if (FAILED( hr ) || !cw) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    hr = ICoreWindow_QueryInterface( cw, &IID_ICoreWindowInterop, (void **)&interop );
    ICoreWindow_Release( cw );
    if (FAILED( hr )) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    hr = ICoreWindowInterop_get_WindowHandle( interop, &hwnd );
    ICoreWindowInterop_Release( interop );
    if (FAILED( hr ) || !hwnd) return HRESULT_FROM_WIN32( ERROR_NOT_FOUND );

    return display_info_get_for_window( hwnd, &IID_IDisplayInformation, (void **)current );
}

static HRESULT WINAPI display_info_statics_get_AutoRotationPreferences( IDisplayInformationStatics *iface,
        DisplayOrientations *value )
{
    if (!value) return E_POINTER;
    EnterCriticalSection( &display_info_cs );
    *value = auto_rotation_preferences;
    LeaveCriticalSection( &display_info_cs );
    return S_OK;
}

static HRESULT WINAPI display_info_statics_put_AutoRotationPreferences( IDisplayInformationStatics *iface,
        DisplayOrientations value )
{
    EnterCriticalSection( &display_info_cs );
    auto_rotation_preferences = value;
    LeaveCriticalSection( &display_info_cs );
    return S_OK;
}

static HRESULT WINAPI display_info_statics_add_DisplayContentsInvalidated( IDisplayInformationStatics *iface,
        ITypedEventHandler_DisplayInformation_IInspectable *handler, EventRegistrationToken *token )
{
    return add_display_handler( &contents_invalidated_handlers, handler, token );
}

static HRESULT WINAPI display_info_statics_remove_DisplayContentsInvalidated( IDisplayInformationStatics *iface,
        EventRegistrationToken token )
{
    return remove_display_handler( &contents_invalidated_handlers, token );
}

static const struct IDisplayInformationStaticsVtbl display_info_statics_vtbl =
{
    display_info_statics_QueryInterface,
    display_info_statics_AddRef,
    display_info_statics_Release,
    /* IInspectable methods */
    display_info_statics_GetIids,
    display_info_statics_GetRuntimeClassName,
    display_info_statics_GetTrustLevel,
    /* IDisplayInformationStatics methods */
    display_info_statics_GetForCurrentView,
    display_info_statics_get_AutoRotationPreferences,
    display_info_statics_put_AutoRotationPreferences,
    display_info_statics_add_DisplayContentsInvalidated,
    display_info_statics_remove_DisplayContentsInvalidated
};

DEFINE_IINSPECTABLE( display_info_interop, IDisplayInformationStaticsInterop,
                     struct display_info_statics, IActivationFactory_iface )

static HRESULT WINAPI display_info_interop_GetForWindow( IDisplayInformationStaticsInterop *iface,
        HWND window, REFIID riid, void **display_info )
{
    TRACE( "iface %p, window %p, riid %s, display_info %p.\n",
           iface, window, debugstr_guid( riid ), display_info );
    return display_info_get_for_window( window, riid, display_info );
}

static HRESULT WINAPI display_info_interop_GetForMonitor( IDisplayInformationStaticsInterop *iface,
        HMONITOR monitor, REFIID riid, void **display_info )
{
    struct display_info *impl;
    MONITORINFO mi;
    HRESULT hr;

    TRACE( "iface %p, monitor %p, riid %s, display_info %p.\n",
           iface, monitor, debugstr_guid( riid ), display_info );

    if (!display_info) return E_POINTER;
    *display_info = NULL;
    if (!monitor || !riid) return E_INVALIDARG;

    memset( &mi, 0, sizeof(mi) );
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW( monitor, &mi )) return E_INVALIDARG;

    if (!(impl = create_display_info_obj( NULL, monitor ))) return E_OUTOFMEMORY;
    hr = IDisplayInformation_QueryInterface( &impl->IDisplayInformation_iface, riid, display_info );
    IDisplayInformation_Release( &impl->IDisplayInformation_iface );
    return hr;
}

static const struct IDisplayInformationStaticsInteropVtbl display_info_interop_vtbl =
{
    display_info_interop_QueryInterface,
    display_info_interop_AddRef,
    display_info_interop_Release,
    display_info_interop_GetIids,
    display_info_interop_GetRuntimeClassName,
    display_info_interop_GetTrustLevel,
    display_info_interop_GetForWindow,
    display_info_interop_GetForMonitor,
};

static inline struct display_info_statics *statics_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct display_info_statics, IAgileObject_iface );
}

static HRESULT WINAPI statics_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct display_info_statics *impl = statics_from_IAgileObject( iface );
    return IActivationFactory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI statics_agile_AddRef( IAgileObject *iface )
{
    struct display_info_statics *impl = statics_from_IAgileObject( iface );
    return IActivationFactory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI statics_agile_Release( IAgileObject *iface )
{
    struct display_info_statics *impl = statics_from_IAgileObject( iface );
    return IActivationFactory_Release( &impl->IActivationFactory_iface );
}

static const struct IAgileObjectVtbl statics_agile_vtbl =
{
    statics_agile_QueryInterface,
    statics_agile_AddRef,
    statics_agile_Release,
};

static struct display_info_statics display_info_statics =
{
    {&factory_vtbl},
    {&display_info_statics_vtbl},
    {&display_info_interop_vtbl},
    {&statics_agile_vtbl},
    1,
};

static IActivationFactory *display_info_factory = &display_info_statics.IActivationFactory_iface;

/* ============================================================================
 * Windows.Graphics.Display.DisplayProperties (Win8/8.1 static class)
 * ============================================================================ */

struct display_props_statics
{
    IActivationFactory IActivationFactory_iface;
    IDisplayPropertiesStatics IDisplayPropertiesStatics_iface;
    IAgileObject IAgileObject_iface;
    LONG ref;
    LONG64 next_token;
};

static inline struct display_props_statics *dp_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct display_props_statics, IActivationFactory_iface );
}

static inline struct display_props_statics *dp_from_IAgileObject( IAgileObject *iface )
{
    return CONTAINING_RECORD( iface, struct display_props_statics, IAgileObject_iface );
}

static HRESULT WINAPI dp_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct display_props_statics *impl = dp_from_IActivationFactory( iface );

    if (!out) return E_POINTER;
    if (IsEqualGUID( iid, &IID_IUnknown ) || IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
    {
        *out = &impl->IActivationFactory_iface;
        IActivationFactory_AddRef( iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IDisplayPropertiesStatics ))
    {
        *out = &impl->IDisplayPropertiesStatics_iface;
        IDisplayPropertiesStatics_AddRef( &impl->IDisplayPropertiesStatics_iface );
        return S_OK;
    }
    if (IsEqualGUID( iid, &IID_IAgileObject ))
    {
        *out = &impl->IAgileObject_iface;
        IAgileObject_AddRef( &impl->IAgileObject_iface );
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI dp_factory_AddRef( IActivationFactory *iface )
{
    struct display_props_statics *impl = dp_from_IActivationFactory( iface );
    return InterlockedIncrement( &impl->ref );
}

static ULONG WINAPI dp_factory_Release( IActivationFactory *iface )
{
    struct display_props_statics *impl = dp_from_IActivationFactory( iface );
    return InterlockedDecrement( &impl->ref );
}

static HRESULT WINAPI dp_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    const IID supported[] = { IID_IActivationFactory, IID_IDisplayPropertiesStatics };
    if (!iid_count || !iids) return E_INVALIDARG;
    *iid_count = ARRAY_SIZE(supported);
    if (!(*iids = CoTaskMemAlloc( sizeof(supported) ))) return E_OUTOFMEMORY;
    memcpy( *iids, supported, sizeof(supported) );
    return S_OK;
}

static HRESULT WINAPI dp_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    if (!class_name) return E_INVALIDARG;
    *class_name = NULL;
    return E_ILLEGAL_METHOD_CALL;
}

static HRESULT WINAPI dp_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    if (!trust_level) return E_INVALIDARG;
    *trust_level = BaseTrust;
    return S_OK;
}

static HRESULT WINAPI dp_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    if (!instance) return E_POINTER;
    *instance = NULL;
    return E_NOTIMPL;
}

static const struct IActivationFactoryVtbl dp_factory_vtbl =
{
    dp_factory_QueryInterface,
    dp_factory_AddRef,
    dp_factory_Release,
    dp_factory_GetIids,
    dp_factory_GetRuntimeClassName,
    dp_factory_GetTrustLevel,
    dp_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( dp_statics, IDisplayPropertiesStatics, struct display_props_statics, IActivationFactory_iface )

static IDisplayInformation *dp_try_get_current_info( void )
{
    IDisplayInformation *di = NULL;
    if (SUCCEEDED( display_info_statics_GetForCurrentView( &display_info_statics.IDisplayInformationStatics_iface, &di ) ))
        return di;
    return NULL;
}

static HRESULT WINAPI dp_statics_get_CurrentOrientation( IDisplayPropertiesStatics *iface, DisplayOrientations *value )
{
    IDisplayInformation *di;
    if (!value) return E_POINTER;
    if ((di = dp_try_get_current_info()))
    {
        HRESULT hr = IDisplayInformation_get_CurrentOrientation( di, value );
        IDisplayInformation_Release( di );
        return hr;
    }
    *value = DisplayOrientations_Landscape;
    return S_OK;
}

static HRESULT WINAPI dp_statics_get_NativeOrientation( IDisplayPropertiesStatics *iface, DisplayOrientations *value )
{
    IDisplayInformation *di;
    if (!value) return E_POINTER;
    if ((di = dp_try_get_current_info()))
    {
        HRESULT hr = IDisplayInformation_get_NativeOrientation( di, value );
        IDisplayInformation_Release( di );
        return hr;
    }
    *value = DisplayOrientations_Landscape;
    return S_OK;
}

static HRESULT WINAPI dp_statics_get_AutoRotationPreferences( IDisplayPropertiesStatics *iface, DisplayOrientations *value )
{
    return display_info_statics_get_AutoRotationPreferences( &display_info_statics.IDisplayInformationStatics_iface, value );
}

static HRESULT WINAPI dp_statics_put_AutoRotationPreferences( IDisplayPropertiesStatics *iface, DisplayOrientations value )
{
    return display_info_statics_put_AutoRotationPreferences( &display_info_statics.IDisplayInformationStatics_iface, value );
}

static HRESULT dp_add_event_stub( struct display_props_statics *impl, IDisplayPropertiesEventHandler *handler,
                                  EventRegistrationToken *token )
{
    if (!handler || !token) return E_POINTER;
    token->value = InterlockedIncrement64( &impl->next_token );
    return S_OK;
}

static HRESULT WINAPI dp_statics_add_OrientationChanged( IDisplayPropertiesStatics *iface,
        IDisplayPropertiesEventHandler *handler, EventRegistrationToken *token )
{
    return dp_add_event_stub( impl_from_IDisplayPropertiesStatics( iface ), handler, token );
}

static HRESULT WINAPI dp_statics_remove_OrientationChanged( IDisplayPropertiesStatics *iface, EventRegistrationToken token )
{
    return S_OK;
}

static HRESULT WINAPI dp_statics_get_ResolutionScale( IDisplayPropertiesStatics *iface, ResolutionScale *value )
{
    IDisplayInformation *di;
    if (!value) return E_POINTER;
    if ((di = dp_try_get_current_info()))
    {
        HRESULT hr = IDisplayInformation_get_ResolutionScale( di, value );
        IDisplayInformation_Release( di );
        return hr;
    }
    *value = ResolutionScale_Scale100Percent;
    return S_OK;
}

static HRESULT WINAPI dp_statics_get_LogicalDpi( IDisplayPropertiesStatics *iface, FLOAT *value )
{
    IDisplayInformation *di;
    if (!value) return E_POINTER;
    if ((di = dp_try_get_current_info()))
    {
        HRESULT hr = IDisplayInformation_get_LogicalDpi( di, value );
        IDisplayInformation_Release( di );
        return hr;
    }
    *value = 96.0f;
    return S_OK;
}

static HRESULT WINAPI dp_statics_add_LogicalDpiChanged( IDisplayPropertiesStatics *iface,
        IDisplayPropertiesEventHandler *handler, EventRegistrationToken *token )
{
    return dp_add_event_stub( impl_from_IDisplayPropertiesStatics( iface ), handler, token );
}

static HRESULT WINAPI dp_statics_remove_LogicalDpiChanged( IDisplayPropertiesStatics *iface, EventRegistrationToken token )
{
    return S_OK;
}

static HRESULT WINAPI dp_statics_get_StereoEnabled( IDisplayPropertiesStatics *iface, boolean *value )
{
    IDisplayInformation *di;
    if (!value) return E_POINTER;
    if ((di = dp_try_get_current_info()))
    {
        HRESULT hr = IDisplayInformation_get_StereoEnabled( di, value );
        IDisplayInformation_Release( di );
        return hr;
    }
    *value = FALSE;
    return S_OK;
}

static HRESULT WINAPI dp_statics_add_StereoEnabledChanged( IDisplayPropertiesStatics *iface,
        IDisplayPropertiesEventHandler *handler, EventRegistrationToken *token )
{
    return dp_add_event_stub( impl_from_IDisplayPropertiesStatics( iface ), handler, token );
}

static HRESULT WINAPI dp_statics_remove_StereoEnabledChanged( IDisplayPropertiesStatics *iface, EventRegistrationToken token )
{
    return S_OK;
}

static HRESULT WINAPI dp_statics_GetColorProfileAsync( IDisplayPropertiesStatics *iface,
        IAsyncOperation_IRandomAccessStream **async_info )
{
    IDisplayInformation *di;
    if (!async_info) return E_POINTER;
    *async_info = NULL;
    if ((di = dp_try_get_current_info()))
    {
        HRESULT hr = IDisplayInformation_GetColorProfileAsync( di, async_info );
        IDisplayInformation_Release( di );
        return hr;
    }
    return E_NOTIMPL;
}

static HRESULT WINAPI dp_statics_add_ColorProfileChanged( IDisplayPropertiesStatics *iface,
        IDisplayPropertiesEventHandler *handler, EventRegistrationToken *token )
{
    return dp_add_event_stub( impl_from_IDisplayPropertiesStatics( iface ), handler, token );
}

static HRESULT WINAPI dp_statics_remove_ColorProfileChanged( IDisplayPropertiesStatics *iface, EventRegistrationToken token )
{
    return S_OK;
}

static HRESULT WINAPI dp_statics_add_DisplayContentsInvalidated( IDisplayPropertiesStatics *iface,
        IDisplayPropertiesEventHandler *handler, EventRegistrationToken *token )
{
    return dp_add_event_stub( impl_from_IDisplayPropertiesStatics( iface ), handler, token );
}

static HRESULT WINAPI dp_statics_remove_DisplayContentsInvalidated( IDisplayPropertiesStatics *iface, EventRegistrationToken token )
{
    return S_OK;
}

static const struct IDisplayPropertiesStaticsVtbl dp_statics_vtbl =
{
    dp_statics_QueryInterface,
    dp_statics_AddRef,
    dp_statics_Release,
    dp_statics_GetIids,
    dp_statics_GetRuntimeClassName,
    dp_statics_GetTrustLevel,
    dp_statics_get_CurrentOrientation,
    dp_statics_get_NativeOrientation,
    dp_statics_get_AutoRotationPreferences,
    dp_statics_put_AutoRotationPreferences,
    dp_statics_add_OrientationChanged,
    dp_statics_remove_OrientationChanged,
    dp_statics_get_ResolutionScale,
    dp_statics_get_LogicalDpi,
    dp_statics_add_LogicalDpiChanged,
    dp_statics_remove_LogicalDpiChanged,
    dp_statics_get_StereoEnabled,
    dp_statics_add_StereoEnabledChanged,
    dp_statics_remove_StereoEnabledChanged,
    dp_statics_GetColorProfileAsync,
    dp_statics_add_ColorProfileChanged,
    dp_statics_remove_ColorProfileChanged,
    dp_statics_add_DisplayContentsInvalidated,
    dp_statics_remove_DisplayContentsInvalidated,
};

static HRESULT WINAPI dp_agile_QueryInterface( IAgileObject *iface, REFIID iid, void **out )
{
    struct display_props_statics *impl = dp_from_IAgileObject( iface );
    return IActivationFactory_QueryInterface( &impl->IActivationFactory_iface, iid, out );
}

static ULONG WINAPI dp_agile_AddRef( IAgileObject *iface )
{
    struct display_props_statics *impl = dp_from_IAgileObject( iface );
    return IActivationFactory_AddRef( &impl->IActivationFactory_iface );
}

static ULONG WINAPI dp_agile_Release( IAgileObject *iface )
{
    struct display_props_statics *impl = dp_from_IAgileObject( iface );
    return IActivationFactory_Release( &impl->IActivationFactory_iface );
}

static const struct IAgileObjectVtbl dp_agile_vtbl =
{
    dp_agile_QueryInterface,
    dp_agile_AddRef,
    dp_agile_Release,
};

static struct display_props_statics display_props_statics =
{
    {&dp_factory_vtbl},
    {&dp_statics_vtbl},
    {&dp_agile_vtbl},
    1,
    1,
};

static IActivationFactory *display_props_factory = &display_props_statics.IActivationFactory_iface;

HRESULT WINAPI DllGetClassObject( REFCLSID clsid, REFIID riid, void **out )
{
    FIXME( "clsid %s, riid %s, out %p stub!\n", debugstr_guid( clsid ), debugstr_guid( riid ), out );
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *name = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "classid %s, factory %p.\n", debugstr_hstring( classid ), factory );

    if (!factory) return E_INVALIDARG;
    *factory = NULL;

    if (!wcscmp( name, RuntimeClass_Windows_Graphics_Display_DisplayInformation ))
        IActivationFactory_QueryInterface( display_info_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_Graphics_Display_DisplayProperties ))
        IActivationFactory_QueryInterface( display_props_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_Graphics_Imaging_BitmapDecoder ))
        IActivationFactory_QueryInterface( bitmap_decoder_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_Graphics_Imaging_BitmapEncoder ))
        IActivationFactory_QueryInterface( bitmap_encoder_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_Graphics_Imaging_BitmapTransform ))
        IActivationFactory_QueryInterface( bitmap_transform_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_Graphics_Imaging_BitmapPropertySet ))
        IActivationFactory_QueryInterface( bitmap_property_set_factory, &IID_IActivationFactory, (void **)factory );
    else if (!wcscmp( name, RuntimeClass_Windows_Graphics_Imaging_BitmapTypedValue ))
        IActivationFactory_QueryInterface( bitmap_typed_value_factory, &IID_IActivationFactory, (void **)factory );

    return *factory ? S_OK : CLASS_E_CLASSNOTAVAILABLE;
}
