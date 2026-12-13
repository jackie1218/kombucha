/*
 * DirectUser UI Engine (duser.dll)
 *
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

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(duser);

#define GADGET_MAGIC 0x44555352u /* 'DUSR' */

struct duser_gadget
{
    DWORD magic;
    DWORD ticket;
    DWORD style;
    DWORD flags;
    RECT rect;
    float center_x;
    float center_y;
    float scale_x;
    float scale_y;
    float rotation;
    void *parent;
    void *proc;
    void *user_data;
    struct duser_gadget *next;
};

static HINSTANCE g_hinst;
static HANDLE g_focus_gadget;
static LONG g_next_ticket = 1;
static LONG g_next_msg_id = 0x100;
static LONG g_next_prop_id = 0x100;
static DWORD g_action_timeslice = 100;
static struct duser_gadget *g_gadgets;

static CRITICAL_SECTION g_cs;
static CRITICAL_SECTION_DEBUG g_cs_debug =
{
    0, 0, &g_cs,
    { &g_cs_debug.ProcessLocksList, &g_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": duser_cs") }
};
static CRITICAL_SECTION g_cs = { &g_cs_debug, -1, 0, 0, 0, 0 };

static const COLORREF std_colors[] =
{
    RGB(0x00, 0x00, 0x00), /* Black */
    RGB(0x80, 0x00, 0x00), /* DarkRed */
    RGB(0x00, 0x80, 0x00), /* DarkGreen */
    RGB(0x80, 0x80, 0x00), /* DarkYellow */
    RGB(0x00, 0x00, 0x80), /* DarkBlue */
    RGB(0x80, 0x00, 0x80), /* DarkMagenta */
    RGB(0x00, 0x80, 0x80), /* DarkCyan */
    RGB(0xc0, 0xc0, 0xc0), /* LightGray */
    RGB(0x80, 0x80, 0x80), /* DarkGray */
    RGB(0xff, 0x00, 0x00), /* Red */
    RGB(0x00, 0xff, 0x00), /* Green */
    RGB(0xff, 0xff, 0x00), /* Yellow */
    RGB(0x00, 0x00, 0xff), /* Blue */
    RGB(0xff, 0x00, 0xff), /* Magenta */
    RGB(0x00, 0xff, 0xff), /* Cyan */
    RGB(0xff, 0xff, 0xff), /* White */
};

static const WCHAR * const std_color_names[] =
{
    L"Black", L"DarkRed", L"DarkGreen", L"DarkYellow",
    L"DarkBlue", L"DarkMagenta", L"DarkCyan", L"LightGray",
    L"DarkGray", L"Red", L"Green", L"Yellow",
    L"Blue", L"Magenta", L"Cyan", L"White",
};

static struct duser_gadget *find_gadget(HANDLE h)
{
    struct duser_gadget *g;

    if (!h)
        return NULL;
    for (g = g_gadgets; g; g = g->next)
    {
        if (g == (struct duser_gadget *)h && g->magic == GADGET_MAGIC)
            return g;
    }
    return NULL;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_hinst = hinst;
        DisableThreadLibraryCalls(hinst);
    }
    return TRUE;
}

void * WINAPI DUserCastHandle(HANDLE h)
{
    struct duser_gadget *g;

    TRACE("(%p)\n", h);
    EnterCriticalSection(&g_cs);
    g = find_gadget(h);
    LeaveCriticalSection(&g_cs);
    return g;
}

BOOL WINAPI DUserDeleteGadget(HANDLE h)
{
    struct duser_gadget **pp, *g;

    TRACE("(%p)\n", h);
    if (!h)
        return FALSE;

    EnterCriticalSection(&g_cs);
    for (pp = &g_gadgets; *pp; pp = &(*pp)->next)
    {
        if (*pp == (struct duser_gadget *)h)
        {
            g = *pp;
            *pp = g->next;
            if (g_focus_gadget == h)
                g_focus_gadget = NULL;
            g->magic = 0;
            LeaveCriticalSection(&g_cs);
            HeapFree(GetProcessHeap(), 0, g);
            return TRUE;
        }
    }
    LeaveCriticalSection(&g_cs);
    return FALSE;
}

HBRUSH WINAPI GetStdColorBrushF(void *color_f)
{
    FIXME("(%p) stub\n", color_f);
    return (HBRUSH)GetStockObject(WHITE_BRUSH);
}

COLORREF WINAPI GetStdColorF(void *color_f, void *p2)
{
    FIXME("(%p, %p) stub\n", color_f, p2);
    return RGB(0, 0, 0);
}

HPEN WINAPI GetStdColorPenF(void *color_f)
{
    FIXME("(%p) stub\n", color_f);
    return (HPEN)GetStockObject(BLACK_PEN);
}

BOOL WINAPI UtilDrawOutlineRect(HDC hdc, const RECT *rc, HBRUSH brush, int thickness)
{
    RECT r;

    TRACE("(%p, %p, %p, %d)\n", hdc, rc, brush, thickness);
    if (!hdc || !rc)
        return FALSE;
    r = *rc;
    FrameRect(hdc, &r, brush ? brush : (HBRUSH)GetStockObject(BLACK_BRUSH));
    return TRUE;
}

BOOL WINAPI AddGadgetMessageHandler(HANDLE hgad, UINT msg, HANDLE handler)
{
    FIXME("(%p, %#x, %p) stub\n", hgad, msg, handler);
    return FALSE;
}

BOOL WINAPI AddLayeredRef(HANDLE hgad)
{
    FIXME("(%p) stub\n", hgad);
    return FALSE;
}

BOOL WINAPI AdjustClipInsideRef(HANDLE hgad, BOOL add)
{
    FIXME("(%p, %d) stub\n", hgad, add);
    return FALSE;
}

BOOL WINAPI AttachWndProcA(HWND hwnd, WNDPROC proc, void *user_data)
{
    FIXME("(%p, %p, %p) stub\n", hwnd, proc, user_data);
    return FALSE;
}

BOOL WINAPI AttachWndProcW(HWND hwnd, WNDPROC proc, void *user_data)
{
    FIXME("(%p, %p, %p) stub\n", hwnd, proc, user_data);
    return FALSE;
}

void WINAPIV AutoTrace(const char *fmt, ...)
{
    TRACE("(%s, ...)\n", debugstr_a(fmt));
}

HRESULT WINAPI BeginHideInputPaneAnimation(void)
{
    FIXME("() stub\n");
    return E_FAIL;
}

HRESULT WINAPI BeginShowInputPaneAnimation(void)
{
    FIXME("() stub\n");
    return E_FAIL;
}

HRESULT WINAPI BuildAnimation(UINT type, int version, void *desc, REFIID riid, void **out)
{
    FIXME("(%u, %d, %p, %s, %p) stub\n", type, version, desc, debugstr_guid(riid), out);
    if (!out)
        return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI BuildDropTarget(HANDLE hgad, HWND hwnd)
{
    FIXME("(%p, %p) stub\n", hgad, hwnd);
    return E_NOTIMPL;
}

HRESULT WINAPI BuildInterpolation(UINT type, int version, REFIID riid, void **out)
{
    FIXME("(%u, %d, %s, %p) stub\n", type, version, debugstr_guid(riid), out);
    if (!out)
        return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI CacheDWriteRenderTarget(void *target)
{
    FIXME("(%p) stub\n", target);
    return E_NOTIMPL;
}

HRESULT WINAPI ChangeCurrentAnimationScenario(DWORD p1, DWORD p2)
{
    FIXME("(%#lx, %#lx) stub\n", p1, p2);
    return S_OK;
}

HRESULT WINAPI ClearPushedOpacitiesFromGadgetTree(HANDLE hgad)
{
    FIXME("(%p) stub\n", hgad);
    return S_OK;
}

HRESULT WINAPI ClearTopmostVisual(HANDLE hgad)
{
    FIXME("(%p) stub\n", hgad);
    return S_OK;
}

HANDLE WINAPI CreateAction(const void *info)
{
    FIXME("(%p) stub\n", info);
    return NULL;
}

HANDLE WINAPI CreateGadget(HANDLE parent, UINT flags, void *proc, void *user_data)
{
    struct duser_gadget *g;

    TRACE("(%p, %#x, %p, %p)\n", parent, flags, proc, user_data);
    g = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*g));
    if (!g)
        return NULL;

    g->magic = GADGET_MAGIC;
    g->ticket = (DWORD)InterlockedIncrement(&g_next_ticket);
    g->flags = flags;
    g->scale_x = 1.0f;
    g->scale_y = 1.0f;
    g->parent = parent;
    g->proc = proc;
    g->user_data = user_data;

    EnterCriticalSection(&g_cs);
    g->next = g_gadgets;
    g_gadgets = g;
    LeaveCriticalSection(&g_cs);
    return g;
}

BOOL WINAPI CustomGadgetHitTestQuery(HANDLE hgad, UINT flags, void *info)
{
    FIXME("(%p, %#x, %p) stub\n", hgad, flags, info);
    return FALSE;
}

void * WINAPI DUserBuildGadget(void *cls, void *args)
{
    FIXME("(%p, %p) stub\n", cls, args);
    return NULL;
}

void * WINAPI DUserCastClass(void *obj, void *cls)
{
    FIXME("(%p, %p) stub\n", obj, cls);
    return NULL;
}

void * WINAPI DUserCastDirect(HANDLE h)
{
    return DUserCastHandle(h);
}

void * WINAPI DUserFindClass(LPCWSTR name, DWORD version)
{
    FIXME("(%s, %lu) stub\n", debugstr_w(name), version);
    return NULL;
}

void WINAPI DUserFlushDeferredMessages(void)
{
    TRACE("()\n");
}

void WINAPI DUserFlushMessages(void)
{
    TRACE("()\n");
}

DWORD WINAPI DUserGetAlphaPRID(void)
{
    return 1;
}

void * WINAPI DUserGetGutsData(void *obj, void *cls)
{
    FIXME("(%p, %p) stub\n", obj, cls);
    return NULL;
}

DWORD WINAPI DUserGetRectPRID(void)
{
    return 2;
}

DWORD WINAPI DUserGetRotatePRID(void)
{
    return 3;
}

DWORD WINAPI DUserGetScalePRID(void)
{
    return 4;
}

BOOL WINAPI DUserInstanceOf(void *obj, void *cls)
{
    FIXME("(%p, %p) stub\n", obj, cls);
    return FALSE;
}

HRESULT WINAPI DUserPostEvent(void *msg, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", msg, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DUserPostMethod(void *msg)
{
    FIXME("(%p) stub\n", msg);
    return E_NOTIMPL;
}

void * WINAPI DUserRegisterGuts(void *info)
{
    FIXME("(%p) stub\n", info);
    return NULL;
}

void * WINAPI DUserRegisterStub(void *info)
{
    FIXME("(%p) stub\n", info);
    return NULL;
}

void * WINAPI DUserRegisterSuper(void *info)
{
    FIXME("(%p) stub\n", info);
    return NULL;
}

HRESULT WINAPI DUserSendEvent(void *msg, DWORD flags)
{
    FIXME("(%p, %#lx) stub\n", msg, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI DUserSendMethod(void *msg)
{
    FIXME("(%p) stub\n", msg);
    return E_NOTIMPL;
}

HRESULT WINAPI DUserStopAnimation(HANDLE hgad, DWORD prid)
{
    FIXME("(%p, %lu) stub\n", hgad, prid);
    return S_OK;
}

HRESULT WINAPI DUserStopPVLAnimation(HANDLE hgad, void *p2, DWORD p3, DWORD p4)
{
    FIXME("(%p, %p, %#lx, %#lx) stub\n", hgad, p2, p3, p4);
    return S_OK;
}

BOOL WINAPI DeleteHandle(HANDLE h)
{
    return DUserDeleteGadget(h);
}

HRESULT WINAPI DestroyPendingDCVisuals(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DetachGadgetVisuals(HANDLE hgad, void *p2, void *p3, void *p4, void *p5, void *p6, void *p7)
{
    FIXME("(%p, %p, %p, %p, %p, %p, %p) stub\n", hgad, p2, p3, p4, p5, p6, p7);
    return E_NOTIMPL;
}

BOOL WINAPI DetachWndProc(HWND hwnd, WNDPROC proc, void *user_data)
{
    FIXME("(%p, %p, %p) stub\n", hwnd, proc, user_data);
    return FALSE;
}

BOOL WINAPI DisableContainerHwnd(HWND hwnd)
{
    FIXME("(%p) stub\n", hwnd);
    return FALSE;
}

BOOL WINAPI DrawGadgetTree(HANDLE hgad, HDC hdc, const RECT *rc, UINT flags)
{
    FIXME("(%p, %p, %p, %#x) stub\n", hgad, hdc, rc, flags);
    return FALSE;
}

HRESULT WINAPI EndInputPaneAnimation(void)
{
    FIXME("() stub\n");
    return E_FAIL;
}

BOOL WINAPI EnsureAnimationsEnabled(void)
{
    TRACE("()\n");
    return FALSE;
}

HRESULT WINAPI EnsureGadgetTransInitialized(void)
{
    TRACE("()\n");
    return S_OK;
}

BOOL WINAPI EnumGadgets(HANDLE hgad, void *callback, void *data, UINT flags)
{
    FIXME("(%p, %p, %p, %#x) stub\n", hgad, callback, data, flags);
    return FALSE;
}

HANDLE WINAPI FindGadgetFromPoint(HANDLE hgad, POINT pt, DWORD style, POINT *out_pt)
{
    FIXME("(%p, (%ld,%ld), %#lx, %p) stub\n", hgad, pt.x, pt.y, style, out_pt);
    if (out_pt)
        *out_pt = pt;
    return NULL;
}

BOOL WINAPI FindGadgetMessages(HANDLE hgad, UINT msg, void *info)
{
    FIXME("(%p, %#x, %p) stub\n", hgad, msg, info);
    return FALSE;
}

HANDLE WINAPI FindGadgetTargetingInfo(HANDLE hgad, POINT pt, DWORD style, POINT *out_pt, void *info)
{
    FIXME("(%p, (%ld,%ld), %#lx, %p, %p) stub\n", hgad, pt.x, pt.y, style, out_pt, info);
    if (out_pt)
        *out_pt = pt;
    return NULL;
}

int WINAPI FindStdColor(LPCWSTR name)
{
    unsigned int i;

    TRACE("(%s)\n", debugstr_w(name));
    if (!name)
        return -1;
    for (i = 0; i < ARRAY_SIZE(std_color_names); i++)
    {
        if (!lstrcmpiW(name, std_color_names[i]))
            return (int)i;
    }
    return -1;
}

HRESULT WINAPI FireGadgetMessages(HANDLE hgad, void *msg, DWORD flags)
{
    FIXME("(%p, %p, %#lx) stub\n", hgad, msg, flags);
    return E_NOTIMPL;
}

HRESULT WINAPI ForwardGadgetMessage(HANDLE hgad, UINT msg, WPARAM wparam, LPARAM lparam, LRESULT *result)
{
    FIXME("(%p, %#x, %Ix, %Ix, %p) stub\n", hgad, msg, wparam, lparam, result);
    if (result)
        *result = 0;
    return E_NOTIMPL;
}

void WINAPI FreeGdiDxInteropStagingBuffer(void)
{
    TRACE("()\n");
}

HRESULT WINAPI GadgetTransCompositionChanged(BOOL composed)
{
    TRACE("(%d)\n", composed);
    return S_OK;
}

HRESULT WINAPI GadgetTransSettingChanged(void)
{
    TRACE("()\n");
    return S_OK;
}

BOOL WINAPI GetActionTimeslice(DWORD *ms)
{
    TRACE("(%p)\n", ms);
    if (!ms)
        return FALSE;
    *ms = g_action_timeslice;
    return TRUE;
}

HRESULT WINAPI GetCachedDWriteRenderTarget(void *p1, void **target)
{
    FIXME("(%p, %p) stub\n", p1, target);
    if (!target)
        return E_POINTER;
    *target = NULL;
    return E_NOTIMPL;
}

HINSTANCE WINAPI GetDUserModule(void)
{
    TRACE("() -> %p\n", g_hinst);
    return g_hinst;
}

void * WINAPI GetDebug(void)
{
    static DWORD dummy_debug[4];
    TRACE("()\n");
    return dummy_debug;
}

HRESULT WINAPI GetFinalAnimatingPosition(HANDLE hgad, void *p2, void *p3)
{
    FIXME("(%p, %p, %p) stub\n", hgad, p2, p3);
    return E_NOTIMPL;
}

HANDLE WINAPI GetGadget(HANDLE hgad, UINT cmd)
{
    struct duser_gadget *g;
    HANDLE res = NULL;

    TRACE("(%p, %u)\n", hgad, cmd);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (g && cmd == 2 /* GG_PARENT */)
        res = g->parent;
    LeaveCriticalSection(&g_cs);
    return res;
}

HRESULT WINAPI GetGadgetAnimation(HANDLE hgad, DWORD prid, REFIID riid, void **out)
{
    FIXME("(%p, %lu, %s, %p) stub\n", hgad, prid, debugstr_guid(riid), out);
    if (!out)
        return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI GetGadgetBitmap(HANDLE hgad, HBITMAP *bitmap, UINT flags)
{
    FIXME("(%p, %p, %#x) stub\n", hgad, bitmap, flags);
    if (bitmap)
        *bitmap = NULL;
    return FALSE;
}

BOOL WINAPI GetGadgetBufferInfo(HANDLE hgad, void *info)
{
    FIXME("(%p, %p) stub\n", hgad, info);
    return FALSE;
}

BOOL WINAPI GetGadgetCenterPoint(HANDLE hgad, float *x, float *y)
{
    struct duser_gadget *g;

    TRACE("(%p, %p, %p)\n", hgad, x, y);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    if (x) *x = g->center_x;
    if (y) *y = g->center_y;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

DWORD WINAPI GetGadgetFlags(HANDLE hgad)
{
    struct duser_gadget *g;
    DWORD flags = 0;

    TRACE("(%p)\n", hgad);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (g)
        flags = g->flags;
    LeaveCriticalSection(&g_cs);
    return flags;
}

HANDLE WINAPI GetGadgetFocus(void)
{
    TRACE("() -> %p\n", g_focus_gadget);
    return g_focus_gadget;
}

BOOL WINAPI GetGadgetLayerInfo(HANDLE hgad, void *info)
{
    FIXME("(%p, %p) stub\n", hgad, info);
    return FALSE;
}

BOOL WINAPI GetGadgetMessageFilter(HANDLE hgad, void *filter)
{
    FIXME("(%p, %p) stub\n", hgad, filter);
    return FALSE;
}

BOOL WINAPI GetGadgetProperty(HANDLE hgad, DWORD prop_id, void **value)
{
    FIXME("(%p, %lu, %p) stub\n", hgad, prop_id, value);
    if (value)
        *value = NULL;
    return FALSE;
}

BOOL WINAPI GetGadgetRect(HANDLE hgad, RECT *rc, UINT flags)
{
    struct duser_gadget *g;

    TRACE("(%p, %p, %#x)\n", hgad, rc, flags);
    if (!rc)
        return FALSE;
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    *rc = g->rect;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI GetGadgetRgn(HANDLE hgad, UINT type, HRGN rgn, UINT flags)
{
    FIXME("(%p, %u, %p, %#x) stub\n", hgad, type, rgn, flags);
    return FALSE;
}

BOOL WINAPI GetGadgetRootInfo(HANDLE hgad, void *info)
{
    FIXME("(%p, %p) stub\n", hgad, info);
    return FALSE;
}

BOOL WINAPI GetGadgetRotation(HANDLE hgad, float *angle)
{
    struct duser_gadget *g;

    TRACE("(%p, %p)\n", hgad, angle);
    if (!angle)
        return FALSE;
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    *angle = g->rotation;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI GetGadgetScale(HANDLE hgad, float *x, float *y)
{
    struct duser_gadget *g;

    TRACE("(%p, %p, %p)\n", hgad, x, y);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    if (x) *x = g->scale_x;
    if (y) *y = g->scale_y;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI GetGadgetSize(HANDLE hgad, SIZE *size)
{
    struct duser_gadget *g;

    TRACE("(%p, %p)\n", hgad, size);
    if (!size)
        return FALSE;
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    size->cx = g->rect.right - g->rect.left;
    size->cy = g->rect.bottom - g->rect.top;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

DWORD WINAPI GetGadgetStyle(HANDLE hgad)
{
    struct duser_gadget *g;
    DWORD style = 0;

    TRACE("(%p)\n", hgad);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (g)
        style = g->style;
    LeaveCriticalSection(&g_cs);
    return style;
}

DWORD WINAPI GetGadgetTicket(HANDLE hgad)
{
    struct duser_gadget *g;
    DWORD ticket = 0;

    TRACE("(%p)\n", hgad);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (g)
        ticket = g->ticket;
    LeaveCriticalSection(&g_cs);
    return ticket;
}

HRESULT WINAPI GetGadgetVisual(DWORD flags, HANDLE hgad, void *p3, void *p4, void **visual)
{
    FIXME("(%#lx, %p, %p, %p, %p) stub\n", flags, hgad, p3, p4, visual);
    if (visual)
        *visual = NULL;
    return E_NOTIMPL;
}

BOOL WINAPI GetMessageExA(MSG *msg, HWND hwnd, UINT min_msg, UINT max_msg)
{
    return GetMessageA(msg, hwnd, min_msg, max_msg);
}

BOOL WINAPI GetMessageExW(MSG *msg, HWND hwnd, UINT min_msg, UINT max_msg)
{
    return GetMessageW(msg, hwnd, min_msg, max_msg);
}

HBRUSH WINAPI GetStdColorBrushI(UINT index)
{
    TRACE("(%u)\n", index);
    return (HBRUSH)GetStockObject(index == 0 ? BLACK_BRUSH : WHITE_BRUSH);
}

COLORREF WINAPI GetStdColorI(UINT index)
{
    TRACE("(%u)\n", index);
    if (index < ARRAY_SIZE(std_colors))
        return std_colors[index];
    return RGB(0, 0, 0);
}

LPCWSTR WINAPI GetStdColorName(UINT index)
{
    TRACE("(%u)\n", index);
    if (index < ARRAY_SIZE(std_color_names))
        return std_color_names[index];
    return NULL;
}

HPEN WINAPI GetStdColorPenI(UINT index)
{
    TRACE("(%u)\n", index);
    return (HPEN)GetStockObject(index == 15 ? WHITE_PEN : BLACK_PEN);
}

HPALETTE WINAPI GetStdPalette(void)
{
    TRACE("()\n");
    return NULL;
}

HRESULT WINAPI InitGadgetComponent(DWORD component)
{
    TRACE("(%#lx)\n", component);
    return S_OK;
}

HANDLE WINAPI InitGadgets(const void *init_info)
{
    TRACE("(%p)\n", init_info);
    return (HANDLE)(ULONG_PTR)1;
}

BOOL WINAPI InvalidateGadget(HANDLE hgad)
{
    TRACE("(%p)\n", hgad);
    return find_gadget(hgad) != NULL;
}

BOOL WINAPI InvalidateLayeredDescendants(HANDLE hgad)
{
    TRACE("(%p)\n", hgad);
    return find_gadget(hgad) != NULL;
}

BOOL WINAPI IsGadgetParentChainStyle(HANDLE hgad, DWORD style, BOOL *result, DWORD flags)
{
    FIXME("(%p, %#lx, %p, %#lx) stub\n", hgad, style, result, flags);
    if (result)
        *result = FALSE;
    return FALSE;
}

BOOL WINAPI IsInsideContext(HANDLE ctx)
{
    TRACE("(%p)\n", ctx);
    return ctx != NULL;
}

BOOL WINAPI IsStartDelete(HANDLE hgad, BOOL *deleting)
{
    TRACE("(%p, %p)\n", hgad, deleting);
    if (deleting)
        *deleting = FALSE;
    return find_gadget(hgad) != NULL;
}

HANDLE WINAPI LookupGadgetTicket(DWORD ticket)
{
    struct duser_gadget *g;

    TRACE("(%lu)\n", ticket);
    if (!ticket)
        return NULL;
    EnterCriticalSection(&g_cs);
    for (g = g_gadgets; g; g = g->next)
    {
        if (g->ticket == ticket)
        {
            LeaveCriticalSection(&g_cs);
            return g;
        }
    }
    LeaveCriticalSection(&g_cs);
    return NULL;
}

BOOL WINAPI MapGadgetPoints(HANDLE from, HANDLE to, POINT *pts, int count)
{
    FIXME("(%p, %p, %p, %d) stub\n", from, to, pts, count);
    return FALSE;
}

BOOL WINAPI PeekMessageExA(MSG *msg, HWND hwnd, UINT min_msg, UINT max_msg, UINT remove_msg)
{
    return PeekMessageA(msg, hwnd, min_msg, max_msg, remove_msg);
}

BOOL WINAPI PeekMessageExW(MSG *msg, HWND hwnd, UINT min_msg, UINT max_msg, UINT remove_msg)
{
    return PeekMessageW(msg, hwnd, min_msg, max_msg, remove_msg);
}

UINT WINAPI RegisterGadgetMessage(const GUID *guid)
{
    TRACE("(%s)\n", debugstr_guid(guid));
    if (!guid)
        return 0;
    return (UINT)InterlockedIncrement(&g_next_msg_id);
}

UINT WINAPI RegisterGadgetMessageString(LPCWSTR name)
{
    TRACE("(%s)\n", debugstr_w(name));
    if (!name)
        return 0;
    return (UINT)InterlockedIncrement(&g_next_msg_id);
}

DWORD WINAPI RegisterGadgetProperty(const GUID *guid)
{
    TRACE("(%s)\n", debugstr_guid(guid));
    if (!guid)
        return 0;
    return (DWORD)InterlockedIncrement(&g_next_prop_id);
}

HRESULT WINAPI ReleaseDetachedObjects(void *p1, DWORD p2)
{
    FIXME("(%p, %#lx) stub\n", p1, p2);
    return S_OK;
}

BOOL WINAPI ReleaseLayeredRef(HANDLE hgad)
{
    FIXME("(%p) stub\n", hgad);
    return FALSE;
}

BOOL WINAPI ReleaseMouseCapture(HANDLE hgad)
{
    TRACE("(%p)\n", hgad);
    return ReleaseCapture();
}

HRESULT WINAPI RemoveClippingImmunityFromVisual(HANDLE hgad)
{
    FIXME("(%p) stub\n", hgad);
    return S_OK;
}

BOOL WINAPI RemoveGadgetMessageHandler(HANDLE hgad, UINT msg, HANDLE handler)
{
    FIXME("(%p, %#x, %p) stub\n", hgad, msg, handler);
    return FALSE;
}

BOOL WINAPI RemoveGadgetProperty(HANDLE hgad, DWORD prop_id)
{
    FIXME("(%p, %lu) stub\n", hgad, prop_id);
    return FALSE;
}

HRESULT WINAPI ResetDUserDevice(void *device)
{
    FIXME("(%p) stub\n", device);
    return S_OK;
}

HRESULT WINAPI ScheduleGadgetTransitions(DWORD p1, DWORD p2, void *p3, void *p4, void *p5)
{
    FIXME("(%#lx, %#lx, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return E_NOTIMPL;
}

BOOL WINAPI SetActionTimeslice(DWORD ms)
{
    TRACE("(%lu)\n", ms);
    g_action_timeslice = ms;
    return TRUE;
}

HRESULT WINAPI SetAtlasingHints(HANDLE hgad, DWORD p2, DWORD p3, DWORD p4, DWORD p5, DWORD p6)
{
    FIXME("(%p, %#lx, %#lx, %#lx, %#lx, %#lx) stub\n", hgad, p2, p3, p4, p5, p6);
    return S_OK;
}

BOOL WINAPI SetGadgetBufferInfo(HANDLE hgad, const void *info)
{
    FIXME("(%p, %p) stub\n", hgad, info);
    return FALSE;
}

BOOL WINAPI SetGadgetCenterPoint(HANDLE hgad, float x, float y)
{
    struct duser_gadget *g;

    TRACE("(%p, %f, %f)\n", hgad, x, y);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->center_x = x;
    g->center_y = y;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI SetGadgetFillF(HANDLE hgad, const void *fill)
{
    FIXME("(%p, %p) stub\n", hgad, fill);
    return FALSE;
}

BOOL WINAPI SetGadgetFillI(HANDLE hgad, HBRUSH brush, BYTE alpha, int width, int height)
{
    FIXME("(%p, %p, %u, %d, %d) stub\n", hgad, brush, alpha, width, height);
    return FALSE;
}

BOOL WINAPI SetGadgetFlags(HANDLE hgad, DWORD flags, DWORD mask)
{
    struct duser_gadget *g;

    TRACE("(%p, %#lx, %#lx)\n", hgad, flags, mask);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->flags = (g->flags & ~mask) | (flags & mask);
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI SetGadgetFocus(HANDLE hgad)
{
    TRACE("(%p)\n", hgad);
    g_focus_gadget = hgad;
    return TRUE;
}

BOOL WINAPI SetGadgetFocusEx(HANDLE hgad, DWORD flags)
{
    TRACE("(%p, %#lx)\n", hgad, flags);
    g_focus_gadget = hgad;
    return TRUE;
}

BOOL WINAPI SetGadgetLayerInfo(HANDLE hgad, const void *info)
{
    FIXME("(%p, %p) stub\n", hgad, info);
    return FALSE;
}

BOOL WINAPI SetGadgetMessageFilter(HANDLE hgad, void *cookie, DWORD filter, DWORD mask)
{
    FIXME("(%p, %p, %#lx, %#lx) stub\n", hgad, cookie, filter, mask);
    return FALSE;
}

BOOL WINAPI SetGadgetOrder(HANDLE hgad, HANDLE sibling, UINT cmd)
{
    FIXME("(%p, %p, %u) stub\n", hgad, sibling, cmd);
    return FALSE;
}

BOOL WINAPI SetGadgetParent(HANDLE hgad, HANDLE parent, HANDLE sibling, UINT cmd)
{
    struct duser_gadget *g;

    TRACE("(%p, %p, %p, %u)\n", hgad, parent, sibling, cmd);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->parent = parent;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI SetGadgetProperty(HANDLE hgad, DWORD prop_id, void *value)
{
    FIXME("(%p, %lu, %p) stub\n", hgad, prop_id, value);
    return FALSE;
}

BOOL WINAPI SetGadgetRect(HANDLE hgad, int x, int y, int cx, int cy, UINT flags)
{
    struct duser_gadget *g;

    TRACE("(%p, %d, %d, %d, %d, %#x)\n", hgad, x, y, cx, cy, flags);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->rect.left = x;
    g->rect.top = y;
    g->rect.right = x + cx;
    g->rect.bottom = y + cy;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI SetGadgetRootInfo(HANDLE hgad, const void *info)
{
    FIXME("(%p, %p) stub\n", hgad, info);
    return FALSE;
}

BOOL WINAPI SetGadgetRotation(HANDLE hgad, float angle)
{
    struct duser_gadget *g;

    TRACE("(%p, %f)\n", hgad, angle);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->rotation = angle;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI SetGadgetScale(HANDLE hgad, float x, float y)
{
    struct duser_gadget *g;

    TRACE("(%p, %f, %f)\n", hgad, x, y);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->scale_x = x;
    g->scale_y = y;
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

BOOL WINAPI SetGadgetStyle(HANDLE hgad, DWORD style, DWORD mask)
{
    struct duser_gadget *g;

    TRACE("(%p, %#lx, %#lx)\n", hgad, style, mask);
    EnterCriticalSection(&g_cs);
    g = find_gadget(hgad);
    if (!g)
    {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    g->style = (g->style & ~mask) | (style & mask);
    LeaveCriticalSection(&g_cs);
    return TRUE;
}

HRESULT WINAPI SetHardwareDeviceUsage(DWORD usage)
{
    TRACE("(%#lx)\n", usage);
    return S_OK;
}

HRESULT WINAPI SetMinimumDCompVersion(DWORD version)
{
    TRACE("(%#lx)\n", version);
    return S_OK;
}

void WINAPI SetRestoreCachedLayeredRefFlag(BOOL enable)
{
    TRACE("(%d)\n", enable);
}

HRESULT WINAPI SetTransitionVisualProperties(HANDLE hgad, const void *props, DWORD count)
{
    FIXME("(%p, %p, %lu) stub\n", hgad, props, count);
    return E_NOTIMPL;
}

BOOL WINAPI SetWindowResizeFlag(HWND hwnd, BOOL resizing)
{
    TRACE("(%p, %d)\n", hwnd, resizing);
    return hwnd != NULL;
}

void WINAPI UnregisterGadgetMessage(const GUID *guid)
{
    TRACE("(%s)\n", debugstr_guid(guid));
}

void WINAPI UnregisterGadgetMessageString(LPCWSTR name)
{
    TRACE("(%s)\n", debugstr_w(name));
}

void WINAPI UnregisterGadgetProperty(const GUID *guid)
{
    TRACE("(%s)\n", debugstr_guid(guid));
}

HFONT WINAPI UtilBuildFont(LPCWSTR face, int height, DWORD flags, HDC hdc)
{
    TRACE("(%s, %d, %#lx, %p)\n", debugstr_w(face), height, flags, hdc);
    return CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

BOOL WINAPI UtilDrawBlendRect(HDC hdc, const RECT *rc, HBRUSH brush, BYTE alpha, int width, int height)
{
    FIXME("(%p, %p, %p, %u, %d, %d) stub\n", hdc, rc, brush, alpha, width, height);
    return FALSE;
}

COLORREF WINAPI UtilGetColor(void *p1, void *p2)
{
    FIXME("(%p, %p) stub\n", p1, p2);
    return RGB(0, 0, 0);
}

BOOL WINAPI UtilSetBackground(void *p1, void *p2)
{
    FIXME("(%p, %p) stub\n", p1, p2);
    return FALSE;
}

BOOL WINAPI WaitMessageEx(void)
{
    return WaitMessage();
}
