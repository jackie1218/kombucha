/*
 * Clean-room Win11 DbgHelp compatibility implementations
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
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "winver.h"
#include "dbghelp.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(dbghelp);

struct range_map
{
    DWORD magic;
    DWORD flags;
};

#define RANGE_MAP_MAGIC 0x50414d52

void *WINAPI RangeMapCreate(void)
{
    struct range_map *map = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*map));
    TRACE("() -> %p\n", map);
    if (map) map->magic = RANGE_MAP_MAGIC;
    return map;
}

void WINAPI RangeMapFree(void *map)
{
    TRACE("(%p)\n", map);
    HeapFree(GetProcessHeap(), 0, map);
}

BOOL WINAPI RangeMapAddPeImageSections(void *map, const WCHAR *image_name, void *mapped_image,
        ULONG mapped_size, ULONG64 image_base, ULONG64 user_tag, ULONG flags)
{
    FIXME("(%p, %s, %p, %lu, %I64x, %I64x, %#lx) stub\n", map, debugstr_w(image_name),
          mapped_image, mapped_size, image_base, user_tag, flags);
    if (!map)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI RangeMapRead(void *map, ULONG64 offset, void *buffer, ULONG size, ULONG flags, ULONG *bytes_read)
{
    FIXME("(%p, %I64x, %p, %lu, %#lx, %p) stub\n", map, offset, buffer, size, flags, bytes_read);
    if (bytes_read) *bytes_read = 0;
    if (!map || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_PARTIAL_COPY);
    return FALSE;
}

BOOL WINAPI RangeMapWrite(void *map, ULONG64 offset, const void *buffer, ULONG size, ULONG flags, ULONG *bytes_written)
{
    FIXME("(%p, %I64x, %p, %lu, %#lx, %p) stub\n", map, offset, buffer, size, flags, bytes_written);
    if (bytes_written) *bytes_written = 0;
    if (!map || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}

BOOL WINAPI RangeMapRemove(void *map, ULONG64 offset)
{
    FIXME("(%p, %I64x) stub\n", map, offset);
    if (!map)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

void WINAPI RemoveInvalidModuleList(HANDLE hProcess)
{
    TRACE("(%p)\n", hProcess);
}

BOOL WINAPI ReportSymbolLoadSummary(HANDLE hProcess, const WCHAR *module_name, void *summary)
{
    FIXME("(%p, %s, %p) stub\n", hProcess, debugstr_w(module_name), summary);
    return FALSE;
}

void WINAPI SetCheckUserInterruptShared(void *callback)
{
    TRACE("(%p)\n", callback);
}

WCHAR *WINAPI SymAllocDiaString(const WCHAR *str)
{
    DWORD byte_len;
    BYTE *block;
    TRACE("(%s)\n", debugstr_w(str));
    if (!str) return NULL;
    byte_len = lstrlenW(str) * sizeof(WCHAR);
    block = HeapAlloc(GetProcessHeap(), 0, sizeof(DWORD) + byte_len + sizeof(WCHAR));
    if (!block) return NULL;
    *(DWORD *)block = byte_len;
    memcpy(block + sizeof(DWORD), str, byte_len + sizeof(WCHAR));
    return (WCHAR *)(block + sizeof(DWORD));
}

void WINAPI SymFreeDiaString(WCHAR *str)
{
    TRACE("(%p)\n", str);
    if (!str) return;
    HeapFree(GetProcessHeap(), 0, (BYTE *)str - sizeof(DWORD));
}

BOOL WINAPI SymGetDiaSession(HANDLE hProcess, DWORD64 mod_base, void **session)
{
    FIXME("(%p, %I64x, %p) stub\n", hProcess, mod_base, session);
    if (session) *session = NULL;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetDiaSource(HANDLE hProcess, DWORD64 mod_base, void **source)
{
    FIXME("(%p, %I64x, %p) stub\n", hProcess, mod_base, source);
    if (source) *source = NULL;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymSetDiaSession(HANDLE hProcess, DWORD64 mod_base, void *session)
{
    FIXME("(%p, %I64x, %p) stub\n", hProcess, mod_base, session);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SymSetServiceManager(HANDLE hProcess, void *service_manager)
{
    FIXME("(%p, %p) stub\n", hProcess, service_manager);
    return TRUE;
}

BOOL WINAPI SymRegisterGetSourcePathPartCallback(void *callback, void *context)
{
    FIXME("(%p, %p) stub\n", callback, context);
    return TRUE;
}

BOOL WINAPI SymRegisterSourceFileUrlListCallback(void *callback, void *context)
{
    FIXME("(%p, %p) stub\n", callback, context);
    return TRUE;
}

BOOL WINAPI SymAddSourceStreamA(HANDLE hProcess, ULONG64 base, PCSTR stream_file, PBYTE buffer, size_t size)
{
    FIXME("(%p, %I64x, %s, %p, %Iu) stub\n", hProcess, base, debugstr_a(stream_file), buffer, size);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SymAddSourceStreamW(HANDLE hProcess, ULONG64 base, PCWSTR stream_file, PBYTE buffer, size_t size)
{
    FIXME("(%p, %I64x, %s, %p, %Iu) stub\n", hProcess, base, debugstr_w(stream_file), buffer, size);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI SymEnumSourceFileTokens(HANDLE hProcess, ULONG64 base, void *callback)
{
    FIXME("(%p, %I64x, %p) stub\n", hProcess, base, callback);
    if (!callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetOmaps(HANDLE hProcess, DWORD64 base_of_dll, POMAP *omap_to, PDWORD64 c_omap_to,
        POMAP *omap_from, PDWORD64 c_omap_from)
{
    FIXME("(%p, %I64x, %p, %p, %p, %p) stub\n", hProcess, base_of_dll, omap_to, c_omap_to, omap_from, c_omap_from);
    if (!omap_to || !c_omap_to || !omap_from || !c_omap_from)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *omap_to = NULL;
    *c_omap_to = 0;
    *omap_from = NULL;
    *c_omap_from = 0;
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

#ifdef _WIN64
BOOL WINAPI SymGetLineFromAddrEx(HANDLE hProcess, DWORD64 dwAddr, PDWORD pdwDisplacement,
        PIMAGEHLP_LINE64 line, void *extra)
{
    return SymGetLineFromAddr64(hProcess, dwAddr, pdwDisplacement, line);
}

BOOL WINAPI SymGetLineFromNameEx(HANDLE hProcess, PCSTR module_name, PCSTR file_name,
        DWORD line_number, PLONG displacement, PIMAGEHLP_LINE64 line)
{
    return SymGetLineFromName64(hProcess, module_name, file_name, line_number, displacement, line);
}

BOOL WINAPI SymGetLineNextEx(HANDLE hProcess, PIMAGEHLP_LINE64 line, void *extra)
{
    return SymGetLineNext64(hProcess, line);
}

BOOL WINAPI SymGetLinePrevEx(HANDLE hProcess, PIMAGEHLP_LINE64 line, void *extra)
{
    return SymGetLinePrev64(hProcess, line);
}
#endif

BOOL WINAPI SymGetSourceFile(HANDLE hProcess, ULONG64 base, PCSTR params, PCSTR file_spec,
        PSTR file_path, DWORD size)
{
    FIXME("(%p, %I64x, %s, %s, %p, %lu) stub\n", hProcess, base, debugstr_a(params),
          debugstr_a(file_spec), file_path, size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileW(HANDLE hProcess, ULONG64 base, PCWSTR params, PCWSTR file_spec,
        PWSTR file_path, DWORD size)
{
    FIXME("(%p, %I64x, %s, %s, %p, %lu) stub\n", hProcess, base, debugstr_w(params),
          debugstr_w(file_spec), file_path, size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileChecksum(HANDLE hProcess, ULONG64 base, PCSTR file_spec,
        DWORD *checksum_type, BYTE *checksum, DWORD checksum_size, DWORD *actual_written)
{
    FIXME("(%p, %I64x, %s, %p, %p, %lu, %p) stub\n", hProcess, base, debugstr_a(file_spec),
          checksum_type, checksum, checksum_size, actual_written);
    if (actual_written) *actual_written = 0;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileChecksumW(HANDLE hProcess, ULONG64 base, PCWSTR file_spec,
        DWORD *checksum_type, BYTE *checksum, DWORD checksum_size, DWORD *actual_written)
{
    FIXME("(%p, %I64x, %s, %p, %p, %lu, %p) stub\n", hProcess, base, debugstr_w(file_spec),
          checksum_type, checksum, checksum_size, actual_written);
    if (actual_written) *actual_written = 0;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileFromToken(HANDLE hProcess, PVOID token, PCSTR params, PSTR file_path, DWORD size)
{
    FIXME("(%p, %p, %s, %p, %lu) stub\n", hProcess, token, debugstr_a(params), file_path, size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileFromTokenW(HANDLE hProcess, PVOID token, PCWSTR params, PWSTR file_path, DWORD size)
{
    FIXME("(%p, %p, %s, %p, %lu) stub\n", hProcess, token, debugstr_w(params), file_path, size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileFromTokenByTokenName(HANDLE hProcess, PVOID token, PCSTR token_name,
        PCSTR params, PSTR file_path, DWORD size)
{
    FIXME("(%p, %p, %s, %s, %p, %lu) stub\n", hProcess, token, debugstr_a(token_name),
          debugstr_a(params), file_path, size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileFromTokenByTokenNameW(HANDLE hProcess, PVOID token, PCWSTR token_name,
        PCWSTR params, PWSTR file_path, DWORD size)
{
    FIXME("(%p, %p, %s, %s, %p, %lu) stub\n", hProcess, token, debugstr_w(token_name),
          debugstr_w(params), file_path, size);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileTokenByTokenName(HANDLE hProcess, ULONG64 base, PCSTR file_spec,
        PCSTR token_name, PCSTR params, PVOID *token, DWORD *size)
{
    FIXME("(%p, %I64x, %s, %s, %s, %p, %p) stub\n", hProcess, base, debugstr_a(file_spec),
          debugstr_a(token_name), debugstr_a(params), token, size);
    if (token) *token = NULL;
    if (size) *size = 0;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceFileTokenByTokenNameW(HANDLE hProcess, ULONG64 base, PCWSTR file_spec,
        PCWSTR token_name, PCWSTR params, PVOID *token, DWORD *size)
{
    FIXME("(%p, %I64x, %s, %s, %s, %p, %p) stub\n", hProcess, base, debugstr_w(file_spec),
          debugstr_w(token_name), debugstr_w(params), token, size);
    if (token) *token = NULL;
    if (size) *size = 0;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceVarFromToken(HANDLE hProcess, PVOID token, PCSTR params, PCSTR var_name,
        PSTR value, DWORD size)
{
    FIXME("(%p, %p, %s, %s, %p, %lu) stub\n", hProcess, token, debugstr_a(params),
          debugstr_a(var_name), value, size);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymGetSourceVarFromTokenW(HANDLE hProcess, PVOID token, PCWSTR params, PCWSTR var_name,
        PWSTR value, DWORD size)
{
    FIXME("(%p, %p, %s, %s, %p, %lu) stub\n", hProcess, token, debugstr_w(params),
          debugstr_w(var_name), value, size);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

PCSTR WINAPI SymSrvDeltaName(HANDLE hProcess, PCSTR sym_path, PCSTR type, PCSTR file1, PCSTR file2)
{
    FIXME("(%p, %s, %s, %s, %s) stub\n", hProcess, debugstr_a(sym_path), debugstr_a(type),
          debugstr_a(file1), debugstr_a(file2));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

PCWSTR WINAPI SymSrvDeltaNameW(HANDLE hProcess, PCWSTR sym_path, PCWSTR type, PCWSTR file1, PCWSTR file2)
{
    FIXME("(%p, %s, %s, %s, %s) stub\n", hProcess, debugstr_w(sym_path), debugstr_w(type),
          debugstr_w(file1), debugstr_w(file2));
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

BOOL WINAPI SymSrvGetFileIndexString(HANDLE hProcess, PCSTR srv_path, PCSTR file, PSTR index, size_t size, DWORD flags)
{
    FIXME("(%p, %s, %s, %p, %Iu, %#lx) stub\n", hProcess, debugstr_a(srv_path), debugstr_a(file), index, size, flags);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI SymSrvGetFileIndexStringW(HANDLE hProcess, PCWSTR srv_path, PCWSTR file, PWSTR index, size_t size, DWORD flags)
{
    FIXME("(%p, %s, %s, %p, %Iu, %#lx) stub\n", hProcess, debugstr_w(srv_path), debugstr_w(file), index, size, flags);
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

PCSTR WINAPI SymSrvGetSupplement(HANDLE hProcess, PCSTR sym_path, PCSTR node, PCSTR file)
{
    FIXME("(%p, %s, %s, %s) stub\n", hProcess, debugstr_a(sym_path), debugstr_a(node), debugstr_a(file));
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;
}

PCWSTR WINAPI SymSrvGetSupplementW(HANDLE hProcess, PCWSTR sym_path, PCWSTR node, PCWSTR file)
{
    FIXME("(%p, %s, %s, %s) stub\n", hProcess, debugstr_w(sym_path), debugstr_w(node), debugstr_w(file));
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;
}

PCSTR WINAPI SymSrvStoreFile(HANDLE hProcess, PCSTR srv_path, PCSTR file, DWORD flags)
{
    FIXME("(%p, %s, %s, %#lx) stub\n", hProcess, debugstr_a(srv_path), debugstr_a(file), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

PCWSTR WINAPI SymSrvStoreFileW(HANDLE hProcess, PCWSTR srv_path, PCWSTR file, DWORD flags)
{
    FIXME("(%p, %s, %s, %#lx) stub\n", hProcess, debugstr_w(srv_path), debugstr_w(file), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

PCSTR WINAPI SymSrvStoreSupplement(HANDLE hProcess, PCSTR srv_path, PCSTR node, PCSTR file, DWORD flags)
{
    FIXME("(%p, %s, %s, %s, %#lx) stub\n", hProcess, debugstr_a(srv_path), debugstr_a(node), debugstr_a(file), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

PCWSTR WINAPI SymSrvStoreSupplementW(HANDLE hProcess, PCWSTR srv_path, PCWSTR node, PCWSTR file, DWORD flags)
{
    FIXME("(%p, %s, %s, %s, %#lx) stub\n", hProcess, debugstr_w(srv_path), debugstr_w(node), debugstr_w(file), flags);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

BOOL WINAPI dbghelp(HANDLE hProcess, void *params)
{
    FIXME("(%p, %p) stub\n", hProcess, params);
    if (!params)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

HRESULT WINAPI _EFN_DumpImage(void *client, const char *args, void *reserved)
{
    FIXME("(%p, %s, %p) stub\n", client, debugstr_a(args), reserved);
    return E_NOTIMPL;
}

/* WinDbg extension entry points */
#define DEFINE_DBGEXT(name) \
void WINAPI name(HANDLE hProcess, HANDLE hThread, ULONG64 pc, void *apis, const char *args) \
{ \
    FIXME("(%p, %p, %I64x, %p, %s) stub\n", hProcess, hThread, pc, apis, debugstr_a(args)); \
}

DEFINE_DBGEXT(block)
DEFINE_DBGEXT(chksym)
DEFINE_DBGEXT(dh)
DEFINE_DBGEXT(fptr)
DEFINE_DBGEXT(homedir)
DEFINE_DBGEXT(inlinedbg)
DEFINE_DBGEXT(itoldyouso)
DEFINE_DBGEXT(lmi)
DEFINE_DBGEXT(lminfo)
DEFINE_DBGEXT(lmsourcesinfo)
DEFINE_DBGEXT(omap)
DEFINE_DBGEXT(optdbgdump)
DEFINE_DBGEXT(optdbgdumpaddr)
DEFINE_DBGEXT(srcfiles)
DEFINE_DBGEXT(stack_force_ebp)
DEFINE_DBGEXT(stackdbg)
DEFINE_DBGEXT(sym)
DEFINE_DBGEXT(vc7fpo)
