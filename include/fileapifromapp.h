/*
 * Copyright 2026 Wine Project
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

#ifndef _FILEAPIFROMAPP_H_
#define _FILEAPIFROMAPP_H_

#include <winbase.h>
#include <fileapi.h>

#ifdef __cplusplus
extern "C" {
#endif

WINBASEAPI BOOL   WINAPI CopyFileFromAppW(LPCWSTR,LPCWSTR,BOOL);
WINBASEAPI BOOL   WINAPI CreateDirectoryFromAppW(LPCWSTR,LPSECURITY_ATTRIBUTES);
WINBASEAPI HANDLE WINAPI CreateFileFromAppW(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE);
WINBASEAPI HANDLE WINAPI CreateFile2FromAppW(LPCWSTR,DWORD,DWORD,DWORD,LPCREATEFILE2_EXTENDED_PARAMETERS);
WINBASEAPI BOOL   WINAPI DeleteFileFromAppW(LPCWSTR);
WINBASEAPI HANDLE WINAPI FindFirstFileExFromAppW(LPCWSTR,FINDEX_INFO_LEVELS,LPVOID,FINDEX_SEARCH_OPS,LPVOID,DWORD);
WINBASEAPI BOOL   WINAPI GetFileAttributesExFromAppW(LPCWSTR,GET_FILEEX_INFO_LEVELS,LPVOID);
WINBASEAPI BOOL   WINAPI MoveFileFromAppW(LPCWSTR,LPCWSTR);
WINBASEAPI BOOL   WINAPI RemoveDirectoryFromAppW(LPCWSTR);
WINBASEAPI BOOL   WINAPI ReplaceFileFromAppW(LPCWSTR,LPCWSTR,LPCWSTR,DWORD,LPVOID,LPVOID);
WINBASEAPI BOOL   WINAPI SetFileAttributesFromAppW(LPCWSTR,DWORD);

#ifdef __cplusplus
}
#endif

#endif /* _FILEAPIFROMAPP_H_ */
