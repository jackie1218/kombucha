/*
 * Copyright 2001 Mike McCormack
 * Copyright 2002 Andriy Palamarchuk
 * Copyright 2003 Juan Lang
 * Copyright 2005,2006 Paul Vriens
 * Copyright 2006 Robert Reif
 * Copyright 2013 Hans Leidekker for CodeWeavers
 * Copyright 2020 Dmitry Timoshkov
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "lm.h"
#include "wine/debug.h"
#include "wine/list.h"
#include "initguid.h"

WINE_DEFAULT_DEBUG_CHANNEL(netutils);

/************************************************************
 *                NetApiBufferAllocate  (NETUTILS.@)
 */
NET_API_STATUS WINAPI NetApiBufferAllocate(DWORD ByteCount, LPVOID* Buffer)
{
    TRACE("(%ld, %p)\n", ByteCount, Buffer);

    if (Buffer == NULL) return ERROR_INVALID_PARAMETER;
    *Buffer = HeapAlloc(GetProcessHeap(), 0, ByteCount);
    if (*Buffer)
        return NERR_Success;
    else
        return GetLastError();
}

/************************************************************
 *                NetApiBufferFree  (NETUTILS.@)
 */
NET_API_STATUS WINAPI NetApiBufferFree(LPVOID Buffer)
{
    TRACE("(%p)\n", Buffer);
    HeapFree(GetProcessHeap(), 0, Buffer);
    return NERR_Success;
}

/************************************************************
 *                NetApiBufferReallocate  (NETUTILS.@)
 */
NET_API_STATUS WINAPI NetApiBufferReallocate(LPVOID OldBuffer, DWORD NewByteCount,
                                             LPVOID* NewBuffer)
{
    TRACE("(%p, %ld, %p)\n", OldBuffer, NewByteCount, NewBuffer);
    if (NewByteCount)
    {
        if (OldBuffer)
            *NewBuffer = HeapReAlloc(GetProcessHeap(), 0, OldBuffer, NewByteCount);
        else
            *NewBuffer = HeapAlloc(GetProcessHeap(), 0, NewByteCount);
        return *NewBuffer ? NERR_Success : GetLastError();
    }
    else
    {
        if (!HeapFree(GetProcessHeap(), 0, OldBuffer)) return GetLastError();
        *NewBuffer = 0;
        return NERR_Success;
    }
}

/************************************************************
 *                NetApiBufferSize  (NETUTILS.@)
 */
NET_API_STATUS WINAPI NetApiBufferSize(LPVOID Buffer, LPDWORD ByteCount)
{
    DWORD dw;

    TRACE("(%p, %p)\n", Buffer, ByteCount);
    if (Buffer == NULL)
        return ERROR_INVALID_PARAMETER;
    dw = HeapSize(GetProcessHeap(), 0, Buffer);
    TRACE("size: %ld\n", dw);
    if (dw != 0xFFFFFFFF)
        *ByteCount = dw;
    else
        *ByteCount = 0;

    return NERR_Success;
}

static BOOL is_valid_net_name(const WCHAR *name, SIZE_T max_len, const WCHAR *illegal)
{
    SIZE_T i, len;

    if (!name || !name[0])
        return FALSE;

    len = wcslen(name);
    if (len > max_len)
        return FALSE;

    for (i = 0; i < len; i++)
    {
        if (name[i] < 0x20 || (illegal && wcschr(illegal, name[i])))
            return FALSE;
    }
    return TRUE;
}

BOOL WINAPI NetpIsComputerNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    return is_valid_net_name(name, 15, L"\"/\\[]:|<>+=;,?*");
}

BOOL WINAPI NetpIsDomainNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    return is_valid_net_name(name, 255, L"\"/\\[]:|<>+=;,?*");
}

BOOL WINAPI NetpIsGroupNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    return is_valid_net_name(name, 256, L"\"/\\[]:|<>+=;,?*");
}

BOOL WINAPI NetpIsRemoteNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    if (!name || name[0] != '\\' || name[1] != '\\')
        return FALSE;
    return is_valid_net_name(name + 2, 256, L"\"[]:|<>+=;,?*");
}

BOOL WINAPI NetpIsShareNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    return is_valid_net_name(name, 80, L"\"/\\[]:|<>+=;,?*");
}

BOOL WINAPI NetpIsUncComputerNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    if (!name || name[0] != '\\' || name[1] != '\\')
        return FALSE;
    return NetpIsComputerNameValid(name + 2);
}

BOOL WINAPI NetpIsUserNameValid(const WCHAR *name)
{
    TRACE("(%s)\n", debugstr_w(name));
    return is_valid_net_name(name, 256, L"\"/\\[]:|<>+=;,?*");
}

NET_API_STATUS WINAPI NetpIsRemote(const WCHAR *computer_name, DWORD *local_or_remote,
        WCHAR *canonicalized_name, DWORD max_len, DWORD flags)
{
    WCHAR local_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(local_name);
    const WCHAR *p;

    TRACE("(%s, %p, %p, %lu, %#lx)\n", debugstr_w(computer_name), local_or_remote,
          canonicalized_name, max_len, flags);

    if (!local_or_remote)
        return ERROR_INVALID_PARAMETER;

    if (!computer_name || !computer_name[0])
    {
        *local_or_remote = 1; /* ISLOCAL */
        if (canonicalized_name && max_len)
            canonicalized_name[0] = 0;
        return NERR_Success;
    }

    p = computer_name;
    if (p[0] == '\\' && p[1] == '\\')
        p += 2;

    if (GetComputerNameW(local_name, &len) && !wcsicmp(p, local_name))
        *local_or_remote = 1;
    else
        *local_or_remote = 2; /* ISREMOTE */

    if (canonicalized_name && max_len)
    {
        SIZE_T needed = wcslen(p) + 3;
        if (needed > max_len)
            return NERR_BufTooSmall;
        canonicalized_name[0] = '\\';
        canonicalized_name[1] = '\\';
        wcscpy(canonicalized_name + 2, p);
    }

    return NERR_Success;
}

NET_API_STATUS WINAPI NetRemoteComputerSupports(const WCHAR *unc_server_name,
        DWORD options_wanted, DWORD *options_supported)
{
    FIXME("(%s, %#lx, %p): stub\n", debugstr_w(unc_server_name), options_wanted, options_supported);
    if (!options_supported)
        return ERROR_INVALID_PARAMETER;
    *options_supported = options_wanted;
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpwNameValidate(const WCHAR *name, DWORD name_type, DWORD flags)
{
    TRACE("(%s, %lu, %#lx)\n", debugstr_w(name), name_type, flags);
    if (!name || !name[0])
        return ERROR_INVALID_NAME;
    return NERR_Success;
}

LONG WINAPI NetpwNameCompare(const WCHAR *name1, const WCHAR *name2, DWORD name_type, DWORD flags)
{
    TRACE("(%s, %s, %lu, %#lx)\n", debugstr_w(name1), debugstr_w(name2), name_type, flags);
    if (!name1 && !name2) return 0;
    if (!name1) return -1;
    if (!name2) return 1;
    return wcsicmp(name1, name2);
}

NET_API_STATUS WINAPI NetpwNameCanonicalize(const WCHAR *name, WCHAR *outbuf, DWORD outbuf_len,
        DWORD name_type, DWORD flags)
{
    SIZE_T bytes;

    TRACE("(%s, %p, %lu, %lu, %#lx)\n", debugstr_w(name), outbuf, outbuf_len, name_type, flags);
    if (!name || !outbuf)
        return ERROR_INVALID_PARAMETER;
    bytes = (wcslen(name) + 1) * sizeof(WCHAR);
    if (bytes > outbuf_len)
        return NERR_BufTooSmall;
    wcscpy(outbuf, name);
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpwPathType(const WCHAR *path, DWORD *path_type, DWORD flags)
{
    TRACE("(%s, %p, %#lx)\n", debugstr_w(path), path_type, flags);
    if (!path || !path_type)
        return ERROR_INVALID_PARAMETER;
    if (path[0] == '\\' && path[1] == '\\')
        *path_type = 0x00001000; /* ITYPE_UNC */
    else if (path[0] && path[1] == ':')
        *path_type = 0x00002000; /* ITYPE_PATH_ABSD */
    else
        *path_type = 0x00002002; /* ITYPE_PATH_RELND */
    return NERR_Success;
}

LONG WINAPI NetpwPathCompare(const WCHAR *path1, const WCHAR *path2, DWORD path_type, DWORD flags)
{
    TRACE("(%s, %s, %#lx, %#lx)\n", debugstr_w(path1), debugstr_w(path2), path_type, flags);
    if (!path1 && !path2) return 0;
    if (!path1) return -1;
    if (!path2) return 1;
    return wcsicmp(path1, path2);
}

NET_API_STATUS WINAPI NetpwPathCanonicalize(const WCHAR *path, WCHAR *outbuf, DWORD outbuf_len,
        const WCHAR *prefix, DWORD *path_type, DWORD flags)
{
    SIZE_T bytes;

    TRACE("(%s, %p, %lu, %s, %p, %#lx)\n", debugstr_w(path), outbuf, outbuf_len,
          debugstr_w(prefix), path_type, flags);
    if (!path || !outbuf)
        return ERROR_INVALID_PARAMETER;
    bytes = (wcslen(path) + 1) * sizeof(WCHAR);
    if (bytes > outbuf_len)
        return NERR_BufTooSmall;
    wcscpy(outbuf, path);
    if (path_type)
        NetpwPathType(outbuf, path_type, flags);
    return NERR_Success;
}

NET_API_STATUS WINAPI NetpwListCanonicalize(const WCHAR *list, const WCHAR *delimiters,
        WCHAR *outbuf, DWORD outbuf_len, DWORD *out_count, DWORD *path_types,
        DWORD path_types_len, DWORD flags)
{
    SIZE_T bytes;

    FIXME("(%s, %s, %p, %lu, %p, %p, %lu, %#lx): stub\n", debugstr_w(list), debugstr_w(delimiters),
          outbuf, outbuf_len, out_count, path_types, path_types_len, flags);
    if (!list || !outbuf)
        return ERROR_INVALID_PARAMETER;
    bytes = (wcslen(list) + 1) * sizeof(WCHAR);
    if (bytes > outbuf_len)
        return NERR_BufTooSmall;
    wcscpy(outbuf, list);
    if (out_count) *out_count = list[0] ? 1 : 0;
    return NERR_Success;
}

const WCHAR * WINAPI NetpwListTraverse(const WCHAR *reserved, const WCHAR **list, DWORD flags)
{
    const WCHAR *cur;

    TRACE("(%s, %p, %#lx)\n", debugstr_w(reserved), list, flags);
    if (!list || !*list || !**list)
        return NULL;
    cur = *list;
    *list = cur + wcslen(cur) + 1;
    return cur;
}
