/*
 * Extensible Storage Engine (ESENT) in-memory JET engine implementation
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

#include "esent_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(esent);

static CRITICAL_SECTION esent_cs;
static CRITICAL_SECTION_DEBUG esent_cs_debug =
{
    0, 0, &esent_cs,
    { &esent_cs_debug.ProcessLocksList, &esent_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": esent_cs") }
};
static CRITICAL_SECTION esent_cs = { &esent_cs_debug, -1, 0, 0, 0, 0 };

static struct list g_instances = LIST_INIT(g_instances);
static struct list g_global_params = LIST_INIT(g_global_params);
static JET_API_PTR g_next_inst_id = 0x1001;
static JET_API_PTR g_next_ses_id = 0x2001;
static JET_DBID    g_next_db_id = 1;
static JET_API_PTR g_next_table_id = 0x4001;

/* =========================================================================
 * String / Memory Helpers
 * ========================================================================= */

WCHAR *esent_strdup_w(const WCHAR *src)
{
    SIZE_T bytes;
    WCHAR *dst;

    if (!src)
        return NULL;
    bytes = (lstrlenW(src) + 1) * sizeof(WCHAR);
    dst = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (dst)
        memcpy(dst, src, bytes);
    return dst;
}

WCHAR *esent_ansi_to_wide(const char *src)
{
    int len;
    WCHAR *dst;

    if (!src)
        return NULL;
    len = MultiByteToWideChar(CP_ACP, 0, src, -1, NULL, 0);
    if (len <= 0)
        return NULL;
    dst = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)len * sizeof(WCHAR));
    if (!dst)
        return NULL;
    MultiByteToWideChar(CP_ACP, 0, src, -1, dst, len);
    return dst;
}

char *esent_wide_to_ansi(const WCHAR *src)
{
    int len;
    char *dst;

    if (!src)
        return NULL;
    len = WideCharToMultiByte(CP_ACP, 0, src, -1, NULL, 0, NULL, NULL);
    if (len <= 0)
        return NULL;
    dst = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)len);
    if (!dst)
        return NULL;
    WideCharToMultiByte(CP_ACP, 0, src, -1, dst, len, NULL, NULL);
    return dst;
}

int esent_copy_wide_to_ansi(const WCHAR *src, char *dst, unsigned long cb_max)
{
    int needed;

    if (!src)
        src = L"";
    needed = WideCharToMultiByte(CP_ACP, 0, src, -1, NULL, 0, NULL, NULL);
    if (!dst || cb_max == 0)
        return needed;
    if ((unsigned long)needed > cb_max)
    {
        if (cb_max > 1)
            WideCharToMultiByte(CP_ACP, 0, src, -1, dst, (int)(cb_max - 1), NULL, NULL);
        dst[cb_max - 1] = '\0';
        return -needed;
    }
    WideCharToMultiByte(CP_ACP, 0, src, -1, dst, (int)cb_max, NULL, NULL);
    return needed;
}

int esent_copy_wide_to_wide(const WCHAR *src, WCHAR *dst, unsigned long cb_max)
{
    unsigned long needed_bytes;

    if (!src)
        src = L"";
    needed_bytes = (unsigned long)((lstrlenW(src) + 1) * sizeof(WCHAR));
    if (!dst || cb_max < sizeof(WCHAR))
        return (int)needed_bytes;
    if (needed_bytes > cb_max)
    {
        unsigned long chars = cb_max / sizeof(WCHAR);
        if (chars > 1)
            memcpy(dst, src, (chars - 1) * sizeof(WCHAR));
        dst[chars - 1] = 0;
        return -(int)needed_bytes;
    }
    memcpy(dst, src, needed_bytes);
    return (int)needed_bytes;
}

/* =========================================================================
 * Internal Object Helpers
 * ========================================================================= */

static void free_sysparam_list(struct list *plist)
{
    struct esent_sysparam *p, *next;

    LIST_FOR_EACH_ENTRY_SAFE(p, next, plist, struct esent_sysparam, entry)
    {
        list_remove(&p->entry);
        HeapFree(GetProcessHeap(), 0, p->str_val);
        HeapFree(GetProcessHeap(), 0, p);
    }
}

static void free_col_values(struct list *plist)
{
    struct esent_col_value *v, *next;

    LIST_FOR_EACH_ENTRY_SAFE(v, next, plist, struct esent_col_value, entry)
    {
        list_remove(&v->entry);
        HeapFree(GetProcessHeap(), 0, v->data);
        HeapFree(GetProcessHeap(), 0, v);
    }
}

static BOOL clone_col_values(struct list *dst, const struct list *src)
{
    struct esent_col_value *v, *copy;

    LIST_FOR_EACH_ENTRY(v, src, struct esent_col_value, entry)
    {
        copy = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*copy));
        if (!copy)
            return FALSE;
        copy->columnid = v->columnid;
        copy->itag = v->itag;
        copy->len = v->len;
        if (v->len > 0 && v->data)
        {
            copy->data = HeapAlloc(GetProcessHeap(), 0, v->len);
            if (!copy->data)
            {
                HeapFree(GetProcessHeap(), 0, copy);
                return FALSE;
            }
            memcpy(copy->data, v->data, v->len);
        }
        list_add_tail(dst, &copy->entry);
    }
    return TRUE;
}

static void free_record(struct esent_record *rec)
{
    if (!rec)
        return;
    free_col_values(&rec->values);
    HeapFree(GetProcessHeap(), 0, rec);
}

static void free_key_segs(struct esent_key_seg *segs, unsigned long *pcount)
{
    unsigned long i;

    for (i = 0; i < *pcount; i++)
    {
        HeapFree(GetProcessHeap(), 0, segs[i].data);
        segs[i].data = NULL;
        segs[i].len = 0;
        segs[i].is_null = FALSE;
        segs[i].grbit = 0;
    }
    *pcount = 0;
}

static void free_table_def(struct esent_table_def *tbl)
{
    struct esent_column_def *col, *col_next;
    struct esent_index_def *idx, *idx_next;
    struct esent_record *rec, *rec_next;

    if (!tbl)
        return;

    LIST_FOR_EACH_ENTRY_SAFE(col, col_next, &tbl->columns, struct esent_column_def, entry)
    {
        list_remove(&col->entry);
        HeapFree(GetProcessHeap(), 0, col->name);
        HeapFree(GetProcessHeap(), 0, col->default_val);
        HeapFree(GetProcessHeap(), 0, col);
    }

    LIST_FOR_EACH_ENTRY_SAFE(idx, idx_next, &tbl->indexes, struct esent_index_def, entry)
    {
        list_remove(&idx->entry);
        HeapFree(GetProcessHeap(), 0, idx->name);
        HeapFree(GetProcessHeap(), 0, idx->key_desc);
        HeapFree(GetProcessHeap(), 0, idx);
    }

    LIST_FOR_EACH_ENTRY_SAFE(rec, rec_next, &tbl->records, struct esent_record, entry)
    {
        list_remove(&rec->entry);
        free_record(rec);
    }

    HeapFree(GetProcessHeap(), 0, tbl->name);
    HeapFree(GetProcessHeap(), 0, tbl);
}

static void free_database(struct esent_database *db)
{
    struct esent_table_def *tbl, *next;

    if (!db)
        return;
    LIST_FOR_EACH_ENTRY_SAFE(tbl, next, &db->tables, struct esent_table_def, entry)
    {
        list_remove(&tbl->entry);
        free_table_def(tbl);
    }
    HeapFree(GetProcessHeap(), 0, db->filename);
    HeapFree(GetProcessHeap(), 0, db);
}

static void free_cursor(struct esent_cursor *cur)
{
    if (!cur)
        return;
    free_col_values(&cur->pending_values);
    free_key_segs(cur->key_segs, &cur->num_key_segs);
    free_key_segs(cur->range_segs, &cur->num_range_segs);
    if (cur->owns_table && cur->table)
        free_table_def(cur->table);
    HeapFree(GetProcessHeap(), 0, cur);
}

static void free_undo_entry(struct esent_undo_entry *u)
{
    if (!u)
        return;
    free_col_values(&u->saved_values);
    HeapFree(GetProcessHeap(), 0, u);
}

static void rollback_session_locked(struct esent_session *ses, unsigned long target_level)
{
    struct esent_undo_entry *u, *next;

    LIST_FOR_EACH_ENTRY_SAFE_REV(u, next, &ses->undo_log, struct esent_undo_entry, entry)
    {
        if (u->trx_level <= target_level)
            break;
        list_remove(&u->entry);
        if (u->kind == ESENT_UNDO_INSERT)
        {
            u->rec->deleted = TRUE;
        }
        else if (u->kind == ESENT_UNDO_DELETE)
        {
            u->rec->deleted = FALSE;
        }
        else if (u->kind == ESENT_UNDO_UPDATE)
        {
            free_col_values(&u->rec->values);
            clone_col_values(&u->rec->values, &u->saved_values);
        }
        free_undo_entry(u);
    }
    ses->trx_level = target_level;
}

static void free_session(struct esent_session *ses)
{
    struct esent_cursor *cur, *cur_next;
    struct esent_open_db *odb, *odb_next;
    struct esent_undo_entry *u, *u_next;

    if (!ses)
        return;

    if (ses->trx_level > 0)
        rollback_session_locked(ses, 0);

    LIST_FOR_EACH_ENTRY_SAFE(u, u_next, &ses->undo_log, struct esent_undo_entry, entry)
    {
        list_remove(&u->entry);
        free_undo_entry(u);
    }

    LIST_FOR_EACH_ENTRY_SAFE(cur, cur_next, &ses->cursors, struct esent_cursor, entry)
    {
        list_remove(&cur->entry);
        free_cursor(cur);
    }

    LIST_FOR_EACH_ENTRY_SAFE(odb, odb_next, &ses->open_dbs, struct esent_open_db, entry)
    {
        list_remove(&odb->entry);
        HeapFree(GetProcessHeap(), 0, odb);
    }

    free_sysparam_list(&ses->ses_params);
    HeapFree(GetProcessHeap(), 0, ses);
}

static void free_instance(struct esent_instance *inst)
{
    struct esent_session *ses, *ses_next;
    struct esent_database *db, *db_next;

    if (!inst)
        return;

    LIST_FOR_EACH_ENTRY_SAFE(ses, ses_next, &inst->sessions, struct esent_session, entry)
    {
        list_remove(&ses->entry);
        free_session(ses);
    }

    LIST_FOR_EACH_ENTRY_SAFE(db, db_next, &inst->databases, struct esent_database, entry)
    {
        list_remove(&db->entry);
        free_database(db);
    }

    free_sysparam_list(&inst->sysparams);
    HeapFree(GetProcessHeap(), 0, inst->name);
    HeapFree(GetProcessHeap(), 0, inst->display_name);
    HeapFree(GetProcessHeap(), 0, inst);
}

static struct esent_instance *find_instance_locked(JET_INSTANCE id)
{
    struct esent_instance *inst;

    if (id == JET_instanceNil)
        return NULL;

    LIST_FOR_EACH_ENTRY(inst, &g_instances, struct esent_instance, entry)
    {
        if (id == 0 && inst->is_default)
            return inst;
        if (inst->id == id)
            return inst;
    }
    return NULL;
}

static struct esent_instance *alloc_instance_locked(const WCHAR *name, const WCHAR *display_name, BOOL is_default)
{
    struct esent_instance *inst;

    inst = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*inst));
    if (!inst)
        return NULL;

    inst->id = g_next_inst_id++;
    inst->is_default = is_default;
    inst->name = esent_strdup_w(name ? name : L"DefaultInstance");
    inst->display_name = esent_strdup_w(display_name ? display_name : inst->name);
    list_init(&inst->sysparams);
    list_init(&inst->databases);
    list_init(&inst->sessions);
    list_add_tail(&g_instances, &inst->entry);
    return inst;
}

static struct esent_session *find_session_locked(JET_SESID sesid)
{
    struct esent_instance *inst;
    struct esent_session *ses;

    if (!sesid || sesid == JET_sesidNil)
        return NULL;

    LIST_FOR_EACH_ENTRY(inst, &g_instances, struct esent_instance, entry)
    {
        LIST_FOR_EACH_ENTRY(ses, &inst->sessions, struct esent_session, entry)
        {
            if (ses->id == sesid)
                return ses;
        }
    }
    return NULL;
}

static struct esent_open_db *find_open_db_locked(struct esent_session *ses, JET_DBID dbid)
{
    struct esent_open_db *odb;

    if (!ses || dbid == JET_dbidNil || dbid == 0)
        return NULL;

    LIST_FOR_EACH_ENTRY(odb, &ses->open_dbs, struct esent_open_db, entry)
    {
        if (odb->dbid == dbid)
            return odb;
    }
    return NULL;
}

static struct esent_cursor *find_cursor_locked(struct esent_session *ses, JET_TABLEID tableid)
{
    struct esent_cursor *cur;

    if (!ses || !tableid || tableid == JET_tableidNil)
        return NULL;

    LIST_FOR_EACH_ENTRY(cur, &ses->cursors, struct esent_cursor, entry)
    {
        if (cur->id == tableid)
            return cur;
    }
    return NULL;
}

static struct esent_database *find_db_by_name_locked(struct esent_instance *inst, const WCHAR *filename)
{
    struct esent_database *db;

    if (!inst || !filename)
        return NULL;
    LIST_FOR_EACH_ENTRY(db, &inst->databases, struct esent_database, entry)
    {
        if (db->filename && !lstrcmpiW(db->filename, filename))
            return db;
    }
    return NULL;
}

static struct esent_table_def *find_table_by_name_locked(struct esent_database *db, const WCHAR *name)
{
    struct esent_table_def *tbl;

    if (!db || !name)
        return NULL;
    LIST_FOR_EACH_ENTRY(tbl, &db->tables, struct esent_table_def, entry)
    {
        if (tbl->name && !lstrcmpiW(tbl->name, name))
            return tbl;
    }
    return NULL;
}

static struct esent_column_def *find_column_by_name_locked(struct esent_table_def *tbl, const WCHAR *name)
{
    struct esent_column_def *col;

    if (!tbl || !name)
        return NULL;
    LIST_FOR_EACH_ENTRY(col, &tbl->columns, struct esent_column_def, entry)
    {
        if (col->name && !lstrcmpiW(col->name, name))
            return col;
    }
    return NULL;
}

static struct esent_column_def *find_column_by_id_locked(struct esent_table_def *tbl, JET_COLUMNID colid)
{
    struct esent_column_def *col;

    if (!tbl || !colid)
        return NULL;
    LIST_FOR_EACH_ENTRY(col, &tbl->columns, struct esent_column_def, entry)
    {
        if (col->columnid == colid)
            return col;
    }
    return NULL;
}

static struct esent_index_def *find_index_by_name_locked(struct esent_table_def *tbl, const WCHAR *name)
{
    struct esent_index_def *idx;

    if (!tbl)
        return NULL;
    if (!name || !name[0])
    {
        LIST_FOR_EACH_ENTRY(idx, &tbl->indexes, struct esent_index_def, entry)
        {
            if (idx->is_primary)
                return idx;
        }
        return NULL;
    }
    LIST_FOR_EACH_ENTRY(idx, &tbl->indexes, struct esent_index_def, entry)
    {
        if (idx->name && !lstrcmpiW(idx->name, name))
            return idx;
    }
    return NULL;
}

static struct esent_col_value *find_col_value(struct list *values, JET_COLUMNID colid, unsigned long itag)
{
    struct esent_col_value *v;

    if (itag == 0)
        itag = 1;
    LIST_FOR_EACH_ENTRY(v, values, struct esent_col_value, entry)
    {
        if (v->columnid == colid && v->itag == itag)
            return v;
    }
    return NULL;
}

static unsigned long count_col_itags(struct list *values, JET_COLUMNID colid)
{
    struct esent_col_value *v;
    unsigned long max_itag = 0;

    LIST_FOR_EACH_ENTRY(v, values, struct esent_col_value, entry)
    {
        if (v->columnid == colid && v->itag > max_itag)
            max_itag = v->itag;
    }
    return max_itag;
}

/* =========================================================================
 * Comparison / Ordering Helpers
 * ========================================================================= */

static int compare_col_data(JET_COLTYP coltyp, const BYTE *a, unsigned long alen,
                            const BYTE *b, unsigned long blen)
{
    if (!a && !b)
        return 0;
    if (!a)
        return -1;
    if (!b)
        return 1;

    switch (coltyp)
    {
    case JET_coltypBit:
    case JET_coltypUnsignedByte:
        if (alen >= 1 && blen >= 1)
            return (a[0] < b[0]) ? -1 : (a[0] > b[0] ? 1 : 0);
        break;
    case JET_coltypShort:
        if (alen >= 2 && blen >= 2)
        {
            short sa, sb;
            memcpy(&sa, a, 2);
            memcpy(&sb, b, 2);
            return (sa < sb) ? -1 : (sa > sb ? 1 : 0);
        }
        break;
    case JET_coltypUnsignedShort:
        if (alen >= 2 && blen >= 2)
        {
            unsigned short ua, ub;
            memcpy(&ua, a, 2);
            memcpy(&ub, b, 2);
            return (ua < ub) ? -1 : (ua > ub ? 1 : 0);
        }
        break;
    case JET_coltypLong:
        if (alen >= 4 && blen >= 4)
        {
            LONG la, lb;
            memcpy(&la, a, 4);
            memcpy(&lb, b, 4);
            return (la < lb) ? -1 : (la > lb ? 1 : 0);
        }
        break;
    case JET_coltypUnsignedLong:
        if (alen >= 4 && blen >= 4)
        {
            ULONG ua, ub;
            memcpy(&ua, a, 4);
            memcpy(&ub, b, 4);
            return (ua < ub) ? -1 : (ua > ub ? 1 : 0);
        }
        break;
    case JET_coltypLongLong:
    case JET_coltypCurrency:
        if (alen >= 8 && blen >= 8)
        {
            LONGLONG qa, qb;
            memcpy(&qa, a, 8);
            memcpy(&qb, b, 8);
            return (qa < qb) ? -1 : (qa > qb ? 1 : 0);
        }
        break;
    case JET_coltypIEEESingle:
        if (alen >= 4 && blen >= 4)
        {
            float fa, fb;
            memcpy(&fa, a, 4);
            memcpy(&fb, b, 4);
            return (fa < fb) ? -1 : (fa > fb ? 1 : 0);
        }
        break;
    case JET_coltypIEEEDouble:
    case JET_coltypDateTime:
        if (alen >= 8 && blen >= 8)
        {
            double da, db;
            memcpy(&da, a, 8);
            memcpy(&db, b, 8);
            return (da < db) ? -1 : (da > db ? 1 : 0);
        }
        break;
    default:
        break;
    }

    {
        unsigned long minlen = alen < blen ? alen : blen;
        int cmp = minlen ? memcmp(a, b, minlen) : 0;
        if (cmp != 0)
            return cmp;
        return (alen < blen) ? -1 : (alen > blen ? 1 : 0);
    }
}

static int compare_record_to_key(struct esent_table_def *tbl, struct esent_index_def *idx,
                                 struct esent_record *rec, const struct esent_key_seg *segs,
                                 unsigned long num_segs)
{
    unsigned long i;

    for (i = 0; i < num_segs; i++)
    {
        struct esent_column_def *col = NULL;
        struct esent_col_value *val = NULL;
        BOOL desc = FALSE;
        const BYTE *rdata = NULL;
        unsigned long rlen = 0;
        const BYTE *kdata = segs[i].is_null ? NULL : segs[i].data;
        unsigned long klen = segs[i].is_null ? 0 : segs[i].len;
        int cmp;

        if (idx && i < idx->num_cols)
        {
            col = find_column_by_id_locked(tbl, idx->cols[i].columnid);
            desc = idx->cols[i].descending;
        }
        else
        {
            unsigned long cidx = 0;
            struct esent_column_def *c;
            LIST_FOR_EACH_ENTRY(c, &tbl->columns, struct esent_column_def, entry)
            {
                if (cidx == i)
                {
                    col = c;
                    break;
                }
                cidx++;
            }
        }

        if (!col)
            break;

        val = find_col_value(&rec->values, col->columnid, 1);
        if (val)
        {
            rdata = val->data;
            rlen = val->len;
        }
        else if (col->default_val)
        {
            rdata = col->default_val;
            rlen = col->default_len;
        }

        cmp = compare_col_data(col->coltyp, rdata, rlen, kdata, klen);
        if (desc)
            cmp = -cmp;
        if (cmp != 0)
            return cmp;
    }
    return 0;
}

static int compare_records_by_index(struct esent_table_def *tbl, struct esent_index_def *idx,
                                    struct esent_record *a, struct esent_record *b)
{
    unsigned long i;

    if (!idx || idx->num_cols == 0)
        return (a->bookmark_id < b->bookmark_id) ? -1 : (a->bookmark_id > b->bookmark_id ? 1 : 0);

    for (i = 0; i < idx->num_cols; i++)
    {
        struct esent_column_def *col = find_column_by_id_locked(tbl, idx->cols[i].columnid);
        struct esent_col_value *va, *vb;
        const BYTE *da = NULL, *db = NULL;
        unsigned long la = 0, lb = 0;
        int cmp;

        if (!col)
            continue;
        va = find_col_value(&a->values, col->columnid, 1);
        vb = find_col_value(&b->values, col->columnid, 1);
        if (va) { da = va->data; la = va->len; }
        else if (col->default_val) { da = col->default_val; la = col->default_len; }
        if (vb) { db = vb->data; lb = vb->len; }
        else if (col->default_val) { db = col->default_val; lb = col->default_len; }

        cmp = compare_col_data(col->coltyp, da, la, db, lb);
        if (idx->cols[i].descending)
            cmp = -cmp;
        if (cmp != 0)
            return cmp;
    }
    return (a->bookmark_id < b->bookmark_id) ? -1 : (a->bookmark_id > b->bookmark_id ? 1 : 0);
}

static unsigned long collect_sorted_records(struct esent_cursor *cur, struct esent_record ***out_arr)
{
    struct esent_record *rec;
    struct esent_record **arr;
    unsigned long count = 0, i, j;

    *out_arr = NULL;
    LIST_FOR_EACH_ENTRY(rec, &cur->table->records, struct esent_record, entry)
    {
        if (!rec->deleted)
            count++;
    }
    if (!count)
        return 0;

    arr = HeapAlloc(GetProcessHeap(), 0, count * sizeof(*arr));
    if (!arr)
        return 0;

    i = 0;
    LIST_FOR_EACH_ENTRY(rec, &cur->table->records, struct esent_record, entry)
    {
        if (!rec->deleted)
            arr[i++] = rec;
    }

    if (cur->current_index && cur->current_index->num_cols > 0)
    {
        /* Insertion sort (stable and fast for in-memory tables) */
        for (i = 1; i < count; i++)
        {
            struct esent_record *key = arr[i];
            j = i;
            while (j > 0 && compare_records_by_index(cur->table, cur->current_index, arr[j - 1], key) > 0)
            {
                arr[j] = arr[j - 1];
                j--;
            }
            arr[j] = key;
        }
    }

    *out_arr = arr;
    return count;
}

static BOOL record_in_range(struct esent_cursor *cur, struct esent_record *rec)
{
    int cmp;

    if (!cur->has_range || cur->num_range_segs == 0)
        return TRUE;

    cmp = compare_record_to_key(cur->table, cur->current_index, rec, cur->range_segs, cur->num_range_segs);
    if (cur->range_upper)
        return cur->range_inclusive ? (cmp <= 0) : (cmp < 0);
    else
        return cur->range_inclusive ? (cmp >= 0) : (cmp > 0);
}

/* =========================================================================
 * Shutdown
 * ========================================================================= */

void esent_engine_shutdown(void)
{
    struct esent_instance *inst, *next;

    EnterCriticalSection(&esent_cs);
    LIST_FOR_EACH_ENTRY_SAFE(inst, next, &g_instances, struct esent_instance, entry)
    {
        list_remove(&inst->entry);
        free_instance(inst);
    }
    free_sysparam_list(&g_global_params);
    LeaveCriticalSection(&esent_cs);
}

/* =========================================================================
 * Instance & System Parameters
 * ========================================================================= */

JET_ERR esent_create_instance(JET_INSTANCE *pinst, const WCHAR *name, const WCHAR *display_name, JET_GRBIT grbit)
{
    struct esent_instance *inst, *existing;

    if (!pinst)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    if (name && name[0])
    {
        LIST_FOR_EACH_ENTRY(existing, &g_instances, struct esent_instance, entry)
        {
            if (existing->name && !lstrcmpiW(existing->name, name))
            {
                LeaveCriticalSection(&esent_cs);
                return JET_errInstanceNameInUse;
            }
        }
    }
    inst = alloc_instance_locked(name, display_name, FALSE);
    if (!inst)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    *pinst = inst->id;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_init(JET_INSTANCE *pinst, JET_GRBIT grbit)
{
    struct esent_instance *inst;

    TRACE("(%p, 0x%lx)\n", pinst, grbit);

    EnterCriticalSection(&esent_cs);
    if (!pinst || *pinst == 0 || *pinst == JET_instanceNil)
    {
        inst = find_instance_locked(0);
        if (!inst)
        {
            inst = alloc_instance_locked(L"DefaultInstance", L"DefaultInstance", TRUE);
            if (!inst)
            {
                LeaveCriticalSection(&esent_cs);
                return JET_errOutOfMemory;
            }
        }
        inst->initialized = TRUE;
        if (pinst)
            *pinst = inst->id;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    inst = find_instance_locked(*pinst);
    if (!inst)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidInstance;
    }
    if (inst->initialized)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errAlreadyInitialized;
    }
    inst->initialized = TRUE;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_term(JET_INSTANCE inst_id, JET_GRBIT grbit)
{
    struct esent_instance *inst;

    EnterCriticalSection(&esent_cs);
    inst = find_instance_locked(inst_id);
    if (!inst)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidInstance;
    }
    list_remove(&inst->entry);
    free_instance(inst);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

static JET_ERR set_param_in_list(struct list *plist, unsigned long paramid, JET_API_PTR lparam, const WCHAR *sz)
{
    struct esent_sysparam *p;

    LIST_FOR_EACH_ENTRY(p, plist, struct esent_sysparam, entry)
    {
        if (p->paramid == paramid)
        {
            p->num_val = lparam;
            HeapFree(GetProcessHeap(), 0, p->str_val);
            p->str_val = esent_strdup_w(sz);
            return JET_errSuccess;
        }
    }

    p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*p));
    if (!p)
        return JET_errOutOfMemory;
    p->paramid = paramid;
    p->num_val = lparam;
    p->str_val = esent_strdup_w(sz);
    list_add_tail(plist, &p->entry);
    return JET_errSuccess;
}

static BOOL get_param_from_list(struct list *plist, unsigned long paramid, JET_API_PTR *pnum, const WCHAR **pstr)
{
    struct esent_sysparam *p;

    LIST_FOR_EACH_ENTRY(p, plist, struct esent_sysparam, entry)
    {
        if (p->paramid == paramid)
        {
            *pnum = p->num_val;
            *pstr = p->str_val;
            return TRUE;
        }
    }
    return FALSE;
}

static void get_default_sysparam(unsigned long paramid, JET_API_PTR *pnum, const WCHAR **pstr)
{
    *pnum = 0;
    *pstr = NULL;

    switch (paramid)
    {
    case JET_paramSystemPath:
    case JET_paramTempPath:
    case JET_paramLogFilePath:
        *pstr = L".\\";
        break;
    case JET_paramBaseName:
        *pstr = L"edb";
        break;
    case JET_paramEventSource:
        *pstr = L"ESENT";
        break;
    case JET_paramRecovery:
        *pstr = L"on";
        break;
    case JET_paramDatabasePageSize:
        *pnum = 4096;
        break;
    case JET_paramMaxSessions:
        *pnum = 128;
        break;
    case JET_paramMaxOpenTables:
        *pnum = 2048;
        break;
    case JET_paramMaxCursors:
        *pnum = 1024;
        break;
    case JET_paramMaxVerPages:
        *pnum = 64;
        break;
    case JET_paramMaxTemporaryTables:
        *pnum = 20;
        break;
    case JET_paramLogFileSize:
        *pnum = 1024;
        break;
    case JET_paramCacheSizeMax:
        *pnum = 16384;
        break;
    case JET_paramKeyMost:
        *pnum = 2000;
        break;
    case JET_paramLVChunkSizeMost:
        *pnum = 4014;
        break;
    case JET_paramMaxInstances:
        *pnum = 1024;
        break;
    default:
        break;
    }
}

JET_ERR esent_set_sysparam(JET_INSTANCE *pinst, JET_SESID sesid, unsigned long paramid,
                           JET_API_PTR lparam, const WCHAR *sz)
{
    struct esent_instance *inst = NULL;
    JET_ERR err;

    EnterCriticalSection(&esent_cs);
    if (pinst && *pinst != 0 && *pinst != JET_instanceNil)
    {
        inst = find_instance_locked(*pinst);
        if (!inst)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errInvalidInstance;
        }
    }
    else if (sesid && sesid != JET_sesidNil)
    {
        struct esent_session *ses = find_session_locked(sesid);
        if (!ses)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errInvalidSesid;
        }
        inst = ses->inst;
    }

    err = set_param_in_list(inst ? &inst->sysparams : &g_global_params, paramid, lparam, sz);
    LeaveCriticalSection(&esent_cs);
    return err;
}

JET_ERR esent_get_sysparam(JET_INSTANCE inst_id, JET_SESID sesid, unsigned long paramid,
                           JET_API_PTR *plparam, WCHAR *sz, unsigned long cb_max_bytes, BOOL wide)
{
    struct esent_instance *inst = NULL;
    JET_API_PTR num_val = 0;
    const WCHAR *str_val = NULL;
    BOOL found = FALSE;

    if (paramid == JET_paramErrorToString)
    {
        if (!plparam)
            return JET_errInvalidParameter;
        if (sz && cb_max_bytes > 0)
        {
            if (wide)
                esent_copy_wide_to_wide(L"JET error", sz, cb_max_bytes);
            else
                esent_copy_wide_to_ansi(L"JET error", (char *)sz, cb_max_bytes);
        }
        return JET_errSuccess;
    }

    EnterCriticalSection(&esent_cs);
    if (inst_id != 0 && inst_id != JET_instanceNil)
    {
        inst = find_instance_locked(inst_id);
        if (!inst)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errInvalidInstance;
        }
    }
    else if (sesid && sesid != JET_sesidNil)
    {
        struct esent_session *ses = find_session_locked(sesid);
        if (!ses)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errInvalidSesid;
        }
        inst = ses->inst;
    }

    if (inst)
        found = get_param_from_list(&inst->sysparams, paramid, &num_val, &str_val);
    if (!found)
        found = get_param_from_list(&g_global_params, paramid, &num_val, &str_val);
    if (!found)
        get_default_sysparam(paramid, &num_val, &str_val);

    if (plparam)
        *plparam = num_val;
    if (sz && cb_max_bytes > 0)
    {
        int res;
        if (wide)
            res = esent_copy_wide_to_wide(str_val ? str_val : L"", sz, cb_max_bytes);
        else
            res = esent_copy_wide_to_ansi(str_val ? str_val : L"", (char *)sz, cb_max_bytes);
        LeaveCriticalSection(&esent_cs);
        return (res < 0) ? JET_wrnBufferTruncated : JET_errSuccess;
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_instance_info(unsigned long *pcinfo, void **ppinfo, BOOL wide)
{
    struct esent_instance *inst;
    unsigned long count = 0, i = 0;

    if (!pcinfo || !ppinfo)
        return JET_errInvalidParameter;

    *pcinfo = 0;
    *ppinfo = NULL;

    EnterCriticalSection(&esent_cs);
    LIST_FOR_EACH_ENTRY(inst, &g_instances, struct esent_instance, entry)
    {
        if (inst->initialized)
            count++;
    }

    if (count == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (wide)
    {
        JET_INSTANCE_INFO_W *arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(*arr));
        if (!arr)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        LIST_FOR_EACH_ENTRY(inst, &g_instances, struct esent_instance, entry)
        {
            if (!inst->initialized)
                continue;
            arr[i].hInstanceId = inst->id;
            arr[i].szInstanceName = esent_strdup_w(inst->name);
            i++;
        }
        *ppinfo = arr;
    }
    else
    {
        JET_INSTANCE_INFO_A *arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(*arr));
        if (!arr)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        LIST_FOR_EACH_ENTRY(inst, &g_instances, struct esent_instance, entry)
        {
            if (!inst->initialized)
                continue;
            arr[i].hInstanceId = inst->id;
            arr[i].szInstanceName = esent_wide_to_ansi(inst->name);
            i++;
        }
        *ppinfo = arr;
    }

    *pcinfo = count;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

/* =========================================================================
 * Sessions & Validation
 * ========================================================================= */

JET_ERR esent_validate_instance(JET_INSTANCE inst_id)
{
    struct esent_instance *inst;

    EnterCriticalSection(&esent_cs);
    inst = find_instance_locked(inst_id);
    LeaveCriticalSection(&esent_cs);
    return inst ? JET_errSuccess : JET_errInvalidInstance;
}

JET_ERR esent_validate_sesid(JET_SESID sesid)
{
    struct esent_session *ses;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    LeaveCriticalSection(&esent_cs);
    return ses ? JET_errSuccess : JET_errInvalidSesid;
}

JET_ERR esent_validate_dbid(JET_SESID sesid, JET_DBID dbid)
{
    struct esent_session *ses;
    struct esent_open_db *odb;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    LeaveCriticalSection(&esent_cs);
    return odb ? JET_errSuccess : JET_errInvalidDatabaseId;
}

JET_ERR esent_validate_tableid(JET_SESID sesid, JET_TABLEID tableid)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    LeaveCriticalSection(&esent_cs);
    return cur ? JET_errSuccess : JET_errInvalidTableId;
}

JET_ERR esent_begin_session(JET_INSTANCE inst_id, JET_SESID *psesid, const WCHAR *user, const WCHAR *pass)
{
    struct esent_instance *inst;
    struct esent_session *ses;

    if (!psesid)
        return JET_errInvalidParameter;

    *psesid = JET_sesidNil;

    EnterCriticalSection(&esent_cs);
    inst = find_instance_locked(inst_id);
    if (!inst)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidInstance;
    }
    if (!inst->initialized)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNotInitialized;
    }

    ses = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ses));
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }

    ses->id = g_next_ses_id++;
    ses->inst = inst;
    list_init(&ses->open_dbs);
    list_init(&ses->cursors);
    list_init(&ses->undo_log);
    list_init(&ses->ses_params);
    list_add_tail(&inst->sessions, &ses->entry);

    *psesid = ses->id;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_dup_session(JET_SESID sesid, JET_SESID *psesid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    JET_INSTANCE inst_id;

    if (!psesid)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    inst_id = ses->inst->id;
    LeaveCriticalSection(&esent_cs);

    return esent_begin_session(inst_id, psesid, NULL, NULL);
}

JET_ERR esent_end_session(JET_SESID sesid, JET_GRBIT grbit)
{
    struct esent_session *ses;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    list_remove(&ses->entry);
    free_session(ses);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_set_session_context(JET_SESID sesid, JET_API_PTR context)
{
    struct esent_session *ses;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    if (ses->context_set)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errSessionContextAlreadySet;
    }
    ses->context = context;
    ses->context_set = TRUE;
    ses->context_tid = GetCurrentThreadId();
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_reset_session_context(JET_SESID sesid)
{
    struct esent_session *ses;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    ses->context = 0;
    ses->context_set = FALSE;
    ses->context_tid = 0;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_set_session_param(JET_SESID sesid, unsigned long paramid, void *pv, unsigned long cb)
{
    struct esent_session *ses;
    JET_API_PTR val = 0;
    JET_ERR err;

    if (cb > 0 && !pv)
        return JET_errInvalidParameter;

    if (pv && cb >= sizeof(JET_API_PTR))
        memcpy(&val, pv, sizeof(JET_API_PTR));
    else if (pv && cb == sizeof(unsigned long))
    {
        unsigned long tmp = 0;
        memcpy(&tmp, pv, sizeof(tmp));
        val = tmp;
    }

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    err = set_param_in_list(&ses->ses_params, paramid, val, NULL);
    LeaveCriticalSection(&esent_cs);
    return err;
}

JET_ERR esent_get_session_param(JET_SESID sesid, unsigned long paramid, void *pv, unsigned long cb_max, unsigned long *pcb_actual)
{
    struct esent_session *ses;
    JET_API_PTR val = 0;
    const WCHAR *str = NULL;

    if (!pcb_actual && !pv)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    get_param_from_list(&ses->ses_params, paramid, &val, &str);
    LeaveCriticalSection(&esent_cs);

    if (pcb_actual)
        *pcb_actual = sizeof(JET_API_PTR);
    if (pv && cb_max >= sizeof(JET_API_PTR))
        memcpy(pv, &val, sizeof(JET_API_PTR));
    else if (pv && cb_max >= sizeof(unsigned long))
    {
        unsigned long tmp = (unsigned long)val;
        memcpy(pv, &tmp, sizeof(tmp));
    }
    return JET_errSuccess;
}

/* =========================================================================
 * Transactions
 * ========================================================================= */

JET_ERR esent_begin_transaction(JET_SESID sesid, JET_GRBIT grbit)
{
    struct esent_session *ses;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    if (ses->trx_level >= 16)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errTransTooDeep;
    }
    ses->trx_level++;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_commit_transaction(JET_SESID sesid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_undo_entry *u, *next;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    if (ses->trx_level == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNotInTransaction;
    }

    if (ses->trx_level == 1)
    {
        LIST_FOR_EACH_ENTRY_SAFE(u, next, &ses->undo_log, struct esent_undo_entry, entry)
        {
            list_remove(&u->entry);
            free_undo_entry(u);
        }
    }
    else
    {
        LIST_FOR_EACH_ENTRY(u, &ses->undo_log, struct esent_undo_entry, entry)
        {
            if (u->trx_level == ses->trx_level)
                u->trx_level = ses->trx_level - 1;
        }
    }
    ses->trx_level--;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_rollback(JET_SESID sesid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    unsigned long target;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    if (ses->trx_level == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNotInTransaction;
    }

    target = (grbit & JET_bitRollbackAll) ? 0 : (ses->trx_level - 1);
    rollback_session_locked(ses, target);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

/* =========================================================================
 * Databases
 * ========================================================================= */

JET_ERR esent_create_database(JET_SESID sesid, const WCHAR *filename, JET_DBID *pdbid,
                              unsigned long cpg_max, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_database *db;
    struct esent_open_db *odb;

    if (!filename || !filename[0] || !pdbid)
        return JET_errInvalidParameter;

    *pdbid = JET_dbidNil;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }

    db = find_db_by_name_locked(ses->inst, filename);
    if (db)
    {
        if (!(grbit & JET_bitDbOverwriteExisting))
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errDatabaseDuplicate;
        }
        list_remove(&db->entry);
        free_database(db);
    }

    db = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*db));
    if (!db)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }

    db->filename = esent_strdup_w(filename);
    if (!db->filename)
    {
        HeapFree(GetProcessHeap(), 0, db);
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    db->attached = TRUE;
    db->read_only = !!(grbit & JET_bitDbReadOnly);
    db->max_pages = cpg_max;
    db->cur_pages = 16;
    list_init(&db->tables);
    list_add_tail(&ses->inst->databases, &db->entry);

    odb = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*odb));
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    odb->dbid = g_next_db_id++;
    odb->db = db;
    odb->grbit = grbit;
    list_add_tail(&ses->open_dbs, &odb->entry);

    *pdbid = odb->dbid;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_attach_database(JET_SESID sesid, const WCHAR *filename, unsigned long cpg_max, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_database *db;

    if (!filename || !filename[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }

    db = find_db_by_name_locked(ses->inst, filename);
    if (db)
    {
        if (db->attached)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_wrnDatabaseAttached;
        }
        db->attached = TRUE;
        db->read_only = !!(grbit & JET_bitDbReadOnly);
        if (cpg_max)
            db->max_pages = cpg_max;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (GetFileAttributesW(filename) == INVALID_FILE_ATTRIBUTES)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errFileNotFound;
    }

    db = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*db));
    if (!db)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    db->filename = esent_strdup_w(filename);
    db->attached = TRUE;
    db->read_only = !!(grbit & JET_bitDbReadOnly);
    db->max_pages = cpg_max;
    db->cur_pages = 16;
    list_init(&db->tables);
    list_add_tail(&ses->inst->databases, &db->entry);

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_detach_database(JET_SESID sesid, const WCHAR *filename, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_database *db;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }

    if (!filename || !filename[0])
    {
        LIST_FOR_EACH_ENTRY(db, &ses->inst->databases, struct esent_database, entry)
            db->attached = FALSE;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    db = find_db_by_name_locked(ses->inst, filename);
    if (!db || !db->attached)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errDatabaseNotFound;
    }
    db->attached = FALSE;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_open_database(JET_SESID sesid, const WCHAR *filename, JET_DBID *pdbid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_database *db;
    struct esent_open_db *odb;

    if (!filename || !filename[0] || !pdbid)
        return JET_errInvalidParameter;

    *pdbid = JET_dbidNil;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }

    db = find_db_by_name_locked(ses->inst, filename);
    if (!db || !db->attached)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errDatabaseNotFound;
    }

    odb = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*odb));
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    odb->dbid = g_next_db_id++;
    odb->db = db;
    odb->grbit = grbit;
    list_add_tail(&ses->open_dbs, &odb->entry);

    *pdbid = odb->dbid;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_close_database(JET_SESID sesid, JET_DBID dbid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_open_db *odb;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }

    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    list_remove(&odb->entry);
    HeapFree(GetProcessHeap(), 0, odb);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_database_info(JET_SESID sesid, JET_DBID dbid, void *pv_result,
                                unsigned long cb_max, unsigned long info_level, BOOL wide)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    unsigned long val = 0;

    if (!pv_result)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }

    switch (info_level)
    {
    case JET_DbInfoFilename:
    {
        int res = wide ? esent_copy_wide_to_wide(odb->db->filename, pv_result, cb_max)
                       : esent_copy_wide_to_ansi(odb->db->filename, pv_result, cb_max);
        LeaveCriticalSection(&esent_cs);
        return (res < 0) ? JET_errBufferTooSmall : JET_errSuccess;
    }
    case JET_DbInfoConnect:
    {
        int res = wide ? esent_copy_wide_to_wide(L"", pv_result, cb_max)
                       : esent_copy_wide_to_ansi(L"", pv_result, cb_max);
        LeaveCriticalSection(&esent_cs);
        return (res < 0) ? JET_errBufferTooSmall : JET_errSuccess;
    }
    case JET_DbInfoPageSize:
        val = 4096;
        break;
    case JET_DbInfoFilesize:
    case JET_DbInfoSpaceOwned:
        val = odb->db->cur_pages;
        break;
    case JET_DbInfoSpaceAvailable:
        val = 4;
        break;
    case JET_DbInfoVersion:
        val = ESENT_VERSION_VALUE;
        break;
    case JET_DbInfoTransactions:
        val = 1;
        break;
    case JET_DbInfoOptions:
        val = odb->grbit;
        break;
    case JET_DbInfoDBInUse:
        val = 1;
        break;
    default:
        val = 0;
        break;
    }

    LeaveCriticalSection(&esent_cs);
    if (cb_max < sizeof(unsigned long))
        return JET_errBufferTooSmall;
    *(unsigned long *)pv_result = val;
    return JET_errSuccess;
}

JET_ERR esent_get_database_file_info(const WCHAR *filename, void *pv_result,
                                     unsigned long cb_max, unsigned long info_level, BOOL wide)
{
    struct esent_instance *inst;
    struct esent_database *db = NULL;

    if (!filename || !filename[0] || !pv_result)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    LIST_FOR_EACH_ENTRY(inst, &g_instances, struct esent_instance, entry)
    {
        db = find_db_by_name_locked(inst, filename);
        if (db)
            break;
    }
    LeaveCriticalSection(&esent_cs);

    if (!db && GetFileAttributesW(filename) == INVALID_FILE_ATTRIBUTES)
        return JET_errFileNotFound;

    if (info_level == JET_DbInfoPageSize)
    {
        if (cb_max < sizeof(unsigned long))
            return JET_errBufferTooSmall;
        *(unsigned long *)pv_result = 4096;
        return JET_errSuccess;
    }
    if (info_level == JET_DbInfoFilesize)
    {
        if (cb_max >= sizeof(unsigned __int64))
        {
            *(unsigned __int64 *)pv_result = (unsigned __int64)(db ? db->cur_pages : 16) * 4096ULL;
            return JET_errSuccess;
        }
        return JET_errBufferTooSmall;
    }
    if (cb_max >= sizeof(unsigned long))
        *(unsigned long *)pv_result = 0;
    return JET_errSuccess;
}

JET_ERR esent_grow_database(JET_SESID sesid, JET_DBID dbid, unsigned long cpg_desired, unsigned long *pcpg_actual)
{
    struct esent_session *ses;
    struct esent_open_db *odb;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    if (cpg_desired > odb->db->cur_pages)
        odb->db->cur_pages = cpg_desired;
    if (pcpg_actual)
        *pcpg_actual = odb->db->cur_pages;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_max_database_size(JET_SESID sesid, JET_DBID dbid, unsigned long *pcpg, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_open_db *odb;

    if (!pcpg)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    *pcpg = odb->db->max_pages;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_set_max_database_size(JET_SESID sesid, JET_DBID dbid, unsigned long cpg, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_open_db *odb;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    odb->db->max_pages = cpg;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

/* =========================================================================
 * Tables & Cursors
 * ========================================================================= */

static struct esent_cursor *alloc_cursor_locked(struct esent_session *ses, struct esent_database *db,
                                                struct esent_table_def *tbl, BOOL owns_table, JET_GRBIT grbit)
{
    struct esent_cursor *cur;

    cur = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*cur));
    if (!cur)
        return NULL;
    cur->id = g_next_table_id++;
    cur->ses = ses;
    cur->db = db;
    cur->table = tbl;
    cur->owns_table = owns_table;
    cur->open_grbit = grbit;
    cur->current_index = find_index_by_name_locked(tbl, NULL);
    cur->before_first = TRUE;
    list_init(&cur->pending_values);
    list_add_tail(&ses->cursors, &cur->entry);
    return cur;
}

JET_ERR esent_create_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *name,
                           unsigned long pages, unsigned long density, JET_TABLEID *ptableid)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    struct esent_table_def *tbl;
    struct esent_cursor *cur;

    if (!name || !name[0] || !ptableid)
        return JET_errInvalidParameter;

    *ptableid = JET_tableidNil;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    if (find_table_by_name_locked(odb->db, name))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errTableDuplicate;
    }

    tbl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*tbl));
    if (!tbl)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    tbl->name = esent_strdup_w(name);
    tbl->next_colid = 1;
    tbl->next_bookmark = 1;
    list_init(&tbl->columns);
    list_init(&tbl->indexes);
    list_init(&tbl->records);
    list_add_tail(&odb->db->tables, &tbl->entry);

    cur = alloc_cursor_locked(ses, odb->db, tbl, FALSE, 0);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    *ptableid = cur->id;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_open_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *name,
                         const void *pv_params, unsigned long cb_params, JET_GRBIT grbit, JET_TABLEID *ptableid)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    struct esent_table_def *tbl;
    struct esent_cursor *cur;

    if (!name || !name[0] || !ptableid)
        return JET_errInvalidParameter;

    *ptableid = JET_tableidNil;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    tbl = find_table_by_name_locked(odb->db, name);
    if (!tbl)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errObjectNotFound;
    }

    cur = alloc_cursor_locked(ses, odb->db, tbl, FALSE, grbit);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    /* Position on first record if any */
    {
        struct esent_record **arr = NULL;
        unsigned long cnt = collect_sorted_records(cur, &arr);
        if (cnt > 0)
        {
            cur->current_rec = arr[0];
            cur->before_first = FALSE;
        }
        HeapFree(GetProcessHeap(), 0, arr);
    }

    *ptableid = cur->id;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_close_table(JET_SESID sesid, JET_TABLEID tableid)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    list_remove(&cur->entry);
    free_cursor(cur);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_delete_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *name, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    struct esent_table_def *tbl;

    if (!name || !name[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    tbl = find_table_by_name_locked(odb->db, name);
    if (!tbl)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errObjectNotFound;
    }
    list_remove(&tbl->entry);
    free_table_def(tbl);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_rename_table(JET_SESID sesid, JET_DBID dbid, const WCHAR *old_name, const WCHAR *new_name)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    struct esent_table_def *tbl;
    WCHAR *copy;

    if (!old_name || !old_name[0] || !new_name || !new_name[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    tbl = find_table_by_name_locked(odb->db, old_name);
    if (!tbl)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errObjectNotFound;
    }
    if (find_table_by_name_locked(odb->db, new_name))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errTableDuplicate;
    }
    copy = esent_strdup_w(new_name);
    if (!copy)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    HeapFree(GetProcessHeap(), 0, tbl->name);
    tbl->name = copy;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_dup_cursor(JET_SESID sesid, JET_TABLEID tableid, JET_TABLEID *ptableid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur, *dup;

    if (!ptableid)
        return JET_errInvalidParameter;

    *ptableid = JET_tableidNil;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    dup = alloc_cursor_locked(ses, cur->db, cur->table, FALSE, cur->open_grbit);
    if (!dup)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    dup->current_index = cur->current_index;
    dup->current_rec = cur->current_rec;
    dup->before_first = cur->before_first;
    dup->after_last = cur->after_last;

    *ptableid = dup->id;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_open_temp_table(JET_SESID sesid, const JET_COLUMNDEF *cols, unsigned long ccol,
                              JET_GRBIT grbit, JET_TABLEID *ptableid, JET_COLUMNID *pcolids)
{
    struct esent_session *ses;
    struct esent_table_def *tbl;
    struct esent_cursor *cur;
    struct esent_index_def *idx = NULL;
    unsigned long i;

    if (!ptableid || (ccol > 0 && (!cols || !pcolids)))
        return JET_errInvalidParameter;

    *ptableid = JET_tableidNil;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }

    tbl = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*tbl));
    if (!tbl)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    tbl->name = esent_strdup_w(L"TempTable");
    tbl->is_temp = TRUE;
    tbl->next_colid = 1;
    tbl->next_bookmark = 1;
    list_init(&tbl->columns);
    list_init(&tbl->indexes);
    list_init(&tbl->records);

    for (i = 0; i < ccol; i++)
    {
        struct esent_column_def *col = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*col));
        WCHAR cname[32];
        if (!col)
        {
            free_table_def(tbl);
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        col->columnid = tbl->next_colid++;
        cname[0] = 'C';
        cname[1] = (WCHAR)('0' + ((i / 100) % 10));
        cname[2] = (WCHAR)('0' + ((i / 10) % 10));
        cname[3] = (WCHAR)('0' + (i % 10));
        cname[4] = 0;
        col->name = esent_strdup_w(cname);
        col->coltyp = cols[i].coltyp;
        col->cb_max = cols[i].cbMax;
        col->cp = cols[i].cp;
        col->grbit = cols[i].grbit;
        col->autoinc_next = 1;
        list_add_tail(&tbl->columns, &col->entry);
        pcolids[i] = col->columnid;

        if (cols[i].grbit & JET_bitColumnTTKey)
        {
            if (!idx)
            {
                idx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*idx));
                if (idx)
                {
                    idx->name = esent_strdup_w(L"Primary");
                    idx->is_primary = TRUE;
                    list_add_tail(&tbl->indexes, &idx->entry);
                }
            }
            if (idx && idx->num_cols < ESENT_MAX_KEY_COLS)
            {
                idx->cols[idx->num_cols].columnid = col->columnid;
                idx->cols[idx->num_cols].descending = !!(cols[i].grbit & JET_bitColumnTTDescending);
                idx->num_cols++;
            }
        }
    }

    cur = alloc_cursor_locked(ses, NULL, tbl, TRUE, grbit);
    if (!cur)
    {
        free_table_def(tbl);
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }

    *ptableid = cur->id;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

/* =========================================================================
 * Columns
 * ========================================================================= */

JET_ERR esent_add_column(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *name,
                         const JET_COLUMNDEF *coldef, const void *def_val, unsigned long cb_def,
                         JET_COLUMNID *pcolid)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_column_def *col;

    if (!name || !name[0] || !coldef || !pcolid)
        return JET_errInvalidParameter;

    if (coldef->coltyp == JET_coltypNil || coldef->coltyp >= JET_coltypMax)
        return JET_errInvalidColumnType;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (find_column_by_name_locked(cur->table, name))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errColumnDuplicate;
    }

    col = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*col));
    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    col->columnid = cur->table->next_colid++;
    col->name = esent_strdup_w(name);
    col->coltyp = coldef->coltyp;
    col->cb_max = coldef->cbMax;
    col->cp = coldef->cp;
    col->grbit = coldef->grbit;
    col->autoinc_next = 1;
    if (def_val && cb_def > 0)
    {
        col->default_val = HeapAlloc(GetProcessHeap(), 0, cb_def);
        if (!col->default_val)
        {
            HeapFree(GetProcessHeap(), 0, col->name);
            HeapFree(GetProcessHeap(), 0, col);
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        memcpy(col->default_val, def_val, cb_def);
        col->default_len = cb_def;
    }

    list_add_tail(&cur->table->columns, &col->entry);
    *pcolid = col->columnid;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_delete_column(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *name, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_column_def *col;

    if (!name || !name[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    col = find_column_by_name_locked(cur->table, name);
    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errColumnNotFound;
    }
    list_remove(&col->entry);
    HeapFree(GetProcessHeap(), 0, col->name);
    HeapFree(GetProcessHeap(), 0, col->default_val);
    HeapFree(GetProcessHeap(), 0, col);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_rename_column(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *old_name,
                            const WCHAR *new_name, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_column_def *col;
    WCHAR *copy;

    if (!old_name || !old_name[0] || !new_name || !new_name[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    col = find_column_by_name_locked(cur->table, old_name);
    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errColumnNotFound;
    }
    if (find_column_by_name_locked(cur->table, new_name))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errColumnDuplicate;
    }
    copy = esent_strdup_w(new_name);
    if (!copy)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    HeapFree(GetProcessHeap(), 0, col->name);
    col->name = copy;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_set_column_default(JET_SESID sesid, JET_DBID dbid, const WCHAR *table_name,
                                 const WCHAR *col_name, const void *data, unsigned long cb_data, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    struct esent_table_def *tbl;
    struct esent_column_def *col;
    BYTE *copy = NULL;

    if (!table_name || !table_name[0] || !col_name || !col_name[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    odb = find_open_db_locked(ses, dbid);
    if (!odb)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidDatabaseId;
    }
    tbl = find_table_by_name_locked(odb->db, table_name);
    if (!tbl)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errObjectNotFound;
    }
    col = find_column_by_name_locked(tbl, col_name);
    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errColumnNotFound;
    }
    if (data && cb_data > 0)
    {
        copy = HeapAlloc(GetProcessHeap(), 0, cb_data);
        if (!copy)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        memcpy(copy, data, cb_data);
    }
    HeapFree(GetProcessHeap(), 0, col->default_val);
    col->default_val = copy;
    col->default_len = copy ? cb_data : 0;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

static JET_ERR fill_column_info_locked(struct esent_table_def *tbl, struct esent_column_def *col,
                                       void *pv_result, unsigned long cb_max,
                                       unsigned long info_level, BOOL wide)
{
    if (info_level == JET_ColInfo || info_level == JET_ColInfoByColid)
    {
        JET_COLUMNDEF *def = pv_result;
        if (cb_max < sizeof(*def))
            return JET_errBufferTooSmall;
        memset(def, 0, sizeof(*def));
        def->cbStruct = sizeof(*def);
        def->columnid = col->columnid;
        def->coltyp = col->coltyp;
        def->cp = col->cp;
        def->cbMax = col->cb_max;
        def->grbit = col->grbit;
        return JET_errSuccess;
    }

    if (info_level == JET_ColInfoBase)
    {
        if (wide)
        {
            JET_COLUMNBASE_W *base = pv_result;
            if (cb_max < sizeof(*base))
                return JET_errBufferTooSmall;
            memset(base, 0, sizeof(*base));
            base->cbStruct = sizeof(*base);
            base->columnid = col->columnid;
            base->coltyp = col->coltyp;
            base->cp = col->cp;
            base->cbMax = col->cb_max;
            base->grbit = col->grbit;
            esent_copy_wide_to_wide(tbl->name, base->szBaseTableName, sizeof(base->szBaseTableName));
            esent_copy_wide_to_wide(col->name, base->szBaseColumnName, sizeof(base->szBaseColumnName));
        }
        else
        {
            JET_COLUMNBASE_A *base = pv_result;
            if (cb_max < sizeof(*base))
                return JET_errBufferTooSmall;
            memset(base, 0, sizeof(*base));
            base->cbStruct = sizeof(*base);
            base->columnid = col->columnid;
            base->coltyp = col->coltyp;
            base->cp = col->cp;
            base->cbMax = col->cb_max;
            base->grbit = col->grbit;
            esent_copy_wide_to_ansi(tbl->name, base->szBaseTableName, sizeof(base->szBaseTableName));
            esent_copy_wide_to_ansi(col->name, base->szBaseColumnName, sizeof(base->szBaseColumnName));
        }
        return JET_errSuccess;
    }

    return JET_errInvalidParameter;
}

JET_ERR esent_get_table_column_info(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *col_name,
                                    const JET_COLUMNID *pcolid, void *pv_result, unsigned long cb_max,
                                    unsigned long info_level, BOOL wide)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_column_def *col;
    JET_ERR err;

    if (!pv_result)
        return JET_errInvalidParameter;

    if (info_level == JET_ColInfoList || info_level == JET_ColInfoListCompact || info_level == JET_ColInfoListSortColumnid)
    {
        JET_COLUMNLIST *list_out = pv_result;
        JET_COLUMNDEF defs[5];
        JET_COLUMNID ids[5];
        JET_TABLEID ttid;
        unsigned long cnt = 0;

        if (cb_max < sizeof(*list_out))
            return JET_errBufferTooSmall;

        memset(defs, 0, sizeof(defs));
        defs[0].cbStruct = sizeof(JET_COLUMNDEF); defs[0].coltyp = JET_coltypText; defs[0].cbMax = 256;
        defs[1].cbStruct = sizeof(JET_COLUMNDEF); defs[1].coltyp = JET_coltypUnsignedLong; defs[1].cbMax = 4;
        defs[2].cbStruct = sizeof(JET_COLUMNDEF); defs[2].coltyp = JET_coltypUnsignedLong; defs[2].cbMax = 4;
        defs[3].cbStruct = sizeof(JET_COLUMNDEF); defs[3].coltyp = JET_coltypUnsignedLong; defs[3].cbMax = 4;
        defs[4].cbStruct = sizeof(JET_COLUMNDEF); defs[4].coltyp = JET_coltypUnsignedLong; defs[4].cbMax = 4;

        err = esent_open_temp_table(sesid, defs, 5, 0, &ttid, ids);
        if (err != JET_errSuccess)
            return err;

        EnterCriticalSection(&esent_cs);
        ses = find_session_locked(sesid);
        cur = ses ? find_cursor_locked(ses, tableid) : NULL;
        if (!cur)
        {
            LeaveCriticalSection(&esent_cs);
            esent_close_table(sesid, ttid);
            return JET_errInvalidTableId;
        }
        LIST_FOR_EACH_ENTRY(col, &cur->table->columns, struct esent_column_def, entry)
        {
            struct esent_cursor *tcur = find_cursor_locked(ses, ttid);
            struct esent_record *rec = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rec));
            if (rec && tcur)
            {
                struct esent_col_value *v;
                rec->bookmark_id = tcur->table->next_bookmark++;
                list_init(&rec->values);

                v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
                if (v)
                {
                    v->columnid = ids[0];
                    v->itag = 1;
                    if (wide)
                    {
                        v->len = (unsigned long)(lstrlenW(col->name) * sizeof(WCHAR));
                        v->data = HeapAlloc(GetProcessHeap(), 0, v->len + sizeof(WCHAR));
                        if (v->data) memcpy(v->data, col->name, v->len);
                    }
                    else
                    {
                        char *ansi = esent_wide_to_ansi(col->name);
                        v->len = ansi ? (unsigned long)strlen(ansi) : 0;
                        v->data = (BYTE *)ansi;
                    }
                    list_add_tail(&rec->values, &v->entry);
                }
                {
                    unsigned long vals[4];
                    unsigned long k;
                    vals[0] = col->columnid;
                    vals[1] = col->coltyp;
                    vals[2] = col->cb_max;
                    vals[3] = col->grbit;
                    for (k = 0; k < 4; k++)
                    {
                        v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
                        if (v)
                        {
                            v->columnid = ids[k + 1];
                            v->itag = 1;
                            v->len = sizeof(unsigned long);
                            v->data = HeapAlloc(GetProcessHeap(), 0, sizeof(unsigned long));
                            if (v->data) memcpy(v->data, &vals[k], sizeof(unsigned long));
                            list_add_tail(&rec->values, &v->entry);
                        }
                    }
                }
                list_add_tail(&tcur->table->records, &rec->entry);
                cnt++;
            }
        }
        LeaveCriticalSection(&esent_cs);

        memset(list_out, 0, sizeof(*list_out));
        list_out->cbStruct = sizeof(*list_out);
        list_out->tableid = ttid;
        list_out->cRecord = cnt;
        list_out->columnidcolumnname = ids[0];
        list_out->columnidcolumnid = ids[1];
        list_out->columnidcoltyp = ids[2];
        list_out->columnidcbMax = ids[3];
        list_out->columnidgrbit = ids[4];
        return JET_errSuccess;
    }

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (info_level == JET_ColInfoByColid && pcolid)
        col = find_column_by_id_locked(cur->table, *pcolid);
    else
        col = find_column_by_name_locked(cur->table, col_name);

    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errColumnNotFound;
    }

    err = fill_column_info_locked(cur->table, col, pv_result, cb_max, info_level, wide);
    LeaveCriticalSection(&esent_cs);
    return err;
}

JET_ERR esent_get_column_info(JET_SESID sesid, JET_DBID dbid, const WCHAR *table_name,
                              const WCHAR *col_name, void *pv_result, unsigned long cb_max,
                              unsigned long info_level, BOOL wide)
{
    JET_TABLEID tid;
    JET_ERR err;

    if (!table_name || !table_name[0] || !pv_result)
        return JET_errInvalidParameter;

    err = esent_open_table(sesid, dbid, table_name, NULL, 0, 0, &tid);
    if (err != JET_errSuccess)
        return err;

    err = esent_get_table_column_info(sesid, tid, col_name, NULL, pv_result, cb_max, info_level, wide);
    esent_close_table(sesid, tid);
    return err;
}

/* =========================================================================
 * Indexes
 * ========================================================================= */

JET_ERR esent_create_index(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name,
                           JET_GRBIT grbit, const WCHAR *sz_key, unsigned long cb_key_chars,
                           unsigned long density)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_index_def *idx;
    const WCHAR *p;
    unsigned long pos = 0;

    if (!index_name || !index_name[0] || !sz_key || cb_key_chars == 0)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (find_index_by_name_locked(cur->table, index_name))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errIndexDuplicate;
    }
    if ((grbit & JET_bitIndexPrimary) && find_index_by_name_locked(cur->table, NULL))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errIndexHasPrimary;
    }

    idx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*idx));
    if (!idx)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errOutOfMemory;
    }
    idx->name = esent_strdup_w(index_name);
    idx->grbit = grbit;
    idx->is_primary = !!(grbit & JET_bitIndexPrimary);
    idx->key_desc = HeapAlloc(GetProcessHeap(), 0, (cb_key_chars + 2) * sizeof(WCHAR));
    if (idx->key_desc)
    {
        memcpy(idx->key_desc, sz_key, cb_key_chars * sizeof(WCHAR));
        idx->key_desc[cb_key_chars] = 0;
        idx->key_desc[cb_key_chars + 1] = 0;
        idx->key_desc_chars = cb_key_chars;
    }

    /* Parse double-NUL terminated "+Col1\0-Col2\0\0" */
    p = sz_key;
    while (pos < cb_key_chars && p[pos] != 0 && idx->num_cols < ESENT_MAX_KEY_COLS)
    {
        BOOL desc = FALSE;
        const WCHAR *cname;
        struct esent_column_def *col;

        if (p[pos] == '+' || p[pos] == '-')
        {
            desc = (p[pos] == '-');
            pos++;
        }
        cname = p + pos;
        col = find_column_by_name_locked(cur->table, cname);
        if (!col)
        {
            HeapFree(GetProcessHeap(), 0, idx->name);
            HeapFree(GetProcessHeap(), 0, idx->key_desc);
            HeapFree(GetProcessHeap(), 0, idx);
            LeaveCriticalSection(&esent_cs);
            return JET_errColumnNotFound;
        }
        idx->cols[idx->num_cols].columnid = col->columnid;
        idx->cols[idx->num_cols].descending = desc;
        idx->num_cols++;

        while (pos < cb_key_chars && p[pos] != 0)
            pos++;
        pos++; /* skip NUL */
    }

    list_add_tail(&cur->table->indexes, &idx->entry);
    if (idx->is_primary && !cur->current_index)
        cur->current_index = idx;

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_delete_index(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_index_def *idx;

    if (!index_name || !index_name[0])
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    idx = find_index_by_name_locked(cur->table, index_name);
    if (!idx)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errIndexNotFound;
    }
    if (cur->current_index == idx)
        cur->current_index = NULL;
    list_remove(&idx->entry);
    HeapFree(GetProcessHeap(), 0, idx->name);
    HeapFree(GetProcessHeap(), 0, idx->key_desc);
    HeapFree(GetProcessHeap(), 0, idx);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_current_index(JET_SESID sesid, JET_TABLEID tableid, void *buf, unsigned long cb_max, BOOL wide)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    const WCHAR *name;
    int res;

    if (!buf)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    name = cur->current_index ? cur->current_index->name : L"";
    res = wide ? esent_copy_wide_to_wide(name, buf, cb_max)
               : esent_copy_wide_to_ansi(name, buf, cb_max);
    LeaveCriticalSection(&esent_cs);
    return (res < 0) ? JET_wrnBufferTruncated : JET_errSuccess;
}

JET_ERR esent_set_current_index(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_index_def *idx;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (!index_name || !index_name[0])
    {
        cur->current_index = find_index_by_name_locked(cur->table, NULL);
    }
    else
    {
        idx = find_index_by_name_locked(cur->table, index_name);
        if (!idx)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errIndexNotFound;
        }
        cur->current_index = idx;
    }

    cur->has_range = FALSE;
    free_key_segs(cur->range_segs, &cur->num_range_segs);
    cur->key_made = FALSE;
    free_key_segs(cur->key_segs, &cur->num_key_segs);

    if (!(grbit & 0x00000001)) /* JET_bitNoMove */
    {
        struct esent_record **arr = NULL;
        unsigned long cnt = collect_sorted_records(cur, &arr);
        if (cnt > 0)
        {
            cur->current_rec = arr[0];
            cur->before_first = FALSE;
            cur->after_last = FALSE;
        }
        else
        {
            cur->current_rec = NULL;
            cur->before_first = TRUE;
            cur->after_last = FALSE;
        }
        HeapFree(GetProcessHeap(), 0, arr);
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_table_index_info(JET_SESID sesid, JET_TABLEID tableid, const WCHAR *index_name,
                                   void *pv_result, unsigned long cb_max, unsigned long info_level, BOOL wide)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_index_def *idx;
    unsigned long cnt = 0;

    if (!pv_result)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (info_level == JET_IdxInfoCount)
    {
        if (cb_max < sizeof(unsigned long))
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errBufferTooSmall;
        }
        LIST_FOR_EACH_ENTRY(idx, &cur->table->indexes, struct esent_index_def, entry)
            cnt++;
        *(unsigned long *)pv_result = cnt;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (index_name && index_name[0])
    {
        idx = find_index_by_name_locked(cur->table, index_name);
        if (!idx)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errIndexNotFound;
        }
    }

    if (info_level == JET_IdxInfoKeyMost)
    {
        if (cb_max < sizeof(unsigned long))
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errBufferTooSmall;
        }
        *(unsigned long *)pv_result = JET_cbKeyMost;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (info_level == JET_IdxInfoList || info_level == JET_IdxInfo)
    {
        JET_INDEXLIST *list_out = pv_result;
        JET_COLUMNDEF defs[2];
        JET_COLUMNID ids[2];
        JET_TABLEID ttid;
        JET_ERR err;

        LeaveCriticalSection(&esent_cs);
        if (cb_max < sizeof(*list_out))
            return JET_errBufferTooSmall;

        memset(defs, 0, sizeof(defs));
        defs[0].cbStruct = sizeof(JET_COLUMNDEF); defs[0].coltyp = JET_coltypText; defs[0].cbMax = 256;
        defs[1].cbStruct = sizeof(JET_COLUMNDEF); defs[1].coltyp = JET_coltypUnsignedLong; defs[1].cbMax = 4;
        err = esent_open_temp_table(sesid, defs, 2, 0, &ttid, ids);
        if (err != JET_errSuccess)
            return err;

        memset(list_out, 0, sizeof(*list_out));
        list_out->cbStruct = sizeof(*list_out);
        list_out->tableid = ttid;
        list_out->columnidindexname = ids[0];
        list_out->columnidgrbitIndex = ids[1];
        return JET_errSuccess;
    }

    LeaveCriticalSection(&esent_cs);
    if (cb_max >= sizeof(unsigned long))
        *(unsigned long *)pv_result = 0;
    return JET_errSuccess;
}

JET_ERR esent_get_index_info(JET_SESID sesid, JET_DBID dbid, const WCHAR *table_name,
                             const WCHAR *index_name, void *pv_result, unsigned long cb_max,
                             unsigned long info_level, BOOL wide)
{
    JET_TABLEID tid;
    JET_ERR err;

    if (!table_name || !table_name[0] || !pv_result)
        return JET_errInvalidParameter;

    err = esent_open_table(sesid, dbid, table_name, NULL, 0, 0, &tid);
    if (err != JET_errSuccess)
        return err;

    err = esent_get_table_index_info(sesid, tid, index_name, pv_result, cb_max, info_level, wide);
    esent_close_table(sesid, tid);
    return err;
}

JET_ERR esent_get_table_info(JET_SESID sesid, JET_TABLEID tableid, void *pv_result,
                             unsigned long cb_max, unsigned long info_level, BOOL wide)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    if (!pv_result)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    switch (info_level)
    {
    case JET_TblInfo:
    {
        JET_OBJECTINFO *oi = pv_result;
        struct esent_record *r;
        unsigned long cnt = 0;

        if (cb_max < sizeof(*oi))
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errBufferTooSmall;
        }
        LIST_FOR_EACH_ENTRY(r, &cur->table->records, struct esent_record, entry)
        {
            if (!r->deleted)
                cnt++;
        }
        memset(oi, 0, sizeof(*oi));
        oi->cbStruct = sizeof(*oi);
        oi->objtyp = JET_objtypTable;
        oi->cRecord = cnt;
        oi->cPage = 1;
        break;
    }
    case JET_TblInfoName:
    {
        int res = wide ? esent_copy_wide_to_wide(cur->table->name, pv_result, cb_max)
                       : esent_copy_wide_to_ansi(cur->table->name, pv_result, cb_max);
        LeaveCriticalSection(&esent_cs);
        return (res < 0) ? JET_errBufferTooSmall : JET_errSuccess;
    }
    case JET_TblInfoDbid:
        if (cb_max < sizeof(JET_DBID))
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errBufferTooSmall;
        }
        {
            struct esent_open_db *odb;
            JET_DBID found = JET_dbidNil;
            LIST_FOR_EACH_ENTRY(odb, &ses->open_dbs, struct esent_open_db, entry)
            {
                if (odb->db == cur->db)
                {
                    found = odb->dbid;
                    break;
                }
            }
            *(JET_DBID *)pv_result = found;
        }
        break;
    default:
        if (cb_max >= sizeof(unsigned long))
            *(unsigned long *)pv_result = 0;
        break;
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_object_info(JET_SESID sesid, JET_DBID dbid, JET_OBJTYP objtyp,
                              const WCHAR *container, const WCHAR *obj_name,
                              void *pv_result, unsigned long cb_max, unsigned long info_level, BOOL wide)
{
    struct esent_session *ses;
    struct esent_open_db *odb;
    struct esent_table_def *tbl;

    if (!pv_result)
        return JET_errInvalidParameter;

    if (info_level == JET_ObjInfo || info_level == JET_ObjInfoNoStats)
    {
        JET_OBJECTINFO *oi = pv_result;
        struct esent_record *r;
        unsigned long cnt = 0;

        if (!obj_name || !obj_name[0])
            return JET_errInvalidParameter;
        if (cb_max < sizeof(*oi))
            return JET_errBufferTooSmall;

        EnterCriticalSection(&esent_cs);
        ses = find_session_locked(sesid);
        if (!ses)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errInvalidSesid;
        }
        odb = find_open_db_locked(ses, dbid);
        if (!odb)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errInvalidDatabaseId;
        }
        tbl = find_table_by_name_locked(odb->db, obj_name);
        if (!tbl)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errObjectNotFound;
        }
        LIST_FOR_EACH_ENTRY(r, &tbl->records, struct esent_record, entry)
        {
            if (!r->deleted)
                cnt++;
        }
        LeaveCriticalSection(&esent_cs);

        memset(oi, 0, sizeof(*oi));
        oi->cbStruct = sizeof(*oi);
        oi->objtyp = JET_objtypTable;
        oi->cRecord = cnt;
        oi->cPage = 1;
        return JET_errSuccess;
    }

    if (info_level == JET_ObjInfoList || info_level == JET_ObjInfoListNoStats)
    {
        JET_OBJECTLIST *ol = pv_result;
        JET_COLUMNDEF defs[2];
        JET_COLUMNID ids[2];
        JET_TABLEID ttid;
        JET_ERR err;
        unsigned long cnt = 0;

        if (cb_max < sizeof(*ol))
            return JET_errBufferTooSmall;

        memset(defs, 0, sizeof(defs));
        defs[0].cbStruct = sizeof(JET_COLUMNDEF); defs[0].coltyp = JET_coltypText; defs[0].cbMax = 256;
        defs[1].cbStruct = sizeof(JET_COLUMNDEF); defs[1].coltyp = JET_coltypUnsignedLong; defs[1].cbMax = 4;

        err = esent_open_temp_table(sesid, defs, 2, 0, &ttid, ids);
        if (err != JET_errSuccess)
            return err;

        EnterCriticalSection(&esent_cs);
        ses = find_session_locked(sesid);
        odb = ses ? find_open_db_locked(ses, dbid) : NULL;
        if (!odb)
        {
            LeaveCriticalSection(&esent_cs);
            esent_close_table(sesid, ttid);
            return ses ? JET_errInvalidDatabaseId : JET_errInvalidSesid;
        }
        LIST_FOR_EACH_ENTRY(tbl, &odb->db->tables, struct esent_table_def, entry)
        {
            struct esent_cursor *tcur = find_cursor_locked(ses, ttid);
            struct esent_record *rec = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rec));
            if (rec && tcur)
            {
                struct esent_col_value *v;
                unsigned long ot = JET_objtypTable;
                rec->bookmark_id = tcur->table->next_bookmark++;
                list_init(&rec->values);

                v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
                if (v)
                {
                    v->columnid = ids[0];
                    v->itag = 1;
                    if (wide)
                    {
                        v->len = (unsigned long)(lstrlenW(tbl->name) * sizeof(WCHAR));
                        v->data = HeapAlloc(GetProcessHeap(), 0, v->len + sizeof(WCHAR));
                        if (v->data) memcpy(v->data, tbl->name, v->len);
                    }
                    else
                    {
                        char *ansi = esent_wide_to_ansi(tbl->name);
                        v->len = ansi ? (unsigned long)strlen(ansi) : 0;
                        v->data = (BYTE *)ansi;
                    }
                    list_add_tail(&rec->values, &v->entry);
                }
                v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
                if (v)
                {
                    v->columnid = ids[1];
                    v->itag = 1;
                    v->len = sizeof(ot);
                    v->data = HeapAlloc(GetProcessHeap(), 0, sizeof(ot));
                    if (v->data) memcpy(v->data, &ot, sizeof(ot));
                    list_add_tail(&rec->values, &v->entry);
                }
                list_add_tail(&tcur->table->records, &rec->entry);
                cnt++;
            }
        }
        LeaveCriticalSection(&esent_cs);

        memset(ol, 0, sizeof(*ol));
        ol->cbStruct = sizeof(*ol);
        ol->tableid = ttid;
        ol->cRecord = cnt;
        ol->columnidobjectname = ids[0];
        ol->columnidobjtyp = ids[1];
        return JET_errSuccess;
    }

    return JET_errInvalidParameter;
}

/* =========================================================================
 * Record DML (PrepareUpdate / SetColumn / RetrieveColumn / Update / Delete)
 * ========================================================================= */

JET_ERR esent_prepare_update(JET_SESID sesid, JET_TABLEID tableid, unsigned long prep)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (prep == JET_prepCancel)
    {
        if (!cur->in_update)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errUpdateNotPrepared;
        }
        free_col_values(&cur->pending_values);
        cur->in_update = FALSE;
        cur->update_target = NULL;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (cur->in_update)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errAlreadyPrepared;
    }

    free_col_values(&cur->pending_values);

    switch (prep)
    {
    case JET_prepInsert:
        cur->update_target = NULL;
        /* Populate autoincrement columns */
        {
            struct esent_column_def *col;
            LIST_FOR_EACH_ENTRY(col, &cur->table->columns, struct esent_column_def, entry)
            {
                if (col->grbit & JET_bitColumnAutoincrement)
                {
                    struct esent_col_value *v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
                    if (v)
                    {
                        v->columnid = col->columnid;
                        v->itag = 1;
                        if (col->coltyp == JET_coltypLongLong)
                        {
                            LONGLONG val = col->autoinc_next++;
                            v->len = sizeof(val);
                            v->data = HeapAlloc(GetProcessHeap(), 0, sizeof(val));
                            if (v->data) memcpy(v->data, &val, sizeof(val));
                        }
                        else
                        {
                            LONG val = (LONG)(col->autoinc_next++);
                            v->len = sizeof(val);
                            v->data = HeapAlloc(GetProcessHeap(), 0, sizeof(val));
                            if (v->data) memcpy(v->data, &val, sizeof(val));
                        }
                        list_add_tail(&cur->pending_values, &v->entry);
                    }
                }
            }
        }
        break;

    case JET_prepReplace:
    case JET_prepReplaceNoLock:
        if (!cur->current_rec || cur->current_rec->deleted)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errNoCurrentRecord;
        }
        cur->update_target = cur->current_rec;
        clone_col_values(&cur->pending_values, &cur->current_rec->values);
        break;

    case JET_prepInsertCopy:
    case JET_prepInsertCopyDeleteOriginal:
        if (!cur->current_rec || cur->current_rec->deleted)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errNoCurrentRecord;
        }
        cur->update_target = (prep == JET_prepInsertCopyDeleteOriginal) ? cur->current_rec : NULL;
        clone_col_values(&cur->pending_values, &cur->current_rec->values);
        break;

    default:
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidParameter;
    }

    cur->in_update = TRUE;
    cur->update_prep = prep;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_set_column(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID colid,
                         const void *data, unsigned long cb_data, JET_GRBIT grbit, JET_SETINFO *setinfo)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_column_def *col;
    struct esent_col_value *v;
    unsigned long itag = 1;

    if (cb_data > 0 && !data)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->in_update)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errUpdateNotPrepared;
    }
    col = find_column_by_id_locked(cur->table, colid);
    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errBadColumnId;
    }

    if (setinfo && setinfo->cbStruct >= sizeof(JET_SETINFO))
    {
        if (setinfo->itagSequence == 0)
            itag = count_col_itags(&cur->pending_values, colid) + 1;
        else
            itag = setinfo->itagSequence;
    }

    v = find_col_value(&cur->pending_values, colid, itag);

    /* Setting NULL removes the value */
    if (!data && cb_data == 0 && !(grbit & JET_bitSetZeroLength))
    {
        if (v)
        {
            list_remove(&v->entry);
            HeapFree(GetProcessHeap(), 0, v->data);
            HeapFree(GetProcessHeap(), 0, v);
        }
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (v && (grbit & JET_bitSetAppendLV) && cb_data > 0)
    {
        BYTE *nb = HeapAlloc(GetProcessHeap(), 0, v->len + cb_data);
        if (!nb)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        if (v->len > 0 && v->data)
            memcpy(nb, v->data, v->len);
        memcpy(nb + v->len, data, cb_data);
        HeapFree(GetProcessHeap(), 0, v->data);
        v->data = nb;
        v->len += cb_data;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (!v)
    {
        v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
        if (!v)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        v->columnid = colid;
        v->itag = itag;
        list_add_tail(&cur->pending_values, &v->entry);
    }
    else
    {
        HeapFree(GetProcessHeap(), 0, v->data);
        v->data = NULL;
        v->len = 0;
    }

    if (cb_data > 0)
    {
        v->data = HeapAlloc(GetProcessHeap(), 0, cb_data);
        if (!v->data)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        memcpy(v->data, data, cb_data);
        v->len = cb_data;
    }
    else
    {
        /* Zero-length non-NULL */
        v->data = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 1);
        v->len = 0;
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_retrieve_column(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID colid,
                              void *data, unsigned long cb_data, unsigned long *pcb_actual,
                              JET_GRBIT grbit, JET_RETINFO *retinfo)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_column_def *col;
    struct esent_col_value *v;
    struct list *src_values;
    const BYTE *src_data = NULL;
    unsigned long src_len = 0;
    unsigned long itag = 1;
    unsigned long offset = 0;

    if (cb_data > 0 && !data)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (grbit & JET_bitRetrieveCopy)
    {
        if (!cur->in_update)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errUpdateNotPrepared;
        }
        src_values = &cur->pending_values;
    }
    else
    {
        if (!cur->current_rec || cur->current_rec->deleted)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errNoCurrentRecord;
        }
        src_values = &cur->current_rec->values;
    }

    if (retinfo && retinfo->cbStruct >= sizeof(JET_RETINFO))
    {
        if (retinfo->itagSequence > 0)
            itag = retinfo->itagSequence;
        offset = retinfo->ibLongValue;
    }

    col = find_column_by_id_locked(cur->table, colid);
    if (!col)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errBadColumnId;
    }

    v = find_col_value(src_values, colid, itag);
    if (v)
    {
        src_data = v->data;
        src_len = v->len;
    }
    else if (itag == 1 && col->default_val && !(grbit & JET_bitRetrieveIgnoreDefault))
    {
        src_data = col->default_val;
        src_len = col->default_len;
    }
    else
    {
        if (pcb_actual)
            *pcb_actual = 0;
        LeaveCriticalSection(&esent_cs);
        return JET_wrnColumnNull;
    }

    if (offset >= src_len)
    {
        if (pcb_actual)
            *pcb_actual = 0;
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    src_data += offset;
    src_len -= offset;
    if (pcb_actual)
        *pcb_actual = src_len;

    if (data && cb_data > 0)
    {
        unsigned long to_copy = (src_len < cb_data) ? src_len : cb_data;
        if (to_copy > 0)
            memcpy(data, src_data, to_copy);
    }

    LeaveCriticalSection(&esent_cs);
    return (src_len > cb_data) ? JET_wrnBufferTruncated : JET_errSuccess;
}

JET_ERR esent_update(JET_SESID sesid, JET_TABLEID tableid, void *bookmark,
                     unsigned long cb_bookmark, unsigned long *pcb_actual, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record *rec;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->in_update)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errUpdateNotPrepared;
    }

    if (cur->update_prep == JET_prepInsert || cur->update_prep == JET_prepInsertCopy ||
        cur->update_prep == JET_prepInsertCopyDeleteOriginal)
    {
        rec = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rec));
        if (!rec)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        rec->bookmark_id = cur->table->next_bookmark++;
        list_init(&rec->values);
        clone_col_values(&rec->values, &cur->pending_values);
        list_add_tail(&cur->table->records, &rec->entry);

        if (ses->trx_level > 0)
        {
            struct esent_undo_entry *u = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*u));
            if (u)
            {
                u->trx_level = ses->trx_level;
                u->kind = ESENT_UNDO_INSERT;
                u->table = cur->table;
                u->rec = rec;
                list_init(&u->saved_values);
                list_add_tail(&ses->undo_log, &u->entry);
            }
        }

        if (cur->update_prep == JET_prepInsertCopyDeleteOriginal && cur->update_target)
        {
            cur->update_target->deleted = TRUE;
            if (ses->trx_level > 0)
            {
                struct esent_undo_entry *u = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*u));
                if (u)
                {
                    u->trx_level = ses->trx_level;
                    u->kind = ESENT_UNDO_DELETE;
                    u->table = cur->table;
                    u->rec = cur->update_target;
                    list_init(&u->saved_values);
                    list_add_tail(&ses->undo_log, &u->entry);
                }
            }
        }
    }
    else
    {
        rec = cur->update_target;
        if (!rec || rec->deleted)
        {
            free_col_values(&cur->pending_values);
            cur->in_update = FALSE;
            LeaveCriticalSection(&esent_cs);
            return JET_errRecordDeleted;
        }

        if (ses->trx_level > 0)
        {
            struct esent_undo_entry *u = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*u));
            if (u)
            {
                u->trx_level = ses->trx_level;
                u->kind = ESENT_UNDO_UPDATE;
                u->table = cur->table;
                u->rec = rec;
                list_init(&u->saved_values);
                clone_col_values(&u->saved_values, &rec->values);
                list_add_tail(&ses->undo_log, &u->entry);
            }
        }

        free_col_values(&rec->values);
        clone_col_values(&rec->values, &cur->pending_values);
    }

    if (pcb_actual)
        *pcb_actual = sizeof(rec->bookmark_id);
    if (bookmark && cb_bookmark >= sizeof(rec->bookmark_id))
        memcpy(bookmark, &rec->bookmark_id, sizeof(rec->bookmark_id));

    free_col_values(&cur->pending_values);
    cur->in_update = FALSE;
    cur->update_target = NULL;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_delete(JET_SESID sesid, JET_TABLEID tableid)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->current_rec || cur->current_rec->deleted)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    cur->current_rec->deleted = TRUE;
    if (ses->trx_level > 0)
    {
        struct esent_undo_entry *u = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*u));
        if (u)
        {
            u->trx_level = ses->trx_level;
            u->kind = ESENT_UNDO_DELETE;
            u->table = cur->table;
            u->rec = cur->current_rec;
            list_init(&u->saved_values);
            list_add_tail(&ses->undo_log, &u->entry);
        }
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_escrow_update(JET_SESID sesid, JET_TABLEID tableid, JET_COLUMNID colid,
                            void *pv, unsigned long cb_max, void *pv_old, unsigned long cb_old_max,
                            unsigned long *pcb_old_actual, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_col_value *v;
    LONG delta = 0, old_val = 0, new_val;

    if (!pv || cb_max < sizeof(LONG))
        return JET_errInvalidParameter;

    memcpy(&delta, pv, sizeof(LONG));

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->current_rec || cur->current_rec->deleted)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    v = find_col_value(&cur->current_rec->values, colid, 1);
    if (v && v->data && v->len >= sizeof(LONG))
        memcpy(&old_val, v->data, sizeof(LONG));
    new_val = old_val + delta;

    if (!v)
    {
        v = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*v));
        if (!v)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errOutOfMemory;
        }
        v->columnid = colid;
        v->itag = 1;
        v->len = sizeof(LONG);
        v->data = HeapAlloc(GetProcessHeap(), 0, sizeof(LONG));
        if (v->data) memcpy(v->data, &new_val, sizeof(LONG));
        list_add_tail(&cur->current_rec->values, &v->entry);
    }
    else if (v->data && v->len >= sizeof(LONG))
    {
        memcpy(v->data, &new_val, sizeof(LONG));
    }

    if (pcb_old_actual)
        *pcb_old_actual = sizeof(LONG);
    if (pv_old && cb_old_max >= sizeof(LONG))
        memcpy(pv_old, &old_val, sizeof(LONG));

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

/* =========================================================================
 * Navigation, Seek, Index Range, Bookmarks
 * ========================================================================= */

JET_ERR esent_move(JET_SESID sesid, JET_TABLEID tableid, long crow, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record **arr = NULL;
    unsigned long count, i;
    long cur_pos = -1, new_pos;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    count = collect_sorted_records(cur, &arr);
    if (count == 0)
    {
        cur->current_rec = NULL;
        cur->before_first = (crow < 0);
        cur->after_last = (crow > 0);
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    if (crow == JET_MoveFirst)
    {
        cur->current_rec = arr[0];
        cur->before_first = FALSE;
        cur->after_last = FALSE;
        cur->has_range = FALSE;
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }
    if (crow == JET_MoveLast)
    {
        cur->current_rec = arr[count - 1];
        cur->before_first = FALSE;
        cur->after_last = FALSE;
        cur->has_range = FALSE;
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (cur->before_first)
        cur_pos = -1;
    else if (cur->after_last)
        cur_pos = (long)count;
    else if (cur->current_rec)
    {
        for (i = 0; i < count; i++)
        {
            if (arr[i] == cur->current_rec)
            {
                cur_pos = (long)i;
                break;
            }
        }
    }

    if (cur_pos == -1 && crow == 0)
    {
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    new_pos = cur_pos + crow;
    if (new_pos < 0)
    {
        cur->current_rec = NULL;
        cur->before_first = TRUE;
        cur->after_last = FALSE;
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }
    if (new_pos >= (long)count)
    {
        cur->current_rec = NULL;
        cur->before_first = FALSE;
        cur->after_last = TRUE;
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    if (!record_in_range(cur, arr[new_pos]))
    {
        cur->current_rec = NULL;
        cur->has_range = FALSE;
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    cur->current_rec = arr[new_pos];
    cur->before_first = FALSE;
    cur->after_last = FALSE;
    HeapFree(GetProcessHeap(), 0, arr);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_make_key(JET_SESID sesid, JET_TABLEID tableid, const void *data,
                       unsigned long cb_data, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_key_seg *seg;

    if (cb_data > 0 && !data)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (grbit & JET_bitNewKey)
        free_key_segs(cur->key_segs, &cur->num_key_segs);

    if (cur->num_key_segs >= ESENT_MAX_KEY_COLS)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errTooManyKeys;
    }

    seg = &cur->key_segs[cur->num_key_segs++];
    seg->grbit = grbit;
    if (!data && cb_data == 0 && !(grbit & JET_bitKeyDataZeroLength))
    {
        seg->is_null = TRUE;
        seg->data = NULL;
        seg->len = 0;
    }
    else
    {
        seg->is_null = FALSE;
        seg->len = cb_data;
        if (cb_data > 0)
        {
            seg->data = HeapAlloc(GetProcessHeap(), 0, cb_data);
            if (!seg->data)
            {
                cur->num_key_segs--;
                LeaveCriticalSection(&esent_cs);
                return JET_errOutOfMemory;
            }
            memcpy(seg->data, data, cb_data);
        }
        else
        {
            seg->data = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 1);
        }
    }

    cur->key_made = TRUE;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_seek(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record **arr = NULL;
    struct esent_record *found = NULL;
    unsigned long count, i;
    BOOL exact = FALSE;
    JET_ERR err = JET_errRecordNotFound;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->key_made || cur->num_key_segs == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errKeyNotMade;
    }

    count = collect_sorted_records(cur, &arr);

    if (grbit & JET_bitSeekEQ)
    {
        for (i = 0; i < count; i++)
        {
            if (compare_record_to_key(cur->table, cur->current_index, arr[i], cur->key_segs, cur->num_key_segs) == 0)
            {
                found = arr[i];
                exact = TRUE;
                break;
            }
        }
    }
    else if (grbit & JET_bitSeekGE)
    {
        for (i = 0; i < count; i++)
        {
            int cmp = compare_record_to_key(cur->table, cur->current_index, arr[i], cur->key_segs, cur->num_key_segs);
            if (cmp >= 0)
            {
                found = arr[i];
                exact = (cmp == 0);
                break;
            }
        }
    }
    else if (grbit & JET_bitSeekGT)
    {
        for (i = 0; i < count; i++)
        {
            if (compare_record_to_key(cur->table, cur->current_index, arr[i], cur->key_segs, cur->num_key_segs) > 0)
            {
                found = arr[i];
                break;
            }
        }
    }
    else if (grbit & JET_bitSeekLE)
    {
        for (i = count; i > 0; i--)
        {
            int cmp = compare_record_to_key(cur->table, cur->current_index, arr[i - 1], cur->key_segs, cur->num_key_segs);
            if (cmp <= 0)
            {
                found = arr[i - 1];
                exact = (cmp == 0);
                break;
            }
        }
    }
    else if (grbit & JET_bitSeekLT)
    {
        for (i = count; i > 0; i--)
        {
            if (compare_record_to_key(cur->table, cur->current_index, arr[i - 1], cur->key_segs, cur->num_key_segs) < 0)
            {
                found = arr[i - 1];
                break;
            }
        }
    }
    else
    {
        HeapFree(GetProcessHeap(), 0, arr);
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidGrbit;
    }

    HeapFree(GetProcessHeap(), 0, arr);

    if (found)
    {
        cur->current_rec = found;
        cur->before_first = FALSE;
        cur->after_last = FALSE;
        if ((grbit & JET_bitSetIndexRange) && (grbit & JET_bitSeekEQ))
        {
            free_key_segs(cur->range_segs, &cur->num_range_segs);
            for (i = 0; i < cur->num_key_segs; i++)
            {
                cur->range_segs[i].is_null = cur->key_segs[i].is_null;
                cur->range_segs[i].len = cur->key_segs[i].len;
                cur->range_segs[i].grbit = cur->key_segs[i].grbit;
                if (cur->key_segs[i].data && cur->key_segs[i].len > 0)
                {
                    cur->range_segs[i].data = HeapAlloc(GetProcessHeap(), 0, cur->key_segs[i].len);
                    if (cur->range_segs[i].data)
                        memcpy(cur->range_segs[i].data, cur->key_segs[i].data, cur->key_segs[i].len);
                }
            }
            cur->num_range_segs = cur->num_key_segs;
            cur->has_range = TRUE;
            cur->range_upper = TRUE;
            cur->range_inclusive = TRUE;
        }
        err = ((grbit & (JET_bitSeekGE | JET_bitSeekLE)) && !exact) ? JET_wrnSeekNotEqual : JET_errSuccess;
    }

    cur->key_made = FALSE;
    LeaveCriticalSection(&esent_cs);
    return err;
}

JET_ERR esent_set_index_range(JET_SESID sesid, JET_TABLEID tableid, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    unsigned long i;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (grbit & JET_bitRangeRemove)
    {
        cur->has_range = FALSE;
        free_key_segs(cur->range_segs, &cur->num_range_segs);
        LeaveCriticalSection(&esent_cs);
        return JET_errSuccess;
    }

    if (!cur->key_made || cur->num_key_segs == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errKeyNotMade;
    }

    free_key_segs(cur->range_segs, &cur->num_range_segs);
    for (i = 0; i < cur->num_key_segs; i++)
    {
        cur->range_segs[i].is_null = cur->key_segs[i].is_null;
        cur->range_segs[i].len = cur->key_segs[i].len;
        cur->range_segs[i].grbit = cur->key_segs[i].grbit;
        if (cur->key_segs[i].data && cur->key_segs[i].len > 0)
        {
            cur->range_segs[i].data = HeapAlloc(GetProcessHeap(), 0, cur->key_segs[i].len);
            if (cur->range_segs[i].data)
                memcpy(cur->range_segs[i].data, cur->key_segs[i].data, cur->key_segs[i].len);
        }
    }
    cur->num_range_segs = cur->num_key_segs;
    cur->has_range = TRUE;
    cur->range_upper = !!(grbit & JET_bitRangeUpperLimit);
    cur->range_inclusive = !!(grbit & JET_bitRangeInclusive);
    cur->key_made = FALSE;

    if (cur->current_rec && !record_in_range(cur, cur->current_rec))
    {
        cur->current_rec = NULL;
        cur->has_range = FALSE;
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_retrieve_key(JET_SESID sesid, JET_TABLEID tableid, void *data,
                           unsigned long cb_max, unsigned long *pcb_actual, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    unsigned long total = 0, i, copied = 0;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (grbit & JET_bitRetrieveCopy)
    {
        if (!cur->key_made)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errKeyNotMade;
        }
        for (i = 0; i < cur->num_key_segs; i++)
            total += cur->key_segs[i].len;
        if (pcb_actual)
            *pcb_actual = total;
        if (data && cb_max > 0)
        {
            for (i = 0; i < cur->num_key_segs && copied < cb_max; i++)
            {
                unsigned long n = cur->key_segs[i].len;
                if (n > cb_max - copied)
                    n = cb_max - copied;
                if (n > 0 && cur->key_segs[i].data)
                    memcpy((BYTE *)data + copied, cur->key_segs[i].data, n);
                copied += n;
            }
        }
        LeaveCriticalSection(&esent_cs);
        return (total > cb_max) ? JET_wrnBufferTruncated : JET_errSuccess;
    }

    if (!cur->current_rec || cur->current_rec->deleted)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    total = sizeof(cur->current_rec->bookmark_id);
    if (pcb_actual)
        *pcb_actual = total;
    if (data && cb_max > 0)
    {
        unsigned long n = total < cb_max ? total : cb_max;
        memcpy(data, &cur->current_rec->bookmark_id, n);
    }
    LeaveCriticalSection(&esent_cs);
    return (total > cb_max) ? JET_wrnBufferTruncated : JET_errSuccess;
}

JET_ERR esent_get_bookmark(JET_SESID sesid, JET_TABLEID tableid, void *bookmark,
                           unsigned long cb_max, unsigned long *pcb_actual)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->current_rec || cur->current_rec->deleted)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    if (pcb_actual)
        *pcb_actual = sizeof(cur->current_rec->bookmark_id);
    if (!bookmark || cb_max < sizeof(cur->current_rec->bookmark_id))
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errBufferTooSmall;
    }
    memcpy(bookmark, &cur->current_rec->bookmark_id, sizeof(cur->current_rec->bookmark_id));
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_goto_bookmark(JET_SESID sesid, JET_TABLEID tableid, void *bookmark, unsigned long cb_bookmark)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record *rec;
    ULONGLONG bm;

    if (!bookmark || cb_bookmark != sizeof(ULONGLONG))
        return JET_errInvalidBookmark;

    memcpy(&bm, bookmark, sizeof(bm));

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    LIST_FOR_EACH_ENTRY(rec, &cur->table->records, struct esent_record, entry)
    {
        if (rec->bookmark_id == bm)
        {
            if (rec->deleted)
            {
                LeaveCriticalSection(&esent_cs);
                return JET_errRecordDeleted;
            }
            cur->current_rec = rec;
            cur->before_first = FALSE;
            cur->after_last = FALSE;
            LeaveCriticalSection(&esent_cs);
            return JET_errSuccess;
        }
    }

    LeaveCriticalSection(&esent_cs);
    return JET_errInvalidBookmark;
}

JET_ERR esent_get_record_position(JET_SESID sesid, JET_TABLEID tableid, JET_RECPOS *precpos, unsigned long cb_recpos)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record **arr = NULL;
    unsigned long count, i, pos = 0;

    if (!precpos || cb_recpos < sizeof(JET_RECPOS))
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (!cur->current_rec || cur->current_rec->deleted)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    count = collect_sorted_records(cur, &arr);
    for (i = 0; i < count; i++)
    {
        if (arr[i] == cur->current_rec)
        {
            pos = i;
            break;
        }
    }
    HeapFree(GetProcessHeap(), 0, arr);
    LeaveCriticalSection(&esent_cs);

    precpos->cbStruct = sizeof(JET_RECPOS);
    precpos->centriesLT = pos;
    precpos->centriesInRange = 1;
    precpos->centriesTotal = count;
    return JET_errSuccess;
}

JET_ERR esent_goto_position(JET_SESID sesid, JET_TABLEID tableid, JET_RECPOS *precpos)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record **arr = NULL;
    unsigned long count, idx;

    if (!precpos || precpos->centriesTotal == 0)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    count = collect_sorted_records(cur, &arr);
    if (count == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errNoCurrentRecord;
    }

    idx = (unsigned long)(((ULONGLONG)precpos->centriesLT * count) / precpos->centriesTotal);
    if (idx >= count)
        idx = count - 1;
    cur->current_rec = arr[idx];
    cur->before_first = FALSE;
    cur->after_last = FALSE;
    HeapFree(GetProcessHeap(), 0, arr);
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_index_record_count(JET_SESID sesid, JET_TABLEID tableid, unsigned __int64 *pcrec, unsigned __int64 crec_max)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_record *rec;
    unsigned __int64 cnt = 0;

    if (!pcrec)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    LIST_FOR_EACH_ENTRY(rec, &cur->table->records, struct esent_record, entry)
    {
        if (!rec->deleted && record_in_range(cur, rec))
        {
            cnt++;
            if (crec_max > 0 && cnt >= crec_max)
                break;
        }
    }
    LeaveCriticalSection(&esent_cs);

    *pcrec = cnt;
    return JET_errSuccess;
}

JET_ERR esent_get_record_size(JET_SESID sesid, JET_TABLEID tableid, JET_RECSIZE2 *precsize, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;
    struct esent_col_value *v;
    struct list *vals;

    if (!precsize)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }

    if (grbit & JET_bitRetrieveCopy)
    {
        if (!cur->in_update)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errUpdateNotPrepared;
        }
        vals = &cur->pending_values;
    }
    else
    {
        if (!cur->current_rec || cur->current_rec->deleted)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errNoCurrentRecord;
        }
        vals = &cur->current_rec->values;
    }

    memset(precsize, 0, sizeof(*precsize));
    LIST_FOR_EACH_ENTRY(v, vals, struct esent_col_value, entry)
    {
        precsize->cbData += v->len;
        precsize->cNonTaggedColumns++;
    }
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_set_ls(JET_SESID sesid, JET_TABLEID tableid, JET_LS ls, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (grbit & 0x00000001) /* JET_bitLSReset */
    {
        cur->ls = 0;
    }
    else
    {
        if (cur->ls != 0)
        {
            LeaveCriticalSection(&esent_cs);
            return JET_errLSAlreadySet;
        }
        cur->ls = ls;
    }
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

JET_ERR esent_get_ls(JET_SESID sesid, JET_TABLEID tableid, JET_LS *pls, JET_GRBIT grbit)
{
    struct esent_session *ses;
    struct esent_cursor *cur;

    if (!pls)
        return JET_errInvalidParameter;

    EnterCriticalSection(&esent_cs);
    ses = find_session_locked(sesid);
    if (!ses)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidSesid;
    }
    cur = find_cursor_locked(ses, tableid);
    if (!cur)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errInvalidTableId;
    }
    if (cur->ls == 0)
    {
        LeaveCriticalSection(&esent_cs);
        return JET_errLSNotSet;
    }
    *pls = cur->ls;
    if (grbit & 0x00000001) /* JET_bitLSReset */
        cur->ls = 0;
    LeaveCriticalSection(&esent_cs);
    return JET_errSuccess;
}

/* =========================================================================
 * Error Info
 * ========================================================================= */

JET_ERR esent_get_error_info_w(void *pv_context, void *pv_result, unsigned long cb_max,
                               unsigned long info_level, JET_GRBIT grbit)
{
    JET_ERRINFOBASIC_W *info = pv_result;
    JET_ERR err_val = JET_errSuccess;

    if (!pv_result || cb_max < sizeof(JET_ERRINFOBASIC_W))
        return JET_errInvalidParameter;

    if (info_level != JET_ErrorInfoSpecificErr)
        return JET_errInvalidParameter;

    if (pv_context)
        err_val = *(JET_ERR *)pv_context;

    memset(info, 0, sizeof(*info));
    info->cbStruct = sizeof(*info);
    info->errValue = err_val;

    if (err_val >= 0)
    {
        info->errcatMostSpecific = JET_errcatUnknown;
    }
    else if (err_val == JET_errOutOfMemory || err_val == JET_errOutOfBuffers)
    {
        info->errcatMostSpecific = JET_errcatMemory;
        info->rgCategoricalHierarchy[0] = JET_errcatError;
        info->rgCategoricalHierarchy[1] = JET_errcatOperation;
        info->rgCategoricalHierarchy[2] = JET_errcatResource;
        info->rgCategoricalHierarchy[3] = JET_errcatMemory;
    }
    else if (err_val == JET_errDiskIO || err_val == JET_errFileNotFound || err_val == JET_errFileAccessDenied)
    {
        info->errcatMostSpecific = JET_errcatIO;
        info->rgCategoricalHierarchy[0] = JET_errcatError;
        info->rgCategoricalHierarchy[1] = JET_errcatOperation;
        info->rgCategoricalHierarchy[2] = JET_errcatIO;
    }
    else if (err_val == JET_errInvalidParameter || err_val == JET_errInvalidSesid ||
             err_val == JET_errInvalidInstance || err_val == JET_errInvalidDatabaseId ||
             err_val == JET_errInvalidTableId)
    {
        info->errcatMostSpecific = JET_errcatUsage;
        info->rgCategoricalHierarchy[0] = JET_errcatError;
        info->rgCategoricalHierarchy[1] = JET_errcatApi;
        info->rgCategoricalHierarchy[2] = JET_errcatUsage;
    }
    else
    {
        info->errcatMostSpecific = JET_errcatState;
        info->rgCategoricalHierarchy[0] = JET_errcatError;
        info->rgCategoricalHierarchy[1] = JET_errcatApi;
        info->rgCategoricalHierarchy[2] = JET_errcatState;
    }

    return JET_errSuccess;
}
