/*
 * NTDLL directory and file functions
 *
 * Copyright 1993 Erik Bos
 * Copyright 2003 Eric Pouech
 * Copyright 1996, 2004 Alexandre Julliard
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

#if 0
#pragma makedep unix
#endif

#include "config.h"

#include <assert.h>
#include <sys/types.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <limits.h>
#include <unistd.h>
#ifdef HAVE_MNTENT_H
#include <mntent.h>
#endif
#include <poll.h>
#include <sys/stat.h>
#ifdef HAVE_SYS_STATVFS_H
# include <sys/statvfs.h>
#endif
#ifdef HAVE_SYS_SYSCALL_H
# include <sys/syscall.h>
#endif
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#ifdef HAVE_SYS_ATTR_H
#include <sys/attr.h>
#endif
#ifdef MAJOR_IN_MKDEV
# include <sys/mkdev.h>
#elif defined(MAJOR_IN_SYSMACROS)
# include <sys/sysmacros.h>
#endif
#ifdef HAVE_SYS_VNODE_H
/* Work around a conflict with Solaris' system list defined in sys/list.h. */
#define list SYSLIST
#define list_next SYSLIST_NEXT
#define list_prev SYSLIST_PREV
#define list_head SYSLIST_HEAD
#define list_tail SYSLIST_TAIL
#define list_move_tail SYSLIST_MOVE_TAIL
#define list_remove SYSLIST_REMOVE
#include <sys/vnode.h>
#undef list
#undef list_next
#undef list_prev
#undef list_head
#undef list_tail
#undef list_move_tail
#undef list_remove
#endif
#ifdef HAVE_LINUX_IOCTL_H
#include <linux/ioctl.h>
#endif
#ifdef __linux__
#include <linux/falloc.h>
#endif
#ifdef HAVE_LINUX_MAJOR_H
# include <linux/major.h>
#endif
#ifdef HAVE_SYS_PARAM_H
#include <sys/param.h>
#endif
#ifdef HAVE_SYS_CONF_H
#include <sys/conf.h>
#endif
#ifdef HAVE_SYS_MOUNT_H
#include <sys/mount.h>
#endif
#ifdef HAVE_SYS_STATFS_H
#include <sys/statfs.h>
#endif
#ifdef HAVE_SYS_XATTR_H
#include <sys/xattr.h>
#endif
#ifdef HAVE_SYS_EXTATTR_H
#undef XATTR_ADDITIONAL_OPTIONS
#include <sys/extattr.h>
#endif
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#endif
#include <time.h>
#include <unistd.h>

#include "ntstatus.h"
#include "windef.h"
#include "winnt.h"
#include "winioctl.h"
#include "winternl.h"
#include "ddk/ntddk.h"
#include "ntddscsi.h"
#include "ddk/ntddser.h"
#include "ddk/ntifs.h"
#include "ddk/wdm.h"
#define WINE_MOUNTMGR_EXTENSIONS
#include "ddk/mountmgr.h"
#include "wine/server.h"
#include "wine/list.h"
#include "wine/debug.h"
#include "wine/ntfs_compat.h"
#include "unix_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(file);
WINE_DECLARE_DEBUG_CHANNEL(winediag);

#define MAX_DOS_DRIVES 26

/* just in case... */
#undef VFAT_IOCTL_READDIR_BOTH
#undef EXT2_IOC_GETFLAGS
#undef EXT4_CASEFOLD_FL

#ifdef linux

/* We want the real kernel dirent structure, not the libc one */
typedef struct
{
    long d_ino;
    long d_off;
    unsigned short d_reclen;
    char d_name[256];
} KERNEL_DIRENT;

/* Define the VFAT ioctl to get both short and long file names */
#define VFAT_IOCTL_READDIR_BOTH  _IOR('r', 1, KERNEL_DIRENT [2] )

/* Define the ext2 ioctl for handling extra attributes */
#define EXT2_IOC_GETFLAGS _IOR('f', 1, long)

/* Case-insensitivity attribute */
#define EXT4_CASEFOLD_FL 0x40000000

#ifndef O_DIRECTORY
# define O_DIRECTORY 0200000 /* must be directory */
#endif

#ifndef AT_NO_AUTOMOUNT
#define AT_NO_AUTOMOUNT 0x800
#endif

#endif  /* linux */

#define IS_SEPARATOR(ch)   ((ch) == '\\' || (ch) == '/')

#define INVALID_NT_CHARS   '*','?','<','>','|','"'
#define INVALID_DOS_CHARS  INVALID_NT_CHARS,'+','=',',',';','[',']',' ','\345'

#define MAX_DIR_ENTRY_LEN 255  /* max length of a directory entry in chars */

#define MAX_IGNORED_FILES 4

#ifndef XATTR_USER_PREFIX
# define XATTR_USER_PREFIX "user."
#endif
#ifndef XATTR_USER_PREFIX_LEN
# define XATTR_USER_PREFIX_LEN (sizeof(XATTR_USER_PREFIX) - 1)
#endif

#define SAMBA_XATTR_DOS_ATTRIB  XATTR_USER_PREFIX "DOSATTRIB"
#define XATTR_ATTRIBS_MASK      (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | \
                                 FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_SPARSE_FILE | \
                                 FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED | \
                                 FILE_ATTRIBUTE_OFFLINE)

#define XATTR_REPARSE XATTR_USER_PREFIX "WINEREPARSE"
#define XATTR_EA      XATTR_USER_PREFIX "WINEEA"

struct file_identity
{
    dev_t dev;
    ino_t ino;
};

static struct file_identity ignored_files[MAX_IGNORED_FILES];
static unsigned int ignored_files_count;

union file_directory_info
{
    ULONG                                   next;
    FILE_DIRECTORY_INFORMATION              dir;
    FILE_BOTH_DIRECTORY_INFORMATION         both;
    FILE_FULL_DIRECTORY_INFORMATION         full;
    FILE_ID_BOTH_DIRECTORY_INFORMATION      id_both;
    FILE_ID_EXTD_DIR_INFORMATION            extd_dir;
    FILE_ID_EXTD_BOTH_DIRECTORY_INFORMATION extd_both;
    FILE_ID_64_EXTD_DIR_INFORMATION         id64_extd;
    FILE_ID_64_EXTD_BOTH_DIR_INFORMATION    id64_extd_both;
    FILE_ID_ALL_EXTD_DIR_INFORMATION        idall_extd;
    FILE_ID_ALL_EXTD_BOTH_DIR_INFORMATION   idall_extd_both;
    FILE_ID_FULL_DIRECTORY_INFORMATION      id_full;
    FILE_ID_GLOBAL_TX_DIR_INFORMATION       id_tx;
    FILE_NAMES_INFORMATION                  names;
};

struct dir_data_buffer
{
    struct dir_data_buffer *next;    /* next buffer in the list */
    unsigned int            size;    /* total size of the buffer */
    unsigned int            pos;     /* current position in the buffer */
    char                    data[1];
};

struct dir_data_names
{
    const WCHAR *long_name;          /* long file name in Unicode */
    const WCHAR *short_name;         /* short file name in Unicode */
    const char  *unix_name;          /* Unix file name in host encoding */
};

struct dir_data
{
    unsigned int            size;    /* size of the names array */
    unsigned int            count;   /* count of used entries in the names array */
    unsigned int            pos;     /* current reading position in the names array */
    struct file_identity    id;      /* directory file identity */
    struct dir_data_names  *names;   /* directory file names */
    struct dir_data_buffer *buffer;  /* head of data buffers list */
    UNICODE_STRING          mask;    /* the mask used when creating the cache entry */
};

static const unsigned int dir_data_buffer_initial_size = 4096;
static const unsigned int dir_data_cache_initial_size  = 256;
static const unsigned int dir_data_names_initial_size  = 64;

static struct dir_data **dir_data_cache;
static unsigned int dir_data_cache_size;

static BOOL show_dot_files;
static mode_t start_umask;

static const WCHAR nt_prefixW[] = {'\\','?','?','\\'};
static const WCHAR dos_prefixW[] = {'\\','?','?','\\','A',':','\\'};
static const WCHAR unc_prefixW[] = {'\\','?','?','\\','U','N','C','\\'};
static const WCHAR unix_prefixW[] = {'\\','?','?','\\','u','n','i','x'};

/* at some point we may want to allow Winelib apps to set this */
static const BOOL is_case_sensitive = FALSE;

static pthread_mutex_t dir_mutex = PTHREAD_MUTEX_INITIALIZER;

/* check if a given Unicode char is OK in a DOS short name */
static inline BOOL is_invalid_dos_char( WCHAR ch )
{
    static const WCHAR invalid_chars[] = { INVALID_DOS_CHARS,'~','.',0 };
    if (ch > 0x7f) return TRUE;
    return wcschr( invalid_chars, ch ) != NULL;
}

static inline void ignore_file( const char *name )
{
    struct stat st;
    assert( ignored_files_count < MAX_IGNORED_FILES );
    if (!stat( name, &st ))
    {
        ignored_files[ignored_files_count].dev = st.st_dev;
        ignored_files[ignored_files_count].ino = st.st_ino;
        ignored_files_count++;
    }
}

static inline BOOL is_same_file( const struct file_identity *file, const struct stat *st )
{
    return st->st_dev == file->dev && st->st_ino == file->ino;
}

static inline BOOL is_ignored_file( const struct stat *st )
{
    unsigned int i;

    for (i = 0; i < ignored_files_count; i++)
        if (is_same_file( &ignored_files[i], st )) return TRUE;
    return FALSE;
}

static inline unsigned int dir_info_align( unsigned int len )
{
    return (len + 7) & ~7;
}

static inline unsigned int dir_info_size( FILE_INFORMATION_CLASS class, unsigned int len )
{
    switch (class)
    {
    case FileDirectoryInformation:
        return offsetof( FILE_DIRECTORY_INFORMATION, FileName[len] );
    case FileBothDirectoryInformation:
        return offsetof( FILE_BOTH_DIRECTORY_INFORMATION, FileName[len] );
    case FileFullDirectoryInformation:
        return offsetof( FILE_FULL_DIRECTORY_INFORMATION, FileName[len] );
    case FileIdBothDirectoryInformation:
        return offsetof( FILE_ID_BOTH_DIRECTORY_INFORMATION, FileName[len] );
    case FileIdExtdDirectoryInformation:
        return offsetof( FILE_ID_EXTD_DIR_INFORMATION, FileName[len] );
    case FileIdExtdBothDirectoryInformation:
        return offsetof( FILE_ID_EXTD_BOTH_DIRECTORY_INFORMATION, FileName[len] );
    case FileId64ExtdDirectoryInformation:
        return offsetof( FILE_ID_64_EXTD_DIR_INFORMATION, FileName[len] );
    case FileId64ExtdBothDirectoryInformation:
        return offsetof( FILE_ID_64_EXTD_BOTH_DIR_INFORMATION, FileName[len] );
    case FileIdAllExtdDirectoryInformation:
        return offsetof( FILE_ID_ALL_EXTD_DIR_INFORMATION, FileName[len] );
    case FileIdAllExtdBothDirectoryInformation:
        return offsetof( FILE_ID_ALL_EXTD_BOTH_DIR_INFORMATION, FileName[len] );
    case FileIdFullDirectoryInformation:
        return offsetof( FILE_ID_FULL_DIRECTORY_INFORMATION, FileName[len] );
    case FileIdGlobalTxDirectoryInformation:
        return offsetof( FILE_ID_GLOBAL_TX_DIR_INFORMATION, FileName[len] );
    case FileNamesInformation:
        return offsetof( FILE_NAMES_INFORMATION, FileName[len] );
    default:
        assert(0);
        return 0;
    }
}

static BOOL is_wildcard( WCHAR c )
{
    return c == '*' || c == '?' || c == '>' || c == '<' || c == '\"';
}

static inline BOOL has_wildcard( const UNICODE_STRING *mask )
{
    int i;

    if (!mask) return TRUE;
    for (i = 0; i < mask->Length / sizeof(WCHAR); i++)
        if (is_wildcard( mask->Buffer[i] )) return TRUE;

    return FALSE;
}

NTSTATUS errno_to_status( int err )
{
    TRACE( "errno = %d\n", err );
    switch (err)
    {
    case EAGAIN:    return STATUS_SHARING_VIOLATION;
    case EBADF:     return STATUS_INVALID_HANDLE;
    case EBUSY:     return STATUS_DEVICE_BUSY;
    case ENOSPC:    return STATUS_DISK_FULL;
    case EPERM:
    case EROFS:
    case EACCES:    return STATUS_ACCESS_DENIED;
    case ENOTDIR:   return STATUS_OBJECT_PATH_NOT_FOUND;
    case ENOENT:    return STATUS_OBJECT_NAME_NOT_FOUND;
    case EISDIR:    return STATUS_INVALID_DEVICE_REQUEST;
    case EMFILE:
    case ENFILE:    return STATUS_TOO_MANY_OPENED_FILES;
    case EINVAL:    return STATUS_INVALID_PARAMETER;
    case ENOTEMPTY: return STATUS_DIRECTORY_NOT_EMPTY;
    case EPIPE:     return STATUS_PIPE_DISCONNECTED;
    case EIO:       return STATUS_DEVICE_NOT_READY;
#ifdef ENOMEDIUM
    case ENOMEDIUM: return STATUS_NO_MEDIA_IN_DEVICE;
#endif
    case ENXIO:     return STATUS_NO_SUCH_DEVICE;
    case ENOTTY:
    case EOPNOTSUPP:return STATUS_NOT_SUPPORTED;
    case ECONNRESET:return STATUS_PIPE_DISCONNECTED;
    case EFAULT:    return STATUS_ACCESS_VIOLATION;
    case ESPIPE:    return STATUS_ILLEGAL_FUNCTION;
    case ELOOP:     return STATUS_REPARSE_POINT_NOT_RESOLVED;
    case ENAMETOOLONG: return STATUS_NAME_TOO_LONG;
#ifdef EILSEQ
    case EILSEQ:    return STATUS_OBJECT_NAME_INVALID;
#endif
#ifdef ETIME /* Missing on FreeBSD */
    case ETIME:     return STATUS_IO_TIMEOUT;
#endif
    case ENOEXEC:   /* ?? */
    case EEXIST:    /* ?? */
    default:
        FIXME( "Converting errno %d to STATUS_UNSUCCESSFUL\n", err );
        return STATUS_UNSUCCESSFUL;
    }
}


/* Quick check whether a file has any extended attributes at all.
 * Returns 0 if definitely no xattrs (or unsupported), 1 if xattrs exist or unknown. */
static int xattr_has_any_path( const char *path )
{
#ifdef HAVE_SYS_XATTR_H
    ssize_t ret;
# ifdef XATTR_ADDITIONAL_OPTIONS
    ret = listxattr( path, NULL, 0, 0 );
# else
    ret = listxattr( path, NULL, 0 );
# endif
    if (ret == 0) return 0;
    if (ret < 0 && (errno == ENOTSUP || errno == ENOSYS || errno == EPERM)) return 0;
#endif
    return 1;
}


static int xattr_has_any_fd( int filedes )
{
#ifdef HAVE_SYS_XATTR_H
    ssize_t ret;
# ifdef XATTR_ADDITIONAL_OPTIONS
    ret = flistxattr( filedes, NULL, 0, 0 );
# else
    ret = flistxattr( filedes, NULL, 0 );
# endif
    if (ret == 0) return 0;
    if (ret < 0 && (errno == ENOTSUP || errno == ENOSYS || errno == EPERM)) return 0;
#endif
    return 1;
}


static int xattr_fremove_dev( int filedes, dev_t dev, const char *name )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_dev( dev ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fremovexattr( filedes, name, 0 );
# else
    return fremovexattr( filedes, name );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_delete_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN] );
#else
    errno = ENOSYS;
    return -1;
#endif
}


static int xattr_fremove( int filedes, const char *name )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_fd( filedes ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fremovexattr( filedes, name, 0 );
# else
    return fremovexattr( filedes, name );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_delete_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN] );
#else
    errno = ENOSYS;
    return -1;
#endif
}


static int xattr_fset_dev( int filedes, dev_t dev, const char *name, const void *value, size_t size )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_dev( dev ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fsetxattr( filedes, name, value, size, 0, 0 );
# else
    return fsetxattr( filedes, name, value, size, 0 );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_set_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                           value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}


static int xattr_fset( int filedes, const char *name, const void *value, size_t size )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_fd( filedes ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fsetxattr( filedes, name, value, size, 0, 0 );
# else
    return fsetxattr( filedes, name, value, size, 0 );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_set_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                           value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}


/* On macOS, getxattr() is significantly slower than listxattr()
 * (even for files with no extended attributes).
 */
#ifdef __APPLE__
static BOOL xattr_exists( const char **path, int *filedes, const char *name )
{
    char xattrs[1024];
    ssize_t i = 0, ret;

    if (path)
        ret = listxattr( *path, xattrs, sizeof(xattrs), 0 );
    else
        ret = flistxattr( *filedes, xattrs, sizeof(xattrs), 0 );
    if (ret == -1)
        return errno == ERANGE;

    while (i < ret)
    {
        if (!strcmp( name, &xattrs[i] ))
            return TRUE;
        i += strlen(&xattrs[i]) + 1;
    }

    errno = ENOATTR;
    return FALSE;
}
#endif


static int xattr_get_dev( const char *path, dev_t dev, const char *name, void *value, size_t size )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_dev( dev ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef __APPLE__
    if (!xattr_exists( &path, NULL, name ))
        return -1;
#endif

#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return getxattr( path, name, value, size, 0, 0 );
# else
    return getxattr( path, name, value, size );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_get_file( path, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                             value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}


static int xattr_fget_dev( int filedes, dev_t dev, const char *name, void *value, size_t size )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_dev( dev ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef __APPLE__
    if (!xattr_exists( NULL, &filedes, name ))
        return -1;
#endif

#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fgetxattr( filedes, name, value, size, 0, 0 );
# else
    return fgetxattr( filedes, name, value, size );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_get_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                           value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}


static int xattr_fget( int filedes, const char *name, void *value, size_t size )
{
    if (!strncmp( name, XATTR_USER_PREFIX, XATTR_USER_PREFIX_LEN ) && wine_is_ntfs_fd( filedes ))
    {
        errno = ENOTSUP;
        return -1;
    }
#ifdef __APPLE__
    if (!xattr_exists( NULL, &filedes, name ))
        return -1;
#endif

#ifdef HAVE_SYS_XATTR_H
# ifdef XATTR_ADDITIONAL_OPTIONS
    return fgetxattr( filedes, name, value, size, 0, 0 );
# else
    return fgetxattr( filedes, name, value, size );
# endif
#elif defined(HAVE_SYS_EXTATTR_H)
    return extattr_get_fd( filedes, EXTATTR_NAMESPACE_USER, &name[XATTR_USER_PREFIX_LEN],
                           value, size );
#else
    errno = ENOSYS;
    return -1;
#endif
}


/* get space from the current directory data buffer, allocating a new one if necessary */
static void *get_dir_data_space( struct dir_data *data, unsigned int size )
{
    struct dir_data_buffer *buffer = data->buffer;
    void *ret;

    if (!buffer || size > buffer->size - buffer->pos)
    {
        unsigned int new_size = buffer ? buffer->size * 2 : dir_data_buffer_initial_size;
        if (new_size < size) new_size = size;
        if (!(buffer = malloc( offsetof( struct dir_data_buffer, data[new_size] ) ))) return NULL;
        buffer->pos  = 0;
        buffer->size = new_size;
        buffer->next = data->buffer;
        data->buffer = buffer;
    }
    ret = buffer->data + buffer->pos;
    buffer->pos += size;
    return ret;
}

/* add a string to the directory data buffer */
static const char *add_dir_data_nameA( struct dir_data *data, const char *name )
{
    /* keep buffer data WCHAR-aligned */
    char *ptr = get_dir_data_space( data, (strlen( name ) + sizeof(WCHAR)) & ~(sizeof(WCHAR) - 1) );
    if (ptr) strcpy( ptr, name );
    return ptr;
}

/* add a Unicode string to the directory data buffer */
static const WCHAR *add_dir_data_nameW( struct dir_data *data, const WCHAR *name )
{
    WCHAR *ptr = get_dir_data_space( data, (wcslen( name ) + 1) * sizeof(WCHAR) );
    if (ptr) wcscpy( ptr, name );
    return ptr;
}

/* add an entry to the directory names array */
static BOOL add_dir_data_names( struct dir_data *data, const WCHAR *long_name,
                                const WCHAR *short_name, const char *unix_name )
{
    static const WCHAR empty[1];
    struct dir_data_names *names = data->names;

    if (data->count >= data->size)
    {
        unsigned int new_size = max( data->size * 2, dir_data_names_initial_size );

        if (!(names = realloc( names, new_size * sizeof(*names) ))) return FALSE;
        data->size  = new_size;
        data->names = names;
    }

    if (short_name[0])
    {
        if (!(names[data->count].short_name = add_dir_data_nameW( data, short_name ))) return FALSE;
    }
    else names[data->count].short_name = empty;

    if (!(names[data->count].long_name = add_dir_data_nameW( data, long_name ))) return FALSE;
    if (!(names[data->count].unix_name = add_dir_data_nameA( data, unix_name ))) return FALSE;
    data->count++;
    return TRUE;
}

/* free the complete directory data structure */
static void free_dir_data( struct dir_data *data )
{
    struct dir_data_buffer *buffer, *next;

    if (!data) return;

    for (buffer = data->buffer; buffer; buffer = next)
    {
        next = buffer->next;
        free( buffer );
    }
    free( data->names );
    free( data->mask.Buffer );
    free( data );
}


/* support for a directory queue for filesystem searches */

struct dir_name
{
    struct list entry;
    char name[1];
};

static NTSTATUS add_dir_to_queue( struct list *queue, const char *name )
{
    int len = strlen( name ) + 1;
    struct dir_name *dir = malloc( offsetof( struct dir_name, name[len] ));
    if (!dir) return STATUS_NO_MEMORY;
    strcpy( dir->name, name );
    list_add_tail( queue, &dir->entry );
    return STATUS_SUCCESS;
}

static NTSTATUS next_dir_in_queue( struct list *queue, char *name )
{
    struct list *head = list_head( queue );
    if (head)
    {
        struct dir_name *dir = LIST_ENTRY( head, struct dir_name, entry );
        strcpy( name, dir->name );
        list_remove( &dir->entry );
        free( dir );
        return STATUS_SUCCESS;
    }
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

static void flush_dir_queue( struct list *queue )
{
    struct list *head;

    while ((head = list_head( queue )))
    {
        struct dir_name *dir = LIST_ENTRY( head, struct dir_name, entry );
        list_remove( &dir->entry );
        free( dir );
    }
}


#if defined(HAVE_GETATTRLIST) && defined(ATTR_VOL_CAPABILITIES) && \
    defined(VOL_CAPABILITIES_FORMAT) && defined(VOL_CAP_FMT_CASE_SENSITIVE)

#ifdef __ANDROID__

static char *unescape_field( char *str )
{
    char *in, *out;

    for (in = out = str; *in; in++, out++)
    {
        *out = *in;
        if (in[0] == '\\')
        {
            if (in[1] == '\\')
            {
                out[0] = '\\';
                in++;
            }
            else if (in[1] == '0' && in[2] == '4' && in[3] == '0')
            {
                out[0] = ' ';
                in += 3;
            }
            else if (in[1] == '0' && in[2] == '1' && in[3] == '1')
            {
                out[0] = '\t';
                in += 3;
            }
            else if (in[1] == '0' && in[2] == '1' && in[3] == '2')
            {
                out[0] = '\n';
                in += 3;
            }
            else if (in[1] == '1' && in[2] == '3' && in[3] == '4')
            {
                out[0] = '\\';
                in += 3;
            }
        }
    }
    *out = '\0';

    return str;
}

static inline char *get_field( char **str )
{
    char *ret;

    ret = strsep( str, " \t" );
    if (*str) *str += strspn( *str, " \t" );

    return ret;
}
/************************************************************************
 *                    getmntent_replacement
 *
 * getmntent replacement for Android.
 *
 * NB returned static buffer is not thread safe; protect with mnt_mutex.
 */
static struct mntent *getmntent_replacement( FILE *f )
{
    static struct mntent entry;
    static char buf[4096];
    char *p, *start;

    do
    {
        if (!fgets( buf, sizeof(buf), f )) return NULL;
        p = strchr( buf, '\n' );
        if (p) *p = '\0';
        else /* Partially unread line, move file ptr to end */
        {
            char tmp[1024];
            while (fgets( tmp, sizeof(tmp), f ))
                if (strchr( tmp, '\n' )) break;
        }
        start = buf + strspn( buf, " \t" );
    } while (start[0] == '\0' || start[0] == '#');

    p = get_field( &start );
    entry.mnt_fsname = p ? unescape_field( p ) : (char *)"";

    p = get_field( &start );
    entry.mnt_dir = p ? unescape_field( p ) : (char *)"";

    p = get_field( &start );
    entry.mnt_type = p ? unescape_field( p ) : (char *)"";

    p = get_field( &start );
    entry.mnt_opts = p ? unescape_field( p ) : (char *)"";

    p = get_field( &start );
    entry.mnt_freq = p ? atoi(p) : 0;

    p = get_field( &start );
    entry.mnt_passno = p ? atoi(p) : 0;

    return &entry;
}
#define getmntent getmntent_replacement
#endif

static pthread_mutex_t mnt_mutex = PTHREAD_MUTEX_INITIALIZER;

/***********************************************************************
 *           get_device_mount_point
 *
 * Return the current mount point for a device.
 */
static char *get_device_mount_point( dev_t dev )
{
    char *ret = NULL;

#ifdef linux
    FILE *f;

    mutex_lock( &mnt_mutex );

#ifdef __ANDROID__
    if ((f = fopen( "/proc/mounts", "r" )))
#else
    if ((f = fopen( "/etc/mtab", "r" )))
#endif
    {
        struct mntent *entry;
        struct stat st;
        char *p, *device;

        while ((entry = getmntent( f )))
        {
            /* don't even bother stat'ing network mounts, there's no meaningful device anyway */
            if (!strcmp( entry->mnt_type, "nfs" ) ||
                !strcmp( entry->mnt_type, "cifs" ) ||
                !strcmp( entry->mnt_type, "smbfs" ) ||
                !strcmp( entry->mnt_type, "ncpfs" )) continue;

            if (!strcmp( entry->mnt_type, "supermount" ))
            {
                if ((device = strstr( entry->mnt_opts, "dev=" )))
                {
                    device += 4;
                    if ((p = strchr( device, ',' ))) *p = 0;
                }
            }
            else if (!stat( entry->mnt_fsname, &st ) && S_ISREG(st.st_mode))
            {
                /* if device is a regular file check for a loop mount */
                if ((device = strstr( entry->mnt_opts, "loop=" )))
                {
                    device += 5;
                    if ((p = strchr( device, ',' ))) *p = 0;
                }
            }
            else device = entry->mnt_fsname;

            if (device && !stat( device, &st ) && S_ISBLK(st.st_mode) && st.st_rdev == dev)
            {
                ret = strdup( entry->mnt_dir );
                break;
            }
        }
        fclose( f );
    }
    mutex_unlock( &mnt_mutex );
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__FreeBSD_kernel__)
    struct statfs *entry;
    struct stat st;
    int i, size;

    mutex_lock( &mnt_mutex );

    size = getmntinfo( &entry, MNT_NOWAIT );
    for (i = 0; i < size; i++)
    {
        if (stat( entry[i].f_mntfromname, &st ) == -1) continue;
        if (S_ISBLK(st.st_mode) && st.st_rdev == dev)
        {
            ret = strdup( entry[i].f_mntonname );
            break;
        }
    }
    mutex_unlock( &mnt_mutex );
#else
    static int warned;
    if (!warned++) FIXME( "unmounting devices not supported on this platform\n" );
#endif
    return ret;
}

static pthread_mutex_t fs_cache_mutex = PTHREAD_MUTEX_INITIALIZER;

struct get_fsid
{
    ULONG size;
    dev_t dev;
    fsid_t fsid;
};

struct fs_cache
{
    dev_t dev;
    fsid_t fsid;
    BOOLEAN case_sensitive;
} fs_cache[64];

struct vol_caps
{
    ULONG size;
    vol_capabilities_attr_t caps;
};

/***********************************************************************
 *           look_up_fs_cache
 *
 * Checks if the specified file system is in the cache.
 */
static struct fs_cache *look_up_fs_cache( dev_t dev )
{
    int i;
    for (i = 0; i < ARRAY_SIZE( fs_cache ); i++)
        if (fs_cache[i].dev == dev)
            return fs_cache+i;
    return NULL;
}

/***********************************************************************
 *           add_fs_cache
 *
 * Adds the specified file system to the cache.
 */
static void add_fs_cache( dev_t dev, fsid_t fsid, BOOLEAN case_sensitive )
{
    int i;
    struct fs_cache *entry = look_up_fs_cache( dev );
    static int once = 0;
    if (entry)
    {
        /* Update the cache */
        entry->fsid = fsid;
        entry->case_sensitive = case_sensitive;
        return;
    }

    /* Add a new entry */
    for (i = 0; i < ARRAY_SIZE( fs_cache ); i++)
        if (fs_cache[i].dev == 0)
        {
            /* This entry is empty, use it */
            fs_cache[i].dev = dev;
            fs_cache[i].fsid = fsid;
            fs_cache[i].case_sensitive = case_sensitive;
            return;
        }

    /* Cache is out of space, warn */
    if (!once++)
        WARN( "FS cache is out of space, expect performance problems\n" );
}

/***********************************************************************
 *           get_dir_case_sensitivity_attr
 *
 * Checks if the volume containing the specified directory is case
 * sensitive or not. Uses getattrlist(2)/getattrlistat(2).
 */
static int get_dir_case_sensitivity_attr( int root_fd, const char *dir )
{
    BOOLEAN ret = FALSE;
    char *mntpoint;
    struct attrlist attr;
    struct vol_caps caps;
    struct get_fsid get_fsid;
    struct fs_cache *entry;

    /* First get the FS ID of the volume */
    attr.bitmapcount = ATTR_BIT_MAP_COUNT;
    attr.reserved = 0;
    attr.commonattr = ATTR_CMN_DEVID|ATTR_CMN_FSID;
    attr.volattr = attr.dirattr = attr.fileattr = attr.forkattr = 0;
    get_fsid.size = 0;
    if (getattrlistat( root_fd, dir, &attr, &get_fsid, sizeof(get_fsid), 0 ) != 0 ||
        get_fsid.size != sizeof(get_fsid))
        return -1;

    /* Try to look it up in the cache */
    mutex_lock( &fs_cache_mutex );
    entry = look_up_fs_cache( get_fsid.dev );
    if (entry && !memcmp( &entry->fsid, &get_fsid.fsid, sizeof(fsid_t) ))
    {
        /* Cache lookup succeeded */
        ret = entry->case_sensitive;
        goto done;
    }

    /* Cache is stale at this point, we have to update it */
    mntpoint = get_device_mount_point( get_fsid.dev );
    /* Now look up the case-sensitivity */
    attr.commonattr = 0;
    attr.volattr = ATTR_VOL_INFO|ATTR_VOL_CAPABILITIES;
    if (getattrlist( mntpoint, &attr, &caps, sizeof(caps), 0 ) < 0)
    {
        free( mntpoint );
        add_fs_cache( get_fsid.dev, get_fsid.fsid, TRUE );
        ret = TRUE;
        goto done;
    }
    free( mntpoint );
    if (caps.size == sizeof(caps) &&
        (caps.caps.valid[VOL_CAPABILITIES_FORMAT] &
         (VOL_CAP_FMT_CASE_SENSITIVE | VOL_CAP_FMT_CASE_PRESERVING)) ==
        (VOL_CAP_FMT_CASE_SENSITIVE | VOL_CAP_FMT_CASE_PRESERVING))
    {
        if ((caps.caps.capabilities[VOL_CAPABILITIES_FORMAT] &
            VOL_CAP_FMT_CASE_SENSITIVE) != VOL_CAP_FMT_CASE_SENSITIVE)
            ret = FALSE;
        else
            ret = TRUE;
        /* Update the cache */
        add_fs_cache( get_fsid.dev, get_fsid.fsid, ret );
        goto done;
    }

done:
    mutex_unlock( &fs_cache_mutex );
    return ret;
}
#endif

static inline void stat_get_mtim( const struct stat *st, time_t *sec, long *nsec )
{
    *sec = st->st_mtime;
#ifdef HAVE_STRUCT_STAT_ST_MTIM
    *nsec = st->st_mtim.tv_nsec;
#elif defined(HAVE_STRUCT_STAT_ST_MTIMESPEC)
    *nsec = st->st_mtimespec.tv_nsec;
#else
    *nsec = 0;
#endif
}

static inline void stat_get_ctim( const struct stat *st, time_t *sec, long *nsec )
{
    *sec = st->st_ctime;
#ifdef HAVE_STRUCT_STAT_ST_CTIM
    *nsec = st->st_ctim.tv_nsec;
#elif defined(HAVE_STRUCT_STAT_ST_CTIMESPEC)
    *nsec = st->st_ctimespec.tv_nsec;
#else
    *nsec = 0;
#endif
}

/***********************************************************************
 *           get_dir_case_sensitivity_stat
 *
 * Checks if the volume containing the specified directory is case
 * sensitive or not. Uses (f)statfs(2), statvfs(2), fstatat(2), or ioctl(2).
 */
static BOOLEAN get_dir_case_sensitivity_stat( int root_fd, const char *dir,
                                              const struct stat *dir_st, BOOLEAN *is_vfat_ret )
{
#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__FreeBSD_kernel__)
    struct statfs stfs;
    int fd;

    if (is_vfat_ret) *is_vfat_ret = FALSE;
    if ((fd = openat( root_fd, dir, O_RDONLY )) == -1) return TRUE;
    if (fstatfs( fd, &stfs ) == -1)
    {
        close( fd );
        return TRUE;
    }
    close( fd );
    /* Assume these file systems are always case insensitive.*/
    if (!strcmp( stfs.f_fstypename, "fusefs" ) &&
        !strncmp( stfs.f_mntfromname, "ciopfs", 5 ))
        return FALSE;
    /* msdosfs was case-insensitive since FreeBSD 8, if not earlier */
    if (!strcmp( stfs.f_fstypename, "msdosfs" ) ||
        /* older CIFS protocol versions uppercase filename on the client,
         * newer versions should be case-insensitive on the server anyway */
        !strcmp( stfs.f_fstypename, "smbfs" ))
        return FALSE;
    /* no ntfs-3g: modern fusefs has no way to report the filesystem on FreeBSD
     * no cd9660 or udf, they're case-sensitive on FreeBSD
     */
#ifdef __APPLE__
    if (!strcmp( stfs.f_fstypename, "msdos" ) ||
        !strcmp( stfs.f_fstypename, "cd9660" ) ||
        !strcmp( stfs.f_fstypename, "udf" ) ||
        !strcmp( stfs.f_fstypename, "ntfs" ))
        return FALSE;
     if (!strcmp( stfs.f_fstypename, "hfs" ) && (stfs.f_fssubtype == 0 ||
                                                 stfs.f_fssubtype == 1 ||
                                                 stfs.f_fssubtype == 128))
        return FALSE;
#endif
    return TRUE;

#elif defined(__linux__)
    BOOLEAN sens = TRUE;
    BOOLEAN is_vfat = FALSE;
    struct statfs stfs;
    struct stat st;
    int fd, flags;

    if ((fd = openat( root_fd, dir, O_RDONLY | O_NONBLOCK )) == -1)
    {
        if (is_vfat_ret) *is_vfat_ret = FALSE;
        return TRUE;
    }

    if ((dir_st && wine_is_nocase_fs_dev( dir_st->st_dev )) || (!dir_st && wine_is_nocase_fs_fd( fd )))
    {
        sens = FALSE;
        if (fstatfs( fd, &stfs ) == 0 && (unsigned long)stfs.f_type == WINE_MSDOS_SUPER_MAGIC)
            is_vfat = TRUE;
    }
    else if (ioctl( fd, EXT2_IOC_GETFLAGS, &flags ) != -1 && (flags & EXT4_CASEFOLD_FL))
    {
        sens = FALSE;
    }
    else if (fstatfs( fd, &stfs ) == 0)
    {
        if ((unsigned long)stfs.f_type == WINE_MSDOS_SUPER_MAGIC)
            is_vfat = TRUE;
        else if (stfs.f_type == 0x65735546 /* FUSE_SUPER_MAGIC */ &&   /* CIOPFS is case insensitive.  Instead of */
                 fstatat( fd, ".ciopfs", &st, AT_NO_AUTOMOUNT ) == 0)  /* parsing mtab to discover if the FUSE FS is CIOPFS, look for .ciopfs in the dir. */
            sens = FALSE;
    }

    close( fd );
    if (is_vfat_ret) *is_vfat_ret = is_vfat;
    return sens;
#else
    if (is_vfat_ret) *is_vfat_ret = FALSE;
    return TRUE;
#endif
}


struct dir_case_sens_cache_entry
{
    unsigned int seq;
    unsigned char flags; /* bit 0 = sens, bit 1 = is_vfat */
    dev_t dev;
    ino_t ino;
    time_t ctime_sec;
    long ctime_nsec;
};

#define DIR_CASE_SENS_CACHE_SIZE 256
static struct dir_case_sens_cache_entry dir_case_sens_cache[DIR_CASE_SENS_CACHE_SIZE];

/***********************************************************************
 *           get_dir_case_sensitivity_cached
 *
 * Cached lookup of directory case sensitivity (and VFAT flag) keyed by (st_dev, st_ino).
 */
static BOOLEAN get_dir_case_sensitivity_cached( int root_fd, const char *dir,
                                                const struct stat *dir_st, BOOLEAN *is_vfat_ret )
{
    BOOLEAN sens, is_vfat = FALSE;
    struct stat local_st;
    const struct stat *st = dir_st;
    time_t csec = 0;
    long cnsec = 0;
    unsigned int idx, seq1, seq;
    struct dir_case_sens_cache_entry *slot = NULL;

    if (!st)
    {
        if (fstatat( root_fd, dir, &local_st, 0 ) == 0) st = &local_st;
    }

    if (st)
    {
        unsigned long long h = ((unsigned long long)st->st_dev * 0x9e3779b97f4a7c15ULL) ^
                               ((unsigned long long)st->st_ino * 0xbf58476d1ce4e5b9ULL);
        idx = (unsigned int)((h ^ (h >> 32) ^ (h >> 16)) & (DIR_CASE_SENS_CACHE_SIZE - 1));
        slot = &dir_case_sens_cache[idx];
        stat_get_ctim( st, &csec, &cnsec );

        seq1 = __atomic_load_n( &slot->seq, __ATOMIC_ACQUIRE );
        if (seq1 && !(seq1 & 1u))
        {
            dev_t d = __atomic_load_n( &slot->dev, __ATOMIC_RELAXED );
            ino_t i = __atomic_load_n( &slot->ino, __ATOMIC_RELAXED );
            time_t cs = __atomic_load_n( &slot->ctime_sec, __ATOMIC_RELAXED );
            long cns = __atomic_load_n( &slot->ctime_nsec, __ATOMIC_RELAXED );
            unsigned char fl = __atomic_load_n( &slot->flags, __ATOMIC_RELAXED );
            __atomic_thread_fence( __ATOMIC_ACQUIRE );
            if (__atomic_load_n( &slot->seq, __ATOMIC_RELAXED ) == seq1 &&
                d == st->st_dev && i == st->st_ino && cs == csec && cns == cnsec)
            {
                if (is_vfat_ret) *is_vfat_ret = (fl & 2) != 0;
                return (fl & 1) != 0;
            }
        }
    }

#if defined(HAVE_GETATTRLIST) && defined(ATTR_VOL_CAPABILITIES) && \
    defined(VOL_CAPABILITIES_FORMAT) && defined(VOL_CAP_FMT_CASE_SENSITIVE)
    {
        int case_sensitive = get_dir_case_sensitivity_attr( root_fd, dir );
        if (case_sensitive != -1)
            sens = case_sensitive;
        else
            sens = get_dir_case_sensitivity_stat( root_fd, dir, st, &is_vfat );
    }
#else
    sens = get_dir_case_sensitivity_stat( root_fd, dir, st, &is_vfat );
#endif

    if (st)
    {
        unsigned char fl = (sens ? 1 : 0) | (is_vfat ? 2 : 0);
        seq = __atomic_load_n( &slot->seq, __ATOMIC_RELAXED );
        if (!(seq & 1u) &&
            __atomic_compare_exchange_n( &slot->seq, &seq, seq + 1u, 0,
                                         __ATOMIC_ACQUIRE, __ATOMIC_RELAXED ))
        {
            unsigned int next_seq = (seq + 2u) ? (seq + 2u) : 2u;
            __atomic_store_n( &slot->dev, st->st_dev, __ATOMIC_RELAXED );
            __atomic_store_n( &slot->ino, st->st_ino, __ATOMIC_RELAXED );
            __atomic_store_n( &slot->ctime_sec, csec, __ATOMIC_RELAXED );
            __atomic_store_n( &slot->ctime_nsec, cnsec, __ATOMIC_RELAXED );
            __atomic_store_n( &slot->flags, fl, __ATOMIC_RELAXED );
            __atomic_store_n( &slot->seq, next_seq, __ATOMIC_RELEASE );
        }
    }

    if (is_vfat_ret) *is_vfat_ret = is_vfat;
    return sens;
}


/***********************************************************************
 *           get_dir_case_sensitivity
 *
 * Checks if the volume containing the specified directory is case
 * sensitive or not. Uses multiple methods, depending on platform.
 */
static BOOLEAN get_dir_case_sensitivity( int root_fd, const char *dir )
{
    return get_dir_case_sensitivity_cached( root_fd, dir, NULL, NULL );
}


/***********************************************************************
 *           is_hidden_file
 *
 * Check if the specified file should be hidden based on its unix path and the show dot files option.
 */
static BOOL is_hidden_file( const char *name )
{
    const char *p;

    if (show_dot_files) return FALSE;

    p = name + strlen( name );
    while (p > name && p[-1] == '/') p--;
    while (p > name && p[-1] != '/') p--;
    if (*p++ != '.') return FALSE;
    if (!*p || *p == '/') return FALSE;  /* "." directory */
    if (*p++ != '.') return TRUE;
    if (!*p || *p == '/') return FALSE;  /* ".." directory */
    return TRUE;
}


/***********************************************************************
 *           hash_short_file_name
 *
 * Transform a Unix file name into a hashed DOS name. If the name is not a valid
 * DOS name, it is replaced by a hashed version that fits in 8.3 format.
 * 'buffer' must be at least 12 characters long.
 * Returns length of short name in bytes; short name is NOT null-terminated.
 */
static ULONG hash_short_file_name( const WCHAR *name, int length, LPWSTR buffer )
{
    static const char hash_chars[32] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";

    LPCWSTR p, ext, end = name + length;
    LPWSTR dst;
    unsigned short hash;
    int i;

    /* Compute the hash code of the file name */
    /* If you know something about hash functions, feel free to */
    /* insert a better algorithm here... */
    if (!is_case_sensitive)
    {
        for (p = name, hash = 0xbeef; p < end - 1; p++)
            hash = (hash<<3) ^ (hash>>5) ^ towlower(*p) ^ (towlower(p[1]) << 8);
        hash = (hash<<3) ^ (hash>>5) ^ towlower(*p); /* Last character */
    }
    else
    {
        for (p = name, hash = 0xbeef; p < end - 1; p++)
            hash = (hash << 3) ^ (hash >> 5) ^ *p ^ (p[1] << 8);
        hash = (hash << 3) ^ (hash >> 5) ^ *p;  /* Last character */
    }

    /* Find last dot for start of the extension */
    p = name;
    while (*p == '.') ++p;
    for (p = p + 1, ext = NULL; p < end - 1; p++) if (*p == '.') ext = p;

    /* Copy first 4 chars, replacing invalid chars with '_' */
    for (i = 4, p = name, dst = buffer; i > 0; p++)
    {
        if (p == end || p == ext) break;
        if (*p == '.') continue;
        *dst++ = is_invalid_dos_char(*p) ? '_' : *p;
        i--;
    }
    /* Pad to 5 chars with '~' */
    while (i-- >= 0) *dst++ = '~';

    /* Insert hash code converted to 3 ASCII chars */
    *dst++ = hash_chars[(hash >> 10) & 0x1f];
    *dst++ = hash_chars[(hash >> 5) & 0x1f];
    *dst++ = hash_chars[hash & 0x1f];

    /* Copy the first 3 chars of the extension (if any) */
    if (ext)
    {
        *dst++ = '.';
        for (i = 3, ext++; (i > 0) && ext < end; i--, ext++)
            *dst++ = is_invalid_dos_char(*ext) ? '_' : *ext;
    }
    return dst - buffer;
}


/***********************************************************************
 *           match_filename_part
 *
 * Recursive helper for match_filename().
 *
 */
static BOOLEAN match_filename_part( const WCHAR *name, const WCHAR *name_end, const WCHAR *mask, const WCHAR *mask_end )
{
    WCHAR c;

    while (name < name_end && mask < mask_end)
    {
        switch(*mask)
        {
        case '*':
            mask++;
            while (mask < mask_end && *mask == '*') mask++;  /* Skip consecutive '*' */
            if (mask == mask_end) return TRUE; /* end of mask is all '*', so match */

            while (name < name_end)
            {
                c = *mask == '"' ? '.' : *mask;
                if (!is_wildcard(c))
                {
                    if (is_case_sensitive)
                        while (name < name_end && (*name != c)) name++;
                    else
                        while (name < name_end && (towupper(*name) != towupper(c))) name++;
                }
                if (match_filename_part( name, name_end, mask, mask_end )) return TRUE;
                ++name;
            }
            break;
        case '<':
        {
            const WCHAR *next_dot;
            BOOL had_dot = FALSE;

            ++mask;
            while (name < name_end)
            {
                next_dot = name;
                while (next_dot < name_end && *next_dot != '.') ++next_dot;
                if (next_dot == name_end && had_dot) break;
                if (next_dot < name_end)
                {
                    had_dot = TRUE;
                    ++next_dot;
                }
                if (mask < mask_end)
                {
                    while (name < next_dot)
                    {
                        c = *mask == '"' ? '.' : *mask;
                        if (!is_wildcard(c))
                        {
                            if (is_case_sensitive)
                                while (name < next_dot && (*name != c)) name++;
                            else
                                while (name < next_dot && (towupper(*name) != towupper(c))) name++;
                        }
                        if (match_filename_part( name, name_end, mask, mask_end )) return TRUE;
                        ++name;
                    }
                }
                name = next_dot;
            }
            break;
        }
        case '?':
            mask++;
            name++;
            break;
        case '>':
            mask++;
            if (*name == '.')
            {
                while (mask < mask_end && *mask == '>') mask++;
                if (mask == mask_end) name++;
            }
            else name++;
            break;
        default:
            c = *mask == '"' ? '.' : *mask;
            if (is_case_sensitive && c != *name) return FALSE;
            if (!is_case_sensitive && towupper(c) != towupper(*name)) return FALSE;
            mask++;
            name++;
            break;
        }
    }
    while (mask < mask_end && (*mask == '*' || *mask == '<' || *mask == '"' || *mask == '>'))
        mask++;
    return (name == name_end && mask == mask_end);
}


/***********************************************************************
 *           match_filename
 *
 * Check a file name against a mask.
 *
 */
static BOOLEAN match_filename( const WCHAR *name, int length, const UNICODE_STRING *mask_str )
{
    /* Special handling for parent directory. */
    if (length == 2 && name[0] == '.' && name[1] == '.') --length;

    return match_filename_part( name, name + length, mask_str->Buffer,
                                mask_str->Buffer + mask_str->Length / sizeof(WCHAR));
}


/***********************************************************************
 *           is_legal_8dot3_name
 *
 * Simplified version of RtlIsNameLegalDOS8Dot3.
 */
static BOOLEAN is_legal_8dot3_name( const WCHAR *name, int len )
{
    static const WCHAR invalid_chars[] = { INVALID_DOS_CHARS,':','/','\\',0 };
    int i, dot = -1;

    if (len > 12) return FALSE;

    /* a starting . is invalid, except for . and .. */
    if (len > 0 && name[0] == '.') return (len == 1 || (len == 2 && name[1] == '.'));

    for (i = 0; i < len; i++)
    {
        if (name[i] > 0x7f) return FALSE;
        if (wcschr( invalid_chars, name[i] )) return FALSE;
        if (name[i] == '.')
        {
            if (dot != -1) return FALSE;
            dot = i;
        }
    }

    if (dot == -1) return (len <= 8);
    if (dot > 8) return FALSE;
    return (len - dot > 1 && len - dot < 5);
}


/***********************************************************************
 *           append_entry
 *
 * Add a file to the directory data if it matches the mask.
 */
static BOOL append_entry( struct dir_data *data, const char *long_name,
                          const char *short_name, const UNICODE_STRING *mask )
{
    int long_len, short_len;
    WCHAR long_nameW[MAX_DIR_ENTRY_LEN + 1];
    WCHAR short_nameW[13];

    long_len = ntdll_umbstowcs( long_name, strlen(long_name), long_nameW, ARRAY_SIZE(long_nameW) );
    if (long_len == ARRAY_SIZE(long_nameW)) return TRUE;
    if (long_len > 0 && long_nameW[long_len - 1] == '?') --long_len;
    long_nameW[long_len] = 0;

    if (short_name)
    {
        short_len = ntdll_umbstowcs( short_name, strlen(short_name),
                                     short_nameW, ARRAY_SIZE( short_nameW ) - 1 );
    }
    else  /* generate a short name if necessary */
    {
        short_len = 0;
        if (!is_legal_8dot3_name( long_nameW, long_len ))
            short_len = hash_short_file_name( long_nameW, long_len, short_nameW );
    }
    short_nameW[short_len] = 0;
    wcsupr( short_nameW );

    TRACE( "long %s short %s mask %s\n",
           debugstr_w( long_nameW ), debugstr_w( short_nameW ), debugstr_us( mask ));

    if (mask && !match_filename( long_nameW, long_len, mask ))
    {
        if (!short_len) return TRUE;  /* no short name to match */
        if (!match_filename( short_nameW, short_len, mask )) return TRUE;
    }

    return add_dir_data_names( data, long_nameW, short_nameW, long_name );
}


/* fetch the attributes of a file */
static inline ULONG get_file_attributes( const struct stat *st )
{
    ULONG attr;

    if (S_ISDIR(st->st_mode))
        attr = FILE_ATTRIBUTE_DIRECTORY;
    else
        attr = FILE_ATTRIBUTE_ARCHIVE;
    if (!(st->st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)))
        attr |= FILE_ATTRIBUTE_READONLY;
    return attr;
}


/* decode the xattr-stored DOS attributes; returns -1 if unparseable */
static int parse_samba_dos_attrib_data( char *data, int len )
{
    char *end;
    int val;

    if (len > 2 && data[0] == '0' && data[1] == 'x')
    {
        data[len] = 0;
        val = strtol( data, &end, 16 );
        if (!*end) return val & XATTR_ATTRIBS_MASK;
    }
    else
    {
        static BOOL once;
        if (!once++) FIXME( "Unhandled " SAMBA_XATTR_DOS_ATTRIB " extended attribute value.\n" );
    }
    return -1;
}


static BOOL fd_is_mount_point( int fd, const struct stat *st )
{
    struct stat parent;
    return S_ISDIR( st->st_mode ) && !fstatat( fd, "..", &parent, 0 )
            && (parent.st_dev != st->st_dev || parent.st_ino == st->st_ino);
}


static unsigned int server_get_unix_name( HANDLE handle, char **unix_name );


/* get the stat info and file attributes for a file (by file descriptor) */
static int fd_get_file_info( HANDLE handle, int fd, unsigned int options,
                             struct stat *st, ULONG *attr, ULONG *reparse_tag )
{
    char buffer[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
    char attr_data[65];
    int attr_len, ret;

    *attr = 0;
    ret = fstat( fd, st );
    if (ret == -1) return ret;
    *attr |= get_file_attributes( st );
    if (reparse_tag) *reparse_tag = 0;
    /* consider mount points to be reparse points (IO_REPARSE_TAG_MOUNT_POINT) */
    if (options & FILE_OPEN_REPARSE_POINT)
    {
        if (fd_is_mount_point( fd, st ))
        {
            *attr |= FILE_ATTRIBUTE_REPARSE_POINT;
            if (reparse_tag) *reparse_tag = IO_REPARSE_TAG_MOUNT_POINT;
        }
    }

    if (wine_is_ntfs_dev( st->st_dev ) || !xattr_has_any_fd( fd ))
        return ret;

    attr_len = xattr_fget_dev( fd, st->st_dev, XATTR_REPARSE, buffer, sizeof(buffer) );
    if (attr_len >= 0 && attr_len >= sizeof(ULONG))
    {
        *attr |= FILE_ATTRIBUTE_REPARSE_POINT;
        if (reparse_tag) memcpy( reparse_tag, buffer, sizeof(ULONG) );
    }

    attr_len = xattr_fget_dev( fd, st->st_dev, SAMBA_XATTR_DOS_ATTRIB, attr_data, sizeof(attr_data)-1 );
    if (attr_len != -1)
    {
        int xattr_bits = parse_samba_dos_attrib_data( attr_data, attr_len );
        if (xattr_bits != -1)
        {
            *attr = (*attr & ~FILE_ATTRIBUTE_ARCHIVE) | xattr_bits;
            if (!*attr) *attr = FILE_ATTRIBUTE_NORMAL;
        }
    }
    else
    {
        if (errno == ENOTSUP) return ret;
#ifdef ENODATA
        if (errno == ENODATA) return ret;
#endif
#ifdef ENOATTR
        if (errno == ENOATTR) return ret;
#endif
        WARN( "Failed to get extended attribute " SAMBA_XATTR_DOS_ATTRIB ". errno %d (%s)\n",
              errno, strerror( errno ) );
    }
    return ret;
}


static int fd_set_dos_attrib_dev( int fd, dev_t dev, UINT attr, BOOL force_set )
{
    attr &= XATTR_ATTRIBS_MASK;
    if (force_set || attr != 0)
    {
        /* encode the attributes in Samba 3 ASCII format. Samba 4 has extended
         * this format with more features, but retains compatibility with the
         * earlier format. */
        char data[11];
        int len = snprintf( data, sizeof(data), "0x%x", attr );
        return xattr_fset_dev( fd, dev, SAMBA_XATTR_DOS_ATTRIB, data, len );
    }
    else return xattr_fremove_dev( fd, dev, SAMBA_XATTR_DOS_ATTRIB );
}


static int fd_set_dos_attrib( int fd, UINT attr, BOOL force_set )
{
    attr &= XATTR_ATTRIBS_MASK;
    if (force_set || attr != 0)
    {
        /* encode the attributes in Samba 3 ASCII format. Samba 4 has extended
         * this format with more features, but retains compatibility with the
         * earlier format. */
        char data[11];
        int len = snprintf( data, sizeof(data), "0x%x", attr );
        return xattr_fset( fd, SAMBA_XATTR_DOS_ATTRIB, data, len );
    }
    else return xattr_fremove( fd, SAMBA_XATTR_DOS_ATTRIB );
}


/* set the stat info and file attributes for a file (by file descriptor) */
static NTSTATUS fd_set_file_info( int fd, UINT attr, BOOL force_set_xattr )
{
    struct stat st;
    char attr_data[65];
    int attr_len;

    if (!attr) return STATUS_SUCCESS;
    if (fstat( fd, &st ) == -1) return errno_to_status( errno );
    if (attr & FILE_ATTRIBUTE_READONLY)
    {
        if (S_ISDIR( st.st_mode))
            WARN("FILE_ATTRIBUTE_READONLY ignored for directory.\n");
        else
            st.st_mode &= ~0222; /* clear write permission bits */
    }
    else
    {
        /* add write permission only where we already have read permission */
        st.st_mode |= (0600 | ((st.st_mode & 044) >> 1)) & (~start_umask);
    }
    if (fchmod( fd, st.st_mode ) == -1)
    {
        if ((errno == EPERM || errno == EOPNOTSUPP || errno == ENOSYS || errno == EINVAL) &&
            wine_needs_win_names_dev( st.st_dev ))
            WARN( "ignoring fchmod error %d (%s) on Windows filesystem\n", errno, strerror( errno ) );
        else
            return errno_to_status( errno );
    }

    /* Preserve FILE_ATTRIBUTE_SPARSE_FILE (only FSCTL_SET_SPARSE may modify it) */
    attr &= ~FILE_ATTRIBUTE_SPARSE_FILE;
    if (!wine_is_ntfs_dev( st.st_dev ) && xattr_has_any_fd( fd ))
    {
        attr_len = xattr_fget_dev( fd, st.st_dev, SAMBA_XATTR_DOS_ATTRIB, attr_data, sizeof(attr_data) - 1 );
        if (attr_len != -1)
        {
            int cur = parse_samba_dos_attrib_data( attr_data, attr_len );
            if (cur != -1 && (cur & FILE_ATTRIBUTE_SPARSE_FILE))
                attr |= FILE_ATTRIBUTE_SPARSE_FILE;
        }
    }

    /* Always write xattr so explicit clearing of FILE_ATTRIBUTE_ARCHIVE is preserved */
    if (fd_set_dos_attrib_dev( fd, st.st_dev, attr, TRUE ) == -1 && errno != ENOTSUP)
        WARN( "Failed to set extended attribute " SAMBA_XATTR_DOS_ATTRIB ". errno %d (%s)\n",
              errno, strerror( errno ) );

    return STATUS_SUCCESS;
}


/* get the stat info and file attributes for a file (by name) */
static int get_file_info_ex( const char *path, BOOL has_parent, dev_t parent_dev, ino_t parent_ino,
                             struct stat *st, ULONG *attr, ULONG *reparse_tag, BOOL *has_xattrs )
{
    char buffer[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
    size_t len = strlen( path );
    char *parent_path;
    char attr_data[65];
    int attr_len, ret;
    BOOL is_dot_entry = (path[0] == '.' && (!path[1] || (path[1] == '.' && !path[2])));

    *attr = 0;
    if (has_xattrs) *has_xattrs = FALSE;
    ret = lstat( path, st );
    if (ret == -1) return ret;
    if (reparse_tag) *reparse_tag = 0;
    if (S_ISLNK( st->st_mode ))
    {
        ret = stat( path, st );
        if (ret == -1) return ret;
        /* is a symbolic link and a directory, consider these "reparse points" */
        if (S_ISDIR( st->st_mode ))
        {
            *attr |= FILE_ATTRIBUTE_REPARSE_POINT;
            if (reparse_tag) *reparse_tag = IO_REPARSE_TAG_LX_SYMLINK;
        }
    }
    else if (S_ISDIR( st->st_mode ))
    {
        if (has_parent && !is_dot_entry)
        {
            /* consider mount points to be reparse points (IO_REPARSE_TAG_MOUNT_POINT) */
            if (st->st_dev != parent_dev || st->st_ino == parent_ino)
            {
                *attr |= FILE_ATTRIBUTE_REPARSE_POINT;
                if (reparse_tag) *reparse_tag = IO_REPARSE_TAG_MOUNT_POINT;
            }
        }
        else if ((parent_path = malloc( len + 4 )))
        {
            struct stat parent_st;

            /* consider mount points to be reparse points (IO_REPARSE_TAG_MOUNT_POINT) */
            strcpy( parent_path, path );
            strcat( parent_path, "/.." );
            if (!stat( parent_path, &parent_st )
                    && (st->st_dev != parent_st.st_dev || st->st_ino == parent_st.st_ino))
            {
                *attr |= FILE_ATTRIBUTE_REPARSE_POINT;
                if (reparse_tag) *reparse_tag = IO_REPARSE_TAG_MOUNT_POINT;
            }

            free( parent_path );
        }
    }
    *attr |= get_file_attributes( st );

    if (wine_is_ntfs_dev( st->st_dev ) || !xattr_has_any_path( path ))
    {
        if (is_hidden_file( path ))
            *attr |= FILE_ATTRIBUTE_HIDDEN;
        return ret;
    }

    if (has_xattrs) *has_xattrs = TRUE;

    if (len > 0 && path[len - 1] == '?')
    {
        attr_len = xattr_get_dev( path, st->st_dev, XATTR_REPARSE, buffer, sizeof(buffer) );
        if (attr_len >= 0 && attr_len >= sizeof(ULONG))
        {
            *attr |= FILE_ATTRIBUTE_REPARSE_POINT;
            if (reparse_tag) memcpy( reparse_tag, buffer, sizeof(ULONG) );
        }
    }

    attr_len = xattr_get_dev( path, st->st_dev, SAMBA_XATTR_DOS_ATTRIB, attr_data, sizeof(attr_data)-1 );
    if (attr_len != -1)
    {
        int xattr_bits = parse_samba_dos_attrib_data( attr_data, attr_len );
        if (xattr_bits != -1)
        {
            *attr = (*attr & ~FILE_ATTRIBUTE_ARCHIVE) | xattr_bits;
            if (!*attr) *attr = FILE_ATTRIBUTE_NORMAL;
        }
    }
    else
    {
        if (is_hidden_file( path ))
            *attr |= FILE_ATTRIBUTE_HIDDEN;
        if (errno == ENOTSUP) return ret;
#ifdef ENODATA
        if (errno == ENODATA) return ret;
#endif
#ifdef ENOATTR
        if (errno == ENOATTR) return ret;
#endif
        WARN( "Failed to get extended attribute " SAMBA_XATTR_DOS_ATTRIB " from %s. errno %d (%s)\n",
              debugstr_a(path), errno, strerror( errno ) );
    }
    return ret;
}


/* get the stat info and file attributes for a file (by name) */
static int get_file_info( const char *path, struct stat *st, ULONG *attr, ULONG *reparse_tag )
{
    return get_file_info_ex( path, FALSE, 0, 0, st, attr, reparse_tag, NULL );
}


#if defined(__ANDROID__) && !defined(HAVE_FUTIMENS)
static int futimens( int fd, const struct timespec spec[2] )
{
    return syscall( __NR_utimensat, fd, NULL, spec, 0 );
}
#define HAVE_FUTIMENS
#endif  /* __ANDROID__ */

#ifndef UTIME_OMIT
#define UTIME_OMIT ((1 << 30) - 2)
#endif

static BOOL set_file_times_precise( int fd, const LARGE_INTEGER *mtime,
                                    const LARGE_INTEGER *atime, NTSTATUS *status )
{
#ifdef HAVE_FUTIMENS
    struct timespec tv[2];

    tv[0].tv_sec = tv[1].tv_sec = 0;
    tv[0].tv_nsec = tv[1].tv_nsec = UTIME_OMIT;
    if (atime->QuadPart)
    {
        tv[0].tv_sec = atime->QuadPart / 10000000 - SECS_1601_TO_1970;
        tv[0].tv_nsec = (atime->QuadPart % 10000000) * 100;
    }
    if (mtime->QuadPart)
    {
        tv[1].tv_sec = mtime->QuadPart / 10000000 - SECS_1601_TO_1970;
        tv[1].tv_nsec = (mtime->QuadPart % 10000000) * 100;
    }
#ifdef __APPLE__
    if (!&futimens) return FALSE;
#endif
    if (futimens( fd, tv ) == -1)
    {
        if ((errno == EPERM || errno == EOPNOTSUPP) && wine_needs_win_names_fd( fd ))
        {
            WARN( "ignoring futimens error %d (%s) on Windows filesystem\n", errno, strerror( errno ) );
            *status = STATUS_SUCCESS;
        }
        else
            *status = errno_to_status( errno );
    }
    else *status = STATUS_SUCCESS;
    return TRUE;
#else
    return FALSE;
#endif
}


static NTSTATUS set_file_times( int fd, const LARGE_INTEGER *mtime, const LARGE_INTEGER *atime )
{
    NTSTATUS status = STATUS_SUCCESS;
#if defined(HAVE_FUTIMES) || defined(HAVE_FUTIMESAT)
    struct timeval tv[2];
    struct stat st;
#endif

    if (set_file_times_precise( fd, mtime, atime, &status ))
        return status;

#if defined(HAVE_FUTIMES) || defined(HAVE_FUTIMESAT)
    if (!atime->QuadPart || !mtime->QuadPart)
    {

        tv[0].tv_sec = tv[0].tv_usec = 0;
        tv[1].tv_sec = tv[1].tv_usec = 0;
        if (!fstat( fd, &st ))
        {
            tv[0].tv_sec = st.st_atime;
            tv[1].tv_sec = st.st_mtime;
#ifdef HAVE_STRUCT_STAT_ST_ATIM
            tv[0].tv_usec = st.st_atim.tv_nsec / 1000;
#elif defined(HAVE_STRUCT_STAT_ST_ATIMESPEC)
            tv[0].tv_usec = st.st_atimespec.tv_nsec / 1000;
#endif
#ifdef HAVE_STRUCT_STAT_ST_MTIM
            tv[1].tv_usec = st.st_mtim.tv_nsec / 1000;
#elif defined(HAVE_STRUCT_STAT_ST_MTIMESPEC)
            tv[1].tv_usec = st.st_mtimespec.tv_nsec / 1000;
#endif
        }
    }
    if (atime->QuadPart)
    {
        tv[0].tv_sec = atime->QuadPart / 10000000 - SECS_1601_TO_1970;
        tv[0].tv_usec = (atime->QuadPart % 10000000) / 10;
    }
    if (mtime->QuadPart)
    {
        tv[1].tv_sec = mtime->QuadPart / 10000000 - SECS_1601_TO_1970;
        tv[1].tv_usec = (mtime->QuadPart % 10000000) / 10;
    }
#ifdef HAVE_FUTIMES
    if (futimes( fd, tv ) == -1) status = errno_to_status( errno );
#elif defined(HAVE_FUTIMESAT)
    if (futimesat( fd, NULL, tv ) == -1) status = errno_to_status( errno );
#endif

#else  /* HAVE_FUTIMES || HAVE_FUTIMESAT */
    FIXME( "setting file times not supported\n" );
    status = STATUS_NOT_IMPLEMENTED;
#endif
    return status;
}


static inline void get_file_times( const struct stat *st, LARGE_INTEGER *mtime, LARGE_INTEGER *ctime,
                                   LARGE_INTEGER *atime, LARGE_INTEGER *creation )
{
    mtime->QuadPart = ticks_from_time_t( st->st_mtime );
    ctime->QuadPart = ticks_from_time_t( st->st_ctime );
    atime->QuadPart = ticks_from_time_t( st->st_atime );
#ifdef HAVE_STRUCT_STAT_ST_MTIM
    mtime->QuadPart += st->st_mtim.tv_nsec / 100;
#elif defined(HAVE_STRUCT_STAT_ST_MTIMESPEC)
    mtime->QuadPart += st->st_mtimespec.tv_nsec / 100;
#endif
#ifdef HAVE_STRUCT_STAT_ST_CTIM
    ctime->QuadPart += st->st_ctim.tv_nsec / 100;
#elif defined(HAVE_STRUCT_STAT_ST_CTIMESPEC)
    ctime->QuadPart += st->st_ctimespec.tv_nsec / 100;
#endif
#ifdef HAVE_STRUCT_STAT_ST_ATIM
    atime->QuadPart += st->st_atim.tv_nsec / 100;
#elif defined(HAVE_STRUCT_STAT_ST_ATIMESPEC)
    atime->QuadPart += st->st_atimespec.tv_nsec / 100;
#endif
#ifdef HAVE_STRUCT_STAT_ST_BIRTHTIME
    creation->QuadPart = ticks_from_time_t( st->st_birthtime );
#ifdef HAVE_STRUCT_STAT_ST_BIRTHTIM
    creation->QuadPart += st->st_birthtim.tv_nsec / 100;
#elif defined(HAVE_STRUCT_STAT_ST_BIRTHTIMESPEC)
    creation->QuadPart += st->st_birthtimespec.tv_nsec / 100;
#endif
#elif defined(HAVE_STRUCT_STAT___ST_BIRTHTIME)
    creation->QuadPart = ticks_from_time_t( st->__st_birthtime );
#ifdef HAVE_STRUCT_STAT___ST_BIRTHTIM
    creation->QuadPart += st->__st_birthtim.tv_nsec / 100;
#endif
#else
    *creation = *mtime;
#endif
}


/* fill in the file information that depends on the stat and attribute info */
static NTSTATUS fill_file_info( const struct stat *st, ULONG attr, void *ptr,
                                FILE_INFORMATION_CLASS class )
{
    switch (class)
    {
    case FileBasicInformation:
        {
            FILE_BASIC_INFORMATION *info = ptr;

            get_file_times( st, &info->LastWriteTime, &info->ChangeTime,
                            &info->LastAccessTime, &info->CreationTime );
            info->FileAttributes = attr;
        }
        break;
    case FileStandardInformation:
        {
            FILE_STANDARD_INFORMATION *info = ptr;

            if ((info->Directory = S_ISDIR(st->st_mode)))
            {
                info->AllocationSize.QuadPart = 0;
                info->EndOfFile.QuadPart      = 0;
                info->NumberOfLinks           = 1;
            }
            else
            {
                info->AllocationSize.QuadPart = (!st->st_size && (attr & FILE_ATTRIBUTE_REPARSE_POINT))
                    ? 0 : (ULONGLONG)st->st_blocks * 512;
                info->EndOfFile.QuadPart      = st->st_size;
                info->NumberOfLinks           = st->st_nlink;
            }
        }
        break;
    case FileInternalInformation:
        {
            FILE_INTERNAL_INFORMATION *info = ptr;
            info->IndexNumber.QuadPart = st->st_ino;
        }
        break;
    case FileEndOfFileInformation:
        {
            FILE_END_OF_FILE_INFORMATION *info = ptr;
            info->EndOfFile.QuadPart = S_ISDIR(st->st_mode) ? 0 : st->st_size;
        }
        break;
    case FileAllInformation:
        {
            FILE_ALL_INFORMATION *info = ptr;
            fill_file_info( st, attr, &info->BasicInformation, FileBasicInformation );
            fill_file_info( st, attr, &info->StandardInformation, FileStandardInformation );
            fill_file_info( st, attr, &info->InternalInformation, FileInternalInformation );
        }
        break;
    case FileNetworkOpenInformation:
        {
            FILE_NETWORK_OPEN_INFORMATION *info = ptr;
            get_file_times( st, &info->LastWriteTime, &info->ChangeTime,
                            &info->LastAccessTime, &info->CreationTime );
            info->FileAttributes = attr;
            if (S_ISDIR(st->st_mode))
            {
                info->AllocationSize.QuadPart = 0;
                info->EndOfFile.QuadPart      = 0;
            }
            else
            {
                info->AllocationSize.QuadPart = (!st->st_size && (attr & FILE_ATTRIBUTE_REPARSE_POINT))
                    ? 0 : (ULONGLONG)st->st_blocks * 512;
                info->EndOfFile.QuadPart      = st->st_size;
            }
        }
        break;
    /* all directory structures start with the FileDirectoryInformation layout */
    case FileBothDirectoryInformation:
    case FileFullDirectoryInformation:
    case FileDirectoryInformation:
        {
            FILE_DIRECTORY_INFORMATION *info = ptr;

            get_file_times( st, &info->LastWriteTime, &info->ChangeTime,
                            &info->LastAccessTime, &info->CreationTime );
            if (S_ISDIR(st->st_mode))
            {
                info->AllocationSize.QuadPart = 0;
                info->EndOfFile.QuadPart      = 0;
            }
            else
            {
                info->AllocationSize.QuadPart = (!st->st_size && (attr & FILE_ATTRIBUTE_REPARSE_POINT))
                    ? 0 : (ULONGLONG)st->st_blocks * 512;
                info->EndOfFile.QuadPart      = st->st_size;
            }
            info->FileAttributes = attr;
        }
        break;
    case FileIdFullDirectoryInformation:
        {
            FILE_ID_FULL_DIRECTORY_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileIdBothDirectoryInformation:
        {
            FILE_ID_BOTH_DIRECTORY_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileIdExtdDirectoryInformation:
        {
            FILE_ID_EXTD_DIR_INFORMATION *info = ptr;
            memset( &info->FileId, 0, sizeof(info->FileId) );
            *(ULONGLONG *)&info->FileId = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileIdExtdBothDirectoryInformation:
        {
            FILE_ID_EXTD_BOTH_DIRECTORY_INFORMATION *info = ptr;
            memset( &info->FileId, 0, sizeof(info->FileId) );
            *(ULONGLONG *)&info->FileId = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileId64ExtdDirectoryInformation:
        {
            FILE_ID_64_EXTD_DIR_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileId64ExtdBothDirectoryInformation:
        {
            FILE_ID_64_EXTD_BOTH_DIR_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileIdAllExtdDirectoryInformation:
        {
            FILE_ID_ALL_EXTD_DIR_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            memset( &info->FileId128, 0, sizeof(info->FileId128) );
            *(ULONGLONG *)&info->FileId128 = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileIdAllExtdBothDirectoryInformation:
        {
            FILE_ID_ALL_EXTD_BOTH_DIR_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            memset( &info->FileId128, 0, sizeof(info->FileId128) );
            *(ULONGLONG *)&info->FileId128 = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;
    case FileIdGlobalTxDirectoryInformation:
        {
            FILE_ID_GLOBAL_TX_DIR_INFORMATION *info = ptr;
            info->FileId.QuadPart = st->st_ino;
            fill_file_info( st, attr, info, FileDirectoryInformation );
        }
        break;

    default:
        return STATUS_INVALID_INFO_CLASS;
    }
    return STATUS_SUCCESS;
}


static unsigned int server_get_unix_name( HANDLE handle, char **unix_name )
{
    data_size_t size = 1024;
    unsigned int ret;
    char *name;

    for (;;)
    {
        if (!(name = malloc( size + 1 ))) return STATUS_NO_MEMORY;

        SERVER_START_REQ( get_handle_unix_name )
        {
            req->handle = wine_server_obj_handle( handle );
            wine_server_set_reply( req, name, size );
            ret = wine_server_call( req );
            size = reply->name_len;
        }
        SERVER_END_REQ;

        if (!ret)
        {
            name[size] = 0;
            *unix_name = name;
            break;
        }
        free( name );
        if (ret != STATUS_BUFFER_OVERFLOW) break;
    }
    return ret;
}

static NTSTATUS server_get_name_info( HANDLE handle, FILE_NAME_INFORMATION *info, LONG *name_len )
{
    data_size_t size = 1024;
    NTSTATUS status;
    OBJECT_NAME_INFORMATION *name;

    for (;;)
    {
        if (!(name = malloc( size ))) return STATUS_NO_MEMORY;
        if (!(status = NtQueryObject( handle, ObjectNameInformation, name, size, &size )))
        {
            const WCHAR *ptr = name->Name.Buffer;
            const WCHAR *end = ptr + name->Name.Length / sizeof(WCHAR);

            /* Skip the volume mount point (if any). */
            while (ptr != end && *ptr == '\\') ++ptr;
            while (ptr != end && *ptr != '\\') ++ptr;
            while (ptr != end && *ptr == '\\') ++ptr;
            while (ptr != end && *ptr != '\\') ++ptr;

            info->FileNameLength = (end - ptr) * sizeof(WCHAR);
            if (*name_len < info->FileNameLength) status = STATUS_BUFFER_OVERFLOW;
            else *name_len = info->FileNameLength;
            if (info->FileNameLength) memcpy( info->FileName, ptr, *name_len );
            free( name );
        }
        else
        {
            free( name );
            if (status == STATUS_INFO_LENGTH_MISMATCH || status == STATUS_BUFFER_OVERFLOW) continue;
        }
        return status;
    }
}


#ifdef __APPLE__
static LONGLONG get_free_bytes_for_important_data(int fd)
{
    CFURLRef url = NULL;
    CFNumberRef num = NULL;
    char *path = NULL;
    LONGLONG space = -1;

    if (!(path = malloc( MAXPATHLEN ))) goto done;
    if (fcntl( fd, F_GETPATH, path ) == -1) goto done;
    if (!(url = CFURLCreateFromFileSystemRepresentation( NULL, (UInt8 *)path, strlen(path), false ))) goto done;
    if (!CFURLCopyResourcePropertyForKey( url, kCFURLVolumeAvailableCapacityForImportantUsageKey, &num, NULL )) goto done;
    CFNumberGetValue( num, kCFNumberLongLongType, &space );
    if (space == 0)
    {
        /* It's unlikely that a writeable disk has exactly 0 free bytes. This
         * probably means the disk is read-only, or is not APFS. Fall back to
         * statfs. */
        space = -1;
    }

done:
    free( path );
    if (url) CFRelease( url );
    if (num) CFRelease( num );
    return space;
}
#endif

static NTSTATUS get_full_size_info(int fd, FILE_FS_FULL_SIZE_INFORMATION *info) {
    struct stat st;
    ULONGLONG bsize;

#if !defined(linux) || !defined(HAVE_FSTATFS)
    struct statvfs stfs;
#else
    struct statfs stfs;
#endif

#ifdef __APPLE__
    LONGLONG important_free_bytes;
#endif

    if (fstat( fd, &st ) < 0) return errno_to_status( errno );
    if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode)) return STATUS_INVALID_DEVICE_REQUEST;

    /* Linux's fstatvfs is buggy */
#if !defined(linux) || !defined(HAVE_FSTATFS)
    if (fstatvfs( fd, &stfs ) < 0) return errno_to_status( errno );
    bsize = stfs.f_frsize;
#else
    if (fstatfs( fd, &stfs ) < 0) return errno_to_status( errno );
    bsize = stfs.f_bsize;
#endif

#ifdef __APPLE__
    important_free_bytes = get_free_bytes_for_important_data( fd );
    if (important_free_bytes != -1) stfs.f_bavail = stfs.f_bfree = important_free_bytes / bsize;
#endif

    if (bsize == 2048)  /* assume CD-ROM */
    {
        info->BytesPerSector = 2048;
        info->SectorsPerAllocationUnit = 1;
    }
    else
    {
        info->BytesPerSector = 512;
        info->SectorsPerAllocationUnit = 8;
    }
    info->TotalAllocationUnits.QuadPart = bsize * stfs.f_blocks / (info->BytesPerSector * info->SectorsPerAllocationUnit);
    info->CallerAvailableAllocationUnits.QuadPart = bsize * stfs.f_bavail / (info->BytesPerSector * info->SectorsPerAllocationUnit);
    info->ActualAvailableAllocationUnits.QuadPart = bsize * stfs.f_bfree / (info->BytesPerSector * info->SectorsPerAllocationUnit);
    return STATUS_SUCCESS;
}

static NTSTATUS get_full_size_info_ex(int fd, FILE_FS_FULL_SIZE_INFORMATION_EX *info)
{
    FILE_FS_FULL_SIZE_INFORMATION full_info;
    NTSTATUS status;

    if ((status = get_full_size_info(fd, &full_info)) != STATUS_SUCCESS)
        return status;

    info->ActualTotalAllocationUnits = full_info.TotalAllocationUnits.QuadPart;
    info->ActualAvailableAllocationUnits = full_info.ActualAvailableAllocationUnits.QuadPart;
    info->ActualPoolUnavailableAllocationUnits = 0;
    info->CallerAvailableAllocationUnits = full_info.CallerAvailableAllocationUnits.QuadPart;
    info->CallerPoolUnavailableAllocationUnits = 0;
    info->UsedAllocationUnits = info->ActualTotalAllocationUnits - info->ActualAvailableAllocationUnits;
    info->CallerTotalAllocationUnits = info->CallerAvailableAllocationUnits + info->UsedAllocationUnits;
    info->TotalReservedAllocationUnits = 0;
    info->VolumeStorageReserveAllocationUnits = 0;
    info->AvailableCommittedAllocationUnits = 0;
    info->PoolAvailableAllocationUnits = 0;
    info->SectorsPerAllocationUnit = full_info.SectorsPerAllocationUnit;
    info->BytesPerSector = full_info.BytesPerSector;

    return STATUS_SUCCESS;
}


static NTSTATUS server_get_file_info( HANDLE handle, IO_STATUS_BLOCK *io, void *buffer,
                                      ULONG length, FILE_INFORMATION_CLASS info_class )
{
    unsigned int status;
    data_size_t reply_len;

    SERVER_START_REQ( get_file_info )
    {
        req->handle = wine_server_obj_handle( handle );
        req->info_class = info_class;
        wine_server_set_reply( req, buffer, length );
        status = wine_server_call( req );
        reply_len = wine_server_reply_size( reply );
    }
    SERVER_END_REQ;
    if (status == STATUS_SUCCESS || status == STATUS_BUFFER_OVERFLOW)
    {
        io->Status = status;
        io->Information = reply_len;
    }
    else if (status == STATUS_NOT_IMPLEMENTED)
        FIXME( "Unsupported info class %x\n", info_class );
    return status;
}

static NTSTATUS server_get_fd_info( HANDLE handle, ACCESS_MASK *access, ULONG *options, BOOLEAN *delete_pending )
{
    unsigned int status;

    if (!options && !delete_pending &&
        !server_get_cached_fd_info( handle, access, NULL, NULL ))
        return STATUS_SUCCESS;

    SERVER_START_REQ( get_fd_info )
    {
        req->handle = wine_server_obj_handle( handle );
        status = wine_server_call( req );
        if (!status)
        {
            if (access) *access = reply->access;
            if (options) *options = reply->options;
            if (delete_pending) *delete_pending = reply->delete_pending != 0;
        }
    }
    SERVER_END_REQ;
    return status;
}


static unsigned int server_open_file_object( HANDLE *ret_handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                             ULONG sharing, ULONG options );


/* retrieve device/inode number for all the drives */
static unsigned int get_drives_info( struct file_identity info[MAX_DOS_DRIVES] )
{
    static pthread_mutex_t cache_mutex = PTHREAD_MUTEX_INITIALIZER;
    static struct file_identity cache[MAX_DOS_DRIVES];
    static time_t last_update;
    static unsigned int nb_drives;
    unsigned int ret;
    time_t now = time(NULL);

    mutex_lock( &cache_mutex );
    if (now != last_update)
    {
        char *dosdev_dir;
        char dev[3], resolved[PATH_MAX];
        struct stat st;
        unsigned int i;

        if (asprintf( &dosdev_dir, "%s/dosdevices", config_dir ) != -1)
        {
            dev[1] = ':';
            dev[2] = 0;

            for (i = nb_drives = 0; i < MAX_DOS_DRIVES; i++)
            {
                dev[0] = 'a' + i;
                if (wine_resolve_dosdev_path( dosdev_dir, dev, resolved, sizeof(resolved) ) > 0 &&
                    !stat( resolved, &st ))
                {
                    cache[i].dev = st.st_dev;
                    cache[i].ino = st.st_ino;
                    nb_drives++;
                }
                else
                {
                    cache[i].dev = 0;
                    cache[i].ino = 0;
                }
            }
            free( dosdev_dir );
        }
        last_update = now;
    }
    memcpy( info, cache, sizeof(cache) );
    ret = nb_drives;
    mutex_unlock( &cache_mutex );
    return ret;
}


/* Find a DOS device which can act as the root of "path".
 * Similar to find_drive_root(), but returns -1 instead of crossing volumes. */
static int find_dos_device( const char *path )
{
    int len = strlen(path);
    int drive;
    char stack_buf[PATH_MAX];
    char *buffer;
    struct stat st;
    struct file_identity info[MAX_DOS_DRIVES];
    dev_t dev_id;
    BOOL dev_found = FALSE;

    if (!get_drives_info( info )) return -1;

    if (stat( path, &st ) < 0) return -1;
    dev_id = st.st_dev;

    for (drive = 0; drive < MAX_DOS_DRIVES; drive++)
    {
        if (info[drive].dev == dev_id)
        {
            dev_found = TRUE;
            break;
        }
    }
    if (!dev_found) return -1;

    /* strip off trailing slashes */
    while (len > 1 && path[len - 1] == '/') len--;

    /* make a copy of the path */
    if ((size_t)len < sizeof(stack_buf)) buffer = stack_buf;
    else if (!(buffer = malloc( len + 1 ))) return -1;
    memcpy( buffer, path, len );
    buffer[len] = 0;

    for (;;)
    {
        if (!stat( buffer, &st ) && S_ISDIR( st.st_mode ))
        {
            if (st.st_dev != dev_id) break;

            for (drive = 0; drive < MAX_DOS_DRIVES; drive++)
            {
                if ((info[drive].dev == st.st_dev) && (info[drive].ino == st.st_ino))
                {
                    TRACE( "%s -> drive %c:, root=%s, name=%s\n",
                           debugstr_a(path), 'A' + drive, debugstr_a(buffer), debugstr_a(path + len));
                    if (buffer != stack_buf) free( buffer );
                    return drive;
                }
            }
        }
        if (len <= 1) break;  /* reached root */
        while (len > 1 && path[len - 1] != '/') len--;
        while (len > 1 && path[len - 1] == '/') len--;
        buffer[len] = 0;
    }
    if (buffer != stack_buf) free( buffer );
    return -1;
}


#define MOUNTMGR_CACHE_BUF_SIZE 1024
#define MOUNTMGR_DEV_CACHE_SLOTS 8

struct mountmgr_cache_entry
{
    BOOL valid;
    time_t timestamp;
    dev_t unix_dev;
    char data[MOUNTMGR_CACHE_BUF_SIZE];
};

static pthread_mutex_t mountmgr_cache_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct mountmgr_cache_entry mountmgr_letter_cache[MAX_DOS_DRIVES];
static struct mountmgr_cache_entry mountmgr_dev_cache[MOUNTMGR_DEV_CACHE_SLOTS];
static unsigned int mountmgr_dev_cache_next;
static dev_t mountmgr_dosdev_dev;
static ino_t mountmgr_dosdev_ino;
static time_t mountmgr_dosdev_msec;
static long mountmgr_dosdev_mnsec;
static time_t mountmgr_dosdev_csec;
static long mountmgr_dosdev_cnsec;
static BOOL mountmgr_dosdev_valid;

static void copy_mountmgr_drive_info( struct mountmgr_unix_drive *dst, ULONG dst_size, const char *src )
{
    memcpy( dst, src, dst_size );
    if (dst_size < sizeof(*dst)) return;

    if (dst->label_offset)
    {
        ULONG off = dst->label_offset;
        BOOL ok = FALSE;
        if (off >= sizeof(*dst) && off + sizeof(WCHAR) <= dst_size && !(off & (sizeof(WCHAR) - 1)))
        {
            const WCHAR *p = (const WCHAR *)((const char *)dst + off);
            ULONG max_chars = (dst_size - off) / sizeof(WCHAR);
            ULONG i;
            for (i = 0; i < max_chars; i++)
            {
                if (!p[i]) { ok = TRUE; break; }
            }
        }
        if (!ok) dst->label_offset = 0;
    }
    if (dst->mount_point_offset)
    {
        ULONG off = dst->mount_point_offset;
        if (off < sizeof(*dst) || off >= dst_size ||
            !memchr( (const char *)dst + off, 0, dst_size - off ))
            dst->mount_point_offset = 0;
    }
    if (dst->device_offset)
    {
        ULONG off = dst->device_offset;
        if (off < sizeof(*dst) || off >= dst_size ||
            !memchr( (const char *)dst + off, 0, dst_size - off ))
            dst->device_offset = 0;
    }
}

static void mountmgr_fs_cache_clear_locked(void)
{
    unsigned int i;
    for (i = 0; i < MAX_DOS_DRIVES; i++) mountmgr_letter_cache[i].valid = FALSE;
    for (i = 0; i < MOUNTMGR_DEV_CACHE_SLOTS; i++) mountmgr_dev_cache[i].valid = FALSE;
    mountmgr_dev_cache_next = 0;
}

static void fs_caches_ensure_fork_safe(void);

static void mountmgr_fs_cache_invalidate(void)
{
    fs_caches_ensure_fork_safe();
    mutex_lock( &mountmgr_cache_mutex );
    mountmgr_fs_cache_clear_locked();
    mountmgr_dosdev_valid = FALSE;
    mutex_unlock( &mountmgr_cache_mutex );
}

static void mountmgr_fs_cache_validate_dosdev_locked(void)
{
    char dosdev_dir[PATH_MAX];
    struct stat st;
    time_t msec, csec;
    long mnsec, cnsec;

    if (snprintf( dosdev_dir, sizeof(dosdev_dir), "%s/dosdevices", config_dir ) >= (int)sizeof(dosdev_dir) ||
        stat( dosdev_dir, &st ) != 0)
    {
        mountmgr_fs_cache_clear_locked();
        mountmgr_dosdev_valid = FALSE;
        return;
    }

    stat_get_mtim( &st, &msec, &mnsec );
    stat_get_ctim( &st, &csec, &cnsec );
    if (!mountmgr_dosdev_valid ||
        st.st_dev != mountmgr_dosdev_dev || st.st_ino != mountmgr_dosdev_ino ||
        msec != mountmgr_dosdev_msec || mnsec != mountmgr_dosdev_mnsec ||
        csec != mountmgr_dosdev_csec || cnsec != mountmgr_dosdev_cnsec)
    {
        mountmgr_fs_cache_clear_locked();
        mountmgr_dosdev_dev = st.st_dev;
        mountmgr_dosdev_ino = st.st_ino;
        mountmgr_dosdev_msec = msec;
        mountmgr_dosdev_mnsec = mnsec;
        mountmgr_dosdev_csec = csec;
        mountmgr_dosdev_cnsec = cnsec;
        mountmgr_dosdev_valid = TRUE;
    }
}

static NTSTATUS get_mountmgr_fs_info( HANDLE handle, int fd, struct mountmgr_unix_drive *drive, ULONG size )
{
    OBJECT_ATTRIBUTES attr;
    UNICODE_STRING string;
    char *unix_name;
    HANDLE mountmgr;
    unsigned int status;
    int letter = -1;
    dev_t unix_dev = 0;
    char full_buf[MOUNTMGR_CACHE_BUF_SIZE];
    struct mountmgr_unix_drive *req_drive;
    ULONG req_size;
    time_t now;

    if (!server_get_unix_name( handle, &unix_name ))
    {
        letter = find_dos_device( unix_name );
        free( unix_name );
    }
    if (letter == -1)
    {
        struct stat st;

        if (!fstat( fd, &st ))
            unix_dev = st.st_rdev ? st.st_rdev : st.st_dev;
    }

    if (size <= MOUNTMGR_CACHE_BUF_SIZE)
    {
        BOOL hit = FALSE;
        unsigned int i;

        now = time( NULL );
        fs_caches_ensure_fork_safe();
        mutex_lock( &mountmgr_cache_mutex );
        mountmgr_fs_cache_validate_dosdev_locked();
        if (letter >= 0 && letter < MAX_DOS_DRIVES)
        {
            if (mountmgr_letter_cache[letter].valid && mountmgr_letter_cache[letter].timestamp == now)
            {
                copy_mountmgr_drive_info( drive, size, mountmgr_letter_cache[letter].data );
                hit = TRUE;
            }
        }
        else if (unix_dev)
        {
            for (i = 0; i < MOUNTMGR_DEV_CACHE_SLOTS; i++)
            {
                if (mountmgr_dev_cache[i].valid && mountmgr_dev_cache[i].timestamp == now &&
                    mountmgr_dev_cache[i].unix_dev == unix_dev)
                {
                    copy_mountmgr_drive_info( drive, size, mountmgr_dev_cache[i].data );
                    hit = TRUE;
                    break;
                }
            }
        }
        mutex_unlock( &mountmgr_cache_mutex );
        if (hit) return STATUS_SUCCESS;
    }

    if (size <= MOUNTMGR_CACHE_BUF_SIZE)
    {
        memset( full_buf, 0, sizeof(full_buf) );
        req_drive = (struct mountmgr_unix_drive *)full_buf;
        req_size = sizeof(full_buf);
    }
    else
    {
        memset( drive, 0, sizeof(*drive) );
        req_drive = drive;
        req_size = size;
    }

    if (letter == -1)
        req_drive->unix_dev = unix_dev;
    else
        req_drive->letter = 'a' + letter;

    init_unicode_string( &string, MOUNTMGR_DEVICE_NAME );
    InitializeObjectAttributes( &attr, &string, 0, NULL, NULL );
    status = server_open_file_object( &mountmgr, GENERIC_READ | SYNCHRONIZE, &attr,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_SYNCHRONOUS_IO_NONALERT );
    if (status) return status;

    status = sync_ioctl( mountmgr, IOCTL_MOUNTMGR_QUERY_UNIX_DRIVE, req_drive, sizeof(*req_drive), req_drive, req_size );
    NtClose( mountmgr );
    if (status == STATUS_BUFFER_OVERFLOW) status = STATUS_SUCCESS;
    else if (status) WARN("failed to retrieve filesystem type from mountmgr, status %#x\n", status);

    if (!status && size <= MOUNTMGR_CACHE_BUF_SIZE)
    {
        unsigned int i;

        copy_mountmgr_drive_info( drive, size, full_buf );
        now = time( NULL );
        mutex_lock( &mountmgr_cache_mutex );
        if (letter >= 0 && letter < MAX_DOS_DRIVES)
        {
            memcpy( mountmgr_letter_cache[letter].data, full_buf, sizeof(full_buf) );
            mountmgr_letter_cache[letter].timestamp = now;
            mountmgr_letter_cache[letter].valid = TRUE;
        }
        else if (unix_dev)
        {
            unsigned int slot = mountmgr_dev_cache_next % MOUNTMGR_DEV_CACHE_SLOTS;
            for (i = 0; i < MOUNTMGR_DEV_CACHE_SLOTS; i++)
            {
                if (mountmgr_dev_cache[i].valid && mountmgr_dev_cache[i].unix_dev == unix_dev)
                {
                    slot = i;
                    break;
                }
            }
            if (slot == (mountmgr_dev_cache_next % MOUNTMGR_DEV_CACHE_SLOTS))
                mountmgr_dev_cache_next++;
            mountmgr_dev_cache[slot].unix_dev = unix_dev;
            memcpy( mountmgr_dev_cache[slot].data, full_buf, sizeof(full_buf) );
            mountmgr_dev_cache[slot].timestamp = now;
            mountmgr_dev_cache[slot].valid = TRUE;
        }
        mutex_unlock( &mountmgr_cache_mutex );
    }
    return status;
}


static NTSTATUS validate_ea_buffer( const void *buffer, ULONG length, ULONG *error_offset )
{
    size_t pos = 0, ulen = length;

    if (error_offset) *error_offset = 0;
    if (!buffer || !ulen) return STATUS_EA_LIST_INCONSISTENT;

    while (pos < ulen)
    {
        const FILE_FULL_EA_INFORMATION *ea;
        size_t entry_size;
        unsigned int i;

        if (ulen - pos < offsetof( FILE_FULL_EA_INFORMATION, EaName ))
        {
            if (error_offset) *error_offset = (ULONG)pos;
            return STATUS_EA_LIST_INCONSISTENT;
        }
        ea = (const FILE_FULL_EA_INFORMATION *)((const char *)buffer + pos);
        if (!ea->EaNameLength)
        {
            if (error_offset) *error_offset = (ULONG)pos;
            return STATUS_EA_LIST_INCONSISTENT;
        }
        entry_size = offsetof( FILE_FULL_EA_INFORMATION, EaName ) +
                     (size_t)ea->EaNameLength + 1 + (size_t)ea->EaValueLength;
        if (entry_size > ulen - pos || ea->EaName[ea->EaNameLength] != '\0')
        {
            if (error_offset) *error_offset = (ULONG)pos;
            return STATUS_EA_LIST_INCONSISTENT;
        }
        for (i = 0; i < ea->EaNameLength; i++)
        {
            unsigned char c = (unsigned char)ea->EaName[i];
            if (c < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
                c == '"' || c == '<' || c == '>' || c == '|' || c == ',' || c == ';' ||
                c == '=' || c == '+' || c == '[' || c == ']')
            {
                if (error_offset) *error_offset = (ULONG)pos;
                return STATUS_EA_LIST_INCONSISTENT;
            }
        }
        if (!ea->NextEntryOffset) break;
        if ((ea->NextEntryOffset & 3) || ea->NextEntryOffset < entry_size ||
            (size_t)ea->NextEntryOffset >= ulen - pos)
        {
            if (error_offset) *error_offset = (ULONG)pos;
            return STATUS_EA_LIST_INCONSISTENT;
        }
        pos += ea->NextEntryOffset;
    }
    return STATUS_SUCCESS;
}

static ULONG compute_ea_size_from_buf( const char *buf, int len )
{
    ULONG total = 0;
    size_t pos = 0, ulen;

    if (len <= 0) return 0;
    ulen = (size_t)len;

    while (ulen - pos >= offsetof( FILE_FULL_EA_INFORMATION, EaName ))
    {
        const FILE_FULL_EA_INFORMATION *ea = (const FILE_FULL_EA_INFORMATION *)(buf + pos);
        size_t entry_size = offsetof( FILE_FULL_EA_INFORMATION, EaName ) +
                            (size_t)ea->EaNameLength + 1 + (size_t)ea->EaValueLength;
        size_t padded;
        if (entry_size > ulen - pos) break;
        padded = (entry_size + 3) & ~(size_t)3;
        if (padded > UINT_MAX - total) break;
        total += (ULONG)padded;
        if (!ea->NextEntryOffset) break;
        if (ea->NextEntryOffset < entry_size || (size_t)ea->NextEntryOffset > ulen - pos) break;
        pos += ea->NextEntryOffset;
    }
    return total;
}

static ULONG get_ea_size_path_dev( const char *path, dev_t dev )
{
    char buf[4096];
    int len = xattr_get_dev( path, dev, XATTR_EA, buf, sizeof(buf) );
    if (len <= 0) return 0;
    return compute_ea_size_from_buf( buf, len );
}

static ULONG get_ea_size_fd( int fd )
{
    char buf[4096];
    int len;
    if (!xattr_has_any_fd( fd )) return 0;
    len = xattr_fget( fd, XATTR_EA, buf, sizeof(buf) );
    if (len <= 0) return 0;
    return compute_ea_size_from_buf( buf, len );
}

/***********************************************************************
 *           get_dir_data_entry
 *
 * Return a directory entry from the cached data.
 */
static NTSTATUS get_dir_data_entry( struct dir_data *dir_data, void *info_ptr, IO_STATUS_BLOCK *io,
                                    ULONG max_length, FILE_INFORMATION_CLASS class,
                                    union file_directory_info **last_info )
{
    const struct dir_data_names *names = &dir_data->names[dir_data->pos];
    union file_directory_info *info;
    struct stat st;
    ULONG name_len, start, dir_size, attributes = 0, reparse_tag = 0;
    BOOL has_xattrs = FALSE;

    if (class == FileNamesInformation)
    {
        if (lstat( names->unix_name, &st ) == -1 ||
            (S_ISLNK( st.st_mode ) && stat( names->unix_name, &st ) == -1))
        {
            TRACE( "file no longer exists %s\n", debugstr_a(names->unix_name) );
            return STATUS_SUCCESS;
        }
    }
    else if (get_file_info_ex( names->unix_name, TRUE, dir_data->id.dev, dir_data->id.ino,
                               &st, &attributes, &reparse_tag, &has_xattrs ) == -1)
    {
        TRACE( "file no longer exists %s\n", debugstr_a(names->unix_name) );
        return STATUS_SUCCESS;
    }
    if (is_ignored_file( &st ))
    {
        TRACE( "ignoring file %s\n", debugstr_a(names->unix_name) );
        return STATUS_SUCCESS;
    }
    start = dir_info_align( io->Information );
    dir_size = dir_info_size( class, 0 );
    if (start + dir_size > max_length) return STATUS_MORE_ENTRIES;

    max_length -= start + dir_size;
    name_len = wcslen( names->long_name ) * sizeof(WCHAR);
    /* if this is not the first entry, fail; the first entry is always returned (but truncated) */
    if (*last_info && name_len > max_length) return STATUS_MORE_ENTRIES;

    info = (union file_directory_info *)((char *)info_ptr + start);
    info->dir.NextEntryOffset = 0;
    info->dir.FileIndex = 0;  /* NTFS always has 0 here, so let's not bother with it */

    /* all the structures except FileNamesInformation start with a FileDirectoryInformation layout */
    if (class != FileNamesInformation)
    {
        if (st.st_dev != dir_data->id.dev) st.st_ino = 0;  /* ignore inode if on a different device */
        fill_file_info( &st, attributes, info, class );
    }

    switch (class)
    {
    case FileDirectoryInformation:
        info->dir.FileNameLength = name_len;
        break;

    case FileFullDirectoryInformation:
        /* non-Extd classes return the reparse tag in EaSize if there is one */
        info->full.EaSize = reparse_tag ? reparse_tag : (has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0);
        info->full.FileNameLength = name_len;
        break;

    case FileIdFullDirectoryInformation:
        info->id_full.EaSize = reparse_tag ? reparse_tag : (has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0);
        info->id_full.FileNameLength = name_len;
        break;

    case FileBothDirectoryInformation:
        info->both.EaSize = reparse_tag ? reparse_tag : (has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0);
        info->both.ShortNameLength = wcslen( names->short_name ) * sizeof(WCHAR);
        memcpy( info->both.ShortName, names->short_name, info->both.ShortNameLength );
        info->both.FileNameLength = name_len;
        break;

    case FileIdBothDirectoryInformation:
        info->id_both.EaSize = reparse_tag ? reparse_tag : (has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0);
        info->id_both.ShortNameLength = wcslen( names->short_name ) * sizeof(WCHAR);
        memcpy( info->id_both.ShortName, names->short_name, info->id_both.ShortNameLength );
        info->id_both.FileNameLength = name_len;
        break;

    case FileIdExtdDirectoryInformation:
        info->extd_dir.EaSize = has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0;
        info->extd_dir.ReparsePointTag = reparse_tag;
        info->extd_dir.FileNameLength = name_len;
        break;

    case FileIdExtdBothDirectoryInformation:
        /* Extd classes do *not* return the reparse tag in EaSize */
        info->extd_both.EaSize = has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0;
        info->extd_both.ReparsePointTag = reparse_tag;
        info->extd_both.ShortNameLength = wcslen( names->short_name ) * sizeof(WCHAR);
        memcpy( info->extd_both.ShortName, names->short_name, info->extd_both.ShortNameLength );
        info->extd_both.FileNameLength = name_len;
        break;

    case FileId64ExtdDirectoryInformation:
        info->id64_extd.EaSize = has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0;
        info->id64_extd.ReparsePointTag = reparse_tag;
        info->id64_extd.FileNameLength = name_len;
        break;

    case FileId64ExtdBothDirectoryInformation:
        info->id64_extd_both.EaSize = has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0;
        info->id64_extd_both.ReparsePointTag = reparse_tag;
        info->id64_extd_both.ShortNameLength = wcslen( names->short_name ) * sizeof(WCHAR);
        memcpy( info->id64_extd_both.ShortName, names->short_name, info->id64_extd_both.ShortNameLength );
        info->id64_extd_both.FileNameLength = name_len;
        break;

    case FileIdAllExtdDirectoryInformation:
        info->idall_extd.EaSize = has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0;
        info->idall_extd.ReparsePointTag = reparse_tag;
        info->idall_extd.FileNameLength = name_len;
        break;

    case FileIdAllExtdBothDirectoryInformation:
        info->idall_extd_both.EaSize = has_xattrs ? get_ea_size_path_dev( names->unix_name, st.st_dev ) : 0;
        info->idall_extd_both.ReparsePointTag = reparse_tag;
        info->idall_extd_both.ShortNameLength = wcslen( names->short_name ) * sizeof(WCHAR);
        memcpy( info->idall_extd_both.ShortName, names->short_name, info->idall_extd_both.ShortNameLength );
        info->idall_extd_both.FileNameLength = name_len;
        break;

    case FileIdGlobalTxDirectoryInformation:
        info->id_tx.TxInfoFlags = 0;
        memset( &info->id_tx.LockingTransactionId, 0, sizeof(GUID) );
        info->id_tx.FileNameLength = name_len;
        break;

    case FileNamesInformation:
        info->names.FileNameLength = name_len;
        break;

    default:
        assert(0);
        return 0;
    }

    memcpy( (char *)info + dir_size, names->long_name, min( name_len, max_length ) );
    io->Information = start + dir_size + min( name_len, max_length );
    if (*last_info) (*last_info)->next = (char *)info - (char *)*last_info;
    *last_info = info;
    return name_len > max_length ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
}

#ifdef VFAT_IOCTL_READDIR_BOTH

/***********************************************************************
 *           read_directory_vfat
 *
 * Read a directory using the VFAT ioctl; helper for NtQueryDirectoryFile.
 */
static NTSTATUS read_directory_data_vfat( struct dir_data *data, int fd, const UNICODE_STRING *mask )
{
    char *short_name, *long_name;
    KERNEL_DIRENT de[2];
    NTSTATUS status = STATUS_NO_MEMORY;
    off_t old_pos = lseek( fd, 0, SEEK_CUR );

    lseek( fd, 0, SEEK_SET );

    if (ioctl( fd, VFAT_IOCTL_READDIR_BOTH, (long)de ) == -1)
    {
        if (errno != ENOENT)
        {
            status = STATUS_NOT_SUPPORTED;
            goto done;
        }
        de[0].d_reclen = 0;
    }

    if (!append_entry( data, ".", NULL, mask )) goto done;
    if (!append_entry( data, "..", NULL, mask )) goto done;

    while (de[0].d_reclen)
    {
        if (strcmp( de[0].d_name, "." ) && strcmp( de[0].d_name, ".." ))
        {
            if (de[1].d_name[0])
            {
                short_name = de[0].d_name;
                long_name = de[1].d_name;
            }
            else
            {
                long_name = de[0].d_name;
                short_name = NULL;
            }
            if (!append_entry( data, long_name, short_name, mask )) goto done;
        }
        if (ioctl( fd, VFAT_IOCTL_READDIR_BOTH, (long)de ) == -1) break;
    }
    status = STATUS_SUCCESS;
done:
    lseek( fd, old_pos, SEEK_SET );
    return status;
}
#endif /* VFAT_IOCTL_READDIR_BOTH */


#ifdef HAVE_GETATTRLIST
/***********************************************************************
 *           read_directory_getattrlist
 *
 * Read a single file from a directory by determining whether the file
 * identified by mask exists using getattrlist.
 */
static NTSTATUS read_directory_data_getattrlist( struct dir_data *data, const char *unix_name )
{
    struct attrlist attrlist;
#pragma pack(push,4)
    struct
    {
        u_int32_t length;
        struct attrreference name_reference;
        fsobj_type_t type;
        char name[NAME_MAX * 3 + 1];
    } buffer;
#pragma pack(pop)

    memset( &attrlist, 0, sizeof(attrlist) );
    attrlist.bitmapcount = ATTR_BIT_MAP_COUNT;
    attrlist.commonattr = ATTR_CMN_NAME | ATTR_CMN_OBJTYPE;
    if (getattrlist( unix_name, &attrlist, &buffer, sizeof(buffer), FSOPT_NOFOLLOW ) == -1)
        return STATUS_NO_SUCH_FILE;
    /* If unix_name named a symlink, the above may have succeeded even if the symlink is broken.
       Check that with another call without FSOPT_NOFOLLOW.  We don't ask for any attributes. */
    if (buffer.type == VLNK)
    {
        u_int32_t dummy;
        attrlist.commonattr = 0;
        if (getattrlist( unix_name, &attrlist, &dummy, sizeof(dummy), 0 ) == -1)
            return STATUS_NO_SUCH_FILE;
    }

    TRACE( "found %s\n", debugstr_a(buffer.name) );

    if (!append_entry( data, buffer.name, NULL, NULL )) return STATUS_NO_MEMORY;

    return STATUS_SUCCESS;
}
#endif  /* HAVE_GETATTRLIST */


/***********************************************************************
 *           read_directory_stat
 *
 * Read a single file from a directory by determining whether the file
 * identified by mask exists using stat.
 */
static NTSTATUS read_directory_data_stat( struct dir_data *data, const char *unix_name )
{
    struct stat st;

    /* if the file system is not case sensitive we can't find the actual name through stat() */
    if (!get_dir_case_sensitivity( AT_FDCWD, "." )) return STATUS_NO_SUCH_FILE;
    if (stat( unix_name, &st ) == -1) return STATUS_NO_SUCH_FILE;

    TRACE( "found %s\n", debugstr_a(unix_name) );

    if (!append_entry( data, unix_name, NULL, NULL )) return STATUS_NO_MEMORY;

    return STATUS_SUCCESS;
}


/***********************************************************************
 *           read_directory_readdir
 *
 * Read a directory using the POSIX readdir interface; helper for NtQueryDirectoryFile.
 */
static NTSTATUS read_directory_data_readdir( struct dir_data *data, const UNICODE_STRING *mask )
{
    struct dirent *de;
    NTSTATUS status = STATUS_NO_MEMORY;
    DIR *dir = opendir( "." );

    if (!dir) return STATUS_NO_SUCH_FILE;

    if (!append_entry( data, ".", NULL, mask )) goto done;
    if (!append_entry( data, "..", NULL, mask )) goto done;
    while ((de = readdir( dir )))
    {
        if (!strcmp( de->d_name, "." ) || !strcmp( de->d_name, ".." )) continue;
        if (!append_entry( data, de->d_name, NULL, mask )) goto done;
    }
    status = STATUS_SUCCESS;

done:
    closedir( dir );
    return status;
}


/***********************************************************************
 *           read_directory_data
 *
 * Read the full contents of a directory, using one of the above helper functions.
 */
static NTSTATUS read_directory_data( struct dir_data *data, int fd, const UNICODE_STRING *mask )
{
    NTSTATUS status;

#ifdef VFAT_IOCTL_READDIR_BOTH
    if (!(status = read_directory_data_vfat( data, fd, mask ))) return status;
#endif

    if (!has_wildcard( mask ))
    {
        /* convert the mask to a Unix name and check for it */
        char unix_name[MAX_DIR_ENTRY_LEN * 3 + 1];
        int ret = ntdll_wcstoumbs( mask->Buffer, mask->Length / sizeof(WCHAR),
                                   unix_name, sizeof(unix_name) - 1, TRUE );
        if (ret > 0)
        {
            unix_name[ret] = 0;
#ifdef HAVE_GETATTRLIST
            if (!(status = read_directory_data_getattrlist( data, unix_name ))) return status;
#endif
            if (!(status = read_directory_data_stat( data, unix_name ))) return status;
        }
    }

    return read_directory_data_readdir( data, mask );
}


/* compare file names for directory sorting */
static int name_compare( const void *a, const void *b )
{
    const struct dir_data_names *file_a = (const struct dir_data_names *)a;
    const struct dir_data_names *file_b = (const struct dir_data_names *)b;
    int ret = wcsicmp( file_a->long_name, file_b->long_name );
    if (!ret) ret = wcscmp( file_a->long_name, file_b->long_name );
    return ret;
}


/***********************************************************************
 *           init_cached_dir_data
 *
 * Initialize the cached directory contents.
 */
static NTSTATUS init_cached_dir_data( struct dir_data **data_ret, int fd, const UNICODE_STRING *mask )
{
    struct dir_data *data;
    struct stat st;
    NTSTATUS status;
    unsigned int i;

    if (!(data = calloc( 1, sizeof(*data) ))) return STATUS_NO_MEMORY;

    if ((status = read_directory_data( data, fd, mask )))
    {
        free_dir_data( data );
        return status;
    }

    if (mask)
    {
        data->mask.Length = data->mask.MaximumLength = mask->Length;
        if (!(data->mask.Buffer = malloc( mask->Length )))
        {
            free_dir_data( data );
            return STATUS_NO_MEMORY;
        }
        memcpy(data->mask.Buffer, mask->Buffer, mask->Length);
    }

    /* sort filenames, but not "." and ".." */
    i = 0;
    if (i < data->count && !strcmp( data->names[i].unix_name, "." )) i++;
    if (i < data->count && !strcmp( data->names[i].unix_name, ".." )) i++;
    if (i < data->count) qsort( data->names + i, data->count - i, sizeof(*data->names), name_compare );

    if (data->count)
    {
        fstat( fd, &st );
        data->id.dev = st.st_dev;
        data->id.ino = st.st_ino;
    }

    TRACE( "mask %s found %u files\n", debugstr_us( mask ), data->count );
    for (i = 0; i < data->count; i++)
        TRACE( "%s %s\n", debugstr_w(data->names[i].long_name), debugstr_w(data->names[i].short_name) );

    *data_ret = data;
    return data->count ? STATUS_SUCCESS : STATUS_NO_SUCH_FILE;
}


/***********************************************************************
 *           ustring_equal
 *
 * Simplified version of RtlEqualUnicodeString that performs only case-sensitive comparisons.
 */
static BOOLEAN ustring_equal( const UNICODE_STRING *a, const UNICODE_STRING *b )
{
    USHORT length_a = (a ? a->Length : 0);
    USHORT length_b = (b ? b->Length : 0);

    if (length_a != length_b) return FALSE;
    if (length_a == 0) return TRUE;
    return !memcmp(a->Buffer, b->Buffer, a->Length);
}


/***********************************************************************
 *           get_cached_dir_data
 *
 * Retrieve the cached directory data, or initialize it if necessary.
 */
static unsigned int get_cached_dir_data( HANDLE handle, struct dir_data **data_ret, int fd,
                                         const UNICODE_STRING *mask, BOOLEAN restart_scan )
{
    unsigned int i;
    int entry = -1, free_entries[16];
    unsigned int status;
    BOOLEAN fresh_handle;

    SERVER_START_REQ( get_directory_cache_entry )
    {
        req->handle = wine_server_obj_handle( handle );
        wine_server_set_reply( req, free_entries, sizeof(free_entries) );
        if (!(status = wine_server_call( req ))) entry = reply->entry;

        for (i = 0; i < wine_server_reply_size( reply ) / sizeof(*free_entries); i++)
        {
            int free_idx = free_entries[i];
            if (free_idx < dir_data_cache_size)
            {
                free_dir_data( dir_data_cache[free_idx] );
                dir_data_cache[free_idx] = NULL;
            }
        }
    }
    SERVER_END_REQ;

    if (status)
    {
        if (status == STATUS_SHARING_VIOLATION) FIXME( "shared directory handle not supported yet\n" );
        return status;
    }

    if (entry >= dir_data_cache_size)
    {
        unsigned int size = max( dir_data_cache_initial_size, max( dir_data_cache_size * 2, entry + 1 ) );
        struct dir_data **new_cache = realloc( dir_data_cache, size * sizeof(*new_cache) );

        if (!new_cache) return STATUS_NO_MEMORY;
        memset( new_cache + dir_data_cache_size, 0, (size - dir_data_cache_size) * sizeof(*new_cache) );
        dir_data_cache = new_cache;
        dir_data_cache_size = size;
    }

    fresh_handle = !dir_data_cache[entry];

    if (dir_data_cache[entry] && restart_scan && mask &&
        !ustring_equal(&dir_data_cache[entry]->mask, mask))
    {
        TRACE( "invalidating existing cache entry for handle %p, old mask: \"%s\", new mask: \"%s\"\n",
               handle, debugstr_us(&(dir_data_cache[entry]->mask)), debugstr_us(mask));
        free_dir_data( dir_data_cache[entry] );
        dir_data_cache[entry] = NULL;
    }

    if (!dir_data_cache[entry])
    {
        status = init_cached_dir_data( &dir_data_cache[entry], fd, mask );
        if (status == STATUS_NO_SUCH_FILE && !fresh_handle) status = STATUS_NO_MORE_FILES;
    }

    *data_ret = dir_data_cache[entry];
    if (restart_scan && *data_ret) (*data_ret)->pos = 0;
    return status;
}


static inline void probe_read_unchecked( const void *ptr, SIZE_T size )
{
    volatile const char *p = ptr;
    char dummy __attribute__((unused));
    SIZE_T count = size;

    if (!count) return;
    while (count > page_size)
    {
        dummy = *p;
        p += page_size;
        count -= page_size;
    }
    dummy = p[0];
    dummy = p[count - 1];
}


static inline void probe_write_unchecked( void *ptr, SIZE_T size )
{
    char *p = ptr;
    SIZE_T count = size;

    if (!count) return;
    while (count > page_size)
    {
        __atomic_fetch_or( p, 0, __ATOMIC_RELAXED );
        p += page_size;
        count -= page_size;
    }
    __atomic_fetch_or( &p[0], 0, __ATOMIC_RELAXED );
    __atomic_fetch_or( &p[count - 1], 0, __ATOMIC_RELAXED );
}


static BOOL probe_iosb_for_write( IO_STATUS_BLOCK *io )
{
    return io && virtual_check_buffer_for_write( io, sizeof(*io) );
}


static BOOL probe_iosb_and_buf_write( IO_STATUS_BLOCK *io, void *buf, SIZE_T len )
{
    if (!io || (len && !buf)) return FALSE;
    __TRY
    {
        probe_write_unchecked( io, sizeof(*io) );
        if (len) probe_write_unchecked( buf, len );
    }
    __EXCEPT
    {
        return FALSE;
    }
    __ENDTRY
    return TRUE;
}


static BOOL probe_iosb_and_buf_read( IO_STATUS_BLOCK *io, const void *buf, SIZE_T len )
{
    if (!io || (len && !buf)) return FALSE;
    __TRY
    {
        probe_write_unchecked( io, sizeof(*io) );
        if (len) probe_read_unchecked( buf, len );
    }
    __EXCEPT
    {
        return FALSE;
    }
    __ENDTRY
    return TRUE;
}


/******************************************************************************
 *              NtQueryDirectoryFileEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryDirectoryFileEx( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc_routine,
                                        void *apc_context, IO_STATUS_BLOCK *io, void *buffer, ULONG length,
                                        FILE_INFORMATION_CLASS info_class, ULONG query_flags,
                                        UNICODE_STRING *mask )
{
    int cwd, fd, needs_close;
    enum server_fd_type type;
    struct dir_data *data;
    unsigned int status;
    BOOLEAN single_entry = (query_flags & SL_RETURN_SINGLE_ENTRY) != 0;
    BOOLEAN restart_scan = (query_flags & SL_RESTART_SCAN) != 0;

    TRACE("(%p %p %p %p %p %p 0x%08x 0x%08x 0x%08x %s)\n",
          handle, event, apc_routine, apc_context, io, buffer,
          length, info_class, query_flags, debugstr_us(mask));

    if (query_flags & ~(SL_RESTART_SCAN | SL_RETURN_SINGLE_ENTRY |
                        SL_INDEX_SPECIFIED | SL_RETURN_ON_DISK_ENTRIES_ONLY))
        return STATUS_INVALID_PARAMETER;

    switch (info_class)
    {
    case FileDirectoryInformation:
    case FileBothDirectoryInformation:
    case FileFullDirectoryInformation:
    case FileIdBothDirectoryInformation:
    case FileIdExtdDirectoryInformation:
    case FileIdExtdBothDirectoryInformation:
    case FileId64ExtdDirectoryInformation:
    case FileId64ExtdBothDirectoryInformation:
    case FileIdAllExtdDirectoryInformation:
    case FileIdAllExtdBothDirectoryInformation:
    case FileIdFullDirectoryInformation:
    case FileIdGlobalTxDirectoryInformation:
    case FileNamesInformation:
        if (length < dir_info_align( dir_info_size( info_class, 1 ))) return STATUS_INFO_LENGTH_MISMATCH;
        break;
    case FileObjectIdInformation:
        if (length < sizeof(FILE_OBJECTID_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        return STATUS_INVALID_INFO_CLASS;
    case FileQuotaInformation:
        if (length < sizeof(FILE_QUOTA_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        return STATUS_INVALID_INFO_CLASS;
    case FileReparsePointInformation:
        if (length < sizeof(FILE_REPARSE_POINT_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        return STATUS_INVALID_INFO_CLASS;
    default:
        return STATUS_INVALID_INFO_CLASS;
    }

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!io || !buffer) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_write_unchecked( io, sizeof(*io) );
            probe_write_unchecked( buffer, length );
            if (mask)
            {
                probe_read_unchecked( mask, sizeof(*mask) );
                if (mask->Length & 1)
                    probe_status = STATUS_INVALID_PARAMETER;
                else if (mask->Length)
                {
                    if (!mask->Buffer) probe_status = STATUS_ACCESS_VIOLATION;
                    else probe_read_unchecked( mask->Buffer, mask->Length );
                }
            }
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    if ((status = server_get_unix_fd( handle, FILE_LIST_DIRECTORY, &fd, &needs_close, &type, NULL )))
        return status;

    if (type != FD_TYPE_DIR)
    {
        if (needs_close) close( fd );
        return STATUS_INVALID_PARAMETER;
    }

    if (event)
    {
        status = NtResetEvent( event, NULL );
        if (status)
        {
            if (needs_close) close( fd );
            return status;
        }
    }

    if (mask && mask->Length == 0) mask = NULL;

    mutex_lock( &dir_mutex );

    cwd = open( ".", O_RDONLY );
    if (fchdir( fd ) != -1)
    {
        if (!(status = get_cached_dir_data( handle, &data, fd, mask, restart_scan )))
        {
            union file_directory_info *last_info = NULL;

            io->Information = 0;
            while (!status && data->pos < data->count)
            {
                status = get_dir_data_entry( data, buffer, io, length, info_class, &last_info );
                if (!status || status == STATUS_BUFFER_OVERFLOW) data->pos++;
                if (single_entry && last_info) break;
            }

            if (!last_info) status = STATUS_NO_MORE_FILES;
            else if (status == STATUS_MORE_ENTRIES) status = STATUS_SUCCESS;
        }
        if (cwd == -1 || fchdir( cwd ) == -1) chdir( "/" );
    }
    else status = errno_to_status( errno );

    if (status != STATUS_NO_SUCH_FILE)
    {
        if (status == STATUS_NO_MORE_FILES) io->Information = 0;
        io->Status = status;
    }

    mutex_unlock( &dir_mutex );

    if (needs_close) close( fd );
    if (cwd != -1) close( cwd );

    if (status == STATUS_SUCCESS || status == STATUS_BUFFER_OVERFLOW || status == STATUS_NO_MORE_FILES)
    {
        if (event) NtSetEvent( event, NULL );
        if (apc_routine) NtQueueApcThread( GetCurrentThread(), (PNTAPCFUNC)apc_routine,
                                           (ULONG_PTR)apc_context, iosb_client_ptr( io ), 0 );
    }

    TRACE( "=> %x (%ld)\n", status, io->Information );
    return status;
}


/******************************************************************************
 *              NtQueryDirectoryFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryDirectoryFile( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc_routine,
                                      void *apc_context, IO_STATUS_BLOCK *io, void *buffer, ULONG length,
                                      FILE_INFORMATION_CLASS info_class, BOOLEAN single_entry,
                                      UNICODE_STRING *mask, BOOLEAN restart_scan )
{
    ULONG flags = (restart_scan ? SL_RESTART_SCAN : 0) | (single_entry ? SL_RETURN_SINGLE_ENTRY : 0);
    return NtQueryDirectoryFileEx( handle, event, apc_routine, apc_context, io, buffer, length,
                                   info_class, flags, mask );
}


#define DIR_CASE_CACHE_DIRS        64
#define DIR_CASE_CACHE_MAX_ENTRIES 4096

#define DIR_CACHE_KIND_LONG    0
#define DIR_CACHE_KIND_SHORT   1
#define DIR_CACHE_KIND_REPARSE 2
#define DIR_CACHE_KIND_NONE    3

struct dir_case_entry
{
    unsigned int hash;
    unsigned int next;       /* index + 1 in entries[], 0 = end */
    unsigned int key_off;    /* offset into key_buf (in WCHAR units) */
    unsigned short key_len;  /* length in WCHARs */
    unsigned short kind;     /* DIR_CACHE_KIND_* */
    unsigned int val_off;    /* offset into val_buf (NUL-terminated exact d_name) */
};

struct dir_case_dir
{
    dev_t dev;
    ino_t ino;
    time_t mtime_sec;
    long mtime_nsec;
    time_t ctime_sec;
    long ctime_nsec;
    unsigned long long lru;
    unsigned int bucket_mask;
    unsigned int *buckets;
    struct dir_case_entry *entries;
    unsigned int entry_count;
    WCHAR *key_buf;
    char *val_buf;
    BOOL valid;
    BOOL can_negative_cache;
};

struct dir_case_builder
{
    struct dir_case_entry *entries;
    unsigned int entry_count;
    unsigned int entry_cap;
    WCHAR *key_buf;
    unsigned int key_used;
    unsigned int key_cap;
    char *val_buf;
    unsigned int val_used;
    unsigned int val_cap;
    BOOL overflow;
};

static pthread_mutex_t dir_case_cache_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct dir_case_dir dir_case_cache[DIR_CASE_CACHE_DIRS];
static unsigned long long dir_case_cache_lru;
static unsigned int dir_case_cache_count;

struct dosdev_drive_cache_entry
{
    int len; /* > 0 resolved length, 0 = uncached, -1 = missing */
    BOOL can_negative;
    char resolved[PATH_MAX];
};

static pthread_mutex_t dosdev_cache_mutex = PTHREAD_MUTEX_INITIALIZER;
static dev_t dosdev_cache_dev;
static ino_t dosdev_cache_ino;
static time_t dosdev_cache_msec;
static long dosdev_cache_mnsec;
static time_t dosdev_cache_csec;
static long dosdev_cache_cnsec;
static int dosdev_cache_win_names;
static BOOL dosdev_cache_valid;
static struct dosdev_drive_cache_entry dosdev_drive_cache[MAX_DOS_DRIVES];

static pthread_once_t fs_caches_fork_once = PTHREAD_ONCE_INIT;

static void fs_caches_atfork_child(void)
{
    pthread_mutex_init( &dir_case_cache_mutex, NULL );
    memset( dir_case_cache, 0, sizeof(dir_case_cache) );
    dir_case_cache_lru = 0;
    __atomic_store_n( &dir_case_cache_count, 0, __ATOMIC_RELAXED );

    pthread_mutex_init( &dosdev_cache_mutex, NULL );
    dosdev_cache_valid = FALSE;
    memset( dosdev_drive_cache, 0, sizeof(dosdev_drive_cache) );

    pthread_mutex_init( &mountmgr_cache_mutex, NULL );
    mountmgr_fs_cache_clear_locked();
    mountmgr_dosdev_valid = FALSE;
}

static void fs_caches_register_atfork(void)
{
    pthread_atfork( NULL, NULL, fs_caches_atfork_child );
}

static void fs_caches_ensure_fork_safe(void)
{
    pthread_once( &fs_caches_fork_once, fs_caches_register_atfork );
}

static unsigned int dir_case_hash_fold( const WCHAR *src, int len, WCHAR *dst )
{
    unsigned int h = 2166136261u;
    int i;

    for (i = 0; i < len; i++)
    {
        WCHAR c = src[i];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        else if (c >= 0x80) c = towlower( c );
        dst[i] = c;
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

static BOOL dir_is_mtime_old( const struct stat *dir_st )
{
    struct timespec now;
    time_t msec;
    long mnsec;

#ifdef CLOCK_REALTIME_COARSE
    if (clock_gettime( CLOCK_REALTIME_COARSE, &now ) != 0)
#endif
    if (clock_gettime( CLOCK_REALTIME, &now ) != 0)
        return FALSE;

    stat_get_mtim( dir_st, &msec, &mnsec );
    if (now.tv_sec > msec + 1) return TRUE;
    if (now.tv_sec == msec + 1 && now.tv_nsec > mnsec) return TRUE;
    return FALSE;
}

static void dir_case_dir_free_locked( struct dir_case_dir *slot )
{
    if (slot->valid)
    {
        free( slot->buckets );
        free( slot->entries );
        free( slot->key_buf );
        free( slot->val_buf );
        memset( slot, 0, sizeof(*slot) );
        __atomic_sub_fetch( &dir_case_cache_count, 1, __ATOMIC_RELAXED );
    }
}

static void dir_case_cache_invalidate_dev_ino( dev_t dev, ino_t ino )
{
    unsigned int i;

    if (!__atomic_load_n( &dir_case_cache_count, __ATOMIC_RELAXED )) return;
    fs_caches_ensure_fork_safe();
    mutex_lock( &dir_case_cache_mutex );
    for (i = 0; i < DIR_CASE_CACHE_DIRS; i++)
    {
        if (dir_case_cache[i].valid &&
            dir_case_cache[i].dev == dev && dir_case_cache[i].ino == ino)
        {
            dir_case_dir_free_locked( &dir_case_cache[i] );
            break;
        }
    }
    mutex_unlock( &dir_case_cache_mutex );
}

static void dir_case_cache_invalidate_parent_path( HANDLE root_dir, const char *unix_path )
{
    char parent[PATH_MAX];
    size_t len;
    const char *slash;
    struct stat st;
    int root_fd = AT_FDCWD;
    int needs_close = 0;

    if (!unix_path || !__atomic_load_n( &dir_case_cache_count, __ATOMIC_RELAXED )) return;

    len = strlen( unix_path );
    while (len > 1 && unix_path[len - 1] == '/') len--;
    if (len >= sizeof(parent)) return;
    memcpy( parent, unix_path, len );
    parent[len] = 0;

    slash = strrchr( parent, '/' );
    if (slash)
    {
        if (slash == parent) parent[1] = 0;
        else parent[slash - parent] = 0;
    }
    else
    {
        parent[0] = '.';
        parent[1] = 0;
    }

    if (root_dir)
    {
        if (server_get_unix_fd( root_dir, 0, &root_fd, &needs_close, NULL, NULL ))
            return;
    }

    if (fstatat( root_fd, parent, &st, 0 ) == 0)
        dir_case_cache_invalidate_dev_ino( st.st_dev, st.st_ino );

    if (needs_close) close( root_fd );
}

static void dir_case_builder_free( struct dir_case_builder *b )
{
    free( b->entries );
    free( b->key_buf );
    free( b->val_buf );
    memset( b, 0, sizeof(*b) );
}

static void dir_case_builder_add( struct dir_case_builder *b, unsigned int hash,
                                  const WCHAR *folded_key, unsigned short key_len,
                                  unsigned short kind, const char *val, size_t val_len )
{
    struct dir_case_entry *e;

    if (b->overflow) return;
    if (b->entry_count >= DIR_CASE_CACHE_MAX_ENTRIES)
    {
        dir_case_builder_free( b );
        b->overflow = TRUE;
        return;
    }

    if (b->entry_count >= b->entry_cap)
    {
        unsigned int new_cap = b->entry_cap ? b->entry_cap * 2 : 64;
        struct dir_case_entry *tmp;
        if (new_cap > DIR_CASE_CACHE_MAX_ENTRIES) new_cap = DIR_CASE_CACHE_MAX_ENTRIES;
        tmp = realloc( b->entries, new_cap * sizeof(*tmp) );
        if (!tmp) { dir_case_builder_free( b ); b->overflow = TRUE; return; }
        b->entries = tmp;
        b->entry_cap = new_cap;
    }

    if (b->key_used + key_len > b->key_cap)
    {
        unsigned int new_cap = b->key_cap ? b->key_cap * 2 : 1024;
        WCHAR *tmp;
        while (new_cap < b->key_used + key_len) new_cap *= 2;
        tmp = realloc( b->key_buf, new_cap * sizeof(WCHAR) );
        if (!tmp) { dir_case_builder_free( b ); b->overflow = TRUE; return; }
        b->key_buf = tmp;
        b->key_cap = new_cap;
    }

    if (b->val_used + val_len + 1 > b->val_cap)
    {
        unsigned int new_cap = b->val_cap ? b->val_cap * 2 : 1024;
        char *tmp;
        while (new_cap < b->val_used + val_len + 1) new_cap *= 2;
        tmp = realloc( b->val_buf, new_cap );
        if (!tmp) { dir_case_builder_free( b ); b->overflow = TRUE; return; }
        b->val_buf = tmp;
        b->val_cap = new_cap;
    }

    e = &b->entries[b->entry_count++];
    e->hash = hash;
    e->next = 0;
    e->key_off = b->key_used;
    e->key_len = key_len;
    e->kind = kind;
    e->val_off = b->val_used;

    memcpy( b->key_buf + b->key_used, folded_key, key_len * sizeof(WCHAR) );
    b->key_used += key_len;
    memcpy( b->val_buf + b->val_used, val, val_len + 1 );
    b->val_used += (unsigned int)val_len + 1;
}

static void dir_case_cache_commit( const struct stat *dir_st, struct dir_case_builder *b, BOOL can_negative_cache )
{
    unsigned int bucket_count = 16, bucket_mask, i;
    unsigned int *buckets;
    struct dir_case_dir *slot = NULL;
    time_t msec, csec;
    long mnsec, cnsec;

    if (b->overflow)
    {
        dir_case_builder_free( b );
        return;
    }

    while (bucket_count < b->entry_count * 2 && bucket_count < 16384)
        bucket_count *= 2;
    bucket_mask = bucket_count - 1;
    if (!(buckets = calloc( bucket_count, sizeof(*buckets) )))
    {
        dir_case_builder_free( b );
        return;
    }

    for (i = 0; i < b->entry_count; i++)
    {
        unsigned int bi = b->entries[i].hash & bucket_mask;
        b->entries[i].next = buckets[bi];
        buckets[bi] = i + 1;
    }

    stat_get_mtim( dir_st, &msec, &mnsec );
    stat_get_ctim( dir_st, &csec, &cnsec );

    fs_caches_ensure_fork_safe();
    mutex_lock( &dir_case_cache_mutex );

    for (i = 0; i < DIR_CASE_CACHE_DIRS; i++)
    {
        if (dir_case_cache[i].valid &&
            dir_case_cache[i].dev == dir_st->st_dev &&
            dir_case_cache[i].ino == dir_st->st_ino)
        {
            slot = &dir_case_cache[i];
            break;
        }
        if (!dir_case_cache[i].valid && !slot)
            slot = &dir_case_cache[i];
    }
    if (!slot)
    {
        slot = &dir_case_cache[0];
        for (i = 1; i < DIR_CASE_CACHE_DIRS; i++)
        {
            if (dir_case_cache[i].lru < slot->lru)
                slot = &dir_case_cache[i];
        }
    }

    dir_case_dir_free_locked( slot );
    slot->dev = dir_st->st_dev;
    slot->ino = dir_st->st_ino;
    slot->mtime_sec = msec;
    slot->mtime_nsec = mnsec;
    slot->ctime_sec = csec;
    slot->ctime_nsec = cnsec;
    slot->lru = ++dir_case_cache_lru;
    slot->bucket_mask = bucket_mask;
    slot->buckets = buckets;
    slot->entries = b->entries;
    slot->entry_count = b->entry_count;
    slot->key_buf = b->key_buf;
    slot->val_buf = b->val_buf;
    slot->can_negative_cache = can_negative_cache;
    slot->valid = TRUE;
    __atomic_add_fetch( &dir_case_cache_count, 1, __ATOMIC_RELAXED );

    mutex_unlock( &dir_case_cache_mutex );
    memset( b, 0, sizeof(*b) );
}

static BOOL dir_case_cache_lookup( const struct stat *dir_st, const WCHAR *folded, int len,
                                   unsigned int hash, BOOL want_short, BOOL want_reparse,
                                   char *out_name, BOOLEAN *out_reparse, BOOL *dir_cached )
{
    unsigned int i, idx;
    time_t msec, csec;
    long mnsec, cnsec;
    struct dir_case_dir *slot = NULL;
    const struct dir_case_entry *best = NULL;
    unsigned short best_kind = DIR_CACHE_KIND_NONE;
    BOOL found = FALSE;

    *dir_cached = FALSE;
    if (!__atomic_load_n( &dir_case_cache_count, __ATOMIC_RELAXED )) return FALSE;

    stat_get_mtim( dir_st, &msec, &mnsec );
    stat_get_ctim( dir_st, &csec, &cnsec );

    fs_caches_ensure_fork_safe();
    mutex_lock( &dir_case_cache_mutex );

    for (i = 0; i < DIR_CASE_CACHE_DIRS; i++)
    {
        if (dir_case_cache[i].valid &&
            dir_case_cache[i].dev == dir_st->st_dev &&
            dir_case_cache[i].ino == dir_st->st_ino)
        {
            slot = &dir_case_cache[i];
            break;
        }
    }

    if (slot)
    {
        if (slot->mtime_sec != msec || slot->mtime_nsec != mnsec ||
            slot->ctime_sec != csec || slot->ctime_nsec != cnsec)
        {
            dir_case_dir_free_locked( slot );
        }
        else
        {
            slot->lru = ++dir_case_cache_lru;
            *dir_cached = slot->can_negative_cache;
            idx = slot->buckets[hash & slot->bucket_mask];
            while (idx)
            {
                const struct dir_case_entry *e = &slot->entries[idx - 1];
                if (e->hash == hash && e->key_len == (unsigned short)len && e->kind < best_kind)
                {
                    if ((e->kind == DIR_CACHE_KIND_LONG) ||
                        (e->kind == DIR_CACHE_KIND_SHORT && want_short) ||
                        (e->kind == DIR_CACHE_KIND_REPARSE && want_reparse))
                    {
                        if (!memcmp( slot->key_buf + e->key_off, folded, (size_t)len * sizeof(WCHAR) ))
                        {
                            best = e;
                            best_kind = e->kind;
                            if (best_kind == DIR_CACHE_KIND_LONG) break;
                        }
                    }
                }
                idx = e->next;
            }

            if (best)
            {
                strcpy( out_name, slot->val_buf + best->val_off );
                if (out_reparse) *out_reparse = (best_kind == DIR_CACHE_KIND_REPARSE);
                found = TRUE;
            }
        }
    }

    mutex_unlock( &dir_case_cache_mutex );
    return found;
}

/***********************************************************************
 *           find_file_in_dir
 *
 * Find a file in a directory the hard way, by doing a case-insensitive search.
 * The file found is appended to unix_name at pos.
 * There must be at least MAX_DIR_ENTRY_LEN+2 chars available at pos.
 * If check_reparse is TRUE, also matches <name>? reparse points in the same pass,
 * giving priority to non-reparse matches and setting *found_reparse accordingly.
 */
static NTSTATUS find_file_in_dir( int root_fd, char *unix_name, int pos, const WCHAR *name, int length,
                                  BOOLEAN check_case, BOOLEAN check_reparse, BOOLEAN *found_reparse,
                                  struct stat *found_st )
{
    WCHAR buffer[MAX_DIR_ENTRY_LEN];
    WCHAR query_folded[MAX_DIR_ENTRY_LEN + 1];
    WCHAR entry_folded[MAX_DIR_ENTRY_LEN + 1];
    BOOLEAN is_name_8_dot_3, is_hashed_short, is_vfat = FALSE, dir_sens;
    DIR *dir;
    struct dirent *de;
    struct stat st, dir_st, dir_st_after;
    int fd, ret, utf8_len = -1;
    unsigned int query_hash;
    BOOL dir_cached = FALSE, mtime_was_old = FALSE;
    struct dir_case_builder builder;
    char best_match[MAX_DIR_ENTRY_LEN + 1];
    char saved_char = 0;
    unsigned short best_kind = DIR_CACHE_KIND_NONE;
    BOOL have_dir_st = FALSE;

    if (found_reparse) *found_reparse = FALSE;

    /* try a shortcut for this directory */

    unix_name[pos++] = '/';
    ret = ntdll_wcstoumbs( name, length, unix_name + pos, MAX_DIR_ENTRY_LEN + 1, TRUE );
    if (ret >= 0 && ret <= MAX_DIR_ENTRY_LEN)
    {
        utf8_len = ret;
        unix_name[pos + ret] = 0;
        if (!fstatat( root_fd, unix_name, &st, 0 ))
        {
            if (found_st) *found_st = st;
            return STATUS_SUCCESS;
        }
    }
    if (check_case)
    {
        if (check_reparse && utf8_len > 0 && utf8_len + 1 <= MAX_DIR_ENTRY_LEN)
        {
            unix_name[pos + utf8_len] = '?';
            unix_name[pos + utf8_len + 1] = 0;
            if (!fstatat( root_fd, unix_name, &st, 0 ))
            {
                if (found_st) *found_st = st;
                if (found_reparse) *found_reparse = TRUE;
                return STATUS_SUCCESS;
            }
        }
        goto not_found;  /* we want an exact match */
    }

    /* 1-syscall ASCII-lowercase probe before falling back to directory scan */
    if (utf8_len > 0)
    {
        int i;
        BOOL had_upper = FALSE;
        for (i = 0; i < utf8_len; i++)
        {
            unsigned char c = (unsigned char)unix_name[pos + i];
            if (c >= 'A' && c <= 'Z')
            {
                unix_name[pos + i] = (char)(c + 'a' - 'A');
                had_upper = TRUE;
            }
        }
        if (had_upper && !fstatat( root_fd, unix_name, &st, 0 ))
        {
            if (found_st) *found_st = st;
            return STATUS_SUCCESS;
        }
    }

    if (pos > 1) unix_name[pos - 1] = 0;
    else
    {
        saved_char = unix_name[1];
        unix_name[1] = 0;  /* keep the initial slash */
    }

    /* check if it fits in 8.3 so that we don't look for short names if we won't need them */

    is_name_8_dot_3 = is_legal_8dot3_name( name, length );
    is_hashed_short = is_name_8_dot_3 && length >= 8 && name[4] == '~';

    if (fstatat( root_fd, unix_name, &dir_st, 0 ) == 0)
        have_dir_st = TRUE;

    dir_sens = get_dir_case_sensitivity_cached( root_fd, unix_name, have_dir_st ? &dir_st : NULL, &is_vfat );

    if (!is_hashed_short && (!is_vfat || !is_name_8_dot_3) && !dir_sens)
    {
        if (check_reparse && utf8_len > 0 && utf8_len + 1 <= MAX_DIR_ENTRY_LEN)
        {
            unix_name[pos - 1] = '/';
            if (pos == 1) unix_name[1] = saved_char;
            unix_name[pos + utf8_len] = '?';
            unix_name[pos + utf8_len + 1] = 0;
            if (!fstatat( root_fd, unix_name, &st, 0 ))
            {
                if (found_st) *found_st = st;
                if (found_reparse) *found_reparse = TRUE;
                return STATUS_SUCCESS;
            }
        }
        goto not_found;
    }

    /* now look for it through the directory */

#ifdef VFAT_IOCTL_READDIR_BOTH
    if (is_vfat && is_name_8_dot_3)
    {
        int vfd = openat( root_fd, unix_name, O_RDONLY | O_DIRECTORY );
        if (vfd != -1)
        {
            KERNEL_DIRENT kde[2];

            if (ioctl( vfd, VFAT_IOCTL_READDIR_BOTH, (long)kde ) != -1)
            {
                unix_name[pos - 1] = '/';
                while (kde[0].d_reclen)
                {
                    if (kde[1].d_name[0])
                    {
                        ret = ntdll_umbstowcs( kde[1].d_name, strlen(kde[1].d_name),
                                               buffer, MAX_DIR_ENTRY_LEN );
                        if (ret == length && !wcsnicmp( buffer, name, ret ))
                        {
                            strcpy( unix_name + pos, kde[1].d_name );
                            close( vfd );
                            if (found_st) fstatat( root_fd, unix_name, found_st, 0 );
                            return STATUS_SUCCESS;
                        }
                    }
                    ret = ntdll_umbstowcs( kde[0].d_name, strlen(kde[0].d_name),
                                           buffer, MAX_DIR_ENTRY_LEN );
                    if (ret == length && !wcsnicmp( buffer, name, ret ))
                    {
                        strcpy( unix_name + pos,
                                kde[1].d_name[0] ? kde[1].d_name : kde[0].d_name );
                        close( vfd );
                        if (found_st) fstatat( root_fd, unix_name, found_st, 0 );
                        return STATUS_SUCCESS;
                    }
                    if (ioctl( vfd, VFAT_IOCTL_READDIR_BOTH, (long)kde ) == -1)
                    {
                        close( vfd );
                        goto not_found;
                    }
                }
                /* if that did not work, restore previous state of unix_name */
                unix_name[pos - 1] = 0;
            }
            close( vfd );
        }
        /* fall through to normal handling */
    }
#endif /* VFAT_IOCTL_READDIR_BOTH */

    if (length > MAX_DIR_ENTRY_LEN) goto not_found;
    query_hash = dir_case_hash_fold( name, length, query_folded );

    if (have_dir_st)
    {
        BOOLEAN cached_reparse = FALSE;
        if (dir_case_cache_lookup( &dir_st, query_folded, length, query_hash,
                                   is_hashed_short, check_reparse,
                                   best_match, &cached_reparse, &dir_cached ))
        {
            unix_name[pos - 1] = '/';
            strcpy( unix_name + pos, best_match );
            if (!fstatat( root_fd, unix_name, &st, 0 ))
            {
                if (found_st) *found_st = st;
                if (found_reparse) *found_reparse = cached_reparse;
                return STATUS_SUCCESS;
            }
            /* External unlink/rename within the same timestamp tick: invalidate and rescan */
            dir_case_cache_invalidate_dev_ino( dir_st.st_dev, dir_st.st_ino );
            if (pos > 1) unix_name[pos - 1] = 0;
            else unix_name[1] = 0;
        }
        else if (dir_cached && dir_is_mtime_old( &dir_st ))
        {
            goto not_found;
        }
    }

    if ((fd = openat( root_fd, unix_name, O_RDONLY )) == -1) return errno_to_status( errno );
    if (fstat( fd, &dir_st ) == 0) have_dir_st = TRUE;
    mtime_was_old = have_dir_st && dir_is_mtime_old( &dir_st );
    if (!(dir = fdopendir( fd )))
    {
        close( fd );
        return errno_to_status( errno );
    }

    memset( &builder, 0, sizeof(builder) );
    if (!have_dir_st) builder.overflow = TRUE;

    unix_name[pos - 1] = '/';
    while ((de = readdir( dir )))
    {
        size_t dlen = strlen( de->d_name );
        BOOL is_dot = (de->d_name[0] == '.' && (dlen == 1 || (dlen == 2 && de->d_name[1] == '.')));

        if (is_dot) continue;
        if (dlen > MAX_DIR_ENTRY_LEN) continue;

        ret = ntdll_umbstowcs( de->d_name, dlen, buffer, MAX_DIR_ENTRY_LEN );
        if (ret <= 0) continue;

        if (ret > 1 && buffer[ret - 1] == '?')
        {
            unsigned int rlen = ret - 1;
            unsigned int rhash = dir_case_hash_fold( buffer, rlen, entry_folded );
            dir_case_builder_add( &builder, rhash, entry_folded, (unsigned short)rlen,
                                  DIR_CACHE_KIND_REPARSE, de->d_name, dlen );
            if (check_reparse && best_kind > DIR_CACHE_KIND_REPARSE &&
                (int)rlen == length && rhash == query_hash &&
                !memcmp( entry_folded, query_folded, (size_t)length * sizeof(WCHAR) ))
            {
                memcpy( best_match, de->d_name, dlen + 1 );
                best_kind = DIR_CACHE_KIND_REPARSE;
            }
        }
        else
        {
            unsigned int ehash = dir_case_hash_fold( buffer, ret, entry_folded );
            dir_case_builder_add( &builder, ehash, entry_folded, (unsigned short)ret,
                                  DIR_CACHE_KIND_LONG, de->d_name, dlen );
            if (best_kind > DIR_CACHE_KIND_LONG &&
                ret == length && ehash == query_hash &&
                !memcmp( entry_folded, query_folded, (size_t)length * sizeof(WCHAR) ))
            {
                memcpy( best_match, de->d_name, dlen + 1 );
                best_kind = DIR_CACHE_KIND_LONG;
            }

            if (!is_legal_8dot3_name( buffer, ret ))
            {
                WCHAR short_nameW[12];
                WCHAR short_folded[12];
                int slen = hash_short_file_name( buffer, ret, short_nameW );
                unsigned int shash = dir_case_hash_fold( short_nameW, slen, short_folded );
                dir_case_builder_add( &builder, shash, short_folded, (unsigned short)slen,
                                      DIR_CACHE_KIND_SHORT, de->d_name, dlen );
                if (is_hashed_short && best_kind > DIR_CACHE_KIND_SHORT &&
                    slen == length && shash == query_hash &&
                    !memcmp( short_folded, query_folded, (size_t)length * sizeof(WCHAR) ))
                {
                    memcpy( best_match, de->d_name, dlen + 1 );
                    best_kind = DIR_CACHE_KIND_SHORT;
                }
            }
        }

        if (builder.overflow && best_kind == DIR_CACHE_KIND_LONG)
            break;
    }

    if (!builder.overflow && have_dir_st && fstat( dirfd( dir ), &dir_st_after ) == 0)
    {
        time_t m1s, c1s, m2s, c2s;
        long m1n, c1n, m2n, c2n;
        stat_get_mtim( &dir_st, &m1s, &m1n );
        stat_get_ctim( &dir_st, &c1s, &c1n );
        stat_get_mtim( &dir_st_after, &m2s, &m2n );
        stat_get_ctim( &dir_st_after, &c2s, &c2n );
        if (m1s == m2s && m1n == m2n && c1s == c2s && c1n == c2n)
            dir_case_cache_commit( &dir_st, &builder, mtime_was_old );
        else
            dir_case_builder_free( &builder );
    }
    else
    {
        dir_case_builder_free( &builder );
    }
    closedir( dir );

    if (best_kind != DIR_CACHE_KIND_NONE)
    {
        strcpy( unix_name + pos, best_match );
        if (found_reparse) *found_reparse = (best_kind == DIR_CACHE_KIND_REPARSE);
        if (found_st) fstatat( root_fd, unix_name, found_st, 0 );
        return STATUS_SUCCESS;
    }

not_found:
    unix_name[pos - 1] = 0;
    return STATUS_OBJECT_NAME_NOT_FOUND;
}


#ifndef _WIN64

static const WCHAR catrootW[] = {'s','y','s','t','e','m','3','2','\\','c','a','t','r','o','o','t',0};
static const WCHAR catroot2W[] = {'s','y','s','t','e','m','3','2','\\','c','a','t','r','o','o','t','2',0};
static const WCHAR driversstoreW[] = {'s','y','s','t','e','m','3','2','\\','d','r','i','v','e','r','s','s','t','o','r','e',0};
static const WCHAR driversetcW[] = {'s','y','s','t','e','m','3','2','\\','d','r','i','v','e','r','s','\\','e','t','c',0};
static const WCHAR logfilesW[] = {'s','y','s','t','e','m','3','2','\\','l','o','g','f','i','l','e','s',0};
static const WCHAR spoolW[] = {'s','y','s','t','e','m','3','2','\\','s','p','o','o','l',0};
static const WCHAR system32W[] = {'s','y','s','t','e','m','3','2',0};
static const WCHAR sysnativeW[] = {'s','y','s','n','a','t','i','v','e',0};
static const WCHAR regeditW[] = {'r','e','g','e','d','i','t','.','e','x','e',0};
static const WCHAR windirW[] = {'\\','?','?','\\','C',':','\\','w','i','n','d','o','w','s','\\',0};
#ifdef __arm__
static const WCHAR syswow64W[] = {'s','y','s','a','r','m','3','2',0};
static const WCHAR syswow64_regeditW[] = {'s','y','s','a','r','m','3','2','\\','r','e','g','e','d','i','t','.','e','x','e',0};
static const WCHAR syswow64dirW[] = {'\\','?','?','\\','C',':','\\','w','i','n','d','o','w','s','\\','s','y','s','a','r','m','3','2','\\'};
#else
static const WCHAR syswow64W[] = {'s','y','s','w','o','w','6','4',0};
static const WCHAR syswow64_regeditW[] = {'s','y','s','w','o','w','6','4','\\','r','e','g','e','d','i','t','.','e','x','e',0};
static const WCHAR syswow64dirW[] = {'\\','?','?','\\','C',':','\\','w','i','n','d','o','w','s','\\','s','y','s','w','o','w','6','4','\\'};
#endif

static const WCHAR * const no_redirect[] =
{
    catrootW,
    catroot2W,
    driversstoreW,
    driversetcW,
    logfilesW,
    spoolW
};

static struct file_identity windir, sysdir;

static inline ULONG starts_with_path( const WCHAR *name, ULONG name_len, const WCHAR *prefix )
{
    ULONG len = wcslen( prefix );

    if (name_len < len) return 0;
    if (wcsnicmp( name, prefix, len )) return 0;
    if (name_len > len && name[len] != '\\') return 0;
    return len;
}

static BOOL replace_path( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *str, ULONG prefix_len,
                          const WCHAR *match, const WCHAR *replace )
{
    const WCHAR *name = attr->ObjectName->Buffer;
    ULONG match_len, replace_len, len = attr->ObjectName->Length / sizeof(WCHAR);
    WCHAR *p;

    if (!starts_with_path( name + prefix_len, len - prefix_len, match )) return FALSE;

    match_len = wcslen( match );
    replace_len = wcslen( replace );
    str->Length = (len + replace_len - match_len) * sizeof(WCHAR);
    str->MaximumLength = str->Length + sizeof(WCHAR);
    if (!(p = str->Buffer = malloc( str->MaximumLength ))) return FALSE;

    memcpy( p, name, prefix_len * sizeof(WCHAR) );
    p += prefix_len;
    memcpy( p, replace, replace_len * sizeof(WCHAR) );
    p += replace_len;
    name += prefix_len + match_len;
    len -= prefix_len + match_len;
    memcpy( p, name, len * sizeof(WCHAR) );
    p[len] = 0;
    attr->ObjectName = str;
    return TRUE;
}

/***********************************************************************
 *           init_redirects
 */
static void init_redirects(void)
{
    char *dosdev_dir, *dir;
    char resolved[PATH_MAX];
    struct stat st;

    if (asprintf( &dosdev_dir, "%s/dosdevices", config_dir ) == -1) return;
    if (wine_resolve_dosdev_path( dosdev_dir, "c:", resolved, sizeof(resolved) ) <= 0)
    {
        free( dosdev_dir );
        return;
    }
    free( dosdev_dir );

    if (asprintf( &dir, "%s/windows/system32", resolved ) == -1) return;
    if (!stat( dir, &st ))
    {
        sysdir.dev = st.st_dev;
        sysdir.ino = st.st_ino;
    }
    *strrchr( dir, '/' ) = 0;
    if (!stat( dir, &st ))
    {
        windir.dev = st.st_dev;
        windir.ino = st.st_ino;
    }
    else ERR( "%s: %s\n", dir, strerror(errno) );
    free( dir );
}

/***********************************************************************
 *           get_redirect
 */
static void get_redirect( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *redir )
{
    const WCHAR *name = attr->ObjectName->Buffer;
    unsigned int i, prefix_len = 0, len = attr->ObjectName->Length / sizeof(WCHAR);
    struct thread_data *data = get_thread_data();
    BOOL disabled;

    if (!is_old_wow64()) return;

    disabled = data->teb ? get_teb64( data->teb )->TlsSlots[WOW64_TLS_FILESYSREDIR] : data->filesys_redir;

    if (!attr->RootDirectory)
    {
        prefix_len = wcslen( windirW );
        if (len < prefix_len || wcsnicmp( name, windirW, prefix_len )) return;
    }
    else
    {
        int fd, needs_close;
        struct stat st;

        if (!len) return;
        if (server_get_unix_fd( attr->RootDirectory, 0, &fd, &needs_close, NULL, NULL )) return;
        fstat( fd, &st );
        if (needs_close) close( fd );
        if (!is_same_file( &windir, &st ))
        {
            if (!is_same_file( &sysdir, &st )) return;
            if (disabled) return;
            if (name[0] == '\\') return;

            /* only check for paths that should NOT be redirected */
            for (i = 0; i < ARRAY_SIZE( no_redirect ); i++)
                if (starts_with_path( name, len, no_redirect[i] + 9 /* "system32\\" */)) return;

            /* redirect everything else */
            redir->Length = sizeof(syswow64dirW) + len * sizeof(WCHAR);
            redir->MaximumLength = redir->Length + sizeof(WCHAR);
            if (!(redir->Buffer = malloc( redir->MaximumLength ))) return;
            memcpy( redir->Buffer, syswow64dirW, sizeof(syswow64dirW) );
            memcpy( redir->Buffer + ARRAY_SIZE(syswow64dirW), name, len * sizeof(WCHAR) );
            redir->Buffer[redir->Length / sizeof(WCHAR)] = 0;
            attr->RootDirectory = 0;
            attr->ObjectName = redir;
            return;
        }
    }

    /* sysnative is redirected even when redirection is disabled */

    if (replace_path( attr, redir, prefix_len, sysnativeW, system32W )) return;
    if (disabled) return;

    for (i = 0; i < ARRAY_SIZE( no_redirect ); i++)
        if (starts_with_path( name + prefix_len, len - prefix_len, no_redirect[i] )) return;

    if (replace_path( attr, redir, prefix_len, system32W, syswow64W )) return;
    if (replace_path( attr, redir, prefix_len, regeditW, syswow64_regeditW )) return;
}

#endif


#define IS_OPTION_TRUE(ch) ((ch) == 'y' || (ch) == 'Y' || (ch) == 't' || (ch) == 'T' || (ch) == '1')

/***********************************************************************
 *           init_files
 */
void init_files(void)
{
    HANDLE key;

#ifndef _WIN64
    if (is_old_wow64()) init_redirects();
#endif
    /* a couple of directories that we don't want to return in directory searches */
    ignore_file( config_dir );
    ignore_file( "/dev" );
    ignore_file( "/proc" );
#ifdef linux
    ignore_file( "/sys" );
#endif
    /* retrieve initial umask */
    start_umask = umask( 0777 );
    umask( start_umask );

    if (!open_hkcu_key( "Software\\Wine", &key ))
    {
        static WCHAR showdotfilesW[] = {'S','h','o','w','D','o','t','F','i','l','e','s',0};
        char tmp[80];
        DWORD dummy;
        UNICODE_STRING nameW;

        init_unicode_string( &nameW, showdotfilesW );
        if (!NtQueryValueKey( key, &nameW, KeyValuePartialInformation, tmp, sizeof(tmp), &dummy ))
        {
            WCHAR *str = (WCHAR *)((KEY_VALUE_PARTIAL_INFORMATION *)tmp)->Data;
            show_dot_files = IS_OPTION_TRUE( str[0] );
        }
        NtClose( key );
    }
}


/******************************************************************************
 *           get_dos_device
 *
 * Get the Unix path of a DOS device.
 */
static NTSTATUS get_dos_device( char **unix_name, int start_pos )
{
    struct stat st;
    char *dev = *unix_name + start_pos;
    char dosdev_dir[PATH_MAX];
    char devname[MAX_DIR_ENTRY_LEN + 1];
    char resolved[PATH_MAX];
    size_t dir_len;

    /* special case for drive devices */
    if (dev[0] && dev[1] == ':' && !dev[2]) return STATUS_BAD_DEVICE_TYPE;

    if (strchr( dev, '/' )) goto failed;

    dir_len = (start_pos > 0 && (*unix_name)[start_pos - 1] == '/') ? (size_t)(start_pos - 1) : (size_t)start_pos;
    if (dir_len >= sizeof(dosdev_dir) || strlen( dev ) >= sizeof(devname)) goto failed;
    memcpy( dosdev_dir, *unix_name, dir_len );
    dosdev_dir[dir_len] = 0;
    strcpy( devname, dev );

    for (;;)
    {
        if (wine_resolve_dosdev_path( dosdev_dir, devname, resolved, sizeof(resolved) ) > 0 &&
            !stat( resolved, &st ))
        {
            char *dup = strdup( resolved );
            if (!dup)
            {
                free( *unix_name );
                *unix_name = NULL;
                return STATUS_NO_MEMORY;
            }
            free( *unix_name );
            *unix_name = dup;
            TRACE( "-> %s\n", debugstr_a(*unix_name) );
            return STATUS_SUCCESS;
        }
        if (!wine_needs_win_names_path( dosdev_dir ) &&
            snprintf( resolved, sizeof(resolved), "%s/%s", dosdev_dir, devname ) < (int)sizeof(resolved) &&
            !stat( resolved, &st ))
        {
            char *dup = strdup( resolved );
            if (!dup)
            {
                free( *unix_name );
                *unix_name = NULL;
                return STATUS_NO_MEMORY;
            }
            free( *unix_name );
            *unix_name = dup;
            TRACE( "-> %s\n", debugstr_a(*unix_name) );
            return STATUS_SUCCESS;
        }

        /* now try some defaults for it */
        if (!strcmp( devname, "aux" ))
        {
            strcpy( devname, "com1" );
            continue;
        }
        if (!strcmp( devname, "prn" ))
        {
            strcpy( devname, "lpt1" );
            continue;
        }
        break;
    }
failed:
    free( *unix_name );
    *unix_name = NULL;
    return STATUS_BAD_DEVICE_TYPE;
}


/* return the length of the DOS namespace prefix if any */
static inline int get_dos_prefix_len( const UNICODE_STRING *name )
{
    static const WCHAR dosdev_prefixW[] = {'\\','D','o','s','D','e','v','i','c','e','s','\\'};
    static const WCHAR global_prefixW[] = {'\\','G','L','O','B','A','L','?','?','\\'};

    if (name->Length >= sizeof(nt_prefixW) &&
        !memcmp( name->Buffer, nt_prefixW, sizeof(nt_prefixW) ))
        return ARRAY_SIZE( nt_prefixW );

    if (name->Length >= sizeof(dosdev_prefixW) &&
        !wcsnicmp( name->Buffer, dosdev_prefixW, ARRAY_SIZE( dosdev_prefixW )))
        return ARRAY_SIZE( dosdev_prefixW );

    if (name->Length >= sizeof(global_prefixW) &&
        !wcsnicmp( name->Buffer, global_prefixW, ARRAY_SIZE( global_prefixW )))
        return ARRAY_SIZE( global_prefixW );

    return 0;
}


/***********************************************************************
 *           remove_last_component
 *
 * Remove the last component of the path. Helper for find_drive_rootA.
 */
static unsigned int remove_last_component( const char *path, unsigned int len )
{
    int level = 0;

    while (level < 1)
    {
        /* find start of the last path component */
        unsigned int prev = len;
        if (prev <= 1) break;  /* reached root */
        while (prev > 1 && path[prev - 1] != '/') prev--;
        /* does removing it take us up a level? */
        if (len - prev != 1 || path[prev] != '.')  /* not '.' */
        {
            if (len - prev == 2 && path[prev] == '.' && path[prev+1] == '.')  /* is it '..'? */
                level--;
            else
                level++;
        }
        /* strip off trailing slashes */
        while (prev > 1 && path[prev - 1] == '/') prev--;
        len = prev;
    }
    return len;
}


/******************************************************************************
 *           find_file_id
 *
 * Recursively search directories from the dir queue for a given inode.
 */
static NTSTATUS find_file_id( int root_fd, char **unix_name, ULONG *len, ULONGLONG file_id, dev_t dev, struct list *dir_queue )
{
    unsigned int pos;
    int dir_fd;
    DIR *dir;
    struct dirent *de;
    NTSTATUS status;
    struct stat st;
    char *name = *unix_name;

    while (!(status = next_dir_in_queue( dir_queue, name )))
    {
        if ((dir_fd = openat( root_fd, name, O_RDONLY )) == -1) continue;
        if (!(dir = fdopendir( dir_fd )))
        {
            close( dir_fd );
            continue;
        }
        TRACE( "searching %s for %s\n", debugstr_a(name), wine_dbgstr_longlong(file_id) );
        pos = strlen( name );
        if (pos + MAX_DIR_ENTRY_LEN >= *len / sizeof(WCHAR))
        {
            if (!(name = realloc( name, *len * 2 )))
            {
                closedir( dir );
                return STATUS_NO_MEMORY;
            }
            *len *= 2;
            *unix_name = name;
        }
        name[pos++] = '/';
        while ((de = readdir( dir )))
        {
            if (!strcmp( de->d_name, "." ) || !strcmp( de->d_name, ".." )) continue;
            strcpy( name + pos, de->d_name );
            if (fstatat( root_fd, name, &st, AT_SYMLINK_NOFOLLOW ) == -1) continue;
            if (st.st_dev != dev) continue;
            if (st.st_ino == file_id)
            {
                closedir( dir );
                return STATUS_SUCCESS;
            }
            if (!S_ISDIR( st.st_mode )) continue;
            if ((status = add_dir_to_queue( dir_queue, name )) != STATUS_SUCCESS)
            {
                closedir( dir );
                return status;
            }
        }
        closedir( dir );
    }
    return status;
}


/******************************************************************************
 *           file_id_to_unix_file_name
 *
 * Lookup a file from its file id instead of its name.
 */
static NTSTATUS file_id_to_unix_file_name( const OBJECT_ATTRIBUTES *attr, char **unix_name_ret,
                                           UNICODE_STRING *nt_name )
{
    enum server_fd_type type;
    int root_fd, needs_close;
    char *unix_name;
    ULONG len;
    NTSTATUS status;
    ULONGLONG file_id;
    struct stat st, root_st;
    struct list dir_queue = LIST_INIT( dir_queue );

    nt_name->Buffer = NULL;
    if (attr->ObjectName->Length != sizeof(ULONGLONG)) return STATUS_OBJECT_PATH_SYNTAX_BAD;
    if (!attr->RootDirectory) return STATUS_INVALID_PARAMETER;
    memcpy( &file_id, attr->ObjectName->Buffer, sizeof(file_id) );

    len = 2 * MAX_DIR_ENTRY_LEN + 4;
    if (!(unix_name = malloc( len ))) return STATUS_NO_MEMORY;
    strcpy( unix_name, "." );

    if ((status = server_get_unix_fd( attr->RootDirectory, 0, &root_fd, &needs_close, &type, NULL )))
        goto done;

    if (type != FD_TYPE_DIR)
    {
        status = STATUS_OBJECT_TYPE_MISMATCH;
        goto done;
    }

    fstat( root_fd, &root_st );
    if (root_st.st_ino == file_id)  /* shortcut for "." */
    {
        status = STATUS_SUCCESS;
        goto done;
    }

    /* shortcut for ".." */
    if (!fstatat( root_fd, "..", &st, 0 ) && st.st_dev == root_st.st_dev && st.st_ino == file_id)
    {
        strcpy( unix_name, ".." );
        status = STATUS_SUCCESS;
    }
    else
    {
        status = add_dir_to_queue( &dir_queue, "." );
        if (!status)
            status = find_file_id( root_fd, &unix_name, &len, file_id, root_st.st_dev, &dir_queue );
        if (!status)  /* get rid of "./" prefix */
            memmove( unix_name, unix_name + 2, strlen(unix_name) - 1 );
        flush_dir_queue( &dir_queue );
    }

done:
    if (status == STATUS_SUCCESS)
    {
        TRACE( "%s -> %s\n", wine_dbgstr_longlong(file_id), debugstr_a(unix_name) );
        *unix_name_ret = unix_name;

        nt_name->MaximumLength = (strlen(unix_name) + 1) * sizeof(WCHAR);
        if ((nt_name->Buffer = malloc( nt_name->MaximumLength )))
        {
            DWORD i, len = ntdll_umbstowcs( unix_name, strlen(unix_name), nt_name->Buffer, strlen(unix_name) );
            nt_name->Buffer[len] = 0;
            nt_name->Length = len * sizeof(WCHAR);
            for (i = 0; i < len; i++) if (nt_name->Buffer[i] == '/') nt_name->Buffer[i] = '\\';
        }
    }
    else
    {
        TRACE( "%s not found in dir %p\n", wine_dbgstr_longlong(file_id), attr->RootDirectory );
        free( unix_name );
    }
    if (needs_close) close( root_fd );
    return status;
}


static NTSTATUS resolve_reparse_point( int fd, int root_fd, OBJECT_ATTRIBUTES *attr,
        UNICODE_STRING *nt_name, unsigned int nt_pos, unsigned int reparse_len, char **unix_name,
        int unix_len, int pos, UINT disposition, BOOL open_reparse, BOOL is_unix, unsigned int reparse_count );


static BOOL dir_needs_win_names( int root_fd, const char *unix_name, int pos )
{
    struct stat st;

    if (root_fd != AT_FDCWD)
    {
        if (pos > 1)
        {
            if (fstatat( root_fd, unix_name, &st, 0 ) == 0)
                return wine_needs_win_names_dev( st.st_dev );
        }
        return wine_needs_win_names_fd( root_fd );
    }
    if (pos > 0) return wine_needs_win_names_path( unix_name );
    return wine_needs_win_names_path( "/" );
}


static int cached_resolve_dosdev_path( const char *dosdevices_dir, const char *dev,
                                       char *resolved, size_t resolved_size, int *is_win_dosdev_ret )
{
    struct stat dos_st;
    time_t msec, csec;
    long mnsec, cnsec;
    int drive_idx = -1;
    int res_len;
    BOOL mtime_was_old;

    if (dev[0] >= 'a' && dev[0] <= 'z' && dev[1] == ':' && !dev[2])
        drive_idx = dev[0] - 'a';

    if (stat( dosdevices_dir, &dos_st ) != 0)
    {
        if (is_win_dosdev_ret) *is_win_dosdev_ret = wine_needs_win_names_path( dosdevices_dir );
        return wine_resolve_dosdev_path( dosdevices_dir, dev, resolved, resolved_size );
    }

    stat_get_mtim( &dos_st, &msec, &mnsec );
    stat_get_ctim( &dos_st, &csec, &cnsec );
    mtime_was_old = dir_is_mtime_old( &dos_st );

    fs_caches_ensure_fork_safe();
    mutex_lock( &dosdev_cache_mutex );

    if (!dosdev_cache_valid ||
        dos_st.st_dev != dosdev_cache_dev || dos_st.st_ino != dosdev_cache_ino ||
        msec != dosdev_cache_msec || mnsec != dosdev_cache_mnsec ||
        csec != dosdev_cache_csec || cnsec != dosdev_cache_cnsec)
    {
        memset( dosdev_drive_cache, 0, sizeof(dosdev_drive_cache) );
        dosdev_cache_dev = dos_st.st_dev;
        dosdev_cache_ino = dos_st.st_ino;
        dosdev_cache_msec = msec;
        dosdev_cache_mnsec = mnsec;
        dosdev_cache_csec = csec;
        dosdev_cache_cnsec = cnsec;
        dosdev_cache_win_names = wine_needs_win_names_dev( dos_st.st_dev );
        dosdev_cache_valid = TRUE;
    }

    if (is_win_dosdev_ret) *is_win_dosdev_ret = dosdev_cache_win_names;

    if (drive_idx >= 0)
    {
        int cached_len = dosdev_drive_cache[drive_idx].len;
        if (cached_len > 0)
        {
            if ((size_t)cached_len < resolved_size)
            {
                memcpy( resolved, dosdev_drive_cache[drive_idx].resolved, cached_len + 1 );
                mutex_unlock( &dosdev_cache_mutex );
                return cached_len;
            }
            mutex_unlock( &dosdev_cache_mutex );
            errno = ENAMETOOLONG;
            return -1;
        }
        if (cached_len < 0 && dosdev_drive_cache[drive_idx].can_negative && mtime_was_old)
        {
            mutex_unlock( &dosdev_cache_mutex );
            errno = ENOENT;
            return -1;
        }
    }
    mutex_unlock( &dosdev_cache_mutex );

    res_len = wine_resolve_dosdev_path( dosdevices_dir, dev, resolved, resolved_size );

    if (drive_idx >= 0)
    {
        mutex_lock( &dosdev_cache_mutex );
        if (dosdev_cache_valid &&
            dos_st.st_dev == dosdev_cache_dev && dos_st.st_ino == dosdev_cache_ino &&
            msec == dosdev_cache_msec && mnsec == dosdev_cache_mnsec &&
            csec == dosdev_cache_csec && cnsec == dosdev_cache_cnsec)
        {
            if (res_len > 0 && (size_t)res_len < sizeof(dosdev_drive_cache[drive_idx].resolved))
            {
                memcpy( dosdev_drive_cache[drive_idx].resolved, resolved, res_len + 1 );
                dosdev_drive_cache[drive_idx].len = res_len;
                dosdev_drive_cache[drive_idx].can_negative = FALSE;
            }
            else if (res_len < 0 && mtime_was_old)
            {
                dosdev_drive_cache[drive_idx].len = -1;
                dosdev_drive_cache[drive_idx].can_negative = TRUE;
            }
        }
        mutex_unlock( &dosdev_cache_mutex );
    }
    return res_len;
}


static void dosdev_drive_cache_invalidate( int drive_idx )
{
    if (drive_idx < 0 || drive_idx >= MAX_DOS_DRIVES) return;
    fs_caches_ensure_fork_safe();
    mutex_lock( &dosdev_cache_mutex );
    dosdev_drive_cache[drive_idx].len = 0;
    dosdev_drive_cache[drive_idx].can_negative = FALSE;
    mutex_unlock( &dosdev_cache_mutex );
}


/******************************************************************************
 *           lookup_unix_name
 *
 * Helper for nt_to_unix_file_name
 */
static NTSTATUS lookup_unix_name( int root_fd, OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name,
                                  unsigned int nt_pos, char **buffer, int unix_len, int pos,
                                  UINT disposition, BOOL open_reparse, BOOL is_unix, unsigned int reparse_count )
{
    static const WCHAR invalid_charsW[] = { INVALID_NT_CHARS, '/', 0 };
    const WCHAR *name = attr->ObjectName->Buffer + nt_pos;
    unsigned int name_len = (attr->ObjectName->Length / sizeof(WCHAR)) - nt_pos;
    NTSTATUS status;
    int ret;
    struct stat st;
    char *unix_name = *buffer;
    const WCHAR *ptr, *end;
    BOOL win_names;
    BOOL have_cur_dev = FALSE;
    dev_t cur_dev = 0;

    /* strip default data stream suffix ::$DATA on final component */

    if (!is_unix && name_len > 7)
    {
        const WCHAR *last_comp = name + name_len;
        while (last_comp > name && last_comp[-1] != '\\') last_comp--;
        if (name + name_len - last_comp > 7)
        {
            const WCHAR *sfx = name + name_len - 7;
            if (sfx[0] == ':' && sfx[1] == ':' && sfx[2] == '$' &&
                (sfx[3] == 'D' || sfx[3] == 'd') &&
                (sfx[4] == 'A' || sfx[4] == 'a') &&
                (sfx[5] == 'T' || sfx[5] == 't') &&
                (sfx[6] == 'A' || sfx[6] == 'a'))
            {
                BOOL has_earlier_colon = FALSE;
                for (ptr = last_comp; ptr < sfx; ptr++)
                {
                    if (*ptr == ':')
                    {
                        has_earlier_colon = TRUE;
                        break;
                    }
                }
                if (!has_earlier_colon) name_len -= 7;
            }
        }
    }

    if (pos > 0) unix_name[pos] = 0;
    if (root_fd != AT_FDCWD && pos == 0)
    {
        if (fstat( root_fd, &st ) == 0)
        {
            cur_dev = st.st_dev;
            have_cur_dev = TRUE;
            win_names = wine_needs_win_names_dev( cur_dev );
        }
        else win_names = wine_needs_win_names_fd( root_fd );
    }
    else
    {
        const char *start_dir = (pos > 0) ? unix_name : "/";
        if (fstatat( root_fd, start_dir, &st, 0 ) == 0)
        {
            cur_dev = st.st_dev;
            have_cur_dev = TRUE;
            win_names = wine_needs_win_names_dev( cur_dev );
        }
        else win_names = dir_needs_win_names( root_fd, unix_name, pos );
    }

    /* check syntax of individual components */

    for (ptr = name, end = name + name_len; ptr < end; ptr++)
    {
        const WCHAR *comp = ptr;

        if (*ptr == '\\') return STATUS_OBJECT_NAME_INVALID;  /* duplicate backslash */
        if (*ptr == '.')
        {
            if (ptr + 1 == end) return reparse_count ? STATUS_OBJECT_PATH_NOT_FOUND : STATUS_OBJECT_NAME_INVALID;  /* "." element */
            if (ptr[1] == '\\') return reparse_count ? STATUS_OBJECT_PATH_NOT_FOUND : STATUS_OBJECT_NAME_INVALID;  /* "." element */
            if (ptr[1] == '.')
            {
                if (ptr + 2 == end) return STATUS_OBJECT_NAME_INVALID;  /* ".." element */
                if (ptr[2] == '\\') return STATUS_OBJECT_NAME_INVALID;  /* ".." element */
            }
        }
        /* check for invalid characters (all chars except 0 are valid for unix) */
        for ( ; ptr < end && *ptr != '\\'; ptr++)
        {
            if (!*ptr) return STATUS_OBJECT_NAME_INVALID;
            if (is_unix) continue;
            if (*ptr < 32 || *ptr == ':' || wcschr( invalid_charsW, *ptr ))
                return STATUS_OBJECT_NAME_INVALID;
        }
        if (win_names && !wine_is_valid_ntfs_component_u16( comp, ptr - comp ))
            return STATUS_OBJECT_NAME_INVALID;
    }

    /* try a shortcut first */

    unix_name[pos] = '/';
    ret = ntdll_wcstoumbs( name, name_len, unix_name + pos + 1, unix_len - pos - 1, TRUE );
    if (ret >= 0 && ret < unix_len - pos - 1)
    {
        char *p;
        unix_name[pos + 1 + ret] = 0;
        for (p = unix_name + pos ; *p; p++) if (*p == '\\') *p = '/';
        if (!fstatat( root_fd, unix_name, &st, 0 ))
        {
            if (disposition == FILE_CREATE) return STATUS_OBJECT_NAME_COLLISION;
            return STATUS_SUCCESS;
        }
    }

    if (!name_len)  /* empty name -> drive root doesn't exist */
        return STATUS_OBJECT_PATH_NOT_FOUND;
    if (is_unix && (disposition == FILE_OPEN || disposition == FILE_OVERWRITE))
        return STATUS_OBJECT_NAME_NOT_FOUND;

    if (pos > 0) unix_name[pos] = 0;
    else unix_name[0] = 0;

    /* now do it component by component */

    while (name_len)
    {
        const WCHAR *end, *next;
        BOOL comp_win_names;
        BOOLEAN check_case, found_reparse = FALSE;
        struct stat comp_st;

        end = name;
        while (end < name + name_len && *end != '\\') end++;
        next = end;
        if (next < name + name_len) next++;
        name_len -= next - name;

        comp_win_names = win_names;
        if (comp_win_names && !wine_is_valid_ntfs_component_u16( name, end - name ))
            return STATUS_OBJECT_NAME_INVALID;

        /* grow the buffer if needed */

        if (unix_len - pos < MAX_DIR_ENTRY_LEN + 3)
        {
            char *new_name;
            unix_len += 2 * MAX_DIR_ENTRY_LEN;
            if (!(new_name = realloc( unix_name, unix_len ))) return STATUS_NO_MEMORY;
            unix_name = *buffer = new_name;
        }

        check_case = is_unix && !(comp_win_names && disposition != FILE_OPEN && disposition != FILE_OVERWRITE);
        comp_st.st_dev = 0;
        status = find_file_in_dir( root_fd, unix_name, pos, name, end - name,
                                   check_case, !comp_win_names, &found_reparse,
                                   (!comp_win_names && name_len) ? &comp_st : NULL );

        /* try to resolve it as a reparse point */
        if (status == STATUS_SUCCESS && found_reparse)
        {
            if (!name_len && open_reparse)
            {
                /* keep matched reparse point entry */
            }
            else
            {
                int reparse_fd = openat( root_fd, unix_name, O_RDONLY );
                if (reparse_fd >= 0)
                {
                    status = resolve_reparse_point( reparse_fd, root_fd, attr, nt_name, nt_pos, next - name, buffer,
                                                    unix_len, pos, disposition, open_reparse, is_unix, reparse_count );
                    close( reparse_fd );
                    return status;
                }
                unix_name[pos] = 0;
                status = STATUS_OBJECT_NAME_NOT_FOUND;
            }
        }

        /* if this is the last element, not finding it is not necessarily fatal */
        if (!name_len)
        {
            if (status == STATUS_OBJECT_NAME_NOT_FOUND)
            {
                if (disposition != FILE_OPEN && disposition != FILE_OVERWRITE)
                {
                    ret = ntdll_wcstoumbs( name, end - name, unix_name + pos + 1, MAX_DIR_ENTRY_LEN + 1, TRUE );
                    if (ret > 0 && ret <= MAX_DIR_ENTRY_LEN)
                    {
                        unix_name[pos] = '/';
                        pos += ret + 1;
                        if (end < next) unix_name[pos++] = '/';
                        unix_name[pos] = 0;
                        status = STATUS_NO_SUCH_FILE;
                        break;
                    }
                }
            }
            else if (status == STATUS_SUCCESS && disposition == FILE_CREATE)
            {
                status = STATUS_OBJECT_NAME_COLLISION;
            }
            if (end < next) strcat( unix_name, "/" );
        }
        else if (status == STATUS_OBJECT_NAME_NOT_FOUND) status = STATUS_OBJECT_PATH_NOT_FOUND;

        if (status != STATUS_SUCCESS) break;

        if (!win_names && name_len && comp_st.st_dev && (!have_cur_dev || comp_st.st_dev != cur_dev))
        {
            cur_dev = comp_st.st_dev;
            have_cur_dev = TRUE;
            win_names = wine_needs_win_names_dev( cur_dev );
        }

        pos += strlen( unix_name + pos );
        nt_pos += next - name;
        name = next;
    }

    return status;
}


/******************************************************************************
 *           nt_to_unix_file_name_no_root
 */
static NTSTATUS nt_to_unix_file_name_no_root( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name,
                                              char **unix_name_ret, UINT disposition,
                                              BOOL open_reparse, unsigned int reparse_count )
{
    static const WCHAR unixW[] = {'u','n','i','x'};
    static const WCHAR invalid_charsW[] = { INVALID_NT_CHARS, 0 };

    NTSTATUS status = STATUS_SUCCESS;
    unsigned int nt_pos;
    const WCHAR *name;
    struct stat st;
    char *unix_name;
    char resolved[PATH_MAX];
    int pos, dev_start, res_len, ret, name_len, unix_len, prefix_len;
    WCHAR prefix[MAX_DIR_ENTRY_LEN + 1];
    BOOLEAN is_unix = FALSE;
    int is_win_dosdev;
    int drive_idx = -1;

    name     = attr->ObjectName->Buffer;
    name_len = attr->ObjectName->Length / sizeof(WCHAR);

    if (!name_len || name[0] != '\\') return STATUS_OBJECT_PATH_SYNTAX_BAD;

    if (!(nt_pos = get_dos_prefix_len( attr->ObjectName )))
    {
        static const WCHAR systemrootW[] = {'\\','S','y','s','t','e','m','R','o','o','t'};
        if (name_len >= ARRAY_SIZE(systemrootW) &&
            !wcsnicmp( name, systemrootW, ARRAY_SIZE(systemrootW) ) &&
            (name_len == ARRAY_SIZE(systemrootW) || name[ARRAY_SIZE(systemrootW)] == '\\'))
        {
            UNICODE_STRING link_str, target;
            OBJECT_ATTRIBUTES link_attr;
            HANDLE link_handle;
            WCHAR target_buf[MAX_PATH];
            ULONG ret_len = 0;

            link_str.Buffer = (WCHAR *)systemrootW;
            link_str.Length = link_str.MaximumLength = sizeof(systemrootW);
            InitializeObjectAttributes( &link_attr, &link_str, OBJ_CASE_INSENSITIVE, 0, NULL );
            if (!NtOpenSymbolicLinkObject( &link_handle, SYMBOLIC_LINK_QUERY, &link_attr ))
            {
                target.Buffer = target_buf;
                target.Length = 0;
                target.MaximumLength = sizeof(target_buf);
                status = NtQuerySymbolicLinkObject( link_handle, &target, &ret_len );
                NtClose( link_handle );
                if (!status && target.Length)
                {
                    ULONG rem_len = name_len - ARRAY_SIZE(systemrootW);
                    ULONG target_chars = target.Length / sizeof(WCHAR);
                    ULONG total_chars = target_chars + rem_len;
                    WCHAR *buf;
                    if (total_chars >= 0x7fff) return STATUS_NAME_TOO_LONG;
                    buf = malloc( (total_chars + 1) * sizeof(WCHAR) );
                    if (!buf) return STATUS_NO_MEMORY;
                    memcpy( buf, target.Buffer, target.Length );
                    if (rem_len) memcpy( buf + target_chars, name + ARRAY_SIZE(systemrootW), rem_len * sizeof(WCHAR) );
                    buf[total_chars] = 0;
                    free( nt_name->Buffer );
                    nt_name->Buffer = buf;
                    nt_name->Length = total_chars * sizeof(WCHAR);
                    nt_name->MaximumLength = (total_chars + 1) * sizeof(WCHAR);
                    attr->ObjectName = nt_name;
                    name = nt_name->Buffer;
                    name_len = total_chars;
                    nt_pos = get_dos_prefix_len( attr->ObjectName );
                }
            }
        }
        if (!nt_pos)
            return STATUS_BAD_DEVICE_TYPE;  /* no DOS prefix, assume NT native name */
    }

    name += nt_pos;
    name_len -= nt_pos;

    if (!name_len) return STATUS_OBJECT_NAME_INVALID;

    /* check for sub-directory */
    for (pos = 0; pos < name_len && pos <= MAX_DIR_ENTRY_LEN; pos++)
    {
        if (name[pos] == '\\') break;
        if (name[pos] < 32 || wcschr( invalid_charsW, name[pos] ))
            return STATUS_OBJECT_NAME_INVALID;
        prefix[pos] = (name[pos] >= 'A' && name[pos] <= 'Z') ? name[pos] + 'a' - 'A' : name[pos];
    }
    if (pos > MAX_DIR_ENTRY_LEN) return STATUS_OBJECT_NAME_INVALID;

    if (pos >= 4 && !memcmp( prefix, unixW, sizeof(unixW) ))
    {
        /* allow slash for unix namespace */
        if (pos > 4 && prefix[4] == '/') pos = 4;
        is_unix = pos == 4;
    }
    prefix_len = pos;
    prefix[prefix_len] = 0;

    unix_len = name_len * 3 + MAX_DIR_ENTRY_LEN + 3;
    unix_len += strlen(config_dir) + sizeof("/dosdevices/");
    if (!(unix_name = malloc( unix_len ))) return STATUS_NO_MEMORY;
    strcpy( unix_name, config_dir );
    strcat( unix_name, "/dosdevices/" );
    dev_start = pos = strlen(unix_name);

    ret = ntdll_wcstoumbs( prefix, prefix_len, unix_name + pos, unix_len - pos - 1, TRUE );
    if (ret <= 0)
    {
        free( unix_name );
        return STATUS_OBJECT_NAME_INVALID;
    }
    unix_name[pos + ret] = 0;

    if (prefix_len == name_len)  /* no subdir, plain DOS device */
    {
        *unix_name_ret = unix_name;
        return get_dos_device( unix_name_ret, pos );
    }
    pos += ret;

    /* check if prefix exists */

    if (wcschr( prefix, '/' ))
    {
        free( unix_name );
        return STATUS_OBJECT_PATH_NOT_FOUND;
    }

    if (prefix_len == 2 && prefix[1] == ':' && prefix[0] >= 'a' && prefix[0] <= 'z')
        drive_idx = prefix[0] - 'a';

    unix_name[dev_start - 1] = 0;
    res_len = cached_resolve_dosdev_path( unix_name, unix_name + dev_start, resolved, sizeof(resolved), &is_win_dosdev );
    unix_name[dev_start - 1] = '/';

    if (res_len > 0)
    {
        if (res_len == 1 && resolved[0] == '/')
        {
            pos = 0;
            unix_name[0] = 0;
        }
        else
        {
            int needed = res_len + name_len * 3 + MAX_DIR_ENTRY_LEN + 3;
            if (needed > unix_len)
            {
                char *new_buf = realloc( unix_name, needed );
                if (!new_buf)
                {
                    free( unix_name );
                    return STATUS_NO_MEMORY;
                }
                unix_name = new_buf;
                unix_len = needed;
            }
            memcpy( unix_name, resolved, res_len + 1 );
            pos = res_len;
        }
    }
    else if (prefix_len == 2 && prefix[1] == ':')
    {
        if (is_win_dosdev || lstat( unix_name, &st ) == -1)
        {
            free( unix_name );
            return STATUS_OBJECT_PATH_NOT_FOUND;
        }
    }
    else if (is_win_dosdev || (lstat( unix_name, &st ) == -1 && errno == ENOENT))
    {
        if (!is_unix)
        {
            free( unix_name );
            return STATUS_BAD_DEVICE_TYPE;
        }
        pos = 0;  /* fall back to unix root */
        unix_name[0] = 0;
    }

    prefix_len++;  /* skip initial backslash */
    if (name_len > prefix_len && name[prefix_len] == '\\') prefix_len++;  /* allow a second backslash */
    nt_pos += prefix_len;

    status = lookup_unix_name( AT_FDCWD, attr, nt_name, nt_pos, &unix_name, unix_len,
                               pos, disposition, open_reparse, is_unix, reparse_count );
    if (status == STATUS_OBJECT_PATH_NOT_FOUND && drive_idx >= 0 && res_len > 0 &&
        !(res_len == 1 && resolved[0] == '/') && stat( resolved, &st ) != 0 && errno == ENOENT)
    {
        dosdev_drive_cache_invalidate( drive_idx );
    }
    if (status == STATUS_SUCCESS || status == STATUS_NO_SUCH_FILE)
    {
        *unix_name_ret = unix_name;
    }
    else
    {
        free( unix_name );
    }
    return status;
}


/******************************************************************************
 *           nt_to_unix_file_name
 *
 * Convert a file name from NT namespace to Unix namespace.
 *
 * If disposition is not FILE_OPEN or FILE_OVERWRITE, the last path
 * element doesn't have to exist; in that case STATUS_NO_SUCH_FILE is
 * returned, but the unix name is still filled in properly.
 */
static NTSTATUS nt_to_unix_file_name( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name,
                                      char **name_ret, UINT disposition, BOOL open_reparse )
{
    enum server_fd_type type;
    int root_fd, needs_close;
    const WCHAR *name;
    char *unix_name;
    int name_len, unix_len;
    NTSTATUS status;

    if (!attr->RootDirectory)  /* without root dir fall back to normal lookup */
        return nt_to_unix_file_name_no_root( attr, nt_name, name_ret, disposition, open_reparse, 0 );

    name     = attr->ObjectName->Buffer;
    name_len = attr->ObjectName->Length / sizeof(WCHAR);

    if (name_len && name[0] == '\\') return STATUS_INVALID_PARAMETER;

    unix_len = name_len * 3 + MAX_DIR_ENTRY_LEN + 3;
    if (!(unix_name = malloc( unix_len ))) return STATUS_NO_MEMORY;
    unix_name[0] = '.';

    if (!(status = server_get_unix_fd( attr->RootDirectory, 0, &root_fd, &needs_close, &type, NULL )))
    {
        if (!name_len && !open_reparse)
        {
            char reparse_buf[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
            int rsize = xattr_fget( root_fd, XATTR_REPARSE, reparse_buf, sizeof(reparse_buf) );
            if (rsize >= (int)sizeof(ULONG))
            {
                ULONG tag;
                memcpy( &tag, reparse_buf, sizeof(tag) );
                if (!IsReparseTagDirectory( tag ))
                {
                    if (needs_close) close( root_fd );
                    free( unix_name );
                    return STATUS_IO_REPARSE_DATA_INVALID;
                }
            }
        }
        if (type != FD_TYPE_DIR)
        {
            if (needs_close) close( root_fd );
            status = STATUS_BAD_DEVICE_TYPE;
        }
        else
        {
            status = lookup_unix_name( root_fd, attr, nt_name, 0, &unix_name, unix_len,
                                       1, disposition, open_reparse, FALSE, 0 );
            if (needs_close) close( root_fd );
        }
    }
    else if (status == STATUS_OBJECT_TYPE_MISMATCH)
    {
        static const WCHAR dir_typeW[] = {'D','i','r','e','c','t','o','r','y'};
        static const WCHAR symlink_typeW[] = {'S','y','m','b','o','l','i','c','L','i','n','k'};
        union
        {
            OBJECT_TYPE_INFORMATION type;
            char buf[256];
        } type_info;
        ULONG ret_len = 0;

        if (!NtQueryObject( attr->RootDirectory, ObjectTypeInformation, &type_info, sizeof(type_info), &ret_len ))
        {
            if (type_info.type.TypeName.Length == sizeof(dir_typeW) &&
                !memcmp( type_info.type.TypeName.Buffer, dir_typeW, sizeof(dir_typeW) ))
            {
                union
                {
                    OBJECT_NAME_INFORMATION name;
                    char buf[1024];
                } obj_name;

                if (!NtQueryObject( attr->RootDirectory, ObjectNameInformation, &obj_name, sizeof(obj_name), &ret_len ))
                {
                    ULONG root_chars = obj_name.name.Name.Length / sizeof(WCHAR);
                    BOOL need_sep = (root_chars == 0 || (obj_name.name.Name.Buffer[root_chars - 1] != '\\' && name_len > 0));
                    ULONG total_chars = root_chars + (need_sep ? 1 : 0) + name_len;
                    WCHAR *combined;
                    if (total_chars >= 0x7fff)
                    {
                        free( unix_name );
                        return STATUS_NAME_TOO_LONG;
                    }
                    combined = malloc( (total_chars + 1) * sizeof(WCHAR) );
                    if (!combined)
                    {
                        free( unix_name );
                        return STATUS_NO_MEMORY;
                    }
                    if (root_chars) memcpy( combined, obj_name.name.Name.Buffer, obj_name.name.Name.Length );
                    if (need_sep) combined[root_chars++] = '\\';
                    if (name_len) memcpy( combined + root_chars, name, name_len * sizeof(WCHAR) );
                    combined[total_chars] = 0;
                    free( unix_name );
                    free( nt_name->Buffer );
                    nt_name->Buffer = combined;
                    nt_name->Length = total_chars * sizeof(WCHAR);
                    nt_name->MaximumLength = (total_chars + 1) * sizeof(WCHAR);
                    attr->RootDirectory = 0;
                    attr->ObjectName = nt_name;
                    return nt_to_unix_file_name_no_root( attr, nt_name, name_ret, disposition, open_reparse, 0 );
                }
            }
            else if (type_info.type.TypeName.Length == sizeof(symlink_typeW) &&
                     !memcmp( type_info.type.TypeName.Buffer, symlink_typeW, sizeof(symlink_typeW) ))
            {
                free( unix_name );
                return STATUS_OBJECT_TYPE_MISMATCH;
            }
        }
        status = STATUS_BAD_DEVICE_TYPE;
    }
    else if (status == STATUS_BAD_DEVICE_TYPE)
    {
        static const WCHAR harddiskW[] = {'\\','D','e','v','i','c','e','\\','H','a','r','d','d','i','s','k','V','o','l','u','m','e'};
        union
        {
            OBJECT_NAME_INFORMATION name;
            char buf[512];
        } obj_name;
        ULONG ret_len = 0;

        if (!NtQueryObject( attr->RootDirectory, ObjectNameInformation, &obj_name, sizeof(obj_name), &ret_len ) &&
            obj_name.name.Name.Length >= sizeof(harddiskW) &&
            !wcsnicmp( obj_name.name.Name.Buffer, harddiskW, ARRAY_SIZE(harddiskW) ))
        {
            free( unix_name );
            return STATUS_INVALID_PARAMETER;
        }
    }

    if (status == STATUS_SUCCESS || status == STATUS_NO_SUCH_FILE)
    {
        TRACE( "%s -> %s\n", debugstr_us(attr->ObjectName), debugstr_a(unix_name) );
        *name_ret = unix_name;
    }
    else
    {
        TRACE( "%s not found in %s\n", debugstr_wn(name, name_len), unix_name );
        free( unix_name );
    }
    return status;
}


/******************************************************************
 *		collapse_path
 *
 * Get rid of . and .. components in the path.
 */
static WCHAR *collapse_path( WCHAR *path )
{
    WCHAR *p, *start, *next, *comp, *trim;

    /* convert every / into a \ */
    for (p = path; *p; p++) if (*p == '/') *p = '\\';

    p = path + 4;
    while (*p && *p != '\\') p++;
    start = p + 1;

    /* collapse duplicate backslashes */
    next = start;
    for (p = next; *p; p++) if (*p != '\\' || next[-1] != '\\') *next++ = *p;
    *next = 0;

    p = start;
    while (*p)
    {
        if (*p == '.')
        {
            switch(p[1])
            {
            case '\\': /* .\ component */
                next = p + 2;
                memmove( p, next, (wcslen(next) + 1) * sizeof(WCHAR) );
                continue;
            case 0:  /* final . */
                if (p > start) p--;
                *p = 0;
                continue;
            case '.':
                if (p[2] == '\\')  /* ..\ component */
                {
                    next = p + 3;
                    if (p > start)
                    {
                        p--;
                        while (p > start && p[-1] != '\\') p--;
                    }
                    memmove( p, next, (wcslen(next) + 1) * sizeof(WCHAR) );
                    continue;
                }
                else if (!p[2])  /* final .. */
                {
                    if (p > start)
                    {
                        p--;
                        while (p > start && p[-1] != '\\') p--;
                        if (p > start) p--;
                    }
                    *p = 0;
                    continue;
                }
                break;
            }
        }
        /* skip to the next component */
        comp = p;
        while (*p && *p != '\\') p++;
        if (*p == '\\')
        {
            /* remove trailing dots and spaces in intermediate dir name */
            trim = p;
            while (trim > comp && (trim[-1] == '.' || trim[-1] == ' ')) trim--;
            if (trim < p)
            {
                if (trim == comp)
                {
                    memmove( comp, p + 1, (wcslen(p + 1) + 1) * sizeof(WCHAR) );
                    p = comp;
                    continue;
                }
                memmove( trim, p, (wcslen(p) + 1) * sizeof(WCHAR) );
                p = trim + 1;
            }
            else p++;
        }
    }

    /* remove trailing spaces and dots (yes, Windows really does that, don't ask) */
    while (p > start && (p[-1] == ' ' || p[-1] == '.')) p--;
    *p = 0;
    return path;
}


/* from MSDN */
#define MAXIMUM_REPARSE_COUNT 63


static NTSTATUS resolve_absolute_reparse_point( const WCHAR *target, unsigned int target_len,
        OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name, const WCHAR *remainder, unsigned int remainder_len,
        char **unix_name, UINT disposition, BOOL open_reparse, unsigned int reparse_count )
{
    WCHAR *new_nt_name;
    char *new_unix_name;
    NTSTATUS status;

    TRACE( "target %s\n", debugstr_wn(target, target_len) );

    if (!target_len || target[0] != '\\') return STATUS_OBJECT_NAME_INVALID;

    /* glue together the target with the remainder of the path */

    if (!(new_nt_name = malloc( (target_len + 1 + remainder_len + 1) * sizeof(WCHAR) ))) return STATUS_NO_MEMORY;
    memcpy( new_nt_name, target, target_len * sizeof(WCHAR) );
    if (remainder_len)
    {
        if (new_nt_name[target_len - 1] != '\\')
            new_nt_name[target_len++] = '\\';
        memcpy( new_nt_name + target_len, remainder, remainder_len * sizeof(WCHAR) );
    }
    new_nt_name[target_len + remainder_len] = 0;

    free( nt_name->Buffer );
    nt_name->Buffer = new_nt_name;
    nt_name->Length = (target_len + remainder_len) * sizeof(WCHAR);
    nt_name->MaximumLength = nt_name->Length + sizeof(WCHAR);
    attr->RootDirectory = 0;
    attr->ObjectName = nt_name;

    status = nt_to_unix_file_name_no_root( attr, nt_name, &new_unix_name, disposition, open_reparse, reparse_count );
    if (!status || status == STATUS_NO_SUCH_FILE)
    {
        free( *unix_name );
        *unix_name = new_unix_name;
    }
    return status;
}


/* limited version of collapse_path() that only deals with . and .. elements
 * in relative symlinks */
static NTSTATUS collapse_relative_symlink( WCHAR *path, unsigned int len, unsigned int *ret_len,
                                           unsigned int *nt_pos, const char *unix_name, int *unix_len )
{
    const WCHAR *end = path + len;
    WCHAR *p, *start, *next;

    if (len && path[0] == '\\')
    {
        static const WCHAR deviceW[] = {'\\','D','e','v','i','c','e','\\'};
        if (len >= ARRAY_SIZE(deviceW) && !wcsnicmp( path, deviceW, ARRAY_SIZE(deviceW) ))
        {
            p = path + ARRAY_SIZE(deviceW);
            while (p < end && *p && *p != '\\') p++;
            if (p < end && *p == '\\') p++;
        }
        else if (len >= 4)
        {
            p = path + 4;
            while (p < end && *p && *p != '\\') p++;
            if (p < end && *p == '\\') p++;
        }
        else
        {
            p = path + len;
        }
    }
    else
    {
        p = path;
    }
    start = p;

    while (p < end)
    {
        if (*p == '.')
        {
            if (p + 1 == end) /* final . */
            {
                if (p > start) p--;
                end = p;
                continue;
            }
            else if (p[1] == '\\') /* .\ component */
            {
                next = p + 2;
                memmove( p, next, (end - next) * sizeof(WCHAR) );
                end -= 2;
                continue;
            }
            else if (p[1] == '.')
            {
                if (p + 2 == end) /* final .. */
                {
                    if (p == start) return STATUS_IO_REPARSE_DATA_INVALID;
                    p--;
                    while (p > start && p[-1] != '\\') p--;
                    if (p > start) p--;
                    end = p;
                    if (p - path < *nt_pos)
                    {
                        while (*unix_len && unix_name[*unix_len - 1] != '/') --*unix_len;
                        if (*unix_len) --*unix_len;
                        *nt_pos = p - path;
                    }
                    continue;
                }
                else if (p[2] == '\\') /* ..\ component */
                {
                    if (p == start) return STATUS_IO_REPARSE_DATA_INVALID;
                    next = p + 3;
                    p--;
                    while (p > start && p[-1] != '\\') p--;
                    memmove( p, next, (end - next) * sizeof(WCHAR) );
                    end -= (next - p);
                    if (p - path < *nt_pos)
                    {
                        while (*unix_len && unix_name[*unix_len - 1] != '/') --*unix_len;
                        if (*unix_len) --*unix_len;
                        *nt_pos = p - path;
                    }
                    continue;
                }
            }
        }

        /* skip to the next component */
        while (p < end && *p != '\\') p++;
        if (p < end) p++;
    }

    *ret_len = end - path;
    return STATUS_SUCCESS;
}


static NTSTATUS resolve_reparse_point( int fd, int root_fd, OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name,
        unsigned int nt_pos, unsigned int reparse_len, char **unix_name, int unix_len, int pos,
        UINT disposition, BOOL open_reparse, BOOL is_unix, unsigned int reparse_count )
{
    const WCHAR *name = attr->ObjectName->Buffer;
    unsigned int name_len = attr->ObjectName->Length / sizeof(WCHAR);
    const WCHAR *remainder = name + nt_pos + reparse_len;
    unsigned int remainder_len = name_len - (nt_pos + reparse_len);
    REPARSE_DATA_BUFFER *data;
    struct stat reparse_st;
    BOOL is_dir_link;
    NTSTATUS status;
    int size;

    if (reparse_count++ >= MAXIMUM_REPARSE_COUNT)
    {
        WARN( "too many reparse points\n" );
        return STATUS_REPARSE_POINT_NOT_RESOLVED;
    }

    if (fstat( fd, &reparse_st ) == -1)
        return errno_to_status( errno );
    is_dir_link = S_ISDIR(reparse_st.st_mode);

    if (!(data = malloc( MAXIMUM_REPARSE_DATA_BUFFER_SIZE ))) return STATUS_NO_MEMORY;

    if ((size = xattr_fget( fd, XATTR_REPARSE, data, MAXIMUM_REPARSE_DATA_BUFFER_SIZE )) < 0)
    {
        ERR( "failed to read: %s\n", strerror(errno) );
        free( data );
        return errno_to_status( errno );
    }

    TRACE( "size %d tag %#x\n", size, data->ReparseTag );

    if (size < (int)offsetof( REPARSE_DATA_BUFFER, GenericReparseBuffer ))
    {
        free( data );
        return STATUS_IO_REPARSE_DATA_INVALID;
    }

    switch (data->ReparseTag)
    {
    case IO_REPARSE_TAG_SYMLINK:
    {
        size_t hdr_size = offsetof( REPARSE_DATA_BUFFER, SymbolicLinkReparseBuffer.PathBuffer );
        size_t path_buf_len;
        USHORT sub_off, sub_len;
        const WCHAR *target;
        USHORT target_len;

        if ((size_t)size < hdr_size)
        {
            free( data );
            return STATUS_IO_REPARSE_DATA_INVALID;
        }
        path_buf_len = (size_t)size - hdr_size;
        sub_off = data->SymbolicLinkReparseBuffer.SubstituteNameOffset;
        sub_len = data->SymbolicLinkReparseBuffer.SubstituteNameLength;
        if (!sub_len || (sub_off & 1) || (sub_len & 1) || (size_t)sub_off + sub_len > path_buf_len)
        {
            free( data );
            return STATUS_IO_REPARSE_DATA_INVALID;
        }
        target = data->SymbolicLinkReparseBuffer.PathBuffer + sub_off / sizeof(WCHAR);
        target_len = sub_len / sizeof(WCHAR);

        if (data->SymbolicLinkReparseBuffer.Flags & SYMLINK_FLAG_RELATIVE)
        {
            unsigned int orig_nt_pos = nt_pos;
            unsigned int collapsed_len;
            WCHAR *new_nt_name;

            TRACE( "target %s\n", debugstr_wn(target, target_len) );

            if (!target_len)
            {
                free( data );
                return STATUS_IO_REPARSE_DATA_INVALID;
            }

            if (!(new_nt_name = malloc( (nt_pos + target_len + 1 + remainder_len + 1) * sizeof(WCHAR) )))
            {
                free( data );
                return STATUS_NO_MEMORY;
            }

            memcpy( new_nt_name, name, nt_pos * sizeof(WCHAR) );
            memcpy( new_nt_name + nt_pos, target, target_len * sizeof(WCHAR) );

            if ((status = collapse_relative_symlink( new_nt_name, nt_pos + target_len,
                                                     &collapsed_len, &nt_pos, *unix_name, &pos )))
            {
                if (status == STATUS_IO_REPARSE_DATA_INVALID && attr->RootDirectory)
                {
                    union
                    {
                        OBJECT_NAME_INFORMATION info;
                        char buf[2048];
                    } root_obj;
                    ULONG ret_len = 0;

                    if (!NtQueryObject( attr->RootDirectory, ObjectNameInformation, &root_obj, sizeof(root_obj), &ret_len ) &&
                        root_obj.info.Name.Length)
                    {
                        ULONG root_chars = root_obj.info.Name.Length / sizeof(WCHAR);
                        BOOL add_sep = (root_chars > 0 && root_obj.info.Name.Buffer[root_chars - 1] != '\\');
                        ULONG full_len = root_chars + (add_sep ? 1 : 0) + orig_nt_pos + target_len;
                        WCHAR *full_nt = malloc( (full_len + 1 + remainder_len + 1) * sizeof(WCHAR) );
                        unsigned int dummy_nt_pos = 0;
                        int dummy_unix_len = 0;

                        if (full_nt)
                        {
                            memcpy( full_nt, root_obj.info.Name.Buffer, root_chars * sizeof(WCHAR) );
                            if (add_sep) full_nt[root_chars++] = '\\';
                            memcpy( full_nt + root_chars, name, orig_nt_pos * sizeof(WCHAR) );
                            memcpy( full_nt + root_chars + orig_nt_pos, target, target_len * sizeof(WCHAR) );
                            full_nt[full_len] = 0;

                            status = collapse_relative_symlink( full_nt, full_len, &collapsed_len,
                                                                &dummy_nt_pos, "", &dummy_unix_len );
                            if (!status)
                            {
                                char *new_unix_name;

                                if (remainder_len)
                                {
                                    if (collapsed_len && full_nt[collapsed_len - 1] != '\\')
                                        full_nt[collapsed_len++] = '\\';
                                    memcpy( full_nt + collapsed_len, remainder, remainder_len * sizeof(WCHAR) );
                                }
                                if (collapsed_len + remainder_len >= 0x7fff)
                                {
                                    free( full_nt );
                                    free( new_nt_name );
                                    free( data );
                                    return STATUS_NAME_TOO_LONG;
                                }
                                full_nt[collapsed_len + remainder_len] = 0;

                                free( new_nt_name );
                                free( nt_name->Buffer );
                                nt_name->Buffer = full_nt;
                                nt_name->Length = (collapsed_len + remainder_len) * sizeof(WCHAR);
                                nt_name->MaximumLength = nt_name->Length + sizeof(WCHAR);
                                attr->RootDirectory = 0;
                                attr->ObjectName = nt_name;

                                status = nt_to_unix_file_name_no_root( attr, nt_name, &new_unix_name,
                                                                        disposition, open_reparse, reparse_count );
                                if (!status || status == STATUS_NO_SUCH_FILE)
                                {
                                    free( *unix_name );
                                    *unix_name = new_unix_name;
                                }
                                goto check_type;
                            }
                            free( full_nt );
                        }
                    }
                }
                free( new_nt_name );
                free( data );
                return status;
            }

            if (remainder_len)
            {
                if (collapsed_len && new_nt_name[collapsed_len - 1] != '\\')
                    new_nt_name[collapsed_len++] = '\\';
                memcpy( new_nt_name + collapsed_len, remainder, remainder_len * sizeof(WCHAR) );
            }
            if (collapsed_len + remainder_len >= 0x7fff)
            {
                free( new_nt_name );
                free( data );
                return STATUS_NAME_TOO_LONG;
            }
            new_nt_name[collapsed_len + remainder_len] = 0;

            free( nt_name->Buffer );
            nt_name->Buffer = new_nt_name;
            nt_name->Length = (collapsed_len + remainder_len) * sizeof(WCHAR);
            nt_name->MaximumLength = nt_name->Length + sizeof(WCHAR);
            attr->ObjectName = nt_name;

            status = lookup_unix_name( root_fd, attr, nt_name, nt_pos, unix_name, unix_len, pos,
                                       disposition, open_reparse, is_unix, reparse_count );
        }
        else
        {
            status = resolve_absolute_reparse_point( target, target_len, attr, nt_name,
                                                     remainder, remainder_len, unix_name,
                                                     disposition, open_reparse, reparse_count );
        }
        goto check_type;
    }

    case IO_REPARSE_TAG_MOUNT_POINT:
    {
        size_t hdr_size = offsetof( REPARSE_DATA_BUFFER, MountPointReparseBuffer.PathBuffer );
        size_t path_buf_len;
        USHORT sub_off, sub_len;
        const WCHAR *target;
        USHORT target_len;

        if ((size_t)size < hdr_size)
        {
            free( data );
            return STATUS_IO_REPARSE_DATA_INVALID;
        }
        path_buf_len = (size_t)size - hdr_size;
        sub_off = data->MountPointReparseBuffer.SubstituteNameOffset;
        sub_len = data->MountPointReparseBuffer.SubstituteNameLength;
        if (!sub_len || (sub_off & 1) || (sub_len & 1) || (size_t)sub_off + sub_len > path_buf_len)
        {
            free( data );
            return STATUS_IO_REPARSE_DATA_INVALID;
        }
        target = data->MountPointReparseBuffer.PathBuffer + sub_off / sizeof(WCHAR);
        target_len = sub_len / sizeof(WCHAR);

        status = resolve_absolute_reparse_point( target, target_len, attr, nt_name, remainder, remainder_len,
                                                 unix_name, disposition, open_reparse, reparse_count );
        goto check_type;
    }

    default:
        if (!IsReparseTagDirectory(data->ReparseTag))
        {
            status = STATUS_IO_REPARSE_TAG_NOT_HANDLED;
            break;
        }

        if (!remainder_len)
        {
            if (disposition == FILE_CREATE) status = STATUS_OBJECT_NAME_COLLISION;
            else
            {
                if (reparse_len && name[nt_pos + reparse_len - 1] == '\\') strcat( *unix_name, "/" );
                status = STATUS_SUCCESS;
            }
        }
        else
        {
            pos += strlen( *unix_name + pos );
            status = lookup_unix_name( root_fd, attr, nt_name, nt_pos + reparse_len, unix_name,
                                       unix_len, pos, disposition, open_reparse, is_unix, reparse_count );
        }
        break;
    }

    free( data );
    return status;

check_type:
    if (status == STATUS_SUCCESS && !remainder_len)
    {
        struct stat target_st;
        int target_root = attr->RootDirectory ? root_fd : AT_FDCWD;
        if (!fstatat( target_root, *unix_name, &target_st, 0 ))
        {
            if (is_dir_link && !S_ISDIR(target_st.st_mode))
                status = STATUS_NOT_A_DIRECTORY;
            else if (!is_dir_link && S_ISDIR(target_st.st_mode))
                status = STATUS_FILE_IS_A_DIRECTORY;
        }
    }
    free( data );
    return status;
}


/***********************************************************************
 *           find_drive_nt_root
 */
static NTSTATUS find_drive_nt_root( char *unix_name, unsigned int len,
                                    WCHAR **nt_name, UINT disposition )
{
    unsigned int i, pos, lenW;
    WCHAR *buffer;
    NTSTATUS status = STATUS_SUCCESS;
    struct stat st;
    struct file_identity info[MAX_DOS_DRIVES];

    *nt_name = NULL;

    /* get device and inode of all drives */
    if (!get_drives_info( info )) return STATUS_OBJECT_PATH_NOT_FOUND;

    /* strip off trailing slashes */
    while (len > 1 && unix_name[len - 1] == '/') len--;
    unix_name[len] = 0;

    for (pos = len; pos; pos = remove_last_component( unix_name, pos ))
    {
        char prev = unix_name[pos];
        unix_name[pos] = 0;
        if (stat( unix_name, &st ))
        {
            if (pos < len) return STATUS_OBJECT_PATH_NOT_FOUND;
            if (disposition == FILE_OPEN || disposition == FILE_OVERWRITE)
                return STATUS_OBJECT_NAME_NOT_FOUND;
            status = STATUS_NO_SUCH_FILE;
            continue;
        }
        unix_name[pos] = prev;
        if (!S_ISDIR( st.st_mode )) continue;

        /* find the drive */
        for (i = 0; i < MAX_DOS_DRIVES; i++)
        {
            if (info[i].dev != st.st_dev || info[i].ino != st.st_ino) continue;
            while (pos < len && unix_name[pos] == '/') pos++;
            len -= pos;
            buffer = malloc( (len + ARRAY_SIZE(dos_prefixW) + 1) * sizeof(WCHAR) );
            if (!buffer) return STATUS_NO_MEMORY;
            memcpy( buffer, dos_prefixW, sizeof(dos_prefixW) );
            buffer[4] += i;
            lenW = ARRAY_SIZE(dos_prefixW);
            lenW += ntdll_umbstowcs( unix_name + pos, len, buffer + lenW, len );
            buffer[lenW] = 0;
            *nt_name = collapse_path( buffer );
            return status;
        }
        if (pos <= 1) break;
    }
    return status;
}


/******************************************************************
 *           unix_to_nt_file_name
 */
NTSTATUS unix_to_nt_file_name( const char *unix_name, WCHAR **nt, UINT disposition )
{
    NTSTATUS status;
    WCHAR *buffer;
    ULONG len = strlen(unix_name) + 1;
    char *name = strdup( unix_name );

    *nt = NULL;
    if (!name) return STATUS_NO_MEMORY;
    status = find_drive_nt_root( name, len - 1, &buffer, disposition );
    free( name );
    if (status && status != STATUS_NO_SUCH_FILE) return status;

    if (!buffer)  /* conversion failed, return \\?\unix path */
    {
        if (!(buffer = malloc( sizeof(unix_prefixW) + len * sizeof(WCHAR) ))) return STATUS_NO_MEMORY;
        memcpy( buffer, unix_prefixW, sizeof(unix_prefixW) );
        ntdll_umbstowcs( unix_name, len, buffer + ARRAY_SIZE(unix_prefixW), len );
        collapse_path( buffer );
    }

    *nt = buffer;
    return status;
}


/******************************************************************
 *           ntdll_get_dos_file_name
 */
NTSTATUS ntdll_get_dos_file_name( const char *unix_name, WCHAR **dos, UINT disposition )
{
    WCHAR *buffer;
    NTSTATUS status = unix_to_nt_file_name( unix_name, &buffer, disposition );

    if (buffer)
    {
        if (buffer[5] == ':') memmove( buffer, buffer + 4, (wcslen(buffer + 4) + 1) * sizeof(WCHAR) );
        else buffer[1] = '\\';
    }
    *dos = buffer;
    return status;
}


/* remove trailing backslash from NT name; helper for get_nt_and_unix_names */
static void remove_trailing_backslash( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name )
{
    UNICODE_STRING *obj_name = attr->ObjectName;
    ULONG len = obj_name->Length / sizeof(WCHAR);

    if (!len || obj_name->Buffer[len - 1] != '\\') return;
    if (!attr->RootDirectory)
    {
        ULONG i, count = 0;
        for (i = 0; i < len; i++) if (obj_name->Buffer[i] == '\\') count++;
        if (count <= 3) return;
    }
    if (obj_name != nt_name)  /* not already redirected, make a copy */
    {
        nt_name->Length = nt_name->MaximumLength = obj_name->Length;
        if (!(nt_name->Buffer = malloc( nt_name->MaximumLength ))) return;
        memcpy( nt_name->Buffer, obj_name->Buffer, nt_name->Length );
        attr->ObjectName = nt_name;
    }

    nt_name->Length -= sizeof(WCHAR);
    nt_name->Buffer[len - 1] = 0;
}

/***********************************************************************
 *           get_nt_and_unix_names
 *
 * Get the true NT name (potentially after wow64 redirection) and the
 * Unix name to open a file.
 *
 * If disposition is not FILE_OPEN or FILE_OVERWRITE, the last path
 * element doesn't have to exist; in that case STATUS_NO_SUCH_FILE is
 * returned, but the names are still filled in properly.
 *
 * nt_name.Buffer and unix_name must be freed by caller in all cases.
 */
NTSTATUS get_nt_and_unix_names( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name,
                                char **unix_name_ret, UINT disposition, BOOL open_reparse )
{
    ULONG lenA, lenW = attr->ObjectName->Length / sizeof(WCHAR);
    UNICODE_STRING *orig = attr->ObjectName;
    NTSTATUS status;

    nt_name->Buffer = NULL;
    *unix_name_ret = NULL;

    if (!attr->RootDirectory && lenW > ARRAY_SIZE(unix_prefixW) &&
        !wcsncmp( attr->ObjectName->Buffer, unix_prefixW, ARRAY_SIZE(unix_prefixW) ))
    {
        const WCHAR *name = attr->ObjectName->Buffer + ARRAY_SIZE(unix_prefixW);
        char *unix_name;
        WCHAR *buffer;
        int ret;
        ULONG i;

        lenW -= ARRAY_SIZE(unix_prefixW);
        unix_name = malloc( lenW * 3 + 1 );
        if (!unix_name) return STATUS_NO_MEMORY;
        ret = ntdll_wcstoumbs( name, lenW, unix_name, lenW * 3, TRUE );
        if (ret < 0)
        {
            lenA = ntdll_wcstoumbs( name, lenW, unix_name, lenW * 3, FALSE );
            unix_name[lenA] = 0;
            for (i = 0; i < lenA; i++) if (unix_name[i] == '\\') unix_name[i] = '/';
            if (wine_needs_win_names_path( unix_name ))
            {
                free( unix_name );
                return STATUS_OBJECT_NAME_INVALID;
            }
        }
        else
        {
            lenA = (ULONG)ret;
            unix_name[lenA] = 0;
            for (i = 0; i < lenA; i++) if (unix_name[i] == '\\') unix_name[i] = '/';
        }

        if (wine_needs_win_names_path( unix_name ))
        {
            const char *p = unix_name;
            BOOL in_win_fs = wine_needs_win_names_path( "/" );
            while (*p)
            {
                const char *comp;
                size_t clen;
                while (*p == '/') p++;
                if (!*p) break;
                comp = p;
                while (*p && *p != '/') p++;
                clen = (size_t)(p - comp);
                if (!in_win_fs && comp > unix_name)
                {
                    size_t prefix_len = (size_t)(comp - unix_name);
                    if (prefix_len > 1 && unix_name[prefix_len - 1] == '/') prefix_len--;
                    if (prefix_len < PATH_MAX)
                    {
                        char parent[PATH_MAX];
                        memcpy( parent, unix_name, prefix_len );
                        parent[prefix_len] = 0;
                        in_win_fs = wine_needs_win_names_path( parent );
                    }
                }
                if (in_win_fs &&
                    !(clen == 1 && comp[0] == '.') &&
                    !(clen == 2 && comp[0] == '.' && comp[1] == '.') &&
                    !wine_is_valid_ntfs_component_a( comp, clen ))
                {
                    free( unix_name );
                    return STATUS_OBJECT_NAME_INVALID;
                }
            }
        }

        *unix_name_ret = unix_name;
        status = find_drive_nt_root( unix_name, lenA, &buffer, disposition );
        if (buffer)
        {
            init_unicode_string( nt_name, buffer );
            attr->ObjectName = nt_name;
        }
    }
    else
    {
#ifndef _WIN64
        get_redirect( attr, nt_name );
#endif
        status = nt_to_unix_file_name( attr, nt_name, unix_name_ret, disposition, open_reparse );
    }

    if (!status || status == STATUS_NO_SUCH_FILE)
    {
        remove_trailing_backslash( attr, nt_name );
        TRACE( "%s -> ret %x nt %s unix %s\n", debugstr_us(orig),
               status, debugstr_us(attr->ObjectName), debugstr_a(*unix_name_ret) );
    }
    else TRACE( "%s -> ret %x\n", debugstr_us(orig), status );
    return status;
}


/***********************************************************************
 *           get_full_path
 *
 * Simplified version of RtlGetFullPathName_U.
 */
NTSTATUS get_full_path( char *name, const WCHAR *curdir, UNICODE_STRING *nt_name )
{
    WCHAR *ret;
    ULONG prefix_len, len = max( ARRAY_SIZE(unix_prefixW), wcslen(curdir) ) + strlen(name) + 1;

    /* special case for Unix file name */
    if (name[0] == '/' && !find_drive_nt_root( name, strlen(name), &ret, FILE_OPEN ) && ret) goto done;

    if (!(ret = malloc( len * sizeof(WCHAR) ))) return STATUS_NO_MEMORY;

    if (IS_SEPARATOR(name[0]) && name[1] == '?' && name[2] == '?' && IS_SEPARATOR(name[3]))  /* \??\ */
    {
        prefix_len = 0;
    }
    else if (IS_SEPARATOR(name[0]) && IS_SEPARATOR(name[1]))  /* \\ prefix */
    {
        if ((name[2] == '.' || name[2] == '?') && IS_SEPARATOR(name[3])) /* \\?\ device */
        {
            name += 4;
            memcpy( ret, nt_prefixW, sizeof(nt_prefixW) );
            prefix_len = ARRAY_SIZE(nt_prefixW);
        }
        else  /* UNC path */
        {
            name += 2;
            memcpy( ret, unc_prefixW, sizeof(unc_prefixW) );
            prefix_len = ARRAY_SIZE(unc_prefixW);
        }
    }
    else if (name[0] == '/') /* Unix path */
    {
        /* if we got here, there is no DOS drive */
        memcpy( ret, unix_prefixW, sizeof(unix_prefixW) );
        prefix_len = ARRAY_SIZE(unix_prefixW);
    }
    else if (name[0] == '\\')  /* absolute path */
    {
        memcpy( ret, dos_prefixW, sizeof(dos_prefixW) );
        prefix_len = ARRAY_SIZE(dos_prefixW);
        ret[4] = curdir[4];
    }
    else if (name[0] && name[1] == ':')  /* drive letter */
    {
        memcpy( ret, dos_prefixW, sizeof(dos_prefixW) );
        prefix_len = ARRAY_SIZE(dos_prefixW);
        ret[4] = towupper(name[0]);
        name += 2;
    }
    else  /* relative path */
    {
        prefix_len = wcslen( curdir );
        memcpy( ret, curdir, prefix_len * sizeof(WCHAR) );
    }

    ntdll_umbstowcs( name, strlen(name) + 1, ret + prefix_len, len - prefix_len );
    collapse_path( ret );
 done:
    init_unicode_string( nt_name, ret );
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           get_nt_path
 *
 * Simplified version of RtlDosPathNameToNtPathName_U.
 */
NTSTATUS get_nt_path( const WCHAR *name, UNICODE_STRING *nt_name )
{
    ULONG len = wcslen( name );
    WCHAR *ret, *p;

    nt_name->Buffer = NULL;
    if (!(ret = p = malloc( (len + 8) * sizeof(WCHAR) ))) return STATUS_NO_MEMORY;

    if (name[0] == '\\' && name[1] == '\\')
    {
        if ((name[2] == '.' || name[2] == '?') && name[3] == '\\')
        {
            memcpy( p, nt_prefixW, sizeof(nt_prefixW) );
            p += ARRAY_SIZE( nt_prefixW );
            name += 4;
        }
        else
        {
            memcpy( p, unc_prefixW, sizeof(unc_prefixW) );
            p += ARRAY_SIZE( unc_prefixW );
            name += 2;
        }
    }
    else if (wcsncmp( name, nt_prefixW, ARRAY_SIZE(nt_prefixW) ))
    {
        memcpy( p, nt_prefixW, sizeof(nt_prefixW) );
        p += ARRAY_SIZE( nt_prefixW );
    }
    wcscpy( p, name );
    collapse_path( ret );
    init_unicode_string( nt_name, ret );
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           ntdll_get_unix_file_name
 */
NTSTATUS ntdll_get_unix_file_name( const WCHAR *dos, char **unix_name, UINT disposition )
{
    UNICODE_STRING nt_name, true_nt_name;
    OBJECT_ATTRIBUTES attr;
    char *buffer = NULL;
    NTSTATUS status = get_nt_path( dos, &nt_name );

    if (status) return status;
    InitializeObjectAttributes( &attr, &nt_name, 0, 0, NULL );
    status = get_nt_and_unix_names( &attr, &true_nt_name, &buffer, disposition, FALSE );
    free( nt_name.Buffer );
    free( true_nt_name.Buffer );

    if (!status || status == STATUS_NO_SUCH_FILE)
    {
        /* remove dosdevices prefix for z: drive if it points to the Unix root */
        if (!strncmp( buffer, config_dir, strlen(config_dir) ) &&
            !strncmp( buffer + strlen(config_dir), "/dosdevices/z:/", 15 ))
        {
            struct stat st1, st2;
            BOOL is_root;
            char *p = buffer + strlen(config_dir) + 14;
            *p = 0;
            is_root = !stat( buffer, &st1 ) && !stat( "/", &st2 ) &&
                      st1.st_dev == st2.st_dev && st1.st_ino == st2.st_ino;
            *p = '/';
            if (is_root) memmove( buffer, p, strlen(p) + 1 );
        }
        *unix_name = buffer;
    }
    else free( buffer );

    return status;
}


NTSTATUS ntdll_unmount_device( int fd, char *mount_point )
{
    NTSTATUS status;
    struct stat st;
#ifdef __APPLE__
    static char diskutil[] = "diskutil";
    static char unmount[] = "unmount";
    char *argv[4] = {diskutil, unmount, mount_point, NULL};
#else
    static char umount[] = "umount";
    char *argv[3] = {umount, mount_point, NULL};
#endif

    if (fstat( fd, &st ) == -1)
        return STATUS_INVALID_PARAMETER;

    SERVER_START_REQ( unmount_device )
    {
        req->dev = st.st_rdev;
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    if (!mount_point)
        return status;

    __wine_unix_spawnvp( argv, TRUE );

#ifdef linux
    /* umount will fail to release the loop device since we still have a
     * handle to it, so we release it here */
    if (major( st.st_rdev ) == LOOP_MAJOR)
        ioctl( fd, 0x4c01 /* LOOP_CLR_FD */, 0 );
#endif
    /* Add in a small delay. Without this subsequent tasks like
     * IOCTL_STORAGE_EJECT_MEDIA might fail. */
    usleep( 100000 );

    return status;
}


/******************************************************************************
 *              open_unix_file
 *
 * Helper for NtCreateFile that takes a Unix path.
 */
NTSTATUS open_unix_file( HANDLE *handle, const char *unix_name, ACCESS_MASK access,
                         OBJECT_ATTRIBUTES *attr, ULONG attributes, ULONG sharing, ULONG disposition,
                         ULONG options, void *ea_buffer, ULONG ea_length )
{
    struct object_attributes *objattr;
    unsigned int status;
    data_size_t len;

    if ((status = wine_server_alloc_object_attributes( attr, &objattr, &len ))) return status;

    SERVER_START_REQ( create_file )
    {
        req->access     = access;
        req->sharing    = sharing;
        req->create     = disposition;
        req->options    = options;
        req->attrs      = attributes;
        wine_server_add_data( req, objattr, len );
        wine_server_add_data( req, unix_name, strlen(unix_name) );
        status = wine_server_call( req );
        *handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;
    free( objattr );
    return status;
}


/******************************************************************************
 *              NtCreateFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateFile( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                              IO_STATUS_BLOCK *io, LARGE_INTEGER *alloc_size,
                              ULONG attributes, ULONG sharing, ULONG disposition,
                              ULONG options, void *ea_buffer, ULONG ea_length )
{
    OBJECT_ATTRIBUTES new_attr;
    UNICODE_STRING nt_name = {0};
    HANDLE local_handle = 0;
    char *unix_name = NULL;
    BOOL name_hidden = FALSE;
    BOOL created = FALSE;
    unsigned int status;
    unsigned int oplock_count;

    TRACE( "handle=%p access=%08x name=%s objattr=%08x root=%p sec=%p io=%p alloc_size=%p "
           "attr=%08x sharing=%08x disp=%d options=%08x ea=%p.0x%08x\n",
           handle, access,
           (attr && virtual_check_buffer_for_read( attr, sizeof(*attr) ) &&
            attr->ObjectName && virtual_check_buffer_for_read( attr->ObjectName, sizeof(*attr->ObjectName) ) &&
            (!attr->ObjectName->Length ||
             (attr->ObjectName->Buffer && virtual_check_buffer_for_read( attr->ObjectName->Buffer, attr->ObjectName->Length )))) ?
           debugstr_us(attr->ObjectName) : "(invalid)",
           (attr && virtual_check_buffer_for_read( attr, sizeof(*attr) )) ? attr->Attributes : 0,
           (attr && virtual_check_buffer_for_read( attr, sizeof(*attr) )) ? attr->RootDirectory : NULL,
           (attr && virtual_check_buffer_for_read( attr, sizeof(*attr) )) ? attr->SecurityDescriptor : NULL,
           io, alloc_size, attributes, sharing, disposition, options, ea_buffer, ea_length );

    /* 10-stage pre-dispatch validation (*handle & *io untouched on any failure) */
    if (sharing & ~(FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)) return STATUS_INVALID_PARAMETER;
    if (attributes & 0xFFA50048) return STATUS_INVALID_PARAMETER;
    if (disposition > FILE_MAXIMUM_DISPOSITION) return STATUS_INVALID_PARAMETER;
    if (options & 0xEF000000) return STATUS_INVALID_PARAMETER;
    if ((options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) ==
        (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT))
        return STATUS_INVALID_PARAMETER;
    if ((options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) && !(access & SYNCHRONIZE))
        return STATUS_INVALID_PARAMETER;
    if ((options & FILE_DELETE_ON_CLOSE) && !(access & DELETE))
        return STATUS_INVALID_PARAMETER;
    if ((options & FILE_DIRECTORY_FILE) && (options & FILE_NON_DIRECTORY_FILE))
        return STATUS_INVALID_PARAMETER;
    if (options & FILE_DIRECTORY_FILE)
    {
        if (options & 0xEF5C0ACC) return STATUS_INVALID_PARAMETER;
        if (disposition != FILE_OPEN && disposition != FILE_CREATE && disposition != FILE_OPEN_IF)
            return STATUS_INVALID_PARAMETER;
    }
    oplock_count = !!(options & FILE_COMPLETE_IF_OPLOCKED) +
                   !!(options & 0x00010000 /* FILE_OPEN_REQUIRING_OPLOCK */) +
                   !!(options & FILE_RESERVE_OPFILTER);
    if (oplock_count > 1) return STATUS_INVALID_PARAMETER;
    if ((options & FILE_NO_INTERMEDIATE_BUFFERING) && (access & FILE_APPEND_DATA))
        return STATUS_INVALID_PARAMETER;

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!handle || !io || !attr) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_write_unchecked( handle, sizeof(*handle) );
            probe_write_unchecked( io, sizeof(*io) );
            probe_read_unchecked( attr, sizeof(*attr) );
            if (attr->Length != sizeof(*attr))
                probe_status = STATUS_INVALID_PARAMETER;
            else if (!attr->ObjectName)
                probe_status = STATUS_OBJECT_NAME_INVALID;
            else
            {
                probe_read_unchecked( attr->ObjectName, sizeof(*attr->ObjectName) );
                if (attr->ObjectName->Length & 1)
                    probe_status = STATUS_OBJECT_NAME_INVALID;
                else if (attr->ObjectName->Length)
                {
                    if (!attr->ObjectName->Buffer)
                        probe_status = STATUS_ACCESS_VIOLATION;
                    else
                        probe_read_unchecked( attr->ObjectName->Buffer, attr->ObjectName->Length );
                }
            }
            if (!probe_status && alloc_size)
            {
                if ((ULONG_PTR)alloc_size & 3)
                    probe_status = STATUS_DATATYPE_MISALIGNMENT;
                else
                {
                    probe_read_unchecked( alloc_size, sizeof(*alloc_size) );
                    if (alloc_size->QuadPart < 0)
                        probe_status = STATUS_INVALID_PARAMETER;
                }
            }
            if (!probe_status && ea_length)
            {
                if (!ea_buffer)
                    probe_status = STATUS_ACCESS_VIOLATION;
                else
                    probe_read_unchecked( ea_buffer, ea_length );
            }
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }
    if (alloc_size) FIXME( "alloc_size not supported\n" );
    if (ea_length)
    {
        ULONG ea_err = 0;
        if (validate_ea_buffer( ea_buffer, ea_length, &ea_err ))
        {
            io->Status = STATUS_EA_LIST_INCONSISTENT;
            io->Information = ea_err;
            return STATUS_EA_LIST_INCONSISTENT;
        }
    }

    new_attr = *attr;
    if (options & FILE_OPEN_BY_FILE_ID)
    {
        status = file_id_to_unix_file_name( &new_attr, &unix_name, &nt_name );
        if (!status) new_attr.ObjectName = &nt_name;
    }
    else status = get_nt_and_unix_names( &new_attr, &nt_name, &unix_name, disposition,
                                         options & FILE_OPEN_REPARSE_POINT );

    if (status == STATUS_BAD_DEVICE_TYPE)
    {
        status = server_open_file_object( &local_handle, access, &new_attr, sharing, options );
        if (status == STATUS_SUCCESS)
        {
            *handle = local_handle;
            io->Information = FILE_OPENED;
            io->Status = STATUS_SUCCESS;
        }
        else *handle = 0;
        goto done;
    }

    if (status == STATUS_NO_SUCH_FILE && disposition != FILE_OPEN && disposition != FILE_OVERWRITE)
    {
        created = TRUE;
        status = STATUS_SUCCESS;
    }

    if (status == STATUS_SUCCESS)
    {
        if (!created && !new_attr.RootDirectory &&
            (disposition == FILE_SUPERSEDE || disposition == FILE_OVERWRITE || disposition == FILE_OVERWRITE_IF))
        {
            struct stat exist_st;
            ULONG exist_attr = 0;
            if (!get_file_info( unix_name, &exist_st, &exist_attr, NULL ) && !S_ISDIR(exist_st.st_mode))
            {
                if (((exist_attr & FILE_ATTRIBUTE_HIDDEN) && !(attributes & FILE_ATTRIBUTE_HIDDEN)) ||
                    ((exist_attr & FILE_ATTRIBUTE_SYSTEM) && !(attributes & FILE_ATTRIBUTE_SYSTEM)))
                {
                    status = STATUS_ACCESS_DENIED;
                    goto done;
                }
            }
        }
        name_hidden = is_hidden_file( unix_name );
        status = open_unix_file( &local_handle, unix_name, access, &new_attr, attributes,
                                 sharing, disposition, options, ea_buffer, ea_length );
    }
    else WARN( "%s not found (%x)\n", debugstr_us(attr->ObjectName), status );

    if (status == STATUS_SUCCESS)
    {
        *handle = local_handle;
        if (created) io->Information = FILE_CREATED;
        else switch(disposition)
        {
        case FILE_SUPERSEDE:
            io->Information = FILE_SUPERSEDED;
            break;
        case FILE_CREATE:
            io->Information = FILE_CREATED;
            break;
        case FILE_OPEN:
        case FILE_OPEN_IF:
            io->Information = FILE_OPENED;
            break;
        case FILE_OVERWRITE:
        case FILE_OVERWRITE_IF:
            io->Information = FILE_OVERWRITTEN;
            break;
        }

        if (io->Information == FILE_CREATED)
            dir_case_cache_invalidate_parent_path( new_attr.RootDirectory, unix_name );

        if (io->Information == FILE_CREATED ||
            io->Information == FILE_OVERWRITTEN ||
            io->Information == FILE_SUPERSEDED)
        {
            ULONG eff_attr = attributes & ~FILE_ATTRIBUTE_NORMAL;
            BOOL need_post_create = (io->Information == FILE_OVERWRITTEN ||
                                     io->Information == FILE_SUPERSEDED ||
                                     name_hidden ||
                                     (eff_attr & (XATTR_ATTRIBS_MASK & ~FILE_ATTRIBUTE_ARCHIVE)) ||
                                     ((options & FILE_DIRECTORY_FILE) && (eff_attr & FILE_ATTRIBUTE_ARCHIVE)));

            if (need_post_create)
            {
                int fd, needs_close;

                if (!server_get_unix_fd( *handle, 0, &fd, &needs_close, NULL, NULL ))
                {
                    struct stat created_st;
                    if (!fstat( fd, &created_st ))
                    {
                        if (!S_ISDIR(created_st.st_mode))
                        {
                            eff_attr |= FILE_ATTRIBUTE_ARCHIVE;
                            if (io->Information == FILE_OVERWRITTEN || io->Information == FILE_SUPERSEDED)
                                fd_set_file_info( fd, eff_attr, TRUE );
                            else if ((eff_attr & (XATTR_ATTRIBS_MASK & ~FILE_ATTRIBUTE_ARCHIVE)) || name_hidden)
                            {
                                if (fd_set_dos_attrib_dev( fd, created_st.st_dev, eff_attr, TRUE ) == -1 && errno != ENOTSUP)
                                    WARN( "Failed to set extended attribute " SAMBA_XATTR_DOS_ATTRIB ". errno %d (%s)",
                                          errno, strerror( errno ) );
                            }
                        }
                        else if ((eff_attr & XATTR_ATTRIBS_MASK) || name_hidden)
                        {
                            if (fd_set_dos_attrib_dev( fd, created_st.st_dev, eff_attr, TRUE ) == -1 && errno != ENOTSUP)
                                WARN( "Failed to set extended attribute " SAMBA_XATTR_DOS_ATTRIB ". errno %d (%s)",
                                      errno, strerror( errno ) );
                        }
                    }
                    if (needs_close) close( fd );
                }
            }
        }
        io->Status = STATUS_SUCCESS;
    }
    else if (status == STATUS_TOO_MANY_OPENED_FILES)
    {
        static int once;
        if (!once++) ERR_(winediag)( "Too many open files, ulimit -n probably needs to be increased\n" );
    }

 done:
    free( unix_name );
    free( nt_name.Buffer );
    return status;
}


/******************************************************************************
 *              NtOpenFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenFile( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                            IO_STATUS_BLOCK *io, ULONG sharing, ULONG options )
{
    return NtCreateFile( handle, access, attr, io, NULL, 0, sharing, FILE_OPEN, options, NULL, 0 );
}


/******************************************************************************
 *		NtCreateMailslotFile    (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateMailslotFile( HANDLE *handle, ULONG access, OBJECT_ATTRIBUTES *attr,
                                      IO_STATUS_BLOCK *io, ULONG options, ULONG quota, ULONG msg_size,
                                      LARGE_INTEGER *timeout )
{
    unsigned int status;
    data_size_t len;
    struct object_attributes *objattr;
    HANDLE local_handle = 0;

    TRACE( "%p %08x %p %p %08x %08x %08x %p\n",
           handle, access, attr, io, options, quota, msg_size, timeout );

    if (!handle || !virtual_check_buffer_for_write( handle, sizeof(*handle) ))
        return STATUS_ACCESS_VIOLATION;
    if (!probe_iosb_for_write( io ))
        return STATUS_ACCESS_VIOLATION;
    if (!attr) return STATUS_INVALID_PARAMETER;
    if (!virtual_check_buffer_for_read( attr, sizeof(*attr) ))
        return STATUS_ACCESS_VIOLATION;
    if (timeout)
    {
        if ((ULONG_PTR)timeout & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( timeout, sizeof(*timeout) ))
            return STATUS_ACCESS_VIOLATION;
    }
    if ((status = wine_server_alloc_object_attributes( attr, &objattr, &len ))) return status;

    SERVER_START_REQ( create_mailslot )
    {
        req->access       = access;
        req->options      = options;
        req->max_msgsize  = msg_size;
        req->read_timeout = timeout ? timeout->QuadPart : -1;
        wine_server_add_data( req, objattr, len );
        if (!(status = wine_server_call( req ))) local_handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;

    free( objattr );
    if (!status)
    {
        *handle = local_handle;
        io->Status = STATUS_SUCCESS;
        io->Information = FILE_CREATED;
    }
    else *handle = 0;
    return status;
}


/******************************************************************
 *		NtCreateNamedPipeFile    (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateNamedPipeFile( HANDLE *handle, ULONG access, OBJECT_ATTRIBUTES *attr,
                                       IO_STATUS_BLOCK *io, ULONG sharing, ULONG dispo, ULONG options,
                                       ULONG pipe_type, ULONG read_mode, ULONG completion_mode,
                                       ULONG max_inst, ULONG inbound_quota, ULONG outbound_quota,
                                       LARGE_INTEGER *timeout )
{
    unsigned int status;
    data_size_t len;
    struct object_attributes *objattr;
    HANDLE local_handle = 0;
    ULONG_PTR info = 0;

    if (timeout)
    {
        if ((ULONG_PTR)timeout & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( timeout, sizeof(*timeout) ))
            return STATUS_ACCESS_VIOLATION;
    }
    if (pipe_type > 1 || read_mode > 1 || completion_mode > 1 || !max_inst)
        return STATUS_INVALID_PARAMETER;
    if (!pipe_type && read_mode)
        return STATUS_INVALID_PARAMETER;
    if (!handle || !virtual_check_buffer_for_write( handle, sizeof(*handle) ))
        return STATUS_ACCESS_VIOLATION;
    if (!probe_iosb_for_write( io ))
        return STATUS_ACCESS_VIOLATION;
    if (!attr) return STATUS_INVALID_PARAMETER;
    if (!virtual_check_buffer_for_read( attr, sizeof(*attr) ))
        return STATUS_ACCESS_VIOLATION;

    TRACE( "(%p %x %s %p %x %d %x %d %d %d %d %d %d %p)\n",
           handle, access, debugstr_us(attr->ObjectName), io, sharing, dispo,
           options, pipe_type, read_mode, completion_mode, max_inst,
           inbound_quota, outbound_quota, timeout );

    /* assume we only get relative timeout */
    if (timeout && timeout->QuadPart > 0) FIXME( "Wrong time %s\n", wine_dbgstr_longlong(timeout->QuadPart) );

    if ((status = wine_server_alloc_object_attributes( attr, &objattr, &len ))) return status;

    SERVER_START_REQ( create_named_pipe )
    {
        req->access  = access;
        req->options = options;
        req->sharing = sharing;
        req->flags =
            (pipe_type ? NAMED_PIPE_MESSAGE_STREAM_WRITE   : 0) |
            (read_mode ? NAMED_PIPE_MESSAGE_STREAM_READ    : 0) |
            (completion_mode ? NAMED_PIPE_NONBLOCKING_MODE : 0);
        req->disposition  = dispo;
        req->maxinstances = max_inst;
        req->outsize = outbound_quota;
        req->insize  = inbound_quota;
        req->timeout = timeout ? timeout->QuadPart : 0ULL;
        wine_server_add_data( req, objattr, len );
        if (!(status = wine_server_call( req )))
        {
            local_handle = wine_server_ptr_handle( reply->handle );
            info = reply->created ? FILE_CREATED : FILE_OPENED;
        }
    }
    SERVER_END_REQ;

    free( objattr );
    if (!status)
    {
        *handle = local_handle;
        io->Information = info;
        io->Status = STATUS_SUCCESS;
    }
    else *handle = 0;
    return status;
}


/******************************************************************
 *              NtDeleteFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtDeleteFile( OBJECT_ATTRIBUTES *attr )
{
    HANDLE handle;
    NTSTATUS status;
    char *unix_name;
    UNICODE_STRING nt_name;
    OBJECT_ATTRIBUTES new_attr = *attr;

    if (!(status = get_nt_and_unix_names( &new_attr, &nt_name, &unix_name, FILE_OPEN, FALSE )))
    {
        if (!(status = open_unix_file( &handle, unix_name, GENERIC_READ | GENERIC_WRITE | DELETE, &new_attr,
                                       0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_OPEN,
                                       FILE_DELETE_ON_CLOSE, NULL, 0 )))
        {
            NtClose( handle );
            dir_case_cache_invalidate_parent_path( new_attr.RootDirectory, unix_name );
        }
    }
    free( unix_name );
    free( nt_name.Buffer );
    return status;
}


static inline BOOL server_has_active_file_locks(void)
{
    const session_shm_t *shm = __atomic_load_n( &server_session_shm, __ATOMIC_ACQUIRE );
    return !shm || __atomic_load_n( &shm->active_file_locks, __ATOMIC_ACQUIRE ) != 0;
}


static inline BOOL server_has_active_delete_pending(void)
{
    const session_shm_t *shm = __atomic_load_n( &server_session_shm, __ATOMIC_ACQUIRE );
    return !shm || __atomic_load_n( &shm->active_delete_pending, __ATOMIC_ACQUIRE ) != 0;
}


/******************************************************************************
 *              NtQueryFullAttributesFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryFullAttributesFile( const OBJECT_ATTRIBUTES *attr,
                                           FILE_NETWORK_OPEN_INFORMATION *info )
{
    char *unix_name = NULL;
    unsigned int status;
    UNICODE_STRING nt_name = {0};
    OBJECT_ATTRIBUTES new_attr;
    HANDLE file = 0;

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!attr || !info) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_read_unchecked( attr, sizeof(*attr) );
            probe_write_unchecked( info, sizeof(*info) );
            if ((ULONG_PTR)info & 3)
                probe_status = STATUS_DATATYPE_MISALIGNMENT;
            else if (attr->Length != sizeof(*attr))
                probe_status = STATUS_INVALID_PARAMETER;
            else if (!attr->ObjectName)
                probe_status = STATUS_OBJECT_NAME_INVALID;
            else
                probe_read_unchecked( attr->ObjectName, sizeof(*attr->ObjectName) );
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    new_attr = *attr;
    status = get_nt_and_unix_names( &new_attr, &nt_name, &unix_name, FILE_OPEN, TRUE );
    if (status == STATUS_BAD_DEVICE_TYPE &&
        !(status = server_open_file_object( &file, 0, &new_attr, 0, 0 )))
    {
        NtClose( file );
        status = STATUS_INVALID_INFO_CLASS;
    }
    else if (!status)
    {
        if (!new_attr.RootDirectory && !server_has_active_delete_pending())
        {
            ULONG attributes;
            struct stat st;
            if (get_file_info( unix_name, &st, &attributes, NULL ) == -1)
                status = errno_to_status( errno );
            else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
                status = STATUS_INVALID_INFO_CLASS;
            else
                fill_file_info( &st, attributes, info, FileNetworkOpenInformation );
        }
        else
        {
            status = open_unix_file( &file, unix_name, FILE_READ_ATTRIBUTES, &new_attr, 0,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     FILE_OPEN, FILE_OPEN_REPARSE_POINT | FILE_OPEN_FOR_BACKUP_INTENT,
                                     NULL, 0 );
            if (!status)
            {
                int fd, needs_close;
                unsigned int options;
                if (!(status = server_get_unix_fd( file, 0, &fd, &needs_close, NULL, &options )))
                {
                    ULONG attributes;
                    struct stat st;
                    if (fd_get_file_info( file, fd, options, &st, &attributes, NULL ) == -1)
                        status = errno_to_status( errno );
                    else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
                        status = STATUS_INVALID_INFO_CLASS;
                    else
                        fill_file_info( &st, attributes, info, FileNetworkOpenInformation );
                    if (needs_close) close( fd );
                }
                NtClose( file );
            }
            else if (status == STATUS_ACCESS_DENIED && !new_attr.RootDirectory)
            {
                ULONG attributes;
                struct stat st;
                if (get_file_info( unix_name, &st, &attributes, NULL ) == -1)
                    status = errno_to_status( errno );
                else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
                    status = STATUS_INVALID_INFO_CLASS;
                else
                {
                    fill_file_info( &st, attributes, info, FileNetworkOpenInformation );
                    status = STATUS_SUCCESS;
                }
            }
        }
    }
    else WARN( "%s not found (%x)\n", debugstr_us(attr->ObjectName), status );
    free( unix_name );
    free( nt_name.Buffer );
    return status;
}


/******************************************************************************
 *              NtQueryAttributesFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryAttributesFile( const OBJECT_ATTRIBUTES *attr, FILE_BASIC_INFORMATION *info )
{
    char *unix_name = NULL;
    unsigned int status;
    UNICODE_STRING nt_name = {0};
    OBJECT_ATTRIBUTES new_attr;
    HANDLE file = 0;

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!attr || !info) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_read_unchecked( attr, sizeof(*attr) );
            probe_write_unchecked( info, sizeof(*info) );
            if ((ULONG_PTR)info & 3)
                probe_status = STATUS_DATATYPE_MISALIGNMENT;
            else if (attr->Length != sizeof(*attr))
                probe_status = STATUS_INVALID_PARAMETER;
            else if (!attr->ObjectName)
                probe_status = STATUS_OBJECT_NAME_INVALID;
            else
                probe_read_unchecked( attr->ObjectName, sizeof(*attr->ObjectName) );
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    new_attr = *attr;
    if (!(status = get_nt_and_unix_names( &new_attr, &nt_name, &unix_name, FILE_OPEN, TRUE )))
    {
        if (!new_attr.RootDirectory && !server_has_active_delete_pending())
        {
            ULONG attributes;
            struct stat st;
            if (get_file_info( unix_name, &st, &attributes, NULL ) == -1)
                status = errno_to_status( errno );
            else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
                status = STATUS_INVALID_INFO_CLASS;
            else
                status = fill_file_info( &st, attributes, info, FileBasicInformation );
        }
        else
        {
            status = open_unix_file( &file, unix_name, FILE_READ_ATTRIBUTES, &new_attr, 0,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     FILE_OPEN, FILE_OPEN_REPARSE_POINT | FILE_OPEN_FOR_BACKUP_INTENT,
                                     NULL, 0 );
            if (!status)
            {
                int fd, needs_close;
                unsigned int options;
                if (!(status = server_get_unix_fd( file, 0, &fd, &needs_close, NULL, &options )))
                {
                    ULONG attributes;
                    struct stat st;
                    if (fd_get_file_info( file, fd, options, &st, &attributes, NULL ) == -1)
                        status = errno_to_status( errno );
                    else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
                        status = STATUS_INVALID_INFO_CLASS;
                    else
                        status = fill_file_info( &st, attributes, info, FileBasicInformation );
                    if (needs_close) close( fd );
                }
                NtClose( file );
            }
            else if (status == STATUS_ACCESS_DENIED && !new_attr.RootDirectory)
            {
                ULONG attributes;
                struct stat st;
                if (get_file_info( unix_name, &st, &attributes, NULL ) == -1)
                    status = errno_to_status( errno );
                else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
                    status = STATUS_INVALID_INFO_CLASS;
                else
                    status = fill_file_info( &st, attributes, info, FileBasicInformation );
            }
        }
    }
    else WARN( "%s not found (%x)\n", debugstr_us(attr->ObjectName), status );
    free( unix_name );
    free( nt_name.Buffer );
    return status;
}


/******************************************************************************
 *              NtQueryInformationFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryInformationFile( HANDLE handle, IO_STATUS_BLOCK *io,
                                        void *ptr, ULONG len, FILE_INFORMATION_CLASS class )
{
    static const struct { size_t min_len; ACCESS_MASK access; } query_table[FileMaximumInformation] =
    {
        [FileBasicInformation]                    = { 40,  FILE_READ_ATTRIBUTES },
        [FileStandardInformation]                 = { 24,  0 },
        [FileInternalInformation]                 = { 8,   0 },
        [FileEaInformation]                       = { 4,   0 },
        [FileAccessInformation]                   = { 4,   0 },
        [FileNameInformation]                     = { 8,   0 },
        [FilePositionInformation]                 = { 8,   0 },
        [FileModeInformation]                     = { 4,   0 },
        [FileAlignmentInformation]                = { 4,   0 },
        [FileAllInformation]                      = { 104, FILE_READ_ATTRIBUTES },
        [FileAlternateNameInformation]            = { 8,   0 },
        [FileStreamInformation]                   = { 32,  0 },
        [FilePipeInformation]                     = { 8,   FILE_READ_ATTRIBUTES },
        [FilePipeLocalInformation]                = { 40,  FILE_READ_ATTRIBUTES },
        [FilePipeRemoteInformation]               = { 16,  FILE_READ_ATTRIBUTES },
        [FileMailslotQueryInformation]            = { 24,  0 },
        [FileCompressionInformation]              = { 16,  0 },
        [FileNetworkOpenInformation]              = { 56,  FILE_READ_ATTRIBUTES },
        [FileAttributeTagInformation]             = { 8,   FILE_READ_ATTRIBUTES },
        [FileIoCompletionNotificationInformation] = { 4,   0 },
        [FileIoPriorityHintInformation]           = { 4,   FILE_READ_DATA },
        [FileSfioReserveInformation]              = { 20,  FILE_READ_DATA },
        [FileSfioVolumeInformation]               = { 12,  FILE_READ_ATTRIBUTES },
        [FileHardLinkInformation]                 = { 32,  0 },
        [FileProcessIdsUsingFileInformation]      = { 16,  FILE_READ_ATTRIBUTES },
        [FileNormalizedNameInformation]           = { 8,   0 },
        [FileIsRemoteDeviceInformation]           = { 1,   FILE_READ_ATTRIBUTES },
        [FileNumaNodeInformation]                 = { 2,   0 },
        [FileStandardLinkInformation]             = { 12,  0 },
        [FileRemoteProtocolInformation]           = { 116, 0 },
        [FileIdInformation]                       = { 24,  0 },
        [FileDesiredStorageClassInformation]      = { 8,   FILE_READ_ATTRIBUTES },
        [FileStatInformation]                     = { 72,  FILE_READ_ATTRIBUTES },
        [FileStatLxInformation]                   = { 96,  FILE_READ_ATTRIBUTES | FILE_READ_EA },
        [FileCaseSensitiveInformation]            = { 4,   0 },
        [FileStorageReserveIdInformation]         = { 4,   FILE_READ_ATTRIBUTES },
        [FileKnownFolderInformation]              = { 4,   FILE_READ_ATTRIBUTES },
        [FileStatBasicInformation]                = { 104, FILE_READ_ATTRIBUTES },
        [FileStreamReservationInformation]        = { 16,  FILE_READ_ATTRIBUTES },
    };

    struct stat st;
    int fd = -1, needs_close = FALSE;
    ULONG attr;
    unsigned int reparse_tag;
    unsigned int options = 0;
    ACCESS_MASK req_access, granted_access = 0;
    BOOLEAN delete_pending = FALSE;
    unsigned int status;
    ULONG_PTR written = 0;

    TRACE( "(%p,%p,%p,0x%08x,0x%08x)\n", handle, io, ptr, len, class);

    if (class == WineFileUnixNameInformation)
    {
        if (!probe_iosb_for_write( io )) return STATUS_ACCESS_VIOLATION;
        return server_get_file_info( handle, io, ptr, len, class );
    }

    /* Step 1: Class validation (IoStatusBlock untouched) */
    if ((int)class <= 0 || class >= FileMaximumInformation || !query_table[class].min_len)
        return STATUS_INVALID_INFO_CLASS;

    /* Step 2: MinLength validation (IoStatusBlock untouched) */
    if (len < query_table[class].min_len)
        return STATUS_INFO_LENGTH_MISMATCH;

    /* Step 3: Probe IoStatusBlock & output buffer (IoStatusBlock untouched) */
    if (!ptr || !probe_iosb_and_buf_write( io, ptr, len ))
        return STATUS_ACCESS_VIOLATION;

    /* Step 4: Handle & access validation (IoStatusBlock untouched) */
    req_access = query_table[class].access;
    if (class == FileAccessInformation || class == FileModeInformation ||
        class == FileIoCompletionNotificationInformation || class == FileStreamInformation ||
        class == FilePipeInformation || class == FilePipeLocalInformation ||
        class == FilePipeRemoteInformation || class == FileMailslotQueryInformation)
    {
        if (req_access)
        {
            status = server_get_fd_info( handle, &granted_access, NULL, NULL );
            if (status) return status;
            if ((granted_access & req_access) != req_access) return STATUS_ACCESS_DENIED;
        }
        return server_get_file_info( handle, io, ptr, len, class );
    }

    if ((status = server_get_unix_fd( handle, req_access, &fd, &needs_close, NULL, &options )))
    {
        if (status != STATUS_BAD_DEVICE_TYPE) return status;
        if (req_access)
        {
            NTSTATUS acc_status = server_get_fd_info( handle, &granted_access, NULL, NULL );
            if (acc_status) return acc_status;
            if ((granted_access & req_access) != req_access) return STATUS_ACCESS_DENIED;
        }
        return server_get_file_info( handle, io, ptr, len, class );
    }
    if (req_access & ~(FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA))
    {
        NTSTATUS acc_status = server_get_fd_info( handle, &granted_access, NULL, NULL );
        if (acc_status || (granted_access & req_access) != req_access)
        {
            if (needs_close) close( fd );
            return acc_status ? acc_status : STATUS_ACCESS_DENIED;
        }
    }

    /* Step 5: Execute query */
    switch (class)
    {
    case FileBasicInformation:
        if (fd_get_file_info( handle, fd, options, &st, &attr, NULL ) == -1)
            status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))
            status = STATUS_INVALID_INFO_CLASS;
        else
            fill_file_info( &st, attr, ptr, class );
        break;
    case FileStandardInformation:
        {
            FILE_STANDARD_INFORMATION *info = ptr;

            if (fstat( fd, &st ) == -1)
                status = errno_to_status( errno );
            else
            {
                attr = 0;
                if (!S_ISDIR(st.st_mode) && !st.st_size && st.st_blocks &&
                    !wine_is_ntfs_dev( st.st_dev ) && xattr_has_any_fd( fd ) &&
                    xattr_fget_dev( fd, st.st_dev, XATTR_REPARSE, NULL, 0 ) >= (int)sizeof(ULONG))
                    attr = FILE_ATTRIBUTE_REPARSE_POINT;
                fill_file_info( &st, attr, info, class );
                if (server_has_active_delete_pending())
                    server_get_fd_info( handle, NULL, NULL, &delete_pending );
                else
                    delete_pending = FALSE;
                info->DeletePending = delete_pending;
            }
        }
        break;
    case FilePositionInformation:
        {
            FILE_POSITION_INFORMATION *info = ptr;
            off_t res = lseek( fd, 0, SEEK_CUR );
            if (res == (off_t)-1) status = errno_to_status( errno );
            else info->CurrentByteOffset.QuadPart = res;
        }
        break;
    case FileInternalInformation:
        if (fstat( fd, &st ) == -1)
            status = errno_to_status( errno );
        else
            fill_file_info( &st, 0, ptr, class );
        break;
    case FileEaInformation:
        {
            FILE_EA_INFORMATION *info = ptr;
            info->EaSize = get_ea_size_fd( fd );
        }
        break;
    case FileAlignmentInformation:
        {
            FILE_ALIGNMENT_INFORMATION *info = ptr;
            info->AlignmentRequirement = 0;
        }
        break;
    case FileAllInformation:
        {
            FILE_ALL_INFORMATION *info = ptr;

            if (fd_get_file_info( handle, fd, options, &st, &attr, NULL ) == -1)
                status = errno_to_status( errno );
            else
            {
                LONG name_len = len - FIELD_OFFSET(FILE_ALL_INFORMATION, NameInformation.FileName);
                ULONG fd_opts = options;
                off_t cur_pos = lseek( fd, 0, SEEK_CUR );

                server_get_fd_info( handle, &granted_access, &fd_opts, &delete_pending );
                fill_file_info( &st, attr, info, FileAllInformation );
                info->StandardInformation.DeletePending = delete_pending;
                info->EaInformation.EaSize = get_ea_size_fd( fd );
                info->AccessInformation.AccessFlags = granted_access;
                info->PositionInformation.CurrentByteOffset.QuadPart = (cur_pos == (off_t)-1) ? 0 : cur_pos;
                info->ModeInformation.Mode = fd_opts & ( FILE_WRITE_THROUGH
                                                       | FILE_SEQUENTIAL_ONLY
                                                       | FILE_NO_INTERMEDIATE_BUFFERING
                                                       | FILE_SYNCHRONOUS_IO_ALERT
                                                       | FILE_SYNCHRONOUS_IO_NONALERT );
                info->AlignmentInformation.AlignmentRequirement = 0;
                status = server_get_name_info( handle, &info->NameInformation, &name_len );
                written = FIELD_OFFSET(FILE_ALL_INFORMATION, NameInformation.FileName) + name_len;
            }
        }
        break;
    case FileNameInformation:
    case FileNormalizedNameInformation:
        {
            LONG name_len = len - FIELD_OFFSET(FILE_NAME_INFORMATION, FileName);
            status = server_get_name_info( handle, ptr, &name_len );
            written = offsetof( FILE_NAME_INFORMATION, FileName ) + name_len;
        }
        break;
    case FileNetworkOpenInformation:
        if (fd_get_file_info( handle, fd, options, &st, &attr, NULL ) == -1)
            status = errno_to_status( errno );
        else
            fill_file_info( &st, attr, ptr, FileNetworkOpenInformation );
        break;
    case FileIdInformation:
        if (fstat( fd, &st ) == -1)
            status = errno_to_status( errno );
        else
        {
            struct mountmgr_unix_drive drive;
            FILE_ID_INFORMATION *info = ptr;

            info->VolumeSerialNumber = 0;
            if (!get_mountmgr_fs_info( handle, fd, &drive, sizeof(drive) ))
                info->VolumeSerialNumber = drive.serial;
            memset( &info->FileId, 0, sizeof(info->FileId) );
            *(ULONGLONG *)&info->FileId = st.st_ino;
        }
        break;
    case FileAttributeTagInformation:
        if (fd_get_file_info( handle, fd, options, &st, &attr, &reparse_tag ) == -1)
            status = errno_to_status( errno );
        else
        {
            FILE_ATTRIBUTE_TAG_INFORMATION *info = ptr;
            info->FileAttributes = attr;
            info->ReparseTag = reparse_tag;
        }
        break;
    case FileStatInformation:
        if (fd_get_file_info( handle, fd, options, &st, &attr, &reparse_tag ) == -1)
            status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
            status = STATUS_INVALID_INFO_CLASS;
        else
        {
            FILE_STAT_INFORMATION *info = ptr;
            FILE_BASIC_INFORMATION basic;
            FILE_STANDARD_INFORMATION std;

            fill_file_info( &st, attr, &basic, FileBasicInformation );
            fill_file_info( &st, attr, &std, FileStandardInformation );

            info->FileId.QuadPart = st.st_ino;
            info->CreationTime   = basic.CreationTime;
            info->LastAccessTime = basic.LastAccessTime;
            info->LastWriteTime  = basic.LastWriteTime;
            info->ChangeTime     = basic.ChangeTime;
            info->AllocationSize = std.AllocationSize;
            info->EndOfFile      = std.EndOfFile;
            info->FileAttributes = attr;
            info->ReparseTag     = reparse_tag;
            info->NumberOfLinks  = std.NumberOfLinks;
            info->EffectiveAccess = FILE_ALL_ACCESS;
        }
        break;
    case FileStatLxInformation:
        if (fd_get_file_info( handle, fd, options, &st, &attr, &reparse_tag ) == -1)
            status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
            status = STATUS_INVALID_INFO_CLASS;
        else
        {
            FILE_STAT_LX_INFORMATION *info = ptr;
            FILE_BASIC_INFORMATION basic;
            FILE_STANDARD_INFORMATION std;

            fill_file_info( &st, attr, &basic, FileBasicInformation );
            fill_file_info( &st, attr, &std, FileStandardInformation );

            info->FileId.QuadPart = st.st_ino;
            info->CreationTime    = basic.CreationTime;
            info->LastAccessTime  = basic.LastAccessTime;
            info->LastWriteTime   = basic.LastWriteTime;
            info->ChangeTime      = basic.ChangeTime;
            info->AllocationSize  = std.AllocationSize;
            info->EndOfFile       = std.EndOfFile;
            info->FileAttributes  = attr;
            info->ReparseTag      = reparse_tag;
            info->NumberOfLinks   = std.NumberOfLinks;
            info->EffectiveAccess = FILE_ALL_ACCESS;
            info->LxFlags         = LX_FILE_METADATA_HAS_UID | LX_FILE_METADATA_HAS_GID | LX_FILE_METADATA_HAS_MODE;
            if (S_ISBLK(st.st_mode) || S_ISCHR(st.st_mode))
                info->LxFlags |= LX_FILE_METADATA_HAS_DEVICE_ID;
            info->LxUid           = st.st_uid;
            info->LxGid           = st.st_gid;
            info->LxMode          = st.st_mode;
            info->LxDeviceIdMajor = major( st.st_rdev );
            info->LxDeviceIdMinor = minor( st.st_rdev );
        }
        break;
    case FileCaseSensitiveInformation:
        if (fstat( fd, &st ) == -1)
            status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
            status = STATUS_INVALID_INFO_CLASS;
        else
        {
            FILE_CASE_SENSITIVE_INFORMATION *info = ptr;
            info->Flags = 0;
        }
        break;
    case FileStatBasicInformation:
        if (fd_get_file_info( handle, fd, options, &st, &attr, &reparse_tag ) == -1)
            status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
            status = STATUS_INVALID_INFO_CLASS;
        else
        {
            FILE_STAT_BASIC_INFORMATION *info = ptr;
            FILE_BASIC_INFORMATION basic;
            FILE_STANDARD_INFORMATION std;
            struct mountmgr_unix_drive drive;

            fill_file_info( &st, attr, &basic, FileBasicInformation );
            fill_file_info( &st, attr, &std, FileStandardInformation );

            memset( info, 0, sizeof(*info) );
            info->FileId.QuadPart = st.st_ino;
            info->CreationTime    = basic.CreationTime;
            info->LastAccessTime  = basic.LastAccessTime;
            info->LastWriteTime   = basic.LastWriteTime;
            info->ChangeTime      = basic.ChangeTime;
            info->AllocationSize  = std.AllocationSize;
            info->EndOfFile       = std.EndOfFile;
            info->FileAttributes  = attr;
            info->ReparseTag      = reparse_tag;
            info->NumberOfLinks   = std.NumberOfLinks;
            info->DeviceType      = FILE_DEVICE_DISK;
            info->DeviceCharacteristics = 0;
            info->Reserved        = 0;
            if (!get_mountmgr_fs_info( handle, fd, &drive, sizeof(drive) ))
                info->VolumeSerialNumber.QuadPart = drive.serial;
            {
                ULONGLONG ino = st.st_ino;
                memcpy( &info->FileId128, &ino, sizeof(ino) );
            }
        }
        break;
    default:
        FIXME("Unsupported class (%d)\n", class);
        status = STATUS_NOT_IMPLEMENTED;
        break;
    }
    if (needs_close) close( fd );
    if (status == STATUS_SUCCESS || status == STATUS_BUFFER_OVERFLOW)
    {
        io->Information = written ? written : (status == STATUS_SUCCESS ? query_table[class].min_len : 0);
        io->Status = status;
    }
    return status;
}


/******************************************************************************
 *              NtQueryInformationByName   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryInformationByName( OBJECT_ATTRIBUTES *attr, IO_STATUS_BLOCK *io,
                                          void *info, ULONG len, FILE_INFORMATION_CLASS class )
{
    static const size_t query_min_sizes[FileMaximumInformation] =
    {
        [FileBasicInformation]                    = 40,
        [FileStandardInformation]                 = 24,
        [FileInternalInformation]                 = 8,
        [FileEaInformation]                       = 4,
        [FileAccessInformation]                   = 4,
        [FileNameInformation]                     = 8,
        [FilePositionInformation]                 = 8,
        [FileModeInformation]                     = 4,
        [FileAlignmentInformation]                = 4,
        [FileAllInformation]                      = 104,
        [FileAlternateNameInformation]            = 8,
        [FileStreamInformation]                   = 32,
        [FilePipeInformation]                     = 8,
        [FilePipeLocalInformation]                = 40,
        [FilePipeRemoteInformation]               = 16,
        [FileMailslotQueryInformation]            = 24,
        [FileCompressionInformation]              = 16,
        [FileNetworkOpenInformation]              = 56,
        [FileAttributeTagInformation]             = 8,
        [FileIoCompletionNotificationInformation] = 4,
        [FileIoPriorityHintInformation]           = 4,
        [FileSfioReserveInformation]              = 20,
        [FileSfioVolumeInformation]               = 12,
        [FileHardLinkInformation]                 = 32,
        [FileProcessIdsUsingFileInformation]      = 16,
        [FileNormalizedNameInformation]           = 8,
        [FileIsRemoteDeviceInformation]           = 1,
        [FileNumaNodeInformation]                 = 2,
        [FileStandardLinkInformation]             = 12,
        [FileRemoteProtocolInformation]           = 116,
        [FileIdInformation]                       = 24,
        [FileDesiredStorageClassInformation]      = 8,
        [FileStatInformation]                     = 72,
        [FileStatLxInformation]                   = 96,
        [FileCaseSensitiveInformation]            = 4,
        [FileStorageReserveIdInformation]         = 4,
        [FileKnownFolderInformation]              = 4,
        [FileStatBasicInformation]                = 104,
        [FileStreamReservationInformation]        = 16,
    };
    ULONG min_size, align;
    ACCESS_MASK access;
    IO_STATUS_BLOCK open_io, query_io;
    HANDLE handle;
    NTSTATUS status;

    C_ASSERT( sizeof(FILE_STAT_INFORMATION) == 72 );
    C_ASSERT( sizeof(FILE_STAT_LX_INFORMATION) == 96 );
    C_ASSERT( sizeof(FILE_CASE_SENSITIVE_INFORMATION) == 4 );
    C_ASSERT( sizeof(FILE_STAT_BASIC_INFORMATION) == 104 );

    TRACE( "(%p,%p,%p,%u,%u)\n", attr, io, info, len, class );

    /* Step 1: Standard query class / min-length / user-mode buffer probes (IoStatusBlock untouched) */
    if ((int)class <= 0 || class >= FileMaximumInformation || !query_min_sizes[class])
        return STATUS_INVALID_INFO_CLASS;

    min_size = query_min_sizes[class];
    if (len < min_size)
        return STATUS_INFO_LENGTH_MISMATCH;

    if (!attr || !io || !info)
        return STATUS_ACCESS_VIOLATION;
    if (!virtual_check_buffer_for_read( attr, sizeof(*attr) ))
        return STATUS_ACCESS_VIOLATION;
    if (!probe_iosb_for_write( io ))
        return STATUS_ACCESS_VIOLATION;
    if (!virtual_check_buffer_for_write( info, len ))
        return STATUS_ACCESS_VIOLATION;

    /* Step 2: By-name allow-list & alignment check (IoStatusBlock untouched) */
    switch (class)
    {
    case FileStatInformation:
    case FileStatBasicInformation:
        align = in_wow64_call() ? 4 : 8;
        access = FILE_READ_ATTRIBUTES;
        break;
    case FileStatLxInformation:
        align = in_wow64_call() ? 4 : 8;
        access = FILE_READ_ATTRIBUTES | FILE_READ_EA;
        break;
    case FileCaseSensitiveInformation:
        align = 4;
        access = FILE_READ_ATTRIBUTES;
        break;
    default:
        return STATUS_INVALID_PARAMETER;
    }

    if ((ULONG_PTR)info & (align - 1))
        return STATUS_DATATYPE_MISALIGNMENT;

    /* Step 3: Open target & query (IoStatusBlock ALWAYS written from here on) */
    status = NtOpenFile( &handle, access, attr, &open_io,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         FILE_OPEN_REPARSE_POINT | FILE_OPEN_FOR_BACKUP_INTENT );
    if (status != STATUS_SUCCESS)
    {
        io->Status = status;
        io->Information = 0;
        return status;
    }

    status = NtQueryInformationFile( handle, &query_io, info, len, class );
    NtClose( handle );
    io->Status = status;
    io->Information = NT_SUCCESS(status) ? query_io.Information : 0;
    return status;
}


static NTSTATUS server_set_file_info( HANDLE handle, IO_STATUS_BLOCK *io,
                                      void *ptr, ULONG len, FILE_INFORMATION_CLASS class );

struct vdl_entry
{
    dev_t dev;
    ino_t ino;
    off_t vdl;
};

#define VDL_CACHE_SIZE 64
static struct vdl_entry vdl_cache[VDL_CACHE_SIZE];
static unsigned int vdl_cache_count;
static pthread_mutex_t vdl_mutex = PTHREAD_MUTEX_INITIALIZER;

static struct vdl_entry *vdl_find_locked( dev_t dev, ino_t ino )
{
    unsigned int i, count = __atomic_load_n( &vdl_cache_count, __ATOMIC_RELAXED );
    for (i = 0; i < count; i++)
    {
        if (vdl_cache[i].dev == dev && vdl_cache[i].ino == ino)
            return &vdl_cache[i];
    }
    return NULL;
}

static void vdl_set_locked( dev_t dev, ino_t ino, off_t vdl )
{
    struct vdl_entry *e = vdl_find_locked( dev, ino );
    unsigned int count;

    if (e)
    {
        e->vdl = vdl;
        return;
    }
    count = __atomic_load_n( &vdl_cache_count, __ATOMIC_RELAXED );
    if (count < VDL_CACHE_SIZE)
    {
        e = &vdl_cache[count];
        e->dev = dev;
        e->ino = ino;
        e->vdl = vdl;
        __atomic_store_n( &vdl_cache_count, count + 1, __ATOMIC_RELEASE );
        return;
    }
    memmove( vdl_cache, vdl_cache + 1, (VDL_CACHE_SIZE - 1) * sizeof(*vdl_cache) );
    e = &vdl_cache[VDL_CACHE_SIZE - 1];
    e->dev = dev;
    e->ino = ino;
    e->vdl = vdl;
}

static void vdl_on_eof( dev_t dev, ino_t ino, off_t old_size, off_t new_eof )
{
    struct vdl_entry *e;

    pthread_mutex_lock( &vdl_mutex );
    e = vdl_find_locked( dev, ino );
    if (e)
    {
        if (new_eof < e->vdl) e->vdl = new_eof;
    }
    else if (new_eof > old_size)
    {
        vdl_set_locked( dev, ino, old_size );
    }
    pthread_mutex_unlock( &vdl_mutex );
}

static void vdl_on_write( int fd, off_t end_off )
{
    struct stat st;
    struct vdl_entry *e;

    if (!__atomic_load_n( &vdl_cache_count, __ATOMIC_ACQUIRE )) return;
    if (fstat( fd, &st ) == -1 || !S_ISREG(st.st_mode)) return;

    pthread_mutex_lock( &vdl_mutex );
    e = vdl_find_locked( st.st_dev, st.st_ino );
    if (e && end_off > e->vdl) e->vdl = end_off;
    pthread_mutex_unlock( &vdl_mutex );
}

static NTSTATUS check_manage_volume_privilege(void)
{
    HANDLE token = 0;
    PRIVILEGE_SET privs;
    BOOLEAN has_priv = FALSE;
    NTSTATUS status;

    status = NtOpenThreadToken( GetCurrentThread(), TOKEN_QUERY, TRUE, &token );
    if (status == STATUS_NO_TOKEN)
        status = NtOpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &token );
    if (status) return status;

    privs.PrivilegeCount = 1;
    privs.Control = PRIVILEGE_SET_ALL_NECESSARY;
    privs.Privilege[0].Luid.LowPart = SE_MANAGE_VOLUME_PRIVILEGE;
    privs.Privilege[0].Luid.HighPart = 0;
    privs.Privilege[0].Attributes = 0;

    status = NtPrivilegeCheck( token, &privs, &has_priv );
    NtClose( token );
    if (!status && !has_priv) status = STATUS_PRIVILEGE_NOT_HELD;
    return status;
}


/******************************************************************************
 *              NtSetInformationFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationFile( HANDLE handle, IO_STATUS_BLOCK *io,
                                      void *ptr, ULONG len, FILE_INFORMATION_CLASS class )
{
    static const struct { size_t min_len; ACCESS_MASK access; } set_table[FileMaximumInformation] =
    {
        [FileBasicInformation]                    = { 40, FILE_WRITE_ATTRIBUTES },
        [FileRenameInformation]                   = { sizeof(FILE_RENAME_INFORMATION), DELETE },
        [FileLinkInformation]                     = { sizeof(FILE_LINK_INFORMATION), 0 },
        [FileDispositionInformation]              = { 1,  DELETE },
        [FilePositionInformation]                 = { 8,  0 },
        [FileModeInformation]                     = { 4,  0 },
        [FileAllocationInformation]               = { 8,  FILE_WRITE_DATA },
        [FileEndOfFileInformation]                = { 8,  FILE_WRITE_DATA },
        [FilePipeInformation]                     = { 8,  FILE_WRITE_ATTRIBUTES },
        [FilePipeRemoteInformation]               = { 16, FILE_WRITE_ATTRIBUTES },
        [FileMailslotSetInformation]              = { 8,  0 },
        [FileCompletionInformation]               = { sizeof(FILE_COMPLETION_INFORMATION), 0 },
        [FileMoveClusterInformation]              = { 24, FILE_WRITE_DATA },
        [FileTrackingInformation]                 = { 16, FILE_WRITE_DATA },
        [FileValidDataLengthInformation]          = { 8,  FILE_WRITE_DATA },
        [FileShortNameInformation]                = { 8,  DELETE },
        [FileIoCompletionNotificationInformation] = { 4,  0 },
        [FileIoStatusBlockRangeInformation]       = { 16, 0 },
        [FileIoPriorityHintInformation]           = { 4,  0 },
        [FileSfioReserveInformation]              = { 20, 0 },
        [FileReplaceCompletionInformation]        = { sizeof(FILE_COMPLETION_INFORMATION), 0 },
        [FileDispositionInformationEx]            = { 4,  DELETE },
        [FileRenameInformationEx]                 = { sizeof(FILE_RENAME_INFORMATION), DELETE },
        [FileDesiredStorageClassInformation]      = { 8,  FILE_WRITE_ATTRIBUTES },
        [FileCaseSensitiveInformation]            = { 4,  0 },
        [FileLinkInformationEx]                   = { sizeof(FILE_LINK_INFORMATION), 0 },
        [FileStorageReserveIdInformation]         = { 4,  0 },
        [FileKnownFolderInformation]              = { 4,  FILE_WRITE_ATTRIBUTES },
    };

    int fd = -1, needs_close = 0;
    unsigned int options = 0;
    unsigned int status = STATUS_SUCCESS;
    ACCESS_MASK access;

    TRACE( "(%p,%p,%p,0x%08x,0x%08x)\n", handle, io, ptr, len, class );

    /* Step 1: Class validation (IoStatusBlock untouched) */
    if ((int)class <= 0 || class >= FileMaximumInformation || !set_table[class].min_len)
        return STATUS_INVALID_INFO_CLASS;

    /* Step 2: MinLength validation (IoStatusBlock untouched) */
    if (len < set_table[class].min_len)
        return STATUS_INFO_LENGTH_MISMATCH;

    /* Step 3: Probe IoStatusBlock & input buffer (IoStatusBlock untouched) */
    if (!ptr || !probe_iosb_and_buf_read( io, ptr, len ))
        return STATUS_ACCESS_VIOLATION;

    /* Step 4: Handle & access validation (IoStatusBlock untouched) */
    access = set_table[class].access;

    if (class == FileCompletionInformation || class == FileReplaceCompletionInformation)
    {
        FILE_COMPLETION_INFORMATION *info = ptr;

        SERVER_START_REQ( set_completion_info )
        {
            req->handle  = wine_server_obj_handle( handle );
            req->chandle = wine_server_obj_handle( info->CompletionPort );
            req->ckey    = info->CompletionKey;
            req->replace = (class == FileReplaceCompletionInformation);
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status == STATUS_SUCCESS)
        {
            io->Status = STATUS_SUCCESS;
            io->Information = 0;
        }
        return status;
    }

    if (class == FileModeInformation)
    {
        const FILE_MODE_INFORMATION *info = ptr;

        SERVER_START_REQ( set_fd_mode )
        {
            req->handle  = wine_server_obj_handle( handle );
            req->options = info->Mode;
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status == STATUS_SUCCESS)
        {
            server_update_cached_fd_options( handle,
                FILE_WRITE_THROUGH | FILE_SEQUENTIAL_ONLY |
                FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT,
                info->Mode );
            io->Status = STATUS_SUCCESS;
            io->Information = 0;
        }
        return status;
    }

    if ((status = server_get_unix_fd( handle, access, &fd, &needs_close, NULL, &options )))
    {
        if (status != STATUS_BAD_DEVICE_TYPE) return status;
        if (access)
        {
            ACCESS_MASK granted = 0;
            NTSTATUS acc_status = server_get_fd_info( handle, &granted, NULL, NULL );
            if (acc_status) return acc_status;
            if ((granted & access) != access) return STATUS_ACCESS_DENIED;
        }
        return server_set_file_info( handle, io, ptr, len, class );
    }
    if (access & ~(FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA))
    {
        ACCESS_MASK granted = 0;
        NTSTATUS acc_status = server_get_fd_info( handle, &granted, NULL, NULL );
        if (acc_status || (granted & access) != access)
        {
            if (needs_close) close( fd );
            return acc_status ? acc_status : STATUS_ACCESS_DENIED;
        }
    }

    switch (class)
    {
    case FileBasicInformation:
        {
            const FILE_BASIC_INFORMATION *info = ptr;
            LARGE_INTEGER mtime, atime;

            mtime.QuadPart = info->LastWriteTime.QuadPart == -1 ? 0 : info->LastWriteTime.QuadPart;
            atime.QuadPart = info->LastAccessTime.QuadPart == -1 ? 0 : info->LastAccessTime.QuadPart;

            if (atime.QuadPart || mtime.QuadPart)
                status = set_file_times( fd, &mtime, &atime );

            if (status == STATUS_SUCCESS && info->FileAttributes)
                status = fd_set_file_info( fd, info->FileAttributes, TRUE );
        }
        break;

    case FilePositionInformation:
        {
            const FILE_POSITION_INFORMATION *info = ptr;
            if (info->CurrentByteOffset.QuadPart < 0)
                status = STATUS_INVALID_PARAMETER;
            else if ((options & FILE_NO_INTERMEDIATE_BUFFERING) && (info->CurrentByteOffset.QuadPart & 511))
                status = STATUS_INVALID_PARAMETER;
            else if (lseek( fd, info->CurrentByteOffset.QuadPart, SEEK_SET ) == (off_t)-1)
                status = errno_to_status( errno );
        }
        break;

    case FileAllocationInformation:
        {
            const FILE_ALLOCATION_INFORMATION *info = ptr;
            struct stat st;
            if (info->AllocationSize.QuadPart < 0)
                status = STATUS_INVALID_PARAMETER;
            else if (fstat( fd, &st ) == -1)
                status = errno_to_status( errno );
            else if (S_ISREG(st.st_mode) && info->AllocationSize.QuadPart < st.st_size)
            {
                if (ftruncate( fd, info->AllocationSize.QuadPart ) == -1)
                    status = errno_to_status( errno );
            }
        }
        break;

    case FileIoPriorityHintInformation:
        {
            FILE_IO_PRIORITY_HINT_INFO *info = ptr;
            if (info->PriorityHint < MaximumIoPriorityHintType)
                TRACE( "ignoring FileIoPriorityHintInformation %u\n", info->PriorityHint );
            else
                status = STATUS_INVALID_PARAMETER;
        }
        break;

    case FileValidDataLengthInformation:
        {
            struct stat st;
            const FILE_VALID_DATA_LENGTH_INFORMATION *info = ptr;

            if ((status = check_manage_volume_privilege())) break;

            if (fstat( fd, &st ) == -1) status = errno_to_status( errno );
            else
            {
                off_t cur_vdl, new_vdl = (off_t)info->ValidDataLength.QuadPart;
                struct vdl_entry *e;

                pthread_mutex_lock( &vdl_mutex );
                e = vdl_find_locked( st.st_dev, st.st_ino );
                cur_vdl = e ? min( e->vdl, st.st_size ) : st.st_size;
                if (info->ValidDataLength.QuadPart <= 0 ||
                    info->ValidDataLength.QuadPart > st.st_size ||
                    info->ValidDataLength.QuadPart < cur_vdl)
                {
                    status = STATUS_INVALID_PARAMETER;
                }
                pthread_mutex_unlock( &vdl_mutex );

                if (status == STATUS_SUCCESS)
                {
#ifdef HAVE_POSIX_FALLOCATE
                    int err;
                    if ((err = posix_fallocate( fd, 0, new_vdl )) != 0)
                    {
                        if (err == EOPNOTSUPP) WARN( "posix_fallocate not supported on this filesystem\n" );
                        else status = errno_to_status( err );
                    }
#else
                    WARN( "setting valid data length not supported\n" );
#endif
                }

                if (status == STATUS_SUCCESS)
                {
                    pthread_mutex_lock( &vdl_mutex );
                    e = vdl_find_locked( st.st_dev, st.st_ino );
                    if (!e || new_vdl > e->vdl)
                        vdl_set_locked( st.st_dev, st.st_ino, new_vdl );
                    pthread_mutex_unlock( &vdl_mutex );
                }
            }
        }
        break;

    case FileDispositionInformation:
        {
            FILE_DISPOSITION_INFORMATION *info = ptr;

            SERVER_START_REQ( set_fd_disp_info )
            {
                req->handle   = wine_server_obj_handle( handle );
                req->flags    = info->DoDeleteFile ? FILE_DISPOSITION_DELETE : FILE_DISPOSITION_DO_NOT_DELETE;
                status = wine_server_call( req );
            }
            SERVER_END_REQ;
        }
        break;

    case FileDispositionInformationEx:
        {
            FILE_DISPOSITION_INFORMATION_EX *info = ptr;

            if (info->Flags & ~(FILE_DISPOSITION_DELETE | FILE_DISPOSITION_POSIX_SEMANTICS |
                                FILE_DISPOSITION_FORCE_IMAGE_SECTION_CHECK | FILE_DISPOSITION_ON_CLOSE |
                                FILE_DISPOSITION_IGNORE_READONLY_ATTRIBUTE))
            {
                status = STATUS_INVALID_PARAMETER;
                break;
            }
            if (info->Flags & FILE_DISPOSITION_FORCE_IMAGE_SECTION_CHECK)
                FIXME( "FILE_DISPOSITION_FORCE_IMAGE_SECTION_CHECK not supported\n" );

            SERVER_START_REQ( set_fd_disp_info )
            {
                req->handle   = wine_server_obj_handle( handle );
                req->flags    = info->Flags;
                status = wine_server_call( req );
            }
            SERVER_END_REQ;
        }
        break;

    case FileRenameInformation:
    case FileRenameInformationEx:
        {
            FILE_RENAME_INFORMATION *info = ptr;
            unsigned int flags;
            UNICODE_STRING name_str, nt_name = {0};
            OBJECT_ATTRIBUTES attr;
            char *unix_name = NULL;

            if (!info->FileNameLength || (info->FileNameLength & 1) ||
                info->FileNameLength > 0xfffe ||
                info->FileNameLength > len - offsetof( FILE_RENAME_INFORMATION, FileName ))
            {
                if (needs_close) close( fd );
                return STATUS_INVALID_PARAMETER;
            }

            if (info->RootDirectory)
            {
                int rfd, rclose;
                enum server_fd_type rtype;
                NTSTATUS rstat = server_get_unix_fd( info->RootDirectory, 0, &rfd, &rclose, &rtype, NULL );
                if (rstat)
                {
                    if (needs_close) close( fd );
                    return (rstat == STATUS_BAD_DEVICE_TYPE) ? STATUS_INVALID_PARAMETER : rstat;
                }
                if (rclose) close( rfd );
                if (rtype != FD_TYPE_DIR)
                {
                    if (needs_close) close( fd );
                    return STATUS_INVALID_PARAMETER;
                }
            }

            if (class == FileRenameInformation)
                flags = info->ReplaceIfExists ? FILE_RENAME_REPLACE_IF_EXISTS : 0;
            else
                flags = info->Flags;

            if (flags & ~(FILE_RENAME_REPLACE_IF_EXISTS | FILE_RENAME_IGNORE_READONLY_ATTRIBUTE |
                          FILE_RENAME_POSIX_SEMANTICS))
                FIXME( "unsupported flags: %#x\n", flags );

            name_str.Buffer = info->FileName;
            name_str.Length = info->FileNameLength;
            name_str.MaximumLength = info->FileNameLength;
            InitializeObjectAttributes( &attr, &name_str, OBJ_CASE_INSENSITIVE, info->RootDirectory, NULL );
            status = get_nt_and_unix_names( &attr, &nt_name, &unix_name, FILE_OPEN_IF, TRUE );
            if (status == STATUS_SUCCESS || status == STATUS_NO_SUCH_FILE)
            {
                char *case_target = NULL;
                char *tmp_target = NULL;
                BOOL target_win_names = wine_needs_win_names_fd( fd ) ||
                                        (!attr.RootDirectory && unix_name && wine_needs_win_names_path( unix_name ));
                BOOL is_nocase = wine_is_nocase_fs_fd( fd );

                if (status == STATUS_SUCCESS && unix_name)
                {
                    const WCHAR *wbase = info->FileName;
                    ULONG wlen = info->FileNameLength / sizeof(WCHAR);
                    const WCHAR *wend = wbase + wlen;
                    const WCHAR *wp;
                    while (wend > wbase && wend[-1] == '\\') wend--;
                    wp = wend;
                    while (wp > wbase && wp[-1] != '\\') wp--;
                    if (wp < wend)
                    {
                        size_t ulen = strlen( unix_name );
                        char *slash;
                        char new_base[MAX_DIR_ENTRY_LEN * 3 + 1];
                        int blen = ntdll_wcstoumbs( wp, wend - wp, new_base, sizeof(new_base) - 1, TRUE );
                        while (ulen > 1 && unix_name[ulen - 1] == '/') unix_name[--ulen] = 0;
                        slash = strrchr( unix_name, '/' );
                        if (blen < 0)
                        {
                            status = STATUS_OBJECT_NAME_INVALID;
                        }
                        else if (blen > 0)
                        {
                            new_base[blen] = 0;
                            if (target_win_names && !wine_is_valid_ntfs_component_a( new_base, blen ))
                            {
                                status = STATUS_OBJECT_NAME_INVALID;
                            }
                            else if (slash)
                            {
                                size_t dir_len = (size_t)(slash - unix_name) + 1;
                                struct stat src_st, dst_st;
                                int target_root_fd = AT_FDCWD;
                                int rclose = 0;
                                BOOL have_root_fd = TRUE;
                                BOOL same_inode = FALSE;
                                BOOL need_case_update = strcmp( slash + 1, new_base ) != 0;

                                if (attr.RootDirectory)
                                    have_root_fd = !server_get_unix_fd( attr.RootDirectory, 0, &target_root_fd, &rclose, NULL, NULL );

                                if (have_root_fd && !fstat( fd, &src_st ) &&
                                    !fstatat( target_root_fd, unix_name, &dst_st, 0 ) &&
                                    src_st.st_ino == dst_st.st_ino && src_st.st_dev == dst_st.st_dev)
                                {
                                    same_inode = TRUE;
                                    if (!need_case_update && is_nocase)
                                    {
                                        char *src_unix_name = NULL;
                                        if (!server_get_unix_name( handle, &src_unix_name ) && src_unix_name)
                                        {
                                            const char *src_slash = strrchr( src_unix_name, '/' );
                                            const char *src_base = src_slash ? src_slash + 1 : src_unix_name;
                                            if (strcmp( src_base, new_base ) != 0)
                                                need_case_update = TRUE;
                                            free( src_unix_name );
                                        }
                                    }
                                }

                                if (need_case_update)
                                {
                                    if ((case_target = malloc( dir_len + blen + 1 )))
                                    {
                                        memcpy( case_target, unix_name, dir_len );
                                        memcpy( case_target + dir_len, new_base, blen + 1 );
                                    }
                                    if (case_target && is_nocase && have_root_fd)
                                    {
                                        unsigned int attempt;
                                        for (attempt = 0; attempt < 100; attempt++)
                                        {
                                            char tmp_leaf[64];
                                            int tlen = snprintf( tmp_leaf, sizeof(tmp_leaf), ".wren_%u_%u.tmp",
                                                                 (unsigned int)getpid(), attempt );
                                            char *cand = malloc( dir_len + tlen + 1 );
                                            struct stat tmp_st;
                                            if (!cand) break;
                                            memcpy( cand, unix_name, dir_len );
                                            memcpy( cand + dir_len, tmp_leaf, tlen + 1 );
                                            if (fstatat( target_root_fd, cand, &tmp_st, 0 ) != 0 && errno == ENOENT)
                                            {
                                                tmp_target = cand;
                                                break;
                                            }
                                            free( cand );
                                        }
                                    }
                                    if (case_target && same_inode)
                                    {
                                        if (is_nocase && tmp_target)
                                        {
                                            /* nocase FS needs a two-step rename via temp name to update casing */
                                            free( unix_name );
                                            unix_name = tmp_target;
                                            tmp_target = NULL;
                                        }
                                        else
                                        {
                                            /* Same-inode case-only rename: rename directly to requested casing */
                                            free( unix_name );
                                            unix_name = case_target;
                                            case_target = NULL;
                                        }
                                    }
                                }
                                if (rclose) close( target_root_fd );
                            }
                        }
                    }
                }
                if (status == STATUS_SUCCESS || status == STATUS_NO_SUCH_FILE)
                {
                    SERVER_START_REQ( set_fd_name_info )
                    {
                        req->handle   = wine_server_obj_handle( handle );
                        req->rootdir  = wine_server_obj_handle( attr.RootDirectory );
                        req->namelen  = attr.ObjectName->Length;
                        req->link     = FALSE;
                        req->flags    = flags;
                        wine_server_add_data( req, attr.ObjectName->Buffer, attr.ObjectName->Length );
                        wine_server_add_data( req, unix_name, strlen(unix_name) );
                        status = wine_server_call( req );
                    }
                    SERVER_END_REQ;
                    if (status == STATUS_SUCCESS && case_target)
                    {
                        if (is_nocase && tmp_target)
                        {
                            /* On nocase FS, hop through tmp_target so VFS rename updates on-disk casing */
                            SERVER_START_REQ( set_fd_name_info )
                            {
                                req->handle   = wine_server_obj_handle( handle );
                                req->rootdir  = wine_server_obj_handle( attr.RootDirectory );
                                req->namelen  = attr.ObjectName->Length;
                                req->link     = FALSE;
                                req->flags    = flags;
                                wine_server_add_data( req, attr.ObjectName->Buffer, attr.ObjectName->Length );
                                wine_server_add_data( req, tmp_target, strlen(tmp_target) );
                                status = wine_server_call( req );
                            }
                            SERVER_END_REQ;
                        }
                        if (status == STATUS_SUCCESS)
                        {
                            /* Existing target was replaced under its old casing; apply new casing */
                            SERVER_START_REQ( set_fd_name_info )
                            {
                                req->handle   = wine_server_obj_handle( handle );
                                req->rootdir  = wine_server_obj_handle( attr.RootDirectory );
                                req->namelen  = attr.ObjectName->Length;
                                req->link     = FALSE;
                                req->flags    = flags;
                                wine_server_add_data( req, attr.ObjectName->Buffer, attr.ObjectName->Length );
                                wine_server_add_data( req, case_target, strlen(case_target) );
                                status = wine_server_call( req );
                            }
                            SERVER_END_REQ;
                        }
                    }
                }
                free( tmp_target );
                free( case_target );
            }
            if (status == STATUS_SUCCESS)
                dir_case_cache_invalidate_parent_path( attr.RootDirectory, unix_name );
            free( unix_name );
            free( nt_name.Buffer );
        }
        break;

    case FileLinkInformation:
    case FileLinkInformationEx:
        {
            FILE_LINK_INFORMATION *info = ptr;
            unsigned int flags;
            UNICODE_STRING name_str, nt_name = {0};
            OBJECT_ATTRIBUTES attr;
            char *unix_name = NULL;

            if (!info->FileNameLength || (info->FileNameLength & 1) ||
                info->FileNameLength > 0xfffe ||
                info->FileNameLength > len - offsetof( FILE_LINK_INFORMATION, FileName ))
            {
                if (needs_close) close( fd );
                return STATUS_INVALID_PARAMETER;
            }

            if (info->RootDirectory)
            {
                int rfd, rclose;
                enum server_fd_type rtype;
                NTSTATUS rstat = server_get_unix_fd( info->RootDirectory, 0, &rfd, &rclose, &rtype, NULL );
                if (rstat)
                {
                    if (needs_close) close( fd );
                    return (rstat == STATUS_BAD_DEVICE_TYPE) ? STATUS_INVALID_PARAMETER : rstat;
                }
                if (rclose) close( rfd );
                if (rtype != FD_TYPE_DIR)
                {
                    if (needs_close) close( fd );
                    return STATUS_INVALID_PARAMETER;
                }
            }

            if (class == FileLinkInformation)
                flags = info->ReplaceIfExists ? FILE_LINK_REPLACE_IF_EXISTS : 0;
            else
                flags = info->Flags;

            if (flags & ~(FILE_LINK_REPLACE_IF_EXISTS | FILE_LINK_IGNORE_READONLY_ATTRIBUTE |
                          FILE_LINK_POSIX_SEMANTICS))
                FIXME( "unsupported flags: %#x\n", flags );

            name_str.Buffer = info->FileName;
            name_str.Length = info->FileNameLength;
            name_str.MaximumLength = info->FileNameLength;
            InitializeObjectAttributes( &attr, &name_str, OBJ_CASE_INSENSITIVE, info->RootDirectory, NULL );
            status = get_nt_and_unix_names( &attr, &nt_name, &unix_name, FILE_OPEN_IF, TRUE );
            if (status == STATUS_SUCCESS || status == STATUS_NO_SUCH_FILE)
            {
                SERVER_START_REQ( set_fd_name_info )
                {
                    req->handle   = wine_server_obj_handle( handle );
                    req->rootdir  = wine_server_obj_handle( attr.RootDirectory );
                    req->namelen  = attr.ObjectName->Length;
                    req->link     = TRUE;
                    req->flags    = flags;
                    wine_server_add_data( req, attr.ObjectName->Buffer, attr.ObjectName->Length );
                    wine_server_add_data( req, unix_name, strlen(unix_name) );
                    status  = wine_server_call( req );
                }
                SERVER_END_REQ;
                if (status == STATUS_SUCCESS)
                    dir_case_cache_invalidate_parent_path( attr.RootDirectory, unix_name );
            }
            free( unix_name );
            free( nt_name.Buffer );
        }
        break;

    case FileEndOfFileInformation:
    {
        struct stat st;
        BOOL have_stat = FALSE;
        LONGLONG new_eof = -1;
        const FILE_END_OF_FILE_INFORMATION *info = ptr;

        new_eof = info->EndOfFile.QuadPart;
        if (new_eof >= 0 && fstat( fd, &st ) != -1 && S_ISREG(st.st_mode))
            have_stat = TRUE;
        if (needs_close) close( fd );
        status = server_set_file_info( handle, io, ptr, len, class );
        if (status == STATUS_SUCCESS && have_stat)
            vdl_on_eof( st.st_dev, st.st_ino, st.st_size, (off_t)new_eof );
        return status;
    }

    default:
        if (needs_close) close( fd );
        return server_set_file_info( handle, io, ptr, len, class );
    }

    if (needs_close) close( fd );
    if (status == STATUS_SUCCESS)
    {
        io->Information = 0;
        io->Status = STATUS_SUCCESS;
    }
    return status;
}


/***********************************************************************
 *                  Asynchronous file I/O                              *
 */

struct async_fileio_read
{
    struct async_fileio io;
    HANDLE              handle;
    char               *buffer;
    unsigned int        already;
    unsigned int        count;
    BOOL                avail_mode;
};

struct async_fileio_write
{
    struct async_fileio io;
    HANDLE              handle;
    const char         *buffer;
    unsigned int        already;
    unsigned int        count;
};

struct async_fileio_read_changes
{
    struct async_fileio io;
    HANDLE              handle;
    void               *buffer;
    ULONG               buffer_size;
    ULONG               data_size;
    char                data[1];
};

struct async_irp
{
    struct async_fileio io;
    void               *buffer;   /* buffer for output */
    ULONG               size;     /* size of buffer */
};

struct async_scsi_pass_through_direct
{
    struct async_fileio io;
    const void         *orig_input;
    void               *orig_output;
    void               *buffer;
    ULONG               size;
};

static struct async_fileio *fileio_freelist;

void release_fileio( struct async_fileio *io )
{
    for (;;)
    {
        struct async_fileio *next = fileio_freelist;
        io->next = next;
        if (InterlockedCompareExchangePointer( (void **)&fileio_freelist, io, next ) == next) return;
    }
}

struct async_fileio *alloc_fileio( DWORD size, async_callback_t callback )
{
    /* first free remaining previous fileinfos */
    struct async_fileio *io = InterlockedExchangePointer( (void **)&fileio_freelist, NULL );

    while (io)
    {
        struct async_fileio *next = io->next;
        free( io );
        io = next;
    }

    if ((io = malloc( size )))
        io->callback = callback;
    return io;
}

/* callback for irp async I/O completion */
static BOOL irp_completion( void *user, ULONG_PTR *info, unsigned int *status )
{
    struct async_irp *async = user;

    if (*status == STATUS_ALERTED)
    {
        SERVER_START_REQ( get_async_result )
        {
            req->user_arg = wine_server_client_ptr( async );
            wine_server_set_reply( req, async->buffer, async->size );
            *status = virtual_locked_server_call( req );
        }
        SERVER_END_REQ;
    }
    release_fileio( &async->io );
    return TRUE;
}

typedef struct _SCSI_PASS_THROUGH32
{
    USHORT Length;
    UCHAR ScsiStatus;
    UCHAR PathId;
    UCHAR TargetId;
    UCHAR Lun;
    UCHAR CdbLength;
    UCHAR SenseInfoLength;
    UCHAR DataIn;
    ULONG DataTransferLength;
    ULONG TimeOutValue;
    ULONG DataBufferOffset;
    ULONG SenseInfoOffset;
    UCHAR Cdb[16];
} SCSI_PASS_THROUGH32;

typedef struct _SCSI_PASS_THROUGH_DIRECT32
{
    USHORT Length;
    UCHAR ScsiStatus;
    UCHAR PathId;
    UCHAR TargetId;
    UCHAR Lun;
    UCHAR CdbLength;
    UCHAR SenseInfoLength;
    UCHAR DataIn;
    ULONG DataTransferLength;
    ULONG TimeOutValue;
    ULONG DataBuffer;
    ULONG SenseInfoOffset;
    UCHAR Cdb[16];
} SCSI_PASS_THROUGH_DIRECT32;

/* special callback for IOCTL_SCSI_PASS_THROUGH_DIRECT irp completion */
static BOOL scsi_pass_through_direct_completion( void *user, ULONG_PTR *info, unsigned int *status )
{
    struct async_scsi_pass_through_direct *async = user;

    if (*status == STATUS_ALERTED)
    {
        SERVER_START_REQ( get_async_result )
        {
            req->user_arg = wine_server_client_ptr( async );
            wine_server_set_reply( req, async->buffer, async->size );
            *status = wine_server_call( req );
        }
        SERVER_END_REQ;

        if (!NT_ERROR(*status))
        {
            if (in_wow64_call())
            {
                const SCSI_PASS_THROUGH_DIRECT32 *orig_input = async->orig_input;
                SCSI_PASS_THROUGH_DIRECT32 *orig_output = async->orig_output;
                const SCSI_PASS_THROUGH32 *output = async->buffer;
                ULONG sense_offset = orig_input->SenseInfoOffset;
                ULONG data_buffer = orig_input->DataBuffer;

                memcpy( orig_output, output, sizeof(*orig_output) );
                orig_output->SenseInfoOffset = sense_offset;
                memcpy( (char *)orig_output + sense_offset, output + 1, output->SenseInfoLength );
                orig_output->DataBuffer = data_buffer;
                memcpy( UlongToPtr( data_buffer ), (char *)output + output->DataBufferOffset, output->DataTransferLength );
                if (orig_output->SenseInfoLength)
                    *info = orig_output->SenseInfoOffset + orig_output->SenseInfoLength;
                else
                    *info = sizeof(*orig_output);
            }
            else
            {
                const SCSI_PASS_THROUGH_DIRECT *orig_input = async->orig_input;
                SCSI_PASS_THROUGH_DIRECT *orig_output = async->orig_output;
                const SCSI_PASS_THROUGH *output = async->buffer;
                ULONG sense_offset = orig_input->SenseInfoOffset;
                void *data_buffer = orig_input->DataBuffer;

                memcpy( orig_output, output, sizeof(*orig_output) );
                orig_output->SenseInfoOffset = sense_offset;
                memcpy( (char *)orig_output + sense_offset, output + 1, output->SenseInfoLength );
                orig_output->DataBuffer = data_buffer;
                memcpy( data_buffer, (char *)output + output->DataBufferOffset, output->DataTransferLength );
                if (orig_output->SenseInfoLength)
                    *info = orig_output->SenseInfoOffset + orig_output->SenseInfoLength;
                else
                    *info = sizeof(*orig_output);
            }
        }
    }

    release_fileio( &async->io );
    return TRUE;
}

static BOOL async_read_proc( void *user, ULONG_PTR *info, unsigned int *status )
{
    struct async_fileio_read *fileio = user;
    int fd, needs_close, result;

    switch (*status)
    {
    case STATUS_ALERTED: /* got some new data */
        /* check to see if the data is ready (non-blocking) */
        if ((*status = server_get_unix_fd( fileio->handle, FILE_READ_DATA, &fd,
                                          &needs_close, NULL, NULL )))
            break;

        result = virtual_locked_read(fd, &fileio->buffer[fileio->already], fileio->count-fileio->already);
        if (needs_close) close( fd );

        if (result < 0)
        {
            if (errno == EAGAIN || errno == EINTR)
                return FALSE;

            /* check to see if the transfer is complete */
            *status = errno_to_status( errno );
        }
        else if (result == 0)
        {
            *status = fileio->already ? STATUS_SUCCESS : STATUS_PIPE_BROKEN;
        }
        else
        {
            fileio->already += result;

            if (fileio->already < fileio->count && !fileio->avail_mode)
                return FALSE;

            *status = STATUS_SUCCESS;
        }
        break;

    case STATUS_TIMEOUT:
    case STATUS_IO_TIMEOUT:
        if (fileio->already) *status = STATUS_SUCCESS;
        break;
    }

    *info = fileio->already;
    release_fileio( &fileio->io );
    return TRUE;
}

static BOOL async_write_proc( void *user, ULONG_PTR *info, unsigned int *status )
{
    struct async_fileio_write *fileio = user;
    int result, fd, needs_close;
    enum server_fd_type type;

    switch (*status)
    {
    case STATUS_ALERTED:
        /* write some data (non-blocking) */
        if ((*status = server_get_unix_fd( fileio->handle, FILE_WRITE_DATA, &fd,
                                          &needs_close, &type, NULL )))
            break;

        result = write( fd, &fileio->buffer[fileio->already], fileio->count - fileio->already );

        if (needs_close) close( fd );

        if (result < 0)
        {
            if (errno == EAGAIN || errno == EINTR) return FALSE;
            *status = errno_to_status( errno );
        }
        else
        {
            fileio->already += result;
            if (fileio->already < fileio->count) return FALSE;
            *status = STATUS_SUCCESS;
        }
        break;

    case STATUS_TIMEOUT:
    case STATUS_IO_TIMEOUT:
        if (fileio->already) *status = STATUS_SUCCESS;
        break;
    }

    *info = fileio->already;
    release_fileio( &fileio->io );
    return TRUE;
}

static void set_sync_iosb( IO_STATUS_BLOCK *io, NTSTATUS status, ULONG_PTR info, unsigned int options )
{
    if (in_wow64_call() && !(options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)))
    {
        IO_STATUS_BLOCK32 *io32 = io->Pointer;

        io32->Status = status;
        io32->Information = info;
    }
    else
    {
        io->Status = status;
        io->Information = info;
    }
}


static unsigned int server_open_file_object( HANDLE *ret_handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                             ULONG sharing, ULONG options )
{
    HANDLE handle, wait_handle;
    struct async_irp *async;
    unsigned int status;

    if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
        return STATUS_NO_MEMORY;

    SERVER_START_REQ( open_file_object )
    {
        req->access     = access;
        req->attributes = attr->Attributes;
        req->rootdir    = wine_server_obj_handle( attr->RootDirectory );
        req->sharing    = sharing;
        req->options    = options;
        req->async_user = wine_server_client_ptr( &async->io );
        wine_server_add_data( req, attr->ObjectName->Buffer, attr->ObjectName->Length );
        status = wine_server_call( req );
        handle = wine_server_ptr_handle( reply->handle );
        wait_handle = wine_server_ptr_handle( reply->wait );
    }
    SERVER_END_REQ;

    if (wait_handle) status = wait_async( wait_handle, FALSE );
    if (status) NtClose( handle );
    else *ret_handle = handle;
    return status;
}


/* do a read call through the server */
static unsigned int server_read_file( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_context,
                                      IO_STATUS_BLOCK *io, void *buffer, ULONG size,
                                      LARGE_INTEGER *offset, ULONG *key )
{
    struct async_irp *async;
    unsigned int status;
    HANDLE wait_handle;
    ULONG options;

    if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
        return STATUS_NO_MEMORY;

    async->buffer  = buffer;
    async->size    = size;

    SERVER_START_REQ( read )
    {
        req->async = server_async( handle, &async->io, event, apc, apc_context, iosb_client_ptr(io) );
        req->pos   = offset ? offset->QuadPart : FILE_USE_FILE_POINTER_POSITION;
        wine_server_set_reply( req, buffer, size );
        status = virtual_locked_server_call( req );
        wait_handle = wine_server_ptr_handle( reply->wait );
        options     = reply->options;
        if (wait_handle && status != STATUS_PENDING)
            set_sync_iosb( io, status, wine_server_reply_size( reply ), options );
    }
    SERVER_END_REQ;

    if (status != STATUS_PENDING) free( async );

    if (wait_handle) status = wait_async( wait_handle, (options & FILE_SYNCHRONOUS_IO_ALERT) );
    return status;
}

/* do a write call through the server */
static unsigned int server_write_file( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_context,
                                       IO_STATUS_BLOCK *io, const void *buffer, ULONG size,
                                       LARGE_INTEGER *offset, ULONG *key )
{
    struct async_irp *async;
    unsigned int status;
    HANDLE wait_handle;
    ULONG options;

    if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
        return STATUS_NO_MEMORY;

    async->buffer  = NULL;
    async->size    = 0;

    SERVER_START_REQ( write )
    {
        req->async = server_async( handle, &async->io, event, apc, apc_context, iosb_client_ptr(io) );
        req->pos   = offset ? offset->QuadPart : FILE_USE_FILE_POINTER_POSITION;
        wine_server_add_data( req, buffer, size );
        status = wine_server_call( req );
        wait_handle = wine_server_ptr_handle( reply->wait );
        options     = reply->options;
        if (wait_handle && status != STATUS_PENDING)
            set_sync_iosb( io, status, reply->size, options );
    }
    SERVER_END_REQ;

    if (status != STATUS_PENDING) free( async );

    if (wait_handle) status = wait_async( wait_handle, (options & FILE_SYNCHRONOUS_IO_ALERT) );
    return status;
}


/* IOCTL_SCSI_PASS_THROUGH_DIRECT has a pointer in it, so we convert it to
 * IOCTL_SCSI_PASS_THROUGH */
static NTSTATUS ioctl_scsi_pass_through_direct( HANDLE handle, HANDLE event,
                                                PIO_APC_ROUTINE apc, void *apc_context,
                                                IO_STATUS_BLOCK *io,
                                                const void *in_buffer, UINT in_size,
                                                void *out_buffer, UINT out_size )
{
    struct async_scsi_pass_through_direct *async;
    struct async_fileio *fileio;
    unsigned int status;
    HANDLE wait_handle;
    ULONG options;

    if (!(fileio = alloc_fileio( sizeof(*async), scsi_pass_through_direct_completion )))
        return STATUS_NO_MEMORY;
    async = CONTAINING_RECORD( fileio, struct async_scsi_pass_through_direct, io );
    async->orig_input = in_buffer;
    async->orig_output = out_buffer;

    if (in_wow64_call())
    {
        const SCSI_PASS_THROUGH_DIRECT32 *in_direct = in_buffer;
        SCSI_PASS_THROUGH32 *input;

        async->size = sizeof(*input) + in_direct->DataTransferLength + in_direct->SenseInfoLength;
        if (!(input = malloc( async->size )))
        {
            free( fileio );
            return STATUS_NO_MEMORY;
        }
        async->buffer = input;

        /* The structures are bitwise identical except that the DataBuffer
         * member is a pointer instead of a ULONG_PTR. */
        memcpy( input, in_direct, sizeof(*input) );
        input->SenseInfoOffset = sizeof(*input);
        memcpy( input + 1, (char *)in_direct + in_direct->SenseInfoOffset, in_direct->SenseInfoLength );
        input->DataBufferOffset = sizeof(*input) + input->SenseInfoLength;
        memcpy( (char *)input + input->DataBufferOffset, UlongToPtr( in_direct->DataBuffer ), in_direct->DataTransferLength );
    }
    else
    {
        const SCSI_PASS_THROUGH_DIRECT *in_direct = in_buffer;
        SCSI_PASS_THROUGH *input;

        async->size = sizeof(*input) + in_direct->DataTransferLength + in_direct->SenseInfoLength;
        if (!(input = malloc( async->size )))
        {
            free( fileio );
            return STATUS_NO_MEMORY;
        }
        async->buffer = input;

        /* The structures are bitwise identical except that the DataBuffer
         * member is a pointer instead of a ULONG_PTR. */
        memcpy( input, in_direct, sizeof(*input) );
        input->SenseInfoOffset = sizeof(*input);
        memcpy( input + 1, (char *)in_direct + in_direct->SenseInfoOffset, in_direct->SenseInfoLength );
        input->DataBufferOffset = sizeof(*input) + input->SenseInfoLength;
        memcpy( (char *)input + input->DataBufferOffset, in_direct->DataBuffer, in_direct->DataTransferLength );
    }

    SERVER_START_REQ( ioctl )
    {
        req->code        = IOCTL_SCSI_PASS_THROUGH;
        req->async       = server_async( handle, fileio, event, apc, apc_context, iosb_client_ptr(io) );
        wine_server_add_data( req, async->buffer, async->size );
        wine_server_set_reply( req, async->buffer, async->size );
        status = wine_server_call( req );
        wait_handle = wine_server_ptr_handle( reply->wait );
        options     = reply->options;
        if (wait_handle && status != STATUS_PENDING)
            set_sync_iosb( io, status, wine_server_reply_size( reply ), options );
    }
    SERVER_END_REQ;

    if (status != STATUS_PENDING) free( async );

    if (wait_handle) status = wait_async( wait_handle, (options & FILE_SYNCHRONOUS_IO_ALERT) );
    return status;
}

/* do an ioctl call through the server */
static NTSTATUS server_ioctl_file( HANDLE handle, HANDLE event,
                                   PIO_APC_ROUTINE apc, PVOID apc_context,
                                   IO_STATUS_BLOCK *io, UINT code,
                                   const void *in_buffer, UINT in_size,
                                   PVOID out_buffer, UINT out_size )
{
    struct async_irp *async;
    unsigned int status;
    HANDLE wait_handle;
    ULONG options;

    if (code == IOCTL_SCSI_PASS_THROUGH_DIRECT)
        return ioctl_scsi_pass_through_direct( handle, event, apc, apc_context, io, in_buffer, in_size, out_buffer, out_size );

    if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
        return STATUS_NO_MEMORY;
    async->buffer  = out_buffer;
    async->size    = out_size;

    SERVER_START_REQ( ioctl )
    {
        req->code        = code;
        req->async       = server_async( handle, &async->io, event, apc, apc_context, iosb_client_ptr(io) );
        wine_server_add_data( req, in_buffer, in_size );
        if ((code & 3) != METHOD_BUFFERED) wine_server_add_data( req, out_buffer, out_size );
        wine_server_set_reply( req, out_buffer, out_size );
        status = virtual_locked_server_call( req );
        wait_handle = wine_server_ptr_handle( reply->wait );
        options     = reply->options;
        if (wait_handle && status != STATUS_PENDING)
            set_sync_iosb( io, status, wine_server_reply_size( reply ), options );
    }
    SERVER_END_REQ;

    if (status == STATUS_NOT_SUPPORTED)
        WARN("Unsupported ioctl %x (device=%x access=%x func=%x method=%x)\n",
             code, code >> 16, (code >> 14) & 3, (code >> 2) & 0xfff, code & 3);

    if (status != STATUS_PENDING) free( async );

    if (wait_handle) status = wait_async( wait_handle, (options & FILE_SYNCHRONOUS_IO_ALERT) );
    return status;
}


struct io_timeouts
{
    int interval;   /* max interval between two bytes */
    int total;      /* total timeout for the whole operation */
    int end_time;   /* absolute time of end of operation */
};

/* retrieve the I/O timeouts to use for a given handle */
static unsigned int get_io_timeouts( HANDLE handle, enum server_fd_type type, ULONG count, BOOL is_read,
                                     struct io_timeouts *timeouts )
{
    timeouts->interval = timeouts->total = -1;

    switch(type)
    {
    case FD_TYPE_SERIAL:
    {
        /* GetCommTimeouts */
        SERIAL_TIMEOUTS st;

        if (sync_ioctl( handle, IOCTL_SERIAL_GET_TIMEOUTS, NULL, 0, &st, sizeof(st) ))
            break;

        if (is_read)
        {
            if (st.ReadIntervalTimeout)
                timeouts->interval = st.ReadIntervalTimeout;

            if (st.ReadTotalTimeoutMultiplier || st.ReadTotalTimeoutConstant)
            {
                timeouts->total = st.ReadTotalTimeoutConstant;
                if (st.ReadTotalTimeoutMultiplier != MAXDWORD)
                    timeouts->total += count * st.ReadTotalTimeoutMultiplier;
            }
            else if (st.ReadIntervalTimeout == MAXDWORD)
                timeouts->interval = timeouts->total = 0;
        }
        else  /* write */
        {
            if (st.WriteTotalTimeoutMultiplier || st.WriteTotalTimeoutConstant)
            {
                timeouts->total = st.WriteTotalTimeoutConstant;
                if (st.WriteTotalTimeoutMultiplier != MAXDWORD)
                    timeouts->total += count * st.WriteTotalTimeoutMultiplier;
            }
        }
        break;
    }
    case FD_TYPE_SOCKET:
    case FD_TYPE_CHAR:
        if (is_read) timeouts->interval = 0;  /* return as soon as we got something */
        break;
    default:
        break;
    }
    if (timeouts->total != -1) timeouts->end_time = NtGetTickCount() + timeouts->total;
    return STATUS_SUCCESS;
}


/* retrieve the timeout for the next wait, in milliseconds */
static inline int get_next_io_timeout( const struct io_timeouts *timeouts, ULONG already )
{
    int ret = -1;

    if (timeouts->total != -1)
    {
        ret = timeouts->end_time - NtGetTickCount();
        if (ret < 0) ret = 0;
    }
    if (already && timeouts->interval != -1)
    {
        if (ret == -1 || ret > timeouts->interval) ret = timeouts->interval;
    }
    return ret;
}


/* retrieve the avail_mode flag for async reads */
static NTSTATUS get_io_avail_mode( HANDLE handle, enum server_fd_type type, BOOL *avail_mode )
{
    NTSTATUS status = STATUS_SUCCESS;

    switch(type)
    {
    case FD_TYPE_SERIAL:
    {
        /* GetCommTimeouts */
        SERIAL_TIMEOUTS st;

        if (!(status = sync_ioctl( handle, IOCTL_SERIAL_GET_TIMEOUTS, NULL, 0, &st, sizeof(st) )))
        {
            *avail_mode = (!st.ReadTotalTimeoutMultiplier &&
                           !st.ReadTotalTimeoutConstant &&
                           st.ReadIntervalTimeout == MAXDWORD);
        }
        break;
    }
    case FD_TYPE_SOCKET:
    case FD_TYPE_CHAR:
        *avail_mode = TRUE;
        break;
    default:
        *avail_mode = FALSE;
        break;
    }
    return status;
}

/* register an async I/O for a file read; helper for NtReadFile */
static unsigned int register_async_file_read( HANDLE handle, HANDLE event,
                                              PIO_APC_ROUTINE apc, void *apc_user,
                                              client_ptr_t iosb, void *buffer,
                                              ULONG already, ULONG length, BOOL avail_mode )
{
    struct async_fileio_read *fileio;
    unsigned int status;

    if (!(fileio = (struct async_fileio_read *)alloc_fileio( sizeof(*fileio), async_read_proc )))
        return STATUS_NO_MEMORY;

    fileio->handle = handle;
    fileio->already = already;
    fileio->count = length;
    fileio->buffer = buffer;
    fileio->avail_mode = avail_mode;

    SERVER_START_REQ( register_async )
    {
        req->type   = ASYNC_TYPE_READ;
        req->count  = length;
        req->async  = server_async( handle, &fileio->io, event, apc, apc_user, iosb );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    if (status != STATUS_PENDING) free( fileio );
    return status;
}

static void add_completion( HANDLE handle, ULONG_PTR value, NTSTATUS status, ULONG info, BOOL async )
{
    SERVER_START_REQ( add_fd_completion )
    {
        req->handle      = wine_server_obj_handle( handle );
        req->cvalue      = value;
        req->status      = status;
        req->information = info;
        req->async       = async;
        wine_server_call( req );
    }
    SERVER_END_REQ;
}

/* notify direct completion of async and close the wait handle if it is no longer needed */
void set_async_direct_result( HANDLE *async_handle, unsigned int options, IO_STATUS_BLOCK *io,
                              NTSTATUS status, ULONG_PTR information, BOOL mark_pending )
{
    unsigned int ret;

    /* if we got STATUS_ALERTED, we must have a valid async handle */
    assert( *async_handle );

    if (!NT_ERROR(status) && status != STATUS_PENDING)
        set_sync_iosb( io, status, information, options );

    SERVER_START_REQ( set_async_direct_result )
    {
        req->handle       = wine_server_obj_handle( *async_handle );
        req->status       = status;
        req->information  = information;
        req->mark_pending = mark_pending;
        ret = wine_server_call( req );
        if (ret == STATUS_SUCCESS)
            *async_handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;

    if (ret != STATUS_SUCCESS)
        ERR( "cannot report I/O result back to server: %#x\n", ret );
}

/* complete async file I/O, signaling completion in all ways necessary */
void file_complete_async( HANDLE handle, unsigned int options, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                          IO_STATUS_BLOCK *io, NTSTATUS status, ULONG_PTR information )
{
    ULONG_PTR iosb_ptr = iosb_client_ptr(io);

    set_sync_iosb( io, status, information, options );
    if (event) NtSetEvent( event, NULL );
    if (apc)
        NtQueueApcThread( GetCurrentThread(), (PNTAPCFUNC)apc, (ULONG_PTR)apc_user, iosb_ptr, 0 );
    else if (apc_user && !(options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)))
        add_completion( handle, (ULONG_PTR)apc_user, status, information, FALSE );
}


static unsigned int set_pending_write( HANDLE device )
{
    unsigned int status;

    SERVER_START_REQ( set_serial_info )
    {
        req->handle = wine_server_obj_handle( device );
        req->flags  = SERIALINFO_PENDING_WRITE;
        status = wine_server_call( req );
    }
    SERVER_END_REQ;
    return status;
}


static LONG process_locks_used;

static NTSTATUS check_file_lock_range( HANDLE handle, int unix_fd, ULONGLONG offset, ULONG length,
                                       const ULONG *key, BOOL write )
{
    unsigned int status;

    if (!length || !server_has_active_file_locks()) return STATUS_SUCCESS;

    if (!key && !__atomic_load_n( &process_locks_used, __ATOMIC_RELAXED ))
    {
        struct flock fl;
        fl.l_type   = write ? F_WRLCK : F_RDLCK;
        fl.l_whence = SEEK_SET;
        fl.l_start  = offset;
        fl.l_len    = length;
        if (fcntl( unix_fd, F_GETLK, &fl ) == -1 || fl.l_type == F_UNLCK)
            return STATUS_SUCCESS;
    }

    SERVER_START_REQ( check_file_lock )
    {
        req->handle = wine_server_obj_handle( handle );
        req->offset = offset;
        req->count  = length;
        req->key    = key ? *key : 0;
        req->write  = write;
        status = wine_server_call( req );
    }
    SERVER_END_REQ;
    return status;
}

/******************************************************************************
 *              NtReadFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtReadFile( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                            IO_STATUS_BLOCK *io, void *buffer, ULONG length,
                            LARGE_INTEGER *offset, ULONG *key )
{
    int result, unix_handle, needs_close;
    unsigned int options;
    struct io_timeouts timeouts;
    unsigned int status, ret_status;
    UINT total = 0;
    client_ptr_t iosb_ptr = iosb_client_ptr(io);
    enum server_fd_type type;
    ULONG_PTR cvalue = apc ? 0 : (ULONG_PTR)apc_user;
    BOOL send_completion = FALSE, async_read, timeout_init_done = FALSE;

    TRACE( "(%p,%p,%p,%p,%p,%p,0x%08x,%p,%p)\n",
           handle, event, apc, apc_user, io, buffer, length, offset, key );

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!io) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_write_unchecked( io, sizeof(*io) );
            if (key)
            {
                if ((ULONG_PTR)key & 3) probe_status = STATUS_DATATYPE_MISALIGNMENT;
                else probe_read_unchecked( key, sizeof(*key) );
            }
            if (!probe_status && offset)
            {
                if ((ULONG_PTR)offset & 3) probe_status = STATUS_DATATYPE_MISALIGNMENT;
                else probe_read_unchecked( offset, sizeof(*offset) );
            }
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    status = server_get_unix_fd( handle, FILE_READ_DATA, &unix_handle, &needs_close, &type, &options );
    if (status && status != STATUS_BAD_DEVICE_TYPE) return status;

    if (!virtual_check_buffer_for_write( buffer, length ))
    {
        if (!status && needs_close) close( unix_handle );
        return STATUS_ACCESS_VIOLATION;
    }

    if (status == STATUS_BAD_DEVICE_TYPE)
        return server_read_file( handle, event, apc, apc_user, io, buffer, length, offset, key );

    async_read = !(options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT));

    if (type == FD_TYPE_DIR)
    {
        status = STATUS_INVALID_DEVICE_REQUEST;
        goto err;
    }
    if (type == FD_TYPE_FILE)
    {
        if (async_read && (!offset || offset->QuadPart < 0))
        {
            status = STATUS_INVALID_PARAMETER;
            goto err;
        }
        if (options & FILE_NO_INTERMEDIATE_BUFFERING)
        {
            if ((length & 511) || (offset && offset->QuadPart >= 0 && (offset->QuadPart & 511)))
            {
                status = STATUS_INVALID_PARAMETER;
                goto err;
            }
        }

        if (offset && offset->QuadPart != FILE_USE_FILE_POINTER_POSITION)
        {
            if (offset->QuadPart < 0)
            {
                status = STATUS_INVALID_PARAMETER;
                goto err;
            }
            if ((status = check_file_lock_range( handle, unix_handle, offset->QuadPart, length, key, FALSE )))
                goto err;
            /* async I/O doesn't make sense on regular files */
            while ((result = virtual_locked_pread( unix_handle, buffer, length, offset->QuadPart )) == -1)
            {
                if (errno != EINTR)
                {
                    status = errno_to_status( errno );
                    goto done;
                }
            }
            if (!async_read) /* update file pointer position */
                lseek( unix_handle, offset->QuadPart + result, SEEK_SET );

            total = result;
            status = (total || !length) ? STATUS_SUCCESS : STATUS_END_OF_FILE;
            goto done;
        }
        else if (length && server_has_active_file_locks())
        {
            off_t cur = lseek( unix_handle, 0, SEEK_CUR );
            if (cur != (off_t)-1 &&
                (status = check_file_lock_range( handle, unix_handle, cur, length, key, FALSE )))
                goto err;
        }
    }
    else if (type == FD_TYPE_SERIAL || type == FD_TYPE_DEVICE)
    {
        if (async_read && (!offset || offset->QuadPart < 0))
        {
            status = STATUS_INVALID_PARAMETER;
            goto done;
        }
    }
    else if (type == FD_TYPE_SOCKET)
    {
        status = sock_read( handle, unix_handle, event, apc, apc_user, io, buffer, length );
        if (needs_close) close( unix_handle );
        return status;
    }

    if (type == FD_TYPE_SERIAL && async_read && length)
    {
        /* an asynchronous serial port read with a read interval timeout needs to
           skip the synchronous read to make sure that the server starts the read
           interval timer after the first read */
        if ((status = get_io_timeouts( handle, type, length, TRUE, &timeouts ))) goto err;
        if (timeouts.interval > 0)
        {
            status = register_async_file_read( handle, event, apc, apc_user, iosb_ptr,
                                               buffer, total, length, FALSE );
            goto err;
        }
    }

    for (;;)
    {
        if ((result = virtual_locked_read( unix_handle, (char *)buffer + total, length - total )) >= 0)
        {
            total += result;
            if (!result || total == length)
            {
                if (total)
                {
                    status = STATUS_SUCCESS;
                    goto done;
                }
                switch (type)
                {
                case FD_TYPE_FILE:
                case FD_TYPE_CHAR:
                case FD_TYPE_DEVICE:
                    status = length ? STATUS_END_OF_FILE : STATUS_SUCCESS;
                    goto done;
                case FD_TYPE_SERIAL:
                    if (!length)
                    {
                        status = STATUS_SUCCESS;
                        goto done;
                    }
                    break;
                default:
                    status = STATUS_PIPE_BROKEN;
                    goto err;
                }
            }
            else if (type == FD_TYPE_FILE) continue;  /* no async I/O on regular files */
        }
        else if (errno != EAGAIN)
        {
            if (errno == EINTR) continue;
            if (!total) status = errno_to_status( errno );
            goto err;
        }

        if (async_read)
        {
            BOOL avail_mode;

            if ((status = get_io_avail_mode( handle, type, &avail_mode ))) goto err;
            if (total && avail_mode)
            {
                status = STATUS_SUCCESS;
                goto done;
            }
            status = register_async_file_read( handle, event, apc, apc_user, iosb_ptr,
                                               buffer, total, length, avail_mode );
            goto err;
        }
        else  /* synchronous read, wait for the fd to become ready */
        {
            struct pollfd pfd;
            int ret, timeout;

            if (!timeout_init_done)
            {
                timeout_init_done = TRUE;
                if ((status = get_io_timeouts( handle, type, length, TRUE, &timeouts ))) goto err;
                if (event) NtResetEvent( event, NULL );
            }
            timeout = get_next_io_timeout( &timeouts, total );

            pfd.fd = unix_handle;
            pfd.events = POLLIN;

            if (!timeout || !(ret = poll( &pfd, 1, timeout )))
            {
                if (total)  /* return with what we got so far */
                    status = STATUS_SUCCESS;
                else
                    status = STATUS_TIMEOUT;
                goto done;
            }
            if (ret == -1 && errno != EINTR)
            {
                status = errno_to_status( errno );
                goto done;
            }
            /* will now restart the read */
        }
    }

done:
    send_completion = cvalue != 0;

err:
    if (needs_close) close( unix_handle );
    if (status == STATUS_SUCCESS || (status == STATUS_END_OF_FILE && (!async_read || type == FD_TYPE_FILE)))
    {
        set_sync_iosb( io, status, total, options );
        TRACE("= SUCCESS (%u)\n", total);
        if (event) NtSetEvent( event, NULL );
        if (apc && async_read) NtQueueApcThread( GetCurrentThread(), (PNTAPCFUNC)apc,
                                                 (ULONG_PTR)apc_user, iosb_ptr, 0 );
    }
    else
    {
        TRACE("= 0x%08x\n", status);
        if (status != STATUS_PENDING && event) NtResetEvent( event, NULL );
    }

    ret_status = async_read && type == FD_TYPE_FILE && (status == STATUS_SUCCESS || status == STATUS_END_OF_FILE)
            ? STATUS_PENDING : status;

    if (send_completion && async_read)
        add_completion( handle, cvalue, status, total, ret_status == STATUS_PENDING );
    return ret_status;
}


/******************************************************************************
 *              NtReadFileScatter   (NTDLL.@)
 */
NTSTATUS WINAPI NtReadFileScatter( HANDLE file, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                                   IO_STATUS_BLOCK *io, FILE_SEGMENT_ELEMENT *segments,
                                   ULONG length, LARGE_INTEGER *offset, ULONG *key )
{
    int result, unix_handle, needs_close;
    unsigned int options, status;
    UINT pos = 0, total = 0, seg_count, i;
    ULONG rem = length;
    client_ptr_t iosb_ptr = iosb_client_ptr(io);
    enum server_fd_type type;
    ULONG_PTR cvalue = apc ? 0 : (ULONG_PTR)apc_user;
    BOOL send_completion = FALSE;
    const ULONG seg_align = in_wow64_call() ? 4 : 8;

    TRACE( "(%p,%p,%p,%p,%p,%p,0x%08x,%p,%p)\n",
           file, event, apc, apc_user, io, segments, length, offset, key );

    if (!probe_iosb_for_write( io )) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)segments & (seg_align - 1)) return STATUS_DATATYPE_MISALIGNMENT;
    if (offset)
    {
        if ((ULONG_PTR)offset & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( offset, sizeof(*offset) )) return STATUS_ACCESS_VIOLATION;
    }
    if (key)
    {
        if ((ULONG_PTR)key & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( key, sizeof(*key) )) return STATUS_ACCESS_VIOLATION;
    }

    status = server_get_unix_fd( file, FILE_READ_DATA, &unix_handle, &needs_close, &type, &options );
    if (status) return status;

    if ((type != FD_TYPE_FILE) ||
        (options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) ||
        !(options & FILE_NO_INTERMEDIATE_BUFFERING) ||
        !offset || offset->QuadPart < 0 || (offset->QuadPart & 511) || (length & 511) ||
        (ULONGLONG)offset->QuadPart + length > (ULONGLONG)INT64_MAX)
    {
        status = STATUS_INVALID_PARAMETER;
        goto error;
    }

    seg_count = (length / page_size) + ((length % page_size) != 0);
    if (seg_count)
    {
        if (!segments || !virtual_check_buffer_for_read( segments, (SIZE_T)seg_count * sizeof(*segments) ))
        {
            status = STATUS_ACCESS_VIOLATION;
            goto error;
        }
        for (i = 0; i < seg_count; i++)
        {
            ULONG seg_len = (i + 1 == seg_count && (length % page_size)) ? (length % page_size) : page_size;
            if ((segments[i].Alignment & (page_size - 1)) != 0)
            {
                status = STATUS_INVALID_PARAMETER;
                goto error;
            }
            if (!segments[i].Buffer || !virtual_check_buffer_for_write( segments[i].Buffer, seg_len ))
            {
                status = STATUS_ACCESS_VIOLATION;
                goto error;
            }
        }
    }

    if (length && (status = check_file_lock_range( file, unix_handle, offset->QuadPart, length, key, FALSE )))
        goto error;

    while (rem)
    {
        result = virtual_locked_pread( unix_handle, (char *)segments->Buffer + pos,
                                       min( rem, page_size - pos ), offset->QuadPart + total );
        if (result == -1)
        {
            if (errno == EINTR) continue;
            status = errno_to_status( errno );
            break;
        }
        if (!result) break;
        total += result;
        rem -= result;
        if ((pos += result) == page_size)
        {
            pos = 0;
            segments++;
        }
    }

    if (!status && length && total == 0) status = STATUS_END_OF_FILE;

    send_completion = cvalue != 0;

    if (needs_close) close( unix_handle );
    set_sync_iosb( io, status, total, options );
    TRACE("= 0x%08x (%u)\n", status, total);
    if (event) NtSetEvent( event, NULL );
    if (apc) NtQueueApcThread( GetCurrentThread(), (PNTAPCFUNC)apc, (ULONG_PTR)apc_user, iosb_ptr, 0 );
    if (send_completion) add_completion( file, cvalue, status, total, TRUE );

    return STATUS_PENDING;

error:
    if (needs_close) close( unix_handle );
    if (event) NtResetEvent( event, NULL );
    TRACE("= 0x%08x\n", status);
    return status;
}


/******************************************************************************
 *              NtWriteFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtWriteFile( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                             IO_STATUS_BLOCK *io, const void *buffer, ULONG length,
                             LARGE_INTEGER *offset, ULONG *key )
{
    int result, unix_handle, needs_close;
    unsigned int options;
    struct io_timeouts timeouts;
    unsigned int status, ret_status;
    UINT total = 0;
    client_ptr_t iosb_ptr = iosb_client_ptr(io);
    enum server_fd_type type;
    ULONG_PTR cvalue = apc ? 0 : (ULONG_PTR)apc_user;
    BOOL send_completion = FALSE, async_write, append_write = FALSE, timeout_init_done = FALSE;
    LARGE_INTEGER offset_eof;

    TRACE( "(%p,%p,%p,%p,%p,%p,0x%08x,%p,%p)\n",
           handle, event, apc, apc_user, io, buffer, length, offset, key );

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!io) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_write_unchecked( io, sizeof(*io) );
            if (key)
            {
                if ((ULONG_PTR)key & 3) probe_status = STATUS_DATATYPE_MISALIGNMENT;
                else probe_read_unchecked( key, sizeof(*key) );
            }
            if (!probe_status && offset)
            {
                if ((ULONG_PTR)offset & 3) probe_status = STATUS_DATATYPE_MISALIGNMENT;
                else probe_read_unchecked( offset, sizeof(*offset) );
            }
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    status = server_get_unix_fd( handle, FILE_WRITE_DATA, &unix_handle, &needs_close, &type, &options );
    if (status == STATUS_ACCESS_DENIED)
    {
        status = server_get_unix_fd( handle, FILE_APPEND_DATA, &unix_handle,
                                     &needs_close, &type, &options );
        append_write = TRUE;
    }
    if (status && status != STATUS_BAD_DEVICE_TYPE) return status;

    async_write = !(options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT));

    if (!virtual_check_buffer_for_read( buffer, length ))
    {
        if (status == STATUS_BAD_DEVICE_TYPE)
        {
            if (event) NtResetEvent( event, NULL );
            return STATUS_INVALID_USER_BUFFER;
        }
        status = STATUS_INVALID_USER_BUFFER;
        goto err;
    }

    if (status == STATUS_BAD_DEVICE_TYPE)
        return server_write_file( handle, event, apc, apc_user, io, buffer, length, offset, key );

    if (type == FD_TYPE_DIR)
    {
        status = STATUS_INVALID_DEVICE_REQUEST;
        goto err;
    }
    if (type == FD_TYPE_FILE)
    {
        if (async_write &&
            (!offset || (offset->QuadPart < 0 && offset->QuadPart != FILE_WRITE_TO_END_OF_FILE)))
        {
            status = STATUS_INVALID_PARAMETER;
            goto err;
        }
        if (options & FILE_NO_INTERMEDIATE_BUFFERING)
        {
            if ((length & 511) || (offset && offset->QuadPart >= 0 && (offset->QuadPart & 511)))
            {
                status = STATUS_INVALID_PARAMETER;
                goto err;
            }
        }

        if (append_write)
        {
            offset_eof.QuadPart = FILE_WRITE_TO_END_OF_FILE;
            offset = &offset_eof;
        }

        if (offset && offset->QuadPart != FILE_USE_FILE_POINTER_POSITION)
        {
            off_t off = offset->QuadPart;

            if (offset->QuadPart == FILE_WRITE_TO_END_OF_FILE)
            {
                struct stat st;

                if (fstat( unix_handle, &st ) == -1)
                {
                    status = errno_to_status( errno );
                    goto done;
                }
                off = st.st_size;
            }
            else if (offset->QuadPart < 0)
            {
                status = STATUS_INVALID_PARAMETER;
                goto done;
            }

            if ((status = check_file_lock_range( handle, unix_handle, off, length, key, TRUE )))
                goto err;

            /* async I/O doesn't make sense on regular files */
            while ((result = pwrite( unix_handle, buffer, length, off )) == -1)
            {
                if (errno != EINTR)
                {
                    if (errno == EFAULT) status = STATUS_INVALID_USER_BUFFER;
                    else status = errno_to_status( errno );
                    goto done;
                }
            }

            if (!async_write) /* update file pointer position */
                lseek( unix_handle, off + result, SEEK_SET );

            if (result > 0) vdl_on_write( unix_handle, off + result );
            total = result;
            status = STATUS_SUCCESS;
            goto done;
        }
        else if (length && server_has_active_file_locks())
        {
            off_t cur = lseek( unix_handle, 0, SEEK_CUR );
            if (cur != (off_t)-1 &&
                (status = check_file_lock_range( handle, unix_handle, cur, length, key, TRUE )))
                goto err;
        }
    }
    else if (type == FD_TYPE_SERIAL || type == FD_TYPE_DEVICE)
    {
        if (async_write &&
            (!offset || (offset->QuadPart < 0 && offset->QuadPart != FILE_WRITE_TO_END_OF_FILE)))
        {
            status = STATUS_INVALID_PARAMETER;
            goto done;
        }
    }
    else if (type == FD_TYPE_SOCKET)
    {
        status = sock_write( handle, unix_handle, event, apc, apc_user, io, buffer, length );
        if (needs_close) close( unix_handle );
        return status;
    }

    for (;;)
    {
        result = write( unix_handle, (const char *)buffer + total, length - total );

        if (result >= 0)
        {
            total += result;
            if (total == length)
            {
                if (type == FD_TYPE_FILE && total > 0 && __atomic_load_n( &vdl_cache_count, __ATOMIC_ACQUIRE ))
                {
                    off_t pos = lseek( unix_handle, 0, SEEK_CUR );
                    if (pos > 0) vdl_on_write( unix_handle, pos );
                }
                status = STATUS_SUCCESS;
                goto done;
            }
            if (type == FD_TYPE_FILE) continue;  /* no async I/O on regular files */
        }
        else if (errno != EAGAIN)
        {
            if (errno == EINTR) continue;
            if (!total)
            {
                if (errno == EFAULT) status = STATUS_INVALID_USER_BUFFER;
                else status = errno_to_status( errno );
            }
            goto err;
        }

        if (async_write)
        {
            struct async_fileio_write *fileio;

            fileio = (struct async_fileio_write *)alloc_fileio( sizeof(*fileio), async_write_proc );
            if (!fileio)
            {
                status = STATUS_NO_MEMORY;
                goto err;
            }
            fileio->handle = handle;
            fileio->already = total;
            fileio->count = length;
            fileio->buffer = buffer;

            SERVER_START_REQ( register_async )
            {
                req->type   = ASYNC_TYPE_WRITE;
                req->count  = length;
                req->async  = server_async( handle, &fileio->io, event, apc, apc_user, iosb_ptr );
                status = wine_server_call( req );
            }
            SERVER_END_REQ;

            if (status != STATUS_PENDING) free( fileio );
            goto err;
        }
        else  /* synchronous write, wait for the fd to become ready */
        {
            struct pollfd pfd;
            int ret, timeout;

            if (!timeout_init_done)
            {
                timeout_init_done = TRUE;
                if ((status = get_io_timeouts( handle, type, length, FALSE, &timeouts )))
                    goto err;
                if (event) NtResetEvent( event, NULL );
            }
            timeout = get_next_io_timeout( &timeouts, total );

            pfd.fd = unix_handle;
            pfd.events = POLLOUT;

            if (!timeout || !(ret = poll( &pfd, 1, timeout )))
            {
                /* return with what we got so far */
                status = total ? STATUS_SUCCESS : STATUS_TIMEOUT;
                goto done;
            }
            if (ret == -1 && errno != EINTR)
            {
                status = errno_to_status( errno );
                goto done;
            }
            /* will now restart the write */
        }
    }

done:
    send_completion = cvalue != 0;

err:
    if (needs_close) close( unix_handle );

    if (type == FD_TYPE_SERIAL && (status == STATUS_SUCCESS || status == STATUS_PENDING))
        set_pending_write( handle );

    if (status == STATUS_SUCCESS)
    {
        set_sync_iosb( io, status, total, options );
        TRACE("= SUCCESS (%u)\n", total);
        if (event) NtSetEvent( event, NULL );
        if (apc) NtQueueApcThread( GetCurrentThread(), (PNTAPCFUNC)apc, (ULONG_PTR)apc_user, iosb_ptr, 0 );
    }
    else
    {
        TRACE("= 0x%08x\n", status);
        if (status != STATUS_PENDING && event) NtResetEvent( event, NULL );
    }

    ret_status = async_write && type == FD_TYPE_FILE && status == STATUS_SUCCESS ? STATUS_PENDING : status;
    if (send_completion && async_write)
        add_completion( handle, cvalue, status, total, ret_status == STATUS_PENDING );
    return ret_status;
}


/******************************************************************************
 *              NtWriteFileGather   (NTDLL.@)
 */
NTSTATUS WINAPI NtWriteFileGather( HANDLE file, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                                   IO_STATUS_BLOCK *io, FILE_SEGMENT_ELEMENT *segments,
                                   ULONG length, LARGE_INTEGER *offset, ULONG *key )
{
    int result, unix_handle, needs_close;
    unsigned int options, status;
    UINT pos = 0, total = 0, seg_count, i;
    ULONG rem = length;
    off_t write_off;
    enum server_fd_type type;
    const ULONG seg_align = in_wow64_call() ? 4 : 8;

    TRACE( "(%p,%p,%p,%p,%p,%p,0x%08x,%p,%p)\n",
           file, event, apc, apc_user, io, segments, length, offset, key );

    if (!probe_iosb_for_write( io )) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)segments & (seg_align - 1)) return STATUS_DATATYPE_MISALIGNMENT;
    if (offset)
    {
        if ((ULONG_PTR)offset & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( offset, sizeof(*offset) )) return STATUS_ACCESS_VIOLATION;
    }
    if (key)
    {
        if ((ULONG_PTR)key & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_read( key, sizeof(*key) )) return STATUS_ACCESS_VIOLATION;
    }

    status = server_get_unix_fd( file, FILE_WRITE_DATA, &unix_handle, &needs_close, &type, &options );
    if (status == STATUS_ACCESS_DENIED)
        status = server_get_unix_fd( file, FILE_APPEND_DATA, &unix_handle, &needs_close, &type, &options );
    if (status) return status;

    if ((type != FD_TYPE_FILE) ||
        (options & (FILE_SYNCHRONOUS_IO_ALERT | FILE_SYNCHRONOUS_IO_NONALERT)) ||
        !(options & FILE_NO_INTERMEDIATE_BUFFERING) ||
        !offset || (length & 511) ||
        (offset->QuadPart < 0 && offset->QuadPart != FILE_WRITE_TO_END_OF_FILE) ||
        (offset->QuadPart >= 0 && (offset->QuadPart & 511)))
    {
        status = STATUS_INVALID_PARAMETER;
        goto done;
    }

    seg_count = (length / page_size) + ((length % page_size) != 0);
    if (seg_count)
    {
        if (!segments || !virtual_check_buffer_for_read( segments, (SIZE_T)seg_count * sizeof(*segments) ))
        {
            status = STATUS_ACCESS_VIOLATION;
            goto done;
        }
        for (i = 0; i < seg_count; i++)
        {
            ULONG seg_len = (i + 1 == seg_count && (length % page_size)) ? (length % page_size) : page_size;
            if ((segments[i].Alignment & (page_size - 1)) != 0)
            {
                status = STATUS_INVALID_PARAMETER;
                goto done;
            }
            if (!segments[i].Buffer || !virtual_check_buffer_for_read( segments[i].Buffer, seg_len ))
            {
                status = STATUS_ACCESS_VIOLATION;
                goto done;
            }
        }
    }

    if (offset->QuadPart == FILE_WRITE_TO_END_OF_FILE)
    {
        struct stat st;
        if (fstat( unix_handle, &st ) == -1)
        {
            status = errno_to_status( errno );
            goto done;
        }
        write_off = st.st_size;
    }
    else write_off = offset->QuadPart;

    if (write_off < 0 || (ULONGLONG)write_off + length > (ULONGLONG)INT64_MAX)
    {
        status = STATUS_INVALID_PARAMETER;
        goto done;
    }

    if (length && (status = check_file_lock_range( file, unix_handle, write_off, length, key, TRUE )))
        goto done;

    while (rem)
    {
        result = pwrite( unix_handle, (char *)segments->Buffer + pos,
                         min( rem, page_size - pos ), write_off + total );
        if (result == -1)
        {
            if (errno == EINTR) continue;
            if (errno == EFAULT)
            {
                status = STATUS_INVALID_USER_BUFFER;
                goto done;
            }
            status = errno_to_status( errno );
            break;
        }
        if (!result)
        {
            status = STATUS_DISK_FULL;
            break;
        }
        total += result;
        rem -= result;
        if ((pos += result) == page_size)
        {
            pos = 0;
            segments++;
        }
    }

    if (total > 0) vdl_on_write( unix_handle, write_off + total );

 done:
    if (needs_close) close( unix_handle );
    if (status == STATUS_SUCCESS)
    {
        file_complete_async( file, options, event, apc, apc_user, io, status, total );
        TRACE("= SUCCESS (%u)\n", total);
    }
    else
    {
        TRACE("= 0x%08x\n", status);
        if (status != STATUS_PENDING && event) NtResetEvent( event, NULL );
    }
    return status;
}


static NTSTATUS server_set_file_info( HANDLE handle, IO_STATUS_BLOCK *io,
                                      void *ptr, ULONG len, FILE_INFORMATION_CLASS class )
{
    struct async_irp *async;
    HANDLE wait_handle;
    NTSTATUS ret;

    if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
        return STATUS_NO_MEMORY;
    async->buffer  = NULL;
    async->size    = 0;

    SERVER_START_REQ( set_file_info )
    {
        req->async = server_async( handle, &async->io, NULL, NULL, NULL, iosb_client_ptr(io) );
        req->handle = wine_server_obj_handle( handle );
        req->info_class = class;
        wine_server_add_data( req, ptr, len );
        ret = wine_server_call( req );
        wait_handle = wine_server_ptr_handle( reply->wait );
        if (wait_handle && ret != STATUS_PENDING)
        {
            io->Status      = ret;
            io->Information = 0;
        }
    }
    SERVER_END_REQ;

    if (ret != STATUS_PENDING) free( async );

    if (wait_handle) ret = wait_async( wait_handle, FALSE );

    if (ret == STATUS_NOT_IMPLEMENTED)
        FIXME( "unimplemented class %#x\n", class );
    return ret;
}


/******************************************************************************
 *              NtDeviceIoControlFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtDeviceIoControlFile( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_context,
                                       IO_STATUS_BLOCK *io, ULONG code, void *in_buffer, ULONG in_size,
                                       void *out_buffer, ULONG out_size )
{
    ULONG device = (code >> 16);
    NTSTATUS status = STATUS_NOT_SUPPORTED;

    TRACE( "(%p,%p,%p,%p,%p,0x%08x,%p,0x%08x,%p,0x%08x)\n",
           handle, event, apc, apc_context, io, code,
           in_buffer, in_size, out_buffer, out_size );

    if (!probe_iosb_for_write( io ))
        return STATUS_ACCESS_VIOLATION;

    switch (code & 3)
    {
    case METHOD_BUFFERED:
        if (in_size && (!in_buffer || !virtual_check_buffer_for_read( in_buffer, in_size )))
            return STATUS_ACCESS_VIOLATION;
        if (out_size && (!out_buffer || !virtual_check_buffer_for_write( out_buffer, out_size )))
            return STATUS_ACCESS_VIOLATION;
        break;
    case METHOD_IN_DIRECT:
        if (in_size && (!in_buffer || !virtual_check_buffer_for_read( in_buffer, in_size )))
            return STATUS_ACCESS_VIOLATION;
        if (out_size && (!out_buffer || !virtual_check_buffer_for_read( out_buffer, out_size )))
            return STATUS_ACCESS_VIOLATION;
        break;
    case METHOD_OUT_DIRECT:
        if (in_size && (!in_buffer || !virtual_check_buffer_for_read( in_buffer, in_size )))
            return STATUS_ACCESS_VIOLATION;
        if (out_size && (!out_buffer || !virtual_check_buffer_for_write( out_buffer, out_size )))
            return STATUS_ACCESS_VIOLATION;
        break;
    case METHOD_NEITHER:
        break;
    }

    /* some broken applications call this frequently with INVALID_HANDLE_VALUE,
     * and run slowly if we make a server call every time */
    if (HandleToLong( handle ) == ~0)
        return STATUS_INVALID_HANDLE;

    switch (device)
    {
    case FILE_DEVICE_BEEP:
    case FILE_DEVICE_NETWORK:
        status = sock_ioctl( handle, event, apc, apc_context, io, code, in_buffer, in_size, out_buffer, out_size );
        break;
    case FILE_DEVICE_SERIAL_PORT:
        status = serial_DeviceIoControl( handle, event, apc, apc_context, io, code,
                                         in_buffer, in_size, out_buffer, out_size );
        break;
    case FILE_DEVICE_TAPE:
        status = tape_DeviceIoControl( handle, event, apc, apc_context, io, code,
                                       in_buffer, in_size, out_buffer, out_size );
        break;
    }

    if (status == STATUS_NOT_SUPPORTED || status == STATUS_BAD_DEVICE_TYPE)
        return server_ioctl_file( handle, event, apc, apc_context, io, code,
                                  in_buffer, in_size, out_buffer, out_size );
    return status;
}


/* helper for internal ioctl calls */
NTSTATUS sync_ioctl( HANDLE file, ULONG code, void *in_buffer, ULONG in_size, void *out_buffer, ULONG out_size )
{
    IO_STATUS_BLOCK32 io32;
    IO_STATUS_BLOCK io;

    /* the 32-bit iosb is filled for overlapped file handles */
    io.Pointer = &io32;
    return NtDeviceIoControlFile( file, NULL, NULL, NULL, &io, code, in_buffer, in_size, out_buffer, out_size );
}


/* Tell Valgrind to ignore any holes in structs we will be passing to the
 * server */
static void ignore_server_ioctl_struct_holes( ULONG code, const void *in_buffer, ULONG in_size )
{
#ifdef VALGRIND_MAKE_MEM_DEFINED
# define IGNORE_STRUCT_HOLE(buf, size, t, f1, f2) \
    do { \
        if (FIELD_OFFSET(t, f1) + sizeof(((t *)0)->f1) < FIELD_OFFSET(t, f2)) \
            if ((size) >= FIELD_OFFSET(t, f2)) \
                VALGRIND_MAKE_MEM_DEFINED( \
                    (const char *)(buf) + FIELD_OFFSET(t, f1) + sizeof(((t *)0)->f1), \
                    FIELD_OFFSET(t, f2) - FIELD_OFFSET(t, f1) + sizeof(((t *)0)->f1)); \
    } while (0)

    switch (code)
    {
    case FSCTL_PIPE_WAIT:
        IGNORE_STRUCT_HOLE(in_buffer, in_size, FILE_PIPE_WAIT_FOR_BUFFER, TimeoutSpecified, Name);
        break;
    }
#endif
}


/******************************************************************************
 *              NtFsControlFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtFsControlFile( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc, void *apc_context,
                                 IO_STATUS_BLOCK *io, ULONG code, void *in_buffer, ULONG in_size,
                                 void *out_buffer, ULONG out_size )
{
    unsigned int options = 0;
    enum server_fd_type type = FD_TYPE_INVALID;
    int fd = -1, needs_close = 0;
    ULONG method = code & 3;
    ULONG_PTR size = 0;
    NTSTATUS status;

    TRACE( "(%p,%p,%p,%p,%p,0x%08x,%p,0x%08x,%p,0x%08x)\n",
           handle, event, apc, apc_context, io, code,
           in_buffer, in_size, out_buffer, out_size );

    if (!probe_iosb_for_write( io ))
        return STATUS_ACCESS_VIOLATION;

    if (method == METHOD_BUFFERED)
    {
        if (!in_buffer) in_size = 0;
        else if (in_size && !virtual_check_buffer_for_read( in_buffer, in_size ))
            return STATUS_ACCESS_VIOLATION;
        if (!out_buffer) out_size = 0;
        else if (out_size && !virtual_check_buffer_for_write( out_buffer, out_size ))
            return STATUS_ACCESS_VIOLATION;
    }
    else if (method == METHOD_IN_DIRECT || method == METHOD_OUT_DIRECT)
    {
        if (in_buffer && in_size && !virtual_check_buffer_for_read( in_buffer, in_size ))
            return STATUS_ACCESS_VIOLATION;
        if (out_buffer && out_size)
        {
            BOOL ok = (method == METHOD_IN_DIRECT)
                ? virtual_check_buffer_for_read( out_buffer, out_size )
                : virtual_check_buffer_for_write( out_buffer, out_size );
            if (!ok) return STATUS_ACCESS_VIOLATION;
        }
    }

    status = server_get_unix_fd( handle, 0, &fd, &needs_close, &type, &options );
    if (status && status != STATUS_BAD_DEVICE_TYPE)
        return status;
    if (needs_close) close( fd );
    fd = -1;
    needs_close = 0;

    ignore_server_ioctl_struct_holes( code, in_buffer, in_size );

    switch (code)
    {
    case FSCTL_PIPE_IMPERSONATE:
        FIXME("FSCTL_PIPE_IMPERSONATE: impersonating self\n");
        return server_ioctl_file( handle, event, apc, apc_context, io, code,
                                  in_buffer, in_size, out_buffer, out_size );

    case FSCTL_IS_VOLUME_MOUNTED:
        if (status == STATUS_BAD_DEVICE_TYPE)
            return server_ioctl_file( handle, event, apc, apc_context, io, code,
                                      in_buffer, in_size, out_buffer, out_size );
        if (status) return status;
        if (type != FD_TYPE_FILE && type != FD_TYPE_DIR && type != FD_TYPE_DEVICE)
            return STATUS_INVALID_DEVICE_REQUEST;
        if (event) NtResetEvent( event, NULL );
        status = STATUS_SUCCESS;
        break;

    case FSCTL_GET_RETRIEVAL_POINTERS:
    {
        RETRIEVAL_POINTERS_BUFFER *buffer = (RETRIEVAL_POINTERS_BUFFER *)out_buffer;

        FIXME("stub: FSCTL_GET_RETRIEVAL_POINTERS\n");

        if (out_size >= sizeof(RETRIEVAL_POINTERS_BUFFER))
        {
            buffer->ExtentCount                 = 1;
            buffer->StartingVcn.QuadPart        = 1;
            buffer->Extents[0].NextVcn.QuadPart = 0;
            buffer->Extents[0].Lcn.QuadPart     = 0;
            size = sizeof(RETRIEVAL_POINTERS_BUFFER);
            status = STATUS_SUCCESS;
        }
        else
        {
            status = STATUS_BUFFER_TOO_SMALL;
        }
        break;
    }

    case FSCTL_GET_OBJECT_ID:
    {
        FILE_OBJECTID_BUFFER *info = out_buffer;
        struct stat st;

        if (out_size >= sizeof(*info))
        {
            status = server_get_unix_fd( handle, 0, &fd, &needs_close, NULL, NULL );
            if (status) break;
            fstat( fd, &st );
            if (needs_close) close( fd );
            memset( info, 0, sizeof(*info) );
            memcpy( info->ObjectId, &st.st_dev, sizeof(st.st_dev) );
            memcpy( info->ObjectId + 8, &st.st_ino, sizeof(st.st_ino) );
            size = sizeof(*info);
        }
        else status = STATUS_BUFFER_TOO_SMALL;
        break;
    }

    case FSCTL_SET_SPARSE:
    {
        struct stat st;
        ULONG attr = 0;
        BOOL set_sparse = TRUE;

        status = server_get_unix_fd( handle, FILE_WRITE_DATA, &fd, &needs_close, &type, &options );
        if (status == STATUS_BAD_DEVICE_TYPE) return STATUS_INVALID_DEVICE_REQUEST;
        if (status) return status;
        if (event) NtResetEvent( event, NULL );
        if (fstat( fd, &st ) == -1) status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode)) status = STATUS_INVALID_PARAMETER;
        else
        {
            if (in_size > 0) set_sparse = (*(const BOOLEAN *)in_buffer) != 0;
            if (fd_get_file_info( handle, fd, options, &st, &attr, NULL ) == 0)
            {
                if (set_sparse) attr |= FILE_ATTRIBUTE_SPARSE_FILE;
                else attr &= ~FILE_ATTRIBUTE_SPARSE_FILE;
                fd_set_dos_attrib( fd, attr, TRUE );
            }
            status = STATUS_SUCCESS;
        }
        if (needs_close) close( fd );
        break;
    }

    case FSCTL_SET_ZERO_DATA:
    {
        struct { LARGE_INTEGER FileOffset; LARGE_INTEGER BeyondFinalZero; } zinfo;
        struct stat st;

        status = server_get_unix_fd( handle, FILE_WRITE_DATA, &fd, &needs_close, &type, &options );
        if (status == STATUS_BAD_DEVICE_TYPE) return STATUS_INVALID_DEVICE_REQUEST;
        if (status) return status;
        if (event) NtResetEvent( event, NULL );
        if (in_size < sizeof(zinfo)) status = STATUS_INVALID_PARAMETER;
        else if (fstat( fd, &st ) == -1) status = errno_to_status( errno );
        else if (!S_ISREG(st.st_mode)) status = STATUS_INVALID_PARAMETER;
        else
        {
            memcpy( &zinfo, in_buffer, sizeof(zinfo) );
            if (zinfo.FileOffset.QuadPart < 0 || zinfo.BeyondFinalZero.QuadPart < 0 ||
                zinfo.FileOffset.QuadPart > zinfo.BeyondFinalZero.QuadPart)
            {
                status = STATUS_INVALID_PARAMETER;
            }
            else
            {
                off_t start = zinfo.FileOffset.QuadPart;
                off_t end = zinfo.BeyondFinalZero.QuadPart;
                if (end > st.st_size) end = st.st_size;
                status = STATUS_SUCCESS;
                if (start < end)
                {
                    int punched = -1;
#if defined(__linux__) && defined(FALLOC_FL_PUNCH_HOLE) && defined(FALLOC_FL_KEEP_SIZE)
                    punched = fallocate( fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, start, end - start );
#endif
                    if (punched == -1)
                    {
                        static const char zeros[4096];
                        off_t cur = start;
                        while (cur < end)
                        {
                            size_t chunk = (size_t)min( (off_t)sizeof(zeros), end - cur );
                            ssize_t wr = pwrite( fd, zeros, chunk, cur );
                            if (wr == -1)
                            {
                                if (errno == EINTR) continue;
                                status = errno_to_status( errno );
                                break;
                            }
                            cur += wr;
                        }
                    }
                }
            }
        }
        if (needs_close) close( fd );
        break;
    }

    case FSCTL_QUERY_ALLOCATED_RANGES:
    {
        struct range_buf { LARGE_INTEGER FileOffset; LARGE_INTEGER Length; } req_range, *out_ranges;
        struct stat st;

        status = server_get_unix_fd( handle, FILE_READ_DATA, &fd, &needs_close, &type, &options );
        if (status == STATUS_BAD_DEVICE_TYPE) return STATUS_INVALID_DEVICE_REQUEST;
        if (status) return status;
        if (event) NtResetEvent( event, NULL );
        if (!in_buffer || in_size < sizeof(req_range))
        {
            status = STATUS_INVALID_PARAMETER;
        }
        else if (!virtual_check_buffer_for_read( in_buffer, sizeof(req_range) ) ||
                 (out_size && (!out_buffer || !virtual_check_buffer_for_write( out_buffer, out_size ))))
        {
            status = STATUS_ACCESS_VIOLATION;
        }
        else if (fstat( fd, &st ) == -1)
        {
            status = errno_to_status( errno );
        }
        else if (!S_ISREG(st.st_mode))
        {
            status = STATUS_INVALID_PARAMETER;
        }
        else
        {
            memcpy( &req_range, in_buffer, sizeof(req_range) );
            if (req_range.FileOffset.QuadPart < 0 || req_range.Length.QuadPart < 0)
            {
                status = STATUS_INVALID_PARAMETER;
            }
            else
            {
                ULONGLONG start_u = (ULONGLONG)req_range.FileOffset.QuadPart;
                ULONGLONG len_u = (ULONGLONG)req_range.Length.QuadPart;
                off_t saved_pos = lseek( fd, 0, SEEK_CUR );
                off_t cur = (off_t)start_u;
                off_t limit;
                ULONG max_entries = out_size / sizeof(req_range);
                ULONG count = 0;

                if (start_u > (ULONGLONG)st.st_size || len_u > (ULONGLONG)st.st_size - start_u)
                    limit = st.st_size;
                else
                    limit = (off_t)(start_u + len_u);
                out_ranges = out_buffer;
                status = STATUS_SUCCESS;

                while (cur < limit)
                {
                    off_t data_start, hole_start;
#ifdef SEEK_DATA
                    data_start = lseek( fd, cur, SEEK_DATA );
                    if (data_start == (off_t)-1)
                    {
                        if (errno == ENXIO) break;
                        data_start = cur;
                        hole_start = limit;
                    }
                    else
                    {
                        if (data_start >= limit) break;
                        hole_start = lseek( fd, data_start, SEEK_HOLE );
                        if (hole_start == (off_t)-1 || hole_start > limit) hole_start = limit;
                    }
#else
                    data_start = cur;
                    hole_start = limit;
#endif
                    if (hole_start <= data_start) break;
                    if (count >= max_entries)
                    {
                        status = STATUS_BUFFER_OVERFLOW;
                        break;
                    }
                    out_ranges[count].FileOffset.QuadPart = data_start;
                    out_ranges[count].Length.QuadPart = hole_start - data_start;
                    count++;
                    cur = hole_start;
                }
                if (saved_pos != (off_t)-1) lseek( fd, saved_pos, SEEK_SET );
                size = count * sizeof(req_range);
            }
        }
        if (needs_close) close( fd );
        break;
    }

    case FSCTL_GET_COMPRESSION:
        if (status == STATUS_BAD_DEVICE_TYPE || (type != FD_TYPE_FILE && type != FD_TYPE_DIR))
            return STATUS_INVALID_DEVICE_REQUEST;
        if (event) NtResetEvent( event, NULL );
        if (out_size < sizeof(USHORT))
            status = STATUS_BUFFER_TOO_SMALL;
        else
        {
            *(USHORT *)out_buffer = COMPRESSION_FORMAT_NONE;
            size = sizeof(USHORT);
            status = STATUS_SUCCESS;
        }
        break;

    case FSCTL_SET_COMPRESSION:
    {
        USHORT fmt;
        status = server_get_unix_fd( handle, FILE_READ_DATA | FILE_WRITE_DATA, &fd, &needs_close, &type, &options );
        if (status == STATUS_BAD_DEVICE_TYPE) return STATUS_INVALID_DEVICE_REQUEST;
        if (status) return status;
        if (needs_close) close( fd );
        if (event) NtResetEvent( event, NULL );
        if (in_size < sizeof(USHORT))
            status = STATUS_INVALID_PARAMETER;
        else
        {
            fmt = *(const USHORT *)in_buffer;
            status = (fmt <= 2) ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
        }
        break;
    }

    default:
        return server_ioctl_file( handle, event, apc, apc_context, io, code,
                                  in_buffer, in_size, out_buffer, out_size );
    }

    if (!NT_ERROR(status) && status != STATUS_PENDING)
        file_complete_async( handle, options, event, apc, apc_context, io, status, size );
    return status;
}


/******************************************************************************
 *              NtFlushBuffersFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushBuffersFile( HANDLE handle, IO_STATUS_BLOCK *io )
{
    return NtFlushBuffersFileEx( handle, 0, NULL, 0, io );
}


/******************************************************************************
 *              NtFlushBuffersFileEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushBuffersFileEx( HANDLE handle, ULONG flags, void *params, ULONG size, IO_STATUS_BLOCK *io )
{
    NTSTATUS ret;
    HANDLE wait_handle;
    enum server_fd_type type;
    int fd = -1, needs_close = 0;
    BOOL append_only = FALSE;

    TRACE( "(%p,0x%08x,%p,0x%08x,%p)\n", handle, flags, params, size, io );

    /* Validate flags: only 0 or a single valid FLUSH_FLAGS_* value */
    if (flags != 0 &&
        flags != FLUSH_FLAGS_FILE_DATA_ONLY &&
        flags != FLUSH_FLAGS_NO_SYNC &&
        flags != FLUSH_FLAGS_FILE_DATA_SYNC_ONLY &&
        flags != FLUSH_FLAGS_FLUSH_AND_PURGE)
        return STATUS_INVALID_PARAMETER;
    if (params || size)
        return STATUS_INVALID_PARAMETER;
    if (!io) return STATUS_INVALID_PARAMETER;
    if (!probe_iosb_for_write( io )) return STATUS_ACCESS_VIOLATION;

    ret = server_get_unix_fd( handle, FILE_WRITE_DATA, &fd, &needs_close, &type, NULL );
    if (ret == STATUS_ACCESS_DENIED)
    {
        ret = server_get_unix_fd( handle, FILE_APPEND_DATA, &fd, &needs_close, &type, NULL );
        append_only = TRUE;
    }

    if (!ret && (type == FD_TYPE_FILE || type == FD_TYPE_DIR || type == FD_TYPE_CHAR))
    {
        if (fsync(fd)) ret = errno_to_status( errno );
        io->Status      = ret;
        io->Information = 0;
    }
    else if (!ret && type == FD_TYPE_SERIAL)
    {
        ret = serial_FlushBuffersFile( fd );
    }
    else if (ret == STATUS_BAD_DEVICE_TYPE)
    {
        if (append_only)
        {
            /* Named pipes require FILE_WRITE_DATA (not FILE_APPEND_DATA) */
            ret = STATUS_ACCESS_DENIED;
        }
        else
        {
            struct async_irp *async;

            if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
                return STATUS_NO_MEMORY;
            async->buffer  = NULL;
            async->size    = 0;

            SERVER_START_REQ( flush )
            {
                req->async = server_async( handle, &async->io, NULL, NULL, NULL, iosb_client_ptr(io) );
                ret = wine_server_call( req );
                wait_handle = wine_server_ptr_handle( reply->event );
                if (wait_handle && ret != STATUS_PENDING)
                {
                    io->Status      = ret;
                    io->Information = 0;
                }
            }
            SERVER_END_REQ;

            if (ret != STATUS_PENDING) free( async );

            if (wait_handle) ret = wait_async( wait_handle, FALSE );
        }
    }

    if (needs_close) close( fd );
    return ret;
}


static NTSTATUS cancel_io( HANDLE handle, IO_STATUS_BLOCK *io, IO_STATUS_BLOCK *io_status,
                           BOOL only_thread )
{
    HANDLE cancel_handle = 0;
    unsigned int status;

    if (!probe_iosb_for_write( io_status )) return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( cancel_async )
    {
        req->handle      = wine_server_obj_handle( handle );
        req->iosb        = wine_server_client_ptr( io );
        req->only_thread = only_thread;
        if (!(status = wine_server_call( req )))
            cancel_handle = wine_server_ptr_handle( reply->cancel_handle );
    }
    SERVER_END_REQ;

    if (!status && cancel_handle)
    {
        NtWaitForSingleObject( cancel_handle, TRUE, NULL );
        NtClose( cancel_handle );
    }
    else if (status == STATUS_INVALID_HANDLE || status == STATUS_OBJECT_TYPE_MISMATCH)
    {
        return status;
    }

    io_status->Status = status;
    io_status->Information = 0;

    return status;
}


/**************************************************************************
 *           NtCancelIoFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtCancelIoFile( HANDLE handle, IO_STATUS_BLOCK *io_status )
{
    TRACE( "%p %p\n", handle, io_status );

    return cancel_io( handle, NULL, io_status, TRUE );
}


/**************************************************************************
 *           NtCancelIoFileEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtCancelIoFileEx( HANDLE handle, IO_STATUS_BLOCK *io, IO_STATUS_BLOCK *io_status )
{
    TRACE( "%p %p %p\n", handle, io, io_status );

    return cancel_io( handle, io, io_status, FALSE );
}


/**************************************************************************
 *           NtCancelSynchronousIoFile (NTDLL.@)
 */
NTSTATUS WINAPI NtCancelSynchronousIoFile( HANDLE handle, IO_STATUS_BLOCK *io, IO_STATUS_BLOCK *io_status )
{
    unsigned int status;

    TRACE( "(%p %p %p)\n", handle, io, io_status );

    if (!probe_iosb_for_write( io_status )) return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( cancel_sync )
    {
        req->handle = wine_server_obj_handle( handle );
        req->iosb   = wine_server_client_ptr( io );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    if (status == STATUS_SUCCESS || status == STATUS_NOT_FOUND)
    {
        io_status->Status = status;
        io_status->Information = 0;
    }
    return status;
}

/******************************************************************
 *           NtLockFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtLockFile( HANDLE file, HANDLE event, PIO_APC_ROUTINE apc, void *apc_user,
                            IO_STATUS_BLOCK *io_status, LARGE_INTEGER *offset,
                            LARGE_INTEGER *count, ULONG key, BOOLEAN dont_wait, BOOLEAN exclusive )
{
    static int warn;
    unsigned int ret;
    HANDLE handle;
    BOOLEAN async;

    TRACE( "%p %p %p %p %p %p %p %#x %u %u\n",
           file, event, apc, apc_user, io_status, offset, count, key, dont_wait, exclusive );

    if (!io_status || !offset || !count) return STATUS_ACCESS_VIOLATION;
    if (((ULONG_PTR)offset & 3) || ((ULONG_PTR)count & 3)) return STATUS_DATATYPE_MISALIGNMENT;
    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        __TRY
        {
            probe_write_unchecked( io_status, sizeof(*io_status) );
            probe_read_unchecked( offset, sizeof(*offset) );
            probe_read_unchecked( count, sizeof(*count) );
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    if (apc_user && !apc && !warn++) FIXME( "I/O completion on lock not implemented yet\n" );

    {
        ACCESS_MASK granted = 0;
        NTSTATUS acc_status = server_get_fd_info( file, &granted, NULL, NULL );
        if (acc_status) return acc_status;
        if (!(granted & (FILE_READ_DATA | FILE_WRITE_DATA))) return STATUS_ACCESS_DENIED;
    }

    if (event)
    {
        NTSTATUS ev_status = NtResetEvent( event, NULL );
        if (ev_status) return ev_status;
    }

    for (;;)
    {
        SERVER_START_REQ( lock_file )
        {
            req->handle      = wine_server_obj_handle( file );
            req->offset      = offset->QuadPart;
            req->count       = count->QuadPart;
            req->key         = key;
            req->shared      = !exclusive;
            req->wait        = !dont_wait;
            ret = wine_server_call( req );
            handle = wine_server_ptr_handle( reply->handle );
            async  = reply->overlapped;
        }
        SERVER_END_REQ;
        if (ret != STATUS_PENDING)
        {
            if (ret == STATUS_SUCCESS)
            {
                __atomic_store_n( &process_locks_used, 1, __ATOMIC_RELAXED );
                io_status->Status = STATUS_SUCCESS;
                io_status->Information = 0;
                if (event) NtSetEvent( event, NULL );
                if (apc) NtQueueApcThread( GetCurrentThread(), (PNTAPCFUNC)apc,
                                           (ULONG_PTR)apc_user, iosb_client_ptr( io_status ), 0 );
            }
            else if (ret == STATUS_LOCK_NOT_GRANTED)
            {
                io_status->Status = ret;
                io_status->Information = 0;
            }
            return ret;
        }
        if (async)
        {
            FIXME( "Async I/O lock wait not implemented, might deadlock\n" );
            if (handle) NtClose( handle );
            return STATUS_PENDING;
        }
        if (handle)
        {
            NtWaitForSingleObject( handle, FALSE, NULL );
            NtClose( handle );
        }
        else  /* Unix lock conflict, sleep a bit and retry */
        {
            LARGE_INTEGER time;
            time.QuadPart = -100 * (ULONGLONG)10000;
            NtDelayExecution( FALSE, &time );
        }
    }
}


/******************************************************************
 *           NtUnlockFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtUnlockFile( HANDLE handle, IO_STATUS_BLOCK *io_status, LARGE_INTEGER *offset,
                              LARGE_INTEGER *count, ULONG key )
{
    unsigned int status;

    if (!io_status || !offset || !count) return STATUS_ACCESS_VIOLATION;
    if (((ULONG_PTR)offset & 3) || ((ULONG_PTR)count & 3)) return STATUS_DATATYPE_MISALIGNMENT;
    if (!probe_iosb_for_write( io_status )) return STATUS_ACCESS_VIOLATION;
    if (!virtual_check_buffer_for_read( offset, sizeof(*offset) ) ||
        !virtual_check_buffer_for_read( count, sizeof(*count) ))
        return STATUS_ACCESS_VIOLATION;

    TRACE( "%p %p %s %s %#x\n",
           handle, io_status, wine_dbgstr_longlong(offset->QuadPart),
           wine_dbgstr_longlong(count->QuadPart), key );

    SERVER_START_REQ( unlock_file )
    {
        req->handle = wine_server_obj_handle( handle );
        req->offset = offset->QuadPart;
        req->count  = count->QuadPart;
        req->key    = key;
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    if (status == STATUS_SUCCESS || status == STATUS_RANGE_NOT_LOCKED)
    {
        io_status->Status = status;
        io_status->Information = 0;
    }
    return status;
}


static BOOL read_changes_apc( void *user, ULONG_PTR *info, unsigned int *status )
{
    struct async_fileio_read_changes *fileio = user;
    int size = 0;

    if (*status == STATUS_ALERTED)
    {
        SERVER_START_REQ( read_change )
        {
            req->handle = wine_server_obj_handle( fileio->handle );
            wine_server_set_reply( req, fileio->data, fileio->data_size );
            *status = wine_server_call( req );
            size = wine_server_reply_size( reply );
        }
        SERVER_END_REQ;

        if (*status == STATUS_SUCCESS && fileio->buffer)
        {
            FILE_NOTIFY_INFORMATION *pfni = fileio->buffer;
            int i, left = fileio->buffer_size;
            DWORD *last_entry_offset = NULL;
            struct filesystem_event *event = (struct filesystem_event*)fileio->data;

            while (size && left >= sizeof(*pfni))
            {
                DWORD len = (left - offsetof(FILE_NOTIFY_INFORMATION, FileName)) / sizeof(WCHAR);

                /* convert to an NT style path */
                for (i = 0; i < event->len; i++)
                    if (event->name[i] == '/') event->name[i] = '\\';

                pfni->Action = event->action;
                pfni->FileNameLength = ntdll_umbstowcs( event->name, event->len, pfni->FileName, len );
                last_entry_offset = &pfni->NextEntryOffset;

                if (pfni->FileNameLength == len) break;

                i = offsetof(FILE_NOTIFY_INFORMATION, FileName[pfni->FileNameLength]);
                pfni->FileNameLength *= sizeof(WCHAR);
                pfni->NextEntryOffset = i;
                pfni = (FILE_NOTIFY_INFORMATION*)((char*)pfni + i);
                left -= i;

                i = (offsetof(struct filesystem_event, name[event->len])
                     + sizeof(int)-1) / sizeof(int) * sizeof(int);
                event = (struct filesystem_event*)((char*)event + i);
                size -= i;
            }

            if (size)
            {
                *status = STATUS_NOTIFY_ENUM_DIR;
                size = 0;
            }
            else
            {
                if (last_entry_offset) *last_entry_offset = 0;
                size = fileio->buffer_size - left;
            }
        }
        else
        {
            *status = STATUS_NOTIFY_ENUM_DIR;
            size = 0;
        }
    }

    *info = size;
    release_fileio( &fileio->io );
    return TRUE;
}

#define FILE_NOTIFY_ALL        (  \
 FILE_NOTIFY_CHANGE_FILE_NAME   | \
 FILE_NOTIFY_CHANGE_DIR_NAME    | \
 FILE_NOTIFY_CHANGE_ATTRIBUTES  | \
 FILE_NOTIFY_CHANGE_SIZE        | \
 FILE_NOTIFY_CHANGE_LAST_WRITE  | \
 FILE_NOTIFY_CHANGE_LAST_ACCESS | \
 FILE_NOTIFY_CHANGE_CREATION    | \
 FILE_NOTIFY_CHANGE_SECURITY   )

/******************************************************************************
 *              NtNotifyChangeDirectoryFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtNotifyChangeDirectoryFile( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc,
                                             void *apc_context, IO_STATUS_BLOCK *iosb, void *buffer,
                                             ULONG buffer_size, ULONG filter, BOOLEAN subtree )
{
    struct async_fileio_read_changes *fileio;
    unsigned int status;
    ULONG size = max( 4096, buffer_size );

    TRACE( "%p %p %p %p %p %p %u %u %d\n",
           handle, event, apc, apc_context, iosb, buffer, buffer_size, filter, subtree );

    if (!iosb) return STATUS_ACCESS_VIOLATION;
    if (filter == 0 || (filter & ~FILE_NOTIFY_ALL)) return STATUS_INVALID_PARAMETER;

    fileio = (struct async_fileio_read_changes *)alloc_fileio(
        offsetof(struct async_fileio_read_changes, data[size]), read_changes_apc );
    if (!fileio) return STATUS_NO_MEMORY;

    fileio->handle      = handle;
    fileio->buffer      = buffer;
    fileio->buffer_size = buffer_size;
    fileio->data_size   = size;

    SERVER_START_REQ( read_directory_changes )
    {
        req->filter    = filter;
        req->want_data = (buffer != NULL);
        req->subtree   = subtree;
        req->async     = server_async( handle, &fileio->io, event, apc, apc_context, iosb_client_ptr(iosb) );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    if (status != STATUS_PENDING) free( fileio );
    return status;
}


#if defined(__FreeBSD__) || defined(__FreeBSD_kernel__) || defined(__NetBSD__) || defined(__OpenBSD__) || defined(__DragonFly__) || defined(__APPLE__)
/* helper for FILE_GetDeviceInfo to hide some platform differences in fstatfs */
static inline void get_device_info_fstatfs( FILE_FS_DEVICE_INFORMATION *info, const char *fstypename,
                                            unsigned int flags )
{
    if (!strcmp("cd9660", fstypename) || !strcmp("udf", fstypename))
    {
        info->DeviceType = FILE_DEVICE_CD_ROM_FILE_SYSTEM;
        /* Don't assume read-only, let the mount options set it below */
        info->Characteristics |= FILE_REMOVABLE_MEDIA;
    }
    else if (!strcmp("nfs", fstypename) || !strcmp("nwfs", fstypename) ||
             !strcmp("smbfs", fstypename) || !strcmp("afpfs", fstypename))
    {
        info->DeviceType = FILE_DEVICE_NETWORK_FILE_SYSTEM;
        info->Characteristics |= FILE_REMOTE_DEVICE;
    }
    else if (!strcmp("procfs", fstypename))
        info->DeviceType = FILE_DEVICE_VIRTUAL_DISK;
    else
        info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;

    if (flags & MNT_RDONLY)
        info->Characteristics |= FILE_READ_ONLY_DEVICE;

    if (!(flags & MNT_LOCAL))
    {
        info->DeviceType = FILE_DEVICE_NETWORK_FILE_SYSTEM;
        info->Characteristics |= FILE_REMOTE_DEVICE;
    }
}
#endif

static inline BOOL is_device_placeholder( int fd )
{
    static const char wine_placeholder[] = "Wine device placeholder";
    char buffer[sizeof(wine_placeholder)-1];

    if (pread( fd, buffer, sizeof(wine_placeholder) - 1, 0 ) != sizeof(wine_placeholder) - 1)
        return FALSE;
    return !memcmp( buffer, wine_placeholder, sizeof(wine_placeholder) - 1 );
}

NTSTATUS get_device_info( int fd, FILE_FS_DEVICE_INFORMATION *info )
{
    struct stat st;

    info->Characteristics = 0;
    if (fstat( fd, &st ) < 0) return errno_to_status( errno );
    if (S_ISCHR( st.st_mode ))
    {
        info->DeviceType = FILE_DEVICE_UNKNOWN;
#ifdef linux
        switch(major(st.st_rdev))
        {
        case MEM_MAJOR:
            info->DeviceType = FILE_DEVICE_NULL;
            break;
        case TTY_MAJOR:
            info->DeviceType = FILE_DEVICE_SERIAL_PORT;
            break;
        case LP_MAJOR:
            info->DeviceType = FILE_DEVICE_PARALLEL_PORT;
            break;
        case SCSI_TAPE_MAJOR:
            info->DeviceType = FILE_DEVICE_TAPE;
            break;
        }
#elif defined(__FreeBSD__) || defined(__FreeBSD_kernel__) || defined(__APPLE__)
        {
            int d_type;
            if (ioctl(fd, FIODTYPE, &d_type) == 0)
            {
                switch(d_type)
                {
                case D_TAPE:
                    info->DeviceType = FILE_DEVICE_TAPE;
                    break;
                case D_DISK:
                    info->DeviceType = FILE_DEVICE_DISK;
#if defined(__APPLE__)
                    if (major(st.st_rdev) == 3 && minor(st.st_rdev) == 2) info->DeviceType = FILE_DEVICE_NULL;
#endif
                    break;
                case D_TTY:
                    info->DeviceType = FILE_DEVICE_SERIAL_PORT;
                    break;
#if defined(__FreeBSD__) || defined(__FreeBSD_kernel__)
                case D_MEM:
                    info->DeviceType = FILE_DEVICE_NULL;
                    break;
#endif
                }
                /* no special d_type for parallel ports */
            }
        }
#endif
    }
    else if (S_ISBLK( st.st_mode ))
    {
        info->DeviceType = FILE_DEVICE_DISK;
    }
    else if (S_ISFIFO( st.st_mode ) || S_ISSOCK( st.st_mode ))
    {
        info->DeviceType = FILE_DEVICE_NAMED_PIPE;
    }
    else if (is_device_placeholder( fd ))
    {
        info->DeviceType = FILE_DEVICE_DISK;
    }
    else  /* regular file or directory */
    {
#if defined(linux) && defined(HAVE_FSTATFS)
        struct statfs stfs;

        /* check for floppy disk */
        if (major(st.st_dev) == FLOPPY_MAJOR)
            info->Characteristics |= FILE_REMOVABLE_MEDIA;

        if (fstatfs( fd, &stfs ) < 0) stfs.f_type = 0;
        switch (stfs.f_type)
        {
        case 0x9660:      /* iso9660 */
        case 0x9fa1:      /* supermount */
        case 0x15013346:  /* udf */
            info->DeviceType = FILE_DEVICE_CD_ROM_FILE_SYSTEM;
            info->Characteristics |= FILE_REMOVABLE_MEDIA|FILE_READ_ONLY_DEVICE;
            break;
        case 0x6969:  /* nfs */
        case 0xff534d42: /* cifs */
        case 0xfe534d42: /* smb2 */
        case 0x517b:  /* smbfs */
        case 0x564c:  /* ncpfs */
            info->DeviceType = FILE_DEVICE_NETWORK_FILE_SYSTEM;
            info->Characteristics |= FILE_REMOTE_DEVICE;
            break;
        case 0x1373:      /* devfs */
        case 0x9fa0:      /* procfs */
            info->DeviceType = FILE_DEVICE_VIRTUAL_DISK;
            break;
        case 0x01021994:  /* tmpfs */
        case 0x28cd3d45:  /* cramfs */
            /* Don't map these to FILE_DEVICE_VIRTUAL_DISK by default. Virtual
             * filesystems are rare on Windows, and some programs refuse to
             * recognize them as valid. */
        default:
            info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
            break;
        }
#elif defined(__FreeBSD__) || defined(__FreeBSD_kernel__) || defined(__OpenBSD__) || defined(__DragonFly__) || defined(__APPLE__)
        struct statfs stfs;

        if (fstatfs( fd, &stfs ) < 0)
            info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
        else
            get_device_info_fstatfs( info, stfs.f_fstypename, stfs.f_flags );
#elif defined(__NetBSD__)
        struct statvfs stfs;

        if (fstatvfs( fd, &stfs) < 0)
            info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
        else
            get_device_info_fstatfs( info, stfs.f_fstypename, stfs.f_flag );
#elif defined(sun)
        /* Use dkio to work out device types */
        {
# include <sys/dkio.h>
# include <sys/vtoc.h>
            struct dk_cinfo dkinf;
            int retval = ioctl(fd, DKIOCINFO, &dkinf);
            if(retval==-1){
                WARN("Unable to get disk device type information - assuming a disk like device\n");
                info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
            }
            switch (dkinf.dki_ctype)
            {
            case DKC_CDROM:
                info->DeviceType = FILE_DEVICE_CD_ROM_FILE_SYSTEM;
                info->Characteristics |= FILE_REMOVABLE_MEDIA|FILE_READ_ONLY_DEVICE;
                break;
            case DKC_NCRFLOPPY:
            case DKC_SMSFLOPPY:
            case DKC_INTEL82072:
            case DKC_INTEL82077:
                info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
                info->Characteristics |= FILE_REMOVABLE_MEDIA;
                break;
            case DKC_MD:
            /* Don't map these to FILE_DEVICE_VIRTUAL_DISK by default. Virtual
             * filesystems are rare on Windows, and some programs refuse to
             * recognize them as valid. */
            default:
                info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
            }
        }
#else
        static int warned;
        if (!warned++) FIXME( "device info not properly supported on this platform\n" );
        info->DeviceType = FILE_DEVICE_DISK_FILE_SYSTEM;
#endif
        info->Characteristics |= FILE_DEVICE_IS_MOUNTED;
    }
    return STATUS_SUCCESS;
}


/******************************************************************************
 *              NtQueryVolumeInformationFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryVolumeInformationFile( HANDLE handle, IO_STATUS_BLOCK *io,
                                              void *buffer, ULONG length,
                                              FS_INFORMATION_CLASS info_class )
{
    static const struct { size_t min_len; ACCESS_MASK access; } fs_query_table[FileFsMaximumInformation] =
    {
        [FileFsVolumeInformation]      = { 24, 0 },
        [FileFsSizeInformation]        = { 24, 0 },
        [FileFsDeviceInformation]      = { 8,  0 },
        [FileFsAttributeInformation]   = { 16, 0 },
        [FileFsControlInformation]     = { 48, FILE_READ_DATA },
        [FileFsFullSizeInformation]    = { 32, 0 },
        [FileFsObjectIdInformation]    = { 64, 0 },
        [FileFsDriverPathInformation]  = { 12, 0 },
        [FileFsVolumeFlagsInformation] = { 4,  FILE_READ_ATTRIBUTES },
        [FileFsSectorSizeInformation]  = { 28, 0 },
        [FileFsDataCopyInformation]    = { 4,  0 },
        [FileFsMetadataSizeInformation]= { 16, 0 },
        [FileFsFullSizeInformationEx]  = { 96, 0 },
        [FileFsGuidInformation]        = { 16, 0 },
    };

    int fd = -1, needs_close = 0;
    enum server_fd_type type;
    ACCESS_MASK req_access;
    unsigned int status;
    ULONG_PTR written = 0;

    /* Step 1: Class validation (IoStatusBlock untouched) */
    if ((int)info_class <= 0 || info_class >= FileFsMaximumInformation || !fs_query_table[info_class].min_len)
        return STATUS_INVALID_INFO_CLASS;

    /* Step 2: MinLength validation (IoStatusBlock untouched) */
    if (length < fs_query_table[info_class].min_len)
        return STATUS_INFO_LENGTH_MISMATCH;

    /* Step 3: Probe IoStatusBlock & buffer (IoStatusBlock untouched) */
    if (!buffer || !probe_iosb_and_buf_write( io, buffer, length ))
        return STATUS_ACCESS_VIOLATION;

    /* Step 4: Handle & access validation (IoStatusBlock untouched) */
    req_access = fs_query_table[info_class].access;
    status = server_get_unix_fd( handle, req_access, &fd, &needs_close, &type, NULL );
    if (status == STATUS_BAD_DEVICE_TYPE)
    {
        struct async_irp *async;
        HANDLE wait_handle;

        if (req_access)
        {
            ACCESS_MASK granted = 0;
            NTSTATUS acc_status = server_get_fd_info( handle, &granted, NULL, NULL );
            if (acc_status) return acc_status;
            if ((granted & req_access) != req_access) return STATUS_ACCESS_DENIED;
        }

        if (!(async = (struct async_irp *)alloc_fileio( sizeof(*async), irp_completion )))
            return STATUS_NO_MEMORY;
        async->buffer  = buffer;
        async->size    = length;

        SERVER_START_REQ( get_volume_info )
        {
            req->async = server_async( handle, &async->io, NULL, NULL, NULL, iosb_client_ptr(io) );
            req->handle = wine_server_obj_handle( handle );
            req->info_class = info_class;
            wine_server_set_reply( req, buffer, length );
            status = wine_server_call( req );
            if (status == STATUS_SUCCESS || status == STATUS_BUFFER_OVERFLOW)
            {
                io->Status = status;
                io->Information = wine_server_reply_size( reply );
            }
            wait_handle = wine_server_ptr_handle( reply->wait );
        }
        SERVER_END_REQ;
        if (status != STATUS_PENDING) free( async );
        if (wait_handle) status = wait_async( wait_handle, FALSE );
        if (status && info_class == FileFsDeviceInformation && length >= sizeof(FILE_FS_DEVICE_INFORMATION))
        {
            FILE_MAILSLOT_QUERY_INFORMATION ms_info;
            IO_STATUS_BLOCK tmp_io;
            IO_STATUS_BLOCK32 tmp_io32;
            tmp_io.Pointer = &tmp_io32;
            if (!NtQueryInformationFile( handle, &tmp_io, &ms_info, sizeof(ms_info), FileMailslotQueryInformation ))
            {
                FILE_FS_DEVICE_INFORMATION *dev = buffer;
                dev->DeviceType = FILE_DEVICE_MAILSLOT;
                dev->Characteristics = 0;
                io->Information = sizeof(*dev);
                io->Status = STATUS_SUCCESS;
                return STATUS_SUCCESS;
            }
        }
        return status;
    }
    else if (status) return status;

    if (req_access & ~(FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA))
    {
        ACCESS_MASK granted = 0;
        NTSTATUS acc_status = server_get_fd_info( handle, &granted, NULL, NULL );
        if (acc_status || (granted & req_access) != req_access)
        {
            if (needs_close) close( fd );
            return acc_status ? acc_status : STATUS_ACCESS_DENIED;
        }
    }

    if (type == FD_TYPE_FILE)
    {
        static const WCHAR sectionW[] = {'S','e','c','t','i','o','n'};
        union
        {
            struct object_type_info info;
            char buf[sizeof(struct object_type_info) + 64];
        } type_buf;

        SERVER_START_REQ( get_object_type )
        {
            req->handle = wine_server_obj_handle( handle );
            wine_server_set_reply( req, &type_buf, sizeof(type_buf) );
            if (!wine_server_call( req ) &&
                type_buf.info.name_len == sizeof(sectionW) &&
                !memcmp( &type_buf.info + 1, sectionW, sizeof(sectionW) ))
            {
                status = STATUS_OBJECT_TYPE_MISMATCH;
            }
        }
        SERVER_END_REQ;
        if (status)
        {
            if (needs_close) close( fd );
            return status;
        }
    }

    switch( info_class )
    {
    case FileFsSizeInformation:
        {
            FILE_FS_SIZE_INFORMATION *info = buffer;
            FILE_FS_FULL_SIZE_INFORMATION full_info;

            if ((status = get_full_size_info(fd, &full_info)) == STATUS_SUCCESS)
            {
                info->TotalAllocationUnits = full_info.TotalAllocationUnits;
                info->AvailableAllocationUnits = full_info.CallerAvailableAllocationUnits;
                info->SectorsPerAllocationUnit = full_info.SectorsPerAllocationUnit;
                info->BytesPerSector = full_info.BytesPerSector;
                written = sizeof(*info);
            }
        }
        break;

    case FileFsDeviceInformation:
        {
            FILE_FS_DEVICE_INFORMATION *info = buffer;

            if ((status = get_device_info( fd, info )) == STATUS_SUCCESS)
                written = sizeof(*info);
        }
        break;

    case FileFsAttributeInformation:
    {
        static const WCHAR fatW[] = {'F','A','T'};
        static const WCHAR fat32W[] = {'F','A','T','3','2'};
        static const WCHAR ntfsW[] = {'N','T','F','S'};
        static const WCHAR cdfsW[] = {'C','D','F','S'};
        static const WCHAR udfW[] = {'U','D','F'};

        FILE_FS_ATTRIBUTE_INFORMATION *info = buffer;
        struct mountmgr_unix_drive drive;
        enum mountmgr_fs_type fs_type = MOUNTMGR_FS_TYPE_NTFS;
        ULONG full_len, avail = length - offsetof( FILE_FS_ATTRIBUTE_INFORMATION, FileSystemName );

        if (!get_mountmgr_fs_info( handle, fd, &drive, sizeof(drive) )) fs_type = drive.fs_type;
        else
        {
            struct statfs stfs;

            if (!fstatfs( fd, &stfs ))
            {
#if defined(linux) && defined(HAVE_FSTATFS)
                switch (stfs.f_type)
                {
                case 0x9660:
                    fs_type = MOUNTMGR_FS_TYPE_ISO9660;
                    break;
                case 0x15013346:
                    fs_type = MOUNTMGR_FS_TYPE_UDF;
                    break;
                case 0x4d44:
                    fs_type = MOUNTMGR_FS_TYPE_FAT32;
                    break;
                }
#elif defined(__FreeBSD__) || defined(__FreeBSD_kernel__) || defined(__OpenBSD__) || defined(__DragonFly__) || defined(__APPLE__)
                if (!strcmp( stfs.f_fstypename, "cd9660" ))
                    fs_type = MOUNTMGR_FS_TYPE_ISO9660;
                else if (!strcmp( stfs.f_fstypename, "udf" ))
                    fs_type = MOUNTMGR_FS_TYPE_UDF;
                else if (!strcmp( stfs.f_fstypename, "msdos" )) /* FreeBSD < 5, Apple */
                    fs_type = MOUNTMGR_FS_TYPE_FAT32;
                else if (!strcmp( stfs.f_fstypename, "msdosfs" )) /* FreeBSD >= 5 */
                    fs_type = MOUNTMGR_FS_TYPE_FAT32;
#endif
            }
        }

        switch (fs_type)
        {
        case MOUNTMGR_FS_TYPE_ISO9660:
            info->FileSystemAttributes = FILE_READ_ONLY_VOLUME;
            info->MaximumComponentNameLength = 221;
            full_len = sizeof(cdfsW);
            info->FileSystemNameLength = min( full_len, avail );
            memcpy(info->FileSystemName, cdfsW, info->FileSystemNameLength);
            break;
        case MOUNTMGR_FS_TYPE_UDF:
            info->FileSystemAttributes = FILE_READ_ONLY_VOLUME | FILE_UNICODE_ON_DISK | FILE_CASE_SENSITIVE_SEARCH;
            info->MaximumComponentNameLength = 255;
            full_len = sizeof(udfW);
            info->FileSystemNameLength = min( full_len, avail );
            memcpy(info->FileSystemName, udfW, info->FileSystemNameLength);
            break;
        case MOUNTMGR_FS_TYPE_FAT:
            info->FileSystemAttributes = FILE_CASE_PRESERVED_NAMES;
            info->MaximumComponentNameLength = 255;
            full_len = sizeof(fatW);
            info->FileSystemNameLength = min( full_len, avail );
            memcpy(info->FileSystemName, fatW, info->FileSystemNameLength);
            break;
        case MOUNTMGR_FS_TYPE_FAT32:
            info->FileSystemAttributes = FILE_CASE_PRESERVED_NAMES;
            info->MaximumComponentNameLength = 255;
            full_len = sizeof(fat32W);
            info->FileSystemNameLength = min( full_len, avail );
            memcpy(info->FileSystemName, fat32W, info->FileSystemNameLength);
            break;
        default:
            info->FileSystemAttributes = FILE_CASE_PRESERVED_NAMES | FILE_PERSISTENT_ACLS |
                                         FILE_SUPPORTS_OPEN_BY_FILE_ID | FILE_SUPPORTS_SPARSE_FILES |
                                         FILE_SUPPORTS_REPARSE_POINTS;
            info->MaximumComponentNameLength = 255;
            full_len = sizeof(ntfsW);
            info->FileSystemNameLength = min( full_len, avail );
            memcpy(info->FileSystemName, ntfsW, info->FileSystemNameLength);
            break;
        }

        written = offsetof( FILE_FS_ATTRIBUTE_INFORMATION, FileSystemName ) + info->FileSystemNameLength;
        status = (avail < full_len) ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
        break;
    }

    case FileFsVolumeInformation:
    {
        FILE_FS_VOLUME_INFORMATION *info = buffer;
        ULONGLONG data[64];
        struct mountmgr_unix_drive *drive = (struct mountmgr_unix_drive *)data;
        struct stat st;
        ULONG full_len = 0, avail = length - offsetof( FILE_FS_VOLUME_INFORMATION, VolumeLabel );

        if (!fstat( fd, &st ))
            info->VolumeCreationTime.QuadPart = (LONGLONG)(st.st_ctime + SECS_1601_TO_1970) * TICKSPERSEC;
        else
            info->VolumeCreationTime.QuadPart = 126227808000000000ULL;

        if (get_mountmgr_fs_info( handle, fd, drive, sizeof(data) ))
        {
            /* fall back to an empty reply rather than failing */
            info->VolumeSerialNumber = 0;
            info->VolumeLabelLength = 0;
            info->SupportsObjects = FALSE;
        }
        else
        {
            const WCHAR *label = drive->label_offset ? (WCHAR *)((char *)drive + drive->label_offset) : NULL;
            full_len = label ? wcslen( label ) * sizeof(WCHAR) : 0;
            info->VolumeSerialNumber = drive->serial;
            info->VolumeLabelLength = full_len;
            info->SupportsObjects = (drive->fs_type == MOUNTMGR_FS_TYPE_NTFS);
            if (full_len) memcpy( info->VolumeLabel, label, min( full_len, avail ) );
        }
        written = offsetof( FILE_FS_VOLUME_INFORMATION, VolumeLabel ) + min( full_len, avail );
        status = (avail < full_len) ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
        break;
    }

    case FileFsSectorSizeInformation:
    {
        FILE_FS_SECTOR_SIZE_INFORMATION *info = buffer;
        FILE_FS_FULL_SIZE_INFORMATION full_info;
        ULONG sector_size = 512;

        if (!get_full_size_info( fd, &full_info ))
            sector_size = full_info.BytesPerSector;
        info->LogicalBytesPerSector = sector_size;
        info->PhysicalBytesPerSectorForAtomicity = max( sector_size, 4096 );
        info->PhysicalBytesPerSectorForPerformance = max( sector_size, 4096 );
        info->FileSystemEffectivePhysicalBytesPerSectorForAtomicity = max( sector_size, 4096 );
        info->Flags = 0x3; /* SSINFO_FLAGS_ALIGNED_DEVICE | SSINFO_FLAGS_PARTITION_ALIGNED_ON_DEVICE */
        info->ByteOffsetForSectorAlignment = 0;
        info->ByteOffsetForPartitionAlignment = 0;
        written = sizeof(*info);
        status = STATUS_SUCCESS;
        break;
    }

    case FileFsGuidInformation:
    {
        FILE_FS_GUID_INFORMATION *info = buffer;
        struct mountmgr_unix_drive drive;
        memset( info, 0, sizeof(*info) );
        if (!get_mountmgr_fs_info( handle, fd, &drive, sizeof(drive) ))
            info->FsGuid.Data1 = drive.serial;
        written = sizeof(*info);
        status = STATUS_SUCCESS;
        break;
    }

    case FileFsControlInformation:
        FIXME( "%p: control info not supported\n", handle );
        status = STATUS_NOT_IMPLEMENTED;
        break;

    case FileFsFullSizeInformation:
        {
            FILE_FS_FULL_SIZE_INFORMATION *info = buffer;
            if ((status = get_full_size_info(fd, info)) == STATUS_SUCCESS)
                written = sizeof(*info);
        }
        break;

    case FileFsFullSizeInformationEx:
        {
            FILE_FS_FULL_SIZE_INFORMATION_EX *info = buffer;
            if ((status = get_full_size_info_ex(fd, info)) == STATUS_SUCCESS)
                written = sizeof(*info);
        }
        break;

    case FileFsObjectIdInformation:
        FIXME( "%p: object id info not supported\n", handle );
        status = STATUS_NOT_IMPLEMENTED;
        break;

    default:
        FIXME( "%p: volume info class %u not supported\n", handle, info_class );
        status = STATUS_NOT_IMPLEMENTED;
        break;
    }
    if (needs_close) close( fd );
    if (status == STATUS_SUCCESS || status == STATUS_BUFFER_OVERFLOW)
    {
        io->Information = written;
        io->Status = status;
    }
    return status;
}


static NTSTATUS set_volume_label( HANDLE handle, const FILE_FS_LABEL_INFORMATION *info, ULONG length )
{
    ULONGLONG data[64];
    struct mountmgr_unix_drive *drive = (struct mountmgr_unix_drive *)data;
    size_t len;
    const char *mount_point;
    int fd, needs_close, path_ret;
    NTSTATUS status;
    char *path = NULL, *labelA;

    if ((info->VolumeLabelLength & 1) ||
        info->VolumeLabelLength > length - offsetof( FILE_FS_LABEL_INFORMATION, VolumeLabel ))
        return STATUS_INVALID_PARAMETER;
    len = info->VolumeLabelLength / sizeof(WCHAR);

    if ((status = server_get_unix_fd( handle, FILE_WRITE_DATA, &fd, &needs_close, NULL, NULL )))
        return status;

    if ((status = get_mountmgr_fs_info( handle, fd, drive, sizeof(data) )))
    {
        if (needs_close) close( fd );
        return status;
    }
    mount_point = drive->mount_point_offset ? ((const char *)data + drive->mount_point_offset) : "";

    if (needs_close) close( fd );

    if (drive->fs_type != MOUNTMGR_FS_TYPE_NTFS)
        return STATUS_ACCESS_DENIED;

    if (mount_point[0] == '/')
        path_ret = asprintf( &path, "%s/.windows-label", mount_point );
    else
    {
        char *dosdev_dir;
        char resolved[PATH_MAX];
        if (asprintf( &dosdev_dir, "%s/dosdevices", config_dir ) == -1)
            return STATUS_NO_MEMORY;
        if (mount_point[0] && wine_resolve_dosdev_path( dosdev_dir, mount_point, resolved, sizeof(resolved) ) > 0)
            path_ret = asprintf( &path, "%s/.windows-label", resolved );
        else if (drive->letter)
        {
            char dev[3];
            dev[0] = drive->letter;
            dev[1] = ':';
            dev[2] = 0;
            if (wine_resolve_dosdev_path( dosdev_dir, dev, resolved, sizeof(resolved) ) > 0)
                path_ret = asprintf( &path, "%s/.windows-label", resolved );
            else
                path_ret = asprintf( &path, "%s/dosdevices/%s/.windows-label", config_dir, mount_point );
        }
        else
            path_ret = asprintf( &path, "%s/dosdevices/%s/.windows-label", config_dir, mount_point );
        free( dosdev_dir );
    }
    if (path_ret == -1 || !path) return STATUS_NO_MEMORY;
    fd = open( path, O_WRONLY | O_CREAT | O_TRUNC, 0666 );
    free( path );
    if (fd < 0)
        return errno_to_status( errno );
    labelA = malloc( len * 3 + 1 );
    if (!labelA)
    {
        close( fd );
        return STATUS_NO_MEMORY;
    }
    {
        int ret = ntdll_wcstoumbs( info->VolumeLabel, len, labelA, len * 3, TRUE );
        if (ret < 0)
        {
            free( labelA );
            close( fd );
            return STATUS_INVALID_PARAMETER;
        }
        if (ret > 0) write( fd, labelA, ret );
    }
    free( labelA );
    close( fd );
    mountmgr_fs_cache_invalidate();
    return STATUS_SUCCESS;
}


/******************************************************************************
 *              NtSetVolumeInformationFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetVolumeInformationFile( HANDLE handle, IO_STATUS_BLOCK *io, void *info,
                                            ULONG length, FS_INFORMATION_CLASS class )
{
    static const struct { size_t min_len; ACCESS_MASK access; } fs_set_table[FileFsMaximumInformation] =
    {
        [FileFsLabelInformation]       = { 8,  FILE_WRITE_DATA },
        [FileFsControlInformation]     = { 48, FILE_WRITE_DATA },
        [FileFsObjectIdInformation]    = { 64, FILE_WRITE_DATA },
        [FileFsVolumeFlagsInformation] = { 4,  FILE_WRITE_ATTRIBUTES },
    };
    NTSTATUS status;
    ACCESS_MASK granted = 0;

    TRACE( "handle %p length %u class %#x\n", handle, length, class );

    /* Step 1: Class validation (IoStatusBlock untouched) */
    if ((int)class <= 0 || class >= FileFsMaximumInformation || !fs_set_table[class].min_len)
        return STATUS_INVALID_INFO_CLASS;

    /* Step 2: MinLength validation (IoStatusBlock untouched) */
    if (length < fs_set_table[class].min_len)
        return STATUS_INFO_LENGTH_MISMATCH;

    /* Step 3: Probe IoStatusBlock & input buffer (IoStatusBlock untouched) */
    if (!info || !probe_iosb_and_buf_read( io, info, length ))
        return STATUS_ACCESS_VIOLATION;

    /* Step 4: Handle & access validation (IoStatusBlock untouched) */
    if ((status = server_get_fd_info( handle, &granted, NULL, NULL )))
        return status;
    if ((granted & fs_set_table[class].access) != fs_set_table[class].access)
        return STATUS_ACCESS_DENIED;

    /* Step 5: Execute */
    switch (class)
    {
    case FileFsLabelInformation:
        status = set_volume_label( handle, info, length );
        break;

    default:
        FIXME( "class %#x not implemented\n", class );
        status = STATUS_NOT_IMPLEMENTED;
        break;
    }
    if (status == STATUS_SUCCESS)
    {
        io->Status = STATUS_SUCCESS;
        io->Information = 0;
    }
    return status;
}


/******************************************************************
 *           NtQueryEaFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryEaFile( HANDLE handle, IO_STATUS_BLOCK *io, void *buffer, ULONG length,
                               BOOLEAN single_entry, void *list, ULONG list_len,
                               ULONG *index, BOOLEAN restart )
{
    int fd, needs_close, ea_len;
    char ea_buf[4096];
    NTSTATUS status;

    TRACE( "(%p,%p,%p,%u,%d,%p,%u,%p,%d)\n",
           handle, io, buffer, length, single_entry, list, list_len, index, restart );

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!io || (length && !buffer) || (list_len && !list))
            return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_write_unchecked( io, sizeof(*io) );
            if (length) probe_write_unchecked( buffer, length );
            if (list_len) probe_read_unchecked( list, list_len );
            if (index) probe_read_unchecked( index, sizeof(*index) );
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }
    if ((status = server_get_unix_fd( handle, 0, &fd, &needs_close, NULL, NULL )))
        return status;
    {
        ACCESS_MASK granted = 0;
        NTSTATUS acc_status = server_get_fd_info( handle, &granted, NULL, NULL );
        if (acc_status || !(granted & FILE_READ_EA))
        {
            if (needs_close) close( fd );
            return acc_status ? acc_status : STATUS_ACCESS_DENIED;
        }
    }

    ea_len = xattr_has_any_fd( fd ) ? xattr_fget( fd, XATTR_EA, ea_buf, sizeof(ea_buf) ) : -1;
    if (needs_close) close( fd );

    if (ea_len <= 0)
    {
        if (buffer && length) memset( buffer, 0, length );
        return STATUS_NO_EAS_ON_FILE;
    }
    if (!buffer || length < (ULONG)ea_len)
        return STATUS_BUFFER_TOO_SMALL;

    memcpy( buffer, ea_buf, ea_len );
    io->Status = STATUS_SUCCESS;
    io->Information = ea_len;
    return STATUS_SUCCESS;
}


/******************************************************************
 *           NtSetEaFile   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetEaFile( HANDLE handle, IO_STATUS_BLOCK *io, void *buffer, ULONG length )
{
    int fd, needs_close;
    NTSTATUS status;

    TRACE( "(%p,%p,%p,%u)\n", handle, io, buffer, length );

    {
        NTSTATUS probe_status = STATUS_SUCCESS;
        if (!io) return STATUS_ACCESS_VIOLATION;
        __TRY
        {
            probe_write_unchecked( io, sizeof(*io) );
            if (!buffer || length < offsetof( FILE_FULL_EA_INFORMATION, EaName[1] ))
                probe_status = STATUS_INVALID_PARAMETER;
            else
                probe_read_unchecked( buffer, length );
        }
        __EXCEPT
        {
            probe_status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (probe_status) return probe_status;
    }

    if ((status = server_get_unix_fd( handle, FILE_WRITE_EA, &fd, &needs_close, NULL, NULL )))
        return status;
    {
        ACCESS_MASK granted = 0;
        NTSTATUS acc_status = server_get_fd_info( handle, &granted, NULL, NULL );
        if (acc_status || !(granted & FILE_WRITE_EA))
        {
            if (needs_close) close( fd );
            return acc_status ? acc_status : STATUS_ACCESS_DENIED;
        }
    }
    {
        ULONG err_off = 0;
        if (validate_ea_buffer( buffer, length, &err_off ))
        {
            if (needs_close) close( fd );
            io->Status = STATUS_EA_LIST_INCONSISTENT;
            io->Information = err_off;
            return STATUS_EA_LIST_INCONSISTENT;
        }
    }

    if (xattr_fset( fd, XATTR_EA, buffer, length ) == -1)
    {
        status = (errno == ENOTSUP) ? STATUS_EAS_NOT_SUPPORTED : errno_to_status( errno );
    }
    else
    {
        io->Status = STATUS_SUCCESS;
        io->Information = 0;
        status = STATUS_SUCCESS;
    }
    if (needs_close) close( fd );
    return status;
}


/* convert type information from server format; helper for NtQueryObject */
static void *put_object_type_info( OBJECT_TYPE_INFORMATION *p, struct object_type_info *info )
{
    const ULONG align = sizeof(DWORD_PTR) - 1;

    memset( p, 0, sizeof(*p) );
    p->TypeName.Buffer               = (WCHAR *)(p + 1);
    p->TypeName.Length               = info->name_len;
    p->TypeName.MaximumLength        = info->name_len + sizeof(WCHAR);
    p->TotalNumberOfObjects          = info->obj_count;
    p->TotalNumberOfHandles          = info->handle_count;
    p->HighWaterNumberOfObjects      = info->obj_max;
    p->HighWaterNumberOfHandles      = info->handle_max;
    p->TypeIndex                     = info->index + 2;
    p->GenericMapping.GenericRead    = info->mapping.read;
    p->GenericMapping.GenericWrite   = info->mapping.write;
    p->GenericMapping.GenericExecute = info->mapping.exec;
    p->GenericMapping.GenericAll     = info->mapping.all;
    p->ValidAccessMask               = info->valid_access;
    memcpy( p->TypeName.Buffer, info + 1, info->name_len );
    p->TypeName.Buffer[info->name_len / sizeof(WCHAR)] = 0;
    return (char *)(p + 1) + ((p->TypeName.MaximumLength + align) & ~align);
}

static BOOL is_pseudo_handle( HANDLE handle )
{
    LONG_PTR h = (LONG_PTR)handle;
    return h == -1 || h == -2 || h == -4 || h == -6;
}

/**************************************************************************
 *           NtQueryObject   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryObject( HANDLE handle, OBJECT_INFORMATION_CLASS info_class,
                               void *ptr, ULONG len, ULONG *used_len )
{
    unsigned int status;

    TRACE("(%p,0x%08x,%p,0x%08x,%p)\n", handle, info_class, ptr, len, used_len);

    if (len)
    {
        if (!ptr || !virtual_check_buffer_for_write( ptr, len )) return STATUS_ACCESS_VIOLATION;
    }
    if (used_len)
    {
        if ((ULONG_PTR)used_len & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_write( used_len, sizeof(*used_len) )) return STATUS_ACCESS_VIOLATION;
    }

    switch (info_class)
    {
    case ObjectBasicInformation:
    {
        OBJECT_BASIC_INFORMATION *p = ptr;

        SERVER_START_REQ( get_object_info )
        {
            req->handle = wine_server_obj_handle( handle );
            status = wine_server_call( req );
            if (status == STATUS_SUCCESS)
            {
                if (len != sizeof(*p))
                {
                    status = STATUS_INFO_LENGTH_MISMATCH;
                }
                else
                {
                    memset( p, 0, sizeof(*p) );
                    p->Attributes = reply->attributes;
                    p->GrantedAccess = reply->access;
                    p->HandleCount = reply->handle_count;
                    p->PointerCount = reply->ref_count;
                    if (reply->name_len)
                        p->NameInformationLength = sizeof(OBJECT_NAME_INFORMATION) + reply->name_len + sizeof(WCHAR);
                    if (reply->type_len)
                        p->TypeInformationLength = sizeof(OBJECT_TYPE_INFORMATION) + reply->type_len + sizeof(WCHAR);
                    p->SecurityDescriptorLength = reply->sd_len;
                    p->CreateTime.QuadPart = reply->creation_time;
                    if (used_len) *used_len = sizeof(*p);
                }
            }
        }
        SERVER_END_REQ;
        break;
    }

    case ObjectNameInformation:
    {
        OBJECT_NAME_INFORMATION *p = ptr;

        SERVER_START_REQ( get_object_name )
        {
            req->handle = wine_server_obj_handle( handle );
            if (len > sizeof(*p) + sizeof(WCHAR))
                wine_server_set_reply( req, p + 1, len - sizeof(*p) - sizeof(WCHAR) );
            status = wine_server_call( req );
            if (status == STATUS_SUCCESS)
            {
                if (!reply->total)  /* no name */
                {
                    if (len < sizeof(*p)) status = STATUS_INFO_LENGTH_MISMATCH;
                    else memset( p, 0, sizeof(*p) );
                    if (used_len) *used_len = sizeof(*p);
                }
                else
                {
                    ULONG res = wine_server_reply_size( reply );
                    p->Name.Buffer = (WCHAR *)(p + 1);
                    p->Name.Length = res;
                    p->Name.MaximumLength = res + sizeof(WCHAR);
                    p->Name.Buffer[res / sizeof(WCHAR)] = 0;
                    if (used_len) *used_len = sizeof(*p) + p->Name.MaximumLength;
                }
            }
            else if (status == STATUS_INFO_LENGTH_MISMATCH || status == STATUS_BUFFER_OVERFLOW)
            {
                if (len < sizeof(*p)) status = STATUS_INFO_LENGTH_MISMATCH;
                if (used_len) *used_len = sizeof(*p) + reply->total + sizeof(WCHAR);
            }
        }
        SERVER_END_REQ;
        break;
    }

    case ObjectTypeInformation:
    {
        OBJECT_TYPE_INFORMATION *p = ptr;
        char buffer[sizeof(struct object_type_info) + 64];
        struct object_type_info *info = (struct object_type_info *)buffer;
        ULONG needed;

        SERVER_START_REQ( get_object_type )
        {
            req->handle = wine_server_obj_handle( handle );
            wine_server_set_reply( req, buffer, sizeof(buffer) );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status) break;
        needed = sizeof(*p) + ((info->name_len + sizeof(WCHAR) + 7) & ~7);
        if (sizeof(*p) + info->name_len + sizeof(WCHAR) <= len)
        {
            put_object_type_info( p, info );
            if (used_len) *used_len = min( needed, len );
        }
        else
        {
            if (used_len) *used_len = needed;
            status = STATUS_INFO_LENGTH_MISMATCH;
        }
        break;
    }

    case ObjectTypesInformation:
    {
        OBJECT_TYPES_INFORMATION *types = ptr;
        OBJECT_TYPE_INFORMATION *p;
        struct object_type_info *buffer = NULL;
        UINT size = 64 * (sizeof(struct object_type_info) + 24 * sizeof(WCHAR));
        UINT i, count = 0, pos, total, ptr_align = sizeof(DWORD_PTR) - 1;

        if (len < sizeof(*types))
        {
            if (used_len) *used_len = sizeof(DWORD_PTR);
            return STATUS_INFO_LENGTH_MISMATCH;
        }

        for (;;)
        {
            if (!(buffer = malloc( size ))) return STATUS_NO_MEMORY;
            SERVER_START_REQ( get_object_types )
            {
                wine_server_set_reply( req, buffer, size );
                status = wine_server_call( req );
                count = reply->count;
            }
            SERVER_END_REQ;
            if (status != STATUS_BUFFER_OVERFLOW || size >= 1024 * 1024) break;
            free( buffer );
            buffer = NULL;
            size *= 2;
        }
        if (!status)
        {
            types->NumberOfTypes = count;
            total = (sizeof(*types) + ptr_align) & ~ptr_align;
            p = (OBJECT_TYPE_INFORMATION *)((char *)ptr + total);
            for (i = pos = 0; i < count; i++)
            {
                struct object_type_info *info = (struct object_type_info *)((char *)buffer + pos);
                pos += sizeof(*info) + ((info->name_len + 3) & ~3);
                total += sizeof(*p) + ((info->name_len + sizeof(WCHAR) + ptr_align) & ~ptr_align);
                if (total <= len) p = put_object_type_info( p, info );
            }
            if (used_len) *used_len = total;
            if (total > len) status = STATUS_INFO_LENGTH_MISMATCH;
        }

        free( buffer );
        break;
    }

    case ObjectHandleFlagInformation:
    {
        OBJECT_HANDLE_FLAG_INFORMATION *p = ptr;

        if (is_pseudo_handle( handle ))
        {
            if (used_len) *used_len = sizeof(*p);
            if (len < sizeof(*p)) return STATUS_INFO_LENGTH_MISMATCH;
            p->Inherit = FALSE;
            p->ProtectFromClose = FALSE;
            return STATUS_SUCCESS;
        }

        SERVER_START_REQ( set_handle_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->flags  = 0;
            req->mask   = 0;
            status = wine_server_call( req );
            if (status == STATUS_SUCCESS)
            {
                if (used_len) *used_len = sizeof(*p);
                if (len < sizeof(*p))
                {
                    status = STATUS_INFO_LENGTH_MISMATCH;
                }
                else
                {
                    p->Inherit = (reply->old_flags & HANDLE_FLAG_INHERIT) != 0;
                    p->ProtectFromClose = (reply->old_flags & HANDLE_FLAG_PROTECT_FROM_CLOSE) != 0;
                }
            }
        }
        SERVER_END_REQ;
        break;
    }

    default:
    {
        /* Reference handle BEFORE returning STATUS_INVALID_INFO_CLASS */
        if (!is_pseudo_handle( handle ))
        {
            SERVER_START_REQ( get_object_info )
            {
                req->handle = wine_server_obj_handle( handle );
                status = wine_server_call( req );
            }
            SERVER_END_REQ;
            if (status) break;
        }
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }
    }
    return status;
}


/**************************************************************************
 *           NtSetInformationObject   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationObject( HANDLE handle, OBJECT_INFORMATION_CLASS info_class,
                                        void *ptr, ULONG len )
{
    unsigned int status;

    TRACE("(%p,0x%08x,%p,0x%08x)\n", handle, info_class, ptr, len);

    switch (info_class)
    {
    case ObjectHandleFlagInformation:
    {
        OBJECT_HANDLE_FLAG_INFORMATION *p = ptr;

        if (len != sizeof(*p)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!p || !virtual_check_buffer_for_read( p, sizeof(*p) )) return STATUS_ACCESS_VIOLATION;
        if (is_pseudo_handle( handle )) return STATUS_ACCESS_DENIED;

        SERVER_START_REQ( set_handle_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->mask   = HANDLE_FLAG_INHERIT | HANDLE_FLAG_PROTECT_FROM_CLOSE;
            if (p->Inherit) req->flags |= HANDLE_FLAG_INHERIT;
            if (p->ProtectFromClose) req->flags |= HANDLE_FLAG_PROTECT_FROM_CLOSE;
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (status == STATUS_INVALID_HANDLE) status = STATUS_ACCESS_DENIED;
        break;
    }

    case 5: /* ObjectSessionInformation */
    case 6: /* ObjectSessionObjectInformation */
        if (len != 0) return STATUS_INFO_LENGTH_MISMATCH;
        status = STATUS_PRIVILEGE_NOT_HELD;
        break;

    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }
    return status;
}


/***********************************************************************
 *           NtCopyFileChunk (NTDLL.@)
 */
NTSTATUS WINAPI NtCopyFileChunk( HANDLE source_handle, HANDLE dest_handle, HANDLE event,
                                 IO_STATUS_BLOCK *io, ULONG length, LARGE_INTEGER *source_offset,
                                 LARGE_INTEGER *dest_offset, ULONG *source_key, ULONG *dest_key, ULONG flags )
{
    BYTE stack_buf[4096];
    BYTE *buf = stack_buf;
    ULONG chunk_size = length > sizeof(stack_buf) ? 65536 : sizeof(stack_buf);
    ULONG remaining = length, total_copied = 0;
    LARGE_INTEGER src_pos, dst_pos;
    IO_STATUS_BLOCK rw_io;
    NTSTATUS status = STATUS_SUCCESS;

    TRACE( "(%p, %p, %p, %p, %u, %p, %p, %p, %p, %#x)\n", source_handle, dest_handle, event, io,
           (unsigned int)length, source_offset, dest_offset, source_key, dest_key, (unsigned int)flags );

    if (!io) return STATUS_INVALID_PARAMETER;
    if (flags) return STATUS_INVALID_PARAMETER;
    if (!source_handle || !dest_handle) return STATUS_INVALID_HANDLE;

    if (source_offset) src_pos = *source_offset;
    if (dest_offset) dst_pos = *dest_offset;

    if (length > sizeof(stack_buf))
    {
        if (!(buf = malloc( chunk_size )))
        {
            buf = stack_buf;
            chunk_size = sizeof(stack_buf);
        }
    }

    while (remaining > 0)
    {
        ULONG to_copy = remaining < chunk_size ? remaining : chunk_size;
        status = NtReadFile( source_handle, NULL, NULL, NULL, &rw_io, buf, to_copy,
                             source_offset ? &src_pos : NULL, source_key );
        if (status == STATUS_END_OF_FILE)
        {
            status = STATUS_SUCCESS;
            break;
        }
        if (status) break;
        if (!rw_io.Information) break;

        status = NtWriteFile( dest_handle, NULL, NULL, NULL, &rw_io, buf, (ULONG)rw_io.Information,
                              dest_offset ? &dst_pos : NULL, dest_key );
        if (status) break;

        total_copied += (ULONG)rw_io.Information;
        remaining -= (ULONG)rw_io.Information;
        if (source_offset) src_pos.QuadPart += rw_io.Information;
        if (dest_offset) dst_pos.QuadPart += rw_io.Information;
    }

    if (buf != stack_buf) free( buf );

    io->Status = status;
    io->Information = total_copied;
    if (!status && event) NtSetEvent( event, NULL );
    return status;
}


/***********************************************************************
 *           NtNotifyChangeDirectoryFileEx (NTDLL.@)
 */
NTSTATUS WINAPI NtNotifyChangeDirectoryFileEx( HANDLE handle, HANDLE event, PIO_APC_ROUTINE apc,
                                               PVOID apc_context, IO_STATUS_BLOCK *io, PVOID buffer,
                                               ULONG buffer_size, ULONG filter, BOOLEAN subtree,
                                               ULONG info_class )
{
    TRACE( "(%p, %p, %p, %p, %p, %p, %u, %#x, %u, %u)\n", handle, event, apc, apc_context, io,
           buffer, (unsigned int)buffer_size, (unsigned int)filter, subtree, (unsigned int)info_class );

    if (info_class == 1 /* DirectoryNotifyInformation */)
        return NtNotifyChangeDirectoryFile( handle, event, apc, apc_context, io, buffer,
                                            buffer_size, filter, subtree );
    if (info_class < 1 || info_class > 3) return STATUS_INVALID_INFO_CLASS;
    FIXME( "DirectoryNotifyInformationClass %u not yet implemented\n", (unsigned int)info_class );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtCreateIoRing (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateIoRing( HANDLE *handle, ULONG create_params_size, PVOID create_params,
                                ULONG info_size, PVOID info )
{
    FIXME( "(%p, %u, %p, %u, %p) stub\n", handle, (unsigned int)create_params_size, create_params,
           (unsigned int)info_size, info );
    if (!handle || !create_params || !info) return STATUS_INVALID_PARAMETER;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtQueryIoRingCapabilities (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryIoRingCapabilities( SIZE_T length, PVOID capabilities )
{
    FIXME( "(%zu, %p) stub\n", length, capabilities );
    if (!capabilities || !length) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtSetInformationIoRing (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationIoRing( HANDLE handle, ULONG info_class, ULONG length, PVOID info )
{
    FIXME( "(%p, %u, %u, %p) stub\n", handle, (unsigned int)info_class, (unsigned int)length, info );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtSubmitIoRing (NTDLL.@)
 */
NTSTATUS WINAPI NtSubmitIoRing( HANDLE handle, ULONG flags, ULONG wait_ops, LARGE_INTEGER *timeout )
{
    FIXME( "(%p, %#x, %u, %p) stub\n", handle, (unsigned int)flags, (unsigned int)wait_ops, timeout );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtQueryQuotaInformationFile (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryQuotaInformationFile( HANDLE handle, IO_STATUS_BLOCK *io, PVOID buffer,
                                             ULONG length, BOOLEAN return_single, PVOID sid_list,
                                             ULONG sid_list_len, PSID start_sid, BOOLEAN restart_scan )
{
    FIXME( "(%p, %p, %p, %u, %u, %p, %u, %p, %u) stub\n", handle, io, buffer, (unsigned int)length,
           return_single, sid_list, (unsigned int)sid_list_len, start_sid, restart_scan );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtSetQuotaInformationFile (NTDLL.@)
 */
NTSTATUS WINAPI NtSetQuotaInformationFile( HANDLE handle, IO_STATUS_BLOCK *io, PVOID buffer, ULONG length )
{
    FIXME( "(%p, %p, %p, %u) stub\n", handle, io, buffer, (unsigned int)length );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtTranslateFilePath (NTDLL.@)
 */
NTSTATUS WINAPI NtTranslateFilePath( PVOID input_path, ULONG output_type, PVOID output_path, ULONG *output_len )
{
    FIXME( "(%p, %u, %p, %p) stub\n", input_path, (unsigned int)output_type, output_path, output_len );
    if (!input_path || !output_len) return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_IMPLEMENTED;
}
