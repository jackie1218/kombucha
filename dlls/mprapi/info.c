/*
 * Clean-room MprInfo block management & phone number helpers for mprapi.dll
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
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "mprapi.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mprapi);

static ULONG align_up_8(ULONG v)
{
    return (v + 7) & ~(ULONG)7;
}

DWORD APIENTRY MprInfoCreate(DWORD version, LPVOID *new_header)
{
    RTR_INFO_BLOCK_HEADER *hdr;
    ULONG size;

    TRACE("(%lu, %p)\n", version, new_header);
    if (!new_header)
        return ERROR_INVALID_PARAMETER;

    size = FIELD_OFFSET(RTR_INFO_BLOCK_HEADER, TocEntry);
    hdr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!hdr)
        return ERROR_NOT_ENOUGH_MEMORY;

    hdr->Version = version;
    hdr->Size = size;
    hdr->TocEntriesCount = 0;
    *new_header = hdr;
    return NO_ERROR;
}

DWORD APIENTRY MprInfoDelete(LPVOID header)
{
    TRACE("(%p)\n", header);
    if (!header)
        return ERROR_INVALID_PARAMETER;
    HeapFree(GetProcessHeap(), 0, header);
    return NO_ERROR;
}

DWORD APIENTRY MprInfoDuplicate(LPVOID header, LPVOID *new_header)
{
    const RTR_INFO_BLOCK_HEADER *src = header;
    void *dst;

    TRACE("(%p, %p)\n", header, new_header);
    if (!header || !new_header || src->Size < FIELD_OFFSET(RTR_INFO_BLOCK_HEADER, TocEntry))
        return ERROR_INVALID_PARAMETER;

    dst = HeapAlloc(GetProcessHeap(), 0, src->Size);
    if (!dst)
        return ERROR_NOT_ENOUGH_MEMORY;

    memcpy(dst, src, src->Size);
    *new_header = dst;
    return NO_ERROR;
}

DWORD APIENTRY MprInfoRemoveAll(LPVOID header, LPVOID *new_header)
{
    const RTR_INFO_BLOCK_HEADER *src = header;

    TRACE("(%p, %p)\n", header, new_header);
    if (!header || !new_header)
        return ERROR_INVALID_PARAMETER;

    return MprInfoCreate(src->Version, new_header);
}

DWORD APIENTRY MprInfoBlockQuerySize(LPVOID header)
{
    const RTR_INFO_BLOCK_HEADER *hdr = header;

    TRACE("(%p)\n", header);
    if (!hdr)
        return 0;
    return hdr->Size;
}

DWORD APIENTRY MprInfoBlockFind(LPVOID header, DWORD info_type, LPDWORD item_size,
                                LPDWORD item_count, LPBYTE *item_data)
{
    RTR_INFO_BLOCK_HEADER *hdr = header;
    ULONG i;

    TRACE("(%p, %lu, %p, %p, %p)\n", header, info_type, item_size, item_count, item_data);
    if (!hdr)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < hdr->TocEntriesCount; i++)
    {
        if (hdr->TocEntry[i].InfoType == info_type)
        {
            if (item_size) *item_size = hdr->TocEntry[i].InfoSize;
            if (item_count) *item_count = hdr->TocEntry[i].Count;
            if (item_data)
                *item_data = hdr->TocEntry[i].Offset ? ((BYTE *)hdr + hdr->TocEntry[i].Offset) : NULL;
            return NO_ERROR;
        }
    }
    return ERROR_NOT_FOUND;
}

DWORD APIENTRY MprInfoBlockAdd(LPVOID header, DWORD info_type, DWORD item_size,
                               DWORD item_count, LPBYTE item_data, LPVOID *new_header)
{
    const RTR_INFO_BLOCK_HEADER *src = header;
    RTR_INFO_BLOCK_HEADER *dst;
    ULONG i, new_count, data_offset, total_size, entry_bytes;

    TRACE("(%p, %lu, %lu, %lu, %p, %p)\n", header, info_type, item_size, item_count, item_data, new_header);
    if (!src || !new_header)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < src->TocEntriesCount; i++)
    {
        if (src->TocEntry[i].InfoType == info_type)
            return ERROR_ALREADY_EXISTS;
    }

    new_count = src->TocEntriesCount + 1;
    data_offset = align_up_8(FIELD_OFFSET(RTR_INFO_BLOCK_HEADER, TocEntry) + new_count * sizeof(RTR_TOC_ENTRY));

    total_size = data_offset;
    for (i = 0; i < src->TocEntriesCount; i++)
    {
        entry_bytes = src->TocEntry[i].InfoSize * src->TocEntry[i].Count;
        total_size += align_up_8(entry_bytes);
    }
    entry_bytes = item_size * item_count;
    total_size += align_up_8(entry_bytes);

    dst = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total_size);
    if (!dst)
        return ERROR_NOT_ENOUGH_MEMORY;

    dst->Version = src->Version;
    dst->Size = total_size;
    dst->TocEntriesCount = new_count;

    for (i = 0; i < src->TocEntriesCount; i++)
    {
        ULONG bytes = src->TocEntry[i].InfoSize * src->TocEntry[i].Count;
        dst->TocEntry[i] = src->TocEntry[i];
        if (bytes && src->TocEntry[i].Offset)
        {
            dst->TocEntry[i].Offset = data_offset;
            memcpy((BYTE *)dst + data_offset, (const BYTE *)src + src->TocEntry[i].Offset, bytes);
            data_offset += align_up_8(bytes);
        }
        else
        {
            dst->TocEntry[i].Offset = 0;
        }
    }

    dst->TocEntry[src->TocEntriesCount].InfoType = info_type;
    dst->TocEntry[src->TocEntriesCount].InfoSize = item_size;
    dst->TocEntry[src->TocEntriesCount].Count = item_count;
    if (entry_bytes && item_data)
    {
        dst->TocEntry[src->TocEntriesCount].Offset = data_offset;
        memcpy((BYTE *)dst + data_offset, item_data, entry_bytes);
    }
    else
    {
        dst->TocEntry[src->TocEntriesCount].Offset = 0;
    }

    *new_header = dst;
    return NO_ERROR;
}

DWORD APIENTRY MprInfoBlockRemove(LPVOID header, DWORD info_type, LPVOID *new_header)
{
    const RTR_INFO_BLOCK_HEADER *src = header;
    RTR_INFO_BLOCK_HEADER *dst;
    ULONG i, dst_i, new_count, data_offset, total_size;
    BOOL found = FALSE;

    TRACE("(%p, %lu, %p)\n", header, info_type, new_header);
    if (!src || !new_header)
        return ERROR_INVALID_PARAMETER;

    for (i = 0; i < src->TocEntriesCount; i++)
    {
        if (src->TocEntry[i].InfoType == info_type)
        {
            found = TRUE;
            break;
        }
    }
    if (!found)
        return ERROR_NOT_FOUND;

    new_count = src->TocEntriesCount - 1;
    data_offset = align_up_8(FIELD_OFFSET(RTR_INFO_BLOCK_HEADER, TocEntry) + new_count * sizeof(RTR_TOC_ENTRY));
    total_size = data_offset;
    for (i = 0; i < src->TocEntriesCount; i++)
    {
        if (src->TocEntry[i].InfoType != info_type)
            total_size += align_up_8(src->TocEntry[i].InfoSize * src->TocEntry[i].Count);
    }

    dst = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total_size);
    if (!dst)
        return ERROR_NOT_ENOUGH_MEMORY;

    dst->Version = src->Version;
    dst->Size = total_size;
    dst->TocEntriesCount = new_count;

    dst_i = 0;
    for (i = 0; i < src->TocEntriesCount; i++)
    {
        ULONG bytes;
        if (src->TocEntry[i].InfoType == info_type)
            continue;
        bytes = src->TocEntry[i].InfoSize * src->TocEntry[i].Count;
        dst->TocEntry[dst_i] = src->TocEntry[i];
        if (bytes && src->TocEntry[i].Offset)
        {
            dst->TocEntry[dst_i].Offset = data_offset;
            memcpy((BYTE *)dst + data_offset, (const BYTE *)src + src->TocEntry[i].Offset, bytes);
            data_offset += align_up_8(bytes);
        }
        else
        {
            dst->TocEntry[dst_i].Offset = 0;
        }
        dst_i++;
    }

    *new_header = dst;
    return NO_ERROR;
}

DWORD APIENTRY MprInfoBlockSet(LPVOID header, DWORD info_type, DWORD item_size,
                               DWORD item_count, LPBYTE item_data, LPVOID *new_header)
{
    void *removed = NULL;
    DWORD ret;

    TRACE("(%p, %lu, %lu, %lu, %p, %p)\n", header, info_type, item_size, item_count, item_data, new_header);
    if (!header || !new_header)
        return ERROR_INVALID_PARAMETER;

    ret = MprInfoBlockRemove(header, info_type, &removed);
    if (ret == NO_ERROR)
    {
        ret = MprInfoBlockAdd(removed, info_type, item_size, item_count, item_data, new_header);
        MprInfoDelete(removed);
        return ret;
    }
    if (ret == ERROR_NOT_FOUND)
        return MprInfoBlockAdd(header, info_type, item_size, item_count, item_data, new_header);
    return ret;
}

DWORD APIENTRY CompressPhoneNumber(LPWSTR uncompressed, LPWSTR compressed)
{
    const WCHAR *p;
    WCHAR *q;

    TRACE("(%s, %p)\n", debugstr_w(uncompressed), compressed);
    if (!uncompressed || !compressed)
        return ERROR_INVALID_PARAMETER;

    p = uncompressed;
    q = compressed;
    while (*p)
    {
        WCHAR ch = *p++;
        if (ch == ' ' || ch == '-' || ch == '(' || ch == ')' || ch == '\t')
            continue;
        *q++ = ch;
    }
    *q = 0;
    return NO_ERROR;
}
