/*
 * Copyright 2025 Louis Lenders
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
#include <string.h>
#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(magnification);

typedef struct tagMAGTRANSFORM
{
    float v[3][3];
} MAGTRANSFORM, *PMAGTRANSFORM;

typedef struct tagMAGCOLOREFFECT
{
    float transform[5][5];
} MAGCOLOREFFECT, *PMAGCOLOREFFECT;

static float g_fs_mag_level = 1.0f;
static int g_fs_x_offset = 0;
static int g_fs_y_offset = 0;
static BOOL g_input_transform_enabled = FALSE;
static RECT g_input_src = { 0, 0, 0, 0 };
static RECT g_input_dst = { 0, 0, 0, 0 };
static MAGCOLOREFFECT g_fs_color_effect =
{{
    { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 1.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f },
}};

BOOL WINAPI MagUninitialize(void)
{
    FIXME("stub!\n");
    return TRUE;
}

BOOL WINAPI MagInitialize(void)
{
    FIXME("stub!\n");
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI MagSetFullscreenUseBitmapSmoothing(BOOL use_smoothing)
{
    TRACE("(%d)\n", use_smoothing);
    return TRUE;
}

BOOL WINAPI MagSetLensUseBitmapSmoothing(HWND hwnd, BOOL use_smoothing)
{
    FIXME("(%p, %d): stub\n", hwnd, use_smoothing);
    if (!hwnd) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    return TRUE;
}

BOOL WINAPI MagGetColorEffect(HWND hwnd, PMAGCOLOREFFECT effect)
{
    FIXME("(%p, %p): stub\n", hwnd, effect);
    if (!hwnd || !effect) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *effect = g_fs_color_effect;
    return TRUE;
}

BOOL WINAPI MagSetColorEffect(HWND hwnd, PMAGCOLOREFFECT effect)
{
    FIXME("(%p, %p): stub\n", hwnd, effect);
    if (!hwnd) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    return TRUE;
}

BOOL WINAPI MagGetFullscreenColorEffect(PMAGCOLOREFFECT effect)
{
    TRACE("(%p)\n", effect);
    if (!effect) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *effect = g_fs_color_effect;
    return TRUE;
}

BOOL WINAPI MagSetFullscreenColorEffect(PMAGCOLOREFFECT effect)
{
    TRACE("(%p)\n", effect);
    if (!effect) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    g_fs_color_effect = *effect;
    return TRUE;
}

BOOL WINAPI MagGetFullscreenTransform(float *mag_level, int *x_offset, int *y_offset)
{
    TRACE("(%p, %p, %p)\n", mag_level, x_offset, y_offset);
    if (!mag_level || !x_offset || !y_offset) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *mag_level = g_fs_mag_level;
    *x_offset = g_fs_x_offset;
    *y_offset = g_fs_y_offset;
    return TRUE;
}

BOOL WINAPI MagSetFullscreenTransform(float mag_level, int x_offset, int y_offset)
{
    TRACE("(%f, %d, %d)\n", mag_level, x_offset, y_offset);
    if (mag_level < 1.0f || mag_level > 4096.0f) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    g_fs_mag_level = mag_level;
    g_fs_x_offset = x_offset;
    g_fs_y_offset = y_offset;
    return TRUE;
}

void * WINAPI MagGetImageScalingCallback(HWND hwnd)
{
    FIXME("(%p): stub\n", hwnd);
    return NULL;
}

BOOL WINAPI MagSetImageScalingCallback(HWND hwnd, void *callback)
{
    FIXME("(%p, %p): stub\n", hwnd, callback);
    if (!hwnd) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    return TRUE;
}

BOOL WINAPI MagGetInputTransform(BOOL *enabled, LPRECT source, LPRECT dest)
{
    TRACE("(%p, %p, %p)\n", enabled, source, dest);
    if (!enabled || !source || !dest) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    *enabled = g_input_transform_enabled;
    *source = g_input_src;
    *dest = g_input_dst;
    return TRUE;
}

BOOL WINAPI MagSetInputTransform(BOOL enabled, const RECT *source, const RECT *dest)
{
    TRACE("(%d, %p, %p)\n", enabled, source, dest);
    if (enabled && (!source || !dest)) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    g_input_transform_enabled = !!enabled;
    if (source) g_input_src = *source;
    if (dest) g_input_dst = *dest;
    return TRUE;
}

int WINAPI MagGetWindowFilterList(HWND hwnd, DWORD *filter_mode, int count, HWND *hwnd_list)
{
    FIXME("(%p, %p, %d, %p): stub\n", hwnd, filter_mode, count, hwnd_list);
    if (filter_mode) *filter_mode = 0;
    return 0;
}

BOOL WINAPI MagSetWindowFilterList(HWND hwnd, DWORD filter_mode, int count, HWND *hwnd_list)
{
    FIXME("(%p, %lu, %d, %p): stub\n", hwnd, filter_mode, count, hwnd_list);
    if (!hwnd) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    return TRUE;
}

BOOL WINAPI MagGetWindowSource(HWND hwnd, RECT *rect)
{
    FIXME("(%p, %p): stub\n", hwnd, rect);
    if (!hwnd || !rect) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(rect, 0, sizeof(*rect));
    return TRUE;
}

BOOL WINAPI MagSetWindowSource(HWND hwnd, RECT rect)
{
    FIXME("(%p, %s): stub\n", hwnd, wine_dbgstr_rect(&rect));
    if (!hwnd) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    return TRUE;
}

BOOL WINAPI MagGetWindowTransform(HWND hwnd, PMAGTRANSFORM matrix)
{
    FIXME("(%p, %p): stub\n", hwnd, matrix);
    if (!hwnd || !matrix) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    memset(matrix, 0, sizeof(*matrix));
    matrix->v[0][0] = 1.0f;
    matrix->v[1][1] = 1.0f;
    matrix->v[2][2] = 1.0f;
    return TRUE;
}

BOOL WINAPI MagSetWindowTransform(HWND hwnd, PMAGTRANSFORM matrix)
{
    FIXME("(%p, %p): stub\n", hwnd, matrix);
    if (!hwnd || !matrix) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    return TRUE;
}

BOOL WINAPI MagShowSystemCursor(BOOL show_cursor)
{
    FIXME("(%d): stub\n", show_cursor);
    return TRUE;
}
