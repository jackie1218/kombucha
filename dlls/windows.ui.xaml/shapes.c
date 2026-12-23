/* WinRT Windows.UI.Xaml.Shapes & Geometry Implementation
 * (Shape, Rectangle, Ellipse, Line, Path, Polygon, Polyline,
 *  Geometry, RectangleGeometry, EllipseGeometry, LineGeometry,
 *  PathGeometry, GeometryGroup, PathFigure, PathFigureCollection)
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
 * Dependency Properties for Geometry & Shapes
 * ============================================================================ */
static IDependencyProperty *dp_geom_transform;
static IDependencyProperty *dp_rectgeom_rect;
static IDependencyProperty *dp_pathgeom_fill_rule;
static IDependencyProperty *dp_pathgeom_figures;
static IDependencyProperty *dp_shape_fill;
static IDependencyProperty *dp_shape_stroke;
static IDependencyProperty *dp_shape_stroke_miter_limit;
static IDependencyProperty *dp_shape_stroke_thickness;
static IDependencyProperty *dp_shape_stroke_start_cap;
static IDependencyProperty *dp_shape_stroke_end_cap;
static IDependencyProperty *dp_shape_stroke_line_join;
static IDependencyProperty *dp_shape_stroke_dash_offset;
static IDependencyProperty *dp_shape_stroke_dash_cap;
static IDependencyProperty *dp_shape_stroke_dash_array;
static IDependencyProperty *dp_shape_stretch;
static IDependencyProperty *dp_rect_radius_x;
static IDependencyProperty *dp_rect_radius_y;
static IDependencyProperty *dp_line_x1;
static IDependencyProperty *dp_line_y1;
static IDependencyProperty *dp_line_x2;
static IDependencyProperty *dp_line_y2;
static IDependencyProperty *dp_path_data;

/* ============================================================================
 * PathFigure & PathFigureCollection
 * ============================================================================ */
DEFINE_XAML_COM_VECTOR( pfcol, IPathFigure, IVector_PathFigure, IVectorView_PathFigure,
                        IIterable_PathFigure, IIterator_PathFigure,
                        RuntimeClass_Windows_UI_Xaml_Media_PathFigureCollection )

struct xaml_path_figure
{
    struct xaml_object obj;
    IPathFigure IPathFigure_iface;
    Point start_point;
    boolean is_closed;
    boolean is_filled;
};

static inline struct xaml_path_figure *pf_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_path_figure, obj ); }

static HRESULT pf_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    if (IsEqualGUID( r, &IID_IPathFigure )) { *out = &pf_from_obj( o )->IPathFigure_iface; return S_OK; }
    return E_NOINTERFACE;
}
static const struct xaml_vtable_hooks pf_hooks =
{ &xaml_dependency_object_hooks, pf_qi_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };

DEFINE_XAML_IINSPECTABLE( pf, IPathFigure, struct xaml_path_figure, &impl->obj )
static HRESULT WINAPI pf_get_StartPoint( IPathFigure *i, Point *v ) { *v = impl_from_IPathFigure( i )->start_point; return S_OK; }
static HRESULT WINAPI pf_put_StartPoint( IPathFigure *i, Point v ) { impl_from_IPathFigure( i )->start_point = v; return S_OK; }
static HRESULT WINAPI pf_get_IsClosed( IPathFigure *i, boolean *v ) { *v = impl_from_IPathFigure( i )->is_closed; return S_OK; }
static HRESULT WINAPI pf_put_IsClosed( IPathFigure *i, boolean v ) { impl_from_IPathFigure( i )->is_closed = v; return S_OK; }
static HRESULT WINAPI pf_get_IsFilled( IPathFigure *i, boolean *v ) { *v = impl_from_IPathFigure( i )->is_filled; return S_OK; }
static HRESULT WINAPI pf_put_IsFilled( IPathFigure *i, boolean v ) { impl_from_IPathFigure( i )->is_filled = v; return S_OK; }
static const IPathFigureVtbl pf_vtbl =
{
    pf_QueryInterface, pf_AddRef, pf_Release, pf_GetIids, pf_GetRuntimeClassName, pf_GetTrustLevel,
    pf_get_StartPoint, pf_put_StartPoint, pf_get_IsClosed, pf_put_IsClosed, pf_get_IsFilled, pf_put_IsFilled
};

static HRESULT WINAPI simple_af_QI( IActivationFactory *i, REFIID r, void **o )
{
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = i; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}

static HRESULT WINAPI pf_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_path_figure *f = calloc( 1, sizeof(*f) );
    if (!f) return E_OUTOFMEMORY;
    xaml_object_init( &f->obj, XAML_CLASS_PATH_FIGURE, RuntimeClass_Windows_UI_Xaml_Media_PathFigure, &pf_hooks, NULL );
    f->IPathFigure_iface.lpVtbl = &pf_vtbl;
    f->is_filled = TRUE;
    *out = (IInspectable *)&f->IPathFigure_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pf_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pf_f_Activate };
static IActivationFactory pf_factory = { &pf_f_vtbl };

static HRESULT WINAPI pfcol_f_Activate( IActivationFactory *i, IInspectable **out )
{
    IVector_PathFigure *v = NULL;
    HRESULT hr = pfcol_create( &v );
    *out = (IInspectable *)v;
    return hr;
}
static const IActivationFactoryVtbl pfcol_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pfcol_f_Activate };
static IActivationFactory pfcol_factory = { &pfcol_f_vtbl };

/* Fallback activation for PathSegment / LineSegment / BezierSegment / ArcSegment */
static HRESULT WINAPI pseg_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_object *o = calloc( 1, sizeof(*o) );
    if (!o) return E_OUTOFMEMORY;
    xaml_object_init( o, XAML_CLASS_PATH_SEGMENT, L"Windows.UI.Xaml.Media.PathSegment", &xaml_dependency_object_hooks, NULL );
    *out = (IInspectable *)&o->IDependencyObject_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pseg_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pseg_f_Activate };
static IActivationFactory pseg_factory = { &pseg_f_vtbl };

/* ============================================================================
 * Geometry Hierarchy: Geometry, RectangleGeometry, EllipseGeometry,
 *                     LineGeometry, PathGeometry, GeometryGroup
 * ============================================================================ */
struct xaml_geometry
{
    struct xaml_object obj;
    IGeometry IGeometry_iface;
    IRectangleGeometry IRectangleGeometry_iface;
    IEllipseGeometry IEllipseGeometry_iface;
    ILineGeometry ILineGeometry_iface;
    IPathGeometry IPathGeometry_iface;
    IGeometryGroup IGeometryGroup_iface;

    ITransform *transform;
    Rect rect;
    Point center;
    DOUBLE radius_x;
    DOUBLE radius_y;
    Point start_point;
    Point end_point;
    FillRule fill_rule;
    IVector_PathFigure *figures;
};

static inline struct xaml_geometry *geom_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_geometry, obj ); }

static HRESULT geom_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_geometry *g = geom_from_obj( o );
    if (IsEqualGUID( r, &IID_IGeometry )) { *out = &g->IGeometry_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_RECTANGLE_GEOMETRY && IsEqualGUID( r, &IID_IRectangleGeometry ))
    { *out = &g->IRectangleGeometry_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_ELLIPSE_GEOMETRY && IsEqualGUID( r, &IID_IEllipseGeometry ))
    { *out = &g->IEllipseGeometry_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_LINE_GEOMETRY && IsEqualGUID( r, &IID_ILineGeometry ))
    { *out = &g->ILineGeometry_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_PATH_GEOMETRY && IsEqualGUID( r, &IID_IPathGeometry ))
    { *out = &g->IPathGeometry_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_GEOMETRY_GROUP && IsEqualGUID( r, &IID_IGeometryGroup ))
    { *out = &g->IGeometryGroup_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void geom_destroy_hook( struct xaml_object *o )
{
    struct xaml_geometry *g = geom_from_obj( o );
    if (g->transform) ITransform_Release( g->transform );
    if (g->figures) IVector_PathFigure_Release( g->figures );
}

static HRESULT geom_add_child_hook( struct xaml_object *o, IInspectable *child )
{
    struct xaml_geometry *g = geom_from_obj( o );
    if (o->class_id == XAML_CLASS_PATH_GEOMETRY && child)
    {
        IPathFigure *pf = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( child, &IID_IPathFigure, (void **)&pf )))
        {
            HRESULT hr;
            if (!g->figures) pfcol_create( &g->figures );
            hr = g->figures ? IVector_PathFigure_Append( g->figures, pf ) : E_OUTOFMEMORY;
            IPathFigure_Release( pf );
            return hr;
        }
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks geom_hooks =
{ &xaml_dependency_object_hooks, geom_qi_hook, geom_destroy_hook, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, geom_add_child_hook, NULL };

DEFINE_XAML_IINSPECTABLE( geom, IGeometry, struct xaml_geometry, &impl->obj )
static HRESULT WINAPI geom_get_Transform( IGeometry *i, ITransform **v )
{
    struct xaml_geometry *g = impl_from_IGeometry( i );
    *v = g->transform;
    if (*v) ITransform_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI geom_put_Transform( IGeometry *i, ITransform *v )
{
    struct xaml_geometry *g = impl_from_IGeometry( i );
    if (g->transform) ITransform_Release( g->transform );
    g->transform = v;
    if (v) ITransform_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI geom_get_Bounds( IGeometry *i, Rect *v )
{
    struct xaml_geometry *g = impl_from_IGeometry( i );
    Rect rc = { 0, 0, 0, 0 };
    if (g->obj.class_id == XAML_CLASS_RECTANGLE_GEOMETRY)
    {
        rc = g->rect;
    }
    else if (g->obj.class_id == XAML_CLASS_ELLIPSE_GEOMETRY)
    {
        rc.X = (FLOAT)(g->center.X - g->radius_x);
        rc.Y = (FLOAT)(g->center.Y - g->radius_y);
        rc.Width = (FLOAT)(g->radius_x * 2.0);
        rc.Height = (FLOAT)(g->radius_y * 2.0);
    }
    else if (g->obj.class_id == XAML_CLASS_LINE_GEOMETRY)
    {
        FLOAT min_x = g->start_point.X < g->end_point.X ? g->start_point.X : g->end_point.X;
        FLOAT min_y = g->start_point.Y < g->end_point.Y ? g->start_point.Y : g->end_point.Y;
        FLOAT max_x = g->start_point.X > g->end_point.X ? g->start_point.X : g->end_point.X;
        FLOAT max_y = g->start_point.Y > g->end_point.Y ? g->start_point.Y : g->end_point.Y;
        rc.X = min_x; rc.Y = min_y; rc.Width = max_x - min_x; rc.Height = max_y - min_y;
    }
    if (g->transform)
    {
        IGeneralTransform *gt = NULL;
        if (SUCCEEDED(ITransform_QueryInterface( g->transform, &IID_IGeneralTransform, (void **)&gt )))
        {
            IGeneralTransform_TransformBounds( gt, rc, &rc );
            IGeneralTransform_Release( gt );
        }
    }
    *v = rc;
    return S_OK;
}
static const IGeometryVtbl geom_vtbl =
{ geom_QueryInterface, geom_AddRef, geom_Release, geom_GetIids, geom_GetRuntimeClassName, geom_GetTrustLevel, geom_get_Transform, geom_put_Transform, geom_get_Bounds };

DEFINE_XAML_IINSPECTABLE( rgeom, IRectangleGeometry, struct xaml_geometry, &impl->obj )
static HRESULT WINAPI rgeom_get_Rect( IRectangleGeometry *i, Rect *v ) { *v = impl_from_IRectangleGeometry( i )->rect; return S_OK; }
static HRESULT WINAPI rgeom_put_Rect( IRectangleGeometry *i, Rect v ) { impl_from_IRectangleGeometry( i )->rect = v; return S_OK; }
static const IRectangleGeometryVtbl rgeom_vtbl =
{ rgeom_QueryInterface, rgeom_AddRef, rgeom_Release, rgeom_GetIids, rgeom_GetRuntimeClassName, rgeom_GetTrustLevel, rgeom_get_Rect, rgeom_put_Rect };

DEFINE_XAML_IINSPECTABLE( egeom, IEllipseGeometry, struct xaml_geometry, &impl->obj )
static HRESULT WINAPI egeom_get_Center( IEllipseGeometry *i, Point *v ) { *v = impl_from_IEllipseGeometry( i )->center; return S_OK; }
static HRESULT WINAPI egeom_put_Center( IEllipseGeometry *i, Point v ) { impl_from_IEllipseGeometry( i )->center = v; return S_OK; }
static HRESULT WINAPI egeom_get_RX( IEllipseGeometry *i, DOUBLE *v ) { *v = impl_from_IEllipseGeometry( i )->radius_x; return S_OK; }
static HRESULT WINAPI egeom_put_RX( IEllipseGeometry *i, DOUBLE v ) { impl_from_IEllipseGeometry( i )->radius_x = v; return S_OK; }
static HRESULT WINAPI egeom_get_RY( IEllipseGeometry *i, DOUBLE *v ) { *v = impl_from_IEllipseGeometry( i )->radius_y; return S_OK; }
static HRESULT WINAPI egeom_put_RY( IEllipseGeometry *i, DOUBLE v ) { impl_from_IEllipseGeometry( i )->radius_y = v; return S_OK; }
static const IEllipseGeometryVtbl egeom_vtbl =
{ egeom_QueryInterface, egeom_AddRef, egeom_Release, egeom_GetIids, egeom_GetRuntimeClassName, egeom_GetTrustLevel, egeom_get_Center, egeom_put_Center, egeom_get_RX, egeom_put_RX, egeom_get_RY, egeom_put_RY };

DEFINE_XAML_IINSPECTABLE( lgeom, ILineGeometry, struct xaml_geometry, &impl->obj )
static HRESULT WINAPI lgeom_get_Start( ILineGeometry *i, Point *v ) { *v = impl_from_ILineGeometry( i )->start_point; return S_OK; }
static HRESULT WINAPI lgeom_put_Start( ILineGeometry *i, Point v ) { impl_from_ILineGeometry( i )->start_point = v; return S_OK; }
static HRESULT WINAPI lgeom_get_End( ILineGeometry *i, Point *v ) { *v = impl_from_ILineGeometry( i )->end_point; return S_OK; }
static HRESULT WINAPI lgeom_put_End( ILineGeometry *i, Point v ) { impl_from_ILineGeometry( i )->end_point = v; return S_OK; }
static const ILineGeometryVtbl lgeom_vtbl =
{ lgeom_QueryInterface, lgeom_AddRef, lgeom_Release, lgeom_GetIids, lgeom_GetRuntimeClassName, lgeom_GetTrustLevel, lgeom_get_Start, lgeom_put_Start, lgeom_get_End, lgeom_put_End };

DEFINE_XAML_IINSPECTABLE( pgeom, IPathGeometry, struct xaml_geometry, &impl->obj )
static HRESULT WINAPI pgeom_get_FillRule( IPathGeometry *i, FillRule *v ) { *v = impl_from_IPathGeometry( i )->fill_rule; return S_OK; }
static HRESULT WINAPI pgeom_put_FillRule( IPathGeometry *i, FillRule v ) { impl_from_IPathGeometry( i )->fill_rule = v; return S_OK; }
static HRESULT WINAPI pgeom_get_Figures( IPathGeometry *i, IVector_PathFigure **v )
{
    struct xaml_geometry *g = impl_from_IPathGeometry( i );
    if (!g->figures) pfcol_create( &g->figures );
    *v = g->figures;
    if (*v) IVector_PathFigure_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI pgeom_put_Figures( IPathGeometry *i, IVector_PathFigure *v )
{
    struct xaml_geometry *g = impl_from_IPathGeometry( i );
    if (g->figures) IVector_PathFigure_Release( g->figures );
    g->figures = v;
    if (v) IVector_PathFigure_AddRef( v );
    return S_OK;
}
static const IPathGeometryVtbl pgeom_vtbl =
{ pgeom_QueryInterface, pgeom_AddRef, pgeom_Release, pgeom_GetIids, pgeom_GetRuntimeClassName, pgeom_GetTrustLevel, pgeom_get_FillRule, pgeom_put_FillRule, pgeom_get_Figures, pgeom_put_Figures };

DEFINE_XAML_IINSPECTABLE( ggrp, IGeometryGroup, struct xaml_geometry, &impl->obj )
static HRESULT WINAPI ggrp_get_FillRule( IGeometryGroup *i, FillRule *v ) { *v = impl_from_IGeometryGroup( i )->fill_rule; return S_OK; }
static HRESULT WINAPI ggrp_put_FillRule( IGeometryGroup *i, FillRule v ) { impl_from_IGeometryGroup( i )->fill_rule = v; return S_OK; }
static const IGeometryGroupVtbl ggrp_vtbl =
{ ggrp_QueryInterface, ggrp_AddRef, ggrp_Release, ggrp_GetIids, ggrp_GetRuntimeClassName, ggrp_GetTrustLevel, ggrp_get_FillRule, ggrp_put_FillRule };

static struct xaml_geometry *geom_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_geometry *g = calloc( 1, sizeof(*g) );
    if (!g) return NULL;
    xaml_object_init( &g->obj, cid, rclass, &geom_hooks, outer );
    g->IGeometry_iface.lpVtbl = &geom_vtbl;
    g->IRectangleGeometry_iface.lpVtbl = &rgeom_vtbl;
    g->IEllipseGeometry_iface.lpVtbl = &egeom_vtbl;
    g->ILineGeometry_iface.lpVtbl = &lgeom_vtbl;
    g->IPathGeometry_iface.lpVtbl = &pgeom_vtbl;
    g->IGeometryGroup_iface.lpVtbl = &ggrp_vtbl;
    return g;
}

/* Geometry Factories */
struct geom_factory { IActivationFactory IActivationFactory_iface; IGeometryFactory IGeometryFactory_iface; IGeometryStatics IGeometryStatics_iface; };
static inline struct geom_factory *geomf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct geom_factory, IActivationFactory_iface ); }
static HRESULT WINAPI geomf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct geom_factory *f = geomf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGeometryFactory )) { *o = &f->IGeometryFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IGeometryStatics )) { *o = &f->IGeometryStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl geomf_vtbl =
{ geomf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( geomf_cf, IGeometryFactory, struct geom_factory, IActivationFactory_iface )
static const IGeometryFactoryVtbl geomf_cf_vtbl = { geomf_cf_QueryInterface, geomf_cf_AddRef, geomf_cf_Release, geomf_cf_GetIids, geomf_cf_GetRuntimeClassName, geomf_cf_GetTrustLevel };
DEFINE_IINSPECTABLE( geomf_st, IGeometryStatics, struct geom_factory, IActivationFactory_iface )
static HRESULT WINAPI geomf_st_Empty( IGeometryStatics *i, IGeometry **v )
{
    struct xaml_geometry *g = geom_alloc( XAML_CLASS_GEOMETRY, RuntimeClass_Windows_UI_Xaml_Media_Geometry, NULL );
    if (!g) return E_OUTOFMEMORY;
    *v = &g->IGeometry_iface;
    return S_OK;
}
static HRESULT WINAPI geomf_st_Tol( IGeometryStatics *i, DOUBLE *v ) { *v = 0.25; return S_OK; }
static HRESULT WINAPI geomf_st_Transform( IGeometryStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_geom_transform, v ); }
static const IGeometryStaticsVtbl geomf_st_vtbl =
{ geomf_st_QueryInterface, geomf_st_AddRef, geomf_st_Release, geomf_st_GetIids, geomf_st_GetRuntimeClassName, geomf_st_GetTrustLevel, geomf_st_Empty, geomf_st_Tol, geomf_st_Transform };
static struct geom_factory geom_factory_inst = { { &geomf_vtbl }, { &geomf_cf_vtbl }, { &geomf_st_vtbl } };

struct rgeom_factory { IActivationFactory IActivationFactory_iface; IRectangleGeometryStatics IRectangleGeometryStatics_iface; };
static inline struct rgeom_factory *rgeomf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rgeom_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rgeomf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rgeom_factory *f = rgeomf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRectangleGeometryStatics )) { *o = &f->IRectangleGeometryStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI rgeomf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_geometry *g = geom_alloc( XAML_CLASS_RECTANGLE_GEOMETRY, RuntimeClass_Windows_UI_Xaml_Media_RectangleGeometry, NULL );
    if (!g) return E_OUTOFMEMORY;
    *out = (IInspectable *)&g->IRectangleGeometry_iface;
    return S_OK;
}
static const IActivationFactoryVtbl rgeomf_vtbl =
{ rgeomf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rgeomf_Activate };
DEFINE_IINSPECTABLE( rgeomf_st, IRectangleGeometryStatics, struct rgeom_factory, IActivationFactory_iface )
static HRESULT WINAPI rgeomf_st_Rect( IRectangleGeometryStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_rectgeom_rect, v ); }
static const IRectangleGeometryStaticsVtbl rgeomf_st_vtbl =
{ rgeomf_st_QueryInterface, rgeomf_st_AddRef, rgeomf_st_Release, rgeomf_st_GetIids, rgeomf_st_GetRuntimeClassName, rgeomf_st_GetTrustLevel, rgeomf_st_Rect };
static struct rgeom_factory rgeom_factory_inst = { { &rgeomf_vtbl }, { &rgeomf_st_vtbl } };

struct pgeom_factory { IActivationFactory IActivationFactory_iface; IPathGeometryStatics IPathGeometryStatics_iface; };
static inline struct pgeom_factory *pgeomf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pgeom_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pgeomf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct pgeom_factory *f = pgeomf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPathGeometryStatics )) { *o = &f->IPathGeometryStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI pgeomf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_geometry *g = geom_alloc( XAML_CLASS_PATH_GEOMETRY, RuntimeClass_Windows_UI_Xaml_Media_PathGeometry, NULL );
    if (!g) return E_OUTOFMEMORY;
    *out = (IInspectable *)&g->IPathGeometry_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pgeomf_vtbl =
{ pgeomf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pgeomf_Activate };
DEFINE_IINSPECTABLE( pgeomf_st, IPathGeometryStatics, struct pgeom_factory, IActivationFactory_iface )
static HRESULT WINAPI pgeomf_st_FR( IPathGeometryStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_pathgeom_fill_rule, v ); }
static HRESULT WINAPI pgeomf_st_Fig( IPathGeometryStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_pathgeom_figures, v ); }
static const IPathGeometryStaticsVtbl pgeomf_st_vtbl =
{ pgeomf_st_QueryInterface, pgeomf_st_AddRef, pgeomf_st_Release, pgeomf_st_GetIids, pgeomf_st_GetRuntimeClassName, pgeomf_st_GetTrustLevel, pgeomf_st_FR, pgeomf_st_Fig };
static struct pgeom_factory pgeom_factory_inst = { { &pgeomf_vtbl }, { &pgeomf_st_vtbl } };

static HRESULT WINAPI egeom_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_geometry *g = geom_alloc( XAML_CLASS_ELLIPSE_GEOMETRY, RuntimeClass_Windows_UI_Xaml_Media_EllipseGeometry, NULL );
    if (!g) return E_OUTOFMEMORY;
    *out = (IInspectable *)&g->IEllipseGeometry_iface;
    return S_OK;
}
static const IActivationFactoryVtbl egeom_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, egeom_f_Activate };
static IActivationFactory egeom_factory = { &egeom_f_vtbl };

static HRESULT WINAPI lgeom_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_geometry *g = geom_alloc( XAML_CLASS_LINE_GEOMETRY, RuntimeClass_Windows_UI_Xaml_Media_LineGeometry, NULL );
    if (!g) return E_OUTOFMEMORY;
    *out = (IInspectable *)&g->ILineGeometry_iface;
    return S_OK;
}
static const IActivationFactoryVtbl lgeom_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, lgeom_f_Activate };
static IActivationFactory lgeom_factory = { &lgeom_f_vtbl };

static HRESULT WINAPI ggrp_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_geometry *g = geom_alloc( XAML_CLASS_GEOMETRY_GROUP, RuntimeClass_Windows_UI_Xaml_Media_GeometryGroup, NULL );
    if (!g) return E_OUTOFMEMORY;
    *out = (IInspectable *)&g->IGeometryGroup_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ggrp_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ggrp_f_Activate };
static IActivationFactory ggrp_factory = { &ggrp_f_vtbl };

/* ============================================================================
 * Shape Hierarchy (Inherits FrameworkElement):
 * Shape, Rectangle, Ellipse, Line, Path, Polygon, Polyline
 * ============================================================================ */
struct xaml_shape
{
    struct xaml_frameworkelement fe;
    IShape IShape_iface;
    IShape2 IShape2_iface;
    IRectangle IRectangle_iface;
    IEllipse IEllipse_iface;
    ILine ILine_iface;
    IPath IPath_iface;
    IPolygon IPolygon_iface;
    IPolyline IPolyline_iface;

    IBrush *fill;
    IBrush *stroke;
    DOUBLE stroke_miter_limit;
    DOUBLE stroke_thickness;
    PenLineCap stroke_start_cap;
    PenLineCap stroke_end_cap;
    PenLineJoin stroke_line_join;
    DOUBLE stroke_dash_offset;
    PenLineCap stroke_dash_cap;
    IVector_DOUBLE *stroke_dash_array;
    Stretch stretch;

    /* Rectangle */
    DOUBLE radius_x;
    DOUBLE radius_y;

    /* Line */
    DOUBLE x1, y1, x2, y2;

    /* Path */
    IGeometry *data;

    /* Polygon / Polyline */
    FillRule fill_rule;
};

static inline struct xaml_shape *shape_from_obj( struct xaml_object *o )
{ return CONTAINING_RECORD( o, struct xaml_shape, fe.ui.obj ); }
static inline struct xaml_shape *shape_from_uie( struct xaml_uielement *u )
{ return CONTAINING_RECORD( u, struct xaml_shape, fe.ui ); }

static HRESULT shape_qi_hook( struct xaml_object *o, REFIID r, void **out )
{
    struct xaml_shape *s = shape_from_obj( o );
    if (IsEqualGUID( r, &IID_IShape )) { *out = &s->IShape_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IShape2 )) { *out = &s->IShape2_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_RECTANGLE && IsEqualGUID( r, &IID_IRectangle ))
    { *out = &s->IRectangle_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_ELLIPSE && IsEqualGUID( r, &IID_IEllipse ))
    { *out = &s->IEllipse_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_LINE && IsEqualGUID( r, &IID_ILine ))
    { *out = &s->ILine_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_PATH && IsEqualGUID( r, &IID_IPath ))
    { *out = &s->IPath_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_POLYGON && IsEqualGUID( r, &IID_IPolygon ))
    { *out = &s->IPolygon_iface; return S_OK; }
    if (o->class_id == XAML_CLASS_POLYLINE && IsEqualGUID( r, &IID_IPolyline ))
    { *out = &s->IPolyline_iface; return S_OK; }
    return E_NOINTERFACE;
}

static void shape_destroy_hook( struct xaml_object *o )
{
    struct xaml_shape *s = shape_from_obj( o );
    if (s->fill) IBrush_Release( s->fill );
    if (s->stroke) IBrush_Release( s->stroke );
    if (s->stroke_dash_array) IVector_DOUBLE_Release( s->stroke_dash_array );
    if (s->data) IGeometry_Release( s->data );
}

static HRESULT shape_measure_hook( struct xaml_uielement *elem, Size available_size, Size *desired_size )
{
    struct xaml_shape *s = shape_from_uie( elem );
    FLOAT w = 0.0f, h = 0.0f;
    if (elem->obj.class_id == XAML_CLASS_LINE)
    {
        w = (FLOAT)(s->x1 > s->x2 ? s->x1 : s->x2);
        h = (FLOAT)(s->y1 > s->y2 ? s->y1 : s->y2);
        if (w < 0.0f) w = 0.0f;
        if (h < 0.0f) h = 0.0f;
    }
    else if (elem->obj.class_id == XAML_CLASS_PATH && s->data)
    {
        Rect b = { 0, 0, 0, 0 };
        IGeometry_get_Bounds( s->data, &b );
        w = b.X + b.Width;
        h = b.Y + b.Height;
        if (w < 0.0f) w = 0.0f;
        if (h < 0.0f) h = 0.0f;
    }
    if (!isnan( s->fe.width )) w = (FLOAT)s->fe.width;
    if (!isnan( s->fe.height )) h = (FLOAT)s->fe.height;
    if (w < (FLOAT)s->fe.min_width) w = (FLOAT)s->fe.min_width;
    if (h < (FLOAT)s->fe.min_height) h = (FLOAT)s->fe.min_height;
    desired_size->Width = w;
    desired_size->Height = h;
    return S_OK;
}

static HRESULT shape_set_prop_hook( struct xaml_object *o, const WCHAR *name, IInspectable *val )
{
    struct xaml_shape *s = shape_from_obj( o );
    DOUBLE d;
    if (!wcscmp( name, L"Fill" ))
    {
        IBrush *b = NULL;
        Color c;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IBrush, (void **)&b )))
        {
            IShape_put_Fill( &s->IShape_iface, b );
            IBrush_Release( b );
            return S_OK;
        }
        if (val && SUCCEEDED(xaml_unbox_color( val, &c )))
        {
            ISolidColorBrush *scb = NULL;
            if (SUCCEEDED(xaml_media_create_solid_color_brush( c, &scb )))
            {
                if (SUCCEEDED(ISolidColorBrush_QueryInterface( scb, &IID_IBrush, (void **)&b )))
                {
                    IShape_put_Fill( &s->IShape_iface, b );
                    IBrush_Release( b );
                }
                ISolidColorBrush_Release( scb );
                return S_OK;
            }
        }
    }
    if (!wcscmp( name, L"Stroke" ))
    {
        IBrush *b = NULL;
        Color c;
        if (val && SUCCEEDED(IInspectable_QueryInterface( val, &IID_IBrush, (void **)&b )))
        {
            IShape_put_Stroke( &s->IShape_iface, b );
            IBrush_Release( b );
            return S_OK;
        }
        if (val && SUCCEEDED(xaml_unbox_color( val, &c )))
        {
            ISolidColorBrush *scb = NULL;
            if (SUCCEEDED(xaml_media_create_solid_color_brush( c, &scb )))
            {
                if (SUCCEEDED(ISolidColorBrush_QueryInterface( scb, &IID_IBrush, (void **)&b )))
                {
                    IShape_put_Stroke( &s->IShape_iface, b );
                    IBrush_Release( b );
                }
                ISolidColorBrush_Release( scb );
                return S_OK;
            }
        }
    }
    if (!wcscmp( name, L"StrokeThickness" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->stroke_thickness = d; return S_OK; }
    if (!wcscmp( name, L"RadiusX" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->radius_x = d; return S_OK; }
    if (!wcscmp( name, L"RadiusY" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->radius_y = d; return S_OK; }
    if (!wcscmp( name, L"X1" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->x1 = d; return S_OK; }
    if (!wcscmp( name, L"Y1" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->y1 = d; return S_OK; }
    if (!wcscmp( name, L"X2" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->x2 = d; return S_OK; }
    if (!wcscmp( name, L"Y2" ) && SUCCEEDED(xaml_unbox_double( val, &d ))) { s->y2 = d; return S_OK; }
    if (!wcscmp( name, L"Data" ) && o->class_id == XAML_CLASS_PATH && val)
    {
        IGeometry *g = NULL;
        if (SUCCEEDED(IInspectable_QueryInterface( val, &IID_IGeometry, (void **)&g )))
        {
            IPath_put_Data( &s->IPath_iface, g );
            IGeometry_Release( g );
            return S_OK;
        }
    }
    return E_NOTIMPL;
}

static const struct xaml_vtable_hooks shape_hooks =
{
    &xaml_frameworkelement_hooks,
    shape_qi_hook,
    shape_destroy_hook,
    shape_measure_hook,
    NULL, NULL, NULL, NULL, NULL,
    shape_set_prop_hook,
    NULL, NULL, NULL
};

DEFINE_XAML_IINSPECTABLE( shp, IShape, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI shp_get_Fill( IShape *i, IBrush **v )
{ struct xaml_shape *s = impl_from_IShape( i ); *v = s->fill; if (*v) IBrush_AddRef( *v ); return S_OK; }
static HRESULT WINAPI shp_put_Fill( IShape *i, IBrush *v )
{
    struct xaml_shape *s = impl_from_IShape( i );
    if (s->fill) IBrush_Release( s->fill );
    s->fill = v;
    if (v) IBrush_AddRef( v );
    xaml_uielement_invalidate_visual( &s->fe.ui );
    return S_OK;
}
static HRESULT WINAPI shp_get_Stroke( IShape *i, IBrush **v )
{ struct xaml_shape *s = impl_from_IShape( i ); *v = s->stroke; if (*v) IBrush_AddRef( *v ); return S_OK; }
static HRESULT WINAPI shp_put_Stroke( IShape *i, IBrush *v )
{
    struct xaml_shape *s = impl_from_IShape( i );
    if (s->stroke) IBrush_Release( s->stroke );
    s->stroke = v;
    if (v) IBrush_AddRef( v );
    xaml_uielement_invalidate_visual( &s->fe.ui );
    return S_OK;
}
static HRESULT WINAPI shp_get_Miter( IShape *i, DOUBLE *v ) { *v = impl_from_IShape( i )->stroke_miter_limit; return S_OK; }
static HRESULT WINAPI shp_put_Miter( IShape *i, DOUBLE v ) { impl_from_IShape( i )->stroke_miter_limit = v; return S_OK; }
static HRESULT WINAPI shp_get_Thick( IShape *i, DOUBLE *v ) { *v = impl_from_IShape( i )->stroke_thickness; return S_OK; }
static HRESULT WINAPI shp_put_Thick( IShape *i, DOUBLE v )
{
    struct xaml_shape *s = impl_from_IShape( i );
    s->stroke_thickness = v;
    xaml_uielement_invalidate_visual( &s->fe.ui );
    return S_OK;
}
static HRESULT WINAPI shp_get_StartCap( IShape *i, PenLineCap *v ) { *v = impl_from_IShape( i )->stroke_start_cap; return S_OK; }
static HRESULT WINAPI shp_put_StartCap( IShape *i, PenLineCap v ) { impl_from_IShape( i )->stroke_start_cap = v; return S_OK; }
static HRESULT WINAPI shp_get_EndCap( IShape *i, PenLineCap *v ) { *v = impl_from_IShape( i )->stroke_end_cap; return S_OK; }
static HRESULT WINAPI shp_put_EndCap( IShape *i, PenLineCap v ) { impl_from_IShape( i )->stroke_end_cap = v; return S_OK; }
static HRESULT WINAPI shp_get_Join( IShape *i, PenLineJoin *v ) { *v = impl_from_IShape( i )->stroke_line_join; return S_OK; }
static HRESULT WINAPI shp_put_Join( IShape *i, PenLineJoin v ) { impl_from_IShape( i )->stroke_line_join = v; return S_OK; }
static HRESULT WINAPI shp_get_DashOff( IShape *i, DOUBLE *v ) { *v = impl_from_IShape( i )->stroke_dash_offset; return S_OK; }
static HRESULT WINAPI shp_put_DashOff( IShape *i, DOUBLE v ) { impl_from_IShape( i )->stroke_dash_offset = v; return S_OK; }
static HRESULT WINAPI shp_get_DashCap( IShape *i, PenLineCap *v ) { *v = impl_from_IShape( i )->stroke_dash_cap; return S_OK; }
static HRESULT WINAPI shp_put_DashCap( IShape *i, PenLineCap v ) { impl_from_IShape( i )->stroke_dash_cap = v; return S_OK; }
static HRESULT WINAPI shp_get_DashArr( IShape *i, IVector_DOUBLE **v )
{
    struct xaml_shape *s = impl_from_IShape( i );
    if (!s->stroke_dash_array) xaml_media_create_double_collection( &s->stroke_dash_array );
    *v = s->stroke_dash_array;
    if (*v) IVector_DOUBLE_AddRef( *v );
    return S_OK;
}
static HRESULT WINAPI shp_put_DashArr( IShape *i, IVector_DOUBLE *v )
{
    struct xaml_shape *s = impl_from_IShape( i );
    if (s->stroke_dash_array) IVector_DOUBLE_Release( s->stroke_dash_array );
    s->stroke_dash_array = v;
    if (v) IVector_DOUBLE_AddRef( v );
    return S_OK;
}
static HRESULT WINAPI shp_get_Stretch( IShape *i, Stretch *v ) { *v = impl_from_IShape( i )->stretch; return S_OK; }
static HRESULT WINAPI shp_put_Stretch( IShape *i, Stretch v )
{
    struct xaml_shape *s = impl_from_IShape( i );
    s->stretch = v;
    xaml_uielement_invalidate_measure( &s->fe.ui );
    return S_OK;
}
static HRESULT WINAPI shp_get_GeomXform( IShape *i, ITransform **v )
{
    Matrix m = { 1, 0, 0, 1, 0, 0 };
    IMatrixTransform *mt = NULL;
    HRESULT hr = xaml_media_create_matrix_transform( m, &mt );
    if (FAILED(hr)) return hr;
    hr = IMatrixTransform_QueryInterface( mt, &IID_ITransform, (void **)v );
    IMatrixTransform_Release( mt );
    return hr;
}
static const IShapeVtbl shp_vtbl =
{
    shp_QueryInterface, shp_AddRef, shp_Release, shp_GetIids, shp_GetRuntimeClassName, shp_GetTrustLevel,
    shp_get_Fill, shp_put_Fill, shp_get_Stroke, shp_put_Stroke,
    shp_get_Miter, shp_put_Miter, shp_get_Thick, shp_put_Thick,
    shp_get_StartCap, shp_put_StartCap, shp_get_EndCap, shp_put_EndCap,
    shp_get_Join, shp_put_Join, shp_get_DashOff, shp_put_DashOff,
    shp_get_DashCap, shp_put_DashCap, shp_get_DashArr, shp_put_DashArr,
    shp_get_Stretch, shp_put_Stretch, shp_get_GeomXform
};

DEFINE_XAML_IINSPECTABLE( shp2, IShape2, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI shp2_GetAlphaMask( IShape2 *i, ICompositionBrush **res ) { *res = NULL; return S_OK; }
static const IShape2Vtbl shp2_vtbl =
{ shp2_QueryInterface, shp2_AddRef, shp2_Release, shp2_GetIids, shp2_GetRuntimeClassName, shp2_GetTrustLevel, shp2_GetAlphaMask };

DEFINE_XAML_IINSPECTABLE( rct, IRectangle, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI rct_get_RX( IRectangle *i, DOUBLE *v ) { *v = impl_from_IRectangle( i )->radius_x; return S_OK; }
static HRESULT WINAPI rct_put_RX( IRectangle *i, DOUBLE v ) { impl_from_IRectangle( i )->radius_x = v; return S_OK; }
static HRESULT WINAPI rct_get_RY( IRectangle *i, DOUBLE *v ) { *v = impl_from_IRectangle( i )->radius_y; return S_OK; }
static HRESULT WINAPI rct_put_RY( IRectangle *i, DOUBLE v ) { impl_from_IRectangle( i )->radius_y = v; return S_OK; }
static const IRectangleVtbl rct_vtbl =
{ rct_QueryInterface, rct_AddRef, rct_Release, rct_GetIids, rct_GetRuntimeClassName, rct_GetTrustLevel, rct_get_RX, rct_put_RX, rct_get_RY, rct_put_RY };

DEFINE_XAML_IINSPECTABLE( ell, IEllipse, struct xaml_shape, &impl->fe.ui.obj )
static const IEllipseVtbl ell_vtbl = { ell_QueryInterface, ell_AddRef, ell_Release, ell_GetIids, ell_GetRuntimeClassName, ell_GetTrustLevel };

DEFINE_XAML_IINSPECTABLE( lin, ILine, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI lin_get_X1( ILine *i, DOUBLE *v ) { *v = impl_from_ILine( i )->x1; return S_OK; }
static HRESULT WINAPI lin_put_X1( ILine *i, DOUBLE v ) { impl_from_ILine( i )->x1 = v; return S_OK; }
static HRESULT WINAPI lin_get_Y1( ILine *i, DOUBLE *v ) { *v = impl_from_ILine( i )->y1; return S_OK; }
static HRESULT WINAPI lin_put_Y1( ILine *i, DOUBLE v ) { impl_from_ILine( i )->y1 = v; return S_OK; }
static HRESULT WINAPI lin_get_X2( ILine *i, DOUBLE *v ) { *v = impl_from_ILine( i )->x2; return S_OK; }
static HRESULT WINAPI lin_put_X2( ILine *i, DOUBLE v ) { impl_from_ILine( i )->x2 = v; return S_OK; }
static HRESULT WINAPI lin_get_Y2( ILine *i, DOUBLE *v ) { *v = impl_from_ILine( i )->y2; return S_OK; }
static HRESULT WINAPI lin_put_Y2( ILine *i, DOUBLE v ) { impl_from_ILine( i )->y2 = v; return S_OK; }
static const ILineVtbl lin_vtbl =
{ lin_QueryInterface, lin_AddRef, lin_Release, lin_GetIids, lin_GetRuntimeClassName, lin_GetTrustLevel, lin_get_X1, lin_put_X1, lin_get_Y1, lin_put_Y1, lin_get_X2, lin_put_X2, lin_get_Y2, lin_put_Y2 };

DEFINE_XAML_IINSPECTABLE( pth, IPath, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI pth_get_Data( IPath *i, IGeometry **v )
{ struct xaml_shape *s = impl_from_IPath( i ); *v = s->data; if (*v) IGeometry_AddRef( *v ); return S_OK; }
static HRESULT WINAPI pth_put_Data( IPath *i, IGeometry *v )
{
    struct xaml_shape *s = impl_from_IPath( i );
    if (s->data) IGeometry_Release( s->data );
    s->data = v;
    if (v) IGeometry_AddRef( v );
    xaml_uielement_invalidate_measure( &s->fe.ui );
    return S_OK;
}
static const IPathVtbl pth_vtbl =
{ pth_QueryInterface, pth_AddRef, pth_Release, pth_GetIids, pth_GetRuntimeClassName, pth_GetTrustLevel, pth_get_Data, pth_put_Data };

DEFINE_XAML_IINSPECTABLE( pgon, IPolygon, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI pgon_get_FR( IPolygon *i, FillRule *v ) { *v = impl_from_IPolygon( i )->fill_rule; return S_OK; }
static HRESULT WINAPI pgon_put_FR( IPolygon *i, FillRule v ) { impl_from_IPolygon( i )->fill_rule = v; return S_OK; }
static const IPolygonVtbl pgon_vtbl =
{ pgon_QueryInterface, pgon_AddRef, pgon_Release, pgon_GetIids, pgon_GetRuntimeClassName, pgon_GetTrustLevel, pgon_get_FR, pgon_put_FR };

DEFINE_XAML_IINSPECTABLE( plin, IPolyline, struct xaml_shape, &impl->fe.ui.obj )
static HRESULT WINAPI plin_get_FR( IPolyline *i, FillRule *v ) { *v = impl_from_IPolyline( i )->fill_rule; return S_OK; }
static HRESULT WINAPI plin_put_FR( IPolyline *i, FillRule v ) { impl_from_IPolyline( i )->fill_rule = v; return S_OK; }
static const IPolylineVtbl plin_vtbl =
{ plin_QueryInterface, plin_AddRef, plin_Release, plin_GetIids, plin_GetRuntimeClassName, plin_GetTrustLevel, plin_get_FR, plin_put_FR };

static struct xaml_shape *shape_alloc( enum xaml_class_id cid, const WCHAR *rclass, IInspectable *outer )
{
    struct xaml_shape *s = calloc( 1, sizeof(*s) );
    if (!s) return NULL;
    xaml_frameworkelement_init( &s->fe, cid, rclass, &shape_hooks, outer );
    s->IShape_iface.lpVtbl = &shp_vtbl;
    s->IShape2_iface.lpVtbl = &shp2_vtbl;
    s->IRectangle_iface.lpVtbl = &rct_vtbl;
    s->IEllipse_iface.lpVtbl = &ell_vtbl;
    s->ILine_iface.lpVtbl = &lin_vtbl;
    s->IPath_iface.lpVtbl = &pth_vtbl;
    s->IPolygon_iface.lpVtbl = &pgon_vtbl;
    s->IPolyline_iface.lpVtbl = &plin_vtbl;
    s->stroke_miter_limit = 10.0;
    s->stroke_thickness = 1.0;
    s->stretch = (cid == XAML_CLASS_RECTANGLE || cid == XAML_CLASS_ELLIPSE) ? Stretch_Fill : Stretch_None;
    return s;
}

/* Shape Factories & Statics */
struct shp_factory { IActivationFactory IActivationFactory_iface; IShapeFactory IShapeFactory_iface; IShapeStatics IShapeStatics_iface; };
static inline struct shp_factory *shpf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct shp_factory, IActivationFactory_iface ); }
static HRESULT WINAPI shpf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct shp_factory *f = shpf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IShapeFactory )) { *o = &f->IShapeFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IShapeStatics )) { *o = &f->IShapeStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static const IActivationFactoryVtbl shpf_vtbl =
{ shpf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, xaml_static_factory_ActivateInstance_notimpl };
DEFINE_IINSPECTABLE( shpf_cf, IShapeFactory, struct shp_factory, IActivationFactory_iface )
static HRESULT WINAPI shpf_cf_Create( IShapeFactory *i, IInspectable *outer, IInspectable **inner, IShape **out )
{
    struct xaml_shape *s;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    s = shape_alloc( XAML_CLASS_SHAPE, RuntimeClass_Windows_UI_Xaml_Shapes_Shape, outer );
    if (!s) return E_OUTOFMEMORY;
    if (inner) { *inner = &s->fe.ui.obj.inner_inspectable; *out = &s->IShape_iface; IInspectable_AddRef( s->fe.ui.obj.outer ); }
    else *out = &s->IShape_iface;
    return S_OK;
}
static const IShapeFactoryVtbl shpf_cf_vtbl =
{ shpf_cf_QueryInterface, shpf_cf_AddRef, shpf_cf_Release, shpf_cf_GetIids, shpf_cf_GetRuntimeClassName, shpf_cf_GetTrustLevel, shpf_cf_Create };
DEFINE_IINSPECTABLE( shpf_st, IShapeStatics, struct shp_factory, IActivationFactory_iface )
static HRESULT WINAPI shpf_st_Fill( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_fill, v ); }
static HRESULT WINAPI shpf_st_Stroke( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke, v ); }
static HRESULT WINAPI shpf_st_Miter( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_miter_limit, v ); }
static HRESULT WINAPI shpf_st_Thick( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_thickness, v ); }
static HRESULT WINAPI shpf_st_SCap( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_start_cap, v ); }
static HRESULT WINAPI shpf_st_ECap( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_end_cap, v ); }
static HRESULT WINAPI shpf_st_Join( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_line_join, v ); }
static HRESULT WINAPI shpf_st_DOff( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_dash_offset, v ); }
static HRESULT WINAPI shpf_st_DCap( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_dash_cap, v ); }
static HRESULT WINAPI shpf_st_DArr( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stroke_dash_array, v ); }
static HRESULT WINAPI shpf_st_Str( IShapeStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_shape_stretch, v ); }
static const IShapeStaticsVtbl shpf_st_vtbl =
{
    shpf_st_QueryInterface, shpf_st_AddRef, shpf_st_Release, shpf_st_GetIids, shpf_st_GetRuntimeClassName, shpf_st_GetTrustLevel,
    shpf_st_Fill, shpf_st_Stroke, shpf_st_Miter, shpf_st_Thick, shpf_st_SCap, shpf_st_ECap, shpf_st_Join, shpf_st_DOff, shpf_st_DCap, shpf_st_DArr, shpf_st_Str
};
static struct shp_factory shp_factory_inst = { { &shpf_vtbl }, { &shpf_cf_vtbl }, { &shpf_st_vtbl } };

/* Rectangle */
struct rct_factory { IActivationFactory IActivationFactory_iface; IRectangleStatics IRectangleStatics_iface; };
static inline struct rct_factory *rctf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct rct_factory, IActivationFactory_iface ); }
static HRESULT WINAPI rctf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct rct_factory *f = rctf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IRectangleStatics )) { *o = &f->IRectangleStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI rctf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shape *s = shape_alloc( XAML_CLASS_RECTANGLE, RuntimeClass_Windows_UI_Xaml_Shapes_Rectangle, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = (IInspectable *)&s->IRectangle_iface;
    return S_OK;
}
static const IActivationFactoryVtbl rctf_vtbl =
{ rctf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, rctf_Activate };
DEFINE_IINSPECTABLE( rctf_st, IRectangleStatics, struct rct_factory, IActivationFactory_iface )
static HRESULT WINAPI rctf_st_RX( IRectangleStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_rect_radius_x, v ); }
static HRESULT WINAPI rctf_st_RY( IRectangleStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_rect_radius_y, v ); }
static const IRectangleStaticsVtbl rctf_st_vtbl =
{ rctf_st_QueryInterface, rctf_st_AddRef, rctf_st_Release, rctf_st_GetIids, rctf_st_GetRuntimeClassName, rctf_st_GetTrustLevel, rctf_st_RX, rctf_st_RY };
static struct rct_factory rct_factory_inst = { { &rctf_vtbl }, { &rctf_st_vtbl } };

/* Ellipse */
static HRESULT WINAPI ell_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shape *s = shape_alloc( XAML_CLASS_ELLIPSE, RuntimeClass_Windows_UI_Xaml_Shapes_Ellipse, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = (IInspectable *)&s->IEllipse_iface;
    return S_OK;
}
static const IActivationFactoryVtbl ell_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, ell_f_Activate };
static IActivationFactory ell_factory = { &ell_f_vtbl };

/* Line */
struct lin_factory { IActivationFactory IActivationFactory_iface; ILineStatics ILineStatics_iface; };
static inline struct lin_factory *linf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct lin_factory, IActivationFactory_iface ); }
static HRESULT WINAPI linf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct lin_factory *f = linf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_ILineStatics )) { *o = &f->ILineStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI linf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shape *s = shape_alloc( XAML_CLASS_LINE, RuntimeClass_Windows_UI_Xaml_Shapes_Line, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = (IInspectable *)&s->ILine_iface;
    return S_OK;
}
static const IActivationFactoryVtbl linf_vtbl =
{ linf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, linf_Activate };
DEFINE_IINSPECTABLE( linf_st, ILineStatics, struct lin_factory, IActivationFactory_iface )
static HRESULT WINAPI linf_st_X1( ILineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_line_x1, v ); }
static HRESULT WINAPI linf_st_Y1( ILineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_line_y1, v ); }
static HRESULT WINAPI linf_st_X2( ILineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_line_x2, v ); }
static HRESULT WINAPI linf_st_Y2( ILineStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_line_y2, v ); }
static const ILineStaticsVtbl linf_st_vtbl =
{ linf_st_QueryInterface, linf_st_AddRef, linf_st_Release, linf_st_GetIids, linf_st_GetRuntimeClassName, linf_st_GetTrustLevel, linf_st_X1, linf_st_Y1, linf_st_X2, linf_st_Y2 };
static struct lin_factory lin_factory_inst = { { &linf_vtbl }, { &linf_st_vtbl } };

/* Path (Composable) */
struct pth_factory { IActivationFactory IActivationFactory_iface; IPathFactory IPathFactory_iface; IPathStatics IPathStatics_iface; };
static inline struct pth_factory *pthf_from_af( IActivationFactory *i ) { return CONTAINING_RECORD( i, struct pth_factory, IActivationFactory_iface ); }
static HRESULT WINAPI pthf_QI( IActivationFactory *i, REFIID r, void **o )
{
    struct pth_factory *f = pthf_from_af( i );
    if (!o) return E_POINTER;
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) || IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_IActivationFactory ))
    { *o = &f->IActivationFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPathFactory )) { *o = &f->IPathFactory_iface; return S_OK; }
    if (IsEqualGUID( r, &IID_IPathStatics )) { *o = &f->IPathStatics_iface; return S_OK; }
    *o = NULL; return E_NOINTERFACE;
}
static HRESULT WINAPI pthf_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shape *s = shape_alloc( XAML_CLASS_PATH, RuntimeClass_Windows_UI_Xaml_Shapes_Path, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = (IInspectable *)&s->IPath_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pthf_vtbl =
{ pthf_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pthf_Activate };
DEFINE_IINSPECTABLE( pthf_cf, IPathFactory, struct pth_factory, IActivationFactory_iface )
static HRESULT WINAPI pthf_cf_Create( IPathFactory *i, IInspectable *outer, IInspectable **inner, IPath **out )
{
    struct xaml_shape *s;
    if (!out) return E_POINTER;
    if (inner) *inner = NULL;
    *out = NULL;
    if (outer && !inner) return E_INVALIDARG;
    s = shape_alloc( XAML_CLASS_PATH, RuntimeClass_Windows_UI_Xaml_Shapes_Path, outer );
    if (!s) return E_OUTOFMEMORY;
    if (inner) { *inner = &s->fe.ui.obj.inner_inspectable; *out = &s->IPath_iface; IInspectable_AddRef( s->fe.ui.obj.outer ); }
    else *out = &s->IPath_iface;
    return S_OK;
}
static const IPathFactoryVtbl pthf_cf_vtbl =
{ pthf_cf_QueryInterface, pthf_cf_AddRef, pthf_cf_Release, pthf_cf_GetIids, pthf_cf_GetRuntimeClassName, pthf_cf_GetTrustLevel, pthf_cf_Create };
DEFINE_IINSPECTABLE( pthf_st, IPathStatics, struct pth_factory, IActivationFactory_iface )
static HRESULT WINAPI pthf_st_Data( IPathStatics *i, IDependencyProperty **v ) { return xaml_media_get_dp( dp_path_data, v ); }
static const IPathStaticsVtbl pthf_st_vtbl =
{ pthf_st_QueryInterface, pthf_st_AddRef, pthf_st_Release, pthf_st_GetIids, pthf_st_GetRuntimeClassName, pthf_st_GetTrustLevel, pthf_st_Data };
static struct pth_factory pth_factory_inst = { { &pthf_vtbl }, { &pthf_cf_vtbl }, { &pthf_st_vtbl } };

/* Polygon & Polyline */
static HRESULT WINAPI pgon_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shape *s = shape_alloc( XAML_CLASS_POLYGON, RuntimeClass_Windows_UI_Xaml_Shapes_Polygon, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = (IInspectable *)&s->IPolygon_iface;
    return S_OK;
}
static const IActivationFactoryVtbl pgon_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, pgon_f_Activate };
static IActivationFactory pgon_factory = { &pgon_f_vtbl };

static HRESULT WINAPI plin_f_Activate( IActivationFactory *i, IInspectable **out )
{
    struct xaml_shape *s = shape_alloc( XAML_CLASS_POLYLINE, RuntimeClass_Windows_UI_Xaml_Shapes_Polyline, NULL );
    if (!s) return E_OUTOFMEMORY;
    *out = (IInspectable *)&s->IPolyline_iface;
    return S_OK;
}
static const IActivationFactoryVtbl plin_f_vtbl =
{ simple_af_QI, xaml_static_factory_AddRef, xaml_static_factory_Release, xaml_static_factory_GetIids, xaml_static_factory_GetRuntimeClassName, xaml_static_factory_GetTrustLevel, plin_f_Activate };
static IActivationFactory plin_factory = { &plin_f_vtbl };

/* ============================================================================
 * Initialization & Factory Dispatch
 * ============================================================================ */
static BOOL g_shapes_initialized = FALSE;

void xaml_shapes_init( void )
{
    IInspectable *v = NULL;
    Rect zero_rc = { 0, 0, 0, 0 };

    if (g_shapes_initialized) return;
    g_shapes_initialized = TRUE;
    TRACE( "Initializing XAML Shapes & Geometries.\n" );

    dp_geom_transform = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_Geometry, L"Transform", NULL, FALSE );
    xaml_box_rect( zero_rc, &v ); dp_rectgeom_rect = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_RectangleGeometry, L"Rect", v, FALSE );
    xaml_box_int32( FillRule_EvenOdd, &v ); dp_pathgeom_fill_rule = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_PathGeometry, L"FillRule", v, FALSE );
    dp_pathgeom_figures = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Media_PathGeometry, L"Figures", NULL, FALSE );

    dp_shape_fill = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"Fill", NULL, FALSE );
    dp_shape_stroke = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"Stroke", NULL, FALSE );
    xaml_box_double( 10.0, &v ); dp_shape_stroke_miter_limit = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeMiterLimit", v, FALSE );
    xaml_box_double( 1.0, &v ); dp_shape_stroke_thickness = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeThickness", v, FALSE );
    xaml_box_int32( PenLineCap_Flat, &v ); dp_shape_stroke_start_cap = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeStartLineCap", v, FALSE );
    xaml_box_int32( PenLineCap_Flat, &v ); dp_shape_stroke_end_cap = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeEndLineCap", v, FALSE );
    xaml_box_int32( PenLineJoin_Miter, &v ); dp_shape_stroke_line_join = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeLineJoin", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_shape_stroke_dash_offset = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeDashOffset", v, FALSE );
    xaml_box_int32( PenLineCap_Flat, &v ); dp_shape_stroke_dash_cap = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeDashCap", v, FALSE );
    dp_shape_stroke_dash_array = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"StrokeDashArray", NULL, FALSE );
    xaml_box_int32( Stretch_None, &v ); dp_shape_stretch = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Shape, L"Stretch", v, FALSE );

    xaml_box_double( 0.0, &v ); dp_rect_radius_x = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Rectangle, L"RadiusX", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_rect_radius_y = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Rectangle, L"RadiusY", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_line_x1 = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Line, L"X1", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_line_y1 = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Line, L"Y1", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_line_x2 = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Line, L"X2", v, FALSE );
    xaml_box_double( 0.0, &v ); dp_line_y2 = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Line, L"Y2", v, FALSE );
    dp_path_data = xaml_media_register_dp( RuntimeClass_Windows_UI_Xaml_Shapes_Path, L"Data", NULL, FALSE );
}

HRESULT xaml_shapes_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out )
{
    static const struct { const WCHAR *name; IActivationFactory *factory; } table[] =
    {
        { RuntimeClass_Windows_UI_Xaml_Shapes_Shape,               &shp_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Shapes_Rectangle,           &rct_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Shapes_Ellipse,             &ell_factory },
        { RuntimeClass_Windows_UI_Xaml_Shapes_Line,                &lin_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Shapes_Path,                &pth_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Shapes_Polygon,             &pgon_factory },
        { RuntimeClass_Windows_UI_Xaml_Shapes_Polyline,            &plin_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_Geometry,             &geom_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_RectangleGeometry,    &rgeom_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_EllipseGeometry,      &egeom_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_LineGeometry,         &lgeom_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_PathGeometry,         &pgeom_factory_inst.IActivationFactory_iface },
        { RuntimeClass_Windows_UI_Xaml_Media_GeometryGroup,        &ggrp_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_PathFigure,           &pf_factory },
        { RuntimeClass_Windows_UI_Xaml_Media_PathFigureCollection, &pfcol_factory },
        { L"Windows.UI.Xaml.Media.PathSegment",                    &pseg_factory },
        { L"Windows.UI.Xaml.Media.LineSegment",                    &pseg_factory },
        { L"Windows.UI.Xaml.Media.BezierSegment",                  &pseg_factory },
        { L"Windows.UI.Xaml.Media.ArcSegment",                     &pseg_factory },
    };
    size_t i;

    if (!g_shapes_initialized) xaml_shapes_init();
    for (i = 0; i < ARRAY_SIZE( table ); i++)
    {
        if (!wcscmp( class_name, table[i].name ))
            return IActivationFactory_QueryInterface( table[i].factory, riid, out );
    }
    return CLASS_E_CLASSNOTAVAILABLE;
}
