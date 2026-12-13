/*
 * Copyright 2016 Hans Leidekker for CodeWeavers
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

#include "ntstatus.h"
#define WIN32_NO_STATUS
#define _ADVAPI32_
#include "windef.h"
#include "winbase.h"
#include "rpc.h"
#include "sspi.h"
#include "wincred.h"
#include "ntsecapi.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(sspicli);

struct auth_identity_marshalled
{
    ULONG version;
    ULONG length;
    ULONG user_off;
    ULONG user_len;
    ULONG domain_off;
    ULONG domain_len;
    ULONG password_off;
    ULONG password_len;
    ULONG flags;
    ULONG package_list_off;
    ULONG package_list_len;
};

/***********************************************************************
 *		SspiEncodeStringsAsAuthIdentity (SECUR32.0)
 */
SECURITY_STATUS SEC_ENTRY SspiEncodeStringsAsAuthIdentity(
    const WCHAR *username, const WCHAR *domainname, const WCHAR *creds,
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE *opaque_id )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *id;
    DWORD len_username = 0, len_domainname = 0, len_password = 0, size;
    WCHAR *ptr;

    TRACE( "%s %s %s %p\n", debugstr_w(username), debugstr_w(domainname),
           debugstr_w(creds), opaque_id );

    if (!username && !domainname && !creds) return SEC_E_INVALID_TOKEN;

    if (username) len_username = lstrlenW( username );
    if (domainname) len_domainname = lstrlenW( domainname );
    if (creds) len_password = lstrlenW( creds );

    size = sizeof(*id) + (len_username + len_domainname + len_password) * sizeof(WCHAR) + sizeof(DWORD);
    if (!(id = calloc( 1, size ))) return ERROR_OUTOFMEMORY;
    ptr = (WCHAR *)(id + 1);

    id->Version = SEC_WINNT_AUTH_IDENTITY_VERSION;
    id->Length = sizeof(*id);
    id->Flags = SEC_WINNT_AUTH_IDENTITY_UNICODE | SEC_WINNT_AUTH_IDENTITY_MARSHALLED;
    if (username)
    {
        memcpy( ptr, username, len_username * sizeof(WCHAR) );
        id->User       = ptr;
        id->UserLength = len_username;
        ptr += len_username;
    }
    if (domainname)
    {
        memcpy( ptr, domainname, len_domainname * sizeof(WCHAR) );
        id->Domain       = ptr;
        id->DomainLength = len_domainname;
        ptr += len_domainname;
    }
    if (creds)
    {
        memcpy( ptr, creds, len_password * sizeof(WCHAR) );
        id->Password       = ptr;
        id->PasswordLength = len_password;
    }

    *opaque_id = id;
    return SEC_E_OK;
}

/***********************************************************************
 *		SspiZeroAuthIdentity (SECUR32.0)
 */
void SEC_ENTRY SspiZeroAuthIdentity( PSEC_WINNT_AUTH_IDENTITY_OPAQUE opaque_id )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)opaque_id;
    ULONG char_size;

    TRACE( "%p\n", opaque_id );

    if (!idex) return;

    if (idex->Version >= 0x10000)
    {
        SEC_WINNT_AUTH_IDENTITY_W *id = (SEC_WINNT_AUTH_IDENTITY_W *)opaque_id;

        char_size = id->Flags & SEC_WINNT_AUTH_IDENTITY_ANSI ? sizeof(char) : sizeof(WCHAR);
        memset( id->Password, 0, id->PasswordLength * char_size );
    }
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
    {
        char_size = idex->Flags & SEC_WINNT_AUTH_IDENTITY_ANSI ? sizeof(char) : sizeof(WCHAR);
        memset( idex->Password, 0, idex->PasswordLength * char_size );
    }
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
    {
        SEC_WINNT_AUTH_IDENTITY_EX2 *id = (SEC_WINNT_AUTH_IDENTITY_EX2 *)opaque_id;

        memset( (char *)id + id->PackedCredentialsOffset, 0, id->PackedCredentialsLength );
    }
    else
    {
        FIXME( "auth identity format not handled: %lu\n", idex->Version );
    }
}

static WCHAR *dup_auth_str( void *data, ULONG len, ULONG flags )
{
    ULONG ret_len;
    WCHAR *ret;

    if (!len) return NULL;

    if (flags & SEC_WINNT_AUTH_IDENTITY_ANSI)
    {
        ret_len = MultiByteToWideChar( CP_ACP, 0, data, len, NULL, 0 );
        ret = LocalAlloc( LMEM_FIXED, (ret_len + 1) * sizeof(WCHAR) );
        if (!ret) return ret;
        MultiByteToWideChar( CP_ACP, 0, data, len, ret, ret_len );
        ret[ret_len] = 0;
        return ret;
    }

    ret = LocalAlloc( LMEM_FIXED, (len + 1) * sizeof(WCHAR) );
    if (!ret) return ret;
    memcpy( ret, data, len * sizeof(WCHAR) );
    ret[len] = 0;
    return ret;
}

/***********************************************************************
 *		SspiEncodeAuthIdentityAsStrings (SECUR32.0)
 */
SECURITY_STATUS SEC_ENTRY SspiEncodeAuthIdentityAsStrings(
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE opaque_id, PCWSTR *username,
    PCWSTR *domainname, PCWSTR *creds )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)opaque_id;

    TRACE("%p %p %p %p\n", opaque_id, username, domainname, creds);

    if (idex->Version >= 0x10000)
    {
        SEC_WINNT_AUTH_IDENTITY_W *id = (SEC_WINNT_AUTH_IDENTITY_W *)opaque_id;

        *username = dup_auth_str( id->User, id->UserLength, id->Flags );
        *domainname = dup_auth_str( id->Domain, id->DomainLength, id->Flags );
        *creds = dup_auth_str( id->Password, id->PasswordLength, id->Flags );

    }
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
    {
        *username = dup_auth_str( idex->User, idex->UserLength, idex->Flags );
        *domainname = dup_auth_str( idex->Domain, idex->DomainLength, idex->Flags );
        *creds = dup_auth_str( idex->Password, idex->PasswordLength, idex->Flags );
    }
    else
    {
        FIXME( "auth identity format not handled: %lu\n", idex->Version );
        return SEC_E_INTERNAL_ERROR;
    }

    return SEC_E_OK;
}

/***********************************************************************
 *		SspiFreeAuthIdentity (SECUR32.0)
 */
void SEC_ENTRY SspiFreeAuthIdentity( PSEC_WINNT_AUTH_IDENTITY_OPAQUE opaque_id )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)opaque_id;

    TRACE( "%p\n", opaque_id );

    SspiZeroAuthIdentity( opaque_id );

    if (idex->Version >= 0x10000)
    {
        SEC_WINNT_AUTH_IDENTITY_W *id = (SEC_WINNT_AUTH_IDENTITY_W *)opaque_id;

        if (!(id->Flags & SEC_WINNT_AUTH_IDENTITY_MARSHALLED))
        {
            SspiLocalFree( id->User );
            SspiLocalFree( id->Domain );
            SspiLocalFree( id->Password );
        }
    }
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
    {
        if (!(idex->Flags & SEC_WINNT_AUTH_IDENTITY_MARSHALLED))
        {
            SspiLocalFree( idex->User );
            SspiLocalFree( idex->Domain );
            SspiLocalFree( idex->Password );
        }
    }
    else if (idex->Version != SEC_WINNT_AUTH_IDENTITY_VERSION_2)
    {
        FIXME( "auth identity format not handled: %lu\n", idex->Version );
    }
    SspiLocalFree( opaque_id );
}

/***********************************************************************
 *		SspiLocalFree (SECUR32.0)
 */
void SEC_ENTRY SspiLocalFree( void *ptr )
{
    TRACE( "%p\n", ptr );
    LocalFree( ptr );
}

/***********************************************************************
 *		SspiPrepareForCredWrite (SECUR32.0)
 */
SECURITY_STATUS SEC_ENTRY SspiPrepareForCredWrite( PSEC_WINNT_AUTH_IDENTITY_OPAQUE opaque_id,
    PCWSTR target, PULONG type, PCWSTR *targetname, PCWSTR *username, PUCHAR *blob, PULONG size )
{
    const WCHAR *user, *domain, *password;
    SECURITY_STATUS status;
    WCHAR *str, *str2;
    ULONG len;

    FIXME( "%p %s %p %p %p %p %p\n", opaque_id, debugstr_w(target), type, targetname, username,
           blob, size );

    status = SspiEncodeAuthIdentityAsStrings( opaque_id, &user, &domain, &password );
    if (status) return status;

    if (domain)
    {
        len = (wcslen( user ) + wcslen( domain ) + 2) * sizeof(WCHAR);
        if (!(str = LocalAlloc( LMEM_FIXED, len ))) goto err;
        wcscpy( str, domain );
        wcscat( str, L"\\" );
        wcscat( str, user );
    }
    else
    {
        len = (wcslen( user ) + 1) * sizeof(WCHAR);
        if (!(str = LocalAlloc( LMEM_FIXED, len ))) goto err;
        wcscpy( str, user );
    }

    str2 = LocalAlloc( LMEM_FIXED, target ? (wcslen( target ) + 1) * sizeof(WCHAR) : len );
    str2 = target ? wcsdup( target ) : wcsdup( str );
    if (!str2) goto err;
    wcscpy( str2, target ? target : str );

    SspiLocalFree( (void *)user );
    SspiLocalFree( (void *)domain );

    *type = CRED_TYPE_DOMAIN_PASSWORD;
    *username = str;
    *targetname = str2;
    *blob = (UCHAR *)password;
    *size = wcslen( password ) * sizeof(WCHAR);
    return SEC_E_OK;

err:
    SspiLocalFree( (void *)user );
    SspiLocalFree( (void *)domain );
    if (password) SecureZeroMemory( (void *)password, wcslen(password) * sizeof(WCHAR) );
    SspiLocalFree( (void *)password );
    SspiLocalFree( (void *)str );
    return SEC_E_INSUFFICIENT_MEMORY;
}

/***********************************************************************
 *		SspiMarshalAuthIdentity
 */
SECURITY_STATUS SEC_ENTRY SspiMarshalAuthIdentity(
        PSEC_WINNT_AUTH_IDENTITY_OPAQUE opaque_id, ULONG *len, char **byte_array )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = opaque_id;
    struct auth_identity_marshalled *marshalled;
    ULONG size, char_size;
    BYTE *data;

    TRACE( "%p %p %p\n", opaque_id, len, byte_array );

    if (idex->Version >= 0x10000)
    {
        SEC_WINNT_AUTH_IDENTITY_W *id = (SEC_WINNT_AUTH_IDENTITY_W *)opaque_id;

        char_size = id->Flags & SEC_WINNT_AUTH_IDENTITY_ANSI ? sizeof(char) : sizeof(WCHAR);
        size = id->UserLength + id->DomainLength + id->PasswordLength;
        size = sizeof(*marshalled) + size * char_size + sizeof(DWORD);

        marshalled = LocalAlloc( LMEM_FIXED, size );
        if (!marshalled) return SEC_E_INSUFFICIENT_MEMORY;
        memset( marshalled, 0, sizeof(*marshalled) );
        data = (BYTE *)(marshalled + 1);

        marshalled->version = SEC_WINNT_AUTH_IDENTITY_VERSION;
        marshalled->length = sizeof(*marshalled);
        if (id->User)
        {
            marshalled->user_off = data - (BYTE *)marshalled;
            memcpy( data, id->User, id->UserLength * char_size );
            data += id->UserLength * char_size;
        }
        marshalled->user_len = id->UserLength;
        if (id->Domain)
        {
            marshalled->domain_off = data - (BYTE *)marshalled;
            memcpy( data, id->Domain, id->DomainLength * char_size );
            data += id->DomainLength * char_size;
        }
        marshalled->domain_len = id->DomainLength;
        if (id->Password)
        {
            marshalled->password_off = data - (BYTE *)marshalled;
            memcpy( data, id->Password, id->PasswordLength * char_size );
            data += id->PasswordLength * char_size;
        }
        marshalled->password_len = id->PasswordLength;
        marshalled->flags = id->Flags;

        *len = size;
        *byte_array = (char *)marshalled;
    }
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
    {
        char_size = idex->Flags & SEC_WINNT_AUTH_IDENTITY_ANSI ? sizeof(char) : sizeof(WCHAR);
        size = idex->UserLength + idex->DomainLength + idex->PasswordLength + idex->PackageListLength;
        size = sizeof(*marshalled) + size * char_size + sizeof(DWORD);

        marshalled = LocalAlloc( LMEM_FIXED, size );
        if (!marshalled) return SEC_E_INSUFFICIENT_MEMORY;
        memset( marshalled, 0, sizeof(*marshalled) );
        data = (BYTE *)(marshalled + 1);

        marshalled->version = SEC_WINNT_AUTH_IDENTITY_VERSION;
        marshalled->length = sizeof(*marshalled);
        if (idex->User)
        {
            marshalled->user_off = data - (BYTE *)marshalled;
            memcpy( data, idex->User, idex->UserLength * char_size );
            data += idex->UserLength * char_size;
        }
        marshalled->user_len = idex->UserLength;
        if (idex->Domain)
        {
            marshalled->domain_off = data - (BYTE *)marshalled;
            memcpy( data, idex->Domain, idex->DomainLength * char_size );
            data += idex->DomainLength * char_size;
        }
        marshalled->domain_len = idex->DomainLength;
        if (idex->Password)
        {
            marshalled->password_off = data - (BYTE *)marshalled;
            memcpy( data, idex->Password, idex->PasswordLength * char_size );
            data += idex->PasswordLength * char_size;
        }
        marshalled->password_len = idex->PasswordLength;
        marshalled->flags = idex->Flags;
        if (idex->PackageList)
        {
            marshalled->package_list_off = data - (BYTE *)marshalled;
            memcpy( data, idex->PackageList, idex->PackageListLength * char_size );
            data += idex->PackageListLength * char_size;
        }
        marshalled->package_list_len = idex->PackageListLength;

        *len = size;
        *byte_array = (char *)marshalled;
    }
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
    {
        SEC_WINNT_AUTH_IDENTITY_EX2 *id = (SEC_WINNT_AUTH_IDENTITY_EX2 *)opaque_id;

        *byte_array = LocalAlloc( LMEM_FIXED, id->cbStructureLength );
        if (!*byte_array) return SEC_E_INSUFFICIENT_MEMORY;
        memcpy( *byte_array, id, id->cbStructureLength );

        *len = id->cbStructureLength;
    }
    else
    {
        FIXME( "auth identity format not handled: %lu\n", idex->Version );
        return SEC_E_INTERNAL_ERROR;
    }

    return SEC_E_OK;
}

/***********************************************************************
 *		SspiUnmarshalAuthIdentity
 */
SECURITY_STATUS SEC_ENTRY SspiUnmarshalAuthIdentity(
        ULONG len, char *byte_array, PSEC_WINNT_AUTH_IDENTITY_OPAQUE *opaque_id )
{
    struct auth_identity_marshalled *marshalled = (struct auth_identity_marshalled *)byte_array;

    TRACE( "%lu %p %p\n", len, byte_array, opaque_id );

    if (len < sizeof(*marshalled)) return SEC_E_INVALID_TOKEN;

    if (marshalled->version == SEC_WINNT_AUTH_IDENTITY_VERSION)
    {
        SEC_WINNT_AUTH_IDENTITY_EXW *ret;
        ULONG size, char_size;
        BYTE *data;

        if (marshalled->length != sizeof(*marshalled)) return SEC_E_INVALID_TOKEN;

        char_size = marshalled->flags & SEC_WINNT_AUTH_IDENTITY_ANSI ? sizeof(char) : sizeof(WCHAR);
        size = marshalled->user_len + marshalled->domain_len +
            marshalled->password_len + marshalled->package_list_len;
        size = sizeof(*ret) + size * char_size;
        ret = LocalAlloc( LMEM_FIXED, size );
        if (!ret) return SEC_E_INSUFFICIENT_MEMORY;
        memset( ret, 0, size );

        data = (BYTE *)(ret + 1);
        ret->Version = SEC_WINNT_AUTH_IDENTITY_VERSION;
        ret->Length = sizeof(*ret);
        if (marshalled->user_off)
        {
            ret->User = (WCHAR *)data;
            memcpy( data, (BYTE *)marshalled + marshalled->user_off, marshalled->user_len * char_size );
            data += marshalled->user_len * char_size;
        }
        ret->UserLength = marshalled->user_len;
        if (marshalled->domain_off)
        {
            ret->Domain = (WCHAR *)data;
            memcpy( data, (BYTE *)marshalled + marshalled->domain_off, marshalled->domain_len * char_size );
            data += marshalled->domain_len * char_size;
        }
        ret->DomainLength = marshalled->domain_len;
        if (marshalled->password_off)
        {
            ret->Password = (WCHAR *)data;
            memcpy( data, (BYTE *)marshalled + marshalled->password_off, marshalled->password_len * char_size );
            data += marshalled->password_len * char_size;
        }
        ret->PasswordLength = marshalled->password_len;
        ret->Flags = marshalled->flags | SEC_WINNT_AUTH_IDENTITY_MARSHALLED;
        if (marshalled->package_list_off)
        {
            ret->PackageList = (WCHAR *)data;
            memcpy( data, (BYTE *)marshalled + marshalled->package_list_off,
                    marshalled->package_list_len * char_size );
            data += marshalled->package_list_len * char_size;
        }
        ret->PackageListLength = marshalled->package_list_len;

        *opaque_id = ret;
        return SEC_E_OK;
    }
    else if (marshalled->version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
    {
        SEC_WINNT_AUTH_IDENTITY_EX2 *id, *ret;

        id = (SEC_WINNT_AUTH_IDENTITY_EX2 *)marshalled;
        if (id->cbStructureLength > len) return SEC_E_INVALID_TOKEN;
        ret = LocalAlloc( LMEM_FIXED, sizeof(*ret) );
        if (!ret) return SEC_E_INSUFFICIENT_MEMORY;
        memcpy( ret, id, id->cbStructureLength );

        *opaque_id = ret;
        return SEC_E_OK;
    }

    return SEC_E_INVALID_TOKEN;
}

SECURITY_STATUS SEC_ENTRY SspiUnmarshalAuthIdentityInternal(
    ULONG flags, ULONG len, char *byte_array, PSEC_WINNT_AUTH_IDENTITY_OPAQUE *opaque_id )
{
    TRACE( "%#lx, %lu, %p, %p\n", flags, len, byte_array, opaque_id );
    return SspiUnmarshalAuthIdentity( len, byte_array, opaque_id );
}

SECURITY_STATUS SEC_ENTRY SspiValidateAuthIdentity( PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)auth_data;

    TRACE( "%p\n", auth_data );

    if (!idex) return SEC_E_INVALID_TOKEN;

    if (idex->Version >= 0x10000)
    {
        SEC_WINNT_AUTH_IDENTITY_W *id = (SEC_WINNT_AUTH_IDENTITY_W *)auth_data;
        if ((id->UserLength && !id->User) || (id->DomainLength && !id->Domain) ||
            (id->PasswordLength && !id->Password))
            return SEC_E_INVALID_TOKEN;
        return SEC_E_OK;
    }
    if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
    {
        if (idex->Length < sizeof(*idex)) return SEC_E_INVALID_TOKEN;
        if ((idex->UserLength && !idex->User) || (idex->DomainLength && !idex->Domain) ||
            (idex->PasswordLength && !idex->Password) ||
            (idex->PackageListLength && !idex->PackageList))
            return SEC_E_INVALID_TOKEN;
        return SEC_E_OK;
    }
    if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
    {
        SEC_WINNT_AUTH_IDENTITY_EX2 *id2 = (SEC_WINNT_AUTH_IDENTITY_EX2 *)auth_data;
        if (id2->cbHeaderLength < sizeof(*id2) || id2->cbStructureLength < id2->cbHeaderLength)
            return SEC_E_INVALID_TOKEN;
        return SEC_E_OK;
    }
    return SEC_E_INVALID_TOKEN;
}

SECURITY_STATUS SEC_ENTRY SspiCopyAuthIdentity(
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data, PSEC_WINNT_AUTH_IDENTITY_OPAQUE *copy )
{
    SECURITY_STATUS status;
    ULONG len = 0;
    char *marshalled = NULL;

    TRACE( "%p, %p\n", auth_data, copy );

    if (!copy) return SEC_E_INVALID_PARAMETER;
    *copy = NULL;
    if (!auth_data) return SEC_E_INVALID_TOKEN;

    status = SspiMarshalAuthIdentity( auth_data, &len, &marshalled );
    if (status != SEC_E_OK) return status;

    status = SspiUnmarshalAuthIdentity( len, marshalled, copy );
    if (marshalled)
    {
        SecureZeroMemory( marshalled, len );
        SspiLocalFree( marshalled );
    }
    return status;
}

static BOOL opt_wcsicmp( const WCHAR *a, const WCHAR *b )
{
    if (!a && !b) return TRUE;
    if (!a || !b) return FALSE;
    return !wcsicmp( a, b );
}

static BOOL opt_wcscmp( const WCHAR *a, const WCHAR *b )
{
    if (!a && !b) return TRUE;
    if (!a || !b) return FALSE;
    return !wcscmp( a, b );
}

SECURITY_STATUS SEC_ENTRY SspiCompareAuthIdentities(
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE id1, PSEC_WINNT_AUTH_IDENTITY_OPAQUE id2,
    PBOOLEAN same_user, PBOOLEAN same_client )
{
    const WCHAR *u1 = NULL, *d1 = NULL, *p1 = NULL;
    const WCHAR *u2 = NULL, *d2 = NULL, *p2 = NULL;
    SECURITY_STATUS s1, s2;
    BOOL su, sc;

    TRACE( "%p, %p, %p, %p\n", id1, id2, same_user, same_client );

    if (!id1 || !id2) return SEC_E_INVALID_TOKEN;

    s1 = SspiEncodeAuthIdentityAsStrings( id1, &u1, &d1, &p1 );
    if (s1 != SEC_E_OK) return s1;
    s2 = SspiEncodeAuthIdentityAsStrings( id2, &u2, &d2, &p2 );
    if (s2 != SEC_E_OK)
    {
        SspiLocalFree( (void *)u1 );
        SspiLocalFree( (void *)d1 );
        SspiLocalFree( (void *)p1 );
        return s2;
    }

    su = opt_wcsicmp( u1, u2 ) && opt_wcsicmp( d1, d2 );
    sc = su && opt_wcscmp( p1, p2 );
    if (same_user) *same_user = su;
    if (same_client) *same_client = sc;

    SspiLocalFree( (void *)u1 );
    SspiLocalFree( (void *)d1 );
    SspiLocalFree( (void *)p1 );
    SspiLocalFree( (void *)u2 );
    SspiLocalFree( (void *)d2 );
    SspiLocalFree( (void *)p2 );
    return SEC_E_OK;
}

BOOLEAN SEC_ENTRY SspiIsAuthIdentityEncrypted( PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)auth_data;

    TRACE( "%p\n", auth_data );

    if (!idex) return FALSE;
    if (idex->Version >= 0x10000)
        return (((SEC_WINNT_AUTH_IDENTITY_W *)auth_data)->Flags & SEC_WINNT_AUTH_IDENTITY_ENCRYPTED) != 0;
    if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
        return (idex->Flags & SEC_WINNT_AUTH_IDENTITY_ENCRYPTED) != 0;
    if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
        return (((SEC_WINNT_AUTH_IDENTITY_EX2 *)auth_data)->Flags & SEC_WINNT_AUTH_IDENTITY_ENCRYPTED) != 0;
    return FALSE;
}

SECURITY_STATUS SEC_ENTRY SspiEncryptAuthIdentityEx( ULONG options, PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)auth_data;

    TRACE( "%#lx, %p\n", options, auth_data );

    if (!idex) return SEC_E_INVALID_TOKEN;
    if (idex->Version >= 0x10000)
        ((SEC_WINNT_AUTH_IDENTITY_W *)auth_data)->Flags |= SEC_WINNT_AUTH_IDENTITY_ENCRYPTED;
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
        idex->Flags |= SEC_WINNT_AUTH_IDENTITY_ENCRYPTED;
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
        ((SEC_WINNT_AUTH_IDENTITY_EX2 *)auth_data)->Flags |= SEC_WINNT_AUTH_IDENTITY_ENCRYPTED;
    else
        return SEC_E_INVALID_TOKEN;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SspiEncryptAuthIdentity( PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data )
{
    return SspiEncryptAuthIdentityEx( 0, auth_data );
}

SECURITY_STATUS SEC_ENTRY SspiDecryptAuthIdentityEx( ULONG options, PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data )
{
    SEC_WINNT_AUTH_IDENTITY_EXW *idex = (SEC_WINNT_AUTH_IDENTITY_EXW *)auth_data;

    TRACE( "%#lx, %p\n", options, auth_data );

    if (!idex) return SEC_E_INVALID_TOKEN;
    if (idex->Version >= 0x10000)
        ((SEC_WINNT_AUTH_IDENTITY_W *)auth_data)->Flags &= ~SEC_WINNT_AUTH_IDENTITY_ENCRYPTED;
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION)
        idex->Flags &= ~SEC_WINNT_AUTH_IDENTITY_ENCRYPTED;
    else if (idex->Version == SEC_WINNT_AUTH_IDENTITY_VERSION_2)
        ((SEC_WINNT_AUTH_IDENTITY_EX2 *)auth_data)->Flags &= ~SEC_WINNT_AUTH_IDENTITY_ENCRYPTED;
    else
        return SEC_E_INVALID_TOKEN;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SspiDecryptAuthIdentity( PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data )
{
    return SspiDecryptAuthIdentityEx( 0, auth_data );
}

SECURITY_STATUS SEC_ENTRY SspiExcludePackage(
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_data, PCWSTR package_name,
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE *new_auth_data )
{
    const WCHAR *user = NULL, *domain = NULL, *password = NULL;
    SEC_WINNT_AUTH_IDENTITY_EXW *ret;
    ULONG ulen = 0, dlen = 0, plen = 0, pkglen, size;
    WCHAR *ptr;
    SECURITY_STATUS status;

    TRACE( "%p, %s, %p\n", auth_data, debugstr_w(package_name), new_auth_data );

    if (!package_name || !new_auth_data) return SEC_E_INVALID_PARAMETER;
    *new_auth_data = NULL;

    if (auth_data)
    {
        status = SspiEncodeAuthIdentityAsStrings( auth_data, &user, &domain, &password );
        if (status != SEC_E_OK) return status;
    }

    if (user) ulen = lstrlenW( user );
    if (domain) dlen = lstrlenW( domain );
    if (password) plen = lstrlenW( password );
    pkglen = lstrlenW( package_name ) + 1; /* '!' + package_name */

    size = sizeof(*ret) + (ulen + dlen + plen + pkglen + 1) * sizeof(WCHAR);
    if (!(ret = LocalAlloc( LMEM_FIXED | LMEM_ZEROINIT, size )))
    {
        SspiLocalFree( (void *)user );
        SspiLocalFree( (void *)domain );
        SspiLocalFree( (void *)password );
        return SEC_E_INSUFFICIENT_MEMORY;
    }

    ptr = (WCHAR *)(ret + 1);
    ret->Version = SEC_WINNT_AUTH_IDENTITY_VERSION;
    ret->Length = sizeof(*ret);
    ret->Flags = SEC_WINNT_AUTH_IDENTITY_UNICODE | SEC_WINNT_AUTH_IDENTITY_MARSHALLED;

    if (user)
    {
        memcpy( ptr, user, ulen * sizeof(WCHAR) );
        ret->User = ptr;
        ret->UserLength = ulen;
        ptr += ulen;
    }
    if (domain)
    {
        memcpy( ptr, domain, dlen * sizeof(WCHAR) );
        ret->Domain = ptr;
        ret->DomainLength = dlen;
        ptr += dlen;
    }
    if (password)
    {
        memcpy( ptr, password, plen * sizeof(WCHAR) );
        ret->Password = ptr;
        ret->PasswordLength = plen;
        ptr += plen;
    }

    ret->PackageList = ptr;
    ret->PackageListLength = pkglen;
    *ptr++ = '!';
    memcpy( ptr, package_name, (pkglen - 1) * sizeof(WCHAR) );
    ptr[pkglen - 1] = 0;

    SspiLocalFree( (void *)user );
    SspiLocalFree( (void *)domain );
    SspiLocalFree( (void *)password );

    *new_auth_data = ret;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SspiGetTargetHostName( PCWSTR target_name, PWSTR *host_name )
{
    const WCHAR *start, *end;
    SIZE_T len;
    WCHAR *out;

    TRACE( "%s, %p\n", debugstr_w(target_name), host_name );

    if (!target_name || !host_name) return SEC_E_INVALID_PARAMETER;
    *host_name = NULL;

    start = wcschr( target_name, '/' );
    if (start) start++;
    else start = target_name;

    end = start;
    while (*end && *end != '/' && *end != ':' && *end != '@') end++;
    len = end - start;
    if (!len) return SEC_E_TARGET_UNKNOWN;

    if (!(out = LocalAlloc( LMEM_FIXED, (len + 1) * sizeof(WCHAR) )))
        return SEC_E_INSUFFICIENT_MEMORY;
    memcpy( out, start, len * sizeof(WCHAR) );
    out[len] = 0;
    *host_name = out;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SspiGetComputerNameForSPN( PCWSTR spn, PWSTR *computer_name )
{
    TRACE( "%s, %p\n", debugstr_w(spn), computer_name );
    return SspiGetTargetHostName( spn, computer_name );
}

SECURITY_STATUS SEC_ENTRY SspiPrepareForCredRead(
    PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_id, PCWSTR target_name,
    PULONG credman_type, PCWSTR *credman_target )
{
    SIZE_T len;
    WCHAR *out;

    TRACE( "%p, %s, %p, %p\n", auth_id, debugstr_w(target_name), credman_type, credman_target );

    if (!target_name || !credman_type || !credman_target) return SEC_E_INVALID_PARAMETER;

    len = (lstrlenW( target_name ) + 1) * sizeof(WCHAR);
    if (!(out = LocalAlloc( LMEM_FIXED, len ))) return SEC_E_INSUFFICIENT_MEMORY;
    memcpy( out, target_name, len );

    *credman_type = CRED_TYPE_DOMAIN_PASSWORD;
    *credman_target = out;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SspiSetChannelBindingFlags( PSEC_WINNT_AUTH_IDENTITY_OPAQUE auth_id, ULONG flags )
{
    TRACE( "%p, %#lx\n", auth_id, flags );
    if (flags & ~1u) return STATUS_NOT_SUPPORTED;
    if (!auth_id) return SEC_E_INVALID_TOKEN;
    return SEC_E_OK;
}

static HMODULE get_secur32_module( void )
{
    static HMODULE mod;
    if (!mod) mod = LoadLibraryW( L"secur32.dll" );
    return mod;
}

SECURITY_STATUS SEC_ENTRY QueryContextAttributesExA( PCtxtHandle ctx, ULONG attr, void *buf, ULONG buf_len )
{
    typedef SECURITY_STATUS (WINAPI *fn_t)(PCtxtHandle, ULONG, void *);
    HMODULE mod = get_secur32_module();
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "QueryContextAttributesA" ) : NULL;

    TRACE( "%p, %#lx, %p, %lu\n", ctx, attr, buf, buf_len );
    if (!buf) return SEC_E_INVALID_PARAMETER;
    if (!fn) return SEC_E_UNSUPPORTED_FUNCTION;
    return fn( ctx, attr, buf );
}

SECURITY_STATUS SEC_ENTRY QueryContextAttributesExW( PCtxtHandle ctx, ULONG attr, void *buf, ULONG buf_len )
{
    typedef SECURITY_STATUS (WINAPI *fn_t)(PCtxtHandle, ULONG, void *);
    HMODULE mod = get_secur32_module();
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "QueryContextAttributesW" ) : NULL;

    TRACE( "%p, %#lx, %p, %lu\n", ctx, attr, buf, buf_len );
    if (!buf) return SEC_E_INVALID_PARAMETER;
    if (!fn) return SEC_E_UNSUPPORTED_FUNCTION;
    return fn( ctx, attr, buf );
}

SECURITY_STATUS SEC_ENTRY QueryCredentialsAttributesExA( PCredHandle cred, ULONG attr, void *buf, ULONG buf_len )
{
    typedef SECURITY_STATUS (WINAPI *fn_t)(PCredHandle, ULONG, void *);
    HMODULE mod = get_secur32_module();
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "QueryCredentialsAttributesA" ) : NULL;

    TRACE( "%p, %#lx, %p, %lu\n", cred, attr, buf, buf_len );
    if (!buf) return SEC_E_INVALID_PARAMETER;
    if (!fn) return SEC_E_UNSUPPORTED_FUNCTION;
    return fn( cred, attr, buf );
}

SECURITY_STATUS SEC_ENTRY QueryCredentialsAttributesExW( PCredHandle cred, ULONG attr, void *buf, ULONG buf_len )
{
    typedef SECURITY_STATUS (WINAPI *fn_t)(PCredHandle, ULONG, void *);
    HMODULE mod = get_secur32_module();
    fn_t fn = mod ? (fn_t)GetProcAddress( mod, "QueryCredentialsAttributesW" ) : NULL;

    TRACE( "%p, %#lx, %p, %lu\n", cred, attr, buf, buf_len );
    if (!buf) return SEC_E_INVALID_PARAMETER;
    if (!fn) return SEC_E_UNSUPPORTED_FUNCTION;
    return fn( cred, attr, buf );
}

SECURITY_STATUS SEC_ENTRY SetCredentialsAttributesA( PCredHandle cred, ULONG attr, void *buf, ULONG buf_len )
{
    FIXME( "%p, %#lx, %p, %lu: stub\n", cred, attr, buf, buf_len );
    if (!cred) return SEC_E_INVALID_HANDLE;
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY SetCredentialsAttributesW( PCredHandle cred, ULONG attr, void *buf, ULONG buf_len )
{
    FIXME( "%p, %#lx, %p, %lu: stub\n", cred, attr, buf, buf_len );
    if (!cred) return SEC_E_INVALID_HANDLE;
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY ChangeAccountPasswordA(
    SEC_CHAR *pkg, SEC_CHAR *domain, SEC_CHAR *account, SEC_CHAR *old_pwd,
    SEC_CHAR *new_pwd, BOOLEAN impersonating, ULONG reserved, PSecBufferDesc output )
{
    FIXME( "%s, %s, %s: stub\n", debugstr_a(pkg), debugstr_a(domain), debugstr_a(account) );
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY ChangeAccountPasswordW(
    SEC_WCHAR *pkg, SEC_WCHAR *domain, SEC_WCHAR *account, SEC_WCHAR *old_pwd,
    SEC_WCHAR *new_pwd, BOOLEAN impersonating, ULONG reserved, PSecBufferDesc output )
{
    FIXME( "%s, %s, %s: stub\n", debugstr_w(pkg), debugstr_w(domain), debugstr_w(account) );
    return SEC_E_UNSUPPORTED_FUNCTION;
}

NTSTATUS WINAPI CredMarshalTargetInfo( void *in_target, BYTE **out_buf, ULONG *out_len )
{
    FIXME( "%p, %p, %p: stub\n", in_target, out_buf, out_len );
    if (!in_target || !out_buf || !out_len) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI CredUnmarshalTargetInfo( BYTE *in_buf, ULONG in_len, void **out_target, ULONG *out_len )
{
    FIXME( "%p, %lu, %p, %p: stub\n", in_buf, in_len, out_target, out_len );
    if (!in_buf || !in_len) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI GetSecurityUserInfo( PLUID logon_id, ULONG flags, void **user_info )
{
    FIXME( "%p, %#lx, %p: stub\n", logon_id, flags, user_info );
    if (!user_info) return STATUS_INVALID_PARAMETER;
    *user_info = NULL;
    return STATUS_NOT_SUPPORTED;
}

BOOL WINAPI LogonUserExExW(
    LPCWSTR user, LPCWSTR domain, LPCWSTR password, DWORD logon_type, DWORD logon_provider,
    PTOKEN_GROUPS token_groups, HANDLE *token, PSID *logon_sid, PVOID *profile_buf,
    LPDWORD profile_len, PQUOTA_LIMITS quota )
{
    FIXME( "%s, %s, %lu, %lu: stub\n", debugstr_w(user), debugstr_w(domain), logon_type, logon_provider );
    SetLastError( ERROR_NOT_SUPPORTED );
    return FALSE;
}

NTSTATUS WINAPI LsaRegisterPolicyChangeNotification( POLICY_NOTIFICATION_INFORMATION_CLASS cls, HANDLE ev )
{
    FIXME( "%u, %p: stub\n", cls, ev );
    if (!ev) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI LsaUnregisterPolicyChangeNotification( POLICY_NOTIFICATION_INFORMATION_CLASS cls, HANDLE ev )
{
    FIXME( "%u, %p: stub\n", cls, ev );
    if (!ev) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI LsaConnectLocalUser( void *a1, void *a2, void *a3, void *a4, void **a5, void **a6 )
{
    FIXME( "%p, %p, %p, %p, %p, %p: stub\n", a1, a2, a3, a4, a5, a6 );
    if (a5) *a5 = NULL;
    if (a6) *a6 = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI LsaSetMachineCertificate( void *a1, ULONG a2, void *a3, ULONG a4 )
{
    TRACE( "%p, %lu, %p, %lu\n", a1, a2, a3, a4 );
    return STATUS_NOT_SUPPORTED;
}

SECURITY_STATUS SEC_ENTRY SaslAcceptSecurityContext(
    PCredHandle cred, PCtxtHandle ctx, PSecBufferDesc in_buf, ULONG ctx_req, ULONG data_rep,
    PCtxtHandle new_ctx, PSecBufferDesc out_buf, ULONG *ctx_attr, PTimeStamp expiry )
{
    FIXME( "%p, %p: stub\n", cred, ctx );
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY SaslInitializeSecurityContextA(
    PCredHandle cred, PCtxtHandle ctx, LPSTR target, ULONG ctx_req, ULONG res1, ULONG data_rep,
    PSecBufferDesc in_buf, ULONG res2, PCtxtHandle new_ctx, PSecBufferDesc out_buf,
    ULONG *ctx_attr, PTimeStamp expiry )
{
    FIXME( "%p, %p, %s: stub\n", cred, ctx, debugstr_a(target) );
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY SaslInitializeSecurityContextW(
    PCredHandle cred, PCtxtHandle ctx, LPWSTR target, ULONG ctx_req, ULONG res1, ULONG data_rep,
    PSecBufferDesc in_buf, ULONG res2, PCtxtHandle new_ctx, PSecBufferDesc out_buf,
    ULONG *ctx_attr, PTimeStamp expiry )
{
    FIXME( "%p, %p, %s: stub\n", cred, ctx, debugstr_w(target) );
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY SaslEnumerateProfilesA( LPSTR *profiles, ULONG *count )
{
    FIXME( "%p, %p: stub\n", profiles, count );
    if (!profiles || !count) return SEC_E_INVALID_PARAMETER;
    *profiles = NULL;
    *count = 0;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SaslEnumerateProfilesW( LPWSTR *profiles, ULONG *count )
{
    FIXME( "%p, %p: stub\n", profiles, count );
    if (!profiles || !count) return SEC_E_INVALID_PARAMETER;
    *profiles = NULL;
    *count = 0;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SaslGetContextOption(
    PCtxtHandle ctx, ULONG option, void *value, ULONG size, ULONG *needed )
{
    FIXME( "%p, %lu, %p, %lu, %p: stub\n", ctx, option, value, size, needed );
    if (!ctx) return SEC_E_INVALID_HANDLE;
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY SaslSetContextOption( PCtxtHandle ctx, ULONG option, void *value, ULONG size )
{
    FIXME( "%p, %lu, %p, %lu: stub\n", ctx, option, value, size );
    if (!ctx) return SEC_E_INVALID_HANDLE;
    return SEC_E_UNSUPPORTED_FUNCTION;
}

SECURITY_STATUS SEC_ENTRY SaslGetProfilePackageA( LPSTR profile, PSecPkgInfoA *pkg_info )
{
    FIXME( "%s, %p: stub\n", debugstr_a(profile), pkg_info );
    if (!profile || !pkg_info) return SEC_E_INVALID_PARAMETER;
    return SEC_E_SECPKG_NOT_FOUND;
}

SECURITY_STATUS SEC_ENTRY SaslGetProfilePackageW( LPWSTR profile, PSecPkgInfoW *pkg_info )
{
    FIXME( "%s, %p: stub\n", debugstr_w(profile), pkg_info );
    if (!profile || !pkg_info) return SEC_E_INVALID_PARAMETER;
    return SEC_E_SECPKG_NOT_FOUND;
}

SECURITY_STATUS SEC_ENTRY SaslIdentifyPackageA( PSecBufferDesc input, PSecPkgInfoA *pkg_info )
{
    FIXME( "%p, %p: stub\n", input, pkg_info );
    if (!input || !pkg_info) return SEC_E_INVALID_PARAMETER;
    return SEC_E_SECPKG_NOT_FOUND;
}

SECURITY_STATUS SEC_ENTRY SaslIdentifyPackageW( PSecBufferDesc input, PSecPkgInfoW *pkg_info )
{
    FIXME( "%p, %p: stub\n", input, pkg_info );
    if (!input || !pkg_info) return SEC_E_INVALID_PARAMETER;
    return SEC_E_SECPKG_NOT_FOUND;
}

SECURITY_STATUS SEC_ENTRY SecCacheSspiPackages( void )
{
    TRACE( "()\n" );
    return SEC_E_OK;
}

NTSTATUS WINAPI SecInitUserModeContext( void *ctx_handle, void *packed_ctx )
{
    FIXME( "%p, %p: stub\n", ctx_handle, packed_ctx );
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SecDeleteUserModeContext( void *ctx_handle )
{
    FIXME( "%p: stub\n", ctx_handle );
    return STATUS_NOT_SUPPORTED;
}

SECURITY_STATUS SEC_ENTRY SeciAllocateAndSetCallFlags( ULONG flags, BOOLEAN *free_call_ctx )
{
    TRACE( "%#lx, %p\n", flags, free_call_ctx );
    if (!free_call_ctx) return SEC_E_INVALID_PARAMETER;
    *free_call_ctx = FALSE;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SeciAllocateAndSetCallTarget(
    BYTE *ip_addr, ULONG ip_len, LPCWSTR target, BOOLEAN *free_call_ctx )
{
    TRACE( "%p, %lu, %s, %p\n", ip_addr, ip_len, debugstr_w(target), free_call_ctx );
    if (!free_call_ctx) return SEC_E_INVALID_PARAMETER;
    *free_call_ctx = FALSE;
    return SEC_E_OK;
}

SECURITY_STATUS SEC_ENTRY SeciAllocateAndSetIPAddress( BYTE *ip_addr, ULONG ip_len, BOOLEAN *free_call_ctx )
{
    return SeciAllocateAndSetCallTarget( ip_addr, ip_len, NULL, free_call_ctx );
}

void SEC_ENTRY SeciFreeCallContext( void )
{
    TRACE( "()\n" );
}

SECURITY_STATUS SEC_ENTRY SeciIsProtectedUser( BOOLEAN *is_protected )
{
    TRACE( "%p\n", is_protected );
    if (!is_protected) return SEC_E_INVALID_PARAMETER;
    *is_protected = FALSE;
    return SEC_E_OK;
}
