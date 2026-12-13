/*
 * Extended GDI, OPM, DDCCI, ColorSpace, and Eng/UMPD DDI syscalls
 *
 * Copyright 2026 Kombucha Project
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

#if 0
#pragma makedep unix
#endif

#include <stdarg.h>
#include <pthread.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "ntgdi_private.h"
#include "ntuser_private.h"
#include "win32u_syscalls.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(gdi);

static pthread_mutex_t gdi_ext_lock = PTHREAD_MUTEX_INITIALIZER;
static BOOL eudc_enabled = FALSE;
static BOOL umpd_sandbox_enabled = TRUE;
static LONG vis_rgn_uniqueness = 1;
static LONG next_colorspace_id = 0x7000;
static LONG next_phys_monitor_id = 0x7800;

struct colorspace_entry
{
    HCOLORSPACE handle;
    LOGCOLORSPACEW lcs;
    BOOL in_use;
};

#define MAX_COLORSPACES 64
static struct colorspace_entry colorspaces[MAX_COLORSPACES];

struct polypatblt_entry
{
    INT x;
    INT y;
    INT cx;
    INT cy;
    HBRUSH brush;
};

struct physical_monitor_entry
{
    HANDLE hPhysicalMonitor;
    WCHAR szPhysicalMonitorDescription[128];
};

static const WCHAR generic_monitor_desc[] = { 'G','e','n','e','r','i','c',' ','P','n','P',' ','M','o','n','i','t','o','r',0 };

/* ---- Font / Text / ColorSpace / Core GDI syscalls ---- */

HANDLE WINAPI NtGdiAddEmbFontToDC( HDC hdc, void **font_id )
{
    FIXME( "(%p, %p) stub\n", hdc, font_id );
    if (!hdc) return NULL;
    return NULL;
}

HANDLE WINAPI NtGdiAddRemoteFontToDC( HDC hdc, const void *buf, ULONG size, const void *ufis )
{
    FIXME( "(%p, %p, %u, %p) stub\n", hdc, buf, size, ufis );
    if (!hdc || !buf || !size) return NULL;
    return NULL;
}

BOOL WINAPI NtGdiAddRemoteMMInstanceToDC( HDC hdc, const void *dv, ULONG size )
{
    FIXME( "(%p, %p, %u) stub\n", hdc, dv, size );
    return FALSE;
}

BOOL WINAPI NtGdiBeginGdiRendering( HBITMAP bitmap, BOOL discard, HANDLE *kernel_mode )
{
    TRACE( "(%p, %d, %p)\n", bitmap, discard, kernel_mode );
    if (!bitmap) return FALSE;
    return TRUE;
}

BOOL WINAPI NtGdiChangeGhostFont( const void *font_id, BOOL load )
{
    TRACE( "(%p, %d)\n", font_id, load );
    return TRUE;
}

BOOL WINAPI NtGdiCheckBitmapBits( HDC hdc, HANDLE transform, void *bits, ULONG format,
                                  DWORD width, DWORD height, DWORD stride, BYTE *result )
{
    FIXME( "(%p, %p, %p, %#x, %u, %u, %u, %p) stub\n", hdc, transform, bits, format, width, height, stride, result );
    if (!hdc || !bits || !result) return FALSE;
    memset( result, 0, width * height );
    return TRUE;
}

BOOL WINAPI NtGdiColorCorrectPalette( HDC hdc, HPALETTE palette, ULONG first, ULONG count,
                                      PALETTEENTRY *entries, ULONG command )
{
    FIXME( "(%p, %p, %u, %u, %p, %#x) stub\n", hdc, palette, first, count, entries, command );
    if (!hdc || !palette || !entries) return FALSE;
    return TRUE;
}

BOOL WINAPI NtGdiCombineTransform( XFORM *out, const XFORM *x1, const XFORM *x2 )
{
    XFORM tmp;

    TRACE( "(%p, %p, %p)\n", out, x1, x2 );
    if (!out || !x1 || !x2) return FALSE;

    tmp.eM11 = x1->eM11 * x2->eM11 + x1->eM12 * x2->eM21;
    tmp.eM12 = x1->eM11 * x2->eM12 + x1->eM12 * x2->eM22;
    tmp.eM21 = x1->eM21 * x2->eM11 + x1->eM22 * x2->eM21;
    tmp.eM22 = x1->eM21 * x2->eM12 + x1->eM22 * x2->eM22;
    tmp.eDx  = x1->eDx  * x2->eM11 + x1->eDy  * x2->eM21 + x2->eDx;
    tmp.eDy  = x1->eDx  * x2->eM12 + x1->eDy  * x2->eM22 + x2->eDy;
    *out = tmp;
    return TRUE;
}

BOOL WINAPI NtGdiConvertMetafileRect( HDC hdc, RECTL *rect )
{
    DC *dc;

    TRACE( "(%p, %p)\n", hdc, rect );
    if (!rect) return FALSE;
    if (!(dc = get_dc_ptr( hdc ))) return FALSE;
    release_dc_ptr( dc );
    return TRUE;
}

NTSTATUS WINAPI NtGdiCreateBitmapFromDxSurface( HDC hdc, UINT width, UINT height,
                                                DWORD format, HANDLE surface )
{
    FIXME( "(%p, %u, %u, %#x, %p) stub\n", hdc, width, height, format, surface );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiCreateBitmapFromDxSurface2( HDC hdc, UINT width, UINT height, DWORD format,
                                                 DWORD subresource, DWORD flags, HANDLE surface )
{
    FIXME( "(%p, %u, %u, %#x, %u, %#x, %p) stub\n", hdc, width, height, format, subresource, flags, surface );
    return STATUS_NOT_IMPLEMENTED;
}

HCOLORSPACE WINAPI NtGdiCreateColorSpace( const LOGCOLORSPACEW *lcs )
{
    unsigned int i;

    TRACE( "(%p)\n", lcs );
    if (!lcs || lcs->lcsSize < sizeof(*lcs)) return NULL;

    pthread_mutex_lock( &gdi_ext_lock );
    for (i = 0; i < MAX_COLORSPACES; i++)
    {
        if (!colorspaces[i].in_use)
        {
            colorspaces[i].in_use = TRUE;
            colorspaces[i].handle = ULongToHandle( (ULONG)InterlockedIncrement( &next_colorspace_id ) );
            colorspaces[i].lcs = *lcs;
            pthread_mutex_unlock( &gdi_ext_lock );
            return colorspaces[i].handle;
        }
    }
    pthread_mutex_unlock( &gdi_ext_lock );
    return NULL;
}

HANDLE WINAPI NtGdiCreateColorTransform( HDC hdc, const LOGCOLORSPACEW *lcs, const void *src_profile,
                                         ULONG src_size, const void *dst_profile, ULONG dst_size,
                                         const void *target_profile, ULONG target_size )
{
    FIXME( "(%p, %p, %p, %u, %p, %u, %p, %u) stub\n",
           hdc, lcs, src_profile, src_size, dst_profile, dst_size, target_profile, target_size );
    return NULL;
}

HANDLE WINAPI NtGdiCreateServerMetaFile( DWORD type, ULONG size, const BYTE *data,
                                         DWORD mm, DWORD x_ext, DWORD y_ext )
{
    FIXME( "(%#x, %u, %p, %u, %u, %u) stub\n", type, size, data, mm, x_ext, y_ext );
    return NULL;
}

HBITMAP WINAPI NtGdiCreateSessionMappedDIBSection( HDC hdc, HANDLE section, DWORD offset,
                                                   const BITMAPINFO *bmi, DWORD usage,
                                                   UINT header_size, ULONG flags, ULONG_PTR color_space )
{
    FIXME( "(%p, %p, %u, %p, %u, %u, %#x, %#lx) stub\n",
           hdc, section, offset, bmi, usage, header_size, flags, (unsigned long)color_space );
    return NULL;
}

BOOL WINAPI NtGdiDeleteColorSpace( HCOLORSPACE hcs )
{
    unsigned int i;

    TRACE( "(%p)\n", hcs );
    if (!hcs) return FALSE;

    pthread_mutex_lock( &gdi_ext_lock );
    for (i = 0; i < MAX_COLORSPACES; i++)
    {
        if (colorspaces[i].in_use && colorspaces[i].handle == hcs)
        {
            colorspaces[i].in_use = FALSE;
            pthread_mutex_unlock( &gdi_ext_lock );
            return TRUE;
        }
    }
    pthread_mutex_unlock( &gdi_ext_lock );
    return FALSE;
}

BOOL WINAPI NtGdiDeleteColorTransform( HDC hdc, HANDLE transform )
{
    TRACE( "(%p, %p)\n", hdc, transform );
    if (!transform) return FALSE;
    return TRUE;
}

BOOL WINAPI NtGdiDisableUMPDSandboxing( void )
{
    TRACE( "()\n" );
    umpd_sandbox_enabled = FALSE;
    return TRUE;
}

BOOL WINAPI NtGdiDoBanding( HDC hdc, BOOL start, POINTL *origin, SIZE *size )
{
    FIXME( "(%p, %d, %p, %p) stub\n", hdc, start, origin, size );
    return FALSE;
}

INT WINAPI NtGdiDrawEscape( HDC hdc, INT escape, INT in_size, const char *in_data )
{
    FIXME( "(%p, %d, %d, %p) stub\n", hdc, escape, in_size, in_data );
    return 0;
}

BOOL WINAPI NtGdiDwmCreatedBitmapRemotingOutput( void )
{
    TRACE( "()\n" );
    return FALSE;
}

BOOL WINAPI NtGdiEnableEudc( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    eudc_enabled = !!enable;
    return TRUE;
}

BOOL WINAPI NtGdiEndGdiRendering( HBITMAP bitmap, BOOL discard, BOOL *kernel_mode, HANDLE arg4 )
{
    TRACE( "(%p, %d, %p, %p)\n", bitmap, discard, kernel_mode, arg4 );
    if (!bitmap) return FALSE;
    if (kernel_mode) *kernel_mode = FALSE;
    return TRUE;
}

INT WINAPI NtGdiEnumObjects( HDC hdc, INT obj_type, ULONG buf_size, void *buf )
{
    FIXME( "(%p, %d, %u, %p) stub\n", hdc, obj_type, buf_size, buf );
    return 0;
}

BOOL WINAPI NtGdiEudcLoadUnloadLink( const WCHAR *base_face, UINT base_len, const WCHAR *eudc_path,
                                     UINT path_len, INT priority, INT font_link_type, BOOL load )
{
    FIXME( "(%p, %u, %p, %u, %d, %d, %d) stub\n",
           base_face, base_len, eudc_path, path_len, priority, font_link_type, load );
    return FALSE;
}

BOOL WINAPI NtGdiForceUFIMapping( HDC hdc, const void *ufi )
{
    TRACE( "(%p, %p)\n", hdc, ufi );
    return TRUE;
}

NTSTATUS WINAPI NtGdiFullscreenControl( ULONG control, void *in_buf, ULONG in_size,
                                        void *out_buf, ULONG *out_size )
{
    FIXME( "(%#x, %p, %u, %p, %p) stub\n", control, in_buf, in_size, out_buf, out_size );
    if (out_size) *out_size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetAppliedDeviceGammaRamp( const UNICODE_STRING *device, void *ramp )
{
    FIXME( "(%p, %p) stub\n", device, ramp );
    if (!ramp) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

UINT WINAPI NtGdiGetCharSet( HDC hdc )
{
    TRACE( "(%p)\n", hdc );
    return NtGdiGetTextCharsetInfo( hdc, NULL, 0 );
}

DWORD WINAPI NtGdiGetCharacterPlacementW( HDC hdc, const WCHAR *str, INT count, INT max_extent,
                                          GCP_RESULTSW *results, DWORD flags )
{
    SIZE size;
    INT i;

    TRACE( "(%p, %p, %d, %d, %p, %#x)\n", hdc, str, count, max_extent, results, flags );
    if (!hdc || !str || count < 0 || !results) return 0;

    if (!NtGdiGetTextExtentExW( hdc, str, count, max_extent, NULL, NULL, &size, 0 ))
        return 0;

    if (results->lpOutString && results->nGlyphs > 0)
    {
        UINT copy = min( (UINT)count, results->nGlyphs );
        memcpy( results->lpOutString, str, copy * sizeof(WCHAR) );
        results->nGlyphs = copy;
    }
    if (results->lpOrder && results->nGlyphs > 0)
    {
        UINT n = min( (UINT)count, results->nGlyphs );
        for (i = 0; i < (INT)n; i++) results->lpOrder[i] = i;
    }
    if (results->lpGlyphs && results->nGlyphs > 0)
    {
        UINT n = min( (UINT)count, results->nGlyphs );
        NtGdiGetGlyphIndicesW( hdc, str, n, results->lpGlyphs, 0 );
    }
    return MAKELONG( size.cx, size.cy );
}

HCOLORSPACE WINAPI NtGdiGetColorSpaceforBitmap( HBITMAP bitmap )
{
    TRACE( "(%p)\n", bitmap );
    return NULL;
}

HDC WINAPI NtGdiGetDCforBitmap( HBITMAP bitmap )
{
    TRACE( "(%p)\n", bitmap );
    return NULL;
}

BOOL WINAPI NtGdiGetDeviceCapsAll( HDC hdc, void *caps )
{
    INT *out = caps;
    DC *dc;

    TRACE( "(%p, %p)\n", hdc, caps );
    if (!caps || !(dc = get_dc_ptr( hdc ))) return FALSE;
    release_dc_ptr( dc );

    memset( out, 0, 32 * sizeof(INT) );
    out[0] = NtGdiGetDeviceCaps( hdc, DRIVERVERSION );
    out[1] = NtGdiGetDeviceCaps( hdc, TECHNOLOGY );
    out[2] = NtGdiGetDeviceCaps( hdc, HORZSIZE );
    out[3] = NtGdiGetDeviceCaps( hdc, VERTSIZE );
    out[4] = NtGdiGetDeviceCaps( hdc, HORZRES );
    out[5] = NtGdiGetDeviceCaps( hdc, VERTRES );
    out[6] = NtGdiGetDeviceCaps( hdc, LOGPIXELSX );
    out[7] = NtGdiGetDeviceCaps( hdc, LOGPIXELSY );
    out[8] = NtGdiGetDeviceCaps( hdc, BITSPIXEL );
    out[9] = NtGdiGetDeviceCaps( hdc, PLANES );
    return TRUE;
}

INT WINAPI NtGdiGetDeviceWidth( HDC hdc )
{
    TRACE( "(%p)\n", hdc );
    return NtGdiGetDeviceCaps( hdc, HORZRES );
}

HANDLE WINAPI NtGdiGetDhpdev( HANDLE hdev )
{
    TRACE( "(%p)\n", hdev );
    return NULL;
}

BOOL WINAPI NtGdiGetETM( HDC hdc, void *etm )
{
    FIXME( "(%p, %p) stub\n", hdc, etm );
    return FALSE;
}

BOOL WINAPI NtGdiGetEmbUFI( HDC hdc, void *ufi, void *subset, ULONG *count,
                             ULONG *checksum, ULONG *flags, void *font_id )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p) stub\n", hdc, ufi, subset, count, checksum, flags, font_id );
    return FALSE;
}

BOOL WINAPI NtGdiGetEntry( ULONG index, void *entry )
{
    FIXME( "(%u, %p) stub\n", index, entry );
    return FALSE;
}

ULONG WINAPI NtGdiGetEudcTimeStampEx( const WCHAR *base_face, ULONG len, BOOL system )
{
    TRACE( "(%p, %u, %d)\n", base_face, len, system );
    return 0;
}

BOOL WINAPI NtGdiGetFontResourceInfoInternalW( const WCHAR *files, ULONG cwc, ULONG files_count,
                                               UINT buf_size, DWORD *bytes_needed, void *buf, DWORD type )
{
    FIXME( "(%p, %u, %u, %u, %p, %p, %u) stub\n", files, cwc, files_count, buf_size, bytes_needed, buf, type );
    if (bytes_needed) *bytes_needed = 0;
    return FALSE;
}

NTSTATUS WINAPI NtGdiGetGammaRampCapability( HMONITOR monitor )
{
    TRACE( "(%p)\n", monitor );
    return STATUS_SUCCESS;
}

DWORD WINAPI NtGdiGetGlyphIndicesWInternal( HDC hdc, const WCHAR *str, INT count,
                                            WORD *indices, DWORD flags, BOOL subset )
{
    TRACE( "(%p, %p, %d, %p, %#x, %d)\n", hdc, str, count, indices, flags, subset );
    return NtGdiGetGlyphIndicesW( hdc, str, count, indices, flags );
}

INT WINAPI NtGdiGetLinkedUFIs( HDC hdc, void *ufis, INT size )
{
    TRACE( "(%p, %p, %d)\n", hdc, ufis, size );
    return 0;
}

NTSTATUS WINAPI NtGdiGetMonitorID( HMONITOR monitor, DWORD len, WCHAR *id )
{
    FIXME( "(%p, %u, %p) stub\n", monitor, len, id );
    if (!id || !len) return STATUS_INVALID_PARAMETER;
    id[0] = 0;
    return STATUS_NOT_IMPLEMENTED;
}

HBITMAP WINAPI NtGdiGetObjectBitmapHandle( HBRUSH brush, UINT *usage )
{
    TRACE( "(%p, %p)\n", brush, usage );
    if (usage) *usage = 0;
    return NULL;
}

ULONG WINAPI NtGdiGetPerBandInfo( HDC hdc, void *info )
{
    FIXME( "(%p, %p) stub\n", hdc, info );
    return GDI_ERROR;
}

BOOL WINAPI NtGdiGetProcessSessionFonts( HANDLE process, ULONG count, void *ufis, ULONG *needed, ULONG *cookie )
{
    TRACE( "(%p, %u, %p, %p, %p)\n", process, count, ufis, needed, cookie );
    if (needed) *needed = 0;
    if (cookie) *cookie = 1;
    return TRUE;
}

ULONG WINAPI NtGdiGetServerMetaFileBits( HANDLE mf, ULONG size, BYTE *data, DWORD *mm,
                                         DWORD *x_ext, DWORD *y_ext, DWORD *type )
{
    FIXME( "(%p, %u, %p, %p, %p, %p, %p) stub\n", mf, size, data, mm, x_ext, y_ext, type );
    return 0;
}

NTSTATUS WINAPI NtGdiGetStats( HANDLE process, INT index, INT pid_type, void *results, UINT size )
{
    TRACE( "(%p, %d, %d, %p, %u)\n", process, index, pid_type, results, size );
    if (results && size) memset( results, 0, size );
    return STATUS_SUCCESS;
}

UINT WINAPI NtGdiGetStringBitmapW( HDC hdc, const WCHAR *str, UINT count, void *buf, UINT size )
{
    FIXME( "(%p, %p, %u, %p, %u) stub\n", hdc, str, count, buf, size );
    return 0;
}

BOOL WINAPI NtGdiGetTextExtent( HDC hdc, const WCHAR *str, INT count, SIZE *size, UINT flags )
{
    TRACE( "(%p, %p, %d, %p, %#x)\n", hdc, str, count, size, flags );
    return NtGdiGetTextExtentExW( hdc, str, count, 0, NULL, NULL, size, 0 );
}

BOOL WINAPI NtGdiGetUFI( HDC hdc, void *ufi, void *dv, ULONG *dv_size, ULONG *checksum, void *font_id )
{
    FIXME( "(%p, %p, %p, %p, %p, %p) stub\n", hdc, ufi, dv, dv_size, checksum, font_id );
    return FALSE;
}

BOOL WINAPI NtGdiGetUFIPathname( const void *ufi, ULONG *len, WCHAR *path, ULONG *num_files,
                                 DWORD flags, BOOL *force_mem, ULONG *offset, void *font_data,
                                 BOOL *is_tt, ULONG *file_size )
{
    FIXME( "(%p, %p, %p, %p, %#x, %p, %p, %p, %p, %p) stub\n",
           ufi, len, path, num_files, flags, force_mem, offset, font_data, is_tt, file_size );
    return FALSE;
}

BOOL WINAPI NtGdiGetWidthTable( HDC hdc, ULONG special, const WCHAR *wc, ULONG count,
                                USHORT *widths, void *wdata, void *fl )
{
    ULONG i;

    TRACE( "(%p, %u, %p, %u, %p, %p, %p)\n", hdc, special, wc, count, widths, wdata, fl );
    if (!hdc || !wc || !widths) return FALSE;

    for (i = 0; i < count; i++)
    {
        SIZE sz;
        if (!NtGdiGetTextExtentExW( hdc, &wc[i], 1, 0, NULL, NULL, &sz, 0 ))
            return FALSE;
        widths[i] = (USHORT)sz.cx;
    }
    return TRUE;
}

NTSTATUS WINAPI NtGdiHLSurfGetInformation( HANDLE surface, ULONG info_class, void *buf, ULONG *size )
{
    FIXME( "(%p, %u, %p, %p) stub\n", surface, info_class, buf, size );
    if (size) *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiHLSurfSetInformation( HANDLE surface, ULONG info_class, const void *buf, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", surface, info_class, buf, size );
    return STATUS_NOT_IMPLEMENTED;
}

LONG WINAPI NtGdiHT_Get8BPPFormatPalette( PALETTEENTRY *entries, USHORT red_gamma,
                                          USHORT green_gamma, USHORT blue_gamma )
{
    FIXME( "(%p, %u, %u, %u) stub\n", entries, red_gamma, green_gamma, blue_gamma );
    return 0;
}

LONG WINAPI NtGdiHT_Get8BPPMaskPalette( PALETTEENTRY *entries, BOOL use_8bpp, BYTE cm_mask,
                                        USHORT red_gamma, USHORT green_gamma, USHORT blue_gamma )
{
    FIXME( "(%p, %d, %u, %u, %u, %u) stub\n", entries, use_8bpp, cm_mask, red_gamma, green_gamma, blue_gamma );
    return 0;
}

BOOL WINAPI NtGdiInit( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtGdiInit2( void )
{
    TRACE( "()\n" );
    return TRUE;
}

BOOL WINAPI NtGdiMakeInfoDC( HDC hdc, BOOL set )
{
    DC *dc;

    TRACE( "(%p, %d)\n", hdc, set );
    if (!(dc = get_dc_ptr( hdc ))) return FALSE;
    release_dc_ptr( dc );
    return TRUE;
}

BOOL WINAPI NtGdiMakeObjectUnXferable( HGDIOBJ handle )
{
    TRACE( "(%p)\n", handle );
    return !!handle;
}

BOOL WINAPI NtGdiMakeObjectXferable( HGDIOBJ handle, DWORD pid )
{
    TRACE( "(%p, %#x)\n", handle, pid );
    return !!handle;
}

BOOL WINAPI NtGdiMirrorWindowOrg( HDC hdc )
{
    DC *dc;

    TRACE( "(%p)\n", hdc );
    if (!(dc = get_dc_ptr( hdc ))) return FALSE;
    release_dc_ptr( dc );
    return TRUE;
}

BOOL WINAPI NtGdiMonoBitmap( HBITMAP bitmap )
{
    BITMAP bm;

    TRACE( "(%p)\n", bitmap );
    if (!NtGdiExtGetObjectW( bitmap, sizeof(bm), &bm )) return FALSE;
    return bm.bmPlanes == 1 && bm.bmBitsPixel == 1;
}

BOOL WINAPI NtGdiPolyPatBlt( HDC hdc, DWORD rop, const void *polys, DWORD count, DWORD mode )
{
    const struct polypatblt_entry *entries = polys;
    HBRUSH prev_brush = NULL;
    DWORD i;
    BOOL ret = TRUE;

    TRACE( "(%p, %#x, %p, %u, %#x)\n", hdc, rop, polys, count, mode );
    if (!hdc || (count && !entries)) return FALSE;

    for (i = 0; i < count; i++)
    {
        HBRUSH old = NULL;
        if (entries[i].brush)
            old = NtGdiSelectBrush( hdc, entries[i].brush );
        if (i == 0 && old) prev_brush = old;
        if (!NtGdiPatBlt( hdc, entries[i].x, entries[i].y, entries[i].cx, entries[i].cy, rop ))
        {
            ret = FALSE;
            break;
        }
    }
    if (prev_brush) NtGdiSelectBrush( hdc, prev_brush );
    return ret;
}

BOOL WINAPI NtGdiPolyTextOutW( HDC hdc, const POLYTEXTW *ppt, INT nstrings, DWORD codepage )
{
    INT i;

    TRACE( "(%p, %p, %d, %u)\n", hdc, ppt, nstrings, codepage );
    if (!hdc || (nstrings > 0 && !ppt)) return FALSE;

    for (i = 0; i < nstrings; i++)
    {
        if (!NtGdiExtTextOutW( hdc, ppt[i].x, ppt[i].y, ppt[i].uiFlags, &ppt[i].rcl,
                               ppt[i].lpstr, ppt[i].n, ppt[i].pdx, codepage ))
            return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NtGdiQueryFonts( void *font_list, ULONG count, LARGE_INTEGER *time_stamp )
{
    TRACE( "(%p, %u, %p)\n", font_list, count, time_stamp );
    if (time_stamp) time_stamp->QuadPart = 0;
    return TRUE;
}

BOOL WINAPI NtGdiRemoveMergeFont( HDC hdc, const void *ufi )
{
    TRACE( "(%p, %p)\n", hdc, ufi );
    return TRUE;
}

HCOLORSPACE WINAPI NtGdiSetColorSpace( HDC hdc, HCOLORSPACE hcs )
{
    DC *dc;

    TRACE( "(%p, %p)\n", hdc, hcs );
    if (!(dc = get_dc_ptr( hdc ))) return NULL;
    release_dc_ptr( dc );
    return hcs;
}

BOOL WINAPI NtGdiSetFontXform( HDC hdc, DWORD x_scale, DWORD y_scale )
{
    DC *dc;

    TRACE( "(%p, %#x, %#x)\n", hdc, x_scale, y_scale );
    if (!(dc = get_dc_ptr( hdc ))) return FALSE;
    release_dc_ptr( dc );
    return TRUE;
}

INT WINAPI NtGdiSetIcmMode( HDC hdc, ULONG mode, ULONG flags )
{
    DC *dc;

    TRACE( "(%p, %u, %#x)\n", hdc, mode, flags );
    if (!(dc = get_dc_ptr( hdc ))) return 0;
    release_dc_ptr( dc );
    return ICM_OFF;
}

BOOL WINAPI NtGdiSetLinkedUFIs( HDC hdc, const void *ufis, ULONG count )
{
    TRACE( "(%p, %p, %u)\n", hdc, ufis, count );
    return TRUE;
}

BOOL WINAPI NtGdiSetPUMPDOBJ( HANDLE humpd, BOOL store, HANDLE *prev_humpd, BOOL *wow64 )
{
    TRACE( "(%p, %d, %p, %p)\n", humpd, store, prev_humpd, wow64 );
    if (prev_humpd) *prev_humpd = NULL;
    return TRUE;
}

NTSTATUS WINAPI NtGdiSetPrivateDeviceGammaRamp( const UNICODE_STRING *device, const void *ramp )
{
    FIXME( "(%p, %p) stub\n", device, ramp );
    if (!ramp) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

BOOL WINAPI NtGdiSetSizeDevice( HDC hdc, INT cx, INT cy )
{
    DC *dc;

    TRACE( "(%p, %d, %d)\n", hdc, cx, cy );
    if (!(dc = get_dc_ptr( hdc ))) return FALSE;
    release_dc_ptr( dc );
    return TRUE;
}

BOOL WINAPI NtGdiSetUMPDSandboxState( BOOL enable )
{
    TRACE( "(%d)\n", enable );
    umpd_sandbox_enabled = !!enable;
    return TRUE;
}

BOOL WINAPI NtGdiUMPDEngFreeUserMem( void *mem )
{
    TRACE( "(%p)\n", mem );
    return TRUE;
}

BOOL WINAPI NtGdiUnloadPrinterDriver( const WCHAR *driver, ULONG len )
{
    TRACE( "(%p, %u)\n", driver, len );
    return TRUE;
}

BOOL WINAPI NtGdiUnmapMemFont( void *font )
{
    TRACE( "(%p)\n", font );
    return TRUE;
}

BOOL WINAPI NtGdiUpdateTransform( HDC hdc )
{
    DC *dc;

    TRACE( "(%p)\n", hdc );
    if (!(dc = get_dc_ptr( hdc ))) return FALSE;
    DC_UpdateXforms( dc );
    release_dc_ptr( dc );
    return TRUE;
}

BOOL WINAPI NtGdiWaitForTextReady( void )
{
    TRACE( "()\n" );
    return TRUE;
}

/* ---- Fullscreen Sprite & VisRgn ---- */

HANDLE WINAPI NtGdiDdCreateFullscreenSprite( HDC hdc, COLORREF color_key, HANDLE *sprite, HDC *sprite_dc )
{
    FIXME( "(%p, %#x, %p, %p) stub\n", hdc, color_key, sprite, sprite_dc );
    if (sprite) *sprite = NULL;
    if (sprite_dc) *sprite_dc = NULL;
    return NULL;
}

BOOL WINAPI NtGdiDdDestroyFullscreenSprite( HDC hdc, HANDLE sprite )
{
    FIXME( "(%p, %p) stub\n", hdc, sprite );
    return TRUE;
}

BOOL WINAPI NtGdiDdNotifyFullscreenSpriteUpdate( HDC hdc, HANDLE sprite )
{
    TRACE( "(%p, %p)\n", hdc, sprite );
    return TRUE;
}

ULONG WINAPI NtGdiDdQueryVisRgnUniqueness( void )
{
    TRACE( "()\n" );
    return (ULONG)vis_rgn_uniqueness;
}

/* ---- Physical Monitors, DDCCI, OPM, Certificates ---- */

NTSTATUS WINAPI NtGdiGetNumberOfPhysicalMonitors( HMONITOR monitor, DWORD *count )
{
    TRACE( "(%p, %p)\n", monitor, count );
    if (!count) return STATUS_INVALID_PARAMETER;
    *count = 1;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiGetPhysicalMonitorDescription( HANDLE monitor, DWORD len, WCHAR *desc )
{
    DWORD copy;

    TRACE( "(%p, %u, %p)\n", monitor, len, desc );
    if (!desc || !len) return STATUS_INVALID_PARAMETER;
    copy = min( len - 1, (DWORD)ARRAY_SIZE(generic_monitor_desc) - 1 );
    memcpy( desc, generic_monitor_desc, copy * sizeof(WCHAR) );
    desc[copy] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiGetPhysicalMonitorFromTarget( const LUID *luid, ULONG target_id,
                                                   DWORD len, void *monitor )
{
    FIXME( "(%p, %u, %u, %p) stub\n", luid, target_id, len, monitor );
    if (!monitor) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetPhysicalMonitors( HMONITOR monitor, DWORD array_size, DWORD *count, void *monitors )
{
    struct physical_monitor_entry *out = monitors;

    TRACE( "(%p, %u, %p, %p)\n", monitor, array_size, count, monitors );
    if (!count) return STATUS_INVALID_PARAMETER;
    *count = 1;
    if (out && array_size >= 1)
    {
        memset( &out[0], 0, sizeof(out[0]) );
        out[0].hPhysicalMonitor = ULongToHandle( (ULONG)InterlockedIncrement( &next_phys_monitor_id ) );
        memcpy( out[0].szPhysicalMonitorDescription, generic_monitor_desc, sizeof(generic_monitor_desc) );
    }
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDestroyPhysicalMonitor( HANDLE monitor )
{
    TRACE( "(%p)\n", monitor );
    if (!monitor) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiDDCCIGetCapabilitiesString( HANDLE monitor, char *buf, DWORD len )
{
    FIXME( "(%p, %p, %u) stub\n", monitor, buf, len );
    if (!monitor || !buf || !len) return STATUS_INVALID_PARAMETER;
    buf[0] = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDDCCIGetCapabilitiesStringLength( HANDLE monitor, DWORD *len )
{
    FIXME( "(%p, %p) stub\n", monitor, len );
    if (!monitor || !len) return STATUS_INVALID_PARAMETER;
    *len = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDDCCIGetTimingReport( HANDLE monitor, void *report )
{
    FIXME( "(%p, %p) stub\n", monitor, report );
    if (!monitor || !report) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDDCCIGetVCPFeature( HANDLE monitor, ULONG vcp_code, ULONG *type,
                                         DWORD *cur_val, DWORD *max_val )
{
    FIXME( "(%p, %#x, %p, %p, %p) stub\n", monitor, vcp_code, type, cur_val, max_val );
    if (!monitor) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDDCCISaveCurrentSettings( HANDLE monitor )
{
    FIXME( "(%p) stub\n", monitor );
    if (!monitor) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDDCCISetVCPFeature( HANDLE monitor, ULONG vcp_code, DWORD new_val )
{
    FIXME( "(%p, %#x, %u) stub\n", monitor, vcp_code, new_val );
    if (!monitor) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiConfigureOPMProtectedOutput( HANDLE output, const void *params, ULONG size, const void *extra )
{
    FIXME( "(%p, %p, %u, %p) stub\n", output, params, size, extra );
    if (!output) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiCreateOPMProtectedOutput( const LUID *luid, ULONG target_id )
{
    FIXME( "(%p, %u) stub\n", luid, target_id );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiCreateOPMProtectedOutputs( const UNICODE_STRING *device, ULONG semantics,
                                                ULONG max_outputs, ULONG *num_outputs, HANDLE *outputs )
{
    FIXME( "(%p, %u, %u, %p, %p) stub\n", device, semantics, max_outputs, num_outputs, outputs );
    if (num_outputs) *num_outputs = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiDestroyOPMProtectedOutput( HANDLE output )
{
    FIXME( "(%p) stub\n", output );
    if (!output) return STATUS_INVALID_HANDLE;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI NtGdiGetCOPPCompatibleOPMInformation( HANDLE output, const void *params, void *info )
{
    FIXME( "(%p, %p, %p) stub\n", output, params, info );
    if (!output) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetCertificate( const UNICODE_STRING *device, ULONG cert_type, BYTE *cert, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", device, cert_type, cert, size );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetCertificateByHandle( HANDLE output, ULONG cert_type, BYTE *cert, ULONG size )
{
    FIXME( "(%p, %u, %p, %u) stub\n", output, cert_type, cert, size );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetCertificateSize( const UNICODE_STRING *device, ULONG cert_type, ULONG *size )
{
    FIXME( "(%p, %u, %p) stub\n", device, cert_type, size );
    if (size) *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetCertificateSizeByHandle( HANDLE output, ULONG cert_type, ULONG *size )
{
    FIXME( "(%p, %u, %p) stub\n", output, cert_type, size );
    if (size) *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetOPMInformation( HANDLE output, const void *params, void *info )
{
    FIXME( "(%p, %p, %p) stub\n", output, params, info );
    if (!output) return STATUS_INVALID_HANDLE;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetOPMRandomNumber( HANDLE output, void *random_num )
{
    FIXME( "(%p, %p) stub\n", output, random_num );
    if (!output || !random_num) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiGetSuggestedOPMProtectedOutputArraySize( const UNICODE_STRING *device, DWORD *size )
{
    FIXME( "(%p, %p) stub\n", device, size );
    if (!size) return STATUS_INVALID_PARAMETER;
    *size = 0;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI NtGdiSetOPMSigningKeyAndSequenceNumbers( HANDLE output, const void *params )
{
    FIXME( "(%p, %p) stub\n", output, params );
    if (!output || !params) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}

/* ---- UMPD / Printer DDI Callbacks (BRUSHOBJ, CLIPOBJ, Eng, FONTOBJ, PATHOBJ, STROBJ, XFORMOBJ, XLATEOBJ) ---- */

BOOL WINAPI NtGdiBRUSHOBJ_DeleteRbrush( void *brush_obj, void *rbrush )
{
    TRACE( "(%p, %p)\n", brush_obj, rbrush );
    return TRUE;
}

HANDLE WINAPI NtGdiBRUSHOBJ_hGetColorTransform( void *brush_obj )
{
    TRACE( "(%p)\n", brush_obj );
    return NULL;
}

void * WINAPI NtGdiBRUSHOBJ_pvAllocRbrush( void *brush_obj, ULONG size )
{
    FIXME( "(%p, %u) stub\n", brush_obj, size );
    return NULL;
}

void * WINAPI NtGdiBRUSHOBJ_pvGetRbrush( void *brush_obj )
{
    TRACE( "(%p)\n", brush_obj );
    return NULL;
}

ULONG WINAPI NtGdiBRUSHOBJ_ulGetBrushColor( void *brush_obj )
{
    TRACE( "(%p)\n", brush_obj );
    return ~0u;
}

BOOL WINAPI NtGdiCLIPOBJ_bEnum( void *clip_obj, ULONG size, ULONG *data )
{
    TRACE( "(%p, %u, %p)\n", clip_obj, size, data );
    return FALSE;
}

ULONG WINAPI NtGdiCLIPOBJ_cEnumStart( void *clip_obj, BOOL all, ULONG type, ULONG direction, ULONG limit )
{
    TRACE( "(%p, %d, %u, %u, %u)\n", clip_obj, all, type, direction, limit );
    return 0;
}

void * WINAPI NtGdiCLIPOBJ_ppoGetPath( void *clip_obj )
{
    TRACE( "(%p)\n", clip_obj );
    return NULL;
}

BOOL WINAPI NtGdiEngAlphaBlend( void *dest, void *src, void *clip, void *xlo,
                                RECTL *dst_rect, RECTL *src_rect, void *blend )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p) stub\n", dest, src, clip, xlo, dst_rect, src_rect, blend );
    return FALSE;
}

BOOL WINAPI NtGdiEngAssociateSurface( HANDLE surf, HANDLE hdev, ULONG hooks )
{
    FIXME( "(%p, %p, %#x) stub\n", surf, hdev, hooks );
    return FALSE;
}

BOOL WINAPI NtGdiEngBitBlt( void *dest, void *src, void *mask, void *clip, void *xlo,
                            RECTL *dst_rect, POINTL *src_pt, POINTL *mask_pt,
                            void *brush, POINTL *brush_org, DWORD rop4 )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %#x) stub\n",
           dest, src, mask, clip, xlo, dst_rect, src_pt, mask_pt, brush, brush_org, rop4 );
    return FALSE;
}

BOOL WINAPI NtGdiEngCheckAbort( void *surf )
{
    TRACE( "(%p)\n", surf );
    return FALSE;
}

void * WINAPI NtGdiEngComputeGlyphSet( INT codepage, INT first_char, INT num_chars )
{
    FIXME( "(%d, %d, %d) stub\n", codepage, first_char, num_chars );
    return NULL;
}

BOOL WINAPI NtGdiEngCopyBits( void *dest, void *src, void *clip, void *xlo,
                              RECTL *dst_rect, POINTL *src_pt )
{
    FIXME( "(%p, %p, %p, %p, %p, %p) stub\n", dest, src, clip, xlo, dst_rect, src_pt );
    return FALSE;
}

HBITMAP WINAPI NtGdiEngCreateBitmap( ULONG cx, ULONG cy, LONG width, ULONG format,
                                     ULONG flags, void *bits )
{
    FIXME( "(%u, %u, %d, %u, %#x, %p) stub\n", cx, cy, width, format, flags, bits );
    return NULL;
}

void * WINAPI NtGdiEngCreateClip( void )
{
    FIXME( "() stub\n" );
    return NULL;
}

HBITMAP WINAPI NtGdiEngCreateDeviceBitmap( HANDLE dhs, ULONG cx, ULONG cy, ULONG format )
{
    FIXME( "(%p, %u, %u, %u) stub\n", dhs, cx, cy, format );
    return NULL;
}

HANDLE WINAPI NtGdiEngCreateDeviceSurface( HANDLE dhs, ULONG cx, ULONG cy, ULONG format )
{
    FIXME( "(%p, %u, %u, %u) stub\n", dhs, cx, cy, format );
    return NULL;
}

HPALETTE WINAPI NtGdiEngCreatePalette( ULONG mode, ULONG count, ULONG *colors,
                                       ULONG red_mask, ULONG green_mask, ULONG blue_mask )
{
    FIXME( "(%u, %u, %p, %#x, %#x, %#x) stub\n", mode, count, colors, red_mask, green_mask, blue_mask );
    return NULL;
}

BOOL WINAPI NtGdiEngDeleteClip( void *clip )
{
    TRACE( "(%p)\n", clip );
    return TRUE;
}

BOOL WINAPI NtGdiEngDeletePalette( HPALETTE pal )
{
    TRACE( "(%p)\n", pal );
    return TRUE;
}

BOOL WINAPI NtGdiEngDeletePath( void *path )
{
    TRACE( "(%p)\n", path );
    return TRUE;
}

BOOL WINAPI NtGdiEngDeleteSurface( HANDLE surf )
{
    TRACE( "(%p)\n", surf );
    return TRUE;
}

BOOL WINAPI NtGdiEngEraseSurface( void *surf, RECTL *rect, ULONG color )
{
    FIXME( "(%p, %p, %#x) stub\n", surf, rect, color );
    return FALSE;
}

BOOL WINAPI NtGdiEngFillPath( void *surf, void *path, void *clip, void *brush,
                              POINTL *brush_org, DWORD mix, ULONG options )
{
    FIXME( "(%p, %p, %p, %p, %p, %#x, %#x) stub\n", surf, path, clip, brush, brush_org, mix, options );
    return FALSE;
}

BOOL WINAPI NtGdiEngGradientFill( void *surf, void *clip, void *xlo, void *verts, ULONG nvert,
                                  void *mesh, ULONG nmesh, RECTL *extents, POINTL *dither_org, ULONG mode )
{
    FIXME( "(%p, %p, %p, %p, %u, %p, %u, %p, %p, %u) stub\n",
           surf, clip, xlo, verts, nvert, mesh, nmesh, extents, dither_org, mode );
    return FALSE;
}

BOOL WINAPI NtGdiEngLineTo( void *surf, void *clip, void *brush, LONG x1, LONG y1,
                            LONG x2, LONG y2, RECTL *bounds, DWORD mix )
{
    FIXME( "(%p, %p, %p, %d, %d, %d, %d, %p, %#x) stub\n", surf, clip, brush, x1, y1, x2, y2, bounds, mix );
    return FALSE;
}

void * WINAPI NtGdiEngLockSurface( HANDLE surf )
{
    FIXME( "(%p) stub\n", surf );
    return NULL;
}

BOOL WINAPI NtGdiEngMarkBandingSurface( HANDLE surf )
{
    TRACE( "(%p)\n", surf );
    return FALSE;
}

BOOL WINAPI NtGdiEngPaint( void *surf, void *clip, void *brush, POINTL *brush_org, DWORD mix )
{
    FIXME( "(%p, %p, %p, %p, %#x) stub\n", surf, clip, brush, brush_org, mix );
    return FALSE;
}

BOOL WINAPI NtGdiEngPlgBlt( void *dest, void *src, void *mask, void *clip, void *xlo,
                            void *color_adj, POINTL *brush_org, void *pt_fix, RECTL *src_rect,
                            POINTL *mask_pt, ULONG mode )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %u) stub\n",
           dest, src, mask, clip, xlo, color_adj, brush_org, pt_fix, src_rect, mask_pt, mode );
    return FALSE;
}

BOOL WINAPI NtGdiEngStretchBlt( void *dest, void *src, void *mask, void *clip, void *xlo,
                                void *color_adj, POINTL *brush_org, RECTL *dst_rect, RECTL *src_rect,
                                POINTL *mask_pt, ULONG mode )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %u) stub\n",
           dest, src, mask, clip, xlo, color_adj, brush_org, dst_rect, src_rect, mask_pt, mode );
    return FALSE;
}

BOOL WINAPI NtGdiEngStretchBltROP( void *dest, void *src, void *mask, void *clip, void *xlo,
                                   void *color_adj, POINTL *brush_org, RECTL *dst_rect, RECTL *src_rect,
                                   POINTL *mask_pt, ULONG mode, void *brush, DWORD rop4 )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %p, %p, %p, %u, %p, %#x) stub\n",
           dest, src, mask, clip, xlo, color_adj, brush_org, dst_rect, src_rect, mask_pt, mode, brush, rop4 );
    return FALSE;
}

BOOL WINAPI NtGdiEngStrokeAndFillPath( void *surf, void *path, void *clip, void *xfo,
                                       void *brush_stroke, void *line_attrs, void *brush_fill,
                                       POINTL *brush_org, DWORD mix, ULONG options )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %p, %#x, %#x) stub\n",
           surf, path, clip, xfo, brush_stroke, line_attrs, brush_fill, brush_org, mix, options );
    return FALSE;
}

BOOL WINAPI NtGdiEngStrokePath( void *surf, void *path, void *clip, void *xfo,
                                void *brush, POINTL *brush_org, void *line_attrs, DWORD mix )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %#x) stub\n",
           surf, path, clip, xfo, brush, brush_org, line_attrs, mix );
    return FALSE;
}

BOOL WINAPI NtGdiEngTextOut( void *surf, void *strobj, void *fontobj, void *clip, RECTL *extra,
                             RECTL *opaque, void *fore_brush, void *opaque_brush, POINTL *brush_org, DWORD mix )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %p, %p, %p, %#x) stub\n",
           surf, strobj, fontobj, clip, extra, opaque, fore_brush, opaque_brush, brush_org, mix );
    return FALSE;
}

BOOL WINAPI NtGdiEngTransparentBlt( void *dest, void *src, void *clip, void *xlo,
                                    RECTL *dst_rect, RECTL *src_rect, ULONG trans_color, ULONG reserved )
{
    FIXME( "(%p, %p, %p, %p, %p, %p, %#x, %#x) stub\n",
           dest, src, clip, xlo, dst_rect, src_rect, trans_color, reserved );
    return FALSE;
}

BOOL WINAPI NtGdiEngUnlockSurface( void *surf )
{
    TRACE( "(%p)\n", surf );
    return TRUE;
}

ULONG WINAPI NtGdiFONTOBJ_cGetAllGlyphHandles( void *font_obj, ULONG *glyphs )
{
    TRACE( "(%p, %p)\n", font_obj, glyphs );
    return 0;
}

ULONG WINAPI NtGdiFONTOBJ_cGetGlyphs( void *font_obj, ULONG mode, ULONG count, ULONG *glyphs, void **data )
{
    TRACE( "(%p, %u, %u, %p, %p)\n", font_obj, mode, count, glyphs, data );
    return 0;
}

void * WINAPI NtGdiFONTOBJ_pQueryGlyphAttrs( void *font_obj, ULONG mode )
{
    TRACE( "(%p, %u)\n", font_obj, mode );
    return NULL;
}

void * WINAPI NtGdiFONTOBJ_pfdg( void *font_obj )
{
    TRACE( "(%p)\n", font_obj );
    return NULL;
}

void * WINAPI NtGdiFONTOBJ_pifi( void *font_obj )
{
    TRACE( "(%p)\n", font_obj );
    return NULL;
}

void * WINAPI NtGdiFONTOBJ_pvTrueTypeFontFile( void *font_obj, ULONG *size )
{
    TRACE( "(%p, %p)\n", font_obj, size );
    if (size) *size = 0;
    return NULL;
}

void * WINAPI NtGdiFONTOBJ_pxoGetXform( void *font_obj )
{
    TRACE( "(%p)\n", font_obj );
    return NULL;
}

BOOL WINAPI NtGdiFONTOBJ_vGetInfo( void *font_obj, ULONG size, void *info )
{
    TRACE( "(%p, %u, %p)\n", font_obj, size, info );
    if (info && size) memset( info, 0, size );
    return FALSE;
}

BOOL WINAPI NtGdiPATHOBJ_bEnum( void *path_obj, void *data )
{
    TRACE( "(%p, %p)\n", path_obj, data );
    return FALSE;
}

BOOL WINAPI NtGdiPATHOBJ_bEnumClipLines( void *path_obj, ULONG size, void *cl )
{
    TRACE( "(%p, %u, %p)\n", path_obj, size, cl );
    return FALSE;
}

BOOL WINAPI NtGdiPATHOBJ_vEnumStart( void *path_obj )
{
    TRACE( "(%p)\n", path_obj );
    return TRUE;
}

BOOL WINAPI NtGdiPATHOBJ_vEnumStartClipLines( void *path_obj, void *clip, void *surf, void *line_attrs )
{
    TRACE( "(%p, %p, %p, %p)\n", path_obj, clip, surf, line_attrs );
    return TRUE;
}

BOOL WINAPI NtGdiPATHOBJ_vGetBounds( void *path_obj, void *rect )
{
    TRACE( "(%p, %p)\n", path_obj, rect );
    return FALSE;
}

BOOL WINAPI NtGdiSTROBJ_bEnum( void *str_obj, ULONG *count, void **pos )
{
    TRACE( "(%p, %p, %p)\n", str_obj, count, pos );
    if (count) *count = 0;
    return FALSE;
}

BOOL WINAPI NtGdiSTROBJ_bEnumPositionsOnly( void *str_obj, ULONG *count, void **pos )
{
    TRACE( "(%p, %p, %p)\n", str_obj, count, pos );
    if (count) *count = 0;
    return FALSE;
}

BOOL WINAPI NtGdiSTROBJ_bGetAdvanceWidths( void *str_obj, ULONG first, ULONG count, void *widths )
{
    TRACE( "(%p, %u, %u, %p)\n", str_obj, first, count, widths );
    return FALSE;
}

DWORD WINAPI NtGdiSTROBJ_dwGetCodePage( void *str_obj )
{
    TRACE( "(%p)\n", str_obj );
    return 0;
}

BOOL WINAPI NtGdiSTROBJ_vEnumStart( void *str_obj )
{
    TRACE( "(%p)\n", str_obj );
    return TRUE;
}

BOOL WINAPI NtGdiXFORMOBJ_bApplyXform( void *xfo, ULONG mode, ULONG count, void *in_pts, void *out_pts )
{
    TRACE( "(%p, %u, %u, %p, %p)\n", xfo, mode, count, in_pts, out_pts );
    return FALSE;
}

ULONG WINAPI NtGdiXFORMOBJ_iGetXform( void *xfo, void *xform )
{
    TRACE( "(%p, %p)\n", xfo, xform );
    return 0;
}

ULONG WINAPI NtGdiXLATEOBJ_cGetPalette( void *xlo, ULONG pal, ULONG count, ULONG *out_pal )
{
    TRACE( "(%p, %u, %u, %p)\n", xlo, pal, count, out_pal );
    return 0;
}

HANDLE WINAPI NtGdiXLATEOBJ_hGetColorTransform( void *xlo )
{
    TRACE( "(%p)\n", xlo );
    return NULL;
}

ULONG WINAPI NtGdiXLATEOBJ_iXlate( void *xlo, ULONG color )
{
    TRACE( "(%p, %#x)\n", xlo, color );
    return color;
}
