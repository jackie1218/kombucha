/*
 * NTFS / Windows-filesystem compatibility helpers for Wine Unix components
 *
 * Copyright 2026 Kombucha Contributors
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

#ifndef __WINE_NTFS_COMPAT_H
#define __WINE_NTFS_COMPAT_H

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/statfs.h>
#include <sys/sysmacros.h>
#endif

#define WINE_FS_NTFS       0x01u
#define WINE_FS_WIN_NAMES  0x02u
#define WINE_FS_NOCASE     0x04u

#define WINE_NTFS_SB_MAGIC     0x5346544eUL
#define WINE_NTFS3_SUPER_MAGIC 0x7366746eUL
#define WINE_FUSE_SUPER_MAGIC  0x65735546UL
#define WINE_MSDOS_SUPER_MAGIC 0x00004d44UL
#define WINE_EXFAT_SUPER_MAGIC 0x2011bab0UL

static inline int wine_mountopt_has_token( const char *opts, const char *token )
{
    size_t tok_len;
    const char *p;

    if (!opts || !token) return 0;
    tok_len = strlen( token );
    p = opts;
    while (*p)
    {
        const char *comma = strchr( p, ',' );
        size_t seg_len = comma ? (size_t)(comma - p) : strlen( p );
        if (seg_len == tok_len && !memcmp( p, token, tok_len )) return 1;
        if (!comma) break;
        p = comma + 1;
    }
    return 0;
}

#ifdef __linux__
static inline unsigned int wine_parse_mountinfo_flags( FILE *fp, dev_t dev )
{
    char line[4096];
    unsigned int want_maj = major( dev );
    unsigned int want_min = minor( dev );

    if (!fp) return 0;

    while (fgets( line, sizeof(line), fp ))
    {
        unsigned int m_id, p_id, maj, min;
        const char *sep, *fstype, *fstype_end, *source, *source_end, *opts, *opts_end;
        size_t fstype_len;
        char fsbuf[64];
        char optsbuf[1024];
        size_t opts_len;

        if (sscanf( line, "%u %u %u:%u", &m_id, &p_id, &maj, &min ) != 4) continue;
        if (maj != want_maj || min != want_min) continue;

        sep = strstr( line, " - " );
        if (!sep) continue;

        fstype = sep + 3;
        while (*fstype == ' ') fstype++;
        fstype_end = fstype;
        while (*fstype_end && *fstype_end != ' ' && *fstype_end != '\n') fstype_end++;
        fstype_len = (size_t)(fstype_end - fstype);
        if (fstype_len >= sizeof(fsbuf)) fstype_len = sizeof(fsbuf) - 1;
        memcpy( fsbuf, fstype, fstype_len );
        fsbuf[fstype_len] = 0;

        source = fstype_end;
        while (*source == ' ') source++;
        source_end = source;
        while (*source_end && *source_end != ' ' && *source_end != '\n') source_end++;

        opts = source_end;
        while (*opts == ' ') opts++;
        opts_end = opts;
        while (*opts_end && *opts_end != ' ' && *opts_end != '\n' && *opts_end != '\r') opts_end++;
        opts_len = (size_t)(opts_end - opts);
        if (opts_len >= sizeof(optsbuf)) opts_len = sizeof(optsbuf) - 1;
        memcpy( optsbuf, opts, opts_len );
        optsbuf[opts_len] = 0;

        if (!strcmp( fsbuf, "ntfs3" ) || !strcmp( fsbuf, "ntfs" ))
        {
            unsigned int flags = WINE_FS_NTFS | WINE_FS_WIN_NAMES;
            if (wine_mountopt_has_token( optsbuf, "nocase" ) ||
                wine_mountopt_has_token( optsbuf, "ignore_case" ))
                flags |= WINE_FS_NOCASE;
            return flags;
        }
        if (!strcmp( fsbuf, "fuseblk" ) ||
            !strncmp( fsbuf, "fuse.ntfs", 9 ) ||
            !strncmp( fsbuf, "fuse.lowntfs", 12 ))
        {
            unsigned int flags = WINE_FS_NTFS | WINE_FS_WIN_NAMES;
            if (wine_mountopt_has_token( optsbuf, "ignore_case" ) ||
                wine_mountopt_has_token( optsbuf, "nocase" ))
                flags |= WINE_FS_NOCASE;
            return flags;
        }
        if (!strcmp( fsbuf, "vfat" ) || !strcmp( fsbuf, "msdos" ) ||
            !strcmp( fsbuf, "exfat" ) || !strcmp( fsbuf, "fuse.exfat" ))
        {
            return WINE_FS_WIN_NAMES | WINE_FS_NOCASE;
        }
        return 0;
    }
    return 0;
}

#define WINE_FS_CACHE_VALID 0x80000000u

struct wine_fs_dev_cache_entry
{
    unsigned int seq;
    unsigned int flags;
    unsigned long long dev;
};

static inline struct wine_fs_dev_cache_entry *wine_fs_dev_cache_slot( dev_t dev )
{
    enum { WINE_FS_DEV_CACHE_SIZE = 64 };
    static struct wine_fs_dev_cache_entry cache[WINE_FS_DEV_CACHE_SIZE];
    unsigned long long k = (unsigned long long)dev;
    unsigned int idx = (unsigned int)((k ^ (k >> 8) ^ (k >> 16) ^ ((k * 2654435761ULL) >> 26)) &
                                      (WINE_FS_DEV_CACHE_SIZE - 1));
    return &cache[idx];
}

static inline unsigned int wine_fs_dev_cache_lookup( dev_t dev )
{
    struct wine_fs_dev_cache_entry *slot = wine_fs_dev_cache_slot( dev );
    unsigned int seq1 = __atomic_load_n( &slot->seq, __ATOMIC_ACQUIRE );

    if (seq1 && !(seq1 & 1u))
    {
        unsigned long long d = __atomic_load_n( &slot->dev, __ATOMIC_RELAXED );
        unsigned int f = __atomic_load_n( &slot->flags, __ATOMIC_RELAXED );
        __atomic_thread_fence( __ATOMIC_ACQUIRE );
        if (__atomic_load_n( &slot->seq, __ATOMIC_RELAXED ) == seq1 && d == (unsigned long long)dev)
            return f;
    }
    return 0;
}

static inline void wine_fs_dev_cache_store( dev_t dev, unsigned int flags )
{
    struct wine_fs_dev_cache_entry *slot = wine_fs_dev_cache_slot( dev );
    unsigned int seq = __atomic_load_n( &slot->seq, __ATOMIC_RELAXED );

    if (!(seq & 1u) &&
        __atomic_compare_exchange_n( &slot->seq, &seq, seq + 1u, 0,
                                     __ATOMIC_ACQUIRE, __ATOMIC_RELAXED ))
    {
        unsigned int next_seq = (seq + 2u) ? (seq + 2u) : 2u;
        __atomic_store_n( &slot->dev, (unsigned long long)dev, __ATOMIC_RELAXED );
        __atomic_store_n( &slot->flags, flags | WINE_FS_CACHE_VALID, __ATOMIC_RELAXED );
        __atomic_store_n( &slot->seq, next_seq, __ATOMIC_RELEASE );
    }
}

static inline unsigned int wine_read_dev_mountinfo_flags( dev_t dev )
{
    FILE *fp = fopen( "/proc/self/mountinfo", "r" );
    unsigned int flags = 0;

    if (fp)
    {
        flags = wine_parse_mountinfo_flags( fp, dev );
        fclose( fp );
    }
    return flags;
}

static inline unsigned int wine_lookup_dev_mountinfo_flags( dev_t dev )
{
    unsigned int cached = wine_fs_dev_cache_lookup( dev );
    FILE *fp;
    unsigned int flags = 0;

    if (cached & WINE_FS_CACHE_VALID)
        return cached & ~WINE_FS_CACHE_VALID;

    fp = fopen( "/proc/self/mountinfo", "r" );
    if (fp)
    {
        flags = wine_parse_mountinfo_flags( fp, dev );
        fclose( fp );
        wine_fs_dev_cache_store( dev, flags );
    }
    return flags;
}
#endif

static inline unsigned int wine_get_env_ntfs_flags(void)
{
    static unsigned int cached_env_flags;
    unsigned int val = __atomic_load_n( &cached_env_flags, __ATOMIC_ACQUIRE );

    if (!(val & 0x80000000u))
    {
        const char *env = getenv( "WINE_NTFS_COMPAT" );
        unsigned int flags = 0;
        if (env && env[0] && strcmp( env, "0" ))
        {
            flags = WINE_FS_NTFS | WINE_FS_WIN_NAMES;
            if (strstr( env, "nocase" ))
                flags |= WINE_FS_NOCASE;
        }
        val = flags | 0x80000000u;
        __atomic_store_n( &cached_env_flags, val, __ATOMIC_RELEASE );
    }
    return val & ~0x80000000u;
}

static inline unsigned int wine_get_fs_flags_dev( dev_t dev )
{
    unsigned int env_flags = wine_get_env_ntfs_flags();
    if (env_flags) return env_flags;
#ifdef __linux__
    return wine_lookup_dev_mountinfo_flags( dev );
#else
    (void)dev;
    return 0;
#endif
}

static inline unsigned int wine_get_fs_flags_fd( int fd )
{
    unsigned int env_flags = wine_get_env_ntfs_flags();
#ifdef __linux__
    struct statfs sfs;
    struct stat st;
    unsigned long magic;
    unsigned int flags = 0;
    int have_st = 0;
#endif

    if (env_flags) return env_flags;
    if (fd < 0) return 0;

#ifdef __linux__
    if (fstat( fd, &st ) == 0)
    {
        unsigned int cached = wine_fs_dev_cache_lookup( st.st_dev );
        if (cached & WINE_FS_CACHE_VALID) return cached & ~WINE_FS_CACHE_VALID;
        have_st = 1;
    }
    if (fstatfs( fd, &sfs ) != 0) return 0;
    magic = (unsigned long)sfs.f_type;
    if (magic == WINE_NTFS3_SUPER_MAGIC || magic == WINE_NTFS_SB_MAGIC)
    {
        flags = WINE_FS_NTFS | WINE_FS_WIN_NAMES;
        if (have_st) flags |= wine_read_dev_mountinfo_flags( st.st_dev );
    }
    else if (magic == WINE_FUSE_SUPER_MAGIC)
    {
        if (have_st) flags = wine_read_dev_mountinfo_flags( st.st_dev );
    }
    else if (magic == WINE_MSDOS_SUPER_MAGIC || magic == WINE_EXFAT_SUPER_MAGIC)
    {
        flags = WINE_FS_WIN_NAMES | WINE_FS_NOCASE;
    }
    if (have_st) wine_fs_dev_cache_store( st.st_dev, flags );
    return flags;
#else
    return 0;
#endif
}

static inline unsigned int wine_get_fs_flags_path( const char *path )
{
    unsigned int env_flags = wine_get_env_ntfs_flags();
#ifdef __linux__
    struct statfs sfs;
    struct stat st;
    char parent[PATH_MAX];
    const char *probe = path;
    unsigned long magic;
    unsigned int flags = 0;
    int have_st = 0;
#endif

    if (env_flags) return env_flags;
    if (!path || !path[0]) return 0;

#ifdef __linux__
    if (stat( probe, &st ) == 0)
    {
        unsigned int cached = wine_fs_dev_cache_lookup( st.st_dev );
        if (cached & WINE_FS_CACHE_VALID) return cached & ~WINE_FS_CACHE_VALID;
        have_st = 1;
    }
    else
    {
        size_t len;
        char *slash;
        if (errno != ENOENT) return 0;
        len = strlen( path );
        if (len >= sizeof(parent)) return 0;
        memcpy( parent, path, len + 1 );
        while ((slash = strrchr( parent, '/' )))
        {
            if (slash == parent)
            {
                parent[1] = 0;
                break;
            }
            *slash = 0;
            if (stat( parent, &st ) == 0)
            {
                unsigned int cached = wine_fs_dev_cache_lookup( st.st_dev );
                if (cached & WINE_FS_CACHE_VALID) return cached & ~WINE_FS_CACHE_VALID;
                have_st = 1;
                probe = parent;
                goto got_probe;
            }
            if (errno != ENOENT) return 0;
        }
        if (stat( parent, &st ) == 0)
        {
            unsigned int cached = wine_fs_dev_cache_lookup( st.st_dev );
            if (cached & WINE_FS_CACHE_VALID) return cached & ~WINE_FS_CACHE_VALID;
            have_st = 1;
            probe = parent;
        }
        else
            return 0;
    }
got_probe:
    if (statfs( probe, &sfs ) != 0) return 0;
    magic = (unsigned long)sfs.f_type;
    if (magic == WINE_NTFS3_SUPER_MAGIC || magic == WINE_NTFS_SB_MAGIC)
    {
        flags = WINE_FS_NTFS | WINE_FS_WIN_NAMES;
        if (have_st) flags |= wine_read_dev_mountinfo_flags( st.st_dev );
    }
    else if (magic == WINE_FUSE_SUPER_MAGIC)
    {
        if (have_st) flags = wine_read_dev_mountinfo_flags( st.st_dev );
    }
    else if (magic == WINE_MSDOS_SUPER_MAGIC || magic == WINE_EXFAT_SUPER_MAGIC)
    {
        flags = WINE_FS_WIN_NAMES | WINE_FS_NOCASE;
    }
    if (have_st) wine_fs_dev_cache_store( st.st_dev, flags );
    return flags;
#else
    return 0;
#endif
}

static inline int wine_is_ntfs_dev( dev_t dev )
{
    return (wine_get_fs_flags_dev( dev ) & WINE_FS_NTFS) != 0;
}

static inline int wine_needs_win_names_dev( dev_t dev )
{
    return (wine_get_fs_flags_dev( dev ) & WINE_FS_WIN_NAMES) != 0;
}

static inline int wine_is_nocase_fs_dev( dev_t dev )
{
    return (wine_get_fs_flags_dev( dev ) & WINE_FS_NOCASE) != 0;
}

static inline int wine_is_ntfs_fd( int fd )
{
    return (wine_get_fs_flags_fd( fd ) & WINE_FS_NTFS) != 0;
}

static inline int wine_is_ntfs_path( const char *path )
{
    return (wine_get_fs_flags_path( path ) & WINE_FS_NTFS) != 0;
}

static inline int wine_needs_win_names_fd( int fd )
{
    return (wine_get_fs_flags_fd( fd ) & WINE_FS_WIN_NAMES) != 0;
}

static inline int wine_needs_win_names_path( const char *path )
{
    return (wine_get_fs_flags_path( path ) & WINE_FS_WIN_NAMES) != 0;
}

static inline int wine_is_nocase_fs_fd( int fd )
{
    return (wine_get_fs_flags_fd( fd ) & WINE_FS_NOCASE) != 0;
}

static inline int wine_is_invalid_ntfs_char( unsigned int ch )
{
    if (ch < 0x20u) return 1;
    switch (ch)
    {
    case '<':
    case '>':
    case ':':
    case '"':
    case '/':
    case '\\':
    case '|':
    case '?':
    case '*':
        return 1;
    default:
        return 0;
    }
}

static inline int wine_is_reserved_dos_name_a( const char *name, size_t len )
{
    size_t base_len = 0;
    char upper[4];
    size_t i;

    if (!name || !len) return 0;

    while (base_len < len && name[base_len] != '.') base_len++;
    while (base_len > 0 && name[base_len - 1] == ' ') base_len--;

    if (base_len != 3 && base_len != 4) return 0;

    for (i = 0; i < base_len; i++)
    {
        unsigned char c = (unsigned char)name[i];
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
        upper[i] = (char)c;
    }

    if (base_len == 3)
    {
        return (!memcmp( upper, "CON", 3 ) ||
                !memcmp( upper, "PRN", 3 ) ||
                !memcmp( upper, "AUX", 3 ) ||
                !memcmp( upper, "NUL", 3 ));
    }
    return ((!memcmp( upper, "COM", 3 ) || !memcmp( upper, "LPT", 3 )) &&
            upper[3] >= '1' && upper[3] <= '9');
}

static inline int wine_is_reserved_dos_name_u16( const unsigned short *name, size_t len )
{
    size_t base_len = 0;
    char upper[4];
    size_t i;

    if (!name || !len) return 0;

    while (base_len < len && name[base_len] != '.') base_len++;
    while (base_len > 0 && name[base_len - 1] == ' ') base_len--;

    if (base_len != 3 && base_len != 4) return 0;

    for (i = 0; i < base_len; i++)
    {
        unsigned short c = name[i];
        if (c > 0x7fu) return 0;
        if (c >= 'a' && c <= 'z') c = (unsigned short)(c - 'a' + 'A');
        upper[i] = (char)c;
    }

    if (base_len == 3)
    {
        return (!memcmp( upper, "CON", 3 ) ||
                !memcmp( upper, "PRN", 3 ) ||
                !memcmp( upper, "AUX", 3 ) ||
                !memcmp( upper, "NUL", 3 ));
    }
    return ((!memcmp( upper, "COM", 3 ) || !memcmp( upper, "LPT", 3 )) &&
            upper[3] >= '1' && upper[3] <= '9');
}

static inline int wine_is_valid_ntfs_component_u16( const unsigned short *name, size_t len )
{
    size_t i;

    if (!name || !len || len > 255) return 0;
    if (name[len - 1] == '.' || name[len - 1] == ' ') return 0;

    for (i = 0; i < len; i++)
    {
        unsigned short ch = name[i];
        if (wine_is_invalid_ntfs_char( ch )) return 0;
        if (ch >= 0xd800u && ch <= 0xdbffu)
        {
            if (i + 1 >= len || name[i + 1] < 0xdc00u || name[i + 1] > 0xdfffu)
                return 0;
            i++;
        }
        else if (ch >= 0xdc00u && ch <= 0xdfffu)
        {
            return 0;
        }
    }

    if (wine_is_reserved_dos_name_u16( name, len )) return 0;
    return 1;
}

static inline int wine_is_valid_ntfs_component_a( const char *name, size_t len )
{
    size_t i = 0;
    size_t utf16_units = 0;

    if (!name || !len) return 0;
    if (name[len - 1] == '.' || name[len - 1] == ' ') return 0;

    while (i < len)
    {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x80u)
        {
            if (wine_is_invalid_ntfs_char( c )) return 0;
            utf16_units += 1;
            i += 1;
        }
        else if ((c & 0xe0u) == 0xc0u)
        {
            unsigned int cp;
            if (i + 1 >= len) return 0;
            if (((unsigned char)name[i + 1] & 0xc0u) != 0x80u) return 0;
            cp = ((unsigned int)(c & 0x1fu) << 6) | ((unsigned char)name[i + 1] & 0x3fu);
            if (cp < 0x80u) return 0;
            utf16_units += 1;
            i += 2;
        }
        else if ((c & 0xf0u) == 0xe0u)
        {
            unsigned int cp;
            if (i + 2 >= len) return 0;
            if (((unsigned char)name[i + 1] & 0xc0u) != 0x80u ||
                ((unsigned char)name[i + 2] & 0xc0u) != 0x80u) return 0;
            cp = ((unsigned int)(c & 0x0fu) << 12) |
                 ((unsigned int)((unsigned char)name[i + 1] & 0x3fu) << 6) |
                 ((unsigned char)name[i + 2] & 0x3fu);
            if (cp < 0x800u || (cp >= 0xd800u && cp <= 0xdfffu)) return 0;
            utf16_units += 1;
            i += 3;
        }
        else if ((c & 0xf8u) == 0xf0u)
        {
            unsigned int cp;
            if (i + 3 >= len) return 0;
            if (((unsigned char)name[i + 1] & 0xc0u) != 0x80u ||
                ((unsigned char)name[i + 2] & 0xc0u) != 0x80u ||
                ((unsigned char)name[i + 3] & 0xc0u) != 0x80u) return 0;
            cp = ((unsigned int)(c & 0x07u) << 18) |
                 ((unsigned int)((unsigned char)name[i + 1] & 0x3fu) << 12) |
                 ((unsigned int)((unsigned char)name[i + 2] & 0x3fu) << 6) |
                 ((unsigned char)name[i + 3] & 0x3fu);
            if (cp < 0x10000u || cp > 0x10ffffu) return 0;
            utf16_units += 2;
            i += 4;
        }
        else
        {
            return 0;
        }
        if (utf16_units > 255) return 0;
    }

    if (wine_is_reserved_dos_name_a( name, len )) return 0;
    return 1;
}

static inline int wine_dosdev_ntfs_name( const char *dev, char *out, size_t out_size )
{
    size_t len, i, pos;

    if (!dev || !dev[0] || !out || out_size < 10) return -1;
    len = strlen( dev );

    if (len == 2 && isalpha( (unsigned char)dev[0] ) && dev[1] == ':')
    {
        int n = snprintf( out, out_size, "%c.drive", tolower( (unsigned char)dev[0] ) );
        return (n > 0 && (size_t)n < out_size) ? n : -1;
    }
    if (len == 3 && isalpha( (unsigned char)dev[0] ) && dev[1] == ':' && dev[2] == ':')
    {
        int n = snprintf( out, out_size, "%c.device", tolower( (unsigned char)dev[0] ) );
        return (n > 0 && (size_t)n < out_size) ? n : -1;
    }

    if (out_size < len + 5) return -1;
    memcpy( out, "dev_", 4 );
    pos = 4;
    for (i = 0; i < len && pos + 1 < out_size; i++)
    {
        unsigned char c = (unsigned char)dev[i];
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
        if (wine_is_invalid_ntfs_char( c )) c = '_';
        out[pos++] = (char)c;
    }
    while (pos > 4 && (out[pos - 1] == '.' || out[pos - 1] == ' '))
        out[pos - 1] = '_';
    out[pos] = 0;
    return (int)pos;
}

static inline int wine_read_dosdev_file( const char *path, char *target, size_t target_size )
{
    int fd;
    struct stat st;
    ssize_t n;

    if (!target || target_size < 2) return -1;
    fd = open( path, O_RDONLY | O_NOFOLLOW );
    if (fd < 0) return -1;
    if (fstat( fd, &st ) != 0 || !S_ISREG( st.st_mode ))
    {
        close( fd );
        errno = ENOENT;
        return -1;
    }
    n = read( fd, target, target_size - 1 );
    close( fd );
    if (n <= 0)
    {
        errno = ENOENT;
        return -1;
    }
    while (n > 0 && (target[n - 1] == '\n' || target[n - 1] == '\r')) n--;
    target[n] = 0;
    return (n > 0) ? (int)n : -1;
}

static inline int wine_write_dosdev_file( const char *path, const char *target )
{
    int fd;
    size_t len = strlen( target );
    ssize_t written;

    fd = open( path, O_WRONLY | O_CREAT | O_TRUNC, 0644 );
    if (fd < 0) return -1;
    written = write( fd, target, len );
    if (written != (ssize_t)len || write( fd, "\n", 1 ) != 1)
    {
        int saved = errno;
        close( fd );
        errno = saved;
        return -1;
    }
    if (close( fd ) != 0) return -1;
    return 0;
}

static inline int wine_read_dosdev_target( const char *dosdevices_dir, const char *dev,
                                           char *target, size_t target_size )
{
    char safe_name[256];
    char safe_path[PATH_MAX];
    char legacy_path[PATH_MAX];
    int use_ntfs_first;
    ssize_t ret;

    if (!dosdevices_dir || !dev || !target || target_size < 2)
    {
        errno = EINVAL;
        return -1;
    }

    use_ntfs_first = wine_needs_win_names_path( dosdevices_dir );

    if (wine_dosdev_ntfs_name( dev, safe_name, sizeof(safe_name) ) > 0 &&
        snprintf( safe_path, sizeof(safe_path), "%s/%s", dosdevices_dir, safe_name ) < (int)sizeof(safe_path))
    {
        if (use_ntfs_first)
        {
            ret = wine_read_dosdev_file( safe_path, target, target_size );
            if (ret > 0) return (int)ret;
        }
    }
    else
    {
        safe_path[0] = 0;
    }

    if (snprintf( legacy_path, sizeof(legacy_path), "%s/%s", dosdevices_dir, dev ) < (int)sizeof(legacy_path))
    {
        ret = readlink( legacy_path, target, target_size - 1 );
        if (ret > 0)
        {
            target[ret] = 0;
            return (int)ret;
        }
    }

    if (!use_ntfs_first && safe_path[0])
    {
        ret = wine_read_dosdev_file( safe_path, target, target_size );
        if (ret > 0) return (int)ret;
    }

    errno = ENOENT;
    return -1;
}

static inline int wine_resolve_dosdev_path( const char *dosdevices_dir, const char *dev,
                                            char *resolved, size_t resolved_size )
{
    char target[PATH_MAX];
    int len, n;
    size_t out_len;

    len = wine_read_dosdev_target( dosdevices_dir, dev, target, sizeof(target) );
    if (len <= 0) return -1;

    if (target[0] == '/')
    {
        n = snprintf( resolved, resolved_size, "%s", target );
    }
    else if (!strncmp( target, "../", 3 ))
    {
        const char *slash = strrchr( dosdevices_dir, '/' );
        if (slash && slash > dosdevices_dir)
            n = snprintf( resolved, resolved_size, "%.*s/%s",
                          (int)(slash - dosdevices_dir), dosdevices_dir, target + 3 );
        else if (slash == dosdevices_dir)
            n = snprintf( resolved, resolved_size, "/%s", target + 3 );
        else
            n = snprintf( resolved, resolved_size, "%s/%s", dosdevices_dir, target );
    }
    else
    {
        n = snprintf( resolved, resolved_size, "%s/%s", dosdevices_dir, target );
    }

    if (n <= 0 || (size_t)n >= resolved_size)
    {
        errno = ENAMETOOLONG;
        return -1;
    }

    out_len = (size_t)n;
    while (out_len > 1 && resolved[out_len - 1] == '/') resolved[--out_len] = 0;
    return (int)out_len;
}

static inline int wine_set_dosdev( const char *dosdevices_dir, const char *dev, const char *target )
{
    char safe_name[256];
    char safe_path[PATH_MAX];
    char legacy_path[PATH_MAX];
    int has_safe = 0;
    int has_legacy = 0;
    struct stat st;

    if (!dosdevices_dir || !dev)
    {
        errno = EINVAL;
        return -1;
    }

    if (wine_dosdev_ntfs_name( dev, safe_name, sizeof(safe_name) ) > 0 &&
        snprintf( safe_path, sizeof(safe_path), "%s/%s", dosdevices_dir, safe_name ) < (int)sizeof(safe_path))
        has_safe = 1;

    if (snprintf( legacy_path, sizeof(legacy_path), "%s/%s", dosdevices_dir, dev ) < (int)sizeof(legacy_path))
        has_legacy = 1;

    if (!target || !target[0])
    {
        if (has_safe) unlink( safe_path );
        if (has_legacy && (!has_safe || strcmp( legacy_path, safe_path ))) unlink( legacy_path );
        return 0;
    }

    if (has_safe && (wine_needs_win_names_path( dosdevices_dir ) ||
                     (lstat( safe_path, &st ) == 0 && S_ISREG( st.st_mode ))))
    {
        if (has_legacy && strcmp( legacy_path, safe_path )) unlink( legacy_path );
        return wine_write_dosdev_file( safe_path, target );
    }

    if (has_legacy)
    {
        unlink( legacy_path );
        if (symlink( target, legacy_path ) == 0) return 0;
        if (has_safe && (errno == EINVAL || errno == EOPNOTSUPP || errno == ENOSYS ||
                         errno == EPERM || errno == EACCES))
            return wine_write_dosdev_file( safe_path, target );
    }
    return -1;
}

static inline void wine_migrate_ntfs_dosdevices( const char *dosdevices_dir )
{
    DIR *dir;
    struct dirent *de;

    if (!dosdevices_dir || !wine_needs_win_names_path( dosdevices_dir )) return;

    dir = opendir( dosdevices_dir );
    if (!dir) return;

    while ((de = readdir( dir )))
    {
        size_t len;
        char legacy_path[PATH_MAX];
        char safe_name[256];
        char safe_path[PATH_MAX];
        char target[PATH_MAX];
        struct stat st;
        ssize_t n;

        if (!strcmp( de->d_name, "." ) || !strcmp( de->d_name, ".." )) continue;
        len = strlen( de->d_name );
        if (wine_is_valid_ntfs_component_a( de->d_name, len )) continue;

        if (snprintf( legacy_path, sizeof(legacy_path), "%s/%s", dosdevices_dir, de->d_name ) >= (int)sizeof(legacy_path))
            continue;

        if (wine_dosdev_ntfs_name( de->d_name, safe_name, sizeof(safe_name) ) > 0 &&
            snprintf( safe_path, sizeof(safe_path), "%s/%s", dosdevices_dir, safe_name ) < (int)sizeof(safe_path))
        {
            if (lstat( safe_path, &st ) != 0)
            {
                n = readlink( legacy_path, target, sizeof(target) - 1 );
                if (n > 0)
                {
                    target[n] = 0;
                    wine_write_dosdev_file( safe_path, target );
                }
            }
        }
        unlink( legacy_path );
    }
    closedir( dir );
}

#endif  /* __WINE_NTFS_COMPAT_H */
