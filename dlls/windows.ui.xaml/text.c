/* WinRT Windows.UI.Xaml Text Controls (TextBlock, RichTextBlock, TextBox, PasswordBox, AutoSuggestBox, RichEditBox)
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

#include "controls_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

/* ============================================================================
 * TextChangedEventArgs
 * ============================================================================ */
struct xaml_text_changed_args
{
    ITextChangedEventArgs ITextChangedEventArgs_iface;
    LONG ref;
};
static inline struct xaml_text_changed_args *tcea_from( ITextChangedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_text_changed_args, ITextChangedEventArgs_iface ); }
static HRESULT WINAPI tcea_QI( ITextChangedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ITextChangedEventArgs ))
    { *o = i; InterlockedIncrement( &tcea_from( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI tcea_AddRef( ITextChangedEventArgs *i ) { return InterlockedIncrement( &tcea_from( i )->ref ); }
static ULONG WINAPI tcea_Release( ITextChangedEventArgs *i )
{ struct xaml_text_changed_args *a = tcea_from( i ); ULONG ref = InterlockedDecrement( &a->ref ); if (!ref) free( a ); return ref; }
static HRESULT WINAPI tcea_GetIids( ITextChangedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI tcea_GetRuntimeClassName( ITextChangedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Controls_TextChangedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Controls_TextChangedEventArgs ), n ); }
static HRESULT WINAPI tcea_GetTrustLevel( ITextChangedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const ITextChangedEventArgsVtbl tcea_vtbl =
{ tcea_QI, tcea_AddRef, tcea_Release, tcea_GetIids, tcea_GetRuntimeClassName, tcea_GetTrustLevel };

/* ============================================================================
 * TextBlock (Real Measure via xaml_render_backend::measure_text + fallback)
 * ============================================================================ */
struct xaml_text_block
{
    struct xaml_frameworkelement fe;
    ITextBlock ITextBlock_iface;
    ITextBlock2 ITextBlock2_iface;
    ITextBlock3 ITextBlock3_iface;
    ITextBlock4 ITextBlock4_iface;
    ITextBlock5 ITextBlock5_iface;
    ITextBlock6 ITextBlock6_iface;
    ITextBlock7 ITextBlock7_iface;

    HSTRING text;
    IVector_Inline *inlines;
    IVector_TextHighlighter *text_highlighters;
    DOUBLE font_size;
    IFontFamily *font_family;
    FontWeight font_weight;
    FontStyle font_style;
    FontStretch font_stretch;
    INT32 character_spacing;
    IBrush *foreground;
    TextWrapping text_wrapping;
    TextTrimming text_trimming;
    TextAlignment text_alignment;
    Thickness padding;
    DOUBLE line_height;
    LineStackingStrategy line_stacking;
    boolean is_selection_enabled;
    ISolidColorBrush *sel_highlight_color;
    INT32 max_lines;
    TextLineBounds line_bounds;
    OpticalMarginAlignment optical_margin;
    boolean is_color_font_enabled;
    TextReadingOrder reading_order;
    boolean is_text_scale_enabled;
    TextDecorations text_decorations;
    boolean is_text_trimmed;
    IFlyoutBase *selection_flyout;
    struct xaml_event_list ev_sel_changed;
    struct xaml_event_list ev_ctx_menu;
    struct xaml_event_list ev_trimmed;
};

static void tb_append_wstr( WCHAR **acc, UINT32 *len, UINT32 *cap, const WCHAR *src, UINT32 slen )
{
    if (!src || !slen) return;
    if (*len + slen + 1 > *cap)
    {
        UINT32 nc = (*len + slen + 1) * 2;
        WCHAR *na = realloc( *acc, nc * sizeof(WCHAR) );
        if (!na) return;
        *acc = na;
        *cap = nc;
    }
    memcpy( *acc + *len, src, slen * sizeof(WCHAR) );
    *len += slen;
    (*acc)[*len] = 0;
}

static void tb_collect_inlines_recursive( IVector_Inline *inlines, WCHAR **acc, UINT32 *len, UINT32 *cap, int depth )
{
    UINT32 count = 0, i;
    if (!inlines || depth > 16) return;
    IVector_Inline_get_Size( inlines, &count );
    for (i = 0; i < count; i++)
    {
        IInline *inl = NULL;
        if (SUCCEEDED(IVector_Inline_GetAt( inlines, i, &inl )) && inl)
        {
            IRun *run = NULL;
            ISpan *span = NULL;
            ILineBreak *lb = NULL;
            if (SUCCEEDED(IInline_QueryInterface( inl, &IID_IRun, (void **)&run )) && run)
            {
                HSTRING rt = NULL;
                if (SUCCEEDED(IRun_get_Text( run, &rt )) && rt)
                {
                    UINT32 rlen = 0;
                    const WCHAR *rb = WindowsGetStringRawBuffer( rt, &rlen );
                    tb_append_wstr( acc, len, cap, rb, rlen );
                    WindowsDeleteString( rt );
                }
                IRun_Release( run );
            }
            else if (SUCCEEDED(IInline_QueryInterface( inl, &IID_ISpan, (void **)&span )) && span)
            {
                IVector_Inline *sub = NULL;
                if (SUCCEEDED(ISpan_get_Inlines( span, &sub )) && sub)
                {
                    tb_collect_inlines_recursive( sub, acc, len, cap, depth + 1 );
                    IVector_Inline_Release( sub );
                }
                ISpan_Release( span );
            }
            else if (SUCCEEDED(IInline_QueryInterface( inl, &IID_ILineBreak, (void **)&lb )) && lb)
            {
                tb_append_wstr( acc, len, cap, L"\n", 1 );
                ILineBreak_Release( lb );
            }
            IInline_Release( inl );
        }
    }
}

static WCHAR *tb_collect_inlines_text( IVector_Inline *inlines, UINT32 *out_len )
{
    UINT32 cap = 64, len = 0;
    WCHAR *acc;

    if (out_len) *out_len = 0;
    if (!inlines) return NULL;

    acc = malloc( cap * sizeof(WCHAR) );
    if (!acc) return NULL;
    acc[0] = 0;

    tb_collect_inlines_recursive( inlines, &acc, &len, &cap, 0 );
    if (!len) { free( acc ); return NULL; }
    if (out_len) *out_len = len;
    return acc;
}

static void tb_inherit_ancestor_font( struct xaml_uielement *elem, DOUBLE *font_size, IFontFamily **ff )
{
    struct xaml_uielement *cur;
    int depth = 0;
    if (!elem) return;
    for (cur = elem->parent; cur && depth < 32; cur = cur->parent, depth++)
    {
        if (!cur->obj.outer) continue;
        if ((!ff || *ff) && (!font_size || *font_size != 14.0)) break;
        {
            IControl *ctrl = NULL;
            IContentPresenter *cp = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IControl, (void **)&ctrl )) && ctrl)
            {
                if (ff && !*ff) IControl_get_FontFamily( ctrl, ff );
                if (font_size && *font_size == 14.0)
                {
                    DOUBLE cfs = 14.0;
                    if (SUCCEEDED(IControl_get_FontSize( ctrl, &cfs )) && cfs > 0.0 && cfs != 14.0)
                        *font_size = cfs;
                }
                IControl_Release( ctrl );
            }
            else if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IContentPresenter, (void **)&cp )) && cp)
            {
                if (ff && !*ff) IContentPresenter_get_FontFamily( cp, ff );
                if (font_size && *font_size == 14.0)
                {
                    DOUBLE cfs = 14.0;
                    if (SUCCEEDED(IContentPresenter_get_FontSize( cp, &cfs )) && cfs > 0.0 && cfs != 14.0)
                        *font_size = cfs;
                }
                IContentPresenter_Release( cp );
            }
        }
    }
}

static HRESULT tb_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_text_block *tb = CONTAINING_RECORD( elem, struct xaml_text_block, fe.ui );
    const struct xaml_render_backend *rb = xaml_get_render_backend();
    DOUBLE pad_w = tb->padding.Left + tb->padding.Right;
    DOUBLE pad_h = tb->padding.Top + tb->padding.Bottom;
    DOUBLE max_w = isfinite( avail.Width ) ? fmax( 0.0, (DOUBLE)avail.Width - pad_w ) : INFINITY;
    DOUBLE fsz = tb->font_size;
    IFontFamily *inh_ff = tb->font_family;
    UINT32 len = 0;
    const WCHAR *buf = tb->text ? WindowsGetStringRawBuffer( tb->text, &len ) : L"";
    WCHAR *inl_buf = NULL;
    Size text_sz = { 0.0f, 0.0f };

    if (inh_ff) IFontFamily_AddRef( inh_ff );
    if (!(tb->fe.local_prop_mask & XAML_PROP_FONT_SIZE) && fsz == 14.0)
        tb_inherit_ancestor_font( elem, &fsz, &inh_ff );
    else if (!inh_ff)
        tb_inherit_ancestor_font( elem, NULL, &inh_ff );

    if (!len && tb->inlines)
    {
        inl_buf = tb_collect_inlines_text( tb->inlines, &len );
        if (inl_buf) buf = inl_buf;
    }

    if (rb && rb->measure_text)
    {
        HSTRING ff_src = NULL;
        const WCHAR *ff_name = L"Segoe UI";
        if (inh_ff && SUCCEEDED(IFontFamily_get_Source( inh_ff, &ff_src )) && ff_src)
            ff_name = WindowsGetStringRawBuffer( ff_src, NULL );
        if (SUCCEEDED(rb->measure_text( buf, len, ff_name, fsz, tb->font_weight.Weight,
                                        tb->font_style, max_w, tb->text_wrapping, &text_sz )))
        {
            if (ff_src) WindowsDeleteString( ff_src );
            if (inh_ff) IFontFamily_Release( inh_ff );
            free( inl_buf );
            if (tb->max_lines > 0)
            {
                DOUBLE line_h = tb->line_height > 0.0 ? tb->line_height : (fsz * 1.35);
                FLOAT max_h = (FLOAT)(tb->max_lines * line_h);
                if (text_sz.Height > max_h)
                {
                    text_sz.Height = max_h;
                    tb->is_text_trimmed = TRUE;
                }
                else
                    tb->is_text_trimmed = FALSE;
            }
            desired->Width = text_sz.Width + (FLOAT)pad_w;
            desired->Height = text_sz.Height + (FLOAT)pad_h;
            return S_OK;
        }
        if (ff_src) WindowsDeleteString( ff_src );
    }
    if (inh_ff) IFontFamily_Release( inh_ff );

    /* Clean-room fallback text measurement when render backend is not yet attached */
    {
        DOUBLE char_w = fsz * 0.56;
        DOUBLE line_h = tb->line_height > 0.0 ? tb->line_height : (fsz * 1.35);
        UINT32 lines = 1;
        DOUBLE max_line_w = 0.0, cur_w = 0.0;
        UINT32 i;

        for (i = 0; i < len; i++)
        {
            if (buf[i] == '\n')
            {
                if (cur_w > max_line_w) max_line_w = cur_w;
                cur_w = 0.0;
                lines++;
                continue;
            }
            if (buf[i] == '\r') continue;
            cur_w += char_w;
            if (tb->text_wrapping != TextWrapping_NoWrap && isfinite( max_w ) && max_w > char_w && cur_w > max_w)
            {
                if (cur_w - char_w > max_line_w) max_line_w = cur_w - char_w;
                cur_w = char_w;
                lines++;
            }
        }
        if (cur_w > max_line_w) max_line_w = cur_w;
        if (tb->max_lines > 0 && (INT32)lines > tb->max_lines)
        {
            lines = (UINT32)tb->max_lines;
            tb->is_text_trimmed = TRUE;
        }
        else
        {
            tb->is_text_trimmed = FALSE;
        }

        desired->Width = (FLOAT)(max_line_w + pad_w);
        desired->Height = (FLOAT)((len ? lines * line_h : line_h) + pad_h);
    }
    free( inl_buf );
    return S_OK;
}

DEFINE_XAML_IINSPECTABLE( tb, ITextBlock, struct xaml_text_block, &impl->fe.ui.obj )
static HRESULT WINAPI tb_get_FontSize( ITextBlock *i, DOUBLE *v ) { *v = impl_from_ITextBlock( i )->font_size; return S_OK; }
static HRESULT WINAPI tb_put_FontSize( ITextBlock *i, DOUBLE v ) { struct xaml_text_block *t = impl_from_ITextBlock( i ); t->font_size = v; xaml_fe_mark_prop_set( &t->fe, XAML_PROP_FONT_SIZE ); xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; }
static HRESULT WINAPI tb_get_FontFamily( ITextBlock *i, IFontFamily **v )
{
    struct xaml_text_block *t = impl_from_ITextBlock( i );
    if (!v) return E_POINTER;
    if (t->font_family)
    {
        *v = t->font_family;
        IFontFamily_AddRef( *v );
        return S_OK;
    }
    return xaml_media_create_font_family( NULL, NULL, NULL, v );
}
static HRESULT WINAPI tb_put_FontFamily( ITextBlock *i, IFontFamily *v )
{
    struct xaml_text_block *t = impl_from_ITextBlock( i );
    if (t->font_family) IFontFamily_Release( t->font_family );
    t->font_family = v;
    if (v) IFontFamily_AddRef( v );
    xaml_uielement_invalidate_measure( &t->fe.ui );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, FontWeight, font_weight, FontWeight )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, FontStyle, font_style, FontStyle )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, FontStretch, font_stretch, FontStretch )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, CharacterSpacing, character_spacing, INT32 )
static HRESULT WINAPI tb_get_Foreground( ITextBlock *i, IBrush **v )
{
    struct xaml_text_block *t = impl_from_ITextBlock( i );
    ISolidColorBrush *scb = NULL;
    Color black = { 255, 0, 0, 0 };
    if (!v) return E_POINTER;
    if (t->foreground)
    {
        *v = t->foreground;
        IBrush_AddRef( *v );
        return S_OK;
    }
    *v = NULL;
    if (SUCCEEDED(xaml_media_create_solid_color_brush( black, &scb )) && scb)
    {
        ISolidColorBrush_QueryInterface( scb, &IID_IBrush, (void **)v );
        ISolidColorBrush_Release( scb );
    }
    return S_OK;
}
static HRESULT WINAPI tb_put_Foreground( ITextBlock *i, IBrush *v )
{
    struct xaml_text_block *t = impl_from_ITextBlock( i );
    if (t->foreground) IBrush_Release( t->foreground );
    t->foreground = v;
    if (v) IBrush_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI tb_get_TextWrapping( ITextBlock *i, TextWrapping *v ) { *v = impl_from_ITextBlock( i )->text_wrapping; return S_OK; }
static HRESULT WINAPI tb_put_TextWrapping( ITextBlock *i, TextWrapping v ) { struct xaml_text_block *t = impl_from_ITextBlock( i ); t->text_wrapping = v; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; }
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, TextTrimming, text_trimming, TextTrimming )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, TextAlignment, text_alignment, TextAlignment )
static HRESULT WINAPI tb_get_Text( ITextBlock *i, HSTRING *v ) { return xaml_return_hstring( impl_from_ITextBlock( i )->text, v ); }
static HRESULT WINAPI tb_put_Text( ITextBlock *i, HSTRING v )
{
    struct xaml_text_block *t = impl_from_ITextBlock( i );
    xaml_replace_hstring( &t->text, v );
    xaml_uielement_invalidate_measure( &t->fe.ui );
    return S_OK;
}
static HRESULT WINAPI tb_get_Inlines( ITextBlock *i, __FIVector_1_Windows__CUI__CXaml__CDocuments__CInline **v )
{
    struct xaml_text_block *t = impl_from_ITextBlock( i );
    if (!v) return E_POINTER;
    *v = t->inlines;
    if (*v) IVector_Inline_AddRef( *v );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, Padding, padding, Thickness )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, LineHeight, line_height, DOUBLE )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, LineStackingStrategy, line_stacking, LineStackingStrategy )
XAML_DEFINE_VAL_PROP( tb, ITextBlock, struct xaml_text_block, IsTextSelectionEnabled, is_selection_enabled, boolean )
static HRESULT WINAPI tb_get_SelectedText( ITextBlock *i, HSTRING *v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tb_get_ContentStart( ITextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tb_get_ContentEnd( ITextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tb_get_SelectionStart( ITextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tb_get_SelectionEnd( ITextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI tb_get_BaselineOffset( ITextBlock *i, DOUBLE *v ) { *v = impl_from_ITextBlock( i )->font_size * 0.8; return S_OK; }
XAML_DEFINE_EVENT_PROP( tb, ITextBlock, struct xaml_text_block, SelectionChanged, ev_sel_changed, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( tb, ITextBlock, struct xaml_text_block, ContextMenuOpening, ev_ctx_menu, IContextMenuOpeningEventHandler )
static HRESULT WINAPI tb_SelectAll( ITextBlock *i ) { return S_OK; }
static HRESULT WINAPI tb_Select( ITextBlock *i, ITextPointer *s, ITextPointer *e ) { return S_OK; }
static HRESULT WINAPI tb_Focus( ITextBlock *i, FocusState fs, boolean *v ) { if (v) *v = TRUE; return S_OK; }
static const ITextBlockVtbl tb_vtbl =
{
    tb_QueryInterface, tb_AddRef, tb_Release, tb_GetIids, tb_GetRuntimeClassName, tb_GetTrustLevel,
    tb_get_FontSize, tb_put_FontSize, tb_get_FontFamily, tb_put_FontFamily,
    tb_get_FontWeight, tb_put_FontWeight, tb_get_FontStyle, tb_put_FontStyle,
    tb_get_FontStretch, tb_put_FontStretch, tb_get_CharacterSpacing, tb_put_CharacterSpacing,
    tb_get_Foreground, tb_put_Foreground, tb_get_TextWrapping, tb_put_TextWrapping,
    tb_get_TextTrimming, tb_put_TextTrimming, tb_get_TextAlignment, tb_put_TextAlignment,
    tb_get_Text, tb_put_Text, tb_get_Inlines, tb_get_Padding, tb_put_Padding,
    tb_get_LineHeight, tb_put_LineHeight, tb_get_LineStackingStrategy, tb_put_LineStackingStrategy,
    tb_get_IsTextSelectionEnabled, tb_put_IsTextSelectionEnabled, tb_get_SelectedText,
    tb_get_ContentStart, tb_get_ContentEnd, tb_get_SelectionStart, tb_get_SelectionEnd,
    tb_get_BaselineOffset, tb_add_SelectionChanged, tb_remove_SelectionChanged,
    tb_add_ContextMenuOpening, tb_remove_ContextMenuOpening, tb_SelectAll, tb_Select, tb_Focus,
};

DEFINE_XAML_IINSPECTABLE( tb2, ITextBlock2, struct xaml_text_block, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tb2, ITextBlock2, struct xaml_text_block, SelectionHighlightColor, sel_highlight_color, ISolidColorBrush )
XAML_DEFINE_VAL_PROP( tb2, ITextBlock2, struct xaml_text_block, MaxLines, max_lines, INT32 )
XAML_DEFINE_VAL_PROP( tb2, ITextBlock2, struct xaml_text_block, TextLineBounds, line_bounds, TextLineBounds )
XAML_DEFINE_VAL_PROP( tb2, ITextBlock2, struct xaml_text_block, OpticalMarginAlignment, optical_margin, OpticalMarginAlignment )
XAML_DEFINE_VAL_PROP( tb2, ITextBlock2, struct xaml_text_block, IsColorFontEnabled, is_color_font_enabled, boolean )
XAML_DEFINE_VAL_PROP( tb2, ITextBlock2, struct xaml_text_block, TextReadingOrder, reading_order, TextReadingOrder )
static const ITextBlock2Vtbl tb2_vtbl =
{
    tb2_QueryInterface, tb2_AddRef, tb2_Release, tb2_GetIids, tb2_GetRuntimeClassName, tb2_GetTrustLevel,
    tb2_get_SelectionHighlightColor, tb2_put_SelectionHighlightColor, tb2_get_MaxLines, tb2_put_MaxLines,
    tb2_get_TextLineBounds, tb2_put_TextLineBounds, tb2_get_OpticalMarginAlignment, tb2_put_OpticalMarginAlignment,
    tb2_get_IsColorFontEnabled, tb2_put_IsColorFontEnabled, tb2_get_TextReadingOrder, tb2_put_TextReadingOrder,
};
DEFINE_XAML_IINSPECTABLE( tb3, ITextBlock3, struct xaml_text_block, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( tb3, ITextBlock3, struct xaml_text_block, IsTextScaleFactorEnabled, is_text_scale_enabled, boolean )
static const ITextBlock3Vtbl tb3_vtbl =
{ tb3_QueryInterface, tb3_AddRef, tb3_Release, tb3_GetIids, tb3_GetRuntimeClassName, tb3_GetTrustLevel, tb3_get_IsTextScaleFactorEnabled, tb3_put_IsTextScaleFactorEnabled };
DEFINE_XAML_IINSPECTABLE( tb4, ITextBlock4, struct xaml_text_block, &impl->fe.ui.obj )
static HRESULT WINAPI tb4_GetAlphaMask( ITextBlock4 *i, __x_ABI_CWindows_CUI_CComposition_CICompositionBrush **v ) { *v = NULL; return S_OK; }
static const ITextBlock4Vtbl tb4_vtbl =
{ tb4_QueryInterface, tb4_AddRef, tb4_Release, tb4_GetIids, tb4_GetRuntimeClassName, tb4_GetTrustLevel, tb4_GetAlphaMask };
DEFINE_XAML_IINSPECTABLE( tb5, ITextBlock5, struct xaml_text_block, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( tb5, ITextBlock5, struct xaml_text_block, TextDecorations, text_decorations, TextDecorations )
static const ITextBlock5Vtbl tb5_vtbl =
{ tb5_QueryInterface, tb5_AddRef, tb5_Release, tb5_GetIids, tb5_GetRuntimeClassName, tb5_GetTrustLevel, tb5_get_TextDecorations, tb5_put_TextDecorations };
DEFINE_XAML_IINSPECTABLE( tb6, ITextBlock6, struct xaml_text_block, &impl->fe.ui.obj )
static HRESULT WINAPI tb6_get_IsTextTrimmed( ITextBlock6 *i, boolean *v ) { *v = impl_from_ITextBlock6( i )->is_text_trimmed; return S_OK; }
XAML_DEFINE_VAL_PROP( tb6, ITextBlock6, struct xaml_text_block, HorizontalTextAlignment, text_alignment, TextAlignment )
static HRESULT WINAPI tb6_get_TextHighlighters( ITextBlock6 *i, __FIVector_1_Windows__CUI__CXaml__CDocuments__CTextHighlighter **v )
{
    struct xaml_text_block *t = impl_from_ITextBlock6( i );
    if (!v) return E_POINTER;
    if (!t->text_highlighters)
        xaml_text_highlighter_vector_create( &t->text_highlighters );
    *v = t->text_highlighters;
    if (*v) __FIVector_1_Windows__CUI__CXaml__CDocuments__CTextHighlighter_AddRef( *v );
    return S_OK;
}
XAML_DEFINE_EVENT_PROP( tb6, ITextBlock6, struct xaml_text_block, IsTextTrimmedChanged, ev_trimmed, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBlock_Windows__CUI__CXaml__CControls__CIsTextTrimmedChangedEventArgs )
static const ITextBlock6Vtbl tb6_vtbl =
{ tb6_QueryInterface, tb6_AddRef, tb6_Release, tb6_GetIids, tb6_GetRuntimeClassName, tb6_GetTrustLevel, tb6_get_IsTextTrimmed, tb6_get_HorizontalTextAlignment, tb6_put_HorizontalTextAlignment, tb6_get_TextHighlighters, tb6_add_IsTextTrimmedChanged, tb6_remove_IsTextTrimmedChanged };
DEFINE_XAML_IINSPECTABLE( tb7, ITextBlock7, struct xaml_text_block, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tb7, ITextBlock7, struct xaml_text_block, SelectionFlyout, selection_flyout, IFlyoutBase )
static HRESULT WINAPI tb7_CopySelectionToClipboard( ITextBlock7 *i ) { return S_OK; }
static const ITextBlock7Vtbl tb7_vtbl =
{ tb7_QueryInterface, tb7_AddRef, tb7_Release, tb7_GetIids, tb7_GetRuntimeClassName, tb7_GetTrustLevel, tb7_get_SelectionFlyout, tb7_put_SelectionFlyout, tb7_CopySelectionToClipboard };

static HRESULT tb_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_text_block *t = CONTAINING_RECORD( o, struct xaml_text_block, fe.ui.obj );
    if (IsEqualGUID( r, &IID_ITextBlock ))  { *out = &t->ITextBlock_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlock2 )) { *out = &t->ITextBlock2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlock3 )) { *out = &t->ITextBlock3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlock4 )) { *out = &t->ITextBlock4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlock5 )) { *out = &t->ITextBlock5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlock6 )) { *out = &t->ITextBlock6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlock7 )) { *out = &t->ITextBlock7_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void tb_destroy( struct xaml_object *o )
{
    struct xaml_text_block *t = CONTAINING_RECORD( o, struct xaml_text_block, fe.ui.obj );
    if (t->text) WindowsDeleteString( t->text );
    if (t->inlines)
    {
        xaml_inline_collection_set_owner( t->inlines, NULL );
        IVector_Inline_Release( t->inlines );
    }
    if (t->text_highlighters) __FIVector_1_Windows__CUI__CXaml__CDocuments__CTextHighlighter_Release( t->text_highlighters );
    if (t->font_family) IFontFamily_Release( t->font_family );
    if (t->foreground) IBrush_Release( t->foreground );
    if (t->sel_highlight_color) ISolidColorBrush_Release( t->sel_highlight_color );
    if (t->selection_flyout) IFlyoutBase_Release( t->selection_flyout );
    xaml_event_list_destroy( &t->ev_sel_changed );
    xaml_event_list_destroy( &t->ev_ctx_menu );
    xaml_event_list_destroy( &t->ev_trimmed );
}
static HRESULT tb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_text_block *t = CONTAINING_RECORD( o, struct xaml_text_block, fe.ui.obj );
    if (!wcscmp( name, L"Text" ))
    { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { xaml_replace_hstring( &t->text, s ); WindowsDeleteString( s ); xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"FontSize" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { t->font_size = d; xaml_fe_mark_prop_set( &t->fe, XAML_PROP_FONT_SIZE ); xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"Foreground" ))
    { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&t->foreground, b ); if (b) IBrush_Release( b ); xaml_fe_mark_prop_set( &t->fe, XAML_PROP_FOREGROUND ); xaml_uielement_invalidate_visual( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"OpticalMarginAlignment" ) || !wcscmp( name, L"TextLineBounds" ))
    { return S_OK; }
    else if (!wcscmp( name, L"Padding" ))
    { Thickness th; if (SUCCEEDED(xaml_unbox_thickness( val, &th ))) { t->padding = th; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"MaxLines" ))
    { INT32 m; if (SUCCEEDED(xaml_unbox_int32( val, &m ))) { t->max_lines = m; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"TextWrapping" ))
    {
        INT32 i32;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 )))
        {
            t->text_wrapping = (TextWrapping)i32;
            xaml_uielement_invalidate_measure( &t->fe.ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Wrap" )) t->text_wrapping = TextWrapping_Wrap;
            else if (b && !_wcsicmp( b, L"WrapWholeWords" )) t->text_wrapping = TextWrapping_WrapWholeWords;
            else t->text_wrapping = TextWrapping_NoWrap;
            WindowsDeleteString( s );
            xaml_uielement_invalidate_measure( &t->fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"TextTrimming" ))
    {
        INT32 i32;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 )))
        {
            t->text_trimming = (TextTrimming)i32;
            xaml_uielement_invalidate_visual( &t->fe.ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"CharacterEllipsis" )) t->text_trimming = TextTrimming_CharacterEllipsis;
            else if (b && !_wcsicmp( b, L"WordEllipsis" )) t->text_trimming = TextTrimming_WordEllipsis;
            else if (b && !_wcsicmp( b, L"Clip" )) t->text_trimming = TextTrimming_Clip;
            else t->text_trimming = TextTrimming_None;
            WindowsDeleteString( s );
            xaml_uielement_invalidate_visual( &t->fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"TextAlignment" ))
    {
        INT32 i32;
        HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 )))
        {
            t->text_alignment = (TextAlignment)i32;
            xaml_uielement_invalidate_visual( &t->fe.ui );
            return S_OK;
        }
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Center" )) t->text_alignment = TextAlignment_Center;
            else if (b && (!_wcsicmp( b, L"Right" ) || !_wcsicmp( b, L"End" ))) t->text_alignment = TextAlignment_Right;
            else if (b && !_wcsicmp( b, L"Justify" )) t->text_alignment = TextAlignment_Justify;
            else if (b && !_wcsicmp( b, L"DetectFromContent" )) t->text_alignment = TextAlignment_DetectFromContent;
            else t->text_alignment = TextAlignment_Left;
            WindowsDeleteString( s );
            xaml_uielement_invalidate_visual( &t->fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"FontFamily" ))
    {
        IFontFamily *ff = NULL;
        if (SUCCEEDED(xaml_unbox_font_family( val, &ff )))
        {
            xaml_replace_iface( (void **)&t->font_family, ff );
            if (ff) IFontFamily_Release( ff );
            xaml_uielement_invalidate_measure( &t->fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"FontWeight" ))
    {
        FontWeight fw;
        if (SUCCEEDED(xaml_unbox_font_weight( val, &fw )))
        {
            t->font_weight = fw;
            xaml_uielement_invalidate_measure( &t->fe.ui );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"FontStyle" ))
    {
        FontStyle fs;
        if (SUCCEEDED(xaml_unbox_font_style( val, &fs )))
        {
            t->font_style = fs;
            xaml_uielement_invalidate_measure( &t->fe.ui );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static HRESULT tb_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_text_block *t = CONTAINING_RECORD( o, struct xaml_text_block, fe.ui.obj );
    if (!wcscmp( name, L"Text" )) return xaml_box_hstring( t->text, val );
    if (!wcscmp( name, L"FontSize" )) return xaml_box_double( t->font_size, val );
    if (!wcscmp( name, L"FontFamily" )) return xaml_return_iface( t->font_family, (void **)val );
    if (!wcscmp( name, L"Foreground" )) return xaml_return_iface( t->foreground, (void **)val );
    if (!wcscmp( name, L"Padding" )) return xaml_box_thickness( t->padding, val );
    if (!wcscmp( name, L"TextWrapping" )) return xaml_box_int32( (INT32)t->text_wrapping, val );
    if (!wcscmp( name, L"TextTrimming" )) return xaml_box_int32( (INT32)t->text_trimming, val );
    if (!wcscmp( name, L"TextAlignment" )) return xaml_box_int32( (INT32)t->text_alignment, val );
    if (!wcscmp( name, L"Inlines" ) && t->inlines)
    {
        *val = (IInspectable *)t->inlines;
        IInspectable_AddRef( *val );
        return S_OK;
    }
    return E_NOTIMPL;
}
static HRESULT tb_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_text_block *t = CONTAINING_RECORD( o, struct xaml_text_block, fe.ui.obj );
    IInline *inl = NULL;
    HSTRING s = NULL;
    if (child && t->inlines && SUCCEEDED(IInspectable_QueryInterface( child, &IID_IInline, (void **)&inl )) && inl)
    {
        HRESULT hr = IVector_Inline_Append( t->inlines, inl );
        IInline_Release( inl );
        xaml_uielement_invalidate_measure( &t->fe.ui );
        return hr;
    }
    if (SUCCEEDED(xaml_unbox_string( child, &s )))
    {
        xaml_replace_hstring( &t->text, s );
        WindowsDeleteString( s );
        xaml_uielement_invalidate_measure( &t->fe.ui );
        return S_OK;
    }
    return S_OK;
}
static const struct xaml_vtable_hooks tb_hooks =
{ &xaml_frameworkelement_hooks, tb_qi, tb_destroy, tb_measure, NULL, NULL, NULL, NULL, NULL, tb_set_prop, tb_get_prop, tb_add_child, NULL };

struct tb_factory
{
    IActivationFactory IActivationFactory_iface;
    ITextBlockStatics ITextBlockStatics_iface;
    ITextBlockStatics2 ITextBlockStatics2_iface;
    ITextBlockStatics3 ITextBlockStatics3_iface;
    ITextBlockStatics5 ITextBlockStatics5_iface;
    ITextBlockStatics6 ITextBlockStatics6_iface;
    ITextBlockStatics7 ITextBlockStatics7_iface;
};
static inline struct tb_factory *tbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct tb_factory *f = tbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlockStatics ))  { *o = &f->ITextBlockStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlockStatics2 )) { *o = &f->ITextBlockStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlockStatics3 )) { *o = &f->ITextBlockStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlockStatics5 )) { *o = &f->ITextBlockStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlockStatics6 )) { *o = &f->ITextBlockStatics6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBlockStatics7 )) { *o = &f->ITextBlockStatics7_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI tbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_text_block *t = calloc( 1, sizeof(*t) );
    if (!t) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &t->fe, XAML_CLASS_TEXT_BLOCK, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, &tb_hooks, NULL );
    t->ITextBlock_iface.lpVtbl = &tb_vtbl; t->ITextBlock2_iface.lpVtbl = &tb2_vtbl;
    t->ITextBlock3_iface.lpVtbl = &tb3_vtbl; t->ITextBlock4_iface.lpVtbl = &tb4_vtbl;
    t->ITextBlock5_iface.lpVtbl = &tb5_vtbl; t->ITextBlock6_iface.lpVtbl = &tb6_vtbl;
    t->ITextBlock7_iface.lpVtbl = &tb7_vtbl;
    t->font_size = 14.0; t->font_weight.Weight = 400;
    t->text_alignment = TextAlignment_Left;
    t->text_wrapping = TextWrapping_NoWrap;
    t->is_color_font_enabled = TRUE; t->is_text_scale_enabled = TRUE;
    xaml_inline_collection_create_owned( &t->fe.ui, &t->inlines );
    xaml_event_list_init( &t->ev_sel_changed ); xaml_event_list_init( &t->ev_ctx_menu ); xaml_event_list_init( &t->ev_trimmed );
    *o = (IInspectable *)&t->ITextBlock_iface;
    return S_OK;
}
static const IActivationFactoryVtbl tbf_vtbl = { tbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tbf_ActivateInstance };

DEFINE_IINSPECTABLE( tbf_st, ITextBlockStatics, struct tb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, FontSize, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, FontFamily, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, FontWeight, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, FontStyle, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, FontStretch, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, CharacterSpacing, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, Foreground, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, TextWrapping, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, TextTrimming, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, TextAlignment, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, Text, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, Padding, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, LineHeight, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, LineStackingStrategy, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, IsTextSelectionEnabled, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st, ITextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, SelectedText, FALSE )
static const ITextBlockStaticsVtbl tbf_st_vtbl =
{
    tbf_st_QueryInterface, tbf_st_AddRef, tbf_st_Release, tbf_st_GetIids, tbf_st_GetRuntimeClassName, tbf_st_GetTrustLevel,
    tbf_st_get_FontSizeProperty, tbf_st_get_FontFamilyProperty, tbf_st_get_FontWeightProperty,
    tbf_st_get_FontStyleProperty, tbf_st_get_FontStretchProperty, tbf_st_get_CharacterSpacingProperty,
    tbf_st_get_ForegroundProperty, tbf_st_get_TextWrappingProperty, tbf_st_get_TextTrimmingProperty,
    tbf_st_get_TextAlignmentProperty, tbf_st_get_TextProperty, tbf_st_get_PaddingProperty,
    tbf_st_get_LineHeightProperty, tbf_st_get_LineStackingStrategyProperty,
    tbf_st_get_IsTextSelectionEnabledProperty, tbf_st_get_SelectedTextProperty,
};
DEFINE_IINSPECTABLE( tbf_st2, ITextBlockStatics2, struct tb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbf_st2, ITextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, SelectionHighlightColor, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st2, ITextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, MaxLines, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st2, ITextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, TextLineBounds, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st2, ITextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, OpticalMarginAlignment, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st2, ITextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, IsColorFontEnabled, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st2, ITextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, TextReadingOrder, FALSE )
static const ITextBlockStatics2Vtbl tbf_st2_vtbl =
{ tbf_st2_QueryInterface, tbf_st2_AddRef, tbf_st2_Release, tbf_st2_GetIids, tbf_st2_GetRuntimeClassName, tbf_st2_GetTrustLevel, tbf_st2_get_SelectionHighlightColorProperty, tbf_st2_get_MaxLinesProperty, tbf_st2_get_TextLineBoundsProperty, tbf_st2_get_OpticalMarginAlignmentProperty, tbf_st2_get_IsColorFontEnabledProperty, tbf_st2_get_TextReadingOrderProperty };
DEFINE_IINSPECTABLE( tbf_st3, ITextBlockStatics3, struct tb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbf_st3, ITextBlockStatics3, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, IsTextScaleFactorEnabled, FALSE )
static const ITextBlockStatics3Vtbl tbf_st3_vtbl = { tbf_st3_QueryInterface, tbf_st3_AddRef, tbf_st3_Release, tbf_st3_GetIids, tbf_st3_GetRuntimeClassName, tbf_st3_GetTrustLevel, tbf_st3_get_IsTextScaleFactorEnabledProperty };
DEFINE_IINSPECTABLE( tbf_st5, ITextBlockStatics5, struct tb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbf_st5, ITextBlockStatics5, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, TextDecorations, FALSE )
static const ITextBlockStatics5Vtbl tbf_st5_vtbl = { tbf_st5_QueryInterface, tbf_st5_AddRef, tbf_st5_Release, tbf_st5_GetIids, tbf_st5_GetRuntimeClassName, tbf_st5_GetTrustLevel, tbf_st5_get_TextDecorationsProperty };
DEFINE_IINSPECTABLE( tbf_st6, ITextBlockStatics6, struct tb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbf_st6, ITextBlockStatics6, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, IsTextTrimmed, FALSE )
XAML_DEFINE_DP_GETTER( tbf_st6, ITextBlockStatics6, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, HorizontalTextAlignment, FALSE )
static const ITextBlockStatics6Vtbl tbf_st6_vtbl = { tbf_st6_QueryInterface, tbf_st6_AddRef, tbf_st6_Release, tbf_st6_GetIids, tbf_st6_GetRuntimeClassName, tbf_st6_GetTrustLevel, tbf_st6_get_IsTextTrimmedProperty, tbf_st6_get_HorizontalTextAlignmentProperty };
DEFINE_IINSPECTABLE( tbf_st7, ITextBlockStatics7, struct tb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tbf_st7, ITextBlockStatics7, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock, SelectionFlyout, FALSE )
static const ITextBlockStatics7Vtbl tbf_st7_vtbl = { tbf_st7_QueryInterface, tbf_st7_AddRef, tbf_st7_Release, tbf_st7_GetIids, tbf_st7_GetRuntimeClassName, tbf_st7_GetTrustLevel, tbf_st7_get_SelectionFlyoutProperty };
static struct tb_factory tbf_inst = { { &tbf_vtbl }, { &tbf_st_vtbl }, { &tbf_st2_vtbl }, { &tbf_st3_vtbl }, { &tbf_st5_vtbl }, { &tbf_st6_vtbl }, { &tbf_st7_vtbl } };

void xaml_text_block_get_local_style( ITextBlock *tb, IBrush **fg, IFontFamily **ff )
{
    struct xaml_object *obj;
    struct xaml_text_block *t;
    if (fg) *fg = NULL;
    if (ff) *ff = NULL;
    if (!tb) return;
    obj = xaml_object_from_inspectable( (IInspectable *)tb );
    if (!obj || obj->class_id != XAML_CLASS_TEXT_BLOCK) return;
    t = CONTAINING_RECORD( obj, struct xaml_text_block, fe.ui.obj );
    if (fg && t->foreground) { *fg = t->foreground; IBrush_AddRef( *fg ); }
    if (ff && t->font_family) { *ff = t->font_family; IFontFamily_AddRef( *ff ); }
}

/* ============================================================================
 * RichTextBlock
 * ============================================================================ */
struct xaml_rich_text_block
{
    struct xaml_frameworkelement fe;
    IRichTextBlock IRichTextBlock_iface;
    IRichTextBlock2 IRichTextBlock2_iface;
    IRichTextBlock3 IRichTextBlock3_iface;
    IRichTextBlock4 IRichTextBlock4_iface;
    IRichTextBlock5 IRichTextBlock5_iface;
    IRichTextBlock6 IRichTextBlock6_iface;
    IVector_Block *blocks;
    IVector_TextHighlighter *text_highlighters;
    DOUBLE font_size;
    IFontFamily *font_family;
    FontWeight font_weight;
    FontStyle font_style;
    FontStretch font_stretch;
    IBrush *foreground;
    TextWrapping text_wrapping;
    TextTrimming text_trimming;
    TextAlignment text_alignment;
    Thickness padding;
    DOUBLE line_height;
    LineStackingStrategy line_stacking;
    INT32 char_spacing;
    IRichTextBlockOverflow *overflow_target;
    boolean is_sel_enabled;
    DOUBLE text_indent;
    INT32 max_lines;
    TextLineBounds line_bounds;
    ISolidColorBrush *sel_highlight_color;
    OpticalMarginAlignment optical_margin;
    boolean is_color_font;
    TextReadingOrder reading_order;
    boolean is_text_scale;
    TextDecorations text_decorations;
    IFlyoutBase *sel_flyout;
    struct xaml_event_list ev_sel_changed;
    struct xaml_event_list ev_ctx_menu;
    struct xaml_event_list ev_trimmed;
};
DEFINE_XAML_IINSPECTABLE( rtb, IRichTextBlock, struct xaml_rich_text_block, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, FontSize, font_size, DOUBLE )
static HRESULT WINAPI rtb_get_FontFamily( IRichTextBlock *i, IFontFamily **v )
{
    struct xaml_rich_text_block *t = impl_from_IRichTextBlock( i );
    if (!v) return E_POINTER;
    if (t->font_family) { *v = t->font_family; IFontFamily_AddRef( *v ); return S_OK; }
    return xaml_media_create_font_family( NULL, NULL, NULL, v );
}
static HRESULT WINAPI rtb_put_FontFamily( IRichTextBlock *i, IFontFamily *v )
{
    struct xaml_rich_text_block *t = impl_from_IRichTextBlock( i );
    if (t->font_family) IFontFamily_Release( t->font_family );
    t->font_family = v;
    if (v) IFontFamily_AddRef( v );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, FontWeight, font_weight, FontWeight )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, FontStyle, font_style, FontStyle )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, FontStretch, font_stretch, FontStretch )
static HRESULT WINAPI rtb_get_Foreground( IRichTextBlock *i, IBrush **v )
{
    struct xaml_rich_text_block *t = impl_from_IRichTextBlock( i );
    ISolidColorBrush *scb = NULL;
    Color black = { 255, 0, 0, 0 };
    if (!v) return E_POINTER;
    if (t->foreground) { *v = t->foreground; IBrush_AddRef( *v ); return S_OK; }
    *v = NULL;
    if (SUCCEEDED(xaml_media_create_solid_color_brush( black, &scb )) && scb)
    {
        ISolidColorBrush_QueryInterface( scb, &IID_IBrush, (void **)v );
        ISolidColorBrush_Release( scb );
    }
    return S_OK;
}
static HRESULT WINAPI rtb_put_Foreground( IRichTextBlock *i, IBrush *v )
{
    struct xaml_rich_text_block *t = impl_from_IRichTextBlock( i );
    if (t->foreground) IBrush_Release( t->foreground );
    t->foreground = v;
    if (v) IBrush_AddRef( v );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, TextWrapping, text_wrapping, TextWrapping )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, TextTrimming, text_trimming, TextTrimming )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, TextAlignment, text_alignment, TextAlignment )
static HRESULT WINAPI rtb_get_Blocks( IRichTextBlock *i, __FIVector_1_Windows__CUI__CXaml__CDocuments__CBlock **v )
{
    struct xaml_rich_text_block *t = impl_from_IRichTextBlock( i );
    if (!v) return E_POINTER;
    if (!t->blocks) xaml_block_collection_create_owned( &t->fe.ui, &t->blocks );
    *v = t->blocks;
    if (*v) IVector_Block_AddRef( *v );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, Padding, padding, Thickness )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, LineHeight, line_height, DOUBLE )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, LineStackingStrategy, line_stacking, LineStackingStrategy )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, CharacterSpacing, char_spacing, INT32 )
XAML_DEFINE_IFACE_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, OverflowContentTarget, overflow_target, IRichTextBlockOverflow )
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, IsTextSelectionEnabled, is_sel_enabled, boolean )
static HRESULT WINAPI rtb_get_HasOverflowContent( IRichTextBlock *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI rtb_get_SelectedText( IRichTextBlock *i, HSTRING *v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI rtb_get_ContentStart( IRichTextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI rtb_get_ContentEnd( IRichTextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI rtb_get_SelectionStart( IRichTextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI rtb_get_SelectionEnd( IRichTextBlock *i, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI rtb_get_BaselineOffset( IRichTextBlock *i, DOUBLE *v ) { *v = impl_from_IRichTextBlock( i )->font_size * 0.8; return S_OK; }
XAML_DEFINE_EVENT_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, SelectionChanged, ev_sel_changed, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, ContextMenuOpening, ev_ctx_menu, IContextMenuOpeningEventHandler )
static HRESULT WINAPI rtb_SelectAll( IRichTextBlock *i ) { return S_OK; }
static HRESULT WINAPI rtb_Select( IRichTextBlock *i, ITextPointer *s, ITextPointer *e ) { return S_OK; }
static HRESULT WINAPI rtb_GetPositionFromPoint( IRichTextBlock *i, Point pt, ITextPointer **v ) { *v = NULL; return S_OK; }
static HRESULT WINAPI rtb_Focus( IRichTextBlock *i, FocusState fs, boolean *v ) { if (v) *v = TRUE; return S_OK; }
XAML_DEFINE_VAL_PROP( rtb, IRichTextBlock, struct xaml_rich_text_block, TextIndent, text_indent, DOUBLE )
static const IRichTextBlockVtbl rtb_vtbl =
{
    rtb_QueryInterface, rtb_AddRef, rtb_Release, rtb_GetIids, rtb_GetRuntimeClassName, rtb_GetTrustLevel,
    rtb_get_FontSize, rtb_put_FontSize, rtb_get_FontFamily, rtb_put_FontFamily, rtb_get_FontWeight, rtb_put_FontWeight,
    rtb_get_FontStyle, rtb_put_FontStyle, rtb_get_FontStretch, rtb_put_FontStretch, rtb_get_Foreground, rtb_put_Foreground,
    rtb_get_TextWrapping, rtb_put_TextWrapping, rtb_get_TextTrimming, rtb_put_TextTrimming, rtb_get_TextAlignment, rtb_put_TextAlignment,
    rtb_get_Blocks, rtb_get_Padding, rtb_put_Padding, rtb_get_LineHeight, rtb_put_LineHeight,
    rtb_get_LineStackingStrategy, rtb_put_LineStackingStrategy, rtb_get_CharacterSpacing, rtb_put_CharacterSpacing,
    rtb_get_OverflowContentTarget, rtb_put_OverflowContentTarget, rtb_get_IsTextSelectionEnabled, rtb_put_IsTextSelectionEnabled,
    rtb_get_HasOverflowContent, rtb_get_SelectedText, rtb_get_ContentStart, rtb_get_ContentEnd,
    rtb_get_SelectionStart, rtb_get_SelectionEnd, rtb_get_BaselineOffset,
    rtb_add_SelectionChanged, rtb_remove_SelectionChanged, rtb_add_ContextMenuOpening, rtb_remove_ContextMenuOpening,
    rtb_SelectAll, rtb_Select, rtb_GetPositionFromPoint, rtb_Focus, rtb_get_TextIndent, rtb_put_TextIndent,
};
DEFINE_XAML_IINSPECTABLE( rtb2, IRichTextBlock2, struct xaml_rich_text_block, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( rtb2, IRichTextBlock2, struct xaml_rich_text_block, MaxLines, max_lines, INT32 )
XAML_DEFINE_VAL_PROP( rtb2, IRichTextBlock2, struct xaml_rich_text_block, TextLineBounds, line_bounds, TextLineBounds )
XAML_DEFINE_IFACE_PROP( rtb2, IRichTextBlock2, struct xaml_rich_text_block, SelectionHighlightColor, sel_highlight_color, ISolidColorBrush )
XAML_DEFINE_VAL_PROP( rtb2, IRichTextBlock2, struct xaml_rich_text_block, OpticalMarginAlignment, optical_margin, OpticalMarginAlignment )
XAML_DEFINE_VAL_PROP( rtb2, IRichTextBlock2, struct xaml_rich_text_block, IsColorFontEnabled, is_color_font, boolean )
XAML_DEFINE_VAL_PROP( rtb2, IRichTextBlock2, struct xaml_rich_text_block, TextReadingOrder, reading_order, TextReadingOrder )
static const IRichTextBlock2Vtbl rtb2_vtbl =
{ rtb2_QueryInterface, rtb2_AddRef, rtb2_Release, rtb2_GetIids, rtb2_GetRuntimeClassName, rtb2_GetTrustLevel, rtb2_get_MaxLines, rtb2_put_MaxLines, rtb2_get_TextLineBounds, rtb2_put_TextLineBounds, rtb2_get_SelectionHighlightColor, rtb2_put_SelectionHighlightColor, rtb2_get_OpticalMarginAlignment, rtb2_put_OpticalMarginAlignment, rtb2_get_IsColorFontEnabled, rtb2_put_IsColorFontEnabled, rtb2_get_TextReadingOrder, rtb2_put_TextReadingOrder };
DEFINE_XAML_IINSPECTABLE( rtb3, IRichTextBlock3, struct xaml_rich_text_block, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( rtb3, IRichTextBlock3, struct xaml_rich_text_block, IsTextScaleFactorEnabled, is_text_scale, boolean )
static const IRichTextBlock3Vtbl rtb3_vtbl = { rtb3_QueryInterface, rtb3_AddRef, rtb3_Release, rtb3_GetIids, rtb3_GetRuntimeClassName, rtb3_GetTrustLevel, rtb3_get_IsTextScaleFactorEnabled, rtb3_put_IsTextScaleFactorEnabled };
DEFINE_XAML_IINSPECTABLE( rtb4, IRichTextBlock4, struct xaml_rich_text_block, &impl->fe.ui.obj )
XAML_DEFINE_VAL_PROP( rtb4, IRichTextBlock4, struct xaml_rich_text_block, TextDecorations, text_decorations, TextDecorations )
static const IRichTextBlock4Vtbl rtb4_vtbl = { rtb4_QueryInterface, rtb4_AddRef, rtb4_Release, rtb4_GetIids, rtb4_GetRuntimeClassName, rtb4_GetTrustLevel, rtb4_get_TextDecorations, rtb4_put_TextDecorations };
DEFINE_XAML_IINSPECTABLE( rtb5, IRichTextBlock5, struct xaml_rich_text_block, &impl->fe.ui.obj )
static HRESULT WINAPI rtb5_get_IsTextTrimmed( IRichTextBlock5 *i, boolean *v ) { *v = FALSE; return S_OK; }
XAML_DEFINE_VAL_PROP( rtb5, IRichTextBlock5, struct xaml_rich_text_block, HorizontalTextAlignment, text_alignment, TextAlignment )
static HRESULT WINAPI rtb5_get_TextHighlighters( IRichTextBlock5 *i, __FIVector_1_Windows__CUI__CXaml__CDocuments__CTextHighlighter **v )
{
    struct xaml_rich_text_block *t = impl_from_IRichTextBlock5( i );
    if (!v) return E_POINTER;
    if (!t->text_highlighters) xaml_text_highlighter_vector_create( &t->text_highlighters );
    *v = t->text_highlighters;
    if (*v) __FIVector_1_Windows__CUI__CXaml__CDocuments__CTextHighlighter_AddRef( *v );
    return S_OK;
}
XAML_DEFINE_EVENT_PROP( rtb5, IRichTextBlock5, struct xaml_rich_text_block, IsTextTrimmedChanged, ev_trimmed, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CRichTextBlock_Windows__CUI__CXaml__CControls__CIsTextTrimmedChangedEventArgs )
static const IRichTextBlock5Vtbl rtb5_vtbl = { rtb5_QueryInterface, rtb5_AddRef, rtb5_Release, rtb5_GetIids, rtb5_GetRuntimeClassName, rtb5_GetTrustLevel, rtb5_get_IsTextTrimmed, rtb5_get_HorizontalTextAlignment, rtb5_put_HorizontalTextAlignment, rtb5_get_TextHighlighters, rtb5_add_IsTextTrimmedChanged, rtb5_remove_IsTextTrimmedChanged };
DEFINE_XAML_IINSPECTABLE( rtb6, IRichTextBlock6, struct xaml_rich_text_block, &impl->fe.ui.obj )
XAML_DEFINE_IFACE_PROP( rtb6, IRichTextBlock6, struct xaml_rich_text_block, SelectionFlyout, sel_flyout, IFlyoutBase )
static HRESULT WINAPI rtb6_CopySelectionToClipboard( IRichTextBlock6 *i ) { return S_OK; }
static const IRichTextBlock6Vtbl rtb6_vtbl = { rtb6_QueryInterface, rtb6_AddRef, rtb6_Release, rtb6_GetIids, rtb6_GetRuntimeClassName, rtb6_GetTrustLevel, rtb6_get_SelectionFlyout, rtb6_put_SelectionFlyout, rtb6_CopySelectionToClipboard };

static HRESULT rtb_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_rich_text_block *t = CONTAINING_RECORD( o, struct xaml_rich_text_block, fe.ui.obj );
    if (IsEqualGUID( r, &IID_IRichTextBlock ))  { *out = &t->IRichTextBlock_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlock2 )) { *out = &t->IRichTextBlock2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlock3 )) { *out = &t->IRichTextBlock3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlock4 )) { *out = &t->IRichTextBlock4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlock5 )) { *out = &t->IRichTextBlock5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlock6 )) { *out = &t->IRichTextBlock6_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void rtb_destroy( struct xaml_object *o )
{
    struct xaml_rich_text_block *t = CONTAINING_RECORD( o, struct xaml_rich_text_block, fe.ui.obj );
    if (t->blocks)
    {
        xaml_block_collection_set_owner( t->blocks, NULL );
        IVector_Block_Release( t->blocks );
    }
    if (t->text_highlighters) __FIVector_1_Windows__CUI__CXaml__CDocuments__CTextHighlighter_Release( t->text_highlighters );
    if (t->font_family) IFontFamily_Release( t->font_family );
    if (t->foreground) IBrush_Release( t->foreground );
    if (t->overflow_target) IRichTextBlockOverflow_Release( t->overflow_target );
    if (t->sel_highlight_color) ISolidColorBrush_Release( t->sel_highlight_color );
    if (t->sel_flyout) IFlyoutBase_Release( t->sel_flyout );
    xaml_event_list_destroy( &t->ev_sel_changed ); xaml_event_list_destroy( &t->ev_ctx_menu ); xaml_event_list_destroy( &t->ev_trimmed );
}

static WCHAR *rtb_collect_blocks_text( IVector_Block *blocks, UINT32 *out_len )
{
    UINT32 bcount = 0, bi, cap = 64, len = 0;
    WCHAR *acc;
    if (out_len) *out_len = 0;
    if (!blocks) return NULL;
    IVector_Block_get_Size( blocks, &bcount );
    if (!bcount) return NULL;
    acc = malloc( cap * sizeof(WCHAR) );
    if (!acc) return NULL;
    acc[0] = 0;
    for (bi = 0; bi < bcount; bi++)
    {
        IBlock *blk = NULL;
        if (SUCCEEDED(IVector_Block_GetAt( blocks, bi, &blk )) && blk)
        {
            IParagraph *para = NULL;
            if (SUCCEEDED(IBlock_QueryInterface( blk, &IID_IParagraph, (void **)&para )) && para)
            {
                IVector_Inline *inls = NULL;
                if (SUCCEEDED(IParagraph_get_Inlines( para, &inls )) && inls)
                {
                    UINT32 before = len;
                    if (len > 0 && acc[len - 1] != '\n')
                        tb_append_wstr( &acc, &len, &cap, L"\n", 1 );
                    tb_collect_inlines_recursive( inls, &acc, &len, &cap, 0 );
                    if (len == before + 1 && before > 0 && acc[before] == '\n')
                    {
                        len = before;
                        acc[len] = 0;
                    }
                    IVector_Inline_Release( inls );
                }
                IParagraph_Release( para );
            }
            IBlock_Release( blk );
        }
    }
    if (!len) { free( acc ); return NULL; }
    if (out_len) *out_len = len;
    return acc;
}

static void rtb_collect_ui_inlines( struct xaml_uielement *owner, IVector_Inline *inlines,
                                    struct xaml_uielement **out, UINT32 *count, UINT32 cap, int depth )
{
    UINT32 n = 0, i;
    if (!inlines || depth > 16) return;
    IVector_Inline_get_Size( inlines, &n );
    for (i = 0; i < n && *count < cap; i++)
    {
        IInline *inl = NULL;
        if (SUCCEEDED(IVector_Inline_GetAt( inlines, i, &inl )) && inl)
        {
            IInlineUIContainer *iuic = NULL;
            ISpan *span = NULL;
            if (SUCCEEDED(IInline_QueryInterface( inl, &IID_IInlineUIContainer, (void **)&iuic )) && iuic)
            {
                IUIElement *child = NULL;
                if (SUCCEEDED(IInlineUIContainer_get_Child( iuic, &child )) && child)
                {
                    struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)child );
                    if (cu)
                    {
                        if (!cu->parent) cu->parent = owner;
                        out[(*count)++] = cu;
                    }
                    IUIElement_Release( child );
                }
                IInlineUIContainer_Release( iuic );
            }
            else if (SUCCEEDED(IInline_QueryInterface( inl, &IID_ISpan, (void **)&span )) && span)
            {
                IVector_Inline *sub = NULL;
                if (SUCCEEDED(ISpan_get_Inlines( span, &sub )) && sub)
                {
                    rtb_collect_ui_inlines( owner, sub, out, count, cap, depth + 1 );
                    IVector_Inline_Release( sub );
                }
                ISpan_Release( span );
            }
            IInline_Release( inl );
        }
    }
}

static UINT32 rtb_collect_ui_children( struct xaml_rich_text_block *rtb, struct xaml_uielement **out, UINT32 cap )
{
    UINT32 bcount = 0, bi, count = 0;
    if (!rtb || !rtb->blocks) return 0;
    IVector_Block_get_Size( rtb->blocks, &bcount );
    for (bi = 0; bi < bcount && count < cap; bi++)
    {
        IBlock *blk = NULL;
        if (SUCCEEDED(IVector_Block_GetAt( rtb->blocks, bi, &blk )) && blk)
        {
            IParagraph *para = NULL;
            if (SUCCEEDED(IBlock_QueryInterface( blk, &IID_IParagraph, (void **)&para )) && para)
            {
                IVector_Inline *inls = NULL;
                if (SUCCEEDED(IParagraph_get_Inlines( para, &inls )) && inls)
                {
                    rtb_collect_ui_inlines( &rtb->fe.ui, inls, out, &count, cap, 0 );
                    IVector_Inline_Release( inls );
                }
                IParagraph_Release( para );
            }
            IBlock_Release( blk );
        }
    }
    return count;
}

static UINT32 rtb_get_children_count( struct xaml_uielement *elem )
{
    struct xaml_rich_text_block *rtb = CONTAINING_RECORD( elem, struct xaml_rich_text_block, fe.ui );
    struct xaml_uielement *tmp[32];
    return rtb_collect_ui_children( rtb, tmp, ARRAY_SIZE( tmp ) );
}

static struct xaml_uielement *rtb_get_child( struct xaml_uielement *elem, UINT32 idx )
{
    struct xaml_rich_text_block *rtb = CONTAINING_RECORD( elem, struct xaml_rich_text_block, fe.ui );
    struct xaml_uielement *tmp[32];
    UINT32 n = rtb_collect_ui_children( rtb, tmp, ARRAY_SIZE( tmp ) );
    return idx < n ? tmp[idx] : NULL;
}

static HRESULT rtb_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_rich_text_block *rtb = CONTAINING_RECORD( elem, struct xaml_rich_text_block, fe.ui );
    const struct xaml_render_backend *rb = xaml_get_render_backend();
    DOUBLE pad_w = rtb->padding.Left + rtb->padding.Right;
    DOUBLE pad_h = rtb->padding.Top + rtb->padding.Bottom;
    DOUBLE max_w = isfinite( avail.Width ) ? fmax( 0.0, (DOUBLE)avail.Width - pad_w ) : INFINITY;
    DOUBLE fsz = rtb->font_size > 0.0 ? rtb->font_size : 14.0;
    IFontFamily *inh_ff = rtb->font_family;
    UINT32 len = 0, ui_n, k;
    WCHAR *buf = NULL;
    Size text_sz = { 0.0f, 0.0f };
    struct xaml_uielement *ui_ch[32];
    FLOAT ui_w = 0.0f, ui_h = 0.0f;

    ui_n = rtb_collect_ui_children( rtb, ui_ch, ARRAY_SIZE( ui_ch ) );
    if (ui_n)
    {
        Size ch_avail = { isfinite( max_w ) ? (FLOAT)max_w : avail.Width, avail.Height };
        for (k = 0; k < ui_n; k++)
        {
            IUIElement_Measure( &ui_ch[k]->IUIElement_iface, ch_avail );
            ui_w += ui_ch[k]->desired_size.Width;
            if (ui_ch[k]->desired_size.Height > ui_h) ui_h = ui_ch[k]->desired_size.Height;
        }
    }

    if (rtb->blocks)
        buf = rtb_collect_blocks_text( rtb->blocks, &len );

    if (buf && len)
    {
        BOOL measured = FALSE;
        if (inh_ff) IFontFamily_AddRef( inh_ff );
        if (!(rtb->fe.local_prop_mask & XAML_PROP_FONT_SIZE) && fsz == 14.0)
            tb_inherit_ancestor_font( elem, &fsz, &inh_ff );
        else if (!inh_ff)
            tb_inherit_ancestor_font( elem, NULL, &inh_ff );

        if (rb && rb->measure_text)
        {
            HSTRING ff_src = NULL;
            const WCHAR *ff_name = L"Segoe UI";
            if (inh_ff && SUCCEEDED(IFontFamily_get_Source( inh_ff, &ff_src )) && ff_src)
                ff_name = WindowsGetStringRawBuffer( ff_src, NULL );
            if (SUCCEEDED(rb->measure_text( buf, len, ff_name, fsz, rtb->font_weight.Weight,
                                            rtb->font_style, max_w, rtb->text_wrapping, &text_sz )))
                measured = TRUE;
            if (ff_src) WindowsDeleteString( ff_src );
        }
        if (inh_ff) IFontFamily_Release( inh_ff );
        if (!measured)
        {
            DOUBLE char_w = fsz * 0.56;
            DOUBLE line_h = rtb->line_height > 0.0 ? rtb->line_height : (fsz * 1.35);
            UINT32 lines = 1, i;
            DOUBLE max_line_w = 0.0, cur_w = 0.0;
            for (i = 0; i < len; i++)
            {
                if (buf[i] == '\n') { if (cur_w > max_line_w) max_line_w = cur_w; cur_w = 0.0; lines++; continue; }
                if (buf[i] == '\r') continue;
                cur_w += char_w;
                if (rtb->text_wrapping != TextWrapping_NoWrap && isfinite( max_w ) && max_w > char_w && cur_w > max_w)
                {
                    if (cur_w - char_w > max_line_w) max_line_w = cur_w - char_w;
                    cur_w = char_w;
                    lines++;
                }
            }
            if (cur_w > max_line_w) max_line_w = cur_w;
            text_sz.Width = (FLOAT)max_line_w;
            text_sz.Height = (FLOAT)(lines * line_h);
        }
        if (rtb->max_lines > 0)
        {
            DOUBLE line_h = rtb->line_height > 0.0 ? rtb->line_height : (fsz * 1.35);
            FLOAT max_h = (FLOAT)(rtb->max_lines * line_h);
            if (text_sz.Height > max_h) text_sz.Height = max_h;
        }
        free( buf );
    }

    desired->Width = fmaxf( text_sz.Width, ui_w ) + (FLOAT)pad_w;
    desired->Height = (text_sz.Height > 0.0f && ui_h > 0.0f ? text_sz.Height + ui_h : fmaxf( text_sz.Height, ui_h )) + (FLOAT)pad_h;
    return S_OK;
}

static HRESULT rtb_arrange( struct xaml_uielement *elem, Rect final_rc, Size *render_sz )
{
    struct xaml_rich_text_block *rtb = CONTAINING_RECORD( elem, struct xaml_rich_text_block, fe.ui );
    struct xaml_uielement *ui_ch[32];
    UINT32 ui_n = rtb_collect_ui_children( rtb, ui_ch, ARRAY_SIZE( ui_ch ) ), k;
    FLOAT x = (FLOAT)rtb->padding.Left;
    FLOAT y = (FLOAT)rtb->padding.Top;
    for (k = 0; k < ui_n; k++)
    {
        Rect cr = { x, y, ui_ch[k]->desired_size.Width, ui_ch[k]->desired_size.Height };
        IUIElement_Arrange( &ui_ch[k]->IUIElement_iface, cr );
        x += cr.Width;
    }
    render_sz->Width = final_rc.Width;
    render_sz->Height = final_rc.Height;
    return S_OK;
}

static HRESULT rtb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_rich_text_block *t = CONTAINING_RECORD( o, struct xaml_rich_text_block, fe.ui.obj );
    if (!wcscmp( name, L"FontSize" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { t->font_size = d; xaml_fe_mark_prop_set( &t->fe, XAML_PROP_FONT_SIZE ); xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"Foreground" ))
    { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&t->foreground, b ); if (b) IBrush_Release( b ); xaml_fe_mark_prop_set( &t->fe, XAML_PROP_FOREGROUND ); xaml_uielement_invalidate_visual( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"Padding" ))
    { Thickness th; if (SUCCEEDED(xaml_unbox_thickness( val, &th ))) { t->padding = th; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"MaxLines" ))
    { INT32 m; if (SUCCEEDED(xaml_unbox_int32( val, &m ))) { t->max_lines = m; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"LineHeight" ))
    { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { t->line_height = d; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"TextWrapping" ))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { t->text_wrapping = (TextWrapping)i32; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Wrap" )) t->text_wrapping = TextWrapping_Wrap;
            else if (b && !_wcsicmp( b, L"WrapWholeWords" )) t->text_wrapping = TextWrapping_WrapWholeWords;
            else t->text_wrapping = TextWrapping_NoWrap;
            WindowsDeleteString( s ); xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK;
        }
    }
    else if (!wcscmp( name, L"TextTrimming" ))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { t->text_trimming = (TextTrimming)i32; xaml_uielement_invalidate_visual( &t->fe.ui ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"CharacterEllipsis" )) t->text_trimming = TextTrimming_CharacterEllipsis;
            else if (b && !_wcsicmp( b, L"WordEllipsis" )) t->text_trimming = TextTrimming_WordEllipsis;
            else if (b && !_wcsicmp( b, L"Clip" )) t->text_trimming = TextTrimming_Clip;
            else t->text_trimming = TextTrimming_None;
            WindowsDeleteString( s ); xaml_uielement_invalidate_visual( &t->fe.ui ); return S_OK;
        }
    }
    else if (!wcscmp( name, L"TextAlignment" ) || !wcscmp( name, L"HorizontalTextAlignment" ))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( val, &i32 ))) { t->text_alignment = (TextAlignment)i32; xaml_uielement_invalidate_visual( &t->fe.ui ); return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( val, &s )))
        {
            const WCHAR *b = WindowsGetStringRawBuffer( s, NULL );
            if (b && !_wcsicmp( b, L"Center" )) t->text_alignment = TextAlignment_Center;
            else if (b && (!_wcsicmp( b, L"Right" ) || !_wcsicmp( b, L"End" ))) t->text_alignment = TextAlignment_Right;
            else if (b && !_wcsicmp( b, L"Justify" )) t->text_alignment = TextAlignment_Justify;
            else t->text_alignment = TextAlignment_Left;
            WindowsDeleteString( s ); xaml_uielement_invalidate_visual( &t->fe.ui ); return S_OK;
        }
    }
    else if (!wcscmp( name, L"FontFamily" ))
    { IFontFamily *ff = NULL; if (SUCCEEDED(xaml_unbox_font_family( val, &ff ))) { xaml_replace_iface( (void **)&t->font_family, ff ); if (ff) IFontFamily_Release( ff ); xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"FontWeight" ))
    { FontWeight fw; if (SUCCEEDED(xaml_unbox_font_weight( val, &fw ))) { t->font_weight = fw; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"FontStyle" ))
    { FontStyle fs; if (SUCCEEDED(xaml_unbox_font_style( val, &fs ))) { t->font_style = fs; xaml_uielement_invalidate_measure( &t->fe.ui ); return S_OK; } }
    else if (!wcscmp( name, L"IsTextSelectionEnabled" ))
    { boolean b; if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { t->is_sel_enabled = b; return S_OK; } }
    else if (!wcscmp( name, L"OpticalMarginAlignment" ) || !wcscmp( name, L"TextLineBounds" ))
    { return S_OK; }
    return E_NOTIMPL;
}

static HRESULT rtb_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_rich_text_block *t = CONTAINING_RECORD( o, struct xaml_rich_text_block, fe.ui.obj );
    if (!wcscmp( name, L"Blocks" ))
    {
        IVector_Block *b = NULL;
        rtb_get_Blocks( &t->IRichTextBlock_iface, &b );
        *val = (IInspectable *)b;
        return S_OK;
    }
    if (!wcscmp( name, L"FontSize" )) return xaml_box_double( t->font_size, val );
    if (!wcscmp( name, L"Foreground" )) return xaml_return_iface( t->foreground, (void **)val );
    if (!wcscmp( name, L"MaxLines" )) return xaml_box_int32( t->max_lines, val );
    return E_NOTIMPL;
}

static HRESULT rtb_add_child( struct xaml_object *o, IInspectable *child )
{
    struct xaml_rich_text_block *t = CONTAINING_RECORD( o, struct xaml_rich_text_block, fe.ui.obj );
    IBlock *blk = NULL;
    if (!child) return E_INVALIDARG;
    if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IBlock, (void **)&blk )) && blk)
    {
        IVector_Block *blks = NULL;
        rtb_get_Blocks( &t->IRichTextBlock_iface, &blks );
        if (blks)
        {
            IVector_Block_Append( blks, blk );
            IVector_Block_Release( blks );
        }
        IBlock_Release( blk );
        return S_OK;
    }
    return E_NOTIMPL;
}

void xaml_rich_text_block_get_local_style( IRichTextBlock *rtb, IBrush **fg, IFontFamily **ff )
{
    struct xaml_object *o;
    struct xaml_rich_text_block *t;
    if (fg) *fg = NULL;
    if (ff) *ff = NULL;
    if (!rtb) return;
    o = xaml_object_from_inspectable( (IInspectable *)rtb );
    if (!o || o->class_id != XAML_CLASS_RICH_TEXT_BLOCK) return;
    t = CONTAINING_RECORD( o, struct xaml_rich_text_block, fe.ui.obj );
    if (fg && t->foreground) { *fg = t->foreground; IBrush_AddRef( *fg ); }
    if (ff && t->font_family) { *ff = t->font_family; IFontFamily_AddRef( *ff ); }
}

static const struct xaml_vtable_hooks rtb_hooks =
{
    &xaml_frameworkelement_hooks, rtb_qi, rtb_destroy,
    rtb_measure, rtb_arrange, NULL, NULL, rtb_get_children_count, rtb_get_child,
    rtb_set_prop, rtb_get_prop, rtb_add_child, NULL
};

struct rtb_factory
{
    IActivationFactory IActivationFactory_iface;
    IRichTextBlockStatics IRichTextBlockStatics_iface;
    IRichTextBlockStatics2 IRichTextBlockStatics2_iface;
    IRichTextBlockStatics3 IRichTextBlockStatics3_iface;
    IRichTextBlockStatics4 IRichTextBlockStatics4_iface;
    IRichTextBlockStatics5 IRichTextBlockStatics5_iface;
    IRichTextBlockStatics6 IRichTextBlockStatics6_iface;
};
static inline struct rtb_factory *rtbf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rtb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rtbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rtb_factory *f = rtbf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlockStatics ))  { *o = &f->IRichTextBlockStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlockStatics2 )) { *o = &f->IRichTextBlockStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlockStatics3 )) { *o = &f->IRichTextBlockStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlockStatics4 )) { *o = &f->IRichTextBlockStatics4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlockStatics5 )) { *o = &f->IRichTextBlockStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRichTextBlockStatics6 )) { *o = &f->IRichTextBlockStatics6_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI rtbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_rich_text_block *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY;
    xaml_frameworkelement_init( &t->fe, XAML_CLASS_RICH_TEXT_BLOCK, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, &rtb_hooks, NULL );
    t->IRichTextBlock_iface.lpVtbl = &rtb_vtbl; t->IRichTextBlock2_iface.lpVtbl = &rtb2_vtbl;
    t->IRichTextBlock3_iface.lpVtbl = &rtb3_vtbl; t->IRichTextBlock4_iface.lpVtbl = &rtb4_vtbl;
    t->IRichTextBlock5_iface.lpVtbl = &rtb5_vtbl; t->IRichTextBlock6_iface.lpVtbl = &rtb6_vtbl;
    t->font_size = 14.0; t->font_weight.Weight = 400; t->is_color_font = TRUE; t->is_text_scale = TRUE;
    t->text_alignment = TextAlignment_Left;
    t->text_wrapping = TextWrapping_Wrap;
    xaml_event_list_init( &t->ev_sel_changed ); xaml_event_list_init( &t->ev_ctx_menu ); xaml_event_list_init( &t->ev_trimmed );
    *o = (IInspectable *)&t->IRichTextBlock_iface;
    return S_OK;
}
static const IActivationFactoryVtbl rtbf_vtbl = { rtbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rtbf_ActivateInstance };
DEFINE_IINSPECTABLE( rtbf_st, IRichTextBlockStatics, struct rtb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, FontSize, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, FontFamily, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, FontWeight, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, FontStyle, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, FontStretch, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, Foreground, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextWrapping, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextTrimming, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextAlignment, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, Padding, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, LineHeight, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, LineStackingStrategy, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, CharacterSpacing, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, OverflowContentTarget, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, IsTextSelectionEnabled, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, HasOverflowContent, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, SelectedText, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st, IRichTextBlockStatics, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextIndent, FALSE )
static const IRichTextBlockStaticsVtbl rtbf_st_vtbl =
{
    rtbf_st_QueryInterface, rtbf_st_AddRef, rtbf_st_Release, rtbf_st_GetIids, rtbf_st_GetRuntimeClassName, rtbf_st_GetTrustLevel,
    rtbf_st_get_FontSizeProperty, rtbf_st_get_FontFamilyProperty, rtbf_st_get_FontWeightProperty,
    rtbf_st_get_FontStyleProperty, rtbf_st_get_FontStretchProperty, rtbf_st_get_ForegroundProperty,
    rtbf_st_get_TextWrappingProperty, rtbf_st_get_TextTrimmingProperty, rtbf_st_get_TextAlignmentProperty,
    rtbf_st_get_PaddingProperty, rtbf_st_get_LineHeightProperty, rtbf_st_get_LineStackingStrategyProperty,
    rtbf_st_get_CharacterSpacingProperty, rtbf_st_get_OverflowContentTargetProperty,
    rtbf_st_get_IsTextSelectionEnabledProperty, rtbf_st_get_HasOverflowContentProperty,
    rtbf_st_get_SelectedTextProperty, rtbf_st_get_TextIndentProperty,
};
DEFINE_IINSPECTABLE( rtbf_st2, IRichTextBlockStatics2, struct rtb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rtbf_st2, IRichTextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, MaxLines, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st2, IRichTextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextLineBounds, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st2, IRichTextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, SelectionHighlightColor, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st2, IRichTextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, OpticalMarginAlignment, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st2, IRichTextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, IsColorFontEnabled, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st2, IRichTextBlockStatics2, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextReadingOrder, FALSE )
static const IRichTextBlockStatics2Vtbl rtbf_st2_vtbl = { rtbf_st2_QueryInterface, rtbf_st2_AddRef, rtbf_st2_Release, rtbf_st2_GetIids, rtbf_st2_GetRuntimeClassName, rtbf_st2_GetTrustLevel, rtbf_st2_get_MaxLinesProperty, rtbf_st2_get_TextLineBoundsProperty, rtbf_st2_get_SelectionHighlightColorProperty, rtbf_st2_get_OpticalMarginAlignmentProperty, rtbf_st2_get_IsColorFontEnabledProperty, rtbf_st2_get_TextReadingOrderProperty };
DEFINE_IINSPECTABLE( rtbf_st3, IRichTextBlockStatics3, struct rtb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rtbf_st3, IRichTextBlockStatics3, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, IsTextScaleFactorEnabled, FALSE )
static const IRichTextBlockStatics3Vtbl rtbf_st3_vtbl = { rtbf_st3_QueryInterface, rtbf_st3_AddRef, rtbf_st3_Release, rtbf_st3_GetIids, rtbf_st3_GetRuntimeClassName, rtbf_st3_GetTrustLevel, rtbf_st3_get_IsTextScaleFactorEnabledProperty };
DEFINE_IINSPECTABLE( rtbf_st4, IRichTextBlockStatics4, struct rtb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rtbf_st4, IRichTextBlockStatics4, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, TextDecorations, FALSE )
static const IRichTextBlockStatics4Vtbl rtbf_st4_vtbl = { rtbf_st4_QueryInterface, rtbf_st4_AddRef, rtbf_st4_Release, rtbf_st4_GetIids, rtbf_st4_GetRuntimeClassName, rtbf_st4_GetTrustLevel, rtbf_st4_get_TextDecorationsProperty };
DEFINE_IINSPECTABLE( rtbf_st5, IRichTextBlockStatics5, struct rtb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rtbf_st5, IRichTextBlockStatics5, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, IsTextTrimmed, FALSE )
XAML_DEFINE_DP_GETTER( rtbf_st5, IRichTextBlockStatics5, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, HorizontalTextAlignment, FALSE )
static const IRichTextBlockStatics5Vtbl rtbf_st5_vtbl = { rtbf_st5_QueryInterface, rtbf_st5_AddRef, rtbf_st5_Release, rtbf_st5_GetIids, rtbf_st5_GetRuntimeClassName, rtbf_st5_GetTrustLevel, rtbf_st5_get_IsTextTrimmedProperty, rtbf_st5_get_HorizontalTextAlignmentProperty };
DEFINE_IINSPECTABLE( rtbf_st6, IRichTextBlockStatics6, struct rtb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( rtbf_st6, IRichTextBlockStatics6, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock, SelectionFlyout, FALSE )
static const IRichTextBlockStatics6Vtbl rtbf_st6_vtbl = { rtbf_st6_QueryInterface, rtbf_st6_AddRef, rtbf_st6_Release, rtbf_st6_GetIids, rtbf_st6_GetRuntimeClassName, rtbf_st6_GetTrustLevel, rtbf_st6_get_SelectionFlyoutProperty };
static struct rtb_factory rtbf_inst = { { &rtbf_vtbl }, { &rtbf_st_vtbl }, { &rtbf_st2_vtbl }, { &rtbf_st3_vtbl }, { &rtbf_st4_vtbl }, { &rtbf_st5_vtbl }, { &rtbf_st6_vtbl } };

/* ============================================================================
 * TextBox (Composable, Inherits Control)
 * ============================================================================ */
struct xaml_text_box
{
    struct xaml_control ctrl;
    ITextBox ITextBox_iface;
    ITextBox2 ITextBox2_iface;
    ITextBox3 ITextBox3_iface;
    ITextBox4 ITextBox4_iface;
    ITextBox5 ITextBox5_iface;
    ITextBox6 ITextBox6_iface;
    ITextBox7 ITextBox7_iface;
    ITextBox8 ITextBox8_iface;

    HSTRING text;
    INT32 sel_start;
    INT32 sel_len;
    INT32 max_len;
    boolean is_read_only;
    boolean accepts_return;
    TextAlignment text_alignment;
    TextWrapping text_wrapping;
    boolean spell_check;
    boolean text_prediction;
    IInputScope *input_scope;
    IInspectable *header;
    IDataTemplate *header_template;
    HSTRING placeholder_text;
    ISolidColorBrush *sel_highlight_color;
    ISolidColorBrush *sel_highlight_unfocused;
    boolean prevent_kb;
    boolean is_color_font;
    TextReadingOrder reading_order;
    CandidateWindowAlignment candidate_align;
    CharacterCasing char_casing;
    IBrush *placeholder_fg;
    IHandwritingView *handwriting_view;
    boolean is_handwriting_enabled;
    IFlyoutBase *sel_flyout;
    IInspectable *description;
    struct xaml_event_list ev_text_changed;
    struct xaml_event_list ev_sel_changed;
    struct xaml_event_list ev_ctx_menu;
    struct xaml_event_list ev_paste;
    struct xaml_event_list ev_text_changing;
    struct xaml_event_list ev_before_text_changing;
    struct xaml_event_list ev_sel_changing;
};

static void tbox_fire_text_changed( struct xaml_text_box *tb )
{
    struct xaml_text_changed_args *a;
    if (list_empty( &tb->ev_text_changed.handlers )) return;
    a = calloc( 1, sizeof(*a) );
    if (!a) return;
    a->ITextChangedEventArgs_iface.lpVtbl = &tcea_vtbl;
    a->ref = 1;
    xaml_ctrl_fire_event_handler( &tb->ev_text_changed, tb->ctrl.fe.ui.obj.outer, (IInspectable *)&a->ITextChangedEventArgs_iface );
    ITextChangedEventArgs_Release( &a->ITextChangedEventArgs_iface );
}

DEFINE_XAML_IINSPECTABLE( tbox, ITextBox, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI tbox_get_Text( ITextBox *i, HSTRING *v ) { return xaml_return_hstring( impl_from_ITextBox( i )->text, v ); }
static void tbox_sync_placeholder_part( struct xaml_text_box *t )
{
    IInspectable *part = NULL;
    if (!t || !t->ctrl.template_root) return;
    if (SUCCEEDED(xaml_frameworkelement_find_name_walk( t->ctrl.template_root, L"PlaceholderTextContentPresenter", &part )) && part)
    {
        ITextBlock *tb = NULL;
        IContentControl *cc = NULL;
        IContentPresenter *cp = NULL;
        IUIElement *ui = NULL;
        BOOL has_text = (t->text && WindowsGetStringLen( t->text ) > 0);
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_ITextBlock, (void **)&tb )) && tb)
        {
            ITextBlock_put_Text( tb, t->placeholder_text );
            ITextBlock_Release( tb );
        }
        else if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IContentPresenter, (void **)&cp )) && cp)
        {
            IInspectable *boxed = NULL;
            if (SUCCEEDED(xaml_box_hstring( t->placeholder_text, &boxed )))
            {
                IContentPresenter_put_Content( cp, boxed );
                if (boxed) IInspectable_Release( boxed );
            }
            IContentPresenter_Release( cp );
        }
        else if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IContentControl, (void **)&cc )) && cc)
        {
            IInspectable *boxed = NULL;
            if (SUCCEEDED(xaml_box_hstring( t->placeholder_text, &boxed )))
            {
                IContentControl_put_Content( cc, boxed );
                if (boxed) IInspectable_Release( boxed );
            }
            IContentControl_Release( cc );
        }
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IUIElement, (void **)&ui )) && ui)
        {
            IUIElement_put_Visibility( ui, has_text ? Visibility_Collapsed : Visibility_Visible );
            IUIElement_Release( ui );
        }
        IInspectable_Release( part );
    }
}

static HRESULT WINAPI tbox_put_Text( ITextBox *i, HSTRING v )
{
    struct xaml_text_box *t = impl_from_ITextBox( i );
    xaml_replace_hstring( &t->text, v );
    tbox_sync_placeholder_part( t );
    tbox_fire_text_changed( t );
    return S_OK;
}
static HRESULT WINAPI tbox_get_SelectedText( ITextBox *i, HSTRING *v )
{
    struct xaml_text_box *t = impl_from_ITextBox( i );
    UINT32 len = 0;
    const WCHAR *buf = t->text ? WindowsGetStringRawBuffer( t->text, &len ) : L"";
    if (!v) return E_POINTER;
    *v = NULL;
    if (t->sel_start >= 0 && t->sel_len > 0 && (UINT32)t->sel_start < len)
    {
        UINT32 n = (UINT32)t->sel_len;
        if ((UINT32)t->sel_start + n > len) n = len - (UINT32)t->sel_start;
        return WindowsCreateString( buf + t->sel_start, n, v );
    }
    return S_OK;
}
static HRESULT WINAPI tbox_put_SelectedText( ITextBox *i, HSTRING v ) { return S_OK; }
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, SelectionLength, sel_len, INT32 )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, SelectionStart, sel_start, INT32 )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, MaxLength, max_len, INT32 )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, IsReadOnly, is_read_only, boolean )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, AcceptsReturn, accepts_return, boolean )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, TextAlignment, text_alignment, TextAlignment )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, TextWrapping, text_wrapping, TextWrapping )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, IsSpellCheckEnabled, spell_check, boolean )
XAML_DEFINE_VAL_PROP( tbox, ITextBox, struct xaml_text_box, IsTextPredictionEnabled, text_prediction, boolean )
XAML_DEFINE_IFACE_PROP( tbox, ITextBox, struct xaml_text_box, InputScope, input_scope, IInputScope )
XAML_DEFINE_EVENT_PROP( tbox, ITextBox, struct xaml_text_box, TextChanged, ev_text_changed, ITextChangedEventHandler )
XAML_DEFINE_EVENT_PROP( tbox, ITextBox, struct xaml_text_box, SelectionChanged, ev_sel_changed, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( tbox, ITextBox, struct xaml_text_box, ContextMenuOpening, ev_ctx_menu, IContextMenuOpeningEventHandler )
static HRESULT WINAPI tbox_Select( ITextBox *i, INT32 start, INT32 length )
{ struct xaml_text_box *t = impl_from_ITextBox( i ); t->sel_start = start; t->sel_len = length; return S_OK; }
static HRESULT WINAPI tbox_SelectAll( ITextBox *i )
{ struct xaml_text_box *t = impl_from_ITextBox( i ); t->sel_start = 0; t->sel_len = t->text ? (INT32)WindowsGetStringLen( t->text ) : 0; return S_OK; }
static HRESULT WINAPI tbox_GetRectFromCharacterIndex( ITextBox *i, INT32 idx, boolean trailing, Rect *v )
{ memset( v, 0, sizeof(*v) ); return S_OK; }
static const ITextBoxVtbl tbox_vtbl =
{
    tbox_QueryInterface, tbox_AddRef, tbox_Release, tbox_GetIids, tbox_GetRuntimeClassName, tbox_GetTrustLevel,
    tbox_get_Text, tbox_put_Text, tbox_get_SelectedText, tbox_put_SelectedText,
    tbox_get_SelectionLength, tbox_put_SelectionLength, tbox_get_SelectionStart, tbox_put_SelectionStart,
    tbox_get_MaxLength, tbox_put_MaxLength, tbox_get_IsReadOnly, tbox_put_IsReadOnly,
    tbox_get_AcceptsReturn, tbox_put_AcceptsReturn, tbox_get_TextAlignment, tbox_put_TextAlignment,
    tbox_get_TextWrapping, tbox_put_TextWrapping, tbox_get_IsSpellCheckEnabled, tbox_put_IsSpellCheckEnabled,
    tbox_get_IsTextPredictionEnabled, tbox_put_IsTextPredictionEnabled, tbox_get_InputScope, tbox_put_InputScope,
    tbox_add_TextChanged, tbox_remove_TextChanged, tbox_add_SelectionChanged, tbox_remove_SelectionChanged,
    tbox_add_ContextMenuOpening, tbox_remove_ContextMenuOpening, tbox_Select, tbox_SelectAll, tbox_GetRectFromCharacterIndex,
};

DEFINE_XAML_IINSPECTABLE( tbox2, ITextBox2, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tbox2, ITextBox2, struct xaml_text_box, Header, header, IInspectable )
XAML_DEFINE_IFACE_PROP( tbox2, ITextBox2, struct xaml_text_box, HeaderTemplate, header_template, IDataTemplate )
static HRESULT WINAPI tbox2_get_PlaceholderText( ITextBox2 *i, HSTRING *v )
{ return xaml_return_hstring( impl_from_ITextBox2( i )->placeholder_text, v ); }
static HRESULT WINAPI tbox2_put_PlaceholderText( ITextBox2 *i, HSTRING v )
{
    struct xaml_text_box *t = impl_from_ITextBox2( i );
    xaml_replace_hstring( &t->placeholder_text, v );
    tbox_sync_placeholder_part( t );
    xaml_uielement_invalidate_visual( &t->ctrl.fe.ui );
    xaml_object_notify_property_changed( &t->ctrl.fe.ui.obj, L"PlaceholderText" );
    return S_OK;
}
XAML_DEFINE_IFACE_PROP( tbox2, ITextBox2, struct xaml_text_box, SelectionHighlightColor, sel_highlight_color, ISolidColorBrush )
XAML_DEFINE_VAL_PROP( tbox2, ITextBox2, struct xaml_text_box, PreventKeyboardDisplayOnProgrammaticFocus, prevent_kb, boolean )
XAML_DEFINE_VAL_PROP( tbox2, ITextBox2, struct xaml_text_box, IsColorFontEnabled, is_color_font, boolean )
XAML_DEFINE_EVENT_PROP( tbox2, ITextBox2, struct xaml_text_box, Paste, ev_paste, ITextControlPasteEventHandler )
static const ITextBox2Vtbl tbox2_vtbl =
{
    tbox2_QueryInterface, tbox2_AddRef, tbox2_Release, tbox2_GetIids, tbox2_GetRuntimeClassName, tbox2_GetTrustLevel,
    tbox2_get_Header, tbox2_put_Header, tbox2_get_HeaderTemplate, tbox2_put_HeaderTemplate,
    tbox2_get_PlaceholderText, tbox2_put_PlaceholderText, tbox2_get_SelectionHighlightColor, tbox2_put_SelectionHighlightColor,
    tbox2_get_PreventKeyboardDisplayOnProgrammaticFocus, tbox2_put_PreventKeyboardDisplayOnProgrammaticFocus,
    tbox2_get_IsColorFontEnabled, tbox2_put_IsColorFontEnabled, tbox2_add_Paste, tbox2_remove_Paste,
};

DEFINE_XAML_IINSPECTABLE( tbox3, ITextBox3, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_NOOP_EVENT( tbox3, ITextBox3, TextCompositionStarted, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextCompositionStartedEventArgs )
XAML_DEFINE_NOOP_EVENT( tbox3, ITextBox3, TextCompositionChanged, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextCompositionChangedEventArgs )
XAML_DEFINE_NOOP_EVENT( tbox3, ITextBox3, TextCompositionEnded, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextCompositionEndedEventArgs )
XAML_DEFINE_VAL_PROP( tbox3, ITextBox3, struct xaml_text_box, TextReadingOrder, reading_order, TextReadingOrder )
XAML_DEFINE_VAL_PROP( tbox3, ITextBox3, struct xaml_text_box, DesiredCandidateWindowAlignment, candidate_align, CandidateWindowAlignment )
XAML_DEFINE_NOOP_EVENT( tbox3, ITextBox3, CandidateWindowBoundsChanged, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CCandidateWindowBoundsChangedEventArgs )
XAML_DEFINE_EVENT_PROP( tbox3, ITextBox3, struct xaml_text_box, TextChanging, ev_text_changing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextBoxTextChangingEventArgs )
static const ITextBox3Vtbl tbox3_vtbl =
{
    tbox3_QueryInterface, tbox3_AddRef, tbox3_Release, tbox3_GetIids, tbox3_GetRuntimeClassName, tbox3_GetTrustLevel,
    tbox3_add_TextCompositionStarted, tbox3_remove_TextCompositionStarted,
    tbox3_add_TextCompositionChanged, tbox3_remove_TextCompositionChanged,
    tbox3_add_TextCompositionEnded, tbox3_remove_TextCompositionEnded,
    tbox3_get_TextReadingOrder, tbox3_put_TextReadingOrder,
    tbox3_get_DesiredCandidateWindowAlignment, tbox3_put_DesiredCandidateWindowAlignment,
    tbox3_add_CandidateWindowBoundsChanged, tbox3_remove_CandidateWindowBoundsChanged,
    tbox3_add_TextChanging, tbox3_remove_TextChanging,
};

DEFINE_XAML_IINSPECTABLE( tbox4, ITextBox4, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI tbox4_GetLinguisticAlternativesAsync( ITextBox4 *i, IAsyncOperation_IVectorView_HSTRING **v ) { *v = NULL; return E_NOTIMPL; }
static const ITextBox4Vtbl tbox4_vtbl = { tbox4_QueryInterface, tbox4_AddRef, tbox4_Release, tbox4_GetIids, tbox4_GetRuntimeClassName, tbox4_GetTrustLevel, tbox4_GetLinguisticAlternativesAsync };

DEFINE_XAML_IINSPECTABLE( tbox5, ITextBox5, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tbox5, ITextBox5, struct xaml_text_box, SelectionHighlightColorWhenNotFocused, sel_highlight_unfocused, ISolidColorBrush )
static const ITextBox5Vtbl tbox5_vtbl = { tbox5_QueryInterface, tbox5_AddRef, tbox5_Release, tbox5_GetIids, tbox5_GetRuntimeClassName, tbox5_GetTrustLevel, tbox5_get_SelectionHighlightColorWhenNotFocused, tbox5_put_SelectionHighlightColorWhenNotFocused };

DEFINE_XAML_IINSPECTABLE( tbox6, ITextBox6, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( tbox6, ITextBox6, struct xaml_text_box, HorizontalTextAlignment, text_alignment, TextAlignment )
XAML_DEFINE_VAL_PROP( tbox6, ITextBox6, struct xaml_text_box, CharacterCasing, char_casing, CharacterCasing )
XAML_DEFINE_IFACE_PROP( tbox6, ITextBox6, struct xaml_text_box, PlaceholderForeground, placeholder_fg, IBrush )
XAML_DEFINE_NOOP_EVENT( tbox6, ITextBox6, CopyingToClipboard, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextControlCopyingToClipboardEventArgs )
XAML_DEFINE_NOOP_EVENT( tbox6, ITextBox6, CuttingToClipboard, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextControlCuttingToClipboardEventArgs )
XAML_DEFINE_EVENT_PROP( tbox6, ITextBox6, struct xaml_text_box, BeforeTextChanging, ev_before_text_changing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextBoxBeforeTextChangingEventArgs )
static const ITextBox6Vtbl tbox6_vtbl =
{
    tbox6_QueryInterface, tbox6_AddRef, tbox6_Release, tbox6_GetIids, tbox6_GetRuntimeClassName, tbox6_GetTrustLevel,
    tbox6_get_HorizontalTextAlignment, tbox6_put_HorizontalTextAlignment, tbox6_get_CharacterCasing, tbox6_put_CharacterCasing,
    tbox6_get_PlaceholderForeground, tbox6_put_PlaceholderForeground,
    tbox6_add_CopyingToClipboard, tbox6_remove_CopyingToClipboard,
    tbox6_add_CuttingToClipboard, tbox6_remove_CuttingToClipboard,
    tbox6_add_BeforeTextChanging, tbox6_remove_BeforeTextChanging,
};

DEFINE_XAML_IINSPECTABLE( tbox7, ITextBox7, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( tbox7, ITextBox7, struct xaml_text_box, HandwritingView, handwriting_view, IHandwritingView )
XAML_DEFINE_VAL_PROP( tbox7, ITextBox7, struct xaml_text_box, IsHandwritingViewEnabled, is_handwriting_enabled, boolean )
static const ITextBox7Vtbl tbox7_vtbl = { tbox7_QueryInterface, tbox7_AddRef, tbox7_Release, tbox7_GetIids, tbox7_GetRuntimeClassName, tbox7_GetTrustLevel, tbox7_get_HandwritingView, tbox7_put_HandwritingView, tbox7_get_IsHandwritingViewEnabled, tbox7_put_IsHandwritingViewEnabled };

DEFINE_XAML_IINSPECTABLE( tbox8, ITextBox8, struct xaml_text_box, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI tbox8_get_CanPasteClipboardContent( ITextBox8 *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI tbox8_get_CanUndo( ITextBox8 *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI tbox8_get_CanRedo( ITextBox8 *i, boolean *v ) { *v = FALSE; return S_OK; }
XAML_DEFINE_IFACE_PROP( tbox8, ITextBox8, struct xaml_text_box, SelectionFlyout, sel_flyout, IFlyoutBase )
static HRESULT WINAPI tbox8_get_ProofingMenuFlyout( ITextBox8 *i, IFlyoutBase **v ) { *v = NULL; return S_OK; }
XAML_DEFINE_IFACE_PROP( tbox8, ITextBox8, struct xaml_text_box, Description, description, IInspectable )
XAML_DEFINE_EVENT_PROP( tbox8, ITextBox8, struct xaml_text_box, SelectionChanging, ev_sel_changing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CTextBox_Windows__CUI__CXaml__CControls__CTextBoxSelectionChangingEventArgs )
static HRESULT WINAPI tbox8_Undo( ITextBox8 *i ) { return S_OK; }
static HRESULT WINAPI tbox8_Redo( ITextBox8 *i ) { return S_OK; }
static HRESULT WINAPI tbox8_PasteFromClipboard( ITextBox8 *i ) { return S_OK; }
static HRESULT WINAPI tbox8_CopySelectionToClipboard( ITextBox8 *i ) { return S_OK; }
static HRESULT WINAPI tbox8_CutSelectionToClipboard( ITextBox8 *i ) { return S_OK; }
static HRESULT WINAPI tbox8_ClearUndoRedoHistory( ITextBox8 *i ) { return S_OK; }
static const ITextBox8Vtbl tbox8_vtbl =
{
    tbox8_QueryInterface, tbox8_AddRef, tbox8_Release, tbox8_GetIids, tbox8_GetRuntimeClassName, tbox8_GetTrustLevel,
    tbox8_get_CanPasteClipboardContent, tbox8_get_CanUndo, tbox8_get_CanRedo,
    tbox8_get_SelectionFlyout, tbox8_put_SelectionFlyout, tbox8_get_ProofingMenuFlyout,
    tbox8_get_Description, tbox8_put_Description, tbox8_add_SelectionChanging, tbox8_remove_SelectionChanging,
    tbox8_Undo, tbox8_Redo, tbox8_PasteFromClipboard, tbox8_CopySelectionToClipboard, tbox8_CutSelectionToClipboard, tbox8_ClearUndoRedoHistory,
};

static HRESULT tbox_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_text_box *t = CONTAINING_RECORD( o, struct xaml_text_box, ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_ITextBox ))  { *out = &t->ITextBox_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox2 )) { *out = &t->ITextBox2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox3 )) { *out = &t->ITextBox3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox4 )) { *out = &t->ITextBox4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox5 )) { *out = &t->ITextBox5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox6 )) { *out = &t->ITextBox6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox7 )) { *out = &t->ITextBox7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBox8 )) { *out = &t->ITextBox8_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void tbox_destroy( struct xaml_object *o )
{
    struct xaml_text_box *t = CONTAINING_RECORD( o, struct xaml_text_box, ctrl.fe.ui.obj );
    if (t->text) WindowsDeleteString( t->text );
    if (t->input_scope) IInputScope_Release( t->input_scope );
    if (t->header) IInspectable_Release( t->header );
    if (t->header_template) IDataTemplate_Release( t->header_template );
    if (t->placeholder_text) WindowsDeleteString( t->placeholder_text );
    if (t->sel_highlight_color) ISolidColorBrush_Release( t->sel_highlight_color );
    if (t->sel_highlight_unfocused) ISolidColorBrush_Release( t->sel_highlight_unfocused );
    if (t->placeholder_fg) IBrush_Release( t->placeholder_fg );
    if (t->handwriting_view) IHandwritingView_Release( t->handwriting_view );
    if (t->sel_flyout) IFlyoutBase_Release( t->sel_flyout );
    if (t->description) IInspectable_Release( t->description );
    xaml_event_list_destroy( &t->ev_text_changed ); xaml_event_list_destroy( &t->ev_sel_changed );
    xaml_event_list_destroy( &t->ev_ctx_menu ); xaml_event_list_destroy( &t->ev_paste );
    xaml_event_list_destroy( &t->ev_text_changing ); xaml_event_list_destroy( &t->ev_before_text_changing );
    xaml_event_list_destroy( &t->ev_sel_changing );
}
static HRESULT tbox_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_text_box *t = CONTAINING_RECORD( o, struct xaml_text_box, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Text" )) { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { tbox_put_Text( &t->ITextBox_iface, s ); WindowsDeleteString( s ); xaml_object_notify_property_changed( o, L"Text" ); return S_OK; } }
    else if (!wcscmp( name, L"PlaceholderText" )) { HSTRING s = NULL; if (SUCCEEDED(xaml_unbox_string( val, &s ))) { xaml_replace_hstring( &t->placeholder_text, s ); WindowsDeleteString( s ); tbox_sync_placeholder_part( t ); xaml_uielement_invalidate_visual( &t->ctrl.fe.ui ); xaml_object_notify_property_changed( o, L"PlaceholderText" ); return S_OK; } }
    else if (!wcscmp( name, L"Header" )) { xaml_replace_iface( (void **)&t->header, val ); xaml_object_notify_property_changed( o, L"Header" ); return S_OK; }
    else if (!wcscmp( name, L"PlaceholderForeground" )) { IBrush *b = NULL; if (SUCCEEDED(xaml_unbox_brush( val, &b ))) { xaml_replace_iface( (void **)&t->placeholder_fg, b ); if (b) IBrush_Release( b ); xaml_object_notify_property_changed( o, L"PlaceholderForeground" ); return S_OK; } }
    return E_NOTIMPL;
}
static void tbox_on_dp_changed( struct xaml_object *o, struct xaml_dp *dp, IInspectable *old_val, IInspectable *new_val )
{
    if (!dp || !dp->name) return;
    if (!wcscmp( dp->name, L"Text" ) || !wcscmp( dp->name, L"PlaceholderText" ) ||
        !wcscmp( dp->name, L"Header" ) || !wcscmp( dp->name, L"PlaceholderForeground" ))
        tbox_set_prop( o, dp->name, new_val );
}
static HRESULT tbox_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_text_box *t = CONTAINING_RECORD( o, struct xaml_text_box, ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Text" )) return xaml_box_hstring( t->text, val );
    if (!wcscmp( name, L"PlaceholderText" )) return xaml_box_hstring( t->placeholder_text, val );
    if (!wcscmp( name, L"Header" )) return xaml_return_iface( t->header, (void **)val );
    if (!wcscmp( name, L"PlaceholderForeground" )) return xaml_return_iface( t->placeholder_fg, (void **)val );
    if (!wcscmp( name, L"TextAlignment" )) return xaml_box_int32( (INT32)t->text_alignment, val );
    if (!wcscmp( name, L"TextWrapping" )) return xaml_box_int32( (INT32)t->text_wrapping, val );
    if (!wcscmp( name, L"IsReadOnly" )) return xaml_box_boolean( t->is_read_only, val );
    if (!wcscmp( name, L"AcceptsReturn" )) return xaml_box_boolean( t->accepts_return, val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks tbox_hooks =
{ &xaml_control_hooks, tbox_qi, tbox_destroy, NULL, NULL, NULL, NULL, NULL, NULL, tbox_set_prop, tbox_get_prop, NULL, tbox_on_dp_changed };

struct tbox_factory
{
    IActivationFactory IActivationFactory_iface;
    ITextBoxFactory ITextBoxFactory_iface;
    ITextBoxStatics ITextBoxStatics_iface;
    ITextBoxStatics2 ITextBoxStatics2_iface;
    ITextBoxStatics3 ITextBoxStatics3_iface;
    ITextBoxStatics5 ITextBoxStatics5_iface;
    ITextBoxStatics6 ITextBoxStatics6_iface;
    ITextBoxStatics7 ITextBoxStatics7_iface;
    ITextBoxStatics8 ITextBoxStatics8_iface;
};
static inline struct tbox_factory *tboxf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tbox_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tboxf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct tbox_factory *f = tboxf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxFactory ))  { *o = &f->ITextBoxFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics ))  { *o = &f->ITextBoxStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics2 )) { *o = &f->ITextBoxStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics3 )) { *o = &f->ITextBoxStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics5 )) { *o = &f->ITextBoxStatics5_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics6 )) { *o = &f->ITextBoxStatics6_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics7 )) { *o = &f->ITextBoxStatics7_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITextBoxStatics8 )) { *o = &f->ITextBoxStatics8_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT tbox_create( IInspectable *outer, IInspectable **inner, ITextBox **out )
{
    struct xaml_text_box *t = calloc( 1, sizeof(*t) ); if (!t) return E_OUTOFMEMORY;
    xaml_control_init( &t->ctrl, XAML_CLASS_TEXT_BOX, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, &tbox_hooks, outer );
    t->ITextBox_iface.lpVtbl = &tbox_vtbl; t->ITextBox2_iface.lpVtbl = &tbox2_vtbl;
    t->ITextBox3_iface.lpVtbl = &tbox3_vtbl; t->ITextBox4_iface.lpVtbl = &tbox4_vtbl;
    t->ITextBox5_iface.lpVtbl = &tbox5_vtbl; t->ITextBox6_iface.lpVtbl = &tbox6_vtbl;
    t->ITextBox7_iface.lpVtbl = &tbox7_vtbl; t->ITextBox8_iface.lpVtbl = &tbox8_vtbl;
    t->is_color_font = TRUE; t->text_prediction = TRUE;
    t->text_alignment = TextAlignment_Left;
    t->text_wrapping = TextWrapping_NoWrap;
    xaml_event_list_init( &t->ev_text_changed ); xaml_event_list_init( &t->ev_sel_changed );
    xaml_event_list_init( &t->ev_ctx_menu ); xaml_event_list_init( &t->ev_paste );
    xaml_event_list_init( &t->ev_text_changing ); xaml_event_list_init( &t->ev_before_text_changing );
    xaml_event_list_init( &t->ev_sel_changing );
    if (inner) { *inner = &t->ctrl.fe.ui.obj.inner_inspectable; *out = &t->ITextBox_iface; IInspectable_AddRef( t->ctrl.fe.ui.obj.outer ); } else *out = &t->ITextBox_iface;
    return S_OK;
}
static HRESULT WINAPI tboxf_ActivateInstance( IActivationFactory *i, IInspectable **o ) { return tbox_create( NULL, NULL, (ITextBox **)o ); }
static const IActivationFactoryVtbl tboxf_vtbl = { tboxf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tboxf_ActivateInstance };
DEFINE_IINSPECTABLE( tboxf_cf, ITextBoxFactory, struct tbox_factory, IActivationFactory_iface )
static HRESULT WINAPI tboxf_CreateInstance( ITextBoxFactory *i, IInspectable *outer, IInspectable **inner, ITextBox **out ) { return tbox_create( outer, inner, out ); }
static const ITextBoxFactoryVtbl tboxf_cf_vtbl = { tboxf_cf_QueryInterface, tboxf_cf_AddRef, tboxf_cf_Release, tboxf_cf_GetIids, tboxf_cf_GetRuntimeClassName, tboxf_cf_GetTrustLevel, tboxf_CreateInstance };

DEFINE_IINSPECTABLE( tboxf_st, ITextBoxStatics, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, Text, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, MaxLength, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, IsReadOnly, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, AcceptsReturn, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, TextAlignment, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, TextWrapping, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, IsSpellCheckEnabled, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, IsTextPredictionEnabled, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st, ITextBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, InputScope, FALSE )
static const ITextBoxStaticsVtbl tboxf_st_vtbl = { tboxf_st_QueryInterface, tboxf_st_AddRef, tboxf_st_Release, tboxf_st_GetIids, tboxf_st_GetRuntimeClassName, tboxf_st_GetTrustLevel, tboxf_st_get_TextProperty, tboxf_st_get_MaxLengthProperty, tboxf_st_get_IsReadOnlyProperty, tboxf_st_get_AcceptsReturnProperty, tboxf_st_get_TextAlignmentProperty, tboxf_st_get_TextWrappingProperty, tboxf_st_get_IsSpellCheckEnabledProperty, tboxf_st_get_IsTextPredictionEnabledProperty, tboxf_st_get_InputScopeProperty };
DEFINE_IINSPECTABLE( tboxf_st2, ITextBoxStatics2, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st2, ITextBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, Header, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st2, ITextBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, HeaderTemplate, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st2, ITextBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, PlaceholderText, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st2, ITextBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, SelectionHighlightColor, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st2, ITextBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, PreventKeyboardDisplayOnProgrammaticFocus, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st2, ITextBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, IsColorFontEnabled, FALSE )
static const ITextBoxStatics2Vtbl tboxf_st2_vtbl = { tboxf_st2_QueryInterface, tboxf_st2_AddRef, tboxf_st2_Release, tboxf_st2_GetIids, tboxf_st2_GetRuntimeClassName, tboxf_st2_GetTrustLevel, tboxf_st2_get_HeaderProperty, tboxf_st2_get_HeaderTemplateProperty, tboxf_st2_get_PlaceholderTextProperty, tboxf_st2_get_SelectionHighlightColorProperty, tboxf_st2_get_PreventKeyboardDisplayOnProgrammaticFocusProperty, tboxf_st2_get_IsColorFontEnabledProperty };
DEFINE_IINSPECTABLE( tboxf_st3, ITextBoxStatics3, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st3, ITextBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, DesiredCandidateWindowAlignment, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st3, ITextBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, TextReadingOrder, FALSE )
static const ITextBoxStatics3Vtbl tboxf_st3_vtbl = { tboxf_st3_QueryInterface, tboxf_st3_AddRef, tboxf_st3_Release, tboxf_st3_GetIids, tboxf_st3_GetRuntimeClassName, tboxf_st3_GetTrustLevel, tboxf_st3_get_DesiredCandidateWindowAlignmentProperty, tboxf_st3_get_TextReadingOrderProperty };
DEFINE_IINSPECTABLE( tboxf_st5, ITextBoxStatics5, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st5, ITextBoxStatics5, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, SelectionHighlightColorWhenNotFocused, FALSE )
static const ITextBoxStatics5Vtbl tboxf_st5_vtbl = { tboxf_st5_QueryInterface, tboxf_st5_AddRef, tboxf_st5_Release, tboxf_st5_GetIids, tboxf_st5_GetRuntimeClassName, tboxf_st5_GetTrustLevel, tboxf_st5_get_SelectionHighlightColorWhenNotFocusedProperty };
DEFINE_IINSPECTABLE( tboxf_st6, ITextBoxStatics6, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st6, ITextBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, HorizontalTextAlignment, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st6, ITextBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, CharacterCasing, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st6, ITextBoxStatics6, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, PlaceholderForeground, FALSE )
static const ITextBoxStatics6Vtbl tboxf_st6_vtbl = { tboxf_st6_QueryInterface, tboxf_st6_AddRef, tboxf_st6_Release, tboxf_st6_GetIids, tboxf_st6_GetRuntimeClassName, tboxf_st6_GetTrustLevel, tboxf_st6_get_HorizontalTextAlignmentProperty, tboxf_st6_get_CharacterCasingProperty, tboxf_st6_get_PlaceholderForegroundProperty };
DEFINE_IINSPECTABLE( tboxf_st7, ITextBoxStatics7, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st7, ITextBoxStatics7, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, HandwritingView, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st7, ITextBoxStatics7, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, IsHandwritingViewEnabled, FALSE )
static const ITextBoxStatics7Vtbl tboxf_st7_vtbl = { tboxf_st7_QueryInterface, tboxf_st7_AddRef, tboxf_st7_Release, tboxf_st7_GetIids, tboxf_st7_GetRuntimeClassName, tboxf_st7_GetTrustLevel, tboxf_st7_get_HandwritingViewProperty, tboxf_st7_get_IsHandwritingViewEnabledProperty };
DEFINE_IINSPECTABLE( tboxf_st8, ITextBoxStatics8, struct tbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( tboxf_st8, ITextBoxStatics8, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, CanPasteClipboardContent, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st8, ITextBoxStatics8, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, CanUndo, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st8, ITextBoxStatics8, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, CanRedo, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st8, ITextBoxStatics8, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, SelectionFlyout, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st8, ITextBoxStatics8, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, ProofingMenuFlyout, FALSE )
XAML_DEFINE_DP_GETTER( tboxf_st8, ITextBoxStatics8, RuntimeClass_Windows_UI_Xaml_Controls_TextBox, Description, FALSE )
static const ITextBoxStatics8Vtbl tboxf_st8_vtbl = { tboxf_st8_QueryInterface, tboxf_st8_AddRef, tboxf_st8_Release, tboxf_st8_GetIids, tboxf_st8_GetRuntimeClassName, tboxf_st8_GetTrustLevel, tboxf_st8_get_CanPasteClipboardContentProperty, tboxf_st8_get_CanUndoProperty, tboxf_st8_get_CanRedoProperty, tboxf_st8_get_SelectionFlyoutProperty, tboxf_st8_get_ProofingMenuFlyoutProperty, tboxf_st8_get_DescriptionProperty };
static struct tbox_factory tboxf_inst = { { &tboxf_vtbl }, { &tboxf_cf_vtbl }, { &tboxf_st_vtbl }, { &tboxf_st2_vtbl }, { &tboxf_st3_vtbl }, { &tboxf_st5_vtbl }, { &tboxf_st6_vtbl }, { &tboxf_st7_vtbl }, { &tboxf_st8_vtbl } };

/* ============================================================================
 * PasswordBox, AutoSuggestBox, RichEditBox
 * ============================================================================ */
struct xaml_password_box
{
    struct xaml_control ctrl;
    IPasswordBox IPasswordBox_iface;
    IPasswordBox2 IPasswordBox2_iface;
    IPasswordBox3 IPasswordBox3_iface;
    IPasswordBox4 IPasswordBox4_iface;
    IPasswordBox5 IPasswordBox5_iface;
    HSTRING password;
    HSTRING password_char;
    boolean reveal_enabled;
    INT32 max_len;
    IInspectable *header;
    IDataTemplate *header_template;
    HSTRING placeholder_text;
    ISolidColorBrush *sel_highlight_color;
    boolean prevent_kb;
    PasswordRevealMode reveal_mode;
    TextReadingOrder reading_order;
    IInputScope *input_scope;
    IFlyoutBase *sel_flyout;
    IInspectable *description;
    struct xaml_event_list ev_pwd_changed;
    struct xaml_event_list ev_ctx_menu;
    struct xaml_event_list ev_paste;
    struct xaml_event_list ev_pwd_changing;
};
DEFINE_XAML_IINSPECTABLE( pbox, IPasswordBox, struct xaml_password_box, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI pbox_get_Password( IPasswordBox *i, HSTRING *v ) { return xaml_return_hstring( impl_from_IPasswordBox( i )->password, v ); }
static HRESULT WINAPI pbox_put_Password( IPasswordBox *i, HSTRING v )
{ struct xaml_password_box *p = impl_from_IPasswordBox( i ); xaml_replace_hstring( &p->password, v ); xaml_ctrl_fire_routed_event( &p->ev_pwd_changed, p->ctrl.fe.ui.obj.outer ); return S_OK; }
XAML_DEFINE_HSTR_PROP( pbox, IPasswordBox, struct xaml_password_box, PasswordChar, password_char )
XAML_DEFINE_VAL_PROP( pbox, IPasswordBox, struct xaml_password_box, IsPasswordRevealButtonEnabled, reveal_enabled, boolean )
XAML_DEFINE_VAL_PROP( pbox, IPasswordBox, struct xaml_password_box, MaxLength, max_len, INT32 )
XAML_DEFINE_EVENT_PROP( pbox, IPasswordBox, struct xaml_password_box, PasswordChanged, ev_pwd_changed, IRoutedEventHandler )
XAML_DEFINE_EVENT_PROP( pbox, IPasswordBox, struct xaml_password_box, ContextMenuOpening, ev_ctx_menu, IContextMenuOpeningEventHandler )
static HRESULT WINAPI pbox_SelectAll( IPasswordBox *i ) { return S_OK; }
static const IPasswordBoxVtbl pbox_vtbl =
{ pbox_QueryInterface, pbox_AddRef, pbox_Release, pbox_GetIids, pbox_GetRuntimeClassName, pbox_GetTrustLevel, pbox_get_Password, pbox_put_Password, pbox_get_PasswordChar, pbox_put_PasswordChar, pbox_get_IsPasswordRevealButtonEnabled, pbox_put_IsPasswordRevealButtonEnabled, pbox_get_MaxLength, pbox_put_MaxLength, pbox_add_PasswordChanged, pbox_remove_PasswordChanged, pbox_add_ContextMenuOpening, pbox_remove_ContextMenuOpening, pbox_SelectAll };
DEFINE_XAML_IINSPECTABLE( pbox2, IPasswordBox2, struct xaml_password_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_IFACE_PROP( pbox2, IPasswordBox2, struct xaml_password_box, Header, header, IInspectable )
XAML_DEFINE_IFACE_PROP( pbox2, IPasswordBox2, struct xaml_password_box, HeaderTemplate, header_template, IDataTemplate )
XAML_DEFINE_HSTR_PROP( pbox2, IPasswordBox2, struct xaml_password_box, PlaceholderText, placeholder_text )
XAML_DEFINE_IFACE_PROP( pbox2, IPasswordBox2, struct xaml_password_box, SelectionHighlightColor, sel_highlight_color, ISolidColorBrush )
XAML_DEFINE_VAL_PROP( pbox2, IPasswordBox2, struct xaml_password_box, PreventKeyboardDisplayOnProgrammaticFocus, prevent_kb, boolean )
XAML_DEFINE_EVENT_PROP( pbox2, IPasswordBox2, struct xaml_password_box, Paste, ev_paste, ITextControlPasteEventHandler )
static const IPasswordBox2Vtbl pbox2_vtbl =
{ pbox2_QueryInterface, pbox2_AddRef, pbox2_Release, pbox2_GetIids, pbox2_GetRuntimeClassName, pbox2_GetTrustLevel, pbox2_get_Header, pbox2_put_Header, pbox2_get_HeaderTemplate, pbox2_put_HeaderTemplate, pbox2_get_PlaceholderText, pbox2_put_PlaceholderText, pbox2_get_SelectionHighlightColor, pbox2_put_SelectionHighlightColor, pbox2_get_PreventKeyboardDisplayOnProgrammaticFocus, pbox2_put_PreventKeyboardDisplayOnProgrammaticFocus, pbox2_add_Paste, pbox2_remove_Paste };
DEFINE_XAML_IINSPECTABLE( pbox3, IPasswordBox3, struct xaml_password_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( pbox3, IPasswordBox3, struct xaml_password_box, PasswordRevealMode, reveal_mode, PasswordRevealMode )
XAML_DEFINE_VAL_PROP( pbox3, IPasswordBox3, struct xaml_password_box, TextReadingOrder, reading_order, TextReadingOrder )
XAML_DEFINE_IFACE_PROP( pbox3, IPasswordBox3, struct xaml_password_box, InputScope, input_scope, IInputScope )
static const IPasswordBox3Vtbl pbox3_vtbl = { pbox3_QueryInterface, pbox3_AddRef, pbox3_Release, pbox3_GetIids, pbox3_GetRuntimeClassName, pbox3_GetTrustLevel, pbox3_get_PasswordRevealMode, pbox3_put_PasswordRevealMode, pbox3_get_TextReadingOrder, pbox3_put_TextReadingOrder, pbox3_get_InputScope, pbox3_put_InputScope };
DEFINE_XAML_IINSPECTABLE( pbox4, IPasswordBox4, struct xaml_password_box, &impl->ctrl.fe.ui.obj )
XAML_DEFINE_EVENT_PROP( pbox4, IPasswordBox4, struct xaml_password_box, PasswordChanging, ev_pwd_changing, __FITypedEventHandler_2_Windows__CUI__CXaml__CControls__CPasswordBox_Windows__CUI__CXaml__CControls__CPasswordBoxPasswordChangingEventArgs )
static const IPasswordBox4Vtbl pbox4_vtbl = { pbox4_QueryInterface, pbox4_AddRef, pbox4_Release, pbox4_GetIids, pbox4_GetRuntimeClassName, pbox4_GetTrustLevel, pbox4_add_PasswordChanging, pbox4_remove_PasswordChanging };
DEFINE_XAML_IINSPECTABLE( pbox5, IPasswordBox5, struct xaml_password_box, &impl->ctrl.fe.ui.obj )
static HRESULT WINAPI pbox5_get_CanPasteClipboardContent( IPasswordBox5 *i, boolean *v ) { *v = FALSE; return S_OK; }
XAML_DEFINE_IFACE_PROP( pbox5, IPasswordBox5, struct xaml_password_box, SelectionFlyout, sel_flyout, IFlyoutBase )
XAML_DEFINE_IFACE_PROP( pbox5, IPasswordBox5, struct xaml_password_box, Description, description, IInspectable )
static HRESULT WINAPI pbox5_PasteFromClipboard( IPasswordBox5 *i ) { return S_OK; }
static const IPasswordBox5Vtbl pbox5_vtbl = { pbox5_QueryInterface, pbox5_AddRef, pbox5_Release, pbox5_GetIids, pbox5_GetRuntimeClassName, pbox5_GetTrustLevel, pbox5_get_CanPasteClipboardContent, pbox5_get_SelectionFlyout, pbox5_put_SelectionFlyout, pbox5_get_Description, pbox5_put_Description, pbox5_PasteFromClipboard };

static HRESULT pbox_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_password_box *p = CONTAINING_RECORD( o, struct xaml_password_box, ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IPasswordBox ))  { *out = &p->IPasswordBox_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBox2 )) { *out = &p->IPasswordBox2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBox3 )) { *out = &p->IPasswordBox3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBox4 )) { *out = &p->IPasswordBox4_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBox5 )) { *out = &p->IPasswordBox5_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void pbox_destroy( struct xaml_object *o )
{
    struct xaml_password_box *p = CONTAINING_RECORD( o, struct xaml_password_box, ctrl.fe.ui.obj );
    if (p->password) WindowsDeleteString( p->password );
    if (p->password_char) WindowsDeleteString( p->password_char );
    if (p->header) IInspectable_Release( p->header );
    if (p->header_template) IDataTemplate_Release( p->header_template );
    if (p->placeholder_text) WindowsDeleteString( p->placeholder_text );
    if (p->sel_highlight_color) ISolidColorBrush_Release( p->sel_highlight_color );
    if (p->input_scope) IInputScope_Release( p->input_scope );
    if (p->sel_flyout) IFlyoutBase_Release( p->sel_flyout );
    if (p->description) IInspectable_Release( p->description );
    xaml_event_list_destroy( &p->ev_pwd_changed ); xaml_event_list_destroy( &p->ev_ctx_menu );
    xaml_event_list_destroy( &p->ev_paste ); xaml_event_list_destroy( &p->ev_pwd_changing );
}
static const struct xaml_vtable_hooks pbox_hooks = { &xaml_control_hooks, pbox_qi, pbox_destroy };

struct pbox_factory { IActivationFactory IActivationFactory_iface; IPasswordBoxStatics IPasswordBoxStatics_iface; IPasswordBoxStatics2 IPasswordBoxStatics2_iface; IPasswordBoxStatics3 IPasswordBoxStatics3_iface; IPasswordBoxStatics5 IPasswordBoxStatics5_iface; };
static inline struct pbox_factory *pboxf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pbox_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pboxf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct pbox_factory *f = pboxf_from( i ); if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBoxStatics ))  { *o = &f->IPasswordBoxStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBoxStatics2 )) { *o = &f->IPasswordBoxStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBoxStatics3 )) { *o = &f->IPasswordBoxStatics3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPasswordBoxStatics5 )) { *o = &f->IPasswordBoxStatics5_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI pboxf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_password_box *p = calloc( 1, sizeof(*p) ); if (!p) return E_OUTOFMEMORY;
    xaml_control_init( &p->ctrl, XAML_CLASS_PASSWORD_BOX, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, &pbox_hooks, NULL );
    p->IPasswordBox_iface.lpVtbl = &pbox_vtbl; p->IPasswordBox2_iface.lpVtbl = &pbox2_vtbl;
    p->IPasswordBox3_iface.lpVtbl = &pbox3_vtbl; p->IPasswordBox4_iface.lpVtbl = &pbox4_vtbl;
    p->IPasswordBox5_iface.lpVtbl = &pbox5_vtbl;
    WindowsCreateString( L"\x25cf", 1, &p->password_char );
    xaml_event_list_init( &p->ev_pwd_changed ); xaml_event_list_init( &p->ev_ctx_menu );
    xaml_event_list_init( &p->ev_paste ); xaml_event_list_init( &p->ev_pwd_changing );
    *o = (IInspectable *)&p->IPasswordBox_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pboxf_vtbl = { pboxf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pboxf_ActivateInstance };
DEFINE_IINSPECTABLE( pboxf_st, IPasswordBoxStatics, struct pbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pboxf_st, IPasswordBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, Password, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st, IPasswordBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, PasswordChar, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st, IPasswordBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, IsPasswordRevealButtonEnabled, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st, IPasswordBoxStatics, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, MaxLength, FALSE )
static const IPasswordBoxStaticsVtbl pboxf_st_vtbl = { pboxf_st_QueryInterface, pboxf_st_AddRef, pboxf_st_Release, pboxf_st_GetIids, pboxf_st_GetRuntimeClassName, pboxf_st_GetTrustLevel, pboxf_st_get_PasswordProperty, pboxf_st_get_PasswordCharProperty, pboxf_st_get_IsPasswordRevealButtonEnabledProperty, pboxf_st_get_MaxLengthProperty };
DEFINE_IINSPECTABLE( pboxf_st2, IPasswordBoxStatics2, struct pbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pboxf_st2, IPasswordBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, Header, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st2, IPasswordBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, HeaderTemplate, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st2, IPasswordBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, PlaceholderText, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st2, IPasswordBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, SelectionHighlightColor, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st2, IPasswordBoxStatics2, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, PreventKeyboardDisplayOnProgrammaticFocus, FALSE )
static const IPasswordBoxStatics2Vtbl pboxf_st2_vtbl = { pboxf_st2_QueryInterface, pboxf_st2_AddRef, pboxf_st2_Release, pboxf_st2_GetIids, pboxf_st2_GetRuntimeClassName, pboxf_st2_GetTrustLevel, pboxf_st2_get_HeaderProperty, pboxf_st2_get_HeaderTemplateProperty, pboxf_st2_get_PlaceholderTextProperty, pboxf_st2_get_SelectionHighlightColorProperty, pboxf_st2_get_PreventKeyboardDisplayOnProgrammaticFocusProperty };
DEFINE_IINSPECTABLE( pboxf_st3, IPasswordBoxStatics3, struct pbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pboxf_st3, IPasswordBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, PasswordRevealMode, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st3, IPasswordBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, TextReadingOrder, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st3, IPasswordBoxStatics3, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, InputScope, FALSE )
static const IPasswordBoxStatics3Vtbl pboxf_st3_vtbl = { pboxf_st3_QueryInterface, pboxf_st3_AddRef, pboxf_st3_Release, pboxf_st3_GetIids, pboxf_st3_GetRuntimeClassName, pboxf_st3_GetTrustLevel, pboxf_st3_get_PasswordRevealModeProperty, pboxf_st3_get_TextReadingOrderProperty, pboxf_st3_get_InputScopeProperty };
DEFINE_IINSPECTABLE( pboxf_st5, IPasswordBoxStatics5, struct pbox_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( pboxf_st5, IPasswordBoxStatics5, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, CanPasteClipboardContent, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st5, IPasswordBoxStatics5, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, SelectionFlyout, FALSE )
XAML_DEFINE_DP_GETTER( pboxf_st5, IPasswordBoxStatics5, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox, Description, FALSE )
static const IPasswordBoxStatics5Vtbl pboxf_st5_vtbl = { pboxf_st5_QueryInterface, pboxf_st5_AddRef, pboxf_st5_Release, pboxf_st5_GetIids, pboxf_st5_GetRuntimeClassName, pboxf_st5_GetTrustLevel, pboxf_st5_get_CanPasteClipboardContentProperty, pboxf_st5_get_SelectionFlyoutProperty, pboxf_st5_get_DescriptionProperty };
static struct pbox_factory pboxf_inst = { { &pboxf_vtbl }, { &pboxf_st_vtbl }, { &pboxf_st2_vtbl }, { &pboxf_st3_vtbl }, { &pboxf_st5_vtbl } };

/* AutoSuggestBox & RichEditBox */
static const GUID IID_IAutoSuggestBox4_local =
    { 0xc22df897, 0xa3e8, 0x5051, { 0xb3, 0xcc, 0xb5, 0xf0, 0xf5, 0x26, 0x29, 0x50 } };
typedef struct IAutoSuggestBox4_local IAutoSuggestBox4_local;
typedef struct IAutoSuggestBox4_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAutoSuggestBox4_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAutoSuggestBox4_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IAutoSuggestBox4_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAutoSuggestBox4_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAutoSuggestBox4_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAutoSuggestBox4_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_Description)( IAutoSuggestBox4_local *, IInspectable ** );
    HRESULT (STDMETHODCALLTYPE *put_Description)( IAutoSuggestBox4_local *, IInspectable * );
} IAutoSuggestBox4_localVtbl;
struct IAutoSuggestBox4_local { const IAutoSuggestBox4_localVtbl *lpVtbl; };

struct xaml_asb
{
    struct xaml_items_control ic;
    IAutoSuggestBox IAutoSuggestBox_iface;
    IAutoSuggestBox2 IAutoSuggestBox2_iface;
    IAutoSuggestBox3 IAutoSuggestBox3_iface;
    IAutoSuggestBox4_local IAutoSuggestBox4_local_iface;
    DOUBLE max_h;
    boolean open;
    HSTRING text_member_path;
    HSTRING text;
    boolean update_text_on_select;
    HSTRING placeholder;
    IInspectable *header;
    IInspectable *description;
    boolean auto_maximize;
    IStyle *textbox_style;
    IIconElement *query_icon;
    LightDismissOverlayMode light_dismiss_mode;
    BOOL suppress_text_changed;
    BOOL syncing_popup;
    BOOL has_focus;
    BOOL allow_auto_open;
    struct xaml_event_list ev_suggestion_chosen;
    struct xaml_event_list ev_text_changed;
    struct xaml_event_list ev_query_submitted;
};

static void asb_sync_suggestions_list( struct xaml_asb *a );
static void asb_sync_popup( struct xaml_asb *a );
static void asb_fire_text_changed( struct xaml_asb *a, INT32 reason );

DEFINE_XAML_IINSPECTABLE( asb, IAutoSuggestBox, struct xaml_asb, &impl->ic.ctrl.fe.ui.obj )
static HRESULT WINAPI asb_get_MaxSuggestionListHeight( IAutoSuggestBox *i, DOUBLE *v )
{ if (!v) return E_POINTER; *v = impl_from_IAutoSuggestBox( i )->max_h; return S_OK; }
static HRESULT WINAPI asb_put_MaxSuggestionListHeight( IAutoSuggestBox *i, DOUBLE v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox( i );
    a->max_h = v;
    asb_sync_suggestions_list( a );
    if (a->open) asb_sync_popup( a );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"MaxSuggestionListHeight" );
    return S_OK;
}
static HRESULT WINAPI asb_get_IsSuggestionListOpen( IAutoSuggestBox *i, boolean *v )
{ if (!v) return E_POINTER; *v = impl_from_IAutoSuggestBox( i )->open; return S_OK; }
static HRESULT WINAPI asb_put_IsSuggestionListOpen( IAutoSuggestBox *i, boolean v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox( i );
    boolean nv = v ? TRUE : FALSE;
    if (a->open != nv)
    {
        a->open = nv;
        asb_sync_popup( a );
        xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui );
        xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"IsSuggestionListOpen" );
    }
    else if (nv)
    {
        asb_sync_popup( a );
    }
    return S_OK;
}
XAML_DEFINE_HSTR_PROP( asb, IAutoSuggestBox, struct xaml_asb, TextMemberPath, text_member_path )
static HRESULT WINAPI asb_get_Text( IAutoSuggestBox *i, HSTRING *v )
{ return xaml_return_hstring( impl_from_IAutoSuggestBox( i )->text, v ); }
static HRESULT WINAPI asb_put_Text( IAutoSuggestBox *i, HSTRING v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox( i );
    const WCHAR *old_s = a->text ? WindowsGetStringRawBuffer( a->text, NULL ) : L"";
    const WCHAR *new_s = v ? WindowsGetStringRawBuffer( v, NULL ) : L"";
    BOOL changed = wcscmp( old_s ? old_s : L"", new_s ? new_s : L"" ) != 0;
    xaml_replace_hstring( &a->text, v );
    xaml_autosuggest_sync_template_parts( &a->ic.ctrl.fe.ui );
    xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"Text" );
    if (changed && !a->suppress_text_changed)
        asb_fire_text_changed( a, 1 ); /* ProgrammaticChange */
    return S_OK;
}
XAML_DEFINE_VAL_PROP( asb, IAutoSuggestBox, struct xaml_asb, UpdateTextOnSelect, update_text_on_select, boolean )
static HRESULT WINAPI asb_get_PlaceholderText( IAutoSuggestBox *i, HSTRING *v )
{ return xaml_return_hstring( impl_from_IAutoSuggestBox( i )->placeholder, v ); }
static HRESULT WINAPI asb_put_PlaceholderText( IAutoSuggestBox *i, HSTRING v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox( i );
    xaml_replace_hstring( &a->placeholder, v );
    xaml_autosuggest_sync_template_parts( &a->ic.ctrl.fe.ui );
    xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"PlaceholderText" );
    return S_OK;
}
static HRESULT WINAPI asb_get_Header( IAutoSuggestBox *i, IInspectable **v )
{ return xaml_return_iface( impl_from_IAutoSuggestBox( i )->header, (void **)v ); }
static HRESULT WINAPI asb_put_Header( IAutoSuggestBox *i, IInspectable *v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox( i );
    xaml_replace_iface( (void **)&a->header, v );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"Header" );
    return S_OK;
}
XAML_DEFINE_VAL_PROP( asb, IAutoSuggestBox, struct xaml_asb, AutoMaximizeSuggestionArea, auto_maximize, boolean )
static HRESULT WINAPI asb_get_TextBoxStyle( IAutoSuggestBox *i, IStyle **v )
{ return xaml_return_iface( impl_from_IAutoSuggestBox( i )->textbox_style, (void **)v ); }
static HRESULT WINAPI asb_put_TextBoxStyle( IAutoSuggestBox *i, IStyle *v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox( i );
    xaml_replace_iface( (void **)&a->textbox_style, v );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"TextBoxStyle" );
    return S_OK;
}
XAML_DEFINE_EVENT_PROP( asb, IAutoSuggestBox, struct xaml_asb, SuggestionChosen, ev_suggestion_chosen, IInspectable )
XAML_DEFINE_EVENT_PROP( asb, IAutoSuggestBox, struct xaml_asb, TextChanged, ev_text_changed, IInspectable )
static const IAutoSuggestBoxVtbl asb_vtbl =
{
    asb_QueryInterface, asb_AddRef, asb_Release, asb_GetIids, asb_GetRuntimeClassName, asb_GetTrustLevel,
    asb_get_MaxSuggestionListHeight, asb_put_MaxSuggestionListHeight,
    asb_get_IsSuggestionListOpen, asb_put_IsSuggestionListOpen,
    asb_get_TextMemberPath, asb_put_TextMemberPath,
    asb_get_Text, asb_put_Text,
    asb_get_UpdateTextOnSelect, asb_put_UpdateTextOnSelect,
    asb_get_PlaceholderText, asb_put_PlaceholderText,
    asb_get_Header, asb_put_Header,
    asb_get_AutoMaximizeSuggestionArea, asb_put_AutoMaximizeSuggestionArea,
    asb_get_TextBoxStyle, asb_put_TextBoxStyle,
    asb_add_SuggestionChosen, asb_remove_SuggestionChosen,
    asb_add_TextChanged, asb_remove_TextChanged,
};

DEFINE_XAML_IINSPECTABLE( asb2, IAutoSuggestBox2, struct xaml_asb, &impl->ic.ctrl.fe.ui.obj )
static HRESULT WINAPI asb2_get_QueryIcon( IAutoSuggestBox2 *i, IIconElement **v )
{ return xaml_return_iface( impl_from_IAutoSuggestBox2( i )->query_icon, (void **)v ); }
static HRESULT WINAPI asb2_put_QueryIcon( IAutoSuggestBox2 *i, IIconElement *v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox2( i );
    xaml_replace_iface( (void **)&a->query_icon, v );
    xaml_autosuggest_sync_template_parts( &a->ic.ctrl.fe.ui );
    xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"QueryIcon" );
    return S_OK;
}
XAML_DEFINE_EVENT_PROP( asb2, IAutoSuggestBox2, struct xaml_asb, QuerySubmitted, ev_query_submitted, IInspectable )
static const IAutoSuggestBox2Vtbl asb2_vtbl =
{
    asb2_QueryInterface, asb2_AddRef, asb2_Release, asb2_GetIids, asb2_GetRuntimeClassName, asb2_GetTrustLevel,
    asb2_get_QueryIcon, asb2_put_QueryIcon, asb2_add_QuerySubmitted, asb2_remove_QuerySubmitted,
};

DEFINE_XAML_IINSPECTABLE( asb3, IAutoSuggestBox3, struct xaml_asb, &impl->ic.ctrl.fe.ui.obj )
XAML_DEFINE_VAL_PROP( asb3, IAutoSuggestBox3, struct xaml_asb, LightDismissOverlayMode, light_dismiss_mode, LightDismissOverlayMode )
static const IAutoSuggestBox3Vtbl asb3_vtbl =
{
    asb3_QueryInterface, asb3_AddRef, asb3_Release, asb3_GetIids, asb3_GetRuntimeClassName, asb3_GetTrustLevel,
    asb3_get_LightDismissOverlayMode, asb3_put_LightDismissOverlayMode,
};

DEFINE_XAML_IINSPECTABLE( asb4, IAutoSuggestBox4_local, struct xaml_asb, &impl->ic.ctrl.fe.ui.obj )
static HRESULT WINAPI asb4_get_Description( IAutoSuggestBox4_local *i, IInspectable **v )
{ return xaml_return_iface( impl_from_IAutoSuggestBox4_local( i )->description, (void **)v ); }
static HRESULT WINAPI asb4_put_Description( IAutoSuggestBox4_local *i, IInspectable *v )
{
    struct xaml_asb *a = impl_from_IAutoSuggestBox4_local( i );
    xaml_replace_iface( (void **)&a->description, v );
    xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"Description" );
    return S_OK;
}
static const IAutoSuggestBox4_localVtbl asb4_vtbl =
{
    asb4_QueryInterface, asb4_AddRef, asb4_Release, asb4_GetIids, asb4_GetRuntimeClassName, asb4_GetTrustLevel,
    asb4_get_Description, asb4_put_Description,
};

static HRESULT asb_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_asb *a = CONTAINING_RECORD( o, struct xaml_asb, ic.ctrl.fe.ui.obj );
    if (IsEqualGUID( r, &IID_IAutoSuggestBox ))  { *out = &a->IAutoSuggestBox_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBox2 )) { *out = &a->IAutoSuggestBox2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBox3 )) { *out = &a->IAutoSuggestBox3_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBox4_local )) { *out = &a->IAutoSuggestBox4_local_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void asb_destroy( struct xaml_object *o )
{
    struct xaml_asb *a = CONTAINING_RECORD( o, struct xaml_asb, ic.ctrl.fe.ui.obj );
    if (a->text_member_path) WindowsDeleteString( a->text_member_path );
    if (a->text) WindowsDeleteString( a->text );
    if (a->placeholder) WindowsDeleteString( a->placeholder );
    if (a->header) IInspectable_Release( a->header );
    if (a->description) IInspectable_Release( a->description );
    if (a->textbox_style) IStyle_Release( a->textbox_style );
    if (a->query_icon) IIconElement_Release( a->query_icon );
    xaml_event_list_destroy( &a->ev_suggestion_chosen );
    xaml_event_list_destroy( &a->ev_text_changed );
    xaml_event_list_destroy( &a->ev_query_submitted );
}

static void asb_sync_suggestions_list( struct xaml_asb *a )
{
    IInspectable *part = NULL;
    IItemsControl *ic = NULL;
    IListViewBase *lvb = NULL;
    IFrameworkElement *fe = NULL;

    if (!a || !a->ic.ctrl.template_root) return;
    if (FAILED(xaml_frameworkelement_find_name_walk( a->ic.ctrl.template_root, L"SuggestionsList", &part )) || !part)
        return;

    if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IItemsControl, (void **)&ic )) && ic)
    {
        IItemsControl_put_ItemTemplate( ic, a->ic.item_template );
        IItemsControl_put_ItemTemplateSelector( ic, a->ic.item_template_selector );
        IItemsControl_put_ItemContainerStyle( ic, a->ic.item_container_style );
        IItemsControl_put_ItemContainerStyleSelector( ic, a->ic.item_container_style_selector );
        IItemsControl_put_DisplayMemberPath( ic, a->ic.display_member_path );
        IItemsControl_put_ItemsSource( ic, a->ic.items_source );
        IItemsControl_Release( ic );
    }
    if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IListViewBase, (void **)&lvb )) && lvb)
    {
        IListViewBase_put_IsItemClickEnabled( lvb, TRUE );
        IListViewBase_Release( lvb );
    }
    if (isfinite( a->max_h ) && a->max_h > 0.0 &&
        SUCCEEDED(IInspectable_QueryInterface( part, &IID_IFrameworkElement, (void **)&fe )) && fe)
    {
        IFrameworkElement_put_MaxHeight( fe, a->max_h );
        IFrameworkElement_Release( fe );
    }
    IInspectable_Release( part );
}

static void asb_sync_popup( struct xaml_asb *a )
{
    IInspectable *part = NULL;
    IPopup *pop = NULL;

    if (!a || !a->ic.ctrl.template_root || a->syncing_popup) return;
    if (FAILED(xaml_frameworkelement_find_name_walk( a->ic.ctrl.template_root, L"SuggestionsPopup", &part )) || !part)
        return;

    a->syncing_popup = TRUE;
    if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IPopup, (void **)&pop )) && pop)
    {
        if (a->open)
        {
            struct xaml_uielement *u = &a->ic.ctrl.fe.ui;
            struct xaml_uielement *cur;
            DOUBLE x = 0.0, y = 0.0;
            DOUBLE w = u->final_rect.Width > 0.0f ? u->final_rect.Width : u->render_size.Width;
            DOUBLE h = u->final_rect.Height > 0.0f ? u->final_rect.Height : u->render_size.Height;
            UINT32 depth = 0;
            IUIElement *child_ui = NULL;
            IFrameworkElement *child_fe = NULL;

            if (h <= 0.0) h = 32.0;
            for (cur = u; cur && depth < 64; cur = cur->parent, depth++)
            {
                x += cur->final_rect.X;
                y += cur->final_rect.Y;
            }
            asb_sync_suggestions_list( a );
            if (SUCCEEDED(IPopup_get_Child( pop, &child_ui )) && child_ui)
            {
                if (SUCCEEDED(IUIElement_QueryInterface( child_ui, &IID_IFrameworkElement, (void **)&child_fe )) && child_fe)
                {
                    if (w > 16.0) IFrameworkElement_put_Width( child_fe, w );
                    IFrameworkElement_put_MaxHeight( child_fe, (isfinite( a->max_h ) && a->max_h > 0.0) ? a->max_h : 420.0 );
                    IFrameworkElement_Release( child_fe );
                }
                {
                    struct xaml_uielement *cu = xaml_uielement_from_inspectable( (IInspectable *)child_ui );
                    if (cu) xaml_uielement_invalidate_measure( cu );
                }
                IUIElement_Release( child_ui );
            }
            IPopup_put_HorizontalOffset( pop, x );
            IPopup_put_VerticalOffset( pop, y + h );
            IPopup_put_IsLightDismissEnabled( pop, TRUE );
            IPopup_put_IsOpen( pop, TRUE );
        }
        else
        {
            IPopup_put_IsOpen( pop, FALSE );
        }
        IPopup_Release( pop );
    }
    a->syncing_popup = FALSE;
    IInspectable_Release( part );
}

void xaml_autosuggest_sync_template_parts( struct xaml_uielement *elem )
{
    struct xaml_asb *a;
    IInspectable *part = NULL;

    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    if (!a->ic.ctrl.template_root) return;

    if (SUCCEEDED(xaml_frameworkelement_find_name_walk( a->ic.ctrl.template_root, L"TextBox", &part )) && part)
    {
        ITextBox *tb = NULL;
        ITextBox2 *tb2 = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_ITextBox, (void **)&tb )) && tb)
        {
            HSTRING cur_tb = NULL;
            const WCHAR *cur_s, *new_s;
            ITextBox_get_Text( tb, &cur_tb );
            cur_s = cur_tb ? WindowsGetStringRawBuffer( cur_tb, NULL ) : L"";
            new_s = a->text ? WindowsGetStringRawBuffer( a->text, NULL ) : L"";
            if (wcscmp( cur_s ? cur_s : L"", new_s ? new_s : L"" ) != 0)
                ITextBox_put_Text( tb, a->text );
            if (cur_tb) WindowsDeleteString( cur_tb );
            ITextBox_Release( tb );
        }
        if (a->placeholder && SUCCEEDED(IInspectable_QueryInterface( part, &IID_ITextBox2, (void **)&tb2 )) && tb2)
        {
            ITextBox2_put_PlaceholderText( tb2, a->placeholder );
            ITextBox2_Release( tb2 );
        }
        IInspectable_Release( part );
    }

    part = NULL;
    if (a->query_icon && SUCCEEDED(xaml_frameworkelement_find_name_walk( a->ic.ctrl.template_root, L"QueryButton", &part )) && part)
    {
        IContentControl *cc = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IContentControl, (void **)&cc )) && cc)
        {
            IContentControl_put_Content( cc, (IInspectable *)a->query_icon );
            IContentControl_Release( cc );
        }
        IInspectable_Release( part );
    }

    asb_sync_suggestions_list( a );
}

/* AutoSuggestBoxTextChangedEventArgs, AutoSuggestBoxQuerySubmittedEventArgs & AutoSuggestBoxSuggestionChosenEventArgs */
static const GUID IID_IAutoSuggestBoxTextChangedEventArgs_winmd =
    { 0x3a6f7254, 0x1ed5, 0x4bc5, { 0xa0, 0x60, 0x65, 0x55, 0x30, 0xbc, 0xa6, 0xba } };
static const GUID IID_IAutoSuggestBoxQuerySubmittedEventArgs_winmd =
    { 0x78dcb116, 0x818a, 0x4cb5, { 0xbc, 0xa7, 0x38, 0x2c, 0xe6, 0xdd, 0xc9, 0x0d } };
static const GUID IID_IAutoSuggestBoxSuggestionChosenEventArgs_winmd =
    { 0x396f7254, 0x1ed5, 0x4bc5, { 0xa0, 0x60, 0x65, 0x55, 0x30, 0xbc, 0xa6, 0xba } };

typedef struct asb_tc_args_iface asb_tc_args_iface;
typedef struct asb_tc_args_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( asb_tc_args_iface *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( asb_tc_args_iface * );
    ULONG (STDMETHODCALLTYPE *Release)( asb_tc_args_iface * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( asb_tc_args_iface *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( asb_tc_args_iface *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( asb_tc_args_iface *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_Reason)( asb_tc_args_iface *, INT32 * );
    HRESULT (STDMETHODCALLTYPE *put_Reason)( asb_tc_args_iface *, INT32 );
    HRESULT (STDMETHODCALLTYPE *CheckCurrent)( asb_tc_args_iface *, boolean * );
} asb_tc_args_vtbl;
struct asb_tc_args_iface { const asb_tc_args_vtbl *lpVtbl; };
struct asb_tc_args
{
    struct xaml_object obj;
    asb_tc_args_iface iface;
    INT32 reason;
};
static inline struct asb_tc_args *asbtc_from_iface( asb_tc_args_iface *i )
{ return CONTAINING_RECORD( i, struct asb_tc_args, iface ); }
static HRESULT WINAPI asbtc_QI( asb_tc_args_iface *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( asbtc_from_iface( i )->obj.outer, r, o ); }
static ULONG WINAPI asbtc_AddRef( asb_tc_args_iface *i )
{ return IInspectable_AddRef( asbtc_from_iface( i )->obj.outer ); }
static ULONG WINAPI asbtc_Release( asb_tc_args_iface *i )
{ return IInspectable_Release( asbtc_from_iface( i )->obj.outer ); }
static HRESULT WINAPI asbtc_GetIids( asb_tc_args_iface *i, ULONG *c, IID **id )
{ return IInspectable_GetIids( asbtc_from_iface( i )->obj.outer, c, id ); }
static HRESULT WINAPI asbtc_GetRCN( asb_tc_args_iface *i, HSTRING *n )
{ return IInspectable_GetRuntimeClassName( asbtc_from_iface( i )->obj.outer, n ); }
static HRESULT WINAPI asbtc_GetTL( asb_tc_args_iface *i, TrustLevel *t )
{ return IInspectable_GetTrustLevel( asbtc_from_iface( i )->obj.outer, t ); }
static HRESULT WINAPI asbtc_get_Reason( asb_tc_args_iface *i, INT32 *v )
{ if (!v) return E_POINTER; *v = asbtc_from_iface( i )->reason; return S_OK; }
static HRESULT WINAPI asbtc_put_Reason( asb_tc_args_iface *i, INT32 v )
{ asbtc_from_iface( i )->reason = v; return S_OK; }
static HRESULT WINAPI asbtc_CheckCurrent( asb_tc_args_iface *i, boolean *v )
{ if (!v) return E_POINTER; *v = TRUE; return S_OK; }
static const asb_tc_args_vtbl asbtc_vtbl =
{ asbtc_QI, asbtc_AddRef, asbtc_Release, asbtc_GetIids, asbtc_GetRCN, asbtc_GetTL, asbtc_get_Reason, asbtc_put_Reason, asbtc_CheckCurrent };
static HRESULT asbtc_hook_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct asb_tc_args *a = CONTAINING_RECORD( o, struct asb_tc_args, obj );
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxTextChangedEventArgs_winmd ))
    { *out = &a->iface; return S_OK; }
    WARN( "AutoSuggestBoxTextChangedEventArgs: unrecognized IID %s\n", debugstr_guid( r ) );
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks asbtc_hooks = { &xaml_dependency_object_hooks, asbtc_hook_qi, NULL };

typedef struct asb_qs_args_iface asb_qs_args_iface;
typedef struct asb_qs_args_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( asb_qs_args_iface *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( asb_qs_args_iface * );
    ULONG (STDMETHODCALLTYPE *Release)( asb_qs_args_iface * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( asb_qs_args_iface *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( asb_qs_args_iface *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( asb_qs_args_iface *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_QueryText)( asb_qs_args_iface *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *get_ChosenSuggestion)( asb_qs_args_iface *, IInspectable ** );
} asb_qs_args_vtbl;
struct asb_qs_args_iface { const asb_qs_args_vtbl *lpVtbl; };
struct asb_qs_args
{
    struct xaml_object obj;
    asb_qs_args_iface iface;
    HSTRING query_text;
    IInspectable *chosen_suggestion;
};
static inline struct asb_qs_args *asbqs_from_iface( asb_qs_args_iface *i )
{ return CONTAINING_RECORD( i, struct asb_qs_args, iface ); }
static HRESULT WINAPI asbqs_QI( asb_qs_args_iface *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( asbqs_from_iface( i )->obj.outer, r, o ); }
static ULONG WINAPI asbqs_AddRef( asb_qs_args_iface *i )
{ return IInspectable_AddRef( asbqs_from_iface( i )->obj.outer ); }
static ULONG WINAPI asbqs_Release( asb_qs_args_iface *i )
{ return IInspectable_Release( asbqs_from_iface( i )->obj.outer ); }
static HRESULT WINAPI asbqs_GetIids( asb_qs_args_iface *i, ULONG *c, IID **id )
{ return IInspectable_GetIids( asbqs_from_iface( i )->obj.outer, c, id ); }
static HRESULT WINAPI asbqs_GetRCN( asb_qs_args_iface *i, HSTRING *n )
{ return IInspectable_GetRuntimeClassName( asbqs_from_iface( i )->obj.outer, n ); }
static HRESULT WINAPI asbqs_GetTL( asb_qs_args_iface *i, TrustLevel *t )
{ return IInspectable_GetTrustLevel( asbqs_from_iface( i )->obj.outer, t ); }
static HRESULT WINAPI asbqs_get_QueryText( asb_qs_args_iface *i, HSTRING *v )
{ return xaml_return_hstring( asbqs_from_iface( i )->query_text, v ); }
static HRESULT WINAPI asbqs_get_ChosenSuggestion( asb_qs_args_iface *i, IInspectable **v )
{ return xaml_return_iface( asbqs_from_iface( i )->chosen_suggestion, (void **)v ); }
static const asb_qs_args_vtbl asbqs_vtbl =
{ asbqs_QI, asbqs_AddRef, asbqs_Release, asbqs_GetIids, asbqs_GetRCN, asbqs_GetTL, asbqs_get_QueryText, asbqs_get_ChosenSuggestion };
static HRESULT asbqs_hook_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct asb_qs_args *a = CONTAINING_RECORD( o, struct asb_qs_args, obj );
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxQuerySubmittedEventArgs_winmd ))
    { *out = &a->iface; return S_OK; }
    WARN( "AutoSuggestBoxQuerySubmittedEventArgs: unrecognized IID %s\n", debugstr_guid( r ) );
    return E_NOINTERFACE;
}
static void asbqs_destroy( struct xaml_object *o )
{
    struct asb_qs_args *a = CONTAINING_RECORD( o, struct asb_qs_args, obj );
    if (a->query_text) WindowsDeleteString( a->query_text );
    if (a->chosen_suggestion) IInspectable_Release( a->chosen_suggestion );
}
static const struct xaml_vtable_hooks asbqs_hooks = { &xaml_dependency_object_hooks, asbqs_hook_qi, asbqs_destroy };

typedef struct asb_sc_args_iface asb_sc_args_iface;
typedef struct asb_sc_args_vtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( asb_sc_args_iface *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( asb_sc_args_iface * );
    ULONG (STDMETHODCALLTYPE *Release)( asb_sc_args_iface * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( asb_sc_args_iface *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( asb_sc_args_iface *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( asb_sc_args_iface *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_SelectedItem)( asb_sc_args_iface *, IInspectable ** );
} asb_sc_args_vtbl;
struct asb_sc_args_iface { const asb_sc_args_vtbl *lpVtbl; };
struct asb_sc_args
{
    struct xaml_object obj;
    asb_sc_args_iface iface;
    IInspectable *selected_item;
};
static inline struct asb_sc_args *asbsc_from_iface( asb_sc_args_iface *i )
{ return CONTAINING_RECORD( i, struct asb_sc_args, iface ); }
static HRESULT WINAPI asbsc_QI( asb_sc_args_iface *i, REFIID r, void **o )
{ return IInspectable_QueryInterface( asbsc_from_iface( i )->obj.outer, r, o ); }
static ULONG WINAPI asbsc_AddRef( asb_sc_args_iface *i )
{ return IInspectable_AddRef( asbsc_from_iface( i )->obj.outer ); }
static ULONG WINAPI asbsc_Release( asb_sc_args_iface *i )
{ return IInspectable_Release( asbsc_from_iface( i )->obj.outer ); }
static HRESULT WINAPI asbsc_GetIids( asb_sc_args_iface *i, ULONG *c, IID **id )
{ return IInspectable_GetIids( asbsc_from_iface( i )->obj.outer, c, id ); }
static HRESULT WINAPI asbsc_GetRCN( asb_sc_args_iface *i, HSTRING *n )
{ return IInspectable_GetRuntimeClassName( asbsc_from_iface( i )->obj.outer, n ); }
static HRESULT WINAPI asbsc_GetTL( asb_sc_args_iface *i, TrustLevel *t )
{ return IInspectable_GetTrustLevel( asbsc_from_iface( i )->obj.outer, t ); }
static HRESULT WINAPI asbsc_get_SelectedItem( asb_sc_args_iface *i, IInspectable **v )
{ return xaml_return_iface( asbsc_from_iface( i )->selected_item, (void **)v ); }
static const asb_sc_args_vtbl asbsc_vtbl =
{ asbsc_QI, asbsc_AddRef, asbsc_Release, asbsc_GetIids, asbsc_GetRCN, asbsc_GetTL, asbsc_get_SelectedItem };
static HRESULT asbsc_hook_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct asb_sc_args *a = CONTAINING_RECORD( o, struct asb_sc_args, obj );
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxSuggestionChosenEventArgs_winmd ))
    { *out = &a->iface; return S_OK; }
    WARN( "AutoSuggestBoxSuggestionChosenEventArgs: unrecognized IID %s\n", debugstr_guid( r ) );
    return E_NOINTERFACE;
}
static void asbsc_destroy( struct xaml_object *o )
{
    struct asb_sc_args *a = CONTAINING_RECORD( o, struct asb_sc_args, obj );
    if (a->selected_item) IInspectable_Release( a->selected_item );
}
static const struct xaml_vtable_hooks asbsc_hooks = { &xaml_dependency_object_hooks, asbsc_hook_qi, asbsc_destroy };

static UINT32 asb_item_count( struct xaml_asb *a )
{
    if (!a) return 0;
    if (a->ic.items_source)
        return xaml_items_source_count( a->ic.items_source );
    if (a->ic.items)
        return xaml_items_source_count( (IInspectable *)a->ic.items );
    return 0;
}

static void asb_fire_text_changed( struct xaml_asb *a, INT32 reason )
{
    struct asb_tc_args *args;
    if (!a || list_empty( &a->ev_text_changed.handlers )) return;
    args = calloc( 1, sizeof(*args) );
    if (!args) return;
    xaml_object_init( &args->obj, XAML_CLASS_DEPENDENCY_OBJECT,
                      L"Windows.UI.Xaml.Controls.AutoSuggestBoxTextChangedEventArgs", &asbtc_hooks, NULL );
    args->iface.lpVtbl = &asbtc_vtbl;
    args->reason = reason; /* AutoSuggestionBoxTextChangeReason: UserInput=0, ProgrammaticChange=1, SuggestionChosen=2 */
    xaml_ctrl_fire_event_handler( &a->ev_text_changed, (IInspectable *)&a->IAutoSuggestBox_iface,
                                  (IInspectable *)&args->iface );
    IInspectable_Release( args->obj.outer );
}

void xaml_autosuggestbox_on_text_changed( struct xaml_uielement *elem, BOOL user_input )
{
    struct xaml_asb *a;
    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    xaml_autosuggest_sync_template_parts( elem );
    asb_fire_text_changed( a, user_input ? 0 : 1 );
}

void xaml_autosuggestbox_set_user_text( struct xaml_uielement *elem, HSTRING text )
{
    struct xaml_asb *a;
    UINT32 count;
    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    a->has_focus = TRUE;
    a->allow_auto_open = TRUE;
    a->suppress_text_changed = TRUE;
    asb_put_Text( &a->IAutoSuggestBox_iface, text );
    a->suppress_text_changed = FALSE;
    asb_fire_text_changed( a, 0 ); /* UserInput */
    count = asb_item_count( a );
    if (count > 0 && a->allow_auto_open && !a->open)
        asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, TRUE );
    else if (count == 0 && a->open)
        asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, FALSE );
}

void xaml_autosuggestbox_submit_query( struct xaml_uielement *elem, IInspectable *chosen_suggestion )
{
    struct xaml_asb *a;
    struct asb_qs_args *args;
    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    a->allow_auto_open = FALSE;
    if (a->open)
        asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, FALSE );
    if (list_empty( &a->ev_query_submitted.handlers )) return;
    args = calloc( 1, sizeof(*args) );
    if (!args) return;
    xaml_object_init( &args->obj, XAML_CLASS_DEPENDENCY_OBJECT,
                      L"Windows.UI.Xaml.Controls.AutoSuggestBoxQuerySubmittedEventArgs", &asbqs_hooks, NULL );
    args->iface.lpVtbl = &asbqs_vtbl;
    if (a->text) WindowsDuplicateString( a->text, &args->query_text );
    if (chosen_suggestion)
    {
        args->chosen_suggestion = chosen_suggestion;
        IInspectable_AddRef( chosen_suggestion );
    }
    xaml_ctrl_fire_event_handler( &a->ev_query_submitted, (IInspectable *)&a->IAutoSuggestBox_iface,
                                  (IInspectable *)&args->iface );
    IInspectable_Release( args->obj.outer );
}

static BOOL asb_extract_item_text( struct xaml_asb *a, IInspectable *item, HSTRING *out )
{
    HSTRING path = a->text_member_path ? a->text_member_path : a->ic.display_member_path;
    IStringable *str = NULL;
    if (!item || !out) return FALSE;
    *out = NULL;
    if (SUCCEEDED(xaml_unbox_string( item, out )) && *out)
        return TRUE;
    if (path)
    {
        const WCHAR *pbuf = WindowsGetStringRawBuffer( path, NULL );
        if (pbuf && *pbuf)
        {
            IInspectable *val = NULL;
            if (SUCCEEDED(xaml_xbf_try_metadata_get( NULL, pbuf, item, &val )) && val)
            {
                BOOL ok = SUCCEEDED(xaml_unbox_string( val, out )) && *out;
                IInspectable_Release( val );
                if (ok) return TRUE;
            }
        }
    }
    if (SUCCEEDED(IInspectable_QueryInterface( item, &IID_IStringable, (void **)&str )) && str)
    {
        HRESULT hr = IStringable_ToString( str, out );
        IStringable_Release( str );
        if (SUCCEEDED(hr) && *out) return TRUE;
    }
    return FALSE;
}

void xaml_autosuggestbox_choose_suggestion( struct xaml_uielement *elem, IInspectable *item, BOOL submit )
{
    struct xaml_asb *a;
    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX || !item) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );

    if (!list_empty( &a->ev_suggestion_chosen.handlers ))
    {
        struct asb_sc_args *sc = calloc( 1, sizeof(*sc) );
        if (sc)
        {
            xaml_object_init( &sc->obj, XAML_CLASS_DEPENDENCY_OBJECT,
                              L"Windows.UI.Xaml.Controls.AutoSuggestBoxSuggestionChosenEventArgs", &asbsc_hooks, NULL );
            sc->iface.lpVtbl = &asbsc_vtbl;
            sc->selected_item = item;
            IInspectable_AddRef( item );
            xaml_ctrl_fire_event_handler( &a->ev_suggestion_chosen, (IInspectable *)&a->IAutoSuggestBox_iface,
                                          (IInspectable *)&sc->iface );
            IInspectable_Release( sc->obj.outer );
        }
    }

    if (a->update_text_on_select)
    {
        HSTRING item_text = NULL;
        if (asb_extract_item_text( a, item, &item_text ) && item_text)
        {
            a->suppress_text_changed = TRUE;
            asb_put_Text( &a->IAutoSuggestBox_iface, item_text );
            a->suppress_text_changed = FALSE;
            WindowsDeleteString( item_text );
            asb_fire_text_changed( a, 2 ); /* SuggestionChosen */
        }
    }

    if (submit)
        xaml_autosuggestbox_submit_query( elem, item );
}

void xaml_autosuggestbox_on_items_source_changed( struct xaml_uielement *elem )
{
    struct xaml_asb *a;
    UINT32 count;
    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    asb_sync_suggestions_list( a );
    count = asb_item_count( a );
    if (count > 0 && a->allow_auto_open)
    {
        if (!a->open)
            asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, TRUE );
        else
            asb_sync_popup( a );
    }
    else if (count == 0 && a->open)
    {
        asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, FALSE );
    }
}

void xaml_autosuggestbox_on_focus_changed( struct xaml_uielement *elem, BOOL gained )
{
    struct xaml_asb *a;
    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    a->has_focus = gained;
    if (gained)
    {
        a->allow_auto_open = TRUE;
        if (!a->open && asb_item_count( a ) > 0)
            asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, TRUE );
    }
    else
    {
        a->allow_auto_open = FALSE;
        if (a->open)
            asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, FALSE );
    }
}

void xaml_autosuggestbox_on_popup_closed( struct xaml_uielement *popup_elem )
{
    struct xaml_uielement *cur = popup_elem ? popup_elem->parent : NULL;
    UINT32 depth = 0;
    while (cur && depth < 16)
    {
        if (cur->obj.class_id == XAML_CLASS_AUTO_SUGGEST_BOX)
        {
            struct xaml_asb *a = CONTAINING_RECORD( cur, struct xaml_asb, ic.ctrl.fe.ui );
            if (a->open && !a->syncing_popup)
            {
                a->open = FALSE;
                xaml_object_notify_property_changed( &a->ic.ctrl.fe.ui.obj, L"IsSuggestionListOpen" );
            }
            return;
        }
        cur = cur->parent;
        depth++;
    }
}

BOOL xaml_autosuggestbox_handle_key( struct xaml_uielement *elem, WPARAM vk )
{
    struct xaml_asb *a;
    IInspectable *part = NULL;
    ISelector *sel = NULL;
    IItemsControl *ic = NULL;

    if (!elem || elem->obj.class_id != XAML_CLASS_AUTO_SUGGEST_BOX) return FALSE;
    a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );

    if (vk == VK_ESCAPE)
    {
        a->allow_auto_open = FALSE;
        if (a->open)
        {
            asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, FALSE );
            return TRUE;
        }
        return FALSE;
    }

    if (!a->open || !a->ic.ctrl.template_root) return FALSE;
    if (FAILED(xaml_frameworkelement_find_name_walk( a->ic.ctrl.template_root, L"SuggestionsList", &part )) || !part)
        return FALSE;

    if (vk == VK_RETURN)
    {
        IInspectable *chosen = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_ISelector, (void **)&sel )) && sel)
        {
            ISelector_get_SelectedItem( sel, &chosen );
            ISelector_Release( sel );
        }
        IInspectable_Release( part );
        if (chosen)
        {
            xaml_autosuggestbox_choose_suggestion( elem, chosen, TRUE );
            IInspectable_Release( chosen );
            return TRUE;
        }
        return FALSE;
    }

    if (vk == VK_DOWN || vk == VK_UP)
    {
        UINT32 count = 0;
        INT32 idx = -1;
        IInspectable *new_item = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_IItemsControl, (void **)&ic )) && ic)
        {
            IObservableVector_IInspectable *items = NULL;
            if (SUCCEEDED(IItemsControl_get_Items( ic, &items )) && items)
            {
                IVector_IInspectable *vec = NULL;
                if (SUCCEEDED(IObservableVector_IInspectable_QueryInterface( items, &IID_IVector_IInspectable, (void **)&vec )) && vec)
                {
                    IVector_IInspectable_get_Size( vec, &count );
                    IVector_IInspectable_Release( vec );
                }
                IObservableVector_IInspectable_Release( items );
            }
            IItemsControl_Release( ic );
        }
        if (count == 0 && a->ic.items_source)
        {
            IBindableVector *bv = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( a->ic.items_source, &IID_IBindableVector, (void **)&bv )) && bv)
            {
                IBindableVector_get_Size( bv, &count );
                IBindableVector_Release( bv );
            }
        }
        if (count > 0 && SUCCEEDED(IInspectable_QueryInterface( part, &IID_ISelector, (void **)&sel )) && sel)
        {
            ISelector_get_SelectedIndex( sel, &idx );
            if (vk == VK_DOWN) idx = (idx + 1 < (INT32)count) ? (idx + 1) : 0;
            else               idx = (idx > 0) ? (idx - 1) : ((INT32)count - 1);
            ISelector_put_SelectedIndex( sel, idx );
            ISelector_get_SelectedItem( sel, &new_item );
            ISelector_Release( sel );
            if (new_item)
            {
                xaml_autosuggestbox_choose_suggestion( elem, new_item, FALSE );
                IInspectable_Release( new_item );
            }
            IInspectable_Release( part );
            return TRUE;
        }
    }

    IInspectable_Release( part );
    return FALSE;
}

static HRESULT asb_measure( struct xaml_uielement *elem, Size avail, Size *desired )
{
    struct xaml_asb *a = CONTAINING_RECORD( elem, struct xaml_asb, ic.ctrl.fe.ui );
    if (a->ic.ctrl.template_root)
    {
        IUIElement_Measure( &a->ic.ctrl.template_root->IUIElement_iface, avail );
        *desired = a->ic.ctrl.template_root->desired_size;
        if (desired->Height < 32.0f) desired->Height = 32.0f;
        return S_OK;
    }
    desired->Width = isfinite( avail.Width ) && avail.Width < 300.0f ? avail.Width : 300.0f;
    desired->Height = 32.0f;
    return S_OK;
}
static HRESULT asb_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_asb *a = CONTAINING_RECORD( o, struct xaml_asb, ic.ctrl.fe.ui.obj );
    HSTRING s = NULL;
    boolean b;
    DOUBLE d;
    if (!wcscmp( name, L"Text" ) && SUCCEEDED(xaml_unbox_string( val, &s )))
    { asb_put_Text( &a->IAutoSuggestBox_iface, s ); WindowsDeleteString( s ); return S_OK; }
    if (!wcscmp( name, L"PlaceholderText" ) && SUCCEEDED(xaml_unbox_string( val, &s )))
    { xaml_replace_hstring( &a->placeholder, s ); WindowsDeleteString( s ); xaml_autosuggest_sync_template_parts( &a->ic.ctrl.fe.ui ); xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui ); xaml_object_notify_property_changed( o, L"PlaceholderText" ); return S_OK; }
    if (!wcscmp( name, L"TextMemberPath" ) && SUCCEEDED(xaml_unbox_string( val, &s )))
    { xaml_replace_hstring( &a->text_member_path, s ); WindowsDeleteString( s ); xaml_object_notify_property_changed( o, L"TextMemberPath" ); return S_OK; }
    if (!wcscmp( name, L"Header" ))
    { xaml_replace_iface( (void **)&a->header, val ); xaml_object_notify_property_changed( o, L"Header" ); return S_OK; }
    if (!wcscmp( name, L"Description" ))
    { xaml_replace_iface( (void **)&a->description, val ); xaml_object_notify_property_changed( o, L"Description" ); return S_OK; }
    if (!wcscmp( name, L"UpdateTextOnSelect" ) && SUCCEEDED(xaml_unbox_boolean( val, &b ))) { a->update_text_on_select = b; xaml_object_notify_property_changed( o, L"UpdateTextOnSelect" ); return S_OK; }
    if (!wcscmp( name, L"IsSuggestionListOpen" ) && SUCCEEDED(xaml_unbox_boolean( val, &b )))
    { asb_put_IsSuggestionListOpen( &a->IAutoSuggestBox_iface, b ); return S_OK; }
    if (!wcscmp( name, L"AutoMaximizeSuggestionArea" ) && SUCCEEDED(xaml_unbox_boolean( val, &b ))) { a->auto_maximize = b; xaml_object_notify_property_changed( o, L"AutoMaximizeSuggestionArea" ); return S_OK; }
    if (!wcscmp( name, L"MaxSuggestionListHeight" ) && SUCCEEDED(xaml_unbox_double( val, &d )))
    { asb_put_MaxSuggestionListHeight( &a->IAutoSuggestBox_iface, d ); return S_OK; }
    if (!wcscmp( name, L"TextBoxStyle" ))
    { IStyle *st = NULL; if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IStyle, (void **)&st ))) { xaml_replace_iface( (void **)&a->textbox_style, st ); IStyle_Release( st ); xaml_object_notify_property_changed( o, L"TextBoxStyle" ); return S_OK; } }
    if (!wcscmp( name, L"QueryIcon" ))
    {
        IIconElement *ic = NULL;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IIconElement, (void **)&ic )))
        {
            xaml_replace_iface( (void **)&a->query_icon, ic );
            IIconElement_Release( ic );
            xaml_autosuggest_sync_template_parts( &a->ic.ctrl.fe.ui );
            xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui );
            xaml_object_notify_property_changed( o, L"QueryIcon" );
            return S_OK;
        }
        if (val && SUCCEEDED(xaml_unbox_string( val, &s )) && s)
        {
            IInspectable *sym_obj = NULL;
            if (SUCCEEDED(xaml_activate_type_by_name( RuntimeClass_Windows_UI_Xaml_Controls_SymbolIcon, &sym_obj )) && sym_obj)
            {
                xaml_set_property_generic( sym_obj, L"Symbol", val );
                if (SUCCEEDED(IInspectable_QueryInterface( sym_obj, &IID_IIconElement, (void **)&ic )) && ic)
                {
                    xaml_replace_iface( (void **)&a->query_icon, ic );
                    IIconElement_Release( ic );
                    xaml_autosuggest_sync_template_parts( &a->ic.ctrl.fe.ui );
                    xaml_uielement_invalidate_visual( &a->ic.ctrl.fe.ui );
                    xaml_object_notify_property_changed( o, L"QueryIcon" );
                }
                IInspectable_Release( sym_obj );
            }
            WindowsDeleteString( s );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}
static void asb_on_dp_changed( struct xaml_object *o, struct xaml_dp *dp, IInspectable *old_val, IInspectable *new_val )
{
    if (!dp || !dp->name) return;
    asb_set_prop( o, dp->name, new_val );
}
static HRESULT asb_get_prop( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_asb *a = CONTAINING_RECORD( o, struct xaml_asb, ic.ctrl.fe.ui.obj );
    if (!wcscmp( name, L"Text" )) return xaml_box_hstring( a->text, val );
    if (!wcscmp( name, L"PlaceholderText" )) return xaml_box_hstring( a->placeholder, val );
    if (!wcscmp( name, L"TextMemberPath" )) return xaml_box_hstring( a->text_member_path, val );
    if (!wcscmp( name, L"QueryIcon" )) return xaml_return_iface( a->query_icon, (void **)val );
    if (!wcscmp( name, L"Header" )) return xaml_return_iface( a->header, (void **)val );
    if (!wcscmp( name, L"Description" )) return xaml_return_iface( a->description, (void **)val );
    if (!wcscmp( name, L"TextBoxStyle" )) return xaml_return_iface( a->textbox_style, (void **)val );
    if (!wcscmp( name, L"IsSuggestionListOpen" )) return xaml_box_boolean( a->open, val );
    if (!wcscmp( name, L"UpdateTextOnSelect" )) return xaml_box_boolean( a->update_text_on_select, val );
    if (!wcscmp( name, L"AutoMaximizeSuggestionArea" )) return xaml_box_boolean( a->auto_maximize, val );
    if (!wcscmp( name, L"MaxSuggestionListHeight" )) return xaml_box_double( a->max_h, val );
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks asb_hooks =
{ &xaml_items_control_hooks, asb_qi, asb_destroy, asb_measure, NULL, NULL, NULL, NULL, NULL, asb_set_prop, asb_get_prop, NULL, asb_on_dp_changed };

/* Local WinRT ABI definitions for IAutoSuggestBoxStatics..4 */
static const GUID IID_IAutoSuggestBoxStatics_local =
    { 0xee22c7f4, 0xc15d, 0x4ff3, { 0x8a, 0x94, 0xf5, 0x0d, 0xfd, 0xfb, 0xe8, 0x9a } };
static const GUID IID_IAutoSuggestBoxStatics2_local =
    { 0x1cd297a8, 0x8e6a, 0x41ef, { 0xa9, 0x5d, 0x71, 0x57, 0xdc, 0x0c, 0x71, 0x06 } };
static const GUID IID_IAutoSuggestBoxStatics3_local =
    { 0x2cead2dd, 0xc4d5, 0x4ab2, { 0x8a, 0x13, 0xaf, 0xdd, 0xcf, 0x06, 0x7c, 0x86 } };
static const GUID IID_IAutoSuggestBoxStatics4_local =
    { 0xd63efaae, 0xb9df, 0x58d8, { 0xa0, 0x0a, 0xdb, 0xfe, 0x9f, 0xfd, 0xed, 0xd0 } };

typedef struct IAutoSuggestBoxStatics_local IAutoSuggestBoxStatics_local;
typedef struct IAutoSuggestBoxStatics_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAutoSuggestBoxStatics_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAutoSuggestBoxStatics_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IAutoSuggestBoxStatics_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAutoSuggestBoxStatics_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAutoSuggestBoxStatics_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAutoSuggestBoxStatics_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_MaxSuggestionListHeightProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_IsSuggestionListOpenProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_TextMemberPathProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_TextProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_UpdateTextOnSelectProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_PlaceholderTextProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_HeaderProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_AutoMaximizeSuggestionAreaProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_TextBoxStyleProperty)( IAutoSuggestBoxStatics_local *, IDependencyProperty ** );
} IAutoSuggestBoxStatics_localVtbl;
struct IAutoSuggestBoxStatics_local { const IAutoSuggestBoxStatics_localVtbl *lpVtbl; };

typedef struct IAutoSuggestBoxStatics2_local IAutoSuggestBoxStatics2_local;
typedef struct IAutoSuggestBoxStatics2_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAutoSuggestBoxStatics2_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAutoSuggestBoxStatics2_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IAutoSuggestBoxStatics2_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAutoSuggestBoxStatics2_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAutoSuggestBoxStatics2_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAutoSuggestBoxStatics2_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_QueryIconProperty)( IAutoSuggestBoxStatics2_local *, IDependencyProperty ** );
} IAutoSuggestBoxStatics2_localVtbl;
struct IAutoSuggestBoxStatics2_local { const IAutoSuggestBoxStatics2_localVtbl *lpVtbl; };

typedef struct IAutoSuggestBoxStatics3_local IAutoSuggestBoxStatics3_local;
typedef struct IAutoSuggestBoxStatics3_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAutoSuggestBoxStatics3_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAutoSuggestBoxStatics3_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IAutoSuggestBoxStatics3_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAutoSuggestBoxStatics3_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAutoSuggestBoxStatics3_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAutoSuggestBoxStatics3_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_LightDismissOverlayModeProperty)( IAutoSuggestBoxStatics3_local *, IDependencyProperty ** );
} IAutoSuggestBoxStatics3_localVtbl;
struct IAutoSuggestBoxStatics3_local { const IAutoSuggestBoxStatics3_localVtbl *lpVtbl; };

typedef struct IAutoSuggestBoxStatics4_local IAutoSuggestBoxStatics4_local;
typedef struct IAutoSuggestBoxStatics4_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IAutoSuggestBoxStatics4_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IAutoSuggestBoxStatics4_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IAutoSuggestBoxStatics4_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IAutoSuggestBoxStatics4_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IAutoSuggestBoxStatics4_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IAutoSuggestBoxStatics4_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_DescriptionProperty)( IAutoSuggestBoxStatics4_local *, IDependencyProperty ** );
} IAutoSuggestBoxStatics4_localVtbl;
struct IAutoSuggestBoxStatics4_local { const IAutoSuggestBoxStatics4_localVtbl *lpVtbl; };

struct asb_factory
{
    IActivationFactory IActivationFactory_iface;
    IAutoSuggestBoxStatics_local IAutoSuggestBoxStatics_local_iface;
    IAutoSuggestBoxStatics2_local IAutoSuggestBoxStatics2_local_iface;
    IAutoSuggestBoxStatics3_local IAutoSuggestBoxStatics3_local_iface;
    IAutoSuggestBoxStatics4_local IAutoSuggestBoxStatics4_local_iface;
};
static inline struct asb_factory *asbf_from( IActivationFactory *i )
{ return CONTAINING_RECORD( i, struct asb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI asbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct asb_factory *f = asbf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxStatics_local ))  { *o = &f->IAutoSuggestBoxStatics_local_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxStatics2_local )) { *o = &f->IAutoSuggestBoxStatics2_local_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxStatics3_local )) { *o = &f->IAutoSuggestBoxStatics3_local_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAutoSuggestBoxStatics4_local )) { *o = &f->IAutoSuggestBoxStatics4_local_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}

static HRESULT WINAPI text_simple_af_QI( IActivationFactory *i, REFIID r, void **o )
{ if (!o) return E_POINTER; if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory )) { *o = i; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI asbf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{
    struct xaml_asb *a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    xaml_items_control_init( &a->ic, XAML_CLASS_AUTO_SUGGEST_BOX, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, &asb_hooks, NULL );
    a->IAutoSuggestBox_iface.lpVtbl = &asb_vtbl;
    a->IAutoSuggestBox2_iface.lpVtbl = &asb2_vtbl;
    a->IAutoSuggestBox3_iface.lpVtbl = &asb3_vtbl;
    a->IAutoSuggestBox4_local_iface.lpVtbl = &asb4_vtbl;
    a->max_h = INFINITY;
    a->update_text_on_select = TRUE;
    xaml_event_list_init( &a->ev_suggestion_chosen );
    xaml_event_list_init( &a->ev_text_changed );
    xaml_event_list_init( &a->ev_query_submitted );
    *o = (IInspectable *)&a->IAutoSuggestBox_iface;
    return S_OK;
}
static const IActivationFactoryVtbl asbf_vtbl = { asbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, asbf_ActivateInstance };

DEFINE_IINSPECTABLE( asbf_st, IAutoSuggestBoxStatics_local, struct asb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, MaxSuggestionListHeight, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, IsSuggestionListOpen, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, TextMemberPath, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, Text, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, UpdateTextOnSelect, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, PlaceholderText, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, Header, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, AutoMaximizeSuggestionArea, FALSE )
XAML_DEFINE_DP_GETTER( asbf_st, IAutoSuggestBoxStatics_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, TextBoxStyle, FALSE )
static const IAutoSuggestBoxStatics_localVtbl asbf_st_vtbl =
{
    asbf_st_QueryInterface, asbf_st_AddRef, asbf_st_Release, asbf_st_GetIids, asbf_st_GetRuntimeClassName, asbf_st_GetTrustLevel,
    asbf_st_get_MaxSuggestionListHeightProperty, asbf_st_get_IsSuggestionListOpenProperty, asbf_st_get_TextMemberPathProperty,
    asbf_st_get_TextProperty, asbf_st_get_UpdateTextOnSelectProperty, asbf_st_get_PlaceholderTextProperty,
    asbf_st_get_HeaderProperty, asbf_st_get_AutoMaximizeSuggestionAreaProperty, asbf_st_get_TextBoxStyleProperty,
};

DEFINE_IINSPECTABLE( asbf_st2, IAutoSuggestBoxStatics2_local, struct asb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( asbf_st2, IAutoSuggestBoxStatics2_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, QueryIcon, FALSE )
static const IAutoSuggestBoxStatics2_localVtbl asbf_st2_vtbl =
{
    asbf_st2_QueryInterface, asbf_st2_AddRef, asbf_st2_Release, asbf_st2_GetIids, asbf_st2_GetRuntimeClassName, asbf_st2_GetTrustLevel,
    asbf_st2_get_QueryIconProperty,
};

DEFINE_IINSPECTABLE( asbf_st3, IAutoSuggestBoxStatics3_local, struct asb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( asbf_st3, IAutoSuggestBoxStatics3_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, LightDismissOverlayMode, FALSE )
static const IAutoSuggestBoxStatics3_localVtbl asbf_st3_vtbl =
{
    asbf_st3_QueryInterface, asbf_st3_AddRef, asbf_st3_Release, asbf_st3_GetIids, asbf_st3_GetRuntimeClassName, asbf_st3_GetTrustLevel,
    asbf_st3_get_LightDismissOverlayModeProperty,
};

DEFINE_IINSPECTABLE( asbf_st4, IAutoSuggestBoxStatics4_local, struct asb_factory, IActivationFactory_iface )
XAML_DEFINE_DP_GETTER( asbf_st4, IAutoSuggestBoxStatics4_local, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox, Description, FALSE )
static const IAutoSuggestBoxStatics4_localVtbl asbf_st4_vtbl =
{
    asbf_st4_QueryInterface, asbf_st4_AddRef, asbf_st4_Release, asbf_st4_GetIids, asbf_st4_GetRuntimeClassName, asbf_st4_GetTrustLevel,
    asbf_st4_get_DescriptionProperty,
};

static struct asb_factory asbf_inst =
{
    { &asbf_vtbl },
    { &asbf_st_vtbl },
    { &asbf_st2_vtbl },
    { &asbf_st3_vtbl },
    { &asbf_st4_vtbl },
};

static HRESULT WINAPI rebf_ActivateInstance( IActivationFactory *i, IInspectable **o )
{ struct xaml_control *c = calloc( 1, sizeof(*c) ); if (!c) return E_OUTOFMEMORY; xaml_control_init( c, XAML_CLASS_RICH_EDIT_BOX, L"Windows.UI.Xaml.Controls.RichEditBox", &xaml_control_hooks, NULL ); *o = (IInspectable *)&c->IControl_iface; return S_OK; }
static const IActivationFactoryVtbl rebf_vtbl = { text_simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rebf_ActivateInstance };
static IActivationFactory rebf_inst = { &rebf_vtbl };

/* ============================================================================
 * Text Controls Activation Factory Dispatcher
 * ============================================================================ */
HRESULT xaml_text_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    IActivationFactory *af = NULL;

    TRACE( "class %s\n", debugstr_w( class_name ) );

    if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_TextBlock ))           af = &tbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_RichTextBlock ))  af = &rtbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_TextBox ))        af = &tboxf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_PasswordBox ))    af = &pboxf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, RuntimeClass_Windows_UI_Xaml_Controls_AutoSuggestBox )) af = &asbf_inst.IActivationFactory_iface;
    else if (!wcscmp( class_name, L"Windows.UI.Xaml.Controls.RichEditBox" ))              af = &rebf_inst;

    if (!af) return CLASS_E_CLASSNOTAVAILABLE;
    return IActivationFactory_QueryInterface( af, riid, out );
}
