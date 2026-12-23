/* WinRT Windows.UI.Xaml Media, Shapes, Animation, Input, Documents & Automation
 * Shared Internal Header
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

#ifndef __WINE_WINDOWS_UI_XAML_MEDIA_PRIVATE_H
#define __WINE_WINDOWS_UI_XAML_MEDIA_PRIVATE_H

#define WIDL_using_Windows_Devices_Input
#define WIDL_using_Windows_System
#define WIDL_using_Windows_UI_Input
#define WIDL_using_Windows_UI_Xaml_Automation_Provider

#include "private.h"

/* Extra Windows.UI.Composition aliases (private.h does not enable WIDL_using_Windows_UI_Composition) */
typedef __x_ABI_CWindows_CUI_CComposition_CICompositionBrush ICompositionBrush;
typedef __x_ABI_CWindows_CUI_CComposition_CICompositionSurface ICompositionSurface;
typedef __x_ABI_CWindows_CUI_CComposition_CICompositionSurfaceVtbl ICompositionSurfaceVtbl;
typedef __x_ABI_CWindows_CUI_CComposition_CIAnimationPropertyInfo IAnimationPropertyInfo;
typedef __x_ABI_CWindows_CUI_CComposition_CICompositionEasingFunction ICompositionEasingFunction;

#ifndef IID_ICompositionBrush
#define IID_ICompositionBrush IID___x_ABI_CWindows_CUI_CComposition_CICompositionBrush
#endif
#ifndef IID_ICompositionSurface
#define IID_ICompositionSurface IID___x_ABI_CWindows_CUI_CComposition_CICompositionSurface
#endif
#ifndef ICompositionBrush_AddRef
#define ICompositionBrush_AddRef __x_ABI_CWindows_CUI_CComposition_CICompositionBrush_AddRef
#endif
#ifndef ICompositionBrush_Release
#define ICompositionBrush_Release __x_ABI_CWindows_CUI_CComposition_CICompositionBrush_Release
#endif
#ifndef ICompositionEasingFunction_AddRef
#define ICompositionEasingFunction_AddRef __x_ABI_CWindows_CUI_CComposition_CICompositionEasingFunction_AddRef
#endif
#ifndef ICompositionEasingFunction_Release
#define ICompositionEasingFunction_Release __x_ABI_CWindows_CUI_CComposition_CICompositionEasingFunction_Release
#endif

/* ============================================================================
 * Class IDs within Wave 2B Reserved Ranges (private.h)
 * ============================================================================ */
/* Media & Brushes (0x0200+) */
#define XAML_CLASS_BRUSH                       ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 0))
#define XAML_CLASS_SOLID_COLOR_BRUSH           ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 1))
#define XAML_CLASS_GRADIENT_STOP               ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 2))
#define XAML_CLASS_GRADIENT_BRUSH              ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 3))
#define XAML_CLASS_LINEAR_GRADIENT_BRUSH       ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 4))
#define XAML_CLASS_TILE_BRUSH                  ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 5))
#define XAML_CLASS_IMAGE_BRUSH                 ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 6))
#define XAML_CLASS_XAML_COMPOSITION_BRUSH_BASE ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 7))
#define XAML_CLASS_ACRYLIC_BRUSH               ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 8))
#define XAML_CLASS_IMAGE_SOURCE                ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 9))
#define XAML_CLASS_BITMAP_SOURCE               ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 10))
#define XAML_CLASS_BITMAP_IMAGE                ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 11))
#define XAML_CLASS_WRITEABLE_BITMAP            ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 12))
#define XAML_CLASS_SURFACE_IMAGE_SOURCE        ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 13))
#define XAML_CLASS_SVG_IMAGE_SOURCE            ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 14))
#define XAML_CLASS_GENERAL_TRANSFORM           ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 15))
#define XAML_CLASS_TRANSFORM                   ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 16))
#define XAML_CLASS_TRANSLATE_TRANSFORM         ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 17))
#define XAML_CLASS_SCALE_TRANSFORM             ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 18))
#define XAML_CLASS_ROTATE_TRANSFORM            ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 19))
#define XAML_CLASS_SKEW_TRANSFORM              ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 20))
#define XAML_CLASS_COMPOSITE_TRANSFORM         ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 21))
#define XAML_CLASS_MATRIX_TRANSFORM            ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 22))
#define XAML_CLASS_TRANSFORM_GROUP             ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 23))
#define XAML_CLASS_CACHE_MODE                  ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 24))
#define XAML_CLASS_PROJECTION                  ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 25))
#define XAML_CLASS_SHADOW                      ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 26))
#define XAML_CLASS_THEME_SHADOW                ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 27))
#define XAML_CLASS_XAML_LIGHT                  ((enum xaml_class_id)(XAML_CLASS_MEDIA_BASE + 28))

/* Shapes & Geometries (0x0300+) */
#define XAML_CLASS_SHAPE                       ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 0))
#define XAML_CLASS_RECTANGLE                   ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 1))
#define XAML_CLASS_ELLIPSE                     ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 2))
#define XAML_CLASS_LINE                        ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 3))
#define XAML_CLASS_PATH                        ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 4))
#define XAML_CLASS_POLYGON                     ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 5))
#define XAML_CLASS_POLYLINE                    ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 6))
#define XAML_CLASS_GEOMETRY                    ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 7))
#define XAML_CLASS_RECTANGLE_GEOMETRY          ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 8))
#define XAML_CLASS_ELLIPSE_GEOMETRY            ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 9))
#define XAML_CLASS_LINE_GEOMETRY               ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 10))
#define XAML_CLASS_PATH_GEOMETRY               ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 11))
#define XAML_CLASS_GEOMETRY_GROUP              ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 12))
#define XAML_CLASS_PATH_FIGURE                 ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 13))
#define XAML_CLASS_PATH_SEGMENT                ((enum xaml_class_id)(XAML_CLASS_SHAPES_BASE + 14))

/* Animation & Transitions (0x0400+) */
#define XAML_CLASS_TIMELINE                             ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 0))
#define XAML_CLASS_STORYBOARD                           ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 1))
#define XAML_CLASS_DOUBLE_ANIMATION                     ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 2))
#define XAML_CLASS_COLOR_ANIMATION                      ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 3))
#define XAML_CLASS_OBJECT_ANIMATION_USING_KEY_FRAMES    ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 4))
#define XAML_CLASS_DOUBLE_ANIMATION_USING_KEY_FRAMES    ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 5))
#define XAML_CLASS_COLOR_ANIMATION_USING_KEY_FRAMES     ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 6))
#define XAML_CLASS_OBJECT_KEY_FRAME                     ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 7))
#define XAML_CLASS_DISCRETE_OBJECT_KEY_FRAME            ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 8))
#define XAML_CLASS_DOUBLE_KEY_FRAME                     ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 9))
#define XAML_CLASS_COLOR_KEY_FRAME                      ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 10))
#define XAML_CLASS_TRANSITION                           ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 11))
#define XAML_CLASS_EASING_FUNCTION_BASE                 ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 12))
#define XAML_CLASS_NAVIGATION_TRANSITION_INFO           ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 13))
#define XAML_CLASS_DRILL_IN_NAVIGATION_TRANSITION_INFO  ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 14))
#define XAML_CLASS_ENTRANCE_NAVIGATION_TRANSITION_INFO  ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 15))
#define XAML_CLASS_SLIDE_NAVIGATION_TRANSITION_INFO     ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 16))
#define XAML_CLASS_SUPPRESS_NAVIGATION_TRANSITION_INFO  ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 17))
#define XAML_CLASS_CONNECTED_ANIMATION_CONFIG           ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 18))
#define XAML_CLASS_DIRECT_CONNECTED_ANIMATION_CONFIG    ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 19))
#define XAML_CLASS_GRAVITY_CONNECTED_ANIMATION_CONFIG   ((enum xaml_class_id)(XAML_CLASS_ANIMATION_BASE + 20))

/* Input & Documents (0x0500+) */
#define XAML_CLASS_TEXT_ELEMENT                ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 0))
#define XAML_CLASS_INLINE                      ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 1))
#define XAML_CLASS_RUN                         ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 2))
#define XAML_CLASS_LINE_BREAK                  ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 3))
#define XAML_CLASS_SPAN                        ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 4))
#define XAML_CLASS_BOLD                        ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 5))
#define XAML_CLASS_ITALIC                      ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 6))
#define XAML_CLASS_UNDERLINE                   ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 7))
#define XAML_CLASS_HYPERLINK                   ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 8))
#define XAML_CLASS_BLOCK                       ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 9))
#define XAML_CLASS_PARAGRAPH                   ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 10))
#define XAML_CLASS_TEXT_HIGHLIGHTER            ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 11))
#define XAML_CLASS_KEYBOARD_ACCELERATOR        ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 12))
#define XAML_CLASS_XAML_UI_COMMAND             ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 13))
#define XAML_CLASS_STANDARD_UI_COMMAND         ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 14))
#define XAML_CLASS_INPUT_SCOPE                 ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 15))
#define XAML_CLASS_INLINE_UI_CONTAINER         ((enum xaml_class_id)(XAML_CLASS_DOCUMENTS_BASE + 16))

/* Automation & Peers (0x0600+) */
#define XAML_CLASS_AUTOMATION_ANNOTATION            ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 0))
#define XAML_CLASS_AUTOMATION_PEER_ANNOTATION       ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 1))
#define XAML_CLASS_AUTOMATION_PEER                  ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 2))
#define XAML_CLASS_FRAMEWORK_ELEMENT_AUTOMATION_PEER ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 3))
#define XAML_CLASS_BUTTON_BASE_AUTOMATION_PEER      ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 4))
#define XAML_CLASS_BUTTON_AUTOMATION_PEER           ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 5))
#define XAML_CLASS_ITEMS_CONTROL_AUTOMATION_PEER    ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 6))
#define XAML_CLASS_SELECTOR_AUTOMATION_PEER         ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 7))
#define XAML_CLASS_LIST_VIEW_BASE_AUTOMATION_PEER   ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 8))
#define XAML_CLASS_LIST_VIEW_AUTOMATION_PEER        ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 9))
#define XAML_CLASS_LIST_VIEW_ITEM_AUTOMATION_PEER   ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 10))
#define XAML_CLASS_GRID_VIEW_ITEM_AUTOMATION_PEER   ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 11))
#define XAML_CLASS_ITEM_AUTOMATION_PEER             ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 12))
#define XAML_CLASS_RANGE_BASE_AUTOMATION_PEER       ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 13))
#define XAML_CLASS_SLIDER_AUTOMATION_PEER           ((enum xaml_class_id)(XAML_CLASS_AUTOMATION_BASE + 14))

/* ============================================================================
 * Static Singleton Factory Boilerplate Helper
 * ============================================================================ */
static inline ULONG WINAPI xaml_static_factory_AddRef( IActivationFactory *iface ) { return 2; }
static inline ULONG WINAPI xaml_static_factory_Release( IActivationFactory *iface ) { return 1; }
static inline HRESULT WINAPI xaml_static_factory_GetIids( IActivationFactory *iface, ULONG *c, IID **iids )
{
    if (!c || !iids) return E_POINTER;
    *c = 0; *iids = NULL;
    return S_OK;
}
static inline HRESULT WINAPI xaml_static_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *name )
{
    return E_NOTIMPL;
}
static inline HRESULT WINAPI xaml_static_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *level )
{
    if (!level) return E_POINTER;
    *level = BaseTrust;
    return S_OK;
}
static inline HRESULT WINAPI xaml_static_factory_ActivateInstance_notimpl( IActivationFactory *iface, IInspectable **out )
{
    if (out) *out = NULL;
    return E_NOTIMPL;
}

/* ============================================================================
 * Generic WinRT COM-Pointer IVector<T> / IVectorView<T> / IIterable<T> / IIterator<T>
 * ============================================================================ */
#define DEFINE_XAML_COM_VECTOR( pfx, elem_iface, vec_iface, view_iface, iter_iface, itor_iface, rclass_wstr ) \
struct pfx##_vec                                                                                        \
{                                                                                                       \
    vec_iface IVector_iface;                                                                            \
    view_iface IVectorView_iface;                                                                       \
    iter_iface IIterable_iface;                                                                         \
    IWeakReferenceSource IWeakReferenceSource_iface;                                                    \
    struct xaml_generic_weak_ref *weak_ref;                                                             \
    LONG ref;                                                                                           \
    elem_iface **items;                                                                                 \
    UINT32 count;                                                                                       \
    UINT32 cap;                                                                                         \
};                                                                                                      \
struct pfx##_itor                                                                                       \
{                                                                                                       \
    itor_iface IIterator_iface;                                                                         \
    LONG ref;                                                                                           \
    struct pfx##_vec *vec;                                                                              \
    UINT32 idx;                                                                                         \
};                                                                                                      \
static inline struct pfx##_vec *pfx##_from_vec( vec_iface *i )                                          \
{ return CONTAINING_RECORD( i, struct pfx##_vec, IVector_iface ); }                                     \
static inline struct pfx##_itor *pfx##_from_itor( itor_iface *i )                                       \
{ return CONTAINING_RECORD( i, struct pfx##_itor, IIterator_iface ); }                                  \
static HRESULT WINAPI pfx##_itor_QI( itor_iface *i, REFIID r, void **o )                                \
{                                                                                                       \
    if (!o) return E_POINTER;                                                                           \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }                  \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||                       \
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##itor_iface ))                     \
    { *o = i; InterlockedIncrement( &pfx##_from_itor( i )->ref ); return S_OK; }                        \
    *o = NULL; return E_NOINTERFACE;                                                                    \
}                                                                                                       \
static ULONG WINAPI pfx##_itor_AddRef( itor_iface *i )                                                  \
{ return InterlockedIncrement( &pfx##_from_itor( i )->ref ); }                                          \
static ULONG WINAPI pfx##_itor_Release( itor_iface *i )                                                 \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    ULONG ref = InterlockedDecrement( &it->ref );                                                       \
    if (!ref) { IInspectable_Release( (IInspectable *)&it->vec->IVector_iface ); free( it ); }          \
    return ref;                                                                                         \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_GetIids( itor_iface *i, ULONG *c, IID **id )                           \
{ if (!c || !id) return E_POINTER; *c = 0; *id = NULL; return S_OK; }                                   \
static HRESULT WINAPI pfx##_itor_GetRuntimeClassName( itor_iface *i, HSTRING *n )                       \
{ if (!n) return E_POINTER; return WindowsCreateString( rclass_wstr, wcslen( rclass_wstr ), n ); }      \
static HRESULT WINAPI pfx##_itor_GetTrustLevel( itor_iface *i, TrustLevel *t )                          \
{ if (!t) return E_POINTER; *t = BaseTrust; return S_OK; }                                              \
static HRESULT WINAPI pfx##_itor_get_Current( itor_iface *i, elem_iface **val )                         \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    if (it->idx >= it->vec->count) { *val = NULL; return E_BOUNDS; }                                    \
    *val = it->vec->items[it->idx];                                                                     \
    if (*val) IUnknown_AddRef( (IUnknown *)*val );                                                      \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_get_HasCurrent( itor_iface *i, boolean *val )                          \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    *val = (it->idx < it->vec->count);                                                                  \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_MoveNext( itor_iface *i, boolean *val )                                \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    if (it->idx < it->vec->count) it->idx++;                                                            \
    *val = (it->idx < it->vec->count);                                                                  \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_GetMany( itor_iface *i, UINT32 cap, elem_iface **out, UINT32 *actual ) \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    UINT32 k = 0;                                                                                       \
    if (!actual) return E_POINTER;                                                                      \
    while (it->idx < it->vec->count && k < cap)                                                         \
    {                                                                                                   \
        out[k] = it->vec->items[it->idx++];                                                             \
        if (out[k]) IUnknown_AddRef( (IUnknown *)out[k] );                                              \
        k++;                                                                                            \
    }                                                                                                   \
    *actual = k;                                                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static const itor_iface##Vtbl pfx##_itor_vtbl =                                                         \
{                                                                                                       \
    pfx##_itor_QI, pfx##_itor_AddRef, pfx##_itor_Release,                                               \
    pfx##_itor_GetIids, pfx##_itor_GetRuntimeClassName, pfx##_itor_GetTrustLevel,                       \
    pfx##_itor_get_Current, pfx##_itor_get_HasCurrent, pfx##_itor_MoveNext, pfx##_itor_GetMany          \
};                                                                                                      \
static HRESULT WINAPI pfx##_vec_QI( vec_iface *i, REFIID r, void **o )                                  \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!o) return E_POINTER;                                                                           \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }                  \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||                       \
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##vec_iface ))                      \
    { *o = &impl->IVector_iface; InterlockedIncrement( &impl->ref ); return S_OK; }                     \
    if (IsEqualGUID( r, &IID_##view_iface ))                                                            \
    { *o = &impl->IVectorView_iface; InterlockedIncrement( &impl->ref ); return S_OK; }                 \
    if (IsEqualGUID( r, &IID_##iter_iface ))                                                            \
    { *o = &impl->IIterable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }                   \
    if (IsEqualGUID( r, &IID_IWeakReferenceSource ))                                                    \
    { *o = &impl->IWeakReferenceSource_iface; InterlockedIncrement( &impl->ref ); return S_OK; }        \
    *o = NULL; return E_NOINTERFACE;                                                                    \
}                                                                                                       \
static ULONG WINAPI pfx##_vec_AddRef( vec_iface *i )                                                    \
{ return InterlockedIncrement( &pfx##_from_vec( i )->ref ); }                                           \
static ULONG WINAPI pfx##_vec_Release( vec_iface *i )                                                   \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                     \
    if (!ref)                                                                                           \
    {                                                                                                   \
        UINT32 k;                                                                                       \
        xaml_generic_weak_ref_invalidate( &impl->weak_ref );                                            \
        for (k = 0; k < impl->count; k++)                                                               \
            if (impl->items[k]) IUnknown_Release( (IUnknown *)impl->items[k] );                         \
        free( impl->items );                                                                            \
        free( impl );                                                                                   \
    }                                                                                                   \
    return ref;                                                                                         \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_GetIids( vec_iface *i, ULONG *c, IID **id )                             \
{ if (!c || !id) return E_POINTER; *c = 0; *id = NULL; return S_OK; }                                   \
static HRESULT WINAPI pfx##_vec_GetRuntimeClassName( vec_iface *i, HSTRING *n )                         \
{ if (!n) return E_POINTER; return WindowsCreateString( rclass_wstr, wcslen( rclass_wstr ), n ); }      \
static HRESULT WINAPI pfx##_vec_GetTrustLevel( vec_iface *i, TrustLevel *t )                            \
{ if (!t) return E_POINTER; *t = BaseTrust; return S_OK; }                                              \
static HRESULT WINAPI pfx##_vec_GetAt( vec_iface *i, UINT32 idx, elem_iface **val )                     \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    if (idx >= impl->count) { *val = NULL; return E_BOUNDS; }                                           \
    *val = impl->items[idx];                                                                            \
    if (*val) IUnknown_AddRef( (IUnknown *)*val );                                                      \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_get_Size( vec_iface *i, UINT32 *sz )                                    \
{ if (!sz) return E_POINTER; *sz = pfx##_from_vec( i )->count; return S_OK; }                           \
static HRESULT WINAPI pfx##_vec_GetView( vec_iface *i, view_iface **v )                                 \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!v) return E_POINTER;                                                                           \
    *v = &impl->IVectorView_iface;                                                                      \
    InterlockedIncrement( &impl->ref );                                                                 \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_IndexOf( vec_iface *i, elem_iface *val, UINT32 *idx, boolean *found )   \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    UINT32 k;                                                                                           \
    if (!idx || !found) return E_POINTER;                                                               \
    *idx = 0; *found = FALSE;                                                                           \
    for (k = 0; k < impl->count; k++)                                                                   \
        if (impl->items[k] == val) { *idx = k; *found = TRUE; return S_OK; }                            \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_SetAt( vec_iface *i, UINT32 idx, elem_iface *val )                      \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (idx >= impl->count) return E_BOUNDS;                                                            \
    if (impl->items[idx]) IUnknown_Release( (IUnknown *)impl->items[idx] );                             \
    impl->items[idx] = val;                                                                             \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_InsertAt( vec_iface *i, UINT32 idx, elem_iface *val )                   \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (idx > impl->count) return E_BOUNDS;                                                             \
    if (impl->count >= impl->cap)                                                                       \
    {                                                                                                   \
        UINT32 nc = impl->cap ? impl->cap * 2 : 8;                                                      \
        elem_iface **ni = realloc( impl->items, nc * sizeof(*ni) );                                     \
        if (!ni) return E_OUTOFMEMORY;                                                                  \
        impl->items = ni; impl->cap = nc;                                                               \
    }                                                                                                   \
    if (idx < impl->count)                                                                              \
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );\
    impl->items[idx] = val;                                                                             \
    if (val) IUnknown_AddRef( (IUnknown *)val );                                                        \
    impl->count++;                                                                                      \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_RemoveAt( vec_iface *i, UINT32 idx )                                    \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (idx >= impl->count) return E_BOUNDS;                                                            \
    if (impl->items[idx]) IUnknown_Release( (IUnknown *)impl->items[idx] );                             \
    if (idx + 1 < impl->count)                                                                          \
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) ); \
    impl->count--;                                                                                      \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_Append( vec_iface *i, elem_iface *val )                                 \
{ return pfx##_vec_InsertAt( i, pfx##_from_vec( i )->count, val ); }                                    \
static HRESULT WINAPI pfx##_vec_RemoveAtEnd( vec_iface *i )                                             \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!impl->count) return E_BOUNDS;                                                                  \
    return pfx##_vec_RemoveAt( i, impl->count - 1 );                                                    \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_Clear( vec_iface *i )                                                   \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    UINT32 k;                                                                                           \
    for (k = 0; k < impl->count; k++)                                                                   \
        if (impl->items[k]) IUnknown_Release( (IUnknown *)impl->items[k] );                              \
    impl->count = 0;                                                                                    \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_GetMany( vec_iface *i, UINT32 start, UINT32 cap, elem_iface **out, UINT32 *actual ) \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    UINT32 k = 0;                                                                                       \
    if (!actual) return E_POINTER;                                                                      \
    while (start + k < impl->count && k < cap)                                                          \
    {                                                                                                   \
        out[k] = impl->items[start + k];                                                                \
        if (out[k]) IUnknown_AddRef( (IUnknown *)out[k] );                                              \
        k++;                                                                                            \
    }                                                                                                   \
    *actual = k;                                                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_ReplaceAll( vec_iface *i, UINT32 count, elem_iface **vals )             \
{                                                                                                       \
    UINT32 k;                                                                                           \
    pfx##_vec_Clear( i );                                                                               \
    for (k = 0; k < count; k++) pfx##_vec_Append( i, vals[k] );                                         \
    return S_OK;                                                                                        \
}                                                                                                       \
static const vec_iface##Vtbl pfx##_vec_vtbl =                                                           \
{                                                                                                       \
    pfx##_vec_QI, pfx##_vec_AddRef, pfx##_vec_Release,                                                  \
    pfx##_vec_GetIids, pfx##_vec_GetRuntimeClassName, pfx##_vec_GetTrustLevel,                          \
    pfx##_vec_GetAt, pfx##_vec_get_Size, pfx##_vec_GetView, pfx##_vec_IndexOf,                          \
    pfx##_vec_SetAt, pfx##_vec_InsertAt, pfx##_vec_RemoveAt, pfx##_vec_Append,                          \
    pfx##_vec_RemoveAtEnd, pfx##_vec_Clear, pfx##_vec_GetMany, pfx##_vec_ReplaceAll                     \
};                                                                                                      \
DEFINE_IINSPECTABLE_( pfx##_view, view_iface, struct pfx##_vec, pfx##_from_view, IVectorView_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_view_GetAt( view_iface *i, UINT32 idx, elem_iface **val )                   \
{ return pfx##_vec_GetAt( &pfx##_from_view( i )->IVector_iface, idx, val ); }                           \
static HRESULT WINAPI pfx##_view_get_Size( view_iface *i, UINT32 *sz )                                  \
{ return pfx##_vec_get_Size( &pfx##_from_view( i )->IVector_iface, sz ); }                              \
static HRESULT WINAPI pfx##_view_IndexOf( view_iface *i, elem_iface *val, UINT32 *idx, boolean *found ) \
{ return pfx##_vec_IndexOf( &pfx##_from_view( i )->IVector_iface, val, idx, found ); }                  \
static HRESULT WINAPI pfx##_view_GetMany( view_iface *i, UINT32 start, UINT32 cap, elem_iface **out, UINT32 *actual ) \
{ return pfx##_vec_GetMany( &pfx##_from_view( i )->IVector_iface, start, cap, out, actual ); }          \
static const view_iface##Vtbl pfx##_view_vtbl =                                                         \
{                                                                                                       \
    pfx##_view_QueryInterface, pfx##_view_AddRef, pfx##_view_Release,                                   \
    pfx##_view_GetIids, pfx##_view_GetRuntimeClassName, pfx##_view_GetTrustLevel,                       \
    pfx##_view_GetAt, pfx##_view_get_Size, pfx##_view_IndexOf, pfx##_view_GetMany                       \
};                                                                                                      \
DEFINE_IINSPECTABLE_( pfx##_iter, iter_iface, struct pfx##_vec, pfx##_from_iter, IIterable_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_iter_First( iter_iface *i, itor_iface **out )                               \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_iter( i );                                                      \
    struct pfx##_itor *it;                                                                              \
    if (!out) return E_POINTER;                                                                         \
    it = calloc( 1, sizeof(*it) );                                                                      \
    if (!it) return E_OUTOFMEMORY;                                                                      \
    it->IIterator_iface.lpVtbl = &pfx##_itor_vtbl;                                                      \
    it->ref = 1;                                                                                        \
    it->vec = impl;                                                                                     \
    InterlockedIncrement( &impl->ref );                                                                 \
    *out = &it->IIterator_iface;                                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static const iter_iface##Vtbl pfx##_iter_vtbl =                                                         \
{                                                                                                       \
    pfx##_iter_QueryInterface, pfx##_iter_AddRef, pfx##_iter_Release,                                   \
    pfx##_iter_GetIids, pfx##_iter_GetRuntimeClassName, pfx##_iter_GetTrustLevel,                       \
    pfx##_iter_First                                                                                    \
};                                                                                                      \
static HRESULT WINAPI pfx##_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )                       \
{ return pfx##_vec_QI( &CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface )->IVector_iface, r, o ); } \
static ULONG WINAPI pfx##_wrs_AddRef( IWeakReferenceSource *i )                                         \
{ return pfx##_vec_AddRef( &CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface )->IVector_iface ); } \
static ULONG WINAPI pfx##_wrs_Release( IWeakReferenceSource *i )                                        \
{ return pfx##_vec_Release( &CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface )->IVector_iface ); } \
static HRESULT WINAPI pfx##_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )        \
{                                                                                                       \
    struct pfx##_vec *v = CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface );         \
    return xaml_generic_weak_ref_get( &v->weak_ref, (IUnknown *)&v->IVector_iface, wr );                \
}                                                                                                       \
static const IWeakReferenceSourceVtbl pfx##_wrs_vtbl =                                                  \
{ pfx##_wrs_QI, pfx##_wrs_AddRef, pfx##_wrs_Release, pfx##_wrs_GetWeakReference };                      \
static inline HRESULT pfx##_create( vec_iface **out )                                                   \
{                                                                                                       \
    struct pfx##_vec *v;                                                                                \
    if (!out) return E_POINTER;                                                                         \
    v = calloc( 1, sizeof(*v) );                                                                        \
    if (!v) return E_OUTOFMEMORY;                                                                       \
    v->IVector_iface.lpVtbl = &pfx##_vec_vtbl;                                                          \
    v->IVectorView_iface.lpVtbl = &pfx##_view_vtbl;                                                     \
    v->IIterable_iface.lpVtbl = &pfx##_iter_vtbl;                                                       \
    v->IWeakReferenceSource_iface.lpVtbl = &pfx##_wrs_vtbl;                                                       \
    v->ref = 1;                                                                                         \
    *out = &v->IVector_iface;                                                                           \
    return S_OK;                                                                                        \
}

/* ============================================================================
 * Generic WinRT Value-Type IVector<T> / IVectorView<T> / IIterable<T> / IIterator<T>
 * ============================================================================ */
#define DEFINE_XAML_VAL_VECTOR( pfx, elem_type, vec_iface, view_iface, iter_iface, itor_iface, eq_fn, rclass_wstr ) \
struct pfx##_vec                                                                                        \
{                                                                                                       \
    vec_iface IVector_iface;                                                                            \
    view_iface IVectorView_iface;                                                                       \
    iter_iface IIterable_iface;                                                                         \
    IWeakReferenceSource IWeakReferenceSource_iface;                                                    \
    struct xaml_generic_weak_ref *weak_ref;                                                             \
    LONG ref;                                                                                           \
    elem_type *items;                                                                                   \
    UINT32 count;                                                                                       \
    UINT32 cap;                                                                                         \
};                                                                                                      \
struct pfx##_itor                                                                                       \
{                                                                                                       \
    itor_iface IIterator_iface;                                                                         \
    LONG ref;                                                                                           \
    struct pfx##_vec *vec;                                                                              \
    UINT32 idx;                                                                                         \
};                                                                                                      \
static inline struct pfx##_vec *pfx##_from_vec( vec_iface *i )                                          \
{ return CONTAINING_RECORD( i, struct pfx##_vec, IVector_iface ); }                                     \
static inline struct pfx##_itor *pfx##_from_itor( itor_iface *i )                                       \
{ return CONTAINING_RECORD( i, struct pfx##_itor, IIterator_iface ); }                                  \
static HRESULT WINAPI pfx##_itor_QI( itor_iface *i, REFIID r, void **o )                                \
{                                                                                                       \
    if (!o) return E_POINTER;                                                                           \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }                  \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||                       \
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##itor_iface ))                     \
    { *o = i; InterlockedIncrement( &pfx##_from_itor( i )->ref ); return S_OK; }                        \
    *o = NULL; return E_NOINTERFACE;                                                                    \
}                                                                                                       \
static ULONG WINAPI pfx##_itor_AddRef( itor_iface *i )                                                  \
{ return InterlockedIncrement( &pfx##_from_itor( i )->ref ); }                                          \
static ULONG WINAPI pfx##_itor_Release( itor_iface *i )                                                 \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    ULONG ref = InterlockedDecrement( &it->ref );                                                       \
    if (!ref) { IInspectable_Release( (IInspectable *)&it->vec->IVector_iface ); free( it ); }          \
    return ref;                                                                                         \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_GetIids( itor_iface *i, ULONG *c, IID **id )                           \
{ if (!c || !id) return E_POINTER; *c = 0; *id = NULL; return S_OK; }                                   \
static HRESULT WINAPI pfx##_itor_GetRuntimeClassName( itor_iface *i, HSTRING *n )                       \
{ if (!n) return E_POINTER; return WindowsCreateString( rclass_wstr, wcslen( rclass_wstr ), n ); }      \
static HRESULT WINAPI pfx##_itor_GetTrustLevel( itor_iface *i, TrustLevel *t )                          \
{ if (!t) return E_POINTER; *t = BaseTrust; return S_OK; }                                              \
static HRESULT WINAPI pfx##_itor_get_Current( itor_iface *i, elem_type *val )                           \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    if (it->idx >= it->vec->count) return E_BOUNDS;                                                     \
    *val = it->vec->items[it->idx];                                                                     \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_get_HasCurrent( itor_iface *i, boolean *val )                          \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    *val = (it->idx < it->vec->count);                                                                  \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_MoveNext( itor_iface *i, boolean *val )                                \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    if (it->idx < it->vec->count) it->idx++;                                                            \
    *val = (it->idx < it->vec->count);                                                                  \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_itor_GetMany( itor_iface *i, UINT32 cap, elem_type *out, UINT32 *actual )   \
{                                                                                                       \
    struct pfx##_itor *it = pfx##_from_itor( i );                                                       \
    UINT32 k = 0;                                                                                       \
    if (!actual) return E_POINTER;                                                                      \
    while (it->idx < it->vec->count && k < cap)                                                         \
        out[k++] = it->vec->items[it->idx++];                                                           \
    *actual = k;                                                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static const itor_iface##Vtbl pfx##_itor_vtbl =                                                         \
{                                                                                                       \
    pfx##_itor_QI, pfx##_itor_AddRef, pfx##_itor_Release,                                               \
    pfx##_itor_GetIids, pfx##_itor_GetRuntimeClassName, pfx##_itor_GetTrustLevel,                       \
    pfx##_itor_get_Current, pfx##_itor_get_HasCurrent, pfx##_itor_MoveNext, pfx##_itor_GetMany          \
};                                                                                                      \
static HRESULT WINAPI pfx##_vec_QI( vec_iface *i, REFIID r, void **o )                                  \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!o) return E_POINTER;                                                                           \
    if (IsEqualGUID( r, &IID_IReferenceTracker )) { *o = NULL; return E_NOINTERFACE; }                  \
    if (IsEqualGUID( r, &IID_IUnknown ) || IsEqualGUID( r, &IID_IInspectable ) ||                       \
        IsEqualGUID( r, &IID_IAgileObject ) || IsEqualGUID( r, &IID_##vec_iface ))                      \
    { *o = &impl->IVector_iface; InterlockedIncrement( &impl->ref ); return S_OK; }                     \
    if (IsEqualGUID( r, &IID_##view_iface ))                                                            \
    { *o = &impl->IVectorView_iface; InterlockedIncrement( &impl->ref ); return S_OK; }                 \
    if (IsEqualGUID( r, &IID_##iter_iface ))                                                            \
    { *o = &impl->IIterable_iface; InterlockedIncrement( &impl->ref ); return S_OK; }                   \
    *o = NULL; return E_NOINTERFACE;                                                                    \
}                                                                                                       \
static ULONG WINAPI pfx##_vec_AddRef( vec_iface *i )                                                    \
{ return InterlockedIncrement( &pfx##_from_vec( i )->ref ); }                                           \
static ULONG WINAPI pfx##_vec_Release( vec_iface *i )                                                   \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    ULONG ref = InterlockedDecrement( &impl->ref );                                                     \
    if (!ref) { free( impl->items ); free( impl ); }                                                    \
    return ref;                                                                                         \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_GetIids( vec_iface *i, ULONG *c, IID **id )                             \
{ if (!c || !id) return E_POINTER; *c = 0; *id = NULL; return S_OK; }                                   \
static HRESULT WINAPI pfx##_vec_GetRuntimeClassName( vec_iface *i, HSTRING *n )                         \
{ if (!n) return E_POINTER; return WindowsCreateString( rclass_wstr, wcslen( rclass_wstr ), n ); }      \
static HRESULT WINAPI pfx##_vec_GetTrustLevel( vec_iface *i, TrustLevel *t )                            \
{ if (!t) return E_POINTER; *t = BaseTrust; return S_OK; }                                              \
static HRESULT WINAPI pfx##_vec_GetAt( vec_iface *i, UINT32 idx, elem_type *val )                       \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!val) return E_POINTER;                                                                         \
    if (idx >= impl->count) return E_BOUNDS;                                                            \
    *val = impl->items[idx];                                                                            \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_get_Size( vec_iface *i, UINT32 *sz )                                    \
{ if (!sz) return E_POINTER; *sz = pfx##_from_vec( i )->count; return S_OK; }                           \
static HRESULT WINAPI pfx##_vec_GetView( vec_iface *i, view_iface **v )                                 \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!v) return E_POINTER;                                                                           \
    *v = &impl->IVectorView_iface;                                                                      \
    InterlockedIncrement( &impl->ref );                                                                 \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_IndexOf( vec_iface *i, elem_type val, UINT32 *idx, boolean *found )     \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    UINT32 k;                                                                                           \
    if (!idx || !found) return E_POINTER;                                                               \
    *idx = 0; *found = FALSE;                                                                           \
    for (k = 0; k < impl->count; k++)                                                                   \
        if (eq_fn( impl->items[k], val )) { *idx = k; *found = TRUE; return S_OK; }                     \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_SetAt( vec_iface *i, UINT32 idx, elem_type val )                        \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (idx >= impl->count) return E_BOUNDS;                                                            \
    impl->items[idx] = val;                                                                             \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_InsertAt( vec_iface *i, UINT32 idx, elem_type val )                     \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (idx > impl->count) return E_BOUNDS;                                                             \
    if (impl->count >= impl->cap)                                                                       \
    {                                                                                                   \
        UINT32 nc = impl->cap ? impl->cap * 2 : 8;                                                      \
        elem_type *ni = realloc( impl->items, nc * sizeof(*ni) );                                       \
        if (!ni) return E_OUTOFMEMORY;                                                                  \
        impl->items = ni; impl->cap = nc;                                                               \
    }                                                                                                   \
    if (idx < impl->count)                                                                              \
        memmove( &impl->items[idx + 1], &impl->items[idx], (impl->count - idx) * sizeof(*impl->items) );\
    impl->items[idx] = val;                                                                             \
    impl->count++;                                                                                      \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_RemoveAt( vec_iface *i, UINT32 idx )                                    \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (idx >= impl->count) return E_BOUNDS;                                                            \
    if (idx + 1 < impl->count)                                                                          \
        memmove( &impl->items[idx], &impl->items[idx + 1], (impl->count - idx - 1) * sizeof(*impl->items) ); \
    impl->count--;                                                                                      \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_Append( vec_iface *i, elem_type val )                                   \
{ return pfx##_vec_InsertAt( i, pfx##_from_vec( i )->count, val ); }                                    \
static HRESULT WINAPI pfx##_vec_RemoveAtEnd( vec_iface *i )                                             \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    if (!impl->count) return E_BOUNDS;                                                                  \
    return pfx##_vec_RemoveAt( i, impl->count - 1 );                                                    \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_Clear( vec_iface *i )                                                   \
{ pfx##_from_vec( i )->count = 0; return S_OK; }                                                        \
static HRESULT WINAPI pfx##_vec_GetMany( vec_iface *i, UINT32 start, UINT32 cap, elem_type *out, UINT32 *actual ) \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_vec( i );                                                       \
    UINT32 k = 0;                                                                                       \
    if (!actual) return E_POINTER;                                                                      \
    while (start + k < impl->count && k < cap)                                                          \
    {                                                                                                   \
        out[k] = impl->items[start + k];                                                                \
        k++;                                                                                            \
    }                                                                                                   \
    *actual = k;                                                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static HRESULT WINAPI pfx##_vec_ReplaceAll( vec_iface *i, UINT32 count, elem_type *vals )               \
{                                                                                                       \
    UINT32 k;                                                                                           \
    pfx##_vec_Clear( i );                                                                               \
    for (k = 0; k < count; k++) pfx##_vec_Append( i, vals[k] );                                         \
    return S_OK;                                                                                        \
}                                                                                                       \
static const vec_iface##Vtbl pfx##_vec_vtbl =                                                           \
{                                                                                                       \
    pfx##_vec_QI, pfx##_vec_AddRef, pfx##_vec_Release,                                                  \
    pfx##_vec_GetIids, pfx##_vec_GetRuntimeClassName, pfx##_vec_GetTrustLevel,                          \
    pfx##_vec_GetAt, pfx##_vec_get_Size, pfx##_vec_GetView, pfx##_vec_IndexOf,                          \
    pfx##_vec_SetAt, pfx##_vec_InsertAt, pfx##_vec_RemoveAt, pfx##_vec_Append,                          \
    pfx##_vec_RemoveAtEnd, pfx##_vec_Clear, pfx##_vec_GetMany, pfx##_vec_ReplaceAll                     \
};                                                                                                      \
DEFINE_IINSPECTABLE_( pfx##_view, view_iface, struct pfx##_vec, pfx##_from_view, IVectorView_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_view_GetAt( view_iface *i, UINT32 idx, elem_type *val )                     \
{ return pfx##_vec_GetAt( &pfx##_from_view( i )->IVector_iface, idx, val ); }                           \
static HRESULT WINAPI pfx##_view_get_Size( view_iface *i, UINT32 *sz )                                  \
{ return pfx##_vec_get_Size( &pfx##_from_view( i )->IVector_iface, sz ); }                              \
static HRESULT WINAPI pfx##_view_IndexOf( view_iface *i, elem_type val, UINT32 *idx, boolean *found )   \
{ return pfx##_vec_IndexOf( &pfx##_from_view( i )->IVector_iface, val, idx, found ); }                  \
static HRESULT WINAPI pfx##_view_GetMany( view_iface *i, UINT32 start, UINT32 cap, elem_type *out, UINT32 *actual ) \
{ return pfx##_vec_GetMany( &pfx##_from_view( i )->IVector_iface, start, cap, out, actual ); }          \
static const view_iface##Vtbl pfx##_view_vtbl =                                                         \
{                                                                                                       \
    pfx##_view_QueryInterface, pfx##_view_AddRef, pfx##_view_Release,                                   \
    pfx##_view_GetIids, pfx##_view_GetRuntimeClassName, pfx##_view_GetTrustLevel,                       \
    pfx##_view_GetAt, pfx##_view_get_Size, pfx##_view_IndexOf, pfx##_view_GetMany                       \
};                                                                                                      \
DEFINE_IINSPECTABLE_( pfx##_iter, iter_iface, struct pfx##_vec, pfx##_from_iter, IIterable_iface, &impl->IVector_iface ) \
static HRESULT WINAPI pfx##_iter_First( iter_iface *i, itor_iface **out )                               \
{                                                                                                       \
    struct pfx##_vec *impl = pfx##_from_iter( i );                                                      \
    struct pfx##_itor *it;                                                                              \
    if (!out) return E_POINTER;                                                                         \
    it = calloc( 1, sizeof(*it) );                                                                      \
    if (!it) return E_OUTOFMEMORY;                                                                      \
    it->IIterator_iface.lpVtbl = &pfx##_itor_vtbl;                                                      \
    it->ref = 1;                                                                                        \
    it->vec = impl;                                                                                     \
    InterlockedIncrement( &impl->ref );                                                                 \
    *out = &it->IIterator_iface;                                                                        \
    return S_OK;                                                                                        \
}                                                                                                       \
static const iter_iface##Vtbl pfx##_iter_vtbl =                                                         \
{                                                                                                       \
    pfx##_iter_QueryInterface, pfx##_iter_AddRef, pfx##_iter_Release,                                   \
    pfx##_iter_GetIids, pfx##_iter_GetRuntimeClassName, pfx##_iter_GetTrustLevel,                       \
    pfx##_iter_First                                                                                    \
};                                                                                                      \
static HRESULT WINAPI pfx##_wrs_QI( IWeakReferenceSource *i, REFIID r, void **o )                       \
{ return pfx##_vec_QI( &CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface )->IVector_iface, r, o ); } \
static ULONG WINAPI pfx##_wrs_AddRef( IWeakReferenceSource *i )                                         \
{ return pfx##_vec_AddRef( &CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface )->IVector_iface ); } \
static ULONG WINAPI pfx##_wrs_Release( IWeakReferenceSource *i )                                        \
{ return pfx##_vec_Release( &CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface )->IVector_iface ); } \
static HRESULT WINAPI pfx##_wrs_GetWeakReference( IWeakReferenceSource *i, IWeakReference **wr )        \
{                                                                                                       \
    struct pfx##_vec *v = CONTAINING_RECORD( i, struct pfx##_vec, IWeakReferenceSource_iface );         \
    return xaml_generic_weak_ref_get( &v->weak_ref, (IUnknown *)&v->IVector_iface, wr );                \
}                                                                                                       \
static const IWeakReferenceSourceVtbl pfx##_wrs_vtbl =                                                  \
{ pfx##_wrs_QI, pfx##_wrs_AddRef, pfx##_wrs_Release, pfx##_wrs_GetWeakReference };                      \
static inline HRESULT pfx##_create( vec_iface **out )                                                   \
{                                                                                                       \
    struct pfx##_vec *v;                                                                                \
    if (!out) return E_POINTER;                                                                         \
    v = calloc( 1, sizeof(*v) );                                                                        \
    if (!v) return E_OUTOFMEMORY;                                                                       \
    v->IVector_iface.lpVtbl = &pfx##_vec_vtbl;                                                          \
    v->IVectorView_iface.lpVtbl = &pfx##_view_vtbl;                                                     \
    v->IIterable_iface.lpVtbl = &pfx##_iter_vtbl;                                                       \
    v->IWeakReferenceSource_iface.lpVtbl = &pfx##_wrs_vtbl;                                                       \
    v->ref = 1;                                                                                         \
    *out = &v->IVector_iface;                                                                           \
    return S_OK;                                                                                        \
}

/* ============================================================================
 * Shared Helpers (implemented in brushes.c / input_docs.c)
 * ============================================================================ */
IDependencyProperty *xaml_media_register_dp( const WCHAR *owner, const WCHAR *name,
                                             IInspectable *def_val, BOOL attached );
HRESULT xaml_media_get_dp( IDependencyProperty *dp, IDependencyProperty **out );
HRESULT xaml_media_create_completed_action( IAsyncAction **out );
HRESULT xaml_media_create_double_collection( IVector_DOUBLE **out );
HRESULT xaml_media_create_uielement_vector( IVector_UIElement **out );
HRESULT xaml_media_create_depobj_vector( IVector_DependencyObject **out );
HRESULT xaml_media_create_font_family( HSTRING name, IInspectable *outer, IInspectable **inner, IFontFamily **out );
HRESULT xaml_media_create_solid_color_brush( Color color, ISolidColorBrush **out );
HRESULT xaml_media_create_matrix_transform( Matrix m, IMatrixTransform **out );
void xaml_composition_target_fire_rendering( void );
void xaml_composition_target_fire_rendered( INT64 duration_ticks );
BOOL xaml_composition_target_has_rendering_handlers( void );
void xaml_render_update_frame_timer( void );

/* ImageSource / BitmapImage / LoadedImageSurface decoded pixel & async notification API */
typedef void (*xaml_image_notify_fn)( void *ctx, BOOL succeeded );
HRESULT xaml_image_source_subscribe( IImageSource *src, xaml_image_notify_fn cb, void *ctx );
void xaml_image_source_unsubscribe( IImageSource *src, xaml_image_notify_fn cb, void *ctx );
BOOL xaml_image_source_get_pixels( IImageSource *src, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h, UINT32 *out_gen );
BOOL xaml_image_source_get_dimensions( IImageSource *src, UINT32 *out_w, UINT32 *out_h );
void xaml_image_source_ensure_loaded( IImageSource *src );
void xaml_image_source_pump_completions( void );
BOOL xaml_loaded_surface_get_pixels( ILoadedImageSurface *surf, const BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );

/* Render-side WIC decode / URI resolution / HTTP download helpers (render.c) */
BOOL xaml_render_resolve_uri_to_path( const WCHAR *uri, WCHAR *out_path, DWORD out_cch );
BOOL xaml_render_decode_wic_bytes( const BYTE *data, UINT32 len, UINT32 decode_w, UINT32 decode_h,
                                   BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );
BOOL xaml_render_decode_wic_file( const WCHAR *path, UINT32 decode_w, UINT32 decode_h,
                                  BYTE **out_pixels, UINT32 *out_w, UINT32 *out_h );
BOOL xaml_render_download_http_bytes( const WCHAR *uri, BYTE **out_data, UINT32 *out_len );
void xaml_render_post_image_ready( void );

/* Shared unboxing / type-conversion helpers (controls.c) */
HRESULT xaml_unbox_uri( IInspectable *val, IUriRuntimeClass **out );
HRESULT xaml_unbox_image_source( IInspectable *val, IImageSource **out );
HRESULT xaml_unbox_font_family( IInspectable *val, IFontFamily **out );
HRESULT xaml_unbox_font_weight( IInspectable *val, FontWeight *out );
HRESULT xaml_unbox_font_style( IInspectable *val, FontStyle *out );
HRESULT xaml_unbox_stretch( IInspectable *val, Stretch *out );
HRESULT xaml_ctrl_create_exception_routed_event_args( IInspectable *source, const WCHAR *error_msg,
                                                      IExceptionRoutedEventArgs **out );
void xaml_ctrl_fire_routed_event( struct xaml_event_list *ev, IInspectable *sender );
void xaml_ctrl_fire_exception_routed_event( struct xaml_event_list *ev, IInspectable *sender, const WCHAR *error_msg );

/* Input & Documents shared helpers (implemented in input_docs.c) */
HRESULT xaml_inline_collection_create( IVector_Inline **out );
HRESULT xaml_block_collection_create( IVector_Block **out );
HRESULT xaml_text_highlighter_vector_create( IVector_TextHighlighter **out );
HRESULT xaml_focus_manager_set_focused( IInspectable *elem );
HRESULT xaml_focus_manager_get_focused( IInspectable **out );

/* ============================================================================
 * Wave 2B Media / Shapes / Animation / Input / Documents / Automation Entry Points
 * ============================================================================ */
void xaml_media_init( void );
HRESULT xaml_media_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

void xaml_brushes_init( void );
HRESULT xaml_brushes_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

void xaml_shapes_init( void );
HRESULT xaml_shapes_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

void xaml_animation_init( void );
HRESULT xaml_animation_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

void xaml_input_docs_init( void );
HRESULT xaml_input_docs_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

void xaml_automation_init( void );
HRESULT xaml_automation_get_activation_factory( const WCHAR *class_name, REFIID riid, void **out );

#endif /* __WINE_WINDOWS_UI_XAML_MEDIA_PRIVATE_H */
