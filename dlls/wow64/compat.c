/*
 * WoW64 compatibility exports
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
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "wow64_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wow);

NTSTATUS WINAPI RedirectDosPath( const WCHAR *src, WCHAR *dst, ULONG dst_len, ULONG flags )
{
    FIXME( "(%s, %p, %lu, %#lx) stub\n", debugstr_w(src), dst, dst_len, flags );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RedirectDosPathUnicode( const UNICODE_STRING *src, UNICODE_STRING *dst, ULONG flags )
{
    FIXME( "(%p, %p, %#lx) stub\n", src, dst, flags );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI RedirectObjectName( OBJECT_ATTRIBUTES *attr, void *ctx )
{
    TRACE( "(%p, %p)\n", attr, ctx );
    if (!attr) return STATUS_INVALID_PARAMETER;
    get_file_redirect( attr );
    return STATUS_SUCCESS;
}

void * WINAPI Wow64AllocThreadHeap( SIZE_T size )
{
    return RtlAllocateHeap( GetProcessHeap(), 0, size );
}

void * WINAPI Wow64AllocateHeap( SIZE_T size )
{
    return RtlAllocateHeap( GetProcessHeap(), 0, size );
}

BOOLEAN WINAPI Wow64FreeHeap( void *ptr )
{
    return RtlFreeHeap( GetProcessHeap(), 0, ptr );
}

BOOLEAN WINAPI Wow64FreeThreadHeap( void *ptr )
{
    return RtlFreeHeap( GetProcessHeap(), 0, ptr );
}

BOOLEAN WINAPI Wow64CheckIfNXEnabled( void )
{
    TRACE( "()\n" );
    return TRUE;
}

NTSTATUS WINAPI Wow64DispatchExceptionCHPE( EXCEPTION_RECORD *rec, CONTEXT *ctx )
{
    FIXME( "(%p, %p) stub\n", rec, ctx );
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI Wow64EmulateAtlThunk( void *thunk, void *ctx )
{
    FIXME( "(%p, %p) stub\n", thunk, ctx );
    return STATUS_NOT_IMPLEMENTED;
}

BOOLEAN WINAPI Wow64IsStackExtentsCheckEnforced( void )
{
    TRACE( "()\n" );
    return FALSE;
}

void WINAPIV Wow64LogPrint( ULONG flags, const char *format, ... )
{
    TRACE( "(%#lx, %s)\n", flags, debugstr_a(format) );
}

void WINAPI Wow64NotifyUnsimulateComplete( void )
{
    TRACE( "()\n" );
}

void WINAPI Wow64PrepareForDebuggerAttach( void )
{
    TRACE( "()\n" );
}

OBJECT_ATTRIBUTES * WINAPI Wow64ShallowThunkAllocObjectAttributes32TO64_FNC( const OBJECT_ATTRIBUTES32 *src )
{
    struct object_attr64 *out;

    if (!src) return NULL;
    if (!(out = Wow64AllocateTemp( sizeof(*out) ))) return NULL;
    return objattr_32to64( out, src );
}

SECURITY_QUALITY_OF_SERVICE * WINAPI Wow64ShallowThunkAllocSecurityQualityOfService32TO64_FNC(
        const SECURITY_QUALITY_OF_SERVICE *src )
{
    SECURITY_QUALITY_OF_SERVICE *out;

    if (!src) return NULL;
    if (!(out = Wow64AllocateTemp( sizeof(*out) ))) return NULL;
    *out = *src;
    return out;
}

SIZE_T * WINAPI Wow64ShallowThunkSIZE_T32TO64( SIZE_T *dst, const ULONG *src )
{
    if (!src) return NULL;
    *dst = *src;
    return dst;
}

ULONG * WINAPI Wow64ShallowThunkSIZE_T64TO32( ULONG *dst, const SIZE_T *src )
{
    if (!src) return NULL;
    *dst = (*src > 0xffffffffu) ? 0xffffffffu : (ULONG)*src;
    return dst;
}

NTSTATUS WINAPI Wow64SuspendLocalProcess( HANDLE process )
{
    TRACE( "(%p)\n", process );
    return NtSuspendProcess( process );
}

NTSTATUS WINAPI Wow64SuspendLocalThread( HANDLE thread, ULONG *count )
{
    TRACE( "(%p, %p)\n", thread, count );
    return NtSuspendThread( thread, count );
}

BOOLEAN WINAPI Wow64ValidateUserCallTarget( ULONG_PTR target, ULONG flags, ULONG arg3 )
{
    TRACE( "(%Ix, %#lx, %#lx)\n", target, flags, arg3 );
    return TRUE;
}

LONG WINAPI Wow64ValidateUserCallTargetFilter( EXCEPTION_POINTERS *ptrs, ULONG_PTR arg2,
        ULONG arg3, ULONG arg4, ULONG *result )
{
    TRACE( "(%p, %Ix, %#lx, %#lx, %p)\n", ptrs, arg2, arg3, arg4, result );
    if (result) *result = 0;
    return EXCEPTION_CONTINUE_SEARCH;
}
