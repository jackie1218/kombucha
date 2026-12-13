/*
 * Internal definitions for clusapi
 *
 * Copyright 2024 Wine Project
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

#ifndef __CLUSAPI_PRIVATE_H__
#define __CLUSAPI_PRIVATE_H__

#include <stdarg.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winreg.h"
#include "winerror.h"
#include "guiddef.h"
#include "clusapi.h"

#define CLUS_MAGIC_CLUSTER      0x434c5553
#define CLUS_MAGIC_CHANGE       0x43484e47
#define CLUS_MAGIC_ENUM         0x43454e4d

struct _HCHANGE
{
    DWORD magic;
    HANDLE event;
    BOOL is_v2;
};

struct _HCLUSENUM
{
    DWORD magic;
    DWORD type;
};

static inline BOOL is_valid_hchange(HCHANGE hChange)
{
    return hChange && hChange != INVALID_HANDLE_VALUE && hChange->magic == CLUS_MAGIC_CHANGE;
}

static inline BOOL is_valid_handle(const void *h)
{
    return h != NULL && h != INVALID_HANDLE_VALUE;
}

#endif /* __CLUSAPI_PRIVATE_H__ */
