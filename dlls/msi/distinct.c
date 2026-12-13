/*
 * Implementation of the Microsoft Installer (msi.dll)
 *
 * Copyright 2002 Mike McCormack for CodeWeavers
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

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"
#include "msi.h"
#include "msiquery.h"
#include "objbase.h"
#include "objidl.h"
#include "msipriv.h"
#include "winnls.h"

#include "query.h"

WINE_DEFAULT_DEBUG_CHANNEL(msidb);

struct distinct_view
{
    MSIVIEW        view;
    MSIDATABASE   *db;
    MSIVIEW       *table;
    UINT           row_count;
    UINT          *translation;
};

static inline UINT hash_row_values( const UINT *vals, UINT count )
{
    UINT hash = 2166136261u;
    UINT i;

    for (i = 0; i < count; i++)
    {
        hash ^= vals[i];
        hash *= 16777619u;
    }
    return hash;
}

static UINT DISTINCT_fetch_int( struct tagMSIVIEW *view, UINT row, UINT col, UINT *val )
{
    struct distinct_view *dv = (struct distinct_view *)view;

    TRACE("%p %d %d %p\n", dv, row, col, val );

    if( !dv->table )
        return ERROR_FUNCTION_FAILED;

    if( row >= dv->row_count )
        return ERROR_INVALID_PARAMETER;

    row = dv->translation[ row ];

    return dv->table->ops->fetch_int( dv->table, row, col, val );
}

static UINT DISTINCT_execute( struct tagMSIVIEW *view, MSIRECORD *record )
{
    struct distinct_view *dv = (struct distinct_view *)view;
    UINT r, i, j, r_count, c_count;
    UINT hash_size, mask, distinct_cap;
    UINT *buckets = NULL, *hashes = NULL, *row_vals = NULL, *distinct_vals = NULL;

    TRACE("%p %p\n", dv, record);

    if( !dv->table )
         return ERROR_FUNCTION_FAILED;

    r = dv->table->ops->execute( dv->table, record );
    if( r != ERROR_SUCCESS )
        return r;

    r = dv->table->ops->get_dimensions( dv->table, &r_count, &c_count );
    if( r != ERROR_SUCCESS )
        return r;

    free( dv->translation );
    dv->row_count = 0;
    dv->translation = malloc( (r_count ? r_count : 1) * sizeof(UINT) );
    if( !dv->translation )
        return ERROR_FUNCTION_FAILED;

    if (!r_count)
        return ERROR_SUCCESS;

    if (!c_count)
    {
        dv->translation[dv->row_count++] = 0;
        return ERROR_SUCCESS;
    }

    hash_size = 16;
    while ((size_t)hash_size * 7 < (size_t)r_count * 10 && hash_size < 0x40000000u)
        hash_size <<= 1;
    mask = hash_size - 1;

    distinct_cap = r_count < 64 ? r_count : 64;
    buckets = calloc( hash_size, sizeof(UINT) );
    hashes = malloc( distinct_cap * sizeof(UINT) );
    row_vals = malloc( c_count * sizeof(UINT) );
    distinct_vals = malloc( (size_t)distinct_cap * c_count * sizeof(UINT) );
    if (!buckets || !hashes || !row_vals || !distinct_vals)
    {
        r = ERROR_FUNCTION_FAILED;
        goto done;
    }

    /* build it */
    for (i = 0; i < r_count; i++)
    {
        UINT h, slot, entry;
        BOOL dup = FALSE;

        for (j = 1; j <= c_count; j++)
        {
            UINT val = 0;
            r = dv->table->ops->fetch_int( dv->table, i, j, &val );
            if (r != ERROR_SUCCESS)
            {
                ERR("Failed to fetch int at %d %d\n", i, j );
                goto done;
            }
            row_vals[j - 1] = val;
        }

        h = hash_row_values( row_vals, c_count );
        slot = h & mask;
        while ((entry = buckets[slot]) != 0)
        {
            UINT k = entry - 1;
            if (hashes[k] == h &&
                !memcmp( &distinct_vals[(size_t)k * c_count], row_vals, c_count * sizeof(UINT) ))
            {
                dup = TRUE;
                break;
            }
            slot = (slot + 1) & mask;
        }

        if (!dup)
        {
            UINT k = dv->row_count;

            if (k >= distinct_cap)
            {
                UINT new_cap = distinct_cap * 2;
                UINT *new_hashes, *new_vals;

                if (new_cap > r_count) new_cap = r_count;
                new_hashes = realloc( hashes, new_cap * sizeof(UINT) );
                if (!new_hashes)
                {
                    r = ERROR_FUNCTION_FAILED;
                    goto done;
                }
                hashes = new_hashes;
                new_vals = realloc( distinct_vals, (size_t)new_cap * c_count * sizeof(UINT) );
                if (!new_vals)
                {
                    r = ERROR_FUNCTION_FAILED;
                    goto done;
                }
                distinct_vals = new_vals;
                distinct_cap = new_cap;
            }

            memcpy( &distinct_vals[(size_t)k * c_count], row_vals, c_count * sizeof(UINT) );
            hashes[k] = h;
            buckets[slot] = k + 1;
            TRACE("Row %d -> %d\n", dv->row_count, i);
            dv->translation[dv->row_count++] = i;
        }
    }

    r = ERROR_SUCCESS;

done:
    free( buckets );
    free( hashes );
    free( row_vals );
    free( distinct_vals );
    return r;
}

static UINT DISTINCT_close( struct tagMSIVIEW *view )
{
    struct distinct_view *dv = (struct distinct_view *)view;

    TRACE("%p\n", dv );

    if( !dv->table )
         return ERROR_FUNCTION_FAILED;

    free( dv->translation );
    dv->translation = NULL;
    dv->row_count = 0;

    return dv->table->ops->close( dv->table );
}

static UINT DISTINCT_get_dimensions( struct tagMSIVIEW *view, UINT *rows, UINT *cols )
{
    struct distinct_view *dv = (struct distinct_view *)view;

    TRACE("%p %p %p\n", dv, rows, cols );

    if( !dv->table )
        return ERROR_FUNCTION_FAILED;

    if( rows )
    {
        if( !dv->translation )
            return ERROR_FUNCTION_FAILED;
        *rows = dv->row_count;
    }

    return dv->table->ops->get_dimensions( dv->table, NULL, cols );
}

static UINT DISTINCT_get_column_info( struct tagMSIVIEW *view, UINT n, LPCWSTR *name,
                                      UINT *type, BOOL *temporary, LPCWSTR *table_name )
{
    struct distinct_view *dv = (struct distinct_view *)view;

    TRACE("%p %d %p %p %p %p\n", dv, n, name, type, temporary, table_name );

    if( !dv->table )
         return ERROR_FUNCTION_FAILED;

    return dv->table->ops->get_column_info( dv->table, n, name,
                                            type, temporary, table_name );
}

static UINT DISTINCT_modify( struct tagMSIVIEW *view, MSIMODIFY eModifyMode,
                             MSIRECORD *rec, UINT row )
{
    struct distinct_view *dv = (struct distinct_view *)view;

    TRACE("%p %d %p\n", dv, eModifyMode, rec );

    if( !dv->table )
         return ERROR_FUNCTION_FAILED;

    return dv->table->ops->modify( dv->table, eModifyMode, rec, row );
}

static UINT DISTINCT_delete( struct tagMSIVIEW *view )
{
    struct distinct_view *dv = (struct distinct_view *)view;

    TRACE("%p\n", dv );

    if( dv->table )
        dv->table->ops->delete( dv->table );

    free( dv->translation );
    msiobj_release( &dv->db->hdr );
    free( dv );

    return ERROR_SUCCESS;
}

static const MSIVIEWOPS distinct_ops =
{
    DISTINCT_fetch_int,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    DISTINCT_execute,
    DISTINCT_close,
    DISTINCT_get_dimensions,
    DISTINCT_get_column_info,
    DISTINCT_modify,
    DISTINCT_delete,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
};

UINT DISTINCT_CreateView( MSIDATABASE *db, MSIVIEW **view, MSIVIEW *table )
{
    struct distinct_view *dv = NULL;
    UINT count = 0, r;

    TRACE( "%p %p %p\n", db, view, table );

    r = table->ops->get_dimensions( table, NULL, &count );
    if( r != ERROR_SUCCESS )
    {
        ERR("can't get table dimensions\n");
        return r;
    }

    dv = calloc( 1, sizeof *dv );
    if( !dv )
        return ERROR_FUNCTION_FAILED;

    /* fill the structure */
    dv->view.ops = &distinct_ops;
    msiobj_addref( &db->hdr );
    dv->db = db;
    dv->table = table;
    dv->translation = NULL;
    dv->row_count = 0;
    *view = (MSIVIEW*) dv;

    return ERROR_SUCCESS;
}
