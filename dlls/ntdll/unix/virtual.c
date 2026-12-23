/*
 * Win32 virtual memory functions
 *
 * Copyright 1997, 2002, 2020 Alexandre Julliard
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
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#ifdef HAVE_SYS_STATVFS_H
# include <sys/statvfs.h>
#endif
#include <sys/mman.h>
#include <sys/ioctl.h>
#ifdef HAVE_SYS_SYSINFO_H
# include <sys/sysinfo.h>
#endif
#ifdef HAVE_SYS_SYSCALL_H
# include <sys/syscall.h>
#endif
#ifdef HAVE_SYS_SYSCTL_H
# include <sys/sysctl.h>
#endif
#ifdef HAVE_SYS_PARAM_H
# include <sys/param.h>
#endif
#ifdef HAVE_SYS_QUEUE_H
# include <sys/queue.h>
#endif
#ifdef HAVE_SYS_USER_H
# include <sys/user.h>
#endif
#ifdef HAVE_LIBPROCSTAT_H
# include <libprocstat.h>
#endif
#include <unistd.h>
#include <dlfcn.h>
#ifdef HAVE_VALGRIND_VALGRIND_H
# include <valgrind/valgrind.h>
#endif
#if defined(__APPLE__)
#define host_page_size mac_host_page_size
# include <mach/mach_init.h>
# include <mach/mach_vm.h>
# include <mach/task.h>
# include <mach/thread_state.h>
# include <mach/vm_map.h>
#undef host_page_size
#endif

#if defined(HAVE_LINUX_USERFAULTFD_H) && defined(HAVE_LINUX_FS_H) && !defined(__ANDROID__)
# include <linux/userfaultfd.h>
# include <linux/fs.h>
#if defined(UFFD_FEATURE_WP_ASYNC) && defined(PM_SCAN_WP_MATCHING)
#define USE_UFFD_WRITEWATCH
#endif
#endif

#include "ntstatus.h"
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ddk/wdm.h"
#include "wine/list.h"
#include "wine/rbtree.h"
#include "unix_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(virtual);
WINE_DECLARE_DEBUG_CHANNEL(module);
WINE_DECLARE_DEBUG_CHANNEL(mem_areas);

struct preload_info
{
    void  *addr;
    size_t size;
};

struct builtin_module
{
    struct list  entry;
    unsigned int refcount;
    void        *handle;
    void        *module;
    char        *unix_path;
    void        *unix_handle;
};

static struct list builtin_modules = LIST_INIT( builtin_modules );

struct file_view
{
    struct wine_rb_entry entry;  /* entry in global view tree */
    void         *base;          /* base address */
    size_t        size;          /* size in bytes */
    unsigned int  protect;       /* protection for all pages at allocation time and SEC_* flags */
    BOOL          has_cow_broken;/* TRUE once any page in the view has VPROT_COW_BROKEN */
    BYTE         *ww_latched;    /* latched dirty write-watch bitmap (1 bit/page) */
    BYTE         *locked;        /* working-set lock bitmap (2 bits/page: bit0=MAP_PROCESS, bit1=MAP_SYSTEM) */
};

/* per-page protection flags */
#define VPROT_READ       0x01
#define VPROT_WRITE      0x02
#define VPROT_EXEC       0x04
#define VPROT_WRITECOPY  0x08
#define VPROT_GUARD      0x10
#define VPROT_COMMITTED  0x20
#define VPROT_WRITEWATCH 0x40
#define VPROT_COW_BROKEN 0x80
/* per-mapping protection flags */
#define VPROT_ARM64EC          0x0100  /* view may contain ARM64EC code */
#define VPROT_SYSTEM           0x0200  /* system view (underlying mmap not under our control) */
#define VPROT_PLACEHOLDER      0x0400
#define VPROT_FREE_PLACEHOLDER 0x0800
#define VPROT_MAP_SHARED       0x1000  /* underlying mmap is MAP_SHARED */
#define VPROT_USER_SHARED_DATA 0x2000  /* immutable KUSER_SHARED_DATA page */
#define VPROT_NO_EXECUTE       0x4000  /* SEC_IMAGE_NO_EXECUTE */
#define VPROT_PHYSICAL         0x8000  /* MEM_PHYSICAL AWE region */
#define VPROT_SOFT_COW         0x10000 /* view uses SIGSEGV-trapped software COW */

/* Conversion from VPROT_* to Win32 flags */
static const BYTE VIRTUAL_Win32Flags[16] =
{
    PAGE_NOACCESS,              /* 0 */
    PAGE_READONLY,              /* READ */
    PAGE_READWRITE,             /* WRITE */
    PAGE_READWRITE,             /* READ | WRITE */
    PAGE_EXECUTE,               /* EXEC */
    PAGE_EXECUTE_READ,          /* READ | EXEC */
    PAGE_EXECUTE_READWRITE,     /* WRITE | EXEC */
    PAGE_EXECUTE_READWRITE,     /* READ | WRITE | EXEC */
    PAGE_WRITECOPY,             /* WRITECOPY */
    PAGE_WRITECOPY,             /* READ | WRITECOPY */
    PAGE_WRITECOPY,             /* WRITE | WRITECOPY */
    PAGE_WRITECOPY,             /* READ | WRITE | WRITECOPY */
    PAGE_EXECUTE_WRITECOPY,     /* EXEC | WRITECOPY */
    PAGE_EXECUTE_WRITECOPY,     /* READ | EXEC | WRITECOPY */
    PAGE_EXECUTE_WRITECOPY,     /* WRITE | EXEC | WRITECOPY */
    PAGE_EXECUTE_WRITECOPY      /* READ | WRITE | EXEC | WRITECOPY */
};

static struct wine_rb_tree views_tree;
static pthread_mutex_t virtual_mutex;
pthread_key_t thread_data_key = 0;

static const UINT page_shift = 12;
static const UINT_PTR page_mask = 0xfff;
static const UINT_PTR granularity_mask = 0xffff;

#ifdef __aarch64__
static UINT_PTR host_page_size;
static UINT_PTR host_page_mask;
#else
static const UINT_PTR host_page_size = 0x1000;
static const UINT_PTR host_page_mask = 0xfff;
#endif

/* Note: these are Windows limits, you cannot change them. */
static void *dos_space_start     = (void *)0x10000;         /* start of available DOS space (between 0 and 64K) */
static void *address_space_start = (void *)0x10000;
#ifdef _WIN64
static void *address_space_limit = (void *)0x7fffffff0000;  /* top of the total available address space */
static void *user_space_limit    = (void *)0x7fffffff0000;  /* top of the user address space */
static void *working_set_limit   = (void *)0x7fffffff0000;  /* top of the current working set */
#else
static void *address_space_limit = (void *)0xc0000000;
static void *user_space_limit    = (void *)0x7fff0000;
static void *working_set_limit   = (void *)0x7fff0000;
#endif

static void *host_addr_space_limit;  /* top of the host virtual address space */
static ULONG_PTR top_down_wow_offset;  /* offset for top-down randomization in wow64 */

static struct file_view *arm64ec_view;

ULONG_PTR user_space_wow_limit = 0;
struct _KUSER_SHARED_DATA *user_shared_data = (void *)0x7ffe0000;

/* TEB allocation blocks */
static void *teb_block;
static void **next_free_teb;
static int teb_block_pos;
static size_t teb_block_size;
static struct list teb_list = LIST_INIT( teb_list );

#define ROUND_ADDR(addr,mask) ((void *)((UINT_PTR)(addr) & ~(UINT_PTR)(mask)))
#define ROUND_SIZE(addr,size,mask) (((SIZE_T)(size) + ((UINT_PTR)(addr) & (mask)) + (mask)) & ~(UINT_PTR)(mask))

#define VIRTUAL_DEBUG_DUMP_VIEW(view) do { if (TRACE_ON(virtual)) dump_view(view); } while (0)

#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

#undef MAP_FIXED_NOREPLACE
#ifndef MAP_FIXED_NOREPLACE
# ifdef linux
#  define MAP_FIXED_NOREPLACE 0x100000
# elif defined MAP_TRYFIXED
#  define MAP_FIXED_NOREPLACE MAP_TRYFIXED
# else
#  define MAP_FIXED_NOREPLACE 0
# endif
#endif

#ifdef _WIN64  /* on 64-bit the page protection bytes use a 2-level table */
static const size_t pages_vprot_shift = 20;
static const size_t pages_vprot_mask = (1 << 20) - 1;
static size_t pages_vprot_size;
static BYTE **pages_vprot;
#else  /* on 32-bit we use a simple array with one byte per page */
static BYTE *pages_vprot;
#endif

static int use_kernel_writewatch;
static int pagemap_fd = -2;
#ifdef USE_UFFD_WRITEWATCH
static int uffd_fd;
#endif

static int get_pagemap_fd(void)
{
    int fd = pagemap_fd;
    if (fd != -2) return fd;
#ifdef __linux__
#ifdef O_CLOEXEC
    if ((fd = open( "/proc/self/pagemap", O_RDONLY | O_CLOEXEC, 0 )) == -1 && errno == EINVAL)
#endif
        fd = open( "/proc/self/pagemap", O_RDONLY, 0 );
    if (fd == -1) WARN( "unable to open /proc/self/pagemap\n" );
    else fcntl( fd, F_SETFD, FD_CLOEXEC );  /* in case O_CLOEXEC isn't supported */
    pagemap_fd = fd;
#else
    pagemap_fd = -1;
#endif
    return pagemap_fd;
}

static inline BOOL view_uses_hw_cow( const struct file_view *view )
{
    return view && !(view->protect & (VPROT_MAP_SHARED | VPROT_SOFT_COW)) && get_pagemap_fd() >= 0;
}

static inline BOOL is_pagemap_cow_broken( UINT64 entry )
{
    /* Swapped pages (bit 62) are always private anonymous. Present pages (bit 63) are
     * COW-broken when not file-mapped (bit 61 == 0) and exclusively mapped (bit 56 == 1,
     * which excludes the kernel shared zero page on read-only anonymous faults). */
    if (entry & (1ULL << 62)) return TRUE;
    return (entry & (1ULL << 63)) && !(entry & (1ULL << 61)) && (entry & (1ULL << 56));
}

static struct file_view *view_block_start, *view_block_end, *next_free_view;
static const size_t view_block_size = 0x100000;
static BOOL force_exec_prot;  /* whether to force PROT_EXEC on all PROT_READ mmaps */
static BOOL write_exec_disallowed;  /* whether PROT_WRITE | PROT_EXEC is disallowed by the OS */
static BOOL enable_write_exceptions;  /* raise exception on writes to executable memory */

static UINT_PTR *mem_areas;
static const UINT_PTR initial_mem_areas[] = { 0, ~(UINT_PTR)0 };
static unsigned int mem_areas_size = 0x1000 << sizeof(void*);
static unsigned int mem_areas_count = ARRAY_SIZE(initial_mem_areas);

enum area_state
{
    AREA_FREE,      /* free (but may have been allocated by host) */
    AREA_RESERVED,  /* reserved, available for allocations */
    AREA_BLOCKED,   /* reserved, but blocked for allocations */
    AREA_ALLOCATED, /* reserved and allocated to a view */
};

/* reserved area allocation ranges */
struct alloc_range
{
    void *start;
    void *end;
};

#ifdef _WIN64
static struct alloc_range low_range  = { (void *)0x10000, (void *)0x200000000 };
static struct alloc_range high_range = { (void *)0x7ff600000000, (void *)0x7ff600000000 };
#else
static struct alloc_range low_range  = { (void *)0x10000, (void *)0x40000000 };
static struct alloc_range high_range = { (void *)0x7f000000, (void *)0x7fff0000 };
#endif


static inline BOOL is_beyond_limit( const void *addr, size_t size, const void *limit )
{
    return (addr >= limit || (const char *)addr + size > (const char *)limit);
}

static inline BOOL is_vprot_exec_write( BYTE vprot )
{
    return (vprot & VPROT_EXEC) && (vprot & (VPROT_WRITE | VPROT_WRITECOPY));
}

static inline BOOL needs_force_exec( const void *addr )
{
    return force_exec_prot && (UINT_PTR)addr <= limit_4g - 1;
}

/* check if a write or exec fault can be caused by write+exec being disallowed */
static inline BOOL is_write_exec_fault( const void *addr, BYTE vprot )
{
    if (!write_exec_disallowed) return FALSE;
    if (!(vprot & (VPROT_WRITE | VPROT_WRITECOPY))) return FALSE;  /* not writable */
    if (vprot & VPROT_EXEC) return TRUE;  /* explicit exec */
    return needs_force_exec( addr ) && (vprot & VPROT_READ); /* forced exec */
}

/* mmap() anonymous memory at a fixed address */
void *anon_mmap_fixed( void *start, size_t size, int prot, int flags )
{
    assert( !((UINT_PTR)start & host_page_mask) );
    assert( !(size & host_page_mask) );

    return mmap( start, size, prot, MAP_PRIVATE | MAP_ANON | MAP_FIXED | flags, -1, 0 );
}

/* allocate anonymous mmap() memory at any address */
void *anon_mmap_alloc( size_t size, int prot )
{
    assert( !(size & host_page_mask) );

    return mmap( NULL, size, prot, MAP_PRIVATE | MAP_ANON, -1, 0 );
}

static inline UINT_PTR make_mem_area( void *base, enum area_state state )
{
    return (UINT_PTR)base | state;
}

static inline void *mem_area_base( unsigned int pos )
{
    return (void *)(mem_areas[pos] & ~(UINT_PTR)0xff);
}

static inline void *mem_area_end( unsigned int pos )
{
    return mem_area_base( pos + 1 );
}

static inline enum area_state mem_area_state( unsigned int pos )
{
    return mem_areas[pos] & 0xff;
}

/* find the mem area containing the address */
static unsigned int find_mem_area( void *addr )
{
    int min = 0, max = mem_areas_count - 1;
    while (min <= max)
    {
        int pos = (min + max) / 2;
        if (mem_area_base( pos ) > addr) max = pos - 1;
        else if (mem_area_base( pos ) < addr) min = pos + 1;
        else return pos;
    }
    return max;
}

/* helper for set_mem_area_state */
static void move_mem_areas( unsigned int dst, unsigned int src )
{
    int diff = dst - src;

    assert( mem_areas_count + diff <= mem_areas_size );
    if (!diff) return;
    memmove( &mem_areas[dst], &mem_areas[src], (mem_areas_count - src) * sizeof(mem_areas[0]) );
    mem_areas_count += diff;
}

/* set the mem area state for the specified address range */
static void set_mem_area_state( void *addr, SIZE_T size, enum area_state state )
{
    void *end = (char *)addr + size;
    unsigned int start_pos, end_pos;

    assert( !((UINT_PTR)addr & granularity_mask) );
    assert( !(size & granularity_mask) );
    if (!end) end = (void *)~granularity_mask;  /* avoid wrap-around */

    start_pos = end_pos = find_mem_area( addr );
    while (end >= mem_area_base( end_pos + 1 )) end_pos++;

    if (mem_area_state( start_pos ) == state)
    {
        if (start_pos == end_pos) return;  /* nothing to do */
        addr = mem_area_base( start_pos );
    }
    else if (start_pos && mem_area_state( start_pos - 1 ) == state)
    {
        if (addr == mem_area_base( start_pos )) addr = mem_area_base( --start_pos );  /* merge with prev */
    }
    if (mem_area_state( end_pos ) == state) end = mem_area_base( ++end_pos );  /* merge with next */
    if (addr == mem_area_base( start_pos )) start_pos--;  /* reuse prev */

    move_mem_areas( start_pos + 2, end_pos );
    mem_areas[start_pos + 1] = make_mem_area( addr, state );
    mem_areas[start_pos + 2] = make_mem_area( end, mem_area_state( start_pos + 2 ) );
}

static void dump_mem_areas(void)
{
    static const char *states[] = { "free", "reserved", "blocked", "allocated" };

    TRACE_(mem_areas)( "%u memory areas:\n", mem_areas_count );
    for (UINT i = 0; i < mem_areas_count - 1; i++)
        TRACE_(mem_areas)( "    %p-%p: %s\n",
                           mem_area_base( i ), mem_area_base( i + 1 ), states[mem_area_state(i)] );
}

#ifdef USE_UFFD_WRITEWATCH
static void kernel_writewatch_init(void)
{
    struct uffdio_api uffdio_api;

    uffd_fd = syscall( __NR_userfaultfd, O_CLOEXEC | O_NONBLOCK | UFFD_USER_MODE_ONLY );
    if (uffd_fd == -1) return;

    uffdio_api.api = UFFD_API;
    uffdio_api.features = UFFD_FEATURE_WP_ASYNC | UFFD_FEATURE_WP_UNPOPULATED;
    if (ioctl( uffd_fd, UFFDIO_API, &uffdio_api ) || uffdio_api.api != UFFD_API)
    {
        close( uffd_fd );
        return;
    }
    pagemap_fd = open( "/proc/self/pagemap", O_CLOEXEC | O_RDONLY );
    if (pagemap_fd == -1)
    {
        ERR( "Error opening /proc/self/pagemap.\n" );
        close( uffd_fd );
        return;
    }
    use_kernel_writewatch = 1;
    TRACE( "Using kernel write watches.\n" );
}

static void kernel_writewatch_reset( void *start, SIZE_T len )
{
    struct pm_scan_arg arg = { 0 };

    len = ROUND_SIZE( start, len, host_page_mask );
    start = (char *)ROUND_ADDR( start, host_page_mask );

    arg.size = sizeof(arg);
    arg.start = (UINT_PTR)start;
    arg.end = arg.start + len;
    arg.flags = PM_SCAN_WP_MATCHING;
    arg.category_mask = PAGE_IS_WRITTEN;
    arg.return_mask = PAGE_IS_WRITTEN;
    if (ioctl( pagemap_fd, PAGEMAP_SCAN, &arg ) < 0)
        ERR( "ioctl(PAGEMAP_SCAN) failed, err %s.\n", strerror(errno) );
}

static void kernel_writewatch_register_range( struct file_view *view, void *base, size_t size )
{
    struct uffdio_register uffdio_register;
    struct uffdio_writeprotect wp;

    if (!(view->protect & VPROT_WRITEWATCH) || !use_kernel_writewatch) return;

    size = ROUND_SIZE( base, size, host_page_mask );
    base = (char *)ROUND_ADDR( base, host_page_mask );

    /* Transparent huge pages will result in larger areas reported as dirty. */
    madvise( base, size, MADV_NOHUGEPAGE );

    uffdio_register.range.start = (UINT_PTR)base;
    uffdio_register.range.len = size;
    uffdio_register.mode = UFFDIO_REGISTER_MODE_WP;
    if (ioctl( uffd_fd, UFFDIO_REGISTER, &uffdio_register ) == -1)
    {
        ERR( "ioctl( UFFDIO_REGISTER ) failed, %s.\n", strerror(errno) );
        return;
    }

    if (!(uffdio_register.ioctls & UFFDIO_WRITEPROTECT))
    {
        ERR( "uffdio_register.ioctls %s.\n", wine_dbgstr_longlong(uffdio_register.ioctls) );
        return;
    }
    wp.range.start = (UINT_PTR)base;
    wp.range.len = size;
    wp.mode = UFFDIO_WRITEPROTECT_MODE_WP;

    if (ioctl( uffd_fd, UFFDIO_WRITEPROTECT, &wp ) == -1)
        ERR( "ioctl( UFFDIO_WRITEPROTECT ) failed, %s.\n", strerror(errno) );
}

static void kernel_get_write_watches( void *base, SIZE_T size, void **buffer, ULONG_PTR *count, BOOL reset )
{
    struct pm_scan_arg arg = { 0 };
    struct page_region rgns[256];
    SIZE_T buffer_len = *count;
    char *addr, *next_addr;
    int rgn_count, i;
    size_t end, granularity = host_page_size / page_size;

    assert( !(size & page_mask) );

    end = (size_t)((char *)base + size);
    size = ROUND_SIZE( base, size, host_page_mask );
    addr = (char *)ROUND_ADDR( base, host_page_mask );

    arg.size = sizeof(arg);
    arg.vec = (ULONG_PTR)rgns;
    arg.vec_len = ARRAY_SIZE(rgns);
    if (reset) arg.flags |= PM_SCAN_WP_MATCHING;
    arg.category_mask = PAGE_IS_WRITTEN;
    arg.return_mask = PAGE_IS_WRITTEN;

    *count = 0;
    while (1)
    {
        arg.start = (UINT_PTR)addr;
        arg.end = arg.start + size;
        arg.max_pages = (buffer_len + granularity - 1) / granularity;

        if ((rgn_count = ioctl( pagemap_fd, PAGEMAP_SCAN, &arg )) < 0)
        {
            ERR( "ioctl( PAGEMAP_SCAN ) failed, error %s.\n", strerror(errno) );
            return;
        }
        if (!rgn_count) break;

        assert( rgn_count <= ARRAY_SIZE(rgns) );
        for (i = 0; i < rgn_count; ++i)
        {
            size_t c_addr = max( rgns[i].start, (size_t)base );

            rgns[i].end = min( rgns[i].end, end );
            assert( rgns[i].categories == PAGE_IS_WRITTEN );
            while (buffer_len && c_addr < rgns[i].end)
            {
                buffer[(*count)++] = (void *)c_addr;
                --buffer_len;
                c_addr += page_size;
            }
            if (!buffer_len) break;
        }
        if (!buffer_len || rgn_count < arg.vec_len) break;
        next_addr = (char *)(ULONG_PTR)arg.walk_end;
        assert( size >= next_addr - addr );
        if (!(size -= next_addr - addr)) break;
        addr = next_addr;
    }
}
#else
static void kernel_writewatch_init(void)
{
}

static void kernel_writewatch_reset( void *start, SIZE_T len )
{
}

static void kernel_writewatch_register_range( struct file_view *view, void *base, size_t size )
{
}

static void kernel_get_write_watches( void *base, SIZE_T size, void **buffer, ULONG_PTR *count, BOOL reset )
{
    assert( 0 );
}
#endif

static void mem_area_add_view( struct file_view *view )
{
    size_t size = ROUND_SIZE( view->base, view->size, granularity_mask );
    void *base = ROUND_ADDR( view->base, granularity_mask );
    void *end = (char *)base + size;
    unsigned int area = find_mem_area( base );

    if (mem_area_end( area ) >= end && mem_area_state( area ) == AREA_FREE) return;
    set_mem_area_state( base, size, AREA_ALLOCATED );
}

static void mem_area_remove_view( struct file_view *view )
{
    struct file_view *prev, *next;
    void *base = ROUND_ADDR( view->base, granularity_mask );
    void *end = (char *)base + ROUND_SIZE( view->base, view->size, granularity_mask );
    unsigned int area = find_mem_area( base );

    if (mem_area_state( area ) == AREA_FREE) return;

    if ((prev = RB_ENTRY_VALUE( rb_prev( &view->entry ), struct file_view, entry )))
    {
        void *prev_base = ROUND_ADDR( prev->base, granularity_mask );
        void *prev_end = (char *)prev_base + ROUND_SIZE( prev->base, prev->size, granularity_mask );
        if (prev_end > base) base = prev_end;
    }
    if ((next = RB_ENTRY_VALUE( rb_next( &view->entry ), struct file_view, entry )))
    {
        void *next_base = ROUND_ADDR( next->base, granularity_mask );
        if (next_base < end) end = next_base;
    }
    if (base < end) set_mem_area_state( base, (char *)end - (char *)base, AREA_RESERVED );
}

static void *anon_mmap_tryfixed( void *start, size_t size, int prot, int flags )
{
    void *ptr;

#if defined(__FreeBSD__) || defined(__FreeBSD_kernel__)
    ptr = mmap( start, size, prot, MAP_FIXED | MAP_EXCL | MAP_PRIVATE | MAP_ANON | flags, -1, 0 );
    if (ptr == MAP_FAILED && errno == EINVAL) errno = EEXIST;
#elif defined(__APPLE__)
    mach_vm_address_t result = (mach_vm_address_t)start;
    kern_return_t ret = mach_vm_map( mach_task_self(), &result, size, 0, VM_FLAGS_FIXED,
                                     MEMORY_OBJECT_NULL, 0, 0, prot, VM_PROT_ALL, VM_INHERIT_COPY );

    if (!ret)
    {
        if ((ptr = anon_mmap_fixed( start, size, prot, flags )) == MAP_FAILED)
            mach_vm_deallocate( mach_task_self(), result, size );
    }
    else
    {
        errno = (ret == KERN_NO_SPACE ? EEXIST : ENOMEM);
        ptr = MAP_FAILED;
    }
#else
    ptr = mmap( start, size, prot, MAP_FIXED_NOREPLACE | MAP_PRIVATE | MAP_ANON | flags, -1, 0 );
#endif
    if (ptr != MAP_FAILED && ptr != start)
    {
        munmap( ptr, size );
        ptr = MAP_FAILED;
        errno = EEXIST;
    }
    return ptr;
}

static void reserve_area( void *addr, void *end )
{
    /* use a larger alignment for 64-bit space, we don't need to reserve every single block */
    size_t align_mask = ((ULONGLONG)(UINT_PTR)addr >> 32) ? 0xffffff : granularity_mask;
#ifdef __APPLE__
    mach_vm_address_t address = (mach_vm_address_t)addr;
    mach_vm_address_t end_address = (mach_vm_address_t)end;

    while (address < end_address)
    {
        mach_vm_address_t hole_address = address;
        size_t hole_size;
        kern_return_t ret;
        mach_vm_size_t size;
        vm_region_basic_info_data_64_t info;
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t dummy_object_name = MACH_PORT_NULL;

        /* find the mapped region at or above the current address. */
        ret = mach_vm_region(mach_task_self(), &address, &size, VM_REGION_BASIC_INFO_64,
                             (vm_region_info_t)&info, &count, &dummy_object_name);
        if (ret != KERN_SUCCESS)
        {
            address = end_address;
            size = 0;
        }

        if (end_address < address)
            address = end_address;

        if (hole_address < address && (hole_size = (address - hole_address) & ~align_mask))
        {
            /* found a hole, attempt to reserve it. */
            mach_vm_address_t alloc_address = hole_address;

            ret = mach_vm_map( mach_task_self(), &alloc_address, hole_size, 0, VM_FLAGS_FIXED,
                               MEMORY_OBJECT_NULL, 0, 0, PROT_NONE, VM_PROT_ALL, VM_INHERIT_COPY );
            if (!ret) set_mem_area_state( (void*)hole_address, hole_size, AREA_RESERVED );
            else if (ret == KERN_NO_SPACE)
            {
                /* something filled (part of) the hole before we could.
                   go back and look again. */
                address = hole_address;
                continue;
            }
        }
        address = (address + size + align_mask) & ~align_mask;
    }
#else
    size_t size = (char *)end - (char *)addr;

    if (!size) return;
    if (addr >= host_addr_space_limit) return;

    if (anon_mmap_tryfixed( addr, size, PROT_NONE, MAP_NORESERVE ) != MAP_FAILED)
    {
        set_mem_area_state( addr, size, AREA_RESERVED );
        return;
    }
    size = (size / 2) & ~align_mask;
    if (size)
    {
        reserve_area( addr, (char *)addr + size );
        reserve_area( (char *)addr + size, end );
    }
#endif /* __APPLE__ */
}

/***********************************************************************
 *           get_wow_user_space_limit
 */
static ULONG_PTR get_wow_user_space_limit(void)
{
#ifdef _WIN64
    return user_space_wow_limit & ~granularity_mask;
#endif
    return (ULONG_PTR)user_space_limit;
}


/***********************************************************************
 *           add_builtin_module
 */
static void add_builtin_module( void *module, void *handle )
{
    struct builtin_module *builtin;

    if (!(builtin = malloc( sizeof(*builtin) ))) return;
    builtin->handle      = handle;
    builtin->module      = module;
    builtin->refcount    = 1;
    builtin->unix_path   = NULL;
    builtin->unix_handle = NULL;
    list_add_tail( &builtin_modules, &builtin->entry );
}


/***********************************************************************
 *           get_builtin_module
 */
static struct builtin_module *get_builtin_module( void *module )
{
    struct builtin_module *builtin;

    LIST_FOR_EACH_ENTRY( builtin, &builtin_modules, struct builtin_module, entry )
        if (builtin->module == module) return builtin;

    return NULL;
}


/***********************************************************************
 *           release_builtin_module
 */
static void release_builtin_module( void *module )
{
    struct builtin_module *builtin = get_builtin_module( module );

    if (!builtin) return;
    if (--builtin->refcount) return;
    list_remove( &builtin->entry );
    if (builtin->handle) dlclose( builtin->handle );
    if (builtin->unix_handle) dlclose( builtin->unix_handle );
    free( builtin->unix_path );
    free( builtin );
}


/***********************************************************************
 *           get_builtin_so_handle
 */
void *get_builtin_so_handle( void *module )
{
    sigset_t sigset;
    void *ret = NULL;
    struct builtin_module *builtin;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if ((builtin = get_builtin_module( module )))
    {
        ret = builtin->handle;
        if (ret) builtin->refcount++;
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return ret;
}


/***********************************************************************
 *           get_unixlib_funcs
 */
static NTSTATUS get_unixlib_funcs( void *so_handle, BOOL wow, const void **funcs, NTSTATUS (**entry)(void) )
{
    *funcs = dlsym( so_handle, wow ? "__wine_unix_call_wow64_funcs" : "__wine_unix_call_funcs" );
    if (!*funcs) *entry = dlsym( so_handle, "__wine_unix_lib_init" );
    return *funcs || *entry ? STATUS_SUCCESS : STATUS_ENTRYPOINT_NOT_FOUND;
}


/***********************************************************************
 *           load_builtin_unixlib
 */
static NTSTATUS load_builtin_unixlib( void *module, BOOL wow, const void **funcs )
{
    NTSTATUS (*entry)(void) = NULL;
    sigset_t sigset;
    NTSTATUS status = STATUS_DLL_NOT_FOUND;
    struct builtin_module *builtin;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if ((builtin = get_builtin_module( module )))
    {
        if (builtin->unix_path && !builtin->unix_handle)
        {
            builtin->unix_handle = dlopen( builtin->unix_path, RTLD_NOW );
            if (!builtin->unix_handle)
                WARN_(module)( "failed to load %s: %s\n", debugstr_a(builtin->unix_path), dlerror() );
        }
        if (builtin->unix_handle) status = get_unixlib_funcs( builtin->unix_handle, wow, funcs, &entry );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    if (!status && entry) status = entry();
    return status;
}


/***********************************************************************
 *           set_builtin_unixlib_name
 */
NTSTATUS set_builtin_unixlib_name( void *module, const char *name )
{
    sigset_t sigset;
    NTSTATUS status = STATUS_SUCCESS;
    struct builtin_module *builtin;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if ((builtin = get_builtin_module( module )))
    {
        if (!builtin->unix_path) builtin->unix_path = strdup( name );
        else status = STATUS_IMAGE_ALREADY_LOADED;
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


static inline int is_view_valloc( const struct file_view *view )
{
    return !(view->protect & (SEC_FILE | SEC_RESERVE | SEC_COMMIT));
}

/***********************************************************************
 *           get_page_vprot
 *
 * Return the page protection byte.
 */
static BYTE get_page_vprot( const void *addr )
{
    size_t idx = (size_t)addr >> page_shift;

#ifdef _WIN64
    if ((idx >> pages_vprot_shift) >= pages_vprot_size) return 0;
    if (!pages_vprot[idx >> pages_vprot_shift]) return 0;
    return pages_vprot[idx >> pages_vprot_shift][idx & pages_vprot_mask];
#else
    return pages_vprot[idx];
#endif
}


/***********************************************************************
 *           get_host_page_vprot
 *
 * Return the union of the page protection bytes of all the pages making up the host page.
 */
static BYTE get_host_page_vprot( const void *addr )
{
    size_t i, idx = (size_t)ROUND_ADDR( addr, host_page_mask ) >> page_shift;
    const BYTE *vprot_ptr;
    BYTE vprot = 0;

#ifdef _WIN64
    if ((idx >> pages_vprot_shift) >= pages_vprot_size) return 0;
    if (!pages_vprot[idx >> pages_vprot_shift]) return 0;
    assert( host_page_mask >> page_shift <= pages_vprot_mask );
    vprot_ptr = pages_vprot[idx >> pages_vprot_shift] + (idx & pages_vprot_mask);
#else
    vprot_ptr = pages_vprot + idx;
#endif
    for (i = 0; i < host_page_size / page_size; i++) vprot |= vprot_ptr[i];
    return vprot;
}


/***********************************************************************
 *           get_vprot_range_size
 *
 * Return the size of the region with equal masked vprot byte.
 * Also return the protections for the first page.
 * The function assumes that base and size are page aligned.
 */
static SIZE_T get_vprot_range_size( char *base, SIZE_T size, BYTE mask, BYTE *vprot )
{
    static const UINT_PTR word_from_byte = (UINT_PTR)0x101010101010101;
    static const UINT_PTR index_align_mask = sizeof(UINT_PTR) - 1;
    SIZE_T curr_idx, start_idx, end_idx, aligned_start_idx;
    UINT_PTR vprot_word, mask_word;
    const BYTE *vprot_ptr;

    TRACE("base %p, size %p, mask %#x.\n", base, (void *)size, mask);

    curr_idx = start_idx = (size_t)base >> page_shift;
    end_idx = start_idx + (size >> page_shift);

    aligned_start_idx = ROUND_SIZE( 0, start_idx, index_align_mask );
    if (aligned_start_idx > end_idx) aligned_start_idx = end_idx;

#ifdef _WIN64
    if (!(vprot_ptr = pages_vprot[curr_idx >> pages_vprot_shift]))
    {
        *vprot = 0;
        curr_idx = (curr_idx & ~pages_vprot_mask) + pages_vprot_mask + 1;
    }
    else
    {
        vprot_ptr += curr_idx & pages_vprot_mask;
        *vprot = *vprot_ptr;
    }
#else
    vprot_ptr = pages_vprot + curr_idx;
    *vprot = *vprot_ptr;
#endif

    /* Page count page table is at least the multiples of sizeof(UINT_PTR)
     * so we don't have to worry about crossing the boundary on unaligned idx values. */

    for (; curr_idx < aligned_start_idx; ++curr_idx, ++vprot_ptr)
        if ((*vprot ^ *vprot_ptr) & mask) return (curr_idx - start_idx) << page_shift;

    vprot_word = word_from_byte * *vprot;
    mask_word = word_from_byte * mask;
    while (curr_idx < end_idx)
    {
#ifdef _WIN64
        if (!(curr_idx & pages_vprot_mask) && !(vprot_ptr = pages_vprot[curr_idx >> pages_vprot_shift]))
        {
            if (*vprot & mask) return (curr_idx - start_idx) << page_shift;
            curr_idx += pages_vprot_mask + 1;
            continue;
        }
#endif
        if ((vprot_word ^ *(UINT_PTR *)vprot_ptr) & mask_word)
        {
            for (; curr_idx < end_idx; ++curr_idx, ++vprot_ptr)
                if ((*vprot ^ *vprot_ptr) & mask) break;
            return (curr_idx - start_idx) << page_shift;
        }
        curr_idx += sizeof(UINT_PTR);
        vprot_ptr += sizeof(UINT_PTR);
    }
    return size;
}

/***********************************************************************
 *           set_page_vprot
 *
 * Set a range of page protection bytes.
 */
static void set_page_vprot( const void *addr, size_t size, BYTE vprot )
{
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;

#ifdef _WIN64
    while (idx >> pages_vprot_shift != end >> pages_vprot_shift)
    {
        size_t dir_size = pages_vprot_mask + 1 - (idx & pages_vprot_mask);
        memset( pages_vprot[idx >> pages_vprot_shift] + (idx & pages_vprot_mask), vprot, dir_size );
        idx += dir_size;
    }
    memset( pages_vprot[idx >> pages_vprot_shift] + (idx & pages_vprot_mask), vprot, end - idx );
#else
    memset( pages_vprot + idx, vprot, end - idx );
#endif
}


/***********************************************************************
 *           reset_page_vprot
 *
 * Reset a range of page protection bytes to zero.
 */
static void reset_page_vprot( const void *addr, size_t size )
{
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;

#ifdef _WIN64
    while (idx >> pages_vprot_shift != end >> pages_vprot_shift)
    {
        size_t dir_size = pages_vprot_mask + 1 - (idx & pages_vprot_mask);
        if (pages_vprot[idx >> pages_vprot_shift])
            memset( pages_vprot[idx >> pages_vprot_shift] + (idx & pages_vprot_mask), 0, dir_size );
        idx += dir_size;
    }
    if (pages_vprot[idx >> pages_vprot_shift])
        memset( pages_vprot[idx >> pages_vprot_shift] + (idx & pages_vprot_mask), 0, end - idx );
#else
    memset( pages_vprot + idx, 0, end - idx );
#endif
}


/***********************************************************************
 *           set_page_vprot_bits
 *
 * Set or clear bits in a range of page protection bytes.
 */
static void set_page_vprot_bits( const void *addr, size_t size, BYTE set, BYTE clear )
{
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;

#ifdef _WIN64
    for ( ; idx < end; idx++)
    {
        BYTE *ptr = pages_vprot[idx >> pages_vprot_shift];
        if (!ptr || !ptr[idx & pages_vprot_mask]) continue;
        ptr[idx & pages_vprot_mask] = (ptr[idx & pages_vprot_mask] & ~clear) | set;
    }
#else
    for ( ; idx < end; idx++) if (pages_vprot[idx]) pages_vprot[idx] = (pages_vprot[idx] & ~clear) | set;
#endif
}


/***********************************************************************
 *           set_page_vprot_default
 *
 * Set a default value for page protection bytes that are not set yet.
 */
static void set_page_vprot_default( const void *addr, size_t size, BYTE vprot )
{
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;

#ifdef _WIN64
    for ( ; idx < end; idx++)
    {
        BYTE *ptr = pages_vprot[idx >> pages_vprot_shift] + (idx & pages_vprot_mask);
        if (!*ptr) *ptr = vprot;
    }
#else
    for ( ; idx < end; idx++) if (!pages_vprot[idx]) pages_vprot[idx] = vprot;
#endif
}


/***********************************************************************
 *           set_page_vprot_exec_write_protect
 *
 * Write protect pages that are executable.
 */
static BOOL set_page_vprot_exec_write_protect( const void *addr, size_t size )
{
    BOOL ret = FALSE;
#ifdef _WIN64 /* only supported on 64-bit so assume 2-level table */
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;

    for ( ; idx < end; idx++)
    {
        BYTE *ptr = pages_vprot[idx >> pages_vprot_shift];
        if (!ptr || !is_vprot_exec_write( ptr[idx & pages_vprot_mask] )) continue;
        ptr[idx & pages_vprot_mask] |= VPROT_WRITEWATCH;
        ret = TRUE;
    }
#endif
    return ret;
}


/***********************************************************************
 *           alloc_pages_vprot
 *
 * Allocate the page protection bytes for a given range.
 */
static BOOL alloc_pages_vprot( const void *addr, size_t size )
{
#ifdef _WIN64
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;
    size_t i;
    void *ptr;

    assert( end <= pages_vprot_size << pages_vprot_shift );
    for (i = idx >> pages_vprot_shift; i < (end + pages_vprot_mask) >> pages_vprot_shift; i++)
    {
        if (pages_vprot[i]) continue;
        if ((ptr = anon_mmap_alloc( pages_vprot_mask + 1, PROT_READ | PROT_WRITE )) == MAP_FAILED)
        {
            ERR( "anon mmap error %s for vprot table, size %08lx\n", strerror(errno), pages_vprot_mask + 1 );
            return FALSE;
        }
        pages_vprot[i] = ptr;
    }
#endif
    return TRUE;
}


static inline UINT64 maskbits( size_t idx )
{
    return ~(UINT64)0 << (idx & 63);
}

/***********************************************************************
 *           set_arm64ec_range
 */
static void set_arm64ec_range( const void *addr, size_t size )
{
    UINT64 *map = arm64ec_view->base;
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;
    size_t pos = idx / 64;
    size_t end_pos = end / 64;

    if (end_pos > pos)
    {
        map[pos++] |= maskbits( idx );
        while (pos < end_pos) map[pos++] = ~(UINT64)0;
        if (end & 63) map[pos] |= ~maskbits( end );
    }
    else map[pos] |= maskbits( idx ) & ~maskbits( end );
}


/***********************************************************************
 *           clear_arm64ec_range
 */
static void clear_arm64ec_range( const void *addr, size_t size )
{
    UINT64 *map = arm64ec_view->base;
    size_t idx = (size_t)addr >> page_shift;
    size_t end = ((size_t)addr + size + page_mask) >> page_shift;
    size_t pos = idx / 64;
    size_t end_pos = end / 64;

    if (end_pos > pos)
    {
        map[pos++] &= ~maskbits( idx );
        while (pos < end_pos) map[pos++] = 0;
        if (end & 63) map[pos] &= maskbits( end );
    }
    else map[pos] &= ~maskbits( idx ) | maskbits( end );
}


/***********************************************************************
 *           compare_view
 *
 * View comparison function used for the rb tree.
 */
static int compare_view( const void *addr, const struct wine_rb_entry *entry )
{
    struct file_view *view = WINE_RB_ENTRY_VALUE( entry, struct file_view, entry );

    if (addr < view->base) return -1;
    if (addr > view->base) return 1;
    return 0;
}


/***********************************************************************
 *           get_prot_str
 */
static const char *get_prot_str( BYTE prot )
{
    static char buffer[6];
    buffer[0] = (prot & VPROT_COMMITTED) ? 'c' : '-';
    buffer[1] = (prot & VPROT_GUARD) ? 'g' : ((prot & VPROT_WRITEWATCH) ? 'H' : '-');
    buffer[2] = (prot & VPROT_READ) ? 'r' : '-';
    buffer[3] = (prot & VPROT_WRITECOPY) ? 'W' : ((prot & VPROT_WRITE) ? 'w' : '-');
    buffer[4] = (prot & VPROT_EXEC) ? 'x' : '-';
    buffer[5] = 0;
    return buffer;
}


static BOOL is_cow_signal_ready(void)
{
    static BOOL ready;
    if (!ready)
    {
        struct sigaction sa;
        if (!sigaction( SIGSEGV, NULL, &sa ) && (sa.sa_flags & SA_SIGINFO) && sa.sa_sigaction)
            ready = TRUE;
    }
    return ready;
}

/***********************************************************************
 *           get_unix_prot_ex
 *
 * Convert page protections to protection for mmap/mprotect.
 * When hw_cow is TRUE (MAP_PRIVATE views with readable /proc/self/pagemap),
 * VPROT_WRITECOPY keeps PROT_WRITE so Linux kernel COW handles first writes
 * without SIGSEGV traps or VMA splitting.
 */
static int get_unix_prot_ex( BYTE vprot, BOOL hw_cow )
{
    int prot = 0;
    if ((vprot & VPROT_COMMITTED) && !(vprot & VPROT_GUARD))
    {
        if (vprot & VPROT_READ) prot |= PROT_READ;
        if (vprot & VPROT_WRITE) prot |= PROT_WRITE | PROT_READ;
        if (vprot & VPROT_WRITECOPY)
        {
            prot |= PROT_READ;
            if (hw_cow || !is_cow_signal_ready()) prot |= PROT_WRITE;
        }
        if (vprot & VPROT_EXEC) prot |= PROT_EXEC | PROT_READ;
        if (vprot & VPROT_WRITEWATCH) prot &= ~PROT_WRITE;
    }
    if (!prot) prot = PROT_NONE;
    return prot;
}


/***********************************************************************
 *           get_unix_prot
 *
 * Convert page protections to protection for mmap/mprotect.
 */
static int get_unix_prot( BYTE vprot )
{
    return get_unix_prot_ex( vprot, FALSE );
}


/***********************************************************************
 *           dump_view
 */
static void dump_view( struct file_view *view )
{
    UINT i, count;
    char *addr = view->base;
    BYTE prot = get_page_vprot( addr );

    TRACE( "View: %p - %p %s", addr, addr + view->size - 1, get_prot_str(view->protect) );
    if (view->protect & VPROT_SYSTEM)
        TRACE( " (builtin image)\n" );
    else if (view->protect & VPROT_FREE_PLACEHOLDER)
        TRACE( " (placeholder)\n" );
    else if (view->protect & SEC_IMAGE)
        TRACE( " (image)\n" );
    else if (view->protect & SEC_FILE)
        TRACE( " (file)\n" );
    else if (view->protect & (SEC_RESERVE | SEC_COMMIT))
        TRACE( " (anonymous)\n" );
    else
        TRACE( " (valloc)\n");

    for (count = i = 1; i < view->size >> page_shift; i++, count++)
    {
        BYTE next = get_page_vprot( addr + (count << page_shift) );
        if (next == prot) continue;
        TRACE( "      %p - %p %s\n",
                 addr, addr + (count << page_shift) - 1, get_prot_str(prot) );
        addr += (count << page_shift);
        prot = next;
        count = 0;
    }
    if (count)
        TRACE( "      %p - %p %s\n",
                 addr, addr + (count << page_shift) - 1, get_prot_str(prot) );

    if (TRACE_ON(mem_areas)) dump_mem_areas();
}


/***********************************************************************
 *           VIRTUAL_Dump
 */
#ifdef WINE_VM_DEBUG
static void VIRTUAL_Dump(void)
{
    sigset_t sigset;
    struct file_view *view;

    TRACE( "Dump of all virtual memory views:\n" );
    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    WINE_RB_FOR_EACH_ENTRY( view, &views_tree, struct file_view, entry )
    {
        dump_view( view );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
}
#endif


/***********************************************************************
 *           find_view
 *
 * Find the view containing a given address. virtual_mutex must be held by caller.
 *
 * PARAMS
 *      addr  [I] Address
 *
 * RETURNS
 *	View: Success
 *	NULL: Failure
 */
static struct file_view *find_view( const void *addr, size_t size )
{
    struct wine_rb_entry *ptr = views_tree.root;

    if ((const char *)addr + size < (const char *)addr) return NULL; /* overflow */

    while (ptr)
    {
        struct file_view *view = WINE_RB_ENTRY_VALUE( ptr, struct file_view, entry );

        if (view->base > addr) ptr = ptr->left;
        else if ((const char *)view->base + view->size <= (const char *)addr) ptr = ptr->right;
        else if ((const char *)view->base + view->size < (const char *)addr + size) break;  /* size too large */
        else return view;
    }
    return NULL;
}


/***********************************************************************
 *           is_write_watch_range
 */
static inline BOOL is_write_watch_range( const void *addr, size_t size )
{
    struct file_view *view = find_view( addr, size );
    return view && (view->protect & VPROT_WRITEWATCH);
}


/***********************************************************************
 *           find_view_range
 *
 * Find the first view overlapping at least part of the specified range.
 * virtual_mutex must be held by caller.
 */
static struct file_view *find_view_range( const void *addr, size_t size )
{
    struct wine_rb_entry *ptr = views_tree.root;

    while (ptr)
    {
        struct file_view *view = WINE_RB_ENTRY_VALUE( ptr, struct file_view, entry );

        if ((const char *)view->base >= (const char *)addr + size) ptr = ptr->left;
        else if ((const char *)view->base + view->size <= (const char *)addr) ptr = ptr->right;
        else return view;
    }
    return NULL;
}


/***********************************************************************
 *           find_view_inside_range
 *
 * Find first (resp. last, if top_down) view inside a range.
 * virtual_mutex must be held by caller.
 */
static struct wine_rb_entry *find_view_inside_range( void **base_ptr, void **end_ptr, int top_down )
{
    struct wine_rb_entry *first = NULL, *ptr = views_tree.root;
    void *base = *base_ptr, *end = *end_ptr;

    /* find the first (resp. last) view inside the range */
    while (ptr)
    {
        struct file_view *view = WINE_RB_ENTRY_VALUE( ptr, struct file_view, entry );
        if ((char *)view->base + view->size >= (char *)end)
        {
            end = min( end, view->base );
            ptr = ptr->left;
        }
        else if (view->base <= base)
        {
            base = max( (char *)base, (char *)view->base + view->size );
            ptr = ptr->right;
        }
        else
        {
            first = ptr;
            ptr = top_down ? ptr->right : ptr->left;
        }
    }

    *base_ptr = base;
    *end_ptr = end;
    return first;
}


/***********************************************************************
 *           try_map_free_area
 *
 * Try mmaping some expected free memory region, eventually stepping and
 * retrying inside it, and return where it actually succeeded, or NULL.
 */
static void* try_map_free_area( void *base, void *end, ptrdiff_t step,
                                void *start, size_t size, int unix_prot )
{
    while (start && base <= start && (char*)start + size <= (char*)end)
    {
        if (anon_mmap_tryfixed( start, size, unix_prot, 0 ) != MAP_FAILED) return start;
        TRACE( "Found free area is already mapped, start %p.\n", start );
        if (errno != EEXIST)
        {
            ERR( "mmap() error %s, range %p-%p, unix_prot %#x.\n",
                 strerror(errno), start, (char *)start + size, unix_prot );
            return NULL;
        }
        if ((step > 0 && (char *)end - (char *)start < step) ||
            (step < 0 && (char *)start - (char *)base < -step) ||
            step == 0)
            break;
        start = (char *)start + step;
    }

    return NULL;
}


/***********************************************************************
 *           map_free_area
 *
 * Find a free area between views inside the specified range and map it.
 * virtual_mutex must be held by caller.
 */
static void *map_free_area( void *base, void *end, size_t size, int top_down, int unix_prot, size_t align_mask )
{
    struct wine_rb_entry *first = find_view_inside_range( &base, &end, top_down );
    ptrdiff_t step = top_down ? -(align_mask + 1) : (align_mask + 1);
    void *start;

    if (top_down)
    {
        start = ROUND_ADDR( (char *)end - size, align_mask );
        if (start >= end || start < base) return NULL;

        while (first)
        {
            struct file_view *view = WINE_RB_ENTRY_VALUE( first, struct file_view, entry );
            if ((start = try_map_free_area( max( (char *)base, (char *)view->base + view->size ),
                                            (char *)start + size, step, start, size, unix_prot )))
                return start;
            start = ROUND_ADDR( (char *)view->base - size, align_mask );
            /* stop if remaining space is not large enough */
            if (!start || start >= end || start < base) return NULL;
            first = rb_prev( first );
        }
    }
    else
    {
        start = ROUND_ADDR( (char *)base + align_mask, align_mask );
        if (!start || start >= end || (char *)end - (char *)start < size) return NULL;

        while (first)
        {
            struct file_view *view = WINE_RB_ENTRY_VALUE( first, struct file_view, entry );
            if ((start = try_map_free_area( start, min( end, view->base ), step, start, size, unix_prot )))
                return start;
            start = ROUND_ADDR( (char *)view->base + view->size + align_mask, align_mask );
            /* stop if remaining space is not large enough */
            if (!start || start >= end || (char *)end - (char *)start < size) return NULL;
            first = rb_next( first );
        }
    }
    return try_map_free_area( base, end, step, start, size, unix_prot );
}


/***********************************************************************
 *           alloc_free_area
 *
 * Alloc memory from a free area inside the specified range.
 * virtual_mutex must be held by caller.
 */
static void *alloc_free_area( void *limit_low, void *limit_high, size_t size, int top_down,
                              int unix_prot, size_t align_mask )
{
    void *start, *end, *ptr = NULL;
    unsigned int area;

    limit_low = (void *)ROUND_SIZE( 0, limit_low, align_mask );
    limit_high = ROUND_ADDR( limit_high, host_page_mask );

    if (top_down)
    {
        end = limit_high;
        for (area = find_mem_area( end ); end > limit_low; end = mem_area_end( --area ))
        {
            if (mem_area_state( area ) != AREA_FREE) continue;
            start = ROUND_ADDR( (char *)mem_area_base( area ) + align_mask, align_mask );
            if (start >= end || (char *)end - (char *)start < size) continue;
            if ((ptr = map_free_area( start, end, size, top_down, unix_prot, align_mask ))) return ptr;
        }
    }
    else
    {
        start = limit_low;
        for (area = find_mem_area( start ); start < limit_high; start = mem_area_base( ++area ))
        {
            if (mem_area_state( area ) != AREA_FREE) continue;
            start = ROUND_ADDR( (char *)start + align_mask, align_mask );
            end = min( limit_high, mem_area_end( area ));
            if (start >= end || (char *)end - (char *)start < size) continue;
            if ((ptr = map_free_area( start, end, size, top_down, unix_prot, align_mask ))) return ptr;
        }
    }
    return NULL;
}

#ifndef _WIN64

/***********************************************************************
 *           free_reserved_memory
 *
 * Free reserved areas within a given range.
 */
static void free_reserved_memory( void *start, void *end )
{
    unsigned int area;

    assert( !((UINT_PTR)start & granularity_mask) );
    assert( !((UINT_PTR)end & granularity_mask) );

    for (area = find_mem_area( start ); start < end; start = mem_area_base( ++area ))
    {
        if (mem_area_state( area ) == AREA_RESERVED)
        {
            size_t size = (char *)min( end, mem_area_end( area )) - (char *)start;
            munmap( start, size );
            set_mem_area_state( start, size, AREA_FREE );
            area = find_mem_area( start );  /* area offsets have changed */
        }
    }
}


/***********************************************************************
 *           virtual_release_address_space
 *
 * Release some address space once we have loaded and initialized the app.
 */
static void virtual_release_address_space(void)
{
    low_range.end = (void *)0x20000000;
    free_reserved_memory( low_range.end, high_range.start );
}

#endif  /* _WIN64 */


/***********************************************************************
 *           unmap_area
 *
 * Unmap an area, or simply replace it by an empty mapping if it is
 * in a reserved area. virtual_mutex must be held by caller.
 */
static void unmap_area( void *start, size_t size )
{
    unsigned int area;
    void *end;

    assert( !((UINT_PTR)start & host_page_mask) );
    size = ROUND_SIZE( 0, size, host_page_mask );
    end = (char *)start + size;

    for (area = find_mem_area( start ); start < end; start = mem_area_base( ++area ))
    {
        size_t size = (char *)min( end, mem_area_end( area )) - (char *)start;

        if (mem_area_state( area ) == AREA_FREE) munmap( start, size );
        else anon_mmap_fixed( start, size, PROT_NONE, MAP_NORESERVE );
    }
}


/***********************************************************************
 *           alloc_view
 *
 * Allocate a new view. virtual_mutex must be held by caller.
 */
static struct file_view *alloc_view(void)
{
    if (next_free_view)
    {
        struct file_view *ret = next_free_view;
        next_free_view = *(struct file_view **)ret;
        return ret;
    }
    if (view_block_start == view_block_end)
    {
        void *ptr = anon_mmap_alloc( view_block_size, PROT_READ | PROT_WRITE );
        if (ptr == MAP_FAILED) return NULL;
        view_block_start = ptr;
        view_block_end = view_block_start + view_block_size / sizeof(*view_block_start);
    }
    return view_block_start++;
}


/***********************************************************************
 *           free_view
 *
 * Free memory for view structure. virtual_mutex must be held by caller.
 */
static void free_view( struct file_view *view )
{
    *(struct file_view **)view = next_free_view;
    next_free_view = view;
}


/***********************************************************************
 *           unregister_view
 *
 * Remove view from the tree and update mem areas. virtual_mutex must be held by caller.
 */
static void unregister_view( struct file_view *view )
{
    mem_area_remove_view( view );
    wine_rb_remove( &views_tree, &view->entry );
}


static void free_view_bitmaps( struct file_view *view )
{
    free( view->ww_latched );
    free( view->locked );
    view->ww_latched = NULL;
    view->locked = NULL;
}

static inline size_t ww_bitmap_bytes( size_t view_size )
{
    return ((view_size >> page_shift) + 7) >> 3;
}

static inline size_t lock_bitmap_bytes( size_t view_size )
{
    return (((view_size >> page_shift) * 2) + 7) >> 3;
}

static inline BOOL ww_test_bit( const struct file_view *view, size_t page_idx )
{
    return view->ww_latched && (view->ww_latched[page_idx >> 3] & (1u << (page_idx & 7)));
}

static inline void ww_set_bit( struct file_view *view, size_t page_idx )
{
    if (!view->ww_latched) view->ww_latched = calloc( ww_bitmap_bytes( view->size ), 1 );
    if (view->ww_latched) view->ww_latched[page_idx >> 3] |= 1u << (page_idx & 7);
}

static inline void ww_clear_bit( struct file_view *view, size_t page_idx )
{
    if (view->ww_latched) view->ww_latched[page_idx >> 3] &= ~(1u << (page_idx & 7));
}

static inline unsigned int lock_get_bits( const struct file_view *view, size_t page_idx )
{
    if (!view->locked) return 0;
    return (view->locked[page_idx >> 2] >> ((page_idx & 3) * 2)) & 3;
}

static inline void lock_set_bits( struct file_view *view, size_t page_idx, unsigned int mask )
{
    if (!view->locked) view->locked = calloc( lock_bitmap_bytes( view->size ), 1 );
    if (view->locked) view->locked[page_idx >> 2] |= (mask & 3) << ((page_idx & 3) * 2);
}

static inline void lock_clear_bits( struct file_view *view, size_t page_idx, unsigned int mask )
{
    if (view->locked) view->locked[page_idx >> 2] &= ~((mask & 3) << ((page_idx & 3) * 2));
}

static void latch_write_watches( struct file_view *view, void *base, size_t size )
{
    char *addr = ROUND_ADDR( base, page_mask );
    char *end = addr + ROUND_SIZE( base, size, page_mask );

    if (!(view->protect & VPROT_WRITEWATCH)) return;

    if (use_kernel_writewatch)
    {
#ifdef USE_UFFD_WRITEWATCH
        struct pm_scan_arg arg = { 0 };
        struct page_region rgns[256];
        char *scan_addr = ROUND_ADDR( addr, host_page_mask );
        size_t scan_end = (size_t)ROUND_ADDR( end + host_page_mask, host_page_mask );
        int rgn_count, i;

        arg.size = sizeof(arg);
        arg.vec = (ULONG_PTR)rgns;
        arg.vec_len = ARRAY_SIZE(rgns);
        arg.category_mask = PAGE_IS_WRITTEN;
        arg.return_mask = PAGE_IS_WRITTEN;

        while ((size_t)scan_addr < scan_end)
        {
            arg.start = (UINT_PTR)scan_addr;
            arg.end = scan_end;
            arg.max_pages = 0;
            rgn_count = ioctl( pagemap_fd, PAGEMAP_SCAN, &arg );
            if (rgn_count <= 0) break;
            for (i = 0; i < rgn_count; ++i)
            {
                size_t c = max( (size_t)rgns[i].start, (size_t)addr );
                size_t r_end = min( (size_t)rgns[i].end, (size_t)end );
                while (c < r_end)
                {
                    size_t idx = (c - (size_t)view->base) >> page_shift;
                    if (idx < (view->size >> page_shift)) ww_set_bit( view, idx );
                    c += page_size;
                }
            }
            if (rgn_count < (int)arg.vec_len) break;
            if ((size_t)arg.walk_end <= (size_t)scan_addr) break;
            scan_addr = (char *)(ULONG_PTR)arg.walk_end;
        }
#endif
    }
    else
    {
        while (addr < end)
        {
            BYTE vp = get_page_vprot( addr );
            if ((vp & VPROT_COMMITTED) && !(vp & VPROT_WRITEWATCH))
                ww_set_bit( view, ((char *)addr - (char *)view->base) >> page_shift );
            addr += page_size;
        }
    }
}

static void awe_clear_mapped_range( const void *base, size_t size );

/***********************************************************************
 *           delete_view
 *
 * Deletes a view. virtual_mutex must be held by caller.
 */
static void delete_view( struct file_view *view ) /* [in] View */
{
    if (view->protect & VPROT_PHYSICAL) awe_clear_mapped_range( view->base, view->size );
    if (!(view->protect & VPROT_SYSTEM)) unmap_area( view->base, view->size );
    reset_page_vprot( view->base, view->size );
    if (view->protect & VPROT_ARM64EC) clear_arm64ec_range( view->base, view->size );
    free_view_bitmaps( view );
    unregister_view( view );
    free_view( view );
}


/***********************************************************************
 *           register_view
 *
 * Add view to the tree and update mem areas. virtual_mutex must be held by caller.
 */
static void register_view( struct file_view *view )
{
    wine_rb_put( &views_tree, view->base, &view->entry );
    mem_area_add_view( view );
}


/***********************************************************************
 *           create_view
 *
 * Create a view. virtual_mutex must be held by caller.
 */
static NTSTATUS create_view( struct file_view **view_ret, void *base, size_t size, unsigned int vprot )
{
    struct file_view *view;

    assert( !((UINT_PTR)base & host_page_mask) );
    assert( !(size & page_mask) );

    /* Check for overlapping views. This can happen if the previous view
     * was a system view that got unmapped behind our back. In that case
     * we recover by simply deleting it. */

    while ((view = find_view_range( base, size )))
    {
        TRACE( "overlapping view %p-%p for %p-%p\n",
               view->base, (char *)view->base + view->size, base, (char *)base + size );
        assert( view->protect & VPROT_SYSTEM );
        delete_view( view );
    }

    if (!(view = alloc_view()))
    {
        FIXME( "out of memory for %p-%p\n", base, (char *)base + size );
        return STATUS_NO_MEMORY;
    }

    view->base           = base;
    view->size           = size;
    view->protect        = vprot;
    view->has_cow_broken = FALSE;
    view->ww_latched     = NULL;
    view->locked         = NULL;
    if (use_kernel_writewatch) vprot &= ~VPROT_WRITEWATCH;

    if (vprot & VPROT_COMMITTED)
    {
        if (!alloc_pages_vprot( base, size ))
        {
            free_view( view );
            return STATUS_NO_MEMORY;
        }
        set_page_vprot( base, size, vprot );
    }

    register_view( view );
    kernel_writewatch_register_range( view, view->base, view->size );

    *view_ret = view;
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           get_win32_prot
 *
 * Convert page protections to Win32 flags.
 */
static DWORD get_win32_prot( BYTE vprot, unsigned int map_prot )
{
    DWORD ret = VIRTUAL_Win32Flags[vprot & 0x0f];
    if (vprot & VPROT_GUARD) ret |= PAGE_GUARD;
    if (map_prot & SEC_NOCACHE) ret |= PAGE_NOCACHE;
    return ret;
}


static NTSTATUS validate_win32_prot( DWORD protect, BOOL allow_targets, BOOL allow_enclave_no_change,
                                     BOOL allow_revert_to_file, unsigned int *vprot, BOOL image )
{
    DWORD base = protect & 0xff;
    DWORD mod = protect & 0x700;
    DWORD upper = protect & ~0x7ffu;

    if (allow_enclave_no_change) upper &= ~PAGE_ENCLAVE_NO_CHANGE;
    if (allow_targets) upper &= ~PAGE_TARGETS_INVALID;
    if (allow_revert_to_file) upper &= ~PAGE_REVERT_TO_FILE_MAP;
    if (upper) return STATUS_INVALID_PAGE_PROTECTION;

    switch (base)
    {
    case PAGE_NOACCESS:
        if (mod) return STATUS_INVALID_PAGE_PROTECTION;
        *vprot = 0;
        break;
    case PAGE_READONLY:
        *vprot = VPROT_READ;
        break;
    case PAGE_READWRITE:
        if (image)
            *vprot = VPROT_READ | VPROT_WRITECOPY;
        else
            *vprot = VPROT_READ | VPROT_WRITE;
        break;
    case PAGE_WRITECOPY:
        *vprot = VPROT_READ | VPROT_WRITECOPY;
        break;
    case PAGE_EXECUTE:
        *vprot = VPROT_EXEC;
        break;
    case PAGE_EXECUTE_READ:
        *vprot = VPROT_EXEC | VPROT_READ;
        break;
    case PAGE_EXECUTE_READWRITE:
        if (image)
            *vprot = VPROT_EXEC | VPROT_READ | VPROT_WRITECOPY;
        else
            *vprot = VPROT_EXEC | VPROT_READ | VPROT_WRITE;
        break;
    case PAGE_EXECUTE_WRITECOPY:
        *vprot = VPROT_EXEC | VPROT_READ | VPROT_WRITECOPY;
        break;
    default:
        return STATUS_INVALID_PAGE_PROTECTION;
    }

    /* Modifier mutual exclusion: PAGE_GUARD (0x100), PAGE_NOCACHE (0x200), PAGE_WRITECOMBINE (0x400) */
    if (mod & (mod - 1)) return STATUS_INVALID_PAGE_PROTECTION;
    if (mod == PAGE_WRITECOMBINE && (base & 0xf0)) return STATUS_INVALID_PAGE_PROTECTION;
    if (mod == PAGE_GUARD) *vprot |= VPROT_GUARD;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *           get_vprot_flags
 *
 * Build page protections from Win32 flags.
 */
static NTSTATUS get_vprot_flags( DWORD protect, unsigned int *vprot, BOOL image )
{
    NTSTATUS status = validate_win32_prot( protect, TRUE, FALSE, FALSE, vprot, image );
    if (status) return status;
    if ((protect & PAGE_TARGETS_INVALID) && !(protect & 0xf0))
        return STATUS_INVALID_PAGE_PROTECTION;
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           mprotect_exec
 *
 * Wrapper for mprotect, adds PROT_EXEC if forced by force_exec_prot
 */
static inline int mprotect_exec( void *base, size_t size, int unix_prot )
{
    if (write_exec_disallowed && (unix_prot & PROT_WRITE))
        return mprotect( base, size, unix_prot & ~PROT_EXEC );

    if (needs_force_exec( base ) && (unix_prot & PROT_READ) && !(unix_prot & PROT_EXEC))
    {
        TRACE( "forcing exec permission on %p-%p\n", base, (char *)base + size - 1 );
        if (!mprotect( base, size, unix_prot | PROT_EXEC )) return 0;
        /* exec + write may legitimately fail, in that case fall back to write only */
        if (!(unix_prot & PROT_WRITE)) return -1;
    }

    return mprotect( base, size, unix_prot );
}


/***********************************************************************
 *           mprotect_range_view
 *
 * Call mprotect on a page range, applying the protections from the per-page byte.
 */
static int mprotect_range_view( const struct file_view *view, void *base, size_t size, BYTE set, BYTE clear )
{
    size_t i, count;
    char *addr = ROUND_ADDR( base, host_page_mask );
    int prot, next;
    BYTE vprot;
    BOOL hw_cow = view_uses_hw_cow( view );

    size = ROUND_SIZE( base, size, host_page_mask );

    vprot = get_host_page_vprot( addr );
    prot = get_unix_prot_ex( (vprot & ~clear) | set, hw_cow );
    for (count = i = 1; i < size / host_page_size; i++, count++)
    {
        vprot = get_host_page_vprot( addr + count * host_page_size );
        next = get_unix_prot_ex( (vprot & ~clear) | set, hw_cow );
        if (next == prot) continue;
        if (mprotect_exec( addr, count * host_page_size, prot )) return -1;
        addr += count * host_page_size;
        prot = next;
        count = 0;
    }
    return mprotect_exec( addr, count * host_page_size, prot );
}


/***********************************************************************
 *           mprotect_range
 *
 * Call mprotect on a page range, applying the protections from the per-page byte.
 */
static int mprotect_range( void *base, size_t size, BYTE set, BYTE clear )
{
    return mprotect_range_view( find_view( base, 0 ), base, size, set, clear );
}


/***********************************************************************
 *           sync_cow_pagemap_range
 *
 * Lazily inspect /proc/self/pagemap for VPROT_WRITECOPY pages in a hardware-COW
 * MAP_PRIVATE view and transition any kernel-broken COW pages to VPROT_WRITE | VPROT_COW_BROKEN.
 * virtual_mutex must be held by caller.
 */
static void sync_cow_pagemap_range( struct file_view *view, void *base, size_t size )
{
    int fd;
    char *p, *end;

    if (!view_uses_hw_cow( view ) || is_view_valloc( view )) return;
    if ((fd = get_pagemap_fd()) < 0) return;

    p = ROUND_ADDR( base, host_page_mask );
    end = p + ROUND_SIZE( base, size, host_page_mask );

    while (p < end)
    {
        BYTE vp = get_host_page_vprot( p );
        if (!(vp & VPROT_WRITECOPY) || (vp & VPROT_COW_BROKEN))
        {
            p += host_page_size;
            continue;
        }
        {
            UINT64 pm_buf[256];
            size_t count = 1, i;
            size_t max_count = min( (size_t)ARRAY_SIZE(pm_buf), (size_t)(end - p) / host_page_size );
            ssize_t ret;

            while (count < max_count)
            {
                BYTE nvp = get_host_page_vprot( p + count * host_page_size );
                if (!(nvp & VPROT_WRITECOPY) || (nvp & VPROT_COW_BROKEN)) break;
                count++;
            }

            ret = pread( fd, pm_buf, count * sizeof(UINT64),
                         ((UINT_PTR)p / host_page_size) * sizeof(UINT64) );
            if (ret <= 0) break;
            count = (size_t)ret / sizeof(UINT64);
            for (i = 0; i < count; i++)
            {
                if (is_pagemap_cow_broken( pm_buf[i] ))
                {
                    char *page = p + i * host_page_size;
                    BYTE cur = get_host_page_vprot( page );
                    BYTE nv = (cur & ~VPROT_WRITECOPY) | VPROT_WRITE | VPROT_COW_BROKEN;
                    set_page_vprot( page, host_page_size, nv );
                    view->has_cow_broken = TRUE;
                }
            }
            p += count * host_page_size;
        }
    }
}


static BOOL break_cow_page( struct file_view *view, char *page )
{
    BYTE vprot = get_host_page_vprot( page );
    BYTE new_vprot;

    if (!(vprot & VPROT_WRITECOPY)) return TRUE;

    new_vprot = (vprot & ~VPROT_WRITECOPY) | VPROT_WRITE | VPROT_COW_BROKEN;

    if (view && (view->protect & VPROT_MAP_SHARED))
    {
        int target_prot = get_unix_prot( new_vprot );
#ifdef MREMAP_FIXED
        void *tmp = mmap( NULL, host_page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0 );
        if (tmp == MAP_FAILED) return FALSE;
        memcpy( tmp, page, host_page_size );
        if (mprotect_exec( tmp, host_page_size, target_prot ))
        {
            munmap( tmp, host_page_size );
            return FALSE;
        }
        if (mremap( tmp, host_page_size, host_page_size, MREMAP_MAYMOVE | MREMAP_FIXED, page ) == MAP_FAILED)
        {
            munmap( tmp, host_page_size );
            return FALSE;
        }
#else
        char tmp_buf[0x10000];
        if (host_page_size > sizeof(tmp_buf)) return FALSE;
        memcpy( tmp_buf, page, host_page_size );
        if (mmap( page, host_page_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0 ) == MAP_FAILED)
            return FALSE;
        memcpy( page, tmp_buf, host_page_size );
#endif
    }

    if (view) view->has_cow_broken = TRUE;
    set_page_vprot( page, host_page_size, new_vprot );
    mprotect_range_view( view, page, host_page_size, 0, 0 );
    return TRUE;
}


/***********************************************************************
 *           virtual_break_cow_range
 *
 * Break copy-on-write (and clear software write-watch) on committed
 * writable pages in [addr, addr + size) so cross-process writes via
 * process_vm_writev succeed and preserve Windows COW semantics.
 */
NTSTATUS virtual_break_cow_range( void *addr, SIZE_T size )
{
    char *base;
    size_t len, off;
    sigset_t sigset;
    NTSTATUS status = STATUS_SUCCESS;

    if (!size || ((UINT_PTR)addr + size - 1 < (UINT_PTR)addr) ||
        is_beyond_limit( addr, size, address_space_limit ))
        return STATUS_INVALID_PARAMETER;

    base = ROUND_ADDR( addr, host_page_mask );
    len = ROUND_SIZE( addr, size, host_page_mask );

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    for (off = 0; off < len; off += host_page_size)
    {
        char *page = base + off;
        struct file_view *view = find_view( page, 0 );
        BYTE vprot;

        if (!view || (view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_USER_SHARED_DATA)))
            continue;
        vprot = get_host_page_vprot( page );
        if (!(vprot & VPROT_COMMITTED) || (vprot & VPROT_GUARD) ||
            !(vprot & (VPROT_WRITE | VPROT_WRITECOPY)))
            continue;
        if (vprot & VPROT_WRITECOPY)
        {
            if (!break_cow_page( view, page ))
            {
                status = STATUS_NO_MEMORY;
                break;
            }
            vprot = get_host_page_vprot( page );
        }
        if ((vprot & VPROT_WRITEWATCH) && !(enable_write_exceptions && is_vprot_exec_write( vprot )))
        {
            set_page_vprot_bits( page, host_page_size, 0, VPROT_WRITEWATCH );
            mprotect_range_view( view, page, host_page_size, 0, 0 );
        }
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


/***********************************************************************
 *           set_vprot
 *
 * Change the protection of a range of pages.
 */
static BOOL set_vprot( struct file_view *view, void *base, size_t size, BYTE vprot )
{
    if (!use_kernel_writewatch && view->protect & VPROT_WRITEWATCH)
    {
        set_page_vprot_default( base, size, vprot | VPROT_WRITEWATCH );
        /* each page may need different protections depending on write watch flag */
        set_page_vprot_bits( base, size, vprot & ~VPROT_WRITEWATCH, ~vprot & ~VPROT_WRITEWATCH );
    }
    else
    {
        if (enable_write_exceptions && is_vprot_exec_write( vprot )) vprot |= VPROT_WRITEWATCH;
        else if (use_kernel_writewatch && view->protect & VPROT_WRITEWATCH) vprot &= ~VPROT_WRITEWATCH;

        if (!is_view_valloc( view ) && view->has_cow_broken)
        {
            char *p = ROUND_ADDR( base, page_mask );
            char *end = p + ROUND_SIZE( base, size, page_mask );
            while (p < end)
            {
                BYTE old = get_page_vprot( p );
                BYTE nv = vprot | (old & VPROT_COW_BROKEN);
                if ((nv & VPROT_COW_BROKEN) && (nv & VPROT_WRITECOPY))
                    nv = (nv & ~VPROT_WRITECOPY) | VPROT_WRITE;
                set_page_vprot( p, page_size, nv );
                p += page_size;
            }
        }
        else
            set_page_vprot( base, size, vprot );
    }
    return !mprotect_range_view( view, base, size, 0, 0 );
}


/***********************************************************************
 *           set_protection_ex
 *
 * Set page protections on a range of pages
 */
static NTSTATUS set_protection_ex( struct file_view *view, void *base, SIZE_T size,
                                   ULONG protect, BOOL is_protect )
{
    unsigned int vprot;
    NTSTATUS status;

    if (is_protect)
    {
        status = validate_win32_prot( protect, TRUE, TRUE, TRUE, &vprot, (view->protect & SEC_IMAGE) != 0 );
        if (status) return status;
        if ((protect & PAGE_TARGETS_INVALID) && !(protect & 0xf0))
            return STATUS_INVALID_PARAMETER_4;
    }
    else
    {
        if ((status = get_vprot_flags( protect, &vprot, (view->protect & SEC_IMAGE) != 0 ))) return status;
    }

    if (is_view_valloc( view ))
    {
        if (protect & PAGE_REVERT_TO_FILE_MAP) return STATUS_INVALID_PARAMETER_4;
        if (vprot & VPROT_WRITECOPY)
            return is_protect ? STATUS_INVALID_PARAMETER_4 : STATUS_INVALID_PAGE_PROTECTION;
    }
    else
    {
        BYTE access = vprot & (VPROT_READ | VPROT_WRITE | VPROT_EXEC);
        if (is_protect && (protect & (PAGE_NOCACHE | PAGE_WRITECOMBINE)))
            return STATUS_INVALID_PARAMETER_4;
        if (is_protect && (view->protect & SEC_NO_CHANGE))
            return STATUS_SECTION_PROTECTION;
        if ((view->protect & VPROT_NO_EXECUTE) && (vprot & VPROT_EXEC))
            return STATUS_SECTION_PROTECTION;
        if ((view->protect & access) != access)
            return is_protect ? STATUS_SECTION_PROTECTION : STATUS_INVALID_PAGE_PROTECTION;
    }

    if (!alloc_pages_vprot( base, size )) return STATUS_NO_MEMORY;
    if (is_protect && (view->protect & VPROT_WRITEWATCH))
        latch_write_watches( view, base, size );
    if (is_protect && (vprot & VPROT_WRITECOPY) && view_uses_hw_cow( view ) && !is_view_valloc( view ))
    {
        int fd = get_pagemap_fd();
        if (fd >= 0)
        {
            char *p = ROUND_ADDR( base, host_page_mask );
            char *end = p + ROUND_SIZE( base, size, host_page_mask );
            while (p < end)
            {
                BYTE cur = get_host_page_vprot( p );
                if (!(cur & (VPROT_WRITECOPY | VPROT_COW_BROKEN)))
                {
                    UINT64 entry = 0;
                    if (pread( fd, &entry, sizeof(entry), ((UINT_PTR)p / host_page_size) * sizeof(entry) ) == sizeof(entry) &&
                        is_pagemap_cow_broken( entry ))
                    {
                        sync_cow_pagemap_range( view, view->base, view->size );
                        view->protect |= VPROT_SOFT_COW;
                        mprotect_range_view( view, view->base, view->size, 0, 0 );
                        break;
                    }
                }
                p += host_page_size;
            }
        }
    }
    if (!set_vprot( view, base, size, vprot | VPROT_COMMITTED )) return STATUS_ACCESS_DENIED;
    return STATUS_SUCCESS;
}

static NTSTATUS set_protection( struct file_view *view, void *base, SIZE_T size, ULONG protect )
{
    return set_protection_ex( view, base, size, protect, FALSE );
}


/***********************************************************************
 *           commit_arm64ec_map
 *
 * Make sure that the pages corresponding to the address range of the view
 * are committed in the ARM64EC code map.
 */
static void commit_arm64ec_map( struct file_view *view )
{
    size_t start = ((size_t)view->base >> page_shift) / 8;
    size_t end = (((size_t)view->base + view->size) >> page_shift) / 8;
    size_t size = ROUND_SIZE( start, end + 1 - start, page_mask );
    void *base = ROUND_ADDR( (char *)arm64ec_view->base + start, page_mask );

    view->protect |= VPROT_ARM64EC;
    set_vprot( arm64ec_view, base, size, VPROT_READ | VPROT_WRITE | VPROT_COMMITTED );
}


/***********************************************************************
 *           update_write_watches
 */
static void update_write_watches( void *base, size_t size, size_t accessed_size )
{
    TRACE( "updating watch %p-%p-%p\n", base, (char *)base + accessed_size, (char *)base + size );
    /* clear write watch flag on accessed pages */
    set_page_vprot_bits( base, accessed_size, 0, VPROT_WRITEWATCH );
    /* restore page protections on the entire range */
    mprotect_range( base, size, 0, 0 );
}


/***********************************************************************
 *           reset_write_watches
 *
 * Reset write watches in a memory range.
 */
static void reset_write_watches( void *base, SIZE_T size )
{
    if (use_kernel_writewatch)
    {
        kernel_writewatch_reset( base, size );
        if (!enable_write_exceptions) return;
        if (!set_page_vprot_exec_write_protect( base, size )) return;
    }
    else set_page_vprot_bits( base, size, VPROT_WRITEWATCH, 0 );

    mprotect_range( base, size, 0, 0 );
}


/***********************************************************************
 *           map_anon_area
 *
 * Try to map some space with an anon mmap.
 * virtual_mutex must be held by caller.
 */
static void *map_anon_area( size_t size, int unix_prot, size_t align_mask )
{
    size_t total_size = size + align_mask + 1;
    void *ptr = anon_mmap_alloc( total_size, unix_prot );

    if (ptr == MAP_FAILED)
    {
        ERR( "anon mmap error %s, size %p, unix_prot %#x\n", strerror(errno), (void *)size, unix_prot );
        return ptr;
    }
    if ((ULONG_PTR)ptr & align_mask)
    {
        size_t extra = align_mask + 1 - ((ULONG_PTR)ptr & align_mask);
        munmap( ptr, extra );
        ptr = (char *)ptr + extra;
        total_size -= extra;
    }
    if (total_size > size) munmap( (char *)ptr + size, total_size - size );
    return ptr;
}


/***********************************************************************
 *           map_reserved_area
 *
 * Try to map some space inside a reserved area.
 * virtual_mutex must be held by caller.
 */
static void *map_reserved_area( void *limit_low, void *limit_high, size_t size, int top_down,
                                int unix_prot, size_t align_mask )
{
    void *start, *end, *ptr = NULL;
    unsigned int area;

    limit_low = (void *)ROUND_SIZE( 0, limit_low, align_mask );
    limit_high = ROUND_ADDR( limit_high, host_page_mask );

    if (top_down)
    {
        end = limit_high;
        for (area = find_mem_area( end ); end > limit_low; end = mem_area_end( --area ))
        {
            if (mem_area_state( area ) != AREA_RESERVED) continue;
            start = ROUND_ADDR( (char *)mem_area_base( area ) + align_mask, align_mask );
            if (start >= end || (char *)end - (char *)start < size) continue;
            ptr = ROUND_ADDR( (char *)end - size, align_mask );
            break;
        }
    }
    else
    {
        start = limit_low;
        for (area = find_mem_area( start ); start < limit_high; start = mem_area_base( ++area ))
        {
            if (mem_area_state( area ) != AREA_RESERVED) continue;
            start = ROUND_ADDR( (char *)start + align_mask, align_mask );
            end = min( limit_high, mem_area_end( area ));
            if (start >= end || (char *)end - (char *)start < size) continue;
            ptr = start;
            break;
        }
    }
    if (ptr && anon_mmap_fixed( ptr, size, unix_prot, 0 ) != ptr) ptr = NULL;
    return ptr;
}

/***********************************************************************
 *           alloc_reserved_area
 *
 * Allocate memory from a reserved area.
 * virtual_mutex must be held by caller.
 */
static void *alloc_reserved_area( void *limit_low, void *limit_high, size_t size, int top_down,
                                  int unix_prot, size_t align_mask )
{
#ifdef _WIN64
    const size_t reserve_size = limit_4g;
    void *ret;
    unsigned int area;

    if (size >= reserve_size) return NULL;

    if (top_down) for (;;)
    {
        static void *hint = (void *)~0ul;
        void *low = max( limit_low, high_range.start );
        void *high = min( limit_high, high_range.end );

        if (high <= low_range.end) break;
        if (high <= limit_low) break;

        if ((ret = map_reserved_area( low, min( high, hint ), size, top_down, unix_prot, align_mask )))
            return ret;
        if (high_range.end > hint &&
            (ret = map_reserved_area( low, high, size, top_down, unix_prot, align_mask )))
            return ret;

        if (limit_high < high_range.start) return NULL;
        if (limit_low >= high_range.start) return NULL;
        if ((UINT_PTR)high_range.start <= (UINT_PTR)host_addr_space_limit / 2) return NULL;

        TRACE( "reserving %p-%p\n", (char *)high_range.start - reserve_size, high_range.start );
        reserve_area( (char *)high_range.start - reserve_size, high_range.start );
        area = find_mem_area( high_range.start );
        hint = mem_area_end( area );
        high_range.start = (char *)high_range.start - reserve_size;
    }
    else for (;;)
    {
        static void *hint;
        void *low = max( limit_low, low_range.start );
        void *high = min( limit_high, low_range.end );

        if (low >= high_range.start) break;
        if (low >= limit_high) break;

        if ((ret = map_reserved_area( max( low, hint), high, size, top_down, unix_prot, align_mask )))
            return ret;
        if (low_range.start < hint &&
            (ret = map_reserved_area( low, high, size, top_down, unix_prot, align_mask )))
            return ret;

        if (limit_low > low_range.end) return NULL;
        if (limit_high <= low_range.end) return NULL;
        if ((UINT_PTR)low_range.end >= (UINT_PTR)host_addr_space_limit / 2) return NULL;

        TRACE( "reserving %p-%p\n", low_range.end, (char *)low_range.end + reserve_size );
        reserve_area( low_range.end, (char *)low_range.end + reserve_size );
        area = find_mem_area( low_range.end );
        hint = mem_area_base( area );
        low_range.end = (char *)low_range.end + reserve_size;
    }
#else
    if (top_down)
    {
        if (limit_high == user_space_limit) limit_high = high_range.end;
    }
    else
    {
        if (limit_low == address_space_start) limit_low = low_range.start;
    }
#endif
    return map_reserved_area( limit_low, limit_high, size, top_down, unix_prot, align_mask );
}


/***********************************************************************
 *           map_fixed_area
 *
 * Map a memory area at a fixed address.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS map_fixed_area( void *base, size_t size, int unix_prot )
{
    unsigned int area, start_area;
    NTSTATUS status;
    char *start, *end = (char *)base + ROUND_SIZE( 0, size, host_page_mask );

    if ((UINT_PTR)base & host_page_mask) return STATUS_CONFLICTING_ADDRESSES;

    start_area = find_mem_area( base );
    for (start = base, area = start_area; start < end; start = mem_area_base( ++area ))
        if (mem_area_state( area ) == AREA_BLOCKED) return STATUS_CONFLICTING_ADDRESSES;

    for (area = start_area; (char *)mem_area_base(area) < end; area++)
    {
        if (mem_area_state( area ) != AREA_ALLOCATED) continue;
        /* if any part of the range is allocated, we need a (slower) explicit check for views */
        if (find_view_range( base, size )) return STATUS_CONFLICTING_ADDRESSES;
        break;
    }

    for (start = base, area = start_area; start < end; start = mem_area_base( ++area ))
    {
        size_t size = min( end, (char *)mem_area_end( area )) - start;

        if ((mem_area_state( area ) != AREA_FREE ?
             anon_mmap_fixed( start, size, unix_prot, 0 ) :
             anon_mmap_tryfixed( start, size, unix_prot, 0 )) == MAP_FAILED)
            goto failed;
    }
    return STATUS_SUCCESS;

failed:
    if (errno == ENOMEM)
    {
        ERR( "out of memory for %p-%p\n", base, (char *)base + size );
        status = STATUS_NO_MEMORY;
    }
    else if (errno == EEXIST) status = STATUS_CONFLICTING_ADDRESSES;
    else
    {
        ERR( "mmap error %s for %p-%p, unix_prot %#x\n",
             strerror(errno), base, (char *)base + size, unix_prot );
        status = STATUS_INVALID_PARAMETER;
    }
    unmap_area( base, start - (char *)base );
    return status;
}

/***********************************************************************
 *           map_view
 *
 * Create a view and mmap the corresponding memory area.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS map_view( struct file_view **view_ret, void *base, size_t size,
                          unsigned int alloc_type, unsigned int vprot,
                          ULONG_PTR limit_low, ULONG_PTR limit_high, size_t align_mask )
{
    int top_down = alloc_type & MEM_TOP_DOWN;
    void *ptr;
    BOOL hw_cow = !(vprot & (VPROT_MAP_SHARED | VPROT_SOFT_COW)) && get_pagemap_fd() >= 0;
    int unix_prot = get_unix_prot_ex( vprot, hw_cow );
    NTSTATUS status;

    if (!align_mask) align_mask = granularity_mask;
    assert( align_mask >= granularity_mask );

    if (alloc_type & MEM_REPLACE_PLACEHOLDER)
    {
        struct file_view *view;

        if (!(view = find_view( base, 0 ))) return STATUS_INVALID_PARAMETER;
        if (view->base != base || view->size != size) return STATUS_CONFLICTING_ADDRESSES;
        if (!(view->protect & VPROT_FREE_PLACEHOLDER)) return STATUS_INVALID_PARAMETER;

        TRACE( "found view %p, size %p, protect %#x.\n", view->base, (void *)view->size, view->protect );

        if (vprot & VPROT_COMMITTED)
        {
            if (!alloc_pages_vprot( base, size )) return STATUS_NO_MEMORY;
            set_vprot( view, base, size, vprot );
        }
        view->protect = vprot | VPROT_PLACEHOLDER;
        if (vprot & VPROT_WRITEWATCH)
        {
            kernel_writewatch_register_range( view, base, size );
            reset_write_watches( base, size );
        }
        *view_ret = view;
        return STATUS_SUCCESS;
    }

    if (limit_high && limit_low >= limit_high) return STATUS_INVALID_PARAMETER;

    if (use_kernel_writewatch && vprot & VPROT_WRITEWATCH)
        unix_prot = get_unix_prot_ex( vprot & ~VPROT_WRITEWATCH, hw_cow );

    unix_prot &= ~PROT_EXEC;

    if (base)
    {
        if (is_beyond_limit( base, size, user_space_limit )) return STATUS_INVALID_PARAMETER;
        if (limit_low && base < (void *)limit_low) return STATUS_CONFLICTING_ADDRESSES;
        if (limit_high && is_beyond_limit( base, size, (void *)limit_high )) return STATUS_CONFLICTING_ADDRESSES;
        if (is_beyond_limit( base, size, host_addr_space_limit )) return STATUS_CONFLICTING_ADDRESSES;
        if ((status = map_fixed_area( base, size, unix_prot ))) return status;
        if (is_beyond_limit( base, size, working_set_limit )) working_set_limit = address_space_limit;
        ptr = base;
    }
    else
    {
        void *start = address_space_start;
        void *end = min( user_space_limit, host_addr_space_limit );
        size_t host_size = ROUND_SIZE( 0, size, host_page_mask );

        if (limit_low && (void *)limit_low > start) start = (void *)limit_low;
        if (limit_high && (void *)limit_high < end) end = (char *)limit_high + 1;
        if (top_down && limit_high == user_space_wow_limit) end = (char *)end - top_down_wow_offset;

        if ((ptr = alloc_reserved_area( start, end, host_size, top_down, unix_prot, align_mask )))
        {
            TRACE( "got mem in reserved area %p-%p\n", ptr, (char *)ptr + size );
        }
        else if (start > address_space_start || end < host_addr_space_limit || top_down)
        {
            if (!(ptr = alloc_free_area( start, end, host_size, top_down, unix_prot, align_mask )))
                return STATUS_NO_MEMORY;
            TRACE( "got mem in free area %p-%p\n", ptr, (char *)ptr + size );
        }
        else
        {
            if ((ptr = map_anon_area( host_size, unix_prot, align_mask )) == MAP_FAILED)
                return (errno == ENOMEM) ? STATUS_NO_MEMORY : STATUS_INVALID_PARAMETER;
            TRACE( "got mem with anon mmap %p-%p\n", ptr, (char *)ptr + size );
        }
    }
    status = create_view( view_ret, ptr, size, vprot );
    if (status != STATUS_SUCCESS) unmap_area( ptr, size );
    return status;
}


/***********************************************************************
 *           map_file_into_view
 *
 * Wrapper for mmap() to map a file into a view, falling back to read if mmap fails.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS map_file_into_view( struct file_view *view, int fd, size_t start, size_t size,
                                    off_t offset, unsigned int vprot, BOOL removable )
{
    char *map_addr, *host_addr;
    size_t map_size, host_size;
    int prot = PROT_READ | PROT_WRITE;
    unsigned int flags = MAP_FIXED;

    assert( start < view->size );
    assert( start + size <= view->size );

    if (vprot & VPROT_WRITE) flags |= MAP_SHARED;
    else if (vprot & VPROT_WRITECOPY) flags |= MAP_PRIVATE;
    else
    {
        /* changes to the file are not guaranteed to be visible in read-only MAP_PRIVATE mappings,
         * but they are on Linux so we take advantage of it */
#ifdef __linux__
        flags |= MAP_PRIVATE;
#else
        flags |= MAP_SHARED;
        prot &= ~PROT_WRITE;
#endif
    }

    map_size = ROUND_SIZE( start, size, page_mask );
    map_addr = ROUND_ADDR( (char *)view->base + start, page_mask );
    host_addr = ROUND_ADDR( (char *)view->base + start, host_page_mask );
    /* last page doesn't need to be a full page */
    if (map_addr + map_size >= (char *)view->base + view->size) host_size = map_size;
    else host_size = ROUND_SIZE( 0, map_size, host_page_mask );

    /* only try mmap if media is not removable (or if we require write access),
       and if alignment is correct */
    if ((!removable || (flags & MAP_SHARED)) && host_addr == map_addr && host_size == map_size)
    {
        if (mmap( host_addr, host_size, prot, flags, fd, offset ) != MAP_FAILED)
        {
            if (flags & MAP_SHARED) view->protect |= VPROT_MAP_SHARED;
            return STATUS_SUCCESS;
        }

        switch (errno)
        {
        case EINVAL:  /* file offset is not page-aligned, fall back to read() */
            break;
        case ENOEXEC:
        case ENODEV:  /* filesystem doesn't support mmap(), fall back to read() */
            if (vprot & VPROT_WRITE)
            {
                ERR( "shared writable mmap not supported, broken filesystem?\n" );
                return STATUS_NOT_SUPPORTED;
            }
            break;
        case EACCES:
        case EPERM:  /* access error, fall back to read() */
            if (vprot & VPROT_WRITE) return STATUS_ACCESS_DENIED;
            break;
        default:
            ERR( "mmap error %s, range %p-%p, unix_prot %#x\n",
                 strerror(errno), map_addr, map_addr + map_size, prot );
            return STATUS_NO_MEMORY;
        }
    }

    if (vprot & VPROT_WRITE)
    {
        ERR( "unaligned shared mapping %p-%p not supported\n", map_addr, map_addr + map_size );
        return STATUS_INVALID_PARAMETER;
    }

    view->protect |= VPROT_SOFT_COW;
    mprotect( map_addr, map_size, PROT_READ | PROT_WRITE );
    pread( fd, map_addr, size, offset );
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           get_committed_size
 *
 * Get the size of the committed range with equal masked vprot bytes starting at base.
 * Also return the protections for the first page.
 */
static SIZE_T get_committed_size( struct file_view *view, void *base, size_t max_size, BYTE *vprot, BYTE vprot_mask )
{
    SIZE_T offset, size;

    base = ROUND_ADDR( base, page_mask );
    offset = (char *)base - (char *)view->base;

    if (view->protect & SEC_RESERVE)
    {
        size = 0;

        SERVER_START_REQ( get_mapping_committed_range )
        {
            req->base   = wine_server_client_ptr( view->base );
            req->offset = offset;
            if (!wine_server_call( req ))
            {
                size = min( reply->size, max_size );
                if (reply->committed && alloc_pages_vprot( base, size ))
                    set_page_vprot_default( base, size, view->protect | VPROT_COMMITTED );
            }
        }
        SERVER_END_REQ;

        *vprot = get_page_vprot( base );
        if (!size || !(vprot_mask & ~VPROT_COMMITTED)) return size;
    }
    else size = min( view->size - offset, max_size );

    if (size && !is_view_valloc( view ) && view_uses_hw_cow( view ) &&
        (vprot_mask & (VPROT_WRITECOPY | VPROT_WRITE | VPROT_COW_BROKEN)))
    {
        BYTE first = get_page_vprot( base );
        if (first & (VPROT_WRITECOPY | VPROT_WRITE))
        {
            char *p = base;
            char *end = p + size;
            BYTE match_vp = first;
            int fd = get_pagemap_fd();

            if (first & VPROT_WRITECOPY)
            {
                sync_cow_pagemap_range( view, base, host_page_size );
                match_vp = get_page_vprot( base );
            }

            while (p < end)
            {
                BYTE cur = get_page_vprot( p );
                if (cur & VPROT_WRITECOPY)
                {
                    UINT64 pm_buf[256];
                    char *hstart = ROUND_ADDR( p, host_page_mask );
                    size_t avail = (size_t)(end - hstart + host_page_mask) / host_page_size;
                    size_t count = 1, i;
                    size_t max_count = min( (size_t)ARRAY_SIZE(pm_buf), avail );
                    ssize_t ret;
                    BOOL diverged = FALSE;

                    while (count < max_count)
                    {
                        BYTE nvp = get_host_page_vprot( hstart + count * host_page_size );
                        if (!(nvp & VPROT_WRITECOPY) || (nvp & VPROT_COW_BROKEN)) break;
                        count++;
                    }
                    ret = pread( fd, pm_buf, count * sizeof(UINT64),
                                 ((UINT_PTR)hstart / host_page_size) * sizeof(UINT64) );
                    if (ret <= 0) break;
                    count = (size_t)ret / sizeof(UINT64);
                    for (i = 0; i < count; i++)
                    {
                        char *hpage = hstart + i * host_page_size;
                        BYTE hp_vp = get_host_page_vprot( hpage );
                        if (is_pagemap_cow_broken( pm_buf[i] ))
                        {
                            hp_vp = (hp_vp & ~VPROT_WRITECOPY) | VPROT_WRITE | VPROT_COW_BROKEN;
                            set_page_vprot( hpage, host_page_size, hp_vp );
                            view->has_cow_broken = TRUE;
                        }
                        if ((hp_vp & vprot_mask) != (match_vp & vprot_mask))
                        {
                            diverged = TRUE;
                            break;
                        }
                    }
                    if (diverged) break;
                    p = hstart + count * host_page_size;
                }
                else
                {
                    SIZE_T seg;
                    BYTE seg_vp;
                    if ((cur & vprot_mask) != (match_vp & vprot_mask)) break;
                    seg = get_vprot_range_size( p, end - p, vprot_mask, &seg_vp );
                    if (!seg) break;
                    p += seg;
                }
            }
        }
    }

    return get_vprot_range_size( base, size, vprot_mask, vprot );
}


/***********************************************************************
 *           decommit_pages
 *
 * Decommit some pages of a given view.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS decommit_pages( struct file_view *view, char *base, size_t size )
{
    char *host_end, *host_start = (char *)ROUND_SIZE( 0, base, host_page_mask );

    if (!size)
    {
        size = view->size;
        host_end = host_start + view->size;
    }
    else host_end = ROUND_ADDR( base + size, host_page_mask );

    if (host_start < host_end) anon_mmap_fixed( host_start, host_end - host_start, PROT_NONE, 0 );
    reset_page_vprot( base, size );
    if (view->locked)
    {
        size_t start_idx = ((char *)base - (char *)view->base) >> page_shift;
        size_t count = size >> page_shift;
        size_t i;
        for (i = 0; i < count; i++) lock_clear_bits( view, start_idx + i, 3 );
    }
    if (host_start < host_end) kernel_writewatch_register_range( view, host_start, host_end - host_start );
    return STATUS_SUCCESS;
}


static void copy_view_bitmaps_slice( struct file_view *dst, const struct file_view *src,
                                     size_t src_page_offset, size_t page_count )
{
    size_t i;

    dst->ww_latched = NULL;
    dst->locked = NULL;
    if (src->ww_latched)
    {
        dst->ww_latched = calloc( ww_bitmap_bytes( page_count << page_shift ), 1 );
        if (dst->ww_latched)
            for (i = 0; i < page_count; i++)
                if (ww_test_bit( src, src_page_offset + i ))
                    dst->ww_latched[i >> 3] |= 1u << (i & 7);
    }
    if (src->locked)
    {
        dst->locked = calloc( lock_bitmap_bytes( page_count << page_shift ), 1 );
        if (dst->locked)
            for (i = 0; i < page_count; i++)
            {
                unsigned int bits = lock_get_bits( src, src_page_offset + i );
                if (bits) dst->locked[i >> 2] |= bits << ((i & 3) * 2);
            }
    }
}

/***********************************************************************
 *           remove_pages_from_view
 *
 * Remove some pages of a given view.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS remove_pages_from_view( struct file_view *view, char *base, size_t size )
{
    assert( size < view->size );

    if (view->protect & VPROT_PHYSICAL) awe_clear_mapped_range( base, size );

    if (view->base != base && base + size != (char *)view->base + view->size)
    {
        struct file_view *new_view = alloc_view();
        struct file_view old_copy = *view;

        if (!new_view)
        {
            ERR( "out of memory for %p-%p\n", base, base + size );
            return STATUS_NO_MEMORY;
        }
        new_view->base           = base + size;
        new_view->size           = (char *)view->base + view->size - (char *)new_view->base;
        new_view->protect        = view->protect;
        new_view->has_cow_broken = view->has_cow_broken;
        copy_view_bitmaps_slice( new_view, &old_copy, ((char *)new_view->base - (char *)old_copy.base) >> page_shift,
                                 new_view->size >> page_shift );

        unregister_view( view );
        view->size = base - (char *)view->base;
        copy_view_bitmaps_slice( view, &old_copy, 0, view->size >> page_shift );
        free_view_bitmaps( &old_copy );
        register_view( view );
        register_view( new_view );

        VIRTUAL_DEBUG_DUMP_VIEW( view );
        VIRTUAL_DEBUG_DUMP_VIEW( new_view );
    }
    else
    {
        struct file_view old_copy = *view;
        size_t offset_pages = (view->base == base) ? (size >> page_shift) : 0;

        unregister_view( view );
        if (view->base == base)
        {
            view->base = base + size;
            view->size -= size;
        }
        else view->size = base - (char *)view->base;

        copy_view_bitmaps_slice( view, &old_copy, offset_pages, view->size >> page_shift );
        free_view_bitmaps( &old_copy );
        register_view( view );
        VIRTUAL_DEBUG_DUMP_VIEW( view );
    }
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           free_pages_preserve_placeholder
 *
 * Turn pages of a given view into a placeholder.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS free_pages_preserve_placeholder( struct file_view *view, char *base, size_t size )
{
    NTSTATUS status;

    if (!size) return STATUS_INVALID_PARAMETER_3;
    if (!(view->protect & VPROT_PLACEHOLDER)) return STATUS_CONFLICTING_ADDRESSES;
    if (view->protect & VPROT_FREE_PLACEHOLDER && size == view->size) return STATUS_CONFLICTING_ADDRESSES;

    if (size < view->size)
    {
        if ((UINT_PTR)base & host_page_mask ||
            ((size & host_page_mask) && base + size != (char *)view->base + view->size))
        {
            ERR( "unaligned partial free %p-%p\n", base, base + size );
            return STATUS_CONFLICTING_ADDRESSES;
        }

        status = remove_pages_from_view( view, base, size );
        if (status) return status;

        status = create_view( &view, base, size, VPROT_PLACEHOLDER | VPROT_FREE_PLACEHOLDER );
        if (status) return status;
    }

    view->protect = VPROT_PLACEHOLDER | VPROT_FREE_PLACEHOLDER;
    free_view_bitmaps( view );
    reset_page_vprot( view->base, view->size );
    anon_mmap_fixed( view->base, ROUND_SIZE( 0, view->size, host_page_mask ), PROT_NONE, 0 );
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           free_pages
 *
 * Free some pages of a given view.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS free_pages( struct file_view *view, char *base, size_t size )
{
    char *host_base = (char *)ROUND_SIZE( 0, base, host_page_mask );
    char *host_end = base + size;
    NTSTATUS status;

    if (size == view->size)
    {
        assert( base == view->base );
        delete_view( view );
        return STATUS_SUCCESS;
    }

    /* new view needs to start on page boundary */

    if (view->base == base)  /* shrink from the start */
    {
        if (size & host_page_mask)
        {
            ERR( "unaligned partial free %p-%p\n", base, base + size );
            return STATUS_CONFLICTING_ADDRESSES;
        }
    }
    else if (base + size < (char *)view->base + view->size)  /* create a hole */
    {
        if ((UINT_PTR)(base + size) & host_page_mask)
        {
            ERR( "unaligned partial free %p-%p\n", base, base + size );
            return STATUS_CONFLICTING_ADDRESSES;
        }
    }

    status = remove_pages_from_view( view, base, size );
    if (!status)
    {
        reset_page_vprot( base, size );
        if (view->protect & VPROT_ARM64EC) clear_arm64ec_range( base, size );
        if (host_base < host_end) unmap_area( host_base, host_end - host_base );
    }
    return status;
}


/***********************************************************************
 *           coalesce_placeholders
 *
 * Coalesce placeholder views.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS coalesce_placeholders( struct file_view *view, char *base, size_t size )
{
    struct rb_entry *next;
    struct file_view *curr_view, *next_view;
    unsigned int i, view_count = 0;
    size_t views_size = 0;

    if (!size) return STATUS_INVALID_PARAMETER_3;
    if (base != view->base) return STATUS_CONFLICTING_ADDRESSES;

    curr_view = view;
    while (curr_view->protect & VPROT_FREE_PLACEHOLDER)
    {
        ++view_count;
        views_size += curr_view->size;
        if (views_size >= size) break;
        if (!(next = rb_next( &curr_view->entry ))) break;
        next_view = RB_ENTRY_VALUE( next, struct file_view, entry );
        if ((char *)curr_view->base + curr_view->size != next_view->base) break;
        curr_view = next_view;
    }

    if (view_count < 2 || size != views_size) return STATUS_CONFLICTING_ADDRESSES;

    for (i = 1; i < view_count; ++i)
    {
        curr_view = RB_ENTRY_VALUE( rb_next( &view->entry ), struct file_view, entry );
        free_view_bitmaps( curr_view );
        unregister_view( curr_view );
        free_view( curr_view );
    }

    unregister_view( view );
    view->size = views_size;
    register_view( view );

    VIRTUAL_DEBUG_DUMP_VIEW( view );

    return STATUS_SUCCESS;
}


/***********************************************************************
 *           allocate_dos_memory
 *
 * Allocate the DOS memory range.
 */
static NTSTATUS allocate_dos_memory( struct file_view **view, unsigned int vprot )
{
    size_t size;
    void *addr = NULL;
    void * const low_64k = (void *)0x10000;
    const size_t dosmem_size = 0x110000;
    int unix_prot = get_unix_prot( vprot ) & ~PROT_EXEC;

    /* check without the first 64K */

    if (map_fixed_area( low_64k, dosmem_size - 0x10000, unix_prot ))
    {
        TRACE( "failed to allocate DOS area at 64K\n" );
        return map_view( view, NULL, dosmem_size, 0, vprot, 0, 0, 0 );
    }

    /* now try to allocate the low 64K too */

    if (dos_space_start == low_64k)
    {
        addr = anon_mmap_tryfixed( (void *)host_page_size, 0x10000 - host_page_size, unix_prot, 0 );
        if (addr != MAP_FAILED) dos_space_start = addr;
        else TRACE( "failed to map low 64K range\n" );
    }
    if (dos_space_start == (void *)host_page_size)
    {
        if (!anon_mmap_fixed( NULL, host_page_size, unix_prot, 0 )) dos_space_start = NULL;
        else TRACE( "failed to map page 0\n" );
    }
    if (!dos_space_start) TRACE( "successfully mapped low 64K range\n" );

    /* now reserve the whole range */

    size = (char *)dosmem_size - (char *)dos_space_start;
    anon_mmap_fixed( dos_space_start, size, unix_prot, 0 );
    return create_view( view, dos_space_start, size, vprot );
}


/***********************************************************************
 *           map_pe_header
 *
 * Map the header of a PE file into memory.
 */
static NTSTATUS map_pe_header( void *ptr, size_t size, size_t map_size, int fd, BOOL *removable )
{
#if defined(HAVE_SYS_STATVFS_H) && defined(ST_NOEXEC)
    struct statvfs stvfs;
#endif

    if (!size) return STATUS_INVALID_IMAGE_FORMAT;

    map_size &= ~host_page_mask;

#if defined(HAVE_SYS_STATVFS_H) && defined(ST_NOEXEC)
    if (!*removable && !fstatvfs( fd, &stvfs ) && (stvfs.f_flag & ST_NOEXEC))
    {
        WARN( "noexec file system, falling back to read\n" );
        *removable = TRUE;
    }
#endif

    if (!*removable && map_size)
    {
        if (mmap( ptr, map_size, PROT_READ | PROT_EXEC, MAP_FIXED | MAP_PRIVATE, fd, 0 ) != MAP_FAILED)
        {
            if (!mprotect( ptr, map_size, PROT_READ | PROT_WRITE ))
            {
                if (size > map_size) pread( fd, (char *)ptr + map_size, size - map_size, map_size );
                return STATUS_SUCCESS;
            }
            WARN( "failed to make PE header writable (%s), falling back to read\n", strerror(errno) );
            anon_mmap_fixed( ptr, map_size, PROT_READ | PROT_WRITE, 0 );
            *removable = TRUE;
        }
        else
        {
            switch (errno)
            {
            case EPERM:
            case EACCES:
                WARN( "noexec file system, falling back to read\n" );
                break;
            case ENOEXEC:
            case ENODEV:
                WARN( "file system doesn't support mmap, falling back to read\n" );
                break;
            default:
                ERR( "mmap error %s, range %p-%p\n", strerror(errno), ptr, (char *)ptr + size );
                return STATUS_NO_MEMORY;
            }
            *removable = TRUE;
        }
    }
    pread( fd, ptr, size, 0 );
    return STATUS_SUCCESS;  /* page protections will be updated later */
}

/***********************************************************************
 *           get_host_addr_space_limit
 */
static void *get_host_addr_space_limit(void)
{
#ifdef __APPLE__
    /* See MACH_VM_MAX_ADDRESS_RAW in xnu osfmk/mach/arm/vm_param.h */
    return (void *)0x7ffffe000000;
#elif defined _WIN64
    UINT_PTR addr = (UINT_PTR)1 << 63;

    while (addr >> 32)
    {
        void *ret = mmap( (void *)addr, host_page_size, PROT_NONE,
                          MAP_FIXED_NOREPLACE | MAP_PRIVATE | MAP_ANON, -1, 0 );
        if (ret != MAP_FAILED)
        {
            munmap( ret, host_page_size );
            if (ret >= (void *)addr) break;
        }
        else if (errno == EEXIST) break;
        addr >>= 1;
    }
    return (void *)((addr << 1) - (granularity_mask + 1));
#else
    if (__builtin_frame_address(0) < address_space_limit)
    {
        void *ret = anon_mmap_tryfixed( address_space_limit, host_page_size, PROT_NONE, MAP_NORESERVE );
        if (ret == MAP_FAILED && errno != EEXIST) return address_space_limit;
    }
    /* assume 4G space (and make sure that the last block is not available) */
    address_space_limit = (void *)0xffff0000;
    anon_mmap_tryfixed( address_space_limit, host_page_size, PROT_NONE, MAP_NORESERVE );
    return address_space_limit;
#endif
}

/***********************************************************************
 *           is_write_exec_disallowed
 */
static BOOL is_write_exec_disallowed( void *addr )
{
    if (mprotect( addr, host_page_size, PROT_READ | PROT_WRITE | PROT_EXEC ))
    {
        if (errno != EACCES) return FALSE;
        TRACE( "W^X detected, enabling workarounds\n" );
        return TRUE;
    }
    mprotect( addr, host_page_size, PROT_READ | PROT_WRITE );
    return FALSE;
}

#ifdef __aarch64__

/***********************************************************************
 *           is_emulated_code
 */
BOOL is_emulated_code( ULONG_PTR ptr )
{
    const UINT64 *map = arm64ec_view->base;
    ULONG_PTR page = ptr / page_size;
    if (!is_arm64ec() || ptr >= (ULONG_PTR)user_space_limit) return FALSE;
    return !((map[page / 64] >> (page & 63)) & 1);
}


/***********************************************************************
 *           alloc_arm64ec_map
 */
static void alloc_arm64ec_map(void)
{
    unsigned int status;
    SIZE_T size = ((ULONG_PTR)address_space_limit + page_size) >> (page_shift + 3);  /* one bit per page */

    size = ROUND_SIZE( 0, size, host_page_mask );
    status = map_view( &arm64ec_view, NULL, size, MEM_TOP_DOWN, VPROT_READ | VPROT_COMMITTED, 0, 0, 0 );
    if (status)
    {
        ERR( "failed to allocate ARM64EC map: %08x\n", status );
        exit(1);
    }
    if (peb) peb->EcCodeBitMap = arm64ec_view->base;
}


/***********************************************************************
 *           update_arm64ec_ranges
 */
static void update_arm64ec_ranges( struct file_view *view, IMAGE_NT_HEADERS *nt,
                                   const IMAGE_DATA_DIRECTORY *dir, UINT *entry_point )
{
    const IMAGE_ARM64EC_METADATA *metadata;
    const IMAGE_CHPE_RANGE_ENTRY *map;
    char *base = view->base;
    const IMAGE_LOAD_CONFIG_DIRECTORY *cfg = (void *)(base + dir->VirtualAddress);
    ULONG i, size = min( dir->Size, cfg->Size );

    if (size <= offsetof( IMAGE_LOAD_CONFIG_DIRECTORY, CHPEMetadataPointer )) return;
    if (!cfg->CHPEMetadataPointer) return;
    if (!arm64ec_view) alloc_arm64ec_map();
    commit_arm64ec_map( view );
    metadata = (void *)(base + (cfg->CHPEMetadataPointer - nt->OptionalHeader.ImageBase));
    *entry_point = redirect_arm64ec_rva( base, nt->OptionalHeader.AddressOfEntryPoint, metadata );
    if (!metadata->CodeMap) return;
    map = (void *)(base + metadata->CodeMap);

    for (i = 0; i < metadata->CodeMapCount; i++)
    {
        if ((map[i].StartOffset & 0x3) != 1 /* arm64ec */) continue;
        set_arm64ec_range( base + (map[i].StartOffset & ~3), map[i].Length );
    }
}


/***********************************************************************
 *           apply_arm64x_relocations
 */
static void apply_arm64x_relocations( char *base, const IMAGE_BASE_RELOCATION *reloc, size_t size )
{
    const IMAGE_BASE_RELOCATION *reloc_end = (const IMAGE_BASE_RELOCATION *)((const char *)reloc + size);

    while (reloc < reloc_end - 1 && reloc->SizeOfBlock)
    {
        const USHORT *rel = (const USHORT *)(reloc + 1);
        const USHORT *rel_end = (const USHORT *)reloc + reloc->SizeOfBlock / sizeof(USHORT);
        char *page = base + reloc->VirtualAddress;

        while (rel < rel_end && *rel)
        {
            USHORT offset = *rel & 0xfff;
            USHORT type = (*rel >> 12) & 3;
            USHORT arg = *rel >> 14;
            int val;
            rel++;
            switch (type)
            {
            case IMAGE_DVRT_ARM64X_FIXUP_TYPE_ZEROFILL:
                memset( page + offset, 0, 1 << arg );
                break;
            case IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE:
                memcpy( page + offset, rel, 1 << arg );
                rel += (1 << arg) / sizeof(USHORT);
                break;
            case IMAGE_DVRT_ARM64X_FIXUP_TYPE_DELTA:
                val = (unsigned int)*rel++ * ((arg & 2) ? 8 : 4);
                if (arg & 1) val = -val;
                *(int *)(page + offset) += val;
                break;
            }
        }
        reloc = (const IMAGE_BASE_RELOCATION *)rel_end;
    }
}


/***********************************************************************
 *           update_arm64x_mapping
 */
static void update_arm64x_mapping( struct file_view *view, IMAGE_NT_HEADERS *nt,
                                   const IMAGE_DATA_DIRECTORY *dir, IMAGE_SECTION_HEADER *sections )
{
    const IMAGE_DYNAMIC_RELOCATION_TABLE *table;
    const char *ptr, *end;
    char *base = view->base;
    const IMAGE_LOAD_CONFIG_DIRECTORY *cfg = (void *)(base + dir->VirtualAddress);
    ULONG sec, offset, size = min( dir->Size, cfg->Size );

    if (size <= offsetof( IMAGE_LOAD_CONFIG_DIRECTORY, DynamicValueRelocTableSection )) return;
    offset = cfg->DynamicValueRelocTableOffset;
    sec = cfg->DynamicValueRelocTableSection;
    if (!sec || sec > nt->FileHeader.NumberOfSections) return;
    if (offset >= sections[sec - 1].Misc.VirtualSize) return;
    table = (const IMAGE_DYNAMIC_RELOCATION_TABLE *)(base + sections[sec - 1].VirtualAddress + offset);
    ptr = (const char *)(table + 1);
    end = ptr + table->Size;
    switch (table->Version)
    {
    case 1:
        while (ptr < end)
        {
            const IMAGE_DYNAMIC_RELOCATION64 *dyn = (const IMAGE_DYNAMIC_RELOCATION64 *)ptr;
            if (dyn->Symbol == IMAGE_DYNAMIC_RELOCATION_ARM64X)
            {
                apply_arm64x_relocations( base, (const IMAGE_BASE_RELOCATION *)(dyn + 1),
                                          dyn->BaseRelocSize );
                break;
            }
            ptr += sizeof(*dyn) + dyn->BaseRelocSize;
        }
        break;
    case 2:
        while (ptr < end)
        {
            const IMAGE_DYNAMIC_RELOCATION64_V2 *dyn = (const IMAGE_DYNAMIC_RELOCATION64_V2 *)ptr;
            if (dyn->Symbol == IMAGE_DYNAMIC_RELOCATION_ARM64X)
            {
                apply_arm64x_relocations( base, (const IMAGE_BASE_RELOCATION *)(dyn + 1),
                                          dyn->FixupInfoSize );
                break;
            }
            ptr += dyn->HeaderSize + dyn->FixupInfoSize;
        }
        break;
    default:
        FIXME( "unsupported version %u\n", table->Version );
        break;
    }
}

#endif  /* __aarch64__ */

/***********************************************************************
 *           get_data_dir
 */
static IMAGE_DATA_DIRECTORY *get_data_dir( IMAGE_NT_HEADERS *nt, SIZE_T total_size, ULONG dir )
{
    IMAGE_DATA_DIRECTORY *data;

    switch (nt->OptionalHeader.Magic)
    {
    case IMAGE_NT_OPTIONAL_HDR64_MAGIC:
        if (dir >= ((IMAGE_NT_HEADERS64 *)nt)->OptionalHeader.NumberOfRvaAndSizes) return NULL;
        data = &((IMAGE_NT_HEADERS64 *)nt)->OptionalHeader.DataDirectory[dir];
        break;
    case IMAGE_NT_OPTIONAL_HDR32_MAGIC:
        if (dir >= ((IMAGE_NT_HEADERS32 *)nt)->OptionalHeader.NumberOfRvaAndSizes) return NULL;
        data = &((IMAGE_NT_HEADERS32 *)nt)->OptionalHeader.DataDirectory[dir];
        break;
    default:
        return NULL;
    }
    if (!data->Size) return NULL;
    if (!data->VirtualAddress) return NULL;
    if (data->VirtualAddress >= total_size) return NULL;
    if (data->Size > total_size - data->VirtualAddress) return NULL;
    return data;
}


/***********************************************************************
 *           process_relocation_block
 *
 * Reimplementation of LdrProcessRelocationBlock.
 */
static IMAGE_BASE_RELOCATION *process_relocation_block( char *page, IMAGE_BASE_RELOCATION *rel,
                                                        INT_PTR delta )
{
    USHORT *reloc = (USHORT *)(rel + 1);
    unsigned int count;

    for (count = (rel->SizeOfBlock - sizeof(*rel)) / sizeof(USHORT); count; count--, reloc++)
    {
        USHORT offset = *reloc & 0xfff;
        switch (*reloc >> 12)
        {
        case IMAGE_REL_BASED_ABSOLUTE:
            break;
        case IMAGE_REL_BASED_HIGH:
            *(short *)(page + offset) += HIWORD(delta);
            break;
        case IMAGE_REL_BASED_LOW:
            *(short *)(page + offset) += LOWORD(delta);
            break;
        case IMAGE_REL_BASED_HIGHLOW:
            *(int *)(page + offset) += delta;
            break;
        case IMAGE_REL_BASED_DIR64:
            *(INT64 *)(page + offset) += delta;
            break;
        case IMAGE_REL_BASED_THUMB_MOV32:
        {
            DWORD *inst = (DWORD *)(page + offset);
            WORD lo = ((inst[0] << 1) & 0x0800) + ((inst[0] << 12) & 0xf000) +
                      ((inst[0] >> 20) & 0x0700) + ((inst[0] >> 16) & 0x00ff);
            WORD hi = ((inst[1] << 1) & 0x0800) + ((inst[1] << 12) & 0xf000) +
                      ((inst[1] >> 20) & 0x0700) + ((inst[1] >> 16) & 0x00ff);
            DWORD imm = MAKELONG( lo, hi ) + delta;

            lo = LOWORD( imm );
            hi = HIWORD( imm );
            inst[0] = (inst[0] & 0x8f00fbf0) + ((lo >> 1) & 0x0400) + ((lo >> 12) & 0x000f) +
                                               ((lo << 20) & 0x70000000) + ((lo << 16) & 0xff0000);
            inst[1] = (inst[1] & 0x8f00fbf0) + ((hi >> 1) & 0x0400) + ((hi >> 12) & 0x000f) +
                                               ((hi << 20) & 0x70000000) + ((hi << 16) & 0xff0000);
            break;
        }
        default:
            FIXME( "Unknown/unsupported relocation %x\n", *reloc );
            return NULL;
        }
    }
    return (IMAGE_BASE_RELOCATION *)reloc;  /* return address of next block */
}


/***********************************************************************
 *           map_image_into_view
 *
 * Map an executable (PE format) image into an existing view.
 * virtual_mutex must be held by caller.
 */
static NTSTATUS map_image_into_view( struct file_view *view, const UNICODE_STRING *nt_name, int fd,
                                     struct pe_image_info *image_info, USHORT machine,
                                     int shared_fd, BOOL removable )
{
    IMAGE_DOS_HEADER *dos;
    IMAGE_NT_HEADERS *nt;
    IMAGE_SECTION_HEADER *sections = NULL, *sec;
    IMAGE_DATA_DIRECTORY *imports, *dir;
    NTSTATUS status = STATUS_CONFLICTING_ADDRESSES;
    int i;
    off_t pos;
    struct stat st;
    char *header_end;
    char *ptr = view->base;
    SIZE_T header_size, header_map_size, total_size = view->size;
    SIZE_T align_mask = max( image_info->alignment - 1, page_mask );
    INT_PTR delta;

    TRACE_(module)( "mapping PE file %s at %p-%p\n", debugstr_us(nt_name), ptr, ptr + total_size );

    /* map the header */

    fstat( fd, &st );
    header_size = min( image_info->header_size, st.st_size );
    header_map_size = min( image_info->header_map_size, ROUND_SIZE( 0, st.st_size, host_page_mask ));
    if ((status = map_pe_header( view->base, header_size, header_map_size, fd, &removable )))
        return status;

    status = STATUS_INVALID_IMAGE_FORMAT;  /* generic error */
    dos = (IMAGE_DOS_HEADER *)ptr;
    nt = (IMAGE_NT_HEADERS *)(ptr + dos->e_lfanew);
    header_end = ptr + ROUND_SIZE( 0, header_size, align_mask );
    memset( ptr + header_size, 0, header_end - (ptr + header_size) );
    if ((char *)(nt + 1) > header_end) return status;
    sec = IMAGE_FIRST_SECTION( nt );
    if ((char *)(sec + nt->FileHeader.NumberOfSections) > header_end) return status;
    if ((char *)(sec + nt->FileHeader.NumberOfSections) > ptr + image_info->header_map_size)
    {
        /* copy section data since it will get overwritten by a section mapping */
        if (!(sections = malloc( sizeof(*sections) * nt->FileHeader.NumberOfSections )))
            return STATUS_NO_MEMORY;
        memcpy( sections, sec, sizeof(*sections) * nt->FileHeader.NumberOfSections );
        sec = sections;
    }
    imports = get_data_dir( nt, total_size, IMAGE_DIRECTORY_ENTRY_IMPORT );

    /* check for non page-aligned binary */

    if (image_info->image_flags & IMAGE_FLAGS_ImageMappedFlat)
    {
        /* unaligned sections, this happens for native subsystem binaries */
        /* in that case Windows simply maps in the whole file */

        total_size = min( total_size, ROUND_SIZE( 0, st.st_size, page_mask ));
        if (map_file_into_view( view, fd, 0, total_size, 0, VPROT_COMMITTED | VPROT_READ | VPROT_WRITECOPY,
                                removable ) != STATUS_SUCCESS) goto done;

        /* check that all sections are loaded at the right offset */
        if (nt->OptionalHeader.FileAlignment != nt->OptionalHeader.SectionAlignment) goto done;
        for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
        {
            if (sec[i].VirtualAddress != sec[i].PointerToRawData)
                goto done;  /* Windows refuses to load in that case too */
        }

        /* set the image protections */
        set_vprot( view, ptr, total_size, VPROT_COMMITTED | VPROT_READ | VPROT_WRITECOPY | VPROT_EXEC );

        /* no relocations are performed on non page-aligned binaries */
        status = STATUS_SUCCESS;
        goto done;
    }


    /* map all the sections */

    for (i = pos = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        static const SIZE_T sector_align = 0x1ff;
        SIZE_T map_size, file_start, file_size, end;

        if (!sec[i].Misc.VirtualSize)
            map_size = ROUND_SIZE( 0, sec[i].SizeOfRawData, align_mask );
        else
            map_size = ROUND_SIZE( 0, sec[i].Misc.VirtualSize, align_mask );

        /* file positions are rounded to sector boundaries regardless of OptionalHeader.FileAlignment */
        file_start = sec[i].PointerToRawData & ~sector_align;
        file_size = ROUND_SIZE( sec[i].PointerToRawData, sec[i].SizeOfRawData, sector_align );
        if (file_size > map_size) file_size = map_size;

        /* a few sanity checks */
        end = sec[i].VirtualAddress + ROUND_SIZE( sec[i].VirtualAddress, map_size, align_mask );
        if (sec[i].VirtualAddress > total_size || end > total_size || end < sec[i].VirtualAddress)
        {
            WARN_(module)( "%s section %.8s too large (%x+%lx/%lx)\n",
                           debugstr_us(nt_name), sec[i].Name, sec[i].VirtualAddress, map_size, total_size );
            goto done;
        }

        if ((sec[i].Characteristics & IMAGE_SCN_MEM_SHARED) &&
            (sec[i].Characteristics & IMAGE_SCN_MEM_WRITE))
        {
            TRACE_(module)( "%s mapping shared section %.8s at %p off %x (%x) size %lx (%lx) flags %x\n",
                            debugstr_us(nt_name), sec[i].Name, ptr + sec[i].VirtualAddress,
                            sec[i].PointerToRawData, (int)pos, file_size, map_size,
                            sec[i].Characteristics );
            if (map_file_into_view( view, shared_fd, sec[i].VirtualAddress, map_size, pos,
                                    VPROT_COMMITTED | VPROT_READ | VPROT_WRITE, FALSE ) != STATUS_SUCCESS)
            {
                ERR_(module)( "Could not map %s shared section %.8s\n", debugstr_us(nt_name), sec[i].Name );
                goto done;
            }

            /* check if the import directory falls inside this section */
            if (imports && imports->VirtualAddress >= sec[i].VirtualAddress &&
                imports->VirtualAddress < sec[i].VirtualAddress + map_size)
            {
                UINT_PTR base = imports->VirtualAddress & ~host_page_mask;
                UINT_PTR end = base + ROUND_SIZE( imports->VirtualAddress, imports->Size, host_page_mask );
                if (end > sec[i].VirtualAddress + map_size) end = sec[i].VirtualAddress + map_size;
                if (end > base)
                    map_file_into_view( view, shared_fd, base, end - base,
                                        pos + (base - sec[i].VirtualAddress),
                                        VPROT_COMMITTED | VPROT_READ | VPROT_WRITECOPY, FALSE );
            }
            pos += map_size;
            continue;
        }

        TRACE_(module)( "mapping %s section %.8s at %p off %x size %x virt %x flags %x\n",
                        debugstr_us(nt_name), sec[i].Name, ptr + sec[i].VirtualAddress,
                        sec[i].PointerToRawData, sec[i].SizeOfRawData,
                        sec[i].Misc.VirtualSize, sec[i].Characteristics );

        if (!sec[i].PointerToRawData || !file_size) continue;

        /* Note: if the section is not aligned properly map_file_into_view will magically
         *       fall back to read(), so we don't need to check anything here.
         */
        end = file_start + file_size;
        if (sec[i].PointerToRawData >= st.st_size ||
            end > ((st.st_size + sector_align) & ~sector_align) ||
            end < file_start ||
            map_file_into_view( view, fd, sec[i].VirtualAddress, file_size, file_start,
                                VPROT_COMMITTED | VPROT_READ | VPROT_WRITECOPY,
                                removable ) != STATUS_SUCCESS)
        {
            ERR_(module)( "Could not map %s section %.8s, file probably truncated\n",
                          debugstr_us(nt_name), sec[i].Name );
            goto done;
        }

        if (file_size & align_mask)
        {
            end = ROUND_SIZE( 0, file_size, align_mask );
            if (end > map_size) end = map_size;
            TRACE_(module)("clearing %p - %p\n",
                           ptr + sec[i].VirtualAddress + file_size,
                           ptr + sec[i].VirtualAddress + end );
            memset( ptr + sec[i].VirtualAddress + file_size, 0, end - file_size );
        }
    }

#ifdef __aarch64__
    if ((dir = get_data_dir( nt, total_size, IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG )))
    {
        if (image_info->machine == IMAGE_FILE_MACHINE_ARM64 &&
            (machine == IMAGE_FILE_MACHINE_AMD64 ||
             (!machine && main_image_info.Machine == IMAGE_FILE_MACHINE_AMD64)))
        {
            update_arm64x_mapping( view, nt, dir, sec );
            /* reload changed machine from NT header */
            image_info->machine = nt->FileHeader.Machine;
        }
        if (image_info->machine == IMAGE_FILE_MACHINE_AMD64)
            update_arm64ec_ranges( view, nt, dir, &image_info->entry_point );
    }
#endif
    if (machine && machine != nt->FileHeader.Machine)
    {
        status = STATUS_NOT_SUPPORTED;
        goto done;
    }

    /* relocate to dynamic base */

    if (image_info->map_addr && (delta = image_info->map_addr - image_info->base))
    {
        TRACE_(module)( "relocating %s dynamic base %lx -> %lx mapped at %p\n", debugstr_us(nt_name),
                        (ULONG_PTR)image_info->base, (ULONG_PTR)image_info->map_addr, ptr );

        if (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
            ((IMAGE_NT_HEADERS64 *)nt)->OptionalHeader.ImageBase = image_info->map_addr;
        else
            ((IMAGE_NT_HEADERS32 *)nt)->OptionalHeader.ImageBase = image_info->map_addr;

        if ((dir = get_data_dir( nt, total_size, IMAGE_DIRECTORY_ENTRY_BASERELOC )))
        {
            IMAGE_BASE_RELOCATION *rel = (IMAGE_BASE_RELOCATION *)(ptr + dir->VirtualAddress);
            IMAGE_BASE_RELOCATION *end = (IMAGE_BASE_RELOCATION *)((char *)rel + dir->Size);

            while (rel && rel < end - 1 && rel->SizeOfBlock && rel->VirtualAddress < total_size)
                rel = process_relocation_block( ptr + rel->VirtualAddress, rel, delta );
        }
    }

    /* set the image protections */

    set_vprot( view, ptr, ROUND_SIZE( 0, header_size, align_mask ), VPROT_COMMITTED | VPROT_READ );

    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        SIZE_T size;
        BYTE vprot = VPROT_COMMITTED;

        if (sec[i].Misc.VirtualSize)
            size = ROUND_SIZE( sec[i].VirtualAddress, sec[i].Misc.VirtualSize, align_mask );
        else
            size = ROUND_SIZE( sec[i].VirtualAddress, sec[i].SizeOfRawData, align_mask );

        if (sec[i].Characteristics & IMAGE_SCN_MEM_READ)    vprot |= VPROT_READ;
        if (sec[i].Characteristics & IMAGE_SCN_MEM_WRITE)   vprot |= VPROT_WRITECOPY;
        if (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) vprot |= VPROT_EXEC;

        if (!set_vprot( view, ptr + sec[i].VirtualAddress, size, vprot ) && (vprot & VPROT_EXEC))
            ERR( "failed to set %08x protection on %s section %.8s, noexec filesystem?\n",
                 sec[i].Characteristics, debugstr_us(nt_name), sec[i].Name );
    }

#ifdef VALGRIND_LOAD_PDB_DEBUGINFO
    VALGRIND_LOAD_PDB_DEBUGINFO(fd, ptr, total_size, ptr - (char *)wine_server_get_ptr( image_info->base ));
#endif
    status = STATUS_SUCCESS;

done:
    free( sections );
    return status;
}


/***********************************************************************
 *             free_pe_mapping_info
 */
static void free_pe_mapping_info( struct pe_mapping_info *info )
{
    if (info->shared_file) NtClose( info->shared_file );
    free( info );
}


/***********************************************************************
 *             get_mapping_info
 */
static unsigned int get_mapping_info( HANDLE handle, ACCESS_MASK access, unsigned int *sec_flags,
                                      mem_size_t *full_size, struct pe_mapping_info **info_ret )
{
    struct pe_mapping_info *info;
    SIZE_T total, size = 2048;
    unsigned int status;

    *info_ret = NULL;
    for (;;)
    {
        if (!(info = malloc( offsetof(struct pe_mapping_info, image) + size ))) return STATUS_NO_MEMORY;

        SERVER_START_REQ( get_mapping_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->access = access;
            wine_server_set_reply( req, &info->image, size );
            status = wine_server_call( req );
            *sec_flags   = reply->flags;
            *full_size   = reply->size;
            total        = reply->total;
            info->shared_file = wine_server_ptr_handle( reply->shared_file );
            info->version_len = reply->ver_len;
            info->nt_name.Length = info->nt_name.MaximumLength = reply->name_len;
        }
        SERVER_END_REQ;
        if (!status && total <= size) break;
        free_pe_mapping_info( info );
        if (status) return status;
        size = total;
    }

    if (total)
    {
        info->version_res     = info->data;
        info->nt_name.Buffer  = (WCHAR *)(info->data + info->version_len);
        info->exp_name.Buffer = info->data + info->version_len + info->nt_name.Length;
        info->exp_name.Length = total - sizeof(info->image) - info->version_len - info->nt_name.Length;
        info->exp_name.MaximumLength = info->exp_name.Length;
        *info_ret = info;
    }
    else free_pe_mapping_info( info );

    return STATUS_SUCCESS;
}


/***********************************************************************
 *             map_image_view
 *
 * Map a view for a PE image at an appropriate address.
 */
static NTSTATUS map_image_view( struct file_view **view_ret, struct pe_image_info *image_info, SIZE_T size,
                                ULONG_PTR limit_low, ULONG_PTR limit_high, ULONG alloc_type )
{
    unsigned int vprot = SEC_IMAGE | SEC_FILE | VPROT_COMMITTED | VPROT_READ | VPROT_EXEC | VPROT_WRITECOPY;
    client_ptr_t base;
    NTSTATUS status;

    limit_low = max( limit_low, (ULONG_PTR)address_space_start );  /* make sure the DOS area remains free */
    if (!limit_high) limit_high = (ULONG_PTR)user_space_limit;

    /* first try the specified base */

    if (!(base = image_info->map_addr))
    {
        switch (mitigation_options[0] & PROCESS_CREATION_MITIGATION_POLICY_FORCE_RELOCATE_IMAGES_MASK)
        {
        case PROCESS_CREATION_MITIGATION_POLICY_FORCE_RELOCATE_IMAGES_ALWAYS_ON:
            if ((image_info->image_charact & IMAGE_FILE_RELOCS_STRIPPED) &&
                (image_info->contains_code ||
                 !(main_image_info.ImageFlags & IMAGE_FLAGS_ImageDynamicallyRelocated)))
                base = image_info->base;
            break;
        case PROCESS_CREATION_MITIGATION_POLICY_FORCE_RELOCATE_IMAGES_ALWAYS_ON_REQ_RELOCS:
            if (image_info->image_charact & IMAGE_FILE_RELOCS_STRIPPED)
                return STATUS_ILLEGAL_DLL_RELOCATION;
            break;
        case PROCESS_CREATION_MITIGATION_POLICY_FORCE_RELOCATE_IMAGES_ALWAYS_OFF:
            base = image_info->base;
            break;
        default:
            if ((image_info->image_charact & IMAGE_FILE_RELOCS_STRIPPED) ||
                !(image_info->dll_charact & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE) ||
                !(main_image_info.ImageFlags & IMAGE_FLAGS_ImageDynamicallyRelocated))
                base = image_info->base;
            break;
        }
    }
    if (base && (ULONG_PTR)base == base)
    {
        status = map_view( view_ret, wine_server_get_ptr( base ), size,
                           alloc_type, vprot, limit_low, limit_high, 0 );
        if (!status) return status;
    }

    /* then some appropriate address range */

    if (image_info->base < limit_4g)
    {
        ULONG_PTR end = min( limit_4g - 1, get_wow_user_space_limit() );
        if (limit_low < end && end < limit_high)
        {
            status = map_view( view_ret, NULL, size, 0, vprot, limit_low, end, 0 );
            if (!status) return status;
        }
    }

    /* then any suitable address */

    return map_view( view_ret, NULL, size, 0, vprot, limit_low, limit_high, 0 );
}


static __thread SIZE_T tls_map_image_size;
static __thread unsigned int tls_map_image_flags;

/***********************************************************************
 *             virtual_map_image
 *
 * Map a PE image section into memory.
 */
static NTSTATUS virtual_map_image( HANDLE mapping, void **addr_ptr, SIZE_T *size_ptr,
                                   ULONG_PTR limit_low, ULONG_PTR limit_high, ULONG alloc_type,
                                   struct pe_mapping_info *pe_mapping, USHORT machine,
                                   BOOL is_builtin, off_t offset)
{
    int unix_fd = -1, needs_close;
    int shared_fd = -1, shared_needs_close = 0;
    SIZE_T size = pe_mapping->image.map_size;
    SIZE_T req_size = *size_ptr ? *size_ptr : tls_map_image_size;
    unsigned int extra_flags = tls_map_image_flags | (alloc_type & SEC_NO_CHANGE);
    struct file_view *view;
    unsigned int status;
    sigset_t sigset;

    if (offset >= size)
        return STATUS_INVALID_PARAMETER;

    if (req_size)
    {
        req_size = ROUND_SIZE( 0, req_size, page_mask );
        if (!req_size || req_size > size - offset)
            return STATUS_INVALID_VIEW_SIZE;
    }

    if ((status = server_get_unix_fd( mapping, 0, &unix_fd, &needs_close, NULL, NULL )))
        return status;

    if (pe_mapping->shared_file &&
        ((status = server_get_unix_fd( pe_mapping->shared_file, FILE_READ_DATA|FILE_WRITE_DATA,
                                       &shared_fd, &shared_needs_close, NULL, NULL ))))
    {
        if (needs_close) close( unix_fd );
        return status;
    }

    if (!pe_mapping->image.map_addr &&
        (pe_mapping->image.image_flags & IMAGE_FLAGS_ImageDynamicallyRelocated))
    {
        SERVER_START_REQ( get_image_map_address )
        {
            req->handle = wine_server_obj_handle( mapping );
            if (!wine_server_call( req )) pe_mapping->image.map_addr = reply->addr;
        }
        SERVER_END_REQ;
    }

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    status = map_image_view( &view, &pe_mapping->image, size, limit_low, limit_high, alloc_type );
    if (status) goto done;

    status = map_image_into_view( view, &pe_mapping->nt_name, unix_fd, &pe_mapping->image,
                                  machine, shared_fd, needs_close );
    if (status == STATUS_SUCCESS)
    {
        if ((extra_flags & SEC_IMAGE_NO_EXECUTE) == SEC_IMAGE_NO_EXECUTE)
        {
            view->protect |= VPROT_NO_EXECUTE;
            set_page_vprot_bits( view->base, view->size, 0, VPROT_EXEC );
            mprotect_range( view->base, view->size, 0, 0 );
        }
        if (extra_flags & SEC_NO_CHANGE)
            view->protect |= SEC_NO_CHANGE;

        if (offset)
        {
            free_pages( view, view->base, offset );
            size -= offset;
        }
        if (req_size && req_size < size)
        {
            free_pages( view, (char *)view->base + req_size, size - req_size );
            size = req_size;
        }

        pe_mapping->image.base = wine_server_client_ptr( view->base );
        SERVER_START_REQ( map_image_view )
        {
            req->mapping = wine_server_obj_handle( mapping );
            req->base    = pe_mapping->image.base;
            req->size    = size;
            req->entry   = pe_mapping->image.entry_point;
            req->machine = pe_mapping->image.machine;
            req->offset  = offset;
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
    }
    if (NT_SUCCESS(status))
    {
        if (is_builtin && !offset && size == pe_mapping->image.map_size) add_builtin_module( view->base, NULL );
        *addr_ptr = view->base;
        *size_ptr = size;
        VIRTUAL_DEBUG_DUMP_VIEW( view );
    }
    else delete_view( view );

done:
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    if (needs_close) close( unix_fd );
    if (shared_needs_close) close( shared_fd );
    return status;
}


/***********************************************************************
 *             virtual_map_section
 *
 * Map a file section into memory.
 */
static unsigned int virtual_map_section( HANDLE handle, PVOID *addr_ptr, ULONG_PTR limit_low,
                                         ULONG_PTR limit_high, SIZE_T commit_size,
                                         const LARGE_INTEGER *offset_ptr, SIZE_T *size_ptr,
                                         ULONG alloc_type, ULONG protect, USHORT machine )
{
    unsigned int res;
    mem_size_t full_size;
    ACCESS_MASK access;
    SIZE_T size;
    struct pe_mapping_info *pe_mapping;
    void *base;
    int unix_handle = -1, needs_close;
    unsigned int vprot, sec_flags;
    struct file_view *view;
    LARGE_INTEGER offset;
    sigset_t sigset;

    switch(protect)
    {
    case PAGE_NOACCESS:
    case PAGE_READONLY:
    case PAGE_WRITECOPY:
        access = SECTION_MAP_READ;
        break;
    case PAGE_READWRITE:
        access = SECTION_MAP_WRITE;
        break;
    case PAGE_EXECUTE:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_WRITECOPY:
        access = SECTION_MAP_READ | SECTION_MAP_EXECUTE;
        break;
    case PAGE_EXECUTE_READWRITE:
        access = SECTION_MAP_WRITE | SECTION_MAP_EXECUTE;
        break;
    default:
        return STATUS_INVALID_PAGE_PROTECTION;
    }

    res = get_mapping_info( handle, access, &sec_flags, &full_size, &pe_mapping );
    if (res) return res;

    offset.QuadPart = offset_ptr ? offset_ptr->QuadPart : 0;

    if (pe_mapping)
    {
        SECTION_IMAGE_INFORMATION info;
        ULONG64 prev = 0;
        struct thread_data *data = get_thread_data();
        TEB64 *teb64 = get_teb64( data->teb );
        SIZE_T req_size = *size_ptr;
        BOOL no_execute = ((sec_flags & SEC_IMAGE_NO_EXECUTE) == SEC_IMAGE_NO_EXECUTE);

        if (no_execute && (protect & 0xf0))
        {
            free_pe_mapping_info( pe_mapping );
            return STATUS_SECTION_PROTECTION;
        }
        if (!req_size && full_size && full_size < pe_mapping->image.map_size)
            req_size = full_size;

        if (teb64)
        {
            prev = teb64->Tib.ArbitraryUserPointer;
            teb64->Tib.ArbitraryUserPointer = PtrToUlong(data->teb->Tib.ArbitraryUserPointer);
        }
        tls_map_image_size = req_size;
        tls_map_image_flags = sec_flags | (alloc_type & SEC_NO_CHANGE);
        if (no_execute)
        {
            res = virtual_map_image( handle, addr_ptr, size_ptr, limit_low, limit_high,
                                     alloc_type, pe_mapping, machine, FALSE, offset.QuadPart );
        }
        else
        {
            /* check if we can replace that mapping with the builtin */
            res = load_builtin( pe_mapping, machine, &info, addr_ptr, size_ptr,
                                limit_low, limit_high, offset.QuadPart );
            if (res == STATUS_IMAGE_ALREADY_LOADED)
                res = virtual_map_image( handle, addr_ptr, size_ptr, limit_low, limit_high,
                                         alloc_type, pe_mapping, machine, FALSE, offset.QuadPart );
        }
        tls_map_image_size = 0;
        tls_map_image_flags = 0;
        free_pe_mapping_info( pe_mapping );
        if (teb64) teb64->Tib.ArbitraryUserPointer = prev;
        return res;
    }

    base = *addr_ptr;
    if (offset.QuadPart >= full_size) return STATUS_INVALID_PARAMETER;
    if (*size_ptr)
    {
        size = *size_ptr;
        if (size > full_size - offset.QuadPart) return STATUS_INVALID_VIEW_SIZE;
    }
    else
    {
        size = full_size - offset.QuadPart;
        if (size != full_size - offset.QuadPart)  /* truncated */
        {
            WARN( "Files larger than 4Gb (%s) not supported on this platform\n",
                  wine_dbgstr_longlong(full_size) );
            return STATUS_INVALID_PARAMETER;
        }
    }
    if (!(size = ROUND_SIZE( 0, size, page_mask ))) return STATUS_INVALID_PARAMETER;  /* wrap-around */

    get_vprot_flags( protect, &vprot, FALSE );
    vprot |= sec_flags | (alloc_type & SEC_NO_CHANGE);
    if (!(sec_flags & SEC_RESERVE)) vprot |= VPROT_COMMITTED;

    if ((res = server_get_unix_fd( handle, 0, &unix_handle, &needs_close, NULL, NULL ))) return res;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    res = map_view( &view, base, size, alloc_type, vprot, limit_low, limit_high, 0 );
    if (res) goto done;

    TRACE( "handle=%p size=%lx offset=%s\n", handle, size, wine_dbgstr_longlong(offset.QuadPart) );
    res = map_file_into_view( view, unix_handle, 0, size, offset.QuadPart, vprot, needs_close );
    if (res == STATUS_SUCCESS)
    {
        /* file mappings must always be accessible */
        mprotect_range( view->base, view->size, vprot | VPROT_COMMITTED, 0 );

        SERVER_START_REQ( map_view )
        {
            req->mapping = wine_server_obj_handle( handle );
            req->access  = access;
            req->base    = wine_server_client_ptr( view->base );
            req->size    = size;
            req->start   = offset.QuadPart;
            res = wine_server_call( req );
        }
        SERVER_END_REQ;
    }
    else ERR( "mapping %p %lx %s failed\n", view->base, size, wine_dbgstr_longlong(offset.QuadPart) );

    if (NT_SUCCESS(res))
    {
        *addr_ptr = view->base;
        *size_ptr = size;
        VIRTUAL_DEBUG_DUMP_VIEW( view );
    }
    else delete_view( view );

done:
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    if (needs_close) close( unix_handle );
    return res;
}


/***********************************************************************
 *           virtual_init
 */
void virtual_init(void)
{
    void * const low_64k = (void *)0x10000;
    const struct preload_info **preload_info_ptr = dlsym( RTLD_DEFAULT, "wine_main_preload_info" );
    const struct preload_info *preload_info = preload_info_ptr ? *preload_info_ptr : NULL;
    pthread_mutexattr_t attr;

    pthread_key_create( &thread_data_key, NULL );
    pthread_mutexattr_init( &attr );
    pthread_mutexattr_settype( &attr, PTHREAD_MUTEX_RECURSIVE );
    pthread_mutex_init( &virtual_mutex, &attr );
    pthread_mutexattr_destroy( &attr );

#ifdef __aarch64__
    host_page_size = sysconf( _SC_PAGESIZE );
    host_page_mask = host_page_size - 1;
    TRACE( "host page size: %uk\n", (UINT)host_page_size / 1024 );
#endif
    host_addr_space_limit = get_host_addr_space_limit();
    TRACE( "host addr space limit: %p\n", host_addr_space_limit );

    mem_areas = anon_mmap_alloc( mem_areas_size * sizeof(*mem_areas), PROT_READ | PROT_WRITE );
    memcpy( mem_areas, initial_mem_areas, mem_areas_count * sizeof(*mem_areas) );

    if (preload_info) for (int i = 0; preload_info[i].size; i++)
    {
        void *addr = preload_info[i].addr;
        size_t size = preload_info[i].size;

        dos_space_start = min( dos_space_start, addr );
        if (addr < low_64k)
        {
            size -= (char *)low_64k - (char *)addr;
            addr = low_64k;
        }
        set_mem_area_state( addr, size, AREA_RESERVED );

        if (addr < high_range.start) low_range.end = max( (char *)low_range.end, (char *)addr + size );
    }
    else
    {
        reserve_area( low_range.start, low_range.end );
        if (!is_win64) reserve_area( high_range.start, high_range.end );
    }

    if (high_range.start > host_addr_space_limit)
        high_range.start = high_range.end = ROUND_ADDR( host_addr_space_limit, limit_4g - 1 );

#ifdef _WIN64
    pages_vprot_size = ((size_t)host_addr_space_limit >> page_shift >> pages_vprot_shift) + 1;
    pages_vprot = calloc( pages_vprot_size, sizeof(*pages_vprot) );
    assert( pages_vprot != NULL );
#else
    pages_vprot = anon_mmap_alloc( 1U << (32 - page_shift), PROT_READ | PROT_WRITE );
    assert( pages_vprot != MAP_FAILED );
#endif
    view_block_start = anon_mmap_alloc( view_block_size, PROT_READ | PROT_WRITE );
    view_block_end = view_block_start + view_block_size / sizeof(*view_block_start);
    assert( view_block_start != MAP_FAILED );

    write_exec_disallowed = is_write_exec_disallowed( view_block_start );
    wine_rb_init( &views_tree, compare_view );
    kernel_writewatch_init();
    get_pagemap_fd();
}


/***********************************************************************
 *           get_host_page_size
 */
UINT_PTR get_host_page_size(void)
{
    return host_page_size;
}


/***********************************************************************
 *           virtual_get_system_info
 */
void virtual_get_system_info( SYSTEM_BASIC_INFORMATION *info, BOOL wow64 )
{
#if defined(HAVE_SYSINFO) \
    && defined(HAVE_STRUCT_SYSINFO_TOTALRAM) && defined(HAVE_STRUCT_SYSINFO_MEM_UNIT)
    struct sysinfo sinfo;

    if (!sysinfo(&sinfo))
    {
        ULONG64 total = (ULONG64)sinfo.totalram * sinfo.mem_unit;
        info->MmHighestPhysicalPage = max(1, total / page_size);
    }
#elif defined(_SC_PHYS_PAGES)
    LONG64 phys_pages = sysconf( _SC_PHYS_PAGES );

    info->MmHighestPhysicalPage = max(1, phys_pages);
#else
    info->MmHighestPhysicalPage = 0x7fffffff / page_size;
#endif

    info->unknown                 = 0;
    info->KeMaximumIncrement      = 0;  /* FIXME */
    info->PageSize                = page_size;
    info->MmLowestPhysicalPage    = 1;
    info->MmNumberOfPhysicalPages = info->MmHighestPhysicalPage - info->MmLowestPhysicalPage;
    info->AllocationGranularity   = granularity_mask + 1;
    info->LowestUserAddress       = (void *)0x10000;
    info->ActiveProcessorsAffinityMask = get_system_affinity_mask();
    info->NumberOfProcessors      = cpu_count;
    if (wow64) info->HighestUserAddress = (char *)get_wow_user_space_limit() - 1;
    else info->HighestUserAddress = (char *)user_space_limit - 1;
}


/***********************************************************************
 *           virtual_map_builtin_module
 */
NTSTATUS virtual_map_builtin_module( HANDLE mapping, void **module, SIZE_T *size,
                                     SECTION_IMAGE_INFORMATION *info, ULONG_PTR limit_low,
                                     ULONG_PTR limit_high, WORD machine, BOOL prefer_native, off_t offset )
{
    mem_size_t full_size;
    unsigned int sec_flags;
    struct pe_mapping_info *pe_mapping;
    NTSTATUS status;

    if ((status = get_mapping_info( mapping, SECTION_MAP_READ, &sec_flags, &full_size, &pe_mapping )))
        return status;

    if (!pe_mapping) return STATUS_INVALID_PARAMETER;

    *module = NULL;
    *size = 0;

    if (!pe_mapping->image.wine_builtin) /* ignore non-builtins */
    {
        if (!pe_mapping->image.wine_fakedll)
            WARN_(module)( "%s found in WINEDLLPATH but not a builtin, ignoring\n",
                           debugstr_us(&pe_mapping->nt_name) );
        status = STATUS_DLL_NOT_FOUND;
    }
    else if (prefer_native && (pe_mapping->image.dll_charact & IMAGE_DLLCHARACTERISTICS_PREFER_NATIVE))
    {
        TRACE_(module)( "%s has prefer-native flag, ignoring builtin\n",
                        debugstr_us(&pe_mapping->nt_name) );
        status = STATUS_IMAGE_ALREADY_LOADED;
    }
    else
    {
        status = virtual_map_image( mapping, module, size, limit_low, limit_high, 0,
                                    pe_mapping, machine, TRUE, offset );
        virtual_fill_image_information( &pe_mapping->image, info );
    }

    free_pe_mapping_info( pe_mapping );
    return status;
}


/***********************************************************************
 *           virtual_map_main_module
 */
NTSTATUS virtual_map_main_module( HANDLE mapping, USHORT machine )
{
    unsigned int status;
    mem_size_t full_size;
    unsigned int sec_flags;
    struct pe_mapping_info *pe_mapping;
    SIZE_T size = 0;
    ULONG_PTR limit_high = 0;

    if ((status = get_mapping_info( mapping, SECTION_MAP_READ, &sec_flags, &full_size, &pe_mapping )))
        return status;

    if (!pe_mapping) return STATUS_INVALID_PARAMETER;

    if (!is_machine_64bit( pe_mapping->image.machine )) limit_high = (limit_2g - 1) & ~granularity_mask;
    main_module = NULL;

    /* check if we can replace that mapping with the builtin */
    status = load_builtin( pe_mapping, machine, &main_image_info, &main_module, &size, 0, limit_high, 0 );
    if (status == STATUS_IMAGE_ALREADY_LOADED)
    {
        status = virtual_map_image( mapping, &main_module, &size, 0, limit_high, 0,
                                    pe_mapping, machine, FALSE, 0 );
        virtual_fill_image_information( &pe_mapping->image, &main_image_info );
    }
    free_pe_mapping_info( pe_mapping );
    return status;
}


/***********************************************************************
 *           virtual_create_builtin_view
 */
NTSTATUS virtual_create_builtin_view( void *module, const UNICODE_STRING *nt_name,
                                      struct pe_image_info *info, void *so_handle )
{
    NTSTATUS status;
    sigset_t sigset;
    IMAGE_DOS_HEADER *dos = module;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((char *)dos + dos->e_lfanew);
    SIZE_T size = info->map_size;
    IMAGE_SECTION_HEADER *sec;
    struct file_view *view;
    void *base = wine_server_get_ptr( info->base );
    int i;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    status = create_view( &view, base, size, SEC_IMAGE | SEC_FILE | VPROT_SYSTEM |
                          VPROT_COMMITTED | VPROT_READ | VPROT_WRITECOPY | VPROT_EXEC );
    if (!status)
    {
        TRACE( "created %p-%p for %s\n", base, (char *)base + size, debugstr_us(nt_name) );

        /* The PE header is always read-only, no write, no execute. */
        set_page_vprot( base, page_size, VPROT_COMMITTED | VPROT_READ );

        sec = IMAGE_FIRST_SECTION( nt );
        for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
        {
            BYTE flags = VPROT_COMMITTED;

            if (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) flags |= VPROT_EXEC;
            if (sec[i].Characteristics & IMAGE_SCN_MEM_READ) flags |= VPROT_READ;
            if (sec[i].Characteristics & IMAGE_SCN_MEM_WRITE) flags |= VPROT_WRITE;
            set_page_vprot( (char *)base + sec[i].VirtualAddress, sec[i].Misc.VirtualSize, flags );
        }

        SERVER_START_REQ( map_builtin_view )
        {
            wine_server_add_data( req, info, sizeof(*info) );
            wine_server_add_data( req, nt_name->Buffer, nt_name->Length );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;

        if (!status)
        {
            add_builtin_module( view->base, so_handle );
            VIRTUAL_DEBUG_DUMP_VIEW( view );
            if (is_beyond_limit( base, size, working_set_limit )) working_set_limit = address_space_limit;
        }
        else delete_view( view );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    return status;
}


/***********************************************************************
 *           virtual_relocate_module
 */
NTSTATUS virtual_relocate_module( void *module )
{
    char *ptr = module;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(ptr + ((IMAGE_DOS_HEADER *)module)->e_lfanew);
    IMAGE_DATA_DIRECTORY *relocs;
    IMAGE_BASE_RELOCATION *rel, *end;
    IMAGE_SECTION_HEADER *sec;
    ULONG total_size = ROUND_SIZE( 0, nt->OptionalHeader.SizeOfImage, page_mask );
    ULONG *protect_old, i;
    ULONG_PTR image_base;
    INT_PTR delta;

    if (nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        image_base = ((const IMAGE_NT_HEADERS64 *)nt)->OptionalHeader.ImageBase;
    else
        image_base = ((const IMAGE_NT_HEADERS32 *)nt)->OptionalHeader.ImageBase;


    if (!(delta = (ULONG_PTR)module - image_base)) return STATUS_SUCCESS;

    if (nt->FileHeader.Characteristics & IMAGE_FILE_RELOCS_STRIPPED)
    {
        ERR( "Need to relocate module from %p to %p, but relocation records are stripped\n",
             (void *)image_base, module );
        return STATUS_CONFLICTING_ADDRESSES;
    }

    TRACE( "%p -> %p\n", (void *)image_base, module );

    if (!(relocs = get_data_dir( nt, total_size, IMAGE_DIRECTORY_ENTRY_BASERELOC ))) return STATUS_SUCCESS;

    if (!(protect_old = malloc( nt->FileHeader.NumberOfSections * sizeof(*protect_old ))))
        return STATUS_NO_MEMORY;

    sec = IMAGE_FIRST_SECTION( nt );
    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        void *addr = (char *)module + sec[i].VirtualAddress;
        SIZE_T size = sec[i].SizeOfRawData;
        NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, PAGE_READWRITE, &protect_old[i] );
    }


    rel = (IMAGE_BASE_RELOCATION *)((char *)module + relocs->VirtualAddress);
    end = (IMAGE_BASE_RELOCATION *)((char *)rel + relocs->Size);

    while (rel && rel < end - 1 && rel->SizeOfBlock && rel->VirtualAddress < total_size)
        rel = process_relocation_block( (char *)module + rel->VirtualAddress, rel, delta );

    for (i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        void *addr = (char *)module + sec[i].VirtualAddress;
        SIZE_T size = sec[i].SizeOfRawData;
        NtProtectVirtualMemory( NtCurrentProcess(), &addr, &size, protect_old[i], &protect_old[i] );
    }
    free( protect_old );
    return STATUS_SUCCESS;
}


/* set some initial values in a new TEB */
static void init_teb( struct thread_data *data, void *ptr )
{
    TEB *teb = ptr;

#ifdef _WIN64
    if (wow_peb)
    {
        TEB32 *teb32 = (TEB32 *)((char *)ptr + teb_offset);

        teb32->Peb = PtrToUlong( wow_peb );
        teb32->Tib.Self = PtrToUlong( teb32 );
        teb32->Tib.ExceptionList = ~0u;
        teb32->Tib.FiberData = 0x1e00;
        teb32->ClientId.UniqueProcess = pid;
        teb32->ClientId.UniqueThread  = data->tid;
        teb32->ActivationContextStackPointer = PtrToUlong( &teb32->ActivationContextStack );
        teb32->ActivationContextStack.FrameListCache.Flink =
            teb32->ActivationContextStack.FrameListCache.Blink =
                PtrToUlong( &teb32->ActivationContextStack.FrameListCache );
        teb32->StaticUnicodeString.Buffer = PtrToUlong( teb32->StaticUnicodeBuffer );
        teb32->StaticUnicodeString.MaximumLength = sizeof( teb32->StaticUnicodeBuffer );
        teb32->RealClientId  = teb32->ClientId;
        teb32->GdiBatchCount = PtrToUlong( teb );
        teb32->WowTebOffset  = -teb_offset;
        teb->Tib.ExceptionList = (void *)teb32;
        teb->WowTebOffset = teb_offset;
    }
#else
    if (wow_peb)
    {
        TEB64 *teb64 = ptr;

        teb = (TEB *)((char *)ptr + teb_offset);
        teb64->Peb = PtrToUlong( wow_peb );
        teb64->Tib.Self = PtrToUlong( teb64 );
        teb64->Tib.ExceptionList = PtrToUlong( teb );
        teb64->Tib.FiberData = 0x1e00;
        teb64->ClientId.UniqueProcess = pid;
        teb64->ClientId.UniqueThread  = data->tid;
        teb64->ActivationContextStackPointer = PtrToUlong( &teb64->ActivationContextStack );
        teb64->ActivationContextStack.FrameListCache.Flink =
            teb64->ActivationContextStack.FrameListCache.Blink =
                PtrToUlong( &teb64->ActivationContextStack.FrameListCache );
        teb64->StaticUnicodeString.Buffer = PtrToUlong( teb64->StaticUnicodeBuffer );
        teb64->StaticUnicodeString.MaximumLength = sizeof( teb64->StaticUnicodeBuffer );
        teb64->TlsSlots[WOW64_TLS_FILESYSREDIR] = data->filesys_redir;
        teb64->RealClientId = teb64->ClientId;
        teb64->WowTebOffset = teb_offset;
        teb->GdiBatchCount = PtrToUlong( teb64 );
        teb->WowTebOffset  = -teb_offset;
    }
    teb->Tib.ExceptionList = (void *)~0u;
#endif
    teb->Peb = peb;
    teb->Tib.Self = &teb->Tib;
    teb->Tib.StackBase = (void *)~0ul;
    teb->Tib.FiberData = (void *)0x1e00;
    teb->ClientId = make_client_id( pid, data->tid );
    teb->ActivationContextStackPointer = &teb->ActivationContextStack;
    InitializeListHead( &teb->ActivationContextStack.FrameListCache );
    teb->StaticUnicodeString.Buffer = teb->StaticUnicodeBuffer;
    teb->StaticUnicodeString.MaximumLength = sizeof(teb->StaticUnicodeBuffer);
    teb->RealClientId = teb->ClientId;
    data->teb = teb;
    list_add_head( &teb_list, &data->entry );
}

static struct thread_data *init_thread_data( void *ptr )
{
    struct thread_data *data = ptr;
    data->request_fd = -1;
    data->reply_fd   = -1;
    data->wait_fd[0] = -1;
    data->wait_fd[1] = -1;
    data->alert_fd   = -1;
#ifdef VALGRIND_STACK_REGISTER
    VALGRIND_STACK_REGISTER( (char *)data + signal_stack_mask + 1, (char *)data + kernel_stack_size );
#endif
    return data;
}

/* enable use of a large address space when allowed by the application */
static void set_large_address_space(void)
{
    if (is_machine_64bit( main_image_info.Machine )) return;

    if (main_image_info.Machine == IMAGE_FILE_MACHINE_I386)
    {
        /* reserve the DOS area, and make it accessible (except the low 64K)
         * to hide bugs in broken apps like Excel 2003 */
        char *end, *start = address_space_start;  /* low 64K */
        address_space_start = (void *)0x110000;
        end = min( address_space_start, main_module );
        if (end > start) map_fixed_area( start, end - start, PROT_READ | PROT_WRITE );
    }

    if (is_win64)
    {
        if (main_image_info.ImageCharacteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE)
        {
            user_space_wow_limit = limit_4g - 1;
            /* block a bit of top memory: some apps break if the entire high 2G is available */
            set_mem_area_state( (void *)0xfffe0000, 0x20000, AREA_BLOCKED );
        }
        else
        {
            user_space_wow_limit = limit_2g - 1;
            set_mem_area_state( (void *)0x7fff0000, 0x10000, AREA_BLOCKED );
        }
    }
    else if (!(main_image_info.ImageCharacteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE))
    {
        reserve_area( (void *)limit_2g, host_addr_space_limit );
        return;
    }
    user_space_limit = working_set_limit = address_space_limit;
}

/* initialize DEP flags */
static void set_data_execution_prevention(void)
{
    ULONG flags = MEM_EXECUTE_OPTION_DISABLE | MEM_EXECUTE_OPTION_PERMANENT;

    if (is_machine_64bit( main_image_info.Machine )) return;  /* DEP is always enabled on 64-bit */

    if (!(mitigation_options[0] & PROCESS_CREATION_MITIGATION_POLICY_DEP_ENABLE)) return;
    if (!(mitigation_options[0] & PROCESS_CREATION_MITIGATION_POLICY_DEP_ATL_THUNK_ENABLE))
        flags |= MEM_EXECUTE_OPTION_DISABLE_THUNK_EMULATION;

    NtSetInformationProcess( GetCurrentProcess(), ProcessExecuteFlags, &flags, sizeof(flags) );
}

/* randomize address space layout after the main exe is loaded */
static void randomize_address_space(void)
{
    UINT random[2];
    UINT_PTR offset;

    switch (mitigation_options[0] & PROCESS_CREATION_MITIGATION_POLICY_BOTTOM_UP_ASLR_MASK)
    {
    case PROCESS_CREATION_MITIGATION_POLICY_BOTTOM_UP_ASLR_ALWAYS_OFF:
        return;
    case PROCESS_CREATION_MITIGATION_POLICY_BOTTOM_UP_ASLR_ALWAYS_ON:
        break;
    default:
        if (main_image_info.ImageCharacteristics & IMAGE_FILE_RELOCS_STRIPPED) return;
        if (!(main_image_info.DllCharacteristics & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE)) return;
        break;
    }

    get_random( random, sizeof(random) );

    /* randomize low range */

    offset = random[0] >> 8;
    switch (mitigation_options[0] & PROCESS_CREATION_MITIGATION_POLICY_HIGH_ENTROPY_ASLR_MASK)
    {
    default:
        if (!(main_image_info.DllCharacteristics & IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA)) break;
        /* fall through */
    case PROCESS_CREATION_MITIGATION_POLICY_HIGH_ENTROPY_ASLR_ALWAYS_ON:
        if (is_machine_64bit( main_image_info.Machine )) offset = limit_4g + ((ULONG_PTR)random[0] << 8);
        break;
    case PROCESS_CREATION_MITIGATION_POLICY_HIGH_ENTROPY_ASLR_ALWAYS_OFF:
        break;
    }
    offset &= (ULONG_PTR)host_addr_space_limit >> 2;
    low_range.start = (char *)address_space_start + (offset & ~granularity_mask);
    low_range.end = max( low_range.start, low_range.end );

    /* randomize high range */

    if (is_win64)
    {
        offset = random[1];
        top_down_wow_offset = (random[1] >> 8) & ~granularity_mask;
    }
    else offset = random[1] >> 8;

    high_range.end = (char *)high_range.end - (offset & ~granularity_mask);
    high_range.start = min( high_range.start, high_range.end );
    TRACE( "low %p high %p\n", low_range.start, high_range.end );
}


/***********************************************************************
 *           virtual_alloc_first_thread_data
 */
struct thread_data *virtual_alloc_first_thread_data(void)
{
    unsigned int status;
    struct thread_data *thread_data;
    struct file_view *view;
    size_t size = signal_stack_mask + 1 + kernel_stack_size;
    void *ptr;

    /* reserve space for shared user data */
    status = map_view( &view, user_shared_data, page_size, 0,
                       VPROT_READ | VPROT_COMMITTED | VPROT_USER_SHARED_DATA, 0, 0, 0 );
    if (status)
    {
        ERR( "wine: failed to map the shared user data: %08x\n", status );
        exit(1);
    }

    ptr = map_anon_area( size, PROT_READ | PROT_WRITE, granularity_mask );
    assert( ptr != MAP_FAILED );
    status = create_view( &view, ptr, size, VPROT_READ | VPROT_WRITE | VPROT_COMMITTED );
    assert( !status );
    VIRTUAL_DEBUG_DUMP_VIEW( view );

    thread_data = init_thread_data( view->base );
    pthread_setspecific( thread_data_key, thread_data );
    return thread_data;
}


/***********************************************************************
 *           virtual_alloc_first_teb
 */
void virtual_alloc_first_teb(void)
{
    void *ptr;
    unsigned int status;
    struct file_view *view;
    struct thread_data *data = get_thread_data();

    set_large_address_space();
    set_data_execution_prevention();
    randomize_address_space();

    teb_block_size = ROUND_SIZE( 0, sizeof(TEB), page_mask );
    if (is_wow64()) teb_block_size += ROUND_SIZE( 0, sizeof(WOW_TEB), page_mask );
    teb_block_size += page_size;  /* for debug info */

    status = map_view( &view, NULL, 16 * teb_block_size, 0, VPROT_READ | VPROT_WRITE,
                       0, user_space_wow_limit & ~granularity_mask, 0 );
    assert( !status );
    teb_block = view->base;
    teb_block_pos = 14;
    ptr = (char *)teb_block + 14 * teb_block_size;
    peb = (PEB *)((char *)ptr + teb_block_size);
    if (is_wow64())
    {
#ifdef _WIN64
        wow_peb = (PEB32 *)((char *)peb + page_size);
#else
        wow_peb = (PEB64 *)peb;
        peb = (PEB *)((char *)peb + page_size);
#endif
    }
    set_protection( view, ptr, 2 * teb_block_size, PAGE_READWRITE );

    if (arm64ec_view) peb->EcCodeBitMap = arm64ec_view->base;
    init_teb( data, ptr );
    VIRTUAL_DEBUG_DUMP_VIEW( view );
}


/***********************************************************************
 *           virtual_alloc_teb
 */
NTSTATUS virtual_alloc_teb( struct thread_data *data )
{
    sigset_t sigset;
    void *ptr;
    SIZE_T size;
    NTSTATUS status = STATUS_SUCCESS;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (next_free_teb)
    {
        ptr = next_free_teb;
        next_free_teb = *(void **)ptr;
        memset( ptr, 0, teb_block_size );
    }
    else
    {
        if (!teb_block_pos)
        {
            struct file_view *view;

            if ((status = map_view( &view, NULL, 32 * teb_block_size, 0, VPROT_READ | VPROT_WRITE,
                                    0, user_space_wow_limit & ~granularity_mask, 0 )))
            {
                server_leave_uninterrupted_section( &virtual_mutex, &sigset );
                return status;
            }
            teb_block = view->base;
            teb_block_pos = 32;
        }
        ptr = ((char *)teb_block + --teb_block_pos * teb_block_size);
        size = teb_block_size;
        NtAllocateVirtualMemory( NtCurrentProcess(), (void **)&ptr, 0, &size,
                                 MEM_COMMIT, PAGE_READWRITE );
    }
    init_teb( data, ptr );

    if ((status = signal_alloc_thread( data->teb )))
    {
        *(void **)ptr = next_free_teb;
        next_free_teb = ptr;
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


/***********************************************************************
 *           virtual_alloc_thread_data
 */
struct thread_data *virtual_alloc_thread_data(void)
{
    NTSTATUS status;
    sigset_t sigset;
    struct file_view *view;
    struct thread_data *data = NULL;
    SIZE_T size = signal_stack_mask + 1 + kernel_stack_size;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    status = map_view( &view, NULL, size, 0, VPROT_READ | VPROT_WRITE | VPROT_COMMITTED, limit_4g, 0, 0 );
    if (!status)
    {
        data = init_thread_data( view->base );
        VIRTUAL_DEBUG_DUMP_VIEW( view );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return data;
}


/***********************************************************************
 *           virtual_free_thread_data
 */
void virtual_free_thread_data( struct thread_data *data )
{
    TEB *teb;
    void *ptr;
    SIZE_T size;
    sigset_t sigset;
    WOW_TEB *wow_teb;

    if (process_exiting) return;

    if (!(teb = data->teb)) goto done;

    if (teb->DeallocationStack)
    {
        size = 0;
        NtFreeVirtualMemory( GetCurrentProcess(), &teb->DeallocationStack, &size, MEM_RELEASE );
    }
#ifdef __aarch64__
    if (teb->ChpeV2CpuAreaInfo)
    {
        size = 0;
        NtFreeVirtualMemory( GetCurrentProcess(), (void **)&teb->ChpeV2CpuAreaInfo, &size, MEM_RELEASE );
    }
#endif
    if ((wow_teb = get_wow_teb( teb )) && (ptr = ULongToPtr( wow_teb->DeallocationStack )))
    {
        size = 0;
        NtFreeVirtualMemory( GetCurrentProcess(), &ptr, &size, MEM_RELEASE );
    }

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    signal_free_thread( teb );
    list_remove( &data->entry );
    ptr = teb;
    if (is_old_wow64()) ptr = (char *)ptr - teb_offset;
    *(void **)ptr = next_free_teb;
    next_free_teb = ptr;
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

 done:
    size = 0;
    ptr = data;
    NtFreeVirtualMemory( GetCurrentProcess(), &ptr, &size, MEM_RELEASE );
}


/* LDT support */

#if defined(__i386__) || defined(__x86_64__)

static struct ldt_bits *ldt_copy;

UINT ldt_bitmap[LDT_SIZE / 32] = { ~0u };

/***********************************************************************
 *           ldt_update_entry
 */
WORD ldt_update_entry( WORD sel, LDT_ENTRY entry )
{
    unsigned int index = sel >> 3;

    if (!ldt_copy)
    {
        struct file_view *view;

        if (map_view( &view, NULL, sizeof(ldt_copy[0]) * LDT_SIZE, MEM_TOP_DOWN,
                      VPROT_COMMITTED | VPROT_READ | VPROT_WRITE,
                      is_win64 ? limit_2g : 0, limit_4g, 0 )) return 0;
        ldt_copy = view->base;
        if (is_win64) wow_peb->SpareUlongs[0] = PtrToUlong( ldt_copy );
        else peb->SpareUlongs[0] = PtrToUlong( ldt_copy );
    }

    ldt_set_entry( sel, entry );
    ldt_copy[index].base        = ldt_get_base( entry );
    ldt_copy[index].limit       = entry.LimitLow | (entry.HighWord.Bits.LimitHi << 16);
    ldt_copy[index].type        = entry.HighWord.Bits.Type;
    ldt_copy[index].granularity = entry.HighWord.Bits.Granularity;
    ldt_copy[index].default_big = entry.HighWord.Bits.Default_Big;
    ldt_bitmap[index / 32] |= 1u << (index & 31);
    return sel;
}

/***********************************************************************
 *           ldt_get_entry
 */
NTSTATUS ldt_get_entry( WORD sel, CLIENT_ID client_id, LDT_ENTRY *entry )
{
    NTSTATUS status = STATUS_SUCCESS;
    struct ldt_bits bits = { 0 };
    unsigned int idx = sel >> 3;

    if (HandleToULong(client_id.UniqueProcess) == pid)
    {
        if (ldt_copy) bits = ldt_copy[idx];
    }
    else
    {
        OBJECT_ATTRIBUTES attr = { sizeof(attr) };
        HANDLE process;
        ULONG ptr = 0;
        PEB32 *peb32 = NULL;

        if ((status = NtOpenProcess( &process, PROCESS_ALL_ACCESS, &attr, &client_id ))) return status;

        if (!is_win64)
        {
            PROCESS_BASIC_INFORMATION pbi;

            NtQueryInformationProcess( process, ProcessBasicInformation, &pbi, sizeof(pbi), NULL );
            peb32 = (PEB32 *)pbi.PebBaseAddress;
        }
        else NtQueryInformationProcess( process, ProcessWow64Information, &peb32, sizeof(peb32), NULL );

        if (!NtReadVirtualMemory( process, &peb32->SpareUlongs[0], &ptr, sizeof(ptr), NULL ) && ptr)
        {
            struct ldt_bits *ldt = ULongToPtr( ptr );
            NtReadVirtualMemory( process, &ldt[idx], &bits, sizeof(bits), NULL );
        }
        NtClose( process );
    }

    if (bits.base || bits.limit || bits.type) *entry = ldt_make_entry( bits );
    else status = STATUS_UNSUCCESSFUL;

    return status;
}

/******************************************************************************
 *           NtSetLdtEntries   (NTDLL.@)
 *           ZwSetLdtEntries   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetLdtEntries( ULONG sel1, ULONG entry1_low, ULONG entry1_high, ULONG sel2, ULONG entry2_low, ULONG entry2_high )
{
    sigset_t sigset;
    union { LDT_ENTRY entry; ULONG ul[2]; } entry;

    if (is_win64 && !is_wow64()) return STATUS_NOT_IMPLEMENTED;
    if (sel1 >> 16 || sel2 >> 16) return STATUS_INVALID_LDT_DESCRIPTOR;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (sel1)
    {
        entry.ul[0] = entry1_low;
        entry.ul[1] = entry1_high;
        ldt_update_entry( sel1, entry.entry );
    }
    if (sel2)
    {
        entry.ul[0] = entry2_low;
        entry.ul[1] = entry2_high;
        ldt_update_entry( sel2, entry.entry );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return STATUS_SUCCESS;
}

#else /* defined(__i386__) || defined(__x86_64__) */

/******************************************************************************
 *           NtSetLdtEntries   (NTDLL.@)
 *           ZwSetLdtEntries   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetLdtEntries( ULONG sel1, ULONG entry1_low, ULONG entry1_high, ULONG sel2, ULONG entry2_low, ULONG entry2_high )
{
    return STATUS_NOT_IMPLEMENTED;
}

#endif /* defined(__i386__) || defined(__x86_64__) */


/***********************************************************************
 *           virtual_clear_tls_index
 */
NTSTATUS virtual_clear_tls_index( ULONG index )
{
    struct thread_data *data;
    sigset_t sigset;

    if (index < TLS_MINIMUM_AVAILABLE)
    {
        server_enter_uninterrupted_section( &virtual_mutex, &sigset );
        LIST_FOR_EACH_ENTRY( data, &teb_list, struct thread_data, entry )
        {
            TEB *teb = data->teb;
#ifdef _WIN64
            WOW_TEB *wow_teb = get_wow_teb( teb );
            if (wow_teb) wow_teb->TlsSlots[index] = 0;
            else
#endif
            teb->TlsSlots[index] = 0;
        }
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    }
    else
    {
        index -= TLS_MINIMUM_AVAILABLE;
        if (index >= 8 * sizeof(peb->TlsExpansionBitmapBits)) return STATUS_INVALID_PARAMETER;

        server_enter_uninterrupted_section( &virtual_mutex, &sigset );
        LIST_FOR_EACH_ENTRY( data, &teb_list, struct thread_data, entry )
        {
            TEB *teb = data->teb;
#ifdef _WIN64
            WOW_TEB *wow_teb = get_wow_teb( teb );
            if (wow_teb)
            {
                if (wow_teb->TlsExpansionSlots)
                    ((ULONG *)ULongToPtr( wow_teb->TlsExpansionSlots ))[index] = 0;
            }
            else
#endif
            if (teb->TlsExpansionSlots) teb->TlsExpansionSlots[index] = 0;
        }
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    }
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           virtual_alloc_thread_stack
 */
NTSTATUS virtual_alloc_thread_stack( INITIAL_TEB *stack, ULONG_PTR limit_low, ULONG_PTR limit_high,
                                     SIZE_T reserve_size, SIZE_T commit_size, BOOL guard_page )
{
    struct file_view *view;
    NTSTATUS status;
    sigset_t sigset;
    SIZE_T size, commit, guard;

    if (!reserve_size) reserve_size = main_image_info.MaximumStackSize;
    if (!commit_size) commit_size = main_image_info.CommittedStackSize;

    size = max( reserve_size, commit_size );
    if (size < 1024 * 1024) size = 1024 * 1024;
    size = ROUND_SIZE( 0, size, granularity_mask );

    commit = ROUND_SIZE( 0, commit_size, page_mask );
    if (guard_page && commit < 2 * host_page_size) commit = 2 * host_page_size;
    if (commit > size) commit = size;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    status = map_view( &view, NULL, size, 0, VPROT_READ | VPROT_WRITE,
                       limit_low, limit_high, 0 );
    if (status != STATUS_SUCCESS) goto done;

#ifdef VALGRIND_STACK_REGISTER
    VALGRIND_STACK_REGISTER( view->base, (char *)view->base + view->size );
#endif

    if (guard_page)
    {
        char *commit_base = (char *)view->base + view->size - commit;
        guard = min( host_page_size, view->size - commit );

        if (!alloc_pages_vprot( commit_base - guard, commit + guard ))
        {
            delete_view( view );
            status = STATUS_NO_MEMORY;
            goto done;
        }
        set_page_vprot( commit_base, commit, VPROT_READ | VPROT_WRITE | VPROT_COMMITTED );
        mprotect_range( commit_base, commit, 0, 0 );
        if (guard)
        {
            set_page_vprot( commit_base - guard, guard,
                            VPROT_READ | VPROT_WRITE | VPROT_COMMITTED | VPROT_GUARD );
            mprotect_range( commit_base - guard, guard, 0, 0 );
        }
        stack->StackLimit = commit_base;
    }
    else
    {
        if (!alloc_pages_vprot( view->base, view->size ))
        {
            delete_view( view );
            status = STATUS_NO_MEMORY;
            goto done;
        }
        set_page_vprot( view->base, view->size, VPROT_READ | VPROT_WRITE | VPROT_COMMITTED );
        mprotect_range( view->base, view->size, 0, 0 );
        stack->StackLimit = view->base;
    }
    VIRTUAL_DEBUG_DUMP_VIEW( view );

    /* note: limit is lower than base since the stack grows down */
    stack->OldStackBase = 0;
    stack->OldStackLimit = 0;
    stack->DeallocationStack = view->base;
    stack->StackBase = (char *)view->base + view->size;
done:
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


static const WCHAR shared_data_nameW[] = {'\\','K','e','r','n','e','l','O','b','j','e','c','t','s',
                                          '\\','_','_','w','i','n','e','_','u','s','e','r','_','s','h','a','r','e','d','_','d','a','t','a',0};

/***********************************************************************
 *           virtual_map_user_shared_data
 */
void virtual_map_user_shared_data(void)
{
    UNICODE_STRING name_str = RTL_CONSTANT_STRING( shared_data_nameW );
    OBJECT_ATTRIBUTES attr = { sizeof(attr), 0, &name_str };
    unsigned int status;
    HANDLE section;
    int res, fd, needs_close;

    if ((status = NtOpenSection( &section, SECTION_ALL_ACCESS, &attr )))
    {
        ERR( "failed to open the USD section: %08x\n", status );
        exit(1);
    }
    if ((res = server_get_unix_fd( section, 0, &fd, &needs_close, NULL, NULL )) ||
        (user_shared_data != mmap( user_shared_data, page_size, PROT_READ, MAP_SHARED|MAP_FIXED, fd, 0 )))
    {
        ERR( "failed to remap the process USD: %d\n", res );
        exit(1);
    }
    if (needs_close) close( fd );
    NtClose( section );
}


/******************************************************************
 *		virtual_init_user_shared_data
 *
 * Initialize user shared data before running wineboot.
 */
void virtual_init_user_shared_data(void)
{
    static const WCHAR default_sysrootW[] = {'C',':','\\','w','i','n','d','o','w','s',0};
    UNICODE_STRING name_str = RTL_CONSTANT_STRING( shared_data_nameW );
    OBJECT_ATTRIBUTES attr = { sizeof(attr), 0, &name_str };
    SYSTEM_BASIC_INFORMATION info;
    KUSER_SHARED_DATA *data;
    unsigned int status;
    HANDLE section;
    ULONG cookie = 0;
    int res, fd, needs_close;

    if ((status = NtOpenSection( &section, SECTION_ALL_ACCESS, &attr )))
    {
        ERR( "failed to open the USD section: %08x\n", status );
        exit(1);
    }
    if ((res = server_get_unix_fd( section, 0, &fd, &needs_close, NULL, NULL )) ||
        (data = mmap( NULL, sizeof(*data), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0 )) == MAP_FAILED)
    {
        ERR( "failed to remap the process USD: %d\n", res );
        exit(1);
    }
    if (needs_close) close( fd );
    NtClose( section );

    virtual_get_system_info( &info, FALSE );

    if (!data->NtSystemRoot[0])
        memcpy( data->NtSystemRoot, default_sysrootW, sizeof(default_sysrootW) );
    data->ImageNumberLow          = native_machine;
    data->ImageNumberHigh         = native_machine;
    data->TickCountMultiplier     = 1 << 24;
    data->TimeZoneId              = 1; /* TIME_ZONE_ID_STANDARD */
    data->TimeZoneBiasStamp       = 1;
    data->LargePageMinimum        = 2 * 1024 * 1024;
    data->BootId                  = 1;
    data->CyclesPerYield          = 100;
    data->QpcFrequency            = 10000000;
    data->SystemCall              = 1;
    data->NumberOfPhysicalPages   = info.MmNumberOfPhysicalPages;
    data->NXSupportPolicy         = NX_SUPPORT_POLICY_OPTIN;
    data->SharedDataFlags        |= 0x22; /* DbgElevationEnabled | DbgDynProcessorEnabled */
    data->ActiveProcessorCount    = cpu_count;
    data->UnparkedProcessorCount  = cpu_count;
    data->ActiveGroupCount        = 1;
    data->ActiveProcessorAffinity = (cpu_count >= 32) ? ~0u : ((1u << cpu_count) - 1);
    data->QpcSystemTimeIncrement    = 1;
    data->QpcInterruptTimeIncrement = 1;

    if ((fd = open( "/dev/urandom", O_RDONLY )) != -1)
    {
        if (read( fd, &cookie, sizeof(cookie) ) != sizeof(cookie)) cookie = 0;
        close( fd );
    }
    data->Cookie = cookie ? cookie : 0x5a3c9e17;

    switch (native_machine)
    {
    case IMAGE_FILE_MACHINE_I386:  data->NativeProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL; break;
    case IMAGE_FILE_MACHINE_AMD64: data->NativeProcessorArchitecture = PROCESSOR_ARCHITECTURE_AMD64; break;
    case IMAGE_FILE_MACHINE_ARMNT: data->NativeProcessorArchitecture = PROCESSOR_ARCHITECTURE_ARM; break;
    case IMAGE_FILE_MACHINE_ARM64: data->NativeProcessorArchitecture = PROCESSOR_ARCHITECTURE_ARM64; break;
    }

    init_shared_data_cpuinfo( data );
    munmap( data, sizeof(*data) );
}


struct thread_stack_info
{
    char  *start;
    char  *limit;
    char  *end;
    SIZE_T guaranteed;
    BOOL   is_wow;
};

/***********************************************************************
 *           is_inside_thread_stack
 */
static BOOL is_inside_thread_stack( struct thread_data *data, void *ptr, struct thread_stack_info *stack )
{
    TEB *teb;
    WOW_TEB *wow_teb;
    size_t min_guaranteed = max( page_size * (is_win64 ? 2 : 1), host_page_size );

    if (!(teb = data->teb)) return FALSE;
    stack->start = teb->DeallocationStack;
    stack->limit = teb->Tib.StackLimit;
    stack->end   = teb->Tib.StackBase;
    stack->guaranteed = max( teb->GuaranteedStackBytes, min_guaranteed );
    stack->is_wow = FALSE;
    if ((char *)ptr > stack->start && (char *)ptr <= stack->end) return TRUE;

    if (!(wow_teb = get_wow_teb( teb ))) return FALSE;
    stack->start = ULongToPtr( wow_teb->DeallocationStack );
    stack->limit = ULongToPtr( wow_teb->Tib.StackLimit );
    stack->end   = ULongToPtr( wow_teb->Tib.StackBase );
    stack->guaranteed = max( wow_teb->GuaranteedStackBytes, min_guaranteed );
    stack->is_wow = TRUE;
    return ((char *)ptr > stack->start && (char *)ptr <= stack->end);
}


static void update_stack_limit_for_guard( void *base, SIZE_T size )
{
    struct thread_data *data = get_thread_data();
    struct thread_stack_info stack_info;
    char *end = (char *)base + size;

    if (!data || !is_inside_thread_stack( data, base, &stack_info )) return;
    if (end > stack_info.end) end = stack_info.end;
    if (end > stack_info.limit)
    {
        if (stack_info.is_wow)
        {
            WOW_TEB *wow_teb = get_wow_teb( data->teb );
            wow_teb->Tib.StackLimit = PtrToUlong( end );
        }
        else data->teb->Tib.StackLimit = end;
    }
}

/***********************************************************************
 *           grow_thread_stack
 */
static NTSTATUS grow_thread_stack( struct thread_data *data, char *page, struct thread_stack_info *stack_info )
{
    NTSTATUS ret = 0;
    BYTE vprot = VPROT_READ | VPROT_WRITE | VPROT_COMMITTED;

    if (page >= stack_info->start + host_page_size + stack_info->guaranteed)
    {
        alloc_pages_vprot( page - host_page_size, host_page_size * 2 );
        set_page_vprot( page, host_page_size, vprot );
        set_page_vprot( page - host_page_size, host_page_size, vprot | VPROT_GUARD );
        mprotect_range( page - host_page_size, host_page_size * 2, 0, 0 );
    }
    else  /* inside guaranteed space -> overflow exception */
    {
        page = stack_info->start + host_page_size;
        alloc_pages_vprot( page, stack_info->guaranteed );
        set_page_vprot( page, stack_info->guaranteed, vprot );
        mprotect_range( page, stack_info->guaranteed, 0, 0 );
        ret = STATUS_STACK_OVERFLOW;
    }
    if (stack_info->is_wow)
    {
        WOW_TEB *wow_teb = get_wow_teb( data->teb );
        wow_teb->Tib.StackLimit = PtrToUlong( page );
    }
    else data->teb->Tib.StackLimit = page;
    return ret;
}


/***********************************************************************
 *           virtual_handle_fault
 */
NTSTATUS virtual_handle_fault( struct thread_data *data, EXCEPTION_RECORD *rec, void *stack )
{
    NTSTATUS ret = STATUS_ACCESS_VIOLATION;
    ULONG_PTR err = rec->ExceptionInformation[0];
    void *addr = (void *)rec->ExceptionInformation[1];
    char *page = ROUND_ADDR( addr, host_page_mask );
    BYTE vprot;

    mutex_lock( &virtual_mutex );  /* no need for signal masking inside signal handler */
    vprot = get_host_page_vprot( page );

#if defined(__APPLE__) && defined(__x86_64__)
    /* Rosetta on Apple Silicon misreports certain write faults as read faults. */
    if (err == EXCEPTION_READ_FAULT && (get_unix_prot( vprot ) & PROT_READ))
    {
        WARN( "treating read fault in a readable page as a write fault, addr %p\n", addr );
        err = EXCEPTION_WRITE_FAULT;
    }
#endif

    if (!is_inside_signal_stack( data, stack ) && (vprot & VPROT_GUARD))
    {
        struct thread_stack_info stack_info;
        if (!is_inside_thread_stack( data, page, &stack_info ))
        {
            set_page_vprot_bits( page, host_page_size, 0, VPROT_GUARD );
            mprotect_range( page, host_page_size, 0, 0 );
            ret = STATUS_GUARD_PAGE_VIOLATION;
        }
        else ret = grow_thread_stack( data, page, &stack_info );
    }
    else if (err == EXCEPTION_WRITE_FAULT)
    {
        BOOL mprotected = FALSE;
        if (vprot & VPROT_WRITEWATCH)
        {
            if (enable_write_exceptions && is_vprot_exec_write( vprot ) && !data->allow_writes)
            {
                rec->NumberParameters = 3;
                rec->ExceptionInformation[2] = STATUS_EXECUTABLE_MEMORY_WRITE;
                ret = STATUS_IN_PAGE_ERROR;
            }
            else
            {
                set_page_vprot_bits( page, host_page_size, 0, VPROT_WRITEWATCH );
                if ((vprot & VPROT_COMMITTED) && (vprot & VPROT_WRITECOPY))
                {
                    struct file_view *view = find_view( page, 0 );
                    if (break_cow_page( view, page ))
                    {
                        mprotected = TRUE;
                        ret = STATUS_SUCCESS;
                    }
                }
                else
                {
                    mprotect_range( page, host_page_size, 0, 0 );
                    mprotected = TRUE;
                }
            }
        }
        else if ((vprot & VPROT_COMMITTED) && (vprot & VPROT_WRITECOPY))
        {
            struct file_view *view = find_view( page, 0 );
            if (break_cow_page( view, page ))
            {
                mprotected = TRUE;
                ret = STATUS_SUCCESS;
            }
        }
        else if (is_write_exec_fault( page, vprot ))
        {
            mprotect_range( page, host_page_size, 0, VPROT_EXEC );
            mprotected = TRUE;
            ret = STATUS_SUCCESS;
        }
        /* ignore fault if page is writable now */
        if (ret != STATUS_IN_PAGE_ERROR)
        {
            struct file_view *view = find_view( page, 1 );
            if (get_unix_prot_ex( get_host_page_vprot( page ), view_uses_hw_cow( view )) & PROT_WRITE)
            {
                if ((vprot & (VPROT_WRITEWATCH | VPROT_COW_BROKEN)) ||
                    (view && (view->protect & (VPROT_WRITEWATCH | VPROT_WRITECOPY))))
                {
                    if (!mprotected) mprotect_range_view( view, page, host_page_size, 0, 0 );
                    ret = STATUS_SUCCESS;
                }
            }
        }
    }
    else if (err == EXCEPTION_EXECUTE_FAULT)
    {
        if (is_write_exec_fault( page, vprot ))
        {
            mprotect_range( page, host_page_size, 0, VPROT_WRITE | VPROT_WRITECOPY );
            ret = STATUS_SUCCESS;
        }
    }
    mutex_unlock( &virtual_mutex );
    rec->ExceptionCode = ret;
    return ret;
}


/***********************************************************************
 *           virtual_setup_exception
 */
void *virtual_setup_exception( struct thread_data *data, void *stack_ptr, size_t size, EXCEPTION_RECORD *rec )
{
    char *stack = stack_ptr;
    struct thread_stack_info stack_info;

    if (!is_inside_thread_stack( data, stack, &stack_info ))
    {
        if (is_inside_signal_stack( data, stack ))
        {
            ERR( "nested exception on signal stack addr %p stack %p\n", rec->ExceptionAddress, stack );
            abort_thread(1);
        }
        WARN( "exception outside of stack limits addr %p stack %p (%p-%p-%p)\n",
              rec->ExceptionAddress, stack, data->teb->DeallocationStack,
              data->teb->Tib.StackLimit, data->teb->Tib.StackBase );
        return stack - size;
    }

    stack -= size;

    if (stack < stack_info.start + host_page_size)
    {
        /* stack overflow on last page, unrecoverable */
        UINT diff = stack_info.start + host_page_size - stack;
        ERR( "stack overflow %u bytes addr %p stack %p (%p-%p-%p)\n",
             diff, rec->ExceptionAddress, stack, stack_info.start, stack_info.limit, stack_info.end );
        abort_thread(1);
    }
    else if (stack < stack_info.limit)
    {
        char *page = ROUND_ADDR( stack, host_page_mask );
        mutex_lock( &virtual_mutex );  /* no need for signal masking inside signal handler */
        if ((get_host_page_vprot( page ) & VPROT_GUARD) && grow_thread_stack( data, page, &stack_info ))
        {
            rec->ExceptionCode = STATUS_STACK_OVERFLOW;
            rec->NumberParameters = 0;
        }
        mutex_unlock( &virtual_mutex );
    }
#if defined(VALGRIND_MAKE_MEM_UNDEFINED)
    VALGRIND_MAKE_MEM_UNDEFINED( stack, size );
#elif defined(VALGRIND_MAKE_WRITABLE)
    VALGRIND_MAKE_WRITABLE( stack, size );
#endif
    return stack;
}


/***********************************************************************
 *           check_write_access
 *
 * Check if the memory range is writable, temporarily disabling write watches if necessary.
 */
static NTSTATUS check_write_access( void *base, size_t size, BOOL *has_write_watch )
{
    size_t i;
    char *addr = ROUND_ADDR( base, host_page_mask );
    BOOL has_cow = FALSE;

    size = ROUND_SIZE( base, size, host_page_mask );
    for (i = 0; i < size; i += host_page_size)
    {
        BYTE vprot = get_host_page_vprot( addr + i );
        if (vprot & VPROT_WRITEWATCH) *has_write_watch = TRUE;
        if (!(vprot & VPROT_COMMITTED) || (vprot & VPROT_GUARD))
            return STATUS_INVALID_USER_BUFFER;
        if (vprot & VPROT_WRITECOPY)
            has_cow = TRUE;
        else if (!(get_unix_prot( vprot & ~VPROT_WRITEWATCH ) & PROT_WRITE))
            return STATUS_INVALID_USER_BUFFER;
    }
    if (has_cow)
    {
        for (i = 0; i < size; i += host_page_size)
        {
            if (get_host_page_vprot( addr + i ) & VPROT_WRITECOPY)
            {
                struct file_view *view = find_view( addr + i, 0 );
                if (!view_uses_hw_cow( view ) && !break_cow_page( view, addr + i ))
                    return STATUS_NO_MEMORY;
            }
        }
    }
    if (*has_write_watch)
        mprotect_range( addr, size, 0, VPROT_WRITEWATCH );  /* temporarily enable write access */
    return STATUS_SUCCESS;
}


/***********************************************************************
 *           virtual_locked_server_call
 */
unsigned int virtual_locked_server_call( void *req_ptr )
{
    struct __server_request_info * const req = req_ptr;
    sigset_t sigset;
    void *addr = req->reply_data;
    data_size_t size = req->u.req.request_header.reply_size;
    BOOL has_write_watch = FALSE;
    unsigned int ret;

    if (!size) return wine_server_call( req_ptr );

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!(ret = check_write_access( addr, size, &has_write_watch )))
    {
        ret = server_call_unlocked( req );
        if (has_write_watch) update_write_watches( addr, size, wine_server_reply_size( req ));
    }
    else memset( &req->u.reply, 0, sizeof(req->u.reply) );
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return ret;
}


/***********************************************************************
 *           virtual_locked_read
 */
ssize_t virtual_locked_read( int fd, void *addr, size_t size )
{
    sigset_t sigset;
    BOOL has_write_watch = FALSE;
    int err = EFAULT;

    ssize_t ret = read( fd, addr, size );
    if (ret != -1 || errno != EFAULT) return ret;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!check_write_access( addr, size, &has_write_watch ))
    {
        ret = read( fd, addr, size );
        err = errno;
        if (has_write_watch) update_write_watches( addr, size, max( 0, ret ));
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    errno = err;
    return ret;
}


/***********************************************************************
 *           virtual_locked_pread
 */
ssize_t virtual_locked_pread( int fd, void *addr, size_t size, off_t offset )
{
    sigset_t sigset;
    BOOL has_write_watch = FALSE;
    int err = EFAULT;

    ssize_t ret = pread( fd, addr, size, offset );
    if (ret != -1 || errno != EFAULT) return ret;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!check_write_access( addr, size, &has_write_watch ))
    {
        ret = pread( fd, addr, size, offset );
        err = errno;
        if (has_write_watch) update_write_watches( addr, size, max( 0, ret ));
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    errno = err;
    return ret;
}


/***********************************************************************
 *           virtual_locked_recvmsg
 */
ssize_t virtual_locked_recvmsg( int fd, struct msghdr *hdr, int flags )
{
    sigset_t sigset;
    size_t i;
    BOOL has_write_watch = FALSE;
    int err = EFAULT;

    ssize_t ret = recvmsg( fd, hdr, flags );
    if (ret != -1 || use_kernel_writewatch || errno != EFAULT) return ret;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    for (i = 0; i < hdr->msg_iovlen; i++)
        if (check_write_access( hdr->msg_iov[i].iov_base, hdr->msg_iov[i].iov_len, &has_write_watch ))
            break;
    if (i == hdr->msg_iovlen)
    {
        ret = recvmsg( fd, hdr, flags );
        err = errno;
    }
    if (has_write_watch)
        while (i--) update_write_watches( hdr->msg_iov[i].iov_base, hdr->msg_iov[i].iov_len, 0 );

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    errno = err;
    return ret;
}


/***********************************************************************
 *           virtual_is_valid_code_address
 */
BOOL virtual_is_valid_code_address( const void *addr, SIZE_T size )
{
    struct file_view *view;
    BOOL ret = FALSE;
    sigset_t sigset;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if ((view = find_view( addr, size )))
        ret = !(view->protect & VPROT_SYSTEM);  /* system views are not visible to the app */
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return ret;
}


/***********************************************************************
 *           virtual_check_buffer_for_read
 *
 * Check if a memory buffer can be read, triggering page faults if needed for DIB section access.
 */
BOOL virtual_check_buffer_for_read( const void *ptr, SIZE_T size )
{
    if (!size) return TRUE;
    if (!ptr) return FALSE;

    __TRY
    {
        volatile const char *p = ptr;
        char dummy __attribute__((unused));
        SIZE_T count = size;

        while (count > host_page_size)
        {
            dummy = *p;
            p += host_page_size;
            count -= host_page_size;
        }
        dummy = p[0];
        dummy = p[count - 1];
    }
    __EXCEPT
    {
        return FALSE;
    }
    __ENDTRY
    return TRUE;
}


/***********************************************************************
 *           virtual_check_buffer_for_write
 *
 * Check if a memory buffer can be written to, triggering page faults if needed for write watches.
 */
BOOL virtual_check_buffer_for_write( void *ptr, SIZE_T size )
{
    if (!size) return TRUE;
    if (!ptr) return FALSE;

    __TRY
    {
        volatile char *p = ptr;
        SIZE_T count = size;

        while (count > host_page_size)
        {
            *p |= 0;
            p += host_page_size;
            count -= host_page_size;
        }
        p[0] |= 0;
        p[count - 1] |= 0;
    }
    __EXCEPT
    {
        return FALSE;
    }
    __ENDTRY
    return TRUE;
}


/***********************************************************************
 *           virtual_uninterrupted_read_memory
 *
 * Similar to NtReadVirtualMemory, but without wineserver calls. Moreover
 * permissions are checked before accessing each page, to ensure that no
 * exceptions can happen.
 */
SIZE_T virtual_uninterrupted_read_memory( const void *addr, void *buffer, SIZE_T size )
{
    struct file_view *view;
    sigset_t sigset;
    SIZE_T bytes_read = 0;

    if (!size) return 0;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if ((view = find_view( addr, size )))
    {
        if (!(view->protect & VPROT_SYSTEM))
        {
            while (bytes_read < size && (get_unix_prot( get_host_page_vprot( addr )) & PROT_READ))
            {
                SIZE_T block_size = min( size - bytes_read, host_page_size - ((UINT_PTR)addr & host_page_mask) );
                memcpy( buffer, addr, block_size );

                addr   = (const void *)((const char *)addr + block_size);
                buffer = (void *)((char *)buffer + block_size);
                bytes_read += block_size;
            }
        }
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return bytes_read;
}


/***********************************************************************
 *           virtual_uninterrupted_write_memory
 *
 * Similar to NtWriteVirtualMemory, but without wineserver calls. Moreover
 * permissions are checked before accessing each page, to ensure that no
 * exceptions can happen.
 */
NTSTATUS virtual_uninterrupted_write_memory( void *addr, const void *buffer, SIZE_T size )
{
    BOOL has_write_watch = FALSE;
    sigset_t sigset;
    NTSTATUS ret;

    if (!size) return STATUS_SUCCESS;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!(ret = check_write_access( addr, size, &has_write_watch )))
    {
        memcpy( addr, buffer, size );
        if (has_write_watch) update_write_watches( addr, size, size );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return ret;
}


/***********************************************************************
 *           virtual_set_force_exec
 *
 * Whether to force exec prot on all views.
 */
void virtual_set_force_exec( BOOL enable )
{
    struct file_view *view;
    sigset_t sigset;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!force_exec_prot != !enable)  /* change all existing views */
    {
        force_exec_prot = enable;

        WINE_RB_FOR_EACH_ENTRY( view, &views_tree, struct file_view, entry )
        {
            /* file mappings are always accessible */
            BYTE commit = is_view_valloc( view ) ? 0 : VPROT_COMMITTED;

            mprotect_range( view->base, view->size, commit, 0 );
        }
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
}


/***********************************************************************
 *           virtual_manage_exec_writes
 */
void virtual_enable_write_exceptions( BOOL enable )
{
    struct file_view *view;
    sigset_t sigset;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!enable_write_exceptions && enable)  /* change all existing views */
    {
        WINE_RB_FOR_EACH_ENTRY( view, &views_tree, struct file_view, entry )
            if (set_page_vprot_exec_write_protect( view->base, view->size ))
                mprotect_range( view->base, view->size, 0, 0 );
    }
    enable_write_exceptions = enable;
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
}


/***********************************************************************
 *             allocate_virtual_memory
 *
 * NtAllocateVirtualMemory[Ex] implementation.
 */
static NTSTATUS allocate_virtual_memory( void **ret, SIZE_T *size_ptr, void *orig_base, SIZE_T orig_size,
                                         ULONG type, ULONG protect, ULONG_PTR limit_low, ULONG_PTR limit_high,
                                         ULONG_PTR align, ULONG attributes )
{
    void *base;
    unsigned int vprot;
    BOOL is_dos_memory = FALSE;
    struct file_view *view;
    sigset_t sigset;
    SIZE_T size = orig_size;
    NTSTATUS status = STATUS_SUCCESS;

    if (!size) return STATUS_INVALID_PARAMETER_4;
    if (is_beyond_limit( 0, size, working_set_limit )) return STATUS_WORKING_SET_LIMIT_RANGE;

    /* Compute the alloc type flags */

    if (!(type & (MEM_COMMIT | MEM_RESERVE | MEM_RESET | MEM_RESET_UNDO))
        || (type & MEM_REPLACE_PLACEHOLDER && !(type & MEM_RESERVE)))
    {
        WARN("called with wrong alloc type flags (%08x) !\n", type);
        return STATUS_INVALID_PARAMETER;
    }

    if (type & (MEM_RESET | MEM_RESET_UNDO))
    {
        char *start, *end;
        SIZE_T reset_size;

        if (type != MEM_RESET && type != MEM_RESET_UNDO)
            return STATUS_INVALID_PARAMETER;
        if ((status = get_vprot_flags( protect, &vprot, FALSE )))
            return status;
        if (!orig_base) return STATUS_CONFLICTING_ADDRESSES;
        if (((char *)orig_base + orig_size < (char *)orig_base) ||
            is_beyond_limit( orig_base, orig_size, address_space_limit ))
            return STATUS_INVALID_PARAMETER;

        /* Inward page rounding: never discard partial leading or trailing pages */
        start = (char *)(((UINT_PTR)orig_base + page_mask) & ~page_mask);
        end = (char *)(((UINT_PTR)orig_base + orig_size) & ~page_mask);
        if (end <= start) return STATUS_CONFLICTING_ADDRESSES;
        reset_size = end - start;

        server_enter_uninterrupted_section( &virtual_mutex, &sigset );
        if (!(view = find_view( start, reset_size )) ||
            (view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_USER_SHARED_DATA)))
        {
            status = STATUS_CONFLICTING_ADDRESSES;
        }
        else if (view->protect & SEC_FILE)
        {
            status = STATUS_USER_MAPPED_FILE;
        }
        else if (!is_view_valloc( view ) && !(view->protect & (VPROT_WRITE | VPROT_WRITECOPY)))
        {
            status = STATUS_SECTION_PROTECTION;
        }
        else if (type == MEM_RESET)
        {
            char *p = start;
            while (p < end)
            {
                BYTE pv;
                SIZE_T seg = get_committed_size( view, p, end - p, &pv, VPROT_COMMITTED );
                if (!seg) break;
                if (pv & VPROT_COMMITTED)
                {
#ifdef MADV_FREE
                    if (madvise( p, seg, MADV_FREE ) && errno == EINVAL)
                        madvise( p, seg, MADV_DONTNEED );
#else
                    madvise( p, seg, MADV_DONTNEED );
#endif
                }
                p += seg;
            }
        }
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );

        if (status == STATUS_SUCCESS)
        {
            *ret = start;
            *size_ptr = reset_size;
        }
        return status;
    }

    if (type & MEM_WRITE_WATCH)
    {
        if (!(type & MEM_RESERVE) || (type & (MEM_PHYSICAL | MEM_LARGE_PAGES | MEM_RESERVE_PLACEHOLDER)))
            return STATUS_INVALID_PARAMETER;
    }
    if (type & MEM_RESERVE_PLACEHOLDER)
    {
        if (!(type & MEM_RESERVE) ||
            (type & (MEM_COMMIT | MEM_WRITE_WATCH | MEM_PHYSICAL | MEM_LARGE_PAGES | MEM_REPLACE_PLACEHOLDER)))
            return STATUS_INVALID_PARAMETER;
        if (protect != PAGE_NOACCESS) return STATUS_INVALID_PARAMETER;
    }
    if (type & MEM_REPLACE_PLACEHOLDER)
    {
        if (!orig_base || ((UINT_PTR)orig_base & page_mask) || (orig_size & page_mask) ||
            (type & MEM_TOP_DOWN) || limit_low || limit_high || align)
            return STATUS_INVALID_PARAMETER;
    }
    switch (type & (MEM_PHYSICAL | MEM_LARGE_PAGES))
    {
    case MEM_PHYSICAL:
        if (!(type & MEM_RESERVE) || (type & (MEM_COMMIT | MEM_WRITE_WATCH)))
            return STATUS_INVALID_PARAMETER;
        if (protect != PAGE_READONLY && protect != PAGE_READWRITE)
            return STATUS_INVALID_PAGE_PROTECTION;
        break;
    case MEM_LARGE_PAGES:
        if ((type & (MEM_COMMIT | MEM_RESERVE)) != (MEM_COMMIT | MEM_RESERVE))
            return STATUS_INVALID_PARAMETER;
        if (size & (user_shared_data->LargePageMinimum - 1)) return STATUS_INVALID_PARAMETER;
        if (orig_base && ((UINT_PTR)orig_base & (user_shared_data->LargePageMinimum - 1)))
            return STATUS_INVALID_PARAMETER;
        return STATUS_PRIVILEGE_NOT_HELD;
    case MEM_PHYSICAL | MEM_LARGE_PAGES:
        if (!(type & MEM_RESERVE) || (type & MEM_WRITE_WATCH))
            return STATUS_INVALID_PARAMETER;
        if (size & granularity_mask) return STATUS_INVALID_PARAMETER;
        break;
    }
    if (!arm64ec_view && (attributes & MEM_EXTENDED_PARAMETER_EC_CODE)) return STATUS_INVALID_PARAMETER;

    /* Round parameters to a page boundary */

    if (orig_base)
    {
        if ((char *)orig_base + size - 1 < (char *)orig_base) return STATUS_INVALID_PARAMETER_4;
        if (type & MEM_RESERVE && !(type & MEM_REPLACE_PLACEHOLDER)) /* Round down to 64k boundary */
            base = ROUND_ADDR( orig_base, granularity_mask );
        else
            base = ROUND_ADDR( orig_base, page_mask );
        size = (((UINT_PTR)orig_base + size + page_mask) & ~page_mask) - (UINT_PTR)base;

        /* disallow low 64k, wrap-around and kernel space */
        if (((char *)base < (char *)0x10000) ||
            ((char *)base + size < (char *)base) ||
            is_beyond_limit( base, size, address_space_limit ))
        {
            /* address 1 is magic to mean DOS area */
            if (!base && orig_base == (void *)1 && size == 0x110000) is_dos_memory = TRUE;
            else return STATUS_INVALID_PARAMETER;
        }
    }
    else
    {
        base = NULL;
        size = ROUND_SIZE( 0, size, page_mask );
        if (!size) return STATUS_INVALID_PARAMETER_4;
    }

    /* Reserve the memory */

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if ((type & MEM_RESERVE) || !base)
    {
        if (!(status = get_vprot_flags( protect, &vprot, FALSE )))
        {
            if (type & MEM_COMMIT) vprot |= VPROT_COMMITTED;
            if (type & MEM_WRITE_WATCH) vprot |= VPROT_WRITEWATCH;
            if (type & MEM_RESERVE_PLACEHOLDER) vprot |= VPROT_PLACEHOLDER | VPROT_FREE_PLACEHOLDER;
            if (type & MEM_PHYSICAL) vprot |= VPROT_PHYSICAL;
            if (protect & PAGE_NOCACHE) vprot |= SEC_NOCACHE;

            if (vprot & VPROT_WRITECOPY) status = STATUS_INVALID_PAGE_PROTECTION;
            else if (is_dos_memory) status = allocate_dos_memory( &view, vprot );
            else status = map_view( &view, base, size, type, vprot, limit_low, limit_high,
                                    align ? align - 1 : granularity_mask );

            if (status == STATUS_SUCCESS)
            {
                base = view->base;
                if (vprot & VPROT_EXEC || needs_force_exec( base )) mprotect_range( base, size, 0, 0 );
            }
        }
    }
    else  /* commit the pages */
    {
        if (!(view = find_view( base, size ))) status = STATUS_CONFLICTING_ADDRESSES;
        else if (view->protect & VPROT_USER_SHARED_DATA) status = STATUS_CONFLICTING_ADDRESSES;
        else if (view->protect & VPROT_FREE_PLACEHOLDER) status = STATUS_CONFLICTING_ADDRESSES;
        else if (view->protect & VPROT_PHYSICAL) status = STATUS_CONFLICTING_ADDRESSES;
        else if (view->protect & SEC_FILE) status = STATUS_ALREADY_COMMITTED;
        else if (!(status = set_protection( view, base, size, protect )))
        {
            if (view->protect & SEC_RESERVE)
            {
                SERVER_START_REQ( add_mapping_committed_range )
                {
                    req->base   = wine_server_client_ptr( view->base );
                    req->offset = (char *)base - (char *)view->base;
                    req->size   = size;
                    wine_server_call( req );
                }
                SERVER_END_REQ;
            }
            if (protect & PAGE_GUARD) update_stack_limit_for_guard( base, size );
        }
    }

    if (!status && (attributes & MEM_EXTENDED_PARAMETER_EC_CODE))
    {
        commit_arm64ec_map( view );
        set_arm64ec_range( base, size );
    }

    if (!status) VIRTUAL_DEBUG_DUMP_VIEW( view );

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (status == STATUS_SUCCESS)
    {
        *ret = base;
        *size_ptr = size;
    }
    else if (status == STATUS_NO_MEMORY)
        ERR( "out of memory for allocation, base %p size %08lx\n", base, size );

    return status;
}


/***********************************************************************
 *             NtAllocateVirtualMemory   (NTDLL.@)
 *             ZwAllocateVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtAllocateVirtualMemory( HANDLE process, PVOID *ret, ULONG_PTR zero_bits,
                                         SIZE_T *size_ptr, ULONG type, ULONG protect )
{
    static const ULONG type_mask = MEM_COMMIT | MEM_RESERVE | MEM_RESET | MEM_RESET_UNDO |
                                   MEM_TOP_DOWN | MEM_PHYSICAL | MEM_LARGE_PAGES |
                                   MEM_WRITE_WATCH | MEM_4MB_PAGES;
    ULONG_PTR limit;
    void *base_val;
    SIZE_T size_val;
    ULONG numa_node;

    __TRY
    {
        base_val = *(PVOID volatile *)ret;
        size_val = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)ret = base_val;
        *(SIZE_T volatile *)size_ptr = size_val;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    TRACE("%p %p %08lx %x %08x\n", process, base_val, size_val, type, protect );

    if (base_val && base_val != (void *)1 && is_beyond_limit( base_val, 0, address_space_limit ))
        return STATUS_INVALID_PARAMETER;
    if (!size_val) return STATUS_INVALID_PARAMETER_4;

    /* Validate ZeroBits even when BaseAddress != NULL */
    if (zero_bits > 21 && zero_bits < 32) return STATUS_INVALID_PARAMETER_3;
#ifdef _WIN64
    if (zero_bits >= 32 && zero_bits < 0x400) return STATUS_INVALID_PARAMETER_3;
#else
    if (!is_old_wow64() && zero_bits >= 32) return STATUS_INVALID_PARAMETER_3;
    if (is_old_wow64() && zero_bits >= 32 && zero_bits < 0x400) return STATUS_INVALID_PARAMETER_3;
#endif

    /* NUMA preferred node encoded in bits 0..6 (0 = default, 1 = node 0) */
    numa_node = type & 0x7f;
    if (numa_node > 1) return STATUS_INVALID_PARAMETER;
    if (numa_node && (type & (MEM_RESET | MEM_RESET_UNDO))) return STATUS_INVALID_PARAMETER;
    type &= ~0x7fu;

    if (type & ~type_mask) return STATUS_INVALID_PARAMETER;

    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;
        unsigned int status;

        if (is_old_wow64() && !zero_bits) zero_bits = ~0u;

        memset( &call, 0, sizeof(call) );

        call.virtual_alloc.type         = APC_VIRTUAL_ALLOC;
        call.virtual_alloc.addr         = wine_server_client_ptr( base_val );
        call.virtual_alloc.size         = size_val;
        call.virtual_alloc.zero_bits    = zero_bits;
        call.virtual_alloc.op_type      = type;
        call.virtual_alloc.prot         = protect;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_alloc.status == STATUS_SUCCESS)
        {
            *ret      = wine_server_get_ptr( result.virtual_alloc.addr );
            *size_ptr = result.virtual_alloc.size;
        }
        else
        {
            WARN( "cross-process allocation failed, process=%p base=%p size=%08lx status=%08x",
                  process, base_val, size_val, result.virtual_alloc.status );
        }
        return result.virtual_alloc.status;
    }

    if (!base_val)
        limit = get_zero_bits_limit( zero_bits );
    else
        limit = 0;

    return allocate_virtual_memory( ret, size_ptr, base_val, size_val, type, protect, 0, limit, 0, 0 );
}


static NTSTATUS get_extended_params( const MEM_EXTENDED_PARAMETER *parameters, ULONG count,
                                     ULONG allowed_types, BOOL allow_alignment, ULONG alloc_type,
                                     ULONG_PTR *limit_low, ULONG_PTR *limit_high, ULONG_PTR *align,
                                     ULONG *attributes, USHORT *machine )
{
    NTSTATUS status = STATUS_SUCCESS;
    ULONG i, present = 0;

    if (!count && parameters) return STATUS_INVALID_PARAMETER;
    if (count && !parameters) return STATUS_INVALID_PARAMETER;
    if (!count) return STATUS_SUCCESS;
    if (count > (~0u / sizeof(*parameters))) return STATUS_INTEGER_OVERFLOW;
    if ((UINT_PTR)parameters & (sizeof(ULONG64) - 1)) return STATUS_DATATYPE_MISALIGNMENT;

    __TRY
    {
        for (i = 0; i < count && !status; ++i)
        {
            MEM_EXTENDED_PARAMETER param = parameters[i];

            if (param.Reserved || param.Type >= 32 ||
                !(allowed_types & (1u << param.Type)) ||
                (present & (1u << param.Type)))
            {
                status = STATUS_INVALID_PARAMETER;
                break;
            }
            present |= 1u << param.Type;

            switch (param.Type)
            {
            case MemExtendedParameterAddressRequirements:
            {
                const MEM_ADDRESS_REQUIREMENTS *r_ptr = param.Pointer;
                MEM_ADDRESS_REQUIREMENTS r;
                ULONG_PTR gran_mask;

                if (!r_ptr)
                {
                    status = STATUS_INVALID_PARAMETER;
                    break;
                }
                r = *r_ptr;

                if (r.Alignment)
                {
                    if (!allow_alignment || (r.Alignment & (r.Alignment - 1)) ||
                        r.Alignment - 1 < granularity_mask ||
                        r.Alignment > (ULONG_PTR)user_space_limit)
                    {
                        WARN( "Invalid alignment %lu.\n", r.Alignment );
                        status = STATUS_INVALID_PARAMETER;
                        break;
                    }
                    *align = r.Alignment;
                }
                gran_mask = *align ? (*align - 1) : granularity_mask;

                if (r.LowestStartingAddress)
                {
                    *limit_low = (ULONG_PTR)r.LowestStartingAddress;
                    if (*limit_low >= (ULONG_PTR)user_space_limit || (*limit_low & gran_mask))
                    {
                        WARN( "Invalid limit %p.\n", r.LowestStartingAddress );
                        status = STATUS_INVALID_PARAMETER;
                        break;
                    }
                }
                if (r.HighestEndingAddress)
                {
                    *limit_high = (ULONG_PTR)r.HighestEndingAddress;
                    if (*limit_high >= (ULONG_PTR)user_space_limit ||
                        *limit_high <= *limit_low ||
                        ((*limit_high + 1) & page_mask))
                    {
                        WARN( "Invalid limit %p.\n", r.HighestEndingAddress );
                        status = STATUS_INVALID_PARAMETER;
                        break;
                    }
                }
                break;
            }

            case MemExtendedParameterAttributeFlags:
            {
                ULONG64 attr_val = param.ULong64;
                if (attr_val & ~0xffULL)
                {
                    status = STATUS_INVALID_PARAMETER;
                    break;
                }
                *attributes = (ULONG)attr_val;
                break;
            }

            case MemExtendedParameterImageMachine:
                if (param.ULong64 > 0xffff)
                {
                    status = STATUS_INVALID_PARAMETER;
                    break;
                }
                *machine = (USHORT)param.ULong;
                break;

            case MemExtendedParameterNumaNode:
            {
                ULONG64 val = param.ULong64;
                if (val & MEM_EXTENDED_PARAMETER_NUMA_NODE_MANDATORY)
                {
                    if (!(alloc_type & MEM_LARGE_PAGES))
                    {
                        status = STATUS_INVALID_PARAMETER;
                        break;
                    }
                    val &= ~MEM_EXTENDED_PARAMETER_NUMA_NODE_MANDATORY;
                }
                if (val > 0) status = STATUS_INVALID_PARAMETER; /* single NUMA node 0 */
                break;
            }

            case MemExtendedParameterPartitionHandle:
                if (!param.Handle)
                {
                    status = STATUS_INVALID_PARAMETER;
                    break;
                }
                FIXME( "Parameter type MemExtendedParameterPartitionHandle is not supported.\n" );
                break;

            case MemExtendedParameterUserPhysicalHandle:
                if (!(alloc_type & MEM_PHYSICAL))
                {
                    status = STATUS_INVALID_PARAMETER;
                    break;
                }
                FIXME( "Parameter type MemExtendedParameterUserPhysicalHandle is not supported.\n" );
                break;

            default:
                WARN( "Invalid parameter type %u\n", param.Type );
                status = STATUS_INVALID_PARAMETER;
                break;
            }
        }
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    return status;
}


/***********************************************************************
 *             NtAllocateVirtualMemoryEx   (NTDLL.@)
 *             ZwAllocateVirtualMemoryEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtAllocateVirtualMemoryEx( HANDLE process, PVOID *ret, SIZE_T *size_ptr, ULONG type,
                                           ULONG protect, MEM_EXTENDED_PARAMETER *parameters,
                                           ULONG count )
{
    static const ULONG type_mask = MEM_COMMIT | MEM_RESERVE | MEM_RESET | MEM_RESET_UNDO |
                                   MEM_TOP_DOWN | MEM_PHYSICAL | MEM_LARGE_PAGES | MEM_WRITE_WATCH |
                                   MEM_RESERVE_PLACEHOLDER | MEM_REPLACE_PLACEHOLDER | MEM_4MB_PAGES;
    static const ULONG allowed_ext_mask = (1u << MemExtendedParameterAddressRequirements) |
                                          (1u << MemExtendedParameterNumaNode) |
                                          (1u << MemExtendedParameterPartitionHandle) |
                                          (1u << MemExtendedParameterUserPhysicalHandle) |
                                          (1u << MemExtendedParameterAttributeFlags);
    ULONG_PTR limit_low = 0;
    ULONG_PTR limit_high = 0;
    ULONG_PTR align = 0;
    ULONG attributes = 0;
    USHORT machine = 0;
    void *base_val;
    SIZE_T size_val;
    unsigned int status;

    __TRY
    {
        base_val = *(PVOID volatile *)ret;
        size_val = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)ret = base_val;
        *(SIZE_T volatile *)size_ptr = size_val;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    TRACE( "%p %p %08lx %x %08x %p %u\n",
          process, base_val, size_val, type, protect, parameters, count );

    status = get_extended_params( parameters, count, allowed_ext_mask, TRUE, type,
                                  &limit_low, &limit_high, &align, &attributes, &machine );
    if (status) return status;

    if (type & ~type_mask) return STATUS_INVALID_PARAMETER;
    if (base_val && (align || limit_low || limit_high)) return STATUS_INVALID_PARAMETER;
    if (!size_val) return STATUS_INVALID_PARAMETER;

    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        if (is_old_wow64() && !limit_high && !base_val) limit_high = ~0u;

        memset( &call, 0, sizeof(call) );

        call.virtual_alloc_ex.type         = APC_VIRTUAL_ALLOC_EX;
        call.virtual_alloc_ex.addr         = wine_server_client_ptr( base_val );
        call.virtual_alloc_ex.size         = size_val;
        call.virtual_alloc_ex.limit_low    = limit_low;
        call.virtual_alloc_ex.limit_high   = limit_high;
        call.virtual_alloc_ex.align        = align;
        call.virtual_alloc_ex.op_type      = type;
        call.virtual_alloc_ex.prot         = protect;
        call.virtual_alloc_ex.attributes   = attributes;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_alloc_ex.status == STATUS_SUCCESS)
        {
            *ret      = wine_server_get_ptr( result.virtual_alloc_ex.addr );
            *size_ptr = result.virtual_alloc_ex.size;
        }
        return result.virtual_alloc_ex.status;
    }

    return allocate_virtual_memory( ret, size_ptr, base_val, size_val, type, protect,
                                    limit_low, limit_high, align, attributes );
}


/***********************************************************************
 *             NtFreeVirtualMemory   (NTDLL.@)
 *             ZwFreeVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtFreeVirtualMemory( HANDLE process, PVOID *addr_ptr, SIZE_T *size_ptr, ULONG type )
{
    struct file_view *view;
    char *base;
    sigset_t sigset;
    unsigned int status = STATUS_SUCCESS;
    LPVOID addr;
    SIZE_T size;
    ULONG ph_flags;

    /* Stage 1: Probe BaseAddress and RegionSize for write */
    __TRY
    {
        addr = *(PVOID volatile *)addr_ptr;
        size = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)addr_ptr = addr;
        *(SIZE_T volatile *)size_ptr = size;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    TRACE("%p %p %08lx %x\n", process, addr, size, type );

    /* Stage 2: Exactly one of MEM_DECOMMIT or MEM_RELEASE must be set */
    if ((type & (MEM_DECOMMIT | MEM_RELEASE)) == 0 ||
        (type & (MEM_DECOMMIT | MEM_RELEASE)) == (MEM_DECOMMIT | MEM_RELEASE))
        return STATUS_INVALID_PARAMETER_4;

    /* Stage 3: Address/size wrap-around and user-space ceiling */
    if (addr != (void *)1 || size || type != MEM_RELEASE)
    {
        UINT_PTR last = (UINT_PTR)addr + (size ? size - 1 : 0);
        if (last < (UINT_PTR)addr || last >= (UINT_PTR)address_space_limit)
            return STATUS_INVALID_PARAMETER;
    }

    /* Stage 4: Placeholder modifier validation */
    ph_flags = type & (MEM_COALESCE_PLACEHOLDERS | MEM_PRESERVE_PLACEHOLDER);
    if (ph_flags)
    {
        if (ph_flags == (MEM_COALESCE_PLACEHOLDERS | MEM_PRESERVE_PLACEHOLDER))
            return STATUS_INVALID_PARAMETER;
        if (!(type & MEM_RELEASE))
            return STATUS_INVALID_PARAMETER_4;
        if (!size || (size & page_mask))
            return STATUS_INVALID_PARAMETER_3;
        if ((UINT_PTR)addr & page_mask)
            return STATUS_INVALID_PARAMETER_2;
    }

    /* Stage 5: Remote process handle lookup */
    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.virtual_free.type      = APC_VIRTUAL_FREE;
        call.virtual_free.addr      = wine_server_client_ptr( addr );
        call.virtual_free.size      = size;
        call.virtual_free.op_type   = type;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_free.status == STATUS_SUCCESS)
        {
            *addr_ptr = wine_server_get_ptr( result.virtual_free.addr );
            *size_ptr = result.virtual_free.size;
        }
        return result.virtual_free.status;
    }

    /* Stage 6: Reject unknown bits */
    if (type & ~(MEM_DECOMMIT | MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS | MEM_PRESERVE_PLACEHOLDER))
        return STATUS_INVALID_PARAMETER_4;

    /* Fix the parameters */

    if (size) size = ROUND_SIZE( addr, size, page_mask );
    base = ROUND_ADDR( addr, page_mask );

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    /* avoid freeing the DOS area when a broken app passes a NULL pointer */
    if (!base)
    {
#ifndef _WIN64
        /* address 1 is magic to mean release reserved space */
        if (addr == (void *)1 && !size && type == MEM_RELEASE) virtual_release_address_space();
        else
#endif
        status = STATUS_MEMORY_NOT_ALLOCATED;
    }
    else if (!(view = find_view( base, 0 )) || (view->protect & VPROT_USER_SHARED_DATA))
        status = STATUS_MEMORY_NOT_ALLOCATED;
    else if (!is_view_valloc( view ))
        status = STATUS_UNABLE_TO_DELETE_SECTION;
    else if (!size && base != view->base)
        status = STATUS_FREE_VM_NOT_AT_BASE;
    else if ((char *)view->base + view->size - base < size && !(type & MEM_COALESCE_PLACEHOLDERS))
        status = STATUS_UNABLE_TO_FREE_VM;
    else switch (type)
    {
    case MEM_DECOMMIT:
        if (view->protect & VPROT_FREE_PLACEHOLDER)
            status = STATUS_MEMORY_NOT_ALLOCATED;
        else
            status = decommit_pages( view, base, size ? size : view->size );
        break;
    case MEM_RELEASE:
        if (!size) size = view->size;
        status = free_pages( view, base, size );
        break;
    case MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER:
        status = free_pages_preserve_placeholder( view, base, size );
        break;
    case MEM_RELEASE | MEM_COALESCE_PLACEHOLDERS:
        status = coalesce_placeholders( view, base, size );
        break;
    default:
        status = STATUS_INVALID_PARAMETER_4;
        break;
    }

    if (status == STATUS_SUCCESS)
    {
        *addr_ptr = base;
        *size_ptr = size;
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


/***********************************************************************
 *             NtProtectVirtualMemory   (NTDLL.@)
 *             ZwProtectVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtProtectVirtualMemory( HANDLE process, PVOID *addr_ptr, SIZE_T *size_ptr,
                                        ULONG new_prot, ULONG *old_prot )
{
    struct file_view *view;
    sigset_t sigset;
    unsigned int status = STATUS_SUCCESS;
    unsigned int dummy_vprot;
    char *base;
    BYTE vprot;
    SIZE_T size;
    LPVOID addr;
    DWORD old = PAGE_NOACCESS;

    /* Stage 1: Validate NewAccessProtection FIRST (before probing pointers or referencing ProcessHandle) */
    status = validate_win32_prot( new_prot, TRUE, TRUE, TRUE, &dummy_vprot, FALSE );
    if (status) return status;

    /* Stage 2: Probe BaseAddress, RegionSize, and OldAccessProtection for write */
    __TRY
    {
        ULONG tmp_old;
        addr = *(PVOID volatile *)addr_ptr;
        size = *(SIZE_T volatile *)size_ptr;
        tmp_old = *(ULONG volatile *)old_prot;
        *(PVOID volatile *)addr_ptr = addr;
        *(SIZE_T volatile *)size_ptr = size;
        *(ULONG volatile *)old_prot = tmp_old;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    TRACE("%p %p %08lx %08x\n", process, addr, size, new_prot );

    /* Stage 3: Range checks */
    if (!size || ((UINT_PTR)addr + size - 1 < (UINT_PTR)addr) ||
        is_beyond_limit( addr, size, address_space_limit ))
        return STATUS_INVALID_PARAMETER;

    /* Stage 4: Remote process handle lookup */
    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.virtual_protect.type = APC_VIRTUAL_PROTECT;
        call.virtual_protect.addr = wine_server_client_ptr( addr );
        call.virtual_protect.size = size;
        call.virtual_protect.prot = new_prot;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (NT_SUCCESS(result.virtual_protect.status))
        {
            *addr_ptr = wine_server_get_ptr( result.virtual_protect.addr );
            *size_ptr = result.virtual_protect.size;
            *old_prot = result.virtual_protect.prot;
        }
        else if (result.virtual_protect.status != STATUS_INVALID_PARAMETER_4)
            *old_prot = PAGE_NOACCESS;
        return result.virtual_protect.status;
    }

    /* Stage 5: PAGE_TARGETS_* requires an executable base protection */
    if ((new_prot & PAGE_TARGETS_INVALID) && !(new_prot & 0xf0))
        return STATUS_INVALID_PARAMETER_4;

    /* Fix the parameters */

    size = ROUND_SIZE( addr, size, page_mask );
    base = ROUND_ADDR( addr, page_mask );

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if ((view = find_view( base, size )) &&
        !(view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_USER_SHARED_DATA | VPROT_PHYSICAL)))
    {
        /* Make sure all the pages are committed */
        if (get_committed_size( view, base, size, &vprot, VPROT_COMMITTED ) >= size && (vprot & VPROT_COMMITTED))
        {
            if (view_uses_hw_cow( view ) && !is_view_valloc( view ))
            {
                sync_cow_pagemap_range( view, base, size );
                vprot = get_page_vprot( base );
            }
            old = get_win32_prot( vprot, view->protect );
            status = set_protection_ex( view, base, size, new_prot, TRUE );
            if (status == STATUS_SUCCESS)
            {
                if (new_prot & PAGE_GUARD)
                    update_stack_limit_for_guard( base, size );

                /* Stage 10: Unlock locked pages if changing to PAGE_NOACCESS or PAGE_GUARD */
                if (view->locked && ((new_prot & 0xff) == PAGE_NOACCESS || (new_prot & PAGE_GUARD)))
                {
                    size_t start_idx = ((char *)base - (char *)view->base) >> page_shift;
                    size_t count = size >> page_shift;
                    size_t i;
                    BOOL was_locked = FALSE;

                    for (i = 0; i < count; i++)
                    {
                        if (lock_get_bits( view, start_idx + i ))
                        {
                            lock_clear_bits( view, start_idx + i, 3 );
                            was_locked = TRUE;
                        }
                    }
                    if (was_locked)
                    {
                        munlock( ROUND_ADDR( base, host_page_mask ), ROUND_SIZE( base, size, host_page_mask ) );
                        status = STATUS_WAS_UNLOCKED;
                    }
                }
            }
        }
        else status = STATUS_NOT_COMMITTED;
    }
    else status = STATUS_CONFLICTING_ADDRESSES;

    if (NT_SUCCESS(status)) VIRTUAL_DEBUG_DUMP_VIEW( view );

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (NT_SUCCESS(status))
    {
        *addr_ptr = base;
        *size_ptr = size;
        *old_prot = old;
    }
    else if (status != STATUS_INVALID_PARAMETER_4)
        *old_prot = PAGE_NOACCESS;
    return status;
}


static struct file_view *get_memory_region_size( char *base, char **region_start, char **region_end,
                                                 BOOL *fake_reserved )
{
    struct wine_rb_entry *ptr;
    struct file_view *view;

    *fake_reserved = FALSE;
    *region_start = NULL;
    *region_end = working_set_limit;

    ptr = views_tree.root;
    while (ptr)
    {
        view = WINE_RB_ENTRY_VALUE( ptr, struct file_view, entry );
        if ((char *)view->base > base)
        {
            *region_end = view->base;
            ptr = ptr->left;
        }
        else if ((char *)view->base + view->size <= base)
        {
            *region_start = (char *)view->base + view->size;
            ptr = ptr->right;
        }
        else
        {
            *region_start = view->base;
            *region_end = (char *)view->base + view->size;
            return view;
        }
    }
#ifdef __i386__
    {
        char *next, *end;
        size_t size;
        unsigned int area = find_mem_area( base );

        /* on i386, check free space for host allocations so that the app
         * doesn't believe it's fully available */

        if (mem_area_state( area ) != AREA_FREE)
        {
            *region_start = max( *region_start, (char *)mem_area_base( area ));
            *region_end   = min( *region_end, (char *)mem_area_end( area ));
            return NULL;
        }
        if (mem_area_end( area ) <= address_space_start)
        {
            *region_end = min( *region_end, (char *)mem_area_end( area + 1 ));
            return NULL;
        }

        end = min( *region_end, (char *)mem_area_end( area ));

        /* report the remaining part of the 64K after the view as free */
        if ((UINT_PTR)*region_start & granularity_mask)
        {
            next = (char *)ROUND_ADDR( *region_start, granularity_mask ) + granularity_mask + 1;
            if (base < next) goto is_free;
        }

        next = ROUND_ADDR( base, granularity_mask );
        size = min( end - next, granularity_mask + 1 );
        if (anon_mmap_tryfixed( next, size, PROT_NONE, MAP_NORESERVE ) == MAP_FAILED)
        {
            /* not free, look for the next free 64k block */
            for (next += size; next < end; next += size)
            {
                size = min( end - next, granularity_mask + 1 );
                if (anon_mmap_tryfixed( next, size, PROT_NONE, MAP_NORESERVE ) == MAP_FAILED) continue;
                munmap( next, size );
                break;
            }
            *region_start = base;
            *region_end = next;
            *fake_reserved = TRUE;
            return NULL;
        }

        *region_start = next;
        munmap( next, size );
        next += size;

     is_free:
        /* free region, bisect the total free size */
        size = end - next;
        while (size)
        {
            if (anon_mmap_tryfixed( next, size, PROT_NONE, MAP_NORESERVE ) != MAP_FAILED)
            {
                munmap( next, size );
                next += size;
                size = end - next;
            }
            else size = (size / 2) & ~granularity_mask;
        }
        /* also include the next area if it's not allocated */
        if (next == mem_area_end( area ) && mem_area_state( area + 1 ) == AREA_RESERVED)
            next = mem_area_end( area + 1 );
        *region_end = min( next, *region_end );
    }
#endif
    return NULL;
}


static unsigned int fill_basic_memory_info( const void *addr, MEMORY_BASIC_INFORMATION *info )
{
    char *base, *alloc_base, *alloc_end;
    struct file_view *view;
    BOOL fake_reserved;
    sigset_t sigset;

    base = ROUND_ADDR( addr, page_mask );

    if (is_beyond_limit( base, 1, working_set_limit )) return STATUS_INVALID_PARAMETER;

    /* Find the view containing the address */

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    view = get_memory_region_size( base, &alloc_base, &alloc_end, &fake_reserved );

    /* Fill the info structure */

    info->BaseAddress = base;
    info->RegionSize  = alloc_end - base;

    if (!view)
    {
        if (fake_reserved)
        {
            info->State             = MEM_RESERVE;
            info->Protect           = PAGE_NOACCESS;
            info->AllocationBase    = alloc_base;
            info->AllocationProtect = PAGE_NOACCESS;
            info->Type              = MEM_PRIVATE;
        }
        else
        {
            info->State             = MEM_FREE;
            info->Protect           = PAGE_NOACCESS;
            info->AllocationBase    = 0;
            info->AllocationProtect = 0;
            info->Type              = 0;
        }
    }
    else
    {
        BYTE vprot;

        info->AllocationBase = alloc_base;
        info->RegionSize = get_committed_size( view, base, ~(size_t)0, &vprot, (BYTE)~(VPROT_WRITEWATCH | VPROT_COW_BROKEN) );
        info->State = (vprot & VPROT_COMMITTED) ? MEM_COMMIT : MEM_RESERVE;
        info->Protect = (vprot & VPROT_COMMITTED) ? get_win32_prot( vprot, view->protect ) : 0;
        info->AllocationProtect = get_win32_prot( view->protect, view->protect );
        if (view->protect & SEC_IMAGE) info->Type = MEM_IMAGE;
        else if (view->protect & (SEC_FILE | SEC_RESERVE | SEC_COMMIT)) info->Type = MEM_MAPPED;
        else info->Type = MEM_PRIVATE;
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    return STATUS_SUCCESS;
}

/* get basic information about a memory block */
static NTSTATUS check_process_vm_access( HANDLE process, ACCESS_MASK access, BOOL *is_self );

static unsigned int get_basic_memory_info( HANDLE process, LPCVOID addr,
                                           MEMORY_BASIC_INFORMATION *info,
                                           SIZE_T len, SIZE_T *res_len )
{
    unsigned int status;

    if (len < sizeof(*info))
        return STATUS_INFO_LENGTH_MISMATCH;

    if (process != NtCurrentProcess())
    {
        BOOL is_self = FALSE;
        NTSTATUS access_status = check_process_vm_access( process, PROCESS_QUERY_LIMITED_INFORMATION, &is_self );
        if (access_status) return access_status;
        if (!is_self)
        {
            union apc_call call;
            union apc_result result;

            memset( &call, 0, sizeof(call) );

            call.virtual_query.type = APC_VIRTUAL_QUERY;
            call.virtual_query.addr = wine_server_client_ptr( addr );
            status = server_queue_process_apc( process, &call, &result );
            if (status != STATUS_SUCCESS) return status;

            if (result.virtual_query.status == STATUS_SUCCESS)
            {
                info->BaseAddress       = wine_server_get_ptr( result.virtual_query.base );
                info->AllocationBase    = wine_server_get_ptr( result.virtual_query.alloc_base );
                info->RegionSize        = result.virtual_query.size;
                info->Protect           = result.virtual_query.prot;
                info->AllocationProtect = result.virtual_query.alloc_prot;
                info->State             = (DWORD)result.virtual_query.state << 12;
                info->Type              = (DWORD)result.virtual_query.alloc_type << 16;
#ifndef _WIN64
                if (result.virtual_query.base >= ~granularity_mask) return STATUS_INVALID_PARAMETER;
                if ((result.virtual_query.base + result.virtual_query.size) >> 32)  /* overflow */
                    info->RegionSize = ~granularity_mask - result.virtual_query.base;
#endif
                if (res_len) *res_len = sizeof(*info);
            }
            return result.virtual_query.status;
        }
    }

    if ((status = fill_basic_memory_info( addr, info ))) return status;

    if (res_len) *res_len = sizeof(*info);
    return STATUS_SUCCESS;
}

static unsigned int get_memory_region_info( HANDLE process, LPCVOID addr, MEMORY_REGION_INFORMATION *info,
                                            SIZE_T len, SIZE_T *res_len, BOOL is_ex )
{
    SIZE_T min_len = is_ex ? FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId)
                           : FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize);
    MEMORY_REGION_INFORMATION local;
    char *base, *region_start, *region_end;
    struct file_view *view;
    BYTE vprot, vprot_mask;
    BOOL fake_reserved, is_self = FALSE;
    NTSTATUS status;
    sigset_t sigset;
    SIZE_T size, out_len;

    if (len < min_len)
        return STATUS_INFO_LENGTH_MISMATCH;

    base = ROUND_ADDR( addr, page_mask );
    if (is_beyond_limit( base, 1, working_set_limit )) return STATUS_INVALID_PARAMETER;

    if ((status = check_process_vm_access( process, PROCESS_QUERY_LIMITED_INFORMATION, &is_self )))
        return status;
    if (!is_self)
    {
        FIXME("Unimplemented for other processes.\n");
        return STATUS_NOT_IMPLEMENTED;
    }

    memset( &local, 0, sizeof(local) );

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if ((view = get_memory_region_size( base, &region_start, &region_end, &fake_reserved )))
    {
        local.AllocationBase = view->base;
        local.AllocationProtect = get_win32_prot( view->protect, view->protect );
        if (is_ex)
        {
            ULONG rtype = 0;
            if (view->protect & VPROT_PHYSICAL) rtype |= 0x10;             /* MappedPhysical */
            else if (is_view_valloc( view )) rtype |= 0x01;                /* Private */
            else if (view->protect & SEC_IMAGE) rtype |= 0x04;             /* MappedImage */
            else if (view->protect & SEC_FILE) rtype |= 0x02;              /* MappedDataFile */
            else rtype |= 0x08;                                            /* MappedPageFile */
            if (view->protect & VPROT_FREE_PLACEHOLDER) rtype |= 0x100;    /* PlaceholderReservation */
            if (view->protect & VPROT_WRITEWATCH) rtype |= 0x400;          /* MappedWriteWatch */
            local.RegionType = rtype;
        }
        else
        {
            /* Class 3 (MemoryRegionInformation) stores high-bit MEM_* type (low bits 0..5 are 0) */
            if (is_view_valloc( view )) local.RegionType = MEM_PRIVATE;
            else if (view->protect & SEC_IMAGE) local.RegionType = MEM_IMAGE;
            else if (!(view->protect & SEC_FILE) && len >= sizeof(*info)) local.RegionType = 0x08000000;
            else local.RegionType = MEM_MAPPED;
        }
        local.RegionSize = view->size;
        if (len >= FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId))
        {
            base = region_start;
            local.CommitSize = 0;
            vprot_mask = VPROT_COMMITTED;
            if (!is_view_valloc( view )) vprot_mask |= VPROT_WRITECOPY | VPROT_COW_BROKEN;
            while (base != region_end &&
                   (size = get_committed_size( view, base, ~(size_t)0, &vprot, vprot_mask )))
            {
                if (is_view_valloc( view ))
                {
                    if (vprot & VPROT_COMMITTED) local.CommitSize += size;
                }
                else if ((vprot & VPROT_COMMITTED) && (vprot & (VPROT_WRITECOPY | VPROT_COW_BROKEN)))
                    local.CommitSize += size;
                base += size;
            }
        }
        local.PartitionId = 0;
        local.NodePreference = ~(ULONG_PTR)0;
    }
    else
    {
        if (!fake_reserved)
        {
            server_leave_uninterrupted_section( &virtual_mutex, &sigset );
            return STATUS_INVALID_ADDRESS;
        }
        local.AllocationBase = region_start;
        local.AllocationProtect = PAGE_NOACCESS;
        local.RegionType = is_ex ? 0x01 : MEM_PRIVATE;
        local.RegionSize = region_end - region_start;
        local.CommitSize = 0;
        local.PartitionId = 0;
        local.NodePreference = ~(ULONG_PTR)0;
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (len >= sizeof(*info))
        out_len = sizeof(*info);
    else if (len >= FIELD_OFFSET(MEMORY_REGION_INFORMATION, NodePreference))
        out_len = FIELD_OFFSET(MEMORY_REGION_INFORMATION, NodePreference);
    else if (len >= FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId))
        out_len = FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId);
    else
        out_len = FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize);

    memcpy( info, &local, out_len );
    if (res_len) *res_len = out_len;
    return STATUS_SUCCESS;
}

static unsigned int vprot_to_mm_prot( BYTE vprot )
{
    unsigned int mm;

    if (vprot & VPROT_EXEC)
    {
        if (vprot & VPROT_WRITECOPY) mm = 7; /* MM_EXECUTE_WRITECOPY */
        else if (vprot & VPROT_WRITE) mm = 6; /* MM_EXECUTE_READWRITE */
        else if (vprot & VPROT_READ) mm = 3; /* MM_EXECUTE_READ */
        else mm = 2; /* MM_EXECUTE */
    }
    else
    {
        if (vprot & VPROT_WRITECOPY) mm = 5; /* MM_WRITECOPY */
        else if (vprot & VPROT_WRITE) mm = 4; /* MM_READWRITE */
        else if (vprot & VPROT_READ) mm = 1; /* MM_READONLY */
        else mm = 0; /* MM_ZERO_ACCESS */
    }
    if (vprot & VPROT_GUARD) mm |= 0x10;
    return mm;
}

static NTSTATUS get_working_set_info( HANDLE process, MEMORY_WORKING_SET_INFORMATION *info,
                                      SIZE_T len, SIZE_T *res_len )
{
    SIZE_T max_entries, total_entries = 0;
    struct file_view *view;
    BOOL is_self = FALSE;
    NTSTATUS status;
    sigset_t sigset;

    if (len < FIELD_OFFSET(MEMORY_WORKING_SET_INFORMATION, WorkingSetInfo))
        return STATUS_INFO_LENGTH_MISMATCH;

    if ((status = check_process_vm_access( process, PROCESS_QUERY_INFORMATION, &is_self )))
        return status;
    if (!is_self)
    {
        FIXME( "(process=%p) Unimplemented for remote processes\n", process );
        return STATUS_NOT_IMPLEMENTED;
    }

    max_entries = (len - FIELD_OFFSET(MEMORY_WORKING_SET_INFORMATION, WorkingSetInfo)) /
                  sizeof(MEMORY_WORKING_SET_BLOCK);

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    RB_FOR_EACH_ENTRY( view, &views_tree, struct file_view, entry )
    {
        char *p = view->base;
        char *end = p + view->size;
        while (p < end)
        {
            BYTE vprot;
            SIZE_T run = get_committed_size( view, p, end - p, &vprot, (BYTE)~(VPROT_WRITEWATCH | VPROT_COW_BROKEN) );
            if (!run) break;
            if ((vprot & VPROT_COMMITTED) && !(vprot & VPROT_GUARD) && (vprot & 0x0f))
            {
                char *q;
                for (q = p; q < p + run; q += page_size)
                {
                    if (total_entries < max_entries)
                    {
                        MEMORY_WORKING_SET_BLOCK blk;
                        blk.Flags = 0;
                        blk.Protection = vprot_to_mm_prot( vprot );
                        blk.Shared = !is_view_valloc( view );
                        blk.ShareCount = blk.Shared ? 1 : 0;
                        blk.VirtualPage = (ULONG_PTR)q >> page_shift;
                        info->WorkingSetInfo[total_entries] = blk;
                    }
                    total_entries++;
                }
            }
            p += run;
        }
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    info->NumberOfEntries = total_entries;
    if (res_len) *res_len = FIELD_OFFSET(MEMORY_WORKING_SET_INFORMATION, WorkingSetInfo) +
                            total_entries * sizeof(MEMORY_WORKING_SET_BLOCK);
    return (total_entries > max_entries) ? STATUS_INFO_LENGTH_MISMATCH : STATUS_SUCCESS;
}

static NTSTATUS get_shared_commit_info( HANDLE process, LPCVOID addr,
                                        MEMORY_SHARED_COMMIT_INFORMATION *info,
                                        SIZE_T len, SIZE_T *res_len )
{
    struct file_view *view;
    BOOL is_self = FALSE;
    NTSTATUS status;
    sigset_t sigset;
    char *base;
    SIZE_T commit_size = 0;

    if (len < sizeof(*info)) return STATUS_INFO_LENGTH_MISMATCH;

    base = ROUND_ADDR( addr, page_mask );
    if (is_beyond_limit( base, 1, working_set_limit )) return STATUS_INVALID_PARAMETER;

    if ((status = check_process_vm_access( process, PROCESS_QUERY_LIMITED_INFORMATION, &is_self )))
        return status;
    if (!is_self)
    {
        FIXME( "(process=%p) Unimplemented for remote processes\n", process );
        return STATUS_NOT_IMPLEMENTED;
    }

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if (!(view = find_view( base, 0 )) || is_view_valloc( view ) ||
        (view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_USER_SHARED_DATA)))
    {
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
        return STATUS_INVALID_ADDRESS;
    }

    if (view->protect & SEC_RESERVE)
    {
        char *p = view->base;
        char *end = p + view->size;
        while (p < end)
        {
            BYTE vprot;
            SIZE_T run = get_committed_size( view, p, end - p, &vprot, VPROT_COMMITTED );
            if (!run) break;
            if (vprot & VPROT_COMMITTED) commit_size += run;
            p += run;
        }
    }
    else commit_size = view->size;

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    info->CommitSize = commit_size;
    if (res_len) *res_len = sizeof(*info);
    return STATUS_SUCCESS;
}

struct working_set_info_ref
{
    char *addr;
    SIZE_T orig_index;
};

#if defined(HAVE_LIBPROCSTAT)
struct fill_working_set_info_data
{
    struct procstat *pstat;
    struct kinfo_proc *kip;
    unsigned int vmentry_count;
    struct kinfo_vmentry *vmentries;
};

static void init_fill_working_set_info_data( struct fill_working_set_info_data *d, char *end )
{
    unsigned int proc_count;

    d->kip = NULL;
    d->vmentry_count = 0;
    d->vmentries = NULL;

    if ((d->pstat = procstat_open_sysctl()))
        d->kip = procstat_getprocs( d->pstat, KERN_PROC_PID, getpid(), &proc_count );
    if (d->kip)
        d->vmentries = procstat_getvmmap( d->pstat, d->kip, &d->vmentry_count );
    if (!d->vmentries)
        WARN( "couldn't get process vmmap, errno %d\n", errno );
}

static void free_fill_working_set_info_data( struct fill_working_set_info_data *d )
{
    if (d->vmentries)
        procstat_freevmmap( d->pstat, d->vmentries );
    if (d->kip)
        procstat_freeprocs( d->pstat, d->kip );
    if (d->pstat)
        procstat_close( d->pstat );
}

static void fill_working_set_info( struct fill_working_set_info_data *d, struct file_view *view, BYTE vprot,
                                   struct working_set_info_ref *ref, SIZE_T count,
                                   MEMORY_WORKING_SET_EX_INFORMATION *info )
{
    SIZE_T i;
    int j;

    for (i = 0; i < count; ++i)
    {
        MEMORY_WORKING_SET_EX_INFORMATION *p = &info[ref[i].orig_index];
        struct kinfo_vmentry *entry = NULL;

        for (j = 0; j < d->vmentry_count; j++)
        {
            if (d->vmentries[j].kve_start <= (ULONG_PTR)p->VirtualAddress && (ULONG_PTR)p->VirtualAddress <= d->vmentries[j].kve_end)
            {
                entry = &d->vmentries[j];
                break;
            }
        }

        p->VirtualAttributes.Valid = !(vprot & VPROT_GUARD) && (vprot & 0x0f) && entry && entry->kve_type != KVME_TYPE_SWAP;
        p->VirtualAttributes.Shared = !is_view_valloc( view );
        if (p->VirtualAttributes.Shared && p->VirtualAttributes.Valid)
            p->VirtualAttributes.ShareCount = 1; /* FIXME */
        if (p->VirtualAttributes.Valid)
            p->VirtualAttributes.Win32Protection = get_win32_prot( vprot, view->protect );
    }
}
#else
struct fill_working_set_info_data
{
    UINT64 pm_buffer[256];
    SIZE_T buffer_start;
    ssize_t buffer_len;
    SIZE_T end_page;
};

static void init_fill_working_set_info_data( struct fill_working_set_info_data *d, char *end )
{
    d->buffer_start = 0;
    d->buffer_len = 0;
    d->end_page = (UINT_PTR)end / host_page_size;
    memset( d->pm_buffer, 0, sizeof(d->pm_buffer) );

    get_pagemap_fd();
}

static void free_fill_working_set_info_data( struct fill_working_set_info_data *d )
{
}

static void fill_working_set_info( struct fill_working_set_info_data *d, struct file_view *view, BYTE vprot,
                                   struct working_set_info_ref *ref, SIZE_T count,
                                   MEMORY_WORKING_SET_EX_INFORMATION *info )
{
    MEMORY_WORKING_SET_EX_INFORMATION *p;
    UINT64 pagemap;
    SIZE_T i, page;
    ssize_t len;

    for (i = 0; i < count; ++i)
    {
        page = (UINT_PTR)ref[i].addr / host_page_size;
        p = &info[ref[i].orig_index];

        assert(page >= d->buffer_start);
        if (page >= d->buffer_start + d->buffer_len)
        {
            d->buffer_start = page;
            len = min( sizeof(d->pm_buffer), (d->end_page - page) * sizeof(pagemap) );
            if (pagemap_fd != -1)
            {
                d->buffer_len = pread( pagemap_fd, d->pm_buffer, len, page * sizeof(pagemap) );
                if (d->buffer_len != len)
                {
                    d->buffer_len = max( d->buffer_len, 0 );
                    memset( d->pm_buffer + d->buffer_len / sizeof(pagemap), 0, len - d->buffer_len );
                }
            }
            d->buffer_len = len / sizeof(pagemap);
        }
        pagemap = d->pm_buffer[page - d->buffer_start];

        p->VirtualAttributes.Valid = !(vprot & VPROT_GUARD) && (vprot & 0x0f) && (pagemap >> 63);
        p->VirtualAttributes.Shared = !is_view_valloc( view ) && ((pagemap >> 61) & 1);
        if (p->VirtualAttributes.Shared && p->VirtualAttributes.Valid)
            p->VirtualAttributes.ShareCount = 1; /* FIXME */
        if (p->VirtualAttributes.Valid)
        {
            size_t idx = (ref[i].addr - (char *)view->base) >> page_shift;
            p->VirtualAttributes.Win32Protection = get_win32_prot( vprot, view->protect );
            p->VirtualAttributes.Locked = !!lock_get_bits( view, idx );
        }
    }
}
#endif

static int compare_working_set_info_ref( const void *a, const void *b )
{
    const struct working_set_info_ref *r1 = a, *r2 = b;

    if (r1->addr < r2->addr) return -1;
    return r1->addr > r2->addr;
}

static NTSTATUS get_working_set_ex( HANDLE process, LPCVOID addr,
                                    MEMORY_WORKING_SET_EX_INFORMATION *info,
                                    SIZE_T len, SIZE_T *res_len )
{
    struct working_set_info_ref ref_buffer[256], *ref = ref_buffer, *r;
    struct fill_working_set_info_data data;
    char *start, *end;
    SIZE_T i, count;
    struct file_view *view, *prev_view;
    sigset_t sigset;
    BYTE vprot;

    BOOL is_self = FALSE;
    NTSTATUS status;

    if (len < sizeof(*info)) return STATUS_INFO_LENGTH_MISMATCH;

    if ((status = check_process_vm_access( process, PROCESS_QUERY_INFORMATION, &is_self )))
        return status;
    if (!is_self)
    {
        FIXME( "(process=%p,addr=%p) Unimplemented information class: MemoryWorkingSetExInformation\n", process, addr );
        return STATUS_INVALID_INFO_CLASS;
    }

    count = len / sizeof(*info);

    if (count > ARRAY_SIZE(ref_buffer)) ref = malloc( count * sizeof(*ref) );
    for (i = 0; i < count; ++i)
    {
        ref[i].orig_index = i;
        ref[i].addr = ROUND_ADDR( info[i].VirtualAddress, page_mask );
        info[i].VirtualAttributes.Flags = 0;
    }
    qsort( ref, count, sizeof(*ref), compare_working_set_info_ref );
    start = ref[0].addr;
    end = ref[count - 1].addr + page_size;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    init_fill_working_set_info_data( &data, end );

    view = find_view_range( start, end - start );
    while (view && (char *)view->base > start)
    {
        prev_view = RB_ENTRY_VALUE( rb_prev( &view->entry ), struct file_view, entry );
        if (!prev_view || (char *)prev_view->base + prev_view->size <= start) break;
        view = prev_view;
    }

    r = ref;
    while (view && (char *)view->base < end)
    {
        if (start < (char *)view->base) start = view->base;
        while (r != ref + count && r->addr < start) ++r;
        while (start != (char *)view->base + view->size && r != ref + count
               && r->addr < (char *)view->base + view->size)
        {
            start += get_committed_size( view, start, end - start, &vprot, (BYTE)~(VPROT_WRITEWATCH | VPROT_COW_BROKEN) );
            i = 0;
            while (r + i != ref + count && r[i].addr < start) ++i;
            if (vprot & VPROT_COMMITTED) fill_working_set_info( &data, view, vprot, r, i, info );
            r += i;
        }
        if (r == ref + count) break;
        view = RB_ENTRY_VALUE( rb_next( &view->entry ), struct file_view, entry );
    }

    free_fill_working_set_info_data( &data );
    if (ref != ref_buffer) free( ref );
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (res_len)
        *res_len = len;
    return STATUS_SUCCESS;
}

static unsigned int get_memory_section_name( HANDLE process, LPCVOID addr,
                                             MEMORY_SECTION_NAME *info, SIZE_T len, SIZE_T *ret_len )
{
    unsigned int status;

    if (!info) return STATUS_ACCESS_VIOLATION;

    SERVER_START_REQ( get_mapping_filename )
    {
        req->process = wine_server_obj_handle( process );
        req->addr = wine_server_client_ptr( addr );
        if (len > sizeof(*info) + sizeof(WCHAR))
            wine_server_set_reply( req, info + 1, len - sizeof(*info) - sizeof(WCHAR) );
        status = wine_server_call( req );
        if (!status || status == STATUS_BUFFER_OVERFLOW)
        {
            if (ret_len) *ret_len = sizeof(*info) + reply->len + sizeof(WCHAR);
            if (len < sizeof(*info)) status = STATUS_INFO_LENGTH_MISMATCH;
            if (!status)
            {
                info->SectionFileName.Buffer = (WCHAR *)(info + 1);
                info->SectionFileName.Length = reply->len;
                info->SectionFileName.MaximumLength = reply->len + sizeof(WCHAR);
                info->SectionFileName.Buffer[reply->len / sizeof(WCHAR)] = 0;
            }
        }
    }
    SERVER_END_REQ;
    return status;
}

static unsigned int get_memory_image_info( HANDLE process, LPCVOID addr, MEMORY_IMAGE_INFORMATION *info,
                                           SIZE_T len, SIZE_T *res_len )
{
    MEMORY_IMAGE_INFORMATION local;
    unsigned int status;

    if (len < sizeof(*info)) return STATUS_INFO_LENGTH_MISMATCH;
    if (is_beyond_limit( ROUND_ADDR( addr, page_mask ), 1, working_set_limit ))
        return STATUS_INVALID_PARAMETER;

    memset( &local, 0, sizeof(local) );

    SERVER_START_REQ( get_image_view_info )
    {
        req->process = wine_server_obj_handle( process );
        req->addr = wine_server_client_ptr( addr );
        status = wine_server_call( req );
        if (!status && reply->base)
        {
            local.ImageBase = wine_server_get_ptr( reply->base );
            local.SizeOfImage = reply->size;
            local.ImageFlags = reply->flags;
            local.ImageSigningLevel = 12;
        }
    }
    SERVER_END_REQ;

    if (status == STATUS_NOT_MAPPED_VIEW)
    {
        MEMORY_BASIC_INFORMATION basic_info;

        status = get_basic_memory_info( process, addr, &basic_info, sizeof(basic_info), NULL );
        if (status || basic_info.State == MEM_FREE) return STATUS_INVALID_ADDRESS;
    }

    if (!status)
    {
        *info = local;
        if (res_len) *res_len = sizeof(*info);
    }
    return status;
}


/***********************************************************************
 *             NtQueryVirtualMemory   (NTDLL.@)
 *             ZwQueryVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryVirtualMemory( HANDLE process, LPCVOID addr,
                                      MEMORY_INFORMATION_CLASS info_class,
                                      PVOID buffer, SIZE_T len, SIZE_T *res_len )
{
    SIZE_T min_len = 0;
    NTSTATUS status;

    TRACE("(%p, %p, info_class=%d, %p, %ld, %p)\n",
          process, addr, info_class, buffer, len, res_len);

    /* Wine internal unixlib classes bypass standard Windows class validation */
    switch (info_class)
    {
    case MemoryWineLoadUnixLib:
    case MemoryWineLoadUnixLibWow64:
        if (len != sizeof(unixlib_handle_t)) return STATUS_INFO_LENGTH_MISMATCH;
        if (process == GetCurrentProcess())
        {
            void *module = (void *)addr;
            const void *funcs = NULL;

            status = load_builtin_unixlib( module, info_class == MemoryWineLoadUnixLibWow64, &funcs );
            if (!status) *(unixlib_handle_t *)buffer = (UINT_PTR)funcs;
            return status;
        }
        return STATUS_INVALID_HANDLE;

    case MemoryWineLoadUnixLibByName:
    case MemoryWineLoadUnixLibByNameWow64:
        if (process == GetCurrentProcess())
        {
            UINT64 res[2];
            const UNICODE_STRING *name = addr;
            NTSTATUS (*entry)(void) = NULL;
            const void *funcs;
            void *handle;

            if ((status = load_unixlib_by_name( name, &handle ))) return status;
            res[0] = (UINT_PTR)handle;
            if (!(status = get_unixlib_funcs( handle, info_class == MemoryWineLoadUnixLibByNameWow64,
                                              &funcs, &entry )))
            {
                res[1] = (UINT_PTR)funcs;
                if (entry) status = entry();
            }
            if (status) dlclose( handle );
            else memcpy( buffer, res, min( len, sizeof(res) ));
            return status;
        }
        return STATUS_INVALID_HANDLE;

    case MemoryWineUnloadUnixLib:
        if (process == GetCurrentProcess())
        {
            const unixlib_module_t *handle = addr;

            if (!dlclose( (void *)(UINT_PTR)*handle )) return STATUS_SUCCESS;
        }
        return STATUS_INVALID_HANDLE;

    default:
        break;
    }

    /* Stage 1: Information class & minimum length switch BEFORE buffer probe or handle lookup */
    switch (info_class)
    {
    case MemoryBasicInformation:
    case MemoryPrivilegedBasicInformation:
        min_len = sizeof(MEMORY_BASIC_INFORMATION);
        break;
    case MemoryWorkingSetInformation:
        min_len = FIELD_OFFSET(MEMORY_WORKING_SET_INFORMATION, WorkingSetInfo);
        break;
    case MemoryMappedFilenameInformation:
        min_len = 0;
        break;
    case MemoryRegionInformation:
        min_len = FIELD_OFFSET(MEMORY_REGION_INFORMATION, CommitSize);
        break;
    case MemoryWorkingSetExInformation:
        min_len = sizeof(MEMORY_WORKING_SET_EX_INFORMATION);
        break;
    case MemorySharedCommitInformation:
        min_len = sizeof(MEMORY_SHARED_COMMIT_INFORMATION);
        break;
    case MemoryImageInformation:
        min_len = sizeof(MEMORY_IMAGE_INFORMATION);
        break;
    case MemoryRegionInformationEx:
        min_len = FIELD_OFFSET(MEMORY_REGION_INFORMATION, PartitionId);
        break;
    case MemoryPhysicalContiguityInformation:
        min_len = sizeof(MEMORY_PHYSICAL_CONTIGUITY_INFORMATION);
        break;
    case MemoryBadInformation:
        min_len = 0;
        break;
    case MemoryBadInformationAllProcesses:
        return STATUS_NOT_SUPPORTED;
    case MemoryImageExtensionInformation:
        min_len = sizeof(MEMORY_IMAGE_EXTENSION_INFORMATION);
        break;
    case MemoryEnclaveImageInformation:
    case MemoryBasicInformationCapped:
    default:
        FIXME("(%p,%p,info_class=%d,%p,%ld,%p) Unknown information class\n",
              process, addr, info_class, buffer, len, res_len);
        return STATUS_INVALID_INFO_CLASS;
    }

    if (len < min_len) return STATUS_INFO_LENGTH_MISMATCH;

    /* Stage 2: Probe output buffer and optional ReturnLength for write */
    if (len && (!buffer || !virtual_check_buffer_for_write( buffer, len )))
        return STATUS_ACCESS_VIOLATION;
    if (res_len)
    {
        __TRY
        {
            *(SIZE_T volatile *)res_len = *(SIZE_T volatile *)res_len;
        }
        __EXCEPT
        {
            return STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }

    /* Stage 3 & 4: Per-class dispatch */
    switch (info_class)
    {
    case MemoryBasicInformation:
    case MemoryPrivilegedBasicInformation:
        return get_basic_memory_info( process, addr, buffer, len, res_len );

    case MemoryWorkingSetInformation:
        return get_working_set_info( process, buffer, len, res_len );

    case MemoryMappedFilenameInformation:
        return get_memory_section_name( process, addr, buffer, len, res_len );

    case MemoryRegionInformation:
        return get_memory_region_info( process, addr, buffer, len, res_len, FALSE );

    case MemoryWorkingSetExInformation:
        return get_working_set_ex( process, addr, buffer, len, res_len );

    case MemorySharedCommitInformation:
        return get_shared_commit_info( process, addr, buffer, len, res_len );

    case MemoryImageInformation:
        return get_memory_image_info( process, addr, buffer, len, res_len );

    case MemoryRegionInformationEx:
        return get_memory_region_info( process, addr, buffer, len, res_len, TRUE );

    case MemoryPhysicalContiguityInformation:
    {
        BOOL is_self = FALSE;
        if (is_beyond_limit( ROUND_ADDR( addr, page_mask ), 1, working_set_limit ))
            return STATUS_INVALID_PARAMETER;
        if ((status = check_process_vm_access( process, PROCESS_QUERY_INFORMATION, &is_self )))
            return status;
        return STATUS_NOT_SUPPORTED;
    }

    case MemoryBadInformation:
    {
        BOOL is_self = FALSE;
        if (addr) return STATUS_INVALID_PARAMETER;
        if ((status = check_process_vm_access( process, PROCESS_QUERY_LIMITED_INFORMATION, &is_self )))
            return status;
        if (res_len) *res_len = 0;
        return STATUS_SUCCESS;
    }

    case MemoryImageExtensionInformation:
    {
        MEMORY_IMAGE_INFORMATION img;
        if (!addr || is_beyond_limit( ROUND_ADDR( addr, page_mask ), 1, working_set_limit ))
            return STATUS_INVALID_PARAMETER;
        status = get_memory_image_info( process, addr, &img, sizeof(img), NULL );
        if (status) return status;
        if (!img.ImageBase) return STATUS_INVALID_ADDRESS;
        return STATUS_NOT_SUPPORTED;
    }

    default:
        return STATUS_INVALID_INFO_CLASS;
    }
}


static NTSTATUS check_process_vm_access( HANDLE process, ACCESS_MASK access, BOOL *is_self )
{
    NTSTATUS status;

    if (process == NtCurrentProcess())
    {
        if (is_self) *is_self = TRUE;
        return STATUS_SUCCESS;
    }
    SERVER_START_REQ( check_vm_access )
    {
        req->process = wine_server_obj_handle( process );
        req->access  = access;
        status = wine_server_call( req );
        if (!status && is_self) *is_self = reply->is_self;
    }
    SERVER_END_REQ;
    return status;
}

static NTSTATUS check_lock_memory_privilege(void)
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
    privs.Privilege[0].Luid.LowPart = SE_LOCK_MEMORY_PRIVILEGE;
    privs.Privilege[0].Luid.HighPart = 0;
    privs.Privilege[0].Attributes = 0;

    status = NtPrivilegeCheck( token, &privs, &has_priv );
    NtClose( token );
    if (!status && !has_priv) status = STATUS_PRIVILEGE_NOT_HELD;
    return status;
}

/***********************************************************************
 *             NtLockVirtualMemory   (NTDLL.@)
 *             ZwLockVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtLockVirtualMemory( HANDLE process, PVOID *addr_ptr, SIZE_T *size_ptr, ULONG map_type )
{
    unsigned int status = STATUS_SUCCESS;
    void *orig_addr, *base;
    SIZE_T orig_size, size;
    BOOL is_self = FALSE;
    sigset_t sigset;
    char *p, *end;

    /* Stage 1: Validate MapType first (1, 2, or 3) */
    if (!map_type || (map_type & ~(MAP_PROCESS | MAP_SYSTEM)))
        return STATUS_INVALID_PARAMETER;

    /* Stage 2: Probe BaseAddress and RegionSize for write */
    __TRY
    {
        orig_addr = *(PVOID volatile *)addr_ptr;
        orig_size = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)addr_ptr = orig_addr;
        *(SIZE_T volatile *)size_ptr = orig_size;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    /* Stage 3: Bounds validation */
    if (!orig_size || ((UINT_PTR)orig_addr + orig_size - 1 < (UINT_PTR)orig_addr) ||
        is_beyond_limit( orig_addr, orig_size, address_space_limit ))
        return STATUS_INVALID_PARAMETER;

    /* Stage 4: Validate ProcessHandle (PROCESS_VM_OPERATION) */
    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;

    /* Stage 5: Check SeLockMemoryPrivilege for MAP_SYSTEM */
    if ((map_type & MAP_SYSTEM) && (status = check_lock_memory_privilege()))
        return status;

    if (!is_self)
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.virtual_lock.type = APC_VIRTUAL_LOCK;
        call.virtual_lock.addr = wine_server_client_ptr( orig_addr );
        call.virtual_lock.size = orig_size;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_lock.status == STATUS_SUCCESS)
        {
            *addr_ptr = wine_server_get_ptr( result.virtual_lock.addr );
            *size_ptr = result.virtual_lock.size;
        }
        return result.virtual_lock.status;
    }

    size = ROUND_SIZE( orig_addr, orig_size, page_mask );
    base = ROUND_ADDR( orig_addr, page_mask );
    end = (char *)base + size;

    {
        size_t npages = size >> page_shift;
        BYTE stack_ww[64];
        BYTE *ww_map = (npages <= ARRAY_SIZE(stack_ww)) ? stack_ww : malloc( npages );
        size_t idx;

        if (!ww_map) return STATUS_NO_MEMORY;

        server_enter_uninterrupted_section( &virtual_mutex, &sigset );

        /* Pass 1: Verify every page is mapped, committed, accessible, and check for PAGE_GUARD */
        for (p = base, idx = 0; p < end; p += page_size, idx++)
        {
            struct file_view *view = find_view( p, 0 );
            BYTE vprot;

            if (!view || (view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_PHYSICAL)))
            {
                status = STATUS_ACCESS_VIOLATION;
                break;
            }
            vprot = get_page_vprot( p );
            if (!(vprot & VPROT_COMMITTED) || !(vprot & 0x0f))
            {
                status = STATUS_ACCESS_VIOLATION;
                break;
            }
            if (vprot & VPROT_GUARD)
            {
                /* Locking a PAGE_GUARD page clears PAGE_GUARD and fails with STATUS_GUARD_PAGE_VIOLATION
                   without triggering write-watch */
                set_page_vprot_bits( p, page_size, 0, VPROT_GUARD );
                mprotect_range( p, page_size, 0, 0 );
                status = STATUS_GUARD_PAGE_VIOLATION;
                break;
            }
            ww_map[idx] = ((view->protect & VPROT_WRITEWATCH) && (vprot & VPROT_WRITE)) ? 1 : 0;
        }

        if (!status && !use_kernel_writewatch)
        {
            for (p = base, idx = 0; p < end; p += page_size, idx++)
            {
                if (ww_map[idx] && (get_page_vprot( p ) & VPROT_WRITEWATCH))
                {
                    set_page_vprot_bits( p, page_size, 0, VPROT_WRITEWATCH );
                    mprotect_range( p, page_size, 0, 0 );
                }
            }
        }

        server_leave_uninterrupted_section( &virtual_mutex, &sigset );

        if (!status)
        {
            /* Pass 2 (outside virtual_mutex): Fault in pages without risk of fault-handler deadlock */
            for (p = base, idx = 0; p < end; p += page_size, idx++)
            {
                if (ww_map[idx] && use_kernel_writewatch)
                {
                    __TRY
                    {
                        __sync_fetch_and_or( (volatile char *)p, 0 );
                    }
                    __EXCEPT
                    {
                        status = STATUS_ACCESS_VIOLATION;
                    }
                    __ENDTRY
                }
                else
                {
                    __TRY
                    {
                        (void)*(volatile char *)p;
                    }
                    __EXCEPT
                    {
                        status = STATUS_ACCESS_VIOLATION;
                    }
                    __ENDTRY
                }
                if (status) break;
            }
        }

        if (ww_map != stack_ww) free( ww_map );

        if (!status)
        {
            /* Pass 3: Re-verify pages under virtual_mutex, mlock, and record lock bits */
            server_enter_uninterrupted_section( &virtual_mutex, &sigset );
            for (p = base; p < end; p += page_size)
            {
                struct file_view *view = find_view( p, 0 );
                BYTE vprot;

                if (!view || (view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_PHYSICAL)))
                {
                    status = STATUS_ACCESS_VIOLATION;
                    break;
                }
                vprot = get_page_vprot( p );
                if (!(vprot & VPROT_COMMITTED) || !(vprot & 0x0f))
                {
                    status = STATUS_ACCESS_VIOLATION;
                    break;
                }
                if (vprot & VPROT_GUARD)
                {
                    set_page_vprot_bits( p, page_size, 0, VPROT_GUARD );
                    mprotect_range( p, page_size, 0, 0 );
                    status = STATUS_GUARD_PAGE_VIOLATION;
                    break;
                }
            }
            if (!status)
            {
                mlock( ROUND_ADDR( base, host_page_mask ), ROUND_SIZE( base, size, host_page_mask ) );
                for (p = base; p < end; p += page_size)
                {
                    struct file_view *view = find_view( p, 0 );
                    if (view) lock_set_bits( view, (p - (char *)view->base) >> page_shift, map_type );
                }
            }
            server_leave_uninterrupted_section( &virtual_mutex, &sigset );
        }
    }

    if (!status)
    {
        __TRY
        {
            *(PVOID volatile *)addr_ptr = base;
            *(SIZE_T volatile *)size_ptr = size;
        }
        __EXCEPT
        {
            status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }
    return status;
}


/***********************************************************************
 *             NtUnlockVirtualMemory   (NTDLL.@)
 *             ZwUnlockVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtUnlockVirtualMemory( HANDLE process, PVOID *addr_ptr, SIZE_T *size_ptr, ULONG map_type )
{
    unsigned int status = STATUS_SUCCESS;
    void *orig_addr, *base;
    SIZE_T orig_size, size;
    BOOL is_self = FALSE;
    sigset_t sigset;
    char *p, *end;

    /* Stage 1: Validate MapType first (1, 2, or 3) */
    if (!map_type || (map_type & ~(MAP_PROCESS | MAP_SYSTEM)))
        return STATUS_INVALID_PARAMETER;

    /* Stage 2: Probe BaseAddress and RegionSize for write */
    __TRY
    {
        orig_addr = *(PVOID volatile *)addr_ptr;
        orig_size = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)addr_ptr = orig_addr;
        *(SIZE_T volatile *)size_ptr = orig_size;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    /* Stage 3: Bounds validation */
    if (!orig_size || ((UINT_PTR)orig_addr + orig_size - 1 < (UINT_PTR)orig_addr) ||
        is_beyond_limit( orig_addr, orig_size, address_space_limit ))
        return STATUS_INVALID_PARAMETER;

    /* Stage 4: Validate ProcessHandle */
    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;

    /* Stage 5: Check SeLockMemoryPrivilege for MAP_SYSTEM */
    if ((map_type & MAP_SYSTEM) && (status = check_lock_memory_privilege()))
        return status;

    if (!is_self)
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.virtual_unlock.type = APC_VIRTUAL_UNLOCK;
        call.virtual_unlock.addr = wine_server_client_ptr( orig_addr );
        call.virtual_unlock.size = orig_size;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_unlock.status == STATUS_SUCCESS)
        {
            *addr_ptr = wine_server_get_ptr( result.virtual_unlock.addr );
            *size_ptr = result.virtual_unlock.size;
        }
        return result.virtual_unlock.status;
    }

    size = ROUND_SIZE( orig_addr, orig_size, page_mask );
    base = ROUND_ADDR( orig_addr, page_mask );
    end = (char *)base + size;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    for (p = base; p < end; p += page_size)
    {
        struct file_view *view = find_view( p, 0 );
        if (!view || (lock_get_bits( view, (p - (char *)view->base) >> page_shift ) & map_type) != map_type)
        {
            status = STATUS_NOT_LOCKED;
            break;
        }
    }

    if (!status)
    {
        for (p = base; p < end; p += page_size)
        {
            struct file_view *view = find_view( p, 0 );
            if (view)
            {
                size_t idx = (p - (char *)view->base) >> page_shift;
                lock_clear_bits( view, idx, map_type );
                if (!lock_get_bits( view, idx ))
                    munlock( ROUND_ADDR( p, host_page_mask ), host_page_size );
            }
        }
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (!status)
    {
        *addr_ptr = base;
        *size_ptr = size;
    }
    return status;
}


/***********************************************************************
 *             NtMapViewOfSection   (NTDLL.@)
 *             ZwMapViewOfSection   (NTDLL.@)
 */
NTSTATUS WINAPI NtMapViewOfSection( HANDLE handle, HANDLE process, PVOID *addr_ptr, ULONG_PTR zero_bits,
                                    SIZE_T commit_size, const LARGE_INTEGER *offset_ptr, SIZE_T *size_ptr,
                                    SECTION_INHERIT inherit, ULONG alloc_type, ULONG protect )
{
    static const ULONG allowed_alloc_mask = MEM_RESERVE | MEM_TOP_DOWN | MEM_LARGE_PAGES |
                                            MEM_DIFFERENT_IMAGE_BASE_OK | SEC_NO_CHANGE | AT_ROUND_TO_PAGE;
    unsigned int res, dummy_vprot;
    SIZE_T mask = granularity_mask;
    LARGE_INTEGER offset;
    ULONG numa_node;
    SIZE_T size_val;
    void *addr_val;

    /* Stage 1: Validate Win32Protect FIRST */
    if ((res = get_vprot_flags( protect, &dummy_vprot, FALSE )))
        return res;

    /* Stage 2: Validate InheritDisposition (ViewShare=1 or ViewUnmap=2) */
    if (inherit != ViewShare && inherit != ViewUnmap)
        return STATUS_INVALID_PARAMETER_8;

    /* Stage 3: Validate AllocationType (NUMA node in bits 0..6, reject MEM_COMMIT) */
    numa_node = alloc_type & 0x7f;
    if (numa_node > 1) return STATUS_INVALID_PARAMETER_9;
    alloc_type &= ~0x7fu;
    if ((alloc_type & MEM_COMMIT) || (alloc_type & ~allowed_alloc_mask))
        return STATUS_INVALID_PARAMETER_9;

    __TRY
    {
        addr_val = *(PVOID volatile *)addr_ptr;
        size_val = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)addr_ptr = addr_val;
        *(SIZE_T volatile *)size_ptr = size_val;
        offset.QuadPart = offset_ptr ? offset_ptr->QuadPart : 0;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    TRACE("handle=%p process=%p addr=%p off=%s size=0x%lx alloc_type=0x%x access=0x%x\n",
          handle, process, addr_val, wine_dbgstr_longlong(offset.QuadPart), size_val, alloc_type, protect );

    /* Check parameters */
    if ((zero_bits > 21 && zero_bits < 32) || (zero_bits >= 32 && zero_bits < 0x400))
        return STATUS_INVALID_PARAMETER_4;

    /* If both addr_ptr and zero_bits are passed, they have match */
    if (zero_bits && zero_bits < 32 && ((UINT_PTR)addr_val >> (32 - zero_bits)))
        return STATUS_INVALID_PARAMETER_4;
    if (zero_bits >= 32 && ((UINT_PTR)addr_val & ~zero_bits))
        return STATUS_INVALID_PARAMETER_4;

    if (!is_win64 && !is_wow64())
    {
        if (zero_bits >= 32) return STATUS_INVALID_PARAMETER_4;
        if (alloc_type & AT_ROUND_TO_PAGE)
        {
            addr_val = ROUND_ADDR( addr_val, page_mask );
            *addr_ptr = addr_val;
            mask = page_mask;
        }
    }
    else if (alloc_type & AT_ROUND_TO_PAGE) return STATUS_INVALID_PARAMETER_9;

    if (offset.QuadPart < 0) return STATUS_INVALID_PARAMETER_6;
    if (addr_val)
    {
        if (offset.u.LowPart & mask) return STATUS_MAPPED_ALIGNMENT;
        if ((UINT_PTR)addr_val & mask) return STATUS_MAPPED_ALIGNMENT;
    }
    else if (offset_ptr && (offset.u.LowPart & mask))
    {
        SIZE_T delta = offset.u.LowPart & mask;
        offset.QuadPart -= delta;
        if (size_val)
        {
            if (size_val + delta < size_val) return STATUS_INVALID_VIEW_SIZE;
            size_val += delta;
        }
    }
    if ((UINT_PTR)addr_val & host_page_mask)
    {
        ERR( "unaligned placeholder at %p\n", addr_val );
        return STATUS_MAPPED_ALIGNMENT;
    }

    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        if (is_old_wow64() && !zero_bits) zero_bits = ~0u;

        memset( &call, 0, sizeof(call) );

        call.map_view.type         = APC_MAP_VIEW;
        call.map_view.handle       = wine_server_obj_handle( handle );
        call.map_view.addr         = wine_server_client_ptr( addr_val );
        call.map_view.size         = size_val;
        call.map_view.offset       = offset.QuadPart;
        call.map_view.zero_bits    = zero_bits;
        call.map_view.alloc_type   = alloc_type;
        call.map_view.prot         = protect;
        res = server_queue_process_apc( process, &call, &result );
        if (res != STATUS_SUCCESS) return res;

        if (NT_SUCCESS(result.map_view.status))
        {
            *addr_ptr = wine_server_get_ptr( result.map_view.addr );
            *size_ptr = result.map_view.size;
            if (offset_ptr && offset_ptr->QuadPart != offset.QuadPart)
            {
                __TRY { *(LARGE_INTEGER *)offset_ptr = offset; } __EXCEPT {} __ENDTRY
            }
        }
        return result.map_view.status;
    }

    res = virtual_map_section( handle, &addr_val, 0, get_zero_bits_limit( zero_bits ), commit_size,
                               offset_ptr ? &offset : NULL, &size_val, alloc_type, protect, 0 );
    if (NT_SUCCESS(res))
    {
        *addr_ptr = addr_val;
        *size_ptr = size_val;
        if (offset_ptr && offset_ptr->QuadPart != offset.QuadPart)
        {
            __TRY { *(LARGE_INTEGER *)offset_ptr = offset; } __EXCEPT {} __ENDTRY
        }
    }
    return res;
}

/***********************************************************************
 *             NtMapViewOfSectionEx   (NTDLL.@)
 *             ZwMapViewOfSectionEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtMapViewOfSectionEx( HANDLE handle, HANDLE process, PVOID *addr_ptr,
                                      const LARGE_INTEGER *offset_ptr, SIZE_T *size_ptr,
                                      ULONG alloc_type, ULONG protect,
                                      MEM_EXTENDED_PARAMETER *parameters, ULONG count )
{
    static const ULONG allowed_alloc_mask = MEM_RESERVE | MEM_TOP_DOWN | MEM_LARGE_PAGES |
                                            MEM_DIFFERENT_IMAGE_BASE_OK | SEC_NO_CHANGE |
                                            MEM_REPLACE_PLACEHOLDER | AT_ROUND_TO_PAGE;
    static const ULONG allowed_ext_mask = (1u << MemExtendedParameterAddressRequirements) |
                                          (1u << MemExtendedParameterNumaNode) |
                                          (1u << MemExtendedParameterAttributeFlags) |
                                          (1u << MemExtendedParameterImageMachine);
    ULONG_PTR limit_low = 0, limit_high = 0, align = 0;
    ULONG attributes = 0;
    USHORT machine = 0;
    unsigned int status, dummy_vprot;
    SIZE_T mask = granularity_mask;
    LARGE_INTEGER offset;
    SIZE_T size_val;
    void *addr_val;

    /* Validate Win32Protect first */
    if ((status = get_vprot_flags( protect, &dummy_vprot, FALSE )))
        return status;

    /* Validate AllocationType: no NUMA node bits in Ex, no MEM_COMMIT */
    if ((alloc_type & 0x7f) || (alloc_type & MEM_COMMIT) || (alloc_type & ~allowed_alloc_mask))
        return STATUS_INVALID_PARAMETER;

    __TRY
    {
        addr_val = *(PVOID volatile *)addr_ptr;
        size_val = *(SIZE_T volatile *)size_ptr;
        *(PVOID volatile *)addr_ptr = addr_val;
        *(SIZE_T volatile *)size_ptr = size_val;
        offset.QuadPart = offset_ptr ? offset_ptr->QuadPart : 0;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    TRACE( "handle=%p process=%p addr=%p off=%s size=0x%lx alloc_type=0x%x access=0x%x\n",
           handle, process, addr_val, wine_dbgstr_longlong(offset.QuadPart), size_val, alloc_type, protect );

    status = get_extended_params( parameters, count, allowed_ext_mask, FALSE, alloc_type,
                                  &limit_low, &limit_high, &align, &attributes, &machine );
    if (status) return status;

    if (align) return STATUS_INVALID_PARAMETER;
    if ((alloc_type & MEM_REPLACE_PLACEHOLDER) && (limit_low || limit_high)) return STATUS_INVALID_PARAMETER;
    if (addr_val && (limit_low || limit_high)) return STATUS_INVALID_PARAMETER;

    if (alloc_type & AT_ROUND_TO_PAGE)
    {
        if (is_win64 || is_wow64()) return STATUS_INVALID_PARAMETER;
        addr_val = ROUND_ADDR( addr_val, page_mask );
        *addr_ptr = addr_val;
        mask = page_mask;
    }

    if (alloc_type & MEM_REPLACE_PLACEHOLDER) mask = page_mask;
    if (offset.QuadPart < 0) return STATUS_INVALID_PARAMETER;
    if (addr_val)
    {
        if (offset.u.LowPart & mask) return STATUS_MAPPED_ALIGNMENT;
        if ((UINT_PTR)addr_val & mask) return STATUS_MAPPED_ALIGNMENT;
    }
    else if (offset_ptr && (offset.u.LowPart & mask))
    {
        SIZE_T delta = offset.u.LowPart & mask;
        offset.QuadPart -= delta;
        if (size_val)
        {
            if (size_val + delta < size_val) return STATUS_INVALID_VIEW_SIZE;
            size_val += delta;
        }
    }
    if ((UINT_PTR)addr_val & host_page_mask)
    {
        ERR( "unaligned placeholder at %p\n", addr_val );
        return STATUS_MAPPED_ALIGNMENT;
    }

    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        if (is_old_wow64() && !limit_high && !addr_val) limit_high = ~0u;

        memset( &call, 0, sizeof(call) );

        call.map_view_ex.type         = APC_MAP_VIEW_EX;
        call.map_view_ex.handle       = wine_server_obj_handle( handle );
        call.map_view_ex.addr         = wine_server_client_ptr( addr_val );
        call.map_view_ex.size         = size_val;
        call.map_view_ex.offset       = offset.QuadPart;
        call.map_view_ex.limit_low    = limit_low;
        call.map_view_ex.limit_high   = limit_high;
        call.map_view_ex.alloc_type   = alloc_type;
        call.map_view_ex.prot         = protect;
        call.map_view_ex.machine      = machine;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (NT_SUCCESS(result.map_view_ex.status))
        {
            *addr_ptr = wine_server_get_ptr( result.map_view_ex.addr );
            *size_ptr = result.map_view_ex.size;
            if (offset_ptr && offset_ptr->QuadPart != offset.QuadPart)
            {
                __TRY { *(LARGE_INTEGER *)offset_ptr = offset; } __EXCEPT {} __ENDTRY
            }
        }
        return result.map_view_ex.status;
    }

    status = virtual_map_section( handle, &addr_val, limit_low, limit_high, 0,
                                  offset_ptr ? &offset : NULL, &size_val, alloc_type, protect, machine );
    if (NT_SUCCESS(status))
    {
        *addr_ptr = addr_val;
        *size_ptr = size_val;
        if (offset_ptr && offset_ptr->QuadPart != offset.QuadPart)
        {
            __TRY { *(LARGE_INTEGER *)offset_ptr = offset; } __EXCEPT {} __ENDTRY
        }
    }
    return status;
}


/***********************************************************************
 *             unmap_view_of_section
 *
 * NtUnmapViewOfSection[Ex] implementation.
 */
static NTSTATUS unmap_view_of_section( HANDLE process, PVOID addr, ULONG flags )
{
    struct file_view *view;
    unsigned int status = STATUS_NOT_MAPPED_VIEW;
    sigset_t sigset;

    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.unmap_view.type = APC_UNMAP_VIEW;
        call.unmap_view.addr = wine_server_client_ptr( addr );
        call.unmap_view.flags = flags;
        status = server_queue_process_apc( process, &call, &result );
        if (status == STATUS_SUCCESS) status = result.unmap_view.status;
        return status;
    }

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!(view = find_view( addr, 0 )) || is_view_valloc( view )) goto done;

    if (flags & MEM_PRESERVE_PLACEHOLDER && !(view->protect & VPROT_PLACEHOLDER))
    {
        status = STATUS_CONFLICTING_ADDRESSES;
        goto done;
    }
    if (view->protect & VPROT_SYSTEM)
    {
        struct builtin_module *builtin = get_builtin_module( view->base );

        if (builtin && builtin->refcount > 1)
        {
            TRACE( "not freeing in-use builtin %p\n", view->base );
            builtin->refcount--;
            server_leave_uninterrupted_section( &virtual_mutex, &sigset );
            return STATUS_SUCCESS;
        }
    }

    SERVER_START_REQ( unmap_view )
    {
        req->base = wine_server_client_ptr( view->base );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;
    if (!status)
    {
        if (view->protect & SEC_IMAGE) release_builtin_module( view->base );
        if (flags & MEM_PRESERVE_PLACEHOLDER) free_pages_preserve_placeholder( view, view->base, view->size );
        else delete_view( view );
    }
    else FIXME( "failed to unmap %p %x\n", view->base, status );
done:
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


/***********************************************************************
 *             NtUnmapViewOfSection   (NTDLL.@)
 *             ZwUnmapViewOfSection   (NTDLL.@)
 */
NTSTATUS WINAPI NtUnmapViewOfSection( HANDLE process, PVOID addr )
{
    return unmap_view_of_section( process, addr, 0 );
}

/***********************************************************************
 *             NtUnmapViewOfSectionEx   (NTDLL.@)
 *             ZwUnmapViewOfSectionEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtUnmapViewOfSectionEx( HANDLE process, PVOID addr, ULONG flags )
{
    static const ULONG type_mask = MEM_UNMAP_WITH_TRANSIENT_BOOST | MEM_PRESERVE_PLACEHOLDER;

    if (flags & ~type_mask)
    {
        WARN( "Unsupported flags %#x.\n", flags );
        return STATUS_INVALID_PARAMETER_3;
    }
    if (flags & MEM_UNMAP_WITH_TRANSIENT_BOOST) FIXME( "Ignoring MEM_UNMAP_WITH_TRANSIENT_BOOST.\n" );
    return unmap_view_of_section( process, addr, flags );
}

/******************************************************************************
 *             virtual_fill_image_information
 *
 * Helper for NtQuerySection.
 */
void virtual_fill_image_information( const struct pe_image_info *pe_info, SECTION_IMAGE_INFORMATION *info )
{
    info->TransferAddress             = wine_server_get_ptr( pe_info->base + pe_info->entry_point );
    info->ZeroBits                    = pe_info->zerobits;
    info->MaximumStackSize            = pe_info->stack_size;
    info->CommittedStackSize          = pe_info->stack_commit;
    info->SubSystemType               = pe_info->subsystem;
    info->MinorSubsystemVersion       = pe_info->subsystem_minor;
    info->MajorSubsystemVersion       = pe_info->subsystem_major;
    info->MajorOperatingSystemVersion = pe_info->osversion_major;
    info->MinorOperatingSystemVersion = pe_info->osversion_minor;
    info->ImageCharacteristics        = pe_info->image_charact;
    info->DllCharacteristics          = pe_info->dll_charact;
    info->Machine                     = pe_info->machine;
    info->ImageContainsCode           = pe_info->contains_code;
    info->ImageFlags                  = pe_info->image_flags;
    info->LoaderFlags                 = pe_info->loader_flags;
    info->ImageFileSize               = pe_info->file_size;
    info->CheckSum                    = pe_info->checksum;
#ifndef _WIN64 /* don't return 64-bit values to 32-bit processes */
    if (is_machine_64bit( pe_info->machine ))
    {
        info->TransferAddress = (void *)0x81231234;  /* sic */
        info->MaximumStackSize = 0x100000;
        info->CommittedStackSize = 0x10000;
    }
#endif
}

/******************************************************************************
 *             NtQuerySection   (NTDLL.@)
 *             ZwQuerySection   (NTDLL.@)
 */
NTSTATUS WINAPI NtQuerySection( HANDLE handle, SECTION_INFORMATION_CLASS class, void *ptr,
                                SIZE_T size, SIZE_T *ret_size )
{
    unsigned int status;
    struct pe_image_info image_info;

    /* Step 1: Probe ENTIRE output buffer (4-byte aligned) and optional ReturnLength FIRST */
    if (size)
    {
        if (!ptr || ((UINT_PTR)ptr + size < (UINT_PTR)ptr) ||
            is_beyond_limit( ptr, size, address_space_limit ))
            return STATUS_ACCESS_VIOLATION;
        if ((UINT_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
        if (!virtual_check_buffer_for_write( ptr, size ))
            return STATUS_ACCESS_VIOLATION;
    }
    if (ret_size)
    {
        __TRY
        {
            *(SIZE_T volatile *)ret_size = *(SIZE_T volatile *)ret_size;
        }
        __EXCEPT
        {
            return STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }

    /* Step 2: Check SectionInformationClass & minimum length */
    switch (class)
    {
    case SectionBasicInformation:
        if (size < sizeof(SECTION_BASIC_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        break;
    case SectionImageInformation:
        if (size < sizeof(SECTION_IMAGE_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        break;
    case SectionRelocationInformation:
        if (size < sizeof(LONG_PTR)) return STATUS_INFO_LENGTH_MISMATCH;
        break;
    case SectionOriginalBaseInformation:
        if (size < sizeof(PVOID)) return STATUS_INFO_LENGTH_MISMATCH;
        break;
    default:
        FIXME( "class %u not implemented\n", class );
        return STATUS_INVALID_INFO_CLASS;
    }

    /* Step 3: Reference handle & populate */
    SERVER_START_REQ( get_mapping_info )
    {
        req->handle = wine_server_obj_handle( handle );
        req->access = SECTION_QUERY;
        wine_server_set_reply( req, &image_info, sizeof(image_info) );
        if (!(status = wine_server_call( req )))
        {
            if (class == SectionBasicInformation)
            {
                SECTION_BASIC_INFORMATION *info = ptr;
                info->Attributes    = (reply->flags & SEC_IMAGE) ? (reply->flags & ~SEC_NOCACHE) : reply->flags;
                info->BaseAddress   = NULL;
                info->Size.QuadPart = reply->size;
                if (ret_size) *ret_size = sizeof(*info);
            }
            else if (reply->flags & SEC_IMAGE)
            {
                if (class == SectionImageInformation)
                {
                    SECTION_IMAGE_INFORMATION *info = ptr;
                    virtual_fill_image_information( &image_info, info );
                    if (ret_size) *ret_size = sizeof(*info);
                }
                else if (class == SectionRelocationInformation)
                {
                    LONG_PTR delta = image_info.map_addr ? (LONG_PTR)(image_info.map_addr - image_info.base) : 0;
                    *(LONG_PTR *)ptr = delta;
                    if (ret_size) *ret_size = sizeof(LONG_PTR);
                }
                else /* SectionOriginalBaseInformation */
                {
                    *(PVOID *)ptr = wine_server_get_ptr( image_info.base );
                    if (ret_size) *ret_size = sizeof(PVOID);
                }
            }
            else status = STATUS_SECTION_NOT_IMAGE;
        }
    }
    SERVER_END_REQ;

    return status;
}


/******************************************************************************
 *             NtExtendSection   (NTDLL.@)
 *             ZwExtendSection   (NTDLL.@)
 */
NTSTATUS WINAPI NtExtendSection( HANDLE handle, LARGE_INTEGER *new_size )
{
    LARGE_INTEGER req_size;
    unsigned int status;

    if (!new_size) return STATUS_ACCESS_VIOLATION;
    __TRY
    {
        req_size.QuadPart = *(LONGLONG volatile *)&new_size->QuadPart;
        *(LONGLONG volatile *)&new_size->QuadPart = req_size.QuadPart;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    SERVER_START_REQ( extend_mapping )
    {
        req->handle = wine_server_obj_handle( handle );
        req->size   = req_size.QuadPart;
        status = wine_server_call( req );
        if (!status) new_size->QuadPart = reply->size;
    }
    SERVER_END_REQ;

    return status;
}


/***********************************************************************
 *             NtFlushVirtualMemory   (NTDLL.@)
 *             ZwFlushVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushVirtualMemory( HANDLE process, LPCVOID *addr_ptr,
                                      SIZE_T *size_ptr, IO_STATUS_BLOCK *io )
{
    struct file_view *view;
    unsigned int status = STATUS_SUCCESS;
    sigset_t sigset;
    const void *orig_addr;
    void *addr;
    SIZE_T orig_size, size;
    BOOL is_self = FALSE;

    if (!io) return STATUS_ACCESS_VIOLATION;

    __TRY
    {
        volatile char *io_p = (volatile char *)io;
        orig_addr = *(LPCVOID volatile *)addr_ptr;
        orig_size = *(SIZE_T volatile *)size_ptr;
        *(LPCVOID volatile *)addr_ptr = orig_addr;
        *(SIZE_T volatile *)size_ptr = orig_size;
        io_p[0] = io_p[0];
        io_p[sizeof(*io) - 1] = io_p[sizeof(*io) - 1];
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    if (is_beyond_limit( orig_addr, orig_size, address_space_limit ) ||
        (orig_size && (const char *)orig_addr + orig_size - 1 < (const char *)orig_addr))
        return STATUS_INVALID_PARAMETER;

    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;

    addr = ROUND_ADDR( orig_addr, page_mask );

    if (!is_self)
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.virtual_flush.type = APC_VIRTUAL_FLUSH;
        call.virtual_flush.addr = wine_server_client_ptr( addr );
        call.virtual_flush.size = orig_size;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_flush.status == STATUS_SUCCESS)
        {
            *addr_ptr = wine_server_get_ptr( result.virtual_flush.addr );
            *size_ptr = result.virtual_flush.size;
            io->Status = STATUS_SUCCESS;
            io->Information = result.virtual_flush.size;
        }
        return result.virtual_flush.status;
    }

    size = 0;
    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    if (!(view = find_view( addr, 0 )) || is_view_valloc( view ) || (view->protect & VPROT_USER_SHARED_DATA))
    {
        status = STATUS_NOT_MAPPED_VIEW;
    }
    else if (!(view->protect & SEC_FILE) || (view->protect & SEC_IMAGE))
    {
        status = STATUS_NOT_MAPPED_DATA;
    }
    else
    {
        char *view_end = (char *)view->base + view->size;

        if (!orig_size)
            size = view_end - (char *)addr;
        else
        {
            size = ROUND_SIZE( orig_addr, orig_size, page_mask );
            if ((char *)addr + size > view_end)
                status = STATUS_NOT_MAPPED_VIEW;
        }
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (!status)
    {
#ifdef MS_SYNC
        if (msync( ROUND_ADDR( addr, host_page_mask ), ROUND_SIZE( addr, size, host_page_mask ), MS_SYNC ))
            status = STATUS_NOT_MAPPED_DATA;
#endif
        __TRY
        {
            if (!status)
            {
                *(LPCVOID volatile *)addr_ptr = addr;
                *(SIZE_T volatile *)size_ptr = size;
            }
            io->Status = status;
            io->Information = status ? 0 : size;
        }
        __EXCEPT
        {
            status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }
    return status;
}


static NTSTATUS check_write_watch_output_locked( void *addresses, SIZE_T byte_size, BOOL *need_probe )
{
    char *cur = ROUND_ADDR( addresses, page_mask );
    SIZE_T rem = ROUND_SIZE( addresses, byte_size, page_mask );

    *need_probe = FALSE;
#ifdef _WIN64
    if ((((size_t)(cur + rem - 1) >> page_shift) >> pages_vprot_shift) >= pages_vprot_size)
        return STATUS_ACCESS_VIOLATION;
#endif
    while (rem)
    {
        BYTE vp = 0;
        SIZE_T rsz = get_vprot_range_size( cur, rem,
                                           VPROT_COMMITTED | VPROT_WRITE | VPROT_WRITECOPY | VPROT_GUARD,
                                           &vp );
        if (!rsz) return STATUS_ACCESS_VIOLATION;
        if (vp & VPROT_GUARD)
        {
            *need_probe = TRUE;
            return STATUS_SUCCESS;
        }
        if (!(vp & VPROT_COMMITTED) || !(vp & (VPROT_WRITE | VPROT_WRITECOPY)))
            return STATUS_ACCESS_VIOLATION;
        if (rsz > rem) rsz = rem;
        cur += rsz;
        rem -= rsz;
    }
    return STATUS_SUCCESS;
}

static BOOL ww_dirty_append( PVOID **buf_ptr, BYTE **flags_ptr, ULONG_PTR *cap_ptr,
                             ULONG_PTR *pos_ptr, ULONG_PTR limit,
                             PVOID *stack_buf, BYTE *stack_flags,
                             const PVOID *src_addrs, const BYTE *src_flags, ULONG_PTR count )
{
    if (*pos_ptr + count > *cap_ptr)
    {
        ULONG_PTR new_cap = *cap_ptr;
        PVOID *new_buf;
        BYTE *new_flags;

        while (new_cap < *pos_ptr + count)
        {
            if (new_cap >= limit) { new_cap = limit; break; }
            new_cap = (new_cap > limit / 2) ? limit : new_cap * 2;
        }
        if (*buf_ptr == stack_buf)
        {
            new_buf = malloc( new_cap * sizeof(PVOID) );
            new_flags = new_buf ? malloc( new_cap ) : NULL;
            if (!new_buf || !new_flags)
            {
                free( new_buf );
                free( new_flags );
                return FALSE;
            }
            if (*pos_ptr)
            {
                memcpy( new_buf, stack_buf, *pos_ptr * sizeof(PVOID) );
                memcpy( new_flags, stack_flags, *pos_ptr );
            }
        }
        else
        {
            new_buf = realloc( *buf_ptr, new_cap * sizeof(PVOID) );
            if (!new_buf) return FALSE;
            *buf_ptr = new_buf;
            new_flags = realloc( *flags_ptr, new_cap );
            if (!new_flags) return FALSE;
        }
        *buf_ptr = new_buf;
        *flags_ptr = new_flags;
        *cap_ptr = new_cap;
    }
    if (count)
    {
        memcpy( *buf_ptr + *pos_ptr, src_addrs, count * sizeof(PVOID) );
        if (src_flags) memcpy( *flags_ptr + *pos_ptr, src_flags, count );
        else memset( *flags_ptr + *pos_ptr, 2, count );
        *pos_ptr += count;
    }
    return TRUE;
}


/***********************************************************************
 *             NtGetWriteWatch   (NTDLL.@)
 *             ZwGetWriteWatch   (NTDLL.@)
 */
NTSTATUS WINAPI NtGetWriteWatch( HANDLE process, ULONG flags, PVOID base, SIZE_T size, PVOID *addresses,
                                 ULONG_PTR *count, ULONG *granularity )
{
    NTSTATUS status = STATUS_SUCCESS;
    struct file_view *view;
    BOOL is_self = FALSE, need_probe = FALSE;
    ULONG_PTR max_count, cap, total_pos = 0;
    PVOID stack_dirty[512];
    BYTE stack_flags[512];
    PVOID *dirty_buf = stack_dirty;
    BYTE *dirty_flags = stack_flags;
    ULONG_PTR dirty_cap = ARRAY_SIZE(stack_dirty);
    char *scan_addr, *end;
    sigset_t sigset;

    if (flags & ~WRITE_WATCH_FLAG_RESET) return STATUS_INVALID_PARAMETER_2;
    if (!size || ((UINT_PTR)base + size - 1 < (UINT_PTR)base) ||
        is_beyond_limit( base, size, address_space_limit ))
        return STATUS_INVALID_PARAMETER_4;

    __TRY
    {
        max_count = *(ULONG_PTR volatile *)count;
        *(ULONG_PTR volatile *)count = max_count;
        *(ULONG volatile *)granularity = *(ULONG volatile *)granularity;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    if (!max_count) return STATUS_INVALID_PARAMETER_6;
    if (!addresses || max_count > (~(SIZE_T)0 / sizeof(PVOID)) ||
        ((UINT_PTR)addresses + max_count * sizeof(PVOID) < (UINT_PTR)addresses) ||
        is_beyond_limit( addresses, max_count * sizeof(PVOID), address_space_limit ))
        return STATUS_ACCESS_VIOLATION;

    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;

    if (!is_self)
    {
        FIXME( "remote process %p not yet supported\n", process );
        return STATUS_NOT_IMPLEMENTED;
    }

    size = ROUND_SIZE( base, size, page_mask );
    base = ROUND_ADDR( base, page_mask );

    TRACE( "%p %x %p-%p %p %lu\n", process, flags, base, (char *)base + size,
           addresses, max_count );

    cap = min( (ULONG_PTR)(size >> page_shift), max_count );
    scan_addr = base;
    end = scan_addr + size;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    status = check_write_watch_output_locked( addresses, max_count * sizeof(PVOID), &need_probe );
    if (!status && need_probe)
    {
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
        if (!virtual_check_buffer_for_write( addresses, max_count * sizeof(PVOID) ))
            return STATUS_ACCESS_VIOLATION;
        server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    }

    if (!status)
    {
        if ((view = find_view( base, size )) && (view->protect & VPROT_WRITEWATCH))
        {
            while (total_pos < cap && scan_addr < end)
            {
                PVOID chunk[512];
                BYTE chunk_flags[512]; /* bit 0: latched, bit 1: kernel/software dirty */
                ULONG_PTR chunk_cap = min( (ULONG_PTR)ARRAY_SIZE(chunk), cap - total_pos );
                ULONG_PTR chunk_count = 0;

                if (use_kernel_writewatch)
                {
                    if (!view->ww_latched)
                    {
                        ULONG_PTR kcount = chunk_cap;
                        kernel_get_write_watches( scan_addr, end - scan_addr, chunk, &kcount, FALSE );
                        chunk_count = kcount;
                        scan_addr = (kcount < chunk_cap) ? end : ((char *)chunk[kcount - 1] + page_size);
                        if (chunk_count &&
                            !ww_dirty_append( &dirty_buf, &dirty_flags, &dirty_cap, &total_pos, cap,
                                              stack_dirty, stack_flags, chunk, NULL, chunk_count ))
                        {
                            status = STATUS_NO_MEMORY;
                            break;
                        }
                        continue;
                    }
                    else
                    {
                        /* Merge kernel dirty pages and latched dirty bitmap in sorted page order */
                        PVOID kbuf[512];
                        ULONG_PTR kcount = chunk_cap, ki = 0;
                        char *addr = scan_addr;

                        kernel_get_write_watches( scan_addr, end - scan_addr, kbuf, &kcount, FALSE );
                        while (chunk_count < chunk_cap && addr < end)
                        {
                            size_t idx = (addr - (char *)view->base) >> page_shift;
                            BOOL latched = ww_test_bit( view, idx );
                            BOOL kdirty = FALSE;

                            while (ki < kcount && (char *)kbuf[ki] < addr) ki++;
                            if (ki < kcount && (char *)kbuf[ki] == addr)
                            {
                                kdirty = TRUE;
                                ki++;
                            }
                            if (latched || kdirty)
                            {
                                chunk[chunk_count] = addr;
                                chunk_flags[chunk_count] = (latched ? 1 : 0) | (kdirty ? 2 : 0);
                                chunk_count++;
                            }
                            addr += page_size;
                        }
                        scan_addr = addr;
                    }
                }
                else
                {
                    char *addr = scan_addr;
                    while (chunk_count < chunk_cap && addr < end)
                    {
                        size_t idx = (addr - (char *)view->base) >> page_shift;
                        BYTE vprot = get_page_vprot( addr );
                        BOOL latched = ww_test_bit( view, idx );
                        BOOL dirty = ((vprot & VPROT_COMMITTED) && !(vprot & VPROT_WRITEWATCH));

                        if (latched || dirty)
                        {
                            chunk[chunk_count] = addr;
                            chunk_flags[chunk_count] = (latched ? 1 : 0) | (dirty ? 2 : 0);
                            chunk_count++;
                        }
                        addr += page_size;
                    }
                    scan_addr = addr;
                }

                if (chunk_count &&
                    !ww_dirty_append( &dirty_buf, &dirty_flags, &dirty_cap, &total_pos, cap,
                                      stack_dirty, stack_flags, chunk, chunk_flags, chunk_count ))
                {
                    status = STATUS_NO_MEMORY;
                    break;
                }
            }
        }
        else status = STATUS_INVALID_PARAMETER_3;
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    if (!status)
    {
        /* Copy all staged dirty entries to caller buffer before resetting any watches */
        __TRY
        {
            if (total_pos) memcpy( addresses, dirty_buf, total_pos * sizeof(PVOID) );
            *(ULONG_PTR volatile *)count = total_pos;
            *(ULONG volatile *)granularity = page_size;
        }
        __EXCEPT
        {
            status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }

    if (!status && (flags & WRITE_WATCH_FLAG_RESET) && total_pos)
    {
        ULONG_PTR i;
        char *run_start = NULL, *run_end = NULL;

        server_enter_uninterrupted_section( &virtual_mutex, &sigset );
        if ((view = find_view( base, size )) && (view->protect & VPROT_WRITEWATCH))
        {
            for (i = 0; i < total_pos; i++)
            {
                char *p = dirty_buf[i];
                if (dirty_flags[i] & 1)
                    ww_clear_bit( view, (p - (char *)view->base) >> page_shift );
                if (dirty_flags[i] & 2)
                {
                    if (!run_start)
                    {
                        run_start = p;
                        run_end = p + page_size;
                    }
                    else if (p == run_end)
                    {
                        run_end = p + page_size;
                    }
                    else
                    {
                        if (use_kernel_writewatch)
                            kernel_writewatch_reset( run_start, run_end - run_start );
                        else
                        {
                            set_page_vprot_bits( run_start, run_end - run_start, VPROT_WRITEWATCH, 0 );
                            mprotect_range_view( view, run_start, run_end - run_start, 0, 0 );
                        }
                        run_start = p;
                        run_end = p + page_size;
                    }
                }
            }
            if (run_start)
            {
                if (use_kernel_writewatch)
                    kernel_writewatch_reset( run_start, run_end - run_start );
                else
                {
                    set_page_vprot_bits( run_start, run_end - run_start, VPROT_WRITEWATCH, 0 );
                    mprotect_range_view( view, run_start, run_end - run_start, 0, 0 );
                }
            }
            if (use_kernel_writewatch && enable_write_exceptions)
            {
                SIZE_T reset_sz = ((char *)dirty_buf[total_pos - 1] + page_size) - (char *)dirty_buf[0];
                set_page_vprot_exec_write_protect( dirty_buf[0], reset_sz );
                mprotect_range_view( view, dirty_buf[0], reset_sz, 0, 0 );
            }
        }
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    }

    if (dirty_buf != stack_dirty) free( dirty_buf );
    if (dirty_flags != stack_flags) free( dirty_flags );
    return status;
}


/***********************************************************************
 *             NtResetWriteWatch   (NTDLL.@)
 *             ZwResetWriteWatch   (NTDLL.@)
 */
NTSTATUS WINAPI NtResetWriteWatch( HANDLE process, PVOID base, SIZE_T size )
{
    NTSTATUS status = STATUS_SUCCESS;
    struct file_view *view;
    BOOL is_self = FALSE;
    sigset_t sigset;

    if (!size || ((UINT_PTR)base + size - 1 < (UINT_PTR)base) ||
        is_beyond_limit( base, size, address_space_limit ))
        return STATUS_INVALID_PARAMETER;

    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;

    if (!is_self)
    {
        FIXME( "remote process %p not yet supported\n", process );
        return STATUS_NOT_IMPLEMENTED;
    }

    size = ROUND_SIZE( base, size, page_mask );
    base = ROUND_ADDR( base, page_mask );

    TRACE( "%p %p-%p\n", process, base, (char *)base + size );

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if ((view = find_view( base, size )) && (view->protect & VPROT_WRITEWATCH))
    {
        if (view->ww_latched)
        {
            size_t start_idx = ((char *)base - (char *)view->base) >> page_shift;
            size_t page_count = size >> page_shift;
            size_t i;
            for (i = 0; i < page_count; i++) ww_clear_bit( view, start_idx + i );
        }
        reset_write_watches( base, size );
    }
    else
        status = STATUS_INVALID_PARAMETER;

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


/***********************************************************************
 *             NtReadVirtualMemory   (NTDLL.@)
 *             ZwReadVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtReadVirtualMemory( HANDLE process, const void *addr, void *buffer,
                                     SIZE_T size, SIZE_T *bytes_read )
{
    unsigned int status;
    BOOL is_self = FALSE;

    /* Zero-byte short-circuit: validate ceiling & probe *bytes_read WITHOUT handle check */
    if (!size)
    {
        if (is_beyond_limit( addr, 0, address_space_limit ))
            return STATUS_ACCESS_VIOLATION;
        if (bytes_read)
        {
            __TRY
            {
                *(SIZE_T volatile *)bytes_read = 0;
            }
            __EXCEPT
            {
                return STATUS_ACCESS_VIOLATION;
            }
            __ENDTRY
        }
        return STATUS_SUCCESS;
    }

    if (is_beyond_limit( addr, size, address_space_limit ) ||
        ((UINT_PTR)addr + size < (UINT_PTR)addr))
        return STATUS_ACCESS_VIOLATION;

    if (!virtual_check_buffer_for_write( buffer, size ))
    {
        if (bytes_read)
        {
            __TRY { *(SIZE_T volatile *)bytes_read = 0; } __EXCEPT { return STATUS_ACCESS_VIOLATION; } __ENDTRY
        }
        return STATUS_ACCESS_VIOLATION;
    }

    if ((status = check_process_vm_access( process, PROCESS_VM_READ, &is_self )))
        return status;

    if (is_self)
    {
        __TRY
        {
            memmove( buffer, addr, size );
            status = STATUS_SUCCESS;
        }
        __EXCEPT
        {
            status = STATUS_PARTIAL_COPY;
            size = 0;
        }
        __ENDTRY
    }
    else
    {
        SIZE_T readable = 0;
        BOOL check_prot = TRUE;
        while (readable < size)
        {
            MEMORY_BASIC_INFORMATION mbi;
            const char *cur = (const char *)addr + readable;
            NTSTATUS qstatus = get_basic_memory_info( process, cur, &mbi, sizeof(mbi), NULL );
            if (qstatus == STATUS_ACCESS_DENIED)
            {
                check_prot = FALSE;
                readable = size;
                break;
            }
            if (qstatus || mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
                !(mbi.Protect & 0xfe))
                break;
            {
                SIZE_T next;
                if (!mbi.RegionSize || (const char *)mbi.BaseAddress + mbi.RegionSize <= cur) break;
                next = min( size, (SIZE_T)(((const char *)mbi.BaseAddress + mbi.RegionSize) - (const char *)addr) );
                if (next <= readable) break;
                readable = next;
            }
        }
        if (check_prot && readable < size)
        {
            status = STATUS_PARTIAL_COPY;
            size = 0;
        }
        else
        {
            SERVER_START_REQ( read_process_memory )
            {
                req->handle = wine_server_obj_handle( process );
                req->addr   = wine_server_client_ptr( addr );
                wine_server_set_reply( req, buffer, size );
                if ((status = wine_server_call( req ))) size = 0;
            }
            SERVER_END_REQ;
        }
    }
    if (bytes_read)
    {
        __TRY
        {
            *(SIZE_T volatile *)bytes_read = size;
        }
        __EXCEPT
        {
            status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }
    return status;
}


/***********************************************************************
 *             NtReadVirtualMemoryEx   (NTDLL.@)
 *             ZwReadVirtualMemoryEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtReadVirtualMemoryEx( HANDLE process, const void *addr, void *buffer,
                                       SIZE_T size, SIZE_T *bytes_read, ULONG flags )
{
    if (flags) return STATUS_INVALID_PARAMETER;
    return NtReadVirtualMemory( process, addr, buffer, size, bytes_read );
}


/***********************************************************************
 *             NtWriteVirtualMemory   (NTDLL.@)
 *             ZwWriteVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtWriteVirtualMemory( HANDLE process, void *addr, const void *buffer,
                                      SIZE_T size, SIZE_T *bytes_written )
{
    unsigned int status;
    BOOL is_self = FALSE;
    SIZE_T written = 0;

    /* Zero-byte short-circuit: validate ceiling & probe *bytes_written WITHOUT handle check */
    if (!size)
    {
        if (is_beyond_limit( addr, 0, address_space_limit ))
            return STATUS_ACCESS_VIOLATION;
        if (bytes_written)
        {
            __TRY
            {
                *(SIZE_T volatile *)bytes_written = 0;
            }
            __EXCEPT
            {
                return STATUS_ACCESS_VIOLATION;
            }
            __ENDTRY
        }
        return STATUS_SUCCESS;
    }

    if (is_beyond_limit( addr, size, address_space_limit ) ||
        ((UINT_PTR)addr + size < (UINT_PTR)addr))
        return STATUS_ACCESS_VIOLATION;

    if (!virtual_check_buffer_for_read( buffer, size ))
    {
        if (bytes_written)
        {
            __TRY { *(SIZE_T volatile *)bytes_written = 0; } __EXCEPT { return STATUS_ACCESS_VIOLATION; } __ENDTRY
        }
        return STATUS_PARTIAL_COPY;
    }

    if ((status = check_process_vm_access( process, PROCESS_VM_WRITE, &is_self )))
        return status;

    if (is_self)
    {
        SIZE_T writable = 0;
        sigset_t sigset;

        server_enter_uninterrupted_section( &virtual_mutex, &sigset );
        while (writable < size)
        {
            char *cur = (char *)addr + writable;
            char *page = ROUND_ADDR( cur, host_page_mask );
            struct file_view *view = find_view( page, 0 );
            BYTE vprot = get_host_page_vprot( page );
            SIZE_T step;

            if (!view || (view->protect & (VPROT_FREE_PLACEHOLDER | VPROT_USER_SHARED_DATA)) ||
                !(vprot & VPROT_COMMITTED) || (vprot & VPROT_GUARD) ||
                !(vprot & (VPROT_WRITE | VPROT_WRITECOPY)))
                break;

            step = (page + host_page_size) - cur;
            writable += min( step, size - writable );
        }
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );

        if (writable)
        {
            __TRY
            {
                memmove( addr, buffer, writable );
                written = writable;
                status = (writable == size) ? STATUS_SUCCESS : STATUS_PARTIAL_COPY;
            }
            __EXCEPT
            {
                written = 0;
                status = STATUS_PARTIAL_COPY;
            }
            __ENDTRY
        }
        else
        {
            written = 0;
            status = STATUS_PARTIAL_COPY;
        }
    }
    else
    {
        SIZE_T writable = 0;
        BOOL check_prot = TRUE;
        BOOL needs_cow_break = FALSE;

        while (writable < size)
        {
            MEMORY_BASIC_INFORMATION mbi;
            char *cur = (char *)addr + writable;
            NTSTATUS qstatus = get_basic_memory_info( process, cur, &mbi, sizeof(mbi), NULL );
            if (qstatus == STATUS_ACCESS_DENIED)
            {
                check_prot = FALSE;
                writable = size;
                break;
            }
            if (qstatus || mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) ||
                mbi.BaseAddress == (void *)0x7ffe0000 ||
                !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
                break;
            if (mbi.Protect & (PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY))
                needs_cow_break = TRUE;
            {
                SIZE_T next;
                if (!mbi.RegionSize || (char *)mbi.BaseAddress + mbi.RegionSize <= cur) break;
                next = min( size, (SIZE_T)(((char *)mbi.BaseAddress + mbi.RegionSize) - (char *)addr) );
                if (next <= writable) break;
                writable = next;
            }
        }

        if (check_prot && !writable)
        {
            written = 0;
            status = STATUS_PARTIAL_COPY;
        }
        else
        {
            SIZE_T to_write = check_prot ? writable : size;
            if (needs_cow_break)
            {
                union apc_call call;
                union apc_result result;

                memset( &call, 0, sizeof(call) );
                call.virtual_protect.type = APC_VIRTUAL_PROTECT;
                call.virtual_protect.addr = wine_server_client_ptr( addr );
                call.virtual_protect.size = to_write;
                call.virtual_protect.prot = VIRTUAL_APC_BREAK_COW;
                server_queue_process_apc( process, &call, &result );
            }
            SERVER_START_REQ( write_process_memory )
            {
                req->handle = wine_server_obj_handle( process );
                req->addr   = wine_server_client_ptr( addr );
                wine_server_add_data( req, buffer, to_write );
                status = wine_server_call( req );
                written = reply->written;
            }
            SERVER_END_REQ;
            if (status == STATUS_PARTIAL_COPY && check_prot && !needs_cow_break && written < to_write)
            {
                union apc_call call;
                union apc_result result;

                memset( &call, 0, sizeof(call) );
                call.virtual_protect.type = APC_VIRTUAL_PROTECT;
                call.virtual_protect.addr = wine_server_client_ptr( (char *)addr + written );
                call.virtual_protect.size = to_write - written;
                call.virtual_protect.prot = VIRTUAL_APC_BREAK_COW;
                if (server_queue_process_apc( process, &call, &result ) == STATUS_SUCCESS &&
                    result.virtual_protect.status == STATUS_SUCCESS)
                {
                    SERVER_START_REQ( write_process_memory )
                    {
                        req->handle = wine_server_obj_handle( process );
                        req->addr   = wine_server_client_ptr( (char *)addr + written );
                        wine_server_add_data( req, (const char *)buffer + written, to_write - written );
                        status = wine_server_call( req );
                        written += reply->written;
                    }
                    SERVER_END_REQ;
                }
            }
            if (!status && check_prot && to_write < size)
                status = STATUS_PARTIAL_COPY;
        }
    }
    if (bytes_written)
    {
        __TRY
        {
            *(SIZE_T volatile *)bytes_written = written;
        }
        __EXCEPT
        {
            status = STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
    }
    return status;
}


/***********************************************************************
 *             NtAreMappedFilesTheSame   (NTDLL.@)
 *             ZwAreMappedFilesTheSame   (NTDLL.@)
 */
NTSTATUS WINAPI NtAreMappedFilesTheSame(PVOID addr1, PVOID addr2)
{
    struct file_view *view1, *view2;
    unsigned int status;
    sigset_t sigset;

    TRACE("%p %p\n", addr1, addr2);

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    view1 = find_view( addr1, 0 );
    view2 = find_view( addr2, 0 );

    if (!view1 || !view2 ||
        (view1->protect & VPROT_FREE_PLACEHOLDER) || (view2->protect & VPROT_FREE_PLACEHOLDER))
        status = STATUS_INVALID_ADDRESS;
    else if (is_view_valloc( view1 ) || is_view_valloc( view2 ) ||
             (view1->protect & VPROT_USER_SHARED_DATA) || (view2->protect & VPROT_USER_SHARED_DATA))
        status = STATUS_CONFLICTING_ADDRESSES;
    else if (view1 == view2)
        status = STATUS_SUCCESS;
    else
    {
        SERVER_START_REQ( is_same_mapping )
        {
            req->base1 = wine_server_client_ptr( view1->base );
            req->base2 = wine_server_client_ptr( view2->base );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


static NTSTATUS validate_vm_range_entries( ULONG_PTR count, const MEMORY_RANGE_ENTRY *addresses )
{
    NTSTATUS status = STATUS_SUCCESS;
    ULONG_PTR i;

    if (!count || count > (~(SIZE_T)0 / sizeof(*addresses))) return STATUS_INVALID_PARAMETER_3;
    if (!addresses) return STATUS_ACCESS_VIOLATION;

    __TRY
    {
        for (i = 0; i < count; i++)
        {
            const void *va = addresses[i].VirtualAddress;
            SIZE_T len = addresses[i].NumberOfBytes;
            if (!len || ((UINT_PTR)va + len - 1 < (UINT_PTR)va) ||
                is_beyond_limit( va, len, address_space_limit ))
            {
                status = STATUS_INVALID_PARAMETER_4;
                break;
            }
        }
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    return status;
}

static NTSTATUS prefetch_memory( HANDLE process, ULONG_PTR count,
                                 PMEMORY_RANGE_ENTRY addresses, ULONG flags )
{
    ULONG_PTR i;
    PVOID base;
    SIZE_T size;
    NTSTATUS status;
    BOOL is_self = FALSE;

    if (flags > 1) return STATUS_INVALID_PARAMETER_5;
    if ((status = validate_vm_range_entries( count, addresses ))) return status;
    if ((status = check_process_vm_access( process, PROCESS_VM_READ, &is_self ))) return status;
    if (!is_self) return STATUS_SUCCESS;

    for (i = 0; i < count; i++)
    {
        base = ROUND_ADDR( addresses[i].VirtualAddress, host_page_mask );
        size = ROUND_SIZE( addresses[i].VirtualAddress, addresses[i].NumberOfBytes, host_page_mask );
        madvise( base, size, MADV_WILLNEED );
    }

    return STATUS_SUCCESS;
}

static NTSTATUS set_dirty_state_information( ULONG_PTR count, MEMORY_RANGE_ENTRY *addresses )
{
    ULONG_PTR i;
    sigset_t sigset;
    NTSTATUS ret = STATUS_SUCCESS;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );
    for (i = 0; i < count; i++)
    {
        void *base = ROUND_ADDR( addresses[i].VirtualAddress, page_mask );
        SIZE_T size = ROUND_SIZE( addresses[i].VirtualAddress, addresses[i].NumberOfBytes, page_mask );
        struct file_view *view = find_view( base, size );

        if (!view)
        {
            ret = STATUS_MEMORY_NOT_ALLOCATED;
            break;
        }
        if (use_kernel_writewatch) reset_write_watches( base, size );
        else if (set_page_vprot_exec_write_protect( base, size ))
            mprotect_range( base, size, 0, 0 );
    }
    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return ret;
}

/***********************************************************************
 *           NtSetInformationVirtualMemory   (NTDLL.@)
 *           ZwSetInformationVirtualMemory   (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationVirtualMemory( HANDLE process,
                                               VIRTUAL_MEMORY_INFORMATION_CLASS info_class,
                                               ULONG_PTR count, PMEMORY_RANGE_ENTRY addresses,
                                               PVOID ptr, ULONG size )
{
    NTSTATUS status;
    BOOL is_self = FALSE;

    TRACE("(%p, info_class=%d, %lu, %p, %p, %u)\n",
          process, info_class, count, addresses, ptr, size);

    switch (info_class)
    {
    case VmPrefetchInformation:
    {
        ULONG flags;
        if (!ptr) return STATUS_INVALID_PARAMETER_5;
        if (size != sizeof(ULONG)) return STATUS_INVALID_PARAMETER_6;
        __TRY
        {
            flags = *(const ULONG *)ptr;
        }
        __EXCEPT
        {
            return STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        return prefetch_memory( process, count, addresses, flags );
    }

    case VmPagePriorityInformation:
    {
        MEMORY_PRIORITY_INFORMATION prio;
        if (!ptr) return STATUS_INVALID_PARAMETER_5;
        if (size != sizeof(prio)) return STATUS_INVALID_PARAMETER_6;
        if ((status = validate_vm_range_entries( count, addresses ))) return status;
        __TRY
        {
            prio = *(const MEMORY_PRIORITY_INFORMATION *)ptr;
        }
        __EXCEPT
        {
            return STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        if (prio.MemoryPriority < MEMORY_PRIORITY_VERY_LOW || prio.MemoryPriority > MEMORY_PRIORITY_NORMAL)
            return STATUS_INVALID_PARAMETER;
        return check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self );
    }

    case VmCfgCallTargetInformation:
    {
        CFG_CALL_TARGET_LIST_INFORMATION cfg;
        ULONG i;
        if (!ptr) return STATUS_INVALID_PARAMETER_5;
        if (size != sizeof(cfg)) return STATUS_INVALID_PARAMETER_6;
        if ((status = validate_vm_range_entries( count, addresses ))) return status;
        if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self ))) return status;
        status = STATUS_SUCCESS;
        __TRY
        {
            cfg = *(const CFG_CALL_TARGET_LIST_INFORMATION *)ptr;
            if (cfg.Reserved || !cfg.NumberOfEntriesProcessed ||
                (cfg.NumberOfEntries && !cfg.CallTargetInfo))
            {
                status = STATUS_INVALID_PARAMETER;
            }
            else
            {
                for (i = 0; i < cfg.NumberOfEntries; i++)
                    cfg.CallTargetInfo[i].Flags |= CFG_CALL_TARGET_PROCESSED;
                *cfg.NumberOfEntriesProcessed = cfg.NumberOfEntries;
            }
        }
        __EXCEPT
        {
            return STATUS_ACCESS_VIOLATION;
        }
        __ENDTRY
        return status;
    }

    case VmPageDirtyStateInformation:
        if (process != GetCurrentProcess()) return STATUS_NOT_SUPPORTED;
        if (!enable_write_exceptions) return STATUS_NOT_SUPPORTED;
        if (!ptr) return STATUS_INVALID_PARAMETER_5;
        if (size != sizeof(ULONG)) return STATUS_INVALID_PARAMETER_6;
        if (*(ULONG *)ptr) return STATUS_INVALID_PARAMETER_5;
        if ((status = validate_vm_range_entries( count, addresses ))) return status;
        return set_dirty_state_information( count, addresses );

    case VmImageHotPatchInformation:
    case VmPhysicalContiguityInformation:
    case VmVirtualMachinePrepopulateInformation:
        if ((status = validate_vm_range_entries( count, addresses ))) return status;
        if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self ))) return status;
        return STATUS_NOT_SUPPORTED;

    case VmRemoveFromWorkingSetInformation:
        if (ptr || size) return STATUS_INVALID_PARAMETER_5;
        if ((status = validate_vm_range_entries( count, addresses ))) return status;
        if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self ))) return status;
        if (is_self)
        {
            ULONG_PTR i;
            for (i = 0; i < count; i++)
            {
                void *b = ROUND_ADDR( addresses[i].VirtualAddress, host_page_mask );
                SIZE_T s = ROUND_SIZE( addresses[i].VirtualAddress, addresses[i].NumberOfBytes, host_page_mask );
                madvise( b, s, MADV_COLD );
            }
        }
        return STATUS_SUCCESS;

    default:
        FIXME("(%p,info_class=%d,%lu,%p,%p,%u) Unknown information class\n",
              process, info_class, count, addresses, ptr, size);
        return STATUS_INVALID_PARAMETER_2;
    }
}


/**********************************************************************
 *           NtFlushInstructionCache  (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushInstructionCache( HANDLE handle, const void *addr, SIZE_T size )
{
#if defined(__x86_64__) || defined(__i386__)
    /* no-op */
#elif defined(HAVE___CLEAR_CACHE)
    if (handle == GetCurrentProcess())
    {
        __clear_cache( (char *)addr, (char *)addr + size );
    }
    else
    {
        static int once;
        if (!once++) FIXME( "%p %p %ld other process not supported\n", handle, addr, size );
    }
#else
    static int once;
    if (!once++) FIXME( "%p %p %ld\n", handle, addr, size );
#endif
    return STATUS_SUCCESS;
}


#ifdef __APPLE__

/**********************************************************************
 *           NtFlushProcessWriteBuffers  (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushProcessWriteBuffers(void)
{
    /* Taken from https://github.com/dotnet/runtime/blob/7be37908e5a1cbb83b1062768c1649827eeaceaa/src/coreclr/pal/src/thread/process.cpp#L2799 */
    mach_msg_type_number_t count, i;
    thread_act_array_t threads;

    /* Get references to all threads of this process */
    if (task_threads( mach_task_self(), &threads, &count )) return STATUS_SUCCESS;

    for (i = 0; i < count; i++)
    {
        uintptr_t reg_values[128];
        size_t reg_count = ARRAY_SIZE( reg_values );
        uintptr_t sp;

        /* Request the thread's register pointer values to force the thread to go through a memory barrier */
        thread_get_register_pointer_values( threads[i], &sp, &reg_count, reg_values );
        mach_port_deallocate( mach_task_self(), threads[i] );
    }
    vm_deallocate( mach_task_self(), (vm_address_t)threads, count * sizeof(threads[0]) );
    return STATUS_SUCCESS;
}

#elif defined(__linux__) && defined(__NR_membarrier)

#define MEMBARRIER_CMD_PRIVATE_EXPEDITED            0x08
#define MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED   0x10

static pthread_once_t membarrier_init_once = PTHREAD_ONCE_INIT;

static int membarrier( int cmd, unsigned int flags, int cpu_id )
{
    return syscall( __NR_membarrier, cmd, flags, cpu_id );
}

static void membarrier_init(void)
{
    if (membarrier( MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED, 0, 0 ))
        FIXME( "membarrier not supported for NtFlushProcessWriteBuffers\n" );
}

/**********************************************************************
 *           NtFlushProcessWriteBuffers  (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushProcessWriteBuffers(void)
{
    pthread_once( &membarrier_init_once, membarrier_init );
    membarrier( MEMBARRIER_CMD_PRIVATE_EXPEDITED, 0, 0 );
    return STATUS_SUCCESS;
}

#else /* __linux__ */

/**********************************************************************
 *           NtFlushProcessWriteBuffers  (NTDLL.@)
 */
NTSTATUS WINAPI NtFlushProcessWriteBuffers(void)
{
    static int once = 0;
    if (!once++) FIXME( "stub\n" );
    return STATUS_SUCCESS;
}

#endif

/**********************************************************************
 *           NtCreatePagingFile  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreatePagingFile( UNICODE_STRING *name, LARGE_INTEGER *min_size,
                                    LARGE_INTEGER *max_size, LARGE_INTEGER *actual_size )
{
    FIXME( "(%s %p %p %p) stub\n", debugstr_us(name), min_size, max_size, actual_size );
    return STATUS_SUCCESS;
}

#ifndef _WIN64

/***********************************************************************
 *             NtWow64AllocateVirtualMemory64   (NTDLL.@)
 *             ZwWow64AllocateVirtualMemory64   (NTDLL.@)
 */
NTSTATUS WINAPI NtWow64AllocateVirtualMemory64( HANDLE process, ULONG64 *ret, ULONG64 zero_bits,
                                                ULONG64 *size_ptr, ULONG type, ULONG protect )
{
    void *base;
    SIZE_T size;
    unsigned int status;

    TRACE("%p %s %s %x %08x\n", process,
          wine_dbgstr_longlong(*ret), wine_dbgstr_longlong(*size_ptr), type, protect );

    if (!*size_ptr) return STATUS_INVALID_PARAMETER_4;
    if (zero_bits > 21 && zero_bits < 32) return STATUS_INVALID_PARAMETER_3;

    if (process != NtCurrentProcess())
    {
        union apc_call call;
        union apc_result result;

        memset( &call, 0, sizeof(call) );

        call.virtual_alloc.type         = APC_VIRTUAL_ALLOC;
        call.virtual_alloc.addr         = *ret;
        call.virtual_alloc.size         = *size_ptr;
        call.virtual_alloc.zero_bits    = zero_bits;
        call.virtual_alloc.op_type      = type;
        call.virtual_alloc.prot         = protect;
        status = server_queue_process_apc( process, &call, &result );
        if (status != STATUS_SUCCESS) return status;

        if (result.virtual_alloc.status == STATUS_SUCCESS)
        {
            *ret      = result.virtual_alloc.addr;
            *size_ptr = result.virtual_alloc.size;
        }
        return result.virtual_alloc.status;
    }

    base = (void *)(ULONG_PTR)*ret;
    size = *size_ptr;
    if ((ULONG_PTR)base != *ret) return STATUS_CONFLICTING_ADDRESSES;
    if (size != *size_ptr) return STATUS_WORKING_SET_LIMIT_RANGE;

    status = NtAllocateVirtualMemory( process, &base, zero_bits, &size, type, protect );
    if (!status)
    {
        *ret = (ULONG_PTR)base;
        *size_ptr = size;
    }
    return status;
}


/***********************************************************************
 *             NtWow64ReadVirtualMemory64   (NTDLL.@)
 *             ZwWow64ReadVirtualMemory64   (NTDLL.@)
 */
NTSTATUS WINAPI NtWow64ReadVirtualMemory64( HANDLE process, ULONG64 addr, void *buffer,
                                            ULONG64 size, ULONG64 *bytes_read )
{
    unsigned int status;

    if (size > MAXLONG) size = MAXLONG;

    if (virtual_check_buffer_for_write( buffer, size ))
    {
        SERVER_START_REQ( read_process_memory )
        {
            req->handle = wine_server_obj_handle( process );
            req->addr   = addr;
            wine_server_set_reply( req, buffer, size );
            if ((status = wine_server_call( req ))) size = 0;
        }
        SERVER_END_REQ;
    }
    else
    {
        status = STATUS_ACCESS_VIOLATION;
        size = 0;
    }
    if (bytes_read) *bytes_read = size;
    return status;
}


/***********************************************************************
 *             NtWow64WriteVirtualMemory64   (NTDLL.@)
 *             ZwWow64WriteVirtualMemory64   (NTDLL.@)
 */
NTSTATUS WINAPI NtWow64WriteVirtualMemory64( HANDLE process, ULONG64 addr, const void *buffer,
                                             ULONG64 size, ULONG64 *bytes_written )
{
    unsigned int status;

    if (size > MAXLONG) size = MAXLONG;

    if (virtual_check_buffer_for_read( buffer, size ))
    {
        SERVER_START_REQ( write_process_memory )
        {
            req->handle     = wine_server_obj_handle( process );
            req->addr       = addr;
            wine_server_add_data( req, buffer, size );
            if ((status = wine_server_call( req ))) size = 0;
        }
        SERVER_END_REQ;
    }
    else
    {
        status = STATUS_PARTIAL_COPY;
        size = 0;
    }
    if (bytes_written) *bytes_written = size;
    return status;
}


/***********************************************************************
 *             NtWow64GetNativeSystemInformation   (NTDLL.@)
 *             ZwWow64GetNativeSystemInformation   (NTDLL.@)
 */
NTSTATUS WINAPI NtWow64GetNativeSystemInformation( SYSTEM_INFORMATION_CLASS class, void *info,
                                                   ULONG len, ULONG *retlen )
{
    NTSTATUS status;

    switch (class)
    {
    case SystemCpuInformation:
        status = NtQuerySystemInformation( class, info, len, retlen );
        if (!status && is_old_wow64())
        {
            SYSTEM_CPU_INFORMATION *cpu = info;

            if (cpu->ProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL)
                cpu->ProcessorArchitecture = PROCESSOR_ARCHITECTURE_AMD64;
        }
        return status;
    case SystemBasicInformation:
    case SystemEmulationBasicInformation:
    case SystemEmulationProcessorInformation:
        return NtQuerySystemInformation( class, info, len, retlen );
    case SystemNativeBasicInformation:
        return NtQuerySystemInformation( SystemBasicInformation, info, len, retlen );
    default:
        if (is_old_wow64()) return STATUS_INVALID_INFO_CLASS;
        return NtQuerySystemInformation( class, info, len, retlen );
    }
}

/***********************************************************************
 *             NtWow64IsProcessorFeaturePresent   (NTDLL.@)
 *             ZwWow64IsProcessorFeaturePresent   (NTDLL.@)
 */
NTSTATUS WINAPI NtWow64IsProcessorFeaturePresent( UINT feature )
{
    return feature < PROCESSOR_FEATURE_MAX && user_shared_data->ProcessorFeatures[feature];
}

#endif  /* _WIN64 */


/***********************************************************************
 *             Address Windowing Extensions (AWE)
 */
struct awe_pfn_slot
{
    BOOL allocated;
    void *mapped_va;
};

static int awe_backing_fd = -1;
static struct awe_pfn_slot *awe_slots;
static size_t awe_slot_capacity;
static size_t awe_file_pages;
static BOOL awe_ever_allocated;

static void awe_clear_mapped_range( const void *base, size_t size )
{
    size_t i;
    const char *start = base, *end = start + size;

    for (i = 0; i < awe_slot_capacity; i++)
    {
        if (awe_slots[i].mapped_va &&
            (const char *)awe_slots[i].mapped_va >= start &&
            (const char *)awe_slots[i].mapped_va < end)
        {
            awe_slots[i].mapped_va = NULL;
        }
    }
}

static int awe_ensure_fd( void )
{
    if (awe_backing_fd != -1) return awe_backing_fd;
#if defined(SYS_memfd_create)
    awe_backing_fd = syscall( SYS_memfd_create, "wine-awe", 1 /* MFD_CLOEXEC */ );
#endif
    if (awe_backing_fd == -1)
    {
        char tmpl[] = "/tmp/wine-awe-XXXXXX";
        awe_backing_fd = mkstemp( tmpl );
        if (awe_backing_fd != -1)
        {
            unlink( tmpl );
            fcntl( awe_backing_fd, F_SETFD, FD_CLOEXEC );
        }
    }
    return awe_backing_fd;
}

static NTSTATUS allocate_user_physical_pages( HANDLE process, ULONG_PTR *num_pages,
                                              ULONG_PTR *pfn_array )
{
    ULONG_PTR req_pages, allocated = 0, i;
    BOOL is_self = FALSE;
    NTSTATUS status;
    sigset_t sigset;
    size_t free_slots = 0, needed_new;

    if (!num_pages) return STATUS_ACCESS_VIOLATION;

    __TRY
    {
        req_pages = *(ULONG_PTR volatile *)num_pages;
        *(ULONG_PTR volatile *)num_pages = req_pages;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    if (!req_pages || req_pages > (((ULONG_PTR)1 << (sizeof(ULONG_PTR) * 8 - 3)) - 1))
        return STATUS_INVALID_PARAMETER;

    if (!pfn_array) return STATUS_ACCESS_VIOLATION;

    if ((UINT_PTR)pfn_array & (sizeof(ULONG_PTR) - 1))
        return STATUS_DATATYPE_MISALIGNMENT;
    if (req_pages > (~(SIZE_T)0 / sizeof(ULONG_PTR)) ||
        !virtual_check_buffer_for_write( pfn_array, req_pages * sizeof(ULONG_PTR) ))
        return STATUS_ACCESS_VIOLATION;

    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;
    if ((status = check_lock_memory_privilege()))
        return status;
    if (!is_self)
        return STATUS_NOT_IMPLEMENTED;

    /* Cap single request to a practical userspace limit (1 GiB worth of pages) */
    if (req_pages > 262144) req_pages = 262144;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if (awe_ensure_fd() == -1)
    {
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
        *num_pages = 0;
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    for (i = 0; i < awe_slot_capacity; i++)
        if (!awe_slots[i].allocated) free_slots++;

    needed_new = (req_pages > free_slots) ? (req_pages - free_slots) : 0;
    if (needed_new)
    {
        size_t new_cap;
        struct awe_pfn_slot *new_slots;

        if (needed_new > (~(size_t)0 / sizeof(*new_slots)) - awe_slot_capacity ||
            awe_slot_capacity + needed_new > ((size_t)MAXLONGLONG / host_page_size))
        {
            server_leave_uninterrupted_section( &virtual_mutex, &sigset );
            *num_pages = 0;
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        new_cap = awe_slot_capacity + needed_new;
        new_slots = realloc( awe_slots, new_cap * sizeof(*new_slots) );
        if (!new_slots)
        {
            server_leave_uninterrupted_section( &virtual_mutex, &sigset );
            *num_pages = 0;
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        memset( new_slots + awe_slot_capacity, 0, needed_new * sizeof(*new_slots) );
        awe_slots = new_slots;
        awe_slot_capacity = new_cap;
    }

    if (awe_slot_capacity > awe_file_pages)
    {
        if (ftruncate( awe_backing_fd, (off_t)awe_slot_capacity * host_page_size ) == 0)
            awe_file_pages = awe_slot_capacity;
    }

    for (i = 0; i < awe_file_pages && allocated < req_pages; i++)
    {
        if (!awe_slots[i].allocated)
        {
            awe_slots[i].allocated = TRUE;
            awe_slots[i].mapped_va = NULL;
            pfn_array[allocated++] = (ULONG_PTR)(i + 1);
        }
    }
    if (allocated) awe_ever_allocated = TRUE;

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    *num_pages = allocated;
    return allocated ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}

/***********************************************************************
 *             NtAllocateUserPhysicalPages   (NTDLL.@)
 *             ZwAllocateUserPhysicalPages   (NTDLL.@)
 */
NTSTATUS WINAPI NtAllocateUserPhysicalPages( HANDLE process, ULONG_PTR *num_pages,
                                             ULONG_PTR *pfn_array )
{
    return allocate_user_physical_pages( process, num_pages, pfn_array );
}

/***********************************************************************
 *             NtAllocateUserPhysicalPagesEx   (NTDLL.@)
 *             ZwAllocateUserPhysicalPagesEx   (NTDLL.@)
 */
NTSTATUS WINAPI NtAllocateUserPhysicalPagesEx( HANDLE process, ULONG_PTR *num_pages,
                                               ULONG_PTR *pfn_array,
                                               MEM_EXTENDED_PARAMETER *parameters, ULONG count )
{
    static const ULONG allowed_ext_mask = (1u << MemExtendedParameterNumaNode) |
                                          (1u << MemExtendedParameterAttributeFlags);
    ULONG_PTR limit_low = 0, limit_high = 0, align = 0;
    ULONG attributes = 0;
    USHORT machine = 0;
    NTSTATUS status;

    status = get_extended_params( parameters, count, allowed_ext_mask, FALSE, MEM_PHYSICAL,
                                  &limit_low, &limit_high, &align, &attributes, &machine );
    if (status) return status;

    if (attributes)
    {
        /* Only bits {1 (2MB), 3 (64KB), 4 (1GB)} allowed, at most one bit set */
        if ((attributes & ~0x1au) || (attributes & (attributes - 1)))
            return STATUS_INVALID_PARAMETER;
    }

    return allocate_user_physical_pages( process, num_pages, pfn_array );
}

/***********************************************************************
 *             NtFreeUserPhysicalPages   (NTDLL.@)
 *             ZwFreeUserPhysicalPages   (NTDLL.@)
 */
NTSTATUS WINAPI NtFreeUserPhysicalPages( HANDLE process, ULONG_PTR *num_pages,
                                         ULONG_PTR *pfn_array )
{
    ULONG_PTR req_pages, freed = 0, i;
    BOOL is_self = FALSE;
    NTSTATUS status = STATUS_SUCCESS;
    sigset_t sigset;

    if (!num_pages) return STATUS_ACCESS_VIOLATION;

    __TRY
    {
        req_pages = *(ULONG_PTR volatile *)num_pages;
        *(ULONG_PTR volatile *)num_pages = 0;
    }
    __EXCEPT
    {
        return STATUS_ACCESS_VIOLATION;
    }
    __ENDTRY

    if (!req_pages) return STATUS_INVALID_PARAMETER;
    if (!pfn_array || req_pages > (~(SIZE_T)0 / sizeof(ULONG_PTR)) ||
        !virtual_check_buffer_for_read( pfn_array, req_pages * sizeof(ULONG_PTR) ))
        return STATUS_ACCESS_VIOLATION;

    if ((status = check_process_vm_access( process, PROCESS_VM_OPERATION, &is_self )))
        return status;
    if (!is_self)
        return STATUS_NOT_IMPLEMENTED;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if (!awe_ever_allocated)
    {
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
        return STATUS_INVALID_PARAMETER_1;
    }

    for (i = 0; i < req_pages; i++)
    {
        ULONG_PTR pfn = pfn_array[i];
        if (!pfn || pfn > awe_slot_capacity || !awe_slots[pfn - 1].allocated)
        {
            status = STATUS_INVALID_PARAMETER;
            continue;
        }
        if (awe_slots[pfn - 1].mapped_va)
        {
            void *va = awe_slots[pfn - 1].mapped_va;
            anon_mmap_fixed( va, host_page_size, PROT_NONE, 0 );
            reset_page_vprot( va, host_page_size );
            awe_slots[pfn - 1].mapped_va = NULL;
        }
        awe_slots[pfn - 1].allocated = FALSE;
        freed++;
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );

    *num_pages = freed;
    return status;
}

/***********************************************************************
 *             NtMapUserPhysicalPages   (NTDLL.@)
 *             ZwMapUserPhysicalPages   (NTDLL.@)
 */
NTSTATUS WINAPI NtMapUserPhysicalPages( PVOID addr, ULONG_PTR num_pages, ULONG_PTR *pfn_array )
{
    struct file_view *view;
    char *base;
    SIZE_T size;
    ULONG_PTR i, j;
    sigset_t sigset;
    NTSTATUS status = STATUS_SUCCESS;

    if (!num_pages || num_pages > ((~(SIZE_T)0) >> page_shift))
        return STATUS_INVALID_PARAMETER;

    base = ROUND_ADDR( addr, page_mask );
    size = num_pages << page_shift;
    if (!base || (UINT_PTR)base + size < (UINT_PTR)base ||
        is_beyond_limit( base, size, address_space_limit ))
        return STATUS_INVALID_PARAMETER;

    if (pfn_array && (num_pages > (~(SIZE_T)0 / sizeof(ULONG_PTR)) ||
        !virtual_check_buffer_for_read( pfn_array, num_pages * sizeof(ULONG_PTR) )))
        return STATUS_ACCESS_VIOLATION;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    if (!(view = find_view( base, size )) || !(view->protect & VPROT_PHYSICAL))
    {
        server_leave_uninterrupted_section( &virtual_mutex, &sigset );
        return view ? STATUS_CONFLICTING_ADDRESSES : STATUS_INVALID_ADDRESS;
    }

    /* Validate all PFNs first when mapping */
    if (pfn_array)
    {
        for (i = 0; i < num_pages; i++)
        {
            ULONG_PTR pfn = pfn_array[i];
            if (!pfn || pfn > awe_slot_capacity || !awe_slots[pfn - 1].allocated)
            {
                status = STATUS_INVALID_PARAMETER;
                break;
            }
            if (awe_slots[pfn - 1].mapped_va)
            {
                status = STATUS_CONFLICTING_ADDRESSES;
                break;
            }
            for (j = 0; j < i; j++)
            {
                if (pfn_array[j] == pfn)
                {
                    status = STATUS_CONFLICTING_ADDRESSES;
                    break;
                }
            }
            if (status) break;
        }
    }

    if (!status && pfn_array && !alloc_pages_vprot( base, size ))
        status = STATUS_NO_MEMORY;

    if (!status)
    {
        /* Unmap any PFNs currently mapped in [base, base + size) */
        awe_clear_mapped_range( base, size );

        if (!pfn_array)
        {
            anon_mmap_fixed( base, size, PROT_NONE, 0 );
            reset_page_vprot( base, size );
        }
        else
        {
            BYTE page_vprot = VPROT_COMMITTED | (view->protect & (VPROT_READ | VPROT_WRITE));
            int unix_prot = get_unix_prot( page_vprot );

            for (i = 0; i < num_pages; i++)
            {
                ULONG_PTR pfn = pfn_array[i];
                char *page_va = base + (i << page_shift);
                if (mmap( page_va, host_page_size, unix_prot, MAP_SHARED | MAP_FIXED,
                          awe_backing_fd, (off_t)(pfn - 1) * host_page_size ) == MAP_FAILED)
                {
                    status = STATUS_NO_MEMORY;
                    break;
                }
                set_page_vprot( page_va, host_page_size, page_vprot );
                awe_slots[pfn - 1].mapped_va = page_va;
            }
        }
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}

/***********************************************************************
 *             NtMapUserPhysicalPagesScatter   (NTDLL.@)
 *             ZwMapUserPhysicalPagesScatter   (NTDLL.@)
 */
NTSTATUS WINAPI NtMapUserPhysicalPagesScatter( PVOID *addresses, ULONG_PTR num_pages,
                                               ULONG_PTR *pfn_array )
{
    ULONG_PTR i, j;
    sigset_t sigset;
    NTSTATUS status = STATUS_SUCCESS;

    if (!num_pages || num_pages > ((~(SIZE_T)0) >> page_shift))
        return STATUS_INVALID_PARAMETER;

    if (!addresses || num_pages > (~(SIZE_T)0 / sizeof(PVOID)) ||
        !virtual_check_buffer_for_read( addresses, num_pages * sizeof(PVOID) ))
        return STATUS_ACCESS_VIOLATION;

    if (pfn_array && (num_pages > (~(SIZE_T)0 / sizeof(ULONG_PTR)) ||
        !virtual_check_buffer_for_read( pfn_array, num_pages * sizeof(ULONG_PTR) )))
        return STATUS_ACCESS_VIOLATION;

    server_enter_uninterrupted_section( &virtual_mutex, &sigset );

    /* Validate every address lies in a MEM_PHYSICAL view and all PFNs are valid & unique */
    for (i = 0; i < num_pages; i++)
    {
        char *va = ROUND_ADDR( addresses[i], page_mask );
        struct file_view *view;

        if (!va || is_beyond_limit( va, page_size, address_space_limit ) ||
            !(view = find_view( va, page_size )) || !(view->protect & VPROT_PHYSICAL))
        {
            status = STATUS_CONFLICTING_ADDRESSES;
            break;
        }
        if (pfn_array)
        {
            ULONG_PTR pfn = pfn_array[i];
            if (!pfn || pfn > awe_slot_capacity || !awe_slots[pfn - 1].allocated)
            {
                status = STATUS_INVALID_PARAMETER;
                break;
            }
            if (awe_slots[pfn - 1].mapped_va)
            {
                status = STATUS_CONFLICTING_ADDRESSES;
                break;
            }
            for (j = 0; j < i; j++)
            {
                if (pfn_array[j] == pfn)
                {
                    status = STATUS_CONFLICTING_ADDRESSES;
                    break;
                }
            }
            if (status) break;
        }
    }

    if (!status)
    {
        for (i = 0; i < num_pages; i++)
        {
            char *va = ROUND_ADDR( addresses[i], page_mask );
            struct file_view *view = find_view( va, page_size );
            size_t s;

            for (s = 0; s < awe_slot_capacity; s++)
                if (awe_slots[s].mapped_va == va) awe_slots[s].mapped_va = NULL;

            if (!pfn_array)
            {
                anon_mmap_fixed( va, host_page_size, PROT_NONE, 0 );
                reset_page_vprot( va, host_page_size );
            }
            else
            {
                ULONG_PTR pfn = pfn_array[i];
                BYTE page_vprot = VPROT_COMMITTED | (view->protect & (VPROT_READ | VPROT_WRITE));
                int unix_prot = get_unix_prot( page_vprot );

                if (!alloc_pages_vprot( va, host_page_size ) ||
                    mmap( va, host_page_size, unix_prot, MAP_SHARED | MAP_FIXED,
                          awe_backing_fd, (off_t)(pfn - 1) * host_page_size ) == MAP_FAILED)
                {
                    status = STATUS_NO_MEMORY;
                    break;
                }
                set_page_vprot( va, host_page_size, page_vprot );
                awe_slots[pfn - 1].mapped_va = va;
            }
        }
    }

    server_leave_uninterrupted_section( &virtual_mutex, &sigset );
    return status;
}


/***********************************************************************
 *           NtPssCaptureVaSpaceBulk (NTDLL.@)
 */
NTSTATUS WINAPI NtPssCaptureVaSpaceBulk( HANDLE process, PVOID base_address, PVOID bulk_info,
                                         SIZE_T bulk_size, SIZE_T *ret_size )
{
    MEMORY_BASIC_INFORMATION mbi;
    SIZE_T out_len = 0;
    NTSTATUS status;

    TRACE( "(%p, %p, %p, %zu, %p)\n", process, base_address, bulk_info, bulk_size, ret_size );

    if (!bulk_info || bulk_size < sizeof(mbi))
    {
        if (ret_size) *ret_size = sizeof(mbi);
        return STATUS_BUFFER_TOO_SMALL;
    }

    status = NtQueryVirtualMemory( process, base_address, MemoryBasicInformation, &mbi, sizeof(mbi), &out_len );
    if (!status)
    {
        memcpy( bulk_info, &mbi, sizeof(mbi) );
        if (ret_size) *ret_size = sizeof(mbi);
    }
    return status;
}


/***********************************************************************
 *           NtCreateEnclave (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateEnclave( HANDLE process, PVOID *base_address, ULONG_PTR zero_bits, SIZE_T size,
                                 SIZE_T initial_commit, ULONG enclave_type, PVOID enclave_info,
                                 ULONG info_len, ULONG *enclave_error )
{
    FIXME( "(%p, %p, %#lx, %zu, %zu, %u, %p, %u, %p) stub\n", process, base_address,
           (unsigned long)zero_bits, size, initial_commit, (unsigned int)enclave_type,
           enclave_info, (unsigned int)info_len, enclave_error );
    if (enclave_error) *enclave_error = 0;
    return STATUS_NOT_SUPPORTED;
}


/***********************************************************************
 *           NtInitializeEnclave (NTDLL.@)
 */
NTSTATUS WINAPI NtInitializeEnclave( HANDLE process, PVOID base_address, PVOID enclave_info,
                                     ULONG info_len, ULONG *enclave_error )
{
    FIXME( "(%p, %p, %p, %u, %p) stub\n", process, base_address, enclave_info, (unsigned int)info_len, enclave_error );
    if (enclave_error) *enclave_error = 0;
    return STATUS_NOT_SUPPORTED;
}


/***********************************************************************
 *           NtLoadEnclaveData (NTDLL.@)
 */
NTSTATUS WINAPI NtLoadEnclaveData( HANDLE process, PVOID base_address, PVOID buffer, SIZE_T buffer_size,
                                   ULONG protect, PVOID page_info, ULONG info_len,
                                   SIZE_T *num_written, ULONG *enclave_error )
{
    FIXME( "(%p, %p, %p, %zu, %#x, %p, %u, %p, %p) stub\n", process, base_address, buffer, buffer_size,
           (unsigned int)protect, page_info, (unsigned int)info_len, num_written, enclave_error );
    if (num_written) *num_written = 0;
    if (enclave_error) *enclave_error = 0;
    return STATUS_NOT_SUPPORTED;
}


/***********************************************************************
 *           NtCallEnclave (NTDLL.@)
 */
NTSTATUS WINAPI NtCallEnclave( PVOID routine, PVOID param, BOOLEAN wait_for_thread, PVOID *ret_val )
{
    FIXME( "(%p, %p, %u, %p) stub\n", routine, param, wait_for_thread, ret_val );
    if (ret_val) *ret_val = NULL;
    return STATUS_NOT_SUPPORTED;
}


/***********************************************************************
 *           NtTerminateEnclave (NTDLL.@)
 */
NTSTATUS WINAPI NtTerminateEnclave( PVOID base_address, BOOLEAN wait_for_threads )
{
    FIXME( "(%p, %u) stub\n", base_address, wait_for_threads );
    return STATUS_NOT_SUPPORTED;
}
