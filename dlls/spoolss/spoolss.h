/*
 * Copyright 2006-2009 Detlef Riekenberg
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

#ifndef __SPOOLSS_PRIVATE_H__
#define __SPOOLSS_PRIVATE_H__

#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winspool.h"
#include "ddk/winsplp.h"

BOOL backend_load_all(void);
void backend_unload_all(void);

LPWSTR WINAPI AllocSplStr(LPCWSTR pwstr);
LPVOID WINAPI DllAllocSplMem(DWORD size);
BOOL   WINAPI DllFreeSplMem(LPBYTE memory);
BOOL   WINAPI DllFreeSplStr(LPWSTR pwstr);
LPVOID WINAPI ReallocSplMem(LPVOID pOldMem, DWORD cbOld, DWORD cbNew);
BOOL   WINAPI ReallocSplStr(LPWSTR *ppStr, LPCWSTR pStr);

#endif /* __SPOOLSS_PRIVATE_H__ */
