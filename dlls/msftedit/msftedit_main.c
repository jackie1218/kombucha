/*
 * msftedit main file
 *
 * Copyright (C) 2008 Rico Schüller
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
 *
 */

#include <stdarg.h>

#define COBJMACROS

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "wingdi.h"
#include "winuser.h"
#include "richedit.h"
#include "imm.h"
#include "oleidl.h"
#include "initguid.h"
#include "textserv.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msftedit);

DEFINE_GUID(IID_ITextDocument2, 0xc241f5e0, 0x7206, 0x11d8, 0xa2, 0xc7, 0x00, 0xa0, 0xd1, 0xd6, 0xc6, 0xb3);
DEFINE_GUID(IID_ITextServices2, 0x8d33f741, 0xcf58, 0x11ce, 0xa8, 0x9d, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5);
DEFINE_GUID(IID_IRicheditWindowlessAccessibility, 0x983e572d, 0x20cd, 0x460b, 0x91, 0x04, 0x83, 0x11, 0x15, 0x92, 0xdd, 0x10);
DEFINE_GUID(IID_IRicheditUiaOverrides, 0xf2fb5cc0, 0xb5a9, 0x437f, 0x9b, 0xa2, 0x47, 0x63, 0x20, 0x82, 0x26, 0x9f);
DEFINE_GUID(IID_IRicheditUiaNotificationOverrides, 0xa6bf39f8, 0x11de, 0x48ea, 0x87, 0x80, 0x99, 0x50, 0xbc, 0x13, 0x94, 0x9d);

static LONG oleinit_check_disabled;
static void *custom_textout_handler;
static DWORD custom_textout_flags;
static void *dpi_calc_override;

/***********************************************************************
 * DllMain.
 */
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    static HMODULE richedit;

    switch(reason)
    {
    case DLL_PROCESS_ATTACH:
        /* explicitly load riched20 since it creates the window classes at dll attach time */
        richedit = LoadLibraryW( L"riched20.dll" );
        DisableThreadLibraryCalls(inst);
        break;
    case DLL_PROCESS_DETACH:
        FreeLibrary( richedit );
        break;
    }
    return TRUE;
}

void WINAPI DisableOleinitCheck(void)
{
    LONG prev = InterlockedExchange(&oleinit_check_disabled, 1);
    TRACE("(prev=%ld)\n", prev);
}

HRESULT WINAPI SetCustomTextOutHandlerEx(void **handler, DWORD flags)
{
    TRACE("(%p, %#lx) prev=%p/%#lx\n", handler, flags, custom_textout_handler, custom_textout_flags);
    if (!handler) return E_INVALIDARG;
    custom_textout_handler = *handler;
    custom_textout_flags = flags;
    return S_OK;
}

LRESULT WINAPI RichEditWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    static WNDPROC richedit_proc;

    if (!richedit_proc)
    {
        WNDCLASSW wc;
        if (GetClassInfoW(NULL, MSFTEDIT_CLASS, &wc) && wc.lpfnWndProc != RichEditWndProc)
            richedit_proc = wc.lpfnWndProc;
    }

    if (richedit_proc)
        return richedit_proc(hwnd, msg, wparam, lparam);

    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

HRESULT WINAPI DllGetActivationFactory(void *class_id, void **factory)
{
    FIXME("(%p, %p): stub\n", class_id, factory);
    if (!factory) return E_INVALIDARG;
    *factory = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI ShutdownTextServices(IUnknown *unk)
{
    IUnknown *ts = NULL;
    static const GUID iid_text_services = { 0x8d33f740, 0xcf58, 0x11ce, { 0xa8, 0x9d, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5 } };
    HRESULT hr;

    TRACE("(%p)\n", unk);
    if (!unk) return E_INVALIDARG;

    hr = IUnknown_QueryInterface(unk, &iid_text_services, (void **)&ts);
    if (FAILED(hr)) return E_INVALIDARG;
    IUnknown_Release(ts);
    return S_OK;
}

HRESULT WINAPI SetTextServicesDpiCalculationOverride(void *callback, void *reserved)
{
    TRACE("(%p, %p)\n", callback, reserved);
    if (!callback) return E_FAIL;
    if (dpi_calc_override) return E_FAIL;
    dpi_calc_override = callback;
    return S_OK;
}

HRESULT WINAPI MathBuildUp(void *range, void *text_services, LONG flags)
{
    FIXME("(%p, %p, %#lx): stub\n", range, text_services, flags);
    if (!range) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MathBuildDown(void *range, void *text_services, LONG flags)
{
    FIXME("(%p, %p, %#lx): stub\n", range, text_services, flags);
    if (!range) return E_INVALIDARG;
    return E_NOTIMPL;
}

HRESULT WINAPI MathTranslate(void *bstr, LONG flags)
{
    FIXME("(%p, %#lx): stub\n", bstr, flags);
    if (!bstr) return E_INVALIDARG;
    return E_NOTIMPL;
}

/* Mathematical Alphanumeric Symbols (U+1D400..U+1D7FF) basic conversion */
BYTE WINAPI GetMathAlphanumericCode(DWORD ch, WCHAR *out_char)
{
    DWORD offset, block, idx;

    TRACE("(%#lx, %p)\n", ch, out_char);
    if (out_char) *out_char = 0;

    if (ch >= 0x1d400 && ch <= 0x1d6a3)
    {
        offset = ch - 0x1d400;
        block = offset / 52;
        idx = offset % 52;
        if (out_char)
            *out_char = (WCHAR)(idx < 26 ? ('A' + idx) : ('a' + (idx - 26)));
        return (BYTE)(block + 1);
    }
    if (ch >= 0x1d7ce && ch <= 0x1d7ff)
    {
        offset = ch - 0x1d7ce;
        block = offset / 10;
        idx = offset % 10;
        if (out_char)
            *out_char = (WCHAR)('0' + idx);
        return (BYTE)(block + 1);
    }
    return 0;
}

DWORD WINAPI GetMathAlphanumeric(DWORD ch, DWORD style)
{
    TRACE("(%#lx, %#lx)\n", ch, style);
    if (!style) return ch;
    return ch;
}
