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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(vcomp);

void CDECL _vcomp_barrier(void);

static CRITICAL_SECTION ordered_cs;
static CRITICAL_SECTION_DEBUG ordered_cs_debug =
{
    0, 0, &ordered_cs,
    { &ordered_cs_debug.ProcessLocksList, &ordered_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": ordered_cs") }
};
static CRITICAL_SECTION ordered_cs = { &ordered_cs_debug, -1, 0, 0, 0, 0 };

void WINAPIV _vcomp_copyprivate_broadcast(void *ptr, int num, ...)
{
    FIXME("(%p, %d): stub\n", ptr, num);
    _vcomp_barrier();
}

void WINAPIV _vcomp_copyprivate_receive(void *ptr, int num, ...)
{
    FIXME("(%p, %d): stub\n", ptr, num);
    _vcomp_barrier();
}

void CDECL _vcomp_master_barrier(void)
{
    TRACE("()\n");
    _vcomp_barrier();
}

void CDECL _vcomp_ordered_begin(void)
{
    TRACE("()\n");
    EnterCriticalSection(&ordered_cs);
}

void CDECL _vcomp_ordered_end(void)
{
    TRACE("()\n");
    LeaveCriticalSection(&ordered_cs);
}

void CDECL _vcomp_ordered_loop_end(void)
{
    TRACE("()\n");
}
