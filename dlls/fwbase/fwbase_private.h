/*
 * Windows Firewall Base Library - internal definitions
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

#ifndef __WINE_FWBASE_PRIVATE_H
#define __WINE_FWBASE_PRIVATE_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnls.h"
#include "winreg.h"
#include "winternl.h"
#include "sddl.h"

#define FW_PROFILE_TYPE_DOMAIN   1
#define FW_PROFILE_TYPE_PRIVATE  2
#define FW_PROFILE_TYPE_PUBLIC   4
#define FW_PROFILE_TYPE_ALL      0x7fffffff

#define FW_PORT_KEYWORD_MASK     0x03df

typedef struct fw_critical_section
{
    CRITICAL_SECTION cs;
    BOOL initialized;
} FW_CRITICAL_SECTION;

typedef struct fw_ipv4_range
{
    DWORD begin;
    DWORD end;
} FW_IPV4_RANGE;

typedef struct fw_ipv6_range
{
    BYTE begin[16];
    BYTE end[16];
} FW_IPV6_RANGE;

typedef struct fw_port_range
{
    WORD begin;
    WORD end;
} FW_PORT_RANGE;

typedef struct fw_ports
{
    WORD keywords;
    DWORD count;
    FW_PORT_RANGE *ranges;
} FW_PORTS;

typedef struct fw_addresses
{
    DWORD v4_keywords;
    DWORD v6_keywords;
    DWORD v4_count;
    FW_IPV4_RANGE *v4_ranges;
    DWORD v6_count;
    FW_IPV6_RANGE *v6_ranges;
} FW_ADDRESSES;

void * WINAPI FwAlloc(SIZE_T size);
void * WINAPI FwBaseAlloc(SIZE_T size);
void WINAPI FwFree(void *ptr);
void WINAPI FwBaseFree(void *ptr);
HRESULT WINAPI FwStringCopy(const WCHAR *src, WCHAR **dst);
HRESULT WINAPIV FwStringBuild(WCHAR **out, const WCHAR *first, ...);

#endif /* __WINE_FWBASE_PRIVATE_H */
