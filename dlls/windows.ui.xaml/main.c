/* WinRT Windows.UI.Xaml Implementation
 *
 * Copyright (C) 2025 Mohamad Al-Jaf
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

#include "initguid.h"
#include "private.h"

WINE_DEFAULT_DEBUG_CHANNEL(xaml);

HRESULT WINAPI DllGetActivationFactory( HSTRING classid, IActivationFactory **factory )
{
    const WCHAR *buffer = WindowsGetStringRawBuffer( classid, NULL );

    TRACE( "class %s, factory %p.\n", debugstr_hstring(classid), factory );

    *factory = NULL;

    if (!wcscmp( buffer, RuntimeClass_Windows_UI_ColorHelper ))
        IActivationFactory_QueryInterface( color_helper_factory, &IID_IActivationFactory, (void **)factory );

    if (*factory) return S_OK;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT CDECL CreateString(LPCWSTR source, UINT32 length, HSTRING *string)
{
    TRACE("(%s, %u, %p)\n", debugstr_wn(source, length), length, string);
    if (!string) return E_INVALIDARG;
    if (!length)
    {
        *string = NULL;
        return S_OK;
    }
    return WindowsCreateString(source, length, string);
}

HRESULT CDECL DeleteString(HSTRING string)
{
    TRACE("(%p)\n", string);
    WindowsDeleteString(string);
    return S_OK;
}

HRESULT CDECL GetStringLen(HSTRING string, UINT32 *length)
{
    TRACE("(%p, %p)\n", string, length);
    if (!length) return E_INVALIDARG;
    *length = WindowsGetStringLen(string);
    return S_OK;
}

HRESULT CDECL GetStringRawBuffer(HSTRING string, const WCHAR **buffer, UINT32 *length)
{
    TRACE("(%p, %p, %p)\n", string, buffer, length);
    if (!buffer) return E_INVALIDARG;
    *buffer = WindowsGetStringRawBuffer(string, length);
    return S_OK;
}

HRESULT WINAPI CalculateAvailableMonitorRect(void *a1, void *a2, void *a3, void *a4,
                                             DWORD a5, DWORD a6, RECT *out_rect)
{
    FIXME("(%p, %p, %p, %p, %lu, %lu, %p): stub\n", a1, a2, a3, a4, a5, a6, out_rect);
    if (out_rect) memset(out_rect, 0, sizeof(*out_rect));
    return E_NOTIMPL;
}

HRESULT WINAPI CreateXamlUIPresenter(void *host, void **presenter)
{
    FIXME("(%p, %p): stub\n", host, presenter);
    if (presenter) *presenter = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI DisableDeferredInvoke(void)
{
    TRACE("()\n");
    return S_OK;
}

void * WINAPI GetDependencyObjectAddress(void *obj)
{
    FIXME("(%p): stub\n", obj);
    return obj;
}

DWORD WINAPI GetErrorContextIndex(void)
{
    TRACE("()\n");
    return TLS_OUT_OF_INDEXES;
}

HRESULT WINAPI GetGlobalModuleParams(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p): stub\n", a1, a2, a3);
    return E_NOTIMPL;
}

HRESULT WINAPI InitializeXamlDiagnosticsEx(LPCWSTR endpoint, DWORD pid, LPCWSTR wsz_dll,
                                           LPCWSTR wsz_dll_dir, void *clsid, LPCWSTR init_data,
                                           DWORD flags, DWORD reserved, void *out)
{
    FIXME("(%s, %lu, %s, %s, %p, %s, %#lx, %#lx, %p): stub\n",
          debugstr_w(endpoint), pid, debugstr_w(wsz_dll), debugstr_w(wsz_dll_dir),
          clsid, debugstr_w(init_data), flags, reserved, out);
    return E_NOTIMPL;
}

HRESULT WINAPI OverrideXamlMetadataProvider(void *provider)
{
    FIXME("(%p): stub\n", provider);
    return S_OK;
}

HRESULT WINAPI OverrideXamlResourcePropertyBag(void *bag)
{
    FIXME("(%p): stub\n", bag);
    return S_OK;
}
