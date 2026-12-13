/*
 * Windows Error Reporting UI (werui.dll)
 *
 * Copyright 2026 Wine contributors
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
#include "winuser.h"
#include "commctrl.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(werui);

#define WERUI_CTX_MAGIC 0x57554943u /* 'WUIC' */

struct werui_context
{
    DWORD magic;
    HANDLE report;
    DWORD ui_type;
    DWORD state;
    DWORD user_selection;
    ULONGLONG progress_current;
    ULONGLONG progress_total;
    BOOL started;
    BOOL terminated;
};

static struct werui_context *validate_werui_ctx(PVOID handle)
{
    struct werui_context *ctx = handle;
    if (!ctx || ctx->magic != WERUI_CTX_MAGIC)
        return NULL;
    return ctx;
}

HRESULT WINAPI WerUICreate(HANDLE report, DWORD ui_type, PVOID arg3, PVOID arg4,
                           PVOID arg5, PVOID arg6, PVOID arg7, PVOID *ui_handle)
{
    struct werui_context *ctx;

    TRACE("(%p, %#lx, %p, %p, %p, %p, %p, %p)\n",
          report, ui_type, arg3, arg4, arg5, arg6, arg7, ui_handle);

    if (!report || !ui_handle)
        return E_INVALIDARG;

    *ui_handle = NULL;

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
        return E_OUTOFMEMORY;

    ctx->magic = WERUI_CTX_MAGIC;
    ctx->report = report;
    ctx->ui_type = ui_type;
    *ui_handle = ctx;
    return S_OK;
}

HRESULT WINAPI WerUIDelete(PVOID ui_handle)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    TRACE("(%p)\n", ui_handle);

    if (!ctx)
        return E_INVALIDARG;

    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
    return S_OK;
}

HRESULT WINAPI WerUIGetUserSelection(PVOID ui_handle, DWORD *selection)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    TRACE("(%p, %p)\n", ui_handle, selection);

    if (!ctx || !selection)
        return E_INVALIDARG;

    *selection = ctx->user_selection;
    return S_OK;
}

HRESULT WINAPI WerUIPromptForSecondLevel(PVOID ui_handle, DWORD *selection)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    FIXME("(%p, %p) stub\n", ui_handle, selection);

    if (!ctx || !selection)
        return E_INVALIDARG;

    *selection = 0;
    return S_OK;
}

HRESULT WINAPI WerUIPromptUser(HANDLE report, DWORD flags, PVOID context, DWORD *selection)
{
    FIXME("(%p, %#lx, %p, %p) stub\n", report, flags, context, selection);

    if (!report || !context || !selection)
        return E_INVALIDARG;

    *selection = 0;
    return S_OK;
}

HRESULT WINAPI WerUIReportSilentProcessExit(int argc, LPWSTR *argv)
{
    FIXME("(%d, %p) stub\n", argc, argv);

    if (argc <= 0 || !argv)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WerUIShowUpsell(PVOID ui_handle, PVOID upsell_info)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    FIXME("(%p, %p) stub\n", ui_handle, upsell_info);

    if (!ctx)
        return E_INVALIDARG;

    return S_OK;
}

HRESULT WINAPI WerUIStart(PVOID ui_handle, DWORD flags)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    TRACE("(%p, %#lx)\n", ui_handle, flags);

    if (!ctx)
        return E_INVALIDARG;

    ctx->started = TRUE;
    return S_OK;
}

HRESULT WINAPI WerUITerminate(PVOID ui_handle)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    TRACE("(%p)\n", ui_handle);

    if (!ctx)
        return E_INVALIDARG;

    ctx->terminated = TRUE;
    return S_OK;
}

HRESULT WINAPI WerUIUpdateStateProgress(PVOID ui_handle, DWORD state, ULONGLONG current, ULONGLONG total)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    TRACE("(%p, %#lx, %I64u, %I64u)\n", ui_handle, state, current, total);

    if (!ctx)
        return E_INVALIDARG;

    ctx->state = state;
    ctx->progress_current = current;
    ctx->progress_total = total;
    return S_OK;
}

HRESULT WINAPI WerUIUpdateUIForState(PVOID ui_handle, DWORD state)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    TRACE("(%p, %#lx)\n", ui_handle, state);

    if (!ctx)
        return E_INVALIDARG;

    ctx->state = state;
    return S_OK;
}

HRESULT WINAPI WerUIWaitForUserAction(PVOID ui_handle)
{
    struct werui_context *ctx = validate_werui_ctx(ui_handle);

    FIXME("(%p) stub\n", ui_handle);

    if (!ctx)
        return E_INVALIDARG;

    return S_OK;
}

BOOL WINAPI WerUIpCheckWindow(HWND hwnd)
{
    TRACE("(%p)\n", hwnd);

    if (!hwnd)
        return FALSE;

    return IsWindow(hwnd);
}

LRESULT WINAPI WerUIpDefSubclassProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    TRACE("(%p, %#x, %#Ix, %#Ix)\n", hwnd, msg, wparam, lparam);
    return DefSubclassProc(hwnd, msg, wparam, lparam);
}

void WINAPI WerUIpHeadlessOrImersive(PVOID context, DWORD *flags)
{
    FIXME("(%p, %p) stub\n", context, flags);

    if (!flags)
        return;

    if (!context)
        *flags |= 0x80000000u;
}

BOOL WINAPI WerUIpRemoveWindowSubclass(HWND hwnd, SUBCLASSPROC proc)
{
    TRACE("(%p, %p)\n", hwnd, proc);
    return RemoveWindowSubclass(hwnd, proc, 0);
}

void WINAPI WerUIpSetWindowSubclass(BOOL *result, HWND hwnd, SUBCLASSPROC proc, DWORD_PTR ref_data)
{
    BOOL ok;

    TRACE("(%p, %p, %p, %#Ix)\n", result, hwnd, proc, ref_data);

    ok = SetWindowSubclass(hwnd, proc, 0, ref_data);
    if (result)
        *result = ok;
}

HRESULT WINAPI WerUIpTaskDialogIndirect(const void *config)
{
    FIXME("(%p) stub\n", config);

    if (!config)
        return E_INVALIDARG;

    return E_NOTIMPL;
}

HRESULT WINAPI WerUIpUIHandleWERWindowMsg(PVOID ui_handle, UINT msg, WPARAM wparam)
{
    FIXME("(%p, %#x, %#Ix) stub\n", ui_handle, msg, wparam);

    if (!ui_handle)
        return E_INVALIDARG;

    return S_OK;
}
