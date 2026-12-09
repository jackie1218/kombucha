/*
 * Copyright (C) 2017 Alistair Leslie-Hughes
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
#ifndef _APPMODEL_H_
#define _APPMODEL_H_

/* Application User Model ID (space included for NULL terminator) */
#define APPLICATION_USER_MODEL_ID_MIN_LENGTH 21
#define APPLICATION_USER_MODEL_ID_MAX_LENGTH 130

/* Package architecture (no space for NULL terminator) */
#define PACKAGE_ARCHITECTURE_MIN_LENGTH 3
#define PACKAGE_ARCHITECTURE_MAX_LENGTH 7

/* Package family name (no space for NULL terminator) */
#define PACKAGE_FAMILY_NAME_MIN_LENGTH 17
#define PACKAGE_FAMILY_NAME_MAX_LENGTH 64

/* Package full name (no space for NULL terminator) */
#define PACKAGE_FULL_NAME_MIN_LENGTH 30
#define PACKAGE_FULL_NAME_MAX_LENGTH 127

/* Package name (no space for NULL terminator) */
#define PACKAGE_NAME_MIN_LENGTH 3
#define PACKAGE_NAME_MAX_LENGTH 50

/* Package publisher ID (no space for NULL terminator) */
#define PACKAGE_PUBLISHERID_MIN_LENGTH 13
#define PACKAGE_PUBLISHERID_MAX_LENGTH 13

/* Package publisher (no space for NULL terminator) */
#define PACKAGE_PUBLISHER_MIN_LENGTH 4
#define PACKAGE_PUBLISHER_MAX_LENGTH 8192

/* Package relative application ID (space included for NULL terminator) */
#define PACKAGE_RELATIVE_APPLICATION_ID_MIN_LENGTH 2
#define PACKAGE_RELATIVE_APPLICATION_ID_MAX_LENGTH 65

/* Package resource ID (no space for NULL terminator) */
#define PACKAGE_RESOURCEID_MIN_LENGTH 0
#define PACKAGE_RESOURCEID_MAX_LENGTH 30

/* Package version (no space for NULL terminator) */
#define PACKAGE_VERSION_MIN_LENGTH 7
#define PACKAGE_VERSION_MAX_LENGTH 23

#define PACKAGE_INFORMATION_BASIC 0x00000000
#define PACKAGE_INFORMATION_FULL  0x00000100

#define PACKAGE_FILTER_ALL_LOADED         0x00000000
#define PACKAGE_FILTER_HEAD               0x00000010
#define PACKAGE_FILTER_DIRECT             0x00000020
#define PACKAGE_FILTER_RESOURCE           0x00000040
#define PACKAGE_FILTER_BUNDLE             0x00000080
#define PACKAGE_FILTER_OPTIONAL           0x00020000
#define PACKAGE_FILTER_IS_IN_RELATED_SET  0x00040000
#define PACKAGE_FILTER_STATIC             0x00080000
#define PACKAGE_FILTER_DYNAMIC            0x00100000
#define PACKAGE_FILTER_HOSTRUNTIME        0x00200000

#if defined(__cplusplus)
extern "C" {
#endif

typedef enum AppPolicyClrCompat
{
    AppPolicyClrCompat_Other           = 0,
    AppPolicyClrCompat_ClassicDesktop  = 1,
    AppPolicyClrCompat_Universal       = 2,
    AppPolicyClrCompat_PackagedDesktop = 3,
} AppPolicyClrCompat;

typedef enum AppPolicyCreateFileAccess
{
    AppPolicyCreateFileAccess_Full    = 0,
    AppPolicyCreateFileAccess_Limited = 1,
} AppPolicyCreateFileAccess;

typedef enum AppPolicyLifecycleManagement
{
    AppPolicyLifecycleManagement_Unmanaged = 0,
    AppPolicyLifecycleManagement_Managed   = 1,
} AppPolicyLifecycleManagement;

typedef enum AppPolicyMediaFoundationCodecLoading
{
    AppPolicyMediaFoundationCodecLoading_All       = 0,
    AppPolicyMediaFoundationCodecLoading_InboxOnly = 1,
} AppPolicyMediaFoundationCodecLoading;

typedef enum AppPolicyProcessTerminationMethod
{
    AppPolicyProcessTerminationMethod_ExitProcess      = 0,
    AppPolicyProcessTerminationMethod_TerminateProcess = 1,
} AppPolicyProcessTerminationMethod;

typedef enum AppPolicyThreadInitializationType
{
    AppPolicyThreadInitializationType_None            = 0,
    AppPolicyThreadInitializationType_InitializeWinRT = 1,
} AppPolicyThreadInitializationType;

typedef enum AppPolicyShowDeveloperDiagnostic
{
    AppPolicyShowDeveloperDiagnostic_None   = 0,
    AppPolicyShowDeveloperDiagnostic_ShowUI = 1,
} AppPolicyShowDeveloperDiagnostic;

typedef enum AppPolicyWindowingModel
{
    AppPolicyWindowingModel_None           = 0,
    AppPolicyWindowingModel_Universal      = 1,
    AppPolicyWindowingModel_ClassicDesktop = 2,
    AppPolicyWindowingModel_ClassicPhone   = 3
} AppPolicyWindowingModel;

typedef struct PACKAGE_VERSION
{
    union
    {
        UINT64 Version;
        struct
        {
            USHORT Revision;
            USHORT Build;
            USHORT Minor;
            USHORT Major;
        }
        DUMMYSTRUCTNAME;
    }
    DUMMYUNIONNAME;
}
PACKAGE_VERSION;

typedef struct PACKAGE_ID
{
    UINT32 reserved;
    UINT32 processorArchitecture;
    PACKAGE_VERSION version;
    WCHAR *name;
    WCHAR *publisher;
    WCHAR *resourceId;
    WCHAR *publisherId;
}
PACKAGE_ID;

typedef enum PackagePathType
{
    PackagePathType_Install           = 0,
    PackagePathType_Mutable           = 1,
    PackagePathType_Effective         = 2,
    PackagePathType_MachineExternal   = 3,
    PackagePathType_UserExternal      = 4,
    PackagePathType_EffectiveExternal = 5,
} PackagePathType;

typedef struct _PACKAGE_APPLICATION_CONTEXT_REFERENCE *PACKAGE_APPLICATION_CONTEXT_REFERENCE;
typedef struct _PACKAGE_INFO_REFERENCE *PACKAGE_INFO_REFERENCE;

typedef struct PACKAGE_INFO
{
    UINT32 reserved;
    UINT32 flags;
    WCHAR *path;
    WCHAR *packageFullName;
    WCHAR *packageFamilyName;
    PACKAGE_ID packageId;
}
PACKAGE_INFO;

LONG WINAPI AppPolicyGetClrCompat(HANDLE token, AppPolicyClrCompat *policy);
LONG WINAPI AppPolicyGetCreateFileAccess(HANDLE token, AppPolicyCreateFileAccess *policy);
LONG WINAPI AppPolicyGetLifecycleManagement(HANDLE token, AppPolicyLifecycleManagement *policy);
LONG WINAPI AppPolicyGetMediaFoundationCodecLoading(HANDLE token, AppPolicyMediaFoundationCodecLoading *policy);
LONG WINAPI AppPolicyGetProcessTerminationMethod(HANDLE token, AppPolicyProcessTerminationMethod *policy);
LONG WINAPI AppPolicyGetShowDeveloperDiagnostic(HANDLE token, AppPolicyShowDeveloperDiagnostic *policy);
LONG WINAPI AppPolicyGetThreadInitializationType(HANDLE token, AppPolicyThreadInitializationType *policy);
LONG WINAPI AppPolicyGetWindowingModel(HANDLE processToken, AppPolicyWindowingModel *policy);
LONG WINAPI ClosePackageInfo(PACKAGE_INFO_REFERENCE packageInfoReference);
LONG WINAPI FormatApplicationUserModelId(const WCHAR *packageFamilyName, const WCHAR *packageRelativeApplicationId, UINT32 *applicationUserModelIdLength, WCHAR *applicationUserModelId);
LONG WINAPI GetApplicationUserModelId(HANDLE hProcess, UINT32 *applicationUserModelIdLength, WCHAR *applicationUserModelId);
LONG WINAPI GetCurrentApplicationUserModelId(UINT32 *applicationUserModelIdLength, WCHAR *applicationUserModelId);
LONG WINAPI GetCurrentPackageApplicationContext(INT32 index, VOID *reserved, PACKAGE_APPLICATION_CONTEXT_REFERENCE *packageApplicationContextReference);
LONG WINAPI GetCurrentPackageFamilyName(UINT32 *packageFamilyNameLength, WCHAR *packageFamilyName);
LONG WINAPI GetCurrentPackageFullName(UINT32 *packageFullNameLength, WCHAR *packageFullName);
LONG WINAPI GetCurrentPackageId(UINT32 *bufferLength, BYTE *buffer);
LONG WINAPI GetCurrentPackageInfo(UINT32 flags, UINT32 *bufferLength, BYTE *buffer, UINT32 *count);
LONG WINAPI GetCurrentPackageInfo2(UINT32 flags, PackagePathType packagePathType, UINT32 *bufferLength, BYTE *buffer, UINT32 *count);
LONG WINAPI GetCurrentPackagePath(UINT32 *pathLength, WCHAR *path);
LONG WINAPI GetCurrentPackagePath2(PackagePathType packagePathType, UINT32 *pathLength, WCHAR *path);
LONG WINAPI GetPackageFamilyName(HANDLE hProcess, UINT32 *packageFamilyNameLength, WCHAR *packageFamilyName);
LONG WINAPI GetPackageFullName(HANDLE hProcess, UINT32 *packageFullNameLength, WCHAR *packageFullName);
LONG WINAPI GetPackageId(HANDLE hProcess, UINT32 *bufferLength, BYTE *buffer);
LONG WINAPI GetPackageInfo(PACKAGE_INFO_REFERENCE packageInfoReference, UINT32 flags, UINT32 *bufferLength, BYTE *buffer, UINT32 *count);
LONG WINAPI GetPackageInfo2(PACKAGE_INFO_REFERENCE packageInfoReference, UINT32 flags, PackagePathType packagePathType, UINT32 *bufferLength, BYTE *buffer, UINT32 *count);
LONG WINAPI GetPackagePath(const PACKAGE_ID *packageId, UINT32 reserved, UINT32 *pathLength, WCHAR *path);
LONG WINAPI GetPackagePathByFullName(const WCHAR *packageFullName, UINT32 *pathLength, WCHAR *path);
LONG WINAPI GetPackagePathByFullName2(const WCHAR *packageFullName, PackagePathType packagePathType, UINT32 *pathLength, WCHAR *path);
LONG WINAPI OpenPackageInfoByFullName(const WCHAR *packageFullName, UINT32 reserved, PACKAGE_INFO_REFERENCE *packageInfoReference);
LONG WINAPI PackageFamilyNameFromFullName(const WCHAR *packageFullName, UINT32 *packageFamilyNameLength, WCHAR *packageFamilyName);
LONG WINAPI PackageFamilyNameFromId(const PACKAGE_ID *packageId, UINT32 *packageFamilyNameLength, WCHAR *packageFamilyName);
LONG WINAPI PackageFullNameFromId(const PACKAGE_ID *id, UINT32 *name_length, WCHAR *name);
LONG WINAPI PackageIdFromFullName(const WCHAR *full_name, UINT32 flags, UINT32 *buffer_length, BYTE *buffer);
LONG WINAPI PackageNameAndPublisherIdFromFamilyName(const WCHAR *packageFamilyName, UINT32 *packageNameLength, WCHAR *packageName, UINT32 *packagePublisherIdLength, WCHAR *packagePublisherId);
LONG WINAPI PackagePublisherIdFromPublisher(const WCHAR *publisher, UINT32 *publisherIdLength, WCHAR *publisherId);
LONG WINAPI ParseApplicationUserModelId(const WCHAR *applicationUserModelId, UINT32 *packageFamilyNameLength, WCHAR *packageFamilyName, UINT32 *packageRelativeApplicationIdLength, WCHAR *packageRelativeApplicationId);
LONG WINAPI VerifyApplicationUserModelId(const WCHAR *applicationUserModelId);
LONG WINAPI VerifyPackageFamilyName(const WCHAR *packageFamilyName);
LONG WINAPI VerifyPackageFullName(const WCHAR *packageFullName);
LONG WINAPI VerifyPackageId(const PACKAGE_ID *packageId);

#if defined(__cplusplus)
}
#endif

#endif /* _APPMODEL_H_ */
