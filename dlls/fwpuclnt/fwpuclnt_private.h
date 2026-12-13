/*
 * Internal declarations for fwpuclnt.dll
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

#ifndef __WINE_FWPUCLNT_PRIVATE_H
#define __WINE_FWPUCLNT_PRIVATE_H

#include <stdarg.h>
#include "windef.h"
#include "winbase.h"
#include "fwpmu.h"

BOOL fwp_engine_is_valid(HANDLE engine);
HANDLE fwp_alloc_handle(DWORD kind, HANDLE engine);
BOOL fwp_free_handle(DWORD kind, HANDLE handle);
BOOL fwp_handle_is_valid(DWORD kind, HANDLE handle);

enum fwp_handle_kind
{
    FWP_HANDLE_ENUM = 1,
    FWP_HANDLE_SUB  = 2,
    FWP_HANDLE_EVT  = 3,
    FWP_HANDLE_REPLICA = 4
};

#endif /* __WINE_FWPUCLNT_PRIVATE_H */
