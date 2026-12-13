/*
 * WinRT C++/CX Runtime Library (wincorlib.dll)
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
#include <stddef.h>

#define COBJMACROS
#include "windef.h"
#include "winbase.h"
#include "oleauto.h"
#include "roerrorapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wincorlib);

/* Matches vccorlib140's Platform::Exception layout */
struct wincorlib_exception_inner
{
    BSTR description;
    BSTR restricted_desc;
    void *unknown1;
    void *unknown2;
    HRESULT hr;
    IRestrictedErrorInfo *error_info;
};

struct wincorlib_exception
{
    void *inspectable_vtbl;
    void *printable_vtbl;
    void *equatable_vtbl;
    void *closable_vtbl;
    struct wincorlib_exception_inner inner;
};

#ifdef _WIN64
C_ASSERT(offsetof(struct wincorlib_exception, inner.hr) == 0x40);
C_ASSERT(offsetof(struct wincorlib_exception, inner.error_info) == 0x48);
#else
C_ASSERT(offsetof(struct wincorlib_exception, inner.hr) == 0x20);
C_ASSERT(offsetof(struct wincorlib_exception, inner.error_info) == 0x24);
#endif

HRESULT WINAPI wincorlib_ReCreateFromException(struct wincorlib_exception *ex)
{
    TRACE("(%p)\n", ex);

    if (!ex)
        return E_POINTER;

    if (ex->inner.error_info)
        SetRestrictedErrorInfo(ex->inner.error_info);

    return ex->inner.hr;
}

#ifdef __i386__

static HMODULE vccorlib_mod;

static HMODULE get_vccorlib(void)
{
    HMODULE mod = InterlockedCompareExchangePointer((void **)&vccorlib_mod, NULL, NULL);
    if (!mod)
    {
        HMODULE loaded = LoadLibraryW(L"vccorlib140.dll");
        if (loaded)
        {
            HMODULE prev = InterlockedCompareExchangePointer((void **)&vccorlib_mod, loaded, NULL);
            if (prev)
            {
                FreeLibrary(loaded);
                mod = prev;
            }
            else
            {
                mod = loaded;
            }
        }
    }
    return mod;
}

void WINAPI wincorlib_EnableFactoryCache(void)
{
    static void (__cdecl *pEnableFactoryCache)(void);
    TRACE("()\n");

    if (!pEnableFactoryCache)
    {
        HMODULE mod = get_vccorlib();
        if (mod)
            pEnableFactoryCache = (void *)GetProcAddress(mod, "?EnableFactoryCache@@YAXXZ");
    }
    if (pEnableFactoryCache)
        pEnableFactoryCache();
}

WCHAR ** WINAPI wincorlib_GetCmdArguments(int *argc_out)
{
    static WCHAR ** (__cdecl *pGetCmdArguments)(int *);
    TRACE("(%p)\n", argc_out);

    if (!pGetCmdArguments)
    {
        HMODULE mod = get_vccorlib();
        if (mod)
            pGetCmdArguments = (void *)GetProcAddress(mod, "?GetCmdArguments@Details@Platform@@YAPAPA_WPAH@Z");
    }
    if (pGetCmdArguments)
        return pGetCmdArguments(argc_out);
    if (argc_out)
        *argc_out = 0;
    return NULL;
}

HRESULT WINAPI wincorlib_InitializeData(int type)
{
    static HRESULT (__cdecl *pInitializeData)(int);
    TRACE("(%d)\n", type);

    if (!pInitializeData)
    {
        HMODULE mod = get_vccorlib();
        if (mod)
            pInitializeData = (void *)GetProcAddress(mod, "?InitializeData@Details@Platform@@YAJH@Z");
    }
    if (pInitializeData)
        return pInitializeData(type);
    return E_FAIL;
}

void WINAPI wincorlib_UninitializeData(int type)
{
    static void (__cdecl *pUninitializeData)(int);
    TRACE("(%d)\n", type);

    if (!pUninitializeData)
    {
        HMODULE mod = get_vccorlib();
        if (mod)
            pUninitializeData = (void *)GetProcAddress(mod, "?UninitializeData@Details@Platform@@YAXH@Z");
    }
    if (pUninitializeData)
        pUninitializeData(type);
}

#endif /* __i386__ */
