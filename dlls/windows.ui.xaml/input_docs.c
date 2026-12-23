/* WinRT Windows.UI.Xaml.Input & Windows.UI.Xaml.Documents Implementation
 * (Pointer, Input RoutedEventArgs, FocusManager, KeyboardAccelerator,
 *  XamlUICommand, StandardUICommand, TextElement, Inline, Run, Span,
 *  Bold, Italic, Underline, LineBreak, Hyperlink, Block, Paragraph, TextPointer)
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

#include "media_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * Collections: KeyboardAccelerator, Inline, Block, TextRange
 * ============================================================================ */
DEFINE_XAML_COM_VECTOR( kavec, IKeyboardAccelerator, IVector_KeyboardAccelerator, IVectorView_KeyboardAccelerator,
                        IIterable_KeyboardAccelerator, IIterator_KeyboardAccelerator,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Input.KeyboardAccelerator>" )

DEFINE_XAML_COM_VECTOR( inlcol, IInline, IVector_Inline, IVectorView_Inline,
                        IIterable_Inline, IIterator_Inline,
                        RuntimeClass_Windows_UI_Xaml_Documents_InlineCollection )

DEFINE_XAML_COM_VECTOR( blkcol, IBlock, IVector_Block, IVectorView_Block,
                        IIterable_Block, IIterator_Block,
                        RuntimeClass_Windows_UI_Xaml_Documents_BlockCollection )

static inline BOOL text_range_eq( TextRange a, TextRange b )
{ return a.StartIndex == b.StartIndex && a.Length == b.Length; }

DEFINE_XAML_VAL_VECTOR( trvec, TextRange, IVector_TextRange, IVectorView_TextRange,
                        IIterable_TextRange, IIterator_TextRange, text_range_eq,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Documents.TextRange>" )

DEFINE_XAML_COM_VECTOR( thvec, ITextHighlighter, IVector_TextHighlighter, IVectorView_TextHighlighter,
                        IIterable_TextHighlighter, IIterator_TextHighlighter,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.Documents.TextHighlighter>" )

static void inline_set_owner_recursive( IInline *inl, struct xaml_uielement *owner );
static void block_set_owner_recursive( IBlock *blk, struct xaml_uielement *owner );
HRESULT xaml_inline_collection_create_owned( struct xaml_uielement *owner, IVector_Inline **out );
void xaml_inline_collection_set_owner( IVector_Inline *col, struct xaml_uielement *owner );
HRESULT xaml_block_collection_create_owned( struct xaml_uielement *owner, IVector_Block **out );
void xaml_block_collection_set_owner( IVector_Block *col, struct xaml_uielement *owner );

struct inlcol_owned_vec
{
    struct inlcol_vec base;
    struct xaml_uielement *owner;
};

static inline struct inlcol_owned_vec *inlcol_owned_from_vec( IVector_Inline *i )
{ return CONTAINING_RECORD( inlcol_from_vec( i ), struct inlcol_owned_vec, base ); }

static HRESULT WINAPI inlcol_owned_SetAt( IVector_Inline *i, UINT32 idx, IInline *val )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    HRESULT hr;
    if (idx < ov->base.count && ov->base.items[idx])
        inline_set_owner_recursive( ov->base.items[idx], NULL );
    hr = inlcol_vec_SetAt( i, idx, val );
    if (SUCCEEDED(hr))
    {
        if (val) inline_set_owner_recursive( val, ov->owner );
        if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    }
    return hr;
}

static HRESULT WINAPI inlcol_owned_InsertAt( IVector_Inline *i, UINT32 idx, IInline *val )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    HRESULT hr = inlcol_vec_InsertAt( i, idx, val );
    if (SUCCEEDED(hr))
    {
        if (val) inline_set_owner_recursive( val, ov->owner );
        if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    }
    return hr;
}

static HRESULT WINAPI inlcol_owned_RemoveAt( IVector_Inline *i, UINT32 idx )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    HRESULT hr;
    if (idx < ov->base.count && ov->base.items[idx])
        inline_set_owner_recursive( ov->base.items[idx], NULL );
    hr = inlcol_vec_RemoveAt( i, idx );
    if (SUCCEEDED(hr) && ov->owner)
        xaml_uielement_invalidate_measure( ov->owner );
    return hr;
}

static HRESULT WINAPI inlcol_owned_Append( IVector_Inline *i, IInline *val )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    HRESULT hr = inlcol_vec_Append( i, val );
    if (SUCCEEDED(hr))
    {
        if (val) inline_set_owner_recursive( val, ov->owner );
        if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    }
    return hr;
}

static HRESULT WINAPI inlcol_owned_RemoveAtEnd( IVector_Inline *i )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    HRESULT hr;
    if (ov->base.count > 0 && ov->base.items[ov->base.count - 1])
        inline_set_owner_recursive( ov->base.items[ov->base.count - 1], NULL );
    hr = inlcol_vec_RemoveAtEnd( i );
    if (SUCCEEDED(hr) && ov->owner)
        xaml_uielement_invalidate_measure( ov->owner );
    return hr;
}

static HRESULT WINAPI inlcol_owned_Clear( IVector_Inline *i )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    UINT32 k;
    HRESULT hr;
    for (k = 0; k < ov->base.count; k++)
        if (ov->base.items[k]) inline_set_owner_recursive( ov->base.items[k], NULL );
    hr = inlcol_vec_Clear( i );
    if (SUCCEEDED(hr) && ov->owner)
        xaml_uielement_invalidate_measure( ov->owner );
    return hr;
}

static HRESULT WINAPI inlcol_owned_ReplaceAll( IVector_Inline *i, UINT32 count, IInline **vals )
{
    struct inlcol_owned_vec *ov = inlcol_owned_from_vec( i );
    UINT32 k;
    inlcol_owned_Clear( i );
    for (k = 0; k < count; k++)
        inlcol_owned_Append( i, vals[k] );
    if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    return S_OK;
}

static const IVector_InlineVtbl inlcol_owned_vtbl =
{
    inlcol_vec_QI, inlcol_vec_AddRef, inlcol_vec_Release,
    inlcol_vec_GetIids, inlcol_vec_GetRuntimeClassName, inlcol_vec_GetTrustLevel,
    inlcol_vec_GetAt, inlcol_vec_get_Size, inlcol_vec_GetView, inlcol_vec_IndexOf,
    inlcol_owned_SetAt, inlcol_owned_InsertAt, inlcol_owned_RemoveAt,
    inlcol_owned_Append, inlcol_owned_RemoveAtEnd, inlcol_owned_Clear,
    inlcol_vec_GetMany, inlcol_owned_ReplaceAll,
};

HRESULT xaml_inline_collection_create_owned( struct xaml_uielement *owner, IVector_Inline **out )
{
    struct inlcol_owned_vec *ov;
    (void)inlcol_create;
    if (!out) return E_POINTER;
    ov = calloc( 1, sizeof(*ov) );
    if (!ov) return E_OUTOFMEMORY;
    ov->base.IVector_iface.lpVtbl = &inlcol_owned_vtbl;
    ov->base.IVectorView_iface.lpVtbl = &inlcol_view_vtbl;
    ov->base.IIterable_iface.lpVtbl = &inlcol_iter_vtbl;
    ov->base.IWeakReferenceSource_iface.lpVtbl = &inlcol_wrs_vtbl;
    ov->base.ref = 1;
    ov->owner = owner;
    *out = &ov->base.IVector_iface;
    return S_OK;
}

void xaml_inline_collection_set_owner( IVector_Inline *col, struct xaml_uielement *owner )
{
    struct inlcol_owned_vec *ov;
    UINT32 k;
    if (!col || col->lpVtbl != &inlcol_owned_vtbl) return;
    ov = inlcol_owned_from_vec( col );
    ov->owner = owner;
    for (k = 0; k < ov->base.count; k++)
        if (ov->base.items[k]) inline_set_owner_recursive( ov->base.items[k], owner );
}

struct blkcol_owned_vec
{
    struct blkcol_vec base;
    struct xaml_uielement *owner;
};

static inline struct blkcol_owned_vec *blkcol_owned_from_vec( IVector_Block *i )
{ return CONTAINING_RECORD( blkcol_from_vec( i ), struct blkcol_owned_vec, base ); }

static HRESULT WINAPI blkcol_owned_SetAt( IVector_Block *i, UINT32 idx, IBlock *val )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    HRESULT hr;
    if (idx < ov->base.count && ov->base.items[idx])
        block_set_owner_recursive( ov->base.items[idx], NULL );
    hr = blkcol_vec_SetAt( i, idx, val );
    if (SUCCEEDED(hr))
    {
        if (val) block_set_owner_recursive( val, ov->owner );
        if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    }
    return hr;
}

static HRESULT WINAPI blkcol_owned_InsertAt( IVector_Block *i, UINT32 idx, IBlock *val )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    HRESULT hr = blkcol_vec_InsertAt( i, idx, val );
    if (SUCCEEDED(hr))
    {
        if (val) block_set_owner_recursive( val, ov->owner );
        if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    }
    return hr;
}

static HRESULT WINAPI blkcol_owned_RemoveAt( IVector_Block *i, UINT32 idx )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    HRESULT hr;
    if (idx < ov->base.count && ov->base.items[idx])
        block_set_owner_recursive( ov->base.items[idx], NULL );
    hr = blkcol_vec_RemoveAt( i, idx );
    if (SUCCEEDED(hr) && ov->owner)
        xaml_uielement_invalidate_measure( ov->owner );
    return hr;
}

static HRESULT WINAPI blkcol_owned_Append( IVector_Block *i, IBlock *val )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    HRESULT hr = blkcol_vec_Append( i, val );
    if (SUCCEEDED(hr))
    {
        if (val) block_set_owner_recursive( val, ov->owner );
        if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    }
    return hr;
}

static HRESULT WINAPI blkcol_owned_RemoveAtEnd( IVector_Block *i )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    HRESULT hr;
    if (ov->base.count > 0 && ov->base.items[ov->base.count - 1])
        block_set_owner_recursive( ov->base.items[ov->base.count - 1], NULL );
    hr = blkcol_vec_RemoveAtEnd( i );
    if (SUCCEEDED(hr) && ov->owner)
        xaml_uielement_invalidate_measure( ov->owner );
    return hr;
}

static HRESULT WINAPI blkcol_owned_Clear( IVector_Block *i )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    UINT32 k;
    HRESULT hr;
    for (k = 0; k < ov->base.count; k++)
        if (ov->base.items[k]) block_set_owner_recursive( ov->base.items[k], NULL );
    hr = blkcol_vec_Clear( i );
    if (SUCCEEDED(hr) && ov->owner)
        xaml_uielement_invalidate_measure( ov->owner );
    return hr;
}

static HRESULT WINAPI blkcol_owned_ReplaceAll( IVector_Block *i, UINT32 count, IBlock **vals )
{
    struct blkcol_owned_vec *ov = blkcol_owned_from_vec( i );
    UINT32 k;
    blkcol_owned_Clear( i );
    for (k = 0; k < count; k++)
        blkcol_owned_Append( i, vals[k] );
    if (ov->owner) xaml_uielement_invalidate_measure( ov->owner );
    return S_OK;
}

static const IVector_BlockVtbl blkcol_owned_vtbl =
{
    blkcol_vec_QI, blkcol_vec_AddRef, blkcol_vec_Release,
    blkcol_vec_GetIids, blkcol_vec_GetRuntimeClassName, blkcol_vec_GetTrustLevel,
    blkcol_vec_GetAt, blkcol_vec_get_Size, blkcol_vec_GetView, blkcol_vec_IndexOf,
    blkcol_owned_SetAt, blkcol_owned_InsertAt, blkcol_owned_RemoveAt,
    blkcol_owned_Append, blkcol_owned_RemoveAtEnd, blkcol_owned_Clear,
    blkcol_vec_GetMany, blkcol_owned_ReplaceAll,
};

HRESULT xaml_block_collection_create_owned( struct xaml_uielement *owner, IVector_Block **out )
{
    struct blkcol_owned_vec *ov;
    (void)blkcol_create;
    if (!out) return E_POINTER;
    ov = calloc( 1, sizeof(*ov) );
    if (!ov) return E_OUTOFMEMORY;
    ov->base.IVector_iface.lpVtbl = &blkcol_owned_vtbl;
    ov->base.IVectorView_iface.lpVtbl = &blkcol_view_vtbl;
    ov->base.IIterable_iface.lpVtbl = &blkcol_iter_vtbl;
    ov->base.IWeakReferenceSource_iface.lpVtbl = &blkcol_wrs_vtbl;
    ov->base.ref = 1;
    ov->owner = owner;
    *out = &ov->base.IVector_iface;
    return S_OK;
}

void xaml_block_collection_set_owner( IVector_Block *col, struct xaml_uielement *owner )
{
    struct blkcol_owned_vec *ov;
    UINT32 k;
    if (!col || col->lpVtbl != &blkcol_owned_vtbl) return;
    ov = blkcol_owned_from_vec( col );
    ov->owner = owner;
    for (k = 0; k < ov->base.count; k++)
        if (ov->base.items[k]) block_set_owner_recursive( ov->base.items[k], owner );
}

HRESULT xaml_keyboard_accelerator_collection_create( IVector_KeyboardAccelerator **out ) { return kavec_create( out ); }
HRESULT xaml_inline_collection_create( IVector_Inline **out ) { return xaml_inline_collection_create_owned( NULL, out ); }
HRESULT xaml_block_collection_create( IVector_Block **out ) { return xaml_block_collection_create_owned( NULL, out ); }
HRESULT xaml_text_highlighter_vector_create( IVector_TextHighlighter **out ) { return thvec_create( out ); }

static HRESULT WINAPI id_af_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}

/* ============================================================================
 * Dependency Properties for Input & Documents
 * ============================================================================ */
static IDependencyProperty *dp_ka_key;
static IDependencyProperty *dp_ka_modifiers;
static IDependencyProperty *dp_ka_is_enabled;
static IDependencyProperty *dp_ka_scope_owner;
static IDependencyProperty *dp_xuc_label;
static IDependencyProperty *dp_xuc_icon_source;
static IDependencyProperty *dp_xuc_kaccels;
static IDependencyProperty *dp_xuc_access_key;
static IDependencyProperty *dp_xuc_description;
static IDependencyProperty *dp_xuc_command;
static IDependencyProperty *dp_suc_kind;

static IDependencyProperty *dp_te_font_size;
static IDependencyProperty *dp_te_font_family;
static IDependencyProperty *dp_te_font_weight;
static IDependencyProperty *dp_te_font_style;
static IDependencyProperty *dp_te_font_stretch;
static IDependencyProperty *dp_te_char_spacing;
static IDependencyProperty *dp_te_foreground;
static IDependencyProperty *dp_te_language;
static IDependencyProperty *dp_te_scale_factor;
static IDependencyProperty *dp_te_allow_focus;
static IDependencyProperty *dp_te_access_key;
static IDependencyProperty *dp_te_exit_display_mode;
static IDependencyProperty *dp_te_text_decorations;
static IDependencyProperty *dp_te_is_ak_scope;
static IDependencyProperty *dp_te_ak_scope_owner;
static IDependencyProperty *dp_te_kt_placement;
static IDependencyProperty *dp_te_kt_hoff;
static IDependencyProperty *dp_te_kt_voff;
static IDependencyProperty *dp_run_flow_direction;
static IDependencyProperty *dp_hl_navigate_uri;
static IDependencyProperty *dp_hl_underline_style;
static IDependencyProperty *dp_hl_xy_left;
static IDependencyProperty *dp_hl_xy_right;
static IDependencyProperty *dp_hl_xy_up;
static IDependencyProperty *dp_hl_xy_down;
static IDependencyProperty *dp_hl_sound_mode;
static IDependencyProperty *dp_hl_focus_state;
static IDependencyProperty *dp_hl_xy_up_strat;
static IDependencyProperty *dp_hl_xy_down_strat;
static IDependencyProperty *dp_hl_xy_left_strat;
static IDependencyProperty *dp_hl_xy_right_strat;
static IDependencyProperty *dp_hl_is_tab_stop;
static IDependencyProperty *dp_hl_tab_index;
static IDependencyProperty *dp_blk_text_align;
static IDependencyProperty *dp_blk_line_height;
static IDependencyProperty *dp_blk_line_stack;
static IDependencyProperty *dp_blk_margin;
static IDependencyProperty *dp_blk_htext_align;
static IDependencyProperty *dp_para_text_indent;

/* ============================================================================
 * Pointer & Input RoutedEventArgs
 * ============================================================================ */
struct xaml_pointer
{
    IPointer IPointer_iface;
    LONG ref;
    UINT32 pointer_id;
    PointerDeviceType device_type;
    boolean is_in_contact;
    boolean is_in_range;
};
static inline struct xaml_pointer *ptr_from_iface( IPointer *i ) { return CONTAINING_RECORD( i, struct xaml_pointer, IPointer_iface ); }
static HRESULT WINAPI ptr_QI( IPointer *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IPointer ))
    { *o = i; InterlockedIncrement( &ptr_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ptr_AddRef( IPointer *i ) { return InterlockedIncrement( &ptr_from_iface( i )->ref ); }
static ULONG WINAPI ptr_Release( IPointer *i )
{ struct xaml_pointer *p = ptr_from_iface( i ); ULONG ref = InterlockedDecrement( &p->ref ); if (!ref) free( p ); return ref; }
static HRESULT WINAPI ptr_GetIids( IPointer *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ptr_GetRuntimeClassName( IPointer *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Input_Pointer, wcslen( RuntimeClass_Windows_UI_Xaml_Input_Pointer ), n ); }
static HRESULT WINAPI ptr_GetTrustLevel( IPointer *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ptr_get_Id( IPointer *i, UINT32 *v ) { *v = ptr_from_iface( i )->pointer_id; return S_OK; }
static HRESULT WINAPI ptr_get_DevType( IPointer *i, PointerDeviceType *v ) { *v = ptr_from_iface( i )->device_type; return S_OK; }
static HRESULT WINAPI ptr_get_InContact( IPointer *i, boolean *v ) { *v = ptr_from_iface( i )->is_in_contact; return S_OK; }
static HRESULT WINAPI ptr_get_InRange( IPointer *i, boolean *v ) { *v = ptr_from_iface( i )->is_in_range; return S_OK; }
static const IPointerVtbl ptr_vtbl =
{ ptr_QI, ptr_AddRef, ptr_Release, ptr_GetIids, ptr_GetRuntimeClassName, ptr_GetTrustLevel, ptr_get_Id, ptr_get_DevType, ptr_get_InContact, ptr_get_InRange };

/* Unified Input RoutedEventArgs struct supporting all input event arg classes */
enum input_args_kind
{
    IAK_POINTER = 1,
    IAK_KEY,
    IAK_TAPPED,
    IAK_DOUBLE_TAPPED,
    IAK_HOLDING,
    IAK_RIGHT_TAPPED,
    IAK_MANIP_STARTING,
    IAK_MANIP_INERTIA,
    IAK_MANIP_STARTED,
    IAK_MANIP_DELTA,
    IAK_MANIP_COMPLETED,
    IAK_CHAR_RECEIVED,
    IAK_CONTEXT_REQUESTED,
    IAK_GETTING_FOCUS,
    IAK_LOSING_FOCUS,
    IAK_NO_FOCUS,
    IAK_FM_GOT_FOCUS,
    IAK_FM_LOST_FOCUS,
    IAK_AK_DISMISSED,
    IAK_AK_REQUESTED,
    IAK_AK_INVOKED,
    IAK_KA_INVOKED,
    IAK_PROCESS_KA,
    IAK_EXEC_REQ,
    IAK_CAN_EXEC_REQ,
    IAK_HYPERLINK_CLICK,
};

struct xaml_input_args
{
    IRoutedEventArgs IRoutedEventArgs_iface;
    IPointerRoutedEventArgs IPointerRoutedEventArgs_iface;
    IPointerRoutedEventArgs2 IPointerRoutedEventArgs2_iface;
    IKeyRoutedEventArgs IKeyRoutedEventArgs_iface;
    IKeyRoutedEventArgs2 IKeyRoutedEventArgs2_iface;
    IKeyRoutedEventArgs3 IKeyRoutedEventArgs3_iface;
    ITappedRoutedEventArgs ITappedRoutedEventArgs_iface;
    IDoubleTappedRoutedEventArgs IDoubleTappedRoutedEventArgs_iface;
    IHoldingRoutedEventArgs IHoldingRoutedEventArgs_iface;
    IRightTappedRoutedEventArgs IRightTappedRoutedEventArgs_iface;
    IManipulationStartingRoutedEventArgs IManipulationStartingRoutedEventArgs_iface;
    IManipulationInertiaStartingRoutedEventArgs IManipulationInertiaStartingRoutedEventArgs_iface;
    IManipulationStartedRoutedEventArgs IManipulationStartedRoutedEventArgs_iface;
    IManipulationDeltaRoutedEventArgs IManipulationDeltaRoutedEventArgs_iface;
    IManipulationCompletedRoutedEventArgs IManipulationCompletedRoutedEventArgs_iface;
    ICharacterReceivedRoutedEventArgs ICharacterReceivedRoutedEventArgs_iface;
    IContextRequestedEventArgs IContextRequestedEventArgs_iface;
    IGettingFocusEventArgs IGettingFocusEventArgs_iface;
    IGettingFocusEventArgs2 IGettingFocusEventArgs2_iface;
    IGettingFocusEventArgs3 IGettingFocusEventArgs3_iface;
    ILosingFocusEventArgs ILosingFocusEventArgs_iface;
    ILosingFocusEventArgs2 ILosingFocusEventArgs2_iface;
    ILosingFocusEventArgs3 ILosingFocusEventArgs3_iface;
    INoFocusCandidateFoundEventArgs INoFocusCandidateFoundEventArgs_iface;
    IFocusManagerGotFocusEventArgs IFocusManagerGotFocusEventArgs_iface;
    IFocusManagerLostFocusEventArgs IFocusManagerLostFocusEventArgs_iface;
    IAccessKeyDisplayDismissedEventArgs IAccessKeyDisplayDismissedEventArgs_iface;
    IAccessKeyDisplayRequestedEventArgs IAccessKeyDisplayRequestedEventArgs_iface;
    IAccessKeyInvokedEventArgs IAccessKeyInvokedEventArgs_iface;
    IKeyboardAcceleratorInvokedEventArgs IKeyboardAcceleratorInvokedEventArgs_iface;
    IProcessKeyboardAcceleratorEventArgs IProcessKeyboardAcceleratorEventArgs_iface;
    IExecuteRequestedEventArgs IExecuteRequestedEventArgs_iface;
    ICanExecuteRequestedEventArgs ICanExecuteRequestedEventArgs_iface;
    IHyperlinkClickEventArgs IHyperlinkClickEventArgs_iface;

    LONG ref;
    enum input_args_kind kind;
    const WCHAR *rclass;
    IInspectable *original_source;
    boolean handled;
    boolean cancel;
    boolean is_generated;
    boolean is_inertial;
    boolean can_execute;
    IPointer *pointer;
    PointerDeviceType device_type;
    VirtualKey key;
    VirtualKey original_key;
    VirtualKeyModifiers modifiers;
    CorePhysicalKeyStatus key_status;
    HSTRING device_id;
    HSTRING pressed_keys;
    WCHAR character;
    Point position;
    ManipulationModes manip_mode;
    IUIElement *container;
    IDependencyObject *old_focused;
    IDependencyObject *new_focused;
    IDependencyObject *element;
    IInspectable *parameter;
    FocusState focus_state;
    FocusNavigationDirection direction;
    FocusInputDeviceKind input_device;
    GUID correlation_id;
};

static inline struct xaml_input_args *ia_from_rea( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_input_args, IRoutedEventArgs_iface ); }

static HRESULT WINAPI ia_QI( IRoutedEventArgs *i, REFIID r, void **o )
{
    struct xaml_input_args *a = ia_from_rea( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &a->IRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
    switch (a->kind)
    {
    case IAK_POINTER:
        if (IsEqualGUID( r, &IID_IPointerRoutedEventArgs )) { *o = &a->IPointerRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_IPointerRoutedEventArgs2 )) { *o = &a->IPointerRoutedEventArgs2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_KEY:
        if (IsEqualGUID( r, &IID_IKeyRoutedEventArgs )) { *o = &a->IKeyRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_IKeyRoutedEventArgs2 )) { *o = &a->IKeyRoutedEventArgs2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_IKeyRoutedEventArgs3 )) { *o = &a->IKeyRoutedEventArgs3_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_TAPPED:
        if (IsEqualGUID( r, &IID_ITappedRoutedEventArgs )) { *o = &a->ITappedRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_DOUBLE_TAPPED:
        if (IsEqualGUID( r, &IID_IDoubleTappedRoutedEventArgs )) { *o = &a->IDoubleTappedRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_HOLDING:
        if (IsEqualGUID( r, &IID_IHoldingRoutedEventArgs )) { *o = &a->IHoldingRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_RIGHT_TAPPED:
        if (IsEqualGUID( r, &IID_IRightTappedRoutedEventArgs )) { *o = &a->IRightTappedRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_MANIP_STARTING:
        if (IsEqualGUID( r, &IID_IManipulationStartingRoutedEventArgs )) { *o = &a->IManipulationStartingRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_MANIP_INERTIA:
        if (IsEqualGUID( r, &IID_IManipulationInertiaStartingRoutedEventArgs )) { *o = &a->IManipulationInertiaStartingRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_MANIP_STARTED:
        if (IsEqualGUID( r, &IID_IManipulationStartedRoutedEventArgs )) { *o = &a->IManipulationStartedRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_MANIP_DELTA:
        if (IsEqualGUID( r, &IID_IManipulationDeltaRoutedEventArgs )) { *o = &a->IManipulationDeltaRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_MANIP_COMPLETED:
        if (IsEqualGUID( r, &IID_IManipulationCompletedRoutedEventArgs )) { *o = &a->IManipulationCompletedRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_CHAR_RECEIVED:
        if (IsEqualGUID( r, &IID_ICharacterReceivedRoutedEventArgs )) { *o = &a->ICharacterReceivedRoutedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_CONTEXT_REQUESTED:
        if (IsEqualGUID( r, &IID_IContextRequestedEventArgs )) { *o = &a->IContextRequestedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_GETTING_FOCUS:
        if (IsEqualGUID( r, &IID_IGettingFocusEventArgs )) { *o = &a->IGettingFocusEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_IGettingFocusEventArgs2 )) { *o = &a->IGettingFocusEventArgs2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_IGettingFocusEventArgs3 )) { *o = &a->IGettingFocusEventArgs3_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_LOSING_FOCUS:
        if (IsEqualGUID( r, &IID_ILosingFocusEventArgs )) { *o = &a->ILosingFocusEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_ILosingFocusEventArgs2 )) { *o = &a->ILosingFocusEventArgs2_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        if (IsEqualGUID( r, &IID_ILosingFocusEventArgs3 )) { *o = &a->ILosingFocusEventArgs3_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_NO_FOCUS:
        if (IsEqualGUID( r, &IID_INoFocusCandidateFoundEventArgs )) { *o = &a->INoFocusCandidateFoundEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_FM_GOT_FOCUS:
        if (IsEqualGUID( r, &IID_IFocusManagerGotFocusEventArgs )) { *o = &a->IFocusManagerGotFocusEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_FM_LOST_FOCUS:
        if (IsEqualGUID( r, &IID_IFocusManagerLostFocusEventArgs )) { *o = &a->IFocusManagerLostFocusEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_AK_DISMISSED:
        if (IsEqualGUID( r, &IID_IAccessKeyDisplayDismissedEventArgs )) { *o = &a->IAccessKeyDisplayDismissedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_AK_REQUESTED:
        if (IsEqualGUID( r, &IID_IAccessKeyDisplayRequestedEventArgs )) { *o = &a->IAccessKeyDisplayRequestedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_AK_INVOKED:
        if (IsEqualGUID( r, &IID_IAccessKeyInvokedEventArgs )) { *o = &a->IAccessKeyInvokedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_KA_INVOKED:
        if (IsEqualGUID( r, &IID_IKeyboardAcceleratorInvokedEventArgs )) { *o = &a->IKeyboardAcceleratorInvokedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_PROCESS_KA:
        if (IsEqualGUID( r, &IID_IProcessKeyboardAcceleratorEventArgs )) { *o = &a->IProcessKeyboardAcceleratorEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_EXEC_REQ:
        if (IsEqualGUID( r, &IID_IExecuteRequestedEventArgs )) { *o = &a->IExecuteRequestedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_CAN_EXEC_REQ:
        if (IsEqualGUID( r, &IID_ICanExecuteRequestedEventArgs )) { *o = &a->ICanExecuteRequestedEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    case IAK_HYPERLINK_CLICK:
        if (IsEqualGUID( r, &IID_IHyperlinkClickEventArgs )) { *o = &a->IHyperlinkClickEventArgs_iface; InterlockedIncrement( &a->ref ); return S_OK; }
        break;
    }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ia_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ia_from_rea( i )->ref ); }
static ULONG WINAPI ia_Release( IRoutedEventArgs *i )
{
    struct xaml_input_args *a = ia_from_rea( i );
    ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref)
    {
        if (a->original_source) IInspectable_Release( a->original_source );
        if (a->pointer) IPointer_Release( a->pointer );
        if (a->device_id) WindowsDeleteString( a->device_id );
        if (a->pressed_keys) WindowsDeleteString( a->pressed_keys );
        if (a->container) IUIElement_Release( a->container );
        if (a->old_focused) IDependencyObject_Release( a->old_focused );
        if (a->new_focused) IDependencyObject_Release( a->new_focused );
        if (a->element) IDependencyObject_Release( a->element );
        if (a->parameter) IInspectable_Release( a->parameter );
        free( a );
    }
    return ref;
}
static HRESULT WINAPI ia_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ia_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n )
{ const WCHAR *s = ia_from_rea( i )->rclass; return WindowsCreateString( s, wcslen( s ), n ); }
static HRESULT WINAPI ia_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ia_get_OrigSrc( IRoutedEventArgs *i, IInspectable **v )
{ struct xaml_input_args *a = ia_from_rea( i ); *v = a->original_source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IRoutedEventArgsVtbl ia_rea_vtbl =
{ ia_QI, ia_AddRef, ia_Release, ia_GetIids, ia_GetRuntimeClassName, ia_GetTrustLevel, ia_get_OrigSrc };

DEFINE_IINSPECTABLE( pre, IPointerRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI pre_get_Pointer( IPointerRoutedEventArgs *i, IPointer **v )
{
    struct xaml_input_args *a = impl_from_IPointerRoutedEventArgs( i );
    if (!a->pointer)
    {
        struct xaml_pointer *p = calloc( 1, sizeof(*p) );
        if (p) { p->IPointer_iface.lpVtbl = &ptr_vtbl; p->ref = 1; p->pointer_id = 1; p->device_type = PointerDeviceType_Mouse; a->pointer = &p->IPointer_iface; }
    }
    *v = a->pointer;
    if (*v) IPointer_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI pre_get_Mods( IPointerRoutedEventArgs *i, VirtualKeyModifiers *v ) { *v = impl_from_IPointerRoutedEventArgs( i )->modifiers; return S_OK; }
static HRESULT WINAPI pre_get_Handled( IPointerRoutedEventArgs *i, boolean *v ) { *v = impl_from_IPointerRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI pre_put_Handled( IPointerRoutedEventArgs *i, boolean v ) { impl_from_IPointerRoutedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI pre_GetCurrPt( IPointerRoutedEventArgs *i, IUIElement *rel, IPointerPoint **res ) { *res = NULL; return S_OK; }
static HRESULT WINAPI pre_GetIntPts( IPointerRoutedEventArgs *i, IUIElement *rel, IVector_PointerPoint **res ) { *res = NULL; return S_OK; }
static const IPointerRoutedEventArgsVtbl pre_vtbl =
{ pre_QueryInterface, pre_AddRef, pre_Release, pre_GetIids, pre_GetRuntimeClassName, pre_GetTrustLevel, pre_get_Pointer, pre_get_Mods, pre_get_Handled, pre_put_Handled, pre_GetCurrPt, pre_GetIntPts };

DEFINE_IINSPECTABLE( pre2, IPointerRoutedEventArgs2, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI pre2_get_IsGen( IPointerRoutedEventArgs2 *i, boolean *v ) { *v = impl_from_IPointerRoutedEventArgs2( i )->is_generated; return S_OK; }
static const IPointerRoutedEventArgs2Vtbl pre2_vtbl =
{ pre2_QueryInterface, pre2_AddRef, pre2_Release, pre2_GetIids, pre2_GetRuntimeClassName, pre2_GetTrustLevel, pre2_get_IsGen };

DEFINE_IINSPECTABLE( kre, IKeyRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI kre_get_Key( IKeyRoutedEventArgs *i, VirtualKey *v ) { *v = impl_from_IKeyRoutedEventArgs( i )->key; return S_OK; }
static HRESULT WINAPI kre_get_Status( IKeyRoutedEventArgs *i, CorePhysicalKeyStatus *v ) { *v = impl_from_IKeyRoutedEventArgs( i )->key_status; return S_OK; }
static HRESULT WINAPI kre_get_Handled( IKeyRoutedEventArgs *i, boolean *v ) { *v = impl_from_IKeyRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI kre_put_Handled( IKeyRoutedEventArgs *i, boolean v ) { impl_from_IKeyRoutedEventArgs( i )->handled = v; return S_OK; }
static const IKeyRoutedEventArgsVtbl kre_vtbl =
{ kre_QueryInterface, kre_AddRef, kre_Release, kre_GetIids, kre_GetRuntimeClassName, kre_GetTrustLevel, kre_get_Key, kre_get_Status, kre_get_Handled, kre_put_Handled };

DEFINE_IINSPECTABLE( kre2, IKeyRoutedEventArgs2, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI kre2_get_OrigKey( IKeyRoutedEventArgs2 *i, VirtualKey *v ) { *v = impl_from_IKeyRoutedEventArgs2( i )->original_key; return S_OK; }
static const IKeyRoutedEventArgs2Vtbl kre2_vtbl =
{ kre2_QueryInterface, kre2_AddRef, kre2_Release, kre2_GetIids, kre2_GetRuntimeClassName, kre2_GetTrustLevel, kre2_get_OrigKey };

DEFINE_IINSPECTABLE( kre3, IKeyRoutedEventArgs3, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI kre3_get_DevId( IKeyRoutedEventArgs3 *i, HSTRING *v )
{ struct xaml_input_args *a = impl_from_IKeyRoutedEventArgs3( i ); *v = NULL; return a->device_id ? WindowsDuplicateString( a->device_id, v ) : S_OK; }
static const IKeyRoutedEventArgs3Vtbl kre3_vtbl =
{ kre3_QueryInterface, kre3_AddRef, kre3_Release, kre3_GetIids, kre3_GetRuntimeClassName, kre3_GetTrustLevel, kre3_get_DevId };

/* Tapped / DoubleTapped / Holding / RightTapped */
DEFINE_IINSPECTABLE( tap, ITappedRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI tap_get_Dev( ITappedRoutedEventArgs *i, PointerDeviceType *v ) { *v = impl_from_ITappedRoutedEventArgs( i )->device_type; return S_OK; }
static HRESULT WINAPI tap_get_H( ITappedRoutedEventArgs *i, boolean *v ) { *v = impl_from_ITappedRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI tap_put_H( ITappedRoutedEventArgs *i, boolean v ) { impl_from_ITappedRoutedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI tap_GetPos( ITappedRoutedEventArgs *i, IUIElement *rel, Point *v ) { *v = impl_from_ITappedRoutedEventArgs( i )->position; return S_OK; }
static const ITappedRoutedEventArgsVtbl tap_vtbl =
{ tap_QueryInterface, tap_AddRef, tap_Release, tap_GetIids, tap_GetRuntimeClassName, tap_GetTrustLevel, tap_get_Dev, tap_get_H, tap_put_H, tap_GetPos };

DEFINE_IINSPECTABLE( dtap, IDoubleTappedRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI dtap_get_Dev( IDoubleTappedRoutedEventArgs *i, PointerDeviceType *v ) { *v = impl_from_IDoubleTappedRoutedEventArgs( i )->device_type; return S_OK; }
static HRESULT WINAPI dtap_get_H( IDoubleTappedRoutedEventArgs *i, boolean *v ) { *v = impl_from_IDoubleTappedRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI dtap_put_H( IDoubleTappedRoutedEventArgs *i, boolean v ) { impl_from_IDoubleTappedRoutedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI dtap_GetPos( IDoubleTappedRoutedEventArgs *i, IUIElement *rel, Point *v ) { *v = impl_from_IDoubleTappedRoutedEventArgs( i )->position; return S_OK; }
static const IDoubleTappedRoutedEventArgsVtbl dtap_vtbl =
{ dtap_QueryInterface, dtap_AddRef, dtap_Release, dtap_GetIids, dtap_GetRuntimeClassName, dtap_GetTrustLevel, dtap_get_Dev, dtap_get_H, dtap_put_H, dtap_GetPos };

DEFINE_IINSPECTABLE( hld, IHoldingRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI hld_get_Dev( IHoldingRoutedEventArgs *i, PointerDeviceType *v ) { *v = impl_from_IHoldingRoutedEventArgs( i )->device_type; return S_OK; }
static HRESULT WINAPI hld_get_H( IHoldingRoutedEventArgs *i, boolean *v ) { *v = impl_from_IHoldingRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI hld_put_H( IHoldingRoutedEventArgs *i, boolean v ) { impl_from_IHoldingRoutedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI hld_GetPos( IHoldingRoutedEventArgs *i, IUIElement *rel, Point *v ) { *v = impl_from_IHoldingRoutedEventArgs( i )->position; return S_OK; }
static const IHoldingRoutedEventArgsVtbl hld_vtbl =
{ hld_QueryInterface, hld_AddRef, hld_Release, hld_GetIids, hld_GetRuntimeClassName, hld_GetTrustLevel, hld_get_Dev, hld_get_H, hld_put_H, hld_GetPos };

DEFINE_IINSPECTABLE( rtap, IRightTappedRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI rtap_get_Dev( IRightTappedRoutedEventArgs *i, PointerDeviceType *v ) { *v = impl_from_IRightTappedRoutedEventArgs( i )->device_type; return S_OK; }
static HRESULT WINAPI rtap_get_H( IRightTappedRoutedEventArgs *i, boolean *v ) { *v = impl_from_IRightTappedRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI rtap_put_H( IRightTappedRoutedEventArgs *i, boolean v ) { impl_from_IRightTappedRoutedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI rtap_GetPos( IRightTappedRoutedEventArgs *i, IUIElement *rel, Point *v ) { *v = impl_from_IRightTappedRoutedEventArgs( i )->position; return S_OK; }
static const IRightTappedRoutedEventArgsVtbl rtap_vtbl =
{ rtap_QueryInterface, rtap_AddRef, rtap_Release, rtap_GetIids, rtap_GetRuntimeClassName, rtap_GetTrustLevel, rtap_get_Dev, rtap_get_H, rtap_put_H, rtap_GetPos };

/* Manipulation EventArgs */
DEFINE_IINSPECTABLE( mstrg, IManipulationStartingRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI mstrg_get_M( IManipulationStartingRoutedEventArgs *i, ManipulationModes *v ) { *v = impl_from_IManipulationStartingRoutedEventArgs( i )->manip_mode; return S_OK; }
static HRESULT WINAPI mstrg_put_M( IManipulationStartingRoutedEventArgs *i, ManipulationModes v ) { impl_from_IManipulationStartingRoutedEventArgs( i )->manip_mode = v; return S_OK; }
static HRESULT WINAPI mstrg_get_C( IManipulationStartingRoutedEventArgs *i, IUIElement **v ) { struct xaml_input_args *a = impl_from_IManipulationStartingRoutedEventArgs( i ); *v = a->container; if (*v) IUIElement_AddRef( *v ); return S_OK; }
static HRESULT WINAPI mstrg_put_C( IManipulationStartingRoutedEventArgs *i, IUIElement *v ) { struct xaml_input_args *a = impl_from_IManipulationStartingRoutedEventArgs( i ); if (a->container) IUIElement_Release( a->container ); a->container = v; if (v) IUIElement_AddRef( v ); return S_OK; }
static HRESULT WINAPI mstrg_get_H( IManipulationStartingRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationStartingRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI mstrg_put_H( IManipulationStartingRoutedEventArgs *i, boolean v ) { impl_from_IManipulationStartingRoutedEventArgs( i )->handled = v; return S_OK; }
static const IManipulationStartingRoutedEventArgsVtbl mstrg_vtbl =
{ mstrg_QueryInterface, mstrg_AddRef, mstrg_Release, mstrg_GetIids, mstrg_GetRuntimeClassName, mstrg_GetTrustLevel, mstrg_get_M, mstrg_put_M, mstrg_get_C, mstrg_put_C, mstrg_get_H, mstrg_put_H };

DEFINE_IINSPECTABLE( miner, IManipulationInertiaStartingRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI miner_get_C( IManipulationInertiaStartingRoutedEventArgs *i, IUIElement **v ) { struct xaml_input_args *a = impl_from_IManipulationInertiaStartingRoutedEventArgs( i ); *v = a->container; if (*v) IUIElement_AddRef( *v ); return S_OK; }
static HRESULT WINAPI miner_get_H( IManipulationInertiaStartingRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationInertiaStartingRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI miner_put_H( IManipulationInertiaStartingRoutedEventArgs *i, boolean v ) { impl_from_IManipulationInertiaStartingRoutedEventArgs( i )->handled = v; return S_OK; }
static const IManipulationInertiaStartingRoutedEventArgsVtbl miner_vtbl =
{ miner_QueryInterface, miner_AddRef, miner_Release, miner_GetIids, miner_GetRuntimeClassName, miner_GetTrustLevel, miner_get_C, miner_get_H, miner_put_H };

DEFINE_IINSPECTABLE( mstd, IManipulationStartedRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI mstd_get_C( IManipulationStartedRoutedEventArgs *i, IUIElement **v ) { struct xaml_input_args *a = impl_from_IManipulationStartedRoutedEventArgs( i ); *v = a->container; if (*v) IUIElement_AddRef( *v ); return S_OK; }
static HRESULT WINAPI mstd_get_P( IManipulationStartedRoutedEventArgs *i, Point *v ) { *v = impl_from_IManipulationStartedRoutedEventArgs( i )->position; return S_OK; }
static HRESULT WINAPI mstd_get_H( IManipulationStartedRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationStartedRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI mstd_put_H( IManipulationStartedRoutedEventArgs *i, boolean v ) { impl_from_IManipulationStartedRoutedEventArgs( i )->handled = v; return S_OK; }
static const IManipulationStartedRoutedEventArgsVtbl mstd_vtbl =
{ mstd_QueryInterface, mstd_AddRef, mstd_Release, mstd_GetIids, mstd_GetRuntimeClassName, mstd_GetTrustLevel, mstd_get_C, mstd_get_P, mstd_get_H, mstd_put_H };

DEFINE_IINSPECTABLE( mdel, IManipulationDeltaRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI mdel_get_C( IManipulationDeltaRoutedEventArgs *i, IUIElement **v ) { struct xaml_input_args *a = impl_from_IManipulationDeltaRoutedEventArgs( i ); *v = a->container; if (*v) IUIElement_AddRef( *v ); return S_OK; }
static HRESULT WINAPI mdel_get_P( IManipulationDeltaRoutedEventArgs *i, Point *v ) { *v = impl_from_IManipulationDeltaRoutedEventArgs( i )->position; return S_OK; }
static HRESULT WINAPI mdel_get_In( IManipulationDeltaRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationDeltaRoutedEventArgs( i )->is_inertial; return S_OK; }
static HRESULT WINAPI mdel_get_H( IManipulationDeltaRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationDeltaRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI mdel_put_H( IManipulationDeltaRoutedEventArgs *i, boolean v ) { impl_from_IManipulationDeltaRoutedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI mdel_Comp( IManipulationDeltaRoutedEventArgs *i ) { return S_OK; }
static const IManipulationDeltaRoutedEventArgsVtbl mdel_vtbl =
{ mdel_QueryInterface, mdel_AddRef, mdel_Release, mdel_GetIids, mdel_GetRuntimeClassName, mdel_GetTrustLevel, mdel_get_C, mdel_get_P, mdel_get_In, mdel_get_H, mdel_put_H, mdel_Comp };

DEFINE_IINSPECTABLE( mcmp, IManipulationCompletedRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI mcmp_get_C( IManipulationCompletedRoutedEventArgs *i, IUIElement **v ) { struct xaml_input_args *a = impl_from_IManipulationCompletedRoutedEventArgs( i ); *v = a->container; if (*v) IUIElement_AddRef( *v ); return S_OK; }
static HRESULT WINAPI mcmp_get_P( IManipulationCompletedRoutedEventArgs *i, Point *v ) { *v = impl_from_IManipulationCompletedRoutedEventArgs( i )->position; return S_OK; }
static HRESULT WINAPI mcmp_get_In( IManipulationCompletedRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationCompletedRoutedEventArgs( i )->is_inertial; return S_OK; }
static HRESULT WINAPI mcmp_get_H( IManipulationCompletedRoutedEventArgs *i, boolean *v ) { *v = impl_from_IManipulationCompletedRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI mcmp_put_H( IManipulationCompletedRoutedEventArgs *i, boolean v ) { impl_from_IManipulationCompletedRoutedEventArgs( i )->handled = v; return S_OK; }
static const IManipulationCompletedRoutedEventArgsVtbl mcmp_vtbl =
{ mcmp_QueryInterface, mcmp_AddRef, mcmp_Release, mcmp_GetIids, mcmp_GetRuntimeClassName, mcmp_GetTrustLevel, mcmp_get_C, mcmp_get_P, mcmp_get_In, mcmp_get_H, mcmp_put_H };

/* CharacterReceived, ContextRequested, Focus & AccessKey & Command EventArgs */
DEFINE_IINSPECTABLE( chre, ICharacterReceivedRoutedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI chre_get_Ch( ICharacterReceivedRoutedEventArgs *i, WCHAR *v ) { *v = impl_from_ICharacterReceivedRoutedEventArgs( i )->character; return S_OK; }
static HRESULT WINAPI chre_get_KS( ICharacterReceivedRoutedEventArgs *i, CorePhysicalKeyStatus *v ) { *v = impl_from_ICharacterReceivedRoutedEventArgs( i )->key_status; return S_OK; }
static HRESULT WINAPI chre_get_H( ICharacterReceivedRoutedEventArgs *i, boolean *v ) { *v = impl_from_ICharacterReceivedRoutedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI chre_put_H( ICharacterReceivedRoutedEventArgs *i, boolean v ) { impl_from_ICharacterReceivedRoutedEventArgs( i )->handled = v; return S_OK; }
static const ICharacterReceivedRoutedEventArgsVtbl chre_vtbl =
{ chre_QueryInterface, chre_AddRef, chre_Release, chre_GetIids, chre_GetRuntimeClassName, chre_GetTrustLevel, chre_get_Ch, chre_get_KS, chre_get_H, chre_put_H };

DEFINE_IINSPECTABLE( ctxr, IContextRequestedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI ctxr_get_H( IContextRequestedEventArgs *i, boolean *v ) { *v = impl_from_IContextRequestedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI ctxr_put_H( IContextRequestedEventArgs *i, boolean v ) { impl_from_IContextRequestedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI ctxr_TryPos( IContextRequestedEventArgs *i, IUIElement *rel, Point *pt, boolean *res ) { if (pt) *pt = impl_from_IContextRequestedEventArgs( i )->position; if (res) *res = TRUE; return S_OK; }
static const IContextRequestedEventArgsVtbl ctxr_vtbl =
{ ctxr_QueryInterface, ctxr_AddRef, ctxr_Release, ctxr_GetIids, ctxr_GetRuntimeClassName, ctxr_GetTrustLevel, ctxr_get_H, ctxr_put_H, ctxr_TryPos };

DEFINE_IINSPECTABLE( gf, IGettingFocusEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI gf_get_Old( IGettingFocusEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_IGettingFocusEventArgs( i ); *v = a->old_focused; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI gf_get_New( IGettingFocusEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_IGettingFocusEventArgs( i ); *v = a->new_focused; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI gf_put_New( IGettingFocusEventArgs *i, IDependencyObject *v ) { struct xaml_input_args *a = impl_from_IGettingFocusEventArgs( i ); if (a->new_focused) IDependencyObject_Release( a->new_focused ); a->new_focused = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI gf_get_FS( IGettingFocusEventArgs *i, FocusState *v ) { *v = impl_from_IGettingFocusEventArgs( i )->focus_state; return S_OK; }
static HRESULT WINAPI gf_get_Dir( IGettingFocusEventArgs *i, FocusNavigationDirection *v ) { *v = impl_from_IGettingFocusEventArgs( i )->direction; return S_OK; }
static HRESULT WINAPI gf_get_H( IGettingFocusEventArgs *i, boolean *v ) { *v = impl_from_IGettingFocusEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI gf_put_H( IGettingFocusEventArgs *i, boolean v ) { impl_from_IGettingFocusEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI gf_get_Dev( IGettingFocusEventArgs *i, FocusInputDeviceKind *v ) { *v = impl_from_IGettingFocusEventArgs( i )->input_device; return S_OK; }
static HRESULT WINAPI gf_get_Can( IGettingFocusEventArgs *i, boolean *v ) { *v = impl_from_IGettingFocusEventArgs( i )->cancel; return S_OK; }
static HRESULT WINAPI gf_put_Can( IGettingFocusEventArgs *i, boolean v ) { impl_from_IGettingFocusEventArgs( i )->cancel = v; return S_OK; }
static const IGettingFocusEventArgsVtbl gf_vtbl =
{ gf_QueryInterface, gf_AddRef, gf_Release, gf_GetIids, gf_GetRuntimeClassName, gf_GetTrustLevel, gf_get_Old, gf_get_New, gf_put_New, gf_get_FS, gf_get_Dir, gf_get_H, gf_put_H, gf_get_Dev, gf_get_Can, gf_put_Can };

DEFINE_IINSPECTABLE( gf2, IGettingFocusEventArgs2, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI gf2_TryCan( IGettingFocusEventArgs2 *i, boolean *res ) { impl_from_IGettingFocusEventArgs2( i )->cancel = TRUE; *res = TRUE; return S_OK; }
static HRESULT WINAPI gf2_TrySet( IGettingFocusEventArgs2 *i, IDependencyObject *el, boolean *res ) { gf_put_New( &impl_from_IGettingFocusEventArgs2( i )->IGettingFocusEventArgs_iface, el ); *res = TRUE; return S_OK; }
static const IGettingFocusEventArgs2Vtbl gf2_vtbl =
{ gf2_QueryInterface, gf2_AddRef, gf2_Release, gf2_GetIids, gf2_GetRuntimeClassName, gf2_GetTrustLevel, gf2_TryCan, gf2_TrySet };

DEFINE_IINSPECTABLE( gf3, IGettingFocusEventArgs3, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI gf3_get_Cid( IGettingFocusEventArgs3 *i, GUID *v ) { *v = impl_from_IGettingFocusEventArgs3( i )->correlation_id; return S_OK; }
static const IGettingFocusEventArgs3Vtbl gf3_vtbl =
{ gf3_QueryInterface, gf3_AddRef, gf3_Release, gf3_GetIids, gf3_GetRuntimeClassName, gf3_GetTrustLevel, gf3_get_Cid };

DEFINE_IINSPECTABLE( lf, ILosingFocusEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI lf_get_Old( ILosingFocusEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_ILosingFocusEventArgs( i ); *v = a->old_focused; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI lf_get_New( ILosingFocusEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_ILosingFocusEventArgs( i ); *v = a->new_focused; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI lf_put_New( ILosingFocusEventArgs *i, IDependencyObject *v ) { struct xaml_input_args *a = impl_from_ILosingFocusEventArgs( i ); if (a->new_focused) IDependencyObject_Release( a->new_focused ); a->new_focused = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI lf_get_FS( ILosingFocusEventArgs *i, FocusState *v ) { *v = impl_from_ILosingFocusEventArgs( i )->focus_state; return S_OK; }
static HRESULT WINAPI lf_get_Dir( ILosingFocusEventArgs *i, FocusNavigationDirection *v ) { *v = impl_from_ILosingFocusEventArgs( i )->direction; return S_OK; }
static HRESULT WINAPI lf_get_H( ILosingFocusEventArgs *i, boolean *v ) { *v = impl_from_ILosingFocusEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI lf_put_H( ILosingFocusEventArgs *i, boolean v ) { impl_from_ILosingFocusEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI lf_get_Dev( ILosingFocusEventArgs *i, FocusInputDeviceKind *v ) { *v = impl_from_ILosingFocusEventArgs( i )->input_device; return S_OK; }
static HRESULT WINAPI lf_get_Can( ILosingFocusEventArgs *i, boolean *v ) { *v = impl_from_ILosingFocusEventArgs( i )->cancel; return S_OK; }
static HRESULT WINAPI lf_put_Can( ILosingFocusEventArgs *i, boolean v ) { impl_from_ILosingFocusEventArgs( i )->cancel = v; return S_OK; }
static const ILosingFocusEventArgsVtbl lf_vtbl =
{ lf_QueryInterface, lf_AddRef, lf_Release, lf_GetIids, lf_GetRuntimeClassName, lf_GetTrustLevel, lf_get_Old, lf_get_New, lf_put_New, lf_get_FS, lf_get_Dir, lf_get_H, lf_put_H, lf_get_Dev, lf_get_Can, lf_put_Can };

DEFINE_IINSPECTABLE( lf2, ILosingFocusEventArgs2, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI lf2_TryCan( ILosingFocusEventArgs2 *i, boolean *res ) { impl_from_ILosingFocusEventArgs2( i )->cancel = TRUE; *res = TRUE; return S_OK; }
static HRESULT WINAPI lf2_TrySet( ILosingFocusEventArgs2 *i, IDependencyObject *el, boolean *res ) { lf_put_New( &impl_from_ILosingFocusEventArgs2( i )->ILosingFocusEventArgs_iface, el ); *res = TRUE; return S_OK; }
static const ILosingFocusEventArgs2Vtbl lf2_vtbl =
{ lf2_QueryInterface, lf2_AddRef, lf2_Release, lf2_GetIids, lf2_GetRuntimeClassName, lf2_GetTrustLevel, lf2_TryCan, lf2_TrySet };

DEFINE_IINSPECTABLE( lf3, ILosingFocusEventArgs3, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI lf3_get_Cid( ILosingFocusEventArgs3 *i, GUID *v ) { *v = impl_from_ILosingFocusEventArgs3( i )->correlation_id; return S_OK; }
static const ILosingFocusEventArgs3Vtbl lf3_vtbl =
{ lf3_QueryInterface, lf3_AddRef, lf3_Release, lf3_GetIids, lf3_GetRuntimeClassName, lf3_GetTrustLevel, lf3_get_Cid };

DEFINE_IINSPECTABLE( nfc, INoFocusCandidateFoundEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI nfc_get_Dir( INoFocusCandidateFoundEventArgs *i, FocusNavigationDirection *v ) { *v = impl_from_INoFocusCandidateFoundEventArgs( i )->direction; return S_OK; }
static HRESULT WINAPI nfc_get_H( INoFocusCandidateFoundEventArgs *i, boolean *v ) { *v = impl_from_INoFocusCandidateFoundEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI nfc_put_H( INoFocusCandidateFoundEventArgs *i, boolean v ) { impl_from_INoFocusCandidateFoundEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI nfc_get_Dev( INoFocusCandidateFoundEventArgs *i, FocusInputDeviceKind *v ) { *v = impl_from_INoFocusCandidateFoundEventArgs( i )->input_device; return S_OK; }
static const INoFocusCandidateFoundEventArgsVtbl nfc_vtbl =
{ nfc_QueryInterface, nfc_AddRef, nfc_Release, nfc_GetIids, nfc_GetRuntimeClassName, nfc_GetTrustLevel, nfc_get_Dir, nfc_get_H, nfc_put_H, nfc_get_Dev };

DEFINE_IINSPECTABLE( fmgf, IFocusManagerGotFocusEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI fmgf_get_New( IFocusManagerGotFocusEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_IFocusManagerGotFocusEventArgs( i ); *v = a->new_focused; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI fmgf_get_Cid( IFocusManagerGotFocusEventArgs *i, GUID *v ) { *v = impl_from_IFocusManagerGotFocusEventArgs( i )->correlation_id; return S_OK; }
static const IFocusManagerGotFocusEventArgsVtbl fmgf_vtbl =
{ fmgf_QueryInterface, fmgf_AddRef, fmgf_Release, fmgf_GetIids, fmgf_GetRuntimeClassName, fmgf_GetTrustLevel, fmgf_get_New, fmgf_get_Cid };

DEFINE_IINSPECTABLE( fmlf, IFocusManagerLostFocusEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI fmlf_get_Old( IFocusManagerLostFocusEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_IFocusManagerLostFocusEventArgs( i ); *v = a->old_focused; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI fmlf_get_Cid( IFocusManagerLostFocusEventArgs *i, GUID *v ) { *v = impl_from_IFocusManagerLostFocusEventArgs( i )->correlation_id; return S_OK; }
static const IFocusManagerLostFocusEventArgsVtbl fmlf_vtbl =
{ fmlf_QueryInterface, fmlf_AddRef, fmlf_Release, fmlf_GetIids, fmlf_GetRuntimeClassName, fmlf_GetTrustLevel, fmlf_get_Old, fmlf_get_Cid };

DEFINE_IINSPECTABLE( akd, IAccessKeyDisplayDismissedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static const IAccessKeyDisplayDismissedEventArgsVtbl akd_vtbl = { akd_QueryInterface, akd_AddRef, akd_Release, akd_GetIids, akd_GetRuntimeClassName, akd_GetTrustLevel };

DEFINE_IINSPECTABLE( akr, IAccessKeyDisplayRequestedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI akr_get_PK( IAccessKeyDisplayRequestedEventArgs *i, HSTRING *v )
{ struct xaml_input_args *a = impl_from_IAccessKeyDisplayRequestedEventArgs( i ); *v = NULL; return a->pressed_keys ? WindowsDuplicateString( a->pressed_keys, v ) : S_OK; }
static const IAccessKeyDisplayRequestedEventArgsVtbl akr_vtbl = { akr_QueryInterface, akr_AddRef, akr_Release, akr_GetIids, akr_GetRuntimeClassName, akr_GetTrustLevel, akr_get_PK };

DEFINE_IINSPECTABLE( aki, IAccessKeyInvokedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI aki_get_H( IAccessKeyInvokedEventArgs *i, boolean *v ) { *v = impl_from_IAccessKeyInvokedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI aki_put_H( IAccessKeyInvokedEventArgs *i, boolean v ) { impl_from_IAccessKeyInvokedEventArgs( i )->handled = v; return S_OK; }
static const IAccessKeyInvokedEventArgsVtbl aki_vtbl = { aki_QueryInterface, aki_AddRef, aki_Release, aki_GetIids, aki_GetRuntimeClassName, aki_GetTrustLevel, aki_get_H, aki_put_H };

DEFINE_IINSPECTABLE( kai, IKeyboardAcceleratorInvokedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI kai_get_H( IKeyboardAcceleratorInvokedEventArgs *i, boolean *v ) { *v = impl_from_IKeyboardAcceleratorInvokedEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI kai_put_H( IKeyboardAcceleratorInvokedEventArgs *i, boolean v ) { impl_from_IKeyboardAcceleratorInvokedEventArgs( i )->handled = v; return S_OK; }
static HRESULT WINAPI kai_get_El( IKeyboardAcceleratorInvokedEventArgs *i, IDependencyObject **v ) { struct xaml_input_args *a = impl_from_IKeyboardAcceleratorInvokedEventArgs( i ); *v = a->element; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static const IKeyboardAcceleratorInvokedEventArgsVtbl kai_vtbl = { kai_QueryInterface, kai_AddRef, kai_Release, kai_GetIids, kai_GetRuntimeClassName, kai_GetTrustLevel, kai_get_H, kai_put_H, kai_get_El };

DEFINE_IINSPECTABLE( pka, IProcessKeyboardAcceleratorEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI pka_get_K( IProcessKeyboardAcceleratorEventArgs *i, VirtualKey *v ) { *v = impl_from_IProcessKeyboardAcceleratorEventArgs( i )->key; return S_OK; }
static HRESULT WINAPI pka_get_M( IProcessKeyboardAcceleratorEventArgs *i, VirtualKeyModifiers *v ) { *v = impl_from_IProcessKeyboardAcceleratorEventArgs( i )->modifiers; return S_OK; }
static HRESULT WINAPI pka_get_H( IProcessKeyboardAcceleratorEventArgs *i, boolean *v ) { *v = impl_from_IProcessKeyboardAcceleratorEventArgs( i )->handled; return S_OK; }
static HRESULT WINAPI pka_put_H( IProcessKeyboardAcceleratorEventArgs *i, boolean v ) { impl_from_IProcessKeyboardAcceleratorEventArgs( i )->handled = v; return S_OK; }
static const IProcessKeyboardAcceleratorEventArgsVtbl pka_vtbl = { pka_QueryInterface, pka_AddRef, pka_Release, pka_GetIids, pka_GetRuntimeClassName, pka_GetTrustLevel, pka_get_K, pka_get_M, pka_get_H, pka_put_H };

DEFINE_IINSPECTABLE( ereq, IExecuteRequestedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI ereq_get_P( IExecuteRequestedEventArgs *i, IInspectable **v ) { struct xaml_input_args *a = impl_from_IExecuteRequestedEventArgs( i ); *v = a->parameter; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IExecuteRequestedEventArgsVtbl ereq_vtbl = { ereq_QueryInterface, ereq_AddRef, ereq_Release, ereq_GetIids, ereq_GetRuntimeClassName, ereq_GetTrustLevel, ereq_get_P };

DEFINE_IINSPECTABLE( cereq, ICanExecuteRequestedEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static HRESULT WINAPI cereq_get_P( ICanExecuteRequestedEventArgs *i, IInspectable **v ) { struct xaml_input_args *a = impl_from_ICanExecuteRequestedEventArgs( i ); *v = a->parameter; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI cereq_get_CE( ICanExecuteRequestedEventArgs *i, boolean *v ) { *v = impl_from_ICanExecuteRequestedEventArgs( i )->can_execute; return S_OK; }
static HRESULT WINAPI cereq_put_CE( ICanExecuteRequestedEventArgs *i, boolean v ) { impl_from_ICanExecuteRequestedEventArgs( i )->can_execute = v; return S_OK; }
static const ICanExecuteRequestedEventArgsVtbl cereq_vtbl = { cereq_QueryInterface, cereq_AddRef, cereq_Release, cereq_GetIids, cereq_GetRuntimeClassName, cereq_GetTrustLevel, cereq_get_P, cereq_get_CE, cereq_put_CE };

DEFINE_IINSPECTABLE( hlca, IHyperlinkClickEventArgs, struct xaml_input_args, IRoutedEventArgs_iface )
static const IHyperlinkClickEventArgsVtbl hlca_vtbl = { hlca_QueryInterface, hlca_AddRef, hlca_Release, hlca_GetIids, hlca_GetRuntimeClassName, hlca_GetTrustLevel };

static struct xaml_input_args *input_args_alloc( enum input_args_kind kind, const WCHAR *rclass )
{
    struct xaml_input_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IRoutedEventArgs_iface.lpVtbl = &ia_rea_vtbl;
    a->IPointerRoutedEventArgs_iface.lpVtbl = &pre_vtbl;
    a->IPointerRoutedEventArgs2_iface.lpVtbl = &pre2_vtbl;
    a->IKeyRoutedEventArgs_iface.lpVtbl = &kre_vtbl;
    a->IKeyRoutedEventArgs2_iface.lpVtbl = &kre2_vtbl;
    a->IKeyRoutedEventArgs3_iface.lpVtbl = &kre3_vtbl;
    a->ITappedRoutedEventArgs_iface.lpVtbl = &tap_vtbl;
    a->IDoubleTappedRoutedEventArgs_iface.lpVtbl = &dtap_vtbl;
    a->IHoldingRoutedEventArgs_iface.lpVtbl = &hld_vtbl;
    a->IRightTappedRoutedEventArgs_iface.lpVtbl = &rtap_vtbl;
    a->IManipulationStartingRoutedEventArgs_iface.lpVtbl = &mstrg_vtbl;
    a->IManipulationInertiaStartingRoutedEventArgs_iface.lpVtbl = &miner_vtbl;
    a->IManipulationStartedRoutedEventArgs_iface.lpVtbl = &mstd_vtbl;
    a->IManipulationDeltaRoutedEventArgs_iface.lpVtbl = &mdel_vtbl;
    a->IManipulationCompletedRoutedEventArgs_iface.lpVtbl = &mcmp_vtbl;
    a->ICharacterReceivedRoutedEventArgs_iface.lpVtbl = &chre_vtbl;
    a->IContextRequestedEventArgs_iface.lpVtbl = &ctxr_vtbl;
    a->IGettingFocusEventArgs_iface.lpVtbl = &gf_vtbl;
    a->IGettingFocusEventArgs2_iface.lpVtbl = &gf2_vtbl;
    a->IGettingFocusEventArgs3_iface.lpVtbl = &gf3_vtbl;
    a->ILosingFocusEventArgs_iface.lpVtbl = &lf_vtbl;
    a->ILosingFocusEventArgs2_iface.lpVtbl = &lf2_vtbl;
    a->ILosingFocusEventArgs3_iface.lpVtbl = &lf3_vtbl;
    a->INoFocusCandidateFoundEventArgs_iface.lpVtbl = &nfc_vtbl;
    a->IFocusManagerGotFocusEventArgs_iface.lpVtbl = &fmgf_vtbl;
    a->IFocusManagerLostFocusEventArgs_iface.lpVtbl = &fmlf_vtbl;
    a->IAccessKeyDisplayDismissedEventArgs_iface.lpVtbl = &akd_vtbl;
    a->IAccessKeyDisplayRequestedEventArgs_iface.lpVtbl = &akr_vtbl;
    a->IAccessKeyInvokedEventArgs_iface.lpVtbl = &aki_vtbl;
    a->IKeyboardAcceleratorInvokedEventArgs_iface.lpVtbl = &kai_vtbl;
    a->IProcessKeyboardAcceleratorEventArgs_iface.lpVtbl = &pka_vtbl;
    a->IExecuteRequestedEventArgs_iface.lpVtbl = &ereq_vtbl;
    a->ICanExecuteRequestedEventArgs_iface.lpVtbl = &cereq_vtbl;
    a->IHyperlinkClickEventArgs_iface.lpVtbl = &hlca_vtbl;
    a->ref = 1;
    a->kind = kind;
    a->rclass = rclass;
    a->can_execute = TRUE;
    return a;
}

#define DEFINE_INPUT_ARGS_FACTORY( pfx, kind_val, rclass_val, iface_mem )                                   \
static HRESULT WINAPI pfx##_f_Act( IActivationFactory *i, IInspectable **out )                              \
{                                                                                                           \
    struct xaml_input_args *a = input_args_alloc( kind_val, rclass_val );                                   \
    if (!a) return E_OUTOFMEMORY;                                                                           \
    *out = (IInspectable *)&a->iface_mem;                                                                   \
    return S_OK;                                                                                            \
}                                                                                                           \
static const IActivationFactoryVtbl pfx##_f_vtbl =                                                          \
{ id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids,           \
  xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pfx##_f_Act };                \
static IActivationFactory pfx##_factory = { &pfx##_f_vtbl };

DEFINE_INPUT_ARGS_FACTORY( tap, IAK_TAPPED, RuntimeClass_Windows_UI_Xaml_Input_TappedRoutedEventArgs, ITappedRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( dtap, IAK_DOUBLE_TAPPED, RuntimeClass_Windows_UI_Xaml_Input_DoubleTappedRoutedEventArgs, IDoubleTappedRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( hld, IAK_HOLDING, RuntimeClass_Windows_UI_Xaml_Input_HoldingRoutedEventArgs, IHoldingRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( rtap, IAK_RIGHT_TAPPED, RuntimeClass_Windows_UI_Xaml_Input_RightTappedRoutedEventArgs, IRightTappedRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( mstrg, IAK_MANIP_STARTING, RuntimeClass_Windows_UI_Xaml_Input_ManipulationStartingRoutedEventArgs, IManipulationStartingRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( miner, IAK_MANIP_INERTIA, RuntimeClass_Windows_UI_Xaml_Input_ManipulationInertiaStartingRoutedEventArgs, IManipulationInertiaStartingRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( mstd, IAK_MANIP_STARTED, RuntimeClass_Windows_UI_Xaml_Input_ManipulationStartedRoutedEventArgs, IManipulationStartedRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( mdel, IAK_MANIP_DELTA, RuntimeClass_Windows_UI_Xaml_Input_ManipulationDeltaRoutedEventArgs, IManipulationDeltaRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( mcmp, IAK_MANIP_COMPLETED, RuntimeClass_Windows_UI_Xaml_Input_ManipulationCompletedRoutedEventArgs, IManipulationCompletedRoutedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( ctxr, IAK_CONTEXT_REQUESTED, RuntimeClass_Windows_UI_Xaml_Input_ContextRequestedEventArgs, IContextRequestedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( akd, IAK_AK_DISMISSED, RuntimeClass_Windows_UI_Xaml_Input_AccessKeyDisplayDismissedEventArgs, IAccessKeyDisplayDismissedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( akr, IAK_AK_REQUESTED, RuntimeClass_Windows_UI_Xaml_Input_AccessKeyDisplayRequestedEventArgs, IAccessKeyDisplayRequestedEventArgs_iface )
DEFINE_INPUT_ARGS_FACTORY( aki, IAK_AK_INVOKED, RuntimeClass_Windows_UI_Xaml_Input_AccessKeyInvokedEventArgs, IAccessKeyInvokedEventArgs_iface )

/* InputScope */
struct xaml_input_scope { struct xaml_object obj; IInputScope IInputScope_iface; };
static inline struct xaml_input_scope *isc_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_input_scope, obj ); }
static HRESULT isc_qi_hook( struct xaml_object *o, REFIID r, void **out )
{ if (IsEqualGUID( r, &IID_IInputScope )) { *out = &isc_from_obj( o )->IInputScope_iface; return S_OK; } return E_NOINTERFACE; }
static const struct xaml_vtable_hooks isc_hooks = { &xaml_dependency_object_hooks, isc_qi_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
DEFINE_XAML_IINSPECTABLE( isc, IInputScope, struct xaml_input_scope, &impl->obj )
static const IInputScopeVtbl isc_vtbl = { isc_QueryInterface, isc_AddRef, isc_Release, isc_GetIids, isc_GetRuntimeClassName, isc_GetTrustLevel };
static HRESULT WINAPI isc_f_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_input_scope *s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_object_init( &s->obj, XAML_CLASS_INPUT_SCOPE, RuntimeClass_Windows_UI_Xaml_Input_InputScope, &isc_hooks, NULL );
    s->IInputScope_iface.lpVtbl = &isc_vtbl;
    *out = (IInspectable *)&s->IInputScope_iface;
    return S_OK;
}
static const IActivationFactoryVtbl isc_f_vtbl =
{ id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, isc_f_Act };
static IActivationFactory input_scope_factory = { &isc_f_vtbl };

/* ============================================================================
 * FocusManager, FocusMovementResult, FindNextElementOptions
 * ============================================================================ */
static IInspectable *g_focused_element = NULL;
static struct xaml_event_list g_fm_got_focus;
static struct xaml_event_list g_fm_lost_focus;
static struct xaml_event_list g_fm_getting_focus;
static struct xaml_event_list g_fm_losing_focus;
static BOOL g_fm_init = FALSE;

static void ensure_fm_init( void )
{
    if (!g_fm_init)
    {
        xaml_event_list_init( &g_fm_got_focus );
        xaml_event_list_init( &g_fm_lost_focus );
        xaml_event_list_init( &g_fm_getting_focus );
        xaml_event_list_init( &g_fm_losing_focus );
        g_fm_init = TRUE;
    }
}

HRESULT xaml_focus_create_getting_focus_args( IInspectable *old_foc, IInspectable *new_foc,
                                              FocusState state, IGettingFocusEventArgs **out )
{
    struct xaml_input_args *a;
    if (!out) return E_POINTER;
    *out = NULL;
    a = input_args_alloc( IAK_GETTING_FOCUS, RuntimeClass_Windows_UI_Xaml_Input_GettingFocusEventArgs );
    if (!a) return E_OUTOFMEMORY;
    if (old_foc) IInspectable_QueryInterface( old_foc, &IID_IDependencyObject, (void **)&a->old_focused );
    if (new_foc)
    {
        IInspectable_QueryInterface( new_foc, &IID_IDependencyObject, (void **)&a->new_focused );
        a->original_source = new_foc;
        IInspectable_AddRef( new_foc );
    }
    a->focus_state = state;
    a->input_device = (state == FocusState_Pointer) ? FocusInputDeviceKind_Mouse : FocusInputDeviceKind_Keyboard;
    *out = &a->IGettingFocusEventArgs_iface;
    return S_OK;
}

HRESULT xaml_focus_create_losing_focus_args( IInspectable *old_foc, IInspectable *new_foc,
                                             FocusState state, ILosingFocusEventArgs **out )
{
    struct xaml_input_args *a;
    if (!out) return E_POINTER;
    *out = NULL;
    a = input_args_alloc( IAK_LOSING_FOCUS, RuntimeClass_Windows_UI_Xaml_Input_LosingFocusEventArgs );
    if (!a) return E_OUTOFMEMORY;
    if (old_foc)
    {
        IInspectable_QueryInterface( old_foc, &IID_IDependencyObject, (void **)&a->old_focused );
        a->original_source = old_foc;
        IInspectable_AddRef( old_foc );
    }
    if (new_foc) IInspectable_QueryInterface( new_foc, &IID_IDependencyObject, (void **)&a->new_focused );
    a->focus_state = state;
    a->input_device = (state == FocusState_Pointer) ? FocusInputDeviceKind_Mouse : FocusInputDeviceKind_Keyboard;
    *out = &a->ILosingFocusEventArgs_iface;
    return S_OK;
}

HRESULT xaml_focus_manager_set_focused( IInspectable *elem )
{
    IInspectable *old = g_focused_element;
    ensure_fm_init();
    if (old == elem) return S_OK;
    g_focused_element = elem;
    if (elem) IInspectable_AddRef( elem );
    if (old)
    {
        struct xaml_input_args *la = input_args_alloc( IAK_FM_LOST_FOCUS, RuntimeClass_Windows_UI_Xaml_Input_FocusManagerLostFocusEventArgs );
        if (la)
        {
            struct xaml_event_entry *e, *next;
            IInspectable_QueryInterface( old, &IID_IDependencyObject, (void **)&la->old_focused );
            LIST_FOR_EACH_ENTRY_SAFE( e, next, &g_fm_lost_focus.handlers, struct xaml_event_entry, entry )
            {
                IEventHandler_FocusManagerLostFocusEventArgs *h = (IEventHandler_FocusManagerLostFocusEventArgs *)e->handler;
                if (h) IEventHandler_FocusManagerLostFocusEventArgs_Invoke( h, NULL, &la->IFocusManagerLostFocusEventArgs_iface );
            }
            IRoutedEventArgs_Release( &la->IRoutedEventArgs_iface );
        }
        IInspectable_Release( old );
    }
    if (elem)
    {
        struct xaml_input_args *ga = input_args_alloc( IAK_FM_GOT_FOCUS, RuntimeClass_Windows_UI_Xaml_Input_FocusManagerGotFocusEventArgs );
        if (ga)
        {
            struct xaml_event_entry *e, *next;
            IInspectable_QueryInterface( elem, &IID_IDependencyObject, (void **)&ga->new_focused );
            LIST_FOR_EACH_ENTRY_SAFE( e, next, &g_fm_got_focus.handlers, struct xaml_event_entry, entry )
            {
                IEventHandler_FocusManagerGotFocusEventArgs *h = (IEventHandler_FocusManagerGotFocusEventArgs *)e->handler;
                if (h) IEventHandler_FocusManagerGotFocusEventArgs_Invoke( h, NULL, &ga->IFocusManagerGotFocusEventArgs_iface );
            }
            IRoutedEventArgs_Release( &ga->IRoutedEventArgs_iface );
        }
    }
    return S_OK;
}

HRESULT xaml_focus_manager_get_focused( IInspectable **out )
{
    if (!out) return E_POINTER;
    *out = g_focused_element;
    if (*out) IInspectable_AddRef( *out );
    return S_OK;
}

/* FocusMovementResult & completed IAsyncOperation<FocusMovementResult*> */
struct xaml_focus_res { IFocusMovementResult IFocusMovementResult_iface; LONG ref; boolean succeeded; };
static inline struct xaml_focus_res *fmr_from_iface( IFocusMovementResult *i ) { return CONTAINING_RECORD( i, struct xaml_focus_res, IFocusMovementResult_iface ); }
static HRESULT WINAPI fmr_QI( IFocusMovementResult *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IFocusMovementResult ))
    { *o = i; InterlockedIncrement( &fmr_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fmr_AddRef( IFocusMovementResult *i ) { return InterlockedIncrement( &fmr_from_iface( i )->ref ); }
static ULONG WINAPI fmr_Release( IFocusMovementResult *i )
{ struct xaml_focus_res *f = fmr_from_iface( i ); ULONG ref = InterlockedDecrement( &f->ref ); if (!ref) free( f ); return ref; }
static HRESULT WINAPI fmr_GetIids( IFocusMovementResult *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fmr_GetRuntimeClassName( IFocusMovementResult *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Input_FocusMovementResult, wcslen( RuntimeClass_Windows_UI_Xaml_Input_FocusMovementResult ), n ); }
static HRESULT WINAPI fmr_GetTrustLevel( IFocusMovementResult *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fmr_get_Succeeded( IFocusMovementResult *i, boolean *v ) { *v = fmr_from_iface( i )->succeeded; return S_OK; }
static const IFocusMovementResultVtbl fmr_vtbl =
{ fmr_QI, fmr_AddRef, fmr_Release, fmr_GetIids, fmr_GetRuntimeClassName, fmr_GetTrustLevel, fmr_get_Succeeded };

struct xaml_focus_op
{
    IAsyncOperation_FocusMovementResult IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IFocusMovementResult *result;
    IAsyncOperationCompletedHandler_FocusMovementResult *handler;
};
static inline struct xaml_focus_op *fop_from_ao( IAsyncOperation_FocusMovementResult *i )
{ return CONTAINING_RECORD( i, struct xaml_focus_op, IAsyncOperation_iface ); }
static HRESULT WINAPI fop_QI( IAsyncOperation_FocusMovementResult *i, REFIID r, void **o )
{
    struct xaml_focus_op *op = fop_from_ao( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IAsyncOperation_FocusMovementResult ))
    { *o = &op->IAsyncOperation_iface; InterlockedIncrement( &op->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IAsyncInfo )) { *o = &op->IAsyncInfo_iface; InterlockedIncrement( &op->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fop_AddRef( IAsyncOperation_FocusMovementResult *i ) { return InterlockedIncrement( &fop_from_ao( i )->ref ); }
static ULONG WINAPI fop_Release( IAsyncOperation_FocusMovementResult *i )
{
    struct xaml_focus_op *op = fop_from_ao( i );
    ULONG ref = InterlockedDecrement( &op->ref );
    if (!ref)
    {
        if (op->result) IFocusMovementResult_Release( op->result );
        if (op->handler) IAsyncOperationCompletedHandler_FocusMovementResult_Release( op->handler );
        free( op );
    }
    return ref;
}
static HRESULT WINAPI fop_GetIids( IAsyncOperation_FocusMovementResult *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fop_GetRuntimeClassName( IAsyncOperation_FocusMovementResult *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Foundation.IAsyncOperation`1<Windows.UI.Xaml.Input.FocusMovementResult>", 79, n ); }
static HRESULT WINAPI fop_GetTrustLevel( IAsyncOperation_FocusMovementResult *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fop_put_Completed( IAsyncOperation_FocusMovementResult *i, IAsyncOperationCompletedHandler_FocusMovementResult *h )
{
    struct xaml_focus_op *op = fop_from_ao( i );
    if (op->handler) IAsyncOperationCompletedHandler_FocusMovementResult_Release( op->handler );
    op->handler = h;
    if (h)
    {
        IAsyncOperationCompletedHandler_FocusMovementResult_AddRef( h );
        IAsyncOperationCompletedHandler_FocusMovementResult_Invoke( h, i, Completed );
    }
    return S_OK;
}
static HRESULT WINAPI fop_get_Completed( IAsyncOperation_FocusMovementResult *i, IAsyncOperationCompletedHandler_FocusMovementResult **h )
{
    struct xaml_focus_op *op = fop_from_ao( i );
    *h = op->handler;
    if (*h) IAsyncOperationCompletedHandler_FocusMovementResult_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI fop_GetResults( IAsyncOperation_FocusMovementResult *i, IFocusMovementResult **res )
{
    struct xaml_focus_op *op = fop_from_ao( i );
    *res = op->result;
    if (*res) IFocusMovementResult_AddRef( *res );
    return S_OK;
}
static const IAsyncOperation_FocusMovementResultVtbl fop_vtbl =
{ fop_QI, fop_AddRef, fop_Release, fop_GetIids, fop_GetRuntimeClassName, fop_GetTrustLevel, fop_put_Completed, fop_get_Completed, fop_GetResults };

DEFINE_IINSPECTABLE_( fopi, IAsyncInfo, struct xaml_focus_op, fopi_from_ai, IAsyncInfo_iface, &impl->IAsyncOperation_iface )
static HRESULT WINAPI fopi_get_Id( IAsyncInfo *i, UINT32 *id ) { *id = 1; return S_OK; }
static HRESULT WINAPI fopi_get_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = Completed; return S_OK; }
static HRESULT WINAPI fopi_get_Err( IAsyncInfo *i, HRESULT *hr ) { *hr = S_OK; return S_OK; }
static HRESULT WINAPI fopi_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI fopi_Close( IAsyncInfo *i ) { return S_OK; }
static const IAsyncInfoVtbl fopi_vtbl =
{ fopi_QueryInterface, fopi_AddRef, fopi_Release, fopi_GetIids, fopi_GetRuntimeClassName, fopi_GetTrustLevel, fopi_get_Id, fopi_get_Status, fopi_get_Err, fopi_Cancel, fopi_Close };

static HRESULT create_focus_op( boolean succeeded, IAsyncOperation_FocusMovementResult **out )
{
    struct xaml_focus_res *res;
    struct xaml_focus_op *op;
    if (!out) return E_POINTER;
    res = calloc( 1, sizeof(*res) );
    op = calloc( 1, sizeof(*op) );
    if (!res || !op) { free( res ); free( op ); return E_OUTOFMEMORY; }
    res->IFocusMovementResult_iface.lpVtbl = &fmr_vtbl;
    res->ref = 1;
    res->succeeded = succeeded;
    op->IAsyncOperation_iface.lpVtbl = &fop_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &fopi_vtbl;
    op->ref = 1;
    op->result = &res->IFocusMovementResult_iface;
    *out = &op->IAsyncOperation_iface;
    return S_OK;
}

/* FindNextElementOptions */
struct xaml_find_opts
{
    IFindNextElementOptions IFindNextElementOptions_iface;
    LONG ref;
    IDependencyObject *search_root;
    Rect exclusion_rect;
    Rect hint_rect;
    XYFocusNavigationStrategy strategy;
};
static inline struct xaml_find_opts *fno_from_iface( IFindNextElementOptions *i ) { return CONTAINING_RECORD( i, struct xaml_find_opts, IFindNextElementOptions_iface ); }
static HRESULT WINAPI fno_QI( IFindNextElementOptions *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IFindNextElementOptions ))
    { *o = i; InterlockedIncrement( &fno_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI fno_AddRef( IFindNextElementOptions *i ) { return InterlockedIncrement( &fno_from_iface( i )->ref ); }
static ULONG WINAPI fno_Release( IFindNextElementOptions *i )
{
    struct xaml_find_opts *f = fno_from_iface( i );
    ULONG ref = InterlockedDecrement( &f->ref );
    if (!ref) { if (f->search_root) IDependencyObject_Release( f->search_root ); free( f ); }
    return ref;
}
static HRESULT WINAPI fno_GetIids( IFindNextElementOptions *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI fno_GetRuntimeClassName( IFindNextElementOptions *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Input_FindNextElementOptions, wcslen( RuntimeClass_Windows_UI_Xaml_Input_FindNextElementOptions ), n ); }
static HRESULT WINAPI fno_GetTrustLevel( IFindNextElementOptions *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI fno_get_SR( IFindNextElementOptions *i, IDependencyObject **v ) { struct xaml_find_opts *f = fno_from_iface( i ); *v = f->search_root; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI fno_put_SR( IFindNextElementOptions *i, IDependencyObject *v ) { struct xaml_find_opts *f = fno_from_iface( i ); if (f->search_root) IDependencyObject_Release( f->search_root ); f->search_root = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI fno_get_ER( IFindNextElementOptions *i, Rect *v ) { *v = fno_from_iface( i )->exclusion_rect; return S_OK; }
static HRESULT WINAPI fno_put_ER( IFindNextElementOptions *i, Rect v ) { fno_from_iface( i )->exclusion_rect = v; return S_OK; }
static HRESULT WINAPI fno_get_HR( IFindNextElementOptions *i, Rect *v ) { *v = fno_from_iface( i )->hint_rect; return S_OK; }
static HRESULT WINAPI fno_put_HR( IFindNextElementOptions *i, Rect v ) { fno_from_iface( i )->hint_rect = v; return S_OK; }
static HRESULT WINAPI fno_get_St( IFindNextElementOptions *i, XYFocusNavigationStrategy *v ) { *v = fno_from_iface( i )->strategy; return S_OK; }
static HRESULT WINAPI fno_put_St( IFindNextElementOptions *i, XYFocusNavigationStrategy v ) { fno_from_iface( i )->strategy = v; return S_OK; }
static const IFindNextElementOptionsVtbl fno_vtbl =
{ fno_QI, fno_AddRef, fno_Release, fno_GetIids, fno_GetRuntimeClassName, fno_GetTrustLevel, fno_get_SR, fno_put_SR, fno_get_ER, fno_put_ER, fno_get_HR, fno_put_HR, fno_get_St, fno_put_St };

static HRESULT WINAPI fno_f_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_find_opts *f = calloc( 1, sizeof(*f) );
    if (!f) return E_OUTOFMEMORY;
    f->IFindNextElementOptions_iface.lpVtbl = &fno_vtbl;
    f->ref = 1;
    *out = (IInspectable *)&f->IFindNextElementOptions_iface;
    return S_OK;
}
static const IActivationFactoryVtbl fno_f_vtbl =
{ id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, fno_f_Act };
static IActivationFactory fno_factory = { &fno_f_vtbl };

/* FocusManager Factory & Statics 1..7 */
struct fm_factory
{
    IActivationFactory IActivationFactory_iface;
    IFocusManagerStatics IFocusManagerStatics_iface;
    IFocusManagerStatics2 IFocusManagerStatics2_iface;
    IFocusManagerStatics3 IFocusManagerStatics3_iface;
    IFocusManagerStatics4 IFocusManagerStatics4_iface;
    IFocusManagerStatics5 IFocusManagerStatics5_iface;
    IFocusManagerStatics6 IFocusManagerStatics6_iface;
    IFocusManagerStatics7 IFocusManagerStatics7_iface;
};
static inline struct fm_factory *fmf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct fm_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fmf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct fm_factory *f = fmf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics )) { *o = &f->IFocusManagerStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics2 )) { *o = &f->IFocusManagerStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics3 )) { *o = &f->IFocusManagerStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics4 )) { *o = &f->IFocusManagerStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics5 )) { *o = &f->IFocusManagerStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics6 )) { *o = &f->IFocusManagerStatics6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFocusManagerStatics7 )) { *o = &f->IFocusManagerStatics7_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl fmf_vtbl =
{ fmf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };

DEFINE_IINSPECTABLE( fm1, IFocusManagerStatics, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm1_GetFocused( IFocusManagerStatics *i, IInspectable **res ) { return xaml_focus_manager_get_focused( res ); }
static const IFocusManagerStaticsVtbl fm1_vtbl = { fm1_QueryInterface, fm1_AddRef, fm1_Release, fm1_GetIids, fm1_GetRuntimeClassName, fm1_GetTrustLevel, fm1_GetFocused };

DEFINE_IINSPECTABLE( fm2, IFocusManagerStatics2, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm2_TryMove( IFocusManagerStatics2 *i, FocusNavigationDirection dir, boolean *res ) { *res = FALSE; return S_OK; }
static const IFocusManagerStatics2Vtbl fm2_vtbl = { fm2_QueryInterface, fm2_AddRef, fm2_Release, fm2_GetIids, fm2_GetRuntimeClassName, fm2_GetTrustLevel, fm2_TryMove };

DEFINE_IINSPECTABLE( fm3, IFocusManagerStatics3, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm3_FindNext( IFocusManagerStatics3 *i, FocusNavigationDirection dir, IUIElement **res ) { *res = NULL; return S_OK; }
static HRESULT WINAPI fm3_FindNextH( IFocusManagerStatics3 *i, FocusNavigationDirection dir, Rect hint, IUIElement **res ) { *res = NULL; return S_OK; }
static const IFocusManagerStatics3Vtbl fm3_vtbl = { fm3_QueryInterface, fm3_AddRef, fm3_Release, fm3_GetIids, fm3_GetRuntimeClassName, fm3_GetTrustLevel, fm3_FindNext, fm3_FindNextH };

DEFINE_IINSPECTABLE( fm4, IFocusManagerStatics4, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm4_TryMoveOpt( IFocusManagerStatics4 *i, FocusNavigationDirection dir, IFindNextElementOptions *opt, boolean *res ) { *res = FALSE; return S_OK; }
static HRESULT WINAPI fm4_FindNext( IFocusManagerStatics4 *i, FocusNavigationDirection dir, IDependencyObject **res ) { *res = NULL; return S_OK; }
static HRESULT WINAPI fm4_FindFirst( IFocusManagerStatics4 *i, IDependencyObject *scope, IDependencyObject **res ) { *res = NULL; return S_OK; }
static HRESULT WINAPI fm4_FindLast( IFocusManagerStatics4 *i, IDependencyObject *scope, IDependencyObject **res ) { *res = NULL; return S_OK; }
static HRESULT WINAPI fm4_FindNextOpt( IFocusManagerStatics4 *i, FocusNavigationDirection dir, IFindNextElementOptions *opt, IDependencyObject **res ) { *res = NULL; return S_OK; }
static const IFocusManagerStatics4Vtbl fm4_vtbl = { fm4_QueryInterface, fm4_AddRef, fm4_Release, fm4_GetIids, fm4_GetRuntimeClassName, fm4_GetTrustLevel, fm4_TryMoveOpt, fm4_FindNext, fm4_FindFirst, fm4_FindLast, fm4_FindNextOpt };

DEFINE_IINSPECTABLE( fm5, IFocusManagerStatics5, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm5_TryFocusAsync( IFocusManagerStatics5 *i, IDependencyObject *el, FocusState val, IAsyncOperation_FocusMovementResult **res )
{
    if (el) xaml_focus_manager_set_focused( (IInspectable *)el );
    return create_focus_op( el != NULL, res );
}
static HRESULT WINAPI fm5_TryMoveAsync( IFocusManagerStatics5 *i, FocusNavigationDirection dir, IAsyncOperation_FocusMovementResult **res )
{ return create_focus_op( FALSE, res ); }
static HRESULT WINAPI fm5_TryMoveOptAsync( IFocusManagerStatics5 *i, FocusNavigationDirection dir, IFindNextElementOptions *opt, IAsyncOperation_FocusMovementResult **res )
{ return create_focus_op( FALSE, res ); }
static const IFocusManagerStatics5Vtbl fm5_vtbl = { fm5_QueryInterface, fm5_AddRef, fm5_Release, fm5_GetIids, fm5_GetRuntimeClassName, fm5_GetTrustLevel, fm5_TryFocusAsync, fm5_TryMoveAsync, fm5_TryMoveOptAsync };

DEFINE_IINSPECTABLE( fm6, IFocusManagerStatics6, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm6_add_GF( IFocusManagerStatics6 *i, IEventHandler_FocusManagerGotFocusEventArgs *h, EventRegistrationToken *t ) { ensure_fm_init(); return xaml_event_list_add( &g_fm_got_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI fm6_rem_GF( IFocusManagerStatics6 *i, EventRegistrationToken t ) { ensure_fm_init(); return xaml_event_list_remove( &g_fm_got_focus, t ); }
static HRESULT WINAPI fm6_add_LF( IFocusManagerStatics6 *i, IEventHandler_FocusManagerLostFocusEventArgs *h, EventRegistrationToken *t ) { ensure_fm_init(); return xaml_event_list_add( &g_fm_lost_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI fm6_rem_LF( IFocusManagerStatics6 *i, EventRegistrationToken t ) { ensure_fm_init(); return xaml_event_list_remove( &g_fm_lost_focus, t ); }
static HRESULT WINAPI fm6_add_Ging( IFocusManagerStatics6 *i, IEventHandler_GettingFocusEventArgs *h, EventRegistrationToken *t ) { ensure_fm_init(); return xaml_event_list_add( &g_fm_getting_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI fm6_rem_Ging( IFocusManagerStatics6 *i, EventRegistrationToken t ) { ensure_fm_init(); return xaml_event_list_remove( &g_fm_getting_focus, t ); }
static HRESULT WINAPI fm6_add_Ling( IFocusManagerStatics6 *i, IEventHandler_LosingFocusEventArgs *h, EventRegistrationToken *t ) { ensure_fm_init(); return xaml_event_list_add( &g_fm_losing_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI fm6_rem_Ling( IFocusManagerStatics6 *i, EventRegistrationToken t ) { ensure_fm_init(); return xaml_event_list_remove( &g_fm_losing_focus, t ); }
static const IFocusManagerStatics6Vtbl fm6_vtbl = { fm6_QueryInterface, fm6_AddRef, fm6_Release, fm6_GetIids, fm6_GetRuntimeClassName, fm6_GetTrustLevel, fm6_add_GF, fm6_rem_GF, fm6_add_LF, fm6_rem_LF, fm6_add_Ging, fm6_rem_Ging, fm6_add_Ling, fm6_rem_Ling };

DEFINE_IINSPECTABLE( fm7, IFocusManagerStatics7, struct fm_factory, IActivationFactory_iface )
static HRESULT WINAPI fm7_GetFocusedRoot( IFocusManagerStatics7 *i, IXamlRoot *xr, IInspectable **res ) { return xaml_focus_manager_get_focused( res ); }
static const IFocusManagerStatics7Vtbl fm7_vtbl = { fm7_QueryInterface, fm7_AddRef, fm7_Release, fm7_GetIids, fm7_GetRuntimeClassName, fm7_GetTrustLevel, fm7_GetFocusedRoot };

static struct fm_factory fm_factory_inst = { { &fmf_vtbl }, { &fm1_vtbl }, { &fm2_vtbl }, { &fm3_vtbl }, { &fm4_vtbl }, { &fm5_vtbl }, { &fm6_vtbl }, { &fm7_vtbl } };

/* ============================================================================
 * KeyboardAccelerator, XamlUICommand & StandardUICommand (All Composable DOs!)
 * ============================================================================ */
struct xaml_kb_accel
{
    struct xaml_object obj;
    IKeyboardAccelerator IKeyboardAccelerator_iface;
    VirtualKey key;
    VirtualKeyModifiers modifiers;
    boolean is_enabled;
    IDependencyObject *scope_owner;
    struct xaml_event_list ev_invoked;
};
static inline struct xaml_kb_accel *ka_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_kb_accel, obj ); }
static HRESULT ka_qi_hook( struct xaml_object *o, REFIID r, void **out )
{ if (IsEqualGUID( r, &IID_IKeyboardAccelerator )) { *out = &ka_from_obj( o )->IKeyboardAccelerator_iface; return S_OK; } return E_NOINTERFACE; }
static void ka_destroy_hook( struct xaml_object *o )
{
    struct xaml_kb_accel *k = ka_from_obj( o );
    if (k->scope_owner) IDependencyObject_Release( k->scope_owner );
    xaml_event_list_destroy( &k->ev_invoked );
}
static const struct xaml_vtable_hooks ka_hooks = { &xaml_dependency_object_hooks, ka_qi_hook, ka_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( ka, IKeyboardAccelerator, struct xaml_kb_accel, &impl->obj )
static HRESULT WINAPI ka_get_Key( IKeyboardAccelerator *i, VirtualKey *v ) { *v = impl_from_IKeyboardAccelerator( i )->key; return S_OK; }
static HRESULT WINAPI ka_put_Key( IKeyboardAccelerator *i, VirtualKey v ) { impl_from_IKeyboardAccelerator( i )->key = v; return S_OK; }
static HRESULT WINAPI ka_get_Mods( IKeyboardAccelerator *i, VirtualKeyModifiers *v ) { *v = impl_from_IKeyboardAccelerator( i )->modifiers; return S_OK; }
static HRESULT WINAPI ka_put_Mods( IKeyboardAccelerator *i, VirtualKeyModifiers v ) { impl_from_IKeyboardAccelerator( i )->modifiers = v; return S_OK; }
static HRESULT WINAPI ka_get_En( IKeyboardAccelerator *i, boolean *v ) { *v = impl_from_IKeyboardAccelerator( i )->is_enabled; return S_OK; }
static HRESULT WINAPI ka_put_En( IKeyboardAccelerator *i, boolean v ) { impl_from_IKeyboardAccelerator( i )->is_enabled = v; return S_OK; }
static HRESULT WINAPI ka_get_Scope( IKeyboardAccelerator *i, IDependencyObject **v ) { struct xaml_kb_accel *k = impl_from_IKeyboardAccelerator( i ); *v = k->scope_owner; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI ka_put_Scope( IKeyboardAccelerator *i, IDependencyObject *v ) { struct xaml_kb_accel *k = impl_from_IKeyboardAccelerator( i ); if (k->scope_owner) IDependencyObject_Release( k->scope_owner ); k->scope_owner = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI ka_add_Inv( IKeyboardAccelerator *i, ITypedEventHandler_KeyboardAccelerator_KeyboardAcceleratorInvokedEventArgs *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IKeyboardAccelerator( i )->ev_invoked, (IUnknown *)h, t ); }
static HRESULT WINAPI ka_rem_Inv( IKeyboardAccelerator *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IKeyboardAccelerator( i )->ev_invoked, t ); }
static const IKeyboardAcceleratorVtbl ka_vtbl =
{ ka_QueryInterface, ka_AddRef, ka_Release, ka_GetIids, ka_GetRuntimeClassName, ka_GetTrustLevel, ka_get_Key, ka_put_Key, ka_get_Mods, ka_put_Mods, ka_get_En, ka_put_En, ka_get_Scope, ka_put_Scope, ka_add_Inv, ka_rem_Inv };

struct ka_factory { IActivationFactory IActivationFactory_iface; IKeyboardAcceleratorFactory IFactory_iface; IKeyboardAcceleratorStatics IStatics_iface; };
static inline struct ka_factory *kaf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ka_factory, IActivationFactory_iface ); }
static HRESULT WINAPI kaf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ka_factory *f = kaf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IKeyboardAcceleratorFactory )) { *o = &f->IFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IKeyboardAcceleratorStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static struct xaml_kb_accel *ka_alloc( IInspectable *outer )
{
    struct xaml_kb_accel *k = calloc( 1, sizeof(*k) );
    if (!k) return NULL;
    xaml_object_init( &k->obj, XAML_CLASS_KEYBOARD_ACCELERATOR, RuntimeClass_Windows_UI_Xaml_Input_KeyboardAccelerator, &ka_hooks, outer );
    k->IKeyboardAccelerator_iface.lpVtbl = &ka_vtbl;
    k->is_enabled = TRUE;
    xaml_event_list_init( &k->ev_invoked );
    return k;
}
static HRESULT WINAPI kaf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_kb_accel *k = ka_alloc( NULL ); if (!k) return E_OUTOFMEMORY; *out = (IInspectable *)&k->IKeyboardAccelerator_iface; return S_OK; }
static const IActivationFactoryVtbl kaf_vtbl =
{ kaf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, kaf_Act };
DEFINE_IINSPECTABLE_( kaf_cf, IKeyboardAcceleratorFactory, struct ka_factory, kaf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI kaf_cf_Create( IKeyboardAcceleratorFactory *i, IInspectable *outer, IInspectable **inner, IKeyboardAccelerator **out )
{
    struct xaml_kb_accel *k;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    k = ka_alloc( outer );
    if (!k) return E_OUTOFMEMORY;
    if (inner) { *inner = &k->obj.inner_inspectable; *out = &k->IKeyboardAccelerator_iface; IInspectable_AddRef( k->obj.outer ); }
    else *out = &k->IKeyboardAccelerator_iface;
    return S_OK;
}
static const IKeyboardAcceleratorFactoryVtbl kaf_cf_vtbl = { kaf_cf_QueryInterface, kaf_cf_AddRef, kaf_cf_Release, kaf_cf_GetIids, kaf_cf_GetRuntimeClassName, kaf_cf_GetTrustLevel, kaf_cf_Create };
DEFINE_IINSPECTABLE_( kaf_st, IKeyboardAcceleratorStatics, struct ka_factory, kaf_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI kaf_st_K( IKeyboardAcceleratorStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ka_key, v ); }
static HRESULT WINAPI kaf_st_M( IKeyboardAcceleratorStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ka_modifiers, v ); }
static HRESULT WINAPI kaf_st_E( IKeyboardAcceleratorStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ka_is_enabled, v ); }
static HRESULT WINAPI kaf_st_S( IKeyboardAcceleratorStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ka_scope_owner, v ); }
static const IKeyboardAcceleratorStaticsVtbl kaf_st_vtbl = { kaf_st_QueryInterface, kaf_st_AddRef, kaf_st_Release, kaf_st_GetIids, kaf_st_GetRuntimeClassName, kaf_st_GetTrustLevel, kaf_st_K, kaf_st_M, kaf_st_E, kaf_st_S };
static struct ka_factory ka_factory_inst = { { &kaf_vtbl }, { &kaf_cf_vtbl }, { &kaf_st_vtbl } };

/* XamlUICommand & StandardUICommand */
struct xaml_ui_cmd
{
    struct xaml_object obj;
    IXamlUICommand IXamlUICommand_iface;
    ICommand ICommand_iface;
    IStandardUICommand IStandardUICommand_iface;
    IStandardUICommand2 IStandardUICommand2_iface;

    HSTRING label;
    IIconSource *icon_source;
    IVector_KeyboardAccelerator *kaccels;
    HSTRING access_key;
    HSTRING description;
    ICommand *command;
    StandardUICommandKind kind;
    struct xaml_event_list ev_exec_req;
    struct xaml_event_list ev_can_exec_req;
    struct xaml_event_list ev_can_exec_changed;
};
static inline struct xaml_ui_cmd *xuc_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_ui_cmd, obj ); }
static HRESULT xuc_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_ui_cmd *c = xuc_from_obj( o );
    if (IsEqualGUID( r, &IID_IXamlUICommand )) { *out = &c->IXamlUICommand_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICommand )) { *out = &c->ICommand_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_STANDARD_UI_COMMAND)
    {
        if (IsEqualGUID( r, &IID_IStandardUICommand )) { *out = &c->IStandardUICommand_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IStandardUICommand2 )) { *out = &c->IStandardUICommand2_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}
static void xuc_destroy_hook( struct xaml_object *o )
{
    struct xaml_ui_cmd *c = xuc_from_obj( o );
    if (c->label) WindowsDeleteString( c->label );
    if (c->icon_source) IIconSource_Release( c->icon_source );
    if (c->kaccels) IVector_KeyboardAccelerator_Release( c->kaccels );
    if (c->access_key) WindowsDeleteString( c->access_key );
    if (c->description) WindowsDeleteString( c->description );
    if (c->command) ICommand_Release( c->command );
    xaml_event_list_destroy( &c->ev_exec_req );
    xaml_event_list_destroy( &c->ev_can_exec_req );
    xaml_event_list_destroy( &c->ev_can_exec_changed );
}
static const struct xaml_vtable_hooks xuc_hooks = { &xaml_dependency_object_hooks, xuc_qi_hook, xuc_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( xuc, IXamlUICommand, struct xaml_ui_cmd, &impl->obj )
static HRESULT WINAPI xuc_get_Label( IXamlUICommand *i, HSTRING *v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); *v = NULL; return c->label ? WindowsDuplicateString( c->label, v ) : S_OK; }
static HRESULT WINAPI xuc_put_Label( IXamlUICommand *i, HSTRING v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); if (c->label) WindowsDeleteString( c->label ); c->label = NULL; return v ? WindowsDuplicateString( v, &c->label ) : S_OK; }
static HRESULT WINAPI xuc_get_Icon( IXamlUICommand *i, IIconSource **v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); *v = c->icon_source; if (*v) IIconSource_AddRef( *v ); return S_OK; }
static HRESULT WINAPI xuc_put_Icon( IXamlUICommand *i, IIconSource *v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); if (c->icon_source) IIconSource_Release( c->icon_source ); c->icon_source = v; if (v) IIconSource_AddRef( v ); return S_OK; }
static HRESULT WINAPI xuc_get_KA( IXamlUICommand *i, IVector_KeyboardAccelerator **v )
{
    struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i );
    if (!c->kaccels) kavec_create( &c->kaccels );
    *v = c->kaccels;
    if (*v) IVector_KeyboardAccelerator_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI xuc_get_AK( IXamlUICommand *i, HSTRING *v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); *v = NULL; return c->access_key ? WindowsDuplicateString( c->access_key, v ) : S_OK; }
static HRESULT WINAPI xuc_put_AK( IXamlUICommand *i, HSTRING v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); if (c->access_key) WindowsDeleteString( c->access_key ); c->access_key = NULL; return v ? WindowsDuplicateString( v, &c->access_key ) : S_OK; }
static HRESULT WINAPI xuc_get_Desc( IXamlUICommand *i, HSTRING *v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); *v = NULL; return c->description ? WindowsDuplicateString( c->description, v ) : S_OK; }
static HRESULT WINAPI xuc_put_Desc( IXamlUICommand *i, HSTRING v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); if (c->description) WindowsDeleteString( c->description ); c->description = NULL; return v ? WindowsDuplicateString( v, &c->description ) : S_OK; }
static HRESULT WINAPI xuc_get_Cmd( IXamlUICommand *i, ICommand **v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); *v = c->command; if (*v) ICommand_AddRef( *v ); return S_OK; }
static HRESULT WINAPI xuc_put_Cmd( IXamlUICommand *i, ICommand *v ) { struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i ); if (c->command) ICommand_Release( c->command ); c->command = v; if (v) ICommand_AddRef( v ); return S_OK; }
static HRESULT WINAPI xuc_add_Exec( IXamlUICommand *i, ITypedEventHandler_XamlUICommand_ExecuteRequestedEventArgs *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IXamlUICommand( i )->ev_exec_req, (IUnknown *)h, t ); }
static HRESULT WINAPI xuc_rem_Exec( IXamlUICommand *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IXamlUICommand( i )->ev_exec_req, t ); }
static HRESULT WINAPI xuc_add_CanExec( IXamlUICommand *i, ITypedEventHandler_XamlUICommand_CanExecuteRequestedEventArgs *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IXamlUICommand( i )->ev_can_exec_req, (IUnknown *)h, t ); }
static HRESULT WINAPI xuc_rem_CanExec( IXamlUICommand *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IXamlUICommand( i )->ev_can_exec_req, t ); }
static HRESULT WINAPI xuc_Notify( IXamlUICommand *i )
{
    struct xaml_ui_cmd *c = impl_from_IXamlUICommand( i );
    struct xaml_event_entry *e, *next;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &c->ev_can_exec_changed.handlers, struct xaml_event_entry, entry )
    {
        IEventHandler_IInspectable *h = (IEventHandler_IInspectable *)e->handler;
        if (h) IEventHandler_IInspectable_Invoke( h, c->obj.outer, NULL );
    }
    return S_OK;
}
static const IXamlUICommandVtbl xuc_vtbl =
{
    xuc_QueryInterface, xuc_AddRef, xuc_Release, xuc_GetIids, xuc_GetRuntimeClassName, xuc_GetTrustLevel,
    xuc_get_Label, xuc_put_Label, xuc_get_Icon, xuc_put_Icon, xuc_get_KA, xuc_get_AK, xuc_put_AK,
    xuc_get_Desc, xuc_put_Desc, xuc_get_Cmd, xuc_put_Cmd, xuc_add_Exec, xuc_rem_Exec, xuc_add_CanExec, xuc_rem_CanExec, xuc_Notify
};

DEFINE_XAML_IINSPECTABLE( cmd, ICommand, struct xaml_ui_cmd, &impl->obj )
static HRESULT WINAPI cmd_add_CEC( ICommand *i, IEventHandler_IInspectable *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_ICommand( i )->ev_can_exec_changed, (IUnknown *)h, t ); }
static HRESULT WINAPI cmd_rem_CEC( ICommand *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_ICommand( i )->ev_can_exec_changed, t ); }
static HRESULT WINAPI cmd_CanExec( ICommand *i, IInspectable *param, boolean *res )
{
    struct xaml_ui_cmd *c = impl_from_ICommand( i );
    if (c->command) return ICommand_CanExecute( c->command, param, res );
    *res = TRUE;
    return S_OK;
}
static HRESULT WINAPI cmd_Exec( ICommand *i, IInspectable *param )
{
    struct xaml_ui_cmd *c = impl_from_ICommand( i );
    if (c->command) ICommand_Execute( c->command, param );
    if (!list_empty( &c->ev_exec_req.handlers ))
    {
        struct xaml_input_args *a = input_args_alloc( IAK_EXEC_REQ, RuntimeClass_Windows_UI_Xaml_Input_ExecuteRequestedEventArgs );
        if (a)
        {
            struct xaml_event_entry *e, *next;
            a->parameter = param;
            if (param) IInspectable_AddRef( param );
            LIST_FOR_EACH_ENTRY_SAFE( e, next, &c->ev_exec_req.handlers, struct xaml_event_entry, entry )
            {
                ITypedEventHandler_XamlUICommand_ExecuteRequestedEventArgs *h = (ITypedEventHandler_XamlUICommand_ExecuteRequestedEventArgs *)e->handler;
                if (h) ITypedEventHandler_XamlUICommand_ExecuteRequestedEventArgs_Invoke( h, &c->IXamlUICommand_iface, &a->IExecuteRequestedEventArgs_iface );
            }
            IRoutedEventArgs_Release( &a->IRoutedEventArgs_iface );
        }
    }
    return S_OK;
}
static const ICommandVtbl cmd_vtbl = { cmd_QueryInterface, cmd_AddRef, cmd_Release, cmd_GetIids, cmd_GetRuntimeClassName, cmd_GetTrustLevel, cmd_add_CEC, cmd_rem_CEC, cmd_CanExec, cmd_Exec };

static void apply_standard_cmd_kind( struct xaml_ui_cmd *c, StandardUICommandKind kind )
{
    static const WCHAR *labels[] =
    {
        L"", L"Cut", L"Copy", L"Paste", L"Select All", L"Delete", L"Share", L"Save",
        L"Open", L"Close", L"Pause", L"Play", L"Stop", L"Forward", L"Backward", L"Undo", L"Redo"
    };
    c->kind = kind;
    if ((UINT32)kind < ARRAY_SIZE( labels ) && labels[kind][0])
    {
        if (c->label) WindowsDeleteString( c->label );
        WindowsCreateString( labels[kind], wcslen( labels[kind] ), &c->label );
    }
}

DEFINE_XAML_IINSPECTABLE( suc, IStandardUICommand, struct xaml_ui_cmd, &impl->obj )
static HRESULT WINAPI suc_get_Kind( IStandardUICommand *i, StandardUICommandKind *v ) { *v = impl_from_IStandardUICommand( i )->kind; return S_OK; }
static const IStandardUICommandVtbl suc_vtbl = { suc_QueryInterface, suc_AddRef, suc_Release, suc_GetIids, suc_GetRuntimeClassName, suc_GetTrustLevel, suc_get_Kind };

DEFINE_XAML_IINSPECTABLE( suc2, IStandardUICommand2, struct xaml_ui_cmd, &impl->obj )
static HRESULT WINAPI suc2_put_Kind( IStandardUICommand2 *i, StandardUICommandKind v ) { apply_standard_cmd_kind( impl_from_IStandardUICommand2( i ), v ); return S_OK; }
static const IStandardUICommand2Vtbl suc2_vtbl = { suc2_QueryInterface, suc2_AddRef, suc2_Release, suc2_GetIids, suc2_GetRuntimeClassName, suc2_GetTrustLevel, suc2_put_Kind };

static struct xaml_ui_cmd *xuc_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_ui_cmd *c = calloc( 1, sizeof(*c) );
    if (!c) return NULL;
    xaml_object_init( &c->obj, cid, rclass, &xuc_hooks, outer );
    c->IXamlUICommand_iface.lpVtbl = &xuc_vtbl;
    c->ICommand_iface.lpVtbl = &cmd_vtbl;
    c->IStandardUICommand_iface.lpVtbl = &suc_vtbl;
    c->IStandardUICommand2_iface.lpVtbl = &suc2_vtbl;
    xaml_event_list_init( &c->ev_exec_req );
    xaml_event_list_init( &c->ev_can_exec_req );
    xaml_event_list_init( &c->ev_can_exec_changed );
    return c;
}

struct xuc_factory { IActivationFactory IActivationFactory_iface; IXamlUICommandFactory IFactory_iface; IXamlUICommandStatics IStatics_iface; };
static inline struct xuc_factory *xucf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xuc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xucf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xuc_factory *f = xucf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlUICommandFactory )) { *o = &f->IFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlUICommandStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI xucf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_ui_cmd *c = xuc_alloc( XAML_CLASS_XAML_UI_COMMAND, RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, NULL ); if (!c) return E_OUTOFMEMORY; *out = (IInspectable *)&c->IXamlUICommand_iface; return S_OK; }
static const IActivationFactoryVtbl xucf_vtbl = { xucf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xucf_Act };
DEFINE_IINSPECTABLE_( xucf_cf, IXamlUICommandFactory, struct xuc_factory, xucf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI xucf_cf_Create( IXamlUICommandFactory *i, IInspectable *outer, IInspectable **inner, IXamlUICommand **out )
{
    struct xaml_ui_cmd *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = xuc_alloc( XAML_CLASS_XAML_UI_COMMAND, RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, outer );
    if (!c) return E_OUTOFMEMORY;
    if (inner) { *inner = &c->obj.inner_inspectable; *out = &c->IXamlUICommand_iface; IInspectable_AddRef( c->obj.outer ); }
    else *out = &c->IXamlUICommand_iface;
    return S_OK;
}
static const IXamlUICommandFactoryVtbl xucf_cf_vtbl = { xucf_cf_QueryInterface, xucf_cf_AddRef, xucf_cf_Release, xucf_cf_GetIids, xucf_cf_GetRuntimeClassName, xucf_cf_GetTrustLevel, xucf_cf_Create };
DEFINE_IINSPECTABLE_( xucf_st, IXamlUICommandStatics, struct xuc_factory, xucf_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI xucf_st_L( IXamlUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xuc_label, v ); }
static HRESULT WINAPI xucf_st_I( IXamlUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xuc_icon_source, v ); }
static HRESULT WINAPI xucf_st_K( IXamlUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xuc_kaccels, v ); }
static HRESULT WINAPI xucf_st_A( IXamlUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xuc_access_key, v ); }
static HRESULT WINAPI xucf_st_D( IXamlUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xuc_description, v ); }
static HRESULT WINAPI xucf_st_C( IXamlUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xuc_command, v ); }
static const IXamlUICommandStaticsVtbl xucf_st_vtbl = { xucf_st_QueryInterface, xucf_st_AddRef, xucf_st_Release, xucf_st_GetIids, xucf_st_GetRuntimeClassName, xucf_st_GetTrustLevel, xucf_st_L, xucf_st_I, xucf_st_K, xucf_st_A, xucf_st_D, xucf_st_C };
static struct xuc_factory xuc_factory_inst = { { &xucf_vtbl }, { &xucf_cf_vtbl }, { &xucf_st_vtbl } };

struct suc_factory { IActivationFactory IActivationFactory_iface; IStandardUICommandFactory IFactory_iface; IStandardUICommandStatics IStatics_iface; };
static inline struct suc_factory *sucf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct suc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sucf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct suc_factory *f = sucf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStandardUICommandFactory )) { *o = &f->IFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IStandardUICommandStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI sucf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_ui_cmd *c = xuc_alloc( XAML_CLASS_STANDARD_UI_COMMAND, RuntimeClass_Windows_UI_Xaml_Input_StandardUICommand, NULL ); if (!c) return E_OUTOFMEMORY; *out = (IInspectable *)&c->IStandardUICommand_iface; return S_OK; }
static const IActivationFactoryVtbl sucf_vtbl = { sucf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, sucf_Act };
DEFINE_IINSPECTABLE_( sucf_cf, IStandardUICommandFactory, struct suc_factory, sucf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI sucf_cf_Create( IStandardUICommandFactory *i, IInspectable *outer, IInspectable **inner, IStandardUICommand **out )
{
    struct xaml_ui_cmd *c;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    c = xuc_alloc( XAML_CLASS_STANDARD_UI_COMMAND, RuntimeClass_Windows_UI_Xaml_Input_StandardUICommand, outer );
    if (!c) return E_OUTOFMEMORY;
    if (inner) { *inner = &c->obj.inner_inspectable; *out = &c->IStandardUICommand_iface; IInspectable_AddRef( c->obj.outer ); }
    else *out = &c->IStandardUICommand_iface;
    return S_OK;
}
static HRESULT WINAPI sucf_cf_CreateKind( IStandardUICommandFactory *i, StandardUICommandKind kind, IInspectable *outer, IInspectable **inner, IStandardUICommand **out )
{
    HRESULT hr = sucf_cf_Create( i, outer, inner, out );
    if (SUCCEEDED(hr) && *out)
    {
        struct xaml_object *o = xaml_object_from_inspectable( (IInspectable *)*out );
        if (o) apply_standard_cmd_kind( xuc_from_obj( o ), kind );
    }
    return hr;
}
static const IStandardUICommandFactoryVtbl sucf_cf_vtbl = { sucf_cf_QueryInterface, sucf_cf_AddRef, sucf_cf_Release, sucf_cf_GetIids, sucf_cf_GetRuntimeClassName, sucf_cf_GetTrustLevel, sucf_cf_Create, sucf_cf_CreateKind };
DEFINE_IINSPECTABLE_( sucf_st, IStandardUICommandStatics, struct suc_factory, sucf_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI sucf_st_Kind( IStandardUICommandStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_suc_kind, v ); }
static const IStandardUICommandStaticsVtbl sucf_st_vtbl = { sucf_st_QueryInterface, sucf_st_AddRef, sucf_st_Release, sucf_st_GetIids, sucf_st_GetRuntimeClassName, sucf_st_GetTrustLevel, sucf_st_Kind };
static struct suc_factory suc_factory_inst = { { &sucf_vtbl }, { &sucf_cf_vtbl }, { &sucf_st_vtbl } };

/* ============================================================================
 * Documents: TextPointer, TextHighlighter, TextElement, Inline, Run, LineBreak,
 *            Span, Bold, Italic, Underline, Hyperlink, Block, Paragraph
 * ============================================================================ */
struct xaml_text_pointer
{
    ITextPointer ITextPointer_iface;
    LONG ref;
    IDependencyObject *parent;
    LogicalDirection dir;
    INT32 offset;
};
static inline struct xaml_text_pointer *tp_from_iface( ITextPointer *i ) { return CONTAINING_RECORD( i, struct xaml_text_pointer, ITextPointer_iface ); }
static HRESULT WINAPI tp_QI( ITextPointer *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ITextPointer ))
    { *o = i; InterlockedIncrement( &tp_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tp_AddRef( ITextPointer *i ) { return InterlockedIncrement( &tp_from_iface( i )->ref ); }
static ULONG WINAPI tp_Release( ITextPointer *i )
{
    struct xaml_text_pointer *p = tp_from_iface( i );
    ULONG ref = InterlockedDecrement( &p->ref );
    if (!ref) { if (p->parent) IDependencyObject_Release( p->parent ); free( p ); }
    return ref;
}
static HRESULT WINAPI tp_GetIids( ITextPointer *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tp_GetRuntimeClassName( ITextPointer *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Documents_TextPointer, wcslen( RuntimeClass_Windows_UI_Xaml_Documents_TextPointer ), n ); }
static HRESULT WINAPI tp_GetTrustLevel( ITextPointer *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI tp_get_Parent( ITextPointer *i, IDependencyObject **v ) { struct xaml_text_pointer *p = tp_from_iface( i ); *v = p->parent; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI tp_get_VParent( ITextPointer *i, IFrameworkElement **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tp_get_Dir( ITextPointer *i, LogicalDirection *v ) { *v = tp_from_iface( i )->dir; return S_OK; }
static HRESULT WINAPI tp_get_Off( ITextPointer *i, INT32 *v ) { *v = tp_from_iface( i )->offset; return S_OK; }
static HRESULT WINAPI tp_GetRect( ITextPointer *i, LogicalDirection dir, Rect *res ) { memset( res, 0, sizeof(*res) ); return S_OK; }
static HRESULT WINAPI tp_GetPos( ITextPointer *i, INT32 off, LogicalDirection dir, ITextPointer **res );
static const ITextPointerVtbl tp_vtbl =
{ tp_QI, tp_AddRef, tp_Release, tp_GetIids, tp_GetRuntimeClassName, tp_GetTrustLevel, tp_get_Parent, tp_get_VParent, tp_get_Dir, tp_get_Off, tp_GetRect, tp_GetPos };

static HRESULT create_text_pointer( IDependencyObject *parent, INT32 off, LogicalDirection dir, ITextPointer **out )
{
    struct xaml_text_pointer *p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->ITextPointer_iface.lpVtbl = &tp_vtbl;
    p->ref = 1;
    p->parent = parent;
    if (parent) IDependencyObject_AddRef( parent );
    p->offset = off;
    p->dir = dir;
    *out = &p->ITextPointer_iface;
    return S_OK;
}
static HRESULT WINAPI tp_GetPos( ITextPointer *i, INT32 off, LogicalDirection dir, ITextPointer **res )
{ return create_text_pointer( tp_from_iface( i )->parent, tp_from_iface( i )->offset + off, dir, res ); }

/* TextHighlighter */
struct xaml_text_highlighter
{
    struct xaml_object obj;
    ITextHighlighter ITextHighlighter_iface;
    IVector_TextRange *ranges;
    IBrush *foreground;
    IBrush *background;
};
static inline struct xaml_text_highlighter *th_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_text_highlighter, obj ); }
static HRESULT th_qi_hook( struct xaml_object *o, REFIID r, void **out )
{ if (IsEqualGUID( r, &IID_ITextHighlighter )) { *out = &th_from_obj( o )->ITextHighlighter_iface; return S_OK; } return E_NOINTERFACE; }
static void th_destroy_hook( struct xaml_object *o )
{
    struct xaml_text_highlighter *t = th_from_obj( o );
    if (t->ranges) IVector_TextRange_Release( t->ranges );
    if (t->foreground) IBrush_Release( t->foreground );
    if (t->background) IBrush_Release( t->background );
}
static const struct xaml_vtable_hooks th_hooks = { &xaml_dependency_object_hooks, th_qi_hook, th_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( th, ITextHighlighter, struct xaml_text_highlighter, &impl->obj )
static HRESULT WINAPI th_get_Ranges( ITextHighlighter *i, IVector_TextRange **v )
{
    struct xaml_text_highlighter *t = impl_from_ITextHighlighter( i );
    if (!t->ranges) trvec_create( &t->ranges );
    *v = t->ranges;
    if (*v) IVector_TextRange_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI th_get_FG( ITextHighlighter *i, IBrush **v ) { struct xaml_text_highlighter *t = impl_from_ITextHighlighter( i ); *v = t->foreground; if (*v) IBrush_AddRef( *v ); return S_OK; }
static HRESULT WINAPI th_put_FG( ITextHighlighter *i, IBrush *v ) { struct xaml_text_highlighter *t = impl_from_ITextHighlighter( i ); if (t->foreground) IBrush_Release( t->foreground ); t->foreground = v; if (v) IBrush_AddRef( v ); return S_OK; }
static HRESULT WINAPI th_get_BG( ITextHighlighter *i, IBrush **v ) { struct xaml_text_highlighter *t = impl_from_ITextHighlighter( i ); *v = t->background; if (*v) IBrush_AddRef( *v ); return S_OK; }
static HRESULT WINAPI th_put_BG( ITextHighlighter *i, IBrush *v ) { struct xaml_text_highlighter *t = impl_from_ITextHighlighter( i ); if (t->background) IBrush_Release( t->background ); t->background = v; if (v) IBrush_AddRef( v ); return S_OK; }
static const ITextHighlighterVtbl th_vtbl = { th_QueryInterface, th_AddRef, th_Release, th_GetIids, th_GetRuntimeClassName, th_GetTrustLevel, th_get_Ranges, th_get_FG, th_put_FG, th_get_BG, th_put_BG };

static HRESULT WINAPI th_f_Act( IActivationFactory *i, IInspectable **out )
{
    struct xaml_text_highlighter *t = calloc( 1, sizeof(*t) );
    if (!t) return E_OUTOFMEMORY;
    xaml_object_init( &t->obj, XAML_CLASS_TEXT_HIGHLIGHTER, RuntimeClass_Windows_UI_Xaml_Documents_TextHighlighter, &th_hooks, NULL );
    t->ITextHighlighter_iface.lpVtbl = &th_vtbl;
    *out = (IInspectable *)&t->ITextHighlighter_iface;
    return S_OK;
}
static const IActivationFactoryVtbl th_f_vtbl = { id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, th_f_Act };
static IActivationFactory th_factory = { &th_f_vtbl };

/* TextElement Hierarchy */
struct xaml_text_elem
{
    struct xaml_object obj;
    ITextElement ITextElement_iface;
    ITextElement2 ITextElement2_iface;
    ITextElement3 ITextElement3_iface;
    ITextElement4 ITextElement4_iface;
    ITextElement5 ITextElement5_iface;
    ITextElementOverrides ITextElementOverrides_iface;
    IInline IInline_iface;
    IRun IRun_iface;
    ILineBreak ILineBreak_iface;
    IInlineUIContainer IInlineUIContainer_iface;
    ISpan ISpan_iface;
    IBold IBold_iface;
    IItalic IItalic_iface;
    IUnderline IUnderline_iface;
    IHyperlink IHyperlink_iface;
    IHyperlink2 IHyperlink2_iface;
    IHyperlink3 IHyperlink3_iface;
    IHyperlink4 IHyperlink4_iface;
    IHyperlink5 IHyperlink5_iface;
    IBlock IBlock_iface;
    IBlock2 IBlock2_iface;
    IParagraph IParagraph_iface;

    HSTRING name;
    DOUBLE font_size;
    IFontFamily *font_family;
    FontWeight font_weight;
    FontStyle font_style;
    FontStretch font_stretch;
    INT32 char_spacing;
    IBrush *foreground;
    HSTRING language;
    boolean scale_factor_enabled;
    boolean allow_focus;
    HSTRING access_key;
    boolean exit_display_mode;
    TextDecorations text_decorations;
    boolean is_ak_scope;
    IDependencyObject *ak_scope_owner;
    KeyTipPlacementMode kt_placement;
    DOUBLE kt_hoff;
    DOUBLE kt_voff;
    IXamlRoot *xaml_root;

    /* Owner UIElement (TextBlock) for layout invalidation */
    struct xaml_uielement *owner;

    /* Run */
    HSTRING text;
    FlowDirection flow_direction;

    /* Span / Paragraph */
    IVector_Inline *inlines;

    /* InlineUIContainer */
    IUIElement *ui_child;

    /* Hyperlink */
    IUriRuntimeClass *navigate_uri;
    UnderlineStyle underline_style;
    IDependencyObject *xy_left, *xy_right, *xy_up, *xy_down;
    ElementSoundMode sound_mode;
    FocusState focus_state;
    XYFocusNavigationStrategy xy_up_s, xy_down_s, xy_left_s, xy_right_s;
    boolean is_tab_stop;
    INT32 tab_index;

    /* Block / Paragraph */
    TextAlignment text_alignment;
    DOUBLE line_height;
    LineStackingStrategy line_stacking;
    Thickness margin;
    DOUBLE text_indent;

    /* Events */
    struct xaml_event_list ev_ak_req;
    struct xaml_event_list ev_ak_dis;
    struct xaml_event_list ev_ak_inv;
    struct xaml_event_list ev_click;
    struct xaml_event_list ev_got_focus;
    struct xaml_event_list ev_lost_focus;
};

static inline struct xaml_text_elem *te_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_text_elem, obj ); }

static BOOL is_inline_class( enum xaml_class_id c )
{
    return c == XAML_CLASS_INLINE || c == XAML_CLASS_RUN || c == XAML_CLASS_LINE_BREAK ||
           c == XAML_CLASS_INLINE_UI_CONTAINER ||
           c == XAML_CLASS_SPAN || c == XAML_CLASS_BOLD || c == XAML_CLASS_ITALIC ||
           c == XAML_CLASS_UNDERLINE || c == XAML_CLASS_HYPERLINK;
}

static BOOL is_span_class( enum xaml_class_id c )
{
    return c == XAML_CLASS_SPAN || c == XAML_CLASS_BOLD || c == XAML_CLASS_ITALIC ||
           c == XAML_CLASS_UNDERLINE || c == XAML_CLASS_HYPERLINK;
}

static BOOL is_block_class( enum xaml_class_id c )
{
    return c == XAML_CLASS_BLOCK || c == XAML_CLASS_PARAGRAPH;
}

static void inline_set_owner_recursive( IInline *inl, struct xaml_uielement *owner )
{
    struct xaml_object *obj;
    struct xaml_text_elem *te;
    if (!inl) return;
    obj = xaml_object_from_inspectable( (IInspectable *)inl );
    if (!obj || !is_inline_class( obj->class_id )) return;
    te = te_from_obj( obj );
    te->owner = owner;
    if (te->inlines)
        xaml_inline_collection_set_owner( te->inlines, owner );
    if (te->ui_child)
    {
        struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)te->ui_child );
        if (cu) cu->parent = owner;
    }
}

static void block_set_owner_recursive( IBlock *blk, struct xaml_uielement *owner )
{
    struct xaml_object *obj;
    struct xaml_text_elem *te;
    if (!blk) return;
    obj = xaml_object_from_inspectable( (IInspectable *)blk );
    if (!obj || !is_block_class( obj->class_id )) return;
    te = te_from_obj( obj );
    te->owner = owner;
    if (te->inlines)
        xaml_inline_collection_set_owner( te->inlines, owner );
}

static HRESULT te_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_text_elem *t = te_from_obj( o );
    if (IsEqualGUID( r, &IID_ITextElement )) { *out = &t->ITextElement_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElement2 )) { *out = &t->ITextElement2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElement3 )) { *out = &t->ITextElement3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElement4 )) { *out = &t->ITextElement4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElement5 )) { *out = &t->ITextElement5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElementOverrides )) { *out = &t->ITextElementOverrides_iface; return S_OK; }
    if (is_inline_class( o->class_id ) && IsEqualGUID( r, &IID_IInline )) { *out = &t->IInline_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_RUN && IsEqualGUID( r, &IID_IRun )) { *out = &t->IRun_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_LINE_BREAK && IsEqualGUID( r, &IID_ILineBreak )) { *out = &t->ILineBreak_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_INLINE_UI_CONTAINER && IsEqualGUID( r, &IID_IInlineUIContainer )) { *out = &t->IInlineUIContainer_iface; return S_OK; }
    if (is_span_class( o->class_id ) && IsEqualGUID( r, &IID_ISpan )) { *out = &t->ISpan_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_BOLD && IsEqualGUID( r, &IID_IBold )) { *out = &t->IBold_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_ITALIC && IsEqualGUID( r, &IID_IItalic )) { *out = &t->IItalic_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_UNDERLINE && IsEqualGUID( r, &IID_IUnderline )) { *out = &t->IUnderline_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_HYPERLINK)
    {
        if (IsEqualGUID( r, &IID_IHyperlink )) { *out = &t->IHyperlink_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IHyperlink2 )) { *out = &t->IHyperlink2_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IHyperlink3 )) { *out = &t->IHyperlink3_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IHyperlink4 )) { *out = &t->IHyperlink4_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IHyperlink5 )) { *out = &t->IHyperlink5_iface; return S_OK; }
    }
    if (is_block_class( o->class_id ))
    {
        if (IsEqualGUID( r, &IID_IBlock )) { *out = &t->IBlock_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IBlock2 )) { *out = &t->IBlock2_iface; return S_OK; }
    }
    if (o->class_id == XAML_CLASS_PARAGRAPH && IsEqualGUID( r, &IID_IParagraph )) { *out = &t->IParagraph_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void te_destroy_hook( struct xaml_object *o )
{
    struct xaml_text_elem *t = te_from_obj( o );
    if (t->name) WindowsDeleteString( t->name );
    if (t->font_family) IFontFamily_Release( t->font_family );
    if (t->foreground) IBrush_Release( t->foreground );
    if (t->language) WindowsDeleteString( t->language );
    if (t->access_key) WindowsDeleteString( t->access_key );
    if (t->ak_scope_owner) IDependencyObject_Release( t->ak_scope_owner );
    if (t->xaml_root) IXamlRoot_Release( t->xaml_root );
    if (t->text) WindowsDeleteString( t->text );
    if (t->inlines)
    {
        xaml_inline_collection_set_owner( t->inlines, NULL );
        IVector_Inline_Release( t->inlines );
    }
    if (t->ui_child)
    {
        struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)t->ui_child );
        if (cu && cu->parent == t->owner) cu->parent = NULL;
        IUIElement_Release( t->ui_child );
    }
    if (t->navigate_uri) IUriRuntimeClass_Release( t->navigate_uri );
    if (t->xy_left) IDependencyObject_Release( t->xy_left );
    if (t->xy_right) IDependencyObject_Release( t->xy_right );
    if (t->xy_up) IDependencyObject_Release( t->xy_up );
    if (t->xy_down) IDependencyObject_Release( t->xy_down );
    xaml_event_list_destroy( &t->ev_ak_req );
    xaml_event_list_destroy( &t->ev_ak_dis );
    xaml_event_list_destroy( &t->ev_ak_inv );
    xaml_event_list_destroy( &t->ev_click );
    xaml_event_list_destroy( &t->ev_got_focus );
    xaml_event_list_destroy( &t->ev_lost_focus );
}

static struct xaml_text_elem *te_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer );

static HRESULT te_set_prop_hook( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_text_elem *t = te_from_obj( o );
    if (!wcscmp( name, L"Text" ) && o->class_id == XAML_CLASS_RUN)
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            if (t->text) WindowsDeleteString( t->text );
            t->text = s;
            if (t->owner) xaml_uielement_invalidate_measure( t->owner );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"FontSize" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d )))
        {
            t->font_size = d;
            if (t->owner) xaml_uielement_invalidate_measure( t->owner );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Child" ) && o->class_id == XAML_CLASS_INLINE_UI_CONTAINER)
    {
        IUIElement *uie = NULL;
        if (!val || SUCCEEDED(IInspectable_QueryInterface( val, &IID_IUIElement, (void **)&uie )))
        {
            if (t->ui_child)
            {
                struct xaml_uielement *old_u = xaml_uielement_from_inspectable( (IInspectable *)t->ui_child );
                if (old_u && old_u->parent == t->owner) old_u->parent = NULL;
                IUIElement_Release( t->ui_child );
            }
            t->ui_child = uie;
            if (uie)
            {
                struct xaml_uielement *new_u = xaml_uielement_from_inspectable( (IInspectable *)uie );
                if (new_u) new_u->parent = t->owner;
            }
            if (t->owner) xaml_uielement_invalidate_measure( t->owner );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Name" ))
    {
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            if (t->name) WindowsDeleteString( t->name );
            t->name = s;
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static HRESULT te_add_child_hook( struct xaml_object *o, IInspectable *child )
{
    struct xaml_text_elem *t = te_from_obj( o );
    if (!child) return E_INVALIDARG;
    if (o->class_id == XAML_CLASS_INLINE_UI_CONTAINER)
        return te_set_prop_hook( o, L"Child", child );
    if (is_span_class( o->class_id ) || o->class_id == XAML_CLASS_PARAGRAPH)
    {
        IInline *inl = NULL;
        HSTRING str = NULL;
        if (!t->inlines) xaml_inline_collection_create_owned( t->owner, &t->inlines );
        if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IInline, (void **)&inl )))
        {
            HRESULT hr = IVector_Inline_Append( t->inlines, inl );
            IInline_Release( inl );
            return hr;
        }
        if (SUCCEEDED(xaml_unbox_string( child, &str )))
        {
            struct xaml_text_elem *run = te_alloc( XAML_CLASS_RUN, RuntimeClass_Windows_UI_Xaml_Documents_Run, NULL );
            if (run)
            {
                run->text = str;
                IVector_Inline_Append( t->inlines, &run->IInline_iface );
                IInline_Release( &run->IInline_iface );
                return S_OK;
            }
            WindowsDeleteString( str );
        }
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks te_hooks =
{ &xaml_dependency_object_hooks, te_qi_hook, te_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, te_set_prop_hook, NULL, te_add_child_hook, NULL };

/* ITextElement 1..5 & Overrides */
DEFINE_XAML_IINSPECTABLE( te, ITextElement, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI te_get_Name( ITextElement *i, HSTRING *v ) { struct xaml_text_elem *t = impl_from_ITextElement( i ); *v = NULL; return t->name ? WindowsDuplicateString( t->name, v ) : S_OK; }
static HRESULT WINAPI te_get_FS( ITextElement *i, DOUBLE *v ) { *v = impl_from_ITextElement( i )->font_size; return S_OK; }
static HRESULT WINAPI te_put_FS( ITextElement *i, DOUBLE v ) { impl_from_ITextElement( i )->font_size = v; return S_OK; }
static HRESULT WINAPI te_get_FF( ITextElement *i, IFontFamily **v )
{
    struct xaml_text_elem *t = impl_from_ITextElement( i );
    if (!t->font_family) xaml_media_create_font_family( NULL, NULL, NULL, &t->font_family );
    *v = t->font_family;
    if (*v) IFontFamily_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI te_put_FF( ITextElement *i, IFontFamily *v ) { struct xaml_text_elem *t = impl_from_ITextElement( i ); if (t->font_family) IFontFamily_Release( t->font_family ); t->font_family = v; if (v) IFontFamily_AddRef( v ); return S_OK; }
static HRESULT WINAPI te_get_FW( ITextElement *i, FontWeight *v ) { *v = impl_from_ITextElement( i )->font_weight; return S_OK; }
static HRESULT WINAPI te_put_FW( ITextElement *i, FontWeight v ) { impl_from_ITextElement( i )->font_weight = v; return S_OK; }
static HRESULT WINAPI te_get_FSt( ITextElement *i, FontStyle *v ) { *v = impl_from_ITextElement( i )->font_style; return S_OK; }
static HRESULT WINAPI te_put_FSt( ITextElement *i, FontStyle v ) { impl_from_ITextElement( i )->font_style = v; return S_OK; }
static HRESULT WINAPI te_get_FStr( ITextElement *i, FontStretch *v ) { *v = impl_from_ITextElement( i )->font_stretch; return S_OK; }
static HRESULT WINAPI te_put_FStr( ITextElement *i, FontStretch v ) { impl_from_ITextElement( i )->font_stretch = v; return S_OK; }
static HRESULT WINAPI te_get_CS( ITextElement *i, INT32 *v ) { *v = impl_from_ITextElement( i )->char_spacing; return S_OK; }
static HRESULT WINAPI te_put_CS( ITextElement *i, INT32 v ) { impl_from_ITextElement( i )->char_spacing = v; return S_OK; }
static HRESULT WINAPI te_get_FG( ITextElement *i, IBrush **v )
{
    struct xaml_text_elem *t = impl_from_ITextElement( i );
    if (!v) return E_POINTER;
    if (!t->foreground)
    {
        Color black = { 255, 0, 0, 0 };
        ISolidColorBrush *scb = NULL;
        if (SUCCEEDED(xaml_media_create_solid_color_brush( black, &scb )) && scb)
        {
            ISolidColorBrush_QueryInterface( scb, &IID_IBrush, (void **)&t->foreground );
            ISolidColorBrush_Release( scb );
        }
    }
    *v = t->foreground;
    if (*v) IBrush_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI te_put_FG( ITextElement *i, IBrush *v ) { struct xaml_text_elem *t = impl_from_ITextElement( i ); if (t->foreground) IBrush_Release( t->foreground ); t->foreground = v; if (v) IBrush_AddRef( v ); return S_OK; }
static HRESULT WINAPI te_get_Lang( ITextElement *i, HSTRING *v ) { struct xaml_text_elem *t = impl_from_ITextElement( i ); *v = NULL; return t->language ? WindowsDuplicateString( t->language, v ) : S_OK; }
static HRESULT WINAPI te_put_Lang( ITextElement *i, HSTRING v ) { struct xaml_text_elem *t = impl_from_ITextElement( i ); if (t->language) WindowsDeleteString( t->language ); t->language = NULL; return v ? WindowsDuplicateString( v, &t->language ) : S_OK; }
static HRESULT WINAPI te_get_CStart( ITextElement *i, ITextPointer **v ) { return create_text_pointer( &impl_from_ITextElement( i )->obj.IDependencyObject_iface, 0, LogicalDirection_Forward, v ); }
static HRESULT WINAPI te_get_CEnd( ITextElement *i, ITextPointer **v ) { return create_text_pointer( &impl_from_ITextElement( i )->obj.IDependencyObject_iface, 0, LogicalDirection_Backward, v ); }
static HRESULT WINAPI te_get_EStart( ITextElement *i, ITextPointer **v ) { return create_text_pointer( &impl_from_ITextElement( i )->obj.IDependencyObject_iface, 0, LogicalDirection_Backward, v ); }
static HRESULT WINAPI te_get_EEnd( ITextElement *i, ITextPointer **v ) { return create_text_pointer( &impl_from_ITextElement( i )->obj.IDependencyObject_iface, 0, LogicalDirection_Forward, v ); }
static HRESULT WINAPI te_FindName( ITextElement *i, HSTRING name, IInspectable **res ) { *res = NULL; return S_OK; }
static const ITextElementVtbl te_vtbl =
{
    te_QueryInterface, te_AddRef, te_Release, te_GetIids, te_GetRuntimeClassName, te_GetTrustLevel,
    te_get_Name, te_get_FS, te_put_FS, te_get_FF, te_put_FF, te_get_FW, te_put_FW, te_get_FSt, te_put_FSt,
    te_get_FStr, te_put_FStr, te_get_CS, te_put_CS, te_get_FG, te_put_FG, te_get_Lang, te_put_Lang,
    te_get_CStart, te_get_CEnd, te_get_EStart, te_get_EEnd, te_FindName
};

DEFINE_XAML_IINSPECTABLE( te2, ITextElement2, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI te2_get_SF( ITextElement2 *i, boolean *v ) { *v = impl_from_ITextElement2( i )->scale_factor_enabled; return S_OK; }
static HRESULT WINAPI te2_put_SF( ITextElement2 *i, boolean v ) { impl_from_ITextElement2( i )->scale_factor_enabled = v; return S_OK; }
static const ITextElement2Vtbl te2_vtbl = { te2_QueryInterface, te2_AddRef, te2_Release, te2_GetIids, te2_GetRuntimeClassName, te2_GetTrustLevel, te2_get_SF, te2_put_SF };

DEFINE_XAML_IINSPECTABLE( te3, ITextElement3, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI te3_get_AF( ITextElement3 *i, boolean *v ) { *v = impl_from_ITextElement3( i )->allow_focus; return S_OK; }
static HRESULT WINAPI te3_put_AF( ITextElement3 *i, boolean v ) { impl_from_ITextElement3( i )->allow_focus = v; return S_OK; }
static HRESULT WINAPI te3_get_AK( ITextElement3 *i, HSTRING *v ) { struct xaml_text_elem *t = impl_from_ITextElement3( i ); *v = NULL; return t->access_key ? WindowsDuplicateString( t->access_key, v ) : S_OK; }
static HRESULT WINAPI te3_put_AK( ITextElement3 *i, HSTRING v ) { struct xaml_text_elem *t = impl_from_ITextElement3( i ); if (t->access_key) WindowsDeleteString( t->access_key ); t->access_key = NULL; return v ? WindowsDuplicateString( v, &t->access_key ) : S_OK; }
static HRESULT WINAPI te3_get_Ex( ITextElement3 *i, boolean *v ) { *v = impl_from_ITextElement3( i )->exit_display_mode; return S_OK; }
static HRESULT WINAPI te3_put_Ex( ITextElement3 *i, boolean v ) { impl_from_ITextElement3( i )->exit_display_mode = v; return S_OK; }
static const ITextElement3Vtbl te3_vtbl = { te3_QueryInterface, te3_AddRef, te3_Release, te3_GetIids, te3_GetRuntimeClassName, te3_GetTrustLevel, te3_get_AF, te3_put_AF, te3_get_AK, te3_put_AK, te3_get_Ex, te3_put_Ex };

DEFINE_XAML_IINSPECTABLE( te4, ITextElement4, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI te4_get_TD( ITextElement4 *i, TextDecorations *v ) { *v = impl_from_ITextElement4( i )->text_decorations; return S_OK; }
static HRESULT WINAPI te4_put_TD( ITextElement4 *i, TextDecorations v ) { impl_from_ITextElement4( i )->text_decorations = v; return S_OK; }
static HRESULT WINAPI te4_get_AKS( ITextElement4 *i, boolean *v ) { *v = impl_from_ITextElement4( i )->is_ak_scope; return S_OK; }
static HRESULT WINAPI te4_put_AKS( ITextElement4 *i, boolean v ) { impl_from_ITextElement4( i )->is_ak_scope = v; return S_OK; }
static HRESULT WINAPI te4_get_AKO( ITextElement4 *i, IDependencyObject **v ) { struct xaml_text_elem *t = impl_from_ITextElement4( i ); *v = t->ak_scope_owner; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI te4_put_AKO( ITextElement4 *i, IDependencyObject *v ) { struct xaml_text_elem *t = impl_from_ITextElement4( i ); if (t->ak_scope_owner) IDependencyObject_Release( t->ak_scope_owner ); t->ak_scope_owner = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI te4_get_KTP( ITextElement4 *i, KeyTipPlacementMode *v ) { *v = impl_from_ITextElement4( i )->kt_placement; return S_OK; }
static HRESULT WINAPI te4_put_KTP( ITextElement4 *i, KeyTipPlacementMode v ) { impl_from_ITextElement4( i )->kt_placement = v; return S_OK; }
static HRESULT WINAPI te4_get_KTH( ITextElement4 *i, DOUBLE *v ) { *v = impl_from_ITextElement4( i )->kt_hoff; return S_OK; }
static HRESULT WINAPI te4_put_KTH( ITextElement4 *i, DOUBLE v ) { impl_from_ITextElement4( i )->kt_hoff = v; return S_OK; }
static HRESULT WINAPI te4_get_KTV( ITextElement4 *i, DOUBLE *v ) { *v = impl_from_ITextElement4( i )->kt_voff; return S_OK; }
static HRESULT WINAPI te4_put_KTV( ITextElement4 *i, DOUBLE v ) { impl_from_ITextElement4( i )->kt_voff = v; return S_OK; }
static HRESULT WINAPI te4_add_R( ITextElement4 *i, IInspectable *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_ITextElement4( i )->ev_ak_req, (IUnknown *)h, t ); }
static HRESULT WINAPI te4_rem_R( ITextElement4 *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_ITextElement4( i )->ev_ak_req, t ); }
static HRESULT WINAPI te4_add_D( ITextElement4 *i, IInspectable *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_ITextElement4( i )->ev_ak_dis, (IUnknown *)h, t ); }
static HRESULT WINAPI te4_rem_D( ITextElement4 *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_ITextElement4( i )->ev_ak_dis, t ); }
static HRESULT WINAPI te4_add_I( ITextElement4 *i, IInspectable *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_ITextElement4( i )->ev_ak_inv, (IUnknown *)h, t ); }
static HRESULT WINAPI te4_rem_I( ITextElement4 *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_ITextElement4( i )->ev_ak_inv, t ); }
static const ITextElement4Vtbl te4_vtbl =
{
    te4_QueryInterface, te4_AddRef, te4_Release, te4_GetIids, te4_GetRuntimeClassName, te4_GetTrustLevel,
    te4_get_TD, te4_put_TD, te4_get_AKS, te4_put_AKS, te4_get_AKO, te4_put_AKO,
    te4_get_KTP, te4_put_KTP, te4_get_KTH, te4_put_KTH, te4_get_KTV, te4_put_KTV,
    te4_add_R, te4_rem_R, te4_add_D, te4_rem_D, te4_add_I, te4_rem_I
};

DEFINE_XAML_IINSPECTABLE( te5, ITextElement5, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI te5_get_XR( ITextElement5 *i, IXamlRoot **v ) { struct xaml_text_elem *t = impl_from_ITextElement5( i ); *v = t->xaml_root; if (*v) IXamlRoot_AddRef( *v ); return S_OK; }
static HRESULT WINAPI te5_put_XR( ITextElement5 *i, IXamlRoot *v ) { struct xaml_text_elem *t = impl_from_ITextElement5( i ); if (t->xaml_root) IXamlRoot_Release( t->xaml_root ); t->xaml_root = v; if (v) IXamlRoot_AddRef( v ); return S_OK; }
static const ITextElement5Vtbl te5_vtbl = { te5_QueryInterface, te5_AddRef, te5_Release, te5_GetIids, te5_GetRuntimeClassName, te5_GetTrustLevel, te5_get_XR, te5_put_XR };

DEFINE_XAML_IINSPECTABLE( te_ov, ITextElementOverrides, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI te_ov_Disc( ITextElementOverrides *i ) { return S_OK; }
static const ITextElementOverridesVtbl te_ov_vtbl = { te_ov_QueryInterface, te_ov_AddRef, te_ov_Release, te_ov_GetIids, te_ov_GetRuntimeClassName, te_ov_GetTrustLevel, te_ov_Disc };

/* IInline, IRun, ILineBreak, ISpan, IBold, IItalic, IUnderline, IHyperlink 1..5, IBlock 1..2, IParagraph */
DEFINE_XAML_IINSPECTABLE( inl, IInline, struct xaml_text_elem, &impl->obj )
static const IInlineVtbl inl_vtbl = { inl_QueryInterface, inl_AddRef, inl_Release, inl_GetIids, inl_GetRuntimeClassName, inl_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( run, IRun, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI run_get_Text( IRun *i, HSTRING *v ) { struct xaml_text_elem *t = impl_from_IRun( i ); *v = NULL; return t->text ? WindowsDuplicateString( t->text, v ) : S_OK; }
static HRESULT WINAPI run_put_Text( IRun *i, HSTRING v )
{
    struct xaml_text_elem *t = impl_from_IRun( i );
    HRESULT hr = S_OK;
    if (t->text) WindowsDeleteString( t->text );
    t->text = NULL;
    if (v) hr = WindowsDuplicateString( v, &t->text );
    if (SUCCEEDED(hr) && t->owner) xaml_uielement_invalidate_measure( t->owner );
    return hr;
}
static HRESULT WINAPI run_get_FD( IRun *i, FlowDirection *v ) { *v = impl_from_IRun( i )->flow_direction; return S_OK; }
static HRESULT WINAPI run_put_FD( IRun *i, FlowDirection v ) { impl_from_IRun( i )->flow_direction = v; return S_OK; }
static const IRunVtbl run_vtbl = { run_QueryInterface, run_AddRef, run_Release, run_GetIids, run_GetRuntimeClassName, run_GetTrustLevel, run_get_Text, run_put_Text, run_get_FD, run_put_FD };

DEFINE_XAML_IINSPECTABLE( lb, ILineBreak, struct xaml_text_elem, &impl->obj )
static const ILineBreakVtbl lb_vtbl = { lb_QueryInterface, lb_AddRef, lb_Release, lb_GetIids, lb_GetRuntimeClassName, lb_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( iuic, IInlineUIContainer, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI iuic_get_Child( IInlineUIContainer *i, IUIElement **v )
{
    struct xaml_text_elem *t = impl_from_IInlineUIContainer( i );
    if (!v) return E_POINTER;
    *v = t->ui_child;
    if (*v) IUIElement_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI iuic_put_Child( IInlineUIContainer *i, IUIElement *v )
{
    struct xaml_text_elem *t = impl_from_IInlineUIContainer( i );
    if (t->ui_child)
    {
        struct xaml_uielement *old_u = xaml_uielement_from_inspectable( (IInspectable *)t->ui_child );
        if (old_u && old_u->parent == t->owner) old_u->parent = NULL;
        IUIElement_Release( t->ui_child );
    }
    t->ui_child = v;
    if (v)
    {
        struct xaml_uielement *new_u = xaml_uielement_from_inspectable( (IInspectable *)v );
        IUIElement_AddRef( v );
        if (new_u) new_u->parent = t->owner;
    }
    if (t->owner) xaml_uielement_invalidate_measure( t->owner );
    return S_OK;
}
static const IInlineUIContainerVtbl iuic_vtbl =
{ iuic_QueryInterface, iuic_AddRef, iuic_Release, iuic_GetIids, iuic_GetRuntimeClassName, iuic_GetTrustLevel, iuic_get_Child, iuic_put_Child };

DEFINE_XAML_IINSPECTABLE( spn, ISpan, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI spn_get_Inlines( ISpan *i, IVector_Inline **v )
{
    struct xaml_text_elem *t = impl_from_ISpan( i );
    if (!t->inlines) xaml_inline_collection_create_owned( t->owner, &t->inlines );
    *v = t->inlines;
    if (*v) IVector_Inline_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI spn_put_Inlines( ISpan *i, IVector_Inline *v )
{
    struct xaml_text_elem *t = impl_from_ISpan( i );
    if (t->inlines)
    {
        xaml_inline_collection_set_owner( t->inlines, NULL );
        IVector_Inline_Release( t->inlines );
    }
    if (t->ui_child)
    {
        struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)t->ui_child );
        if (cu && cu->parent == t->owner) cu->parent = NULL;
        IUIElement_Release( t->ui_child );
    }
    t->inlines = v;
    if (v)
    {
        IVector_Inline_AddRef( v );
        xaml_inline_collection_set_owner( v, t->owner );
    }
    if (t->owner) xaml_uielement_invalidate_measure( t->owner );
    return S_OK;
}
static const ISpanVtbl spn_vtbl = { spn_QueryInterface, spn_AddRef, spn_Release, spn_GetIids, spn_GetRuntimeClassName, spn_GetTrustLevel, spn_get_Inlines, spn_put_Inlines };

DEFINE_XAML_IINSPECTABLE( bld, IBold, struct xaml_text_elem, &impl->obj )
static const IBoldVtbl bld_vtbl = { bld_QueryInterface, bld_AddRef, bld_Release, bld_GetIids, bld_GetRuntimeClassName, bld_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( itl, IItalic, struct xaml_text_elem, &impl->obj )
static const IItalicVtbl itl_vtbl = { itl_QueryInterface, itl_AddRef, itl_Release, itl_GetIids, itl_GetRuntimeClassName, itl_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( und, IUnderline, struct xaml_text_elem, &impl->obj )
static const IUnderlineVtbl und_vtbl = { und_QueryInterface, und_AddRef, und_Release, und_GetIids, und_GetRuntimeClassName, und_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( hl, IHyperlink, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI hl_get_Uri( IHyperlink *i, IUriRuntimeClass **v ) { struct xaml_text_elem *t = impl_from_IHyperlink( i ); *v = t->navigate_uri; if (*v) IUriRuntimeClass_AddRef( *v ); return S_OK; }
static HRESULT WINAPI hl_put_Uri( IHyperlink *i, IUriRuntimeClass *v ) { struct xaml_text_elem *t = impl_from_IHyperlink( i ); if (t->navigate_uri) IUriRuntimeClass_Release( t->navigate_uri ); t->navigate_uri = v; if (v) IUriRuntimeClass_AddRef( v ); return S_OK; }
static HRESULT WINAPI hl_add_Click( IHyperlink *i, ITypedEventHandler_Hyperlink_HyperlinkClickEventArgs *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IHyperlink( i )->ev_click, (IUnknown *)h, t ); }
static HRESULT WINAPI hl_rem_Click( IHyperlink *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IHyperlink( i )->ev_click, t ); }
static const IHyperlinkVtbl hl_vtbl = { hl_QueryInterface, hl_AddRef, hl_Release, hl_GetIids, hl_GetRuntimeClassName, hl_GetTrustLevel, hl_get_Uri, hl_put_Uri, hl_add_Click, hl_rem_Click };

DEFINE_XAML_IINSPECTABLE( hl2, IHyperlink2, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI hl2_get_US( IHyperlink2 *i, UnderlineStyle *v ) { *v = impl_from_IHyperlink2( i )->underline_style; return S_OK; }
static HRESULT WINAPI hl2_put_US( IHyperlink2 *i, UnderlineStyle v ) { impl_from_IHyperlink2( i )->underline_style = v; return S_OK; }
static const IHyperlink2Vtbl hl2_vtbl = { hl2_QueryInterface, hl2_AddRef, hl2_Release, hl2_GetIids, hl2_GetRuntimeClassName, hl2_GetTrustLevel, hl2_get_US, hl2_put_US };

DEFINE_XAML_IINSPECTABLE( hl3, IHyperlink3, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI hl3_get_L( IHyperlink3 *i, IDependencyObject **v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); *v = t->xy_left; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI hl3_put_L( IHyperlink3 *i, IDependencyObject *v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); if (t->xy_left) IDependencyObject_Release( t->xy_left ); t->xy_left = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI hl3_get_R( IHyperlink3 *i, IDependencyObject **v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); *v = t->xy_right; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI hl3_put_R( IHyperlink3 *i, IDependencyObject *v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); if (t->xy_right) IDependencyObject_Release( t->xy_right ); t->xy_right = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI hl3_get_U( IHyperlink3 *i, IDependencyObject **v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); *v = t->xy_up; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI hl3_put_U( IHyperlink3 *i, IDependencyObject *v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); if (t->xy_up) IDependencyObject_Release( t->xy_up ); t->xy_up = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI hl3_get_D( IHyperlink3 *i, IDependencyObject **v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); *v = t->xy_down; if (*v) IDependencyObject_AddRef( *v ); return S_OK; }
static HRESULT WINAPI hl3_put_D( IHyperlink3 *i, IDependencyObject *v ) { struct xaml_text_elem *t = impl_from_IHyperlink3( i ); if (t->xy_down) IDependencyObject_Release( t->xy_down ); t->xy_down = v; if (v) IDependencyObject_AddRef( v ); return S_OK; }
static HRESULT WINAPI hl3_get_SM( IHyperlink3 *i, ElementSoundMode *v ) { *v = impl_from_IHyperlink3( i )->sound_mode; return S_OK; }
static HRESULT WINAPI hl3_put_SM( IHyperlink3 *i, ElementSoundMode v ) { impl_from_IHyperlink3( i )->sound_mode = v; return S_OK; }
static const IHyperlink3Vtbl hl3_vtbl = { hl3_QueryInterface, hl3_AddRef, hl3_Release, hl3_GetIids, hl3_GetRuntimeClassName, hl3_GetTrustLevel, hl3_get_L, hl3_put_L, hl3_get_R, hl3_put_R, hl3_get_U, hl3_put_U, hl3_get_D, hl3_put_D, hl3_get_SM, hl3_put_SM };

DEFINE_XAML_IINSPECTABLE( hl4, IHyperlink4, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI hl4_get_FS( IHyperlink4 *i, FocusState *v ) { *v = impl_from_IHyperlink4( i )->focus_state; return S_OK; }
static HRESULT WINAPI hl4_get_US( IHyperlink4 *i, XYFocusNavigationStrategy *v ) { *v = impl_from_IHyperlink4( i )->xy_up_s; return S_OK; }
static HRESULT WINAPI hl4_put_US( IHyperlink4 *i, XYFocusNavigationStrategy v ) { impl_from_IHyperlink4( i )->xy_up_s = v; return S_OK; }
static HRESULT WINAPI hl4_get_DS( IHyperlink4 *i, XYFocusNavigationStrategy *v ) { *v = impl_from_IHyperlink4( i )->xy_down_s; return S_OK; }
static HRESULT WINAPI hl4_put_DS( IHyperlink4 *i, XYFocusNavigationStrategy v ) { impl_from_IHyperlink4( i )->xy_down_s = v; return S_OK; }
static HRESULT WINAPI hl4_get_LS( IHyperlink4 *i, XYFocusNavigationStrategy *v ) { *v = impl_from_IHyperlink4( i )->xy_left_s; return S_OK; }
static HRESULT WINAPI hl4_put_LS( IHyperlink4 *i, XYFocusNavigationStrategy v ) { impl_from_IHyperlink4( i )->xy_left_s = v; return S_OK; }
static HRESULT WINAPI hl4_get_RS( IHyperlink4 *i, XYFocusNavigationStrategy *v ) { *v = impl_from_IHyperlink4( i )->xy_right_s; return S_OK; }
static HRESULT WINAPI hl4_put_RS( IHyperlink4 *i, XYFocusNavigationStrategy v ) { impl_from_IHyperlink4( i )->xy_right_s = v; return S_OK; }
static HRESULT WINAPI hl4_add_GF( IHyperlink4 *i, IRoutedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IHyperlink4( i )->ev_got_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI hl4_rem_GF( IHyperlink4 *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IHyperlink4( i )->ev_got_focus, t ); }
static HRESULT WINAPI hl4_add_LF( IHyperlink4 *i, IRoutedEventHandler *h, EventRegistrationToken *t ) { return xaml_event_list_add( &impl_from_IHyperlink4( i )->ev_lost_focus, (IUnknown *)h, t ); }
static HRESULT WINAPI hl4_rem_LF( IHyperlink4 *i, EventRegistrationToken t ) { return xaml_event_list_remove( &impl_from_IHyperlink4( i )->ev_lost_focus, t ); }
static HRESULT WINAPI hl4_Focus( IHyperlink4 *i, FocusState val, boolean *res )
{
    struct xaml_text_elem *t = impl_from_IHyperlink4( i );
    t->focus_state = val;
    xaml_focus_manager_set_focused( t->obj.outer );
    *res = TRUE;
    return S_OK;
}
static const IHyperlink4Vtbl hl4_vtbl = { hl4_QueryInterface, hl4_AddRef, hl4_Release, hl4_GetIids, hl4_GetRuntimeClassName, hl4_GetTrustLevel, hl4_get_FS, hl4_get_US, hl4_put_US, hl4_get_DS, hl4_put_DS, hl4_get_LS, hl4_put_LS, hl4_get_RS, hl4_put_RS, hl4_add_GF, hl4_rem_GF, hl4_add_LF, hl4_rem_LF, hl4_Focus };

DEFINE_XAML_IINSPECTABLE( hl5, IHyperlink5, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI hl5_get_TS( IHyperlink5 *i, boolean *v ) { *v = impl_from_IHyperlink5( i )->is_tab_stop; return S_OK; }
static HRESULT WINAPI hl5_put_TS( IHyperlink5 *i, boolean v ) { impl_from_IHyperlink5( i )->is_tab_stop = v; return S_OK; }
static HRESULT WINAPI hl5_get_TI( IHyperlink5 *i, INT32 *v ) { *v = impl_from_IHyperlink5( i )->tab_index; return S_OK; }
static HRESULT WINAPI hl5_put_TI( IHyperlink5 *i, INT32 v ) { impl_from_IHyperlink5( i )->tab_index = v; return S_OK; }
static const IHyperlink5Vtbl hl5_vtbl = { hl5_QueryInterface, hl5_AddRef, hl5_Release, hl5_GetIids, hl5_GetRuntimeClassName, hl5_GetTrustLevel, hl5_get_TS, hl5_put_TS, hl5_get_TI, hl5_put_TI };

DEFINE_XAML_IINSPECTABLE( blk, IBlock, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI blk_get_TA( IBlock *i, TextAlignment *v ) { *v = impl_from_IBlock( i )->text_alignment; return S_OK; }
static HRESULT WINAPI blk_put_TA( IBlock *i, TextAlignment v ) { impl_from_IBlock( i )->text_alignment = v; return S_OK; }
static HRESULT WINAPI blk_get_LH( IBlock *i, DOUBLE *v ) { *v = impl_from_IBlock( i )->line_height; return S_OK; }
static HRESULT WINAPI blk_put_LH( IBlock *i, DOUBLE v ) { impl_from_IBlock( i )->line_height = v; return S_OK; }
static HRESULT WINAPI blk_get_LS( IBlock *i, LineStackingStrategy *v ) { *v = impl_from_IBlock( i )->line_stacking; return S_OK; }
static HRESULT WINAPI blk_put_LS( IBlock *i, LineStackingStrategy v ) { impl_from_IBlock( i )->line_stacking = v; return S_OK; }
static HRESULT WINAPI blk_get_M( IBlock *i, Thickness *v ) { *v = impl_from_IBlock( i )->margin; return S_OK; }
static HRESULT WINAPI blk_put_M( IBlock *i, Thickness v ) { impl_from_IBlock( i )->margin = v; return S_OK; }
static const IBlockVtbl blk_vtbl = { blk_QueryInterface, blk_AddRef, blk_Release, blk_GetIids, blk_GetRuntimeClassName, blk_GetTrustLevel, blk_get_TA, blk_put_TA, blk_get_LH, blk_put_LH, blk_get_LS, blk_put_LS, blk_get_M, blk_put_M };

DEFINE_XAML_IINSPECTABLE( blk2, IBlock2, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI blk2_get_HTA( IBlock2 *i, TextAlignment *v ) { *v = impl_from_IBlock2( i )->text_alignment; return S_OK; }
static HRESULT WINAPI blk2_put_HTA( IBlock2 *i, TextAlignment v ) { impl_from_IBlock2( i )->text_alignment = v; return S_OK; }
static const IBlock2Vtbl blk2_vtbl = { blk2_QueryInterface, blk2_AddRef, blk2_Release, blk2_GetIids, blk2_GetRuntimeClassName, blk2_GetTrustLevel, blk2_get_HTA, blk2_put_HTA };

DEFINE_XAML_IINSPECTABLE( para, IParagraph, struct xaml_text_elem, &impl->obj )
static HRESULT WINAPI para_get_Inl( IParagraph *i, IVector_Inline **v )
{
    struct xaml_text_elem *t = impl_from_IParagraph( i );
    if (!t->inlines) xaml_inline_collection_create_owned( t->owner, &t->inlines );
    *v = t->inlines;
    if (*v) IVector_Inline_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI para_get_TI( IParagraph *i, DOUBLE *v ) { *v = impl_from_IParagraph( i )->text_indent; return S_OK; }
static HRESULT WINAPI para_put_TI( IParagraph *i, DOUBLE v ) { impl_from_IParagraph( i )->text_indent = v; return S_OK; }
static const IParagraphVtbl para_vtbl = { para_QueryInterface, para_AddRef, para_Release, para_GetIids, para_GetRuntimeClassName, para_GetTrustLevel, para_get_Inl, para_get_TI, para_put_TI };

static struct xaml_text_elem *te_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_text_elem *t = calloc( 1, sizeof(*t) );
    if (!t) return NULL;
    xaml_object_init( &t->obj, cid, rclass, &te_hooks, outer );
    t->ITextElement_iface.lpVtbl = &te_vtbl;
    t->ITextElement2_iface.lpVtbl = &te2_vtbl;
    t->ITextElement3_iface.lpVtbl = &te3_vtbl;
    t->ITextElement4_iface.lpVtbl = &te4_vtbl;
    t->ITextElement5_iface.lpVtbl = &te5_vtbl;
    t->ITextElementOverrides_iface.lpVtbl = &te_ov_vtbl;
    t->IInline_iface.lpVtbl = &inl_vtbl;
    t->IRun_iface.lpVtbl = &run_vtbl;
    t->ILineBreak_iface.lpVtbl = &lb_vtbl;
    t->IInlineUIContainer_iface.lpVtbl = &iuic_vtbl;
    t->ISpan_iface.lpVtbl = &spn_vtbl;
    t->IBold_iface.lpVtbl = &bld_vtbl;
    t->IItalic_iface.lpVtbl = &itl_vtbl;
    t->IUnderline_iface.lpVtbl = &und_vtbl;
    t->IHyperlink_iface.lpVtbl = &hl_vtbl;
    t->IHyperlink2_iface.lpVtbl = &hl2_vtbl;
    t->IHyperlink3_iface.lpVtbl = &hl3_vtbl;
    t->IHyperlink4_iface.lpVtbl = &hl4_vtbl;
    t->IHyperlink5_iface.lpVtbl = &hl5_vtbl;
    t->IBlock_iface.lpVtbl = &blk_vtbl;
    t->IBlock2_iface.lpVtbl = &blk2_vtbl;
    t->IParagraph_iface.lpVtbl = &para_vtbl;
    t->font_size = 14.0;
    t->font_weight.Weight = (cid == XAML_CLASS_BOLD) ? 700 : 400;
    t->font_style = (cid == XAML_CLASS_ITALIC) ? FontStyle_Italic : FontStyle_Normal;
    t->font_stretch = FontStretch_Normal;
    t->text_decorations = (cid == XAML_CLASS_UNDERLINE) ? TextDecorations_Underline : TextDecorations_None;
    t->underline_style = UnderlineStyle_Single;
    t->scale_factor_enabled = TRUE;
    t->allow_focus = TRUE;
    t->is_tab_stop = TRUE;
    t->tab_index = 0x7fffffff;
    xaml_event_list_init( &t->ev_ak_req );
    xaml_event_list_init( &t->ev_ak_dis );
    xaml_event_list_init( &t->ev_ak_inv );
    xaml_event_list_init( &t->ev_click );
    xaml_event_list_init( &t->ev_got_focus );
    xaml_event_list_init( &t->ev_lost_focus );
    return t;
}

/* Document Factories & Statics */
struct te_factory
{
    IActivationFactory IActivationFactory_iface;
    ITextElementFactory ITextElementFactory_iface;
    ITextElementStatics ITextElementStatics_iface;
    ITextElementStatics2 ITextElementStatics2_iface;
    ITextElementStatics3 ITextElementStatics3_iface;
    ITextElementStatics4 ITextElementStatics4_iface;
};
static inline struct te_factory *tef_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct te_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tef_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct te_factory *f = tef_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElementFactory )) { *o = &f->ITextElementFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElementStatics )) { *o = &f->ITextElementStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElementStatics2 )) { *o = &f->ITextElementStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElementStatics3 )) { *o = &f->ITextElementStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextElementStatics4 )) { *o = &f->ITextElementStatics4_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl tef_vtbl = { tef_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( tef_cf, ITextElementFactory, struct te_factory, IActivationFactory_iface )
static const ITextElementFactoryVtbl tef_cf_vtbl = { tef_cf_QueryInterface, tef_cf_AddRef, tef_cf_Release, tef_cf_GetIids, tef_cf_GetRuntimeClassName, tef_cf_GetTrustLevel };
DEFINE_IINSPECTABLE( tef_s1, ITextElementStatics, struct te_factory, IActivationFactory_iface )
static HRESULT WINAPI tef_s1_FS( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_font_size, v ); }
static HRESULT WINAPI tef_s1_FF( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_font_family, v ); }
static HRESULT WINAPI tef_s1_FW( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_font_weight, v ); }
static HRESULT WINAPI tef_s1_FSt( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_font_style, v ); }
static HRESULT WINAPI tef_s1_FStr( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_font_stretch, v ); }
static HRESULT WINAPI tef_s1_CS( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_char_spacing, v ); }
static HRESULT WINAPI tef_s1_FG( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_foreground, v ); }
static HRESULT WINAPI tef_s1_Lang( ITextElementStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_language, v ); }
static const ITextElementStaticsVtbl tef_s1_vtbl = { tef_s1_QueryInterface, tef_s1_AddRef, tef_s1_Release, tef_s1_GetIids, tef_s1_GetRuntimeClassName, tef_s1_GetTrustLevel, tef_s1_FS, tef_s1_FF, tef_s1_FW, tef_s1_FSt, tef_s1_FStr, tef_s1_CS, tef_s1_FG, tef_s1_Lang };
DEFINE_IINSPECTABLE( tef_s2, ITextElementStatics2, struct te_factory, IActivationFactory_iface )
static HRESULT WINAPI tef_s2_SF( ITextElementStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_scale_factor, v ); }
static const ITextElementStatics2Vtbl tef_s2_vtbl = { tef_s2_QueryInterface, tef_s2_AddRef, tef_s2_Release, tef_s2_GetIids, tef_s2_GetRuntimeClassName, tef_s2_GetTrustLevel, tef_s2_SF };
DEFINE_IINSPECTABLE( tef_s3, ITextElementStatics3, struct te_factory, IActivationFactory_iface )
static HRESULT WINAPI tef_s3_AF( ITextElementStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_allow_focus, v ); }
static HRESULT WINAPI tef_s3_AK( ITextElementStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_access_key, v ); }
static HRESULT WINAPI tef_s3_Ex( ITextElementStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_exit_display_mode, v ); }
static const ITextElementStatics3Vtbl tef_s3_vtbl = { tef_s3_QueryInterface, tef_s3_AddRef, tef_s3_Release, tef_s3_GetIids, tef_s3_GetRuntimeClassName, tef_s3_GetTrustLevel, tef_s3_AF, tef_s3_AK, tef_s3_Ex };
DEFINE_IINSPECTABLE( tef_s4, ITextElementStatics4, struct te_factory, IActivationFactory_iface )
static HRESULT WINAPI tef_s4_TD( ITextElementStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_text_decorations, v ); }
static HRESULT WINAPI tef_s4_AKS( ITextElementStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_is_ak_scope, v ); }
static HRESULT WINAPI tef_s4_AKO( ITextElementStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_ak_scope_owner, v ); }
static HRESULT WINAPI tef_s4_KTP( ITextElementStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_kt_placement, v ); }
static HRESULT WINAPI tef_s4_KTH( ITextElementStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_kt_hoff, v ); }
static HRESULT WINAPI tef_s4_KTV( ITextElementStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_te_kt_voff, v ); }
static const ITextElementStatics4Vtbl tef_s4_vtbl = { tef_s4_QueryInterface, tef_s4_AddRef, tef_s4_Release, tef_s4_GetIids, tef_s4_GetRuntimeClassName, tef_s4_GetTrustLevel, tef_s4_TD, tef_s4_AKS, tef_s4_AKO, tef_s4_KTP, tef_s4_KTH, tef_s4_KTV };
static struct te_factory te_factory_inst = { { &tef_vtbl }, { &tef_cf_vtbl }, { &tef_s1_vtbl }, { &tef_s2_vtbl }, { &tef_s3_vtbl }, { &tef_s4_vtbl } };

struct inl_factory { IActivationFactory IActivationFactory_iface; IInlineFactory IFactory_iface; };
static inline struct inl_factory *inlf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct inl_factory, IActivationFactory_iface ); }
static HRESULT WINAPI inlf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct inl_factory *f = inlf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IInlineFactory )) { *o = &f->IFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl inlf_vtbl = { inlf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE_( inlf_cf, IInlineFactory, struct inl_factory, inlf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI inlf_cf_Create( IInlineFactory *i, IInspectable *outer, IInspectable **inner, IInline **out )
{
    struct xaml_text_elem *t;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    t = te_alloc( XAML_CLASS_INLINE, RuntimeClass_Windows_UI_Xaml_Documents_Inline, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->IInline_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IInline_iface;
    return S_OK;
}
static const IInlineFactoryVtbl inlf_cf_vtbl = { inlf_cf_QueryInterface, inlf_cf_AddRef, inlf_cf_Release, inlf_cf_GetIids, inlf_cf_GetRuntimeClassName, inlf_cf_GetTrustLevel, inlf_cf_Create };
static struct inl_factory inl_factory_inst = { { &inlf_vtbl }, { &inlf_cf_vtbl } };

struct run_factory { IActivationFactory IActivationFactory_iface; IRunStatics IStatics_iface; };
static inline struct run_factory *runf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct run_factory, IActivationFactory_iface ); }
static HRESULT WINAPI runf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct run_factory *f = runf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRunStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI runf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_RUN, RuntimeClass_Windows_UI_Xaml_Documents_Run, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IRun_iface; return S_OK; }
static const IActivationFactoryVtbl runf_vtbl = { runf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, runf_Act };
DEFINE_IINSPECTABLE_( runf_st, IRunStatics, struct run_factory, runf_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI runf_st_FD( IRunStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_run_flow_direction, v ); }
static const IRunStaticsVtbl runf_st_vtbl = { runf_st_QueryInterface, runf_st_AddRef, runf_st_Release, runf_st_GetIids, runf_st_GetRuntimeClassName, runf_st_GetTrustLevel, runf_st_FD };
static struct run_factory run_factory_inst = { { &runf_vtbl }, { &runf_st_vtbl } };

struct spn_factory { IActivationFactory IActivationFactory_iface; ISpanFactory IFactory_iface; };
static inline struct spn_factory *spnf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct spn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI spnf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct spn_factory *f = spnf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISpanFactory )) { *o = &f->IFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI spnf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_SPAN, RuntimeClass_Windows_UI_Xaml_Documents_Span, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->ISpan_iface; return S_OK; }
static const IActivationFactoryVtbl spnf_vtbl = { spnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, spnf_Act };
DEFINE_IINSPECTABLE_( spnf_cf, ISpanFactory, struct spn_factory, spnf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI spnf_cf_Create( ISpanFactory *i, IInspectable *outer, IInspectable **inner, ISpan **out )
{
    struct xaml_text_elem *t;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    t = te_alloc( XAML_CLASS_SPAN, RuntimeClass_Windows_UI_Xaml_Documents_Span, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->ISpan_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->ISpan_iface;
    return S_OK;
}
static const ISpanFactoryVtbl spnf_cf_vtbl = { spnf_cf_QueryInterface, spnf_cf_AddRef, spnf_cf_Release, spnf_cf_GetIids, spnf_cf_GetRuntimeClassName, spnf_cf_GetTrustLevel, spnf_cf_Create };
static struct spn_factory spn_factory_inst = { { &spnf_vtbl }, { &spnf_cf_vtbl } };

static HRESULT WINAPI lb_f_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_LINE_BREAK, RuntimeClass_Windows_UI_Xaml_Documents_LineBreak, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->ILineBreak_iface; return S_OK; }
static HRESULT WINAPI iuic_f_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_INLINE_UI_CONTAINER, RuntimeClass_Windows_UI_Xaml_Documents_InlineUIContainer, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IInlineUIContainer_iface; return S_OK; }
static HRESULT WINAPI bld_f_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_BOLD, RuntimeClass_Windows_UI_Xaml_Documents_Bold, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IBold_iface; return S_OK; }
static HRESULT WINAPI itl_f_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_ITALIC, RuntimeClass_Windows_UI_Xaml_Documents_Italic, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IItalic_iface; return S_OK; }
static HRESULT WINAPI und_f_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_UNDERLINE, RuntimeClass_Windows_UI_Xaml_Documents_Underline, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IUnderline_iface; return S_OK; }
static const IActivationFactoryVtbl lb_f_vtbl = { id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lb_f_Act };
static const IActivationFactoryVtbl iuic_f_vtbl = { id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, iuic_f_Act };
static const IActivationFactoryVtbl bld_f_vtbl = { id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, bld_f_Act };
static const IActivationFactoryVtbl itl_f_vtbl = { id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, itl_f_Act };
static const IActivationFactoryVtbl und_f_vtbl = { id_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, und_f_Act };
static IActivationFactory lb_factory = { &lb_f_vtbl };
static IActivationFactory iuic_factory = { &iuic_f_vtbl };
static IActivationFactory bld_factory = { &bld_f_vtbl };
static IActivationFactory itl_factory = { &itl_f_vtbl };
static IActivationFactory und_factory = { &und_f_vtbl };

/* Hyperlink Factory & Statics 1..5 */
struct hl_factory
{
    IActivationFactory IActivationFactory_iface;
    IHyperlinkStatics IStatics_iface;
    IHyperlinkStatics2 IStatics2_iface;
    IHyperlinkStatics3 IStatics3_iface;
    IHyperlinkStatics4 IStatics4_iface;
    IHyperlinkStatics5 IStatics5_iface;
};
static inline struct hl_factory *hlf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct hl_factory, IActivationFactory_iface ); }
static HRESULT WINAPI hlf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct hl_factory *f = hlf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IHyperlinkStatics )) { *o = &f->IStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IHyperlinkStatics2 )) { *o = &f->IStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IHyperlinkStatics3 )) { *o = &f->IStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IHyperlinkStatics4 )) { *o = &f->IStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IHyperlinkStatics5 )) { *o = &f->IStatics5_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI hlf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_HYPERLINK, RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IHyperlink_iface; return S_OK; }
static const IActivationFactoryVtbl hlf_vtbl = { hlf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, hlf_Act };
DEFINE_IINSPECTABLE_( hlf_s1, IHyperlinkStatics, struct hl_factory, hlf_from_s1, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI hlf_s1_Uri( IHyperlinkStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_navigate_uri, v ); }
static const IHyperlinkStaticsVtbl hlf_s1_vtbl = { hlf_s1_QueryInterface, hlf_s1_AddRef, hlf_s1_Release, hlf_s1_GetIids, hlf_s1_GetRuntimeClassName, hlf_s1_GetTrustLevel, hlf_s1_Uri };
DEFINE_IINSPECTABLE_( hlf_s2, IHyperlinkStatics2, struct hl_factory, hlf_from_s2, IStatics2_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI hlf_s2_US( IHyperlinkStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_underline_style, v ); }
static const IHyperlinkStatics2Vtbl hlf_s2_vtbl = { hlf_s2_QueryInterface, hlf_s2_AddRef, hlf_s2_Release, hlf_s2_GetIids, hlf_s2_GetRuntimeClassName, hlf_s2_GetTrustLevel, hlf_s2_US };
DEFINE_IINSPECTABLE_( hlf_s3, IHyperlinkStatics3, struct hl_factory, hlf_from_s3, IStatics3_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI hlf_s3_L( IHyperlinkStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_left, v ); }
static HRESULT WINAPI hlf_s3_R( IHyperlinkStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_right, v ); }
static HRESULT WINAPI hlf_s3_U( IHyperlinkStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_up, v ); }
static HRESULT WINAPI hlf_s3_D( IHyperlinkStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_down, v ); }
static HRESULT WINAPI hlf_s3_SM( IHyperlinkStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_sound_mode, v ); }
static const IHyperlinkStatics3Vtbl hlf_s3_vtbl = { hlf_s3_QueryInterface, hlf_s3_AddRef, hlf_s3_Release, hlf_s3_GetIids, hlf_s3_GetRuntimeClassName, hlf_s3_GetTrustLevel, hlf_s3_L, hlf_s3_R, hlf_s3_U, hlf_s3_D, hlf_s3_SM };
DEFINE_IINSPECTABLE_( hlf_s4, IHyperlinkStatics4, struct hl_factory, hlf_from_s4, IStatics4_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI hlf_s4_FS( IHyperlinkStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_focus_state, v ); }
static HRESULT WINAPI hlf_s4_US( IHyperlinkStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_up_strat, v ); }
static HRESULT WINAPI hlf_s4_DS( IHyperlinkStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_down_strat, v ); }
static HRESULT WINAPI hlf_s4_LS( IHyperlinkStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_left_strat, v ); }
static HRESULT WINAPI hlf_s4_RS( IHyperlinkStatics4 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_xy_right_strat, v ); }
static const IHyperlinkStatics4Vtbl hlf_s4_vtbl = { hlf_s4_QueryInterface, hlf_s4_AddRef, hlf_s4_Release, hlf_s4_GetIids, hlf_s4_GetRuntimeClassName, hlf_s4_GetTrustLevel, hlf_s4_FS, hlf_s4_US, hlf_s4_DS, hlf_s4_LS, hlf_s4_RS };
DEFINE_IINSPECTABLE_( hlf_s5, IHyperlinkStatics5, struct hl_factory, hlf_from_s5, IStatics5_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI hlf_s5_TS( IHyperlinkStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_is_tab_stop, v ); }
static HRESULT WINAPI hlf_s5_TI( IHyperlinkStatics5 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_hl_tab_index, v ); }
static const IHyperlinkStatics5Vtbl hlf_s5_vtbl = { hlf_s5_QueryInterface, hlf_s5_AddRef, hlf_s5_Release, hlf_s5_GetIids, hlf_s5_GetRuntimeClassName, hlf_s5_GetTrustLevel, hlf_s5_TS, hlf_s5_TI };
static struct hl_factory hl_factory_inst = { { &hlf_vtbl }, { &hlf_s1_vtbl }, { &hlf_s2_vtbl }, { &hlf_s3_vtbl }, { &hlf_s4_vtbl }, { &hlf_s5_vtbl } };

/* Block & Paragraph Factories */
struct blk_factory { IActivationFactory IActivationFactory_iface; IBlockFactory IFactory_iface; IBlockStatics IStatics_iface; IBlockStatics2 IStatics2_iface; };
static inline struct blk_factory *blkf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct blk_factory, IActivationFactory_iface ); }
static HRESULT WINAPI blkf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct blk_factory *f = blkf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBlockFactory )) { *o = &f->IFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBlockStatics )) { *o = &f->IStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBlockStatics2 )) { *o = &f->IStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl blkf_vtbl = { blkf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE_( blkf_cf, IBlockFactory, struct blk_factory, blkf_from_cf, IFactory_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI blkf_cf_Create( IBlockFactory *i, IInspectable *outer, IInspectable **inner, IBlock **out )
{
    struct xaml_text_elem *t;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    t = te_alloc( XAML_CLASS_BLOCK, RuntimeClass_Windows_UI_Xaml_Documents_Block, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->IBlock_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IBlock_iface;
    return S_OK;
}
static const IBlockFactoryVtbl blkf_cf_vtbl = { blkf_cf_QueryInterface, blkf_cf_AddRef, blkf_cf_Release, blkf_cf_GetIids, blkf_cf_GetRuntimeClassName, blkf_cf_GetTrustLevel, blkf_cf_Create };
DEFINE_IINSPECTABLE_( blkf_s1, IBlockStatics, struct blk_factory, blkf_from_s1, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI blkf_s1_TA( IBlockStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_blk_text_align, v ); }
static HRESULT WINAPI blkf_s1_LH( IBlockStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_blk_line_height, v ); }
static HRESULT WINAPI blkf_s1_LS( IBlockStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_blk_line_stack, v ); }
static HRESULT WINAPI blkf_s1_M( IBlockStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_blk_margin, v ); }
static const IBlockStaticsVtbl blkf_s1_vtbl = { blkf_s1_QueryInterface, blkf_s1_AddRef, blkf_s1_Release, blkf_s1_GetIids, blkf_s1_GetRuntimeClassName, blkf_s1_GetTrustLevel, blkf_s1_TA, blkf_s1_LH, blkf_s1_LS, blkf_s1_M };
DEFINE_IINSPECTABLE_( blkf_s2, IBlockStatics2, struct blk_factory, blkf_from_s2, IStatics2_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI blkf_s2_HTA( IBlockStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_blk_htext_align, v ); }
static const IBlockStatics2Vtbl blkf_s2_vtbl = { blkf_s2_QueryInterface, blkf_s2_AddRef, blkf_s2_Release, blkf_s2_GetIids, blkf_s2_GetRuntimeClassName, blkf_s2_GetTrustLevel, blkf_s2_HTA };
static struct blk_factory blk_factory_inst = { { &blkf_vtbl }, { &blkf_cf_vtbl }, { &blkf_s1_vtbl }, { &blkf_s2_vtbl } };

struct para_factory { IActivationFactory IActivationFactory_iface; IParagraphStatics IStatics_iface; };
static inline struct para_factory *paraf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct para_factory, IActivationFactory_iface ); }
static HRESULT WINAPI paraf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct para_factory *f = paraf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IParagraphStatics )) { *o = &f->IStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI paraf_Act( IActivationFactory *i, IInspectable **out )
{ struct xaml_text_elem *t = te_alloc( XAML_CLASS_PARAGRAPH, RuntimeClass_Windows_UI_Xaml_Documents_Paragraph, NULL ); if (!t) return E_OUTOFMEMORY; *out = (IInspectable *)&t->IParagraph_iface; return S_OK; }
static const IActivationFactoryVtbl paraf_vtbl = { paraf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, paraf_Act };
DEFINE_IINSPECTABLE_( paraf_st, IParagraphStatics, struct para_factory, paraf_from_st, IStatics_iface, &impl->IActivationFactory_iface )
static HRESULT WINAPI paraf_st_TI( IParagraphStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_para_text_indent, v ); }
static const IParagraphStaticsVtbl paraf_st_vtbl = { paraf_st_QueryInterface, paraf_st_AddRef, paraf_st_Release, paraf_st_GetIids, paraf_st_GetRuntimeClassName, paraf_st_GetTrustLevel, paraf_st_TI };
static struct para_factory para_factory_inst = { { &paraf_vtbl }, { &paraf_st_vtbl } };

/* ============================================================================
 * Initialization & Factory Dispatch
 * ============================================================================ */
static BOOL g_input_docs_initialized = FALSE;

void xaml_input_docs_init( void )
{
    IInspectable *v = NULL;
    Thickness zero_t = { 0, 0, 0, 0 };

    if (g_input_docs_initialized) return;
    g_input_docs_initialized = TRUE;
    ensure_fm_init();
    TRACE( "Initializing XAML Input & Documents.\n" );

    xaml_box_int32( 0, &v ); dp_ka_key = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_KeyboardAccelerator, L"Key", v, FALSE );
    xaml_box_int32( 0, &v ); dp_ka_modifiers = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_KeyboardAccelerator, L"Modifiers", v, FALSE );
    xaml_box_boolean( TRUE, &v ); dp_ka_is_enabled = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_KeyboardAccelerator, L"IsEnabled", v, FALSE );
    dp_ka_scope_owner = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_KeyboardAccelerator, L"ScopeOwner", NULL, FALSE );

    dp_xuc_label = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, L"Label", NULL, FALSE );
    dp_xuc_icon_source = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, L"IconSource", NULL, FALSE );
    dp_xuc_kaccels = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, L"KeyboardAccelerators", NULL, FALSE );
    dp_xuc_access_key = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, L"AccessKey", NULL, FALSE );
    dp_xuc_description = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, L"Description", NULL, FALSE );
    dp_xuc_command = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand, L"Command", NULL, FALSE );
    xaml_box_int32( StandardUICommandKind_None, &v ); dp_suc_kind = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Input_StandardUICommand, L"Kind", v, FALSE );

    xaml_box_double( 14.0, &v ); dp_te_font_size = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"FontSize", v, FALSE );
    dp_te_font_family = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"FontFamily", NULL, FALSE );
    xaml_box_int32( 400, &v ); dp_te_font_weight = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"FontWeight", v, FALSE );
    xaml_box_int32( FontStyle_Normal, &v ); dp_te_font_style = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"FontStyle", v, FALSE );
    xaml_box_int32( FontStretch_Normal, &v ); dp_te_font_stretch = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"FontStretch", v, FALSE );
    xaml_box_int32( 0, &v ); dp_te_char_spacing = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"CharacterSpacing", v, FALSE );
    dp_te_foreground = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"Foreground", NULL, FALSE );
    dp_te_language = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"Language", NULL, FALSE );
    xaml_box_boolean( TRUE, &v ); dp_te_scale_factor = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"IsTextScaleFactorEnabled", v, FALSE );
    xaml_box_boolean( TRUE, &v ); dp_te_allow_focus = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"AllowFocusOnInteraction", v, FALSE );
    dp_te_access_key = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"AccessKey", NULL, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_te_exit_display_mode = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"ExitDisplayModeOnAccessKeyInvoked", v, FALSE );
    xaml_box_int32( TextDecorations_None, &v ); dp_te_text_decorations = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"TextDecorations", v, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_te_is_ak_scope = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"IsAccessKeyScope", v, FALSE );
    dp_te_ak_scope_owner = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"AccessKeyScopeOwner", NULL, FALSE );
    xaml_box_int32( KeyTipPlacementMode_Auto, &v ); dp_te_kt_placement = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"KeyTipPlacementMode", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_te_kt_hoff = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"KeyTipHorizontalOffset", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_te_kt_voff = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_TextElement, L"KeyTipVerticalOffset", v, FALSE );

    xaml_box_int32( FlowDirection_LeftToRight, &v ); dp_run_flow_direction = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Run, L"FlowDirection", v, FALSE );
    dp_hl_navigate_uri = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"NavigateUri", NULL, FALSE );
    xaml_box_int32( UnderlineStyle_Single, &v ); dp_hl_underline_style = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"UnderlineStyle", v, FALSE );
    dp_hl_xy_left = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusLeft", NULL, FALSE );
    dp_hl_xy_right = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusRight", NULL, FALSE );
    dp_hl_xy_up = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusUp", NULL, FALSE );
    dp_hl_xy_down = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusDown", NULL, FALSE );
    xaml_box_int32( ElementSoundMode_Default, &v ); dp_hl_sound_mode = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"ElementSoundMode", v, FALSE );
    xaml_box_int32( FocusState_Unfocused, &v ); dp_hl_focus_state = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"FocusState", v, FALSE );
    xaml_box_int32( XYFocusNavigationStrategy_Auto, &v ); dp_hl_xy_up_strat = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusUpNavigationStrategy", v, FALSE );
    xaml_box_int32( XYFocusNavigationStrategy_Auto, &v ); dp_hl_xy_down_strat = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusDownNavigationStrategy", v, FALSE );
    xaml_box_int32( XYFocusNavigationStrategy_Auto, &v ); dp_hl_xy_left_strat = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusLeftNavigationStrategy", v, FALSE );
    xaml_box_int32( XYFocusNavigationStrategy_Auto, &v ); dp_hl_xy_right_strat = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"XYFocusRightNavigationStrategy", v, FALSE );
    xaml_box_boolean( TRUE, &v ); dp_hl_is_tab_stop = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"IsTabStop", v, FALSE );
    xaml_box_int32( 0x7fffffff, &v ); dp_hl_tab_index = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink, L"TabIndex", v, FALSE );

    xaml_box_int32( TextAlignment_Left, &v ); dp_blk_text_align = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Block, L"TextAlignment", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_blk_line_height = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Block, L"LineHeight", v, FALSE );
    xaml_box_int32( LineStackingStrategy_MaxHeight, &v ); dp_blk_line_stack = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Block, L"LineStackingStrategy", v, FALSE );
    xaml_box_thickness( zero_t, &v ); dp_blk_margin = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Block, L"Margin", v, FALSE );
    xaml_box_int32( TextAlignment_Left, &v ); dp_blk_htext_align = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Block, L"HorizontalTextAlignment", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_para_text_indent = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Documents_Paragraph, L"TextIndent", v, FALSE );
}

HRESULT xaml_input_docs_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    static const struct { const WCHAR *name; IActivationFactory *factory; } table[] =
    {
        /* Input */
        { RuntimeClass_Windows_UI_Xaml_Input_AccessKeyDisplayDismissedEventArgs,       &akd_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_AccessKeyDisplayRequestedEventArgs,       &akr_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_AccessKeyInvokedEventArgs,                &aki_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_TappedRoutedEventArgs,                    &tap_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_DoubleTappedRoutedEventArgs,              &dtap_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_HoldingRoutedEventArgs,                   &hld_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_RightTappedRoutedEventArgs,               &rtap_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_ManipulationStartingRoutedEventArgs,      &mstrg_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_ManipulationInertiaStartingRoutedEventArgs, &miner_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_ManipulationStartedRoutedEventArgs,       &mstd_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_ManipulationDeltaRoutedEventArgs,         &mdel_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_ManipulationCompletedRoutedEventArgs,     &mcmp_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_ContextRequestedEventArgs,                &ctxr_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_InputScope,                               &input_scope_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_FindNextElementOptions,                   &fno_factory },
        { RuntimeClass_Windows_UI_Xaml_Input_FocusManager,                             &fm_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Input_KeyboardAccelerator,                      &ka_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Input_XamlUICommand,                            &xuc_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Input_StandardUICommand,                        &suc_factory_inst.IActivationFactory_iface },
        /* Documents */
        { RuntimeClass_Windows_UI_Xaml_Documents_TextHighlighter,                      &th_factory },
        { RuntimeClass_Windows_UI_Xaml_Documents_TextElement,                          &te_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Documents_Inline,                               &inl_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Documents_Run,                                  &run_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Documents_LineBreak,                            &lb_factory },
        { RuntimeClass_Windows_UI_Xaml_Documents_InlineUIContainer,                    &iuic_factory },
        { RuntimeClass_Windows_UI_Xaml_Documents_Span,                                 &spn_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Documents_Bold,                                 &bld_factory },
        { RuntimeClass_Windows_UI_Xaml_Documents_Italic,                               &itl_factory },
        { RuntimeClass_Windows_UI_Xaml_Documents_Underline,                            &und_factory },
        { RuntimeClass_Windows_UI_Xaml_Documents_Hyperlink,                            &hl_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Documents_Block,                                &blk_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Documents_Paragraph,                            &para_factory_inst.IActivationFactory_iface },
    };
    size_t i;

    if (!g_input_docs_initialized) xaml_input_docs_init();
    for (i = 0; i < ARRAY_SIZE( table ); i++)
    {
        if (!wcscmp( class_name, table[i].name ))
            return IActivationFactory_QueryInterface( table[i].factory, riid, out );
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}
