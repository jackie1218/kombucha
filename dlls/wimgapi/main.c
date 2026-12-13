/*
 *
 * wimgapi implementation
 *
 * Copyright 2015 Stefan Leichter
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
#include "wimgapi.h"

WINE_DEFAULT_DEBUG_CHANNEL(wimgapi);

DWORD WINAPI WIMRegisterMessageCallback(HANDLE wim, FARPROC callback, PVOID data)
{
    FIXME("(%p %p %p) stub\n", wim, callback, data);
    return 0;
}

BOOL WINAPI WIMUnregisterMessageCallback(HANDLE wim, FARPROC callback)
{
    FIXME("(%p %p) stub\n", wim, callback);
    return TRUE;
}

DWORD WINAPI WIMGetMessageCallbackCount(HANDLE wim)
{
    FIXME("(%p) stub\n", wim);
    return 0;
}

BOOL WINAPI WIMGetMountedImages(PWIM_MOUNT_LIST list, DWORD *length)
{
    FIXME("(%p %p) stub\n", list, length);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

HANDLE WINAPI WIMCreateFile(WCHAR *path, DWORD access, DWORD creation, DWORD flags, DWORD compression, DWORD *result)
{
    FIXME("(%s %ld %ld %ld %ld %p) stub\n", debugstr_w(path), access, creation, flags, compression, result);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

HANDLE WINAPI WIMCreateFileEx(PCWSTR path, DWORD access, DWORD creation, DWORD flags,
        DWORD compression, DWORD *result, PVOID reserved)
{
    FIXME("(%s %#lx %#lx %#lx %#lx %p %p) stub\n",
            debugstr_w(path), access, creation, flags, compression, result, reserved);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

BOOL WINAPI WIMCloseHandle(HANDLE object)
{
    FIXME("(%p) stub\n", object);
    if (!object)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI WIMApplyImage(HANDLE image, PCWSTR path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", image, debugstr_w(path), flags);
    if (!image || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMApplyInstance(HANDLE instance, PCWSTR path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", instance, debugstr_w(path), flags);
    if (!instance || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

HANDLE WINAPI WIMCaptureImage(HANDLE wim, PCWSTR path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", wim, debugstr_w(path), flags);
    if (!wim || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

HANDLE WINAPI WIMCaptureInstance(HANDLE wim, PCWSTR path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", wim, debugstr_w(path), flags);
    if (!wim || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

BOOL WINAPI WIMCommitImageHandle(HANDLE image, DWORD flags, PHANDLE new_image)
{
    FIXME("(%p %#lx %p) stub\n", image, flags, new_image);
    if (new_image) *new_image = NULL;
    if (!image)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMCopyFile(PCWSTR existing_file, PCWSTR new_file, LPPROGRESS_ROUTINE progress,
        PVOID data, PBOOL cancel, DWORD copy_flags)
{
    TRACE("(%s %s %p %p %p %#lx)\n", debugstr_w(existing_file), debugstr_w(new_file),
            progress, data, cancel, copy_flags);
    if (!existing_file || !new_file)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return CopyFileExW(existing_file, new_file, progress, data, cancel, copy_flags);
}

HANDLE WINAPI WIMCreateImageFile(HANDLE image, PCWSTR path, DWORD access, DWORD creation, DWORD flags)
{
    FIXME("(%p %s %#lx %#lx %#lx) stub\n", image, debugstr_w(path), access, creation, flags);
    if (!image || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return INVALID_HANDLE_VALUE;
}

BOOL WINAPI WIMDeleteImage(HANDLE wim, DWORD index)
{
    FIXME("(%p %lu) stub\n", wim, index);
    if (!wim || !index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMDeleteImageMounts(DWORD flags)
{
    FIXME("(%#lx) stub\n", flags);
    return TRUE;
}

BOOL WINAPI WIMEnumImageFiles(HANDLE image, PVOID file_info, PVOID callback, PVOID user_data)
{
    FIXME("(%p %p %p %p) stub\n", image, file_info, callback, user_data);
    if (!image || !callback)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMExportImage(HANDLE image, HANDLE wim, DWORD flags)
{
    FIXME("(%p %p %#lx) stub\n", image, wim, flags);
    if (!image || !wim)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMAddImagePath(HANDLE image, PCWSTR src_path, PCWSTR dst_path, DWORD flags)
{
    FIXME("(%p %s %s %#lx) stub\n", image, debugstr_w(src_path), debugstr_w(dst_path), flags);
    if (!image || !src_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMAddImagePaths(HANDLE image, PCWSTR *paths, DWORD count, PCWSTR dst_path, DWORD flags)
{
    FIXME("(%p %p %lu %s %#lx) stub\n", image, paths, count, debugstr_w(dst_path), flags);
    if (!image || !paths || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMExtractImageDirectory(HANDLE image, PCWSTR image_dir, PCWSTR dest_dir, DWORD flags)
{
    FIXME("(%p %s %s %#lx) stub\n", image, debugstr_w(image_dir), debugstr_w(dest_dir), flags);
    if (!image || !image_dir || !dest_dir)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMExtractImagePath(HANDLE image, PCWSTR image_path, PCWSTR dest_path, DWORD flags)
{
    FIXME("(%p %s %s %#lx) stub\n", image, debugstr_w(image_path), debugstr_w(dest_path), flags);
    if (!image || !image_path || !dest_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMExtractImagePathByWimHandle(HANDLE wim, DWORD index, PCWSTR image_path,
        PCWSTR dest_path, DWORD flags)
{
    FIXME("(%p %lu %s %s %#lx) stub\n", wim, index, debugstr_w(image_path), debugstr_w(dest_path), flags);
    if (!wim || !image_path || !dest_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMExtractInstancePath(HANDLE instance, PCWSTR image_path, PCWSTR dest_path, DWORD flags)
{
    FIXME("(%p %s %s %#lx) stub\n", instance, debugstr_w(image_path), debugstr_w(dest_path), flags);
    if (!instance || !image_path || !dest_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

HANDLE WINAPI WIMFindFirstImageFile(HANDLE image, PCWSTR path, PWIM_FIND_DATA find_data)
{
    FIXME("(%p %s %p) stub\n", image, debugstr_w(path), find_data);
    if (!image || !path || !find_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}

HANDLE WINAPI WIMFindFirstInstanceFile(HANDLE instance, PCWSTR path, PWIM_FIND_DATA find_data)
{
    FIXME("(%p %s %p) stub\n", instance, debugstr_w(path), find_data);
    if (!instance || !path || !find_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}

BOOL WINAPI WIMFindNextImageFile(HANDLE find_handle, PWIM_FIND_DATA find_data)
{
    FIXME("(%p %p) stub\n", find_handle, find_data);
    if (!find_handle || find_handle == INVALID_HANDLE_VALUE || !find_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NO_MORE_FILES);
    return FALSE;
}

BOOL WINAPI WIMFindNextInstanceFile(HANDLE find_handle, PWIM_FIND_DATA find_data)
{
    FIXME("(%p %p) stub\n", find_handle, find_data);
    if (!find_handle || find_handle == INVALID_HANDLE_VALUE || !find_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NO_MORE_FILES);
    return FALSE;
}

BOOL WINAPI WIMGetAttributes(HANDLE wim, PWIM_INFO info, DWORD info_size)
{
    FIXME("(%p %p %lu) stub\n", wim, info, info_size);
    if (!wim || !info || info_size < sizeof(*info))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

DWORD WINAPI WIMGetImageCount(HANDLE wim)
{
    FIXME("(%p) stub\n", wim);
    if (!wim)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return 0;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

DWORD WINAPI WIMGetInstanceCount(HANDLE wim)
{
    FIXME("(%p) stub\n", wim);
    if (!wim)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return 0;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

BOOL WINAPI WIMGetImageInformation(HANDLE image, PVOID *info, PDWORD info_size)
{
    FIXME("(%p %p %p) stub\n", image, info, info_size);
    if (info) *info = NULL;
    if (info_size) *info_size = 0;
    if (!image || !info || !info_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMGetInstanceInformation(HANDLE instance, PVOID *info, PDWORD info_size)
{
    FIXME("(%p %p %p) stub\n", instance, info, info_size);
    if (info) *info = NULL;
    if (info_size) *info_size = 0;
    if (!instance || !info || !info_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetImageInformation(HANDLE image, PVOID info, DWORD info_size)
{
    FIXME("(%p %p %lu) stub\n", image, info, info_size);
    if (!image || !info || !info_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetInstanceInformation(HANDLE instance, PVOID info, DWORD info_size)
{
    FIXME("(%p %p %lu) stub\n", instance, info, info_size);
    if (!instance || !info || !info_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMGetMountedImageHandle(PCWSTR mount_path, DWORD flags, PHANDLE wim_handle, PHANDLE image_handle)
{
    FIXME("(%s %#lx %p %p) stub\n", debugstr_w(mount_path), flags, wim_handle, image_handle);
    if (wim_handle) *wim_handle = NULL;
    if (image_handle) *image_handle = NULL;
    if (!mount_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WIMGetMountedImageInfo(MOUNTED_IMAGE_INFO_LEVELS level, PDWORD count,
        PVOID mount_info, DWORD info_len, PDWORD ret_len)
{
    FIXME("(%u %p %p %lu %p) stub\n", level, count, mount_info, info_len, ret_len);
    if (level >= MountedImageInfoLevelInvalid || !count)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    *count = 0;
    if (ret_len) *ret_len = 0;
    return TRUE;
}

BOOL WINAPI WIMGetMountedImageInfoFromHandle(HANDLE image, MOUNTED_IMAGE_INFO_LEVELS level,
        PVOID mount_info, DWORD info_len, PDWORD ret_len)
{
    FIXME("(%p %u %p %lu %p) stub\n", image, level, mount_info, info_len, ret_len);
    if (ret_len) *ret_len = 0;
    if (!image || level >= MountedImageInfoLevelInvalid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WIMGetWimFileSize(HANDLE wim, PLARGE_INTEGER size)
{
    FIXME("(%p %p) stub\n", wim, size);
    if (!wim || !size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    size->QuadPart = 0;
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMInitFileIOCallbacks(PVOID callbacks)
{
    FIXME("(%p) stub\n", callbacks);
    if (!callbacks)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetFileIOCallbackTemporaryPath(PCWSTR path)
{
    FIXME("(%s) stub\n", debugstr_w(path));
    if (!path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

HANDLE WINAPI WIMLoadImage(HANDLE wim, DWORD index)
{
    FIXME("(%p %lu) stub\n", wim, index);
    if (!wim || !index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

HANDLE WINAPI WIMLoadInstance(HANDLE wim, DWORD index)
{
    FIXME("(%p %lu) stub\n", wim, index);
    if (!wim || !index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}

BOOL WINAPI WIMLoadOSInformation(HANDLE image, PCWSTR path, PVOID info, DWORD info_size)
{
    FIXME("(%p %s %p %lu) stub\n", image, debugstr_w(path), info, info_size);
    if (!image || !info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMMountImage(PCWSTR mount_path, PCWSTR wim_file, DWORD index, PCWSTR temp_path)
{
    FIXME("(%s %s %lu %s) stub\n", debugstr_w(mount_path), debugstr_w(wim_file), index, debugstr_w(temp_path));
    if (!mount_path || !wim_file || !index)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMMountImageHandle(HANDLE image, PCWSTR mount_path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", image, debugstr_w(mount_path), flags);
    if (!image || !mount_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMUnmountImage(PCWSTR mount_path, PCWSTR wim_file, DWORD index, PCWSTR temp_path)
{
    FIXME("(%s %s %lu %s) stub\n", debugstr_w(mount_path), debugstr_w(wim_file), index, debugstr_w(temp_path));
    if (!mount_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMUnmountImageHandle(HANDLE image, DWORD flags)
{
    FIXME("(%p %#lx) stub\n", image, flags);
    if (!image)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMRemountImage(PCWSTR mount_path, DWORD flags)
{
    FIXME("(%s %#lx) stub\n", debugstr_w(mount_path), flags);
    if (!mount_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMProcessCustomImage(HANDLE image, PCWSTR path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", image, debugstr_w(path), flags);
    if (!image)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMReadFileEx(HANDLE file, PVOID buffer, DWORD bytes_to_read,
        LPDWORD bytes_read, LPOVERLAPPED overlapped)
{
    FIXME("(%p %p %lu %p %p) stub\n", file, buffer, bytes_to_read, bytes_read, overlapped);
    if (bytes_read) *bytes_read = 0;
    if (!file || file == INVALID_HANDLE_VALUE || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMReadImageFile(HANDLE img_file, PBYTE buffer, DWORD bytes_to_read,
        PDWORD bytes_read, LPOVERLAPPED overlapped)
{
    FIXME("(%p %p %lu %p %p) stub\n", img_file, buffer, bytes_to_read, bytes_read, overlapped);
    if (bytes_read) *bytes_read = 0;
    if (!img_file || img_file == INVALID_HANDLE_VALUE || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMReadInstanceFile(HANDLE inst_file, PBYTE buffer, DWORD bytes_to_read,
        PDWORD bytes_read, LPOVERLAPPED overlapped)
{
    FIXME("(%p %p %lu %p %p) stub\n", inst_file, buffer, bytes_to_read, bytes_read, overlapped);
    if (bytes_read) *bytes_read = 0;
    if (!inst_file || inst_file == INVALID_HANDLE_VALUE || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMRedirectFolderBeforeApply(HANDLE image, PCWSTR source, PCWSTR target)
{
    FIXME("(%p %s %s) stub\n", image, debugstr_w(source), debugstr_w(target));
    if (!image || !source || !target)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMRegisterLogFile(PCWSTR log_file, DWORD flags)
{
    FIXME("(%s %#lx) stub\n", debugstr_w(log_file), flags);
    if (!log_file)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI WIMUnregisterLogFile(PCWSTR log_file)
{
    FIXME("(%s) stub\n", debugstr_w(log_file));
    if (!log_file)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

BOOL WINAPI WIMSetBootImage(HANDLE wim, DWORD index)
{
    FIXME("(%p %lu) stub\n", wim, index);
    if (!wim)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetCachedSigningLevel(HANDLE image, PCWSTR path, DWORD flags, DWORD level)
{
    FIXME("(%p %s %#lx %#lx) stub\n", image, debugstr_w(path), flags, level);
    if (!image)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetImageUserSpecifiedCreationTime(HANDLE image, PLARGE_INTEGER creation_time)
{
    FIXME("(%p %p) stub\n", image, creation_time);
    if (!image || !creation_time)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetReferenceFile(HANDLE wim, PCWSTR path, DWORD flags)
{
    FIXME("(%p %s %#lx) stub\n", wim, debugstr_w(path), flags);
    if (!wim || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetTemporaryPath(HANDLE wim, PCWSTR path)
{
    FIXME("(%p %s) stub\n", wim, debugstr_w(path));
    if (!wim || !path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSetWimGuid(HANDLE wim, const GUID *guid)
{
    FIXME("(%p %s) stub\n", wim, wine_dbgstr_guid(guid));
    if (!wim || !guid)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSingleInstanceFile(HANDLE image, PCWSTR source, PCWSTR dest, DWORD flags)
{
    FIXME("(%p %s %s %#lx) stub\n", image, debugstr_w(source), debugstr_w(dest), flags);
    if (!image || !source || !dest)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMSplitFile(HANDLE wim, PCWSTR part_path, PLARGE_INTEGER part_size, DWORD flags)
{
    FIXME("(%p %s %p %#lx) stub\n", wim, debugstr_w(part_path), part_size, flags);
    if (!wim || !part_path || !part_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMAddWimbootEntry(PCWSTR wim_path, PCWSTR data_source_path, DWORD data_source_id, DWORD flags)
{
    FIXME("(%s %s %lu %#lx) stub\n", debugstr_w(wim_path), debugstr_w(data_source_path), data_source_id, flags);
    if (!wim_path || !data_source_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMUpdateWIMBootEntry(PCWSTR wim_path, PCWSTR data_source_path, DWORD data_source_id, DWORD flags)
{
    FIXME("(%s %s %lu %#lx) stub\n", debugstr_w(wim_path), debugstr_w(data_source_path), data_source_id, flags);
    if (!wim_path || !data_source_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMGetWIMBootEntries(PCWSTR volume, PVOID entries, PDWORD entries_size)
{
    FIXME("(%s %p %p) stub\n", debugstr_w(volume), entries, entries_size);
    if (entries_size) *entries_size = 0;
    if (!volume || !entries_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WIMGetWIMBootWIMPath(PCWSTR file_path, PWSTR *wim_path)
{
    FIXME("(%s %p) stub\n", debugstr_w(file_path), wim_path);
    if (wim_path) *wim_path = NULL;
    if (!file_path || !wim_path)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WIMIsCurrentSystemWimboot(void)
{
    TRACE("()\n");
    return FALSE;
}

BOOL WINAPI WIMIsReferenceWim(PCWSTR wim_path, PCWSTR ref_path, PBOOL is_ref, PVOID reserved, DWORD flags)
{
    FIXME("(%s %s %p %p %#lx) stub\n", debugstr_w(wim_path), debugstr_w(ref_path), is_ref, reserved, flags);
    if (is_ref) *is_ref = FALSE;
    if (!wim_path || !is_ref)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMCreateWofCompressedFile(PCWSTR src_file, PCWSTR dst_file, DWORD flags)
{
    FIXME("(%s %s %#lx) stub\n", debugstr_w(src_file), debugstr_w(dst_file), flags);
    if (!src_file || !dst_file)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMInitializeWofDriver(PCWSTR volume, DWORD flags)
{
    FIXME("(%s %#lx) stub\n", debugstr_w(volume), flags);
    if (!volume)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}

BOOL WINAPI WIMWriteFileWithIntegrity(HANDLE file, PVOID buffer, DWORD bytes_to_write, LPDWORD bytes_written)
{
    FIXME("(%p %p %lu %p) stub\n", file, buffer, bytes_to_write, bytes_written);
    if (bytes_written) *bytes_written = 0;
    if (!file || file == INVALID_HANDLE_VALUE || !buffer)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
