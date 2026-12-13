/*
 * NT process handling
 *
 * Copyright 1996-1998 Marcus Meissner
 * Copyright 2018, 2020 Alexandre Julliard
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

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/time.h>
#ifdef HAVE_SYS_TIMES_H
# include <sys/times.h>
#endif
#include <sys/types.h>
#include <sys/wait.h>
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
#ifdef HAVE_MACH_MACH_H
# include <mach/mach.h>
#endif

#include "ntstatus.h"
#include "windef.h"
#include "winternl.h"
#include "winioctl.h"
#include "ddk/ntddk.h"
#include "unix_private.h"
#include "wine/condrv.h"
#include "wine/server.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(process);


static ULONG execute_flags = MEM_EXECUTE_OPTION_DISABLE;

static UINT process_error_mode;
ULONG process_cookie = 0xdeadbeef;
static ULONG mitigation_policies[MaxProcessMitigationPolicy];
static ULONG leap_second_flags;

static ULONG query_process_info_alignment( PROCESSINFOCLASS class )
{
    switch (class)
    {
    case ProcessPriorityClass:
    case ProcessProtectionInformation:
    case ProcessInPrivate:
    case ProcessHighGraphicsPriorityInformation:
    case ProcessEnableReadWriteVmLogging:
        return 1;
    case ProcessGroupInformation:
        return 2;
    case ProcessCommitReleaseInformation:
    case ProcessSequenceNumber:
    case ProcessSecurityDomainInformation:
        return 8;
    default:
        return 4;
    }
}

static ULONG set_process_info_alignment( PROCESSINFOCLASS class )
{
    switch (class)
    {
    case ProcessEnableAlignmentFaultFixup:
    case ProcessPriorityClass:
    case ProcessForegroundInformation:
    case ProcessInPrivate:
    case ProcessHighGraphicsPriorityInformation:
    case ProcessEnableReadWriteVmLogging:
        return 1;
    default:
        return 4;
    }
}

static void fill_io_counters( IO_COUNTERS *pii )
{
    memset( pii, 0, sizeof(*pii) );
#ifdef __linux__
    {
        FILE *f = fopen( "/proc/self/io", "r" );
        if (f)
        {
            char line[128];
            unsigned long long val;
            while (fgets( line, sizeof(line), f ))
            {
                if (sscanf( line, "rchar: %llu", &val ) == 1) pii->ReadTransferCount = val;
                else if (sscanf( line, "wchar: %llu", &val ) == 1) pii->WriteTransferCount = val;
                else if (sscanf( line, "syscr: %llu", &val ) == 1) pii->ReadOperationCount = val;
                else if (sscanf( line, "syscw: %llu", &val ) == 1) pii->WriteOperationCount = val;
            }
            fclose( f );
        }
        pii->OtherOperationCount = pii->ReadOperationCount + pii->WriteOperationCount;
        if (!pii->OtherOperationCount) pii->OtherOperationCount = 1;
    }
#else
    pii->OtherOperationCount = 1;
#endif
}

static char **build_argv( const UNICODE_STRING *cmdline, int reserved )
{
    char **argv, *arg, *src, *dst;
    int argc, in_quotes = 0, bcount = 0, len = cmdline->Length / sizeof(WCHAR);

    if (!(src = malloc( len * 3 + 1 ))) return NULL;
    len = ntdll_wcstoumbs( cmdline->Buffer, len, src, len * 3, FALSE );
    src[len++] = 0;

    argc = reserved + 2 + len / 2;
    argv = malloc( argc * sizeof(*argv) + len );
    arg = dst = (char *)(argv + argc);
    argc = reserved;
    while (*src)
    {
        if ((*src == ' ' || *src == '\t') && !in_quotes)
        {
            /* skip the remaining spaces */
            while (*src == ' ' || *src == '\t') src++;
            if (!*src) break;
            /* close the argument and copy it */
            *dst++ = 0;
            argv[argc++] = arg;
            /* start with a new argument */
            arg = dst;
            bcount = 0;
        }
        else if (*src == '\\')
        {
            *dst++ = *src++;
            bcount++;
        }
        else if (*src == '"')
        {
            if ((bcount & 1) == 0)
            {
                /* Preceded by an even number of '\', this is half that
                 * number of '\', plus a '"' which we discard.
                 */
                dst -= bcount / 2;
                src++;
                if (in_quotes && *src == '"') *dst++ = *src++;
                else in_quotes = !in_quotes;
            }
            else
            {
                /* Preceded by an odd number of '\', this is half that
                 * number of '\' followed by a '"'
                 */
                dst -= bcount / 2 + 1;
                *dst++ = *src++;
            }
            bcount = 0;
        }
        else  /* a regular character */
        {
            *dst++ = *src++;
            bcount = 0;
        }
    }
    *dst = 0;
    argv[argc++] = arg;
    argv[argc] = NULL;
    return argv;
}


/***********************************************************************
 *           get_non_pe_file_info
 */
static NTSTATUS get_non_pe_file_info( int fd, struct pe_image_info *info )
{
    union
    {
        struct
        {
            unsigned char magic[4];
            unsigned char class;
            unsigned char data;
            unsigned char version;
            unsigned char ignored1[9];
            unsigned short type;
            unsigned short machine;
            unsigned char ignored2[8];
            unsigned int phoff;
            unsigned char ignored3[12];
            unsigned short phnum;
        } elf;
        struct
        {
            unsigned char magic[4];
            unsigned char class;
            unsigned char data;
            unsigned char ignored1[10];
            unsigned short type;
            unsigned short machine;
            unsigned char ignored2[12];
            unsigned __int64 phoff;
            unsigned char ignored3[16];
            unsigned short phnum;
        } elf64;
        struct
        {
            unsigned int magic;
            unsigned int cputype;
            unsigned int cpusubtype;
            unsigned int filetype;
        } macho;
        IMAGE_DOS_HEADER mz;
    } header;

    off_t pos;

    if (pread( fd, &header, sizeof(header), 0 ) != sizeof(header)) return STATUS_INVALID_IMAGE_NOT_MZ;

    if (!memcmp( header.elf.magic, "\177ELF", 4 ))
    {
        unsigned int type;
        unsigned short phnum;

        if (header.elf.version != 1 /* EV_CURRENT */) return STATUS_INVALID_IMAGE_NOT_MZ;
#ifdef WORDS_BIGENDIAN
        if (header.elf.data != 2 /* ELFDATA2MSB */) return STATUS_INVALID_IMAGE_NOT_MZ;
#else
        if (header.elf.data != 1 /* ELFDATA2LSB */) return STATUS_INVALID_IMAGE_NOT_MZ;
#endif
        switch (header.elf.machine)
        {
        case 3:   info->machine = IMAGE_FILE_MACHINE_I386; break;
        case 40:  info->machine = IMAGE_FILE_MACHINE_ARMNT; break;
        case 62:  info->machine = IMAGE_FILE_MACHINE_AMD64; break;
        case 183: info->machine = IMAGE_FILE_MACHINE_ARM64; break;
        }
        if (header.elf.type != 3 /* ET_DYN */) return STATUS_INVALID_IMAGE_NOT_MZ;
        if (header.elf.class == 2 /* ELFCLASS64 */)
        {
            pos = header.elf64.phoff;
            phnum = header.elf64.phnum;
        }
        else
        {
            pos = header.elf.phoff;
            phnum = header.elf.phnum;
        }
        while (phnum--)
        {
            if (pread( fd, &type, sizeof(type), pos ) != sizeof(type)) return STATUS_INVALID_IMAGE_NOT_MZ;
            if (type == 3 /* PT_INTERP */) return STATUS_INVALID_IMAGE_NOT_MZ;
            pos += (header.elf.class == 2) ? 56 : 32;
        }
        return STATUS_SUCCESS;
    }
    else if (header.macho.magic == 0xfeedface || header.macho.magic == 0xfeedfacf)
    {
        switch (header.macho.cputype)
        {
        case 0x00000007: info->machine = IMAGE_FILE_MACHINE_I386; break;
        case 0x01000007: info->machine = IMAGE_FILE_MACHINE_AMD64; break;
        case 0x0000000c: info->machine = IMAGE_FILE_MACHINE_ARMNT; break;
        case 0x0100000c: info->machine = IMAGE_FILE_MACHINE_ARM64; break;
        }
        if (header.macho.filetype == 8) return STATUS_SUCCESS;
    }
    else if (header.mz.e_magic == IMAGE_DOS_SIGNATURE)
    {
        IMAGE_OS2_HEADER os2;

        if (pread( fd, &os2, sizeof(os2), header.mz.e_lfanew ) != sizeof(os2))
            return STATUS_INVALID_IMAGE_PROTECT;
        if (os2.ne_magic != IMAGE_OS2_SIGNATURE) return STATUS_INVALID_IMAGE_PROTECT;
        if (os2.ne_exetyp != 2) return STATUS_INVALID_IMAGE_NE_FORMAT;
        if (os2.ne_flags & 0x8000 /* NE_FFLAGS_LIBMODULE */) return STATUS_INVALID_IMAGE_FORMAT;
        return STATUS_INVALID_IMAGE_WIN_16;
    }
    return STATUS_INVALID_IMAGE_NOT_MZ;
}


/***********************************************************************
 *           get_pe_file_info
 */
static unsigned int get_pe_file_info( OBJECT_ATTRIBUTES *attr, UNICODE_STRING *nt_name,
                                      char **unix_name, HANDLE *handle, struct pe_image_info *info )
{
    unsigned int status;
    HANDLE mapping;

    *handle = 0;
    memset( info, 0, sizeof(*info) );
    if (!(status = get_nt_and_unix_names( attr, nt_name, unix_name, FILE_OPEN, FALSE )))
    {
        status = open_unix_file( handle, *unix_name, GENERIC_READ | SYNCHRONIZE, attr, 0,
                                 FILE_SHARE_READ | FILE_SHARE_DELETE,
                                 FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0 );
    }
    if (status) goto done;

    if (!(status = NtCreateSection( &mapping, STANDARD_RIGHTS_REQUIRED | SECTION_QUERY |
                                    SECTION_MAP_READ | SECTION_MAP_EXECUTE,
                                    NULL, NULL, PAGE_EXECUTE_READ, SEC_IMAGE, *handle )))
    {
        SERVER_START_REQ( get_mapping_info )
        {
            req->handle = wine_server_obj_handle( mapping );
            req->access = SECTION_QUERY;
            wine_server_set_reply( req, info, sizeof(*info) );
            status = wine_server_call( req );
        }
        SERVER_END_REQ;
        NtClose( mapping );
        if (info->image_charact & IMAGE_FILE_DLL) return STATUS_INVALID_IMAGE_FORMAT;
    }
    else if (status == STATUS_INVALID_IMAGE_NOT_MZ || status == STATUS_INVALID_IMAGE_WIN_16)
    {
        int unix_fd, needs_close;

        if (!server_get_unix_fd( *handle, FILE_READ_DATA, &unix_fd, &needs_close, NULL, NULL ))
        {
            status = get_non_pe_file_info( unix_fd, info );
            if (needs_close) close( unix_fd );
        }
    }

 done:
    if (status && is_prefix_bootstrap && is_system_dir_path( attr->ObjectName, &info->machine ))
    {
        TRACE( "assuming %04x builtin for %s\n", info->machine, debugstr_us(attr->ObjectName));
        return STATUS_SUCCESS;
    }
    return status;
}


/***********************************************************************
 *           get_env_size
 */
static ULONG get_env_size( const RTL_USER_PROCESS_PARAMETERS *params, char **winedebug )
{
    WCHAR *ptr = params->Environment;

    while (*ptr)
    {
        static const WCHAR WINEDEBUG[] = {'W','I','N','E','D','E','B','U','G','=',0};
        if (!*winedebug && !wcsncmp( ptr, WINEDEBUG, ARRAY_SIZE( WINEDEBUG ) - 1 ))
        {
            DWORD len = wcslen(ptr) * 3 + 1;
            if ((*winedebug = malloc( len )))
                ntdll_wcstoumbs( ptr, wcslen(ptr) + 1, *winedebug, len, FALSE );
        }
        ptr += wcslen(ptr) + 1;
    }
    ptr++;
    return (ptr - params->Environment) * sizeof(WCHAR);
}


/***********************************************************************
 *           get_unix_curdir
 */
static int get_unix_curdir( const RTL_USER_PROCESS_PARAMETERS *params )
{
    UNICODE_STRING nt_name, true_nt_name;
    OBJECT_ATTRIBUTES attr;
    NTSTATUS status;
    HANDLE handle;
    int fd = -1;
    char *unix_name;

    if (get_nt_path( params->CurrentDirectory.DosPath.Buffer, &nt_name )) return -1;
    nt_name.Length = wcslen( nt_name.Buffer ) * sizeof(WCHAR);

    InitializeObjectAttributes( &attr, &nt_name, OBJ_CASE_INSENSITIVE, 0, NULL );
    status = get_nt_and_unix_names( &attr, &true_nt_name, &unix_name, FILE_OPEN, FALSE );
    if (status) goto done;
    status = open_unix_file( &handle, unix_name, FILE_TRAVERSE | SYNCHRONIZE, &attr, 0,
                             FILE_SHARE_READ | FILE_SHARE_DELETE,
                             FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0 );
    if (status) goto done;
    wine_server_handle_to_fd( handle, FILE_TRAVERSE, &fd, NULL );
    NtClose( handle );

done:
    free( unix_name );
    free( nt_name.Buffer );
    free( true_nt_name.Buffer );
    return fd;
}


/***********************************************************************
 *           set_stdio_fd
 */
static void set_stdio_fd( int stdin_fd, int stdout_fd )
{
    int fd = -1;

    if (stdin_fd == -1 || stdout_fd == -1)
    {
        fd = open( "/dev/null", O_RDWR );
        if (stdin_fd == -1) stdin_fd = fd;
        if (stdout_fd == -1) stdout_fd = fd;
    }

    if (stdin_fd != 0) dup2( stdin_fd, 0 );
    if (stdout_fd != 1) dup2( stdout_fd, 1 );
    if (fd != -1) close( fd );
}


/***********************************************************************
 *           is_unix_console_handle
 */
static BOOL is_unix_console_handle( HANDLE handle )
{
    return !sync_ioctl( handle, IOCTL_CONDRV_IS_UNIX, NULL, 0, NULL, 0 );
}


/***********************************************************************
 *           spawn_process
 */
static NTSTATUS spawn_process( const RTL_USER_PROCESS_PARAMETERS *params, int socketfd,
                               int unixdir, char *winedebug, const struct pe_image_info *pe_info )
{
    NTSTATUS status = STATUS_SUCCESS;
    int stdin_fd = -1, stdout_fd = -1;
    pid_t pid;
    char **argv;

    if (wine_server_handle_to_fd( params->hStdInput, FILE_READ_DATA, &stdin_fd, NULL ) &&
        isatty(0) && is_unix_console_handle( params->hStdInput ))
        stdin_fd = 0;

    if (wine_server_handle_to_fd( params->hStdOutput, FILE_WRITE_DATA, &stdout_fd, NULL ) &&
        isatty(1) && is_unix_console_handle( params->hStdOutput ))
        stdout_fd = 1;

    if (!(pid = fork()))  /* child */
    {
        if (!(pid = fork()))  /* grandchild */
        {
            if ((peb && peb->ProcessParameters &&
                 params->ProcessGroupId != peb->ProcessParameters->ProcessGroupId) ||
                params->ConsoleHandle == CONSOLE_HANDLE_ALLOC ||
                params->ConsoleHandle == CONSOLE_HANDLE_ALLOC_NO_WINDOW ||
                params->ConsoleHandle == NULL)
            {
                setsid();
                set_stdio_fd( -1, -1 );  /* close stdin and stdout */
            }
            else set_stdio_fd( stdin_fd, stdout_fd );

            if (stdin_fd != -1 && stdin_fd != 0) close( stdin_fd );
            if (stdout_fd != -1 && stdout_fd != 1) close( stdout_fd );

            if (winedebug) putenv( winedebug );
            if (unixdir != -1)
            {
                fchdir( unixdir );
                close( unixdir );
            }
            argv = build_argv( &params->CommandLine, 2 );

            exec_wineloader( argv, socketfd, pe_info );
            _exit(1);
        }

        _exit(pid == -1);
    }

    if (pid != -1)
    {
        /* reap child */
        pid_t wret;
        do {
            wret = waitpid(pid, NULL, 0);
        } while (wret < 0 && errno == EINTR);
    }
    else status = STATUS_NO_MEMORY;

    if (stdin_fd != -1 && stdin_fd != 0) close( stdin_fd );
    if (stdout_fd != -1 && stdout_fd != 1) close( stdout_fd );
    return status;
}


/***********************************************************************
 *           __wine_unix_spawnvp
 */
NTSTATUS WINAPI __wine_unix_spawnvp( char * const argv[], int wait )
{
    pid_t pid, wret;
    int fd[2], status, err;

#ifdef HAVE_PIPE2
    if (pipe2( fd, O_CLOEXEC ) == -1)
#endif
    {
        if (pipe(fd) == -1) return STATUS_TOO_MANY_OPENED_FILES;
        fcntl( fd[0], F_SETFD, FD_CLOEXEC );
        fcntl( fd[1], F_SETFD, FD_CLOEXEC );
    }

    if (!(pid = fork()))
    {
        /* in child */
        close( fd[0] );
        signal( SIGPIPE, SIG_DFL );
        if (!wait)
        {
            if (!(pid = fork())) execvp( argv[0], argv ); /* in grandchild */
            if (pid > 0) _exit(0); /* exit child if fork succeeded */
        }
        else execvp( argv[0], argv );

        err = errno_to_status( errno );
        write( fd[1], &err, sizeof(err) );
        _exit(1);
    }
    close( fd[1] );

    if (pid != -1)
    {
        while (pid != (wret = waitpid( pid, &status, 0 )))
            if (wret == -1 && errno != EINTR) break;

        if (read( fd[0], &err, sizeof(err) ) <= 0)  /* if we read something, exec or second fork failed */
        {
            if (pid == wret && WIFEXITED(status)) err = WEXITSTATUS(status);
            else err = 255;  /* abnormal exit with an abort or an interrupt */
        }
    }
    else err = errno_to_status( errno );

    close( fd[0] );
    return err;
}


/***********************************************************************
 *           unixcall_wine_spawnvp
 */
NTSTATUS unixcall_wine_spawnvp( void *args )
{
    struct wine_spawnvp_params *params = args;

    return __wine_unix_spawnvp( params->argv, params->wait );
}


#ifdef _WIN64
/***********************************************************************
 *		wow64_wine_spawnvp
 */
NTSTATUS wow64_wine_spawnvp( void *args )
{
    struct
    {
        ULONG argv;
        int   wait;
    } const *params32 = args;

    ULONG *argv32 = ULongToPtr( params32->argv );
    unsigned int i, count = 0;
    char **argv;
    NTSTATUS ret;

    while (argv32[count]) count++;
    argv = malloc( (count + 1) * sizeof(*argv) );
    for (i = 0; i < count; i++) argv[i] = ULongToPtr( argv32[i] );
    argv[count] = NULL;
    ret = __wine_unix_spawnvp( argv, params32->wait );
    free( argv );
    return ret;
}
#endif

/***********************************************************************
 *           fork_and_exec
 *
 * Fork and exec a new Unix binary, checking for errors.
 */
static NTSTATUS fork_and_exec( OBJECT_ATTRIBUTES *attr, const char *unix_name, int unixdir,
                               const RTL_USER_PROCESS_PARAMETERS *params )
{
    pid_t pid;
    int fd[2], stdin_fd = -1, stdout_fd = -1;
    char **argv;
    NTSTATUS status = STATUS_SUCCESS;

#ifdef HAVE_PIPE2
    if (pipe2( fd, O_CLOEXEC ) == -1)
#endif
    {
        if (pipe(fd) == -1) return STATUS_TOO_MANY_OPENED_FILES;
        fcntl( fd[0], F_SETFD, FD_CLOEXEC );
        fcntl( fd[1], F_SETFD, FD_CLOEXEC );
    }

    if (wine_server_handle_to_fd( params->hStdInput, FILE_READ_DATA, &stdin_fd, NULL ) &&
        isatty(0) && is_unix_console_handle( params->hStdInput ))
        stdin_fd = 0;

    if (wine_server_handle_to_fd( params->hStdOutput, FILE_WRITE_DATA, &stdout_fd, NULL ) &&
        isatty(1) && is_unix_console_handle( params->hStdOutput ))
        stdout_fd = 1;

    if (!(pid = fork()))  /* child */
    {
        if (!(pid = fork()))  /* grandchild */
        {
            close( fd[0] );

            if ((peb && peb->ProcessParameters &&
                 params->ProcessGroupId != peb->ProcessParameters->ProcessGroupId) ||
                params->ConsoleHandle == CONSOLE_HANDLE_ALLOC ||
                params->ConsoleHandle == CONSOLE_HANDLE_ALLOC_NO_WINDOW ||
                params->ConsoleHandle == NULL)
            {
                setsid();
                set_stdio_fd( -1, -1 );  /* close stdin and stdout */
            }
            else set_stdio_fd( stdin_fd, stdout_fd );

            if (stdin_fd != -1 && stdin_fd != 0) close( stdin_fd );
            if (stdout_fd != -1 && stdout_fd != 1) close( stdout_fd );

            /* Reset signals that we previously set to SIG_IGN */
            signal( SIGPIPE, SIG_DFL );

            argv = build_argv( &params->CommandLine, 0 );
            if (unixdir != -1)
            {
                fchdir( unixdir );
                close( unixdir );
            }
            execv( unix_name, argv );
        }

        if (pid <= 0)  /* grandchild if exec failed or child if fork failed */
        {
            switch (errno)
            {
            case EPERM:
            case EACCES: status = STATUS_ACCESS_DENIED; break;
            case ENOENT: status = STATUS_OBJECT_NAME_NOT_FOUND; break;
            case EMFILE:
            case ENFILE: status = STATUS_TOO_MANY_OPENED_FILES; break;
            case ENOEXEC:
            case EINVAL: status = STATUS_INVALID_IMAGE_FORMAT; break;
            default:     status = STATUS_NO_MEMORY; break;
            }
            write( fd[1], &status, sizeof(status) );
            _exit(1);
        }
        _exit(0); /* child if fork succeeded */
    }
    close( fd[1] );

    if (pid != -1)
    {
        /* reap child */
        pid_t wret;
        do {
            wret = waitpid(pid, NULL, 0);
        } while (wret < 0 && errno == EINTR);
        read( fd[0], &status, sizeof(status) );  /* if we read something, exec or second fork failed */
    }
    else status = STATUS_NO_MEMORY;

    close( fd[0] );
    if (stdin_fd != -1 && stdin_fd != 0) close( stdin_fd );
    if (stdout_fd != -1 && stdout_fd != 1) close( stdout_fd );
    return status;
}

static NTSTATUS alloc_handle_list( const PS_ATTRIBUTE *handles_attr, obj_handle_t **handles, data_size_t *handles_len )
{
    SIZE_T count, i;
    HANDLE *src;

    *handles = NULL;
    *handles_len = 0;

    if (!handles_attr) return STATUS_SUCCESS;

    count = handles_attr->Size / sizeof(HANDLE);

    if (!(*handles = calloc( sizeof(**handles), count ))) return STATUS_NO_MEMORY;

    src = handles_attr->ValuePtr;
    for (i = 0; i < count; ++i)
        (*handles)[i] = wine_server_obj_handle( src[i] );

    *handles_len = count * sizeof(**handles);

    return STATUS_SUCCESS;
}

/**********************************************************************
 *           NtCreateUserProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateUserProcess( HANDLE *process_handle_ptr, HANDLE *thread_handle_ptr,
                                     ACCESS_MASK process_access, ACCESS_MASK thread_access,
                                     OBJECT_ATTRIBUTES *process_attr, OBJECT_ATTRIBUTES *thread_attr,
                                     ULONG process_flags, ULONG thread_flags,
                                     RTL_USER_PROCESS_PARAMETERS *params, PS_CREATE_INFO *info,
                                     PS_ATTRIBUTE_LIST *ps_attr )
{
    unsigned int status;
    BOOL success = FALSE;
    HANDLE file_handle, process_info = 0, process_handle = 0, thread_handle = 0;
    struct object_attributes *objattr;
    data_size_t attr_len;
    char *winedebug = NULL;
    char *unix_name = NULL;
    struct startup_info_data *startup_info = NULL;
    ULONG startup_info_size, env_size;
    int unixdir, socketfd[2] = { -1, -1 };
    struct pe_image_info pe_info;
    ULONG process_id, thread_id;
    USHORT machine = 0;
    HANDLE parent = 0, debug = 0, token = 0;
    UNICODE_STRING nt_name, path = {0};
    OBJECT_ATTRIBUTES attr, empty_attr = { sizeof(empty_attr) };
    SIZE_T i, attr_count, total_len;
    const PS_ATTRIBUTE *handles_attr = NULL, *jobs_attr = NULL;
    data_size_t handles_size, jobs_size;
    obj_handle_t *handles, *jobs;

    if ((process_flags & 0xff317838) || (process_flags & 0x8400) == 0x8400)
    {
        WARN( "Invalid process flags %#x.\n", process_flags );
        return STATUS_INVALID_PARAMETER;
    }

    if (thread_flags & ~THREAD_CREATE_FLAGS_CREATE_SUSPENDED)
    {
        WARN( "Invalid thread flags %#x.\n", thread_flags );
        return STATUS_INVALID_PARAMETER;
    }

    if (!process_handle_ptr || !thread_handle_ptr) return STATUS_ACCESS_VIOLATION;
    if (!virtual_check_buffer_for_write( process_handle_ptr, sizeof(*process_handle_ptr) ) ||
        !virtual_check_buffer_for_write( thread_handle_ptr, sizeof(*thread_handle_ptr) ))
        return STATUS_ACCESS_VIOLATION;
    if (info && !virtual_check_buffer_for_write( info, sizeof(*info) )) return STATUS_ACCESS_VIOLATION;
    if (process_attr && ((ULONG_PTR)process_attr & 3)) return STATUS_DATATYPE_MISALIGNMENT;
    if (!ps_attr || !virtual_check_buffer_for_read( ps_attr, sizeof(ps_attr->TotalLength) ))
        return STATUS_ACCESS_VIOLATION;
    total_len = ps_attr->TotalLength;
    if (total_len < sizeof(ps_attr->TotalLength)) return STATUS_INVALID_PARAMETER;
    if ((ULONG_PTR)ps_attr + total_len < (ULONG_PTR)ps_attr ||
        !virtual_check_buffer_for_read( ps_attr, total_len ))
        return STATUS_ACCESS_VIOLATION;
    attr_count = (total_len - sizeof(ps_attr->TotalLength)) / sizeof(PS_ATTRIBUTE);

    for (i = 0; i < attr_count; i++)
    {
        switch (ps_attr->Attributes[i].Attribute)
        {
        case PS_ATTRIBUTE_PARENT_PROCESS:
            parent = ps_attr->Attributes[i].ValuePtr;
            break;
        case PS_ATTRIBUTE_DEBUG_PORT:
            debug = ps_attr->Attributes[i].ValuePtr;
            break;
        case PS_ATTRIBUTE_IMAGE_NAME:
            path.Length = ps_attr->Attributes[i].Size;
            path.Buffer = ps_attr->Attributes[i].ValuePtr;
            break;
        case PS_ATTRIBUTE_TOKEN:
            token = ps_attr->Attributes[i].ValuePtr;
            break;
        case PS_ATTRIBUTE_HANDLE_LIST:
            if (process_flags & PROCESS_CREATE_FLAGS_INHERIT_HANDLES)
                handles_attr = &ps_attr->Attributes[i];
            break;
        case PS_ATTRIBUTE_JOB_LIST:
            jobs_attr = &ps_attr->Attributes[i];
            break;
        case PS_ATTRIBUTE_MACHINE_TYPE:
            machine = ps_attr->Attributes[i].Value;
            break;
        default:
            if (ps_attr->Attributes[i].Attribute & PS_ATTRIBUTE_INPUT)
                FIXME( "unhandled input attribute %lx\n", ps_attr->Attributes[i].Attribute );
            break;
        }
    }
    if (!process_attr) process_attr = &empty_attr;

    TRACE( "%s image %s cmdline %s parent %p machine %x\n", debugstr_us( &path ),
           debugstr_us( &params->ImagePathName ), debugstr_us( &params->CommandLine ), parent, machine );

    unixdir = get_unix_curdir( params );

    InitializeObjectAttributes( &attr, &path, OBJ_CASE_INSENSITIVE, 0, 0 );
    if ((status = get_pe_file_info( &attr, &nt_name, &unix_name, &file_handle, &pe_info )))
    {
        if (status == STATUS_INVALID_IMAGE_NOT_MZ && !fork_and_exec( &attr, unix_name, unixdir, params ))
        {
            *process_handle_ptr = *thread_handle_ptr = 0;
            memset( info, 0, sizeof(*info) );
            free( unix_name );
            free( nt_name.Buffer );
            return STATUS_SUCCESS;
        }
        goto done;
    }
    if (!machine)
    {
        machine = pe_info.machine;
        if (is_arm64ec() && pe_info.is_hybrid && machine == IMAGE_FILE_MACHINE_ARM64)
            machine = main_image_info.Machine;
    }
    if (!(startup_info = create_startup_info( attr.ObjectName, process_flags, params, &pe_info, &startup_info_size )))
        goto done;
    env_size = get_env_size( params, &winedebug );

    if ((status = wine_server_alloc_object_attributes( process_attr, &objattr, &attr_len ))) goto done;

    if ((status = alloc_handle_list( handles_attr, &handles, &handles_size )))
    {
        free( objattr );
        goto done;
    }

    if ((status = alloc_handle_list( jobs_attr, &jobs, &jobs_size )))
    {
        free( objattr );
        free( handles );
        goto done;
    }

    /* create the socket for the new process */

    if (socketpair( PF_UNIX, SOCK_STREAM, 0, socketfd ) == -1)
    {
        status = STATUS_TOO_MANY_OPENED_FILES;
        free( objattr );
        free( handles );
        free( jobs );
        goto done;
    }
#ifdef SO_PASSCRED
    else
    {
        int enable = 1;
        setsockopt( socketfd[0], SOL_SOCKET, SO_PASSCRED, &enable, sizeof(enable) );
    }
#endif

    wine_server_send_fd( socketfd[1] );

    /* create the process on the server side */

    SERVER_START_REQ( new_process )
    {
        req->token          = wine_server_obj_handle( token );
        req->debug          = wine_server_obj_handle( debug );
        req->parent_process = wine_server_obj_handle( parent );
        req->flags          = process_flags;
        req->socket_fd      = socketfd[1];
        req->access         = process_access;
        req->machine        = machine;
        req->info_size      = startup_info_size;
        req->handles_size   = handles_size;
        req->jobs_size      = jobs_size;
        wine_server_add_data( req, objattr, attr_len );
        wine_server_add_data( req, handles, handles_size );
        wine_server_add_data( req, jobs, jobs_size );
        wine_server_add_data( req, startup_info, startup_info_size );
        wine_server_add_data( req, params->Environment, env_size );
        if (!(status = wine_server_call( req )))
        {
            process_handle = wine_server_ptr_handle( reply->handle );
            process_id     = reply->pid;
        }
        process_info = wine_server_ptr_handle( reply->info );
    }
    SERVER_END_REQ;
    close( socketfd[1] );
    free( objattr );
    free( handles );
    free( jobs );

    if (status)
    {
        switch (status)
        {
        case STATUS_INVALID_IMAGE_WIN_64:
            ERR( "64-bit application %s not supported in 32-bit prefix\n", debugstr_us(&path) );
            break;
        case STATUS_INVALID_IMAGE_FORMAT:
            ERR( "%s not supported on this installation (machine %04x)\n",
                 debugstr_us(&path), pe_info.machine );
            break;
        }
        goto done;
    }

    if ((status = wine_server_alloc_object_attributes( thread_attr, &objattr, &attr_len ))) goto done;

    SERVER_START_REQ( new_thread )
    {
        req->process    = wine_server_obj_handle( process_handle );
        req->access     = thread_access;
        req->flags      = thread_flags;
        req->request_fd = -1;
        wine_server_add_data( req, objattr, attr_len );
        if (!(status = wine_server_call( req )))
        {
            thread_handle = wine_server_ptr_handle( reply->handle );
            thread_id     = reply->tid;
        }
    }
    SERVER_END_REQ;
    free( objattr );
    if (status) goto done;

    /* create the child process */

    if ((status = spawn_process( params, socketfd[0], unixdir, winedebug, &pe_info ))) goto done;

    close( socketfd[0] );
    socketfd[0] = -1;

    /* wait for the new process info to be ready */

    NtWaitForSingleObject( process_info, FALSE, NULL );
    SERVER_START_REQ( get_new_process_info )
    {
        req->info = wine_server_obj_handle( process_info );
        wine_server_call( req );
        success = reply->success;
        status = reply->exit_code;
    }
    SERVER_END_REQ;

    if (!success)
    {
        if (!status) status = STATUS_INTERNAL_ERROR;
        goto done;
    }

    TRACE( "%s pid %04x tid %04x handles %p/%p\n", debugstr_us(&path),
           process_id, thread_id, process_handle, thread_handle );

    /* update output attributes */

    for (i = 0; i < attr_count; i++)
    {
        switch (ps_attr->Attributes[i].Attribute)
        {
        case PS_ATTRIBUTE_CLIENT_ID:
        {
            CLIENT_ID id = make_client_id( process_id, thread_id );
            SIZE_T size = min( ps_attr->Attributes[i].Size, sizeof(id) );
            memcpy( ps_attr->Attributes[i].ValuePtr, &id, size );
            if (ps_attr->Attributes[i].ReturnLength) *ps_attr->Attributes[i].ReturnLength = size;
            break;
        }
        case PS_ATTRIBUTE_IMAGE_INFO:
        {
            SECTION_IMAGE_INFORMATION info;
            SIZE_T size = min( ps_attr->Attributes[i].Size, sizeof(info) );
            virtual_fill_image_information( &pe_info, &info );
            memcpy( ps_attr->Attributes[i].ValuePtr, &info, size );
            if (ps_attr->Attributes[i].ReturnLength) *ps_attr->Attributes[i].ReturnLength = size;
            break;
        }
        case PS_ATTRIBUTE_TEB_ADDRESS:
        default:
            if (!(ps_attr->Attributes[i].Attribute & PS_ATTRIBUTE_INPUT))
                FIXME( "unhandled output attribute %lx\n", ps_attr->Attributes[i].Attribute );
            break;
        }
    }
    *process_handle_ptr = process_handle;
    *thread_handle_ptr = thread_handle;
    process_handle = thread_handle = 0;
    status = STATUS_SUCCESS;

done:
    if (file_handle) NtClose( file_handle );
    if (process_info) NtClose( process_info );
    if (process_handle) NtClose( process_handle );
    if (thread_handle) NtClose( thread_handle );
    if (socketfd[0] != -1) close( socketfd[0] );
    if (unixdir != -1) close( unixdir );
    free( startup_info );
    free( winedebug );
    free( unix_name );
    free( nt_name.Buffer );
    return status;
}


/******************************************************************************
 *              NtTerminateProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtTerminateProcess( HANDLE handle, LONG exit_code )
{
    unsigned int ret;
    BOOL self;

    SERVER_START_REQ( terminate_process )
    {
        req->handle    = wine_server_obj_handle( handle );
        req->exit_code = exit_code;
        ret = wine_server_call( req );
        self = reply->self;
        exit_code = reply->exit_code;
    }
    SERVER_END_REQ;
    if (self)
    {
        if (process_exiting) exit_process( exit_code );
        else if (!handle) process_exiting = TRUE;
        else abort_process( exit_code );
    }
    return ret;
}


#if defined(HAVE_MACH_MACH_H)

void fill_vm_counters( VM_COUNTERS_EX *pvmi, int unix_pid )
{
#if defined(MACH_TASK_BASIC_INFO)
    struct mach_task_basic_info info;
    mach_msg_type_number_t infoCount;

    if (unix_pid != -1) return; /* FIXME: Retrieve information for other processes. */

    infoCount = MACH_TASK_BASIC_INFO_COUNT;
    if(task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &infoCount) == KERN_SUCCESS)
    {
        pvmi->VirtualSize = info.resident_size + info.virtual_size;
        pvmi->PagefileUsage = info.virtual_size;
        pvmi->WorkingSetSize = info.resident_size;
        pvmi->PeakWorkingSetSize = info.resident_size_max;
    }
#endif
}

#elif defined(linux)

void fill_vm_counters( VM_COUNTERS_EX *pvmi, int unix_pid )
{
    FILE *f;
    char line[256], path[26];
    unsigned long value;

    if (unix_pid == -1)
        strcpy( path, "/proc/self/status" );
    else
        snprintf( path, sizeof(path), "/proc/%u/status", unix_pid);
    f = fopen( path, "r" );
    if (!f) return;

    while (fgets(line, sizeof(line), f))
    {
        if (sscanf(line, "VmPeak: %lu", &value))
            pvmi->PeakVirtualSize = (ULONG64)value * 1024;
        else if (sscanf(line, "VmSize: %lu", &value))
            pvmi->VirtualSize = (ULONG64)value * 1024;
        else if (sscanf(line, "VmHWM: %lu", &value))
            pvmi->PeakWorkingSetSize = (ULONG64)value * 1024;
        else if (sscanf(line, "VmRSS: %lu", &value))
            pvmi->WorkingSetSize = (ULONG64)value * 1024;
        else if (sscanf(line, "RssAnon: %lu", &value))
            pvmi->PagefileUsage += (ULONG64)value * 1024;
        else if (sscanf(line, "VmSwap: %lu", &value))
            pvmi->PagefileUsage += (ULONG64)value * 1024;
    }
    pvmi->PeakPagefileUsage = pvmi->PagefileUsage;

    fclose(f);

    if (unix_pid == -1 && is_wow64() && pvmi->VirtualSize > 0x80000000ULL)
    {
        FILE *mf = fopen( "/proc/self/maps", "r" );
        if (mf)
        {
            unsigned long long start, end, guard = 0;
            char perms[8];

            while (fgets( line, sizeof(line), mf ))
            {
                if (sscanf( line, "%llx-%llx %7s", &start, &end, perms ) == 3 &&
                    start >= 0x80000000ULL && end > start && end - start >= 0x40000000ULL &&
                    !strncmp( perms, "---", 3 ))
                    guard += end - start;
            }
            fclose( mf );
            if (guard < pvmi->VirtualSize) pvmi->VirtualSize -= guard;
            if (guard < pvmi->PeakVirtualSize) pvmi->PeakVirtualSize -= guard;
        }
    }
}

#elif defined(HAVE_LIBPROCSTAT)

void fill_vm_counters( VM_COUNTERS_EX *pvmi, int unix_pid )
{
    struct procstat *pstat;
    struct kinfo_proc *kip;
    unsigned int proc_count;

    pstat = procstat_open_sysctl();
    if (pstat)
    {
        kip = procstat_getprocs( pstat, KERN_PROC_PID, unix_pid == -1 ? getpid() : unix_pid, &proc_count );
        if (kip)
        {
            pvmi->VirtualSize = kip->ki_size;
            pvmi->PeakVirtualSize = kip->ki_size;
            pvmi->WorkingSetSize = kip->ki_rssize << PAGE_SHIFT;
            pvmi->PeakWorkingSetSize = kip->ki_rusage.ru_maxrss * 1024;
            procstat_freeprocs( pstat, kip );
        }
        procstat_close( pstat );
    }
}

#else

void fill_vm_counters( VM_COUNTERS_EX *pvmi, int unix_pid )
{
    /* FIXME : real data */
}

#endif

#define UNIMPLEMENTED_INFO_CLASS(c) \
    case c: \
        FIXME( "(process=%p) Unimplemented information class: " #c "\n", handle); \
        ret = STATUS_INVALID_INFO_CLASS; \
        break

/**********************************************************************
 *           NtQueryInformationProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryInformationProcess( HANDLE handle, PROCESSINFOCLASS class, void *info,
                                           ULONG size, ULONG *ret_len )
{
    unsigned int ret = STATUS_SUCCESS;
    ULONG len = 0;
    BOOL write_ret_len = FALSE;

    TRACE( "(%p,0x%08x,%p,0x%08x,%p)\n", handle, class, info, size, ret_len );

    if (size)
    {
        ULONG align = query_process_info_alignment( class );
        if ((ULONG_PTR)info & (align - 1)) return STATUS_DATATYPE_MISALIGNMENT;
        if ((ULONG_PTR)info + size < (ULONG_PTR)info) return STATUS_ACCESS_VIOLATION;
        if (info && class != ProcessDebugObjectHandle && !virtual_check_buffer_for_write( info, size ))
            return STATUS_ACCESS_VIOLATION;
    }
    if (ret_len && !virtual_check_buffer_for_write( ret_len, sizeof(*ret_len) ))
        return STATUS_ACCESS_VIOLATION;

    switch (class)
    {
    UNIMPLEMENTED_INFO_CLASS(ProcessBasePriority);
    UNIMPLEMENTED_INFO_CLASS(ProcessRaisePriority);
    UNIMPLEMENTED_INFO_CLASS(ProcessExceptionPort);
    UNIMPLEMENTED_INFO_CLASS(ProcessAccessToken);
    UNIMPLEMENTED_INFO_CLASS(ProcessLdtInformation);
    UNIMPLEMENTED_INFO_CLASS(ProcessLdtSize);
    UNIMPLEMENTED_INFO_CLASS(ProcessIoPortHandlers);
    UNIMPLEMENTED_INFO_CLASS(ProcessPooledUsageAndLimits);
    UNIMPLEMENTED_INFO_CLASS(ProcessWorkingSetWatch);
    UNIMPLEMENTED_INFO_CLASS(ProcessUserModeIOPL);
    UNIMPLEMENTED_INFO_CLASS(ProcessEnableAlignmentFaultFixup);
    UNIMPLEMENTED_INFO_CLASS(ProcessWx86Information);
    UNIMPLEMENTED_INFO_CLASS(ProcessDeviceMap);
    UNIMPLEMENTED_INFO_CLASS(ProcessForegroundInformation);
    UNIMPLEMENTED_INFO_CLASS(ProcessHandleTracing);

    case ProcessBasicInformation:
        {
            PROCESS_EXTENDED_BASIC_INFORMATION ext;
            PROCESS_BASIC_INFORMATION *pbi = &ext.BasicInfo;
            const ULONG_PTR affinity_mask = get_system_affinity_mask();

            if (size != sizeof(PROCESS_BASIC_INFORMATION) &&
                size != sizeof(PROCESS_EXTENDED_BASIC_INFORMATION))
                return STATUS_INFO_LENGTH_MISMATCH;
            if (!info) return STATUS_ACCESS_VIOLATION;

            memset( &ext, 0, sizeof(ext) );
            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if ((ret = wine_server_call( req )) == STATUS_SUCCESS)
                {
                    pbi->ExitStatus = reply->exit_code;
                    pbi->PebBaseAddress = wine_server_get_ptr( reply->peb );
                    pbi->AffinityMask = reply->affinity & affinity_mask;
                    pbi->BasePriority = reply->base_priority;
                    pbi->UniqueProcessId = reply->pid;
                    pbi->InheritedFromUniqueProcessId = reply->ppid;
                    if (is_old_wow64())
                    {
                        if (!is_machine_64bit( reply->machine ))
                            pbi->PebBaseAddress = (PEB *)((char *)pbi->PebBaseAddress + 0x1000);
                        else
                            pbi->PebBaseAddress = NULL;
                    }
                }
            }
            SERVER_END_REQ;
            if (ret) return ret;

            if (size == sizeof(PROCESS_EXTENDED_BASIC_INFORMATION))
            {
                ext.Size = sizeof(ext);
                SERVER_START_REQ(get_process_extended_info)
                {
                    req->handle = wine_server_obj_handle( handle );
                    if (!wine_server_call( req ))
                    {
                        ext.IsWow64Process    = !!(reply->flags & GET_PROCESS_INFO_FLAG_WOW64);
                        ext.IsProcessDeleting = !!(reply->flags & GET_PROCESS_INFO_FLAG_TERMINATING);
                    }
                }
                SERVER_END_REQ;
                memcpy( info, &ext, sizeof(ext) );
                len = sizeof(ext);
            }
            else
            {
                memcpy( info, pbi, sizeof(*pbi) );
                len = sizeof(*pbi);
            }
            write_ret_len = TRUE;
        }
        break;

    case ProcessIoCounters:
        {
            IO_COUNTERS pii;

            if (size != sizeof(IO_COUNTERS)) return STATUS_INFO_LENGTH_MISMATCH;
            if (!info) return STATUS_ACCESS_VIOLATION;

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
            if (ret) return ret;

            fill_io_counters( &pii );
            memcpy( info, &pii, sizeof(pii) );
            len = sizeof(pii);
            write_ret_len = TRUE;
        }
        break;

    case ProcessVmCounters:
        {
            VM_COUNTERS_EX2 pvmi;

            if (size != sizeof(VM_COUNTERS) &&
                size != sizeof(VM_COUNTERS_EX) &&
                size != sizeof(VM_COUNTERS_EX2))
                return STATUS_INFO_LENGTH_MISMATCH;
            if (!info) return STATUS_ACCESS_VIOLATION;

            memset( &pvmi, 0, sizeof(pvmi) );
            if (handle == GetCurrentProcess()) fill_vm_counters( &pvmi.CountersEx, -1 );
            else
            {
                SERVER_START_REQ(get_process_vm_counters)
                {
                    req->handle = wine_server_obj_handle( handle );
                    if (!(ret = wine_server_call( req )))
                    {
                        pvmi.CountersEx.PeakVirtualSize = reply->peak_virtual_size;
                        pvmi.CountersEx.VirtualSize = reply->virtual_size;
                        pvmi.CountersEx.PeakWorkingSetSize = reply->peak_working_set_size;
                        pvmi.CountersEx.WorkingSetSize = reply->working_set_size;
                        pvmi.CountersEx.PagefileUsage = reply->pagefile_usage;
                        pvmi.CountersEx.PeakPagefileUsage = reply->peak_pagefile_usage;
                    }
                }
                SERVER_END_REQ;
                if (ret) return ret;
            }
            pvmi.CountersEx.PrivateUsage = pvmi.CountersEx.PagefileUsage;
            pvmi.PrivateWorkingSetSize   = pvmi.CountersEx.WorkingSetSize;
            pvmi.SharedCommitUsage       = 0;
            memcpy( info, &pvmi, size );
            len = size;
            write_ret_len = TRUE;
        }
        break;

    case ProcessTimes:
        {
            KERNEL_USER_TIMES pti = {{{0}}};

            if (size != sizeof(KERNEL_USER_TIMES)) return STATUS_INFO_LENGTH_MISMATCH;
            if (!info) return STATUS_ACCESS_VIOLATION;

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if ((ret = wine_server_call( req )) == STATUS_SUCCESS)
                {
                    pti.CreateTime.QuadPart = reply->start_time;
                    pti.ExitTime.QuadPart = reply->end_time;
                }
            }
            SERVER_END_REQ;
            if (ret) return ret;

            {
                long ticks = sysconf(_SC_CLK_TCK);
                struct tms tms;

                /* FIXME: user/kernel times only work for current process */
                if (ticks && times( &tms ) != -1)
                {
                    pti.UserTime.QuadPart = (ULONGLONG)tms.tms_utime * 10000000 / ticks;
                    pti.KernelTime.QuadPart = (ULONGLONG)tms.tms_stime * 10000000 / ticks;
                }
            }
            memcpy( info, &pti, sizeof(pti) );
            len = sizeof(pti);
            write_ret_len = TRUE;
        }
        break;

    case ProcessDebugPort:
        len = sizeof(DWORD_PTR);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        else
        {
            HANDLE debug;

            SERVER_START_REQ(get_process_debug_info)
            {
                req->handle = wine_server_obj_handle( handle );
                ret = wine_server_call( req );
                debug = wine_server_ptr_handle( reply->debug );
            }
            SERVER_END_REQ;
            if (ret == STATUS_SUCCESS)
            {
                *(DWORD_PTR *)info = ~0ul;
                NtClose( debug );
            }
            else if (ret == STATUS_PORT_NOT_SET)
            {
                *(DWORD_PTR *)info = 0;
                ret = STATUS_SUCCESS;
            }
            else return ret;
            write_ret_len = TRUE;
        }
        break;

    case ProcessPriorityBoost:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        else
        {
            ULONG disable_boost = 0;
            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req )))
                    disable_boost = reply->disable_boost;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG *)info = disable_boost;
            write_ret_len = TRUE;
        }
        break;

    case ProcessDebugFlags:
        len = sizeof(DWORD);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        else
        {
            HANDLE debug;
            DWORD flags = 0;

            SERVER_START_REQ(get_process_debug_info)
            {
                req->handle = wine_server_obj_handle( handle );
                ret = wine_server_call( req );
                debug = wine_server_ptr_handle( reply->debug );
                flags = reply->debug_children;
            }
            SERVER_END_REQ;
            if (ret == STATUS_SUCCESS) NtClose( debug );
            else if (ret == STATUS_PORT_NOT_SET) ret = STATUS_SUCCESS;
            else return ret;
            *(DWORD *)info = flags;
            write_ret_len = TRUE;
        }
        break;

    case ProcessDefaultHardErrorMode:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            ULONG mode = 0;
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) mode = reply->error_mode;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG *)info = mode;
            write_ret_len = TRUE;
        }
        break;

    case ProcessDebugObjectHandle:
        len = sizeof(HANDLE);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ(get_process_debug_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
            if (ret == STATUS_SUCCESS || ret == STATUS_PORT_NOT_SET)
            {
                HANDLE debug_handle = wine_server_ptr_handle( reply->debug );
                if (!info || !virtual_check_buffer_for_write( info, sizeof(HANDLE) ))
                {
                    if (debug_handle) NtClose( debug_handle );
                    ret = STATUS_ACCESS_VIOLATION;
                }
                else
                {
                    *(HANDLE *)info = debug_handle;
                    write_ret_len = TRUE;
                }
            }
        }
        SERVER_END_REQ;
        break;

    case ProcessHandleCount:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            ULONG count = 0;
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) count = reply->handle_count;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG *)info = count;
            write_ret_len = TRUE;
        }
        break;

    case ProcessHandleTable:
        FIXME( "ProcessHandleTable (%p,%p,0x%08x,%p) stub\n", handle, info, size, ret_len );
        len = 0;
        write_ret_len = TRUE;
        break;

    case ProcessAffinityMask:
#ifdef _WIN64
        if (size != sizeof(ULONG_PTR) && size != sizeof(GROUP_AFFINITY))
            return STATUS_INFO_LENGTH_MISMATCH;
#else
        if (size != sizeof(ULONG_PTR))
            return STATUS_INFO_LENGTH_MISMATCH;
#endif
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            const ULONG_PTR system_mask = get_system_affinity_mask();
            ULONG_PTR mask = 0;

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req )))
                    mask = reply->affinity & system_mask;
            }
            SERVER_END_REQ;
            if (ret) return ret;
#ifdef _WIN64
            if (size == sizeof(GROUP_AFFINITY))
            {
                GROUP_AFFINITY ga = { 0 };
                ga.Mask = mask;
                ga.Group = 0;
                memcpy( info, &ga, sizeof(ga) );
            }
            else
#endif
                *(ULONG_PTR *)info = mask;
            len = size;
            write_ret_len = TRUE;
        }
        break;

    case ProcessSessionInformation:
        len = sizeof(DWORD);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            DWORD session = 0;
            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) session = reply->session_id;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(DWORD *)info = session;
            write_ret_len = TRUE;
        }
        break;

    case ProcessWow64Information:
        len = sizeof(ULONG_PTR);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        if (handle == GetCurrentProcess())
            *(ULONG_PTR *)info = is_old_wow64() ? (ULONG_PTR)peb : (ULONG_PTR)wow_peb;
        else
        {
            ULONG_PTR val = 0;

            SERVER_START_REQ( get_process_info )
            {
                req->handle = wine_server_obj_handle( handle );
                ret = wine_server_call( req );
                if (!ret && !is_machine_64bit( reply->machine ) && is_machine_64bit( native_machine ))
                    val = reply->peb + 0x1000;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG_PTR *)info = val;
        }
        write_ret_len = TRUE;
        break;

    case ProcessImageFileName:
        /* FIXME: Should return a device path */
    case ProcessImageFileNameWin32:
        SERVER_START_REQ( get_process_image_name )
        {
            const unsigned int min_size = sizeof(UNICODE_STRING) + sizeof(WCHAR);
            UNICODE_STRING *str = info;

            req->handle = wine_server_obj_handle( handle );
            req->win32  = (class == ProcessImageFileNameWin32);
            wine_server_set_reply( req, str ? str + 1 : NULL,
                                   size > min_size ? size - min_size : 0 );
            ret = wine_server_call( req );
            if (ret == STATUS_BUFFER_TOO_SMALL) ret = STATUS_INFO_LENGTH_MISMATCH;
            if (ret == STATUS_SUCCESS || ret == STATUS_INFO_LENGTH_MISMATCH)
            {
                len = min_size + reply->len;
                write_ret_len = TRUE;
            }
            if (ret == STATUS_SUCCESS)
            {
                str->Length = reply->len;
                str->MaximumLength = str->Length + sizeof(WCHAR);
                str->Buffer = (PWSTR)(str + 1);
                str->Buffer[str->Length / sizeof(WCHAR)] = 0;
            }
        }
        SERVER_END_REQ;
        break;

    case ProcessLUIDDeviceMapsEnabled:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        *(ULONG *)info = 0;
        write_ret_len = TRUE;
        break;

    case ProcessBreakOnTermination:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        *(ULONG *)info = 0;
        write_ret_len = TRUE;
        break;

    case ProcessIoPriority:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            ULONG prio = 2;
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) prio = reply->io_priority;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG *)info = prio;
            write_ret_len = TRUE;
        }
        break;

    case ProcessExecuteFlags:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            req->access = PROCESS_QUERY_INFORMATION;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        if (is_win64 && !is_wow64())
            *(ULONG *)info = MEM_EXECUTE_OPTION_DISABLE |
                             MEM_EXECUTE_OPTION_DISABLE_THUNK_EMULATION |
                             MEM_EXECUTE_OPTION_PERMANENT;
        else
            *(ULONG *)info = execute_flags;
        write_ret_len = TRUE;
        break;

    case ProcessPriorityClass:
        len = sizeof(PROCESS_PRIORITY_CLASS);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            PROCESS_PRIORITY_CLASS priority = { 0 };

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if ((ret = wine_server_call( req )) == STATUS_SUCCESS)
                {
                    priority.PriorityClass = reply->priority;
                    priority.Foreground = FALSE;
                }
            }
            SERVER_END_REQ;
            if (ret) return ret;
            memcpy( info, &priority, sizeof(priority) );
            write_ret_len = TRUE;
        }
        break;

    case ProcessCookie:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            ULONG cookie = 0;
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                req->access = (handle == NtCurrentProcess()) ? PROCESS_QUERY_LIMITED_INFORMATION : PROCESS_VM_WRITE;
                if (!(ret = wine_server_call( req ))) cookie = reply->cookie;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG *)info = cookie;
            write_ret_len = TRUE;
        }
        break;

    case ProcessImageInformation:
        len = sizeof(SECTION_IMAGE_INFORMATION);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            struct pe_image_info pe_info;

            SERVER_START_REQ( get_process_info )
            {
                req->handle = wine_server_obj_handle( handle );
                wine_server_set_reply( req, &pe_info, sizeof(pe_info) );
                if ((ret = wine_server_call( req )) == STATUS_SUCCESS)
                    virtual_fill_image_information( &pe_info, info );
            }
            SERVER_END_REQ;
            if (ret) return ret;
            write_ret_len = TRUE;
        }
        break;

    case ProcessCycleTime:
        len = sizeof(PROCESS_CYCLE_TIME_INFORMATION);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            PROCESS_CYCLE_TIME_INFORMATION cycles;
            struct timespec ts;
            ULONG64 val = 0;
            process_id_t target_pid = 0;

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) target_pid = reply->pid;
            }
            SERVER_END_REQ;
            if (ret) return ret;

            if (handle == GetCurrentProcess() || target_pid == pid)
            {
                static ULONG64 last_cycles;
                ULONG64 prev;

#ifdef CLOCK_PROCESS_CPUTIME_ID
                if (!clock_gettime( CLOCK_PROCESS_CPUTIME_ID, &ts ))
                    val = (ULONG64)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
                else
#endif
                if (!clock_gettime( CLOCK_MONOTONIC, &ts ))
                    val = (ULONG64)ts.tv_sec * 1000000000ULL + ts.tv_nsec;

                do
                {
                    prev = __atomic_load_n( &last_cycles, __ATOMIC_RELAXED );
                    if (val <= prev) val = prev + 1;
                } while (!__atomic_compare_exchange_n( &last_cycles, &prev, val, 0,
                                                       __ATOMIC_RELAXED, __ATOMIC_RELAXED ));
            }
            cycles.AccumulatedCycles = val;
            cycles.CurrentCycleCount = 0;

            memcpy( info, &cycles, sizeof(cycles) );
            write_ret_len = TRUE;
        }
        break;

    case ProcessPagePriority:
        len = sizeof(ULONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            ULONG prio = 5;
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) prio = reply->page_priority;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONG *)info = prio;
            write_ret_len = TRUE;
        }
        break;

    case ProcessGroupInformation:
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        len = sizeof(USHORT);
        write_ret_len = TRUE;
        if (size < len)
        {
            ret = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        if (!info) return STATUS_ACCESS_VIOLATION;
        *(USHORT *)info = 0;
        break;

    case ProcessMitigationPolicy:
        len = sizeof(PROCESS_MITIGATION_POLICY_INFORMATION);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        {
            PROCESS_MITIGATION_POLICY_INFORMATION *pol = info;
            ULONG val = 0;

            if ((ULONG)pol->Policy >= MaxProcessMitigationPolicy)
                return STATUS_INVALID_PARAMETER;
            if (pol->Policy == ProcessDEPPolicy)
            {
                if (is_win64 && !is_wow64()) val = 0x3;
                else val = (execute_flags & MEM_EXECUTE_OPTION_DISABLE) ? 0x1 : 0;
            }
            else val = __atomic_load_n( &mitigation_policies[pol->Policy], __ATOMIC_RELAXED );
            pol->ASLRPolicy.Flags = val;
            write_ret_len = TRUE;
        }
        break;

    case ProcessCommandLineInformation:
        {
            process_id_t target_pid = 0;
            UNICODE_STRING cmdline = { 0 };
            ULONG required;

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) target_pid = reply->pid;
            }
            SERVER_END_REQ;
            if (ret) return ret;

            if (handle == GetCurrentProcess() || target_pid == pid)
            {
                if (peb && peb->ProcessParameters)
                    cmdline = peb->ProcessParameters->CommandLine;
            }
            if (!cmdline.Buffer) cmdline.Length = 0;
            cmdline.Length &= ~1;
            if (cmdline.Length > 0xfffc) cmdline.Length = 0xfffc;
            required = sizeof(UNICODE_STRING) + cmdline.Length + sizeof(WCHAR);
            len = required;
            write_ret_len = TRUE;
            if (size < required)
            {
                ret = STATUS_INFO_LENGTH_MISMATCH;
                break;
            }
            if (!info || !virtual_check_buffer_for_write( info, required )) return STATUS_ACCESS_VIOLATION;
            {
                UNICODE_STRING *dst = info;
                dst->Length = cmdline.Length;
                dst->MaximumLength = cmdline.Length + sizeof(WCHAR);
                dst->Buffer = (WCHAR *)(dst + 1);
                if (cmdline.Length)
                    memcpy( dst->Buffer, cmdline.Buffer, cmdline.Length );
                dst->Buffer[cmdline.Length / sizeof(WCHAR)] = 0;
            }
        }
        break;

    case ProcessProtectionInformation:
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        if (size == 0) return STATUS_SUCCESS;
        if (size != sizeof(PS_PROTECTION)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        memset( info, 0, sizeof(PS_PROTECTION) );
        len = sizeof(PS_PROTECTION);
        write_ret_len = TRUE;
        break;

    case ProcessDefaultCpuSetsInformation:
    case ProcessAllowedCpuSetsInformation:
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        len = 0;
        write_ret_len = TRUE;
        break;

    case ProcessInPrivate:
        len = sizeof(BOOLEAN);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        *(BOOLEAN *)info = FALSE;
        write_ret_len = TRUE;
        break;

    case ProcessSubsystemInformation:
        len = sizeof(SUBSYSTEM_INFORMATION_TYPE);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        SERVER_START_REQ(get_process_info)
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (ret) return ret;
        *(SUBSYSTEM_INFORMATION_TYPE *)info = SubsystemInformationTypeWin32;
        write_ret_len = TRUE;
        break;

    case ProcessPowerThrottlingState:
        len = sizeof(PROCESS_POWER_THROTTLING_STATE);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            PROCESS_POWER_THROTTLING_STATE state = { PROCESS_POWER_THROTTLING_CURRENT_VERSION, 0, 0 };
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req )))
                {
                    state.ControlMask = reply->power_throttling_control;
                    state.StateMask   = reply->power_throttling_state;
                }
            }
            SERVER_END_REQ;
            if (ret) return ret;
            memcpy( info, &state, sizeof(state) );
            write_ret_len = TRUE;
        }
        break;

    case ProcessSequenceNumber:
        len = sizeof(ULONGLONG);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        {
            ULONGLONG seq = 0;
            SERVER_START_REQ(get_process_extended_info)
            {
                req->handle = wine_server_obj_handle( handle );
                if (!(ret = wine_server_call( req ))) seq = reply->sequence_number;
            }
            SERVER_END_REQ;
            if (ret) return ret;
            *(ULONGLONG *)info = seq;
            write_ret_len = TRUE;
        }
        break;

    case ProcessLeapSecondInformation:
        len = sizeof(PROCESS_LEAP_SECOND_INFO);
        if (size != len) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        if (handle != NtCurrentProcess()) return STATUS_INVALID_PARAMETER;
        {
            PROCESS_LEAP_SECOND_INFO leap = { __atomic_load_n( &leap_second_flags, __ATOMIC_RELAXED ), 0 };
            memcpy( info, &leap, sizeof(leap) );
            write_ret_len = TRUE;
        }
        break;

    case ProcessQuotaLimits:
        {
            QUOTA_LIMITS qlimits;

            len = sizeof(QUOTA_LIMITS);
            if (size != len) return STATUS_INFO_LENGTH_MISMATCH;

            SERVER_START_REQ(get_process_info)
            {
                req->handle = wine_server_obj_handle( handle );
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
            if (ret) return ret;
            if (!info) return STATUS_ACCESS_VIOLATION;

            /* FIXME: SetProcessWorkingSetSize can also set the quota values.
                        Quota Limits should be stored inside the process. */
            qlimits.PagedPoolLimit = (SIZE_T)-1;
            qlimits.NonPagedPoolLimit = (SIZE_T)-1;
            /* Default minimum working set size is 204800 bytes (50 Pages) */
            qlimits.MinimumWorkingSetSize = 204800;
            /* Default maximum working set size is 1413120 bytes (345 Pages) */
            qlimits.MaximumWorkingSetSize = 1413120;
            qlimits.PagefileLimit = (SIZE_T)-1;
            qlimits.TimeLimit.QuadPart = -1;
            memcpy( info, &qlimits, len );
            write_ret_len = TRUE;
            break;
        }

    default:
        FIXME("(%p,info_class=%d,%p,0x%08x,%p) Unknown information class\n",
              handle, class, info, size, ret_len );
        return STATUS_INVALID_INFO_CLASS;
    }

    if (ret_len && write_ret_len) *ret_len = len;
    return ret;
}

#ifndef _WIN64

/**********************************************************************
 *           NtWow64QueryInformationProcess64  (NTDLL.@)
 */
NTSTATUS WINAPI NtWow64QueryInformationProcess64( HANDLE handle, PROCESSINFOCLASS class, void *info,
                                                  ULONG size, ULONG *ret_len )
{
    NTSTATUS ret;
    ULONG len = 0;

    TRACE( "(%p,0x%08x,%p,0x%08x,%p)\n", handle, class, info, size, ret_len );

    switch (class)
    {
    case ProcessBasicInformation:
        {
            PROCESS_BASIC_INFORMATION64 pbi;
            const ULONG_PTR affinity_mask = get_system_affinity_mask();

            if (size >= sizeof(PROCESS_BASIC_INFORMATION64))
            {
                if (!info) ret = STATUS_ACCESS_VIOLATION;
                else
                {
                    SERVER_START_REQ(get_process_info)
                    {
                        req->handle = wine_server_obj_handle( handle );
                        if ((ret = wine_server_call( req )) == STATUS_SUCCESS)
                        {
                            pbi.ExitStatus = reply->exit_code;
                            pbi.PebBaseAddress = (ULONG)wine_server_get_ptr( reply->peb );
                            pbi.AffinityMask = reply->affinity & affinity_mask;
                            pbi.BasePriority = reply->base_priority;
                            pbi.UniqueProcessId = reply->pid;
                            pbi.InheritedFromUniqueProcessId = reply->ppid;
                        }
                    }
                    SERVER_END_REQ;

                    memcpy( info, &pbi, sizeof(PROCESS_BASIC_INFORMATION64) );
                    len = sizeof(PROCESS_BASIC_INFORMATION64);
                }
                if (size > sizeof(PROCESS_BASIC_INFORMATION64)) ret = STATUS_INFO_LENGTH_MISMATCH;
            }
            else
            {
                len = sizeof(PROCESS_BASIC_INFORMATION64);
                ret = STATUS_INFO_LENGTH_MISMATCH;
            }
        }
        break;

    default:
        return STATUS_NOT_IMPLEMENTED;
    }

    if (ret_len) *ret_len = len;
    return ret;
}

#endif

/**********************************************************************
 *           NtSetInformationProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationProcess( HANDLE handle, PROCESSINFOCLASS class, void *info, ULONG size )
{
    unsigned int ret = STATUS_SUCCESS;

    if (size)
    {
        ULONG align = set_process_info_alignment( class );
        if ((ULONG_PTR)info & (align - 1)) return STATUS_DATATYPE_MISALIGNMENT;
        if (!info || (ULONG_PTR)info + size < (ULONG_PTR)info) return STATUS_ACCESS_VIOLATION;
        if (class == ProcessThreadStackAllocation || class == ProcessWineMakeProcessSystem)
        {
            if (!virtual_check_buffer_for_write( info, size )) return STATUS_ACCESS_VIOLATION;
        }
        else if (!virtual_check_buffer_for_read( info, size ))
        {
            return STATUS_ACCESS_VIOLATION;
        }
    }

    switch (class)
    {
    case ProcessAccessToken:
    {
        const PROCESS_ACCESS_TOKEN *token = info;
        int is_primary = 1;
        unsigned int qret;

        if (size != sizeof(PROCESS_ACCESS_TOKEN)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!token) return STATUS_ACCESS_VIOLATION;

        SERVER_START_REQ( get_token_info )
        {
            req->handle = wine_server_obj_handle( token->Token );
            qret = wine_server_call( req );
            if (!qret) is_primary = reply->primary;
        }
        SERVER_END_REQ;
        if (!qret && !is_primary)
        {
            /* Verify process handle access first */
            SERVER_START_REQ( set_process_info )
            {
                req->handle = wine_server_obj_handle( handle );
                req->mask = 0;
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
            if (ret) return ret;
            return STATUS_BAD_IMPERSONATION_LEVEL;
        }

        SERVER_START_REQ( set_process_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->token = wine_server_obj_handle( token->Token );
            req->mask = SET_PROCESS_INFO_TOKEN;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;
    }

    case ProcessDefaultHardErrorMode:
        if (size != sizeof(UINT)) return STATUS_INFO_LENGTH_MISMATCH;
        if (!info) return STATUS_ACCESS_VIOLATION;
        SERVER_START_REQ( set_process_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->error_mode = *(const UINT *)info;
            req->mask = SET_PROCESS_INFO_ERROR_MODE;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        if (!ret && handle == NtCurrentProcess()) process_error_mode = *(const UINT *)info;
        break;

    case ProcessAffinityMask:
    {
        const ULONG_PTR system_mask = get_system_affinity_mask();
        ULONG_PTR mask;

#ifdef _WIN64
        if (size == sizeof(GROUP_AFFINITY))
        {
            const GROUP_AFFINITY *ga = info;
            if (ga->Group || ga->Reserved[0] || ga->Reserved[1] || ga->Reserved[2])
                return STATUS_INVALID_PARAMETER;
            mask = ga->Mask;
        }
        else
#endif
        if (size == sizeof(DWORD_PTR))
        {
            mask = *(const DWORD_PTR *)info;
        }
        else return STATUS_INFO_LENGTH_MISMATCH;

        if (!mask || (mask & ~system_mask))
            return STATUS_INVALID_PARAMETER;
        SERVER_START_REQ( set_process_info )
        {
            req->handle   = wine_server_obj_handle( handle );
            req->affinity = mask;
            req->mask     = SET_PROCESS_INFO_AFFINITY;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;
    }
    case ProcessPriorityClass:
        if (size != sizeof(PROCESS_PRIORITY_CLASS)) return STATUS_INFO_LENGTH_MISMATCH;
        else
        {
            const PROCESS_PRIORITY_CLASS *ppc = info;

            SERVER_START_REQ( set_process_info )
            {
                req->handle   = wine_server_obj_handle( handle );
                /* FIXME Foreground isn't used */
                req->priority = ppc->PriorityClass;
                req->mask     = SET_PROCESS_INFO_PRIORITY;
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
        }
        break;

    case ProcessBasePriority:
        if (size != sizeof(KPRIORITY)) return STATUS_INFO_LENGTH_MISMATCH;
        else
        {
            const KPRIORITY *base_priority = info;

            SERVER_START_REQ( set_process_info )
            {
                req->handle        = wine_server_obj_handle( handle );
                req->base_priority = *base_priority;
                req->mask          = SET_PROCESS_INFO_BASE_PRIORITY;
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
        }
        break;

    case ProcessPriorityBoost:
        if (size != sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        else
        {
            const ULONG *disable_boost = info;

            SERVER_START_REQ( set_process_info )
            {
                req->handle        = wine_server_obj_handle( handle );
                req->disable_boost = *disable_boost;
                req->mask          = SET_PROCESS_INFO_DISABLE_BOOST;
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
        }
        break;

    case ProcessDebugFlags:
        if (size != sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        if (*(const ULONG *)info & ~1u) return STATUS_INVALID_PARAMETER;
        SERVER_START_REQ( set_process_info )
        {
            req->handle      = wine_server_obj_handle( handle );
            req->debug_flags = *(const ULONG *)info;
            req->mask        = SET_PROCESS_INFO_DEBUG_FLAGS;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;

    case ProcessExecuteFlags:
        if (size != sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        if (is_win64 && !is_wow64()) return STATUS_INVALID_PARAMETER;
        if (handle != NtCurrentProcess())
        {
            SERVER_START_REQ( set_process_info )
            {
                req->handle = wine_server_obj_handle( handle );
                req->mask   = 0;
                ret = wine_server_call( req );
            }
            SERVER_END_REQ;
            if (ret) return ret;
        }
        if (execute_flags & MEM_EXECUTE_OPTION_PERMANENT) return STATUS_ACCESS_DENIED;
        else
        {
            BOOL enable;
            switch (*(const ULONG *)info & (MEM_EXECUTE_OPTION_ENABLE|MEM_EXECUTE_OPTION_DISABLE))
            {
            case MEM_EXECUTE_OPTION_ENABLE:
                enable = TRUE;
                break;
            case MEM_EXECUTE_OPTION_DISABLE:
                enable = FALSE;
                break;
            default:
                return STATUS_INVALID_PARAMETER;
            }
            execute_flags = *(const ULONG *)info;
            virtual_set_force_exec( enable );
        }
        break;

    case ProcessIoPriority:
        if (size != sizeof(ULONG)) return STATUS_INFO_LENGTH_MISMATCH;
        if (*(const ULONG *)info > 4) return STATUS_INVALID_PARAMETER;
        SERVER_START_REQ( set_process_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->mask   = 0;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;

    case ProcessPagePriority:
        if (size != sizeof(MEMORY_PRIORITY_INFORMATION)) return STATUS_INFO_LENGTH_MISMATCH;
        if (*(const ULONG *)info > 5) return STATUS_INVALID_PARAMETER;
        SERVER_START_REQ( set_process_info )
        {
            req->handle = wine_server_obj_handle( handle );
            req->mask   = 0;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;

    case ProcessMitigationPolicy:
    {
        const PROCESS_MITIGATION_POLICY_INFORMATION *pol = info;
        if (size != sizeof(*pol)) return STATUS_INFO_LENGTH_MISMATCH;
        if (handle != NtCurrentProcess()) return STATUS_INVALID_PARAMETER;
        if ((ULONG)pol->Policy >= MaxProcessMitigationPolicy) return STATUS_INVALID_PARAMETER;
        __atomic_store_n( &mitigation_policies[pol->Policy], pol->ASLRPolicy.Flags, __ATOMIC_RELAXED );
        break;
    }

    case ProcessInstrumentationCallback:
    {
        PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION *instr = info;
        void *callback;

        if (size < sizeof(callback)) return STATUS_INFO_LENGTH_MISMATCH;
        if (size >= sizeof(PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION)) callback = instr->Callback;
        else                                                              callback = *(void **)info;
        ret = STATUS_SUCCESS;
        if (handle != GetCurrentProcess())
        {
            FIXME( "Setting ProcessInstrumentationCallback is not yet supported for other process.\n" );
            break;
        }
        set_process_instrumentation_callback( callback );
        break;
    }

    case ProcessThreadStackAllocation:
    {
        void *addr = NULL;
        SIZE_T reserve;
        PROCESS_STACK_ALLOCATION_INFORMATION *stack = info;
        if (size == sizeof(PROCESS_STACK_ALLOCATION_INFORMATION_EX))
            stack = &((PROCESS_STACK_ALLOCATION_INFORMATION_EX *)info)->AllocInfo;
        else if (size != sizeof(*stack)) return STATUS_INFO_LENGTH_MISMATCH;

        reserve = stack->ReserveSize;
        ret = NtAllocateVirtualMemory( GetCurrentProcess(), &addr, stack->ZeroBits, &reserve,
                                       MEM_RESERVE, PAGE_READWRITE );
        if (!ret)
        {
#ifdef VALGRIND_STACK_REGISTER
            VALGRIND_STACK_REGISTER( addr, (char *)addr + reserve );
#endif
            stack->StackBase = addr;
        }
        break;
    }

    case ProcessManageWritesToExecutableMemory:
    {
#ifdef __aarch64__
        const MANAGE_WRITES_TO_EXECUTABLE_MEMORY *mem = info;

        if (size != sizeof(*mem)) return STATUS_INFO_LENGTH_MISMATCH;
        if (handle != GetCurrentProcess()) return STATUS_NOT_SUPPORTED;
        if (mem->Version != 2) return STATUS_REVISION_MISMATCH;
        if (mem->ThreadAllowWrites) return STATUS_INVALID_PARAMETER;
        virtual_enable_write_exceptions( mem->ProcessEnableWriteExceptions );
        break;
#else
        return STATUS_NOT_SUPPORTED;
#endif
    }

    case ProcessWineMakeProcessSystem:
        if (size != sizeof(HANDLE *)) return STATUS_INFO_LENGTH_MISMATCH;
        SERVER_START_REQ( make_process_system )
        {
            req->handle = wine_server_obj_handle( handle );
            if (!(ret = wine_server_call( req )))
                *(HANDLE *)info = wine_server_ptr_handle( reply->event );
        }
        SERVER_END_REQ;
        return ret;

    case ProcessWineGrantAdminToken:
        SERVER_START_REQ( grant_process_admin_token )
        {
            req->handle = wine_server_obj_handle( handle );
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;

    case ProcessPowerThrottlingState:
    {
        const PROCESS_POWER_THROTTLING_STATE *state = info;
        if (size != sizeof(*state)) return STATUS_INFO_LENGTH_MISMATCH;
        if (state->Version != PROCESS_POWER_THROTTLING_CURRENT_VERSION) return STATUS_INVALID_PARAMETER;
        if ((state->ControlMask & ~0x7u) || (state->StateMask & ~state->ControlMask))
            return STATUS_INVALID_PARAMETER;
        SERVER_START_REQ( set_process_info )
        {
            req->handle                   = wine_server_obj_handle( handle );
            req->power_throttling_control = state->ControlMask;
            req->power_throttling_state   = state->StateMask;
            req->mask                     = SET_PROCESS_INFO_POWER_THROTTLING;
            ret = wine_server_call( req );
        }
        SERVER_END_REQ;
        break;
    }

    case ProcessLeapSecondInformation:
    {
        const PROCESS_LEAP_SECOND_INFO *leap = info;
        if (size != sizeof(*leap)) return STATUS_INFO_LENGTH_MISMATCH;
        if (handle != NtCurrentProcess()) return STATUS_INVALID_PARAMETER;
        if ((leap->Flags & ~PROCESS_LEAP_SECOND_INFO_VALID_FLAGS) || leap->Reserved)
            return STATUS_INVALID_PARAMETER;
        __atomic_store_n( &leap_second_flags, leap->Flags, __ATOMIC_RELAXED );
        break;
    }

    default:
        FIXME( "(%p,0x%08x,%p,0x%08x) stub\n", handle, class, info, size );
        ret = STATUS_INVALID_INFO_CLASS;
        break;
    }
    return ret;
}


/**********************************************************************
 *           NtCreateProcessEx  (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateProcessEx( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                   HANDLE parent, ULONG flags, HANDLE section, HANDLE debug,
                                   HANDLE token, ULONG reserved )
{
    if (!handle) return STATUS_ACCESS_VIOLATION;
    if (reserved) return STATUS_INVALID_PARAMETER;
    FIXME( "(%p, %#x, %p, %p, %#x, %p, %p, %p, %#x) stub\n",
           handle, access, attr, parent, flags, section, debug, token, reserved );
    return STATUS_NOT_IMPLEMENTED;
}


/**********************************************************************
 *           NtOpenProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenProcess( HANDLE *handle, ACCESS_MASK access,
                               const OBJECT_ATTRIBUTES *attr, const CLIENT_ID *id )
{
    unsigned int status;
    ULONG attributes = 0;
    const UNICODE_STRING *obj_name = NULL;
    HANDLE id_pid, id_tid;

    if (!handle) return STATUS_ACCESS_VIOLATION;
    *(volatile HANDLE *)handle = *handle;

    if (attr)
    {
        if ((ULONG_PTR)attr & 3) return STATUS_DATATYPE_MISALIGNMENT;
        attributes = attr->Attributes;
        obj_name = attr->ObjectName;
    }
    if ((obj_name && id) || (!obj_name && !id)) return STATUS_INVALID_PARAMETER_MIX;
    if (obj_name) return STATUS_OBJECT_NAME_NOT_FOUND;

    if (!virtual_check_buffer_for_read( id, sizeof(*id) )) return STATUS_ACCESS_VIOLATION;
    id_pid = id->UniqueProcess;
    id_tid = id->UniqueThread;

    *handle = 0;

    if ((ULONG_PTR)id_pid != (ULONG_PTR)HandleToULong( id_pid ) ||
        (ULONG_PTR)id_tid != (ULONG_PTR)HandleToULong( id_tid ))
        return STATUS_INVALID_CID;

    SERVER_START_REQ( open_process )
    {
        req->pid        = HandleToULong( id_pid );
        req->tid        = HandleToULong( id_tid );
        req->access     = access;
        req->attributes = attributes;
        status = wine_server_call( req );
        if (!status) *handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;
    return status;
}


/**********************************************************************
 *           NtSuspendProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtSuspendProcess( HANDLE handle )
{
    unsigned int ret;

    SERVER_START_REQ( suspend_process )
    {
        req->handle = wine_server_obj_handle( handle );
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/**********************************************************************
 *           NtResumeProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtResumeProcess( HANDLE handle )
{
    unsigned int ret;

    SERVER_START_REQ( resume_process )
    {
        req->handle = wine_server_obj_handle( handle );
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/**********************************************************************
 *           NtGetNextProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtGetNextProcess( HANDLE process, ACCESS_MASK access, ULONG attributes,
                                  ULONG flags, HANDLE *handle )
{
    HANDLE ret_handle = 0;
    unsigned int ret;

    TRACE( "process %p, access %#x, attributes %#x, flags %#x, handle %p.\n",
           process, access, attributes, flags, handle );

    if (!handle) return STATUS_ACCESS_VIOLATION;
    *(volatile HANDLE *)handle = *handle;
    if (attributes & (~OBJ_VALID_ATTRIBUTES | OBJ_KERNEL_HANDLE)) return STATUS_INVALID_PARAMETER;

    SERVER_START_REQ( get_next_process )
    {
        req->last = wine_server_obj_handle( process );
        req->access = access;
        req->attributes = attributes;
        req->flags = flags;
        if (!(ret = wine_server_call( req ))) ret_handle = wine_server_ptr_handle( reply->handle );
    }
    SERVER_END_REQ;

    *handle = ret_handle;
    return ret;
}


/**********************************************************************
 *           NtDebugActiveProcess  (NTDLL.@)
 */
NTSTATUS WINAPI NtDebugActiveProcess( HANDLE process, HANDLE debug )
{
    unsigned int ret;

    SERVER_START_REQ( debug_process )
    {
        req->handle = wine_server_obj_handle( process );
        req->debug  = wine_server_obj_handle( debug );
        req->attach = 1;
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/**********************************************************************
 *           NtRemoveProcessDebug  (NTDLL.@)
 */
NTSTATUS WINAPI NtRemoveProcessDebug( HANDLE process, HANDLE debug )
{
    unsigned int ret;

    SERVER_START_REQ( debug_process )
    {
        req->handle = wine_server_obj_handle( process );
        req->debug  = wine_server_obj_handle( debug );
        req->attach = 0;
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/**********************************************************************
 *           NtDebugContinue  (NTDLL.@)
 */
NTSTATUS WINAPI NtDebugContinue( HANDLE handle, CLIENT_ID *client, NTSTATUS status )
{
    unsigned int ret;

    SERVER_START_REQ( continue_debug_event )
    {
        req->debug  = wine_server_obj_handle( handle );
        req->pid    = HandleToULong( client->UniqueProcess );
        req->tid    = HandleToULong( client->UniqueThread );
        req->status = status;
        ret = wine_server_call( req );
    }
    SERVER_END_REQ;
    return ret;
}


/***********************************************************************
 *           NtCreateProcess (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateProcess( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                 HANDLE parent_process, BOOLEAN inherit_table, HANDLE section,
                                 HANDLE debug_port, HANDLE exception_port )
{
    TRACE( "(%p, %#x, %p, %p, %u, %p, %p, %p)\n", handle, (unsigned int)access, attr, parent_process,
           inherit_table, section, debug_port, exception_port );
    return NtCreateProcessEx( handle, access, attr, parent_process,
                              inherit_table ? 0x00000004 /* PROCESS_CREATE_FLAGS_INHERIT_HANDLES */ : 0,
                              section, debug_port, exception_port, 0 );
}


/***********************************************************************
 *           NtAcquireProcessActivityReference (NTDLL.@)
 */
NTSTATUS WINAPI NtAcquireProcessActivityReference( HANDLE *activity_handle, HANDLE process_handle, ULONG type )
{
    FIXME( "(%p, %p, %u) stub\n", activity_handle, process_handle, (unsigned int)type );
    if (!activity_handle) return STATUS_ACCESS_VIOLATION;
    *activity_handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtCreateProcessStateChange (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateProcessStateChange( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                            HANDLE process_handle, ULONG reserved )
{
    FIXME( "(%p, %#x, %p, %p, %#x) stub\n", handle, (unsigned int)access, attr, process_handle, (unsigned int)reserved );
    if (!handle) return STATUS_ACCESS_VIOLATION;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtChangeProcessState (NTDLL.@)
 */
NTSTATUS WINAPI NtChangeProcessState( HANDLE state_change, HANDLE process_handle, ULONG change_type,
                                      PVOID extended_info, SIZE_T extended_info_len, ULONG reserved )
{
    FIXME( "(%p, %p, %u, %p, %zu, %#x) stub\n", state_change, process_handle, (unsigned int)change_type,
           extended_info, extended_info_len, (unsigned int)reserved );
    return state_change ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtCreatePartition (NTDLL.@)
 */
NTSTATUS WINAPI NtCreatePartition( HANDLE parent_partition, HANDLE *partition_handle,
                                   ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    FIXME( "(%p, %p, %#x, %p) stub\n", parent_partition, partition_handle, (unsigned int)access, attr );
    if (!partition_handle) return STATUS_ACCESS_VIOLATION;
    *partition_handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtOpenPartition (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenPartition( HANDLE *partition_handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    FIXME( "(%p, %#x, %p) stub\n", partition_handle, (unsigned int)access, attr );
    if (!partition_handle) return STATUS_ACCESS_VIOLATION;
    *partition_handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtManagePartition (NTDLL.@)
 */
NTSTATUS WINAPI NtManagePartition( HANDLE target_handle, HANDLE source_handle, ULONG info_class,
                                   PVOID info, ULONG info_len )
{
    FIXME( "(%p, %p, %u, %p, %u) stub\n", target_handle, source_handle, (unsigned int)info_class,
           info, (unsigned int)info_len );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtReplacePartitionUnit (NTDLL.@)
 */
NTSTATUS WINAPI NtReplacePartitionUnit( UNICODE_STRING *target_path, UNICODE_STRING *spare_path, ULONG flags )
{
    FIXME( "(%s, %s, %#x) stub\n", debugstr_us(target_path), debugstr_us(spare_path), (unsigned int)flags );
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtCreateCpuPartition (NTDLL.@)
 */
NTSTATUS WINAPI NtCreateCpuPartition( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr,
                                      ULONG flags, ULONG reserved )
{
    FIXME( "(%p, %#x, %p, %#x, %#x) stub\n", handle, (unsigned int)access, attr, (unsigned int)flags, (unsigned int)reserved );
    if (!handle) return STATUS_ACCESS_VIOLATION;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtOpenCpuPartition (NTDLL.@)
 */
NTSTATUS WINAPI NtOpenCpuPartition( HANDLE *handle, ACCESS_MASK access, OBJECT_ATTRIBUTES *attr )
{
    FIXME( "(%p, %#x, %p) stub\n", handle, (unsigned int)access, attr );
    if (!handle) return STATUS_ACCESS_VIOLATION;
    *handle = NULL;
    return STATUS_NOT_IMPLEMENTED;
}


/***********************************************************************
 *           NtQueryInformationCpuPartition (NTDLL.@)
 */
NTSTATUS WINAPI NtQueryInformationCpuPartition( HANDLE handle, ULONG info_class, PVOID info,
                                                ULONG length, ULONG *ret_len )
{
    FIXME( "(%p, %u, %p, %u, %p) stub\n", handle, (unsigned int)info_class, info, (unsigned int)length, ret_len );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}


/***********************************************************************
 *           NtSetInformationCpuPartition (NTDLL.@)
 */
NTSTATUS WINAPI NtSetInformationCpuPartition( HANDLE handle, ULONG info_class, PVOID info, ULONG length,
                                              PVOID reserved1, ULONG reserved2, ULONG reserved3 )
{
    FIXME( "(%p, %u, %p, %u, %p, %u, %u) stub\n", handle, (unsigned int)info_class, info, (unsigned int)length,
           reserved1, (unsigned int)reserved2, (unsigned int)reserved3 );
    return handle ? STATUS_NOT_IMPLEMENTED : STATUS_INVALID_HANDLE;
}
