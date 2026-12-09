/*
 * Copyright 2020 Zhiyi Zhang for CodeWeavers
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

#include "dwmapi.h"
#include "wine/test.h"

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

static void test_DwmIsCompositionEnabled(void)
{
    BOOL enabled;
    HRESULT hr;

    hr = DwmIsCompositionEnabled(NULL);
    ok(hr == E_INVALIDARG, "Expected %#lx, got %#lx.\n", E_INVALIDARG, hr);

    enabled = -1;
    hr = DwmIsCompositionEnabled(&enabled);
    ok(hr == S_OK, "Expected %#lx, got %#lx.\n", S_OK, hr);
    ok(enabled == TRUE || enabled == FALSE, "Got unexpected %#x.\n", enabled);
}

static void test_DwmGetCompositionTimingInfo(void)
{
    LARGE_INTEGER performance_frequency;
    int result, display_frequency;
    DWM_TIMING_INFO timing_info;
    QPC_TIME refresh_period;
    DEVMODEA mode;
    BOOL enabled, have_performance_frequency;
    HRESULT hr;
    HWND hwnd;

    enabled = FALSE;
    hr = DwmIsCompositionEnabled(&enabled);
    ok(hr == S_OK, "Got hr %#lx.\n", hr);

    if (!enabled)
    {
        skip("DWM is disabled.\n");
        return;
    }

    hr = DwmGetCompositionTimingInfo(NULL, NULL);
    ok(hr == E_INVALIDARG, "Got hr %#lx.\n", hr);

    memset(&timing_info, 0, sizeof(timing_info));
    hr = DwmGetCompositionTimingInfo(NULL, &timing_info);
    ok(hr == MILERR_MISMATCHED_SIZE, "Got hr %#lx.\n", hr);

    /* Non-NULL hwnd must be rejected on Windows 8+ */
    hwnd = CreateWindowW(L"static", L"timing", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL, NULL, NULL, NULL);
    timing_info.cbSize = sizeof(timing_info);
    hr = DwmGetCompositionTimingInfo(hwnd, &timing_info);
    ok(hr == E_INVALIDARG, "Got hr %#lx.\n", hr);
    DestroyWindow(hwnd);

    timing_info.cbSize = sizeof(timing_info);
    hr = DwmGetCompositionTimingInfo(NULL, &timing_info);
    ok(hr == S_OK, "Got hr %#lx.\n", hr);
    ok(timing_info.cbSize == sizeof(timing_info),
        "Got wrong struct size %d.\n", timing_info.cbSize);

    memset(&mode, 0, sizeof(mode));
    mode.dmSize = sizeof(mode);
    result = EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &mode);
    ok(!!result, "Failed to get display mode %#lx.\n", GetLastError());
    have_performance_frequency = QueryPerformanceFrequency(&performance_frequency);
    ok(have_performance_frequency, "Failed to get performance counter frequency.\n");
    if (!result)
        return;
    if (!(mode.dmFields & DM_DISPLAYFREQUENCY) || mode.dmDisplayFrequency == 0)
    {
        skip("Display refresh rate is not available (fields %#lx, frequency %lu).\n",
            mode.dmFields, mode.dmDisplayFrequency);
        return;
    }
    if (!have_performance_frequency)
        return;
    display_frequency = mode.dmDisplayFrequency;
    refresh_period = performance_frequency.QuadPart / display_frequency;

    ok(timing_info.rateRefresh.uiDenominator == 1 && timing_info.rateRefresh.uiNumerator == display_frequency,
            "Got wrong monitor refresh rate %d/%d.\n", timing_info.rateRefresh.uiDenominator,
            timing_info.rateRefresh.uiNumerator);
    ok(timing_info.rateCompose.uiDenominator == 1 && timing_info.rateCompose.uiNumerator == display_frequency,
            "Got wrong composition rate %d/%d.\n", timing_info.rateCompose.uiDenominator,
            timing_info.rateCompose.uiNumerator);
    ok(timing_info.qpcRefreshPeriod == refresh_period
            || broken(timing_info.qpcRefreshPeriod == display_frequency), /* win10 v1507 */
            "Got wrong monitor refresh period %s.\n", wine_dbgstr_longlong(timing_info.qpcRefreshPeriod));
}

static void test_DWMWA_EXTENDED_FRAME_BOUNDS(void)
{
    DPI_AWARENESS_CONTEXT (WINAPI *pSetThreadDpiAwarenessContext)(DPI_AWARENESS_CONTEXT);
    DPI_AWARENESS_CONTEXT old_context = NULL;
    BOOL enabled;
    HRESULT hr;
    RECT rect, window_rect, intersection;
    HWND hwnd, child;

    pSetThreadDpiAwarenessContext = (void *)GetProcAddress(GetModuleHandleA("user32.dll"),
            "SetThreadDpiAwarenessContext");
    if (pSetThreadDpiAwarenessContext)
        old_context = pSetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);

    hwnd = CreateWindowW(L"static", L"static", WS_OVERLAPPEDWINDOW | WS_POPUP | WS_VISIBLE, 10, 10, 200, 200, NULL, NULL, NULL, NULL);
    child = CreateWindowW(L"edit", L"edit", WS_CHILD | WS_VISIBLE, 0, 0, 50, 50, hwnd, NULL, NULL, NULL);

    DwmIsCompositionEnabled(&enabled);
    hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect));
    if (!enabled) {
        ok(hr == E_HANDLE, "Got hr %#lx.\n", hr);
        skip("DWM is disabled.\n");
        goto cleanup;
    }

    hr = DwmGetWindowAttribute(NULL, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect));
    ok(hr == E_HANDLE, "Got hr %#lx.\n", hr);
    hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &enabled, sizeof(enabled));
    ok(hr == E_NOT_SUFFICIENT_BUFFER, "Got hr %#lx.\n", hr);
    hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, NULL, 0);
    ok(hr == E_INVALIDARG, "Got hr %#lx.\n", hr);
    hr = DwmGetWindowAttribute(child, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect));
    ok(hr == E_HANDLE, "Got hr %#lx.\n", hr);
    hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect));
    ok(hr == S_OK, "Got hr %#lx.\n", hr);

    /* Window rectangle covers extended frame */
    GetWindowRect(hwnd, &window_rect);
    IntersectRect(&intersection, &window_rect, &rect);
    ok(EqualRect(&intersection, &rect), "Got wrong frame %s, window %s.\n", wine_dbgstr_rect(&rect), wine_dbgstr_rect(&window_rect));

    /* Extended frame bounds aren't adjusted for DPI */
    if (pSetThreadDpiAwarenessContext) {
        RECT unaware_rect;
        pSetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_UNAWARE);
        hr = DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &unaware_rect, sizeof(unaware_rect));
        ok(hr == S_OK, "Got hr %#lx.\n", hr);
        ok(EqualRect(&rect, &unaware_rect), "Expected %s, got %s.\n", wine_dbgstr_rect(&rect), wine_dbgstr_rect(&unaware_rect));
    }

cleanup:
    if (pSetThreadDpiAwarenessContext)
        pSetThreadDpiAwarenessContext(old_context);
    DestroyWindow(child);
    DestroyWindow(hwnd);
}

static void WINAPI apc_func(ULONG_PTR apc_count)
{
    ++*(unsigned int *)apc_count;
}

static void test_DwmFlush(void)
{
    unsigned int apc_count;
    BOOL enabled = FALSE;
    HRESULT hr;
    BOOL ret;

    hr = DwmIsCompositionEnabled(&enabled);
    ok(hr == S_OK, "Got hr %#lx.\n", hr);

    if (!enabled)
    {
        skip("DWM is disabled.\n");
        return;
    }
    ret = QueueUserAPC(apc_func, GetCurrentThread(), (ULONG_PTR)&apc_count);
    ok(ret, "QueueUserAPC returned %d\n", ret);
    apc_count = 0;
    hr = DwmFlush();
    ok(hr == S_OK, "Got hr %#lx.\n", hr);
    ok(!apc_count, "got apc_count %d.\n", apc_count);
    SleepEx(0, TRUE);
    ok(apc_count == 1, "got apc_count %d.\n", apc_count);
}

static void test_window_attributes(void)
{
    UINT (WINAPI *pGetDpiForWindow)(HWND);
    BOOL enabled = FALSE;
    HWND hwnd, child, owned;
    BOOL bval;
    DWORD dval;
    UINT uval;
    RECT rc;
    HRESULT hr;

    DwmIsCompositionEnabled(&enabled);
    if (!enabled)
    {
        skip("DWM is disabled.\n");
        return;
    }

    hwnd = CreateWindowW(L"static", L"attrs", WS_OVERLAPPEDWINDOW, 10, 10, 200, 150, NULL, NULL, NULL, NULL);
    child = CreateWindowW(L"edit", L"child", WS_CHILD, 5, 5, 50, 30, hwnd, NULL, NULL, NULL);
    owned = CreateWindowW(L"static", L"owned", WS_POPUP, 20, 20, 100, 100, hwnd, NULL, NULL, NULL);
    ok(hwnd != NULL && child != NULL && owned != NULL, "failed to create test windows\n");

    /* Validation precedence: buffer pre-check BEFORE HWND check */
    bval = TRUE;
    hr = DwmSetWindowAttribute(NULL, DWMWA_USE_IMMERSIVE_DARK_MODE, NULL, 0);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmSetWindowAttribute(NULL, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, 3);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmSetWindowAttribute(NULL, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, 4);
    ok(hr == E_HANDLE, "got %#lx\n", hr);
    hr = DwmGetWindowAttribute(NULL, DWMWA_USE_IMMERSIVE_DARK_MODE, NULL, 0);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetWindowAttribute(NULL, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, 3);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetWindowAttribute(NULL, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, 4);
    ok(hr == E_HANDLE, "got %#lx\n", hr);

    /* Unknown / Flip3D attributes */
    dval = 0;
    hr = DwmSetWindowAttribute(hwnd, 999, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetWindowAttribute(hwnd, 999, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmSetWindowAttribute(hwnd, DWMWA_FLIP3D_POLICY, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetWindowAttribute(hwnd, DWMWA_FLIP3D_POLICY, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* Dark Mode aliasing (19 <-> 20) & normalization */
    bval = 99;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, sizeof(bval));
    ok(hr == S_OK && bval == FALSE, "hr=%#lx bval=%d\n", hr, bval);

    bval = 5;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    bval = 0;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, sizeof(bval));
    ok(hr == S_OK && bval == TRUE, "hr=%#lx bval=%d\n", hr, bval);

    bval = FALSE;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    bval = TRUE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &bval, sizeof(bval));
    ok(hr == S_OK && bval == FALSE, "hr=%#lx bval=%d\n", hr, bval);

    /* Window corner preference (33) */
    dval = 99;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &dval, sizeof(dval));
    ok(hr == S_OK && dval == DWMWCP_DEFAULT, "hr=%#lx dval=%lu\n", hr, dval);
    for (uval = 0; uval <= DWMWCP_ROUNDSMALL; uval++)
    {
        hr = DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &uval, sizeof(uval));
        ok(hr == S_OK, "corner %u: hr=%#lx\n", uval, hr);
        dval = 99;
        hr = DwmGetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &dval, sizeof(dval));
        ok(hr == S_OK && dval == uval, "corner %u: hr=%#lx dval=%lu\n", uval, hr, dval);
    }
    dval = 4;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* System backdrop type (38) */
    dval = 99;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &dval, sizeof(dval));
    ok(hr == S_OK && dval == DWMSBT_AUTO, "hr=%#lx dval=%lu\n", hr, dval);
    for (uval = 0; uval <= DWMSBT_TABBEDWINDOW; uval++)
    {
        hr = DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &uval, sizeof(uval));
        ok(hr == S_OK, "backdrop %u: hr=%#lx\n", uval, hr);
        dval = 99;
        hr = DwmGetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &dval, sizeof(dval));
        ok(hr == S_OK && dval == uval, "backdrop %u: hr=%#lx dval=%lu\n", uval, hr, dval);
    }
    dval = 5;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* Win11 Colors (34, 35, 36): SET-ONLY, exact cbAttribute==4, COLOR_NONE rejected on TEXT_COLOR */
    {
        DWORD attrs_col[3] = { DWMWA_BORDER_COLOR, DWMWA_CAPTION_COLOR, DWMWA_TEXT_COLOR };
        DWORD big[2] = { 0x00112233, 0 };
        int i;

        for (i = 0; i < 3; i++)
        {
            dval = 0x00112233;
            hr = DwmSetWindowAttribute(hwnd, attrs_col[i], &dval, sizeof(dval));
            ok(hr == S_OK, "attr %lu RGB: hr=%#lx\n", attrs_col[i], hr);

            dval = DWMWA_COLOR_DEFAULT;
            hr = DwmSetWindowAttribute(hwnd, attrs_col[i], &dval, sizeof(dval));
            ok(hr == S_OK, "attr %lu DEFAULT: hr=%#lx\n", attrs_col[i], hr);

            dval = DWMWA_COLOR_NONE;
            hr = DwmSetWindowAttribute(hwnd, attrs_col[i], &dval, sizeof(dval));
            if (attrs_col[i] == DWMWA_TEXT_COLOR)
                ok(hr == E_INVALIDARG, "TEXT_COLOR NONE should fail: hr=%#lx\n", hr);
            else
                ok(hr == S_OK, "attr %lu NONE: hr=%#lx\n", attrs_col[i], hr);

            dval = 0x01000000;
            hr = DwmSetWindowAttribute(hwnd, attrs_col[i], &dval, sizeof(dval));
            ok(hr == E_INVALIDARG, "attr %lu high byte: hr=%#lx\n", attrs_col[i], hr);

            hr = DwmSetWindowAttribute(hwnd, attrs_col[i], big, sizeof(big));
            ok(hr == E_INVALIDARG, "attr %lu size 8: hr=%#lx\n", attrs_col[i], hr);

            hr = DwmGetWindowAttribute(hwnd, attrs_col[i], &dval, sizeof(dval));
            ok(hr == E_INVALIDARG, "attr %lu Get should fail: hr=%#lx\n", attrs_col[i], hr);
        }
    }

    /* Frame border thickness (37): GET-ONLY, exact cbAttribute==4, DPI formula */
    uval = 1;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_VISIBLE_FRAME_BORDER_THICKNESS, &uval, sizeof(uval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    {
        UINT pair[2] = { 0, 0 };
        hr = DwmGetWindowAttribute(hwnd, DWMWA_VISIBLE_FRAME_BORDER_THICKNESS, pair, sizeof(pair));
        ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    }
    hr = DwmGetWindowAttribute(NULL, DWMWA_VISIBLE_FRAME_BORDER_THICKNESS, &uval, sizeof(uval));
    ok(hr == E_HANDLE, "got %#lx\n", hr);

    uval = 0;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_VISIBLE_FRAME_BORDER_THICKNESS, &uval, sizeof(uval));
    ok(hr == S_OK, "got %#lx\n", hr);
    pGetDpiForWindow = (void *)GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow");
    if (pGetDpiForWindow)
    {
        UINT dpi = pGetDpiForWindow(hwnd);
        ok(uval == (dpi + 48) / 96, "got thickness %u for dpi %u\n", uval, dpi);
    }

    /* Cloaking (13 / 14) including inherited cloak on owned window */
    dval = 99;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &dval, sizeof(dval));
    ok(hr == S_OK && dval == 0, "hr=%#lx dval=%#lx\n", hr, dval);

    dval = DWM_CLOAKED_APP;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_CLOAKED, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    bval = TRUE;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_CLOAK, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);

    bval = FALSE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAK, &bval, sizeof(bval));
    ok(hr == S_OK && bval == TRUE, "hr=%#lx bval=%d\n", hr, bval);

    dval = 0;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &dval, sizeof(dval));
    ok(hr == S_OK && dval == DWM_CLOAKED_APP, "hr=%#lx dval=%#lx\n", hr, dval);

    dval = 0;
    hr = DwmGetWindowAttribute(owned, DWMWA_CLOAKED, &dval, sizeof(dval));
    ok(hr == S_OK && dval == DWM_CLOAKED_INHERITED, "hr=%#lx dval=%#lx\n", hr, dval);

    bval = FALSE;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_CLOAK, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    dval = 99;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &dval, sizeof(dval));
    ok(hr == S_OK && dval == 0, "hr=%#lx dval=%#lx\n", hr, dval);

    /* NCRenderingPolicy (2) -> NCRenderingEnabled (1) */
    bval = FALSE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_NCRENDERING_ENABLED, &bval, sizeof(bval));
    ok(hr == S_OK && bval == TRUE, "hr=%#lx bval=%d\n", hr, bval);
    hr = DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_ENABLED, &bval, sizeof(bval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    dval = DWMNCRP_DISABLED;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &dval, sizeof(dval));
    ok(hr == S_OK, "got %#lx\n", hr);
    bval = TRUE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_NCRENDERING_ENABLED, &bval, sizeof(bval));
    ok(hr == S_OK && bval == FALSE, "hr=%#lx bval=%d\n", hr, bval);

    dval = DWMNCRP_LAST;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &dval, sizeof(dval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* HostBackdropBrush (17): SET-ONLY, exact 4B */
    bval = TRUE;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_USE_HOSTBACKDROPBRUSH, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    {
        DWORD pair[2] = { 1, 0 };
        hr = DwmSetWindowAttribute(hwnd, DWMWA_USE_HOSTBACKDROPBRUSH, pair, sizeof(pair));
        ok(hr == E_INVALIDARG, "size 8 on attr 17 should fail: got %#lx\n", hr);
    }
    hr = DwmGetWindowAttribute(hwnd, DWMWA_USE_HOSTBACKDROPBRUSH, &bval, sizeof(bval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);

    /* Freeze representation (15): top-level required for Set */
    bval = TRUE;
    hr = DwmSetWindowAttribute(child, DWMWA_FREEZE_REPRESENTATION, &bval, sizeof(bval));
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmSetWindowAttribute(hwnd, DWMWA_FREEZE_REPRESENTATION, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    bval = FALSE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_FREEZE_REPRESENTATION, &bval, sizeof(bval));
    ok(hr == S_OK && bval == TRUE, "hr=%#lx bval=%d\n", hr, bval);

    /* Caption button bounds (5) & Win11 attrs 39/40 */
    hr = DwmGetWindowAttribute(child, DWMWA_CAPTION_BUTTON_BOUNDS, &rc, sizeof(rc));
    ok(hr == E_HANDLE, "got %#lx\n", hr);
    hr = DwmGetWindowAttribute(hwnd, DWMWA_CAPTION_BUTTON_BOUNDS, &rc, sizeof(rc));
    ok(hr == S_OK, "got %#lx\n", hr);

    bval = TRUE;
    hr = DwmSetWindowAttribute(hwnd, DWMWA_REDIRECTIONBITMAP_ALPHA, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    bval = FALSE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_REDIRECTIONBITMAP_ALPHA, &bval, sizeof(bval));
    ok(hr == S_OK && bval == TRUE, "hr=%#lx bval=%d\n", hr, bval);

    bval = TRUE;
    hr = DwmSetWindowAttribute(hwnd, 40, &bval, sizeof(bval));
    ok(hr == S_OK, "got %#lx\n", hr);
    bval = FALSE;
    hr = DwmGetWindowAttribute(hwnd, 40, &bval, sizeof(bval));
    ok(hr == S_OK && bval == TRUE, "hr=%#lx bval=%d\n", hr, bval);

    DestroyWindow(owned);
    DestroyWindow(child);
    DestroyWindow(hwnd);

    /* Destroyed HWND must return E_HANDLE */
    bval = FALSE;
    hr = DwmGetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &bval, sizeof(bval));
    ok(hr == E_HANDLE, "destroyed hwnd got %#lx\n", hr);
}

static void test_other_dwm_apis(void)
{
    HRESULT (WINAPI *pDwmpGetColorizationParameters)(DWM_COLORIZATION_PARAMS *);
    HRESULT (WINAPI *pDwmpSetColorizationParameters)(const DWM_COLORIZATION_PARAMS *, BOOL);
    HRESULT (WINAPI *pDwmpDxgiIsThreadDesktopComposited)(BOOL *);
    HMODULE hdwm = GetModuleHandleA("dwmapi.dll");
    HWND hwnd, hwnd2, child, owned;
    DWORD color = 0, gen = 0;
    BOOL opaque = FALSE, remoting = TRUE, connected = FALSE, comp = FALSE;
    DWM_TAB_WINDOW_REQUIREMENTS req = DWMTWR_NONE;
    MARGINS margins = { 1, 1, 1, 1 };
    DWM_BLURBEHIND bb;
    HTHUMBNAIL thumb = NULL;
    SIZE sz;
    DWM_THUMBNAIL_PROPERTIES props;
    HRESULT hr;

    /* Colorization */
    hr = DwmGetColorizationColor(NULL, &opaque);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetColorizationColor(&color, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetColorizationColor(&color, &opaque);
    ok(hr == S_OK, "got %#lx\n", hr);
    ok(opaque == TRUE, "got opaque %d\n", opaque);

    pDwmpGetColorizationParameters = (void *)GetProcAddress(hdwm, MAKEINTRESOURCEA(127));
    pDwmpSetColorizationParameters = (void *)GetProcAddress(hdwm, MAKEINTRESOURCEA(131));
    pDwmpDxgiIsThreadDesktopComposited = (void *)GetProcAddress(hdwm, "DwmpDxgiIsThreadDesktopComposited");
    ok(pDwmpGetColorizationParameters != NULL, "missing ord 127\n");
    ok(pDwmpSetColorizationParameters != NULL, "missing ord 131\n");
    ok(pDwmpDxgiIsThreadDesktopComposited != NULL, "missing DwmpDxgiIsThreadDesktopComposited\n");

    if (pDwmpGetColorizationParameters)
    {
        DWM_COLORIZATION_PARAMS cp;
        hr = pDwmpGetColorizationParameters(NULL);
        ok(hr == E_INVALIDARG, "got %#lx\n", hr);
        memset(&cp, 0, sizeof(cp));
        hr = pDwmpGetColorizationParameters(&cp);
        ok(hr == S_OK, "got %#lx\n", hr);
        ok(cp.nIntensity <= 100 && cp.clrAfterGlowBalance <= 100 && cp.clrBlurBalance <= 100,
           "invalid balances %lu/%lu/%lu\n", cp.nIntensity, cp.clrAfterGlowBalance, cp.clrBlurBalance);
    }

    if (pDwmpDxgiIsThreadDesktopComposited)
    {
        hr = pDwmpDxgiIsThreadDesktopComposited(NULL);
        ok(hr == E_INVALIDARG, "got %#lx\n", hr);
        hr = pDwmpDxgiIsThreadDesktopComposited(&comp);
        ok(hr == S_OK, "got %#lx\n", hr);
    }

    /* Transport attributes */
    hr = DwmGetTransportAttributes(&remoting, &connected, &gen);
    ok(hr == S_OK, "got %#lx\n", hr);
    ok(remoting == FALSE && connected == TRUE && gen == 1, "rem=%d conn=%d gen=%lu\n", remoting, connected, gen);

    /* Unmet tab requirements */
    hr = DwmGetUnmetTabRequirements(NULL, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmGetUnmetTabRequirements(NULL, &req);
    ok(hr == S_OK && req == DWMTWR_IMPLEMENTED_BY_SYSTEM, "hr=%#lx req=%u\n", hr, req);

    hwnd = CreateWindowW(L"static", L"w1", WS_OVERLAPPEDWINDOW, 10, 10, 200, 150, NULL, NULL, NULL, NULL);
    hwnd2 = CreateWindowW(L"static", L"w2", WS_OVERLAPPEDWINDOW, 40, 40, 180, 120, NULL, NULL, NULL, NULL);
    child = CreateWindowW(L"edit", L"c", WS_CHILD, 0, 0, 50, 30, hwnd, NULL, NULL, NULL);
    owned = CreateWindowW(L"static", L"o", WS_POPUP, 0, 0, 80, 80, hwnd, NULL, NULL, NULL);

    /* ExtendFrameIntoClientArea */
    hr = DwmExtendFrameIntoClientArea(NULL, &margins);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmExtendFrameIntoClientArea(child, &margins);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmExtendFrameIntoClientArea(hwnd, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmExtendFrameIntoClientArea(hwnd, &margins);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* EnableBlurBehindWindow */
    memset(&bb, 0, sizeof(bb));
    hr = DwmEnableBlurBehindWindow(hwnd, NULL);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmEnableBlurBehindWindow(hwnd, &bb);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    bb.dwFlags = 0x8;
    hr = DwmEnableBlurBehindWindow(hwnd, &bb);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    bb.dwFlags = DWM_BB_ENABLE;
    bb.fEnable = TRUE;
    hr = DwmEnableBlurBehindWindow(child, &bb);
    ok(hr == E_INVALIDARG, "got %#lx\n", hr);
    hr = DwmEnableBlurBehindWindow(hwnd, &bb);
    ok(hr == S_OK, "got %#lx\n", hr);

    /* TransitionOwnedWindow */
    hr = DwmTransitionOwnedWindow(hwnd, DWMTRANSITION_OWNEDWINDOW_REPOSITION);
    ok(hr == E_INVALIDARG, "unowned should fail: got %#lx\n", hr);
    hr = DwmTransitionOwnedWindow(child, DWMTRANSITION_OWNEDWINDOW_REPOSITION);
    ok(hr == E_INVALIDARG, "child should fail: got %#lx\n", hr);
    hr = DwmTransitionOwnedWindow(owned, DWMTRANSITION_OWNEDWINDOW_REPOSITION);
    ok(hr == S_OK, "owned should succeed: got %#lx\n", hr);

    /* Thumbnail lifecycle */
    hr = DwmRegisterThumbnail(hwnd, hwnd, &thumb);
    ok(hr == E_INVALIDARG, "same window should fail: got %#lx\n", hr);
    hr = DwmRegisterThumbnail(child, hwnd2, &thumb);
    ok(hr == E_INVALIDARG, "child dest should fail: got %#lx\n", hr);
    hr = DwmRegisterThumbnail(hwnd, hwnd2, &thumb);
    ok(hr == S_OK && thumb != NULL, "hr=%#lx thumb=%p\n", hr, thumb);

    sz.cx = sz.cy = -1;
    hr = DwmQueryThumbnailSourceSize(thumb, &sz);
    ok(hr == S_OK && sz.cx > 0 && sz.cy > 0, "hr=%#lx sz=%ldx%ld\n", hr, sz.cx, sz.cy);

    memset(&props, 0, sizeof(props));
    props.dwFlags = DWM_TNP_VISIBLE | DWM_TNP_OPACITY;
    props.fVisible = TRUE;
    props.opacity = 200;
    hr = DwmUpdateThumbnailProperties(thumb, &props);
    ok(hr == S_OK, "got %#lx\n", hr);

    hr = DwmUnregisterThumbnail(thumb);
    ok(hr == S_OK, "got %#lx\n", hr);
    hr = DwmUnregisterThumbnail(thumb);
    ok(hr == E_INVALIDARG, "double unregister should fail: got %#lx\n", hr);

    /* Gesture & TetherContact (verifies POINT-by-value i386 16-byte stack purge) */
    {
        POINT pt = { 10, 20 };
        DWORD pid = 1;
        hr = DwmRenderGesture(GT_TOUCH_TAP, 1, &pid, &pt);
        ok(hr == S_OK, "DwmRenderGesture got %#lx\n", hr);
        hr = DwmRenderGesture(GT_TOUCH_TAP, 1, NULL, &pt);
        ok(hr == E_INVALIDARG, "DwmRenderGesture NULL got %#lx\n", hr);
        hr = DwmTetherContact(1, TRUE, pt);
        ok(hr == S_OK, "DwmTetherContact got %#lx\n", hr);
        hr = DwmTetherContact(1, FALSE, pt);
        ok(hr == S_OK, "DwmTetherContact(FALSE) got %#lx\n", hr);
    }

    DestroyWindow(owned);
    DestroyWindow(child);
    DestroyWindow(hwnd2);
    DestroyWindow(hwnd);
}

START_TEST(dwmapi)
{
    test_DwmIsCompositionEnabled();
    test_DwmGetCompositionTimingInfo();
    test_DWMWA_EXTENDED_FRAME_BOUNDS();
    test_DwmFlush();
    test_window_attributes();
    test_other_dwm_apis();
}
