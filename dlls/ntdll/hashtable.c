/*
 * NtDll Dynamic Hash Table, UTF-8, Path, Expression, and String utility functions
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

#include <stdarg.h>
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ntdll_misc.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

/* =====================================================================
 * Dynamic Hash Table (RTL_DYNAMIC_HASH_TABLE)
 * ===================================================================== */

typedef struct _RTL_HASH_ENTRY
{
    LIST_ENTRY Linkage;
    ULONG_PTR Signature;
} RTL_HASH_ENTRY;

typedef struct _RTL_HASH_CTX
{
    LIST_ENTRY *ChainHead;
    LIST_ENTRY *PrevLinkage;
    ULONG_PTR Signature;
} RTL_HASH_CTX;

typedef struct _RTL_HASH_ENUM
{
    RTL_HASH_ENTRY HashEntry;
    LIST_ENTRY *ChainHead;
    ULONG BucketIndex;
} RTL_HASH_ENUM;

typedef struct _RTL_HASH_TABLE
{
    ULONG Flags;
    ULONG Shift;
    ULONG TableSize;
    ULONG DivisorMask;
    ULONG NumEntries;
    ULONG NonEmptyBuckets;
    ULONG NumEnumerators;
    LIST_ENTRY *Directory;
} RTL_HASH_TABLE;

static ULONG hash_bucket( const RTL_HASH_TABLE *ht, ULONG_PTR sig )
{
    return (ULONG)(((sig >> ht->Shift) ^ sig) & ht->DivisorMask);
}

BOOLEAN WINAPI RtlCreateHashTableEx( void **table_out, ULONG initial_size, ULONG shift, ULONG flags )
{
    RTL_HASH_TABLE *ht;
    ULONG size = 128, i;

    if (!table_out) return FALSE;
    if (initial_size)
    {
        size = 1;
        while (size < initial_size && size < 0x100000) size <<= 1;
    }

    if (*table_out)
        ht = *table_out;
    else
    {
        ht = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ht) );
        if (!ht) return FALSE;
        ht->Flags = 1; /* allocated by us */
    }

    ht->Directory = RtlAllocateHeap( GetProcessHeap(), 0, size * sizeof(LIST_ENTRY) );
    if (!ht->Directory)
    {
        if (ht->Flags & 1) RtlFreeHeap( GetProcessHeap(), 0, ht );
        return FALSE;
    }

    for (i = 0; i < size; i++) InitializeListHead( &ht->Directory[i] );
    ht->Shift = shift;
    ht->TableSize = size;
    ht->DivisorMask = size - 1;
    ht->NumEntries = 0;
    ht->NonEmptyBuckets = 0;
    ht->NumEnumerators = 0;
    *table_out = ht;
    return TRUE;
}

BOOLEAN WINAPI RtlCreateHashTable( void **table_out, ULONG shift, ULONG flags )
{
    return RtlCreateHashTableEx( table_out, 128, shift, flags );
}

void WINAPI RtlDeleteHashTable( void *table_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;

    if (!ht) return;
    RtlFreeHeap( GetProcessHeap(), 0, ht->Directory );
    ht->Directory = NULL;
    if (ht->Flags & 1) RtlFreeHeap( GetProcessHeap(), 0, ht );
}

BOOLEAN WINAPI RtlInsertEntryHashTable( void *table_ptr, void *entry_ptr, ULONG_PTR signature, void *ctx_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;
    RTL_HASH_ENTRY *entry = entry_ptr;
    RTL_HASH_CTX *ctx = ctx_ptr;
    LIST_ENTRY *head;

    if (!ht || !entry || !ht->Directory) return FALSE;
    head = &ht->Directory[hash_bucket( ht, signature )];
    if (IsListEmpty( head )) ht->NonEmptyBuckets++;
    entry->Signature = signature;
    InsertHeadList( head, &entry->Linkage );
    ht->NumEntries++;
    if (ctx)
    {
        ctx->ChainHead = head;
        ctx->PrevLinkage = head;
        ctx->Signature = signature;
    }
    return TRUE;
}

BOOLEAN WINAPI RtlRemoveEntryHashTable( void *table_ptr, void *entry_ptr, void *ctx_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;
    RTL_HASH_ENTRY *entry = entry_ptr;

    if (!ht || !entry) return FALSE;
    RemoveEntryList( &entry->Linkage );
    if (ht->NumEntries) ht->NumEntries--;
    return TRUE;
}

void * WINAPI RtlLookupEntryHashTable( void *table_ptr, ULONG_PTR signature, void *ctx_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;
    RTL_HASH_CTX *ctx = ctx_ptr;
    LIST_ENTRY *head, *cur;

    if (!ht || !ht->Directory) return NULL;
    head = &ht->Directory[hash_bucket( ht, signature )];
    for (cur = head->Flink; cur != head; cur = cur->Flink)
    {
        RTL_HASH_ENTRY *e = CONTAINING_RECORD( cur, RTL_HASH_ENTRY, Linkage );
        if (e->Signature == signature)
        {
            if (ctx)
            {
                ctx->ChainHead = head;
                ctx->PrevLinkage = cur->Blink;
                ctx->Signature = signature;
            }
            return e;
        }
    }
    if (ctx)
    {
        ctx->ChainHead = head;
        ctx->PrevLinkage = head->Blink;
        ctx->Signature = signature;
    }
    return NULL;
}

void * WINAPI RtlGetNextEntryHashTable( void *table_ptr, void *ctx_ptr )
{
    RTL_HASH_CTX *ctx = ctx_ptr;
    LIST_ENTRY *cur;

    if (!table_ptr || !ctx || !ctx->ChainHead || !ctx->PrevLinkage) return NULL;
    cur = ctx->PrevLinkage->Flink;
    if (cur == ctx->ChainHead) return NULL;
    cur = cur->Flink;
    while (cur != ctx->ChainHead)
    {
        RTL_HASH_ENTRY *e = CONTAINING_RECORD( cur, RTL_HASH_ENTRY, Linkage );
        if (e->Signature == ctx->Signature)
        {
            ctx->PrevLinkage = cur->Blink;
            return e;
        }
        cur = cur->Flink;
    }
    return NULL;
}

BOOLEAN WINAPI RtlExpandHashTable( void *table_ptr )
{
    return table_ptr != NULL;
}

BOOLEAN WINAPI RtlContractHashTable( void *table_ptr )
{
    return table_ptr != NULL;
}

BOOLEAN WINAPI RtlInitEnumerationHashTable( void *table_ptr, void *enum_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;
    RTL_HASH_ENUM *en = enum_ptr;

    if (!ht || !en || !ht->Directory) return FALSE;
    memset( en, 0, sizeof(*en) );
    en->BucketIndex = 0;
    en->ChainHead = &ht->Directory[0];
    en->HashEntry.Linkage.Flink = ht->Directory[0].Flink;
    ht->NumEnumerators++;
    return TRUE;
}

void * WINAPI RtlEnumerateEntryHashTable( void *table_ptr, void *enum_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;
    RTL_HASH_ENUM *en = enum_ptr;
    LIST_ENTRY *cur;

    if (!ht || !en || !ht->Directory) return NULL;
    cur = en->HashEntry.Linkage.Flink;
    while (en->BucketIndex < ht->TableSize)
    {
        if (cur && cur != en->ChainHead)
        {
            en->HashEntry.Linkage.Flink = cur->Flink;
            return CONTAINING_RECORD( cur, RTL_HASH_ENTRY, Linkage );
        }
        en->BucketIndex++;
        if (en->BucketIndex < ht->TableSize)
        {
            en->ChainHead = &ht->Directory[en->BucketIndex];
            cur = en->ChainHead->Flink;
        }
    }
    return NULL;
}

void WINAPI RtlEndEnumerationHashTable( void *table_ptr, void *enum_ptr )
{
    RTL_HASH_TABLE *ht = table_ptr;
    if (ht && ht->NumEnumerators) ht->NumEnumerators--;
}

BOOLEAN WINAPI RtlInitStrongEnumerationHashTable( void *table_ptr, void *enum_ptr )
{
    return RtlInitEnumerationHashTable( table_ptr, enum_ptr );
}

void * WINAPI RtlStronglyEnumerateEntryHashTable( void *table_ptr, void *enum_ptr )
{
    return RtlEnumerateEntryHashTable( table_ptr, enum_ptr );
}

void WINAPI RtlEndStrongEnumerationHashTable( void *table_ptr, void *enum_ptr )
{
    RtlEndEnumerationHashTable( table_ptr, enum_ptr );
}

BOOLEAN WINAPI RtlInitWeakEnumerationHashTable( void *table_ptr, void *enum_ptr )
{
    return RtlInitEnumerationHashTable( table_ptr, enum_ptr );
}

void * WINAPI RtlWeaklyEnumerateEntryHashTable( void *table_ptr, void *enum_ptr )
{
    return RtlEnumerateEntryHashTable( table_ptr, enum_ptr );
}

void WINAPI RtlEndWeakEnumerationHashTable( void *table_ptr, void *enum_ptr )
{
    RtlEndEnumerationHashTable( table_ptr, enum_ptr );
}

/* =====================================================================
 * UTF-8, Unicode String, GUID, Expression, Path, and Compression helpers
 * ===================================================================== */

NTSTATUS WINAPI RtlUTF8StringToUnicodeString( UNICODE_STRING *dst, const STRING *src, BOOLEAN alloc )
{
    ULONG out_bytes = 0;
    NTSTATUS status;

    if (!dst || !src) return STATUS_INVALID_PARAMETER;
    status = RtlUTF8ToUnicodeN( NULL, 0, &out_bytes, src->Buffer, src->Length );
    if (status && status != STATUS_BUFFER_TOO_SMALL) return status;
    if (out_bytes > 0xfffe) return STATUS_NAME_TOO_LONG;

    if (alloc)
    {
        dst->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, out_bytes + sizeof(WCHAR) );
        if (!dst->Buffer) return STATUS_NO_MEMORY;
        dst->MaximumLength = (USHORT)(out_bytes + sizeof(WCHAR));
    }
    else if (dst->MaximumLength < out_bytes)
    {
        return STATUS_BUFFER_OVERFLOW;
    }

    status = RtlUTF8ToUnicodeN( dst->Buffer, dst->MaximumLength, &out_bytes, src->Buffer, src->Length );
    if (status)
    {
        if (alloc)
        {
            RtlFreeHeap( GetProcessHeap(), 0, dst->Buffer );
            dst->Buffer = NULL;
            dst->MaximumLength = 0;
        }
        return status;
    }
    dst->Length = (USHORT)out_bytes;
    if (dst->MaximumLength >= out_bytes + sizeof(WCHAR))
        dst->Buffer[out_bytes / sizeof(WCHAR)] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlUnicodeStringToUTF8String( STRING *dst, const UNICODE_STRING *src, BOOLEAN alloc )
{
    ULONG out_bytes = 0;
    NTSTATUS status;

    if (!dst || !src) return STATUS_INVALID_PARAMETER;
    status = RtlUnicodeToUTF8N( NULL, 0, &out_bytes, src->Buffer, src->Length );
    if (status && status != STATUS_BUFFER_TOO_SMALL) return status;
    if (out_bytes > 0xfffe) return STATUS_NAME_TOO_LONG;

    if (alloc)
    {
        dst->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, out_bytes + 1 );
        if (!dst->Buffer) return STATUS_NO_MEMORY;
        dst->MaximumLength = (USHORT)(out_bytes + 1);
    }
    else if (dst->MaximumLength < out_bytes)
    {
        return STATUS_BUFFER_OVERFLOW;
    }

    status = RtlUnicodeToUTF8N( dst->Buffer, dst->MaximumLength, &out_bytes, src->Buffer, src->Length );
    if (status)
    {
        if (alloc)
        {
            RtlFreeHeap( GetProcessHeap(), 0, dst->Buffer );
            dst->Buffer = NULL;
            dst->MaximumLength = 0;
        }
        return status;
    }
    dst->Length = (USHORT)out_bytes;
    if (dst->MaximumLength >= out_bytes + 1)
        dst->Buffer[out_bytes] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlValidateUnicodeString( ULONG flags, const UNICODE_STRING *str )
{
    if (flags) return STATUS_INVALID_PARAMETER;
    if (!str) return STATUS_SUCCESS;
    if ((str->Length & 1) || (str->MaximumLength & 1) || str->Length > str->MaximumLength)
        return STATUS_INVALID_PARAMETER;
    if (str->MaximumLength && !str->Buffer)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlStringFromGUIDEx( const GUID *guid, UNICODE_STRING *str, BOOLEAN alloc )
{
    if (!guid || !str) return STATUS_INVALID_PARAMETER;
    if (alloc) return RtlStringFromGUID( guid, str );
    {
        UNICODE_STRING tmp;
        NTSTATUS status = RtlStringFromGUID( guid, &tmp );
        if (status) return status;
        if (str->MaximumLength < tmp.Length)
        {
            RtlFreeUnicodeString( &tmp );
            return STATUS_BUFFER_TOO_SMALL;
        }
        memcpy( str->Buffer, tmp.Buffer, tmp.Length );
        str->Length = tmp.Length;
        if (str->MaximumLength >= tmp.Length + sizeof(WCHAR))
            str->Buffer[tmp.Length / sizeof(WCHAR)] = 0;
        RtlFreeUnicodeString( &tmp );
        return STATUS_SUCCESS;
    }
}

typedef struct _RTL_BUFFER_LOCAL
{
    PUCHAR Buffer;
    PUCHAR StaticBuffer;
    SIZE_T Size;
    SIZE_T StaticSize;
    SIZE_T ReservedForAllocatedSize;
    PVOID ReservedForIMalloc;
} RTL_BUFFER_LOCAL;

typedef struct _RTL_UNICODE_STRING_BUFFER_LOCAL
{
    UNICODE_STRING String;
    RTL_BUFFER_LOCAL ByteBuffer;
    UCHAR MinimumStaticBufferForTerminalNul[sizeof(WCHAR)];
} RTL_UNICODE_STRING_BUFFER_LOCAL;

NTSTATUS WINAPI RtlpEnsureBufferSize( ULONG flags, void *buf_ptr, SIZE_T size )
{
    RTL_BUFFER_LOCAL *buf = buf_ptr;
    PUCHAR new_buf;

    if (flags || !buf) return STATUS_INVALID_PARAMETER;
    if (size <= buf->Size) return STATUS_SUCCESS;

    new_buf = RtlAllocateHeap( GetProcessHeap(), 0, size );
    if (!new_buf) return STATUS_NO_MEMORY;
    if (buf->Buffer && buf->Size)
        memcpy( new_buf, buf->Buffer, buf->Size );
    if (buf->Buffer && buf->Buffer != buf->StaticBuffer)
        RtlFreeHeap( GetProcessHeap(), 0, buf->Buffer );
    buf->Buffer = new_buf;
    buf->Size = size;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlMultiAppendUnicodeStringBuffer( void *dst_ptr, ULONG count, const UNICODE_STRING *srcs )
{
    RTL_UNICODE_STRING_BUFFER_LOCAL *dst = dst_ptr;
    SIZE_T needed;
    ULONG i;
    NTSTATUS status;

    if (!dst || (count && !srcs)) return STATUS_INVALID_PARAMETER;
    needed = dst->String.Length + sizeof(WCHAR);
    for (i = 0; i < count; i++) needed += srcs[i].Length;
    if (needed > 0xffff) return STATUS_NAME_TOO_LONG;

    status = RtlpEnsureBufferSize( 0, &dst->ByteBuffer, needed );
    if (status) return status;

    dst->String.Buffer = (WCHAR *)dst->ByteBuffer.Buffer;
    dst->String.MaximumLength = (USHORT)dst->ByteBuffer.Size;
    for (i = 0; i < count; i++)
    {
        if (srcs[i].Length && srcs[i].Buffer)
        {
            memcpy( (BYTE *)dst->String.Buffer + dst->String.Length, srcs[i].Buffer, srcs[i].Length );
            dst->String.Length += srcs[i].Length;
        }
    }
    dst->String.Buffer[dst->String.Length / sizeof(WCHAR)] = 0;
    return STATUS_SUCCESS;
}

BOOLEAN WINAPI RtlDoesNameContainWildCards( const UNICODE_STRING *name )
{
    USHORT i, len;

    if (!name || !name->Buffer) return FALSE;
    len = name->Length / sizeof(WCHAR);
    for (i = 0; i < len; i++)
    {
        WCHAR ch = name->Buffer[i];
        if (ch == '*' || ch == '?' || ch == '<' || ch == '>' || ch == '"')
            return TRUE;
    }
    return FALSE;
}

static BOOLEAN match_wildcard_u( const WCHAR *expr, USHORT elen, const WCHAR *name, USHORT nlen,
                                 BOOLEAN ignore_case )
{
    USHORT ei = 0, ni = 0, star_e = 0xffff, star_n = 0;

    while (ni < nlen)
    {
        if (ei < elen && (expr[ei] == '*' || expr[ei] == '<'))
        {
            star_e = ei++;
            star_n = ni;
        }
        else if (ei < elen && (expr[ei] == '?' || expr[ei] == '>' ||
                 (ignore_case ? RtlUpcaseUnicodeChar( expr[ei] ) == RtlUpcaseUnicodeChar( name[ni] )
                              : expr[ei] == name[ni])))
        {
            ei++;
            ni++;
        }
        else if (star_e != 0xffff)
        {
            ei = star_e + 1;
            ni = ++star_n;
        }
        else return FALSE;
    }
    while (ei < elen && (expr[ei] == '*' || expr[ei] == '<')) ei++;
    return ei == elen;
}

BOOLEAN WINAPI RtlIsNameInExpression( const UNICODE_STRING *expr, const UNICODE_STRING *name,
                                      BOOLEAN ignore_case, const WCHAR *upcase_table )
{
    if (!expr || !name) return FALSE;
    return match_wildcard_u( expr->Buffer, expr->Length / sizeof(WCHAR),
                             name->Buffer, name->Length / sizeof(WCHAR), ignore_case );
}

BOOLEAN WINAPI RtlIsNameInUnUpcasedExpression( const UNICODE_STRING *expr, const UNICODE_STRING *name,
                                               BOOLEAN ignore_case, const WCHAR *upcase_table )
{
    return RtlIsNameInExpression( expr, name, ignore_case, upcase_table );
}

NTSTATUS WINAPI RtlDosLongPathNameToNtPathName_U_WithStatus( const WCHAR *dos_path, UNICODE_STRING *nt_path,
                                                             WCHAR **file_part, CURDIR *rel_name )
{
    return RtlDosPathNameToNtPathName_U_WithStatus( dos_path, nt_path, file_part, rel_name );
}

NTSTATUS WINAPI RtlDosLongPathNameToRelativeNtPathName_U_WithStatus( const WCHAR *dos_path, UNICODE_STRING *nt_path,
                                                                     WCHAR **file_part, RTL_RELATIVE_NAME *rel_name )
{
    return RtlDosPathNameToRelativeNtPathName_U_WithStatus( dos_path, nt_path, file_part, rel_name );
}

NTSTATUS WINAPI RtlNtPathNameToDosPathName( ULONG flags, void *path_buf_ptr, ULONG *disposition,
                                            UNICODE_STRING *file_part )
{
    RTL_UNICODE_STRING_BUFFER_LOCAL *buf = path_buf_ptr;

    TRACE( "(%#lx, %p, %p, %p)\n", flags, path_buf_ptr, disposition, file_part );
    if (!buf) return STATUS_INVALID_PARAMETER;
    if (disposition) *disposition = 0;

    if (buf->String.Buffer && buf->String.Length >= 8 &&
        !memcmp( buf->String.Buffer, L"\\??\\", 8 ))
    {
        USHORT new_len = buf->String.Length - 8;
        memmove( buf->String.Buffer, buf->String.Buffer + 4, new_len + sizeof(WCHAR) );
        buf->String.Length = new_len;
        if (disposition) *disposition = 1;
    }
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlGetFullPathName_UstrEx( const UNICODE_STRING *file_name, UNICODE_STRING *static_str,
                                           UNICODE_STRING *dynamic_str, UNICODE_STRING **used_str,
                                           SIZE_T *file_part_prefix_len, BOOLEAN *name_invalid,
                                           RTL_PATH_TYPE *path_type, SIZE_T *length_needed )
{
    WCHAR *file_part = NULL;
    ULONG len;

    if (!file_name || !static_str) return STATUS_INVALID_PARAMETER;
    if (name_invalid) *name_invalid = FALSE;
    if (path_type) *path_type = RtlDetermineDosPathNameType_U( file_name->Buffer );

    len = RtlGetFullPathName_U( file_name->Buffer, static_str->MaximumLength,
                                static_str->Buffer, &file_part );
    if (length_needed) *length_needed = len + sizeof(WCHAR);
    if (!len) return STATUS_OBJECT_NAME_INVALID;

    if (len < static_str->MaximumLength)
    {
        static_str->Length = (USHORT)len;
        if (used_str) *used_str = static_str;
        if (file_part_prefix_len)
            *file_part_prefix_len = file_part ? (SIZE_T)(file_part - static_str->Buffer) : 0;
        return STATUS_SUCCESS;
    }

    if (dynamic_str)
    {
        dynamic_str->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, len + sizeof(WCHAR) );
        if (!dynamic_str->Buffer) return STATUS_NO_MEMORY;
        dynamic_str->MaximumLength = (USHORT)(len + sizeof(WCHAR));
        len = RtlGetFullPathName_U( file_name->Buffer, dynamic_str->MaximumLength,
                                    dynamic_str->Buffer, &file_part );
        dynamic_str->Length = (USHORT)len;
        if (used_str) *used_str = dynamic_str;
        if (file_part_prefix_len)
            *file_part_prefix_len = file_part ? (SIZE_T)(file_part - dynamic_str->Buffer) : 0;
        return STATUS_SUCCESS;
    }
    return STATUS_BUFFER_TOO_SMALL;
}

NTSTATUS WINAPI RtlAppendPathElement( ULONG flags, void *buf_ptr, const UNICODE_STRING *element )
{
    RTL_UNICODE_STRING_BUFFER_LOCAL *buf = buf_ptr;
    static const WCHAR sep_w[] = L"\\";
    UNICODE_STRING parts[2];
    ULONG count = 0;

    if (!buf || !element) return STATUS_INVALID_PARAMETER;
    if (buf->String.Length && buf->String.Buffer[buf->String.Length / sizeof(WCHAR) - 1] != '\\')
    {
        parts[count].Buffer = (WCHAR *)sep_w;
        parts[count].Length = sizeof(WCHAR);
        parts[count].MaximumLength = sizeof(sep_w);
        count++;
    }
    parts[count++] = *element;
    return RtlMultiAppendUnicodeStringBuffer( buf, count, parts );
}

NTSTATUS WINAPI RtlDosSearchPath_Ustr( ULONG flags, const UNICODE_STRING *path,
                                       const UNICODE_STRING *file_name, const UNICODE_STRING *ext,
                                       UNICODE_STRING *caller_buf, UNICODE_STRING *dynamic_str,
                                       UNICODE_STRING **full_name_out, SIZE_T *file_part_size,
                                       SIZE_T *length_needed )
{
    TRACE( "(%#lx, %s, %s, %s)\n", flags, debugstr_us(path), debugstr_us(file_name), debugstr_us(ext) );
    if (length_needed) *length_needed = 0;
    return STATUS_NO_SUCH_FILE;
}

NTSTATUS WINAPI RtlDosApplyFileIsolationRedirection_Ustr( ULONG flags, const UNICODE_STRING *orig_name,
                                                          const UNICODE_STRING *ext, UNICODE_STRING *static_str,
                                                          UNICODE_STRING *dynamic_str, UNICODE_STRING **new_name,
                                                          ULONG *new_flags, SIZE_T *file_name_size,
                                                          SIZE_T *required_len )
{
    TRACE( "(%#lx, %s)\n", flags, debugstr_us(orig_name) );
    return STATUS_SXS_KEY_NOT_FOUND;
}

NTSTATUS WINAPI RtlReplaceSystemDirectoryInPath( UNICODE_STRING *path, USHORT machine,
                                                 USHORT target_machine, BOOLEAN include_slash )
{
    TRACE( "(%s, %#x, %#x, %u)\n", debugstr_us(path), machine, target_machine, include_slash );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlConstructCrossVmEventPath( const GUID *vm_id, const UNICODE_STRING *name, UNICODE_STRING *out )
{
    TRACE( "(%s, %s, %p)\n", debugstr_guid(vm_id), debugstr_us(name), out );
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlConstructCrossVmMutexPath( const GUID *vm_id, const UNICODE_STRING *name, UNICODE_STRING *out )
{
    TRACE( "(%s, %s, %p)\n", debugstr_guid(vm_id), debugstr_us(name), out );
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlDecompressBufferEx( USHORT format, PUCHAR uncompressed, ULONG uncompressed_size,
                                       PUCHAR compressed, ULONG compressed_size,
                                       ULONG *final_size, void *workspace )
{
    return RtlDecompressBuffer( format, uncompressed, uncompressed_size,
                                compressed, compressed_size, final_size );
}

NTSTATUS WINAPI RtlLoadString( HMODULE module, ULONG id, const WCHAR *lang, ULONG flags,
                               const WCHAR **str_out, USHORT *len_out, WCHAR *lang_out, ULONG *lang_len )
{
    TRACE( "(%p, %lu, %s, %#lx)\n", module, id, debugstr_w(lang), flags );
    if (str_out) *str_out = NULL;
    if (len_out) *len_out = 0;
    return STATUS_RESOURCE_NAME_NOT_FOUND;
}

NTSTATUS WINAPI RtlGetFileMUIPath( ULONG flags, const WCHAR *file_path, WCHAR *language,
                                   ULONG *language_len, WCHAR *mui_path, ULONG *mui_path_len,
                                   ULONGLONG *enumerator )
{
    TRACE( "(%#lx, %s)\n", flags, debugstr_w(file_path) );
    return STATUS_NO_MORE_FILES;
}

NTSTATUS WINAPI RtlConvertLCIDToString( LCID lcid, ULONG base, ULONG padding, WCHAR *out, ULONG out_len )
{
    WCHAR tmp[16];
    UNICODE_STRING us = { 0, sizeof(tmp), tmp };
    NTSTATUS status;
    ULONG chars;

    if (!out || !out_len) return STATUS_INVALID_PARAMETER;
    status = RtlIntegerToUnicodeString( lcid, base ? base : 16, &us );
    if (status) return status;
    chars = us.Length / sizeof(WCHAR);
    if (chars + 1 > out_len) return STATUS_BUFFER_TOO_SMALL;
    memcpy( out, tmp, us.Length );
    out[chars] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlComputeImportTableHash( HANDLE file, char *hash, ULONG hash_size )
{
    TRACE( "(%p, %p, %lu)\n", file, hash, hash_size );
    if (!hash || hash_size < 16) return STATUS_INVALID_PARAMETER;
    memset( hash, 0, 16 );
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlCanonicalizeDomainName( UNICODE_STRING *out, const UNICODE_STRING *in, ULONG flags )
{
    if (!out || !in) return STATUS_INVALID_PARAMETER;
    return RtlDowncaseUnicodeString( out, in, TRUE );
}

NTSTATUS WINAPI RtlDnsHostNameToComputerName( UNICODE_STRING *computer_name,
                                              const UNICODE_STRING *dns_name, BOOLEAN alloc )
{
    USHORT i, chars, copy_chars;

    if (!computer_name || !dns_name || !dns_name->Buffer) return STATUS_INVALID_PARAMETER;
    chars = dns_name->Length / sizeof(WCHAR);
    for (i = 0; i < chars; i++)
        if (dns_name->Buffer[i] == '.') break;
    copy_chars = i > 15 ? 15 : i;

    if (alloc)
    {
        computer_name->Buffer = RtlAllocateHeap( GetProcessHeap(), 0, (copy_chars + 1) * sizeof(WCHAR) );
        if (!computer_name->Buffer) return STATUS_NO_MEMORY;
        computer_name->MaximumLength = (copy_chars + 1) * sizeof(WCHAR);
    }
    else if (computer_name->MaximumLength < copy_chars * sizeof(WCHAR))
    {
        return STATUS_BUFFER_OVERFLOW;
    }

    for (i = 0; i < copy_chars; i++)
        computer_name->Buffer[i] = RtlUpcaseUnicodeChar( dns_name->Buffer[i] );
    computer_name->Length = copy_chars * sizeof(WCHAR);
    if (computer_name->MaximumLength >= (copy_chars + 1) * sizeof(WCHAR))
        computer_name->Buffer[copy_chars] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI RtlpApplyLengthFunction( ULONG flags, ULONG struct_size, void *data,
                                         NTSTATUS (WINAPI *length_fn)(ULONG, void *, SIZE_T *) )
{
    SIZE_T len = 0;
    if (!data || !length_fn) return STATUS_INVALID_PARAMETER;
    return length_fn( flags, data, &len );
}
