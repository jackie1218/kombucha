/*
 * Extensible Storage Engine (ESENT) internal engine declarations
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

#ifndef __WINE_ESENT_PRIVATE_H
#define __WINE_ESENT_PRIVATE_H

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "winerror.h"
#include "esent.h"
#include "wine/debug.h"
#include "wine/list.h"

#define ESENT_MAX_KEY_COLS 16
#define ESENT_VERSION_VALUE 0x00000602

struct esent_sysparam
{
    struct list   entry;
    unsigned long paramid;
    JET_API_PTR   num_val;
    WCHAR        *str_val;
};

struct esent_col_value
{
    struct list   entry;
    JET_COLUMNID  columnid;
    unsigned long itag;
    BYTE         *data;
    unsigned long len;
};

struct esent_record
{
    struct list  entry;
    ULONGLONG    bookmark_id;
    BOOL         deleted;
    struct list  values;
};

struct esent_column_def
{
    struct list   entry;
    JET_COLUMNID  columnid;
    WCHAR        *name;
    JET_COLTYP    coltyp;
    unsigned long cb_max;
    unsigned short cp;
    JET_GRBIT     grbit;
    BYTE         *default_val;
    unsigned long default_len;
    LONGLONG      autoinc_next;
};

struct esent_index_col
{
    JET_COLUMNID columnid;
    BOOL         descending;
};

struct esent_index_def
{
    struct list            entry;
    WCHAR                 *name;
    WCHAR                 *key_desc;
    unsigned long          key_desc_chars;
    JET_GRBIT              grbit;
    BOOL                   is_primary;
    unsigned long          num_cols;
    struct esent_index_col cols[ESENT_MAX_KEY_COLS];
};

struct esent_table_def
{
    struct list   entry;
    WCHAR        *name;
    BOOL          is_temp;
    JET_COLUMNID  next_colid;
    ULONGLONG     next_bookmark;
    struct list   columns;
    struct list   indexes;
    struct list   records;
};

struct esent_database
{
    struct list   entry;
    WCHAR        *filename;
    BOOL          attached;
    BOOL          read_only;
    unsigned long max_pages;
    unsigned long cur_pages;
    struct list   tables;
};

struct esent_open_db
{
    struct list            entry;
    JET_DBID               dbid;
    struct esent_database *db;
    JET_GRBIT              grbit;
};

struct esent_key_seg
{
    BYTE         *data;
    unsigned long len;
    BOOL          is_null;
    JET_GRBIT     grbit;
};

struct esent_cursor
{
    struct list             entry;
    JET_TABLEID             id;
    struct esent_session   *ses;
    struct esent_database  *db;
    struct esent_table_def *table;
    struct esent_index_def *current_index;
    struct esent_record    *current_rec;
    BOOL                    before_first;
    BOOL                    after_last;
    BOOL                    owns_table;
    JET_GRBIT               open_grbit;
    JET_LS                  ls;

    /* Update buffer */
    BOOL                    in_update;
    unsigned long           update_prep;
    struct esent_record    *update_target;
    struct list             pending_values;

    /* Search key */
    BOOL                    key_made;
    unsigned long           num_key_segs;
    struct esent_key_seg    key_segs[ESENT_MAX_KEY_COLS];

    /* Index range */
    BOOL                    has_range;
    BOOL                    range_upper;
    BOOL                    range_inclusive;
    unsigned long           num_range_segs;
    struct esent_key_seg    range_segs[ESENT_MAX_KEY_COLS];
};

enum esent_undo_kind
{
    ESENT_UNDO_INSERT = 1,
    ESENT_UNDO_UPDATE,
    ESENT_UNDO_DELETE
};

struct esent_undo_entry
{
    struct list             entry;
    unsigned long           trx_level;
    enum esent_undo_kind    kind;
    struct esent_table_def *table;
    struct esent_record    *rec;
    struct list             saved_values;
};

struct esent_session
{
    struct list            entry;
    JET_SESID              id;
    struct esent_instance *inst;
    JET_API_PTR            context;
    BOOL                   context_set;
    DWORD                  context_tid;
    unsigned long          trx_level;
    struct list            open_dbs;
    struct list            cursors;
    struct list            undo_log;
    struct list            ses_params;
};

struct esent_instance
{
    struct list   entry;
    JET_INSTANCE  id;
    WCHAR        *name;
    WCHAR        *display_name;
    BOOL          initialized;
    BOOL          is_default;
    BOOL          backup_active;
    struct list   sysparams;
    struct list   databases;
    struct list   sessions;
};

/* Helpers */
WCHAR *esent_strdup_w(const WCHAR *src);
WCHAR *esent_ansi_to_wide(const char *src);
char  *esent_wide_to_ansi(const WCHAR *src);
int    esent_copy_wide_to_ansi(const WCHAR *src, char *dst, unsigned long cb_max);
int    esent_copy_wide_to_wide(const WCHAR *src, WCHAR *dst, unsigned long cb_max);

/* Core engine API (called by esent_api.c) */
void    esent_engine_shutdown(void);

JET_ERR esent_create_instance(JET_INSTANCE *pinst, const WCHAR *name, const WCHAR *display_name, JET_GRBIT grbit);
JET_ERR esent_init(JET_INSTANCE *pinst, JET_GRBIT grbit);
JET_ERR esent_term(JET_INSTANCE inst, JET_GRBIT grbit);
JET_ERR esent_set_sysparam(JET_INSTANCE *pinst, JET_SESID sesid, unsigned long paramid,
                           JET_API_PTR lparam, const WCHAR *sz);
JET_ERR esent_get_sysparam(JET_INSTANCE inst, JET_SESID sesid, unsigned long paramid,
                           JET_API_PTR *plparam, WCHAR *sz, unsigned long cb_max_bytes, BOOL wide);
JET_ERR esent_get_instance_info(unsigned long *pcinfo, void **ppinfo, BOOL wide);

JET_ERR esent_begin_session(JET_INSTANCE inst, JET_SESID *psesid, const WCHAR *user, const WCHAR *pass);
JET_ERR esent_dup_session(JET_SESID sesid, JET_SESID *psesid, JET_GRBIT grbit);
JET_ERR esent_end_session(JET_SESID sesid, JET_GRBIT grbit);
JET_ERR esent_set_session_context(JET_SESID sesid, JET_API_PTR context);
JET_ERR esent_reset_session_context(JET_SESID sesid);
JET_ERR esent_set_session_param(JET_SESID sesid, unsigned long paramid, void *pv, unsigned long cb);
JET_ERR esent_get_session_param(JET_SESID sesid, unsigned long paramid, void *pv, unsigned long cb_max, unsigned long *pcb_actual);
JET_ERR esent_validate_sesid(JET_SESID sesid);
JET_ERR esent_validate_instance(JET_INSTANCE inst);
JET_ERR esent_validate_dbid(JET_SESID sesid, JET_DBID dbid);
JET_ERR esent_validate_tableid(JET_SESID sesid, JET_TABLEID tableid);

JET_ERR esent_begin_transaction(JET_SESID sesid, JET_GRBIT grbit);
JET_ERR esent_commit_transaction(JET_SESID sesid, JET_GRBIT grbit);
JET_ERR esent_rollback(JET_SESID sesid, JET_GRBIT grbit);

JET_ERR esent_create_database(JET_SESID sesid, const WCHAR *filename, JET_DBID *pdbid,
                              unsigned long cpg_max, JET_GRBIT grbit);
JET_ERR esent_attach_database(JET_SESID sesid, const WCHAR *filename, unsigned long cpg_max, JET_GRBIT grbit);
JET_ERR esent_detach_database(JET_SESID sesid, const WCHAR *filename, JET_GRBIT grbit);
JET_ERR esent_open_database(JET_SESID sesid, const WCHAR *filename, JET_DBID *pdbid, JET_GRBIT grbit);
JET_ERR esent_close_database(JET_SESID sesid, JET_DBID dbid, JET_GRBIT grbit);
JET_ERR esent_get_database_info(JET_SESID sesid, JET_DBID dbid, void *pv_result,
                                unsigned long cb_max, unsigned long info_level, BOOL wide);
JET_ERR esent_get_database_file_info(const WCHAR *filename, void *pv_result,
                                     unsigned long cb_max, unsigned long info_level, BOOL wide);
JET_ERR esent_grow_database(JET_SESID sesid, JET_DBID dbid, unsigned long cpg_desired, unsigned long *pcpg_actual);
JET_ERR esent_get_max_database_size(JET_SESID sesid, JET_DBID dbid, unsigned long *pcpg, JET_GRBIT grbit);
JET_ERR esent_set_max_database_size(JET_SESID sesid, JET_DBID dbid, unsigned long cpg, JET_GRBIT grbit);

JET_ERR esent_create_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *name,
                           unsigned long pages, unsigned long density, JET_TABLEID *ptableid);
JET_ERR esent_open_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *name,
                         const void *pv_params, unsigned long cb_params, JET_GRBIT grbit, JET_TABLEID *ptableid);
JET_ERR esent_close_table(JET_SESID sesid, JET_TABLEID tableid);
JET_ERR esent_delete_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *name, JET_GRBIT grbit);
JET_ERR esent_rename_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *old_name, const WCHAR *new_name);
JET_ERR esent_dup_cursor(JET_SESID sesid, JET_TABLEID tableid, JET_TABLEID *ptableid, JET_GRBIT grbit);
JET_ERR esent_open_temp_table(JET_SESID sesid, const JET_COLUMNDEF *cols, unsigned long ccol,
                              JET_GRBIT grbit, JET_TABLEID *ptableid, JET_COLUMNID *pcolids);

JET_ERR esent_add_column(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *name,
                         const JET_COLUMNDEF *coldef, const void *def_val, unsigned long cb_def,
                         JET_COLUMNID *pcolid);
JET_ERR esent_delete_column(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *name, JET_GRBIT grbit);
JET_ERR esent_rename_column(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *old_name,
                            const WCHAR *new_name, JET_GRBIT grbit);
JET_ERR esent_set_column_default(JET_SESID sesid, JET_DBID dbid, const WCHAR *table_name,
                                 const WCHAR *col_name, const void *data, unsigned long cb_data, JET_GRBIT grbit);
JET_ERR esent_get_table_column_info(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *col_name,
                                    const JET_COLUMNID *pcolid, void *pv_result, unsigned long cb_max,
                                    unsigned long info_level, BOOL wide);
JET_ERR esent_get_column_info(JET_SESID sesid, JET_DBID dbid, const WCHAR *table_name,
                              const WCHAR *col_name, void *pv_result, unsigned long cb_max,
                              unsigned long info_level, BOOL wide);

JET_ERR esent_create_index(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name,
                           JET_GRBIT grbit, const WCHAR *sz_key, unsigned long cb_key_chars,
                           unsigned long density);
JET_ERR esent_delete_index(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name);
JET_ERR esent_get_current_index(JET_SESID sesid, JET_TABLEID tableid, void *buf, unsigned long cb_max, BOOL wide);
JET_ERR esent_set_current_index(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name, JET_GRBIT grbit);
JET_ERR esent_get_table_index_info(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name,
                                   void *pv_result, unsigned long cb_max, unsigned long info_level, BOOL wide);
JET_ERR esent_get_index_info(JET_SESID sesid, JET_DBID dbid, const WCHAR *table_name,
                             const WCHAR *index_name, void *pv_result, unsigned long cb_max,
                             unsigned long info_level, BOOL wide);
JET_ERR esent_get_table_info(JET_SESID sesid, JET_TABLEID tableid, void *pv_result,
                             unsigned long cb_max, unsigned long info_level, BOOL wide);
JET_ERR esent_get_object_info(JET_SESID sesid, JET_DBID dbid, JET_OBJTYP objtyp,
                              const WCHAR *container, const WCHAR *obj_name,
                              void *pv_result, unsigned long cb_max, unsigned long info_level, BOOL wide);

JET_ERR esent_prepare_update(JET_SESID sesid, JET_TABLEID tableid, unsigned long prep);
JET_ERR esent_set_column(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID colid,
                         const void *data, unsigned long cb_data, JET_GRBIT grbit, JET_SETINFO *setinfo);
JET_ERR esent_retrieve_column(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID colid,
                              void *data, unsigned long cb_data, unsigned long *pcb_actual,
                              JET_GRBIT grbit, JET_RETINFO *retinfo);
JET_ERR esent_update(JET_SESID sesid, JET_TABLEID tableid, void *bookmark,
                     unsigned long cb_bookmark, unsigned long *pcb_actual, JET_GRBIT grbit);
JET_ERR esent_delete(JET_SESID sesid, JET_TABLEID tableid);
JET_ERR esent_escrow_update(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID colid,
                            void *pv, unsigned long cb_max, void *pv_old, unsigned long cb_old_max,
                            unsigned long *pcb_old_actual, JET_GRBIT grbit);

JET_ERR esent_move(JET_SESID sesid, JET_TABLEID tableid, long crow, JET_GRBIT grbit);
JET_ERR esent_make_key(JET_SESID sesid, JET_TABLEID tableid, const void *data,
                       unsigned long cb_data, JET_GRBIT grbit);
JET_ERR esent_seek(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit);
JET_ERR esent_set_index_range(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit);
JET_ERR esent_retrieve_key(JET_SESID sesid, JET_TABLEID tableid, void *data,
                           unsigned long cb_max, unsigned long *pcb_actual, JET_GRBIT grbit);
JET_ERR esent_get_bookmark(JET_SESID sesid, JET_TABLEID tableid, void *bookmark,
                           unsigned long cb_max, unsigned long *pcb_actual);
JET_ERR esent_goto_bookmark(JET_SESID sesid, JET_TABLEID tableid, void *bookmark, unsigned long cb_bookmark);
JET_ERR esent_get_record_position(JET_SESID sesid, JET_TABLEID tableid, JET_RECPOS *precpos, unsigned long cb_recpos);
JET_ERR esent_goto_position(JET_SESID sesid, JET_TABLEID tableid, JET_RECPOS *precpos);
JET_ERR esent_index_record_count(JET_SESID sesid, JET_TABLEID tableid, unsigned __int64 *pcrec, unsigned __int64 crec_max);
JET_ERR esent_get_record_size(JET_SESID sesid, JET_TABLEID tableid, JET_RECSIZE2 *precsize, JET_GRBIT grbit);
JET_ERR esent_set_ls(JET_SESID sesid, JET_TABLEID tableid, JET_LS ls, JET_GRBIT grbit);
JET_ERR esent_get_ls(JET_SESID sesid, JET_TABLEID tableid, JET_LS *pls, JET_GRBIT grbit);

JET_ERR esent_get_error_info_w(void *pv_context, void *pv_result, unsigned long cb_max,
                               unsigned long info_level, JET_GRBIT grbit);

#endif /* __WINE_ESENT_PRIVATE_H */
