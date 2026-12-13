/*
 * Windows Firewall API - internal definitions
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

#ifndef __WINE_FIREWALLAPI_PRIVATE_H
#define __WINE_FIREWALLAPI_PRIVATE_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winreg.h"
#include "oleauto.h"

#define FW_STORE_MAGIC     0x46574150 /* FWAP */
#define FW_PROFILE_DOMAIN  1
#define FW_PROFILE_PRIVATE 2
#define FW_PROFILE_PUBLIC  4
#define FW_PROFILE_ALL     0x7fffffff

#define FW_MAX_PROFILES    3
#define FW_MAX_CFG_IDS     32
#define FW_MAX_GLOBAL_CFGS 32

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

typedef struct fw_ipv6_subnet
{
    BYTE addr[16];
    DWORD prefix_len;
} FW_IPV6_SUBNET;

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

typedef struct fw_policy_store
{
    DWORD magic;
    WORD binary_version;
    DWORD store_type;
    DWORD access_right;
    DWORD flags;
    BOOL in_transaction;
    WCHAR *machine;
    DWORD profile_cfg[FW_MAX_PROFILES][FW_MAX_CFG_IDS];
    DWORD global_cfg[FW_MAX_GLOBAL_CFGS];
} FW_POLICY_STORE;

void * WINAPI FwAlloc(SIZE_T size);
void WINAPI FwFree(void *ptr);
DWORD WINAPI FWRestoreDefaults(const WCHAR *machine);

static inline WCHAR *fwapi_strdup(const WCHAR *src)
{
    SIZE_T len;
    WCHAR *dst;

    if (!src)
        return NULL;
    len = wcslen(src);
    dst = FwAlloc((len + 1) * sizeof(WCHAR));
    if (dst)
        memcpy(dst, src, (len + 1) * sizeof(WCHAR));
    return dst;
}

static inline FW_POLICY_STORE *fwapi_validate_store(HANDLE handle)
{
    FW_POLICY_STORE *store = (FW_POLICY_STORE *)handle;
    if (!store || store->magic != FW_STORE_MAGIC)
        return NULL;
    return store;
}

#endif /* __WINE_FIREWALLAPI_PRIVATE_H */
