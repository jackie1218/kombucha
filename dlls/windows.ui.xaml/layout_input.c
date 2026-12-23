/* WinRT Windows.UI.Xaml Visual Tree Hit-Testing & Win32 Input Engine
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

#define XAML_MAX_TREE_DEPTH 64
#define XAML_PI 3.14159265358979323846

typedef __x_ABI_CWindows_CUI_CInput_CIPointerPoint xaml_pointer_point_iface;
typedef __x_ABI_CWindows_CUI_CInput_CIPointerPointVtbl xaml_pointer_point_vtbl;
typedef __x_ABI_CWindows_CUI_CInput_CIPointerPointProperties xaml_pointer_props_iface;
typedef __x_ABI_CWindows_CUI_CInput_CIPointerPointPropertiesVtbl xaml_pointer_props_vtbl;
typedef __x_ABI_CWindows_CUI_CInput_CPointerUpdateKind xaml_pointer_update_kind;
typedef __x_ABI_CWindows_CDevices_CInput_CIPointerDevice xaml_pointer_device_iface;
typedef __x_ABI_CWindows_CDevices_CInput_CPointerDeviceType xaml_pointer_device_type;
typedef __x_ABI_CWindows_CSystem_CVirtualKey xaml_virtual_key;
typedef __x_ABI_CWindows_CSystem_CVirtualKeyModifiers xaml_virtual_key_modifiers;
typedef __FIVector_1_Windows__CUI__CInput__CPointerPoint xaml_pointer_point_vec;
typedef __FIVector_1_Windows__CUI__CXaml__CUIElement xaml_uielement_vec;
typedef __x_ABI_CWindows_CUI_CXaml_CAutomation_CProvider_CIInvokeProvider xaml_invoke_provider_iface;

/* Cross-file declarations shared with render.c / buttons.c / items.c / flyout.c */
UINT32 xaml_visual_collect_children( struct xaml_uielement *elem, struct xaml_uielement **stack_buf,
                                     UINT32 stack_cap, struct xaml_uielement ***out_children );
void xaml_transform_compute_matrix( struct xaml_uielement *elem, FLOAT m[6] );
BOOL xaml_matrix_invert( const FLOAT m[6], FLOAT inv[6] );
Point xaml_matrix_transform_point( const FLOAT m[6], Point pt );
struct xaml_uielement *xaml_input_hit_test( struct xaml_uielement *root, Point window_pt, Point *out_local_pt );
BOOL xaml_input_handle_window_message( struct xaml_window *win, HWND hwnd, UINT msg,
                                       WPARAM wparam, LPARAM lparam, LRESULT *result );
void xaml_input_on_window_destroyed( struct xaml_window *win );
struct xaml_uielement *xaml_input_get_hovered_element( struct xaml_window *win );
struct xaml_uielement *xaml_input_get_pressed_element( struct xaml_window *win );
struct xaml_uielement *xaml_input_get_focused_element( struct xaml_window *win );

extern BOOL xaml_buttons_is_button_base( struct xaml_uielement *elem );
extern ClickMode xaml_buttons_get_click_mode( struct xaml_uielement *elem );
extern void xaml_buttons_set_pointer_over( struct xaml_uielement *elem, BOOL over );
extern void xaml_buttons_set_pressed( struct xaml_uielement *elem, BOOL pressed );
extern void xaml_buttons_invoke_click( struct xaml_uielement *elem );
extern BOOL xaml_buttons_handle_toggle_switch_click( struct xaml_uielement *elem );
extern BOOL xaml_buttons_handle_slider_pointer( struct xaml_uielement *elem, Point local_pt );
extern BOOL xaml_items_handle_click( struct xaml_uielement *hit );
extern BOOL xaml_popup_dismiss_light_dismiss( struct xaml_uielement *hit );
extern BOOL xaml_flyout_handle_menu_item_click( struct xaml_uielement *hit );

static BOOL element_has_pointer_routed_handlers( struct xaml_uielement *elem );

/* ============================================================================
 * 2D Affine Matrix Math (row-vector convention matching D2D1_MATRIX_3X2_F)
 *   x' = x*m[0] + y*m[2] + m[4]
 *   y' = x*m[1] + y*m[3] + m[5]
 * ============================================================================ */
static void mat_identity( FLOAT m[6] )
{
    m[0] = 1.0f; m[1] = 0.0f;
    m[2] = 0.0f; m[3] = 1.0f;
    m[4] = 0.0f; m[5] = 0.0f;
}

static void mat_multiply( FLOAT out[6], const FLOAT a[6], const FLOAT b[6] )
{
    FLOAT r[6];
    r[0] = a[0] * b[0] + a[1] * b[2];
    r[1] = a[0] * b[1] + a[1] * b[3];
    r[2] = a[2] * b[0] + a[3] * b[2];
    r[3] = a[2] * b[1] + a[3] * b[3];
    r[4] = a[4] * b[0] + a[5] * b[2] + b[4];
    r[5] = a[4] * b[1] + a[5] * b[3] + b[5];
    memcpy( out, r, sizeof(r) );
}

static void mat_translate( FLOAT m[6], FLOAT tx, FLOAT ty )
{
    FLOAT t[6];
    mat_identity( t );
    t[4] = tx;
    t[5] = ty;
    mat_multiply( m, m, t );
}

static void mat_scale( FLOAT m[6], FLOAT sx, FLOAT sy, FLOAT cx, FLOAT cy )
{
    FLOAT s[6];
    if (cx != 0.0f || cy != 0.0f) mat_translate( m, -cx, -cy );
    mat_identity( s );
    s[0] = sx;
    s[3] = sy;
    mat_multiply( m, m, s );
    if (cx != 0.0f || cy != 0.0f) mat_translate( m, cx, cy );
}

static void mat_rotate( FLOAT m[6], DOUBLE angle_deg, FLOAT cx, FLOAT cy )
{
    FLOAT r[6];
    DOUBLE rad = angle_deg * (XAML_PI / 180.0);
    FLOAT c = (FLOAT)cos( rad );
    FLOAT s = (FLOAT)sin( rad );
    if (cx != 0.0f || cy != 0.0f) mat_translate( m, -cx, -cy );
    r[0] = c;  r[1] = s;
    r[2] = -s; r[3] = c;
    r[4] = 0.0f; r[5] = 0.0f;
    mat_multiply( m, m, r );
    if (cx != 0.0f || cy != 0.0f) mat_translate( m, cx, cy );
}

static void mat_skew( FLOAT m[6], DOUBLE ax_deg, DOUBLE ay_deg, FLOAT cx, FLOAT cy )
{
    FLOAT k[6];
    FLOAT tx = (FLOAT)tan( ax_deg * (XAML_PI / 180.0) );
    FLOAT ty = (FLOAT)tan( ay_deg * (XAML_PI / 180.0) );
    if (cx != 0.0f || cy != 0.0f) mat_translate( m, -cx, -cy );
    k[0] = 1.0f; k[1] = ty;
    k[2] = tx;   k[3] = 1.0f;
    k[4] = 0.0f; k[5] = 0.0f;
    mat_multiply( m, m, k );
    if (cx != 0.0f || cy != 0.0f) mat_translate( m, cx, cy );
}

static void apply_winrt_transform( IInspectable *transform_obj, FLOAT m[6] )
{
    ITranslateTransform *tt = NULL;
    IScaleTransform *st = NULL;
    IRotateTransform *rt = NULL;
    ICompositeTransform *ct = NULL;
    IMatrixTransform *mt = NULL;

    if (!transform_obj) return;

    if (SUCCEEDED(IInspectable_QueryInterface( transform_obj, &IID_ITranslateTransform, (void **)&tt )) && tt)
    {
        DOUBLE x = 0.0, y = 0.0;
        ITranslateTransform_get_X( tt, &x );
        ITranslateTransform_get_Y( tt, &y );
        mat_translate( m, (FLOAT)x, (FLOAT)y );
        ITranslateTransform_Release( tt );
        return;
    }

    if (SUCCEEDED(IInspectable_QueryInterface( transform_obj, &IID_IScaleTransform, (void **)&st )) && st)
    {
        DOUBLE sx = 1.0, sy = 1.0, cx = 0.0, cy = 0.0;
        IScaleTransform_get_ScaleX( st, &sx );
        IScaleTransform_get_ScaleY( st, &sy );
        IScaleTransform_get_CenterX( st, &cx );
        IScaleTransform_get_CenterY( st, &cy );
        mat_scale( m, (FLOAT)sx, (FLOAT)sy, (FLOAT)cx, (FLOAT)cy );
        IScaleTransform_Release( st );
        return;
    }

    if (SUCCEEDED(IInspectable_QueryInterface( transform_obj, &IID_IRotateTransform, (void **)&rt )) && rt)
    {
        DOUBLE angle = 0.0, cx = 0.0, cy = 0.0;
        IRotateTransform_get_Angle( rt, &angle );
        IRotateTransform_get_CenterX( rt, &cx );
        IRotateTransform_get_CenterY( rt, &cy );
        mat_rotate( m, angle, (FLOAT)cx, (FLOAT)cy );
        IRotateTransform_Release( rt );
        return;
    }

    if (SUCCEEDED(IInspectable_QueryInterface( transform_obj, &IID_ICompositeTransform, (void **)&ct )) && ct)
    {
        DOUBLE cx = 0.0, cy = 0.0, sx = 1.0, sy = 1.0, skx = 0.0, sky = 0.0, rot = 0.0, tx = 0.0, ty = 0.0;
        ICompositeTransform_get_CenterX( ct, &cx );
        ICompositeTransform_get_CenterY( ct, &cy );
        ICompositeTransform_get_ScaleX( ct, &sx );
        ICompositeTransform_get_ScaleY( ct, &sy );
        ICompositeTransform_get_SkewX( ct, &skx );
        ICompositeTransform_get_SkewY( ct, &sky );
        ICompositeTransform_get_Rotation( ct, &rot );
        ICompositeTransform_get_TranslateX( ct, &tx );
        ICompositeTransform_get_TranslateY( ct, &ty );
        /* Standard XAML CompositeTransform order: Scale -> Skew -> Rotate -> Translate */
        if (sx != 1.0 || sy != 1.0) mat_scale( m, (FLOAT)sx, (FLOAT)sy, (FLOAT)cx, (FLOAT)cy );
        if (skx != 0.0 || sky != 0.0) mat_skew( m, skx, sky, (FLOAT)cx, (FLOAT)cy );
        if (rot != 0.0) mat_rotate( m, rot, (FLOAT)cx, (FLOAT)cy );
        if (tx != 0.0 || ty != 0.0) mat_translate( m, (FLOAT)tx, (FLOAT)ty );
        ICompositeTransform_Release( ct );
        return;
    }

    if (SUCCEEDED(IInspectable_QueryInterface( transform_obj, &IID_IMatrixTransform, (void **)&mt )) && mt)
    {
        Matrix xm;
        FLOAT gm[6];
        memset( &xm, 0, sizeof(xm) );
        xm.M11 = 1.0;
        xm.M22 = 1.0;
        if (SUCCEEDED(IMatrixTransform_get_Matrix( mt, &xm )))
        {
            gm[0] = (FLOAT)xm.M11; gm[1] = (FLOAT)xm.M12;
            gm[2] = (FLOAT)xm.M21; gm[3] = (FLOAT)xm.M22;
            gm[4] = (FLOAT)xm.OffsetX; gm[5] = (FLOAT)xm.OffsetY;
            mat_multiply( m, m, gm );
        }
        IMatrixTransform_Release( mt );
        return;
    }
}

void xaml_transform_compute_matrix( struct xaml_uielement *elem, FLOAT m[6] )
{
    FLOAT w, h;
    mat_identity( m );
    if (!elem) return;

    w = elem->final_rect.Width > 0.0f ? elem->final_rect.Width : elem->render_size.Width;
    h = elem->final_rect.Height > 0.0f ? elem->final_rect.Height : elem->render_size.Height;

    if (elem->render_transform)
    {
        FLOAT ox = elem->render_transform_origin.X * w;
        FLOAT oy = elem->render_transform_origin.Y * h;
        if (ox != 0.0f || oy != 0.0f) mat_translate( m, -ox, -oy );
        apply_winrt_transform( elem->render_transform, m );
        if (ox != 0.0f || oy != 0.0f) mat_translate( m, ox, oy );
    }

    if (elem->final_rect.X != 0.0f || elem->final_rect.Y != 0.0f)
        mat_translate( m, elem->final_rect.X, elem->final_rect.Y );
}

BOOL xaml_matrix_invert( const FLOAT m[6], FLOAT inv[6] )
{
    FLOAT det = m[0] * m[3] - m[1] * m[2];
    FLOAT inv_det;
    if (fabsf( det ) < 1e-6f) return FALSE;
    inv_det = 1.0f / det;
    inv[0] =  m[3] * inv_det;
    inv[1] = -m[1] * inv_det;
    inv[2] = -m[2] * inv_det;
    inv[3] =  m[0] * inv_det;
    inv[4] = -(m[4] * inv[0] + m[5] * inv[2]);
    inv[5] = -(m[4] * inv[1] + m[5] * inv[3]);
    return TRUE;
}

Point xaml_matrix_transform_point( const FLOAT m[6], Point pt )
{
    Point out;
    out.X = pt.X * m[0] + pt.Y * m[2] + m[4];
    out.Y = pt.X * m[1] + pt.Y * m[3] + m[5];
    return out;
}

/* ============================================================================
 * Shared Visual Child Enumeration (Hooks + Public WinRT Container Interfaces)
 * ============================================================================ */
struct child_collector
{
    struct xaml_uielement **items;
    UINT32 count;
    UINT32 cap;
    BOOL heap_owned;
};

static void collector_append_unique( struct child_collector *col, struct xaml_uielement *parent,
                                     struct xaml_uielement *child )
{
    UINT32 i;
    if (!child || child == parent) return;
    for (i = 0; i < col->count; i++)
        if (col->items[i] == child) return;

    if (col->count >= col->cap)
    {
        UINT32 new_cap = col->cap ? col->cap * 2 : 64;
        struct xaml_uielement **new_buf;
        if (col->heap_owned)
        {
            new_buf = realloc( col->items, new_cap * sizeof(*new_buf) );
            if (!new_buf) return;
        }
        else
        {
            new_buf = malloc( new_cap * sizeof(*new_buf) );
            if (!new_buf) return;
            if (col->count > 0)
                memcpy( new_buf, col->items, col->count * sizeof(*new_buf) );
            col->heap_owned = TRUE;
        }
        col->items = new_buf;
        col->cap = new_cap;
    }
    col->items[col->count++] = child;
}

static void collector_sort_zindex( struct child_collector *col )
{
    UINT32 i;
    BOOL need_sort = FALSE;

    if (col->count <= 1) return;
    for (i = 1; i < col->count; i++)
    {
        if (col->items[i]->canvas_zindex < col->items[i - 1]->canvas_zindex)
        {
            need_sort = TRUE;
            break;
        }
    }
    if (!need_sort) return;

    /* Stable insertion sort by Canvas.ZIndex ascending (lowest ZIndex drawn first / background) */
    for (i = 1; i < col->count; i++)
    {
        struct xaml_uielement *key = col->items[i];
        INT32 kz = key->canvas_zindex;
        UINT32 j = i;
        while (j > 0 && col->items[j - 1]->canvas_zindex > kz)
        {
            col->items[j] = col->items[j - 1];
            j--;
        }
        col->items[j] = key;
    }
}

UINT32 xaml_visual_collect_children( struct xaml_uielement *elem, struct xaml_uielement **stack_buf,
                                     UINT32 stack_cap, struct xaml_uielement ***out_children )
{
    const struct xaml_vtable_hooks *h;
    UINT32 (*get_count_fn)( struct xaml_uielement * ) = NULL;
    struct xaml_uielement *(*get_child_fn)( struct xaml_uielement *, UINT32 ) = NULL;
    struct child_collector col;
    UINT32 i;
    IInspectable *outer;

    if (out_children) *out_children = stack_buf;
    if (!elem || !stack_buf || !stack_cap || !out_children) return 0;
    /* In-tree Popup children are rendered and hit-tested exclusively via the open PopupRoot overlay pass */
    if (xaml_is_popup_element( elem )) return 0;

    col.items = stack_buf;
    col.count = 0;
    col.cap = stack_cap;
    col.heap_owned = FALSE;

    /* 1. Consult vtable hooks chain first */
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (!get_count_fn && h->get_children_count) get_count_fn = h->get_children_count;
        if (!get_child_fn && h->get_child) get_child_fn = h->get_child;
        if (get_count_fn && get_child_fn) break;
    }

    if (get_count_fn && get_child_fn)
    {
        UINT32 hook_cnt = get_count_fn( elem );
        for (i = 0; i < hook_cnt; i++)
            collector_append_unique( &col, elem, get_child_fn( elem, i ) );
    }
    else if (elem->children_count > 0 && elem->children)
    {
        for (i = 0; i < elem->children_count; i++)
            collector_append_unique( &col, elem, elem->children[i] );
    }

    if (col.count > 0)
    {
        collector_sort_zindex( &col );
        *out_children = col.items;
        return col.count;
    }

    /* 2. Fall back to public WinRT container interfaces */
    outer = elem->obj.outer;
    if (!outer) return 0;

    /* IPanel::Children */
    {
        IPanel *panel = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IPanel, (void **)&panel )) && panel)
        {
            xaml_uielement_vec *vec = NULL;
            if (SUCCEEDED(IPanel_get_Children( panel, &vec )) && vec)
            {
                UINT32 sz = 0;
                if (SUCCEEDED(__FIVector_1_Windows__CUI__CXaml__CUIElement_get_Size( vec, &sz )))
                {
                    for (i = 0; i < sz; i++)
                    {
                        IUIElement *child_ui = NULL;
                        if (SUCCEEDED(__FIVector_1_Windows__CUI__CXaml__CUIElement_GetAt( vec, i, &child_ui )) && child_ui)
                        {
                            struct xaml_uielement *ch = xaml_uielement_from_inspectable( (IInspectable *)child_ui );
                            collector_append_unique( &col, elem, ch );
                            IUIElement_Release( child_ui );
                        }
                    }
                }
                __FIVector_1_Windows__CUI__CXaml__CUIElement_Release( vec );
            }
            IPanel_Release( panel );
            if (col.count > 0) { collector_sort_zindex( &col ); *out_children = col.items; return col.count; }
        }
    }

    /* IBorder::Child */
    {
        IBorder *border = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IBorder, (void **)&border )) && border)
        {
            IUIElement *child_ui = NULL;
            if (SUCCEEDED(IBorder_get_Child( border, &child_ui )) && child_ui)
            {
                struct xaml_uielement *ch = xaml_uielement_from_inspectable( (IInspectable *)child_ui );
                collector_append_unique( &col, elem, ch );
                IUIElement_Release( child_ui );
            }
            IBorder_Release( border );
            if (col.count > 0) { *out_children = col.items; return col.count; }
        }
    }

    /* IViewbox::Child */
    {
        IViewbox *vbox = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IViewbox, (void **)&vbox )) && vbox)
        {
            IUIElement *child_ui = NULL;
            if (SUCCEEDED(IViewbox_get_Child( vbox, &child_ui )) && child_ui)
            {
                struct xaml_uielement *ch = xaml_uielement_from_inspectable( (IInspectable *)child_ui );
                collector_append_unique( &col, elem, ch );
                IUIElement_Release( child_ui );
            }
            IViewbox_Release( vbox );
            if (col.count > 0) { *out_children = col.items; return col.count; }
        }
    }

    /* IContentControl::Content (covers Button, ContentControl, Page, Frame, ScrollViewer, etc.) */
    {
        IContentControl *cc = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IContentControl, (void **)&cc )) && cc)
        {
            IInspectable *content = NULL;
            if (SUCCEEDED(IContentControl_get_Content( cc, &content )) && content)
            {
                struct xaml_uielement *ch = xaml_uielement_from_inspectable( content );
                collector_append_unique( &col, elem, ch );
                IInspectable_Release( content );
            }
            IContentControl_Release( cc );
            if (col.count > 0) { *out_children = col.items; return col.count; }
        }
    }

    /* IContentPresenter::Content */
    {
        IContentPresenter *cp = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IContentPresenter, (void **)&cp )) && cp)
        {
            IInspectable *content = NULL;
            if (SUCCEEDED(IContentPresenter_get_Content( cp, &content )) && content)
            {
                struct xaml_uielement *ch = xaml_uielement_from_inspectable( content );
                collector_append_unique( &col, elem, ch );
                IInspectable_Release( content );
            }
            IContentPresenter_Release( cp );
            if (col.count > 0) { *out_children = col.items; return col.count; }
        }
    }

    /* IUserControl::Content */
    {
        IUserControl *uc = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IUserControl, (void **)&uc )) && uc)
        {
            IUIElement *child_ui = NULL;
            if (SUCCEEDED(IUserControl_get_Content( uc, &child_ui )) && child_ui)
            {
                struct xaml_uielement *ch = xaml_uielement_from_inspectable( (IInspectable *)child_ui );
                collector_append_unique( &col, elem, ch );
                IUIElement_Release( child_ui );
            }
            IUserControl_Release( uc );
            if (col.count > 0) { *out_children = col.items; return col.count; }
        }
    }

    *out_children = col.items;
    return col.count;
}

/* ============================================================================
 * Recursive Reverse-Paint-Order Hit-Testing
 * ============================================================================ */
static BOOL element_get_clip_rect( struct xaml_uielement *elem, Rect *out_rect )
{
    IRectangleGeometry *rg = NULL;
    HRESULT hr;
    if (!elem || !elem->clip) return FALSE;
    if (FAILED(IInspectable_QueryInterface( elem->clip, &IID_IRectangleGeometry, (void **)&rg )) || !rg)
        return FALSE;
    hr = IRectangleGeometry_get_Rect( rg, out_rect );
    IRectangleGeometry_Release( rg );
    return SUCCEEDED(hr);
}

static BOOL point_in_rect( Point pt, FLOAT x, FLOAT y, FLOAT w, FLOAT h )
{
    return pt.X >= x && pt.Y >= y && pt.X <= x + w && pt.Y <= y + h;
}

static BOOL is_ellipse_hit( struct xaml_uielement *elem, Point pt, FLOAT w, FLOAT h )
{
    IEllipse *ell = NULL;
    FLOAT rx, ry, dx, dy;
    if (!elem->obj.outer) return TRUE;
    if (FAILED(IInspectable_QueryInterface( elem->obj.outer, &IID_IEllipse, (void **)&ell )) || !ell)
        return TRUE;
    IEllipse_Release( ell );
    rx = w * 0.5f;
    ry = h * 0.5f;
    if (rx <= 0.0f || ry <= 0.0f) return FALSE;
    dx = (pt.X - rx) / rx;
    dy = (pt.Y - ry) / ry;
    return (dx * dx + dy * dy) <= 1.0f;
}

static BOOL brush_is_set( IBrush *b )
{
    return b != NULL;
}

static BOOL thickness_is_nonzero( Thickness t )
{
    return t.Left > 0.0 || t.Top > 0.0 || t.Right > 0.0 || t.Bottom > 0.0;
}

static BOOL inspectable_is_nonempty_string( IInspectable *val )
{
    IPropertyValue *pv = NULL;
    PropertyType pt = PropertyType_Empty;
    HSTRING hs = NULL;
    BOOL ok = FALSE;
    if (!val) return FALSE;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )) && pv)
    {
        if (SUCCEEDED(IPropertyValue_get_Type( pv, &pt )) && pt == PropertyType_String &&
            SUCCEEDED(IPropertyValue_GetString( pv, &hs )) && hs)
        {
            if (WindowsGetStringLen( hs ) > 0) ok = TRUE;
            WindowsDeleteString( hs );
        }
        IPropertyValue_Release( pv );
    }
    return ok;
}

static BOOL element_can_hit_self( struct xaml_uielement *elem, BOOL for_wheel )
{
    IInspectable *outer;
    IBorder *border = NULL;
    IPanel *panel = NULL;
    IShape *shape = NULL;
    IContentPresenter *cp = NULL;
    IControl *ctrl = NULL;
    IScrollViewer *sv = NULL;
    IUnknown *unk = NULL;

    if (!elem || !elem->obj.outer) return FALSE;
    outer = elem->obj.outer;

    /* Interactive controls are always hit-testable on their own bounds */
    if (xaml_buttons_is_button_base( elem )) return TRUE;
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ITextBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IPasswordBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IAutoSuggestBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ISelectorItem, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IComboBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ISlider, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IToggleSwitch, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IMenuFlyoutItem, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IScrollBar, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IThumb, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }

    /* Leaf visual elements that render content directly */
    {
        ITextBlock *tb = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_ITextBlock, (void **)&tb )) && tb)
        {
            HSTRING txt = NULL;
            BOOL hit = FALSE;
            if (SUCCEEDED(ITextBlock_get_Text( tb, &txt )) && txt)
            {
                UINT32 len = 0;
                WindowsGetStringRawBuffer( txt, &len );
                if (len > 0) hit = TRUE;
                WindowsDeleteString( txt );
            }
            if (!hit)
            {
                __FIVector_1_Windows__CUI__CXaml__CDocuments__CInline *inlines = NULL;
                if (SUCCEEDED(ITextBlock_get_Inlines( tb, &inlines )) && inlines)
                {
                    UINT32 sz = 0;
                    if (SUCCEEDED(__FIVector_1_Windows__CUI__CXaml__CDocuments__CInline_get_Size( inlines, &sz )) && sz > 0)
                        hit = TRUE;
                    __FIVector_1_Windows__CUI__CXaml__CDocuments__CInline_Release( inlines );
                }
            }
            ITextBlock_Release( tb );
            return hit || element_has_pointer_routed_handlers( elem );
        }
    }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IRichTextBlock, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IImage, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IIconElement, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }

    /* Panel (Grid, StackPanel, Canvas, RelativePanel, etc.): hit self only when Background != NULL */
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IPanel, (void **)&panel )) && panel)
    {
        IBrush *bg = NULL;
        BOOL hit = FALSE;
        IPanel_get_Background( panel, &bg );
        IPanel_Release( panel );
        hit = brush_is_set( bg );
        if (bg) IBrush_Release( bg );
        return hit;
    }

    /* Border: hit self only when Background != NULL or visible BorderBrush */
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IBorder, (void **)&border )) && border)
    {
        IBrush *bg = NULL, *bb = NULL;
        Thickness bt = { 0 };
        BOOL hit = FALSE;
        IBorder_get_Background( border, &bg );
        IBorder_get_BorderBrush( border, &bb );
        IBorder_get_BorderThickness( border, &bt );
        IBorder_Release( border );
        hit = brush_is_set( bg ) || (brush_is_set( bb ) && thickness_is_nonzero( bt ));
        if (bg) IBrush_Release( bg );
        if (bb) IBrush_Release( bb );
        return hit;
    }

    /* Shape (Rectangle, Ellipse, Path, etc.): hit self only when Fill or Stroke is set */
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IShape, (void **)&shape )) && shape)
    {
        IBrush *fill = NULL, *stroke = NULL;
        DOUBLE st_w = 0.0;
        BOOL hit = FALSE;
        IShape_get_Fill( shape, &fill );
        IShape_get_Stroke( shape, &stroke );
        IShape_get_StrokeThickness( shape, &st_w );
        IShape_Release( shape );
        hit = brush_is_set( fill ) || (brush_is_set( stroke ) && st_w > 0.0);
        if (fill) IBrush_Release( fill );
        if (stroke) IBrush_Release( stroke );
        return hit;
    }

    /* ContentPresenter: hit self when chrome or direct string content is present */
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IContentPresenter, (void **)&cp )) && cp)
    {
        IBrush *bg = NULL, *bb = NULL;
        Thickness bt = { 0 };
        IInspectable *content = NULL;
        BOOL hit = FALSE;
        xaml_content_presenter_get_box_chrome( elem, &bg, &bb, &bt, NULL, NULL, NULL, NULL );
        IContentPresenter_get_Content( cp, &content );
        IContentPresenter_Release( cp );
        hit = brush_is_set( bg ) || (brush_is_set( bb ) && thickness_is_nonzero( bt )) ||
              inspectable_is_nonempty_string( content );
        if (bg) IBrush_Release( bg );
        if (bb) IBrush_Release( bb );
        if (content) IInspectable_Release( content );
        return hit;
    }

    /* ScrollViewer: always catch wheel hits; for pointer hits, require Background or wheel */
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IScrollViewer, (void **)&sv )) && sv)
    {
        IScrollViewer_Release( sv );
        if (for_wheel) return TRUE;
    }

    /* Other Control / ContentControl (e.g. NavigationViewItem, custom controls):
     * hit self if Background/BorderBrush is set, direct string content, or explicit pointer handlers */
    if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IControl, (void **)&ctrl )) && ctrl)
    {
        IBrush *bg = NULL, *bb = NULL;
        Thickness bt = { 0 };
        BOOL hit = FALSE;
        IControl_get_Background( ctrl, &bg );
        IControl_get_BorderBrush( ctrl, &bb );
        IControl_get_BorderThickness( ctrl, &bt );
        IControl_Release( ctrl );
        hit = brush_is_set( bg ) || (brush_is_set( bb ) && thickness_is_nonzero( bt ));
        if (bg) IBrush_Release( bg );
        if (bb) IBrush_Release( bb );
        if (!hit)
        {
            IContentControl *cc = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( outer, &IID_IContentControl, (void **)&cc )) && cc)
            {
                IInspectable *content = NULL;
                IContentControl_get_Content( cc, &content );
                IContentControl_Release( cc );
                if (inspectable_is_nonempty_string( content )) hit = TRUE;
                if (content) IInspectable_Release( content );
            }
        }
        return hit;
    }

    /* Composition child_visual (e.g. Spotlight hero VisualSurfaceControl) */
    if (elem->child_visual) return TRUE;

    return FALSE;
}

static BOOL is_popup_host_control( struct xaml_uielement *elem )
{
    if (!elem) return FALSE;
    if (elem->obj.runtime_class_name &&
        !wcscmp( elem->obj.runtime_class_name, RuntimeClass_Windows_UI_Xaml_Controls_Primitives_Popup ))
        return TRUE;
    /* WinUI 2.x TeachingTip derives from ContentControl and displays its content ONLY in an open Popup;
     * it must never intercept pointer hits inline in the main visual tree. */
    if (elem->obj.outer && elem->obj.outer != &elem->obj.inner_inspectable)
    {
        HSTRING rcn = NULL;
        BOOL is_tt = FALSE;
        if (SUCCEEDED(IInspectable_GetRuntimeClassName( elem->obj.outer, &rcn )) && rcn)
        {
            const WCHAR *s = WindowsGetStringRawBuffer( rcn, NULL );
            if (s && (!wcscmp( s, L"Microsoft.UI.Xaml.Controls.TeachingTip" ) ||
                      !wcscmp( s, L"Windows.UI.Xaml.Controls.ToolTip" )))
                is_tt = TRUE;
            WindowsDeleteString( rcn );
        }
        if (is_tt) return TRUE;
    }
    return FALSE;
}

static struct xaml_uielement *hit_test_recursive( struct xaml_uielement *elem, Point parent_pt,
                                                  UINT32 depth, Point *out_local_pt, BOOL for_wheel )
{
    FLOAT mat[6], inv[6];
    Point local_pt, child_pt;
    Rect clip_rc;
    FLOAT w, h;
    const struct xaml_vtable_hooks *hooks;
    struct xaml_uielement *stack_children[64];
    UINT32 count, i;
    IScrollViewer *sv = NULL;

    if (!elem || depth >= XAML_MAX_TREE_DEPTH) return NULL;
    if (is_popup_host_control( elem )) return NULL;
    if (elem->visibility == Visibility_Collapsed) return NULL;
    if (!elem->is_hit_test_visible) return NULL;

    xaml_transform_compute_matrix( elem, mat );
    if (!xaml_matrix_invert( mat, inv )) return NULL;
    local_pt = xaml_matrix_transform_point( inv, parent_pt );

    /* Respect Clip RectangleGeometry */
    if (element_get_clip_rect( elem, &clip_rc ))
    {
        if (!point_in_rect( local_pt, clip_rc.X, clip_rc.Y, clip_rc.Width, clip_rc.Height ))
            return NULL;
    }

    w = elem->final_rect.Width > 0.0f ? elem->final_rect.Width : elem->render_size.Width;
    h = elem->final_rect.Height > 0.0f ? elem->final_rect.Height : elem->render_size.Height;

    /* Check custom hit_test hook if implemented */
    for (hooks = elem->obj.hooks; hooks; hooks = hooks->base)
    {
        if (hooks->hit_test)
        {
            struct xaml_uielement *custom_hit = NULL;
            if (hooks->hit_test( elem, local_pt, &custom_hit ))
            {
                if (out_local_pt) *out_local_pt = local_pt;
                return custom_hit ? custom_hit : elem;
            }
            break;
        }
    }

    /* Adjust child point for ScrollViewer scroll offset and clip to viewport */
    child_pt = local_pt;
    if (elem->obj.outer &&
        SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
    {
        DOUBLE hoff = 0.0, voff = 0.0;
        IScrollViewer_get_HorizontalOffset( sv, &hoff );
        IScrollViewer_get_VerticalOffset( sv, &voff );
        IScrollViewer_Release( sv );
        if (w > 0.0f && h > 0.0f && !point_in_rect( local_pt, 0.0f, 0.0f, w, h ))
            return NULL;
        child_pt.X += (FLOAT)hoff;
        child_pt.Y += (FLOAT)voff;
    }

    /* Test children in reverse paint order (top-most first) */
    {
        struct xaml_uielement **children = stack_children;
        count = xaml_visual_collect_children( elem, stack_children, ARRAY_SIZE( stack_children ), &children );
        for (i = count; i > 0; i--)
        {
            struct xaml_uielement *hit = hit_test_recursive( children[i - 1], child_pt, depth + 1, out_local_pt, for_wheel );
            if (hit)
            {
                if (children != stack_children) free( children );
                return hit;
            }
        }
        if (children != stack_children) free( children );
    }

    /* Test self against arranged bounds only if element is self-hit-testable */
    if (w > 0.0f && h > 0.0f && point_in_rect( local_pt, 0.0f, 0.0f, w, h ))
    {
        if (element_can_hit_self( elem, for_wheel ) && is_ellipse_hit( elem, local_pt, w, h ))
        {
            if (out_local_pt) *out_local_pt = local_pt;
            return elem;
        }
    }

    return NULL;
}

static struct xaml_uielement *hit_test_window( struct xaml_uielement *root, Point window_pt,
                                               Point *out_local_pt, BOOL for_wheel )
{
    /* 1. Hit-test open Popups in reverse order (top-most Popup overlay first) */
    struct xaml_uielement *pop_children[32];
    DOUBLE pop_hx[32], pop_vy[32];
    UINT32 pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );
    UINT32 pi;

    for (pi = pop_n; pi > 0; pi--)
    {
        Point pop_pt;
        struct xaml_uielement *hit;
        pop_pt.X = window_pt.X - (FLOAT)pop_hx[pi - 1];
        pop_pt.Y = window_pt.Y - (FLOAT)pop_vy[pi - 1];
        hit = hit_test_recursive( pop_children[pi - 1], pop_pt, 0, out_local_pt, for_wheel );
        if (hit) return hit;
    }

    /* 2. Hit-test main visual tree */
    if (!root) return NULL;
    return hit_test_recursive( root, window_pt, 0, out_local_pt, for_wheel );
}

struct xaml_uielement *xaml_input_hit_test( struct xaml_uielement *root, Point window_pt, Point *out_local_pt )
{
    return hit_test_window( root, window_pt, out_local_pt, FALSE );
}

/* Compute element-local point from window point by walking parent chain */
static Point window_point_to_element( struct xaml_uielement *elem, Point win_pt )
{
    struct xaml_uielement *chain[XAML_MAX_TREE_DEPTH];
    struct xaml_uielement *pop_children[32];
    DOUBLE pop_hx[32], pop_vy[32];
    UINT32 count = 0, pop_n, pi;
    struct xaml_uielement *cur = elem;
    Point pt = win_pt;

    pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );

    while (cur && count < XAML_MAX_TREE_DEPTH)
    {
        BOOL is_popup_root = FALSE;
        chain[count++] = cur;
        for (pi = 0; pi < pop_n; pi++)
        {
            if (cur == pop_children[pi])
            {
                pt.X -= (FLOAT)pop_hx[pi];
                pt.Y -= (FLOAT)pop_vy[pi];
                is_popup_root = TRUE;
                break;
            }
        }
        if (is_popup_root) break;
        cur = cur->parent;
    }

    while (count > 0)
    {
        FLOAT mat[6], inv[6];
        cur = chain[--count];
        xaml_transform_compute_matrix( cur, mat );
        if (xaml_matrix_invert( mat, inv ))
            pt = xaml_matrix_transform_point( inv, pt );
        if (count > 0 && cur->obj.outer)
        {
            IScrollViewer *sv = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
            {
                DOUBLE hoff = 0.0, voff = 0.0;
                IScrollViewer_get_HorizontalOffset( sv, &hoff );
                IScrollViewer_get_VerticalOffset( sv, &voff );
                IScrollViewer_Release( sv );
                pt.X += (FLOAT)hoff;
                pt.Y += (FLOAT)voff;
            }
        }
    }
    return pt;
}

/* ============================================================================
 * Lightweight WinRT Input Event Args Implementations
 * ============================================================================ */

/* --- RoutedEventArgs (GotFocus / LostFocus) --- */
struct input_routed_args
{
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
};

static inline struct input_routed_args *ira_from_iface( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_routed_args, IRoutedEventArgs_iface ); }

static HRESULT WINAPI ira_QI( IRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_routed_args *impl = ira_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IRoutedEventArgs ))
    {
        *o = &impl->IRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ira_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ira_from_iface( i )->ref ); }
static ULONG WINAPI ira_Release( IRoutedEventArgs *i )
{
    struct input_routed_args *impl = ira_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->original_source) IInspectable_Release( impl->original_source );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ira_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ira_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n )
{
    const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_RoutedEventArgs;
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI ira_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ira_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{
    struct input_routed_args *impl = ira_from_iface( i );
    if (!v) return E_POINTER;
    *v = impl->original_source;
    if (*v) IInspectable_AddRef( *v );
    return S_OK;
}
static const IRoutedEventArgsVtbl ira_vtbl =
{
    ira_QI, ira_AddRef, ira_Release, ira_GetIids, ira_GetRuntimeClassName, ira_GetTrustLevel,
    ira_get_OriginalSource,
};

static IRoutedEventArgs *create_input_routed_args( IInspectable *src )
{
    struct input_routed_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IRoutedEventArgs_iface.lpVtbl = &ira_vtbl;
    a->ref = 1;
    a->original_source = src;
    if (src) IInspectable_AddRef( src );
    return &a->IRoutedEventArgs_iface;
}

/* --- Pointer --- */
struct input_pointer
{
    IPointer IPointer_iface;
    LONG ref;
    UINT32 pointer_id;
    boolean is_in_contact;
};

static inline struct input_pointer *ip_from_iface( IPointer *i )
{ return CONTAINING_RECORD( i, struct input_pointer, IPointer_iface ); }

static HRESULT WINAPI ip_QI( IPointer *i, REFIID r, void **o )
{
    struct input_pointer *impl = ip_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IPointer ))
    {
        *o = &impl->IPointer_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ip_AddRef( IPointer *i ) { return InterlockedIncrement( &ip_from_iface( i )->ref ); }
static ULONG WINAPI ip_Release( IPointer *i )
{
    struct input_pointer *impl = ip_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI ip_GetIids( IPointer *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ip_GetRuntimeClassName( IPointer *i, HSTRING *n )
{
    const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_Input_Pointer;
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI ip_GetTrustLevel( IPointer *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ip_get_PointerId( IPointer *i, UINT32 *v ) { *v = ip_from_iface( i )->pointer_id; return S_OK; }
static HRESULT WINAPI ip_get_PointerDeviceType( IPointer *i, xaml_pointer_device_type *v ) { *v = PointerDeviceType_Mouse; return S_OK; }
static HRESULT WINAPI ip_get_IsInContact( IPointer *i, boolean *v ) { *v = ip_from_iface( i )->is_in_contact; return S_OK; }
static HRESULT WINAPI ip_get_IsInRange( IPointer *i, boolean *v ) { *v = TRUE; return S_OK; }
static const IPointerVtbl ip_vtbl =
{
    ip_QI, ip_AddRef, ip_Release, ip_GetIids, ip_GetRuntimeClassName, ip_GetTrustLevel,
    ip_get_PointerId, ip_get_PointerDeviceType, ip_get_IsInContact, ip_get_IsInRange,
};

/* --- PointerPoint + PointerPointProperties --- */
struct input_pointer_point
{
    xaml_pointer_point_iface IPointerPoint_iface;
    xaml_pointer_props_iface IPointerPointProperties_iface;
    LONG ref;
    Point position;
    UINT32 pointer_id;
    UINT32 frame_id;
    UINT64 timestamp;
    boolean in_contact;
    boolean left_down;
    boolean right_down;
    boolean middle_down;
    INT32 wheel_delta;
    xaml_pointer_update_kind update_kind;
};

static inline struct input_pointer_point *ipp_from_pt( xaml_pointer_point_iface *i )
{ return CONTAINING_RECORD( i, struct input_pointer_point, IPointerPoint_iface ); }
static inline struct input_pointer_point *ipp_from_props( xaml_pointer_props_iface *i )
{ return CONTAINING_RECORD( i, struct input_pointer_point, IPointerPointProperties_iface ); }

static HRESULT WINAPI ipp_QI( xaml_pointer_point_iface *i, REFIID r, void **o )
{
    struct input_pointer_point *impl = ipp_from_pt( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID___x_ABI_CWindows_CUI_CInput_CIPointerPoint ))
    {
        *o = &impl->IPointerPoint_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID___x_ABI_CWindows_CUI_CInput_CIPointerPointProperties ))
    {
        *o = &impl->IPointerPointProperties_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ipp_AddRef( xaml_pointer_point_iface *i ) { return InterlockedIncrement( &ipp_from_pt( i )->ref ); }
static ULONG WINAPI ipp_Release( xaml_pointer_point_iface *i )
{
    struct input_pointer_point *impl = ipp_from_pt( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) free( impl );
    return ref;
}
static HRESULT WINAPI ipp_GetIids( xaml_pointer_point_iface *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ipp_GetRuntimeClassName( xaml_pointer_point_iface *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Input.PointerPoint", 29, n ); }
static HRESULT WINAPI ipp_GetTrustLevel( xaml_pointer_point_iface *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
/* --- PointerDevice (Mouse singleton) --- */
static HRESULT WINAPI ipd_QI( xaml_pointer_device_iface *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID___x_ABI_CWindows_CDevices_CInput_CIPointerDevice ))
    { *o = i; return S_OK; }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ipd_AddRef( xaml_pointer_device_iface *i ) { return 2; }
static ULONG WINAPI ipd_Release( xaml_pointer_device_iface *i ) { return 1; }
static HRESULT WINAPI ipd_GetIids( xaml_pointer_device_iface *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ipd_GetRuntimeClassName( xaml_pointer_device_iface *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Devices.Input.PointerDevice", 35, n ); }
static HRESULT WINAPI ipd_GetTrustLevel( xaml_pointer_device_iface *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ipd_get_PointerDeviceType( xaml_pointer_device_iface *i, xaml_pointer_device_type *v )
{ if (!v) return E_POINTER; *v = PointerDeviceType_Mouse; return S_OK; }
static HRESULT WINAPI ipd_get_IsIntegrated( xaml_pointer_device_iface *i, boolean *v )
{ if (!v) return E_POINTER; *v = FALSE; return S_OK; }
static HRESULT WINAPI ipd_get_MaxContacts( xaml_pointer_device_iface *i, UINT32 *v )
{ if (!v) return E_POINTER; *v = 1; return S_OK; }
static HRESULT WINAPI ipd_get_PhysicalDeviceRect( xaml_pointer_device_iface *i, Rect *v )
{ if (!v) return E_POINTER; v->X = 0; v->Y = 0; v->Width = 1920; v->Height = 1080; return S_OK; }
static HRESULT WINAPI ipd_get_ScreenRect( xaml_pointer_device_iface *i, Rect *v )
{ if (!v) return E_POINTER; v->X = 0; v->Y = 0; v->Width = 1920; v->Height = 1080; return S_OK; }
static HRESULT WINAPI ipd_get_SupportedUsages( xaml_pointer_device_iface *i, __FIVectorView_1_PointerDeviceUsage **v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const __x_ABI_CWindows_CDevices_CInput_CIPointerDeviceVtbl g_ipd_vtbl =
{
    ipd_QI, ipd_AddRef, ipd_Release, ipd_GetIids, ipd_GetRuntimeClassName, ipd_GetTrustLevel,
    ipd_get_PointerDeviceType, ipd_get_IsIntegrated, ipd_get_MaxContacts,
    ipd_get_PhysicalDeviceRect, ipd_get_ScreenRect, ipd_get_SupportedUsages,
};
static xaml_pointer_device_iface g_mouse_pointer_device = { &g_ipd_vtbl };

static HRESULT WINAPI ipp_get_PointerDevice( xaml_pointer_point_iface *i, xaml_pointer_device_iface **v )
{
    if (!v) return E_POINTER;
    *v = &g_mouse_pointer_device;
    return S_OK;
}
static HRESULT WINAPI ipp_get_Position( xaml_pointer_point_iface *i, Point *v ) { *v = ipp_from_pt( i )->position; return S_OK; }
static HRESULT WINAPI ipp_get_RawPosition( xaml_pointer_point_iface *i, Point *v ) { *v = ipp_from_pt( i )->position; return S_OK; }
static HRESULT WINAPI ipp_get_PointerId( xaml_pointer_point_iface *i, UINT32 *v ) { *v = ipp_from_pt( i )->pointer_id; return S_OK; }
static HRESULT WINAPI ipp_get_FrameId( xaml_pointer_point_iface *i, UINT32 *v ) { *v = ipp_from_pt( i )->frame_id; return S_OK; }
static HRESULT WINAPI ipp_get_Timestamp( xaml_pointer_point_iface *i, UINT64 *v ) { *v = ipp_from_pt( i )->timestamp; return S_OK; }
static HRESULT WINAPI ipp_get_IsInContact( xaml_pointer_point_iface *i, boolean *v ) { *v = ipp_from_pt( i )->in_contact; return S_OK; }
static HRESULT WINAPI ipp_get_Properties( xaml_pointer_point_iface *i, xaml_pointer_props_iface **v )
{
    struct input_pointer_point *impl = ipp_from_pt( i );
    *v = &impl->IPointerPointProperties_iface;
    InterlockedIncrement( &impl->ref );
    return S_OK;
}
static const xaml_pointer_point_vtbl ipp_vtbl =
{
    ipp_QI, ipp_AddRef, ipp_Release, ipp_GetIids, ipp_GetRuntimeClassName, ipp_GetTrustLevel,
    ipp_get_PointerDevice, ipp_get_Position, ipp_get_RawPosition, ipp_get_PointerId,
    ipp_get_FrameId, ipp_get_Timestamp, ipp_get_IsInContact, ipp_get_Properties,
};

static HRESULT WINAPI ippp_QI( xaml_pointer_props_iface *i, REFIID r, void **o )
{ return ipp_QI( &ipp_from_props( i )->IPointerPoint_iface, r, o ); }
static ULONG WINAPI ippp_AddRef( xaml_pointer_props_iface *i ) { return InterlockedIncrement( &ipp_from_props( i )->ref ); }
static ULONG WINAPI ippp_Release( xaml_pointer_props_iface *i ) { return ipp_Release( &ipp_from_props( i )->IPointerPoint_iface ); }
static HRESULT WINAPI ippp_GetIids( xaml_pointer_props_iface *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ippp_GetRuntimeClassName( xaml_pointer_props_iface *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Input.PointerPointProperties", 39, n ); }
static HRESULT WINAPI ippp_GetTrustLevel( xaml_pointer_props_iface *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ippp_get_Pressure( xaml_pointer_props_iface *i, FLOAT *v ) { *v = 0.5f; return S_OK; }
static HRESULT WINAPI ippp_get_IsInverted( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_IsEraser( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_Orientation( xaml_pointer_props_iface *i, FLOAT *v ) { *v = 0.0f; return S_OK; }
static HRESULT WINAPI ippp_get_XTilt( xaml_pointer_props_iface *i, FLOAT *v ) { *v = 0.0f; return S_OK; }
static HRESULT WINAPI ippp_get_YTilt( xaml_pointer_props_iface *i, FLOAT *v ) { *v = 0.0f; return S_OK; }
static HRESULT WINAPI ippp_get_Twist( xaml_pointer_props_iface *i, FLOAT *v ) { *v = 0.0f; return S_OK; }
static HRESULT WINAPI ippp_get_ContactRect( xaml_pointer_props_iface *i, Rect *v )
{
    struct input_pointer_point *impl = ipp_from_props( i );
    v->X = impl->position.X; v->Y = impl->position.Y; v->Width = 1.0f; v->Height = 1.0f;
    return S_OK;
}
static HRESULT WINAPI ippp_get_ContactRectRaw( xaml_pointer_props_iface *i, Rect *v ) { return ippp_get_ContactRect( i, v ); }
static HRESULT WINAPI ippp_get_TouchConfidence( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_IsLeftButtonPressed( xaml_pointer_props_iface *i, boolean *v ) { *v = ipp_from_props( i )->left_down; return S_OK; }
static HRESULT WINAPI ippp_get_IsRightButtonPressed( xaml_pointer_props_iface *i, boolean *v ) { *v = ipp_from_props( i )->right_down; return S_OK; }
static HRESULT WINAPI ippp_get_IsMiddleButtonPressed( xaml_pointer_props_iface *i, boolean *v ) { *v = ipp_from_props( i )->middle_down; return S_OK; }
static HRESULT WINAPI ippp_get_MouseWheelDelta( xaml_pointer_props_iface *i, INT32 *v ) { *v = ipp_from_props( i )->wheel_delta; return S_OK; }
static HRESULT WINAPI ippp_get_IsHorizontalMouseWheel( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_IsPrimary( xaml_pointer_props_iface *i, boolean *v ) { *v = TRUE; return S_OK; }
static HRESULT WINAPI ippp_get_IsInRange( xaml_pointer_props_iface *i, boolean *v ) { *v = TRUE; return S_OK; }
static HRESULT WINAPI ippp_get_IsCanceled( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_IsBarrelButtonPressed( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_IsXButton1Pressed( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_IsXButton2Pressed( xaml_pointer_props_iface *i, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_get_PointerUpdateKind( xaml_pointer_props_iface *i, xaml_pointer_update_kind *v ) { *v = ipp_from_props( i )->update_kind; return S_OK; }
static HRESULT WINAPI ippp_HasUsage( xaml_pointer_props_iface *i, UINT32 page, UINT32 id, boolean *v ) { *v = FALSE; return S_OK; }
static HRESULT WINAPI ippp_GetUsageValue( xaml_pointer_props_iface *i, UINT32 page, UINT32 id, INT32 *v ) { *v = 0; return S_OK; }
static const xaml_pointer_props_vtbl ippp_vtbl =
{
    ippp_QI, ippp_AddRef, ippp_Release, ippp_GetIids, ippp_GetRuntimeClassName, ippp_GetTrustLevel,
    ippp_get_Pressure, ippp_get_IsInverted, ippp_get_IsEraser, ippp_get_Orientation,
    ippp_get_XTilt, ippp_get_YTilt, ippp_get_Twist, ippp_get_ContactRect, ippp_get_ContactRectRaw,
    ippp_get_TouchConfidence, ippp_get_IsLeftButtonPressed, ippp_get_IsRightButtonPressed,
    ippp_get_IsMiddleButtonPressed, ippp_get_MouseWheelDelta, ippp_get_IsHorizontalMouseWheel,
    ippp_get_IsPrimary, ippp_get_IsInRange, ippp_get_IsCanceled, ippp_get_IsBarrelButtonPressed,
    ippp_get_IsXButton1Pressed, ippp_get_IsXButton2Pressed, ippp_get_PointerUpdateKind,
    ippp_HasUsage, ippp_GetUsageValue,
};

/* --- PointerRoutedEventArgs --- */
struct input_pointer_args
{
    IPointerRoutedEventArgs IPointerRoutedEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
    Point window_pt;
    xaml_virtual_key_modifiers modifiers;
    boolean handled;
    boolean in_contact;
    boolean left_down;
    boolean right_down;
    boolean middle_down;
    INT32 wheel_delta;
    UINT32 frame_id;
    xaml_pointer_update_kind update_kind;
};

static inline struct input_pointer_args *ipa_from_iface( IPointerRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_pointer_args, IPointerRoutedEventArgs_iface ); }
static inline struct input_pointer_args *ipa_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_pointer_args, IRoutedEventArgs_iface ); }

static HRESULT WINAPI ipa_QI( IPointerRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_pointer_args *impl = ipa_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IPointerRoutedEventArgs ))
    {
        *o = &impl->IPointerRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    {
        *o = &impl->IRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ipa_AddRef( IPointerRoutedEventArgs *i ) { return InterlockedIncrement( &ipa_from_iface( i )->ref ); }
static ULONG WINAPI ipa_Release( IPointerRoutedEventArgs *i )
{
    struct input_pointer_args *impl = ipa_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->original_source) IInspectable_Release( impl->original_source );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ipa_GetIids( IPointerRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ipa_GetRuntimeClassName( IPointerRoutedEventArgs *i, HSTRING *n )
{
    const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_Input_PointerRoutedEventArgs;
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI ipa_GetTrustLevel( IPointerRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ipa_get_Pointer( IPointerRoutedEventArgs *i, IPointer **v )
{
    struct input_pointer_args *impl = ipa_from_iface( i );
    struct input_pointer *p;
    if (!v) return E_POINTER;
    p = calloc( 1, sizeof(*p) );
    if (!p) return E_OUTOFMEMORY;
    p->IPointer_iface.lpVtbl = &ip_vtbl;
    p->ref = 1;
    p->pointer_id = 1;
    p->is_in_contact = impl->in_contact;
    *v = &p->IPointer_iface;
    return S_OK;
}
static HRESULT WINAPI ipa_get_KeyModifiers( IPointerRoutedEventArgs *i, xaml_virtual_key_modifiers *v )
{ *v = ipa_from_iface( i )->modifiers; return S_OK; }
static HRESULT WINAPI ipa_get_Handled( IPointerRoutedEventArgs *i, boolean *v )
{ *v = ipa_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI ipa_put_Handled( IPointerRoutedEventArgs *i, boolean v )
{ ipa_from_iface( i )->handled = v; return S_OK; }
static HRESULT WINAPI ipa_GetCurrentPoint( IPointerRoutedEventArgs *i, IUIElement *relative_to, xaml_pointer_point_iface **res )
{
    struct input_pointer_args *impl = ipa_from_iface( i );
    struct input_pointer_point *pp;
    Point pos = impl->window_pt;

    if (!res) return E_POINTER;
    if (relative_to)
    {
        struct xaml_uielement *rel_ui = xaml_uielement_from_inspectable( (IInspectable *)relative_to );
        if (rel_ui) pos = window_point_to_element( rel_ui, impl->window_pt );
    }

    pp = calloc( 1, sizeof(*pp) );
    if (!pp) return E_OUTOFMEMORY;
    pp->IPointerPoint_iface.lpVtbl = &ipp_vtbl;
    pp->IPointerPointProperties_iface.lpVtbl = &ippp_vtbl;
    pp->ref = 1;
    pp->position = pos;
    pp->pointer_id = 1;
    pp->frame_id = impl->frame_id;
    pp->timestamp = GetTickCount64() * 1000;
    pp->in_contact = impl->in_contact;
    pp->left_down = impl->left_down;
    pp->right_down = impl->right_down;
    pp->middle_down = impl->middle_down;
    pp->wheel_delta = impl->wheel_delta;
    pp->update_kind = impl->update_kind;
    *res = &pp->IPointerPoint_iface;
    return S_OK;
}
static HRESULT WINAPI ipa_GetIntermediatePoints( IPointerRoutedEventArgs *i, IUIElement *relative_to, xaml_pointer_point_vec **res )
{
    if (!res) return E_POINTER;
    *res = NULL;
    return S_OK;
}
static const IPointerRoutedEventArgsVtbl ipa_vtbl =
{
    ipa_QI, ipa_AddRef, ipa_Release, ipa_GetIids, ipa_GetRuntimeClassName, ipa_GetTrustLevel,
    ipa_get_Pointer, ipa_get_KeyModifiers, ipa_get_Handled, ipa_put_Handled,
    ipa_GetCurrentPoint, ipa_GetIntermediatePoints,
};

static HRESULT WINAPI ipa_routed_QI( IRoutedEventArgs *i, REFIID r, void **o )
{ return ipa_QI( &ipa_from_routed( i )->IPointerRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI ipa_routed_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ipa_from_routed( i )->ref ); }
static ULONG WINAPI ipa_routed_Release( IRoutedEventArgs *i ) { return ipa_Release( &ipa_from_routed( i )->IPointerRoutedEventArgs_iface ); }
static HRESULT WINAPI ipa_routed_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ipa_routed_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n )
{ return ipa_GetRuntimeClassName( &ipa_from_routed( i )->IPointerRoutedEventArgs_iface, n ); }
static HRESULT WINAPI ipa_routed_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ipa_routed_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{
    struct input_pointer_args *impl = ipa_from_routed( i );
    if (!v) return E_POINTER;
    *v = impl->original_source;
    if (*v) IInspectable_AddRef( *v );
    return S_OK;
}
static const IRoutedEventArgsVtbl ipa_routed_vtbl =
{
    ipa_routed_QI, ipa_routed_AddRef, ipa_routed_Release,
    ipa_routed_GetIids, ipa_routed_GetRuntimeClassName, ipa_routed_GetTrustLevel,
    ipa_routed_get_OriginalSource,
};

/* --- TappedRoutedEventArgs --- */
struct input_tapped_args
{
    ITappedRoutedEventArgs ITappedRoutedEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
    Point window_pt;
    boolean handled;
};

static inline struct input_tapped_args *ita_from_iface( ITappedRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_tapped_args, ITappedRoutedEventArgs_iface ); }
static inline struct input_tapped_args *ita_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_tapped_args, IRoutedEventArgs_iface ); }

static HRESULT WINAPI ita_QI( ITappedRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_tapped_args *impl = ita_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ITappedRoutedEventArgs ))
    {
        *o = &impl->ITappedRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    {
        *o = &impl->IRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ita_AddRef( ITappedRoutedEventArgs *i ) { return InterlockedIncrement( &ita_from_iface( i )->ref ); }
static ULONG WINAPI ita_Release( ITappedRoutedEventArgs *i )
{
    struct input_tapped_args *impl = ita_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->original_source) IInspectable_Release( impl->original_source );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ita_GetIids( ITappedRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ita_GetRuntimeClassName( ITappedRoutedEventArgs *i, HSTRING *n )
{
    const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_Input_TappedRoutedEventArgs;
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI ita_GetTrustLevel( ITappedRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ita_get_PointerDeviceType( ITappedRoutedEventArgs *i, xaml_pointer_device_type *v )
{ *v = PointerDeviceType_Mouse; return S_OK; }
static HRESULT WINAPI ita_get_Handled( ITappedRoutedEventArgs *i, boolean *v ) { *v = ita_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI ita_put_Handled( ITappedRoutedEventArgs *i, boolean v ) { ita_from_iface( i )->handled = v; return S_OK; }
static HRESULT WINAPI ita_GetPosition( ITappedRoutedEventArgs *i, IUIElement *relative_to, Point *res )
{
    struct input_tapped_args *impl = ita_from_iface( i );
    if (!res) return E_POINTER;
    if (relative_to)
    {
        struct xaml_uielement *rel_ui = xaml_uielement_from_inspectable( (IInspectable *)relative_to );
        if (rel_ui) { *res = window_point_to_element( rel_ui, impl->window_pt ); return S_OK; }
    }
    *res = impl->window_pt;
    return S_OK;
}
static const ITappedRoutedEventArgsVtbl ita_vtbl =
{
    ita_QI, ita_AddRef, ita_Release, ita_GetIids, ita_GetRuntimeClassName, ita_GetTrustLevel,
    ita_get_PointerDeviceType, ita_get_Handled, ita_put_Handled, ita_GetPosition,
};

static HRESULT WINAPI ita_routed_QI( IRoutedEventArgs *i, REFIID r, void **o )
{ return ita_QI( &ita_from_routed( i )->ITappedRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI ita_routed_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ita_from_routed( i )->ref ); }
static ULONG WINAPI ita_routed_Release( IRoutedEventArgs *i ) { return ita_Release( &ita_from_routed( i )->ITappedRoutedEventArgs_iface ); }
static HRESULT WINAPI ita_routed_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ita_routed_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n )
{ return ita_GetRuntimeClassName( &ita_from_routed( i )->ITappedRoutedEventArgs_iface, n ); }
static HRESULT WINAPI ita_routed_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ita_routed_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{
    struct input_tapped_args *impl = ita_from_routed( i );
    if (!v) return E_POINTER;
    *v = impl->original_source;
    if (*v) IInspectable_AddRef( *v );
    return S_OK;
}
static const IRoutedEventArgsVtbl ita_routed_vtbl =
{
    ita_routed_QI, ita_routed_AddRef, ita_routed_Release,
    ita_routed_GetIids, ita_routed_GetRuntimeClassName, ita_routed_GetTrustLevel,
    ita_routed_get_OriginalSource,
};

/* --- KeyRoutedEventArgs --- */
struct input_key_args
{
    IKeyRoutedEventArgs IKeyRoutedEventArgs_iface;
    IKeyRoutedEventArgs2 IKeyRoutedEventArgs2_iface;
    IKeyRoutedEventArgs3 IKeyRoutedEventArgs3_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
    xaml_virtual_key key;
    CorePhysicalKeyStatus status;
    boolean handled;
};

static inline struct input_key_args *ika_from_iface( IKeyRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_key_args, IKeyRoutedEventArgs_iface ); }
static inline struct input_key_args *ika_from_iface2( IKeyRoutedEventArgs2 *i )
{ return CONTAINING_RECORD( i, struct input_key_args, IKeyRoutedEventArgs2_iface ); }
static inline struct input_key_args *ika_from_iface3( IKeyRoutedEventArgs3 *i )
{ return CONTAINING_RECORD( i, struct input_key_args, IKeyRoutedEventArgs3_iface ); }
static inline struct input_key_args *ika_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_key_args, IRoutedEventArgs_iface ); }

static HRESULT WINAPI ika_QI( IKeyRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_key_args *impl = ika_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IKeyRoutedEventArgs ))
    {
        *o = &impl->IKeyRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IKeyRoutedEventArgs2 ))
    {
        *o = &impl->IKeyRoutedEventArgs2_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IKeyRoutedEventArgs3 ))
    {
        *o = &impl->IKeyRoutedEventArgs3_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    {
        *o = &impl->IRoutedEventArgs_iface;
        InterlockedIncrement( &impl->ref );
        return S_OK;
    }
    *o = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI ika_AddRef( IKeyRoutedEventArgs *i ) { return InterlockedIncrement( &ika_from_iface( i )->ref ); }
static ULONG WINAPI ika_Release( IKeyRoutedEventArgs *i )
{
    struct input_key_args *impl = ika_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->original_source) IInspectable_Release( impl->original_source );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ika_GetIids( IKeyRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ika_GetRuntimeClassName( IKeyRoutedEventArgs *i, HSTRING *n )
{
    const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_Input_KeyRoutedEventArgs;
    return WindowsCreateString( cls, wcslen( cls ), n );
}
static HRESULT WINAPI ika_GetTrustLevel( IKeyRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ika_get_Key( IKeyRoutedEventArgs *i, xaml_virtual_key *v ) { *v = ika_from_iface( i )->key; return S_OK; }
static HRESULT WINAPI ika_get_KeyStatus( IKeyRoutedEventArgs *i, CorePhysicalKeyStatus *v ) { *v = ika_from_iface( i )->status; return S_OK; }
static HRESULT WINAPI ika_get_Handled( IKeyRoutedEventArgs *i, boolean *v ) { *v = ika_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI ika_put_Handled( IKeyRoutedEventArgs *i, boolean v ) { ika_from_iface( i )->handled = v; return S_OK; }
static const IKeyRoutedEventArgsVtbl ika_vtbl =
{
    ika_QI, ika_AddRef, ika_Release, ika_GetIids, ika_GetRuntimeClassName, ika_GetTrustLevel,
    ika_get_Key, ika_get_KeyStatus, ika_get_Handled, ika_put_Handled,
};

static HRESULT WINAPI ika2_QI( IKeyRoutedEventArgs2 *i, REFIID r, void **o )
{ return ika_QI( &ika_from_iface2( i )->IKeyRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI ika2_AddRef( IKeyRoutedEventArgs2 *i ) { return InterlockedIncrement( &ika_from_iface2( i )->ref ); }
static ULONG WINAPI ika2_Release( IKeyRoutedEventArgs2 *i ) { return ika_Release( &ika_from_iface2( i )->IKeyRoutedEventArgs_iface ); }
static HRESULT WINAPI ika2_GetIids( IKeyRoutedEventArgs2 *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ika2_GetRuntimeClassName( IKeyRoutedEventArgs2 *i, HSTRING *n )
{ return ika_GetRuntimeClassName( &ika_from_iface2( i )->IKeyRoutedEventArgs_iface, n ); }
static HRESULT WINAPI ika2_GetTrustLevel( IKeyRoutedEventArgs2 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ika2_get_OriginalKey( IKeyRoutedEventArgs2 *i, xaml_virtual_key *v )
{ if (!v) return E_POINTER; *v = ika_from_iface2( i )->key; return S_OK; }
static const IKeyRoutedEventArgs2Vtbl ika2_vtbl =
{
    ika2_QI, ika2_AddRef, ika2_Release, ika2_GetIids, ika2_GetRuntimeClassName, ika2_GetTrustLevel,
    ika2_get_OriginalKey,
};

static HRESULT WINAPI ika3_QI( IKeyRoutedEventArgs3 *i, REFIID r, void **o )
{ return ika_QI( &ika_from_iface3( i )->IKeyRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI ika3_AddRef( IKeyRoutedEventArgs3 *i ) { return InterlockedIncrement( &ika_from_iface3( i )->ref ); }
static ULONG WINAPI ika3_Release( IKeyRoutedEventArgs3 *i ) { return ika_Release( &ika_from_iface3( i )->IKeyRoutedEventArgs_iface ); }
static HRESULT WINAPI ika3_GetIids( IKeyRoutedEventArgs3 *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ika3_GetRuntimeClassName( IKeyRoutedEventArgs3 *i, HSTRING *n )
{ return ika_GetRuntimeClassName( &ika_from_iface3( i )->IKeyRoutedEventArgs_iface, n ); }
static HRESULT WINAPI ika3_GetTrustLevel( IKeyRoutedEventArgs3 *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ika3_get_DeviceId( IKeyRoutedEventArgs3 *i, HSTRING *v )
{ if (!v) return E_POINTER; *v = NULL; return S_OK; }
static const IKeyRoutedEventArgs3Vtbl ika3_vtbl =
{
    ika3_QI, ika3_AddRef, ika3_Release, ika3_GetIids, ika3_GetRuntimeClassName, ika3_GetTrustLevel,
    ika3_get_DeviceId,
};

static HRESULT WINAPI ika_routed_QI( IRoutedEventArgs *i, REFIID r, void **o )
{ return ika_QI( &ika_from_routed( i )->IKeyRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI ika_routed_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ika_from_routed( i )->ref ); }
static ULONG WINAPI ika_routed_Release( IRoutedEventArgs *i ) { return ika_Release( &ika_from_routed( i )->IKeyRoutedEventArgs_iface ); }
static HRESULT WINAPI ika_routed_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ika_routed_GetRuntimeClassName( IRoutedEventArgs *i, HSTRING *n )
{ return ika_GetRuntimeClassName( &ika_from_routed( i )->IKeyRoutedEventArgs_iface, n ); }
static HRESULT WINAPI ika_routed_GetTrustLevel( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ika_routed_get_OriginalSource( IRoutedEventArgs *i, IInspectable **v )
{
    struct input_key_args *impl = ika_from_routed( i );
    if (!v) return E_POINTER;
    *v = impl->original_source;
    if (*v) IInspectable_AddRef( *v );
    return S_OK;
}
static const IRoutedEventArgsVtbl ika_routed_vtbl =
{
    ika_routed_QI, ika_routed_AddRef, ika_routed_Release,
    ika_routed_GetIids, ika_routed_GetRuntimeClassName, ika_routed_GetTrustLevel,
    ika_routed_get_OriginalSource,
};

/* --- DoubleTappedRoutedEventArgs & RightTappedRoutedEventArgs --- */
struct input_dbl_tapped_args
{
    IDoubleTappedRoutedEventArgs IDoubleTappedRoutedEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
    Point window_pt;
    boolean handled;
};
static inline struct input_dbl_tapped_args *idta_from_iface( IDoubleTappedRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_dbl_tapped_args, IDoubleTappedRoutedEventArgs_iface ); }
static inline struct input_dbl_tapped_args *idta_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_dbl_tapped_args, IRoutedEventArgs_iface ); }
static HRESULT WINAPI idta_QI( IDoubleTappedRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_dbl_tapped_args *impl = idta_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IDoubleTappedRoutedEventArgs ))
    { *o = &impl->IDoubleTappedRoutedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &impl->IRoutedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI idta_AddRef( IDoubleTappedRoutedEventArgs *i ) { return InterlockedIncrement( &idta_from_iface( i )->ref ); }
static ULONG WINAPI idta_Release( IDoubleTappedRoutedEventArgs *i )
{
    struct input_dbl_tapped_args *impl = idta_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->original_source) IInspectable_Release( impl->original_source ); free( impl ); }
    return ref;
}
static HRESULT WINAPI idta_GetIids( IDoubleTappedRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI idta_GetRCN( IDoubleTappedRoutedEventArgs *i, HSTRING *n )
{ const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_Input_DoubleTappedRoutedEventArgs; return WindowsCreateString( cls, wcslen( cls ), n ); }
static HRESULT WINAPI idta_GetTrust( IDoubleTappedRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI idta_get_DeviceType( IDoubleTappedRoutedEventArgs *i, xaml_pointer_device_type *v ) { *v = PointerDeviceType_Mouse; return S_OK; }
static HRESULT WINAPI idta_get_Handled( IDoubleTappedRoutedEventArgs *i, boolean *v ) { *v = idta_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI idta_put_Handled( IDoubleTappedRoutedEventArgs *i, boolean v ) { idta_from_iface( i )->handled = v; return S_OK; }
static HRESULT WINAPI idta_GetPosition( IDoubleTappedRoutedEventArgs *i, IUIElement *rel, Point *res )
{
    struct input_dbl_tapped_args *impl = idta_from_iface( i );
    if (!res) return E_POINTER;
    if (rel) { struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)rel ); if (u) { *res = window_point_to_element( u, impl->window_pt ); return S_OK; } }
    *res = impl->window_pt;
    return S_OK;
}
static const IDoubleTappedRoutedEventArgsVtbl idta_vtbl =
{ idta_QI, idta_AddRef, idta_Release, idta_GetIids, idta_GetRCN, idta_GetTrust, idta_get_DeviceType, idta_get_Handled, idta_put_Handled, idta_GetPosition };
static HRESULT WINAPI idta_r_QI( IRoutedEventArgs *i, REFIID r, void **o ) { return idta_QI( &idta_from_routed( i )->IDoubleTappedRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI idta_r_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &idta_from_routed( i )->ref ); }
static ULONG WINAPI idta_r_Release( IRoutedEventArgs *i ) { return idta_Release( &idta_from_routed( i )->IDoubleTappedRoutedEventArgs_iface ); }
static HRESULT WINAPI idta_r_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI idta_r_GetRCN( IRoutedEventArgs *i, HSTRING *n ) { return idta_GetRCN( &idta_from_routed( i )->IDoubleTappedRoutedEventArgs_iface, n ); }
static HRESULT WINAPI idta_r_GetTrust( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI idta_r_get_OrigSrc( IRoutedEventArgs *i, IInspectable **v )
{ struct input_dbl_tapped_args *impl = idta_from_routed( i ); if (!v) return E_POINTER; *v = impl->original_source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IRoutedEventArgsVtbl idta_r_vtbl =
{ idta_r_QI, idta_r_AddRef, idta_r_Release, idta_r_GetIids, idta_r_GetRCN, idta_r_GetTrust, idta_r_get_OrigSrc };

struct input_right_tapped_args
{
    IRightTappedRoutedEventArgs IRightTappedRoutedEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
    Point window_pt;
    boolean handled;
};
static inline struct input_right_tapped_args *irta_from_iface( IRightTappedRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_right_tapped_args, IRightTappedRoutedEventArgs_iface ); }
static inline struct input_right_tapped_args *irta_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_right_tapped_args, IRoutedEventArgs_iface ); }
static HRESULT WINAPI irta_QI( IRightTappedRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_right_tapped_args *impl = irta_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IRightTappedRoutedEventArgs ))
    { *o = &impl->IRightTappedRoutedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &impl->IRoutedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI irta_AddRef( IRightTappedRoutedEventArgs *i ) { return InterlockedIncrement( &irta_from_iface( i )->ref ); }
static ULONG WINAPI irta_Release( IRightTappedRoutedEventArgs *i )
{
    struct input_right_tapped_args *impl = irta_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->original_source) IInspectable_Release( impl->original_source ); free( impl ); }
    return ref;
}
static HRESULT WINAPI irta_GetIids( IRightTappedRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI irta_GetRCN( IRightTappedRoutedEventArgs *i, HSTRING *n )
{ const WCHAR *cls = RuntimeClass_Windows_UI_Xaml_Input_RightTappedRoutedEventArgs; return WindowsCreateString( cls, wcslen( cls ), n ); }
static HRESULT WINAPI irta_GetTrust( IRightTappedRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI irta_get_DeviceType( IRightTappedRoutedEventArgs *i, xaml_pointer_device_type *v ) { *v = PointerDeviceType_Mouse; return S_OK; }
static HRESULT WINAPI irta_get_Handled( IRightTappedRoutedEventArgs *i, boolean *v ) { *v = irta_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI irta_put_Handled( IRightTappedRoutedEventArgs *i, boolean v ) { irta_from_iface( i )->handled = v; return S_OK; }
static HRESULT WINAPI irta_GetPosition( IRightTappedRoutedEventArgs *i, IUIElement *rel, Point *res )
{
    struct input_right_tapped_args *impl = irta_from_iface( i );
    if (!res) return E_POINTER;
    if (rel) { struct xaml_uielement *u = xaml_uielement_from_inspectable( (IInspectable *)rel ); if (u) { *res = window_point_to_element( u, impl->window_pt ); return S_OK; } }
    *res = impl->window_pt;
    return S_OK;
}
static const IRightTappedRoutedEventArgsVtbl irta_vtbl =
{ irta_QI, irta_AddRef, irta_Release, irta_GetIids, irta_GetRCN, irta_GetTrust, irta_get_DeviceType, irta_get_Handled, irta_put_Handled, irta_GetPosition };
static HRESULT WINAPI irta_r_QI( IRoutedEventArgs *i, REFIID r, void **o ) { return irta_QI( &irta_from_routed( i )->IRightTappedRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI irta_r_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &irta_from_routed( i )->ref ); }
static ULONG WINAPI irta_r_Release( IRoutedEventArgs *i ) { return irta_Release( &irta_from_routed( i )->IRightTappedRoutedEventArgs_iface ); }
static HRESULT WINAPI irta_r_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI irta_r_GetRCN( IRoutedEventArgs *i, HSTRING *n ) { return irta_GetRCN( &irta_from_routed( i )->IRightTappedRoutedEventArgs_iface, n ); }
static HRESULT WINAPI irta_r_GetTrust( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI irta_r_get_OrigSrc( IRoutedEventArgs *i, IInspectable **v )
{ struct input_right_tapped_args *impl = irta_from_routed( i ); if (!v) return E_POINTER; *v = impl->original_source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IRoutedEventArgsVtbl irta_r_vtbl =
{ irta_r_QI, irta_r_AddRef, irta_r_Release, irta_r_GetIids, irta_r_GetRCN, irta_r_GetTrust, irta_r_get_OrigSrc };

/* --- CharacterReceivedRoutedEventArgs --- */
static const GUID IID_ICharacterReceivedRoutedEventArgs_winmd =
    { 0x7849fd82, 0x48e4, 0x444d, { 0x94, 0x19, 0x93, 0xab, 0x88, 0x92, 0xc1, 0x07 } };

struct input_char_args
{
    ICharacterReceivedRoutedEventArgs ICharacterReceivedRoutedEventArgs_iface;
    IRoutedEventArgs IRoutedEventArgs_iface;
    LONG ref;
    IInspectable *original_source;
    WCHAR ch;
    CorePhysicalKeyStatus status;
    boolean handled;
};
static inline struct input_char_args *ica_ch_from_iface( ICharacterReceivedRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_char_args, ICharacterReceivedRoutedEventArgs_iface ); }
static inline struct input_char_args *ica_ch_from_routed( IRoutedEventArgs *i )
{ return CONTAINING_RECORD( i, struct input_char_args, IRoutedEventArgs_iface ); }
static HRESULT WINAPI ica_ch_QI( ICharacterReceivedRoutedEventArgs *i, REFIID r, void **o )
{
    struct input_char_args *impl = ica_ch_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ICharacterReceivedRoutedEventArgs ) ||
        IsEqualGUID( r, &IID_ICharacterReceivedRoutedEventArgs_winmd ))
    { *o = &impl->ICharacterReceivedRoutedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IRoutedEventArgs ))
    { *o = &impl->IRoutedEventArgs_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ica_ch_AddRef( ICharacterReceivedRoutedEventArgs *i ) { return InterlockedIncrement( &ica_ch_from_iface( i )->ref ); }
static ULONG WINAPI ica_ch_Release( ICharacterReceivedRoutedEventArgs *i )
{
    struct input_char_args *impl = ica_ch_from_iface( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref) { if (impl->original_source) IInspectable_Release( impl->original_source ); free( impl ); }
    return ref;
}
static HRESULT WINAPI ica_ch_GetIids( ICharacterReceivedRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ica_ch_GetRCN( ICharacterReceivedRoutedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Xaml.Input.CharacterReceivedRoutedEventArgs", 54, n ); }
static HRESULT WINAPI ica_ch_GetTrust( ICharacterReceivedRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ica_ch_get_Character( ICharacterReceivedRoutedEventArgs *i, WCHAR *v ) { *v = ica_ch_from_iface( i )->ch; return S_OK; }
static HRESULT WINAPI ica_ch_get_KeyStatus( ICharacterReceivedRoutedEventArgs *i, CorePhysicalKeyStatus *v ) { *v = ica_ch_from_iface( i )->status; return S_OK; }
static HRESULT WINAPI ica_ch_get_Handled( ICharacterReceivedRoutedEventArgs *i, boolean *v ) { *v = ica_ch_from_iface( i )->handled; return S_OK; }
static HRESULT WINAPI ica_ch_put_Handled( ICharacterReceivedRoutedEventArgs *i, boolean v ) { ica_ch_from_iface( i )->handled = v; return S_OK; }
static const ICharacterReceivedRoutedEventArgsVtbl ica_ch_vtbl =
{ ica_ch_QI, ica_ch_AddRef, ica_ch_Release, ica_ch_GetIids, ica_ch_GetRCN, ica_ch_GetTrust, ica_ch_get_Character, ica_ch_get_KeyStatus, ica_ch_get_Handled, ica_ch_put_Handled };
static HRESULT WINAPI ica_ch_r_QI( IRoutedEventArgs *i, REFIID r, void **o ) { return ica_ch_QI( &ica_ch_from_routed( i )->ICharacterReceivedRoutedEventArgs_iface, r, o ); }
static ULONG WINAPI ica_ch_r_AddRef( IRoutedEventArgs *i ) { return InterlockedIncrement( &ica_ch_from_routed( i )->ref ); }
static ULONG WINAPI ica_ch_r_Release( IRoutedEventArgs *i ) { return ica_ch_Release( &ica_ch_from_routed( i )->ICharacterReceivedRoutedEventArgs_iface ); }
static HRESULT WINAPI ica_ch_r_GetIids( IRoutedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ica_ch_r_GetRCN( IRoutedEventArgs *i, HSTRING *n ) { return ica_ch_GetRCN( &ica_ch_from_routed( i )->ICharacterReceivedRoutedEventArgs_iface, n ); }
static HRESULT WINAPI ica_ch_r_GetTrust( IRoutedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ica_ch_r_get_OrigSrc( IRoutedEventArgs *i, IInspectable **v )
{ struct input_char_args *impl = ica_ch_from_routed( i ); if (!v) return E_POINTER; *v = impl->original_source; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static const IRoutedEventArgsVtbl ica_ch_r_vtbl =
{ ica_ch_r_QI, ica_ch_r_AddRef, ica_ch_r_Release, ica_ch_r_GetIids, ica_ch_r_GetRCN, ica_ch_r_GetTrust, ica_ch_r_get_OrigSrc };

/* ============================================================================
 * Per-Window Input State, IRoutedEvent Singletons & UIElement::AddHandler Store
 * ============================================================================ */
struct xaml_window_input_state
{
    struct list entry;
    struct xaml_window *win;
    struct xaml_uielement *hovered;
    struct xaml_uielement *pressed;
    struct xaml_uielement *focused;
    struct xaml_uielement *captured;
    Point last_mouse_pt;
    Point down_pt;
    boolean left_down;
    boolean right_down;
    boolean middle_down;
    UINT32 frame_id;
};

struct xaml_routed_event_obj
{
    IRoutedEvent IRoutedEvent_iface;
    enum xaml_routed_event_id id;
};

struct xaml_routed_handler_node
{
    struct list entry;
    struct xaml_uielement *elem;
    enum xaml_routed_event_id id;
    IInspectable *raw_key;
    IUnknown *delegate;
    boolean handled_too;
};

static INIT_ONCE g_input_cs_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_input_cs;
static struct list g_input_states = LIST_INIT( g_input_states );
static struct list g_routed_handlers = LIST_INIT( g_routed_handlers );

static BOOL CALLBACK init_input_cs_cb( INIT_ONCE *once, void *param, void **ctx )
{
    InitializeCriticalSection( &g_input_cs );
    return TRUE;
}

static void lock_input_states( void )
{
    InitOnceExecuteOnce( &g_input_cs_once, init_input_cs_cb, NULL, NULL );
    EnterCriticalSection( &g_input_cs );
}

static void unlock_input_states( void )
{
    LeaveCriticalSection( &g_input_cs );
}

/* --- IRoutedEvent static singletons --- */
static inline struct xaml_routed_event_obj *re_from_iface( IRoutedEvent *i )
{ return CONTAINING_RECORD( i, struct xaml_routed_event_obj, IRoutedEvent_iface ); }

static HRESULT WINAPI re_QI( IRoutedEvent *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IRoutedEvent ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI re_AddRef( IRoutedEvent *i ) { return 2; }
static ULONG WINAPI re_Release( IRoutedEvent *i ) { return 1; }
static HRESULT WINAPI re_GetIids( IRoutedEvent *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI re_GetRCN( IRoutedEvent *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_RoutedEvent, wcslen( RuntimeClass_Windows_UI_Xaml_RoutedEvent ), n ); }
static HRESULT WINAPI re_GetTrust( IRoutedEvent *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IRoutedEventVtbl g_routed_event_vtbl =
{ re_QI, re_AddRef, re_Release, re_GetIids, re_GetRCN, re_GetTrust };

static struct xaml_routed_event_obj g_routed_events[XAML_RE_COUNT];

HRESULT xaml_input_get_routed_event( enum xaml_routed_event_id id, IRoutedEvent **out )
{
    if (!out) return E_POINTER;
    if (id <= 0 || id >= XAML_RE_COUNT)
    {
        *out = NULL;
        return E_INVALIDARG;
    }
    if (!g_routed_events[id].IRoutedEvent_iface.lpVtbl)
    {
        g_routed_events[id].IRoutedEvent_iface.lpVtbl = &g_routed_event_vtbl;
        g_routed_events[id].id = id;
    }
    *out = &g_routed_events[id].IRoutedEvent_iface;
    return S_OK;
}

static enum xaml_routed_event_id routed_event_id_from_iface( IRoutedEvent *ev )
{
    if (!ev || ev->lpVtbl != &g_routed_event_vtbl) return (enum xaml_routed_event_id)0;
    return re_from_iface( ev )->id;
}

/* WinRT IReference<Delegate> PIIDs (both delegate({...}) and plain {...} encodings) for C++/WinRT box_value() */
static const GUID IID_IReference_PointerEventHandler_del =
    { 0xe33644c8, 0xe0e0, 0x5645, { 0x87, 0x22, 0x60, 0x06, 0x6c, 0x85, 0x87, 0x3c } };
static const GUID IID_IReference_PointerEventHandler_plain =
    { 0x34de1275, 0x0aa0, 0x54ef, { 0xb5, 0x5a, 0xa2, 0xb5, 0x98, 0x68, 0x5f, 0xcb } };
static const GUID IID_IReference_TappedEventHandler_del =
    { 0x163727cf, 0xaf03, 0x5ada, { 0xb9, 0x79, 0xd7, 0x59, 0xcc, 0x10, 0x60, 0x5f } };
static const GUID IID_IReference_TappedEventHandler_plain =
    { 0xdb16dd8e, 0xc0c4, 0x5b9c, { 0xbe, 0x23, 0xa2, 0xc2, 0x12, 0xbd, 0x7a, 0xc5 } };
static const GUID IID_IReference_DoubleTappedEventHandler_del =
    { 0xe840ab2f, 0x8f5b, 0x5c18, { 0xa4, 0xa1, 0x4b, 0x31, 0x45, 0xf9, 0xfa, 0x1c } };
static const GUID IID_IReference_DoubleTappedEventHandler_plain =
    { 0xc66aa3a5, 0xe823, 0x55ea, { 0x88, 0x6c, 0x11, 0x76, 0x0a, 0x92, 0xf9, 0x45 } };
static const GUID IID_IReference_RightTappedEventHandler_del =
    { 0x67f9e5c8, 0xa3bc, 0x5539, { 0xa5, 0x02, 0xc0, 0xbd, 0xbe, 0xd2, 0xc6, 0x19 } };
static const GUID IID_IReference_RightTappedEventHandler_plain =
    { 0xd2b9c18d, 0xd97b, 0x5cb0, { 0xa4, 0x79, 0x16, 0xaa, 0xf4, 0xb8, 0x4d, 0x33 } };
static const GUID IID_IReference_HoldingEventHandler_del =
    { 0xac96ded7, 0x0d64, 0x5d69, { 0xab, 0x7a, 0x25, 0x74, 0xb0, 0x27, 0x35, 0xb9 } };
static const GUID IID_IReference_HoldingEventHandler_plain =
    { 0xd9c0d74d, 0xddc4, 0x5f5d, { 0xbe, 0xb2, 0xcd, 0x7f, 0x3b, 0x7c, 0xee, 0xa9 } };
static const GUID IID_IReference_KeyEventHandler_del =
    { 0xff367e4a, 0xc6c1, 0x52e6, { 0xac, 0x88, 0xef, 0xcb, 0x55, 0x14, 0x17, 0x03 } };
static const GUID IID_IReference_KeyEventHandler_plain =
    { 0x5cf1101b, 0xfd6a, 0x51d5, { 0xb2, 0x7b, 0x4f, 0x7c, 0x85, 0x5a, 0xcd, 0x7c } };
static const GUID IID_IReference_RoutedEventHandler_del =
    { 0x5b610631, 0xed8b, 0x56e5, { 0xb7, 0x6c, 0x7d, 0x15, 0x10, 0x1a, 0xcd, 0x7d } };
static const GUID IID_IReference_RoutedEventHandler_plain =
    { 0xc3696acb, 0xb7da, 0x5187, { 0xbc, 0x85, 0xfc, 0x78, 0xe1, 0xed, 0x27, 0x29 } };

static BOOL try_unbox_iref_delegate( IInspectable *boxed, const GUID *iref_iid, const GUID *del_iid, IUnknown **out )
{
    void *iref = NULL;
    IUnknown *val = NULL;
    HRESULT hr;

    if (!boxed || !iref_iid || !out) return FALSE;
    if (FAILED(IInspectable_QueryInterface( boxed, iref_iid, &iref )) || !iref) return FALSE;
    /* IReference<T>::get_Value is vtable slot 6 */
    hr = ((HRESULT (STDMETHODCALLTYPE *)(void *, IUnknown **))(*(void ***)iref)[6])( iref, &val );
    IUnknown_Release( (IUnknown *)iref );
    if (FAILED(hr) || !val) return FALSE;

    if (del_iid)
    {
        IUnknown *typed = NULL;
        if (SUCCEEDED(IUnknown_QueryInterface( val, del_iid, (void **)&typed )) && typed)
        {
            IUnknown_Release( val );
            *out = typed;
            return TRUE;
        }
        /* Accept val as-is if already a direct delegate pointer */
    }
    *out = val;
    return TRUE;
}

static BOOL unwrap_routed_handler( enum xaml_routed_event_id id, IInspectable *handler, IUnknown **out )
{
    const GUID *del_iid = NULL, *iref_del = NULL, *iref_plain = NULL;
    IUnknown *typed = NULL;

    if (!handler || !out) return FALSE;
    *out = NULL;

    switch (id)
    {
    case XAML_RE_POINTER_ENTERED:
    case XAML_RE_POINTER_PRESSED:
    case XAML_RE_POINTER_MOVED:
    case XAML_RE_POINTER_RELEASED:
    case XAML_RE_POINTER_EXITED:
    case XAML_RE_POINTER_CAPTURE_LOST:
    case XAML_RE_POINTER_CANCELED:
    case XAML_RE_POINTER_WHEEL_CHANGED:
        del_iid = &IID_IPointerEventHandler;
        iref_del = &IID_IReference_PointerEventHandler_del;
        iref_plain = &IID_IReference_PointerEventHandler_plain;
        break;
    case XAML_RE_TAPPED:
        del_iid = &IID_ITappedEventHandler;
        iref_del = &IID_IReference_TappedEventHandler_del;
        iref_plain = &IID_IReference_TappedEventHandler_plain;
        break;
    case XAML_RE_DOUBLE_TAPPED:
        del_iid = &IID_IDoubleTappedEventHandler;
        iref_del = &IID_IReference_DoubleTappedEventHandler_del;
        iref_plain = &IID_IReference_DoubleTappedEventHandler_plain;
        break;
    case XAML_RE_RIGHT_TAPPED:
        del_iid = &IID_IRightTappedEventHandler;
        iref_del = &IID_IReference_RightTappedEventHandler_del;
        iref_plain = &IID_IReference_RightTappedEventHandler_plain;
        break;
    case XAML_RE_HOLDING:
        del_iid = &IID_IHoldingEventHandler;
        iref_del = &IID_IReference_HoldingEventHandler_del;
        iref_plain = &IID_IReference_HoldingEventHandler_plain;
        break;
    case XAML_RE_KEY_DOWN:
    case XAML_RE_KEY_UP:
    case XAML_RE_PREVIEW_KEY_DOWN:
    case XAML_RE_PREVIEW_KEY_UP:
        del_iid = &IID_IKeyEventHandler;
        iref_del = &IID_IReference_KeyEventHandler_del;
        iref_plain = &IID_IReference_KeyEventHandler_plain;
        break;
    default:
        del_iid = &IID_IRoutedEventHandler;
        iref_del = &IID_IReference_RoutedEventHandler_del;
        iref_plain = &IID_IReference_RoutedEventHandler_plain;
        break;
    }

    /* 1. Direct QI for the delegate interface (C# / direct COM delegate) */
    if (del_iid && SUCCEEDED(IInspectable_QueryInterface( handler, del_iid, (void **)&typed )) && typed)
    {
        *out = typed;
        return TRUE;
    }
    /* 2. Boxed C++/WinRT winrt::box_value(Delegate) -> IReference<Delegate> */
    if (iref_del && try_unbox_iref_delegate( handler, iref_del, del_iid, out ))
        return TRUE;
    if (iref_plain && try_unbox_iref_delegate( handler, iref_plain, del_iid, out ))
        return TRUE;

    /* 3. Fallback: inspect GetIids on boxed IPropertyValue (e.g. CharacterReceived TypedEventHandler) */
    {
        IPropertyValue *pv = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( handler, &IID_IPropertyValue, (void **)&pv )) && pv)
        {
            ULONG iid_cnt = 0, k;
            IID *iids = NULL;
            IPropertyValue_Release( pv );
            if (SUCCEEDED(IInspectable_GetIids( handler, &iid_cnt, &iids )) && iids)
            {
                for (k = 0; k < iid_cnt; k++)
                {
                    if (IsEqualGUID( &iids[k], &IID_IPropertyValue ) || IsEqualGUID( &iids[k], &IID_IAgileObject ) ||
                        IsEqualGUID( &iids[k], &IID_IInspectable ) || IsEqualGUID( &iids[k], &IID_IUnknown ))
                        continue;
                    if (try_unbox_iref_delegate( handler, &iids[k], NULL, out ))
                    {
                        CoTaskMemFree( iids );
                        return TRUE;
                    }
                }
                CoTaskMemFree( iids );
            }
        }
    }

    /* 4. Last resort: store handler directly for TypedEventHandler / generic delegates */
    *out = (IUnknown *)handler;
    IUnknown_AddRef( *out );
    return TRUE;
}

HRESULT xaml_input_add_handler( struct xaml_uielement *elem, IRoutedEvent *ev, IInspectable *handler, boolean handled_events_too )
{
    enum xaml_routed_event_id id = routed_event_id_from_iface( ev );
    IUnknown *del = NULL;
    struct xaml_routed_handler_node *node;

    if (!elem || !handler || id <= 0 || id >= XAML_RE_COUNT) return S_OK;
    if (!unwrap_routed_handler( id, handler, &del ) || !del) return S_OK;

    node = calloc( 1, sizeof(*node) );
    if (!node)
    {
        IUnknown_Release( del );
        return E_OUTOFMEMORY;
    }
    node->elem = elem;
    node->id = id;
    node->raw_key = handler;
    node->delegate = del;
    node->handled_too = handled_events_too ? TRUE : FALSE;

    lock_input_states();
    list_add_tail( &g_routed_handlers, &node->entry );
    unlock_input_states();
    return S_OK;
}

HRESULT xaml_input_remove_handler( struct xaml_uielement *elem, IRoutedEvent *ev, IInspectable *handler )
{
    enum xaml_routed_event_id id = routed_event_id_from_iface( ev );
    struct xaml_routed_handler_node *node, *next;
    IUnknown *del = NULL, *to_rel = NULL;

    if (!elem || !handler || id <= 0 || id >= XAML_RE_COUNT) return S_OK;
    unwrap_routed_handler( id, handler, &del );

    lock_input_states();
    LIST_FOR_EACH_ENTRY_SAFE( node, next, &g_routed_handlers, struct xaml_routed_handler_node, entry )
    {
        if (node->elem == elem && node->id == id &&
            (node->raw_key == handler || (del && node->delegate == del)))
        {
            list_remove( &node->entry );
            to_rel = node->delegate;
            free( node );
            break;
        }
    }
    unlock_input_states();

    if (to_rel) IUnknown_Release( to_rel );
    if (del) IUnknown_Release( del );
    return S_OK;
}

static BOOL element_has_pointer_routed_handlers( struct xaml_uielement *elem )
{
    struct xaml_routed_handler_node *node;
    BOOL found = FALSE;
    if (!elem) return FALSE;
    if (!list_empty( &elem->ev_pointer_pressed.handlers ) ||
        !list_empty( &elem->ev_pointer_released.handlers ) ||
        !list_empty( &elem->ev_tapped.handlers ))
        return TRUE;

    lock_input_states();
    LIST_FOR_EACH_ENTRY( node, &g_routed_handlers, struct xaml_routed_handler_node, entry )
    {
        if (node->elem == elem &&
            (node->id == XAML_RE_POINTER_PRESSED || node->id == XAML_RE_POINTER_RELEASED ||
             node->id == XAML_RE_TAPPED || node->id == XAML_RE_DOUBLE_TAPPED ||
             node->id == XAML_RE_RIGHT_TAPPED))
        {
            found = TRUE;
            break;
        }
    }
    unlock_input_states();
    return found;
}

static void fire_added_routed_handlers( struct xaml_uielement *elem, enum xaml_routed_event_id id,
                                        IInspectable *sender, void *args_iface, BOOL already_handled )
{
    IUnknown *stack_cbs[16];
    IUnknown **cbs = stack_cbs;
    UINT32 count = 0, cap = ARRAY_SIZE( stack_cbs ), i;
    struct xaml_routed_handler_node *node;

    if (!elem || !sender || id <= 0 || id >= XAML_RE_COUNT) return;

    lock_input_states();
    LIST_FOR_EACH_ENTRY( node, &g_routed_handlers, struct xaml_routed_handler_node, entry )
    {
        if (node->elem != elem || node->id != id) continue;
        if (already_handled && !node->handled_too) continue;
        if (count >= cap)
        {
            UINT32 nc = cap * 2;
            IUnknown **nb = (cbs == stack_cbs) ? malloc( nc * sizeof(*nb) ) : realloc( cbs, nc * sizeof(*nb) );
            if (!nb) break;
            if (cbs == stack_cbs) memcpy( nb, stack_cbs, count * sizeof(*nb) );
            cbs = nb;
            cap = nc;
        }
        cbs[count++] = node->delegate;
        IUnknown_AddRef( node->delegate );
    }
    unlock_input_states();

    for (i = 0; i < count; i++)
    {
        /* All WinRT event delegates (IPointerEventHandler, ITappedEventHandler, IKeyEventHandler,
         * IRoutedEventHandler, TypedEventHandler<S,A>) have Invoke(This, sender, args) at vtable slot 3. */
        typedef HRESULT (STDMETHODCALLTYPE *invoke_fn)( IUnknown *, IInspectable *, void * );
        ((invoke_fn)(*(void ***)cbs[i])[3])( cbs[i], sender, args_iface );
        IUnknown_Release( cbs[i] );
    }
    if (cbs != stack_cbs) free( cbs );
}

static struct xaml_window_input_state *get_input_state( struct xaml_window *win, BOOL create )
{
    struct xaml_window_input_state *st;
    if (!win) return NULL;
    lock_input_states();
    LIST_FOR_EACH_ENTRY( st, &g_input_states, struct xaml_window_input_state, entry )
    {
        if (st->win == win)
        {
            unlock_input_states();
            return st;
        }
    }
    if (!create)
    {
        unlock_input_states();
        return NULL;
    }
    st = calloc( 1, sizeof(*st) );
    if (st)
    {
        st->win = win;
        list_add_tail( &g_input_states, &st->entry );
    }
    unlock_input_states();
    return st;
}

void xaml_input_on_element_destroyed( struct xaml_uielement *elem )
{
    struct xaml_routed_handler_node *node, *next;
    struct xaml_window_input_state *st;
    IUnknown *rels[32];
    UINT32 rel_n = 0, i;

    if (!elem) return;
    lock_input_states();
    LIST_FOR_EACH_ENTRY_SAFE( node, next, &g_routed_handlers, struct xaml_routed_handler_node, entry )
    {
        if (node->elem == elem)
        {
            list_remove( &node->entry );
            if (rel_n < ARRAY_SIZE( rels )) rels[rel_n++] = node->delegate;
            else IUnknown_Release( node->delegate );
            free( node );
        }
    }
    LIST_FOR_EACH_ENTRY( st, &g_input_states, struct xaml_window_input_state, entry )
    {
        if (st->hovered == elem) st->hovered = NULL;
        if (st->pressed == elem) st->pressed = NULL;
        if (st->focused == elem) st->focused = NULL;
        if (st->captured == elem) st->captured = NULL;
    }
    unlock_input_states();

    for (i = 0; i < rel_n; i++)
        IUnknown_Release( rels[i] );
}

void xaml_input_on_window_destroyed( struct xaml_window *win )
{
    struct xaml_window_input_state *st, *next;
    struct xaml_uielement *hov = NULL, *prs = NULL, *foc = NULL, *cap = NULL;

    if (!win) return;
    lock_input_states();
    LIST_FOR_EACH_ENTRY_SAFE( st, next, &g_input_states, struct xaml_window_input_state, entry )
    {
        if (st->win == win)
        {
            hov = st->hovered;
            prs = st->pressed;
            foc = st->focused;
            cap = st->captured;
            list_remove( &st->entry );
            free( st );
            break;
        }
    }
    unlock_input_states();

    if (hov && hov->obj.outer) IInspectable_Release( hov->obj.outer );
    if (prs && prs->obj.outer) IInspectable_Release( prs->obj.outer );
    if (foc && foc->obj.outer) IInspectable_Release( foc->obj.outer );
    if (cap && cap->obj.outer) IInspectable_Release( cap->obj.outer );
}

struct xaml_uielement *xaml_input_get_hovered_element( struct xaml_window *win )
{
    struct xaml_window_input_state *st = get_input_state( win, FALSE );
    return st ? st->hovered : NULL;
}

struct xaml_uielement *xaml_input_get_pressed_element( struct xaml_window *win )
{
    struct xaml_window_input_state *st = get_input_state( win, FALSE );
    return st ? st->pressed : NULL;
}

struct xaml_uielement *xaml_input_get_focused_element( struct xaml_window *win )
{
    struct xaml_window_input_state *st = get_input_state( win, FALSE );
    return st ? st->focused : NULL;
}

static void set_captured_element( struct xaml_window_input_state *st, struct xaml_uielement *new_cap )
{
    struct xaml_uielement *old_cap;
    if (!st || st->captured == new_cap) return;
    old_cap = st->captured;
    st->captured = new_cap;
    if (new_cap && new_cap->obj.outer) IInspectable_AddRef( new_cap->obj.outer );
    if (old_cap && old_cap->obj.outer) IInspectable_Release( old_cap->obj.outer );
}

static BOOL is_open_popup_child( struct xaml_uielement *elem )
{
    struct xaml_uielement *pop_children[32];
    UINT32 pop_n, pi;
    if (!elem) return FALSE;
    pop_n = xaml_popup_collect_open( pop_children, NULL, NULL, ARRAY_SIZE( pop_children ) );
    for (pi = 0; pi < pop_n; pi++)
        if (pop_children[pi] == elem) return TRUE;
    return FALSE;
}

BOOL xaml_input_capture_pointer( struct xaml_uielement *elem, IPointer *ptr )
{
    struct xaml_window *win = xaml_get_current_window();
    struct xaml_window_input_state *st = get_input_state( win, TRUE );
    if (!st || !elem) return FALSE;
    set_captured_element( st, elem );
    return TRUE;
}

void xaml_input_release_pointer_capture( struct xaml_uielement *elem, IPointer *ptr )
{
    struct xaml_window *win = xaml_get_current_window();
    struct xaml_window_input_state *st = get_input_state( win, FALSE );
    if (!st) return;
    if (!elem || st->captured == elem)
        set_captured_element( st, NULL );
}

void xaml_input_release_pointer_captures( struct xaml_uielement *elem )
{
    xaml_input_release_pointer_capture( elem, NULL );
}

/* ============================================================================
 * Event Dispatch Helpers
 * ============================================================================ */
static xaml_virtual_key_modifiers query_current_key_modifiers( void )
{
    UINT32 mods = VirtualKeyModifiers_None;
    if (GetKeyState( VK_CONTROL ) & 0x8000) mods |= VirtualKeyModifiers_Control;
    if (GetKeyState( VK_MENU ) & 0x8000)    mods |= VirtualKeyModifiers_Menu;
    if (GetKeyState( VK_SHIFT ) & 0x8000)   mods |= VirtualKeyModifiers_Shift;
    if ((GetKeyState( VK_LWIN ) & 0x8000) || (GetKeyState( VK_RWIN ) & 0x8000))
        mods |= VirtualKeyModifiers_Windows;
    return (xaml_virtual_key_modifiers)mods;
}

static BOOL is_control_enabled( struct xaml_uielement *elem )
{
    IControl *ctrl = NULL;
    boolean enabled = TRUE;
    if (!elem || !elem->obj.outer) return TRUE;
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IControl, (void **)&ctrl )) && ctrl)
    {
        IControl_get_IsEnabled( ctrl, &enabled );
        IControl_Release( ctrl );
    }
    return enabled ? TRUE : FALSE;
}

static BOOL element_is_ancestor_or_same( struct xaml_uielement *ancestor, struct xaml_uielement *node )
{
    UINT32 depth = 0;
    while (node && depth < XAML_MAX_TREE_DEPTH)
    {
        if (node == ancestor) return TRUE;
        node = node->parent;
        depth++;
    }
    return FALSE;
}

static void fire_routed_event_list( struct xaml_event_list *ev, IInspectable *sender, IRoutedEventArgs *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        IRoutedEventHandler *h = (IRoutedEventHandler *)e->handler;
        if (h) IRoutedEventHandler_Invoke( h, sender, args );
    }
}

static void fire_pointer_event_list( struct xaml_event_list *ev, IInspectable *sender, IPointerRoutedEventArgs *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        IPointerEventHandler *h = (IPointerEventHandler *)e->handler;
        if (h) IPointerEventHandler_Invoke( h, sender, args );
    }
}

static void fire_key_event_list( struct xaml_event_list *ev, IInspectable *sender, IKeyRoutedEventArgs *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        IKeyEventHandler *h = (IKeyEventHandler *)e->handler;
        if (h) IKeyEventHandler_Invoke( h, sender, args );
    }
}

static void fire_tapped_event_list( struct xaml_event_list *ev, IInspectable *sender, ITappedRoutedEventArgs *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        ITappedEventHandler *h = (ITappedEventHandler *)e->handler;
        if (h) ITappedEventHandler_Invoke( h, sender, args );
    }
}

static void fire_double_tapped_event_list( struct xaml_event_list *ev, IInspectable *sender, IDoubleTappedRoutedEventArgs *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        IDoubleTappedEventHandler *h = (IDoubleTappedEventHandler *)e->handler;
        if (h) IDoubleTappedEventHandler_Invoke( h, sender, args );
    }
}

static void fire_right_tapped_event_list( struct xaml_event_list *ev, IInspectable *sender, IRightTappedRoutedEventArgs *args )
{
    struct xaml_event_entry *e, *next;
    if (!ev || list_empty( &ev->handlers )) return;
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
    {
        IRightTappedEventHandler *h = (IRightTappedEventHandler *)e->handler;
        if (h) IRightTappedEventHandler_Invoke( h, sender, args );
    }
}

enum pointer_event_kind
{
    PE_ENTERED = 0,
    PE_EXITED,
    PE_MOVED,
    PE_PRESSED,
    PE_RELEASED,
    PE_WHEEL,
    PE_CAPTURE_LOST,
};

static enum xaml_routed_event_id routed_id_for_pointer_kind( enum pointer_event_kind kind )
{
    switch (kind)
    {
    case PE_ENTERED:      return XAML_RE_POINTER_ENTERED;
    case PE_EXITED:       return XAML_RE_POINTER_EXITED;
    case PE_MOVED:        return XAML_RE_POINTER_MOVED;
    case PE_PRESSED:      return XAML_RE_POINTER_PRESSED;
    case PE_RELEASED:     return XAML_RE_POINTER_RELEASED;
    case PE_WHEEL:        return XAML_RE_POINTER_WHEEL_CHANGED;
    case PE_CAPTURE_LOST: return XAML_RE_POINTER_CAPTURE_LOST;
    }
    return XAML_RE_POINTER_MOVED;
}

static struct input_pointer_args *create_pointer_args( struct xaml_window_input_state *st,
                                                       struct xaml_uielement *src,
                                                       Point win_pt, INT32 wheel_delta,
                                                       xaml_pointer_update_kind kind )
{
    struct input_pointer_args *a = calloc( 1, sizeof(*a) );
    if (!a) return NULL;
    a->IPointerRoutedEventArgs_iface.lpVtbl = &ipa_vtbl;
    a->IRoutedEventArgs_iface.lpVtbl = &ipa_routed_vtbl;
    a->ref = 1;
    a->original_source = src ? src->obj.outer : NULL;
    if (a->original_source) IInspectable_AddRef( a->original_source );
    a->window_pt = win_pt;
    a->modifiers = query_current_key_modifiers();
    a->in_contact = (st->left_down || st->right_down || st->middle_down);
    a->left_down = st->left_down;
    a->right_down = st->right_down;
    a->middle_down = st->middle_down;
    a->wheel_delta = wheel_delta;
    a->frame_id = ++st->frame_id;
    a->update_kind = kind;
    return a;
}

static void dispatch_pointer_to_element( struct xaml_uielement *elem, enum pointer_event_kind kind,
                                         struct input_pointer_args *args )
{
    IControlOverrides *ov = NULL;
    IPointerRoutedEventArgs *iface = &args->IPointerRoutedEventArgs_iface;
    enum xaml_routed_event_id re_id = routed_id_for_pointer_kind( kind );
    BOOL was_handled = args->handled ? TRUE : FALSE;

    if (!elem || !elem->obj.outer) return;

    if (!was_handled)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IControlOverrides, (void **)&ov )) && ov)
        {
            switch (kind)
            {
            case PE_ENTERED:      IControlOverrides_OnPointerEntered( ov, iface ); break;
            case PE_EXITED:       IControlOverrides_OnPointerExited( ov, iface ); break;
            case PE_MOVED:        IControlOverrides_OnPointerMoved( ov, iface ); break;
            case PE_PRESSED:      IControlOverrides_OnPointerPressed( ov, iface ); break;
            case PE_RELEASED:     IControlOverrides_OnPointerReleased( ov, iface ); break;
            case PE_WHEEL:        IControlOverrides_OnPointerWheelChanged( ov, iface ); break;
            case PE_CAPTURE_LOST: IControlOverrides_OnPointerCaptureLost( ov, iface ); break;
            }
            IControlOverrides_Release( ov );
        }

        if (!args->handled)
        {
            switch (kind)
            {
            case PE_ENTERED:  fire_pointer_event_list( &elem->ev_pointer_entered, elem->obj.outer, iface ); break;
            case PE_EXITED:   fire_pointer_event_list( &elem->ev_pointer_exited, elem->obj.outer, iface ); break;
            case PE_MOVED:    fire_pointer_event_list( &elem->ev_pointer_moved, elem->obj.outer, iface ); break;
            case PE_PRESSED:  fire_pointer_event_list( &elem->ev_pointer_pressed, elem->obj.outer, iface ); break;
            case PE_RELEASED: fire_pointer_event_list( &elem->ev_pointer_released, elem->obj.outer, iface ); break;
            case PE_WHEEL:    fire_pointer_event_list( &elem->ev_pointer_wheel_changed, elem->obj.outer, iface ); break;
            case PE_CAPTURE_LOST: break;
            }
        }
    }

    fire_added_routed_handlers( elem, re_id, elem->obj.outer, iface, args->handled ? TRUE : FALSE );
}

static BOOL bubble_pointer_event( struct xaml_window_input_state *st, struct xaml_uielement *target,
                                  enum pointer_event_kind kind, Point win_pt, INT32 wheel_delta,
                                  xaml_pointer_update_kind update_kind, struct xaml_uielement **out_handled_by )
{
    struct input_pointer_args *args;
    struct xaml_uielement *cur = target;
    struct xaml_uielement *handled_by = NULL;
    UINT32 depth = 0;

    if (out_handled_by) *out_handled_by = NULL;
    if (!target) return FALSE;
    args = create_pointer_args( st, target, win_pt, wheel_delta, update_kind );
    if (!args) return FALSE;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        IInspectable *keep = cur->obj.outer;
        BOOL prev_handled = args->handled ? TRUE : FALSE;
        if (keep) IInspectable_AddRef( keep );

        if (is_control_enabled( cur ))
            dispatch_pointer_to_element( cur, kind, args );

        if (!prev_handled && args->handled && !handled_by)
            handled_by = cur;

        if (keep) IInspectable_Release( keep );
        if (is_open_popup_child( cur )) break;
        cur = parent;
        depth++;
    }

    if (out_handled_by) *out_handled_by = handled_by;
    {
        BOOL handled = args->handled ? TRUE : FALSE;
        ipa_Release( &args->IPointerRoutedEventArgs_iface );
        return handled;
    }
}

static BOOL bubble_tapped_event( struct xaml_uielement *target, Point win_pt )
{
    struct input_tapped_args *args;
    struct xaml_uielement *cur = target;
    UINT32 depth = 0;
    BOOL handled;

    if (!target) return FALSE;
    args = calloc( 1, sizeof(*args) );
    if (!args) return FALSE;
    args->ITappedRoutedEventArgs_iface.lpVtbl = &ita_vtbl;
    args->IRoutedEventArgs_iface.lpVtbl = &ita_routed_vtbl;
    args->ref = 1;
    args->original_source = target->obj.outer;
    if (args->original_source) IInspectable_AddRef( args->original_source );
    args->window_pt = win_pt;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        IInspectable *keep = cur->obj.outer;
        IControlOverrides *ov = NULL;
        if (keep) IInspectable_AddRef( keep );

        if (cur->is_tap_enabled && is_control_enabled( cur ))
        {
            if (!args->handled)
            {
                if (keep && SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides, (void **)&ov )) && ov)
                {
                    IControlOverrides_OnTapped( ov, &args->ITappedRoutedEventArgs_iface );
                    IControlOverrides_Release( ov );
                }
                if (!args->handled)
                    fire_tapped_event_list( &cur->ev_tapped, keep, &args->ITappedRoutedEventArgs_iface );
            }
            fire_added_routed_handlers( cur, XAML_RE_TAPPED, keep, &args->ITappedRoutedEventArgs_iface, args->handled ? TRUE : FALSE );
        }

        if (keep) IInspectable_Release( keep );
        if (is_open_popup_child( cur )) break;
        cur = parent;
        depth++;
    }

    handled = args->handled ? TRUE : FALSE;
    ita_Release( &args->ITappedRoutedEventArgs_iface );
    return handled;
}

static void bubble_double_tapped_event( struct xaml_uielement *target, Point win_pt )
{
    struct input_dbl_tapped_args *args;
    struct xaml_uielement *cur = target;
    UINT32 depth = 0;

    if (!target) return;
    args = calloc( 1, sizeof(*args) );
    if (!args) return;
    args->IDoubleTappedRoutedEventArgs_iface.lpVtbl = &idta_vtbl;
    args->IRoutedEventArgs_iface.lpVtbl = &idta_r_vtbl;
    args->ref = 1;
    args->original_source = target->obj.outer;
    if (args->original_source) IInspectable_AddRef( args->original_source );
    args->window_pt = win_pt;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        IInspectable *keep = cur->obj.outer;
        IControlOverrides *ov = NULL;
        if (keep) IInspectable_AddRef( keep );

        if (cur->is_double_tap_enabled && is_control_enabled( cur ))
        {
            if (!args->handled)
            {
                if (keep && SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides, (void **)&ov )) && ov)
                {
                    IControlOverrides_OnDoubleTapped( ov, &args->IDoubleTappedRoutedEventArgs_iface );
                    IControlOverrides_Release( ov );
                }
                if (!args->handled)
                    fire_double_tapped_event_list( &cur->ev_double_tapped, keep, &args->IDoubleTappedRoutedEventArgs_iface );
            }
            fire_added_routed_handlers( cur, XAML_RE_DOUBLE_TAPPED, keep, &args->IDoubleTappedRoutedEventArgs_iface, args->handled ? TRUE : FALSE );
        }

        if (keep) IInspectable_Release( keep );
        if (is_open_popup_child( cur )) break;
        cur = parent;
        depth++;
    }

    idta_Release( &args->IDoubleTappedRoutedEventArgs_iface );
}

static void bubble_right_tapped_event( struct xaml_uielement *target, Point win_pt )
{
    struct input_right_tapped_args *args;
    struct xaml_uielement *cur = target;
    UINT32 depth = 0;

    if (!target) return;
    args = calloc( 1, sizeof(*args) );
    if (!args) return;
    args->IRightTappedRoutedEventArgs_iface.lpVtbl = &irta_vtbl;
    args->IRoutedEventArgs_iface.lpVtbl = &irta_r_vtbl;
    args->ref = 1;
    args->original_source = target->obj.outer;
    if (args->original_source) IInspectable_AddRef( args->original_source );
    args->window_pt = win_pt;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        IInspectable *keep = cur->obj.outer;
        IControlOverrides *ov = NULL;
        if (keep) IInspectable_AddRef( keep );

        if (cur->is_right_tap_enabled && is_control_enabled( cur ))
        {
            if (!args->handled)
            {
                if (keep && SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides, (void **)&ov )) && ov)
                {
                    IControlOverrides_OnRightTapped( ov, &args->IRightTappedRoutedEventArgs_iface );
                    IControlOverrides_Release( ov );
                }
                if (!args->handled)
                    fire_right_tapped_event_list( &cur->ev_right_tapped, keep, &args->IRightTappedRoutedEventArgs_iface );
            }
            fire_added_routed_handlers( cur, XAML_RE_RIGHT_TAPPED, keep, &args->IRightTappedRoutedEventArgs_iface, args->handled ? TRUE : FALSE );
        }

        if (keep) IInspectable_Release( keep );
        if (is_open_popup_child( cur )) break;
        cur = parent;
        depth++;
    }

    irta_Release( &args->IRightTappedRoutedEventArgs_iface );
}

static void set_hovered_element( struct xaml_window_input_state *st, struct xaml_uielement *new_hov, Point win_pt )
{
    struct xaml_uielement *old_hov, *old_chain[XAML_MAX_TREE_DEPTH], *new_chain[XAML_MAX_TREE_DEPTH];
    UINT32 old_n = 0, new_n = 0, common = 0, i;
    struct xaml_uielement *cur;

    if (!st || st->hovered == new_hov) return;

    old_hov = st->hovered;
    st->hovered = new_hov;
    if (new_hov && new_hov->obj.outer)
        IInspectable_AddRef( new_hov->obj.outer );

    /* Build root->leaf chains to diff PointerExited / PointerEntered accurately */
    for (cur = old_hov; cur && old_n < XAML_MAX_TREE_DEPTH; cur = cur->parent)
    {
        old_chain[old_n++] = cur;
        if (is_open_popup_child( cur )) break;
    }
    for (cur = new_hov; cur && new_n < XAML_MAX_TREE_DEPTH; cur = cur->parent)
    {
        new_chain[new_n++] = cur;
        if (is_open_popup_child( cur )) break;
    }

    while (common < old_n && common < new_n &&
           old_chain[old_n - 1 - common] == new_chain[new_n - 1 - common])
        common++;

    /* Fire PointerExited from old leaf up to (excluding) common ancestor */
    for (i = 0; i < old_n - common; i++)
    {
        struct xaml_uielement *e = old_chain[i];
        struct input_pointer_args *args;
        xaml_buttons_set_pointer_over( e, FALSE );
        args = create_pointer_args( st, e, win_pt, 0, PointerUpdateKind_Other );
        if (args)
        {
            dispatch_pointer_to_element( e, PE_EXITED, args );
            ipa_Release( &args->IPointerRoutedEventArgs_iface );
        }
    }

    if (old_hov && old_hov->obj.outer)
        IInspectable_Release( old_hov->obj.outer );

    /* Fire PointerEntered from child of common ancestor down to new leaf */
    for (i = new_n - common; i > 0; i--)
    {
        struct xaml_uielement *e = new_chain[i - 1];
        struct input_pointer_args *args;
        xaml_buttons_set_pointer_over( e, TRUE );
        args = create_pointer_args( st, e, win_pt, 0, PointerUpdateKind_Other );
        if (args)
        {
            dispatch_pointer_to_element( e, PE_ENTERED, args );
            ipa_Release( &args->IPointerRoutedEventArgs_iface );
        }
    }
}

static struct xaml_uielement *find_ancestor_button( struct xaml_uielement *elem );

static void set_pressed_element( struct xaml_window_input_state *st, struct xaml_uielement *new_prs )
{
    struct xaml_uielement *old_prs, *old_btn, *new_btn;
    if (!st || st->pressed == new_prs) return;

    old_prs = st->pressed;
    old_btn = find_ancestor_button( old_prs );
    new_btn = find_ancestor_button( new_prs );

    st->pressed = new_prs;
    if (new_prs && new_prs->obj.outer)
        IInspectable_AddRef( new_prs->obj.outer );

    if (old_btn && old_btn != new_btn)
        xaml_buttons_set_pressed( old_btn, FALSE );
    if (new_btn)
        xaml_buttons_set_pressed( new_btn, TRUE );

    if (old_prs && old_prs->obj.outer)
        IInspectable_Release( old_prs->obj.outer );
}

typedef HRESULT (STDMETHODCALLTYPE *typed_focus_invoke_fn)( IUnknown *This, IInspectable *sender, IInspectable *args );

static void bubble_typed_focus_event( struct xaml_uielement *target, BOOL is_getting, IInspectable *args )
{
    struct xaml_uielement *cur = target;
    UINT32 depth = 0;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        struct xaml_event_list *ev = is_getting ? &cur->ev_getting_focus : &cur->ev_losing_focus;
        if (!list_empty( &ev->handlers ))
        {
            struct xaml_event_entry *e, *next;
            IInspectable *keep = cur->obj.outer;
            if (keep) IInspectable_AddRef( keep );
            LIST_FOR_EACH_ENTRY_SAFE( e, next, &ev->handlers, struct xaml_event_entry, entry )
            {
                if (e->handler)
                {
                    void **vtbl = *(void ***)e->handler;
                    typed_focus_invoke_fn invoke = (typed_focus_invoke_fn)vtbl[3];
                    invoke( e->handler, (IInspectable *)&cur->IUIElement_iface, args );
                }
            }
            if (keep) IInspectable_Release( keep );
        }
        cur = parent;
        depth++;
    }
}

static void bubble_focus_routed_event( struct xaml_uielement *target, BOOL is_got, IRoutedEventArgs *args )
{
    struct xaml_uielement *cur = target;
    UINT32 depth = 0;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        IInspectable *keep = cur->obj.outer;
        IControlOverrides *ov = NULL;
        if (keep) IInspectable_AddRef( keep );
        if (keep && SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides, (void **)&ov )) && ov)
        {
            if (is_got) IControlOverrides_OnGotFocus( ov, args );
            else        IControlOverrides_OnLostFocus( ov, args );
            IControlOverrides_Release( ov );
        }
        fire_routed_event_list( is_got ? &cur->ev_got_focus : &cur->ev_lost_focus, keep, args );
        if (keep) IInspectable_Release( keep );
        cur = parent;
        depth++;
    }
}

static struct xaml_uielement *find_ancestor_asb( struct xaml_uielement *elem )
{
    struct xaml_uielement *cur = elem;
    UINT32 depth = 0;
    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        if (cur->obj.outer)
        {
            IUnknown *unk = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IAutoSuggestBox, (void **)&unk )) && unk)
            {
                IUnknown_Release( unk );
                return cur;
            }
        }
        cur = cur->parent;
        depth++;
    }
    return NULL;
}

static void set_focused_element( struct xaml_window_input_state *st, struct xaml_uielement *new_foc )
{
    struct xaml_uielement *old_foc, *old_asb, *new_asb;
    if (!st || st->focused == new_foc) return;

    old_foc = st->focused;
    old_asb = find_ancestor_asb( old_foc );
    new_asb = find_ancestor_asb( new_foc );

    /* 1. Fire bubbling LosingFocus on old_foc */
    if (old_foc)
    {
        ILosingFocusEventArgs *lfa = NULL;
        if (SUCCEEDED(xaml_focus_create_losing_focus_args( old_foc->obj.outer,
                new_foc ? new_foc->obj.outer : NULL, FocusState_Pointer, &lfa )) && lfa)
        {
            boolean cancel = FALSE;
            bubble_typed_focus_event( old_foc, FALSE, (IInspectable *)lfa );
            ILosingFocusEventArgs_get_Cancel( lfa, &cancel );
            ILosingFocusEventArgs_Release( lfa );
            if (cancel) return;
        }
    }

    /* 2. Fire bubbling GettingFocus on new_foc */
    if (new_foc)
    {
        IGettingFocusEventArgs *gfa = NULL;
        if (SUCCEEDED(xaml_focus_create_getting_focus_args( old_foc ? old_foc->obj.outer : NULL,
                new_foc->obj.outer, FocusState_Pointer, &gfa )) && gfa)
        {
            boolean cancel = FALSE;
            bubble_typed_focus_event( new_foc, TRUE, (IInspectable *)gfa );
            IGettingFocusEventArgs_get_Cancel( gfa, &cancel );
            IGettingFocusEventArgs_Release( gfa );
            if (cancel) return;
        }
    }

    st->focused = new_foc;
    if (new_foc && new_foc->obj.outer)
        IInspectable_AddRef( new_foc->obj.outer );

    xaml_focus_manager_set_focused( new_foc ? new_foc->obj.outer : NULL );

    if (old_foc)
    {
        IRoutedEventArgs *args = create_input_routed_args( old_foc->obj.outer );
        if (args)
        {
            bubble_focus_routed_event( old_foc, FALSE, args );
            IRoutedEventArgs_Release( args );
        }
        if (old_asb && old_asb != new_asb)
            xaml_autosuggestbox_on_focus_changed( old_asb, FALSE );
        if (old_foc->obj.outer) IInspectable_Release( old_foc->obj.outer );
    }

    if (new_foc)
    {
        IRoutedEventArgs *args = create_input_routed_args( new_foc->obj.outer );
        if (args)
        {
            bubble_focus_routed_event( new_foc, TRUE, args );
            IRoutedEventArgs_Release( args );
        }
        if (new_asb && new_asb != old_asb)
            xaml_autosuggestbox_on_focus_changed( new_asb, TRUE );
    }
}

void xaml_input_set_focused_element( struct xaml_uielement *elem, FocusState state )
{
    struct xaml_window *win = xaml_get_current_window();
    struct xaml_window_input_state *st = get_input_state( win, TRUE );
    if (!st) return;
    if (state == FocusState_Unfocused)
    {
        if (!elem || st->focused == elem) set_focused_element( st, NULL );
        return;
    }
    set_focused_element( st, elem );
}

/* Walk up to find the nearest focusable ancestor (AutoSuggestBox, TextBox, PasswordBox, ButtonBase, or TabStop Control) */
static struct xaml_uielement *find_focus_target( struct xaml_uielement *hit )
{
    struct xaml_uielement *cur = hit;
    UINT32 depth = 0;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        if (cur->obj.outer && is_control_enabled( cur ))
        {
            IUnknown *unk = NULL;
            IControl *ctrl = NULL;

            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_ITextBox, (void **)&unk )) && unk)
            { IUnknown_Release( unk ); return cur; }
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IPasswordBox, (void **)&unk )) && unk)
            { IUnknown_Release( unk ); return cur; }
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IAutoSuggestBox, (void **)&unk )) && unk)
            { IUnknown_Release( unk ); return cur; }
            if (xaml_buttons_is_button_base( cur ))
                return cur;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IControl, (void **)&ctrl )) && ctrl)
            {
                boolean is_tab = FALSE;
                IControl_get_IsTabStop( ctrl, &is_tab );
                IControl_Release( ctrl );
                if (is_tab) return cur;
            }
        }
        cur = cur->parent;
        depth++;
    }
    return hit;
}

/* ============================================================================
 * ButtonBase & AutoSuggestBox Helpers
 * ============================================================================ */
static struct xaml_uielement *find_ancestor_button( struct xaml_uielement *elem )
{
    struct xaml_uielement *cur = elem;
    UINT32 depth = 0;
    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        if (xaml_buttons_is_button_base( cur ))
            return cur;
        if (cur->obj.outer)
        {
            IButtonBase *bb = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IButtonBase, (void **)&bb )) && bb)
            {
                IButtonBase_Release( bb );
                return cur;
            }
        }
        cur = cur->parent;
        depth++;
    }
    return NULL;
}

static struct xaml_uielement *find_ancestor_autosuggestbox( struct xaml_uielement *elem )
{
    struct xaml_uielement *cur = elem;
    UINT32 depth = 0;
    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        if (cur->obj.outer)
        {
            IAutoSuggestBox *asb = NULL;
            if (SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IAutoSuggestBox, (void **)&asb )) && asb)
            {
                IAutoSuggestBox_Release( asb );
                return cur;
            }
        }
        cur = cur->parent;
        depth++;
    }
    return NULL;
}

static void invoke_button_click( struct xaml_uielement *btn )
{
    if (!btn || !btn->obj.outer || !is_control_enabled( btn )) return;

    TRACE( "firing ButtonBase click on %p\n", btn );

    /* Invoke ButtonBase::Click + OnToggle + ICommand + Flyout directly */
    if (xaml_buttons_is_button_base( btn ))
    {
        xaml_buttons_invoke_click( btn );
        return;
    }

    /* Fallback for external IButtonBase implementations */
    {
        IButtonBase *bb = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( btn->obj.outer, &IID_IButtonBase, (void **)&bb )) && bb)
        {
            ICommand *cmd = NULL;
            if (SUCCEEDED(IButtonBase_get_Command( bb, &cmd )) && cmd)
            {
                IInspectable *param = NULL;
                boolean can_exec = TRUE;
                HRESULT hr;
                IButtonBase_get_CommandParameter( bb, &param );
                hr = ICommand_CanExecute( cmd, param, &can_exec );
                if ((SUCCEEDED(hr) && can_exec) || hr == E_NOTIMPL)
                    ICommand_Execute( cmd, param );
                if (param) IInspectable_Release( param );
                ICommand_Release( cmd );
            }
            IButtonBase_Release( bb );
        }
    }
}

/* ============================================================================
 * TextBox, PasswordBox & AutoSuggestBox Keyboard Editing
 * ============================================================================ */
static BOOL edit_string_for_char( const WCHAR *buf, UINT32 len, WCHAR ch, BOOL accepts_return, INT32 max_len, HSTRING *out_next, UINT32 *out_len )
{
    if (ch == '\b')
    {
        if (len == 0) return FALSE;
        {
            UINT32 new_len = len - 1;
            if (new_len > 0 && buf[new_len] == '\n' && buf[new_len - 1] == '\r')
                new_len--;
            if (SUCCEEDED(WindowsCreateString( buf, new_len, out_next )))
            {
                *out_len = new_len;
                return TRUE;
            }
        }
        return FALSE;
    }
    if (ch == '\r')
    {
        if (!accepts_return || (max_len > 0 && (INT32)(len + 1) > max_len)) return FALSE;
        ch = '\n';
    }
    else if (ch < 0x20 || ch == 0x7F)
    {
        return FALSE;
    }

    if (max_len > 0 && (INT32)len >= max_len) return FALSE;
    {
        WCHAR *next_buf = malloc( (len + 2) * sizeof(WCHAR) );
        BOOL ok = FALSE;
        if (next_buf)
        {
            memcpy( next_buf, buf, len * sizeof(WCHAR) );
            next_buf[len] = ch;
            next_buf[len + 1] = 0;
            if (SUCCEEDED(WindowsCreateString( next_buf, len + 1, out_next )))
            {
                *out_len = len + 1;
                ok = TRUE;
            }
            free( next_buf );
        }
        return ok;
    }
}

static void sync_autosuggestbox_text_from_textbox( struct xaml_uielement *asb )
{
    IInspectable *part = NULL;
    ITextBox *tb = NULL;
    IAutoSuggestBox *iasb = NULL;
    HSTRING tb_txt = NULL;
    if (!asb || !asb->obj.outer) return;
    if (SUCCEEDED(xaml_frameworkelement_find_name_walk( asb, L"TextBox", &part )) && part)
    {
        if (SUCCEEDED(IInspectable_QueryInterface( part, &IID_ITextBox, (void **)&tb )) && tb)
        {
            if (SUCCEEDED(ITextBox_get_Text( tb, &tb_txt )) && tb_txt)
            {
                if (SUCCEEDED(IInspectable_QueryInterface( asb->obj.outer, &IID_IAutoSuggestBox, (void **)&iasb )) && iasb)
                {
                    IAutoSuggestBox_put_Text( iasb, tb_txt );
                    IAutoSuggestBox_Release( iasb );
                }
                WindowsDeleteString( tb_txt );
            }
            ITextBox_Release( tb );
        }
        IInspectable_Release( part );
    }
}

static BOOL element_has_name( struct xaml_uielement *elem, const WCHAR *expected )
{
    IFrameworkElement *fe = NULL;
    HSTRING name = NULL;
    BOOL match = FALSE;
    if (!elem || !elem->obj.outer || !expected) return FALSE;
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IFrameworkElement, (void **)&fe )) && fe)
    {
        if (SUCCEEDED(IFrameworkElement_get_Name( fe, &name )) && name)
        {
            const WCHAR *s = WindowsGetStringRawBuffer( name, NULL );
            if (s && !wcscmp( s, expected )) match = TRUE;
            WindowsDeleteString( name );
        }
        IFrameworkElement_Release( fe );
    }
    return match;
}

static BOOL handle_text_input_char( struct xaml_uielement *elem, WCHAR ch )
{
    ITextBox *tb = NULL;
    IPasswordBox *pb = NULL;
    IAutoSuggestBox *asb = NULL;
    BOOL changed = FALSE;

    if (!elem || !elem->obj.outer || !is_control_enabled( elem )) return FALSE;

    /* 1. TextBox (also sync owning AutoSuggestBox if this TextBox is inside one!) */
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_ITextBox, (void **)&tb )) && tb)
    {
        boolean is_readonly = FALSE, accepts_return = FALSE;
        INT32 max_len = 0;
        HSTRING cur_text = NULL, next_text = NULL;
        UINT32 len = 0, new_len = 0;
        const WCHAR *buf;

        ITextBox_get_IsReadOnly( tb, &is_readonly );
        if (!is_readonly)
        {
            ITextBox_get_AcceptsReturn( tb, &accepts_return );
            ITextBox_get_MaxLength( tb, &max_len );
            ITextBox_get_Text( tb, &cur_text );
            buf = cur_text ? WindowsGetStringRawBuffer( cur_text, &len ) : L"";
            if (!buf) { buf = L""; len = 0; }

            if (edit_string_for_char( buf, len, ch, accepts_return, max_len, &next_text, &new_len ))
            {
                struct xaml_uielement *owner_asb = find_ancestor_autosuggestbox( elem->parent );
                ITextBox_put_Text( tb, next_text );
                ITextBox_put_SelectionStart( tb, (INT32)new_len );
                if (owner_asb && owner_asb->obj.outer)
                    xaml_autosuggestbox_set_user_text( owner_asb, next_text );
                WindowsDeleteString( next_text );
                changed = TRUE;
            }
            if (cur_text) WindowsDeleteString( cur_text );
        }
        ITextBox_Release( tb );
        return changed;
    }

    /* 2. AutoSuggestBox directly focused */
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IAutoSuggestBox, (void **)&asb )) && asb)
    {
        HSTRING cur_text = NULL, next_text = NULL;
        UINT32 len = 0, new_len = 0;
        const WCHAR *buf;

        IAutoSuggestBox_get_Text( asb, &cur_text );
        buf = cur_text ? WindowsGetStringRawBuffer( cur_text, &len ) : L"";
        if (!buf) { buf = L""; len = 0; }

        if (edit_string_for_char( buf, len, ch, FALSE, 0, &next_text, &new_len ))
        {
            xaml_autosuggestbox_set_user_text( elem, next_text );
            WindowsDeleteString( next_text );
            changed = TRUE;
        }
        if (cur_text) WindowsDeleteString( cur_text );
        IAutoSuggestBox_Release( asb );
        return changed;
    }

    /* 3. PasswordBox */
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IPasswordBox, (void **)&pb )) && pb)
    {
        INT32 max_len = 0;
        HSTRING cur_pwd = NULL, next_pwd = NULL;
        UINT32 len = 0, new_len = 0;
        const WCHAR *buf;

        IPasswordBox_get_MaxLength( pb, &max_len );
        IPasswordBox_get_Password( pb, &cur_pwd );
        buf = cur_pwd ? WindowsGetStringRawBuffer( cur_pwd, &len ) : L"";
        if (!buf) { buf = L""; len = 0; }

        if (edit_string_for_char( buf, len, ch, FALSE, max_len, &next_pwd, &new_len ))
        {
            IPasswordBox_put_Password( pb, next_pwd );
            WindowsDeleteString( next_pwd );
            changed = TRUE;
        }
        if (cur_pwd) WindowsDeleteString( cur_pwd );
        IPasswordBox_Release( pb );
        return changed;
    }

    return FALSE;
}

static BOOL is_text_input_element( struct xaml_uielement *elem )
{
    IUnknown *unk = NULL;
    if (!elem || !elem->obj.outer) return FALSE;
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_ITextBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IPasswordBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IAutoSuggestBox, (void **)&unk )) && unk) { IUnknown_Release( unk ); return TRUE; }
    return FALSE;
}

static BOOL bubble_key_event( struct xaml_uielement *target, BOOL is_down, WPARAM wparam, LPARAM lparam )
{
    struct input_key_args *args;
    struct xaml_uielement *chain[XAML_MAX_TREE_DEPTH];
    struct xaml_uielement *cur;
    UINT32 count = 0, i;
    BOOL handled;

    if (!target) return FALSE;
    args = calloc( 1, sizeof(*args) );
    if (!args) return FALSE;
    args->IKeyRoutedEventArgs_iface.lpVtbl = &ika_vtbl;
    args->IKeyRoutedEventArgs2_iface.lpVtbl = &ika2_vtbl;
    args->IKeyRoutedEventArgs3_iface.lpVtbl = &ika3_vtbl;
    args->IRoutedEventArgs_iface.lpVtbl = &ika_routed_vtbl;
    args->ref = 1;
    args->original_source = target->obj.outer;
    if (args->original_source) IInspectable_AddRef( args->original_source );
    args->key = (xaml_virtual_key)wparam;
    args->status.RepeatCount = (UINT32)(lparam & 0xFFFF);
    args->status.ScanCode = (UINT32)((lparam >> 16) & 0xFF);
    args->status.IsExtendedKey = (lparam & (1 << 24)) ? TRUE : FALSE;
    args->status.IsMenuKeyDown = (lparam & (1 << 29)) ? TRUE : FALSE;
    args->status.WasKeyDown = (lparam & (1 << 30)) ? TRUE : FALSE;
    args->status.IsKeyReleased = !is_down;

    for (cur = target; cur && count < XAML_MAX_TREE_DEPTH; cur = cur->parent)
    {
        chain[count++] = cur;
        if (is_open_popup_child( cur )) break;
    }

    /* 1. Tunneling PreviewKeyDown / PreviewKeyUp from root down to target */
    for (i = count; i > 0; i--)
    {
        struct xaml_uielement *e = chain[i - 1];
        IInspectable *keep = e->obj.outer;
        IControlOverrides6 *ov6 = NULL;
        if (keep) IInspectable_AddRef( keep );
        if (is_control_enabled( e ))
        {
            if (!args->handled && keep &&
                SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides6, (void **)&ov6 )) && ov6)
            {
                if (is_down) IControlOverrides6_OnPreviewKeyDown( ov6, &args->IKeyRoutedEventArgs_iface );
                else         IControlOverrides6_OnPreviewKeyUp( ov6, &args->IKeyRoutedEventArgs_iface );
                IControlOverrides6_Release( ov6 );
            }
            fire_added_routed_handlers( e, is_down ? XAML_RE_PREVIEW_KEY_DOWN : XAML_RE_PREVIEW_KEY_UP,
                                        keep, &args->IKeyRoutedEventArgs_iface, args->handled ? TRUE : FALSE );
        }
        if (keep) IInspectable_Release( keep );
    }

    /* 2. Bubbling KeyDown / KeyUp from target up to root */
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *e = chain[i];
        IInspectable *keep = e->obj.outer;
        IControlOverrides *ov = NULL;
        if (keep) IInspectable_AddRef( keep );

        if (is_control_enabled( e ))
        {
            if (!args->handled)
            {
                if (keep && SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides, (void **)&ov )) && ov)
                {
                    if (is_down) IControlOverrides_OnKeyDown( ov, &args->IKeyRoutedEventArgs_iface );
                    else         IControlOverrides_OnKeyUp( ov, &args->IKeyRoutedEventArgs_iface );
                    IControlOverrides_Release( ov );
                }
                if (!args->handled)
                {
                    if (is_down) fire_key_event_list( &e->ev_key_down, keep, &args->IKeyRoutedEventArgs_iface );
                    else         fire_key_event_list( &e->ev_key_up, keep, &args->IKeyRoutedEventArgs_iface );
                }
            }
            fire_added_routed_handlers( e, is_down ? XAML_RE_KEY_DOWN : XAML_RE_KEY_UP,
                                        keep, &args->IKeyRoutedEventArgs_iface, args->handled ? TRUE : FALSE );
        }

        if (keep) IInspectable_Release( keep );
    }

    handled = args->handled ? TRUE : FALSE;
    ika_Release( &args->IKeyRoutedEventArgs_iface );
    return handled;
}

static BOOL bubble_char_event( struct xaml_uielement *target, WCHAR ch, LPARAM lparam )
{
    struct input_char_args *args;
    struct xaml_uielement *cur = target;
    UINT32 depth = 0;
    BOOL handled;

    if (!target) return FALSE;
    args = calloc( 1, sizeof(*args) );
    if (!args) return FALSE;
    args->ICharacterReceivedRoutedEventArgs_iface.lpVtbl = &ica_ch_vtbl;
    args->IRoutedEventArgs_iface.lpVtbl = &ica_ch_r_vtbl;
    args->ref = 1;
    args->original_source = target->obj.outer;
    if (args->original_source) IInspectable_AddRef( args->original_source );
    args->ch = ch;
    args->status.RepeatCount = (UINT32)(lparam & 0xFFFF);
    args->status.ScanCode = (UINT32)((lparam >> 16) & 0xFF);

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        struct xaml_uielement *parent = cur->parent;
        IInspectable *keep = cur->obj.outer;
        IControlOverrides6 *ov6 = NULL;
        if (keep) IInspectable_AddRef( keep );

        if (is_control_enabled( cur ))
        {
            if (!args->handled && keep &&
                SUCCEEDED(IInspectable_QueryInterface( keep, &IID_IControlOverrides6, (void **)&ov6 )) && ov6)
            {
                IControlOverrides6_OnCharacterReceived( ov6, &args->ICharacterReceivedRoutedEventArgs_iface );
                IControlOverrides6_Release( ov6 );
            }
            fire_added_routed_handlers( cur, XAML_RE_CHARACTER_RECEIVED, keep,
                                        &args->ICharacterReceivedRoutedEventArgs_iface, args->handled ? TRUE : FALSE );
        }
        if (keep) IInspectable_Release( keep );
        cur = parent;
        depth++;
    }

    handled = args->handled ? TRUE : FALSE;
    ica_ch_Release( &args->ICharacterReceivedRoutedEventArgs_iface );
    return handled;
}

static void invalidate_for_input( struct xaml_window *win )
{
    const struct xaml_render_backend *rb;
    if (!win) return;
    win->render_dirty = TRUE;
    rb = xaml_get_render_backend();
    if (rb && rb->invalidate_window)
        rb->invalidate_window( win );
    else if (win->hwnd && IsWindow( win->hwnd ))
        InvalidateRect( win->hwnd, NULL, FALSE );
}

/* Scroll nearest scrollable ScrollViewer starting from `start` (chaining up if non-scrollable or at boundary) */
static BOOL scroll_nearest_scrollviewer( struct xaml_window *win, struct xaml_uielement *start,
                                         BOOL horizontal, DOUBLE delta_px )
{
    struct xaml_uielement *cur = start;
    UINT32 depth = 0;

    while (cur && depth < XAML_MAX_TREE_DEPTH)
    {
        IScrollViewer *sv = NULL;
        if (cur->obj.outer &&
            SUCCEEDED(IInspectable_QueryInterface( cur->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
        {
            ScrollMode mode = ScrollMode_Enabled;
            DOUBLE cur_off = 0.0, max_scroll = 0.0, next_off;
            boolean chaining = TRUE;

            if (horizontal)
            {
                IScrollViewer_get_HorizontalScrollMode( sv, &mode );
                IScrollViewer_get_HorizontalOffset( sv, &cur_off );
                IScrollViewer_get_ScrollableWidth( sv, &max_scroll );
                IScrollViewer_get_IsHorizontalScrollChainingEnabled( sv, &chaining );
            }
            else
            {
                IScrollViewer_get_VerticalScrollMode( sv, &mode );
                IScrollViewer_get_VerticalOffset( sv, &cur_off );
                IScrollViewer_get_ScrollableHeight( sv, &max_scroll );
                IScrollViewer_get_IsVerticalScrollChainingEnabled( sv, &chaining );
            }

            if (mode != ScrollMode_Disabled && max_scroll > 0.5)
            {
                next_off = cur_off + delta_px;
                if (next_off < 0.0) next_off = 0.0;
                if (next_off > max_scroll) next_off = max_scroll;
                if (fabs( next_off - cur_off ) > 0.01)
                {
                    if (horizontal) IScrollViewer_ScrollToHorizontalOffset( sv, next_off );
                    else            IScrollViewer_ScrollToVerticalOffset( sv, next_off );
                    IScrollViewer_Release( sv );
                    invalidate_for_input( win );
                    return TRUE;
                }
                if (!chaining)
                {
                    IScrollViewer_Release( sv );
                    return FALSE;
                }
            }
            IScrollViewer_Release( sv );
        }
        cur = cur->parent;
        depth++;
    }
    return FALSE;
}

/* Fallback recursive search for the primary vertically-scrollable ScrollViewer (used for PageUp/Down/Arrow keys) */
static struct xaml_uielement *find_first_vertical_scrollviewer( struct xaml_uielement *elem, UINT32 depth )
{
    struct xaml_uielement *stack_children[64], **children = stack_children;
    UINT32 count, i;
    IScrollViewer *sv = NULL;

    if (!elem || depth >= XAML_MAX_TREE_DEPTH || elem->visibility == Visibility_Collapsed) return NULL;
    if (elem->obj.outer &&
        SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
    {
        ScrollMode vm = ScrollMode_Enabled;
        DOUBLE max_h = 0.0;
        IScrollViewer_get_VerticalScrollMode( sv, &vm );
        IScrollViewer_get_ScrollableHeight( sv, &max_h );
        IScrollViewer_Release( sv );
        if (vm != ScrollMode_Disabled && max_h > 0.5) return elem;
    }

    count = xaml_visual_collect_children( elem, stack_children, ARRAY_SIZE( stack_children ), &children );
    for (i = 0; i < count; i++)
    {
        struct xaml_uielement *found = find_first_vertical_scrollviewer( children[i], depth + 1 );
        if (found)
        {
            if (children != stack_children) free( children );
            return found;
        }
    }
    if (children != stack_children) free( children );
    return NULL;
}

/* ============================================================================
 * Win32 Message Translation Entry Point (Called by render.c HWND Subclass)
 * ============================================================================ */
BOOL xaml_input_handle_window_message( struct xaml_window *win, HWND hwnd, UINT msg,
                                       WPARAM wparam, LPARAM lparam, LRESULT *result )
{
    struct xaml_window_input_state *st;
    struct xaml_uielement *root = NULL;

    if (!win) return FALSE;
    if (win->content)
        root = xaml_uielement_from_inspectable( (IInspectable *)win->content );
    st = get_input_state( win, TRUE );
    if (!st) return FALSE;

    switch (msg)
    {
    case WM_MOUSEMOVE:
    {
        Point pt, local_pt = { 0 };
        struct xaml_uielement *hit, *old_hov, *target;
        pt.X = (FLOAT)(short)LOWORD( lparam );
        pt.Y = (FLOAT)(short)HIWORD( lparam );
        st->last_mouse_pt = pt;
        hit = xaml_input_hit_test( root, pt, &local_pt );
        old_hov = st->hovered;
        set_hovered_element( st, hit, pt );
        target = st->captured ? st->captured : (st->pressed ? st->pressed : hit);
        bubble_pointer_event( st, target, PE_MOVED, pt, 0, PointerUpdateKind_Other, NULL );
        if (st->left_down && st->pressed)
            xaml_buttons_handle_slider_pointer( st->pressed, window_point_to_element( st->pressed, pt ) );
        if (old_hov != st->hovered)
            invalidate_for_input( win );
        return FALSE;
    }

    case WM_MOUSELEAVE:
    {
        if (st->hovered)
        {
            set_hovered_element( st, NULL, st->last_mouse_pt );
            invalidate_for_input( win );
        }
        return FALSE;
    }

    case WM_CAPTURECHANGED:
    {
        if (st->captured)
        {
            struct xaml_uielement *cap = st->captured;
            if (cap->obj.outer) IInspectable_AddRef( cap->obj.outer );
            set_captured_element( st, NULL );
            bubble_pointer_event( st, cap, PE_CAPTURE_LOST, st->last_mouse_pt, 0, PointerUpdateKind_Other, NULL );
            if (cap->obj.outer) IInspectable_Release( cap->obj.outer );
        }
        return FALSE;
    }

    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    {
        Point pt, local_pt = { 0 };
        struct xaml_uielement *hit, *focus_target, *handled_by = NULL;
        xaml_pointer_update_kind kind;

        pt.X = (FLOAT)(short)LOWORD( lparam );
        pt.Y = (FLOAT)(short)HIWORD( lparam );
        st->last_mouse_pt = pt;

        if (msg == WM_LBUTTONDOWN)
        {
            st->left_down = TRUE;
            st->down_pt = pt;
            kind = PointerUpdateKind_LeftButtonPressed;
            SetCapture( hwnd );
        }
        else if (msg == WM_RBUTTONDOWN)
        {
            st->right_down = TRUE;
            kind = PointerUpdateKind_RightButtonPressed;
        }
        else
        {
            st->middle_down = TRUE;
            kind = PointerUpdateKind_MiddleButtonPressed;
        }

        if (GetFocus() != hwnd)
            SetFocus( hwnd );

        hit = xaml_input_hit_test( root, pt, &local_pt );

        /* Dismiss open light-dismiss Popups if click landed outside them */
        if (msg == WM_LBUTTONDOWN && xaml_popup_dismiss_light_dismiss( hit ))
        {
            /* Re-hit-test main tree after light-dismiss if hit was outside popup */
            hit = xaml_input_hit_test( root, pt, &local_pt );
        }

        set_hovered_element( st, hit, pt );
        if (msg == WM_LBUTTONDOWN)
            set_pressed_element( st, hit );

        focus_target = find_focus_target( hit );
        set_focused_element( st, focus_target );

        bubble_pointer_event( st, hit, PE_PRESSED, pt, 0, kind, &handled_by );

        if (msg == WM_LBUTTONDOWN && hit)
        {
            struct xaml_uielement *btn = find_ancestor_button( hit );
            if (btn && xaml_buttons_get_click_mode( btn ) == ClickMode_Press &&
                (!handled_by || !element_is_ancestor_or_same( btn, handled_by ) || handled_by == btn))
            {
                invoke_button_click( btn );
            }
            xaml_buttons_handle_slider_pointer( hit, local_pt );
        }

        invalidate_for_input( win );
        return FALSE;
    }

    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    {
        Point pt, local_pt = { 0 };
        struct xaml_uielement *hit, *release_target, *handled_by = NULL;
        struct xaml_uielement *was_pressed = NULL, *was_captured = NULL;
        xaml_pointer_update_kind kind;
        BOOL handled;

        pt.X = (FLOAT)(short)LOWORD( lparam );
        pt.Y = (FLOAT)(short)HIWORD( lparam );
        st->last_mouse_pt = pt;

        if (msg == WM_LBUTTONUP)
        {
            st->left_down = FALSE;
            kind = PointerUpdateKind_LeftButtonReleased;
            was_pressed = st->pressed;
            if (was_pressed && was_pressed->obj.outer)
                IInspectable_AddRef( was_pressed->obj.outer );
            was_captured = st->captured;
            if (was_captured && was_captured->obj.outer)
                IInspectable_AddRef( was_captured->obj.outer );
        }
        else if (msg == WM_RBUTTONUP)
        {
            st->right_down = FALSE;
            kind = PointerUpdateKind_RightButtonReleased;
        }
        else
        {
            st->middle_down = FALSE;
            kind = PointerUpdateKind_MiddleButtonReleased;
        }

        hit = xaml_input_hit_test( root, pt, &local_pt );
        set_hovered_element( st, hit, pt );

        release_target = was_captured ? was_captured : (hit ? hit : was_pressed);
        handled = bubble_pointer_event( st, release_target, PE_RELEASED, pt, 0, kind, &handled_by );

        if (msg == WM_RBUTTONUP && hit)
        {
            bubble_right_tapped_event( hit, pt );
        }

        if (msg == WM_LBUTTONUP)
        {
            if (GetCapture() == hwnd) ReleaseCapture();
            set_captured_element( st, NULL );
            if (was_pressed && hit)
            {
                struct xaml_uielement *pressed_btn = find_ancestor_button( was_pressed );
                struct xaml_uielement *hit_btn = find_ancestor_button( hit );
                FLOAT dx = pt.X - st->down_pt.X;
                FLOAT dy = pt.Y - st->down_pt.Y;
                BOOL is_tap = (was_pressed == hit ||
                               element_is_ancestor_or_same( was_pressed, hit ) ||
                               element_is_ancestor_or_same( hit, was_pressed ) ||
                               (pressed_btn && pressed_btn == hit_btn) ||
                               (dx * dx + dy * dy <= 144.0f));
                BOOL tapped_handled = FALSE;

                if (is_tap)
                    tapped_handled = bubble_tapped_event( hit, pt );

                if (pressed_btn && pressed_btn == hit_btn &&
                    xaml_buttons_get_click_mode( pressed_btn ) == ClickMode_Release)
                {
                    /* Fire Click unless a strict descendant inside the button handled PointerReleased */
                    BOOL child_handled = (handled && handled_by && handled_by != pressed_btn &&
                                          element_is_ancestor_or_same( pressed_btn, handled_by ));
                    if (!child_handled)
                        invoke_button_click( pressed_btn );
                }
                else if (!handled && !tapped_handled && is_tap)
                {
                    if (!xaml_flyout_handle_menu_item_click( hit ) &&
                        !xaml_buttons_handle_toggle_switch_click( hit ))
                    {
                        xaml_items_handle_click( hit );
                    }
                }

                /* If user clicked QueryButton or the QueryIcon area on the right side of an AutoSuggestBox, submit query */
                if (is_tap)
                {
                    struct xaml_uielement *asb = find_ancestor_autosuggestbox( hit );
                    if (asb)
                    {
                        BOOL do_submit = FALSE;
                        if (pressed_btn && pressed_btn == hit_btn && element_has_name( pressed_btn, L"QueryButton" ))
                        {
                            do_submit = TRUE;
                        }
                        else if (!pressed_btn)
                        {
                            Point asb_pt = window_point_to_element( asb, pt );
                            FLOAT asb_w = asb->final_rect.Width > 0.0f ? asb->final_rect.Width : asb->render_size.Width;
                            if (asb_w > 48.0f && asb_pt.X >= asb_w - 34.0f)
                                do_submit = TRUE;
                        }
                        if (do_submit)
                        {
                            sync_autosuggestbox_text_from_textbox( asb );
                            xaml_autosuggestbox_submit_query( asb, NULL );
                        }
                    }
                }
            }
            set_pressed_element( st, NULL );
            if (was_pressed && was_pressed->obj.outer)
                IInspectable_Release( was_pressed->obj.outer );
            if (was_captured && was_captured->obj.outer)
                IInspectable_Release( was_captured->obj.outer );
        }

        invalidate_for_input( win );
        return FALSE;
    }

    case WM_LBUTTONDBLCLK:
    {
        Point pt;
        struct xaml_uielement *hit;
        pt.X = (FLOAT)(short)LOWORD( lparam );
        pt.Y = (FLOAT)(short)HIWORD( lparam );
        st->last_mouse_pt = pt;
        hit = xaml_input_hit_test( root, pt, NULL );
        if (hit)
        {
            bubble_double_tapped_event( hit, pt );
            invalidate_for_input( win );
        }
        return FALSE;
    }

    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    {
        POINT spt;
        Point pt;
        INT32 delta = (short)HIWORD( wparam );
        BOOL horizontal = (msg == WM_MOUSEHWHEEL) || ((GetKeyState( VK_SHIFT ) & 0x8000) != 0);
        struct xaml_uielement *hit;
        BOOL handled;

        spt.x = (short)LOWORD( lparam );
        spt.y = (short)HIWORD( lparam );
        ScreenToClient( hwnd, &spt );
        pt.X = (FLOAT)spt.x;
        pt.Y = (FLOAT)spt.y;
        st->last_mouse_pt = pt;

        hit = hit_test_window( root, pt, NULL, TRUE );
        handled = bubble_pointer_event( st, hit, PE_WHEEL, pt, delta, PointerUpdateKind_Other, NULL );
        if (!handled)
        {
            DOUBLE step = ((DOUBLE)delta / 120.0) * 96.0;
            DOUBLE dpx = horizontal ? step : -step;
            if (!scroll_nearest_scrollviewer( win, hit, horizontal, dpx ) && !horizontal && root)
            {
                struct xaml_uielement *primary = find_first_vertical_scrollviewer( root, 0 );
                if (primary) scroll_nearest_scrollviewer( win, primary, FALSE, dpx );
            }
        }
        return FALSE;
    }

    case WM_KEYDOWN:
    {
        struct xaml_uielement *target = st->focused ? st->focused : root;
        BOOL handled = bubble_key_event( target, TRUE, wparam, lparam );
        if (!handled)
        {
            if (wparam == VK_ESCAPE)
            {
                struct xaml_uielement *asb = st->focused ? find_ancestor_autosuggestbox( st->focused ) : NULL;
                if (asb && xaml_autosuggestbox_handle_key( asb, wparam ))
                    invalidate_for_input( win );
                else if (xaml_popup_dismiss_light_dismiss( NULL ))
                    invalidate_for_input( win );
            }
            else if (wparam == VK_RETURN && st->focused)
            {
                struct xaml_uielement *asb = find_ancestor_autosuggestbox( st->focused );
                if (asb)
                {
                    sync_autosuggestbox_text_from_textbox( asb );
                    if (!xaml_autosuggestbox_handle_key( asb, wparam ))
                        xaml_autosuggestbox_submit_query( asb, NULL );
                    invalidate_for_input( win );
                }
                else
                {
                    struct xaml_uielement *btn = find_ancestor_button( st->focused );
                    if (btn)
                    {
                        invoke_button_click( btn );
                        invalidate_for_input( win );
                    }
                }
            }
            else if ((wparam == VK_DOWN || wparam == VK_UP) && st->focused &&
                     find_ancestor_autosuggestbox( st->focused ))
            {
                struct xaml_uielement *asb = find_ancestor_autosuggestbox( st->focused );
                if (xaml_autosuggestbox_handle_key( asb, wparam ))
                    invalidate_for_input( win );
            }
            else if (wparam == VK_SPACE && st->focused && !is_text_input_element( st->focused ))
            {
                struct xaml_uielement *btn = find_ancestor_button( st->focused );
                if (btn)
                {
                    invoke_button_click( btn );
                    invalidate_for_input( win );
                }
            }
            else if (!is_text_input_element( st->focused ) &&
                     (wparam == VK_DOWN || wparam == VK_UP || wparam == VK_NEXT || wparam == VK_PRIOR))
            {
                DOUBLE dpx = (wparam == VK_DOWN) ? 64.0 : (wparam == VK_UP) ? -64.0 :
                             (wparam == VK_NEXT) ? 400.0 : -400.0;
                if (!scroll_nearest_scrollviewer( win, target, FALSE, dpx ) && root)
                {
                    struct xaml_uielement *primary = find_first_vertical_scrollviewer( root, 0 );
                    if (primary) scroll_nearest_scrollviewer( win, primary, FALSE, dpx );
                }
            }
        }
        return FALSE;
    }

    case WM_KEYUP:
    {
        struct xaml_uielement *target = st->focused ? st->focused : root;
        bubble_key_event( target, FALSE, wparam, lparam );
        return FALSE;
    }

    case WM_CHAR:
    {
        struct xaml_uielement *target = st->focused ? st->focused : root;
        BOOL char_handled = bubble_char_event( target, (WCHAR)wparam, lparam );
        if (!char_handled && st->focused && handle_text_input_char( st->focused, (WCHAR)wparam ))
        {
            invalidate_for_input( win );
            if (result) *result = 0;
            return TRUE;
        }
        return FALSE;
    }

    default:
        break;
    }

    return FALSE;
}
