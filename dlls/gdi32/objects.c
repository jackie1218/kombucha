/*
 * GDI functions
 *
 * Copyright 1993 Alexandre Julliard
 * Copyright 2021 Jacek Caban for CodeWeavers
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

#include <stdlib.h>

#include "ntstatus.h"
#include "gdi_private.h"
#include "ntuser.h"
#include "winreg.h"
#include "winnls.h"
#include "initguid.h"
#include "devguid.h"
#include "setupapi.h"

#include "wine/rbtree.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(gdi);


DEFINE_DEVPROPKEY(DEVPROPKEY_GPU_LUID, 0x60b193cb, 0x5276, 0x4d0f, 0x96, 0xfc, 0xf1, 0x73, 0xab, 0xad, 0x3e, 0xc6, 2);

#define FIRST_GDI_HANDLE 32

HMODULE gdi32_module;

struct hdc_list
{
    HDC hdc;
    void (*delete)( HDC hdc, HGDIOBJ handle );
    struct hdc_list *next;
};

struct obj_map_entry
{
    struct wine_rb_entry entry;
    struct hdc_list *list;
    HGDIOBJ obj;
};

static CRITICAL_SECTION obj_map_cs;
static CRITICAL_SECTION_DEBUG obj_map_debug =
{
    0, 0, &obj_map_cs,
    { &obj_map_debug.ProcessLocksList, &obj_map_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": obj_map_cs") }
};
static CRITICAL_SECTION obj_map_cs = { &obj_map_debug, -1, 0, 0, 0, 0 };

static GDI_SHARED_MEMORY *get_gdi_shared(void)
{
#ifndef _WIN64
    if (NtCurrentTeb()->GdiBatchCount)
    {
        TEB64 *teb64 = (TEB64 *)(UINT_PTR)NtCurrentTeb()->GdiBatchCount;
        PEB64 *peb64 = (PEB64 *)(UINT_PTR)teb64->Peb;
        return (GDI_SHARED_MEMORY *)(UINT_PTR)peb64->GdiSharedHandleTable;
    }
#endif
    return (GDI_SHARED_MEMORY *)NtCurrentTeb()->Peb->GdiSharedHandleTable;
}

static BOOL is_stock_object( HGDIOBJ obj )
{
    unsigned int handle = HandleToULong( obj );
    return !!(handle & NTGDI_HANDLE_STOCK_OBJECT);
}

static inline GDI_HANDLE_ENTRY *handle_entry( HGDIOBJ handle )
{
    GDI_SHARED_MEMORY *gdi_shared = get_gdi_shared();
    unsigned int idx = LOWORD(handle);

    if (idx < GDI_MAX_HANDLE_COUNT && gdi_shared->Handles[idx].Type)
    {
        if (!HIWORD( handle ) || HIWORD( handle ) == gdi_shared->Handles[idx].Unique)
            return &gdi_shared->Handles[idx];
    }
    if (handle) WARN( "invalid handle %p\n", handle );
    return NULL;
}

static HGDIOBJ entry_to_handle( GDI_HANDLE_ENTRY *entry )
{
    unsigned int idx = entry - get_gdi_shared()->Handles;
    return ULongToHandle( idx | (entry->Unique << NTGDI_HANDLE_TYPE_SHIFT) );
}

static DWORD get_object_type( HGDIOBJ obj )
{
    GDI_HANDLE_ENTRY *entry = handle_entry( obj );
    return entry ? entry->ExtType << NTGDI_HANDLE_TYPE_SHIFT : 0;
}

void set_gdi_client_ptr( HGDIOBJ obj, void *ptr )
{
    GDI_HANDLE_ENTRY *entry = handle_entry( obj );
    if (entry) entry->UserPointer = (UINT_PTR)ptr;
}

void *get_gdi_client_ptr( HGDIOBJ obj, DWORD type )
{
    GDI_HANDLE_ENTRY *entry = handle_entry( obj );
    if (!entry || (type && entry->ExtType << NTGDI_HANDLE_TYPE_SHIFT != type))
        return NULL;
    return (void *)(UINT_PTR)entry->UserPointer;
}

HGDIOBJ get_full_gdi_handle( HGDIOBJ obj )
{
    GDI_HANDLE_ENTRY *entry = handle_entry( obj );
    return entry ? entry_to_handle( entry ) : 0;
}

/***********************************************************************
 *           DllMain
 *
 * GDI initialization.
 */
BOOL WINAPI DllMain( HINSTANCE inst, DWORD reason, LPVOID reserved )
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;

    DisableThreadLibraryCalls( inst );
    gdi32_module = inst;
    return TRUE;
}

/***********************************************************************
 *           GetObjectType    (GDI32.@)
 */
DWORD WINAPI GetObjectType( HGDIOBJ handle )
{
    DWORD type = get_object_type( handle );

    TRACE( "%p -> %lu\n", handle, type );

    switch (type)
    {
    case NTGDI_OBJ_PEN:         return OBJ_PEN;
    case NTGDI_OBJ_BRUSH:       return OBJ_BRUSH;
    case NTGDI_OBJ_DC:          return OBJ_DC;
    case NTGDI_OBJ_METADC:      return OBJ_METADC;
    case NTGDI_OBJ_PAL:         return OBJ_PAL;
    case NTGDI_OBJ_FONT:        return OBJ_FONT;
    case NTGDI_OBJ_BITMAP:      return OBJ_BITMAP;
    case NTGDI_OBJ_REGION:      return OBJ_REGION;
    case NTGDI_OBJ_METAFILE:    return OBJ_METAFILE;
    case NTGDI_OBJ_MEMDC:       return OBJ_MEMDC;
    case NTGDI_OBJ_EXTPEN:      return OBJ_EXTPEN;
    case NTGDI_OBJ_ENHMETADC:   return OBJ_ENHMETADC;
    case NTGDI_OBJ_ENHMETAFILE: return OBJ_ENHMETAFILE;
    default:
        SetLastError( ERROR_INVALID_HANDLE );
        return 0;
    }
}

static int obj_map_cmp( const void *key, const struct wine_rb_entry *entry )
{
    struct obj_map_entry *obj_entry = WINE_RB_ENTRY_VALUE( entry, struct obj_map_entry, entry );
    UINT_PTR a = (UINT_PTR)key;
    UINT_PTR b = (UINT_PTR)obj_entry->obj;
    if (a > b) return 1;
    if (a < b) return -1;
    return 0;
};

struct wine_rb_tree obj_map = { obj_map_cmp };

/***********************************************************************
 *           DeleteObject    (GDI32.@)
 *
 * Delete a Gdi object.
 */
BOOL WINAPI DeleteObject( HGDIOBJ obj )
{
    struct hdc_list *hdc_list = NULL;
    struct wine_rb_entry *entry;

    obj = get_full_gdi_handle( obj );
    switch (gdi_handle_type( obj ))
    {
    case NTGDI_OBJ_DC:
    case NTGDI_OBJ_MEMDC:
    case NTGDI_OBJ_ENHMETADC:
    case NTGDI_OBJ_METADC:
        return DeleteDC( obj );
    }

    EnterCriticalSection( &obj_map_cs );

    if ((entry = wine_rb_get( &obj_map, obj )))
    {
        struct obj_map_entry *obj_entry = WINE_RB_ENTRY_VALUE( entry, struct obj_map_entry, entry );
        wine_rb_remove( &obj_map, entry );
        hdc_list = obj_entry->list;
        HeapFree( GetProcessHeap(), 0, obj_entry );
    }

    LeaveCriticalSection( &obj_map_cs );

    while (hdc_list)
    {
        struct hdc_list *next = hdc_list->next;

        TRACE( "hdc %p has interest in %p\n", hdc_list->hdc, obj );

        hdc_list->delete( hdc_list->hdc, obj );
        HeapFree( GetProcessHeap(), 0, hdc_list );
        hdc_list = next;
    }

    return NtGdiDeleteObjectApp( obj );
}

/***********************************************************************
 *           GDI_hdc_using_object
 *
 * Call this if the dc requires DeleteObject notification
 */
void GDI_hdc_using_object( HGDIOBJ obj, HDC hdc, void (*delete)( HDC hdc, HGDIOBJ handle ))
{
    struct hdc_list *hdc_list;
    GDI_HANDLE_ENTRY *entry;

    TRACE( "obj %p hdc %p\n", obj, hdc );

    EnterCriticalSection( &obj_map_cs );
    if (!is_stock_object( obj ) && (entry = handle_entry( obj )))
    {
        struct obj_map_entry *map_entry;
        struct wine_rb_entry *entry;

        if (!(entry = wine_rb_get( &obj_map, obj )))
        {
            if (!(map_entry = HeapAlloc( GetProcessHeap(), 0, sizeof(*map_entry) )))
            {
                LeaveCriticalSection( &obj_map_cs );
                return;
            }
            map_entry->obj  = obj;
            map_entry->list = NULL;
            wine_rb_put( &obj_map, obj, &map_entry->entry );
        }
        else map_entry = WINE_RB_ENTRY_VALUE( entry, struct obj_map_entry, entry );

        for (hdc_list = map_entry->list; hdc_list; hdc_list = hdc_list->next)
            if (hdc_list->hdc == hdc) break;

        if (!hdc_list)
        {
            if (!(hdc_list = HeapAlloc( GetProcessHeap(), 0, sizeof(*hdc_list) )))
            {
                LeaveCriticalSection( &obj_map_cs );
                return;
            }
            hdc_list->hdc    = hdc;
            hdc_list->delete = delete;
            hdc_list->next   = map_entry->list;
            map_entry->list  = hdc_list;
        }
    }
    LeaveCriticalSection( &obj_map_cs );
}

/***********************************************************************
 *           GDI_hdc_not_using_object
 *
 */
void GDI_hdc_not_using_object( HGDIOBJ obj, HDC hdc )
{
    struct wine_rb_entry *entry;

    TRACE( "obj %p hdc %p\n", obj, hdc );

    EnterCriticalSection( &obj_map_cs );
    if ((entry = wine_rb_get( &obj_map, obj )))
    {
        struct obj_map_entry *map_entry = WINE_RB_ENTRY_VALUE( entry, struct obj_map_entry, entry );
        struct hdc_list **list_ptr, *hdc_list;

        for (list_ptr = &map_entry->list; *list_ptr; list_ptr = &(*list_ptr)->next)
        {
            if ((*list_ptr)->hdc != hdc) continue;

            hdc_list = *list_ptr;
            *list_ptr = hdc_list->next;
            HeapFree( GetProcessHeap(), 0, hdc_list );
            if (list_ptr == &map_entry->list && !*list_ptr)
            {
                wine_rb_remove( &obj_map, &map_entry->entry );
                HeapFree( GetProcessHeap(), 0, map_entry );
            }
            break;
        }
    }
    LeaveCriticalSection( &obj_map_cs );
}

/***********************************************************************
 *           SelectObject    (GDI32.@)
 *
 * Select a Gdi object into a device context.
 */
HGDIOBJ WINAPI SelectObject( HDC hdc, HGDIOBJ obj )
{
    DC_ATTR *dc_attr;
    HGDIOBJ ret;

    TRACE( "(%p,%p)\n", hdc, obj );

    obj = get_full_gdi_handle( obj );
    if (is_meta_dc( hdc )) return METADC_SelectObject( hdc, obj );
    if (!(dc_attr = get_dc_attr( hdc ))) return 0;
    if (dc_attr->emf && !EMFDC_SelectObject( dc_attr, obj )) return 0;

    switch (get_object_type( obj ))
    {
    case NTGDI_OBJ_PEN:
    case NTGDI_OBJ_EXTPEN:
        ret = NtGdiSelectPen( hdc, obj );
        break;
    case NTGDI_OBJ_BRUSH:
        ret = NtGdiSelectBrush( hdc, obj );
        break;
    case NTGDI_OBJ_FONT:
        ret = NtGdiSelectFont( hdc, obj );
        break;
    case NTGDI_OBJ_BITMAP:
        ret = NtGdiSelectBitmap( hdc, obj );
        break;
    case NTGDI_OBJ_REGION:
        ret = ULongToHandle(SelectClipRgn( hdc, obj ));
        break;
    default:
        return 0;
    }

    if (!ret) SetLastError( ERROR_INVALID_HANDLE );
    return ret;
}

/***********************************************************************
 *           GetObjectW    (GDI32.@)
 */
INT WINAPI GetObjectW( HGDIOBJ handle, INT count, void *buffer )
{
    int result;

    TRACE( "%p %d %p\n", handle, count, buffer );

    result = NtGdiExtGetObjectW( handle, count, buffer );
    if (!result && count)
    {
        switch(get_object_type( handle ))
        {
        case 0:
        case NTGDI_OBJ_BITMAP:
        case NTGDI_OBJ_BRUSH:
        case NTGDI_OBJ_FONT:
        case NTGDI_OBJ_PAL:
        case NTGDI_OBJ_PEN:
        case NTGDI_OBJ_EXTPEN:
            break;
        default:
            SetLastError( ERROR_INVALID_HANDLE );
        }
    }
    return result;
}

/***********************************************************************
 *           GetCurrentObject    (GDI32.@)
 */
HGDIOBJ WINAPI GetCurrentObject( HDC hdc, UINT type )
{
    unsigned int obj_type;

    switch (type)
    {
    case OBJ_EXTPEN: obj_type = NTGDI_OBJ_EXTPEN; break;
    case OBJ_PEN:    obj_type = NTGDI_OBJ_PEN; break;
    case OBJ_BRUSH:  obj_type = NTGDI_OBJ_BRUSH; break;
    case OBJ_PAL:    obj_type = NTGDI_OBJ_PAL; break;
    case OBJ_FONT:   obj_type = NTGDI_OBJ_FONT; break;
    case OBJ_BITMAP: obj_type = NTGDI_OBJ_SURF; break;
    case OBJ_REGION:
        /* tests show that OBJ_REGION is explicitly ignored */
        return 0;
    default:
        FIXME( "(%p,%d): unknown type.\n", hdc, type );
        return 0;
    }

    return NtGdiGetDCObject( hdc, obj_type );
}

/***********************************************************************
 *           GetStockObject    (GDI32.@)
 */
HGDIOBJ WINAPI DECLSPEC_HOTPATCH GetStockObject( INT obj )
{
    if (obj < 0 || obj > STOCK_LAST + 1 || obj == 9) return 0;

    /* Wine stores stock objects in predictable order, see init_stock_objects */
    switch (obj)
    {
    case OEM_FIXED_FONT:
        if (GetDpiForSystem() != 96) obj = 9;
        break;
    case SYSTEM_FONT:
        if (GetDpiForSystem() != 96) obj = STOCK_LAST + 2;
        break;
    case SYSTEM_FIXED_FONT:
        if (GetDpiForSystem() != 96) obj = STOCK_LAST + 3;
        break;
    case DEFAULT_GUI_FONT:
        if (GetDpiForSystem() != 96) obj = STOCK_LAST + 4;
        break;
    }

    return entry_to_handle( handle_entry( ULongToHandle( obj + FIRST_GDI_HANDLE )));
}

/***********************************************************************
 *           GetObjectA    (GDI32.@)
 */
INT WINAPI GetObjectA( HGDIOBJ handle, INT count, void *buffer )
{
    TRACE("%p %d %p\n", handle, count, buffer );

    if (get_object_type( handle ) == NTGDI_OBJ_FONT)
    {
        LOGFONTA *lfA = buffer;
        LOGFONTW lf;

        if (!buffer) return sizeof(*lfA);
        if (!GetObjectW( handle, sizeof(lf), &lf )) return 0;
        if (count > sizeof(*lfA)) count = sizeof(*lfA);
        memcpy( lfA, &lf, min( count, FIELD_OFFSET(LOGFONTA, lfFaceName) ));
        if (count > FIELD_OFFSET(LOGFONTA, lfFaceName))
        {
            WideCharToMultiByte( CP_ACP, 0, lf.lfFaceName, -1, lfA->lfFaceName,
                                 count - FIELD_OFFSET(LOGFONTA, lfFaceName), NULL, NULL );
            if (count == sizeof(*lfA)) lfA->lfFaceName[LF_FACESIZE - 1] = 0;
        }
        return count;
    }

    return GetObjectW( handle, count, buffer );
}

/***********************************************************************
 *           CreatePenIndirect    (GDI32.@)
 */
HPEN WINAPI CreatePenIndirect( const LOGPEN *pen )
{
    return CreatePen( pen->lopnStyle, pen->lopnWidth.x, pen->lopnColor );
}

/***********************************************************************
 *           CreatePen    (GDI32.@)
 */
HPEN WINAPI CreatePen( INT style, INT width, COLORREF color )
{
    if (style < 0 || style > PS_INSIDEFRAME) style = PS_SOLID;
    return NtGdiCreatePen( style, width, color, NULL );
}

/***********************************************************************
 *           ExtCreatePen    (GDI32.@)
 */
HPEN WINAPI ExtCreatePen( DWORD style, DWORD width, const LOGBRUSH *brush, DWORD style_count,
                          const DWORD *style_bits )
{
    ULONG brush_style = brush->lbStyle;
    ULONG_PTR hatch = brush->lbHatch;
    HPEN pen;

    if (brush_style == BS_DIBPATTERN)
    {
        if (!(hatch = (ULONG_PTR)GlobalLock( (HGLOBAL)hatch ))) return 0;
        brush_style = BS_DIBPATTERNPT;
    }

    pen = NtGdiExtCreatePen( style, width, brush_style, brush->lbColor, brush->lbHatch, hatch,
                             style_count, style_bits, /* FIXME */ 0, FALSE, NULL );

    if (brush->lbStyle == BS_DIBPATTERN) GlobalUnlock( (HGLOBAL)brush->lbHatch );
    return pen;
}

/***********************************************************************
 *           CreateBrushIndirect    (GDI32.@)
 */
HBRUSH WINAPI CreateBrushIndirect( const LOGBRUSH *brush )
{
    switch (brush->lbStyle)
    {
    case BS_NULL:
        return GetStockObject( NULL_BRUSH );
    case BS_SOLID:
        return CreateSolidBrush( brush->lbColor );
    case BS_HATCHED:
        return CreateHatchBrush( brush->lbHatch, brush->lbColor );
    case BS_PATTERN:
    case BS_PATTERN8X8:
        return CreatePatternBrush( (HBITMAP)brush->lbHatch );
    case BS_DIBPATTERN:
        return CreateDIBPatternBrush( (HGLOBAL)brush->lbHatch, brush->lbColor );
    case BS_DIBPATTERNPT:
        return CreateDIBPatternBrushPt( (void *)brush->lbHatch, brush->lbColor );
    default:
        WARN( "invalid brush style %u\n", brush->lbStyle );
        return 0;
    }
}

/***********************************************************************
 *           CreateSolidBrush    (GDI32.@)
 */
HBRUSH WINAPI CreateSolidBrush( COLORREF color )
{
    return NtGdiCreateSolidBrush( color, NULL );
}

/***********************************************************************
 *           CreateHatchBrush    (GDI32.@)
 */
HBRUSH WINAPI CreateHatchBrush( INT style, COLORREF color )
{
    return NtGdiCreateHatchBrushInternal( style, color, FALSE );
}

/***********************************************************************
 *           CreatePatternBrush    (GDI32.@)
 */
HBRUSH WINAPI CreatePatternBrush( HBITMAP bitmap )
{
    return NtGdiCreatePatternBrushInternal( bitmap, FALSE, FALSE );
}

/***********************************************************************
 *           CreateDIBPatternBrush    (GDI32.@)
 */
HBRUSH WINAPI CreateDIBPatternBrush( HGLOBAL hbitmap, UINT coloruse )
{
    HBRUSH brush;
    void *mem;

    TRACE( "%p\n", hbitmap );

    if (!(mem = GlobalLock( hbitmap ))) return 0;
    brush = NtGdiCreateDIBBrush( mem, coloruse, /* FIXME */ 0, FALSE, FALSE, hbitmap );
    GlobalUnlock( hbitmap );
    return brush;
}

/***********************************************************************
 *           CreateDIBPatternBrushPt    (GDI32.@)
 */
HBRUSH WINAPI CreateDIBPatternBrushPt( const void *data, UINT coloruse )
{
    return NtGdiCreateDIBBrush( data, coloruse, /* FIXME */ 0, FALSE, FALSE, data );
}

/***********************************************************************
 *           CreateBitmapIndirect (GDI32.@)
 */
HBITMAP WINAPI CreateBitmapIndirect( const BITMAP *bmp )
{
    if (!bmp || bmp->bmType)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return NULL;
    }

    return CreateBitmap( bmp->bmWidth, bmp->bmHeight, bmp->bmPlanes,
                         bmp->bmBitsPixel, bmp->bmBits );
}

/******************************************************************************
 *           CreateBitmap (GDI32.@)
 *
 * Creates a bitmap with the specified info.
 */
HBITMAP WINAPI CreateBitmap( INT width, INT height, UINT planes,
                             UINT bpp, const void *bits )
{
    if (!width || !height)
        return GetStockObject( STOCK_LAST + 1 ); /* default 1x1 bitmap */

    return NtGdiCreateBitmap( width, height, planes, bpp, bits );
}

/******************************************************************************
 *           CreateCompatibleBitmap    (GDI32.@)
 *
 * Creates a bitmap compatible with the DC.
 */
HBITMAP WINAPI CreateCompatibleBitmap( HDC hdc, INT width, INT height )
{
    if (!width || !height)
        return GetStockObject( STOCK_LAST + 1 ); /* default 1x1 bitmap */

    return NtGdiCreateCompatibleBitmap( hdc, width, height );
}

/******************************************************************************
 *           CreateDiscardableBitmap (GDI32.@)
 *
 * Creates a discardable bitmap.
 */
HBITMAP WINAPI CreateDiscardableBitmap( HDC hdc, INT width, INT height )
{
    return CreateCompatibleBitmap( hdc, width, height );
}

/***********************************************************************
 *           ExtCreateRegion   (GDI32.@)
 *
 * Creates a region as specified by the transformation data and region data.
 */
HRGN WINAPI ExtCreateRegion( const XFORM *xform, DWORD count, const RGNDATA *data )
{
    if (!data)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return 0;
    }

    return NtGdiExtCreateRegion( xform, count, data );
}

/***********************************************************************
 *           CreatePolyPolygonRgn    (GDI32.@)
 */
HRGN WINAPI CreatePolyPolygonRgn( const POINT *points, const INT *counts, INT count, INT mode )
{
    ULONG ret = NtGdiPolyPolyDraw( ULongToHandle(mode), points, (const ULONG *)counts,
                                   count, NtGdiPolyPolygonRgn );
    return ULongToHandle( ret );
}

/***********************************************************************
 *           CreateRectRgnIndirect    (GDI32.@)
 *
 * Creates a simple rectangular region.
 */
HRGN WINAPI CreateRectRgnIndirect( const RECT* rect )
{
    return NtGdiCreateRectRgn( rect->left, rect->top, rect->right, rect->bottom );
}

/***********************************************************************
 *           CreateEllipticRgnIndirect    (GDI32.@)
 *
 * Creates an elliptical region.
 */
HRGN WINAPI CreateEllipticRgnIndirect( const RECT *rect )
{
    return NtGdiCreateEllipticRgn( rect->left, rect->top, rect->right, rect->bottom );
}

/***********************************************************************
 *           CreatePolygonRgn    (GDI32.@)
 */
HRGN WINAPI CreatePolygonRgn( const POINT *points, INT count, INT mode )
{
    return CreatePolyPolygonRgn( points, &count, 1, mode );
}

/***********************************************************************
 *           MirrorRgn    (GDI32.@)
 */
BOOL WINAPI MirrorRgn( HWND hwnd, HRGN hrgn )
{
    return NtUserMirrorRgn( hwnd, hrgn );
}

/***********************************************************************
 *           CreateColorSpaceA    (GDI32.@)
 */
HCOLORSPACE WINAPI CreateColorSpaceA( LOGCOLORSPACEA *cs )
{
    FIXME( "stub\n" );
    return 0;
}

/***********************************************************************
 *           CreateColorSpaceW    (GDI32.@)
 */
HCOLORSPACE WINAPI CreateColorSpaceW( LOGCOLORSPACEW *cs )
{
    FIXME( "stub\n" );
    return 0;
}

/***********************************************************************
 *           DeleteColorSpace     (GDI32.@)
 */
BOOL WINAPI DeleteColorSpace( HCOLORSPACE cs )
{
    FIXME( "stub\n" );
    return TRUE;
}

/***********************************************************************
 *           GetColorSpace    (GDI32.@)
 */
HCOLORSPACE WINAPI GetColorSpace( HDC hdc )
{
    FIXME( "stub\n" );
    return 0;
}

/***********************************************************************
 *           SetColorSpace     (GDI32.@)
 */
HCOLORSPACE WINAPI SetColorSpace( HDC hdc, HCOLORSPACE cs )
{
    FIXME( "stub\n" );
    return cs;
}

/***********************************************************************
 *           CreatePalette     (GDI32.@)
 */
HPALETTE WINAPI CreatePalette( const LOGPALETTE *palette )
{
    if (!palette) return 0;
    return NtGdiCreatePaletteInternal( palette, palette->palNumEntries );
}

/***********************************************************************
 *           GetPaletteEntries    (GDI32.@)
 */
UINT WINAPI GetPaletteEntries( HPALETTE palette, UINT start, UINT count, PALETTEENTRY *entries )
{
    return NtGdiDoPalette( palette, start, count, entries, NtGdiGetPaletteEntries, TRUE );
}

/***********************************************************************
 *           SetPaletteEntries    (GDI32.@)
 */
UINT WINAPI SetPaletteEntries( HPALETTE palette, UINT start, UINT count,
                               const PALETTEENTRY *entries )
{
    palette = get_full_gdi_handle( palette );
    return NtGdiDoPalette( palette, start, count, (void *)entries, NtGdiSetPaletteEntries, FALSE );
}

/***********************************************************************
 *           AnimatePalette    (GDI32.@)
 */
BOOL WINAPI AnimatePalette( HPALETTE palette, UINT start, UINT count, const PALETTEENTRY *entries )
{
    palette = get_full_gdi_handle( palette );
    return NtGdiDoPalette( palette, start, count, (void *)entries, NtGdiAnimatePalette, FALSE );
}

/* first and last 10 entries are the default system palette entries */
static const PALETTEENTRY default_system_palette_low[] =
{
    { 0x00, 0x00, 0x00 }, { 0x80, 0x00, 0x00 }, { 0x00, 0x80, 0x00 }, { 0x80, 0x80, 0x00 },
    { 0x00, 0x00, 0x80 }, { 0x80, 0x00, 0x80 }, { 0x00, 0x80, 0x80 }, { 0xc0, 0xc0, 0xc0 },
    { 0xc0, 0xdc, 0xc0 }, { 0xa6, 0xca, 0xf0 }
};
static const PALETTEENTRY default_system_palette_high[] =
{
    { 0xff, 0xfb, 0xf0 }, { 0xa0, 0xa0, 0xa4 }, { 0x80, 0x80, 0x80 }, { 0xff, 0x00, 0x00 },
    { 0x00, 0xff, 0x00 }, { 0xff, 0xff, 0x00 }, { 0x00, 0x00, 0xff }, { 0xff, 0x00, 0xff },
    { 0x00, 0xff, 0xff }, { 0xff, 0xff, 0xff }
};

/***********************************************************************
 *           GetSystemPaletteEntries    (GDI32.@)
 *
 * Gets range of palette entries.
 */
UINT WINAPI GetSystemPaletteEntries( HDC hdc, UINT start, UINT count, PALETTEENTRY *entries )
{
    UINT i, ret;

    ret = NtGdiDoPalette( hdc, start, count, (void *)entries,
                          NtGdiGetSystemPaletteEntries, FALSE );
    if (ret) return ret;

    /* always fill output, even if hdc is an invalid handle */
    if (!entries || start >= 256) return 0;
    if (start + count > 256) count = 256 - start;

    for (i = 0; i < count; i++)
    {
        if (start + i < 10)
            entries[i] = default_system_palette_low[start + i];
        else if (start + i >= 246)
            entries[i] = default_system_palette_high[start + i - 246];
        else
            memset( &entries[i], 0, sizeof(entries[i]) );
    }

    return 0;
}

/***********************************************************************
 *           CreateDIBitmap    (GDI32.@)
 */
HBITMAP WINAPI CreateDIBitmap( HDC hdc, const BITMAPINFOHEADER *header, DWORD init,
                               const void *bits, const BITMAPINFO *data, UINT coloruse )
{
    int width, height;

    if (!header) return 0;

    if (header->biSize == sizeof(BITMAPCOREHEADER))
    {
        const BITMAPCOREHEADER *core = (const BITMAPCOREHEADER *)header;
        width  = core->bcWidth;
        height = core->bcHeight;
    }
    else if (header->biSize >= sizeof(BITMAPINFOHEADER))
    {
        if (header->biCompression == BI_JPEG || header->biCompression == BI_PNG) return 0;
        width  = header->biWidth;
        height = header->biHeight;
    }
    else return 0;

    if (!width || !height) return GetStockObject( STOCK_LAST + 1 ); /* default 1x1 bitmap */
    return NtGdiCreateDIBitmapInternal( hdc, width, height, init, bits, data, coloruse,
                                        0, 0, 0, 0 );
}

/***********************************************************************
 *           CreateDIBSection    (GDI32.@)
 */
HBITMAP WINAPI DECLSPEC_HOTPATCH CreateDIBSection( HDC hdc, const BITMAPINFO *bmi, UINT usage,
                                                   void **bits, HANDLE section, DWORD offset )
{
    return NtGdiCreateDIBSection( hdc, section, offset, bmi, usage, 0, 0, 0, bits );
}

/***********************************************************************
 *           GetDIBits    (win32u.@)
 */
INT WINAPI DECLSPEC_HOTPATCH GetDIBits( HDC hdc, HBITMAP hbitmap, UINT startscan, UINT lines,
                                        void *bits, BITMAPINFO *info, UINT coloruse )
{
    return NtGdiGetDIBitsInternal( hdc, hbitmap, startscan, lines, bits, info, coloruse, 0, 0 );
}

/***********************************************************************
 *           GetDIBColorTable    (GDI32.@)
 */
UINT WINAPI GetDIBColorTable( HDC hdc, UINT start, UINT count, RGBQUAD *colors )
{
    return NtGdiDoPalette( hdc, start, count, colors, NtGdiGetDIBColorTable, TRUE );
}

/***********************************************************************
 *           SetDIBColorTable    (GDI32.@)
 */
UINT WINAPI SetDIBColorTable( HDC hdc, UINT start, UINT count, const RGBQUAD *colors )
{
    return NtGdiDoPalette( hdc, start, count, (void *)colors, NtGdiSetDIBColorTable, FALSE );
}

/***********************************************************************
 *           D3DKMTOpenAdapterFromGdiDisplayName    (GDI32.@)
 */
NTSTATUS WINAPI D3DKMTOpenAdapterFromGdiDisplayName( D3DKMT_OPENADAPTERFROMGDIDISPLAYNAME *desc )
{
    TRACE("(%p)\n", desc);

    if (!desc) return STATUS_UNSUCCESSFUL;
    return NtUserD3DKMTOpenAdapterFromGdiDisplayName( desc );
}

/***********************************************************************
 *           SetObjectOwner    (GDI32.@)
 */
void WINAPI SetObjectOwner( HGDIOBJ handle, HANDLE owner )
{
    /* Nothing to do */
}

/***********************************************************************
 *           GdiInitializeLanguagePack    (GDI32.@)
 */
DWORD WINAPI GdiInitializeLanguagePack( DWORD arg )
{
    FIXME( "stub\n" );
    return 0;
}

/***********************************************************************
 *           GdiGetBatchLimit    (GDI32.@)
 */
DWORD WINAPI GdiGetBatchLimit(void)
{
    return 1;  /* FIXME */
}

/***********************************************************************
 *           GdiSetBatchLimit    (GDI32.@)
 */
DWORD WINAPI GdiSetBatchLimit( DWORD limit )
{
    return 1; /* FIXME */
}

/* Solid colors to enumerate */
static const COLORREF solid_colors[] =
{
    RGB(0x00,0x00,0x00), RGB(0xff,0xff,0xff),
    RGB(0xff,0x00,0x00), RGB(0x00,0xff,0x00),
    RGB(0x00,0x00,0xff), RGB(0xff,0xff,0x00),
    RGB(0xff,0x00,0xff), RGB(0x00,0xff,0xff),
    RGB(0x80,0x00,0x00), RGB(0x00,0x80,0x00),
    RGB(0x80,0x80,0x00), RGB(0x00,0x00,0x80),
    RGB(0x80,0x00,0x80), RGB(0x00,0x80,0x80),
    RGB(0x80,0x80,0x80), RGB(0xc0,0xc0,0xc0)
};

/***********************************************************************
 *           EnumObjects    (GDI32.@)
 */
INT WINAPI EnumObjects( HDC hdc, INT type, GOBJENUMPROC enum_func, LPARAM param )
{
    UINT i;
    INT retval = 0;
    LOGPEN pen;
    LOGBRUSH brush;

    TRACE( "%p %d %p %08Ix\n", hdc, type, enum_func, param );

    switch(type)
    {
    case OBJ_PEN:
        /* Enumerate solid pens */
        for (i = 0; i < ARRAY_SIZE(solid_colors); i++)
        {
            pen.lopnStyle   = PS_SOLID;
            pen.lopnWidth.x = 1;
            pen.lopnWidth.y = 0;
            pen.lopnColor   = solid_colors[i];
            retval = enum_func( &pen, param );
            TRACE( "solid pen %08lx, ret=%d\n", solid_colors[i], retval );
            if (!retval) break;
        }
        break;

    case OBJ_BRUSH:
        /* Enumerate solid brushes */
        for (i = 0; i < ARRAY_SIZE(solid_colors); i++)
        {
            brush.lbStyle = BS_SOLID;
            brush.lbColor = solid_colors[i];
            brush.lbHatch = 0;
            retval = enum_func( &brush, param );
            TRACE( "solid brush %08lx, ret=%d\n", solid_colors[i], retval );
            if (!retval) break;
        }

        /* Now enumerate hatched brushes */
        for (i = HS_HORIZONTAL; retval && i <= HS_DIAGCROSS; i++)
        {
            brush.lbStyle = BS_HATCHED;
            brush.lbColor = RGB(0,0,0);
            brush.lbHatch = i;
            retval = enum_func( &brush, param );
            TRACE( "hatched brush %d, ret=%d\n", i, retval );
        }
        break;

    default:
        /* FIXME: implement Win32 types */
        WARN( "(%d): Invalid type\n", type );
        break;
    }

    return retval;
}

/***********************************************************************
 *           CombineTransform  (GDI32.@)
 *
 * Combines two transformation matrices.
 */
BOOL WINAPI CombineTransform( XFORM *result, const XFORM *xform1, const XFORM *xform2 )
{
    XFORM r;

    if (!result || !xform1 || !xform2) return FALSE;

    /* Create the result in a temporary XFORM, since result may be
     * equal to xform1 or xform2 */
    r.eM11 = xform1->eM11 * xform2->eM11 + xform1->eM12 * xform2->eM21;
    r.eM12 = xform1->eM11 * xform2->eM12 + xform1->eM12 * xform2->eM22;
    r.eM21 = xform1->eM21 * xform2->eM11 + xform1->eM22 * xform2->eM21;
    r.eM22 = xform1->eM21 * xform2->eM12 + xform1->eM22 * xform2->eM22;
    r.eDx  = xform1->eDx  * xform2->eM11 + xform1->eDy  * xform2->eM21 + xform2->eDx;
    r.eDy  = xform1->eDx  * xform2->eM12 + xform1->eDy  * xform2->eM22 + xform2->eDy;

    *result = r;
    return TRUE;
}

/***********************************************************************
 *           LineDDA   (GDI32.@)
 */
BOOL WINAPI LineDDA( INT x_start, INT y_start, INT x_end, INT y_end,
                     LINEDDAPROC callback, LPARAM lparam )
{
    INT xadd = 1, yadd = 1;
    INT err,erradd;
    INT cnt;
    INT dx = x_end - x_start;
    INT dy = y_end - y_start;

    TRACE( "(%d, %d), (%d, %d), %p, %Ix\n", x_start, y_start,
           x_end, y_end, callback, lparam );

    if (dx < 0)
    {
        dx = -dx;
        xadd = -1;
    }
    if (dy < 0)
    {
        dy = -dy;
        yadd = -1;
    }
    if (dx > dy)  /* line is "more horizontal" */
    {
        err = 2*dy - dx; erradd = 2*dy - 2*dx;
        for(cnt = 0;cnt < dx; cnt++)
        {
            callback( x_start, y_start, lparam );
            if (err > 0)
            {
                y_start += yadd;
                err += erradd;
            }
            else err += 2*dy;
            x_start += xadd;
        }
    }
    else   /* line is "more vertical" */
    {
        err = 2*dx - dy; erradd = 2*dx - 2*dy;
        for(cnt = 0; cnt < dy; cnt++)
        {
            callback( x_start, y_start, lparam );
            if (err > 0)
            {
                x_start += xadd;
                err += erradd;
            }
            else err += 2*dx;
            y_start += yadd;
        }
    }
    return TRUE;
}

/***********************************************************************
 *           GdiDllInitialize    (GDI32.@)
 *
 * Stub entry point, some games (CoD: Black Ops 3) call it directly.
 */
BOOL WINAPI GdiDllInitialize( HINSTANCE inst, DWORD reason, LPVOID reserved )
{
    FIXME( "stub\n" );
    return TRUE;
}

/***********************************************************************
 *           GdiConvert* / GdiGetLocal* / GdiCreateLocal*   (GDI32.@)
 */
HBITMAP WINAPI GdiConvertBitmap( HBITMAP hbm ) { return hbm; }
HBRUSH WINAPI GdiConvertBrush( HBRUSH hbr ) { return hbr; }
HDC WINAPI GdiConvertDC( HDC hdc ) { return hdc; }
HDC WINAPI GdiConvertAndCheckDC( HDC hdc ) { return hdc; }
HENHMETAFILE WINAPI GdiConvertEnhMetaFile( HENHMETAFILE hmf ) { return hmf; }
HFONT WINAPI GdiConvertFont( HFONT hfont ) { return hfont; }
HGLOBAL WINAPI GdiConvertMetaFilePict( HGLOBAL hmf ) { return hmf; }
HPALETTE WINAPI GdiConvertPalette( HPALETTE hpal ) { return hpal; }
HRGN WINAPI GdiConvertRegion( HRGN hrgn ) { return hrgn; }
HENHMETAFILE WINAPI GdiCreateLocalEnhMetaFile( HENHMETAFILE hmf ) { return hmf; }
HGLOBAL WINAPI GdiCreateLocalMetaFilePict( HGLOBAL hmf ) { return hmf; }
HBRUSH WINAPI GdiGetLocalBrush( HBRUSH hbr ) { return hbr; }
HDC WINAPI GdiGetLocalDC( HDC hdc ) { return hdc; }
HFONT WINAPI GdiGetLocalFont( HFONT hfont ) { return hfont; }
BOOL WINAPI GdiDeleteLocalDC( HDC hdc ) { return TRUE; }
BOOL WINAPI GdiReleaseLocalDC( HDC hdc ) { return TRUE; }
BOOL WINAPI GdiCleanCacheDC( HDC hdc ) { return hdc != 0; }
BOOL WINAPI GdiSetAttrs( HDC hdc ) { return TRUE; }
BOOL WINAPI GdiSetServerAttr( HDC hdc, PVOID attr ) { return TRUE; }

HBRUSH WINAPI SelectBrushLocal( HDC hdc, HBRUSH hbr )
{
    return SelectObject( hdc, hbr );
}

HFONT WINAPI SelectFontLocal( HDC hdc, HFONT hfont )
{
    return SelectObject( hdc, hfont );
}

DWORD WINAPI SetFontEnumeration( DWORD flags )
{
    return 0;
}

BOOL WINAPI UnloadNetworkFonts( DWORD flags )
{
    return TRUE;
}

INT WINAPI AddFontResourceTracking( LPCSTR filename, DWORD unk )
{
    return AddFontResourceA( filename );
}

BOOL WINAPI RemoveFontResourceTracking( LPCSTR filename, DWORD unk )
{
    return RemoveFontResourceA( filename );
}

BOOL WINAPI GetETM( HDC hdc, void *etm )
{
    if (!hdc || !etm) return FALSE;
    return FALSE;
}

DWORD WINAPI GetGlyphOutlineWow( HDC hdc, UINT ch, UINT format, GLYPHMETRICS *gm,
                                 DWORD size, void *buf, const MAT2 *mat )
{
    return GetGlyphOutlineW( hdc, ch, format, gm, size, buf, mat );
}

DWORD WINAPI DeviceCapabilitiesExA( LPCSTR driver, LPCSTR device, LPCSTR port,
                                    WORD cap, LPSTR output, const DEVMODEA *dm )
{
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ~0u;
}

DWORD WINAPI DeviceCapabilitiesExW( LPCWSTR driver, LPCWSTR device, LPCWSTR port,
                                    WORD cap, LPWSTR output, const DEVMODEW *dm )
{
    SetLastError( ERROR_CALL_NOT_IMPLEMENTED );
    return ~0u;
}

BOOL WINAPI GdiPlayDCScript( HDC hdc, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6 )
{
    return FALSE;
}

BOOL WINAPI GdiPlayJournal( HDC hdc, DWORD a2, DWORD a3, DWORD a4, DWORD a5 )
{
    return FALSE;
}

BOOL WINAPI GdiPlayScript( HDC hdc, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7 )
{
    return FALSE;
}

DWORD WINAPI gdiPlaySpoolStream( DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6 )
{
    return 0;
}

/***********************************************************************
 *           Win11 GDI / DPI / DC / Bitmap / Engine / D3DKMT helpers
 */
HDC WINAPI CreateDCExW( LPCWSTR driver, LPCWSTR device, LPCWSTR output,
                        const DEVMODEW *initdata, DWORD flags )
{
    return CreateDCW( driver, device, output, initdata );
}

HBITMAP WINAPI CreateDPIScaledDIBSection( HDC hdc, const BITMAPINFO *bmi, UINT usage,
                                          void **bits, HANDLE section, DWORD offset, UINT dpi )
{
    return CreateDIBSection( hdc, bmi, usage, bits, section, offset );
}

HBITMAP WINAPI CreateScaledCompatibleBitmap( HDC hdc, INT width, INT height, UINT scale )
{
    return CreateCompatibleBitmap( hdc, width, height );
}

HBITMAP WINAPI CreateSessionMappedDIBSection( HDC hdc, HANDLE section, DWORD offset,
                                              const BITMAPINFO *bmi, UINT usage )
{
    return CreateDIBSection( hdc, bmi, usage, NULL, section, offset );
}

HFONT WINAPI GetHFONT( HDC hdc )
{
    return GetCurrentObject( hdc, OBJ_FONT );
}

UINT WINAPI GetDCDpiScaleValue( HDC hdc )
{
    INT dpi = GetDeviceCaps( hdc, LOGPIXELSX );
    return dpi >= 96 ? (UINT)(dpi / 96) : 1;
}

NTSTATUS WINAPI GetCurrentDpiInfo( HMONITOR monitor, void *info )
{
    if (!info) return STATUS_INVALID_PARAMETER;
    memset( info, 0, 96 );
    return STATUS_SUCCESS;
}

DWORD WINAPI GetBitmapAttributes( HBITMAP hbm )
{
    if (GetObjectType( hbm ) != OBJ_BITMAP) return ~0u;
    return 0;
}

DWORD WINAPI GetBrushAttributes( HBRUSH hbr )
{
    if (GetObjectType( hbr ) != OBJ_BRUSH) return ~0u;
    return 0;
}

UINT WINAPI GdiGetBitmapBitsSize( const BITMAPINFO *bmi )
{
    INT width, height;
    WORD bpp;
    UINT stride;

    if (!bmi) return 0;
    if (bmi->bmiHeader.biSize == sizeof(BITMAPCOREHEADER))
    {
        const BITMAPCOREHEADER *core = (const BITMAPCOREHEADER *)&bmi->bmiHeader;
        width = core->bcWidth;
        height = core->bcHeight;
        bpp = core->bcBitCount;
    }
    else if (bmi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER))
    {
        if (bmi->bmiHeader.biSizeImage) return bmi->bmiHeader.biSizeImage;
        width = bmi->bmiHeader.biWidth;
        height = bmi->bmiHeader.biHeight;
        if (height < 0) height = -height;
        bpp = bmi->bmiHeader.biBitCount;
    }
    else return 0;

    if (width <= 0 || height <= 0 || !bpp) return 0;
    stride = (((UINT)width * bpp + 31) & ~31u) / 8;
    return stride * (UINT)height;
}

void WINAPI GdiSetLastError( DWORD err )
{
    SetLastError( err );
}

BOOL WINAPI GdiValidateHandle( HGDIOBJ obj )
{
    return GetObjectType( obj ) != 0;
}

HGDIOBJ WINAPI GdiFixUpHandle( HGDIOBJ obj )
{
    return obj;
}

BOOL WINAPI GdiIsScreenDC( HDC hdc )
{
    return GetObjectType( hdc ) == OBJ_DC && GetDeviceCaps( hdc, TECHNOLOGY ) == DT_RASDISPLAY;
}

BOOL WINAPI InternalDeleteDC( HDC hdc )
{
    return DeleteDC( hdc );
}

BOOL WINAPI InternalDeleteObject( HGDIOBJ obj )
{
    return DeleteObject( obj );
}

HDC WINAPI ModerncoreCreateICW( LPCWSTR driver, LPCWSTR device, LPCWSTR output,
                                const DEVMODEW *initdata )
{
    return CreateICW( driver, device, output, initdata );
}

BOOL WINAPI ModerncoreDeleteDC( HDC hdc )
{
    return DeleteDC( hdc );
}

BOOL WINAPI ModerncoreGdiInit(void)
{
    return TRUE;
}

BOOL WINAPI Gdi32DllInitialize( HINSTANCE inst, DWORD reason, void *reserved )
{
    return TRUE;
}

void WINAPI GdiProcessSetup(void)
{
}

BOOL WINAPI GdiAddInitialFonts(void)
{
    return TRUE;
}

BOOL WINAPI GdiWaitForTextReady(void)
{
    return TRUE;
}

BOOL WINAPI GdiSupportsFontChangeEvent(void)
{
    return FALSE;
}

BOOL WINAPI GdiCurrentProcessSplWow64(void)
{
    return FALSE;
}

void WINAPI GdiDisableUMPDSandboxing(void)
{
}

BOOL WINAPI GdiIsUMPDSandboxingEnabled(void)
{
    return FALSE;
}

void WINAPI GdiLoadType1Fonts(void)
{
}

struct polypatblt_item
{
    INT x;
    INT y;
    INT width;
    INT height;
    union
    {
        HBRUSH hBrush;
        COLORREF clr;
    } u;
};

BOOL WINAPI PolyPatBlt( HDC hdc, DWORD rop, const struct polypatblt_item *rects,
                        DWORD count, DWORD mode )
{
    DWORD i;
    BOOL ret = TRUE;

    if (!hdc || (count && !rects))
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }

    for (i = 0; i < count; i++)
    {
        HBRUSH old_brush = NULL;
        if (rects[i].u.hBrush)
            old_brush = SelectObject( hdc, rects[i].u.hBrush );
        if (!PatBlt( hdc, rects[i].x, rects[i].y, rects[i].width, rects[i].height, rop ))
            ret = FALSE;
        if (old_brush)
            SelectObject( hdc, old_brush );
    }
    return ret;
}

DWORD WINAPI SetLayoutWidth( HDC hdc, LONG width, DWORD layout )
{
    return SetLayout( hdc, layout );
}

BOOL WINAPI IsValidEnhMetaRecord( const void *ht, const ENHMETARECORD *emr )
{
    return emr && emr->nSize >= 8 && !(emr->nSize & 3);
}

BOOL WINAPI IsValidEnhMetaRecordOffExt( const void *ht, const ENHMETARECORD *emr,
                                        UINT offset, UINT extent )
{
    if (!IsValidEnhMetaRecord( ht, emr )) return FALSE;
    if (offset > emr->nSize || extent > emr->nSize - offset) return FALSE;
    return TRUE;
}

/* Engine helpers */
HANDLE WINAPI EngCreateSemaphore(void)
{
    CRITICAL_SECTION *cs = HeapAlloc( GetProcessHeap(), 0, sizeof(*cs) );
    if (cs) InitializeCriticalSection( cs );
    return cs;
}

void WINAPI EngAcquireSemaphore( HANDLE sem )
{
    if (sem) EnterCriticalSection( (CRITICAL_SECTION *)sem );
}

void WINAPI EngReleaseSemaphore( HANDLE sem )
{
    if (sem) LeaveCriticalSection( (CRITICAL_SECTION *)sem );
}

void WINAPI EngDeleteSemaphore( HANDLE sem )
{
    if (sem)
    {
        DeleteCriticalSection( (CRITICAL_SECTION *)sem );
        HeapFree( GetProcessHeap(), 0, sem );
    }
}

HANDLE WINAPI EngLoadModule( LPWSTR name )
{
    return LoadLibraryExW( name, NULL, LOAD_LIBRARY_AS_DATAFILE );
}

void WINAPI EngFreeModule( HANDLE mod )
{
    if (mod) FreeLibrary( mod );
}

void * WINAPI EngFindResource( HANDLE mod, INT name, INT type, ULONG *size )
{
    HRSRC res;
    HGLOBAL mem;

    if (!mod) return NULL;
    res = FindResourceW( mod, MAKEINTRESOURCEW( name ), MAKEINTRESOURCEW( type ));
    if (!res) return NULL;
    if (size) *size = SizeofResource( mod, res );
    mem = LoadResource( mod, res );
    return mem ? LockResource( mem ) : NULL;
}

void WINAPI EngGetCurrentCodePage( USHORT *oem_cp, USHORT *ansi_cp )
{
    if (oem_cp) *oem_cp = (USHORT)GetOEMCP();
    if (ansi_cp) *ansi_cp = (USHORT)GetACP();
}

struct eng_time_fields
{
    USHORT usYear;
    USHORT usMonth;
    USHORT usDay;
    USHORT usHour;
    USHORT usMinute;
    USHORT usSecond;
    USHORT usMilliseconds;
    USHORT usWeekday;
};

void WINAPI EngQueryLocalTime( struct eng_time_fields *tf )
{
    SYSTEMTIME st;
    if (!tf) return;
    GetLocalTime( &st );
    tf->usYear = st.wYear;
    tf->usMonth = st.wMonth;
    tf->usDay = st.wDay;
    tf->usHour = st.wHour;
    tf->usMinute = st.wMinute;
    tf->usSecond = st.wSecond;
    tf->usMilliseconds = st.wMilliseconds;
    tf->usWeekday = st.wDayOfWeek;
}

INT WINAPI EngMultiByteToWideChar( UINT cp, LPWSTR dst, INT dst_bytes, LPCSTR src, INT src_bytes )
{
    return MultiByteToWideChar( cp, 0, src, src_bytes, dst, dst_bytes / sizeof(WCHAR) );
}

INT WINAPI EngWideCharToMultiByte( UINT cp, LPWSTR src, INT src_bytes, LPSTR dst, INT dst_bytes )
{
    return WideCharToMultiByte( cp, 0, src, src_bytes / sizeof(WCHAR), dst, dst_bytes, NULL, NULL );
}

void * WINAPI EngComputeGlyphSet( INT codepage, INT first_char, INT num_chars )
{
    return NULL;
}

HBITMAP WINAPI EngCreateBitmap( SIZE size, LONG width, ULONG format, ULONG flags, void *bits )
{
    return NULL;
}

HBITMAP WINAPI EngCreateDeviceBitmap( HANDLE dhsurf, SIZE size, ULONG format )
{
    return NULL;
}

HANDLE WINAPI EngCreateDeviceSurface( HANDLE dhsurf, SIZE size, ULONG format )
{
    return NULL;
}

HPALETTE WINAPI EngCreatePalette( ULONG mode, ULONG num_colors, ULONG *colors,
                                  ULONG red, ULONG green, ULONG blue )
{
    return NULL;
}

BOOL WINAPI EngDeletePalette( HPALETTE hpal )
{
    return DeleteObject( hpal );
}

BOOL WINAPI EngDeleteSurface( HANDLE hsurf )
{
    return DeleteObject( hsurf );
}

LPWSTR WINAPI EngGetDriverName( HANDLE hdev )
{
    return NULL;
}

LPWSTR WINAPI EngGetPrinterDataFileName( HANDLE hdev )
{
    return NULL;
}

BOOL WINAPI EngQueryEMFInfo( HANDLE hdev, void *info )
{
    return FALSE;
}

ULONG * WINAPI XLATEOBJ_piVector( void *pxlo )
{
    return NULL;
}

/* D3DKMT helpers */
NTSTATUS WINAPI D3DKMTNetDispStartMiracastDisplayDevice2( void *a1, void *a2, void *a3 )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTNetDispStartMiracastDisplayDeviceEx( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTPinDirectFlipResources( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTQueryFeatureInterface( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTRegisterTrimNotification( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTSetDisplayPrivateDriverFormat( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTSetVidPnSourceOwner1( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTSignalSynchronizationObject2( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTUnpinDirectFlipResources( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTUnregisterTrimNotification( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI D3DKMTWaitForSynchronizationObject2( void *arg )
{
    return STATUS_NOT_IMPLEMENTED;
}

/* Internal GDI spooler / EMF / tracking helpers */
BOOL WINAPI GdiAddGlsBounds( HDC hdc, const RECTL *bounds ) { return FALSE; }
BOOL WINAPI GdiAddGlsRecord( HDC hdc, DWORD cb, const BYTE *pb, const RECTL *bounds ) { return FALSE; }
BOOL WINAPI GdiArtificialDecrementDriver( LPWSTR driver, BOOL flag ) { return FALSE; }
BOOL WINAPI GdiConsoleTextOut( HDC hdc, const void *polytext, UINT count, const RECTL *bounds ) { return FALSE; }
HBITMAP WINAPI GdiConvertBitmapV5( const void *src, DWORD src_size, DWORD fmt, DWORD flags ) { return NULL; }
BOOL WINAPI GdiEndDocEMF( HANDLE spool ) { return FALSE; }
BOOL WINAPI GdiEndPageEMF( HANDLE spool, DWORD flags ) { return FALSE; }
HDC WINAPI GdiGetDC( HANDLE spool ) { return NULL; }
BOOL WINAPI GdiGetEntry( UINT idx, void *entry ) { return FALSE; }
DWORD WINAPI GdiGetPageCount( HANDLE spool ) { return 0; }
HANDLE WINAPI GdiGetPageHandle( HANDLE spool, DWORD page, DWORD *type ) { return NULL; }
BOOL WINAPI GdiGetVariationStoreDelta( void *a1, void *a2, void *a3, void *a4, void *a5, void *a6 ) { return FALSE; }
BOOL WINAPI GdiHandleBeingTracked( HGDIOBJ obj ) { return FALSE; }
BOOL WINAPI GdiPlayEMF( LPWSTR printer, DEVMODEW *dm, LPWSTR doc, void *cb, HANDLE spool ) { return FALSE; }
BOOL WINAPI GdiPlayPageEMF( HANDLE spool, HANDLE hemf, RECT *rc_doc, RECT *rc_border, RECT *rc_clip ) { return FALSE; }
BOOL WINAPI GdiPlayPrivatePageEMF( HANDLE spool, DWORD len, BYTE *buf ) { return FALSE; }
DWORD WINAPI GdiPrinterThunk( void *in_buf, ULONG in_size, void *out_buf, ULONG out_size ) { return 0; }
void * WINAPI GdiQueryTable(void) { return NULL; }
void WINAPI GdiReleaseDC( HDC hdc ) { if (hdc) DeleteDC( hdc ); }
BOOL WINAPI GdiResetDCEMF( HANDLE spool, DEVMODEW *dm ) { return FALSE; }
BOOL WINAPI GdiStartDocEMF( HANDLE spool, DOCINFOW *di ) { return FALSE; }
BOOL WINAPI GdiStartPageEMF( HANDLE spool ) { return FALSE; }
void WINAPI GdiTrackHCreate( HGDIOBJ obj ) {}
void WINAPI GdiTrackHDelete( HGDIOBJ obj ) {}
BOOL WINAPI GdipIsAssertEnabled( DWORD flag ) { return FALSE; }
void * WINAPI GditGetCallerTLStorage(void) { return NULL; }
void WINAPI GditPopCallerInfo(void) {}
void WINAPI GditPushCallerInfo( DWORD info ) {}
HDC WINAPI bCreateDCW( LPCWSTR driver, LPCWSTR device, LPCWSTR output, const DEVMODEW *dm, BOOL ic, HANDLE spool )
{
    return ic ? CreateICW( driver, device, output, dm ) : CreateDCW( driver, device, output, dm );
}
BOOL WINAPI bDeleteLDC( void *pldc ) { return TRUE; }
BOOL WINAPI bInitSystemAndFontsDirectoriesW( LPWSTR *sys_dir, LPWSTR *font_dir ) { return FALSE; }
BOOL WINAPI bMakePathNameW( LPWSTR dst, LPCWSTR src, LPWSTR *file_part, DWORD *flags ) { return FALSE; }
BOOL WINAPI cGetTTFFromFOT( DWORD flags, LPCWSTR fot, DWORD cch, LPWSTR ttf, DWORD *out_cch, DWORD *reserved, BOOL flag ) { return FALSE; }
HGDIOBJ WINAPI hGetPEBHandle( DWORD type, DWORD arg ) { return NULL; }
void * WINAPI pldcGet(void) { return NULL; }
void WINAPI vSetPldc( HDC hdc, void *pldc ) {}

/* Data exports */
DWORD GdiBatchLimit = 1;
void *fpClosePrinter = NULL;
DWORD gCookie = 0;
DWORD gMaxGdiHandleCount = 10000;
DWORD gW32PID = 0;
DWORD g_systemCallFilterId = 0;
HANDLE ghICM = NULL;
void *pGdiDevCaps = NULL;
void *pGdiSharedHandleTable = NULL;
void *pGdiSharedMemory = NULL;

/* DirectDraw / GDI kernel entry points */
ULONG_PTR WINAPI DdEntry0( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6 ) { return 0; }
ULONG_PTR WINAPI DdEntry1( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4 ) { return 0; }
ULONG_PTR WINAPI DdEntry10( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry11( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry12( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry13( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry14( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry15( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry16( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7, ULONG_PTR a8 ) { return 0; }
ULONG_PTR WINAPI DdEntry17( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7, ULONG_PTR a8 ) { return 0; }
ULONG_PTR WINAPI DdEntry18( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry19( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6 ) { return 0; }
ULONG_PTR WINAPI DdEntry2( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry20( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry21( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry22( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry23( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry24( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry25( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry26( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5 ) { return 0; }
ULONG_PTR WINAPI DdEntry27( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry28( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry29( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry3( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry30( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry31( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry32( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry33( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry34( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry35( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry36( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry37( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry38( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry39( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry4( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry40( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry41( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7, ULONG_PTR a8, ULONG_PTR a9, ULONG_PTR a10, ULONG_PTR a11 ) { return 0; }
ULONG_PTR WINAPI DdEntry42( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry43( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry44( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry45( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry46( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry47( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry48( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry49( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry5( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7 ) { return 0; }
ULONG_PTR WINAPI DdEntry50( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry51( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry52( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry53( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry54( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry55( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry56( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI DdEntry6( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI DdEntry7( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry8( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI DdEntry9( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry1( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry10( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry11( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry12( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry14( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI GdiEntry15( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI GdiEntry16( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3 ) { return 0; }
ULONG_PTR WINAPI GdiEntry2( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7, ULONG_PTR a8, ULONG_PTR a9, ULONG_PTR a10, ULONG_PTR a11 ) { return 0; }
ULONG_PTR WINAPI GdiEntry3( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI GdiEntry4( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry5( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI GdiEntry6( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry7( ULONG_PTR a1, ULONG_PTR a2 ) { return 0; }
ULONG_PTR WINAPI GdiEntry8( ULONG_PTR a1 ) { return 0; }
ULONG_PTR WINAPI GdiEntry9( ULONG_PTR a1, ULONG_PTR a2, ULONG_PTR a3, ULONG_PTR a4, ULONG_PTR a5, ULONG_PTR a6 ) { return 0; }
