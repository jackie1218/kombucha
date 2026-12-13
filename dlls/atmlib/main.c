/*
 * Adobe Type Manager (ATM) font driver interface
 *
 * Copyright 2018 Louis Lenders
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

#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(atmlib);

#define ATM_NOERR         0
#define ATM_NOTSUPPORTED (-5)
#define ATM_NOTRUNNING   (-6)
#define ATM_INVALIDARG   (-102)

BOOL WINAPI ATMProperlyLoaded(void)
{
    TRACE("()\n");
    return FALSE;
}

int WINAPI ATMFinish(void)
{
    TRACE("()\n");
    return ATM_NOTRUNNING;
}

int WINAPI ATMBeginFontChange(void)
{
    TRACE("()\n");
    return ATM_NOTRUNNING;
}

int WINAPI ATMEndFontChange(void)
{
    TRACE("()\n");
    return ATM_NOTRUNNING;
}

int WINAPI ATMForceFontChange(void)
{
    TRACE("()\n");
    return ATM_NOTRUNNING;
}

int WINAPI ATMClient(DWORD flags)
{
    TRACE("(%#lx)\n", flags);
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMAddFontA(const char *menu_name, WORD style, const char *metrics_file, const char *font_file)
{
    TRACE("(%s, %#x, %s, %s)\n", debugstr_a(menu_name), style, debugstr_a(metrics_file), debugstr_a(font_file));
    if (!menu_name || !font_file) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMAddFontW(const WCHAR *menu_name, WORD style, const WCHAR *metrics_file, const WCHAR *font_file)
{
    TRACE("(%s, %#x, %s, %s)\n", debugstr_w(menu_name), style, debugstr_w(metrics_file), debugstr_w(font_file));
    if (!menu_name || !font_file) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMAddFontExA(const char *menu_name, WORD style, const char *metrics_file, const char *font_file, DWORD flags)
{
    TRACE("(%s, %#x, %s, %s, %#lx)\n", debugstr_a(menu_name), style, debugstr_a(metrics_file), debugstr_a(font_file), flags);
    if (!menu_name || !font_file) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMAddFontExW(const WCHAR *menu_name, WORD style, const WCHAR *metrics_file, const WCHAR *font_file, DWORD flags)
{
    TRACE("(%s, %#x, %s, %s, %#lx)\n", debugstr_w(menu_name), style, debugstr_w(metrics_file), debugstr_w(font_file), flags);
    if (!menu_name || !font_file) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMRemoveFontA(const char *menu_name, WORD style)
{
    TRACE("(%s, %#x)\n", debugstr_a(menu_name), style);
    if (!menu_name) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMRemoveFontW(const WCHAR *menu_name, WORD style)
{
    TRACE("(%s, %#x)\n", debugstr_w(menu_name), style);
    if (!menu_name) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMFontStatusA(const char *menu_name, WORD style, const char *metrics_file, const char *font_file)
{
    TRACE("(%s, %#x, %s, %s)\n", debugstr_a(menu_name), style, debugstr_a(metrics_file), debugstr_a(font_file));
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMFontStatusW(const WCHAR *menu_name, WORD style, const WCHAR *metrics_file, const WCHAR *font_file)
{
    TRACE("(%s, %#x, %s, %s)\n", debugstr_w(menu_name), style, debugstr_w(metrics_file), debugstr_w(font_file));
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMGetFontInfoA(const char *menu_name, WORD style, void *info, void *reserved1, void *reserved2)
{
    TRACE("(%s, %#x, %p, %p, %p)\n", debugstr_a(menu_name), style, info, reserved1, reserved2);
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMGetFontInfoW(const WCHAR *menu_name, WORD style, void *info, void *reserved1, void *reserved2)
{
    TRACE("(%s, %#x, %p, %p, %p)\n", debugstr_w(menu_name), style, info, reserved1, reserved2);
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMGetFontPathsA(const char *menu_name, void *paths)
{
    TRACE("(%s, %p)\n", debugstr_a(menu_name), paths);
    if (!menu_name || !paths) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetFontPathsW(const WCHAR *menu_name, void *paths)
{
    TRACE("(%s, %p)\n", debugstr_w(menu_name), paths);
    if (!menu_name || !paths) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetFontBBox(HDC hdc, RECT *bbox)
{
    TRACE("(%p, %p)\n", hdc, bbox);
    if (!hdc || !bbox) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetMenuNameA(HDC hdc, char *menu_name)
{
    TRACE("(%p, %p)\n", hdc, menu_name);
    if (!hdc || !menu_name) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetMenuNameW(HDC hdc, WCHAR *menu_name)
{
    TRACE("(%p, %p)\n", hdc, menu_name);
    if (!hdc || !menu_name) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetPostScriptNameA(HDC hdc, char *ps_name)
{
    TRACE("(%p, %p)\n", hdc, ps_name);
    if (!hdc || !ps_name) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetPostScriptNameW(HDC hdc, WCHAR *ps_name)
{
    TRACE("(%p, %p)\n", hdc, ps_name);
    if (!hdc || !ps_name) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetNtmFieldsA(HDC hdc, void *ntm_fields, void *reserved)
{
    TRACE("(%p, %p, %p)\n", hdc, ntm_fields, reserved);
    if (!hdc || !ntm_fields) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetNtmFieldsW(HDC hdc, void *ntm_fields, void *reserved)
{
    TRACE("(%p, %p, %p)\n", hdc, ntm_fields, reserved);
    if (!hdc || !ntm_fields) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetOutlineA(HDC hdc, WORD glyph, void *matrix, void *moveto, void *lineto, void *curveto, void *closepath, void *user_data)
{
    TRACE("(%p, %#x, %p, %p, %p, %p, %p, %p)\n", hdc, glyph, matrix, moveto, lineto, curveto, closepath, user_data);
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetOutlineW(HDC hdc, WORD glyph, void *matrix, void *moveto, void *lineto, void *curveto, void *closepath, void *user_data)
{
    TRACE("(%p, %#x, %p, %p, %p, %p, %p, %p)\n", hdc, glyph, matrix, moveto, lineto, curveto, closepath, user_data);
    return ATM_NOTRUNNING;
}

int WINAPI ATMEnumFontsA(void *callback, void *user_data)
{
    TRACE("(%p, %p)\n", callback, user_data);
    return ATM_NOTRUNNING;
}

int WINAPI ATMEnumFontsW(void *callback, void *user_data)
{
    TRACE("(%p, %p)\n", callback, user_data);
    return ATM_NOTRUNNING;
}

int WINAPI ATMEnumMMFontsA(void *callback, void *user_data, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", callback, user_data, flags);
    return ATM_NOTRUNNING;
}

int WINAPI ATMEnumMMFontsW(void *callback, void *user_data, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", callback, user_data, flags);
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetGlyphListA(HDC hdc, void *callback, void *user_data)
{
    TRACE("(%p, %p, %p)\n", hdc, callback, user_data);
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetGlyphListW(HDC hdc, void *callback, void *user_data)
{
    TRACE("(%p, %p, %p)\n", hdc, callback, user_data);
    return ATM_NOTRUNNING;
}

BOOL WINAPI ATMFontAvailableA(const char *facename, int weight, BYTE italic, BYTE underline, BYTE strikeout, int *result)
{
    TRACE("(%s, %d, %u, %u, %u, %p)\n", debugstr_a(facename), weight, italic, underline, strikeout, result);
    if (result) *result = 0;
    return FALSE;
}

BOOL WINAPI ATMFontAvailableW(const WCHAR *facename, int weight, BYTE italic, BYTE underline, BYTE strikeout, int *result)
{
    TRACE("(%s, %d, %u, %u, %u, %p)\n", debugstr_w(facename), weight, italic, underline, strikeout, result);
    if (result) *result = 0;
    return FALSE;
}

BOOL WINAPI ATMFontSelected(HDC hdc)
{
    TRACE("(%p)\n", hdc);
    return FALSE;
}

WORD WINAPI ATMGetVersion(void)
{
    TRACE("()\n");
    return 0;
}

BOOL WINAPI ATMGetVersionExA(void *ver_info)
{
    TRACE("(%p)\n", ver_info);
    return FALSE;
}

BOOL WINAPI ATMGetVersionExW(void *ver_info)
{
    TRACE("(%p)\n", ver_info);
    return FALSE;
}

int WINAPI ATMGetBuildStrA(char *buf, int len)
{
    TRACE("(%p, %d)\n", buf, len);
    if (buf && len > 0) buf[0] = 0;
    return ATM_NOTRUNNING;
}

int WINAPI ATMGetBuildStr(char *buf)
{
    TRACE("(%p)\n", buf);
    return ATMGetBuildStrA(buf, 128);
}

int WINAPI ATMGetBuildStrW(WCHAR *buf, int len)
{
    TRACE("(%p, %d)\n", buf, len);
    if (buf && len > 0) buf[0] = 0;
    return ATM_NOTRUNNING;
}

int WINAPI ATMInstallSubstFontA(const char *font_name, const char *subst_name)
{
    TRACE("(%s, %s)\n", debugstr_a(font_name), debugstr_a(subst_name));
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMInstallSubstFontW(const WCHAR *font_name, const WCHAR *subst_name)
{
    TRACE("(%s, %s)\n", debugstr_w(font_name), debugstr_w(subst_name));
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMRemoveSubstFontA(const char *font_name)
{
    TRACE("(%s)\n", debugstr_a(font_name));
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMRemoveSubstFontW(const WCHAR *font_name)
{
    TRACE("(%s)\n", debugstr_w(font_name));
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMMakePFMA(const char *afm_file, const char *pfb_file, const char *pfm_file, const char *reserved)
{
    TRACE("(%s, %s, %s, %s)\n", debugstr_a(afm_file), debugstr_a(pfb_file), debugstr_a(pfm_file), debugstr_a(reserved));
    if (!afm_file || !pfb_file || !pfm_file) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMMakePFMW(const WCHAR *afm_file, const WCHAR *pfb_file, const WCHAR *pfm_file, const WCHAR *reserved)
{
    TRACE("(%s, %s, %s, %s)\n", debugstr_w(afm_file), debugstr_w(pfb_file), debugstr_w(pfm_file), debugstr_w(reserved));
    if (!afm_file || !pfb_file || !pfm_file) return ATM_INVALIDARG;
    return ATM_NOTRUNNING;
}

int WINAPI ATMMakePSSA(const char *pfb_file, const char *pfm_file, const char *pss_file, DWORD flags)
{
    TRACE("(%s, %s, %s, %#lx)\n", debugstr_a(pfb_file), debugstr_a(pfm_file), debugstr_a(pss_file), flags);
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMMakePSSW(const WCHAR *pfb_file, const WCHAR *pfm_file, const WCHAR *pss_file, DWORD flags)
{
    TRACE("(%s, %s, %s, %#lx)\n", debugstr_w(pfb_file), debugstr_w(pfm_file), debugstr_w(pss_file), flags);
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMSelectEncoding(HDC hdc, DWORD encoding)
{
    TRACE("(%p, %#lx)\n", hdc, encoding);
    return ATM_NOTSUPPORTED;
}

int WINAPI ATMSelectObject(HDC hdc, void *obj, DWORD flags, void *reserved)
{
    TRACE("(%p, %p, %#lx, %p)\n", hdc, obj, flags, reserved);
    return ATM_NOTSUPPORTED;
}

WORD WINAPI ATMSetFlags(WORD mask, WORD flags)
{
    TRACE("(%#x, %#x)\n", mask, flags);
    return 0;
}

BOOL WINAPI ATMBBoxBaseXYShowTextA(HDC hdc, int x, int y, int flags, const char *str, int count,
        void *widths, int extra, int break_extra, RECT *bbox, int reserved1, int reserved2)
{
    TRACE("(%p, %d, %d, %#x, %s, %d, %p, %d, %d, %p, %d, %d)\n",
            hdc, x, y, flags, debugstr_an(str, count), count, widths, extra, break_extra, bbox, reserved1, reserved2);
    return FALSE;
}

BOOL WINAPI ATMBBoxBaseXYShowTextW(HDC hdc, int x, int y, int flags, const WCHAR *str, int count,
        void *widths, int extra, int break_extra, RECT *bbox, int reserved1, int reserved2)
{
    TRACE("(%p, %d, %d, %#x, %s, %d, %p, %d, %d, %p, %d, %d)\n",
            hdc, x, y, flags, debugstr_wn(str, count), count, widths, extra, break_extra, bbox, reserved1, reserved2);
    return FALSE;
}

BOOL WINAPI ATMXYShowTextA(HDC hdc, int x, int y, const char *str, int count,
        void *widths, int extra, int break_extra, int flags)
{
    TRACE("(%p, %d, %d, %s, %d, %p, %d, %d, %#x)\n",
            hdc, x, y, debugstr_an(str, count), count, widths, extra, break_extra, flags);
    return FALSE;
}

BOOL WINAPI ATMXYShowTextW(HDC hdc, int x, int y, const WCHAR *str, int count,
        void *widths, int extra, int break_extra, int flags)
{
    TRACE("(%p, %d, %d, %s, %d, %p, %d, %d, %#x)\n",
            hdc, x, y, debugstr_wn(str, count), count, widths, extra, break_extra, flags);
    return FALSE;
}
