/*
 * Certificate Authority & Certificate Templates API (certca.dll)
 *
 * Copyright 2026 Kombucha Contributors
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

#ifndef __CERTCA_PRIVATE_H
#define __CERTCA_PRIVATE_H

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wincrypt.h"

#include "wine/debug.h"

typedef void *HCAINFO;
typedef void *HCERTTYPE;

#define CERTCA_INFO_MAGIC 0x4341494eu
#define CERTCA_TYPE_MAGIC 0x43415459u

struct certca_info
{
    DWORD magic;
    DWORD flags;
    WCHAR *dn;
    struct certca_info *next;
};

struct certca_type
{
    DWORD magic;
    DWORD flags;
    DWORD key_spec;
    WCHAR *name;
    struct certca_type *next;
};

#endif /* __CERTCA_PRIVATE_H */
