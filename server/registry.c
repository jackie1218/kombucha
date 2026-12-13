/*
 * Server-side registry management
 *
 * Copyright (C) 1999 Alexandre Julliard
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

/* To do:
 * - symbolic links
 */

#include "config.h"

#include <assert.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <signal.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#ifdef HAVE_SYS_RESOURCE_H
#include <sys/resource.h>
#endif
#include <sys/stat.h>
#ifdef HAVE_SYS_SYSCALL_H
#include <sys/syscall.h>
#endif
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef HAVE_SYS_PERSONALITY_H
#include <sys/personality.h>
#endif

#include "ntstatus.h"
#include "object.h"
#include "file.h"
#include "handle.h"
#include "request.h"
#include "process.h"
#include "unicode.h"
#include "security.h"

#include "winternl.h"

struct notify_waiter
{
    struct event   *event;
    struct thread  *thread;
    apc_param_t     user;
    apc_param_t     iosb;
    apc_param_t     apc;
    apc_param_t     apc_context;
};

struct notify
{
    struct list           entry;        /* entry in list of notifications */
    struct notify_waiter *waiters;      /* pending waiters */
    unsigned int          waiter_count; /* number of waiters */
    int                   subtree;      /* true if subtree notification */
    unsigned int          filter;       /* which events to notify on */
    obj_handle_t          hkey;         /* hkey associated with this notification */
    struct process       *process;      /* process in which the hkey is valid */
};

static const WCHAR key_name[] = {'K','e','y'};

struct type_descr key_type =
{
    { key_name, sizeof(key_name) },   /* name */
    KEY_ALL_ACCESS | SYNCHRONIZE,     /* valid_access */
    {                                 /* mapping */
        STANDARD_RIGHTS_READ | KEY_NOTIFY | KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE,
        STANDARD_RIGHTS_WRITE | KEY_CREATE_SUB_KEY | KEY_SET_VALUE,
        STANDARD_RIGHTS_EXECUTE | KEY_CREATE_LINK | KEY_NOTIFY | KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE,
        KEY_ALL_ACCESS
    },
};

struct key_handle_tag
{
    struct list     entry;
    struct process *process;
    obj_handle_t    hkey;
    unsigned int    tag;
};

/* a registry key */
struct key
{
    struct object     obj;         /* object header */
    WCHAR            *class;       /* key class */
    data_size_t       classlen;    /* length of class name */
    int               last_subkey; /* last in use subkey */
    int               nb_subkeys;  /* count of allocated subkeys */
    struct key      **subkeys;     /* subkeys array */
    struct key       *wow6432node; /* Wow6432Node subkey */
    int               last_value;  /* last in use value */
    int               nb_values;   /* count of allocated values in array */
    struct key_value *values;      /* values array */
    data_size_t       max_subkey_len; /* cached max subkey name length */
    data_size_t       max_class_len;  /* cached max subkey class length */
    data_size_t       max_value_len;  /* cached max value name length */
    data_size_t       max_data_len;   /* cached max value data length */
    unsigned int      flags;       /* flags */
    unsigned int      wow64_flags; /* KeyWow64FlagsInformation */
    unsigned int      control_flags; /* KeyControlFlagsInformation */
    unsigned int      virt_flags;  /* KeyVirtualizationInformation */
    unsigned int      debug_flags; /* KeySetDebugInformation */
    timeout_t         modif;       /* last modification time */
    unsigned long long dirty_gen;  /* generation when last dirtied */
    struct list       notify_list; /* list of notifications */
    struct list       handle_tags; /* per-handle tags (KeyHandleTagsInformation) */
};

/* key flags */
#define KEY_VOLATILE     0x0001  /* key is volatile (not saved to disk) */
#define KEY_DELETED      0x0002  /* key has been deleted */
#define KEY_DIRTY        0x0004  /* key has been modified */
#define KEY_SYMLINK      0x0008  /* key is a symbolic link */
#define KEY_WOWSHARE     0x0010  /* key is a Wow64 shared key (used for Software\Classes) */
#define KEY_PREDEF       0x0020  /* key is marked as predefined */
#define KEY_APP_HIVE     0x0040  /* key is an application hive root */
#define KEY_MAXLEN_DIRTY 0x0080  /* cached max lengths need recomputation */

#define MAX_REG_KEY_DEPTH 512
#define MAX_REG_LINE_LEN  (16 * 1024 * 1024)
#define MAX_REG_VALUE_LEN (16 * 1024 * 1024)

#define OBJ_KEY_WOW64 0x100000 /* magic flag added to attributes for WoW64 redirection */

/* a key value */
struct key_value
{
    WCHAR            *name;    /* value name */
    unsigned short    namelen; /* length of value name */
    unsigned int      type;    /* value type */
    data_size_t       len;     /* value data length in bytes */
    void             *data;    /* pointer to value data */
};

#define MIN_SUBKEYS  8   /* min. number of allocated subkeys per key */
#define MIN_VALUES   8   /* min. number of allocated values per key */

#define MAX_NAME_LEN  256    /* max. length of a key name */
#define MAX_VALUE_LEN 16383  /* max. length of a value name */

/* the root of the registry tree */
static struct key *root_key;

static unsigned int app_hive_count;
static unsigned int subtree_notify_count;
static unsigned long long reg_dirty_gen;
static pid_t save_child_pid;
static int save_status_fd = -1;
static unsigned long long save_snapshot_gen;
static unsigned int save_dirty_mask;

static const timeout_t ticks_1601_to_1970 = (timeout_t)86400 * (369 * 365 + 89) * TICKS_PER_SEC;
static const timeout_t save_period = 30 * -TICKS_PER_SEC;  /* delay between periodic saves */
static struct timeout_user *save_timeout_user;  /* saving timer */
static enum prefix_type { PREFIX_UNKNOWN, PREFIX_32BIT, PREFIX_64BIT } prefix_type;

static const WCHAR wow6432node[] = {'W','o','w','6','4','3','2','N','o','d','e'};
static const WCHAR symlink_value[] = {'S','y','m','b','o','l','i','c','L','i','n','k','V','a','l','u','e'};
static const struct unicode_str symlink_str = { symlink_value, sizeof(symlink_value) };

static void set_periodic_save_timer(void);
static struct key_value *find_value( const struct key *key, struct unicode_str name, int *index );

/* information about where to save a registry branch */
struct save_branch_info
{
    struct key  *key;
    const char  *filename;
};

#define MAX_SAVE_BRANCH_INFO 3
static int save_branch_count;
static struct save_branch_info save_branch_info[MAX_SAVE_BRANCH_INFO];

unsigned int supported_machines_count = 0;
unsigned short supported_machines[8];
unsigned short native_machine = 0;

/* information about a file being loaded */
struct file_load_info
{
    const char *filename; /* input file name */
    FILE       *file;     /* input file */
    char       *buffer;   /* line buffer */
    size_t      len;      /* buffer length */
    int         line;     /* current input line */
    WCHAR      *tmp;      /* temp buffer to use while parsing input */
    size_t      tmplen;   /* length of temp buffer */
    struct key *last_key; /* cached last loaded key for prefix fast path */
    WCHAR      *last_path;/* cached path of last_key relative to base */
    data_size_t last_path_len;   /* byte length of last_path */
    data_size_t last_parent_len; /* byte length of parent prefix in last_path */
    size_t      last_path_cap;   /* capacity of last_path in bytes */
};


struct key_init_data
{
    unsigned int options;
    data_size_t  classlen;
    const WCHAR *class;
    timeout_t    modif;
};

static void key_dump( struct object *obj, int verbose );
static bool key_init( struct object *obj, const void *init_data );
static unsigned int key_map_access( struct object *obj, unsigned int access );
static struct security_descriptor *key_get_sd( struct object *obj );
static WCHAR *key_get_full_name( struct object *obj, data_size_t max, data_size_t *len );
static struct object *key_lookup_name( struct object *obj, struct unicode_str *name,
                                       unsigned int attr, struct object *root );
static int key_link_name( struct object *obj, struct object_name *name, struct object *parent );
static void key_unlink_name( struct object *obj, struct object_name *name );
static int key_close_handle( struct object *obj, struct process *process, obj_handle_t handle );
static void key_destroy( struct object *obj );

static const struct object_ops key_ops =
{
    .size          = sizeof(struct key),
    .type          = &key_type,
    .dump          = key_dump,
    .init          = key_init,
    .map_access    = key_map_access,
    .get_sd        = key_get_sd,
    .get_full_name = key_get_full_name,
    .lookup_name   = key_lookup_name,
    .link_name     = key_link_name,
    .unlink_name   = key_unlink_name,
    .close_handle  = key_close_handle,
    .destroy       = key_destroy,
};


static inline int is_wow6432node( const WCHAR *name, unsigned int len )
{
    len = get_path_element( name, len );
    return (len == sizeof(wow6432node) && !memicmp_strW( name, wow6432node, sizeof( wow6432node )));
}

static inline struct key *get_parent( const struct key *key )
{
    struct object *parent;

    if (!key->obj.name) return NULL;
    parent = key->obj.name->parent;
    if (!parent || parent->ops != &key_ops) return NULL;
    return (struct key *)parent;
}

/*
 * The registry text file format v2 used by this code is similar to the one
 * used by REGEDIT import/export functionality, with the following differences:
 * - strings and key names can contain \x escapes for Unicode
 * - key names use escapes too in order to support Unicode
 * - the modification time optionally follows the key name
 * - REG_EXPAND_SZ and REG_MULTI_SZ are saved as strings instead of hex
 */

/* dump the full path of a key */
static void dump_path( const struct key *key, const struct key *base, FILE *f )
{
    if (get_parent( key ) && get_parent( key ) != base)
    {
        dump_path( get_parent( key ), base, f );
        fprintf( f, "\\\\" );
    }
    dump_strW( key->obj.name->name, key->obj.name->len, f, "[]" );
}

struct reg_path_buf
{
    char  *data;
    size_t len;
    size_t cap;
    int    oom;
};

static void reg_path_reserve( struct reg_path_buf *buf, size_t extra )
{
    size_t need;

    if (buf->oom) return;
    need = buf->len + extra;
    if (need > buf->cap)
    {
        size_t new_cap = buf->cap ? buf->cap * 2 : 512;
        char *new_data;
        while (new_cap < need) new_cap *= 2;
        if ((new_data = realloc( buf->data, new_cap )))
        {
            buf->data = new_data;
            buf->cap = new_cap;
        }
        else
        {
            free( buf->data );
            buf->data = NULL;
            buf->len = 0;
            buf->cap = 0;
            buf->oom = 1;
        }
    }
}

static void reg_path_append_escaped( struct reg_path_buf *buf, const WCHAR *str, data_size_t len )
{
    static const char escapes[32] = ".......abtnvfr.............e....";
    data_size_t chars = len / sizeof(WCHAR);
    char *pos;

    reg_path_reserve( buf, chars * 6 + 4 );
    if (!buf->data) return;
    pos = buf->data + buf->len;

    for (; chars; str++, chars--)
    {
        if (*str > 127)
        {
            if (chars > 1 && str[1] < 128 && isxdigit( (char)str[1] ))
                pos += sprintf( pos, "\\x%04x", *str );
            else
                pos += sprintf( pos, "\\x%x", *str );
            continue;
        }
        if (*str < 32)
        {
            if (escapes[*str] != '.')
                pos += sprintf( pos, "\\%c", escapes[*str] );
            else if (chars > 1 && str[1] >= '0' && str[1] <= '7')
                pos += sprintf( pos, "\\%03o", *str );
            else
                pos += sprintf( pos, "\\%o", *str );
            continue;
        }
        if (*str == '\\' || *str == '[' || *str == ']') *pos++ = '\\';
        *pos++ = *str;
    }
    buf->len = pos - buf->data;
}

/* dump a value to a text file */
static void dump_value( const struct key_value *value, FILE *f )
{
    static const char hex_lut[513] =
        "000102030405060708090a0b0c0d0e0f"
        "101112131415161718191a1b1c1d1e1f"
        "202122232425262728292a2b2c2d2e2f"
        "303132333435363738393a3b3c3d3e3f"
        "404142434445464748494a4b4c4d4e4f"
        "505152535455565758595a5b5c5d5e5f"
        "606162636465666768696a6b6c6d6e6f"
        "707172737475767778797a7b7c7d7e7f"
        "808182838485868788898a8b8c8d8e8f"
        "909192939495969798999a9b9c9d9e9f"
        "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf"
        "b0b1b2b3b4b5b6b7b8b9babbbcbdbebf"
        "c0c1c2c3c4c5c6c7c8c9cacbcccdcecf"
        "d0d1d2d3d4d5d6d7d8d9dadbdcdddedf"
        "e0e1e2e3e4e5e6e7e8e9eaebecedeeef"
        "f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff";
    static char hex_buf[65536];
    unsigned int i, dw;
    int count;

    if (value->namelen)
    {
        fputc( '\"', f );
        count = 1 + dump_strW( value->name, value->namelen, f, "\"\"" );
        count += fprintf( f, "\"=" );
    }
    else count = fprintf( f, "@=" );

    switch(value->type)
    {
    case REG_SZ:
    case REG_EXPAND_SZ:
    case REG_MULTI_SZ:
        /* only output properly terminated strings in string format */
        if (value->len < sizeof(WCHAR)) break;
        if (value->len % sizeof(WCHAR)) break;
        if (((WCHAR *)value->data)[value->len / sizeof(WCHAR) - 1]) break;
        if (value->type != REG_SZ) fprintf( f, "str(%x):", value->type );
        fputc( '\"', f );
        dump_strW( (WCHAR *)value->data, value->len - sizeof(WCHAR), f, "\"\"" );
        fputs( "\"\n", f );
        return;

    case REG_DWORD:
        if (value->len != sizeof(dw)) break;
        memcpy( &dw, value->data, sizeof(dw) );
        fprintf( f, "dword:%08x\n", dw );
        return;
    }

    if (value->type == REG_BINARY) count += fprintf( f, "hex:" );
    else count += fprintf( f, "hex(%x):", value->type );

    if (value->len)
    {
        const unsigned char *bytes = (const unsigned char *)value->data;
        char *p = hex_buf;
        char *end = hex_buf + sizeof(hex_buf) - 8;

        for (i = 0; i < value->len; i++)
        {
            unsigned int b = bytes[i];
            *p++ = hex_lut[b * 2];
            *p++ = hex_lut[b * 2 + 1];
            count += 2;
            if (i < value->len - 1)
            {
                *p++ = ',';
                if (++count > 76)
                {
                    *p++ = '\\';
                    *p++ = '\n';
                    *p++ = ' ';
                    *p++ = ' ';
                    count = 2;
                }
            }
            if (p >= end)
            {
                fwrite( hex_buf, 1, p - hex_buf, f );
                p = hex_buf;
            }
        }
        *p++ = '\n';
        fwrite( hex_buf, 1, p - hex_buf, f );
    }
    else fputc( '\n', f );
}

/* find the named child of a given key and return its index */
static struct key *find_subkey( const struct key *key, struct unicode_str name, int *index )
{
    int i, min, max, res;
    data_size_t len;

    min = 0;
    max = key->last_subkey;
    while (min <= max)
    {
        i = (min + max) / 2;
        len = min( key->subkeys[i]->obj.name->len, name.len );
        res = memicmp_strW( key->subkeys[i]->obj.name->name, name.str, len );
        if (!res) res = key->subkeys[i]->obj.name->len - name.len;
        if (!res)
        {
            *index = i;
            return key->subkeys[i];
        }
        if (res > 0) max = i - 1;
        else min = i + 1;
    }
    *index = min;  /* this is where we should insert it */
    return NULL;
}

/* try to grow the array of subkeys; return 1 if OK, 0 on error */
static int grow_subkeys( struct key *key )
{
    struct key **new_subkeys;
    int nb_subkeys;

    if (key->nb_subkeys)
    {
        nb_subkeys = key->nb_subkeys + (key->nb_subkeys / 2);  /* grow by 50% */
        if (!(new_subkeys = realloc( key->subkeys, nb_subkeys * sizeof(*new_subkeys) )))
        {
            set_error( STATUS_NO_MEMORY );
            return 0;
        }
    }
    else
    {
        nb_subkeys = MIN_SUBKEYS;
        if (!(new_subkeys = mem_alloc( nb_subkeys * sizeof(*new_subkeys) ))) return 0;
    }
    key->subkeys    = new_subkeys;
    key->nb_subkeys = nb_subkeys;
    return 1;
}

/* save a registry and all its subkeys to a text file */
static void save_subkeys( const struct key *key, const struct key *base, FILE *f,
                          struct reg_path_buf *path_buf )
{
    size_t saved_len = path_buf->len;
    int i;

    if (key->flags & KEY_VOLATILE) return;

    if (key != base)
    {
        if (saved_len)
        {
            reg_path_reserve( path_buf, 2 );
            if (path_buf->data)
            {
                path_buf->data[path_buf->len++] = '\\';
                path_buf->data[path_buf->len++] = '\\';
            }
        }
        reg_path_append_escaped( path_buf, key->obj.name->name, key->obj.name->len );
    }

    /* save key if it has either some values or no subkeys, or needs special options */
    /* keys with no values but subkeys are saved implicitly by saving the subkeys */
    if ((key->last_value >= 0) || (key->last_subkey == -1) || key->class || (key->flags & KEY_SYMLINK))
    {
        fputs( "\n[", f );
        if (key != base)
        {
            if (path_buf->data) fwrite( path_buf->data, 1, path_buf->len, f );
            else dump_path( key, base, f );
        }
        fprintf( f, "] %u\n#time=%x%08x\n",
                 (unsigned int)((key->modif - ticks_1601_to_1970) / TICKS_PER_SEC),
                 (unsigned int)(key->modif >> 32), (unsigned int)key->modif );
        if (key->class)
        {
            fputs( "#class=\"", f );
            dump_strW( key->class, key->classlen, f, "\"\"" );
            fputs( "\"\n", f );
        }
        if (key->flags & KEY_SYMLINK) fputs( "#link\n", f );
        for (i = 0; i <= key->last_value; i++) dump_value( &key->values[i], f );
    }
    for (i = 0; i <= key->last_subkey; i++) save_subkeys( key->subkeys[i], base, f, path_buf );
    if (path_buf->data) path_buf->len = saved_len;
}

static void dump_operation( const struct key *key, const struct key_value *value, const char *op )
{
    fprintf( stderr, "%s key ", op );
    if (key) dump_path( key, NULL, stderr );
    else fprintf( stderr, "ERROR" );
    if (value)
    {
        fprintf( stderr, " value ");
        dump_value( value, stderr );
    }
    else fprintf( stderr, "\n" );
}

static void key_dump( struct object *obj, int verbose )
{
    struct key *key = (struct key *)obj;
    assert( obj->ops == &key_ops );
    fprintf( stderr, "Key flags=%x ", key->flags );
    dump_path( key, NULL, stderr );
    fprintf( stderr, "\n" );
}

static bool key_init( struct object *obj, const void *init_data )
{
    struct key *key = (struct key *)obj;
    struct key *parent = get_parent( key );
    const struct key_init_data *data = init_data;

    key->class          = NULL;
    key->flags          = 0;
    key->wow64_flags    = 0;
    key->control_flags  = 0;
    key->virt_flags     = 0;
    key->debug_flags    = 0;
    key->last_subkey    = -1;
    key->nb_subkeys     = 0;
    key->subkeys        = NULL;
    key->wow6432node    = NULL;
    key->nb_values      = 0;
    key->last_value     = -1;
    key->values         = NULL;
    key->max_subkey_len = 0;
    key->max_class_len  = 0;
    key->max_value_len  = 0;
    key->max_data_len   = 0;
    key->modif          = data->modif;
    key->dirty_gen      = 0;
    list_init( &key->notify_list );
    list_init( &key->handle_tags );

    if ((key->classlen = (data->classlen / sizeof(WCHAR)) * sizeof(WCHAR)) &&
        !(key->class = memdup( data->class, key->classlen ))) return false;

    if (data->options & REG_OPTION_CREATE_LINK) key->flags |= KEY_SYMLINK;
    if (data->options & REG_OPTION_VOLATILE) key->flags |= KEY_VOLATILE;
    else if (parent && parent->flags & KEY_VOLATILE)
    {
        set_error( STATUS_CHILD_MUST_BE_VOLATILE );
        return false;
    }
    else
    {
        key->flags |= KEY_DIRTY;
        key->dirty_gen = ++reg_dirty_gen;
    }

    if (parent && key->classlen > parent->max_class_len)
        parent->max_class_len = key->classlen;

    return true;
}

/* notify waiter and maybe delete the notification */
static int do_notification( struct key *key, struct notify *notify, int del, unsigned int status )
{
    unsigned int i;
    int apc_queued = 0;

    if (notify->subtree && notify->waiter_count) subtree_notify_count--;

    for (i = 0; i < notify->waiter_count; ++i)
    {
        struct notify_waiter *w = &notify->waiters[i];
        if (w->user && w->iosb)
        {
            union apc_call data;
            memset( &data, 0, sizeof(data) );
            data.type            = APC_ASYNC_IO;
            data.async_io.user   = w->user;
            data.async_io.sb     = w->iosb;
            data.async_io.status = status;
            data.async_io.result = 0;
            thread_queue_apc( notify->process, NULL, NULL, &data );
            if (current && notify->process == current->process) apc_queued = 1;
        }
        if (w->apc && w->thread)
        {
            union apc_call data;
            memset( &data, 0, sizeof(data) );
            data.type         = APC_USER;
            data.user.flags   = 0;
            data.user.func    = w->apc;
            data.user.args[0] = w->apc_context;
            data.user.args[1] = w->iosb;
            data.user.args[2] = 0;
            thread_queue_apc( NULL, w->thread, NULL, &data );
            if (current && w->thread->process == current->process) apc_queued = 1;
        }
        if (w->event)
        {
            set_event( w->event );
            release_object( w->event );
        }
        if (w->thread) release_object( w->thread );
    }
    free( notify->waiters );
    notify->waiters = NULL;
    notify->waiter_count = 0;

    if (del)
    {
        list_remove( &notify->entry );
        free( notify );
    }
    return apc_queued;
}

static inline struct notify *find_notify( struct key *key, struct process *process, obj_handle_t hkey )
{
    struct notify *notify;

    LIST_FOR_EACH_ENTRY( notify, &key->notify_list, struct notify, entry )
    {
        if (notify->process == process && notify->hkey == hkey) return notify;
    }
    return NULL;
}

static unsigned int key_map_access( struct object *obj, unsigned int access )
{
    access = default_map_access( obj, access );
    /* filter the WOW64 masks, as they aren't real access bits */
    return access & ~(KEY_WOW64_64KEY | KEY_WOW64_32KEY);
}

static struct security_descriptor *key_get_sd( struct object *obj )
{
    static struct security_descriptor *key_default_sd;

    if (obj->sd) return obj->sd;

    if (!key_default_sd)
    {
        struct acl *dacl;
        struct ace *ace;
        struct sid *sid;
        size_t users_sid_len = sid_len( &builtin_users_sid );
        size_t admins_sid_len = sid_len( &builtin_admins_sid );
        size_t dacl_len = sizeof(*dacl) + 2 * sizeof(*ace) + users_sid_len + admins_sid_len;

        key_default_sd = mem_alloc( sizeof(*key_default_sd) + 2 * admins_sid_len + dacl_len );
        key_default_sd->control   = SE_DACL_PRESENT;
        key_default_sd->owner_len = admins_sid_len;
        key_default_sd->group_len = admins_sid_len;
        key_default_sd->sacl_len  = 0;
        key_default_sd->dacl_len  = dacl_len;
        sid = (struct sid *)(key_default_sd + 1);
        sid = copy_sid( sid, &builtin_admins_sid );
        copy_sid( sid, &builtin_admins_sid );

        dacl = (struct acl *)((char *)(key_default_sd + 1) + 2 * admins_sid_len);
        dacl->revision = ACL_REVISION;
        dacl->pad1     = 0;
        dacl->size     = dacl_len;
        dacl->count    = 2;
        dacl->pad2     = 0;
        ace = set_ace( ace_first( dacl ), &builtin_users_sid, ACCESS_ALLOWED_ACE_TYPE,
                       INHERIT_ONLY_ACE | CONTAINER_INHERIT_ACE, GENERIC_READ );
        set_ace( ace_next( ace ), &builtin_admins_sid, ACCESS_ALLOWED_ACE_TYPE, 0, KEY_ALL_ACCESS );
    }
    return key_default_sd;
}

static WCHAR *key_get_full_name( struct object *obj, data_size_t max, data_size_t *ret_len )
{
    struct key *key = (struct key *) obj;

    if (key->flags & KEY_DELETED)
    {
        set_error( STATUS_KEY_DELETED );
        return NULL;
    }
    return default_get_full_name( obj, max, ret_len );
}

static struct object *key_lookup_name( struct object *obj, struct unicode_str *name,
                                       unsigned int attr, struct object *root )
{
    struct key *found, *key = (struct key *)obj;
    struct unicode_str tmp;
    data_size_t next;
    int index;

    assert( obj->ops == &key_ops );

    if (!name) return NULL;  /* open the key itself */

    if (key->flags & KEY_DELETED)
    {
        set_error( STATUS_KEY_DELETED );
        return NULL;
    }

    if (key->flags & KEY_SYMLINK)
    {
        struct unicode_str name_left;
        struct key_value *value;

        if (!name->len && (attr & OBJ_OPENLINK)) return NULL;

        if (!(value = find_value( key, symlink_str, &index )) ||
            value->len < sizeof(WCHAR) || *(WCHAR *)value->data != '\\')
        {
            set_error( STATUS_OBJECT_NAME_NOT_FOUND );
            return NULL;
        }
        tmp.str = value->data;
        tmp.len = (value->len / sizeof(WCHAR)) * sizeof(WCHAR);
        if ((obj = lookup_named_object( NULL, tmp, OBJ_CASE_INSENSITIVE, &name_left )))
        {
            if (!name->len) *name = name_left;  /* symlink destination can be created if missing */
            else if (name_left.len)  /* symlink must have been resolved completely */
            {
                release_object( obj );
                obj = NULL;
                set_error( STATUS_OBJECT_NAME_NOT_FOUND );
            }
        }

        key = (struct key *)obj;
        if (key && (key->flags & KEY_WOWSHARE) && (attr & OBJ_KEY_WOW64) && !name->str)
        {
            key = get_parent( key );
            release_object( obj );
            return grab_object( key );
        }

        return obj;
    }

    if (!name->str) return NULL;

    tmp.str = name->str;
    tmp.len = get_path_element( name->str, name->len );

    if (tmp.len > MAX_NAME_LEN * sizeof(WCHAR))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return 0;
    }

    /* skip trailing backslashes */
    for (next = tmp.len; next < name->len; next += sizeof(WCHAR))
        if (name->str[next / sizeof(WCHAR)] != '\\') break;

    if (!(found = find_subkey( key, tmp, &index )))
    {
        if ((key->flags & KEY_WOWSHARE) && (attr & OBJ_KEY_WOW64))
        {
            /* try in the 64-bit parent */
            key = get_parent( key );
            if (!(found = find_subkey( key, tmp, &index ))) return grab_object( key );
        }
    }

    if (!found)
    {
        if (next < name->len)  /* path still has elements */
            set_error( STATUS_OBJECT_NAME_NOT_FOUND );
        else  /* only trailing backslashes */
            name->len = tmp.len;
        return NULL;
    }

    if (next < name->len)  /* move to the next element */
    {
        name->str += next / sizeof(WCHAR);
        name->len -= next;
        if ((attr & OBJ_KEY_WOW64) && found->wow6432node && !is_wow6432node( name->str, name->len ))
            found = found->wow6432node;
    }
    else
    {
        name->str = NULL;
        name->len = 0;
    }
    return grab_object( found );
}

static int key_link_name( struct object *obj, struct object_name *name, struct object *parent )
{
    struct key *key = (struct key *)obj;
    struct key *parent_key = (struct key *)parent;
    struct unicode_str tmp;
    int index;

    if (parent->ops != &key_ops)
    {
        /* only the root key can be created inside a normal directory */
        if (!root_key) return directory_link_name( obj, name, parent );
        set_error( STATUS_OBJECT_NAME_NOT_FOUND );
        return 0;
    }

    if (parent_key->last_subkey + 1 == parent_key->nb_subkeys)
    {
        /* need to grow the array */
        if (!grow_subkeys( parent_key )) return 0;
    }
    tmp.str = name->name;
    tmp.len = name->len;
    find_subkey( parent_key, tmp, &index );

    parent_key->last_subkey++;
    if (index < parent_key->last_subkey)
        memmove( &parent_key->subkeys[index + 1], &parent_key->subkeys[index],
                 (parent_key->last_subkey - index) * sizeof(*parent_key->subkeys) );
    parent_key->subkeys[index] = (struct key *)grab_object( key );
    if (name->len > parent_key->max_subkey_len) parent_key->max_subkey_len = name->len;
    if (is_wow6432node( name->name, name->len ) &&
        (!parent_key->obj.name || !is_wow6432node( parent_key->obj.name->name, parent_key->obj.name->len )))
        parent_key->wow6432node = key;
    name->parent = parent;
    return 1;
}

static void key_unlink_name( struct object *obj, struct object_name *name )
{
    struct key *key = (struct key *)obj;
    struct key *parent = (struct key *)name->parent;
    int i, nb_subkeys;

    if (!parent) return;

    if (parent->obj.ops != &key_ops)
    {
        unlink_name( name );
        return;
    }

    if (parent->last_subkey >= 0 && parent->subkeys[parent->last_subkey] == key)
    {
        i = parent->last_subkey;
    }
    else
    {
        /* unlink_named_object() has already cleared key->obj.name, so do not
         * call find_subkey() which dereferences subkeys[mid]->obj.name. */
        int min = 0, max = parent->last_subkey;
        i = -1;
        while (min <= max)
        {
            int mid = (min + max) / 2;
            struct key *sub = parent->subkeys[mid];
            const struct object_name *sub_name;
            data_size_t len;
            int res;

            if (sub == key)
            {
                i = mid;
                break;
            }
            sub_name = sub->obj.name;
            if (!sub_name) break;
            len = min( sub_name->len, name->len );
            res = memicmp_strW( sub_name->name, name->name, len );
            if (!res) res = (sub_name->len > name->len) - (sub_name->len < name->len);
            if (res > 0) max = mid - 1;
            else if (res < 0) min = mid + 1;
            else
            {
                i = mid;
                break;
            }
        }
        if (i < 0 || parent->subkeys[i] != key)
        {
            for (i = 0; i <= parent->last_subkey; i++)
                if (parent->subkeys[i] == key) break;
        }
    }
    assert( i <= parent->last_subkey );
    if (i < parent->last_subkey)
        memmove( &parent->subkeys[i], &parent->subkeys[i + 1],
                 (parent->last_subkey - i) * sizeof(*parent->subkeys) );
    parent->last_subkey--;
    if ((name->len && name->len == parent->max_subkey_len) ||
        (key->classlen && key->classlen == parent->max_class_len))
        parent->flags |= KEY_MAXLEN_DIRTY;
    name->parent = NULL;
    if (parent->wow6432node == key) parent->wow6432node = NULL;
    release_object( key );

    /* try to shrink the array */
    nb_subkeys = parent->nb_subkeys;
    if (nb_subkeys > MIN_SUBKEYS && parent->last_subkey < nb_subkeys / 2)
    {
        struct key **new_subkeys;
        nb_subkeys -= nb_subkeys / 3;  /* shrink by 33% */
        if (nb_subkeys < MIN_SUBKEYS) nb_subkeys = MIN_SUBKEYS;
        if (!(new_subkeys = realloc( parent->subkeys, nb_subkeys * sizeof(*new_subkeys) ))) return;
        parent->subkeys = new_subkeys;
        parent->nb_subkeys = nb_subkeys;
    }
}

static unsigned int get_key_handle_tag( struct key *key, struct process *process, obj_handle_t hkey )
{
    struct key_handle_tag *t;

    LIST_FOR_EACH_ENTRY( t, &key->handle_tags, struct key_handle_tag, entry )
    {
        if (t->process == process && t->hkey == hkey) return t->tag;
    }
    return 0;
}

static void set_key_handle_tag( struct key *key, struct process *process, obj_handle_t hkey, unsigned int tag )
{
    struct key_handle_tag *t;

    tag &= 0xFFFF;
    LIST_FOR_EACH_ENTRY( t, &key->handle_tags, struct key_handle_tag, entry )
    {
        if (t->process == process && t->hkey == hkey)
        {
            t->tag = tag;
            return;
        }
    }
    if ((t = mem_alloc( sizeof(*t) )))
    {
        t->process = process;
        t->hkey    = hkey;
        t->tag     = tag;
        list_add_head( &key->handle_tags, &t->entry );
    }
}

static int delete_key( struct key *key, int recurse, int *apc_queued );

static int key_tree_has_other_handles( const struct key *key, const struct key *closing )
{
    int i;
    unsigned int min_handles = (key == closing) ? 2 : 1;

    if (key->obj.handle_count >= min_handles) return 1;
    for (i = 0; i <= key->last_subkey; i++)
        if (key_tree_has_other_handles( key->subkeys[i], closing )) return 1;
    return 0;
}

/* close the notification associated with a handle */
static int key_close_handle( struct object *obj, struct process *process, obj_handle_t handle )
{
    struct key * key = (struct key *) obj;
    struct notify *notify = find_notify( key, process, handle );
    struct key_handle_tag *t, *next;
    struct key *cur;

    if (notify) do_notification( key, notify, 1, STATUS_NOTIFY_CLEANUP );
    LIST_FOR_EACH_ENTRY_SAFE( t, next, &key->handle_tags, struct key_handle_tag, entry )
    {
        if (t->process == process && t->hkey == handle)
        {
            list_remove( &t->entry );
            free( t );
            break;
        }
    }
    if (app_hive_count)
    {
        for (cur = key; cur; cur = get_parent( cur ))
        {
            if (cur->flags & KEY_APP_HIVE)
            {
                if (!(cur->flags & KEY_DELETED) && !key_tree_has_other_handles( cur, key ))
                {
                    unsigned int saved_err = get_error();
                    delete_key( cur, 1, NULL );
                    set_error( saved_err );
                }
                break;
            }
        }
    }
    return 1;  /* ok to close */
}

static void key_destroy( struct object *obj )
{
    int i;
    struct list *ptr;
    struct key *key = (struct key *)obj;
    assert( obj->ops == &key_ops );

    if (key->flags & KEY_APP_HIVE) app_hive_count--;

    free( key->class );
    for (i = 0; i <= key->last_value; i++)
    {
        free( key->values[i].name );
        free( key->values[i].data );
    }
    free( key->values );
    for (i = 0; i <= key->last_subkey; i++)
    {
        key->subkeys[i]->obj.name->parent = NULL;
        release_object( key->subkeys[i] );
    }
    free( key->subkeys );
    /* unconditionally notify everything waiting on this key */
    while ((ptr = list_head( &key->notify_list )))
    {
        struct notify *notify = LIST_ENTRY( ptr, struct notify, entry );
        do_notification( key, notify, 1, STATUS_NOTIFY_CLEANUP );
    }
    while ((ptr = list_head( &key->handle_tags )))
    {
        struct key_handle_tag *t = LIST_ENTRY( ptr, struct key_handle_tag, entry );
        list_remove( &t->entry );
        free( t );
    }
}

/* mark a key and all its parents as dirty (modified) */
static void make_dirty( struct key *key )
{
    ++reg_dirty_gen;
    while (key)
    {
        if (key->flags & KEY_VOLATILE) return;
        key->flags |= KEY_DIRTY;
        key->dirty_gen = reg_dirty_gen;
        key = get_parent( key );
    }
}

/* mark a key and all its subkeys as clean (not modified) up to snapshot_gen */
static void make_clean_gen( struct key *key, unsigned long long snapshot_gen )
{
    int i;

    if (key->flags & KEY_VOLATILE) return;
    if (!(key->flags & KEY_DIRTY)) return;
    if (key->dirty_gen <= snapshot_gen) key->flags &= ~KEY_DIRTY;
    for (i = 0; i <= key->last_subkey; i++) make_clean_gen( key->subkeys[i], snapshot_gen );
}

/* go through all the notifications and send them if necessary */
static int check_notify( struct key *key, unsigned int change, int not_subtree )
{
    struct list *ptr, *next;
    int apc_queued = 0;

    LIST_FOR_EACH_SAFE( ptr, next, &key->notify_list )
    {
        struct notify *n = LIST_ENTRY( ptr, struct notify, entry );
        if ( n->waiter_count && ( not_subtree || n->subtree ) && ( change & n->filter ) )
            apc_queued |= do_notification( key, n, 0, STATUS_SUCCESS );
    }
    return apc_queued;
}

/* update key modification time */
static int touch_key( struct key *key, unsigned int change )
{
    int apc_queued = 0;

    key->modif = current_time;
    make_dirty( key );

    /* do notifications */
    if (!list_empty( &key->notify_list )) apc_queued |= check_notify( key, change, 1 );
    if (subtree_notify_count)
    {
        for (key = get_parent( key ); key; key = get_parent( key ))
            if (!list_empty( &key->notify_list )) apc_queued |= check_notify( key, change, 0 );
    }
    return apc_queued;
}

/* get the wow6432node key if any, grabbing it and releasing the original key */
static struct key *grab_wow6432node( struct key *key )
{
    struct key *ret = key->wow6432node;

    if (!ret) return key;
    if (ret->flags & KEY_WOWSHARE) return key;
    grab_object( ret );
    release_object( key );
    return ret;
}

/* recursively obtain the wow6432node parent key if any */
static struct key *get_wow6432node( struct key *key )
{
    struct key *parent, *ret;
    struct unicode_str name;
    int index;

    if (!key)
        return NULL;

    if (key->wow6432node)
        return key->wow6432node;

    parent = get_parent( key );
    if (parent && key == parent->wow6432node)
        return key;

    if (!(ret = get_wow6432node( parent )))
        return key;

    name.str = key->obj.name->name;
    name.len = key->obj.name->len;
    return find_subkey( ret, name, &index );
}

/* get the real parent key, taking wow6432node into account */
static struct object *get_wow6432_parent( struct key *parent, unsigned int access, struct unicode_str name )
{
    if (parent && !(access & KEY_WOW64_64KEY) && !is_wow6432node( name.str, name.len ))
    {
        struct key *key = get_wow6432node( parent );
        if (key && ((access & KEY_WOW64_32KEY) || (key->flags & KEY_WOWSHARE))) return &key->obj;
    }
    return &parent->obj;
}

/* recursively create a subkey (for internal use only) */
static struct key *create_key_recursive( struct key *root, struct unicode_str name, timeout_t modif,
                                         int *followed_symlink )
{
    struct key *key, *parent = (struct key *)grab_object( root );
    struct key_init_data data = { .modif = modif };
    struct object_params params = { .ops = &key_ops, .name = name, .attr = OBJ_OPENIF, .init_data = &data };
    data_size_t len = name.len;
    unsigned int depth = 0;
    struct key *cur;

    if (followed_symlink) *followed_symlink = 0;

    for (cur = root; cur; cur = get_parent( cur ))
    {
        if (++depth >= MAX_REG_KEY_DEPTH)
        {
            release_object( parent );
            set_error( STATUS_INVALID_PARAMETER );
            return NULL;
        }
    }

    while (len)
    {
        if (++depth > MAX_REG_KEY_DEPTH)
        {
            release_object( parent );
            set_error( STATUS_INVALID_PARAMETER );
            return NULL;
        }
        data.options = (parent->flags & KEY_VOLATILE) ? REG_OPTION_VOLATILE : 0;
        params.name.len = get_path_element( params.name.str, len );
        params.root = &parent->obj;
        key = create_named_object( &params );
        if (key && followed_symlink)
        {
            if ((parent->flags & KEY_SYMLINK) || (key->flags & KEY_SYMLINK) ||
                get_parent( key ) != parent || !key->obj.name ||
                key->obj.name->len != params.name.len ||
                memicmp_strW( key->obj.name->name, params.name.str, params.name.len ))
                *followed_symlink = 1;
        }
        release_object( parent );
        if (!key) return NULL;
        parent = key;

        /* skip trailing \\ and move to the next element */
        if (params.name.len < len)
        {
            params.name.len += sizeof(WCHAR);
            params.name.str += params.name.len / sizeof(WCHAR);
            len -= params.name.len;
        }
        else break;
    }
    return parent;
}

/* query information about a key or a subkey */
static void enum_key( struct key *key, obj_handle_t hkey, int query, int index, int info_class,
                      struct enum_key_reply *reply )
{
    int i;
    data_size_t len, namelen, classlen;
    WCHAR *fullname = NULL;
    char *data;

    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        return;
    }

    if (!query)  /* enumerate subkey by index */
    {
        if ((index < 0) || (index > key->last_subkey))
        {
            set_error( STATUS_NO_MORE_ENTRIES );
            return;
        }
        key = key->subkeys[index];
    }

    namelen = key->obj.name->len;
    classlen = key->classlen;
    reply->flags = 0;

    switch(info_class)
    {
    case KeyNameInformation:
        if (!(fullname = key_get_full_name( &key->obj, ~0u, &namelen ))) return;
        /* fall through */
    case KeyBasicInformation:
        classlen = 0; /* only return the name */
        /* fall through */
    case KeyNodeInformation:
        reply->max_subkey = 0;
        reply->max_class  = 0;
        reply->max_value  = 0;
        reply->max_data   = 0;
        reply->namelen    = namelen;
        break;
    case KeyFullInformation:
    case KeyCachedInformation:
        if (key->flags & KEY_MAXLEN_DIRTY)
        {
            data_size_t max_subkey = 0, max_class = 0;
            data_size_t max_value = 0, max_data = 0;
            for (i = 0; i <= key->last_subkey; i++)
            {
                if (key->subkeys[i]->obj.name->len > max_subkey) max_subkey = key->subkeys[i]->obj.name->len;
                if (key->subkeys[i]->classlen > max_class) max_class = key->subkeys[i]->classlen;
            }
            for (i = 0; i <= key->last_value; i++)
            {
                if (key->values[i].namelen > max_value) max_value = key->values[i].namelen;
                if (key->values[i].len > max_data) max_data = key->values[i].len;
            }
            key->max_subkey_len = max_subkey;
            key->max_class_len  = max_class;
            key->max_value_len  = max_value;
            key->max_data_len   = max_data;
            key->flags &= ~KEY_MAXLEN_DIRTY;
        }
        reply->max_subkey = key->max_subkey_len;
        reply->max_class  = key->max_class_len;
        reply->max_value  = key->max_value_len;
        reply->max_data   = key->max_data_len;
        reply->namelen    = namelen;
        if (info_class == KeyCachedInformation)
            classlen = 0; /* don't return any data, only its size */
        namelen = 0;  /* don't return name */
        break;
    case KeyFlagsInformation:
        reply->flags      = key->wow64_flags;
        reply->max_subkey = (key->flags & KEY_VOLATILE) ? 1 : 0;
        reply->max_class  = key->control_flags;
        reply->namelen    = 0;
        namelen = classlen = 0;
        break;
    case KeyVirtualizationInformation:
        reply->flags   = key->virt_flags;
        reply->namelen = 0;
        namelen = classlen = 0;
        break;
    case KeyHandleTagsInformation:
        reply->flags   = get_key_handle_tag( key, current->process, hkey );
        reply->namelen = 0;
        namelen = classlen = 0;
        break;
    case KeyTrustInformation:
        reply->flags   = 0;
        reply->namelen = 0;
        namelen = classlen = 0;
        break;
    default:
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }
    reply->subkeys = key->last_subkey + 1;
    reply->values  = key->last_value + 1;
    reply->modif   = key->modif;
    reply->total   = namelen + classlen;

    len = min( reply->total, get_reply_max_size() );
    if (len && (data = set_reply_data_size( len )))
    {
        if (len > namelen)
        {
            data = mem_append( data, key->obj.name->name, namelen );
            memcpy( data, key->class, len - namelen );
        }
        else if (info_class == KeyNameInformation)
        {
            memcpy( data, fullname, len );
        }
        else
        {
            memcpy( data, key->obj.name->name, len );
        }
    }
    free( fullname );
    if (debug_level > 1) dump_operation( key, NULL, "Enum" );
}

/* rename a key and its values */
static int rename_key( struct key *key, struct unicode_str new_name )
{
    struct object_name *new_name_ptr;
    struct key *parent = get_parent( key );
    struct unicode_str cur_name;
    data_size_t len, old_len;
    int index, cur_index;

    /* changing to a path is not allowed */
    len = get_path_element( new_name.str, new_name.len );
    if (!len || len != new_name.len || len > MAX_NAME_LEN * sizeof(WCHAR))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return 0;
    }

    /* check for existing subkey with the same name */
    if (!parent || find_subkey( parent, new_name, &index ))
    {
        set_error( STATUS_CANNOT_DELETE );
        return 0;
    }

    if (key == parent->wow6432node || is_wow6432node( new_name.str, new_name.len ))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return 0;
    }

    if (!(new_name_ptr = mem_alloc( offsetof( struct object_name, name[new_name.len / sizeof(WCHAR)] ))))
        return 0;

    new_name_ptr->obj = &key->obj;
    new_name_ptr->len = new_name.len;
    new_name_ptr->parent = &parent->obj;
    memcpy( new_name_ptr->name, new_name.str, new_name.len );

    cur_name.str = key->obj.name->name;
    cur_name.len = old_len = key->obj.name->len;
    if (find_subkey( parent, cur_name, &cur_index ) != key)
    {
        for (cur_index = 0; cur_index <= parent->last_subkey; cur_index++)
            if (parent->subkeys[cur_index] == key) break;
    }
    assert( cur_index <= parent->last_subkey );

    if (cur_index < index)
    {
        --index;
        if (cur_index < index)
            memmove( &parent->subkeys[cur_index], &parent->subkeys[cur_index + 1],
                     (index - cur_index) * sizeof(*parent->subkeys) );
    }
    else if (cur_index > index)
    {
        memmove( &parent->subkeys[index + 1], &parent->subkeys[index],
                 (cur_index - index) * sizeof(*parent->subkeys) );
    }
    parent->subkeys[index] = key;

    free( key->obj.name );
    key->obj.name = new_name_ptr;

    if (new_name.len > parent->max_subkey_len) parent->max_subkey_len = new_name.len;
    else if (old_len == parent->max_subkey_len && new_name.len < old_len)
        parent->flags |= KEY_MAXLEN_DIRTY;

    if (debug_level > 1) dump_operation( key, NULL, "Rename" );
    return touch_key( key, REG_NOTIFY_CHANGE_NAME );
}

/* delete a key and its values */
static int delete_key( struct key *key, int recurse, int *apc_queued )
{
    struct key *parent;
    int queued;

    if (key->flags & KEY_DELETED) return 1;

    if (!(parent = get_parent( key )))
    {
        set_error( STATUS_ACCESS_DENIED );
        return 0;
    }
    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        return 0;
    }

    if (recurse)
    {
        while (key->last_subkey >= 0)
            if (!delete_key( key->subkeys[key->last_subkey], 1, apc_queued )) return 0;
    }
    else if (key->last_subkey >= 0)  /* we can only delete a key that has no subkeys */
    {
        set_error( STATUS_CANNOT_DELETE );
        return 0;
    }

    if (debug_level > 1) dump_operation( key, NULL, "Delete" );
    key->flags |= KEY_DELETED;
    unlink_named_object( &key->obj );
    queued = touch_key( parent, REG_NOTIFY_CHANGE_NAME );
    if (apc_queued) *apc_queued |= queued;
    return 1;
}

/* try to grow the array of values; return 1 if OK, 0 on error */
static int grow_values( struct key *key )
{
    struct key_value *new_val;
    int nb_values;

    if (key->nb_values)
    {
        nb_values = key->nb_values + (key->nb_values / 2);  /* grow by 50% */
        if (!(new_val = realloc( key->values, nb_values * sizeof(*new_val) )))
        {
            set_error( STATUS_NO_MEMORY );
            return 0;
        }
    }
    else
    {
        nb_values = MIN_VALUES;
        if (!(new_val = mem_alloc( nb_values * sizeof(*new_val) ))) return 0;
    }
    key->values = new_val;
    key->nb_values = nb_values;
    return 1;
}

/* find the named value of a given key and return its index in the array */
static struct key_value *find_value( const struct key *key, struct unicode_str name, int *index )
{
    int i, min, max, res;
    data_size_t len;

    min = 0;
    max = key->last_value;
    while (min <= max)
    {
        i = (min + max) / 2;
        len = min( key->values[i].namelen, name.len );
        res = memicmp_strW( key->values[i].name, name.str, len );
        if (!res) res = key->values[i].namelen - name.len;
        if (!res)
        {
            *index = i;
            return &key->values[i];
        }
        if (res > 0) max = i - 1;
        else min = i + 1;
    }
    *index = min;  /* this is where we should insert it */
    return NULL;
}

/* insert a new value; the index must have been returned by find_value */
static struct key_value *insert_value( struct key *key, struct unicode_str name, int index )
{
    struct key_value *value;
    WCHAR *new_name = NULL;

    if (name.len > MAX_VALUE_LEN * sizeof(WCHAR))
    {
        set_error( STATUS_NAME_TOO_LONG );
        return NULL;
    }
    if (key->last_value + 1 == key->nb_values)
    {
        if (!grow_values( key )) return NULL;
    }
    if (name.len && !(new_name = memdup( name.str, name.len ))) return NULL;
    key->last_value++;
    if (index < key->last_value)
        memmove( &key->values[index + 1], &key->values[index],
                 (key->last_value - index) * sizeof(*key->values) );
    value = &key->values[index];
    value->name    = new_name;
    value->namelen = name.len;
    value->len     = 0;
    value->data    = NULL;
    if (name.len > key->max_value_len) key->max_value_len = name.len;
    return value;
}

/* set a key value */
static int set_value( struct key *key, struct unicode_str name,
                      int type, const void *data, data_size_t len )
{
    struct key_value *value;
    void *ptr = NULL;
    data_size_t old_len;
    int index;

    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        return 0;
    }

    if ((value = find_value( key, name, &index )))
    {
        /* check if the new value is identical to the existing one */
        if (value->type == type && value->len == len &&
            value->data && !memcmp( value->data, data, len ))
        {
            if (debug_level > 1) dump_operation( key, value, "Skip setting" );
            return 0;
        }
    }

    if (key->flags & KEY_SYMLINK)
    {
        if (type != REG_LINK || name.len != symlink_str.len ||
            memicmp_strW( name.str, symlink_str.str, name.len ))
        {
            set_error( STATUS_ACCESS_DENIED );
            return 0;
        }
    }

    if (len && !(ptr = memdup( data, len ))) return 0;

    old_len = value ? value->len : 0;
    if (!value)
    {
        if (!(value = insert_value( key, name, index )))
        {
            free( ptr );
            return 0;
        }
    }
    else free( value->data ); /* already existing, free previous data */

    value->type  = type;
    value->len   = len;
    value->data  = ptr;
    if (len > key->max_data_len) key->max_data_len = len;
    else if (old_len && old_len == key->max_data_len && len < old_len)
        key->flags |= KEY_MAXLEN_DIRTY;
    if (debug_level > 1) dump_operation( key, value, "Set" );
    return touch_key( key, REG_NOTIFY_CHANGE_LAST_SET );
}

/* get a key value */
static void get_value( struct key *key, struct unicode_str name, int *type, data_size_t *len )
{
    struct key_value *value;
    int index;

    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        return;
    }

    if ((value = find_value( key, name, &index )))
    {
        *type = value->type;
        *len  = value->len;
        if (value->data) set_reply_data( value->data, min( value->len, get_reply_max_size() ));
        if (debug_level > 1) dump_operation( key, value, "Get" );
    }
    else
    {
        *type = -1;
        set_error( STATUS_OBJECT_NAME_NOT_FOUND );
    }
}

/* enumerate a key value */
static void enum_value( struct key *key, int i, int info_class, struct enum_key_value_reply *reply )
{
    struct key_value *value;

    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        return;
    }

    if (i < 0 || i > key->last_value) set_error( STATUS_NO_MORE_ENTRIES );
    else
    {
        void *data;
        data_size_t namelen, maxlen;

        value = &key->values[i];
        reply->type = value->type;
        namelen = value->namelen;

        switch(info_class)
        {
        case KeyValueBasicInformation:
            reply->total = namelen;
            break;
        case KeyValueFullInformation:
            reply->total = namelen + value->len;
            break;
        case KeyValuePartialInformation:
            reply->total = value->len;
            namelen = 0;
            break;
        default:
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }

        reply->namelen = namelen;
        maxlen = min( reply->total, get_reply_max_size() );
        if (maxlen && ((data = set_reply_data_size( maxlen ))))
        {
            if (maxlen > namelen)
            {
                data = mem_append( data, value->name, namelen );
                memcpy( data, value->data, maxlen - namelen );
            }
            else
            {
                memcpy( data, value->name, maxlen );
            }
        }
        if (debug_level > 1) dump_operation( key, value, "Enum" );
    }
}

/* delete a value */
static int delete_value( struct key *key, struct unicode_str name )
{
    struct key_value *value;
    int index, nb_values, apc_queued;

    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        return 0;
    }

    if (!(value = find_value( key, name, &index )))
    {
        set_error( STATUS_OBJECT_NAME_NOT_FOUND );
        return 0;
    }
    if (debug_level > 1) dump_operation( key, value, "Delete" );
    if ((value->namelen && value->namelen == key->max_value_len) ||
        (value->len && value->len == key->max_data_len))
        key->flags |= KEY_MAXLEN_DIRTY;
    free( value->name );
    free( value->data );
    if (index < key->last_value)
        memmove( &key->values[index], &key->values[index + 1],
                 (key->last_value - index) * sizeof(*key->values) );
    key->last_value--;
    apc_queued = touch_key( key, REG_NOTIFY_CHANGE_LAST_SET );

    /* try to shrink the array */
    nb_values = key->nb_values;
    if (nb_values > MIN_VALUES && key->last_value < nb_values / 2)
    {
        struct key_value *new_val;
        nb_values -= nb_values / 3;  /* shrink by 33% */
        if (nb_values < MIN_VALUES) nb_values = MIN_VALUES;
        if (!(new_val = realloc( key->values, nb_values * sizeof(*new_val) ))) return apc_queued;
        key->values = new_val;
        key->nb_values = nb_values;
    }
    return apc_queued;
}

/* get the registry key corresponding to an hkey handle */
static struct key *get_hkey_obj( obj_handle_t hkey, unsigned int access )
{
    struct key *key = (struct key *)get_handle_obj( current->process, hkey, access, &key_ops );

    if (key && key->flags & KEY_DELETED)
    {
        set_error( STATUS_KEY_DELETED );
        release_object( key );
        key = NULL;
    }
    return key;
}

/* read a line from the input file */
static int read_next_line( struct file_load_info *info )
{
    char *newbuf;
    size_t newlen, pos = 0;

    info->line++;
    for (;;)
    {
        size_t chunk = info->len - pos;
        if (chunk > INT_MAX) chunk = INT_MAX;
        if (!fgets( info->buffer + pos, (int)chunk, info->file ))
            return (pos != 0);  /* EOF */
        pos += strlen( info->buffer + pos );
        if (pos > 0 && info->buffer[pos - 1] == '\n')
        {
            /* got a full line */
            info->buffer[--pos] = 0;
            if (pos > 0 && info->buffer[pos - 1] == '\r') info->buffer[pos - 1] = 0;
            return 1;
        }
        if (pos < info->len - 1) return 1;  /* EOF or embedded NUL */

        if (info->len >= MAX_REG_LINE_LEN)
        {
            set_error( STATUS_NOT_REGISTRY_FILE );
            return -1;
        }
        /* need to enlarge the buffer */
        newlen = info->len + info->len / 2;
        if (newlen < info->len || newlen > MAX_REG_LINE_LEN) newlen = MAX_REG_LINE_LEN;
        if (!(newbuf = realloc( info->buffer, newlen )))
        {
            set_error( STATUS_NO_MEMORY );
            return -1;
        }
        info->buffer = newbuf;
        info->len = newlen;
    }
}

/* make sure the temp buffer holds enough space */
static int get_file_tmp_space( struct file_load_info *info, size_t size )
{
    WCHAR *tmp;
    if (info->tmplen >= size) return 1;
    if (!(tmp = realloc( info->tmp, size )))
    {
        set_error( STATUS_NO_MEMORY );
        return 0;
    }
    info->tmp = tmp;
    info->tmplen = size;
    return 1;
}

/* report an error while loading an input file */
static void file_read_error( const char *err, struct file_load_info *info )
{
    if (info->filename)
        fprintf( stderr, "%s:%d: %s '%s'\n", info->filename, info->line, err, info->buffer );
    else
        fprintf( stderr, "<fd>:%d: %s '%s'\n", info->line, err, info->buffer );
}

/* convert a data type tag to a value type */
static int get_data_type( const char *buffer, int *type, int *parse_type )
{
    struct data_type { const char *tag; int len; int type; int parse_type; };

    static const struct data_type data_types[] =
    {                   /* actual type */  /* type to assume for parsing */
        { "\"",        1,   REG_SZ,              REG_SZ },
        { "str:\"",    5,   REG_SZ,              REG_SZ },
        { "str(2):\"", 8,   REG_EXPAND_SZ,       REG_SZ },
        { "str(7):\"", 8,   REG_MULTI_SZ,        REG_SZ },
        { "hex:",      4,   REG_BINARY,          REG_BINARY },
        { "dword:",    6,   REG_DWORD,           REG_DWORD },
        { "hex(",      4,   -1,                  REG_BINARY },
        { NULL,        0,    0,                  0 }
    };

    const struct data_type *ptr;
    char *end;

    for (ptr = data_types; ptr->tag; ptr++)
    {
        if (strncmp( ptr->tag, buffer, ptr->len )) continue;
        *parse_type = ptr->parse_type;
        if ((*type = ptr->type) != -1) return ptr->len;
        /* "hex(xx):" is special */
        *type = (int)strtoul( buffer + 4, &end, 16 );
        if ((end <= buffer) || strncmp( end, "):", 2 )) return 0;
        return end + 2 - buffer;
    }
    return 0;
}

/* load and create a key from the input file */
static struct key *load_key( struct key *base, const char *buffer, int prefix_len,
                             struct file_load_info *info, timeout_t *modif )
{
    WCHAR *p;
    struct unicode_str name, rel_name;
    struct key *start_key = base, *res_key;
    int res, clean = 1, followed_symlink = 0;
    unsigned int mod;
    data_size_t len, nchars, k, sep_idx = 0, parent_len = 0;

    if (!get_file_tmp_space( info, strlen(buffer) * sizeof(WCHAR) )) return NULL;

    len = info->tmplen;
    if ((res = parse_strW( info->tmp, &len, buffer, ']' )) == -1)
    {
        file_read_error( "Malformed key", info );
        return NULL;
    }
    if (sscanf( buffer + res, " %u", &mod ) == 1)
        *modif = (timeout_t)mod * TICKS_PER_SEC + ticks_1601_to_1970;
    else
        *modif = current_time;

    p = info->tmp;
    while (prefix_len && *p) { if (*p++ == '\\') prefix_len--; }

    if (!*p)
    {
        if (prefix_len > 1)
        {
            file_read_error( "Malformed key", info );
            return NULL;
        }
        /* empty key name, return base key */
        return (struct key *)grab_object( base );
    }
    name.str = p;
    name.len = len - (p - info->tmp + 1) * sizeof(WCHAR);
    nchars = name.len / sizeof(WCHAR);

    for (k = 0; k < nchars; k++)
    {
        if (name.str[k] == '\\')
        {
            if (k == 0 || k == nchars - 1 || name.str[k - 1] == '\\') clean = 0;
            sep_idx = k;
        }
    }

    rel_name = name;
    if (clean && sep_idx > 0)
    {
        parent_len = sep_idx * sizeof(WCHAR);
        if (info->last_key)
        {
            if (parent_len == info->last_path_len &&
                !memcmp( name.str, info->last_path, parent_len ))
            {
                start_key = info->last_key;
                rel_name.str = name.str + sep_idx + 1;
                rel_name.len = name.len - parent_len - sizeof(WCHAR);
            }
            else if (info->last_parent_len && parent_len == info->last_parent_len &&
                     !memcmp( name.str, info->last_path, parent_len ))
            {
                struct key *lp = get_parent( info->last_key );
                if (lp)
                {
                    start_key = lp;
                    rel_name.str = name.str + sep_idx + 1;
                    rel_name.len = name.len - parent_len - sizeof(WCHAR);
                }
            }
        }
    }

    res_key = create_key_recursive( start_key, rel_name, 0, &followed_symlink );
    if (res_key && clean && !followed_symlink && !(res_key->flags & KEY_SYMLINK))
    {
        if (name.len > info->last_path_cap)
        {
            size_t new_cap = info->last_path_cap ? info->last_path_cap * 2 : 512;
            WCHAR *new_path;
            while (new_cap < name.len) new_cap *= 2;
            if ((new_path = realloc( info->last_path, new_cap )))
            {
                info->last_path = new_path;
                info->last_path_cap = new_cap;
            }
        }
        if (info->last_path && name.len <= info->last_path_cap)
        {
            if (info->last_key) release_object( info->last_key );
            info->last_key = (struct key *)grab_object( res_key );
            memcpy( info->last_path, name.str, name.len );
            info->last_path_len = name.len;
            info->last_parent_len = parent_len;
        }
    }
    else if (followed_symlink || (res_key && (res_key->flags & KEY_SYMLINK)))
    {
        if (info->last_key)
        {
            release_object( info->last_key );
            info->last_key = NULL;
            info->last_path_len = 0;
            info->last_parent_len = 0;
        }
    }
    return res_key;
}

/* update the modification time of a key (and its parents) after it has been loaded from a file */
static void update_key_time( struct key *key, timeout_t modif )
{
    while (key && !key->modif)
    {
        key->modif = modif;
        key = get_parent( key );
    }
}

/* load a global option from the input file */
static int load_global_option( const char *buffer, struct file_load_info *info )
{
    const char *p;

    if (!strncmp( buffer, "#arch=", 6 ))
    {
        enum prefix_type type;
        p = buffer + 6;
        if (!strcmp( p, "win32" )) type = PREFIX_32BIT;
        else if (!strcmp( p, "win64" )) type = PREFIX_64BIT;
        else
        {
            file_read_error( "Unknown architecture", info );
            set_error( STATUS_NOT_REGISTRY_FILE );
            return 0;
        }
        if (prefix_type == PREFIX_UNKNOWN) prefix_type = type;
        else if (type != prefix_type)
        {
            file_read_error( "Mismatched architecture", info );
            set_error( STATUS_NOT_REGISTRY_FILE );
            return 0;
        }
    }
    /* ignore unknown options */
    return 1;
}

/* load a key option from the input file */
static int load_key_option( struct key *key, const char *buffer, struct file_load_info *info )
{
    const char *p;
    data_size_t len;

    if (!strncmp( buffer, "#time=", 6 ))
    {
        timeout_t modif = 0;
        for (p = buffer + 6; *p; p++)
        {
            if (*p >= '0' && *p <= '9') modif = (modif << 4) | (*p - '0');
            else if (*p >= 'A' && *p <= 'F') modif = (modif << 4) | (*p - 'A' + 10);
            else if (*p >= 'a' && *p <= 'f') modif = (modif << 4) | (*p - 'a' + 10);
            else break;
        }
        update_key_time( key, modif );
    }
    if (!strncmp( buffer, "#class=", 7 ))
    {
        data_size_t old_classlen = key->classlen;
        struct key *parent = get_parent( key );
        p = buffer + 7;
        if (*p++ != '"') return 0;
        if (!get_file_tmp_space( info, strlen(p) * sizeof(WCHAR) )) return 0;
        len = info->tmplen;
        if (parse_strW( info->tmp, &len, p, '\"' ) == -1) return 0;
        free( key->class );
        if (!(key->class = memdup( info->tmp, len ))) len = 0;
        key->classlen = len;
        if (parent)
        {
            if (len > parent->max_class_len) parent->max_class_len = len;
            else if (old_classlen && old_classlen == parent->max_class_len && len < old_classlen)
                parent->flags |= KEY_MAXLEN_DIRTY;
        }
    }
    if (!strncmp( buffer, "#link", 5 ))
    {
        key->flags |= KEY_SYMLINK;
        if (info->last_key == key)
        {
            release_object( info->last_key );
            info->last_key = NULL;
            info->last_path_len = 0;
            info->last_parent_len = 0;
        }
    }
    /* ignore unknown options */
    return 1;
}

/* parse a comma-separated list of hex digits */
static int parse_hex( unsigned char *dest, data_size_t *len, const char *buffer )
{
    static const signed char hex_val[256] =
    {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
         0, 1, 2, 3, 4, 5, 6, 7, 8, 9,-1,-1,-1,-1,-1,-1,
        -1,10,11,12,13,14,15,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,10,11,12,13,14,15,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    const char *p = buffer;
    data_size_t count = 0, max_len = *len;
    signed char d;

    while ((d = hex_val[(unsigned char)*p]) >= 0)
    {
        unsigned int val = (unsigned int)d;
        p++;
        if ((d = hex_val[(unsigned char)*p]) >= 0)
        {
            val = (val << 4) | (unsigned int)d;
            p++;
            while ((d = hex_val[(unsigned char)*p]) >= 0)
            {
                val = (val << 4) | (unsigned int)d;
                if (val > 0xff) return -1;
                p++;
            }
        }
        if (count++ >= max_len) return -1;  /* dest buffer overflow */
        *dest++ = (unsigned char)val;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '\v' || *p == '\f') p++;
        if (*p == ',') p++;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '\v' || *p == '\f') p++;
    }
    *len = count;
    return p - buffer;
}

/* parse a value name and create the corresponding value */
static struct key_value *parse_value_name( struct key *key, const char *buffer, data_size_t *len,
                                           struct file_load_info *info )
{
    struct key_value *value;
    struct unicode_str name;
    int index;

    if (!get_file_tmp_space( info, strlen(buffer) * sizeof(WCHAR) )) return NULL;
    name.str = info->tmp;
    name.len = info->tmplen;
    if (buffer[0] == '@')
    {
        name.len = 0;
        *len = 1;
    }
    else
    {
        int r = parse_strW( info->tmp, &name.len, buffer + 1, '\"' );
        if (r == -1) goto error;
        *len = r + 1; /* for initial quote */
        name.len -= sizeof(WCHAR);  /* terminating null */
    }
    while (isspace(buffer[*len])) (*len)++;
    if (buffer[*len] != '=') goto error;
    (*len)++;
    while (isspace(buffer[*len])) (*len)++;
    if (!(value = find_value( key, name, &index ))) value = insert_value( key, name, index );
    return value;

 error:
    file_read_error( "Malformed value name", info );
    return NULL;
}

/* load a value from the input file */
static int load_value( struct key *key, const char *buffer, struct file_load_info *info )
{
    DWORD dw;
    void *ptr, *newptr;
    int res, type, parse_type;
    data_size_t maxlen, len, old_len;
    struct key_value *value;

    if (!(value = parse_value_name( key, buffer, &len, info ))) return 0;
    if (!(res = get_data_type( buffer + len, &type, &parse_type ))) goto error;
    buffer += len + res;

    switch(parse_type)
    {
    case REG_SZ:
        if (!get_file_tmp_space( info, strlen(buffer) * sizeof(WCHAR) )) return 0;
        len = info->tmplen;
        if (parse_strW( info->tmp, &len, buffer, '\"' ) == -1) goto error;
        ptr = info->tmp;
        break;
    case REG_DWORD:
        dw = strtoul( buffer, NULL, 16 );
        ptr = &dw;
        len = sizeof(dw);
        break;
    case REG_BINARY:  /* hex digits */
    {
        size_t total_len = 0;
        for (;;)
        {
            size_t chunk_max = 1 + strlen(buffer) / 2;  /* at least 2 chars for one hex byte */
            if (chunk_max > MAX_REG_VALUE_LEN || total_len > MAX_REG_VALUE_LEN - chunk_max)
            {
                set_error( STATUS_NOT_REGISTRY_FILE );
                goto error;
            }
            if (!get_file_tmp_space( info, total_len + chunk_max )) return 0;
            maxlen = (data_size_t)chunk_max;
            if ((res = parse_hex( (unsigned char *)info->tmp + total_len, &maxlen, buffer )) == -1) goto error;
            total_len += maxlen;
            buffer += res;
            while (isspace(*buffer)) buffer++;
            if (!*buffer) break;
            if (*buffer != '\\') goto error;
            if (read_next_line( info ) != 1) goto error;
            buffer = info->buffer;
            while (isspace(*buffer)) buffer++;
        }
        len = (data_size_t)total_len;
        ptr = info->tmp;
        break;
    }
    default:
        assert(0);
        ptr = NULL;  /* keep compiler quiet */
        break;
    }

    if (!len) newptr = NULL;
    else if (!(newptr = memdup( ptr, len ))) return 0;

    old_len = value->len;
    free( value->data );
    value->data = newptr;
    value->len  = len;
    value->type = type;
    if (len > key->max_data_len) key->max_data_len = len;
    else if (old_len && old_len == key->max_data_len && len < old_len)
        key->flags |= KEY_MAXLEN_DIRTY;
    return 1;

 error:
    file_read_error( "Malformed value", info );
    if (value->len && value->len == key->max_data_len) key->flags |= KEY_MAXLEN_DIRTY;
    free( value->data );
    value->data = NULL;
    value->len  = 0;
    value->type = REG_NONE;
    return 0;
}

/* return the length (in path elements) of name that is part of the key name */
/* for instance if key is USER\foo\bar and name is foo\bar\baz, return 2 */
static int get_prefix_len( struct key *key, const char *name, struct file_load_info *info )
{
    WCHAR *p;
    int res;
    data_size_t len;

    if (!get_file_tmp_space( info, strlen(name) * sizeof(WCHAR) )) return 0;

    len = info->tmplen;
    if (parse_strW( info->tmp, &len, name, ']' ) == -1)
    {
        file_read_error( "Malformed key", info );
        return 0;
    }
    for (p = info->tmp; *p; p++) if (*p == '\\') break;
    len = (p - info->tmp) * sizeof(WCHAR);
    for (res = 1; key != root_key; res++)
    {
        if (len == key->obj.name->len && !memicmp_strW( info->tmp, key->obj.name->name, len )) break;
        key = get_parent( key );
    }
    if (key == root_key) res = 0;  /* no matching name */
    return res;
}

/* load all the keys from the input file */
/* prefix_len is the number of key name prefixes to skip, or -1 for autodetection */
static void load_keys( struct key *key, struct key *prefix_key, const char *filename, FILE *f, int prefix_len )
{
    struct key *subkey = NULL;
    struct file_load_info info;
    timeout_t modif = current_time;
    char *p;
    int line_res;

    info.filename = filename;
    info.file   = f;
    info.len    = 256;
    info.tmplen = 256;
    info.line   = 0;
    info.last_key = NULL;
    info.last_path = NULL;
    info.last_path_len = 0;
    info.last_parent_len = 0;
    info.last_path_cap = 0;
    if (!(info.buffer = mem_alloc( info.len ))) return;
    if (!(info.tmp = mem_alloc( info.tmplen )))
    {
        free( info.buffer );
        return;
    }

    if ((read_next_line( &info ) != 1) ||
        strcmp( info.buffer, "WINE REGISTRY Version 2" ))
    {
        set_error( STATUS_NOT_REGISTRY_FILE );
        goto done;
    }

    while ((line_res = read_next_line( &info )) == 1)
    {
        p = info.buffer;
        while (*p && isspace(*p)) p++;
        switch(*p)
        {
        case '[':   /* new key */
            if (subkey)
            {
                update_key_time( subkey, modif );
                release_object( subkey );
            }
            if (prefix_len == -1) prefix_len = get_prefix_len( prefix_key, p + 1, &info );
            if (!(subkey = load_key( key, p + 1, prefix_len, &info, &modif )))
            {
                file_read_error( "Error creating key", &info );
                if (get_error()) goto done;
            }
            break;
        case '@':   /* default value */
        case '\"':  /* value */
            if (subkey)
            {
                if (!load_value( subkey, p, &info ) && get_error()) goto done;
            }
            else file_read_error( "Value without key", &info );
            break;
        case '#':   /* option */
            if (subkey) load_key_option( subkey, p, &info );
            else if (!load_global_option( p, &info )) goto done;
            break;
        case ';':   /* comment */
        case 0:     /* empty line */
            break;
        default:
            file_read_error( "Unrecognized input", &info );
            break;
        }
    }
    if (line_res < 0 && !get_error()) set_error( STATUS_NOT_REGISTRY_FILE );

 done:
    if (subkey)
    {
        update_key_time( subkey, modif );
        release_object( subkey );
    }
    if (info.last_key) release_object( info.last_key );
    free( info.last_path );
    free( info.buffer );
    free( info.tmp );
}

/* load a part of the registry from a file */
static void load_registry( struct key *key, struct key *prefix_key, obj_handle_t handle )
{
    struct file *file;
    int unix_fd, fd;

    if (!(file = get_file_obj( current->process, handle, FILE_READ_DATA ))) return;
    unix_fd = get_file_unix_fd( file );
    if (unix_fd == -1)
    {
        release_object( file );
        set_error( STATUS_INVALID_HANDLE );
        return;
    }
    fd = dup( unix_fd );
    release_object( file );
    if (fd == -1)
    {
        file_set_error();
        return;
    }
    {
        FILE *f = fdopen( fd, "r" );
        if (f)
        {
            setvbuf( f, NULL, _IOFBF, 65536 );
            load_keys( key, prefix_key, NULL, f, -1 );
            fclose( f );
        }
        else
        {
            file_set_error();
            close( fd );
        }
    }
}

/* load one of the initial registry files */
static int load_init_registry_from_file( const char *filename, struct key *key )
{
    FILE *f;

    if ((f = fopen( filename, "r" )))
    {
        setvbuf( f, NULL, _IOFBF, 65536 );
        load_keys( key, key, filename, f, 0 );
        fclose( f );
        if (get_error() == STATUS_NOT_REGISTRY_FILE)
        {
            fprintf( stderr, "%s is not a valid registry file\n", filename );
            return 1;
        }
    }

    assert( save_branch_count < MAX_SAVE_BRANCH_INFO );

    save_branch_info[save_branch_count].filename = filename;
    save_branch_info[save_branch_count++].key = (struct key *)grab_object( key );
    make_object_permanent( &key->obj );
    return (f != NULL);
}

static WCHAR *format_user_registry_path( const struct sid *sid, struct unicode_str *path )
{
    char buffer[7 + 11 + 11 + 11 * ARRAY_SIZE(sid->sub_auth)];
    unsigned int i;
    int len;

    len = snprintf( buffer, sizeof(buffer), "User\\S-%u-%u", sid->revision,
                    ((unsigned int)sid->id_auth[2] << 24) |
                    ((unsigned int)sid->id_auth[3] << 16) |
                    ((unsigned int)sid->id_auth[4] << 8) |
                    ((unsigned int)sid->id_auth[5]) );
    for (i = 0; i < sid->sub_count; i++) len += snprintf( buffer + len, sizeof(buffer) - len, "-%u", sid->sub_auth[i] );
    return ascii_to_unicode_str( buffer, path );
}

#ifdef __aarch64__
static bool supports_aarch32(void)
{
#if defined(HAVE_SYS_PERSONALITY_H)
    int old = personality( PER_LINUX32 );
    if (old == -1) return false;
    personality( old );
    return true;
#endif
    return false;
}
#endif

static void init_supported_machines(void)
{
    unsigned int count = 0;
#ifdef __i386__
    if (prefix_type == PREFIX_32BIT) supported_machines[count++] = IMAGE_FILE_MACHINE_I386;
#elif defined(__x86_64__)
    if (prefix_type == PREFIX_64BIT) supported_machines[count++] = IMAGE_FILE_MACHINE_AMD64;
    supported_machines[count++] = IMAGE_FILE_MACHINE_I386;
#elif defined(__arm__)
    if (prefix_type == PREFIX_32BIT) supported_machines[count++] = IMAGE_FILE_MACHINE_ARMNT;
#elif defined(__aarch64__)
    if (prefix_type == PREFIX_64BIT)
    {
        supported_machines[count++] = IMAGE_FILE_MACHINE_ARM64;
        supported_machines[count++] = IMAGE_FILE_MACHINE_I386;
        if (supports_aarch32()) supported_machines[count++] = IMAGE_FILE_MACHINE_ARMNT;
        supported_machines[count++] = IMAGE_FILE_MACHINE_AMD64;
    }
#else
#error Unsupported machine
#endif
    supported_machines_count = count;
    native_machine = supported_machines[0];
}

/* registry initialisation */
void init_registry(void)
{
    static const WCHAR REGISTRY[] = {'\\','R','E','G','I','S','T','R','Y'};
    static const WCHAR HKLM[] = { 'M','a','c','h','i','n','e' };
    static const WCHAR HKU_default[] = { 'U','s','e','r','\\','.','D','e','f','a','u','l','t' };
    static const WCHAR classes_i386[] = {'S','o','f','t','w','a','r','e','\\',
                                         'C','l','a','s','s','e','s','\\',
                                         'W','o','w','6','4','3','2','N','o','d','e'};
    static const WCHAR classes_arm[] = {'S','o','f','t','w','a','r','e','\\',
                                        'C','l','a','s','s','e','s','\\',
                                        'W','o','w','A','A','3','2','N','o','d','e'};
    static const WCHAR perflib[] = {'S','o','f','t','w','a','r','e','\\',
                                    'M','i','c','r','o','s','o','f','t','\\',
                                    'W','i','n','d','o','w','s',' ','N','T','\\',
                                    'C','u','r','r','e','n','t','V','e','r','s','i','o','n','\\',
                                    'P','e','r','f','l','i','b','\\',
                                    '0','0','9'};
    static const WCHAR controlset[] = {'S','y','s','t','e','m','\\',
                                       'C','u','r','r','e','n','t','C','o','n','t','r','o','l','S','e','t'};
    static const WCHAR controlset001_path[] = {'\\','R','e','g','i','s','t','r','y','\\',
                                               'M','a','c','h','i','n','e','\\',
                                               'S','y','s','t','e','m','\\',
                                               'C','o','n','t','r','o','l','S','e','t','0','0','1'};
    static const WCHAR hwprof_0001[] = {'S','y','s','t','e','m','\\',
                                        'C','o','n','t','r','o','l','S','e','t','0','0','1','\\',
                                        'H','a','r','d','w','a','r','e',' ','P','r','o','f','i','l','e','s','\\',
                                        '0','0','0','1'};
    static const WCHAR hwprof_current[] = {'S','y','s','t','e','m','\\',
                                           'C','o','n','t','r','o','l','S','e','t','0','0','1','\\',
                                           'H','a','r','d','w','a','r','e',' ','P','r','o','f','i','l','e','s','\\',
                                           'C','u','r','r','e','n','t'};
    static const WCHAR hwprof_0001_path[] = {'\\','R','e','g','i','s','t','r','y','\\',
                                             'M','a','c','h','i','n','e','\\',
                                             'S','y','s','t','e','m','\\',
                                             'C','u','r','r','e','n','t','C','o','n','t','r','o','l','S','e','t','\\',
                                             'H','a','r','d','w','a','r','e',' ','P','r','o','f','i','l','e','s','\\',
                                             '0','0','0','1'};
    static const struct unicode_str root_name = { REGISTRY, sizeof(REGISTRY) };
    static const struct unicode_str HKLM_name = { HKLM, sizeof(HKLM) };
    static const struct unicode_str HKU_name = { HKU_default, sizeof(HKU_default) };
    static const struct unicode_str perflib_name = { perflib, sizeof(perflib) };
    static const struct unicode_str controlset_name = { controlset, sizeof(controlset) };
    static const struct unicode_str hwprof_0001_name = { hwprof_0001, sizeof(hwprof_0001) };
    static const struct unicode_str hwprof_current_name = { hwprof_current, sizeof(hwprof_current) };

    WCHAR *current_user_path;
    struct unicode_str current_user_str;
    struct key *key, *hklm, *hkcu;
    unsigned int i;
    char *p;
    struct key_init_data data = { .modif = current_time };
    struct object_params params = { .ops = &key_ops, .name = root_name,
                                    .attr = OBJ_PERMANENT, .init_data = &data };


    /* switch to the config dir */

    if (fchdir( config_dir_fd ) == -1) fatal_error( "chdir to config dir: %s\n", strerror( errno ));

    /* create the root key */
    root_key = create_named_object( &params );
    assert( root_key );
    release_object( root_key );

    /* load system.reg into Registry\Machine */

    if (!(hklm = create_key_recursive( root_key, HKLM_name, current_time, NULL )))
        fatal_error( "could not create Machine registry key\n" );

    if (!load_init_registry_from_file( "system.reg", hklm ))
    {
        if ((p = getenv( "WINEARCH" )) && !strcmp( p, "win32" ))
            prefix_type = PREFIX_32BIT;
        else
            prefix_type = sizeof(void *) > sizeof(int) ? PREFIX_64BIT : PREFIX_32BIT;

        if ((key = create_key_recursive( hklm, controlset_name, current_time, NULL )))
        {
            key->flags |= KEY_SYMLINK;
            set_value( key, symlink_str, REG_LINK, controlset001_path, sizeof(controlset001_path) );
            release_object( key );
        }
        if ((key = create_key_recursive( hklm, hwprof_0001_name, current_time, NULL )))
            release_object( key );
        if ((key = create_key_recursive( hklm, hwprof_current_name, current_time, NULL )))
        {
            key->flags |= KEY_SYMLINK;
            set_value( key, symlink_str, REG_LINK, hwprof_0001_path, sizeof(hwprof_0001_path) );
            release_object( key );
        }
    }
    else if (prefix_type == PREFIX_UNKNOWN)
        prefix_type = PREFIX_32BIT;

    init_supported_machines();

    /* load userdef.reg into Registry\User\.Default */

    if (!(key = create_key_recursive( root_key, HKU_name, current_time, NULL )))
        fatal_error( "could not create User\\.Default registry key\n" );

    load_init_registry_from_file( "userdef.reg", key );
    release_object( key );

    /* load user.reg into HKEY_CURRENT_USER */

    /* FIXME: match default user in token.c. should get from process token instead */
    current_user_path = format_user_registry_path( &local_user_sid, &current_user_str );
    if (!current_user_path ||
        !(hkcu = create_key_recursive( root_key, current_user_str, current_time, NULL )))
        fatal_error( "could not create HKEY_CURRENT_USER registry key\n" );
    free( current_user_path );
    load_init_registry_from_file( "user.reg", hkcu );

    /* set the shared flag on Software\Classes\Wow6432Node for all platforms */
    for (i = 1; i < supported_machines_count; i++)
    {
        struct unicode_str name;

        switch (supported_machines[i])
        {
        case IMAGE_FILE_MACHINE_I386:  name.str = classes_i386;  name.len = sizeof(classes_i386);  break;
        case IMAGE_FILE_MACHINE_ARMNT: name.str = classes_arm;   name.len = sizeof(classes_arm);   break;
        default: continue;
        }
        if ((key = create_key_recursive( hklm, name, current_time, NULL )))
        {
            key->flags |= KEY_WOWSHARE;
            release_object( key );
        }
        /* FIXME: handle HKCU too */
    }

    if ((key = create_key_recursive( hklm, perflib_name, current_time, NULL )))
    {
        key->flags |= KEY_PREDEF;
        release_object( key );
    }

    release_object( hklm );
    release_object( hkcu );

    /* start the periodic save timer */
    set_periodic_save_timer();

    /* create windows directories */

    if (!mkdir( "drive_c/windows", 0777 ))
    {
        mkdir( "drive_c/windows/system32", 0777 );
        for (i = 1; i < supported_machines_count; i++)
        {
            switch (supported_machines[i])
            {
            case IMAGE_FILE_MACHINE_I386:  mkdir( "drive_c/windows/syswow64", 0777 ); break;
            case IMAGE_FILE_MACHINE_ARMNT: mkdir( "drive_c/windows/sysarm32", 0777 ); break;
            }
        }
    }

    /* go back to the server dir */
    if (fchdir( server_dir_fd ) == -1) fatal_error( "chdir to server dir: %s\n", strerror( errno ));
}

/* save a registry branch to a file */
static void save_all_subkeys( struct key *key, FILE *f )
{
    struct reg_path_buf path_buf = { NULL, 0, 0, 0 };

    fputs( "WINE REGISTRY Version 2\n;; All keys relative to ", f );
    dump_path( key, NULL, f );
    fputc( '\n', f );
    switch (prefix_type)
    {
    case PREFIX_32BIT:
        fputs( "\n#arch=win32\n", f );
        break;
    case PREFIX_64BIT:
        fputs( "\n#arch=win64\n", f );
        break;
    default:
        break;
    }
    save_subkeys( key, key, f, &path_buf );
    free( path_buf.data );
}

/* save a registry branch to a file handle */
static void save_registry( struct key *key, obj_handle_t handle )
{
    struct file *file;
    int fd;

    if (!(file = get_file_obj( current->process, handle, FILE_WRITE_DATA ))) return;
    fd = dup( get_file_unix_fd( file ) );
    release_object( file );
    if (fd != -1)
    {
        FILE *f = fdopen( fd, "w" );
        if (f)
        {
            setvbuf( f, NULL, _IOFBF, 65536 );
            save_all_subkeys( key, f );
            if (fclose( f )) file_set_error();
        }
        else
        {
            file_set_error();
            close( fd );
        }
    }
}

/* write a registry branch to disk without modifying in-memory dirty flags */
static int save_branch_raw( struct key *key, const char *filename )
{
    struct stat st;
    char tmp[32];
    int fd, count = 0, ret = 0;
    FILE *f;

    if (!(key->flags & KEY_DIRTY))
    {
        if (debug_level > 1) dump_operation( key, NULL, "Not saving clean" );
        return 1;
    }
    tmp[0] = 0;

    /* test the file type */

    if ((fd = open( filename, O_WRONLY )) != -1)
    {
        /* if file is not a regular file or has multiple links or is accessed
         * via symbolic links, write directly into it; otherwise use a temp file */
        if (!lstat( filename, &st ) && (!S_ISREG(st.st_mode) || st.st_nlink > 1))
        {
            ftruncate( fd, 0 );
            goto save;
        }
        close( fd );
    }

    /* create a temp file */

    for (;;)
    {
        snprintf( tmp, sizeof(tmp), "reg%lx%04x.tmp", (long) getpid(), count++ );
        if ((fd = open( tmp, O_CREAT | O_EXCL | O_WRONLY, 0666 )) != -1) break;
        if (errno != EEXIST) goto done;
        close( fd );
    }

    /* now save to it */

 save:
    if (!(f = fdopen( fd, "w" )))
    {
        if (tmp[0]) unlink( tmp );
        close( fd );
        goto done;
    }
    setvbuf( f, NULL, _IOFBF, 65536 );

    if (debug_level > 1)
    {
        fprintf( stderr, "%s: ", filename );
        dump_operation( key, NULL, "saving" );
    }

    save_all_subkeys( key, f );
    ret = !fclose(f);

    if (tmp[0])
    {
        /* if successfully written, rename to final name */
        if (ret) ret = !rename( tmp, filename );
        if (!ret) unlink( tmp );
    }

done:
    return ret;
}

/* save a registry branch to a file */
static int save_branch( struct key *key, const char *filename )
{
    unsigned long long snapshot_gen = reg_dirty_gen;
    int ret = save_branch_raw( key, filename );
    if (ret) make_clean_gen( key, snapshot_gen );
    return ret;
}

/* read status byte from COW save child pipe; returns 1 if finished (or already read), 0 if still running */
static int read_save_status( int block )
{
    unsigned char ok_mask = 0;
    ssize_t n;

    if (save_status_fd < 0) return 1;

    if (block)
    {
        int flags = fcntl( save_status_fd, F_GETFL );
        if (flags != -1) fcntl( save_status_fd, F_SETFL, flags & ~O_NONBLOCK );
    }
    do
    {
        n = read( save_status_fd, &ok_mask, 1 );
    }
    while (n == -1 && errno == EINTR);

    if (n == -1 && errno == EAGAIN)
        return 0;  /* child still running */

    close( save_status_fd );
    save_status_fd = -1;

    if (n == 1 && (ok_mask & save_dirty_mask))
    {
        int i;
        for (i = 0; i < save_branch_count; i++)
            if ((ok_mask & save_dirty_mask) & (1u << i))
                make_clean_gen( save_branch_info[i].key, save_snapshot_gen );
    }
    return 1;
}

/* handle a COW save child already reaped by sigchld_callback() */
int registry_reap_child( pid_t pid, int status )
{
    if (save_child_pid <= 0 || pid != save_child_pid) return 0;
    if (!WIFEXITED(status) && !WIFSIGNALED(status)) return 1;

    read_save_status( 0 );
    if (save_status_fd >= 0)
    {
        close( save_status_fd );
        save_status_fd = -1;
    }
    save_child_pid = 0;
    save_dirty_mask = 0;
    return 1;
}

/* reap any in-flight COW snapshot child and clean branches saved up to save_snapshot_gen */
static void reap_save_child( int block )
{
    int status;
    pid_t ret;

    if (save_child_pid <= 0) return;

    if (!read_save_status( block )) return;

    do
    {
        ret = waitpid( save_child_pid, &status, block ? 0 : WNOHANG );
    }
    while (ret == -1 && errno == EINTR);

    if (ret == save_child_pid || (ret == -1 && errno == ECHILD))
    {
        save_child_pid = 0;
        save_dirty_mask = 0;
    }
}

/* close all file descriptors >= min_fd in the forked save child */
static void close_fds_from( int min_fd )
{
    DIR *dir;
    int fd, max_fd;
#ifdef HAVE_SYS_RESOURCE_H
    struct rlimit rl;
#endif

#if defined(__linux__) && defined(SYS_close_range)
    if (syscall( SYS_close_range, (unsigned int)min_fd, ~0U, 0U ) == 0) return;
#endif

    if ((dir = opendir( "/proc/self/fd" )))
    {
        int dir_fd = dirfd( dir );
        struct dirent *de;

        while ((de = readdir( dir )))
        {
            char *end;
            long val;

            if (de->d_name[0] < '0' || de->d_name[0] > '9') continue;
            val = strtol( de->d_name, &end, 10 );
            if (*end || val < min_fd || val == dir_fd) continue;
            close( (int)val );
        }
        closedir( dir );
        return;
    }

    max_fd = 1024;
#ifdef HAVE_SYS_RESOURCE_H
    if (getrlimit( RLIMIT_NOFILE, &rl ) == 0 && rl.rlim_cur != RLIM_INFINITY)
        max_fd = (rl.rlim_cur > 65536) ? 65536 : (int)rl.rlim_cur;
#endif
    for (fd = min_fd; fd < max_fd; fd++) close( fd );
}

/* periodic saving of the registry */
static void periodic_save( void *arg )
{
    unsigned int dirty_mask = 0;
    int i, pfd[2];
    pid_t pid;

    save_timeout_user = NULL;
    reap_save_child( 0 );
    if (save_child_pid > 0)
    {
        set_periodic_save_timer();
        return;
    }

    for (i = 0; i < save_branch_count; i++)
        if (save_branch_info[i].key->flags & KEY_DIRTY)
            dirty_mask |= (1u << i);

    if (!dirty_mask)
    {
        set_periodic_save_timer();
        return;
    }

    if (pipe( pfd ) == 0)
    {
        sigset_t full_set, old_set;

        fcntl( pfd[0], F_SETFD, FD_CLOEXEC );
        fcntl( pfd[1], F_SETFD, FD_CLOEXEC );
        fcntl( pfd[0], F_SETFL, O_NONBLOCK );
        if (debug_level > 1) fflush( stderr );

        sigfillset( &full_set );
        sigprocmask( SIG_BLOCK, &full_set, &old_set );
        pid = fork();
        if (pid == 0)
        {
            struct sigaction sa;
            sigset_t empty_set;
            unsigned char ok_mask = 0;
            ssize_t wr __attribute__((unused));
            int dir_fd = config_dir_fd;
            int status_fd = pfd[1];
            int sig;
#ifdef NSIG
            int max_sig = NSIG;
#else
            int max_sig = 64;
#endif

            alarm( 0 );
            memset( &sa, 0, sizeof(sa) );
            sa.sa_handler = SIG_DFL;
            sigemptyset( &sa.sa_mask );
            for (sig = 1; sig < max_sig; sig++)
            {
                if (sig == SIGKILL || sig == SIGSTOP) continue;
                sigaction( sig, &sa, NULL );
            }

            close( pfd[0] );
            if (dir_fd < 0) _exit( 1 );
            if (status_fd == 3)
            {
                int tmp = fcntl( status_fd, F_DUPFD, 5 );
                if (tmp == -1) _exit( 1 );
                status_fd = tmp;
            }
            if (dir_fd != 3)
            {
                if (dup2( dir_fd, 3 ) == -1) _exit( 1 );
                dir_fd = 3;
            }
            if (status_fd != 4)
            {
                if (dup2( status_fd, 4 ) == -1) _exit( 1 );
                status_fd = 4;
            }
            close_fds_from( 5 );

            sigemptyset( &empty_set );
            sigprocmask( SIG_SETMASK, &empty_set, NULL );

            if (fchdir( dir_fd ) != -1)
            {
                for (i = 0; i < save_branch_count; i++)
                {
                    if ((dirty_mask & (1u << i)) &&
                        save_branch_raw( save_branch_info[i].key, save_branch_info[i].filename ))
                        ok_mask |= (unsigned char)(1u << i);
                }
            }
            wr = write( status_fd, &ok_mask, 1 );
            close( status_fd );
            _exit( 0 );
        }
        if (pid > 0)
        {
            close( pfd[1] );
            save_child_pid = pid;
            save_status_fd = pfd[0];
            save_snapshot_gen = reg_dirty_gen;
            save_dirty_mask = dirty_mask;
            sigprocmask( SIG_SETMASK, &old_set, NULL );
            set_periodic_save_timer();
            return;
        }
        sigprocmask( SIG_SETMASK, &old_set, NULL );
        close( pfd[0] );
        close( pfd[1] );
    }

    /* fallback to synchronous save if pipe()/fork() failed */
    if (fchdir( config_dir_fd ) == -1)
    {
        set_periodic_save_timer();
        return;
    }
    for (i = 0; i < save_branch_count; i++)
        save_branch( save_branch_info[i].key, save_branch_info[i].filename );
    if (fchdir( server_dir_fd ) == -1) fatal_error( "chdir to server dir: %s\n", strerror( errno ));
    set_periodic_save_timer();
}

/* start the periodic save timer */
static void set_periodic_save_timer(void)
{
    if (save_timeout_user) remove_timeout_user( save_timeout_user );
    save_timeout_user = add_timeout_user( save_period, periodic_save, NULL );
}

/* save the modified registry branches to disk */
void flush_registry(void)
{
    int i;

    reap_save_child( 1 );
    if (fchdir( config_dir_fd ) == -1) return;
    for (i = 0; i < save_branch_count; i++)
    {
        if (!save_branch( save_branch_info[i].key, save_branch_info[i].filename ))
        {
            fprintf( stderr, "wineserver: could not save registry branch to %s",
                     save_branch_info[i].filename );
            perror( " " );
        }
    }
    if (fchdir( server_dir_fd ) == -1) fatal_error( "chdir to server dir: %s\n", strerror( errno ));
}


/* create a registry key */
DECL_HANDLER(create_key)
{
    struct key *key, *parent = NULL;
    unsigned int access = req->access;
    struct key_init_data data = { .options = req->options, .modif = current_time };
    struct object_params params = { .ops = &key_ops, .init_data = &data };

    reply->apc_queued = 0;
    if (!get_req_object_attributes( &params )) return;
    data.class = get_req_data_after_objattr( &params, &data.classlen );

    if (!is_wow64_process( current->process )) access = (access & ~KEY_WOW64_32KEY) | KEY_WOW64_64KEY;
    if (!(access & KEY_WOW64_64KEY)) params.attr |= OBJ_KEY_WOW64;
    if (req->options & REG_OPTION_CREATE_LINK) params.attr = (params.attr & ~OBJ_OPENIF) | OBJ_OPENLINK;

    if (params.root)
    {
        if (params.root->ops != &key_ops)
        {
            release_object( params.root );
            set_error( STATUS_OBJECT_TYPE_MISMATCH );
            return;
        }
        parent = (struct key *)params.root;
        if (parent->flags & KEY_DELETED)
        {
            release_object( parent );
            set_error( STATUS_KEY_DELETED );
            return;
        }
        params.root = get_wow6432_parent( parent, access, params.name );
    }
    else if (params.objattr->rootdir)
    {
        if (!(parent = get_hkey_obj( params.objattr->rootdir, 0 ))) return;
        params.root = get_wow6432_parent( parent, access, params.name );
    }

    if ((key = params.name.len ? create_named_object( &params ) : open_named_object( &params )))
    {
        if (!params.name.len || get_error() == STATUS_OBJECT_NAME_EXISTS)
        {
            if (key->flags & KEY_PREDEF) set_error( STATUS_PREDEFINED_HANDLE );
            if (!(access & KEY_WOW64_64KEY)) key = grab_wow6432node( key );
            reply->hkey = alloc_handle( current->process, key, access, params.attr );
        }
        else
        {
            reply->hkey = alloc_handle_no_access_check( current->process, key,
                                                        access, params.attr );
            if (parent) reply->apc_queued = touch_key( get_parent( key ), REG_NOTIFY_CHANGE_NAME );
            if (debug_level > 1) dump_operation( key, NULL, "Create" );
        }
        release_object( key );
    }

    if (parent) release_object( parent );
}

/* open a registry key */
DECL_HANDLER(open_key)
{
    struct key *key, *parent = NULL;
    unsigned int access = req->access;
    struct object_params params = { .ops = &key_ops, .name = get_req_unicode_str(),
                                    .attr = req->attributes };

    if (!is_wow64_process( current->process )) access = (access & ~KEY_WOW64_32KEY) | KEY_WOW64_64KEY;
    if (!(access & KEY_WOW64_64KEY)) params.attr |= OBJ_KEY_WOW64;

    if (req->parent)
    {
        if (!(parent = get_hkey_obj( req->parent, 0 ))) return;
        params.root = get_wow6432_parent( parent, access, params.name );
    }

    if ((key = open_named_object( &params )))
    {
        if (!(access & KEY_WOW64_64KEY)) key = grab_wow6432node( key );
        if (key->flags & KEY_PREDEF) set_error( STATUS_PREDEFINED_HANDLE );
        reply->hkey = alloc_handle( current->process, key, access, req->attributes );
        if (debug_level > 1) dump_operation( key, NULL, "Open" );
        release_object( key );
    }
    if (parent) release_object( parent );
}

/* delete a registry key */
DECL_HANDLER(delete_key)
{
    struct key *key = (struct key *)get_handle_obj( current->process, req->hkey, DELETE, &key_ops );
    int apc_queued = 0;

    reply->apc_queued = 0;
    if (key)
    {
        delete_key( key, 0, &apc_queued );
        reply->apc_queued = apc_queued;
        release_object( key );
    }
}

/* flush a registry key */
DECL_HANDLER(flush_key)
{
    struct key *key = get_hkey_obj( req->hkey, 0 );
    if (key)
    {
        /* we don't need to do anything here with the current implementation */
        release_object( key );
    }
}

/* enumerate registry subkeys */
DECL_HANDLER(enum_key)
{
    struct key *key;
    unsigned int access;

    if (req->query)
    {
        if (req->info_class < 0 || req->info_class > KeyTrustInformation)
        {
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }
        access = (req->info_class == KeyNameInformation || req->info_class == KeyHandleTagsInformation)
                 ? 0 : KEY_QUERY_VALUE;
    }
    else
    {
        if (req->info_class < 0 || req->info_class > KeyFullInformation)
        {
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }
        access = KEY_ENUMERATE_SUB_KEYS;
    }

    if ((key = get_hkey_obj( req->hkey, access )))
    {
        enum_key( key, req->hkey, req->query, req->index, req->info_class, reply );
        release_object( key );
    }
}

/* set registry key information */
DECL_HANDLER(set_key_info)
{
    struct key *key;
    unsigned int access = KEY_SET_VALUE;
    data_size_t expected_len;
    const void *data = get_req_data();
    data_size_t size = get_req_data_size();

    switch (req->info_class)
    {
    case KeyWriteTimeInformation:
        expected_len = sizeof(LARGE_INTEGER);
        break;
    case KeyWow64FlagsInformation:
    case KeyControlFlagsInformation:
    case KeySetVirtualizationInformation:
    case KeySetDebugInformation:
        expected_len = sizeof(ULONG);
        break;
    case KeySetHandleTagsInformation:
        expected_len = sizeof(ULONG);
        access = 0;
        break;
    default:
        set_error( STATUS_INVALID_INFO_CLASS );
        return;
    }

    if (size != expected_len)
    {
        set_error( STATUS_INFO_LENGTH_MISMATCH );
        return;
    }

    if (!(key = get_hkey_obj( req->hkey, access ))) return;
    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        release_object( key );
        return;
    }

    switch (req->info_class)
    {
    case KeyWriteTimeInformation:
        {
            LARGE_INTEGER wt;
            memcpy( &wt, data, sizeof(wt) );
            key->modif = wt.QuadPart;
            make_dirty( key );
        }
        break;
    case KeyWow64FlagsInformation:
        memcpy( &key->wow64_flags, data, sizeof(ULONG) );
        make_dirty( key );
        break;
    case KeyControlFlagsInformation:
        memcpy( &key->control_flags, data, sizeof(ULONG) );
        break;
    case KeySetVirtualizationInformation:
        memcpy( &key->virt_flags, data, sizeof(ULONG) );
        break;
    case KeySetDebugInformation:
        memcpy( &key->debug_flags, data, sizeof(ULONG) );
        break;
    case KeySetHandleTagsInformation:
        {
            ULONG tag;
            memcpy( &tag, data, sizeof(tag) );
            set_key_handle_tag( key, current->process, req->hkey, tag );
        }
        break;
    }
    release_object( key );
}

/* set a value of a registry key */
DECL_HANDLER(set_key_value)
{
    struct key *key;
    struct unicode_str name;

    reply->apc_queued = 0;
    if (req->namelen > get_req_data_size())
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }
    name.str = get_req_data();
    name.len = (req->namelen / sizeof(WCHAR)) * sizeof(WCHAR);

    if ((key = get_hkey_obj( req->hkey, KEY_SET_VALUE )))
    {
        data_size_t datalen = get_req_data_size() - req->namelen;
        const char *data = (const char *)get_req_data() + req->namelen;

        reply->apc_queued = set_value( key, name, req->type, data, datalen );
        release_object( key );
    }
}

/* retrieve the value of a registry key */
DECL_HANDLER(get_key_value)
{
    struct key *key;
    struct unicode_str name = get_req_unicode_str();

    reply->total = 0;
    if ((key = get_hkey_obj( req->hkey, KEY_QUERY_VALUE )))
    {
        get_value( key, name, &reply->type, &reply->total );
        release_object( key );
    }
}

/* enumerate the value of a registry key */
DECL_HANDLER(enum_key_value)
{
    struct key *key;

    if ((key = get_hkey_obj( req->hkey, KEY_QUERY_VALUE )))
    {
        enum_value( key, req->index, req->info_class, reply );
        release_object( key );
    }
}

/* delete a value of a registry key */
DECL_HANDLER(delete_key_value)
{
    struct key *key;
    struct unicode_str name = get_req_unicode_str();

    reply->apc_queued = 0;
    if ((key = get_hkey_obj( req->hkey, KEY_SET_VALUE )))
    {
        reply->apc_queued = delete_value( key, name );
        release_object( key );
    }
}

/* load a registry branch from a file */
DECL_HANDLER(load_registry)
{
    struct key *key, *parent = NULL, *app_root = NULL;
    struct key_init_data data = { .modif = current_time,
                                  .options = (req->flags & REG_APP_HIVE) ? REG_OPTION_VOLATILE : 0 };
    struct object_params params = { .ops = &key_ops, .init_data = &data };

    reply->hkey = 0;
    if (!get_req_object_attributes( &params )) return;
    if (params.root) release_object( params.root );
    params.root = NULL;

    if (!(req->flags & REG_APP_HIVE))
    {
        if (!thread_single_check_privilege( current, SeRestorePrivilege ))
        {
            set_error( STATUS_PRIVILEGE_NOT_HELD );
            return;
        }
        if (params.objattr->rootdir)
        {
            if (!(parent = get_hkey_obj( params.objattr->rootdir, 0 ))) return;
            params.root = &parent->obj;
        }
    }
    else
    {
        static const WCHAR app_hiveW[] = {'A'};
        static const struct unicode_str app_hive_str = { app_hiveW, sizeof(app_hiveW) };
        static const WCHAR reg_a_prefixW[] = {'\\','R','e','g','i','s','t','r','y','\\','A','\\'};
        int idx;
        data_size_t i;

        if (!root_key)
        {
            set_error( STATUS_OBJECT_PATH_NOT_FOUND );
            return;
        }
        if (!(app_root = find_subkey( root_key, app_hive_str, &idx )))
        {
            struct key_init_data app_data = { .modif = current_time, .options = REG_OPTION_VOLATILE };
            struct object_params app_params = { .ops = &key_ops, .root = &root_key->obj,
                                                .name = app_hive_str, .attr = OBJ_CASE_INSENSITIVE,
                                                .init_data = &app_data };
            app_root = create_named_object( &app_params );
            if (!app_root) return;
            make_object_permanent( &app_root->obj );
            clear_error();
        }
        else grab_object( app_root );

        if (params.objattr->rootdir)
        {
            if (!(parent = get_hkey_obj( params.objattr->rootdir, 0 )))
            {
                release_object( app_root );
                return;
            }
            if (parent != app_root)
            {
                release_object( parent );
                release_object( app_root );
                set_error( STATUS_ACCESS_DENIED );
                return;
            }
            params.root = &parent->obj;
        }
        else
        {
            if (params.name.len <= sizeof(reg_a_prefixW) ||
                memicmp_strW( params.name.str, reg_a_prefixW, sizeof(reg_a_prefixW) ))
            {
                release_object( app_root );
                set_error( STATUS_ACCESS_DENIED );
                return;
            }
            params.name.str += ARRAY_SIZE(reg_a_prefixW);
            params.name.len -= sizeof(reg_a_prefixW);
            params.root = &app_root->obj;
        }

        if (!params.name.len)
        {
            if (parent) release_object( parent );
            release_object( app_root );
            set_error( STATUS_INVALID_PARAMETER );
            return;
        }
        for (i = 0; i < params.name.len / sizeof(WCHAR); i++)
        {
            if (params.name.str[i] == '\\')
            {
                if (parent) release_object( parent );
                release_object( app_root );
                set_error( STATUS_ACCESS_DENIED );
                return;
            }
        }
        params.attr &= ~OBJ_OPENIF;
    }

    if ((key = create_named_object( &params )))
    {
        int existed = (get_error() == STATUS_OBJECT_NAME_EXISTS);
        clear_error();
        if ((req->flags & REG_APP_HIVE) && !(key->flags & KEY_APP_HIVE))
        {
            key->flags |= KEY_APP_HIVE;
            app_hive_count++;
        }
        load_registry( key, key, req->file );
        if (!get_error() && (req->flags & REG_APP_HIVE))
            reply->hkey = alloc_handle( current->process, key, req->access, params.attr );
        if (get_error())
        {
            if (!existed)
            {
                unsigned int saved_err = get_error();
                delete_key( key, 1, NULL );
                set_error( saved_err );
            }
        }
        else if (existed && !(req->flags & REG_APP_HIVE))
            set_error( STATUS_OBJECT_NAME_EXISTS );
        release_object( key );
    }
    if (parent) release_object( parent );
    if (app_root) release_object( app_root );
}

/* restore a registry branch from a file */
DECL_HANDLER(restore_registry)
{
    struct key *key, *staging;
    struct key_init_data stage_data = { .modif = current_time, .options = 0 };
    int i;

    if (req->flags & ~(REG_WHOLE_HIVE_VOLATILE | REG_REFRESH_HIVE | REG_NO_LAZY_FLUSH | REG_FORCE_RESTORE))
    {
        set_error( STATUS_INVALID_PARAMETER );
        return;
    }
    if (!thread_single_check_privilege( current, SeRestorePrivilege ))
    {
        set_error( STATUS_PRIVILEGE_NOT_HELD );
        return;
    }
    if (!(key = get_hkey_obj( req->hkey, 0 ))) return;
    if (key->flags & KEY_PREDEF)
    {
        set_error( STATUS_INVALID_HANDLE );
        release_object( key );
        return;
    }

    if ((key->flags & KEY_VOLATILE) || (req->flags & REG_WHOLE_HIVE_VOLATILE))
        stage_data.options |= REG_OPTION_VOLATILE;

    if (!(staging = alloc_object( &key_ops )))
    {
        release_object( key );
        return;
    }
    if (!key_init( &staging->obj, &stage_data ))
    {
        release_object( staging );
        release_object( key );
        return;
    }

    load_registry( staging, key, req->file );
    if (get_error())
    {
        release_object( staging );
        release_object( key );
        return;
    }

    /* clear existing values and subkeys only after staged load succeeded */
    while (key->last_subkey >= 0)
    {
        if (!delete_key( key->subkeys[key->last_subkey], 1, NULL ))
        {
            release_object( staging );
            release_object( key );
            return;
        }
    }
    for (i = 0; i <= key->last_value; i++)
    {
        free( key->values[i].name );
        free( key->values[i].data );
    }
    free( key->values );
    free( key->subkeys );

    key->values         = staging->values;
    key->last_value     = staging->last_value;
    key->nb_values      = staging->nb_values;
    key->subkeys        = staging->subkeys;
    key->last_subkey    = staging->last_subkey;
    key->nb_subkeys     = staging->nb_subkeys;
    key->wow6432node    = staging->wow6432node;
    key->max_subkey_len = staging->max_subkey_len;
    key->max_class_len  = staging->max_class_len;
    key->max_value_len  = staging->max_value_len;
    key->max_data_len   = staging->max_data_len;
    if (staging->flags & KEY_MAXLEN_DIRTY) key->flags |= KEY_MAXLEN_DIRTY;
    else key->flags &= ~KEY_MAXLEN_DIRTY;
    for (i = 0; i <= key->last_subkey; i++)
    {
        if (key->subkeys[i]->obj.name)
            key->subkeys[i]->obj.name->parent = &key->obj;
    }
    if (req->flags & REG_WHOLE_HIVE_VOLATILE) key->flags |= KEY_VOLATILE;
    staging->values      = NULL;
    staging->last_value  = -1;
    staging->nb_values   = 0;
    staging->subkeys     = NULL;
    staging->last_subkey = -1;
    staging->nb_subkeys  = 0;
    staging->wow6432node = NULL;

    release_object( staging );
    touch_key( key, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET );
    release_object( key );
}

DECL_HANDLER(unload_registry)
{
    struct key *key, *parent = NULL;
    struct object_params params = { .ops = &key_ops, .name = get_req_unicode_str(),
                                    .attr = req->attributes };

    if (!thread_single_check_privilege( current, SeRestorePrivilege ))
    {
        set_error( STATUS_PRIVILEGE_NOT_HELD );
        return;
    }

    if (req->parent)
    {
        if (!(parent = get_hkey_obj( req->parent, 0 ))) return;
        params.root = &parent->obj;
    }

    if ((key = open_named_object( &params )))
    {
        if (key->obj.handle_count)
            set_error( STATUS_CANNOT_DELETE );
        else if (key->obj.is_permanent)
            set_error( STATUS_ACCESS_DENIED );
        else
            delete_key( key, 1, NULL );     /* FIXME */
        release_object( key );
    }
    if (parent) release_object( parent );
}

/* save a registry branch to a file */
DECL_HANDLER(save_registry)
{
    struct key *key;

    if (!thread_single_check_privilege( current, SeBackupPrivilege ))
    {
        set_error( STATUS_PRIVILEGE_NOT_HELD );
        return;
    }

    if ((key = get_hkey_obj( req->hkey, 0 )))
    {
        save_registry( key, req->file );
        release_object( key );
    }
}

/* add a registry key change notification */
DECL_HANDLER(set_registry_notification)
{
    struct key *key;
    struct event *event = NULL;
    struct notify *notify;

    key = get_hkey_obj( req->hkey, KEY_NOTIFY );
    if (key)
    {
        if (req->event || !req->apc)
        {
            event = get_event_obj( current->process, req->event, EVENT_MODIFY_STATE );
            if (!event)
            {
                release_object( key );
                return;
            }
        }
        notify = find_notify( key, current->process, req->hkey );
        if (!notify)
        {
            notify = mem_alloc( sizeof(*notify) );
            if (notify)
            {
                notify->waiters      = NULL;
                notify->waiter_count = 0;
                notify->subtree      = req->subtree;
                notify->filter       = req->filter;
                notify->hkey         = req->hkey;
                notify->process      = current->process;
                list_add_head( &key->notify_list, &notify->entry );
            }
        }
        if (notify)
        {
            struct notify_waiter *new_array;

            if ((new_array = realloc( notify->waiters, (notify->waiter_count + 1) * sizeof(*new_array) )))
            {
                struct notify_waiter *w = &new_array[notify->waiter_count++];
                notify->waiters = new_array;
                w->event       = event ? (struct event *)grab_object( event ) : NULL;
                w->thread      = !(req->filter & REG_NOTIFY_THREAD_AGNOSTIC) ? (struct thread *)grab_object( current ) : NULL;
                w->user        = req->user;
                w->iosb        = req->iosb;
                w->apc         = req->apc;
                w->apc_context = req->apc_context;
                if (notify->subtree && notify->waiter_count == 1) subtree_notify_count++;
                if (event) reset_event( event );
                set_error( STATUS_PENDING );
            }
            else set_error( STATUS_NO_MEMORY );
        }
        if (event) release_object( event );
        release_object( key );
    }
}

/* rename a registry key */
DECL_HANDLER(rename_key)
{
    struct unicode_str name = get_req_unicode_str();
    struct key *key;

    reply->apc_queued = 0;
    key = get_hkey_obj( req->hkey, KEY_WRITE );
    if (key)
    {
        reply->apc_queued = rename_key( key, name );
        release_object( key );
    }
}
