/*
 * Microsoft C++ Standard Library Debug Runtime (msvcp140d.dll)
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
#include <stdio.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(msvcp140d);

void * __cdecl msvcp140d_crt_op_new(size_t size)
{
    void *ptr = malloc(size ? size : 1);

    if (!ptr)
    {
        HMODULE mod = GetModuleHandleW(L"msvcp140.dll");
        if (mod)
        {
            void (__cdecl *pXbad_alloc)(void) = (void *)GetProcAddress(mod, "?_Xbad_alloc@std@@YAXXZ");
            if (pXbad_alloc)
                pXbad_alloc();
        }
    }
    return ptr;
}

void * __cdecl msvcp140d_crt_op_new_nothrow(size_t size, const void *nothrow)
{
    return malloc(size ? size : 1);
}

void * __cdecl msvcp140d_crt_op_new_placement(size_t size, void *ptr)
{
    return ptr;
}

void __cdecl msvcp140d_crt_op_delete_placement(void *ptr, void *place)
{
}

void __cdecl msvcp140d_crt_op_delete(void *ptr)
{
    free(ptr);
}

void __cdecl msvcp140d_crt_op_delete_nothrow(void *ptr, const void *nothrow)
{
    free(ptr);
}

void __cdecl msvcp140d_debug_message(const WCHAR *msg, const WCHAR *file, unsigned int line)
{
    WCHAR buf[1024];

    WARN("%s(%u): %s\n", debugstr_w(file), line, debugstr_w(msg));
    _snwprintf(buf, ARRAY_SIZE(buf) - 1, L"%ls(%u): %ls\n",
               file ? file : L"", line, msg ? msg : L"");
    buf[ARRAY_SIZE(buf) - 1] = 0;
    OutputDebugStringW(buf);
}
