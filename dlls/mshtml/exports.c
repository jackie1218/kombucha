/*
 * Clean-room Win11 mshtml.dll exports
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

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "winuser.h"
#include "ole2.h"
#include "mshtml_private.h"
#include "mshtmhst.h"
#include "ocidl.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mshtml);

static const struct
{
    const WCHAR *name;
    COLORREF color;
} named_colors[] =
{
    { L"aqua",    RGB(0x00, 0xff, 0xff) },
    { L"black",   RGB(0x00, 0x00, 0x00) },
    { L"blue",    RGB(0x00, 0x00, 0xff) },
    { L"fuchsia", RGB(0xff, 0x00, 0xff) },
    { L"gray",    RGB(0x80, 0x80, 0x80) },
    { L"green",   RGB(0x00, 0x80, 0x00) },
    { L"lime",    RGB(0x00, 0xff, 0x00) },
    { L"maroon",  RGB(0x80, 0x00, 0x00) },
    { L"navy",    RGB(0x00, 0x00, 0x80) },
    { L"olive",   RGB(0x80, 0x80, 0x00) },
    { L"orange",  RGB(0xff, 0xa5, 0x00) },
    { L"purple",  RGB(0x80, 0x00, 0x80) },
    { L"red",     RGB(0xff, 0x00, 0x00) },
    { L"silver",  RGB(0xc0, 0xc0, 0xc0) },
    { L"teal",    RGB(0x00, 0x80, 0x80) },
    { L"white",   RGB(0xff, 0xff, 0xff) },
    { L"yellow",  RGB(0xff, 0xff, 0x00) },
};

static int hex_nibble(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

/***********************************************************************
 *      ClearPhishingFilterData (mshtml.@)
 */
void WINAPI ClearPhishingFilterData(HWND hwnd, HINSTANCE hinst, LPCSTR cmdline, int show)
{
    FIXME("(%p, %p, %s, %d)\n", hwnd, hinst, debugstr_a(cmdline), show);
}

/***********************************************************************
 *      ConvertAndEscapePostData (mshtml.@)
 */
HRESULT WINAPI ConvertAndEscapePostData(LPCSTR data, DWORD flags, LPSTR *out_data)
{
    size_t len;
    LPSTR buf;

    FIXME("(%s, %#lx, %p)\n", debugstr_a(data), flags, out_data);

    if (!out_data) return E_POINTER;
    *out_data = NULL;
    if (!data) return E_INVALIDARG;

    len = strlen(data);
    if (!(buf = CoTaskMemAlloc(len + 1)))
        return E_OUTOFMEMORY;
    memcpy(buf, data, len + 1);
    *out_data = buf;
    return S_OK;
}

/***********************************************************************
 *      CreateCoreWebView (mshtml.@)
 */
HRESULT WINAPI CreateCoreWebView(void *arg1, void **out)
{
    FIXME("(%p, %p)\n", arg1, out);
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      CreateHTMLPropertyPage (mshtml.@)
 */
HRESULT WINAPI CreateHTMLPropertyPage(IMoniker *moniker, IPropertyPage **page_out)
{
    FIXME("(%p, %p)\n", moniker, page_out);
    if (!page_out) return E_POINTER;
    *page_out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      DllEnumClassObjects (mshtml.@)
 */
HRESULT WINAPI DllEnumClassObjects(int index, CLSID *clsid, IUnknown **unk_out)
{
    TRACE("(%d, %p, %p)\n", index, clsid, unk_out);
    if (unk_out) *unk_out = NULL;
    if (index < 0) return S_FALSE;
    return S_FALSE;
}

/***********************************************************************
 *      GetColorValueFromString (mshtml.@)
 */
HRESULT WINAPI GetColorValueFromString(LPCWSTR str, BOOL strict_css, BOOL allow_system,
        COLORREF *color_out)
{
    unsigned int i;
    size_t len;

    TRACE("(%s, %d, %d, %p)\n", debugstr_w(str), strict_css, allow_system, color_out);

    if (!str || !color_out) return E_INVALIDARG;

    while (*str == ' ' || *str == '\t') str++;
    len = wcslen(str);

    if (str[0] == '#')
    {
        if (len == 7)
        {
            int r1 = hex_nibble(str[1]), r2 = hex_nibble(str[2]);
            int g1 = hex_nibble(str[3]), g2 = hex_nibble(str[4]);
            int b1 = hex_nibble(str[5]), b2 = hex_nibble(str[6]);
            if (r1 >= 0 && r2 >= 0 && g1 >= 0 && g2 >= 0 && b1 >= 0 && b2 >= 0)
            {
                *color_out = RGB((r1 << 4) | r2, (g1 << 4) | g2, (b1 << 4) | b2);
                return S_OK;
            }
        }
        else if (len == 4)
        {
            int r = hex_nibble(str[1]), g = hex_nibble(str[2]), b = hex_nibble(str[3]);
            if (r >= 0 && g >= 0 && b >= 0)
            {
                *color_out = RGB((r << 4) | r, (g << 4) | g, (b << 4) | b);
                return S_OK;
            }
        }
        return E_INVALIDARG;
    }

    for (i = 0; i < ARRAY_SIZE(named_colors); i++)
    {
        if (!wcsicmp(str, named_colors[i].name))
        {
            *color_out = named_colors[i].color;
            return S_OK;
        }
    }
    return E_INVALIDARG;
}

/***********************************************************************
 *      GetWebPlatformObject (mshtml.@)
 */
HRESULT WINAPI GetWebPlatformObject(DWORD arg1, DWORD arg2, REFIID riid, void **out)
{
    FIXME("(%#lx, %#lx, %s, %p)\n", arg1, arg2, debugstr_guid(riid), out);
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOINTERFACE;
}

/***********************************************************************
 *      IEIsXMLNSRegistered (mshtml.@)
 */
HRESULT WINAPI IEIsXMLNSRegistered(LPCWSTR xmlns, BOOL *registered)
{
    TRACE("(%s, %p)\n", debugstr_w(xmlns), registered);
    if (!xmlns || !registered) return E_INVALIDARG;
    *registered = FALSE;
    return S_OK;
}

/***********************************************************************
 *      IERegisterXMLNS (mshtml.@)
 */
HRESULT WINAPI IERegisterXMLNS(LPCWSTR xmlns, LPCWSTR clsid, LPCWSTR progid,
        DWORD arg4, DWORD arg5, DWORD arg6)
{
    FIXME("(%s, %s, %s, %#lx, %#lx, %#lx)\n", debugstr_w(xmlns), debugstr_w(clsid),
            debugstr_w(progid), arg4, arg5, arg6);
    if (!xmlns) return E_INVALIDARG;
    return E_NOTIMPL;
}

/***********************************************************************
 *      InitializeLocalHtmlEngine (mshtml.@)
 */
HRESULT WINAPI InitializeLocalHtmlEngine(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *      UninitializeLocalHtmlEngine (mshtml.@)
 */
HRESULT WINAPI UninitializeLocalHtmlEngine(void)
{
    TRACE("()\n");
    return S_OK;
}

/***********************************************************************
 *      MatchExactGetIDsOfNames (mshtml.@)
 */
HRESULT WINAPI MatchExactGetIDsOfNames(ITypeInfo *type_info, REFIID riid, LPOLESTR *names,
        UINT count, LCID lcid, DISPID *dispids, BOOL case_sensitive)
{
    TRACE("(%p, %s, %p, %u, %#lx, %p, %d)\n", type_info, debugstr_guid(riid), names,
            count, lcid, dispids, case_sensitive);

    if (!type_info || !names || !dispids) return E_INVALIDARG;
    if (!IsEqualGUID(riid, &IID_NULL)) return DISP_E_UNKNOWNINTERFACE;
    return ITypeInfo_GetIDsOfNames(type_info, names, count, dispids);
}

/***********************************************************************
 *      ShowHTMLDialogEx (mshtml.@)
 */
HRESULT WINAPI ShowHTMLDialogEx(HWND hwnd_parent, IMoniker *moniker, DWORD dialog_flags,
        VARIANT *arg_in, WCHAR *options, VARIANT *arg_out)
{
    TRACE("(%p, %p, %#lx, %p, %s, %p)\n", hwnd_parent, moniker, dialog_flags, arg_in,
            debugstr_w(options), arg_out);
    return ShowHTMLDialog(hwnd_parent, moniker, arg_in, options, arg_out);
}

/***********************************************************************
 *      ShowModalDialog (mshtml.@)
 */
HRESULT WINAPI ShowModalDialog(HWND hwnd_parent, IMoniker *moniker, VARIANT *arg_in,
        WCHAR *options, VARIANT *arg_out)
{
    TRACE("(%p, %p, %p, %s, %p)\n", hwnd_parent, moniker, arg_in, debugstr_w(options), arg_out);
    return ShowHTMLDialog(hwnd_parent, moniker, arg_in, options, arg_out);
}

/***********************************************************************
 *      ShowModelessHTMLDialog (mshtml.@)
 */
HRESULT WINAPI ShowModelessHTMLDialog(HWND hwnd_parent, IMoniker *moniker, VARIANT *arg_in,
        VARIANT *options, IHTMLWindow2 **window_out)
{
    FIXME("(%p, %p, %p, %p, %p)\n", hwnd_parent, moniker, arg_in, options, window_out);
    if (window_out) *window_out = NULL;
    return E_NOTIMPL;
}

/***********************************************************************
 *      TravelLogCreateInstance (mshtml.@)
 */
HRESULT WINAPI TravelLogCreateInstance(IUnknown *outer, REFIID riid, void **out,
        DWORD flags, DWORD reserved)
{
    FIXME("(%p, %s, %p, %#lx, %#lx)\n", outer, debugstr_guid(riid), out, flags, reserved);
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOINTERFACE;
}

/***********************************************************************
 *      TravelLogStgCreateInstance (mshtml.@)
 */
HRESULT WINAPI TravelLogStgCreateInstance(DWORD arg1, IUnknown *arg2, void **out)
{
    FIXME("(%#lx, %p, %p)\n", arg1, arg2, out);
    if (!out) return E_POINTER;
    *out = NULL;
    return E_NOINTERFACE;
}
