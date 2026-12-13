/*
 * WoW64 thunks for gdi_ext win32u syscalls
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

#include <stdarg.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "wow64win_private.h"

NTSTATUS WINAPI wow64_NtGdiAddEmbFontToDC( UINT *args )
{
    HDC hdc = get_handle( &args );
    ULONG *font_id32 = get_ptr( &args );
    void *font_id = font_id32 ? ULongToPtr( *font_id32 ) : NULL;
    HANDLE ret = NtGdiAddEmbFontToDC( hdc, font_id32 ? &font_id : NULL );
    if (font_id32) *font_id32 = PtrToUlong( font_id );
    return HandleToUlong( ret );
}

NTSTATUS WINAPI wow64_NtGdiAddRemoteFontToDC( UINT *args )
{
    HDC hdc = get_handle( &args );
    const void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    const void * ufis = get_ptr( &args );
    return HandleToUlong( NtGdiAddRemoteFontToDC( hdc, buf, size, ufis ) );
}

NTSTATUS WINAPI wow64_NtGdiAddRemoteMMInstanceToDC( UINT *args )
{
    HDC hdc = get_handle( &args );
    const void * dv = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtGdiAddRemoteMMInstanceToDC( hdc, dv, size );
}

NTSTATUS WINAPI wow64_NtGdiBeginGdiRendering( UINT *args )
{
    HBITMAP bitmap = get_handle( &args );
    BOOL discard = get_ulong( &args );
    ULONG *kernel_mode32 = get_ptr( &args );
    HANDLE kernel_mode = kernel_mode32 ? LongToHandle( *kernel_mode32 ) : NULL;
    BOOL ret = NtGdiBeginGdiRendering( bitmap, discard, kernel_mode32 ? &kernel_mode : NULL );
    if (kernel_mode32) *kernel_mode32 = HandleToULong( kernel_mode );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiChangeGhostFont( UINT *args )
{
    const void * font_id = get_ptr( &args );
    BOOL load = get_ulong( &args );
    return NtGdiChangeGhostFont( font_id, load );
}

NTSTATUS WINAPI wow64_NtGdiCheckBitmapBits( UINT *args )
{
    HDC hdc = get_handle( &args );
    HANDLE transform = get_handle( &args );
    void * bits = get_ptr( &args );
    ULONG format = get_ulong( &args );
    DWORD width = get_ulong( &args );
    DWORD height = get_ulong( &args );
    DWORD stride = get_ulong( &args );
    BYTE * result = get_ptr( &args );
    return NtGdiCheckBitmapBits( hdc, transform, bits, format, width, height, stride, result );
}

NTSTATUS WINAPI wow64_NtGdiColorCorrectPalette( UINT *args )
{
    HDC hdc = get_handle( &args );
    HPALETTE palette = get_handle( &args );
    ULONG first = get_ulong( &args );
    ULONG count = get_ulong( &args );
    PALETTEENTRY * entries = get_ptr( &args );
    ULONG command = get_ulong( &args );
    return NtGdiColorCorrectPalette( hdc, palette, first, count, entries, command );
}

NTSTATUS WINAPI wow64_NtGdiCombineTransform( UINT *args )
{
    XFORM * out = get_ptr( &args );
    const XFORM * x1 = get_ptr( &args );
    const XFORM * x2 = get_ptr( &args );
    return NtGdiCombineTransform( out, x1, x2 );
}

NTSTATUS WINAPI wow64_NtGdiConvertMetafileRect( UINT *args )
{
    HDC hdc = get_handle( &args );
    RECTL * rect = get_ptr( &args );
    return NtGdiConvertMetafileRect( hdc, rect );
}

NTSTATUS WINAPI wow64_NtGdiCreateBitmapFromDxSurface( UINT *args )
{
    HDC hdc = get_handle( &args );
    UINT width = get_ulong( &args );
    UINT height = get_ulong( &args );
    DWORD format = get_ulong( &args );
    HANDLE surface = get_handle( &args );
    return NtGdiCreateBitmapFromDxSurface( hdc, width, height, format, surface );
}

NTSTATUS WINAPI wow64_NtGdiCreateBitmapFromDxSurface2( UINT *args )
{
    HDC hdc = get_handle( &args );
    UINT width = get_ulong( &args );
    UINT height = get_ulong( &args );
    DWORD format = get_ulong( &args );
    DWORD subresource = get_ulong( &args );
    DWORD flags = get_ulong( &args );
    HANDLE surface = get_handle( &args );
    return NtGdiCreateBitmapFromDxSurface2( hdc, width, height, format, subresource, flags, surface );
}

NTSTATUS WINAPI wow64_NtGdiCreateColorSpace( UINT *args )
{
    const LOGCOLORSPACEW * lcs = get_ptr( &args );
    return HandleToUlong( NtGdiCreateColorSpace( lcs ) );
}

NTSTATUS WINAPI wow64_NtGdiCreateColorTransform( UINT *args )
{
    HDC hdc = get_handle( &args );
    const LOGCOLORSPACEW * lcs = get_ptr( &args );
    const void * src_profile = get_ptr( &args );
    ULONG src_size = get_ulong( &args );
    const void * dst_profile = get_ptr( &args );
    ULONG dst_size = get_ulong( &args );
    const void * target_profile = get_ptr( &args );
    ULONG target_size = get_ulong( &args );
    return HandleToUlong( NtGdiCreateColorTransform( hdc, lcs, src_profile, src_size, dst_profile, dst_size, target_profile, target_size ) );
}

NTSTATUS WINAPI wow64_NtGdiCreateServerMetaFile( UINT *args )
{
    DWORD type = get_ulong( &args );
    ULONG size = get_ulong( &args );
    const BYTE * data = get_ptr( &args );
    DWORD mm = get_ulong( &args );
    DWORD x_ext = get_ulong( &args );
    DWORD y_ext = get_ulong( &args );
    return HandleToUlong( NtGdiCreateServerMetaFile( type, size, data, mm, x_ext, y_ext ) );
}

NTSTATUS WINAPI wow64_NtGdiCreateSessionMappedDIBSection( UINT *args )
{
    HDC hdc = get_handle( &args );
    HANDLE section = get_handle( &args );
    DWORD offset = get_ulong( &args );
    const BITMAPINFO * bmi = get_ptr( &args );
    DWORD usage = get_ulong( &args );
    UINT header_size = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    ULONG_PTR color_space = get_ulong( &args );
    return HandleToUlong( NtGdiCreateSessionMappedDIBSection( hdc, section, offset, bmi, usage, header_size, flags, color_space ) );
}

NTSTATUS WINAPI wow64_NtGdiDeleteColorSpace( UINT *args )
{
    HCOLORSPACE hcs = get_handle( &args );
    return NtGdiDeleteColorSpace( hcs );
}

NTSTATUS WINAPI wow64_NtGdiDeleteColorTransform( UINT *args )
{
    HDC hdc = get_handle( &args );
    HANDLE transform = get_handle( &args );
    return NtGdiDeleteColorTransform( hdc, transform );
}

NTSTATUS WINAPI wow64_NtGdiDisableUMPDSandboxing( UINT *args )
{
    return NtGdiDisableUMPDSandboxing();
}

NTSTATUS WINAPI wow64_NtGdiDoBanding( UINT *args )
{
    HDC hdc = get_handle( &args );
    BOOL start = get_ulong( &args );
    POINTL * origin = get_ptr( &args );
    SIZE * size = get_ptr( &args );
    return NtGdiDoBanding( hdc, start, origin, size );
}

NTSTATUS WINAPI wow64_NtGdiDrawEscape( UINT *args )
{
    HDC hdc = get_handle( &args );
    INT escape = get_ulong( &args );
    INT in_size = get_ulong( &args );
    const char * in_data = get_ptr( &args );
    return NtGdiDrawEscape( hdc, escape, in_size, in_data );
}

NTSTATUS WINAPI wow64_NtGdiDwmCreatedBitmapRemotingOutput( UINT *args )
{
    return NtGdiDwmCreatedBitmapRemotingOutput();
}

NTSTATUS WINAPI wow64_NtGdiEnableEudc( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtGdiEnableEudc( enable );
}

NTSTATUS WINAPI wow64_NtGdiEndGdiRendering( UINT *args )
{
    HBITMAP bitmap = get_handle( &args );
    BOOL discard = get_ulong( &args );
    BOOL * kernel_mode = get_ptr( &args );
    HANDLE arg4 = get_handle( &args );
    return NtGdiEndGdiRendering( bitmap, discard, kernel_mode, arg4 );
}

NTSTATUS WINAPI wow64_NtGdiEnumObjects( UINT *args )
{
    HDC hdc = get_handle( &args );
    INT obj_type = get_ulong( &args );
    ULONG buf_size = get_ulong( &args );
    void * buf = get_ptr( &args );
    return NtGdiEnumObjects( hdc, obj_type, buf_size, buf );
}

NTSTATUS WINAPI wow64_NtGdiEudcLoadUnloadLink( UINT *args )
{
    const WCHAR * base_face = get_ptr( &args );
    UINT base_len = get_ulong( &args );
    const WCHAR * eudc_path = get_ptr( &args );
    UINT path_len = get_ulong( &args );
    INT priority = get_ulong( &args );
    INT font_link_type = get_ulong( &args );
    BOOL load = get_ulong( &args );
    return NtGdiEudcLoadUnloadLink( base_face, base_len, eudc_path, path_len, priority, font_link_type, load );
}

NTSTATUS WINAPI wow64_NtGdiForceUFIMapping( UINT *args )
{
    HDC hdc = get_handle( &args );
    const void * ufi = get_ptr( &args );
    return NtGdiForceUFIMapping( hdc, ufi );
}

NTSTATUS WINAPI wow64_NtGdiFullscreenControl( UINT *args )
{
    ULONG control = get_ulong( &args );
    void * in_buf = get_ptr( &args );
    ULONG in_size = get_ulong( &args );
    void * out_buf = get_ptr( &args );
    ULONG * out_size = get_ptr( &args );
    return NtGdiFullscreenControl( control, in_buf, in_size, out_buf, out_size );
}

NTSTATUS WINAPI wow64_NtGdiGetAppliedDeviceGammaRamp( UINT *args )
{
    const UNICODE_STRING32 *device32 = get_ptr( &args );
    UNICODE_STRING device;
    void * ramp = get_ptr( &args );
    return NtGdiGetAppliedDeviceGammaRamp( unicode_str_32to64( &device, device32 ), ramp );
}

NTSTATUS WINAPI wow64_NtGdiGetCharSet( UINT *args )
{
    HDC hdc = get_handle( &args );
    return NtGdiGetCharSet( hdc );
}

NTSTATUS WINAPI wow64_NtGdiGetCharacterPlacementW( UINT *args )
{
    HDC hdc = get_handle( &args );
    const WCHAR * str = get_ptr( &args );
    INT count = get_ulong( &args );
    INT max_extent = get_ulong( &args );
    GCP_RESULTSW * results = get_ptr( &args );
    DWORD flags = get_ulong( &args );
    return NtGdiGetCharacterPlacementW( hdc, str, count, max_extent, results, flags );
}

NTSTATUS WINAPI wow64_NtGdiGetColorSpaceforBitmap( UINT *args )
{
    HBITMAP bitmap = get_handle( &args );
    return HandleToUlong( NtGdiGetColorSpaceforBitmap( bitmap ) );
}

NTSTATUS WINAPI wow64_NtGdiGetDCforBitmap( UINT *args )
{
    HBITMAP bitmap = get_handle( &args );
    return HandleToUlong( NtGdiGetDCforBitmap( bitmap ) );
}

NTSTATUS WINAPI wow64_NtGdiGetDeviceCapsAll( UINT *args )
{
    HDC hdc = get_handle( &args );
    void * caps = get_ptr( &args );
    return NtGdiGetDeviceCapsAll( hdc, caps );
}

NTSTATUS WINAPI wow64_NtGdiGetDeviceWidth( UINT *args )
{
    HDC hdc = get_handle( &args );
    return NtGdiGetDeviceWidth( hdc );
}

NTSTATUS WINAPI wow64_NtGdiGetDhpdev( UINT *args )
{
    HANDLE hdev = get_handle( &args );
    return HandleToUlong( NtGdiGetDhpdev( hdev ) );
}

NTSTATUS WINAPI wow64_NtGdiGetETM( UINT *args )
{
    HDC hdc = get_handle( &args );
    void * etm = get_ptr( &args );
    return NtGdiGetETM( hdc, etm );
}

NTSTATUS WINAPI wow64_NtGdiGetEmbUFI( UINT *args )
{
    HDC hdc = get_handle( &args );
    void * ufi = get_ptr( &args );
    void * subset = get_ptr( &args );
    ULONG * count = get_ptr( &args );
    ULONG * checksum = get_ptr( &args );
    ULONG * flags = get_ptr( &args );
    void * font_id = get_ptr( &args );
    return NtGdiGetEmbUFI( hdc, ufi, subset, count, checksum, flags, font_id );
}

NTSTATUS WINAPI wow64_NtGdiGetEntry( UINT *args )
{
    ULONG index = get_ulong( &args );
    void * entry = get_ptr( &args );
    return NtGdiGetEntry( index, entry );
}

NTSTATUS WINAPI wow64_NtGdiGetEudcTimeStampEx( UINT *args )
{
    const WCHAR * base_face = get_ptr( &args );
    ULONG len = get_ulong( &args );
    BOOL system = get_ulong( &args );
    return NtGdiGetEudcTimeStampEx( base_face, len, system );
}

NTSTATUS WINAPI wow64_NtGdiGetFontResourceInfoInternalW( UINT *args )
{
    const WCHAR * files = get_ptr( &args );
    ULONG cwc = get_ulong( &args );
    ULONG files_count = get_ulong( &args );
    UINT buf_size = get_ulong( &args );
    DWORD * bytes_needed = get_ptr( &args );
    void * buf = get_ptr( &args );
    DWORD type = get_ulong( &args );
    return NtGdiGetFontResourceInfoInternalW( files, cwc, files_count, buf_size, bytes_needed, buf, type );
}

NTSTATUS WINAPI wow64_NtGdiGetGammaRampCapability( UINT *args )
{
    HMONITOR monitor = get_handle( &args );
    return NtGdiGetGammaRampCapability( monitor );
}

NTSTATUS WINAPI wow64_NtGdiGetGlyphIndicesWInternal( UINT *args )
{
    HDC hdc = get_handle( &args );
    const WCHAR * str = get_ptr( &args );
    INT count = get_ulong( &args );
    WORD * indices = get_ptr( &args );
    DWORD flags = get_ulong( &args );
    BOOL subset = get_ulong( &args );
    return NtGdiGetGlyphIndicesWInternal( hdc, str, count, indices, flags, subset );
}

NTSTATUS WINAPI wow64_NtGdiGetLinkedUFIs( UINT *args )
{
    HDC hdc = get_handle( &args );
    void * ufis = get_ptr( &args );
    INT size = get_ulong( &args );
    return NtGdiGetLinkedUFIs( hdc, ufis, size );
}

NTSTATUS WINAPI wow64_NtGdiGetMonitorID( UINT *args )
{
    HMONITOR monitor = get_handle( &args );
    DWORD len = get_ulong( &args );
    WCHAR * id = get_ptr( &args );
    return NtGdiGetMonitorID( monitor, len, id );
}

NTSTATUS WINAPI wow64_NtGdiGetObjectBitmapHandle( UINT *args )
{
    HBRUSH brush = get_handle( &args );
    UINT * usage = get_ptr( &args );
    return HandleToUlong( NtGdiGetObjectBitmapHandle( brush, usage ) );
}

NTSTATUS WINAPI wow64_NtGdiGetPerBandInfo( UINT *args )
{
    HDC hdc = get_handle( &args );
    void * info = get_ptr( &args );
    return NtGdiGetPerBandInfo( hdc, info );
}

NTSTATUS WINAPI wow64_NtGdiGetProcessSessionFonts( UINT *args )
{
    HANDLE process = get_handle( &args );
    ULONG count = get_ulong( &args );
    void * ufis = get_ptr( &args );
    ULONG * needed = get_ptr( &args );
    ULONG * cookie = get_ptr( &args );
    return NtGdiGetProcessSessionFonts( process, count, ufis, needed, cookie );
}

NTSTATUS WINAPI wow64_NtGdiGetServerMetaFileBits( UINT *args )
{
    HANDLE mf = get_handle( &args );
    ULONG size = get_ulong( &args );
    BYTE * data = get_ptr( &args );
    DWORD * mm = get_ptr( &args );
    DWORD * x_ext = get_ptr( &args );
    DWORD * y_ext = get_ptr( &args );
    DWORD * type = get_ptr( &args );
    return NtGdiGetServerMetaFileBits( mf, size, data, mm, x_ext, y_ext, type );
}

NTSTATUS WINAPI wow64_NtGdiGetStats( UINT *args )
{
    HANDLE process = get_handle( &args );
    INT index = get_ulong( &args );
    INT pid_type = get_ulong( &args );
    void * results = get_ptr( &args );
    UINT size = get_ulong( &args );
    return NtGdiGetStats( process, index, pid_type, results, size );
}

NTSTATUS WINAPI wow64_NtGdiGetStringBitmapW( UINT *args )
{
    HDC hdc = get_handle( &args );
    const WCHAR * str = get_ptr( &args );
    UINT count = get_ulong( &args );
    void * buf = get_ptr( &args );
    UINT size = get_ulong( &args );
    return NtGdiGetStringBitmapW( hdc, str, count, buf, size );
}

NTSTATUS WINAPI wow64_NtGdiGetTextExtent( UINT *args )
{
    HDC hdc = get_handle( &args );
    const WCHAR * str = get_ptr( &args );
    INT count = get_ulong( &args );
    SIZE * size = get_ptr( &args );
    UINT flags = get_ulong( &args );
    return NtGdiGetTextExtent( hdc, str, count, size, flags );
}

NTSTATUS WINAPI wow64_NtGdiGetUFI( UINT *args )
{
    HDC hdc = get_handle( &args );
    void * ufi = get_ptr( &args );
    void * dv = get_ptr( &args );
    ULONG * dv_size = get_ptr( &args );
    ULONG * checksum = get_ptr( &args );
    void * font_id = get_ptr( &args );
    return NtGdiGetUFI( hdc, ufi, dv, dv_size, checksum, font_id );
}

NTSTATUS WINAPI wow64_NtGdiGetUFIPathname( UINT *args )
{
    const void * ufi = get_ptr( &args );
    ULONG * len = get_ptr( &args );
    WCHAR * path = get_ptr( &args );
    ULONG * num_files = get_ptr( &args );
    DWORD flags = get_ulong( &args );
    BOOL * force_mem = get_ptr( &args );
    ULONG * offset = get_ptr( &args );
    void * font_data = get_ptr( &args );
    BOOL * is_tt = get_ptr( &args );
    ULONG * file_size = get_ptr( &args );
    return NtGdiGetUFIPathname( ufi, len, path, num_files, flags, force_mem, offset, font_data, is_tt, file_size );
}

NTSTATUS WINAPI wow64_NtGdiGetWidthTable( UINT *args )
{
    HDC hdc = get_handle( &args );
    ULONG special = get_ulong( &args );
    const WCHAR * wc = get_ptr( &args );
    ULONG count = get_ulong( &args );
    USHORT * widths = get_ptr( &args );
    void * wdata = get_ptr( &args );
    void * fl = get_ptr( &args );
    return NtGdiGetWidthTable( hdc, special, wc, count, widths, wdata, fl );
}

NTSTATUS WINAPI wow64_NtGdiHLSurfGetInformation( UINT *args )
{
    HANDLE surface = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    void * buf = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return NtGdiHLSurfGetInformation( surface, info_class, buf, size );
}

NTSTATUS WINAPI wow64_NtGdiHLSurfSetInformation( UINT *args )
{
    HANDLE surface = get_handle( &args );
    ULONG info_class = get_ulong( &args );
    const void * buf = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtGdiHLSurfSetInformation( surface, info_class, buf, size );
}

NTSTATUS WINAPI wow64_NtGdiHT_Get8BPPFormatPalette( UINT *args )
{
    PALETTEENTRY * entries = get_ptr( &args );
    USHORT red_gamma = get_ulong( &args );
    USHORT green_gamma = get_ulong( &args );
    USHORT blue_gamma = get_ulong( &args );
    return NtGdiHT_Get8BPPFormatPalette( entries, red_gamma, green_gamma, blue_gamma );
}

NTSTATUS WINAPI wow64_NtGdiHT_Get8BPPMaskPalette( UINT *args )
{
    PALETTEENTRY * entries = get_ptr( &args );
    BOOL use_8bpp = get_ulong( &args );
    BYTE cm_mask = get_ulong( &args );
    USHORT red_gamma = get_ulong( &args );
    USHORT green_gamma = get_ulong( &args );
    USHORT blue_gamma = get_ulong( &args );
    return NtGdiHT_Get8BPPMaskPalette( entries, use_8bpp, cm_mask, red_gamma, green_gamma, blue_gamma );
}

NTSTATUS WINAPI wow64_NtGdiInit( UINT *args )
{
    return NtGdiInit();
}

NTSTATUS WINAPI wow64_NtGdiInit2( UINT *args )
{
    return NtGdiInit2();
}

NTSTATUS WINAPI wow64_NtGdiMakeInfoDC( UINT *args )
{
    HDC hdc = get_handle( &args );
    BOOL set = get_ulong( &args );
    return NtGdiMakeInfoDC( hdc, set );
}

NTSTATUS WINAPI wow64_NtGdiMakeObjectUnXferable( UINT *args )
{
    HGDIOBJ handle = get_handle( &args );
    return NtGdiMakeObjectUnXferable( handle );
}

NTSTATUS WINAPI wow64_NtGdiMakeObjectXferable( UINT *args )
{
    HGDIOBJ handle = get_handle( &args );
    DWORD pid = get_ulong( &args );
    return NtGdiMakeObjectXferable( handle, pid );
}

NTSTATUS WINAPI wow64_NtGdiMirrorWindowOrg( UINT *args )
{
    HDC hdc = get_handle( &args );
    return NtGdiMirrorWindowOrg( hdc );
}

NTSTATUS WINAPI wow64_NtGdiMonoBitmap( UINT *args )
{
    HBITMAP bitmap = get_handle( &args );
    return NtGdiMonoBitmap( bitmap );
}

NTSTATUS WINAPI wow64_NtGdiPolyPatBlt( UINT *args )
{
    HDC hdc = get_handle( &args );
    DWORD rop = get_ulong( &args );
    const void * polys = get_ptr( &args );
    DWORD count = get_ulong( &args );
    DWORD mode = get_ulong( &args );
    return NtGdiPolyPatBlt( hdc, rop, polys, count, mode );
}

NTSTATUS WINAPI wow64_NtGdiPolyTextOutW( UINT *args )
{
    HDC hdc = get_handle( &args );
    const POLYTEXTW * ppt = get_ptr( &args );
    INT nstrings = get_ulong( &args );
    DWORD codepage = get_ulong( &args );
    return NtGdiPolyTextOutW( hdc, ppt, nstrings, codepage );
}

NTSTATUS WINAPI wow64_NtGdiQueryFonts( UINT *args )
{
    void * font_list = get_ptr( &args );
    ULONG count = get_ulong( &args );
    LARGE_INTEGER * time_stamp = get_ptr( &args );
    return NtGdiQueryFonts( font_list, count, time_stamp );
}

NTSTATUS WINAPI wow64_NtGdiRemoveMergeFont( UINT *args )
{
    HDC hdc = get_handle( &args );
    const void * ufi = get_ptr( &args );
    return NtGdiRemoveMergeFont( hdc, ufi );
}

NTSTATUS WINAPI wow64_NtGdiSetColorSpace( UINT *args )
{
    HDC hdc = get_handle( &args );
    HCOLORSPACE hcs = get_handle( &args );
    return HandleToUlong( NtGdiSetColorSpace( hdc, hcs ) );
}

NTSTATUS WINAPI wow64_NtGdiSetFontXform( UINT *args )
{
    HDC hdc = get_handle( &args );
    DWORD x_scale = get_ulong( &args );
    DWORD y_scale = get_ulong( &args );
    return NtGdiSetFontXform( hdc, x_scale, y_scale );
}

NTSTATUS WINAPI wow64_NtGdiSetIcmMode( UINT *args )
{
    HDC hdc = get_handle( &args );
    ULONG mode = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    return NtGdiSetIcmMode( hdc, mode, flags );
}

NTSTATUS WINAPI wow64_NtGdiSetLinkedUFIs( UINT *args )
{
    HDC hdc = get_handle( &args );
    const void * ufis = get_ptr( &args );
    ULONG count = get_ulong( &args );
    return NtGdiSetLinkedUFIs( hdc, ufis, count );
}

NTSTATUS WINAPI wow64_NtGdiSetPUMPDOBJ( UINT *args )
{
    HANDLE humpd = get_handle( &args );
    BOOL store = get_ulong( &args );
    ULONG *prev_humpd32 = get_ptr( &args );
    HANDLE prev_humpd = prev_humpd32 ? LongToHandle( *prev_humpd32 ) : NULL;
    BOOL * wow64 = get_ptr( &args );
    BOOL ret = NtGdiSetPUMPDOBJ( humpd, store, prev_humpd32 ? &prev_humpd : NULL, wow64 );
    if (prev_humpd32) *prev_humpd32 = HandleToULong( prev_humpd );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiSetPrivateDeviceGammaRamp( UINT *args )
{
    const UNICODE_STRING32 *device32 = get_ptr( &args );
    UNICODE_STRING device;
    const void * ramp = get_ptr( &args );
    return NtGdiSetPrivateDeviceGammaRamp( unicode_str_32to64( &device, device32 ), ramp );
}

NTSTATUS WINAPI wow64_NtGdiSetSizeDevice( UINT *args )
{
    HDC hdc = get_handle( &args );
    INT cx = get_ulong( &args );
    INT cy = get_ulong( &args );
    return NtGdiSetSizeDevice( hdc, cx, cy );
}

NTSTATUS WINAPI wow64_NtGdiSetUMPDSandboxState( UINT *args )
{
    BOOL enable = get_ulong( &args );
    return NtGdiSetUMPDSandboxState( enable );
}

NTSTATUS WINAPI wow64_NtGdiUMPDEngFreeUserMem( UINT *args )
{
    void * mem = get_ptr( &args );
    return NtGdiUMPDEngFreeUserMem( mem );
}

NTSTATUS WINAPI wow64_NtGdiUnloadPrinterDriver( UINT *args )
{
    const WCHAR * driver = get_ptr( &args );
    ULONG len = get_ulong( &args );
    return NtGdiUnloadPrinterDriver( driver, len );
}

NTSTATUS WINAPI wow64_NtGdiUnmapMemFont( UINT *args )
{
    void * font = get_ptr( &args );
    return NtGdiUnmapMemFont( font );
}

NTSTATUS WINAPI wow64_NtGdiUpdateTransform( UINT *args )
{
    HDC hdc = get_handle( &args );
    return NtGdiUpdateTransform( hdc );
}

NTSTATUS WINAPI wow64_NtGdiWaitForTextReady( UINT *args )
{
    return NtGdiWaitForTextReady();
}

NTSTATUS WINAPI wow64_NtGdiDdCreateFullscreenSprite( UINT *args )
{
    HDC hdc = get_handle( &args );
    COLORREF color_key = get_ulong( &args );
    ULONG *sprite32 = get_ptr( &args );
    HANDLE sprite = sprite32 ? LongToHandle( *sprite32 ) : NULL;
    ULONG *sprite_dc32 = get_ptr( &args );
    HDC sprite_dc = sprite_dc32 ? LongToHandle( *sprite_dc32 ) : NULL;
    HANDLE ret = NtGdiDdCreateFullscreenSprite( hdc, color_key, sprite32 ? &sprite : NULL, sprite_dc32 ? &sprite_dc : NULL );
    if (sprite32) *sprite32 = HandleToULong( sprite );
    if (sprite_dc32) *sprite_dc32 = HandleToULong( sprite_dc );
    return HandleToUlong( ret );
}

NTSTATUS WINAPI wow64_NtGdiDdDestroyFullscreenSprite( UINT *args )
{
    HDC hdc = get_handle( &args );
    HANDLE sprite = get_handle( &args );
    return NtGdiDdDestroyFullscreenSprite( hdc, sprite );
}

NTSTATUS WINAPI wow64_NtGdiDdNotifyFullscreenSpriteUpdate( UINT *args )
{
    HDC hdc = get_handle( &args );
    HANDLE sprite = get_handle( &args );
    return NtGdiDdNotifyFullscreenSpriteUpdate( hdc, sprite );
}

NTSTATUS WINAPI wow64_NtGdiDdQueryVisRgnUniqueness( UINT *args )
{
    return NtGdiDdQueryVisRgnUniqueness();
}

NTSTATUS WINAPI wow64_NtGdiGetNumberOfPhysicalMonitors( UINT *args )
{
    HMONITOR monitor = get_handle( &args );
    DWORD * count = get_ptr( &args );
    return NtGdiGetNumberOfPhysicalMonitors( monitor, count );
}

NTSTATUS WINAPI wow64_NtGdiGetPhysicalMonitorDescription( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    DWORD len = get_ulong( &args );
    WCHAR * desc = get_ptr( &args );
    return NtGdiGetPhysicalMonitorDescription( monitor, len, desc );
}

NTSTATUS WINAPI wow64_NtGdiGetPhysicalMonitorFromTarget( UINT *args )
{
    const LUID * luid = get_ptr( &args );
    ULONG target_id = get_ulong( &args );
    DWORD len = get_ulong( &args );
    void * monitor = get_ptr( &args );
    return NtGdiGetPhysicalMonitorFromTarget( luid, target_id, len, monitor );
}

NTSTATUS WINAPI wow64_NtGdiGetPhysicalMonitors( UINT *args )
{
    HMONITOR monitor = get_handle( &args );
    DWORD array_size = get_ulong( &args );
    DWORD * count = get_ptr( &args );
    void * monitors = get_ptr( &args );
    return NtGdiGetPhysicalMonitors( monitor, array_size, count, monitors );
}

NTSTATUS WINAPI wow64_NtGdiDestroyPhysicalMonitor( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    return NtGdiDestroyPhysicalMonitor( monitor );
}

NTSTATUS WINAPI wow64_NtGdiDDCCIGetCapabilitiesString( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    char * buf = get_ptr( &args );
    DWORD len = get_ulong( &args );
    return NtGdiDDCCIGetCapabilitiesString( monitor, buf, len );
}

NTSTATUS WINAPI wow64_NtGdiDDCCIGetCapabilitiesStringLength( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    DWORD * len = get_ptr( &args );
    return NtGdiDDCCIGetCapabilitiesStringLength( monitor, len );
}

NTSTATUS WINAPI wow64_NtGdiDDCCIGetTimingReport( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    void * report = get_ptr( &args );
    return NtGdiDDCCIGetTimingReport( monitor, report );
}

NTSTATUS WINAPI wow64_NtGdiDDCCIGetVCPFeature( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    ULONG vcp_code = get_ulong( &args );
    ULONG * type = get_ptr( &args );
    DWORD * cur_val = get_ptr( &args );
    DWORD * max_val = get_ptr( &args );
    return NtGdiDDCCIGetVCPFeature( monitor, vcp_code, type, cur_val, max_val );
}

NTSTATUS WINAPI wow64_NtGdiDDCCISaveCurrentSettings( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    return NtGdiDDCCISaveCurrentSettings( monitor );
}

NTSTATUS WINAPI wow64_NtGdiDDCCISetVCPFeature( UINT *args )
{
    HANDLE monitor = get_handle( &args );
    ULONG vcp_code = get_ulong( &args );
    DWORD new_val = get_ulong( &args );
    return NtGdiDDCCISetVCPFeature( monitor, vcp_code, new_val );
}

NTSTATUS WINAPI wow64_NtGdiConfigureOPMProtectedOutput( UINT *args )
{
    HANDLE output = get_handle( &args );
    const void * params = get_ptr( &args );
    ULONG size = get_ulong( &args );
    const void * extra = get_ptr( &args );
    return NtGdiConfigureOPMProtectedOutput( output, params, size, extra );
}

NTSTATUS WINAPI wow64_NtGdiCreateOPMProtectedOutput( UINT *args )
{
    const LUID * luid = get_ptr( &args );
    ULONG target_id = get_ulong( &args );
    return NtGdiCreateOPMProtectedOutput( luid, target_id );
}

NTSTATUS WINAPI wow64_NtGdiCreateOPMProtectedOutputs( UINT *args )
{
    const UNICODE_STRING32 *device32 = get_ptr( &args );
    UNICODE_STRING device;
    ULONG semantics = get_ulong( &args );
    ULONG max_outputs = get_ulong( &args );
    ULONG * num_outputs = get_ptr( &args );
    ULONG *outputs32 = get_ptr( &args );
    HANDLE outputs = outputs32 ? LongToHandle( *outputs32 ) : NULL;
    NTSTATUS ret = NtGdiCreateOPMProtectedOutputs( unicode_str_32to64( &device, device32 ), semantics, max_outputs, num_outputs, outputs32 ? &outputs : NULL );
    if (outputs32) *outputs32 = HandleToULong( outputs );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiDestroyOPMProtectedOutput( UINT *args )
{
    HANDLE output = get_handle( &args );
    return NtGdiDestroyOPMProtectedOutput( output );
}

NTSTATUS WINAPI wow64_NtGdiGetCOPPCompatibleOPMInformation( UINT *args )
{
    HANDLE output = get_handle( &args );
    const void * params = get_ptr( &args );
    void * info = get_ptr( &args );
    return NtGdiGetCOPPCompatibleOPMInformation( output, params, info );
}

NTSTATUS WINAPI wow64_NtGdiGetCertificate( UINT *args )
{
    const UNICODE_STRING32 *device32 = get_ptr( &args );
    UNICODE_STRING device;
    ULONG cert_type = get_ulong( &args );
    BYTE * cert = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtGdiGetCertificate( unicode_str_32to64( &device, device32 ), cert_type, cert, size );
}

NTSTATUS WINAPI wow64_NtGdiGetCertificateByHandle( UINT *args )
{
    HANDLE output = get_handle( &args );
    ULONG cert_type = get_ulong( &args );
    BYTE * cert = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return NtGdiGetCertificateByHandle( output, cert_type, cert, size );
}

NTSTATUS WINAPI wow64_NtGdiGetCertificateSize( UINT *args )
{
    const UNICODE_STRING32 *device32 = get_ptr( &args );
    UNICODE_STRING device;
    ULONG cert_type = get_ulong( &args );
    ULONG * size = get_ptr( &args );
    return NtGdiGetCertificateSize( unicode_str_32to64( &device, device32 ), cert_type, size );
}

NTSTATUS WINAPI wow64_NtGdiGetCertificateSizeByHandle( UINT *args )
{
    HANDLE output = get_handle( &args );
    ULONG cert_type = get_ulong( &args );
    ULONG * size = get_ptr( &args );
    return NtGdiGetCertificateSizeByHandle( output, cert_type, size );
}

NTSTATUS WINAPI wow64_NtGdiGetOPMInformation( UINT *args )
{
    HANDLE output = get_handle( &args );
    const void * params = get_ptr( &args );
    void * info = get_ptr( &args );
    return NtGdiGetOPMInformation( output, params, info );
}

NTSTATUS WINAPI wow64_NtGdiGetOPMRandomNumber( UINT *args )
{
    HANDLE output = get_handle( &args );
    void * random_num = get_ptr( &args );
    return NtGdiGetOPMRandomNumber( output, random_num );
}

NTSTATUS WINAPI wow64_NtGdiGetSuggestedOPMProtectedOutputArraySize( UINT *args )
{
    const UNICODE_STRING32 *device32 = get_ptr( &args );
    UNICODE_STRING device;
    DWORD * size = get_ptr( &args );
    return NtGdiGetSuggestedOPMProtectedOutputArraySize( unicode_str_32to64( &device, device32 ), size );
}

NTSTATUS WINAPI wow64_NtGdiSetOPMSigningKeyAndSequenceNumbers( UINT *args )
{
    HANDLE output = get_handle( &args );
    const void * params = get_ptr( &args );
    return NtGdiSetOPMSigningKeyAndSequenceNumbers( output, params );
}

NTSTATUS WINAPI wow64_NtGdiBRUSHOBJ_DeleteRbrush( UINT *args )
{
    void * brush_obj = get_ptr( &args );
    void * rbrush = get_ptr( &args );
    return NtGdiBRUSHOBJ_DeleteRbrush( brush_obj, rbrush );
}

NTSTATUS WINAPI wow64_NtGdiBRUSHOBJ_hGetColorTransform( UINT *args )
{
    void * brush_obj = get_ptr( &args );
    return HandleToUlong( NtGdiBRUSHOBJ_hGetColorTransform( brush_obj ) );
}

NTSTATUS WINAPI wow64_NtGdiBRUSHOBJ_pvAllocRbrush( UINT *args )
{
    void * brush_obj = get_ptr( &args );
    ULONG size = get_ulong( &args );
    return PtrToUlong( NtGdiBRUSHOBJ_pvAllocRbrush( brush_obj, size ) );
}

NTSTATUS WINAPI wow64_NtGdiBRUSHOBJ_pvGetRbrush( UINT *args )
{
    void * brush_obj = get_ptr( &args );
    return PtrToUlong( NtGdiBRUSHOBJ_pvGetRbrush( brush_obj ) );
}

NTSTATUS WINAPI wow64_NtGdiBRUSHOBJ_ulGetBrushColor( UINT *args )
{
    void * brush_obj = get_ptr( &args );
    return NtGdiBRUSHOBJ_ulGetBrushColor( brush_obj );
}

NTSTATUS WINAPI wow64_NtGdiCLIPOBJ_bEnum( UINT *args )
{
    void * clip_obj = get_ptr( &args );
    ULONG size = get_ulong( &args );
    ULONG * data = get_ptr( &args );
    return NtGdiCLIPOBJ_bEnum( clip_obj, size, data );
}

NTSTATUS WINAPI wow64_NtGdiCLIPOBJ_cEnumStart( UINT *args )
{
    void * clip_obj = get_ptr( &args );
    BOOL all = get_ulong( &args );
    ULONG type = get_ulong( &args );
    ULONG direction = get_ulong( &args );
    ULONG limit = get_ulong( &args );
    return NtGdiCLIPOBJ_cEnumStart( clip_obj, all, type, direction, limit );
}

NTSTATUS WINAPI wow64_NtGdiCLIPOBJ_ppoGetPath( UINT *args )
{
    void * clip_obj = get_ptr( &args );
    return PtrToUlong( NtGdiCLIPOBJ_ppoGetPath( clip_obj ) );
}

NTSTATUS WINAPI wow64_NtGdiEngAlphaBlend( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    RECTL * dst_rect = get_ptr( &args );
    RECTL * src_rect = get_ptr( &args );
    void * blend = get_ptr( &args );
    return NtGdiEngAlphaBlend( dest, src, clip, xlo, dst_rect, src_rect, blend );
}

NTSTATUS WINAPI wow64_NtGdiEngAssociateSurface( UINT *args )
{
    HANDLE surf = get_handle( &args );
    HANDLE hdev = get_handle( &args );
    ULONG hooks = get_ulong( &args );
    return NtGdiEngAssociateSurface( surf, hdev, hooks );
}

NTSTATUS WINAPI wow64_NtGdiEngBitBlt( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * mask = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    RECTL * dst_rect = get_ptr( &args );
    POINTL * src_pt = get_ptr( &args );
    POINTL * mask_pt = get_ptr( &args );
    void * brush = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    DWORD rop4 = get_ulong( &args );
    return NtGdiEngBitBlt( dest, src, mask, clip, xlo, dst_rect, src_pt, mask_pt, brush, brush_org, rop4 );
}

NTSTATUS WINAPI wow64_NtGdiEngCheckAbort( UINT *args )
{
    void * surf = get_ptr( &args );
    return NtGdiEngCheckAbort( surf );
}

NTSTATUS WINAPI wow64_NtGdiEngComputeGlyphSet( UINT *args )
{
    INT codepage = get_ulong( &args );
    INT first_char = get_ulong( &args );
    INT num_chars = get_ulong( &args );
    return PtrToUlong( NtGdiEngComputeGlyphSet( codepage, first_char, num_chars ) );
}

NTSTATUS WINAPI wow64_NtGdiEngCopyBits( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    RECTL * dst_rect = get_ptr( &args );
    POINTL * src_pt = get_ptr( &args );
    return NtGdiEngCopyBits( dest, src, clip, xlo, dst_rect, src_pt );
}

NTSTATUS WINAPI wow64_NtGdiEngCreateBitmap( UINT *args )
{
    ULONG cx = get_ulong( &args );
    ULONG cy = get_ulong( &args );
    LONG width = get_ulong( &args );
    ULONG format = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    void * bits = get_ptr( &args );
    return HandleToUlong( NtGdiEngCreateBitmap( cx, cy, width, format, flags, bits ) );
}

NTSTATUS WINAPI wow64_NtGdiEngCreateClip( UINT *args )
{
    return PtrToUlong( NtGdiEngCreateClip() );
}

NTSTATUS WINAPI wow64_NtGdiEngCreateDeviceBitmap( UINT *args )
{
    HANDLE dhs = get_handle( &args );
    ULONG cx = get_ulong( &args );
    ULONG cy = get_ulong( &args );
    ULONG format = get_ulong( &args );
    return HandleToUlong( NtGdiEngCreateDeviceBitmap( dhs, cx, cy, format ) );
}

NTSTATUS WINAPI wow64_NtGdiEngCreateDeviceSurface( UINT *args )
{
    HANDLE dhs = get_handle( &args );
    ULONG cx = get_ulong( &args );
    ULONG cy = get_ulong( &args );
    ULONG format = get_ulong( &args );
    return HandleToUlong( NtGdiEngCreateDeviceSurface( dhs, cx, cy, format ) );
}

NTSTATUS WINAPI wow64_NtGdiEngCreatePalette( UINT *args )
{
    ULONG mode = get_ulong( &args );
    ULONG count = get_ulong( &args );
    ULONG * colors = get_ptr( &args );
    ULONG red_mask = get_ulong( &args );
    ULONG green_mask = get_ulong( &args );
    ULONG blue_mask = get_ulong( &args );
    return HandleToUlong( NtGdiEngCreatePalette( mode, count, colors, red_mask, green_mask, blue_mask ) );
}

NTSTATUS WINAPI wow64_NtGdiEngDeleteClip( UINT *args )
{
    void * clip = get_ptr( &args );
    return NtGdiEngDeleteClip( clip );
}

NTSTATUS WINAPI wow64_NtGdiEngDeletePalette( UINT *args )
{
    HPALETTE pal = get_handle( &args );
    return NtGdiEngDeletePalette( pal );
}

NTSTATUS WINAPI wow64_NtGdiEngDeletePath( UINT *args )
{
    void * path = get_ptr( &args );
    return NtGdiEngDeletePath( path );
}

NTSTATUS WINAPI wow64_NtGdiEngDeleteSurface( UINT *args )
{
    HANDLE surf = get_handle( &args );
    return NtGdiEngDeleteSurface( surf );
}

NTSTATUS WINAPI wow64_NtGdiEngEraseSurface( UINT *args )
{
    void * surf = get_ptr( &args );
    RECTL * rect = get_ptr( &args );
    ULONG color = get_ulong( &args );
    return NtGdiEngEraseSurface( surf, rect, color );
}

NTSTATUS WINAPI wow64_NtGdiEngFillPath( UINT *args )
{
    void * surf = get_ptr( &args );
    void * path = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * brush = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    DWORD mix = get_ulong( &args );
    ULONG options = get_ulong( &args );
    return NtGdiEngFillPath( surf, path, clip, brush, brush_org, mix, options );
}

NTSTATUS WINAPI wow64_NtGdiEngGradientFill( UINT *args )
{
    void * surf = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    void * verts = get_ptr( &args );
    ULONG nvert = get_ulong( &args );
    void * mesh = get_ptr( &args );
    ULONG nmesh = get_ulong( &args );
    RECTL * extents = get_ptr( &args );
    POINTL * dither_org = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    return NtGdiEngGradientFill( surf, clip, xlo, verts, nvert, mesh, nmesh, extents, dither_org, mode );
}

NTSTATUS WINAPI wow64_NtGdiEngLineTo( UINT *args )
{
    void * surf = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * brush = get_ptr( &args );
    LONG x1 = get_ulong( &args );
    LONG y1 = get_ulong( &args );
    LONG x2 = get_ulong( &args );
    LONG y2 = get_ulong( &args );
    RECTL * bounds = get_ptr( &args );
    DWORD mix = get_ulong( &args );
    return NtGdiEngLineTo( surf, clip, brush, x1, y1, x2, y2, bounds, mix );
}

NTSTATUS WINAPI wow64_NtGdiEngLockSurface( UINT *args )
{
    HANDLE surf = get_handle( &args );
    return PtrToUlong( NtGdiEngLockSurface( surf ) );
}

NTSTATUS WINAPI wow64_NtGdiEngMarkBandingSurface( UINT *args )
{
    HANDLE surf = get_handle( &args );
    return NtGdiEngMarkBandingSurface( surf );
}

NTSTATUS WINAPI wow64_NtGdiEngPaint( UINT *args )
{
    void * surf = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * brush = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    DWORD mix = get_ulong( &args );
    return NtGdiEngPaint( surf, clip, brush, brush_org, mix );
}

NTSTATUS WINAPI wow64_NtGdiEngPlgBlt( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * mask = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    void * color_adj = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    void * pt_fix = get_ptr( &args );
    RECTL * src_rect = get_ptr( &args );
    POINTL * mask_pt = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    return NtGdiEngPlgBlt( dest, src, mask, clip, xlo, color_adj, brush_org, pt_fix, src_rect, mask_pt, mode );
}

NTSTATUS WINAPI wow64_NtGdiEngStretchBlt( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * mask = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    void * color_adj = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    RECTL * dst_rect = get_ptr( &args );
    RECTL * src_rect = get_ptr( &args );
    POINTL * mask_pt = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    return NtGdiEngStretchBlt( dest, src, mask, clip, xlo, color_adj, brush_org, dst_rect, src_rect, mask_pt, mode );
}

NTSTATUS WINAPI wow64_NtGdiEngStretchBltROP( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * mask = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    void * color_adj = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    RECTL * dst_rect = get_ptr( &args );
    RECTL * src_rect = get_ptr( &args );
    POINTL * mask_pt = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    void * brush = get_ptr( &args );
    DWORD rop4 = get_ulong( &args );
    return NtGdiEngStretchBltROP( dest, src, mask, clip, xlo, color_adj, brush_org, dst_rect, src_rect, mask_pt, mode, brush, rop4 );
}

NTSTATUS WINAPI wow64_NtGdiEngStrokeAndFillPath( UINT *args )
{
    void * surf = get_ptr( &args );
    void * path = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xfo = get_ptr( &args );
    void * brush_stroke = get_ptr( &args );
    void * line_attrs = get_ptr( &args );
    void * brush_fill = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    DWORD mix = get_ulong( &args );
    ULONG options = get_ulong( &args );
    return NtGdiEngStrokeAndFillPath( surf, path, clip, xfo, brush_stroke, line_attrs, brush_fill, brush_org, mix, options );
}

NTSTATUS WINAPI wow64_NtGdiEngStrokePath( UINT *args )
{
    void * surf = get_ptr( &args );
    void * path = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xfo = get_ptr( &args );
    void * brush = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    void * line_attrs = get_ptr( &args );
    DWORD mix = get_ulong( &args );
    return NtGdiEngStrokePath( surf, path, clip, xfo, brush, brush_org, line_attrs, mix );
}

NTSTATUS WINAPI wow64_NtGdiEngTextOut( UINT *args )
{
    void * surf = get_ptr( &args );
    void * strobj = get_ptr( &args );
    void * fontobj = get_ptr( &args );
    void * clip = get_ptr( &args );
    RECTL * extra = get_ptr( &args );
    RECTL * opaque = get_ptr( &args );
    void * fore_brush = get_ptr( &args );
    void * opaque_brush = get_ptr( &args );
    POINTL * brush_org = get_ptr( &args );
    DWORD mix = get_ulong( &args );
    return NtGdiEngTextOut( surf, strobj, fontobj, clip, extra, opaque, fore_brush, opaque_brush, brush_org, mix );
}

NTSTATUS WINAPI wow64_NtGdiEngTransparentBlt( UINT *args )
{
    void * dest = get_ptr( &args );
    void * src = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * xlo = get_ptr( &args );
    RECTL * dst_rect = get_ptr( &args );
    RECTL * src_rect = get_ptr( &args );
    ULONG trans_color = get_ulong( &args );
    ULONG reserved = get_ulong( &args );
    return NtGdiEngTransparentBlt( dest, src, clip, xlo, dst_rect, src_rect, trans_color, reserved );
}

NTSTATUS WINAPI wow64_NtGdiEngUnlockSurface( UINT *args )
{
    void * surf = get_ptr( &args );
    return NtGdiEngUnlockSurface( surf );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_cGetAllGlyphHandles( UINT *args )
{
    void * font_obj = get_ptr( &args );
    ULONG * glyphs = get_ptr( &args );
    return NtGdiFONTOBJ_cGetAllGlyphHandles( font_obj, glyphs );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_cGetGlyphs( UINT *args )
{
    void * font_obj = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    ULONG count = get_ulong( &args );
    ULONG * glyphs = get_ptr( &args );
    ULONG *data32 = get_ptr( &args );
    void *data = data32 ? ULongToPtr( *data32 ) : NULL;
    ULONG ret = NtGdiFONTOBJ_cGetGlyphs( font_obj, mode, count, glyphs, data32 ? &data : NULL );
    if (data32) *data32 = PtrToUlong( data );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_pQueryGlyphAttrs( UINT *args )
{
    void * font_obj = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    return PtrToUlong( NtGdiFONTOBJ_pQueryGlyphAttrs( font_obj, mode ) );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_pfdg( UINT *args )
{
    void * font_obj = get_ptr( &args );
    return PtrToUlong( NtGdiFONTOBJ_pfdg( font_obj ) );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_pifi( UINT *args )
{
    void * font_obj = get_ptr( &args );
    return PtrToUlong( NtGdiFONTOBJ_pifi( font_obj ) );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_pvTrueTypeFontFile( UINT *args )
{
    void * font_obj = get_ptr( &args );
    ULONG * size = get_ptr( &args );
    return PtrToUlong( NtGdiFONTOBJ_pvTrueTypeFontFile( font_obj, size ) );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_pxoGetXform( UINT *args )
{
    void * font_obj = get_ptr( &args );
    return PtrToUlong( NtGdiFONTOBJ_pxoGetXform( font_obj ) );
}

NTSTATUS WINAPI wow64_NtGdiFONTOBJ_vGetInfo( UINT *args )
{
    void * font_obj = get_ptr( &args );
    ULONG size = get_ulong( &args );
    void * info = get_ptr( &args );
    return NtGdiFONTOBJ_vGetInfo( font_obj, size, info );
}

NTSTATUS WINAPI wow64_NtGdiPATHOBJ_bEnum( UINT *args )
{
    void * path_obj = get_ptr( &args );
    void * data = get_ptr( &args );
    return NtGdiPATHOBJ_bEnum( path_obj, data );
}

NTSTATUS WINAPI wow64_NtGdiPATHOBJ_bEnumClipLines( UINT *args )
{
    void * path_obj = get_ptr( &args );
    ULONG size = get_ulong( &args );
    void * cl = get_ptr( &args );
    return NtGdiPATHOBJ_bEnumClipLines( path_obj, size, cl );
}

NTSTATUS WINAPI wow64_NtGdiPATHOBJ_vEnumStart( UINT *args )
{
    void * path_obj = get_ptr( &args );
    return NtGdiPATHOBJ_vEnumStart( path_obj );
}

NTSTATUS WINAPI wow64_NtGdiPATHOBJ_vEnumStartClipLines( UINT *args )
{
    void * path_obj = get_ptr( &args );
    void * clip = get_ptr( &args );
    void * surf = get_ptr( &args );
    void * line_attrs = get_ptr( &args );
    return NtGdiPATHOBJ_vEnumStartClipLines( path_obj, clip, surf, line_attrs );
}

NTSTATUS WINAPI wow64_NtGdiPATHOBJ_vGetBounds( UINT *args )
{
    void * path_obj = get_ptr( &args );
    void * rect = get_ptr( &args );
    return NtGdiPATHOBJ_vGetBounds( path_obj, rect );
}

NTSTATUS WINAPI wow64_NtGdiSTROBJ_bEnum( UINT *args )
{
    void * str_obj = get_ptr( &args );
    ULONG * count = get_ptr( &args );
    ULONG *pos32 = get_ptr( &args );
    void *pos = pos32 ? ULongToPtr( *pos32 ) : NULL;
    BOOL ret = NtGdiSTROBJ_bEnum( str_obj, count, pos32 ? &pos : NULL );
    if (pos32) *pos32 = PtrToUlong( pos );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiSTROBJ_bEnumPositionsOnly( UINT *args )
{
    void * str_obj = get_ptr( &args );
    ULONG * count = get_ptr( &args );
    ULONG *pos32 = get_ptr( &args );
    void *pos = pos32 ? ULongToPtr( *pos32 ) : NULL;
    BOOL ret = NtGdiSTROBJ_bEnumPositionsOnly( str_obj, count, pos32 ? &pos : NULL );
    if (pos32) *pos32 = PtrToUlong( pos );
    return ret;
}

NTSTATUS WINAPI wow64_NtGdiSTROBJ_bGetAdvanceWidths( UINT *args )
{
    void * str_obj = get_ptr( &args );
    ULONG first = get_ulong( &args );
    ULONG count = get_ulong( &args );
    void * widths = get_ptr( &args );
    return NtGdiSTROBJ_bGetAdvanceWidths( str_obj, first, count, widths );
}

NTSTATUS WINAPI wow64_NtGdiSTROBJ_dwGetCodePage( UINT *args )
{
    void * str_obj = get_ptr( &args );
    return NtGdiSTROBJ_dwGetCodePage( str_obj );
}

NTSTATUS WINAPI wow64_NtGdiSTROBJ_vEnumStart( UINT *args )
{
    void * str_obj = get_ptr( &args );
    return NtGdiSTROBJ_vEnumStart( str_obj );
}

NTSTATUS WINAPI wow64_NtGdiXFORMOBJ_bApplyXform( UINT *args )
{
    void * xfo = get_ptr( &args );
    ULONG mode = get_ulong( &args );
    ULONG count = get_ulong( &args );
    void * in_pts = get_ptr( &args );
    void * out_pts = get_ptr( &args );
    return NtGdiXFORMOBJ_bApplyXform( xfo, mode, count, in_pts, out_pts );
}

NTSTATUS WINAPI wow64_NtGdiXFORMOBJ_iGetXform( UINT *args )
{
    void * xfo = get_ptr( &args );
    void * xform = get_ptr( &args );
    return NtGdiXFORMOBJ_iGetXform( xfo, xform );
}

NTSTATUS WINAPI wow64_NtGdiXLATEOBJ_cGetPalette( UINT *args )
{
    void * xlo = get_ptr( &args );
    ULONG pal = get_ulong( &args );
    ULONG count = get_ulong( &args );
    ULONG * out_pal = get_ptr( &args );
    return NtGdiXLATEOBJ_cGetPalette( xlo, pal, count, out_pal );
}

NTSTATUS WINAPI wow64_NtGdiXLATEOBJ_hGetColorTransform( UINT *args )
{
    void * xlo = get_ptr( &args );
    return HandleToUlong( NtGdiXLATEOBJ_hGetColorTransform( xlo ) );
}

NTSTATUS WINAPI wow64_NtGdiXLATEOBJ_iXlate( UINT *args )
{
    void * xlo = get_ptr( &args );
    ULONG color = get_ulong( &args );
    return NtGdiXLATEOBJ_iXlate( xlo, color );
}
