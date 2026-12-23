/*
 * DNS support
 *
 * Copyright (C) 2006 Hans Leidekker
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
#include <time.h>

#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winerror.h"
#include "winnls.h"
#include "nb30.h"
#include "ws2def.h"
#include "ws2ipdef.h"
#include "in6addr.h"
#include "inaddr.h"
#include "ip2string.h"
#include "windns.h"

#include "wine/debug.h"
#include "dnsapi.h"

WINE_DEFAULT_DEBUG_CHANNEL(dnsapi);

#define DEFAULT_TTL_NETBIOS 1200
#define DEFAULT_TTL_HOSTS   557890   /* resets when hosts file changes */

static CRITICAL_SECTION cache_cs;
static CRITICAL_SECTION_DEBUG cache_debug =
{
    0, 0, &cache_cs, { &cache_debug.ProcessLocksList, &cache_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": cache_cs") }
};
static CRITICAL_SECTION cache_cs = { &cache_debug, -1, 0, 0, 0, 0 };

enum service
{
    SERVICE_HOSTS,
    SERVICE_DNS,
    SERVICE_NETBIOS,
};

static struct cache_entry
{
    enum service  service;
    WORD          type;     /* query type */
    const char   *name;     /* query name, owned by first record */
    __time64_t    updated;  /* last update */
    __time64_t    ttl;      /* minimum of all records */
    DNS_RECORDA  *result;   /* result list */
} *cache_entries;

static unsigned int cache_entries_count;
static unsigned int cache_entries_allocated;
static __time64_t   cache_updated;

static int __cdecl cmp_cache_entry( const void *a, const void *b )
{
    const struct cache_entry *entry = a, *entry2 = b;

    if (entry->service > entry2->service) return 1;
    if (entry->service < entry2->service) return -1;
    if (entry->type > entry2->type) return 1;
    if (entry->type < entry2->type) return -1;
    return stricmp( entry->name, entry2->name );
}

/* cache lock must be held */
static unsigned int find_cache_slot( enum service service, WORD type, const char *name, BOOL *found )
{
    struct cache_entry key;
    unsigned int lo = 0, hi = cache_entries_count;

    key.service = service;
    key.type    = type;
    key.name    = name;

    while (lo < hi)
    {
        unsigned int mid = lo + (hi - lo) / 2;
        int cmp = cmp_cache_entry( &cache_entries[mid], &key );
        if (cmp < 0) lo = mid + 1;
        else if (cmp > 0) hi = mid;
        else
        {
            if (found) *found = TRUE;
            return mid;
        }
    }
    if (found) *found = FALSE;
    return lo;
}

/* cache lock must be held */
static struct cache_entry *find_cache_entry( enum service service, WORD type, const char *name )
{
    BOOL found;
    unsigned int idx = find_cache_slot( service, type, name, &found );
    return found ? &cache_entries[idx] : NULL;
}

/* cache lock must be held */
static DNS_STATUS insert_cache_entry( unsigned int idx, const struct cache_entry *entry )
{
    if (cache_entries_count >= cache_entries_allocated)
    {
        struct cache_entry *tmp;
        size_t count = cache_entries_allocated ? cache_entries_allocated * 2 : 64;

        if (!(tmp = realloc( cache_entries, count * sizeof(*tmp) ))) return ERROR_NOT_ENOUGH_MEMORY;
        cache_entries_allocated = count;
        cache_entries = tmp;
    }

    if (idx < cache_entries_count)
        memmove( &cache_entries[idx + 1], &cache_entries[idx],
                 (cache_entries_count - idx) * sizeof(*cache_entries) );
    cache_entries[idx] = *entry;
    cache_entries_count++;
    return ERROR_SUCCESS;
}

static void purge_cache_entries( void )
{
    unsigned int i, dst = 0;
    __time64_t now = _time64( NULL );

    EnterCriticalSection( &cache_cs );

    for (i = 0; i < cache_entries_count; i++)
    {
        struct cache_entry *entry = &cache_entries[i];

        if (now - entry->updated > entry->ttl)
        {
            TRACE( "entry for %s type %#x expired\n", debugstr_a(entry->name), entry->type );
            DnsFree( entry->result, DnsFreeRecordList );
        }
        else
        {
            if (dst != i) cache_entries[dst] = *entry;
            dst++;
        }
    }
    cache_entries_count = dst;

    LeaveCriticalSection( &cache_cs );
}

void destroy_cache( void )
{
    unsigned int i;

    EnterCriticalSection( &cache_cs );

    for (i = 0; i < cache_entries_count; i++) DnsFree( cache_entries[i].result, DnsFreeRecordList );
    cache_entries_count = cache_entries_allocated = 0;
    free( cache_entries );
    cache_entries = NULL;

    LeaveCriticalSection( &cache_cs );
}

static DWORD get_minimum_ttl( const DNS_RECORDA *result )
{
    DWORD ttl = ~0u;
    const DNS_RECORDA *cursor = result;
    while (cursor)
    {
        ttl = min( ttl, cursor->dwTtl );
        cursor = cursor->pNext;
    }
    return ttl;
}

static void cache_result( enum service service, const char *name, WORD type, const DNS_RECORDA *result )
{
    struct cache_entry *entry, new;
    DNS_RECORDA *set;
    DWORD ttl = get_minimum_ttl( result );
    __time64_t now = _time64( NULL );
    unsigned int idx;
    BOOL found;

    if (!(set = (DNS_RECORDA *)DnsRecordSetCopyEx( (DNS_RECORD *)result, DnsCharSetUtf8, DnsCharSetUtf8 ))) return;

    EnterCriticalSection( &cache_cs );

    idx = find_cache_slot( service, type, name, &found );
    if (found)
    {
        entry = &cache_entries[idx];
        DnsFree( entry->result, DnsFreeRecordList );
        entry->name    = set->pName;
        entry->updated = now;
        entry->ttl     = ttl;
        entry->result  = set;
        if (stricmp( set->pName, name ))
        {
            new = *entry;
            if (idx + 1 < cache_entries_count)
                memmove( &cache_entries[idx], &cache_entries[idx + 1],
                         (cache_entries_count - idx - 1) * sizeof(*cache_entries) );
            cache_entries_count--;
            idx = find_cache_slot( service, type, set->pName, NULL );
            if (idx < cache_entries_count)
                memmove( &cache_entries[idx + 1], &cache_entries[idx],
                         (cache_entries_count - idx) * sizeof(*cache_entries) );
            cache_entries[idx] = new;
            cache_entries_count++;
            entry = &cache_entries[idx];
        }
        TRACE( "updated entry for %s type %#x ttl %I64u\n", debugstr_a(entry->name), entry->type, entry->ttl );
        goto done;
    }

    new.service = service;
    new.type    = type;
    new.name    = set->pName;
    new.updated = now;
    new.ttl     = ttl;
    new.result  = set;

    if (stricmp( set->pName, name ))
        idx = find_cache_slot( service, type, set->pName, NULL );

    if (insert_cache_entry( idx, &new )) DnsFree( new.result, DnsFreeRecordList );
    else TRACE( "added entry for %s type %#x ttl %I64u\n", debugstr_a(new.name), new.type, new.ttl );

done:
    LeaveCriticalSection( &cache_cs );
    if (now - cache_updated > 60) purge_cache_entries();
    cache_updated = now;
}

static void update_ttl( DNS_RECORDA *result, DWORD delta )
{
    DNS_RECORDA *cursor = result;
    while (cursor)
    {
        cursor->dwTtl -= delta;
        cursor = cursor->pNext;
    }
}

static DNS_STATUS find_cache_result( enum service service, const char *name, WORD type, DNS_RECORDA **result )
{
    struct cache_entry *entry;

    EnterCriticalSection( &cache_cs );

    if ((entry = find_cache_entry( service, type, name )))
    {
        __time64_t delta = _time64( NULL ) - entry->updated;
        DNS_RECORDA *set;

        if (delta > entry->ttl)
            TRACE( "entry for %s type %#x expired\n", debugstr_a(entry->name), entry->type );
        else
        {
            if (!(set = (DNS_RECORDA *)DnsRecordSetCopyEx( (DNS_RECORD *)entry->result, DnsCharSetUtf8, DnsCharSetUtf8 )))
            {
                LeaveCriticalSection( &cache_cs );
                return ERROR_NOT_ENOUGH_MEMORY;
            }

            entry->ttl -= delta;
            update_ttl( set, delta );

            TRACE( "returning entry for %s type %#x ttl %I64u\n", debugstr_a(entry->name), entry->type, entry->ttl );
            *result = set;

            LeaveCriticalSection( &cache_cs );
            return ERROR_SUCCESS;
        }
    }
    else TRACE( "no entry for %s type %#x\n", debugstr_a(name), type );

    LeaveCriticalSection( &cache_cs );
    return DNS_ERROR_RECORD_DOES_NOT_EXIST;
}

BOOL get_cache_data_table( DNS_CACHE_ENTRY **ret_table )
{
    unsigned int i;
    DNS_CACHE_ENTRY *entry, *table;
    int len, strings_len = 0;
    WCHAR *ptr;

    if (!ret_table) return FALSE;

    EnterCriticalSection( &cache_cs );

    if (!cache_entries)
    {
        LeaveCriticalSection( &cache_cs );
        return FALSE;
    }

    for (i = 0; i < cache_entries_count; i++)
    {
        strings_len += MultiByteToWideChar( CP_UTF8, 0, cache_entries[i].name, -1, NULL, 0 );
    }

    if (!(entry = table = malloc( cache_entries_count * sizeof(*entry) + strings_len * sizeof(WCHAR) )))
    {
        LeaveCriticalSection( &cache_cs );
        return FALSE;
    }
    ptr = (WCHAR *)&entry[cache_entries_count];

    for (i = 0; i < cache_entries_count; i++)
    {
        if (i == cache_entries_count - 1) entry->Next = NULL;
        else entry->Next = entry + 1;

        len = MultiByteToWideChar( CP_UTF8, 0, cache_entries[i].name, -1, ptr, strings_len );
        entry->Name       = ptr;
        entry->Type       = cache_entries[i].type;
        entry->DataLength = 0;
        entry->Flags      = 0;

        strings_len -= len;
        ptr += len;
        entry++;
    }

    *ret_table = table;
    LeaveCriticalSection( &cache_cs );
    return TRUE;
}

static DNS_RECORDA *alloc_record( const char *name )
{
    DNS_RECORDA *rec;

    if (!(rec = calloc( 1, sizeof(*rec) ))) return NULL;
    if (!(rec->pName = strdup( name )))
    {
        free( rec );
        return NULL;
    }
    return rec;
}

static DNS_STATUS do_query_netbios( const char *name, DNS_RECORDA **result )
{
    NCB ncb;
    UCHAR ret;
    DNS_RRSET rrset;
    FIND_NAME_BUFFER *buffer;
    FIND_NAME_HEADER *header;
    DNS_RECORDA *record = NULL;
    unsigned int i, len;
    DNS_STATUS status = ERROR_INVALID_NAME;

    len = strlen( name );
    if (len >= NCBNAMSZ) return DNS_ERROR_RCODE_NAME_ERROR;

    DNS_RRSET_INIT( rrset );

    memset( &ncb, 0, sizeof(ncb) );
    ncb.ncb_command = NCBFINDNAME;

    memset( ncb.ncb_callname, ' ', sizeof(ncb.ncb_callname) );
    memcpy( ncb.ncb_callname, name, len );
    ncb.ncb_callname[NCBNAMSZ - 1] = '\0';

    ret = Netbios( &ncb );
    if (ret != NRC_GOODRET) return ERROR_INVALID_NAME;

    header = (FIND_NAME_HEADER *)ncb.ncb_buffer;
    buffer = (FIND_NAME_BUFFER *)((char *)header + sizeof(FIND_NAME_HEADER));

    for (i = 0; i < header->node_count; i++)
    {
        if (!(record = alloc_record( name )))
        {
            status = ERROR_NOT_ENOUGH_MEMORY;
            goto exit;
        }
        record->wType            = DNS_TYPE_A;
        record->Flags.S.Section  = DnsSectionAnswer;
        record->Flags.S.CharSet  = DnsCharSetUtf8;
        record->dwTtl            = DEFAULT_TTL_NETBIOS;
        /* FIXME: network byte order? */
        record->Data.A.IpAddress = *(DWORD *)((char *)buffer[i].destination_addr + 2);

        DNS_RRSET_ADD( rrset, (DNS_RECORD *)record );
    }
    status = ERROR_SUCCESS;

exit:
    DNS_RRSET_TERMINATE( rrset );

    if (status != ERROR_SUCCESS)
        DnsRecordListFree( rrset.pFirstRR, DnsFreeRecordList );
    else
        *result = (DNS_RECORDA *)rrset.pFirstRR;

    return status;
}

static char *read_etc_hosts( DWORD *ret_size )
{
    HANDLE file;
    DWORD size;
    char *data;

    file = CreateFileW( L"\\\\?\\unix/etc/hosts", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL );
    if (file == INVALID_HANDLE_VALUE)
    {
        ERR( "failed to open /etc/hosts: %lu\n", GetLastError() );
        return NULL;
    }

    size = GetFileSize( file, NULL );
    if (!(data = malloc( size + 1 )) || !ReadFile( file, data, size, ret_size, NULL ))
    {
        WARN( "failed to read file: %lu\n", GetLastError() );
        free( data );
        data = NULL;
    }
    else data[size] = 0;
    CloseHandle( file );
    return data;
}

static struct host_entry
{
    IP4_ADDRESS *ip4;
    IP6_ADDRESS *ip6;
    char        *name;
    char        *aliases;
} **host_entries;

static size_t host_entries_count;
static size_t host_entries_allocated;

struct host_name_ref
{
    const char *key;
    const struct host_entry *entry;
    unsigned int hash;
    BOOL is_alias;
    int next;
};

static struct host_name_ref *host_name_refs;
static int *host_name_buckets;
static size_t host_name_bucket_mask;
static LONG host_entries_loaded;

static unsigned int hash_str_ci( const char *s )
{
    unsigned int hash = 2166136261u;

    while (*s)
    {
        unsigned char c = (unsigned char)*s++;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        hash ^= c;
        hash *= 16777619u;
    }
    return hash;
}

static struct host_entry *create_host_entry( const IP4_ADDRESS *ip4, const IP6_ADDRESS *ip6, const char *name,
                                             size_t len_name, const char *aliases, size_t len_aliases )
{
    struct host_entry *ret;
    size_t size = sizeof(*ret) + len_name + 1 + len_aliases + 1;
    char *ptr;

    if (ip4) size += sizeof(*ip4);
    else if (ip6) size += sizeof(*ip6);

    if (!(ret = calloc( 1, size ))) return NULL;
    ptr = (char *)(ret + 1);

    if (ip4)
    {
        ret->ip4 = (IP4_ADDRESS *)ptr;
        *ret->ip4 = *ip4;
        ptr += sizeof(*ip4);
    }
    else if (ip6)
    {
        ret->ip6 = (IP6_ADDRESS *)ptr;
        *ret->ip6 = *ip6;
        ptr += sizeof(*ip6);
    }

    ret->name = ptr;
    memcpy( ret->name, name, len_name );
    ret->name[len_name] = 0;

    if (aliases)
    {
        ret->aliases = ptr + len_name + 1;
        memcpy( ret->aliases, aliases, len_aliases );
        ret->aliases[len_aliases] = 0;
    }
    return ret;
}

/* returns "end" if there was no space */
static char *next_space( const char *p, const char *end )
{
    while (p < end && !isspace( *p )) p++;
    return (char *)p;
}

/* returns "end" if there was no non-space */
static char *next_non_space( const char *p, const char *end )
{
    while (p < end && isspace( *p )) p++;
    return (char *)p;
}

static struct host_entry *get_next_host_entry( const char **cursor, const char *end )
{
    const char *p = *cursor;

    while (p < end)
    {
        const char *q, *line_end, *next_line, *addr, *name;
        char alias_buf[256];
        char *str = NULL, *aliases = NULL;
        size_t len, len_name, len_aliases = 0;
        struct host_entry *entry;
        struct in_addr in4;
        struct in6_addr in6;
        IP4_ADDRESS *ip4 = NULL;
        IP6_ADDRESS *ip6 = NULL;

        for (line_end = p; line_end < end && *line_end != '\n' && *line_end != '#'; line_end++) ;
        TRACE( "parsing line %s\n", debugstr_an(p, line_end - p) );

        for (next_line = line_end; next_line < end && *next_line != '\n'; next_line++) ;
        if (next_line < end) next_line++; /* skip over newline */

        if ((p = next_non_space( p, line_end )) == line_end) { p = next_line; continue; }

        /* parse address */
        addr = p;
        if ((p = next_space( p, line_end )) == line_end) { p = next_line; continue; }

        if (!RtlIpv4StringToAddressA( addr, TRUE, &q, &in4 ) && q == p) ip4 = (IP4_ADDRESS *)&in4;
        else if (!RtlIpv6StringToAddressA( addr, &q, &in6 ) && q == p) ip6 = (IP6_ADDRESS *)&in6;
        else
        {
            WARN( "can't parse address %s, skipping this line\n", debugstr_an(addr, p - addr) );
            p = next_line;
            continue;
        }

        if ((p = next_non_space( p, line_end )) == line_end) { p = next_line; continue; }

        /* parse name */
        name = p;
        p = next_space( p, line_end );
        len_name = p - name;

        /* parse aliases */
        while ((p = next_non_space( p, line_end )) < line_end)
        {
            if (!aliases)
            {
                size_t avail = line_end - p + 1;
                aliases = (avail <= sizeof(alias_buf)) ? alias_buf : malloc( avail );
                if (!aliases) break;
                str = aliases;
            }
            q = next_space( p, line_end );
            len = q - p;
            memcpy( str, p, len );
            str[len++] = 0;

            len_aliases += len;
            str += len;
            p = q;
        }

        entry = create_host_entry( ip4, ip6, name, len_name, aliases, len_aliases );
        if (aliases != alias_buf) free( aliases );
        if (!entry) return NULL;

        *cursor = next_line;
        return entry;
    }
    return NULL;
}

static DNS_STATUS append_host_entry( struct host_entry *entry )
{
    if (host_entries_count >= host_entries_allocated)
    {
        struct host_entry **tmp;
        size_t count = host_entries_allocated ? host_entries_allocated * 2 : 8;

        if (!(tmp = realloc( host_entries, count * sizeof(*tmp) ))) return ERROR_NOT_ENOUGH_MEMORY;
        host_entries_allocated = count;
        host_entries = tmp;
    }

    host_entries[host_entries_count++] = entry;
    return ERROR_SUCCESS;
}

static DNS_STATUS build_host_name_index( void )
{
    size_t i, total = 0, bucket_count = 16;
    struct host_name_ref *refs;
    int *buckets, *tails;
    int ref_idx = 0;

    if (!host_entries_count) return ERROR_SUCCESS;

    for (i = 0; i < host_entries_count; i++)
    {
        const char *ptr;
        total++;
        for (ptr = host_entries[i]->aliases; ptr && *ptr; ptr += strlen( ptr ) + 1)
            total++;
    }

    while (bucket_count < total * 2) bucket_count <<= 1;

    refs = malloc( total * sizeof(*refs) );
    buckets = malloc( bucket_count * sizeof(*buckets) );
    tails = malloc( bucket_count * sizeof(*tails) );
    if (!refs || !buckets || !tails)
    {
        free( refs );
        free( buckets );
        free( tails );
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    for (i = 0; i < bucket_count; i++)
    {
        buckets[i] = -1;
        tails[i] = -1;
    }

    for (i = 0; i < host_entries_count; i++)
    {
        const struct host_entry *entry = host_entries[i];
        const char *ptr;
        unsigned int h;
        size_t b;

        for (ptr = entry->aliases; ptr && *ptr; ptr += strlen( ptr ) + 1)
        {
            h = hash_str_ci( ptr );
            b = h & (bucket_count - 1);
            refs[ref_idx].key      = ptr;
            refs[ref_idx].entry    = entry;
            refs[ref_idx].hash     = h;
            refs[ref_idx].is_alias = TRUE;
            refs[ref_idx].next     = -1;
            if (tails[b] == -1) buckets[b] = ref_idx;
            else refs[tails[b]].next = ref_idx;
            tails[b] = ref_idx++;
        }

        h = hash_str_ci( entry->name );
        b = h & (bucket_count - 1);
        refs[ref_idx].key      = entry->name;
        refs[ref_idx].entry    = entry;
        refs[ref_idx].hash     = h;
        refs[ref_idx].is_alias = FALSE;
        refs[ref_idx].next     = -1;
        if (tails[b] == -1) buckets[b] = ref_idx;
        else refs[tails[b]].next = ref_idx;
        tails[b] = ref_idx++;
    }

    free( tails );
    host_name_refs = refs;
    host_name_buckets = buckets;
    host_name_bucket_mask = bucket_count - 1;
    return ERROR_SUCCESS;
}

void free_host_entries( void )
{
    unsigned int i;
    for (i = 0; i < host_entries_count; i++) free( host_entries[i] );
    host_entries_count = host_entries_allocated = 0;
    free( host_entries );
    host_entries = NULL;
    free( host_name_refs );
    host_name_refs = NULL;
    free( host_name_buckets );
    host_name_buckets = NULL;
    host_name_bucket_mask = 0;
    host_entries_loaded = 0;
}

static DNS_STATUS parse_etc_hosts( void )
{
    DNS_STATUS status = ERROR_SUCCESS;
    const char *cursor;
    char *data;
    struct host_entry *entry;
    DWORD size;

    if (InterlockedCompareExchange( &host_entries_loaded, 0, 0 )) return ERROR_SUCCESS;

    EnterCriticalSection( &cache_cs );

    if (host_entries_loaded)
    {
        LeaveCriticalSection( &cache_cs );
        return ERROR_SUCCESS;
    }

    if (!(cursor = data = read_etc_hosts( &size )))
    {
        LeaveCriticalSection( &cache_cs );
        return DNS_ERROR_DATAFILE_OPEN_FAILURE;
    }

    while ((entry = get_next_host_entry( &cursor, data + size )))
    {
        if ((status = append_host_entry( entry )))
        {
            free( entry );
            free_host_entries();
            break;
        }
    }

    free( data );
    if (!status && (status = build_host_name_index()))
        free_host_entries();

    if (!status) InterlockedExchange( &host_entries_loaded, 1 );
    LeaveCriticalSection( &cache_cs );
    return status;
}

static BOOL hosts_has_name( const char *name )
{
    unsigned int hash;
    int idx;

    if (parse_etc_hosts() || !host_name_buckets) return FALSE;

    hash = hash_str_ci( name );
    for (idx = host_name_buckets[hash & host_name_bucket_mask]; idx != -1; idx = host_name_refs[idx].next)
    {
        if (host_name_refs[idx].hash == hash && !stricmp( host_name_refs[idx].key, name ))
            return TRUE;
    }
    return FALSE;
}

static DNS_RECORDA *create_a_record( const char *name, const IP4_ADDRESS *ip4  )
{
    DNS_RECORDA *rec;

    if (!(rec = alloc_record( name ))) return NULL;
    rec->wType            = DNS_TYPE_A;
    rec->wDataLength      = sizeof(rec->Data.A);
    rec->Flags.S.Section  = DnsSectionAnswer;
    rec->Flags.S.CharSet  = DnsCharSetUtf8;
    rec->Flags.S.Reserved = 0x20;
    rec->dwTtl            = DEFAULT_TTL_HOSTS;
    rec->Data.A.IpAddress = *ip4;
    return rec;
}

static DNS_RECORDA *create_aaaa_record( const char *name, const IP6_ADDRESS *ip6 )
{
    DNS_RECORDA *rec;

    if (!(rec = alloc_record( name ))) return NULL;
    rec->wType                = DNS_TYPE_AAAA;
    rec->wDataLength          = sizeof(rec->Data.AAAA);
    rec->Flags.S.Section      = DnsSectionAnswer;
    rec->Flags.S.CharSet      = DnsCharSetUtf8;
    rec->Flags.S.Reserved     = 0x20;
    rec->dwTtl                = DEFAULT_TTL_HOSTS;
    rec->Data.AAAA.Ip6Address = *ip6;
    return rec;
}

static DNS_RECORDA *create_cname_record( const char *name, const char *cname )
{
    DNS_RECORDA *rec;

    if (!(rec = alloc_record( name ))) return NULL;
    rec->wType            = DNS_TYPE_CNAME;
    rec->wDataLength      = sizeof(rec->Data.CNAME);
    rec->Flags.S.Section  = DnsSectionAnswer;
    rec->Flags.S.CharSet  = DnsCharSetUtf8;
    rec->Flags.S.Reserved = 0x30;
    rec->dwTtl            = DEFAULT_TTL_HOSTS;
    if (!(rec->Data.CNAME.pNameHost = strdup( cname )))
    {
        free( rec );
        return NULL;
    }
    return rec;
}

static DNS_STATUS do_query_hosts( const char *name, WORD type, DNS_RECORDA **result )
{
    DNS_RRSET rrset;
    DNS_STATUS status;
    unsigned int hash;
    int idx;

    if ((status = parse_etc_hosts())) return status;
    if (!host_name_buckets) return DNS_ERROR_RECORD_DOES_NOT_EXIST;

    DNS_RRSET_INIT( rrset );

    status = DNS_ERROR_RECORD_DOES_NOT_EXIST;
    hash = hash_str_ci( name );

    for (idx = host_name_buckets[hash & host_name_bucket_mask]; idx != -1; idx = host_name_refs[idx].next)
    {
        const struct host_name_ref *ref = &host_name_refs[idx];
        const struct host_entry *entry = ref->entry;
        DNS_RECORDA *rec = NULL;

        if (ref->hash != hash || stricmp( ref->key, name )) continue;

        switch (type)
        {
        case DNS_TYPE_A:
            if (!entry->ip4) break;
            if (ref->is_alias)
            {
                if ((rec = create_cname_record( ref->key, entry->name )))
                {
                    DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
                    if ((rec = create_a_record( entry->name, entry->ip4 ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
                }
            }
            else if ((rec = create_a_record( entry->name, entry->ip4 )))
                DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
            break;

        case DNS_TYPE_AAAA:
            if (!entry->ip6) break;
            if (ref->is_alias)
            {
                if ((rec = create_cname_record( ref->key, entry->name )))
                {
                    DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
                    if ((rec = create_aaaa_record( entry->name, entry->ip6 ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
                }
            }
            else if ((rec = create_aaaa_record( entry->name, entry->ip6 )))
                DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
            break;

        case DNS_TYPE_CNAME:
            if (ref->is_alias && (rec = create_cname_record( ref->key, entry->name )))
                DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
            break;

        default: break;
        }

        if (rec)
        {
            status = ERROR_SUCCESS;
            break;
        }
    }

    DNS_RRSET_TERMINATE( rrset );

    if (status != ERROR_SUCCESS)
        DnsRecordListFree( rrset.pFirstRR, DnsFreeRecordList );
    else
        *result = (DNS_RECORDA *)rrset.pFirstRR;

    return status;
}

static CRITICAL_SECTION async_query_cs;
static CRITICAL_SECTION_DEBUG async_query_debug =
{
    0, 0, &async_query_cs, { &async_query_debug.ProcessLocksList, &async_query_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": async_query_cs") }
};
static CRITICAL_SECTION async_query_cs = { &async_query_debug, -1, 0, 0, 0, 0 };

#define DNS_QUERY_CANCEL_MAGIC     0x444e5343 /* 'DNSC' */
#define DNS_ASYNC_STATE_PENDING    0x1
#define DNS_ASYNC_STATE_INIT       0x2
#define DNS_ASYNC_STATE_CANCELLED  0x4

struct async_query_ctx;

struct dns_cancel_data
{
    DWORD magic;
    LONG  state;
    struct async_query_ctx *ctx;
};

C_ASSERT( sizeof(struct dns_cancel_data) <= sizeof(DNS_QUERY_CANCEL) );

struct async_query_ctx
{
    LONG state;
    DNS_QUERY_CANCEL *cancel;
    WCHAR *query_name;
    WORD query_type;
    ULONG64 query_options;
    IP4_ARRAY *servers;
    DNS_QUERY_RESULT *result;
    PDNS_QUERY_COMPLETION_ROUTINE callback;
    void *context;
};

static const char *debugstr_query_request(const DNS_QUERY_REQUEST *req)
{
    if (!req) return "(null)";
    return wine_dbg_sprintf("{%lu %s %s %I64x %p %lu %p %p}", req->Version,
            debugstr_w(req->QueryName), debugstr_type(req->QueryType),
            req->QueryOptions, req->pDnsServerList, req->InterfaceIndex,
            req->pQueryCompletionCallback, req->pQueryContext);
}

static IP4_ARRAY *extract_ip4_servers( const DNS_QUERY_REQUEST *request, DNS_STATUS *err )
{
    DWORD count = 0, i, idx = 0;
    IP4_ARRAY *arr;

    *err = ERROR_SUCCESS;

    if (request->pDnsServerList)
    {
        const DNS_ADDR_ARRAY *list = request->pDnsServerList;
        for (i = 0; i < list->AddrCount; i++)
        {
            const SOCKADDR *sa = (const SOCKADDR *)list->AddrArray[i].MaxSa;
            if (sa->sa_family == AF_INET) count++;
        }
        if (!count) return NULL;
        if ((size_t)count > (SIZE_MAX - FIELD_OFFSET(IP4_ARRAY, AddrArray[0])) / sizeof(IP4_ADDRESS))
        {
            *err = ERROR_NOT_ENOUGH_MEMORY;
            return NULL;
        }
        if (!(arr = malloc( FIELD_OFFSET(IP4_ARRAY, AddrArray[0]) + (size_t)count * sizeof(IP4_ADDRESS) )))
        {
            *err = ERROR_NOT_ENOUGH_MEMORY;
            return NULL;
        }
        arr->AddrCount = count;
        for (i = 0; i < list->AddrCount; i++)
        {
            const SOCKADDR_IN *sin = (const SOCKADDR_IN *)list->AddrArray[i].MaxSa;
            if (sin->sin_family == AF_INET) arr->AddrArray[idx++] = sin->sin_addr.s_addr;
        }
        return arr;
    }

    if (request->Version == DNS_QUERY_REQUEST_VERSION3)
    {
        const DNS_QUERY_REQUEST3 *req3 = (const DNS_QUERY_REQUEST3 *)request;
        for (i = 0; i < req3->cCustomServers; i++)
        {
            if (req3->pCustomServers[i].dwServerType == DNS_CUSTOM_SERVER_TYPE_UDP &&
                req3->pCustomServers[i].ServerAddr.si_family == AF_INET)
                count++;
        }
        if (!count) return NULL;
        if ((size_t)count > (SIZE_MAX - FIELD_OFFSET(IP4_ARRAY, AddrArray[0])) / sizeof(IP4_ADDRESS))
        {
            *err = ERROR_NOT_ENOUGH_MEMORY;
            return NULL;
        }
        if (!(arr = malloc( FIELD_OFFSET(IP4_ARRAY, AddrArray[0]) + (size_t)count * sizeof(IP4_ADDRESS) )))
        {
            *err = ERROR_NOT_ENOUGH_MEMORY;
            return NULL;
        }
        arr->AddrCount = count;
        for (i = 0; i < req3->cCustomServers; i++)
        {
            if (req3->pCustomServers[i].dwServerType == DNS_CUSTOM_SERVER_TYPE_UDP &&
                req3->pCustomServers[i].ServerAddr.si_family == AF_INET)
                arr->AddrArray[idx++] = req3->pCustomServers[i].ServerAddr.Ipv4.sin_addr.s_addr;
        }
        return arr;
    }

    return NULL;
}

static DNS_STATUS do_query_hostname( const char *name, WORD type, DNS_RECORDA **result );

static void CALLBACK async_query_worker( PTP_CALLBACK_INSTANCE instance, void *param )
{
    struct async_query_ctx *ctx = param;
    DNS_RECORDW *records = NULL;
    DNS_STATUS status = ERROR_CANCELLED;
    BOOL cancelled;

    EnterCriticalSection( &async_query_cs );
    cancelled = (ctx->state & DNS_ASYNC_STATE_CANCELLED) != 0;
    LeaveCriticalSection( &async_query_cs );

    if (!cancelled)
    {
        status = DnsQuery_W( ctx->query_name, ctx->query_type, (DWORD)ctx->query_options,
                             ctx->servers, &records, NULL );
    }

    EnterCriticalSection( &async_query_cs );
    if (ctx->state & DNS_ASYNC_STATE_CANCELLED) cancelled = TRUE;
    ctx->state &= ~DNS_ASYNC_STATE_PENDING;
    if (ctx->cancel)
    {
        struct dns_cancel_data *cd = (struct dns_cancel_data *)ctx->cancel->Reserved;
        if (cd->state & DNS_ASYNC_STATE_CANCELLED) cancelled = TRUE;
        cd->state &= ~DNS_ASYNC_STATE_PENDING;
        cd->ctx = NULL;
        ctx->cancel = NULL;
    }
    LeaveCriticalSection( &async_query_cs );

    if (cancelled)
    {
        if (records) DnsRecordListFree( (DNS_RECORD *)records, DnsFreeRecordList );
        ctx->result->QueryStatus = ERROR_CANCELLED;
        ctx->result->pQueryRecords = NULL;
    }
    else
    {
        if (status != ERROR_SUCCESS && records)
        {
            DnsRecordListFree( (DNS_RECORD *)records, DnsFreeRecordList );
            records = NULL;
        }
        ctx->result->QueryStatus = status;
        ctx->result->pQueryRecords = (status == ERROR_SUCCESS) ? records : NULL;
    }

    ctx->callback( ctx->context, ctx->result );

    free( ctx->query_name );
    free( ctx->servers );
    free( ctx );
}

/******************************************************************************
 * DnsQueryEx           [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsQueryEx( DNS_QUERY_REQUEST *request, DNS_QUERY_RESULT *result, DNS_QUERY_CANCEL *cancel )
{
    ULONG64 options;
    WORD qtype;
    DNS_STATUS status;
    const WCHAR *end;
    struct in_addr in4;
    struct in6_addr in6;
    IP4_ARRAY *servers;

    TRACE( "(%s, %p, %p)\n", debugstr_query_request(request), result, cancel );

    if (!request) return ERROR_INVALID_PARAMETER;
    if (request->Version < DNS_QUERY_REQUEST_VERSION1 ||
        request->Version > DNS_QUERY_REQUEST_VERSION3)
        return ERROR_INVALID_PARAMETER;
    if (!request->QueryName) return ERROR_INVALID_PARAMETER;
    if (!result) return ERROR_INVALID_PARAMETER;
    if (result->Version != DNS_QUERY_RESULTS_VERSION1 && result->Version != ~0u)
        return ERROR_INVALID_PARAMETER;

    if (request->Version == DNS_QUERY_REQUEST_VERSION3)
    {
        const DNS_QUERY_REQUEST3 *req3 = (const DNS_QUERY_REQUEST3 *)request;
        DWORD i;

        if ((req3->cCustomServers == 0) != (req3->pCustomServers == NULL))
            return ERROR_INVALID_PARAMETER;
        if (req3->pDnsServerList && req3->cCustomServers > 0)
            return ERROR_INVALID_PARAMETER;

        for (i = 0; i < req3->cCustomServers; i++)
        {
            const DNS_CUSTOM_SERVER *srv = &req3->pCustomServers[i];
            if (srv->dwServerType < DNS_CUSTOM_SERVER_TYPE_UDP ||
                srv->dwServerType > DNS_CUSTOM_SERVER_TYPE_DOT)
                return ERROR_INVALID_PARAMETER;
            if (srv->ullFlags & ~(ULONG64)(DNS_CUSTOM_SERVER_UDP_FALLBACK | DNS_CUSTOM_SERVER_NO_ENCRYPTION))
                return ERROR_INVALID_PARAMETER;
            if (srv->dwServerType == DNS_CUSTOM_SERVER_TYPE_DOH &&
                (!srv->pwszTemplate || !srv->pwszTemplate[0]))
                return ERROR_INVALID_PARAMETER;
            if (srv->dwServerType == DNS_CUSTOM_SERVER_TYPE_UDP && srv->pwszTemplate)
                return ERROR_INVALID_PARAMETER;
            if (srv->ServerAddr.si_family != AF_INET && srv->ServerAddr.si_family != AF_INET6)
                return ERROR_INVALID_PARAMETER;
        }
    }

    options = request->QueryOptions;
    if (options & DNS_QUERY_RETURN_MESSAGE)
        options |= DNS_QUERY_BYPASS_CACHE;
    if (options & (DNS_QUERY_WIRE_ONLY | DNS_QUERY_MULTICAST_ONLY))
        options |= DNS_QUERY_BYPASS_CACHE | DNS_QUERY_NO_HOSTS_FILE | DNS_QUERY_NO_LOCAL_NAME;
    if (options & DNS_QUERY_DNSSEC_REQUIRED)
        options |= DNS_QUERY_DNSSEC_OK;
    if (options & DNS_QUERY_DNSSEC_CHECKING_DISABLED)
        options |= DNS_QUERY_BYPASS_CACHE;

    if ((options & (DNS_QUERY_BYPASS_CACHE | DNS_QUERY_NO_WIRE_QUERY)) ==
        (DNS_QUERY_BYPASS_CACHE | DNS_QUERY_NO_WIRE_QUERY))
        return ERROR_INVALID_PARAMETER;
    if ((options & DNS_QUERY_DUAL_ADDR) && request->QueryType != DNS_TYPE_AAAA)
        return ERROR_INVALID_PARAMETER;
    if (request->pDnsServerList && request->pDnsServerList->AddrCount == 0)
        return ERROR_INVALID_PARAMETER;
    if (request->pDnsServerList && request->InterfaceIndex != 0)
        return ERROR_INVALID_PARAMETER;

    result->QueryStatus = ERROR_SUCCESS;
    result->QueryOptions = 0;
    result->pQueryRecords = NULL;

    qtype = request->QueryType ? request->QueryType : DNS_TYPE_A;

    /* Synchronous fast path 1: empty QueryName resolves local host */
    if (!request->QueryName[0])
    {
        DNS_RECORDA *recA = NULL;
        DNS_RECORDW *recW = NULL;
        WORD eff_type = (qtype == DNS_TYPE_ANY) ? DNS_TYPE_A : qtype;

        if (eff_type == DNS_TYPE_A || eff_type == DNS_TYPE_AAAA)
        {
            status = do_query_hostname( "", eff_type, &recA );
            if (status == ERROR_SUCCESS && recA)
            {
                recW = (DNS_RECORDW *)DnsRecordSetCopyEx( (DNS_RECORD *)recA, DnsCharSetUtf8, DnsCharSetUnicode );
                DnsRecordListFree( (DNS_RECORD *)recA, DnsFreeRecordList );
                if (!recW) status = ERROR_NOT_ENOUGH_MEMORY;
            }
            else if (status == DNS_ERROR_RCODE_NAME_ERROR)
            {
                status = DNS_ERROR_NO_TCPIP;
            }
        }
        else status = DNS_ERROR_RCODE_NAME_ERROR;

        result->QueryStatus = status;
        result->pQueryRecords = (status == ERROR_SUCCESS) ? recW : NULL;
        return status;
    }

    /* Synchronous fast path 2: numeric IPv4 literal */
    if (!RtlIpv4StringToAddressW( request->QueryName, TRUE, &end, &in4 ) && !*end)
    {
        if (qtype == DNS_TYPE_A || (qtype == DNS_TYPE_AAAA && (options & DNS_QUERY_DUAL_ADDR)))
        {
            DNS_RECORDW *r = calloc( 1, sizeof(*r) );
            if (!r)
            {
                result->QueryStatus = ERROR_NOT_ENOUGH_MEMORY;
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            if (!(r->pName = wcsdup( request->QueryName )))
            {
                free( r );
                result->QueryStatus = ERROR_NOT_ENOUGH_MEMORY;
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            r->wType = DNS_TYPE_A;
            r->wDataLength = sizeof(r->Data.A);
            r->Flags.S.Section = DnsSectionAnswer;
            r->Flags.S.CharSet = DnsCharSetUnicode;
            r->Flags.S.Reserved = 0x20;
            r->dwTtl = 604800;
            r->Data.A.IpAddress = in4.s_addr;
            result->QueryStatus = ERROR_SUCCESS;
            result->pQueryRecords = r;
            return ERROR_SUCCESS;
        }
        result->QueryStatus = DNS_ERROR_RCODE_NAME_ERROR;
        return DNS_ERROR_RCODE_NAME_ERROR;
    }

    /* Synchronous fast path 3: numeric IPv6 literal */
    if (!RtlIpv6StringToAddressW( request->QueryName, &end, &in6 ) && !*end)
    {
        if (qtype == DNS_TYPE_AAAA || request->QueryType == 0)
        {
            DNS_RECORDW *r = calloc( 1, sizeof(*r) );
            if (!r)
            {
                result->QueryStatus = ERROR_NOT_ENOUGH_MEMORY;
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            if (!(r->pName = wcsdup( request->QueryName )))
            {
                free( r );
                result->QueryStatus = ERROR_NOT_ENOUGH_MEMORY;
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            r->wType = DNS_TYPE_AAAA;
            r->wDataLength = sizeof(r->Data.AAAA);
            r->Flags.S.Section = DnsSectionAnswer;
            r->Flags.S.CharSet = DnsCharSetUnicode;
            r->Flags.S.Reserved = 0x20;
            r->dwTtl = 604800;
            memcpy( &r->Data.AAAA.Ip6Address, &in6, sizeof(r->Data.AAAA.Ip6Address) );
            result->QueryStatus = ERROR_SUCCESS;
            result->pQueryRecords = r;
            return ERROR_SUCCESS;
        }
        result->QueryStatus = DNS_ERROR_RCODE_NAME_ERROR;
        return DNS_ERROR_RCODE_NAME_ERROR;
    }

    /* Synchronous fast path 4: DNS name pre-validation */
    status = DnsValidateName_W( request->QueryName, DnsNameDomain );
    if (status != ERROR_SUCCESS && status != DNS_ERROR_NON_RFC_NAME)
    {
        result->QueryStatus = status;
        return status;
    }

    servers = extract_ip4_servers( request, &status );
    if (status != ERROR_SUCCESS)
    {
        result->QueryStatus = status;
        return status;
    }

    /* Synchronous mode */
    if (!request->pQueryCompletionCallback)
    {
        DNS_RECORDW *records = NULL;
        status = DnsQuery_W( request->QueryName, qtype, (DWORD)options, servers, &records, NULL );
        free( servers );
        if (status != ERROR_SUCCESS && records)
        {
            DnsRecordListFree( (DNS_RECORD *)records, DnsFreeRecordList );
            records = NULL;
        }
        result->QueryStatus = status;
        result->pQueryRecords = (status == ERROR_SUCCESS) ? records : NULL;
        return status;
    }

    /* Asynchronous mode */
    {
        struct async_query_ctx *ctx;

        if (cancel)
        {
            struct dns_cancel_data *cd = (struct dns_cancel_data *)cancel->Reserved;
            EnterCriticalSection( &async_query_cs );
            if (cd->magic == DNS_QUERY_CANCEL_MAGIC && (cd->state & DNS_ASYNC_STATE_CANCELLED))
            {
                LeaveCriticalSection( &async_query_cs );
                free( servers );
                result->QueryStatus = ERROR_CANCELLED;
                return ERROR_CANCELLED;
            }
            LeaveCriticalSection( &async_query_cs );
        }

        if (!(ctx = calloc( 1, sizeof(*ctx) )))
        {
            free( servers );
            result->QueryStatus = ERROR_NOT_ENOUGH_MEMORY;
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        if (!(ctx->query_name = wcsdup( request->QueryName )))
        {
            free( ctx );
            free( servers );
            result->QueryStatus = ERROR_NOT_ENOUGH_MEMORY;
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        ctx->state = DNS_ASYNC_STATE_INIT | DNS_ASYNC_STATE_PENDING;
        ctx->cancel = cancel;
        ctx->query_type = qtype;
        ctx->query_options = options;
        ctx->servers = servers;
        ctx->result = result;
        ctx->callback = request->pQueryCompletionCallback;
        ctx->context = request->pQueryContext;

        if (cancel)
        {
            struct dns_cancel_data *cd = (struct dns_cancel_data *)cancel->Reserved;
            EnterCriticalSection( &async_query_cs );
            memset( cancel, 0, sizeof(*cancel) );
            cd->magic = DNS_QUERY_CANCEL_MAGIC;
            cd->state = DNS_ASYNC_STATE_INIT | DNS_ASYNC_STATE_PENDING;
            cd->ctx = ctx;
            LeaveCriticalSection( &async_query_cs );
        }

        if (!TrySubmitThreadpoolCallback( async_query_worker, ctx, NULL ))
        {
            DWORD err = GetLastError();
            if (cancel)
            {
                struct dns_cancel_data *cd = (struct dns_cancel_data *)cancel->Reserved;
                EnterCriticalSection( &async_query_cs );
                cd->magic = 0;
                cd->state = 0;
                cd->ctx = NULL;
                LeaveCriticalSection( &async_query_cs );
            }
            free( ctx->query_name );
            free( ctx->servers );
            free( ctx );
            result->QueryStatus = err;
            return err;
        }

        return DNS_REQUEST_PENDING;
    }
}

/******************************************************************************
 * DnsCancelQuery       [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsCancelQuery( DNS_QUERY_CANCEL *cancel )
{
    struct dns_cancel_data *cd;

    TRACE( "(%p)\n", cancel );

    if (!cancel) return ERROR_INVALID_PARAMETER;

    cd = (struct dns_cancel_data *)cancel->Reserved;
    EnterCriticalSection( &async_query_cs );
    if (cd->magic != DNS_QUERY_CANCEL_MAGIC || !(cd->state & DNS_ASYNC_STATE_INIT))
    {
        LeaveCriticalSection( &async_query_cs );
        return ERROR_INVALID_PARAMETER;
    }

    cd->state |= DNS_ASYNC_STATE_CANCELLED;
    if ((cd->state & DNS_ASYNC_STATE_PENDING) && cd->ctx)
        cd->ctx->state |= DNS_ASYNC_STATE_CANCELLED;

    LeaveCriticalSection( &async_query_cs );
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsQuery_A           [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsQuery_A( const char *name, WORD type, DWORD options, void *servers, DNS_RECORDA **result,
                              void **reserved )
{
    WCHAR *nameW;
    DNS_RECORDW *resultW;
    DNS_STATUS status;

    TRACE( "(%s, %s, %#lx, %p, %p, %p)\n", debugstr_a(name), debugstr_type( type ),
           options, servers, result, reserved );

    if (!name || !result)
        return ERROR_INVALID_PARAMETER;

    nameW = strdup_aw( name );
    if (!nameW) return ERROR_NOT_ENOUGH_MEMORY;

    status = DnsQuery_W( nameW, type, options, servers, &resultW, reserved );

    if (status == ERROR_SUCCESS)
    {
        *result = (DNS_RECORDA *)DnsRecordSetCopyEx(
             (DNS_RECORD *)resultW, DnsCharSetUnicode, DnsCharSetAnsi );

        if (!*result) status = ERROR_NOT_ENOUGH_MEMORY;
        DnsRecordListFree( (DNS_RECORD *)resultW, DnsFreeRecordList );
    }

    free( nameW );
    return status;
}

static DNS_STATUS do_query_dns( const char *name, WORD type, DWORD options, void *servers, DNS_RECORDA **result )
{
    DNS_STATUS ret;
    unsigned char answer[4096];
    DWORD len = sizeof(answer);
    struct query_params query_params = { name, type, options, answer, &len };

    if ((ret = RESOLV_CALL( set_serverlist, servers ))) return ret;

    if (!(ret = RESOLV_CALL( query, &query_params )))
    {
        DNS_MESSAGE_BUFFER *buffer = (DNS_MESSAGE_BUFFER *)answer;

        if (len < sizeof(buffer->MessageHead)) return DNS_ERROR_BAD_PACKET;
        DNS_BYTE_FLIP_HEADER_COUNTS( &buffer->MessageHead );
        switch (buffer->MessageHead.ResponseCode)
        {
        case DNS_RCODE_NOERROR:  ret = DnsExtractRecordsFromMessage_UTF8( buffer, len, result ); break;
        case DNS_RCODE_FORMERR:  ret = DNS_ERROR_RCODE_FORMAT_ERROR; break;
        case DNS_RCODE_SERVFAIL: ret = DNS_ERROR_RCODE_SERVER_FAILURE; break;
        case DNS_RCODE_NXDOMAIN: ret = DNS_ERROR_RCODE_NAME_ERROR; break;
        case DNS_RCODE_NOTIMPL:  ret = DNS_ERROR_RCODE_NOT_IMPLEMENTED; break;
        case DNS_RCODE_REFUSED:  ret = DNS_ERROR_RCODE_REFUSED; break;
        case DNS_RCODE_YXDOMAIN: ret = DNS_ERROR_RCODE_YXDOMAIN; break;
        case DNS_RCODE_YXRRSET:  ret = DNS_ERROR_RCODE_YXRRSET; break;
        case DNS_RCODE_NXRRSET:  ret = DNS_ERROR_RCODE_NXRRSET; break;
        case DNS_RCODE_NOTAUTH:  ret = DNS_ERROR_RCODE_NOTAUTH; break;
        case DNS_RCODE_NOTZONE:  ret = DNS_ERROR_RCODE_NOTZONE; break;
        default:                 ret = DNS_ERROR_RCODE_NOT_IMPLEMENTED; break;
        }
    }

    return ret;
}

static struct
{
    char name[DNS_MAX_NAME_LENGTH];
    char cname[DNS_MAX_NAME_LENGTH];
    IP4_ADDRESS ip4;
    IP6_ADDRESS ip6;
} hostinfo;

void init_hostinfo( void )
{
    struct get_hostinfo_params params;

    params.name  = hostinfo.name;
    params.cname = hostinfo.cname;
    params.ip4   = &hostinfo.ip4;
    params.ip6   = &hostinfo.ip6;
    RESOLV_CALL( get_hostinfo, &params );
}

static DNS_STATUS do_query_hostname( const char *name, WORD type, DNS_RECORDA **result )
{
    static const IP6_ADDRESS ip6_zero;
    DNS_RRSET rrset;
    DNS_RECORDA *rec;

    DNS_RRSET_INIT( rrset );
    switch (type)
    {
    case DNS_TYPE_A:
        if (!hostinfo.ip4) return DNS_ERROR_RCODE_NAME_ERROR;
        if (*hostinfo.cname)
        {
            if ((rec = create_cname_record( hostinfo.name, hostinfo.cname ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
            if ((rec = create_a_record( hostinfo.cname, &hostinfo.ip4 ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
        }
        else if ((rec = create_a_record( hostinfo.name, &hostinfo.ip4 ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
        break;

    case DNS_TYPE_AAAA:
        if (!memcmp(&hostinfo.ip6, &ip6_zero, sizeof(ip6_zero))) return DNS_ERROR_RCODE_NAME_ERROR;
        if (*hostinfo.cname)
        {
            if ((rec = create_cname_record( hostinfo.name, hostinfo.cname ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
            if ((rec = create_aaaa_record( hostinfo.cname, &hostinfo.ip6 ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
        }
        else if ((rec = create_aaaa_record( hostinfo.name, &hostinfo.ip6 ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
        break;

    case DNS_TYPE_CNAME:
        if (!*hostinfo.cname) return DNS_ERROR_RCODE_NAME_ERROR;
        if ((rec = create_cname_record( hostinfo.name, hostinfo.cname ))) DNS_RRSET_ADD( rrset, (DNS_RECORD *)rec );
        break;

    default:
        return DNS_ERROR_RCODE_NOT_IMPLEMENTED;
    }
    DNS_RRSET_TERMINATE( rrset );

    *result = (DNS_RECORDA *)rrset.pFirstRR;
    return ERROR_SUCCESS;
}

/******************************************************************************
 * DnsQuery_UTF8              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsQuery_UTF8( const char *name, WORD type, DWORD options, void *servers, DNS_RECORDA **result,
                                 void **reserved )
{
    DNS_STATUS ret;
    const char *end;

    TRACE( "(%s, %s, %#lx, %p, %p, %p)\n", debugstr_a(name), debugstr_type( type ),
           options, servers, result, reserved );

    if (!name || !result) return ERROR_INVALID_PARAMETER;

    if (type == DNS_TYPE_A)
    {
        struct in_addr addr;

        if (!RtlIpv4StringToAddressA(name, TRUE, &end, &addr) && !*end)
        {
            DNS_RECORDA *r = calloc(1, sizeof(*r));
            r->pName = strdup(name);
            r->wType = DNS_TYPE_A;
            r->wDataLength = sizeof(r->Data.A);
            r->dwTtl = 604800;
            r->Flags.S.Reserved = 0x20;
            r->Flags.S.CharSet = DnsCharSetUtf8;
            r->Data.A.IpAddress = addr.s_addr;
            *result = r;
            return ERROR_SUCCESS;
        }
    }
    else if (type == DNS_TYPE_AAAA)
    {
        struct in6_addr addr;

        if (!RtlIpv6StringToAddressA(name, &end, &addr) && !*end)
        {
            DNS_RECORDA *r = calloc(1, sizeof(*r));
            r->pName = strdup(name);
            r->wType = DNS_TYPE_AAAA;
            r->wDataLength = sizeof(r->Data.AAAA);
            r->dwTtl = 604800;
            r->Flags.S.Reserved = 0x20;
            r->Flags.S.CharSet = DnsCharSetUtf8;
            memcpy(&r->Data.AAAA.Ip6Address, &addr, sizeof(r->Data.AAAA.Ip6Address));
            *result = r;
            return ERROR_SUCCESS;
        }
    }

    if ((ret = DnsValidateName_UTF8( name, DnsNameDomain )) && ret != DNS_ERROR_NON_RFC_NAME) return ret;

    if ((type == DNS_TYPE_A || type == DNS_TYPE_AAAA || type == DNS_TYPE_CNAME) && !stricmp( name, hostinfo.name ))
    {
        return do_query_hostname( name, type, result );
    }

    if ((type == DNS_TYPE_A || type == DNS_TYPE_AAAA || type == DNS_TYPE_CNAME) && !(options & DNS_QUERY_NO_HOSTS_FILE) &&
        hosts_has_name( name ))
    {
        if (!(options & DNS_QUERY_BYPASS_CACHE) && !find_cache_result( SERVICE_HOSTS, name, type, result ))
            return ERROR_SUCCESS;

        if (!do_query_hosts( name, type, result ))
        {
            cache_result( SERVICE_HOSTS, name, type, *result );
            return ERROR_SUCCESS;
        }
        TRACE( "hosts lookup failed, trying dns query\n" );
    }

    if (!(options & DNS_QUERY_BYPASS_CACHE) && !find_cache_result( SERVICE_DNS, name, type, result ))
        return ERROR_SUCCESS;

    if (options & DNS_QUERY_NO_WIRE_QUERY)
        return DNS_INFO_NO_RECORDS;

    if (!(ret = do_query_dns( name, type, options, servers, result )))
    {
        cache_result( SERVICE_DNS, name, type, *result );
        return ERROR_SUCCESS;
    }

    if (ret == DNS_ERROR_RCODE_NAME_ERROR && type == DNS_TYPE_A && !(options & DNS_QUERY_NO_NETBT))
    {
        TRACE( "dns lookup failed, trying netbios query\n" );
        if (!(options & DNS_QUERY_BYPASS_CACHE) && !find_cache_result( SERVICE_NETBIOS, name, type, result ))
            return ERROR_SUCCESS;
        if (!(ret = do_query_netbios( name, result ))) cache_result( SERVICE_NETBIOS, name, type, *result );
    }

    return ret;
}

/******************************************************************************
 * DnsQuery_W              [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsQuery_W( const WCHAR *name, WORD type, DWORD options, void *servers, DNS_RECORDW **result,
                              void **reserved )
{
    char *nameU;
    DNS_RECORDA *resultA;
    DNS_STATUS status;

    TRACE( "(%s, %s, %#lx, %p, %p, %p)\n", debugstr_w(name), debugstr_type( type ),
           options, servers, result, reserved );

    if (!name || !result)
        return ERROR_INVALID_PARAMETER;

    nameU = strdup_wu( name );
    if (!nameU) return ERROR_NOT_ENOUGH_MEMORY;

    status = DnsQuery_UTF8( nameU, type, options, servers, &resultA, reserved );

    if (status == ERROR_SUCCESS)
    {
        *result = (DNS_RECORDW *)DnsRecordSetCopyEx(
            (DNS_RECORD *)resultA, DnsCharSetUtf8, DnsCharSetUnicode );

        if (!*result) status = ERROR_NOT_ENOUGH_MEMORY;
        DnsRecordListFree( (DNS_RECORD *)resultA, DnsFreeRecordList );
    }

    free( nameU );
    return status;
}

static DNS_STATUS get_hostname_a( COMPUTER_NAME_FORMAT format, PSTR buffer, PDWORD len )
{
    char name[256];
    DWORD size = ARRAY_SIZE(name);

    if (!GetComputerNameExA( format, name, &size ))
        return DNS_ERROR_NAME_DOES_NOT_EXIST;

    if (!buffer || (size = lstrlenA( name ) + 1) > *len)
    {
        *len = size;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    lstrcpyA( buffer, name );
    return ERROR_SUCCESS;
}

static DNS_STATUS get_hostname_w( COMPUTER_NAME_FORMAT format, PWSTR buffer, PDWORD len )
{
    WCHAR name[256];
    DWORD size = ARRAY_SIZE(name);

    if (!GetComputerNameExW( format, name, &size ))
        return DNS_ERROR_NAME_DOES_NOT_EXIST;

    if (!buffer || (size = lstrlenW( name ) + 1) > *len)
    {
        *len = size;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    lstrcpyW( buffer, name );
    return ERROR_SUCCESS;
}

static DNS_STATUS get_dns_server_list( IP4_ARRAY *out, DWORD *len )
{
    char buf[FIELD_OFFSET(DNS_ADDR_ARRAY, AddrArray[3])];
    DWORD ret, needed, i, num, array_len = sizeof(buf);
    struct get_serverlist_params params = { AF_INET, (DNS_ADDR_ARRAY *)buf, &array_len };

    for (;;)
    {
        ret = RESOLV_CALL( get_serverlist, &params );
        if (ret != ERROR_SUCCESS && ret != ERROR_MORE_DATA) goto err;
        num = (array_len - FIELD_OFFSET(DNS_ADDR_ARRAY, AddrArray[0])) / sizeof(DNS_ADDR);
        needed = FIELD_OFFSET(IP4_ARRAY, AddrArray[num]);
        if (!out || *len < needed)
        {
            *len = needed;
            ret = !out ? ERROR_SUCCESS : ERROR_MORE_DATA;
            goto err;
        }
        if (!ret) break;

        if ((char *)params.addrs != buf) free( params.addrs );
        params.addrs = malloc( array_len );
        if (!params.addrs)
        {
            ret = ERROR_NOT_ENOUGH_MEMORY;
            goto err;
        }
    }

    out->AddrCount = num;
    for (i = 0; i < num; i++)
        out->AddrArray[i] = ((SOCKADDR_IN *)params.addrs->AddrArray[i].MaxSa)->sin_addr.s_addr;
    *len = needed;
    ret = ERROR_SUCCESS;

err:
    if ((char *)params.addrs != buf) free( params.addrs );
    return ret;
}

/******************************************************************************
 * DnsQueryConfig          [DNSAPI.@]
 *
 */
DNS_STATUS WINAPI DnsQueryConfig( DNS_CONFIG_TYPE config, DWORD flag, const WCHAR *adapter, void *reserved,
                                  void *buffer, DWORD *len )
{
    DNS_STATUS ret = ERROR_INVALID_PARAMETER;

    TRACE( "(%d, %#lx, %s, %p, %p, %p)\n", config, flag, debugstr_w(adapter), reserved, buffer, len );

    if (!len) return ERROR_INVALID_PARAMETER;

    switch (config)
    {
    case DnsConfigDnsServerList:
        return get_dns_server_list( buffer, len );

    case DnsConfigHostName_A:
    case DnsConfigHostName_UTF8:
        return get_hostname_a( ComputerNameDnsHostname, buffer, len );

    case DnsConfigFullHostName_A:
    case DnsConfigFullHostName_UTF8:
        return get_hostname_a( ComputerNameDnsFullyQualified, buffer, len );

    case DnsConfigPrimaryDomainName_A:
    case DnsConfigPrimaryDomainName_UTF8:
        return get_hostname_a( ComputerNameDnsDomain, buffer, len );

    case DnsConfigHostName_W:
        return get_hostname_w( ComputerNameDnsHostname, buffer, len );

    case DnsConfigFullHostName_W:
        return get_hostname_w( ComputerNameDnsFullyQualified, buffer, len );

    case DnsConfigPrimaryDomainName_W:
        return get_hostname_w( ComputerNameDnsDomain, buffer, len );

    case DnsConfigAdapterDomainName_A:
    case DnsConfigAdapterDomainName_W:
    case DnsConfigAdapterDomainName_UTF8:
    case DnsConfigAdapterInfo:
    case DnsConfigPrimaryHostNameRegistrationEnabled:
    case DnsConfigAdapterHostNameRegistrationEnabled:
    case DnsConfigAddressRegistrationMaxCount:
        FIXME( "unimplemented config type %d\n", config );
        break;

    case DnsConfigDnsServersUnspec:
    {
        struct get_serverlist_params params = { AF_UNSPEC, buffer, len };
        return RESOLV_CALL( get_serverlist, &params );
    }
    case DnsConfigDnsServersIpv4:
    {
        struct get_serverlist_params params = { AF_INET, buffer, len };
        return RESOLV_CALL( get_serverlist, &params );
    }
    case DnsConfigDnsServersIpv6:
    {
        struct get_serverlist_params params = { AF_INET6, buffer, len };
        return RESOLV_CALL( get_serverlist, &params );
    }
    /* Windows does not implement this, but we need it in iphlpapi. */
    case DnsConfigSearchList:
    {
        struct get_searchlist_params params = { buffer, len };
        return RESOLV_CALL( get_searchlist, &params );
    }
    default:
        WARN( "unknown config type: %d\n", config );
        break;
    }
    return ret;
}

/******************************************************************************
 * DnsIpv6AddressToString  [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
char * WINAPI DnsIpv6AddressToString( char *str, const IP6_ADDRESS *addr )
{
    TRACE( "(%p, %p)\n", str, addr );
    if (!str || !addr) return NULL;
    return RtlIpv6AddressToStringA( (const struct in6_addr *)addr, str );
}

/******************************************************************************
 * DnsIpv6StringToAddress  [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
BOOL WINAPI DnsIpv6StringToAddress( IP6_ADDRESS *addr, const char *str, DWORD len )
{
    char buf[IP6_ADDRESS_STRING_BUFFER_LENGTH];
    const char *src, *end;
    struct in6_addr in6;

    TRACE( "(%p, %s, %lu)\n", addr, debugstr_a(str), len );

    if (!addr || !str) return FALSE;
    if (len)
    {
        if (len >= sizeof(buf)) return FALSE;
        memcpy( buf, str, len );
        buf[len] = 0;
        src = buf;
    }
    else src = str;

    if (RtlIpv6StringToAddressA( src, &end, &in6 ) || *end) return FALSE;
    memcpy( addr, &in6, sizeof(*addr) );
    return TRUE;
}

/******************************************************************************
 * DnsGetDnsServerList     [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
DWORD WINAPI DnsGetDnsServerList( IP4_ARRAY **out )
{
    DWORD size = 0;
    IP4_ARRAY *arr;

    TRACE( "(%p)\n", out );

    if (!out) return 0;
    *out = NULL;

    if (DnsQueryConfig( DnsConfigDnsServerList, 0, NULL, NULL, NULL, &size ) ||
        size < FIELD_OFFSET(IP4_ARRAY, AddrArray[0]))
        return 0;

    if (!(arr = malloc( size ))) return 0;
    if (DnsQueryConfig( DnsConfigDnsServerList, 0, NULL, NULL, arr, &size ) ||
        size < FIELD_OFFSET(IP4_ARRAY, AddrArray[0]))
    {
        free( arr );
        return 0;
    }
    *out = arr;
    return arr->AddrCount;
}

/******************************************************************************
 * DnsGetPrimaryDomainName_A [DNSAPI.@]
 *
 * Classic Win7/10 contract (deprecated in Win11 26H2).
 */
char * WINAPI DnsGetPrimaryDomainName_A( void )
{
    DWORD size = 0;
    char *buf;

    TRACE( "()\n" );

    if (DnsQueryConfig( DnsConfigPrimaryDomainName_A, 0, NULL, NULL, NULL, &size ) != ERROR_INSUFFICIENT_BUFFER || !size)
        return NULL;

    if (!(buf = malloc( size ))) return NULL;
    if (DnsQueryConfig( DnsConfigPrimaryDomainName_A, 0, NULL, NULL, buf, &size ))
    {
        free( buf );
        return NULL;
    }
    return buf;
}
