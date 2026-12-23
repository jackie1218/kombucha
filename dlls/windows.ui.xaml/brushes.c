/* WinRT Windows.UI.Xaml.Media & Media.Imaging Implementation
 * (Brushes, XamlCompositionBrushBase, Imaging, Transforms, VisualTreeHelper,
 *  CompositionTarget, FontFamily, LoadedImageSurface, Shadow, XamlLight)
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
#include "robuffer.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * Shared DP & Completed IAsyncAction Helpers
 * ============================================================================ */
IDependencyProperty *xaml_media_register_dp( const WCHAR *owner, const WCHAR *name,
                                             IInspectable *def_val, BOOL attached )
{
    TypeName pt = { NULL, TypeKind_Primitive };
    TypeName ot = { NULL, TypeKind_Metadata };
    struct xaml_dp *dp;

    if (owner) WindowsCreateString( owner, wcslen( owner ), &ot.Name );
    dp = xaml_dp_register_internal( XAML_DP_NONE, name, owner, pt, ot, def_val, NULL, attached );
    if (ot.Name) WindowsDeleteString( ot.Name );
    if (def_val) IInspectable_Release( def_val );
    return dp ? &dp->IDependencyProperty_iface : NULL;
}

HRESULT xaml_media_get_dp( IDependencyProperty *dp, IDependencyProperty **out )
{
    if (!out) return E_POINTER;
    *out = dp;
    if (*out) IDependencyProperty_AddRef( *out );
    return dp ? S_OK : E_FAIL;
}

/* Completed IAsyncAction */
struct xaml_completed_action
{
    IAsyncAction IAsyncAction_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    IAsyncActionCompletedHandler *handler;
};

static inline struct xaml_completed_action *ca_from_aa( IAsyncAction *i )
{ return CONTAINING_RECORD( i, struct xaml_completed_action, IAsyncAction_iface ); }

static HRESULT WINAPI ca_QI( IAsyncAction *i, REFIID r, void **o )
{
    struct xaml_completed_action *impl = ca_from_aa( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IAsyncAction ))
    { *o = &impl->IAsyncAction_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IAsyncInfo ))
    { *o = &impl->IAsyncInfo_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ca_AddRef( IAsyncAction *i ) { return InterlockedIncrement( &ca_from_aa( i )->ref ); }
static ULONG WINAPI ca_Release( IAsyncAction *i )
{
    struct xaml_completed_action *impl = ca_from_aa( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI ca_GetIids( IAsyncAction *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ca_GetRuntimeClassName( IAsyncAction *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Foundation.IAsyncAction", 31, n ); }
static HRESULT WINAPI ca_GetTrustLevel( IAsyncAction *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI ca_put_Completed( IAsyncAction *i, IAsyncActionCompletedHandler *h )
{
    struct xaml_completed_action *impl = ca_from_aa( i );
    if (impl->handler) IAsyncActionCompletedHandler_Release( impl->handler );
    impl->handler = h;
    if (h)
    {
        IAsyncActionCompletedHandler_AddRef( h );
        IAsyncActionCompletedHandler_Invoke( h, i, Completed );
    }
    return S_OK;
}
static HRESULT WINAPI ca_get_Completed( IAsyncAction *i, IAsyncActionCompletedHandler **h )
{
    struct xaml_completed_action *impl = ca_from_aa( i );
    if (!h) return E_POINTER;
    *h = impl->handler;
    if (*h) IAsyncActionCompletedHandler_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI ca_GetResults( IAsyncAction *i ) { return S_OK; }
static const IAsyncActionVtbl ca_vtbl =
{ ca_QI, ca_AddRef, ca_Release, ca_GetIids, ca_GetRuntimeClassName, ca_GetTrustLevel, ca_put_Completed, ca_get_Completed, ca_GetResults };

DEFINE_IINSPECTABLE_( cai, IAsyncInfo, struct xaml_completed_action, ca_from_ai_wrap, IAsyncInfo_iface, &impl->IAsyncAction_iface )
static HRESULT WINAPI cai_get_Id( IAsyncInfo *i, UINT32 *id ) { *id = 1; return S_OK; }
static HRESULT WINAPI cai_get_Status( IAsyncInfo *i, AsyncStatus *s ) { *s = Completed; return S_OK; }
static HRESULT WINAPI cai_get_ErrorCode( IAsyncInfo *i, HRESULT *hr ) { *hr = S_OK; return S_OK; }
static HRESULT WINAPI cai_Cancel( IAsyncInfo *i ) { return S_OK; }
static HRESULT WINAPI cai_Close( IAsyncInfo *i ) { return S_OK; }
static const IAsyncInfoVtbl cai_vtbl =
{ cai_QueryInterface, cai_AddRef, cai_Release, cai_GetIids, cai_GetRuntimeClassName, cai_GetTrustLevel, cai_get_Id, cai_get_Status, cai_get_ErrorCode, cai_Cancel, cai_Close };

HRESULT xaml_media_create_completed_action( IAsyncAction **out )
{
    struct xaml_completed_action *a;
    if (!out) return E_POINTER;
    a = calloc( 1, sizeof(*a) );
    if (!a) return E_OUTOFMEMORY;
    a->IAsyncAction_iface.lpVtbl = &ca_vtbl;
    a->IAsyncInfo_iface.lpVtbl = &cai_vtbl;
    a->ref = 1;
    *out = &a->IAsyncAction_iface;
    return S_OK;
}

/* ============================================================================
 * Collections: DoubleCollection, GradientStopCollection, UIElement/DO Vectors
 * ============================================================================ */
static inline BOOL double_eq( DOUBLE a, DOUBLE b ) { return a == b; }
DEFINE_XAML_VAL_VECTOR( dblcol, DOUBLE, IVector_DOUBLE, IVectorView_DOUBLE, IIterable_DOUBLE, IIterator_DOUBLE,
                        double_eq, RuntimeClass_Windows_UI_Xaml_Media_DoubleCollection )

DEFINE_XAML_COM_VECTOR( gscol, IGradientStop, IVector_GradientStop, IVectorView_GradientStop,
                        IIterable_GradientStop, IIterator_GradientStop,
                        RuntimeClass_Windows_UI_Xaml_Media_GradientStopCollection )

DEFINE_XAML_COM_VECTOR( uievec, IUIElement, IVector_UIElement, IVectorView_UIElement,
                        IIterable_UIElement, IIterator_UIElement,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.UIElement>" )

DEFINE_XAML_COM_VECTOR( dovec, IDependencyObject, IVector_DependencyObject, IVectorView_DependencyObject,
                        IIterable_DependencyObject, IIterator_DependencyObject,
                        L"Windows.Foundation.Collections.IVector`1<Windows.UI.Xaml.DependencyObject>" )

HRESULT xaml_media_create_double_collection( IVector_DOUBLE **out ) { return dblcol_create( out ); }
HRESULT xaml_media_create_uielement_vector( IVector_UIElement **out ) { return uievec_create( out ); }
HRESULT xaml_media_create_depobj_vector( IVector_DependencyObject **out ) { return dovec_create( out ); }

/* DoubleCollection & GradientStopCollection activation factories */
static HRESULT WINAPI dblcol_f_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI dblcol_f_Activate( IActivationFactory *i, IInspectable **out )
{
    IVector_DOUBLE *v = NULL;
    HRESULT hr = dblcol_create( &v );
    *out = (IInspectable *)v;
    return hr;
}
static const IActivationFactoryVtbl dblcol_f_vtbl =
{ dblcol_f_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, dblcol_f_Activate };
static IActivationFactory dblcol_factory = { &dblcol_f_vtbl };

static HRESULT WINAPI gscol_f_Activate( IActivationFactory *i, IInspectable **out )
{
    IVector_GradientStop *v = NULL;
    HRESULT hr = gscol_create( &v );
    *out = (IInspectable *)v;
    return hr;
}
static const IActivationFactoryVtbl gscol_f_vtbl =
{ dblcol_f_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, gscol_f_Activate };
static IActivationFactory gscol_factory = { &gscol_f_vtbl };

/* ============================================================================
 * Dependency Properties for Media & Imaging
 * ============================================================================ */
static IDependencyProperty *dp_brush_opacity;
static IDependencyProperty *dp_brush_transform;
static IDependencyProperty *dp_brush_relative_transform;
static IDependencyProperty *dp_scb_color;
static IDependencyProperty *dp_gs_color;
static IDependencyProperty *dp_gs_offset;
static IDependencyProperty *dp_gb_spread_method;
static IDependencyProperty *dp_gb_mapping_mode;
static IDependencyProperty *dp_gb_color_interp_mode;
static IDependencyProperty *dp_gb_gradient_stops;
static IDependencyProperty *dp_lgb_start_point;
static IDependencyProperty *dp_lgb_end_point;
static IDependencyProperty *dp_tb_align_x;
static IDependencyProperty *dp_tb_align_y;
static IDependencyProperty *dp_tb_stretch;
static IDependencyProperty *dp_ib_image_source;
static IDependencyProperty *dp_xcbb_fallback_color;
static IDependencyProperty *dp_ab_bg_source;
static IDependencyProperty *dp_ab_tint_color;
static IDependencyProperty *dp_ab_tint_opacity;
static IDependencyProperty *dp_ab_tint_transition_duration;
static IDependencyProperty *dp_ab_always_use_fallback;
static IDependencyProperty *dp_ab_tint_luminosity_opacity;
static IDependencyProperty *dp_bs_pixel_width;
static IDependencyProperty *dp_bs_pixel_height;
static IDependencyProperty *dp_bi_create_options;
static IDependencyProperty *dp_bi_uri_source;
static IDependencyProperty *dp_bi_decode_pixel_width;
static IDependencyProperty *dp_bi_decode_pixel_height;
static IDependencyProperty *dp_bi_decode_pixel_type;
static IDependencyProperty *dp_bi_is_animated;
static IDependencyProperty *dp_bi_is_playing;
static IDependencyProperty *dp_bi_auto_play;
static IDependencyProperty *dp_svg_uri_source;
static IDependencyProperty *dp_svg_raster_w;
static IDependencyProperty *dp_svg_raster_h;
static IDependencyProperty *dp_ct_center_x;
static IDependencyProperty *dp_ct_center_y;
static IDependencyProperty *dp_ct_scale_x;
static IDependencyProperty *dp_ct_scale_y;
static IDependencyProperty *dp_ct_skew_x;
static IDependencyProperty *dp_ct_skew_y;
static IDependencyProperty *dp_ct_rotation;
static IDependencyProperty *dp_ct_translate_x;
static IDependencyProperty *dp_ct_translate_y;
static IDependencyProperty *dp_tt_x;
static IDependencyProperty *dp_tt_y;
static IDependencyProperty *dp_st_center_x;
static IDependencyProperty *dp_st_center_y;
static IDependencyProperty *dp_st_scale_x;
static IDependencyProperty *dp_st_scale_y;
static IDependencyProperty *dp_rt_center_x;
static IDependencyProperty *dp_rt_center_y;
static IDependencyProperty *dp_rt_angle;
static IDependencyProperty *dp_mt_matrix;

/* ============================================================================
 * Brush Hierarchy: Brush, SolidColorBrush, GradientBrush, LinearGradientBrush,
 *                  TileBrush, ImageBrush, XamlCompositionBrushBase, AcrylicBrush
 * ============================================================================ */
struct xaml_brush
{
    struct xaml_object obj;
    IBrush IBrush_iface;
    IBrushOverrides2 IBrushOverrides2_iface;
    ISolidColorBrush ISolidColorBrush_iface;
    IGradientBrush IGradientBrush_iface;
    ILinearGradientBrush ILinearGradientBrush_iface;
    ITileBrush ITileBrush_iface;
    IImageBrush IImageBrush_iface;
    IXamlCompositionBrushBase IXamlCompositionBrushBase_iface;
    IXamlCompositionBrushBaseOverrides IXamlCompositionBrushBaseOverrides_iface;
    IXamlCompositionBrushBaseProtected IXamlCompositionBrushBaseProtected_iface;
    IAcrylicBrush IAcrylicBrush_iface;
    IAcrylicBrush2 IAcrylicBrush2_iface;

    /* Brush base */
    DOUBLE opacity;
    ITransform *transform;
    ITransform *relative_transform;

    /* SolidColorBrush */
    Color color;

    /* GradientBrush / LinearGradientBrush */
    GradientSpreadMethod spread_method;
    BrushMappingMode mapping_mode;
    ColorInterpolationMode color_interp_mode;
    IVector_GradientStop *gradient_stops;
    Point start_point;
    Point end_point;

    /* TileBrush / ImageBrush */
    AlignmentX align_x;
    AlignmentY align_y;
    Stretch stretch;
    IImageSource *image_source;
    struct xaml_event_list ev_image_failed;
    struct xaml_event_list ev_image_opened;

    /* XamlCompositionBrushBase */
    Color fallback_color;
    ICompositionBrush *composition_brush;
    ILoadedImageSurface *associated_surface;
    BOOL is_connected;

    /* AcrylicBrush */
    AcrylicBackgroundSource bg_source;
    Color tint_color;
    DOUBLE tint_opacity;
    TimeSpan tint_transition_duration;
    boolean always_use_fallback;
    IReference_DOUBLE *tint_luminosity_opacity;
};

static inline struct xaml_brush *brush_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_brush, obj ); }

static HRESULT brush_qi_hook( struct xaml_object *obj, REFIID riid, void **out )
{
    struct xaml_brush *b = brush_from_obj( obj );
    if (IsEqualGUID( riid, &IID_IBrush )) { *out = &b->IBrush_iface; return S_OK; }
    if (IsEqualGUID( riid, &IID_IBrushOverrides2 )) { *out = &b->IBrushOverrides2_iface; return S_OK; }
    if (obj->class_id == XAML_CLASS_SOLID_COLOR_BRUSH && IsEqualGUID( riid, &IID_ISolidColorBrush ))
    { *out = &b->ISolidColorBrush_iface; return S_OK; }
    if ((obj->class_id == XAML_CLASS_GRADIENT_BRUSH || obj->class_id == XAML_CLASS_LINEAR_GRADIENT_BRUSH) &&
        IsEqualGUID( riid, &IID_IGradientBrush ))
    { *out = &b->IGradientBrush_iface; return S_OK; }
    if (obj->class_id == XAML_CLASS_LINEAR_GRADIENT_BRUSH && IsEqualGUID( riid, &IID_ILinearGradientBrush ))
    { *out = &b->ILinearGradientBrush_iface; return S_OK; }
    if ((obj->class_id == XAML_CLASS_TILE_BRUSH || obj->class_id == XAML_CLASS_IMAGE_BRUSH) &&
        IsEqualGUID( riid, &IID_ITileBrush ))
    { *out = &b->ITileBrush_iface; return S_OK; }
    if (obj->class_id == XAML_CLASS_IMAGE_BRUSH && IsEqualGUID( riid, &IID_IImageBrush ))
    { *out = &b->IImageBrush_iface; return S_OK; }
    if (obj->class_id == XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE || obj->class_id == XAML_CLASS_ACRYLIC_BRUSH)
    {
        if (IsEqualGUID( riid, &IID_IXamlCompositionBrushBase )) { *out = &b->IXamlCompositionBrushBase_iface; return S_OK; }
        if (IsEqualGUID( riid, &IID_IXamlCompositionBrushBaseOverrides )) { *out = &b->IXamlCompositionBrushBaseOverrides_iface; return S_OK; }
        if (IsEqualGUID( riid, &IID_IXamlCompositionBrushBaseProtected )) { *out = &b->IXamlCompositionBrushBaseProtected_iface; return S_OK; }
    }
    if (obj->class_id == XAML_CLASS_ACRYLIC_BRUSH)
    {
        if (IsEqualGUID( riid, &IID_IAcrylicBrush )) { *out = &b->IAcrylicBrush_iface; return S_OK; }
        if (IsEqualGUID( riid, &IID_IAcrylicBrush2 )) { *out = &b->IAcrylicBrush2_iface; return S_OK; }
    }
    return E_NOINTERFACE;
}

static void imgb_on_source_loaded( void *ctx, BOOL succeeded )
{
    struct xaml_brush *b = ctx;
    struct xaml_window *win;
    if (!b) return;
    if (succeeded)
        xaml_ctrl_fire_routed_event( &b->ev_image_opened, b->obj.outer );
    else
        xaml_ctrl_fire_exception_routed_event( &b->ev_image_failed, b->obj.outer, L"Image load failed" );
    win = xaml_get_current_window();
    if (win) xaml_window_schedule_render( win, FALSE );
}

static void brush_destroy_hook( struct xaml_object *obj )
{
    struct xaml_brush *b = brush_from_obj( obj );
    if (b->transform) ITransform_Release( b->transform );
    if (b->relative_transform) ITransform_Release( b->relative_transform );
    if (b->gradient_stops) IVector_GradientStop_Release( b->gradient_stops );
    if (b->image_source)
    {
        xaml_image_source_unsubscribe( b->image_source, imgb_on_source_loaded, b );
        IImageSource_Release( b->image_source );
    }
    if (b->composition_brush) ICompositionBrush_Release( b->composition_brush );
    if (b->associated_surface) ILoadedImageSurface_Release( b->associated_surface );
    if (b->tint_luminosity_opacity) IReference_DOUBLE_Release( b->tint_luminosity_opacity );
    xaml_event_list_destroy( &b->ev_image_failed );
    xaml_event_list_destroy( &b->ev_image_opened );
}

static HRESULT WINAPI imgb_put_ImageSource( IImageBrush *i, IImageSource *v );

static BOOL brush_unbox_point( IInspectable *val, Point *out )
{
    IPropertyValue *pv = NULL;
    HSTRING s = NULL;
    if (!val || !out) return FALSE;
    if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IPropertyValue, (void **)&pv )) && pv)
    {
        HRESULT hr = IPropertyValue_GetPoint( pv, out );
        IPropertyValue_Release( pv );
        if (SUCCEEDED(hr)) return TRUE;
    }
    if (SUCCEEDED(xaml_unbox_string( val, &s )) && s)
    {
        const WCHAR *p = WindowsGetStringRawBuffer( s, NULL );
        WCHAR *end1 = NULL, *end2 = NULL;
        double x, y;
        BOOL ok = FALSE;
        if (p)
        {
            x = wcstod( p, &end1 );
            if (end1 && end1 != p)
            {
                while (*end1 == ' ' || *end1 == ',' || *end1 == '\t') end1++;
                y = wcstod( end1, &end2 );
                if (end2 && end2 != end1)
                {
                    out->X = (FLOAT)x;
                    out->Y = (FLOAT)y;
                    ok = TRUE;
                }
            }
        }
        WindowsDeleteString( s );
        return ok;
    }
    return FALSE;
}

static HRESULT brush_set_prop_hook( struct xaml_object *obj, const WCHAR *name, IInspectable *value )
{
    struct xaml_brush *b = brush_from_obj( obj );
    if (!wcscmp( name, L"Opacity" ))
    {
        DOUBLE d = 1.0;
        if (SUCCEEDED(xaml_unbox_double( value, &d ))) { b->opacity = d; return S_OK; }
    }
    if (!wcscmp( name, L"Color" ) && obj->class_id == XAML_CLASS_SOLID_COLOR_BRUSH)
    {
        Color c;
        if (SUCCEEDED(xaml_unbox_color( value, &c ))) { b->color = c; return S_OK; }
    }
    if (!wcscmp( name, L"ImageSource" ) && obj->class_id == XAML_CLASS_IMAGE_BRUSH)
    {
        IImageSource *src = NULL;
        if (SUCCEEDED(xaml_unbox_image_source( value, &src )))
        {
            imgb_put_ImageSource( &b->IImageBrush_iface, src );
            if (src) IImageSource_Release( src );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"Stretch" ) &&
        (obj->class_id == XAML_CLASS_TILE_BRUSH || obj->class_id == XAML_CLASS_IMAGE_BRUSH))
    {
        Stretch st;
        if (SUCCEEDED(xaml_unbox_stretch( value, &st )))
        {
            struct xaml_window *win = xaml_get_current_window();
            b->stretch = st;
            if (win) xaml_window_schedule_render( win, FALSE );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"AlignmentX" ) &&
        (obj->class_id == XAML_CLASS_TILE_BRUSH || obj->class_id == XAML_CLASS_IMAGE_BRUSH))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( value, &i32 ))) { b->align_x = (AlignmentX)i32; return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( value, &s )) && s)
        {
            const WCHAR *str = WindowsGetStringRawBuffer( s, NULL );
            if (str && !_wcsicmp( str, L"Left" )) b->align_x = AlignmentX_Left;
            else if (str && !_wcsicmp( str, L"Right" )) b->align_x = AlignmentX_Right;
            else b->align_x = AlignmentX_Center;
            WindowsDeleteString( s );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"AlignmentY" ) &&
        (obj->class_id == XAML_CLASS_TILE_BRUSH || obj->class_id == XAML_CLASS_IMAGE_BRUSH))
    {
        INT32 i32; HSTRING s = NULL;
        if (SUCCEEDED(xaml_unbox_int32( value, &i32 ))) { b->align_y = (AlignmentY)i32; return S_OK; }
        if (SUCCEEDED(xaml_unbox_string( value, &s )) && s)
        {
            const WCHAR *str = WindowsGetStringRawBuffer( s, NULL );
            if (str && !_wcsicmp( str, L"Top" )) b->align_y = AlignmentY_Top;
            else if (str && !_wcsicmp( str, L"Bottom" )) b->align_y = AlignmentY_Bottom;
            else b->align_y = AlignmentY_Center;
            WindowsDeleteString( s );
            return S_OK;
        }
    }
    if (!wcscmp( name, L"FallbackColor" ) &&
        (obj->class_id == XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE || obj->class_id == XAML_CLASS_ACRYLIC_BRUSH))
    {
        Color c;
        if (SUCCEEDED(xaml_unbox_color( value, &c ))) { b->fallback_color = c; return S_OK; }
    }
    if (!wcscmp( name, L"TintColor" ) && obj->class_id == XAML_CLASS_ACRYLIC_BRUSH)
    {
        Color c;
        if (SUCCEEDED(xaml_unbox_color( value, &c ))) { b->tint_color = c; return S_OK; }
    }
    if (!wcscmp( name, L"TintOpacity" ) && obj->class_id == XAML_CLASS_ACRYLIC_BRUSH)
    {
        DOUBLE d = 0.8;
        if (SUCCEEDED(xaml_unbox_double( value, &d ))) { b->tint_opacity = d; return S_OK; }
    }
    if ((obj->class_id == XAML_CLASS_GRADIENT_BRUSH || obj->class_id == XAML_CLASS_LINEAR_GRADIENT_BRUSH))
    {
        if (!wcscmp( name, L"StartPoint" ))
        {
            Point pt;
            if (brush_unbox_point( value, &pt )) { b->start_point = pt; return S_OK; }
        }
        if (!wcscmp( name, L"EndPoint" ))
        {
            Point pt;
            if (brush_unbox_point( value, &pt )) { b->end_point = pt; return S_OK; }
        }
        if (!wcscmp( name, L"MappingMode" ))
        {
            INT32 i32; HSTRING s = NULL;
            if (SUCCEEDED(xaml_unbox_int32( value, &i32 ))) { b->mapping_mode = (BrushMappingMode)i32; return S_OK; }
            if (SUCCEEDED(xaml_unbox_string( value, &s )) && s)
            {
                const WCHAR *str = WindowsGetStringRawBuffer( s, NULL );
                b->mapping_mode = (str && !_wcsicmp( str, L"Absolute" )) ? BrushMappingMode_Absolute : BrushMappingMode_RelativeToBoundingBox;
                WindowsDeleteString( s );
                return S_OK;
            }
        }
        if (!wcscmp( name, L"SpreadMethod" ))
        {
            INT32 i32; HSTRING s = NULL;
            if (SUCCEEDED(xaml_unbox_int32( value, &i32 ))) { b->spread_method = (GradientSpreadMethod)i32; return S_OK; }
            if (SUCCEEDED(xaml_unbox_string( value, &s )) && s)
            {
                const WCHAR *str = WindowsGetStringRawBuffer( s, NULL );
                if (str && !_wcsicmp( str, L"Reflect" )) b->spread_method = GradientSpreadMethod_Reflect;
                else if (str && !_wcsicmp( str, L"Repeat" )) b->spread_method = GradientSpreadMethod_Repeat;
                else b->spread_method = GradientSpreadMethod_Pad;
                WindowsDeleteString( s );
                return S_OK;
            }
        }
        if (!wcscmp( name, L"GradientStops" ))
        {
            IVector_GradientStop *v = NULL;
            if (!value || SUCCEEDED(IInspectable_QueryInterface( value, &IID_IVector_GradientStop, (void **)&v )))
            {
                if (b->gradient_stops) IVector_GradientStop_Release( b->gradient_stops );
                b->gradient_stops = v;
                return S_OK;
            }
        }
    }
    return E_NOTIMPL;
}

static HRESULT brush_get_prop_hook( struct xaml_object *obj, const WCHAR *name, IInspectable **value )
{
    struct xaml_brush *b = brush_from_obj( obj );
    if (!wcscmp( name, L"Opacity" )) return xaml_box_double( b->opacity, value );
    if (!wcscmp( name, L"Color" ) && obj->class_id == XAML_CLASS_SOLID_COLOR_BRUSH)
        return xaml_box_color( b->color, value );
    if (!wcscmp( name, L"GradientStops" ) &&
        (obj->class_id == XAML_CLASS_GRADIENT_BRUSH || obj->class_id == XAML_CLASS_LINEAR_GRADIENT_BRUSH))
    {
        if (!b->gradient_stops) gscol_create( &b->gradient_stops );
        *value = (IInspectable *)b->gradient_stops;
        if (*value) IInspectable_AddRef( *value );
        return S_OK;
    }
    if (!wcscmp( name, L"ImageSource" ) && obj->class_id == XAML_CLASS_IMAGE_BRUSH)
    {
        *value = (IInspectable *)b->image_source;
        if (*value) IInspectable_AddRef( *value );
        return S_OK;
    }
    if (!wcscmp( name, L"Stretch" ) &&
        (obj->class_id == XAML_CLASS_TILE_BRUSH || obj->class_id == XAML_CLASS_IMAGE_BRUSH))
        return xaml_box_int32( (INT32)b->stretch, value );
    if (!wcscmp( name, L"FallbackColor" ) &&
        (obj->class_id == XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE || obj->class_id == XAML_CLASS_ACRYLIC_BRUSH))
        return xaml_box_color( b->fallback_color, value );
    return E_NOTIMPL;
}

static HRESULT brush_add_child_hook( struct xaml_object *obj, IInspectable *child )
{
    struct xaml_brush *b = brush_from_obj( obj );
    if (obj->class_id == XAML_CLASS_GRADIENT_BRUSH || obj->class_id == XAML_CLASS_LINEAR_GRADIENT_BRUSH)
    {
        IGradientStop *gs = NULL;
        if (child && SUCCEEDED(IInspectable_QueryInterface( child, &IID_IGradientStop, (void **)&gs )))
        {
            HRESULT hr;
            if (!b->gradient_stops) gscol_create( &b->gradient_stops );
            hr = b->gradient_stops ? IVector_GradientStop_Append( b->gradient_stops, gs ) : E_OUTOFMEMORY;
            IGradientStop_Release( gs );
            return hr;
        }
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks brush_hooks =
{
    &xaml_dependency_object_hooks,
    brush_qi_hook,
    brush_destroy_hook,
    NULL, NULL, NULL, NULL, NULL, NULL,
    brush_set_prop_hook,
    brush_get_prop_hook,
    brush_add_child_hook,
    NULL
};

/* IBrush */
DEFINE_XAML_IINSPECTABLE( brush, IBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI brush_get_Opacity( IBrush *i, DOUBLE *v ) { *v = impl_from_IBrush( i )->opacity; return S_OK; }
static HRESULT WINAPI brush_put_Opacity( IBrush *i, DOUBLE v )
{
    struct xaml_brush *b = impl_from_IBrush( i );
    IInspectable *boxed = NULL;
    b->opacity = v;
    if (dp_brush_opacity && SUCCEEDED(xaml_box_double( v, &boxed )))
    {
        xaml_object_set_value( &b->obj, dp_brush_opacity, boxed );
        IInspectable_Release( boxed );
    }
    return S_OK;
}
static HRESULT WINAPI brush_get_Transform( IBrush *i, ITransform **v )
{
    struct xaml_brush *b = impl_from_IBrush( i );
    *v = b->transform;
    if (*v) ITransform_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI brush_put_Transform( IBrush *i, ITransform *v )
{
    struct xaml_brush *b = impl_from_IBrush( i );
    if (b->transform) ITransform_Release( b->transform );
    b->transform = v;
    if (v) ITransform_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI brush_get_RelativeTransform( IBrush *i, ITransform **v )
{
    struct xaml_brush *b = impl_from_IBrush( i );
    *v = b->relative_transform;
    if (*v) ITransform_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI brush_put_RelativeTransform( IBrush *i, ITransform *v )
{
    struct xaml_brush *b = impl_from_IBrush( i );
    if (b->relative_transform) ITransform_Release( b->relative_transform );
    b->relative_transform = v;
    if (v) ITransform_AddRef( v );
    return S_OK;
}
static const IBrushVtbl brush_vtbl =
{
    brush_QueryInterface, brush_AddRef, brush_Release,
    brush_GetIids, brush_GetRuntimeClassName, brush_GetTrustLevel,
    brush_get_Opacity, brush_put_Opacity,
    brush_get_Transform, brush_put_Transform,
    brush_get_RelativeTransform, brush_put_RelativeTransform
};

DEFINE_XAML_IINSPECTABLE( brush_ov2, IBrushOverrides2, struct xaml_brush, &impl->obj )
static HRESULT WINAPI brush_ov2_PopulatePropertyInfoOverride( IBrushOverrides2 *i, HSTRING prop, IAnimationPropertyInfo *info )
{
    return S_OK;
}
static const IBrushOverrides2Vtbl brush_ov2_vtbl =
{
    brush_ov2_QueryInterface, brush_ov2_AddRef, brush_ov2_Release,
    brush_ov2_GetIids, brush_ov2_GetRuntimeClassName, brush_ov2_GetTrustLevel,
    brush_ov2_PopulatePropertyInfoOverride
};

/* ISolidColorBrush */
DEFINE_XAML_IINSPECTABLE( scb, ISolidColorBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI scb_get_Color( ISolidColorBrush *i, Color *v ) { *v = impl_from_ISolidColorBrush( i )->color; return S_OK; }
static HRESULT WINAPI scb_put_Color( ISolidColorBrush *i, Color v )
{
    struct xaml_brush *b = impl_from_ISolidColorBrush( i );
    IInspectable *boxed = NULL;
    b->color = v;
    if (dp_scb_color && SUCCEEDED(xaml_box_color( v, &boxed )))
    {
        xaml_object_set_value( &b->obj, dp_scb_color, boxed );
        IInspectable_Release( boxed );
    }
    return S_OK;
}
static const ISolidColorBrushVtbl scb_vtbl =
{ scb_QueryInterface, scb_AddRef, scb_Release, scb_GetIids, scb_GetRuntimeClassName, scb_GetTrustLevel, scb_get_Color, scb_put_Color };

/* IGradientBrush */
DEFINE_XAML_IINSPECTABLE( gb, IGradientBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI gb_get_SpreadMethod( IGradientBrush *i, GradientSpreadMethod *v ) { *v = impl_from_IGradientBrush( i )->spread_method; return S_OK; }
static HRESULT WINAPI gb_put_SpreadMethod( IGradientBrush *i, GradientSpreadMethod v ) { impl_from_IGradientBrush( i )->spread_method = v; return S_OK; }
static HRESULT WINAPI gb_get_MappingMode( IGradientBrush *i, BrushMappingMode *v ) { *v = impl_from_IGradientBrush( i )->mapping_mode; return S_OK; }
static HRESULT WINAPI gb_put_MappingMode( IGradientBrush *i, BrushMappingMode v ) { impl_from_IGradientBrush( i )->mapping_mode = v; return S_OK; }
static HRESULT WINAPI gb_get_ColorInterpolationMode( IGradientBrush *i, ColorInterpolationMode *v ) { *v = impl_from_IGradientBrush( i )->color_interp_mode; return S_OK; }
static HRESULT WINAPI gb_put_ColorInterpolationMode( IGradientBrush *i, ColorInterpolationMode v ) { impl_from_IGradientBrush( i )->color_interp_mode = v; return S_OK; }
static HRESULT WINAPI gb_get_GradientStops( IGradientBrush *i, IVector_GradientStop **v )
{
    struct xaml_brush *b = impl_from_IGradientBrush( i );
    if (!b->gradient_stops) gscol_create( &b->gradient_stops );
    *v = b->gradient_stops;
    if (*v) IVector_GradientStop_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI gb_put_GradientStops( IGradientBrush *i, IVector_GradientStop *v )
{
    struct xaml_brush *b = impl_from_IGradientBrush( i );
    if (b->gradient_stops) IVector_GradientStop_Release( b->gradient_stops );
    b->gradient_stops = v;
    if (v) IVector_GradientStop_AddRef( v );
    return S_OK;
}
static const IGradientBrushVtbl gb_vtbl =
{
    gb_QueryInterface, gb_AddRef, gb_Release, gb_GetIids, gb_GetRuntimeClassName, gb_GetTrustLevel,
    gb_get_SpreadMethod, gb_put_SpreadMethod, gb_get_MappingMode, gb_put_MappingMode,
    gb_get_ColorInterpolationMode, gb_put_ColorInterpolationMode, gb_get_GradientStops, gb_put_GradientStops
};

/* ILinearGradientBrush */
DEFINE_XAML_IINSPECTABLE( lgb, ILinearGradientBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI lgb_get_StartPoint( ILinearGradientBrush *i, Point *v ) { *v = impl_from_ILinearGradientBrush( i )->start_point; return S_OK; }
static HRESULT WINAPI lgb_put_StartPoint( ILinearGradientBrush *i, Point v ) { impl_from_ILinearGradientBrush( i )->start_point = v; return S_OK; }
static HRESULT WINAPI lgb_get_EndPoint( ILinearGradientBrush *i, Point *v ) { *v = impl_from_ILinearGradientBrush( i )->end_point; return S_OK; }
static HRESULT WINAPI lgb_put_EndPoint( ILinearGradientBrush *i, Point v ) { impl_from_ILinearGradientBrush( i )->end_point = v; return S_OK; }
static const ILinearGradientBrushVtbl lgb_vtbl =
{
    lgb_QueryInterface, lgb_AddRef, lgb_Release, lgb_GetIids, lgb_GetRuntimeClassName, lgb_GetTrustLevel,
    lgb_get_StartPoint, lgb_put_StartPoint, lgb_get_EndPoint, lgb_put_EndPoint
};

/* ITileBrush & IImageBrush */
DEFINE_XAML_IINSPECTABLE( tb, ITileBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI tb_get_AlignmentX( ITileBrush *i, AlignmentX *v ) { *v = impl_from_ITileBrush( i )->align_x; return S_OK; }
static HRESULT WINAPI tb_put_AlignmentX( ITileBrush *i, AlignmentX v ) { impl_from_ITileBrush( i )->align_x = v; return S_OK; }
static HRESULT WINAPI tb_get_AlignmentY( ITileBrush *i, AlignmentY *v ) { *v = impl_from_ITileBrush( i )->align_y; return S_OK; }
static HRESULT WINAPI tb_put_AlignmentY( ITileBrush *i, AlignmentY v ) { impl_from_ITileBrush( i )->align_y = v; return S_OK; }
static HRESULT WINAPI tb_get_Stretch( ITileBrush *i, Stretch *v ) { *v = impl_from_ITileBrush( i )->stretch; return S_OK; }
static HRESULT WINAPI tb_put_Stretch( ITileBrush *i, Stretch v ) { impl_from_ITileBrush( i )->stretch = v; return S_OK; }
static const ITileBrushVtbl tb_vtbl =
{
    tb_QueryInterface, tb_AddRef, tb_Release, tb_GetIids, tb_GetRuntimeClassName, tb_GetTrustLevel,
    tb_get_AlignmentX, tb_put_AlignmentX, tb_get_AlignmentY, tb_put_AlignmentY, tb_get_Stretch, tb_put_Stretch
};

DEFINE_XAML_IINSPECTABLE( imgb, IImageBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI imgb_get_ImageSource( IImageBrush *i, IImageSource **v )
{
    struct xaml_brush *b = impl_from_IImageBrush( i );
    *v = b->image_source;
    if (*v) IImageSource_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI imgb_put_ImageSource( IImageBrush *i, IImageSource *v )
{
    struct xaml_brush *b = impl_from_IImageBrush( i );
    struct xaml_window *win;
    TRACE( "ImageBrush(%p)::put_ImageSource(%p)\n", b, v );
    if (b->image_source == v) return S_OK;
    if (b->image_source)
    {
        xaml_image_source_unsubscribe( b->image_source, imgb_on_source_loaded, b );
        IImageSource_Release( b->image_source );
    }
    b->image_source = v;
    if (v)
    {
        IImageSource_AddRef( v );
        xaml_image_source_subscribe( v, imgb_on_source_loaded, b );
        xaml_image_source_ensure_loaded( v );
    }
    win = xaml_get_current_window();
    if (win) xaml_window_schedule_render( win, FALSE );
    return S_OK;
}
static HRESULT WINAPI imgb_add_ImageFailed( IImageBrush *i, IExceptionRoutedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IImageBrush( i )->ev_image_failed, (IUnknown *)h, t ); }
static HRESULT WINAPI imgb_remove_ImageFailed( IImageBrush *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IImageBrush( i )->ev_image_failed, t ); }
static HRESULT WINAPI imgb_add_ImageOpened( IImageBrush *i, IRoutedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IImageBrush( i )->ev_image_opened, (IUnknown *)h, t ); }
static HRESULT WINAPI imgb_remove_ImageOpened( IImageBrush *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IImageBrush( i )->ev_image_opened, t ); }
static const IImageBrushVtbl imgb_vtbl =
{
    imgb_QueryInterface, imgb_AddRef, imgb_Release, imgb_GetIids, imgb_GetRuntimeClassName, imgb_GetTrustLevel,
    imgb_get_ImageSource, imgb_put_ImageSource,
    imgb_add_ImageFailed, imgb_remove_ImageFailed, imgb_add_ImageOpened, imgb_remove_ImageOpened
};

/* IXamlCompositionBrushBase, Overrides, Protected (CRITICAL for WinUI 2.8!) */
DEFINE_XAML_IINSPECTABLE( xcbb, IXamlCompositionBrushBase, struct xaml_brush, &impl->obj )
static HRESULT WINAPI xcbb_get_FallbackColor( IXamlCompositionBrushBase *i, Color *v )
{ *v = impl_from_IXamlCompositionBrushBase( i )->fallback_color; return S_OK; }
static HRESULT WINAPI xcbb_put_FallbackColor( IXamlCompositionBrushBase *i, Color v )
{
    struct xaml_brush *b = impl_from_IXamlCompositionBrushBase( i );
    IInspectable *boxed = NULL;
    b->fallback_color = v;
    if (dp_xcbb_fallback_color && SUCCEEDED(xaml_box_color( v, &boxed )))
    {
        xaml_object_set_value( &b->obj, dp_xcbb_fallback_color, boxed );
        IInspectable_Release( boxed );
    }
    return S_OK;
}
static const IXamlCompositionBrushBaseVtbl xcbb_vtbl =
{ xcbb_QueryInterface, xcbb_AddRef, xcbb_Release, xcbb_GetIids, xcbb_GetRuntimeClassName, xcbb_GetTrustLevel, xcbb_get_FallbackColor, xcbb_put_FallbackColor };

DEFINE_XAML_IINSPECTABLE( xcbb_ov, IXamlCompositionBrushBaseOverrides, struct xaml_brush, &impl->obj )
static HRESULT WINAPI xcbb_ov_OnConnected( IXamlCompositionBrushBaseOverrides *i )
{
    impl_from_IXamlCompositionBrushBaseOverrides( i )->is_connected = TRUE;
    return S_OK;
}
static HRESULT WINAPI xcbb_ov_OnDisconnected( IXamlCompositionBrushBaseOverrides *i )
{
    impl_from_IXamlCompositionBrushBaseOverrides( i )->is_connected = FALSE;
    return S_OK;
}
static const IXamlCompositionBrushBaseOverridesVtbl xcbb_ov_vtbl =
{ xcbb_ov_QueryInterface, xcbb_ov_AddRef, xcbb_ov_Release, xcbb_ov_GetIids, xcbb_ov_GetRuntimeClassName, xcbb_ov_GetTrustLevel, xcbb_ov_OnConnected, xcbb_ov_OnDisconnected };

DEFINE_XAML_IINSPECTABLE( xcbb_prot, IXamlCompositionBrushBaseProtected, struct xaml_brush, &impl->obj )
static HRESULT WINAPI xcbb_prot_get_CompositionBrush( IXamlCompositionBrushBaseProtected *i, ICompositionBrush **v )
{
    struct xaml_brush *b = impl_from_IXamlCompositionBrushBaseProtected( i );
    *v = b->composition_brush;
    if (*v) ICompositionBrush_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI xcbb_prot_put_CompositionBrush( IXamlCompositionBrushBaseProtected *i, ICompositionBrush *v )
{
    struct xaml_brush *b = impl_from_IXamlCompositionBrushBaseProtected( i );
    struct xaml_window *win;
    TRACE( "XamlCompositionBrushBase(%p)::put_CompositionBrush(%p)\n", b, v );
    if (b->composition_brush) ICompositionBrush_Release( b->composition_brush );
    b->composition_brush = v;
    if (v) ICompositionBrush_AddRef( v );
    win = xaml_get_current_window();
    if (win)
    {
        xaml_window_schedule_render( win, FALSE );
    }
    return S_OK;
}
static const IXamlCompositionBrushBaseProtectedVtbl xcbb_prot_vtbl =
{ xcbb_prot_QueryInterface, xcbb_prot_AddRef, xcbb_prot_Release, xcbb_prot_GetIids, xcbb_prot_GetRuntimeClassName, xcbb_prot_GetTrustLevel, xcbb_prot_get_CompositionBrush, xcbb_prot_put_CompositionBrush };

/* Outer-QI dispatch helpers for XamlCompositionBrushBase lifecycle */
static struct xaml_brush *s_connecting_xcbb = NULL;

void xaml_composition_brush_connect( IBrush *brush )
{
    struct xaml_object *obj = xaml_object_from_inspectable( (IInspectable *)brush );
    struct xaml_brush *b, *prev;
    IXamlCompositionBrushBaseOverrides *ov = NULL;
    if (!obj || (obj->class_id != XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE && obj->class_id != XAML_CLASS_ACRYLIC_BRUSH))
        return;
    b = brush_from_obj( obj );
    if (b->is_connected) return;
    b->is_connected = TRUE;
    if (SUCCEEDED(xaml_object_qi_outer( obj, &IID_IXamlCompositionBrushBaseOverrides, (void **)&ov )))
    {
        prev = s_connecting_xcbb;
        s_connecting_xcbb = b;
        IXamlCompositionBrushBaseOverrides_OnConnected( ov );
        s_connecting_xcbb = prev;
        IXamlCompositionBrushBaseOverrides_Release( ov );
    }
}

void xaml_composition_brush_disconnect( IBrush *brush )
{
    struct xaml_object *obj = xaml_object_from_inspectable( (IInspectable *)brush );
    struct xaml_brush *b;
    IXamlCompositionBrushBaseOverrides *ov = NULL;
    if (!obj || (obj->class_id != XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE && obj->class_id != XAML_CLASS_ACRYLIC_BRUSH))
        return;
    b = brush_from_obj( obj );
    if (!b->is_connected) return;
    b->is_connected = FALSE;
    if (b->associated_surface)
    {
        ILoadedImageSurface_Release( b->associated_surface );
        b->associated_surface = NULL;
    }
    if (SUCCEEDED(xaml_object_qi_outer( obj, &IID_IXamlCompositionBrushBaseOverrides, (void **)&ov )))
    {
        IXamlCompositionBrushBaseOverrides_OnDisconnected( ov );
        IXamlCompositionBrushBaseOverrides_Release( ov );
    }
}

ILoadedImageSurface *xaml_composition_brush_get_surface( IBrush *brush )
{
    struct xaml_object *obj = xaml_object_from_inspectable( (IInspectable *)brush );
    struct xaml_brush *b;
    if (!obj || (obj->class_id != XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE && obj->class_id != XAML_CLASS_ACRYLIC_BRUSH))
        return NULL;
    b = brush_from_obj( obj );
    if (!b->associated_surface) return NULL;
    ILoadedImageSurface_AddRef( b->associated_surface );
    return b->associated_surface;
}

/* IAcrylicBrush & IAcrylicBrush2 */
DEFINE_XAML_IINSPECTABLE( ab, IAcrylicBrush, struct xaml_brush, &impl->obj )
static HRESULT WINAPI ab_get_BackgroundSource( IAcrylicBrush *i, AcrylicBackgroundSource *v ) { *v = impl_from_IAcrylicBrush( i )->bg_source; return S_OK; }
static HRESULT WINAPI ab_put_BackgroundSource( IAcrylicBrush *i, AcrylicBackgroundSource v ) { impl_from_IAcrylicBrush( i )->bg_source = v; return S_OK; }
static HRESULT WINAPI ab_get_TintColor( IAcrylicBrush *i, Color *v ) { *v = impl_from_IAcrylicBrush( i )->tint_color; return S_OK; }
static HRESULT WINAPI ab_put_TintColor( IAcrylicBrush *i, Color v ) { impl_from_IAcrylicBrush( i )->tint_color = v; return S_OK; }
static HRESULT WINAPI ab_get_TintOpacity( IAcrylicBrush *i, DOUBLE *v ) { *v = impl_from_IAcrylicBrush( i )->tint_opacity; return S_OK; }
static HRESULT WINAPI ab_put_TintOpacity( IAcrylicBrush *i, DOUBLE v ) { impl_from_IAcrylicBrush( i )->tint_opacity = v; return S_OK; }
static HRESULT WINAPI ab_get_TintTransitionDuration( IAcrylicBrush *i, TimeSpan *v ) { *v = impl_from_IAcrylicBrush( i )->tint_transition_duration; return S_OK; }
static HRESULT WINAPI ab_put_TintTransitionDuration( IAcrylicBrush *i, TimeSpan v ) { impl_from_IAcrylicBrush( i )->tint_transition_duration = v; return S_OK; }
static HRESULT WINAPI ab_get_AlwaysUseFallback( IAcrylicBrush *i, boolean *v ) { *v = impl_from_IAcrylicBrush( i )->always_use_fallback; return S_OK; }
static HRESULT WINAPI ab_put_AlwaysUseFallback( IAcrylicBrush *i, boolean v ) { impl_from_IAcrylicBrush( i )->always_use_fallback = v; return S_OK; }
static const IAcrylicBrushVtbl ab_vtbl =
{
    ab_QueryInterface, ab_AddRef, ab_Release, ab_GetIids, ab_GetRuntimeClassName, ab_GetTrustLevel,
    ab_get_BackgroundSource, ab_put_BackgroundSource, ab_get_TintColor, ab_put_TintColor,
    ab_get_TintOpacity, ab_put_TintOpacity, ab_get_TintTransitionDuration, ab_put_TintTransitionDuration,
    ab_get_AlwaysUseFallback, ab_put_AlwaysUseFallback
};

DEFINE_XAML_IINSPECTABLE( ab2, IAcrylicBrush2, struct xaml_brush, &impl->obj )
static HRESULT WINAPI ab2_get_TintLuminosityOpacity( IAcrylicBrush2 *i, IReference_DOUBLE **v )
{
    struct xaml_brush *b = impl_from_IAcrylicBrush2( i );
    *v = b->tint_luminosity_opacity;
    if (*v) IReference_DOUBLE_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI ab2_put_TintLuminosityOpacity( IAcrylicBrush2 *i, IReference_DOUBLE *v )
{
    struct xaml_brush *b = impl_from_IAcrylicBrush2( i );
    if (b->tint_luminosity_opacity) IReference_DOUBLE_Release( b->tint_luminosity_opacity );
    b->tint_luminosity_opacity = v;
    if (v) IReference_DOUBLE_AddRef( v );
    return S_OK;
}
static const IAcrylicBrush2Vtbl ab2_vtbl =
{ ab2_QueryInterface, ab2_AddRef, ab2_Release, ab2_GetIids, ab2_GetRuntimeClassName, ab2_GetTrustLevel, ab2_get_TintLuminosityOpacity, ab2_put_TintLuminosityOpacity };

static struct xaml_brush *brush_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_brush *b = calloc( 1, sizeof(*b) );
    if (!b) return NULL;
    xaml_object_init( &b->obj, (enum xaml_class_id)cid, rclass, &brush_hooks, outer );
    b->IBrush_iface.lpVtbl = &brush_vtbl;
    b->IBrushOverrides2_iface.lpVtbl = &brush_ov2_vtbl;
    b->ISolidColorBrush_iface.lpVtbl = &scb_vtbl;
    b->IGradientBrush_iface.lpVtbl = &gb_vtbl;
    b->ILinearGradientBrush_iface.lpVtbl = &lgb_vtbl;
    b->ITileBrush_iface.lpVtbl = &tb_vtbl;
    b->IImageBrush_iface.lpVtbl = &imgb_vtbl;
    b->IXamlCompositionBrushBase_iface.lpVtbl = &xcbb_vtbl;
    b->IXamlCompositionBrushBaseOverrides_iface.lpVtbl = &xcbb_ov_vtbl;
    b->IXamlCompositionBrushBaseProtected_iface.lpVtbl = &xcbb_prot_vtbl;
    b->IAcrylicBrush_iface.lpVtbl = &ab_vtbl;
    b->IAcrylicBrush2_iface.lpVtbl = &ab2_vtbl;
    b->opacity = 1.0;
    b->mapping_mode = BrushMappingMode_RelativeToBoundingBox;
    b->color_interp_mode = ColorInterpolationMode_SRgbLinearInterpolation;
    b->start_point.X = 0.0f; b->start_point.Y = 0.0f;
    b->end_point.X = 1.0f; b->end_point.Y = 1.0f;
    b->align_x = AlignmentX_Center;
    b->align_y = AlignmentY_Center;
    b->stretch = Stretch_Fill;
    b->tint_opacity = 0.8;
    xaml_event_list_init( &b->ev_image_failed );
    xaml_event_list_init( &b->ev_image_opened );
    return b;
}

HRESULT xaml_media_create_solid_color_brush( Color color, ISolidColorBrush **out )
{
    struct xaml_brush *b;
    if (!out) return E_POINTER;
    b = brush_alloc( XAML_CLASS_SOLID_COLOR_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_SolidColorBrush, NULL );
    if (!b) return E_OUTOFMEMORY;
    b->color = color;
    *out = &b->ISolidColorBrush_iface;
    return S_OK;
}

/* Brush Factory & Statics */
struct brush_factory { IActivationFactory IActivationFactory_iface; IBrushFactory IBrushFactory_iface; IBrushStatics IBrushStatics_iface; };
static inline struct brush_factory *bf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct brush_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct brush_factory *f = bf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBrushFactory )) { *o = &f->IBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBrushStatics )) { *o = &f->IBrushStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl bf_vtbl =
{ bf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };

DEFINE_IINSPECTABLE( bf_cf, IBrushFactory, struct brush_factory, IActivationFactory_iface )
static HRESULT WINAPI bf_cf_CreateInstance( IBrushFactory *i, IInspectable *outer, IInspectable **inner, IBrush **out )
{
    struct xaml_brush *b;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    b = brush_alloc( XAML_CLASS_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_Brush, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->IBrush_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->IBrush_iface;
    return S_OK;
}
static const IBrushFactoryVtbl bf_cf_vtbl =
{ bf_cf_QueryInterface, bf_cf_AddRef, bf_cf_Release, bf_cf_GetIids, bf_cf_GetRuntimeClassName, bf_cf_GetTrustLevel, bf_cf_CreateInstance };

DEFINE_IINSPECTABLE( bf_st, IBrushStatics, struct brush_factory, IActivationFactory_iface )
static HRESULT WINAPI bf_st_Opacity( IBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_brush_opacity, v ); }
static HRESULT WINAPI bf_st_Transform( IBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_brush_transform, v ); }
static HRESULT WINAPI bf_st_RelativeTransform( IBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_brush_relative_transform, v ); }
static const IBrushStaticsVtbl bf_st_vtbl =
{ bf_st_QueryInterface, bf_st_AddRef, bf_st_Release, bf_st_GetIids, bf_st_GetRuntimeClassName, bf_st_GetTrustLevel, bf_st_Opacity, bf_st_Transform, bf_st_RelativeTransform };

static struct brush_factory brush_factory_inst = { { &bf_vtbl }, { &bf_cf_vtbl }, { &bf_st_vtbl } };

/* SolidColorBrush Factory & Statics */
struct scb_factory { IActivationFactory IActivationFactory_iface; ISolidColorBrushFactory ISolidColorBrushFactory_iface; ISolidColorBrushStatics ISolidColorBrushStatics_iface; };
static inline struct scb_factory *scbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct scb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI scbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct scb_factory *f = scbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISolidColorBrushFactory )) { *o = &f->ISolidColorBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISolidColorBrushStatics )) { *o = &f->ISolidColorBrushStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI scbf_Activate( IActivationFactory *i, IInspectable **out )
{
    Color c = { 0, 0, 0, 0 };
    ISolidColorBrush *b = NULL;
    HRESULT hr = xaml_media_create_solid_color_brush( c, &b );
    *out = (IInspectable *)b;
    return hr;
}
static const IActivationFactoryVtbl scbf_vtbl =
{ scbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, scbf_Activate };
DEFINE_IINSPECTABLE( scbf_cf, ISolidColorBrushFactory, struct scb_factory, IActivationFactory_iface )
static HRESULT WINAPI scbf_cf_CreateWithColor( ISolidColorBrushFactory *i, Color c, ISolidColorBrush **out )
{ return xaml_media_create_solid_color_brush( c, out ); }
static const ISolidColorBrushFactoryVtbl scbf_cf_vtbl =
{ scbf_cf_QueryInterface, scbf_cf_AddRef, scbf_cf_Release, scbf_cf_GetIids, scbf_cf_GetRuntimeClassName, scbf_cf_GetTrustLevel, scbf_cf_CreateWithColor };
DEFINE_IINSPECTABLE( scbf_st, ISolidColorBrushStatics, struct scb_factory, IActivationFactory_iface )
static HRESULT WINAPI scbf_st_Color( ISolidColorBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_scb_color, v ); }
static const ISolidColorBrushStaticsVtbl scbf_st_vtbl =
{ scbf_st_QueryInterface, scbf_st_AddRef, scbf_st_Release, scbf_st_GetIids, scbf_st_GetRuntimeClassName, scbf_st_GetTrustLevel, scbf_st_Color };
static struct scb_factory scb_factory_inst = { { &scbf_vtbl }, { &scbf_cf_vtbl }, { &scbf_st_vtbl } };

/* GradientStop */
struct xaml_gradient_stop
{
    struct xaml_object obj;
    IGradientStop IGradientStop_iface;
    Color color;
    DOUBLE offset;
};
static inline struct xaml_gradient_stop *gs_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_gradient_stop, obj ); }
static HRESULT gs_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_IGradientStop )) { *out = &gs_from_obj( o )->IGradientStop_iface; return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT gs_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_gradient_stop *gs = gs_from_obj( o );
    if (!wcscmp( name, L"Color" )) { Color c; if (SUCCEEDED(xaml_unbox_color( val, &c ))) { gs->color = c; return S_OK; } }
    if (!wcscmp( name, L"Offset" )) { DOUBLE d; if (SUCCEEDED(xaml_unbox_double( val, &d ))) { gs->offset = d; return S_OK; } }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks gs_hooks = { &xaml_dependency_object_hooks, gs_qi_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, gs_set_prop, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( gs, IGradientStop, struct xaml_gradient_stop, &impl->obj )
static HRESULT WINAPI gs_get_Color( IGradientStop *i, Color *v ) { *v = impl_from_IGradientStop( i )->color; return S_OK; }
static HRESULT WINAPI gs_put_Color( IGradientStop *i, Color v ) { impl_from_IGradientStop( i )->color = v; return S_OK; }
static HRESULT WINAPI gs_get_Offset( IGradientStop *i, DOUBLE *v ) { *v = impl_from_IGradientStop( i )->offset; return S_OK; }
static HRESULT WINAPI gs_put_Offset( IGradientStop *i, DOUBLE v ) { impl_from_IGradientStop( i )->offset = v; return S_OK; }
static const IGradientStopVtbl gs_vtbl =
{ gs_QueryInterface, gs_AddRef, gs_Release, gs_GetIids, gs_GetRuntimeClassName, gs_GetTrustLevel, gs_get_Color, gs_put_Color, gs_get_Offset, gs_put_Offset };

struct gs_factory { IActivationFactory IActivationFactory_iface; IGradientStopStatics IGradientStopStatics_iface; };
static inline struct gs_factory *gsf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct gs_factory, IActivationFactory_iface ); }
static HRESULT WINAPI gsf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct gs_factory *f = gsf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGradientStopStatics )) { *o = &f->IGradientStopStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI gsf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_gradient_stop *gs = calloc( 1, sizeof(*gs) );
    if (!gs) return E_OUTOFMEMORY;
    xaml_object_init( &gs->obj, (enum xaml_class_id)XAML_CLASS_GRADIENT_STOP, RuntimeClass_Windows_UI_Xaml_Media_GradientStop, &gs_hooks, NULL );
    gs->IGradientStop_iface.lpVtbl = &gs_vtbl;
    *out = (IInspectable *)&gs->IGradientStop_iface;
    return S_OK;
}
static const IActivationFactoryVtbl gsf_vtbl =
{ gsf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, gsf_Activate };
DEFINE_IINSPECTABLE( gsf_st, IGradientStopStatics, struct gs_factory, IActivationFactory_iface )
static HRESULT WINAPI gsf_st_Color( IGradientStopStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_gs_color, v ); }
static HRESULT WINAPI gsf_st_Offset( IGradientStopStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_gs_offset, v ); }
static const IGradientStopStaticsVtbl gsf_st_vtbl =
{ gsf_st_QueryInterface, gsf_st_AddRef, gsf_st_Release, gsf_st_GetIids, gsf_st_GetRuntimeClassName, gsf_st_GetTrustLevel, gsf_st_Color, gsf_st_Offset };
static struct gs_factory gs_factory_inst = { { &gsf_vtbl }, { &gsf_st_vtbl } };

/* GradientBrush Factory & Statics */
struct gb_factory { IActivationFactory IActivationFactory_iface; IGradientBrushFactory IGradientBrushFactory_iface; IGradientBrushStatics IGradientBrushStatics_iface; };
static inline struct gb_factory *gbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct gb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI gbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct gb_factory *f = gbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGradientBrushFactory )) { *o = &f->IGradientBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGradientBrushStatics )) { *o = &f->IGradientBrushStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl gbf_vtbl =
{ gbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( gbf_cf, IGradientBrushFactory, struct gb_factory, IActivationFactory_iface )
static HRESULT WINAPI gbf_cf_CreateInstance( IGradientBrushFactory *i, IInspectable *outer, IInspectable **inner, IGradientBrush **out )
{
    struct xaml_brush *b;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    b = brush_alloc( XAML_CLASS_GRADIENT_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_GradientBrush, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->IGradientBrush_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->IGradientBrush_iface;
    return S_OK;
}
static const IGradientBrushFactoryVtbl gbf_cf_vtbl =
{ gbf_cf_QueryInterface, gbf_cf_AddRef, gbf_cf_Release, gbf_cf_GetIids, gbf_cf_GetRuntimeClassName, gbf_cf_GetTrustLevel, gbf_cf_CreateInstance };
DEFINE_IINSPECTABLE( gbf_st, IGradientBrushStatics, struct gb_factory, IActivationFactory_iface )
static HRESULT WINAPI gbf_st_Spread( IGradientBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_gb_spread_method, v ); }
static HRESULT WINAPI gbf_st_Map( IGradientBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_gb_mapping_mode, v ); }
static HRESULT WINAPI gbf_st_Interp( IGradientBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_gb_color_interp_mode, v ); }
static HRESULT WINAPI gbf_st_Stops( IGradientBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_gb_gradient_stops, v ); }
static const IGradientBrushStaticsVtbl gbf_st_vtbl =
{ gbf_st_QueryInterface, gbf_st_AddRef, gbf_st_Release, gbf_st_GetIids, gbf_st_GetRuntimeClassName, gbf_st_GetTrustLevel, gbf_st_Spread, gbf_st_Map, gbf_st_Interp, gbf_st_Stops };
static struct gb_factory gb_factory_inst = { { &gbf_vtbl }, { &gbf_cf_vtbl }, { &gbf_st_vtbl } };

/* LinearGradientBrush Factory & Statics */
struct lgb_factory { IActivationFactory IActivationFactory_iface; ILinearGradientBrushFactory ILinearGradientBrushFactory_iface; ILinearGradientBrushStatics ILinearGradientBrushStatics_iface; };
static inline struct lgb_factory *lgbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct lgb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI lgbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct lgb_factory *f = lgbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ILinearGradientBrushFactory )) { *o = &f->ILinearGradientBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ILinearGradientBrushStatics )) { *o = &f->ILinearGradientBrushStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI lgbf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_brush *b = brush_alloc( XAML_CLASS_LINEAR_GRADIENT_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_LinearGradientBrush, NULL );
    if (!b) return E_OUTOFMEMORY;
    *out = (IInspectable *)&b->ILinearGradientBrush_iface;
    return S_OK;
}
static const IActivationFactoryVtbl lgbf_vtbl =
{ lgbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lgbf_Activate };
DEFINE_IINSPECTABLE( lgbf_cf, ILinearGradientBrushFactory, struct lgb_factory, IActivationFactory_iface )
static HRESULT WINAPI lgbf_cf_Create( ILinearGradientBrushFactory *i, IVector_GradientStop *stops, DOUBLE angle, ILinearGradientBrush **out )
{
    struct xaml_brush *b;
    DOUBLE rad = angle * M_PI / 180.0;
    if (!out) return E_POINTER;
    b = brush_alloc( XAML_CLASS_LINEAR_GRADIENT_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_LinearGradientBrush, NULL );
    if (!b) return E_OUTOFMEMORY;
    b->gradient_stops = stops;
    if (stops) IVector_GradientStop_AddRef( stops );
    b->start_point.X = 0.0f; b->start_point.Y = 0.0f;
    b->end_point.X = (FLOAT)cos( rad ); b->end_point.Y = (FLOAT)sin( rad );
    *out = &b->ILinearGradientBrush_iface;
    return S_OK;
}
static const ILinearGradientBrushFactoryVtbl lgbf_cf_vtbl =
{ lgbf_cf_QueryInterface, lgbf_cf_AddRef, lgbf_cf_Release, lgbf_cf_GetIids, lgbf_cf_GetRuntimeClassName, lgbf_cf_GetTrustLevel, lgbf_cf_Create };
DEFINE_IINSPECTABLE( lgbf_st, ILinearGradientBrushStatics, struct lgb_factory, IActivationFactory_iface )
static HRESULT WINAPI lgbf_st_Start( ILinearGradientBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_lgb_start_point, v ); }
static HRESULT WINAPI lgbf_st_End( ILinearGradientBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_lgb_end_point, v ); }
static const ILinearGradientBrushStaticsVtbl lgbf_st_vtbl =
{ lgbf_st_QueryInterface, lgbf_st_AddRef, lgbf_st_Release, lgbf_st_GetIids, lgbf_st_GetRuntimeClassName, lgbf_st_GetTrustLevel, lgbf_st_Start, lgbf_st_End };
static struct lgb_factory lgb_factory_inst = { { &lgbf_vtbl }, { &lgbf_cf_vtbl }, { &lgbf_st_vtbl } };

/* TileBrush Factory & Statics */
struct tb_factory { IActivationFactory IActivationFactory_iface; ITileBrushFactory ITileBrushFactory_iface; ITileBrushStatics ITileBrushStatics_iface; };
static inline struct tb_factory *tbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct tb_factory *f = tbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITileBrushFactory )) { *o = &f->ITileBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITileBrushStatics )) { *o = &f->ITileBrushStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl tbf_vtbl =
{ tbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( tbf_cf, ITileBrushFactory, struct tb_factory, IActivationFactory_iface )
static HRESULT WINAPI tbf_cf_CreateInstance( ITileBrushFactory *i, IInspectable *outer, IInspectable **inner, ITileBrush **out )
{
    struct xaml_brush *b;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    b = brush_alloc( XAML_CLASS_TILE_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_TileBrush, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->ITileBrush_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->ITileBrush_iface;
    return S_OK;
}
static const ITileBrushFactoryVtbl tbf_cf_vtbl =
{ tbf_cf_QueryInterface, tbf_cf_AddRef, tbf_cf_Release, tbf_cf_GetIids, tbf_cf_GetRuntimeClassName, tbf_cf_GetTrustLevel, tbf_cf_CreateInstance };
DEFINE_IINSPECTABLE( tbf_st, ITileBrushStatics, struct tb_factory, IActivationFactory_iface )
static HRESULT WINAPI tbf_st_AX( ITileBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tb_align_x, v ); }
static HRESULT WINAPI tbf_st_AY( ITileBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tb_align_y, v ); }
static HRESULT WINAPI tbf_st_Stretch( ITileBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tb_stretch, v ); }
static const ITileBrushStaticsVtbl tbf_st_vtbl =
{ tbf_st_QueryInterface, tbf_st_AddRef, tbf_st_Release, tbf_st_GetIids, tbf_st_GetRuntimeClassName, tbf_st_GetTrustLevel, tbf_st_AX, tbf_st_AY, tbf_st_Stretch };
static struct tb_factory tb_factory_inst = { { &tbf_vtbl }, { &tbf_cf_vtbl }, { &tbf_st_vtbl } };

/* ImageBrush Factory & Statics */
struct imgb_factory { IActivationFactory IActivationFactory_iface; IImageBrushStatics IImageBrushStatics_iface; };
static inline struct imgb_factory *imgbf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct imgb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI imgbf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct imgb_factory *f = imgbf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IImageBrushStatics )) { *o = &f->IImageBrushStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI imgbf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_brush *b = brush_alloc( XAML_CLASS_IMAGE_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_ImageBrush, NULL );
    if (!b) return E_OUTOFMEMORY;
    *out = (IInspectable *)&b->IImageBrush_iface;
    return S_OK;
}
static const IActivationFactoryVtbl imgbf_vtbl =
{ imgbf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, imgbf_Activate };
DEFINE_IINSPECTABLE( imgbf_st, IImageBrushStatics, struct imgb_factory, IActivationFactory_iface )
static HRESULT WINAPI imgbf_st_Src( IImageBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ib_image_source, v ); }
static const IImageBrushStaticsVtbl imgbf_st_vtbl =
{ imgbf_st_QueryInterface, imgbf_st_AddRef, imgbf_st_Release, imgbf_st_GetIids, imgbf_st_GetRuntimeClassName, imgbf_st_GetTrustLevel, imgbf_st_Src };
static struct imgb_factory imgb_factory_inst = { { &imgbf_vtbl }, { &imgbf_st_vtbl } };

/* XamlCompositionBrushBase Factory & Statics */
struct xcbb_factory { IActivationFactory IActivationFactory_iface; IXamlCompositionBrushBaseFactory IXamlCompositionBrushBaseFactory_iface; IXamlCompositionBrushBaseStatics IXamlCompositionBrushBaseStatics_iface; };
static inline struct xcbb_factory *xcbvf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xcbb_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xcbvf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xcbb_factory *f = xcbvf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlCompositionBrushBaseFactory )) { *o = &f->IXamlCompositionBrushBaseFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlCompositionBrushBaseStatics )) { *o = &f->IXamlCompositionBrushBaseStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl xcbvf_vtbl =
{ xcbvf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( xcbvf_cf, IXamlCompositionBrushBaseFactory, struct xcbb_factory, IActivationFactory_iface )
static HRESULT WINAPI xcbvf_cf_CreateInstance( IXamlCompositionBrushBaseFactory *i, IInspectable *outer, IInspectable **inner, IXamlCompositionBrushBase **out )
{
    struct xaml_brush *b;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    b = brush_alloc( XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE, RuntimeClass_Windows_UI_Xaml_Media_XamlCompositionBrushBase, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->IXamlCompositionBrushBase_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->IXamlCompositionBrushBase_iface;
    return S_OK;
}
static const IXamlCompositionBrushBaseFactoryVtbl xcbvf_cf_vtbl =
{ xcbvf_cf_QueryInterface, xcbvf_cf_AddRef, xcbvf_cf_Release, xcbvf_cf_GetIids, xcbvf_cf_GetRuntimeClassName, xcbvf_cf_GetTrustLevel, xcbvf_cf_CreateInstance };
DEFINE_IINSPECTABLE( xcbvf_st, IXamlCompositionBrushBaseStatics, struct xcbb_factory, IActivationFactory_iface )
static HRESULT WINAPI xcbvf_st_Fallback( IXamlCompositionBrushBaseStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_xcbb_fallback_color, v ); }
static const IXamlCompositionBrushBaseStaticsVtbl xcbvf_st_vtbl =
{ xcbvf_st_QueryInterface, xcbvf_st_AddRef, xcbvf_st_Release, xcbvf_st_GetIids, xcbvf_st_GetRuntimeClassName, xcbvf_st_GetTrustLevel, xcbvf_st_Fallback };
static struct xcbb_factory xcbb_factory_inst = { { &xcbvf_vtbl }, { &xcbvf_cf_vtbl }, { &xcbvf_st_vtbl } };

/* AcrylicBrush Factory & Statics */
struct ab_factory { IActivationFactory IActivationFactory_iface; IAcrylicBrushFactory IAcrylicBrushFactory_iface; IAcrylicBrushStatics IAcrylicBrushStatics_iface; IAcrylicBrushStatics2 IAcrylicBrushStatics2_iface; };
static inline struct ab_factory *abf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ab_factory, IActivationFactory_iface ); }
static HRESULT WINAPI abf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ab_factory *f = abf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrushFactory )) { *o = &f->IAcrylicBrushFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrushStatics )) { *o = &f->IAcrylicBrushStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IAcrylicBrushStatics2 )) { *o = &f->IAcrylicBrushStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI abf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_brush *b = brush_alloc( XAML_CLASS_ACRYLIC_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, NULL );
    if (!b) return E_OUTOFMEMORY;
    *out = (IInspectable *)&b->IAcrylicBrush_iface;
    return S_OK;
}
static const IActivationFactoryVtbl abf_vtbl =
{ abf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, abf_Activate };
DEFINE_IINSPECTABLE( abf_cf, IAcrylicBrushFactory, struct ab_factory, IActivationFactory_iface )
static HRESULT WINAPI abf_cf_CreateInstance( IAcrylicBrushFactory *i, IInspectable *outer, IInspectable **inner, IAcrylicBrush **out )
{
    struct xaml_brush *b;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    b = brush_alloc( XAML_CLASS_ACRYLIC_BRUSH, RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, outer );
    if (!b) return E_OUTOFMEMORY;
    if (inner) { *inner = &b->obj.inner_inspectable; *out = &b->IAcrylicBrush_iface; IInspectable_AddRef( b->obj.outer ); }
    else *out = &b->IAcrylicBrush_iface;
    return S_OK;
}
static const IAcrylicBrushFactoryVtbl abf_cf_vtbl =
{ abf_cf_QueryInterface, abf_cf_AddRef, abf_cf_Release, abf_cf_GetIids, abf_cf_GetRuntimeClassName, abf_cf_GetTrustLevel, abf_cf_CreateInstance };
DEFINE_IINSPECTABLE( abf_st, IAcrylicBrushStatics, struct ab_factory, IActivationFactory_iface )
static HRESULT WINAPI abf_st_Bg( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ab_bg_source, v ); }
static HRESULT WINAPI abf_st_Tint( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ab_tint_color, v ); }
static HRESULT WINAPI abf_st_Op( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ab_tint_opacity, v ); }
static HRESULT WINAPI abf_st_Dur( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ab_tint_transition_duration, v ); }
static HRESULT WINAPI abf_st_Fb( IAcrylicBrushStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ab_always_use_fallback, v ); }
static const IAcrylicBrushStaticsVtbl abf_st_vtbl =
{ abf_st_QueryInterface, abf_st_AddRef, abf_st_Release, abf_st_GetIids, abf_st_GetRuntimeClassName, abf_st_GetTrustLevel, abf_st_Bg, abf_st_Tint, abf_st_Op, abf_st_Dur, abf_st_Fb };
DEFINE_IINSPECTABLE( abf_st2, IAcrylicBrushStatics2, struct ab_factory, IActivationFactory_iface )
static HRESULT WINAPI abf_st2_Lum( IAcrylicBrushStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ab_tint_luminosity_opacity, v ); }
static const IAcrylicBrushStatics2Vtbl abf_st2_vtbl =
{ abf_st2_QueryInterface, abf_st2_AddRef, abf_st2_Release, abf_st2_GetIids, abf_st2_GetRuntimeClassName, abf_st2_GetTrustLevel, abf_st2_Lum };
static struct ab_factory ab_factory_inst = { { &abf_vtbl }, { &abf_cf_vtbl }, { &abf_st_vtbl }, { &abf_st2_vtbl } };

/* ============================================================================
 * Imaging: ImageSource, BitmapSource, BitmapImage, WriteableBitmap,
 *          SurfaceImageSource, SvgImageSource
 * ============================================================================ */
struct xaml_pixel_buffer
{
    IBuffer IBuffer_iface;
    IBufferByteAccess IBufferByteAccess_iface;
    LONG ref;
    BYTE *data;
    UINT32 capacity;
    UINT32 length;
};
static inline struct xaml_pixel_buffer *pb_from_buf( IBuffer *i ) { return CONTAINING_RECORD( i, struct xaml_pixel_buffer, IBuffer_iface ); }
static inline struct xaml_pixel_buffer *pb_from_bba( IBufferByteAccess *i ) { return CONTAINING_RECORD( i, struct xaml_pixel_buffer, IBufferByteAccess_iface ); }
static HRESULT WINAPI pb_QI( IBuffer *i, REFIID r, void **o )
{
    struct xaml_pixel_buffer *p = pb_from_buf( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IBuffer ))
    { *o = &p->IBuffer_iface; InterlockedIncrement( &p->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IBufferByteAccess ))
    { *o = &p->IBufferByteAccess_iface; InterlockedIncrement( &p->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI pb_AddRef( IBuffer *i ) { return InterlockedIncrement( &pb_from_buf( i )->ref ); }
static ULONG WINAPI pb_Release( IBuffer *i )
{
    struct xaml_pixel_buffer *p = pb_from_buf( i );
    ULONG ref = InterlockedDecrement( &p->ref );
    if (!ref) { free( p->data ); free( p ); }
    return ref;
}
static HRESULT WINAPI pb_GetIids( IBuffer *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI pb_GetRuntimeClassName( IBuffer *i, HSTRING *n ) { return WindowsCreateString( L"Windows.Storage.Streams.Buffer", 30, n ); }
static HRESULT WINAPI pb_GetTrustLevel( IBuffer *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI pb_get_Capacity( IBuffer *i, UINT32 *v ) { *v = pb_from_buf( i )->capacity; return S_OK; }
static HRESULT WINAPI pb_get_Length( IBuffer *i, UINT32 *v ) { *v = pb_from_buf( i )->length; return S_OK; }
static HRESULT WINAPI pb_put_Length( IBuffer *i, UINT32 v )
{
    struct xaml_pixel_buffer *p = pb_from_buf( i );
    if (v > p->capacity) return E_INVALIDARG;
    p->length = v;
    return S_OK;
}
static const IBufferVtbl pb_vtbl =
{ pb_QI, pb_AddRef, pb_Release, pb_GetIids, pb_GetRuntimeClassName, pb_GetTrustLevel, pb_get_Capacity, pb_get_Length, pb_put_Length };

static HRESULT WINAPI pba_QI( IBufferByteAccess *i, REFIID r, void **o ) { return pb_QI( &pb_from_bba( i )->IBuffer_iface, r, o ); }
static ULONG WINAPI pba_AddRef( IBufferByteAccess *i ) { return pb_AddRef( &pb_from_bba( i )->IBuffer_iface ); }
static ULONG WINAPI pba_Release( IBufferByteAccess *i ) { return pb_Release( &pb_from_bba( i )->IBuffer_iface ); }
static HRESULT WINAPI pba_Buffer( IBufferByteAccess *i, BYTE **v ) { *v = pb_from_bba( i )->data; return S_OK; }
static const IBufferByteAccessVtbl pba_vtbl = { pba_QI, pba_AddRef, pba_Release, pba_Buffer };

static IBuffer *create_pixel_buffer( UINT32 byte_len )
{
    struct xaml_pixel_buffer *p = calloc( 1, sizeof(*p) );
    if (!p) return NULL;
    p->IBuffer_iface.lpVtbl = &pb_vtbl;
    p->IBufferByteAccess_iface.lpVtbl = &pba_vtbl;
    p->ref = 1;
    p->capacity = byte_len ? byte_len : 4;
    p->length = byte_len;
    p->data = calloc( 1, p->capacity );
    if (!p->data) { free( p ); return NULL; }
    return &p->IBuffer_iface;
}

/* Completed IAsyncOperation<SvgImageSourceLoadStatus> */
struct svg_load_op
{
    IAsyncOperation_SvgImageSourceLoadStatus IAsyncOperation_iface;
    IAsyncInfo IAsyncInfo_iface;
    LONG ref;
    SvgImageSourceLoadStatus status;
    IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus *handler;
};
static inline struct svg_load_op *slo_from_ao( IAsyncOperation_SvgImageSourceLoadStatus *i )
{ return CONTAINING_RECORD( i, struct svg_load_op, IAsyncOperation_iface ); }
static HRESULT WINAPI slo_QI( IAsyncOperation_SvgImageSourceLoadStatus *i, REFIID r, void **o )
{
    struct svg_load_op *impl = slo_from_ao( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IAsyncOperation_SvgImageSourceLoadStatus ))
    { *o = &impl->IAsyncOperation_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IAsyncInfo ))
    { *o = &impl->IAsyncInfo_iface; InterlockedIncrement( &impl->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI slo_AddRef( IAsyncOperation_SvgImageSourceLoadStatus *i ) { return InterlockedIncrement( &slo_from_ao( i )->ref ); }
static ULONG WINAPI slo_Release( IAsyncOperation_SvgImageSourceLoadStatus *i )
{
    struct svg_load_op *impl = slo_from_ao( i );
    ULONG ref = InterlockedDecrement( &impl->ref );
    if (!ref)
    {
        if (impl->handler) IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus_Release( impl->handler );
        free( impl );
    }
    return ref;
}
static HRESULT WINAPI slo_GetIids( IAsyncOperation_SvgImageSourceLoadStatus *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI slo_GetRuntimeClassName( IAsyncOperation_SvgImageSourceLoadStatus *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.Foundation.IAsyncOperation`1<Windows.UI.Xaml.Media.Imaging.SvgImageSourceLoadStatus>", 92, n ); }
static HRESULT WINAPI slo_GetTrustLevel( IAsyncOperation_SvgImageSourceLoadStatus *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI slo_put_Completed( IAsyncOperation_SvgImageSourceLoadStatus *i, IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus *h )
{
    struct svg_load_op *impl = slo_from_ao( i );
    if (impl->handler) IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus_Release( impl->handler );
    impl->handler = h;
    if (h)
    {
        IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus_AddRef( h );
        IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus_Invoke( h, i, Completed );
    }
    return S_OK;
}
static HRESULT WINAPI slo_get_Completed( IAsyncOperation_SvgImageSourceLoadStatus *i, IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus **h )
{
    struct svg_load_op *impl = slo_from_ao( i );
    *h = impl->handler;
    if (*h) IAsyncOperationCompletedHandler_SvgImageSourceLoadStatus_AddRef( *h );
    return S_OK;
}
static HRESULT WINAPI slo_GetResults( IAsyncOperation_SvgImageSourceLoadStatus *i, SvgImageSourceLoadStatus *res )
{ *res = slo_from_ao( i )->status; return S_OK; }
static const IAsyncOperation_SvgImageSourceLoadStatusVtbl slo_vtbl =
{ slo_QI, slo_AddRef, slo_Release, slo_GetIids, slo_GetRuntimeClassName, slo_GetTrustLevel, slo_put_Completed, slo_get_Completed, slo_GetResults };

DEFINE_IINSPECTABLE_( sloi, IAsyncInfo, struct svg_load_op, sloi_from_ai, IAsyncInfo_iface, &impl->IAsyncOperation_iface )
static const IAsyncInfoVtbl sloi_vtbl =
{ sloi_QueryInterface, sloi_AddRef, sloi_Release, sloi_GetIids, sloi_GetRuntimeClassName, sloi_GetTrustLevel, cai_get_Id, cai_get_Status, cai_get_ErrorCode, cai_Cancel, cai_Close };

/* ============================================================================
 * ImageSource / BitmapSource / BitmapImage Synchronization & Decoding Cache
 * ============================================================================ */
static INIT_ONCE g_imgsrc_cs_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_imgsrc_cs;

struct xaml_imgsrc_sub
{
    struct list entry;
    xaml_image_notify_fn cb;
    void *ctx;
    BOOL notified;
};

struct xaml_imgsrc_uri_cache
{
    struct list entry;
    WCHAR *uri;
    BYTE *pixels;
    UINT32 width;
    UINT32 height;
    BOOL failed;
};
static struct list g_imgsrc_uri_cache = LIST_INIT( g_imgsrc_uri_cache );

struct xaml_imgsrc_completion
{
    struct list entry;
    struct xaml_image_source *im;
    IInspectable *outer_ref;
    BOOL succeeded;
};
static struct list g_imgsrc_completions = LIST_INIT( g_imgsrc_completions );

struct xaml_loaded_surface;
struct xaml_lis_completion
{
    struct list entry;
    struct xaml_loaded_surface *surf;
};
static struct list g_lis_completions = LIST_INIT( g_lis_completions );

static BOOL CALLBACK imgsrc_init_cs_cb( INIT_ONCE *once, void *param, void **ctx )
{
    InitializeCriticalSection( &g_imgsrc_cs );
    return TRUE;
}

static void lock_imgsrc( void )
{
    InitOnceExecuteOnce( &g_imgsrc_cs_once, imgsrc_init_cs_cb, NULL, NULL );
    EnterCriticalSection( &g_imgsrc_cs );
}

static void unlock_imgsrc( void )
{
    LeaveCriticalSection( &g_imgsrc_cs );
}

struct xaml_image_source
{
    struct xaml_object obj;
    IImageSource IImageSource_iface;
    IBitmapSource IBitmapSource_iface;
    IBitmapImage IBitmapImage_iface;
    IBitmapImage2 IBitmapImage2_iface;
    IBitmapImage3 IBitmapImage3_iface;
    IWriteableBitmap IWriteableBitmap_iface;
    ISurfaceImageSource ISurfaceImageSource_iface;
    ISvgImageSource ISvgImageSource_iface;

    INT32 pixel_width;
    INT32 pixel_height;
    BitmapCreateOptions create_options;
    IUriRuntimeClass *uri_source;
    INT32 decode_pixel_width;
    INT32 decode_pixel_height;
    DecodePixelType decode_pixel_type;
    boolean is_animated;
    boolean is_playing;
    boolean auto_play;
    IBuffer *pixel_buffer;
    DOUBLE raster_width;
    DOUBLE raster_height;

    /* Decoded 32bpp PBGRA pixel buffer & async load state (protected by g_imgsrc_cs) */
    BYTE *pixels;
    UINT32 pixels_w;
    UINT32 pixels_h;
    UINT32 generation;
    UINT32 load_seq;
    BOOL load_started;
    BOOL load_done;
    BOOL load_failed;
    BOOL events_fired;
    struct list subscribers;

    struct xaml_event_list ev_download_progress;
    struct xaml_event_list ev_image_opened;
    struct xaml_event_list ev_image_failed;
    struct xaml_event_list ev_svg_opened;
    struct xaml_event_list ev_svg_failed;
};

static inline struct xaml_image_source *imgsrc_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_image_source, obj ); }

static void imgsrc_queue_completion( struct xaml_image_source *im, BOOL succeeded )
{
    struct xaml_imgsrc_completion *comp = calloc( 1, sizeof(*comp) );
    if (!comp) return;
    comp->im = im;
    comp->outer_ref = im->obj.outer;
    comp->succeeded = succeeded;
    if (comp->outer_ref) IInspectable_AddRef( comp->outer_ref );
    lock_imgsrc();
    list_add_tail( &g_imgsrc_completions, &comp->entry );
    unlock_imgsrc();
    xaml_render_post_image_ready();
}

static void imgsrc_commit_pixels( struct xaml_image_source *im, UINT32 expected_seq,
                                  BYTE *pixels, UINT32 w, UINT32 h, BOOL ok )
{
    BOOL commit = FALSE;
    BYTE *old_pixels = NULL;

    TRACE( "imgsrc_commit_pixels(%p): seq=%u ok=%d %ux%u\n", im, expected_seq, ok, w, h );
    lock_imgsrc();
    if (!expected_seq || im->load_seq == expected_seq)
    {
        old_pixels = im->pixels;
        im->pixels = ok ? pixels : NULL;
        im->pixels_w = ok ? w : 0;
        im->pixels_h = ok ? h : 0;
        im->pixel_width = ok ? (INT32)w : 0;
        im->pixel_height = ok ? (INT32)h : 0;
        im->generation++;
        im->load_done = TRUE;
        im->load_failed = !ok;
        im->events_fired = FALSE;
        {
            struct xaml_imgsrc_sub *sub;
            LIST_FOR_EACH_ENTRY( sub, &im->subscribers, struct xaml_imgsrc_sub, entry )
                sub->notified = FALSE;
        }
        commit = TRUE;
    }
    unlock_imgsrc();

    if (commit)
    {
        free( old_pixels );
        if (!ok) free( pixels );
        imgsrc_queue_completion( im, ok );
    }
    else
    {
        free( pixels );
    }
}

static BOOL imgsrc_read_ras_bytes( IRandomAccessStream *s, BYTE **out_data, UINT32 *out_len )
{
    IInputStream *istream = NULL;
    IBufferFactory *bf = NULL;
    HSTRING hbcls = NULL;
    UINT64 stream_sz = 0, pos = 0;
    BYTE *acc = NULL;
    UINT32 acc_len = 0, acc_cap = 0;
    const UINT32 max_bytes = 32 * 1024 * 1024;
    UINT32 chunk_sz;

    if (!s || !out_data || !out_len) return FALSE;
    *out_data = NULL;
    *out_len = 0;

    IRandomAccessStream_get_Size( s, &stream_sz );
    IRandomAccessStream_get_Position( s, &pos );
    if (stream_sz > 0 && pos >= stream_sz)
    {
        IRandomAccessStream_Seek( s, 0 );
        pos = 0;
    }
    if (stream_sz > max_bytes) return FALSE;

    if (FAILED(IRandomAccessStream_QueryInterface( s, &IID_IInputStream, (void **)&istream )) || !istream)
        return FALSE;

    if (FAILED(WindowsCreateString( L"Windows.Storage.Streams.Buffer", 30, &hbcls )) || !hbcls)
    {
        IInputStream_Release( istream );
        return FALSE;
    }
    if (FAILED(RoGetActivationFactory( hbcls, &IID_IBufferFactory, (void **)&bf )) || !bf)
    {
        WindowsDeleteString( hbcls );
        IInputStream_Release( istream );
        return FALSE;
    }
    WindowsDeleteString( hbcls );

    chunk_sz = (stream_sz > pos && (stream_sz - pos) <= 1024 * 1024) ? (UINT32)(stream_sz - pos) : 65536;
    if (chunk_sz == 0) chunk_sz = 65536;

    while (acc_len < max_bytes)
    {
        IBuffer *buf = NULL, *res_buf = NULL;
        IAsyncOperationWithProgress_IBuffer_UINT32 *rop = NULL;
        IAsyncInfo *ainfo = NULL;
        UINT32 blen = 0;
        HRESULT hr;

        if (FAILED(IBufferFactory_Create( bf, chunk_sz, &buf )) || !buf) break;
        hr = IInputStream_ReadAsync( istream, buf, chunk_sz, InputStreamOptions_None, &rop );
        if (FAILED(hr) || !rop) { IBuffer_Release( buf ); break; }

        if (SUCCEEDED(IAsyncOperationWithProgress_IBuffer_UINT32_QueryInterface( rop, &IID_IAsyncInfo, (void **)&ainfo )) && ainfo)
        {
            AsyncStatus st = Started;
            DWORD start_tick = GetTickCount();
            while (SUCCEEDED(IAsyncInfo_get_Status( ainfo, &st )) && st == Started)
            {
                if (GetTickCount() - start_tick > 5000) break;
                Sleep( 1 );
            }
            IAsyncInfo_Release( ainfo );
        }

        hr = IAsyncOperationWithProgress_IBuffer_UINT32_GetResults( rop, &res_buf );
        IAsyncOperationWithProgress_IBuffer_UINT32_Release( rop );
        if (SUCCEEDED(hr) && res_buf)
        {
            IBuffer_get_Length( res_buf, &blen );
            if (blen > 0)
            {
                IBufferByteAccess *bba = NULL;
                if (SUCCEEDED(IBuffer_QueryInterface( res_buf, &IID_IBufferByteAccess, (void **)&bba )) && bba)
                {
                    BYTE *raw = NULL;
                    if (SUCCEEDED(IBufferByteAccess_Buffer( bba, &raw )) && raw)
                    {
                        if (acc_len + blen > acc_cap)
                        {
                            UINT32 nc = acc_cap ? acc_cap * 2 : (stream_sz > pos ? (UINT32)(stream_sz - pos) : 65536);
                            BYTE *nb;
                            while (nc < acc_len + blen) nc *= 2;
                            nb = realloc( acc, nc );
                            if (nb) { acc = nb; acc_cap = nc; }
                        }
                        if (acc && acc_len + blen <= acc_cap)
                        {
                            memcpy( acc + acc_len, raw, blen );
                            acc_len += blen;
                        }
                    }
                    IBufferByteAccess_Release( bba );
                }
            }
            IBuffer_Release( res_buf );
        }
        IBuffer_Release( buf );
        if (blen == 0) break;
        if (stream_sz > 0 && acc_len >= (UINT32)(stream_sz - pos)) break;
    }

    IBufferFactory_Release( bf );
    IInputStream_Release( istream );

    if (acc && acc_len > 0)
    {
        *out_data = acc;
        *out_len = acc_len;
        return TRUE;
    }
    free( acc );
    return FALSE;
}

struct imgsrc_http_task
{
    struct xaml_image_source *im;
    IInspectable *outer_ref;
    WCHAR *uri;
    UINT32 seq;
    UINT32 decode_w;
    UINT32 decode_h;
};

static DWORD WINAPI imgsrc_http_worker_thread( void *param )
{
    struct imgsrc_http_task *task = param;
    BYTE *raw = NULL, *pixels = NULL;
    UINT32 raw_len = 0, w = 0, h = 0;
    BOOL ok = FALSE;

    CoInitializeEx( NULL, COINIT_MULTITHREADED );

    if (xaml_render_download_http_bytes( task->uri, &raw, &raw_len ) && raw && raw_len > 0)
    {
        ok = xaml_render_decode_wic_bytes( raw, raw_len, task->decode_w, task->decode_h, &pixels, &w, &h );
    }
    free( raw );

    if (ok && pixels && w > 0 && h > 0)
    {
        /* Cache decoded pixels for duplicate URI requests */
        lock_imgsrc();
        {
            struct xaml_imgsrc_uri_cache *ce = NULL, *cur;
            LIST_FOR_EACH_ENTRY( cur, &g_imgsrc_uri_cache, struct xaml_imgsrc_uri_cache, entry )
            {
                if (!wcscmp( cur->uri, task->uri )) { ce = cur; break; }
            }
            if (!ce)
            {
                ce = calloc( 1, sizeof(*ce) );
                if (ce)
                {
                    ce->uri = wcsdup( task->uri );
                    ce->pixels = malloc( (size_t)w * h * 4 );
                    if (ce->uri && ce->pixels)
                    {
                        memcpy( ce->pixels, pixels, (size_t)w * h * 4 );
                        ce->width = w;
                        ce->height = h;
                        list_add_tail( &g_imgsrc_uri_cache, &ce->entry );
                    }
                    else
                    {
                        free( ce->uri );
                        free( ce->pixels );
                        free( ce );
                    }
                }
            }
        }
        unlock_imgsrc();
    }

    imgsrc_commit_pixels( task->im, task->seq, pixels, w, h, ok );

    if (task->outer_ref) IInspectable_Release( task->outer_ref );
    free( task->uri );
    free( task );
    CoUninitialize();
    return 0;
}

static void imgsrc_start_load_uri( struct xaml_image_source *im, IUriRuntimeClass *uri )
{
    HSTRING uri_hs = NULL;
    const WCHAR *uri_str;
    UINT32 seq, dw, dh;

    if (!im) return;

    lock_imgsrc();
    im->load_seq++;
    seq = im->load_seq;
    im->load_started = (uri != NULL);
    im->load_done = FALSE;
    im->load_failed = FALSE;
    im->events_fired = FALSE;
    dw = im->decode_pixel_width > 0 ? (UINT32)im->decode_pixel_width : 0;
    dh = im->decode_pixel_height > 0 ? (UINT32)im->decode_pixel_height : 0;
    if (!uri)
    {
        free( im->pixels );
        im->pixels = NULL;
        im->pixels_w = 0;
        im->pixels_h = 0;
        im->pixel_width = 0;
        im->pixel_height = 0;
        im->generation++;
    }
    unlock_imgsrc();

    if (!uri) return;

    if (FAILED(IUriRuntimeClass_get_AbsoluteUri( uri, &uri_hs )) || !uri_hs)
        IUriRuntimeClass_get_RawUri( uri, &uri_hs );
    if (!uri_hs)
    {
        imgsrc_commit_pixels( im, seq, NULL, 0, 0, FALSE );
        return;
    }

    uri_str = WindowsGetStringRawBuffer( uri_hs, NULL );
    TRACE( "imgsrc_start_load_uri(%p): uri=%s\n", im, debugstr_w( uri_str ) );
    if (!uri_str || !*uri_str)
    {
        WindowsDeleteString( uri_hs );
        imgsrc_commit_pixels( im, seq, NULL, 0, 0, FALSE );
        return;
    }

    if (!_wcsnicmp( uri_str, L"http://", 7 ) || !_wcsnicmp( uri_str, L"https://", 8 ))
    {
        BYTE *cached_px = NULL;
        UINT32 cw = 0, ch = 0;
        BOOL hit = FALSE;

        lock_imgsrc();
        {
            struct xaml_imgsrc_uri_cache *cur;
            LIST_FOR_EACH_ENTRY( cur, &g_imgsrc_uri_cache, struct xaml_imgsrc_uri_cache, entry )
            {
                if (!wcscmp( cur->uri, uri_str ) && !cur->failed && cur->pixels && cur->width && cur->height)
                {
                    cached_px = malloc( (size_t)cur->width * cur->height * 4 );
                    if (cached_px)
                    {
                        memcpy( cached_px, cur->pixels, (size_t)cur->width * cur->height * 4 );
                        cw = cur->width;
                        ch = cur->height;
                        hit = TRUE;
                    }
                    break;
                }
            }
        }
        unlock_imgsrc();

        if (hit)
        {
            imgsrc_commit_pixels( im, seq, cached_px, cw, ch, TRUE );
        }
        else
        {
            struct imgsrc_http_task *task = calloc( 1, sizeof(*task) );
            if (task)
            {
                HANDLE thr;
                task->im = im;
                task->outer_ref = im->obj.outer;
                if (task->outer_ref) IInspectable_AddRef( task->outer_ref );
                task->uri = wcsdup( uri_str );
                task->seq = seq;
                task->decode_w = dw;
                task->decode_h = dh;
                thr = task->uri ? CreateThread( NULL, 0, imgsrc_http_worker_thread, task, 0, NULL ) : NULL;
                if (thr)
                    CloseHandle( thr );
                else
                {
                    if (task->outer_ref) IInspectable_Release( task->outer_ref );
                    free( task->uri );
                    free( task );
                    imgsrc_commit_pixels( im, seq, NULL, 0, 0, FALSE );
                }
            }
        }
    }
    else
    {
        WCHAR path[MAX_PATH * 2];
        BYTE *px = NULL;
        UINT32 w = 0, h = 0;
        BOOL ok = FALSE;

        if (xaml_render_resolve_uri_to_path( uri_str, path, ARRAY_SIZE( path ) ))
            ok = xaml_render_decode_wic_file( path, dw, dh, &px, &w, &h );
        if (!ok)
            WARN( "Local image load failed for URI %s\n", debugstr_w( uri_str ) );
        imgsrc_commit_pixels( im, seq, px, w, h, ok );
    }

    WindowsDeleteString( uri_hs );
}

static HRESULT imgsrc_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_image_source *im = imgsrc_from_obj( o );
    if (IsEqualGUID( r, &IID_IImageSource )) { *out = &im->IImageSource_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_BITMAP_SOURCE || o->class_id == XAML_CLASS_BITMAP_IMAGE || o->class_id == XAML_CLASS_WRITEABLE_BITMAP)
    {
        if (IsEqualGUID( r, &IID_IBitmapSource )) { *out = &im->IBitmapSource_iface; return S_OK; }
    }
    if (o->class_id == XAML_CLASS_BITMAP_IMAGE)
    {
        if (IsEqualGUID( r, &IID_IBitmapImage )) { *out = &im->IBitmapImage_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IBitmapImage2 )) { *out = &im->IBitmapImage2_iface; return S_OK; }
        if (IsEqualGUID( r, &IID_IBitmapImage3 )) { *out = &im->IBitmapImage3_iface; return S_OK; }
    }
    if (o->class_id == XAML_CLASS_WRITEABLE_BITMAP && IsEqualGUID( r, &IID_IWriteableBitmap ))
    { *out = &im->IWriteableBitmap_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_SURFACE_IMAGE_SOURCE && IsEqualGUID( r, &IID_ISurfaceImageSource ))
    { *out = &im->ISurfaceImageSource_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_SVG_IMAGE_SOURCE && IsEqualGUID( r, &IID_ISvgImageSource ))
    { *out = &im->ISvgImageSource_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void imgsrc_destroy_hook( struct xaml_object *o )
{
    struct xaml_image_source *im = imgsrc_from_obj( o );
    struct xaml_imgsrc_sub *sub, *next;
    lock_imgsrc();
    LIST_FOR_EACH_ENTRY_SAFE( sub, next, &im->subscribers, struct xaml_imgsrc_sub, entry )
    {
        list_remove( &sub->entry );
        free( sub );
    }
    free( im->pixels );
    im->pixels = NULL;
    unlock_imgsrc();
    if (im->uri_source) IUriRuntimeClass_Release( im->uri_source );
    if (im->pixel_buffer) IBuffer_Release( im->pixel_buffer );
    xaml_event_list_destroy( &im->ev_download_progress );
    xaml_event_list_destroy( &im->ev_image_opened );
    xaml_event_list_destroy( &im->ev_image_failed );
    xaml_event_list_destroy( &im->ev_svg_opened );
    xaml_event_list_destroy( &im->ev_svg_failed );
}

static HRESULT WINAPI bimg_put_UriSource( IBitmapImage *i, IUriRuntimeClass *v );
static HRESULT WINAPI svg_put_UriSource( ISvgImageSource *i, IUriRuntimeClass *v );

static HRESULT imgsrc_set_prop_hook( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_image_source *im = imgsrc_from_obj( o );
    if (!wcscmp( name, L"UriSource" ))
    {
        IUriRuntimeClass *uri = NULL;
        if (SUCCEEDED(xaml_unbox_uri( val, &uri )))
        {
            if (o->class_id == XAML_CLASS_SVG_IMAGE_SOURCE)
                svg_put_UriSource( &im->ISvgImageSource_iface, uri );
            else
                bimg_put_UriSource( &im->IBitmapImage_iface, uri );
            if (uri) IUriRuntimeClass_Release( uri );
            return S_OK;
        }
    }
    else if (!wcscmp( name, L"DecodePixelWidth" ))
    {
        INT32 v;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) { im->decode_pixel_width = v; return S_OK; }
    }
    else if (!wcscmp( name, L"DecodePixelHeight" ))
    {
        INT32 v;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) { im->decode_pixel_height = v; return S_OK; }
    }
    else if (!wcscmp( name, L"CreateOptions" ))
    {
        INT32 v;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) { im->create_options = (BitmapCreateOptions)v; return S_OK; }
    }
    else if (!wcscmp( name, L"DecodePixelType" ))
    {
        INT32 v;
        if (SUCCEEDED(xaml_unbox_int32( val, &v ))) { im->decode_pixel_type = (DecodePixelType)v; return S_OK; }
    }
    else if (!wcscmp( name, L"AutoPlay" ))
    {
        boolean b;
        if (SUCCEEDED(xaml_unbox_boolean( val, &b ))) { im->auto_play = b; return S_OK; }
    }
    else if (!wcscmp( name, L"RasterizePixelWidth" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { im->raster_width = d; return S_OK; }
    }
    else if (!wcscmp( name, L"RasterizePixelHeight" ))
    {
        DOUBLE d;
        if (SUCCEEDED(xaml_unbox_double( val, &d ))) { im->raster_height = d; return S_OK; }
    }
    return E_NOTIMPL;
}

static HRESULT imgsrc_get_prop_hook( struct xaml_object *o, const WCHAR *name, IInspectable **val )
{
    struct xaml_image_source *im = imgsrc_from_obj( o );
    if (!wcscmp( name, L"UriSource" ))
    {
        *val = (IInspectable *)im->uri_source;
        if (*val) IInspectable_AddRef( *val );
        return S_OK;
    }
    if (!wcscmp( name, L"PixelWidth" )) return xaml_box_int32( im->pixel_width, val );
    if (!wcscmp( name, L"PixelHeight" )) return xaml_box_int32( im->pixel_height, val );
    if (!wcscmp( name, L"DecodePixelWidth" )) return xaml_box_int32( im->decode_pixel_width, val );
    if (!wcscmp( name, L"DecodePixelHeight" )) return xaml_box_int32( im->decode_pixel_height, val );
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks imgsrc_hooks =
{
    &xaml_dependency_object_hooks, imgsrc_qi_hook, imgsrc_destroy_hook,
    NULL, NULL, NULL, NULL, NULL, NULL,
    imgsrc_set_prop_hook, imgsrc_get_prop_hook, NULL, NULL
};

DEFINE_XAML_IINSPECTABLE( imgsrc, IImageSource, struct xaml_image_source, &impl->obj )
static const IImageSourceVtbl imgsrc_vtbl =
{ imgsrc_QueryInterface, imgsrc_AddRef, imgsrc_Release, imgsrc_GetIids, imgsrc_GetRuntimeClassName, imgsrc_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( bsrc, IBitmapSource, struct xaml_image_source, &impl->obj )
static HRESULT WINAPI bsrc_get_PixelWidth( IBitmapSource *i, INT32 *v ) { *v = impl_from_IBitmapSource( i )->pixel_width; return S_OK; }
static HRESULT WINAPI bsrc_get_PixelHeight( IBitmapSource *i, INT32 *v ) { *v = impl_from_IBitmapSource( i )->pixel_height; return S_OK; }

static HRESULT bsrc_load_from_stream( struct xaml_image_source *im, IRandomAccessStream *s )
{
    BYTE *raw = NULL, *px = NULL;
    UINT32 raw_len = 0, w = 0, h = 0, seq, dw, dh;
    BOOL ok = FALSE;

    if (!s) return E_INVALIDARG;

    lock_imgsrc();
    im->load_seq++;
    seq = im->load_seq;
    im->load_started = TRUE;
    im->load_done = FALSE;
    im->load_failed = FALSE;
    im->events_fired = FALSE;
    dw = im->decode_pixel_width > 0 ? (UINT32)im->decode_pixel_width : 0;
    dh = im->decode_pixel_height > 0 ? (UINT32)im->decode_pixel_height : 0;
    unlock_imgsrc();

    if (imgsrc_read_ras_bytes( s, &raw, &raw_len ) && raw && raw_len > 0)
    {
        ok = xaml_render_decode_wic_bytes( raw, raw_len, dw, dh, &px, &w, &h );
        TRACE( "bsrc_load_from_stream(%p): read %u bytes, decode ok=%d (%ux%u)\n", im, raw_len, ok, w, h );
    }
    else
        WARN( "BitmapSource SetSource: failed to read bytes from stream %p\n", s );
    free( raw );

    imgsrc_commit_pixels( im, seq, px, w, h, ok );
    return S_OK;
}

static HRESULT WINAPI bsrc_SetSource( IBitmapSource *i, IRandomAccessStream *s )
{
    return bsrc_load_from_stream( impl_from_IBitmapSource( i ), s );
}
static HRESULT WINAPI bsrc_SetSourceAsync( IBitmapSource *i, IRandomAccessStream *s, IAsyncAction **res )
{
    bsrc_load_from_stream( impl_from_IBitmapSource( i ), s );
    return xaml_media_create_completed_action( res );
}
static const IBitmapSourceVtbl bsrc_vtbl =
{ bsrc_QueryInterface, bsrc_AddRef, bsrc_Release, bsrc_GetIids, bsrc_GetRuntimeClassName, bsrc_GetTrustLevel, bsrc_get_PixelWidth, bsrc_get_PixelHeight, bsrc_SetSource, bsrc_SetSourceAsync };

DEFINE_XAML_IINSPECTABLE( bimg, IBitmapImage, struct xaml_image_source, &impl->obj )
static HRESULT WINAPI bimg_get_CreateOptions( IBitmapImage *i, BitmapCreateOptions *v ) { *v = impl_from_IBitmapImage( i )->create_options; return S_OK; }
static HRESULT WINAPI bimg_put_CreateOptions( IBitmapImage *i, BitmapCreateOptions v ) { impl_from_IBitmapImage( i )->create_options = v; return S_OK; }
static HRESULT WINAPI bimg_get_UriSource( IBitmapImage *i, IUriRuntimeClass **v )
{
    struct xaml_image_source *im = impl_from_IBitmapImage( i );
    *v = im->uri_source;
    if (*v) IUriRuntimeClass_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI bimg_put_UriSource( IBitmapImage *i, IUriRuntimeClass *v )
{
    struct xaml_image_source *im = impl_from_IBitmapImage( i );
    if (im->uri_source) IUriRuntimeClass_Release( im->uri_source );
    im->uri_source = v;
    if (v) IUriRuntimeClass_AddRef( v );
    imgsrc_start_load_uri( im, v );
    return S_OK;
}
static HRESULT WINAPI bimg_get_DecodePixelWidth( IBitmapImage *i, INT32 *v ) { *v = impl_from_IBitmapImage( i )->decode_pixel_width; return S_OK; }
static HRESULT WINAPI bimg_put_DecodePixelWidth( IBitmapImage *i, INT32 v ) { impl_from_IBitmapImage( i )->decode_pixel_width = v; return S_OK; }
static HRESULT WINAPI bimg_get_DecodePixelHeight( IBitmapImage *i, INT32 *v ) { *v = impl_from_IBitmapImage( i )->decode_pixel_height; return S_OK; }
static HRESULT WINAPI bimg_put_DecodePixelHeight( IBitmapImage *i, INT32 v ) { impl_from_IBitmapImage( i )->decode_pixel_height = v; return S_OK; }
static HRESULT WINAPI bimg_add_DownloadProgress( IBitmapImage *i, IDownloadProgressEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IBitmapImage( i )->ev_download_progress, (IUnknown *)h, t ); }
static HRESULT WINAPI bimg_remove_DownloadProgress( IBitmapImage *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IBitmapImage( i )->ev_download_progress, t ); }
static HRESULT WINAPI bimg_add_ImageOpened( IBitmapImage *i, IRoutedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IBitmapImage( i )->ev_image_opened, (IUnknown *)h, t ); }
static HRESULT WINAPI bimg_remove_ImageOpened( IBitmapImage *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IBitmapImage( i )->ev_image_opened, t ); }
static HRESULT WINAPI bimg_add_ImageFailed( IBitmapImage *i, IExceptionRoutedEventHandler *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_IBitmapImage( i )->ev_image_failed, (IUnknown *)h, t ); }
static HRESULT WINAPI bimg_remove_ImageFailed( IBitmapImage *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_IBitmapImage( i )->ev_image_failed, t ); }
static const IBitmapImageVtbl bimg_vtbl =
{
    bimg_QueryInterface, bimg_AddRef, bimg_Release, bimg_GetIids, bimg_GetRuntimeClassName, bimg_GetTrustLevel,
    bimg_get_CreateOptions, bimg_put_CreateOptions, bimg_get_UriSource, bimg_put_UriSource,
    bimg_get_DecodePixelWidth, bimg_put_DecodePixelWidth, bimg_get_DecodePixelHeight, bimg_put_DecodePixelHeight,
    bimg_add_DownloadProgress, bimg_remove_DownloadProgress, bimg_add_ImageOpened, bimg_remove_ImageOpened,
    bimg_add_ImageFailed, bimg_remove_ImageFailed
};

DEFINE_XAML_IINSPECTABLE( bimg2, IBitmapImage2, struct xaml_image_source, &impl->obj )
static HRESULT WINAPI bimg2_get_DecodePixelType( IBitmapImage2 *i, DecodePixelType *v ) { *v = impl_from_IBitmapImage2( i )->decode_pixel_type; return S_OK; }
static HRESULT WINAPI bimg2_put_DecodePixelType( IBitmapImage2 *i, DecodePixelType v ) { impl_from_IBitmapImage2( i )->decode_pixel_type = v; return S_OK; }
static const IBitmapImage2Vtbl bimg2_vtbl =
{ bimg2_QueryInterface, bimg2_AddRef, bimg2_Release, bimg2_GetIids, bimg2_GetRuntimeClassName, bimg2_GetTrustLevel, bimg2_get_DecodePixelType, bimg2_put_DecodePixelType };

DEFINE_XAML_IINSPECTABLE( bimg3, IBitmapImage3, struct xaml_image_source, &impl->obj )
static HRESULT WINAPI bimg3_get_IsAnimatedBitmap( IBitmapImage3 *i, boolean *v ) { *v = impl_from_IBitmapImage3( i )->is_animated; return S_OK; }
static HRESULT WINAPI bimg3_get_IsPlaying( IBitmapImage3 *i, boolean *v ) { *v = impl_from_IBitmapImage3( i )->is_playing; return S_OK; }
static HRESULT WINAPI bimg3_get_AutoPlay( IBitmapImage3 *i, boolean *v ) { *v = impl_from_IBitmapImage3( i )->auto_play; return S_OK; }
static HRESULT WINAPI bimg3_put_AutoPlay( IBitmapImage3 *i, boolean v ) { impl_from_IBitmapImage3( i )->auto_play = v; return S_OK; }
static HRESULT WINAPI bimg3_Play( IBitmapImage3 *i ) { impl_from_IBitmapImage3( i )->is_playing = TRUE; return S_OK; }
static HRESULT WINAPI bimg3_Stop( IBitmapImage3 *i ) { impl_from_IBitmapImage3( i )->is_playing = FALSE; return S_OK; }
static const IBitmapImage3Vtbl bimg3_vtbl =
{ bimg3_QueryInterface, bimg3_AddRef, bimg3_Release, bimg3_GetIids, bimg3_GetRuntimeClassName, bimg3_GetTrustLevel, bimg3_get_IsAnimatedBitmap, bimg3_get_IsPlaying, bimg3_get_AutoPlay, bimg3_put_AutoPlay, bimg3_Play, bimg3_Stop };

DEFINE_XAML_IINSPECTABLE( wbmp, IWriteableBitmap, struct xaml_image_source, &impl->obj )
static HRESULT WINAPI wbmp_get_PixelBuffer( IWriteableBitmap *i, IBuffer **v )
{
    struct xaml_image_source *im = impl_from_IWriteableBitmap( i );
    if (!im->pixel_buffer)
        im->pixel_buffer = create_pixel_buffer( (UINT32)(im->pixel_width * im->pixel_height * 4) );
    *v = im->pixel_buffer;
    if (*v) IBuffer_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI wbmp_Invalidate( IWriteableBitmap *i )
{
    struct xaml_image_source *im = impl_from_IWriteableBitmap( i );
    struct xaml_window *win;
    lock_imgsrc();
    im->generation++;
    unlock_imgsrc();
    win = xaml_get_current_window();
    if (win) xaml_window_schedule_render( win, FALSE );
    return S_OK;
}
static const IWriteableBitmapVtbl wbmp_vtbl =
{ wbmp_QueryInterface, wbmp_AddRef, wbmp_Release, wbmp_GetIids, wbmp_GetRuntimeClassName, wbmp_GetTrustLevel, wbmp_get_PixelBuffer, wbmp_Invalidate };

DEFINE_XAML_IINSPECTABLE( sis, ISurfaceImageSource, struct xaml_image_source, &impl->obj )
static const ISurfaceImageSourceVtbl sis_vtbl =
{ sis_QueryInterface, sis_AddRef, sis_Release, sis_GetIids, sis_GetRuntimeClassName, sis_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( svg, ISvgImageSource, struct xaml_image_source, &impl->obj )
static HRESULT WINAPI svg_get_UriSource( ISvgImageSource *i, IUriRuntimeClass **v )
{
    struct xaml_image_source *im = impl_from_ISvgImageSource( i );
    *v = im->uri_source;
    if (*v) IUriRuntimeClass_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI svg_put_UriSource( ISvgImageSource *i, IUriRuntimeClass *v )
{
    struct xaml_image_source *im = impl_from_ISvgImageSource( i );
    if (im->uri_source) IUriRuntimeClass_Release( im->uri_source );
    im->uri_source = v;
    if (v) IUriRuntimeClass_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI svg_get_RasterW( ISvgImageSource *i, DOUBLE *v ) { *v = impl_from_ISvgImageSource( i )->raster_width; return S_OK; }
static HRESULT WINAPI svg_put_RasterW( ISvgImageSource *i, DOUBLE v ) { impl_from_ISvgImageSource( i )->raster_width = v; return S_OK; }
static HRESULT WINAPI svg_get_RasterH( ISvgImageSource *i, DOUBLE *v ) { *v = impl_from_ISvgImageSource( i )->raster_height; return S_OK; }
static HRESULT WINAPI svg_put_RasterH( ISvgImageSource *i, DOUBLE v ) { impl_from_ISvgImageSource( i )->raster_height = v; return S_OK; }
static HRESULT WINAPI svg_add_Opened( ISvgImageSource *i, ITypedEventHandler_SvgImageSource_SvgImageSourceOpenedEventArgs *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_ISvgImageSource( i )->ev_svg_opened, (IUnknown *)h, t ); }
static HRESULT WINAPI svg_remove_Opened( ISvgImageSource *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_ISvgImageSource( i )->ev_svg_opened, t ); }
static HRESULT WINAPI svg_add_OpenFailed( ISvgImageSource *i, ITypedEventHandler_SvgImageSource_SvgImageSourceFailedEventArgs *h, EventRegistrationToken *t )
{ return xaml_event_list_add( &impl_from_ISvgImageSource( i )->ev_svg_failed, (IUnknown *)h, t ); }
static HRESULT WINAPI svg_remove_OpenFailed( ISvgImageSource *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &impl_from_ISvgImageSource( i )->ev_svg_failed, t ); }
static HRESULT WINAPI svg_SetSourceAsync( ISvgImageSource *i, IRandomAccessStream *s, IAsyncOperation_SvgImageSourceLoadStatus **res )
{
    struct svg_load_op *op = calloc( 1, sizeof(*op) );
    if (!op) return E_OUTOFMEMORY;
    op->IAsyncOperation_iface.lpVtbl = &slo_vtbl;
    op->IAsyncInfo_iface.lpVtbl = &sloi_vtbl;
    op->ref = 1;
    op->status = SvgImageSourceLoadStatus_Success;
    *res = &op->IAsyncOperation_iface;
    return S_OK;
}
static const ISvgImageSourceVtbl svg_vtbl =
{
    svg_QueryInterface, svg_AddRef, svg_Release, svg_GetIids, svg_GetRuntimeClassName, svg_GetTrustLevel,
    svg_get_UriSource, svg_put_UriSource, svg_get_RasterW, svg_put_RasterW, svg_get_RasterH, svg_put_RasterH,
    svg_add_Opened, svg_remove_Opened, svg_add_OpenFailed, svg_remove_OpenFailed, svg_SetSourceAsync
};

static struct xaml_image_source *imgsrc_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_image_source *im = calloc( 1, sizeof(*im) );
    if (!im) return NULL;
    xaml_object_init( &im->obj, (enum xaml_class_id)cid, rclass, &imgsrc_hooks, outer );
    im->IImageSource_iface.lpVtbl = &imgsrc_vtbl;
    im->IBitmapSource_iface.lpVtbl = &bsrc_vtbl;
    im->IBitmapImage_iface.lpVtbl = &bimg_vtbl;
    im->IBitmapImage2_iface.lpVtbl = &bimg2_vtbl;
    im->IBitmapImage3_iface.lpVtbl = &bimg3_vtbl;
    im->IWriteableBitmap_iface.lpVtbl = &wbmp_vtbl;
    im->ISurfaceImageSource_iface.lpVtbl = &sis_vtbl;
    im->ISvgImageSource_iface.lpVtbl = &svg_vtbl;
    im->auto_play = TRUE;
    im->raster_width = NAN;
    im->raster_height = NAN;
    list_init( &im->subscribers );
    xaml_event_list_init( &im->ev_download_progress );
    xaml_event_list_init( &im->ev_image_opened );
    xaml_event_list_init( &im->ev_image_failed );
    xaml_event_list_init( &im->ev_svg_opened );
    xaml_event_list_init( &im->ev_svg_failed );
    return im;
}

static struct xaml_image_source *imgsrc_from_iface( IImageSource *src )
{
    struct xaml_object *o;
    if (!src) return NULL;
    o = xaml_object_from_inspectable( (IInspectable *)src );
    if (!o) return NULL;
    if (o->class_id < XAML_CLASS_IMAGE_SOURCE || o->class_id > XAML_CLASS_SVG_IMAGE_SOURCE) return NULL;
    return imgsrc_from_obj( o );
}

HRESULT xaml_image_source_subscribe( IImageSource *src, xaml_image_notify_fn cb, void *ctx )
{
    struct xaml_image_source *im = imgsrc_from_iface( src );
    struct xaml_imgsrc_sub *sub, *cur;
    BOOL already_done = FALSE, ok = FALSE;

    if (!im || !cb) return E_INVALIDARG;
    lock_imgsrc();
    LIST_FOR_EACH_ENTRY( cur, &im->subscribers, struct xaml_imgsrc_sub, entry )
    {
        if (cur->cb == cb && cur->ctx == ctx)
        {
            unlock_imgsrc();
            return S_OK;
        }
    }
    sub = calloc( 1, sizeof(*sub) );
    if (!sub) { unlock_imgsrc(); return E_OUTOFMEMORY; }
    sub->cb = cb;
    sub->ctx = ctx;
    list_add_tail( &im->subscribers, &sub->entry );
    if (im->load_done)
    {
        already_done = TRUE;
        ok = !im->load_failed;
    }
    unlock_imgsrc();

    if (already_done)
        imgsrc_queue_completion( im, ok );
    return S_OK;
}

void xaml_image_source_unsubscribe( IImageSource *src, xaml_image_notify_fn cb, void *ctx )
{
    struct xaml_image_source *im = imgsrc_from_iface( src );
    struct xaml_imgsrc_sub *sub, *next;
    if (!im || !cb) return;
    lock_imgsrc();
    LIST_FOR_EACH_ENTRY_SAFE( sub, next, &im->subscribers, struct xaml_imgsrc_sub, entry )
    {
        if (sub->cb == cb && sub->ctx == ctx)
        {
            list_remove( &sub->entry );
            free( sub );
            break;
        }
    }
    unlock_imgsrc();
}

BOOL xaml_image_source_get_pixels( IImageSource *src, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h, UINT32 *out_gen )
{
    struct xaml_image_source *im = imgsrc_from_iface( src );
    if (!im || !out_pixels || !out_w || !out_h) return FALSE;
    *out_pixels = NULL;
    *out_w = 0;
    *out_h = 0;
    if (out_gen) *out_gen = 0;

    if (im->obj.class_id == XAML_CLASS_WRITEABLE_BITMAP && im->pixel_buffer && im->pixel_width > 0 && im->pixel_height > 0)
    {
        IBufferByteAccess *bba = NULL;
        if (SUCCEEDED(IBuffer_QueryInterface( im->pixel_buffer, &IID_IBufferByteAccess, (void **)&bba )) && bba)
        {
            BYTE *raw = NULL;
            if (SUCCEEDED(IBufferByteAccess_Buffer( bba, &raw )) && raw)
            {
                *out_pixels = raw;
                *out_w = (UINT32)im->pixel_width;
                *out_h = (UINT32)im->pixel_height;
                if (out_gen) *out_gen = im->generation + 1;
                IBufferByteAccess_Release( bba );
                return TRUE;
            }
            IBufferByteAccess_Release( bba );
        }
        return FALSE;
    }

    lock_imgsrc();
    if (im->pixels && im->pixels_w > 0 && im->pixels_h > 0 && !im->load_failed)
    {
        *out_pixels = im->pixels;
        *out_w = im->pixels_w;
        *out_h = im->pixels_h;
        if (out_gen) *out_gen = im->generation;
        unlock_imgsrc();
        return TRUE;
    }
    unlock_imgsrc();
    return FALSE;
}

BOOL xaml_image_source_get_dimensions( IImageSource *src, UINT32 *out_w, UINT32 *out_h )
{
    struct xaml_image_source *im = imgsrc_from_iface( src );
    if (!out_w || !out_h) return FALSE;
    *out_w = 0;
    *out_h = 0;
    if (!im) return FALSE;
    lock_imgsrc();
    if (im->pixels_w > 0 && im->pixels_h > 0)
    {
        *out_w = im->pixels_w;
        *out_h = im->pixels_h;
    }
    else if (im->pixel_width > 0 && im->pixel_height > 0)
    {
        *out_w = (UINT32)im->pixel_width;
        *out_h = (UINT32)im->pixel_height;
    }
    unlock_imgsrc();
    return (*out_w > 0 && *out_h > 0);
}

void xaml_image_source_ensure_loaded( IImageSource *src )
{
    struct xaml_image_source *im = imgsrc_from_iface( src );
    IUriRuntimeClass *uri = NULL;
    BOOL need_load = FALSE;

    if (!im) return;
    lock_imgsrc();
    if (!im->load_started && !im->load_done && im->uri_source)
    {
        uri = im->uri_source;
        IUriRuntimeClass_AddRef( uri );
        need_load = TRUE;
    }
    unlock_imgsrc();

    if (need_load && uri)
    {
        imgsrc_start_load_uri( im, uri );
        IUriRuntimeClass_Release( uri );
    }
}

/* Imaging Factories */
struct imgsrc_factory { IActivationFactory IActivationFactory_iface; IImageSourceFactory IImageSourceFactory_iface; };
static inline struct imgsrc_factory *imsf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct imgsrc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI imsf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct imgsrc_factory *f = imsf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IImageSourceFactory )) { *o = &f->IImageSourceFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl imsf_vtbl =
{ imsf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( imsf_cf, IImageSourceFactory, struct imgsrc_factory, IActivationFactory_iface )
static const IImageSourceFactoryVtbl imsf_cf_vtbl =
{ imsf_cf_QueryInterface, imsf_cf_AddRef, imsf_cf_Release, imsf_cf_GetIids, imsf_cf_GetRuntimeClassName, imsf_cf_GetTrustLevel };
static struct imgsrc_factory imgsrc_factory_inst = { { &imsf_vtbl }, { &imsf_cf_vtbl } };

struct bsrc_factory { IActivationFactory IActivationFactory_iface; IBitmapSourceFactory IBitmapSourceFactory_iface; IBitmapSourceStatics IBitmapSourceStatics_iface; };
static inline struct bsrc_factory *bsrcf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bsrc_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bsrcf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct bsrc_factory *f = bsrcf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBitmapSourceFactory )) { *o = &f->IBitmapSourceFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBitmapSourceStatics )) { *o = &f->IBitmapSourceStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl bsrcf_vtbl =
{ bsrcf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( bsrcf_cf, IBitmapSourceFactory, struct bsrc_factory, IActivationFactory_iface )
static HRESULT WINAPI bsrcf_cf_CreateInstance( IBitmapSourceFactory *i, IInspectable *outer, IInspectable **inner, IBitmapSource **out )
{
    struct xaml_image_source *im;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    im = imgsrc_alloc( XAML_CLASS_BITMAP_SOURCE, RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapSource, outer );
    if (!im) return E_OUTOFMEMORY;
    if (inner) { *inner = &im->obj.inner_inspectable; *out = &im->IBitmapSource_iface; IInspectable_AddRef( im->obj.outer ); }
    else *out = &im->IBitmapSource_iface;
    return S_OK;
}
static const IBitmapSourceFactoryVtbl bsrcf_cf_vtbl =
{ bsrcf_cf_QueryInterface, bsrcf_cf_AddRef, bsrcf_cf_Release, bsrcf_cf_GetIids, bsrcf_cf_GetRuntimeClassName, bsrcf_cf_GetTrustLevel, bsrcf_cf_CreateInstance };
DEFINE_IINSPECTABLE( bsrcf_st, IBitmapSourceStatics, struct bsrc_factory, IActivationFactory_iface )
static HRESULT WINAPI bsrcf_st_PW( IBitmapSourceStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bs_pixel_width, v ); }
static HRESULT WINAPI bsrcf_st_PH( IBitmapSourceStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bs_pixel_height, v ); }
static const IBitmapSourceStaticsVtbl bsrcf_st_vtbl =
{ bsrcf_st_QueryInterface, bsrcf_st_AddRef, bsrcf_st_Release, bsrcf_st_GetIids, bsrcf_st_GetRuntimeClassName, bsrcf_st_GetTrustLevel, bsrcf_st_PW, bsrcf_st_PH };
static struct bsrc_factory bsrc_factory_inst = { { &bsrcf_vtbl }, { &bsrcf_cf_vtbl }, { &bsrcf_st_vtbl } };

struct bimg_factory
{
    IActivationFactory IActivationFactory_iface;
    IBitmapImageFactory IBitmapImageFactory_iface;
    IBitmapImageStatics IBitmapImageStatics_iface;
    IBitmapImageStatics2 IBitmapImageStatics2_iface;
    IBitmapImageStatics3 IBitmapImageStatics3_iface;
};
static inline struct bimg_factory *bimgf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct bimg_factory, IActivationFactory_iface ); }
static HRESULT WINAPI bimgf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct bimg_factory *f = bimgf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBitmapImageFactory )) { *o = &f->IBitmapImageFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBitmapImageStatics )) { *o = &f->IBitmapImageStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBitmapImageStatics2 )) { *o = &f->IBitmapImageStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IBitmapImageStatics3 )) { *o = &f->IBitmapImageStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI bimgf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_image_source *im = imgsrc_alloc( XAML_CLASS_BITMAP_IMAGE, RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, NULL );
    if (!im) return E_OUTOFMEMORY;
    *out = (IInspectable *)&im->IBitmapImage_iface;
    return S_OK;
}
static const IActivationFactoryVtbl bimgf_vtbl =
{ bimgf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, bimgf_Activate };
DEFINE_IINSPECTABLE( bimgf_cf, IBitmapImageFactory, struct bimg_factory, IActivationFactory_iface )
static HRESULT WINAPI bimgf_cf_CreateWithUri( IBitmapImageFactory *i, IUriRuntimeClass *uri, IBitmapImage **out )
{
    struct xaml_image_source *im;
    if (!out) return E_POINTER;
    im = imgsrc_alloc( XAML_CLASS_BITMAP_IMAGE, RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, NULL );
    if (!im) return E_OUTOFMEMORY;
    im->uri_source = uri;
    if (uri)
    {
        IUriRuntimeClass_AddRef( uri );
        imgsrc_start_load_uri( im, uri );
    }
    *out = &im->IBitmapImage_iface;
    return S_OK;
}
static const IBitmapImageFactoryVtbl bimgf_cf_vtbl =
{ bimgf_cf_QueryInterface, bimgf_cf_AddRef, bimgf_cf_Release, bimgf_cf_GetIids, bimgf_cf_GetRuntimeClassName, bimgf_cf_GetTrustLevel, bimgf_cf_CreateWithUri };
DEFINE_IINSPECTABLE( bimgf_st1, IBitmapImageStatics, struct bimg_factory, IActivationFactory_iface )
static HRESULT WINAPI bimgf_st_CO( IBitmapImageStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_create_options, v ); }
static HRESULT WINAPI bimgf_st_US( IBitmapImageStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_uri_source, v ); }
static HRESULT WINAPI bimgf_st_DW( IBitmapImageStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_decode_pixel_width, v ); }
static HRESULT WINAPI bimgf_st_DH( IBitmapImageStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_decode_pixel_height, v ); }
static const IBitmapImageStaticsVtbl bimgf_st1_vtbl =
{ bimgf_st1_QueryInterface, bimgf_st1_AddRef, bimgf_st1_Release, bimgf_st1_GetIids, bimgf_st1_GetRuntimeClassName, bimgf_st1_GetTrustLevel, bimgf_st_CO, bimgf_st_US, bimgf_st_DW, bimgf_st_DH };
DEFINE_IINSPECTABLE( bimgf_st2, IBitmapImageStatics2, struct bimg_factory, IActivationFactory_iface )
static HRESULT WINAPI bimgf_st_DT( IBitmapImageStatics2 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_decode_pixel_type, v ); }
static const IBitmapImageStatics2Vtbl bimgf_st2_vtbl =
{ bimgf_st2_QueryInterface, bimgf_st2_AddRef, bimgf_st2_Release, bimgf_st2_GetIids, bimgf_st2_GetRuntimeClassName, bimgf_st2_GetTrustLevel, bimgf_st_DT };
DEFINE_IINSPECTABLE( bimgf_st3, IBitmapImageStatics3, struct bimg_factory, IActivationFactory_iface )
static HRESULT WINAPI bimgf_st_IA( IBitmapImageStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_is_animated, v ); }
static HRESULT WINAPI bimgf_st_IP( IBitmapImageStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_is_playing, v ); }
static HRESULT WINAPI bimgf_st_AP( IBitmapImageStatics3 *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_bi_auto_play, v ); }
static const IBitmapImageStatics3Vtbl bimgf_st3_vtbl =
{ bimgf_st3_QueryInterface, bimgf_st3_AddRef, bimgf_st3_Release, bimgf_st3_GetIids, bimgf_st3_GetRuntimeClassName, bimgf_st3_GetTrustLevel, bimgf_st_IA, bimgf_st_IP, bimgf_st_AP };
static struct bimg_factory bimg_factory_inst = { { &bimgf_vtbl }, { &bimgf_cf_vtbl }, { &bimgf_st1_vtbl }, { &bimgf_st2_vtbl }, { &bimgf_st3_vtbl } };

/* WriteableBitmap Factory */
struct wbmp_factory { IActivationFactory IActivationFactory_iface; IWriteableBitmapFactory IWriteableBitmapFactory_iface; };
static inline struct wbmp_factory *wbmpf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct wbmp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI wbmpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct wbmp_factory *f = wbmpf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IWriteableBitmapFactory )) { *o = &f->IWriteableBitmapFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl wbmpf_vtbl =
{ wbmpf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( wbmpf_cf, IWriteableBitmapFactory, struct wbmp_factory, IActivationFactory_iface )
static HRESULT WINAPI wbmpf_cf_Create( IWriteableBitmapFactory *i, INT32 w, INT32 h, IWriteableBitmap **out )
{
    struct xaml_image_source *im;
    if (!out) return E_POINTER;
    if (w <= 0 || h <= 0) return E_INVALIDARG;
    im = imgsrc_alloc( XAML_CLASS_WRITEABLE_BITMAP, RuntimeClass_Windows_UI_Xaml_Media_Imaging_WriteableBitmap, NULL );
    if (!im) return E_OUTOFMEMORY;
    im->pixel_width = w;
    im->pixel_height = h;
    *out = &im->IWriteableBitmap_iface;
    return S_OK;
}
static const IWriteableBitmapFactoryVtbl wbmpf_cf_vtbl =
{ wbmpf_cf_QueryInterface, wbmpf_cf_AddRef, wbmpf_cf_Release, wbmpf_cf_GetIids, wbmpf_cf_GetRuntimeClassName, wbmpf_cf_GetTrustLevel, wbmpf_cf_Create };
static struct wbmp_factory wbmp_factory_inst = { { &wbmpf_vtbl }, { &wbmpf_cf_vtbl } };

/* SurfaceImageSource Factory */
struct sis_factory { IActivationFactory IActivationFactory_iface; ISurfaceImageSourceFactory ISurfaceImageSourceFactory_iface; };
static inline struct sis_factory *sisf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sis_factory, IActivationFactory_iface ); }
static HRESULT WINAPI sisf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct sis_factory *f = sisf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISurfaceImageSourceFactory )) { *o = &f->ISurfaceImageSourceFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl sisf_vtbl =
{ sisf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( sisf_cf, ISurfaceImageSourceFactory, struct sis_factory, IActivationFactory_iface )
static HRESULT WINAPI sisf_cf_Create( ISurfaceImageSourceFactory *i, INT32 w, INT32 h, IInspectable *outer, IInspectable **inner, ISurfaceImageSource **out )
{
    struct xaml_image_source *im;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    im = imgsrc_alloc( XAML_CLASS_SURFACE_IMAGE_SOURCE, RuntimeClass_Windows_UI_Xaml_Media_Imaging_SurfaceImageSource, outer );
    if (!im) return E_OUTOFMEMORY;
    im->pixel_width = w; im->pixel_height = h;
    if (inner) { *inner = &im->obj.inner_inspectable; *out = &im->ISurfaceImageSource_iface; IInspectable_AddRef( im->obj.outer ); }
    else *out = &im->ISurfaceImageSource_iface;
    return S_OK;
}
static HRESULT WINAPI sisf_cf_CreateOp( ISurfaceImageSourceFactory *i, INT32 w, INT32 h, boolean op, IInspectable *outer, IInspectable **inner, ISurfaceImageSource **out )
{ return sisf_cf_Create( i, w, h, outer, inner, out ); }
static const ISurfaceImageSourceFactoryVtbl sisf_cf_vtbl =
{ sisf_cf_QueryInterface, sisf_cf_AddRef, sisf_cf_Release, sisf_cf_GetIids, sisf_cf_GetRuntimeClassName, sisf_cf_GetTrustLevel, sisf_cf_Create, sisf_cf_CreateOp };
static struct sis_factory sis_factory_inst = { { &sisf_vtbl }, { &sisf_cf_vtbl } };

/* SvgImageSource Factory & Statics */
struct svg_factory { IActivationFactory IActivationFactory_iface; ISvgImageSourceFactory ISvgImageSourceFactory_iface; ISvgImageSourceStatics ISvgImageSourceStatics_iface; };
static inline struct svg_factory *svgf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct svg_factory, IActivationFactory_iface ); }
static HRESULT WINAPI svgf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct svg_factory *f = svgf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISvgImageSourceFactory )) { *o = &f->ISvgImageSourceFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ISvgImageSourceStatics )) { *o = &f->ISvgImageSourceStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI svgf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_image_source *im = imgsrc_alloc( XAML_CLASS_SVG_IMAGE_SOURCE, RuntimeClass_Windows_UI_Xaml_Media_Imaging_SvgImageSource, NULL );
    if (!im) return E_OUTOFMEMORY;
    *out = (IInspectable *)&im->ISvgImageSource_iface;
    return S_OK;
}
static const IActivationFactoryVtbl svgf_vtbl =
{ svgf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, svgf_Activate };
DEFINE_IINSPECTABLE( svgf_cf, ISvgImageSourceFactory, struct svg_factory, IActivationFactory_iface )
static HRESULT WINAPI svgf_cf_Create( ISvgImageSourceFactory *i, IInspectable *outer, IInspectable **inner, ISvgImageSource **out )
{
    struct xaml_image_source *im;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    im = imgsrc_alloc( XAML_CLASS_SVG_IMAGE_SOURCE, RuntimeClass_Windows_UI_Xaml_Media_Imaging_SvgImageSource, outer );
    if (!im) return E_OUTOFMEMORY;
    if (inner) { *inner = &im->obj.inner_inspectable; *out = &im->ISvgImageSource_iface; IInspectable_AddRef( im->obj.outer ); }
    else *out = &im->ISvgImageSource_iface;
    return S_OK;
}
static HRESULT WINAPI svgf_cf_CreateUri( ISvgImageSourceFactory *i, IUriRuntimeClass *uri, IInspectable *outer, IInspectable **inner, ISvgImageSource **out )
{
    HRESULT hr = svgf_cf_Create( i, outer, inner, out );
    if (SUCCEEDED(hr) && *out && uri) ISvgImageSource_put_UriSource( *out, uri );
    return hr;
}
static const ISvgImageSourceFactoryVtbl svgf_cf_vtbl =
{ svgf_cf_QueryInterface, svgf_cf_AddRef, svgf_cf_Release, svgf_cf_GetIids, svgf_cf_GetRuntimeClassName, svgf_cf_GetTrustLevel, svgf_cf_Create, svgf_cf_CreateUri };
DEFINE_IINSPECTABLE( svgf_st, ISvgImageSourceStatics, struct svg_factory, IActivationFactory_iface )
static HRESULT WINAPI svgf_st_Uri( ISvgImageSourceStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_svg_uri_source, v ); }
static HRESULT WINAPI svgf_st_RW( ISvgImageSourceStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_svg_raster_w, v ); }
static HRESULT WINAPI svgf_st_RH( ISvgImageSourceStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_svg_raster_h, v ); }
static const ISvgImageSourceStaticsVtbl svgf_st_vtbl =
{ svgf_st_QueryInterface, svgf_st_AddRef, svgf_st_Release, svgf_st_GetIids, svgf_st_GetRuntimeClassName, svgf_st_GetTrustLevel, svgf_st_Uri, svgf_st_RW, svgf_st_RH };
static struct svg_factory svg_factory_inst = { { &svgf_vtbl }, { &svgf_cf_vtbl }, { &svgf_st_vtbl } };

/* ============================================================================
 * Transforms: GeneralTransform, Transform, TranslateTransform, ScaleTransform,
 *             RotateTransform, CompositeTransform, MatrixTransform
 * ============================================================================ */
struct xaml_transform
{
    struct xaml_object obj;
    IGeneralTransform IGeneralTransform_iface;
    IGeneralTransformOverrides IGeneralTransformOverrides_iface;
    ITransform ITransform_iface;
    ITranslateTransform ITranslateTransform_iface;
    IScaleTransform IScaleTransform_iface;
    IRotateTransform IRotateTransform_iface;
    ICompositeTransform ICompositeTransform_iface;
    IMatrixTransform IMatrixTransform_iface;

    DOUBLE center_x;
    DOUBLE center_y;
    DOUBLE scale_x;
    DOUBLE scale_y;
    DOUBLE skew_x;
    DOUBLE skew_y;
    DOUBLE angle;
    DOUBLE tx;
    DOUBLE ty;
    Matrix matrix;
};

static inline struct xaml_transform *xform_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_transform, obj ); }

static Matrix matrix_mul( Matrix a, Matrix b )
{
    Matrix r;
    r.M11 = a.M11 * b.M11 + a.M12 * b.M21;
    r.M12 = a.M11 * b.M12 + a.M12 * b.M22;
    r.M21 = a.M21 * b.M11 + a.M22 * b.M21;
    r.M22 = a.M21 * b.M12 + a.M22 * b.M22;
    r.OffsetX = a.OffsetX * b.M11 + a.OffsetY * b.M21 + b.OffsetX;
    r.OffsetY = a.OffsetX * b.M12 + a.OffsetY * b.M22 + b.OffsetY;
    return r;
}

static Matrix xform_compute_matrix( const struct xaml_transform *t )
{
    Matrix m = { 1.0, 0.0, 0.0, 1.0, 0.0, 0.0 };
    switch ((int)t->obj.class_id)
    {
    case XAML_CLASS_TRANSLATE_TRANSFORM:
        m.OffsetX = t->tx;
        m.OffsetY = t->ty;
        return m;
    case XAML_CLASS_SCALE_TRANSFORM:
        m.M11 = t->scale_x;
        m.M22 = t->scale_y;
        m.OffsetX = t->center_x * (1.0 - t->scale_x);
        m.OffsetY = t->center_y * (1.0 - t->scale_y);
        return m;
    case XAML_CLASS_ROTATE_TRANSFORM:
    {
        DOUBLE rad = t->angle * M_PI / 180.0;
        DOUBLE c = cos( rad ), s = sin( rad );
        m.M11 = c; m.M12 = s; m.M21 = -s; m.M22 = c;
        m.OffsetX = t->center_x - t->center_x * c + t->center_y * s;
        m.OffsetY = t->center_y - t->center_x * s - t->center_y * c;
        return m;
    }
    case XAML_CLASS_COMPOSITE_TRANSFORM:
    {
        Matrix t1 = { 1, 0, 0, 1, -t->center_x, -t->center_y };
        Matrix sc = { t->scale_x, 0, 0, t->scale_y, 0, 0 };
        Matrix sk = { 1, tan( t->skew_y * M_PI / 180.0 ), tan( t->skew_x * M_PI / 180.0 ), 1, 0, 0 };
        DOUBLE rad = t->angle * M_PI / 180.0;
        Matrix rot = { cos( rad ), sin( rad ), -sin( rad ), cos( rad ), 0, 0 };
        Matrix t2 = { 1, 0, 0, 1, t->center_x + t->tx, t->center_y + t->ty };
        m = matrix_mul( t1, sc );
        m = matrix_mul( m, sk );
        m = matrix_mul( m, rot );
        m = matrix_mul( m, t2 );
        return m;
    }
    case XAML_CLASS_MATRIX_TRANSFORM:
        return t->matrix;
    default:
        return m;
    }
}

static Point matrix_apply_point( Matrix m, Point p )
{
    Point out;
    out.X = (FLOAT)(p.X * m.M11 + p.Y * m.M21 + m.OffsetX);
    out.Y = (FLOAT)(p.X * m.M12 + p.Y * m.M22 + m.OffsetY);
    return out;
}

static Rect matrix_apply_rect( Matrix m, Rect r )
{
    Point corners[4];
    FLOAT min_x, max_x, min_y, max_y;
    int k;
    Rect out;

    corners[0].X = r.X;           corners[0].Y = r.Y;
    corners[1].X = r.X + r.Width; corners[1].Y = r.Y;
    corners[2].X = r.X;           corners[2].Y = r.Y + r.Height;
    corners[3].X = r.X + r.Width; corners[3].Y = r.Y + r.Height;

    for (k = 0; k < 4; k++) corners[k] = matrix_apply_point( m, corners[k] );
    min_x = max_x = corners[0].X;
    min_y = max_y = corners[0].Y;
    for (k = 1; k < 4; k++)
    {
        if (corners[k].X < min_x) min_x = corners[k].X;
        if (corners[k].X > max_x) max_x = corners[k].X;
        if (corners[k].Y < min_y) min_y = corners[k].Y;
        if (corners[k].Y > max_y) max_y = corners[k].Y;
    }
    out.X = min_x; out.Y = min_y; out.Width = max_x - min_x; out.Height = max_y - min_y;
    return out;
}

static HRESULT xform_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_transform *t = xform_from_obj( o );
    if (IsEqualGUID( r, &IID_IGeneralTransform )) { *out = &t->IGeneralTransform_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGeneralTransformOverrides )) { *out = &t->IGeneralTransformOverrides_iface; return S_OK; }
    if (o->class_id != XAML_CLASS_GENERAL_TRANSFORM && IsEqualGUID( r, &IID_ITransform ))
    { *out = &t->ITransform_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_TRANSLATE_TRANSFORM && IsEqualGUID( r, &IID_ITranslateTransform ))
    { *out = &t->ITranslateTransform_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_SCALE_TRANSFORM && IsEqualGUID( r, &IID_IScaleTransform ))
    { *out = &t->IScaleTransform_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_ROTATE_TRANSFORM && IsEqualGUID( r, &IID_IRotateTransform ))
    { *out = &t->IRotateTransform_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_COMPOSITE_TRANSFORM && IsEqualGUID( r, &IID_ICompositeTransform ))
    { *out = &t->ICompositeTransform_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_MATRIX_TRANSFORM && IsEqualGUID( r, &IID_IMatrixTransform ))
    { *out = &t->IMatrixTransform_iface; return S_OK; }
    return E_NOINTERFACE;
}

static HRESULT xform_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_transform *t = xform_from_obj( o );
    DOUBLE d;
    if (FAILED(xaml_unbox_double( val, &d ))) return E_NOTIMPL;
    if (!wcscmp( name, L"X" ) || !wcscmp( name, L"TranslateX" )) { t->tx = d; return S_OK; }
    if (!wcscmp( name, L"Y" ) || !wcscmp( name, L"TranslateY" )) { t->ty = d; return S_OK; }
    if (!wcscmp( name, L"ScaleX" )) { t->scale_x = d; return S_OK; }
    if (!wcscmp( name, L"ScaleY" )) { t->scale_y = d; return S_OK; }
    if (!wcscmp( name, L"CenterX" )) { t->center_x = d; return S_OK; }
    if (!wcscmp( name, L"CenterY" )) { t->center_y = d; return S_OK; }
    if (!wcscmp( name, L"Angle" ) || !wcscmp( name, L"Rotation" )) { t->angle = d; return S_OK; }
    if (!wcscmp( name, L"SkewX" )) { t->skew_x = d; return S_OK; }
    if (!wcscmp( name, L"SkewY" )) { t->skew_y = d; return S_OK; }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks xform_hooks =
{ &xaml_dependency_object_hooks, xform_qi_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, xform_set_prop, NULL, NULL, NULL };

/* IGeneralTransform & IGeneralTransformOverrides */
DEFINE_XAML_IINSPECTABLE( gx, IGeneralTransform, struct xaml_transform, &impl->obj )
static HRESULT WINAPI gx_get_Inverse( IGeneralTransform *i, IGeneralTransform **v )
{
    struct xaml_transform *t = impl_from_IGeneralTransform( i );
    IGeneralTransformOverrides *ov = NULL;
    HRESULT hr;
    if (SUCCEEDED(xaml_object_qi_outer( &t->obj, &IID_IGeneralTransformOverrides, (void **)&ov )))
    {
        hr = IGeneralTransformOverrides_get_InverseCore( ov, v );
        IGeneralTransformOverrides_Release( ov );
        return hr;
    }
    return IGeneralTransformOverrides_get_InverseCore( &t->IGeneralTransformOverrides_iface, v );
}
static HRESULT WINAPI gx_TransformPoint( IGeneralTransform *i, Point pt, Point *res )
{
    boolean ok = FALSE;
    HRESULT hr = IGeneralTransform_TryTransform( i, pt, res, &ok );
    if (FAILED(hr)) return hr;
    return ok ? S_OK : E_FAIL;
}
static HRESULT WINAPI gx_TryTransform( IGeneralTransform *i, Point in_pt, Point *out_pt, boolean *res )
{
    struct xaml_transform *t = impl_from_IGeneralTransform( i );
    IGeneralTransformOverrides *ov = NULL;
    HRESULT hr;
    if (SUCCEEDED(xaml_object_qi_outer( &t->obj, &IID_IGeneralTransformOverrides, (void **)&ov )))
    {
        hr = IGeneralTransformOverrides_TryTransformCore( ov, in_pt, out_pt, res );
        IGeneralTransformOverrides_Release( ov );
        return hr;
    }
    return IGeneralTransformOverrides_TryTransformCore( &t->IGeneralTransformOverrides_iface, in_pt, out_pt, res );
}
static HRESULT WINAPI gx_TransformBounds( IGeneralTransform *i, Rect rc, Rect *res )
{
    struct xaml_transform *t = impl_from_IGeneralTransform( i );
    IGeneralTransformOverrides *ov = NULL;
    HRESULT hr;
    if (SUCCEEDED(xaml_object_qi_outer( &t->obj, &IID_IGeneralTransformOverrides, (void **)&ov )))
    {
        hr = IGeneralTransformOverrides_TransformBoundsCore( ov, rc, res );
        IGeneralTransformOverrides_Release( ov );
        return hr;
    }
    return IGeneralTransformOverrides_TransformBoundsCore( &t->IGeneralTransformOverrides_iface, rc, res );
}
static const IGeneralTransformVtbl gx_vtbl =
{ gx_QueryInterface, gx_AddRef, gx_Release, gx_GetIids, gx_GetRuntimeClassName, gx_GetTrustLevel, gx_get_Inverse, gx_TransformPoint, gx_TryTransform, gx_TransformBounds };

DEFINE_XAML_IINSPECTABLE( gx_ov, IGeneralTransformOverrides, struct xaml_transform, &impl->obj )
static HRESULT WINAPI gx_ov_get_InverseCore( IGeneralTransformOverrides *i, IGeneralTransform **v )
{
    struct xaml_transform *t = impl_from_IGeneralTransformOverrides( i );
    Matrix m = xform_compute_matrix( t );
    DOUBLE det = m.M11 * m.M22 - m.M12 * m.M21;
    Matrix inv;
    IMatrixTransform *mt = NULL;
    HRESULT hr;
    if (!v) return E_POINTER;
    *v = NULL;
    if (fabs( det ) < 1e-12) return S_OK;
    inv.M11 = m.M22 / det;
    inv.M12 = -m.M12 / det;
    inv.M21 = -m.M21 / det;
    inv.M22 = m.M11 / det;
    inv.OffsetX = (m.M21 * m.OffsetY - m.M22 * m.OffsetX) / det;
    inv.OffsetY = (m.M12 * m.OffsetX - m.M11 * m.OffsetY) / det;
    hr = xaml_media_create_matrix_transform( inv, &mt );
    if (SUCCEEDED(hr) && mt)
    {
        hr = IMatrixTransform_QueryInterface( mt, &IID_IGeneralTransform, (void **)v );
        IMatrixTransform_Release( mt );
    }
    return hr;
}
static HRESULT WINAPI gx_ov_TryTransformCore( IGeneralTransformOverrides *i, Point in_pt, Point *out_pt, boolean *res )
{
    Matrix m = xform_compute_matrix( impl_from_IGeneralTransformOverrides( i ) );
    if (out_pt) *out_pt = matrix_apply_point( m, in_pt );
    if (res) *res = TRUE;
    return S_OK;
}
static HRESULT WINAPI gx_ov_TransformBoundsCore( IGeneralTransformOverrides *i, Rect rc, Rect *res )
{
    Matrix m = xform_compute_matrix( impl_from_IGeneralTransformOverrides( i ) );
    if (res) *res = matrix_apply_rect( m, rc );
    return S_OK;
}
static const IGeneralTransformOverridesVtbl gx_ov_vtbl =
{ gx_ov_QueryInterface, gx_ov_AddRef, gx_ov_Release, gx_ov_GetIids, gx_ov_GetRuntimeClassName, gx_ov_GetTrustLevel, gx_ov_get_InverseCore, gx_ov_TryTransformCore, gx_ov_TransformBoundsCore };

DEFINE_XAML_IINSPECTABLE( xform, ITransform, struct xaml_transform, &impl->obj )
static const ITransformVtbl xform_vtbl =
{ xform_QueryInterface, xform_AddRef, xform_Release, xform_GetIids, xform_GetRuntimeClassName, xform_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( tt, ITranslateTransform, struct xaml_transform, &impl->obj )
static HRESULT WINAPI tt_get_X( ITranslateTransform *i, DOUBLE *v ) { *v = impl_from_ITranslateTransform( i )->tx; return S_OK; }
static HRESULT WINAPI tt_put_X( ITranslateTransform *i, DOUBLE v ) { impl_from_ITranslateTransform( i )->tx = v; return S_OK; }
static HRESULT WINAPI tt_get_Y( ITranslateTransform *i, DOUBLE *v ) { *v = impl_from_ITranslateTransform( i )->ty; return S_OK; }
static HRESULT WINAPI tt_put_Y( ITranslateTransform *i, DOUBLE v ) { impl_from_ITranslateTransform( i )->ty = v; return S_OK; }
static const ITranslateTransformVtbl tt_vtbl =
{ tt_QueryInterface, tt_AddRef, tt_Release, tt_GetIids, tt_GetRuntimeClassName, tt_GetTrustLevel, tt_get_X, tt_put_X, tt_get_Y, tt_put_Y };

DEFINE_XAML_IINSPECTABLE( st, IScaleTransform, struct xaml_transform, &impl->obj )
static HRESULT WINAPI st_get_CX( IScaleTransform *i, DOUBLE *v ) { *v = impl_from_IScaleTransform( i )->center_x; return S_OK; }
static HRESULT WINAPI st_put_CX( IScaleTransform *i, DOUBLE v ) { impl_from_IScaleTransform( i )->center_x = v; return S_OK; }
static HRESULT WINAPI st_get_CY( IScaleTransform *i, DOUBLE *v ) { *v = impl_from_IScaleTransform( i )->center_y; return S_OK; }
static HRESULT WINAPI st_put_CY( IScaleTransform *i, DOUBLE v ) { impl_from_IScaleTransform( i )->center_y = v; return S_OK; }
static HRESULT WINAPI st_get_SX( IScaleTransform *i, DOUBLE *v ) { *v = impl_from_IScaleTransform( i )->scale_x; return S_OK; }
static HRESULT WINAPI st_put_SX( IScaleTransform *i, DOUBLE v ) { impl_from_IScaleTransform( i )->scale_x = v; return S_OK; }
static HRESULT WINAPI st_get_SY( IScaleTransform *i, DOUBLE *v ) { *v = impl_from_IScaleTransform( i )->scale_y; return S_OK; }
static HRESULT WINAPI st_put_SY( IScaleTransform *i, DOUBLE v ) { impl_from_IScaleTransform( i )->scale_y = v; return S_OK; }
static const IScaleTransformVtbl st_vtbl =
{ st_QueryInterface, st_AddRef, st_Release, st_GetIids, st_GetRuntimeClassName, st_GetTrustLevel, st_get_CX, st_put_CX, st_get_CY, st_put_CY, st_get_SX, st_put_SX, st_get_SY, st_put_SY };

DEFINE_XAML_IINSPECTABLE( rt, IRotateTransform, struct xaml_transform, &impl->obj )
static HRESULT WINAPI rt_get_CX( IRotateTransform *i, DOUBLE *v ) { *v = impl_from_IRotateTransform( i )->center_x; return S_OK; }
static HRESULT WINAPI rt_put_CX( IRotateTransform *i, DOUBLE v ) { impl_from_IRotateTransform( i )->center_x = v; return S_OK; }
static HRESULT WINAPI rt_get_CY( IRotateTransform *i, DOUBLE *v ) { *v = impl_from_IRotateTransform( i )->center_y; return S_OK; }
static HRESULT WINAPI rt_put_CY( IRotateTransform *i, DOUBLE v ) { impl_from_IRotateTransform( i )->center_y = v; return S_OK; }
static HRESULT WINAPI rt_get_Angle( IRotateTransform *i, DOUBLE *v ) { *v = impl_from_IRotateTransform( i )->angle; return S_OK; }
static HRESULT WINAPI rt_put_Angle( IRotateTransform *i, DOUBLE v ) { impl_from_IRotateTransform( i )->angle = v; return S_OK; }
static const IRotateTransformVtbl rt_vtbl =
{ rt_QueryInterface, rt_AddRef, rt_Release, rt_GetIids, rt_GetRuntimeClassName, rt_GetTrustLevel, rt_get_CX, rt_put_CX, rt_get_CY, rt_put_CY, rt_get_Angle, rt_put_Angle };

DEFINE_XAML_IINSPECTABLE( ct, ICompositeTransform, struct xaml_transform, &impl->obj )
static HRESULT WINAPI ct_get_CX( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->center_x; return S_OK; }
static HRESULT WINAPI ct_put_CX( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->center_x = v; return S_OK; }
static HRESULT WINAPI ct_get_CY( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->center_y; return S_OK; }
static HRESULT WINAPI ct_put_CY( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->center_y = v; return S_OK; }
static HRESULT WINAPI ct_get_SX( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->scale_x; return S_OK; }
static HRESULT WINAPI ct_put_SX( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->scale_x = v; return S_OK; }
static HRESULT WINAPI ct_get_SY( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->scale_y; return S_OK; }
static HRESULT WINAPI ct_put_SY( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->scale_y = v; return S_OK; }
static HRESULT WINAPI ct_get_SkX( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->skew_x; return S_OK; }
static HRESULT WINAPI ct_put_SkX( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->skew_x = v; return S_OK; }
static HRESULT WINAPI ct_get_SkY( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->skew_y; return S_OK; }
static HRESULT WINAPI ct_put_SkY( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->skew_y = v; return S_OK; }
static HRESULT WINAPI ct_get_Rot( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->angle; return S_OK; }
static HRESULT WINAPI ct_put_Rot( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->angle = v; return S_OK; }
static HRESULT WINAPI ct_get_TX( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->tx; return S_OK; }
static HRESULT WINAPI ct_put_TX( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->tx = v; return S_OK; }
static HRESULT WINAPI ct_get_TY( ICompositeTransform *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform( i )->ty; return S_OK; }
static HRESULT WINAPI ct_put_TY( ICompositeTransform *i, DOUBLE v ) { impl_from_ICompositeTransform( i )->ty = v; return S_OK; }
static const ICompositeTransformVtbl ct_vtbl =
{
    ct_QueryInterface, ct_AddRef, ct_Release, ct_GetIids, ct_GetRuntimeClassName, ct_GetTrustLevel,
    ct_get_CX, ct_put_CX, ct_get_CY, ct_put_CY, ct_get_SX, ct_put_SX, ct_get_SY, ct_put_SY,
    ct_get_SkX, ct_put_SkX, ct_get_SkY, ct_put_SkY, ct_get_Rot, ct_put_Rot, ct_get_TX, ct_put_TX, ct_get_TY, ct_put_TY
};

DEFINE_XAML_IINSPECTABLE( mt, IMatrixTransform, struct xaml_transform, &impl->obj )
static HRESULT WINAPI mt_get_Matrix( IMatrixTransform *i, Matrix *v ) { *v = impl_from_IMatrixTransform( i )->matrix; return S_OK; }
static HRESULT WINAPI mt_put_Matrix( IMatrixTransform *i, Matrix v ) { impl_from_IMatrixTransform( i )->matrix = v; return S_OK; }
static const IMatrixTransformVtbl mt_vtbl =
{ mt_QueryInterface, mt_AddRef, mt_Release, mt_GetIids, mt_GetRuntimeClassName, mt_GetTrustLevel, mt_get_Matrix, mt_put_Matrix };

static struct xaml_transform *xform_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_transform *t = calloc( 1, sizeof(*t) );
    if (!t) return NULL;
    xaml_object_init( &t->obj, (enum xaml_class_id)cid, rclass, &xform_hooks, outer );
    t->IGeneralTransform_iface.lpVtbl = &gx_vtbl;
    t->IGeneralTransformOverrides_iface.lpVtbl = &gx_ov_vtbl;
    t->ITransform_iface.lpVtbl = &xform_vtbl;
    t->ITranslateTransform_iface.lpVtbl = &tt_vtbl;
    t->IScaleTransform_iface.lpVtbl = &st_vtbl;
    t->IRotateTransform_iface.lpVtbl = &rt_vtbl;
    t->ICompositeTransform_iface.lpVtbl = &ct_vtbl;
    t->IMatrixTransform_iface.lpVtbl = &mt_vtbl;
    t->scale_x = 1.0;
    t->scale_y = 1.0;
    t->matrix.M11 = 1.0;
    t->matrix.M22 = 1.0;
    return t;
}

HRESULT xaml_media_create_matrix_transform( Matrix m, IMatrixTransform **out )
{
    struct xaml_transform *t;
    if (!out) return E_POINTER;
    t = xform_alloc( XAML_CLASS_MATRIX_TRANSFORM, RuntimeClass_Windows_UI_Xaml_Media_MatrixTransform, NULL );
    if (!t) return E_OUTOFMEMORY;
    t->matrix = m;
    *out = &t->IMatrixTransform_iface;
    return S_OK;
}

/* Transform Factories */
struct gx_factory { IActivationFactory IActivationFactory_iface; IGeneralTransformFactory IGeneralTransformFactory_iface; };
static inline struct gx_factory *gxf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct gx_factory, IActivationFactory_iface ); }
static HRESULT WINAPI gxf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct gx_factory *f = gxf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGeneralTransformFactory )) { *o = &f->IGeneralTransformFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl gxf_vtbl =
{ gxf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( gxf_cf, IGeneralTransformFactory, struct gx_factory, IActivationFactory_iface )
static HRESULT WINAPI gxf_cf_CreateInstance( IGeneralTransformFactory *i, IInspectable *outer, IInspectable **inner, IGeneralTransform **out )
{
    struct xaml_transform *t;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    t = xform_alloc( XAML_CLASS_GENERAL_TRANSFORM, RuntimeClass_Windows_UI_Xaml_Media_GeneralTransform, outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->IGeneralTransform_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->IGeneralTransform_iface;
    return S_OK;
}
static const IGeneralTransformFactoryVtbl gxf_cf_vtbl =
{ gxf_cf_QueryInterface, gxf_cf_AddRef, gxf_cf_Release, gxf_cf_GetIids, gxf_cf_GetRuntimeClassName, gxf_cf_GetTrustLevel, gxf_cf_CreateInstance };
static struct gx_factory gx_factory_inst = { { &gxf_vtbl }, { &gxf_cf_vtbl } };

struct xform_factory { IActivationFactory IActivationFactory_iface; ITransformFactory ITransformFactory_iface; };
static inline struct xform_factory *xff_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xform_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xform_factory *f = xff_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITransformFactory )) { *o = &f->ITransformFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl xff_vtbl =
{ xff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( xff_cf, ITransformFactory, struct xform_factory, IActivationFactory_iface )
static const ITransformFactoryVtbl xff_cf_vtbl =
{ xff_cf_QueryInterface, xff_cf_AddRef, xff_cf_Release, xff_cf_GetIids, xff_cf_GetRuntimeClassName, xff_cf_GetTrustLevel };
static struct xform_factory xform_factory_inst = { { &xff_vtbl }, { &xff_cf_vtbl } };

struct tt_factory { IActivationFactory IActivationFactory_iface; ITranslateTransformStatics ITranslateTransformStatics_iface; };
static inline struct tt_factory *ttf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ttf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct tt_factory *f = ttf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITranslateTransformStatics )) { *o = &f->ITranslateTransformStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI ttf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transform *t = xform_alloc( XAML_CLASS_TRANSLATE_TRANSFORM, RuntimeClass_Windows_UI_Xaml_Media_TranslateTransform, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->ITranslateTransform_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ttf_vtbl =
{ ttf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ttf_Activate };
DEFINE_IINSPECTABLE( ttf_st, ITranslateTransformStatics, struct tt_factory, IActivationFactory_iface )
static HRESULT WINAPI ttf_st_X( ITranslateTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tt_x, v ); }
static HRESULT WINAPI ttf_st_Y( ITranslateTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_tt_y, v ); }
static const ITranslateTransformStaticsVtbl ttf_st_vtbl =
{ ttf_st_QueryInterface, ttf_st_AddRef, ttf_st_Release, ttf_st_GetIids, ttf_st_GetRuntimeClassName, ttf_st_GetTrustLevel, ttf_st_X, ttf_st_Y };
static struct tt_factory tt_factory_inst = { { &ttf_vtbl }, { &ttf_st_vtbl } };

struct st_factory { IActivationFactory IActivationFactory_iface; IScaleTransformStatics IScaleTransformStatics_iface; };
static inline struct st_factory *stf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct st_factory, IActivationFactory_iface ); }
static HRESULT WINAPI stf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct st_factory *f = stf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IScaleTransformStatics )) { *o = &f->IScaleTransformStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI stf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transform *t = xform_alloc( XAML_CLASS_SCALE_TRANSFORM, RuntimeClass_Windows_UI_Xaml_Media_ScaleTransform, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IScaleTransform_iface;
    return S_OK;
}
static const IActivationFactoryVtbl stf_vtbl =
{ stf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, stf_Activate };
DEFINE_IINSPECTABLE( stf_st, IScaleTransformStatics, struct st_factory, IActivationFactory_iface )
static HRESULT WINAPI stf_st_CX( IScaleTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_st_center_x, v ); }
static HRESULT WINAPI stf_st_CY( IScaleTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_st_center_y, v ); }
static HRESULT WINAPI stf_st_SX( IScaleTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_st_scale_x, v ); }
static HRESULT WINAPI stf_st_SY( IScaleTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_st_scale_y, v ); }
static const IScaleTransformStaticsVtbl stf_st_vtbl =
{ stf_st_QueryInterface, stf_st_AddRef, stf_st_Release, stf_st_GetIids, stf_st_GetRuntimeClassName, stf_st_GetTrustLevel, stf_st_CX, stf_st_CY, stf_st_SX, stf_st_SY };
static struct st_factory st_factory_inst = { { &stf_vtbl }, { &stf_st_vtbl } };

struct rt_factory { IActivationFactory IActivationFactory_iface; IRotateTransformStatics IRotateTransformStatics_iface; };
static inline struct rt_factory *rtf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rtf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rt_factory *f = rtf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRotateTransformStatics )) { *o = &f->IRotateTransformStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI rtf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transform *t = xform_alloc( XAML_CLASS_ROTATE_TRANSFORM, RuntimeClass_Windows_UI_Xaml_Media_RotateTransform, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->IRotateTransform_iface;
    return S_OK;
}
static const IActivationFactoryVtbl rtf_vtbl =
{ rtf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rtf_Activate };
DEFINE_IINSPECTABLE( rtf_st, IRotateTransformStatics, struct rt_factory, IActivationFactory_iface )
static HRESULT WINAPI rtf_st_CX( IRotateTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_rt_center_x, v ); }
static HRESULT WINAPI rtf_st_CY( IRotateTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_rt_center_y, v ); }
static HRESULT WINAPI rtf_st_Ang( IRotateTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_rt_angle, v ); }
static const IRotateTransformStaticsVtbl rtf_st_vtbl =
{ rtf_st_QueryInterface, rtf_st_AddRef, rtf_st_Release, rtf_st_GetIids, rtf_st_GetRuntimeClassName, rtf_st_GetTrustLevel, rtf_st_CX, rtf_st_CY, rtf_st_Ang };
static struct rt_factory rt_factory_inst = { { &rtf_vtbl }, { &rtf_st_vtbl } };

struct ct_factory { IActivationFactory IActivationFactory_iface; ICompositeTransformStatics ICompositeTransformStatics_iface; };
static inline struct ct_factory *ctf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ct_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ctf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ct_factory *f = ctf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICompositeTransformStatics )) { *o = &f->ICompositeTransformStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI ctf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transform *t = xform_alloc( XAML_CLASS_COMPOSITE_TRANSFORM, RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->ICompositeTransform_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ctf_vtbl =
{ ctf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ctf_Activate };
DEFINE_IINSPECTABLE( ctf_st, ICompositeTransformStatics, struct ct_factory, IActivationFactory_iface )
static HRESULT WINAPI ctf_st_CX( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_center_x, v ); }
static HRESULT WINAPI ctf_st_CY( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_center_y, v ); }
static HRESULT WINAPI ctf_st_SX( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_scale_x, v ); }
static HRESULT WINAPI ctf_st_SY( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_scale_y, v ); }
static HRESULT WINAPI ctf_st_SkX( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_skew_x, v ); }
static HRESULT WINAPI ctf_st_SkY( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_skew_y, v ); }
static HRESULT WINAPI ctf_st_Rot( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_rotation, v ); }
static HRESULT WINAPI ctf_st_TX( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_translate_x, v ); }
static HRESULT WINAPI ctf_st_TY( ICompositeTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_ct_translate_y, v ); }
static const ICompositeTransformStaticsVtbl ctf_st_vtbl =
{ ctf_st_QueryInterface, ctf_st_AddRef, ctf_st_Release, ctf_st_GetIids, ctf_st_GetRuntimeClassName, ctf_st_GetTrustLevel, ctf_st_CX, ctf_st_CY, ctf_st_SX, ctf_st_SY, ctf_st_SkX, ctf_st_SkY, ctf_st_Rot, ctf_st_TX, ctf_st_TY };
static struct ct_factory ct_factory_inst = { { &ctf_vtbl }, { &ctf_st_vtbl } };

struct mt_factory { IActivationFactory IActivationFactory_iface; IMatrixTransformStatics IMatrixTransformStatics_iface; };
static inline struct mt_factory *mtf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct mt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI mtf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct mt_factory *f = mtf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IMatrixTransformStatics )) { *o = &f->IMatrixTransformStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI mtf_Activate( IActivationFactory *i, IInspectable **out )
{
    Matrix m = { 1, 0, 0, 1, 0, 0 };
    IMatrixTransform *t = NULL;
    HRESULT hr = xaml_media_create_matrix_transform( m, &t );
    *out = (IInspectable *)t;
    return hr;
}
static const IActivationFactoryVtbl mtf_vtbl =
{ mtf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, mtf_Activate };
DEFINE_IINSPECTABLE( mtf_st, IMatrixTransformStatics, struct mt_factory, IActivationFactory_iface )
static HRESULT WINAPI mtf_st_Mat( IMatrixTransformStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_mt_matrix, v ); }
static const IMatrixTransformStaticsVtbl mtf_st_vtbl =
{ mtf_st_QueryInterface, mtf_st_AddRef, mtf_st_Release, mtf_st_GetIids, mtf_st_GetRuntimeClassName, mtf_st_GetTrustLevel, mtf_st_Mat };
static struct mt_factory mt_factory_inst = { { &mtf_vtbl }, { &mtf_st_vtbl } };

/* Fallback factories for SkewTransform / TransformGroup (XAML/XBF support) */
static HRESULT WINAPI skew_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transform *t = xform_alloc( XAML_CLASS_SKEW_TRANSFORM, L"Windows.UI.Xaml.Media.SkewTransform", NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->ITransform_iface;
    return S_OK;
}
static const IActivationFactoryVtbl skew_f_vtbl =
{ dblcol_f_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, skew_f_Activate };
static IActivationFactory skew_factory = { &skew_f_vtbl };

static HRESULT WINAPI xgrp_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_transform *t = xform_alloc( XAML_CLASS_TRANSFORM_GROUP, L"Windows.UI.Xaml.Media.TransformGroup", NULL );
    if (!t) return E_OUTOFMEMORY;
    *out = (IInspectable *)&t->ITransform_iface;
    return S_OK;
}
static const IActivationFactoryVtbl xgrp_f_vtbl =
{ dblcol_f_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xgrp_f_Activate };
static IActivationFactory xgrp_factory = { &xgrp_f_vtbl };

/* ============================================================================
 * VisualTreeHelper (Real Visual Tree Walking via struct xaml_uielement & hooks!)
 * ============================================================================ */
static UINT32 vth_elem_child_count( struct xaml_uielement *elem )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return 0;
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (h->get_children_count) return h->get_children_count( elem );
    }
    return elem->children_count;
}

static struct xaml_uielement *vth_elem_get_child( struct xaml_uielement *elem, UINT32 idx )
{
    const struct xaml_vtable_hooks *h;
    if (!elem) return NULL;
    for (h = elem->obj.hooks; h; h = h->base)
    {
        if (h->get_child) return h->get_child( elem, idx );
    }
    return (idx < elem->children_count) ? elem->children[idx] : NULL;
}

static void vth_append_elem( IVector_UIElement *vec, struct xaml_uielement *elem )
{
    IUIElement *ui = NULL;
    if (!vec || !elem) return;
    if (elem->obj.outer && SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IUIElement, (void **)&ui )) && ui)
    {
        IVector_UIElement_Append( vec, ui );
        IUIElement_Release( ui );
    }
    else
    {
        IVector_UIElement_Append( vec, &elem->IUIElement_iface );
    }
}

static BOOL vth_host_to_local_pt( struct xaml_uielement *elem, Point pt, Point *out )
{
    FLOAT mat[6], det, dx, dy;
    xaml_transform_compute_matrix( elem, mat );
    det = mat[0] * mat[3] - mat[1] * mat[2];
    if (fabsf( det ) < 1e-6f) return FALSE;
    dx = pt.X - mat[4];
    dy = pt.Y - mat[5];
    out->X = (mat[3] * dx - mat[2] * dy) / det;
    out->Y = (-mat[1] * dx + mat[0] * dy) / det;
    return TRUE;
}

static void vth_get_scroll_offset( struct xaml_uielement *elem, FLOAT *ox, FLOAT *oy )
{
    *ox = 0.0f;
    *oy = 0.0f;
    if (elem && elem->obj.is_control && elem->obj.outer)
    {
        IScrollViewer *sv = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IScrollViewer, (void **)&sv )) && sv)
        {
            DOUBLE h = 0.0, v = 0.0;
            IScrollViewer_get_HorizontalOffset( sv, &h );
            IScrollViewer_get_VerticalOffset( sv, &v );
            *ox = (FLOAT)h;
            *oy = (FLOAT)v;
            IScrollViewer_Release( sv );
        }
    }
}

static void vth_subtree_parent_offset( struct xaml_uielement *sub, FLOAT *ox, FLOAT *oy )
{
    struct xaml_uielement *cur, *top = sub;
    struct xaml_uielement *pop_children[32];
    DOUBLE pop_hx[32], pop_vy[32];
    UINT32 pop_n, pi;
    int depth = 0;

    *ox = 0.0f;
    *oy = 0.0f;
    if (!sub) return;

    for (cur = sub->parent; cur && depth < 512; cur = cur->parent, depth++)
    {
        FLOAT mat[6], sx, sy;
        xaml_transform_compute_matrix( cur, mat );
        *ox += mat[4];
        *oy += mat[5];
        vth_get_scroll_offset( cur, &sx, &sy );
        *ox -= sx;
        *oy -= sy;
        top = cur;
    }

    pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );
    for (pi = 0; pi < pop_n; pi++)
    {
        if (pop_children[pi] == top || (pop_children[pi] && pop_children[pi]->parent == top))
        {
            *ox += (FLOAT)pop_hx[pi];
            *oy += (FLOAT)pop_vy[pi];
            break;
        }
    }
}

static void vth_hit_collect_point( struct xaml_uielement *elem, Point pt, BOOL include_all, IVector_UIElement *vec )
{
    UINT32 count, k;
    Point local_pt, child_pt;
    FLOAT w, h, sx, sy;

    if (!elem) return;
    if (!include_all && (elem->visibility != Visibility_Visible || !elem->is_hit_test_visible))
        return;
    if (!vth_host_to_local_pt( elem, pt, &local_pt ))
        return;

    vth_get_scroll_offset( elem, &sx, &sy );
    child_pt.X = local_pt.X + sx;
    child_pt.Y = local_pt.Y + sy;

    count = vth_elem_child_count( elem );
    for (k = count; k > 0; k--)
        vth_hit_collect_point( vth_elem_get_child( elem, k - 1 ), child_pt, include_all, vec );

    w = elem->final_rect.Width > 0.0f ? elem->final_rect.Width : elem->render_size.Width;
    h = elem->final_rect.Height > 0.0f ? elem->final_rect.Height : elem->render_size.Height;
    if (local_pt.X >= 0.0f && local_pt.X <= w && local_pt.Y >= 0.0f && local_pt.Y <= h)
        vth_append_elem( vec, elem );
}

static void vth_hit_collect_rect( struct xaml_uielement *elem, Rect rc, BOOL include_all, IVector_UIElement *vec )
{
    UINT32 count, k;
    Point c0, c1, c2, c3, l0, l1, l2, l3;
    Rect local_rc, child_rc;
    FLOAT min_x, max_x, min_y, max_y, w, h, sx, sy;

    if (!elem) return;
    if (!include_all && (elem->visibility != Visibility_Visible || !elem->is_hit_test_visible))
        return;

    c0.X = rc.X; c0.Y = rc.Y;
    c1.X = rc.X + rc.Width; c1.Y = rc.Y;
    c2.X = rc.X; c2.Y = rc.Y + rc.Height;
    c3.X = rc.X + rc.Width; c3.Y = rc.Y + rc.Height;
    if (!vth_host_to_local_pt( elem, c0, &l0 ) || !vth_host_to_local_pt( elem, c1, &l1 ) ||
        !vth_host_to_local_pt( elem, c2, &l2 ) || !vth_host_to_local_pt( elem, c3, &l3 ))
        return;

    min_x = fminf( fminf( l0.X, l1.X ), fminf( l2.X, l3.X ) );
    max_x = fmaxf( fmaxf( l0.X, l1.X ), fmaxf( l2.X, l3.X ) );
    min_y = fminf( fminf( l0.Y, l1.Y ), fminf( l2.Y, l3.Y ) );
    max_y = fmaxf( fmaxf( l0.Y, l1.Y ), fmaxf( l2.Y, l3.Y ) );
    local_rc.X = min_x;
    local_rc.Y = min_y;
    local_rc.Width = max_x - min_x;
    local_rc.Height = max_y - min_y;

    vth_get_scroll_offset( elem, &sx, &sy );
    child_rc = local_rc;
    child_rc.X += sx;
    child_rc.Y += sy;

    count = vth_elem_child_count( elem );
    for (k = count; k > 0; k--)
        vth_hit_collect_rect( vth_elem_get_child( elem, k - 1 ), child_rc, include_all, vec );

    w = elem->final_rect.Width > 0.0f ? elem->final_rect.Width : elem->render_size.Width;
    h = elem->final_rect.Height > 0.0f ? elem->final_rect.Height : elem->render_size.Height;
    if (0.0f < local_rc.X + local_rc.Width && w > local_rc.X && 0.0f < local_rc.Y + local_rc.Height && h > local_rc.Y)
        vth_append_elem( vec, elem );
}

struct vth_factory
{
    IActivationFactory IActivationFactory_iface;
    IVisualTreeHelperStatics IVisualTreeHelperStatics_iface;
    IVisualTreeHelperStatics2 IVisualTreeHelperStatics2_iface;
    IVisualTreeHelperStatics3 IVisualTreeHelperStatics3_iface;
};
static inline struct vth_factory *vthf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct vth_factory, IActivationFactory_iface ); }
static HRESULT WINAPI vthf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct vth_factory *f = vthf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualTreeHelperStatics )) { *o = &f->IVisualTreeHelperStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualTreeHelperStatics2 )) { *o = &f->IVisualTreeHelperStatics2_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IVisualTreeHelperStatics3 )) { *o = &f->IVisualTreeHelperStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl vthf_vtbl =
{ vthf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };

static HRESULT vth_find_point_common( Point pt, IUIElement *sub, BOOL include_all, IIterable_UIElement **res )
{
    IVector_UIElement *vec = NULL;
    struct xaml_uielement *root = sub ? xaml_uielement_from_inspectable( (IInspectable *)sub ) : NULL;
    HRESULT hr;

    if (!res) return E_POINTER;
    hr = uievec_create( &vec );
    if (FAILED(hr)) return hr;

    if (root)
    {
        FLOAT ox, oy;
        Point sub_pt = pt;
        vth_subtree_parent_offset( root, &ox, &oy );
        sub_pt.X -= ox;
        sub_pt.Y -= oy;
        vth_hit_collect_point( root, sub_pt, include_all, vec );
    }
    else
    {
        struct xaml_uielement *pop_children[32];
        DOUBLE pop_hx[32], pop_vy[32];
        UINT32 pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );
        UINT32 pi;
        struct xaml_window *w = xaml_get_current_window();

        for (pi = pop_n; pi > 0; pi--)
        {
            Point pop_pt = { pt.X - (FLOAT)pop_hx[pi - 1], pt.Y - (FLOAT)pop_vy[pi - 1] };
            vth_hit_collect_point( pop_children[pi - 1], pop_pt, include_all, vec );
        }
        if (w && w->content)
        {
            root = xaml_uielement_from_inspectable( (IInspectable *)w->content );
            if (root) vth_hit_collect_point( root, pt, include_all, vec );
        }
    }

    hr = IVector_UIElement_QueryInterface( vec, &IID_IIterable_UIElement, (void **)res );
    IVector_UIElement_Release( vec );
    return hr;
}

static HRESULT vth_find_rect_common( Rect rc, IUIElement *sub, BOOL include_all, IIterable_UIElement **res )
{
    IVector_UIElement *vec = NULL;
    struct xaml_uielement *root = sub ? xaml_uielement_from_inspectable( (IInspectable *)sub ) : NULL;
    HRESULT hr;

    if (!res) return E_POINTER;
    hr = uievec_create( &vec );
    if (FAILED(hr)) return hr;

    if (root)
    {
        FLOAT ox, oy;
        Rect sub_rc = rc;
        vth_subtree_parent_offset( root, &ox, &oy );
        sub_rc.X -= ox;
        sub_rc.Y -= oy;
        vth_hit_collect_rect( root, sub_rc, include_all, vec );
    }
    else
    {
        struct xaml_uielement *pop_children[32];
        DOUBLE pop_hx[32], pop_vy[32];
        UINT32 pop_n = xaml_popup_collect_open( pop_children, pop_hx, pop_vy, ARRAY_SIZE( pop_children ) );
        UINT32 pi;
        struct xaml_window *w = xaml_get_current_window();

        for (pi = pop_n; pi > 0; pi--)
        {
            Rect pop_rc = rc;
            pop_rc.X -= (FLOAT)pop_hx[pi - 1];
            pop_rc.Y -= (FLOAT)pop_vy[pi - 1];
            vth_hit_collect_rect( pop_children[pi - 1], pop_rc, include_all, vec );
        }
        if (w && w->content)
        {
            root = xaml_uielement_from_inspectable( (IInspectable *)w->content );
            if (root) vth_hit_collect_rect( root, rc, include_all, vec );
        }
    }

    hr = IVector_UIElement_QueryInterface( vec, &IID_IIterable_UIElement, (void **)res );
    IVector_UIElement_Release( vec );
    return hr;
}

DEFINE_IINSPECTABLE( vth_s1, IVisualTreeHelperStatics, struct vth_factory, IActivationFactory_iface )
static HRESULT WINAPI vth_FindPoint( IVisualTreeHelperStatics *i, Point pt, IUIElement *sub, IIterable_UIElement **res )
{ return vth_find_point_common( pt, sub, FALSE, res ); }
static HRESULT WINAPI vth_FindRect( IVisualTreeHelperStatics *i, Rect rc, IUIElement *sub, IIterable_UIElement **res )
{ return vth_find_rect_common( rc, sub, FALSE, res ); }
static HRESULT WINAPI vth_FindAllPoint( IVisualTreeHelperStatics *i, Point pt, IUIElement *sub, boolean all, IIterable_UIElement **res )
{ return vth_find_point_common( pt, sub, all, res ); }
static HRESULT WINAPI vth_FindAllRect( IVisualTreeHelperStatics *i, Rect rc, IUIElement *sub, boolean all, IIterable_UIElement **res )
{ return vth_find_rect_common( rc, sub, all, res ); }
static HRESULT WINAPI vth_GetChild( IVisualTreeHelperStatics *i, IDependencyObject *ref, INT32 idx, IDependencyObject **res )
{
    struct xaml_uielement *elem, *child;
    if (!res) return E_POINTER;
    *res = NULL;
    if (!ref || idx < 0) return E_INVALIDARG;
    elem = xaml_uielement_from_inspectable( (IInspectable *)ref );
    if (!elem) return E_INVALIDARG;
    child = vth_elem_get_child( elem, (UINT32)idx );
    TRACE( "ref=%p(%s) idx=%d -> child=%p\n", ref, debugstr_w( elem->obj.runtime_class_name ), idx, child );
    if (!child) return E_BOUNDS;
    return IInspectable_QueryInterface( child->obj.outer, &IID_IDependencyObject, (void **)res );
}
static HRESULT WINAPI vth_GetChildrenCount( IVisualTreeHelperStatics *i, IDependencyObject *ref, INT32 *res )
{
    struct xaml_uielement *elem;
    if (!res) return E_POINTER;
    *res = 0;
    if (!ref) return E_INVALIDARG;
    elem = xaml_uielement_from_inspectable( (IInspectable *)ref );
    if (!elem) return S_OK;
    *res = (INT32)vth_elem_child_count( elem );
    TRACE( "ref=%p(%s) -> count=%d\n", ref, debugstr_w( elem->obj.runtime_class_name ), *res );
    return S_OK;
}
static HRESULT WINAPI vth_GetParent( IVisualTreeHelperStatics *i, IDependencyObject *ref, IDependencyObject **res )
{
    struct xaml_uielement *elem;
    if (!res) return E_POINTER;
    *res = NULL;
    if (!ref) return E_INVALIDARG;
    elem = xaml_uielement_from_inspectable( (IInspectable *)ref );
    if (!elem || !elem->parent) return S_OK;
    return IInspectable_QueryInterface( elem->parent->obj.outer, &IID_IDependencyObject, (void **)res );
}
static HRESULT WINAPI vth_DisconnectChildrenRecursive( IVisualTreeHelperStatics *i, IUIElement *el )
{
    struct xaml_uielement *elem = el ? xaml_uielement_from_inspectable( (IInspectable *)el ) : NULL;
    if (elem) xaml_uielement_clear_children( elem );
    return S_OK;
}
static const IVisualTreeHelperStaticsVtbl vth_s1_vtbl =
{
    vth_s1_QueryInterface, vth_s1_AddRef, vth_s1_Release, vth_s1_GetIids, vth_s1_GetRuntimeClassName, vth_s1_GetTrustLevel,
    vth_FindPoint, vth_FindRect, vth_FindAllPoint, vth_FindAllRect,
    vth_GetChild, vth_GetChildrenCount, vth_GetParent, vth_DisconnectChildrenRecursive
};

static void vth_collect_open_popups_walk( struct xaml_uielement *elem, IVector_UIElement *vec )
{
    UINT32 count, k;
    IPopup *popup = NULL;
    if (!elem) return;
    if (SUCCEEDED(IInspectable_QueryInterface( elem->obj.outer, &IID_IPopup, (void **)&popup )))
    {
        boolean is_open = FALSE;
        if (SUCCEEDED(IPopup_get_IsOpen( popup, &is_open )) && is_open)
            IVector_UIElement_Append( vec, &elem->IUIElement_iface );
        IPopup_Release( popup );
    }
    count = vth_elem_child_count( elem );
    for (k = 0; k < count; k++)
        vth_collect_open_popups_walk( vth_elem_get_child( elem, k ), vec );
}

DEFINE_IINSPECTABLE( vth_s2, IVisualTreeHelperStatics2, struct vth_factory, IActivationFactory_iface )
static HRESULT WINAPI vth_GetOpenPopups( IVisualTreeHelperStatics2 *i, IWindow *win, IInspectable **res )
{
    IVector_UIElement *vec = NULL;
    IVectorView_UIElement *view = NULL;
    IUIElement *content = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    hr = uievec_create( &vec );
    if (FAILED(hr)) return hr;
    if (win && SUCCEEDED(IWindow_get_Content( win, &content )) && content)
    {
        struct xaml_uielement *root = xaml_uielement_from_inspectable( (IInspectable *)content );
        if (root) vth_collect_open_popups_walk( root, vec );
        IUIElement_Release( content );
    }
    hr = IVector_UIElement_GetView( vec, &view );
    IVector_UIElement_Release( vec );
    *res = (IInspectable *)view;
    return hr;
}
static const IVisualTreeHelperStatics2Vtbl vth_s2_vtbl =
{ vth_s2_QueryInterface, vth_s2_AddRef, vth_s2_Release, vth_s2_GetIids, vth_s2_GetRuntimeClassName, vth_s2_GetTrustLevel, vth_GetOpenPopups };

DEFINE_IINSPECTABLE( vth_s3, IVisualTreeHelperStatics3, struct vth_factory, IActivationFactory_iface )
static HRESULT WINAPI vth_GetOpenPopupsForXamlRoot( IVisualTreeHelperStatics3 *i, IXamlRoot *xr, IInspectable **res )
{
    IVector_UIElement *vec = NULL;
    IVectorView_UIElement *view = NULL;
    IUIElement *content = NULL;
    HRESULT hr;
    if (!res) return E_POINTER;
    hr = uievec_create( &vec );
    if (FAILED(hr)) return hr;
    if (xr && SUCCEEDED(IXamlRoot_get_Content( xr, &content )) && content)
    {
        struct xaml_uielement *root = xaml_uielement_from_inspectable( (IInspectable *)content );
        if (root) vth_collect_open_popups_walk( root, vec );
        IUIElement_Release( content );
    }
    hr = IVector_UIElement_GetView( vec, &view );
    IVector_UIElement_Release( vec );
    *res = (IInspectable *)view;
    return hr;
}
static const IVisualTreeHelperStatics3Vtbl vth_s3_vtbl =
{ vth_s3_QueryInterface, vth_s3_AddRef, vth_s3_Release, vth_s3_GetIids, vth_s3_GetRuntimeClassName, vth_s3_GetTrustLevel, vth_GetOpenPopupsForXamlRoot };
static struct vth_factory vth_factory_inst = { { &vthf_vtbl }, { &vth_s1_vtbl }, { &vth_s2_vtbl }, { &vth_s3_vtbl } };

/* ============================================================================
 * CompositionTarget & RenderedEventArgs
 * ============================================================================ */
static struct xaml_event_list g_ct_rendering;
static struct xaml_event_list g_ct_surface_lost;
static struct xaml_event_list g_ct_rendered;
static BOOL g_ct_events_init = FALSE;

static void ensure_ct_events( void )
{
    if (!g_ct_events_init)
    {
        xaml_event_list_init( &g_ct_rendering );
        xaml_event_list_init( &g_ct_surface_lost );
        xaml_event_list_init( &g_ct_rendered );
        g_ct_events_init = TRUE;
    }
}

struct xaml_rendered_args
{
    IRenderedEventArgs IRenderedEventArgs_iface;
    LONG ref;
    TimeSpan duration;
};
static inline struct xaml_rendered_args *rargs_from_iface( IRenderedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_rendered_args, IRenderedEventArgs_iface ); }
static HRESULT WINAPI rargs_QI( IRenderedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IRenderedEventArgs ))
    { *o = i; InterlockedIncrement( &rargs_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI rargs_AddRef( IRenderedEventArgs *i ) { return InterlockedIncrement( &rargs_from_iface( i )->ref ); }
static ULONG WINAPI rargs_Release( IRenderedEventArgs *i )
{
    struct xaml_rendered_args *a = rargs_from_iface( i );
    ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref) free( a );
    return ref;
}
static HRESULT WINAPI rargs_GetIids( IRenderedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI rargs_GetRuntimeClassName( IRenderedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_RenderedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Media_RenderedEventArgs ), n ); }
static HRESULT WINAPI rargs_GetTrustLevel( IRenderedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI rargs_get_FrameDuration( IRenderedEventArgs *i, TimeSpan *v ) { *v = rargs_from_iface( i )->duration; return S_OK; }
static const IRenderedEventArgsVtbl rargs_vtbl =
{ rargs_QI, rargs_AddRef, rargs_Release, rargs_GetIids, rargs_GetRuntimeClassName, rargs_GetTrustLevel, rargs_get_FrameDuration };

BOOL xaml_composition_target_has_rendering_handlers( void )
{
    ensure_ct_events();
    return !list_empty( &g_ct_rendering.handlers );
}

void xaml_composition_target_fire_rendering( void )
{
    struct xaml_event_entry *e, *next;
    ensure_ct_events();
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &g_ct_rendering.handlers, struct xaml_event_entry, entry )
    {
        IEventHandler_IInspectable *h = (IEventHandler_IInspectable *)e->handler;
        if (h) IEventHandler_IInspectable_Invoke( h, NULL, NULL );
    }
}

void xaml_composition_target_fire_rendered( INT64 duration_ticks )
{
    struct xaml_event_entry *e, *next;
    struct xaml_rendered_args *args;
    ensure_ct_events();
    if (list_empty( &g_ct_rendered.handlers )) return;
    args = calloc( 1, sizeof(*args) );
    if (!args) return;
    args->IRenderedEventArgs_iface.lpVtbl = &rargs_vtbl;
    args->ref = 1;
    args->duration = xaml_timespan_from_ticks( duration_ticks );
    LIST_FOR_EACH_ENTRY_SAFE( e, next, &g_ct_rendered.handlers, struct xaml_event_entry, entry )
    {
        IEventHandler_RenderedEventArgs *h = (IEventHandler_RenderedEventArgs *)e->handler;
        if (h) IEventHandler_RenderedEventArgs_Invoke( h, NULL, &args->IRenderedEventArgs_iface );
    }
    IRenderedEventArgs_Release( &args->IRenderedEventArgs_iface );
}

struct ctgt_factory
{
    IActivationFactory IActivationFactory_iface;
    ICompositionTargetStatics ICompositionTargetStatics_iface;
    ICompositionTargetStatics3 ICompositionTargetStatics3_iface;
};
static inline struct ctgt_factory *ctgtf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ctgt_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ctgtf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ctgt_factory *f = ctgtf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICompositionTargetStatics )) { *o = &f->ICompositionTargetStatics_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICompositionTargetStatics3 )) { *o = &f->ICompositionTargetStatics3_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl ctgtf_vtbl =
{ ctgtf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };

DEFINE_IINSPECTABLE( ctgt_s1, ICompositionTargetStatics, struct ctgt_factory, IActivationFactory_iface )
static HRESULT WINAPI ctgt_add_Rendering( ICompositionTargetStatics *i, IEventHandler_IInspectable *h, EventRegistrationToken *t )
{
    HRESULT hr;
    ensure_ct_events();
    hr = xaml_event_list_add( &g_ct_rendering, (IUnknown *)h, t );
    if (SUCCEEDED(hr)) xaml_render_update_frame_timer();
    return hr;
}
static HRESULT WINAPI ctgt_remove_Rendering( ICompositionTargetStatics *i, EventRegistrationToken t )
{
    HRESULT hr;
    ensure_ct_events();
    hr = xaml_event_list_remove( &g_ct_rendering, t );
    xaml_render_update_frame_timer();
    return hr;
}
static HRESULT WINAPI ctgt_add_SurfLost( ICompositionTargetStatics *i, IEventHandler_IInspectable *h, EventRegistrationToken *t )
{ ensure_ct_events(); return xaml_event_list_add( &g_ct_surface_lost, (IUnknown *)h, t ); }
static HRESULT WINAPI ctgt_remove_SurfLost( ICompositionTargetStatics *i, EventRegistrationToken t )
{ ensure_ct_events(); return xaml_event_list_remove( &g_ct_surface_lost, t ); }
static const ICompositionTargetStaticsVtbl ctgt_s1_vtbl =
{ ctgt_s1_QueryInterface, ctgt_s1_AddRef, ctgt_s1_Release, ctgt_s1_GetIids, ctgt_s1_GetRuntimeClassName, ctgt_s1_GetTrustLevel, ctgt_add_Rendering, ctgt_remove_Rendering, ctgt_add_SurfLost, ctgt_remove_SurfLost };

DEFINE_IINSPECTABLE( ctgt_s3, ICompositionTargetStatics3, struct ctgt_factory, IActivationFactory_iface )
static HRESULT WINAPI ctgt_add_Rendered( ICompositionTargetStatics3 *i, IEventHandler_RenderedEventArgs *h, EventRegistrationToken *t )
{ ensure_ct_events(); return xaml_event_list_add( &g_ct_rendered, (IUnknown *)h, t ); }
static HRESULT WINAPI ctgt_remove_Rendered( ICompositionTargetStatics3 *i, EventRegistrationToken t )
{ ensure_ct_events(); return xaml_event_list_remove( &g_ct_rendered, t ); }
static const ICompositionTargetStatics3Vtbl ctgt_s3_vtbl =
{ ctgt_s3_QueryInterface, ctgt_s3_AddRef, ctgt_s3_Release, ctgt_s3_GetIids, ctgt_s3_GetRuntimeClassName, ctgt_s3_GetTrustLevel, ctgt_add_Rendered, ctgt_remove_Rendered };
static struct ctgt_factory ctgt_factory_inst = { { &ctgtf_vtbl }, { &ctgt_s1_vtbl }, { &ctgt_s3_vtbl } };

/* ============================================================================
 * FontFamily (Composable Non-DO), LoadedImageSurface, Shadow, ThemeShadow, XamlLight
 * ============================================================================ */
struct xaml_font_family
{
    IInspectable inner;
    IFontFamily IFontFamily_iface;
    IInspectable *outer;
    LONG ref;
    HSTRING source;
};
static inline struct xaml_font_family *ff_from_inner( IInspectable *i )
{ return CONTAINING_RECORD( i, struct xaml_font_family, inner ); }
static HRESULT WINAPI ff_inner_QI( IInspectable *i, REFIID r, void **o )
{
    struct xaml_font_family *ff = ff_from_inner( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ))
    { *o = &ff->inner; InterlockedIncrement( &ff->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IFontFamily ))
    { *o = &ff->IFontFamily_iface; IInspectable_AddRef( ff->outer ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI ff_inner_AddRef( IInspectable *i ) { return InterlockedIncrement( &ff_from_inner( i )->ref ); }
static ULONG WINAPI ff_inner_Release( IInspectable *i )
{
    struct xaml_font_family *ff = ff_from_inner( i );
    ULONG ref = InterlockedDecrement( &ff->ref );
    if (!ref) { if (ff->source) WindowsDeleteString( ff->source ); free( ff ); }
    return ref;
}
static HRESULT WINAPI ff_inner_GetIids( IInspectable *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI ff_inner_GetRuntimeClassName( IInspectable *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_FontFamily, wcslen( RuntimeClass_Windows_UI_Xaml_Media_FontFamily ), n ); }
static HRESULT WINAPI ff_inner_GetTrustLevel( IInspectable *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static const IInspectableVtbl ff_inner_vtbl = { ff_inner_QI, ff_inner_AddRef, ff_inner_Release, ff_inner_GetIids, ff_inner_GetRuntimeClassName, ff_inner_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( ff, IFontFamily, struct xaml_font_family, impl )
static HRESULT WINAPI ff_get_Source( IFontFamily *i, HSTRING *v )
{
    struct xaml_font_family *ff = impl_from_IFontFamily( i );
    if (!v) return E_POINTER;
    return ff->source ? WindowsDuplicateString( ff->source, v ) : WindowsCreateString( L"Segoe UI", 8, v );
}
static const IFontFamilyVtbl ff_vtbl =
{ ff_QueryInterface, ff_AddRef, ff_Release, ff_GetIids, ff_GetRuntimeClassName, ff_GetTrustLevel, ff_get_Source };

HRESULT xaml_media_create_font_family( HSTRING name, IInspectable *outer, IInspectable **inner, IFontFamily **out )
{
    struct xaml_font_family *ff;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    ff = calloc( 1, sizeof(*ff) );
    if (!ff) return E_OUTOFMEMORY;
    ff->inner.lpVtbl = &ff_inner_vtbl;
    ff->IFontFamily_iface.lpVtbl = &ff_vtbl;
    ff->outer = outer ? outer : &ff->inner;
    ff->ref = 1;
    if (name) WindowsDuplicateString( name, &ff->source );
    else WindowsCreateString( L"Segoe UI", 8, &ff->source );
    if (inner) { *inner = &ff->inner; *out = &ff->IFontFamily_iface; IInspectable_AddRef( ff->outer ); }
    else *out = &ff->IFontFamily_iface;
    return S_OK;
}

struct ff_factory { IActivationFactory IActivationFactory_iface; IFontFamilyFactory IFontFamilyFactory_iface; IFontFamilyStatics2 IFontFamilyStatics2_iface; };
static inline struct ff_factory *fff_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ff_factory, IActivationFactory_iface ); }
static HRESULT WINAPI fff_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ff_factory *f = fff_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontFamilyFactory )) { *o = &f->IFontFamilyFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IFontFamilyStatics2 )) { *o = &f->IFontFamilyStatics2_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl fff_vtbl =
{ fff_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( fff_cf, IFontFamilyFactory, struct ff_factory, IActivationFactory_iface )
static HRESULT WINAPI fff_cf_Create( IFontFamilyFactory *i, HSTRING name, IInspectable *outer, IInspectable **inner, IFontFamily **out )
{ return xaml_media_create_font_family( name, outer, inner, out ); }
static const IFontFamilyFactoryVtbl fff_cf_vtbl =
{ fff_cf_QueryInterface, fff_cf_AddRef, fff_cf_Release, fff_cf_GetIids, fff_cf_GetRuntimeClassName, fff_cf_GetTrustLevel, fff_cf_Create };
DEFINE_IINSPECTABLE( fff_st2, IFontFamilyStatics2, struct ff_factory, IActivationFactory_iface )
static HRESULT WINAPI fff_st2_Auto( IFontFamilyStatics2 *i, IFontFamily **v )
{ return xaml_media_create_font_family( NULL, NULL, NULL, v ); }
static const IFontFamilyStatics2Vtbl fff_st2_vtbl =
{ fff_st2_QueryInterface, fff_st2_AddRef, fff_st2_Release, fff_st2_GetIids, fff_st2_GetRuntimeClassName, fff_st2_GetTrustLevel, fff_st2_Auto };
static struct ff_factory ff_factory_inst = { { &fff_vtbl }, { &fff_cf_vtbl }, { &fff_st2_vtbl } };

/* LoadedImageSourceLoadCompletedEventArgs */
struct xaml_lis_args
{
    ILoadedImageSourceLoadCompletedEventArgs ILoadedImageSourceLoadCompletedEventArgs_iface;
    LONG ref;
    LoadedImageSourceLoadStatus status;
};
static inline struct xaml_lis_args *lisa_from_iface( ILoadedImageSourceLoadCompletedEventArgs *i )
{ return CONTAINING_RECORD( i, struct xaml_lis_args, ILoadedImageSourceLoadCompletedEventArgs_iface ); }
static HRESULT WINAPI lisa_QI( ILoadedImageSourceLoadCompletedEventArgs *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ILoadedImageSourceLoadCompletedEventArgs ))
    { *o = i; InterlockedIncrement( &lisa_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI lisa_AddRef( ILoadedImageSourceLoadCompletedEventArgs *i ) { return InterlockedIncrement( &lisa_from_iface( i )->ref ); }
static ULONG WINAPI lisa_Release( ILoadedImageSourceLoadCompletedEventArgs *i )
{
    struct xaml_lis_args *a = lisa_from_iface( i );
    ULONG ref = InterlockedDecrement( &a->ref );
    if (!ref) free( a );
    return ref;
}
static HRESULT WINAPI lisa_GetIids( ILoadedImageSourceLoadCompletedEventArgs *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI lisa_GetRuntimeClassName( ILoadedImageSourceLoadCompletedEventArgs *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_LoadedImageSourceLoadCompletedEventArgs, wcslen( RuntimeClass_Windows_UI_Xaml_Media_LoadedImageSourceLoadCompletedEventArgs ), n ); }
static HRESULT WINAPI lisa_GetTrustLevel( ILoadedImageSourceLoadCompletedEventArgs *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI lisa_get_Status( ILoadedImageSourceLoadCompletedEventArgs *i, LoadedImageSourceLoadStatus *v )
{ *v = lisa_from_iface( i )->status; return S_OK; }
static const ILoadedImageSourceLoadCompletedEventArgsVtbl lisa_vtbl =
{ lisa_QI, lisa_AddRef, lisa_Release, lisa_GetIids, lisa_GetRuntimeClassName, lisa_GetTrustLevel, lisa_get_Status };

/* LoadedImageSurface */
struct xaml_loaded_surface
{
    ILoadedImageSurface ILoadedImageSurface_iface;
    IClosable IClosable_iface;
    ICompositionSurface ICompositionSurface_iface;
    LONG ref;
    Size decoded_size;
    Size natural_size;
    BYTE *pixels;
    UINT32 pixels_w;
    UINT32 pixels_h;
    LoadedImageSourceLoadStatus status;
    BOOL load_done;
    struct xaml_event_list ev_load_completed;
};
static inline struct xaml_loaded_surface *lis_from_iface( ILoadedImageSurface *i )
{ return CONTAINING_RECORD( i, struct xaml_loaded_surface, ILoadedImageSurface_iface ); }

static void lis_queue_completion( struct xaml_loaded_surface *s )
{
    struct xaml_lis_completion *c = calloc( 1, sizeof(*c) );
    if (!c) return;
    c->surf = s;
    InterlockedIncrement( &s->ref );
    lock_imgsrc();
    list_add_tail( &g_lis_completions, &c->entry );
    unlock_imgsrc();
    xaml_render_post_image_ready();
}

static HRESULT WINAPI lis_QI( ILoadedImageSurface *i, REFIID r, void **o )
{
    struct xaml_loaded_surface *s = lis_from_iface( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_ILoadedImageSurface ))
    { *o = &s->ILoadedImageSurface_iface; InterlockedIncrement( &s->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IClosable )) { *o = &s->IClosable_iface; InterlockedIncrement( &s->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_ICompositionSurface )) { *o = &s->ICompositionSurface_iface; InterlockedIncrement( &s->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI lis_AddRef( ILoadedImageSurface *i ) { return InterlockedIncrement( &lis_from_iface( i )->ref ); }
static ULONG WINAPI lis_Release( ILoadedImageSurface *i )
{
    struct xaml_loaded_surface *s = lis_from_iface( i );
    ULONG ref = InterlockedDecrement( &s->ref );
    if (!ref)
    {
        free( s->pixels );
        xaml_event_list_destroy( &s->ev_load_completed );
        free( s );
    }
    return ref;
}
static HRESULT WINAPI lis_GetIids( ILoadedImageSurface *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI lis_GetRuntimeClassName( ILoadedImageSurface *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_Media_LoadedImageSurface, wcslen( RuntimeClass_Windows_UI_Xaml_Media_LoadedImageSurface ), n ); }
static HRESULT WINAPI lis_GetTrustLevel( ILoadedImageSurface *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI lis_get_DecodedPhys( ILoadedImageSurface *i, Size *v ) { *v = lis_from_iface( i )->decoded_size; return S_OK; }
static HRESULT WINAPI lis_get_Decoded( ILoadedImageSurface *i, Size *v ) { *v = lis_from_iface( i )->decoded_size; return S_OK; }
static HRESULT WINAPI lis_get_Natural( ILoadedImageSurface *i, Size *v ) { *v = lis_from_iface( i )->natural_size; return S_OK; }
static HRESULT WINAPI lis_add_LoadCompleted( ILoadedImageSurface *i, ITypedEventHandler_LoadedImageSurface_LoadedImageSourceLoadCompletedEventArgs *h, EventRegistrationToken *t )
{
    struct xaml_loaded_surface *s = lis_from_iface( i );
    HRESULT hr = xaml_event_list_add( &s->ev_load_completed, (IUnknown *)h, t );
    TRACE( "LoadedImageSurface(%p)::add_LoadCompleted(done=%d status=%d)\n", s, s->load_done, s->status );
    if (SUCCEEDED(hr) && s->load_done)
        lis_queue_completion( s );
    return hr;
}
static HRESULT WINAPI lis_remove_LoadCompleted( ILoadedImageSurface *i, EventRegistrationToken t )
{ return xaml_event_list_remove( &lis_from_iface( i )->ev_load_completed, t ); }
static const ILoadedImageSurfaceVtbl lis_vtbl =
{ lis_QI, lis_AddRef, lis_Release, lis_GetIids, lis_GetRuntimeClassName, lis_GetTrustLevel, lis_get_DecodedPhys, lis_get_Decoded, lis_get_Natural, lis_add_LoadCompleted, lis_remove_LoadCompleted };

DEFINE_IINSPECTABLE( lis_cl, IClosable, struct xaml_loaded_surface, ILoadedImageSurface_iface )
static HRESULT WINAPI lis_cl_Close( IClosable *i )
{
    struct xaml_loaded_surface *s = impl_from_IClosable( i );
    lock_imgsrc();
    free( s->pixels );
    s->pixels = NULL;
    s->pixels_w = 0;
    s->pixels_h = 0;
    unlock_imgsrc();
    return S_OK;
}
static const IClosableVtbl lis_cl_vtbl =
{ lis_cl_QueryInterface, lis_cl_AddRef, lis_cl_Release, lis_cl_GetIids, lis_cl_GetRuntimeClassName, lis_cl_GetTrustLevel, lis_cl_Close };

DEFINE_IINSPECTABLE( lis_cs, ICompositionSurface, struct xaml_loaded_surface, ILoadedImageSurface_iface )
static const ICompositionSurfaceVtbl lis_cs_vtbl =
{ lis_cs_QueryInterface, lis_cs_AddRef, lis_cs_Release, lis_cs_GetIids, lis_cs_GetRuntimeClassName, lis_cs_GetTrustLevel };

BOOL xaml_loaded_surface_get_pixels( ILoadedImageSurface *surf, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h )
{
    struct xaml_loaded_surface *s;
    if (!surf || !out_pixels || !out_w || !out_h) return FALSE;
    *out_pixels = NULL;
    *out_w = 0;
    *out_h = 0;
    if (surf->lpVtbl != &lis_vtbl) return FALSE;
    s = lis_from_iface( surf );
    lock_imgsrc();
    if (s->pixels && s->pixels_w > 0 && s->pixels_h > 0)
    {
        *out_pixels = s->pixels;
        *out_w = s->pixels_w;
        *out_h = s->pixels_h;
        unlock_imgsrc();
        return TRUE;
    }
    unlock_imgsrc();
    return FALSE;
}

void xaml_image_source_pump_completions( void )
{
    struct list img_batch = LIST_INIT( img_batch );
    struct list lis_batch = LIST_INIT( lis_batch );
    struct xaml_imgsrc_completion *ic, *ic_next;
    struct xaml_lis_completion *lc, *lc_next;
    BOOL any = FALSE;

    lock_imgsrc();
    list_move_tail( &img_batch, &g_imgsrc_completions );
    list_move_tail( &lis_batch, &g_lis_completions );
    unlock_imgsrc();

    LIST_FOR_EACH_ENTRY_SAFE( ic, ic_next, &img_batch, struct xaml_imgsrc_completion, entry )
    {
        struct xaml_image_source *im = ic->im;
        xaml_image_notify_fn cbs[32];
        void *ctxs[32];
        UINT32 nsub = 0, k;
        BOOL fire_self = FALSE;

        list_remove( &ic->entry );
        any = TRUE;

        lock_imgsrc();
        if (!im->events_fired)
        {
            im->events_fired = TRUE;
            fire_self = TRUE;
        }
        {
            struct xaml_imgsrc_sub *sub;
            LIST_FOR_EACH_ENTRY( sub, &im->subscribers, struct xaml_imgsrc_sub, entry )
            {
                if (!sub->notified && nsub < ARRAY_SIZE( cbs ))
                {
                    sub->notified = TRUE;
                    cbs[nsub] = sub->cb;
                    ctxs[nsub] = sub->ctx;
                    nsub++;
                }
            }
        }
        unlock_imgsrc();

        if (fire_self)
        {
            if (ic->succeeded)
                xaml_ctrl_fire_routed_event( &im->ev_image_opened, im->obj.outer );
            else
                xaml_ctrl_fire_exception_routed_event( &im->ev_image_failed, im->obj.outer, L"BitmapImage load failed" );
        }
        for (k = 0; k < nsub; k++)
            cbs[k]( ctxs[k], ic->succeeded );

        if (ic->outer_ref) IInspectable_Release( ic->outer_ref );
        free( ic );
    }

    LIST_FOR_EACH_ENTRY_SAFE( lc, lc_next, &lis_batch, struct xaml_lis_completion, entry )
    {
        struct xaml_loaded_surface *s = lc->surf;
        struct xaml_lis_args *args;
        struct xaml_event_entry *e, *next;

        list_remove( &lc->entry );
        any = TRUE;

        if (!list_empty( &s->ev_load_completed.handlers ))
        {
            args = calloc( 1, sizeof(*args) );
            if (args)
            {
                args->ILoadedImageSourceLoadCompletedEventArgs_iface.lpVtbl = &lisa_vtbl;
                args->ref = 1;
                args->status = s->status;
                LIST_FOR_EACH_ENTRY_SAFE( e, next, &s->ev_load_completed.handlers, struct xaml_event_entry, entry )
                {
                    ITypedEventHandler_LoadedImageSurface_LoadedImageSourceLoadCompletedEventArgs *h =
                        (ITypedEventHandler_LoadedImageSurface_LoadedImageSourceLoadCompletedEventArgs *)e->handler;
                    if (h)
                        ITypedEventHandler_LoadedImageSurface_LoadedImageSourceLoadCompletedEventArgs_Invoke(
                            h, &s->ILoadedImageSurface_iface, &args->ILoadedImageSourceLoadCompletedEventArgs_iface );
                }
                ILoadedImageSourceLoadCompletedEventArgs_Release( &args->ILoadedImageSourceLoadCompletedEventArgs_iface );
            }
        }
        ILoadedImageSurface_Release( &s->ILoadedImageSurface_iface );
        free( lc );
    }

    if (any)
    {
        struct xaml_window *win = xaml_get_current_window();
        if (win)
        {
            xaml_window_schedule_render( win, TRUE );
        }
    }
}

static struct xaml_loaded_surface *alloc_loaded_surface( Size max_sz )
{
    struct xaml_loaded_surface *s = calloc( 1, sizeof(*s) );
    if (!s) return NULL;
    s->ILoadedImageSurface_iface.lpVtbl = &lis_vtbl;
    s->IClosable_iface.lpVtbl = &lis_cl_vtbl;
    s->ICompositionSurface_iface.lpVtbl = &lis_cs_vtbl;
    s->ref = 1;
    s->decoded_size = max_sz;
    s->natural_size = max_sz;
    s->status = LoadedImageSourceLoadStatus_Other;
    xaml_event_list_init( &s->ev_load_completed );
    return s;
}

struct lis_http_task
{
    struct xaml_loaded_surface *surf;
    WCHAR *uri;
    UINT32 max_w;
    UINT32 max_h;
};

static DWORD WINAPI lis_http_worker_thread( void *param )
{
    struct lis_http_task *task = param;
    BYTE *raw = NULL, *px = NULL;
    UINT32 raw_len = 0, w = 0, h = 0;
    BOOL ok = FALSE;

    CoInitializeEx( NULL, COINIT_MULTITHREADED );
    if (xaml_render_download_http_bytes( task->uri, &raw, &raw_len ) && raw && raw_len > 0)
        ok = xaml_render_decode_wic_bytes( raw, raw_len, task->max_w, task->max_h, &px, &w, &h );
    free( raw );

    lock_imgsrc();
    if (ok && px && w > 0 && h > 0)
    {
        free( task->surf->pixels );
        task->surf->pixels = px;
        task->surf->pixels_w = w;
        task->surf->pixels_h = h;
        task->surf->natural_size.Width = (FLOAT)w;
        task->surf->natural_size.Height = (FLOAT)h;
        task->surf->decoded_size.Width = (FLOAT)w;
        task->surf->decoded_size.Height = (FLOAT)h;
        task->surf->status = LoadedImageSourceLoadStatus_Success;
        px = NULL;
    }
    else
    {
        task->surf->status = LoadedImageSourceLoadStatus_NetworkError;
    }
    task->surf->load_done = TRUE;
    unlock_imgsrc();
    TRACE( "LoadedImageSurface(%p) HTTP worker finished: ok=%d %ux%u status=%d\n",
           task->surf, ok, w, h, task->surf->status );
    free( px );

    lis_queue_completion( task->surf );
    ILoadedImageSurface_Release( &task->surf->ILoadedImageSurface_iface );
    free( task->uri );
    free( task );
    CoUninitialize();
    return 0;
}

static HRESULT create_loaded_surface_uri( IUriRuntimeClass *u, Size max_sz, ILoadedImageSurface **out )
{
    struct xaml_loaded_surface *s;
    HSTRING uri_hs = NULL;
    const WCHAR *uri_str = NULL;
    UINT32 mw = (max_sz.Width > 0.0f && isfinite( max_sz.Width )) ? (UINT32)max_sz.Width : 0;
    UINT32 mh = (max_sz.Height > 0.0f && isfinite( max_sz.Height )) ? (UINT32)max_sz.Height : 0;

    if (!out) return E_POINTER;
    s = alloc_loaded_surface( max_sz );
    if (!s) return E_OUTOFMEMORY;

    if (u)
    {
        if (FAILED(IUriRuntimeClass_get_AbsoluteUri( u, &uri_hs )) || !uri_hs)
            IUriRuntimeClass_get_RawUri( u, &uri_hs );
        if (uri_hs) uri_str = WindowsGetStringRawBuffer( uri_hs, NULL );
    }
    TRACE( "LoadedImageSurface::StartLoadFromUri(%s, max=%.0fx%.0f)\n",
           debugstr_w( uri_str ), max_sz.Width, max_sz.Height );

    if (s_connecting_xcbb)
    {
        if (s_connecting_xcbb->associated_surface)
            ILoadedImageSurface_Release( s_connecting_xcbb->associated_surface );
        s_connecting_xcbb->associated_surface = &s->ILoadedImageSurface_iface;
        ILoadedImageSurface_AddRef( s_connecting_xcbb->associated_surface );
    }

    if (uri_str && (!_wcsnicmp( uri_str, L"http://", 7 ) || !_wcsnicmp( uri_str, L"https://", 8 )))
    {
        struct lis_http_task *task = calloc( 1, sizeof(*task) );
        if (task)
        {
            HANDLE thr;
            task->surf = s;
            InterlockedIncrement( &s->ref );
            task->uri = wcsdup( uri_str );
            task->max_w = mw;
            task->max_h = mh;
            thr = task->uri ? CreateThread( NULL, 0, lis_http_worker_thread, task, 0, NULL ) : NULL;
            if (thr) CloseHandle( thr );
            else
            {
                ILoadedImageSurface_Release( &s->ILoadedImageSurface_iface );
                free( task->uri );
                free( task );
                s->status = LoadedImageSourceLoadStatus_Other;
                s->load_done = TRUE;
                lis_queue_completion( s );
            }
        }
    }
    else if (uri_str && *uri_str)
    {
        WCHAR path[MAX_PATH * 2];
        BYTE *px = NULL;
        UINT32 w = 0, h = 0;
        if (xaml_render_resolve_uri_to_path( uri_str, path, ARRAY_SIZE( path ) ) &&
            xaml_render_decode_wic_file( path, mw, mh, &px, &w, &h ) && px && w > 0 && h > 0)
        {
            s->pixels = px;
            s->pixels_w = w;
            s->pixels_h = h;
            s->natural_size.Width = (FLOAT)w;
            s->natural_size.Height = (FLOAT)h;
            s->decoded_size.Width = (FLOAT)w;
            s->decoded_size.Height = (FLOAT)h;
            s->status = LoadedImageSourceLoadStatus_Success;
        }
        else
        {
            free( px );
            s->status = LoadedImageSourceLoadStatus_InvalidFormat;
        }
        s->load_done = TRUE;
        lis_queue_completion( s );
    }
    else
    {
        s->status = LoadedImageSourceLoadStatus_InvalidFormat;
        s->load_done = TRUE;
        lis_queue_completion( s );
    }

    if (uri_hs) WindowsDeleteString( uri_hs );
    *out = &s->ILoadedImageSurface_iface;
    return S_OK;
}

static HRESULT create_loaded_surface_stream( IRandomAccessStream *st, Size max_sz, ILoadedImageSurface **out )
{
    struct xaml_loaded_surface *s;
    BYTE *raw = NULL, *px = NULL;
    UINT32 raw_len = 0, w = 0, h = 0;
    UINT32 mw = (max_sz.Width > 0.0f && isfinite( max_sz.Width )) ? (UINT32)max_sz.Width : 0;
    UINT32 mh = (max_sz.Height > 0.0f && isfinite( max_sz.Height )) ? (UINT32)max_sz.Height : 0;

    if (!out) return E_POINTER;
    s = alloc_loaded_surface( max_sz );
    if (!s) return E_OUTOFMEMORY;

    if (st && imgsrc_read_ras_bytes( st, &raw, &raw_len ) && raw && raw_len > 0 &&
        xaml_render_decode_wic_bytes( raw, raw_len, mw, mh, &px, &w, &h ) && px && w > 0 && h > 0)
    {
        TRACE( "LoadedImageSurface::StartLoadFromStream(%p) decoded %ux%u (%u bytes)\n", st, w, h, raw_len );
        s->pixels = px;
        s->pixels_w = w;
        s->pixels_h = h;
        s->natural_size.Width = (FLOAT)w;
        s->natural_size.Height = (FLOAT)h;
        s->decoded_size.Width = (FLOAT)w;
        s->decoded_size.Height = (FLOAT)h;
        s->status = LoadedImageSourceLoadStatus_Success;
    }
    else
    {
        free( px );
        s->status = LoadedImageSourceLoadStatus_InvalidFormat;
    }
    free( raw );
    s->load_done = TRUE;
    lis_queue_completion( s );
    *out = &s->ILoadedImageSurface_iface;
    return S_OK;
}

struct lis_factory { IActivationFactory IActivationFactory_iface; ILoadedImageSurfaceStatics ILoadedImageSurfaceStatics_iface; };
static inline struct lis_factory *lisf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct lis_factory, IActivationFactory_iface ); }
static HRESULT WINAPI lisf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct lis_factory *f = lisf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ILoadedImageSurfaceStatics )) { *o = &f->ILoadedImageSurfaceStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl lisf_vtbl =
{ lisf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( lisf_st, ILoadedImageSurfaceStatics, struct lis_factory, IActivationFactory_iface )
static HRESULT WINAPI lisf_UriSz( ILoadedImageSurfaceStatics *i, IUriRuntimeClass *u, Size sz, ILoadedImageSurface **r ) { return create_loaded_surface_uri( u, sz, r ); }
static HRESULT WINAPI lisf_Uri( ILoadedImageSurfaceStatics *i, IUriRuntimeClass *u, ILoadedImageSurface **r ) { Size sz = { 0, 0 }; return create_loaded_surface_uri( u, sz, r ); }
static HRESULT WINAPI lisf_StreamSz( ILoadedImageSurfaceStatics *i, IRandomAccessStream *s, Size sz, ILoadedImageSurface **r ) { return create_loaded_surface_stream( s, sz, r ); }
static HRESULT WINAPI lisf_Stream( ILoadedImageSurfaceStatics *i, IRandomAccessStream *s, ILoadedImageSurface **r ) { Size sz = { 0, 0 }; return create_loaded_surface_stream( s, sz, r ); }
static const ILoadedImageSurfaceStaticsVtbl lisf_st_vtbl =
{ lisf_st_QueryInterface, lisf_st_AddRef, lisf_st_Release, lisf_st_GetIids, lisf_st_GetRuntimeClassName, lisf_st_GetTrustLevel, lisf_UriSz, lisf_Uri, lisf_StreamSz, lisf_Stream };
static struct lis_factory lis_factory_inst = { { &lisf_vtbl }, { &lisf_st_vtbl } };

/* Shadow & ThemeShadow */
struct xaml_shadow
{
    struct xaml_object obj;
    IShadow IShadow_iface;
    IThemeShadow IThemeShadow_iface;
    IVector_UIElement *receivers;
};
static inline struct xaml_shadow *sh_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_shadow, obj ); }
static HRESULT sh_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_shadow *s = sh_from_obj( o );
    if (IsEqualGUID( r, &IID_IShadow )) { *out = &s->IShadow_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_THEME_SHADOW && IsEqualGUID( r, &IID_IThemeShadow )) { *out = &s->IThemeShadow_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void sh_destroy_hook( struct xaml_object *o )
{
    struct xaml_shadow *s = sh_from_obj( o );
    if (s->receivers) IVector_UIElement_Release( s->receivers );
}
static const struct xaml_vtable_hooks sh_hooks = { &xaml_dependency_object_hooks, sh_qi_hook, sh_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( sh, IShadow, struct xaml_shadow, &impl->obj )
static const IShadowVtbl sh_vtbl = { sh_QueryInterface, sh_AddRef, sh_Release, sh_GetIids, sh_GetRuntimeClassName, sh_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( tsh, IThemeShadow, struct xaml_shadow, &impl->obj )
static HRESULT WINAPI tsh_get_Receivers( IThemeShadow *i, IVector_UIElement **v )
{
    struct xaml_shadow *s = impl_from_IThemeShadow( i );
    if (!s->receivers) uievec_create( &s->receivers );
    *v = s->receivers;
    if (*v) IVector_UIElement_AddRef( *v );
    return S_OK;
}
static const IThemeShadowVtbl tsh_vtbl = { tsh_QueryInterface, tsh_AddRef, tsh_Release, tsh_GetIids, tsh_GetRuntimeClassName, tsh_GetTrustLevel, tsh_get_Receivers };

struct sh_factory { IActivationFactory IActivationFactory_iface; IShadowFactory IShadowFactory_iface; };
static inline struct sh_factory *shf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct sh_factory, IActivationFactory_iface ); }
static HRESULT WINAPI shf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct sh_factory *f = shf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IShadowFactory )) { *o = &f->IShadowFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl shf_vtbl =
{ shf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( shf_cf, IShadowFactory, struct sh_factory, IActivationFactory_iface )
static const IShadowFactoryVtbl shf_cf_vtbl = { shf_cf_QueryInterface, shf_cf_AddRef, shf_cf_Release, shf_cf_GetIids, shf_cf_GetRuntimeClassName, shf_cf_GetTrustLevel };
static struct sh_factory sh_factory_inst = { { &shf_vtbl }, { &shf_cf_vtbl } };

struct tsh_factory { IActivationFactory IActivationFactory_iface; IThemeShadowFactory IThemeShadowFactory_iface; };
static inline struct tsh_factory *tshf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct tsh_factory, IActivationFactory_iface ); }
static HRESULT WINAPI tshf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct tsh_factory *f = tshf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IThemeShadowFactory )) { *o = &f->IThemeShadowFactory_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI tshf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shadow *s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_object_init( &s->obj, (enum xaml_class_id)XAML_CLASS_THEME_SHADOW, RuntimeClass_Windows_UI_Xaml_Media_ThemeShadow, &sh_hooks, NULL );
    s->IShadow_iface.lpVtbl = &sh_vtbl;
    s->IThemeShadow_iface.lpVtbl = &tsh_vtbl;
    *out = (IInspectable *)&s->IThemeShadow_iface;
    return S_OK;
}
static const IActivationFactoryVtbl tshf_vtbl =
{ tshf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, tshf_Activate };
DEFINE_IINSPECTABLE( tshf_cf, IThemeShadowFactory, struct tsh_factory, IActivationFactory_iface )
static HRESULT WINAPI tshf_cf_CreateInstance( IThemeShadowFactory *i, IInspectable *outer, IInspectable **inner, IThemeShadow **out )
{
    struct xaml_shadow *s;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    s = calloc( 1, sizeof(*s) );
    if (!s) return E_OUTOFMEMORY;
    xaml_object_init( &s->obj, (enum xaml_class_id)XAML_CLASS_THEME_SHADOW, RuntimeClass_Windows_UI_Xaml_Media_ThemeShadow, &sh_hooks, outer );
    s->IShadow_iface.lpVtbl = &sh_vtbl;
    s->IThemeShadow_iface.lpVtbl = &tsh_vtbl;
    if (inner) { *inner = &s->obj.inner_inspectable; *out = &s->IThemeShadow_iface; IInspectable_AddRef( s->obj.outer ); }
    else *out = &s->IThemeShadow_iface;
    return S_OK;
}
static const IThemeShadowFactoryVtbl tshf_cf_vtbl =
{ tshf_cf_QueryInterface, tshf_cf_AddRef, tshf_cf_Release, tshf_cf_GetIids, tshf_cf_GetRuntimeClassName, tshf_cf_GetTrustLevel, tshf_cf_CreateInstance };
static struct tsh_factory tsh_factory_inst = { { &tshf_vtbl }, { &tshf_cf_vtbl } };

/* XamlLight (Composable) */
struct xaml_light
{
    struct xaml_object obj;
    IXamlLight IXamlLight_iface;
    IXamlLightOverrides IXamlLightOverrides_iface;
    IXamlLightProtected IXamlLightProtected_iface;
    IInspectable *comp_light;
};
static inline struct xaml_light *xl_from_obj( struct xaml_object *o ) { return CONTAINING_RECORD( o, struct xaml_light, obj ); }
static HRESULT xl_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_light *l = xl_from_obj( o );
    if (IsEqualGUID( r, &IID_IXamlLight )) { *out = &l->IXamlLight_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlLightOverrides )) { *out = &l->IXamlLightOverrides_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlLightProtected )) { *out = &l->IXamlLightProtected_iface; return S_OK; }
    return E_NOINTERFACE;
}
static void xl_destroy_hook( struct xaml_object *o )
{
    struct xaml_light *l = xl_from_obj( o );
    if (l->comp_light) IInspectable_Release( l->comp_light );
}
static const struct xaml_vtable_hooks xl_hooks = { &xaml_dependency_object_hooks, xl_qi_hook, xl_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( xl, IXamlLight, struct xaml_light, &impl->obj )
static const IXamlLightVtbl xl_vtbl = { xl_QueryInterface, xl_AddRef, xl_Release, xl_GetIids, xl_GetRuntimeClassName, xl_GetTrustLevel };
DEFINE_XAML_IINSPECTABLE( xl_ov, IXamlLightOverrides, struct xaml_light, &impl->obj )
static HRESULT WINAPI xl_ov_GetId( IXamlLightOverrides *i, HSTRING *r ) { *r = NULL; return S_OK; }
static HRESULT WINAPI xl_ov_OnConnected( IXamlLightOverrides *i, IUIElement *e ) { return S_OK; }
static HRESULT WINAPI xl_ov_OnDisconnected( IXamlLightOverrides *i, IUIElement *e ) { return S_OK; }
static const IXamlLightOverridesVtbl xl_ov_vtbl =
{ xl_ov_QueryInterface, xl_ov_AddRef, xl_ov_Release, xl_ov_GetIids, xl_ov_GetRuntimeClassName, xl_ov_GetTrustLevel, xl_ov_GetId, xl_ov_OnConnected, xl_ov_OnDisconnected };
DEFINE_XAML_IINSPECTABLE( xl_pr, IXamlLightProtected, struct xaml_light, &impl->obj )
static HRESULT WINAPI xl_pr_get_CL( IXamlLightProtected *i, IInspectable **v )
{ struct xaml_light *l = impl_from_IXamlLightProtected( i ); *v = l->comp_light; if (*v) IInspectable_AddRef( *v ); return S_OK; }
static HRESULT WINAPI xl_pr_put_CL( IXamlLightProtected *i, IInspectable *v )
{ struct xaml_light *l = impl_from_IXamlLightProtected( i ); if (l->comp_light) IInspectable_Release( l->comp_light ); l->comp_light = v; if (v) IInspectable_AddRef( v ); return S_OK; }
static const IXamlLightProtectedVtbl xl_pr_vtbl =
{ xl_pr_QueryInterface, xl_pr_AddRef, xl_pr_Release, xl_pr_GetIids, xl_pr_GetRuntimeClassName, xl_pr_GetTrustLevel, xl_pr_get_CL, xl_pr_put_CL };

struct xl_factory { IActivationFactory IActivationFactory_iface; IXamlLightFactory IXamlLightFactory_iface; IXamlLightStatics IXamlLightStatics_iface; };
static inline struct xl_factory *xlf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct xl_factory, IActivationFactory_iface ); }
static HRESULT WINAPI xlf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct xl_factory *f = xlf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlLightFactory )) { *o = &f->IXamlLightFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IXamlLightStatics )) { *o = &f->IXamlLightStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI xlf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_light *l = calloc( 1, sizeof(*l) );
    if (!l) return E_OUTOFMEMORY;
    xaml_object_init( &l->obj, (enum xaml_class_id)XAML_CLASS_XAML_LIGHT, RuntimeClass_Windows_UI_Xaml_Media_XamlLight, &xl_hooks, NULL );
    l->IXamlLight_iface.lpVtbl = &xl_vtbl;
    l->IXamlLightOverrides_iface.lpVtbl = &xl_ov_vtbl;
    l->IXamlLightProtected_iface.lpVtbl = &xl_pr_vtbl;
    *out = (IInspectable *)&l->IXamlLight_iface;
    return S_OK;
}
static const IActivationFactoryVtbl xlf_vtbl =
{ xlf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xlf_Activate };
DEFINE_IINSPECTABLE( xlf_cf, IXamlLightFactory, struct xl_factory, IActivationFactory_iface )
static HRESULT WINAPI xlf_cf_CreateInstance( IXamlLightFactory *i, IInspectable *outer, IInspectable **inner, IXamlLight **out )
{
    struct xaml_light *l;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    l = calloc( 1, sizeof(*l) );
    if (!l) return E_OUTOFMEMORY;
    xaml_object_init( &l->obj, (enum xaml_class_id)XAML_CLASS_XAML_LIGHT, RuntimeClass_Windows_UI_Xaml_Media_XamlLight, &xl_hooks, outer );
    l->IXamlLight_iface.lpVtbl = &xl_vtbl;
    l->IXamlLightOverrides_iface.lpVtbl = &xl_ov_vtbl;
    l->IXamlLightProtected_iface.lpVtbl = &xl_pr_vtbl;
    if (inner) { *inner = &l->obj.inner_inspectable; *out = &l->IXamlLight_iface; IInspectable_AddRef( l->obj.outer ); }
    else *out = &l->IXamlLight_iface;
    return S_OK;
}
static const IXamlLightFactoryVtbl xlf_cf_vtbl =
{ xlf_cf_QueryInterface, xlf_cf_AddRef, xlf_cf_Release, xlf_cf_GetIids, xlf_cf_GetRuntimeClassName, xlf_cf_GetTrustLevel, xlf_cf_CreateInstance };
DEFINE_IINSPECTABLE( xlf_st, IXamlLightStatics, struct xl_factory, IActivationFactory_iface )
static HRESULT WINAPI xlf_st_ATE( IXamlLightStatics *i, HSTRING id, IUIElement *e ) { return S_OK; }
static HRESULT WINAPI xlf_st_RTE( IXamlLightStatics *i, HSTRING id, IUIElement *e ) { return S_OK; }
static HRESULT WINAPI xlf_st_ATB( IXamlLightStatics *i, HSTRING id, IBrush *b ) { return S_OK; }
static HRESULT WINAPI xlf_st_RTB( IXamlLightStatics *i, HSTRING id, IBrush *b ) { return S_OK; }
static const IXamlLightStaticsVtbl xlf_st_vtbl =
{ xlf_st_QueryInterface, xlf_st_AddRef, xlf_st_Release, xlf_st_GetIids, xlf_st_GetRuntimeClassName, xlf_st_GetTrustLevel, xlf_st_ATE, xlf_st_RTE, xlf_st_ATB, xlf_st_RTB };
static struct xl_factory xl_factory_inst = { { &xlf_vtbl }, { &xlf_cf_vtbl }, { &xlf_st_vtbl } };

/* BrushTransition */
struct xaml_brush_transition
{
    IBrushTransition IBrushTransition_iface;
    LONG ref;
    TimeSpan duration;
};
static inline struct xaml_brush_transition *bt_from_iface( IBrushTransition *i )
{ return CONTAINING_RECORD( i, struct xaml_brush_transition, IBrushTransition_iface ); }
static HRESULT WINAPI bt_QI( IBrushTransition *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IBrushTransition ))
    { *o = i; InterlockedIncrement( &bt_from_iface( i )->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bt_AddRef( IBrushTransition *i ) { return InterlockedIncrement( &bt_from_iface( i )->ref ); }
static ULONG WINAPI bt_Release( IBrushTransition *i )
{
    struct xaml_brush_transition *b = bt_from_iface( i );
    ULONG ref = InterlockedDecrement( &b->ref );
    if (!ref) free( b );
    return ref;
}
static HRESULT WINAPI bt_GetIids( IBrushTransition *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI bt_GetRuntimeClassName( IBrushTransition *i, HSTRING *n )
{ return WindowsCreateString( RuntimeClass_Windows_UI_Xaml_BrushTransition, wcslen( RuntimeClass_Windows_UI_Xaml_BrushTransition ), n ); }
static HRESULT WINAPI bt_GetTrustLevel( IBrushTransition *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI bt_get_Duration( IBrushTransition *i, TimeSpan *v ) { *v = bt_from_iface( i )->duration; return S_OK; }
static HRESULT WINAPI bt_put_Duration( IBrushTransition *i, TimeSpan v ) { bt_from_iface( i )->duration = v; return S_OK; }
static const IBrushTransitionVtbl bt_vtbl =
{ bt_QI, bt_AddRef, bt_Release, bt_GetIids, bt_GetRuntimeClassName, bt_GetTrustLevel, bt_get_Duration, bt_put_Duration };

static HRESULT WINAPI btf_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI btf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_brush_transition *b;
    if (!out) return E_POINTER;
    b = calloc( 1, sizeof(*b) );
    if (!b) return E_OUTOFMEMORY;
    b->IBrushTransition_iface.lpVtbl = &bt_vtbl;
    b->ref = 1;
    b->duration = xaml_timespan_from_ticks( 1670000 ); /* 167ms default */
    *out = (IInspectable *)&b->IBrushTransition_iface;
    return S_OK;
}
static const IActivationFactoryVtbl btf_vtbl =
{ btf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, btf_Activate };
static IActivationFactory bt_factory_inst = { &btf_vtbl };

/* ============================================================================
 * Brushes & Imaging Initialization + Factory Dispatch + Umbrella xaml_media_init
 * ============================================================================ */
static BOOL g_brushes_initialized = FALSE;

void xaml_brushes_init( void )
{
    IInspectable *v = NULL;
    Color transparent = { 0, 0, 0, 0 };
    Point p0 = { 0.0f, 0.0f }, p1 = { 1.0f, 1.0f };

    if (g_brushes_initialized) return;
    g_brushes_initialized = TRUE;
    ensure_ct_events();

    xaml_box_double( 1.0, &v ); dp_brush_opacity = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Brush, L"Opacity", v, FALSE );
    dp_brush_transform = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Brush, L"Transform", NULL, FALSE );
    dp_brush_relative_transform = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Brush, L"RelativeTransform", NULL, FALSE );
    xaml_box_color( transparent, &v ); dp_scb_color = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_SolidColorBrush, L"Color", v, FALSE );
    xaml_box_color( transparent, &v ); dp_gs_color = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_GradientStop, L"Color", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_gs_offset = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_GradientStop, L"Offset", v, FALSE );
    xaml_box_int32( GradientSpreadMethod_Pad, &v ); dp_gb_spread_method = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_GradientBrush, L"SpreadMethod", v, FALSE );
    xaml_box_int32( BrushMappingMode_RelativeToBoundingBox, &v ); dp_gb_mapping_mode = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_GradientBrush, L"MappingMode", v, FALSE );
    xaml_box_int32( ColorInterpolationMode_SRgbLinearInterpolation, &v ); dp_gb_color_interp_mode = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_GradientBrush, L"ColorInterpolationMode", v, FALSE );
    dp_gb_gradient_stops = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_GradientBrush, L"GradientStops", NULL, FALSE );
    xaml_box_point( p0, &v ); dp_lgb_start_point = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_LinearGradientBrush, L"StartPoint", v, FALSE );
    xaml_box_point( p1, &v ); dp_lgb_end_point = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_LinearGradientBrush, L"EndPoint", v, FALSE );
    xaml_box_int32( AlignmentX_Center, &v ); dp_tb_align_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_TileBrush, L"AlignmentX", v, FALSE );
    xaml_box_int32( AlignmentY_Center, &v ); dp_tb_align_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_TileBrush, L"AlignmentY", v, FALSE );
    xaml_box_int32( Stretch_Fill, &v ); dp_tb_stretch = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_TileBrush, L"Stretch", v, FALSE );
    dp_ib_image_source = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_ImageBrush, L"ImageSource", NULL, FALSE );
    xaml_box_color( transparent, &v ); dp_xcbb_fallback_color = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_XamlCompositionBrushBase, L"FallbackColor", v, FALSE );
    xaml_box_int32( AcrylicBackgroundSource_HostBackdrop, &v ); dp_ab_bg_source = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"BackgroundSource", v, FALSE );
    xaml_box_color( transparent, &v ); dp_ab_tint_color = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintColor", v, FALSE );
    xaml_box_double( 0.8, &v ); dp_ab_tint_opacity = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintOpacity", v, FALSE );
    dp_ab_tint_transition_duration = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintTransitionDuration", NULL, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_ab_always_use_fallback = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"AlwaysUseFallback", v, FALSE );
    dp_ab_tint_luminosity_opacity = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush, L"TintLuminosityOpacity", NULL, FALSE );
    xaml_box_int32( 0, &v ); dp_bs_pixel_width = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapSource, L"PixelWidth", v, FALSE );
    xaml_box_int32( 0, &v ); dp_bs_pixel_height = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapSource, L"PixelHeight", v, FALSE );
    xaml_box_int32( 0, &v ); dp_bi_create_options = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"CreateOptions", v, FALSE );
    dp_bi_uri_source = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"UriSource", NULL, FALSE );
    xaml_box_int32( 0, &v ); dp_bi_decode_pixel_width = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"DecodePixelWidth", v, FALSE );
    xaml_box_int32( 0, &v ); dp_bi_decode_pixel_height = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"DecodePixelHeight", v, FALSE );
    xaml_box_int32( DecodePixelType_Physical, &v ); dp_bi_decode_pixel_type = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"DecodePixelType", v, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_bi_is_animated = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"IsAnimatedBitmap", v, FALSE );
    xaml_box_boolean( FALSE, &v ); dp_bi_is_playing = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"IsPlaying", v, FALSE );
    xaml_box_boolean( TRUE, &v ); dp_bi_auto_play = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage, L"AutoPlay", v, FALSE );
    dp_svg_uri_source = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_SvgImageSource, L"UriSource", NULL, FALSE );
    xaml_box_double( NAN, &v ); dp_svg_raster_w = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_SvgImageSource, L"RasterizePixelWidth", v, FALSE );
    xaml_box_double( NAN, &v ); dp_svg_raster_h = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Imaging_SvgImageSource, L"RasterizePixelHeight", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_center_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"CenterX", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_center_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"CenterY", v, FALSE );
    xaml_box_double( 1.0, &v ); dp_ct_scale_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"ScaleX", v, FALSE );
    xaml_box_double( 1.0, &v ); dp_ct_scale_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"ScaleY", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_skew_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"SkewX", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_skew_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"SkewY", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_rotation = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"Rotation", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_translate_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"TranslateX", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_ct_translate_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform, L"TranslateY", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_tt_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_TranslateTransform, L"X", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_tt_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_TranslateTransform, L"Y", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_st_center_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_ScaleTransform, L"CenterX", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_st_center_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_ScaleTransform, L"CenterY", v, FALSE );
    xaml_box_double( 1.0, &v ); dp_st_scale_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_ScaleTransform, L"ScaleX", v, FALSE );
    xaml_box_double( 1.0, &v ); dp_st_scale_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_ScaleTransform, L"ScaleY", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_rt_center_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_RotateTransform, L"CenterX", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_rt_center_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_RotateTransform, L"CenterY", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_rt_angle = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_RotateTransform, L"Angle", v, FALSE );
    dp_mt_matrix = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_MatrixTransform, L"Matrix", NULL, FALSE );
}

/* ============================================================================
 * Windows.UI.Xaml.Media.Media3D (Transform3D, PerspectiveTransform3D, CompositeTransform3D)
 * + BringIntoViewOptions + InputScopeName
 * ============================================================================ */
static const GUID IID_ITransform3D_local =
    { 0xae3ed43a, 0xa9fc, 0x4c31, { 0x86, 0xcd, 0x56, 0xd9, 0xca, 0x25, 0x1a, 0x69 } };
static const GUID IID_ITransform3DFactory_local =
    { 0x052c1f7a, 0x8d73, 0x48cd, { 0xbb, 0xb8, 0xd0, 0x04, 0x34, 0xca, 0xae, 0x5d } };
static const GUID IID_IPerspectiveTransform3D_local =
    { 0x9a7b532a, 0x30f9, 0x40a1, { 0x96, 0xc9, 0xc5, 0x9d, 0x87, 0xf9, 0x5a, 0xc3 } };
static const GUID IID_IPerspectiveTransform3DStatics_local =
    { 0x8e6f6400, 0x620c, 0x48c7, { 0x84, 0x4d, 0x3f, 0x09, 0x84, 0xda, 0x5b, 0x17 } };
static const GUID IID_ICompositeTransform3D_local =
    { 0x8977cb01, 0xaf8d, 0x4af5, { 0xb0, 0x84, 0xc0, 0x8e, 0xb9, 0x70, 0x4a, 0xbe } };
static const GUID IID_ICompositeTransform3DStatics_local =
    { 0xddbf4d67, 0x2a25, 0x48f3, { 0x98, 0x08, 0xc5, 0x1e, 0xc3, 0xd5, 0x5b, 0xec } };
static const GUID IID_IBringIntoViewOptions_winmd =
    { 0x19bdd1b5, 0xc7cb, 0x46d9, { 0xa4, 0xdd, 0xa1, 0xbb, 0xe8, 0x3e, 0xf2, 0xfb } };
static const GUID IID_IBringIntoViewOptions2_winmd =
    { 0xe855e08e, 0x64b6, 0x1211, { 0xbd, 0xdb, 0x1f, 0xdd, 0xbb, 0x6e, 0x82, 0x31 } };
static const GUID IID_IInputScopeName_local =
    { 0xfd3e6997, 0x08fb, 0x4cba, { 0xa0, 0x21, 0x79, 0x2d, 0x75, 0x89, 0xfd, 0x5a } };
static const GUID IID_IInputScopeNameFactory_local =
    { 0x4a40bb52, 0x4bd7, 0x4e54, { 0x86, 0x17, 0x1c, 0xda, 0x8a, 0x1e, 0xda, 0x7f } };

typedef struct ITransform3D_local ITransform3D_local;
typedef struct ITransform3D_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ITransform3D_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ITransform3D_local * );
    ULONG (STDMETHODCALLTYPE *Release)( ITransform3D_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ITransform3D_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ITransform3D_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ITransform3D_local *, TrustLevel * );
} ITransform3D_localVtbl;
struct ITransform3D_local { const ITransform3D_localVtbl *lpVtbl; };

typedef struct ITransform3DFactory_local ITransform3DFactory_local;
typedef struct ITransform3DFactory_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ITransform3DFactory_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ITransform3DFactory_local * );
    ULONG (STDMETHODCALLTYPE *Release)( ITransform3DFactory_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ITransform3DFactory_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ITransform3DFactory_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ITransform3DFactory_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *CreateInstance)( ITransform3DFactory_local *, IInspectable *, IInspectable **, ITransform3D_local ** );
} ITransform3DFactory_localVtbl;
struct ITransform3DFactory_local { const ITransform3DFactory_localVtbl *lpVtbl; };

typedef struct IPerspectiveTransform3D_local IPerspectiveTransform3D_local;
typedef struct IPerspectiveTransform3D_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IPerspectiveTransform3D_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IPerspectiveTransform3D_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IPerspectiveTransform3D_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IPerspectiveTransform3D_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IPerspectiveTransform3D_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IPerspectiveTransform3D_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_Depth)( IPerspectiveTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_Depth)( IPerspectiveTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_OffsetX)( IPerspectiveTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_OffsetX)( IPerspectiveTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_OffsetY)( IPerspectiveTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_OffsetY)( IPerspectiveTransform3D_local *, DOUBLE );
} IPerspectiveTransform3D_localVtbl;
struct IPerspectiveTransform3D_local { const IPerspectiveTransform3D_localVtbl *lpVtbl; };

typedef struct IPerspectiveTransform3DStatics_local IPerspectiveTransform3DStatics_local;
typedef struct IPerspectiveTransform3DStatics_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IPerspectiveTransform3DStatics_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IPerspectiveTransform3DStatics_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IPerspectiveTransform3DStatics_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IPerspectiveTransform3DStatics_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IPerspectiveTransform3DStatics_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IPerspectiveTransform3DStatics_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_DepthProperty)( IPerspectiveTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_OffsetXProperty)( IPerspectiveTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_OffsetYProperty)( IPerspectiveTransform3DStatics_local *, IDependencyProperty ** );
} IPerspectiveTransform3DStatics_localVtbl;
struct IPerspectiveTransform3DStatics_local { const IPerspectiveTransform3DStatics_localVtbl *lpVtbl; };

typedef struct ICompositeTransform3D_local ICompositeTransform3D_local;
typedef struct ICompositeTransform3D_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ICompositeTransform3D_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ICompositeTransform3D_local * );
    ULONG (STDMETHODCALLTYPE *Release)( ICompositeTransform3D_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ICompositeTransform3D_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ICompositeTransform3D_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ICompositeTransform3D_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_CenterX)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_CenterX)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_CenterY)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_CenterY)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_CenterZ)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_CenterZ)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_RotationX)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_RotationX)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_RotationY)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_RotationY)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_RotationZ)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_RotationZ)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_ScaleX)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_ScaleX)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_ScaleY)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_ScaleY)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_ScaleZ)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_ScaleZ)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_TranslateX)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_TranslateX)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_TranslateY)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_TranslateY)( ICompositeTransform3D_local *, DOUBLE );
    HRESULT (STDMETHODCALLTYPE *get_TranslateZ)( ICompositeTransform3D_local *, DOUBLE * );
    HRESULT (STDMETHODCALLTYPE *put_TranslateZ)( ICompositeTransform3D_local *, DOUBLE );
} ICompositeTransform3D_localVtbl;
struct ICompositeTransform3D_local { const ICompositeTransform3D_localVtbl *lpVtbl; };

typedef struct ICompositeTransform3DStatics_local ICompositeTransform3DStatics_local;
typedef struct ICompositeTransform3DStatics_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( ICompositeTransform3DStatics_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( ICompositeTransform3DStatics_local * );
    ULONG (STDMETHODCALLTYPE *Release)( ICompositeTransform3DStatics_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( ICompositeTransform3DStatics_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( ICompositeTransform3DStatics_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( ICompositeTransform3DStatics_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_CenterXProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_CenterYProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_CenterZProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_RotationXProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_RotationYProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_RotationZProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_ScaleXProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_ScaleYProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_ScaleZProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_TranslateXProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_TranslateYProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
    HRESULT (STDMETHODCALLTYPE *get_TranslateZProperty)( ICompositeTransform3DStatics_local *, IDependencyProperty ** );
} ICompositeTransform3DStatics_localVtbl;
struct ICompositeTransform3DStatics_local { const ICompositeTransform3DStatics_localVtbl *lpVtbl; };

struct xaml_transform3d
{
    struct xaml_object obj;
    ITransform3D_local ITransform3D_local_iface;
    IPerspectiveTransform3D_local IPerspectiveTransform3D_local_iface;
    ICompositeTransform3D_local ICompositeTransform3D_local_iface;
    int kind; /* 0 = base, 1 = perspective, 2 = composite */
    DOUBLE depth, offset_x, offset_y;
    DOUBLE cx, cy, cz, rx, ry, rz, sx, sy, sz, tx, ty, tz;
};

static HRESULT t3d_qi( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_transform3d *t = CONTAINING_RECORD( o, struct xaml_transform3d, obj );
    if (IsEqualGUID( r, &IID_ITransform3D_local )) { *out = &t->ITransform3D_local_iface; return S_OK; }
    if (t->kind == 1 && IsEqualGUID( r, &IID_IPerspectiveTransform3D_local )) { *out = &t->IPerspectiveTransform3D_local_iface; return S_OK; }
    if (t->kind == 2 && IsEqualGUID( r, &IID_ICompositeTransform3D_local )) { *out = &t->ICompositeTransform3D_local_iface; return S_OK; }
    return E_NOINTERFACE;
}
static HRESULT t3d_set_prop( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_transform3d *t = CONTAINING_RECORD( o, struct xaml_transform3d, obj );
    DOUBLE d;
    if (!val || FAILED(xaml_unbox_double( val, &d ))) return E_NOTIMPL;
    if (!wcscmp( name, L"Depth" ))      { t->depth = d; return S_OK; }
    if (!wcscmp( name, L"OffsetX" ))    { t->offset_x = d; return S_OK; }
    if (!wcscmp( name, L"OffsetY" ))    { t->offset_y = d; return S_OK; }
    if (!wcscmp( name, L"CenterX" ))    { t->cx = d; return S_OK; }
    if (!wcscmp( name, L"CenterY" ))    { t->cy = d; return S_OK; }
    if (!wcscmp( name, L"CenterZ" ))    { t->cz = d; return S_OK; }
    if (!wcscmp( name, L"RotationX" ))  { t->rx = d; return S_OK; }
    if (!wcscmp( name, L"RotationY" ))  { t->ry = d; return S_OK; }
    if (!wcscmp( name, L"RotationZ" ))  { t->rz = d; return S_OK; }
    if (!wcscmp( name, L"ScaleX" ))     { t->sx = d; return S_OK; }
    if (!wcscmp( name, L"ScaleY" ))     { t->sy = d; return S_OK; }
    if (!wcscmp( name, L"ScaleZ" ))     { t->sz = d; return S_OK; }
    if (!wcscmp( name, L"TranslateX" )) { t->tx = d; return S_OK; }
    if (!wcscmp( name, L"TranslateY" )) { t->ty = d; return S_OK; }
    if (!wcscmp( name, L"TranslateZ" )) { t->tz = d; return S_OK; }
    return E_NOTIMPL;
}
static const struct xaml_vtable_hooks t3d_hooks =
{ &xaml_dependency_object_hooks, t3d_qi, NULL, NULL, NULL, NULL, NULL, NULL, NULL, t3d_set_prop };

DEFINE_XAML_IINSPECTABLE( t3d, ITransform3D_local, struct xaml_transform3d, &impl->obj )
static const ITransform3D_localVtbl t3d_vtbl =
{ t3d_QueryInterface, t3d_AddRef, t3d_Release, t3d_GetIids, t3d_GetRuntimeClassName, t3d_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( pt3d, IPerspectiveTransform3D_local, struct xaml_transform3d, &impl->obj )
static HRESULT WINAPI pt3d_get_Depth( IPerspectiveTransform3D_local *i, DOUBLE *v ) { *v = impl_from_IPerspectiveTransform3D_local( i )->depth; return S_OK; }
static HRESULT WINAPI pt3d_put_Depth( IPerspectiveTransform3D_local *i, DOUBLE v ) { impl_from_IPerspectiveTransform3D_local( i )->depth = v; return S_OK; }
static HRESULT WINAPI pt3d_get_OffsetX( IPerspectiveTransform3D_local *i, DOUBLE *v ) { *v = impl_from_IPerspectiveTransform3D_local( i )->offset_x; return S_OK; }
static HRESULT WINAPI pt3d_put_OffsetX( IPerspectiveTransform3D_local *i, DOUBLE v ) { impl_from_IPerspectiveTransform3D_local( i )->offset_x = v; return S_OK; }
static HRESULT WINAPI pt3d_get_OffsetY( IPerspectiveTransform3D_local *i, DOUBLE *v ) { *v = impl_from_IPerspectiveTransform3D_local( i )->offset_y; return S_OK; }
static HRESULT WINAPI pt3d_put_OffsetY( IPerspectiveTransform3D_local *i, DOUBLE v ) { impl_from_IPerspectiveTransform3D_local( i )->offset_y = v; return S_OK; }
static const IPerspectiveTransform3D_localVtbl pt3d_vtbl =
{
    pt3d_QueryInterface, pt3d_AddRef, pt3d_Release, pt3d_GetIids, pt3d_GetRuntimeClassName, pt3d_GetTrustLevel,
    pt3d_get_Depth, pt3d_put_Depth, pt3d_get_OffsetX, pt3d_put_OffsetX, pt3d_get_OffsetY, pt3d_put_OffsetY,
};

DEFINE_XAML_IINSPECTABLE( ct3d, ICompositeTransform3D_local, struct xaml_transform3d, &impl->obj )
#define DEFINE_CT3D_PROP( n, f ) \
    static HRESULT WINAPI ct3d_get_##n( ICompositeTransform3D_local *i, DOUBLE *v ) { *v = impl_from_ICompositeTransform3D_local( i )->f; return S_OK; } \
    static HRESULT WINAPI ct3d_put_##n( ICompositeTransform3D_local *i, DOUBLE v ) { impl_from_ICompositeTransform3D_local( i )->f = v; return S_OK; }
DEFINE_CT3D_PROP( CenterX, cx ) DEFINE_CT3D_PROP( CenterY, cy ) DEFINE_CT3D_PROP( CenterZ, cz )
DEFINE_CT3D_PROP( RotationX, rx ) DEFINE_CT3D_PROP( RotationY, ry ) DEFINE_CT3D_PROP( RotationZ, rz )
DEFINE_CT3D_PROP( ScaleX, sx ) DEFINE_CT3D_PROP( ScaleY, sy ) DEFINE_CT3D_PROP( ScaleZ, sz )
DEFINE_CT3D_PROP( TranslateX, tx ) DEFINE_CT3D_PROP( TranslateY, ty ) DEFINE_CT3D_PROP( TranslateZ, tz )
static const ICompositeTransform3D_localVtbl ct3d_vtbl =
{
    ct3d_QueryInterface, ct3d_AddRef, ct3d_Release, ct3d_GetIids, ct3d_GetRuntimeClassName, ct3d_GetTrustLevel,
    ct3d_get_CenterX, ct3d_put_CenterX, ct3d_get_CenterY, ct3d_put_CenterY, ct3d_get_CenterZ, ct3d_put_CenterZ,
    ct3d_get_RotationX, ct3d_put_RotationX, ct3d_get_RotationY, ct3d_put_RotationY, ct3d_get_RotationZ, ct3d_put_RotationZ,
    ct3d_get_ScaleX, ct3d_put_ScaleX, ct3d_get_ScaleY, ct3d_put_ScaleY, ct3d_get_ScaleZ, ct3d_put_ScaleZ,
    ct3d_get_TranslateX, ct3d_put_TranslateX, ct3d_get_TranslateY, ct3d_put_TranslateY, ct3d_get_TranslateZ, ct3d_put_TranslateZ,
};

static struct xaml_transform3d *t3d_alloc( int kind, const WCHAR *cls_name, IInspectable *outer )
{
    struct xaml_transform3d *t = calloc( 1, sizeof(*t) );
    if (!t) return NULL;
    xaml_object_init( &t->obj, XAML_CLASS_DEPENDENCY_OBJECT, cls_name, &t3d_hooks, outer );
    t->ITransform3D_local_iface.lpVtbl = &t3d_vtbl;
    t->IPerspectiveTransform3D_local_iface.lpVtbl = &pt3d_vtbl;
    t->ICompositeTransform3D_local_iface.lpVtbl = &ct3d_vtbl;
    t->kind = kind;
    t->depth = 1000.0;
    t->sx = t->sy = t->sz = 1.0;
    return t;
}

static HRESULT t3d_return_dp( const WCHAR *owner, const WCHAR *name, DOUBLE def_d, IDependencyProperty **out )
{
    struct xaml_dp *dp = xaml_dp_find_by_name( owner, name );
    if (!out) return E_POINTER;
    if (!dp)
    {
        IInspectable *dv = NULL;
        xaml_box_double( def_d, &dv );
        xaml_media_register_dp( owner, name, dv, FALSE );
        dp = xaml_dp_find_by_name( owner, name );
    }
    *out = dp ? &dp->IDependencyProperty_iface : NULL;
    if (*out) IDependencyProperty_AddRef( *out );
    return S_OK;
}

/* Transform3D Factory */
struct t3d_factory { IActivationFactory IActivationFactory_iface; ITransform3DFactory_local ITransform3DFactory_local_iface; };
static inline struct t3d_factory *t3df_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct t3d_factory, IActivationFactory_iface ); }
static HRESULT WINAPI t3df_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct t3d_factory *f = t3df_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ITransform3DFactory_local )) { *o = &f->ITransform3DFactory_local_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI t3df_Act( IActivationFactory *i, IInspectable **o )
{
    struct xaml_transform3d *t = t3d_alloc( 0, L"Windows.UI.Xaml.Media.Media3D.Transform3D", NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->ITransform3D_local_iface;
    return S_OK;
}
static const IActivationFactoryVtbl t3df_vtbl =
{ t3df_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, t3df_Act };
DEFINE_IINSPECTABLE( t3df_cf, ITransform3DFactory_local, struct t3d_factory, IActivationFactory_iface )
static HRESULT WINAPI t3df_cf_Create( ITransform3DFactory_local *i, IInspectable *outer, IInspectable **inner, ITransform3D_local **out )
{
    struct xaml_transform3d *t = t3d_alloc( 0, L"Windows.UI.Xaml.Media.Media3D.Transform3D", outer );
    if (!t) return E_OUTOFMEMORY;
    if (inner) { *inner = &t->obj.inner_inspectable; *out = &t->ITransform3D_local_iface; IInspectable_AddRef( t->obj.outer ); }
    else *out = &t->ITransform3D_local_iface;
    return S_OK;
}
static const ITransform3DFactory_localVtbl t3df_cf_vtbl =
{ t3df_cf_QueryInterface, t3df_cf_AddRef, t3df_cf_Release, t3df_cf_GetIids, t3df_cf_GetRuntimeClassName, t3df_cf_GetTrustLevel, t3df_cf_Create };
static struct t3d_factory t3d_factory_inst = { { &t3df_vtbl }, { &t3df_cf_vtbl } };

/* PerspectiveTransform3D Factory & Statics */
struct pt3d_factory { IActivationFactory IActivationFactory_iface; IPerspectiveTransform3DStatics_local IPerspectiveTransform3DStatics_local_iface; };
static inline struct pt3d_factory *pt3df_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pt3d_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pt3df_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct pt3d_factory *f = pt3df_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPerspectiveTransform3DStatics_local )) { *o = &f->IPerspectiveTransform3DStatics_local_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI pt3df_Act( IActivationFactory *i, IInspectable **o )
{
    struct xaml_transform3d *t = t3d_alloc( 1, L"Windows.UI.Xaml.Media.Media3D.PerspectiveTransform3D", NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->IPerspectiveTransform3D_local_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pt3df_vtbl =
{ pt3df_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pt3df_Act };
DEFINE_IINSPECTABLE( pt3df_st, IPerspectiveTransform3DStatics_local, struct pt3d_factory, IActivationFactory_iface )
static HRESULT WINAPI pt3df_st_Depth( IPerspectiveTransform3DStatics_local *i, IDependencyProperty **v ) { return t3d_return_dp( L"Windows.UI.Xaml.Media.Media3D.PerspectiveTransform3D", L"Depth", 1000.0, v ); }
static HRESULT WINAPI pt3df_st_OffX( IPerspectiveTransform3DStatics_local *i, IDependencyProperty **v ) { return t3d_return_dp( L"Windows.UI.Xaml.Media.Media3D.PerspectiveTransform3D", L"OffsetX", 0.0, v ); }
static HRESULT WINAPI pt3df_st_OffY( IPerspectiveTransform3DStatics_local *i, IDependencyProperty **v ) { return t3d_return_dp( L"Windows.UI.Xaml.Media.Media3D.PerspectiveTransform3D", L"OffsetY", 0.0, v ); }
static const IPerspectiveTransform3DStatics_localVtbl pt3df_st_vtbl =
{ pt3df_st_QueryInterface, pt3df_st_AddRef, pt3df_st_Release, pt3df_st_GetIids, pt3df_st_GetRuntimeClassName, pt3df_st_GetTrustLevel, pt3df_st_Depth, pt3df_st_OffX, pt3df_st_OffY };
static struct pt3d_factory pt3d_factory_inst = { { &pt3df_vtbl }, { &pt3df_st_vtbl } };

/* CompositeTransform3D Factory & Statics */
struct ct3d_factory { IActivationFactory IActivationFactory_iface; ICompositeTransform3DStatics_local ICompositeTransform3DStatics_local_iface; };
static inline struct ct3d_factory *ct3df_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct ct3d_factory, IActivationFactory_iface ); }
static HRESULT WINAPI ct3df_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct ct3d_factory *f = ct3df_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ICompositeTransform3DStatics_local )) { *o = &f->ICompositeTransform3DStatics_local_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI ct3df_Act( IActivationFactory *i, IInspectable **o )
{
    struct xaml_transform3d *t = t3d_alloc( 2, L"Windows.UI.Xaml.Media.Media3D.CompositeTransform3D", NULL );
    if (!t) return E_OUTOFMEMORY;
    *o = (IInspectable *)&t->ICompositeTransform3D_local_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ct3df_vtbl =
{ ct3df_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ct3df_Act };
DEFINE_IINSPECTABLE( ct3df_st, ICompositeTransform3DStatics_local, struct ct3d_factory, IActivationFactory_iface )
#define DEFINE_CT3D_DP( n, def ) \
    static HRESULT WINAPI ct3df_st_##n( ICompositeTransform3DStatics_local *i, IDependencyProperty **v ) \
    { return t3d_return_dp( L"Windows.UI.Xaml.Media.Media3D.CompositeTransform3D", L#n, def, v ); }
DEFINE_CT3D_DP( CenterX, 0.0 ) DEFINE_CT3D_DP( CenterY, 0.0 ) DEFINE_CT3D_DP( CenterZ, 0.0 )
DEFINE_CT3D_DP( RotationX, 0.0 ) DEFINE_CT3D_DP( RotationY, 0.0 ) DEFINE_CT3D_DP( RotationZ, 0.0 )
DEFINE_CT3D_DP( ScaleX, 1.0 ) DEFINE_CT3D_DP( ScaleY, 1.0 ) DEFINE_CT3D_DP( ScaleZ, 1.0 )
DEFINE_CT3D_DP( TranslateX, 0.0 ) DEFINE_CT3D_DP( TranslateY, 0.0 ) DEFINE_CT3D_DP( TranslateZ, 0.0 )
static const ICompositeTransform3DStatics_localVtbl ct3df_st_vtbl =
{
    ct3df_st_QueryInterface, ct3df_st_AddRef, ct3df_st_Release, ct3df_st_GetIids, ct3df_st_GetRuntimeClassName, ct3df_st_GetTrustLevel,
    ct3df_st_CenterX, ct3df_st_CenterY, ct3df_st_CenterZ,
    ct3df_st_RotationX, ct3df_st_RotationY, ct3df_st_RotationZ,
    ct3df_st_ScaleX, ct3df_st_ScaleY, ct3df_st_ScaleZ,
    ct3df_st_TranslateX, ct3df_st_TranslateY, ct3df_st_TranslateZ,
};
static struct ct3d_factory ct3d_factory_inst = { { &ct3df_vtbl }, { &ct3df_st_vtbl } };

/* BringIntoViewOptions */
struct xaml_bivo
{
    IBringIntoViewOptions IBringIntoViewOptions_iface;
    IBringIntoViewOptions2 IBringIntoViewOptions2_iface;
    LONG ref;
    boolean anim_desired;
    IReference_Rect *target_rect;
    DOUBLE h_ratio, v_ratio, h_off, v_off;
};
static inline struct xaml_bivo *bivo_from_1( IBringIntoViewOptions *i ) { return CONTAINING_RECORD( i, struct xaml_bivo, IBringIntoViewOptions_iface ); }
static HRESULT WINAPI bivo_QI( IBringIntoViewOptions *i, REFIID r, void **o )
{
    struct xaml_bivo *b = bivo_from_1( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) ||
        IsEqualGUID( r, &IID_IBringIntoViewOptions ) || IsEqualGUID( r, &IID_IBringIntoViewOptions_winmd ))
    { *o = &b->IBringIntoViewOptions_iface; InterlockedIncrement( &b->ref ); return S_OK; }
    if (IsEqualGUID( r, &IID_IBringIntoViewOptions2 ) || IsEqualGUID( r, &IID_IBringIntoViewOptions2_winmd ))
    { *o = &b->IBringIntoViewOptions2_iface; InterlockedIncrement( &b->ref ); return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI bivo_AddRef( IBringIntoViewOptions *i ) { return InterlockedIncrement( &bivo_from_1( i )->ref ); }
static ULONG WINAPI bivo_Release( IBringIntoViewOptions *i )
{
    struct xaml_bivo *b = bivo_from_1( i );
    ULONG ref = InterlockedDecrement( &b->ref );
    if (!ref) { if (b->target_rect) IReference_Rect_Release( b->target_rect ); free( b ); }
    return ref;
}
static HRESULT WINAPI bivo_GetIids( IBringIntoViewOptions *i, ULONG *c, IID **id ) { *c = 0; *id = NULL; return S_OK; }
static HRESULT WINAPI bivo_GetRCN( IBringIntoViewOptions *i, HSTRING *n )
{ return WindowsCreateString( L"Windows.UI.Xaml.BringIntoViewOptions", 36, n ); }
static HRESULT WINAPI bivo_GetTrust( IBringIntoViewOptions *i, TrustLevel *t ) { *t = BaseTrust; return S_OK; }
static HRESULT WINAPI bivo_get_Anim( IBringIntoViewOptions *i, boolean *v ) { *v = bivo_from_1( i )->anim_desired; return S_OK; }
static HRESULT WINAPI bivo_put_Anim( IBringIntoViewOptions *i, boolean v ) { bivo_from_1( i )->anim_desired = v; return S_OK; }
static HRESULT WINAPI bivo_get_Rect( IBringIntoViewOptions *i, IReference_Rect **v )
{ struct xaml_bivo *b = bivo_from_1( i ); *v = b->target_rect; if (*v) IReference_Rect_AddRef( *v ); return S_OK; }
static HRESULT WINAPI bivo_put_Rect( IBringIntoViewOptions *i, IReference_Rect *v )
{ struct xaml_bivo *b = bivo_from_1( i ); if (b->target_rect) IReference_Rect_Release( b->target_rect ); b->target_rect = v; if (v) IReference_Rect_AddRef( v ); return S_OK; }
static const IBringIntoViewOptionsVtbl bivo_vtbl =
{ bivo_QI, bivo_AddRef, bivo_Release, bivo_GetIids, bivo_GetRCN, bivo_GetTrust, bivo_get_Anim, bivo_put_Anim, bivo_get_Rect, bivo_put_Rect };
DEFINE_IINSPECTABLE_( bivo2, IBringIntoViewOptions2, struct xaml_bivo, bivo_from_2, IBringIntoViewOptions2_iface, &impl->IBringIntoViewOptions_iface )
static HRESULT WINAPI bivo2_get_HR( IBringIntoViewOptions2 *i, DOUBLE *v ) { *v = bivo_from_2( i )->h_ratio; return S_OK; }
static HRESULT WINAPI bivo2_put_HR( IBringIntoViewOptions2 *i, DOUBLE v ) { bivo_from_2( i )->h_ratio = v; return S_OK; }
static HRESULT WINAPI bivo2_get_VR( IBringIntoViewOptions2 *i, DOUBLE *v ) { *v = bivo_from_2( i )->v_ratio; return S_OK; }
static HRESULT WINAPI bivo2_put_VR( IBringIntoViewOptions2 *i, DOUBLE v ) { bivo_from_2( i )->v_ratio = v; return S_OK; }
static HRESULT WINAPI bivo2_get_HO( IBringIntoViewOptions2 *i, DOUBLE *v ) { *v = bivo_from_2( i )->h_off; return S_OK; }
static HRESULT WINAPI bivo2_put_HO( IBringIntoViewOptions2 *i, DOUBLE v ) { bivo_from_2( i )->h_off = v; return S_OK; }
static HRESULT WINAPI bivo2_get_VO( IBringIntoViewOptions2 *i, DOUBLE *v ) { *v = bivo_from_2( i )->v_off; return S_OK; }
static HRESULT WINAPI bivo2_put_VO( IBringIntoViewOptions2 *i, DOUBLE v ) { bivo_from_2( i )->v_off = v; return S_OK; }
static const IBringIntoViewOptions2Vtbl bivo2_vtbl =
{ bivo2_QueryInterface, bivo2_AddRef, bivo2_Release, bivo2_GetIids, bivo2_GetRuntimeClassName, bivo2_GetTrustLevel, bivo2_get_HR, bivo2_put_HR, bivo2_get_VR, bivo2_put_VR, bivo2_get_HO, bivo2_put_HO, bivo2_get_VO, bivo2_put_VO };
static HRESULT WINAPI bivof_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI bivof_Act( IActivationFactory *i, IInspectable **o )
{
    struct xaml_bivo *b = calloc( 1, sizeof(*b) );
    if (!b) return E_OUTOFMEMORY;
    b->IBringIntoViewOptions_iface.lpVtbl = &bivo_vtbl;
    b->IBringIntoViewOptions2_iface.lpVtbl = &bivo2_vtbl;
    b->ref = 1;
    b->anim_desired = TRUE;
    b->h_ratio = NAN;
    b->v_ratio = NAN;
    *o = (IInspectable *)&b->IBringIntoViewOptions_iface;
    return S_OK;
}
static const IActivationFactoryVtbl bivof_vtbl =
{ bivof_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, bivof_Act };
static IActivationFactory bivo_factory_inst = { &bivof_vtbl };

/* InputScopeName */
typedef struct IInputScopeName_local IInputScopeName_local;
typedef struct IInputScopeName_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IInputScopeName_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IInputScopeName_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IInputScopeName_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IInputScopeName_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IInputScopeName_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IInputScopeName_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *get_NameValue)( IInputScopeName_local *, INT32 * );
    HRESULT (STDMETHODCALLTYPE *put_NameValue)( IInputScopeName_local *, INT32 );
} IInputScopeName_localVtbl;
struct IInputScopeName_local { const IInputScopeName_localVtbl *lpVtbl; };

typedef struct IInputScopeNameFactory_local IInputScopeNameFactory_local;
typedef struct IInputScopeNameFactory_localVtbl
{
    HRESULT (STDMETHODCALLTYPE *QueryInterface)( IInputScopeNameFactory_local *, REFIID, void ** );
    ULONG (STDMETHODCALLTYPE *AddRef)( IInputScopeNameFactory_local * );
    ULONG (STDMETHODCALLTYPE *Release)( IInputScopeNameFactory_local * );
    HRESULT (STDMETHODCALLTYPE *GetIids)( IInputScopeNameFactory_local *, ULONG *, IID ** );
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)( IInputScopeNameFactory_local *, HSTRING * );
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)( IInputScopeNameFactory_local *, TrustLevel * );
    HRESULT (STDMETHODCALLTYPE *CreateInstance)( IInputScopeNameFactory_local *, INT32, IInputScopeName_local ** );
} IInputScopeNameFactory_localVtbl;
struct IInputScopeNameFactory_local { const IInputScopeNameFactory_localVtbl *lpVtbl; };

struct xaml_isn { struct xaml_object obj; IInputScopeName_local IInputScopeName_local_iface; INT32 name_value; };
static HRESULT isn_qi( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_IInputScopeName_local )) { *out = &CONTAINING_RECORD( o, struct xaml_isn, obj )->IInputScopeName_local_iface; return S_OK; }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks isn_hooks = { &xaml_dependency_object_hooks, isn_qi };
DEFINE_XAML_IINSPECTABLE( isn, IInputScopeName_local, struct xaml_isn, &impl->obj )
static HRESULT WINAPI isn_get_Val( IInputScopeName_local *i, INT32 *v ) { *v = impl_from_IInputScopeName_local( i )->name_value; return S_OK; }
static HRESULT WINAPI isn_put_Val( IInputScopeName_local *i, INT32 v ) { impl_from_IInputScopeName_local( i )->name_value = v; return S_OK; }
static const IInputScopeName_localVtbl isn_vtbl =
{ isn_QueryInterface, isn_AddRef, isn_Release, isn_GetIids, isn_GetRuntimeClassName, isn_GetTrustLevel, isn_get_Val, isn_put_Val };

struct isn_factory { IActivationFactory IActivationFactory_iface; IInputScopeNameFactory_local IInputScopeNameFactory_local_iface; };
static inline struct isn_factory *isnf_from( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct isn_factory, IActivationFactory_iface ); }
static HRESULT WINAPI isnf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct isn_factory *f = isnf_from( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IInputScopeNameFactory_local )) { *o = &f->IInputScopeNameFactory_local_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI isnf_Act( IActivationFactory *i, IInspectable **o )
{
    struct xaml_isn *n = calloc( 1, sizeof(*n) );
    if (!n) return E_OUTOFMEMORY;
    xaml_object_init( &n->obj, XAML_CLASS_DEPENDENCY_OBJECT, L"Windows.UI.Xaml.Input.InputScopeName", &isn_hooks, NULL );
    n->IInputScopeName_local_iface.lpVtbl = &isn_vtbl;
    *o = (IInspectable *)&n->IInputScopeName_local_iface;
    return S_OK;
}
static const IActivationFactoryVtbl isnf_vtbl =
{ isnf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, isnf_Act };
DEFINE_IINSPECTABLE( isnf_cf, IInputScopeNameFactory_local, struct isn_factory, IActivationFactory_iface )
static HRESULT WINAPI isnf_cf_Create( IInputScopeNameFactory_local *i, INT32 val, IInputScopeName_local **out )
{
    struct xaml_isn *n = calloc( 1, sizeof(*n) );
    if (!n) return E_OUTOFMEMORY;
    xaml_object_init( &n->obj, XAML_CLASS_DEPENDENCY_OBJECT, L"Windows.UI.Xaml.Input.InputScopeName", &isn_hooks, NULL );
    n->IInputScopeName_local_iface.lpVtbl = &isn_vtbl;
    n->name_value = val;
    *out = &n->IInputScopeName_local_iface;
    return S_OK;
}
static const IInputScopeNameFactory_localVtbl isnf_cf_vtbl =
{ isnf_cf_QueryInterface, isnf_cf_AddRef, isnf_cf_Release, isnf_cf_GetIids, isnf_cf_GetRuntimeClassName, isnf_cf_GetTrustLevel, isnf_cf_Create };
static struct isn_factory isn_factory_inst = { { &isnf_vtbl }, { &isnf_cf_vtbl } };

HRESULT xaml_brushes_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    static const struct { const WCHAR *name; IActivationFactory *factory; } table[] =
    {
        { RuntimeClass_Windows_UI_Xaml_Media_Brush,                    &brush_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_SolidColorBrush,          &scb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_GradientStop,             &gs_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_GradientStopCollection,   &gscol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_DoubleCollection,         &dblcol_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_GradientBrush,            &gb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_LinearGradientBrush,      &lgb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_TileBrush,                &tb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_ImageBrush,               &imgb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_XamlCompositionBrushBase, &xcbb_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_AcrylicBrush,             &ab_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_ImageSource,              &imgsrc_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapSource,     &bsrc_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Imaging_BitmapImage,      &bimg_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Imaging_WriteableBitmap,  &wbmp_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Imaging_SurfaceImageSource, &sis_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Imaging_SvgImageSource,   &svg_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_GeneralTransform,         &gx_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Transform,                &xform_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_TranslateTransform,       &tt_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_ScaleTransform,           &st_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_RotateTransform,          &rt_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_CompositeTransform,       &ct_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_MatrixTransform,          &mt_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.SkewTransform",                      &skew_factory },
        { L"Windows.UI.Xaml.Media.TransformGroup",                     &xgrp_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_VisualTreeHelper,         &vth_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_CompositionTarget,        &ctgt_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_FontFamily,               &ff_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_LoadedImageSurface,       &lis_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_Shadow,                   &sh_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_ThemeShadow,              &tsh_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_XamlLight,                &xl_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Media3D.Transform3D",                &t3d_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Media3D.PerspectiveTransform3D",     &pt3d_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.Media.Media3D.CompositeTransform3D",       &ct3d_factory_inst.IActivationFactory_iface },
        { L"Windows.UI.Xaml.BringIntoViewOptions",                     &bivo_factory_inst },
        { RuntimeClass_Windows_UI_Xaml_BrushTransition,                &bt_factory_inst },
        { L"Windows.UI.Xaml.Input.InputScopeName",                     &isn_factory_inst.IActivationFactory_iface },
    };
    size_t i;

    if (!g_brushes_initialized) xaml_brushes_init();
    for (i = 0; i < ARRAY_SIZE( table ); i++)
    {
        if (!wcscmp( class_name, table[i].name ))
            return IActivationFactory_QueryInterface( table[i].factory, riid, out );
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}

/* Umbrella initialization and factory provider for all 5 media/shape/anim/input/docs/auto modules */
void xaml_media_init( void )
{
    TRACE( "Initializing XAML media, shapes, animation, input, documents & automation.\n" );
    xaml_brushes_init();
    xaml_shapes_init();
    xaml_animation_init();
    xaml_input_docs_init();
    xaml_automation_init();
    xaml_register_factory_provider( xaml_media_get_activation_factory );
}

HRESULT xaml_media_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    HRESULT hr;
    if (!class_name || !out) return E_INVALIDARG;
    *out = NULL;

    hr = xaml_brushes_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return S_OK;
    hr = xaml_shapes_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return S_OK;
    hr = xaml_animation_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return S_OK;
    hr = xaml_input_docs_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return S_OK;
    hr = xaml_automation_get_activation_factory( class_name, riid, out );
    if (SUCCEEDED(hr)) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}
