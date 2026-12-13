/*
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
#include "wingdi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(metafile);

ULONG WINAPI ConvertEmfToWmf(PBYTE emf_bits, ULONG emf_size, PBYTE wmf_bits,
        INT map_mode, HDC ref_dc, ULONG flags, UINT *out_size)
{
    FIXME("(%p, %lu, %p, %d, %p, %#lx, %p): stub\n",
            emf_bits, emf_size, wmf_bits, map_mode, ref_dc, flags, out_size);
    if (out_size) *out_size = 0;
    return 0;
}

BOOL WINAPI Mf3216DllInitialize(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    TRACE("(%p, %lu, %p)\n", instance, reason, reserved);
    return TRUE;
}
