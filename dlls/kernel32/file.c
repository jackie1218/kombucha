/*
 * File handling functions
 *
 * Copyright 1993 John Burton
 * Copyright 1996, 2004 Alexandre Julliard
 * Copyright 2008 Jeff Zaroyko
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
#include <stdio.h>
#include <errno.h>

#include "winerror.h"
#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "winioctl.h"
#include "wincon.h"
#include "ddk/ntddk.h"
#include "kernel_private.h"
#include "fileapi.h"
#include "shlwapi.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(file);

#define TICKSPERSEC        10000000
#define TICKSPERMSEC       10000

/***********************************************************************
 *              create_file_OF
 *
 * Wrapper for CreateFile that takes OF_* mode flags.
 */
static HANDLE create_file_OF( LPCSTR path, INT mode )
{
    DWORD access, sharing, creation;

    if (mode & OF_CREATE)
    {
        creation = CREATE_ALWAYS;
        access = GENERIC_READ | GENERIC_WRITE;
    }
    else
    {
        creation = OPEN_EXISTING;
        switch(mode & 0x03)
        {
        case OF_READ:      access = GENERIC_READ; break;
        case OF_WRITE:     access = GENERIC_WRITE; break;
        case OF_READWRITE: access = GENERIC_READ | GENERIC_WRITE; break;
        default:           access = 0; break;
        }
    }

    switch(mode & 0x70)
    {
    case OF_SHARE_EXCLUSIVE:  sharing = 0; break;
    case OF_SHARE_DENY_WRITE: sharing = FILE_SHARE_READ; break;
    case OF_SHARE_DENY_READ:  sharing = FILE_SHARE_WRITE; break;
    case OF_SHARE_DENY_NONE:
    case OF_SHARE_COMPAT:
    default:                  sharing = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
    }
    return CreateFileA( path, access, sharing, NULL, creation, FILE_ATTRIBUTE_NORMAL, 0 );
}


/***********************************************************************
 *           FILE_name_AtoW
 *
 * Convert a file name to Unicode, taking into account the OEM/Ansi API mode.
 *
 * If alloc is FALSE uses the TEB static buffer, so it can only be used when
 * there is no possibility for the function to do that twice, taking into
 * account any called function.
 */
WCHAR *FILE_name_AtoW( LPCSTR name, BOOL alloc )
{
    ANSI_STRING str;
    UNICODE_STRING strW, *pstrW;
    NTSTATUS status;

    RtlInitAnsiString( &str, name );
    pstrW = alloc ? &strW : &NtCurrentTeb()->StaticUnicodeString;
    if (!AreFileApisANSI())
        status = RtlOemStringToUnicodeString( pstrW, &str, alloc );
    else
        status = RtlAnsiStringToUnicodeString( pstrW, &str, alloc );
    if (status == STATUS_SUCCESS) return pstrW->Buffer;

    if (status == STATUS_BUFFER_OVERFLOW)
        SetLastError( ERROR_FILENAME_EXCED_RANGE );
    else
        SetLastError( RtlNtStatusToDosError(status) );
    return NULL;
}


/***********************************************************************
 *           FILE_name_WtoA
 *
 * Convert a file name back to OEM/Ansi. Returns number of bytes copied.
 */
DWORD FILE_name_WtoA( LPCWSTR src, INT srclen, LPSTR dest, INT destlen )
{
    DWORD ret;

    if (srclen < 0) srclen = lstrlenW( src ) + 1;
    if (!destlen)
    {
        if (!AreFileApisANSI())
        {
            UNICODE_STRING strW;
            strW.Buffer = (WCHAR *)src;
            strW.Length = srclen * sizeof(WCHAR);
            ret = RtlUnicodeStringToOemSize( &strW ) - 1;
        }
        else
            RtlUnicodeToMultiByteSize( &ret, src, srclen * sizeof(WCHAR) );
    }
    else
    {
        if (!AreFileApisANSI())
            RtlUnicodeToOemN( dest, destlen, &ret, src, srclen * sizeof(WCHAR) );
        else
            RtlUnicodeToMultiByteN( dest, destlen, &ret, src, srclen * sizeof(WCHAR) );
    }
    return ret;
}


/***********************************************************************
 *           _hread   (KERNEL32.@)
 */
LONG WINAPI _hread( HFILE hFile, LPVOID buffer, LONG count)
{
    return _lread( hFile, buffer, count );
}


/***********************************************************************
 *           _hwrite   (KERNEL32.@)
 *
 *	experimentation yields that _lwrite:
 *		o truncates the file at the current position with
 *		  a 0 len write
 *		o returns 0 on a 0 length write
 *		o works with console handles
 *
 */
LONG WINAPI _hwrite( HFILE handle, LPCSTR buffer, LONG count )
{
    DWORD result;

    TRACE("%d %p %ld\n", handle, buffer, count );

    if (!count)
    {
        /* Expand or truncate at current position */
        if (!SetEndOfFile( LongToHandle(handle) )) return HFILE_ERROR;
        return 0;
    }
    if (!WriteFile( LongToHandle(handle), buffer, count, &result, NULL ))
        return HFILE_ERROR;
    return result;
}


/***********************************************************************
 *           _lclose   (KERNEL32.@)
 */
HFILE WINAPI _lclose( HFILE hFile )
{
    TRACE("handle %d\n", hFile );
    return CloseHandle( LongToHandle(hFile) ) ? 0 : HFILE_ERROR;
}


/***********************************************************************
 *           _lcreat   (KERNEL32.@)
 */
HFILE WINAPI _lcreat( LPCSTR path, INT attr )
{
    HANDLE hfile;

    /* Mask off all flags not explicitly allowed by the doc */
    attr &= FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
    TRACE("%s %02x\n", path, attr );
    hfile = CreateFileA( path, GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                               CREATE_ALWAYS, attr, 0 );
    return HandleToLong(hfile);
}


/***********************************************************************
 *           _lopen   (KERNEL32.@)
 */
HFILE WINAPI _lopen( LPCSTR path, INT mode )
{
    HANDLE hfile;

    TRACE("(%s,%04x)\n", debugstr_a(path), mode );
    hfile = create_file_OF( path, mode & ~OF_CREATE );
    return HandleToLong(hfile);
}

/***********************************************************************
 *           _lread   (KERNEL32.@)
 */
UINT WINAPI _lread( HFILE handle, LPVOID buffer, UINT count )
{
    DWORD result;
    if (!ReadFile( LongToHandle(handle), buffer, count, &result, NULL ))
        return HFILE_ERROR;
    return result;
}


/***********************************************************************
 *           _llseek   (KERNEL32.@)
 */
LONG WINAPI _llseek( HFILE hFile, LONG lOffset, INT nOrigin )
{
    return SetFilePointer( LongToHandle(hFile), lOffset, NULL, nOrigin );
}


/***********************************************************************
 *           _lwrite   (KERNEL32.@)
 */
UINT WINAPI _lwrite( HFILE hFile, LPCSTR buffer, UINT count )
{
    return (UINT)_hwrite( hFile, buffer, (LONG)count );
}


/**************************************************************************
 *           SetFileCompletionNotificationModes   (KERNEL32.@)
 */
BOOL WINAPI SetFileCompletionNotificationModes( HANDLE file, UCHAR flags )
{
    FILE_IO_COMPLETION_NOTIFICATION_INFORMATION info;
    IO_STATUS_BLOCK io;

    info.Flags = flags;
    return set_ntstatus( NtSetInformationFile( file, &io, &info, sizeof(info),
                                               FileIoCompletionNotificationInformation ));
}


/*************************************************************************
 *           SetHandleCount   (KERNEL32.@)
 */
UINT WINAPI SetHandleCount( UINT count )
{
    return count;
}


/***********************************************************************
 *           DosDateTimeToFileTime   (KERNEL32.@)
 */
BOOL WINAPI DosDateTimeToFileTime( WORD fatdate, WORD fattime, FILETIME *ft )
{
    TIME_FIELDS fields;
    LARGE_INTEGER time;

    fields.Year         = (fatdate >> 9) + 1980;
    fields.Month        = ((fatdate >> 5) & 0x0f);
    fields.Day          = (fatdate & 0x1f);
    fields.Hour         = (fattime >> 11);
    fields.Minute       = (fattime >> 5) & 0x3f;
    fields.Second       = (fattime & 0x1f) * 2;
    fields.Milliseconds = 0;
    if (!RtlTimeFieldsToTime( &fields, &time )) return FALSE;
    ft->dwLowDateTime  = time.u.LowPart;
    ft->dwHighDateTime = time.u.HighPart;
    return TRUE;
}


/***********************************************************************
 *           FileTimeToDosDateTime   (KERNEL32.@)
 */
BOOL WINAPI FileTimeToDosDateTime( const FILETIME *ft, WORD *fatdate, WORD *fattime )
{
    TIME_FIELDS fields;
    LARGE_INTEGER time;

    if (!fatdate || !fattime)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    time.u.LowPart  = ft->dwLowDateTime;
    time.u.HighPart = ft->dwHighDateTime;

    /* For non-zero msec round to next second. */
    if ((time.QuadPart % TICKSPERSEC) / TICKSPERMSEC)
        time.QuadPart += TICKSPERSEC;

    /* For odd number of seconds round to next even. */
    if ((time.QuadPart / TICKSPERSEC) % 2)
        time.QuadPart += TICKSPERSEC;

    RtlTimeToTimeFields( &time, &fields );
    if (fields.Year < 1980)
    {
        SetLastError( ERROR_INVALID_PARAMETER );
        return FALSE;
    }
    *fattime = (fields.Hour << 11) + (fields.Minute << 5) + (fields.Second / 2);
    *fatdate = ((fields.Year - 1980) << 9) + (fields.Month << 5) + fields.Day;
    return TRUE;
}


/**************************************************************************
 *                      Operations on file names                          *
 **************************************************************************/


/**************************************************************************
 *           ReplaceFileA (KERNEL32.@)
 */
BOOL WINAPI ReplaceFileA(LPCSTR lpReplacedFileName,LPCSTR lpReplacementFileName,
                         LPCSTR lpBackupFileName, DWORD dwReplaceFlags,
                         LPVOID lpExclude, LPVOID lpReserved)
{
    WCHAR *replacedW, *replacementW, *backupW = NULL;
    BOOL ret;

    /* This function only makes sense when the first two parameters are defined */
    if (!lpReplacedFileName || !(replacedW = FILE_name_AtoW( lpReplacedFileName, TRUE )))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!lpReplacementFileName || !(replacementW = FILE_name_AtoW( lpReplacementFileName, TRUE )))
    {
        HeapFree( GetProcessHeap(), 0, replacedW );
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    /* The backup parameter, however, is optional */
    if (lpBackupFileName)
    {
        if (!(backupW = FILE_name_AtoW( lpBackupFileName, TRUE )))
        {
            HeapFree( GetProcessHeap(), 0, replacedW );
            HeapFree( GetProcessHeap(), 0, replacementW );
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
    }
    ret = ReplaceFileW( replacedW, replacementW, backupW, dwReplaceFlags, lpExclude, lpReserved );
    HeapFree( GetProcessHeap(), 0, replacedW );
    HeapFree( GetProcessHeap(), 0, replacementW );
    HeapFree( GetProcessHeap(), 0, backupW );
    return ret;
}


/***********************************************************************
 *		OpenVxDHandle (KERNEL32.@)
 *
 *	This function is supposed to return the corresponding Ring 0
 *	("kernel") handle for a Ring 3 handle in Win9x.
 *	Evidently, Wine will have problems with this. But we try anyway,
 *	maybe it helps...
 */
HANDLE WINAPI OpenVxDHandle(HANDLE hHandleRing3)
{
    FIXME( "(%p), stub! (returning Ring 3 handle instead of Ring 0)\n", hHandleRing3);
    return hHandleRing3;
}


/****************************************************************************
 *		DeviceIoControl (KERNEL32.@)
 */
BOOL WINAPI KERNEL32_DeviceIoControl( HANDLE handle, DWORD code, void *in_buff, DWORD in_count,
                                      void *out_buff, DWORD out_count, DWORD *returned,
                                      OVERLAPPED *overlapped )
{
    TRACE( "(%p,%#lx,%p,%ld,%p,%ld,%p,%p)\n",
           handle, code, in_buff, in_count, out_buff, out_count, returned, overlapped );

    /* Check if this is a user defined control code for a VxD */

    if (HIWORD( code ) == 0 && (GetVersion() & 0x80000000))
    {
        typedef BOOL (WINAPI *DeviceIoProc)(DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
        static DeviceIoProc (*vxd_get_proc)(HANDLE);
        DeviceIoProc proc = NULL;

        if (!vxd_get_proc) vxd_get_proc = (void *)GetProcAddress( GetModuleHandleW(L"krnl386.exe16"),
                                                                  "__wine_vxd_get_proc" );
        if (vxd_get_proc) proc = vxd_get_proc( handle );
        if (proc) return proc( code, in_buff, in_count, out_buff, out_count, returned, overlapped );
    }

    return DeviceIoControl( handle, code, in_buff, in_count, out_buff, out_count, returned, overlapped );
}


/***********************************************************************
 *           OpenFile   (KERNEL32.@)
 */
HFILE WINAPI OpenFile( LPCSTR name, OFSTRUCT *ofs, UINT mode )
{
    HANDLE handle;
    FILETIME filetime;
    WORD filedatetime[2];
    DWORD len;

    if (!ofs) return HFILE_ERROR;

    TRACE("%s %s %s %s%s%s%s%s%s%s%s%s\n",name,
          ((mode & 0x3 )==OF_READ)?"OF_READ":
          ((mode & 0x3 )==OF_WRITE)?"OF_WRITE":
          ((mode & 0x3 )==OF_READWRITE)?"OF_READWRITE":"unknown",
          ((mode & 0x70 )==OF_SHARE_COMPAT)?"OF_SHARE_COMPAT":
          ((mode & 0x70 )==OF_SHARE_DENY_NONE)?"OF_SHARE_DENY_NONE":
          ((mode & 0x70 )==OF_SHARE_DENY_READ)?"OF_SHARE_DENY_READ":
          ((mode & 0x70 )==OF_SHARE_DENY_WRITE)?"OF_SHARE_DENY_WRITE":
          ((mode & 0x70 )==OF_SHARE_EXCLUSIVE)?"OF_SHARE_EXCLUSIVE":"unknown",
          ((mode & OF_PARSE )==OF_PARSE)?"OF_PARSE ":"",
          ((mode & OF_DELETE )==OF_DELETE)?"OF_DELETE ":"",
          ((mode & OF_VERIFY )==OF_VERIFY)?"OF_VERIFY ":"",
          ((mode & OF_SEARCH )==OF_SEARCH)?"OF_SEARCH ":"",
          ((mode & OF_CANCEL )==OF_CANCEL)?"OF_CANCEL ":"",
          ((mode & OF_CREATE )==OF_CREATE)?"OF_CREATE ":"",
          ((mode & OF_PROMPT )==OF_PROMPT)?"OF_PROMPT ":"",
          ((mode & OF_EXIST )==OF_EXIST)?"OF_EXIST ":"",
          ((mode & OF_REOPEN )==OF_REOPEN)?"OF_REOPEN ":""
        );


    if (mode & OF_REOPEN) name = ofs->szPathName;

    if (!name) return HFILE_ERROR;

    TRACE("%s %04x\n", name, mode );

    /* the watcom 10.6 IDE relies on a valid path returned in ofs->szPathName
       Are there any cases where getting the path here is wrong?
       Uwe Bonnes 1997 Apr 2 */
    len = GetFullPathNameA( name, sizeof(ofs->szPathName), ofs->szPathName, NULL );
    if (!len) goto error;
    if (len >= sizeof(ofs->szPathName))
    {
        SetLastError(ERROR_INVALID_DATA);
        goto error;
    }

    /* OF_PARSE simply fills the structure */

    if (mode & OF_PARSE)
    {
        ofs->cBytes = sizeof(OFSTRUCT);
        ofs->nErrCode = 0;
        ofs->fFixedDisk = (GetDriveTypeA( ofs->szPathName ) != DRIVE_REMOVABLE);
        TRACE("(%s): OF_PARSE, res = '%s'\n", name, ofs->szPathName );
        return 0;
    }

    /* OF_CREATE is completely different from all other options, so
       handle it first */

    if (mode & OF_CREATE)
    {
        if ((handle = create_file_OF( name, mode )) == INVALID_HANDLE_VALUE)
            goto error;
    }
    else
    {
        /* Now look for the file */

        len = SearchPathA( NULL, name, NULL, sizeof(ofs->szPathName), ofs->szPathName, NULL );
        if (!len) goto error;
        if (len >= sizeof(ofs->szPathName))
        {
            SetLastError(ERROR_INVALID_DATA);
            goto error;
        }

        TRACE("found %s\n", debugstr_a(ofs->szPathName) );

        if (mode & OF_DELETE)
        {
            if (!DeleteFileA( ofs->szPathName )) goto error;
            ofs->cBytes = sizeof(OFSTRUCT);
            ofs->nErrCode = 0;
            TRACE("(%s): OF_DELETE return = OK\n", name);
            return TRUE;
        }

        handle = LongToHandle(_lopen( ofs->szPathName, mode ));
        if (handle == INVALID_HANDLE_VALUE) goto error;

        GetFileTime( handle, NULL, NULL, &filetime );
        FileTimeToDosDateTime( &filetime, &filedatetime[0], &filedatetime[1] );
        if ((mode & OF_VERIFY) && (mode & OF_REOPEN))
        {
            if (ofs->Reserved1 != filedatetime[0] || ofs->Reserved2 != filedatetime[1] )
            {
                CloseHandle( handle );
                WARN("(%s): OF_VERIFY failed\n", name );
                /* FIXME: what error here? */
                SetLastError( ERROR_FILE_NOT_FOUND );
                goto error;
            }
        }
        ofs->Reserved1 = filedatetime[0];
        ofs->Reserved2 = filedatetime[1];
    }
    ofs->cBytes = sizeof(OFSTRUCT);
    ofs->nErrCode = 0;
    TRACE("(%s): OK, return = %p\n", name, handle );
    if (mode & OF_EXIST)  /* Return TRUE instead of a handle */
    {
        CloseHandle( handle );
        return TRUE;
    }
    return HandleToLong(handle);

error:  /* We get here if there was an error opening the file */
    ofs->nErrCode = GetLastError();
    WARN("(%s): return = HFILE_ERROR error= %d\n", name,ofs->nErrCode );
    return HFILE_ERROR;
}

/***********************************************************************
 *           PrivMoveFileIdentityW   (KERNEL32.@)
 */
BOOL WINAPI PrivMoveFileIdentityW(LPCWSTR old_file, LPCWSTR new_file, DWORD flags)
{
    HANDLE h_old, h_new;
    FILETIME creation_time;
    BOOL ret = FALSE;

    TRACE("(%s, %s, 0x%08lx)\n", debugstr_w(old_file), debugstr_w(new_file), flags);

    if (!old_file || !new_file)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    h_old = CreateFileW(old_file, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h_old == INVALID_HANDLE_VALUE)
        return FALSE;

    if (GetFileTime(h_old, &creation_time, NULL, NULL))
    {
        h_new = CreateFileW(new_file, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (h_new != INVALID_HANDLE_VALUE)
        {
            ret = SetFileTime(h_new, &creation_time, NULL, NULL);
            CloseHandle(h_new);
        }
    }
    CloseHandle(h_old);
    if (ret && (flags & 1))
        DeleteFileW(old_file);
    return ret;
}


/***********************************************************************
 *           SetFileShortNameW   (KERNEL32.@)
 */
BOOL WINAPI SetFileShortNameW(HANDLE file, LPCWSTR short_name)
{
    TRACE("(%p, %s)\n", file, debugstr_w(short_name));
    if (!file || file == INVALID_HANDLE_VALUE || !short_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *           SetFileShortNameA   (KERNEL32.@)
 */
BOOL WINAPI SetFileShortNameA(HANDLE file, LPCSTR short_name)
{
    WCHAR nameW[MAX_PATH];

    if (!short_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!MultiByteToWideChar(CP_ACP, 0, short_name, -1, nameW, ARRAY_SIZE(nameW)))
        return FALSE;
    return SetFileShortNameW(file, nameW);
}

/***********************************************************************
 *           CopyFileTransactedW   (KERNEL32.@)
 */
BOOL WINAPI CopyFileTransactedW(LPCWSTR existing, LPCWSTR new_file, LPPROGRESS_ROUTINE progress,
                                LPVOID data, LPBOOL cancel, DWORD flags, HANDLE txn)
{
    return CopyFileExW(existing, new_file, progress, data, cancel, flags);
}

/***********************************************************************
 *           CopyFileTransactedA   (KERNEL32.@)
 */
BOOL WINAPI CopyFileTransactedA(LPCSTR existing, LPCSTR new_file, LPPROGRESS_ROUTINE progress,
                                LPVOID data, LPBOOL cancel, DWORD flags, HANDLE txn)
{
    return CopyFileExA(existing, new_file, progress, data, cancel, flags);
}

/***********************************************************************
 *           CreateSymbolicLinkTransactedW   (KERNEL32.@)
 */
BOOLEAN WINAPI CreateSymbolicLinkTransactedW(LPCWSTR link, LPCWSTR target, DWORD flags, HANDLE txn)
{
    return CreateSymbolicLinkW(link, target, flags);
}

/***********************************************************************
 *           CreateSymbolicLinkTransactedA   (KERNEL32.@)
 */
BOOLEAN WINAPI CreateSymbolicLinkTransactedA(LPCSTR link, LPCSTR target, DWORD flags, HANDLE txn)
{
    return CreateSymbolicLinkA(link, target, flags);
}

/***********************************************************************
 *           GetFullPathNameTransactedW   (KERNEL32.@)
 */
DWORD WINAPI GetFullPathNameTransactedW(LPCWSTR file, DWORD buf_len, LPWSTR buf, LPWSTR *file_part, HANDLE txn)
{
    return GetFullPathNameW(file, buf_len, buf, file_part);
}

/***********************************************************************
 *           GetFullPathNameTransactedA   (KERNEL32.@)
 */
DWORD WINAPI GetFullPathNameTransactedA(LPCSTR file, DWORD buf_len, LPSTR buf, LPSTR *file_part, HANDLE txn)
{
    return GetFullPathNameA(file, buf_len, buf, file_part);
}

/***********************************************************************
 *           GetLongPathNameTransactedW   (KERNEL32.@)
 */
DWORD WINAPI GetLongPathNameTransactedW(LPCWSTR short_path, LPWSTR long_path, DWORD buf_len, HANDLE txn)
{
    return GetLongPathNameW(short_path, long_path, buf_len);
}

/***********************************************************************
 *           GetLongPathNameTransactedA   (KERNEL32.@)
 */
DWORD WINAPI GetLongPathNameTransactedA(LPCSTR short_path, LPSTR long_path, DWORD buf_len, HANDLE txn)
{
    return GetLongPathNameA(short_path, long_path, buf_len);
}

/***********************************************************************
 *           SetFileAttributesTransactedW   (KERNEL32.@)
 */
BOOL WINAPI SetFileAttributesTransactedW(LPCWSTR file, DWORD attrs, HANDLE txn)
{
    return SetFileAttributesW(file, attrs);
}

/***********************************************************************
 *           SetFileAttributesTransactedA   (KERNEL32.@)
 */
BOOL WINAPI SetFileAttributesTransactedA(LPCSTR file, DWORD attrs, HANDLE txn)
{
    return SetFileAttributesA(file, attrs);
}

/***********************************************************************
 *           GetCompressedFileSizeTransactedW   (KERNEL32.@)
 */
DWORD WINAPI GetCompressedFileSizeTransactedW(LPCWSTR file, LPDWORD high, HANDLE txn)
{
    return GetCompressedFileSizeW(file, high);
}

/***********************************************************************
 *           GetCompressedFileSizeTransactedA   (KERNEL32.@)
 */
DWORD WINAPI GetCompressedFileSizeTransactedA(LPCSTR file, LPDWORD high, HANDLE txn)
{
    return GetCompressedFileSizeA(file, high);
}

/***********************************************************************
 *           FindFirstFileNameTransactedW   (KERNEL32.@)
 */
HANDLE WINAPI FindFirstFileNameTransactedW(LPCWSTR file, DWORD flags, LPDWORD str_len,
                                           PWSTR link_name, HANDLE txn)
{
    return FindFirstFileNameW(file, flags, str_len, link_name);
}

/***********************************************************************
 *           FindFirstStreamTransactedW   (KERNEL32.@)
 */
HANDLE WINAPI FindFirstStreamTransactedW(LPCWSTR file, STREAM_INFO_LEVELS level, LPVOID data,
                                         DWORD flags, HANDLE txn)
{
    return FindFirstStreamW(file, level, data, flags);
}

/***********************************************************************
 *           BackupReadEx   (KERNEL32.@)
 */
BOOL WINAPI BackupReadEx(HANDLE file, LPBYTE buf, DWORD to_read, LPDWORD read, BOOL abort, LPVOID *ctx)
{
    return BackupRead(file, buf, to_read, read, abort, FALSE, ctx);
}

/***********************************************************************
 *           BackupWriteEx   (KERNEL32.@)
 */
BOOL WINAPI BackupWriteEx(HANDLE file, LPBYTE buf, DWORD to_write, LPDWORD written, BOOL abort, LPVOID *ctx)
{
    return BackupWrite(file, buf, to_write, written, abort, FALSE, ctx);
}

/***********************************************************************
 *           SetFileBandwidthReservation   (KERNEL32.@)
 */
BOOL WINAPI SetFileBandwidthReservation(HANDLE file, DWORD period_ms, DWORD bytes_per_period,
                                        BOOL discardable, LPDWORD transfer_size, LPDWORD outstanding)
{
    TRACE("(%p, %lu, %lu, %d, %p, %p)\n", file, period_ms, bytes_per_period, discardable, transfer_size, outstanding);
    if (!file || file == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (transfer_size) *transfer_size = bytes_per_period ? bytes_per_period : 4096;
    if (outstanding) *outstanding = 1;
    return TRUE;
}

/***********************************************************************
 *           GetFileBandwidthReservation   (KERNEL32.@)
 */
BOOL WINAPI GetFileBandwidthReservation(HANDLE file, LPDWORD period_ms, LPDWORD bytes_per_period,
                                        LPBOOL discardable, LPDWORD transfer_size, LPDWORD outstanding)
{
    TRACE("(%p, %p, %p, %p, %p, %p)\n", file, period_ms, bytes_per_period, discardable, transfer_size, outstanding);
    if (!file || file == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (period_ms) *period_ms = 0;
    if (bytes_per_period) *bytes_per_period = 0;
    if (discardable) *discardable = FALSE;
    if (transfer_size) *transfer_size = 0;
    if (outstanding) *outstanding = 0;
    return TRUE;
}

/***********************************************************************
 *           SetNamedPipeAttribute   (KERNEL32.@)
 */
BOOL WINAPI SetNamedPipeAttribute(HANDLE pipe, DWORD type, PSTR attr_name, PVOID attr_val, SIZE_T attr_val_len)
{
    IO_STATUS_BLOCK io;
    ULONG fsctl, name_len, total;
    BYTE *buf;
    NTSTATUS status;

    TRACE("(%p, %lu, %s, %p, %Iu)\n", pipe, type, debugstr_a(attr_name), attr_val, attr_val_len);

    if (!attr_name || (attr_val_len && !attr_val))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    switch (type)
    {
    case 0: fsctl = 0x11002c; break;
    case 1: fsctl = 0x110034; break;
    case 2: fsctl = 0x11003c; break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    name_len = strlen(attr_name) + 1;
    total = name_len + (ULONG)attr_val_len;
    if (!(buf = HeapAlloc(GetProcessHeap(), 0, total)))
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }
    memcpy(buf, attr_name, name_len);
    if (attr_val_len) memcpy(buf + name_len, attr_val, attr_val_len);
    status = NtFsControlFile(pipe, NULL, NULL, NULL, &io, fsctl, buf, total, NULL, 0);
    HeapFree(GetProcessHeap(), 0, buf);
    return set_ntstatus(status);
}

/***********************************************************************
 *           DosPathToSessionPathW   (KERNEL32.@)
 */
BOOL WINAPI DosPathToSessionPathW(DWORD session_id, LPCWSTR in_path, LPWSTR *out_path)
{
    SIZE_T size;

    TRACE("(%lu, %s, %p)\n", session_id, debugstr_w(in_path), out_path);
    if (!in_path || !out_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    size = (wcslen(in_path) + 1) * sizeof(WCHAR);
    if (!(*out_path = LocalAlloc(LMEM_FIXED, size)))
        return FALSE;
    memcpy(*out_path, in_path, size);
    return TRUE;
}

/***********************************************************************
 *           DosPathToSessionPathA   (KERNEL32.@)
 */
BOOL WINAPI DosPathToSessionPathA(DWORD session_id, LPCSTR in_path, LPSTR *out_path)
{
    SIZE_T size;

    TRACE("(%lu, %s, %p)\n", session_id, debugstr_a(in_path), out_path);
    if (!in_path || !out_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    size = strlen(in_path) + 1;
    if (!(*out_path = LocalAlloc(LMEM_FIXED, size)))
        return FALSE;
    memcpy(*out_path, in_path, size);
    return TRUE;
}

/***********************************************************************
 *           BasepCopyEncryption   (KERNEL32.@)
 */
DWORD WINAPI BasepCopyEncryption( LPCWSTR src, LPCWSTR dst, void *reserved )
{
    TRACE( "(%s, %s, %p)\n", debugstr_w(src), debugstr_w(dst), reserved );
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           BasepGetComputerNameFromNtPath   (KERNEL32.@)
 */
NTSTATUS WINAPI BasepGetComputerNameFromNtPath( const UNICODE_STRING *nt_path, HANDLE file,
                                                WCHAR *computer_name, ULONG *len )
{
    TRACE( "(%p, %p, %p, %p)\n", nt_path, file, computer_name, len );
    if (!len) return STATUS_INVALID_PARAMETER;
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

/***********************************************************************
 *           BasepSetFileEncryptionCompression   (KERNEL32.@)
 */
DWORD WINAPI BasepSetFileEncryptionCompression( HANDLE src_handle, LPCWSTR src_name, HANDLE dst_handle,
                                                LPCWSTR dst_name, DWORD copy_flags, DWORD src_attrs,
                                                DWORD dst_attrs, DWORD *out_flags )
{
    TRACE( "(%p, %s, %p, %s, %#lx, %#lx, %#lx, %p)\n", src_handle, debugstr_w(src_name),
           dst_handle, debugstr_w(dst_name), copy_flags, src_attrs, dst_attrs, out_flags );
    if (out_flags) *out_flags = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *           DuplicateEncryptionInfoFileExt   (KERNEL32.@)
 */
DWORD WINAPI DuplicateEncryptionInfoFileExt( LPCWSTR src, LPCWSTR dst, DWORD creation_disposition,
                                             DWORD attrs, const SECURITY_ATTRIBUTES *sa )
{
    TRACE( "(%s, %s, %lu, %#lx, %p)\n", debugstr_w(src), debugstr_w(dst), creation_disposition, attrs, sa );
    return ERROR_CALL_NOT_IMPLEMENTED;
}

/***********************************************************************
 *           GetEncryptedFileVersionExt   (KERNEL32.@)
 */
DWORD WINAPI GetEncryptedFileVersionExt( LPCWSTR path, DWORD *version )
{
    TRACE( "(%s, %p)\n", debugstr_w(path), version );
    if (!path || !version) return ERROR_INVALID_PARAMETER;
    *version = 0;
    return ERROR_CALL_NOT_IMPLEMENTED;
}
