/*
 * Server Service Client DLL (srvcli.dll)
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
#include <wchar.h>

#include "windef.h"
#include "winbase.h"
#include "lmerr.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(srvcli);

DWORD WINAPI I_NetDfsGetVersion(const WCHAR *server, DWORD *version)
{
    FIXME("(%s, %p): stub\n", debugstr_w(server), version);
    if (!version) return ERROR_INVALID_PARAMETER;
    *version = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_NetServerSetServiceBits(const WCHAR *server, const WCHAR *transport, DWORD bits, BOOL update)
{
    FIXME("(%s, %s, %#lx, %d): stub\n", debugstr_w(server), debugstr_w(transport), bits, update);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI I_NetServerSetServiceBitsEx(const WCHAR *server, const WCHAR *emulated_server,
        const WCHAR *transport, DWORD bits_of_interest, DWORD bits, BOOL update)
{
    FIXME("(%s, %s, %s, %#lx, %#lx, %d): stub\n", debugstr_w(server), debugstr_w(emulated_server),
          debugstr_w(transport), bits_of_interest, bits, update);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalAliasGet(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalFileClose(void *a1, DWORD a2, DWORD a3)
{
    FIXME("(%p, %#lx, %#lx): stub\n", a1, a2, a3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalFileEnum(void *a1, const WCHAR *basepath, const WCHAR *username, DWORD level,
        void **bufptr, DWORD prefmaxlen, DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle)
{
    FIXME("(%p, %s, %s, %lu, %p, %lu, %p, %p, %p): stub\n", a1, debugstr_w(basepath), debugstr_w(username),
          level, bufptr, prefmaxlen, entriesread, totalentries, resume_handle);
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalFileEnumEx(void *a1, const WCHAR *basepath, const WCHAR *username, DWORD level,
        void **bufptr, DWORD prefmaxlen, DWORD *entriesread, DWORD *totalentries, DWORD *resume_handle, void *a10)
{
    FIXME("(%p, %s, %s, %lu, %p, %lu, %p, %p, %p, %p): stub\n", a1, debugstr_w(basepath), debugstr_w(username),
          level, bufptr, prefmaxlen, entriesread, totalentries, resume_handle, a10);
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalFileGetInfo(void *a1, DWORD file_id, DWORD level, void **bufptr)
{
    FIXME("(%p, %lu, %lu, %p): stub\n", a1, file_id, level, bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalFileGetInfoEx(void *a1, DWORD file_id, DWORD level, void **bufptr, void *a5)
{
    FIXME("(%p, %lu, %lu, %p, %p): stub\n", a1, file_id, level, bufptr, a5);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerAlternativePortEnum(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerAlternativePortUpdate(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingAceAdd(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p): stub\n", a1, a2, a3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingAceRemove(void *a1, void *a2, void *a3)
{
    FIXME("(%p, %p, %p): stub\n", a1, a2, a3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingAdd(void *a1, DWORD a2, void *a3)
{
    FIXME("(%p, %lu, %p): stub\n", a1, a2, a3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingEnum(void *a1, DWORD a2, void *a3, DWORD a4, void *a5, void *a6)
{
    FIXME("(%p, %lu, %p, %lu, %p, %p): stub\n", a1, a2, a3, a4, a5, a6);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingGet(void *a1, const WCHAR *a2, const WCHAR *a3, DWORD a4,
        void *a5, void *a6, void *a7)
{
    FIXME("(%p, %s, %s, %lu, %p, %p, %p): stub\n", a1, debugstr_w(a2), debugstr_w(a3), a4, a5, a6, a7);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingModify(void *a1, DWORD a2, void *a3)
{
    FIXME("(%p, %lu, %p): stub\n", a1, a2, a3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerCertificateMappingRemove(void *a1, const WCHAR *a2, const WCHAR *a3)
{
    FIXME("(%p, %s, %s): stub\n", a1, debugstr_w(a2), debugstr_w(a3));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalServerSmbDirectModuleControl(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalSessionDel(void *a1, const WCHAR *client_name, const WCHAR *user_name)
{
    FIXME("(%p, %s, %s): stub\n", a1, debugstr_w(client_name), debugstr_w(user_name));
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalSessionEnum(void *a1, const WCHAR *client_name, const WCHAR *user_name, DWORD level,
        void **bufptr, DWORD prefmaxlen, DWORD *entriesread, DWORD *totalentries)
{
    FIXME("(%p, %s, %s, %lu, %p, %lu, %p, %p): stub\n", a1, debugstr_w(client_name), debugstr_w(user_name),
          level, bufptr, prefmaxlen, entriesread, totalentries);
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalSessionEnumEx(void *a1, const WCHAR *client_name, const WCHAR *user_name, DWORD level,
        void **bufptr, DWORD prefmaxlen, DWORD *entriesread, DWORD *totalentries, void *a9)
{
    FIXME("(%p, %s, %s, %lu, %p, %lu, %p, %p, %p): stub\n", a1, debugstr_w(client_name), debugstr_w(user_name),
          level, bufptr, prefmaxlen, entriesread, totalentries, a9);
    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalSessionGetInfo(void *a1, const WCHAR *client_name, const WCHAR *user_name, void **bufptr)
{
    FIXME("(%p, %s, %s, %p): stub\n", a1, debugstr_w(client_name), debugstr_w(user_name), bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalSessionGetInfoEx(void *a1, const WCHAR *client_name, const WCHAR *user_name, void **bufptr, void *a5)
{
    FIXME("(%p, %s, %s, %p, %p): stub\n", a1, debugstr_w(client_name), debugstr_w(user_name), bufptr, a5);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareAdd(void *a1, DWORD level, void *buf, DWORD *parm_err, void *a5)
{
    FIXME("(%p, %lu, %p, %p, %p): stub\n", a1, level, buf, parm_err, a5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareDelEx(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareEnum(void *a1, DWORD level, void *a3, void *a4)
{
    FIXME("(%p, %lu, %p, %p): stub\n", a1, level, a3, a4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareEnumEx(void *a1, DWORD level, void *a3, void *a4, void *a5)
{
    FIXME("(%p, %lu, %p, %p, %p): stub\n", a1, level, a3, a4, a5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareGetInfo(void *a1, const WCHAR *netname, DWORD level, void **bufptr)
{
    FIXME("(%p, %s, %lu, %p): stub\n", a1, debugstr_w(netname), level, bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareGetInfoEx(void *a1, const WCHAR *netname, DWORD level, void **bufptr, void *a5)
{
    FIXME("(%p, %s, %lu, %p, %p): stub\n", a1, debugstr_w(netname), level, bufptr, a5);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI LocalShareSetInfo(void *a1, void *a2)
{
    FIXME("(%p, %p): stub\n", a1, a2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetServerStatisticsGet(const WCHAR *server, DWORD level, DWORD options, void **bufptr)
{
    FIXME("(%s, %lu, %#lx, %p): stub\n", debugstr_w(server), level, options, bufptr);
    if (bufptr) *bufptr = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI NetpsNameValidate(const WCHAR *server, const WCHAR *name, DWORD name_type, DWORD flags)
{
    TRACE("(%s, %s, %lu, %#lx)\n", debugstr_w(server), debugstr_w(name), name_type, flags);
    if (!name || !name[0])
        return ERROR_INVALID_NAME;
    return NERR_Success;
}

LONG WINAPI NetpsNameCompare(const WCHAR *server, const WCHAR *name1, const WCHAR *name2,
        DWORD name_type, DWORD flags)
{
    TRACE("(%s, %s, %s, %lu, %#lx)\n", debugstr_w(server), debugstr_w(name1), debugstr_w(name2), name_type, flags);
    if (!name1 && !name2) return 0;
    if (!name1) return -1;
    if (!name2) return 1;
    return wcsicmp(name1, name2);
}

DWORD WINAPI NetpsNameCanonicalize(const WCHAR *server, const WCHAR *name, WCHAR *outbuf,
        DWORD outbuf_len, DWORD name_type, DWORD flags)
{
    SIZE_T bytes;

    TRACE("(%s, %s, %p, %lu, %lu, %#lx)\n", debugstr_w(server), debugstr_w(name), outbuf, outbuf_len, name_type, flags);
    if (!name || !outbuf)
        return ERROR_INVALID_PARAMETER;
    bytes = (wcslen(name) + 1) * sizeof(WCHAR);
    if (bytes > outbuf_len)
        return NERR_BufTooSmall;
    wcscpy(outbuf, name);
    return NERR_Success;
}

DWORD WINAPI NetpsPathType(const WCHAR *server, const WCHAR *path, DWORD *path_type, DWORD flags)
{
    TRACE("(%s, %s, %p, %#lx)\n", debugstr_w(server), debugstr_w(path), path_type, flags);
    if (!path || !path_type)
        return ERROR_INVALID_PARAMETER;
    if (path[0] == '\\' && path[1] == '\\')
        *path_type = 0x00001000;
    else if (path[0] && path[1] == ':')
        *path_type = 0x00002000;
    else
        *path_type = 0x00002002;
    return NERR_Success;
}

LONG WINAPI NetpsPathCompare(const WCHAR *server, const WCHAR *path1, const WCHAR *path2,
        DWORD path_type, DWORD flags)
{
    TRACE("(%s, %s, %s, %#lx, %#lx)\n", debugstr_w(server), debugstr_w(path1), debugstr_w(path2), path_type, flags);
    if (!path1 && !path2) return 0;
    if (!path1) return -1;
    if (!path2) return 1;
    return wcsicmp(path1, path2);
}

DWORD WINAPI NetpsPathCanonicalize(const WCHAR *server, const WCHAR *path, WCHAR *outbuf,
        DWORD outbuf_len, const WCHAR *prefix, DWORD *path_type, DWORD flags)
{
    SIZE_T bytes;

    TRACE("(%s, %s, %p, %lu, %s, %p, %#lx)\n", debugstr_w(server), debugstr_w(path), outbuf, outbuf_len,
          debugstr_w(prefix), path_type, flags);
    if (!path || !outbuf)
        return ERROR_INVALID_PARAMETER;
    bytes = (wcslen(path) + 1) * sizeof(WCHAR);
    if (bytes > outbuf_len)
        return NERR_BufTooSmall;
    wcscpy(outbuf, path);
    if (path_type)
        NetpsPathType(server, outbuf, path_type, flags);
    return NERR_Success;
}
