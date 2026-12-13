/*
 * DirectX Transitions
 *
 * Copyright 2021 Alex Henrie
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

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dxtrans);

HRESULT WINAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void **out)
{
    FIXME("(%s, %s, %p) stub!\n", debugstr_guid(clsid), debugstr_guid(riid), out);
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllEnumClassObjects(int index, CLSID *clsid, void **cf)
{
    TRACE("(%d, %p, %p)\n", index, clsid, cf);
    if (cf) *cf = NULL;
    return S_FALSE;
}

static inline DWORD dx_pm_over(DWORD dst, DWORD src)
{
    unsigned int sa = (src >> 24) & 0xff;
    unsigned int inv;
    unsigned int a, r, g, b;

    if (sa == 0) return dst;
    if (sa == 255) return src;
    inv = 255 - sa;
    a = sa + ((((dst >> 24) & 0xff) * inv + 127) / 255);
    r = ((src >> 16) & 0xff) + ((((dst >> 16) & 0xff) * inv + 127) / 255);
    g = ((src >> 8) & 0xff) + ((((dst >> 8) & 0xff) * inv + 127) / 255);
    b = (src & 0xff) + (((dst & 0xff) * inv + 127) / 255);
    if (a > 255) a = 255;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

void WINAPI dx_const_over_array(DWORD *dst, const DWORD *src, ULONG count)
{
    ULONG i;
    DWORD s;

    if (!dst || !src || !count) return;
    s = *src;
    for (i = 0; i < count; i++)
        dst[i] = dx_pm_over(dst[i], s);
}

void WINAPI dx_const_under_array(DWORD *dst, const DWORD *src, ULONG count)
{
    ULONG i;
    DWORD s;

    if (!dst || !src || !count) return;
    s = *src;
    for (i = 0; i < count; i++)
        dst[i] = dx_pm_over(s, dst[i]);
}

void WINAPI dx_over_array(DWORD *dst, const DWORD *src, ULONG count)
{
    ULONG i;

    if (!dst || !src || !count) return;
    for (i = 0; i < count; i++)
        dst[i] = dx_pm_over(dst[i], src[i]);
}

void WINAPI dx_dither_array(const void *desc)
{
    FIXME("(%p) stub!\n", desc);
}

void WINAPI dx_linear_interpolate_array(const DWORD *src, void *info, DWORD *dst, ULONG count)
{
    FIXME("(%p, %p, %p, %lu) stub!\n", src, info, dst, count);
}
