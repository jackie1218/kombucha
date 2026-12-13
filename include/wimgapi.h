/*
 * Copyright (C) 2015 Austin English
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

#ifndef _WIMGAPI_H_
#define _WIMGAPI_H_

#ifdef __cplusplus
extern "C" {
#endif

#define WIM_GENERIC_READ            GENERIC_READ
#define WIM_GENERIC_WRITE           GENERIC_WRITE
#define WIM_GENERIC_MOUNT           GENERIC_EXECUTE

#define WIM_CREATE_NEW              CREATE_NEW
#define WIM_CREATE_ALWAYS           CREATE_ALWAYS
#define WIM_OPEN_EXISTING           OPEN_EXISTING
#define WIM_OPEN_ALWAYS             OPEN_ALWAYS

#define WIM_COMPRESS_NONE           0
#define WIM_COMPRESS_XPRESS         1
#define WIM_COMPRESS_LZX            2
#define WIM_COMPRESS_LZMS           3

#define WIM_CREATED_NEW             0
#define WIM_OPENED_EXISTING         1

#define WIM_FLAG_RESERVED           0x00000001
#define WIM_FLAG_VERIFY             0x00000002
#define WIM_FLAG_INDEX              0x00000004
#define WIM_FLAG_NO_APPLY           0x00000008
#define WIM_FLAG_NO_DIRACL          0x00000010
#define WIM_FLAG_NO_FILEACL         0x00000020
#define WIM_FLAG_SHARE_WRITE        0x00000040
#define WIM_FLAG_FILEINFO           0x00000080
#define WIM_FLAG_NO_RP_FIX          0x00000100
#define WIM_FLAG_MOUNT_READONLY     0x00000200

#define INVALID_CALLBACK_VALUE      0xFFFFFFFF

typedef enum _MOUNTED_IMAGE_INFO_LEVELS
{
    MountedImageInfoLevel0,
    MountedImageInfoLevel1,
    MountedImageInfoLevelInvalid
} MOUNTED_IMAGE_INFO_LEVELS;

typedef struct _WIM_INFO
{
    WCHAR WimPath[MAX_PATH];
    GUID Guid;
    DWORD ImageCount;
    DWORD CompressionType;
    USHORT PartNumber;
    USHORT TotalParts;
    DWORD BootIndex;
    DWORD WimAttributes;
    DWORD WimFlagsAndAttr;
} WIM_INFO, *PWIM_INFO, *LPWIM_INFO;

typedef struct _WIM_MOUNT_LIST
{
    WCHAR WimPath[MAX_PATH];
    WCHAR MountPath[MAX_PATH];
    DWORD ImageIndex;
    BOOL MountedForRW;
} WIM_MOUNT_LIST, *PWIM_MOUNT_LIST, *LPWIM_MOUNT_LIST;

typedef struct _WIM_MOUNT_INFO_LEVEL0
{
    WCHAR WimPath[MAX_PATH];
    WCHAR MountPath[MAX_PATH];
    DWORD ImageIndex;
    BOOL MountedForRW;
} WIM_MOUNT_INFO_LEVEL0, *PWIM_MOUNT_INFO_LEVEL0, *LPWIM_MOUNT_INFO_LEVEL0;

typedef struct _WIM_MOUNT_INFO_LEVEL1
{
    WCHAR WimPath[MAX_PATH];
    WCHAR MountPath[MAX_PATH];
    DWORD ImageIndex;
    DWORD MountFlags;
} WIM_MOUNT_INFO_LEVEL1, *PWIM_MOUNT_INFO_LEVEL1, *LPWIM_MOUNT_INFO_LEVEL1;

typedef struct _WIM_FIND_DATA
{
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    WCHAR cFileName[MAX_PATH];
    WCHAR cAlternateFileName[14];
    BYTE bHash[20];
    PSECURITY_DESCRIPTOR pSecurityDescriptor;
    PWSTR *ppszAlternateStreamNames;
    PBYTE pbReparseData;
    DWORD dwReparseDataSize;
} WIM_FIND_DATA, *PWIM_FIND_DATA, *LPWIM_FIND_DATA;

BOOL WINAPI WIMApplyImage(HANDLE, PCWSTR, DWORD);
HANDLE WINAPI WIMCaptureImage(HANDLE, PCWSTR, DWORD);
BOOL WINAPI WIMCloseHandle(HANDLE);
BOOL WINAPI WIMCommitImageHandle(HANDLE, DWORD, PHANDLE);
BOOL WINAPI WIMCopyFile(PCWSTR, PCWSTR, LPPROGRESS_ROUTINE, PVOID, PBOOL, DWORD);
HANDLE WINAPI WIMCreateFile(WCHAR*, DWORD, DWORD, DWORD, DWORD, DWORD*);
HANDLE WINAPI WIMCreateImageFile(HANDLE, PCWSTR, DWORD, DWORD, DWORD);
BOOL WINAPI WIMDeleteImage(HANDLE, DWORD);
BOOL WINAPI WIMDeleteImageMounts(DWORD);
BOOL WINAPI WIMEnumImageFiles(HANDLE, PVOID, PVOID, PVOID);
BOOL WINAPI WIMExportImage(HANDLE, HANDLE, DWORD);
BOOL WINAPI WIMExtractImagePath(HANDLE, PCWSTR, PCWSTR, DWORD);
HANDLE WINAPI WIMFindFirstImageFile(HANDLE, PCWSTR, PWIM_FIND_DATA);
BOOL WINAPI WIMFindNextImageFile(HANDLE, PWIM_FIND_DATA);
BOOL WINAPI WIMGetAttributes(HANDLE, PWIM_INFO, DWORD);
DWORD WINAPI WIMGetImageCount(HANDLE);
BOOL WINAPI WIMGetImageInformation(HANDLE, PVOID*, PDWORD);
DWORD WINAPI WIMGetMessageCallbackCount(HANDLE);
BOOL WINAPI WIMGetMountedImageHandle(PCWSTR, DWORD, PHANDLE, PHANDLE);
BOOL WINAPI WIMGetMountedImageInfo(MOUNTED_IMAGE_INFO_LEVELS, PDWORD, PVOID, DWORD, PDWORD);
BOOL WINAPI WIMGetMountedImageInfoFromHandle(HANDLE, MOUNTED_IMAGE_INFO_LEVELS, PVOID, DWORD, PDWORD);
BOOL WINAPI WIMGetMountedImages(PWIM_MOUNT_LIST, DWORD*);
BOOL WINAPI WIMInitFileIOCallbacks(PVOID);
HANDLE WINAPI WIMLoadImage(HANDLE, DWORD);
BOOL WINAPI WIMMountImage(PCWSTR, PCWSTR, DWORD, PCWSTR);
BOOL WINAPI WIMMountImageHandle(HANDLE, PCWSTR, DWORD);
BOOL WINAPI WIMReadImageFile(HANDLE, PBYTE, DWORD, PDWORD, LPOVERLAPPED);
BOOL WINAPI WIMRegisterLogFile(PCWSTR, DWORD);
DWORD WINAPI WIMRegisterMessageCallback(HANDLE, FARPROC, PVOID);
BOOL WINAPI WIMRemountImage(PCWSTR, DWORD);
BOOL WINAPI WIMSetBootImage(HANDLE, DWORD);
BOOL WINAPI WIMSetFileIOCallbackTemporaryPath(PCWSTR);
BOOL WINAPI WIMSetImageInformation(HANDLE, PVOID, DWORD);
BOOL WINAPI WIMSetReferenceFile(HANDLE, PCWSTR, DWORD);
BOOL WINAPI WIMSetTemporaryPath(HANDLE, PCWSTR);
BOOL WINAPI WIMSplitFile(HANDLE, PCWSTR, PLARGE_INTEGER, DWORD);
BOOL WINAPI WIMUnmountImage(PCWSTR, PCWSTR, DWORD, PCWSTR);
BOOL WINAPI WIMUnmountImageHandle(HANDLE, DWORD);
BOOL WINAPI WIMUnregisterLogFile(PCWSTR);
BOOL WINAPI WIMUnregisterMessageCallback(HANDLE, FARPROC);

#ifdef __cplusplus
}
#endif

#endif /* _WIMGAPI_H_ */
