/*
 * Protocol-level socket functions
 *
 * Copyright (C) 1993,1994,1996,1997 John Brezak, Erik Bos, Alex Korobka.
 * Copyright (C) 2001 Stefan Leichter
 * Copyright (C) 2004 Hans Leidekker
 * Copyright (C) 2005 Marcus Meissner
 * Copyright (C) 2006-2008 Kai Blin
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

#include "ws2_32_private.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(winsock);
WINE_DECLARE_DEBUG_CHANNEL(winediag);

#define WS_CALL(func, params) WINE_UNIX_CALL( ws_unix_ ## func, params )

static char *get_fqdn(void)
{
    char *ret;
    DWORD size = 0;

    GetComputerNameExA( ComputerNamePhysicalDnsFullyQualified, NULL, &size );
    if (GetLastError() != ERROR_MORE_DATA) return NULL;
    if (!(ret = malloc( size ))) return NULL;
    if (!GetComputerNameExA( ComputerNamePhysicalDnsFullyQualified, ret, &size ))
    {
        free( ret );
        return NULL;
    }
    return ret;
}

/* call Unix getaddrinfo, allocating a large enough buffer */
static int do_getaddrinfo( const char *node, const char *service,
                           const struct addrinfo *hints, struct addrinfo **info )
{
    unsigned int size = 1024;
    struct getaddrinfo_params params = { node, service, hints, NULL, &size };
    int ret;

    for (;;)
    {
        if (!(params.info = malloc( size )))
            return WSA_NOT_ENOUGH_MEMORY;
        if (!(ret = WS_CALL( getaddrinfo, &params )))
        {
            *info = params.info;
            return ret;
        }
        free( params.info );
        if (ret != ERROR_INSUFFICIENT_BUFFER) return ret;
    }
}

static char *get_canonname( const char *name )
{
    DNS_STATUS status;
    DNS_RECORDA *rec;
    char *ret;

    status = DnsQuery_A( name, DNS_TYPE_CNAME, DNS_QUERY_NO_NETBT | DNS_QUERY_NO_MULTICAST, NULL, &rec, NULL );
    if (status != ERROR_SUCCESS) return NULL;

    ret = strdup( rec->Data.CNAME.pNameHost );
    DnsRecordListFree( (DNS_RECORD *)rec, DnsFreeRecordList );
    return ret;
}

static int dns_only_query( const char *node, const struct addrinfo *hints, struct addrinfo **result )
{
    DNS_STATUS status;
    DNS_RECORDA *rec = NULL, *rec6 = NULL, *ptr;
    struct addrinfo *info, *next;
    struct sockaddr_in *addr;
    struct sockaddr_in6 *addr6;
    ULONG size, extra_size = 0, count = 0;
    char *canonname = (char *)node;

    if (hints->ai_family != AF_INET && hints->ai_family != AF_INET6 && hints->ai_family != AF_UNSPEC)
    {
        FIXME( "unsupported family %u\n", hints->ai_family );
        return EAI_FAMILY;
    }

    if (hints->ai_flags & AI_CANONNAME) canonname = get_canonname( node );

    if (hints->ai_family == AF_INET || hints->ai_family == AF_UNSPEC)
    {
        status = DnsQuery_A( node, DNS_TYPE_A, DNS_QUERY_NO_NETBT | DNS_QUERY_NO_MULTICAST, NULL, &rec, NULL );
        if (status != ERROR_SUCCESS && status != DNS_ERROR_RCODE_NAME_ERROR)
        {
            if (canonname != node) free( canonname );
            return EAI_FAIL;
        }
    }
    if (hints->ai_family == AF_INET6 || hints->ai_family == AF_UNSPEC)
    {
        status = DnsQuery_A( node, DNS_TYPE_AAAA, DNS_QUERY_NO_NETBT | DNS_QUERY_NO_MULTICAST, NULL, &rec6, NULL );
        if (status != ERROR_SUCCESS && status != DNS_ERROR_RCODE_NAME_ERROR)
        {
            DnsRecordListFree( (DNS_RECORD *)rec, DnsFreeRecordList );
            if (canonname != node) free( canonname );
            return EAI_FAIL;
        }
    }

    for (ptr = rec; ptr; ptr = ptr->pNext) { if (ptr->wType == DNS_TYPE_A) count++; };
    for (ptr = rec6; ptr; ptr = ptr->pNext) { if (ptr->wType == DNS_TYPE_AAAA) count++; };
    if (!count)
    {
        DnsRecordListFree( (DNS_RECORD *)rec, DnsFreeRecordList );
        DnsRecordListFree( (DNS_RECORD *)rec6, DnsFreeRecordList );
        if (canonname != node) free( canonname );
        return WSAHOST_NOT_FOUND;
    }

    size = count * (sizeof(*info) + sizeof(SOCKADDR_STORAGE));
    if (canonname) extra_size = strlen(canonname) + 1;
    if (!(info = calloc( 1, size + extra_size )))
    {
        DnsRecordListFree( (DNS_RECORD *)rec, DnsFreeRecordList );
        DnsRecordListFree( (DNS_RECORD *)rec6, DnsFreeRecordList );
        if (canonname != node) free( canonname );
        return WSA_NOT_ENOUGH_MEMORY;
    }
    if (canonname)
    {
        strcpy( (char *)info + size, canonname );
        if (canonname != node) free( canonname );
        canonname = (char *)info + size;
    }

    *result = info;
    for (ptr = rec; ptr; ptr = ptr->pNext)
    {
        if (ptr->wType != DNS_TYPE_A) continue;
        info->ai_family   = AF_INET;
        info->ai_socktype = hints->ai_socktype;
        info->ai_protocol = hints->ai_protocol;
        if (hints->ai_flags & AI_CANONNAME) info->ai_canonname = canonname;
        info->ai_addrlen  = sizeof(struct sockaddr_in);
        info->ai_addr     = (struct sockaddr *)(info + 1);
        addr = (struct sockaddr_in *)info->ai_addr;
        addr->sin_family = info->ai_family;
        addr->sin_addr.S_un.S_addr = ptr->Data.A.IpAddress;
        next = (struct addrinfo *)((char *)info + sizeof(*info) + sizeof(SOCKADDR_STORAGE));
        if (--count) info->ai_next = next;
        info = next;
    }
    for (ptr = rec6; ptr; ptr = ptr->pNext)
    {
        if (ptr->wType != DNS_TYPE_AAAA) continue;
        info->ai_family   = AF_INET6;
        info->ai_socktype = hints->ai_socktype;
        info->ai_protocol = hints->ai_protocol;
        if (hints->ai_flags & AI_CANONNAME) info->ai_canonname = canonname;
        info->ai_addrlen  = sizeof(struct sockaddr_in6);
        info->ai_addr     = (struct sockaddr *)(info + 1);
        addr6 = (struct sockaddr_in6 *)info->ai_addr;
        addr6->sin6_family = info->ai_family;
        memcpy( &addr6->sin6_addr, &ptr->Data.AAAA.Ip6Address, sizeof(addr6->sin6_addr) );
        next = (struct addrinfo *)((char *)info + sizeof(*info) + sizeof(SOCKADDR_STORAGE));
        if (--count) info->ai_next = next;
        info = next;
    }

    DnsRecordListFree( (DNS_RECORD *)rec, DnsFreeRecordList );
    DnsRecordListFree( (DNS_RECORD *)rec6, DnsFreeRecordList );
    return 0;
}

/***********************************************************************
 *      getaddrinfo   (ws2_32.@)
 */
int WINAPI getaddrinfo( const char *node, const char *service,
                        const struct addrinfo *hints, struct addrinfo **info )
{
    char *nodev6 = NULL, *fqdn = NULL;
    int ret;

    TRACE( "node %s, service %s, hints %p\n", debugstr_a(node), debugstr_a(service), hints );

    *info = NULL;

    if (!node && !service)
    {
        SetLastError( WSAHOST_NOT_FOUND );
        return WSAHOST_NOT_FOUND;
    }

    if (node)
    {
        if (!node[0])
        {
            if (!(fqdn = get_fqdn())) return WSA_NOT_ENOUGH_MEMORY;
            node = fqdn;
        }
        else if (!service && hints &&
                 (hints->ai_flags == AI_DNS_ONLY || hints->ai_flags == (AI_ALL | AI_DNS_ONLY) ||
                  hints->ai_flags == (AI_CANONNAME | AI_DNS_ONLY)))
        {
            ret = dns_only_query( node, hints, info );
            goto done;
        }
        else if (!hints || hints->ai_family == AF_UNSPEC || hints->ai_family == AF_INET6)
        {
            /* [ipv6] or [ipv6]:portnumber are supported by Windows */
            char *close_bracket;

            if (node[0] == '[' && (close_bracket = strchr(node + 1, ']')))
            {
                if (!(nodev6 = malloc( close_bracket - node )))
                    return WSA_NOT_ENOUGH_MEMORY;
                lstrcpynA( nodev6, node + 1, close_bracket - node );
                node = nodev6;
            }
        }
    }

    ret = do_getaddrinfo( node, service, hints, info );

    if (ret && (!hints || !(hints->ai_flags & AI_NUMERICHOST)) && node)
    {
        if (!fqdn && !(fqdn = get_fqdn()))
        {
            free( nodev6 );
            return WSA_NOT_ENOUGH_MEMORY;
        }
        if (!strcmp( fqdn, node ) || (!strncmp( fqdn, node, strlen( node ) ) && fqdn[strlen( node )] == '.'))
        {
            /* If it didn't work it means the host name IP is not in /etc/hosts, try again
             * by sending a NULL host and avoid sending a NULL servname too because that
             * is invalid */
            ERR_(winediag)( "Failed to resolve your host name IP\n" );
            ret = do_getaddrinfo( NULL, service, hints, info );
            if (!ret && hints && (hints->ai_flags & AI_CANONNAME) && *info && !(*info)->ai_canonname)
            {
                freeaddrinfo( *info );
                *info = NULL;
                return EAI_NONAME;
            }
        }
    }

    free( fqdn );
    free( nodev6 );

done:
    if (!ret && TRACE_ON(winsock))
    {
        struct addrinfo *ai;

        for (ai = *info; ai != NULL; ai = ai->ai_next)
        {
            TRACE( "=> %p, flags %#x, family %d, type %d, protocol %d, len %Id, name %s, addr %s\n",
                   ai, ai->ai_flags, ai->ai_family, ai->ai_socktype, ai->ai_protocol, ai->ai_addrlen,
                   ai->ai_canonname, debugstr_sockaddr(ai->ai_addr) );
        }
    }

    SetLastError( ret );
    return ret;
}


static ADDRINFOEXW *addrinfo_AtoW( const struct addrinfo *ai )
{
    ADDRINFOEXW *ret;

    if (!(ret = malloc( sizeof(ADDRINFOEXW) ))) return NULL;
    ret->ai_flags     = ai->ai_flags;
    ret->ai_family    = ai->ai_family;
    ret->ai_socktype  = ai->ai_socktype;
    ret->ai_protocol  = ai->ai_protocol;
    ret->ai_addrlen   = ai->ai_addrlen;
    ret->ai_canonname = NULL;
    ret->ai_addr      = NULL;
    ret->ai_blob      = NULL;
    ret->ai_bloblen   = 0;
    ret->ai_provider  = NULL;
    ret->ai_next      = NULL;
    if (ai->ai_canonname)
    {
        int len = MultiByteToWideChar( CP_ACP, 0, ai->ai_canonname, -1, NULL, 0 );
        if (!(ret->ai_canonname = malloc( len * sizeof(WCHAR) )))
        {
            free( ret );
            return NULL;
        }
        MultiByteToWideChar( CP_ACP, 0, ai->ai_canonname, -1, ret->ai_canonname, len );
    }
    if (ai->ai_addr)
    {
        if (!(ret->ai_addr = malloc( ai->ai_addrlen )))
        {
            free( ret->ai_canonname );
            free( ret );
            return NULL;
        }
        memcpy( ret->ai_addr, ai->ai_addr, ai->ai_addrlen );
    }
    return ret;
}

static ADDRINFOEXW *addrinfo_list_AtoW( const struct addrinfo *info )
{
    ADDRINFOEXW *ret, *infoW;

    if (!(ret = infoW = addrinfo_AtoW( info ))) return NULL;
    while (info->ai_next)
    {
        if (!(infoW->ai_next = addrinfo_AtoW( info->ai_next )))
        {
            FreeAddrInfoExW( ret );
            return NULL;
        }
        infoW = infoW->ai_next;
        info = info->ai_next;
    }
    return ret;
}

static struct addrinfo *addrinfo_WtoA( const struct addrinfoW *ai )
{
    struct addrinfo *ret;

    if (!(ret = malloc( sizeof(struct addrinfo) ))) return NULL;
    ret->ai_flags     = ai->ai_flags;
    ret->ai_family    = ai->ai_family;
    ret->ai_socktype  = ai->ai_socktype;
    ret->ai_protocol  = ai->ai_protocol;
    ret->ai_addrlen   = ai->ai_addrlen;
    ret->ai_canonname = NULL;
    ret->ai_addr      = NULL;
    ret->ai_next      = NULL;
    if (ai->ai_canonname)
    {
        int len = WideCharToMultiByte( CP_ACP, 0, ai->ai_canonname, -1, NULL, 0, NULL, NULL );
        if (!(ret->ai_canonname = malloc( len )))
        {
            free( ret );
            return NULL;
        }
        WideCharToMultiByte( CP_ACP, 0, ai->ai_canonname, -1, ret->ai_canonname, len, NULL, NULL );
    }
    if (ai->ai_addr)
    {
        if (!(ret->ai_addr = malloc( sizeof(struct sockaddr) )))
        {
            free( ret->ai_canonname );
            free( ret );
            return NULL;
        }
        memcpy( ret->ai_addr, ai->ai_addr, sizeof(struct sockaddr) );
    }
    return ret;
}

DECLARE_CRITICAL_SECTION(addrinfo_job_cs);
static struct list addrinfo_jobs = LIST_INIT(addrinfo_jobs);

struct getaddrinfo_args
{
    struct list entry;
    BOOL listed;
    BOOL cancelled;
    OVERLAPPED *overlapped;
    LPLOOKUPSERVICE_COMPLETION_ROUTINE completion_routine;
    ADDRINFOEXW **result;
    char *nodename;
    char *servname;
    struct addrinfo *hints;
};

static void WINAPI getaddrinfo_callback(TP_CALLBACK_INSTANCE *instance, void *context)
{
    struct getaddrinfo_args *args = context;
    OVERLAPPED *overlapped = args->overlapped;
    HANDLE event = overlapped->hEvent;
    LPLOOKUPSERVICE_COMPLETION_ROUTINE completion_routine = args->completion_routine;
    struct addrinfo *res = NULL;
    BOOL cancelled;
    int ret = WSA_E_CANCELLED;

    EnterCriticalSection( &addrinfo_job_cs );
    cancelled = args->cancelled;
    LeaveCriticalSection( &addrinfo_job_cs );

    if (!cancelled)
        ret = getaddrinfo( args->nodename, args->servname, args->hints, &res );

    EnterCriticalSection( &addrinfo_job_cs );
    cancelled = args->cancelled;
    if (args->listed)
    {
        list_remove( &args->entry );
        args->listed = FALSE;
    }
    LeaveCriticalSection( &addrinfo_job_cs );

    if (cancelled)
    {
        if (res) freeaddrinfo( res );
        *args->result = NULL;
        ret = WSA_E_CANCELLED;
    }
    else if (res)
    {
        *args->result = addrinfo_list_AtoW( res );
        freeaddrinfo( res );
        if (!*args->result) ret = WSA_NOT_ENOUGH_MEMORY;
    }

    overlapped->Pointer = args->result;

    free( args->nodename );
    free( args->servname );
    free( args );

    overlapped->Internal = ret;
    if (completion_routine) completion_routine( ret, 0, overlapped );
    if (event) SetEvent( event );
}

static int getaddrinfoW( const WCHAR *nodename, const WCHAR *servname,
                            const struct addrinfo *hints, ADDRINFOEXW **res, OVERLAPPED *overlapped,
                            LPLOOKUPSERVICE_COMPLETION_ROUTINE completion_routine, HANDLE *handle )
{
    int ret = EAI_MEMORY, len, i;
    char *nodenameA = NULL, *servnameA = NULL;
    struct addrinfo *resA;
    WCHAR *local_nodenameW = (WCHAR *)nodename;

    *res = NULL;
    if (handle) *handle = NULL;

    if (!nodename && !servname)
    {
        SetLastError( WSAHOST_NOT_FOUND );
        return WSAHOST_NOT_FOUND;
    }

    if (nodename)
    {
        /* Is this an IDN? Most likely if any char is above the Ascii table, this
         * is the simplest validation possible, further validation will be done by
         * the native getaddrinfo() */
        for (i = 0; nodename[i]; i++)
        {
            if (nodename[i] > 'z')
                break;
        }
        if (nodename[i])
        {
            if (hints && (hints->ai_flags & AI_DISABLE_IDN_ENCODING))
            {
                /* Name requires conversion but it was disabled */
                ret = WSAHOST_NOT_FOUND;
                SetLastError( ret );
                goto end;
            }

            len = IdnToAscii( 0, nodename, -1, NULL, 0 );
            if (!len)
            {
                ERR("Failed to convert %s to punycode\n", debugstr_w(nodename));
                ret = EAI_FAIL;
                SetLastError( ret );
                goto end;
            }
            if (!(local_nodenameW = malloc( len * sizeof(WCHAR) ))) goto end;
            IdnToAscii( 0, nodename, -1, local_nodenameW, len );
        }
    }
    if (local_nodenameW)
    {
        len = WideCharToMultiByte( CP_ACP, 0, local_nodenameW, -1, NULL, 0, NULL, NULL );
        if (!(nodenameA = malloc( len ))) goto end;
        WideCharToMultiByte( CP_ACP, 0, local_nodenameW, -1, nodenameA, len, NULL, NULL );
    }
    if (servname)
    {
        len = WideCharToMultiByte( CP_ACP, 0, servname, -1, NULL, 0, NULL, NULL );
        if (!(servnameA = malloc( len ))) goto end;
        WideCharToMultiByte( CP_ACP, 0, servname, -1, servnameA, len, NULL, NULL );
    }

    if (overlapped)
    {
        struct getaddrinfo_args *args;

        if ((overlapped->hEvent != NULL) == (completion_routine != NULL))
        {
            ret = WSAEINVAL;
            SetLastError( ret );
            goto end;
        }

        if (!(args = calloc( 1, sizeof(*args) + sizeof(*args->hints) ))) goto end;
        args->overlapped = overlapped;
        args->completion_routine = completion_routine;
        args->result = res;
        args->nodename = nodenameA;
        args->servname = servnameA;
        if (hints)
        {
            args->hints = (struct addrinfo *)(args + 1);
            args->hints->ai_flags    = hints->ai_flags;
            args->hints->ai_family   = hints->ai_family;
            args->hints->ai_socktype = hints->ai_socktype;
            args->hints->ai_protocol = hints->ai_protocol;
        }
        else args->hints = NULL;

        overlapped->Internal = WSAEINPROGRESS;
        overlapped->InternalHigh = 0;
        overlapped->Pointer = res;

        EnterCriticalSection( &addrinfo_job_cs );
        list_add_tail( &addrinfo_jobs, &args->entry );
        args->listed = TRUE;
        LeaveCriticalSection( &addrinfo_job_cs );
        if (handle) *handle = args;

        if (!TrySubmitThreadpoolCallback( getaddrinfo_callback, args, NULL ))
        {
            EnterCriticalSection( &addrinfo_job_cs );
            if (args->listed)
            {
                list_remove( &args->entry );
                args->listed = FALSE;
            }
            LeaveCriticalSection( &addrinfo_job_cs );
            if (handle) *handle = NULL;
            free( args );
            ret = GetLastError();
            SetLastError( ret );
            goto end;
        }

        if (local_nodenameW != nodename)
            free( local_nodenameW );
        SetLastError( ERROR_IO_PENDING );
        return ERROR_IO_PENDING;
    }

    ret = getaddrinfo( nodenameA, servnameA, hints, &resA );
    if (!ret && resA)
    {
        *res = addrinfo_list_AtoW( resA );
        freeaddrinfo( resA );
        if (!*res)
        {
            ret = WSA_NOT_ENOUGH_MEMORY;
            SetLastError( ret );
        }
    }

end:
    if (local_nodenameW != nodename)
        free( local_nodenameW );
    free( nodenameA );
    free( servnameA );
    return ret;
}


static int validate_addrinfoex_hints( const ADDRINFOEXW *hints, BOOL has_name )
{
    if (!hints) return 0;

    if (hints->ai_addrlen || hints->ai_canonname || hints->ai_addr || hints->ai_next)
        return WSANO_RECOVERY;
    if ((hints->ai_flags & (AI_CANONNAME | AI_FQDN)) && !has_name)
        return WSAEINVAL;
    if ((hints->ai_flags & (AI_CANONNAME | AI_FQDN)) == (AI_CANONNAME | AI_FQDN))
        return WSAEINVAL;
    if (hints->ai_family != AF_UNSPEC && hints->ai_family != AF_INET && hints->ai_family != AF_INET6)
        return WSAEAFNOSUPPORT;
    if (hints->ai_socktype && hints->ai_socktype != SOCK_STREAM &&
        hints->ai_socktype != SOCK_DGRAM && hints->ai_socktype != SOCK_RAW)
        return WSAESOCKTNOSUPPORT;
    if (hints->ai_flags & AI_EXTENDED)
    {
        int ver = ((const struct addrinfoex2W *)hints)->ai_version;
        if (ver < 2 || ver > 7) return WSAEINVAL;
    }
    return 0;
}

/***********************************************************************
 *      GetAddrInfoExW   (ws2_32.@)
 */
int WINAPI GetAddrInfoExW( const WCHAR *name, const WCHAR *servname, DWORD namespace,
                           GUID *namespace_id, const ADDRINFOEXW *hints, ADDRINFOEXW **result,
                           struct timeval *timeout, OVERLAPPED *overlapped,
                           LPLOOKUPSERVICE_COMPLETION_ROUTINE completion_routine, HANDLE *handle )
{
    int ret;

    TRACE( "name %s, servname %s, namespace %lu, namespace_id %s)\n",
           debugstr_w(name), debugstr_w(servname), namespace, debugstr_guid(namespace_id) );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return WSANOTINITIALISED;
    }

    if (!result)
    {
        SetLastError( WSAEINVAL );
        return WSAEINVAL;
    }

    *result = NULL;
    if (handle) *handle = NULL;

    if (!name && !servname)
    {
        SetLastError( WSAHOST_NOT_FOUND );
        return WSAHOST_NOT_FOUND;
    }

    if ((ret = validate_addrinfoex_hints( hints, name != NULL )))
    {
        SetLastError( ret );
        return ret;
    }

    if (timeout || overlapped || completion_routine || handle)
    {
        if (!overlapped)
        {
            SetLastError( WSAEINVAL );
            return WSAEINVAL;
        }
        if (timeout && ((timeout->tv_sec == 0 && timeout->tv_usec == 0) ||
                        timeout->tv_sec < 0 || timeout->tv_usec < 0))
        {
            SetLastError( WSAEINVAL );
            return WSAEINVAL;
        }
    }

    if (namespace != NS_DNS && namespace != NS_ALL)
        FIXME( "Unsupported namespace %lu\n", namespace );
    if (namespace_id)
        FIXME( "Unsupported namespace_id %s\n", debugstr_guid(namespace_id) );
    if (timeout)
        FIXME( "Unsupported timeout\n" );

    return getaddrinfoW( name, servname, (const struct addrinfo *)hints, result,
                         overlapped, completion_routine, handle );
}


/***********************************************************************
 *      GetAddrInfoExA   (ws2_32.@)
 */
int WINAPI GetAddrInfoExA( const char *name, const char *servname, DWORD namespace,
                           GUID *namespace_id, const ADDRINFOEXA *hints, ADDRINFOEXA **result,
                           struct timeval *timeout, OVERLAPPED *overlapped,
                           LPLOOKUPSERVICE_COMPLETION_ROUTINE completion_routine, HANDLE *handle )
{
    struct addrinfoex2W hintsW;
    const ADDRINFOEXW *hintsW_ptr = NULL;
    WCHAR *nameW = NULL, *servnameW = NULL;
    ADDRINFOEXW *resW = NULL, *cur;
    int ret;

    TRACE( "name %s, servname %s, namespace %lu, namespace_id %s\n",
           debugstr_a(name), debugstr_a(servname), namespace, debugstr_guid(namespace_id) );

    if (timeout || overlapped || completion_routine || handle)
    {
        SetLastError( WSAEINVAL );
        return WSAEINVAL;
    }

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return WSANOTINITIALISED;
    }

    if (!result)
    {
        SetLastError( WSAEINVAL );
        return WSAEINVAL;
    }

    *result = NULL;

    if (hints)
    {
        memset( &hintsW, 0, sizeof(hintsW) );
        hintsW.ai_flags    = hints->ai_flags;
        hintsW.ai_family   = hints->ai_family;
        hintsW.ai_socktype = hints->ai_socktype;
        hintsW.ai_protocol = hints->ai_protocol;
        hintsW.ai_addrlen  = hints->ai_addrlen;
        hintsW.ai_canonname = (WCHAR *)hints->ai_canonname;
        hintsW.ai_addr     = hints->ai_addr;
        hintsW.ai_blob     = hints->ai_blob;
        hintsW.ai_bloblen  = hints->ai_bloblen;
        hintsW.ai_provider = hints->ai_provider;
        hintsW.ai_next     = (struct addrinfoex2W *)hints->ai_next;
        if (hints->ai_flags & AI_EXTENDED)
        {
            const struct addrinfoex2A *hints2 = (const struct addrinfoex2A *)hints;
            if (hints2->ai_version < 2 || hints2->ai_version > 7)
            {
                SetLastError( WSAEINVAL );
                return WSAEINVAL;
            }
            hintsW.ai_version = hints2->ai_version;
        }
        hintsW_ptr = (const ADDRINFOEXW *)&hintsW;
    }

    if (name)
    {
        int len = MultiByteToWideChar( CP_ACP, 0, name, -1, NULL, 0 );
        if (len <= 0 || (size_t)len > SIZE_MAX / sizeof(WCHAR) ||
            !(nameW = malloc( (size_t)len * sizeof(WCHAR) )))
        {
            SetLastError( WSA_NOT_ENOUGH_MEMORY );
            return WSA_NOT_ENOUGH_MEMORY;
        }
        MultiByteToWideChar( CP_ACP, 0, name, -1, nameW, len );
    }

    if (servname)
    {
        int len = MultiByteToWideChar( CP_ACP, 0, servname, -1, NULL, 0 );
        if (len <= 0 || (size_t)len > SIZE_MAX / sizeof(WCHAR) ||
            !(servnameW = malloc( (size_t)len * sizeof(WCHAR) )))
        {
            free( nameW );
            SetLastError( WSA_NOT_ENOUGH_MEMORY );
            return WSA_NOT_ENOUGH_MEMORY;
        }
        MultiByteToWideChar( CP_ACP, 0, servname, -1, servnameW, len );
    }

    ret = GetAddrInfoExW( nameW, servnameW, namespace, namespace_id, hintsW_ptr, &resW,
                          NULL, NULL, NULL, NULL );
    free( nameW );
    free( servnameW );

    if (ret)
    {
        *result = NULL;
        SetLastError( ret );
        return ret;
    }

    for (cur = resW; cur; cur = cur->ai_next)
    {
        if (cur->ai_canonname)
        {
            char *canonA = strdupWtoA( cur->ai_canonname );
            if (!canonA)
            {
                FreeAddrInfoExW( resW );
                *result = NULL;
                SetLastError( WSA_NOT_ENOUGH_MEMORY );
                return WSA_NOT_ENOUGH_MEMORY;
            }
            free( cur->ai_canonname );
            ((ADDRINFOEXA *)cur)->ai_canonname = canonA;
        }
    }

    *result = (ADDRINFOEXA *)resW;
    SetLastError( ERROR_SUCCESS );
    return 0;
}


/***********************************************************************
 *      GetAddrInfoExOverlappedResult   (ws2_32.@)
 */
int WINAPI GetAddrInfoExOverlappedResult( OVERLAPPED *overlapped )
{
    TRACE( "(%p)\n", overlapped );

    if (!overlapped)
        return WSAEINVAL;

    return overlapped->Internal;
}


/***********************************************************************
 *      GetAddrInfoExCancel   (ws2_32.@)
 */
int WINAPI GetAddrInfoExCancel( HANDLE *handle )
{
    struct getaddrinfo_args *cursor;

    TRACE( "(%p)\n", handle );

    if (!handle || !*handle)
    {
        SetLastError( WSA_INVALID_HANDLE );
        return WSA_INVALID_HANDLE;
    }

    EnterCriticalSection( &addrinfo_job_cs );
    LIST_FOR_EACH_ENTRY( cursor, &addrinfo_jobs, struct getaddrinfo_args, entry )
    {
        if (cursor == *handle)
        {
            list_remove( &cursor->entry );
            cursor->listed = FALSE;
            cursor->cancelled = TRUE;
            LeaveCriticalSection( &addrinfo_job_cs );
            SetLastError( ERROR_SUCCESS );
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection( &addrinfo_job_cs );

    SetLastError( WSA_INVALID_HANDLE );
    return WSA_INVALID_HANDLE;
}


/***********************************************************************
 *      GetAddrInfoW   (ws2_32.@)
 */
int WINAPI GetAddrInfoW(const WCHAR *nodename, const WCHAR *servname, const ADDRINFOW *hints, ADDRINFOW **res)
{
    struct addrinfo *hintsA = NULL;
    ADDRINFOEXW *resex;
    int ret = EAI_MEMORY;

    TRACE( "nodename %s, servname %s, hints %p, result %p\n",
           debugstr_w(nodename), debugstr_w(servname), hints, res );

    *res = NULL;
    if (hints) hintsA = addrinfo_WtoA( hints );
    ret = getaddrinfoW( nodename, servname, hintsA, &resex, NULL, NULL, NULL );
    freeaddrinfo( hintsA );
    if (ret) return ret;

    if (resex)
    {
        /* ADDRINFOEXW has a layout compatible with ADDRINFOW except for the
         * ai_next field, so we may convert it in place */
        *res = (ADDRINFOW *)resex;
        do
        {
            ((ADDRINFOW *)resex)->ai_next = (ADDRINFOW *)resex->ai_next;
            resex = resex->ai_next;
        } while (resex);
    }
    return 0;
}


/***********************************************************************
 *      freeaddrinfo   (ws2_32.@)
 */
void WINAPI freeaddrinfo( struct addrinfo *info )
{
    TRACE( "%p\n", info );

    free( info );
}


/***********************************************************************
 *      FreeAddrInfoW   (ws2_32.@)
 */
void WINAPI FreeAddrInfoW( ADDRINFOW *ai )
{
    while (ai)
    {
        ADDRINFOW *next;
        free( ai->ai_canonname );
        free( ai->ai_addr );
        next = ai->ai_next;
        free( ai );
        ai = next;
    }
}


/***********************************************************************
 *      FreeAddrInfoEx   (ws2_32.@)
 */
void WINAPI FreeAddrInfoEx( ADDRINFOEXA *ai )
{
    TRACE( "(%p)\n", ai );

    while (ai)
    {
        ADDRINFOEXA *next;
        free( ai->ai_canonname );
        free( ai->ai_addr );
        next = ai->ai_next;
        free( ai );
        ai = next;
    }
}


/***********************************************************************
 *      FreeAddrInfoExW   (ws2_32.@)
 */
void WINAPI FreeAddrInfoExW( ADDRINFOEXW *ai )
{
    TRACE( "(%p)\n", ai );

    while (ai)
    {
        ADDRINFOEXW *next;
        free( ai->ai_canonname );
        free( ai->ai_addr );
        next = ai->ai_next;
        free( ai );
        ai = next;
    }
}


/***********************************************************************
 *      getnameinfo   (ws2_32.@)
 */
int WINAPI getnameinfo( const SOCKADDR *addr, socklen_t addr_len, char *host,
                           DWORD host_len, char *serv, DWORD serv_len, int flags )
{
    struct getnameinfo_params params = { addr, addr_len, host, host_len, serv, serv_len, flags };

    TRACE( "addr %s, addr_len %d, host %p, host_len %lu, serv %p, serv_len %lu, flags %#x\n",
           debugstr_sockaddr(addr), addr_len, host, host_len, serv, serv_len, flags );

    return WS_CALL( getnameinfo, &params );
}


/***********************************************************************
 *      GetNameInfoW   (ws2_32.@)
 */
int WINAPI GetNameInfoW( const SOCKADDR *addr, socklen_t addr_len, WCHAR *host,
                         DWORD host_len, WCHAR *serv, DWORD serv_len, int flags )
{
    int ret;
    char hostA[NI_MAXHOST], servA[NI_MAXSERV];

    TRACE( "addr %s, addr_len %d, host %p, host_len %lu, serv %p, serv_len %lu, flags %#x\n",
           debugstr_sockaddr(addr), addr_len, host, host_len, serv, serv_len, flags );

    ret = getnameinfo( addr, addr_len,
                       (host && host_len) ? hostA : NULL, (host && host_len) ? sizeof(hostA) : 0,
                       (serv && serv_len) ? servA : NULL, (serv && serv_len) ? sizeof(servA) : 0,
                       flags );
    if (!ret)
    {
        if (host && host_len && !MultiByteToWideChar( CP_ACP, 0, hostA, -1, host, host_len ))
            ret = WSAEFAULT;
        if (!ret && serv && serv_len && !MultiByteToWideChar( CP_ACP, 0, servA, -1, serv, serv_len ))
            ret = WSAEFAULT;
    }

    SetLastError( ret );
    return ret;
}


static struct hostent *get_hostent_buffer( unsigned int size )
{
    struct per_thread_data *data = get_per_thread_data();
    struct hostent *new_buffer;

    if (data->he_len < size)
    {
        if (!(new_buffer = realloc( data->he_buffer, size )))
        {
            SetLastError( WSAENOBUFS );
            return NULL;
        }
        data->he_buffer = new_buffer;
        data->he_len = size;
    }
    return data->he_buffer;
}

/* create a hostent entry
 *
 * Creates the entry with enough memory for the name, aliases
 * addresses, and the address pointers.  Also copies the name
 * and sets up all the pointers.
 *
 * NOTE: The alias and address lists must be allocated with room
 * for the NULL item terminating the list.  This is true even if
 * the list has no items ("aliases" and "addresses" must be
 * at least "1", a truly empty list is invalid).
 */
static struct hostent *create_hostent( char *name, int alias_count, int aliases_size,
                                       int address_count, int address_length )
{
    struct hostent *p_to;
    char *p;
    unsigned int size = sizeof(struct hostent), i;

    size += strlen(name) + 1;
    size += alias_count * sizeof(char *);
    size += aliases_size;
    size += address_count * sizeof(char *);
    size += (address_count - 1) * address_length;

    if (!(p_to = get_hostent_buffer( size ))) return NULL;
    memset( p_to, 0, size );

    /* Use the memory in the same way winsock does.
     * First set the pointer for aliases, second set the pointers for addresses.
     * Third fill the addresses indexes, fourth jump aliases names size.
     * Fifth fill the hostname.
     * NOTE: This method is valid for OS versions >= XP.
     */
    p = (char *)(p_to + 1);
    p_to->h_aliases = (char **)p;
    p += alias_count * sizeof(char *);

    p_to->h_addr_list = (char **)p;
    p += address_count * sizeof(char *);

    for (i = 0, address_count--; i < address_count; i++, p += address_length)
        p_to->h_addr_list[i] = p;

    /* h_aliases must be filled in manually because we don't know each string
     * size. Leave these pointers NULL (already set to NULL by memset earlier).
     */
    p += aliases_size;

    p_to->h_name = p;
    strcpy( p, name );

    return p_to;
}


/***********************************************************************
 *      gethostbyaddr   (ws2_32.51)
 */
struct hostent * WINAPI gethostbyaddr( const char *addr, int len, int family )
{
    unsigned int size = 1024;
    struct gethostbyaddr_params params = { addr, len, family, NULL, &size };
    int ret;

    for (;;)
    {
        if (!(params.host = get_hostent_buffer( size )))
            return NULL;

        if ((ret = WS_CALL( gethostbyaddr, &params )) != ERROR_INSUFFICIENT_BUFFER)
            break;
    }

    SetLastError( ret );
    return ret ? NULL : params.host;
}


struct route
{
    struct in_addr addr;
    IF_INDEX interface;
    DWORD metric, default_route;
};

static int __cdecl compare_routes_by_metric_asc( const void *left, const void *right )
{
    const struct route *a = left, *b = right;
    if (a->default_route && b->default_route)
        return a->default_route - b->default_route;
    if (a->default_route && !b->default_route)
        return -1;
    if (b->default_route && !a->default_route)
        return 1;
    return a->metric - b->metric;
}

/* Returns the list of local IP addresses by going through the network
 * adapters and using the local routing table to sort the addresses
 * from highest routing priority to lowest routing priority. This
 * functionality is inferred from the description for obtaining local
 * IP addresses given in the Knowledge Base Article Q160215.
 *
 * Please note that the returned hostent is only freed when the thread
 * closes and is replaced if another hostent is requested.
 */
static struct hostent *get_local_ips( char *hostname )
{
    int numroutes = 0, i, j, default_routes = 0, matched_routes = 0;
    IP_ADAPTER_INFO *adapters = NULL, *k;
    struct hostent *hostlist = NULL;
    MIB_IPFORWARDTABLE *routes = NULL;
    struct route *route_addrs = NULL, *new_route_addrs;
    DWORD adap_size, route_size, n;

    /* Obtain the size of the adapter list and routing table, also allocate memory */
    if (GetAdaptersInfo( NULL, &adap_size ) != ERROR_BUFFER_OVERFLOW)
        return NULL;
    if (GetIpForwardTable( NULL, &route_size, FALSE ) != ERROR_INSUFFICIENT_BUFFER)
        return NULL;

    adapters = malloc( adap_size );
    routes = malloc( route_size );
    if (!adapters || !routes)
        goto cleanup;

    /* Obtain the adapter list and the full routing table */
    if (GetAdaptersInfo( adapters, &adap_size ) != NO_ERROR)
        goto cleanup;
    if (GetIpForwardTable( routes, &route_size, FALSE ) != NO_ERROR)
        goto cleanup;

    /* Store the interface associated with each route */
    for (n = 0; n < routes->dwNumEntries; n++)
    {
        IF_INDEX ifindex;
        DWORD ifmetric, ifdefault = 0;
        BOOL exists = FALSE;

        /* Check if this is a default route (there may be more than one) */
        if (!routes->table[n].dwForwardDest)
            ifdefault = ++default_routes;
        else if (routes->table[n].ForwardType != MIB_IPROUTE_TYPE_DIRECT)
            continue;
        ifindex = routes->table[n].dwForwardIfIndex;
        ifmetric = routes->table[n].dwForwardMetric1;
        /* Only store the lowest valued metric for an interface */
        for (j = 0; j < numroutes; j++)
        {
            if (route_addrs[j].interface == ifindex)
            {
                if (route_addrs[j].metric > ifmetric)
                    route_addrs[j].metric = ifmetric;
                exists = TRUE;
            }
        }
        if (exists)
            continue;
        new_route_addrs = realloc( route_addrs, (numroutes + 1) * sizeof(struct route) );
        if (!new_route_addrs)
            goto cleanup;
        route_addrs = new_route_addrs;
        route_addrs[numroutes].interface = ifindex;
        route_addrs[numroutes].metric = ifmetric;
        route_addrs[numroutes].default_route = ifdefault;
        /* If no IP is found in the next step (for whatever reason)
         * then fall back to the magic loopback address.
         */
        memcpy( &route_addrs[numroutes].addr.s_addr, magic_loopback_addr, 4 );
        numroutes++;
    }
    if (numroutes == 0)
       goto cleanup; /* No routes, fall back to the Magic IP */

    /* Find the IP address associated with each found interface */
    for (i = 0; i < numroutes; i++)
    {
        for (k = adapters; k != NULL; k = k->Next)
        {
            char *ip = k->IpAddressList.IpAddress.String;

            if (route_addrs[i].interface == k->Index)
            {
                route_addrs[i].addr.s_addr = inet_addr(ip);
                if (memcmp( &route_addrs[i].addr.s_addr, magic_loopback_addr, 4 )) ++matched_routes;
            }
        }
    }

    if (matched_routes)
    {
        for (i = 0; i < numroutes; ++i)
        {
            if (!memcmp( &route_addrs[i].addr.s_addr, magic_loopback_addr, 4 ))
            {
                --numroutes;
                memmove( &route_addrs[i], &route_addrs[i + 1], sizeof(*route_addrs) * (numroutes - i) );
                --i;
            }
        }
    }
    /* Allocate a hostent and enough memory for all the IPs,
     * including the NULL at the end of the list.
     */
    hostlist = create_hostent( hostname, 1, 0, numroutes+1, sizeof(struct in_addr) );
    if (hostlist == NULL)
        goto cleanup;
    hostlist->h_addr_list[numroutes] = NULL;
    hostlist->h_aliases[0] = NULL;
    hostlist->h_addrtype = AF_INET;
    hostlist->h_length = sizeof(struct in_addr);

    /* Reorder the entries before placing them in the host list. Windows expects
     * the IP list in order from highest priority to lowest (the critical thing
     * is that most applications expect the first IP to be the default route).
     */
    if (numroutes > 1)
        qsort( route_addrs, numroutes, sizeof(struct route), compare_routes_by_metric_asc );

    for (i = 0; i < numroutes; i++)
        *(struct in_addr *)hostlist->h_addr_list[i] = route_addrs[i].addr;

cleanup:
    free( route_addrs );
    free( adapters );
    free( routes );
    return hostlist;
}


/***********************************************************************
 *      gethostbyname   (ws2_32.52)
 */
struct hostent * WINAPI gethostbyname( const char *name )
{
    struct hostent *host = NULL;
    char hostname[100];
    struct gethostname_params params = { hostname, sizeof(hostname) };
    int ret;

    TRACE( "%s\n", debugstr_a(name) );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return NULL;
    }

    if ((ret = WS_CALL( gethostname, &params )))
    {
        SetLastError( ret );
        return NULL;
    }

    if (!name || !name[0])
        name = hostname;

    /* If the hostname of the local machine is requested then return the
     * complete list of local IP addresses */
    if (!strcmp( name, hostname ))
        host = get_local_ips( hostname );

    /* If any other hostname was requested (or the routing table lookup failed)
     * then return the IP found by the host OS */
    if (!host)
    {
        unsigned int size = 1024;
        struct gethostbyname_params params = { name, NULL, &size };
        int ret;

        for (;;)
        {
            if (!(params.host = get_hostent_buffer( size )))
                return NULL;

            if ((ret = WS_CALL( gethostbyname, &params )) != ERROR_INSUFFICIENT_BUFFER)
                break;
        }

        SetLastError( ret );
        return ret ? NULL : params.host;
    }

    if (host && host->h_addr_list[0][0] == 127 && strcmp( name, "localhost" ))
    {
        /* hostname != "localhost" but has loopback address. replace by our
         * special address.*/
        memcpy( host->h_addr_list[0], magic_loopback_addr, 4 );
    }

    return host;
}


/***********************************************************************
 *      gethostname   (ws2_32.57)
 */
int WINAPI gethostname( char *name, int namelen )
{
    char buf[256];
    struct gethostname_params params = { buf, sizeof(buf) };
    int len, ret;

    TRACE( "name %p, len %d\n", name, namelen );

    if (!name)
    {
        SetLastError( WSAEFAULT );
        return -1;
    }

    if ((ret = WS_CALL( gethostname, &params )))
    {
        SetLastError( ret );
        return -1;
    }

    TRACE( "<- %s\n", debugstr_a(buf) );
    len = strlen( buf );
    if (len > 15)
        WARN( "Windows supports NetBIOS name length up to 15 bytes!\n" );
    if (namelen <= len)
    {
        SetLastError( WSAEFAULT );
        return -1;
    }
    strcpy( name, buf );
    return 0;
}


/***********************************************************************
 *      GetHostNameW   (ws2_32.@)
 */
int WINAPI GetHostNameW( WCHAR *name, int namelen )
{
    char buf[256];
    struct gethostname_params params = { buf, sizeof(buf) };
    int ret;

    TRACE( "name %p, len %d\n", name, namelen );

    if (!name)
    {
        SetLastError( WSAEFAULT );
        return -1;
    }

    if ((ret = WS_CALL( gethostname, &params )))
    {
        SetLastError( ret );
        return -1;
    }

    if (MultiByteToWideChar( CP_ACP, 0, buf, -1, NULL, 0 ) > namelen)
    {
        SetLastError( WSAEFAULT );
        return -1;
    }
    MultiByteToWideChar( CP_ACP, 0, buf, -1, name, namelen );
    return 0;
}


static char *read_etc_file( const WCHAR *filename, DWORD *ret_size )
{
    WCHAR path[MAX_PATH];
    DWORD size = sizeof(path);
    HANDLE file;
    char *data;
    LONG ret;

    if ((ret = RegGetValueW( HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Services\\tcpip\\Parameters",
                             L"DatabasePath", RRF_RT_REG_SZ, NULL, path, &size )))
    {
        ERR( "failed to get database path, error %lu\n", ret );
        return NULL;
    }
    wcscat( path, L"\\" );
    wcscat( path, filename );

    file = CreateFileW( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL );
    if (file == INVALID_HANDLE_VALUE)
    {
        ERR( "failed to open %s, error %lu\n", debugstr_w( path ), GetLastError() );
        return NULL;
    }

    size = GetFileSize( file, NULL );
    if (!(data = malloc( size )) || !ReadFile( file, data, size, ret_size, NULL ))
    {
        WARN( "failed to read file, error %lu\n", GetLastError() );
        free( data );
        data = NULL;
    }
    CloseHandle( file );
    return data;
}

/* returns "end" if there was no space */
static char *next_space( const char *p, const char *end )
{
    while (p < end && !isspace( *p ))
        ++p;
    return (char *)p;
}

/* returns "end" if there was no non-space */
static char *next_non_space( const char *p, const char *end )
{
    while (p < end && isspace( *p ))
        ++p;
    return (char *)p;
}


static struct protoent *get_protoent_buffer( unsigned int size )
{
    struct per_thread_data *data = get_per_thread_data();
    struct protoent *new_buffer;

    if (data->pe_len < size)
    {
        if (!(new_buffer = realloc( data->pe_buffer, size )))
        {
            SetLastError( WSAENOBUFS );
            return NULL;
        }
        data->pe_buffer = new_buffer;
        data->pe_len = size;
    }
    return data->pe_buffer;
}

/* Parse the first valid line into a protoent structure, returning NULL if
 * there is no valid line. Updates cursor to point to the start of the next
 * line or the end of the file. */
static struct protoent *get_next_protocol( const char **cursor, const char *end )
{
    const char *p = *cursor;

    while (p < end)
    {
        const char *line_end, *next_line;
        size_t needed_size, line_len;
        unsigned int alias_count = 0;
        struct protoent *proto;
        const char *name;
        int number;
        char *q;

        for (line_end = p; line_end < end && *line_end != '\n' && *line_end != '#'; ++line_end)
            ;
        TRACE( "parsing line %s\n", debugstr_an(p, line_end - p) );

        for (next_line = line_end; next_line < end && *next_line != '\n'; ++next_line)
            ;
        if (next_line < end)
            ++next_line; /* skip over the newline */

        p = next_non_space( p, line_end );
        if (p == line_end)
        {
            p = next_line;
            continue;
        }

        /* parse the name */

        name = p;
        line_len = line_end - name;

        p = next_space( p, line_end );
        if (p == line_end)
        {
            p = next_line;
            continue;
        }

        p = next_non_space( p, line_end );

        /* parse the number */

        number = atoi( p );

        p = next_space( p, line_end );
        p = next_non_space( p, line_end );

        /* we will copy the entire line after the protoent structure, then
         * replace spaces with null bytes as necessary */

        while (p < line_end)
        {
            ++alias_count;

            p = next_space( p, line_end );
            p = next_non_space( p, line_end );
        }
        needed_size = sizeof(*proto) + line_len + 1 + (alias_count + 1) * sizeof(char *);

        if (!(proto = get_protoent_buffer( needed_size )))
        {
            SetLastError( WSAENOBUFS );
            return NULL;
        }

        proto->p_proto = number;
        proto->p_aliases = (char **)(proto + 1);
        proto->p_name = (char *)(proto->p_aliases + alias_count + 1);

        memcpy( proto->p_name, name, line_len );
        proto->p_name[line_len] = 0;

        line_end = proto->p_name + line_len;

        q = proto->p_name;
        q = next_space( q, line_end );
        *q++ = 0;
        q = next_non_space( q, line_end );
        /* skip over the number */
        q = next_space( q, line_end );
        q = next_non_space( q, line_end );

        alias_count = 0;
        while (q < line_end)
        {
            proto->p_aliases[alias_count++] = q;
            q = next_space( q, line_end );
            if (q < line_end) *q++ = 0;
            q = next_non_space( q, line_end );
        }
        proto->p_aliases[alias_count] = NULL;

        *cursor = next_line;
        return proto;
    }

    SetLastError( WSANO_DATA );
    return NULL;
}


/***********************************************************************
 *      getprotobyname   (ws2_32.53)
 */
struct protoent * WINAPI getprotobyname( const char *name )
{
    struct protoent *proto;
    const char *cursor;
    char *file;
    DWORD size;

    TRACE( "%s\n", debugstr_a(name) );

    if (!(file = read_etc_file( L"protocol", &size )))
    {
        SetLastError( WSANO_DATA );
        return NULL;
    }

    cursor = file;
    while ((proto = get_next_protocol( &cursor, file + size )))
    {
        if (!stricmp( proto->p_name, name ))
            break;
    }

    free( file );
    return proto;
}


/***********************************************************************
 *      getprotobynumber   (ws2_32.54)
 */
struct protoent * WINAPI getprotobynumber( int number )
{
    struct protoent *proto;
    const char *cursor;
    char *file;
    DWORD size;

    TRACE( "%d\n", number );

    if (!(file = read_etc_file( L"protocol", &size )))
    {
        SetLastError( WSANO_DATA );
        return NULL;
    }

    cursor = file;
    while ((proto = get_next_protocol( &cursor, file + size )))
    {
        if (proto->p_proto == number)
            break;
    }

    free( file );
    return proto;
}


static struct servent *get_servent_buffer( int size )
{
    struct per_thread_data *data = get_per_thread_data();
    struct servent *new_buffer;

    if (data->se_len < size)
    {
        if (!(new_buffer = realloc( data->se_buffer, size )))
        {
            SetLastError( WSAENOBUFS );
            return NULL;
        }
        data->se_buffer = new_buffer;
        data->se_len = size;
    }
    return data->se_buffer;
}

/* Parse the first valid line into a servent structure, returning NULL if
 * there is no valid line. Updates cursor to point to the start of the next
 * line or the end of the file. */
static struct servent *get_next_service( const char **cursor, const char *end )
{
    const char *p = *cursor;

    while (p < end)
    {
        const char *line_end, *next_line;
        size_t needed_size, line_len;
        unsigned int alias_count = 0;
        struct servent *serv;
        const char *name;
        int port;
        char *q;

        for (line_end = p; line_end < end && *line_end != '\n' && *line_end != '#'; ++line_end)
            ;
        TRACE( "parsing line %s\n", debugstr_an(p, line_end - p) );

        for (next_line = line_end; next_line < end && *next_line != '\n'; ++next_line)
            ;
        if (next_line < end)
            ++next_line; /* skip over the newline */

        p = next_non_space( p, line_end );
        if (p == line_end)
        {
            p = next_line;
            continue;
        }

        /* parse the name */

        name = p;
        line_len = line_end - name;

        p = next_space( p, line_end );
        if (p == line_end)
        {
            p = next_line;
            continue;
        }

        p = next_non_space( p, line_end );

        /* parse the port */

        port = atoi( p );
        p = memchr( p, '/', line_end - p );
        if (!p)
        {
            p = next_line;
            continue;
        }

        p = next_space( p, line_end );
        p = next_non_space( p, line_end );

        /* we will copy the entire line after the servent structure, then
         * replace spaces with null bytes as necessary */

        while (p < line_end)
        {
            ++alias_count;

            p = next_space( p, line_end );
            p = next_non_space( p, line_end );
        }
        needed_size = sizeof(*serv) + line_len + 1 + (alias_count + 1) * sizeof(char *);

        if (!(serv = get_servent_buffer( needed_size )))
        {
            SetLastError( WSAENOBUFS );
            return NULL;
        }

        serv->s_port = htons( port );
        serv->s_aliases = (char **)(serv + 1);
        serv->s_name = (char *)(serv->s_aliases + alias_count + 1);

        memcpy( serv->s_name, name, line_len );
        serv->s_name[line_len] = 0;

        line_end = serv->s_name + line_len;

        q = serv->s_name;
        q = next_space( q, line_end );
        *q++ = 0;
        q = next_non_space( q, line_end );
        /* skip over the number */
        q = memchr( q, '/', line_end - q );
        serv->s_proto = ++q;
        q = next_space( q, line_end );
        if (q < line_end) *q++ = 0;
        q = next_non_space( q, line_end );

        alias_count = 0;
        while (q < line_end)
        {
            serv->s_aliases[alias_count++] = q;
            q = next_space( q, line_end );
            if (q < line_end) *q++ = 0;
            q = next_non_space( q, line_end );
        }
        serv->s_aliases[alias_count] = NULL;

        *cursor = next_line;
        return serv;
    }

    SetLastError( WSANO_DATA );
    return NULL;
}


/***********************************************************************
 *      getservbyname   (ws2_32.55)
 */
struct servent * WINAPI getservbyname( const char *name, const char *proto )
{
    struct servent *serv;
    const char *cursor;
    char *file;
    DWORD size;

    TRACE( "name %s, proto %s\n", debugstr_a(name), debugstr_a(proto) );

    if (!(file = read_etc_file( L"services", &size )))
    {
        SetLastError( WSANO_DATA );
        return NULL;
    }

    cursor = file;
    while ((serv = get_next_service( &cursor, file + size )))
    {
        if (!stricmp( serv->s_name, name ) && (!proto || !stricmp( serv->s_proto, proto )))
            break;
    }

    free( file );
    return serv;
}


/***********************************************************************
 *      getservbyport   (ws2_32.56)
 */
struct servent * WINAPI getservbyport( int port, const char *proto )
{
    struct servent *serv;
    const char *cursor;
    char *file;
    DWORD size;

    TRACE( "port %d, proto %s\n", port, debugstr_a(proto) );

    if (!(file = read_etc_file( L"services", &size )))
    {
        SetLastError( WSANO_DATA );
        return NULL;
    }

    cursor = file;
    while ((serv = get_next_service( &cursor, file + size )))
    {
        if (serv->s_port == port && (!proto || !stricmp( serv->s_proto, proto )))
            break;
    }

    free( file );
    return serv;
}


/***********************************************************************
 *      inet_ntoa   (ws2_32.12)
 */
char * WINAPI inet_ntoa( struct in_addr in )
{
    unsigned int long_ip = ntohl( in.s_addr );
    struct per_thread_data *data = get_per_thread_data();

    sprintf( data->ntoa_buffer, "%u.%u.%u.%u",
             (long_ip >> 24) & 0xff,
             (long_ip >> 16) & 0xff,
             (long_ip >> 8) & 0xff,
             long_ip & 0xff );

    return data->ntoa_buffer;
}


/***********************************************************************
 *      inet_ntop   (ws2_32.@)
 */
const char * WINAPI inet_ntop( int family, void *addr, char *buffer, SIZE_T len )
{
    NTSTATUS status;
    ULONG size = min( len, (ULONG)-1 );

    TRACE( "family %d, addr %p, buffer %p, len %Id\n", family, addr, buffer, len );
    if (!buffer)
    {
        SetLastError( STATUS_INVALID_PARAMETER );
        return NULL;
    }

    switch (family)
    {
    case AF_INET:
    {
        status = RtlIpv4AddressToStringExA( (IN_ADDR *)addr, 0, buffer, &size );
        break;
    }
    case AF_INET6:
    {
        status = RtlIpv6AddressToStringExA( (IN6_ADDR *)addr, 0, 0, buffer, &size );
        break;
    }
    default:
        SetLastError( WSAEAFNOSUPPORT );
        return NULL;
    }

    if (status == STATUS_SUCCESS) return buffer;
    SetLastError( STATUS_INVALID_PARAMETER );
    return NULL;
}

/***********************************************************************
 *      inet_pton   (ws2_32.@)
 */
int WINAPI inet_pton( int family, const char *addr, void *buffer )
{
    NTSTATUS status;
    const char *terminator;

    TRACE( "family %d, addr %s, buffer %p\n", family, debugstr_a(addr), buffer );

    if (!addr || !buffer)
    {
        SetLastError( WSAEFAULT );
        return -1;
    }

    switch (family)
    {
    case AF_INET:
        status = RtlIpv4StringToAddressA(addr, TRUE, &terminator, buffer);
        break;
    case AF_INET6:
        status = RtlIpv6StringToAddressA(addr, &terminator, buffer);
        break;
    default:
        SetLastError( WSAEAFNOSUPPORT );
        return -1;
    }

    return (status == STATUS_SUCCESS && *terminator == 0);
}

/***********************************************************************
 *      InetPtonW   (ws2_32.@)
 */
int WINAPI InetPtonW( int family, const WCHAR *addr, void *buffer )
{
    char *addrA;
    int len;
    INT ret;

    TRACE( "family %d, addr %s, buffer %p\n", family, debugstr_w(addr), buffer );

    if (!addr)
    {
        SetLastError(WSAEFAULT);
        return SOCKET_ERROR;
    }

    len = WideCharToMultiByte( CP_ACP, 0, addr, -1, NULL, 0, NULL, NULL );
    if (!(addrA = malloc( len )))
    {
        SetLastError( WSA_NOT_ENOUGH_MEMORY );
        return -1;
    }
    WideCharToMultiByte( CP_ACP, 0, addr, -1, addrA, len, NULL, NULL );

    ret = inet_pton( family, addrA, buffer );
    if (!ret) SetLastError( WSAEINVAL );

    free( addrA );
    return ret;
}

/***********************************************************************
 *      InetNtopW   (ws2_32.@)
 */
const WCHAR * WINAPI InetNtopW( int family, void *addr, WCHAR *buffer, SIZE_T len )
{
    char bufferA[INET6_ADDRSTRLEN];
    PWSTR ret = NULL;

    TRACE( "family %d, addr %p, buffer %p, len %Iu\n", family, addr, buffer, len );

    if (inet_ntop( family, addr, bufferA, sizeof(bufferA) ))
    {
        if (MultiByteToWideChar( CP_ACP, 0, bufferA, -1, buffer, len ))
            ret = buffer;
        else
            SetLastError( ERROR_INVALID_PARAMETER );
    }
    return ret;
}


/***********************************************************************
 *      WSAStringToAddressA   (ws2_32.@)
 */
int WINAPI WSAStringToAddressA( char *string, int family, WSAPROTOCOL_INFOA *protocol_info,
                                struct sockaddr *addr, int *addr_len )
{
    NTSTATUS status;

    TRACE( "string %s, family %u\n", debugstr_a(string), family );

    if (!addr || !addr_len) return -1;

    if (!string)
    {
        SetLastError( WSAEINVAL );
        return -1;
    }

    if (protocol_info)
        FIXME( "ignoring protocol_info\n" );

    switch (family)
    {
    case AF_INET:
    {
        struct sockaddr_in *addr4 = (struct sockaddr_in *)addr;

        if (*addr_len < sizeof(struct sockaddr_in))
        {
            *addr_len = sizeof(struct sockaddr_in);
            SetLastError( WSAEFAULT );
            return -1;
        }
        memset( addr, 0, sizeof(struct sockaddr_in) );

        status = RtlIpv4StringToAddressExA( string, FALSE, &addr4->sin_addr, &addr4->sin_port );
        if (status != STATUS_SUCCESS)
        {
            SetLastError( WSAEINVAL );
            return -1;
        }
        addr4->sin_family = AF_INET;
        *addr_len = sizeof(struct sockaddr_in);
        return 0;
    }
    case AF_INET6:
    {
        struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)addr;

        if (*addr_len < sizeof(struct sockaddr_in6))
        {
            *addr_len = sizeof(struct sockaddr_in6);
            SetLastError( WSAEFAULT );
            return -1;
        }
        memset( addr, 0, sizeof(struct sockaddr_in6) );

        status = RtlIpv6StringToAddressExA( string, &addr6->sin6_addr, &addr6->sin6_scope_id, &addr6->sin6_port );
        if (status != STATUS_SUCCESS)
        {
            SetLastError( WSAEINVAL );
            return -1;
        }
        addr6->sin6_family = AF_INET6;
        *addr_len = sizeof(struct sockaddr_in6);
        return 0;
    }
    default:
        /* According to MSDN, only AF_INET and AF_INET6 are supported. */
        TRACE( "Unsupported address family specified: %d.\n", family );
        SetLastError( WSAEINVAL );
        return -1;
    }
}


/***********************************************************************
 *      WSAStringToAddressW   (ws2_32.@)
 */
int WINAPI WSAStringToAddressW( WCHAR *string, int family, WSAPROTOCOL_INFOW *protocol_info,
                                struct sockaddr *addr, int *addr_len )
{
    WSAPROTOCOL_INFOA infoA;
    WSAPROTOCOL_INFOA *protocol_infoA = NULL;
    int sizeA, ret;
    char *stringA;

    TRACE( "string %s, family %u\n", debugstr_w(string), family );

    if (!addr || !addr_len) return -1;

    if (protocol_info)
    {
        protocol_infoA = &infoA;
        memcpy( protocol_infoA, protocol_info, FIELD_OFFSET( WSAPROTOCOL_INFOA, szProtocol ) );

        if (!WideCharToMultiByte( CP_ACP, 0, protocol_info->szProtocol, -1, protocol_infoA->szProtocol,
                                  sizeof(protocol_infoA->szProtocol), NULL, NULL ))
        {
            SetLastError( WSAEINVAL );
            return -1;
        }
    }

    if (!string)
    {
        SetLastError( WSAEINVAL );
        return -1;
    }

    sizeA = WideCharToMultiByte( CP_ACP, 0, string, -1, NULL, 0, NULL, NULL );
    if (!(stringA = malloc( sizeA )))
    {
        SetLastError( WSA_NOT_ENOUGH_MEMORY );
        return -1;
    }
    WideCharToMultiByte( CP_ACP, 0, string, -1, stringA, sizeA, NULL, NULL );
    ret = WSAStringToAddressA( stringA, family, protocol_infoA, addr, addr_len );
    free( stringA );
    return ret;
}


/***********************************************************************
 *      WSAAddressToStringA   (ws2_32.@)
 */
int WINAPI WSAAddressToStringA( struct sockaddr *addr, DWORD addr_len,
                                WSAPROTOCOL_INFOA *info, char *string, DWORD *string_len )
{
    char buffer[64];
    DWORD size;

    TRACE( "addr %s\n", debugstr_sockaddr(addr) );

    if (!addr) return SOCKET_ERROR;
    if (!string || !string_len) return SOCKET_ERROR;

    switch (addr->sa_family)
    {
    case AF_INET:
    {
        const struct sockaddr_in *addr4 = (const struct sockaddr_in *)addr;
        unsigned int long_ip = ntohl( addr4->sin_addr.s_addr );
        char *p;

        if (addr_len < sizeof(struct sockaddr_in)) return -1;
        sprintf( buffer, "%u.%u.%u.%u:%u",
                 (long_ip >> 24) & 0xff,
                 (long_ip >> 16) & 0xff,
                 (long_ip >> 8) & 0xff,
                 long_ip & 0xff,
                 ntohs( addr4->sin_port ) );

        p = strchr( buffer, ':' );
        if (!addr4->sin_port) *p = 0;
        break;
    }
    case AF_INET6:
    {
        struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)addr;
        size_t len;

        buffer[0] = 0;
        if (addr_len < sizeof(struct sockaddr_in6)) return -1;
        if (addr6->sin6_port)
            strcpy( buffer, "[" );
        len = strlen( buffer );
        if (!inet_ntop( AF_INET6, &addr6->sin6_addr, &buffer[len], sizeof(buffer) - len ))
        {
            SetLastError( WSAEINVAL );
            return -1;
        }
        if (addr6->sin6_scope_id)
            sprintf( buffer + strlen( buffer ), "%%%lu", addr6->sin6_scope_id );
        if (addr6->sin6_port)
            sprintf( buffer + strlen( buffer ), "]:%u", ntohs( addr6->sin6_port ) );
        break;
    }
    case AF_BTH:
    {
        const SOCKADDR_BTH *sockaddr_bth = (const SOCKADDR_BTH *)addr;
        BLUETOOTH_ADDRESS addr_bth;

        if (addr_len < sizeof(SOCKADDR_BTH)) return -1;

        addr_bth.ullLong = sockaddr_bth->btAddr;
        sprintf( buffer, "(%02X:%02X:%02X:%02X:%02X:%02X)", addr_bth.rgBytes[5], addr_bth.rgBytes[4],
                 addr_bth.rgBytes[3], addr_bth.rgBytes[2], addr_bth.rgBytes[1], addr_bth.rgBytes[0] );
        if (sockaddr_bth->port)
            sprintf( buffer + 19, ":%lu", sockaddr_bth->port );
        break;
    }
    default:
        SetLastError( WSAEINVAL );
        return -1;
    }

    size = strlen( buffer ) + 1;

    if (*string_len < size)
    {
        *string_len = size;
        SetLastError( WSAEFAULT );
        return -1;
    }

    TRACE( "=> %s, %lu chars\n", debugstr_a(buffer), size );
    *string_len = size;
    strcpy( string, buffer );
    return 0;
}


/***********************************************************************
 *      WSAAddressToStringW   (ws2_32.@)
 */
int WINAPI WSAAddressToStringW( struct sockaddr *addr, DWORD addr_len,
                                WSAPROTOCOL_INFOW *info, WCHAR *string, DWORD *string_len )
{
    INT ret;
    char buf[64];

    TRACE( "(%p, %lu, %p, %p, %p)\n", addr, addr_len, info, string, string_len );

    if ((ret = WSAAddressToStringA( addr, addr_len, NULL, buf, string_len ))) return ret;

    MultiByteToWideChar( CP_ACP, 0, buf, *string_len, string, *string_len );
    TRACE( "=> %s, %lu chars\n", debugstr_w(string), *string_len );
    return 0;
}

/***********************************************************************
 *      inet_addr   (ws2_32.11)
 */
u_long WINAPI inet_addr( const char *str )
{
    unsigned long a[4] = { 0 };
    const char *s = str;
    unsigned char *d;
    unsigned int i;
    u_long addr;
    char *z;

    TRACE( "str %s.\n", debugstr_a(str) );

    if (!s)
    {
        SetLastError( WSAEFAULT );
        return INADDR_NONE;
    }

    d = (unsigned char *)&addr;

    if (s[0] == ' ' && !s[1]) return 0;

    for (i = 0; i < 4; ++i)
    {
        a[i] = strtoul( s, &z, 0 );
        if (z == s || !isdigit( *s )) return INADDR_NONE;
        if (!*z || isspace(*z)) break;
        if (*z != '.') return INADDR_NONE;
        s = z + 1;
    }

    if (i == 4) return INADDR_NONE;

    switch (i)
    {
        case 0:
            a[1] = a[0] & 0xffffff;
            a[0] >>= 24;
            /* fallthrough */
        case 1:
            a[2] = a[1] & 0xffff;
            a[1] >>= 16;
            /* fallthrough */
        case 2:
            a[3] = a[2] & 0xff;
            a[2] >>= 8;
    }
    for (i = 0; i < 4; ++i)
    {
        if (a[i] > 255) return INADDR_NONE;
        d[i] = a[i];
    }
    return addr;
}


/***********************************************************************
 *      htonl   (ws2_32.8)
 */
u_long WINAPI htonl( u_long hostlong )
{
    return RtlUlongByteSwap( hostlong );
}


/***********************************************************************
 *      htons   (ws2_32.9)
 */
u_short WINAPI htons( u_short hostshort )
{
    return RtlUshortByteSwap( hostshort );
}


/***********************************************************************
 *      WSAHtonl   (ws2_32.@)
 */
int WINAPI WSAHtonl( SOCKET s, u_long hostlong, u_long *netlong )
{
    if (netlong)
    {
        *netlong = htonl( hostlong );
        return 0;
    }
    SetLastError( WSAEFAULT );
    return -1;
}


/***********************************************************************
 *      WSAHtons   (ws2_32.@)
 */
int WINAPI WSAHtons( SOCKET s, u_short hostshort, u_short *netshort )
{
    if (netshort)
    {
        *netshort = htons( hostshort );
        return 0;
    }
    SetLastError( WSAEFAULT );
    return -1;
}


/***********************************************************************
 *      ntohl   (ws2_32.14)
 */
u_long WINAPI ntohl( u_long netlong )
{
    return RtlUlongByteSwap( netlong );
}


/***********************************************************************
 *      ntohs   (ws2_32.15)
 */
u_short WINAPI ntohs( u_short netshort )
{
    return RtlUshortByteSwap( netshort );
}


/***********************************************************************
 *      WSANtohl   (ws2_32.@)
 */
int WINAPI WSANtohl( SOCKET s, u_long netlong, u_long *hostlong )
{
    if (!hostlong) return WSAEFAULT;

    *hostlong = ntohl( netlong );
    return 0;
}


/***********************************************************************
 *      WSANtohs   (ws2_32.@)
 */
int WINAPI WSANtohs( SOCKET s, u_short netshort, u_short *hostshort )
{
    if (!hostshort) return WSAEFAULT;

    *hostshort = ntohs( netshort );
    return 0;
}


/***********************************************************************
 *      WSAInstallServiceClassA   (ws2_32.@)
 */
int WINAPI WSAInstallServiceClassA( WSASERVICECLASSINFOA *info )
{
    FIXME( "Request to install service %s\n", debugstr_a(info->lpszServiceClassName) );
    SetLastError( WSAEACCES );
    return -1;
}


/***********************************************************************
 *      WSAInstallServiceClassW   (ws2_32.@)
 */
int WINAPI WSAInstallServiceClassW( WSASERVICECLASSINFOW *info )
{
    FIXME( "Request to install service %s\n", debugstr_w(info->lpszServiceClassName) );
    SetLastError( WSAEACCES );
    return -1;
}


/***********************************************************************
 *      WSARemoveServiceClass   (ws2_32.@)
 */
int WINAPI WSARemoveServiceClass( GUID *info )
{
    FIXME( "Request to remove service %s\n", debugstr_guid(info) );
    SetLastError( WSATYPE_NOT_FOUND );
    return -1;
}


/***********************************************************************
 *      WSAGetServiceClassInfoA   (ws2_32.@)
 */
int WINAPI WSAGetServiceClassInfoA( GUID *provider, GUID *service, DWORD *len,
                                    WSASERVICECLASSINFOA *info )
{
    FIXME( "(%s %s %p %p) Stub!\n", debugstr_guid(provider), debugstr_guid(service), len, info );
    SetLastError( WSA_NOT_ENOUGH_MEMORY );
    return -1;
}


/***********************************************************************
 *      WSAGetServiceClassInfoW   (ws2_32.@)
 */
int WINAPI WSAGetServiceClassInfoW( GUID *provider, GUID *service, DWORD *len,
                                    WSASERVICECLASSINFOW *info )
{
    FIXME( "(%s %s %p %p) Stub!\n", debugstr_guid(provider), debugstr_guid(service), len, info );
    SetLastError( WSA_NOT_ENOUGH_MEMORY );
    return -1;
}


/***********************************************************************
 *      WSAGetServiceClassNameByClassIdA   (ws2_32.@)
 */
int WINAPI WSAGetServiceClassNameByClassIdA( GUID *class, char *service, DWORD *len )
{
    FIXME( "(%s %p %p) Stub!\n", debugstr_guid(class), service, len );
    SetLastError( WSA_NOT_ENOUGH_MEMORY );
    return -1;
}


/***********************************************************************
 *      WSAGetServiceClassNameByClassIdW   (ws2_32.@)
 */
int WINAPI WSAGetServiceClassNameByClassIdW( GUID *class, WCHAR *service, DWORD *len )
{
    FIXME( "(%s %p %p) Stub!\n", debugstr_guid(class), service, len );
    SetLastError( WSA_NOT_ENOUGH_MEMORY );
    return -1;
}


static const struct namespace_provider
{
    GUID         provider_id;
    DWORD        namespace;
    BOOL         active;
    DWORD        version;
    const WCHAR *identifier;
} namespace_providers[] =
{
    {
        { 0x22059d40, 0x7e9e, 0x11cf, { 0xae, 0x5a, 0x00, 0xaa, 0x00, 0xa7, 0x11, 0x2b } },
        NS_DNS, TRUE, 0, L"Tcpip"
    },
    {
        { 0x6642243a, 0x3ba8, 0x4aa6, { 0xba, 0xa5, 0x2e, 0x0b, 0xd7, 0x1f, 0xdd, 0x83 } },
        NS_NLA, TRUE, 0, L"Network Location Awareness (NLA) Namespace"
    },
};

DECLARE_CRITICAL_SECTION(lookup_cs);
static struct list lookup_handles = LIST_INIT(lookup_handles);

struct lookup_session
{
    struct list entry;
    DWORD namespace;
    DWORD flags;
    size_t count;
    size_t index;
    WCHAR **names;
};

static void free_lookup_session( struct lookup_session *session )
{
    size_t i;
    for (i = 0; i < session->count; i++) free( session->names[i] );
    free( session->names );
    free( session );
}

static void populate_nla_networks( struct lookup_session *session )
{
    IP_ADAPTER_ADDRESSES *addrs = NULL, *cur;
    ULONG size = 4096, err;
    size_t count = 0;

    if (!(addrs = malloc( size ))) return;
    while ((err = GetAdaptersAddresses( AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                                        GAA_FLAG_SKIP_DNS_SERVER, NULL, addrs, &size )) == ERROR_BUFFER_OVERFLOW)
    {
        IP_ADAPTER_ADDRESSES *tmp = realloc( addrs, size );
        if (!tmp) { free( addrs ); return; }
        addrs = tmp;
    }
    if (err != ERROR_SUCCESS) { free( addrs ); return; }

    for (cur = addrs; cur; cur = cur->Next)
    {
        if (cur->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (cur->FriendlyName && cur->FriendlyName[0]) count++;
    }
    if (count && (session->names = calloc( count, sizeof(WCHAR *) )))
    {
        for (cur = addrs; cur; cur = cur->Next)
        {
            if (cur->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            if (cur->FriendlyName && cur->FriendlyName[0])
            {
                WCHAR *dup = wcsdup( cur->FriendlyName );
                if (dup) session->names[session->count++] = dup;
            }
        }
    }
    free( addrs );
}

/***********************************************************************
 *      WSALookupServiceBeginW   (ws2_32.@)
 */
int WINAPI WSALookupServiceBeginW( WSAQUERYSETW *query, DWORD flags, HANDLE *lookup )
{
    struct lookup_session *session;

    TRACE( "(%p %#lx %p)\n", query, flags, lookup );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return SOCKET_ERROR;
    }
    if (!query || !lookup)
    {
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }
    if (query->dwSize < sizeof(WSAQUERYSETW))
    {
        SetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }
    if (query->lpNSProviderId)
    {
        unsigned int i;
        BOOL known = FALSE;
        for (i = 0; i < ARRAY_SIZE(namespace_providers); i++)
            if (IsEqualGUID( query->lpNSProviderId, &namespace_providers[i].provider_id ))
                known = TRUE;
        if (!known)
        {
            SetLastError( WSAEINVAL );
            return SOCKET_ERROR;
        }
    }
    if (query->dwNameSpace != NS_ALL && query->dwNameSpace != NS_DNS && query->dwNameSpace != NS_NLA)
    {
        SetLastError( WSASERVICE_NOT_FOUND );
        return SOCKET_ERROR;
    }

    if (!(session = calloc( 1, sizeof(*session) )))
    {
        SetLastError( WSA_NOT_ENOUGH_MEMORY );
        return SOCKET_ERROR;
    }
    session->namespace = query->dwNameSpace;
    session->flags = flags;

    if (query->dwNameSpace == NS_ALL || query->dwNameSpace == NS_NLA)
        populate_nla_networks( session );

    EnterCriticalSection( &lookup_cs );
    list_add_tail( &lookup_handles, &session->entry );
    LeaveCriticalSection( &lookup_cs );

    *lookup = session;
    SetLastError( ERROR_SUCCESS );
    return 0;
}


/***********************************************************************
 *      WSALookupServiceBeginA   (ws2_32.@)
 */
int WINAPI WSALookupServiceBeginA( WSAQUERYSETA *query, DWORD flags, HANDLE *lookup )
{
    WSAQUERYSETW queryW;
    WCHAR *nameW = NULL, *commentW = NULL, *contextW = NULL, *qstrW = NULL;
    int ret, len;

    TRACE( "(%p %#lx %p)\n", query, flags, lookup );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return SOCKET_ERROR;
    }
    if (!query || !lookup)
    {
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }
    if (query->dwSize < sizeof(WSAQUERYSETA))
    {
        SetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }

    memset( &queryW, 0, sizeof(queryW) );
    queryW.dwSize = sizeof(queryW);
    queryW.lpServiceClassId = query->lpServiceClassId;
    queryW.lpVersion = query->lpVersion;
    queryW.dwNameSpace = query->dwNameSpace;
    queryW.lpNSProviderId = query->lpNSProviderId;
    queryW.dwNumberOfProtocols = query->dwNumberOfProtocols;
    queryW.lpafpProtocols = query->lpafpProtocols;
    queryW.dwNumberOfCsAddrs = query->dwNumberOfCsAddrs;
    queryW.lpcsaBuffer = query->lpcsaBuffer;
    queryW.dwOutputFlags = query->dwOutputFlags;
    queryW.lpBlob = query->lpBlob;

    if (query->lpszServiceInstanceName)
    {
        len = MultiByteToWideChar( CP_ACP, 0, query->lpszServiceInstanceName, -1, NULL, 0 );
        if (len <= 0 || (size_t)len > SIZE_MAX / sizeof(WCHAR) ||
            !(nameW = malloc( (size_t)len * sizeof(WCHAR) )) ||
            !MultiByteToWideChar( CP_ACP, 0, query->lpszServiceInstanceName, -1, nameW, len ))
            goto oom;
        queryW.lpszServiceInstanceName = nameW;
    }
    if (query->lpszComment)
    {
        len = MultiByteToWideChar( CP_ACP, 0, query->lpszComment, -1, NULL, 0 );
        if (len <= 0 || (size_t)len > SIZE_MAX / sizeof(WCHAR) ||
            !(commentW = malloc( (size_t)len * sizeof(WCHAR) )) ||
            !MultiByteToWideChar( CP_ACP, 0, query->lpszComment, -1, commentW, len ))
            goto oom;
        queryW.lpszComment = commentW;
    }
    if (query->lpszContext)
    {
        len = MultiByteToWideChar( CP_ACP, 0, query->lpszContext, -1, NULL, 0 );
        if (len <= 0 || (size_t)len > SIZE_MAX / sizeof(WCHAR) ||
            !(contextW = malloc( (size_t)len * sizeof(WCHAR) )) ||
            !MultiByteToWideChar( CP_ACP, 0, query->lpszContext, -1, contextW, len ))
            goto oom;
        queryW.lpszContext = contextW;
    }
    if (query->lpszQueryString)
    {
        len = MultiByteToWideChar( CP_ACP, 0, query->lpszQueryString, -1, NULL, 0 );
        if (len <= 0 || (size_t)len > SIZE_MAX / sizeof(WCHAR) ||
            !(qstrW = malloc( (size_t)len * sizeof(WCHAR) )) ||
            !MultiByteToWideChar( CP_ACP, 0, query->lpszQueryString, -1, qstrW, len ))
            goto oom;
        queryW.lpszQueryString = qstrW;
    }

    ret = WSALookupServiceBeginW( &queryW, flags, lookup );

    free( nameW );
    free( commentW );
    free( contextW );
    free( qstrW );
    return ret;

oom:
    free( nameW );
    free( commentW );
    free( contextW );
    free( qstrW );
    SetLastError( WSA_NOT_ENOUGH_MEMORY );
    return SOCKET_ERROR;
}


/***********************************************************************
 *      WSALookupServiceEnd   (ws2_32.@)
 */
int WINAPI WSALookupServiceEnd( HANDLE lookup )
{
    struct lookup_session *cursor;

    TRACE( "(%p)\n", lookup );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return SOCKET_ERROR;
    }
    if (!lookup)
    {
        SetLastError( ERROR_INVALID_HANDLE );
        return SOCKET_ERROR;
    }

    EnterCriticalSection( &lookup_cs );
    LIST_FOR_EACH_ENTRY( cursor, &lookup_handles, struct lookup_session, entry )
    {
        if (cursor == lookup)
        {
            list_remove( &cursor->entry );
            LeaveCriticalSection( &lookup_cs );
            free_lookup_session( cursor );
            SetLastError( ERROR_SUCCESS );
            return 0;
        }
    }
    LeaveCriticalSection( &lookup_cs );

    SetLastError( ERROR_INVALID_HANDLE );
    return SOCKET_ERROR;
}


/***********************************************************************
 *      WSALookupServiceNextW   (ws2_32.@)
 */
int WINAPI WSALookupServiceNextW( HANDLE lookup, DWORD flags, DWORD *len, WSAQUERYSETW *results )
{
    struct lookup_session *cursor, *session = NULL;
    DWORD needed;
    const WCHAR *name;

    TRACE( "(%p %#lx %p %p)\n", lookup, flags, len, results );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return SOCKET_ERROR;
    }
    if (!len || (!results && *len))
    {
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    EnterCriticalSection( &lookup_cs );
    LIST_FOR_EACH_ENTRY( cursor, &lookup_handles, struct lookup_session, entry )
    {
        if (cursor == lookup)
        {
            session = cursor;
            break;
        }
    }
    if (!session)
    {
        LeaveCriticalSection( &lookup_cs );
        SetLastError( ERROR_INVALID_HANDLE );
        return SOCKET_ERROR;
    }

    if (session->index >= session->count)
    {
        LeaveCriticalSection( &lookup_cs );
        SetLastError( WSA_E_NO_MORE );
        return SOCKET_ERROR;
    }

    name = session->names[session->index];
    needed = sizeof(WSAQUERYSETW) + (wcslen( name ) + 1) * sizeof(WCHAR);
    if (!results || *len < needed)
    {
        *len = needed;
        LeaveCriticalSection( &lookup_cs );
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    memset( results, 0, sizeof(*results) );
    results->dwSize = sizeof(*results);
    results->dwNameSpace = session->namespace ? session->namespace : NS_NLA;
    results->lpszServiceInstanceName = (WCHAR *)(results + 1);
    wcscpy( results->lpszServiceInstanceName, name );
    session->index++;

    LeaveCriticalSection( &lookup_cs );
    SetLastError( ERROR_SUCCESS );
    return 0;
}


/***********************************************************************
 *      WSALookupServiceNextA   (ws2_32.@)
 */
int WINAPI WSALookupServiceNextA( HANDLE lookup, DWORD flags, DWORD *len, WSAQUERYSETA *results )
{
    struct lookup_session *cursor, *session = NULL;
    DWORD needed, str_bytes;
    const WCHAR *name;

    TRACE( "(%p %#lx %p %p)\n", lookup, flags, len, results );

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return SOCKET_ERROR;
    }
    if (!len || (!results && *len))
    {
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    EnterCriticalSection( &lookup_cs );
    LIST_FOR_EACH_ENTRY( cursor, &lookup_handles, struct lookup_session, entry )
    {
        if (cursor == lookup)
        {
            session = cursor;
            break;
        }
    }
    if (!session)
    {
        LeaveCriticalSection( &lookup_cs );
        SetLastError( ERROR_INVALID_HANDLE );
        return SOCKET_ERROR;
    }

    if (session->index >= session->count)
    {
        LeaveCriticalSection( &lookup_cs );
        SetLastError( WSA_E_NO_MORE );
        return SOCKET_ERROR;
    }

    name = session->names[session->index];
    str_bytes = WideCharToMultiByte( CP_ACP, 0, name, -1, NULL, 0, NULL, NULL );
    if (!str_bytes || str_bytes > MAXDWORD - sizeof(WSAQUERYSETA))
    {
        LeaveCriticalSection( &lookup_cs );
        SetLastError( WSA_NOT_ENOUGH_MEMORY );
        return SOCKET_ERROR;
    }
    needed = sizeof(WSAQUERYSETA) + str_bytes;
    if (!results || *len < needed)
    {
        *len = needed;
        LeaveCriticalSection( &lookup_cs );
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    memset( results, 0, sizeof(*results) );
    results->dwSize = sizeof(*results);
    results->dwNameSpace = session->namespace ? session->namespace : NS_NLA;
    results->lpszServiceInstanceName = (char *)(results + 1);
    if (!WideCharToMultiByte( CP_ACP, 0, name, -1, results->lpszServiceInstanceName, str_bytes, NULL, NULL ))
    {
        results->lpszServiceInstanceName[0] = 0;
        LeaveCriticalSection( &lookup_cs );
        SetLastError( WSA_NOT_ENOUGH_MEMORY );
        return SOCKET_ERROR;
    }
    session->index++;

    LeaveCriticalSection( &lookup_cs );
    SetLastError( ERROR_SUCCESS );
    return 0;
}


/***********************************************************************
 *      WSASetServiceA   (ws2_32.@)
 */
int WINAPI WSASetServiceA( WSAQUERYSETA *query, WSAESETSERVICEOP operation, DWORD flags )
{
    FIXME( "(%p %#x %#lx) Stub!\n", query, operation, flags );
    return 0;
}


/***********************************************************************
 *      WSASetServiceW   (ws2_32.@)
 */
int WINAPI WSASetServiceW( WSAQUERYSETW *query, WSAESETSERVICEOP operation, DWORD flags )
{
    FIXME( "(%p %#x %#lx) Stub!\n", query, operation, flags );
    return 0;
}


static int enum_namespace_providers( BOOL unicode, BOOL ex, DWORD *len, void *buffer )
{
    const unsigned int count = ARRAY_SIZE(namespace_providers);
    DWORD struct_size, required, i;
    char *str_ptr;

    if (!num_startup)
    {
        SetLastError( WSANOTINITIALISED );
        return SOCKET_ERROR;
    }
    if (!len)
    {
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    if (unicode)
        struct_size = ex ? sizeof(WSANAMESPACE_INFOEXW) : sizeof(WSANAMESPACE_INFOW);
    else
        struct_size = ex ? sizeof(WSANAMESPACE_INFOEXA) : sizeof(WSANAMESPACE_INFOA);

    required = count * struct_size;
    for (i = 0; i < count; i++)
    {
        if (unicode)
            required += (wcslen( namespace_providers[i].identifier ) + 1) * sizeof(WCHAR);
        else
            required += WideCharToMultiByte( CP_ACP, 0, namespace_providers[i].identifier, -1, NULL, 0, NULL, NULL );
    }

    if (!buffer || *len < required)
    {
        *len = required;
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    str_ptr = (char *)buffer + count * struct_size;
    for (i = 0; i < count; i++)
    {
        const struct namespace_provider *p = &namespace_providers[i];
        if (unicode)
        {
            WSANAMESPACE_INFOW *info = (WSANAMESPACE_INFOW *)((char *)buffer + i * struct_size);
            size_t bytes = (wcslen( p->identifier ) + 1) * sizeof(WCHAR);
            info->NSProviderId = p->provider_id;
            info->dwNameSpace = p->namespace;
            info->fActive = p->active;
            info->dwVersion = p->version;
            info->lpszIdentifier = (WCHAR *)str_ptr;
            memcpy( str_ptr, p->identifier, bytes );
            str_ptr += bytes;
            if (ex)
            {
                WSANAMESPACE_INFOEXW *infoex = (WSANAMESPACE_INFOEXW *)info;
                infoex->ProviderSpecific.cbSize = 0;
                infoex->ProviderSpecific.pBlobData = NULL;
            }
        }
        else
        {
            WSANAMESPACE_INFOA *info = (WSANAMESPACE_INFOA *)((char *)buffer + i * struct_size);
            DWORD bytes = WideCharToMultiByte( CP_ACP, 0, p->identifier, -1, NULL, 0, NULL, NULL );
            info->NSProviderId = p->provider_id;
            info->dwNameSpace = p->namespace;
            info->fActive = p->active;
            info->dwVersion = p->version;
            info->lpszIdentifier = str_ptr;
            WideCharToMultiByte( CP_ACP, 0, p->identifier, -1, str_ptr, bytes, NULL, NULL );
            str_ptr += bytes;
            if (ex)
            {
                WSANAMESPACE_INFOEXA *infoex = (WSANAMESPACE_INFOEXA *)info;
                infoex->ProviderSpecific.cbSize = 0;
                infoex->ProviderSpecific.pBlobData = NULL;
            }
        }
    }

    SetLastError( ERROR_SUCCESS );
    return count;
}

/***********************************************************************
 *      WSAEnumNameSpaceProvidersA   (ws2_32.@)
 */
int WINAPI WSAEnumNameSpaceProvidersA( DWORD *len, WSANAMESPACE_INFOA *buffer )
{
    TRACE( "(%p %p)\n", len, buffer );
    return enum_namespace_providers( FALSE, FALSE, len, buffer );
}


/***********************************************************************
 *      WSAEnumNameSpaceProvidersW   (ws2_32.@)
 */
int WINAPI WSAEnumNameSpaceProvidersW( DWORD *len, WSANAMESPACE_INFOW *buffer )
{
    TRACE( "(%p %p)\n", len, buffer );
    return enum_namespace_providers( TRUE, FALSE, len, buffer );
}


/***********************************************************************
 *      WSAEnumNameSpaceProvidersExA   (ws2_32.@)
 */
int WINAPI WSAEnumNameSpaceProvidersExA( DWORD *len, WSANAMESPACE_INFOEXA *buffer )
{
    TRACE( "(%p %p)\n", len, buffer );
    return enum_namespace_providers( FALSE, TRUE, len, buffer );
}


/***********************************************************************
 *      WSAEnumNameSpaceProvidersExW   (ws2_32.@)
 */
int WINAPI WSAEnumNameSpaceProvidersExW( DWORD *len, WSANAMESPACE_INFOEXW *buffer )
{
    TRACE( "(%p %p)\n", len, buffer );
    return enum_namespace_providers( TRUE, TRUE, len, buffer );
}


/***********************************************************************
 *      WSAProviderConfigChange   (ws2_32.@)
 */
int WINAPI WSAProviderConfigChange( HANDLE *handle, OVERLAPPED *overlapped,
                                    LPWSAOVERLAPPED_COMPLETION_ROUTINE completion )
{
    SOCKET s;

    FIXME( "(%p %p %p) Stub!\n", handle, overlapped, completion );

    if (!handle)
    {
        SetLastError( WSAEFAULT );
        return SOCKET_ERROR;
    }

    if (*handle != NULL) return 0;

    s = WSASocketW( AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED );
    if (s != INVALID_SOCKET)
    {
        *handle = (HANDLE)s;
        return 0;
    }

    return SOCKET_ERROR;
}


/***********************************************************************
 *      WSANSPIoctl   (ws2_32.@)
 */
int WINAPI WSANSPIoctl( HANDLE lookup, DWORD code, void *in_buffer,
                        DWORD in_size, void *out_buffer, DWORD out_size,
                        DWORD *ret_size, WSACOMPLETION *completion )
{
    FIXME( "(%p, %#lx, %p, %#lx, %p, %#lx, %p, %p) Stub!\n", lookup, code,
           in_buffer, in_size, out_buffer, out_size, ret_size, completion );
    SetLastError( WSA_NOT_ENOUGH_MEMORY );
    return -1;
}


/***********************************************************************
 *      WSCEnableNSProvider   (ws2_32.@)
 */
int WINAPI WSCEnableNSProvider( GUID *provider, BOOL enable )
{
    FIXME( "(%s %d) Stub!\n", debugstr_guid(provider), enable );
    return 0;
}


/***********************************************************************
 *      WSCGetApplicationCategory   (ws2_32.@)
 */
int WINAPI WSCGetApplicationCategory( const WCHAR *path, DWORD path_len, const WCHAR *extra,
                                      DWORD extra_len, DWORD *category, int *errcode )
{
    WCHAR path_buf[MAX_PATH], expanded[MAX_PATH];
    size_t copy_len;
    DWORD exp_len;

    TRACE( "(%s %lu %s %lu %p %p)\n",
           debugstr_wn(path, path_len), path_len, debugstr_wn(extra, extra_len), extra_len, category, errcode );

    if (!path || !path_len || !category)
    {
        if (errcode) *errcode = WSAEINVAL;
        return SOCKET_ERROR;
    }

    copy_len = wcsnlen( path, path_len );
    if (!copy_len || copy_len >= ARRAY_SIZE(path_buf))
    {
        if (errcode) *errcode = WSAEINVAL;
        return SOCKET_ERROR;
    }
    memcpy( path_buf, path, copy_len * sizeof(WCHAR) );
    path_buf[copy_len] = 0;

    exp_len = ExpandEnvironmentStringsW( path_buf, expanded, ARRAY_SIZE(expanded) );
    if (!exp_len || exp_len > ARRAY_SIZE(expanded))
    {
        if (errcode) *errcode = WSAEINVAL;
        return SOCKET_ERROR;
    }

    if (errcode) *errcode = WSASERVICE_NOT_FOUND;
    return SOCKET_ERROR;
}


/***********************************************************************
 *      WSCGetProviderInfo   (ws2_32.@)
 */
int WINAPI WSCGetProviderInfo( GUID *provider, WSC_PROVIDER_INFO_TYPE info_type,
                               BYTE *info, size_t *len, DWORD flags, int *errcode )
{
    FIXME( "(%s %#x %p %p %#lx %p) Stub!\n",
           debugstr_guid(provider), info_type, info, len, flags, errcode );

    if (!errcode)
        return -1;

    if (!provider)
    {
        *errcode = WSAEFAULT;
        return -1;
    }

    *errcode = WSANO_RECOVERY;
    return -1;
}


/***********************************************************************
 *      WSCGetProviderPath   (ws2_32.@)
 */
int WINAPI WSCGetProviderPath( GUID *provider, WCHAR *path, int *len, int *errcode )
{
    static const WCHAR mswsock_path[] = L"%SystemRoot%\\system32\\mswsock.dll";
    const int path_len = ARRAY_SIZE(mswsock_path) - 1;

    TRACE( "(%s %p %p %p)\n", debugstr_guid(provider), path, len, errcode );

    if (!provider || !len)
    {
        if (errcode) *errcode = WSAEFAULT;
        return SOCKET_ERROR;
    }

    if (*len <= 0)
    {
        if (errcode) *errcode = WSAEINVAL;
        return SOCKET_ERROR;
    }

    if (!ws_is_supported_provider_guid( provider ))
    {
        if (errcode) *errcode = WSAEINVAL;
        return SOCKET_ERROR;
    }

    if (!path || *len < path_len + 1)
    {
        *len = path_len + 1;
        if (errcode) *errcode = WSAEFAULT;
        return SOCKET_ERROR;
    }

    memcpy( path, mswsock_path, (path_len + 1) * sizeof(WCHAR) );
    *len = path_len;
    return 0;
}


/***********************************************************************
 *      WSCInstallNameSpace   (ws2_32.@)
 */
int WINAPI WSCInstallNameSpace( WCHAR *identifier, WCHAR *path, DWORD namespace,
                                DWORD version, GUID *provider )
{
    FIXME( "(%s %s %#lx %#lx %s) Stub!\n", debugstr_w(identifier), debugstr_w(path),
           namespace, version, debugstr_guid(provider) );
    return 0;
}


/***********************************************************************
 *      WSCUnInstallNameSpace   (ws2_32.@)
 */
int WINAPI WSCUnInstallNameSpace( GUID *provider )
{
    FIXME( "(%s) Stub!\n", debugstr_guid(provider) );
    return NO_ERROR;
}


/***********************************************************************
 *      WSCWriteProviderOrder   (ws2_32.@)
 */
int WINAPI WSCWriteProviderOrder( DWORD *entry, DWORD number )
{
    FIXME( "(%p %#lx) Stub!\n", entry, number );
    return 0;
}


/***********************************************************************
 *      WSCInstallProvider   (ws2_32.@)
 */
int WINAPI WSCInstallProvider( GUID *provider, const WCHAR *path,
                               WSAPROTOCOL_INFOW *protocol_info, DWORD count, int *err )
{
    FIXME( "(%s, %s, %p, %lu, %p): stub !\n", debugstr_guid(provider),
           debugstr_w(path), protocol_info, count, err );
    *err = 0;
    return 0;
}

/***********************************************************************
 *      WSCInstallProvider64_32   (ws2_32.@)
 */
int WINAPI WSCInstallProvider64_32( GUID *provider, const WCHAR *path,
                                    WSAPROTOCOL_INFOW *protocol_info, DWORD count, int *err )
{
    FIXME( "(%s, %s, %p, %lu, %p): stub !\n", debugstr_guid(provider),
           debugstr_w(path), protocol_info, count, err );
    *err = 0;
    return 0;
}


/***********************************************************************
 *      WSCDeinstallProvider   (ws2_32.@)
 */
int WINAPI WSCDeinstallProvider( GUID *provider, int *err )
{
    FIXME( "(%s, %p): stub !\n", debugstr_guid(provider), err );
    *err = 0;
    return 0;
}


/***********************************************************************
 *      WSCSetApplicationCategory   (ws2_32.@)
 */
int WINAPI WSCSetApplicationCategory( const WCHAR *path, DWORD len, const WCHAR *extra, DWORD extralen,
                                      DWORD lspcat, DWORD *prev_lspcat, int *err )
{
    FIXME( "(%s %lu %s %lu %#lx %p) Stub!\n", debugstr_w(path), len, debugstr_w(extra),
           extralen, lspcat, prev_lspcat );
    return 0;
}


/***********************************************************************
 *      WSCEnumProtocols   (ws2_32.@)
 */
int WINAPI WSCEnumProtocols( int *protocols, WSAPROTOCOL_INFOW *info, DWORD *len, int *err )
{
    int ret;

    TRACE( "protocols %p, info %p, len %p, err %p.\n", protocols, info, len, err );

    ret = WSAEnumProtocolsW( protocols, info, len );
    if (ret == SOCKET_ERROR) *err = WSAENOBUFS;
    return ret;
}


/***********************************************************************
 *      SetAddrInfoExW   (ws2_32.@)
 */
int WINAPI SetAddrInfoExW( const WCHAR *name, const WCHAR *servname, SOCKET_ADDRESS *addresses,
                           DWORD address_count, LPBLOB blob, DWORD flags, DWORD namespace,
                           GUID *namespace_id, struct timeval *timeout, OVERLAPPED *overlapped,
                           LPLOOKUPSERVICE_COMPLETION_ROUTINE completion, HANDLE *name_handle )
{
    FIXME( "(%s, %s, %p, %lu, %p, %#lx, %lu, %s, %p, %p, %p, %p): stub\n",
           debugstr_w(name), debugstr_w(servname), addresses, address_count, blob,
           flags, namespace, debugstr_guid(namespace_id), timeout, overlapped,
           completion, name_handle );

    if (!name || !*name || (address_count && !addresses))
    {
        SetLastError( WSAEINVAL );
        return WSAEINVAL;
    }

    if (name_handle) *name_handle = NULL;
    SetLastError( WSAEOPNOTSUPP );
    return WSAEOPNOTSUPP;
}


/***********************************************************************
 *      SetAddrInfoExA   (ws2_32.@)
 */
int WINAPI SetAddrInfoExA( const char *name, const char *servname, SOCKET_ADDRESS *addresses,
                           DWORD address_count, LPBLOB blob, DWORD flags, DWORD namespace,
                           GUID *namespace_id, struct timeval *timeout, OVERLAPPED *overlapped,
                           LPLOOKUPSERVICE_COMPLETION_ROUTINE completion, HANDLE *name_handle )
{
    FIXME( "(%s, %s, %p, %lu, %p, %#lx, %lu, %s, %p, %p, %p, %p): stub\n",
           debugstr_a(name), debugstr_a(servname), addresses, address_count, blob,
           flags, namespace, debugstr_guid(namespace_id), timeout, overlapped,
           completion, name_handle );

    if (!name || !*name || (address_count && !addresses))
    {
        SetLastError( WSAEINVAL );
        return WSAEINVAL;
    }

    if (name_handle) *name_handle = NULL;
    SetLastError( WSAEOPNOTSUPP );
    return WSAEOPNOTSUPP;
}


/***********************************************************************
 *      WSAAdvertiseProvider   (ws2_32.@)
 */
int WINAPI WSAAdvertiseProvider( const GUID *provider_id, const void *routines )
{
    FIXME( "(%s, %p): stub\n", debugstr_guid(provider_id), routines );

    if (!provider_id || !routines)
    {
        WSASetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }

    WSASetLastError( WSAEOPNOTSUPP );
    return SOCKET_ERROR;
}


/***********************************************************************
 *      WSAUnadvertiseProvider   (ws2_32.@)
 */
int WINAPI WSAUnadvertiseProvider( const GUID *provider_id )
{
    FIXME( "(%s): stub\n", debugstr_guid(provider_id) );

    if (!provider_id)
    {
        WSASetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }

    WSASetLastError( WSAEINVAL );
    return SOCKET_ERROR;
}


/***********************************************************************
 *      WSAProviderCompleteAsyncCall   (ws2_32.@)
 */
int WINAPI WSAProviderCompleteAsyncCall( HANDLE async_call, int ret_code )
{
    FIXME( "(%p, %d): stub\n", async_call, ret_code );

    if (!async_call)
    {
        WSASetLastError( WSAEINVAL );
        return SOCKET_ERROR;
    }

    WSASetLastError( WSAEINVAL );
    return SOCKET_ERROR;
}


/***********************************************************************
 *      WPUGetProviderPathEx   (ws2_32.@)
 */
int WINAPI WPUGetProviderPathEx( GUID *provider, WCHAR *path, int *len, DWORD flags, int *errcode )
{
    TRACE( "(%s, %p, %p, %#lx, %p)\n", debugstr_guid(provider), path, len, flags, errcode );
    return WSCGetProviderPath( provider, path, len, errcode );
}


/***********************************************************************
 *      WSCUpdateProvider   (ws2_32.@)
 */
int WINAPI WSCUpdateProvider( GUID *provider, const WCHAR *path,
                              const LPWSAPROTOCOL_INFOW info, DWORD count, int *err )
{
    FIXME( "(%s, %s, %p, %lu, %p): stub\n", debugstr_guid(provider), debugstr_w(path),
           info, count, err );

    if (!provider || !path || !info)
    {
        if (err) *err = WSAEFAULT;
        return SOCKET_ERROR;
    }

    if (err) *err = 0;
    return 0;
}


/***********************************************************************
 *      WSCUpdateProviderEx   (ws2_32.@)
 */
int WINAPI WSCUpdateProviderEx( GUID *provider, const WCHAR *path,
                                const LPWSAPROTOCOL_INFOW info, DWORD count, int *err, DWORD flags )
{
    TRACE( "(%s, %s, %p, %lu, %p, %#lx)\n", debugstr_guid(provider), debugstr_w(path),
           info, count, err, flags );
    return WSCUpdateProvider( provider, path, info, count, err );
}


/***********************************************************************
 *      WSCWriteNameSpaceOrder   (ws2_32.@)
 */
int WINAPI WSCWriteNameSpaceOrder( GUID *provider, DWORD count )
{
    FIXME( "(%p, %lu): stub\n", provider, count );

    if (!provider && count)
        return WSAEFAULT;

    return ERROR_SUCCESS;
}


/***********************************************************************
 *      WSCWriteProviderOrderEx   (ws2_32.@)
 */
int WINAPI WSCWriteProviderOrderEx( DWORD *entry, DWORD number, DWORD flags )
{
    TRACE( "(%p, %lu, %#lx)\n", entry, number, flags );
    return WSCWriteProviderOrder( entry, number );
}


/***********************************************************************
 *      WSCDeinstallProviderEx   (ws2_32.@)
 */
int WINAPI WSCDeinstallProviderEx( GUID *provider, int *err, DWORD flags )
{
    TRACE( "(%s, %p, %#lx)\n", debugstr_guid(provider), err, flags );
    return WSCDeinstallProvider( provider, err );
}


/***********************************************************************
 *      WSCInstallProviderEx   (ws2_32.@)
 */
int WINAPI WSCInstallProviderEx( GUID *provider, const WCHAR *path,
                                 WSAPROTOCOL_INFOW *protocol_info, DWORD count,
                                 int *err, DWORD flags, void *reserved )
{
    TRACE( "(%s, %s, %p, %lu, %p, %#lx, %p)\n", debugstr_guid(provider),
           debugstr_w(path), protocol_info, count, err, flags, reserved );
    return WSCInstallProvider( provider, path, protocol_info, count, err );
}


/***********************************************************************
 *      WSCInstallProviderAndChains64_32   (ws2_32.@)
 */
int WINAPI WSCInstallProviderAndChains64_32( GUID *provider, const WCHAR *path,
                                             const WCHAR *path32, const WCHAR *lpszUniqueId,
                                             WSAPROTOCOL_INFOW *protocol_info, DWORD count,
                                             DWORD *catalog_entry_id, int *err )
{
    FIXME( "(%s, %s, %s, %s, %p, %lu, %p, %p): stub\n", debugstr_guid(provider),
           debugstr_w(path), debugstr_w(path32), debugstr_w(lpszUniqueId),
           protocol_info, count, catalog_entry_id, err );
    if (err) *err = 0;
    return 0;
}


/***********************************************************************
 *      WSCInstallNameSpaceEx   (ws2_32.@)
 */
int WINAPI WSCInstallNameSpaceEx( WCHAR *identifier, WCHAR *path, DWORD namespace,
                                  DWORD version, GUID *provider, BLOB *provider_specific )
{
    FIXME( "(%s, %s, %#lx, %#lx, %s, %p): stub\n", debugstr_w(identifier),
           debugstr_w(path), namespace, version, debugstr_guid(provider), provider_specific );
    return 0;
}


/***********************************************************************
 *      WSCInstallNameSpaceEx2   (ws2_32.@)
 */
int WINAPI WSCInstallNameSpaceEx2( WCHAR *identifier, WCHAR *path, DWORD namespace,
                                   DWORD version, GUID *provider, BLOB *provider_specific, DWORD flags )
{
    TRACE( "(%s, %s, %#lx, %#lx, %s, %p, %#lx)\n", debugstr_w(identifier),
           debugstr_w(path), namespace, version, debugstr_guid(provider), provider_specific, flags );
    return WSCInstallNameSpaceEx( identifier, path, namespace, version, provider, provider_specific );
}


/***********************************************************************
 *      WSCUnInstallNameSpaceEx2   (ws2_32.@)
 */
int WINAPI WSCUnInstallNameSpaceEx2( GUID *provider, DWORD flags )
{
    TRACE( "(%s, %#lx)\n", debugstr_guid(provider), flags );
    return WSCUnInstallNameSpace( provider );
}


/***********************************************************************
 *      WSCSetProviderInfo   (ws2_32.@)
 */
int WINAPI WSCSetProviderInfo( GUID *provider, WSC_PROVIDER_INFO_TYPE info_type,
                               BYTE *info, size_t len, DWORD flags, int *errcode )
{
    FIXME( "(%s, %#x, %p, %Iu, %#lx, %p): stub\n",
           debugstr_guid(provider), info_type, info, len, flags, errcode );

    if (!provider || !info)
    {
        if (errcode) *errcode = WSAEFAULT;
        return SOCKET_ERROR;
    }

    if (errcode) *errcode = 0;
    return 0;
}


/***********************************************************************
 *      WSCGetApplicationCategoryEx   (ws2_32.@)
 */
int WINAPI WSCGetApplicationCategoryEx( const WCHAR *path, DWORD path_len, const WCHAR *extra,
                                        DWORD extra_len, DWORD *category, int *err, DWORD flags )
{
    TRACE( "(%s, %lu, %s, %lu, %p, %p, %#lx)\n", debugstr_w(path), path_len,
           debugstr_w(extra), extra_len, category, err, flags );
    return WSCGetApplicationCategory( path, path_len, extra, extra_len, category, err );
}


/***********************************************************************
 *      WSCSetApplicationCategoryEx   (ws2_32.@)
 */
int WINAPI WSCSetApplicationCategoryEx( const WCHAR *path, DWORD len, const WCHAR *extra,
                                        DWORD extralen, DWORD lspcat, DWORD *prev_lspcat,
                                        int *err, DWORD flags )
{
    TRACE( "(%s, %lu, %s, %lu, %#lx, %p, %p, %#lx)\n", debugstr_w(path), len,
           debugstr_w(extra), extralen, lspcat, prev_lspcat, err, flags );
    return WSCSetApplicationCategory( path, len, extra, extralen, lspcat, prev_lspcat, err );
}


/***********************************************************************
 *      WSCEnumProtocolsEx   (ws2_32.@)
 */
int WINAPI WSCEnumProtocolsEx( int *protocols, WSAPROTOCOL_INFOW *info, DWORD *len,
                               int *err, DWORD flags )
{
    TRACE( "(%p, %p, %p, %p, %#lx)\n", protocols, info, len, err, flags );
    return WSCEnumProtocols( protocols, info, len, err );
}


/***********************************************************************
 *      WSCEnumProtocols32   (ws2_32.@)
 */
int WINAPI WSCEnumProtocols32( int *protocols, WSAPROTOCOL_INFOW *info, DWORD *len, int *err )
{
    return WSCEnumProtocols( protocols, info, len, err );
}


/***********************************************************************
 *      WSCEnumNameSpaceProviders32   (ws2_32.@)
 */
int WINAPI WSCEnumNameSpaceProviders32( DWORD *len, WSANAMESPACE_INFOW *buffer )
{
    return WSAEnumNameSpaceProvidersW( len, buffer );
}


/***********************************************************************
 *      WSCEnumNameSpaceProvidersEx32   (ws2_32.@)
 */
int WINAPI WSCEnumNameSpaceProvidersEx32( DWORD *len, WSANAMESPACE_INFOEXW *buffer )
{
    return WSAEnumNameSpaceProvidersExW( len, buffer );
}


/***********************************************************************
 *      WSCDeinstallProvider32   (ws2_32.@)
 */
int WINAPI WSCDeinstallProvider32( GUID *provider, int *err )
{
    return WSCDeinstallProvider( provider, err );
}


/***********************************************************************
 *      WSCEnableNSProvider32   (ws2_32.@)
 */
int WINAPI WSCEnableNSProvider32( GUID *provider, BOOL enable )
{
    return WSCEnableNSProvider( provider, enable );
}


/***********************************************************************
 *      WSCGetProviderInfo32   (ws2_32.@)
 */
int WINAPI WSCGetProviderInfo32( GUID *provider, WSC_PROVIDER_INFO_TYPE info_type,
                                 BYTE *info, size_t *len, DWORD flags, int *errcode )
{
    return WSCGetProviderInfo( provider, info_type, info, len, flags, errcode );
}


/***********************************************************************
 *      WSCGetProviderPath32   (ws2_32.@)
 */
int WINAPI WSCGetProviderPath32( GUID *provider, WCHAR *path, int *len, int *errcode )
{
    return WSCGetProviderPath( provider, path, len, errcode );
}


/***********************************************************************
 *      WSCInstallNameSpace32   (ws2_32.@)
 */
int WINAPI WSCInstallNameSpace32( WCHAR *identifier, WCHAR *path, DWORD namespace,
                                  DWORD version, GUID *provider )
{
    return WSCInstallNameSpace( identifier, path, namespace, version, provider );
}


/***********************************************************************
 *      WSCInstallNameSpaceEx32   (ws2_32.@)
 */
int WINAPI WSCInstallNameSpaceEx32( WCHAR *identifier, WCHAR *path, DWORD namespace,
                                    DWORD version, GUID *provider, BLOB *provider_specific )
{
    return WSCInstallNameSpaceEx( identifier, path, namespace, version, provider, provider_specific );
}


/***********************************************************************
 *      WSCSetProviderInfo32   (ws2_32.@)
 */
int WINAPI WSCSetProviderInfo32( GUID *provider, WSC_PROVIDER_INFO_TYPE info_type,
                                 BYTE *info, size_t len, DWORD flags, int *errcode )
{
    return WSCSetProviderInfo( provider, info_type, info, len, flags, errcode );
}


/***********************************************************************
 *      WSCUnInstallNameSpace32   (ws2_32.@)
 */
int WINAPI WSCUnInstallNameSpace32( GUID *provider )
{
    return WSCUnInstallNameSpace( provider );
}


/***********************************************************************
 *      WSCUpdateProvider32   (ws2_32.@)
 */
int WINAPI WSCUpdateProvider32( GUID *provider, const WCHAR *path,
                                const LPWSAPROTOCOL_INFOW info, DWORD count, int *err )
{
    return WSCUpdateProvider( provider, path, info, count, err );
}


/***********************************************************************
 *      WSCWriteNameSpaceOrder32   (ws2_32.@)
 */
int WINAPI WSCWriteNameSpaceOrder32( GUID *provider, DWORD count )
{
    return WSCWriteNameSpaceOrder( provider, count );
}


/***********************************************************************
 *      WSCWriteProviderOrder32   (ws2_32.@)
 */
int WINAPI WSCWriteProviderOrder32( DWORD *entry, DWORD number )
{
    return WSCWriteProviderOrder( entry, number );
}
