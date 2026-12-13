/*
 * Desktop Window Manager API (dwmapi.dll)
 *
 * Copyright 2007 Andras Kovacs
 * Copyright 2026 Kombucha Contributors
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
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "winternl.h"
#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "winreg.h"
#include "dwmapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dwmapi);

typedef struct _DWM_COLORIZATION_PARAMS
{
    DWORD clrColor;
    DWORD clrAfterGlow;
    DWORD nIntensity;
    DWORD clrAfterGlowBalance;
    DWORD clrBlurBalance;
    DWORD clrGlassReflectionIntensity;
    BOOL  fOpaque;
} DWM_COLORIZATION_PARAMS;

struct dwm_window_attrs
{
    DWORD nc_rendering_policy;
    BOOL  transitions_force_disabled;
    BOOL  allow_ncpaint;
    BOOL  nonclient_rtl_layout;
    BOOL  force_iconic_representation;
    BOOL  has_iconic_bitmap;
    BOOL  disallow_peek;
    BOOL  excluded_from_peek;
    BOOL  cloak;
    BOOL  freeze_representation;
    BOOL  passive_update_mode;
    BOOL  use_hostbackdropbrush;
    BOOL  immersive_dark_mode;
    DWORD corner_preference;
    DWORD border_color;
    DWORD caption_color;
    DWORD text_color;
    DWORD systembackdrop_type;
    BOOL  redirection_bitmap_alpha;
    BOOL  attr40_flag;
    MARGINS extended_margins;
    BOOL  blur_enabled;
};

struct dwm_window_entry
{
    HWND hwnd;
    struct dwm_window_attrs attrs;
};

struct dwm_thumbnail_entry
{
    HTHUMBNAIL id;
    HWND dest;
    HWND src;
    DWM_THUMBNAIL_PROPERTIES props;
};

static CRITICAL_SECTION dwm_cs;
static CRITICAL_SECTION_DEBUG dwm_cs_debug =
{
    0, 0, &dwm_cs,
    { &dwm_cs_debug.ProcessLocksList, &dwm_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": dwm_cs") }
};
static CRITICAL_SECTION dwm_cs = { &dwm_cs_debug, -1, 0, 0, 0, 0 };

static struct dwm_window_entry *win_entries;
static SIZE_T win_entry_count;
static SIZE_T win_entry_cap;

static struct dwm_thumbnail_entry *thumb_entries;
static SIZE_T thumb_entry_count;
static SIZE_T thumb_entry_cap;
static ULONG_PTR next_thumb_id = 1;

static const WCHAR dwm_prop_markerW[] = L"__wine_dwm_attrs__";
static const WCHAR dwm_reg_keyW[] = L"Software\\Microsoft\\Windows\\DWM";

static void init_default_window_attrs(struct dwm_window_attrs *attrs)
{
    memset(attrs, 0, sizeof(*attrs));
    attrs->nc_rendering_policy = DWMNCRP_USEWINDOWSTYLE;
    attrs->corner_preference = DWMWCP_DEFAULT;
    attrs->border_color = DWMWA_COLOR_DEFAULT;
    attrs->caption_color = DWMWA_COLOR_DEFAULT;
    attrs->text_color = DWMWA_COLOR_DEFAULT;
    attrs->systembackdrop_type = DWMSBT_AUTO;
}

static BOOL is_same_process_window(HWND hwnd)
{
    DWORD pid = 0;
    return GetWindowThreadProcessId(hwnd, &pid) && pid == GetCurrentProcessId();
}

static BOOL is_top_level_window(HWND hwnd)
{
    if (!IsWindow(hwnd))
        return FALSE;
    if (GetWindowLongW(hwnd, GWL_STYLE) & WS_CHILD)
        return FALSE;
    return GetAncestor(hwnd, GA_ROOT) == hwnd;
}

static void prune_dead_windows_locked(void)
{
    SIZE_T i = 0;
    while (i < win_entry_count)
    {
        if (!IsWindow(win_entries[i].hwnd))
        {
            win_entries[i] = win_entries[--win_entry_count];
        }
        else
        {
            i++;
        }
    }
}

static struct dwm_window_entry *find_window_entry_locked(HWND hwnd, BOOL create)
{
    BOOL same_proc = is_same_process_window(hwnd);
    BOOL has_marker = same_proc ? (GetPropW(hwnd, dwm_prop_markerW) != NULL) : TRUE;
    SIZE_T i;

    prune_dead_windows_locked();

    for (i = 0; i < win_entry_count; i++)
    {
        if (win_entries[i].hwnd == hwnd)
        {
            /* Detect recycled HWND after DestroyWindow */
            if (same_proc && !has_marker)
            {
                if (!create)
                {
                    win_entries[i] = win_entries[--win_entry_count];
                    return NULL;
                }
                init_default_window_attrs(&win_entries[i].attrs);
                SetPropW(hwnd, dwm_prop_markerW, (HANDLE)1);
            }
            return &win_entries[i];
        }
    }

    if (!create)
        return NULL;

    if (win_entry_count >= win_entry_cap)
    {
        SIZE_T max_cap = SIZE_MAX / sizeof(*win_entries);
        SIZE_T new_cap;
        struct dwm_window_entry *new_arr;

        if (win_entry_cap >= max_cap)
            return NULL;
        new_cap = win_entry_cap ? ((win_entry_cap > max_cap / 2) ? max_cap : win_entry_cap * 2) : 16;
        if (win_entries)
            new_arr = HeapReAlloc(GetProcessHeap(), 0, win_entries, new_cap * sizeof(*new_arr));
        else
            new_arr = HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(*new_arr));
        if (!new_arr)
            return NULL;
        win_entries = new_arr;
        win_entry_cap = new_cap;
    }

    win_entries[win_entry_count].hwnd = hwnd;
    init_default_window_attrs(&win_entries[win_entry_count].attrs);
    if (same_proc)
        SetPropW(hwnd, dwm_prop_markerW, (HANDLE)1);
    return &win_entries[win_entry_count++];
}

static BOOL get_window_attrs_copy(HWND hwnd, struct dwm_window_attrs *out)
{
    struct dwm_window_entry *e;

    EnterCriticalSection(&dwm_cs);
    e = find_window_entry_locked(hwnd, FALSE);
    if (e)
        *out = e->attrs;
    else
        init_default_window_attrs(out);
    LeaveCriticalSection(&dwm_cs);
    return e != NULL;
}

static BOOL is_window_cloaked_directly(HWND hwnd)
{
    struct dwm_window_attrs attrs;
    if (!IsWindow(hwnd))
        return FALSE;
    get_window_attrs_copy(hwnd, &attrs);
    return attrs.cloak;
}

static BYTE clamp_u8(double v)
{
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (BYTE)v;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hinst);
    }
    else if (reason == DLL_PROCESS_DETACH && !reserved)
    {
        EnterCriticalSection(&dwm_cs);
        HeapFree(GetProcessHeap(), 0, win_entries);
        win_entries = NULL;
        win_entry_count = win_entry_cap = 0;
        HeapFree(GetProcessHeap(), 0, thumb_entries);
        thumb_entries = NULL;
        thumb_entry_count = thumb_entry_cap = 0;
        LeaveCriticalSection(&dwm_cs);
    }
    return TRUE;
}

/**********************************************************************
 *           DwmIsCompositionEnabled         (DWMAPI.@)
 */
HRESULT WINAPI DwmIsCompositionEnabled(BOOL *enabled)
{
    RTL_OSVERSIONINFOEXW version;

    TRACE("%p\n", enabled);

    if (!enabled)
        return E_INVALIDARG;

    *enabled = FALSE;
    version.dwOSVersionInfoSize = sizeof(version);
    if (!RtlGetVersion(&version))
        *enabled = (version.dwMajorVersion > 6 || (version.dwMajorVersion == 6 && version.dwMinorVersion >= 3));

    return S_OK;
}

/**********************************************************************
 *           DwmpDxgiIsThreadDesktopComposited  (DWMAPI.128)
 */
HRESULT WINAPI DwmpDxgiIsThreadDesktopComposited(BOOL *pfEnabled)
{
    TRACE("(%p)\n", pfEnabled);
    if (!pfEnabled)
        return E_INVALIDARG;
    return DwmIsCompositionEnabled(pfEnabled);
}

/**********************************************************************
 *           DwmEnableComposition         (DWMAPI.102)
 */
HRESULT WINAPI DwmEnableComposition(UINT uCompositionAction)
{
    FIXME("(%d) stub\n", uCompositionAction);

    return S_OK;
}

/**********************************************************************
 *           DwmExtendFrameIntoClientArea    (DWMAPI.@)
 */
HRESULT WINAPI DwmExtendFrameIntoClientArea(HWND hwnd, const MARGINS *margins)
{
    struct dwm_window_entry *e;

    TRACE("(%p, %p)\n", hwnd, margins);

    if (!margins || !is_top_level_window(hwnd))
        return E_INVALIDARG;

    EnterCriticalSection(&dwm_cs);
    e = find_window_entry_locked(hwnd, TRUE);
    if (e)
        e->attrs.extended_margins = *margins;
    LeaveCriticalSection(&dwm_cs);

    return e ? S_OK : E_OUTOFMEMORY;
}

static BOOL read_reg_dword(HKEY hkey, const WCHAR *name, DWORD *out)
{
    DWORD type = 0, size = sizeof(DWORD), val = 0;
    if (RegQueryValueExW(hkey, name, NULL, &type, (BYTE *)&val, &size) == ERROR_SUCCESS &&
        type == REG_DWORD && size == sizeof(DWORD))
    {
        *out = val;
        return TRUE;
    }
    return FALSE;
}

/**********************************************************************
 *           DwmpGetColorizationParameters      (DWMAPI.127)
 */
HRESULT WINAPI DwmpGetColorizationParameters(DWM_COLORIZATION_PARAMS *params)
{
    HKEY hkey = NULL;
    DWORD val;

    TRACE("(%p)\n", params);

    if (!params)
        return E_INVALIDARG;

    params->clrColor = 0xC40078D7;
    params->clrAfterGlow = 0xC40078D7;
    params->nIntensity = 27;
    params->clrAfterGlowBalance = 0;
    params->clrBlurBalance = 73;
    params->clrGlassReflectionIntensity = 1;
    params->fOpaque = 0;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, dwm_reg_keyW, 0, KEY_QUERY_VALUE, &hkey) == ERROR_SUCCESS)
    {
        if (read_reg_dword(hkey, L"ColorizationColor", &val))
        {
            params->clrColor = val;
            params->clrAfterGlow = val;
        }
        if (read_reg_dword(hkey, L"ColorizationAfterglow", &val))
            params->clrAfterGlow = val;
        if (read_reg_dword(hkey, L"ColorizationColorBalance", &val))
            params->nIntensity = (val <= 100) ? val : 27;
        if (read_reg_dword(hkey, L"ColorizationAfterglowBalance", &val))
            params->clrAfterGlowBalance = (val <= 100) ? val : 0;
        if (read_reg_dword(hkey, L"ColorizationBlurBalance", &val))
            params->clrBlurBalance = (val <= 100) ? val : 73;
        if (read_reg_dword(hkey, L"EnableWindowColorization", &val))
            params->clrGlassReflectionIntensity = (val != 0) ? 1 : 0;
        if (read_reg_dword(hkey, L"ColorizationGlassAttribute", &val))
            params->fOpaque = (BOOL)val;
        RegCloseKey(hkey);
    }

    return S_OK;
}

/**********************************************************************
 *           DwmpSetColorizationParameters      (DWMAPI.131)
 */
HRESULT WINAPI DwmpSetColorizationParameters(const DWM_COLORIZATION_PARAMS *params, BOOL unknown)
{
    HKEY hkey = NULL;
    LSTATUS st;
    DWORD val;

    TRACE("(%p, %d)\n", params, unknown);

    if (!params)
        return E_INVALIDARG;

    st = RegCreateKeyExW(HKEY_CURRENT_USER, dwm_reg_keyW, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
    if (st != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(st);

    if ((st = RegSetValueExW(hkey, L"ColorizationColor", 0, REG_DWORD, (const BYTE *)&params->clrColor, sizeof(DWORD))) != ERROR_SUCCESS ||
        (st = RegSetValueExW(hkey, L"ColorizationAfterglow", 0, REG_DWORD, (const BYTE *)&params->clrAfterGlow, sizeof(DWORD))) != ERROR_SUCCESS ||
        (st = RegSetValueExW(hkey, L"ColorizationColorBalance", 0, REG_DWORD, (const BYTE *)&params->nIntensity, sizeof(DWORD))) != ERROR_SUCCESS ||
        (st = RegSetValueExW(hkey, L"ColorizationAfterglowBalance", 0, REG_DWORD, (const BYTE *)&params->clrAfterGlowBalance, sizeof(DWORD))) != ERROR_SUCCESS ||
        (st = RegSetValueExW(hkey, L"ColorizationBlurBalance", 0, REG_DWORD, (const BYTE *)&params->clrBlurBalance, sizeof(DWORD))) != ERROR_SUCCESS)
    {
        RegCloseKey(hkey);
        return HRESULT_FROM_WIN32(st);
    }

    val = params->clrGlassReflectionIntensity ? 1 : 0;
    if ((st = RegSetValueExW(hkey, L"EnableWindowColorization", 0, REG_DWORD, (const BYTE *)&val, sizeof(DWORD))) != ERROR_SUCCESS)
    {
        RegCloseKey(hkey);
        return HRESULT_FROM_WIN32(st);
    }

    val = (DWORD)params->fOpaque;
    st = RegSetValueExW(hkey, L"ColorizationGlassAttribute", 0, REG_DWORD, (const BYTE *)&val, sizeof(DWORD));
    RegCloseKey(hkey);
    return (st == ERROR_SUCCESS) ? S_OK : HRESULT_FROM_WIN32(st);
}

/**********************************************************************
 *           DwmGetColorizationColor      (DWMAPI.@)
 */
HRESULT WINAPI DwmGetColorizationColor(DWORD *colorization, BOOL *opaque_blend)
{
    DWM_COLORIZATION_PARAMS params;
    double cb, ab, bb, cr, cg, cb_ch, ar, ag, ab_ch, lum, ag_factor, alpha_f;
    BYTE a, r, g, b;
    HRESULT hr;

    TRACE("(%p, %p)\n", colorization, opaque_blend);

    if (!colorization || !opaque_blend)
        return E_INVALIDARG;

    hr = DwmpGetColorizationParameters(&params);
    if (FAILED(hr))
        return hr;

    cb = params.nIntensity / 100.0;
    ab = params.clrAfterGlowBalance / 100.0;
    bb = params.clrBlurBalance / 100.0;

    cr    = (params.clrColor >> 16) & 0xff;
    cg    = (params.clrColor >> 8) & 0xff;
    cb_ch = params.clrColor & 0xff;

    ar    = (params.clrAfterGlow >> 16) & 0xff;
    ag    = (params.clrAfterGlow >> 8) & 0xff;
    ab_ch = params.clrAfterGlow & 0xff;

    lum = (0.299 * cr + 0.587 * cg + 0.114 * cb_ch) / 255.0;
    ag_factor = lum * ab * cb;

    alpha_f = 1.0 - ab - bb;
    if (alpha_f < 0.0)
        alpha_f = 0.0;

    a = clamp_u8(floor(alpha_f * 255.0 + 0.5));
    r = clamp_u8(floor(ar * ag_factor + cr * cb + 0.5));
    g = clamp_u8(floor(ag * ag_factor + cg * cb + 0.5));
    b = clamp_u8(floor(ab_ch * ag_factor + cb_ch * cb + 0.5));

    *colorization = ((DWORD)a << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
    *opaque_blend = TRUE;
    return S_OK;
}

/**********************************************************************
 *        DwmInvalidateIconicBitmaps      (DWMAPI.@)
 */
HRESULT WINAPI DwmInvalidateIconicBitmaps(HWND hwnd)
{
    static BOOL once;

    if (!once++) FIXME("(%p) stub\n", hwnd);

    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmSetWindowAttribute         (DWMAPI.@)
 */
HRESULT WINAPI DwmSetWindowAttribute(HWND hwnd, DWORD attributenum, LPCVOID attribute, DWORD size)
{
    BOOL enabled = FALSE;
    struct dwm_window_entry *e;
    DWORD val;
    BOOL call_flush = FALSE;

    TRACE("(%p, %lu, %p, %lu)\n", hwnd, attributenum, attribute, size);

    /* 1. Buffer pre-check BEFORE HWND validation */
    if (!attribute || size < 4)
        return E_INVALIDARG;

    /* 2. Attribute recognition, directionality & exact-size pre-check */
    switch (attributenum)
    {
    case DWMWA_NCRENDERING_POLICY:
    case DWMWA_TRANSITIONS_FORCEDISABLED:
    case DWMWA_ALLOW_NCPAINT:
    case DWMWA_NONCLIENT_RTL_LAYOUT:
    case DWMWA_FORCE_ICONIC_REPRESENTATION:
    case DWMWA_HAS_ICONIC_BITMAP:
    case DWMWA_DISALLOW_PEEK:
    case DWMWA_EXCLUDED_FROM_PEEK:
    case DWMWA_CLOAK:
    case DWMWA_FREEZE_REPRESENTATION:
    case DWMWA_PASSIVE_UPDATE_MODE:
    case DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1:
    case DWMWA_USE_IMMERSIVE_DARK_MODE:
    case DWMWA_WINDOW_CORNER_PREFERENCE:
    case DWMWA_SYSTEMBACKDROP_TYPE:
    case DWMWA_REDIRECTIONBITMAP_ALPHA:
    case 40:
        break;

    case DWMWA_USE_HOSTBACKDROPBRUSH:
    case DWMWA_BORDER_COLOR:
    case DWMWA_CAPTION_COLOR:
    case DWMWA_TEXT_COLOR:
        if (size != 4)
            return E_INVALIDARG;
        break;

    default:
        return E_INVALIDARG;
    }

    /* 3. Composition state check */
    if (DwmIsCompositionEnabled(&enabled) == S_OK && !enabled)
        return E_HANDLE;

    /* 4. Value validation */
    val = *(const DWORD *)attribute;
    switch (attributenum)
    {
    case DWMWA_NCRENDERING_POLICY:
        if (val >= DWMNCRP_LAST)
            return E_INVALIDARG;
        break;
    case DWMWA_WINDOW_CORNER_PREFERENCE:
        if (val > DWMWCP_ROUNDSMALL)
            return E_INVALIDARG;
        break;
    case DWMWA_SYSTEMBACKDROP_TYPE:
        if (val > DWMSBT_TABBEDWINDOW)
            return E_INVALIDARG;
        break;
    case DWMWA_BORDER_COLOR:
    case DWMWA_CAPTION_COLOR:
        if ((val & 0xff000000) != 0 && val != DWMWA_COLOR_DEFAULT && val != DWMWA_COLOR_NONE)
            return E_INVALIDARG;
        break;
    case DWMWA_TEXT_COLOR:
        if ((val & 0xff000000) != 0 && val != DWMWA_COLOR_DEFAULT)
            return E_INVALIDARG;
        break;
    default:
        break;
    }

    /* 5. HWND validity & top-level checks */
    if (!IsWindow(hwnd))
        return E_HANDLE;

    if (attributenum == DWMWA_FREEZE_REPRESENTATION && !is_top_level_window(hwnd))
        return E_INVALIDARG;

    EnterCriticalSection(&dwm_cs);
    e = find_window_entry_locked(hwnd, TRUE);
    if (!e)
    {
        LeaveCriticalSection(&dwm_cs);
        return E_OUTOFMEMORY;
    }

    switch (attributenum)
    {
    case DWMWA_NCRENDERING_POLICY:
        e->attrs.nc_rendering_policy = val;
        break;
    case DWMWA_TRANSITIONS_FORCEDISABLED:
        e->attrs.transitions_force_disabled = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_ALLOW_NCPAINT:
        e->attrs.allow_ncpaint = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_NONCLIENT_RTL_LAYOUT:
        e->attrs.nonclient_rtl_layout = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_FORCE_ICONIC_REPRESENTATION:
        e->attrs.force_iconic_representation = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_HAS_ICONIC_BITMAP:
        e->attrs.has_iconic_bitmap = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_DISALLOW_PEEK:
        e->attrs.disallow_peek = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_EXCLUDED_FROM_PEEK:
        e->attrs.excluded_from_peek = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_CLOAK:
        e->attrs.cloak = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_FREEZE_REPRESENTATION:
        e->attrs.freeze_representation = (val != 0) ? TRUE : FALSE;
        if (val != 0 && size == 4)
            call_flush = TRUE;
        break;
    case DWMWA_PASSIVE_UPDATE_MODE:
        e->attrs.passive_update_mode = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_USE_HOSTBACKDROPBRUSH:
        e->attrs.use_hostbackdropbrush = (*(const int *)attribute == 1);
        break;
    case DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1:
    case DWMWA_USE_IMMERSIVE_DARK_MODE:
        e->attrs.immersive_dark_mode = (val != 0) ? TRUE : FALSE;
        break;
    case DWMWA_WINDOW_CORNER_PREFERENCE:
        e->attrs.corner_preference = val;
        break;
    case DWMWA_BORDER_COLOR:
        e->attrs.border_color = val;
        break;
    case DWMWA_CAPTION_COLOR:
        e->attrs.caption_color = val;
        break;
    case DWMWA_TEXT_COLOR:
        e->attrs.text_color = val;
        break;
    case DWMWA_SYSTEMBACKDROP_TYPE:
        e->attrs.systembackdrop_type = val;
        break;
    case DWMWA_REDIRECTIONBITMAP_ALPHA:
        e->attrs.redirection_bitmap_alpha = (val != 0) ? TRUE : FALSE;
        break;
    case 40:
        e->attrs.attr40_flag = (val != 0) ? TRUE : FALSE;
        break;
    }

    LeaveCriticalSection(&dwm_cs);

    if (call_flush)
        DwmFlush();

    return S_OK;
}

/**********************************************************************
 *           DwmGetWindowAttribute         (DWMAPI.@)
 */
HRESULT WINAPI DwmGetWindowAttribute(HWND hwnd, DWORD attribute, PVOID pv_attribute, DWORD size)
{
    BOOL enabled = FALSE;
    struct dwm_window_attrs attrs;
    HRESULT hr = S_OK;

    TRACE("(%p %lu %p %lu)\n", hwnd, attribute, pv_attribute, size);

    /* 1. Buffer pre-check BEFORE HWND validation */
    if (!pv_attribute || size < 4)
        return E_INVALIDARG;

    /* 2. Attribute recognition, directionality & exact-size pre-check */
    switch (attribute)
    {
    case DWMWA_NCRENDERING_ENABLED:
    case DWMWA_NCRENDERING_POLICY:
    case DWMWA_TRANSITIONS_FORCEDISABLED:
    case DWMWA_ALLOW_NCPAINT:
    case DWMWA_CAPTION_BUTTON_BOUNDS:
    case DWMWA_NONCLIENT_RTL_LAYOUT:
    case DWMWA_FORCE_ICONIC_REPRESENTATION:
    case DWMWA_EXTENDED_FRAME_BOUNDS:
    case DWMWA_HAS_ICONIC_BITMAP:
    case DWMWA_DISALLOW_PEEK:
    case DWMWA_EXCLUDED_FROM_PEEK:
    case DWMWA_CLOAK:
    case DWMWA_CLOAKED:
    case DWMWA_FREEZE_REPRESENTATION:
    case DWMWA_PASSIVE_UPDATE_MODE:
    case DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1:
    case DWMWA_USE_IMMERSIVE_DARK_MODE:
    case DWMWA_WINDOW_CORNER_PREFERENCE:
    case DWMWA_SYSTEMBACKDROP_TYPE:
    case DWMWA_REDIRECTIONBITMAP_ALPHA:
    case 40:
        break;

    case DWMWA_VISIBLE_FRAME_BORDER_THICKNESS:
        if (size != 4)
            return E_INVALIDARG;
        break;

    default:
        return E_INVALIDARG;
    }

    /* 3. Composition check */
    if (DwmIsCompositionEnabled(&enabled) == S_OK && !enabled)
        return E_HANDLE;

    /* 4. HWND validity check */
    if (!IsWindow(hwnd))
        return E_HANDLE;

    switch (attribute)
    {
    case DWMWA_EXTENDED_FRAME_BOUNDS:
    {
        RECT *rect = (RECT *)pv_attribute;
        DPI_AWARENESS_CONTEXT context;

        if (size < sizeof(*rect))
            return E_NOT_SUFFICIENT_BUFFER;
        if (!is_top_level_window(hwnd))
            return E_HANDLE;

        /* DWM frame bounds are always in physical coords */
        context = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
        if (GetWindowRect(hwnd, rect))
            hr = S_OK;
        else
            hr = HRESULT_FROM_WIN32(GetLastError());

        SetThreadDpiAwarenessContext(context);
        return hr;
    }

    case DWMWA_CAPTION_BUTTON_BOUNDS:
    {
        RECT *rect = (RECT *)pv_attribute;
        RECT wrc;

        if (size < sizeof(*rect))
            return E_NOT_SUFFICIENT_BUFFER;
        if (!is_top_level_window(hwnd))
            return E_HANDLE;

        memset(rect, 0, sizeof(*rect));
        if ((GetWindowLongW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION && GetWindowRect(hwnd, &wrc))
        {
            TITLEBARINFO ti;
            memset(&ti, 0, sizeof(ti));
            ti.cbSize = sizeof(ti);
            if (GetTitleBarInfo(hwnd, &ti) && !IsRectEmpty(&ti.rcTitleBar))
            {
                int width = ti.rcTitleBar.right - ti.rcTitleBar.left;
                int btn_w = GetSystemMetrics(SM_CXSIZE) * 3;
                if (btn_w > width) btn_w = width;
                rect->top    = ti.rcTitleBar.top - wrc.top;
                rect->bottom = ti.rcTitleBar.bottom - wrc.top;
                rect->right  = ti.rcTitleBar.right - wrc.left;
                rect->left   = rect->right - btn_w;
            }
        }
        return S_OK;
    }

    case DWMWA_VISIBLE_FRAME_BORDER_THICKNESS:
    {
        UINT dpi = GetDpiForWindow(hwnd);
        if (!dpi)
            return E_HANDLE;
        *(UINT *)pv_attribute = (dpi + 48) / 96;
        return S_OK;
    }

    case DWMWA_CLOAKED:
    {
        DWORD mask = 0;
        HWND cur = hwnd;
        int depth;

        if (is_window_cloaked_directly(hwnd))
            mask |= DWM_CLOAKED_APP;

        for (depth = 0; depth < 64; depth++)
        {
            HWND parent = GetParent(cur);
            if (!parent)
                parent = GetWindow(cur, GW_OWNER);
            if (!parent || parent == cur)
                break;
            if (is_window_cloaked_directly(parent))
            {
                mask |= DWM_CLOAKED_INHERITED;
                break;
            }
            cur = parent;
        }
        *(DWORD *)pv_attribute = mask;
        return S_OK;
    }

    default:
        break;
    }

    get_window_attrs_copy(hwnd, &attrs);

    switch (attribute)
    {
    case DWMWA_NCRENDERING_ENABLED:
        *(BOOL *)pv_attribute = (attrs.nc_rendering_policy != DWMNCRP_DISABLED);
        break;
    case DWMWA_NCRENDERING_POLICY:
        *(DWORD *)pv_attribute = attrs.nc_rendering_policy;
        break;
    case DWMWA_TRANSITIONS_FORCEDISABLED:
        *(BOOL *)pv_attribute = attrs.transitions_force_disabled;
        break;
    case DWMWA_ALLOW_NCPAINT:
        *(BOOL *)pv_attribute = attrs.allow_ncpaint;
        break;
    case DWMWA_NONCLIENT_RTL_LAYOUT:
        *(BOOL *)pv_attribute = attrs.nonclient_rtl_layout;
        break;
    case DWMWA_FORCE_ICONIC_REPRESENTATION:
        *(BOOL *)pv_attribute = attrs.force_iconic_representation;
        break;
    case DWMWA_HAS_ICONIC_BITMAP:
        *(BOOL *)pv_attribute = attrs.has_iconic_bitmap;
        break;
    case DWMWA_DISALLOW_PEEK:
        *(BOOL *)pv_attribute = attrs.disallow_peek;
        break;
    case DWMWA_EXCLUDED_FROM_PEEK:
        *(BOOL *)pv_attribute = attrs.excluded_from_peek;
        break;
    case DWMWA_CLOAK:
        *(BOOL *)pv_attribute = attrs.cloak;
        break;
    case DWMWA_FREEZE_REPRESENTATION:
        *(BOOL *)pv_attribute = attrs.freeze_representation;
        break;
    case DWMWA_PASSIVE_UPDATE_MODE:
        *(BOOL *)pv_attribute = attrs.passive_update_mode;
        break;
    case DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1:
    case DWMWA_USE_IMMERSIVE_DARK_MODE:
        *(BOOL *)pv_attribute = attrs.immersive_dark_mode;
        break;
    case DWMWA_WINDOW_CORNER_PREFERENCE:
        *(DWORD *)pv_attribute = attrs.corner_preference;
        break;
    case DWMWA_SYSTEMBACKDROP_TYPE:
        *(DWORD *)pv_attribute = attrs.systembackdrop_type;
        break;
    case DWMWA_REDIRECTIONBITMAP_ALPHA:
        *(BOOL *)pv_attribute = attrs.redirection_bitmap_alpha;
        break;
    case 40:
        *(BOOL *)pv_attribute = attrs.attr40_flag;
        break;
    default:
        return E_INVALIDARG;
    }

    return S_OK;
}

/**********************************************************************
 *           DwmGetGraphicsStreamClient         (DWMAPI.@)
 */
HRESULT WINAPI DwmGetGraphicsStreamClient(UINT uIndex, UUID *pClientUuid)
{
    FIXME("(%d, %p) stub\n", uIndex, pClientUuid);

    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmGetTransportAttributes         (DWMAPI.@)
 */
HRESULT WINAPI DwmGetTransportAttributes(BOOL *pfIsRemoting, BOOL *pfIsConnected, DWORD *pDwGeneration)
{
    TRACE("(%p, %p, %p)\n", pfIsRemoting, pfIsConnected, pDwGeneration);

    if (!pfIsRemoting || !pfIsConnected || !pDwGeneration)
        return E_INVALIDARG;

    *pfIsRemoting = FALSE;
    *pfIsConnected = TRUE;
    *pDwGeneration = 1;
    return S_OK;
}

/**********************************************************************
 *           DwmGetUnmetTabRequirements         (DWMAPI.133)
 */
HRESULT WINAPI DwmGetUnmetTabRequirements(HWND appWindow, DWM_TAB_WINDOW_REQUIREMENTS *value)
{
    TRACE("(%p, %p)\n", appWindow, value);

    if (!value)
        return E_INVALIDARG;

    *value = DWMTWR_IMPLEMENTED_BY_SYSTEM;
    return S_OK;
}

/**********************************************************************
 *           DwmTransitionOwnedWindow           (DWMAPI.@)
 */
HRESULT WINAPI DwmTransitionOwnedWindow(HWND hwnd, DWMTRANSITION_OWNEDWINDOW_TARGET target)
{
    DWORD pid = 0;

    TRACE("(%p, %d)\n", hwnd, target);

    if (!IsWindow(hwnd))
        return E_INVALIDARG;
    if (!GetWindowThreadProcessId(hwnd, &pid) || pid != GetCurrentProcessId())
        return E_INVALIDARG;
    if (!GetWindow(hwnd, GW_OWNER))
        return E_INVALIDARG;
    if (GetAncestor(hwnd, GA_ROOT) != hwnd)
        return E_INVALIDARG;

    return S_OK;
}

/**********************************************************************
 *           DwmRegisterThumbnail         (DWMAPI.@)
 */
HRESULT WINAPI DwmRegisterThumbnail(HWND dest, HWND src, PHTHUMBNAIL thumbnail_id)
{
    struct dwm_thumbnail_entry *entry;

    TRACE("(%p %p %p)\n", dest, src, thumbnail_id);

    if (!thumbnail_id)
        return E_INVALIDARG;
    if (!is_top_level_window(dest) || !is_top_level_window(src) || dest == src)
        return E_INVALIDARG;
    if (!is_same_process_window(dest))
        return E_INVALIDARG;

    EnterCriticalSection(&dwm_cs);
    if (thumb_entry_count >= thumb_entry_cap)
    {
        SIZE_T max_cap = SIZE_MAX / sizeof(*thumb_entries);
        SIZE_T new_cap;
        struct dwm_thumbnail_entry *new_arr;

        if (thumb_entry_cap >= max_cap)
        {
            LeaveCriticalSection(&dwm_cs);
            return E_OUTOFMEMORY;
        }
        new_cap = thumb_entry_cap ? ((thumb_entry_cap > max_cap / 2) ? max_cap : thumb_entry_cap * 2) : 8;
        if (thumb_entries)
            new_arr = HeapReAlloc(GetProcessHeap(), 0, thumb_entries, new_cap * sizeof(*new_arr));
        else
            new_arr = HeapAlloc(GetProcessHeap(), 0, new_cap * sizeof(*new_arr));
        if (!new_arr)
        {
            LeaveCriticalSection(&dwm_cs);
            return E_OUTOFMEMORY;
        }
        thumb_entries = new_arr;
        thumb_entry_cap = new_cap;
    }

    entry = &thumb_entries[thumb_entry_count++];
    memset(entry, 0, sizeof(*entry));
    entry->id = (HTHUMBNAIL)(next_thumb_id++);
    if (!entry->id)
        entry->id = (HTHUMBNAIL)(next_thumb_id++);
    entry->dest = dest;
    entry->src = src;
    entry->props.opacity = 255;
    entry->props.fVisible = TRUE;
    *thumbnail_id = entry->id;
    LeaveCriticalSection(&dwm_cs);

    return S_OK;
}

/**********************************************************************
 *           DwmQueryThumbnailSourceSize         (DWMAPI.@)
 */
HRESULT WINAPI DwmQueryThumbnailSourceSize(HTHUMBNAIL thumbnail, PSIZE size)
{
    HWND src = NULL;
    BOOL client_only = FALSE;
    RECT rc;
    SIZE_T i;

    TRACE("(%p, %p)\n", thumbnail, size);

    if (!size || !thumbnail)
        return E_INVALIDARG;

    EnterCriticalSection(&dwm_cs);
    for (i = 0; i < thumb_entry_count; i++)
    {
        if (thumb_entries[i].id == thumbnail)
        {
            src = thumb_entries[i].src;
            client_only = thumb_entries[i].props.fSourceClientAreaOnly;
            break;
        }
    }
    LeaveCriticalSection(&dwm_cs);

    if (!src || !IsWindow(src))
        return E_INVALIDARG;

    if (client_only)
    {
        if (!GetClientRect(src, &rc))
            return E_INVALIDARG;
    }
    else
    {
        if (!GetWindowRect(src, &rc))
            return E_INVALIDARG;
    }

    size->cx = rc.right - rc.left;
    size->cy = rc.bottom - rc.top;
    return S_OK;
}

/**********************************************************************
 *           DwmUpdateThumbnailProperties         (DWMAPI.@)
 */
HRESULT WINAPI DwmUpdateThumbnailProperties(HTHUMBNAIL thumbnail, const DWM_THUMBNAIL_PROPERTIES *props)
{
    SIZE_T i;
    HRESULT hr = E_INVALIDARG;

    TRACE("(%p, %p)\n", thumbnail, props);

    if (!thumbnail || !props)
        return E_INVALIDARG;

    EnterCriticalSection(&dwm_cs);
    for (i = 0; i < thumb_entry_count; i++)
    {
        if (thumb_entries[i].id == thumbnail)
        {
            if (props->dwFlags & DWM_TNP_RECTDESTINATION)
                thumb_entries[i].props.rcDestination = props->rcDestination;
            if (props->dwFlags & DWM_TNP_RECTSOURCE)
                thumb_entries[i].props.rcSource = props->rcSource;
            if (props->dwFlags & DWM_TNP_OPACITY)
                thumb_entries[i].props.opacity = props->opacity;
            if (props->dwFlags & DWM_TNP_VISIBLE)
                thumb_entries[i].props.fVisible = props->fVisible;
            if (props->dwFlags & DWM_TNP_SOURCECLIENTAREAONLY)
                thumb_entries[i].props.fSourceClientAreaOnly = props->fSourceClientAreaOnly;
            thumb_entries[i].props.dwFlags |= props->dwFlags;
            hr = S_OK;
            break;
        }
    }
    LeaveCriticalSection(&dwm_cs);

    return hr;
}

/**********************************************************************
 *           DwmUnregisterThumbnail         (DWMAPI.@)
 */
HRESULT WINAPI DwmUnregisterThumbnail(HTHUMBNAIL thumbnail)
{
    SIZE_T i;
    HRESULT hr = E_INVALIDARG;

    TRACE("(%p)\n", thumbnail);

    if (!thumbnail)
        return E_INVALIDARG;

    EnterCriticalSection(&dwm_cs);
    for (i = 0; i < thumb_entry_count; i++)
    {
        if (thumb_entries[i].id == thumbnail)
        {
            thumb_entries[i] = thumb_entries[--thumb_entry_count];
            hr = S_OK;
            break;
        }
    }
    LeaveCriticalSection(&dwm_cs);

    return hr;
}

/**********************************************************************
 *           DwmEnableMMCSS         (DWMAPI.@)
 */
HRESULT WINAPI DwmEnableMMCSS(BOOL enableMMCSS)
{
    FIXME("(%d) stub\n", enableMMCSS);

    return S_OK;
}

/**********************************************************************
 *           DwmGetGraphicsStreamTransformHint         (DWMAPI.@)
 */
HRESULT WINAPI DwmGetGraphicsStreamTransformHint(UINT uIndex, MilMatrix3x2D *pTransform)
{
    FIXME("(%d, %p) stub\n", uIndex, pTransform);

    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmEnableBlurBehindWindow         (DWMAPI.@)
 */
HRESULT WINAPI DwmEnableBlurBehindWindow(HWND hWnd, const DWM_BLURBEHIND *pBlurBuf)
{
    struct dwm_window_entry *e;

    TRACE("(%p, %p)\n", hWnd, pBlurBuf);

    if (!is_top_level_window(hWnd) || !pBlurBuf)
        return E_INVALIDARG;

    if (!pBlurBuf->dwFlags ||
        (pBlurBuf->dwFlags & ~(DWM_BB_ENABLE | DWM_BB_BLURREGION | DWM_BB_TRANSITIONONMAXIMIZED)))
        return E_INVALIDARG;

    if ((pBlurBuf->dwFlags & DWM_BB_BLURREGION) && pBlurBuf->hRgnBlur)
        GetRegionData(pBlurBuf->hRgnBlur, 0, NULL);

    EnterCriticalSection(&dwm_cs);
    e = find_window_entry_locked(hWnd, TRUE);
    if (e && (pBlurBuf->dwFlags & DWM_BB_ENABLE))
        e->attrs.blur_enabled = pBlurBuf->fEnable ? TRUE : FALSE;
    LeaveCriticalSection(&dwm_cs);

    return e ? S_OK : E_OUTOFMEMORY;
}

/**********************************************************************
 *           DwmDefWindowProc         (DWMAPI.@)
 */
BOOL WINAPI DwmDefWindowProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam, LRESULT *plResult)
{
    static int i;

    if (!i++) FIXME("stub\n");

    return FALSE;
}

static int get_display_frequency(void)
{
    DEVMODEW mode;
    BOOL ret;

    memset(&mode, 0, sizeof(mode));
    mode.dmSize = sizeof(mode);
    ret = EnumDisplaySettingsExW(NULL, ENUM_CURRENT_SETTINGS, &mode, 0);
    if (ret && mode.dmFields & DM_DISPLAYFREQUENCY && mode.dmDisplayFrequency)
    {
        return mode.dmDisplayFrequency;
    }
    else
    {
        WARN("Failed to query display frequency, returning a fallback value.\n");
        return 60;
    }
}

/**********************************************************************
 *           DwmGetCompositionTimingInfo         (DWMAPI.@)
 */
HRESULT WINAPI DwmGetCompositionTimingInfo(HWND hwnd, DWM_TIMING_INFO *info)
{
    LARGE_INTEGER performance_frequency, qpc;
    int display_frequency;
    DWM_FRAME_COUNT refreshes = 0;

    TRACE("(%p, %p)\n", hwnd, info);

    if (!info)
        return E_INVALIDARG;

    if (info->cbSize != sizeof(DWM_TIMING_INFO))
        return MILERR_MISMATCHED_SIZE;

    if (hwnd != NULL)
        return E_INVALIDARG;

    memset(info, 0, info->cbSize);
    info->cbSize = sizeof(DWM_TIMING_INFO);

    display_frequency = get_display_frequency();
    info->rateRefresh.uiNumerator = display_frequency;
    info->rateRefresh.uiDenominator = 1;
    info->rateCompose.uiNumerator = display_frequency;
    info->rateCompose.uiDenominator = 1;

    QueryPerformanceFrequency(&performance_frequency);
    info->qpcRefreshPeriod = performance_frequency.QuadPart / display_frequency;

    QueryPerformanceCounter(&qpc);
    if (info->qpcRefreshPeriod)
    {
        refreshes = qpc.QuadPart / info->qpcRefreshPeriod;
        info->qpcVBlank = refreshes * info->qpcRefreshPeriod;
    }
    else
    {
        info->qpcVBlank = qpc.QuadPart;
    }

    info->cRefresh = refreshes;
    info->cFrame = refreshes;
    info->cRefreshFrame = refreshes;
    info->qpcCompose = info->qpcVBlank;

    return S_OK;
}

/**********************************************************************
 *                  DwmFlush              (DWMAPI.@)
 */
HRESULT WINAPI DwmFlush(void)
{
    LARGE_INTEGER qpf, qpc, delay;
    LONG64 qpc_refresh_period;
    int display_frequency;
    static BOOL once;

    if (!once++)
        FIXME("stub.\n");
    else
        TRACE("stub.\n");

    display_frequency = get_display_frequency();
    NtQueryPerformanceCounter(&qpc, &qpf);
    qpc_refresh_period = qpf.QuadPart / display_frequency;
    delay.QuadPart = (qpc.QuadPart - ((qpc.QuadPart + qpc_refresh_period - 1) / qpc_refresh_period) * qpc_refresh_period)
            * 10000000 / qpf.QuadPart;
    NtDelayExecution(FALSE, &delay);

    return S_OK;
}

/**********************************************************************
 *           DwmAttachMilContent         (DWMAPI.@)
 */
HRESULT WINAPI DwmAttachMilContent(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmDetachMilContent         (DWMAPI.@)
 */
HRESULT WINAPI DwmDetachMilContent(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmSetPresentParameters         (DWMAPI.@)
 */
HRESULT WINAPI DwmSetPresentParameters(HWND hwnd, DWM_PRESENT_PARAMETERS *params)
{
    FIXME("(%p %p) stub\n", hwnd, params);
    return S_OK;
}

/**********************************************************************
 *           DwmSetIconicLivePreviewBitmap         (DWMAPI.@)
 */
HRESULT WINAPI DwmSetIconicLivePreviewBitmap(HWND hwnd, HBITMAP hbmp, POINT *pos, DWORD flags)
{
    FIXME("(%p %p %p %lx) stub\n", hwnd, hbmp, pos, flags);
    return S_OK;
}

/**********************************************************************
 *           DwmSetIconicThumbnail         (DWMAPI.@)
 */
HRESULT WINAPI DwmSetIconicThumbnail(HWND hwnd, HBITMAP hbmp, DWORD flags)
{
    FIXME("(%p %p %lx) stub\n", hwnd, hbmp, flags);
    return S_OK;
}

/**********************************************************************
 *           DwmShowContact         (DWMAPI.@)
 */
HRESULT WINAPI DwmShowContact(DWORD pointer_id, enum DWM_SHOWCONTACT showcontact)
{
    FIXME("pointer_id %#lx, showcontact %#x stub\n", pointer_id, showcontact);
    return S_OK;
}

/**********************************************************************
 *           DwmRenderGesture       (DWMAPI.@)
 */
HRESULT WINAPI DwmRenderGesture(GESTURE_TYPE gt, UINT cContacts, const DWORD *pdwPointerID, const POINT *pPoints)
{
    TRACE("(%d, %u, %p, %p)\n", gt, cContacts, pdwPointerID, pPoints);
    if (cContacts && (!pdwPointerID || !pPoints))
        return E_INVALIDARG;
    return S_OK;
}

/**********************************************************************
 *           DwmTetherContact       (DWMAPI.@)
 */
HRESULT WINAPI DwmTetherContact(DWORD dwPointerID, BOOL fEnable, POINT ptTether)
{
    TRACE("(%lu, %d, (%ld, %ld))\n", dwPointerID, fEnable, ptTether.x, ptTether.y);
    return S_OK;
}

/**********************************************************************
 *           DwmTetherTextContact   (DWMAPI.156)
 */
HRESULT WINAPI DwmTetherTextContact(DWORD pointer_id, BOOL enable, POINT pt, BOOL unknown)
{
    TRACE("(%lu, %d, (%ld, %ld), %d)\n", pointer_id, enable, pt.x, pt.y, unknown);
    return S_OK;
}

/**********************************************************************
 *           DwmModifyPreviousDxFrameDuration  (DWMAPI.@)
 */
HRESULT WINAPI DwmModifyPreviousDxFrameDuration(HWND hwnd, INT refreshes, BOOL relative)
{
    TRACE("(%p, %d, %d)\n", hwnd, refreshes, relative);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmSetDxFrameDuration  (DWMAPI.@)
 */
HRESULT WINAPI DwmSetDxFrameDuration(HWND hwnd, INT refreshes)
{
    TRACE("(%p, %d)\n", hwnd, refreshes);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmpDxGetWindowSharedSurface  (DWMAPI.100)
 */
HRESULT WINAPI DwmpDxGetWindowSharedSurface(HWND hwnd, LUID adapter_luid, HMONITOR hmonitor,
        DWORD flags, DWORD *format, HANDLE *surface_handle, UINT64 *update_id)
{
    FIXME("(%p, %#lx:%#lx, %p, %#lx, %p, %p, %p) stub\n", hwnd, adapter_luid.HighPart,
          adapter_luid.LowPart, hmonitor, flags, format, surface_handle, update_id);

    if (!format || !surface_handle)
        return E_INVALIDARG;

    *surface_handle = NULL;
    if (update_id)
        *update_id = 0;

    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmpDxUpdateWindowSharedSurface  (DWMAPI.101)
 */
HRESULT WINAPI DwmpDxUpdateWindowSharedSurface(HWND hwnd, UINT64 update_id, DWORD flags,
        HMONITOR hmonitor, const RECT *dirty_rect)
{
    TRACE("(%p, %I64u, %#lx, %p, %s)\n", hwnd, update_id, flags, hmonitor,
          wine_dbgstr_rect(dirty_rect));
    return S_OK;
}

/**********************************************************************
 *           DwmpDxBindSwapChain    (DWMAPI.125)
 */
HRESULT WINAPI DwmpDxBindSwapChain(HWND hwnd, HANDLE swapchain, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", hwnd, swapchain, flags);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmpDxUnbindSwapChain  (DWMAPI.126)
 */
HRESULT WINAPI DwmpDxUnbindSwapChain(HWND hwnd, HANDLE swapchain)
{
    FIXME("(%p, %p) stub\n", hwnd, swapchain);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmpRenderFlick        (DWMAPI.135)
 */
HRESULT WINAPI DwmpRenderFlick(DWORD action, POINT pt)
{
    TRACE("(%#lx, (%ld, %ld))\n", action, pt.x, pt.y);
    return S_OK;
}

/**********************************************************************
 *           DwmpAllocateSecurityDescriptor  (DWMAPI.136)
 */
HRESULT WINAPI DwmpAllocateSecurityDescriptor(PSECURITY_DESCRIPTOR *out_sd, ACCESS_MASK access_mask)
{
    SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    PSID sid = NULL;
    DWORD acl_size, total_size;
    SECURITY_DESCRIPTOR *sd;
    ACL *acl;
    HRESULT hr = S_OK;

    TRACE("(%p, %#lx)\n", out_sd, access_mask);

    if (!out_sd)
        return E_INVALIDARG;
    *out_sd = NULL;

    if (!AllocateAndInitializeSid(&nt_auth, 1, SECURITY_AUTHENTICATED_USER_RID,
            0, 0, 0, 0, 0, 0, 0, &sid))
        return HRESULT_FROM_WIN32(GetLastError());

    acl_size = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) - sizeof(DWORD) + GetLengthSid(sid);
    total_size = sizeof(SECURITY_DESCRIPTOR) + acl_size;

    sd = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total_size);
    if (!sd)
    {
        FreeSid(sid);
        return E_OUTOFMEMORY;
    }

    acl = (ACL *)(sd + 1);
    if (!InitializeSecurityDescriptor(sd, SECURITY_DESCRIPTOR_REVISION) ||
        !InitializeAcl(acl, acl_size, ACL_REVISION) ||
        !AddAccessAllowedAce(acl, ACL_REVISION, access_mask, sid) ||
        !SetSecurityDescriptorDacl(sd, TRUE, acl, FALSE))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        HeapFree(GetProcessHeap(), 0, sd);
    }
    else
    {
        *out_sd = sd;
    }

    FreeSid(sid);
    return hr;
}

/**********************************************************************
 *           DwmpFreeSecurityDescriptor  (DWMAPI.137)
 */
BOOL WINAPI DwmpFreeSecurityDescriptor(PSECURITY_DESCRIPTOR sd)
{
    TRACE("(%p)\n", sd);
    if (!sd)
        return TRUE;
    return HeapFree(GetProcessHeap(), 0, sd);
}

/**********************************************************************
 *           DwmpEnableDDASupport   (DWMAPI.143)
 */
HRESULT WINAPI DwmpEnableDDASupport(void)
{
    TRACE("()\n");
    return S_OK;
}

/**********************************************************************
 *           DwmpUpdateProxyWindowForCapture  (DWMAPI.183)
 */
HRESULT WINAPI DwmpUpdateProxyWindowForCapture(HWND proxy_hwnd, HWND target_hwnd)
{
    FIXME("(%p, %p) stub\n", proxy_hwnd, target_hwnd);

    if (!proxy_hwnd)
        return E_INVALIDARG;
    return S_OK;
}

/**********************************************************************
 *           DwmpRestartComposition (DWMAPI.103)
 */
HRESULT WINAPI DwmpRestartComposition(void)
{
    TRACE("()\n");
    return S_OK;
}

/**********************************************************************
 *           DwmpSetColorizationColor (DWMAPI.104)
 */
HRESULT WINAPI DwmpSetColorizationColor(DWORD color, BOOL opaque, BOOL unknown)
{
    TRACE("(%#lx, %d, %d)\n", color, opaque, unknown);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmpStartOrStopFlip3D  (DWMAPI.105)
 */
HRESULT WINAPI DwmpStartOrStopFlip3D(void)
{
    TRACE("()\n");
    return S_OK;
}

/**********************************************************************
 *           DwmpIsCompositionCapable (DWMAPI.106)
 */
HRESULT WINAPI DwmpIsCompositionCapable(DWORD flags, BOOL *capable)
{
    TRACE("(%#lx, %p)\n", flags, capable);

    if (!capable)
        return E_INVALIDARG;
    *capable = TRUE;
    return S_OK;
}

/**********************************************************************
 *           DwmpGetGlobalState     (DWMAPI.107)
 */
HRESULT WINAPI DwmpGetGlobalState(DWORD *state)
{
    FIXME("(%p) stub\n", state);

    if (!state)
        return E_INVALIDARG;
    memset(state, 0, 4 * sizeof(DWORD));
    return S_OK;
}

/**********************************************************************
 *           DwmpEnableRedirection  (DWMAPI.108)
 */
HRESULT WINAPI DwmpEnableRedirection(BOOL enable)
{
    TRACE("(%d)\n", enable);
    return E_NOTIMPL;
}

/**********************************************************************
 *           DwmpOpenGraphicsStream (DWMAPI.109)
 */
HRESULT WINAPI DwmpOpenGraphicsStream(void *arg1, void *arg2)
{
    TRACE("(%p, %p)\n", arg1, arg2);
    return DWM_E_COMPOSITIONDISABLED;
}

/**********************************************************************
 *           DwmpCloseGraphicsStream (DWMAPI.110)
 */
HRESULT WINAPI DwmpCloseGraphicsStream(void)
{
    TRACE("()\n");
    return DWM_E_COMPOSITIONDISABLED;
}

/**********************************************************************
 *           DwmpSetGraphicsStreamTransformHint (DWMAPI.112)
 */
HRESULT WINAPI DwmpSetGraphicsStreamTransformHint(const MilMatrix3x2D *transform)
{
    TRACE("(%p)\n", transform);
    return DWM_E_COMPOSITIONDISABLED;
}

/**********************************************************************
 *           DwmpGetCompositionTimingInfoEx (DWMAPI.132)
 */
HRESULT WINAPI DwmpGetCompositionTimingInfoEx(HWND hwnd, DWM_TIMING_INFO *info)
{
    UINT32 orig_size;
    HRESULT hr;

    TRACE("(%p, %p)\n", hwnd, info);

    if (!info)
        return E_INVALIDARG;

    orig_size = info->cbSize;
    if (orig_size != sizeof(DWM_TIMING_INFO) && orig_size != sizeof(DWM_TIMING_INFO) + 24)
        return MILERR_MISMATCHED_SIZE;

    if (hwnd != NULL)
        return E_INVALIDARG;

    if (orig_size == sizeof(DWM_TIMING_INFO) + 24)
        memset((BYTE *)info + sizeof(DWM_TIMING_INFO), 0, 24);

    info->cbSize = sizeof(DWM_TIMING_INFO);
    hr = DwmGetCompositionTimingInfo(hwnd, info);
    info->cbSize = orig_size;
    return hr;
}

/**********************************************************************
 *           DllGetClassObject      (DWMAPI.@)
 */
HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    FIXME("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);

    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
