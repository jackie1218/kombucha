/*
 * D3DX10 main file
 *
 * Copyright (c) 2010 Owen Rudge for CodeWeavers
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
#include "winuser.h"
#include "objbase.h"

#include "d3d10.h"
#include "d3dcompiler.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(d3dx);

/***********************************************************************
 * D3DX10CheckVersion
 *
 * Checks whether we are compiling against the correct d3d and d3dx library.
 */
BOOL WINAPI D3DX10CheckVersion(UINT d3dsdkvers, UINT d3dxsdkvers)
{
    if ((d3dsdkvers == D3D10_SDK_VERSION) && (d3dxsdkvers == 39))
        return TRUE;

    return FALSE;
}

HRESULT WINAPI D3DX10CreateReduction(ID3D10Device *device, UINT type, void **reduction)
{
    FIXME("device %p, type %#x, reduction %p stub!\n", device, type, reduction);
    if (!reduction)
        return E_INVALIDARG;
    *reduction = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10DisassembleEffect(void *effect, BOOL enable_color_code, ID3D10Blob **disassembly)
{
    FIXME("effect %p, enable_color_code %d, disassembly %p stub!\n", effect, enable_color_code, disassembly);
    if (!disassembly)
        return E_INVALIDARG;
    *disassembly = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10DisassembleShader(const void *data, SIZE_T size, BOOL enable_color_code,
        const char *comments, ID3D10Blob **disassembly)
{
    typedef HRESULT (WINAPI *pD3DDisassemble_t)(const void *, SIZE_T, UINT, const char *, ID3D10Blob **);
    static pD3DDisassemble_t pD3DDisassemble;
    HMODULE mod;

    TRACE("data %p, size %Iu, enable_color_code %d, comments %s, disassembly %p.\n",
            data, size, enable_color_code, debugstr_a(comments), disassembly);

    if (!pD3DDisassemble)
    {
        if ((mod = LoadLibraryA("d3dcompiler_47.dll")))
            pD3DDisassemble = (pD3DDisassemble_t)GetProcAddress(mod, "D3DDisassemble");
    }
    if (pD3DDisassemble)
        return pD3DDisassemble(data, size, enable_color_code ? D3D_DISASM_ENABLE_COLOR_CODE : 0, comments, disassembly);
    if (disassembly) *disassembly = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI D3DX10ReflectShader(const void *data, SIZE_T size, ID3D10ShaderReflection **reflector)
{
    FIXME("data %p, size %Iu, reflector %p stub!\n", data, size, reflector);
    if (!data || !reflector)
        return E_INVALIDARG;
    *reflector = NULL;
    return E_NOTIMPL;
}
